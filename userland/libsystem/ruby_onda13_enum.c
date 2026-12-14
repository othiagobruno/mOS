/*
 * mOS libSystem — Ruby.framework (onda 13): Enumerable (em C, sobre #each via blocos C), Enumerator (com
 * next/peek/rewind sobre a Fiber), Enumerator::Generator, ::Yielder, ::Lazy e ::ArithmeticSequence.
 * O estado do Enumerator fica em ivars sem "@" (invisíveis para o Ruby) para o GC marcar sem tipo próprio.
 */
#include "ruby_onda13.h"

VALUE rb_mEnumerable, rb_cEnumerator, rb13_cArithSeq, rb13_cYielder, rb13_cLazy;
static VALUE cGenerator, eStopIteration_dummy;
static ID id_obj, id_meth, id_args, id_size, id_fib, id_look, id_done_val, id_procs, id_gen_proc, id_yproc, id_feed;

VALUE rb13_enumerable_module(void) {
    if (!rb_mEnumerable) rb_mEnumerable = rb_define_module("Enumerable");
    return rb_mEnumerable;
}
VALUE rb_enum_values_pack(int argc, const VALUE *argv) {
    if (argc == 0) return Qnil;
    if (argc == 1) return argv[0];
    return rb_ary_new_from_values(argc, argv);
}
#define PACK() rb_enum_values_pack(argc, argv)

/* ------------------------------------------------------------------ utilidades */
static VALUE yblk(rb13_block_t *b, int argc, const VALUE *argv) { return rb13_yield_blk(b, argc, argv, Qnil, Qundef, 0); }
static VALUE yblk1(rb13_block_t *b, VALUE v) { return rb13_yield_blk(b, 1, &v, Qnil, Qundef, 0); }
static rb13_block_t *need_block(void) {
    rb13_block_t *b = rb13_cur_block();
    if (!b) rb_raise(rb_eLocalJumpError, "no block given");
    return b;
}
typedef struct {
    rb13_block_t *blk;
    VALUE acc, arg, arg2;
    long n, m;
    int flag;
} ectx;
#define EACH(obj, fn, c) rb_block_call((obj), rb13_id_each, 0, NULL, (fn), (VALUE)(c))
#define IFN(name) static VALUE name(VALUE y, VALUE d, int argc, const VALUE *argv, VALUE blkarg)
#define CTX ((ectx *)d)
#define UNUSED_IFN (void)y; (void)blkarg

/* ------------------------------------------------------------------ Enumerable */
IFN(to_a_i) { UNUSED_IFN; rb_ary_push(CTX->acc, PACK()); return Qnil; }
static VALUE enum_to_a(int argc, const VALUE *argv, VALUE obj) {
    ectx c = {0};
    c.acc = rb_ary_new();
    rb_block_call(obj, rb13_id_each, argc, argv, to_a_i, (VALUE)&c);
    return c.acc;
}
IFN(map_i) { UNUSED_IFN; rb_ary_push(CTX->acc, yblk(CTX->blk, argc, argv)); return Qnil; }
static VALUE enum_map(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    EACH(obj, map_i, &c);
    return c.acc;
}
IFN(flat_map_i) {
    UNUSED_IFN;
    VALUE r = yblk(CTX->blk, argc, argv), a = rb_check_array_type(r);
    if (NIL_P(a)) rb_ary_push(CTX->acc, r);
    else rb_ary_concat(CTX->acc, a);
    return Qnil;
}
static VALUE enum_flat_map(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    EACH(obj, flat_map_i, &c);
    return c.acc;
}
IFN(select_i) { UNUSED_IFN; VALUE v = PACK(); if (RTEST(yblk(CTX->blk, argc, argv)) == CTX->flag) rb_ary_push(CTX->acc, v); return Qnil; }
static VALUE select_core(VALUE obj, int keep) {
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    c.flag = keep;
    EACH(obj, select_i, &c);
    return c.acc;
}
static VALUE enum_select(VALUE obj) { RETURN_ENUMERATOR(obj, 0, NULL); return select_core(obj, 1); }
static VALUE enum_reject(VALUE obj) { RETURN_ENUMERATOR(obj, 0, NULL); return select_core(obj, 0); }
IFN(filter_map_i) { UNUSED_IFN; VALUE r = yblk(CTX->blk, argc, argv); if (RTEST(r)) rb_ary_push(CTX->acc, r); return Qnil; }
static VALUE enum_filter_map(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    EACH(obj, filter_map_i, &c);
    return c.acc;
}
IFN(find_i) { UNUSED_IFN; VALUE v = PACK(); if (RTEST(yblk(CTX->blk, argc, argv))) { CTX->acc = v; CTX->flag = 1; rb_iter_break(); } return Qnil; }
static VALUE enum_find(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    RETURN_ENUMERATOR(obj, argc, argv);
    ectx c = {0};
    c.blk = need_block();
    c.acc = Qnil;
    EACH(obj, find_i, &c);
    if (c.flag) return c.acc;
    if (argc && !NIL_P(argv[0])) return rb_funcall(argv[0], rb13_id_call, 0);
    return Qnil;
}
IFN(find_index_i) {
    UNUSED_IFN;
    int hit = CTX->blk ? RTEST(yblk(CTX->blk, argc, argv)) : rb13_obj_equal(PACK(), CTX->arg);
    if (hit) { CTX->flag = 1; rb_iter_break(); }
    CTX->n++;
    return Qnil;
}
static VALUE enum_find_index(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    ectx c = {0};
    if (argc) c.arg = argv[0];
    else { RETURN_ENUMERATOR(obj, 0, NULL); c.blk = need_block(); }
    EACH(obj, find_index_i, &c);
    return c.flag ? LONG2NUM(c.n) : Qnil;
}
IFN(first_i) {
    UNUSED_IFN;
    if (CTX->flag == 0) { CTX->acc = PACK(); CTX->flag = 1; rb_iter_break(); }
    rb_ary_push(CTX->acc, PACK());
    if (++CTX->n >= CTX->m) rb_iter_break();
    return Qnil;
}
static VALUE enum_first(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    ectx c = {0};
    if (!argc) {
        c.acc = Qnil;
        EACH(obj, first_i, &c);
        return c.acc;
    }
    c.m = NUM2LONG(argv[0]);
    if (c.m < 0) rb_raise(rb_eArgError, "attempt to take negative size");
    c.acc = rb_ary_new();
    c.flag = 2;
    if (c.m == 0) return c.acc;
    EACH(obj, first_i, &c);
    return c.acc;
}
IFN(include_i) { UNUSED_IFN; if (rb13_obj_equal(PACK(), CTX->arg)) { CTX->flag = 1; rb_iter_break(); } return Qnil; }
static VALUE enum_include(VALUE obj, VALUE v) {
    ectx c = {0};
    c.arg = v;
    EACH(obj, include_i, &c);
    return RB_BOOL(c.flag);
}
IFN(inject_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    if (CTX->acc == Qundef) { CTX->acc = v; return Qnil; }
    if (CTX->blk) { VALUE a[2] = {CTX->acc, v}; CTX->acc = yblk(CTX->blk, 2, a); }
    else CTX->acc = rb_funcall(CTX->acc, SYM2ID(CTX->arg), 1, v);
    return Qnil;
}
static VALUE enum_inject(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 2);
    ectx c = {0};
    c.acc = Qundef;
    if (argc == 2) { c.acc = argv[0]; c.arg = rb_to_symbol(argv[1]); }
    else if (argc == 1 && !rb_block_given_p()) c.arg = rb_to_symbol(argv[0]);
    else { if (argc == 1) c.acc = argv[0]; c.blk = need_block(); }
    EACH(obj, inject_i, &c);
    return c.acc == Qundef ? Qnil : c.acc;
}
IFN(sum_i) {
    UNUSED_IFN;
    VALUE v = CTX->blk ? yblk(CTX->blk, argc, argv) : PACK();
    if (CTX->flag == 1 && (FLOAT_P(v) || INTEGER_P(v))) {
        /* soma compensada (Kahan-Babuska) depois do primeiro Float */
        double f = rb_float_value(CTX->acc), x = rb_num2dbl(v), t = f + x, comp = rb_float_value(CTX->arg);
        if (fabs(f) >= fabs(x)) comp += (f - t) + x;
        else comp += (x - t) + f;
        CTX->acc = DBL2NUM(t);
        CTX->arg = DBL2NUM(comp);
        return Qnil;
    }
    if (CTX->flag == 1) { CTX->acc = DBL2NUM(rb_float_value(CTX->acc) + rb_float_value(CTX->arg)); CTX->flag = 0; }
    if (CTX->flag == 0 && (INTEGER_P(CTX->acc) || FLOAT_P(CTX->acc)) && FLOAT_P(v)) {
        CTX->acc = DBL2NUM(rb_num2dbl(CTX->acc) + rb_float_value(v));
        CTX->arg = DBL2NUM(0.0);
        CTX->flag = 1;
        return Qnil;
    }
    CTX->acc = INTEGER_P(CTX->acc) && INTEGER_P(v) ? rb13_int_plus(CTX->acc, v) : rb_funcall(CTX->acc, '+', 1, v);
    return Qnil;
}
static VALUE enum_sum(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    ectx c = {0};
    c.acc = argc ? argv[0] : INT2FIX(0);
    c.blk = rb13_cur_block();
    if (FLOAT_P(c.acc)) { c.flag = 1; c.arg = DBL2NUM(0.0); }
    EACH(obj, sum_i, &c);
    if (c.flag == 1) return DBL2NUM(rb_float_value(c.acc) + rb_float_value(c.arg));
    return c.acc;
}
IFN(count_i) {
    UNUSED_IFN;
    if (CTX->blk) { if (RTEST(yblk(CTX->blk, argc, argv))) CTX->n++; }
    else if (CTX->flag) { if (rb13_obj_equal(PACK(), CTX->arg)) CTX->n++; }
    else CTX->n++;
    return Qnil;
}
static VALUE enum_count(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    ectx c = {0};
    if (argc) { c.arg = argv[0]; c.flag = 1; if (rb_block_given_p()) rb_warn("given block not used"); }
    else c.blk = rb13_cur_block();
    EACH(obj, count_i, &c);
    return LONG2NUM(c.n);
}
/* min/max: flag bit0 = max; arg2 = valor de corte */
static int cmp_with(ectx *c, VALUE a, VALUE b) {
    if (c->blk) { VALUE v[2] = {a, b}; return rb_cmpint(yblk(c->blk, 2, v), a, b); }
    if (FIXNUM_P(a) && FIXNUM_P(b)) return FIX2LONG(a) < FIX2LONG(b) ? -1 : FIX2LONG(a) > FIX2LONG(b);
    VALUE r = rb_funcall(a, rb13_id_cmp, 1, b);
    if (NIL_P(r)) rb_cmperr(a, b);
    return rb_cmpint(r, a, b);
}
IFN(minmax_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    if (CTX->acc == Qundef) { CTX->acc = v; return Qnil; }
    int r = cmp_with(CTX, v, CTX->acc);
    if (CTX->flag ? r > 0 : r < 0) CTX->acc = v;
    return Qnil;
}
static VALUE minmax_n(VALUE obj, long n, int want_max, rb13_block_t *blk) {
    VALUE a = enum_to_a(0, NULL, obj);
    rb13_ary_sort(a, blk);
    if (want_max) rb_ary_reverse(a);
    if (n < 0) rb_raise(rb_eArgError, "negative size (%ld)", n);
    return rb_ary_subseq(a, 0, n);
}
static VALUE enum_min(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    if (argc && !NIL_P(argv[0])) return minmax_n(obj, NUM2LONG(argv[0]), 0, rb13_cur_block());
    ectx c = {0};
    c.acc = Qundef;
    c.blk = rb13_cur_block();
    EACH(obj, minmax_i, &c);
    return c.acc == Qundef ? Qnil : c.acc;
}
static VALUE enum_max(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    if (argc && !NIL_P(argv[0])) return minmax_n(obj, NUM2LONG(argv[0]), 1, rb13_cur_block());
    ectx c = {0};
    c.acc = Qundef;
    c.flag = 1;
    c.blk = rb13_cur_block();
    EACH(obj, minmax_i, &c);
    return c.acc == Qundef ? Qnil : c.acc;
}
static VALUE enum_minmax(VALUE obj) {
    VALUE a = enum_to_a(0, NULL, obj);
    if (!RARRAY_LEN(a)) return rb_assoc_new(Qnil, Qnil);
    rb13_ary_sort(a, rb13_cur_block());
    return rb_assoc_new(RARRAY_AREF(a, 0), RARRAY_AREF(a, RARRAY_LEN(a) - 1));
}
IFN(by_i) {
    UNUSED_IFN;
    VALUE v = PACK(), k = yblk(CTX->blk, argc, argv);
    if (CTX->acc == Qundef) { CTX->acc = v; CTX->arg = k; return Qnil; }
    ectx plain = {0};
    int r = cmp_with(&plain, k, CTX->arg);
    if (CTX->flag ? r > 0 : r < 0) { CTX->acc = v; CTX->arg = k; }
    return Qnil;
}
static VALUE sort_by_pairs(VALUE obj, rb13_block_t *blk);
static VALUE by_core(int argc, const VALUE *argv, VALUE obj, int want_max) {
    rb13_check_arity(argc, 0, 1);
    RETURN_ENUMERATOR(obj, argc, argv);
    if (argc && !NIL_P(argv[0])) {
        VALUE s = sort_by_pairs(obj, need_block());
        if (want_max) rb_ary_reverse(s);
        return rb_ary_subseq(s, 0, NUM2LONG(argv[0]));
    }
    ectx c = {0};
    c.acc = Qundef;
    c.flag = want_max;
    c.blk = need_block();
    EACH(obj, by_i, &c);
    return c.acc == Qundef ? Qnil : c.acc;
}
static VALUE enum_min_by(int argc, const VALUE *argv, VALUE obj) { return by_core(argc, argv, obj, 0); }
static VALUE enum_max_by(int argc, const VALUE *argv, VALUE obj) { return by_core(argc, argv, obj, 1); }
static VALUE enum_minmax_by(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    VALUE s = sort_by_pairs(obj, need_block());
    if (!RARRAY_LEN(s)) return rb_assoc_new(Qnil, Qnil);
    return rb_assoc_new(RARRAY_AREF(s, 0), RARRAY_AREF(s, RARRAY_LEN(s) - 1));
}
static VALUE enum_sort(VALUE obj) { VALUE a = enum_to_a(0, NULL, obj); return rb13_ary_sort(a, rb13_cur_block()); }
/* sort_by: pares [chave, valor] ordenados pela chave com um comparador C */
IFN(sort_by_i) { UNUSED_IFN; VALUE v = PACK(); rb_ary_push(CTX->acc, rb_assoc_new(yblk(CTX->blk, argc, argv), v)); return Qnil; }
static VALUE pair_cmp(VALUE y, VALUE d, int argc, const VALUE *argv, VALUE blkarg) {
    (void)y; (void)d; (void)blkarg; (void)argc;
    VALUE a = RARRAY_AREF(argv[0], 0), b = RARRAY_AREF(argv[1], 0);
    if (FIXNUM_P(a) && FIXNUM_P(b)) return INT2FIX(FIX2LONG(a) < FIX2LONG(b) ? -1 : FIX2LONG(a) > FIX2LONG(b));
    VALUE r = rb_funcall(a, rb13_id_cmp, 1, b);
    if (NIL_P(r)) rb_cmperr(a, b);
    return r;
}
static VALUE sort_by_pairs(VALUE obj, rb13_block_t *blk) {
    ectx c = {0};
    c.blk = blk;
    c.acc = rb_ary_new();
    EACH(obj, sort_by_i, &c);
    rb13_block_t cmp;
    memset(&cmp, 0, sizeof cmp);
    cmp.kind = BLK_IFUNC;
    cmp.func = pair_cmp;
    cmp.data = Qnil;
    cmp.self = Qnil;
    rb13_ary_sort(c.acc, &cmp);
    for (long i = 0; i < RARRAY_LEN(c.acc); i++) RARRAY_PTR(c.acc)[i] = RARRAY_AREF(RARRAY_AREF(c.acc, i), 1);
    return c.acc;
}
static VALUE enum_sort_by(VALUE obj) { RETURN_ENUMERATOR(obj, 0, NULL); return sort_by_pairs(obj, need_block()); }
IFN(group_by_i) {
    UNUSED_IFN;
    VALUE v = PACK(), k = yblk(CTX->blk, argc, argv), a = rb_hash_lookup2(CTX->acc, k, Qundef);
    if (a == Qundef) rb_hash_aset(CTX->acc, k, rb_ary_new_from_values(1, &v));
    else rb_ary_push(a, v);
    return Qnil;
}
static VALUE enum_group_by(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_hash_new();
    EACH(obj, group_by_i, &c);
    return c.acc;
}
IFN(partition_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    rb_ary_push(RTEST(yblk(CTX->blk, argc, argv)) ? CTX->acc : CTX->arg, v);
    return Qnil;
}
static VALUE enum_partition(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    c.arg = rb_ary_new();
    EACH(obj, partition_i, &c);
    return rb_assoc_new(c.acc, c.arg);
}
IFN(tally_i) {
    UNUSED_IFN;
    VALUE v = PACK(), n = rb_hash_lookup2(CTX->acc, v, INT2FIX(0));
    rb_hash_aset(CTX->acc, v, rb13_int_plus(n, INT2FIX(1)));
    return Qnil;
}
static VALUE enum_tally(VALUE obj) {
    ectx c = {0};
    c.acc = rb_hash_new();
    EACH(obj, tally_i, &c);
    return c.acc;
}
IFN(each_slice_i) {
    UNUSED_IFN;
    rb_ary_push(CTX->acc, PACK());
    if (RARRAY_LEN(CTX->acc) == CTX->m) { VALUE a = CTX->acc; CTX->acc = rb_ary_new(); yblk1(CTX->blk, a); }
    return Qnil;
}
static VALUE enum_each_slice(VALUE obj, VALUE n) {
    long k = NUM2LONG(n);
    if (k <= 0) rb_raise(rb_eArgError, "invalid slice size");
    RETURN_ENUMERATOR(obj, 1, &n);
    ectx c = {0};
    c.blk = need_block();
    c.m = k;
    c.acc = rb_ary_new();
    EACH(obj, each_slice_i, &c);
    if (RARRAY_LEN(c.acc)) yblk1(c.blk, c.acc);
    return Qnil;
}
IFN(each_cons_i) {
    UNUSED_IFN;
    rb_ary_push(CTX->acc, PACK());
    if (RARRAY_LEN(CTX->acc) > CTX->m) rb_ary_shift(CTX->acc);
    if (RARRAY_LEN(CTX->acc) == CTX->m) yblk1(CTX->blk, rb_ary_dup(CTX->acc));
    return Qnil;
}
static VALUE enum_each_cons(VALUE obj, VALUE n) {
    long k = NUM2LONG(n);
    if (k <= 0) rb_raise(rb_eArgError, "invalid size");
    RETURN_ENUMERATOR(obj, 1, &n);
    ectx c = {0};
    c.blk = need_block();
    c.m = k;
    c.acc = rb_ary_new();
    EACH(obj, each_cons_i, &c);
    return Qnil;
}
IFN(each_with_index_i) {
    UNUSED_IFN;
    VALUE a[2] = {PACK(), LONG2NUM(CTX->n)};
    CTX->n++;
    return yblk(CTX->blk, 2, a);
}
static VALUE enum_each_with_index(int argc, const VALUE *argv, VALUE obj) {
    RETURN_ENUMERATOR(obj, argc, argv);
    ectx c = {0};
    c.blk = need_block();
    rb_block_call(obj, rb13_id_each, argc, argv, each_with_index_i, (VALUE)&c);
    return obj;
}
IFN(each_with_object_i) { UNUSED_IFN; VALUE a[2] = {PACK(), CTX->acc}; yblk(CTX->blk, 2, a); return Qnil; }
static VALUE enum_each_with_object(VALUE obj, VALUE memo) {
    RETURN_ENUMERATOR(obj, 1, &memo);
    ectx c = {0};
    c.blk = need_block();
    c.acc = memo;
    EACH(obj, each_with_object_i, &c);
    return memo;
}
IFN(each_entry_i) { UNUSED_IFN; yblk1(CTX->blk, PACK()); return Qnil; }
static VALUE enum_each_entry(int argc, const VALUE *argv, VALUE obj) {
    RETURN_ENUMERATOR(obj, argc, argv);
    ectx c = {0};
    c.blk = need_block();
    rb_block_call(obj, rb13_id_each, argc, argv, each_entry_i, (VALUE)&c);
    return obj;
}
static VALUE enum_reverse_each(int argc, const VALUE *argv, VALUE obj) {
    RETURN_ENUMERATOR(obj, argc, argv);
    VALUE a = enum_to_a(argc, argv, obj);
    rb13_block_t *b = need_block();
    for (long i = RARRAY_LEN(a) - 1; i >= 0; i--) yblk1(b, RARRAY_AREF(a, i));
    return obj;
}
IFN(zip_i) {
    UNUSED_IFN;
    VALUE others = CTX->arg, t = rb_ary_new_capa(RARRAY_LEN(others) + 1);
    rb_ary_push(t, PACK());
    for (long i = 0; i < RARRAY_LEN(others); i++) rb_ary_push(t, rb_ary_entry(RARRAY_AREF(others, i), CTX->n));
    CTX->n++;
    if (CTX->blk) yblk1(CTX->blk, t);
    else rb_ary_push(CTX->acc, t);
    return Qnil;
}
static VALUE enum_zip(int argc, const VALUE *argv, VALUE obj) {
    ectx c = {0};
    c.arg = rb_ary_new();
    for (int i = 0; i < argc; i++) {
        VALUE a = rb_check_array_type(argv[i]);
        if (NIL_P(a)) a = rb_funcall(argv[i], rb13_id_to_a, 0);
        rb_ary_push(c.arg, a);
    }
    c.blk = rb13_cur_block();
    c.acc = c.blk ? Qnil : rb_ary_new();
    EACH(obj, zip_i, &c);
    return c.blk ? Qnil : c.acc;
}
IFN(take_while_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    if (!RTEST(yblk(CTX->blk, argc, argv))) rb_iter_break();
    rb_ary_push(CTX->acc, v);
    return Qnil;
}
static VALUE enum_take_while(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    EACH(obj, take_while_i, &c);
    return c.acc;
}
static VALUE enum_take(VALUE obj, VALUE n) {
    long k = NUM2LONG(n);
    if (k < 0) rb_raise(rb_eArgError, "attempt to take negative size");
    VALUE arg = LONG2NUM(k);
    return enum_first(1, &arg, obj);
}
IFN(drop_i) {
    UNUSED_IFN;
    if (CTX->n < CTX->m) { CTX->n++; return Qnil; }
    rb_ary_push(CTX->acc, PACK());
    return Qnil;
}
static VALUE enum_drop(VALUE obj, VALUE n) {
    ectx c = {0};
    c.m = NUM2LONG(n);
    if (c.m < 0) rb_raise(rb_eArgError, "attempt to drop negative size");
    c.acc = rb_ary_new();
    EACH(obj, drop_i, &c);
    return c.acc;
}
IFN(drop_while_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    if (!CTX->flag && RTEST(yblk(CTX->blk, argc, argv))) return Qnil;
    CTX->flag = 1;
    rb_ary_push(CTX->acc, v);
    return Qnil;
}
static VALUE enum_drop_while(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    ectx c = {0};
    c.blk = need_block();
    c.acc = rb_ary_new();
    EACH(obj, drop_while_i, &c);
    return c.acc;
}
/* all?/any?/none?/one?: flag = modo (0 all, 1 any, 2 none, 3 one) */
IFN(pred_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    int t = CTX->arg != Qundef ? RTEST(rb_funcall(CTX->arg, rb13_id_eqq, 1, v)) : CTX->blk ? RTEST(yblk(CTX->blk, argc, argv)) : RTEST(v);
    switch (CTX->flag) {
    case 0: if (!t) { CTX->acc = Qfalse; rb_iter_break(); } break;
    case 1: if (t) { CTX->acc = Qtrue; rb_iter_break(); } break;
    case 2: if (t) { CTX->acc = Qfalse; rb_iter_break(); } break;
    case 3: if (t && ++CTX->n > 1) { CTX->acc = Qfalse; rb_iter_break(); } break;
    }
    return Qnil;
}
static VALUE pred_core(int argc, const VALUE *argv, VALUE obj, int mode) {
    rb13_check_arity(argc, 0, 1);
    ectx c = {0};
    c.flag = mode;
    c.arg = argc ? argv[0] : Qundef;
    c.blk = argc ? NULL : rb13_cur_block();
    c.acc = mode == 1 ? Qfalse : Qtrue;
    EACH(obj, pred_i, &c);
    if (mode == 3 && c.acc == Qtrue) return RB_BOOL(c.n == 1);
    return c.acc;
}
static VALUE enum_all(int argc, const VALUE *argv, VALUE obj) { return pred_core(argc, argv, obj, 0); }
static VALUE enum_any(int argc, const VALUE *argv, VALUE obj) { return pred_core(argc, argv, obj, 1); }
static VALUE enum_none(int argc, const VALUE *argv, VALUE obj) { return pred_core(argc, argv, obj, 2); }
static VALUE enum_one(int argc, const VALUE *argv, VALUE obj) { return pred_core(argc, argv, obj, 3); }
IFN(grep_i) {
    UNUSED_IFN;
    VALUE v = PACK();
    if (RTEST(rb_funcall(CTX->arg, rb13_id_eqq, 1, v)) == CTX->flag)
        rb_ary_push(CTX->acc, CTX->blk ? yblk1(CTX->blk, v) : v);
    return Qnil;
}
static VALUE grep_core(VALUE obj, VALUE pat, int keep) {
    ectx c = {0};
    c.arg = pat;
    c.flag = keep;
    c.blk = rb13_cur_block();
    c.acc = rb_ary_new();
    EACH(obj, grep_i, &c);
    return c.acc;
}
static VALUE enum_grep(VALUE obj, VALUE pat) { return grep_core(obj, pat, 1); }
static VALUE enum_grep_v(VALUE obj, VALUE pat) { return grep_core(obj, pat, 0); }
static VALUE enum_uniq(VALUE obj) {
    VALUE a = enum_to_a(0, NULL, obj);
    return rb_funcall_passing_block(a, rb_intern("uniq"), 0, NULL);
}
IFN(to_h_i) {
    UNUSED_IFN;
    VALUE v = CTX->blk ? yblk(CTX->blk, argc, argv) : PACK();
    VALUE p = rb_check_array_type(v);
    if (NIL_P(p)) rb_raise(rb_eTypeError, "wrong element type %s (expected array)", rb_obj_classname(v));
    if (RARRAY_LEN(p) != 2) rb_raise(rb_eArgError, "element has wrong array length (expected 2, was %ld)", RARRAY_LEN(p));
    rb_hash_aset(CTX->acc, RARRAY_AREF(p, 0), RARRAY_AREF(p, 1));
    return Qnil;
}
static VALUE enum_to_h(int argc, const VALUE *argv, VALUE obj) {
    ectx c = {0};
    c.acc = rb_hash_new();
    c.blk = rb13_cur_block();
    rb_block_call(obj, rb13_id_each, argc, argv, to_h_i, (VALUE)&c);
    return c.acc;
}
static VALUE enum_cycle(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    RETURN_ENUMERATOR(obj, argc, argv);
    long n = argc && !NIL_P(argv[0]) ? NUM2LONG(argv[0]) : -1;
    if (n == 0) return Qnil;
    VALUE a = enum_to_a(0, NULL, obj);
    rb13_block_t *b = need_block();
    if (!RARRAY_LEN(a)) return Qnil;
    while (n < 0 || n-- > 0) for (long i = 0; i < RARRAY_LEN(a); i++) yblk1(b, RARRAY_AREF(a, i));
    return Qnil;
}
static VALUE enum_chunk_while_core(VALUE obj, int negate) {
    rb13_block_t *b = need_block();
    VALUE a = enum_to_a(0, NULL, obj), res = rb_ary_new();
    if (!RARRAY_LEN(a)) return rb_funcall(res, rb_intern("each"), 0);
    VALUE cur = rb_ary_new_from_values(1, RARRAY_PTR(a));
    for (long i = 1; i < RARRAY_LEN(a); i++) {
        VALUE pr[2] = {RARRAY_AREF(a, i - 1), RARRAY_AREF(a, i)};
        int t = RTEST(yblk(b, 2, pr));
        if (negate) t = !t;
        if (t) rb_ary_push(cur, pr[1]);
        else { rb_ary_push(res, cur); cur = rb_ary_new_from_values(1, &pr[1]); }
    }
    rb_ary_push(res, cur);
    return rb13_enumeratorize(res, rb13_id_each, 0, NULL);
}
static VALUE enum_chunk_while(VALUE obj) { return enum_chunk_while_core(obj, 0); }
static VALUE enum_slice_when(VALUE obj) { return enum_chunk_while_core(obj, 1); }
static VALUE enum_chunk(VALUE obj) {
    RETURN_ENUMERATOR(obj, 0, NULL);
    rb13_block_t *b = need_block();
    VALUE a = enum_to_a(0, NULL, obj), res = rb_ary_new(), curk = Qundef, cur = Qnil;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE v = RARRAY_AREF(a, i), k = yblk1(b, v);
        if (NIL_P(k) || (SYMBOL_P(k) && rb_id2name(SYM2ID(k))[0] == '_' && !strcmp(rb_id2name(SYM2ID(k)), "_separator"))) {
            if (!NIL_P(cur)) rb_ary_push(res, rb_assoc_new(curk, cur));
            cur = Qnil;
            curk = Qundef;
            continue;
        }
        if (SYMBOL_P(k) && !strcmp(rb_id2name(SYM2ID(k)), "_alone")) {
            if (!NIL_P(cur)) rb_ary_push(res, rb_assoc_new(curk, cur));
            rb_ary_push(res, rb_assoc_new(k, rb_ary_new_from_values(1, &v)));
            cur = Qnil;
            curk = Qundef;
            continue;
        }
        if (curk != Qundef && rb13_obj_equal(k, curk)) rb_ary_push(cur, v);
        else {
            if (!NIL_P(cur)) rb_ary_push(res, rb_assoc_new(curk, cur));
            curk = k;
            cur = rb_ary_new_from_values(1, &v);
        }
    }
    if (!NIL_P(cur)) rb_ary_push(res, rb_assoc_new(curk, cur));
    return rb13_enumeratorize(res, rb13_id_each, 0, NULL);
}
static VALUE enum_lazy(VALUE obj);
static VALUE enum_each_entry_alias(int argc, const VALUE *argv, VALUE obj) { return enum_each_entry(argc, argv, obj); }

/* ------------------------------------------------------------------ Enumerator */
VALUE rb_enumeratorize_with_size(VALUE obj, VALUE meth, int argc, const VALUE *argv, VALUE (*size_fn)(VALUE, VALUE, VALUE)) {
    VALUE e = rb_obj_alloc(rb_cEnumerator);
    rb_ivar_set(e, id_obj, obj);
    rb_ivar_set(e, id_meth, meth);
    rb_ivar_set(e, id_args, argc ? rb_ary_new_from_values(argc, argv) : Qnil);
    VALUE sz = Qnil;
    if (size_fn) sz = size_fn(obj, argc ? rb_ary_new_from_values(argc, argv) : Qnil, e);
    rb_ivar_set(e, id_size, sz);
    return e;
}
VALUE rb_enumeratorize(VALUE obj, VALUE meth, int argc, const VALUE *argv) {
    return rb_enumeratorize_with_size(obj, meth, argc, argv, NULL);
}
VALUE rb13_enumeratorize(VALUE obj, ID meth, int argc, const VALUE *argv) {
    VALUE e = rb_enumeratorize(obj, ID2SYM(meth), argc, argv);
    /* tamanho preguiçoso das coleções nativas */
    if (ARRAY_P(obj) || HASH_P(obj) || (!SPECIAL_CONST_P(obj) && BUILTIN_TYPE(obj) == T_STRUCT && !rb_obj_is_kind_of(obj, rb_cRange))) {
        const char *m = rb_id2name(meth);
        if (strcmp(m, "cycle") && strcmp(m, "each_slice") && strcmp(m, "each_cons") && strcmp(m, "permutation") &&
            strcmp(m, "combination") && strcmp(m, "repeated_permutation") && strcmp(m, "repeated_combination") && strcmp(m, "product"))
            rb_ivar_set(e, id_size, ID2SYM(rb_intern("size")));
    }
    return e;
}
static VALUE enumerator_args(VALUE e) { VALUE a = rb_attr_get(e, id_args); return NIL_P(a) ? rb_ary_new() : a; }
static VALUE enumerator_initialize(int argc, const VALUE *argv, VALUE e) {
    rb13_check_arity(argc, 0, 1);
    VALUE p = rb_block_proc();
    VALUE g = rb_obj_alloc(cGenerator);
    rb_ivar_set(g, id_gen_proc, p);
    rb_ivar_set(e, id_obj, g);
    rb_ivar_set(e, id_meth, ID2SYM(rb13_id_each));
    rb_ivar_set(e, id_args, Qnil);
    rb_ivar_set(e, id_size, argc ? argv[0] : Qnil);
    return e;
}
static VALUE enumerator_init_copy(VALUE e, VALUE o) {
    rb_ivar_set(e, id_obj, rb_attr_get(o, id_obj));
    rb_ivar_set(e, id_meth, rb_attr_get(o, id_meth));
    rb_ivar_set(e, id_args, rb_attr_get(o, id_args));
    rb_ivar_set(e, id_size, rb_attr_get(o, id_size));
    rb_ivar_set(e, id_procs, rb_attr_get(o, id_procs));
    return e;
}
static VALUE enumerator_call(VALUE e, int argc, const VALUE *argv, rb13_block_t *blk) {
    VALUE args = enumerator_args(e);
    if (argc) { args = rb_ary_dup(args); rb_ary_cat(args, argv, argc); }
    return rb13_call(rb_attr_get(e, id_obj), SYM2ID(rb_attr_get(e, id_meth)), (int)RARRAY_LEN(args), RARRAY_PTR(args), blk, CALL_FCALL);
}
static VALUE enumerator_each(int argc, const VALUE *argv, VALUE e) {
    if (argc) {
        e = rb_obj_dup(e);
        VALUE a = rb_ary_dup(enumerator_args(e));
        rb_ary_cat(a, argv, argc);
        rb_ivar_set(e, id_args, a);
    }
    if (!rb_block_given_p()) return e;
    return enumerator_call(e, 0, NULL, rb13_cur_block());
}
IFN(with_index_i) {
    UNUSED_IFN;
    VALUE a[2] = {PACK(), CTX->acc};
    CTX->acc = rb13_int_plus(CTX->acc, INT2FIX(1));
    return yblk(CTX->blk, 2, a);
}
static VALUE enumerator_with_index(int argc, const VALUE *argv, VALUE e) {
    rb13_check_arity(argc, 0, 1);
    RETURN_ENUMERATOR(e, argc, argv);
    ectx c = {0};
    c.blk = need_block();
    c.acc = argc && !NIL_P(argv[0]) ? rb_to_int(argv[0]) : INT2FIX(0);
    return rb_block_call(e, rb13_id_each, 0, NULL, with_index_i, (VALUE)&c);
}
static VALUE enumerator_each_with_index(VALUE e) {
    RETURN_ENUMERATOR(e, 0, NULL);
    return enumerator_with_index(0, NULL, e);
}
IFN(with_object_i) { UNUSED_IFN; VALUE a[2] = {PACK(), CTX->acc}; yblk(CTX->blk, 2, a); return Qnil; }
static VALUE enumerator_with_object(VALUE e, VALUE memo) {
    RETURN_ENUMERATOR(e, 1, &memo);
    ectx c = {0};
    c.blk = need_block();
    c.acc = memo;
    rb_block_call(e, rb13_id_each, 0, NULL, with_object_i, (VALUE)&c);
    return memo;
}
static VALUE enumerator_size(VALUE e) {
    VALUE p = rb_attr_get(e, id_procs);
    VALUE s = rb_attr_get(e, id_size);
    if (!NIL_P(p) && RARRAY_LEN(p)) {
        /* Lazy: map mantém o tamanho, o resto o torna desconhecido */
        for (long i = 0; i < RARRAY_LEN(p); i++) {
            ID k = SYM2ID(RARRAY_AREF(RARRAY_AREF(p, i), 0));
            if (k != rb_intern("map") && k != rb_intern("with_index")) return Qnil;
        }
    }
    if (SYMBOL_P(s)) return rb_funcall(rb_attr_get(e, id_obj), SYM2ID(s), 0);
    if (!NIL_P(s) && rb_respond_to(s, rb13_id_call)) {
        VALUE args = enumerator_args(e);
        return rb_funcallv(s, rb13_id_call, (int)RARRAY_LEN(args), RARRAY_PTR(args));
    }
    if (NIL_P(s)) {
        VALUE obj = rb_attr_get(e, id_obj);
        ID m = SYM2ID(rb_attr_get(e, id_meth));
        if (m == rb13_id_each && (ARRAY_P(obj) || HASH_P(obj))) return rb_funcall(obj, rb13_id_size, 0);
        if (m == rb13_id_each && !SPECIAL_CONST_P(obj) && rb_obj_is_kind_of(obj, rb_cRange)) return rb_funcall(obj, rb13_id_size, 0);
    }
    return s;
}
static VALUE inspect_enum_r(VALUE e, VALUE d, int recur) {
    (void)d;
    VALUE cn = rb_class_path(rb_obj_class(e));
    if (recur) return rb_sprintf("#<%"PRIsVALUE": ...>", cn);
    VALUE obj = rb_attr_get(e, id_obj);
    VALUE s = rb_sprintf("#<%"PRIsVALUE": ", cn);
    if (!SPECIAL_CONST_P(obj) && rb_obj_class(obj) == cGenerator) {
        rb_str_buf_append(s, rb_any_to_s(obj));
    } else rb_str_buf_append(s, rb_inspect(obj));
    VALUE m = rb_attr_get(e, id_meth);
    VALUE p = rb_attr_get(e, id_procs);
    if (!NIL_P(p) && RARRAY_LEN(p)) {
        /* Lazy encadeado: #<Enumerator::Lazy: #<Enumerator::Lazy: 1..3>:map> */
        VALUE inner = RB13_STR("#<Enumerator::Lazy: ");
        rb_str_buf_append(inner, rb_inspect(obj));
        rb_str_cat(inner, ">", 1);
        for (long i = 0; i < RARRAY_LEN(p); i++) {
            VALUE x = RB13_STR("#<Enumerator::Lazy: ");
            rb_str_buf_append(x, inner);
            rb_str_cat(x, ":", 1);
            rb_str_buf_append(x, rb_sym2str(RARRAY_AREF(RARRAY_AREF(p, i), 0)));
            VALUE arg = RARRAY_AREF(RARRAY_AREF(p, i), 2);
            if (arg != Qundef && !NIL_P(arg)) { rb_str_cat(x, "(", 1); rb_str_buf_append(x, rb_inspect(arg)); rb_str_cat(x, ")", 1); }
            rb_str_cat(x, ">", 1);
            inner = x;
        }
        return inner;
    }
    if (SYMBOL_P(m) && !(SYM2ID(m) == rb13_id_each && !SPECIAL_CONST_P(obj) && rb_obj_class(obj) == rb13_cLazy)) {
        rb_str_cat(s, ":", 1);
        rb_str_buf_append(s, rb_sym2str(m));
        VALUE args = rb_attr_get(e, id_args);
        if (!NIL_P(args) && RARRAY_LEN(args)) {
            rb_str_cat(s, "(", 1);
            for (long i = 0; i < RARRAY_LEN(args); i++) {
                if (i) rb_str_cat(s, ", ", 2);
                rb_str_buf_append(s, rb_inspect(RARRAY_AREF(args, i)));
            }
            rb_str_cat(s, ")", 1);
        }
    }
    rb_str_cat(s, ">", 1);
    return s;
}
static VALUE enumerator_inspect(VALUE e) { return rb_exec_recursive(inspect_enum_r, e, Qnil); }

/* next/peek: o each corre numa Fiber que devolve um valor por vez */
static VALUE next_fiber_i(VALUE y, VALUE e, int argc, const VALUE *argv, VALUE blkarg);
IFN(next_yield_i) {
    UNUSED_IFN;
    VALUE pack = rb_ary_new_from_values(argc, argv);
    VALUE fed = rb_fiber_yield(1, &pack);
    (void)d;
    return fed;
}
static VALUE next_fiber_i(VALUE y, VALUE e, int argc, const VALUE *argv, VALUE blkarg) {
    (void)y; (void)argc; (void)argv; (void)blkarg;
    VALUE r = rb_block_call(e, rb13_id_each, 0, NULL, next_yield_i, e);
    rb_ivar_set(e, id_done_val, rb_ary_new_from_values(1, &r));
    return Qundef;
}
static VALUE stop_iteration(VALUE e) {
    VALUE dv = rb_attr_get(e, id_done_val);
    VALUE exc = rb_exc_new_cstr(rb_eStopIteration, "iteration reached an end");
    rb_ivar_set(exc, rb13_id_result, NIL_P(dv) ? Qnil : RARRAY_AREF(dv, 0));
    rb_exc_raise(exc);
    return Qnil;
}
static VALUE next_values_raw(VALUE e) {
    VALUE look = rb_attr_get(e, id_look);
    if (!NIL_P(look)) { rb_ivar_set(e, id_look, Qnil); return look; }
    if (!NIL_P(rb_attr_get(e, id_done_val))) stop_iteration(e);
    VALUE f = rb_attr_get(e, id_fib);
    if (NIL_P(f)) {
        f = rb_fiber_new(next_fiber_i, e);
        rb_ivar_set(e, id_fib, f);
    }
    VALUE r = rb_fiber_resume(f, 0, NULL);
    if (r == Qundef || !RTEST(rb_fiber_alive_p(f))) {
        rb_ivar_set(e, id_fib, Qnil);
        stop_iteration(e);
    }
    return r;
}
static VALUE vals_to_val(VALUE vs) {
    long n = RARRAY_LEN(vs);
    return n == 0 ? Qnil : n == 1 ? RARRAY_AREF(vs, 0) : rb_ary_dup(vs);
}
static VALUE enumerator_next_values(VALUE e) { return rb_ary_dup(next_values_raw(e)); }
static VALUE enumerator_next(VALUE e) { return vals_to_val(next_values_raw(e)); }
static VALUE enumerator_peek_values(VALUE e) {
    VALUE look = rb_attr_get(e, id_look);
    if (NIL_P(look)) { look = next_values_raw(e); rb_ivar_set(e, id_look, look); }
    return rb_ary_dup(look);
}
static VALUE enumerator_peek(VALUE e) { return vals_to_val(enumerator_peek_values(e)); }
static VALUE enumerator_rewind(VALUE e) {
    VALUE obj = rb_attr_get(e, id_obj);
    if (rb_respond_to(obj, rb_intern("rewind"))) rb_funcall(obj, rb_intern("rewind"), 0);
    rb_ivar_set(e, id_fib, Qnil);
    rb_ivar_set(e, id_look, Qnil);
    rb_ivar_set(e, id_done_val, Qnil);
    return e;
}
static VALUE enumerator_feed(VALUE e, VALUE v) {
    if (!NIL_P(rb_attr_get(e, id_feed))) rb_raise(rb_eTypeError, "feed value already set");
    rb_ivar_set(e, id_feed, v);
    return Qnil;
}
static VALUE enumerator_plus(VALUE a, VALUE b) {
    VALUE list = rb_ary_new_from_args(2, a, b);
    VALUE e = rb_enumeratorize(list, ID2SYM(rb_intern("__chain_each")), 0, NULL);
    return e;
}
IFN(chain_i) { UNUSED_IFN; return yblk(CTX->blk, argc, argv); }
static VALUE ary_chain_each(VALUE list) {
    ectx c = {0};
    c.blk = need_block();
    for (long i = 0; i < RARRAY_LEN(list); i++) EACH(RARRAY_AREF(list, i), chain_i, &c);
    return list;
}

/* Generator e Yielder */
static VALUE generator_initialize(int argc, const VALUE *argv, VALUE g) {
    rb13_check_arity(argc, 0, 1);
    rb_ivar_set(g, id_gen_proc, argc ? argv[0] : rb_block_proc());
    return g;
}
static VALUE generator_each(int argc, const VALUE *argv, VALUE g) {
    VALUE y = rb_obj_alloc(rb13_cYielder);
    rb_ivar_set(y, id_yproc, rb_block_proc());
    VALUE *a = alloca(sizeof(VALUE) * (size_t)(argc + 1));
    a[0] = y;
    memcpy(a + 1, argv, sizeof(VALUE) * (size_t)argc);
    return rb_proc_call_with_block(rb_attr_get(g, id_gen_proc), argc + 1, a, Qnil);
}
static VALUE yielder_yield(int argc, const VALUE *argv, VALUE y) {
    return rb_proc_call_with_block(rb_attr_get(y, id_yproc), argc, argv, Qnil);
}
static VALUE yielder_push(VALUE y, VALUE v) { yielder_yield(1, &v, y); return y; }
static VALUE yielder_to_proc_i(VALUE yy, VALUE y, int argc, const VALUE *argv, VALUE blkarg) {
    (void)yy; (void)blkarg;
    return yielder_yield(argc, argv, y);
}
static VALUE yielder_to_proc(VALUE y) { return rb_proc_new(yielder_to_proc_i, y); }

/* ------------------------------------------------------------------ Lazy */
/* cada passo: [tipo, proc, arg, estado] */
static VALUE lazy_new(VALUE src, VALUE procs) {
    VALUE e = rb_obj_alloc(rb13_cLazy);
    rb_ivar_set(e, id_obj, src);
    rb_ivar_set(e, id_meth, ID2SYM(rb13_id_each));
    rb_ivar_set(e, id_args, Qnil);
    rb_ivar_set(e, id_size, Qnil);
    rb_ivar_set(e, id_procs, procs);
    return e;
}
static VALUE enum_lazy(VALUE obj) {
    VALUE e = lazy_new(obj, rb_ary_new());
    VALUE s = Qnil;
    if (ARRAY_P(obj) || HASH_P(obj)) s = ID2SYM(rb_intern("size"));
    rb_ivar_set(e, id_size, s);
    return e;
}
static VALUE lazy_add(VALUE e, const char *kind, VALUE proc, VALUE arg) {
    VALUE procs = rb_ary_dup(rb_attr_get(e, id_procs));
    rb_ary_push(procs, rb_ary_new_from_args(4, ID2SYM(rb_intern(kind)), proc, arg, INT2FIX(0)));
    VALUE n = lazy_new(rb_attr_get(e, id_obj), procs);
    rb_ivar_set(n, id_size, rb_attr_get(e, id_size));
    return n;
}
typedef struct { VALUE procs; VALUE state; rb13_block_t *blk; int stop; } lazyctx;
static void lazy_feed(lazyctx *c, long from, VALUE v);
static void lazy_feed(lazyctx *c, long from, VALUE v) {
    for (long i = from; i < RARRAY_LEN(c->procs); i++) {
        VALUE st = RARRAY_AREF(c->procs, i);
        const char *k = rb_id2name(SYM2ID(RARRAY_AREF(st, 0)));
        VALUE proc = RARRAY_AREF(st, 1), arg = RARRAY_AREF(st, 2);
        VALUE *state = &RARRAY_PTR(c->state)[i];
        if (!strcmp(k, "map")) v = rb_funcall(proc, rb13_id_call, 1, v);
        else if (!strcmp(k, "select")) { if (!RTEST(rb_funcall(proc, rb13_id_call, 1, v))) return; }
        else if (!strcmp(k, "reject")) { if (RTEST(rb_funcall(proc, rb13_id_call, 1, v))) return; }
        else if (!strcmp(k, "filter_map")) { v = rb_funcall(proc, rb13_id_call, 1, v); if (!RTEST(v)) return; }
        else if (!strcmp(k, "grep")) {
            if (!RTEST(rb_funcall(arg, rb13_id_eqq, 1, v))) return;
            if (!NIL_P(proc)) v = rb_funcall(proc, rb13_id_call, 1, v);
        } else if (!strcmp(k, "grep_v")) {
            if (RTEST(rb_funcall(arg, rb13_id_eqq, 1, v))) return;
            if (!NIL_P(proc)) v = rb_funcall(proc, rb13_id_call, 1, v);
        } else if (!strcmp(k, "take_while")) {
            if (!RTEST(rb_funcall(proc, rb13_id_call, 1, v))) { c->stop = -1; rb_iter_break(); }
        } else if (!strcmp(k, "drop_while")) {
            if (*state == INT2FIX(0) && RTEST(rb_funcall(proc, rb13_id_call, 1, v))) return;
            *state = INT2FIX(1);
        } else if (!strcmp(k, "take")) {
            long n = FIX2LONG(*state) + 1, lim = NUM2LONG(arg);
            *state = LONG2FIX(n);
            if (n > lim) { c->stop = -1; rb_iter_break(); }
            if (n == lim) {
                /* último: entrega e para */
                lazy_feed(c, i + 1, v);
                c->stop = -1;
                rb_iter_break();
            }
        } else if (!strcmp(k, "drop")) {
            long n = FIX2LONG(*state);
            if (n < NUM2LONG(arg)) { *state = LONG2FIX(n + 1); return; }
        } else if (!strcmp(k, "with_index")) {
            long n = FIX2LONG(*state);
            *state = LONG2FIX(n + 1);
            VALUE idx = rb13_int_plus(NIL_P(arg) ? INT2FIX(0) : arg, LONG2FIX(n));
            if (!NIL_P(proc)) { rb_funcall(proc, rb13_id_call, 2, v, idx); }
            else v = rb_assoc_new(v, idx);
        } else if (!strcmp(k, "compact")) { if (NIL_P(v)) return; }
        else if (!strcmp(k, "uniq")) {
            VALUE key = NIL_P(proc) ? v : rb_funcall(proc, rb13_id_call, 1, v);
            if (rb_hash_lookup2(*state == INT2FIX(0) ? (*state = rb_hash_new()) : *state, key, Qundef) != Qundef) return;
            rb_hash_aset(*state, key, Qtrue);
        } else if (!strcmp(k, "flat_map")) {
            VALUE r = rb_funcall(proc, rb13_id_call, 1, v), a = rb_check_array_type(r);
            if (NIL_P(a)) { v = r; continue; }
            for (long j = 0; j < RARRAY_LEN(a); j++) lazy_feed(c, i + 1, RARRAY_AREF(a, j));
            return;
        } else if (!strcmp(k, "zip")) {
            long n = FIX2LONG(*state);
            *state = LONG2FIX(n + 1);
            VALUE t = rb_ary_new_from_values(1, &v);
            for (long j = 0; j < RARRAY_LEN(arg); j++) rb_ary_push(t, rb_ary_entry(RARRAY_AREF(arg, j), n));
            v = t;
        }
    }
    yblk1(c->blk, v);
}
IFN(lazy_each_i) { UNUSED_IFN; lazyctx *c = (lazyctx *)d; lazy_feed(c, 0, PACK()); return Qnil; }
static VALUE lazy_each(int argc, const VALUE *argv, VALUE e) {
    (void)argv;
    if (argc) rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 0)", argc);
    if (!rb_block_given_p()) return e;
    VALUE procs = rb_attr_get(e, id_procs);
    lazyctx c = {procs, rb_ary_new(), need_block(), 0};
    for (long i = 0; i < RARRAY_LEN(procs); i++) {
        VALUE st = RARRAY_AREF(procs, i);
        rb_ary_push(c.state, INT2FIX(0));
        if (SYM2ID(RARRAY_AREF(st, 0)) == rb_intern("take") && NUM2LONG(RARRAY_AREF(st, 2)) == 0) return e;
    }
    EACH(rb_attr_get(e, id_obj), lazy_each_i, &c);
    return e;
}
static VALUE lazy_map(VALUE e) { if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to call lazy map without a block"); return lazy_add(e, "map", rb_block_proc(), Qnil); }
static VALUE lazy_select(VALUE e) { if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to call lazy select without a block"); return lazy_add(e, "select", rb_block_proc(), Qnil); }
static VALUE lazy_reject(VALUE e) { if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to call lazy reject without a block"); return lazy_add(e, "reject", rb_block_proc(), Qnil); }
static VALUE lazy_filter_map(VALUE e) { return lazy_add(e, "filter_map", rb_block_proc(), Qnil); }
static VALUE lazy_flat_map(VALUE e) { if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to call lazy flat_map without a block"); return lazy_add(e, "flat_map", rb_block_proc(), Qnil); }
static VALUE lazy_grep(VALUE e, VALUE pat) { return lazy_add(e, "grep", rb_block_given_p() ? rb_block_proc() : Qnil, pat); }
static VALUE lazy_grep_v(VALUE e, VALUE pat) { return lazy_add(e, "grep_v", rb_block_given_p() ? rb_block_proc() : Qnil, pat); }
static VALUE lazy_take_while(VALUE e) { return lazy_add(e, "take_while", rb_block_proc(), Qnil); }
static VALUE lazy_drop_while(VALUE e) { return lazy_add(e, "drop_while", rb_block_proc(), Qnil); }
static VALUE lazy_take(VALUE e, VALUE n) {
    if (NUM2LONG(n) < 0) rb_raise(rb_eArgError, "attempt to take negative size");
    return lazy_add(e, "take", Qnil, n);
}
static VALUE lazy_drop(VALUE e, VALUE n) {
    if (NUM2LONG(n) < 0) rb_raise(rb_eArgError, "attempt to drop negative size");
    return lazy_add(e, "drop", Qnil, n);
}
static VALUE lazy_with_index(int argc, const VALUE *argv, VALUE e) {
    rb13_check_arity(argc, 0, 1);
    return lazy_add(e, "with_index", rb_block_given_p() ? rb_block_proc() : Qnil, argc ? rb_to_int(argv[0]) : Qnil);
}
static VALUE lazy_compact(VALUE e) { return lazy_add(e, "compact", Qnil, Qnil); }
static VALUE lazy_uniq(VALUE e) { return lazy_add(e, "uniq", rb_block_given_p() ? rb_block_proc() : Qnil, Qnil); }
static VALUE lazy_zip(int argc, const VALUE *argv, VALUE e) {
    VALUE arrs = rb_ary_new();
    for (int i = 0; i < argc; i++) {
        VALUE a = rb_check_array_type(argv[i]);
        if (NIL_P(a)) a = rb_funcall(argv[i], rb13_id_to_a, 0);
        rb_ary_push(arrs, a);
    }
    return lazy_add(e, "zip", Qnil, arrs);
}
static VALUE lazy_lazy(VALUE e) { return e; }
static VALUE lazy_force(int argc, const VALUE *argv, VALUE e) { return enum_to_a(argc, argv, e); }
static VALUE lazy_eager(VALUE e) { return rb13_enumeratorize(e, rb13_id_each, 0, NULL); }

/* ------------------------------------------------------------------ ArithmeticSequence */
static VALUE as_get(VALUE a, const char *n) { return rb_attr_get(a, rb_intern(n)); }
int rb_arithmetic_sequence_extract(VALUE obj, rb_arithmetic_sequence_components_t *c) {
    if (!SPECIAL_CONST_P(obj) && rb_obj_is_kind_of(obj, rb13_cArithSeq)) {
        c->begin = as_get(obj, "@begin");
        c->end = as_get(obj, "@end");
        c->step = as_get(obj, "@step");
        c->exclude_end = RTEST(as_get(obj, "@exclude_end"));
        return 1;
    }
    VALUE b, e;
    int x;
    if (rb_range_values(obj, &b, &e, &x)) {
        c->begin = b;
        c->end = e;
        c->step = INT2FIX(1);
        c->exclude_end = x;
        return 1;
    }
    return 0;
}
static int as_neg(VALUE step) { return RTEST(rb_funcall(step, rb13_id_lt, 1, INT2FIX(0))); }
static VALUE as_each(VALUE a) {
    if (!rb_block_given_p()) return a;
    rb_arithmetic_sequence_components_t c;
    rb_arithmetic_sequence_extract(a, &c);
    int neg = as_neg(c.step);
    if (FLOAT_P(c.begin) || FLOAT_P(c.end) || FLOAT_P(c.step)) {
        double b = rb_num2dbl(c.begin), s = rb_num2dbl(c.step);
        if (NIL_P(c.end)) for (long i = 0;; i++) rb_yield(DBL2NUM(b + i * s));
        double e = rb_num2dbl(c.end), n = floor((e - b) / s + 1e-9);
        for (long i = 0; i <= (long)n; i++) {
            double v = b + i * s;
            if (c.exclude_end && (neg ? v <= e : v >= e)) break;
            rb_yield(DBL2NUM(v));
        }
        return a;
    }
    VALUE v = c.begin;
    for (;;) {
        if (!NIL_P(c.end)) {
            int cmp = rb_cmpint(rb_funcall(v, rb13_id_cmp, 1, c.end), v, c.end);
            if (neg ? (cmp < 0 || (c.exclude_end && cmp == 0)) : (cmp > 0 || (c.exclude_end && cmp == 0))) break;
        }
        rb_yield(v);
        v = rb_funcall(v, '+', 1, c.step);
    }
    return a;
}
static VALUE as_begin(VALUE a) { return as_get(a, "@begin"); }
static VALUE as_end(VALUE a) { return as_get(a, "@end"); }
static VALUE as_step(VALUE a) { return as_get(a, "@step"); }
static VALUE as_excl(VALUE a) { return RB_BOOL(RTEST(as_get(a, "@exclude_end"))); }
static VALUE as_size(VALUE a) {
    rb_arithmetic_sequence_components_t c;
    rb_arithmetic_sequence_extract(a, &c);
    if (NIL_P(c.end)) return DBL2NUM(__builtin_inf());
    if (FLOAT_P(c.begin) || FLOAT_P(c.end) || FLOAT_P(c.step)) {
        double b = rb_num2dbl(c.begin), e = rb_num2dbl(c.end), s = rb_num2dbl(c.step);
        double n = floor((e - b) / s + 1e-9);
        if (n < 0) return INT2FIX(0);
        if (c.exclude_end && b + n * s == e) n -= 1;
        return rb_dbl2big(n + 1);
    }
    VALUE d = rb13_int_minus(c.end, c.begin);
    VALUE n = rb_funcall(d, rb_intern("div"), 1, c.step);
    if (as_neg(n)) return INT2FIX(0);
    if (c.exclude_end && RTEST(rb_equal(rb13_int_mul(n, c.step), d))) n = rb13_int_minus(n, INT2FIX(1));
    return rb13_int_plus(n, INT2FIX(1));
}
static VALUE as_last(int argc, const VALUE *argv, VALUE a) {
    VALUE all = enum_to_a(0, NULL, a);
    if (!argc) return RARRAY_LEN(all) ? RARRAY_AREF(all, RARRAY_LEN(all) - 1) : Qnil;
    long n = NUM2LONG(argv[0]), len = RARRAY_LEN(all);
    if (n > len) n = len;
    return rb_ary_subseq(all, len - n, n);
}
static VALUE as_eq(VALUE a, VALUE b) {
    if (SPECIAL_CONST_P(b) || !rb_obj_is_kind_of(b, rb13_cArithSeq)) return Qfalse;
    return RB_BOOL(rb13_obj_equal(as_begin(a), as_begin(b)) && rb13_obj_equal(as_end(a), as_end(b)) &&
                   rb13_obj_equal(as_step(a), as_step(b)) && as_excl(a) == as_excl(b));
}
static VALUE as_hash(VALUE a) {
    VALUE parts = rb_ary_new_from_args(4, as_begin(a), as_end(a), as_step(a), as_excl(a));
    return rb_hash(parts);
}
static VALUE as_inspect(VALUE a) {
    VALUE recv = as_get(a, "@receiver"), m = as_get(a, "@method");
    VALUE s = RB13_STR("(");
    rb_str_buf_append(s, rb_inspect(recv));
    rb_str_cat(s, ".", 1);
    rb_str_buf_append(s, rb_sym2str(m));
    VALUE args = as_get(a, "@args");
    if (!NIL_P(args) && RARRAY_LEN(args)) {
        rb_str_cat(s, "(", 1);
        for (long i = 0; i < RARRAY_LEN(args); i++) { if (i) rb_str_cat(s, ", ", 2); rb_str_buf_append(s, rb_inspect(RARRAY_AREF(args, i))); }
        rb_str_cat(s, ")", 1);
    } else if (SYM2ID(m) == rb_intern("step")) {
        rb_str_cat(s, "(", 1);
        rb_str_buf_append(s, rb_inspect(as_step(a)));
        rb_str_cat(s, ")", 1);
    }
    rb_str_cat(s, ")", 1);
    return s;
}

void rb13_init_enum(void) {
    id_obj = rb_intern("__obj__");
    id_meth = rb_intern("__meth__");
    id_args = rb_intern("__args__");
    id_size = rb_intern("__size__");
    id_fib = rb_intern("__fib__");
    id_look = rb_intern("__look__");
    id_done_val = rb_intern("__done__");
    id_procs = rb_intern("__procs__");
    id_gen_proc = rb_intern("__proc__");
    id_yproc = rb_intern("__yproc__");
    id_feed = rb_intern("__feed__");
    (void)eStopIteration_dummy;

    VALUE E = rb13_enumerable_module();
    rb_define_method(E, "to_a", (VALUE(*)())enum_to_a, -1);
    rb_define_method(E, "entries", (VALUE(*)())enum_to_a, -1);
    rb_define_method(E, "to_h", (VALUE(*)())enum_to_h, -1);
    rb_define_method(E, "map", (VALUE(*)())enum_map, 0);
    rb_define_method(E, "collect", (VALUE(*)())enum_map, 0);
    rb_define_method(E, "flat_map", (VALUE(*)())enum_flat_map, 0);
    rb_define_method(E, "collect_concat", (VALUE(*)())enum_flat_map, 0);
    rb_define_method(E, "select", (VALUE(*)())enum_select, 0);
    rb_define_method(E, "filter", (VALUE(*)())enum_select, 0);
    rb_define_method(E, "find_all", (VALUE(*)())enum_select, 0);
    rb_define_method(E, "filter_map", (VALUE(*)())enum_filter_map, 0);
    rb_define_method(E, "reject", (VALUE(*)())enum_reject, 0);
    rb_define_method(E, "find", (VALUE(*)())enum_find, -1);
    rb_define_method(E, "detect", (VALUE(*)())enum_find, -1);
    rb_define_method(E, "find_index", (VALUE(*)())enum_find_index, -1);
    rb_define_method(E, "first", (VALUE(*)())enum_first, -1);
    rb_define_method(E, "include?", (VALUE(*)())enum_include, 1);
    rb_define_method(E, "member?", (VALUE(*)())enum_include, 1);
    rb_define_method(E, "inject", (VALUE(*)())enum_inject, -1);
    rb_define_method(E, "reduce", (VALUE(*)())enum_inject, -1);
    rb_define_method(E, "sum", (VALUE(*)())enum_sum, -1);
    rb_define_method(E, "count", (VALUE(*)())enum_count, -1);
    rb_define_method(E, "min", (VALUE(*)())enum_min, -1);
    rb_define_method(E, "max", (VALUE(*)())enum_max, -1);
    rb_define_method(E, "minmax", (VALUE(*)())enum_minmax, 0);
    rb_define_method(E, "min_by", (VALUE(*)())enum_min_by, -1);
    rb_define_method(E, "max_by", (VALUE(*)())enum_max_by, -1);
    rb_define_method(E, "minmax_by", (VALUE(*)())enum_minmax_by, 0);
    rb_define_method(E, "sort", (VALUE(*)())enum_sort, 0);
    rb_define_method(E, "sort_by", (VALUE(*)())enum_sort_by, 0);
    rb_define_method(E, "group_by", (VALUE(*)())enum_group_by, 0);
    rb_define_method(E, "partition", (VALUE(*)())enum_partition, 0);
    rb_define_method(E, "tally", (VALUE(*)())enum_tally, 0);
    rb_define_method(E, "each_slice", (VALUE(*)())enum_each_slice, 1);
    rb_define_method(E, "each_cons", (VALUE(*)())enum_each_cons, 1);
    rb_define_method(E, "each_with_index", (VALUE(*)())enum_each_with_index, -1);
    rb_define_method(E, "each_with_object", (VALUE(*)())enum_each_with_object, 1);
    rb_define_method(E, "each_entry", (VALUE(*)())enum_each_entry_alias, -1);
    rb_define_method(E, "reverse_each", (VALUE(*)())enum_reverse_each, -1);
    rb_define_method(E, "zip", (VALUE(*)())enum_zip, -1);
    rb_define_method(E, "take", (VALUE(*)())enum_take, 1);
    rb_define_method(E, "take_while", (VALUE(*)())enum_take_while, 0);
    rb_define_method(E, "drop", (VALUE(*)())enum_drop, 1);
    rb_define_method(E, "drop_while", (VALUE(*)())enum_drop_while, 0);
    rb_define_method(E, "all?", (VALUE(*)())enum_all, -1);
    rb_define_method(E, "any?", (VALUE(*)())enum_any, -1);
    rb_define_method(E, "none?", (VALUE(*)())enum_none, -1);
    rb_define_method(E, "one?", (VALUE(*)())enum_one, -1);
    rb_define_method(E, "grep", (VALUE(*)())enum_grep, 1);
    rb_define_method(E, "grep_v", (VALUE(*)())enum_grep_v, 1);
    rb_define_method(E, "uniq", (VALUE(*)())enum_uniq, 0);
    rb_define_method(E, "cycle", (VALUE(*)())enum_cycle, -1);
    rb_define_method(E, "chunk_while", (VALUE(*)())enum_chunk_while, 0);
    rb_define_method(E, "slice_when", (VALUE(*)())enum_slice_when, 0);
    rb_define_method(E, "chunk", (VALUE(*)())enum_chunk, 0);
    rb_define_method(E, "lazy", (VALUE(*)())enum_lazy, 0);

    VALUE C = rb_cEnumerator = rb_define_class("Enumerator", rb_cObject);
    rb_include_module(C, E);
    rb_define_method(C, "initialize", (VALUE(*)())enumerator_initialize, -1);
    rb_define_method(C, "initialize_copy", (VALUE(*)())enumerator_init_copy, 1);
    rb_define_method(C, "each", (VALUE(*)())enumerator_each, -1);
    rb_define_method(C, "with_index", (VALUE(*)())enumerator_with_index, -1);
    rb_define_method(C, "each_with_index", (VALUE(*)())enumerator_each_with_index, 0);
    rb_define_method(C, "with_object", (VALUE(*)())enumerator_with_object, 1);
    rb_define_method(C, "each_with_object", (VALUE(*)())enumerator_with_object, 1);
    rb_define_method(C, "size", (VALUE(*)())enumerator_size, 0);
    rb_define_method(C, "inspect", (VALUE(*)())enumerator_inspect, 0);
    rb_define_method(C, "next", (VALUE(*)())enumerator_next, 0);
    rb_define_method(C, "next_values", (VALUE(*)())enumerator_next_values, 0);
    rb_define_method(C, "peek", (VALUE(*)())enumerator_peek, 0);
    rb_define_method(C, "peek_values", (VALUE(*)())enumerator_peek_values, 0);
    rb_define_method(C, "rewind", (VALUE(*)())enumerator_rewind, 0);
    rb_define_method(C, "feed", (VALUE(*)())enumerator_feed, 1);
    rb_define_method(C, "+", (VALUE(*)())enumerator_plus, 1);
    rb_define_private_method(rb_cArray, "__chain_each", (VALUE(*)())ary_chain_each, 0);

    cGenerator = rb_define_class_under(C, "Generator", rb_cObject);
    rb_include_module(cGenerator, E);
    rb_define_method(cGenerator, "initialize", (VALUE(*)())generator_initialize, -1);
    rb_define_method(cGenerator, "each", (VALUE(*)())generator_each, -1);

    rb13_cYielder = rb_define_class_under(C, "Yielder", rb_cObject);
    rb_define_method(rb13_cYielder, "yield", (VALUE(*)())yielder_yield, -1);
    rb_define_method(rb13_cYielder, "call", (VALUE(*)())yielder_yield, -1);
    rb_define_method(rb13_cYielder, "<<", (VALUE(*)())yielder_push, 1);
    rb_define_method(rb13_cYielder, "to_proc", (VALUE(*)())yielder_to_proc, 0);

    VALUE L = rb13_cLazy = rb_define_class_under(C, "Lazy", C);
    rb_define_method(L, "each", (VALUE(*)())lazy_each, -1);
    rb_define_method(L, "map", (VALUE(*)())lazy_map, 0);
    rb_define_method(L, "collect", (VALUE(*)())lazy_map, 0);
    rb_define_method(L, "select", (VALUE(*)())lazy_select, 0);
    rb_define_method(L, "filter", (VALUE(*)())lazy_select, 0);
    rb_define_method(L, "find_all", (VALUE(*)())lazy_select, 0);
    rb_define_method(L, "reject", (VALUE(*)())lazy_reject, 0);
    rb_define_method(L, "filter_map", (VALUE(*)())lazy_filter_map, 0);
    rb_define_method(L, "flat_map", (VALUE(*)())lazy_flat_map, 0);
    rb_define_method(L, "collect_concat", (VALUE(*)())lazy_flat_map, 0);
    rb_define_method(L, "grep", (VALUE(*)())lazy_grep, 1);
    rb_define_method(L, "grep_v", (VALUE(*)())lazy_grep_v, 1);
    rb_define_method(L, "take_while", (VALUE(*)())lazy_take_while, 0);
    rb_define_method(L, "drop_while", (VALUE(*)())lazy_drop_while, 0);
    rb_define_method(L, "take", (VALUE(*)())lazy_take, 1);
    rb_define_method(L, "drop", (VALUE(*)())lazy_drop, 1);
    rb_define_method(L, "with_index", (VALUE(*)())lazy_with_index, -1);
    rb_define_method(L, "each_with_index", (VALUE(*)())lazy_with_index, -1);
    rb_define_method(L, "compact", (VALUE(*)())lazy_compact, 0);
    rb_define_method(L, "uniq", (VALUE(*)())lazy_uniq, 0);
    rb_define_method(L, "zip", (VALUE(*)())lazy_zip, -1);
    rb_define_method(L, "lazy", (VALUE(*)())lazy_lazy, 0);
    rb_define_method(L, "force", (VALUE(*)())lazy_force, -1);
    rb_define_method(L, "to_a", (VALUE(*)())lazy_force, -1);
    rb_define_method(L, "eager", (VALUE(*)())lazy_eager, 0);

    VALUE A = rb13_cArithSeq = rb_define_class_under(C, "ArithmeticSequence", C);
    rb_undef_alloc_func(A);
    rb_define_alloc_func(A, rb_get_alloc_func(rb_cObject));
    rb_define_method(A, "each", (VALUE(*)())as_each, 0);
    rb_define_method(A, "begin", (VALUE(*)())as_begin, 0);
    rb_define_method(A, "end", (VALUE(*)())as_end, 0);
    rb_define_method(A, "step", (VALUE(*)())as_step, 0);
    rb_define_method(A, "exclude_end?", (VALUE(*)())as_excl, 0);
    rb_define_method(A, "size", (VALUE(*)())as_size, 0);
    rb_define_method(A, "last", (VALUE(*)())as_last, -1);
    rb_define_method(A, "==", (VALUE(*)())as_eq, 1);
    rb_define_method(A, "===", (VALUE(*)())as_eq, 1);
    rb_define_method(A, "eql?", (VALUE(*)())as_eq, 1);
    rb_define_method(A, "hash", (VALUE(*)())as_hash, 0);
    rb_define_method(A, "inspect", (VALUE(*)())as_inspect, 0);
    rb_define_method(A, "to_s", (VALUE(*)())as_inspect, 0);
}
