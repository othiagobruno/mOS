/*
 * mOS libSystem — NXHashTable e NXMapTable da libobjc (<objc/hashtable2.h> e o maptable.h do objc4).
 *
 * São as tabelas escaláveis herdadas do NeXTSTEP que a libobjc ainda exporta: conjuntos (NXHashTable, com
 * protótipo {hash, isEqual, free, style} e o `info` repassado aos callbacks) e mapas chave→valor (NXMapTable,
 * callbacks que recebem a própria tabela). O cabeçalho das estruturas segue o público, porque há quem leia
 * `table->count` direto; o resto (os baldes) é nosso:
 *  - NXHashTable: encadeamento por balde (NXHashState = {balde, posição na cadeia}); dobra quando count > baldes.
 *  - NXMapTable: endereçamento aberto com sondagem linear (NXMapState = {índice}); chave vazia = NX_MAPNOTAKEY
 *    ((void *)-1), dobra com 3/4 de ocupação e a remoção reinsere o resto do grupo, para a busca não parar num buraco.
 * O runtime do mOS usa o NXMapTable para gdb_objc_realized_classes (objc_depura.c). Nada é thread-safe, como na
 * Apple (quem chama sincroniza).
 */
#include "objc.h"
#include "libc.h"

/* ================================================================ NXHashTable */
typedef struct {
    uintptr_t (*hash)(const void *info, const void *data);
    int (*isEqual)(const void *info, const void *data1, const void *data2);
    void (*free)(const void *info, void *data);
    int style;
} NXHashTablePrototype;

typedef struct {
    const NXHashTablePrototype *prototype;
    unsigned count;
    unsigned nbBuckets;
    void *buckets;
    const void *info;
} NXHashTable;

typedef struct { int i; int j; } NXHashState;

typedef struct nxh_no { void *data; struct nxh_no *next; } nxh_no_t;

uintptr_t NXPtrHash(const void *info, const void *data) { (void)info; return ((uintptr_t)data >> 16) ^ (uintptr_t)data; }
uintptr_t NXStrHash(const void *info, const void *data) {
    (void)info;
    uintptr_t h = 0;
    const unsigned char *s = data;
    if (s) while (*s) h = h * 31u + *s++;          /* mesmo valor em toda execução: a chave é o conteúdo */
    return h;
}
int NXPtrIsEqual(const void *info, const void *a, const void *b) { (void)info; return a == b; }
int NXStrIsEqual(const void *info, const void *a, const void *b) {
    (void)info;
    if (a == b) return 1;
    if (!a || !b) return 0;
    return strcmp(a, b) == 0;
}
/* free dos protótipos de ponteiro/string: os dados não são da tabela */
void NXNoEffectFree(const void *info, void *data) { (void)info; (void)data; }
void NXReallyFree(const void *info, void *data) { (void)info; free(data); }

/* dado = ponteiro para uma struct cujo 1º campo é a chave (ponteiro ou string) */
static uintptr_t ptr_struct_hash(const void *info, const void *data) { return data ? NXPtrHash(info, *(void *const *)data) : 0; }
static int ptr_struct_eq(const void *info, const void *a, const void *b) {
    (void)info;
    if (a == b) return 1;
    return a && b && *(void *const *)a == *(void *const *)b;
}
static uintptr_t str_struct_hash(const void *info, const void *data) { return data ? NXStrHash(info, *(const char *const *)data) : 0; }
static int str_struct_eq(const void *info, const void *a, const void *b) {
    if (a == b) return 1;
    return a && b && NXStrIsEqual(info, *(const char *const *)a, *(const char *const *)b);
}

const NXHashTablePrototype NXPtrPrototype = { NXPtrHash, NXPtrIsEqual, NXNoEffectFree, 0 };
const NXHashTablePrototype NXStrPrototype = { NXStrHash, NXStrIsEqual, NXNoEffectFree, 0 };
const NXHashTablePrototype NXPtrStructKeyPrototype = { ptr_struct_hash, ptr_struct_eq, NXReallyFree, 0 };
const NXHashTablePrototype NXStrStructKeyPrototype = { str_struct_hash, str_struct_eq, NXReallyFree, 0 };

static unsigned pot(unsigned n, unsigned min) { unsigned c = min; while (c < n && c < 0x40000000u) c <<= 1; return c; }
static nxh_no_t **hbk(NXHashTable *t) { return (nxh_no_t **)t->buckets; }
static unsigned hidx(NXHashTable *t, const void *d) { return (unsigned)(t->prototype->hash(t->info, d) & (t->nbBuckets - 1)); }

NXHashTable *NXCreateHashTableFromZone(NXHashTablePrototype prototype, unsigned capacity, const void *info, void *zone) {
    (void)zone;                                     /* zonas: o malloc do mOS é um só */
    NXHashTable *t = calloc(1, sizeof *t);
    NXHashTablePrototype *p = malloc(sizeof *p);
    if (!t || !p) { free(t); free(p); return 0; }
    /* hash/isEqual/free nulos: ponteiro, igualdade de ponteiro e "não libera" (como o hashtable2.h documenta) */
    p->hash = prototype.hash ? prototype.hash : NXPtrHash;
    p->isEqual = prototype.isEqual ? prototype.isEqual : NXPtrIsEqual;
    p->free = prototype.free ? prototype.free : NXNoEffectFree;
    p->style = prototype.style;
    t->prototype = p;
    t->info = info;
    t->nbBuckets = pot(capacity, 4);
    t->buckets = calloc(t->nbBuckets, sizeof(nxh_no_t *));
    if (!t->buckets) { free(p); free(t); return 0; }
    return t;
}
NXHashTable *NXCreateHashTable(NXHashTablePrototype prototype, unsigned capacity, const void *info) {
    return NXCreateHashTableFromZone(prototype, capacity, info, 0);
}

static void hash_clear(NXHashTable *t, int call_free) {
    nxh_no_t **b = hbk(t);
    for (unsigned i = 0; i < t->nbBuckets; i++) {
        nxh_no_t *n = b[i];
        while (n) {
            nxh_no_t *x = n->next;
            if (call_free) t->prototype->free(t->info, n->data);
            free(n);
            n = x;
        }
        b[i] = 0;
    }
    t->count = 0;
}
void NXFreeHashTable(NXHashTable *t) {
    if (!t) return;
    hash_clear(t, 1);
    free(t->buckets);
    free((void *)t->prototype);
    free(t);
}
void NXEmptyHashTable(NXHashTable *t) { if (t) hash_clear(t, 0); }
void NXResetHashTable(NXHashTable *t) { if (t) hash_clear(t, 1); }
unsigned NXCountHashTable(NXHashTable *t) { return t ? t->count : 0; }

static nxh_no_t *hash_find(NXHashTable *t, const void *d) {
    for (nxh_no_t *n = hbk(t)[hidx(t, d)]; n; n = n->next)
        if (t->prototype->isEqual(t->info, n->data, d)) return n;
    return 0;
}
int NXHashMember(NXHashTable *t, const void *d) { return t && hash_find(t, d) != 0; }
void *NXHashGet(NXHashTable *t, const void *d) { nxh_no_t *n = t ? hash_find(t, d) : 0; return n ? n->data : 0; }

static void hash_grow(NXHashTable *t) {
    unsigned nb = t->nbBuckets * 2;
    nxh_no_t **nbk = calloc(nb, sizeof *nbk);
    if (!nbk) return;                               /* sem memória: continua com cadeias mais longas */
    nxh_no_t **ob = hbk(t);
    unsigned onb = t->nbBuckets;
    t->buckets = nbk;
    t->nbBuckets = nb;
    for (unsigned i = 0; i < onb; i++)
        for (nxh_no_t *n = ob[i], *x; n; n = x) {
            x = n->next;
            unsigned k = hidx(t, n->data);
            n->next = nbk[k];
            nbk[k] = n;
        }
    free(ob);
}
static void *hash_add(NXHashTable *t, const void *d) {
    nxh_no_t *n = malloc(sizeof *n);
    if (!n) return 0;
    if (t->count + 1 > t->nbBuckets) hash_grow(t);
    unsigned k = hidx(t, d);
    n->data = (void *)d;
    n->next = hbk(t)[k];
    hbk(t)[k] = n;
    t->count++;
    return n;
}
void *NXHashInsert(NXHashTable *t, const void *d) {
    if (!t) return 0;
    nxh_no_t *n = hash_find(t, d);
    if (n) { void *old = n->data; n->data = (void *)d; return old; }
    hash_add(t, d);
    return 0;
}
void *NXHashInsertIfAbsent(NXHashTable *t, const void *d) {
    if (!t) return 0;
    nxh_no_t *n = hash_find(t, d);
    if (n) return n->data;
    hash_add(t, d);
    return (void *)d;
}
void *NXHashRemove(NXHashTable *t, const void *d) {
    if (!t) return 0;
    nxh_no_t **pp = &hbk(t)[hidx(t, d)];
    for (; *pp; pp = &(*pp)->next)
        if (t->prototype->isEqual(t->info, (*pp)->data, d)) {
            nxh_no_t *n = *pp;
            void *old = n->data;
            *pp = n->next;
            free(n);
            t->count--;
            return old;
        }
    return 0;
}
NXHashState NXInitHashState(NXHashTable *t) { NXHashState s = { t ? (int)t->nbBuckets - 1 : -1, 0 }; return s; }
int NXNextHashState(NXHashTable *t, NXHashState *s, void **data) {
    if (!t || !s) return 0;
    while (s->i >= 0 && (unsigned)s->i < t->nbBuckets) {
        nxh_no_t *n = hbk(t)[s->i];
        for (int k = 0; n && k < s->j; k++) n = n->next;
        if (n) { if (data) *data = n->data; s->j++; return 1; }
        s->i--;
        s->j = 0;
    }
    return 0;
}
BOOL NXCompareHashTables(NXHashTable *a, NXHashTable *b) {
    if (a == b) return YES;
    if (!a || !b || a->count != b->count) return NO;
    NXHashState s = NXInitHashState(a);
    void *d;
    while (NXNextHashState(a, &s, &d)) if (!NXHashMember(b, d)) return NO;
    return YES;
}
NXHashTable *NXCopyHashTable(NXHashTable *t) {
    if (!t) return 0;
    NXHashTable *c = NXCreateHashTable(*t->prototype, t->count, t->info);
    if (!c) return 0;
    NXHashState s = NXInitHashState(t);
    void *d;
    while (NXNextHashState(t, &s, &d)) hash_add(c, d);
    return c;
}

/* ================================================================ NXMapTable */
typedef struct NXMapTable NXMapTable;
typedef struct {
    unsigned (*hash)(NXMapTable *, const void *key);
    int (*isEqual)(NXMapTable *, const void *key1, const void *key2);
    void (*free)(NXMapTable *, void *key, void *value);
    int style;
} NXMapTablePrototype;
struct NXMapTable {
    const NXMapTablePrototype *prototype;
    unsigned count;
    unsigned nbBucketsMinusOne;
    void *buckets;
};
typedef struct { int index; } NXMapState;
typedef struct { const void *key; const void *value; } nxm_par_t;
#define NX_MAPNOTAKEY ((void *)-1)

static unsigned map_ptr_hash(NXMapTable *t, const void *k) { (void)t; return (unsigned)(((uintptr_t)k >> 3) ^ ((uintptr_t)k >> 17)); }
static int map_ptr_eq(NXMapTable *t, const void *a, const void *b) { (void)t; return a == b; }
static unsigned map_str_hash(NXMapTable *t, const void *k) { return (unsigned)NXStrHash(t, k); }
static int map_str_eq(NXMapTable *t, const void *a, const void *b) { return NXStrIsEqual(t, a, b); }
static void map_no_free(NXMapTable *t, void *k, void *v) { (void)t; (void)k; (void)v; }

const NXMapTablePrototype NXPtrValueMapPrototype = { map_ptr_hash, map_ptr_eq, map_no_free, 0 };
const NXMapTablePrototype NXStrValueMapPrototype = { map_str_hash, map_str_eq, map_no_free, 0 };

static nxm_par_t *mpar(NXMapTable *t) { return (nxm_par_t *)t->buckets; }
static nxm_par_t *map_alloc_pairs(unsigned n) {
    nxm_par_t *p = malloc(n * sizeof *p);
    for (unsigned i = 0; p && i < n; i++) { p[i].key = NX_MAPNOTAKEY; p[i].value = 0; }
    return p;
}

NXMapTable *NXCreateMapTableFromZone(NXMapTablePrototype prototype, unsigned capacity, void *zone) {
    (void)zone;
    NXMapTable *t = calloc(1, sizeof *t);
    NXMapTablePrototype *p = malloc(sizeof *p);
    if (!t || !p) { free(t); free(p); return 0; }
    p->hash = prototype.hash ? prototype.hash : map_ptr_hash;
    p->isEqual = prototype.isEqual ? prototype.isEqual : map_ptr_eq;
    p->free = prototype.free ? prototype.free : map_no_free;
    p->style = prototype.style;
    t->prototype = p;
    unsigned n = pot(capacity + capacity / 3 + 1, 4);
    t->buckets = map_alloc_pairs(n);
    if (!t->buckets) { free(p); free(t); return 0; }
    t->nbBucketsMinusOne = n - 1;
    return t;
}
NXMapTable *NXCreateMapTable(NXMapTablePrototype prototype, unsigned capacity) { return NXCreateMapTableFromZone(prototype, capacity, 0); }

void NXResetMapTable(NXMapTable *t) {
    if (!t) return;
    nxm_par_t *p = mpar(t);
    for (unsigned i = 0; i <= t->nbBucketsMinusOne; i++)
        if (p[i].key != NX_MAPNOTAKEY) {
            t->prototype->free(t, (void *)p[i].key, (void *)p[i].value);
            p[i].key = NX_MAPNOTAKEY;
            p[i].value = 0;
        }
    t->count = 0;
}
void NXFreeMapTable(NXMapTable *t) {
    if (!t) return;
    NXResetMapTable(t);
    free(t->buckets);
    free((void *)t->prototype);
    free(t);
}
unsigned NXCountMapTable(NXMapTable *t) { return t ? t->count : 0; }

/* índice do par com a chave, ou -1 */
static long map_find(NXMapTable *t, const void *key, unsigned h) {
    nxm_par_t *p = mpar(t);
    unsigned m = t->nbBucketsMinusOne;
    for (unsigned i = h & m, n = 0; n <= m; i = (i + 1) & m, n++) {
        if (p[i].key == NX_MAPNOTAKEY) return -1;
        if (p[i].key == key || t->prototype->isEqual(t, p[i].key, key)) return (long)i;
    }
    return -1;
}
void *NXMapMember(NXMapTable *t, const void *key, void **value) {
    long i = t ? map_find(t, key, t->prototype->hash(t, key)) : -1;
    if (i < 0) return NX_MAPNOTAKEY;
    if (value) *value = (void *)mpar(t)[i].value;
    return (void *)mpar(t)[i].key;
}
void *NXMapGetWithHash(NXMapTable *t, const void *key, unsigned hash) {
    long i = t ? map_find(t, key, hash) : -1;
    return i < 0 ? 0 : (void *)mpar(t)[i].value;
}
void *NXMapGet(NXMapTable *t, const void *key) { return t ? NXMapGetWithHash(t, key, t->prototype->hash(t, key)) : 0; }

static void map_put_raw(NXMapTable *t, const void *key, const void *value, unsigned h) {
    nxm_par_t *p = mpar(t);
    unsigned m = t->nbBucketsMinusOne, i = h & m;
    while (p[i].key != NX_MAPNOTAKEY) i = (i + 1) & m;
    p[i].key = key;
    p[i].value = value;
}
static int map_grow(NXMapTable *t) {
    unsigned on = t->nbBucketsMinusOne + 1, nn = on * 2;
    nxm_par_t *np = map_alloc_pairs(nn), *op = mpar(t);
    if (!np) return 0;
    t->buckets = np;
    t->nbBucketsMinusOne = nn - 1;
    for (unsigned i = 0; i < on; i++)
        if (op[i].key != NX_MAPNOTAKEY) map_put_raw(t, op[i].key, op[i].value, t->prototype->hash(t, op[i].key));
    free(op);
    return 1;
}
/* devolve o valor anterior (a chave original fica) ou NULL */
void *NXMapInsertWithHash(NXMapTable *t, const void *key, unsigned hash, const void *value) {
    if (!t || key == NX_MAPNOTAKEY) return 0;
    long i = map_find(t, key, hash);
    if (i >= 0) { void *old = (void *)mpar(t)[i].value; mpar(t)[i].value = value; return old; }
    if ((t->count + 1) * 4 > (t->nbBucketsMinusOne + 1) * 3 && !map_grow(t)) {
        if (t->count >= t->nbBucketsMinusOne) return 0;   /* sem memória e cheia: não insere */
    }
    map_put_raw(t, key, value, hash);
    t->count++;
    return 0;
}
void *NXMapInsert(NXMapTable *t, const void *key, const void *value) {
    return t ? NXMapInsertWithHash(t, key, t->prototype->hash(t, key), value) : 0;
}
void *NXMapRemove(NXMapTable *t, const void *key) {
    if (!t) return 0;
    long f = map_find(t, key, t->prototype->hash(t, key));
    if (f < 0) return 0;
    nxm_par_t *p = mpar(t);
    unsigned m = t->nbBucketsMinusOne, i = (unsigned)f;
    void *old = (void *)p[i].value;
    p[i].key = NX_MAPNOTAKEY;
    p[i].value = 0;
    t->count--;
    /* reinsere o resto do grupo contíguo: com sondagem linear, um buraco no meio esconderia as chaves de depois */
    for (unsigned j = (i + 1) & m; p[j].key != NX_MAPNOTAKEY; j = (j + 1) & m) {
        nxm_par_t e = p[j];
        p[j].key = NX_MAPNOTAKEY;
        p[j].value = 0;
        map_put_raw(t, e.key, e.value, t->prototype->hash(t, e.key));
    }
    return old;
}
NXMapState NXInitMapState(NXMapTable *t) { NXMapState s = { t ? (int)(t->nbBucketsMinusOne + 1) : 0 }; return s; }
int NXNextMapState(NXMapTable *t, NXMapState *s, const void **key, const void **value) {
    if (!t || !s) return 0;
    nxm_par_t *p = mpar(t);
    while (s->index > 0) {
        s->index--;
        if ((unsigned)s->index <= t->nbBucketsMinusOne && p[s->index].key != NX_MAPNOTAKEY) {
            if (key) *key = p[s->index].key;
            if (value) *value = p[s->index].value;
            return 1;
        }
    }
    return 0;
}
BOOL NXCompareMapTables(NXMapTable *a, NXMapTable *b) {
    if (a == b) return YES;
    if (!a || !b || a->count != b->count) return NO;
    NXMapState s = NXInitMapState(a);
    const void *k, *v;
    while (NXNextMapState(a, &s, &k, &v)) {
        void *bv = 0;
        if (NXMapMember(b, k, &bv) == NX_MAPNOTAKEY || bv != v) return NO;
    }
    return YES;
}
