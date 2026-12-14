/*
 * mOS libSystem — KVC de coleção (ver fdn_pred_core.h): -valueForKey: e -valueForKeyPath: de NSArray, NSSet e
 * NSOrderedSet com os operadores de coleção, como no macOS (conferido em tools/fdn_pred_casos.txt):
 *  - valueForKey: mapeia; o array põe NSNull no lugar de nil, o set e o ordered set pulam o nil;
 *    "@chave" vai ao NSObject sem o '@' (o glue resolve: value_for_key de uma coleção com '@');
 *  - @count ignora o resto do caminho; @sum e @avg somam em NSDecimal (nil pula, NSNull é erro) e o @avg
 *    divide pelo total de elementos (vazio = nil); @min/@max comparam com compare: e devolvem o próprio objeto;
 *  - @unionOfObjects/@distinctUnionOfObjects pulam o nil; @unionOfArrays/@distinctUnionOfArrays juntam arrays;
 *    @distinctUnionOfSets junta sets. Operador sem o resto do caminho cai no valueForKey: e dá NSUnknownKeyException.
 */
#include "fdn_pred_core.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef MOS_HOST_TEST
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
#endif

void fv_raise(ferr_t *e, const char *name, const char *fmt, ...) {
    if (!e || e->err) return;
    e->err = 1;
    e->name = name;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->reason, sizeof e->reason, fmt, ap);
    va_end(ap);
}

static int is_coll(int k) { return k == FV_ARRAY || k == FV_SET || k == FV_OSET; }

/* lista crescente de valores */
typedef struct { fv_t *v; size_t n, cap; } vl_t;
static void vl_add(vl_t *l, fv_t v) {
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 8;
        l->v = realloc(l->v, l->cap * sizeof(fv_t));
    }
    l->v[l->n++] = v;
}
static fv_t vl_done(const fv_ops *o, vl_t *l, int kind) {
    fv_t r = o->mk_coll(kind, l->v, l->n);
    free(l->v);
    return r;
}
/* sem repetição (isEqual:/hash pelo set; a ordem, como no macOS, é a da tabela) */
static fv_t vl_distinct(const fv_ops *o, vl_t *l) {
    fv_t s = vl_done(o, l, FV_SET);
    vl_t u = {0};
    size_t n = o->count(s);
    for (size_t i = 0; i < n; i++) vl_add(&u, o->at(s, i));
    return vl_done(o, &u, FV_ARRAY);
}

fv_t fkvc_coll_key(const fv_ops *o, fv_t coll, const char *key, ferr_t *e) {
    int k = o->kind(coll);
    size_t n = o->count(coll);
    vl_t l = {0};
    for (size_t i = 0; i < n && !e->err; i++) {
        fv_t v = o->value_for_key(o->at(coll, i), key, e);
        if (k == FV_ARRAY) vl_add(&l, v ? v : o->mk_null());
        else if (v) vl_add(&l, v);       /* o mk_coll do set/ordered set tira as repetições */
    }
    if (e->err) { free(l.v); return 0; }
    return vl_done(o, &l, k == FV_ARRAY ? FV_ARRAY : k);
}

/* valores de cada elemento pelo resto do caminho */
static vl_t values(const fv_ops *o, fv_t coll, const char *rest, int keep_nil, ferr_t *e) {
    vl_t l = {0};
    size_t n = o->count(coll);
    for (size_t i = 0; i < n && !e->err; i++) {
        fv_t el = o->at(coll, i);
        fv_t v = rest ? o->value_for_keypath(el, rest, e) : el;
        if (v || keep_nil) vl_add(&l, v);
    }
    return l;
}

static int dec_sum(const fv_ops *o, vl_t *l, nsdec_t *sum, ferr_t *e) {
    fdn_dec_from_i64(sum, 0);
    for (size_t i = 0; i < l->n; i++) {
        nsdec_t d;
        if (!o->num_dec(l->v[i], &d)) {
            fv_raise(e, "NSInvalidArgumentException", "-[%s decimalValue]: unrecognized selector sent to instance",
                     o->kind(l->v[i]) == FV_NULL ? "NSNull" : "NSObject");
            return 0;
        }
        nsdec_t r;
        fdn_dec_add(&r, sum, &d, DEC_PLAIN);
        *sum = r;
    }
    return 1;
}

fv_t fkvc_coll_path(const fv_ops *o, fv_t coll, const char *path, ferr_t *e) {
    const char *dot = strchr(path, '.');
    size_t fl = dot ? (size_t)(dot - path) : strlen(path);
    const char *rest = dot ? dot + 1 : 0;
    char first[128];
    if (fl >= sizeof first) fl = sizeof first - 1;
    memcpy(first, path, fl);
    first[fl] = 0;
    int k = o->kind(coll);
    if (first[0] == '@') {
        const char *op = first + 1;
        if (!strcmp(op, "count")) {
            fnum_t nv = { FN_INT, (long long)o->count(coll), 0, 0, {0} };
            return o->mk_num(&nv);
        }
        if (!rest) return o->value_for_key(coll, first, e);
        if (!strcmp(op, "sum") || !strcmp(op, "avg")) {
            vl_t l = values(o, coll, rest, 0, e);
            nsdec_t s;
            fv_t r = 0;
            if (!e->err && dec_sum(o, &l, &s, e)) {
                fnum_t nv = { FN_DEC, 0, 0, 0, {0} };
                size_t total = o->count(coll);
                if (op[0] == 'a') {
                    if (!total) { free(l.v); return 0; }
                    nsdec_t c, q;
                    fdn_dec_from_i64(&c, (long long)total);
                    nsdec_t zero;
                    fdn_dec_from_i64(&zero, 0);
                    /* o macOS corta os dígitos que sobram (2,1666...66, -0,8333...33) */
                    fdn_dec_div(&q, &s, &c, fdn_dec_cmp(&s, &zero) < 0 ? DEC_UP : DEC_DOWN);
                    s = q;
                }
                nv.dec = s;
                r = o->mk_num(&nv);
            }
            free(l.v);
            return r;
        }
        if (!strcmp(op, "max") || !strcmp(op, "min")) {
            vl_t l = values(o, coll, rest, 0, e);
            fv_t best = 0;
            for (size_t i = 0; i < l.n && !e->err; i++) {
                if (o->kind(l.v[i]) == FV_NULL) continue;
                if (!best) { best = l.v[i]; continue; }
                int c;
                if (!o->compare(l.v[i], best, &c)) {
                    fv_raise(e, "NSInvalidArgumentException", "-[%s compare:]: valores que não se comparam", "NSObject");
                    break;
                }
                if ((op[1] == 'a' && c > 0) || (op[1] == 'i' && c < 0)) best = l.v[i];
            }
            free(l.v);
            return e->err ? 0 : best;
        }
        if (!strcmp(op, "unionOfObjects") || !strcmp(op, "distinctUnionOfObjects")) {
            if (k != FV_ARRAY) {
                fv_raise(e, "NSInvalidArgumentException", "[<%s> valueForKeyPath:]: @%s só vale para arrays",
                         k == FV_SET ? "NSSet" : "NSOrderedSet", op);
                return 0;
            }
            vl_t l = values(o, coll, rest, 0, e);
            if (e->err) { free(l.v); return 0; }
            return op[0] == 'd' ? vl_distinct(o, &l) : vl_done(o, &l, FV_ARRAY);
        }
        if (!strcmp(op, "unionOfArrays") || !strcmp(op, "distinctUnionOfArrays") || !strcmp(op, "distinctUnionOfSets")) {
            int sets = !strcmp(op, "distinctUnionOfSets");
            if (sets ? k != FV_SET : k != FV_ARRAY) {
                fv_raise(e, "NSInvalidArgumentException", "valueForKeyPath: @%s não vale para esta coleção", op);
                return 0;
            }
            vl_t l = values(o, coll, rest, 0, e), u = {0};
            int distinct = op[0] == 'd';
            for (size_t i = 0; i < l.n && !e->err; i++) {
                int ik = o->kind(l.v[i]);
                if (sets ? ik != FV_SET : !is_coll(ik)) {
                    fv_raise(e, "NSInvalidArgumentException", "valueForKeyPath: @%s pede %s", op, sets ? "sets" : "arrays");
                    break;
                }
                size_t m = o->count(l.v[i]);
                for (size_t j = 0; j < m; j++) vl_add(&u, o->at(l.v[i], j));
            }
            free(l.v);
            if (e->err) { free(u.v); return 0; }
            if (sets) return vl_done(o, &u, FV_SET);
            return distinct ? vl_distinct(o, &u) : vl_done(o, &u, FV_ARRAY);
        }
        /* operador desconhecido: valueForKey: com o '@' (o NSObject sem o '@' dá NSUnknownKeyException) */
        fv_t v = o->value_for_key(coll, first, e);
        return e->err || !v ? 0 : o->value_for_keypath(v, rest, e);
    }
    fv_t v = o->value_for_key(coll, first, e);
    if (e->err || !rest || !v) return e->err ? 0 : v;
    return o->value_for_keypath(v, rest, e);
}

fv_t fkvc_obj_path(const fv_ops *o, fv_t obj, const char *path, ferr_t *e) {
    if (!obj) return 0;
    const char *dot = strchr(path, '.');
    if (!dot) return o->value_for_key(obj, path, e);
    char first[128];
    size_t fl = (size_t)(dot - path);
    if (fl >= sizeof first) fl = sizeof first - 1;
    memcpy(first, path, fl);
    first[fl] = 0;
    fv_t v = o->value_for_key(obj, first, e);
    if (e->err || !v) return 0;
    return o->value_for_keypath(v, dot + 1, e);
}
