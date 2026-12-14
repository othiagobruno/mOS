/*
 * mOS libSystem — núcleo C das primitivas novas do CryptoKit (os arquivos Onda13 de userland/frameworks/CryptoKit):
 *
 *   SHA-3 (FIPS 202): Keccak-f[1600], SHA3-256/384/512 incrementais, SHAKE128/256.
 *   ML-KEM-768 e ML-KEM-1024 (FIPS 203), a partir da semente de 64 bytes d||z, como o CryptoKit guarda a chave.
 *   ML-DSA-65 e ML-DSA-87 (FIPS 204), a partir da semente de 32 bytes xi; assinatura "hedged" (rnd aleatório de quem
 *   chama) com o contexto da versão pura (M' = 0 || |ctx| || ctx || M).
 *   X-Wing (ML-KEM-768 + X25519, draft-connolly-cfrg-xwing-kem): semente de 32 bytes expandida por SHAKE256.
 *
 * Escrito a partir das especificações (FIPS 202/203/204 e o rascunho do X-Wing), sem código de terceiros. A aritmética
 * é a direta: ML-KEM em int32 mod 3329, ML-DSA em int64 mod 8380417, NTT pelas fórmulas das normas. Os laços não
 * dependem de segredos, salvo as amostragens por rejeição, que dependem só de dados públicos ou da semente.
 * O X25519 é o do próprio libSystem (mos_ck_x25519_public / mos_ck_x25519, cryptokit.c).
 * Todas devolvem 0 em sucesso.
 */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int mos_ck_x25519_public(const uint8_t priv[32], uint8_t pub[32]);
int mos_ck_x25519(const uint8_t priv[32], const uint8_t peer[32], uint8_t shared[32]);

typedef uint8_t pq_u8;
typedef uint64_t pq_u64;

/* apaga sem o compilador tirar a escrita */
static void pq_wipe(void *p, size_t n) {
    volatile pq_u8 *v = (volatile pq_u8 *)p;
    while (n--) *v++ = 0;
}

/* ================================================================ Keccak / SHA-3 */
static const pq_u64 pq_keccak_rc[24] = {
    0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL,
    0x000000000000808bULL, 0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL,
    0x000000000000008aULL, 0x0000000000000088ULL, 0x0000000080008009ULL, 0x000000008000000aULL,
    0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL, 0x8000000000008003ULL,
    0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
    0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL,
};
static const int pq_keccak_rot[25] = {  /* r[x + 5y] */
    0, 1, 62, 28, 27, 36, 44, 6, 55, 20, 3, 10, 43, 25, 39, 41, 45, 15, 21, 8, 18, 2, 61, 56, 14,
};
static pq_u64 pq_rol(pq_u64 v, int n) { return n ? (v << n) | (v >> (64 - n)) : v; }

static void pq_keccak_f(pq_u64 a[25]) {
    for (int round = 0; round < 24; round++) {
        pq_u64 c[5], d[5], b[25];
        for (int x = 0; x < 5; x++) c[x] = a[x] ^ a[x + 5] ^ a[x + 10] ^ a[x + 15] ^ a[x + 20];
        for (int x = 0; x < 5; x++) d[x] = c[(x + 4) % 5] ^ pq_rol(c[(x + 1) % 5], 1);
        for (int i = 0; i < 25; i++) a[i] ^= d[i % 5];
        /* rho e pi: B[y, 2x+3y] = rot(A[x, y], r[x, y]) */
        for (int x = 0; x < 5; x++)
            for (int y = 0; y < 5; y++) b[y + 5 * ((2 * x + 3 * y) % 5)] = pq_rol(a[x + 5 * y], pq_keccak_rot[x + 5 * y]);
        for (int x = 0; x < 5; x++)
            for (int y = 0; y < 5; y++) a[x + 5 * y] = b[x + 5 * y] ^ (~b[(x + 1) % 5 + 5 * y] & b[(x + 2) % 5 + 5 * y]);
        a[0] ^= pq_keccak_rc[round];
    }
}

typedef struct {
    pq_u64 s[25];
    unsigned rate;      /* bytes */
    unsigned pos;       /* bytes absorvidos no bloco atual, ou já lidos no espremer */
    pq_u8 dsep;         /* 0x06 SHA-3, 0x1f SHAKE */
    pq_u8 squeezing;
} pq_keccak;

static void pq_kinit(pq_keccak *k, unsigned rate, pq_u8 dsep) {
    memset(k, 0, sizeof *k);
    k->rate = rate;
    k->dsep = dsep;
}
static void pq_kxor(pq_keccak *k, unsigned off, pq_u8 v) { k->s[off / 8] ^= (pq_u64)v << (8 * (off % 8)); }
static pq_u8 pq_kget(const pq_keccak *k, unsigned off) { return (pq_u8)(k->s[off / 8] >> (8 * (off % 8))); }
static void pq_kabsorb(pq_keccak *k, const void *data, size_t n) {
    const pq_u8 *p = (const pq_u8 *)data;
    while (n--) {
        pq_kxor(k, k->pos++, *p++);
        if (k->pos == k->rate) { pq_keccak_f(k->s); k->pos = 0; }
    }
}
static void pq_kfinish(pq_keccak *k) {
    pq_kxor(k, k->pos, k->dsep);
    pq_kxor(k, k->rate - 1, 0x80);
    pq_keccak_f(k->s);
    k->pos = 0;
    k->squeezing = 1;
}
static void pq_ksqueeze(pq_keccak *k, void *out, size_t n) {
    pq_u8 *o = (pq_u8 *)out;
    if (!k->squeezing) pq_kfinish(k);
    while (n--) {
        if (k->pos == k->rate) { pq_keccak_f(k->s); k->pos = 0; }
        *o++ = pq_kget(k, k->pos++);
    }
}
/* atalhos de uma passada: dados em até três pedaços */
static void pq_hash3(unsigned rate, pq_u8 dsep, const void *a, size_t an, const void *b, size_t bn, const void *c, size_t cn,
                     void *out, size_t on) {
    pq_keccak k;
    pq_kinit(&k, rate, dsep);
    if (an) pq_kabsorb(&k, a, an);
    if (bn) pq_kabsorb(&k, b, bn);
    if (cn) pq_kabsorb(&k, c, cn);
    pq_ksqueeze(&k, out, on);
    pq_wipe(&k, sizeof k);
}
#define PQ_SHA3_256(a, an, b, bn, c, cn, o) pq_hash3(136, 0x06, a, an, b, bn, c, cn, o, 32)
#define PQ_SHA3_512(a, an, b, bn, c, cn, o) pq_hash3(72, 0x06, a, an, b, bn, c, cn, o, 64)
#define PQ_SHAKE256(a, an, b, bn, c, cn, o, on) pq_hash3(136, 0x1f, a, an, b, bn, c, cn, o, on)

/* ---- API incremental do SHA-3 para o Swift (SHA3_256/384/512) */
void *mos_ck_sha3_new(int bits) {
    unsigned rate = bits == 256 ? 136 : bits == 384 ? 104 : bits == 512 ? 72 : 0;
    if (!rate) return 0;
    pq_keccak *k = malloc(sizeof *k);
    if (k) pq_kinit(k, rate, 0x06);
    return k;
}
void *mos_ck_sha3_copy(const void *p) {
    pq_keccak *k = malloc(sizeof *k);
    if (k) memcpy(k, p, sizeof *k);
    return k;
}
void mos_ck_sha3_update(void *p, const void *data, size_t n) { if (p && data && n) pq_kabsorb((pq_keccak *)p, data, n); }
/* não muda o estado (o finalize do CryptoKit pode ser chamado mais de uma vez) */
void mos_ck_sha3_final(const void *p, pq_u8 *out) {
    pq_keccak k;
    memcpy(&k, p, sizeof k);
    unsigned n = (200 - k.rate) / 2;
    pq_ksqueeze(&k, out, n);
    pq_wipe(&k, sizeof k);
}
void mos_ck_sha3_free(void *p) { if (p) { pq_wipe(p, sizeof(pq_keccak)); free(p); } }
/* SHAKE de uma passada (128 ou 256) */
int mos_ck_shake(int bits, const void *in, size_t n, pq_u8 *out, size_t on) {
    if (bits != 128 && bits != 256) return -1;
    pq_hash3(bits == 128 ? 168 : 136, 0x1f, in, n, 0, 0, 0, 0, out, on);
    return 0;
}

/* ================================================================ ML-KEM (FIPS 203) */
#define KQ 3329
typedef struct { int32_t c[256]; } kpoly;

/* zetas[i] = 17^BitRev7(i) mod q, calculados na primeira vez */
static int32_t kzeta[128], kgamma[128];
static int kz_ok;
static int pq_bitrev(int v, int bits) { int r = 0; for (int i = 0; i < bits; i++) if (v & (1 << i)) r |= 1 << (bits - 1 - i); return r; }
static int32_t kpow(int32_t b, int e) { int64_t r = 1, x = b; while (e) { if (e & 1) r = r * x % KQ; x = x * x % KQ; e >>= 1; } return (int32_t)r; }
static void kz_init(void) {
    if (kz_ok) return;
    for (int i = 0; i < 128; i++) { kzeta[i] = kpow(17, pq_bitrev(i, 7)); kgamma[i] = kpow(17, 2 * pq_bitrev(i, 7) + 1); }
    kz_ok = 1;
}
static int32_t kmod(int32_t a) { a %= KQ; return a < 0 ? a + KQ : a; }

static void kntt(kpoly *f) {
    int i = 1;
    for (int len = 128; len >= 2; len >>= 1)
        for (int start = 0; start < 256; start += 2 * len) {
            int32_t z = kzeta[i++];
            for (int j = start; j < start + len; j++) {
                int32_t t = (int32_t)((int64_t)z * f->c[j + len] % KQ);
                f->c[j + len] = kmod(f->c[j] - t);
                f->c[j] = kmod(f->c[j] + t);
            }
        }
}
static void kintt(kpoly *f) {
    int i = 127;
    for (int len = 2; len <= 128; len <<= 1)
        for (int start = 0; start < 256; start += 2 * len) {
            int32_t z = kzeta[i--];
            for (int j = start; j < start + len; j++) {
                int32_t t = f->c[j];
                f->c[j] = kmod(t + f->c[j + len]);
                f->c[j + len] = (int32_t)((int64_t)z * kmod(f->c[j + len] - t) % KQ);
            }
        }
    for (int j = 0; j < 256; j++) f->c[j] = (int32_t)((int64_t)f->c[j] * 3303 % KQ);
}
/* h += f * g no domínio NTT (BaseCaseMultiply) */
static void kmul_acc(kpoly *h, const kpoly *f, const kpoly *g) {
    for (int i = 0; i < 128; i++) {
        int64_t a0 = f->c[2 * i], a1 = f->c[2 * i + 1], b0 = g->c[2 * i], b1 = g->c[2 * i + 1];
        int64_t c0 = (a0 * b0 + (a1 * b1 % KQ) * kgamma[i]) % KQ, c1 = (a0 * b1 + a1 * b0) % KQ;
        h->c[2 * i] = (int32_t)((h->c[2 * i] + c0) % KQ);
        h->c[2 * i + 1] = (int32_t)((h->c[2 * i + 1] + c1) % KQ);
    }
}
/* SampleNTT(rho || j || i) por SHAKE128 */
static void ksample_ntt(kpoly *a, const pq_u8 rho[32], pq_u8 j, pq_u8 i) {
    pq_keccak k;
    pq_u8 ji[2] = {j, i}, b[3];
    pq_kinit(&k, 168, 0x1f);
    pq_kabsorb(&k, rho, 32);
    pq_kabsorb(&k, ji, 2);
    int n = 0;
    while (n < 256) {
        pq_ksqueeze(&k, b, 3);
        int32_t d1 = b[0] + 256 * (b[1] & 15), d2 = (b[1] >> 4) + 16 * b[2];
        if (d1 < KQ) a->c[n++] = d1;
        if (d2 < KQ && n < 256) a->c[n++] = d2;
    }
}
/* SamplePolyCBD_eta(PRF_eta(s, N)), eta = 2 nos dois parâmetros */
static void kcbd2(kpoly *f, const pq_u8 s[32], pq_u8 nonce) {
    pq_u8 b[128];
    PQ_SHAKE256(s, 32, &nonce, 1, 0, 0, b, 128);
    for (int i = 0; i < 256; i++) {
        int bit = 4 * i;
        int x = ((b[bit >> 3] >> (bit & 7)) & 1) + ((b[(bit + 1) >> 3] >> ((bit + 1) & 7)) & 1);
        int y = ((b[(bit + 2) >> 3] >> ((bit + 2) & 7)) & 1) + ((b[(bit + 3) >> 3] >> ((bit + 3) & 7)) & 1);
        f->c[i] = kmod(x - y);
    }
    pq_wipe(b, sizeof b);
}
/* ByteEncode_d / ByteDecode_d (d <= 12), bits em ordem little-endian */
static void kencode(pq_u8 *out, const kpoly *f, int d) {
    memset(out, 0, (size_t)32 * d);
    int bit = 0;
    for (int i = 0; i < 256; i++)
        for (int b = 0; b < d; b++, bit++) out[bit >> 3] |= (pq_u8)(((f->c[i] >> b) & 1) << (bit & 7));
}
static void kdecode(kpoly *f, const pq_u8 *in, int d) {
    int bit = 0;
    for (int i = 0; i < 256; i++) {
        int32_t v = 0;
        for (int b = 0; b < d; b++, bit++) v |= ((in[bit >> 3] >> (bit & 7)) & 1) << b;
        f->c[i] = d == 12 ? v % KQ : v;
    }
}
static int32_t kcompress(int32_t x, int d) { return (int32_t)((((int64_t)x << (d + 1)) + KQ) / (2 * KQ) & ((1 << d) - 1)); }
static int32_t kdecompress(int32_t y, int d) { return (int32_t)(((int64_t)y * KQ * 2 + (1 << d)) >> (d + 1)); }

typedef struct { int k, du, dv; } kparams;
static int kparams_of(int k, kparams *p) {
    if (k == 3) { p->k = 3; p->du = 10; p->dv = 4; return 0; }
    if (k == 4) { p->k = 4; p->du = 11; p->dv = 5; return 0; }
    return -1;
}
static size_t kek_len(int k) { return (size_t)384 * k + 32; }
static size_t kct_len(const kparams *p) { return (size_t)32 * (p->du * p->k + p->dv); }

/* K-PKE.KeyGen(d): ek e s_hat (em NTT) */
static void kpke_keygen(const kparams *p, const pq_u8 d[32], pq_u8 *ek, kpoly *s_hat) {
    int k = p->k;
    pq_u8 g[64], kb = (pq_u8)k;
    PQ_SHA3_512(d, 32, &kb, 1, 0, 0, g);
    const pq_u8 *rho = g, *sigma = g + 32;
    kpoly *e = malloc(sizeof(kpoly) * 4 + sizeof(kpoly));
    kpoly *a = e + 4;
    pq_u8 n = 0;
    for (int i = 0; i < k; i++) { kcbd2(&s_hat[i], sigma, n++); kntt(&s_hat[i]); }
    for (int i = 0; i < k; i++) { kcbd2(&e[i], sigma, n++); kntt(&e[i]); }
    for (int i = 0; i < k; i++) {
        kpoly t = e[i];
        for (int j = 0; j < k; j++) { ksample_ntt(a, rho, (pq_u8)j, (pq_u8)i); kmul_acc(&t, a, &s_hat[j]); }
        kencode(ek + 384 * i, &t, 12);
    }
    memcpy(ek + 384 * k, rho, 32);
    pq_wipe(e, sizeof(kpoly) * 5);
    free(e);
    pq_wipe(g, sizeof g);
}
/* K-PKE.Encrypt(ek, m, r) */
static void kpke_encrypt(const kparams *p, const pq_u8 *ek, const pq_u8 m[32], const pq_u8 r[32], pq_u8 *ct) {
    int k = p->k;
    kpoly *buf = malloc(sizeof(kpoly) * 14);
    kpoly *t = buf, *y = buf + 4, *u = buf + 8, *a = buf + 12, *v = buf + 13;
    const pq_u8 *rho = ek + 384 * k;
    pq_u8 n = 0;
    for (int i = 0; i < k; i++) kdecode(&t[i], ek + 384 * i, 12);
    for (int i = 0; i < k; i++) { kcbd2(&y[i], r, n++); kntt(&y[i]); }
    for (int i = 0; i < k; i++) {
        memset(&u[i], 0, sizeof(kpoly));
        for (int j = 0; j < k; j++) { ksample_ntt(a, rho, (pq_u8)i, (pq_u8)j); kmul_acc(&u[i], a, &y[j]); }  /* A^T */
        kintt(&u[i]);
        kpoly e1;
        kcbd2(&e1, r, n++);
        for (int c = 0; c < 256; c++) u[i].c[c] = kmod(u[i].c[c] + e1.c[c]);
    }
    memset(v, 0, sizeof(kpoly));
    for (int i = 0; i < k; i++) kmul_acc(v, &t[i], &y[i]);
    kintt(v);
    kpoly e2;
    kcbd2(&e2, r, n++);
    for (int c = 0; c < 256; c++) {
        int32_t mu = ((m[c >> 3] >> (c & 7)) & 1) ? (KQ + 1) / 2 : 0;
        v->c[c] = kmod(v->c[c] + e2.c[c] + mu);
    }
    for (int i = 0; i < k; i++) {
        kpoly cu;
        for (int c = 0; c < 256; c++) cu.c[c] = kcompress(u[i].c[c], p->du);
        kencode(ct + 32 * p->du * i, &cu, p->du);
    }
    kpoly cv;
    for (int c = 0; c < 256; c++) cv.c[c] = kcompress(v->c[c], p->dv);
    kencode(ct + 32 * p->du * k, &cv, p->dv);
    pq_wipe(buf, sizeof(kpoly) * 14);
    free(buf);
}
/* K-PKE.Decrypt(s_hat, c) */
static void kpke_decrypt(const kparams *p, const kpoly *s_hat, const pq_u8 *ct, pq_u8 m[32]) {
    int k = p->k;
    kpoly w, v, u;
    memset(&w, 0, sizeof w);
    for (int i = 0; i < k; i++) {
        kdecode(&u, ct + 32 * p->du * i, p->du);
        for (int c = 0; c < 256; c++) u.c[c] = kdecompress(u.c[c], p->du);
        kntt(&u);
        kmul_acc(&w, &s_hat[i], &u);
    }
    kintt(&w);
    kdecode(&v, ct + 32 * p->du * k, p->dv);
    memset(m, 0, 32);
    for (int c = 0; c < 256; c++) {
        int32_t x = kmod(kdecompress(v.c[c], p->dv) - w.c[c]);
        m[c >> 3] |= (pq_u8)(kcompress(x, 1) << (c & 7));
    }
    pq_wipe(&w, sizeof w);
}
/* verificação de módulo do FIPS 203 (7.2): ByteEncode12(ByteDecode12(ek)) == ek */
int mos_ck_mlkem_check_ek(int k, const pq_u8 *ek) {
    kparams p;
    if (kparams_of(k, &p) || !ek) return -1;
    kpoly t;
    pq_u8 b[384];
    for (int i = 0; i < k; i++) {
        kdecode(&t, ek + 384 * i, 12);
        kencode(b, &t, 12);
        for (int j = 0; j < 384; j++) if (b[j] != ek[384 * i + j]) return -1;
    }
    return 0;
}
int mos_ck_mlkem_ek_len(int k) { return k == 3 || k == 4 ? (int)kek_len(k) : 0; }
int mos_ck_mlkem_ct_len(int k) { kparams p; return kparams_of(k, &p) ? 0 : (int)kct_len(&p); }
/* chave pública (ek) da semente d||z */
int mos_ck_mlkem_public(int k, const pq_u8 seed[64], pq_u8 *ek) {
    kparams p;
    if (kparams_of(k, &p) || !seed || !ek) return -1;
    kz_init();
    kpoly s[4];
    kpke_keygen(&p, seed, ek, s);
    pq_wipe(s, sizeof s);
    return 0;
}
/* Encaps_internal(ek, m): ct e K; m são 32 bytes aleatórios de quem chama */
int mos_ck_mlkem_encaps(int k, const pq_u8 *ek, const pq_u8 m[32], pq_u8 *ct, pq_u8 ss[32]) {
    kparams p;
    if (kparams_of(k, &p) || !ek || !m || !ct || !ss) return -1;
    if (mos_ck_mlkem_check_ek(k, ek)) return -1;
    kz_init();
    pq_u8 h[32], g[64];
    PQ_SHA3_256(ek, kek_len(k), 0, 0, 0, 0, h);
    PQ_SHA3_512(m, 32, h, 32, 0, 0, g);
    kpke_encrypt(&p, ek, m, g + 32, ct);
    memcpy(ss, g, 32);
    pq_wipe(g, sizeof g);
    return 0;
}
/* Decaps a partir da semente: refaz ek, s_hat e H(ek); rejeição implícita com J(z || c) */
int mos_ck_mlkem_decaps(int k, const pq_u8 seed[64], const pq_u8 *ct, pq_u8 ss[32]) {
    kparams p;
    if (kparams_of(k, &p) || !seed || !ct || !ss) return -1;
    kz_init();
    size_t ekl = kek_len(k), ctl = kct_len(&p);
    pq_u8 *ek = malloc(ekl + ctl);
    if (!ek) return -1;
    pq_u8 *ct2 = ek + ekl;
    kpoly s[4];
    kpke_keygen(&p, seed, ek, s);
    pq_u8 m[32], h[32], g[64], kbar[32];
    PQ_SHA3_256(ek, ekl, 0, 0, 0, 0, h);
    kpke_decrypt(&p, s, ct, m);
    PQ_SHA3_512(m, 32, h, 32, 0, 0, g);
    PQ_SHAKE256(seed + 32, 32, ct, ctl, 0, 0, kbar, 32);
    kpke_encrypt(&p, ek, m, g + 32, ct2);
    pq_u8 diff = 0;
    for (size_t i = 0; i < ctl; i++) diff |= ct[i] ^ ct2[i];
    pq_u8 mask = (pq_u8)(-(int)((diff | (pq_u8)-diff) >> 7 & 1));  /* 0xff se diferente */
    for (int i = 0; i < 32; i++) ss[i] = (pq_u8)((g[i] & ~mask) | (kbar[i] & mask));
    pq_wipe(s, sizeof s); pq_wipe(m, sizeof m); pq_wipe(g, sizeof g); pq_wipe(kbar, sizeof kbar);
    free(ek);
    return 0;
}

/* ================================================================ ML-DSA (FIPS 204) */
#define DQ 8380417
#define DN 256
typedef struct { int32_t c[DN]; } dpoly;
typedef struct { int k, l, eta, tau, beta, omega, ctilde; int32_t gamma1, gamma2; } dparams;
static int dparams_of(int k, dparams *p) {
    if (k == 6) { *p = (dparams){6, 5, 4, 49, 196, 55, 48, 1 << 19, (DQ - 1) / 32}; return 0; }
    if (k == 8) { *p = (dparams){8, 7, 2, 60, 120, 75, 64, 1 << 19, (DQ - 1) / 32}; return 0; }
    return -1;
}
static size_t dpk_len(const dparams *p) { return 32 + (size_t)320 * p->k; }
static size_t dsig_len(const dparams *p) { return (size_t)p->ctilde + (size_t)640 * p->l + p->omega + p->k; }
int mos_ck_mldsa_pk_len(int k) { dparams p; return dparams_of(k, &p) ? 0 : (int)dpk_len(&p); }
int mos_ck_mldsa_sig_len(int k) { dparams p; return dparams_of(k, &p) ? 0 : (int)dsig_len(&p); }

static int32_t dzeta[256];
static int dz_ok;
static int32_t dmod(int64_t a) { a %= DQ; return (int32_t)(a < 0 ? a + DQ : a); }
static void dz_init(void) {
    if (dz_ok) return;
    for (int i = 0; i < 256; i++) {
        int64_t r = 1, x = 1753;
        int e = pq_bitrev(i, 8);
        while (e) { if (e & 1) r = r * x % DQ; x = x * x % DQ; e >>= 1; }
        dzeta[i] = (int32_t)r;
    }
    dz_ok = 1;
}
static void dntt(dpoly *w) {
    int m = 0;
    for (int len = 128; len >= 1; len >>= 1)
        for (int start = 0; start < 256; start += 2 * len) {
            int64_t z = dzeta[++m];
            for (int j = start; j < start + len; j++) {
                int32_t t = dmod(z * w->c[j + len]);
                w->c[j + len] = dmod((int64_t)w->c[j] - t);
                w->c[j] = dmod((int64_t)w->c[j] + t);
            }
        }
}
static void dintt(dpoly *w) {
    int m = 256;
    for (int len = 1; len < 256; len <<= 1)
        for (int start = 0; start < 256; start += 2 * len) {
            int64_t z = DQ - dzeta[--m];
            for (int j = start; j < start + len; j++) {
                int32_t t = w->c[j];
                w->c[j] = dmod((int64_t)t + w->c[j + len]);
                w->c[j + len] = dmod(z * dmod((int64_t)t - w->c[j + len]));
            }
        }
    for (int j = 0; j < 256; j++) w->c[j] = dmod((int64_t)8347681 * w->c[j]);
}
static void dmul_acc(dpoly *h, const dpoly *a, const dpoly *b) {
    for (int i = 0; i < DN; i++) h->c[i] = dmod((int64_t)h->c[i] + (int64_t)a->c[i] * b->c[i] % DQ);
}
static void dmul(dpoly *h, const dpoly *a, const dpoly *b) {
    for (int i = 0; i < DN; i++) h->c[i] = dmod((int64_t)a->c[i] * b->c[i]);
}
/* representante centrado de a mod q */
static int32_t dcent(int32_t a) { return a > (DQ - 1) / 2 ? a - DQ : a; }
static int32_t dnorm(const dpoly *a) {
    int32_t m = 0;
    for (int i = 0; i < DN; i++) { int32_t v = dcent(a->c[i]); if (v < 0) v = -v; if (v > m) m = v; }
    return m;
}
/* RejNTTPoly(rho || s || r) por SHAKE128 */
static void drej_ntt(dpoly *a, const pq_u8 rho[32], pq_u8 s, pq_u8 r) {
    pq_keccak k;
    pq_u8 sr[2] = {s, r}, b[3];
    pq_kinit(&k, 168, 0x1f);
    pq_kabsorb(&k, rho, 32);
    pq_kabsorb(&k, sr, 2);
    int n = 0;
    while (n < DN) {
        pq_ksqueeze(&k, b, 3);
        int32_t z = ((int32_t)(b[2] & 127) << 16) | ((int32_t)b[1] << 8) | b[0];
        if (z < DQ) a->c[n++] = z;
    }
}
/* RejBoundedPoly(rho' || IntegerToBytes(r, 2)) por SHAKE256 */
static void drej_bounded(dpoly *a, const pq_u8 rho[64], int r, int eta) {
    pq_keccak k;
    pq_u8 rb[2] = {(pq_u8)r, (pq_u8)(r >> 8)}, z;
    pq_kinit(&k, 136, 0x1f);
    pq_kabsorb(&k, rho, 64);
    pq_kabsorb(&k, rb, 2);
    int n = 0;
    while (n < DN) {
        pq_ksqueeze(&k, &z, 1);
        int h[2] = {z & 15, z >> 4};
        for (int t = 0; t < 2 && n < DN; t++) {
            if (eta == 2 && h[t] < 15) a->c[n++] = dmod(2 - h[t] % 5);
            else if (eta == 4 && h[t] < 9) a->c[n++] = dmod(4 - h[t]);
        }
    }
    pq_wipe(&k, sizeof k);
}
/* Power2Round: r = r1*2^13 + r0 */
static void dpower2round(int32_t r, int32_t *r1, int32_t *r0) {
    int32_t v = r & ((1 << 13) - 1);
    if (v > (1 << 12)) v -= 1 << 13;
    *r0 = v;
    *r1 = (r - v) >> 13;
}
/* Decompose(r) com alfa = 2*gamma2 */
static void ddecompose(int32_t r, int32_t gamma2, int32_t *r1, int32_t *r0) {
    int32_t a = 2 * gamma2;
    int32_t v = r % a;
    if (v > gamma2) v -= a;
    if (r - v == DQ - 1) { *r1 = 0; *r0 = v - 1; }
    else { *r1 = (r - v) / a; *r0 = v; }
}
static int32_t dhigh(int32_t r, int32_t g2) { int32_t a, b; ddecompose(r, g2, &a, &b); return a; }
static int32_t dlow(int32_t r, int32_t g2) { int32_t a, b; ddecompose(r, g2, &a, &b); return b; }
static int32_t duse_hint(int h, int32_t r, int32_t g2) {
    int32_t m = (DQ - 1) / (2 * g2), r1, r0;
    ddecompose(r, g2, &r1, &r0);
    if (h && r0 > 0) return (r1 + 1) % m;
    if (h && r0 <= 0) return (r1 - 1 + m) % m;
    return r1;
}
/* SampleInBall(c~) */
static void dsample_ball(dpoly *c, const pq_u8 *ct, int ctl, int tau) {
    pq_keccak k;
    pq_u8 s[8], j;
    pq_kinit(&k, 136, 0x1f);
    pq_kabsorb(&k, ct, (size_t)ctl);
    pq_ksqueeze(&k, s, 8);
    pq_u64 h = 0;
    for (int i = 0; i < 8; i++) h |= (pq_u64)s[i] << (8 * i);
    memset(c, 0, sizeof *c);
    for (int i = DN - tau; i < DN; i++) {
        do pq_ksqueeze(&k, &j, 1); while (j > i);
        c->c[i] = c->c[j];
        c->c[j] = (h >> (i + tau - DN)) & 1 ? DQ - 1 : 1;
    }
}
/* ExpandMask(rho'', mu): coeficientes gamma1 - (20 bits) */
static void dexpand_mask(dpoly *y, const pq_u8 rho[64], int kappa) {
    pq_u8 v[640], rb[2] = {(pq_u8)kappa, (pq_u8)(kappa >> 8)};
    PQ_SHAKE256(rho, 64, rb, 2, 0, 0, v, 640);
    for (int i = 0; i < DN; i++) {
        int bit = 20 * i;
        int32_t x = 0;
        for (int b = 0; b < 20; b++, bit++) x |= ((v[bit >> 3] >> (bit & 7)) & 1) << b;
        y->c[i] = dmod((1 << 19) - x);
    }
    pq_wipe(v, sizeof v);
}
/* empacota coeficientes de 'bits' bits (já não negativos) em ordem little-endian */
static void dpack(pq_u8 *out, const int32_t *v, int bits) {
    memset(out, 0, (size_t)32 * bits);
    int bit = 0;
    for (int i = 0; i < DN; i++)
        for (int b = 0; b < bits; b++, bit++) out[bit >> 3] |= (pq_u8)(((v[i] >> b) & 1) << (bit & 7));
}
static void dunpack(int32_t *v, const pq_u8 *in, int bits) {
    int bit = 0;
    for (int i = 0; i < DN; i++) {
        int32_t x = 0;
        for (int b = 0; b < bits; b++, bit++) x |= ((in[bit >> 3] >> (bit & 7)) & 1) << b;
        v[i] = x;
    }
}

/* estado derivado da semente (KeyGen_internal): A_hat, s1, s2, t0 (em NTT), K, tr e pk */
typedef struct {
    dparams p;
    dpoly A[8 * 7];
    dpoly s1[7], s2[8], t0[8];
    pq_u8 K[32], tr[64];
    pq_u8 pk[32 + 320 * 8];
} dkey;

static void dexpand_a(dpoly *A, const dparams *p, const pq_u8 rho[32]) {
    for (int r = 0; r < p->k; r++)
        for (int s = 0; s < p->l; s++) drej_ntt(&A[r * p->l + s], rho, (pq_u8)s, (pq_u8)r);
}
static void dkeygen(dkey *key, const dparams *p, const pq_u8 xi[32]) {
    pq_u8 h[128], kl[2] = {(pq_u8)p->k, (pq_u8)p->l};
    PQ_SHAKE256(xi, 32, kl, 2, 0, 0, h, 128);
    const pq_u8 *rho = h, *rhop = h + 32;
    key->p = *p;
    memcpy(key->K, h + 96, 32);
    dexpand_a(key->A, p, rho);
    for (int r = 0; r < p->l; r++) drej_bounded(&key->s1[r], rhop, r, p->eta);
    for (int r = 0; r < p->k; r++) drej_bounded(&key->s2[r], rhop, r + p->l, p->eta);
    memcpy(key->pk, rho, 32);
    dpoly s1h[7];
    for (int r = 0; r < p->l; r++) { s1h[r] = key->s1[r]; dntt(&s1h[r]); }
    for (int r = 0; r < p->k; r++) {
        dpoly t;
        memset(&t, 0, sizeof t);
        for (int s = 0; s < p->l; s++) dmul_acc(&t, &key->A[r * p->l + s], &s1h[s]);
        dintt(&t);
        int32_t t1[DN];
        for (int i = 0; i < DN; i++) {
            int32_t v = dmod((int64_t)t.c[i] + key->s2[r].c[i]), a, b;
            dpower2round(v, &a, &b);
            t1[i] = a;
            key->t0[r].c[i] = dmod(b);
        }
        dpack(key->pk + 32 + 320 * r, t1, 10);
    }
    PQ_SHAKE256(key->pk, dpk_len(p), 0, 0, 0, 0, key->tr, 64);
    /* s1, s2 e t0 ficam em NTT para assinar */
    for (int r = 0; r < p->l; r++) dntt(&key->s1[r]);
    for (int r = 0; r < p->k; r++) { dntt(&key->s2[r]); dntt(&key->t0[r]); }
    pq_wipe(s1h, sizeof s1h);
    pq_wipe(h, sizeof h);
}

int mos_ck_mldsa_public(int k, const pq_u8 seed[32], pq_u8 *pk) {
    dparams p;
    if (dparams_of(k, &p) || !seed || !pk) return -1;
    dz_init();
    dkey *key = malloc(sizeof *key);
    if (!key) return -1;
    dkeygen(key, &p, seed);
    memcpy(pk, key->pk, dpk_len(&p));
    pq_wipe(key, sizeof *key);
    free(key);
    return 0;
}

/* w1Encode: 4 bits por coeficiente (gamma2 = (q-1)/32 nos dois parâmetros) */
static void dw1_absorb(pq_keccak *kc, const dpoly *w1, int k) {
    pq_u8 b[128];
    for (int r = 0; r < k; r++) { dpack(b, w1[r].c, 4); pq_kabsorb(kc, b, 128); }
}

/* Sign_internal com M' = 0 || |ctx| || ctx || M; rnd são 32 bytes (aleatórios no modo "hedged") */
int mos_ck_mldsa_sign(int k, const pq_u8 seed[32], const pq_u8 *msg, size_t mlen, const pq_u8 *ctx, size_t clen,
                      const pq_u8 rnd[32], pq_u8 *sig) {
    dparams p;
    if (dparams_of(k, &p) || !seed || !rnd || !sig || clen > 255 || (mlen && !msg) || (clen && !ctx)) return -1;
    dz_init();
    dkey *key = malloc(sizeof *key);
    dpoly *wk = malloc(sizeof(dpoly) * (7 + 7 + 8 + 8 + 8 + 1));
    if (!key || !wk) { free(key); free(wk); return -1; }
    dpoly *y = wk, *z = wk + 7, *w = wk + 14, *w1 = wk + 22, *hint = wk + 30, *c = wk + 38;
    dkeygen(key, &p, seed);
    pq_u8 mu[64], rhopp[64], ct[64], pre[2] = {0, (pq_u8)clen};
    pq_keccak kc;
    pq_kinit(&kc, 136, 0x1f);
    pq_kabsorb(&kc, key->tr, 64);
    pq_kabsorb(&kc, pre, 2);
    if (clen) pq_kabsorb(&kc, ctx, clen);
    if (mlen) pq_kabsorb(&kc, msg, mlen);
    pq_ksqueeze(&kc, mu, 64);
    PQ_SHAKE256(key->K, 32, rnd, 32, mu, 64, rhopp, 64);
    int rc = -1;
    for (int kappa = 0; kappa < 0x10000 - 16; kappa += p.l) {
        for (int r = 0; r < p.l; r++) { dexpand_mask(&y[r], rhopp, kappa + r); z[r] = y[r]; dntt(&z[r]); }
        for (int r = 0; r < p.k; r++) {
            memset(&w[r], 0, sizeof(dpoly));
            for (int s = 0; s < p.l; s++) dmul_acc(&w[r], &key->A[r * p.l + s], &z[s]);
            dintt(&w[r]);
            for (int i = 0; i < DN; i++) w1[r].c[i] = dhigh(w[r].c[i], p.gamma2);
        }
        pq_kinit(&kc, 136, 0x1f);
        pq_kabsorb(&kc, mu, 64);
        dw1_absorb(&kc, w1, p.k);
        pq_ksqueeze(&kc, ct, (size_t)p.ctilde);
        dsample_ball(c, ct, p.ctilde, p.tau);
        dntt(c);
        int ok = 1;
        /* z = y + c*s1 */
        for (int r = 0; r < p.l && ok; r++) {
            dmul(&z[r], c, &key->s1[r]);
            dintt(&z[r]);
            for (int i = 0; i < DN; i++) z[r].c[i] = dmod((int64_t)z[r].c[i] + y[r].c[i]);
            if (dnorm(&z[r]) >= p.gamma1 - p.beta) ok = 0;
        }
        /* r0 = LowBits(w - c*s2); dicas com c*t0 */
        int ones = 0;
        for (int r = 0; r < p.k && ok; r++) {
            dpoly cs2, ct0;
            dmul(&cs2, c, &key->s2[r]);
            dintt(&cs2);
            dmul(&ct0, c, &key->t0[r]);
            dintt(&ct0);
            if (dnorm(&ct0) >= p.gamma2) { ok = 0; break; }
            for (int i = 0; i < DN; i++) {
                int32_t wcs2 = dmod((int64_t)w[r].c[i] - cs2.c[i]);
                int32_t r0 = dlow(wcs2, p.gamma2);
                if ((r0 < 0 ? -r0 : r0) >= p.gamma2 - p.beta) { ok = 0; break; }
                /* MakeHint(-ct0, w - cs2 + ct0): HighBits(r) != HighBits(r + z) com r = w - cs2 + ct0, z = -ct0 */
                int32_t rr = dmod((int64_t)wcs2 + ct0.c[i]);
                int hb = dhigh(rr, p.gamma2) != dhigh(wcs2, p.gamma2);
                hint[r].c[i] = hb;
                ones += hb;
            }
        }
        if (!ok || ones > p.omega) continue;
        /* sigEncode */
        memcpy(sig, ct, (size_t)p.ctilde);
        pq_u8 *o = sig + p.ctilde;
        for (int r = 0; r < p.l; r++) {
            int32_t v[DN];
            for (int i = 0; i < DN; i++) v[i] = p.gamma1 - dcent(z[r].c[i]);
            dpack(o + 640 * r, v, 20);
        }
        o += 640 * p.l;
        memset(o, 0, (size_t)p.omega + p.k);
        int idx = 0;
        for (int r = 0; r < p.k; r++) {
            for (int i = 0; i < DN; i++) if (hint[r].c[i]) o[idx++] = (pq_u8)i;
            o[p.omega + r] = (pq_u8)idx;
        }
        rc = 0;
        break;
    }
    pq_wipe(key, sizeof *key);
    pq_wipe(wk, sizeof(dpoly) * 39);
    pq_wipe(rhopp, sizeof rhopp);
    free(key);
    free(wk);
    return rc;
}

int mos_ck_mldsa_verify(int k, const pq_u8 *pk, size_t pklen, const pq_u8 *msg, size_t mlen, const pq_u8 *ctx, size_t clen,
                        const pq_u8 *sig, size_t siglen) {
    dparams p;
    if (dparams_of(k, &p) || !pk || !sig || clen > 255 || (mlen && !msg) || (clen && !ctx)) return -1;
    if (pklen != dpk_len(&p) || siglen != dsig_len(&p)) return -1;
    dz_init();
    /* HintBitUnpack, com as checagens de forma do FIPS 204 */
    const pq_u8 *hb = sig + p.ctilde + 640 * p.l;
    int idx = 0;
    for (int r = 0; r < p.k; r++) {
        int end = hb[p.omega + r];
        if (end < idx || end > p.omega) return -1;
        for (int j = idx; j < end; j++) if (j > idx && hb[j] <= hb[j - 1]) return -1;
        idx = end;
    }
    for (int j = idx; j < p.omega; j++) if (hb[j]) return -1;
    dpoly *A = malloc(sizeof(dpoly) * (8 * 7 + 7 + 8 + 1));
    if (!A) return -1;
    dpoly *z = A + 8 * 7, *w = z + 7, *c = w + 8;
    dexpand_a(A, &p, pk);
    int rc = 0;
    for (int r = 0; r < p.l; r++) {
        int32_t v[DN];
        dunpack(v, sig + p.ctilde + 640 * r, 20);
        for (int i = 0; i < DN; i++) z[r].c[i] = dmod((int64_t)p.gamma1 - v[i]);
        if (dnorm(&z[r]) >= p.gamma1 - p.beta) rc = -1;
        dntt(&z[r]);
    }
    if (rc == 0) {
        pq_u8 tr[64], mu[64], ct2[64], pre[2] = {0, (pq_u8)clen};
        PQ_SHAKE256(pk, pklen, 0, 0, 0, 0, tr, 64);
        pq_keccak kc;
        pq_kinit(&kc, 136, 0x1f);
        pq_kabsorb(&kc, tr, 64);
        pq_kabsorb(&kc, pre, 2);
        if (clen) pq_kabsorb(&kc, ctx, clen);
        if (mlen) pq_kabsorb(&kc, msg, mlen);
        pq_ksqueeze(&kc, mu, 64);
        dsample_ball(c, sig, p.ctilde, p.tau);
        dntt(c);
        idx = 0;
        for (int r = 0; r < p.k; r++) {
            dpoly t1;
            int32_t v[DN];
            dunpack(v, pk + 32 + 320 * r, 10);
            for (int i = 0; i < DN; i++) t1.c[i] = dmod((int64_t)v[i] << 13);
            dntt(&t1);
            memset(&w[r], 0, sizeof(dpoly));
            for (int s = 0; s < p.l; s++) dmul_acc(&w[r], &A[r * p.l + s], &z[s]);
            for (int i = 0; i < DN; i++) w[r].c[i] = dmod((int64_t)w[r].c[i] - (int64_t)c->c[i] * t1.c[i] % DQ);
            dintt(&w[r]);
            int end = hb[p.omega + r], j = idx;
            for (int i = 0; i < DN; i++) {
                int h = j < end && hb[j] == i;
                if (h) j++;
                w[r].c[i] = duse_hint(h, w[r].c[i], p.gamma2);
            }
            idx = end;
        }
        pq_kinit(&kc, 136, 0x1f);
        pq_kabsorb(&kc, mu, 64);
        dw1_absorb(&kc, w, p.k);
        pq_ksqueeze(&kc, ct2, (size_t)p.ctilde);
        pq_u8 d = 0;
        for (int i = 0; i < p.ctilde; i++) d |= ct2[i] ^ sig[i];
        rc = d ? -1 : 0;
    }
    free(A);
    return rc;
}

/* ================================================================ X-Wing (ML-KEM-768 + X25519) */
static const pq_u8 xw_label[6] = {0x5c, 0x2e, 0x2f, 0x2f, 0x5e, 0x5c};   /* "\.//^\" */
/* (d||z, sk_X) = SHAKE256(semente, 96) */
static void xw_expand(const pq_u8 seed[32], pq_u8 out[96]) { PQ_SHAKE256(seed, 32, 0, 0, 0, 0, out, 96); }
static void xw_combine(const pq_u8 ssm[32], const pq_u8 ssx[32], const pq_u8 ctx[32], const pq_u8 pkx[32], pq_u8 ss[32]) {
    pq_keccak k;
    pq_kinit(&k, 136, 0x06);
    pq_kabsorb(&k, ssm, 32);
    pq_kabsorb(&k, ssx, 32);
    pq_kabsorb(&k, ctx, 32);
    pq_kabsorb(&k, pkx, 32);
    pq_kabsorb(&k, xw_label, 6);
    pq_ksqueeze(&k, ss, 32);
    pq_wipe(&k, sizeof k);
}
/* pk = pk_M (1184) || pk_X (32) */
int mos_ck_xwing_public(const pq_u8 seed[32], pq_u8 pk[1216]) {
    if (!seed || !pk) return -1;
    pq_u8 e[96];
    xw_expand(seed, e);
    int r = mos_ck_mlkem_public(3, e, pk);
    if (!r) mos_ck_x25519_public(e + 64, pk + 1184);
    pq_wipe(e, sizeof e);
    return r;
}
/* eseed: m (32, para o ML-KEM) || ek_X (32, efêmera X25519); ct = ct_M (1088) || ct_X (32) */
int mos_ck_xwing_encaps(const pq_u8 pk[1216], const pq_u8 eseed[64], pq_u8 ct[1120], pq_u8 ss[32]) {
    if (!pk || !eseed || !ct || !ss) return -1;
    pq_u8 ssm[32], ssx[32];
    if (mos_ck_mlkem_encaps(3, pk, eseed, ct, ssm)) return -1;
    mos_ck_x25519_public(eseed + 32, ct + 1088);
    if (mos_ck_x25519(eseed + 32, pk + 1184, ssx)) { pq_wipe(ssm, 32); return -1; }
    xw_combine(ssm, ssx, ct + 1088, pk + 1184, ss);
    pq_wipe(ssm, 32); pq_wipe(ssx, 32);
    return 0;
}
int mos_ck_xwing_decaps(const pq_u8 seed[32], const pq_u8 ct[1120], pq_u8 ss[32]) {
    if (!seed || !ct || !ss) return -1;
    pq_u8 e[96], ssm[32], ssx[32], pkx[32];
    xw_expand(seed, e);
    int r = mos_ck_mlkem_decaps(3, e, ct, ssm);
    mos_ck_x25519_public(e + 64, pkx);
    if (!r && mos_ck_x25519(e + 64, ct + 1088, ssx)) r = -1;
    if (!r) xw_combine(ssm, ssx, ct + 1088, pkx, ss);
    pq_wipe(e, sizeof e); pq_wipe(ssm, 32); pq_wipe(ssx, 32);
    return r;
}
