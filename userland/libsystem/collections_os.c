/*
 * mOS libSystem — libsystem_collections: os_map_{32,64,128,str} e os_set_{32,64,128,str}_ptr (os/collections*.h).
 *
 * O struct da coleção é do chamador: { void *data; u32 count; u32 size; } (16 bytes, o layout do libsystem_collections).
 * Tabela de endereçamento aberto com sondagem linear e remoção por deslocamento para trás (sem lápides); cresce ao
 * passar de 3/4 de ocupação. No mapa o valor NULL marca a posição vazia (os_map_insert não aceita valor nulo, e
 * find devolve NULL para "não achou"); no conjunto, o ponteiro NULL. No os_set_*_ptr o elemento é um ponteiro para um
 * struct cujo primeiro campo é a chave (u32, u64, 128 bits ou const char *).
 * Os handlers de foreach/clear são blocos: devolvem bool (false para o foreach parar).
 */
#include "sys.h"

void *calloc(size_t n, size_t s);
void free(void *p);
int strcmp(const char *a, const char *b);
void abort(void);

typedef struct { u64 x[2]; } k128_t;
typedef struct { void *data; u32 count; u32 size; } os_col_t;
typedef struct { const char *name; u32 initial_size; } os_col_config_t;
typedef struct { void *isa; int flags, reserved; void *invoke; } bloco_t;

enum { K32, K64, K128, KSTR };
typedef struct { k128_t k; void *v; } slot_t;

static u64 mistura(u64 x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 27; x *= 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}
static u64 hash_de(int tipo, k128_t k) {
    switch (tipo) {
    case K32: case K64: return mistura(k.x[0]);
    case K128: return mistura(k.x[0] ^ mistura(k.x[1]));
    default: {
        u64 h = 0xcbf29ce484222325ull;
        for (const u8 *p = (const u8 *)k.x[0]; p && *p; p++) { h ^= *p; h *= 0x100000001b3ull; }
        return h;
    }
    }
}
static int iguais(int tipo, k128_t a, k128_t b) {
    if (tipo == KSTR) return a.x[0] == b.x[0] || (a.x[0] && b.x[0] && !strcmp((const char *)a.x[0], (const char *)b.x[0]));
    return a.x[0] == b.x[0] && (tipo != K128 || a.x[1] == b.x[1]);
}
/* chave de um elemento de conjunto: o primeiro campo do struct apontado */
static k128_t chave_do_ptr(int tipo, const void *p) {
    k128_t k = {{0, 0}};
    switch (tipo) {
    case K32: k.x[0] = *(const u32 *)p; break;
    case K64: k.x[0] = *(const u64 *)p; break;
    case K128: k = *(const k128_t *)p; break;
    default: k.x[0] = (u64) * (const char *const *)p; break;
    }
    return k;
}

static void col_init(os_col_t *c, const os_col_config_t *cfg) {
    u32 n = 16;
    if (cfg && cfg->initial_size) { while (n < cfg->initial_size + cfg->initial_size / 3 + 1 && n < (1u << 30)) n <<= 1; }
    c->data = calloc(n, sizeof(slot_t));
    c->size = c->data ? n : 0;
    c->count = 0;
}
static void col_destroy(os_col_t *c) { free(c->data); c->data = 0; c->count = c->size = 0; }
static long col_acha(int tipo, os_col_t *c, k128_t k) {
    if (!c->size) return -1;
    slot_t *s = c->data;
    u32 m = c->size - 1;
    for (u32 i = (u32)hash_de(tipo, k) & m, n = 0; n < c->size; i = (i + 1) & m, n++) {
        if (!s[i].v) return -1;
        if (iguais(tipo, s[i].k, k)) return i;
    }
    return -1;
}
static int col_cresce(int tipo, os_col_t *c);
static void col_poe(int tipo, os_col_t *c, k128_t k, void *v) {
    if (!v) abort();   /* como o libsystem_collections: valor nulo é erro de uso */
    long j = col_acha(tipo, c, k);
    if (j >= 0) { ((slot_t *)c->data)[j].k = k; ((slot_t *)c->data)[j].v = v; return; }
    if (((u64)c->count + 1) * 4 > (u64)c->size * 3 && !col_cresce(tipo, c)) abort();
    slot_t *s = c->data;
    u32 m = c->size - 1, i = (u32)hash_de(tipo, k) & m;
    while (s[i].v) i = (i + 1) & m;
    s[i].k = k; s[i].v = v;
    c->count++;
}
static int col_cresce(int tipo, os_col_t *c) {
    u32 n = c->size ? c->size * 2 : 16;
    slot_t *novo = calloc(n, sizeof(slot_t)), *velho = c->data;
    if (!novo) return 0;
    u32 vs = c->size;
    c->data = novo; c->size = n; c->count = 0;
    for (u32 i = 0; i < vs; i++) if (velho[i].v) col_poe(tipo, c, velho[i].k, velho[i].v);
    free(velho);
    return 1;
}
/* remoção por deslocamento para trás: puxa para o buraco os elementos da mesma sequência que podem ocupá-lo */
static void *col_tira(int tipo, os_col_t *c, k128_t k) {
    long j = col_acha(tipo, c, k);
    if (j < 0) return 0;
    slot_t *s = c->data;
    u32 m = c->size - 1, i = (u32)j;
    void *v = s[i].v;
    for (u32 p = (i + 1) & m; s[p].v; p = (p + 1) & m) {
        u32 casa = (u32)hash_de(tipo, s[p].k) & m;
        /* o elemento em p pode ir para i se a casa dele não está em (i, p] (circular) */
        int fica = i <= p ? (casa > i && casa <= p) : (casa > i || casa <= p);
        if (!fica) { s[i] = s[p]; i = p; }
    }
    s[i].v = 0; s[i].k.x[0] = s[i].k.x[1] = 0;
    c->count--;
    return v;
}

/* ---- mapas: o bloco é bool (^)(chave, valor) */
typedef int (*cb32_t)(void *, u32, void *);
typedef int (*cb64_t)(void *, u64, void *);
typedef int (*cb128_t)(void *, k128_t, void *);
typedef int (*cbstr_t)(void *, const char *, void *);
typedef int (*cbptr_t)(void *, void *);
static int chama_mapa(int tipo, bloco_t *b, k128_t k, void *v) {
    switch (tipo) {
    case K32: return ((cb32_t)b->invoke)(b, (u32)k.x[0], v);
    case K64: return ((cb64_t)b->invoke)(b, k.x[0], v);
    case K128: return ((cb128_t)b->invoke)(b, k, v);
    default: return ((cbstr_t)b->invoke)(b, (const char *)k.x[0], v);
    }
}
static void col_foreach(int tipo, int conjunto, os_col_t *c, bloco_t *b) {
    slot_t *s = c->data;
    if (!b) return;
    for (u32 i = 0; i < c->size; i++) {
        if (!s[i].v) continue;
        int seguir = conjunto ? ((cbptr_t)b->invoke)(b, s[i].v) : chama_mapa(tipo, b, s[i].k, s[i].v);
        if (!seguir) break;
    }
}
/* clear: chama o handler para cada elemento (para o chamador liberar) e esvazia a tabela */
static void col_clear(int tipo, int conjunto, os_col_t *c, bloco_t *b) {
    slot_t *s = c->data;
    for (u32 i = 0; i < c->size; i++) {
        if (!s[i].v) continue;
        if (b) { if (conjunto) ((cbptr_t)b->invoke)(b, s[i].v); else chama_mapa(tipo, b, s[i].k, s[i].v); }
        s[i].v = 0; s[i].k.x[0] = s[i].k.x[1] = 0;
    }
    c->count = 0;
}

static k128_t k_u(u64 v) { k128_t k = {{v, 0}}; return k; }
static k128_t k_s(const char *v) { k128_t k = {{(u64)v, 0}}; return k; }

#define MAPA(suf, T, TIPO, MK) \
    void os_map_##suf##_init(os_col_t *m, const os_col_config_t *cfg) { col_init(m, cfg); } \
    void os_map_##suf##_destroy(os_col_t *m) { col_destroy(m); } \
    void os_map_##suf##_insert(os_col_t *m, T key, void *val) { col_poe(TIPO, m, MK(key), val); } \
    void *os_map_##suf##_find(os_col_t *m, T key) { long j = col_acha(TIPO, m, MK(key)); return j < 0 ? 0 : ((slot_t *)m->data)[j].v; } \
    void *os_map_##suf##_delete(os_col_t *m, T key) { return col_tira(TIPO, m, MK(key)); } \
    void os_map_##suf##_clear(os_col_t *m, bloco_t *h) { col_clear(TIPO, 0, m, h); } \
    size_t os_map_##suf##_count(os_col_t *m) { return m->count; } \
    void os_map_##suf##_foreach(os_col_t *m, bloco_t *h) { col_foreach(TIPO, 0, m, h); }
static k128_t k_128(k128_t k) { return k; }
MAPA(32, u32, K32, k_u)
MAPA(64, u64, K64, k_u)
MAPA(128, k128_t, K128, k_128)
MAPA(str, const char *, KSTR, k_s)
/* a chave guardada (o ponteiro que foi inserido) para uma chave igual */
const char *os_map_str_entry(os_col_t *m, const char *key) {
    long j = col_acha(KSTR, m, k_s(key));
    return j < 0 ? 0 : (const char *)((slot_t *)m->data)[j].k.x[0];
}

#define CONJ(suf, T, TIPO, MK) \
    void os_set_##suf##_ptr_init(os_col_t *s, const os_col_config_t *cfg) { col_init(s, cfg); } \
    void os_set_##suf##_ptr_destroy(os_col_t *s) { col_destroy(s); } \
    void os_set_##suf##_ptr_insert(os_col_t *s, void *p) { col_poe(TIPO, s, chave_do_ptr(TIPO, p), p); } \
    void *os_set_##suf##_ptr_find(os_col_t *s, T key) { long j = col_acha(TIPO, s, MK(key)); return j < 0 ? 0 : ((slot_t *)s->data)[j].v; } \
    void *os_set_##suf##_ptr_delete(os_col_t *s, T key) { return col_tira(TIPO, s, MK(key)); } \
    void os_set_##suf##_ptr_clear(os_col_t *s, bloco_t *h) { col_clear(TIPO, 1, s, h); } \
    size_t os_set_##suf##_ptr_count(os_col_t *s) { return s->count; } \
    void os_set_##suf##_ptr_foreach(os_col_t *s, bloco_t *h) { col_foreach(TIPO, 1, s, h); }
CONJ(32, u32, K32, k_u)
CONJ(64, u64, K64, k_u)
CONJ(128, k128_t, K128, k_128)
CONJ(str, const char *, KSTR, k_s)
