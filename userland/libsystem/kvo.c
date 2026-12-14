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
 * Só o primeiro componente de um caminho "a.b" é interceptado. Setters cujo argumento é uma struct (CGRect...) não
 * são interceptados: só notificam por will/did. O objeto observado e o observador não são retidos (como no Cocoa).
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
typedef struct { id obj, obs, path, key; u64 opts; void *ctx; id *deps; int ndeps; } kvo_reg_t;
static kvo_reg_t *regs;                 /* na ordem de registro */
static int nregs, capregs;

typedef struct { cx_class_t *cls; SEL sel; IMP orig; id key; } kvo_hook_t;
static kvo_hook_t hooks[256];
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

/* o registro é afetado por uma mudança em `key`: é a chave dele ou uma das que ela depende */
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

/* fecho transitivo das chaves que afetam `key` (primeiro componente de cada caminho), sem a própria chave */
static int dependencies(id obj, id key, id *out, int max) {
    id cls = (id)object_getClass(obj);
    int n = 0;
    id fila[KVO_MAXDEPS + 1];
    int nf = 0, fi = 0;
    fila[nf++] = key;
    while (fi < nf) {
        id set = MSG(id, cls, "keyPathsForValuesAffectingValueForKey:", fila[fi++]);
        id all = set ? MSG0(id, set, "allObjects") : 0;
        u64 c = all ? MSG0(u64, all, "count") : 0;
        for (u64 i = 0; i < c; i++) {
            id d = first_key(MSG(id, all, "objectAtIndex:", i));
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

/* o registro recebe o kind da mudança só se observa exatamente a chave; dependentes e caminhos recebem kind 1 */
static int direct(const kvo_reg_t *r, id key) { return str_eq(r->path, key); }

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
        id v = value_of(obj, r->path);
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

/* cópia dos registros afetados (os observadores podem mexer na tabela durante a notificação) */
static int matching(id obj, id key, kvo_reg_t *out, int max) {
    int n = 0;
    lock();
    for (int i = 0; i < nregs && n < max; i++) if (regs[i].obj == obj && affected(&regs[i], key)) out[n++] = regs[i];
    unlock();
    return n;
}

static int still_registered(const kvo_reg_t *r) {
    int ok = 0;
    lock();
    for (int j = 0; j < nregs && !ok; j++)
        ok = regs[j].obj == r->obj && regs[j].obs == r->obs && regs[j].ctx == r->ctx && str_eq(regs[j].path, r->path);
    unlock();
    return ok;
}

static void notify(kvo_reg_t *r, id change) {
    MSG(void, r->obs, "observeValueForKeyPath:ofObject:change:context:", r->path, r->obj, change, r->ctx);
}

/* pilha de mudanças em curso: will guarda os valores antigos, did casa com o topo */
#define KVO_DEPTH 32
#define KVO_MAXOBS 16
static struct { id obj, key; kvo_change_t chg; int n; kvo_reg_t r[KVO_MAXOBS]; id old[KVO_MAXOBS]; } pend[KVO_DEPTH];
static int npend;

static void will_change(id self, id key, kvo_change_t *chg) {
    if (!self || !key) return;
    kvo_reg_t r[KVO_MAXOBS];
    int n = matching(self, key, r, KVO_MAXOBS);
    if (npend >= KVO_DEPTH) return;
    int slot = npend++;
    pend[slot].obj = self; pend[slot].key = objc_retain(key); pend[slot].n = n;
    pend[slot].chg = *chg;
    if (chg->indexes) objc_retain(chg->indexes);
    if (chg->added) objc_retain(chg->added);
    if (chg->removed) objc_retain(chg->removed);
    for (int i = 0; i < n; i++) {
        pend[slot].r[i] = r[i];
        int kind = direct(&r[i], key) ? chg->kind : K_SETTING;
        id ov = (r[i].opts & O_OLD) && wants_old(kind) ? objc_retain(snapshot(self, &r[i], key, chg, 0)) : 0;
        pend[slot].old[i] = ov;
        if (r[i].opts & O_PRIOR) notify(&r[i], change_dict(&r[i], key, chg, 0, ov, 1));
    }
}

static void did_change(id self, id key, int kind, int is_set) {
    if (!self || !key) return;
    int slot = -1;
    for (int i = npend - 1; i >= 0; i--)
        if (pend[i].obj == self && str_eq(pend[i].key, key) && pend[i].chg.kind == kind && pend[i].chg.is_set == is_set) { slot = i; break; }
    if (slot < 0) return;
    int n = pend[slot].n;
    kvo_reg_t r[KVO_MAXOBS];
    id old[KVO_MAXOBS];
    kvo_change_t chg = pend[slot].chg;
    id pkey = pend[slot].key;
    for (int i = 0; i < n; i++) { r[i] = pend[slot].r[i]; old[i] = pend[slot].old[i]; }
    for (int i = slot; i < npend - 1; i++) pend[i] = pend[i + 1];
    npend--;
    for (int i = n - 1; i >= 0; i--) {
        /* o observador pode ter saído entre o will e o did */
        if (still_registered(&r[i])) {
            int k = direct(&r[i], key) ? chg.kind : K_SETTING;
            id nv = (r[i].opts & O_NEW) && wants_new(k) ? snapshot(self, &r[i], key, &chg, 1) : 0;
            notify(&r[i], change_dict(&r[i], key, &chg, nv, old[i], 0));
        }
        if (old[i]) objc_release(old[i]);
    }
    if (chg.indexes) objc_release(chg.indexes);
    if (chg.added) objc_release(chg.added);
    if (chg.removed) objc_release(chg.removed);
    objc_release(pkey);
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

/* ---- interceptação do setter. Argumento escalar/ponteiro: chega em rdx (inteiro) ou xmm0 (ponto flutuante);
 * o trampolim recebe os dois e repassa ambos, com a mesma assinatura, ao IMP original. */
typedef void (*setter_t)(id, SEL, u64, u64, u64, u64, double, double);

static kvo_hook_t *hook_for(cx_class_t *cls, SEL s) {
    for (cx_class_t *c = cls; c; c = class_getSuperclass(c))
        for (int i = 0; i < nhooks; i++) if (hooks[i].cls == c && hooks[i].sel == s) return &hooks[i];
    return 0;
}

static void kvo_setter(id self, SEL s, u64 a, u64 b, u64 c, u64 d, double x, double y) {
    kvo_hook_t *h = hook_for(object_getClass(self), s);
    if (!h) return;
    IMP o = h->orig;
    id key = h->key;
    int obs = 0;
    lock();
    for (int i = 0; i < nregs && !obs; i++) obs = regs[i].obj == self && affected(&regs[i], key);
    unlock();
    if (obs && !auto_notifies(self, key)) obs = 0;
    if (obs) kvo_will(self, 0, key);
    ((setter_t)o)(self, s, a, b, c, d, x, y);
    if (obs) kvo_did(self, 0, key);
}

static void hook_setter(cx_class_t *isa, id key) {
    const char *k = cx_cstr(key);
    if (!k || !*k) return;
    char nm[170];
    snprintf(nm, sizeof nm, "set%c%s:", toupper((u8)k[0]), k + 1);
    SEL s = sel_registerName(nm);
    void *m = class_getInstanceMethod(isa, s);
    if (!m) return;
    IMP imp = method_getImplementation(m);
    if (imp == (IMP)kvo_setter) return;
    const char *t = method_getTypeEncoding(m);
    /* argumento: depois de "v<n>@<n>:<n>" */
    const char *p = t;
    for (int i = 0; p && *p && i < 3; i++) {
        while (*p && strchr("rnNoORV", *p)) p++;
        if (*p == '{' || *p == '(') return;
        p++;
        while (*p >= '0' && *p <= '9') p++;
    }
    while (p && *p && strchr("rnNoORV", *p)) p++;
    if (!p || *p == '{' || *p == '(' || *p == '[') return;
    /* a classe que define o método */
    cx_class_t *def = isa;
    for (cx_class_t *c = isa; c; c = class_getSuperclass(c)) {
        void *mc = class_getInstanceMethod(c, s);
        if (mc != m) break;
        def = c;
    }
    lock();
    if (nhooks >= (int)(sizeof hooks / sizeof hooks[0])) { unlock(); return; }
    hooks[nhooks].cls = def; hooks[nhooks].sel = s; hooks[nhooks].orig = imp; hooks[nhooks].key = objc_retain(key);
    nhooks++;
    unlock();
    class_replaceMethod(def, s, (IMP)kvo_setter, t);
}

void cx_kvo_add(id self, SEL c, id obs, id path, u64 opts, void *ctx) {
    (void)c;
    if (!self || !obs || !path) return;
    id key = objc_retain(first_key(path));
    id deps[KVO_MAXDEPS];
    int nd = dependencies(self, key, deps, KVO_MAXDEPS);
    id *dv = nd ? malloc((u64)nd * sizeof *dv) : 0;
    if (dv) memcpy(dv, deps, (u64)nd * sizeof *dv);
    else nd = 0;
    lock();
    if (nregs == capregs) {
        capregs = capregs ? capregs * 2 : 32;
        regs = realloc(regs, (u64)capregs * sizeof *regs);
    }
    regs[nregs].obj = self; regs[nregs].obs = obs; regs[nregs].path = objc_retain(path);
    regs[nregs].key = key; regs[nregs].opts = opts; regs[nregs].ctx = ctx;
    regs[nregs].deps = dv; regs[nregs].ndeps = nd;
    kvo_reg_t r = regs[nregs];
    nregs++;
    unlock();
    cx_class_t *isa = object_getClass(self);
    hook_setter(isa, key);
    for (int i = 0; i < nd; i++) hook_setter(isa, dv[i]);
    if (opts & O_INITIAL) {
        id ch = new_dict(K_SETTING);
        if (opts & O_NEW) { id v = value_of(self, path); put(ch, v ? v : nsnull(), NSKeyValueChangeNewKey); }
        notify(&r, ch);
    }
}

/* tira os registros que casam, mantendo a ordem dos outros; as strings são soltas fora da trava (o dealloc delas
 * passa por cx_kvo_forget) */
static void drop(id self, id obs, id path, void *ctx, int all_of_obj) {
    id dead[64];
    void *deadv[16];
    int nd, nv;
    do {
        nd = 0; nv = 0;
        lock();
        for (int i = nregs - 1; i >= 0 && nd + 2 + KVO_MAXDEPS <= 64 && nv < 16; i--) {
            int hit = all_of_obj ? regs[i].obj == self
                                 : regs[i].obj == self && regs[i].obs == obs && str_eq(regs[i].path, path) && (!ctx || regs[i].ctx == ctx);
            if (!hit) continue;
            dead[nd++] = regs[i].path; dead[nd++] = regs[i].key;
            for (int j = 0; j < regs[i].ndeps; j++) dead[nd++] = regs[i].deps[j];
            if (regs[i].deps) deadv[nv++] = regs[i].deps;
            memmove(&regs[i], &regs[i + 1], (u64)(nregs - i - 1) * sizeof *regs);
            nregs--;
            if (!all_of_obj) break;             /* sai um registro por chamada, o mais recente (como no Cocoa) */
        }
        unlock();
        for (int i = 0; i < nd; i++) objc_release(dead[i]);
        for (int i = 0; i < nv; i++) free(deadv[i]);
    } while (all_of_obj && (nd + 2 + KVO_MAXDEPS > 64 || nv >= 16));
}

void cx_kvo_remove_ctx(id self, SEL c, id obs, id path, void *ctx) { (void)c; drop(self, obs, path, ctx, 0); }
void cx_kvo_remove(id self, SEL c, id obs, id path) { cx_kvo_remove_ctx(self, c, obs, path, 0); }

/* o objeto observado morreu: os registros dele saem (chamado pelo dealloc do NSObject) */
void cx_kvo_forget(id self) {
    if (!nregs) return;
    drop(self, 0, 0, 0, 1);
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

void cx_kvo_init(cx_class_t *ob) {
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
