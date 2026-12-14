/*
 * mOS libSystem — Ruby.framework (onda 13): Hash (tabela st ordenada por inserção, como o Ruby 1.9+), Struct
 * (classe gerada com os membros no ivar oculto __members__) e Range (um T_STRUCT de 3 campos: begin, end, excl).
 */
#include "ruby_onda13.h"

VALUE rb_cHash, rb_cStruct, rb_cRange;
#define RB13_INF (__builtin_inf())

/* ------------------------------------------------------------------ tipos de chave */
st_index_t rb13_obj_hash_val(VALUE v) {
    if (FIXNUM_P(v)) return st_hash_uint(0x7a3c, (st_index_t)v);
    if (SYMBOL_P(v) || v == Qnil || v == Qtrue || v == Qfalse) return st_hash_uint(0x51ed, (st_index_t)v);
    if (FLONUM_P(v) || FLOAT_P(v)) {
        double d = rb_float_value(v);
        if (d == 0.0) d = 0.0;   /* -0.0 e 0.0 têm o mesmo hash */
        return st_hash(&d, sizeof d, 0x2f1b);
    }
    if (STRING_P(v) && rb_method_basic_definition_p(rb_cString, rb13_id_hash)) return rb_str_hash(v);
    VALUE h = rb_hash(v);
    return st_hash_uint(0x33a1, (st_index_t)FIX2LONG(h));
}
int rb13_eql_cmp(st_data_t a, st_data_t b) {
    VALUE x = (VALUE)a, y = (VALUE)b;
    if (x == y) return 0;
    if (STRING_P(x) && STRING_P(y) && rb_method_basic_definition_p(rb_cString, rb13_id_eql))
        return !RTEST(rb_str_equal(x, y));
    if (FLOAT_P(x) && FLOAT_P(y)) return !(rb_float_value(x) == rb_float_value(y));
    if (SPECIAL_CONST_P(x) && SPECIAL_CONST_P(y) && !FLONUM_P(x)) return 1;
    return !rb_eql(x, y);
}
static st_index_t ident_hash(st_data_t k) { return st_hash_uint(0x1d3e, (st_index_t)k); }
static int ident_cmp(st_data_t a, st_data_t b) { return a != b; }
const struct st_hash_type rb13_objhash = {rb13_eql_cmp, rb13_obj_hash_val};
const struct st_hash_type rb13_identhash = {ident_cmp, ident_hash};

/* ------------------------------------------------------------------ núcleo */
static VALUE hash_alloc(VALUE klass) {
    VALUE h = rb13_newobj(klass, T_HASH);
    RHASH(h)->tbl = NULL;
    RHASH(h)->ifnone = Qnil;
    RHASH(h)->iter_lev = 0;
    return h;
}
static st_table *htbl(VALUE h) {
    if (!RHASH(h)->tbl)
        RHASH(h)->tbl = st_init_table((RBASIC(h)->flags & FL_HASH_COMPARE_BY_ID) ? &rb13_identhash : &rb13_objhash);
    return RHASH(h)->tbl;
}
st_table *rb_hash_tbl(VALUE h, const char *file, int line) { (void)file; (void)line; return htbl(h); }
VALUE rb_hash_new(void) { return hash_alloc(rb_cHash); }
VALUE rb_hash_new_with_size(long n) {
    VALUE h = hash_alloc(rb_cHash);
    if (n > 0) RHASH(h)->tbl = st_init_table_with_size(&rb13_objhash, (st_index_t)n);
    return h;
}
size_t rb_hash_size_num(VALUE h) { return RHASH(h)->tbl ? (size_t)RHASH(h)->tbl->num_entries : 0; }
VALUE rb_hash_size(VALUE h) { return LONG2NUM((long)rb_hash_size_num(h)); }
long rb13_hash_iter_begin(VALUE h) { return ++RHASH(h)->iter_lev; }
void rb13_hash_iter_end(VALUE h) { if (RHASH(h)->iter_lev > 0) RHASH(h)->iter_lev--; }
static void hash_modify(VALUE h) { rb13_check_frozen(h); }
VALUE rb_hash_freeze(VALUE h) { return rb_obj_freeze(h); }
VALUE rb_hash_set_ifnone(VALUE h, VALUE ifnone) { RHASH(h)->ifnone = ifnone; return h; }
VALUE rb_check_hash_type(VALUE v) { return rb_check_convert_type(v, T_HASH, "Hash", "to_hash"); }
static VALUE to_hash(VALUE v) { return rb_convert_type(v, T_HASH, "Hash", "to_hash"); }

VALUE rb_hash_lookup2(VALUE h, VALUE k, VALUE def) {
    st_data_t v;
    if (!RHASH(h)->tbl || !st_lookup(RHASH(h)->tbl, (st_data_t)k, &v)) return def;
    return (VALUE)v;
}
VALUE rb_hash_lookup(VALUE h, VALUE k) { return rb_hash_lookup2(h, k, Qnil); }
static VALUE hash_default_value(VALUE h, VALUE k) {
    if (rb_obj_class(h) != rb_cHash || !rb_method_basic_definition_p(rb_cHash, rb_intern("default")))
        return rb_funcall(h, rb_intern("default"), 1, k);
    if (RBASIC(h)->flags & FL_HASH_PROC_DEFAULT) return rb_funcall(RHASH(h)->ifnone, rb13_id_call, 2, h, k);
    return RHASH(h)->ifnone;
}
VALUE rb_hash_aref(VALUE h, VALUE k) {
    VALUE v = rb_hash_lookup2(h, k, Qundef);
    return v == Qundef ? hash_default_value(h, k) : v;
}
VALUE rb_hash_fetch(VALUE h, VALUE k) {
    VALUE v = rb_hash_lookup2(h, k, Qundef);
    if (v == Qundef) {
        VALUE e = rb_exc_new_str(rb_eKeyError, rb_sprintf("key not found: %+"PRIsVALUE, k));
        rb_ivar_set(e, rb13_id_receiver, h);
        rb_ivar_set(e, rb13_id_key, k);
        rb_exc_raise(e);
    }
    return v;
}
static void hash_store_raw(VALUE h, VALUE k, VALUE v) {
    st_table *t = htbl(h);
    st_data_t old;
    if (RHASH(h)->iter_lev > 0 && !st_lookup(t, (st_data_t)k, &old))
        rb_raise(rb_eRuntimeError, "can't add a new key into hash during iteration");
    st_insert(t, (st_data_t)k, (st_data_t)v);
}
VALUE rb_hash_aset(VALUE h, VALUE k, VALUE v) {
    hash_modify(h);
    if (STRING_P(k) && !OBJ_FROZEN(k) && !(RBASIC(h)->flags & FL_HASH_COMPARE_BY_ID)) {
        st_data_t old;
        if (!RHASH(h)->tbl || !st_lookup(RHASH(h)->tbl, (st_data_t)k, &old)) k = rb_str_new_frozen(k);
    }
    hash_store_raw(h, k, v);
    return v;
}
VALUE rb_hash_delete(VALUE h, VALUE k) {
    hash_modify(h);
    st_data_t key = (st_data_t)k, v;
    if (RHASH(h)->tbl && st_delete(RHASH(h)->tbl, &key, &v)) return (VALUE)v;
    return Qnil;
}
VALUE rb_hash_clear(VALUE h) {
    hash_modify(h);
    if (RHASH(h)->tbl) {
        if (RHASH(h)->iter_lev > 0) {
            st_index_t i = 0;
            st_data_t k;
            while (rb13_st_next(RHASH(h)->tbl, &i, &k, NULL)) { st_data_t kk = k; st_delete(RHASH(h)->tbl, &kk, NULL); }
        } else st_clear(RHASH(h)->tbl);
    }
    return h;
}
VALUE rb_hash_dup(VALUE h) {
    VALUE r = hash_alloc(rb_obj_class(h));
    RBASIC(r)->flags |= RBASIC(h)->flags & (FL_HASH_PROC_DEFAULT | FL_HASH_COMPARE_BY_ID);
    if (RHASH(h)->tbl) RHASH(r)->tbl = st_copy(RHASH(h)->tbl);
    RHASH(r)->ifnone = RHASH(h)->ifnone;
    return r;
}
/* percurso seguro: o callback pode apagar chaves; inserir uma chave nova dá erro */
typedef struct { VALUE h; } iterctx;
static VALUE hash_iter_ensure(VALUE h) { rb13_hash_iter_end(h); return Qnil; }
typedef struct { VALUE h; int (*func)(VALUE, VALUE, VALUE); VALUE arg; } foreachctx;
static VALUE hash_foreach_body(VALUE p) {
    foreachctx *c = (foreachctx *)p;
    st_table *t = RHASH(c->h)->tbl;
    st_index_t i = 0;
    st_data_t k, v;
    while (t && rb13_st_next(t, &i, &k, &v)) {
        int r = c->func((VALUE)k, (VALUE)v, c->arg);
        if (r == ST_STOP) break;
        if (r == ST_DELETE) { st_data_t kk = k; st_delete(t, &kk, NULL); }
        t = RHASH(c->h)->tbl;
    }
    return Qnil;
}
void rb_hash_foreach(VALUE h, int (*func)(VALUE, VALUE, VALUE), VALUE arg) {
    if (!RHASH(h)->tbl || !RHASH(h)->tbl->num_entries) return;
    foreachctx c = {h, func, arg};
    rb13_hash_iter_begin(h);
    rb_ensure(hash_foreach_body, (VALUE)&c, hash_iter_ensure, h);
}
static int keys_i(VALUE k, VALUE v, VALUE a) { (void)v; rb_ary_push(a, k); return ST_CONTINUE; }
static int values_i(VALUE k, VALUE v, VALUE a) { (void)k; rb_ary_push(a, v); return ST_CONTINUE; }
static int pairs_i(VALUE k, VALUE v, VALUE a) { rb_ary_push(a, rb_assoc_new(k, v)); return ST_CONTINUE; }
VALUE rb13_hash_keys(VALUE h) { VALUE a = rb_ary_new_capa((long)rb_hash_size_num(h)); rb_hash_foreach(h, keys_i, a); return a; }
static VALUE hash_values(VALUE h) { VALUE a = rb_ary_new_capa((long)rb_hash_size_num(h)); rb_hash_foreach(h, values_i, a); return a; }
static VALUE hash_to_a(VALUE h) { VALUE a = rb_ary_new_capa((long)rb_hash_size_num(h)); rb_hash_foreach(h, pairs_i, a); return a; }
typedef struct { VALUE h, func_data; VALUE (*func)(VALUE, VALUE, VALUE); } upd_t;
static int update_by_i(VALUE k, VALUE v, VALUE p) {
    upd_t *u = (upd_t *)p;
    VALUE old = rb_hash_lookup2(u->h, k, Qundef);
    if (old != Qundef && u->func) v = u->func(k, old, v);
    rb_hash_aset(u->h, k, v);
    return ST_CONTINUE;
}
VALUE rb_hash_update_by(VALUE h1, VALUE h2, VALUE (*func)(VALUE, VALUE, VALUE)) {
    hash_modify(h1);
    h2 = to_hash(h2);
    upd_t u = {h1, Qnil, func};
    rb_hash_foreach(h2, update_by_i, (VALUE)&u);
    return h1;
}
void rb_hash_bulk_insert_into_st_table(long argc, const VALUE *argv, VALUE h) {
    for (long i = 0; i + 1 < argc; i += 2) rb_hash_aset(h, argv[i], argv[i + 1]);
}
VALUE rb_hash_start(st_index_t h) { return (VALUE)st_hash_start(h); }
static int delete_if_i(VALUE k, VALUE v, VALUE a) { (void)a; return RTEST(rb_yield_values(2, k, v)) ? ST_DELETE : ST_CONTINUE; }
VALUE rb_hash_delete_if(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    hash_modify(h);
    rb_hash_foreach(h, delete_if_i, Qnil);
    return h;
}

/* ------------------------------------------------------------------ bloco com 1 ou 2 valores */
static int block_wants_two(void) {
    rb13_block_t *b = rb13_cur_block();
    if (!b) return 0;
    if (b->kind == BLK_PROC && !NIL_P(b->proc)) return rb_proc_arity(b->proc) > 1;
    return 0;
}
static VALUE yield_pair(VALUE k, VALUE v, int two) { return two ? rb_yield_values(2, k, v) : rb_yield(rb_assoc_new(k, v)); }

/* ------------------------------------------------------------------ métodos Ruby */
static VALUE hash_alloc_m(VALUE k) { return hash_alloc(k); }
static VALUE hash_initialize(int argc, const VALUE *argv, VALUE h) {
    hash_modify(h);
    if (rb_block_given_p()) {
        rb13_check_arity(argc, 0, 0);
        VALUE p = rb_block_proc();
        int ar = rb_proc_arity(p);
        if (RTEST(rb_proc_lambda_p(p)) && ar != 2 && (ar >= 0 || ar < -3))
            rb_raise(rb_eTypeError, "default_proc takes two arguments (2 for %d)", ar);
        RHASH(h)->ifnone = p;
        RBASIC(h)->flags |= FL_HASH_PROC_DEFAULT;
    } else {
        rb13_check_arity(argc, 0, 1);
        RHASH(h)->ifnone = argc ? argv[0] : Qnil;
    }
    return h;
}
static VALUE hash_s_create(int argc, const VALUE *argv, VALUE klass) {
    if (argc == 1) {
        VALUE t = rb_check_hash_type(argv[0]);
        if (!NIL_P(t)) {
            VALUE h = hash_alloc(klass);
            if (RHASH(t)->tbl) RHASH(h)->tbl = st_copy(RHASH(t)->tbl);
            return h;
        }
        t = rb_check_array_type(argv[0]);
        if (!NIL_P(t)) {
            VALUE h = hash_alloc(klass);
            for (long i = 0; i < RARRAY_LEN(t); i++) {
                VALUE e = rb_check_array_type(RARRAY_AREF(t, i));
                if (NIL_P(e)) rb_raise(rb_eArgError, "wrong element type %s at %ld (expected array)", rb_obj_classname(RARRAY_AREF(t, i)), i);
                long n = RARRAY_LEN(e);
                if (n < 1 || n > 2) rb_raise(rb_eArgError, "invalid number of elements (%ld for 1..2)", n);
                rb_hash_aset(h, RARRAY_AREF(e, 0), n == 2 ? RARRAY_AREF(e, 1) : Qnil);
            }
            return h;
        }
    }
    if (argc % 2) rb_raise(rb_eArgError, "odd number of arguments for Hash");
    VALUE h = hash_alloc(klass);
    rb_hash_bulk_insert_into_st_table(argc, argv, h);
    return h;
}
static VALUE hash_s_try_convert(VALUE k, VALUE v) { (void)k; return rb_check_hash_type(v); }
static VALUE hash_replace(VALUE h, VALUE o) {
    hash_modify(h);
    o = to_hash(o);
    if (h == o) return h;
    rb_hash_clear(h);
    if (RHASH(o)->tbl) {
        st_index_t i = 0;
        st_data_t k, v;
        while (rb13_st_next(RHASH(o)->tbl, &i, &k, &v)) hash_store_raw(h, (VALUE)k, (VALUE)v);
    }
    RHASH(h)->ifnone = RHASH(o)->ifnone;
    RBASIC(h)->flags = (RBASIC(h)->flags & ~FL_HASH_PROC_DEFAULT) | (RBASIC(o)->flags & FL_HASH_PROC_DEFAULT);
    return h;
}
static VALUE hash_rehash(VALUE h) {
    if (RHASH(h)->iter_lev > 0) rb_raise(rb_eRuntimeError, "rehash during iteration");
    hash_modify(h);
    if (!RHASH(h)->tbl) return h;
    st_table *old = RHASH(h)->tbl, *n = st_init_table_with_size(old->type, old->num_entries);
    st_index_t i = 0;
    st_data_t k, v;
    while (rb13_st_next(old, &i, &k, &v)) st_insert(n, k, v);
    RHASH(h)->tbl = n;
    st_free_table(old);
    return h;
}
static VALUE hash_to_hash(VALUE h) { return h; }
static VALUE hash_to_h(VALUE h) {
    if (rb_block_given_p()) {
        VALUE r = rb_hash_new();
        st_index_t i = 0;
        st_data_t k, v;
        while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
            VALUE p = rb_check_array_type(rb_yield_values(2, (VALUE)k, (VALUE)v));
            if (NIL_P(p) || RARRAY_LEN(p) != 2) rb_raise(rb_eTypeError, "wrong element type (expected array of 2)");
            rb_hash_aset(r, RARRAY_AREF(p, 0), RARRAY_AREF(p, 1));
        }
        return r;
    }
    if (rb_obj_class(h) != rb_cHash) {
        VALUE r = rb_hash_dup(h);
        RBASIC(r)->klass = rb_cHash;
        return r;
    }
    return h;
}
static VALUE inspect_hash(VALUE h, VALUE d, int recur) {
    (void)d;
    if (recur) return RB13_STR("{...}");
    VALUE s = rb_usascii_str_new("{", 1);
    st_index_t i = 0;
    st_data_t k, v;
    int first = 1;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        if (!first) rb_str_cat(s, ", ", 2);
        first = 0;
        VALUE ks = rb_inspect((VALUE)k);
        if (rb13_enc_idx_of(ks) != ENCI_USASCII && RSTRING_LEN(s) == 1) rb13_enc_set_idx(s, rb13_enc_idx_of(ks));
        rb_str_buf_append(s, ks);
        rb_str_cat(s, "=>", 2);
        rb_str_buf_append(s, rb_inspect((VALUE)v));
    }
    rb_str_cat(s, "}", 1);
    return s;
}
static VALUE hash_inspect(VALUE h) {
    if (!rb_hash_size_num(h)) return RB13_STR("{}");
    return rb_exec_recursive(inspect_hash, h, Qnil);
}
static VALUE hash_eq_recur(VALUE a, VALUE b, int recur) {
    if (recur) return Qtrue;
    st_index_t i = 0;
    st_data_t k, v;
    VALUE eql = RARRAY_AREF(b, 1);
    b = RARRAY_AREF(b, 0);
    while (RHASH(a)->tbl && rb13_st_next(RHASH(a)->tbl, &i, &k, &v)) {
        VALUE w = rb_hash_lookup2(b, (VALUE)k, Qundef);
        if (w == Qundef) return Qfalse;
        if (RTEST(eql) ? !rb_eql((VALUE)v, w) : !rb13_obj_equal((VALUE)v, w)) return Qfalse;
    }
    return Qtrue;
}
static VALUE hash_equal(VALUE a, VALUE b, int eql) {
    if (a == b) return Qtrue;
    if (!HASH_P(b)) {
        if (!rb_respond_to(b, rb13_id_to_hash)) return Qfalse;
        return eql ? RB_BOOL(rb_eql(b, a)) : rb_equal(b, a);
    }
    if (rb_hash_size_num(a) != rb_hash_size_num(b)) return Qfalse;
    return rb_exec_recursive_paired(hash_eq_recur, a, b, rb_assoc_new(b, RB_BOOL(eql)));
}
static VALUE hash_eq(VALUE a, VALUE b) { return hash_equal(a, b, 0); }
static VALUE hash_eql_m(VALUE a, VALUE b) { return hash_equal(a, b, 1); }
static VALUE hash_hash_recur(VALUE h, VALUE d, int recur) {
    (void)d;
    st_index_t acc = (st_index_t)rb_hash_size_num(h);
    if (recur) return LONG2FIX((long)(acc & 0x3fffffff));
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        st_index_t e = st_hash_start((st_index_t)FIX2LONG(rb_hash((VALUE)k)));
        e = st_hash_uint(e, (st_index_t)FIX2LONG(rb_hash((VALUE)v)));
        acc ^= st_hash_end(e);   /* xor: independe da ordem */
    }
    return LONG2FIX((long)(acc >> 2));
}
static VALUE hash_hash_m(VALUE h) { return rb_exec_recursive_paired(hash_hash_recur, h, h, Qnil); }
static VALUE hash_aref_m(VALUE h, VALUE k) { return rb_hash_aref(h, k); }
static VALUE hash_fetch_m(int argc, const VALUE *argv, VALUE h) {
    rb13_check_arity(argc, 1, 2);
    VALUE v = rb_hash_lookup2(h, argv[0], Qundef);
    if (v != Qundef) return v;
    if (rb_block_given_p()) {
        if (argc == 2) rb_warn("block supersedes default value argument");
        return rb_yield(argv[0]);
    }
    if (argc == 2) return argv[1];
    return rb_hash_fetch(h, argv[0]);
}
static VALUE hash_aset_m(VALUE h, VALUE k, VALUE v) { return rb_hash_aset(h, k, v); }
static VALUE hash_default(int argc, const VALUE *argv, VALUE h) {
    rb13_check_arity(argc, 0, 1);
    if (RBASIC(h)->flags & FL_HASH_PROC_DEFAULT) {
        if (!argc) return Qnil;
        return rb_funcall(RHASH(h)->ifnone, rb13_id_call, 2, h, argv[0]);
    }
    return RHASH(h)->ifnone;
}
static VALUE hash_set_default(VALUE h, VALUE v) {
    hash_modify(h);
    RHASH(h)->ifnone = v;
    RBASIC(h)->flags &= ~FL_HASH_PROC_DEFAULT;
    return v;
}
static VALUE hash_default_proc(VALUE h) { return (RBASIC(h)->flags & FL_HASH_PROC_DEFAULT) ? RHASH(h)->ifnone : Qnil; }
static VALUE hash_set_default_proc(VALUE h, VALUE p) {
    hash_modify(h);
    if (NIL_P(p)) { RHASH(h)->ifnone = Qnil; RBASIC(h)->flags &= ~FL_HASH_PROC_DEFAULT; return p; }
    VALUE t = rb_check_convert_type(p, T_DATA, "Proc", "to_proc");
    if (NIL_P(t) || !RTEST(rb_obj_is_proc(t)))
        rb_raise(rb_eTypeError, "wrong default_proc type %s (expected Proc)", rb_obj_classname(p));
    RHASH(h)->ifnone = t;
    RBASIC(h)->flags |= FL_HASH_PROC_DEFAULT;
    return p;
}
static VALUE hash_key(VALUE h, VALUE val) {
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) if (rb13_obj_equal((VALUE)v, val)) return (VALUE)k;
    return Qnil;
}
static VALUE hash_empty(VALUE h) { return RB_BOOL(rb_hash_size_num(h) == 0); }
/* each_* com o hash marcado em iteração */
typedef struct { VALUE h; int mode; int two; } eachctx;
static VALUE hash_each_body(VALUE p) {
    eachctx *c = (eachctx *)p;
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(c->h)->tbl && rb13_st_next(RHASH(c->h)->tbl, &i, &k, &v)) {
        if (c->mode == 0) rb_yield((VALUE)v);
        else if (c->mode == 1) rb_yield((VALUE)k);
        else yield_pair((VALUE)k, (VALUE)v, c->two);
    }
    return Qnil;
}
static VALUE hash_each_core(VALUE h, int mode) {
    eachctx c = {h, mode, mode == 2 ? block_wants_two() : 0};
    rb13_hash_iter_begin(h);
    rb_ensure(hash_each_body, (VALUE)&c, hash_iter_ensure, h);
    return h;
}
static VALUE hash_enum_size(VALUE h) { return rb_hash_size(h); }
static VALUE hash_each_value(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); return hash_each_core(h, 0); }
static VALUE hash_each_key(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); return hash_each_core(h, 1); }
static VALUE hash_each_pair(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); return hash_each_core(h, 2); }
static VALUE hash_transform_keys(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = rb_hash_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) rb_hash_aset(r, rb_yield((VALUE)k), (VALUE)v);
    return r;
}
static VALUE hash_transform_keys_bang(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    hash_modify(h);
    VALUE pairs = hash_to_a(h), r = rb_hash_new();
    for (long i = 0; i < RARRAY_LEN(pairs); i++) {
        VALUE p = RARRAY_AREF(pairs, i);
        rb_hash_aset(r, rb_yield(RARRAY_AREF(p, 0)), RARRAY_AREF(p, 1));
    }
    rb_hash_clear(h);
    for (long i = 0; i < RARRAY_LEN(pairs); i++) (void)i;
    st_index_t i = 0;
    st_data_t k, v;
    while (rb13_st_next(htbl(r), &i, &k, &v)) rb_hash_aset(h, (VALUE)k, (VALUE)v);
    return h;
}
static VALUE hash_transform_values(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = rb_hash_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) rb_hash_aset(r, (VALUE)k, rb_yield((VALUE)v));
    return r;
}
static VALUE hash_transform_values_bang(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    hash_modify(h);
    VALUE keys = rb13_hash_keys(h);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i), v = rb_hash_lookup2(h, k, Qundef);
        if (v != Qundef) st_insert(htbl(h), (st_data_t)k, (st_data_t)rb_yield(v));
    }
    return h;
}
static VALUE hash_values_at(int argc, const VALUE *argv, VALUE h) {
    VALUE r = rb_ary_new_capa(argc);
    for (int i = 0; i < argc; i++) rb_ary_push(r, rb_hash_aref(h, argv[i]));
    return r;
}
static VALUE hash_fetch_values(int argc, const VALUE *argv, VALUE h) {
    VALUE r = rb_ary_new_capa(argc);
    for (int i = 0; i < argc; i++) rb_ary_push(r, hash_fetch_m(1, &argv[i], h));
    return r;
}
static VALUE hash_shift(VALUE h) {
    hash_modify(h);
    st_index_t i = 0;
    st_data_t k, v;
    if (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        st_data_t kk = k;
        st_delete(RHASH(h)->tbl, &kk, NULL);
        return rb_assoc_new((VALUE)k, (VALUE)v);
    }
    return hash_default_value(h, Qnil);
}
static VALUE hash_delete_m(VALUE h, VALUE k) {
    hash_modify(h);
    st_data_t key = (st_data_t)k, v;
    if (RHASH(h)->tbl && st_delete(RHASH(h)->tbl, &key, &v)) return (VALUE)v;
    if (rb_block_given_p()) return rb_yield(k);
    return Qnil;
}
static long select_core(VALUE h, int keep_true) {
    hash_modify(h);
    long removed = 0;
    VALUE pairs = hash_to_a(h);
    for (long i = 0; i < RARRAY_LEN(pairs); i++) {
        VALUE p = RARRAY_AREF(pairs, i);
        int t = RTEST(rb_yield_values(2, RARRAY_AREF(p, 0), RARRAY_AREF(p, 1)));
        if (t != keep_true) {
            st_data_t key = (st_data_t)RARRAY_AREF(p, 0);
            if (st_delete(htbl(h), &key, NULL)) removed++;
        }
    }
    return removed;
}
static VALUE hash_select(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = hash_alloc(rb_cHash);
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v))
        if (RTEST(rb_yield_values(2, (VALUE)k, (VALUE)v))) rb_hash_aset(r, (VALUE)k, (VALUE)v);
    return r;
}
static VALUE hash_reject(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = hash_alloc(rb_cHash);
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v))
        if (!RTEST(rb_yield_values(2, (VALUE)k, (VALUE)v))) rb_hash_aset(r, (VALUE)k, (VALUE)v);
    return r;
}
static VALUE hash_select_bang(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); return select_core(h, 1) ? h : Qnil; }
static VALUE hash_keep_if(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); select_core(h, 1); return h; }
static VALUE hash_reject_bang(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); return select_core(h, 0) ? h : Qnil; }
static VALUE hash_delete_if_m(VALUE h) { RETURN_ENUMERATOR(h, 0, NULL); select_core(h, 0); return h; }
static VALUE hash_slice(int argc, const VALUE *argv, VALUE h) {
    VALUE r = rb_hash_new();
    for (int i = 0; i < argc; i++) {
        VALUE v = rb_hash_lookup2(h, argv[i], Qundef);
        if (v != Qundef) rb_hash_aset(r, argv[i], v);
    }
    return r;
}
static VALUE hash_invert(VALUE h) {
    VALUE r = rb_hash_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) rb_hash_aset(r, (VALUE)v, (VALUE)k);
    return r;
}
static VALUE update_block(VALUE k, VALUE a, VALUE b) { return rb_yield_values(3, k, a, b); }
static VALUE hash_update(int argc, const VALUE *argv, VALUE h) {
    hash_modify(h);
    int blk = rb_block_given_p();
    for (int i = 0; i < argc; i++) rb_hash_update_by(h, argv[i], blk ? update_block : NULL);
    return h;
}
static VALUE hash_merge(int argc, const VALUE *argv, VALUE h) {
    VALUE r = rb_hash_dup(h);
    RBASIC(r)->flags &= ~FL_FREEZE;
    return hash_update(argc, argv, r);
}
static VALUE hash_assoc(VALUE h, VALUE k) {
    VALUE v = rb_hash_lookup2(h, k, Qundef);
    if (v != Qundef) {
        /* devolve a chave guardada (pode ser outro objeto eql?) */
        st_index_t i = 0;
        st_data_t kk, vv;
        while (rb13_st_next(RHASH(h)->tbl, &i, &kk, &vv)) if (!RHASH(h)->tbl->type->compare((st_data_t)k, kk)) return rb_assoc_new((VALUE)kk, (VALUE)vv);
        return rb_assoc_new(k, v);
    }
    return Qnil;
}
static VALUE hash_rassoc(VALUE h, VALUE val) {
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) if (rb13_obj_equal((VALUE)v, val)) return rb_assoc_new((VALUE)k, (VALUE)v);
    return Qnil;
}
static VALUE hash_flatten(int argc, const VALUE *argv, VALUE h) {
    rb13_check_arity(argc, 0, 1);
    VALUE a = rb_ary_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) { rb_ary_push(a, (VALUE)k); rb_ary_push(a, (VALUE)v); }
    long level = argc ? NUM2LONG(argv[0]) : 1;
    if (level - 1 != 0 && level > 1) { VALUE lv = LONG2NUM(level - 1); return rb_funcallv(a, rb_intern("flatten"), 1, &lv); }
    if (level < 0) return rb_funcallv(a, rb_intern("flatten"), 0, NULL);
    if (level == 0) return hash_to_a(h);
    return a;
}
static VALUE hash_compact(VALUE h) {
    VALUE r = rb_hash_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) if (!NIL_P((VALUE)v)) rb_hash_aset(r, (VALUE)k, (VALUE)v);
    return r;
}
static VALUE hash_compact_bang(VALUE h) {
    hash_modify(h);
    long n0 = (long)rb_hash_size_num(h);
    VALUE keys = rb13_hash_keys(h);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        st_data_t k = (st_data_t)RARRAY_AREF(keys, i), v;
        if (st_lookup(RHASH(h)->tbl, k, &v) && NIL_P((VALUE)v)) st_delete(RHASH(h)->tbl, &k, NULL);
    }
    return (long)rb_hash_size_num(h) == n0 ? Qnil : h;
}
static VALUE hash_has_key(VALUE h, VALUE k) { return RB_BOOL(rb_hash_lookup2(h, k, Qundef) != Qundef); }
static VALUE hash_has_value(VALUE h, VALUE val) {
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) if (rb13_obj_equal((VALUE)v, val)) return Qtrue;
    return Qfalse;
}
static VALUE hash_compare_by_id(VALUE h) {
    if (RBASIC(h)->flags & FL_HASH_COMPARE_BY_ID) return h;
    hash_modify(h);
    if (RHASH(h)->iter_lev > 0) rb_raise(rb_eRuntimeError, "compare_by_identity during iteration");
    st_table *n = st_init_table(&rb13_identhash);
    if (RHASH(h)->tbl) {
        st_index_t i = 0;
        st_data_t k, v;
        while (rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) st_insert(n, k, v);
        st_free_table(RHASH(h)->tbl);
    }
    RHASH(h)->tbl = n;
    RBASIC(h)->flags |= FL_HASH_COMPARE_BY_ID;
    return h;
}
static VALUE hash_compare_by_id_p(VALUE h) { return RB_BOOL(RBASIC(h)->flags & FL_HASH_COMPARE_BY_ID); }
static VALUE hash_any(int argc, const VALUE *argv, VALUE h) {
    rb13_check_arity(argc, 0, 1);
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        VALUE p = rb_assoc_new((VALUE)k, (VALUE)v);
        if (argc ? RTEST(rb_funcall(argv[0], rb13_id_eqq, 1, p)) : rb_block_given_p() ? RTEST(rb_yield_values(2, (VALUE)k, (VALUE)v)) : 1) return Qtrue;
    }
    return Qfalse;
}
static VALUE hash_dig(int argc, const VALUE *argv, VALUE h) {
    rb13_check_arity(argc, 1, -1);
    VALUE v = rb_hash_aref(h, argv[0]);
    if (argc == 1 || NIL_P(v)) return v;
    return rb_funcallv(v, rb_intern("dig"), argc - 1, argv + 1);
}
static int subset_p(VALUE a, VALUE b) {
    if (rb_hash_size_num(a) > rb_hash_size_num(b)) return 0;
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(a)->tbl && rb13_st_next(RHASH(a)->tbl, &i, &k, &v)) {
        VALUE w = rb_hash_lookup2(b, (VALUE)k, Qundef);
        if (w == Qundef || !rb13_obj_equal((VALUE)v, w)) return 0;
    }
    return 1;
}
static VALUE hash_le(VALUE a, VALUE b) { b = to_hash(b); return RB_BOOL(subset_p(a, b)); }
static VALUE hash_lt(VALUE a, VALUE b) { b = to_hash(b); return RB_BOOL(rb_hash_size_num(a) < rb_hash_size_num(b) && subset_p(a, b)); }
static VALUE hash_ge(VALUE a, VALUE b) { b = to_hash(b); return RB_BOOL(subset_p(b, a)); }
static VALUE hash_gt(VALUE a, VALUE b) { b = to_hash(b); return RB_BOOL(rb_hash_size_num(b) < rb_hash_size_num(a) && subset_p(b, a)); }
static VALUE hash_to_proc_call(VALUE yielded, VALUE h, int argc, const VALUE *argv, VALUE blk) {
    (void)yielded; (void)blk;
    rb13_check_arity(argc, 1, 1);
    return rb_hash_aref(h, argv[0]);
}
static VALUE hash_to_proc(VALUE h) {
    VALUE p = rb_proc_new(hash_to_proc_call, h);
    return p;
}
static VALUE hash_count(int argc, const VALUE *argv, VALUE h) {
    if (argc == 0 && !rb_block_given_p()) return rb_hash_size(h);
    long n = 0;
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        VALUE p = rb_assoc_new((VALUE)k, (VALUE)v);
        if (argc ? rb13_obj_equal(p, argv[0]) : RTEST(rb_yield_values(2, (VALUE)k, (VALUE)v))) n++;
    }
    return LONG2NUM(n);
}
static VALUE hash_sum(int argc, const VALUE *argv, VALUE h) {
    VALUE a = hash_to_a(h);
    return rb_funcall_passing_block(a, rb_intern("sum"), argc, argv);
}
static VALUE hash_map(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = rb_ary_new_capa((long)rb_hash_size_num(h));
    int two = block_wants_two();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) rb_ary_push(r, yield_pair((VALUE)k, (VALUE)v, two));
    return r;
}
static VALUE hash_filter_map(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    VALUE r = rb_ary_new();
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v)) {
        VALUE x = rb_yield_values(2, (VALUE)k, (VALUE)v);
        if (RTEST(x)) rb_ary_push(r, x);
    }
    return r;
}
static VALUE hash_find(VALUE h) {
    RETURN_ENUMERATOR(h, 0, NULL);
    st_index_t i = 0;
    st_data_t k, v;
    while (RHASH(h)->tbl && rb13_st_next(RHASH(h)->tbl, &i, &k, &v))
        if (RTEST(rb_yield_values(2, (VALUE)k, (VALUE)v))) return rb_assoc_new((VALUE)k, (VALUE)v);
    return Qnil;
}

/* ------------------------------------------------------------------ ENV fica em misc; aqui só Hash */
void rb13_init_hash(void) {
    VALUE H = rb_cHash = rb_define_class("Hash", rb_cObject);
    rb_include_module(H, rb13_enumerable_module());
    rb_define_alloc_func(H, hash_alloc_m);
    rb_define_singleton_method(H, "[]", (VALUE(*)())hash_s_create, -1);
    rb_define_singleton_method(H, "try_convert", (VALUE(*)())hash_s_try_convert, 1);
    rb_define_private_method(H, "initialize", (VALUE(*)())hash_initialize, -1);
    rb_define_method(H, "initialize_copy", (VALUE(*)())hash_replace, 1);
    rb_define_method(H, "replace", (VALUE(*)())hash_replace, 1);
    rb_define_method(H, "rehash", (VALUE(*)())hash_rehash, 0);
    rb_define_method(H, "to_hash", (VALUE(*)())hash_to_hash, 0);
    rb_define_method(H, "to_h", (VALUE(*)())hash_to_h, 0);
    rb_define_method(H, "to_a", (VALUE(*)())hash_to_a, 0);
    rb_define_method(H, "inspect", (VALUE(*)())hash_inspect, 0);
    rb_define_method(H, "to_s", (VALUE(*)())hash_inspect, 0);
    rb_define_method(H, "to_proc", (VALUE(*)())hash_to_proc, 0);
    rb_define_method(H, "==", (VALUE(*)())hash_eq, 1);
    rb_define_method(H, "eql?", (VALUE(*)())hash_eql_m, 1);
    rb_define_method(H, "hash", (VALUE(*)())hash_hash_m, 0);
    rb_define_method(H, "[]", (VALUE(*)())hash_aref_m, 1);
    rb_define_method(H, "fetch", (VALUE(*)())hash_fetch_m, -1);
    rb_define_method(H, "[]=", (VALUE(*)())hash_aset_m, 2);
    rb_define_method(H, "store", (VALUE(*)())hash_aset_m, 2);
    rb_define_method(H, "default", (VALUE(*)())hash_default, -1);
    rb_define_method(H, "default=", (VALUE(*)())hash_set_default, 1);
    rb_define_method(H, "default_proc", (VALUE(*)())hash_default_proc, 0);
    rb_define_method(H, "default_proc=", (VALUE(*)())hash_set_default_proc, 1);
    rb_define_method(H, "key", (VALUE(*)())hash_key, 1);
    rb_define_method(H, "size", (VALUE(*)())rb_hash_size, 0);
    rb_define_method(H, "length", (VALUE(*)())rb_hash_size, 0);
    rb_define_method(H, "empty?", (VALUE(*)())hash_empty, 0);
    rb_define_method(H, "each_value", (VALUE(*)())hash_each_value, 0);
    rb_define_method(H, "each_key", (VALUE(*)())hash_each_key, 0);
    rb_define_method(H, "each_pair", (VALUE(*)())hash_each_pair, 0);
    rb_define_method(H, "each", (VALUE(*)())hash_each_pair, 0);
    rb_define_method(H, "transform_keys", (VALUE(*)())hash_transform_keys, 0);
    rb_define_method(H, "transform_keys!", (VALUE(*)())hash_transform_keys_bang, 0);
    rb_define_method(H, "transform_values", (VALUE(*)())hash_transform_values, 0);
    rb_define_method(H, "transform_values!", (VALUE(*)())hash_transform_values_bang, 0);
    rb_define_method(H, "keys", (VALUE(*)())rb13_hash_keys, 0);
    rb_define_method(H, "values", (VALUE(*)())hash_values, 0);
    rb_define_method(H, "values_at", (VALUE(*)())hash_values_at, -1);
    rb_define_method(H, "fetch_values", (VALUE(*)())hash_fetch_values, -1);
    rb_define_method(H, "shift", (VALUE(*)())hash_shift, 0);
    rb_define_method(H, "delete", (VALUE(*)())hash_delete_m, 1);
    rb_define_method(H, "delete_if", (VALUE(*)())hash_delete_if_m, 0);
    rb_define_method(H, "keep_if", (VALUE(*)())hash_keep_if, 0);
    rb_define_method(H, "select", (VALUE(*)())hash_select, 0);
    rb_define_method(H, "filter", (VALUE(*)())hash_select, 0);
    rb_define_method(H, "select!", (VALUE(*)())hash_select_bang, 0);
    rb_define_method(H, "filter!", (VALUE(*)())hash_select_bang, 0);
    rb_define_method(H, "reject", (VALUE(*)())hash_reject, 0);
    rb_define_method(H, "reject!", (VALUE(*)())hash_reject_bang, 0);
    rb_define_method(H, "slice", (VALUE(*)())hash_slice, -1);
    rb_define_method(H, "clear", (VALUE(*)())rb_hash_clear, 0);
    rb_define_method(H, "invert", (VALUE(*)())hash_invert, 0);
    rb_define_method(H, "update", (VALUE(*)())hash_update, -1);
    rb_define_method(H, "merge!", (VALUE(*)())hash_update, -1);
    rb_define_method(H, "merge", (VALUE(*)())hash_merge, -1);
    rb_define_method(H, "assoc", (VALUE(*)())hash_assoc, 1);
    rb_define_method(H, "rassoc", (VALUE(*)())hash_rassoc, 1);
    rb_define_method(H, "flatten", (VALUE(*)())hash_flatten, -1);
    rb_define_method(H, "compact", (VALUE(*)())hash_compact, 0);
    rb_define_method(H, "compact!", (VALUE(*)())hash_compact_bang, 0);
    rb_define_method(H, "include?", (VALUE(*)())hash_has_key, 1);
    rb_define_method(H, "member?", (VALUE(*)())hash_has_key, 1);
    rb_define_method(H, "has_key?", (VALUE(*)())hash_has_key, 1);
    rb_define_method(H, "key?", (VALUE(*)())hash_has_key, 1);
    rb_define_method(H, "has_value?", (VALUE(*)())hash_has_value, 1);
    rb_define_method(H, "value?", (VALUE(*)())hash_has_value, 1);
    rb_define_method(H, "compare_by_identity", (VALUE(*)())hash_compare_by_id, 0);
    rb_define_method(H, "compare_by_identity?", (VALUE(*)())hash_compare_by_id_p, 0);
    rb_define_method(H, "any?", (VALUE(*)())hash_any, -1);
    rb_define_method(H, "dig", (VALUE(*)())hash_dig, -1);
    rb_define_method(H, "<=", (VALUE(*)())hash_le, 1);
    rb_define_method(H, "<", (VALUE(*)())hash_lt, 1);
    rb_define_method(H, ">=", (VALUE(*)())hash_ge, 1);
    rb_define_method(H, ">", (VALUE(*)())hash_gt, 1);
    rb_define_method(H, "count", (VALUE(*)())hash_count, -1);
    rb_define_method(H, "sum", (VALUE(*)())hash_sum, -1);
    rb_define_method(H, "map", (VALUE(*)())hash_map, 0);
    rb_define_method(H, "collect", (VALUE(*)())hash_map, 0);
    rb_define_method(H, "filter_map", (VALUE(*)())hash_filter_map, 0);
    rb_define_method(H, "find", (VALUE(*)())hash_find, 0);
    rb_define_method(H, "detect", (VALUE(*)())hash_find, 0);
    (void)hash_enum_size;
}

/* ================================================================== Struct */
VALUE rb13_struct_alloc_len(VALUE klass, long n) {
    VALUE s = rb13_newobj(klass, T_STRUCT);
    RSTRUCT(s)->len = 0;
    RSTRUCT(s)->ptr = n > 0 ? malloc(sizeof(VALUE) * (size_t)n) : NULL;
    if (n > 0 && !RSTRUCT(s)->ptr) rb_raise(rb_eNoMemError, "failed to allocate memory");
    for (long i = 0; i < n; i++) RSTRUCT(s)->ptr[i] = Qnil;
    RSTRUCT(s)->len = n;
    return s;
}
static ID id_members, id_kwinit;
static VALUE struct_s_members_raw(VALUE klass) {
    for (VALUE c = klass; c && !NIL_P(c); c = RCLASS_SUPER_RAW(c)) {
        if (BUILTIN_TYPE(c) == T_ICLASS) continue;
        VALUE m = rb_attr_get(c, id_members);
        if (!NIL_P(m)) return m;
        if (c == rb_cStruct) break;
    }
    rb_raise(rb_eTypeError, "uninitialized struct");
}
VALUE rb_struct_s_members(VALUE klass) { return struct_s_members_raw(klass); }
VALUE rb_struct_members(VALUE s) {
    VALUE m = struct_s_members_raw(rb_obj_class(s));
    if (RSTRUCT(s)->len != RARRAY_LEN(m))
        rb_raise(rb_eTypeError, "struct size differs (%ld required %ld given)", RARRAY_LEN(m), RSTRUCT(s)->len);
    return m;
}
static VALUE struct_alloc_m(VALUE klass) { return rb13_struct_alloc_len(klass, RARRAY_LEN(struct_s_members_raw(klass))); }
VALUE rb_struct_alloc_noinit(VALUE klass) { return struct_alloc_m(klass); }
static long member_index(VALUE s, ID id) {
    VALUE m = rb_struct_members(s);
    for (long i = 0; i < RARRAY_LEN(m); i++) if (SYM2ID(RARRAY_AREF(m, i)) == id) return i;
    return -1;
}
VALUE rb_struct_getmember(VALUE s, ID id) {
    long i = member_index(s, id);
    if (i < 0) rb_name_error(id, "`%s' is not a struct member", rb_id2name(id));
    return RSTRUCT(s)->ptr[i];
}
static VALUE struct_ref_m(VALUE s) { return rb_struct_getmember(s, rb_frame_this_func()); }
static VALUE struct_set_m(VALUE s, VALUE v) {
    const char *nm = rb_id2name(rb_frame_this_func());
    long n = (long)strlen(nm);
    ID id = rb_intern2(nm, n > 0 && nm[n - 1] == '=' ? n - 1 : n);
    long i = member_index(s, id);
    if (i < 0) rb_name_error(id, "`%s' is not a struct member", rb_id2name(id));
    rb13_check_frozen(s);
    RSTRUCT(s)->ptr[i] = v;
    return v;
}
static void define_accessors(VALUE klass, VALUE members) {
    for (long i = 0; i < RARRAY_LEN(members); i++) {
        ID id = SYM2ID(RARRAY_AREF(members, i));
        const char *nm = rb_id2name(id);
        rb_define_method_id(klass, id, (VALUE(*)())struct_ref_m, 0);
        char buf[256];
        long n = (long)strlen(nm);
        if (n < (long)sizeof buf - 2) {
            memcpy(buf, nm, (size_t)n);
            buf[n] = '=';
            buf[n + 1] = 0;
            rb_define_method(klass, buf, (VALUE(*)())struct_set_m, 1);
        }
    }
}
static VALUE struct_s_new_inst(int argc, const VALUE *argv, VALUE klass) { return rb_class_new_instance(argc, argv, klass); }
static VALUE struct_s_members_m(VALUE klass) { return rb_ary_dup(struct_s_members_raw(klass)); }
static VALUE struct_s_inspect(VALUE klass) {
    VALUE s = rb_class_name(klass);
    if (RTEST(rb_attr_get(klass, id_kwinit))) s = rb_str_plus(s, RB13_STR("(keyword_init: true)"));
    return s;
}
static VALUE make_struct(VALUE name, VALUE members, VALUE super, VALUE under, rb_alloc_func_t alloc, int accessors) {
    VALUE nst;
    if (NIL_P(name)) nst = rb_class_new(super);
    else {
        ID id = rb_to_id(name);
        if (!rb_is_const_id(id)) rb_name_error_str(name, "identifier %"PRIsVALUE" needs to be constant", name);
        VALUE space = NIL_P(under) ? super : under;
        if (rb_const_defined_at(space, id)) {
            rb_warn("redefining constant %"PRIsVALUE"::%"PRIsVALUE, rb_class_name(space), rb_id2str(id));
            rb_const_remove(space, id);
        }
        nst = rb_define_class_id_under(space, id, super);
    }
    rb_ivar_set(nst, id_members, rb_obj_freeze(members));
    rb_define_alloc_func(nst, alloc ? alloc : struct_alloc_m);
    rb_define_singleton_method(nst, "new", (VALUE(*)())struct_s_new_inst, -1);
    rb_define_singleton_method(nst, "[]", (VALUE(*)())struct_s_new_inst, -1);
    rb_define_singleton_method(nst, "members", (VALUE(*)())struct_s_members_m, 0);
    rb_define_singleton_method(nst, "inspect", (VALUE(*)())struct_s_inspect, 0);
    if (accessors) define_accessors(nst, members);
    return nst;
}
static VALUE members_from_va(va_list ap) {
    VALUE m = rb_ary_new();
    const char *s;
    while ((s = va_arg(ap, const char *)) != NULL) {
        ID id = rb_intern(s);
        for (long i = 0; i < RARRAY_LEN(m); i++)
            if (SYM2ID(RARRAY_AREF(m, i)) == id) rb_raise(rb_eArgError, "duplicate member: %s", s);
        rb_ary_push(m, ID2SYM(id));
    }
    return m;
}
VALUE rb_struct_define(const char *name, ...) {
    va_list ap;
    va_start(ap, name);
    VALUE m = members_from_va(ap);
    va_end(ap);
    return make_struct(name ? rb_str_new_cstr(name) : Qnil, m, rb_cStruct, Qnil, NULL, 1);
}
VALUE rb_struct_define_under(VALUE outer, const char *name, ...) {
    va_list ap;
    va_start(ap, name);
    VALUE m = members_from_va(ap);
    va_end(ap);
    return make_struct(rb_str_new_cstr(name), m, rb_cStruct, outer, NULL, 1);
}
VALUE rb_struct_define_without_accessor(const char *name, VALUE super, rb_alloc_func_t alloc, ...) {
    va_list ap;
    va_start(ap, alloc);
    VALUE m = members_from_va(ap);
    va_end(ap);
    return make_struct(name ? rb_str_new_cstr(name) : Qnil, m, super, Qnil, alloc, 0);
}
VALUE rb_struct_define_without_accessor_under(VALUE outer, const char *name, VALUE super, rb_alloc_func_t alloc, ...) {
    va_list ap;
    va_start(ap, alloc);
    VALUE m = members_from_va(ap);
    va_end(ap);
    return make_struct(rb_str_new_cstr(name), m, super, outer, alloc, 0);
}
static VALUE struct_s_def(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, -1);
    VALUE name = Qnil, kwinit = Qnil;
    int n = argc;
    if (n > 0 && HASH_P(argv[n - 1])) {
        VALUE opt = argv[n - 1];
        kwinit = rb_hash_lookup2(opt, ID2SYM(rb_intern("keyword_init")), Qnil);
        n--;
    }
    int start = 0;
    if (n > 0 && STRING_P(argv[0])) { name = argv[0]; start = 1; }
    VALUE m = rb_ary_new();
    for (int i = start; i < n; i++) {
        ID id = rb_to_id(argv[i]);
        for (long j = 0; j < RARRAY_LEN(m); j++)
            if (SYM2ID(RARRAY_AREF(m, j)) == id) rb_raise(rb_eArgError, "duplicate member: %"PRIsVALUE, rb_id2str(id));
        rb_ary_push(m, ID2SYM(id));
    }
    VALUE st = make_struct(name, m, klass, Qnil, NULL, 1);
    rb_ivar_set(st, id_kwinit, RTEST(kwinit) ? Qtrue : Qnil);
    if (rb_block_given_p()) rb_mod_module_exec(1, &st, st);
    return st;
}
VALUE rb_struct_initialize(VALUE self, VALUE values) {
    VALUE m = rb_struct_members(self);
    long n = RARRAY_LEN(values);
    if (n > RARRAY_LEN(m)) rb_raise(rb_eArgError, "struct size differs");
    rb13_check_frozen(self);
    for (long i = 0; i < RARRAY_LEN(m); i++) RSTRUCT(self)->ptr[i] = i < n ? RARRAY_AREF(values, i) : Qnil;
    return Qnil;
}
static VALUE struct_initialize_m(int argc, const VALUE *argv, VALUE self) {
    VALUE klass = rb_obj_class(self);
    VALUE m = rb_struct_members(self);
    rb13_check_frozen(self);
    if (RTEST(rb_attr_get(klass, id_kwinit))) {
        if (argc > 1 || (argc == 1 && !HASH_P(argv[0]))) rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected 0)", argc);
        for (long i = 0; i < RARRAY_LEN(m); i++) RSTRUCT(self)->ptr[i] = Qnil;
        if (argc) {
            VALUE keys = rb13_hash_keys(argv[0]), unknown = rb_ary_new();
            for (long i = 0; i < RARRAY_LEN(keys); i++) {
                VALUE k = RARRAY_AREF(keys, i);
                long idx = SYMBOL_P(k) ? member_index(self, SYM2ID(k)) : -1;
                if (idx < 0) rb_ary_push(unknown, k);
                else RSTRUCT(self)->ptr[idx] = rb_hash_aref(argv[0], k);
            }
            if (RARRAY_LEN(unknown)) rb_raise(rb_eArgError, "unknown keywords: %"PRIsVALUE, rb_ary_join(rb_funcall(unknown, rb_intern("map"), 0), RB13_STR(", ")));
        }
        return Qnil;
    }
    if (argc > RARRAY_LEN(m)) rb_raise(rb_eArgError, "struct size differs");
    for (long i = 0; i < RARRAY_LEN(m); i++) RSTRUCT(self)->ptr[i] = i < argc ? argv[i] : Qnil;
    return Qnil;
}
VALUE rb_struct_alloc(VALUE klass, VALUE values) {
    return rb_class_new_instance((int)RARRAY_LEN(values), RARRAY_PTR(values), klass);
}
VALUE rb_struct_new(VALUE klass, ...) {
    long n = RARRAY_LEN(struct_s_members_raw(klass));
    VALUE *v = alloca(sizeof(VALUE) * (size_t)(n ? n : 1));
    va_list ap;
    va_start(ap, klass);
    for (long i = 0; i < n; i++) v[i] = va_arg(ap, VALUE);
    va_end(ap);
    return rb_class_new_instance((int)n, v, klass);
}
VALUE rb_struct_size(VALUE s) { return LONG2FIX(RSTRUCT(s)->len); }
static long struct_index(VALUE s, VALUE i, int raise) {
    if (SYMBOL_P(i) || STRING_P(i)) {
        ID id = rb_check_id(&i);
        long k = id ? member_index(s, id) : -1;
        if (k < 0 && raise) rb_name_error_str(i, "no member '%"PRIsVALUE"' in struct", i);
        return k;
    }
    long k = NUM2LONG(i), n = RSTRUCT(s)->len;
    if (k < 0) k += n;
    if (k < 0 || k >= n) {
        if (!raise) return -1;
        if (NUM2LONG(i) < 0) rb_raise(rb_eIndexError, "offset %ld too small for struct(size:%ld)", NUM2LONG(i), n);
        rb_raise(rb_eIndexError, "offset %ld too large for struct(size:%ld)", NUM2LONG(i), n);
    }
    return k;
}
VALUE rb_struct_aref(VALUE s, VALUE i) { return RSTRUCT(s)->ptr[struct_index(s, i, 1)]; }
VALUE rb_struct_aset(VALUE s, VALUE i, VALUE v) {
    long k = struct_index(s, i, 1);
    rb13_check_frozen(s);
    RSTRUCT(s)->ptr[k] = v;
    return v;
}
static VALUE struct_to_a(VALUE s) { return rb_ary_new_from_values(RSTRUCT(s)->len, RSTRUCT(s)->ptr); }
static VALUE struct_to_h(VALUE s) {
    VALUE m = rb_struct_members(s), h = rb_hash_new();
    int blk = rb_block_given_p();
    for (long i = 0; i < RSTRUCT(s)->len; i++) {
        if (blk) {
            VALUE p = rb_check_array_type(rb_yield_values(2, RARRAY_AREF(m, i), RSTRUCT(s)->ptr[i]));
            if (NIL_P(p) || RARRAY_LEN(p) != 2) rb_raise(rb_eTypeError, "wrong element type (expected array of 2)");
            rb_hash_aset(h, RARRAY_AREF(p, 0), RARRAY_AREF(p, 1));
        } else rb_hash_aset(h, RARRAY_AREF(m, i), RSTRUCT(s)->ptr[i]);
    }
    return h;
}
static VALUE struct_members_m(VALUE s) { return rb_ary_dup(rb_struct_members(s)); }
static VALUE struct_each(VALUE s) {
    RETURN_ENUMERATOR(s, 0, NULL);
    for (long i = 0; i < RSTRUCT(s)->len; i++) rb_yield(RSTRUCT(s)->ptr[i]);
    return s;
}
static VALUE struct_each_pair(VALUE s) {
    RETURN_ENUMERATOR(s, 0, NULL);
    VALUE m = rb_struct_members(s);
    int two = block_wants_two();
    for (long i = 0; i < RSTRUCT(s)->len; i++) yield_pair(RARRAY_AREF(m, i), RSTRUCT(s)->ptr[i], two);
    return s;
}
static VALUE struct_inspect_r(VALUE s, VALUE d, int recur) {
    (void)d;
    VALUE cn = rb_class_path(rb_obj_class(s));
    VALUE str = RB13_STR("#<struct ");
    if (RSTRING_PTR(cn)[0] != '#') { rb_str_buf_append(str, cn); rb_str_cat(str, " ", 1); }
    if (recur) { rb_str_cat(str, ":...>", 5); return str; }
    VALUE m = rb_struct_members(s);
    for (long i = 0; i < RSTRUCT(s)->len; i++) {
        if (i) rb_str_cat(str, ", ", 2);
        ID id = SYM2ID(RARRAY_AREF(m, i));
        if (rb_is_local_id(id) || rb_is_const_id(id)) rb_str_buf_append(str, rb_id2str(id));
        else rb_str_buf_append(str, rb_inspect(RARRAY_AREF(m, i)));
        rb_str_cat(str, "=", 1);
        rb_str_buf_append(str, rb_inspect(RSTRUCT(s)->ptr[i]));
    }
    rb_str_cat(str, ">", 1);
    return str;
}
static VALUE struct_inspect(VALUE s) { return rb_exec_recursive(struct_inspect_r, s, Qnil); }
static VALUE struct_eq_r(VALUE a, VALUE b, int recur) {
    if (recur) return Qtrue;
    int eql = RTEST(RARRAY_AREF(b, 1));
    b = RARRAY_AREF(b, 0);
    for (long i = 0; i < RSTRUCT(a)->len; i++) {
        VALUE x = RSTRUCT(a)->ptr[i], y = RSTRUCT(b)->ptr[i];
        if (eql ? !rb_eql(x, y) : !rb13_obj_equal(x, y)) return Qfalse;
    }
    return Qtrue;
}
static VALUE struct_equal(VALUE a, VALUE b, int eql) {
    if (a == b) return Qtrue;
    if (SPECIAL_CONST_P(b) || BUILTIN_TYPE(b) != T_STRUCT || rb_obj_class(a) != rb_obj_class(b)) return Qfalse;
    if (RSTRUCT(a)->len != RSTRUCT(b)->len) rb_raise(rb_eTypeError, "struct size differs");
    return rb_exec_recursive_paired(struct_eq_r, a, b, rb_assoc_new(b, RB_BOOL(eql)));
}
static VALUE struct_eq(VALUE a, VALUE b) { return struct_equal(a, b, 0); }
static VALUE struct_eql(VALUE a, VALUE b) { return struct_equal(a, b, 1); }
static VALUE struct_hash_r(VALUE s, VALUE d, int recur) {
    (void)d;
    st_index_t h = st_hash_start((st_index_t)rb_obj_class(s));
    if (!recur) for (long i = 0; i < RSTRUCT(s)->len; i++) h = st_hash_uint(h, (st_index_t)FIX2LONG(rb_hash(RSTRUCT(s)->ptr[i])));
    return LONG2FIX((long)(st_hash_end(h) >> 2));
}
static VALUE struct_hash(VALUE s) { return rb_exec_recursive_paired(struct_hash_r, s, s, Qnil); }
static VALUE struct_init_copy(VALUE s, VALUE o) {
    if (s == o) return s;
    rb13_check_frozen(s);
    if (rb_obj_class(s) != rb_obj_class(o)) rb_raise(rb_eTypeError, "initialize_copy should take same class object");
    if (RSTRUCT(s)->len != RSTRUCT(o)->len) rb_raise(rb_eTypeError, "struct size mismatch");
    memcpy(RSTRUCT(s)->ptr, RSTRUCT(o)->ptr, sizeof(VALUE) * (size_t)RSTRUCT(o)->len);
    return s;
}
static VALUE struct_aref_m(VALUE s, VALUE i) { return rb_struct_aref(s, i); }
static VALUE struct_aset_m(VALUE s, VALUE i, VALUE v) { return rb_struct_aset(s, i, v); }
static VALUE struct_entry(VALUE s, long i) {
    long n = RSTRUCT(s)->len;
    if (i < 0) i += n;
    return i < 0 || i >= n ? Qnil : RSTRUCT(s)->ptr[i];
}
static VALUE struct_values_at(int argc, const VALUE *argv, VALUE s) {
    return rb_get_values_at(s, RSTRUCT(s)->len, argc, argv, struct_entry);
}
static VALUE struct_select(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 0);
    RETURN_ENUMERATOR(s, 0, NULL);
    VALUE r = rb_ary_new();
    for (long i = 0; i < RSTRUCT(s)->len; i++) if (RTEST(rb_yield(RSTRUCT(s)->ptr[i]))) rb_ary_push(r, RSTRUCT(s)->ptr[i]);
    return r;
}
static VALUE struct_dig(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, -1);
    long k = struct_index(s, argv[0], 0);
    VALUE v = k < 0 ? Qnil : RSTRUCT(s)->ptr[k];
    if (argc == 1 || NIL_P(v)) return v;
    return rb_funcallv(v, rb_intern("dig"), argc - 1, argv + 1);
}
static VALUE struct_size_m(VALUE s) { return rb_struct_size(s); }

/* ================================================================== Range */
#define RANGE_BEG(r) (RSTRUCT(r)->ptr[0])
#define RANGE_END(r) (RSTRUCT(r)->ptr[1])
#define RANGE_EXCL(r) (RSTRUCT(r)->ptr[2])
static int range_p(VALUE r) { return !SPECIAL_CONST_P(r) && BUILTIN_TYPE(r) == T_STRUCT && rb_obj_is_kind_of(r, rb_cRange); }
static void range_init(VALUE r, VALUE b, VALUE e, VALUE excl) {
    if (!(FIXNUM_P(b) && FIXNUM_P(e)) && !NIL_P(e)) {
        VALUE c = rb_check_funcall(b, rb13_id_cmp, 1, &e);
        if (c == Qundef || NIL_P(c)) rb_raise(rb_eArgError, "bad value for range");
    }
    RANGE_BEG(r) = b;
    RANGE_END(r) = e;
    RANGE_EXCL(r) = RB_BOOL(RTEST(excl));
}
static VALUE range_alloc(VALUE klass) { return rb13_struct_alloc_len(klass, 3); }
VALUE rb_range_new(VALUE b, VALUE e, int excl) {
    VALUE r = range_alloc(rb_cRange);
    range_init(r, b, e, RB_BOOL(excl));
    if (rb_obj_class(r) == rb_cRange) rb_obj_freeze(r);
    return r;
}
int rb_range_values(VALUE r, VALUE *b, VALUE *e, int *excl) {
    if (range_p(r)) {
        *b = RANGE_BEG(r);
        *e = RANGE_END(r);
        *excl = RTEST(RANGE_EXCL(r));
        return 1;
    }
    if (!SPECIAL_CONST_P(r) && rb13_cArithSeq && rb_obj_is_kind_of(r, rb13_cArithSeq)) return 0;
    if (SPECIAL_CONST_P(r) && !SYMBOL_P(r)) return 0;
    if (!rb_respond_to(r, rb_intern("begin")) || !rb_respond_to(r, rb_intern("end")) || !rb_respond_to(r, rb_intern("exclude_end?")))
        return 0;
    *b = rb_funcall(r, rb_intern("begin"), 0);
    *e = rb_funcall(r, rb_intern("end"), 0);
    *excl = RTEST(rb_funcall(r, rb_intern("exclude_end?"), 0));
    return 1;
}
VALUE rb_range_beg_len(VALUE r, long *begp, long *lenp, long len, int err) {
    VALUE b, e;
    int excl;
    if (!rb_range_values(r, &b, &e, &excl)) return Qfalse;
    long beg = NUM2LONG(b), end = NIL_P(e) ? -1 : NUM2LONG(e), origbeg = beg, origend = end;
    if (NIL_P(e)) excl = 0;
    if (beg < 0) { beg += len; if (beg < 0) goto out_of_range; }
    if (end < 0) end += len;
    if (!excl) end++;
    if (err == 0 || err == 2) {
        if (beg > len) goto out_of_range;
        if (end > len) end = len;
    }
    len = end - beg;
    if (len < 0) len = 0;
    *begp = beg;
    *lenp = len;
    return Qtrue;
out_of_range:
    if (err) rb_raise(rb_eRangeError, "%ld..%s%ld out of range", origbeg, excl ? "." : "", origend);
    return Qnil;
}
static VALUE range_initialize(int argc, const VALUE *argv, VALUE r) {
    rb13_check_arity(argc, 2, 3);
    if (RTEST(rb_obj_frozen_p(r)) && RANGE_EXCL(r) != Qnil && 0) rb_raise(rb_eFrozenError, "can't modify frozen Range");
    range_init(r, argv[0], argv[1], argc > 2 ? argv[2] : Qfalse);
    return Qnil;
}
static VALUE range_init_copy(VALUE r, VALUE o) {
    if (!range_p(o)) rb_raise(rb_eTypeError, "initialize_copy should take same class object");
    range_init(r, RANGE_BEG(o), RANGE_END(o), RANGE_EXCL(o));
    return r;
}
static VALUE range_s_new(int argc, const VALUE *argv, VALUE klass) {
    VALUE r = range_alloc(klass);
    rb_obj_call_init(r, argc, argv);
    if (klass == rb_cRange) rb_obj_freeze(r);
    return r;
}
static VALUE range_begin(VALUE r) { return RANGE_BEG(r); }
static VALUE range_end(VALUE r) { return RANGE_END(r); }
static VALUE range_excl(VALUE r) { return RANGE_EXCL(r); }
static VALUE range_eq_r(VALUE a, VALUE b, int recur) {
    if (recur) return Qtrue;
    int eql = RTEST(RARRAY_AREF(b, 1));
    b = RARRAY_AREF(b, 0);
    if (eql) return RB_BOOL(rb_eql(RANGE_BEG(a), RANGE_BEG(b)) && rb_eql(RANGE_END(a), RANGE_END(b)) && RANGE_EXCL(a) == RANGE_EXCL(b));
    return RB_BOOL(rb13_obj_equal(RANGE_BEG(a), RANGE_BEG(b)) && rb13_obj_equal(RANGE_END(a), RANGE_END(b)) && RANGE_EXCL(a) == RANGE_EXCL(b));
}
static VALUE range_equal(VALUE a, VALUE b, int eql) {
    if (a == b) return Qtrue;
    if (!range_p(b)) return Qfalse;
    return rb_exec_recursive_paired(range_eq_r, a, b, rb_assoc_new(b, RB_BOOL(eql)));
}
static VALUE range_eq(VALUE a, VALUE b) { return range_equal(a, b, 0); }
static VALUE range_eql(VALUE a, VALUE b) { return range_equal(a, b, 1); }
static VALUE range_hash(VALUE r) {
    st_index_t h = st_hash_start(RTEST(RANGE_EXCL(r)) ? 1 : 0);
    h = st_hash_uint(h, (st_index_t)FIX2LONG(rb_hash(RANGE_BEG(r))));
    h = st_hash_uint(h, (st_index_t)FIX2LONG(rb_hash(RANGE_END(r))));
    return LONG2FIX((long)(st_hash_end(h) >> 2));
}
static int r_less(VALUE a, VALUE b) {
    VALUE c = rb_funcall(a, rb13_id_cmp, 1, b);
    if (NIL_P(c)) return 2;   /* incomparável */
    return rb_cmpint(c, a, b);
}
static VALUE range_cover_val(VALUE r, VALUE v) {
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    int c = r_less(b, v);
    if (c == 2 || c > 0) return Qfalse;
    if (NIL_P(e)) return Qtrue;
    c = r_less(v, e);
    if (c == 2) return Qfalse;
    return RB_BOOL(RTEST(RANGE_EXCL(r)) ? c < 0 : c <= 0);
}
static VALUE range_cover(VALUE r, VALUE v) {
    if (range_p(v)) {
        /* Range#cover?(range) do 2.6 */
        VALUE vb = RANGE_BEG(v), ve = RANGE_END(v);
        if (!RTEST(range_cover_val(r, vb))) return Qfalse;
        if (NIL_P(ve)) return RB_BOOL(NIL_P(RANGE_END(r)));
        if (NIL_P(RANGE_END(r))) return Qtrue;
        int c = r_less(ve, RANGE_END(r));
        if (c == 2) return Qfalse;
        if (c < 0) return Qtrue;
        if (c == 0) return RB_BOOL(!RTEST(RANGE_EXCL(r)) || RTEST(RANGE_EXCL(v)));
        return Qfalse;
    }
    return range_cover_val(r, v);
}
static VALUE range_include(VALUE r, VALUE v) {
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    int nb = INTEGER_P(b) || FLOAT_P(b) || rb_obj_is_kind_of(b, rb_cNumeric);
    int ne = NIL_P(e) || INTEGER_P(e) || FLOAT_P(e) || rb_obj_is_kind_of(e, rb_cNumeric);
    if ((nb && ne) || rb_obj_is_kind_of(v, rb_cNumeric)) return range_cover_val(r, v);
    if (STRING_P(b) && STRING_P(e) && STRING_P(v)) {
        if (RSTRING_LEN(b) == 1 && RSTRING_LEN(e) == 1) {
            if (RSTRING_LEN(v) != 1) return Qfalse;
            char c = RSTRING_PTR(v)[0], lo = RSTRING_PTR(b)[0], hi = RSTRING_PTR(e)[0];
            if (lo <= c && (RTEST(RANGE_EXCL(r)) ? c < hi : c <= hi)) return Qtrue;
            return Qfalse;
        }
    }
    /* Enumerable#include?: percorre com each */
    VALUE a = rb_funcall(r, rb13_id_to_a, 0);
    return rb_ary_includes(a, v);
}
static VALUE range_eqq(VALUE r, VALUE v) {
    VALUE x = range_cover_val(r, v);
    return x;
}
static VALUE collect_i(VALUE y, VALUE a, int argc, const VALUE *argv, VALUE blk) {
    (void)blk;
    rb_ary_push(a, argc == 1 ? y : rb_ary_new_from_values(argc, argv));
    return Qnil;
}
static VALUE range_each_int(VALUE r, long b, long e, int excl) {
    if (excl) e--;
    for (long i = b; i <= e; i++) rb_yield(LONG2FIX(i));
    return r;
}
static VALUE range_each(VALUE r) {
    RETURN_ENUMERATOR(r, 0, NULL);
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    int excl = RTEST(RANGE_EXCL(r));
    if (FIXNUM_P(b) && NIL_P(e)) {
        for (long i = FIX2LONG(b);; i++) {
            rb_yield(LONG2NUM(i));
            if (i == FIXNUM_MAX) { VALUE v = rb13_int_plus(LONG2NUM(i), INT2FIX(1)); for (;;) { rb_yield(v); v = rb13_int_plus(v, INT2FIX(1)); } }
        }
    }
    if (FIXNUM_P(b) && FIXNUM_P(e)) return range_each_int(r, FIX2LONG(b), FIX2LONG(e), excl);
    if (INTEGER_P(b) && (INTEGER_P(e) || NIL_P(e))) {
        VALUE v = b;
        for (;;) {
            if (!NIL_P(e)) {
                int c = rb_cmpint(rb13_int_cmp(v, e), v, e);
                if (c > 0 || (excl && c == 0)) break;
            }
            rb_yield(v);
            v = rb13_int_plus(v, INT2FIX(1));
        }
        return r;
    }
    if (SYMBOL_P(b) && SYMBOL_P(e)) {
        VALUE args[2] = {rb_sym2str(e), RB_BOOL(excl)};
        VALUE all = rb_ary_new();
        rb_block_call(rb_sym2str(b), rb_intern("upto"), 2, args, collect_i, all);
        for (long i = 0; i < RARRAY_LEN(all); i++) rb_yield(rb_str_intern(RARRAY_AREF(all, i)));
        return r;
    }
    if (STRING_P(b)) {
        if (NIL_P(e)) {
            VALUE v = b;
            for (;;) { rb_yield(v); v = rb_funcall(v, rb13_id_succ, 0); }
        }
        VALUE args[2] = {e, RB_BOOL(excl)};
        rb_funcall_passing_block(b, rb_intern("upto"), 2, args);
        return r;
    }
    if (!rb_respond_to(b, rb13_id_succ)) rb_raise(rb_eTypeError, "can't iterate from %s", rb_obj_classname(b));
    VALUE v = b;
    if (NIL_P(e)) for (;;) { rb_yield(v); v = rb_funcall(v, rb13_id_succ, 0); }
    for (;;) {
        int c = rb_cmpint(rb_funcall(v, rb13_id_cmp, 1, e), v, e);
        if (c > 0 || (excl && c == 0)) break;
        rb_yield(v);
        if (c == 0) break;
        v = rb_funcall(v, rb13_id_succ, 0);
    }
    return r;
}
static VALUE range_reverse_each(VALUE r) {
    RETURN_ENUMERATOR(r, 0, NULL);
    VALUE a = rb_funcall(r, rb13_id_to_a, 0);
    for (long i = RARRAY_LEN(a) - 1; i >= 0; i--) rb_yield(RARRAY_AREF(a, i));
    return r;
}
static VALUE range_size(VALUE r) {
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (INTEGER_P(b) || FLOAT_P(b)) {
        if (NIL_P(e)) return rb_float_new(RB13_INF);
        if (!(INTEGER_P(e) || FLOAT_P(e))) return Qnil;
        if (INTEGER_P(b) && INTEGER_P(e)) {
            VALUE d = rb13_int_minus(e, b);
            if (!RTEST(RANGE_EXCL(r))) d = rb13_int_plus(d, INT2FIX(1));
            if (RTEST(rb_funcall(d, rb13_id_lt, 1, INT2FIX(0)))) return INT2FIX(0);
            return d;
        }
        double fb = rb_num2dbl(b), fe = rb_num2dbl(e);
        if (__builtin_isinf(fe)) return rb_float_new(RB13_INF);
        double n = floor(fe - fb);
        if (RTEST(RANGE_EXCL(r)) && fb + n >= fe) n -= 1;
        n += 1;
        return n < 0 ? INT2FIX(0) : rb_dbl2big(n);
    }
    return Qnil;
}
static VALUE range_to_a(VALUE r) {
    if (NIL_P(RANGE_END(r))) rb_raise(rb_eRangeError, "cannot convert endless range to an array");
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (FIXNUM_P(b) && FIXNUM_P(e)) {
        long lo = FIX2LONG(b), hi = FIX2LONG(e) - (RTEST(RANGE_EXCL(r)) ? 1 : 0);
        VALUE a = rb_ary_new_capa(hi >= lo ? hi - lo + 1 : 0);
        for (long i = lo; i <= hi; i++) rb_ary_push(a, LONG2FIX(i));
        return a;
    }
    VALUE a = rb_ary_new();
    rb_block_call(r, rb13_id_each, 0, NULL, collect_i, a);
    return a;
}
static VALUE range_first(int argc, const VALUE *argv, VALUE r) {
    rb13_check_arity(argc, 0, 1);
    if (!argc) return RANGE_BEG(r);
    long n = NUM2LONG(argv[0]);
    if (n < 0) rb_raise(rb_eArgError, "negative array size (or size too big)");
    VALUE a = rb_ary_new();
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (FIXNUM_P(b) && (FIXNUM_P(e) || NIL_P(e))) {
        long hi = NIL_P(e) ? 0x7fffffffffffffffL : FIX2LONG(e) - (RTEST(RANGE_EXCL(r)) ? 1 : 0);
        for (long i = FIX2LONG(b); i <= hi && RARRAY_LEN(a) < n; i++) rb_ary_push(a, LONG2NUM(i));
        return a;
    }
    VALUE v = b;
    while (RARRAY_LEN(a) < n) {
        if (!NIL_P(e)) {
            int c = rb_cmpint(rb_funcall(v, rb13_id_cmp, 1, e), v, e);
            if (c > 0 || (c == 0 && RTEST(RANGE_EXCL(r)))) break;
            rb_ary_push(a, v);
            if (c == 0) break;
        } else rb_ary_push(a, v);
        v = rb_funcall(v, rb13_id_succ, 0);
    }
    return a;
}
static VALUE range_last(int argc, const VALUE *argv, VALUE r) {
    rb13_check_arity(argc, 0, 1);
    if (NIL_P(RANGE_END(r))) rb_raise(rb_eRangeError, "cannot get the last element of endless range");
    if (!argc) return RANGE_END(r);
    VALUE a = range_to_a(r);
    long n = NUM2LONG(argv[0]), len = RARRAY_LEN(a);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    if (n > len) n = len;
    return rb_ary_subseq(a, len - n, n);
}
static VALUE range_min(int argc, const VALUE *argv, VALUE r) {
    if (rb_block_given_p() || argc) return rb_call_super(argc, argv);
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (NIL_P(e)) return b;
    int c = r_less(b, e);
    if (c == 2 || c > 0 || (c == 0 && RTEST(RANGE_EXCL(r)))) return Qnil;
    return b;
}
static VALUE range_max(int argc, const VALUE *argv, VALUE r) {
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (NIL_P(e)) rb_raise(rb_eRangeError, "cannot get the maximum of endless range");
    if (rb_block_given_p() || argc || (RTEST(RANGE_EXCL(r)) && !INTEGER_P(e))) {
        if (RTEST(RANGE_EXCL(r)) && !INTEGER_P(e) && !rb_block_given_p() && !argc && (FLOAT_P(e) || rb_obj_is_kind_of(e, rb_cNumeric)))
            rb_raise(rb_eTypeError, "cannot exclude non Integer end value");
        return rb_call_super(argc, argv);
    }
    int c = r_less(b, e);
    if (c == 2 || c > 0 || (c == 0 && RTEST(RANGE_EXCL(r)))) return Qnil;
    if (RTEST(RANGE_EXCL(r))) {
        if (!INTEGER_P(b)) rb_raise(rb_eTypeError, "cannot exclude end value with non Integer begin value");
        return rb13_int_minus(e, INT2FIX(1));
    }
    return e;
}
static VALUE range_minmax(VALUE r) {
    if (rb_block_given_p()) return rb_call_super(0, NULL);
    return rb_assoc_new(range_min(0, NULL, r), range_max(0, NULL, r));
}
static VALUE range_sum(int argc, const VALUE *argv, VALUE r) {
    VALUE b = RANGE_BEG(r), e = RANGE_END(r);
    if (!rb_block_given_p() && INTEGER_P(b) && INTEGER_P(e)) {
        VALUE init = argc ? argv[0] : INT2FIX(0);
        if (INTEGER_P(init)) {
            VALUE last = RTEST(RANGE_EXCL(r)) ? rb13_int_minus(e, INT2FIX(1)) : e;
            if (RTEST(rb_funcall(last, rb13_id_lt, 1, b))) return init;
            VALUE n = rb13_int_plus(rb13_int_minus(last, b), INT2FIX(1));
            VALUE s = rb_funcall(rb13_int_mul(n, rb13_int_plus(b, last)), rb13_id_div, 1, INT2FIX(2));
            return rb13_int_plus(init, s);
        }
    }
    return rb_call_super(argc, argv);
}
static VALUE range_count(int argc, const VALUE *argv, VALUE r) {
    if (!argc && !rb_block_given_p()) {
        VALUE s = range_size(r);
        if (!NIL_P(s)) return s;
    }
    return rb_call_super(argc, argv);
}
static VALUE range_to_s(VALUE r) {
    VALUE s = rb_obj_as_string(RANGE_BEG(r));
    s = rb_str_dup(s);
    rb_str_cat(s, RTEST(RANGE_EXCL(r)) ? "..." : "..", RTEST(RANGE_EXCL(r)) ? 3 : 2);
    rb_str_buf_append(s, rb_obj_as_string(RANGE_END(r)));
    return s;
}
static VALUE range_inspect_r(VALUE r, VALUE d, int recur) {
    (void)d;
    if (recur) return RB13_STR(RTEST(RANGE_EXCL(r)) ? "(... ... ...)" : "(... .. ...)");
    VALUE s = rb_str_dup(rb_inspect(RANGE_BEG(r)));
    rb_str_cat(s, RTEST(RANGE_EXCL(r)) ? "..." : "..", RTEST(RANGE_EXCL(r)) ? 3 : 2);
    if (!NIL_P(RANGE_END(r))) rb_str_buf_append(s, rb_inspect(RANGE_END(r)));
    return s;
}
static VALUE range_inspect(VALUE r) { return rb_exec_recursive(range_inspect_r, r, Qnil); }
static VALUE range_step(int argc, const VALUE *argv, VALUE r) {
    rb13_check_arity(argc, 0, 1);
    VALUE b = RANGE_BEG(r), e = RANGE_END(r), step = argc ? argv[0] : INT2FIX(1);
    int numeric = (INTEGER_P(b) || FLOAT_P(b)) && (NIL_P(e) || INTEGER_P(e) || FLOAT_P(e));
    if (!rb_block_given_p()) {
        if (numeric) {
            if (!(INTEGER_P(step) || FLOAT_P(step))) step = rb_to_int(step);
            if (RTEST(rb_funcall(step, rb13_id_lt, 1, INT2FIX(0)))) rb_raise(rb_eArgError, "step can't be negative");
            if (!RTEST(rb_funcall(step, rb_intern("nonzero?"), 0))) rb_raise(rb_eArgError, "step can't be 0");
            VALUE as = rb_obj_alloc(rb13_cArithSeq);
            rb_ivar_set(as, rb_intern("@begin"), b);
            rb_ivar_set(as, rb_intern("@end"), e);
            rb_ivar_set(as, rb_intern("@step"), step);
            rb_ivar_set(as, rb_intern("@exclude_end"), RANGE_EXCL(r));
            rb_ivar_set(as, rb_intern("@receiver"), r);
            rb_ivar_set(as, rb_intern("@method"), ID2SYM(rb_intern("step")));
            return as;
        }
        return rb13_enumeratorize(r, rb_intern("step"), argc, argv);
    }
    if (!(INTEGER_P(step) || FLOAT_P(step))) step = rb_to_int(step);
    if (RTEST(rb_funcall(step, rb13_id_lt, 1, INT2FIX(0)))) rb_raise(rb_eArgError, "step can't be negative");
    if (!RTEST(rb_funcall(step, rb_intern("nonzero?"), 0))) rb_raise(rb_eArgError, "step can't be 0");
    int excl = RTEST(RANGE_EXCL(r));
    if (FIXNUM_P(b) && FIXNUM_P(step) && (FIXNUM_P(e) || NIL_P(e))) {
        long st = FIX2LONG(step), i = FIX2LONG(b);
        if (NIL_P(e)) { VALUE v = b; for (;;) { rb_yield(v); v = rb13_int_plus(v, step); } }
        long hi = FIX2LONG(e);
        for (; excl ? i < hi : i <= hi; i += st) rb_yield(LONG2NUM(i));
        return r;
    }
    if (FLOAT_P(b) || FLOAT_P(e) || FLOAT_P(step)) {
        double fb = rb_num2dbl(b), fs = rb_num2dbl(step), fe = NIL_P(e) ? RB13_INF : rb_num2dbl(e);
        double n = floor((fe - fb) / fs + 1e-9);
        if (__builtin_isinf(fe)) for (long i = 0;; i++) rb_yield(rb_float_new(fb + i * fs));
        for (long i = 0; i <= (long)n; i++) {
            double d = fb + i * fs;
            if (excl && d >= fe) break;
            if (d > fe) d = fe;
            rb_yield(rb_float_new(d));
        }
        return r;
    }
    if (numeric || INTEGER_P(b)) {
        VALUE v = b;
        for (;;) {
            if (!NIL_P(e)) {
                int c = rb_cmpint(rb_funcall(v, rb13_id_cmp, 1, e), v, e);
                if (c > 0 || (excl && c == 0)) break;
            }
            rb_yield(v);
            v = rb_funcall(v, '+', 1, step);
        }
        return r;
    }
    long st = NUM2LONG(step), k = 0;
    VALUE a = rb_funcall(r, rb13_id_to_a, 0);
    for (long i = 0; i < RARRAY_LEN(a); i++, k++) if (k % st == 0) rb_yield(RARRAY_AREF(a, i));
    return r;
}
static VALUE range_percent(VALUE r, VALUE step) { return range_step(1, &step, r); }
static VALUE range_dup_frozen_check(VALUE r) { return r; }

void rb13_init_range_struct(void) {
    id_members = rb_intern("__members__");
    id_kwinit = rb_intern("__keyword_init__");
    VALUE S = rb_cStruct = rb_define_class("Struct", rb_cObject);
    rb_include_module(S, rb13_enumerable_module());
    rb_undef_alloc_func(S);
    rb_define_singleton_method(S, "new", (VALUE(*)())struct_s_def, -1);
    rb_define_method(S, "initialize", (VALUE(*)())struct_initialize_m, -1);
    rb_define_method(S, "initialize_copy", (VALUE(*)())struct_init_copy, 1);
    rb_define_method(S, "==", (VALUE(*)())struct_eq, 1);
    rb_define_method(S, "eql?", (VALUE(*)())struct_eql, 1);
    rb_define_method(S, "hash", (VALUE(*)())struct_hash, 0);
    rb_define_method(S, "inspect", (VALUE(*)())struct_inspect, 0);
    rb_define_method(S, "to_s", (VALUE(*)())struct_inspect, 0);
    rb_define_method(S, "to_a", (VALUE(*)())struct_to_a, 0);
    rb_define_method(S, "deconstruct", (VALUE(*)())struct_to_a, 0);
    rb_define_method(S, "values", (VALUE(*)())struct_to_a, 0);
    rb_define_method(S, "to_h", (VALUE(*)())struct_to_h, 0);
    rb_define_method(S, "size", (VALUE(*)())struct_size_m, 0);
    rb_define_method(S, "length", (VALUE(*)())struct_size_m, 0);
    rb_define_method(S, "each", (VALUE(*)())struct_each, 0);
    rb_define_method(S, "each_pair", (VALUE(*)())struct_each_pair, 0);
    rb_define_method(S, "[]", (VALUE(*)())struct_aref_m, 1);
    rb_define_method(S, "[]=", (VALUE(*)())struct_aset_m, 2);
    rb_define_method(S, "select", (VALUE(*)())struct_select, -1);
    rb_define_method(S, "filter", (VALUE(*)())struct_select, -1);
    rb_define_method(S, "values_at", (VALUE(*)())struct_values_at, -1);
    rb_define_method(S, "members", (VALUE(*)())struct_members_m, 0);
    rb_define_method(S, "dig", (VALUE(*)())struct_dig, -1);

    VALUE R = rb_cRange = rb_define_class("Range", rb_cObject);
    rb_include_module(R, rb13_enumerable_module());
    rb_define_alloc_func(R, range_alloc);
    rb_define_singleton_method(R, "new", (VALUE(*)())range_s_new, -1);
    rb_define_private_method(R, "initialize", (VALUE(*)())range_initialize, -1);
    rb_define_method(R, "initialize_copy", (VALUE(*)())range_init_copy, 1);
    rb_define_method(R, "==", (VALUE(*)())range_eq, 1);
    rb_define_method(R, "===", (VALUE(*)())range_eqq, 1);
    rb_define_method(R, "eql?", (VALUE(*)())range_eql, 1);
    rb_define_method(R, "hash", (VALUE(*)())range_hash, 0);
    rb_define_method(R, "each", (VALUE(*)())range_each, 0);
    rb_define_method(R, "reverse_each", (VALUE(*)())range_reverse_each, 0);
    rb_define_method(R, "step", (VALUE(*)())range_step, -1);
    rb_define_method(R, "%", (VALUE(*)())range_percent, 1);
    rb_define_method(R, "begin", (VALUE(*)())range_begin, 0);
    rb_define_method(R, "end", (VALUE(*)())range_end, 0);
    rb_define_method(R, "first", (VALUE(*)())range_first, -1);
    rb_define_method(R, "last", (VALUE(*)())range_last, -1);
    rb_define_method(R, "min", (VALUE(*)())range_min, -1);
    rb_define_method(R, "max", (VALUE(*)())range_max, -1);
    rb_define_method(R, "minmax", (VALUE(*)())range_minmax, 0);
    rb_define_method(R, "sum", (VALUE(*)())range_sum, -1);
    rb_define_method(R, "count", (VALUE(*)())range_count, -1);
    rb_define_method(R, "size", (VALUE(*)())range_size, 0);
    rb_define_method(R, "to_a", (VALUE(*)())range_to_a, 0);
    rb_define_method(R, "entries", (VALUE(*)())range_to_a, 0);
    rb_define_method(R, "to_s", (VALUE(*)())range_to_s, 0);
    rb_define_method(R, "inspect", (VALUE(*)())range_inspect, 0);
    rb_define_method(R, "exclude_end?", (VALUE(*)())range_excl, 0);
    rb_define_method(R, "member?", (VALUE(*)())range_include, 1);
    rb_define_method(R, "include?", (VALUE(*)())range_include, 1);
    rb_define_method(R, "cover?", (VALUE(*)())range_cover, 1);
    (void)range_dup_frozen_check;
}
