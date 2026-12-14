/*
 * mOS libSystem — NSPredicate, NSComparisonPredicate, NSCompoundPredicate e NSExpression completos sobre o núcleo
 * fdn_pred_core.c (gramática inteira do formato, predicateFormat/description como o macOS escreve, avaliação,
 * substituição de variáveis, igualdade), testado no host contra a Foundation do macOS por tools/fdn_pred_hosttest.sh.
 * As classes ficam definidas em foundation_more.c (o símbolo OBJC_CLASS_$_ é de lá); aqui os métodos são postos
 * por cima (o último cx_add_method de um seletor vale). Cada instância guarda um fp_node logo depois do isa.
 * Os valores passam pela tabela cx_fv_ops de fdn_kvc.c.
 */
#include "foundation.h"
#include "libc.h"
#include "fdn_pred_core.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void cx_object_free(id o);
void cx_kvo_forget(id o);
void *_Block_copy(const void *b);
const char *sel_getName(SEL s);
extern const fv_ops cx_fv_ops;
void cx_fv_raise(const ferr_t *e);
#define OPS (&cx_fv_ops)

static id cls(const char *n) { return (id)cx_class_named(n); }
static id ar(id o) { return objc_autorelease(o); }
typedef struct { cx_class_t *isa; fp_node *n; } pw_t;
#define NODE(o) (((pw_t *)(o))->n)
typedef struct { int pred; id o; } fblk_t;

static cx_class_t *k_pred, *k_cmp, *k_comp, *k_expr, *k_true, *k_false;
static void classes(void) {
    /* NSTruePredicate/NSFalsePredicate nascem depois (fdn_classes_sdk.c): procura de novo enquanto faltarem */
    if (!k_true) k_true = cx_class_named("NSTruePredicate");
    if (!k_false) k_false = cx_class_named("NSFalsePredicate");
    if (k_pred) return;
    k_cmp = cx_class_named("NSComparisonPredicate"); k_comp = cx_class_named("NSCompoundPredicate");
    k_expr = cx_class_named("NSExpression");
    k_pred = cx_class_named("NSPredicate");
}
static char *dup_c(const char *s) { size_t n = strlen(s); char *r = malloc(n + 1); memcpy(r, s, n + 1); return r; }

/* ---------------------------------------------------------------- nó <-> objeto */
static id wrap_in(cx_class_t *k, fp_node *n) {   /* fica com a referência de n */
    id o = cx_alloc_instance(k);
    NODE(o) = n;
    return ar(o);
}
static id wrap_pred(fp_node *n) {
    classes();
    if (!n) return 0;
    cx_class_t *k = k_pred;
    if (n->kind == FP_CMP && k_cmp) k = k_cmp;
    else if ((n->kind == FP_AND || n->kind == FP_OR || n->kind == FP_NOT) && k_comp) k = k_comp;
    else if (n->kind == FP_TRUE && k_true) k = k_true;
    else if (n->kind == FP_FALSE && k_false) k = k_false;
    return wrap_in(k, n);
}
static id wrap_expr(fp_node *n) { classes(); return n ? wrap_in(k_expr, n) : 0; }
/* o nó de um predicado; um predicado de outra classe (subclasse do app) vira um "bloco" que chama -evaluateWithObject: */
static fp_node *pred_node(id p) {
    classes();
    if (!p) return fp_new(FP_TRUE);
    if (k_true && cx_is_subclass(p->isa, k_true)) return fp_new(FP_TRUE);
    if (k_false && cx_is_subclass(p->isa, k_false)) return fp_new(FP_FALSE);
    if (cx_is_subclass(p->isa, k_pred) && NODE(p)) return fp_retain(NODE(p));
    fblk_t *f = malloc(sizeof *f);
    f->pred = 1; f->o = objc_retain(p);
    fp_node *n = fp_new(FP_BLOCK);
    n->blk = f;
    return n;
}
static fp_node *expr_node(id e) {
    classes();
    if (!e) return fp_const(OPS, 0);
    if (cx_is_subclass(e->isa, k_expr) && NODE(e)) return fp_retain(NODE(e));
    fblk_t *f = malloc(sizeof *f);
    f->pred = 1; f->o = objc_retain(e);
    fp_node *n = fp_new(FX_BLOCK);
    n->blk = f;
    return n;
}

/* ---------------------------------------------------------------- argumentos do formato */
#define MAXARG 64
static int args_va(const char *f, va_list ap, farg_t *out) {
    char conv[MAXARG];
    int lm[MAXARG];
    int n = fp_scan_args(f, conv, lm, MAXARG);
    if (n > MAXARG) n = MAXARG;
    for (int i = 0; i < n; i++) {
        memset(&out[i], 0, sizeof out[i]);
        out[i].conv = conv[i];
        switch (conv[i]) {
        case '@': case 'K': out[i].v = va_arg(ap, id); break;
        case 'd': out[i].i = lm[i] ? va_arg(ap, long long) : (long long)va_arg(ap, int); break;
        case 'u': out[i].u = lm[i] ? va_arg(ap, unsigned long long) : (unsigned long long)va_arg(ap, unsigned); break;
        case 'f': out[i].d = va_arg(ap, double); break;
        case 's': out[i].s = va_arg(ap, const char *); break;
        }
    }
    return n;
}
static int args_arr(const char *f, id arr, farg_t *out) {
    char conv[MAXARG];
    int lm[MAXARG];
    int n = fp_scan_args(f, conv, lm, MAXARG);
    if (n > MAXARG) n = MAXARG;
    u64 m = arr ? MSG0(u64, arr, "count") : 0;
    for (int i = 0; i < n; i++) {
        id v = (u64)i < m ? MSG(id, arr, "objectAtIndex:", (u64)i) : 0;
        memset(&out[i], 0, sizeof out[i]);
        out[i].conv = conv[i];
        if (conv[i] == '@' || conv[i] == 'K') out[i].v = v;
        else if (conv[i] == 's') out[i].s = v ? MSG0(const char *, v, "UTF8String") : 0;
        else if (v && cx_responds(v->isa, sel_registerName("doubleValue"))) {
            out[i].d = MSG0(double, v, "doubleValue");
            out[i].i = MSG0(long long, v, "longLongValue");
            out[i].u = (unsigned long long)out[i].i;
        }
    }
    return (u64)n > m ? (int)m : n;
}
static fp_node *parse_pred(const char *f, const farg_t *a, int n) {
    ferr_t e = {0};
    fp_node *p = fp_parse_predicate(OPS, f, a, n, &e);
    if (!p) cx_fv_raise(&e);
    return p;
}
static fp_node *parse_expr(const char *f, const farg_t *a, int n) {
    ferr_t e = {0};
    fp_node *p = fp_parse_expression(OPS, f, a, n, &e);
    if (!p) cx_fv_raise(&e);
    return p;
}

/* ---------------------------------------------------------------- NSPredicate */
static id p_with_format(id k, SEL c, id fmt, ...) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    va_list ap;
    va_start(ap, fmt);
    int n = args_va(f, ap, a);
    va_end(ap);
    return wrap_pred(parse_pred(f, a, n));
}
static id p_with_format_args(id k, SEL c, id fmt, va_list ap) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    va_list cp;
    va_copy(cp, ap);
    int n = args_va(f, cp, a);
    va_end(cp);
    return wrap_pred(parse_pred(f, a, n));
}
static id p_with_format_arr(id k, SEL c, id fmt, id arr) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    int n = args_arr(f, arr, a);
    return wrap_pred(parse_pred(f, a, n));
}
static id p_with_value(id k, SEL c, BOOL v) { (void)k; (void)c; return wrap_pred(fp_new(v ? FP_TRUE : FP_FALSE)); }
static id p_with_block(id k, SEL c, void *blk) {
    (void)k; (void)c;
    fblk_t *f = malloc(sizeof *f);
    f->pred = 0; f->o = (id)_Block_copy(blk);
    fp_node *n = fp_new(FP_BLOCK);
    n->blk = f;
    return wrap_pred(n);
}
static BOOL p_eval_vars(id s, SEL c, id obj, id vars) {
    (void)c;
    fp_node *n = pred_node(s);
    ferr_t e = {0};
    int r = fp_eval_pred(OPS, n, obj, vars, &e);
    fp_release(OPS, n);
    cx_fv_raise(&e);
    return r ? YES : NO;
}
static BOOL p_eval(id s, SEL c, id obj) { return p_eval_vars(s, c, obj, 0); }
static id p_subst(id s, SEL c, id vars) {
    (void)c;
    fp_node *n = pred_node(s);
    ferr_t e = {0};
    fp_node *r = fp_substitute(OPS, n, vars, &e);
    fp_release(OPS, n);
    cx_fv_raise(&e);
    return wrap_pred(r);
}
static id p_format(id s, SEL c) {
    (void)c;
    fp_node *n = pred_node(s);
    char *t = fp_format(OPS, n);
    fp_release(OPS, n);
    id r = cx_str(t);
    free(t);
    return r;
}
static BOOL p_equal(id s, SEL c, id o) {
    (void)c;
    classes();
    if (s == o) return YES;
    if (!o || !cx_is_subclass(o->isa, k_pred)) return NO;
    fp_node *a = pred_node(s), *b = pred_node(o);
    int r = fp_equal(OPS, a, b);
    fp_release(OPS, a); fp_release(OPS, b);
    return r ? YES : NO;
}
static u64 p_hash(id s, SEL c) { (void)c; fp_node *n = pred_node(s); u64 h = fp_hash(n); fp_release(OPS, n); return h; }
static id p_copy(id s, SEL c) { (void)c; return objc_retain(s); }
static id p_copy_zone(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static void p_allow(id s, SEL c) { (void)s; (void)c; }
static IMP obj_dealloc;   /* -[NSObject dealloc] (o super) */
static void p_dealloc(id s, SEL c) {
    if (NODE(s)) fp_release(OPS, NODE(s));
    NODE(s) = 0;
    if (obj_dealloc) ((void (*)(id, SEL))obj_dealloc)(s, c);
    else { cx_kvo_forget(s); cx_object_free(s); }
}
static id p_init(id s, SEL c) { (void)c; if (!NODE(s)) NODE(s) = fp_new(FP_TRUE); return s; }

/* ---------------------------------------------------------------- NSComparisonPredicate */
static id cp_init(id s, SEL c, id l, id r, u64 mod, u64 type, u64 opts) {
    (void)c;
    if (NODE(s)) fp_release(OPS, NODE(s));
    NODE(s) = fp_cmp(expr_node(l), expr_node(r), (int)mod, (int)type, (int)opts);
    return s;
}
static id cp_init_sel(id s, SEL c, id l, id r, SEL sel) {
    (void)c;
    if (NODE(s)) fp_release(OPS, NODE(s));
    fp_node *n = fp_cmp(expr_node(l), expr_node(r), FM_DIRECT, FO_CUSTOM, 0);
    n->str = dup_c(sel ? sel_getName(sel) : "");
    NODE(s) = n;
    return s;
}
static id cp_with(id k, SEL c, id l, id r, u64 mod, u64 type, u64 opts) {
    id o = MSG0(id, k, "alloc");
    return ar(cp_init(o, c, l, r, mod, type, opts));
}
static id cp_with_sel(id k, SEL c, id l, id r, SEL sel) { id o = MSG0(id, k, "alloc"); return ar(cp_init_sel(o, c, l, r, sel)); }
static fp_node *cmp_of(id s) { fp_node *n = NODE(s); return n && n->kind == FP_CMP ? n : 0; }
static id cp_left(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n ? wrap_expr(fp_retain(n->a)) : 0; }
static id cp_right(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n ? wrap_expr(fp_retain(n->b)) : 0; }
static u64 cp_type(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n ? (u64)n->op : 0; }
static u64 cp_mod(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n ? (u64)n->mod : 0; }
static u64 cp_opts(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n ? (u64)n->opts : 0; }
static SEL cp_sel(id s, SEL c) { (void)c; fp_node *n = cmp_of(s); return n && n->op == FO_CUSTOM && n->str ? sel_registerName(n->str) : 0; }

/* ---------------------------------------------------------------- NSCompoundPredicate (NSNotPredicateType = 0, And = 1, Or = 2) */
static fp_node *compound_of(int kind, id subs) {
    u64 m = subs ? MSG0(u64, subs, "count") : 0;
    fp_node **v = malloc((m ? m : 1) * sizeof *v);
    for (u64 i = 0; i < m; i++) v[i] = pred_node(MSG(id, subs, "objectAtIndex:", i));
    fp_node *n = fp_compound(kind, v, (int)m);
    free(v);
    return n;
}
static id co_init(id s, SEL c, u64 type, id subs) {
    (void)c;
    if (NODE(s)) fp_release(OPS, NODE(s));
    NODE(s) = compound_of(type == 0 ? FP_NOT : type == 1 ? FP_AND : FP_OR, subs);
    return s;
}
static id co_and(id k, SEL c, id subs) { (void)c; id o = MSG0(id, k, "alloc"); return ar(co_init(o, c, 1, subs)); }
static id co_or(id k, SEL c, id subs) { (void)c; id o = MSG0(id, k, "alloc"); return ar(co_init(o, c, 2, subs)); }
static id co_not(id k, SEL c, id p) {
    (void)c;
    id o = MSG0(id, k, "alloc");
    fp_node *v[1] = { pred_node(p) };
    NODE(o) = fp_compound(FP_NOT, v, 1);
    return ar(o);
}
static u64 co_type(id s, SEL c) { (void)c; fp_node *n = NODE(s); return !n ? 1 : n->kind == FP_NOT ? 0 : n->kind == FP_AND ? 1 : 2; }
static id co_subs(id s, SEL c) {
    (void)c;
    fp_node *n = NODE(s);
    id m = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    for (int i = 0; n && i < n->nargs; i++) MSG(void, m, "addObject:", wrap_pred(fp_retain(n->args[i])));
    id r = MSG0(id, m, "copy");
    objc_release(m);
    return ar(r);
}

/* ---------------------------------------------------------------- NSExpression */
static id ex_const(id k, SEL c, id v) { (void)k; (void)c; return wrap_expr(fp_const(OPS, v)); }
static id ex_self(id k, SEL c) { (void)k; (void)c; return wrap_expr(fp_new(FX_SELF)); }
static id ex_var(id k, SEL c, id name) { (void)k; (void)c; return wrap_expr(fp_var(name ? cx_cstr(name) : "")); }
static id ex_keypath(id k, SEL c, id kp) { (void)k; (void)c; return wrap_expr(fp_keypath(kp ? cx_cstr(kp) : "")); }
static fp_node **expr_list(id arr, int *n) {
    u64 m = arr ? MSG0(u64, arr, "count") : 0;
    fp_node **v = malloc((m ? m : 1) * sizeof *v);
    for (u64 i = 0; i < m; i++) v[i] = expr_node(MSG(id, arr, "objectAtIndex:", i));
    *n = (int)m;
    return v;
}
static id ex_func(id k, SEL c, id name, id args) {
    (void)k; (void)c;
    int n;
    fp_node **v = expr_list(args, &n);
    const char *fn = name ? cx_cstr(name) : "";
    if (!fp_known_function(fn)) {   /* só as funções do _NSPredicateUtilities, como no macOS */
        for (int i = 0; i < n; i++) fp_release(OPS, v[i]);
        free(v);
        ferr_t e = {0};
        fv_raise(&e, "NSInvalidArgumentException", "%s is not a supported method", fn);
        cx_fv_raise(&e);
        return 0;
    }
    fp_node *f = fp_func(fn, 0, v, n);
    free(v);
    return wrap_expr(f);
}
static id ex_func_sel(id k, SEL c, id target, id sel, id args) {
    (void)k; (void)c;
    int n;
    fp_node **v = expr_list(args, &n);
    fp_node *f = fp_func(sel ? cx_cstr(sel) : "", expr_node(target), v, n);
    free(v);
    return wrap_expr(f);
}
static id ex_agg(id k, SEL c, id subs) {
    (void)k; (void)c;
    int n;
    fp_node **v = expr_list(subs, &n);
    fp_node *a = fp_compound(FX_AGG, v, n);
    free(v);
    return wrap_expr(a);
}
static id ex_setop(int kind, id l, id r) { fp_node *n = fp_new(kind); n->a = expr_node(l); n->b = expr_node(r); return wrap_expr(n); }
static id ex_union(id k, SEL c, id l, id r) { (void)k; (void)c; return ex_setop(FX_UNION, l, r); }
static id ex_inter(id k, SEL c, id l, id r) { (void)k; (void)c; return ex_setop(FX_INTERSECT, l, r); }
static id ex_minus(id k, SEL c, id l, id r) { (void)k; (void)c; return ex_setop(FX_MINUS, l, r); }
static id ex_subquery(id k, SEL c, id coll, id var, id pred) {
    (void)k; (void)c;
    fp_node *n = fp_new(FX_SUBQUERY);
    n->a = expr_node(coll);
    n->str = dup_c(var ? cx_cstr(var) : "x");
    n->b = cx_is_str(pred) ? parse_pred(cx_cstr(pred), 0, 0) : pred_node(pred);
    return wrap_expr(n);
}
static id ex_anykey(id k, SEL c) { (void)k; (void)c; return wrap_expr(fp_new(FX_ANYKEY)); }
static id ex_block(id k, SEL c, void *blk, id args) {
    (void)k; (void)c;
    int n;
    fp_node **v = expr_list(args, &n);
    fp_node *x = fp_compound(FX_BLOCK, v, n);
    free(v);
    fblk_t *f = malloc(sizeof *f);
    f->pred = 0; f->o = (id)_Block_copy(blk);
    x->blk = f;
    return wrap_expr(x);
}
static id ex_cond(id k, SEL c, id pred, id t, id f) {
    (void)k; (void)c;
    fp_node *n = fp_new(FX_COND);
    n->a = pred_node(pred); n->b = expr_node(t); n->c = expr_node(f);
    return wrap_expr(n);
}
static id ex_with_format(id k, SEL c, id fmt, ...) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    va_list ap;
    va_start(ap, fmt);
    int n = args_va(f, ap, a);
    va_end(ap);
    return wrap_expr(parse_expr(f, a, n));
}
static id ex_with_format_args(id k, SEL c, id fmt, va_list ap) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    va_list cp;
    va_copy(cp, ap);
    int n = args_va(f, cp, a);
    va_end(cp);
    return wrap_expr(parse_expr(f, a, n));
}
static id ex_with_format_arr(id k, SEL c, id fmt, id arr) {
    (void)k; (void)c;
    const char *f = fmt ? cx_cstr(fmt) : "";
    farg_t a[MAXARG];
    int n = args_arr(f, arr, a);
    return wrap_expr(parse_expr(f, a, n));
}
static id ex_init_type(id s, SEL c, u64 type) {
    (void)c;
    if (!NODE(s)) NODE(s) = fp_new((int)type);
    return s;
}
static id ex_value(id s, SEL c, id obj, id ctx) {
    (void)c;
    fp_node *n = expr_node(s);
    ferr_t e = {0};
    id r = fp_eval_expr(OPS, n, obj, ctx, &e);
    fp_release(OPS, n);
    cx_fv_raise(&e);
    return r;
}
static u64 ex_type(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n ? (u64)n->kind : 0; }
static id ex_cval(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_CONST ? n->value : 0; }
static id ex_kp(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_KEYPATH ? cx_str(n->str) : 0; }
static id ex_varname(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && (n->kind == FX_VAR || n->kind == FX_SUBQUERY) ? cx_str(n->str) : 0; }
static id ex_function(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_FUNC ? cx_str(n->str) : 0; }
static id ex_operand(id s, SEL c) {
    (void)c;
    fp_node *n = NODE(s);
    if (!n || n->kind != FX_FUNC) return 0;
    if (n->operand) return wrap_expr(fp_retain(n->operand));
    return wrap_expr(fp_const(OPS, cls("_NSPredicateUtilities")));
}
static id ex_args(id s, SEL c) {
    (void)c;
    fp_node *n = NODE(s);
    if (!n || (n->kind != FX_FUNC && n->kind != FX_BLOCK)) return 0;
    id m = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    for (int i = 0; i < n->nargs; i++) MSG(void, m, "addObject:", wrap_expr(fp_retain(n->args[i])));
    id r = MSG0(id, m, "copy");
    objc_release(m);
    return ar(r);
}
static id ex_collection(id s, SEL c) {
    (void)c;
    fp_node *n = NODE(s);
    if (!n) return 0;
    if (n->kind == FX_SUBQUERY) return wrap_expr(fp_retain(n->a));
    if (n->kind != FX_AGG) return 0;
    id m = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    for (int i = 0; i < n->nargs; i++) MSG(void, m, "addObject:", wrap_expr(fp_retain(n->args[i])));
    id r = MSG0(id, m, "copy");
    objc_release(m);
    return ar(r);
}
static id ex_predicate(id s, SEL c) {
    (void)c;
    fp_node *n = NODE(s);
    if (n && n->kind == FX_SUBQUERY) return wrap_pred(fp_retain(n->b));
    if (n && n->kind == FX_COND) return wrap_pred(fp_retain(n->a));
    return 0;
}
static id ex_left(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind >= FX_UNION && n->kind <= FX_MINUS ? wrap_expr(fp_retain(n->a)) : 0; }
static id ex_right(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind >= FX_UNION && n->kind <= FX_MINUS ? wrap_expr(fp_retain(n->b)) : 0; }
static id ex_true(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_COND ? wrap_expr(fp_retain(n->b)) : 0; }
static id ex_false(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_COND ? wrap_expr(fp_retain(n->c)) : 0; }
static void *ex_blockv(id s, SEL c) { (void)c; fp_node *n = NODE(s); return n && n->kind == FX_BLOCK && n->blk ? ((fblk_t *)n->blk)->o : 0; }
static id ex_desc(id s, SEL c) {
    (void)c;
    fp_node *n = expr_node(s);
    char *t = fp_format(OPS, n);
    fp_release(OPS, n);
    id r = cx_str(t);
    free(t);
    return r;
}
static u64 ex_hash(id s, SEL c) { (void)c; return fp_hash(NODE(s)); }
static BOOL ex_equal(id s, SEL c, id o) {
    (void)c;
    classes();
    if (s == o) return YES;
    if (!o || !cx_is_subclass(o->isa, k_expr)) return NO;
    fp_node *a = expr_node(s), *b = expr_node(o);
    int r = fp_equal(OPS, a, b);
    fp_release(OPS, a); fp_release(OPS, b);
    return r ? YES : NO;
}

void cx_fdn_predicate_init(void) {
    classes();
    if (!k_pred || !k_expr) return;
    cx_class_t *ob = cx_class_named("NSObject");
    if (ob) obj_dealloc = cx_lookup(ob, sel_registerName("dealloc"));
#define M(k, s, f) cx_add_method(k, s, (void *)(f))
#define CM(k, s, f) cx_add_cmethod(k, s, (void *)(f))
    CM(k_pred, "predicateWithFormat:", p_with_format); CM(k_pred, "predicateWithFormat:arguments:", p_with_format_args);
    CM(k_pred, "predicateWithFormat:argumentArray:", p_with_format_arr); CM(k_pred, "predicateWithValue:", p_with_value);
    CM(k_pred, "predicateWithBlock:", p_with_block);
    M(k_pred, "init", p_init);
    M(k_pred, "evaluateWithObject:", p_eval); M(k_pred, "evaluateWithObject:substitutionVariables:", p_eval_vars);
    M(k_pred, "predicateWithSubstitutionVariables:", p_subst);
    M(k_pred, "predicateFormat", p_format); M(k_pred, "description", p_format);
    M(k_pred, "isEqual:", p_equal); M(k_pred, "hash", p_hash);
    M(k_pred, "copy", p_copy); M(k_pred, "copyWithZone:", p_copy_zone); M(k_pred, "allowEvaluation", p_allow);
    M(k_pred, "dealloc", p_dealloc);
    if (k_cmp) {
        CM(k_cmp, "predicateWithLeftExpression:rightExpression:modifier:type:options:", cp_with);
        CM(k_cmp, "predicateWithLeftExpression:rightExpression:customSelector:", cp_with_sel);
        M(k_cmp, "initWithLeftExpression:rightExpression:modifier:type:options:", cp_init);
        M(k_cmp, "initWithLeftExpression:rightExpression:customSelector:", cp_init_sel);
        M(k_cmp, "leftExpression", cp_left); M(k_cmp, "rightExpression", cp_right);
        M(k_cmp, "predicateOperatorType", cp_type); M(k_cmp, "comparisonPredicateModifier", cp_mod);
        M(k_cmp, "options", cp_opts); M(k_cmp, "customSelector", cp_sel);
    }
    if (k_comp) {
        CM(k_comp, "andPredicateWithSubpredicates:", co_and); CM(k_comp, "orPredicateWithSubpredicates:", co_or);
        CM(k_comp, "notPredicateWithSubpredicate:", co_not);
        M(k_comp, "initWithType:subpredicates:", co_init);
        M(k_comp, "compoundPredicateType", co_type); M(k_comp, "subpredicates", co_subs);
    }
    CM(k_expr, "expressionForConstantValue:", ex_const); CM(k_expr, "expressionForEvaluatedObject", ex_self);
    CM(k_expr, "expressionForVariable:", ex_var); CM(k_expr, "expressionForKeyPath:", ex_keypath);
    CM(k_expr, "expressionForFunction:arguments:", ex_func);
    CM(k_expr, "expressionForFunction:selectorName:arguments:", ex_func_sel);
    CM(k_expr, "expressionForAggregate:", ex_agg);
    CM(k_expr, "expressionForUnionSet:with:", ex_union); CM(k_expr, "expressionForIntersectSet:with:", ex_inter);
    CM(k_expr, "expressionForMinusSet:with:", ex_minus);
    CM(k_expr, "expressionForSubquery:usingIteratorVariable:predicate:", ex_subquery);
    CM(k_expr, "expressionForAnyKey", ex_anykey); CM(k_expr, "expressionForBlock:arguments:", ex_block);
    CM(k_expr, "expressionForConditional:trueExpression:falseExpression:", ex_cond);
    CM(k_expr, "expressionWithFormat:", ex_with_format); CM(k_expr, "expressionWithFormat:arguments:", ex_with_format_args);
    CM(k_expr, "expressionWithFormat:argumentArray:", ex_with_format_arr);
    M(k_expr, "initWithExpressionType:", ex_init_type);
    M(k_expr, "expressionValueWithObject:context:", ex_value);
    M(k_expr, "expressionType", ex_type); M(k_expr, "constantValue", ex_cval); M(k_expr, "keyPath", ex_kp);
    M(k_expr, "variable", ex_varname); M(k_expr, "function", ex_function); M(k_expr, "operand", ex_operand);
    M(k_expr, "arguments", ex_args); M(k_expr, "collection", ex_collection); M(k_expr, "predicate", ex_predicate);
    M(k_expr, "leftExpression", ex_left); M(k_expr, "rightExpression", ex_right);
    M(k_expr, "trueExpression", ex_true); M(k_expr, "falseExpression", ex_false); M(k_expr, "expressionBlock", ex_blockv);
    M(k_expr, "description", ex_desc); M(k_expr, "predicateFormat", ex_desc);
    M(k_expr, "isEqual:", ex_equal); M(k_expr, "hash", ex_hash);
    M(k_expr, "copy", p_copy); M(k_expr, "copyWithZone:", p_copy_zone); M(k_expr, "allowEvaluation", p_allow);
    M(k_expr, "dealloc", p_dealloc);
#undef M
#undef CM
}
