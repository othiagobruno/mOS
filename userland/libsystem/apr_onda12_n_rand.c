/*
 * mOS libSystem — libapr-1, aleatório: apr_generate_random_bytes e apr_os_uuid_get (da arc4random do sistema),
 * apr_crypto_sha256_new (SHA-256 próprio, FIPS 180-4) e o gerador apr_random_* com pools de entropia, chave,
 * barreira e separação depois de fork. Código original do mOS.
 */
#include "apr_onda12_n.h"

apr_status_t apr_generate_random_bytes(unsigned char *buf, apr_size_t length) {
    arc4random_buf(buf, length);
    return APR_SUCCESS;
}

/* UUID versão 4 (aleatório), variante RFC 4122 */
apr_status_t apr_os_uuid_get(unsigned char *uuid_data) {
    arc4random_buf(uuid_data, 16);
    uuid_data[6] = (unsigned char)((uuid_data[6] & 0x0f) | 0x40);
    uuid_data[8] = (unsigned char)((uuid_data[8] & 0x3f) | 0x80);
    return APR_SUCCESS;
}

/* ================================================================ SHA-256 */
typedef struct {
    apr_uint32_t h[8];
    apr_uint64_t total;
    unsigned char bloco[64];
    unsigned int usados;
} sha256_t;

static const apr_uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98,
    0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8,
    0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819,
    0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
    0xc67178f2};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha_bloco(sha256_t *c, const unsigned char *b) {
    apr_uint32_t w[64];
    for (int i = 0; i < 16; i++)
        w[i] = (apr_uint32_t)b[4 * i] << 24 | (apr_uint32_t)b[4 * i + 1] << 16 | (apr_uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        apr_uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        apr_uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    apr_uint32_t a = c->h[0], bb = c->h[1], cc = c->h[2], d = c->h[3], e = c->h[4], f = c->h[5], g = c->h[6], h = c->h[7];
    for (int i = 0; i < 64; i++) {
        apr_uint32_t S1 = ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25);
        apr_uint32_t ch = (e & f) ^ (~e & g);
        apr_uint32_t t1 = h + S1 + ch + K256[i] + w[i];
        apr_uint32_t S0 = ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22);
        apr_uint32_t mj = (a & bb) ^ (a & cc) ^ (bb & cc);
        apr_uint32_t t2 = S0 + mj;
        h = g; g = f; f = e; e = d + t1; d = cc; cc = bb; bb = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += bb; c->h[2] += cc; c->h[3] += d;
    c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

static void sha_init(sha256_t *c) {
    static const apr_uint32_t ini[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(c->h, ini, sizeof ini);
    c->total = 0;
    c->usados = 0;
}
static void sha_add(sha256_t *c, const void *dados, apr_size_t n) {
    const unsigned char *p = dados;
    c->total += n;
    while (n) {
        unsigned int k = 64 - c->usados;
        if (k > n) k = (unsigned int)n;
        memcpy(c->bloco + c->usados, p, k);
        c->usados += k; p += k; n -= k;
        if (c->usados == 64) { sha_bloco(c, c->bloco); c->usados = 0; }
    }
}
static void sha_fim(sha256_t *c, unsigned char out[32]) {
    apr_uint64_t bits = c->total * 8;
    unsigned char pad = 0x80;
    sha_add(c, &pad, 1);
    pad = 0;
    while (c->usados != 56) sha_add(c, &pad, 1);
    unsigned char t[8];
    for (int i = 0; i < 8; i++) t[i] = (unsigned char)(bits >> (56 - 8 * i));
    sha_add(c, t, 8);
    for (int i = 0; i < 8; i++) {
        out[4 * i] = (unsigned char)(c->h[i] >> 24); out[4 * i + 1] = (unsigned char)(c->h[i] >> 16);
        out[4 * i + 2] = (unsigned char)(c->h[i] >> 8); out[4 * i + 3] = (unsigned char)c->h[i];
    }
}

void mos_apr12n_sha256(const void *dados, apr_size_t n, unsigned char saida[32]) {
    sha256_t c;
    sha_init(&c);
    sha_add(&c, dados, n);
    sha_fim(&c, saida);
}

static void h_init(apr_crypto_hash_t *h) { sha_init(h->data); }
static void h_add(apr_crypto_hash_t *h, const void *d, apr_size_t n) { sha_add(h->data, d, n); }
static void h_fim(apr_crypto_hash_t *h, unsigned char *r) { sha_fim(h->data, r); }

apr_crypto_hash_t *apr_crypto_sha256_new(apr_pool_t *p) {
    apr_crypto_hash_t *h = apr_palloc(p, sizeof *h);
    if (!h) return NULL;
    h->data = apr_palloc(p, sizeof(sha256_t));
    if (!h->data) return NULL;
    h->init = h_init;
    h->add = h_add;
    h->finish = h_fim;
    h->size = 32;
    return h;
}

/* ================================================================ apr_random */
#define RN_POOLS 32           /* pools de entropia (o i-ésimo entra a cada 2^i reseeds, como no Fortuna) */
#define RN_LIMIAR 32          /* bytes no pool 0 para um reseed */
#define RN_SEGURO 4           /* reseeds antes de dar bytes "seguros" */

typedef struct {
    unsigned char *dados;     /* hash corrente do pool */
    apr_size_t bytes;         /* entropia entrada desde o último uso */
} rn_pool_t;

struct apr_random_t {
    apr_pool_t *apr_pool;
    apr_crypto_hash_t *pool_hash, *key_hash, *prng_hash;
    rn_pool_t pools[RN_POOLS];
    unsigned char *chave;     /* key_hash->size bytes */
    unsigned char *estado;    /* prng_hash->size bytes */
    apr_uint64_t contador;
    unsigned int reseeds;
    pid_t pid;                /* do processo que viu o gerador por último */
    struct apr_random_t *prox;
};

static apr_random_t *g_geradores;
static pthread_mutex_t g_mrand = PTHREAD_MUTEX_INITIALIZER;

static apr_status_t rn_tira(void *d) {
    pthread_mutex_lock(&g_mrand);
    for (apr_random_t **pp = &g_geradores; *pp; pp = &(*pp)->prox)
        if (*pp == d) { *pp = (*pp)->prox; break; }
    pthread_mutex_unlock(&g_mrand);
    return APR_SUCCESS;
}

void apr_random_init(apr_random_t *g, apr_pool_t *p, apr_crypto_hash_t *pool_hash, apr_crypto_hash_t *key_hash,
                     apr_crypto_hash_t *prng_hash) {
    memset(g, 0, sizeof *g);
    g->apr_pool = p;
    g->pool_hash = pool_hash;
    g->key_hash = key_hash;
    g->prng_hash = prng_hash;
    for (int i = 0; i < RN_POOLS; i++) g->pools[i].dados = apr_pcalloc(p, pool_hash->size);
    g->chave = apr_pcalloc(p, key_hash->size);
    g->estado = apr_pcalloc(p, prng_hash->size);
    g->pid = getpid();
    pthread_mutex_lock(&g_mrand);
    g->prox = g_geradores;
    g_geradores = g;
    pthread_mutex_unlock(&g_mrand);
    apr_pool_cleanup_register(p, g, rn_tira, apr_pool_cleanup_null);
}

apr_random_t *apr_random_standard_new(apr_pool_t *p) {
    apr_random_t *g = apr_palloc(p, sizeof *g);
    if (!g) return NULL;
    apr_random_init(g, p, apr_crypto_sha256_new(p), apr_crypto_sha256_new(p), apr_crypto_sha256_new(p));
    return g;
}

/* chave nova = H(chave || pools usados); o pool i entra quando 2^i divide o número do reseed */
static void rn_reseed(apr_random_t *g) {
    apr_crypto_hash_t *k = g->key_hash;
    g->reseeds++;
    k->init(k);
    k->add(k, g->chave, k->size);
    for (int i = 0; i < RN_POOLS; i++) {
        if (i && (g->reseeds & ((1u << i) - 1))) break;
        k->add(k, g->pools[i].dados, g->pool_hash->size);
        memset(g->pools[i].dados, 0, g->pool_hash->size);
        g->pools[i].bytes = 0;
    }
    k->finish(k, g->chave);
    /* o estado do gerador recomeça da chave nova */
    apr_crypto_hash_t *h = g->prng_hash;
    h->init(h);
    h->add(h, g->chave, k->size);
    h->finish(h, g->estado);
    g->contador = 0;
}

void apr_random_add_entropy(apr_random_t *g, const void *entropy_, apr_size_t bytes) {
    const unsigned char *e = entropy_;
    apr_crypto_hash_t *h = g->pool_hash;
    /* espalha os bytes pelos pools em rodízio, em blocos de 8 */
    for (apr_size_t i = 0; i < bytes; i += 8) {
        apr_size_t n = bytes - i < 8 ? bytes - i : 8;
        rn_pool_t *pl = &g->pools[(i / 8) % RN_POOLS];
        h->init(h);
        h->add(h, pl->dados, h->size);
        h->add(h, e + i, n);
        h->finish(h, pl->dados);
        pl->bytes += n;
    }
    if (g->pools[0].bytes >= RN_LIMIAR) rn_reseed(g);
}

/* bloco de saída = H(estado || contador); depois de cada pedido o estado avança (H(estado || 'f')) */
static void rn_bytes(apr_random_t *g, unsigned char *out, apr_size_t n) {
    apr_crypto_hash_t *h = g->prng_hash;
    unsigned char bloco[64];
    apr_size_t tam = h->size < sizeof bloco ? h->size : sizeof bloco;
    pid_t agora = getpid();
    if (agora != g->pid) {
        /* processo filho que ninguém avisou: separa o fluxo pelo pid */
        g->pid = agora;
        apr_random_add_entropy(g, &agora, sizeof agora);
        rn_reseed(g);
    }
    while (n) {
        h->init(h);
        h->add(h, g->estado, h->size);
        h->add(h, &g->contador, sizeof g->contador);
        h->finish(h, bloco);
        g->contador++;
        apr_size_t k = n < tam ? n : tam;
        memcpy(out, bloco, k);
        out += k; n -= k;
    }
    static const unsigned char f = 'f';
    h->init(h);
    h->add(h, g->estado, h->size);
    h->add(h, &f, 1);
    h->finish(h, g->estado);
    memset(bloco, 0, sizeof bloco);
}

apr_status_t apr_random_insecure_ready(apr_random_t *r) { return r->reseeds ? APR_SUCCESS : APR_ENOTENOUGHENTROPY; }
apr_status_t apr_random_secure_ready(apr_random_t *r) {
    return r->reseeds >= RN_SEGURO ? APR_SUCCESS : APR_ENOTENOUGHENTROPY;
}
apr_status_t apr_random_insecure_bytes(apr_random_t *g, void *random, apr_size_t bytes) {
    if (apr_random_insecure_ready(g) != APR_SUCCESS) return APR_ENOTENOUGHENTROPY;
    rn_bytes(g, random, bytes);
    return APR_SUCCESS;
}
apr_status_t apr_random_secure_bytes(apr_random_t *g, void *random, apr_size_t bytes) {
    if (apr_random_secure_ready(g) != APR_SUCCESS) return APR_ENOTENOUGHENTROPY;
    rn_bytes(g, random, bytes);
    return APR_SUCCESS;
}

/* o que sai depois da barreira não deixa reconstruir o que saiu antes: troca a chave e o estado */
void apr_random_barrier(apr_random_t *g) {
    apr_crypto_hash_t *k = g->key_hash;
    static const unsigned char b = 'b';
    k->init(k);
    k->add(k, g->chave, k->size);
    k->add(k, g->estado, g->prng_hash->size);
    k->add(k, &b, 1);
    k->finish(k, g->chave);
    apr_crypto_hash_t *h = g->prng_hash;
    h->init(h);
    h->add(h, g->chave, k->size);
    h->finish(h, g->estado);
    g->contador = 0;
}

/* depois de um fork, pai e filho não podem dar os mesmos bytes: cada lado mistura o próprio pid */
void apr_random_after_fork(apr_proc_t *proc) {
    pid_t meu = proc && proc->pid ? proc->pid : getpid();
    pthread_mutex_lock(&g_mrand);
    for (apr_random_t *g = g_geradores; g; g = g->prox) {
        pid_t lado[2] = {meu, getpid()};
        g->pid = getpid();
        apr_crypto_hash_t *k = g->key_hash;
        k->init(k);
        k->add(k, g->chave, k->size);
        k->add(k, lado, sizeof lado);
        k->finish(k, g->chave);
        apr_crypto_hash_t *h = g->prng_hash;
        h->init(h);
        h->add(h, g->chave, k->size);
        h->finish(h, g->estado);
        g->contador = 0;
    }
    pthread_mutex_unlock(&g_mrand);
}
