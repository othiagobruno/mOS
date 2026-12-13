/*
 * mOS libSystem — coleções do CoreFoundation que faltavam: CFStorage (vetor de valores de tamanho fixo), CFRunArray
 * (sequência de trechos com um valor cada, a base dos atributos do CFAttributedString), CFDictionaryGetKeyIfPresent,
 * os auxiliares _CFArray* e _CFDataFindBytes e kCFCopyStringBagCallBacks.
 *
 * CFStorage: no CF é uma árvore B de blocos; aqui é um bloco contíguo só. A interface é a mesma: GetValueAtIndex
 * devolve o ponteiro do valor e, em validConsecutiveValueRange, o trecho em que os valores estão em memória
 * contígua (aqui, sempre o vetor inteiro). InsertValues abre espaço sem inicializar, como no CF.
 *
 * CFRunArray: lista de trechos (comprimento, objeto retido). Trechos vizinhos com o mesmo objeto se juntam.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void cx_object_free(id o);
u8 CFEqual(id a, id b);
long CFDictionaryGetCount(id d);
void CFDictionaryGetKeysAndValues(id d, id *keys, id *vals);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
typedef struct { long location, length; } cfc_range_t;
void CFArrayReplaceValues(id a, cfc_range_t r, const id *vals, long n);
cfc_range_t CFDataFind(id data, id find, cfc_range_t r, unsigned long opts);

/* ---------------------------------------------------------------- dicionário e vetor */
/* devolve a chave guardada que é igual (CFEqual) à candidata */
u8 CFDictionaryGetKeyIfPresent(id d, const void *cand, const void **actual) {
    long n = d ? CFDictionaryGetCount(d) : 0;
    if (n <= 0 || !cand) return 0;
    id *keys = malloc((size_t)n * sizeof(id));
    if (!keys) return 0;
    CFDictionaryGetKeysAndValues(d, keys, 0);
    u8 found = 0;
    for (long i = 0; i < n && !found; i++)
        if (keys[i] == (id)cand || CFEqual(keys[i], (id)cand)) { if (actual) *actual = keys[i]; found = 1; }
    free(keys);
    return found;
}
/* como CFArrayGetValueAtIndex, mas sem exceção: índice fora do vetor liga *outOfBounds e devolve NULL */
const void *_CFArrayCheckAndGetValueAtIndex(id a, long i, u8 *outOfBounds) {
    if (!a || i < 0 || i >= CFArrayGetCount(a)) { if (outOfBounds) *outOfBounds = 1; return 0; }
    if (outOfBounds) *outOfBounds = 0;
    return CFArrayGetValueAtIndex(a, i);
}
void _CFArrayReplaceValues(id a, cfc_range_t r, const id *vals, long n) { CFArrayReplaceValues(a, r, vals, n); }
cfc_range_t _CFDataFindBytes(id data, id find, cfc_range_t r, unsigned long opts) { return CFDataFind(data, find, r, opts); }

/* kCFCopyStringBagCallBacks: guarda uma cópia (-copy) de cada string, compara com isEqual: */
typedef struct {
    long version;
    const void *(*retain)(const void *alloc, const void *v);
    void (*release)(const void *alloc, const void *v);
    id (*desc)(const void *v);
    u8 (*equal)(const void *a, const void *b);
    u64 (*hash)(const void *v);
} cfc_cb_t;
static const void *cfc_copy(const void *a, const void *v) { (void)a; return v ? (const void *)MSG0(id, (id)v, "copy") : v; }
static void cfc_release(const void *a, const void *v) { (void)a; if (v) objc_release((id)v); }
static id cfc_desc(const void *v) { return v ? objc_retain(MSG0(id, (id)v, "description")) : 0; }
static u8 cfc_equal(const void *a, const void *b) { return a == b || (a && b && MSG(BOOL, (id)a, "isEqual:", (id)b)); }
static u64 cfc_hash(const void *v) { return v ? MSG0(u64, (id)v, "hash") : 0; }
const cfc_cb_t kCFCopyStringBagCallBacks = { 0, cfc_copy, cfc_release, cfc_desc, cfc_equal, cfc_hash };

/* ---------------------------------------------------------------- CFStorage */
#define CF_STORAGE_TYPEID 0x2D2
typedef struct { cx_class_t *isa; u8 *buf; long n, cap, size; u8 frozen; } cfs_t;
static cx_class_t cfs_c, cfs_m;
static u64 cfs_tid(id self, SEL s) { (void)self; (void)s; return CF_STORAGE_TYPEID; }
static void cfs_dealloc(id self, SEL s) { (void)s; free(((cfs_t *)self)->buf); cx_object_free(self); }
static cfs_t *cfs_of(const void *p) { return p && cfs_c.isa && object_getClass((id)p) == &cfs_c ? (cfs_t *)p : 0; }
u64 CFStorageGetTypeID(void) { return CF_STORAGE_TYPEID; }
id CFStorageCreate(void *alloc, long valueSize) {
    (void)alloc;
    if (valueSize <= 0) return 0;
    if (!cfs_c.isa) {
        cx_define_class(&cfs_c, &cfs_m, "__mOSCFStorage", cx_class_named("NSObject"), (u32)(sizeof(cfs_t) - 8));
        cx_add_method(&cfs_c, "_cfTypeID", (void *)cfs_tid);
        cx_add_method(&cfs_c, "dealloc", (void *)cfs_dealloc);
    }
    cfs_t *s = (cfs_t *)cx_alloc_instance(&cfs_c);
    if (s) s->size = valueSize;
    return (id)s;
}
static int cfs_reserve(cfs_t *s, long want) {
    if (want <= s->cap) return 1;
    long c = s->cap ? s->cap * 2 : 16;
    while (c < want) c *= 2;
    u8 *nb = realloc(s->buf, (size_t)(c * s->size));
    if (!nb) return 0;
    s->buf = nb;
    s->cap = c;
    return 1;
}
long CFStorageGetCount(id o) { cfs_t *s = cfs_of(o); return s ? s->n : 0; }
long __CFStorageGetCapacity(id o) { cfs_t *s = cfs_of(o); return s ? s->cap : 0; }
long __CFStorageGetValueSize(id o) { cfs_t *s = cfs_of(o); return s ? s->size : 0; }
/* "congelado" no CF = não troca os blocos de lugar; aqui o bloco único só muda de lugar ao crescer */
void __CFStorageSetAlwaysFrozen(id o, u8 frozen) { cfs_t *s = cfs_of(o); if (s) s->frozen = frozen; }
/* abre r.length valores em r.location (conteúdo indefinido até o ReplaceValues) */
void CFStorageInsertValues(id o, cfc_range_t r) {
    cfs_t *s = cfs_of(o);
    if (!s || r.length <= 0 || r.location < 0 || r.location > s->n || !cfs_reserve(s, s->n + r.length)) return;
    memmove(s->buf + (r.location + r.length) * s->size, s->buf + r.location * s->size, (size_t)((s->n - r.location) * s->size));
    memset(s->buf + r.location * s->size, 0, (size_t)(r.length * s->size));
    s->n += r.length;
}
void CFStorageDeleteValues(id o, cfc_range_t r) {
    cfs_t *s = cfs_of(o);
    if (!s || r.length <= 0 || r.location < 0 || r.location + r.length > s->n) return;
    memmove(s->buf + r.location * s->size, s->buf + (r.location + r.length) * s->size,
            (size_t)((s->n - r.location - r.length) * s->size));
    s->n -= r.length;
}
void *CFStorageGetValueAtIndex(id o, long i, cfc_range_t *valid) {
    cfs_t *s = cfs_of(o);
    if (!s || i < 0 || i >= s->n) { if (valid) { valid->location = 0; valid->length = 0; } return 0; }
    if (valid) { valid->location = 0; valid->length = s->n; }
    return s->buf + i * s->size;
}
const void *CFStorageGetConstValueAtIndex(id o, long i, cfc_range_t *valid) { return CFStorageGetValueAtIndex(o, i, valid); }
void CFStorageGetValues(id o, cfc_range_t r, void *out) {
    cfs_t *s = cfs_of(o);
    if (!s || !out || r.length <= 0 || r.location < 0 || r.location + r.length > s->n) return;
    memcpy(out, s->buf + r.location * s->size, (size_t)(r.length * s->size));
}
void CFStorageReplaceValues(id o, cfc_range_t r, const void *vals) {
    cfs_t *s = cfs_of(o);
    if (!s || !vals || r.length <= 0 || r.location < 0 || r.location + r.length > s->n) return;
    memcpy(s->buf + r.location * s->size, vals, (size_t)(r.length * s->size));
}
void CFStorageApplyFunction(id o, cfc_range_t r, void (*fn)(const void *val, void *ctx), void *ctx) {
    cfs_t *s = cfs_of(o);
    if (!s || !fn || r.location < 0 || r.location + r.length > s->n) return;
    for (long i = r.location; i < r.location + r.length; i++) fn(s->buf + i * s->size, ctx);
}
/* o bloco recebe (valores, trecho, &stop); o vetor é contíguo, então vai numa chamada só */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *blk, const void *vals, cfc_range_t r, u8 *stop); } cfs_block_t;
void CFStorageApplyBlock(id o, cfc_range_t r, unsigned long opts, void *block) {
    (void)opts;
    cfs_t *s = cfs_of(o);
    cfs_block_t *b = block;
    if (!s || !b || r.length <= 0 || r.location < 0 || r.location + r.length > s->n) return;
    u8 stop = 0;
    b->invoke(b, s->buf + r.location * s->size, r, &stop);
}
id CFStorageCreateWithSubrange(id o, cfc_range_t r) {
    cfs_t *s = cfs_of(o);
    if (!s || r.location < 0 || r.length < 0 || r.location + r.length > s->n) return 0;
    id c = CFStorageCreate(0, s->size);
    cfs_t *d = cfs_of(c);
    if (d && r.length && cfs_reserve(d, r.length)) {
        memcpy(d->buf, s->buf + r.location * s->size, (size_t)(r.length * s->size));
        d->n = r.length;
    }
    return c;
}

/* ---------------------------------------------------------------- CFRunArray */
#define CF_RUN_ARRAY_TYPEID 0x2D3
typedef struct { long len; id obj; } cfr_run_t;
typedef struct { cx_class_t *isa; cfr_run_t *r; long n, cap, total; } cfra_t;
static cx_class_t cfra_c, cfra_m;
static u64 cfra_tid(id self, SEL s) { (void)self; (void)s; return CF_RUN_ARRAY_TYPEID; }
static void cfra_dealloc(id self, SEL s) {
    (void)s;
    cfra_t *a = (cfra_t *)self;
    for (long i = 0; i < a->n; i++) if (a->r[i].obj) objc_release(a->r[i].obj);
    free(a->r);
    cx_object_free(self);
}
static cfra_t *cfra_of(const void *p) { return p && cfra_c.isa && object_getClass((id)p) == &cfra_c ? (cfra_t *)p : 0; }
u64 CFRunArrayGetTypeID(void) { return CF_RUN_ARRAY_TYPEID; }
id CFRunArrayCreate(void *alloc) {
    (void)alloc;
    if (!cfra_c.isa) {
        cx_define_class(&cfra_c, &cfra_m, "__mOSCFRunArray", cx_class_named("NSObject"), (u32)(sizeof(cfra_t) - 8));
        cx_add_method(&cfra_c, "_cfTypeID", (void *)cfra_tid);
        cx_add_method(&cfra_c, "dealloc", (void *)cfra_dealloc);
    }
    return cx_alloc_instance(&cfra_c);
}
long CFRunArrayGetCount(id o) { cfra_t *a = cfra_of(o); return a ? a->total : 0; }
/* divide o trecho que contém 'pos' para que um trecho comece exatamente em 'pos'; devolve o índice dele */
static long cfra_split(cfra_t *a, long pos) {
    long start = 0;
    for (long i = 0; i < a->n; i++) {
        if (pos == start) return i;
        if (pos < start + a->r[i].len) {
            if (a->n == a->cap) {
                long c = a->cap ? a->cap * 2 : 8;
                cfr_run_t *nr = realloc(a->r, (size_t)c * sizeof *nr);
                if (!nr) return -1;
                a->r = nr; a->cap = c;
            }
            memmove(&a->r[i + 2], &a->r[i + 1], (size_t)(a->n - i - 1) * sizeof *a->r);
            long head = pos - start;
            a->r[i + 1].len = a->r[i].len - head;
            a->r[i + 1].obj = a->r[i].obj ? objc_retain(a->r[i].obj) : 0;
            a->r[i].len = head;
            a->n++;
            return i + 1;
        }
        start += a->r[i].len;
    }
    return a->n;
}
static void cfra_coalesce(cfra_t *a) {
    long w = 0;
    for (long i = 0; i < a->n; i++) {
        if (a->r[i].len <= 0) { if (a->r[i].obj) objc_release(a->r[i].obj); continue; }
        if (w > 0 && a->r[w - 1].obj == a->r[i].obj) { a->r[w - 1].len += a->r[i].len; if (a->r[i].obj) objc_release(a->r[i].obj); continue; }
        a->r[w++] = a->r[i];
    }
    a->n = w;
}
void CFRunArrayInsert(id o, cfc_range_t rg, id obj) {
    cfra_t *a = cfra_of(o);
    if (!a || rg.length <= 0 || rg.location < 0 || rg.location > a->total) return;
    long i = cfra_split(a, rg.location);
    if (i < 0) return;
    if (a->n == a->cap) {
        long c = a->cap ? a->cap * 2 : 8;
        cfr_run_t *nr = realloc(a->r, (size_t)c * sizeof *nr);
        if (!nr) return;
        a->r = nr; a->cap = c;
    }
    memmove(&a->r[i + 1], &a->r[i], (size_t)(a->n - i) * sizeof *a->r);
    a->r[i].len = rg.length;
    a->r[i].obj = obj ? objc_retain(obj) : 0;
    a->n++;
    a->total += rg.length;
    cfra_coalesce(a);
}
void CFRunArrayDelete(id o, cfc_range_t rg) {
    cfra_t *a = cfra_of(o);
    if (!a || rg.length <= 0 || rg.location < 0 || rg.location + rg.length > a->total) return;
    long i = cfra_split(a, rg.location), j = cfra_split(a, rg.location + rg.length);
    if (i < 0 || j < 0) return;
    for (long k = i; k < j; k++) a->r[k].len = 0;
    a->total -= rg.length;
    cfra_coalesce(a);
}
/* troca o trecho rg por newLength posições com o objeto obj */
void CFRunArrayReplace(id o, cfc_range_t rg, id obj, long newLength) {
    cfra_t *a = cfra_of(o);
    if (!a) return;
    if (obj) objc_retain(obj);   /* o Delete pode soltar a última referência a obj */
    CFRunArrayDelete(o, rg);
    cfc_range_t ins = { rg.location, newLength };
    CFRunArrayInsert(o, ins, obj);
    if (obj) objc_release(obj);
}
id CFRunArrayGetValueAtIndex(id o, long loc, cfc_range_t *eff, long *block) {
    cfra_t *a = cfra_of(o);
    long start = 0;
    if (a && loc >= 0) for (long i = 0; i < a->n; i++) {
        if (loc < start + a->r[i].len) {
            if (eff) { eff->location = start; eff->length = a->r[i].len; }
            if (block) *block = i;
            return a->r[i].obj;
        }
        start += a->r[i].len;
    }
    if (eff) { eff->location = -1; eff->length = 0; }   /* kCFNotFound */
    if (block) *block = -1;
    return 0;
}
id CFRunArrayGetValueAtRunArrayIndex(id o, long block, long *len) {
    cfra_t *a = cfra_of(o);
    if (!a || block < 0 || block >= a->n) { if (len) *len = 0; return 0; }
    if (len) *len = a->r[block].len;
    return a->r[block].obj;
}
