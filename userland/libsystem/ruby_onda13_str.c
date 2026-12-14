/*
 * mOS libSystem — Ruby.framework (onda 13): String, Symbol e formatação. A representação é a do ABI 2.6 (RString
 * embutida até 23 bytes, codificação nos bits do flags, coderange em cache), o buffer é sempre próprio (as funções
 * *_static e *_shared copiam). Formatação: rb_sprintf/rb_vsprintf com o %PRIsVALUE ("%li\v" do Ruby), e o
 * Kernel#format completo (flags, largura, precisão, %<nome>/%{nome}, b/B/o/x/X com Bignum e negativos "..f").
 */
#include "ruby_onda13.h"

VALUE rb_cString, rb_cSymbol;
VALUE rb_fs, rb_output_fs, rb_rs, rb_default_rs, rb_output_rs;
#define STR_TMPLOCK FL_USER(7)
#define STR_EMBED_P(s) (!(RBASIC(s)->flags & RSTRING_NOEMBED))

/* ------------------------------------------------------------------ alocação */
static VALUE str_alloc_enc(VALUE klass, int enc) {
    VALUE s = rb13_newobj(klass, T_STRING | ((VALUE)enc << ENC_SHIFT));
    RSTRING(s)->as.ary[0] = 0;
    return s;
}
static void str_set_len_raw(VALUE s, long n) {
    if (STR_EMBED_P(s)) {
        RBASIC(s)->flags = (RBASIC(s)->flags & ~RSTRING_EMBED_LEN_MASK) | ((VALUE)n << RSTRING_EMBED_LEN_SHIFT);
        RSTRING(s)->as.ary[n] = 0;
    } else {
        RSTRING(s)->as.heap.len = n;
        RSTRING(s)->as.heap.ptr[n] = 0;
    }
}
static long str_capa(VALUE s) { return STR_EMBED_P(s) ? RSTRING_EMBED_LEN_MAX : RSTRING(s)->as.heap.aux.capa; }
static void str_reserve(VALUE s, long capa) {
    if (capa <= str_capa(s)) return;
    long len = RSTRING_LEN(s);
    if (STR_EMBED_P(s)) {
        char *p = malloc((size_t)capa + 1);
        memcpy(p, RSTRING(s)->as.ary, (size_t)len);
        p[len] = 0;
        RBASIC(s)->flags = (RBASIC(s)->flags & ~RSTRING_EMBED_LEN_MASK) | RSTRING_NOEMBED;
        RSTRING(s)->as.heap.ptr = p;
        RSTRING(s)->as.heap.len = len;
        RSTRING(s)->as.heap.aux.capa = capa;
    } else {
        RSTRING(s)->as.heap.ptr = realloc(RSTRING(s)->as.heap.ptr, (size_t)capa + 1);
        RSTRING(s)->as.heap.aux.capa = capa;
    }
}
static VALUE str_new_enc_klass(VALUE klass, const char *p, long n, int enc) {
    if (n < 0) rb_raise(rb_eArgError, "negative string size (or size too big)");
    VALUE s = str_alloc_enc(klass, enc);
    if (n > RSTRING_EMBED_LEN_MAX) str_reserve(s, n);
    if (p && n) memcpy(RSTRING_PTR(s), p, (size_t)n);
    else if (n) memset(RSTRING_PTR(s), 0, (size_t)n);
    str_set_len_raw(s, n);
    return s;
}
VALUE rb13_str_new_enc_idx(const char *p, long n, int idx) { return str_new_enc_klass(rb_cString, p, n, idx); }
VALUE rb_str_new(const char *p, long n) { return str_new_enc_klass(rb_cString, p, n, ENCI_ASCII8BIT); }
VALUE rb_str_new_cstr(const char *p) {
    if (!p) rb_raise(rb_eArgError, "NULL pointer given");
    return rb_str_new(p, (long)strlen(p));
}
VALUE rb_str_new_static(const char *p, long n) { return rb_str_new(p, n); }
VALUE rb_usascii_str_new(const char *p, long n) { return str_new_enc_klass(rb_cString, p, n, ENCI_USASCII); }
VALUE rb_usascii_str_new_cstr(const char *p) { return rb_usascii_str_new(p, (long)strlen(p)); }
VALUE rb_usascii_str_new_static(const char *p, long n) { return rb_usascii_str_new(p, n); }
VALUE rb_utf8_str_new(const char *p, long n) { return str_new_enc_klass(rb_cString, p, n, ENCI_UTF8); }
VALUE rb_utf8_str_new_cstr(const char *p) { return rb_utf8_str_new(p, (long)strlen(p)); }
VALUE rb_utf8_str_new_static(const char *p, long n) { return rb_utf8_str_new(p, n); }
VALUE rb_enc_str_new(const char *p, long n, rb_encoding *enc) { return str_new_enc_klass(rb_cString, p, n, enc ? rb_enc_to_index(enc) : ENCI_ASCII8BIT); }
VALUE rb_enc_str_new_cstr(const char *p, rb_encoding *enc) { return rb_enc_str_new(p, (long)strlen(p), enc); }
VALUE rb_enc_str_new_static(const char *p, long n, rb_encoding *enc) { return rb_enc_str_new(p, n, enc); }
VALUE rb_tainted_str_new(const char *p, long n) { VALUE s = rb_str_new(p, n); RBASIC(s)->flags |= FL_TAINT; return s; }
VALUE rb_tainted_str_new_cstr(const char *p) { VALUE s = rb_str_new_cstr(p); RBASIC(s)->flags |= FL_TAINT; return s; }
VALUE rb_external_str_new_with_enc(const char *p, long n, rb_encoding *enc) {
    VALUE s = rb_enc_str_new(p, n, enc);
    RBASIC(s)->flags |= FL_TAINT;
    rb_encoding *ie = rb_default_internal_encoding();
    if (ie && ie != enc) s = rb_str_conv_enc(s, enc, ie);
    return s;
}
VALUE rb_external_str_new(const char *p, long n) { return rb_external_str_new_with_enc(p, n, rb_default_external_encoding()); }
VALUE rb_external_str_new_cstr(const char *p) { return rb_external_str_new(p, (long)strlen(p)); }
VALUE rb_locale_str_new(const char *p, long n) { return rb_external_str_new_with_enc(p, n, rb_locale_encoding()); }
VALUE rb_locale_str_new_cstr(const char *p) { return rb_locale_str_new(p, (long)strlen(p)); }
VALUE rb_filesystem_str_new(const char *p, long n) { return rb_external_str_new_with_enc(p, n, rb_filesystem_encoding()); }
VALUE rb_filesystem_str_new_cstr(const char *p) { return rb_filesystem_str_new(p, (long)strlen(p)); }
VALUE rb_str_buf_new(long capa) {
    VALUE s = str_alloc_enc(rb_cString, ENCI_ASCII8BIT);
    if (capa > RSTRING_EMBED_LEN_MAX) str_reserve(s, capa);
    str_set_len_raw(s, 0);
    return s;
}
VALUE rb_str_buf_new_cstr(const char *p) { VALUE s = rb_str_buf_new((long)strlen(p)); rb_str_cat(s, p, (long)strlen(p)); return s; }
VALUE rb_str_tmp_new(long n) { return rb_str_new(NULL, n); }
VALUE rb_str_new_with_class(VALUE obj, const char *p, long n) { return str_new_enc_klass(rb_obj_class(obj), p, n, rb13_enc_idx_of(obj)); }
VALUE rb_str_resurrect(VALUE s) { VALUE r = rb13_str_new_enc_idx(RSTRING_PTR(s), RSTRING_LEN(s), rb13_enc_idx_of(s)); return r; }
VALUE rb13_str_new_lit(const char *p) {
    long n = (long)strlen(p);
    for (long i = 0; i < n; i++) if ((unsigned char)p[i] >= 0x80) return rb_utf8_str_new(p, n);
    return rb_usascii_str_new(p, n);
}
void rb_str_free(VALUE s) {
    if (!STR_EMBED_P(s)) {
        free(RSTRING(s)->as.heap.ptr);
        RBASIC(s)->flags &= ~RSTRING_NOEMBED;
    }
    str_set_len_raw(s, 0);
}
size_t rb_str_capacity(VALUE s) { return (size_t)str_capa(s); }

/* ------------------------------------------------------------------ mudança */
void rb_str_modify(VALUE s) {
    rb13_check_frozen(s);
    if (RBASIC(s)->flags & STR_TMPLOCK) rb_raise(rb_eRuntimeError, "can't modify string; temporarily locked");
    RBASIC(s)->flags &= ~CR_MASK;
}
void rb_str_modify_expand(VALUE s, long n) {
    rb_str_modify(s);
    if (n < 0) rb_raise(rb_eArgError, "negative expanding string size");
    str_reserve(s, RSTRING_LEN(s) + n);
}
void rb_str_set_len(VALUE s, long n) {
    rb13_check_frozen(s);
    if (n > str_capa(s)) rb_bug("probable buffer overflow: %ld for %ld", n, str_capa(s));
    str_set_len_raw(s, n);
    RBASIC(s)->flags &= ~CR_MASK;
}
VALUE rb_str_resize(VALUE s, long n) {
    if (n < 0) rb_raise(rb_eArgError, "negative string size (or size too big)");
    rb_str_modify(s);
    long old = RSTRING_LEN(s);
    if (n > str_capa(s)) str_reserve(s, n);
    if (n > old) memset(RSTRING_PTR(s) + old, 0, (size_t)(n - old));
    str_set_len_raw(s, n);
    return s;
}
VALUE rb_str_locktmp(VALUE s) {
    if (RBASIC(s)->flags & STR_TMPLOCK) rb_raise(rb_eRuntimeError, "temporal locking already locked string");
    RBASIC(s)->flags |= STR_TMPLOCK;
    return s;
}
VALUE rb_str_unlocktmp(VALUE s) {
    if (!(RBASIC(s)->flags & STR_TMPLOCK)) rb_raise(rb_eRuntimeError, "temporal unlocking already unlocked string");
    RBASIC(s)->flags &= ~STR_TMPLOCK;
    return s;
}
static void str_cat_raw(VALUE s, const char *p, long n) {
    long len = RSTRING_LEN(s);
    if (len + n > str_capa(s)) {
        long nc = str_capa(s) * 2;
        if (nc < len + n) nc = len + n;
        if (p >= RSTRING_PTR(s) && p <= RSTRING_PTR(s) + len) {
            long off = p - RSTRING_PTR(s);
            str_reserve(s, nc);
            p = RSTRING_PTR(s) + off;
        } else {
            str_reserve(s, nc);
        }
    }
    memmove(RSTRING_PTR(s) + len, p, (size_t)n);
    str_set_len_raw(s, len + n);
}
VALUE rb_str_buf_cat(VALUE s, const char *p, long n) {
    if (n == 0) return s;
    if (n < 0) rb_raise(rb_eArgError, "negative string size (or size too big)");
    rb_str_modify(s);
    str_cat_raw(s, p, n);
    return s;
}
VALUE rb_str_cat(VALUE s, const char *p, long n) { return rb_str_buf_cat(s, p, n); }
VALUE rb_str_cat2(VALUE s, const char *p) { return rb_str_cat(s, p, (long)strlen(p)); }
VALUE rb_str_cat_cstr(VALUE s, const char *p) { return rb_str_cat(s, p, (long)strlen(p)); }
VALUE rb_str_buf_cat2(VALUE s, const char *p) { return rb_str_cat(s, p, (long)strlen(p)); }
VALUE rb_str_buf_cat_ascii(VALUE s, const char *p) {
    int idx = rb13_enc_idx_of(s);
    if (rb13_enc_ascii_compat(idx)) return rb_str_cat_cstr(s, p);
    rb_encoding *e = rb_enc_from_index(idx);
    char buf[8];
    rb_str_modify(s);
    for (; *p; p++) {
        int n = e->code_to_mbc((unsigned char)*p, (OnigUChar *)buf, e);
        str_cat_raw(s, buf, n);
    }
    return s;
}
VALUE rb_enc_str_buf_cat(VALUE s, const char *p, long n, rb_encoding *enc) {
    VALUE t = rb_enc_str_new(p, n, enc);
    return rb_str_buf_append(s, t);
}
VALUE rb_str_buf_append(VALUE s, VALUE t) {
    rb_encoding *e = rb_enc_check(s, t);
    rb_str_modify(s);
    int ti = rb_enc_to_index(e);
    str_cat_raw(s, RSTRING_PTR(t), RSTRING_LEN(t));
    if (rb13_enc_idx_of(s) != ti) rb13_enc_set_idx(s, ti);
    if (FL_TEST(t, FL_TAINT)) RBASIC(s)->flags |= FL_TAINT;
    return s;
}
VALUE rb_str_append(VALUE s, VALUE t) {
    t = rb_str_to_str(t);
    return rb_str_buf_append(s, t);
}
void rb13_str_append_cp(VALUE s, unsigned cp) {
    rb_encoding *e = rb_enc_get(s);
    char buf[8];
    int n = e->code_to_mbclen(cp, e);
    if (n <= 0) rb_raise(rb_eRangeError, "invalid codepoint 0x%X in %s", cp, e->name);
    n = e->code_to_mbc(cp, (OnigUChar *)buf, e);
    rb_str_modify(s);
    str_cat_raw(s, buf, n);
}
VALUE rb_str_concat(VALUE s, VALUE t) {
    if (INTEGER_P(t)) {
        long c = NUM2LONG(t);
        if (c < 0) rb_raise(rb_eRangeError, "%ld out of char range", c);
        int idx = rb13_enc_idx_of(s);
        if (idx == ENCI_USASCII && c > 0x7f) {
            if (c > 0xff) rb_raise(rb_eRangeError, "%ld out of char range", c);
            rb13_enc_set_idx(s, ENCI_ASCII8BIT);
            idx = ENCI_ASCII8BIT;
        }
        if (rb_enc_from_index(idx)->max_enc_len == 1 && c > 0xff) rb_raise(rb_eRangeError, "%ld out of char range", c);
        rb13_str_append_cp(s, (unsigned)c);
        return s;
    }
    return rb_str_append(s, t);
}
VALUE rb_str_update(VALUE s, long beg, long len, VALUE val);
VALUE rb_str_replace(VALUE s, VALUE t) {
    if (s == t) return s;
    t = rb_str_to_str(t);
    rb_str_modify(s);
    long n = RSTRING_LEN(t);
    if (n > str_capa(s)) str_reserve(s, n);
    memcpy(RSTRING_PTR(s), RSTRING_PTR(t), (size_t)n);
    str_set_len_raw(s, n);
    rb13_enc_set_idx(s, rb13_enc_idx_of(t));
    return s;
}
void rb_str_shared_replace(VALUE s, VALUE t) { rb_str_replace(s, t); }
VALUE rb_str_drop_bytes(VALUE s, long n) {
    rb_str_modify(s);
    long len = RSTRING_LEN(s);
    if (n > len) n = len;
    memmove(RSTRING_PTR(s), RSTRING_PTR(s) + n, (size_t)(len - n));
    str_set_len_raw(s, len - n);
    return s;
}

/* ------------------------------------------------------------------ cópia e congelamento */
VALUE rb_str_dup(VALUE s) {
    VALUE r = str_new_enc_klass(rb_obj_class(s), RSTRING_PTR(s), RSTRING_LEN(s), rb13_enc_idx_of(s));
    RBASIC(r)->flags |= RBASIC(s)->flags & (FL_TAINT | CR_MASK);
    return r;
}
VALUE rb_str_freeze(VALUE s) { RBASIC(s)->flags |= FL_FREEZE; return s; }
VALUE rb_str_new_frozen(VALUE s) {
    if (OBJ_FROZEN(s)) return s;
    VALUE r = rb13_str_new_enc_idx(RSTRING_PTR(s), RSTRING_LEN(s), rb13_enc_idx_of(s));
    return rb_str_freeze(r);
}
VALUE rb_str_dup_frozen(VALUE s) { return rb_str_new_frozen(s); }
VALUE rb_str_new_shared(VALUE s) { VALUE r = rb_str_dup(s); RBASIC(r)->klass = rb_cString; return r; }
static st_table *fstrings;
static int fstr_cmp(st_data_t a, st_data_t b) {
    VALUE x = (VALUE)a, y = (VALUE)b;
    return RSTRING_LEN(x) != RSTRING_LEN(y) || rb13_enc_idx_of(x) != rb13_enc_idx_of(y) ||
           memcmp(RSTRING_PTR(x), RSTRING_PTR(y), (size_t)RSTRING_LEN(x));
}
static st_index_t fstr_hash(st_data_t a) { return st_hash(RSTRING_PTR((VALUE)a), (size_t)RSTRING_LEN((VALUE)a), 3); }
static const struct st_hash_type fstr_type = {fstr_cmp, fstr_hash};
/* String#-@: a string congelada e deduplicada (as tabela segura as strings para sempre, como o fstring do Ruby segura
 * enquanto vivas) */
static VALUE str_fstring(VALUE s) {
    if (!fstrings) fstrings = st_init_table(&fstr_type);
    st_data_t r;
    if (st_lookup(fstrings, (st_data_t)s, &r)) return (VALUE)r;
    VALUE f = OBJ_FROZEN(s) && rb_obj_class(s) == rb_cString ? s : rb_str_new_frozen(rb_str_new_shared(s));
    rb_gc_register_mark_object(f);
    st_insert(fstrings, (st_data_t)f, (st_data_t)f);
    return f;
}

/* ------------------------------------------------------------------ conversões */
VALUE rb_check_string_type(VALUE v) { return rb_check_convert_type(v, T_STRING, "String", "to_str"); }
VALUE rb_str_to_str(VALUE v) { return STRING_P(v) ? v : rb_convert_type(v, T_STRING, "String", "to_str"); }
VALUE rb_string_value(volatile VALUE *p) {
    VALUE s = *p;
    if (!STRING_P(s)) { s = rb_str_to_str(s); *p = s; }
    return s;
}
char *rb_string_value_ptr(volatile VALUE *p) { return RSTRING_PTR(rb_string_value(p)); }
char *rb_string_value_cstr(volatile VALUE *p) {
    VALUE s = rb_string_value(p);
    long n = RSTRING_LEN(s);
    if (memchr(RSTRING_PTR(s), 0, (size_t)n)) rb_raise(rb_eArgError, "string contains null byte");
    return RSTRING_PTR(rb13_str_cstr(s));
}
VALUE rb13_str_cstr(VALUE s) {
    /* o buffer sempre tem o NUL depois de len (str_set_len_raw) */
    return s;
}
void rb_str_setter(VALUE val, ID id, VALUE *var) {
    if (!NIL_P(val) && !STRING_P(val)) rb_raise(rb_eTypeError, "value of %s must be String", rb_id2name(id));
    *var = val;
}
VALUE rb_str_length(VALUE s);
long rb_str_strlen(VALUE s) {
    rb_encoding *e = rb_enc_get(s);
    if (e->max_enc_len == 1 || rb13_str_asciionly(s)) return RSTRING_LEN(s);
    return rb13_strlen_chars(RSTRING_PTR(s), RSTRING_END(s), e);
}
VALUE rb_str_length(VALUE s) { return LONG2NUM(rb_str_strlen(s)); }
static int single_byte(VALUE s) { return rb_enc_get(s)->max_enc_len == 1 || rb13_str_asciionly(s); }
long rb_str_offset(VALUE s, long pos) {
    if (single_byte(s)) return pos;
    return rb_enc_nth(RSTRING_PTR(s), RSTRING_END(s), pos, rb_enc_get(s)) - RSTRING_PTR(s);
}
long rb_str_sublen(VALUE s, long pos) {
    if (single_byte(s) || pos < 0) return pos;
    return rb13_strlen_chars(RSTRING_PTR(s), RSTRING_PTR(s) + pos, rb_enc_get(s));
}
char *rb_str_subpos(VALUE s, long beg, long *lenp) {
    long len = *lenp, slen = -1;
    if (len < 0) return NULL;
    if (beg < 0) {
        slen = rb_str_strlen(s);
        beg += slen;
        if (beg < 0) return NULL;
    }
    rb_encoding *e = rb_enc_get(s);
    char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    if (single_byte(s)) {
        if (beg > end - p) return NULL;
        if (len > end - p - beg) len = end - p - beg;
        *lenp = len;
        return p + beg;
    }
    char *b = rb_enc_nth(p, end, beg, e);
    if (b == end) {
        if (slen < 0) slen = rb_str_strlen(s);
        if (beg > slen) return NULL;
        *lenp = 0;
        return b;
    }
    char *f = rb_enc_nth(b, end, len, e);
    *lenp = f - b;
    return b;
}
VALUE rb_str_subseq(VALUE s, long beg, long len) {
    VALUE r = rb13_str_new_enc_idx(RSTRING_PTR(s) + beg, len, rb13_enc_idx_of(s));
    if (FL_TEST(s, FL_TAINT)) RBASIC(r)->flags |= FL_TAINT;
    return r;
}
VALUE rb_str_substr(VALUE s, long beg, long len) {
    char *p = rb_str_subpos(s, beg, &len);
    if (!p) return Qnil;
    return rb_str_subseq(s, p - RSTRING_PTR(s), len);
}
VALUE rb_str_ellipsize(VALUE s, long len) {
    long n = rb_str_strlen(s);
    if (n <= len) return s;
    rb_encoding *e = rb_enc_get(s);
    if (len < 3) return rb_str_substr(s, 0, len);
    VALUE r = rb_str_substr(s, 0, len - 3);
    rb_str_buf_cat_ascii(r, "...");
    (void)e;
    return r;
}

/* ------------------------------------------------------------------ comparação e hash */
st_index_t rb_memhash(const void *p, long n) { return st_hash(p, (size_t)n, 0x52b5); }
st_index_t rb_str_hash(VALUE s) {
    int e = RSTRING_LEN(s) ? rb13_enc_idx_of(s) : 0;
    if (e && rb13_str_asciionly(s)) e = 0;
    return rb_memhash(RSTRING_PTR(s), RSTRING_LEN(s)) ^ (st_index_t)e;
}
int rb_str_comparable(VALUE a, VALUE b) {
    int ia = rb13_enc_idx_of(a), ib = rb13_enc_idx_of(b);
    if (ia == ib) return 1;
    int aa = rb13_str_asciionly(a), ab = rb13_str_asciionly(b);
    if (aa && ab) return 1;
    if (aa && rb13_enc_ascii_compat(ib)) return 1;
    if (ab && rb13_enc_ascii_compat(ia)) return 1;
    return 0;
}
int rb_str_hash_cmp(VALUE a, VALUE b) {
    long n = RSTRING_LEN(a);
    return !(n == RSTRING_LEN(b) && rb_str_comparable(a, b) && !memcmp(RSTRING_PTR(a), RSTRING_PTR(b), (size_t)n));
}
int rb_str_cmp(VALUE a, VALUE b) {
    long la = RSTRING_LEN(a), lb = RSTRING_LEN(b);
    int r = memcmp(RSTRING_PTR(a), RSTRING_PTR(b), (size_t)(la < lb ? la : lb));
    if (r == 0) {
        if (la != lb) return la < lb ? -1 : 1;
        if (!rb_str_comparable(a, b)) return rb13_enc_idx_of(a) > rb13_enc_idx_of(b) ? 1 : -1;
        return 0;
    }
    return r < 0 ? -1 : 1;
}
static int str_eql_raw(VALUE a, VALUE b) {
    long n = RSTRING_LEN(a);
    if (n != RSTRING_LEN(b) || !rb_str_comparable(a, b)) return 0;
    return !memcmp(RSTRING_PTR(a), RSTRING_PTR(b), (size_t)n);
}
VALUE rb_str_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (!STRING_P(b)) {
        if (!rb_respond_to(b, rb13_id_to_str)) return Qfalse;
        return rb_equal(b, a);
    }
    return RB_BOOL(str_eql_raw(a, b));
}
int rb_memcicmp(const void *x, const void *y, long n) {
    const unsigned char *a = x, *b = y;
    for (long i = 0; i < n; i++) {
        int ca = a[i] >= 'A' && a[i] <= 'Z' ? a[i] + 32 : a[i], cb = b[i] >= 'A' && b[i] <= 'Z' ? b[i] + 32 : b[i];
        if (ca != cb) return ca < cb ? -1 : 1;
    }
    return 0;
}
long rb_memsearch(const void *x, long m, const void *y, long n, rb_encoding *enc) {
    const char *pat = x, *s = y;
    if (m > n) return -1;
    if (m == 0) return 0;
    for (long i = 0; i + m <= n; i++) {
        if (s[i] == pat[0] && !memcmp(s + i, pat, (size_t)m)) {
            /* só conta se cair no início de um caractere */
            if (enc && enc->max_enc_len > 1) {
                const char *h = (const char *)enc->left_adjust_char_head((const OnigUChar *)s, (const OnigUChar *)(s + i), (const OnigUChar *)(s + n), enc);
                if (h != s + i) continue;
            }
            return i;
        }
    }
    return -1;
}
static long str_index(VALUE s, VALUE sub, long off) {   /* off em bytes; resultado em bytes */
    rb_enc_check(s, sub);
    long n = RSTRING_LEN(s) - off;
    if (n < 0) return -1;
    long r = rb_memsearch(RSTRING_PTR(sub), RSTRING_LEN(sub), RSTRING_PTR(s) + off, n, rb_enc_get(s));
    return r < 0 ? -1 : r + off;
}

/* ------------------------------------------------------------------ inspect / dump */
static int is_unicode_idx(int i) { rb_encoding *e = rb_enc_from_index(i); return e && (e->flags & ONIGENC_FLAG_UNICODE); }
static void inspect_char(VALUE out, unsigned c, int unicode) {
    char buf[16];
    if (unicode) {
        if (c < 0x10000) snprintf(buf, sizeof buf, "\\u%04X", c);
        else snprintf(buf, sizeof buf, "\\u{%X}", c);
    } else {
        snprintf(buf, sizeof buf, "\\x%02X", c);
    }
    rb_str_cat_cstr(out, buf);
}
VALUE rb_str_inspect(VALUE s) {
    int idx = rb13_enc_idx_of(s);
    rb_encoding *e = rb_enc_from_index(idx);
    int unicode = is_unicode_idx(idx);
    int asciicompat = rb13_enc_ascii_compat(idx);
    int resenc = rb_enc_to_index(rb_default_internal_encoding() ? rb_default_internal_encoding() : rb_default_external_encoding());
    VALUE out = rb13_str_new_enc_idx("\"", 1, resenc);
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    while (p < end) {
        int n = rb_enc_precise_mbclen(p, end, e);
        if (n <= 0) {
            char buf[8];
            snprintf(buf, sizeof buf, "\\x%02X", (unsigned char)*p);
            rb_str_cat_cstr(out, buf);
            p++;
            continue;
        }
        unsigned c = e->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)end, e);
        if ((asciicompat || unicode) && c < 0x80) {
            const char *esc = NULL;
            switch (c) {
            case '"': esc = "\\\""; break;
            case '\\': esc = "\\\\"; break;
            case '\n': esc = "\\n"; break;
            case '\r': esc = "\\r"; break;
            case '\t': esc = "\\t"; break;
            case '\f': esc = "\\f"; break;
            case '\v': esc = "\\v"; break;
            case '\b': esc = "\\b"; break;
            case '\a': esc = "\\a"; break;
            case 033: esc = "\\e"; break;
            case '#':
                if (p + n < end && (p[n] == '{' || p[n] == '$' || p[n] == '@')) esc = "\\#";
                break;
            }
            if (esc) { rb_str_cat_cstr(out, esc); p += n; continue; }
            if (c < 0x20 || c == 0x7f) {
                char buf[16];
                if (unicode) snprintf(buf, sizeof buf, "\\u%04X", c);
                else snprintf(buf, sizeof buf, "\\x%02X", c);
                rb_str_cat_cstr(out, buf);
                p += n;
                continue;
            }
            char ch = (char)c;
            rb_str_cat(out, &ch, 1);
            p += n;
            continue;
        }
        /* não-ASCII: imprime como está se a codificação do resultado aceita e o caractere é imprimível */
        if (unicode && (resenc == ENCI_UTF8 || resenc == idx) && !(c >= 0x80 && c < 0xA0) && c != 0x2028 && c != 0x2029 && c != 0xFEFF) {
            char buf[8];
            int m = rb13_utf8_encode(c, buf);
            if (idx == ENCI_UTF8 || idx == ENCI_UTF8MAC) rb_str_cat(out, p, n);
            else rb_str_cat(out, buf, m);
            p += n;
            continue;
        }
        if (!unicode && (idx == resenc) && idx != ENCI_ASCII8BIT && idx != ENCI_USASCII) {
            rb_str_cat(out, p, n);
            p += n;
            continue;
        }
        if (unicode) inspect_char(out, c, 1);
        else for (int i = 0; i < n; i++) inspect_char(out, (unsigned char)p[i], 0);
        p += n;
    }
    rb_str_cat(out, "\"", 1);
    return out;
}
VALUE rb_str_dump(VALUE s) {
    int idx = rb13_enc_idx_of(s);
    rb_encoding *e = rb_enc_from_index(idx);
    int utf8 = idx == ENCI_UTF8 || idx == ENCI_UTF8MAC;
    VALUE out = rb_usascii_str_new("\"", 1);
    const unsigned char *p = (const unsigned char *)RSTRING_PTR(s), *end = (const unsigned char *)RSTRING_END(s);
    while (p < end) {
        unsigned c = *p;
        char buf[16];
        const char *esc = NULL;
        switch (c) {
        case '"': esc = "\\\""; break;
        case '\\': esc = "\\\\"; break;
        case '\n': esc = "\\n"; break;
        case '\r': esc = "\\r"; break;
        case '\t': esc = "\\t"; break;
        case '\f': esc = "\\f"; break;
        case '\v': esc = "\\v"; break;
        case '\b': esc = "\\b"; break;
        case '\a': esc = "\\a"; break;
        case 033: esc = "\\e"; break;
        case '#': if (p + 1 < end && (p[1] == '{' || p[1] == '$' || p[1] == '@')) esc = "\\#"; break;
        }
        if (esc) { rb_str_cat_cstr(out, esc); p++; continue; }
        if (c >= 0x20 && c < 0x7f) { rb_str_cat(out, (const char *)p, 1); p++; continue; }
        if (utf8 && c >= 0x80) {
            int n;
            unsigned cp = rb13_utf8_decode(p, end, &n);
            if (n > 0) {
                if (cp < 0x10000) snprintf(buf, sizeof buf, "\\u%04X", cp);
                else snprintf(buf, sizeof buf, "\\u{%X}", cp);
                rb_str_cat_cstr(out, buf);
                p += n;
                continue;
            }
        }
        snprintf(buf, sizeof buf, "\\x%02X", c);
        rb_str_cat_cstr(out, buf);
        p++;
    }
    rb_str_cat(out, "\"", 1);
    if (!rb13_enc_ascii_compat(idx)) {
        rb_str_cat_cstr(out, ".dup.force_encoding(\"");
        rb_str_cat_cstr(out, e->name);
        rb_str_cat_cstr(out, "\")");
    }
    if (utf8 || idx == ENCI_USASCII) rb13_enc_set_idx(out, idx == ENCI_UTF8MAC ? ENCI_UTF8 : idx);
    return out;
}
static int sym_simple(const char *p, long n) { return rb_enc_symname2_p(p, n, NULL); }
VALUE rb13_sym_inspect(VALUE sym) {
    VALUE s = rb_sym2str(sym);
    VALUE r;
    if (sym_simple(RSTRING_PTR(s), RSTRING_LEN(s))) {
        r = rb13_str_new_enc_idx(":", 1, rb13_enc_idx_of(s));
        rb_str_cat(r, RSTRING_PTR(s), RSTRING_LEN(s));
    } else {
        r = rb_str_new(":", 1);
        rb13_enc_set_idx(r, rb13_enc_idx_of(rb_str_inspect(s)));
        rb_str_append(r, rb_str_inspect(s));
    }
    return r;
}

/* ------------------------------------------------------------------ números a partir de texto */
double rb_cstr_to_dbl(const char *p, int badcheck) {
    const char *q = p;
    while (*q == ' ' || (*q >= '\t' && *q <= '\r')) q++;
    if (!badcheck && q[0] == '0' && (q[1] | 32) == 'x') return 0.0;
    size_t n = strlen(q);
    char *buf = malloc(n + 1), *b = buf;
    const char *s = q;
    int prev_digit = 0, bad = 0;
    if (*s == '+' || *s == '-') *b++ = *s++;
    if (badcheck && s[0] == '0' && (s[1] | 32) == 'x') {
        /* Float("0x1A") */
        free(buf);
        VALUE v = rb_cstr_to_inum(q, 16, 1);
        return rb_num2dbl(v);
    }
    for (; *s; s++) {
        if (*s == '_') {
            if (!prev_digit || !(s[1] >= '0' && s[1] <= '9')) { if (badcheck) bad = 1; break; }
            continue;
        }
        if ((*s >= '0' && *s <= '9')) { prev_digit = 1; *b++ = *s; continue; }
        if (*s == '.' || *s == 'e' || *s == 'E' || ((*s == '+' || *s == '-') && b > buf && (b[-1] == 'e' || b[-1] == 'E'))) {
            if (*s == '.' && !(s[1] >= '0' && s[1] <= '9')) { if (badcheck) bad = 1; break; }
            prev_digit = 0;
            *b++ = *s;
            continue;
        }
        break;
    }
    *b = 0;
    char *end;
    double d = strtod(buf, &end);
    if (badcheck) {
        const char *rest = s;
        while (*rest == ' ' || (*rest >= '\t' && *rest <= '\r')) rest++;
        if (bad || *rest || end == buf || *end || (b > buf && (b[-1] == '.' || b[-1] == 'e' || b[-1] == 'E'))) {
            free(buf);
            rb_raise(rb_eArgError, "invalid value for Float(): %s", RSTRING_PTR(rb_str_inspect(rb_str_new_cstr(p))));
        }
    }
    free(buf);
    return d;
}
double rb_str_to_dbl(VALUE s, int badcheck) {
    s = rb_str_to_str(s);
    if (badcheck && memchr(RSTRING_PTR(s), 0, (size_t)RSTRING_LEN(s))) rb_raise(rb_eArgError, "string for Float contains null byte");
    VALUE t = rb_str_new(RSTRING_PTR(s), RSTRING_LEN(s));
    return rb_cstr_to_dbl(RSTRING_PTR(t), badcheck);
}
double ruby_strtod(const char *s, char **end) { return strtod(s, end); }
unsigned long ruby_strtoul(const char *s, char **endp, int base) {
    const char *p = s;
    while (*p == ' ' || (*p >= '\t' && *p <= '\r')) p++;
    int neg = 0;
    if (*p == '+' || *p == '-') neg = *p++ == '-';
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] | 32) == 'x') { base = 16; p += 2; }
    else if (base == 0 && p[0] == '0') base = 8;
    else if (base == 0) base = 10;
    unsigned long v = 0;
    const char *start = p;
    for (;; p++) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if ((*p | 32) >= 'a' && (*p | 32) <= 'z') d = (*p | 32) - 'a' + 10;
        else break;
        if (d >= base) break;
        v = v * (unsigned long)base + (unsigned long)d;
    }
    if (endp) *endp = (char *)(p == start ? s : p);
    return neg ? (unsigned long)-(long)v : v;
}
unsigned long ruby_scan_hex(const char *s, size_t len, size_t *retlen) {
    const char *p = s;
    unsigned long v = 0;
    while (len-- && *p) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if ((*p | 32) >= 'a' && (*p | 32) <= 'f') d = (*p | 32) - 'a' + 10;
        else break;
        v = (v << 4) | (unsigned long)d;
        p++;
    }
    *retlen = (size_t)(p - s);
    return v;
}
unsigned long ruby_scan_oct(const char *s, size_t len, size_t *retlen) {
    const char *p = s;
    unsigned long v = 0;
    while (len-- && *p >= '0' && *p <= '7') { v = (v << 3) | (unsigned long)(*p - '0'); p++; }
    *retlen = (size_t)(p - s);
    return v;
}
int rb_uv_to_utf8(char buf[6], unsigned long uv) {
    if (uv <= 0x10FFFF) return rb13_utf8_encode((unsigned)uv, buf);
    if (uv <= 0x3ffffff) {
        buf[0] = (char)(0xf8 | (uv >> 24)); buf[1] = (char)(0x80 | ((uv >> 18) & 0x3f)); buf[2] = (char)(0x80 | ((uv >> 12) & 0x3f));
        buf[3] = (char)(0x80 | ((uv >> 6) & 0x3f)); buf[4] = (char)(0x80 | (uv & 0x3f));
        return 5;
    }
    if (uv <= 0x7fffffff) {
        buf[0] = (char)(0xfc | (uv >> 30)); buf[1] = (char)(0x80 | ((uv >> 24) & 0x3f)); buf[2] = (char)(0x80 | ((uv >> 18) & 0x3f));
        buf[3] = (char)(0x80 | ((uv >> 12) & 0x3f)); buf[4] = (char)(0x80 | ((uv >> 6) & 0x3f)); buf[5] = (char)(0x80 | (uv & 0x3f));
        return 6;
    }
    rb_raise(rb_eRangeError, "pack(U): value out of range");
}
void rb_invalid_str(const char *str, const char *type) {
    VALUE s = rb_str_new_cstr(str);
    rb_raise(rb_eArgError, "invalid value for %s: %s", type, RSTRING_PTR(rb_str_inspect(s)));
}

/* ------------------------------------------------------------------ rb_sprintf */
static void fmt_value(VALUE out, VALUE v, int inspect) {
    VALUE s;
    if (inspect) s = rb_inspect(v);
    else if (SYMBOL_P(v)) s = rb_sym2str(v);
    else if (!SPECIAL_CONST_P(v) && (BUILTIN_TYPE(v) == T_CLASS || BUILTIN_TYPE(v) == T_MODULE) && 0) s = rb_class_name(v);
    else s = rb_obj_as_string(v);
    if (!STRING_P(s)) s = rb_any_to_s(v);
    rb_encoding *e = rb_enc_compatible(out, s);
    if (!e) { rb_str_cat(out, RSTRING_PTR(s), RSTRING_LEN(s)); return; }
    rb_str_buf_append(out, s);
}
VALUE rb_str_vcatf(VALUE out, const char *fmt, va_list ap) {
    const char *p = fmt;
    while (*p) {
        if (*p != '%') {
            const char *q = p;
            while (*q && *q != '%') q++;
            rb_str_cat(out, p, q - p);
            p = q;
            continue;
        }
        const char *spec = p++;
        if (*p == '%') { rb_str_cat(out, "%", 1); p++; continue; }
        int plus = 0;
        while (*p && strchr("-+ #0", *p)) { if (*p == '+') plus = 1; p++; }
        int width_star = 0, prec_star = 0;
        if (*p == '*') { width_star = 1; p++; } else while (*p >= '0' && *p <= '9') p++;
        if (*p == '.') { p++; if (*p == '*') { prec_star = 1; p++; } else while (*p >= '0' && *p <= '9') p++; }
        int lmod = 0;   /* 1 l, 2 ll, 3 z, 4 j, 5 t, 6 h, 7 hh, 8 L */
        if (*p == 'l') { p++; lmod = 1; if (*p == 'l') { p++; lmod = 2; } }
        else if (*p == 'z') { p++; lmod = 3; }
        else if (*p == 'j') { p++; lmod = 4; }
        else if (*p == 't') { p++; lmod = 5; }
        else if (*p == 'h') { p++; lmod = 6; if (*p == 'h') { p++; lmod = 7; } }
        else if (*p == 'L') { p++; lmod = 8; }
        char conv = *p ? *p++ : 0;
        int w = 0, pr = 0;
        if (width_star) w = va_arg(ap, int);
        if (prec_star) pr = va_arg(ap, int);
        if (conv == 'i' && lmod == 1 && *p == '\v') {
            /* PRIsVALUE: o objeto (com '+': inspect) */
            p++;
            VALUE v = va_arg(ap, VALUE);
            fmt_value(out, v, plus);
            continue;
        }
        char sb[64];
        size_t sl = (size_t)(p - spec);
        if (sl >= sizeof sb - 2) sl = sizeof sb - 2;
        memcpy(sb, spec, sl);
        sb[sl] = 0;
        char tmp[512];
        int n = 0;
        switch (conv) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'c': {
            long long v;
            int is_signed = conv == 'd' || conv == 'i';
            switch (lmod) {
            case 1: v = is_signed ? va_arg(ap, long) : (long long)va_arg(ap, unsigned long); break;
            case 2: v = va_arg(ap, long long); break;
            case 3: v = (long long)va_arg(ap, size_t); break;
            case 4: v = (long long)va_arg(ap, intmax_t); break;
            case 5: v = (long long)va_arg(ap, ptrdiff_t); break;
            default: v = is_signed ? va_arg(ap, int) : (long long)va_arg(ap, unsigned int); break;
            }
            /* refaz o spec com ll */
            char sp2[64];
            size_t k = 0;
            for (const char *q = spec; q < p - 1 && k < sizeof sp2 - 4; q++) {
                if (*q == 'l' || *q == 'z' || *q == 'j' || *q == 't' || *q == 'h' || *q == 'L') continue;
                sp2[k++] = *q;
            }
            if (conv != 'c') { sp2[k++] = 'l'; sp2[k++] = 'l'; }
            sp2[k++] = conv;
            sp2[k] = 0;
            if (width_star && prec_star) n = snprintf(tmp, sizeof tmp, sp2, w, pr, v);
            else if (width_star || prec_star) n = snprintf(tmp, sizeof tmp, sp2, width_star ? w : pr, v);
            else if (conv == 'c') n = snprintf(tmp, sizeof tmp, sp2, (int)v);
            else n = snprintf(tmp, sizeof tmp, sp2, v);
            break;
        }
        case 'f': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
#if defined(__aarch64__)
            /* no arm64 do macOS o long double é o próprio double */
            double d = va_arg(ap, double);
#else
            double d = lmod == 8 ? (double)va_arg(ap, long double) : va_arg(ap, double);
#endif
            char sp2[64];
            size_t k = 0;
            for (const char *q = spec; q < p && k < sizeof sp2 - 2; q++) if (*q != 'L') sp2[k++] = *q;
            sp2[k] = 0;
            if (width_star && prec_star) n = snprintf(tmp, sizeof tmp, sp2, w, pr, d);
            else if (width_star || prec_star) n = snprintf(tmp, sizeof tmp, sp2, width_star ? w : pr, d);
            else n = snprintf(tmp, sizeof tmp, sp2, d);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            if (!width_star && !prec_star && sl == 2) { rb_str_cat_cstr(out, s); continue; }
            long slen = (long)strlen(s);
            char *big = malloc((size_t)slen + (size_t)(w > 0 ? w : 0) + 64);
            if (width_star && prec_star) n = snprintf(big, (size_t)slen + (size_t)(w > 0 ? w : 0) + 64, sb, w, pr, s);
            else if (width_star || prec_star) n = snprintf(big, (size_t)slen + (size_t)(w > 0 ? w : 0) + 64, sb, width_star ? w : pr, s);
            else n = snprintf(big, (size_t)slen + 64 + (size_t)(w > 0 ? w : 0), sb, s);
            rb_str_cat(out, big, n);
            free(big);
            continue;
        }
        case 'p': {
            void *v = va_arg(ap, void *);
            n = snprintf(tmp, sizeof tmp, "%p", v);
            break;
        }
        default:
            rb_str_cat(out, spec, p - spec);
            continue;
        }
        if (n > (int)sizeof tmp - 1) n = (int)sizeof tmp - 1;
        rb_str_cat(out, tmp, n);
    }
    return out;
}
VALUE rb_enc_vsprintf(rb_encoding *enc, const char *fmt, va_list ap) {
    VALUE out = rb_enc_str_new(NULL, 0, enc ? enc : rb_usascii_encoding());
    return rb_str_vcatf(out, fmt, ap);
}
VALUE rb_enc_sprintf(rb_encoding *enc, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE r = rb_enc_vsprintf(enc, fmt, ap);
    va_end(ap);
    return r;
}
VALUE rb_vsprintf(const char *fmt, va_list ap) { return rb_enc_vsprintf(NULL, fmt, ap); }
VALUE rb_sprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE r = rb_vsprintf(fmt, ap);
    va_end(ap);
    return r;
}
VALUE rb_str_catf(VALUE s, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    rb_str_vcatf(s, fmt, ap);
    va_end(ap);
    return s;
}
VALUE rb13_str_from_fmt(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE r = rb_vsprintf(fmt, ap);
    va_end(ap);
    return r;
}
/* ruby_snprintf / ruby_vsnprintf: o vsnprintf do libSystem (o %PRIsVALUE não vale aqui, como no Ruby) */
int ruby_vsnprintf(char *str, size_t n, const char *fmt, va_list ap) { return vsnprintf(str, n, fmt, ap); }
int ruby_snprintf(char *str, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(str, n, fmt, ap);
    va_end(ap);
    return r;
}

/* ------------------------------------------------------------------ Kernel#format */
static VALUE fmt_get_hash(int argc, const VALUE *argv, VALUE *hash) {
    if (*hash != Qundef) return *hash;
    if (argc != 2 || !HASH_P(argv[1])) rb_raise(rb_eArgError, "one hash required");
    *hash = argv[1];
    return *hash;
}
static void fmt_pad(VALUE out, VALUE body, long width, int left, char padc) {
    long len = rb_str_strlen(body);
    if (width > len && !left) for (long i = len; i < width; i++) rb_str_cat(out, &padc, 1);
    rb_str_buf_append(out, body);
    if (width > len && left) for (long i = len; i < width; i++) rb_str_cat(out, " ", 1);
}
static VALUE int_to_base_twos(VALUE v, int base, int *neg_dots) {
    /* negativo sem sinal: "..f" com o complemento de dois em base 2/8/16 */
    int bits = base == 16 ? 4 : base == 8 ? 3 : 1;
    VALUE a = rb_funcall(v, '~', 0);   /* -v-1 >= 0 */
    VALUE s = rb13_int_to_s(a, base);
    char *p = RSTRING_PTR(s);
    long n = RSTRING_LEN(s);
    static const char dg[] = "0123456789abcdef";
    int maxd = base - 1;
    for (long i = 0; i < n; i++) {
        int d = p[i] >= 'a' ? p[i] - 'a' + 10 : p[i] - '0';
        p[i] = dg[maxd - d];
    }
    (void)bits;
    /* remove dígitos máximos repetidos no início, deixando um */
    long k = 0;
    while (k + 1 < n && p[k] == dg[maxd] && p[k + 1] == dg[maxd]) k++;
    VALUE r = rb_usascii_str_new(p + k, n - k);
    if (RSTRING_LEN(r) == 0 || RSTRING_PTR(r)[0] != dg[maxd]) { VALUE t = rb_usascii_str_new(&dg[maxd], 1); rb_str_append(t, r); r = t; }
    if (rb_equal(v, INT2FIX(-1)) == Qtrue) r = rb_usascii_str_new(&dg[maxd], 1);
    *neg_dots = 1;
    return r;
}
VALUE rb_str_format(int argc, const VALUE *argv, VALUE fmt) {
    /* como o sprintf.c: os índices contam a partir de 1 (argv[0] é a posição do formato) */
    ++argc;
    --argv;
    fmt = rb_str_to_str(fmt);
    int fi = rb13_enc_idx_of(fmt);
    VALUE out = rb13_str_new_enc_idx(NULL, 0, fi);
    const char *p = RSTRING_PTR(fmt), *end = RSTRING_END(fmt);
    int argi = 1, posarg = 0;
    VALUE hash = Qundef;
#define NEXTARG() (posarg > 0 ? (rb_raise(rb_eArgError, "unnumbered(%d) mixed with numbered", argi), Qnil) : \
                   posarg == -2 ? (rb_raise(rb_eArgError, "unnumbered(%d) mixed with named", argi), Qnil) : \
                   (posarg = -1, argi >= argc ? (rb_raise(rb_eArgError, "too few arguments"), Qnil) : argv[argi++]))
    while (p < end) {
        if (*p != '%') {
            const char *q = p;
            while (q < end && *q != '%') q++;
            rb_str_cat(out, p, q - p);
            p = q;
            continue;
        }
        p++;
        int left = 0, plus = 0, space = 0, sharp = 0, zero = 0;
        long width = -1, prec = -1;
        VALUE arg = Qundef;
        VALUE named = Qundef;
    flags:
        if (p >= end) { rb_str_cat(out, "%", 1); break; }
        switch (*p) {
        case '-': left = 1; p++; goto flags;
        case '+': plus = 1; p++; goto flags;
        case ' ': space = 1; p++; goto flags;
        case '#': sharp = 1; p++; goto flags;
        case '0': zero = 1; p++; goto flags;
        case '<': case '{': {
            char close = *p == '<' ? '>' : '}';
            const char *s = ++p;
            while (p < end && *p != close) p++;
            if (p >= end) rb_raise(rb_eArgError, "malformed name - unmatched parenthesis");
            VALUE key = ID2SYM(rb_intern2(s, p - s));
            p++;
            if (posarg > 0) rb_raise(rb_eArgError, "named%.*s after numbered", (int)(p - s + 1), s - 1);
            if (posarg == -1) rb_raise(rb_eArgError, "named%.*s after unnumbered(%d)", (int)(p - s + 1), s - 1, argi);
            posarg = -2;
            VALUE h = fmt_get_hash(argc, argv, &hash);
            VALUE v = rb_hash_lookup2(h, key, Qundef);
            if (v == Qundef) {
                v = rb_hash_aref(h, key);   /* valor padrão do hash */
                if (NIL_P(v) && !RTEST(rb_funcall(h, rb_intern("key?"), 1, key)) && NIL_P(RHASH(h)->ifnone) && !FL_TEST(h, FL_HASH_PROC_DEFAULT))
                    rb_raise(rb_eKeyError, "key<%.*s> not found", (int)(p - s - 1), s);
            }
            if (close == '}') {
                VALUE str = rb_obj_as_string(v);
                if (prec >= 0) str = rb_str_substr(str, 0, prec);
                fmt_pad(out, str, width, left, ' ');
                continue;
            }
            named = v;
            goto flags;
        }
        case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9': {
            long n = 0;
            while (p < end && *p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
            if (p < end && *p == '$') {
                p++;
                if (posarg == -1) rb_raise(rb_eArgError, "numbered(%ld) after unnumbered(%d)", n, argi);
                if (posarg == -2) rb_raise(rb_eArgError, "numbered(%ld) after named", n);
                posarg = 1;
                if (n >= argc) rb_raise(rb_eArgError, "too few arguments");
                arg = argv[n];
                goto flags;
            }
            width = n;
            goto width_done;
        }
        case '*': {
            p++;
            VALUE w = NEXTARG();
            width = NUM2LONG(rb_to_int(w));
            if (width < 0) { left = 1; width = -width; }
            goto width_done;
        }
        }
    width_done:
        if (p < end && *p == '.') {
            p++;
            prec = 0;
            if (p < end && *p == '*') {
                p++;
                prec = NUM2LONG(rb_to_int(NEXTARG()));
                if (prec < 0) prec = -1;
            } else {
                while (p < end && *p >= '0' && *p <= '9') prec = prec * 10 + (*p++ - '0');
            }
        }
        if (p < end && (*p == '<' || *p == '{' || strchr("-+ #0", *p))) goto flags;
        if (p >= end) rb_raise(rb_eArgError, "incomplete format specifier; use %%%% (double %%) instead");
        char c = *p++;
        if (c == '%') { rb_str_cat(out, "%", 1); continue; }
        if (c == '\n' || c == '\0') { rb_str_cat(out, "%", 1); rb_str_cat(out, &c, 1); continue; }
        if (named != Qundef) arg = named;
        if (arg == Qundef) arg = NEXTARG();
        switch (c) {
        case 'c': {
            VALUE ch;
            VALUE s = rb_check_string_type(arg);
            if (!NIL_P(s)) ch = rb_str_substr(s, 0, 1);
            else { ch = rb13_str_new_enc_idx(NULL, 0, fi); rb13_str_append_cp(ch, (unsigned)NUM2LONG(arg)); }
            fmt_pad(out, ch, width, left, ' ');
            break;
        }
        case 's': case 'p': {
            VALUE s = c == 's' ? rb_obj_as_string(arg) : rb_inspect(arg);
            if (prec >= 0) s = rb_str_substr(s, 0, prec);
            fmt_pad(out, s, width, left, ' ');
            break;
        }
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'b': case 'B': {
            VALUE v;
            if (FLOAT_P(arg)) v = rb_dbl2big(floor(rb_num2dbl(arg) + (rb_num2dbl(arg) < 0 ? 0 : 0)));
            else if (STRING_P(arg)) v = rb_str_to_inum(arg, 0, 1);
            else v = rb_Integer(arg);
            if (FLOAT_P(arg)) { double d = rb_num2dbl(arg); v = rb_dbl2big(d < 0 ? ceil(d) : floor(d)); }
            int base = (c == 'x' || c == 'X') ? 16 : c == 'o' ? 8 : (c == 'b' || c == 'B') ? 2 : 10;
            int neg = RTEST(rb_funcall(v, '<', 1, INT2FIX(0)));
            int dots = 0;
            VALUE digits;
            const char *sign = "";
            if (neg && (plus || space || base == 10)) {
                digits = rb13_int_to_s(rb_funcall(v, rb13_id_uminus, 0), base);
                sign = "-";
            } else if (neg) {
                digits = int_to_base_twos(v, base, &dots);
            } else {
                digits = rb13_int_to_s(v, base);
                if (plus) sign = "+";
                else if (space) sign = " ";
            }
            if (c == 'X') for (long i = 0; i < RSTRING_LEN(digits); i++) { char *q = RSTRING_PTR(digits) + i; if (*q >= 'a' && *q <= 'z') *q -= 32; }
            const char *prefix = "";
            if (sharp) {
                if (c == 'x') prefix = "0x";
                else if (c == 'X') prefix = "0X";
                else if (c == 'b') prefix = "0b";
                else if (c == 'B') prefix = "0B";
                else if (c == 'o') prefix = "0";
                if (rb_equal(v, INT2FIX(0)) == Qtrue && c != 'o') prefix = "";
            }
            long dl = RSTRING_LEN(digits);
            VALUE body = rb_usascii_str_new(NULL, 0);
            rb_str_cat_cstr(body, sign);
            rb_str_cat_cstr(body, prefix);
            if (dots) {
                if (prec > dl) {
                    char fillc = RSTRING_PTR(digits)[0];
                    rb_str_cat(body, "", 0);
                    for (long i = dl; i < prec; i++) rb_str_cat(body, &fillc, 1);
                } else if (!(zero && !left && width > 0)) {
                    rb_str_cat(body, "..", 2);
                }
            }
            if (prec > dl && !dots) for (long i = dl; i < prec; i++) rb_str_cat(body, "0", 1);
            long blen = RSTRING_LEN(body) + dl;
            if (zero && !left && prec < 0 && width > blen) {
                char fillc = dots ? RSTRING_PTR(digits)[0] : '0';
                for (long i = blen; i < width; i++) rb_str_cat(body, &fillc, 1);
            }
            rb_str_append(body, digits);
            fmt_pad(out, body, width, left, ' ');
            break;
        }
        case 'f': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
            if (c == 'f' && (INTEGER_P(arg) || (!SPECIAL_CONST_P(arg) && BUILTIN_TYPE(arg) == T_RATIONAL)) && BIGNUM_P(arg)) {
                /* inteiro grande em %f: exato */
                VALUE s = rb13_int_to_s(arg, 10);
                if (prec != 0) { rb_str_cat(s, ".", 1); for (long i = 0; i < (prec < 0 ? 6 : prec); i++) rb_str_cat(s, "0", 1); }
                fmt_pad(out, s, width, left, zero ? '0' : ' ');
                break;
            }
            double d = rb_num2dbl(rb_Float(arg));
            if (d != d || d == 1.0 / 0.0 || d == -1.0 / 0.0) {
                const char *t = d != d ? "NaN" : "Inf";
                VALUE s = rb_usascii_str_new_cstr(d < 0 ? "-" : plus ? "+" : space ? " " : "");
                rb_str_cat_cstr(s, t);
                fmt_pad(out, s, width, left, ' ');
                break;
            }
            char spec[32], *q = spec;
            *q++ = '%';
            if (left) *q++ = '-';
            if (plus) *q++ = '+';
            if (space) *q++ = ' ';
            if (sharp) *q++ = '#';
            if (zero) *q++ = '0';
            *q = 0;
            char tail[24];
            if (width >= 0 && prec >= 0) snprintf(tail, sizeof tail, "%ld.%ld%c", width, prec, c);
            else if (width >= 0) snprintf(tail, sizeof tail, "%ld%c", width, c);
            else if (prec >= 0) snprintf(tail, sizeof tail, ".%ld%c", prec, c);
            else snprintf(tail, sizeof tail, "%c", c);
            strcat(spec, tail);
            long cap = (width > 0 ? width : 0) + (prec > 0 ? prec : 0) + 330;
            char *buf = malloc((size_t)cap);
            int n = snprintf(buf, (size_t)cap, spec, d);
            rb_str_cat(out, buf, n);
            free(buf);
            break;
        }
        default:
            rb_raise(rb_eArgError, "malformed format string - %%%c", c);
        }
    }
#undef NEXTARG
    if (posarg >= 0 && argi < argc && hash == Qundef) {
        VALUE *dbg = rb_ruby_debug_ptr();
        if (dbg && RTEST(*dbg)) rb_raise(rb_eArgError, "too many arguments for format string");
        VALUE *vb = rb_ruby_verbose_ptr();
        if (vb && RTEST(*vb)) rb_warn("too many arguments for format string");
    }
    if (FL_TEST(fmt, FL_TAINT)) RBASIC(out)->flags |= FL_TAINT;
    return out;
}
VALUE rb_f_sprintf(int argc, const VALUE *argv) {
    if (argc < 1) rb_raise(rb_eArgError, "too few arguments");
    return rb_str_format(argc - 1, argv + 1, argv[0]);
}
static VALUE f_sprintf(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_f_sprintf(argc, argv); }
static VALUE str_format_m(VALUE s, VALUE arg) {
    VALUE a = rb_check_array_type(arg);
    VALUE argv[64];
    if (!NIL_P(a)) {
        long n = RARRAY_LEN(a);
        VALUE *v = n + 1 <= 64 ? argv : alloca(sizeof(VALUE) * (size_t)(n + 1));
        v[0] = s;
        for (long i = 0; i < n; i++) v[i + 1] = RARRAY_AREF(a, i);
        return rb_str_format((int)n, v + 1, s) ;
    }
    argv[0] = s;
    argv[1] = arg;
    return rb_str_format(1, argv + 1, s);
}

/* ------------------------------------------------------------------ String: métodos */
static rb_encoding *STR_ENC(VALUE s) { return rb_enc_get(s); }
static VALUE str_alloc_m(VALUE klass) { return str_alloc_enc(klass, ENCI_ASCII8BIT); }
static VALUE str_init(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 2);
    VALUE orig = Qundef, opts = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opts = argv[argc - 1]; argc--; }
    if (argc > 0) orig = argv[0];
    if (orig != Qundef) rb_str_replace(self, orig);
    if (!NIL_P(opts)) {
        VALUE e = rb_hash_aref(opts, ID2SYM(rb_intern("encoding")));
        if (!NIL_P(e)) rb_enc_associate(self, rb_to_encoding(e));
        VALUE c = rb_hash_aref(opts, ID2SYM(rb_intern("capacity")));
        if (!NIL_P(c)) str_reserve(self, NUM2LONG(c));
    }
    return self;
}
static VALUE str_s_new_m(int argc, const VALUE *argv, VALUE klass) {
    VALUE s = rb_obj_alloc(klass);
    rb_obj_call_init(s, argc, argv);
    return s;
}
static VALUE str_s_try_convert(VALUE k, VALUE v) { (void)k; return rb_check_string_type(v); }
static VALUE str_eq_m(VALUE a, VALUE b) { return rb_str_equal(a, b); }
static VALUE str_eql_m(VALUE a, VALUE b) { return RB_BOOL(STRING_P(b) && str_eql_raw(a, b)); }
static VALUE str_hash_m(VALUE s) { return LONG2FIX((long)(rb_str_hash(s) >> 1)); }
static VALUE str_cmp_m(VALUE a, VALUE b) {
    if (STRING_P(b)) return INT2FIX(rb_str_cmp(a, b));
    if (!rb_respond_to(b, rb13_id_to_str)) return Qnil;
    VALUE r = rb_check_funcall(b, rb13_id_cmp, 1, &a);
    if (r == Qundef || NIL_P(r)) return Qnil;
    return INT2FIX(-rb_cmpint(r, b, a));
}
VALUE rb_str_plus(VALUE a, VALUE b) {
    b = rb_str_to_str(b);
    rb_encoding *e = rb_enc_check(a, b);
    VALUE r = rb_enc_str_new(NULL, RSTRING_LEN(a) + RSTRING_LEN(b), e);
    memcpy(RSTRING_PTR(r), RSTRING_PTR(a), (size_t)RSTRING_LEN(a));
    memcpy(RSTRING_PTR(r) + RSTRING_LEN(a), RSTRING_PTR(b), (size_t)RSTRING_LEN(b));
    if (FL_TEST(a, FL_TAINT) || FL_TEST(b, FL_TAINT)) RBASIC(r)->flags |= FL_TAINT;
    return r;
}
VALUE rb_str_times(VALUE s, VALUE n) {
    long k = NUM2LONG(n);
    if (k < 0) rb_raise(rb_eArgError, "negative argument");
    long len = RSTRING_LEN(s);
    if (k && len > 0x7fffffff / k) rb_raise(rb_eArgError, "argument too big");
    VALUE r = rb13_str_new_enc_idx(NULL, len * k, rb13_enc_idx_of(s));
    for (long i = 0; i < k; i++) memcpy(RSTRING_PTR(r) + i * len, RSTRING_PTR(s), (size_t)len);
    return r;
}
static VALUE str_concat_m(int argc, const VALUE *argv, VALUE s) {
    rb_str_modify(s);
    if (argc == 1) return rb_str_concat(s, argv[0]);
    VALUE copy = rb_str_dup(s);
    for (int i = 0; i < argc; i++) rb_str_concat(s, argv[i] == s ? copy : argv[i]);
    return s;
}
static VALUE str_prepend(int argc, const VALUE *argv, VALUE s) {
    rb_str_modify(s);
    VALUE pre = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    for (int i = 0; i < argc; i++) rb_str_append(pre, argv[i]);
    rb_str_append(pre, s);
    rb_str_replace(s, pre);
    return s;
}
static VALUE str_length_m(VALUE s) { return rb_str_length(s); }
static VALUE str_bytesize(VALUE s) { return LONG2FIX(RSTRING_LEN(s)); }
static VALUE str_empty(VALUE s) { return RB_BOOL(RSTRING_LEN(s) == 0); }
static VALUE str_to_s(VALUE s) {
    if (rb_obj_class(s) != rb_cString) { VALUE r = rb13_str_new_enc_idx(RSTRING_PTR(s), RSTRING_LEN(s), rb13_enc_idx_of(s)); return r; }
    return s;
}
static VALUE str_inspect_m(VALUE s) { return rb_str_inspect(s); }
static VALUE str_dump_m(VALUE s) { return rb_str_dump(s); }
static VALUE str_intern_m(VALUE s) { return rb_str_intern(s); }
static VALUE str_to_i(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    int base = argc ? NUM2INT(argv[0]) : 10;
    if (base < 0 || base == 1 || base > 36) rb_raise(rb_eArgError, "invalid radix %d", base);
    return rb_str_to_inum(s, base, 0);
}
static VALUE str_to_f(VALUE s) { return DBL2NUM(rb_str_to_dbl(s, 0)); }
static VALUE str_hex(VALUE s) { return rb_str_to_inum(s, 16, 0); }
static VALUE str_oct(VALUE s) { return rb_str_to_inum(s, -8, 0); }
static VALUE str_to_r(VALUE s) {
    /* "1/3", "0.75", "1e2", com sinal; o resto do texto é ignorado */
    const char *p = RSTRING_PTR(s);
    while (*p == ' ' || (*p >= '\t' && *p <= '\r')) p++;
    const char *q = p;
    if (*q == '+' || *q == '-') q++;
    const char *ds = q;
    while ((*q >= '0' && *q <= '9') || *q == '_') q++;
    int has_int = q > ds;
    VALUE num, den = INT2FIX(1);
    if (*q == '.' && q[1] >= '0' && q[1] <= '9') {
        const char *f = ++q;
        while ((*q >= '0' && *q <= '9') || *q == '_') q++;
        VALUE digits = rb_str_new(p, (f - 1) - p);
        rb_str_cat(digits, f, q - f);
        long fl = 0;
        for (const char *t = f; t < q; t++) if (*t != '_') fl++;
        num = rb_str_to_inum(digits, 10, 0);
        den = rb_funcall(INT2FIX(10), rb13_id_pow, 1, LONG2FIX(fl));
    } else if (has_int) {
        num = rb_str_to_inum(rb_str_new(p, q - p), 10, 0);
    } else {
        return rb_rational_new(INT2FIX(0), INT2FIX(1));
    }
    if ((*q | 32) == 'e') {
        const char *e = q + 1;
        if (*e == '+' || *e == '-') e++;
        if (*e >= '0' && *e <= '9') {
            long ex = strtol(q + 1, NULL, 10);
            VALUE pw = rb_funcall(INT2FIX(10), rb13_id_pow, 1, LONG2FIX(ex < 0 ? -ex : ex));
            if (ex < 0) den = rb_funcall(den, '*', 1, pw);
            else num = rb_funcall(num, '*', 1, pw);
            q = e;
            while (*q >= '0' && *q <= '9') q++;
        }
    }
    if (*q == '/' && q[1] >= '0' && q[1] <= '9') {
        const char *d = ++q;
        while ((*q >= '0' && *q <= '9') || *q == '_') q++;
        den = rb_funcall(den, '*', 1, rb_str_to_inum(rb_str_new(d, q - d), 10, 0));
    }
    return rb_rational_new(num, den);
}
static VALUE str_to_c(VALUE s) { return rb_funcall(rb_mKernel, rb_intern("Complex"), 1, s); }

/* índices */
static long str_char_index_to_byte(VALUE s, long ci) { return rb_str_offset(s, ci); }
static VALUE str_aref_impl(VALUE s, VALUE idx) {
    if (FIXNUM_P(idx)) {
        long i = FIX2LONG(idx);
        VALUE r = rb_str_substr(s, i, 1);
        if (!NIL_P(r) && RSTRING_LEN(r) == 0) return Qnil;
        return r;
    }
    if (!SPECIAL_CONST_P(idx) && BUILTIN_TYPE(idx) == T_REGEXP) {
        if (rb_reg_search(idx, s, 0, 0) < 0) return Qnil;
        return rb_reg_nth_match(0, rb_backref_get());
    }
    if (STRING_P(idx)) return str_index(s, idx, 0) >= 0 ? rb_str_dup(idx) : Qnil;
    long beg, len;
    long slen = rb_str_strlen(s);
    VALUE r = rb_range_beg_len(idx, &beg, &len, slen, 0);
    if (r == Qfalse) return rb_str_substr(s, NUM2LONG(idx), 1);
    if (NIL_P(r)) return Qnil;
    return rb_str_substr(s, beg, len);
}
static VALUE str_aref_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    if (argc == 2) {
        if (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) {
            if (rb_reg_search(argv[0], s, 0, 0) < 0) return Qnil;
            VALUE m = rb_backref_get();
            if (SYMBOL_P(argv[1]) || STRING_P(argv[1])) return rb_funcall(m, rb13_id_aref, 1, argv[1]);
            return rb_reg_nth_match(NUM2INT(argv[1]), m);
        }
        long beg = NUM2LONG(argv[0]), len = NUM2LONG(argv[1]);
        return rb_str_substr(s, beg, len);
    }
    if (!FIXNUM_P(argv[0]) && !STRING_P(argv[0]) && !(!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) &&
        !RTEST(rb_obj_is_kind_of(argv[0], rb_cRange)))
        return str_aref_impl(s, rb_to_int(argv[0]));
    return str_aref_impl(s, argv[0]);
}
static void str_splice_bytes(VALUE s, long bbeg, long blen, VALUE val) {
    rb_encoding *e = rb_enc_check(s, val);
    rb_str_modify(s);
    long slen = RSTRING_LEN(s), vlen = RSTRING_LEN(val);
    VALUE vcopy = val == s ? rb_str_dup(val) : val;
    long nlen = slen - blen + vlen;
    if (nlen > str_capa(s)) str_reserve(s, nlen);
    char *p = RSTRING_PTR(s);
    memmove(p + bbeg + vlen, p + bbeg + blen, (size_t)(slen - bbeg - blen));
    memcpy(p + bbeg, RSTRING_PTR(vcopy), (size_t)vlen);
    str_set_len_raw(s, nlen);
    rb13_enc_set_idx(s, rb_enc_to_index(e));
}
VALUE rb_str_update(VALUE s, long beg, long len, VALUE val) {
    if (len < 0) rb_raise(rb_eIndexError, "negative length %ld", len);
    val = rb_str_to_str(val);
    long slen = rb_str_strlen(s);
    if (beg > slen || (beg < 0 && beg + slen < 0)) rb_raise(rb_eIndexError, "index %ld out of string", beg);
    if (beg < 0) beg += slen;
    if (beg + len > slen) len = slen - beg;
    long bb = str_char_index_to_byte(s, beg), be = str_char_index_to_byte(s, beg + len);
    str_splice_bytes(s, bb, be - bb, val);
    return val;
}
static VALUE str_aset_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 2, 3);
    if (argc == 3) {
        if (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) {
            if (rb_reg_search(argv[0], s, 0, 0) < 0) rb_raise(rb_eIndexError, "regexp not matched");
            VALUE m = rb_backref_get();
            int n = NUM2INT(argv[1]);
            long nr = rb13_match_nregs(m);
            if (n < 0) n += (int)nr;
            if (n < 0 || n >= nr) rb_raise(rb_eIndexError, "index %d out of regexp", NUM2INT(argv[1]));
            long b = rb13_match_beg(m, n), e = rb13_match_end(m, n);
            if (b < 0) rb_raise(rb_eIndexError, "regexp group %d not matched", n);
            str_splice_bytes(s, b, e - b, rb_str_to_str(argv[2]));
            return argv[2];
        }
        rb_str_update(s, NUM2LONG(argv[0]), NUM2LONG(argv[1]), argv[2]);
        return argv[2];
    }
    VALUE idx = argv[0], val = argv[1];
    if (FIXNUM_P(idx)) {
        long i = FIX2LONG(idx), slen = rb_str_strlen(s);
        if (i < -slen || i >= slen) rb_raise(rb_eIndexError, "index %ld out of string", i);
        rb_str_update(s, i, 1, val);
        return val;
    }
    if (!SPECIAL_CONST_P(idx) && BUILTIN_TYPE(idx) == T_REGEXP) {
        if (rb_reg_search(idx, s, 0, 0) < 0) rb_raise(rb_eIndexError, "regexp not matched");
        VALUE m = rb_backref_get();
        long b = rb13_match_beg(m, 0), e = rb13_match_end(m, 0);
        str_splice_bytes(s, b, e - b, rb_str_to_str(val));
        return val;
    }
    if (STRING_P(idx)) {
        long b = str_index(s, idx, 0);
        if (b < 0) rb_raise(rb_eIndexError, "string not matched");
        str_splice_bytes(s, b, RSTRING_LEN(idx), rb_str_to_str(val));
        return val;
    }
    long beg, len;
    if (rb_range_beg_len(idx, &beg, &len, rb_str_strlen(s), 2) == Qtrue) { rb_str_update(s, beg, len, val); return val; }
    long i = NUM2LONG(idx);
    rb_str_update(s, i, 1, val);
    return val;
}
static VALUE str_slice_bang(int argc, const VALUE *argv, VALUE s) {
    VALUE r = str_aref_m(argc, argv, s);
    if (NIL_P(r)) return r;
    VALUE empty = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    VALUE a[3];
    for (int i = 0; i < argc; i++) a[i] = argv[i];
    a[argc] = empty;
    str_aset_m(argc + 1, a, s);
    return r;
}
static VALUE str_byteslice(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    long len = RSTRING_LEN(s), beg, n;
    if (argc == 2) { beg = NUM2LONG(argv[0]); n = NUM2LONG(argv[1]); }
    else if (FIXNUM_P(argv[0])) { beg = FIX2LONG(argv[0]); n = 1; if (beg < 0) beg += len; if (beg < 0 || beg >= len) return Qnil; }
    else {
        VALUE r = rb_range_beg_len(argv[0], &beg, &n, len, 0);
        if (NIL_P(r)) return Qnil;
        if (r == Qfalse) { beg = NUM2LONG(argv[0]); n = 1; if (beg < 0) beg += len; if (beg < 0 || beg >= len) return Qnil; }
    }
    if (n < 0) return Qnil;
    if (beg < 0) { beg += len; if (beg < 0) return Qnil; }
    if (beg > len) return Qnil;
    if (beg + n > len) n = len - beg;
    return rb_str_subseq(s, beg, n);
}
static VALUE str_getbyte(VALUE s, VALUE i) {
    long k = NUM2LONG(i), n = RSTRING_LEN(s);
    if (k < 0) k += n;
    if (k < 0 || k >= n) return Qnil;
    return INT2FIX((unsigned char)RSTRING_PTR(s)[k]);
}
static VALUE str_setbyte(VALUE s, VALUE i, VALUE b) {
    long k = NUM2LONG(i), n = RSTRING_LEN(s);
    if (k < -n || k >= n) rb_raise(rb_eIndexError, "index %ld out of string", k);
    if (k < 0) k += n;
    rb_str_modify(s);
    RSTRING_PTR(s)[k] = (char)NUM2LONG(b);
    return b;
}
static VALUE str_index_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    long pos = argc == 2 ? NUM2LONG(argv[1]) : 0;
    long slen = rb_str_strlen(s);
    if (pos < 0) { pos += slen; if (pos < 0) { if (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) rb_backref_set(Qnil); return Qnil; } }
    if (pos > slen) return Qnil;
    long bpos = rb_str_offset(s, pos);
    if (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) {
        long r = rb_reg_search(argv[0], s, bpos, 0);
        return r < 0 ? Qnil : LONG2NUM(rb_str_sublen(s, r));
    }
    VALUE sub = rb_str_to_str(argv[0]);
    long r = str_index(s, sub, bpos);
    return r < 0 ? Qnil : LONG2NUM(rb_str_sublen(s, r));
}
static VALUE str_rindex_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    long slen = rb_str_strlen(s);
    long pos = argc == 2 ? NUM2LONG(argv[1]) : slen;
    if (pos < 0) { pos += slen; if (pos < 0) return Qnil; }
    if (pos > slen) pos = slen;
    long bpos = rb_str_offset(s, pos);
    if (!SPECIAL_CONST_P(argv[0]) && BUILTIN_TYPE(argv[0]) == T_REGEXP) {
        long r = rb_reg_search(argv[0], s, bpos, 1);
        return r < 0 ? Qnil : LONG2NUM(rb_str_sublen(s, r));
    }
    VALUE sub = rb_str_to_str(argv[0]);
    rb_enc_check(s, sub);
    long sl = RSTRING_LEN(sub), n = RSTRING_LEN(s);
    if (bpos + sl > n) bpos = n - sl;
    rb_encoding *e = STR_ENC(s);
    for (long i = bpos; i >= 0; i--) {
        if (!memcmp(RSTRING_PTR(s) + i, RSTRING_PTR(sub), (size_t)sl)) {
            if (e->max_enc_len > 1) {
                const char *h = (const char *)e->left_adjust_char_head((const OnigUChar *)RSTRING_PTR(s), (const OnigUChar *)RSTRING_PTR(s) + i, (const OnigUChar *)RSTRING_END(s), e);
                if (h != RSTRING_PTR(s) + i) continue;
            }
            return LONG2NUM(rb_str_sublen(s, i));
        }
    }
    return Qnil;
}
static VALUE str_include(VALUE s, VALUE sub) { sub = rb_str_to_str(sub); return RB_BOOL(str_index(s, sub, 0) >= 0); }
static VALUE str_start_with(int argc, const VALUE *argv, VALUE s) {
    for (int i = 0; i < argc; i++) {
        VALUE t = argv[i];
        if (!SPECIAL_CONST_P(t) && BUILTIN_TYPE(t) == T_REGEXP) {
            VALUE m = rb13_reg_match_at(t, s, 0, 1);
            if (!NIL_P(m) && rb13_match_beg(m, 0) == 0) return Qtrue;
            continue;
        }
        t = rb_str_to_str(t);
        rb_enc_check(s, t);
        if (RSTRING_LEN(s) >= RSTRING_LEN(t) && !memcmp(RSTRING_PTR(s), RSTRING_PTR(t), (size_t)RSTRING_LEN(t))) return Qtrue;
    }
    return Qfalse;
}
static VALUE str_end_with(int argc, const VALUE *argv, VALUE s) {
    for (int i = 0; i < argc; i++) {
        VALUE t = rb_str_to_str(argv[i]);
        rb_enc_check(s, t);
        long a = RSTRING_LEN(s), b = RSTRING_LEN(t);
        if (a < b) continue;
        const char *p = RSTRING_PTR(s) + a - b;
        rb_encoding *e = STR_ENC(s);
        if ((const char *)e->left_adjust_char_head((const OnigUChar *)RSTRING_PTR(s), (const OnigUChar *)p, (const OnigUChar *)RSTRING_END(s), e) != p) continue;
        if (!memcmp(p, RSTRING_PTR(t), (size_t)b)) return Qtrue;
    }
    return Qfalse;
}
static VALUE str_delete_prefix_bang(VALUE s, VALUE pre) {
    pre = rb_str_to_str(pre);
    rb_str_modify(s);
    if (RTEST(str_start_with(1, &pre, s)) && RSTRING_LEN(pre)) { rb_str_drop_bytes(s, RSTRING_LEN(pre)); return s; }
    return Qnil;
}
static VALUE str_delete_prefix(VALUE s, VALUE pre) { VALUE d = rb_str_dup(s); return NIL_P(str_delete_prefix_bang(d, pre)) ? d : d; }
static VALUE str_delete_suffix_bang(VALUE s, VALUE suf) {
    suf = rb_str_to_str(suf);
    rb_str_modify(s);
    if (RTEST(str_end_with(1, &suf, s)) && RSTRING_LEN(suf)) { str_set_len_raw(s, RSTRING_LEN(s) - RSTRING_LEN(suf)); return s; }
    return Qnil;
}
static VALUE str_delete_suffix(VALUE s, VALUE suf) { VALUE d = rb_str_dup(s); str_delete_suffix_bang(d, suf); return d; }

/* caixa */
#define CM_UP 0x2000
#define CM_DOWN 0x4000
#define CM_TITLE 0x8000
#define CM_FOLD 0x80000
#define CM_ASCII 0x400000
#define CM_MODIFIED 0x40000
static unsigned casemap_opts(int argc, const VALUE *argv, unsigned flags) {
    for (int i = 0; i < argc; i++) {
        if (!SYMBOL_P(argv[i])) rb_raise(rb_eArgError, "invalid option");
        const char *n = rb_id2name(rb_sym2id(argv[i]));
        if (!strcmp(n, "ascii")) flags |= CM_ASCII;
        else if (!strcmp(n, "turkic") || !strcmp(n, "lithuanian")) continue;
        else if (!strcmp(n, "fold")) { if ((flags & (CM_UP | CM_DOWN)) == CM_DOWN) flags |= CM_FOLD; else rb_raise(rb_eArgError, "option :fold only allowed for downcasing"); }
        else rb_raise(rb_eArgError, "invalid option: %s", n);
    }
    return flags;
}
static VALUE str_casemap(VALUE s, unsigned flags, int *modified) {
    rb_encoding *e = STR_ENC(s);
    long n = RSTRING_LEN(s);
    VALUE r = rb13_str_new_enc_idx(NULL, n * 3 + 8, rb13_enc_idx_of(s));
    const OnigUChar *p = (const OnigUChar *)RSTRING_PTR(s), *end = p + n;
    OnigUChar *to = (OnigUChar *)RSTRING_PTR(r), *to_end = to + n * 3 + 8;
    OnigCaseFoldType f = flags;
    int len = e->case_map(&f, &p, end, to, to_end, e);
    rb_str_set_len(r, len);
    *modified = (f & CM_MODIFIED) != 0;
    return r;
}
#define CASE_FUNCS(name, fl)                                                                       \
    static VALUE str_##name(int argc, const VALUE *argv, VALUE s) {                                \
        int m;                                                                                     \
        return str_casemap(s, casemap_opts(argc, argv, fl), &m);                                   \
    }                                                                                              \
    static VALUE str_##name##_bang(int argc, const VALUE *argv, VALUE s) {                         \
        rb_str_modify(s);                                                                          \
        int m;                                                                                     \
        VALUE r = str_casemap(s, casemap_opts(argc, argv, fl), &m);                                \
        if (!m) return Qnil;                                                                       \
        rb_str_replace(s, r);                                                                      \
        return s;                                                                                  \
    }
CASE_FUNCS(upcase, CM_UP)
CASE_FUNCS(downcase, CM_DOWN)
CASE_FUNCS(swapcase, CM_UP | CM_DOWN)
CASE_FUNCS(capitalize, CM_TITLE)
static VALUE str_casecmp(VALUE a, VALUE b) {
    VALUE t = rb_check_string_type(b);
    if (NIL_P(t)) { if (SYMBOL_P(b)) return Qnil; rb_raise(rb_eTypeError, "no implicit conversion of %s into String", rb_obj_classname(b)); }
    if (!rb_enc_compatible(a, t)) return Qnil;
    long la = RSTRING_LEN(a), lb = RSTRING_LEN(t);
    int r = rb_memcicmp(RSTRING_PTR(a), RSTRING_PTR(t), la < lb ? la : lb);
    if (r) return INT2FIX(r);
    return INT2FIX(la < lb ? -1 : la > lb);
}
static VALUE str_casecmp_p(VALUE a, VALUE b) {
    VALUE t = rb_check_string_type(b);
    if (NIL_P(t)) { if (SYMBOL_P(b)) return Qnil; rb_raise(rb_eTypeError, "no implicit conversion of %s into String", rb_obj_classname(b)); }
    if (!rb_enc_compatible(a, t)) return Qnil;
    int m;
    VALUE x = str_casemap(a, CM_DOWN | CM_FOLD, &m), y = str_casemap(t, CM_DOWN | CM_FOLD, &m);
    return RB_BOOL(RSTRING_LEN(x) == RSTRING_LEN(y) && !memcmp(RSTRING_PTR(x), RSTRING_PTR(y), (size_t)RSTRING_LEN(x)));
}

/* espaços e quebras */
static int is_ascii_space(int c) { return c == ' ' || (c >= '\t' && c <= '\r') || c == 0; }
static long lstrip_off(VALUE s) {
    const char *p = RSTRING_PTR(s), *e = RSTRING_END(s), *q = p;
    rb_encoding *en = STR_ENC(s);
    while (q < e) {
        int n;
        int c = rb_enc_ascget(q, e, &n, en);
        if (c < 0 || !(is_ascii_space(c) && c != 0)) break;
        q += n;
    }
    return q - p;
}
static long rstrip_off(VALUE s) {
    const char *p = RSTRING_PTR(s), *e = RSTRING_END(s);
    rb_encoding *en = STR_ENC(s);
    if (!rb13_enc_ascii_compat(rb_enc_to_index(en))) return RSTRING_LEN(s);
    while (e > p && is_ascii_space((unsigned char)e[-1])) e--;
    return e - p;
}
static VALUE str_lstrip(VALUE s) { long o = lstrip_off(s); return rb_str_subseq(s, o, RSTRING_LEN(s) - o); }
static VALUE str_rstrip(VALUE s) { return rb_str_subseq(s, 0, rstrip_off(s)); }
static VALUE str_strip(VALUE s) {
    long o = lstrip_off(s), e = rstrip_off(s);
    if (e < o) e = o;
    return rb_str_subseq(s, o, e - o);
}
static VALUE str_lstrip_bang(VALUE s) { rb_str_modify(s); long o = lstrip_off(s); if (!o) return Qnil; rb_str_drop_bytes(s, o); return s; }
static VALUE str_rstrip_bang(VALUE s) { rb_str_modify(s); long e = rstrip_off(s); if (e == RSTRING_LEN(s)) return Qnil; str_set_len_raw(s, e); return s; }
static VALUE str_strip_bang(VALUE s) {
    VALUE a = str_lstrip_bang(s), b = str_rstrip_bang(s);
    return NIL_P(a) && NIL_P(b) ? Qnil : s;
}
static long chomp_len(VALUE s, VALUE rs) {
    long len = RSTRING_LEN(s);
    const char *p = RSTRING_PTR(s);
    if (len == 0) return 0;
    if (rs == Qundef || (STRING_P(rs) && RSTRING_LEN(rs) == 1 && RSTRING_PTR(rs)[0] == '\n')) {
        if (p[len - 1] == '\n') { len--; if (len > 0 && p[len - 1] == '\r') len--; }
        else if (p[len - 1] == '\r') len--;
        return len;
    }
    if (NIL_P(rs)) return len;
    rs = rb_str_to_str(rs);
    long rl = RSTRING_LEN(rs);
    if (rl == 0) {
        while (len > 0 && p[len - 1] == '\n') { len--; if (len > 0 && p[len - 1] == '\r') len--; }
        return len;
    }
    if (rl <= len && !memcmp(p + len - rl, RSTRING_PTR(rs), (size_t)rl)) return len - rl;
    return len;
}
static VALUE str_chomp(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    return rb_str_subseq(s, 0, chomp_len(s, argc ? argv[0] : Qundef));
}
static VALUE str_chomp_bang(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    rb_str_modify(s);
    long n = chomp_len(s, argc ? argv[0] : Qundef);
    if (n == RSTRING_LEN(s)) return Qnil;
    str_set_len_raw(s, n);
    return s;
}
static long chop_len(VALUE s) {
    long len = RSTRING_LEN(s);
    if (!len) return 0;
    const char *p = RSTRING_PTR(s);
    if (len >= 2 && p[len - 1] == '\n' && p[len - 2] == '\r') return len - 2;
    rb_encoding *e = STR_ENC(s);
    const char *h = (const char *)e->left_adjust_char_head((const OnigUChar *)p, (const OnigUChar *)(p + len - 1), (const OnigUChar *)(p + len), e);
    return h - p;
}
static VALUE str_chop(VALUE s) { return rb_str_subseq(s, 0, chop_len(s)); }
static VALUE str_chop_bang(VALUE s) { rb_str_modify(s); if (!RSTRING_LEN(s)) return Qnil; str_set_len_raw(s, chop_len(s)); return s; }
static VALUE str_chr(VALUE s) { return rb_str_substr(s, 0, 1); }
static VALUE str_clear(VALUE s) { rb_str_modify(s); str_set_len_raw(s, 0); return s; }
static VALUE str_replace_m(VALUE s, VALUE t) { rb_str_modify(s); return rb_str_replace(s, t); }
static VALUE str_init_copy(VALUE s, VALUE t) { if (s == t) return s; rb_str_modify(s); return rb_str_replace(s, t); }
static VALUE str_insert(VALUE s, VALUE idx, VALUE t) {
    long pos = NUM2LONG(idx);
    if (pos == -1) return rb_str_append(s, t);
    if (pos < 0) pos++;
    rb_str_update(s, pos, 0, t);
    return s;
}

/* iteração */
static VALUE str_each_char(VALUE s) {
    RETURN_ENUMERATOR(s, 0, NULL);
    rb_encoding *e = STR_ENC(s);
    for (long i = 0; i < RSTRING_LEN(s);) {
        int n = rb13_mbclen(RSTRING_PTR(s) + i, RSTRING_END(s), e);
        rb_yield(rb_str_subseq(s, i, n));
        i += n;
    }
    return s;
}
static VALUE str_chars(VALUE s) {
    VALUE a = rb_ary_new();
    rb_encoding *e = STR_ENC(s);
    for (long i = 0; i < RSTRING_LEN(s);) {
        int n = rb13_mbclen(RSTRING_PTR(s) + i, RSTRING_END(s), e);
        rb_ary_push(a, rb_str_subseq(s, i, n));
        i += n;
    }
    if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i)); return s; }
    return a;
}
static VALUE str_each_byte(VALUE s) {
    RETURN_ENUMERATOR(s, 0, NULL);
    for (long i = 0; i < RSTRING_LEN(s); i++) rb_yield(INT2FIX((unsigned char)RSTRING_PTR(s)[i]));
    return s;
}
static VALUE str_bytes(VALUE s) {
    VALUE a = rb_ary_new_capa(RSTRING_LEN(s));
    for (long i = 0; i < RSTRING_LEN(s); i++) rb_ary_push(a, INT2FIX((unsigned char)RSTRING_PTR(s)[i]));
    if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i)); return s; }
    return a;
}
static VALUE str_codepoints(VALUE s) {
    VALUE a = rb_ary_new();
    rb_encoding *e = STR_ENC(s);
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    while (p < end) {
        int n;
        unsigned c = rb_enc_codepoint_len(p, end, &n, e);
        rb_ary_push(a, UINT2NUM(c));
        p += n;
    }
    if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i)); return s; }
    return a;
}
static VALUE str_each_codepoint(VALUE s) { RETURN_ENUMERATOR(s, 0, NULL); return str_codepoints(s); }
static VALUE lines_impl(int argc, const VALUE *argv, VALUE s, int yield) {
    VALUE rs = rb_rs;
    int chomp = 0;
    if (argc > 0 && HASH_P(argv[argc - 1])) { chomp = RTEST(rb_hash_aref(argv[argc - 1], ID2SYM(rb_intern("chomp")))); argc--; }
    if (argc > 0) rs = argv[0];
    VALUE a = yield ? Qnil : rb_ary_new();
    VALUE orig = rb_str_new_frozen(s);
    const char *p = RSTRING_PTR(orig);
    long len = RSTRING_LEN(orig), i = 0;
#define EMIT(beg, n, keep) do { VALUE l = rb_str_subseq(orig, beg, n); if (chomp) l = rb_str_subseq(orig, beg, chomp_len(l, rs == rb_rs ? Qundef : rs) ); \
        if (yield) rb_yield(l); else rb_ary_push(a, l); } while (0)
    if (NIL_P(rs)) { if (len) EMIT(0, len, 0); return yield ? s : a; }
    rs = rb_str_to_str(rs);
    long rl = RSTRING_LEN(rs);
    int para = rl == 0;
    const char *sep = para ? "\n\n" : RSTRING_PTR(rs);
    if (para) rl = 2;
    while (i < len) {
        long j = -1;
        for (long k = i; k + rl <= len; k++) if (p[k] == sep[0] && !memcmp(p + k, sep, (size_t)rl)) { j = k; break; }
        if (j < 0) { EMIT(i, len - i, 0); break; }
        long stop = j + rl;
        if (para) while (stop < len && p[stop] == '\n') stop++;
        if (para && chomp) { VALUE l = rb_str_subseq(orig, i, j - i); if (yield) rb_yield(l); else rb_ary_push(a, l); }
        else if (chomp) { VALUE l = rb_str_subseq(orig, i, j - i); if (rl == 1 && sep[0] == '\n' && j > i && p[j - 1] == '\r') l = rb_str_subseq(orig, i, j - i - 1); if (yield) rb_yield(l); else rb_ary_push(a, l); }
        else EMIT(i, stop - i, 1);
        i = stop;
    }
#undef EMIT
    return yield ? s : a;
}
static VALUE str_each_line(int argc, const VALUE *argv, VALUE s) {
    RETURN_ENUMERATOR(s, argc, argv);
    return lines_impl(argc, argv, s, 1);
}
static VALUE str_lines(int argc, const VALUE *argv, VALUE s) {
    if (rb_block_given_p()) return lines_impl(argc, argv, s, 1);
    return lines_impl(argc, argv, s, 0);
}
static VALUE str_upto(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    RETURN_ENUMERATOR(s, argc, argv);
    VALUE last = rb_str_to_str(argv[0]);
    int excl = argc > 1 && RTEST(argv[1]);
    /* números em texto: "1".upto("10") */
    long ls = RSTRING_LEN(s), ll = RSTRING_LEN(last);
    int alld = ls > 0 && ll > 0;
    for (long i = 0; i < ls && alld; i++) if (RSTRING_PTR(s)[i] < '0' || RSTRING_PTR(s)[i] > '9') alld = 0;
    for (long i = 0; i < ll && alld; i++) if (RSTRING_PTR(last)[i] < '0' || RSTRING_PTR(last)[i] > '9') alld = 0;
    if (alld && ls <= 18 && ll <= 18) {
        long a = strtol(RSTRING_PTR(s), NULL, 10), b = strtol(RSTRING_PTR(last), NULL, 10);
        for (long i = a; excl ? i < b : i <= b; i++) {
            char buf[32];
            int n = snprintf(buf, sizeof buf, "%0*ld", (int)ls, i);
            rb_yield(rb_usascii_str_new(buf, n));
        }
        return s;
    }
    if (ls == 1 && ll == 1 && rb13_str_asciionly(s) && rb13_str_asciionly(last)) {
        unsigned char a = (unsigned char)RSTRING_PTR(s)[0], b = (unsigned char)RSTRING_PTR(last)[0];
        if (a > b || (excl && a == b)) return s;
        for (unsigned c = a; excl ? c < b : c <= b; c++) { char ch = (char)c; rb_yield(rb13_str_new_enc_idx(&ch, 1, rb13_enc_idx_of(s))); }
        return s;
    }
    int n = rb_str_cmp(s, last);
    if (n > 0 || (excl && n == 0)) return s;
    VALUE cur = s;
    for (;;) {
        VALUE nx = rb_str_succ(cur);
        if (excl && rb_str_equal(cur, last) == Qtrue) break;
        rb_yield(cur);
        if (!excl && rb_str_equal(cur, last) == Qtrue) break;
        if (RSTRING_LEN(cur) > RSTRING_LEN(last) || RSTRING_LEN(nx) == 0) break;
        cur = nx;
    }
    return s;
}

/* succ */
VALUE rb_str_succ(VALUE orig) {
    VALUE s = rb13_str_new_enc_idx(RSTRING_PTR(orig), RSTRING_LEN(orig), rb13_enc_idx_of(orig));
    long n = RSTRING_LEN(s);
    if (n == 0) return s;
    char *p = RSTRING_PTR(s);
    long i, last_alnum = -1;
    for (i = n - 1; i >= 0; i--) {
        unsigned char c = (unsigned char)p[i];
        if ((c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z')) { last_alnum = i; break; }
    }
    if (last_alnum < 0) {
        /* sem alfanuméricos: incrementa o último byte com vai-um */
        for (i = n - 1; i >= 0; i--) {
            unsigned char c = (unsigned char)p[i];
            if (c != 0xff) { p[i] = (char)(c + 1); return s; }
            p[i] = 0;
        }
        char one = 1;
        VALUE r = rb13_str_new_enc_idx(&one, 1, rb13_enc_idx_of(s));
        rb_str_append(r, s);
        return r;
    }
    i = last_alnum;
    for (;;) {
        unsigned char c = (unsigned char)p[i];
        char carry = 0;
        if (c == 'z') { p[i] = 'a'; carry = 'a'; }
        else if (c == 'Z') { p[i] = 'A'; carry = 'A'; }
        else if (c == '9') { p[i] = '0'; carry = '1'; }
        else { p[i] = (char)(c + 1); return s; }
        /* procura o alfanumérico anterior (pulando não-alfanuméricos) */
        long j = i - 1;
        while (j >= 0) {
            unsigned char d = (unsigned char)p[j];
            if ((d >= '0' && d <= '9') || ((d | 32) >= 'a' && (d | 32) <= 'z')) break;
            j--;
        }
        if (j < 0) {
            VALUE r = rb13_str_new_enc_idx(p, i, rb13_enc_idx_of(s));
            rb_str_cat(r, &carry, 1);
            rb_str_cat(r, p + i, n - i);
            return r;
        }
        i = j;
    }
}
static VALUE str_succ_bang(VALUE s) { rb_str_modify(s); rb_str_replace(s, rb_str_succ(s)); return s; }

/* justificação */
static VALUE str_justify(int argc, const VALUE *argv, VALUE s, int jfy) {
    rb13_check_arity(argc, 1, 2);
    long w = NUM2LONG(argv[0]);
    VALUE pad = argc > 1 ? rb_str_to_str(argv[1]) : rb_usascii_str_new(" ", 1);
    if (RSTRING_LEN(pad) == 0) rb_raise(rb_eArgError, "zero width padding");
    rb_enc_check(s, pad);
    long len = rb_str_strlen(s);
    if (w <= len) return rb_str_dup(s);
    long total = w - len, lp = jfy == 'l' ? 0 : jfy == 'r' ? total : total / 2, rp = total - lp;
    long pl = rb_str_strlen(pad);
    VALUE r = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    for (long i = 0; i < lp; i++) rb_str_append(r, rb_str_substr(pad, i % pl, 1));
    rb_str_append(r, s);
    for (long i = 0; i < rp; i++) rb_str_append(r, rb_str_substr(pad, i % pl, 1));
    return r;
}
static VALUE str_ljust(int argc, const VALUE *argv, VALUE s) { return str_justify(argc, argv, s, 'l'); }
static VALUE str_rjust(int argc, const VALUE *argv, VALUE s) { return str_justify(argc, argv, s, 'r'); }
static VALUE str_center(int argc, const VALUE *argv, VALUE s) { return str_justify(argc, argv, s, 'c'); }

/* reverse, ord, sum */
static VALUE str_reverse(VALUE s) {
    rb_encoding *e = STR_ENC(s);
    long n = RSTRING_LEN(s);
    VALUE r = rb13_str_new_enc_idx(NULL, n, rb13_enc_idx_of(s));
    char *dst = RSTRING_PTR(r) + n;
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    while (p < end) {
        int k = rb13_mbclen(p, end, e);
        dst -= k;
        memcpy(dst, p, (size_t)k);
        p += k;
    }
    return r;
}
static VALUE str_reverse_bang(VALUE s) { rb_str_modify(s); rb_str_replace(s, str_reverse(s)); return s; }
static VALUE str_ord(VALUE s) {
    if (!RSTRING_LEN(s)) rb_raise(rb_eArgError, "empty string");
    return UINT2NUM(rb_enc_codepoint_len(RSTRING_PTR(s), RSTRING_END(s), NULL, STR_ENC(s)));
}
static VALUE str_sum(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    int bits = argc ? NUM2INT(argv[0]) : 16;
    unsigned long long t = 0;
    for (long i = 0; i < RSTRING_LEN(s); i++) t += (unsigned char)RSTRING_PTR(s)[i];
    if (bits > 0 && bits < 64) t &= (1ULL << bits) - 1;
    return rb_ull2inum(t);
}

/* tr, delete, squeeze, count (conjuntos de caracteres por código) */
typedef struct { unsigned lo, hi; } trrange;
typedef struct { trrange *r; int n, cap, neg; } trset;
static void trset_add(trset *t, unsigned lo, unsigned hi) {
    if (t->n == t->cap) { t->cap = t->cap ? t->cap * 2 : 8; t->r = realloc(t->r, sizeof(trrange) * (size_t)t->cap); }
    t->r[t->n].lo = lo;
    t->r[t->n].hi = hi;
    t->n++;
}
static unsigned *str_cps(VALUE s, long *n) {
    rb_encoding *e = STR_ENC(s);
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    unsigned *a = malloc(sizeof(unsigned) * (size_t)(RSTRING_LEN(s) + 1));
    long k = 0;
    while (p < end) {
        int l = rb_enc_precise_mbclen(p, end, e);
        if (l <= 0) { a[k++] = (unsigned char)*p; p++; continue; }
        a[k++] = e->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)end, e);
        p += l;
    }
    *n = k;
    return a;
}
static void trset_parse(trset *t, VALUE spec, int allow_neg) {
    long n;
    unsigned *c = str_cps(spec, &n);
    long i = 0;
    t->neg = 0;
    if (allow_neg && n > 1 && c[0] == '^') { t->neg = 1; i = 1; }
    while (i < n) {
        unsigned a = c[i];
        if (a == '\\' && i + 1 < n) { a = c[++i]; }
        if (i + 2 < n && c[i + 1] == '-') {
            unsigned b = c[i + 2];
            if (b == '\\' && i + 3 < n) { b = c[i + 3]; i++; }
            if (a > b) {
                free(c);
                rb_raise(rb_eArgError, "invalid range \"%c-%c\" in string transliteration", (int)a, (int)b);
            }
            trset_add(t, a, b);
            i += 3;
            continue;
        }
        trset_add(t, a, a);
        i++;
    }
    free(c);
}
static int trset_has(const trset *t, unsigned c) {
    int in = 0;
    for (int i = 0; i < t->n; i++) if (c >= t->r[i].lo && c <= t->r[i].hi) { in = 1; break; }
    return t->neg ? !in : in;
}
static int multi_has(trset *sets, int n, unsigned c) {
    for (int i = 0; i < n; i++) if (!trset_has(&sets[i], c)) return 0;
    return 1;
}
static trset *parse_sets(int argc, const VALUE *argv) {
    if (argc < 1) rb_raise(rb_eArgError, "wrong number of arguments (given 0, expected 1+)");
    trset *s = calloc((size_t)argc, sizeof(trset));
    for (int i = 0; i < argc; i++) trset_parse(&s[i], rb_str_to_str(argv[i]), 1);
    return s;
}
static void free_sets(trset *s, int n) { for (int i = 0; i < n; i++) free(s[i].r); free(s); }
static VALUE str_count(int argc, const VALUE *argv, VALUE s) {
    trset *sets = parse_sets(argc, argv);
    long n, k = 0;
    unsigned *c = str_cps(s, &n);
    for (long i = 0; i < n; i++) if (multi_has(sets, argc, c[i])) k++;
    free(c);
    free_sets(sets, argc);
    return LONG2FIX(k);
}
static VALUE str_delete_core(int argc, const VALUE *argv, VALUE s, int *changed) {
    trset *sets = parse_sets(argc, argv);
    rb_encoding *e = STR_ENC(s);
    VALUE r = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    *changed = 0;
    while (p < end) {
        int l = rb13_mbclen(p, end, e);
        unsigned c = rb_enc_precise_mbclen(p, end, e) > 0 ? e->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)end, e) : (unsigned char)*p;
        if (multi_has(sets, argc, c)) *changed = 1;
        else rb_str_cat(r, p, l);
        p += l;
    }
    free_sets(sets, argc);
    return r;
}
static VALUE str_delete(int argc, const VALUE *argv, VALUE s) { int ch; return str_delete_core(argc, argv, s, &ch); }
static VALUE str_delete_bang(int argc, const VALUE *argv, VALUE s) {
    rb_str_modify(s);
    int ch;
    VALUE r = str_delete_core(argc, argv, s, &ch);
    if (!ch) return Qnil;
    rb_str_replace(s, r);
    return s;
}
static VALUE str_squeeze_core(int argc, const VALUE *argv, VALUE s, int *changed) {
    trset *sets = argc ? parse_sets(argc, argv) : NULL;
    rb_encoding *e = STR_ENC(s);
    VALUE r = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    unsigned prev = 0xFFFFFFFFu;
    *changed = 0;
    while (p < end) {
        int l = rb13_mbclen(p, end, e);
        unsigned c = rb_enc_precise_mbclen(p, end, e) > 0 ? e->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)end, e) : (unsigned char)*p;
        if (c == prev && (!sets || multi_has(sets, argc, c))) *changed = 1;
        else rb_str_cat(r, p, l);
        prev = c;
        p += l;
    }
    if (sets) free_sets(sets, argc);
    return r;
}
static VALUE str_squeeze(int argc, const VALUE *argv, VALUE s) { int ch; return str_squeeze_core(argc, argv, s, &ch); }
static VALUE str_squeeze_bang(int argc, const VALUE *argv, VALUE s) {
    rb_str_modify(s);
    int ch;
    VALUE r = str_squeeze_core(argc, argv, s, &ch);
    if (!ch) return Qnil;
    rb_str_replace(s, r);
    return s;
}
static VALUE tr_core(VALUE s, VALUE from, VALUE to, int sflag, int *changed) {
    from = rb_str_to_str(from);
    to = rb_str_to_str(to);
    trset fs = {0}, ts = {0};
    trset_parse(&fs, from, 1);
    trset_parse(&ts, to, 0);
    /* lista dos códigos do 'to' (expandida) */
    long tn = 0;
    for (int i = 0; i < ts.n; i++) tn += (long)(ts.r[i].hi - ts.r[i].lo + 1);
    rb_encoding *e = STR_ENC(s);
    VALUE r = rb13_str_new_enc_idx(NULL, 0, rb_enc_to_index(rb_enc_check(s, to)));
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    unsigned last = 0xFFFFFFFFu;
    int last_tr = 0;
    *changed = 0;
    while (p < end) {
        int l = rb13_mbclen(p, end, e);
        unsigned c = rb_enc_precise_mbclen(p, end, e) > 0 ? e->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)end, e) : (unsigned char)*p;
        int hit = trset_has(&fs, c);
        if (!hit) { rb_str_cat(r, p, l); last_tr = 0; p += l; continue; }
        unsigned out;
        if (tn == 0) { *changed = 1; p += l; continue; }   /* tr com 'to' vazio apaga */
        if (fs.neg) {
            out = ts.r[ts.n - 1].hi;
        } else {
            long pos = 0, found = -1;
            for (int i = 0; i < fs.n && found < 0; i++) {
                if (c >= fs.r[i].lo && c <= fs.r[i].hi) found = pos + (long)(c - fs.r[i].lo);
                pos += (long)(fs.r[i].hi - fs.r[i].lo + 1);
            }
            if (found >= tn) found = tn - 1;
            long k = 0;
            out = ts.r[ts.n - 1].hi;
            for (int i = 0; i < ts.n; i++) {
                long sz = (long)(ts.r[i].hi - ts.r[i].lo + 1);
                if (found < k + sz) { out = ts.r[i].lo + (unsigned)(found - k); break; }
                k += sz;
            }
        }
        if (out != c) *changed = 1;
        if (sflag && last_tr && last == out) { *changed = 1; p += l; continue; }
        rb13_str_append_cp(r, out);
        last = out;
        last_tr = 1;
        p += l;
    }
    free(fs.r);
    free(ts.r);
    return r;
}
static VALUE str_tr(VALUE s, VALUE a, VALUE b) { int ch; return tr_core(s, a, b, 0, &ch); }
static VALUE str_tr_s(VALUE s, VALUE a, VALUE b) { int ch; return tr_core(s, a, b, 1, &ch); }
static VALUE str_tr_bang(VALUE s, VALUE a, VALUE b) { rb_str_modify(s); int ch; VALUE r = tr_core(s, a, b, 0, &ch); if (!ch) return Qnil; rb_str_replace(s, r); return s; }
static VALUE str_tr_s_bang(VALUE s, VALUE a, VALUE b) { rb_str_modify(s); int ch; VALUE r = tr_core(s, a, b, 1, &ch); if (!ch) return Qnil; rb_str_replace(s, r); return s; }

/* split, partition */
VALUE rb_str_split(VALUE s, const char *sep) {
    VALUE a[1] = {rb_str_new_cstr(sep)};
    return rb_funcallv(s, rb_intern("split"), 1, a);
}
static VALUE str_split_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 2);
    VALUE spat = argc > 0 ? argv[0] : Qnil;
    long lim = 0;
    int limited = 0;
    if (argc > 1) { lim = NUM2LONG(argv[1]); if (lim > 0) limited = 1; if (lim == 1) { VALUE a = rb_ary_new(); if (RSTRING_LEN(s)) rb_ary_push(a, rb_str_dup(s)); return a; } }
    if (NIL_P(spat) && !NIL_P(rb_fs)) spat = rb_fs;
    VALUE res = rb_ary_new();
    long len = RSTRING_LEN(s), beg = 0, count = 0;
    const char *p = RSTRING_PTR(s);
    rb_encoding *e = STR_ENC(s);
    int awk = NIL_P(spat) || (STRING_P(spat) && RSTRING_LEN(spat) == 1 && RSTRING_PTR(spat)[0] == ' ');
    if (awk) {
        long i = 0;
        int skip = 1;
        long start = 0;
        while (i < len) {
            int n;
            int c = rb_enc_ascget(p + i, p + len, &n, e);
            if (c < 0) n = rb13_mbclen(p + i, p + len, e);
            int sp = c >= 0 && is_ascii_space(c) && c != 0;
            if (skip) { if (sp) { i += n; start = i; continue; } skip = 0; start = i; }
            if (sp) {
                rb_ary_push(res, rb_str_subseq(s, start, i - start));
                count++;
                skip = 1;
                if (limited && count == lim - 1) {
                    i += n;
                    while (i < len && is_ascii_space((unsigned char)p[i]) && p[i]) i++;
                    start = i;
                    if (i <= len) { rb_ary_push(res, rb_str_subseq(s, start, len - start)); }
                    goto done_nokeep;
                }
            }
            i += n;
        }
        if (!skip) rb_ary_push(res, rb_str_subseq(s, start, len - start));
        else if (lim < 0 && len && (start < len || 1)) rb_ary_push(res, rb_str_subseq(s, len, 0));
    done_nokeep:
        goto trim;
    }
    if (STRING_P(spat)) {
        rb_enc_check(s, spat);
        long sl = RSTRING_LEN(spat);
        if (sl == 0) {
            long i = 0;
            while (i < len) {
                if (limited && count == lim - 1) break;
                int n = rb13_mbclen(p + i, p + len, e);
                rb_ary_push(res, rb_str_subseq(s, i, n));
                count++;
                i += n;
            }
            beg = i;
            if (beg < len || lim < 0) rb_ary_push(res, rb_str_subseq(s, beg, len - beg));
            goto trim;
        }
        for (;;) {
            if (limited && count == lim - 1) break;
            long r = str_index(s, spat, beg);
            if (r < 0) break;
            rb_ary_push(res, rb_str_subseq(s, beg, r - beg));
            count++;
            beg = r + sl;
        }
        rb_ary_push(res, rb_str_subseq(s, beg, len - beg));
        goto trim;
    }
    /* regexp */
    {
        long start = 0;
        int last_null = 0;
        for (;;) {
            if (limited && count == lim - 1) break;
            VALUE m = rb13_reg_match_at(spat, s, start, 1);
            if (NIL_P(m)) break;
            long mb = rb13_match_beg(m, 0), me = rb13_match_end(m, 0);
            if (mb == me) {
                if (mb >= len) break;
                if (mb == beg && last_null == 0 && mb == start) {
                    /* casamento vazio: avança um caractere */
                    int n = rb13_mbclen(p + start, p + len, e);
                    if (start == beg && mb == beg) {
                        if (beg + n > len) break;
                        rb_ary_push(res, rb_str_subseq(s, beg, n));
                        count++;
                        beg = start = beg + n;
                        goto caps;
                    }
                }
                start = mb + rb13_mbclen(p + mb, p + len, e);
                rb_ary_push(res, rb_str_subseq(s, beg, mb - beg));
                count++;
                beg = mb;
                last_null = 1;
                if (mb == beg) { }
            } else {
                rb_ary_push(res, rb_str_subseq(s, beg, mb - beg));
                count++;
                beg = start = me;
                last_null = 0;
            }
        caps:;
            long nr = rb13_match_nregs(m);
            for (long g = 1; g < nr; g++) {
                long gb = rb13_match_beg(m, (int)g);
                if (gb < 0) continue;
                rb_ary_push(res, rb_str_subseq(s, gb, rb13_match_end(m, (int)g) - gb));
            }
            if (start > len) break;
        }
        if (len > 0 && (lim != 0 || len > beg || lim < 0)) rb_ary_push(res, rb_str_subseq(s, beg, len - beg));
        else if (len > beg) rb_ary_push(res, rb_str_subseq(s, beg, len - beg));
    }
trim:
    if (lim == 0) while (RARRAY_LEN(res) > 0 && RSTRING_LEN(RARRAY_AREF(res, RARRAY_LEN(res) - 1)) == 0) rb_ary_pop(res);
    if (rb_block_given_p()) { for (long i = 0; i < RARRAY_LEN(res); i++) rb_yield(RARRAY_AREF(res, i)); return s; }
    return res;
}
static VALUE str_partition(VALUE s, VALUE sep) {
    long b, n;
    if (!SPECIAL_CONST_P(sep) && BUILTIN_TYPE(sep) == T_REGEXP) {
        VALUE m = rb13_reg_match_at(sep, s, 0, 1);
        if (NIL_P(m)) return rb_ary_new_from_args(3, rb_str_dup(s), rb_usascii_str_new(0, 0), rb_usascii_str_new(0, 0));
        b = rb13_match_beg(m, 0);
        n = rb13_match_end(m, 0) - b;
    } else {
        sep = rb_str_to_str(sep);
        b = str_index(s, sep, 0);
        if (b < 0) return rb_ary_new_from_args(3, rb_str_dup(s), rb_usascii_str_new(0, 0), rb_usascii_str_new(0, 0));
        n = RSTRING_LEN(sep);
    }
    return rb_ary_new_from_args(3, rb_str_subseq(s, 0, b), rb_str_subseq(s, b, n), rb_str_subseq(s, b + n, RSTRING_LEN(s) - b - n));
}
static VALUE str_rpartition(VALUE s, VALUE sep) {
    long b, n;
    if (!SPECIAL_CONST_P(sep) && BUILTIN_TYPE(sep) == T_REGEXP) {
        long r = rb_reg_search(sep, s, RSTRING_LEN(s), 1);
        if (r < 0) return rb_ary_new_from_args(3, rb_usascii_str_new(0, 0), rb_usascii_str_new(0, 0), rb_str_dup(s));
        VALUE m = rb_backref_get();
        b = rb13_match_beg(m, 0);
        n = rb13_match_end(m, 0) - b;
    } else {
        VALUE a[1] = {sep};
        VALUE r = str_rindex_m(1, a, s);
        if (NIL_P(r)) return rb_ary_new_from_args(3, rb_usascii_str_new(0, 0), rb_usascii_str_new(0, 0), rb_str_dup(s));
        b = rb_str_offset(s, NUM2LONG(r));
        n = RSTRING_LEN(rb_str_to_str(sep));
    }
    return rb_ary_new_from_args(3, rb_str_subseq(s, 0, b), rb_str_subseq(s, b, n), rb_str_subseq(s, b + n, RSTRING_LEN(s) - b - n));
}

/* sub / gsub / scan / match */
static VALUE get_pat(VALUE pat) {
    if (!SPECIAL_CONST_P(pat) && BUILTIN_TYPE(pat) == T_REGEXP) return pat;
    VALUE s = rb_check_string_type(pat);
    if (NIL_P(s)) rb_raise(rb_eTypeError, "wrong argument type %s (expected Regexp)", rb_obj_classname(pat));
    return rb_reg_new_str(rb_reg_quote(s), 0);
}
static VALUE sub_core(int argc, const VALUE *argv, VALUE s, int global, int bang) {
    VALUE repl = Qnil, hash = Qnil;
    int blk = 0;
    if (argc == 1) {
        if (!rb_block_given_p()) {
            if (global) return rb13_enumeratorize(s, rb_intern(bang ? "gsub!" : "gsub"), argc, argv);
            rb_error_arity(argc, 2, 2);
        }
        blk = 1;
    } else if (argc == 2) {
        hash = rb_check_hash_type(argv[1]);
        if (NIL_P(hash)) repl = rb_str_to_str(argv[1]);
    } else {
        rb_error_arity(argc, 1, 2);
    }
    VALUE pat = get_pat(argv[0]);
    if (bang) rb_str_modify(s);
    VALUE src = bang ? rb_str_dup(s) : s;
    VALUE out = Qnil;
    long len = RSTRING_LEN(src), pos = 0, last = 0;
    rb_encoding *e = STR_ENC(src);
    int any = 0;
    for (;;) {
        VALUE m = rb13_reg_match_at(pat, src, pos, 1);
        if (NIL_P(m)) break;
        any = 1;
        if (NIL_P(out)) out = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(src));
        long mb = rb13_match_beg(m, 0), me = rb13_match_end(m, 0);
        VALUE val;
        if (blk) {
            val = rb_obj_as_string(rb_yield(rb_reg_nth_match(0, m)));
            rb_backref_set(m);
            if (bang && rb_str_hash_cmp(s, src)) rb_raise(rb_eRuntimeError, "string modified");
        } else if (!NIL_P(hash)) {
            val = rb_obj_as_string(rb_hash_aref(hash, rb_reg_nth_match(0, m)));
        } else {
            val = rb13_reg_regsub(repl, src, m);
        }
        rb_str_cat(out, RSTRING_PTR(src) + last, mb - last);
        rb_str_append(out, val);
        last = me;
        if (!global) break;
        if (mb == me) {
            if (me >= len) break;
            int n = rb13_mbclen(RSTRING_PTR(src) + me, RSTRING_END(src), e);
            rb_str_cat(out, RSTRING_PTR(src) + me, n);
            last = me + n;
            pos = me + n;
        } else {
            pos = me;
        }
        if (pos > len) break;
    }
    if (!any) {
        if (bang) return Qnil;
        return rb_str_dup(s);
    }
    if (last < len) rb_str_cat(out, RSTRING_PTR(src) + last, len - last);
    if (bang) { rb_str_replace(s, out); return s; }
    RBASIC(out)->klass = rb_obj_class(s);
    return out;
}
static VALUE str_sub(int argc, const VALUE *argv, VALUE s) { return sub_core(argc, argv, s, 0, 0); }
static VALUE str_sub_bang(int argc, const VALUE *argv, VALUE s) { return sub_core(argc, argv, s, 0, 1); }
static VALUE str_gsub(int argc, const VALUE *argv, VALUE s) { return sub_core(argc, argv, s, 1, 0); }
static VALUE str_gsub_bang(int argc, const VALUE *argv, VALUE s) { return sub_core(argc, argv, s, 1, 1); }
static VALUE str_scan(VALUE s, VALUE pat) {
    pat = get_pat(pat);
    VALUE res = rb_block_given_p() ? Qnil : rb_ary_new();
    long pos = 0, len = RSTRING_LEN(s);
    VALUE src = rb_str_new_frozen(s);
    rb_encoding *e = STR_ENC(s);
    VALUE lastm = Qnil;
    for (;;) {
        VALUE m = rb13_reg_match_at(pat, src, pos, 1);
        if (NIL_P(m)) break;
        lastm = m;
        long mb = rb13_match_beg(m, 0), me = rb13_match_end(m, 0);
        VALUE item;
        long nr = rb13_match_nregs(m);
        if (nr <= 1) item = rb_reg_nth_match(0, m);
        else {
            item = rb_ary_new();
            for (long g = 1; g < nr; g++) rb_ary_push(item, rb_reg_nth_match((int)g, m));
        }
        if (NIL_P(res)) { rb_yield(item); rb_backref_set(m); }
        else rb_ary_push(res, item);
        if (mb == me) {
            if (me >= len) break;
            pos = me + rb13_mbclen(RSTRING_PTR(src) + me, RSTRING_END(src), e);
        } else pos = me;
        if (pos > len) break;
    }
    if (!NIL_P(lastm)) rb_backref_set(lastm);
    return NIL_P(res) ? s : res;
}
static VALUE str_match_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    VALUE re = get_pat(argv[0]);
    VALUE a[2] = {s, argc > 1 ? argv[1] : Qnil};
    VALUE m = rb_funcallv(re, rb_intern("match"), argc, a);
    if (!NIL_P(m) && rb_block_given_p()) return rb_yield(m);
    return m;
}
static VALUE str_match_p(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 1, 2);
    VALUE re = get_pat(argv[0]);
    long pos = argc > 1 ? NUM2LONG(argv[1]) : 0;
    if (pos < 0) pos += rb_str_strlen(s);
    if (pos < 0 || pos > rb_str_strlen(s)) return Qfalse;
    return RB_BOOL(!NIL_P(rb13_reg_match_at(re, s, rb_str_offset(s, pos), 0)));
}
static VALUE str_match_op(VALUE s, VALUE x) {
    if (STRING_P(x)) rb_raise(rb_eTypeError, "type mismatch: String given");
    if (!SPECIAL_CONST_P(x) && BUILTIN_TYPE(x) == T_REGEXP) {
        long r = rb_reg_search(x, s, 0, 0);
        return r < 0 ? Qnil : LONG2NUM(rb_str_sublen(s, r));
    }
    return rb_funcall(x, rb13_id_match, 1, s);
}

/* codificação */
static VALUE str_encoding(VALUE s) { return rb_obj_encoding(s); }
static VALUE str_force_encoding(VALUE s, VALUE e) {
    rb13_check_frozen(s);
    rb_enc_associate(s, rb_to_encoding(e));
    return s;
}
static VALUE str_b(VALUE s) { VALUE r = rb_str_dup(s); rb13_enc_set_idx(r, ENCI_ASCII8BIT); return r; }
static VALUE str_valid_encoding(VALUE s) { return RB_BOOL(rb_enc_str_coderange(s) != ENC_CODERANGE_BROKEN); }
static VALUE str_ascii_only(VALUE s) { return RB_BOOL(rb13_enc_ascii_compat(rb13_enc_idx_of(s)) && rb13_str_asciionly(s)); }
static VALUE encode_core(int argc, const VALUE *argv, VALUE s) {
    VALUE opts = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opts = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 0, 2);
    int to = argc > 0 ? rb_enc_to_index(rb_to_encoding(argv[0])) : -1;
    int from = argc > 1 ? rb_enc_to_index(rb_to_encoding(argv[1])) : rb13_enc_idx_of(s);
    if (to < 0) {
        rb_encoding *ie = rb_default_internal_encoding();
        to = ie ? rb_enc_to_index(ie) : from;
        if (!ie && NIL_P(opts)) return rb_str_dup(s);
    }
    VALUE ecopts = Qnil;
    int flags = rb_econv_prepare_options(opts, &ecopts, 0);
    VALUE repl = Qnil;
    if (!NIL_P(ecopts)) repl = rb_hash_aref(ecopts, ID2SYM(rb_intern("replace")));
    if (!NIL_P(opts)) {
        VALUE fb = rb_hash_aref(opts, ID2SYM(rb_intern("fallback")));
        if (!NIL_P(fb)) {
            /* fallback: chamado para cada caractere indefinido */
            VALUE out = rb13_str_new_enc_idx(NULL, 0, to);
            rb_encoding *fe = rb_enc_from_index(from);
            const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
            while (p < end) {
                int n = rb13_mbclen(p, end, fe);
                VALUE ch = rb13_str_new_enc_idx(p, n, from);
                int err;
                VALUE c = rb13_str_conv(ch, from, to, flags, Qnil, &err);
                if (err) {
                    VALUE r = HASH_P(fb) ? rb_hash_aref(fb, ch) : rb_respond_to(fb, rb13_id_call) ? rb_funcall(fb, rb13_id_call, 1, ch) : rb_funcall(fb, rb13_id_aref, 1, ch);
                    if (NIL_P(r)) c = rb13_str_conv(ch, from, to, flags, Qnil, NULL);
                    else c = rb13_str_conv(rb_str_to_str(r), rb13_enc_idx_of(r), to, flags, Qnil, NULL);
                }
                rb_str_buf_append(out, c);
                p += n;
            }
            return out;
        }
    }
    VALUE src = s;
    if (from != rb13_enc_idx_of(s)) { src = rb_str_dup(s); rb13_enc_set_idx(src, from); }
    return rb13_str_conv(src, from, to, flags, repl, NULL);
}
static VALUE str_encode_m(int argc, const VALUE *argv, VALUE s) { return encode_core(argc, argv, s); }
static VALUE str_encode_bang(int argc, const VALUE *argv, VALUE s) {
    rb13_check_frozen(s);
    VALUE r = encode_core(argc, argv, s);
    rb_str_modify(s);
    rb_str_replace(s, r);
    return s;
}
VALUE rb_str_scrub(VALUE s, VALUE repl) {
    rb_encoding *e = STR_ENC(s);
    if (rb_enc_str_coderange(s) != ENC_CODERANGE_BROKEN) return Qnil;
    int unicode = (e->flags & ONIGENC_FLAG_UNICODE) != 0;
    VALUE rep = NIL_P(repl) ? Qnil : rb_str_to_str(repl);
    VALUE out = rb13_str_new_enc_idx(NULL, 0, rb13_enc_idx_of(s));
    const char *p = RSTRING_PTR(s), *end = RSTRING_END(s);
    int blk = NIL_P(rep) && rb_block_given_p();
    while (p < end) {
        int n = rb_enc_precise_mbclen(p, end, e);
        if (n > 0) { rb_str_cat(out, p, n); p += n; continue; }
        /* sequência inválida: junta os bytes que não começam caractere válido */
        const char *q = p + 1;
        if (n < -1) q = end;
        else {
            int want = rb_enc_precise_mbclen(p, p + e->max_enc_len < end ? p + e->max_enc_len : end, e);
            (void)want;
            while (q < end && q - p < e->max_enc_len && ((unsigned char)*q & 0xc0) == 0x80 && unicode && rb_enc_precise_mbclen(p, q + 1, e) < -1) q++;
        }
        VALUE r;
        if (blk) r = rb_str_to_str(rb_yield(rb13_str_new_enc_idx(p, q - p, rb13_enc_idx_of(s))));
        else if (!NIL_P(rep)) r = rep;
        else if (unicode) { r = rb_utf8_str_new("\xEF\xBF\xBD", 3); if (rb13_enc_idx_of(s) != ENCI_UTF8 && rb13_enc_idx_of(s) != ENCI_UTF8MAC) r = rb13_str_conv(r, ENCI_UTF8, rb13_enc_idx_of(s), 0, Qnil, NULL); }
        else r = rb_usascii_str_new("?", 1);
        rb_str_cat(out, RSTRING_PTR(r), RSTRING_LEN(r));
        p = q;
    }
    return out;
}
static VALUE str_scrub_m(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    VALUE r = rb_str_scrub(s, argc ? argv[0] : Qnil);
    return NIL_P(r) ? rb_str_dup(s) : r;
}
static VALUE str_scrub_bang(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    rb_str_modify(s);
    VALUE r = rb_str_scrub(s, argc ? argv[0] : Qnil);
    if (!NIL_P(r)) rb_str_replace(s, r);
    return s;
}
static VALUE str_unicode_normalize(int argc, const VALUE *argv, VALUE s) {
    /* sem as tabelas de decomposição do Unicode: o texto ASCII já está normalizado em todas as formas; o resto,
     * como no Ruby sem o unicode_normalize/tables.rb carregado, dá erro de carga */
    rb13_check_arity(argc, 0, 1);
    int idx = rb13_enc_idx_of(s);
    if (!is_unicode_idx(idx)) rb_raise(rb_eEncCompatError, "Unicode Normalization not appropriate for %s", rb_enc_from_index(idx)->name);
    if (rb13_str_asciionly(s)) return rb_str_dup(s);
    rb_raise(rb_eLoadError, "cannot load such file -- unicode_normalize/tables.rb");
}
static VALUE str_freeze_m(VALUE s) { return rb_str_freeze(s); }
static VALUE str_uplus(VALUE s) { return OBJ_FROZEN(s) ? rb_str_dup(s) : s; }
static VALUE str_uminus(VALUE s) { return str_fstring(s); }
static VALUE str_crypt(VALUE s, VALUE salt) {
    /* o crypt(3) DES não existe no libSystem do mOS: o mesmo que o macOS faz sem suporte (Errno::ENOSYS) */
    (void)s;
    salt = rb_str_to_str(salt);
    if (RSTRING_LEN(salt) < 2) rb_raise(rb_eArgError, "salt too short (need >=2 bytes)");
    rb_syserr_fail(78, "crypt");
}
static VALUE str_each_grapheme(VALUE s) { return str_each_char(s); }
static VALUE str_grapheme_clusters(VALUE s) { return str_chars(s); }

/* ------------------------------------------------------------------ Symbol */
static VALUE sym_to_s(VALUE s) { return rb_sym_to_s(s); }
static VALUE sym_name(VALUE s) { return rb_sym2str(s); }
static VALUE sym_to_sym(VALUE s) { return s; }
static VALUE sym_inspect_m(VALUE s) { return rb13_sym_inspect(s); }
static VALUE sym_to_proc_m(VALUE s) { return rb13_sym_to_proc(rb_sym2id(s)); }
static VALUE sym_cmp(VALUE a, VALUE b) { if (!SYMBOL_P(b)) return Qnil; return INT2FIX(rb_str_cmp(rb_sym2str(a), rb_sym2str(b))); }
static VALUE sym_casecmp(VALUE a, VALUE b) { if (!SYMBOL_P(b)) return Qnil; return str_casecmp(rb_sym2str(a), rb_sym2str(b)); }
static VALUE sym_casecmp_p(VALUE a, VALUE b) { if (!SYMBOL_P(b)) return Qnil; return str_casecmp_p(rb_sym2str(a), rb_sym2str(b)); }
static VALUE sym_length(VALUE s) { return rb_str_length(rb_sym2str(s)); }
static VALUE sym_empty(VALUE s) { return RB_BOOL(RSTRING_LEN(rb_sym2str(s)) == 0); }
static VALUE sym_encoding(VALUE s) { return rb_obj_encoding(rb_sym2str(s)); }
static VALUE sym_succ(VALUE s) { return rb_str_intern(rb_str_succ(rb_sym2str(s))); }
static VALUE sym_aref(int argc, const VALUE *argv, VALUE s) { return str_aref_m(argc, argv, rb_sym2str(s)); }
static VALUE sym_match(VALUE s, VALUE x) { return str_match_op(rb_sym2str(s), x); }
static VALUE sym_match_m(int argc, const VALUE *argv, VALUE s) { return str_match_m(argc, argv, rb_sym2str(s)); }
static VALUE sym_match_p(int argc, const VALUE *argv, VALUE s) { return str_match_p(argc, argv, rb_sym2str(s)); }
static VALUE sym_start_with(int argc, const VALUE *argv, VALUE s) { return str_start_with(argc, argv, rb_sym2str(s)); }
static VALUE sym_end_with(int argc, const VALUE *argv, VALUE s) { return str_end_with(argc, argv, rb_sym2str(s)); }
#define SYM_CASE(name) static VALUE sym_##name(int argc, const VALUE *argv, VALUE s) { return rb_str_intern(str_##name(argc, argv, rb_sym2str(s))); }
SYM_CASE(upcase)
SYM_CASE(downcase)
SYM_CASE(swapcase)
SYM_CASE(capitalize)
static VALUE sym_s_all(VALUE k) { (void)k; return rb_sym_all_symbols(); }
static VALUE sym_eq(VALUE a, VALUE b) { return RB_BOOL(a == b); }
static VALUE sym_hash(VALUE a) { return LONG2FIX((long)(st_hash_uint(st_hash_start(0x5b), (st_index_t)a) >> 2)); }

/* ------------------------------------------------------------------ registro */
void rb13_init_string(void) {
    VALUE S = rb_cString = rb_define_class("String", rb_cObject);
    rb_include_module(S, rb_mComparable);
    rb_define_alloc_func(S, str_alloc_m);
    rb_define_singleton_method(S, "new", (VALUE(*)())str_s_new_m, -1);
    rb_define_singleton_method(S, "try_convert", (VALUE(*)())str_s_try_convert, 1);
    rb_define_private_method(S, "initialize", (VALUE(*)())str_init, -1);
    rb_define_method(S, "initialize_copy", (VALUE(*)())str_init_copy, 1);
    rb_define_method(S, "replace", (VALUE(*)())str_replace_m, 1);
    rb_define_method(S, "==", (VALUE(*)())str_eq_m, 1);
    rb_define_method(S, "===", (VALUE(*)())str_eq_m, 1);
    rb_define_method(S, "eql?", (VALUE(*)())str_eql_m, 1);
    rb_define_method(S, "hash", (VALUE(*)())str_hash_m, 0);
    rb_define_method(S, "<=>", (VALUE(*)())str_cmp_m, 1);
    rb_define_method(S, "+", (VALUE(*)())rb_str_plus, 1);
    rb_define_method(S, "*", (VALUE(*)())rb_str_times, 1);
    rb_define_method(S, "%", (VALUE(*)())str_format_m, 1);
    rb_define_method(S, "[]", (VALUE(*)())str_aref_m, -1);
    rb_define_method(S, "slice", (VALUE(*)())str_aref_m, -1);
    rb_define_method(S, "[]=", (VALUE(*)())str_aset_m, -1);
    rb_define_method(S, "slice!", (VALUE(*)())str_slice_bang, -1);
    rb_define_method(S, "byteslice", (VALUE(*)())str_byteslice, -1);
    rb_define_method(S, "getbyte", (VALUE(*)())str_getbyte, 1);
    rb_define_method(S, "setbyte", (VALUE(*)())str_setbyte, 2);
    rb_define_method(S, "insert", (VALUE(*)())str_insert, 2);
    rb_define_method(S, "length", (VALUE(*)())str_length_m, 0);
    rb_define_method(S, "size", (VALUE(*)())str_length_m, 0);
    rb_define_method(S, "bytesize", (VALUE(*)())str_bytesize, 0);
    rb_define_method(S, "empty?", (VALUE(*)())str_empty, 0);
    rb_define_method(S, "to_s", (VALUE(*)())str_to_s, 0);
    rb_define_method(S, "to_str", (VALUE(*)())str_to_s, 0);
    rb_define_method(S, "inspect", (VALUE(*)())str_inspect_m, 0);
    rb_define_method(S, "dump", (VALUE(*)())str_dump_m, 0);
    rb_define_method(S, "to_sym", (VALUE(*)())str_intern_m, 0);
    rb_define_method(S, "intern", (VALUE(*)())str_intern_m, 0);
    rb_define_method(S, "to_i", (VALUE(*)())str_to_i, -1);
    rb_define_method(S, "to_f", (VALUE(*)())str_to_f, 0);
    rb_define_method(S, "to_r", (VALUE(*)())str_to_r, 0);
    rb_define_method(S, "to_c", (VALUE(*)())str_to_c, 0);
    rb_define_method(S, "hex", (VALUE(*)())str_hex, 0);
    rb_define_method(S, "oct", (VALUE(*)())str_oct, 0);
    rb_define_method(S, "concat", (VALUE(*)())str_concat_m, -1);
    rb_define_method(S, "<<", (VALUE(*)())rb_str_concat, 1);
    rb_define_method(S, "prepend", (VALUE(*)())str_prepend, -1);
    rb_define_method(S, "index", (VALUE(*)())str_index_m, -1);
    rb_define_method(S, "rindex", (VALUE(*)())str_rindex_m, -1);
    rb_define_method(S, "include?", (VALUE(*)())str_include, 1);
    rb_define_method(S, "start_with?", (VALUE(*)())str_start_with, -1);
    rb_define_method(S, "end_with?", (VALUE(*)())str_end_with, -1);
    rb_define_method(S, "delete_prefix", (VALUE(*)())str_delete_prefix, 1);
    rb_define_method(S, "delete_prefix!", (VALUE(*)())str_delete_prefix_bang, 1);
    rb_define_method(S, "delete_suffix", (VALUE(*)())str_delete_suffix, 1);
    rb_define_method(S, "delete_suffix!", (VALUE(*)())str_delete_suffix_bang, 1);
    rb_define_method(S, "upcase", (VALUE(*)())str_upcase, -1);
    rb_define_method(S, "upcase!", (VALUE(*)())str_upcase_bang, -1);
    rb_define_method(S, "downcase", (VALUE(*)())str_downcase, -1);
    rb_define_method(S, "downcase!", (VALUE(*)())str_downcase_bang, -1);
    rb_define_method(S, "swapcase", (VALUE(*)())str_swapcase, -1);
    rb_define_method(S, "swapcase!", (VALUE(*)())str_swapcase_bang, -1);
    rb_define_method(S, "capitalize", (VALUE(*)())str_capitalize, -1);
    rb_define_method(S, "capitalize!", (VALUE(*)())str_capitalize_bang, -1);
    rb_define_method(S, "casecmp", (VALUE(*)())str_casecmp, 1);
    rb_define_method(S, "casecmp?", (VALUE(*)())str_casecmp_p, 1);
    rb_define_method(S, "strip", (VALUE(*)())str_strip, 0);
    rb_define_method(S, "lstrip", (VALUE(*)())str_lstrip, 0);
    rb_define_method(S, "rstrip", (VALUE(*)())str_rstrip, 0);
    rb_define_method(S, "strip!", (VALUE(*)())str_strip_bang, 0);
    rb_define_method(S, "lstrip!", (VALUE(*)())str_lstrip_bang, 0);
    rb_define_method(S, "rstrip!", (VALUE(*)())str_rstrip_bang, 0);
    rb_define_method(S, "chomp", (VALUE(*)())str_chomp, -1);
    rb_define_method(S, "chomp!", (VALUE(*)())str_chomp_bang, -1);
    rb_define_method(S, "chop", (VALUE(*)())str_chop, 0);
    rb_define_method(S, "chop!", (VALUE(*)())str_chop_bang, 0);
    rb_define_method(S, "chr", (VALUE(*)())str_chr, 0);
    rb_define_method(S, "clear", (VALUE(*)())str_clear, 0);
    rb_define_method(S, "each_char", (VALUE(*)())str_each_char, 0);
    rb_define_method(S, "chars", (VALUE(*)())str_chars, 0);
    rb_define_method(S, "each_byte", (VALUE(*)())str_each_byte, 0);
    rb_define_method(S, "bytes", (VALUE(*)())str_bytes, 0);
    rb_define_method(S, "codepoints", (VALUE(*)())str_codepoints, 0);
    rb_define_method(S, "each_codepoint", (VALUE(*)())str_each_codepoint, 0);
    rb_define_method(S, "each_grapheme_cluster", (VALUE(*)())str_each_grapheme, 0);
    rb_define_method(S, "grapheme_clusters", (VALUE(*)())str_grapheme_clusters, 0);
    rb_define_method(S, "each_line", (VALUE(*)())str_each_line, -1);
    rb_define_method(S, "lines", (VALUE(*)())str_lines, -1);
    rb_define_method(S, "upto", (VALUE(*)())str_upto, -1);
    rb_define_method(S, "succ", (VALUE(*)())rb_str_succ, 0);
    rb_define_method(S, "next", (VALUE(*)())rb_str_succ, 0);
    rb_define_method(S, "succ!", (VALUE(*)())str_succ_bang, 0);
    rb_define_method(S, "next!", (VALUE(*)())str_succ_bang, 0);
    rb_define_method(S, "ljust", (VALUE(*)())str_ljust, -1);
    rb_define_method(S, "rjust", (VALUE(*)())str_rjust, -1);
    rb_define_method(S, "center", (VALUE(*)())str_center, -1);
    rb_define_method(S, "reverse", (VALUE(*)())str_reverse, 0);
    rb_define_method(S, "reverse!", (VALUE(*)())str_reverse_bang, 0);
    rb_define_method(S, "ord", (VALUE(*)())str_ord, 0);
    rb_define_method(S, "sum", (VALUE(*)())str_sum, -1);
    rb_define_method(S, "count", (VALUE(*)())str_count, -1);
    rb_define_method(S, "delete", (VALUE(*)())str_delete, -1);
    rb_define_method(S, "delete!", (VALUE(*)())str_delete_bang, -1);
    rb_define_method(S, "squeeze", (VALUE(*)())str_squeeze, -1);
    rb_define_method(S, "squeeze!", (VALUE(*)())str_squeeze_bang, -1);
    rb_define_method(S, "tr", (VALUE(*)())str_tr, 2);
    rb_define_method(S, "tr!", (VALUE(*)())str_tr_bang, 2);
    rb_define_method(S, "tr_s", (VALUE(*)())str_tr_s, 2);
    rb_define_method(S, "tr_s!", (VALUE(*)())str_tr_s_bang, 2);
    rb_define_method(S, "split", (VALUE(*)())str_split_m, -1);
    rb_define_method(S, "partition", (VALUE(*)())str_partition, 1);
    rb_define_method(S, "rpartition", (VALUE(*)())str_rpartition, 1);
    rb_define_method(S, "sub", (VALUE(*)())str_sub, -1);
    rb_define_method(S, "sub!", (VALUE(*)())str_sub_bang, -1);
    rb_define_method(S, "gsub", (VALUE(*)())str_gsub, -1);
    rb_define_method(S, "gsub!", (VALUE(*)())str_gsub_bang, -1);
    rb_define_method(S, "scan", (VALUE(*)())str_scan, 1);
    rb_define_method(S, "match", (VALUE(*)())str_match_m, -1);
    rb_define_method(S, "match?", (VALUE(*)())str_match_p, -1);
    rb_define_method(S, "=~", (VALUE(*)())str_match_op, 1);
    rb_define_method(S, "encoding", (VALUE(*)())str_encoding, 0);
    rb_define_method(S, "force_encoding", (VALUE(*)())str_force_encoding, 1);
    rb_define_method(S, "b", (VALUE(*)())str_b, 0);
    rb_define_method(S, "valid_encoding?", (VALUE(*)())str_valid_encoding, 0);
    rb_define_method(S, "ascii_only?", (VALUE(*)())str_ascii_only, 0);
    rb_define_method(S, "encode", (VALUE(*)())str_encode_m, -1);
    rb_define_method(S, "encode!", (VALUE(*)())str_encode_bang, -1);
    rb_define_method(S, "scrub", (VALUE(*)())str_scrub_m, -1);
    rb_define_method(S, "scrub!", (VALUE(*)())str_scrub_bang, -1);
    rb_define_method(S, "unicode_normalize", (VALUE(*)())str_unicode_normalize, -1);
    rb_define_method(S, "freeze", (VALUE(*)())str_freeze_m, 0);
    rb_define_method(S, "+@", (VALUE(*)())str_uplus, 0);
    rb_define_method(S, "-@", (VALUE(*)())str_uminus, 0);
    rb_define_method(S, "crypt", (VALUE(*)())str_crypt, 1);
    rb_define_global_function("sprintf", (VALUE(*)())f_sprintf, -1);
    rb_define_global_function("format", (VALUE(*)())f_sprintf, -1);

    VALUE Y = rb_cSymbol = rb_define_class("Symbol", rb_cObject);
    rb_include_module(Y, rb_mComparable);
    rb_undef_alloc_func(Y);
    rb_undef_method(RBASIC(Y)->klass, "new");
    rb_define_singleton_method(Y, "all_symbols", (VALUE(*)())sym_s_all, 0);
    rb_define_method(Y, "==", (VALUE(*)())sym_eq, 1);
    rb_define_method(Y, "===", (VALUE(*)())sym_eq, 1);
    rb_define_method(Y, "hash", (VALUE(*)())sym_hash, 0);
    rb_define_method(Y, "to_s", (VALUE(*)())sym_to_s, 0);
    rb_define_method(Y, "id2name", (VALUE(*)())sym_to_s, 0);
    rb_define_method(Y, "name", (VALUE(*)())sym_name, 0);
    rb_define_method(Y, "to_sym", (VALUE(*)())sym_to_sym, 0);
    rb_define_method(Y, "inspect", (VALUE(*)())sym_inspect_m, 0);
    rb_define_method(Y, "to_proc", (VALUE(*)())sym_to_proc_m, 0);
    rb_define_method(Y, "<=>", (VALUE(*)())sym_cmp, 1);
    rb_define_method(Y, "casecmp", (VALUE(*)())sym_casecmp, 1);
    rb_define_method(Y, "casecmp?", (VALUE(*)())sym_casecmp_p, 1);
    rb_define_method(Y, "length", (VALUE(*)())sym_length, 0);
    rb_define_method(Y, "size", (VALUE(*)())sym_length, 0);
    rb_define_method(Y, "empty?", (VALUE(*)())sym_empty, 0);
    rb_define_method(Y, "encoding", (VALUE(*)())sym_encoding, 0);
    rb_define_method(Y, "succ", (VALUE(*)())sym_succ, 0);
    rb_define_method(Y, "next", (VALUE(*)())sym_succ, 0);
    rb_define_method(Y, "[]", (VALUE(*)())sym_aref, -1);
    rb_define_method(Y, "slice", (VALUE(*)())sym_aref, -1);
    rb_define_method(Y, "=~", (VALUE(*)())sym_match, 1);
    rb_define_method(Y, "match", (VALUE(*)())sym_match_m, -1);
    rb_define_method(Y, "match?", (VALUE(*)())sym_match_p, -1);
    rb_define_method(Y, "start_with?", (VALUE(*)())sym_start_with, -1);
    rb_define_method(Y, "end_with?", (VALUE(*)())sym_end_with, -1);
    rb_define_method(Y, "upcase", (VALUE(*)())sym_upcase, -1);
    rb_define_method(Y, "downcase", (VALUE(*)())sym_downcase, -1);
    rb_define_method(Y, "swapcase", (VALUE(*)())sym_swapcase, -1);
    rb_define_method(Y, "capitalize", (VALUE(*)())sym_capitalize, -1);

    rb_fs = Qnil;
    rb_rs = rb_default_rs = rb_str_freeze(rb_usascii_str_new("\n", 1));
    rb_output_fs = rb_output_rs = Qnil;
    rb_gc_register_address(&rb_fs);
    rb_gc_register_address(&rb_rs);
    rb_gc_register_address(&rb_default_rs);
    rb_gc_register_address(&rb_output_fs);
    rb_gc_register_address(&rb_output_rs);
    rb_define_hooked_variable("$;", &rb_fs, 0, (void (*)())rb_str_setter);
    rb_define_hooked_variable("$-F", &rb_fs, 0, (void (*)())rb_str_setter);
    rb_define_hooked_variable("$/", &rb_rs, 0, (void (*)())rb_str_setter);
    rb_define_hooked_variable("$-0", &rb_rs, 0, (void (*)())rb_str_setter);
    rb_define_hooked_variable("$,", &rb_output_fs, 0, (void (*)())rb_str_setter);
    rb_define_hooked_variable("$\\", &rb_output_rs, 0, (void (*)())rb_str_setter);
}
