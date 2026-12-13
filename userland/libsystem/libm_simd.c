/*
 * mOS libSystem — libsystem_m: a parte vetorial (simd/math.h, simd/geometry.h, simd/matrix.h) e o resto dos nomes
 * avulsos da libm do macOS (half, classificação, complexos simples, nomes BSD legados).
 *
 * As funções _simd_<f>_<tipo><n> calculam lane a lane com a libm escalar (musl, tools/build-libm-musl.sh), então o
 * resultado de cada lane é o da função escalar correspondente.
 *
 * ABI no x86_64: o header do SDK só chama as versões de 256 bits (f8, d4) com __AVX__ e as de 512 bits (f16, d8) com
 * __AVX512F__; o chamador passa o vetor em ymm/zmm. Por isso essas versões levam target("avx") e target("avx512f"):
 * assim o compilador lê os argumentos e devolve o resultado nos mesmos registradores. O corpo chama as escalares, que
 * não usam AVX (o compilador põe o vzeroupper na transição). No arm64 o vetor largo vai em pares de registradores
 * NEON e não há atributo de alvo.
 */
#include "sys.h"

#if defined(__x86_64__)
#define ALVO256 __attribute__((target("avx")))
#define ALVO512 __attribute__((target("avx512f")))
#else
#define ALVO256
#define ALVO512
#endif

typedef float f2v __attribute__((ext_vector_type(2)));
typedef float f3v __attribute__((ext_vector_type(3)));
typedef float f4v __attribute__((ext_vector_type(4)));
typedef float f8v __attribute__((ext_vector_type(8)));
typedef float f16v __attribute__((ext_vector_type(16)));
typedef double d2v __attribute__((ext_vector_type(2)));
typedef double d3v __attribute__((ext_vector_type(3)));
typedef double d4v __attribute__((ext_vector_type(4)));
typedef double d8v __attribute__((ext_vector_type(8)));
typedef _Float16 h2v __attribute__((ext_vector_type(2)));
typedef _Float16 h3v __attribute__((ext_vector_type(3)));
typedef _Float16 h4v __attribute__((ext_vector_type(4)));

/* libm escalar (musl e os nomes da Apple que o libSystem já exporta) */
double acos(double), acosh(double), asin(double), asinh(double), atan(double), atanh(double), cbrt(double),
    cos(double), cosh(double), erf(double), erfc(double), exp(double), exp2(double), expm1(double), lgamma(double),
    log(double), log10(double), log1p(double), log2(double), round(double), sin(double), sinh(double), tan(double),
    tanh(double), tgamma(double), atan2(double, double), fmod(double, double), hypot(double, double),
    nextafter(double, double), remainder(double, double), pow(double, double), fma(double, double, double),
    rint(double), fabs(double), floor(double), ceil(double), trunc(double), copysign(double, double), sqrt(double);
float acosf(float), acoshf(float), asinf(float), asinhf(float), atanf(float), atanhf(float), cbrtf(float),
    cosf(float), coshf(float), erff(float), erfcf(float), expf(float), exp2f(float), expm1f(float), lgammaf(float),
    logf(float), log10f(float), log1pf(float), log2f(float), roundf(float), sinf(float), sinhf(float), tanf(float),
    tanhf(float), tgammaf(float), atan2f(float, float), fmodf(float, float), hypotf(float, float),
    nextafterf(float, float), remainderf(float, float), powf(float, float), fmaf(float, float, float), sqrtf(float);
double __exp10(double), __sinpi(double), __cospi(double), __tanpi(double);
float __exp10f(float), __sinpif(float), __cospif(float), __tanpif(float);
long double rintl(long double);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

/* ================================================================ funções lane a lane */
#define UN_F(nome, esc) \
    f4v _simd_##nome##_f4(f4v x) { f4v r; for (int i = 0; i < 4; i++) r[i] = esc(x[i]); return r; } \
    ALVO256 f8v _simd_##nome##_f8(f8v x) { f8v r; for (int i = 0; i < 8; i++) r[i] = esc(x[i]); return r; } \
    ALVO512 f16v _simd_##nome##_f16(f16v x) { f16v r; for (int i = 0; i < 16; i++) r[i] = esc(x[i]); return r; }
#define UN_D(nome, esc) \
    d2v _simd_##nome##_d2(d2v x) { d2v r; for (int i = 0; i < 2; i++) r[i] = esc(x[i]); return r; } \
    ALVO256 d4v _simd_##nome##_d4(d4v x) { d4v r; for (int i = 0; i < 4; i++) r[i] = esc(x[i]); return r; } \
    ALVO512 d8v _simd_##nome##_d8(d8v x) { d8v r; for (int i = 0; i < 8; i++) r[i] = esc(x[i]); return r; }
#define UN(nome, escd, escf) UN_F(nome, escf) UN_D(nome, escd)

UN(acos, acos, acosf) UN(acosh, acosh, acoshf) UN(asin, asin, asinf) UN(asinh, asinh, asinhf)
UN(atan, atan, atanf) UN(atanh, atanh, atanhf) UN(cbrt, cbrt, cbrtf) UN(cos, cos, cosf) UN(cosh, cosh, coshf)
UN(cospi, __cospi, __cospif) UN(erf, erf, erff) UN(erfc, erfc, erfcf) UN(exp10, __exp10, __exp10f)
UN(exp2, exp2, exp2f) UN(exp, exp, expf) UN(expm1, expm1, expm1f) UN(lgamma, lgamma, lgammaf)
UN(log10, log10, log10f) UN(log1p, log1p, log1pf) UN(log2, log2, log2f) UN(log, log, logf)
UN(round, round, roundf) UN(sin, sin, sinf) UN(sinh, sinh, sinhf) UN(sinpi, __sinpi, __sinpif)
UN(tan, tan, tanf) UN(tanh, tanh, tanhf) UN(tanpi, __tanpi, __tanpif) UN(tgamma, tgamma, tgammaf)

#define BIN_F4(nome, esc) f4v _simd_##nome##_f4(f4v x, f4v y) { f4v r; for (int i = 0; i < 4; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN_F8(nome, esc) ALVO256 f8v _simd_##nome##_f8(f8v x, f8v y) { f8v r; for (int i = 0; i < 8; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN_F16(nome, esc) ALVO512 f16v _simd_##nome##_f16(f16v x, f16v y) { f16v r; for (int i = 0; i < 16; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN_D2(nome, esc) d2v _simd_##nome##_d2(d2v x, d2v y) { d2v r; for (int i = 0; i < 2; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN_D4(nome, esc) ALVO256 d4v _simd_##nome##_d4(d4v x, d4v y) { d4v r; for (int i = 0; i < 4; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN_D8(nome, esc) ALVO512 d8v _simd_##nome##_d8(d8v x, d8v y) { d8v r; for (int i = 0; i < 8; i++) r[i] = esc(x[i], y[i]); return r; }
#define BIN(nome, escd, escf) BIN_F4(nome, escf) BIN_F8(nome, escf) BIN_F16(nome, escf) \
    BIN_D2(nome, escd) BIN_D4(nome, escd) BIN_D8(nome, escd)

BIN(atan2, atan2, atan2f) BIN(fmod, fmod, fmodf) BIN(hypot, hypot, hypotf) BIN(nextafter, nextafter, nextafterf)
BIN(remainder, remainder, remainderf)
/* pow: f4 e d2 já estão em services_corpus.c */
BIN_F8(pow, powf) BIN_F16(pow, powf) BIN_D4(pow, pow) BIN_D8(pow, pow)

f4v _simd_fma_f4(f4v x, f4v y, f4v z) { f4v r; for (int i = 0; i < 4; i++) r[i] = fmaf(x[i], y[i], z[i]); return r; }
d2v _simd_fma_d2(d2v x, d2v y, d2v z) { d2v r; for (int i = 0; i < 2; i++) r[i] = fma(x[i], y[i], z[i]); return r; }

void _simd_sincos_f4(f4v x, f4v *s, f4v *c) {
    f4v a, b; for (int i = 0; i < 4; i++) { a[i] = sinf(x[i]); b[i] = cosf(x[i]); }
    *s = a; *c = b;
}
void _simd_sincos_d2(d2v x, d2v *s, d2v *c) {
    d2v a, b; for (int i = 0; i < 2; i++) { a[i] = sin(x[i]); b[i] = cos(x[i]); }
    *s = a; *c = b;
}
void _simd_sincospi_f4(f4v x, f4v *s, f4v *c) {
    f4v a, b; for (int i = 0; i < 4; i++) { a[i] = __sinpif(x[i]); b[i] = __cospif(x[i]); }
    *s = a; *c = b;
}
void _simd_sincospi_d2(d2v x, d2v *s, d2v *c) {
    d2v a, b; for (int i = 0; i < 2; i++) { a[i] = __sinpi(x[i]); b[i] = __cospi(x[i]); }
    *s = a; *c = b;
}

/* nomes antigos do simd (__sin_f4, __cos_d2...): os mesmos cálculos */
f4v __sin_f4(f4v x) { return _simd_sin_f4(x); }
f4v __cos_f4(f4v x) { return _simd_cos_f4(x); }
ALVO256 f8v __sin_f8(f8v x) { f8v r; for (int i = 0; i < 8; i++) r[i] = sinf(x[i]); return r; }
ALVO256 f8v __cos_f8(f8v x) { f8v r; for (int i = 0; i < 8; i++) r[i] = cosf(x[i]); return r; }
d2v __sin_d2(d2v x) { return _simd_sin_d2(x); }
d2v __cos_d2(d2v x) { return _simd_cos_d2(x); }
ALVO256 d4v __sin_d4(d4v x) { d4v r; for (int i = 0; i < 4; i++) r[i] = sin(x[i]); return r; }
ALVO256 d4v __cos_d4(d4v x) { d4v r; for (int i = 0; i < 4; i++) r[i] = cos(x[i]); return r; }

/* ================================================================ geometria (simd/geometry.h)
 * Orientação, incircle e insphere são determinantes. A Apple diz que são exatos; aqui o cálculo vai em long double
 * (64 bits de mantissa no x86_64), que é exato para entradas float em orient e decide o sinal certo fora dos casos
 * quase degenerados das entradas double. */
typedef long double ld;
static ld det2(ld a, ld b, ld c, ld d) { return a * d - b * c; }
static ld det3(const ld *u, const ld *v, const ld *w) {
    return u[0] * det2(v[1], v[2], w[1], w[2]) - u[1] * det2(v[0], v[2], w[0], w[2]) + u[2] * det2(v[0], v[1], w[0], w[1]);
}
static ld incircle_ld(const ld *x, const ld *a, const ld *b, const ld *c) {
    ld adx = a[0] - x[0], ady = a[1] - x[1], bdx = b[0] - x[0], bdy = b[1] - x[1], cdx = c[0] - x[0], cdy = c[1] - x[1];
    return (adx * adx + ady * ady) * (bdx * cdy - cdx * bdy) + (bdx * bdx + bdy * bdy) * (cdx * ady - adx * cdy)
        + (cdx * cdx + cdy * cdy) * (adx * bdy - bdx * ady);
}
/* positivo se e está dentro da esfera por a, b, c, d (orientados positivamente) */
static ld insphere_ld(const ld *a, const ld *b, const ld *c, const ld *d, const ld *e) {
    ld aex = a[0] - e[0], bex = b[0] - e[0], cex = c[0] - e[0], dex = d[0] - e[0];
    ld aey = a[1] - e[1], bey = b[1] - e[1], cey = c[1] - e[1], dey = d[1] - e[1];
    ld aez = a[2] - e[2], bez = b[2] - e[2], cez = c[2] - e[2], dez = d[2] - e[2];
    ld ab = aex * bey - bex * aey, bc = bex * cey - cex * bey, cd = cex * dey - dex * cey;
    ld da = dex * aey - aex * dey, ac = aex * cey - cex * aey, bd = bex * dey - dex * bey;
    ld abc = aez * bc - bez * ac + cez * ab, bcd = bez * cd - cez * bd + dez * bc;
    ld cda = cez * da + dez * ac + aez * cd, dab = dez * ab + aez * bd + bez * da;
    ld al = aex * aex + aey * aey + aez * aez, bl = bex * bex + bey * bey + bez * bez;
    ld cl = cex * cex + cey * cey + cez * cez, dl = dex * dex + dey * dey + dez * dez;
    return (dl * abc - cl * dab) + (bl * cda - al * bcd);
}
static ld orient_p3(const ld *a, const ld *b, const ld *c, const ld *d) {
    ld u[3] = {a[0] - d[0], a[1] - d[1], a[2] - d[2]}, v[3] = {b[0] - d[0], b[1] - d[1], b[2] - d[2]},
       w[3] = {c[0] - d[0], c[1] - d[1], c[2] - d[2]};
    return det3(u, v, w);
}
#define P2(v) {(ld)(v)[0], (ld)(v)[1]}
#define P3(v) {(ld)(v)[0], (ld)(v)[1], (ld)(v)[2]}

float _simd_orient_vf2(f2v x, f2v y) { return (float)det2(x[0], x[1], y[0], y[1]); }
double _simd_orient_vd2(d2v x, d2v y) { return (double)det2(x[0], x[1], y[0], y[1]); }
float _simd_orient_pf2(f2v a, f2v b, f2v c) {
    return (float)det2((ld)a[0] - c[0], (ld)a[1] - c[1], (ld)b[0] - c[0], (ld)b[1] - c[1]);
}
double _simd_orient_pd2(d2v a, d2v b, d2v c) {
    return (double)det2((ld)a[0] - c[0], (ld)a[1] - c[1], (ld)b[0] - c[0], (ld)b[1] - c[1]);
}
float _simd_orient_vf3(f3v x, f3v y, f3v z) { ld u[3] = P3(x), v[3] = P3(y), w[3] = P3(z); return (float)det3(u, v, w); }
float _simd_orient_pf3(f3v a, f3v b, f3v c, f3v d) {
    ld A[3] = P3(a), B[3] = P3(b), C[3] = P3(c), D[3] = P3(d); return (float)orient_p3(A, B, C, D);
}
/* os double3 vêm num buffer de simd_double3 (32 bytes cada: x, y, z e o preenchimento) */
double _simd_orient_vd3(const double *p) {
    ld u[3] = P3(p), v[3] = P3(p + 4), w[3] = P3(p + 8); return (double)det3(u, v, w);
}
double _simd_orient_pd3(const double *p) {
    ld A[3] = P3(p), B[3] = P3(p + 4), C[3] = P3(p + 8), D[3] = P3(p + 12); return (double)orient_p3(A, B, C, D);
}
float _simd_incircle_pf2(f2v x, f2v a, f2v b, f2v c) {
    ld X[2] = P2(x), A[2] = P2(a), B[2] = P2(b), C[2] = P2(c); return (float)incircle_ld(X, A, B, C);
}
double _simd_incircle_pd2(d2v x, d2v a, d2v b, d2v c) {
    ld X[2] = P2(x), A[2] = P2(a), B[2] = P2(b), C[2] = P2(c); return (double)incircle_ld(X, A, B, C);
}
float _simd_insphere_pf3(f3v x, f3v a, f3v b, f3v c, f3v d) {
    ld X[3] = P3(x), A[3] = P3(a), B[3] = P3(b), C[3] = P3(c), D[3] = P3(d); return (float)insphere_ld(A, B, C, D, X);
}
double _simd_insphere_pd3(const double *p) {
    ld X[3] = P3(p), A[3] = P3(p + 4), B[3] = P3(p + 8), C[3] = P3(p + 12), D[3] = P3(p + 16);
    return (double)insphere_ld(A, B, C, D, X);
}
/* half: cada coordenada passa por float (conversão exata) antes do long double */
/* hf fora de linha: o compilador junta (ld)(float)h numa conversão half -> long double direta (__extendhfxf2), que o
 * compiler-rt do freestanding x86_64 não tem; half -> float (__extendhfsf2) existe */
static __attribute__((noinline)) float hf(_Float16 h) { return (float)h; }
#define H2(v) {(ld)hf((v)[0]), (ld)hf((v)[1])}
#define H3(v) {(ld)hf((v)[0]), (ld)hf((v)[1]), (ld)hf((v)[2])}
_Float16 _simd_orient_vh2(h2v x, h2v y) { ld X[2] = H2(x), Y[2] = H2(y); return (_Float16)(double)det2(X[0], X[1], Y[0], Y[1]); }
_Float16 _simd_orient_ph2(h2v a, h2v b, h2v c) {
    ld A[2] = H2(a), B[2] = H2(b), C[2] = H2(c);
    return (_Float16)(double)det2(A[0] - C[0], A[1] - C[1], B[0] - C[0], B[1] - C[1]);
}
_Float16 _simd_orient_vh3(h3v x, h3v y, h3v z) { ld u[3] = H3(x), v[3] = H3(y), w[3] = H3(z); return (_Float16)(double)det3(u, v, w); }
_Float16 _simd_orient_ph3(h3v a, h3v b, h3v c, h3v d) {
    ld A[3] = H3(a), B[3] = H3(b), C[3] = H3(c), D[3] = H3(d); return (_Float16)(double)orient_p3(A, B, C, D);
}
_Float16 _simd_incircle_ph2(h2v x, h2v a, h2v b, h2v c) {
    ld X[2] = H2(x), A[2] = H2(a), B[2] = H2(b), C[2] = H2(c); return (_Float16)(double)incircle_ld(X, A, B, C);
}
_Float16 _simd_insphere_ph3(h3v x, h3v a, h3v b, h3v c, h3v d) {
    ld X[3] = H3(x), A[3] = H3(a), B[3] = H3(b), C[3] = H3(c), D[3] = H3(d);
    return (_Float16)(double)insphere_ld(A, B, C, D, X);
}

/* ================================================================ matrizes half e identidades (simd/matrix.h) */
typedef struct { h2v c[2]; } simd_half2x2;
typedef struct { h3v c[3]; } simd_half3x3;
typedef struct { h4v c[4]; } simd_half4x4;
typedef struct { f2v c[2]; } simd_float2x2;
typedef struct { f3v c[3]; } simd_float3x3;
typedef struct { d2v c[2]; } simd_double2x2;
typedef struct { d4v c[4]; } simd_double4x4;

/* Gauss-Jordan em double com pivô parcial; singular devolve infinitos, como as __invert_f* (libc_corpus4.c) */
static void inverte(double *m, int n) {
    double a[4][8];
    for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { a[i][j] = m[j * n + i]; a[i][n + j] = i == j; }
    for (int c = 0; c < n; c++) {
        int p = c;
        for (int r = c + 1; r < n; r++) if (fabs(a[r][c]) > fabs(a[p][c])) p = r;
        if (p != c) for (int k = 0; k < 2 * n; k++) { double t = a[c][k]; a[c][k] = a[p][k]; a[p][k] = t; }
        double d = a[c][c];
        if (d == 0) { for (int i = 0; i < n * n; i++) m[i] = 1.0 / 0.0; return; }
        for (int k = 0; k < 2 * n; k++) a[c][k] /= d;
        for (int r = 0; r < n; r++) if (r != c && a[r][c] != 0) { double f = a[r][c]; for (int k = 0; k < 2 * n; k++) a[r][k] -= f * a[c][k]; }
    }
    for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) m[j * n + i] = a[i][n + j];
}
#define INV_H(N, T) \
    T __invert_h##N(T x) { \
        double m[N * N]; for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) m[j * N + i] = (double)(float)x.c[j][i]; \
        inverte(m, N); \
        T r; memset(&r, 0, sizeof r); \
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) r.c[j][i] = (_Float16)m[j * N + i]; \
        return r; }
INV_H(2, simd_half2x2) INV_H(3, simd_half3x3) INV_H(4, simd_half4x4)

const simd_half2x2 matrix_identity_half2x2 = {{{1, 0}, {0, 1}}};
const simd_half3x3 matrix_identity_half3x3 = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
const simd_half4x4 matrix_identity_half4x4 = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
const simd_float2x2 matrix_identity_float2x2 = {{{1, 0}, {0, 1}}};
const simd_float3x3 matrix_identity_float3x3 = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
const simd_double2x2 matrix_identity_double2x2 = {{{1, 0}, {0, 1}}};
const simd_double4x4 matrix_identity_double4x4 = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};

/* ================================================================ half (_Float16) escalar
 * Calcula em float e arredonda uma vez para half: para ceil/floor/trunc/rint/round/fabs/copysign/fmax/fmin/sqrt o
 * resultado é o correto; fma e hypot em float têm folga de precisão sobre o half. */
static float h2f(_Float16 h) { return (float)h; }
static _Float16 f2h(float f) { return (_Float16)f; }
static u16 hbits(_Float16 h) { u16 b; memcpy(&b, &h, 2); return b; }
static _Float16 hdebits(u16 b) { _Float16 h; memcpy(&h, &b, 2); return h; }
float ceilf(float), floorf(float), truncf(float), rintf(float), fabsf(float), copysignf(float, float),
    fmaxf(float, float), fminf(float, float);
_Float16 __ceilf16(_Float16 x) { return f2h(ceilf(h2f(x))); }
_Float16 __floorf16(_Float16 x) { return f2h(floorf(h2f(x))); }
_Float16 __truncf16(_Float16 x) { return f2h(truncf(h2f(x))); }
_Float16 __rintf16(_Float16 x) { return f2h(rintf(h2f(x))); }
_Float16 __roundf16(_Float16 x) { return f2h(roundf(h2f(x))); }
_Float16 __fabsf16(_Float16 x) { return hdebits(hbits(x) & 0x7fff); }
_Float16 __copysignf16(_Float16 x, _Float16 y) { return hdebits((u16)((hbits(x) & 0x7fff) | (hbits(y) & 0x8000))); }
_Float16 __sqrtf16(_Float16 x) { return f2h(sqrtf(h2f(x))); }
_Float16 __fmaxf16(_Float16 x, _Float16 y) { return f2h(fmaxf(h2f(x), h2f(y))); }
_Float16 __fminf16(_Float16 x, _Float16 y) { return f2h(fminf(h2f(x), h2f(y))); }
_Float16 __hypotf16(_Float16 x, _Float16 y) { return f2h(hypotf(h2f(x), h2f(y))); }
/* o produto de dois half cabe exato em float (11+11 bits); a soma em double arredonda uma vez antes do half */
_Float16 __fmaf16(_Float16 x, _Float16 y, _Float16 z) { return (_Float16)((double)h2f(x) * h2f(y) + h2f(z)); }
/* nextafter no espaço de bits do half (o vizinho em float não é o vizinho em half) */
_Float16 __nextafterf16(_Float16 x, _Float16 y) {
    u16 bx = hbits(x), by = hbits(y);
    if ((bx & 0x7fff) > 0x7c00 || (by & 0x7fff) > 0x7c00) return f2h(h2f(x) + h2f(y));   /* NaN */
    if (h2f(x) == h2f(y)) return y;
    if ((bx & 0x7fff) == 0) return hdebits((u16)((by & 0x8000) | 1));
    if ((h2f(x) < h2f(y)) == !(bx & 0x8000)) bx++; else bx--;
    return hdebits(bx);
}

/* ================================================================ classificação (math.h antigo) */
static int cl_nan(long double x) { return x != x; }
static int cl_inf(long double x) { return x == x && (x - x) != (x - x); }
static int cl_fin(long double x) { return x == x && (x - x) == (x - x); }
int __inline_isfinitef(float x) { return cl_fin(x); }
int __inline_isfinited(double x) { return cl_fin(x); }
int __inline_isfinitel(long double x) { return cl_fin(x); }
int __inline_isinff(float x) { return cl_inf(x); }
int __inline_isinfd(double x) { return cl_inf(x); }
int __inline_isinfl(long double x) { return cl_inf(x); }
int __inline_isnanf(float x) { return cl_nan(x); }
int __inline_isnand(double x) { return cl_nan(x); }
int __inline_isnanl(long double x) { return cl_nan(x); }
int __inline_isnormalf(float x) { return cl_fin(x) && fabsf(x) >= 1.17549435e-38f; }
int __inline_isnormald(double x) { return cl_fin(x) && fabs(x) >= 2.2250738585072014e-308; }
int __inline_isnormall(long double x) {
    if (!cl_fin(x)) return 0;
    if (x < 0) x = -x;
#if defined(__x86_64__)
    return x >= 3.36210314311209350626e-4932L;
#else
    return x >= 2.2250738585072014e-308;
#endif
}
int __inline_signbitf(float x) { return __builtin_signbit(x); }
int __inline_signbitd(double x) { return __builtin_signbit(x); }
int __inline_signbitl(long double x) { return __builtin_signbit(x); }
/* __isnan/__isinf/__isfinite/__isnormal sem sufixo: o long double do macro antigo de math.h */
int __isnan(long double x) { return cl_nan(x); }
int __isinf(long double x) { return cl_inf(x); }
int __isfinite(long double x) { return cl_fin(x); }
int __isnormal(long double x) { return __inline_isnormall(x); }
/* isnan/isinf como funções (binários de antes do macro do C99) */
int isnan(double x) { return cl_nan(x); }
int isinf(double x) { return cl_inf(x); }

/* ================================================================ seno e cosseno juntos */
void __sincos(double x, double *s, double *c) { *s = sin(x); *c = cos(x); }
void __sincosf(float x, float *s, float *c) { *s = sinf(x); *c = cosf(x); }
void __sincospi(double x, double *s, double *c) { *s = __sinpi(x); *c = __cospi(x); }
void __sincospif(float x, float *s, float *c) { *s = __sinpif(x); *c = __cospif(x); }

/* ================================================================ complexos simples (complex.h) */
static double _Complex cd(double r, double i) { double _Complex z; __real__ z = r; __imag__ z = i; return z; }
static float _Complex cf(float r, float i) { float _Complex z; __real__ z = r; __imag__ z = i; return z; }
static long double _Complex cl(long double r, long double i) { long double _Complex z; __real__ z = r; __imag__ z = i; return z; }
double creal(double _Complex z) { return __real__ z; }
float crealf(float _Complex z) { return __real__ z; }
long double creall(long double _Complex z) { return __real__ z; }
double cimag(double _Complex z) { return __imag__ z; }
float cimagf(float _Complex z) { return __imag__ z; }
long double cimagl(long double _Complex z) { return __imag__ z; }
double _Complex conj(double _Complex z) { return cd(__real__ z, -__imag__ z); }
float _Complex conjf(float _Complex z) { return cf(__real__ z, -__imag__ z); }
long double _Complex conjl(long double _Complex z) { return cl(__real__ z, -__imag__ z); }
/* cproj: um infinito em qualquer parte vai ao infinito da esfera de Riemann, (INF, ±0) com o sinal da parte imaginária */
double _Complex cproj(double _Complex z) {
    if (cl_inf(__real__ z) || cl_inf(__imag__ z)) return cd(1.0 / 0.0, copysign(0.0, __imag__ z));
    return z;
}
float _Complex cprojf(float _Complex z) {
    if (cl_inf(__real__ z) || cl_inf(__imag__ z)) return cf(1.0f / 0.0f, copysignf(0.0f, __imag__ z));
    return z;
}
long double _Complex cprojl(long double _Complex z) {
    if (cl_inf(__real__ z) || cl_inf(__imag__ z)) return cl(1.0L / 0.0L, __builtin_copysignl(0.0L, __imag__ z));
    return z;
}

/* ================================================================ nomes BSD legados */
double gamma(double x) { return tgamma(x); }              /* no macOS, gamma é o tgamma (math.h: substituto "tgamma") */
double nextafterd(double x, double y) { return nextafter(x, y); }
long rinttol(double x) { return (long)rint(x); }
long roundtol(double x) { return (long)round(x); }
struct exception;
/* matherr: o macOS nunca chama; 0 = "use o tratamento padrão" */
int matherr(struct exception *e) { (void)e; return 0; }
/* versão da libm: o que o Libm da Apple publica é um número de versão em double */
const double __Libm_version = 2026.0;

/* ================================================================ fenv: fegetexcept, fesetexcept, FLT_ROUNDS */
#define EXC_TODAS 0x3F
#if defined(__x86_64__)
static u32 le_mxcsr(void) { u32 v; __asm__ volatile("stmxcsr %0" : "=m"(v)); return v; }
static void poe_mxcsr(u32 v) { __asm__ volatile("ldmxcsr %0" : : "m"(v)); }
/* fegetexcept: as exceções com trap ligado (máscara desligada no MXCSR, bits 7..12) */
int fegetexcept(void) { return (int)(~(le_mxcsr() >> 7) & EXC_TODAS); }
/* fesetexcept (C23): liga as flags pedidas sem disparar trap; o x87 recebe pelo fnstenv/fldenv */
int fesetexcept(int e) {
    u32 m = (u32)e & EXC_TODAS;
    struct { u32 control, status, tag, ip, cs, dp, ds; } env;
    __asm__ volatile("fnstenv %0" : "=m"(env));
    env.status |= m;
    __asm__ volatile("fldenv %0" : : "m"(env));
    poe_mxcsr(le_mxcsr() | m);
    return 0;
}
/* FLT_ROUNDS: 0 zero, 1 mais próximo, 2 +inf, 3 -inf (o RC do x87 é 0 mais próximo, 1 -inf, 2 +inf, 3 zero) */
int __fegetfltrounds(void) {
    u16 cw; __asm__ volatile("fnstcw %0" : "=m"(cw));
    static const int tab[4] = {1, 3, 2, 0};
    return tab[(cw >> 10) & 3];
}
#else
static u64 le_fpcr(void) { u64 v; __asm__ volatile("mrs %0, fpcr" : "=r"(v)); return v; }
static u64 le_fpsr(void) { u64 v; __asm__ volatile("mrs %0, fpsr" : "=r"(v)); return v; }
static void poe_fpsr(u64 v) { __asm__ volatile("msr fpsr, %0" : : "r"(v)); }
/* no arm64 o FPCR tem os bits de trap 8..12 (IOE, DZE, OFE, UFE, IXE) na mesma ordem das flags 0..4 */
int fegetexcept(void) { return (int)((le_fpcr() >> 8) & 0x1F); }
int fesetexcept(int e) { poe_fpsr(le_fpsr() | ((u64)e & 0x9F)); return 0; }
/* RMode do FPCR (bits 22-23): 0 mais próximo, 1 +inf, 2 -inf, 3 zero */
int __fegetfltrounds(void) { static const int tab[4] = {1, 2, 3, 0}; return tab[(le_fpcr() >> 22) & 3]; }
#endif
