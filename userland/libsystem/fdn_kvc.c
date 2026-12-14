/*
 * mOS libSystem — KVC de coleção da Foundation: -[NSArray/NSSet/NSOrderedSet valueForKey:] (mapeia) e
 * -valueForKeyPath: com os operadores (@count, @sum, @avg, @min, @max, @unionOfObjects, @distinctUnionOfObjects,
 * @unionOfArrays, @distinctUnionOfArrays, @distinctUnionOfSets), -[NSObject valueForKeyPath:] que entrega o resto
 * do caminho ao objeto do meio (é assim que "pedidos.@sum.valor" chega ao array), -[NSDictionary valueForKey:] com
 * a regra do '@' e -[NSNull valueForKey:]. A lógica está em fdn_kvc_core.c (testada no host contra o macOS por
 * tools/fdn_pred_hosttest.sh); aqui ficam a tabela fv_ops sobre os objetos de verdade, que o NSPredicate
 * (fdn_predicate.c) usa também, e o registro dos métodos.
 */
#include "foundation.h"
#include "libc.h"
#include "fdn_pred_core.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
u32 arc4random(void);
id objc_msgSend_stret(id self, SEL op, ...);
/* NSDecimal tem 20 bytes: volta por ponteiro oculto (objc_msgSend_stret) */
static nsdec_t dec_value(id o) { return ((nsdec_t (*)(id, SEL))objc_msgSend_stret)(o, sel_registerName("decimalValue")); }

typedef struct { u64 loc, len; } rng_t;
static id cls(const char *n) { return (id)cx_class_named(n); }
extern char kvc_true __asm__("__kCFBooleanTrue");
extern char kvc_false __asm__("__kCFBooleanFalse");

static cx_class_t *k_num, *k_dec, *k_str, *k_arr, *k_set, *k_oset, *k_dict, *k_date, *k_null;
static cx_class_t *k_set_exact[3], *k_dict_exact[2];
static void classes(void) {
    if (k_num) return;
    k_dec = cx_class_named("NSDecimalNumber");
    k_str = cx_class_named("NSString"); k_arr = cx_class_named("NSArray"); k_set = cx_class_named("NSSet");
    k_oset = cx_class_named("NSOrderedSet"); k_dict = cx_class_named("NSDictionary"); k_date = cx_class_named("NSDate");
    k_null = cx_class_named("NSNull");
    k_set_exact[0] = k_set; k_set_exact[1] = cx_class_named("NSMutableSet"); k_set_exact[2] = cx_class_named("NSCountedSet");
    k_dict_exact[0] = k_dict; k_dict_exact[1] = cx_class_named("NSMutableDictionary");
    k_num = cx_class_named("NSNumber");
}
static int isk(id o, cx_class_t *k) { return o && k && cx_is_subclass(o->isa, k); }

/* ---------------------------------------------------------------- fv_ops sobre os objetos */
static int v_kind(fv_t v) {
    id o = v;
    classes();
    if (!o) return FV_NIL;
    if (isk(o, k_null)) return FV_NULL;
    if ((void *)o == (void *)&kvc_true || (void *)o == (void *)&kvc_false) return FV_BOOL;
    if (isk(o, k_num)) {
        if (!isk(o, k_dec)) { const char *t = MSG0(const char *, o, "objCType"); if (t && (t[0] == 'c' || t[0] == 'B') && o->isa == k_num) return FV_BOOL; }
        return FV_NUM;
    }
    if (isk(o, k_str)) return FV_STR;
    if (isk(o, k_arr)) return FV_ARRAY;
    if (isk(o, k_oset)) return FV_OSET;
    if (isk(o, k_set)) return FV_SET;
    if (isk(o, k_dict)) return FV_DICT;
    if (isk(o, k_date)) return FV_DATE;
    return FV_OBJ;
}
static int v_num(fv_t v, fnum_t *n) {
    id o = v;
    int k = v_kind(v);
    if (k != FV_NUM && k != FV_BOOL) return 0;
    memset(n, 0, sizeof *n);
    if (isk(o, k_dec)) { n->type = FN_DEC; n->dec = dec_value(o); n->d = fdn_dec_to_double(&n->dec); return 1; }
    const char *t = MSG0(const char *, o, "objCType");
    char c = t ? t[0] : 'q';
    if (c == 'd' || c == 'f') { n->type = c == 'f' ? FN_FLOAT : FN_DOUBLE; n->d = MSG0(double, o, "doubleValue"); return 1; }
    if (c == 'Q' || c == 'L') {
        n->u = MSG0(unsigned long long, o, "unsignedLongLongValue");
        if (n->u <= 0x7fffffffffffffffULL) { n->type = FN_INT; n->i = (long long)n->u; } else n->type = FN_UINT;
        n->d = (double)n->u;
        return 1;
    }
    n->type = FN_INT;
    n->i = MSG0(long long, o, "longLongValue");
    n->d = (double)n->i;
    return 1;
}
static int v_num_dec(fv_t v, nsdec_t *d) {
    id o = v;
    if (!o || !cx_responds(o->isa, sel_registerName("decimalValue"))) return 0;
    *d = dec_value(o);
    return 1;
}
static const char *v_utf8(fv_t v) { const char *s = v ? MSG0(const char *, (id)v, "UTF8String") : 0; return s ? s : ""; }
static double v_date(fv_t v) { return MSG0(double, (id)v, "timeIntervalSinceReferenceDate"); }
static size_t v_count(fv_t v) { return v ? (size_t)MSG0(u64, (id)v, "count") : 0; }
static int exact(id o, cx_class_t **ks, int n) { for (int i = 0; i < n; i++) if (ks[i] && o->isa == ks[i]) return 1; return 0; }
static fv_t v_at(fv_t v, size_t i) {
    id o = v;
    int k = v_kind(v);
    if (k == FV_ARRAY || k == FV_OSET) return MSG(id, o, "objectAtIndex:", (u64)i);
    if (k == FV_SET) {
        if (exact(o, k_set_exact, 3)) return ((nsset_t *)o)->items[i];
        return MSG(id, MSG0(id, o, "allObjects"), "objectAtIndex:", (u64)i);
    }
    if (k == FV_DICT) {
        if (exact(o, k_dict_exact, 2)) return ((nsdict_t *)o)->vals[i];
        id key = MSG(id, MSG0(id, o, "allKeys"), "objectAtIndex:", (u64)i);
        return MSG(id, o, "objectForKey:", key);
    }
    return 0;
}
static fv_t v_key_at(fv_t v, size_t i) {
    id o = v;
    if (exact(o, k_dict_exact, 2)) return ((nsdict_t *)o)->keys[i];
    return MSG(id, MSG0(id, o, "allKeys"), "objectAtIndex:", (u64)i);
}
static fv_t v_dict_get(fv_t d, fv_t key) { return d && key ? MSG(id, (id)d, "objectForKey:", (id)key) : 0; }
static fv_t v_vfk(fv_t obj, const char *key, ferr_t *e) { (void)e; return obj ? MSG(id, (id)obj, "valueForKey:", cx_str(key)) : 0; }
static fv_t v_vfkp(fv_t obj, const char *path, ferr_t *e) { (void)e; return obj ? MSG(id, (id)obj, "valueForKeyPath:", cx_str(path)) : 0; }
static int v_equal(fv_t a, fv_t b) { return a == b || (a && b && MSG(BOOL, (id)a, "isEqual:", (id)b)); }
static int v_compare(fv_t a, fv_t b, int *res) {
    int ka = v_kind(a), kb = v_kind(b);
    if (ka == FV_BOOL) ka = FV_NUM;
    if (kb == FV_BOOL) kb = FV_NUM;
    if (ka != kb || (ka != FV_NUM && ka != FV_STR && ka != FV_DATE && ka != FV_OBJ)) return 0;
    if (ka == FV_OBJ && !cx_responds(((id)a)->isa, sel_registerName("compare:"))) return 0;
    long r = MSG(long, (id)a, "compare:", (id)b);
    *res = r < 0 ? -1 : r > 0;
    return 1;
}
static fv_t v_fold(fv_t s, int opts) {
    u64 o = ((opts & FPO_C) ? 1 : 0) | ((opts & FPO_D) ? 128 : 0);   /* NSCaseInsensitiveSearch, NSDiacriticInsensitiveSearch */
    return MSG(id, (id)s, "stringByFoldingWithOptions:locale:", o, (id)0);
}
static int v_regex(fv_t s, fv_t pat, int opts, ferr_t *e) {
    (void)e;
    id full = MSG(id, cls("NSString"), "stringWithFormat:", cx_str("^(?:%@)$"), (id)pat);
    rng_t r = MSG(rng_t, (id)s, "rangeOfString:options:", full, (u64)(1024 | ((opts & FPO_C) ? 1 : 0)));
    return r.loc != (u64)0x7fffffffffffffffULL;
}
static fv_t v_case(fv_t s, int up) { return MSG0(id, (id)s, up ? "uppercaseString" : "lowercaseString"); }
static fv_t v_mk_str(const char *s, size_t n) { return cx_str_n(s, n); }
static fv_t v_mk_num(const fnum_t *n) {
    id N = cls("NSNumber");
    switch (n->type) {
    case FN_INT: return MSG(id, N, "numberWithLongLong:", n->i);
    case FN_UINT: return MSG(id, N, "numberWithUnsignedLongLong:", n->u);
    case FN_FLOAT: return MSG(id, N, "numberWithFloat:", (double)n->d);
    case FN_DEC: return MSG(id, cls("NSDecimalNumber"), "decimalNumberWithDecimal:", n->dec);
    default: return MSG(id, N, "numberWithDouble:", n->d);
    }
}
static fv_t v_mk_bool(int b) { return MSG(id, cls("NSNumber"), "numberWithBool:", (BOOL)(b != 0)); }
static fv_t v_mk_null(void) { return MSG0(id, cls("NSNull"), "null"); }
static fv_t v_mk_date(double d) { return MSG(id, cls("NSDate"), "dateWithTimeIntervalSinceReferenceDate:", d); }
static fv_t v_mk_coll(int kind, fv_t *items, size_t n) {
    id *v = malloc((n ? n : 1) * sizeof(id));
    size_t m = 0;
    for (size_t i = 0; i < n; i++) {
        if (items[i]) v[m++] = items[i];
        else if (kind == FV_ARRAY) v[m++] = v_mk_null();
    }
    const char *c = kind == FV_SET ? "NSSet" : kind == FV_OSET ? "NSOrderedSet" : "NSArray";
    const char *sel = kind == FV_SET ? "setWithObjects:count:" : kind == FV_OSET ? "orderedSetWithObjects:count:" : "arrayWithObjects:count:";
    id r = MSG(id, cls(c), sel, v, (u64)m);
    free(v);
    return r;
}
static fv_t v_mk_dict(fv_t *keys, fv_t *vals, size_t n) {
    return MSG(id, cls("NSDictionary"), "dictionaryWithObjects:forKeys:count:", (id *)vals, (id *)keys, (u64)n);
}
static fv_t v_retain(fv_t v) { return objc_retain(v); }
static void v_release(fv_t v) { objc_release(v); }
static char *v_describe(fv_t v) {
    const char *d = v ? v_utf8(MSG0(id, (id)v, "description")) : "nil";
    size_t n = strlen(d);
    char *r = malloc(n + 1);
    memcpy(r, d, n + 1);
    return r;
}
static fv_t v_perform(fv_t t, const char *sel, fv_t *a, int n, ferr_t *e) {
    id o = t;
    SEL s = sel_registerName(sel);
    if (!o) return 0;
    if (!cx_responds(o->isa, s) || n > 3) {
        fv_raise(e, "NSInvalidArgumentException", "-[%s %s]: unrecognized selector sent to instance", "NSObject", sel);
        return 0;
    }
    switch (n) {
    case 0: return ((id (*)(id, SEL))objc_msgSend)(o, s);
    case 1: return ((id (*)(id, SEL, id))objc_msgSend)(o, s, (id)a[0]);
    case 2: return ((id (*)(id, SEL, id, id))objc_msgSend)(o, s, (id)a[0], (id)a[1]);
    default: return ((id (*)(id, SEL, id, id, id))objc_msgSend)(o, s, (id)a[0], (id)a[1], (id)a[2]);
    }
}
static int v_custom(fv_t l, const char *sel, fv_t r, ferr_t *e) {
    SEL s = sel_registerName(sel);
    if (!l) return 0;
    if (!cx_responds(((id)l)->isa, s)) { fv_raise(e, "NSInvalidArgumentException", "-[NSObject %s]: unrecognized selector sent to instance", sel); return 0; }
    return ((BOOL (*)(id, SEL, id))objc_msgSend)((id)l, s, (id)r) != 0;
}
static double v_now(void) { return MSG0(double, cls("NSDate"), "timeIntervalSinceReferenceDate"); }
static double v_random(void) { return (double)arc4random() / 4294967296.0; }
static fv_t v_cast(fv_t v, const char *c, ferr_t *e) {
    cx_class_t *k = cx_class_named(c);
    if (!k) { fv_raise(e, "NSInvalidArgumentException", "CAST: classe desconhecida %s", c); return 0; }
    if (!v || cx_is_subclass(((id)v)->isa, k)) return v;
    fv_raise(e, "NSInvalidArgumentException", "CAST: não converte para %s", c);
    return 0;
}
/* blocos: o glue do NSPredicate guarda um fblk_t (bloco ou predicado de outra classe) */
typedef struct { int pred; id o; } fblk_t;
static void *blk_invoke(void *b) { return *(void **)((u8 *)b + 16); }
static int v_block_pred(void *blk, fv_t obj, fv_t vars) {
    fblk_t *f = blk;
    if (!f || !f->o) return 0;
    if (f->pred) return vars ? MSG(BOOL, f->o, "evaluateWithObject:substitutionVariables:", (id)obj, (id)vars)
                             : MSG(BOOL, f->o, "evaluateWithObject:", (id)obj);
    return ((BOOL (*)(void *, id, id))blk_invoke(f->o))(f->o, obj, vars) != 0;
}
static fv_t v_block_expr(void *blk, fv_t obj, fv_t *args, int n, fv_t ctx) {
    fblk_t *f = blk;
    if (!f || !f->o) return 0;
    id arr = v_mk_coll(FV_ARRAY, args, (size_t)n);
    if (f->pred) return MSG(id, f->o, "expressionValueWithObject:context:", (id)obj, (id)ctx);
    return ((id (*)(void *, id, id, id))blk_invoke(f->o))(f->o, obj, arr, ctx);
}

const fv_ops cx_fv_ops = {
    .kind = v_kind, .num = v_num, .num_dec = v_num_dec, .utf8 = v_utf8, .date = v_date, .count = v_count, .at = v_at,
    .dict_get = v_dict_get, .key_at = v_key_at, .value_for_key = v_vfk, .value_for_keypath = v_vfkp,
    .equal = v_equal, .compare = v_compare, .fold = v_fold, .regex = v_regex, .str_case = v_case,
    .mk_str = v_mk_str, .mk_num = v_mk_num, .mk_bool = v_mk_bool, .mk_null = v_mk_null, .mk_date = v_mk_date,
    .mk_coll = v_mk_coll, .mk_dict = v_mk_dict, .retain = v_retain, .release = v_release, .describe = v_describe,
    .perform = v_perform, .custom = v_custom, .now = v_now, .random = v_random, .cast = v_cast,
    .block_pred = v_block_pred, .block_expr = v_block_expr,
};

/* NSException a partir do erro do núcleo */
void cx_fv_raise(const ferr_t *e) {
    if (!e || !e->err) return;
    id x = MSG(id, cls("NSException"), "exceptionWithName:reason:userInfo:", cx_str(e->name ? e->name : "NSInvalidArgumentException"),
               cx_str(e->reason), (id)0);
    MSG0(void, x, "raise");
}

/* ---------------------------------------------------------------- métodos */
static IMP obj_vfk;   /* -[NSObject valueForKey:] */
static id coll_vfk(id s, SEL c, id key) {
    const char *k = key ? cx_cstr(key) : "";
    if (k[0] == '@') return ((id (*)(id, SEL, id))obj_vfk)(s, c, cx_str(k + 1));   /* "@count" é o -count da coleção */
    ferr_t e = {0};
    id r = fkvc_coll_key(&cx_fv_ops, s, k, &e);
    cx_fv_raise(&e);
    return r;
}
static id coll_vfkp(id s, SEL c, id path) {
    (void)c;
    ferr_t e = {0};
    id r = fkvc_coll_path(&cx_fv_ops, s, path ? cx_cstr(path) : "", &e);
    cx_fv_raise(&e);
    return r;
}
static void coll_set_vfk(id s, SEL c, id v, id key) {
    (void)c;
    u64 n = MSG0(u64, s, "count");
    id all = v_kind(s) == FV_SET ? MSG0(id, s, "allObjects") : s;
    for (u64 i = 0; i < n; i++) MSG(void, MSG(id, all, "objectAtIndex:", i), "setValue:forKey:", v, key);
}
static id obj_vfkp(id s, SEL c, id path) {
    (void)c;
    ferr_t e = {0};
    id r = fkvc_obj_path(&cx_fv_ops, s, path ? cx_cstr(path) : "", &e);
    cx_fv_raise(&e);
    return r;
}
static id dict_vfk(id s, SEL c, id key) {
    const char *k = key ? cx_cstr(key) : "";
    if (k[0] == '@') return ((id (*)(id, SEL, id))obj_vfk)(s, c, cx_str(k + 1));
    return key ? MSG(id, s, "objectForKey:", key) : 0;
}
static id null_vfk(id s, SEL c, id key) { (void)c; (void)key; return s; }

void cx_fdn_kvc_init(void) {
    classes();
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob || !k_arr || !k_set || !k_dict) return;
    obj_vfk = cx_lookup(ob, sel_registerName("valueForKey:"));
    cx_add_method(ob, "valueForKeyPath:", (void *)obj_vfkp);
    cx_class_t *colls[3] = { k_arr, k_set, k_oset };
    for (int i = 0; i < 3; i++) {
        if (!colls[i]) continue;
        cx_add_method(colls[i], "valueForKey:", (void *)coll_vfk);
        cx_add_method(colls[i], "valueForKeyPath:", (void *)coll_vfkp);
        cx_add_method(colls[i], "setValue:forKey:", (void *)coll_set_vfk);
    }
    cx_add_method(k_dict, "valueForKey:", (void *)dict_vfk);
    if (k_null) cx_add_method(k_null, "valueForKey:", (void *)null_vfk);
}
