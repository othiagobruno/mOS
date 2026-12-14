/*
 * mOS — vecLib, onda 6: inteiros grandes e operações vetoriais antigas que o Accelerate ainda exporta.
 *   - vBigNum.h: vU/vS 256, 512 e 1024 (Add, AddS, Sub, SubS, Neg, HalfMultiply, FullMultiply, Divide, Mod),
 *     deslocamentos (vLL, vLR, vA) e rotações (vL, vR) de 256/512/1024 e o vS128FullMultiply;
 *   - vBasicOps.h: as operações por elemento sobre um vetor de 128 bits passado por valor (8, 16, 32, 64 e 128 bits);
 *   - vectorOps.h: o BLAS de vFloat (vSasum, vSdot, vSgemm, vIsamax...);
 *   - Quadrature: quadrature_integrate (Gauss-Kronrod 21 pontos, adaptativo).
 * Os inteiros são little-endian (palavra de 32 bits menos significativa primeiro), como o vU128/vU256 no x86 e no
 * arm64; os tipos com sinal são complemento de dois. As matrizes do vectorOps são por linha (layout C).
 * Escolhas onde o header não diz: divisão por zero dá quociente 0 e resto = numerador; a divisão com sinal trunca
 * para zero (resto com o sinal do numerador, como o % do C); deslocamento de N bits ou mais dá 0 (ou o sinal, no
 * algébrico); a rotação usa o fator módulo a largura; vIsamax/vIsamin/vIsmax/vIsmin devolvem índice a partir de 0;
 * os "Shift2"/"Rotate2" de 64 bits usam o byte baixo de cada metade de 64 bits do fator; Even/Odd seguem a
 * numeração big-endian do header (no x86, Odd = elementos 0 e 2, Even = 1 e 3, como as versões inline do SDK).
 * quadrature_integrate: QNG = GK21 em 1, 2 e 4 subintervalos; QAG/QAGS = bisseção global do subintervalo de maior
 * erro com GK21 (sem a extrapolação épsilon de Wynn do QAGS), limites infinitos pela troca x = t / (1 - t^2) ou
 * x = a + t / (1 - t). Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double fabs(double);
double sqrt(double);
double pow(double, double);
float sqrtf(float);

/* ---------------------------------------------------------------- aritmética de n palavras de 32 bits */
#define VB6_MAXW 64 /* 2048 bits, o produto cheio de 1024 x 1024 */
static int vb6_neg_p(const uint32_t *a, int n) { return (a[n - 1] >> 31) & 1; }
static int vb6_zero_p(const uint32_t *a, int n) { for (int i = 0; i < n; i++) if (a[i]) return 0; return 1; }
static uint32_t vb6_add(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint64_t c = 0;
    for (int i = 0; i < n; i++) { c += (uint64_t)a[i] + b[i]; r[i] = (uint32_t)c; c >>= 32; }
    return (uint32_t)c;
}
static uint32_t vb6_sub(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t br = 0;
    for (int i = 0; i < n; i++) {
        uint64_t v = (uint64_t)a[i] - b[i] - br;
        r[i] = (uint32_t)v;
        br = (uint32_t)((v >> 32) & 1);
    }
    return br;
}
static void vb6_negw(const uint32_t *a, uint32_t *r, int n) {
    uint64_t c = 1;
    for (int i = 0; i < n; i++) { c += (uint64_t)(uint32_t)~a[i]; r[i] = (uint32_t)c; c >>= 32; }
}
static int vb6_cmpu(const uint32_t *a, const uint32_t *b, int n) {
    for (int i = n - 1; i >= 0; i--) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
/* r (na palavras + nb palavras) = a * b sem sinal */
static void vb6_mulu(const uint32_t *a, int na, const uint32_t *b, int nb, uint32_t *r) {
    uint32_t t[2 * VB6_MAXW];
    memset(t, 0, sizeof(uint32_t) * (size_t)(na + nb));
    for (int i = 0; i < na; i++) {
        uint64_t c = 0;
        for (int j = 0; j < nb; j++) { c += (uint64_t)a[i] * b[j] + t[i + j]; t[i + j] = (uint32_t)c; c >>= 32; }
        t[i + nb] = (uint32_t)c;
    }
    memcpy(r, t, sizeof(uint32_t) * (size_t)(na + nb));
}
/* produto com sinal, 2n palavras */
static void vb6_muls_full(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t x[VB6_MAXW], y[VB6_MAXW], t[2 * VB6_MAXW];
    int sa = vb6_neg_p(a, n), sb = vb6_neg_p(b, n);
    if (sa) vb6_negw(a, x, n); else memcpy(x, a, 4 * (size_t)n);
    if (sb) vb6_negw(b, y, n); else memcpy(y, b, 4 * (size_t)n);
    vb6_mulu(x, n, y, n, t);
    if (sa != sb) vb6_negw(t, t, 2 * n);
    memcpy(r, t, 8 * (size_t)n);
}
/* divisão sem sinal: q, rm podem ser nulos */
static void vb6_divu(const uint32_t *num, const uint32_t *den, uint32_t *q, uint32_t *rm, int n) {
    uint32_t Q[VB6_MAXW], R[VB6_MAXW];
    memset(Q, 0, 4 * (size_t)n); memset(R, 0, 4 * (size_t)n);
    if (vb6_zero_p(den, n)) {
        memcpy(R, num, 4 * (size_t)n);
    } else {
        for (int bit = n * 32 - 1; bit >= 0; bit--) {
            uint32_t top = R[n - 1] >> 31;
            for (int i = n - 1; i > 0; i--) R[i] = (R[i] << 1) | (R[i - 1] >> 31);
            R[0] = (R[0] << 1) | ((num[bit / 32] >> (bit % 32)) & 1);
            if (top || vb6_cmpu(R, den, n) >= 0) {
                vb6_sub(R, den, R, n);
                Q[bit / 32] |= 1u << (bit % 32);
            }
        }
    }
    if (q) memcpy(q, Q, 4 * (size_t)n);
    if (rm) memcpy(rm, R, 4 * (size_t)n);
}
static void vb6_divs(const uint32_t *num, const uint32_t *den, uint32_t *q, uint32_t *rm, int n) {
    uint32_t x[VB6_MAXW], y[VB6_MAXW], Q[VB6_MAXW], R[VB6_MAXW];
    int sn = vb6_neg_p(num, n), sd = vb6_neg_p(den, n);
    if (sn) vb6_negw(num, x, n); else memcpy(x, num, 4 * (size_t)n);
    if (sd) vb6_negw(den, y, n); else memcpy(y, den, 4 * (size_t)n);
    vb6_divu(x, y, Q, R, n);
    if (vb6_zero_p(y, n)) { if (q) memset(q, 0, 4 * (size_t)n); if (rm) memcpy(rm, num, 4 * (size_t)n); return; }
    if (sn != sd) vb6_negw(Q, Q, n);
    if (sn) vb6_negw(R, R, n);
    if (q) memcpy(q, Q, 4 * (size_t)n);
    if (rm) memcpy(rm, R, 4 * (size_t)n);
}
static void vb6_adds_u(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t t[VB6_MAXW];
    if (vb6_add(a, b, t, n)) memset(t, 0xff, 4 * (size_t)n);
    memcpy(r, t, 4 * (size_t)n);
}
static void vb6_sat_s(uint32_t *t, int neg, int n) {
    for (int i = 0; i < n; i++) t[i] = neg ? 0 : 0xffffffffu;
    t[n - 1] = neg ? 0x80000000u : 0x7fffffffu;
}
static void vb6_adds_s(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t t[VB6_MAXW];
    int sa = vb6_neg_p(a, n), sb = vb6_neg_p(b, n);
    vb6_add(a, b, t, n);
    if (sa == sb && vb6_neg_p(t, n) != sa) vb6_sat_s(t, sa, n);
    memcpy(r, t, 4 * (size_t)n);
}
static void vb6_subs_u(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t t[VB6_MAXW];
    if (vb6_sub(a, b, t, n)) memset(t, 0, 4 * (size_t)n);
    memcpy(r, t, 4 * (size_t)n);
}
static void vb6_subs_s(const uint32_t *a, const uint32_t *b, uint32_t *r, int n) {
    uint32_t t[VB6_MAXW];
    int sa = vb6_neg_p(a, n), sb = vb6_neg_p(b, n);
    vb6_sub(a, b, t, n);
    if (sa != sb && vb6_neg_p(t, n) != sa) vb6_sat_s(t, sa, n);
    memcpy(r, t, 4 * (size_t)n);
}
/* desloca à esquerda (dir = 0), lógico à direita (1) ou algébrico à direita (2) */
static void vb6_shift(const uint32_t *a, unsigned s, uint32_t *r, int n, int dir) {
    uint32_t t[VB6_MAXW];
    unsigned bits = (unsigned)n * 32u;
    uint32_t fill = (dir == 2 && vb6_neg_p(a, n)) ? 0xffffffffu : 0;
    if (s >= bits) { for (int i = 0; i < n; i++) r[i] = fill; return; }
    int ws = (int)(s / 32), bs = (int)(s % 32);
    for (int i = 0; i < n; i++) {
        uint32_t lo, hi;
        if (dir == 0) {
            int k = i - ws;
            lo = k >= 0 ? a[k] : 0;
            hi = (k - 1) >= 0 ? a[k - 1] : 0;
            t[i] = bs ? (lo << bs) | (hi >> (32 - bs)) : lo;
        } else {
            int k = i + ws;
            lo = k < n ? a[k] : fill;
            hi = (k + 1) < n ? a[k + 1] : fill;
            t[i] = bs ? (lo >> bs) | (hi << (32 - bs)) : lo;
        }
    }
    memcpy(r, t, 4 * (size_t)n);
}
static void vb6_rot(const uint32_t *a, unsigned s, uint32_t *r, int n, int right) {
    uint32_t x[VB6_MAXW], y[VB6_MAXW];
    unsigned bits = (unsigned)n * 32u;
    s %= bits;
    if (right) s = (bits - s) % bits;
    if (s == 0) { memcpy(x, a, 4 * (size_t)n); memcpy(r, x, 4 * (size_t)n); return; }
    vb6_shift(a, s, x, n, 0);
    vb6_shift(a, bits - s, y, n, 1);
    for (int i = 0; i < n; i++) r[i] = x[i] | y[i];
}

/* ---------------------------------------------------------------- vBigNum.h */
typedef struct { uint32_t w[4]; } vU128;
typedef struct { uint32_t w[4]; } vS128;
typedef struct { uint32_t w[8]; } vU256;
typedef struct { uint32_t w[8]; } vS256;
typedef struct { uint32_t w[16]; } vU512;
typedef struct { uint32_t w[16]; } vS512;
typedef struct { uint32_t w[32]; } vU1024;
typedef struct { uint32_t w[32]; } vS1024;

#define VB6_ARIT(T, N, S)                                                                                            \
    void T##Add(const T *a, const T *b, T *r) { uint32_t t[N]; vb6_add(a->w, b->w, t, N); memcpy(r->w, t, sizeof t); } \
    void T##Sub(const T *a, const T *b, T *r) { uint32_t t[N]; vb6_sub(a->w, b->w, t, N); memcpy(r->w, t, sizeof t); } \
    void T##AddS(const T *a, const T *b, T *r) { if (S) vb6_adds_s(a->w, b->w, r->w, N); else vb6_adds_u(a->w, b->w, r->w, N); } \
    void T##SubS(const T *a, const T *b, T *r) { if (S) vb6_subs_s(a->w, b->w, r->w, N); else vb6_subs_u(a->w, b->w, r->w, N); } \
    void T##Neg(const T *a, T *r) { uint32_t t[N]; vb6_negw(a->w, t, N); memcpy(r->w, t, sizeof t); }               \
    void T##HalfMultiply(const T *a, const T *b, T *r) {                                                              \
        uint32_t t[2 * N];                                                                                            \
        vb6_mulu(a->w, N, b->w, N, t);                                                                                \
        memcpy(r->w, t, 4 * N);                                                                                       \
    }                                                                                                                 \
    void T##Divide(const T *num, const T *den, T *q, T *rem) {                                                        \
        uint32_t Q[N], R[N];                                                                                          \
        if (S) vb6_divs(num->w, den->w, Q, R, N); else vb6_divu(num->w, den->w, Q, R, N);                             \
        if (q) memcpy(q->w, Q, sizeof Q);                                                                             \
        if (rem) memcpy(rem->w, R, sizeof R);                                                                         \
    }                                                                                                                 \
    void T##Mod(const T *num, const T *den, T *rem) {                                                                 \
        uint32_t R[N];                                                                                                \
        if (S) vb6_divs(num->w, den->w, 0, R, N); else vb6_divu(num->w, den->w, 0, R, N);                             \
        memcpy(rem->w, R, sizeof R);                                                                                  \
    }

/* o vU256Add, vU256Sub e vU256Divide já estão no accelerate_corpus.c: só os que faltam do 256 sem sinal */
void vU256AddS(const vU256 *a, const vU256 *b, vU256 *r) { vb6_adds_u(a->w, b->w, r->w, 8); }
void vU256SubS(const vU256 *a, const vU256 *b, vU256 *r) { vb6_subs_u(a->w, b->w, r->w, 8); }
void vU256Neg(const vU256 *a, vU256 *r) { uint32_t t[8]; vb6_negw(a->w, t, 8); memcpy(r->w, t, sizeof t); }
void vU256HalfMultiply(const vU256 *a, const vU256 *b, vU256 *r) { uint32_t t[16]; vb6_mulu(a->w, 8, b->w, 8, t); memcpy(r->w, t, 32); }
void vU256Mod(const vU256 *num, const vU256 *den, vU256 *rem) { uint32_t R[8]; vb6_divu(num->w, den->w, 0, R, 8); memcpy(rem->w, R, sizeof R); }
VB6_ARIT(vS256, 8, 1)
VB6_ARIT(vU512, 16, 0)
VB6_ARIT(vS512, 16, 1)
VB6_ARIT(vU1024, 32, 0)
VB6_ARIT(vS1024, 32, 1)

void vS128FullMultiply(const vS128 *a, const vS128 *b, vS256 *r) { uint32_t t[8]; vb6_muls_full(a->w, b->w, t, 4); memcpy(r->w, t, sizeof t); }
void vU256FullMultiply(const vU256 *a, const vU256 *b, vU512 *r) { uint32_t t[16]; vb6_mulu(a->w, 8, b->w, 8, t); memcpy(r->w, t, sizeof t); }
void vS256FullMultiply(const vS256 *a, const vS256 *b, vS512 *r) { uint32_t t[16]; vb6_muls_full(a->w, b->w, t, 8); memcpy(r->w, t, sizeof t); }
void vU512FullMultiply(const vU512 *a, const vU512 *b, vU1024 *r) { uint32_t t[32]; vb6_mulu(a->w, 16, b->w, 16, t); memcpy(r->w, t, sizeof t); }
void vS512FullMultiply(const vS512 *a, const vS512 *b, vS1024 *r) { uint32_t t[32]; vb6_muls_full(a->w, b->w, t, 16); memcpy(r->w, t, sizeof t); }

#define VB6_DESL(B, N)                                                                                               \
    void vLL##B##Shift(const vU##B *a, uint32_t s, vU##B *r) { vb6_shift(a->w, s, r->w, N, 0); }                     \
    void vLR##B##Shift(const vU##B *a, uint32_t s, vU##B *r) { vb6_shift(a->w, s, r->w, N, 1); }                     \
    void vA##B##Shift(const vS##B *a, uint32_t s, vS##B *r) { vb6_shift(a->w, s, r->w, N, 2); }                      \
    void vL##B##Rotate(const vU##B *a, uint32_t s, vU##B *r) { vb6_rot(a->w, s, r->w, N, 0); }                       \
    void vR##B##Rotate(const vU##B *a, uint32_t s, vU##B *r) { vb6_rot(a->w, s, r->w, N, 1); }
VB6_DESL(256, 8)
VB6_DESL(512, 16)
VB6_DESL(1024, 32)

/* ---------------------------------------------------------------- vBasicOps.h (vetor de 128 bits por valor) */
typedef uint8_t vb6_u8x16 __attribute__((vector_size(16)));
typedef int8_t vb6_s8x16 __attribute__((vector_size(16)));
typedef uint16_t vb6_u16x8 __attribute__((vector_size(16)));
typedef int16_t vb6_s16x8 __attribute__((vector_size(16)));
typedef uint32_t vb6_u32x4 __attribute__((vector_size(16)));
typedef int32_t vb6_s32x4 __attribute__((vector_size(16)));

typedef union { uint8_t b[16]; int8_t sb[16]; uint16_t h[8]; int16_t sh[8]; uint32_t w[4]; int32_t sw[4]; uint64_t q[2]; int64_t sq[2]; } vb6_v;
#define VB6_IN(x, v) vb6_v x; memcpy(&x, &(v), 16)
#define VB6_OUT(T, x) do { T r_; memcpy(&r_, &(x), 16); return r_; } while (0)

#define VB6_DIV_ELEM(NOME, T, CAMPO, ELT, CNT, SINAL)                                                                \
    T NOME(T vN, T vD, T *vRem) {                                                                                     \
        VB6_IN(n, vN); VB6_IN(d, vD);                                                                                 \
        vb6_v q, rm;                                                                                                  \
        for (int i = 0; i < CNT; i++) {                                                                               \
            ELT a = n.CAMPO[i], b = d.CAMPO[i];                                                                       \
            if (b == 0) { q.CAMPO[i] = 0; rm.CAMPO[i] = a; }                                                          \
            else if (SINAL && b == (ELT)-1) { q.CAMPO[i] = (ELT)(0u - (uint32_t)a); rm.CAMPO[i] = 0; }               \
            else { q.CAMPO[i] = (ELT)(a / b); rm.CAMPO[i] = (ELT)(a % b); }                                          \
        }                                                                                                             \
        if (vRem) memcpy(vRem, &rm, 16);                                                                              \
        VB6_OUT(T, q);                                                                                                \
    }
VB6_DIV_ELEM(vU8Divide, vb6_u8x16, b, uint8_t, 16, 0)
VB6_DIV_ELEM(vS8Divide, vb6_s8x16, sb, int8_t, 16, 1)
VB6_DIV_ELEM(vU16Divide, vb6_u16x8, h, uint16_t, 8, 0)
VB6_DIV_ELEM(vS16Divide, vb6_s16x8, sh, int16_t, 8, 1)
VB6_DIV_ELEM(vU32Divide, vb6_u32x4, w, uint32_t, 4, 0)
VB6_DIV_ELEM(vS32Divide, vb6_s32x4, sw, int32_t, 4, 1)

/* com sinal, n / -1 vira a negação em unsigned (o -2^(k-1) fica -2^(k-1), sem o estouro do C) */
vb6_u32x4 vU64Divide(vb6_u32x4 vN, vb6_u32x4 vD, vb6_u32x4 *vRem) {
    VB6_IN(n, vN); VB6_IN(d, vD);
    vb6_v q, rm;
    for (int i = 0; i < 2; i++) {
        if (d.q[i] == 0) { q.q[i] = 0; rm.q[i] = n.q[i]; }
        else { q.q[i] = n.q[i] / d.q[i]; rm.q[i] = n.q[i] % d.q[i]; }
    }
    if (vRem) memcpy(vRem, &rm, 16);
    VB6_OUT(vb6_u32x4, q);
}
vb6_s32x4 vS64Divide(vb6_s32x4 vN, vb6_s32x4 vD, vb6_s32x4 *vRem) {
    VB6_IN(n, vN); VB6_IN(d, vD);
    vb6_v q, rm;
    for (int i = 0; i < 2; i++) {
        int64_t a = n.sq[i], b = d.sq[i];
        if (b == 0) { q.sq[i] = 0; rm.sq[i] = a; }
        else if (b == -1) { q.q[i] = 0 - n.q[i]; rm.sq[i] = 0; }
        else { q.sq[i] = a / b; rm.sq[i] = a % b; }
    }
    if (vRem) memcpy(vRem, &rm, 16);
    VB6_OUT(vb6_s32x4, q);
}
vb6_u32x4 vU128Divide(vb6_u32x4 vN, vb6_u32x4 vD, vb6_u32x4 *vRem) {
    VB6_IN(n, vN); VB6_IN(d, vD);
    vb6_v q, rm;
    vb6_divu(n.w, d.w, q.w, rm.w, 4);
    if (vRem) memcpy(vRem, &rm, 16);
    VB6_OUT(vb6_u32x4, q);
}
vb6_s32x4 vS128Divide(vb6_s32x4 vN, vb6_s32x4 vD, vb6_s32x4 *vRem) {
    VB6_IN(n, vN); VB6_IN(d, vD);
    vb6_v q, rm;
    vb6_divs(n.w, d.w, q.w, rm.w, 4);
    if (vRem) memcpy(vRem, &rm, 16);
    VB6_OUT(vb6_s32x4, q);
}

#define VB6_HMUL(NOME, T, CAMPO, UT, CNT)                                                                            \
    T NOME(T vA, T vB) {                                                                                              \
        VB6_IN(a, vA); VB6_IN(b, vB);                                                                                 \
        vb6_v r;                                                                                                      \
        for (int i = 0; i < CNT; i++) r.CAMPO[i] = (UT)((uint64_t)(UT)a.CAMPO[i] * (uint64_t)(UT)b.CAMPO[i]);         \
        VB6_OUT(T, r);                                                                                                \
    }
VB6_HMUL(vU8HalfMultiply, vb6_u8x16, b, uint8_t, 16)
VB6_HMUL(vS8HalfMultiply, vb6_s8x16, b, uint8_t, 16)
VB6_HMUL(vU16HalfMultiply, vb6_u16x8, h, uint16_t, 8)
VB6_HMUL(vS16HalfMultiply, vb6_s16x8, h, uint16_t, 8)
VB6_HMUL(vU32HalfMultiply, vb6_u32x4, w, uint32_t, 4)
VB6_HMUL(vS32HalfMultiply, vb6_s32x4, w, uint32_t, 4)

/* 32 x 32 -> 64: Odd = elementos 0 e 2 (as metades baixas), Even = 1 e 3 */
static vb6_v vb6_mul32x(vb6_v a, vb6_v b, int off, int sinal) {
    vb6_v r;
    for (int i = 0; i < 2; i++) {
        if (sinal) r.sq[i] = (int64_t)a.sw[2 * i + off] * (int64_t)b.sw[2 * i + off];
        else r.q[i] = (uint64_t)a.w[2 * i + off] * (uint64_t)b.w[2 * i + off];
    }
    return r;
}
vb6_u32x4 vU32FullMulEven(vb6_u32x4 vA, vb6_u32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul32x(a, b, 1, 0); VB6_OUT(vb6_u32x4, r); }
vb6_u32x4 vU32FullMulOdd(vb6_u32x4 vA, vb6_u32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul32x(a, b, 0, 0); VB6_OUT(vb6_u32x4, r); }
vb6_s32x4 vS32FullMulEven(vb6_s32x4 vA, vb6_s32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul32x(a, b, 1, 1); VB6_OUT(vb6_s32x4, r); }
vb6_s32x4 vS32FullMulOdd(vb6_s32x4 vA, vb6_s32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul32x(a, b, 0, 1); VB6_OUT(vb6_s32x4, r); }

/* 64 x 64 -> 128 do elemento par (big-endian 0 = metade alta no x86) ou ímpar (metade baixa) */
static vb6_v vb6_mul64x(vb6_v a, vb6_v b, int lane, int sinal) {
    vb6_v r;
    uint32_t x[4] = {0}, y[4] = {0}, t[4];
    memcpy(x, &a.q[lane], 8);
    memcpy(y, &b.q[lane], 8);
    if (sinal) {
        if (a.sq[lane] < 0) { x[2] = x[3] = 0xffffffffu; }
        if (b.sq[lane] < 0) { y[2] = y[3] = 0xffffffffu; }
        uint32_t p[8];
        vb6_mulu(x, 4, y, 4, p);
        memcpy(t, p, 16);
    } else {
        uint32_t p[4];
        vb6_mulu(x, 2, y, 2, p);
        memcpy(t, p, 16);
    }
    memcpy(r.w, t, 16);
    return r;
}
vb6_u32x4 vU64FullMulEven(vb6_u32x4 vA, vb6_u32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul64x(a, b, 1, 0); VB6_OUT(vb6_u32x4, r); }
vb6_u32x4 vU64FullMulOdd(vb6_u32x4 vA, vb6_u32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul64x(a, b, 0, 0); VB6_OUT(vb6_u32x4, r); }
vb6_s32x4 vS64FullMulEven(vb6_s32x4 vA, vb6_s32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul64x(a, b, 1, 1); VB6_OUT(vb6_s32x4, r); }
vb6_s32x4 vS64FullMulOdd(vb6_s32x4 vA, vb6_s32x4 vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = vb6_mul64x(a, b, 0, 1); VB6_OUT(vb6_s32x4, r); }
vb6_u32x4 vU64HalfMultiply(vb6_u32x4 vA, vb6_u32x4 vB) {
    VB6_IN(a, vA); VB6_IN(b, vB);
    vb6_v r;
    r.q[0] = a.q[0] * b.q[0]; r.q[1] = a.q[1] * b.q[1];
    VB6_OUT(vb6_u32x4, r);
}
vb6_s32x4 vS64HalfMultiply(vb6_s32x4 vA, vb6_s32x4 vB) {
    VB6_IN(a, vA); VB6_IN(b, vB);
    vb6_v r;
    r.q[0] = a.q[0] * b.q[0]; r.q[1] = a.q[1] * b.q[1];
    VB6_OUT(vb6_s32x4, r);
}
vb6_u32x4 vU128HalfMultiply(vb6_u32x4 vA, vb6_u32x4 vB) {
    VB6_IN(a, vA); VB6_IN(b, vB);
    vb6_v r;
    uint32_t t[8];
    vb6_mulu(a.w, 4, b.w, 4, t);
    memcpy(r.w, t, 16);
    VB6_OUT(vb6_u32x4, r);
}
vb6_s32x4 vS128HalfMultiply(vb6_s32x4 vA, vb6_s32x4 vB) {
    VB6_IN(a, vA); VB6_IN(b, vB);
    vb6_v r;
    uint32_t t[8];
    vb6_mulu(a.w, 4, b.w, 4, t);
    memcpy(r.w, t, 16);
    VB6_OUT(vb6_s32x4, r);
}

/* soma e subtração em duas metades de 64 bits ou no inteiro de 128 */
static vb6_v vb6_op64(vb6_v a, vb6_v b, int sub, int sat, int sinal) {
    vb6_v r;
    for (int i = 0; i < 2; i++) {
        uint64_t x = a.q[i], y = b.q[i], z = sub ? x - y : x + y;
        if (sat) {
            if (!sinal) {
                if (!sub && z < x) z = ~(uint64_t)0;
                if (sub && y > x) z = 0;
            } else {
                int sx = (int)(x >> 63), sy = (int)(y >> 63), sz = (int)(z >> 63);
                int ov = sub ? (sx != sy && sz != sx) : (sx == sy && sz != sx);
                if (ov) z = sx ? (uint64_t)1 << 63 : ~((uint64_t)1 << 63);
            }
        }
        r.q[i] = z;
    }
    return r;
}
static vb6_v vb6_op128(vb6_v a, vb6_v b, int sub, int sat, int sinal) {
    vb6_v r;
    if (!sat) { if (sub) vb6_sub(a.w, b.w, r.w, 4); else vb6_add(a.w, b.w, r.w, 4); }
    else if (sinal) { if (sub) vb6_subs_s(a.w, b.w, r.w, 4); else vb6_adds_s(a.w, b.w, r.w, 4); }
    else { if (sub) vb6_subs_u(a.w, b.w, r.w, 4); else vb6_adds_u(a.w, b.w, r.w, 4); }
    return r;
}
#define VB6_AS(NOME, T, F, SUB, SAT, SIN) \
    T NOME(T vA, T vB) { VB6_IN(a, vA); VB6_IN(b, vB); vb6_v r = F(a, b, SUB, SAT, SIN); VB6_OUT(T, r); }
VB6_AS(vU64Add, vb6_u32x4, vb6_op64, 0, 0, 0)
VB6_AS(vU64AddS, vb6_u32x4, vb6_op64, 0, 1, 0)
VB6_AS(vU64Sub, vb6_u32x4, vb6_op64, 1, 0, 0)
VB6_AS(vU64SubS, vb6_u32x4, vb6_op64, 1, 1, 0)
VB6_AS(vS64Add, vb6_s32x4, vb6_op64, 0, 0, 1)
VB6_AS(vS64AddS, vb6_s32x4, vb6_op64, 0, 1, 1)
VB6_AS(vS64Sub, vb6_s32x4, vb6_op64, 1, 0, 1)
VB6_AS(vS64SubS, vb6_s32x4, vb6_op64, 1, 1, 1)
VB6_AS(vU128Add, vb6_u32x4, vb6_op128, 0, 0, 0)
VB6_AS(vU128AddS, vb6_u32x4, vb6_op128, 0, 1, 0)
VB6_AS(vU128Sub, vb6_u32x4, vb6_op128, 1, 0, 0)
VB6_AS(vU128SubS, vb6_u32x4, vb6_op128, 1, 1, 0)
VB6_AS(vS128Add, vb6_s32x4, vb6_op128, 0, 0, 1)
VB6_AS(vS128AddS, vb6_s32x4, vb6_op128, 0, 1, 1)
VB6_AS(vS128Sub, vb6_s32x4, vb6_op128, 1, 0, 1)
VB6_AS(vS128SubS, vb6_s32x4, vb6_op128, 1, 1, 1)

vb6_u32x4 vU64Neg(vb6_u32x4 vA) { VB6_IN(a, vA); vb6_v r; r.q[0] = 0 - a.q[0]; r.q[1] = 0 - a.q[1]; VB6_OUT(vb6_u32x4, r); }
vb6_s32x4 vS64Neg(vb6_s32x4 vA) { VB6_IN(a, vA); vb6_v r; r.q[0] = 0 - a.q[0]; r.q[1] = 0 - a.q[1]; VB6_OUT(vb6_s32x4, r); }
vb6_u32x4 vU128Neg(vb6_u32x4 vA) { VB6_IN(a, vA); vb6_v r; vb6_negw(a.w, r.w, 4); VB6_OUT(vb6_u32x4, r); }
vb6_s32x4 vS128Neg(vb6_s32x4 vA) { VB6_IN(a, vA); vb6_v r; vb6_negw(a.w, r.w, 4); VB6_OUT(vb6_s32x4, r); }

/* tipo: 0 = lógico à esquerda, 1 = lógico à direita, 2 = algébrico, 3 = rotação à esquerda, 4 = à direita */
static uint64_t vb6_s64(uint64_t x, unsigned s, int tipo) {
    s &= 63;
    switch (tipo) {
    case 0: return x << s;
    case 1: return x >> s;
    case 2: return (uint64_t)((int64_t)x >> s);
    case 3: return s ? (x << s) | (x >> (64 - s)) : x;
    default: return s ? (x >> s) | (x << (64 - s)) : x;
    }
}
static vb6_v vb6_desl64(vb6_v a, vb6_v f, int tipo, int dois) {
    vb6_v r;
    for (int i = 0; i < 2; i++) r.q[i] = vb6_s64(a.q[i], dois ? f.b[8 * i] : f.b[0], tipo);
    return r;
}
#define VB6_SH64(NOME, TIPO, DOIS) \
    vb6_u32x4 NOME(vb6_u32x4 vA, vb6_u8x16 vF) { VB6_IN(a, vA); VB6_IN(f, vF); vb6_v r = vb6_desl64(a, f, TIPO, DOIS); VB6_OUT(vb6_u32x4, r); }
VB6_SH64(vLL64Shift, 0, 0)
VB6_SH64(vLR64Shift, 1, 0)
VB6_SH64(vA64Shift, 2, 0)
VB6_SH64(vLL64Shift2, 0, 1)
VB6_SH64(vLR64Shift2, 1, 1)
VB6_SH64(vA64Shift2, 2, 1)
VB6_SH64(vL64Rotate, 3, 0)
VB6_SH64(vR64Rotate, 4, 0)
VB6_SH64(vL64Rotate2, 3, 1)
VB6_SH64(vR64Rotate2, 4, 1)
static vb6_v vb6_desl128(vb6_v a, vb6_v f, int tipo) {
    vb6_v r;
    unsigned s = f.b[0] & 127u;
    if (tipo <= 2) vb6_shift(a.w, s, r.w, 4, tipo);
    else vb6_rot(a.w, s, r.w, 4, tipo == 4);
    return r;
}
#define VB6_SH128(NOME, TIPO) \
    vb6_u32x4 NOME(vb6_u32x4 vA, vb6_u8x16 vF) { VB6_IN(a, vA); VB6_IN(f, vF); vb6_v r = vb6_desl128(a, f, TIPO); VB6_OUT(vb6_u32x4, r); }
VB6_SH128(vLL128Shift, 0)
VB6_SH128(vLR128Shift, 1)
VB6_SH128(vA128Shift, 2)
VB6_SH128(vL128Rotate, 3)
VB6_SH128(vR128Rotate, 4)

/* ---------------------------------------------------------------- vectorOps.h (vFloat = 4 floats) */
typedef float vb6_f4 __attribute__((vector_size(16)));
#define VB6_F(p) ((float *)(p))
#define VB6_CF(p) ((const float *)(p))

static int32_t vb6_iext(int32_t count, const vb6_f4 *x, int mag, int maior) {
    const float *v = VB6_CF(x);
    int32_t k = 0;
    if (count <= 0) return 0;
    float m = mag ? fabs(v[0]) : v[0];
    for (int32_t i = 1; i < count; i++) {
        float t = mag ? (float)fabs(v[i]) : v[i];
        if (maior ? t > m : t < m) { m = t; k = i; }
    }
    return k;
}
int32_t vIsamax(int32_t count, const vb6_f4 *x) { return vb6_iext(count, x, 1, 1); }
int32_t vIsamin(int32_t count, const vb6_f4 *x) { return vb6_iext(count, x, 1, 0); }
int32_t vIsmax(int32_t count, const vb6_f4 *x) { return vb6_iext(count, x, 0, 1); }
int32_t vIsmin(int32_t count, const vb6_f4 *x) { return vb6_iext(count, x, 0, 0); }
float vSasum(int32_t count, const vb6_f4 *x) { float s = 0; for (int32_t i = 0; i < count; i++) s += (float)fabs(VB6_CF(x)[i]); return s; }
float vSsum(int32_t count, const vb6_f4 *x) { float s = 0; for (int32_t i = 0; i < count; i++) s += VB6_CF(x)[i]; return s; }
void vSaxpy(int32_t n, float alpha, const vb6_f4 *x, vb6_f4 *y) { for (int32_t i = 0; i < n; i++) VB6_F(y)[i] += alpha * VB6_CF(x)[i]; }
void vScopy(int32_t n, const vb6_f4 *x, vb6_f4 *y) { for (int32_t i = 0; i < n; i++) VB6_F(y)[i] = VB6_CF(x)[i]; }
float vSdot(int32_t n, const vb6_f4 *x, const vb6_f4 *y) { float s = 0; for (int32_t i = 0; i < n; i++) s += VB6_CF(x)[i] * VB6_CF(y)[i]; return s; }
void vSnaxpy(int32_t n, int32_t m, const vb6_f4 *a, const vb6_f4 *x, vb6_f4 *y) {
    for (int32_t i = 0; i < n; i++)
        for (int32_t j = 0; j < m; j++) VB6_F(y)[(long)i * m + j] += VB6_CF(a)[i] * VB6_CF(x)[(long)i * m + j];
}
void vSndot(int32_t n, int32_t m, float *s, int32_t isw, const vb6_f4 *x, const vb6_f4 *y) {
    for (int32_t i = 0; i < n; i++) {
        float d = 0;
        for (int32_t j = 0; j < m; j++) d += VB6_CF(x)[(long)i * m + j] * VB6_CF(y)[(long)i * m + j];
        switch (isw) {
        case 1: s[i] = d; break;
        case 2: s[i] = -d; break;
        case 3: s[i] += d; break;
        case 4: s[i] -= d; break;
        default: break;
        }
    }
}
float vSnrm2(int32_t count, const vb6_f4 *x) {
    double scale = 0, ssq = 1;
    for (int32_t i = 0; i < count; i++) {
        double a = fabs(VB6_CF(x)[i]);
        if (a == 0) continue;
        if (scale < a) { ssq = 1 + ssq * (scale / a) * (scale / a); scale = a; }
        else ssq += (a / scale) * (a / scale);
    }
    return (float)(scale * sqrt(ssq));
}
float vSnorm2(int32_t count, const vb6_f4 *x) { float s = 0; for (int32_t i = 0; i < count; i++) s += VB6_CF(x)[i] * VB6_CF(x)[i]; return sqrtf(s); }
void vSrot(int32_t n, vb6_f4 *x, vb6_f4 *y, float c, float s) {
    for (int32_t i = 0; i < n; i++) {
        float a = VB6_F(x)[i], b = VB6_F(y)[i];
        VB6_F(x)[i] = c * a + s * b;
        VB6_F(y)[i] = c * b - s * a;
    }
}
void vSscal(int32_t n, float alpha, vb6_f4 *x) { for (int32_t i = 0; i < n; i++) VB6_F(x)[i] *= alpha; }
void vSswap(int32_t n, vb6_f4 *x, vb6_f4 *y) { for (int32_t i = 0; i < n; i++) { float t = VB6_F(x)[i]; VB6_F(x)[i] = VB6_F(y)[i]; VB6_F(y)[i] = t; } }
void vSyax(int32_t n, float alpha, const vb6_f4 *x, vb6_f4 *y) { for (int32_t i = 0; i < n; i++) VB6_F(y)[i] = alpha * VB6_CF(x)[i]; }
void vSzaxpy(int32_t n, float alpha, const vb6_f4 *x, const vb6_f4 *y, vb6_f4 *z) {
    for (int32_t i = 0; i < n; i++) VB6_F(z)[i] = alpha * VB6_CF(x)[i] + VB6_CF(y)[i];
}
static int vb6_tr(char f) { return f == 'T' || f == 't'; }
/* y = alpha op(A) x + beta y, A m x n por linha */
void vSgemv(char forma, int32_t m, int32_t n, float alpha, const vb6_f4 *a, const vb6_f4 *x, float beta, vb6_f4 *y) {
    const float *A = VB6_CF(a), *X = VB6_CF(x);
    float *Y = VB6_F(y);
    int t = vb6_tr(forma);
    int32_t ny = t ? n : m, nx = t ? m : n;
    for (int32_t i = 0; i < ny; i++) {
        float s = 0;
        for (int32_t j = 0; j < nx; j++) s += (t ? A[(long)j * n + i] : A[(long)i * n + j]) * X[j];
        Y[i] = alpha * s + beta * Y[i];
    }
}
void vSgemx(int32_t m, int32_t n, float alpha, const vb6_f4 *a, const vb6_f4 *x, vb6_f4 *y) {
    for (int32_t i = 0; i < m; i++) {
        float s = 0;
        for (int32_t j = 0; j < n; j++) s += VB6_CF(a)[(long)i * n + j] * VB6_CF(x)[j];
        VB6_F(y)[i] += alpha * s;
    }
}
void vSgemtx(int32_t m, int32_t n, float alpha, const vb6_f4 *a, const vb6_f4 *x, vb6_f4 *y) {
    for (int32_t j = 0; j < n; j++) {
        float s = 0;
        for (int32_t i = 0; i < m; i++) s += VB6_CF(a)[(long)i * n + j] * VB6_CF(x)[i];
        VB6_F(y)[j] += alpha * s;
    }
}
/* elemento (i, j) de op(M), com op(M) de h x w: M guardada w x h se transposta */
static float vb6_el(const float *M, char f, int32_t h, int32_t w, int32_t i, int32_t j) {
    (void)h;
    return vb6_tr(f) ? M[(long)j * h + i] : M[(long)i * w + j];
}
static void vb6_geadd(int32_t h, int32_t w, const vb6_f4 *a, char fa, const vb6_f4 *b, char fb, vb6_f4 *c, float sg) {
    long n = (long)h * w;
    float *t = (float *)malloc(sizeof(float) * (size_t)(n > 0 ? n : 1));
    if (!t) return;
    for (int32_t i = 0; i < h; i++)
        for (int32_t j = 0; j < w; j++) t[(long)i * w + j] = vb6_el(VB6_CF(a), fa, h, w, i, j) + sg * vb6_el(VB6_CF(b), fb, h, w, i, j);
    memcpy(c, t, sizeof(float) * (size_t)n);
    free(t);
}
void vSgeadd(int32_t height, int32_t width, const vb6_f4 *a, char forma, const vb6_f4 *b, char formb, vb6_f4 *c) {
    vb6_geadd(height, width, a, forma, b, formb, c, 1);
}
void vSgesub(int32_t height, int32_t width, const vb6_f4 *a, char forma, const vb6_f4 *b, char formb, vb6_f4 *c) {
    vb6_geadd(height, width, a, forma, b, formb, c, -1);
}
/* M (l x n) = alpha op(A) op(B) + beta C, op(A) l x m, op(B) m x n */
static void vb6_gemm(int32_t l, int32_t m, int32_t n, const float *A, char fa, const float *B, char fb, const float *C, float alpha,
                     float beta, float *M) {
    long tam = (long)l * n;
    float *t = (float *)malloc(sizeof(float) * (size_t)(tam > 0 ? tam : 1));
    if (!t) return;
    for (int32_t i = 0; i < l; i++)
        for (int32_t j = 0; j < n; j++) {
            float s = 0;
            for (int32_t k = 0; k < m; k++) s += vb6_el(A, fa, l, m, i, k) * vb6_el(B, fb, m, n, k, j);
            t[(long)i * n + j] = alpha * s + (C ? beta * C[(long)i * n + j] : 0);
        }
    memcpy(M, t, sizeof(float) * (size_t)tam);
    free(t);
}
void vSgemul(int32_t l, int32_t m, int32_t n, const vb6_f4 *a, char forma, const vb6_f4 *b, char formb, vb6_f4 *matrix) {
    vb6_gemm(l, m, n, VB6_CF(a), forma, VB6_CF(b), formb, 0, 1, 0, VB6_F(matrix));
}
void vSgemm(int32_t l, int32_t m, int32_t n, const vb6_f4 *a, char forma, const vb6_f4 *b, char formb, vb6_f4 *c, float alpha, float beta,
            vb6_f4 *matrix) {
    vb6_gemm(l, m, n, VB6_CF(a), forma, VB6_CF(b), formb, VB6_CF(c), alpha, beta, VB6_F(matrix));
}
void vSgetmi(int32_t size, vb6_f4 *x) {
    float *X = VB6_F(x);
    for (int32_t i = 0; i < size; i++)
        for (int32_t j = i + 1; j < size; j++) { float t = X[(long)i * size + j]; X[(long)i * size + j] = X[(long)j * size + i]; X[(long)j * size + i] = t; }
}
void vSgetmo(int32_t height, int32_t width, const vb6_f4 *x, vb6_f4 *y) {
    for (int32_t i = 0; i < height; i++)
        for (int32_t j = 0; j < width; j++) VB6_F(y)[(long)j * height + i] = VB6_CF(x)[(long)i * width + j];
}
/* M (l x n) = A B^T, A de l e B de n elementos */
void vSgevv(int32_t l, int32_t n, const vb6_f4 *A, const vb6_f4 *B, vb6_f4 *M) {
    for (int32_t i = 0; i < l; i++)
        for (int32_t j = 0; j < n; j++) VB6_F(M)[(long)i * n + j] = VB6_CF(A)[i] * VB6_CF(B)[j];
}

/* ---------------------------------------------------------------- Quadrature/Integration.h */
typedef void (*vb6_qfun)(void *arg, size_t n, const double *x, double *y);
typedef struct { vb6_qfun fun; void *fun_arg; } vb6_qf;
typedef struct { int integrator; double abs_tolerance, rel_tolerance; size_t qag_points_per_interval, max_intervals; } vb6_qopt;
enum { VB6_Q_OK = 0, VB6_Q_ERR = -1, VB6_Q_ARG = -2, VB6_Q_ALLOC = -3, VB6_Q_MAXEVAL = -101, VB6_Q_BAD = -102 };

static const double vb6_xgk[11] = {0.995657163025808080735527280689003, 0.973906528517171720077964012084452,
                                   0.930157491355708226001207180059508, 0.865063366688984510732096688423493,
                                   0.780817726586416897063717578345042, 0.679409568299024406234327365114874,
                                   0.562757134668604683339000099272694, 0.433395394129247190799265943165784,
                                   0.294392862701460198131126603103866, 0.148874338981631210884826001129720, 0};
static const double vb6_wgk[11] = {0.011694638867371874278064396062192, 0.032558162307964727478818972459390,
                                   0.054755896574351996031381300244580, 0.075039674810919952767043140916190,
                                   0.093125454583697605535065465083366, 0.109387158802297641899210590325805,
                                   0.123491976262065851077600525452378, 0.134709217311473325928054001771707,
                                   0.142775938577060080797094273138717, 0.147739104901338491374841515972068,
                                   0.149445554002916905664936468389821};
static const double vb6_wg[5] = {0.066671344308688137593568809893332, 0.149451349150580593145776339657697,
                                 0.219086362515982043995534934228163, 0.269266719309996355091226921569469,
                                 0.295524224714752870173892994651338};

/* troca de variável: 0 = finito, 1 = [a, +inf), 2 = (-inf, b], 3 = (-inf, +inf) sobre t em (0,1) ou (-1,1) */
typedef struct { const vb6_qf *f; int modo; double a, b; } vb6_qctx;
static void vb6_qeval(const vb6_qctx *c, size_t n, const double *t, double *y) {
    double x[21];
    double jac[21];
    for (size_t i = 0; i < n; i++) {
        double u = t[i];
        switch (c->modo) {
        case 1: x[i] = c->a + u / (1 - u); jac[i] = 1 / ((1 - u) * (1 - u)); break;
        case 2: x[i] = c->b - u / (1 - u); jac[i] = 1 / ((1 - u) * (1 - u)); break;
        case 3: x[i] = u / (1 - u * u); jac[i] = (1 + u * u) / ((1 - u * u) * (1 - u * u)); break;
        default: x[i] = u; jac[i] = 1; break;
        }
    }
    c->f->fun(c->f->fun_arg, n, x, y);
    for (size_t i = 0; i < n; i++) y[i] *= jac[i];
}
/* GK21 em [a, b]: devolve a soma de Kronrod e o erro estimado como no QUADPACK (qk21) */
static double vb6_qk21(const vb6_qctx *c, double a, double b, double *err) {
    double cen = 0.5 * (a + b), h = 0.5 * (b - a), x[21], y[21];
    x[0] = cen;
    for (int j = 0; j < 10; j++) { x[1 + 2 * j] = cen - h * vb6_xgk[j]; x[2 + 2 * j] = cen + h * vb6_xgk[j]; }
    vb6_qeval(c, 21, x, y);
    double fc = y[0], resg = 0, resk = vb6_wgk[10] * fc, resabs = fabs(resk);
    for (int j = 0; j < 10; j++) {
        double f1 = y[1 + 2 * j], f2 = y[2 + 2 * j];
        resk += vb6_wgk[j] * (f1 + f2);
        resabs += vb6_wgk[j] * (fabs(f1) + fabs(f2));
        if (j % 2 == 1) resg += vb6_wg[j / 2] * (f1 + f2);
    }
    double reskh = resk * 0.5, resasc = vb6_wgk[10] * fabs(fc - reskh);
    for (int j = 0; j < 10; j++) resasc += vb6_wgk[j] * (fabs(y[1 + 2 * j] - reskh) + fabs(y[2 + 2 * j] - reskh));
    double r = resk * h, e = fabs((resk - resg) * h);
    resasc *= fabs(h);
    resabs *= fabs(h);
    if (resasc != 0 && e != 0) { double p = pow(200 * e / resasc, 1.5); e = resasc * (p < 1 ? p : 1); }
    if (resabs > 2.2250738585072014e-308 / (50 * 2.220446049250313e-16)) {
        double m = 50 * 2.220446049250313e-16 * resabs;
        if (m > e) e = m;
    }
    *err = e;
    return r;
}
double quadrature_integrate(const vb6_qf *f, double a, double b, const vb6_qopt *options, int *status, double *abs_error,
                            size_t workspace_size, void *workspace) {
    if (status) *status = VB6_Q_OK;
    if (abs_error) *abs_error = 0;
    if (!f || !f->fun || !options || options->abs_tolerance < 0 || options->rel_tolerance < 0) { if (status) *status = VB6_Q_ARG; return 0; }
    if (a == b) return 0;
    double sinal = 1;
    if (a > b) { double t = a; a = b; b = t; sinal = -1; }
    int ia = a < -1.7976931348623157e308, ib = b > 1.7976931348623157e308;
    vb6_qctx c = {f, 0, a, b};
    double lo = a, hi = b;
    if (ia || ib) {
        if (options->integrator != 2) { if (status) *status = VB6_Q_ARG; return 0; }
        if (ia && ib) { c.modo = 3; lo = -1; hi = 1; }
        else if (ib) { c.modo = 1; lo = 0; hi = 1; }
        else { c.modo = 2; lo = 0; hi = 1; }
    }
    double tol_abs = options->abs_tolerance, tol_rel = options->rel_tolerance, err = 0, res = 0;
    if (options->integrator == 0) {
        for (int partes = 1; partes <= 4; partes *= 2) {
            double s = 0, e = 0, d = (hi - lo) / partes;
            for (int i = 0; i < partes; i++) { double ei; s += vb6_qk21(&c, lo + i * d, lo + (i + 1) * d, &ei); e += ei; }
            res = s; err = e;
            double tol = tol_rel * fabs(s);
            if (err <= (tol_abs > tol ? tol_abs : tol)) break;
            if (partes == 4 && status) *status = VB6_Q_MAXEVAL;
        }
    } else {
        size_t maxi = options->max_intervals;
        size_t por = options->integrator == 2 ? 152 : 32;
        if (workspace && workspace_size) maxi = workspace_size / por;
        if (maxi < 1) maxi = 50; /* max_intervals = 0 sem área de trabalho */
        /* 4 doubles (32 bytes) por subintervalo: cabe na área de trabalho do QAG (32) e do QAGS (152) */
        int proprio = !(workspace && workspace_size >= 32 * maxi);
        double *L = proprio ? (double *)malloc(sizeof(double) * 4 * maxi) : (double *)workspace;
        if (!L) { if (status) *status = VB6_Q_ALLOC; return 0; }
        double *R = L + maxi, *S = R + maxi, *E = S + maxi;
        size_t n = 1;
        L[0] = lo; R[0] = hi; S[0] = vb6_qk21(&c, lo, hi, &E[0]);
        for (;;) {
            double s = 0, e = 0;
            size_t k = 0;
            for (size_t i = 0; i < n; i++) { s += S[i]; e += E[i]; if (E[i] > E[k]) k = i; }
            res = s; err = e;
            double tol = tol_rel * fabs(s);
            if (err <= (tol_abs > tol ? tol_abs : tol)) break;
            if (err != err || s != s) { if (status) *status = VB6_Q_BAD; break; }
            if (n >= maxi) { if (status) *status = VB6_Q_MAXEVAL; break; }
            double m = 0.5 * (L[k] + R[k]);
            if (m <= L[k] || m >= R[k]) { if (status) *status = VB6_Q_BAD; break; }
            L[n] = m; R[n] = R[k]; R[k] = m;
            S[k] = vb6_qk21(&c, L[k], R[k], &E[k]);
            S[n] = vb6_qk21(&c, L[n], R[n], &E[n]);
            n++;
        }
        if (proprio) free(L);
    }
    if (abs_error) *abs_error = err;
    return sinal * res;
}
