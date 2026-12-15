/*
 * mOS libSystem — KVO (observação chave-valor) do NSObject.
 *
 * addObserver:forKeyPath:options:context: registra o observador e intercepta o setter da chave ("setValor:") na classe
 * que o define, trocando o IMP por um trampolim que chama willChangeValueForKey:/didChangeValueForKey: em volta do
 * original — o efeito do NSKVONotifying_* do Cocoa, mas sem trocar o isa (uma subclasse ObjC criada em tempo de
 * execução não teria a vtable de uma classe Swift; as propriedades `@objc dynamic` do Swift passam por objc_msgSend,
 * então trocar o método basta). willChange/didChange manuais também notificam.
 *
 * Como no Cocoa (conferido contra a Foundation do macOS por tools/kvo_hosttest.sh):
 *  - opções New (1), Old (2), Initial (4), Prior (8);
 *  - willChange:valuesAtIndexes:forKey: / didChange:... mandam NSKeyValueChangeKindKey = 2/3/4 (inserção, remoção,
 *    troca) com NSKeyValueChangeIndexesKey; o velho (remoção e troca) e o novo (inserção e troca) vão como NSArray
 *    dos objetos nos índices;
 *  - willChangeValueForKey:withSetMutation:usingObjects: / didChange...: união = inserção com o novo = objetos que
 *    ainda não estavam; menos = remoção dos que estavam; interseção = remoção dos que não estão nos objetos;
 *    troca do conjunto = kind 4 com os que saíram e os que entraram (NSSet);
 *  - +keyPathsForValuesAffectingValueForKey: (padrão: +keyPathsForValuesAffecting<Chave>) faz a chave dependente
 *    notificar quando uma das chaves de que ela depende muda, de forma transitiva; o dependente recebe kind 1;
 *  - +automaticallyNotifiesObserversForKey: (padrão: +automaticallyNotifiesObserversOf<Chave>, senão YES) desliga a
 *    notificação do setter; will/did manuais notificam sempre;
 *  - no will os observadores são chamados na ordem em que se registraram e no did na ordem inversa.
 *
 *  - caminho "a.b.c": a raiz observa "a" no objeto; o resto vira um nó no valor de "a" (e assim por diante), refeito
 *    quando "a" muda; mudança no meio ou no fim chega com kind 1 e o valor do caminho inteiro; mudança de índice ou de
 *    conjunto no último componente chega com o kind dela. Dependência de vários níveis em keyPathsForValuesAffecting
 *    funciona do mesmo jeito (kind 1 para o dependente);
 *  - setter com struct: até 16 bytes (NSRange, CGPoint, CGSize) e, no arm64, as homogêneas de ponto flutuante
 *    (CGRect) vão pelo trampolim comum; as maiores (CGRect no x86_64) por um trampolim do tamanho delas;
 *  - a pilha de mudanças em curso (will -> did) é de cada thread.
 *
 * O objeto observado e o observador não são retidos (como no Cocoa).
 */
#include "objc.h"
#include "libc.h"
#include "foundation.h"

extern id NSKeyValueChangeKindKey, NSKeyValueChangeNewKey, NSKeyValueChangeOldKey, NSKeyValueChangeNotificationIsPriorKey,
    NSKeyValueChangeIndexesKey;
extern IMP class_replaceMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
extern void *class_getInstanceMethod(cx_class_t *c, SEL s);
extern cx_class_t *class_getSuperclass(cx_class_t *c);
extern BOOL class_respondsToSelector(cx_class_t *c, SEL s);
extern IMP method_getImplementation(void *m);
extern const char *method_getTypeEncoding(void *m);
extern id cx_num_i(i64 v);
extern id cx_num_bool(BOOL b);
extern const char *sel_getName(SEL s);
id objc_retain(id o);
void objc_release(id o);

enum { K_SETTING = 1, K_INSERTION = 2, K_REMOVAL = 3, K_REPLACEMENT = 4 };
enum { M_UNION = 1, M_MINUS = 2, M_INTERSECT = 3, M_SET = 4 };
enum { O_NEW = 1, O_OLD = 2, O_INITIAL = 4, O_PRIOR = 8 };

#define KVO_MAXDEPS 32
/* Um registro de addObserver: é uma árvore de nós. A raiz observa o primeiro componente do caminho no objeto; cada
 * "elo" (o resto do caminho, ou uma dependência com vários níveis) vira um nó filho no objeto do meio, que é refeito
 * quando o valor do meio muda. Todos os nós entregam ao mesmo observador, com o caminho e o objeto da raiz. */
typedef struct { id via, rem; int chain; } kvo_link_t;
typedef struct {
    u32 id, root, parent;       /* root == id na raiz; parent 0 na raiz */
    id obj, key, via;           /* objeto e chave que o nó observa; via = chave do pai que levou até obj */
    int leaf;                   /* último componente do caminho da raiz (recebe o kind de índice/conjunto) */
    id robj, rpath, obs;        /* entrega: objeto e caminho da raiz, observador */
    u64 opts; void *ctx;
    id *deps; int ndeps;        /* chaves (primeiro componente) de que `key` depende */
    kvo_link_t *links; int nlinks;
} kvo_reg_t;
static kvo_reg_t *regs;                 /* na ordem de registro */
static int nregs, capregs;
/* O dealloc de qualquer NSObject passa aqui. Contar registros por balde
 * evita disputar a trava de KVO para objetos nunca observados. Colisões
 * só causam uma busca extra, sempre conferida por identidade sob a trava. */
static u32 watch_counts[4096];
static u32 *watch_count(id obj) {
    u64 x = (u64)obj >> 4;
    return &watch_counts[(x ^ (x >> 12)) & 4095];
}
static void watch_delta(const kvo_reg_t *r, int delta) {
    __atomic_fetch_add(watch_count(r->obj), delta, __ATOMIC_RELEASE);
    if (r->obj != r->robj) __atomic_fetch_add(watch_count(r->robj), delta, __ATOMIC_RELEASE);
}
static u32 next_id;

/* método interceptado: o setter ou um dos métodos de mutação de coleção da chave (kind H_*) */
enum { H_SET, H_INS1, H_INSN, H_REM1, H_REMN, H_REP1, H_REPN, H_ADD1, H_ADDN, H_DEL1, H_DELN, H_ISECT };
typedef struct { cx_class_t *cls; SEL sel; IMP orig; id key; int kind; } kvo_hook_t;
static kvo_hook_t hooks[1024];
static int nhooks;

static volatile int kvo_lk;
static void lock(void) { while (__sync_lock_test_and_set(&kvo_lk, 1)) ; }
static void unlock(void) { __sync_lock_release(&kvo_lk); }

static id cls_named(const char *n) { return (id)cx_class_named(n); }

static int str_eq(id a, id b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    const char *x = cx_cstr(a), *y = cx_cstr(b);
    return x && y && !strcmp(x, y);
}

/* primeiro componente do caminho, como NSString */
static id first_key(id path) {
    const char *p = cx_cstr(path);
    if (!p) return path;
    const char *dot = strchr(p, '.');
    if (!dot) return path;
    char buf[160];
    u64 n = (u64)(dot - p) < sizeof buf - 1 ? (u64)(dot - p) : sizeof buf - 1;
    memcpy(buf, p, n); buf[n] = 0;
    return cx_str(buf);
}

/* o que vem depois do primeiro ponto, ou 0 */
static id rest_of(id path) {
    const char *p = cx_cstr(path);
    const char *dot = p ? strchr(p, '.') : 0;
    return dot && dot[1] ? cx_str(dot + 1) : 0;
}

/* o nó é afetado por uma mudança em `key`: é a chave dele ou uma das que ela depende */
static int affected(const kvo_reg_t *r, id key) {
    if (str_eq(r->key, key)) return 1;
    for (int i = 0; i < r->ndeps; i++) if (str_eq(r->deps[i], key)) return 1;
    return 0;
}

static id value_of(id obj, id path) { return MSG(id, obj, "valueForKeyPath:", path); }
static id nsnull(void) { return MSG0(id, cls_named("NSNull"), "null"); }
static void put(id d, id v, id k) { MSG(void, d, "setObject:forKey:", v, k); }

/* "+<prefixo><Chave>" da classe, se ela responde; 0 se não */
static SEL class_sel_for(cx_class_t *cls, const char *prefix, id key) {
    const char *k = cx_cstr(key);
    if (!cls || !k || !*k) return 0;
    char nm[200];
    snprintf(nm, sizeof nm, "%s%c%s", prefix, toupper((u8)k[0]), k + 1);
    SEL s = sel_registerName(nm);
    return class_respondsToSelector(object_getClass((id)cls), s) ? s : 0;
}

static BOOL auto_notifies(id obj, id key) {
    return MSG(BOOL, (id)object_getClass(obj), "automaticallyNotifiesObserversForKey:", key);
}

/* fecho transitivo das chaves que afetam `key`: em `out` o primeiro componente de cada caminho (sem a própria
 * chave), em `dots` os caminhos de vários níveis (retidos), que viram elos para o objeto do meio */
static int dependencies(id obj, id key, id *out, int max, id *dots, int *ndots) {
    id cls = (id)object_getClass(obj);
    int n = 0;
    id fila[KVO_MAXDEPS + 1];
    int nf = 0, fi = 0;
    *ndots = 0;
    fila[nf++] = key;
    while (fi < nf) {
        id set = MSG(id, cls, "keyPathsForValuesAffectingValueForKey:", fila[fi++]);
        id all = set ? MSG0(id, set, "allObjects") : 0;
        u64 c = all ? MSG0(u64, all, "count") : 0;
        for (u64 i = 0; i < c; i++) {
            id path = MSG(id, all, "objectAtIndex:", i);
            if (rest_of(path)) {
                int dupd = 0;
                for (int j = 0; j < *ndots && !dupd; j++) dupd = str_eq(dots[j], path);
                if (!dupd && *ndots < max) dots[(*ndots)++] = objc_retain(path);
            }
            id d = first_key(path);
            int dup = str_eq(d, key);
            for (int j = 0; j < n && !dup; j++) dup = str_eq(out[j], d);
            if (dup || n >= max) continue;
            out[n++] = objc_retain(d);
            if (nf < KVO_MAXDEPS) fila[nf++] = d;
        }
    }
    return n;
}

/* ---- descrição de uma mudança em curso */
typedef struct {
    int kind;                   /* K_* para chaves com índice ou conjunto; K_SETTING para will/didChangeValueForKey: */
    id indexes;                 /* NSIndexSet (só com índice) */
    id added, removed;          /* NSSet (só com mutação de conjunto) */
    int is_set;
} kvo_change_t;

/* o nó recebe o kind da mudança só se é o fim do caminho da raiz e a chave é a dele; dependentes e nós do meio
 * recebem kind 1 */
static int direct(const kvo_reg_t *r, id key) { return r->leaf && str_eq(r->key, key); }

static id new_dict(int kind) {
    id ch = MSG0(id, cls_named("NSMutableDictionary"), "dictionary");
    put(ch, cx_num_i(kind), NSKeyValueChangeKindKey);
    return ch;
}

static int wants_old(int kind) { return kind == K_SETTING || kind == K_REMOVAL || kind == K_REPLACEMENT; }
static int wants_new(int kind) { return kind == K_SETTING || kind == K_INSERTION || kind == K_REPLACEMENT; }

/* valor "velho" no will ou "novo" no did, já no formato que vai no dicionário */
static id snapshot(id obj, const kvo_reg_t *r, id key, const kvo_change_t *chg, int novo) {
    if (!direct(r, key) || chg->kind == K_SETTING) {
        id v = value_of(r->robj, r->rpath);
        return v ? v : nsnull();
    }
    if (chg->is_set) return novo ? chg->added : chg->removed;
    id col = MSG(id, obj, "valueForKey:", key);
    id v = col && chg->indexes ? MSG(id, col, "objectsAtIndexes:", chg->indexes) : 0;
    return v ? v : MSG0(id, cls_named("NSArray"), "array");
}

static id change_dict(const kvo_reg_t *r, id key, const kvo_change_t *chg, id nv, id ov, int prior) {
    int dir = direct(r, key);
    int kind = dir ? chg->kind : K_SETTING;
    id ch = new_dict(kind);
    if (dir && chg->indexes) put(ch, chg->indexes, NSKeyValueChangeIndexesKey);
    if (!prior && (r->opts & O_NEW) && wants_new(kind) && nv) put(ch, nv, NSKeyValueChangeNewKey);
    if ((r->opts & O_OLD) && wants_old(kind) && ov) put(ch, ov, NSKeyValueChangeOldKey);
    if (prior) put(ch, cx_num_bool(YES), NSKeyValueChangeNotificationIsPriorKey);
    return ch;
}

/* cópia dos nós afetados (os observadores podem mexer na tabela durante a notificação); o caminho da raiz vai
 * retido na cópia */
static int matching(id obj, id key, kvo_reg_t *out, int max) {
    int n = 0;
    lock();
    for (int i = 0; i < nregs && n < max; i++)
        if (regs[i].obj == obj && affected(&regs[i], key)) { out[n] = regs[i]; objc_retain(out[n].rpath); n++; }
    unlock();
    return n;
}

static int still_registered(u32 nid) {
    int ok = 0;
    lock();
    for (int j = 0; j < nregs && !ok; j++) ok = regs[j].id == nid;
    unlock();
    return ok;
}

static void notify(const kvo_reg_t *r, id change) {
    MSG(void, r->obs, "observeValueForKeyPath:ofObject:change:context:", r->rpath, r->robj, change, r->ctx);
}

/* ---- nós: criação, elos e remoção */
static void hook_setter(cx_class_t *isa, id key);

static u32 add_node(id o, id key, id rest, int chain, u32 parent, u32 root, id via, const kvo_reg_t *dlv);

/* liga o elo `l` do nó `pid` (no objeto `o`) ao valor atual de `via` */
static void attach_link(u32 pid, u32 root, id o, const kvo_link_t *l, const kvo_reg_t *dlv) {
    id child = MSG(id, o, "valueForKey:", l->via);
    if (!child || child == nsnull()) return;
    add_node(child, first_key(l->rem), rest_of(l->rem), l->chain, pid, root, l->via, dlv);
}

static u32 add_node(id o, id key, id rest, int chain, u32 parent, u32 root, id via, const kvo_reg_t *dlv) {
    kvo_reg_t n;
    memset(&n, 0, sizeof n);
    n.obj = o; n.key = objc_retain(key); n.via = via ? objc_retain(via) : 0;
    n.leaf = chain && !rest;
    n.robj = dlv->robj; n.rpath = objc_retain(dlv->rpath); n.obs = dlv->obs; n.opts = dlv->opts; n.ctx = dlv->ctx;
    n.parent = parent;
    id deps[KVO_MAXDEPS], dots[KVO_MAXDEPS];
    int ndots = 0;
    int nd = dependencies(o, key, deps, KVO_MAXDEPS, dots, &ndots);
    n.deps = nd ? malloc((u64)nd * sizeof *n.deps) : 0;
    if (n.deps) { memcpy(n.deps, deps, (u64)nd * sizeof *n.deps); n.ndeps = nd; }
    else for (int i = 0; i < nd; i++) objc_release(deps[i]);
    int nl = (rest ? 1 : 0) + ndots;
    n.links = nl ? malloc((u64)nl * sizeof *n.links) : 0;
    if (n.links) {
        if (rest) { n.links[n.nlinks].via = objc_retain(key); n.links[n.nlinks].rem = objc_retain(rest); n.links[n.nlinks++].chain = chain; }
        for (int i = 0; i < ndots; i++) {
            n.links[n.nlinks].via = objc_retain(first_key(dots[i]));
            n.links[n.nlinks].rem = objc_retain(rest_of(dots[i]));
            n.links[n.nlinks++].chain = 0;
        }
    }
    for (int i = 0; i < ndots; i++) objc_release(dots[i]);
    lock();
    if (nregs == capregs) {
        capregs = capregs ? capregs * 2 : 32;
        regs = realloc(regs, (u64)capregs * sizeof *regs);
    }
    n.id = ++next_id;
    n.root = root ? root : n.id;
    watch_delta(&n, 1);
    regs[nregs++] = n;
    unlock();
    cx_class_t *isa = object_getClass(o);
    hook_setter(isa, key);
    for (int i = 0; i < n.ndeps; i++) hook_setter(isa, n.deps[i]);
    for (int i = 0; i < n.nlinks; i++) attach_link(n.id, n.root, o, &n.links[i], &n);
    return n.id;
}

static void free_node(kvo_reg_t *r) {
    objc_release(r->key);
    if (r->via) objc_release(r->via);
    objc_release(r->rpath);
    for (int i = 0; i < r->ndeps; i++) objc_release(r->deps[i]);
    for (int i = 0; i < r->nlinks; i++) { objc_release(r->links[i].via); objc_release(r->links[i].rem); }
    free(r->deps);
    free(r->links);
}

enum { D_SUB, D_ROOT, D_OBJ };
/* tira os nós que casam e os descendentes deles, mantendo a ordem dos outros; as strings são soltas fora da trava
 * (o dealloc delas passa por cx_kvo_forget) */
static void drop(int how, u32 nid, id via, id obj) {
    lock();
    u8 *mark = nregs ? malloc((u64)nregs) : 0;
    if (!mark) { unlock(); return; }
    int nm = 0;
    for (int i = 0; i < nregs; i++) {
        int hit = how == D_SUB ? regs[i].parent == nid && str_eq(regs[i].via, via)
                : how == D_ROOT ? regs[i].root == nid
                : regs[i].obj == obj || regs[i].robj == obj;
        mark[i] = (u8)hit;
        nm += hit;
    }
    for (int changed = nm > 0; changed; ) {
        changed = 0;
        for (int i = 0; i < nregs; i++) {
            if (mark[i] || !regs[i].parent) continue;
            for (int j = 0; j < nregs; j++)
                if (mark[j] && regs[j].id == regs[i].parent) { mark[i] = 1; nm++; changed = 1; break; }
        }
    }
    kvo_reg_t *dead = nm ? malloc((u64)nm * sizeof *dead) : 0;
    int nd = 0, w = 0;
    for (int i = 0; i < nregs; i++) {
        if (mark[i] && dead) {
            watch_delta(&regs[i], -1);
            dead[nd++] = regs[i];
        } else regs[w++] = regs[i];
    }
    nregs = w;
    unlock();
    free(mark);
    for (int i = 0; i < nd; i++) free_node(&dead[i]);
    free(dead);
}

/* o valor de `key` em `self` mudou: os elos que passam por ela são refeitos no valor novo */
#define KVO_MAXREBIND 32
static void rebind(id self, id key) {
    struct { u32 nid; kvo_link_t l; kvo_reg_t dlv; } rb[KVO_MAXREBIND];
    int n = 0;
    lock();
    for (int i = 0; i < nregs && n < KVO_MAXREBIND; i++) {
        if (regs[i].obj != self) continue;
        for (int j = 0; j < regs[i].nlinks && n < KVO_MAXREBIND; j++) {
            if (!str_eq(regs[i].links[j].via, key)) continue;
            rb[n].nid = regs[i].id; rb[n].dlv = regs[i]; rb[n].l = regs[i].links[j];
            objc_retain(rb[n].l.via); objc_retain(rb[n].l.rem); objc_retain(rb[n].dlv.rpath);
            n++;
        }
    }
    unlock();
    for (int i = 0; i < n; i++) {
        drop(D_SUB, rb[i].nid, rb[i].l.via, 0);
        if (still_registered(rb[i].nid)) attach_link(rb[i].nid, rb[i].dlv.root, self, &rb[i].l, &rb[i].dlv);
        objc_release(rb[i].l.via); objc_release(rb[i].l.rem); objc_release(rb[i].dlv.rpath);
    }
}

/* ---- pilha de mudanças em curso, uma por thread: will guarda os valores antigos, did casa com o topo da
 * mesma thread */
void *pthread_self(void);
#define KVO_DEPTH 64
#define KVO_MAXOBS 16
typedef struct { void *thr; id obj, key; kvo_change_t chg; int n; kvo_reg_t r[KVO_MAXOBS]; id old[KVO_MAXOBS]; } kvo_pend_t;
static kvo_pend_t pend[KVO_DEPTH];
static int npend;

static void will_change(id self, id key, kvo_change_t *chg) {
    if (!self || !key) return;
    kvo_pend_t p;
    p.thr = pthread_self(); p.obj = self; p.key = key; p.chg = *chg;
    p.n = matching(self, key, p.r, KVO_MAXOBS);
    for (int i = 0; i < p.n; i++) {
        int kind = direct(&p.r[i], key) ? chg->kind : K_SETTING;
        id ov = (p.r[i].opts & O_OLD) && wants_old(kind) ? objc_retain(snapshot(self, &p.r[i], key, chg, 0)) : 0;
        p.old[i] = ov;
        if ((p.r[i].opts & O_PRIOR) && still_registered(p.r[i].id)) notify(&p.r[i], change_dict(&p.r[i], key, chg, 0, ov, 1));
    }
    lock();
    if (npend >= KVO_DEPTH) {
        unlock();
        for (int i = 0; i < p.n; i++) { if (p.old[i]) objc_release(p.old[i]); objc_release(p.r[i].rpath); }
        return;
    }
    objc_retain(key);
    if (chg->indexes) objc_retain(chg->indexes);
    if (chg->added) objc_retain(chg->added);
    if (chg->removed) objc_retain(chg->removed);
    pend[npend++] = p;
    unlock();
}

static void did_change(id self, id key, int kind, int is_set) {
    if (!self || !key) return;
    void *me = pthread_self();
    kvo_pend_t p;
    int slot = -1;
    lock();
    for (int i = npend - 1; i >= 0; i--)
        if (pend[i].thr == me && pend[i].obj == self && str_eq(pend[i].key, key) && pend[i].chg.kind == kind &&
            pend[i].chg.is_set == is_set) { slot = i; break; }
    if (slot >= 0) {
        p = pend[slot];
        for (int i = slot; i < npend - 1; i++) pend[i] = pend[i + 1];
        npend--;
    }
    unlock();
    if (slot < 0) return;
    rebind(self, key);
    for (int i = p.n - 1; i >= 0; i--) {
        /* o observador pode ter saído entre o will e o did */
        if (still_registered(p.r[i].id)) {
            int k = direct(&p.r[i], key) ? p.chg.kind : K_SETTING;
            id nv = (p.r[i].opts & O_NEW) && wants_new(k) ? snapshot(self, &p.r[i], key, &p.chg, 1) : 0;
            notify(&p.r[i], change_dict(&p.r[i], key, &p.chg, nv, p.old[i], 0));
        }
        if (p.old[i]) objc_release(p.old[i]);
        objc_release(p.r[i].rpath);
    }
    if (p.chg.indexes) objc_release(p.chg.indexes);
    if (p.chg.added) objc_release(p.chg.added);
    if (p.chg.removed) objc_release(p.chg.removed);
    objc_release(p.key);
}

static void kvo_will(id self, SEL c, id key) {
    (void)c;
    kvo_change_t chg = { K_SETTING, 0, 0, 0, 0 };
    will_change(self, key, &chg);
}
static void kvo_did(id self, SEL c, id key) { (void)c; did_change(self, key, K_SETTING, 0); }

static void kvo_will_idx(id self, SEL c, u64 kind, id indexes, id key) {
    (void)c;
    kvo_change_t chg = { (int)kind, kind == K_SETTING ? 0 : indexes, 0, 0, 0 };
    will_change(self, key, &chg);
}
static void kvo_did_idx(id self, SEL c, u64 kind, id indexes, id key) { (void)c; (void)indexes; did_change(self, key, (int)kind, 0); }

/* cópia mutável de `s` (ou vazia) */
static id mset(id s) {
    id ms = cls_named("NSMutableSet");
    return s ? MSG(id, ms, "setWithSet:", s) : MSG0(id, ms, "set");
}

static void kvo_will_set(id self, SEL c, id key, u64 mut, id objs) {
    (void)c;
    if (!self || !key) return;
    id cur = MSG(id, self, "valueForKey:", key);
    if (cur == nsnull()) cur = 0;
    kvo_change_t chg = { K_SETTING, 0, 0, 0, 1 };
    switch (mut) {
    case M_UNION: chg.kind = K_INSERTION; chg.added = mset(objs); if (cur) MSG(void, chg.added, "minusSet:", cur); break;
    case M_MINUS: chg.kind = K_REMOVAL; chg.removed = mset(objs); MSG(void, chg.removed, "intersectSet:", cur ? cur : mset(0)); break;
    case M_INTERSECT: chg.kind = K_REMOVAL; chg.removed = mset(cur); if (objs) MSG(void, chg.removed, "minusSet:", objs); break;
    case M_SET:
        chg.kind = K_REPLACEMENT;
        chg.removed = mset(cur); if (objs) MSG(void, chg.removed, "minusSet:", objs);
        chg.added = mset(objs); if (cur) MSG(void, chg.added, "minusSet:", cur);
        break;
    default: return;
    }
    will_change(self, key, &chg);
}

static void kvo_did_set(id self, SEL c, id key, u64 mut, id objs) {
    (void)c; (void)objs;
    int kind = mut == M_UNION ? K_INSERTION : mut == M_SET ? K_REPLACEMENT : K_REMOVAL;
    did_change(self, key, kind, 1);
}

/* ---- interceptação do setter. Argumento escalar, ponteiro ou struct que vai em registradores: chega em
 * rdx/rcx/r8/r9 (x2..x5) ou xmm0..xmm3 (d0..d3); o trampolim recebe todos e repassa, com a mesma assinatura, ao IMP
 * original. Struct que vai na pilha (x86_64, mais de 16 bytes) ou por referência (arm64, mais de 16 bytes e não
 * homogênea de ponto flutuante) passa por um trampolim do tamanho dela (kvo_setter_b<n>, n palavras de 8 bytes). */
typedef void (*setter_t)(id, SEL, u64, u64, u64, u64, double, double, double, double);

static kvo_hook_t *hook_for(cx_class_t *cls, SEL s) {
    for (cx_class_t *c = cls; c; c = class_getSuperclass(c))
        for (int i = 0; i < nhooks; i++) if (hooks[i].cls == c && hooks[i].sel == s) return &hooks[i];
    return 0;
}

/* antes do IMP original: will se alguém observa a chave (direta ou por dependência) e a notificação é automática */
static int setter_will(id self, id key) {
    int obs = 0;
    lock();
    for (int i = 0; i < nregs && !obs; i++) obs = regs[i].obj == self && affected(&regs[i], key);
    unlock();
    if (obs && !auto_notifies(self, key)) obs = 0;
    if (obs) kvo_will(self, 0, key);
    return obs;
}

static void kvo_setter(id self, SEL s, u64 a, u64 b, u64 c, u64 d, double x, double y, double z, double w) {
    kvo_hook_t *h = hook_for(object_getClass(self), s);
    if (!h) return;
    IMP o = h->orig;
    id key = h->key;
    int obs = setter_will(self, key);
    ((setter_t)o)(self, s, a, b, c, d, x, y, z, w);
    if (obs) kvo_did(self, 0, key);
}

#define KVO_BIG(k)                                                                                  \
    typedef struct { u64 w[k]; } kvo_big##k##_t;                                                    \
    static void kvo_setter_b##k(id self, SEL s, kvo_big##k##_t v) {                                 \
        kvo_hook_t *h = hook_for(object_getClass(self), s);                                         \
        if (!h) return;                                                                             \
        IMP o = h->orig;                                                                            \
        id key = h->key;                                                                            \
        int obs = setter_will(self, key);                                                           \
        ((void (*)(id, SEL, kvo_big##k##_t))o)(self, s, v);                                         \
        if (obs) kvo_did(self, 0, key);                                                             \
    }
KVO_BIG(3) KVO_BIG(4) KVO_BIG(5) KVO_BIG(6) KVO_BIG(7) KVO_BIG(8)
static const IMP big_setters[] = { (IMP)kvo_setter_b3, (IMP)kvo_setter_b4, (IMP)kvo_setter_b5,
                                   (IMP)kvo_setter_b6, (IMP)kvo_setter_b7, (IMP)kvo_setter_b8 };

/* métodos de mutação de coleção (insertObject:in<Chave>AtIndex:, add<Chave>Object:...): mandam
 * will/didChange:valuesAtIndexes:forKey: ou will/didChangeValueForKey:withSetMutation:usingObjects: em volta do
 * original, como o NSKVONotifying_* do Cocoa. Os argumentos são objetos e inteiros (rdx, rcx / x2, x3). */
static id idx_set(u64 i) { return MSG(id, cls_named("NSIndexSet"), "indexSetWithIndex:", i); }
static id one_set(id o) { return MSG(id, cls_named("NSSet"), "setWithObject:", o); }

static void kvo_mut(id self, SEL s, u64 a, u64 b, u64 c, u64 d, double x, double y, double z, double w) {
    kvo_hook_t *h = hook_for(object_getClass(self), s);
    if (!h) return;
    IMP o = h->orig;
    id key = h->key;
    int kind = h->kind;
    int obs = 0;
    lock();
    for (int i = 0; i < nregs && !obs; i++) obs = regs[i].obj == self && affected(&regs[i], key);
    unlock();
    if (obs && !auto_notifies(self, key)) obs = 0;
    int ck = 0, mut = 0;
    id arg = 0;
    if (obs) {
        switch (kind) {
        case H_INS1: ck = K_INSERTION; arg = idx_set(b); break;
        case H_INSN: ck = K_INSERTION; arg = (id)b; break;
        case H_REM1: ck = K_REMOVAL; arg = idx_set(a); break;
        case H_REMN: ck = K_REMOVAL; arg = (id)a; break;
        case H_REP1: ck = K_REPLACEMENT; arg = idx_set(a); break;
        case H_REPN: ck = K_REPLACEMENT; arg = (id)a; break;
        case H_ADD1: mut = M_UNION; arg = (id)a ? one_set((id)a) : 0; break;
        case H_ADDN: mut = M_UNION; arg = (id)a; break;
        case H_DEL1: mut = M_MINUS; arg = (id)a ? one_set((id)a) : 0; break;
        case H_DELN: mut = M_MINUS; arg = (id)a; break;
        case H_ISECT: mut = M_INTERSECT; arg = (id)a; break;
        }
        if (arg) objc_retain(arg);
        if (ck) kvo_will_idx(self, 0, (u64)ck, arg, key);
        else if (mut) kvo_will_set(self, 0, key, (u64)mut, arg);
    }
    ((setter_t)o)(self, s, a, b, c, d, x, y, z, w);
    if (obs) {
        if (ck) kvo_did_idx(self, 0, (u64)ck, arg, key);
        else if (mut) kvo_did_set(self, 0, key, (u64)mut, arg);
        if (arg) objc_release(arg);
    }
}

static int is_tramp(IMP imp) {
    if (imp == (IMP)kvo_setter || imp == (IMP)kvo_mut) return 1;
    for (u64 i = 0; i < sizeof big_setters / sizeof big_setters[0]; i++) if (imp == big_setters[i]) return 1;
    return 0;
}

extern const char *NSGetSizeAndAlignment(const char *type, u64 *size, u64 *align);

#if defined(__aarch64__)
/* folhas de uma struct: todas f ou todas d (agregado homogêneo de ponto flutuante); devolve o fim ou 0 */
static const char *hfa_walk(const char *t, char *base, int *n) {
    while (*t && strchr("rnNoORV", *t)) t++;
    if (*t == '{') {
        while (*t && *t != '=' && *t != '}') t++;
        if (*t != '=') return 0;
        t++;
        while (*t && *t != '}') {
            if (*t == '"') { t++; while (*t && *t != '"') t++; if (*t) t++; continue; }
            t = hfa_walk(t, base, n);
            if (!t) return 0;
        }
        return *t ? t + 1 : 0;
    }
    if (*t == '[') {
        int cnt = 0, m = 0;
        t++;
        while (*t >= '0' && *t <= '9') cnt = cnt * 10 + (*t++ - '0');
        t = hfa_walk(t, base, &m);
        if (!t || *t != ']') return 0;
        *n += cnt * m;
        return t + 1;
    }
    if (*t == 'f' || *t == 'd') {
        if (*base && *base != *t) return 0;
        *base = *t;
        (*n)++;
        t++;
        while (*t >= '0' && *t <= '9') t++;
        return t;
    }
    return 0;
}
static int is_hfa(const char *t) {
    char base = 0;
    int n = 0;
    return hfa_walk(t, &base, &n) && n >= 1 && n <= 4;
}
#endif

/* trampolim para o tipo do argumento do setter, ou 0 se não dá para interceptar */
static IMP tramp_for(const char *p) {
    while (*p && strchr("rnNoORV", *p)) p++;
    if (!*p || *p == '(' || *p == '[') return 0;
    if (*p != '{') return (IMP)kvo_setter;
    u64 sz = 0, al = 0;
    NSGetSizeAndAlignment(p, &sz, &al);
    if (!sz || al > 8) return 0;
#if defined(__aarch64__)
    if (sz <= 16 || is_hfa(p)) return (IMP)kvo_setter;
#else
    if (sz <= 16) return (IMP)kvo_setter;
#endif
    u64 k = (sz + 7) / 8;
    return k >= 3 && k <= 8 ? big_setters[k - 3] : 0;
}

/* troca o IMP do método `m` (seletor `s`) por `tr`, na classe que o define */
static void install_hook(cx_class_t *isa, SEL s, void *m, IMP tr, id key, int kind) {
    IMP imp = method_getImplementation(m);
    if (is_tramp(imp)) return;
    const char *t = method_getTypeEncoding(m);
    cx_class_t *def = isa;
    for (cx_class_t *c = isa; c; c = class_getSuperclass(c)) {
        void *mc = class_getInstanceMethod(c, s);
        if (mc != m) break;
        def = c;
    }
    lock();
    for (int i = 0; i < nhooks; i++) if (hooks[i].cls == def && hooks[i].sel == s) { unlock(); return; }
    if (nhooks >= (int)(sizeof hooks / sizeof hooks[0])) { unlock(); return; }
    hooks[nhooks].cls = def; hooks[nhooks].sel = s; hooks[nhooks].orig = imp; hooks[nhooks].key = objc_retain(key);
    hooks[nhooks].kind = kind;
    nhooks++;
    unlock();
    class_replaceMethod(def, s, tr, t);
}

/* os métodos de mutação de coleção da chave que a classe tiver */
static void hook_mutators(cx_class_t *isa, id key, const char *k) {
    static const struct { const char *fmt; int kind; } tab[] = {
        { "insertObject:in%sAtIndex:", H_INS1 }, { "insert%s:atIndexes:", H_INSN },
        { "removeObjectFrom%sAtIndex:", H_REM1 }, { "remove%sAtIndexes:", H_REMN },
        { "replaceObjectIn%sAtIndex:withObject:", H_REP1 }, { "replace%sAtIndexes:with%s:", H_REPN },
        { "add%sObject:", H_ADD1 }, { "add%s:", H_ADDN }, { "remove%sObject:", H_DEL1 }, { "remove%s:", H_DELN },
        { "intersect%s:", H_ISECT },
    };
    char cap[160], nm[400];
    snprintf(cap, sizeof cap, "%c%s", toupper((u8)k[0]), k + 1);
    for (u64 i = 0; i < sizeof tab / sizeof tab[0]; i++) {
        snprintf(nm, sizeof nm, tab[i].fmt, cap, cap);
        SEL s = sel_registerName(nm);
        void *m = class_getInstanceMethod(isa, s);
        if (m) install_hook(isa, s, m, (IMP)kvo_mut, key, tab[i].kind);
    }
}

static void hook_setter(cx_class_t *isa, id key) {
    const char *k = cx_cstr(key);
    if (!k || !*k) return;
    char nm[170];
    snprintf(nm, sizeof nm, "set%c%s:", toupper((u8)k[0]), k + 1);
    SEL s = sel_registerName(nm);
    void *m = class_getInstanceMethod(isa, s);
    const char *t = m ? method_getTypeEncoding(m) : 0;
    if (!m || !t || is_tramp(method_getImplementation(m))) { hook_mutators(isa, key, k); return; }
    /* argumento: depois de "v<n>@<n>:<n>" */
    const char *p = t;
    int ok = 1;
    for (int i = 0; *p && i < 3 && ok; i++) {
        while (*p && strchr("rnNoORV", *p)) p++;
        if (*p == '{' || *p == '(') ok = 0;
        p++;
        while (*p >= '0' && *p <= '9') p++;
    }
    IMP tr = ok ? tramp_for(p) : 0;
    if (tr) install_hook(isa, s, m, tr, key, H_SET);
    hook_mutators(isa, key, k);
}

void cx_kvo_add(id self, SEL c, id obs, id path, u64 opts, void *ctx) {
    (void)c;
    if (!self || !obs || !path) return;
    kvo_reg_t dlv;
    memset(&dlv, 0, sizeof dlv);
    dlv.robj = self; dlv.rpath = path; dlv.obs = obs; dlv.opts = opts; dlv.ctx = ctx;
    u32 nid = add_node(self, first_key(path), rest_of(path), 1, 0, 0, 0, &dlv);
    if (opts & O_INITIAL) {
        id ch = new_dict(K_SETTING);
        if (opts & O_NEW) { id v = value_of(self, path); put(ch, v ? v : nsnull(), NSKeyValueChangeNewKey); }
        if (still_registered(nid)) notify(&dlv, ch);
    }
}

/* removeObserver: tira um registro por chamada, o mais recente (como no Cocoa), com a árvore dele */
void cx_kvo_remove_ctx(id self, SEL c, id obs, id path, void *ctx) {
    (void)c;
    u32 rid = 0;
    lock();
    for (int i = nregs - 1; i >= 0 && !rid; i--)
        if (!regs[i].parent && regs[i].obj == self && regs[i].obs == obs && str_eq(regs[i].rpath, path) && (!ctx || regs[i].ctx == ctx))
            rid = regs[i].id;
    unlock();
    if (rid) drop(D_ROOT, rid, 0, 0);
}
void cx_kvo_remove(id self, SEL c, id obs, id path) { cx_kvo_remove_ctx(self, c, obs, path, 0); }

/* o objeto morreu: saem os registros que ele observava, os nós que estavam nele e os descendentes (chamado pelo
 * dealloc do NSObject) */
void cx_kvo_forget(id self) {
    if (!__atomic_load_n(watch_count(self), __ATOMIC_ACQUIRE)) return;
    int hit = 0;
    lock();
    for (int i = 0; i < nregs && !hit; i++) hit = regs[i].obj == self || regs[i].robj == self;
    unlock();
    if (hit) drop(D_OBJ, 0, 0, self);
}

static id kvo_info(id self, SEL c) { (void)self; (void)c; return 0; }

/* +automaticallyNotifiesObserversForKey: padrão: +automaticallyNotifiesObserversOf<Chave>, senão YES */
static BOOL kvo_auto(id cls, SEL c, id key) {
    (void)c;
    SEL s = class_sel_for((cx_class_t *)cls, "automaticallyNotifiesObserversOf", key);
    return s ? ((BOOL (*)(id, SEL))objc_msgSend)(cls, s) : YES;
}

/* +keyPathsForValuesAffectingValueForKey: padrão: +keyPathsForValuesAffecting<Chave>, senão o conjunto vazio */
static id kvo_affecting(id cls, SEL c, id key) {
    (void)c;
    SEL s = class_sel_for((cx_class_t *)cls, "keyPathsForValuesAffecting", key);
    id r = s ? ((id (*)(id, SEL))objc_msgSend)(cls, s) : 0;
    return r ? r : MSG0(id, cls_named("NSSet"), "set");
}

/* o IMP sem a interceptação do KVO (os proxies de coleção chamam o acessor original dentro do will/did deles,
 * como o Cocoa chama o da classe original e não o do NSKVONotifying_*) */
IMP cx_kvo_original_imp(id obj, SEL s) {
    if (!obj || !s) return 0;
    cx_class_t *isa = object_getClass(obj);
    void *m = class_getInstanceMethod(isa, s);
    if (!m) return 0;
    IMP imp = method_getImplementation(m);
    if (!is_tramp(imp)) return imp;
    lock();
    kvo_hook_t *h = hook_for(isa, s);
    IMP o = h ? h->orig : 0;
    unlock();
    return o;
}

void cx_kvo_colecao_init(cx_class_t *ob);

void cx_kvo_init(cx_class_t *ob) {
    cx_kvo_colecao_init(ob);
    cx_add_method(ob, "addObserver:forKeyPath:options:context:", (void *)cx_kvo_add);
    cx_add_method(ob, "removeObserver:forKeyPath:", (void *)cx_kvo_remove);
    cx_add_method(ob, "removeObserver:forKeyPath:context:", (void *)cx_kvo_remove_ctx);
    cx_add_method(ob, "willChangeValueForKey:", (void *)kvo_will);
    cx_add_method(ob, "didChangeValueForKey:", (void *)kvo_did);
    cx_add_method(ob, "willChange:valuesAtIndexes:forKey:", (void *)kvo_will_idx);
    cx_add_method(ob, "didChange:valuesAtIndexes:forKey:", (void *)kvo_did_idx);
    cx_add_method(ob, "willChangeValueForKey:withSetMutation:usingObjects:", (void *)kvo_will_set);
    cx_add_method(ob, "didChangeValueForKey:withSetMutation:usingObjects:", (void *)kvo_did_set);
    cx_add_method(ob, "observationInfo", (void *)kvo_info);
    cx_add_cmethod(ob, "automaticallyNotifiesObserversForKey:", (void *)kvo_auto);
    cx_add_cmethod(ob, "keyPathsForValuesAffectingValueForKey:", (void *)kvo_affecting);
}
