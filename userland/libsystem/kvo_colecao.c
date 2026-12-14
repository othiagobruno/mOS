/*
 * mOS libSystem — proxies de coleção do KVC: -mutableArrayValueForKey:, -mutableSetValueForKey:,
 * -mutableOrderedSetValueForKey: (e as variantes ...ForKeyPath:) do NSObject.
 *
 * O proxy é um objeto que se passa pela coleção (isKindOfClass: NSArray/NSMutableArray, NSSet/NSMutableSet ou
 * NSOrderedSet/NSMutableOrderedSet). A leitura vai para o valor atual da chave (valueForKey:; o que o proxy não
 * implementa vai por forwardingTargetForSelector:). A escrita segue a ordem de busca do Cocoa:
 *  A. métodos de mutação do objeto: insertObject:in<Chave>AtIndex: ou insert<Chave>:atIndexes: mais
 *     removeObjectFrom<Chave>AtIndex: ou remove<Chave>AtIndexes: (replace... se houver); para conjunto,
 *     add<Chave>Object:/add<Chave>: mais remove<Chave>Object:/remove<Chave>: (intersect<Chave>: se houver). A
 *     notificação de KVO vem da interceptação desses métodos (kvo.c), com kind 2/3/4 e os índices;
 *  B. senão set<Chave>: com uma cópia mutável alterada (o observador recebe kind 1);
 *  C. senão a coleção mutável que valueForKey: devolve (a variável de instância) é alterada no lugar, entre
 *     will/didChange:valuesAtIndexes:forKey: ou will/didChangeValueForKey:withSetMutation:usingObjects:.
 * Conferido contra a Foundation do macOS por tools/kvo_hosttest.sh.
 *
 * A classe do proxy é criada em tempo de execução (objc_allocateClassPair) na primeira chamada.
 */
#include "objc.h"
#include "libc.h"
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
extern cx_class_t *objc_allocateClassPair(cx_class_t *super, const char *name, u64 extra);
extern void objc_registerClassPair(cx_class_t *c);
extern BOOL class_addMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
extern id class_createInstance(cx_class_t *c, u64 extra);
extern void *object_getIndexedIvars(id o);
extern void *class_getInstanceMethod(cx_class_t *c, SEL s);
extern IMP method_getImplementation(void *m);
extern cx_class_t *objc_lookUpClass(const char *name);
extern cx_class_t *class_getSuperclass(cx_class_t *c);

enum { P_ARRAY, P_SET, P_OSET };
enum { MODE_ACC, MODE_SET, MODE_IVAR };
enum { K_INSERTION = 2, K_REMOVAL = 3, K_REPLACEMENT = 4 };
enum { M_UNION = 1, M_MINUS = 2, M_INTERSECT = 3, M_SET = 4 };

typedef struct {
    id target, key;
    int kind, mode;
    /* lista: inserção/remoção/troca, um e vários; conjunto: add1/addN, del1/delN, isect */
    SEL ins1, insn, rem1, remn, rep1, repn, setter;
} kvp_t;

static cx_class_t *k_arr, *k_set, *k_oset;
static volatile int k_lk;

static id cls(const char *n) { return (id)cx_class_named(n); }
static kvp_t *st(id p) { return (kvp_t *)object_getIndexedIvars(p); }
static BOOL responds(id o, SEL s) { return s && MSG(BOOL, o, "respondsToSelector:", s); }

static SEL sel_fmt(const char *fmt, const char *cap) {
    char nm[400];
    snprintf(nm, sizeof nm, fmt, cap, cap);
    return sel_registerName(nm);
}

static id cur(id p) { kvp_t *s = st(p); return MSG(id, s->target, "valueForKey:", s->key); }
static u64 cur_count(id p) { id c = cur(p); return c ? MSG0(u64, c, "count") : 0; }

/* ---- chamadas ao acessor original (sem a notificação do kvo.c: quem notifica é o will/did do proxy) */
IMP cx_kvo_original_imp(id obj, SEL s);
static void call_o(id t, SEL s, id o) { IMP f = cx_kvo_original_imp(t, s); if (f) ((void (*)(id, SEL, id))f)(t, s, o); }
static void call_oo(id t, SEL s, id a, id b) { IMP f = cx_kvo_original_imp(t, s); if (f) ((void (*)(id, SEL, id, id))f)(t, s, a, b); }
static void call_oi(id t, SEL s, id o, u64 i) { IMP f = cx_kvo_original_imp(t, s); if (f) ((void (*)(id, SEL, id, u64))f)(t, s, o, i); }
static void call_io(id t, SEL s, u64 i, id o) { IMP f = cx_kvo_original_imp(t, s); if (f) ((void (*)(id, SEL, u64, id))f)(t, s, i, o); }
static void call_i(id t, SEL s, u64 i) { IMP f = cx_kvo_original_imp(t, s); if (f) ((void (*)(id, SEL, u64))f)(t, s, i); }

#define NOT_FOUND ((u64)-1 >> 1)
static u64 ix_first(id ix) { return MSG0(u64, ix, "firstIndex"); }
static u64 ix_last(id ix) { return MSG0(u64, ix, "lastIndex"); }
static u64 ix_next(id ix, u64 i) { return MSG(u64, ix, "indexGreaterThanIndex:", i); }
static u64 ix_prev(id ix, u64 i) { return MSG(u64, ix, "indexLessThanIndex:", i); }
static id ix1(u64 i) { return MSG(id, cls("NSIndexSet"), "indexSetWithIndex:", i); }
static id ix0(void) { return MSG0(id, cls("NSIndexSet"), "indexSet"); }
static id arr1(id o) { return MSG(id, cls("NSArray"), "arrayWithObject:", o); }
static id arr0(void) { return MSG0(id, cls("NSArray"), "array"); }
static id set1(id o) { return MSG(id, cls("NSSet"), "setWithObject:", o); }

/* ---- operações de lista (NSArray e NSOrderedSet): uma notificação por operação */
static id mcopy(id p) {
    id c = cur(p);
    if (c) return MSG0(id, c, "mutableCopy");
    return MSG0(id, MSG0(id, cls(st(p)->kind == P_OSET ? "NSMutableOrderedSet" : "NSMutableArray"), "alloc"), "init");
}
static void store(id p, id m) { kvp_t *s = st(p); call_o(s->target, s->setter, m); }

enum { L_INS = K_INSERTION, L_REM = K_REMOVAL, L_REP = K_REPLACEMENT };
/* faz a mudança no objeto, pelo caminho do modo (A, B ou C) */
static void l_perform(id p, int op, id idx, id objs) {
    kvp_t *s = st(p);
    id t = s->target;
    if (!MSG0(u64, idx, "count")) return;
    if (s->mode == MODE_ACC) {
        u64 j = 0;
        switch (op) {
        case L_INS:
            if (s->insn) { call_oo(t, s->insn, objs, idx); break; }
            for (u64 i = ix_first(idx); i != NOT_FOUND; i = ix_next(idx, i)) call_oi(t, s->ins1, MSG(id, objs, "objectAtIndex:", j++), i);
            break;
        case L_REM:
            if (s->remn) { call_o(t, s->remn, idx); break; }
            for (u64 i = ix_last(idx); i != NOT_FOUND; i = ix_prev(idx, i)) call_i(t, s->rem1, i);
            break;
        case L_REP:
            if (s->repn) { call_oo(t, s->repn, idx, objs); break; }
            for (u64 i = ix_first(idx); i != NOT_FOUND; i = ix_next(idx, i)) {
                id o = MSG(id, objs, "objectAtIndex:", j++);
                if (s->rep1) { call_io(t, s->rep1, i, o); continue; }
                if (s->remn) call_o(t, s->remn, ix1(i)); else call_i(t, s->rem1, i);
                if (s->insn) call_oo(t, s->insn, arr1(o), ix1(i)); else call_oi(t, s->ins1, o, i);
            }
            break;
        }
        return;
    }
    id c = s->mode == MODE_SET ? mcopy(p) : cur(p);
    if (c) {
        if (op == L_INS) MSG(void, c, "insertObjects:atIndexes:", objs, idx);
        else if (op == L_REM) MSG(void, c, "removeObjectsAtIndexes:", idx);
        else MSG(void, c, "replaceObjectsAtIndexes:withObjects:", idx, objs);
    }
    if (s->mode == MODE_SET) { store(p, c); objc_release(c); }
}
static void l_change(id p, int op, id idx, id objs) {
    kvp_t *s = st(p);
    if (!idx || (op != L_REM && !objs)) return;
    MSG(void, s->target, "willChange:valuesAtIndexes:forKey:", (u64)op, idx, s->key);
    l_perform(p, op, idx, objs);
    MSG(void, s->target, "didChange:valuesAtIndexes:forKey:", (u64)op, idx, s->key);
}

static BOOL is_oset(id p) { return st(p)->kind == P_OSET; }
static BOOL contains(id p, id o) { id c = cur(p); return c && MSG(BOOL, c, "containsObject:", o); }

/* métodos do proxy de lista */
static u64 pl_count(id p, SEL c) { (void)c; return cur_count(p); }
static id pl_at(id p, SEL c, u64 i) { (void)c; return MSG(id, cur(p), "objectAtIndex:", i); }
/* no conjunto ordenado, objeto repetido vira uma inserção com índices vazios (como no Cocoa) */
static void pl_insert(id p, SEL c, id o, u64 i) {
    (void)c;
    if (is_oset(p) && contains(p, o)) l_change(p, L_INS, ix0(), arr0());
    else l_change(p, L_INS, ix1(i), arr1(o));
}
static void pl_add(id p, SEL c, id o) { (void)c; pl_insert(p, 0, o, cur_count(p)); }
static void pl_remove_at(id p, SEL c, u64 i) { (void)c; l_change(p, L_REM, ix1(i), 0); }
static void pl_remove_last(id p, SEL c) { (void)c; u64 n = cur_count(p); if (n) l_change(p, L_REM, ix1(n - 1), 0); }
static void pl_replace(id p, SEL c, u64 i, id o) { (void)c; l_change(p, L_REP, ix1(i), arr1(o)); }
static void pl_set_sub(id p, SEL c, id o, u64 i) {
    (void)c;
    if (i == cur_count(p)) pl_add(p, 0, o);
    else l_change(p, L_REP, ix1(i), arr1(o));
}
static void pl_insert_n(id p, SEL c, id objs, id idx) { (void)c; l_change(p, L_INS, idx, objs); }
static void pl_remove_n(id p, SEL c, id idx) { (void)c; l_change(p, L_REM, idx, 0); }
static void pl_replace_n(id p, SEL c, id idx, id objs) { (void)c; l_change(p, L_REP, idx, objs); }
/* addObjectsFromArray: e removeAllObjects vão um a um (o Cocoa manda uma notificação por objeto) */
static void pl_add_all(id p, SEL c, id a) {
    (void)c;
    u64 n = a ? MSG0(u64, a, "count") : 0;
    for (u64 i = 0; i < n; i++) pl_add(p, 0, MSG(id, a, "objectAtIndex:", i));
}
static void pl_remove_all(id p, SEL c) { (void)c; for (u64 n = cur_count(p); n; n--) l_change(p, L_REM, ix1(n - 1), 0); }
/* removeObjectsInRange: tira o primeiro do intervalo `len` vezes (como o NSMutableArray do Cocoa) */
static void pl_remove_range(id p, SEL c, u64 loc, u64 len) { (void)c; for (u64 k = 0; k < len; k++) l_change(p, L_REM, ix1(loc), 0); }
/* índices dos elementos iguais a `o` (ou contidos em `a`) */
static id matching_idx(id p, id o, id a) {
    id c = cur(p);
    id ix = MSG0(id, cls("NSMutableIndexSet"), "indexSet");
    u64 n = c ? MSG0(u64, c, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id x = MSG(id, c, "objectAtIndex:", i);
        if (a ? MSG(BOOL, a, "containsObject:", x) : MSG(BOOL, x, "isEqual:", o)) MSG(void, ix, "addIndex:", i);
    }
    return ix;
}
/* removeObject:/removeObjectsInArray: tiram de trás para a frente, um índice por notificação */
static void remove_each(id p, id ix) {
    for (u64 i = ix_last(ix); i != NOT_FOUND; i = ix_prev(ix, i)) l_change(p, L_REM, ix1(i), 0);
}
static void pl_remove_obj(id p, SEL c, id o) { (void)c; remove_each(p, matching_idx(p, o, 0)); }
static void pl_remove_in(id p, SEL c, id a) { (void)c; if (a) remove_each(p, matching_idx(p, 0, a)); }
static void pl_set_array(id p, SEL c, id a) {
    (void)c;
    pl_remove_all(p, 0);
    pl_add_all(p, 0, a);
}

/* ---- operações de conjunto: uma notificação por operação */
static void s_perform(id p, int mut, id objs) {
    kvp_t *s = st(p);
    id t = s->target;
    if (s->mode == MODE_ACC) {
        id cs = cur(p);
        id sai = 0, entra = 0;
        switch (mut) {
        case M_UNION: entra = objs; break;
        case M_MINUS: sai = objs; break;
        case M_INTERSECT:
            if (s->rep1) { call_o(t, s->rep1, objs); return; }
            sai = MSG(id, cls("NSMutableSet"), "setWithSet:", cs ? cs : MSG0(id, cls("NSSet"), "set"));
            MSG(void, sai, "minusSet:", objs);
            break;
        case M_SET:
            sai = MSG(id, cls("NSMutableSet"), "setWithSet:", cs ? cs : MSG0(id, cls("NSSet"), "set"));
            MSG(void, sai, "minusSet:", objs);
            entra = MSG(id, cls("NSMutableSet"), "setWithSet:", objs);
            if (cs) MSG(void, entra, "minusSet:", cs);
            break;
        }
        if (sai && MSG0(u64, sai, "count")) {
            if (s->remn) call_o(t, s->remn, sai);
            else { id all = MSG0(id, sai, "allObjects"); u64 n = MSG0(u64, all, "count"); for (u64 i = 0; i < n; i++) call_o(t, s->rem1, MSG(id, all, "objectAtIndex:", i)); }
        }
        if (entra && MSG0(u64, entra, "count")) {
            if (s->insn) call_o(t, s->insn, entra);
            else { id all = MSG0(id, entra, "allObjects"); u64 n = MSG0(u64, all, "count"); for (u64 i = 0; i < n; i++) call_o(t, s->ins1, MSG(id, all, "objectAtIndex:", i)); }
        }
        return;
    }
    const char *op = mut == M_UNION ? "unionSet:" : mut == M_MINUS ? "minusSet:" : mut == M_INTERSECT ? "intersectSet:" : "setSet:";
    id c = cur(p);
    if (s->mode == MODE_SET) c = c ? MSG0(id, c, "mutableCopy") : MSG0(id, MSG0(id, cls("NSMutableSet"), "alloc"), "init");
    if (c) MSG(void, c, op, objs);
    if (s->mode == MODE_SET) { store(p, c); objc_release(c); }
}
static void s_change(id p, int mut, id objs) {
    kvp_t *s = st(p);
    if (!objs) return;
    MSG(void, s->target, "willChangeValueForKey:withSetMutation:usingObjects:", s->key, (u64)mut, objs);
    s_perform(p, mut, objs);
    MSG(void, s->target, "didChangeValueForKey:withSetMutation:usingObjects:", s->key, (u64)mut, objs);
}

static u64 ps_count(id p, SEL c) { (void)c; return cur_count(p); }
static id ps_member(id p, SEL c, id o) { (void)c; id s = cur(p); return s ? MSG(id, s, "member:", o) : 0; }
static void ps_add(id p, SEL c, id o) { (void)c; if (o) s_change(p, M_UNION, set1(o)); }
static void ps_remove(id p, SEL c, id o) { (void)c; if (o) s_change(p, M_MINUS, set1(o)); }
static void ps_add_all(id p, SEL c, id a) { (void)c; if (a) s_change(p, M_UNION, MSG(id, cls("NSSet"), "setWithArray:", a)); }
static void ps_union(id p, SEL c, id o) { (void)c; s_change(p, M_UNION, o); }
static void ps_minus(id p, SEL c, id o) { (void)c; s_change(p, M_MINUS, o); }
static void ps_intersect(id p, SEL c, id o) { (void)c; s_change(p, M_INTERSECT, o); }
static void ps_set_set(id p, SEL c, id o) { (void)c; s_change(p, M_SET, o ? o : MSG0(id, cls("NSSet"), "set")); }
static void ps_remove_all(id p, SEL c) {
    (void)c;
    id cs = cur(p);
    s_change(p, M_MINUS, MSG(id, cls("NSSet"), "setWithSet:", cs ? cs : MSG0(id, cls("NSSet"), "set")));
}

/* ---- comum */
static id px_fwd(id p, SEL c, SEL s) { (void)c; (void)s; return cur(p); }
static id px_desc(id p, SEL c) { (void)c; id v = cur(p); return v ? MSG0(id, v, "description") : cx_str("(null)"); }
static BOOL px_equal(id p, SEL c, id o) { (void)c; id v = cur(p); return o == p || (v && MSG(BOOL, v, "isEqual:", o)); }
static u64 px_hash(id p, SEL c) { (void)c; id v = cur(p); return v ? MSG0(u64, v, "hash") : 0; }
static BOOL px_kind(id p, SEL c, id k) {
    (void)c;
    kvp_t *s = st(p);
    const char *a = s->kind == P_ARRAY ? "NSArray" : s->kind == P_SET ? "NSSet" : "NSOrderedSet";
    const char *b = s->kind == P_ARRAY ? "NSMutableArray" : s->kind == P_SET ? "NSMutableSet" : "NSMutableOrderedSet";
    if (k == cls(a) || k == cls(b)) return YES;
    cx_class_t *x = object_getClass(p);
    for (; x; x = class_getSuperclass(x)) if ((id)x == k) return YES;
    return NO;
}
static BOOL px_responds(id p, SEL c, SEL s) {
    (void)c;
    if (class_getInstanceMethod(object_getClass(p), s)) return YES;
    id v = cur(p);
    return v && MSG(BOOL, v, "respondsToSelector:", s);
}
static void px_dealloc(id p, SEL c) {
    kvp_t *s = st(p);
    if (s->target) objc_release(s->target);
    if (s->key) objc_release(s->key);
    s->target = s->key = 0;
    void *m = class_getInstanceMethod(cx_class_named("NSObject"), c);
    if (m) ((void (*)(id, SEL))method_getImplementation(m))(p, c);
}

static void addm(cx_class_t *k, const char *s, void *imp, const char *t) { class_addMethod(k, sel_registerName(s), (IMP)imp, t); }

static cx_class_t *make_class(const char *name, int kind) {
    cx_class_t *k = objc_lookUpClass(name);
    if (k) return k;
    k = objc_allocateClassPair(cx_class_named("NSObject"), name, 0);
    if (!k) return objc_lookUpClass(name);
    addm(k, "forwardingTargetForSelector:", (void *)px_fwd, "@@::");
    addm(k, "description", (void *)px_desc, "@@:");
    addm(k, "isEqual:", (void *)px_equal, "c@:@");
    addm(k, "hash", (void *)px_hash, "Q@:");
    addm(k, "isKindOfClass:", (void *)px_kind, "c@:#");
    addm(k, "respondsToSelector:", (void *)px_responds, "c@::");
    addm(k, "dealloc", (void *)px_dealloc, "v@:");
    if (kind == P_SET) {
        addm(k, "count", (void *)ps_count, "Q@:");
        addm(k, "member:", (void *)ps_member, "@@:@");
        addm(k, "addObject:", (void *)ps_add, "v@:@");
        addm(k, "removeObject:", (void *)ps_remove, "v@:@");
        addm(k, "addObjectsFromArray:", (void *)ps_add_all, "v@:@");
        addm(k, "unionSet:", (void *)ps_union, "v@:@");
        addm(k, "minusSet:", (void *)ps_minus, "v@:@");
        addm(k, "intersectSet:", (void *)ps_intersect, "v@:@");
        addm(k, "setSet:", (void *)ps_set_set, "v@:@");
        addm(k, "removeAllObjects", (void *)ps_remove_all, "v@:");
    } else {
        addm(k, "count", (void *)pl_count, "Q@:");
        addm(k, "objectAtIndex:", (void *)pl_at, "@@:Q");
        addm(k, "objectAtIndexedSubscript:", (void *)pl_at, "@@:Q");
        addm(k, "addObject:", (void *)pl_add, "v@:@");
        addm(k, "insertObject:atIndex:", (void *)pl_insert, "v@:@Q");
        addm(k, "removeObjectAtIndex:", (void *)pl_remove_at, "v@:Q");
        addm(k, "removeLastObject", (void *)pl_remove_last, "v@:");
        addm(k, "replaceObjectAtIndex:withObject:", (void *)pl_replace, "v@:Q@");
        addm(k, "setObject:atIndexedSubscript:", (void *)pl_set_sub, "v@:@Q");
        addm(k, "insertObjects:atIndexes:", (void *)pl_insert_n, "v@:@@");
        addm(k, "removeObjectsAtIndexes:", (void *)pl_remove_n, "v@:@");
        addm(k, "replaceObjectsAtIndexes:withObjects:", (void *)pl_replace_n, "v@:@@");
        addm(k, "addObjectsFromArray:", (void *)pl_add_all, "v@:@");
        addm(k, "removeAllObjects", (void *)pl_remove_all, "v@:");
        addm(k, "removeObjectsInRange:", (void *)pl_remove_range, "v@:{_NSRange=QQ}");
        addm(k, "removeObject:", (void *)pl_remove_obj, "v@:@");
        addm(k, "removeObjectsInArray:", (void *)pl_remove_in, "v@:@");
        if (kind == P_ARRAY) addm(k, "setArray:", (void *)pl_set_array, "v@:@");
    }
    objc_registerClassPair(k);
    return k;
}

static void classes(void) {
    if (k_arr) return;
    while (__sync_lock_test_and_set(&k_lk, 1)) ;
    if (!k_arr) {
        k_set = make_class("__mOSKVCMutableSet", P_SET);
        k_oset = make_class("__mOSKVCMutableOrderedSet", P_OSET);
        __sync_synchronize();
        k_arr = make_class("__mOSKVCMutableArray", P_ARRAY);
    }
    __sync_lock_release(&k_lk);
}

static id make_proxy(id self, id key, int kind) {
    if (!self || !key) return 0;
    classes();
    cx_class_t *k = kind == P_ARRAY ? k_arr : kind == P_SET ? k_set : k_oset;
    if (!k) return 0;
    id p = class_createInstance(k, sizeof(kvp_t));
    if (!p) return 0;
    kvp_t *s = st(p);
    memset(s, 0, sizeof *s);
    s->target = objc_retain(self);
    s->key = MSG0(id, key, "copy");
    s->kind = kind;
    const char *kc = cx_cstr(key);
    char cap[160];
    snprintf(cap, sizeof cap, "%c%s", kc && *kc ? toupper((u8)kc[0]) : 0, kc && *kc ? kc + 1 : "");
    if (kind == P_SET) {
        s->ins1 = sel_fmt("add%sObject:", cap); s->insn = sel_fmt("add%s:", cap);
        s->rem1 = sel_fmt("remove%sObject:", cap); s->remn = sel_fmt("remove%s:", cap);
        s->rep1 = sel_fmt("intersect%s:", cap);
    } else {
        s->ins1 = sel_fmt("insertObject:in%sAtIndex:", cap); s->insn = sel_fmt("insert%s:atIndexes:", cap);
        s->rem1 = sel_fmt("removeObjectFrom%sAtIndex:", cap); s->remn = sel_fmt("remove%sAtIndexes:", cap);
        s->rep1 = sel_fmt("replaceObjectIn%sAtIndex:withObject:", cap); s->repn = sel_fmt("replace%sAtIndexes:with%s:", cap);
    }
    s->setter = sel_fmt("set%s:", cap);
    if (!responds(self, s->ins1)) s->ins1 = 0;
    if (!responds(self, s->insn)) s->insn = 0;
    if (!responds(self, s->rem1)) s->rem1 = 0;
    if (!responds(self, s->remn)) s->remn = 0;
    if (!responds(self, s->rep1)) s->rep1 = 0;
    if (s->repn && !responds(self, s->repn)) s->repn = 0;
    if ((s->ins1 || s->insn) && (s->rem1 || s->remn)) s->mode = MODE_ACC;
    else if (responds(self, s->setter)) s->mode = MODE_SET;
    else s->mode = MODE_IVAR;
    return objc_autorelease(p);
}

static id o_mav(id self, SEL c, id key) { (void)c; return make_proxy(self, key, P_ARRAY); }
static id o_msv(id self, SEL c, id key) { (void)c; return make_proxy(self, key, P_SET); }
static id o_mosv(id self, SEL c, id key) { (void)c; return make_proxy(self, key, P_OSET); }

/* ...ForKeyPath: o proxy é do último componente, no objeto que o resto do caminho alcança */
static id by_path(id self, id path, const char *forkey, const char *forpath) {
    const char *p = path ? cx_cstr(path) : 0;
    const char *dot = p ? strchr(p, '.') : 0;
    if (!dot) return MSG(id, self, forkey, path);
    char buf[200];
    u64 n = (u64)(dot - p) < sizeof buf - 1 ? (u64)(dot - p) : sizeof buf - 1;
    memcpy(buf, p, n); buf[n] = 0;
    id mid = MSG(id, self, "valueForKey:", cx_str(buf));
    return mid ? MSG(id, mid, forpath, cx_str(dot + 1)) : 0;
}
static id o_mavp(id self, SEL c, id path) { (void)c; return by_path(self, path, "mutableArrayValueForKey:", "mutableArrayValueForKeyPath:"); }
static id o_msvp(id self, SEL c, id path) { (void)c; return by_path(self, path, "mutableSetValueForKey:", "mutableSetValueForKeyPath:"); }
static id o_mosvp(id self, SEL c, id path) { (void)c; return by_path(self, path, "mutableOrderedSetValueForKey:", "mutableOrderedSetValueForKeyPath:"); }

void cx_kvo_colecao_init(cx_class_t *ob) {
    cx_add_method(ob, "mutableArrayValueForKey:", (void *)o_mav);
    cx_add_method(ob, "mutableSetValueForKey:", (void *)o_msv);
    cx_add_method(ob, "mutableOrderedSetValueForKey:", (void *)o_mosv);
    cx_add_method(ob, "mutableArrayValueForKeyPath:", (void *)o_mavp);
    cx_add_method(ob, "mutableSetValueForKeyPath:", (void *)o_msvp);
    cx_add_method(ob, "mutableOrderedSetValueForKeyPath:", (void *)o_mosvp);
}
