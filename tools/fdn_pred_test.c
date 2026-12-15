/* Teste de host do núcleo do NSPredicate/NSExpression e do KVC de coleção (fdn_pred_core.c, fdn_kvc_core.c).
 * Lê os mesmos casos que o tools/fdn_pred_oraculo.m roda na Foundation do macOS e imprime as linhas no mesmo
 * formato; o tools/fdn_pred_hosttest.sh compara as duas saídas.
 *   cc -O1 -DMOS_HOST_TEST -I userland/libsystem tools/fdn_pred_test.c userland/libsystem/fdn_pred_core.c \
 *      userland/libsystem/fdn_kvc_core.c userland/libsystem/fdn_decimal_core.c -lm -o fdn_pred_test
 *   ./fdn_pred_test tools/fdn_pred_casos.txt
 * Os valores são um modelo pequeno de objetos (número, string, array, set, ordered set, dicionário, data,
 * NSNull) com o comportamento de KVC, isEqual: e compare: da Foundation. MATCHES usa o regex POSIX do host
 * (os casos usam só padrões em que ICU e POSIX concordam). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <regex.h>
#include "fdn_pred_core.h"

typedef struct mv {
    int kind;
    fnum_t n;
    char *s;
    struct mv **it;     /* itens; no dicionário, os valores */
    struct mv **keys;
    size_t cnt;
    double date;        /* desde a data de referência */
} mv;

#define REF1970 978307200.0
static mv NULLV = { FV_NULL, {0}, 0, 0, 0, 0, 0 };
static mv TRUEV = { FV_BOOL, { FN_INT, 1, 1, 1, {0} }, 0, 0, 0, 0, 0 };
static mv FALSEV = { FV_BOOL, { FN_INT, 0, 0, 0, {0} }, 0, 0, 0, 0, 0 };

static mv *mnew(int k) { mv *v = calloc(1, sizeof *v); v->kind = k; return v; }
static mv *mstr(const char *s, size_t n) { mv *v = mnew(FV_STR); v->s = malloc(n + 1); memcpy(v->s, s, n); v->s[n] = 0; return v; }
static mv *mnum(const fnum_t *n) { mv *v = mnew(FV_NUM); v->n = *n; return v; }
static mv *mint(long long i) { fnum_t n = { FN_INT, i, 0, (double)i, {0} }; return mnum(&n); }

/* ---------------------------------------------------------------- ops */
static int k_kind(fv_t v) { return ((mv *)v)->kind; }
static int k_num(fv_t v, fnum_t *o) { mv *m = v; if (m->kind != FV_NUM && m->kind != FV_BOOL) return 0; *o = m->n; return 1; }
static double ndbl(const fnum_t *n) {
    switch (n->type) {
    case FN_INT: return (double)n->i;
    case FN_UINT: return (double)n->u;
    case FN_DEC: return fdn_dec_to_double(&n->dec);
    default: return n->d;
    }
}
static int k_num_dec(fv_t v, nsdec_t *o) {
    mv *m = v;
    if (m->kind == FV_NUM || m->kind == FV_BOOL) {
        if (m->n.type == FN_DEC) *o = m->n.dec;
        else if (m->n.type == FN_INT) fdn_dec_from_i64(o, m->n.i);
        else if (m->n.type == FN_UINT) fdn_dec_from_u64(o, m->n.u, 0, 0);
        else fdn_dec_from_double(o, m->n.d);
        return 1;
    }
    if (m->kind == FV_STR) {   /* -[NSString decimalValue]: o que não for número dá NaN */
        if (!fdn_dec_parse(o, m->s, ".")) fdn_dec_nan(o);
        return 1;
    }
    return 0;
}
static const char *k_utf8(fv_t v) { return ((mv *)v)->s; }
static double k_date(fv_t v) { return ((mv *)v)->date; }
static size_t k_count(fv_t v) { return ((mv *)v)->cnt; }
static fv_t k_at(fv_t v, size_t i) { return ((mv *)v)->it[i]; }
static int k_equal(fv_t a, fv_t b);
static fv_t k_key_at(fv_t v, size_t i) { return ((mv *)v)->keys[i]; }
static fv_t k_dict_get(fv_t d, fv_t key) {
    mv *m = d;
    for (size_t i = 0; i < m->cnt; i++) if (k_equal(m->keys[i], key)) return m->it[i];
    return 0;
}
static int k_equal(fv_t a, fv_t b) {
    mv *x = a, *y = b;
    if (x == y) return 1;
    if (!x || !y) return 0;
    int kx = x->kind == FV_BOOL ? FV_NUM : x->kind, ky = y->kind == FV_BOOL ? FV_NUM : y->kind;
    if (kx != ky) return 0;
    switch (kx) {
    case FV_NUM: {
        if (x->n.type == FN_INT && y->n.type == FN_INT) return x->n.i == y->n.i;
        return ndbl(&x->n) == ndbl(&y->n);
    }
    case FV_STR: return !strcmp(x->s, y->s);
    case FV_DATE: return x->date == y->date;
    case FV_ARRAY: case FV_OSET:
        if (x->cnt != y->cnt) return 0;
        for (size_t i = 0; i < x->cnt; i++) if (!k_equal(x->it[i], y->it[i])) return 0;
        return 1;
    case FV_SET:
        if (x->cnt != y->cnt) return 0;
        for (size_t i = 0; i < x->cnt; i++) {
            int f = 0;
            for (size_t j = 0; j < y->cnt && !f; j++) f = k_equal(x->it[i], y->it[j]);
            if (!f) return 0;
        }
        return 1;
    case FV_DICT:
        if (x->cnt != y->cnt) return 0;
        for (size_t i = 0; i < x->cnt; i++) { mv *o = k_dict_get(y, x->keys[i]); if (!o || !k_equal(x->it[i], o)) return 0; }
        return 1;
    default: return 0;
    }
}
static int k_compare(fv_t a, fv_t b, int *res) {
    mv *x = a, *y = b;
    int kx = x->kind == FV_BOOL ? FV_NUM : x->kind, ky = y->kind == FV_BOOL ? FV_NUM : y->kind;
    if (kx != ky) return 0;
    if (kx == FV_NUM) {
        if (x->n.type == FN_DEC || y->n.type == FN_DEC) {
            nsdec_t p, q; k_num_dec(x, &p); k_num_dec(y, &q);
            *res = fdn_dec_cmp(&p, &q);
            return 1;
        }
        if (x->n.type == FN_INT && y->n.type == FN_INT) { *res = x->n.i < y->n.i ? -1 : x->n.i > y->n.i; return 1; }
        double p = ndbl(&x->n), q = ndbl(&y->n);
        *res = p < q ? -1 : p > q;
        return 1;
    }
    if (kx == FV_STR) { int c = strcmp(x->s, y->s); *res = c < 0 ? -1 : c > 0; return 1; }
    if (kx == FV_DATE) { *res = x->date < y->date ? -1 : x->date > y->date; return 1; }
    return 0;
}
/* caixa e acentos: ASCII e Latin-1 (o que os casos usam) */
static unsigned long dec8(const unsigned char **p) {
    const unsigned char *s = *p;
    unsigned long c = *s++;
    if (c >= 0xE0 && s[0] && s[1]) { c = ((c & 15) << 12) | ((unsigned long)(s[0] & 63) << 6) | (s[1] & 63); s += 2; }
    else if (c >= 0xC0 && s[0]) { c = ((c & 31) << 6) | (s[0] & 63); s++; }
    *p = s;
    return c;
}
static void enc8(char **o, unsigned long c) {
    if (c < 0x80) *(*o)++ = (char)c;
    else if (c < 0x800) { *(*o)++ = (char)(0xC0 | (c >> 6)); *(*o)++ = (char)(0x80 | (c & 63)); }
    else { *(*o)++ = (char)(0xE0 | (c >> 12)); *(*o)++ = (char)(0x80 | ((c >> 6) & 63)); *(*o)++ = (char)(0x80 | (c & 63)); }
}
static unsigned long lower1(unsigned long c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c; }
static unsigned long upper1(unsigned long c) { return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 : c; }
static unsigned long strip1(unsigned long c) {
    static const char *from = "ÀÁÂÃÄÅàáâãäåÈÉÊËèéêëÌÍÎÏìíîïÒÓÔÕÖòóôõöÙÚÛÜùúûüÇçÑñ";
    static const char *to = "AAAAAAaaaaaaEEEEeeeeIIIIiiiiOOOOOoooooUUUUuuuuCcNn";
    const unsigned char *p = (const unsigned char *)from;
    for (int i = 0; *p; i++) if (dec8(&p) == c) return (unsigned char)to[i];
    return c;
}
static mv *mapstr(mv *s, unsigned long (*f)(unsigned long), unsigned long (*g)(unsigned long)) {
    char *buf = malloc(strlen(s->s) * 2 + 4), *o = buf;
    const unsigned char *p = (const unsigned char *)s->s;
    while (*p) { unsigned long c = dec8(&p); if (f) c = f(c); if (g) c = g(c); enc8(&o, c); }
    mv *r = mstr(buf, (size_t)(o - buf));
    free(buf);
    return r;
}
static fv_t k_fold(fv_t s, int opts) { return mapstr(s, (opts & FPO_C) ? lower1 : 0, (opts & FPO_D) ? strip1 : 0); }
static fv_t k_case(fv_t s, int up) { return mapstr(s, up ? upper1 : lower1, 0); }
static int k_regex(fv_t s, fv_t pat, int opts, ferr_t *e) {
    mv *x = s, *p = pat;
    regex_t re;
    size_t n = strlen(p->s);
    char *full = malloc(n + 8);
    sprintf(full, "^(%s)$", p->s);
    int r = regcomp(&re, full, REG_EXTENDED | REG_NOSUB | ((opts & FPO_C) ? REG_ICASE : 0));
    free(full);
    if (r) { fv_raise(e, "NSInvalidArgumentException", "Can't do regex matching, reason: padrão inválido"); return 0; }
    r = regexec(&re, x->s, 0, 0, 0) == 0;
    regfree(&re);
    return r;
}
static fv_t k_mk_str(const char *s, size_t n) { return mstr(s, n); }
static fv_t k_mk_num(const fnum_t *n) { return mnum(n); }
static fv_t k_mk_bool(int b) { return b ? &TRUEV : &FALSEV; }
static fv_t k_mk_null(void) { return &NULLV; }
static fv_t k_mk_date(double d) { mv *v = mnew(FV_DATE); v->date = d; return v; }
static fv_t k_mk_coll(int kind, fv_t *items, size_t n) {
    mv *v = mnew(kind);
    v->it = calloc(n + 1, sizeof *v->it);
    for (size_t i = 0; i < n; i++) {
        mv *x = items[i];
        if (kind == FV_ARRAY) { v->it[v->cnt++] = x ? x : &NULLV; continue; }
        if (!x) continue;
        int dup = 0;
        for (size_t j = 0; j < v->cnt && !dup; j++) dup = k_equal(v->it[j], x);
        if (!dup) v->it[v->cnt++] = x;
    }
    return v;
}
static fv_t k_mk_dict(fv_t *keys, fv_t *vals, size_t n) {
    mv *v = mnew(FV_DICT);
    v->it = calloc(n + 1, sizeof *v->it);
    v->keys = calloc(n + 1, sizeof *v->keys);
    for (size_t i = 0; i < n; i++) { v->keys[i] = keys[i]; v->it[i] = vals[i]; }
    v->cnt = n;
    return v;
}
static fv_t k_retain(fv_t v) { return v; }
static void k_release(fv_t v) { (void)v; }
static char *k_describe(fv_t v) { (void)v; char *r = malloc(16); strcpy(r, "<objeto>"); return r; }

static const fv_ops OPS;
static fv_t k_vfk(fv_t obj, const char *key, ferr_t *e);
/* -[NSObject valueForKey:] do modelo: o que um objeto da Foundation responde de verdade */
static fv_t obj_key(mv *m, const char *key, ferr_t *e) {
    if (m->kind == FV_STR && !strcmp(key, "length")) {
        long long n = 0;
        for (const unsigned char *p = (const unsigned char *)m->s; *p; p++) if ((*p & 0xC0) != 0x80) n += *p >= 0xF0 ? 2 : 1;
        return mint(n);
    }
    if ((m->kind == FV_ARRAY || m->kind == FV_SET || m->kind == FV_OSET || m->kind == FV_DICT) && !strcmp(key, "count"))
        return mint((long long)m->cnt);
    if (m->kind == FV_DICT && !strcmp(key, "allKeys")) return k_mk_coll(FV_ARRAY, (fv_t *)m->keys, m->cnt);
    if (m->kind == FV_DICT && !strcmp(key, "allValues")) return k_mk_coll(FV_ARRAY, (fv_t *)m->it, m->cnt);
    if (!strcmp(key, "self")) return m;
    fv_raise(e, "NSUnknownKeyException", "[<%d> valueForUndefinedKey:]: this class is not key value coding-compliant for the key %s.", m->kind, key);
    return 0;
}
static fv_t k_vfk(fv_t obj, const char *key, ferr_t *e) {
    mv *m = obj;
    if (!m) return 0;
    switch (m->kind) {
    case FV_DICT: {
        if (key[0] == '@') return obj_key(m, key + 1, e);
        mv *k = mstr(key, strlen(key));
        return k_dict_get(m, k);
    }
    case FV_ARRAY: case FV_SET: case FV_OSET:
        if (key[0] == '@') return obj_key(m, key + 1, e);
        return fkvc_coll_key(&OPS, m, key, e);
    case FV_NULL: return m;   /* -[NSNull valueForKey:] devolve o NSNull */
    default:
        return obj_key(m, key, e);
    }
}
static fv_t k_vfkp(fv_t obj, const char *path, ferr_t *e) {
    mv *m = obj;
    if (!m) return 0;
    if (m->kind == FV_ARRAY || m->kind == FV_SET || m->kind == FV_OSET) return fkvc_coll_path(&OPS, m, path, e);
    return fkvc_obj_path(&OPS, m, path, e);
}
static fv_t k_perform(fv_t t, const char *sel, fv_t *a, int n, ferr_t *e) { fv_raise(e, "NSInvalidArgumentException", "FUNCTION fora do teste"); return 0; }
static double k_now(void) { return 0; }
static double k_random(void) { return 0.5; }

static const fv_ops OPS = {
    .kind = k_kind, .num = k_num, .num_dec = k_num_dec, .utf8 = k_utf8, .date = k_date, .count = k_count, .at = k_at,
    .dict_get = k_dict_get, .key_at = k_key_at, .value_for_key = k_vfk, .value_for_keypath = k_vfkp, .equal = k_equal, .compare = k_compare,
    .fold = k_fold, .regex = k_regex, .str_case = k_case, .mk_str = k_mk_str, .mk_num = k_mk_num, .mk_bool = k_mk_bool,
    .mk_null = k_mk_null, .mk_date = k_mk_date, .mk_coll = k_mk_coll, .mk_dict = k_mk_dict, .retain = k_retain,
    .release = k_release, .describe = k_describe, .perform = k_perform, .now = k_now, .random = k_random,
};

/* ---------------------------------------------------------------- JSON */
static const char *jp;
static void jws(void) { while (*jp == ' ' || *jp == '\t' || *jp == '\n' || *jp == '\r') jp++; }
static mv *jval(void);
static mv *jconv(mv *d) {
    if (d->kind != FV_DICT || d->cnt != 1) return d;
    const char *k = d->keys[0]->s;
    mv *x = d->it[0];
    if (!strcmp(k, "$set") || !strcmp(k, "$oset")) return k_mk_coll(k[1] == 's' ? FV_SET : FV_OSET, (fv_t *)x->it, x->cnt);
    if (!strcmp(k, "$date")) return k_mk_date(ndbl(&x->n) - REF1970);
    return d;
}
static char *jstr(size_t *len) {
    jp++;
    char *b = malloc(strlen(jp) * 3 + 4), *o = b;
    while (*jp && *jp != '"') {
        if (*jp == '\\') {
            jp++;
            char c = *jp++;
            if (c == 'n') *o++ = '\n';
            else if (c == 't') *o++ = '\t';
            else if (c == 'r') *o++ = '\r';
            else if (c == 'b') *o++ = '\b';
            else if (c == 'f') *o++ = '\f';
            else if (c == 'u') {
                unsigned long cp = strtoul((char[5]){ jp[0], jp[1], jp[2], jp[3], 0 }, 0, 16);
                jp += 4;
                if (cp >= 0xD800 && cp < 0xDC00 && jp[0] == '\\' && jp[1] == 'u') {
                    unsigned long lo = strtoul((char[5]){ jp[2], jp[3], jp[4], jp[5], 0 }, 0, 16);
                    jp += 6;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    *o++ = (char)(0xF0 | (cp >> 18)); *o++ = (char)(0x80 | ((cp >> 12) & 63));
                    *o++ = (char)(0x80 | ((cp >> 6) & 63)); *o++ = (char)(0x80 | (cp & 63));
                } else enc8(&o, cp);
            } else *o++ = c;
        } else *o++ = *jp++;
    }
    if (*jp == '"') jp++;
    *o = 0;
    *len = (size_t)(o - b);
    return b;
}
static mv *jval(void) {
    jws();
    if (*jp == '{') {
        jp++;
        fv_t ks[256], vs[256];
        size_t n = 0;
        jws();
        if (*jp == '}') jp++;
        else for (;;) {
            jws();
            size_t l; char *s = jstr(&l);
            ks[n] = mstr(s, l); free(s);
            jws(); if (*jp == ':') jp++;
            vs[n++] = jval();
            jws();
            if (*jp == ',') { jp++; continue; }
            if (*jp == '}') jp++;
            break;
        }
        return jconv(k_mk_dict(ks, vs, n));
    }
    if (*jp == '[') {
        jp++;
        fv_t vs[256];
        size_t n = 0;
        jws();
        if (*jp == ']') jp++;
        else for (;;) {
            vs[n++] = jval();
            jws();
            if (*jp == ',') { jp++; continue; }
            if (*jp == ']') jp++;
            break;
        }
        mv *a = k_mk_coll(FV_ARRAY, vs, n);
        return a;
    }
    if (*jp == '"') { size_t l; char *s = jstr(&l); mv *r = mstr(s, l); free(s); return r; }
    if (!strncmp(jp, "true", 4)) { jp += 4; return &TRUEV; }
    if (!strncmp(jp, "false", 5)) { jp += 5; return &FALSEV; }
    if (!strncmp(jp, "null", 4)) { jp += 4; return &NULLV; }
    const char *st = jp;
    if (*jp == '-') jp++;
    int real = 0;
    while ((*jp >= '0' && *jp <= '9') || *jp == '.' || *jp == 'e' || *jp == 'E' || *jp == '+' || *jp == '-') {
        if (*jp == '.' || *jp == 'e' || *jp == 'E') real = 1;
        jp++;
    }
    char t[64];
    size_t l = (size_t)(jp - st) < 63 ? (size_t)(jp - st) : 63;
    memcpy(t, st, l); t[l] = 0;
    if (!real) return mint(strtoll(t, 0, 10));
    fnum_t n = { FN_DOUBLE, 0, 0, strtod(t, 0), {0} };
    return mnum(&n);
}
static mv *jparse(const char *s) { if (!s || !*s) return 0; jp = s; return jval(); }

/* ---------------------------------------------------------------- texto canônico (o mesmo do oráculo) */
typedef struct { char *p; size_t n, cap; } sb;
static void sadd(sb *b, const char *s) {
    size_t n = strlen(s);
    if (b->n + n + 1 > b->cap) { b->cap = (b->n + n + 1) * 2; b->p = realloc(b->p, b->cap); }
    memcpy(b->p + b->n, s, n + 1);
    b->n += n;
}
static int scmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void canon(sb *b, mv *v);
static void numtxt(sb *b, const fnum_t *n, int isbool) {
    char t[220];
    if (isbool) { sadd(b, n->i ? "true" : "false"); return; }
    if (n->type == FN_DEC) { sadd(b, "D:"); fdn_dec_to_str(&n->dec, t, sizeof t, "."); sadd(b, t); return; }
    double d = ndbl(n);
    if (fabs(d) < 1e18 && d == (double)(long long)d) {   /* o mesmo teste do oráculo, sem UB */ snprintf(t, sizeof t, "%lld", (long long)d); sadd(b, t); return; }
    if (isnan(d)) { sadd(b, "nan"); return; }            /* a libc do macOS imprime nan sem sinal; a glibc, -nan */
    snprintf(t, sizeof t, "%.15g", d);
    if (strtod(t, 0) != d) snprintf(t, sizeof t, "%.17g", d);
    sadd(b, t);
}
static char *canon_s(mv *v) { sb b = {0}; sadd(&b, ""); canon(&b, v); return b.p; }
static void items(sb *b, char **parts, size_t n) {
    for (size_t i = 0; i < n; i++) { if (i) sadd(b, ", "); sadd(b, parts[i]); free(parts[i]); }
    free(parts);
}
static void canon(sb *b, mv *v) {
    if (!v) { sadd(b, "nil"); return; }
    switch (v->kind) {
    case FV_NULL: sadd(b, "null"); return;
    case FV_BOOL: numtxt(b, &v->n, 1); return;
    case FV_NUM: numtxt(b, &v->n, 0); return;
    case FV_STR:
        sadd(b, "\"");
        for (const char *p = v->s; *p; p++) {
            char t[3] = { *p, 0, 0 };
            if (*p == '"' || *p == '\\') { t[0] = '\\'; t[1] = *p; }
            sadd(b, t);
        }
        sadd(b, "\"");
        return;
    case FV_DATE: { fnum_t n = { FN_DOUBLE, 0, 0, v->date + REF1970, {0} }; sadd(b, "date:"); numtxt(b, &n, 0); return; }
    case FV_ARRAY: case FV_OSET: case FV_SET: {
        char **parts = calloc(v->cnt + 1, sizeof *parts);
        for (size_t i = 0; i < v->cnt; i++) parts[i] = canon_s(v->it[i]);
        if (v->kind == FV_SET) qsort(parts, v->cnt, sizeof *parts, scmp);
        sadd(b, v->kind == FV_SET ? "set[" : v->kind == FV_OSET ? "oset[" : "[");
        items(b, parts, v->cnt);
        sadd(b, "]");
        return;
    }
    case FV_DICT: {
        char **parts = calloc(v->cnt + 1, sizeof *parts);
        for (size_t i = 0; i < v->cnt; i++) {
            char *k = canon_s(v->keys[i]), *x = canon_s(v->it[i]);
            parts[i] = malloc(strlen(k) + strlen(x) + 3);
            sprintf(parts[i], "%s: %s", k, x);
            free(k); free(x);
        }
        qsort(parts, v->cnt, sizeof *parts, scmp);
        sadd(b, "{");
        items(b, parts, v->cnt);
        sadd(b, "}");
        return;
    }
    default: sadd(b, "<objeto>");
    }
}

/* ---------------------------------------------------------------- casos */
static int mkargs(const char *fmt, mv *arr, farg_t *out, int max) {
    char conv[32];
    int lm[32];
    int n = fp_scan_args(fmt, conv, lm, 32);
    if (n > max) n = max;
    for (int i = 0; i < n; i++) {
        mv *v = arr && (size_t)i < arr->cnt ? arr->it[i] : 0;
        memset(&out[i], 0, sizeof out[i]);
        out[i].conv = conv[i];
        if (conv[i] == '@' || conv[i] == 'K') out[i].v = v;
        else if (conv[i] == 's') out[i].s = v && v->kind == FV_STR ? v->s : 0;
        else if (v && (v->kind == FV_NUM || v->kind == FV_BOOL)) {
            double d = ndbl(&v->n);
            out[i].i = v->n.type == FN_INT ? v->n.i : fabs(d) < 9e18 ? (long long)d : 0;
            out[i].u = (unsigned long long)out[i].i;
            out[i].d = d;
        }
    }
    return n;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: fdn_pred_test casos.txt\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    static char line[8192];
    mv *obj = 0, *vars = k_mk_dict(0, 0, 0);
    const char *SEP = " \xc2\xa6 ";
    while (fgets(line, sizeof line, f)) {
        size_t L = strlen(line);
        while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
        if (!L || line[0] == '#') continue;
        char *fields[3] = { line, "", 0 };
        char *s1 = strstr(line, SEP);
        if (s1) { *s1 = 0; fields[1] = s1 + strlen(SEP); char *s2 = strstr(fields[1], SEP); if (s2) { *s2 = 0; fields[2] = s2 + strlen(SEP); } }
        const char *k = fields[0], *a = fields[1];
        mv *args = fields[2] ? jparse(fields[2]) : 0;
        if (!strcmp(k, "O")) { obj = jparse(a); continue; }
        if (!strcmp(k, "V")) { vars = jparse(a); continue; }
        farg_t fa[32];
        int na = mkargs(a, args, fa, 32);
        ferr_t e = {0};
        sb out = {0};
        sadd(&out, "");
        if (!strcmp(k, "P") || !strcmp(k, "S") || !strcmp(k, "F")) {
            fp_node *p = fp_parse_predicate(&OPS, a, fa, na, &e);
            if (p && !strcmp(k, "S")) { fp_node *q = fp_substitute(&OPS, p, vars, &e); fp_release(&OPS, p); p = q; }
            if (!p) { sadd(&out, "EXC "); sadd(&out, e.name); }
            else {
                char *t = fp_format(&OPS, p);
                sadd(&out, t); free(t);
                sadd(&out, " | ");
                ferr_t e2 = {0};
                if (!strcmp(k, "F") && (!obj || obj->kind != FV_ARRAY)) { sadd(&out, "EXC NSInvalidArgumentException"); }
                else if (!strcmp(k, "F")) {
                    fv_t keep[256];
                    size_t m = 0;
                    for (size_t i = 0; obj && i < obj->cnt && !e2.err; i++)
                        if (fp_eval_pred(&OPS, p, obj->it[i], 0, &e2)) keep[m++] = obj->it[i];
                    if (e2.err) { sadd(&out, "EXC "); sadd(&out, e2.name); }
                    else { char *c = canon_s(k_mk_coll(FV_ARRAY, keep, m)); sadd(&out, c); free(c); }
                } else {
                    int r = fp_eval_pred(&OPS, p, obj, vars, &e2);
                    if (e2.err) { sadd(&out, "EXC "); sadd(&out, e2.name); }
                    else sadd(&out, r ? "YES" : "NO");
                }
                fp_release(&OPS, p);
            }
        } else if (!strcmp(k, "E")) {
            fp_node *x = fp_parse_expression(&OPS, a, fa, na, &e);
            if (!x) { sadd(&out, "EXC "); sadd(&out, e.name); }
            else {
                char *t = fp_format(&OPS, x), ty[16];
                sadd(&out, t); free(t);
                snprintf(ty, sizeof ty, " (%d) | ", x->kind);
                sadd(&out, ty);
                ferr_t e2 = {0};
                mv *r = fp_eval_expr(&OPS, x, obj, vars, &e2);
                if (e2.err) { sadd(&out, "EXC "); sadd(&out, e2.name); }
                else { char *c = canon_s(r); sadd(&out, c); free(c); }
                fp_release(&OPS, x);
            }
        } else if (!strcmp(k, "K") || !strcmp(k, "U")) {
            mv *r = k_vfkp(obj, a, &e);
            if (e.err) { sadd(&out, "EXC "); sadd(&out, e.name); }
            else if (k[0] == 'U' && r && r->kind == FV_ARRAY) {
                char **parts = calloc(r->cnt + 1, sizeof *parts);
                for (size_t i = 0; i < r->cnt; i++) parts[i] = canon_s(r->it[i]);
                qsort(parts, r->cnt, sizeof *parts, scmp);
                sadd(&out, "[");
                items(&out, parts, r->cnt);
                sadd(&out, "]");
            } else { char *c = canon_s(r); sadd(&out, c); free(c); }
        } else continue;
        printf("%s%s%s%s%s\n", k, SEP, a, SEP, out.p);
        free(out.p);
    }
    fclose(f);
    return 0;
}
