/*
 * mOS libSystem — libapr-1, estruturas: apr_array_*, apr_table_* (chaves sem caixa, com o key_checksum do APR),
 * apr_hash_* (o hash "times 33") e apr_skiplist_* (com índices extras). Código original do mOS.
 */
#include "apr_onda12_n.h"

/* ================================================================ arrays */
static void arr_init(apr_array_header_t *a, apr_pool_t *p, int nelts, int elt_size, int limpa) {
    if (nelts < 1) nelts = 1;
    a->elts = limpa ? apr_pcalloc(p, (apr_size_t)nelts * (apr_size_t)elt_size) : apr_palloc(p, (apr_size_t)nelts * (apr_size_t)elt_size);
    a->pool = p;
    a->elt_size = elt_size;
    a->nelts = 0;
    a->nalloc = nelts;
}

apr_array_header_t *apr_array_make(apr_pool_t *p, int nelts, int elt_size) {
    apr_array_header_t *a = apr_palloc(p, sizeof *a);
    if (a) arr_init(a, p, nelts, elt_size, 1);
    return a;
}
int apr_is_empty_array(const apr_array_header_t *a) { return !a || a->nelts == 0; }

static void arr_cresce(apr_array_header_t *a, int minimo) {
    if (minimo <= a->nalloc) return;
    int novo = a->nalloc ? a->nalloc * 2 : 1;
    while (novo < minimo) novo *= 2;
    char *e = apr_pcalloc(a->pool, (apr_size_t)a->elt_size * (apr_size_t)novo);
    memcpy(e, a->elts, (apr_size_t)a->nalloc * (apr_size_t)a->elt_size);
    a->elts = e;
    a->nalloc = novo;
}

void *apr_array_push(apr_array_header_t *a) {
    arr_cresce(a, a->nelts + 1);
    ++a->nelts;
    return a->elts + (apr_size_t)a->elt_size * (apr_size_t)(a->nelts - 1);
}
void *apr_array_pop(apr_array_header_t *a) {
    if (apr_is_empty_array(a)) return NULL;
    return a->elts + (apr_size_t)a->elt_size * (apr_size_t)(--a->nelts);
}
void apr_array_clear(apr_array_header_t *a) { a->nelts = 0; }

void apr_array_cat(apr_array_header_t *dst, const apr_array_header_t *src) {
    if (!src || !src->nelts) return;
    arr_cresce(dst, dst->nelts + src->nelts);
    memcpy(dst->elts + (apr_size_t)dst->elt_size * (apr_size_t)dst->nelts, src->elts,
           (apr_size_t)src->elt_size * (apr_size_t)src->nelts);
    dst->nelts += src->nelts;
}

apr_array_header_t *apr_array_copy(apr_pool_t *p, const apr_array_header_t *arr) {
    apr_array_header_t *r = apr_palloc(p, sizeof *r);
    arr_init(r, p, arr->nalloc, arr->elt_size, 0);
    memcpy(r->elts, arr->elts, (apr_size_t)arr->elt_size * (apr_size_t)arr->nelts);
    memset(r->elts + (apr_size_t)arr->elt_size * (apr_size_t)arr->nelts, 0,
           (apr_size_t)arr->elt_size * (apr_size_t)(r->nalloc - arr->nelts));
    r->nelts = arr->nelts;
    return r;
}
/* só o cabeçalho: os elementos são os mesmos até o próximo push */
apr_array_header_t *apr_array_copy_hdr(apr_pool_t *p, const apr_array_header_t *arr) {
    apr_array_header_t *r = apr_palloc(p, sizeof *r);
    r->elts = arr->elts;
    r->pool = p;
    r->elt_size = arr->elt_size;
    r->nelts = r->nalloc = arr->nelts;
    return r;
}
apr_array_header_t *apr_array_append(apr_pool_t *p, const apr_array_header_t *first, const apr_array_header_t *second) {
    apr_array_header_t *r = apr_array_copy_hdr(p, first);
    apr_array_cat(r, second);
    return r;
}
char *apr_array_pstrcat(apr_pool_t *p, const apr_array_header_t *arr, const char sep) {
    if (!arr || arr->nelts <= 0) { char *r = apr_palloc(p, 1); *r = 0; return r; }
    char **s = (char **)arr->elts;
    apr_size_t tot = 0;
    for (int i = 0; i < arr->nelts; i++) { if (s[i]) tot += strlen(s[i]); if (sep) tot++; }
    char *r = apr_palloc(p, tot + 1), *d = r;
    for (int i = 0; i < arr->nelts; i++) {
        if (s[i]) { size_t n = strlen(s[i]); memcpy(d, s[i], n); d += n; }
        if (sep && i < arr->nelts - 1) *d++ = sep;
    }
    *d = 0;
    return r;
}

/* ================================================================ tabelas */
struct apr_table_t {
    apr_array_header_t a;                /* primeiro campo: apr_table_elts devolve ele */
};

/* os 4 primeiros bytes da chave, sem caixa (máscara 0xdf), como o key_checksum do APR */
static apr_uint32_t chk(const char *k) {
    apr_uint32_t c = (unsigned char)*k, s = c;
    s <<= 8; if (c) { c = (unsigned char)*++k; s |= c; }
    s <<= 8; if (c) { c = (unsigned char)*++k; s |= c; }
    s <<= 8; if (c) { c = (unsigned char)*++k; s |= c; }
    return s & 0xdfdfdfdfu;
}
#define ENT(t) ((apr_table_entry_t *)(t)->a.elts)

const apr_array_header_t *apr_table_elts(const apr_table_t *t) { return &t->a; }
int apr_is_empty_table(const apr_table_t *t) { return !t || t->a.nelts == 0; }

apr_table_t *apr_table_make(apr_pool_t *p, int nelts) {
    apr_table_t *t = apr_palloc(p, sizeof *t);
    arr_init(&t->a, p, nelts, sizeof(apr_table_entry_t), 0);
    return t;
}
apr_table_t *apr_table_copy(apr_pool_t *p, const apr_table_t *t) {
    apr_table_t *n = apr_palloc(p, sizeof *n);
    arr_init(&n->a, p, t->a.nalloc > 0 ? t->a.nalloc : 1, sizeof(apr_table_entry_t), 0);
    memcpy(n->a.elts, t->a.elts, (apr_size_t)t->a.nelts * sizeof(apr_table_entry_t));
    n->a.nelts = t->a.nelts;
    return n;
}
apr_table_t *apr_table_clone(apr_pool_t *p, const apr_table_t *t) {
    apr_table_t *n = apr_table_make(p, t->a.nelts);
    for (int i = 0; i < t->a.nelts; i++) apr_table_add(n, ENT(t)[i].key, ENT(t)[i].val);
    return n;
}
void apr_table_clear(apr_table_t *t) { t->a.nelts = 0; }

static int igual(const apr_table_entry_t *e, apr_uint32_t c, const char *k) {
    return e->key_checksum == c && !strcasecmp(e->key, k);
}

const char *apr_table_get(const apr_table_t *t, const char *key) {
    if (!key) return NULL;
    apr_uint32_t c = chk(key);
    for (int i = 0; i < t->a.nelts; i++) if (igual(&ENT(t)[i], c, key)) return ENT(t)[i].val;
    return NULL;
}

const char *apr_table_getm(apr_pool_t *p, const apr_table_t *t, const char *key) {
    if (!key) return NULL;
    apr_uint32_t c = chk(key);
    const char *um = NULL;
    char *junto = NULL;
    for (int i = 0; i < t->a.nelts; i++) {
        if (!igual(&ENT(t)[i], c, key)) continue;
        if (!um) um = ENT(t)[i].val;
        else junto = apr_pstrcat(p, junto ? junto : um, ",", ENT(t)[i].val, (char *)NULL);
    }
    return junto ? junto : um;
}

static void tira(apr_table_t *t, int i) {
    memmove(&ENT(t)[i], &ENT(t)[i + 1], (size_t)(t->a.nelts - i - 1) * sizeof(apr_table_entry_t));
    t->a.nelts--;
}

static void poe_val(apr_table_t *t, const char *key, const char *val) {
    apr_uint32_t c = chk(key);
    int achou = 0;
    for (int i = 0; i < t->a.nelts;) {
        if (igual(&ENT(t)[i], c, key)) {
            if (!achou) { ENT(t)[i].val = (char *)val; achou = 1; i++; }
            else tira(t, i);
        } else i++;
    }
    if (!achou) {
        apr_table_entry_t *e = apr_array_push(&t->a);
        e->key = (char *)key; e->val = (char *)val; e->key_checksum = c;
    }
}
void apr_table_set(apr_table_t *t, const char *key, const char *val) {
    apr_uint32_t c = chk(key);
    for (int i = 0; i < t->a.nelts; i++)
        if (igual(&ENT(t)[i], c, key)) { poe_val(t, ENT(t)[i].key, apr_pstrdup(t->a.pool, val)); return; }
    poe_val(t, apr_pstrdup(t->a.pool, key), apr_pstrdup(t->a.pool, val));
}
void apr_table_setn(apr_table_t *t, const char *key, const char *val) { poe_val(t, key, val); }

void apr_table_unset(apr_table_t *t, const char *key) {
    apr_uint32_t c = chk(key);
    for (int i = 0; i < t->a.nelts;) if (igual(&ENT(t)[i], c, key)) tira(t, i); else i++;
}

static void junta(apr_table_t *t, const char *key, const char *val, int copia) {
    apr_uint32_t c = chk(key);
    for (int i = 0; i < t->a.nelts; i++)
        if (igual(&ENT(t)[i], c, key)) {
            ENT(t)[i].val = apr_pstrcat(t->a.pool, ENT(t)[i].val, ", ", val, (char *)NULL);
            return;
        }
    apr_table_entry_t *e = apr_array_push(&t->a);
    e->key = copia ? apr_pstrdup(t->a.pool, key) : (char *)key;
    e->val = copia ? apr_pstrdup(t->a.pool, val) : (char *)val;
    e->key_checksum = c;
}
void apr_table_merge(apr_table_t *t, const char *key, const char *val) { junta(t, key, val, 1); }
void apr_table_mergen(apr_table_t *t, const char *key, const char *val) { junta(t, key, val, 0); }

void apr_table_add(apr_table_t *t, const char *key, const char *val) {
    apr_table_entry_t *e = apr_array_push(&t->a);
    e->key = apr_pstrdup(t->a.pool, key);
    e->val = apr_pstrdup(t->a.pool, val);
    e->key_checksum = chk(key);
}
void apr_table_addn(apr_table_t *t, const char *key, const char *val) {
    apr_table_entry_t *e = apr_array_push(&t->a);
    e->key = (char *)key;
    e->val = (char *)val;
    e->key_checksum = chk(key);
}

apr_table_t *apr_table_overlay(apr_pool_t *p, const apr_table_t *overlay, const apr_table_t *base) {
    apr_table_t *r = apr_palloc(p, sizeof *r);
    r->a.pool = p;
    r->a.elt_size = sizeof(apr_table_entry_t);
    r->a.nelts = 0;
    r->a.nalloc = overlay->a.nelts + base->a.nelts;
    if (r->a.nalloc < 1) r->a.nalloc = 1;
    r->a.elts = apr_palloc(p, (apr_size_t)r->a.nalloc * sizeof(apr_table_entry_t));
    apr_array_cat(&r->a, &overlay->a);
    apr_array_cat(&r->a, &base->a);
    return r;
}

int apr_table_vdo(apr_table_do_callback_fn_t *comp, void *rec, const apr_table_t *t, va_list vp) {
    const char *k = va_arg(vp, const char *);
    int ok = 1;
    if (!k) {
        for (int i = 0; i < t->a.nelts && ok; i++) ok = comp(rec, ENT(t)[i].key, ENT(t)[i].val) != 0;
        return ok;
    }
    for (; k && ok; k = va_arg(vp, const char *)) {
        apr_uint32_t c = chk(k);
        for (int i = 0; i < t->a.nelts && ok; i++)
            if (igual(&ENT(t)[i], c, k)) ok = comp(rec, ENT(t)[i].key, ENT(t)[i].val) != 0;
    }
    return ok;
}
int apr_table_do(apr_table_do_callback_fn_t *comp, void *rec, const apr_table_t *t, ...) {
    va_list vp;
    va_start(vp, t);
    int r = apr_table_vdo(comp, rec, t, vp);
    va_end(vp);
    return r;
}

/* chaves repetidas viram uma (na posição da primeira): SET fica com o último valor, MERGE junta com ", " */
void apr_table_compress(apr_table_t *t, unsigned flags) {
    if (flags == APR_OVERLAP_TABLES_ADD) return;
    for (int i = 0; i < t->a.nelts; i++) {
        apr_table_entry_t *e = &ENT(t)[i];
        int n = 0;
        for (int j = i + 1; j < t->a.nelts; j++) if (igual(&ENT(t)[j], e->key_checksum, e->key)) n++;
        if (!n) continue;
        if (flags == APR_OVERLAP_TABLES_MERGE) {
            apr_size_t tot = strlen(e->val);
            for (int j = i + 1; j < t->a.nelts; j++)
                if (igual(&ENT(t)[j], e->key_checksum, e->key)) tot += 2 + strlen(ENT(t)[j].val);
            char *v = apr_palloc(t->a.pool, tot + 1), *d = v;
            size_t l = strlen(e->val);
            memcpy(d, e->val, l); d += l;
            for (int j = i + 1; j < t->a.nelts; j++)
                if (igual(&ENT(t)[j], e->key_checksum, e->key)) {
                    *d++ = ','; *d++ = ' ';
                    l = strlen(ENT(t)[j].val); memcpy(d, ENT(t)[j].val, l); d += l;
                }
            *d = 0;
            e->val = v;
        } else {
            for (int j = i + 1; j < t->a.nelts; j++)
                if (igual(&ENT(t)[j], e->key_checksum, e->key)) e->val = ENT(t)[j].val;
        }
        for (int j = i + 1; j < t->a.nelts;)
            if (igual(&ENT(t)[j], e->key_checksum, e->key)) tira(t, j); else j++;
    }
}
void apr_table_overlap(apr_table_t *a, const apr_table_t *b, unsigned flags) {
    if (a->a.nelts + b->a.nelts == 0) return;
    apr_array_cat(&a->a, &b->a);
    apr_table_compress(a, flags);
}

/* ================================================================ hash */
typedef struct hent {
    struct hent *prox;
    unsigned int hash;
    const void *chave;
    apr_ssize_t klen;
    const void *val;
} hent_t;

struct apr_hash_index_t {
    apr_hash_t *ht;
    hent_t *atual, *prox;
    unsigned int indice;
};

struct apr_hash_t {
    apr_pool_t *pool;
    hent_t **baldes;
    struct apr_hash_index_t it;          /* iterador de apr_hash_first(NULL, ht) */
    unsigned int conta, max, semente;
    apr_hashfunc_t func;
    hent_t *livres;
};

static unsigned int times33(const char *key, apr_ssize_t *klen, unsigned int h) {
    const unsigned char *k = (const unsigned char *)key;
    if (*klen == APR_HASH_KEY_STRING) {
        const unsigned char *p = k;
        for (; *p; p++) h = h * 33 + *p;
        *klen = (apr_ssize_t)(p - k);
    } else
        for (apr_ssize_t i = 0; i < *klen; i++) h = h * 33 + k[i];
    return h;
}
unsigned int apr_hashfunc_default(const char *key, apr_ssize_t *klen) { return times33(key, klen, 0); }

static hent_t **novos_baldes(apr_hash_t *ht, unsigned int max) {
    return apr_pcalloc(ht->pool, sizeof(hent_t *) * (max + 1));
}

apr_hash_t *apr_hash_make(apr_pool_t *pool) {
    apr_hash_t *ht = apr_palloc(pool, sizeof *ht);
    memset(ht, 0, sizeof *ht);
    ht->pool = pool;
    ht->max = 15;
    ht->baldes = novos_baldes(ht, ht->max);
    /* semente por tabela contra colisões provocadas, como no APR 1.5+ */
    apr_time_t agora = apr_time_now();
    ht->semente = (unsigned int)((agora >> 32) ^ agora ^ (uintptr_t)pool ^ (uintptr_t)ht ^ (uintptr_t)&agora) - 1;
    return ht;
}
apr_hash_t *apr_hash_make_custom(apr_pool_t *pool, apr_hashfunc_t hash_func) {
    apr_hash_t *ht = apr_hash_make(pool);
    ht->func = hash_func;
    return ht;
}

static unsigned int calc(const apr_hash_t *ht, const void *key, apr_ssize_t *klen) {
    if (ht->func) return ht->func(key, klen);
    return times33(key, klen, ht->semente);
}

apr_hash_index_t *apr_hash_next(apr_hash_index_t *hi) {
    hi->atual = hi->prox;
    while (!hi->atual) {
        if (hi->indice > hi->ht->max) return NULL;
        hi->atual = hi->ht->baldes[hi->indice++];
    }
    hi->prox = hi->atual->prox;
    return hi;
}
apr_hash_index_t *apr_hash_first(apr_pool_t *p, apr_hash_t *ht) {
    apr_hash_index_t *hi = p ? apr_palloc(p, sizeof *hi) : &ht->it;
    hi->ht = ht;
    hi->indice = 0;
    hi->atual = hi->prox = NULL;
    return apr_hash_next(hi);
}
void apr_hash_this(apr_hash_index_t *hi, const void **key, apr_ssize_t *klen, void **val) {
    if (key) *key = hi->atual->chave;
    if (klen) *klen = hi->atual->klen;
    if (val) *val = (void *)hi->atual->val;
}
const void *apr_hash_this_key(apr_hash_index_t *hi) { return hi->atual->chave; }
apr_ssize_t apr_hash_this_key_len(apr_hash_index_t *hi) { return hi->atual->klen; }
void *apr_hash_this_val(apr_hash_index_t *hi) { return (void *)hi->atual->val; }

static void expande(apr_hash_t *ht) {
    unsigned int max = ht->max * 2 + 1;
    hent_t **nb = novos_baldes(ht, max);
    for (unsigned int i = 0; i <= ht->max; i++) {
        hent_t *e = ht->baldes[i];
        while (e) { hent_t *x = e->prox; unsigned int j = e->hash & max; e->prox = nb[j]; nb[j] = e; e = x; }
    }
    ht->baldes = nb;
    ht->max = max;
}

static hent_t **acha(apr_hash_t *ht, const void *key, apr_ssize_t klen, const void *val, unsigned int *hp) {
    unsigned int h = calc(ht, key, &klen);
    hent_t **pp = &ht->baldes[h & ht->max];
    for (; *pp; pp = &(*pp)->prox)
        if ((*pp)->hash == h && (*pp)->klen == klen && !memcmp((*pp)->chave, key, (size_t)klen)) break;
    if (!*pp && val) {
        hent_t *e = ht->livres;
        if (e) ht->livres = e->prox;
        else e = apr_palloc(ht->pool, sizeof *e);
        e->prox = NULL; e->hash = h; e->chave = key; e->klen = klen; e->val = val;
        *pp = e;
        ht->conta++;
    }
    if (hp) *hp = h;
    return pp;
}

void *apr_hash_get(apr_hash_t *ht, const void *key, apr_ssize_t klen) {
    hent_t **pp = acha(ht, key, klen, NULL, NULL);
    return *pp ? (void *)(*pp)->val : NULL;
}
void apr_hash_set(apr_hash_t *ht, const void *key, apr_ssize_t klen, const void *val) {
    hent_t **pp = acha(ht, key, klen, val, NULL);
    if (!*pp) return;
    if (!val) {
        hent_t *e = *pp;
        *pp = e->prox;
        e->prox = ht->livres;
        ht->livres = e;
        ht->conta--;
        return;
    }
    (*pp)->val = val;
    if (ht->conta > ht->max) expande(ht);
}
unsigned int apr_hash_count(apr_hash_t *ht) { return ht->conta; }
void apr_hash_clear(apr_hash_t *ht) {
    for (apr_hash_index_t *hi = apr_hash_first(NULL, ht); hi; hi = apr_hash_next(hi))
        apr_hash_set(ht, hi->atual->chave, hi->atual->klen, NULL);
}

apr_hash_t *apr_hash_copy(apr_pool_t *pool, const apr_hash_t *h) {
    apr_hash_t *ht = apr_palloc(pool, sizeof *ht);
    memset(ht, 0, sizeof *ht);
    ht->pool = pool;
    ht->max = h->max;
    ht->conta = h->conta;
    ht->semente = h->semente;
    ht->func = h->func;
    ht->baldes = novos_baldes(ht, ht->max);
    hent_t *novos = apr_palloc(pool, sizeof(hent_t) * (h->conta ? h->conta : 1));
    unsigned int k = 0;
    for (unsigned int i = 0; i <= h->max; i++) {
        hent_t **dst = &ht->baldes[i];
        for (hent_t *e = h->baldes[i]; e; e = e->prox) {
            hent_t *n = &novos[k++];
            *n = *e;
            n->prox = NULL;
            *dst = n;
            dst = &n->prox;
        }
    }
    return ht;
}

apr_hash_t *apr_hash_merge(apr_pool_t *p, const apr_hash_t *overlay, const apr_hash_t *base,
                           void *(*merger)(apr_pool_t *p, const void *key, apr_ssize_t klen, const void *h1_val,
                                           const void *h2_val, const void *data),
                           const void *data) {
    apr_hash_t *r = apr_hash_copy(p, base);
    for (unsigned int i = 0; i <= overlay->max; i++)
        for (hent_t *e = overlay->baldes[i]; e; e = e->prox) {
            hent_t **pp = acha(r, e->chave, e->klen, NULL, NULL);
            if (*pp) (*pp)->val = merger ? merger(p, e->chave, e->klen, e->val, (*pp)->val, data) : e->val;
            else apr_hash_set(r, e->chave, e->klen, e->val);
        }
    return r;
}
apr_hash_t *apr_hash_overlay(apr_pool_t *p, const apr_hash_t *overlay, const apr_hash_t *base) {
    return apr_hash_merge(p, overlay, base, NULL, NULL);
}

int apr_hash_do(apr_hash_do_callback_fn_t *comp, void *rec, const apr_hash_t *ht) {
    struct apr_hash_index_t hi = {(apr_hash_t *)ht, NULL, NULL, 0};
    int ok = 1;
    for (apr_hash_index_t *i = apr_hash_next(&hi); i && ok; i = apr_hash_next(i))
        ok = comp(rec, i->atual->chave, i->atual->klen, i->atual->val) != 0;
    return ok;
}

/* ================================================================ skiplist */
#define SL_MAXNIVEL 32

struct apr_skiplistnode {
    void *dados;
    struct apr_skiplistnode **prox;      /* um por nível */
    struct apr_skiplistnode *ant;        /* nível 0 */
    struct apr_skiplistnode *idx_prox;   /* o mesmo elemento no próximo índice */
    struct apr_skiplistnode *idx_ant;
    apr_skiplist *sl;
    int nivel;
};

struct apr_skiplist {
    apr_skiplist_compare comp, compk;
    apr_skiplistnode cabeca;             /* sentinela com SL_MAXNIVEL níveis */
    apr_skiplistnode *cab_prox[SL_MAXNIVEL];
    int altura, prealtura;
    size_t tam;
    apr_pool_t *pool;
    apr_skiplist *dono;                  /* o skiplist principal (ele mesmo, nos principais) */
    apr_skiplist **indices;              /* só no principal */
    int nindices, cindices;
    struct sl_livre { struct sl_livre *prox; size_t n; } *livres;
    apr_uint32_t semente;
};

void *apr_skiplist_alloc(apr_skiplist *sl, size_t size) {
    if (!sl->pool) return malloc(size);
    /* com pool: reaproveita um bloco devolvido de mesmo tamanho */
    for (struct sl_livre **pp = &sl->livres; *pp; pp = &(*pp)->prox)
        if ((*pp)->n == size) { struct sl_livre *l = *pp; *pp = l->prox; return (char *)l + sizeof(struct sl_livre); }
    struct sl_livre *l = apr_palloc(sl->pool, sizeof *l + size);
    if (!l) return NULL;
    l->n = size;
    return (char *)l + sizeof *l;
}
void apr_skiplist_free(apr_skiplist *sl, void *mem) {
    if (!mem) return;
    if (!sl->pool) { free(mem); return; }
    struct sl_livre *l = (struct sl_livre *)((char *)mem - sizeof(struct sl_livre));
    l->prox = sl->livres;
    sl->livres = l;
}

static apr_skiplist *sl_novo(apr_pool_t *p) {
    apr_skiplist *sl = p ? apr_pcalloc(p, sizeof *sl) : calloc(1, sizeof *sl);
    if (!sl) return NULL;
    sl->pool = p;
    sl->cabeca.prox = sl->cab_prox;
    sl->cabeca.nivel = SL_MAXNIVEL;
    sl->cabeca.sl = sl;
    sl->dono = sl;
    sl->semente = (apr_uint32_t)(uintptr_t)sl ^ 0x9e3779b9u;
    return sl;
}
apr_status_t apr_skiplist_init(apr_skiplist **sl, apr_pool_t *p) {
    *sl = sl_novo(p);
    return *sl ? APR_SUCCESS : APR_ENOMEM;
}

static int sl_nivel(apr_skiplist *sl) {
    if (sl->prealtura > 0) return sl->prealtura > SL_MAXNIVEL ? SL_MAXNIVEL : sl->prealtura;
    int n = 1;
    /* xorshift: metade dos nós sobe um nível */
    apr_uint32_t x = sl->semente;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    sl->semente = x;
    while (n < SL_MAXNIVEL && (x & 1)) { n++; x >>= 1; }
    if (n > sl->altura + 1) n = sl->altura + 1;
    return n;
}

/* posiciona: upd[i] = último nó em cada nível antes da posição; com depois != 0, depois dos iguais */
static void sl_procura(apr_skiplist *sl, void *dados, apr_skiplist_compare comp, int depois, apr_skiplistnode **upd) {
    apr_skiplistnode *x = &sl->cabeca;
    for (int i = SL_MAXNIVEL - 1; i >= 0; i--) {
        while (x->prox[i]) {
            int c = comp(dados, x->prox[i]->dados);
            if (c > 0 || (depois && c == 0)) x = x->prox[i];
            else break;
        }
        upd[i] = x;
    }
}

static apr_skiplistnode *sl_poe(apr_skiplist *sl, void *dados, apr_skiplist_compare comp, int depois) {
    apr_skiplistnode *upd[SL_MAXNIVEL];
    sl_procura(sl, dados, comp, depois, upd);
    int nv = sl_nivel(sl);
    apr_skiplistnode *n = apr_skiplist_alloc(sl, sizeof *n + sizeof(apr_skiplistnode *) * (size_t)nv);
    if (!n) return NULL;
    memset(n, 0, sizeof *n);
    n->prox = (apr_skiplistnode **)(n + 1);
    n->dados = dados;
    n->nivel = nv;
    n->sl = sl;
    for (int i = 0; i < nv; i++) { n->prox[i] = upd[i]->prox[i]; upd[i]->prox[i] = n; }
    n->ant = upd[0] == &sl->cabeca ? NULL : upd[0];
    if (n->prox[0]) n->prox[0]->ant = n;
    if (nv > sl->altura) sl->altura = nv;
    sl->tam++;
    return n;
}

static void sl_tira_um(apr_skiplistnode *n) {
    apr_skiplist *sl = n->sl;
    apr_skiplistnode *x = &sl->cabeca;
    for (int i = SL_MAXNIVEL - 1; i >= 0; i--) {
        while (x->prox[i] && x->prox[i] != n && i < n->nivel) {
            /* anda até achar o nó no nível i (a ordem pode ter iguais: compara ponteiros) */
            apr_skiplistnode *y = x->prox[i];
            apr_skiplistnode *z = n;
            int antes = 0;
            for (apr_skiplistnode *w = y; w; w = w->prox[0]) if (w == z) { antes = 1; break; }
            if (!antes) break;
            x = y;
        }
        if (i < n->nivel && x->prox[i] == n) x->prox[i] = n->prox[i];
    }
    if (n->prox[0]) n->prox[0]->ant = n->ant;
    while (sl->altura > 0 && !sl->cab_prox[sl->altura - 1]) sl->altura--;
    sl->tam--;
}

/* o grupo: o principal e os índices; o nó de cada um encadeado por idx_prox */
static apr_skiplist *sl_lista_de(apr_skiplist *sl, apr_skiplist_compare comp) {
    apr_skiplist *m = sl->dono;
    if (m->comp == comp || m->compk == comp) return m;
    for (int i = 0; i < m->nindices; i++)
        if (m->indices[i]->comp == comp || m->indices[i]->compk == comp) return m->indices[i];
    return NULL;
}

static void sl_tira_no(apr_skiplistnode *n, apr_skiplist_freefunc myfree) {
    while (n->idx_ant) n = n->idx_ant;
    void *d = n->dados;
    while (n) {
        apr_skiplistnode *x = n->idx_prox;
        apr_skiplist *dono = n->sl;
        sl_tira_um(n);
        apr_skiplist_free(dono, n);
        n = x;
    }
    if (myfree && d) myfree(d);
}

static apr_skiplistnode *sl_insere(apr_skiplist *sl, void *data, apr_skiplist_compare comp, int modo,
                                   apr_skiplist_freefunc myfree) {
    /* modo: 0 só se não existir, 1 aceita repetido, 2 troca os repetidos */
    apr_skiplist *m = sl->dono;
    if (!comp) return NULL;
    apr_skiplist *alvo = sl_lista_de(m, comp);
    if (!alvo) alvo = m;
    if (modo != 1) {
        apr_skiplistnode *it = NULL;
        void *achou = apr_skiplist_find_compare(alvo, data, &it, comp);
        if (achou && modo == 0) return NULL;
        while (achou && modo == 2) {
            sl_tira_no(it, myfree);
            it = NULL;
            achou = apr_skiplist_find_compare(alvo, data, &it, comp);
        }
    }
    apr_skiplistnode *prim = NULL, *ult = NULL, *ret = NULL;
    for (int k = -1; k < m->nindices; k++) {
        apr_skiplist *l = k < 0 ? m : m->indices[k];
        apr_skiplist_compare c = l == alvo ? comp : l->comp;
        if (!c) continue;
        apr_skiplistnode *n = sl_poe(l, data, c, 1);
        if (!n) continue;
        if (!prim) prim = n;
        if (ult) { ult->idx_prox = n; n->idx_ant = ult; }
        ult = n;
        if (l == alvo) ret = n;
    }
    return ret ? ret : prim;
}

void apr_skiplist_add_index(apr_skiplist *sl, apr_skiplist_compare comp, apr_skiplist_compare compk) {
    apr_skiplist *m = sl->dono;
    if (sl_lista_de(m, comp)) return;    /* já existe: nada muda */
    apr_skiplist *ni = sl_novo(m->pool);
    if (!ni) return;
    ni->comp = comp; ni->compk = compk;
    ni->dono = m;
    if (m->nindices == m->cindices) {
        int nc = m->cindices ? m->cindices * 2 : 4;
        apr_skiplist **v = m->pool ? apr_palloc(m->pool, sizeof *v * (size_t)nc) : malloc(sizeof *v * (size_t)nc);
        if (m->indices) memcpy(v, m->indices, sizeof *v * (size_t)m->nindices);
        if (!m->pool) free(m->indices);
        m->indices = v;
        m->cindices = nc;
    }
    m->indices[m->nindices++] = ni;
    /* reindexa: cada elemento do principal entra no índice novo, ligado no fim da cadeia */
    for (apr_skiplistnode *n = m->cab_prox[0]; n; n = n->prox[0]) {
        apr_skiplistnode *f = sl_poe(ni, n->dados, comp, 1);
        apr_skiplistnode *u = n;
        while (u->idx_prox) u = u->idx_prox;
        u->idx_prox = f; f->idx_ant = u;
    }
}

void apr_skiplist_set_compare(apr_skiplist *sl, apr_skiplist_compare comp, apr_skiplist_compare compk) {
    apr_skiplist *m = sl->dono;
    if (m->comp == comp && m->compk == compk) return;
    if (m->tam && m->comp) {
        /* troca a ordem: reconstrói o principal com a nova comparação */
        void **v = malloc(sizeof(void *) * m->tam);
        size_t n = 0;
        for (apr_skiplistnode *x = m->cab_prox[0]; x; x = x->prox[0]) v[n++] = x->dados;
        apr_skiplist_remove_all(m, NULL);
        m->comp = comp; m->compk = compk;
        for (size_t i = 0; i < n; i++) sl_insere(m, v[i], comp, 1, NULL);
        free(v);
        return;
    }
    m->comp = comp; m->compk = compk;
}

apr_skiplistnode *apr_skiplist_getlist(apr_skiplist *sl) { return sl->cab_prox[0]; }

void *apr_skiplist_find_compare(apr_skiplist *sl, void *data, apr_skiplistnode **iter, apr_skiplist_compare func) {
    apr_skiplistnode *lixo;
    if (!iter) iter = &lixo;
    *iter = NULL;
    if (!func) return NULL;
    apr_skiplist *l = sl_lista_de(sl, func);
    if (!l) l = sl;
    apr_skiplistnode *upd[SL_MAXNIVEL];
    sl_procura(l, data, func, 0, upd);
    apr_skiplistnode *n = upd[0]->prox[0];
    if (n && func(data, n->dados) == 0) { *iter = n; return n->dados; }
    return NULL;
}
void *apr_skiplist_find(apr_skiplist *sl, void *data, apr_skiplistnode **iter) {
    apr_skiplist_compare c = sl->compk ? sl->compk : sl->comp;
    return apr_skiplist_find_compare(sl, data, iter, c);
}
void *apr_skiplist_last_compare(apr_skiplist *sl, void *data, apr_skiplistnode **iter, apr_skiplist_compare comp) {
    apr_skiplistnode *lixo;
    if (!iter) iter = &lixo;
    *iter = NULL;
    if (!comp) return NULL;
    apr_skiplist *l = sl_lista_de(sl, comp);
    if (!l) l = sl;
    apr_skiplistnode *upd[SL_MAXNIVEL];
    sl_procura(l, data, comp, 1, upd);
    apr_skiplistnode *n = upd[0];
    if (n != &l->cabeca && comp(data, n->dados) == 0) { *iter = n; return n->dados; }
    return NULL;
}
void *apr_skiplist_last(apr_skiplist *sl, void *data, apr_skiplistnode **iter) {
    return apr_skiplist_last_compare(sl, data, iter, sl->compk ? sl->compk : sl->comp);
}
void *apr_skiplist_next(apr_skiplist *sl, apr_skiplistnode **iter) {
    (void)sl;
    if (!*iter) return NULL;
    *iter = (*iter)->prox[0];
    return *iter ? (*iter)->dados : NULL;
}
void *apr_skiplist_previous(apr_skiplist *sl, apr_skiplistnode **iter) {
    (void)sl;
    if (!*iter) return NULL;
    *iter = (*iter)->ant;
    return *iter ? (*iter)->dados : NULL;
}
void *apr_skiplist_element(apr_skiplistnode *iter) { return iter ? iter->dados : NULL; }

apr_skiplistnode *apr_skiplist_insert_compare(apr_skiplist *sl, void *data, apr_skiplist_compare comp) {
    return sl_insere(sl, data, comp, 0, NULL);
}
apr_skiplistnode *apr_skiplist_insert(apr_skiplist *sl, void *data) { return sl_insere(sl, data, sl->comp, 0, NULL); }
apr_skiplistnode *apr_skiplist_add_compare(apr_skiplist *sl, void *data, apr_skiplist_compare comp) {
    return sl_insere(sl, data, comp, 1, NULL);
}
apr_skiplistnode *apr_skiplist_add(apr_skiplist *sl, void *data) { return sl_insere(sl, data, sl->comp, 1, NULL); }
apr_skiplistnode *apr_skiplist_replace_compare(apr_skiplist *sl, void *data, apr_skiplist_freefunc myfree,
                                               apr_skiplist_compare comp) {
    return sl_insere(sl, data, comp, 2, myfree);
}
apr_skiplistnode *apr_skiplist_replace(apr_skiplist *sl, void *data, apr_skiplist_freefunc myfree) {
    return sl_insere(sl, data, sl->comp, 2, myfree);
}

int apr_skiplist_remove_node(apr_skiplist *sl, apr_skiplistnode *iter, apr_skiplist_freefunc myfree) {
    (void)sl;
    if (!iter) return 0;
    sl_tira_no(iter, myfree);
    return 1;
}
int apr_skiplist_remove_compare(apr_skiplist *sl, void *data, apr_skiplist_freefunc myfree, apr_skiplist_compare comp) {
    apr_skiplistnode *it;
    if (!apr_skiplist_find_compare(sl, data, &it, comp)) return 0;
    sl_tira_no(it, myfree);
    return 1;
}
int apr_skiplist_remove(apr_skiplist *sl, void *data, apr_skiplist_freefunc myfree) {
    return apr_skiplist_remove_compare(sl, data, myfree, sl->compk ? sl->compk : sl->comp);
}

static void sl_limpa(apr_skiplist *l) {
    apr_skiplistnode *n = l->cab_prox[0];
    while (n) { apr_skiplistnode *x = n->prox[0]; apr_skiplist_free(l, n); n = x; }
    memset(l->cab_prox, 0, sizeof l->cab_prox);
    l->altura = 0;
    l->tam = 0;
}
void apr_skiplist_remove_all(apr_skiplist *sl, apr_skiplist_freefunc myfree) {
    apr_skiplist *m = sl->dono;
    if (myfree) for (apr_skiplistnode *n = m->cab_prox[0]; n; n = n->prox[0]) if (n->dados) myfree(n->dados);
    sl_limpa(m);
    for (int i = 0; i < m->nindices; i++) sl_limpa(m->indices[i]);
}
void apr_skiplist_destroy(apr_skiplist *sl, apr_skiplist_freefunc myfree) {
    apr_skiplist *m = sl->dono;
    apr_skiplist_remove_all(m, myfree);
    for (int i = 0; i < m->nindices; i++) {
        apr_skiplist *x = m->indices[i];
        if (!m->pool) free(x);
    }
    m->nindices = 0;
    if (!m->pool) {
        free(m->indices);
        m->indices = NULL;
        m->cindices = 0;
    }
}
void *apr_skiplist_pop(apr_skiplist *sl, apr_skiplist_freefunc myfree) {
    apr_skiplistnode *n = sl->cab_prox[0];
    if (!n) return NULL;
    void *d = n->dados;
    sl_tira_no(n, myfree);
    return d;
}
void *apr_skiplist_peek(apr_skiplist *sl) { return sl->cab_prox[0] ? sl->cab_prox[0]->dados : NULL; }
size_t apr_skiplist_size(const apr_skiplist *sl) { return sl->tam; }
int apr_skiplist_height(const apr_skiplist *sl) { return sl->altura; }
int apr_skiplist_preheight(const apr_skiplist *sl) { return sl->prealtura; }
void apr_skiplist_set_preheight(apr_skiplist *sl, int to) { sl->prealtura = to < 0 ? 0 : to; }

/* junta os elementos de sl2 em sl1 (com a ordem de sl1) e esvazia sl2 */
apr_skiplist *apr_skiplist_merge(apr_skiplist *sl1, apr_skiplist *sl2) {
    if (!sl2 || !sl2->tam) return sl1;
    if (!sl1 || !sl1->tam) {
        if (!sl1) return sl2;
        if (!sl1->comp) { sl1->comp = sl2->comp; sl1->compk = sl2->compk; }
    }
    for (apr_skiplistnode *n = sl2->cab_prox[0]; n; n = n->prox[0]) sl_insere(sl1, n->dados, sl1->comp, 1, NULL);
    apr_skiplist_remove_all(sl2, NULL);
    return sl1;
}
