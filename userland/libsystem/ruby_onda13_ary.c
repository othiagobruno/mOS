/*
 * mOS libSystem — Ruby.framework (onda 13): Array. Layout do ABI 2.6 (até 3 elementos embutidos, depois o
 * buffer no heap com len/capa); o buffer é sempre próprio (as funções *_shared copiam). Também o Array#pack e o
 * String#unpack nas diretivas mais usadas (a A Z B b H h C c S s L l Q q J j N n V v U w m M u x X @ e E f F d D g G).
 */
#include "ruby_onda13.h"

VALUE rb_cArray;
#define ARY_EMBED_MAX 3
#define ARY_EMBED_P(a) (RBASIC(a)->flags & RARRAY_EMBED_FLAG)

/* ------------------------------------------------------------------ armazenamento */
static void ary_set_len(VALUE a, long n) {
    if (ARY_EMBED_P(a))
        RBASIC(a)->flags = (RBASIC(a)->flags & ~RARRAY_EMBED_LEN_MASK) | ((VALUE)n << RARRAY_EMBED_LEN_SHIFT);
    else
        RARRAY(a)->as.heap.len = n;
}
static long ary_capa(VALUE a) { return ARY_EMBED_P(a) ? ARY_EMBED_MAX : RARRAY(a)->as.heap.aux.capa; }
void rb13_ary_reserve(VALUE a, long n) {
    if (n <= ary_capa(a)) return;
    if (n > 0x0fffffffffffffffL / (long)sizeof(VALUE)) rb_raise(rb_eArgError, "array size too big");
    long len = RARRAY_LEN(a);
    if (ARY_EMBED_P(a)) {
        VALUE *p = malloc(sizeof(VALUE) * (size_t)n);
        if (!p) rb_raise(rb_eNoMemError, "failed to allocate memory");
        memcpy(p, RARRAY(a)->as.ary, sizeof(VALUE) * (size_t)len);
        RBASIC(a)->flags &= ~(RARRAY_EMBED_FLAG | RARRAY_EMBED_LEN_MASK);
        RARRAY(a)->as.heap.ptr = p;
        RARRAY(a)->as.heap.len = len;
        RARRAY(a)->as.heap.aux.capa = n;
    } else {
        VALUE *p = realloc(RARRAY(a)->as.heap.ptr, sizeof(VALUE) * (size_t)n);
        if (!p) rb_raise(rb_eNoMemError, "failed to allocate memory");
        RARRAY(a)->as.heap.ptr = p;
        RARRAY(a)->as.heap.aux.capa = n;
    }
}
static void ary_grow(VALUE a, long need) {
    long c = ary_capa(a);
    if (need <= c) return;
    long nc = c < 16 ? 16 : c + c / 2;
    if (nc < need) nc = need;
    rb13_ary_reserve(a, nc);
}
static VALUE ary_alloc(VALUE klass) { return rb13_newobj(klass, T_ARRAY | RARRAY_EMBED_FLAG); }
void rb_ary_modify(VALUE a) { rb13_check_frozen(a); }
static void ary_modify(VALUE a) { rb13_check_frozen(a); }
VALUE rb_ary_new_capa(long n) {
    if (n < 0) rb_raise(rb_eArgError, "negative array size (or size too big)");
    VALUE a = ary_alloc(rb_cArray);
    if (n > ARY_EMBED_MAX) rb13_ary_reserve(a, n);
    return a;
}
VALUE rb_ary_new(void) { return rb_ary_new_capa(0); }
VALUE rb_ary_tmp_new(long n) { VALUE a = rb_ary_new_capa(n); return a; }
VALUE rb_ary_new_from_values(long n, const VALUE *v) {
    VALUE a = rb_ary_new_capa(n);
    if (n && v) memcpy(RARRAY_PTR(a), v, sizeof(VALUE) * (size_t)n);
    else for (long i = 0; i < n; i++) RARRAY_PTR(a)[i] = Qnil;
    ary_set_len(a, n);
    return a;
}
VALUE rb_ary_new_from_args(long n, ...) {
    VALUE a = rb_ary_new_capa(n);
    va_list ap;
    va_start(ap, n);
    for (long i = 0; i < n; i++) RARRAY_PTR(a)[i] = va_arg(ap, VALUE);
    va_end(ap);
    ary_set_len(a, n);
    return a;
}
VALUE rb13_ary_of(int n, ...) {
    VALUE a = rb_ary_new_capa(n);
    va_list ap;
    va_start(ap, n);
    for (int i = 0; i < n; i++) RARRAY_PTR(a)[i] = va_arg(ap, VALUE);
    va_end(ap);
    ary_set_len(a, n);
    return a;
}
VALUE rb13_ary_tmp(long n, const VALUE *v) { return rb_ary_new_from_values(n, v); }
VALUE rb_assoc_new(VALUE a, VALUE b) { return rb_ary_new_from_args(2, a, b); }
void rb_ary_free(VALUE a) {
    if (!ARY_EMBED_P(a)) {
        free(RARRAY(a)->as.heap.ptr);
        RBASIC(a)->flags |= RARRAY_EMBED_FLAG;
    }
    ary_set_len(a, 0);
}
VALUE rb_ary_freeze(VALUE a) { return rb_obj_freeze(a); }
void rb_ary_detransient(VALUE a) { (void)a; /* sem heap transitório: o buffer já é definitivo */ }
VALUE *rb_ary_ptr_use_start(VALUE a) { return RARRAY_PTR(a); }
void rb_ary_ptr_use_end(VALUE a) { (void)a; /* o ponteiro não se move enquanto o array não cresce */ }
VALUE rb_ary_shared_with_p(VALUE a, VALUE b) {
    /* os buffers nunca são compartilhados: só o mesmo array "compartilha" consigo */
    return RB_BOOL(a == b && !ARY_EMBED_P(a) && RARRAY_LEN(a) > 0);
}

/* ------------------------------------------------------------------ acesso */
VALUE rb_ary_entry(VALUE a, long i) {
    long n = RARRAY_LEN(a);
    if (i < 0) i += n;
    if (i < 0 || i >= n) return Qnil;
    return RARRAY_AREF(a, i);
}
void rb_ary_store(VALUE a, long i, VALUE v) {
    long n = RARRAY_LEN(a);
    if (i < 0) {
        i += n;
        if (i < 0) rb_raise(rb_eIndexError, "index %ld too small for array; minimum: -%ld", i - n, n);
    }
    ary_modify(a);
    if (i >= n) {
        ary_grow(a, i + 1);
        for (long k = n; k < i; k++) RARRAY_PTR(a)[k] = Qnil;
        ary_set_len(a, i + 1);
    }
    RARRAY_PTR(a)[i] = v;
}
VALUE rb_ary_push(VALUE a, VALUE v) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    ary_grow(a, n + 1);
    RARRAY_PTR(a)[n] = v;
    ary_set_len(a, n + 1);
    return a;
}
VALUE rb_ary_cat(VALUE a, const VALUE *v, long k) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    ary_grow(a, n + k);
    memmove(RARRAY_PTR(a) + n, v, sizeof(VALUE) * (size_t)k);
    ary_set_len(a, n + k);
    return a;
}
VALUE rb_ary_pop(VALUE a) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    if (!n) return Qnil;
    VALUE v = RARRAY_AREF(a, n - 1);
    ary_set_len(a, n - 1);
    return v;
}
VALUE rb_ary_shift(VALUE a) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    if (!n) return Qnil;
    VALUE *p = RARRAY_PTR(a);
    VALUE v = p[0];
    memmove(p, p + 1, sizeof(VALUE) * (size_t)(n - 1));
    ary_set_len(a, n - 1);
    return v;
}
static void ary_insert_vals(VALUE a, long pos, long del, const VALUE *v, long k) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    if (pos > n) {
        ary_grow(a, pos + k);
        for (long i = n; i < pos; i++) RARRAY_PTR(a)[i] = Qnil;
        memmove(RARRAY_PTR(a) + pos, v, sizeof(VALUE) * (size_t)k);
        ary_set_len(a, pos + k);
        return;
    }
    if (pos + del > n) del = n - pos;
    long nn = n - del + k;
    VALUE tmp[8], *vc = (VALUE *)v;
    if (k <= 8) { memcpy(tmp, v, sizeof(VALUE) * (size_t)k); vc = tmp; }
    else { vc = malloc(sizeof(VALUE) * (size_t)k); memcpy(vc, v, sizeof(VALUE) * (size_t)k); }
    ary_grow(a, nn);
    VALUE *p = RARRAY_PTR(a);
    memmove(p + pos + k, p + pos + del, sizeof(VALUE) * (size_t)(n - pos - del));
    memcpy(p + pos, vc, sizeof(VALUE) * (size_t)k);
    ary_set_len(a, nn);
    if (vc != tmp) free(vc);
}
VALUE rb_ary_unshift(VALUE a, VALUE v) { ary_insert_vals(a, 0, 0, &v, 1); return a; }
VALUE rb_ary_subseq(VALUE a, long beg, long len) {
    long n = RARRAY_LEN(a);
    if (beg > n || beg < 0 || len < 0) return Qnil;
    if (beg + len > n) len = n - beg;
    VALUE r = ary_alloc(rb_obj_class(a) == rb_cArray ? rb_cArray : rb_cArray);
    rb13_ary_reserve(r, len);
    memcpy(RARRAY_PTR(r), RARRAY_PTR(a) + beg, sizeof(VALUE) * (size_t)len);
    ary_set_len(r, len);
    return r;
}
VALUE rb_ary_dup(VALUE a) {
    VALUE r = rb_ary_new_from_values(RARRAY_LEN(a), RARRAY_PTR(a));
    return r;
}
VALUE rb_ary_resurrect(VALUE a) { return rb_ary_dup(a); }
VALUE rb_ary_clear(VALUE a) {
    ary_modify(a);
    ary_set_len(a, 0);
    if (!ARY_EMBED_P(a) && ary_capa(a) > 64) {
        free(RARRAY(a)->as.heap.ptr);
        RBASIC(a)->flags |= RARRAY_EMBED_FLAG;
        ary_set_len(a, 0);
    }
    return a;
}
VALUE rb_ary_replace(VALUE a, VALUE b) {
    ary_modify(a);
    b = rb_ary_to_ary(b);
    if (a == b) return a;
    long n = RARRAY_LEN(b);
    rb13_ary_reserve(a, n);
    memmove(RARRAY_PTR(a), RARRAY_PTR(b), sizeof(VALUE) * (size_t)n);
    ary_set_len(a, n);
    return a;
}
VALUE rb_ary_resize(VALUE a, long n) {
    ary_modify(a);
    long len = RARRAY_LEN(a);
    if (n < 0) rb_raise(rb_eIndexError, "index %ld too small for array; minimum: -%ld", n, len);
    if (n > len) {
        ary_grow(a, n);
        for (long i = len; i < n; i++) RARRAY_PTR(a)[i] = Qnil;
    }
    ary_set_len(a, n);
    return a;
}
VALUE rb_check_array_type(VALUE v) { return rb_check_convert_type(v, T_ARRAY, "Array", "to_ary"); }
VALUE rb_ary_to_ary(VALUE v) {
    VALUE a = rb_check_array_type(v);
    if (!NIL_P(a)) return a;
    return rb_ary_new_from_values(1, &v);
}
static VALUE to_ary(VALUE v) { return rb_convert_type(v, T_ARRAY, "Array", "to_ary"); }
VALUE rb_ary_concat(VALUE a, VALUE b) {
    b = to_ary(b);
    ary_modify(a);
    if (RARRAY_LEN(b)) {
        long k = RARRAY_LEN(b);
        VALUE *copy = a == b ? malloc(sizeof(VALUE) * (size_t)k) : NULL;
        if (copy) memcpy(copy, RARRAY_PTR(b), sizeof(VALUE) * (size_t)k);
        rb_ary_cat(a, copy ? copy : RARRAY_PTR(b), k);
        free(copy);
    }
    return a;
}
VALUE rb_ary_plus(VALUE a, VALUE b) {
    b = to_ary(b);
    long x = RARRAY_LEN(a), y = RARRAY_LEN(b);
    VALUE r = rb_ary_new_capa(x + y);
    memcpy(RARRAY_PTR(r), RARRAY_PTR(a), sizeof(VALUE) * (size_t)x);
    memcpy(RARRAY_PTR(r) + x, RARRAY_PTR(b), sizeof(VALUE) * (size_t)y);
    ary_set_len(r, x + y);
    return r;
}
VALUE rb_ary_reverse(VALUE a) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    VALUE *p = RARRAY_PTR(a);
    for (long i = 0; i < n / 2; i++) { VALUE t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }
    return a;
}
static void rotate_buf(VALUE *p, long n, long k) {
    if (n <= 1) return;
    k %= n;
    if (k < 0) k += n;
    if (!k) return;
    VALUE *t = malloc(sizeof(VALUE) * (size_t)n);
    for (long i = 0; i < n; i++) t[i] = p[(i + k) % n];
    memcpy(p, t, sizeof(VALUE) * (size_t)n);
    free(t);
}
VALUE rb_ary_rotate(VALUE a, long k) {
    ary_modify(a);
    long n = RARRAY_LEN(a);
    if (n > 1) { rotate_buf(RARRAY_PTR(a), n, k); return a; }
    return Qnil;
}
VALUE rb_ary_includes(VALUE a, VALUE v) {
    for (long i = 0; i < RARRAY_LEN(a); i++) if (rb13_obj_equal(RARRAY_AREF(a, i), v)) return Qtrue;
    return Qfalse;
}
VALUE rb_ary_delete(VALUE a, VALUE v) {
    long j = 0;
    VALUE found = Qundef;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (rb13_obj_equal(e, v)) { found = e; continue; }
        if (j != i) { ary_modify(a); RARRAY_PTR(a)[j] = e; }
        j++;
    }
    if (found == Qundef) return Qnil;
    ary_modify(a);
    if (j < RARRAY_LEN(a)) ary_set_len(a, j);
    return found;
}
VALUE rb_ary_delete_at(VALUE a, long pos) {
    long n = RARRAY_LEN(a);
    if (pos >= n) return Qnil;
    if (pos < 0) { pos += n; if (pos < 0) return Qnil; }
    ary_modify(a);
    VALUE *p = RARRAY_PTR(a);
    VALUE v = p[pos];
    memmove(p + pos, p + pos + 1, sizeof(VALUE) * (size_t)(n - pos - 1));
    ary_set_len(a, n - 1);
    return v;
}
VALUE rb_ary_assoc(VALUE a, VALUE k) {
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = rb_check_array_type(RARRAY_AREF(a, i));
        if (!NIL_P(e) && RARRAY_LEN(e) > 0 && rb13_obj_equal(RARRAY_AREF(e, 0), k)) return e;
    }
    return Qnil;
}
VALUE rb_ary_rassoc(VALUE a, VALUE v) {
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (ARRAY_P(e) && RARRAY_LEN(e) > 1 && rb13_obj_equal(RARRAY_AREF(e, 1), v)) return e;
    }
    return Qnil;
}
VALUE rb_get_values_at(VALUE obj, long olen, int argc, const VALUE *argv, VALUE (*func)(VALUE, long)) {
    VALUE r = rb_ary_new_capa(argc);
    for (int i = 0; i < argc; i++) {
        if (FIXNUM_P(argv[i])) { rb_ary_push(r, func(obj, FIX2LONG(argv[i]))); continue; }
        long beg, len;
        VALUE rr = rb_range_beg_len(argv[i], &beg, &len, olen, 1);
        if (rr == Qtrue) {
            long end = olen < beg + len ? olen : beg + len;
            for (long j = beg; j < end; j++) rb_ary_push(r, func(obj, j));
            for (long j = end; j < beg + len; j++) rb_ary_push(r, Qnil);
            continue;
        }
        rb_ary_push(r, func(obj, NUM2LONG(argv[i])));
    }
    return r;
}

/* ------------------------------------------------------------------ ordenação (merge sort estável) */
typedef struct { rb13_block_t *blk; VALUE ary; } sortctx;
static int sort_cmp(sortctx *c, VALUE a, VALUE b) {
    if (c->blk) {
        VALUE args[2] = {a, b};
        VALUE r = rb13_yield_blk(c->blk, 2, args, Qnil, Qundef, 0);
        return rb_cmpint(r, a, b);
    }
    if (FIXNUM_P(a) && FIXNUM_P(b) && rb_method_basic_definition_p(rb_cInteger, rb13_id_cmp)) {
        long x = FIX2LONG(a), y = FIX2LONG(b);
        return x < y ? -1 : x > y;
    }
    if (STRING_P(a) && STRING_P(b) && rb_method_basic_definition_p(rb_cString, rb13_id_cmp)) return rb_str_cmp(a, b);
    if (FLOAT_P(a) && FLOAT_P(b) && rb_method_basic_definition_p(rb_cFloat, rb13_id_cmp)) {
        double x = rb_float_value(a), y = rb_float_value(b);
        if (x != x || y != y) rb_cmperr(a, b);
        return x < y ? -1 : x > y;
    }
    VALUE r = rb_funcall(a, rb13_id_cmp, 1, b);
    if (NIL_P(r)) rb_cmperr(a, b);
    return rb_cmpint(r, a, b);
}
static void msort(sortctx *c, VALUE *v, VALUE *tmp, long n) {
    if (n < 2) return;
    if (n <= 8) {
        for (long i = 1; i < n; i++) {
            VALUE x = v[i];
            long j = i - 1;
            while (j >= 0 && sort_cmp(c, v[j], x) > 0) { v[j + 1] = v[j]; j--; }
            v[j + 1] = x;
        }
        return;
    }
    long m = n / 2;
    msort(c, v, tmp, m);
    msort(c, v + m, tmp, n - m);
    long i = 0, j = m, k = 0;
    while (i < m && j < n) tmp[k++] = sort_cmp(c, v[i], v[j]) <= 0 ? v[i++] : v[j++];
    while (i < m) tmp[k++] = v[i++];
    while (j < n) tmp[k++] = v[j++];
    memcpy(v, tmp, sizeof(VALUE) * (size_t)n);
}
VALUE rb13_ary_sort(VALUE a, rb13_block_t *blk) {
    /* ordena uma cópia oculta (o bloco pode mexer no original) e copia de volta */
    long n = RARRAY_LEN(a);
    VALUE work = rb_ary_new_from_values(n, RARRAY_PTR(a));
    VALUE tmp = rb_ary_new_capa(n);
    sortctx c = {blk, a};
    msort(&c, RARRAY_PTR(work), RARRAY_PTR(tmp), n);
    ary_modify(a);
    rb13_ary_reserve(a, n);
    memcpy(RARRAY_PTR(a), RARRAY_PTR(work), sizeof(VALUE) * (size_t)n);
    ary_set_len(a, n);
    return a;
}
VALUE rb_ary_sort_bang(VALUE a) { ary_modify(a); return rb13_ary_sort(a, rb13_cur_block()); }
VALUE rb_ary_sort(VALUE a) { VALUE r = rb_ary_dup(a); return rb13_ary_sort(r, rb13_cur_block()); }

/* ------------------------------------------------------------------ texto */
static VALUE join_recur(VALUE a, VALUE sep, int recur) {
    if (recur) rb_raise(rb_eArgError, "recursive array join");
    VALUE out = rb_usascii_str_new(NULL, 0);
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        if (i > 0 && !NIL_P(sep)) rb_str_buf_append(out, sep);
        VALUE e = RARRAY_AREF(a, i), s;
        if (STRING_P(e)) s = e;
        else if (SYMBOL_P(e)) s = rb_sym2str(e);
        else if (ARRAY_P(e)) s = rb_exec_recursive(join_recur, e, sep);
        else {
            s = rb_check_string_type(e);
            if (NIL_P(s)) {
                VALUE x = rb_check_array_type(e);
                s = NIL_P(x) ? rb_obj_as_string(e) : rb_exec_recursive(join_recur, x, sep);
            }
        }
        rb_str_buf_append(out, s);
    }
    return out;
}
VALUE rb_ary_join(VALUE a, VALUE sep) {
    if (NIL_P(sep)) sep = rb_output_fs;
    if (!NIL_P(sep)) sep = rb_str_to_str(sep);
    if (RARRAY_LEN(a) == 0) return rb_usascii_str_new(NULL, 0);
    return rb_exec_recursive(join_recur, a, sep);
}
static VALUE inspect_ary(VALUE a, VALUE d, int recur) {
    (void)d;
    if (recur) return RB13_STR("[...]");
    VALUE s = rb_usascii_str_new("[", 1);
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        if (i) rb_str_cat(s, ", ", 2);
        VALUE e = rb_inspect(RARRAY_AREF(a, i));
        if (i == 0 && rb13_enc_idx_of(e) != ENCI_USASCII) rb13_enc_set_idx(s, rb13_enc_idx_of(e));
        rb_str_buf_append(s, e);
    }
    rb_str_cat(s, "]", 1);
    return s;
}
VALUE rb_ary_to_s(VALUE a) {
    if (RARRAY_LEN(a) == 0) return RB13_STR("[]");
    return rb_exec_recursive(inspect_ary, a, Qnil);
}

/* ------------------------------------------------------------------ comparação */
static VALUE ary_eq_recur(VALUE a, VALUE b, int recur) {
    if (recur) return Qtrue;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        if (i >= RARRAY_LEN(b)) return Qfalse;
        if (!rb13_obj_equal(RARRAY_AREF(a, i), RARRAY_AREF(b, i))) return Qfalse;
    }
    return Qtrue;
}
static VALUE ary_eq(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (!ARRAY_P(b)) {
        if (!rb_respond_to(b, rb13_id_to_ary)) return Qfalse;
        return rb_equal(b, a);
    }
    if (RARRAY_LEN(a) != RARRAY_LEN(b)) return Qfalse;
    return rb_exec_recursive_paired(ary_eq_recur, a, b, b);
}
static VALUE ary_eql_recur(VALUE a, VALUE b, int recur) {
    if (recur) return Qtrue;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        if (i >= RARRAY_LEN(b)) return Qfalse;
        if (!rb_eql(RARRAY_AREF(a, i), RARRAY_AREF(b, i))) return Qfalse;
    }
    return Qtrue;
}
static VALUE ary_eql(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (!ARRAY_P(b) || RARRAY_LEN(a) != RARRAY_LEN(b)) return Qfalse;
    return rb_exec_recursive_paired(ary_eql_recur, a, b, b);
}
static VALUE ary_hash_recur(VALUE a, VALUE d, int recur) {
    (void)d;
    st_index_t h = st_hash_start(0x1234 + (st_index_t)RARRAY_LEN(a));
    if (recur) return LONG2FIX(0x5678);
    for (long i = 0; i < RARRAY_LEN(a); i++) h = st_hash_uint(h, (st_index_t)NUM2LONG(rb_hash(RARRAY_AREF(a, i))));
    return LONG2FIX((long)(st_hash_end(h) >> 2));
}
static VALUE ary_hash(VALUE a) { return rb_exec_recursive_paired(ary_hash_recur, a, a, Qnil); }
static VALUE ary_cmp_recur(VALUE a, VALUE b, int recur) {
    if (recur) return Qundef;
    long n = RARRAY_LEN(a) < RARRAY_LEN(b) ? RARRAY_LEN(a) : RARRAY_LEN(b);
    for (long i = 0; i < n; i++) {
        VALUE r = rb_funcall(RARRAY_AREF(a, i), rb13_id_cmp, 1, RARRAY_AREF(b, i));
        if (NIL_P(r)) return Qnil;
        if (r != INT2FIX(0)) return r;
    }
    return Qundef;
}
VALUE rb_ary_cmp(VALUE a, VALUE b) {
    b = rb_check_array_type(b);
    if (NIL_P(b)) return Qnil;
    if (a == b) return INT2FIX(0);
    VALUE r = rb_exec_recursive_paired(ary_cmp_recur, a, b, b);
    if (r != Qundef) return r;
    long d = RARRAY_LEN(a) - RARRAY_LEN(b);
    return INT2FIX(d < 0 ? -1 : d > 0);
}

/* ------------------------------------------------------------------ métodos Ruby */
static VALUE ary_alloc_m(VALUE k) { return ary_alloc(k); }
static VALUE ary_s_create(int argc, const VALUE *argv, VALUE k) {
    VALUE a = ary_alloc(k);
    rb13_ary_reserve(a, argc);
    memcpy(RARRAY_PTR(a), argv, sizeof(VALUE) * (size_t)argc);
    ary_set_len(a, argc);
    return a;
}
static VALUE ary_s_try_convert(VALUE k, VALUE v) { (void)k; return rb_check_array_type(v); }
static VALUE ary_initialize(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 2);
    ary_modify(a);
    ary_set_len(a, 0);
    if (argc == 0) return a;
    if (argc == 1 && !FIXNUM_P(argv[0])) {
        VALUE x = rb_check_array_type(argv[0]);
        if (!NIL_P(x)) { rb_ary_replace(a, x); return a; }
    }
    long n = NUM2LONG(argv[0]);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    rb13_ary_reserve(a, n);
    if (rb_block_given_p()) {
        if (argc == 2) rb_warn("block supersedes default value argument");
        for (long i = 0; i < n; i++) { VALUE v = rb_yield(LONG2NUM(i)); rb_ary_store(a, i, v); }
    } else {
        VALUE v = argc == 2 ? argv[1] : Qnil;
        for (long i = 0; i < n; i++) RARRAY_PTR(a)[i] = v;
        ary_set_len(a, n);
    }
    return a;
}
static VALUE ary_init_copy(VALUE a, VALUE b) { if (a != b) rb_ary_replace(a, b); return a; }
static VALUE ary_to_a(VALUE a) {
    if (rb_obj_class(a) != rb_cArray) return rb_ary_new_from_values(RARRAY_LEN(a), RARRAY_PTR(a));
    return a;
}
static VALUE ary_to_ary_m(VALUE a) { return a; }
static VALUE ary_to_h(VALUE a) {
    VALUE h = rb_hash_new();
    int blk = rb_block_given_p();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (blk) e = rb_yield(e);
        VALUE p = rb_check_array_type(e);
        if (NIL_P(p)) rb_raise(rb_eTypeError, "wrong element type %s at %ld (expected array)", rb_obj_classname(e), i);
        if (RARRAY_LEN(p) != 2) rb_raise(rb_eArgError, "wrong array length at %ld (expected 2, was %ld)", i, RARRAY_LEN(p));
        rb_hash_aset(h, RARRAY_AREF(p, 0), RARRAY_AREF(p, 1));
    }
    return h;
}
static VALUE ary_inspect(VALUE a) { return rb_ary_to_s(a); }
static VALUE ary_length(VALUE a) { return LONG2NUM(RARRAY_LEN(a)); }
static VALUE ary_empty(VALUE a) { return RB_BOOL(RARRAY_LEN(a) == 0); }
static VALUE ary_frozen_m(VALUE a) { return RB_BOOL(OBJ_FROZEN(a)); }
VALUE rb_ary_aref(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, 2);
    if (argc == 2) {
        long beg = NUM2LONG(argv[0]), len = NUM2LONG(argv[1]), n = RARRAY_LEN(a);
        if (beg < 0) beg += n;
        return rb_ary_subseq(a, beg, len);
    }
    VALUE i = argv[0];
    if (FIXNUM_P(i)) return rb_ary_entry(a, FIX2LONG(i));
    long beg, len;
    VALUE r = rb_range_beg_len(i, &beg, &len, RARRAY_LEN(a), 0);
    if (r == Qtrue) return rb_ary_subseq(a, beg, len);
    if (NIL_P(r)) return Qnil;
    if (!SPECIAL_CONST_P(i) && rb_obj_is_kind_of(i, rb13_cArithSeq)) {
        rb_arithmetic_sequence_components_t cs;
        rb_arithmetic_sequence_extract(i, &cs);
        VALUE b = cs.begin, e = cs.end;
        int ex = cs.exclude_end;
        long stp = NUM2LONG(cs.step);
        if (stp == 0) rb_raise(rb_eArgError, "slice step cannot be zero");
        VALUE rng = rb_range_new(b, e, ex);
        long rb_, rl;
        if (rb_range_beg_len(rng, &rb_, &rl, RARRAY_LEN(a), 1) != Qtrue) return Qnil;
        VALUE out = rb_ary_new();
        if (stp > 0) for (long k = rb_; k < rb_ + rl; k += stp) rb_ary_push(out, RARRAY_AREF(a, k));
        else for (long k = rb_ + rl - 1; k >= rb_; k += stp) rb_ary_push(out, RARRAY_AREF(a, k));
        return out;
    }
    return rb_ary_entry(a, NUM2LONG(i));
}
static VALUE ary_aref_m(int argc, const VALUE *argv, VALUE a) { return rb_ary_aref(argc, argv, a); }
static void ary_splice(VALUE a, long beg, long len, VALUE rpl) {
    long n = RARRAY_LEN(a);
    if (len < 0) rb_raise(rb_eIndexError, "negative length (%ld)", len);
    if (beg < 0) {
        beg += n;
        if (beg < 0) rb_raise(rb_eIndexError, "index %ld too small for array; minimum: -%ld", beg - n, n);
    }
    VALUE r = rb_check_array_type(rpl);
    if (NIL_P(r)) ary_insert_vals(a, beg, len, &rpl, 1);
    else {
        VALUE copy = rb_ary_dup(r);
        ary_insert_vals(a, beg, len, RARRAY_PTR(copy), RARRAY_LEN(copy));
    }
}
static VALUE ary_aset(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 2, 3);
    ary_modify(a);
    if (argc == 3) { ary_splice(a, NUM2LONG(argv[0]), NUM2LONG(argv[1]), argv[2]); return argv[2]; }
    if (FIXNUM_P(argv[0])) { rb_ary_store(a, FIX2LONG(argv[0]), argv[1]); return argv[1]; }
    long beg, len;
    if (rb_range_beg_len(argv[0], &beg, &len, RARRAY_LEN(a), 1) == Qtrue) { ary_splice(a, beg, len, argv[1]); return argv[1]; }
    rb_ary_store(a, NUM2LONG(argv[0]), argv[1]);
    return argv[1];
}
static VALUE ary_at(VALUE a, VALUE i) { return rb_ary_entry(a, NUM2LONG(i)); }
static VALUE ary_dig(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, -1);
    VALUE v = rb_ary_entry(a, NUM2LONG(argv[0]));
    if (argc == 1 || NIL_P(v)) return v;
    return rb_funcallv(v, rb_intern("dig"), argc - 1, argv + 1);
}
static VALUE ary_fetch(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, 2);
    long i = NUM2LONG(argv[0]), n = RARRAY_LEN(a), k = i < 0 ? i + n : i;
    if (k < 0 || k >= n) {
        if (rb_block_given_p()) return rb_yield(argv[0]);
        if (argc == 2) return argv[1];
        rb_raise(rb_eIndexError, "index %ld outside of array bounds: %ld...%ld", i, -n, n);
    }
    return RARRAY_AREF(a, k);
}
static VALUE ary_first(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    if (!argc) return RARRAY_LEN(a) ? RARRAY_AREF(a, 0) : Qnil;
    long n = NUM2LONG(argv[0]);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    return rb_ary_subseq(a, 0, n);
}
static VALUE ary_last(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    long len = RARRAY_LEN(a);
    if (!argc) return len ? RARRAY_AREF(a, len - 1) : Qnil;
    long n = NUM2LONG(argv[0]);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    if (n > len) n = len;
    return rb_ary_subseq(a, len - n, n);
}
static VALUE ary_push_m(int argc, const VALUE *argv, VALUE a) { return rb_ary_cat(a, argv, argc); }
static VALUE ary_pop_m(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    ary_modify(a);
    if (!argc) return rb_ary_pop(a);
    long n = NUM2LONG(argv[0]), len = RARRAY_LEN(a);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    if (n > len) n = len;
    VALUE r = rb_ary_subseq(a, len - n, n);
    ary_set_len(a, len - n);
    return r;
}
static VALUE ary_shift_m(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    ary_modify(a);
    if (!argc) return rb_ary_shift(a);
    long n = NUM2LONG(argv[0]), len = RARRAY_LEN(a);
    if (n < 0) rb_raise(rb_eArgError, "negative array size");
    if (n > len) n = len;
    VALUE r = rb_ary_subseq(a, 0, n);
    ary_insert_vals(a, 0, n, NULL, 0);
    return r;
}
static VALUE ary_unshift_m(int argc, const VALUE *argv, VALUE a) { ary_insert_vals(a, 0, 0, argv, argc); return a; }
static VALUE ary_insert(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, -1);
    ary_modify(a);
    long pos = NUM2LONG(argv[0]);
    if (argc == 1) return a;
    long n = RARRAY_LEN(a);
    if (pos == -1) pos = n;
    else if (pos < 0) {
        pos += n + 1;
        if (pos < 0) rb_raise(rb_eIndexError, "index %ld too small for array; minimum: -%ld", NUM2LONG(argv[0]), n + 1);
    }
    ary_insert_vals(a, pos, 0, argv + 1, argc - 1);
    return a;
}
static VALUE ary_concat_m(int argc, const VALUE *argv, VALUE a) {
    ary_modify(a);
    if (argc == 1) return rb_ary_concat(a, argv[0]);
    VALUE all = rb_ary_new();
    for (int i = 0; i < argc; i++) rb_ary_concat(all, argv[i]);
    return rb_ary_concat(a, all);
}
VALUE rb_ary_each(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i));
    return a;
}
static VALUE ary_each_index(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(LONG2NUM(i));
    return a;
}
static VALUE ary_reverse_each(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    long i = RARRAY_LEN(a);
    while (i-- > 0) {
        rb_yield(RARRAY_AREF(a, i));
        if (i > RARRAY_LEN(a)) i = RARRAY_LEN(a);
    }
    return a;
}
static VALUE ary_index(int argc, const VALUE *argv, VALUE a) {
    if (argc == 0) {
        RETURN_ENUMERATOR(a, 0, NULL);
        for (long i = 0; i < RARRAY_LEN(a); i++) if (RTEST(rb_yield(RARRAY_AREF(a, i)))) return LONG2NUM(i);
        return Qnil;
    }
    rb13_check_arity(argc, 0, 1);
    if (rb_block_given_p()) rb_warn("given block not used");
    for (long i = 0; i < RARRAY_LEN(a); i++) if (rb13_obj_equal(RARRAY_AREF(a, i), argv[0])) return LONG2NUM(i);
    return Qnil;
}
static VALUE ary_rindex(int argc, const VALUE *argv, VALUE a) {
    long i = RARRAY_LEN(a);
    if (argc == 0) {
        RETURN_ENUMERATOR(a, 0, NULL);
        while (i-- > 0) {
            if (RTEST(rb_yield(RARRAY_AREF(a, i)))) return LONG2NUM(i);
            if (i > RARRAY_LEN(a)) break;
        }
        return Qnil;
    }
    rb13_check_arity(argc, 0, 1);
    while (i-- > 0) if (rb13_obj_equal(RARRAY_AREF(a, i), argv[0])) return LONG2NUM(i);
    return Qnil;
}
static VALUE ary_join_m(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    return rb_ary_join(a, argc ? argv[0] : Qnil);
}
static VALUE ary_reverse_m(VALUE a) { return rb_ary_reverse(rb_ary_dup(a)); }
static VALUE ary_reverse_bang(VALUE a) { return rb_ary_reverse(a); }
static VALUE ary_rotate_m(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    VALUE r = rb_ary_dup(a);
    rotate_buf(RARRAY_PTR(r), RARRAY_LEN(r), argc ? NUM2LONG(argv[0]) : 1);
    return r;
}
static VALUE ary_rotate_bang(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    ary_modify(a);
    rotate_buf(RARRAY_PTR(a), RARRAY_LEN(a), argc ? NUM2LONG(argv[0]) : 1);
    return a;
}
static VALUE ary_sort_m(VALUE a) { return rb_ary_sort(a); }
static VALUE ary_sort_bang_m(VALUE a) { return rb_ary_sort_bang(a); }
static VALUE ary_sort_by_bang(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    ary_modify(a);
    VALUE sorted = rb_funcall_passing_block(a, rb_intern("sort_by"), 0, NULL);
    rb_ary_replace(a, sorted);
    return a;
}
static VALUE ary_collect(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    VALUE r = rb_ary_new_capa(RARRAY_LEN(a));
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_ary_push(r, rb_yield(RARRAY_AREF(a, i)));
    return r;
}
static VALUE ary_collect_bang(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    ary_modify(a);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_ary_store(a, i, rb_yield(RARRAY_AREF(a, i)));
    return a;
}
static VALUE ary_select(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    VALUE r = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (RTEST(rb_yield(e))) rb_ary_push(r, e);
    }
    return r;
}
static long select_bang_core(VALUE a, int keep_true) {
    ary_modify(a);
    long j = 0, n0 = RARRAY_LEN(a);
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        int t = RTEST(rb_yield(e));
        if (t == keep_true) { RARRAY_PTR(a)[j++] = e; }
    }
    ary_set_len(a, j);
    return n0 - j;
}
static VALUE ary_select_bang(VALUE a) { RETURN_ENUMERATOR(a, 0, NULL); return select_bang_core(a, 1) ? a : Qnil; }
static VALUE ary_keep_if(VALUE a) { RETURN_ENUMERATOR(a, 0, NULL); select_bang_core(a, 1); return a; }
static VALUE ary_reject(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    VALUE r = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (!RTEST(rb_yield(e))) rb_ary_push(r, e);
    }
    return r;
}
static VALUE ary_reject_bang(VALUE a) { RETURN_ENUMERATOR(a, 0, NULL); return select_bang_core(a, 0) ? a : Qnil; }
static VALUE ary_delete_if(VALUE a) { RETURN_ENUMERATOR(a, 0, NULL); select_bang_core(a, 0); return a; }
static VALUE ary_values_at(int argc, const VALUE *argv, VALUE a) { return rb_get_values_at(a, RARRAY_LEN(a), argc, argv, rb_ary_entry); }
static VALUE ary_delete_m(VALUE a, VALUE v) {
    VALUE r = rb_ary_delete(a, v);
    if (NIL_P(r) && rb_block_given_p()) return rb_yield(v);
    return r;
}
static VALUE ary_delete_at_m(VALUE a, VALUE i) { return rb_ary_delete_at(a, NUM2LONG(i)); }
static VALUE ary_slice_bang(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, 2);
    ary_modify(a);
    long n = RARRAY_LEN(a);
    if (argc == 2) {
        long beg = NUM2LONG(argv[0]), len = NUM2LONG(argv[1]);
        if (beg < 0) beg += n;
        if (beg < 0 || beg > n || len < 0) return Qnil;
        if (beg + len > n) len = n - beg;
        VALUE r = rb_ary_subseq(a, beg, len);
        ary_insert_vals(a, beg, len, NULL, 0);
        return r;
    }
    if (!FIXNUM_P(argv[0])) {
        long beg, len;
        VALUE rr = rb_range_beg_len(argv[0], &beg, &len, n, 0);
        if (rr == Qtrue) {
            VALUE r = rb_ary_subseq(a, beg, len);
            ary_insert_vals(a, beg, len, NULL, 0);
            return r;
        }
        if (NIL_P(rr)) return Qnil;
    }
    return rb_ary_delete_at(a, NUM2LONG(argv[0]));
}
static VALUE ary_zip(int argc, const VALUE *argv, VALUE a) {
    VALUE *others = alloca(sizeof(VALUE) * (size_t)(argc + 1));
    for (int i = 0; i < argc; i++) {
        VALUE x = rb_check_array_type(argv[i]);
        if (NIL_P(x)) {
            if (!rb_respond_to(argv[i], rb13_id_each)) rb_raise(rb_eTypeError, "wrong argument type %s (must respond to :each)", rb_obj_classname(argv[i]));
            x = rb_funcall(argv[i], rb13_id_to_a, 0);
        }
        others[i] = x;
    }
    VALUE r = rb_block_given_p() ? Qnil : rb_ary_new_capa(RARRAY_LEN(a));
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE t = rb_ary_new_capa(argc + 1);
        rb_ary_push(t, RARRAY_AREF(a, i));
        for (int j = 0; j < argc; j++) rb_ary_push(t, rb_ary_entry(others[j], i));
        if (NIL_P(r)) rb_yield(t);
        else rb_ary_push(r, t);
    }
    return NIL_P(r) ? Qnil : r;
}
static VALUE ary_transpose(VALUE a) {
    long n = RARRAY_LEN(a), w = -1;
    VALUE r = rb_ary_new();
    for (long i = 0; i < n; i++) {
        VALUE row = to_ary(RARRAY_AREF(a, i));
        if (w < 0) {
            w = RARRAY_LEN(row);
            for (long j = 0; j < w; j++) rb_ary_push(r, rb_ary_new_capa(n));
        } else if (RARRAY_LEN(row) != w) {
            rb_raise(rb_eIndexError, "element size differs (%ld should be %ld)", RARRAY_LEN(row), w);
        }
        for (long j = 0; j < w; j++) rb_ary_push(RARRAY_AREF(r, j), RARRAY_AREF(row, j));
    }
    return r;
}
static VALUE ary_replace_m(VALUE a, VALUE b) { return rb_ary_replace(a, b); }
static VALUE ary_clear_m(VALUE a) { return rb_ary_clear(a); }
static VALUE ary_fill(int argc, const VALUE *argv, VALUE a) {
    VALUE item = Qnil;
    int blk = rb_block_given_p();
    if (blk) rb13_check_arity(argc, 0, 2);
    else { rb13_check_arity(argc, 1, 3); item = argv[0]; argv++; argc--; }
    ary_modify(a);
    long n = RARRAY_LEN(a), beg = 0, len = n;
    if (argc >= 1) {
        if (argc == 1 && !NIL_P(argv[0]) && !FIXNUM_P(argv[0]) && rb_range_beg_len(argv[0], &beg, &len, n, 1) == Qtrue) {
        } else {
            beg = NIL_P(argv[0]) ? 0 : NUM2LONG(argv[0]);
            if (beg < 0) { beg += n; if (beg < 0) beg = 0; }
            len = argc == 2 && !NIL_P(argv[1]) ? NUM2LONG(argv[1]) : n - beg;
        }
    }
    if (len < 0) return a;
    for (long i = beg; i < beg + len; i++) rb_ary_store(a, i, blk ? rb_yield(LONG2NUM(i)) : item);
    return a;
}
static VALUE ary_includes_m(VALUE a, VALUE v) { return rb_ary_includes(a, v); }
static VALUE ary_times(VALUE a, VALUE t) {
    VALUE s = rb_check_string_type(t);
    if (!NIL_P(s)) return rb_ary_join(a, s);
    long n = NUM2LONG(t);
    if (n < 0) rb_raise(rb_eArgError, "negative argument");
    long len = RARRAY_LEN(a);
    if (n && len > 0x7fffffffL / n) rb_raise(rb_eArgError, "argument too big");
    VALUE r = ary_alloc(rb_cArray);
    rb13_ary_reserve(r, len * n);
    for (long i = 0; i < n; i++) memcpy(RARRAY_PTR(r) + i * len, RARRAY_PTR(a), sizeof(VALUE) * (size_t)len);
    ary_set_len(r, len * n);
    return r;
}
/* conjuntos via Hash (eql?/hash) */
static VALUE ary_make_hash(VALUE a, int by_block) {
    VALUE h = rb_hash_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i), k = by_block ? rb_yield(e) : e;
        if (rb_hash_lookup2(h, k, Qundef) == Qundef) rb_hash_aset(h, k, e);
    }
    return h;
}
static VALUE ary_diff(VALUE a, VALUE b) {
    b = to_ary(b);
    VALUE h = ary_make_hash(b, 0), r = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (rb_hash_lookup2(h, e, Qundef) == Qundef) rb_ary_push(r, e);
    }
    return r;
}
static VALUE ary_difference(int argc, const VALUE *argv, VALUE a) {
    VALUE r = rb_ary_dup(a);
    for (int i = 0; i < argc; i++) r = ary_diff(r, argv[i]);
    return r;
}
static VALUE ary_and(VALUE a, VALUE b) {
    b = to_ary(b);
    VALUE h = ary_make_hash(b, 0), r = rb_ary_new(), seen = rb_hash_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (rb_hash_lookup2(h, e, Qundef) != Qundef && rb_hash_lookup2(seen, e, Qundef) == Qundef) {
            rb_hash_aset(seen, e, Qtrue);
            rb_ary_push(r, e);
        }
    }
    return r;
}
static VALUE ary_union_into(VALUE r, VALUE seen, VALUE b) {
    for (long i = 0; i < RARRAY_LEN(b); i++) {
        VALUE e = RARRAY_AREF(b, i);
        if (rb_hash_lookup2(seen, e, Qundef) == Qundef) { rb_hash_aset(seen, e, Qtrue); rb_ary_push(r, e); }
    }
    return r;
}
static VALUE ary_or(VALUE a, VALUE b) {
    b = to_ary(b);
    VALUE r = rb_ary_new(), seen = rb_hash_new();
    ary_union_into(r, seen, a);
    return ary_union_into(r, seen, b);
}
static VALUE ary_union(int argc, const VALUE *argv, VALUE a) {
    VALUE r = rb_ary_new(), seen = rb_hash_new();
    ary_union_into(r, seen, a);
    for (int i = 0; i < argc; i++) ary_union_into(r, seen, to_ary(argv[i]));
    return r;
}
static VALUE ary_uniq(VALUE a) {
    VALUE h = ary_make_hash(a, rb_block_given_p());
    return rb_funcall(h, rb_intern("values"), 0);
}
static VALUE ary_uniq_bang(VALUE a) {
    ary_modify(a);
    VALUE r = ary_uniq(a);
    if (RARRAY_LEN(r) == RARRAY_LEN(a)) return Qnil;
    rb_ary_replace(a, r);
    return a;
}
static VALUE ary_compact(VALUE a) {
    VALUE r = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(a); i++) if (!NIL_P(RARRAY_AREF(a, i))) rb_ary_push(r, RARRAY_AREF(a, i));
    return r;
}
static VALUE ary_compact_bang(VALUE a) {
    ary_modify(a);
    long j = 0, n = RARRAY_LEN(a);
    for (long i = 0; i < n; i++) if (!NIL_P(RARRAY_AREF(a, i))) RARRAY_PTR(a)[j++] = RARRAY_AREF(a, i);
    ary_set_len(a, j);
    return j == n ? Qnil : a;
}
static int flatten_into(VALUE r, VALUE a, long level, VALUE stack) {
    int mod = 0;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        VALUE x = level == 0 ? Qnil : rb_check_array_type(e);
        if (NIL_P(x)) { rb_ary_push(r, e); continue; }
        mod = 1;
        for (long k = 0; k < RARRAY_LEN(stack); k++) if (RARRAY_AREF(stack, k) == x) rb_raise(rb_eArgError, "tried to flatten recursive array");
        rb_ary_push(stack, x);
        flatten_into(r, x, level < 0 ? level : level - 1, stack);
        rb_ary_pop(stack);
    }
    return mod;
}
static VALUE ary_flatten(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    long level = argc && !NIL_P(argv[0]) ? NUM2LONG(argv[0]) : -1;
    if (level == 0) return rb_ary_dup(a);
    VALUE r = rb_ary_new(), st = rb_ary_new_from_args(1, a);
    flatten_into(r, a, level, st);
    return r;
}
static VALUE ary_flatten_bang(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    ary_modify(a);
    long level = argc && !NIL_P(argv[0]) ? NUM2LONG(argv[0]) : -1;
    if (level == 0) return Qnil;
    VALUE r = rb_ary_new(), st = rb_ary_new_from_args(1, a);
    if (!flatten_into(r, a, level, st)) return Qnil;
    rb_ary_replace(a, r);
    return a;
}
static VALUE ary_count(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    long n = 0;
    if (argc) { for (long i = 0; i < RARRAY_LEN(a); i++) if (rb13_obj_equal(RARRAY_AREF(a, i), argv[0])) n++; }
    else if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(a); i++) if (RTEST(rb_yield(RARRAY_AREF(a, i)))) n++; }
    else n = RARRAY_LEN(a);
    return LONG2NUM(n);
}
static VALUE rand_opt(int *argc, const VALUE *argv) {
    if (*argc > 0 && HASH_P(argv[*argc - 1])) {
        VALUE r = rb_hash_lookup2(argv[*argc - 1], ID2SYM(rb_intern("random")), Qundef);
        (*argc)--;
        if (r != Qundef) return r;
    }
    return Qundef;
}
unsigned long rb_genrand_ulong_limited(unsigned long limit);
static unsigned long rnd_lim(VALUE rnd, unsigned long lim) { return rnd == Qundef ? rb_genrand_ulong_limited(lim) : rb_random_ulong_limited(rnd, lim); }
static VALUE ary_shuffle_bang(int argc, const VALUE *argv, VALUE a) {
    VALUE rnd = rand_opt(&argc, argv);
    rb13_check_arity(argc, 0, 0);
    ary_modify(a);
    long i = RARRAY_LEN(a);
    while (i > 1) {
        long j = (long)rnd_lim(rnd, (unsigned long)(i - 1));
        if (RARRAY_LEN(a) < i) rb_raise(rb_eRuntimeError, "modified during shuffle");
        i--;
        VALUE t = RARRAY_PTR(a)[i];
        RARRAY_PTR(a)[i] = RARRAY_PTR(a)[j];
        RARRAY_PTR(a)[j] = t;
    }
    return a;
}
static VALUE ary_shuffle(int argc, const VALUE *argv, VALUE a) { return ary_shuffle_bang(argc, argv, rb_ary_dup(a)); }
static VALUE ary_sample(int argc, const VALUE *argv, VALUE a) {
    VALUE rnd = rand_opt(&argc, argv);
    rb13_check_arity(argc, 0, 1);
    long len = RARRAY_LEN(a);
    if (!argc) return len ? RARRAY_AREF(a, (long)rnd_lim(rnd, (unsigned long)(len - 1))) : Qnil;
    long n = NUM2LONG(argv[0]);
    if (n < 0) rb_raise(rb_eArgError, "negative sample number");
    if (n > len) n = len;
    VALUE c = rb_ary_dup(a);
    for (long i = 0; i < n; i++) {
        long j = i + (long)rnd_lim(rnd, (unsigned long)(len - i - 1));
        VALUE t = RARRAY_PTR(c)[i];
        RARRAY_PTR(c)[i] = RARRAY_PTR(c)[j];
        RARRAY_PTR(c)[j] = t;
    }
    ary_set_len(c, n);
    return c;
}
static VALUE ary_cycle(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    RETURN_ENUMERATOR(a, argc, argv);
    long n = argc && !NIL_P(argv[0]) ? NUM2LONG(argv[0]) : -1;
    while (RARRAY_LEN(a) > 0 && (n < 0 || n-- > 0))
        for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i));
    return Qnil;
}
/* permutações e combinações (índices) */
static void yield_idx(VALUE a, const long *idx, long r, VALUE out) {
    VALUE t = rb_ary_new_capa(r);
    for (long i = 0; i < r; i++) rb_ary_push(t, RARRAY_AREF(a, idx[i]));
    if (NIL_P(out)) rb_yield(t);
    else rb_ary_push(out, t);
}
static VALUE combo_core(int argc, const VALUE *argv, VALUE a, int kind) {
    /* kind: 0 permutation, 1 combination, 2 repeated_permutation, 3 repeated_combination */
    long n = RARRAY_LEN(a), r;
    if (kind == 0) { rb13_check_arity(argc, 0, 1); r = argc && !NIL_P(argv[0]) ? NUM2LONG(argv[0]) : n; }
    else { rb13_check_arity(argc, 1, 1); r = NUM2LONG(argv[0]); }
    if (!rb_block_given_p()) return rb13_enumeratorize(a, rb13_th->cfp->mid, argc, argv);
    VALUE src = rb_ary_dup(a);
    if (r < 0) return a;
    if (r == 0) { rb_yield(rb_ary_new()); return a; }
    if ((kind == 0 || kind == 1) && r > n) return a;
    if (n == 0) return a;
    long *idx = calloc((size_t)r, sizeof(long));
    char *used = kind == 0 ? calloc((size_t)n, 1) : NULL;
    if (kind == 1) {
        for (long i = 0; i < r; i++) idx[i] = i;
        for (;;) {
            yield_idx(src, idx, r, Qnil);
            long i = r - 1;
            while (i >= 0 && idx[i] == n - r + i) i--;
            if (i < 0) break;
            idx[i]++;
            for (long j = i + 1; j < r; j++) idx[j] = idx[j - 1] + 1;
        }
    } else if (kind == 3) {
        for (;;) {
            yield_idx(src, idx, r, Qnil);
            long i = r - 1;
            while (i >= 0 && idx[i] == n - 1) i--;
            if (i < 0) break;
            idx[i]++;
            for (long j = i + 1; j < r; j++) idx[j] = idx[i];
        }
    } else if (kind == 2) {
        for (;;) {
            yield_idx(src, idx, r, Qnil);
            long i = r - 1;
            while (i >= 0 && idx[i] == n - 1) { idx[i] = 0; i--; }
            if (i < 0) break;
            idx[i]++;
        }
    } else {
        /* permutação: profundidade com marcação */
        long depth = 0;
        idx[0] = -1;
        while (depth >= 0) {
            if (depth < r && idx[depth] >= 0 && idx[depth] < n) used[idx[depth]] = 0;
            long k = idx[depth] + 1;
            while (k < n && used[k]) k++;
            if (k >= n) { idx[depth] = -1; depth--; continue; }
            idx[depth] = k;
            used[k] = 1;
            if (depth == r - 1) {
                yield_idx(src, idx, r, Qnil);
                used[k] = 0;
                continue;
            }
            depth++;
            idx[depth] = -1;
        }
    }
    free(idx);
    free(used);
    return a;
}
static VALUE ary_permutation(int argc, const VALUE *argv, VALUE a) { return combo_core(argc, argv, a, 0); }
static VALUE ary_combination(int argc, const VALUE *argv, VALUE a) { return combo_core(argc, argv, a, 1); }
static VALUE ary_rep_perm(int argc, const VALUE *argv, VALUE a) { return combo_core(argc, argv, a, 2); }
static VALUE ary_rep_comb(int argc, const VALUE *argv, VALUE a) { return combo_core(argc, argv, a, 3); }
static VALUE ary_product(int argc, const VALUE *argv, VALUE a) {
    int n = argc + 1;
    VALUE *arrs = alloca(sizeof(VALUE) * (size_t)n);
    arrs[0] = a;
    for (int i = 0; i < argc; i++) arrs[i + 1] = to_ary(argv[i]);
    for (int i = 0; i < n; i++) if (RARRAY_LEN(arrs[i]) == 0) return rb_block_given_p() ? a : rb_ary_new();
    long *idx = calloc((size_t)n, sizeof(long));
    VALUE out = rb_block_given_p() ? Qnil : rb_ary_new();
    for (;;) {
        VALUE t = rb_ary_new_capa(n);
        for (int i = 0; i < n; i++) rb_ary_push(t, RARRAY_AREF(arrs[i], idx[i]));
        if (NIL_P(out)) rb_yield(t);
        else rb_ary_push(out, t);
        int i = n - 1;
        while (i >= 0 && ++idx[i] >= RARRAY_LEN(arrs[i])) { idx[i] = 0; i--; }
        if (i < 0) break;
    }
    free(idx);
    return NIL_P(out) ? a : out;
}
static VALUE ary_take(VALUE a, VALUE n) {
    long k = NUM2LONG(n);
    if (k < 0) rb_raise(rb_eArgError, "attempt to take negative size");
    return rb_ary_subseq(a, 0, k);
}
static VALUE ary_take_while(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    long i = 0;
    for (; i < RARRAY_LEN(a); i++) if (!RTEST(rb_yield(RARRAY_AREF(a, i)))) break;
    return rb_ary_subseq(a, 0, i);
}
static VALUE ary_drop(VALUE a, VALUE n) {
    long k = NUM2LONG(n);
    if (k < 0) rb_raise(rb_eArgError, "attempt to drop negative size");
    VALUE r = rb_ary_subseq(a, k, RARRAY_LEN(a));
    return NIL_P(r) ? rb_ary_new() : r;
}
static VALUE ary_drop_while(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    long i = 0;
    for (; i < RARRAY_LEN(a); i++) if (!RTEST(rb_yield(RARRAY_AREF(a, i)))) break;
    return rb_ary_subseq(a, i, RARRAY_LEN(a));
}
static VALUE bsearch_core(VALUE a, int want_index) {
    RETURN_ENUMERATOR(a, 0, NULL);
    long lo = 0, hi = RARRAY_LEN(a), found = -1;
    while (lo < hi) {
        long mid = lo + (hi - lo) / 2;
        VALUE v = RARRAY_AREF(a, mid), r = rb_yield(v);
        if (r == Qtrue) { found = mid; hi = mid; }
        else if (r == Qfalse || NIL_P(r)) lo = mid + 1;
        else if (INTEGER_P(r) || FLOAT_P(r)) {
            int c = rb_cmpint(rb_funcall(r, rb13_id_cmp, 1, INT2FIX(0)), r, INT2FIX(0));
            if (c == 0) return want_index ? LONG2NUM(mid) : v;
            if (c < 0) hi = mid;
            else lo = mid + 1;
        } else {
            rb_raise(rb_eTypeError, "wrong argument type %s (must be numeric, true, false or nil)", rb_obj_classname(r));
        }
    }
    if (found < 0) return Qnil;
    return want_index ? LONG2NUM(found) : RARRAY_AREF(a, found);
}
static VALUE ary_bsearch(VALUE a) { return bsearch_core(a, 0); }
static VALUE ary_bsearch_index(VALUE a) { return bsearch_core(a, 1); }
static VALUE ary_any(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (argc ? RTEST(rb_funcall(argv[0], rb13_id_eqq, 1, e)) : rb_block_given_p() ? RTEST(rb_yield(e)) : RTEST(e)) return Qtrue;
    }
    return Qfalse;
}
static VALUE ary_all(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (!(argc ? RTEST(rb_funcall(argv[0], rb13_id_eqq, 1, e)) : rb_block_given_p() ? RTEST(rb_yield(e)) : RTEST(e))) return Qfalse;
    }
    return Qtrue;
}
static VALUE ary_none(int argc, const VALUE *argv, VALUE a) { return RB_BOOL(!RTEST(ary_any(argc, argv, a))); }
static VALUE ary_one(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    long n = 0;
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (argc ? RTEST(rb_funcall(argv[0], rb13_id_eqq, 1, e)) : rb_block_given_p() ? RTEST(rb_yield(e)) : RTEST(e))
            if (++n > 1) return Qfalse;
    }
    return RB_BOOL(n == 1);
}
static VALUE ary_minmax_core(int argc, const VALUE *argv, VALUE a, int want_max) {
    rb13_check_arity(argc, 0, 1);
    if (argc && !NIL_P(argv[0])) {
        VALUE s = rb_funcall_passing_block(a, rb_intern("sort"), 0, NULL);
        long n = NUM2LONG(argv[0]);
        if (n < 0) rb_raise(rb_eArgError, "negative size (%ld)", n);
        if (want_max) s = rb_ary_reverse(s);
        return rb_ary_subseq(s, 0, n);
    }
    VALUE best = Qundef;
    rb13_block_t *blk = rb13_cur_block();
    sortctx c = {blk, a};
    for (long i = 0; i < RARRAY_LEN(a); i++) {
        VALUE e = RARRAY_AREF(a, i);
        if (best == Qundef) { best = e; continue; }
        int r = sort_cmp(&c, e, best);
        if (want_max ? r > 0 : r < 0) best = e;
    }
    return best == Qundef ? Qnil : best;
}
static VALUE ary_max(int argc, const VALUE *argv, VALUE a) { return ary_minmax_core(argc, argv, a, 1); }
static VALUE ary_min(int argc, const VALUE *argv, VALUE a) { return ary_minmax_core(argc, argv, a, 0); }
static VALUE ary_minmax(VALUE a) { return rb_assoc_new(ary_minmax_core(0, NULL, a, 0), ary_minmax_core(0, NULL, a, 1)); }
static VALUE ary_sum(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    VALUE v = argc ? argv[0] : INT2FIX(0);
    int blk = rb_block_given_p();
    long i = 0;
    VALUE e = Qnil;
    for (; i < RARRAY_LEN(a); i++) {
        e = RARRAY_AREF(a, i);
        if (blk) e = rb_yield(e);
        if (INTEGER_P(v) && INTEGER_P(e)) { v = rb13_int_plus(v, e); continue; }
        if ((FLOAT_P(v) || INTEGER_P(v)) && FLOAT_P(e)) goto float_sum;
        v = rb_funcall(v, '+', 1, e);
    }
    return v;
float_sum: {
        /* soma de Float com a compensação de Kahan-Babuska, como o Ruby */
        double f = rb_num2dbl(v), c = 0.0;
        for (;;) {
            double x = rb_num2dbl(e), t = f + x;
            if (fabs(f) >= fabs(x)) c += (f - t) + x;
            else c += (x - t) + f;
            f = t;
            if (++i >= RARRAY_LEN(a)) break;
            e = RARRAY_AREF(a, i);
            if (blk) e = rb_yield(e);
            if (!FLOAT_P(e) && !INTEGER_P(e)) {
                v = rb_funcall(DBL2NUM(f + c), '+', 1, e);
                for (i++; i < RARRAY_LEN(a); i++) {
                    e = RARRAY_AREF(a, i);
                    if (blk) e = rb_yield(e);
                    v = rb_funcall(v, '+', 1, e);
                }
                return v;
            }
        }
        return DBL2NUM(f + c);
    }
}
static VALUE ary_frozen_q(VALUE a) { return ary_frozen_m(a); }
static VALUE ary_assoc_m(VALUE a, VALUE k) { return rb_ary_assoc(a, k); }
static VALUE ary_rassoc_m(VALUE a, VALUE k) { return rb_ary_rassoc(a, k); }
static VALUE ary_cmp_m(VALUE a, VALUE b) { return rb_ary_cmp(a, b); }
static VALUE ary_sort_by_m(VALUE a);

/* ------------------------------------------------------------------ pack / unpack */
static void pack_int(VALUE out, unsigned long long v, int bytes, int big) {
    char b[8];
    for (int i = 0; i < bytes; i++) b[big ? bytes - 1 - i : i] = (char)(v >> (8 * i));
    rb_str_cat(out, b, bytes);
}
static const char b64tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void encode_b64(VALUE out, const unsigned char *p, long n, long linelen) {
    long col = 0;
    for (long i = 0; i < n; i += 3) {
        unsigned v = (unsigned)p[i] << 16 | (i + 1 < n ? (unsigned)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        char q[4] = {b64tab[(v >> 18) & 63], b64tab[(v >> 12) & 63], i + 1 < n ? b64tab[(v >> 6) & 63] : '=', i + 2 < n ? b64tab[v & 63] : '='};
        rb_str_cat(out, q, 4);
        col += 4;
        if (linelen > 0 && col >= linelen) { rb_str_cat(out, "\n", 1); col = 0; }
    }
    if (linelen > 0 && col > 0) rb_str_cat(out, "\n", 1);
}
static VALUE pack_m(VALUE a, VALUE fmt) {
    fmt = rb_str_to_str(fmt);
    VALUE out = rb_str_new(NULL, 0);
    const char *p = RSTRING_PTR(fmt), *e = RSTRING_END(fmt);
    long idx = 0;
    int utf8 = 0;
#define NEXT_ITEM() (idx < RARRAY_LEN(a) ? RARRAY_AREF(a, idx++) : (rb_raise(rb_eArgError, "too few arguments"), Qnil))
    while (p < e) {
        char t = *p++;
        if (t == ' ' || t == '\t' || t == '\n') continue;
        if (t == '#') { while (p < e && *p != '\n') p++; continue; }
        int big = 0, mod_native = 0;
        while (p < e && (*p == '_' || *p == '!' || *p == '<' || *p == '>')) {
            if (*p == '>') big = 1;
            if (*p == '_' || *p == '!') mod_native = 1;
            p++;
        }
        long cnt = 1;
        int star = 0, given = 0;
        if (p < e && *p == '*') { star = 1; p++; }
        else if (p < e && *p >= '0' && *p <= '9') { cnt = strtol(p, (char **)&p, 10); given = 1; }
        switch (t) {
        case 'a': case 'A': case 'Z': {
            VALUE s = rb_str_to_str(NEXT_ITEM());
            long n = RSTRING_LEN(s);
            long w = star ? n + (t == 'Z') : given ? cnt : 1;
            if (n > w) n = w;
            rb_str_cat(out, RSTRING_PTR(s), n);
            for (long k = n; k < w; k++) rb_str_cat(out, t == 'A' ? " " : "", 1);
            break;
        }
        case 'B': case 'b': {
            VALUE s = rb_str_to_str(NEXT_ITEM());
            long n = RSTRING_LEN(s);
            if (star || !given) cnt = star ? n : 1;
            if (cnt > n) cnt = n;
            unsigned char byte = 0;
            int bits = 0;
            for (long k = 0; k < cnt; k++) {
                int bit = RSTRING_PTR(s)[k] & 1;
                if (t == 'B') byte |= (unsigned char)(bit << (7 - bits));
                else byte |= (unsigned char)(bit << bits);
                if (++bits == 8) { rb_str_cat(out, (char *)&byte, 1); byte = 0; bits = 0; }
            }
            if (bits) rb_str_cat(out, (char *)&byte, 1);
            break;
        }
        case 'H': case 'h': {
            VALUE s = rb_str_to_str(NEXT_ITEM());
            long n = RSTRING_LEN(s);
            if (star || !given) cnt = star ? n : 1;
            if (cnt > n) cnt = n;
            unsigned char byte = 0;
            for (long k = 0; k < cnt; k++) {
                char c = RSTRING_PTR(s)[k];
                int v = c >= '0' && c <= '9' ? c - '0' : ((c | 32) - 'a' + 10) & 15;
                if (t == 'H') byte |= (unsigned char)(k & 1 ? v : v << 4);
                else byte |= (unsigned char)(k & 1 ? v << 4 : v);
                if (k & 1) { rb_str_cat(out, (char *)&byte, 1); byte = 0; }
            }
            if (cnt & 1) rb_str_cat(out, (char *)&byte, 1);
            break;
        }
        case 'C': case 'c': case 'S': case 's': case 'L': case 'l': case 'Q': case 'q': case 'J': case 'j':
        case 'N': case 'n': case 'V': case 'v': case 'I': case 'i': {
            int bytes = (t == 'C' || t == 'c') ? 1 : (t == 'S' || t == 's' || t == 'n' || t == 'v') ? 2 :
                        (t == 'L' || t == 'l') ? (mod_native ? 8 : 4) : (t == 'N' || t == 'V' || t == 'I' || t == 'i') ? 4 : 8;
            int be = t == 'N' || t == 'n' ? 1 : t == 'V' || t == 'v' ? 0 : big;
            if (star) cnt = RARRAY_LEN(a) - idx;
            for (long k = 0; k < cnt; k++) {
                VALUE v = NEXT_ITEM();
                unsigned long long x;
                VALUE iv = rb_to_int(v);
                if (FIXNUM_P(iv)) x = (unsigned long long)FIX2LONG(iv);
                else {
                    VALUE m = rb_funcall(iv, '&', 1, rb_ull2inum(0xffffffffffffffffULL));
                    if (FIXNUM_P(m)) x = (unsigned long long)FIX2LONG(m);
                    else {
                        x = 0;
                        for (long b = 0; b < RBIGNUM(m)->len && b < 2; b++) x |= (unsigned long long)RBIGNUM(m)->d[b] << (32 * b);
                    }
                }
                pack_int(out, x, bytes, be);
            }
            break;
        }
        case 'U': {
            if (star) cnt = RARRAY_LEN(a) - idx;
            if (RSTRING_LEN(out) == 0) utf8 = 1;
            for (long k = 0; k < cnt; k++) {
                long c = NUM2LONG(NEXT_ITEM());
                if (c < 0) rb_raise(rb_eRangeError, "pack(U): value out of range");
                char b[8];
                int n = rb_uv_to_utf8(b, (unsigned long)c);
                rb_str_cat(out, b, n);
            }
            break;
        }
        case 'w': {
            if (star) cnt = RARRAY_LEN(a) - idx;
            for (long k = 0; k < cnt; k++) {
                unsigned long long v = (unsigned long long)NUM2LONG(NEXT_ITEM());
                char b[12];
                int n = 0;
                b[11 - n++] = (char)(v & 0x7f);
                while (v >>= 7) b[11 - n++] = (char)(0x80 | (v & 0x7f));
                rb_str_cat(out, b + 12 - n, n);
            }
            break;
        }
        case 'e': case 'E': case 'f': case 'F': case 'd': case 'D': case 'g': case 'G': {
            if (star) cnt = RARRAY_LEN(a) - idx;
            for (long k = 0; k < cnt; k++) {
                double d = rb_num2dbl(rb_Float(NEXT_ITEM()));
                int dbl = t == 'E' || t == 'd' || t == 'D' || t == 'G';
                int be = t == 'g' || t == 'G';
                if (dbl) { unsigned long long u; memcpy(&u, &d, 8); pack_int(out, u, 8, be); }
                else { float f = (float)d; unsigned u; memcpy(&u, &f, 4); pack_int(out, u, 4, be); }
            }
            break;
        }
        case 'm': {
            VALUE s = rb_str_to_str(NEXT_ITEM());
            long ll = given ? (cnt / 3) * 4 : 60;
            if (given && cnt == 0) ll = 0;
            if (given && cnt > 0 && ll == 0) ll = 4;
            encode_b64(out, (const unsigned char *)RSTRING_PTR(s), RSTRING_LEN(s), ll);
            break;
        }
        case 'M': {
            VALUE s = rb_obj_as_string(NEXT_ITEM());
            long col = 0;
            for (long k = 0; k < RSTRING_LEN(s); k++) {
                unsigned char c = (unsigned char)RSTRING_PTR(s)[k];
                char b[4];
                if ((c > 126) || (c < 32 && c != '\n' && c != '\t') || c == '=') { snprintf(b, sizeof b, "=%02X", c); rb_str_cat(out, b, 3); col += 3; }
                else if (c == '\n') { rb_str_cat(out, "\n", 1); col = 0; continue; }
                else { rb_str_cat(out, (char *)&c, 1); col++; }
                if (col > 72) { rb_str_cat(out, "=\n", 2); col = 0; }
            }
            if (col > 0) rb_str_cat(out, "=\n", 2);
            break;
        }
        case 'u': {
            VALUE s = rb_str_to_str(NEXT_ITEM());
            const unsigned char *q = (const unsigned char *)RSTRING_PTR(s);
            long n = RSTRING_LEN(s);
            for (long off = 0; off < n; off += 45) {
                long l = n - off > 45 ? 45 : n - off;
                char c = (char)(32 + l);
                rb_str_cat(out, &c, 1);
                for (long i = 0; i < l; i += 3) {
                    unsigned v = (unsigned)q[off + i] << 16 | (i + 1 < l ? (unsigned)q[off + i + 1] << 8 : 0) | (i + 2 < l ? q[off + i + 2] : 0);
                    char o[4];
                    for (int j = 0; j < 4; j++) { int x = (v >> (18 - 6 * j)) & 63; o[j] = (char)(x ? x + 32 : '`'); }
                    rb_str_cat(out, o, 4);
                }
                rb_str_cat(out, "\n", 1);
            }
            break;
        }
        case 'x':
            if (star) cnt = 0;
            for (long k = 0; k < cnt; k++) rb_str_cat(out, "", 1);
            break;
        case 'X':
            if (star) cnt = 0;
            if (cnt > RSTRING_LEN(out)) rb_raise(rb_eArgError, "X outside of string");
            rb_str_set_len(out, RSTRING_LEN(out) - cnt);
            break;
        case '@':
            if (star) cnt = RSTRING_LEN(out);
            if (cnt > RSTRING_LEN(out)) { long k = cnt - RSTRING_LEN(out); while (k--) rb_str_cat(out, "", 1); }
            else rb_str_set_len(out, cnt);
            break;
        case '%':
            rb_raise(rb_eArgError, "%% is not supported");
        default:
            rb_warning("unknown pack directive '%c'", t);
            break;
        }
    }
#undef NEXT_ITEM
    if (utf8) rb13_enc_set_idx(out, ENCI_UTF8);
    return out;
}
static VALUE ary_pack(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, 2);
    VALUE r = pack_m(a, argv[0]);
    if (argc == 2 && HASH_P(argv[1])) {
        VALUE buf = rb_hash_lookup2(argv[1], ID2SYM(rb_intern("buffer")), Qnil);
        if (!NIL_P(buf)) { rb_str_buf_append(buf, r); return buf; }
    }
    return r;
}
static int b64val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}
VALUE rb13_str_unpack(VALUE s, VALUE fmt, int single) {
    fmt = rb_str_to_str(fmt);
    VALUE res = rb_ary_new();
    const unsigned char *src = (const unsigned char *)RSTRING_PTR(s), *se = src + RSTRING_LEN(s), *sp = src;
    const char *p = RSTRING_PTR(fmt), *e = RSTRING_END(fmt);
    while (p < e) {
        char t = *p++;
        if (t == ' ' || t == '\t' || t == '\n') continue;
        if (t == '#') { while (p < e && *p != '\n') p++; continue; }
        int big = 0, mod_native = 0;
        while (p < e && (*p == '_' || *p == '!' || *p == '<' || *p == '>')) {
            if (*p == '>') big = 1;
            if (*p == '_' || *p == '!') mod_native = 1;
            p++;
        }
        long cnt = 1;
        int star = 0, given = 0;
        if (p < e && *p == '*') { star = 1; p++; }
        else if (p < e && *p >= '0' && *p <= '9') { cnt = strtol(p, (char **)&p, 10); given = 1; }
        long avail = se - sp;
        switch (t) {
        case 'a': case 'A': case 'Z': {
            long n = star ? avail : (cnt > avail ? avail : cnt);
            long used = n;
            if (t == 'Z') {
                long z = 0;
                while (z < n && sp[z]) z++;
                if (z < n) used = star ? z + 1 : n;
                n = z;
            } else if (t == 'A') {
                while (n > 0 && (sp[n - 1] == ' ' || sp[n - 1] == 0)) n--;
            }
            VALUE v = rb_str_new((const char *)sp, n);
            if (t != 'a' || 1) rb13_enc_set_idx(v, ENCI_ASCII8BIT);
            rb_ary_push(res, v);
            sp += used;
            break;
        }
        case 'B': case 'b': {
            long n = star || !given ? (star ? avail * 8 : 1) : cnt;
            if (n > avail * 8) n = avail * 8;
            VALUE v = rb_usascii_str_new(NULL, n);
            for (long k = 0; k < n; k++) {
                unsigned char byte = sp[k / 8];
                int bit = t == 'B' ? (byte >> (7 - k % 8)) & 1 : (byte >> (k % 8)) & 1;
                RSTRING_PTR(v)[k] = (char)('0' + bit);
            }
            sp += (n + 7) / 8;
            rb_ary_push(res, v);
            break;
        }
        case 'H': case 'h': {
            long n = star || !given ? (star ? avail * 2 : 1) : cnt;
            if (n > avail * 2) n = avail * 2;
            VALUE v = rb_usascii_str_new(NULL, n);
            static const char hx[] = "0123456789abcdef";
            for (long k = 0; k < n; k++) {
                unsigned char byte = sp[k / 2];
                int nib = t == 'H' ? (k & 1 ? byte & 15 : byte >> 4) : (k & 1 ? byte >> 4 : byte & 15);
                RSTRING_PTR(v)[k] = hx[nib];
            }
            sp += (n + 1) / 2;
            rb_ary_push(res, v);
            break;
        }
        case 'C': case 'c': case 'S': case 's': case 'L': case 'l': case 'Q': case 'q': case 'J': case 'j':
        case 'N': case 'n': case 'V': case 'v': case 'I': case 'i': {
            int bytes = (t == 'C' || t == 'c') ? 1 : (t == 'S' || t == 's' || t == 'n' || t == 'v') ? 2 :
                        (t == 'L' || t == 'l') ? (mod_native ? 8 : 4) : (t == 'N' || t == 'V' || t == 'I' || t == 'i') ? 4 : 8;
            int be = t == 'N' || t == 'n' ? 1 : t == 'V' || t == 'v' ? 0 : big;
            int sgn = t == 'c' || t == 's' || t == 'l' || t == 'q' || t == 'j' || t == 'i';
            if (star) cnt = avail / bytes;
            for (long k = 0; k < cnt; k++) {
                if (se - sp < bytes) { if (!star) rb_ary_push(res, Qnil); sp = se; continue; }
                unsigned long long x = 0;
                for (int b = 0; b < bytes; b++) x |= (unsigned long long)sp[be ? bytes - 1 - b : b] << (8 * b);
                sp += bytes;
                if (sgn && bytes < 8 && (x >> (8 * bytes - 1)) & 1) x |= ~0ULL << (8 * bytes);
                rb_ary_push(res, sgn ? rb_ll2inum((long long)x) : rb_ull2inum(x));
            }
            break;
        }
        case 'U': {
            if (star) cnt = 0x7fffffff;
            for (long k = 0; k < cnt && sp < se; k++) {
                int n;
                unsigned c = rb13_utf8_decode(sp, se, &n);
                if (n <= 0) rb_raise(rb_eArgError, "malformed UTF-8 character");
                rb_ary_push(res, UINT2NUM(c));
                sp += n;
            }
            break;
        }
        case 'w': {
            if (star) cnt = 0x7fffffff;
            for (long k = 0; k < cnt && sp < se; k++) {
                unsigned long long v = 0;
                while (sp < se) { unsigned char c = *sp++; v = (v << 7) | (c & 0x7f); if (!(c & 0x80)) break; }
                rb_ary_push(res, rb_ull2inum(v));
            }
            break;
        }
        case 'e': case 'E': case 'f': case 'F': case 'd': case 'D': case 'g': case 'G': {
            int dbl = t == 'E' || t == 'd' || t == 'D' || t == 'G';
            int be = t == 'g' || t == 'G';
            int bytes = dbl ? 8 : 4;
            if (star) cnt = avail / bytes;
            for (long k = 0; k < cnt; k++) {
                if (se - sp < bytes) { if (!star) rb_ary_push(res, Qnil); continue; }
                unsigned long long x = 0;
                for (int b = 0; b < bytes; b++) x |= (unsigned long long)sp[be ? bytes - 1 - b : b] << (8 * b);
                sp += bytes;
                double d;
                if (dbl) memcpy(&d, &x, 8);
                else { unsigned u = (unsigned)x; float f; memcpy(&f, &u, 4); d = f; }
                rb_ary_push(res, DBL2NUM(d));
            }
            break;
        }
        case 'm': {
            VALUE v = rb_str_new(NULL, 0);
            unsigned acc = 0;
            int bits = 0;
            int strict = given && cnt == 0;
            while (sp < se) {
                int c = *sp++;
                if (c == '=') { while (sp < se && *sp == '=') sp++; break; }
                int d = b64val(c);
                if (d < 0) { if (strict) rb_raise(rb_eArgError, "invalid base64"); continue; }
                acc = (acc << 6) | (unsigned)d;
                bits += 6;
                if (bits >= 8) { bits -= 8; char ch = (char)(acc >> bits); rb_str_cat(v, &ch, 1); }
            }
            rb_ary_push(res, v);
            break;
        }
        case 'M': {
            VALUE v = rb_str_new(NULL, 0);
            while (sp < se) {
                if (*sp == '=') {
                    if (sp + 1 < se && sp[1] == '\n') { sp += 2; continue; }
                    if (sp + 2 < se + 0 && sp + 2 <= se) {
                        size_t rl;
                        char hx[3] = {(char)sp[1], (char)sp[2], 0};
                        unsigned long x = ruby_scan_hex(hx, 2, &rl);
                        if (rl == 2) { char ch = (char)x; rb_str_cat(v, &ch, 1); sp += 3; continue; }
                    }
                }
                rb_str_cat(v, (const char *)sp, 1);
                sp++;
            }
            rb_ary_push(res, v);
            break;
        }
        case 'u': {
            VALUE v = rb_str_new(NULL, 0);
            while (sp < se) {
                int len = (*sp++ - 32) & 63;
                if (len == 0) { while (sp < se && *sp != '\n') sp++; if (sp < se) sp++; continue; }
                int got = 0;
                while (got < len && sp + 3 < se + 1) {
                    unsigned v4 = 0;
                    for (int j = 0; j < 4; j++) { int c = sp < se ? *sp++ : ' '; v4 = (v4 << 6) | ((unsigned)(c - 32) & 63); }
                    char o[3] = {(char)(v4 >> 16), (char)(v4 >> 8), (char)v4};
                    int take = len - got < 3 ? len - got : 3;
                    rb_str_cat(v, o, take);
                    got += take;
                }
                while (sp < se && *sp != '\n') sp++;
                if (sp < se) sp++;
            }
            rb_ary_push(res, v);
            break;
        }
        case 'x':
            if (star) cnt = 0;
            if (cnt > avail) rb_raise(rb_eArgError, "x outside of string");
            sp += cnt;
            break;
        case 'X':
            if (star) cnt = 0;
            if (cnt > sp - src) rb_raise(rb_eArgError, "X outside of string");
            sp -= cnt;
            break;
        case '@':
            if (star) cnt = 0;
            if (cnt > se - src) rb_raise(rb_eArgError, "@ outside of string");
            sp = src + cnt;
            break;
        default:
            rb_warning("unknown unpack directive '%c'", t);
            break;
        }
        if (single && RARRAY_LEN(res) > 0) return RARRAY_AREF(res, 0);
    }
    if (single) return Qnil;
    if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(res); i++) rb_yield(RARRAY_AREF(res, i)); return Qnil; }
    return res;
}
static VALUE str_unpack(VALUE s, VALUE fmt) { return rb13_str_unpack(s, fmt, 0); }
static VALUE str_unpack1(VALUE s, VALUE fmt) { return rb13_str_unpack(s, fmt, 1); }

static VALUE ary_sort_by_m(VALUE a) { return rb_funcall_passing_block(a, rb_intern("sort_by"), 0, NULL); }

void rb13_init_array(void) {
    VALUE A = rb_cArray = rb_define_class("Array", rb_cObject);
    rb_include_module(A, rb13_enumerable_module());
    rb_define_alloc_func(A, ary_alloc_m);
    rb_define_singleton_method(A, "[]", (VALUE(*)())ary_s_create, -1);
    rb_define_singleton_method(A, "try_convert", (VALUE(*)())ary_s_try_convert, 1);
    rb_define_private_method(A, "initialize", (VALUE(*)())ary_initialize, -1);
    rb_define_method(A, "initialize_copy", (VALUE(*)())ary_init_copy, 1);
    rb_define_method(A, "inspect", (VALUE(*)())ary_inspect, 0);
    rb_define_method(A, "to_s", (VALUE(*)())ary_inspect, 0);
    rb_define_method(A, "to_a", (VALUE(*)())ary_to_a, 0);
    rb_define_method(A, "to_h", (VALUE(*)())ary_to_h, 0);
    rb_define_method(A, "to_ary", (VALUE(*)())ary_to_ary_m, 0);
    rb_define_method(A, "frozen?", (VALUE(*)())ary_frozen_q, 0);
    rb_define_method(A, "==", (VALUE(*)())ary_eq, 1);
    rb_define_method(A, "eql?", (VALUE(*)())ary_eql, 1);
    rb_define_method(A, "hash", (VALUE(*)())ary_hash, 0);
    rb_define_method(A, "<=>", (VALUE(*)())ary_cmp_m, 1);
    rb_define_method(A, "[]", (VALUE(*)())ary_aref_m, -1);
    rb_define_method(A, "slice", (VALUE(*)())ary_aref_m, -1);
    rb_define_method(A, "[]=", (VALUE(*)())ary_aset, -1);
    rb_define_method(A, "at", (VALUE(*)())ary_at, 1);
    rb_define_method(A, "dig", (VALUE(*)())ary_dig, -1);
    rb_define_method(A, "fetch", (VALUE(*)())ary_fetch, -1);
    rb_define_method(A, "first", (VALUE(*)())ary_first, -1);
    rb_define_method(A, "last", (VALUE(*)())ary_last, -1);
    rb_define_method(A, "concat", (VALUE(*)())ary_concat_m, -1);
    rb_define_method(A, "<<", (VALUE(*)())rb_ary_push, 1);
    rb_define_method(A, "push", (VALUE(*)())ary_push_m, -1);
    rb_define_method(A, "append", (VALUE(*)())ary_push_m, -1);
    rb_define_method(A, "pop", (VALUE(*)())ary_pop_m, -1);
    rb_define_method(A, "shift", (VALUE(*)())ary_shift_m, -1);
    rb_define_method(A, "unshift", (VALUE(*)())ary_unshift_m, -1);
    rb_define_method(A, "prepend", (VALUE(*)())ary_unshift_m, -1);
    rb_define_method(A, "insert", (VALUE(*)())ary_insert, -1);
    rb_define_method(A, "each", (VALUE(*)())rb_ary_each, 0);
    rb_define_method(A, "each_index", (VALUE(*)())ary_each_index, 0);
    rb_define_method(A, "reverse_each", (VALUE(*)())ary_reverse_each, 0);
    rb_define_method(A, "length", (VALUE(*)())ary_length, 0);
    rb_define_method(A, "size", (VALUE(*)())ary_length, 0);
    rb_define_method(A, "empty?", (VALUE(*)())ary_empty, 0);
    rb_define_method(A, "find_index", (VALUE(*)())ary_index, -1);
    rb_define_method(A, "index", (VALUE(*)())ary_index, -1);
    rb_define_method(A, "rindex", (VALUE(*)())ary_rindex, -1);
    rb_define_method(A, "join", (VALUE(*)())ary_join_m, -1);
    rb_define_method(A, "reverse", (VALUE(*)())ary_reverse_m, 0);
    rb_define_method(A, "reverse!", (VALUE(*)())ary_reverse_bang, 0);
    rb_define_method(A, "rotate", (VALUE(*)())ary_rotate_m, -1);
    rb_define_method(A, "rotate!", (VALUE(*)())ary_rotate_bang, -1);
    rb_define_method(A, "sort", (VALUE(*)())ary_sort_m, 0);
    rb_define_method(A, "sort!", (VALUE(*)())ary_sort_bang_m, 0);
    rb_define_method(A, "sort_by!", (VALUE(*)())ary_sort_by_bang, 0);
    rb_define_method(A, "collect", (VALUE(*)())ary_collect, 0);
    rb_define_method(A, "map", (VALUE(*)())ary_collect, 0);
    rb_define_method(A, "collect!", (VALUE(*)())ary_collect_bang, 0);
    rb_define_method(A, "map!", (VALUE(*)())ary_collect_bang, 0);
    rb_define_method(A, "select", (VALUE(*)())ary_select, 0);
    rb_define_method(A, "filter", (VALUE(*)())ary_select, 0);
    rb_define_method(A, "select!", (VALUE(*)())ary_select_bang, 0);
    rb_define_method(A, "filter!", (VALUE(*)())ary_select_bang, 0);
    rb_define_method(A, "keep_if", (VALUE(*)())ary_keep_if, 0);
    rb_define_method(A, "reject", (VALUE(*)())ary_reject, 0);
    rb_define_method(A, "reject!", (VALUE(*)())ary_reject_bang, 0);
    rb_define_method(A, "delete_if", (VALUE(*)())ary_delete_if, 0);
    rb_define_method(A, "values_at", (VALUE(*)())ary_values_at, -1);
    rb_define_method(A, "delete", (VALUE(*)())ary_delete_m, 1);
    rb_define_method(A, "delete_at", (VALUE(*)())ary_delete_at_m, 1);
    rb_define_method(A, "slice!", (VALUE(*)())ary_slice_bang, -1);
    rb_define_method(A, "zip", (VALUE(*)())ary_zip, -1);
    rb_define_method(A, "transpose", (VALUE(*)())ary_transpose, 0);
    rb_define_method(A, "replace", (VALUE(*)())ary_replace_m, 1);
    rb_define_method(A, "clear", (VALUE(*)())ary_clear_m, 0);
    rb_define_method(A, "fill", (VALUE(*)())ary_fill, -1);
    rb_define_method(A, "include?", (VALUE(*)())ary_includes_m, 1);
    rb_define_method(A, "+", (VALUE(*)())rb_ary_plus, 1);
    rb_define_method(A, "*", (VALUE(*)())ary_times, 1);
    rb_define_method(A, "-", (VALUE(*)())ary_diff, 1);
    rb_define_method(A, "difference", (VALUE(*)())ary_difference, -1);
    rb_define_method(A, "&", (VALUE(*)())ary_and, 1);
    rb_define_method(A, "|", (VALUE(*)())ary_or, 1);
    rb_define_method(A, "union", (VALUE(*)())ary_union, -1);
    rb_define_method(A, "uniq", (VALUE(*)())ary_uniq, 0);
    rb_define_method(A, "uniq!", (VALUE(*)())ary_uniq_bang, 0);
    rb_define_method(A, "compact", (VALUE(*)())ary_compact, 0);
    rb_define_method(A, "compact!", (VALUE(*)())ary_compact_bang, 0);
    rb_define_method(A, "flatten", (VALUE(*)())ary_flatten, -1);
    rb_define_method(A, "flatten!", (VALUE(*)())ary_flatten_bang, -1);
    rb_define_method(A, "count", (VALUE(*)())ary_count, -1);
    rb_define_method(A, "shuffle", (VALUE(*)())ary_shuffle, -1);
    rb_define_method(A, "shuffle!", (VALUE(*)())ary_shuffle_bang, -1);
    rb_define_method(A, "sample", (VALUE(*)())ary_sample, -1);
    rb_define_method(A, "cycle", (VALUE(*)())ary_cycle, -1);
    rb_define_method(A, "permutation", (VALUE(*)())ary_permutation, -1);
    rb_define_method(A, "combination", (VALUE(*)())ary_combination, -1);
    rb_define_method(A, "repeated_permutation", (VALUE(*)())ary_rep_perm, -1);
    rb_define_method(A, "repeated_combination", (VALUE(*)())ary_rep_comb, -1);
    rb_define_method(A, "product", (VALUE(*)())ary_product, -1);
    rb_define_method(A, "take", (VALUE(*)())ary_take, 1);
    rb_define_method(A, "take_while", (VALUE(*)())ary_take_while, 0);
    rb_define_method(A, "drop", (VALUE(*)())ary_drop, 1);
    rb_define_method(A, "drop_while", (VALUE(*)())ary_drop_while, 0);
    rb_define_method(A, "bsearch", (VALUE(*)())ary_bsearch, 0);
    rb_define_method(A, "bsearch_index", (VALUE(*)())ary_bsearch_index, 0);
    rb_define_method(A, "any?", (VALUE(*)())ary_any, -1);
    rb_define_method(A, "all?", (VALUE(*)())ary_all, -1);
    rb_define_method(A, "none?", (VALUE(*)())ary_none, -1);
    rb_define_method(A, "one?", (VALUE(*)())ary_one, -1);
    rb_define_method(A, "max", (VALUE(*)())ary_max, -1);
    rb_define_method(A, "min", (VALUE(*)())ary_min, -1);
    rb_define_method(A, "minmax", (VALUE(*)())ary_minmax, 0);
    rb_define_method(A, "sum", (VALUE(*)())ary_sum, -1);
    rb_define_method(A, "assoc", (VALUE(*)())ary_assoc_m, 1);
    rb_define_method(A, "rassoc", (VALUE(*)())ary_rassoc_m, 1);
    rb_define_method(A, "pack", (VALUE(*)())ary_pack, -1);
    (void)ary_sort_by_m;
    rb_define_method(rb_cString, "unpack", (VALUE(*)())str_unpack, 1);
    rb_define_method(rb_cString, "unpack1", (VALUE(*)())str_unpack1, 1);
}
