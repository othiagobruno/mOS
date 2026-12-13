/*
 * mOS libSystem — conversões entre inteiros de 128 bits e ponto flutuante do compiler-rt que o libSystem do macOS
 * reexporta (libcompiler_rt.dylib) e que ainda faltavam:
 *
 *   __fixdfti  __fixsfti  __fixxfti       double/float/long double -> __int128 (trunca para zero)
 *   __fixunsdfti __fixunssfti __fixunsxfti                       -> unsigned __int128
 *   __floattisf __floatuntisf             __int128 -> float (arredonda ao par mais próximo)
 *   __floattixf                           __int128 -> long double x87 (64 bits de mantissa)
 *
 * Mesma semântica do compiler-rt: fora do alcance satura (com sinal: INT128_MIN/MAX; sem sinal: 0 para negativo e
 * ~0 para grande demais); NaN vira 0 nas versões sem sinal e INT128_MAX/MIN conforme o bit de sinal nas outras.
 * Tudo por bits: um cast entre __int128 e ponto flutuante aqui dentro viraria chamada para a própria função.
 * __floattidf/__floatuntidf estão em compat_agentes.c e __floatuntixf em corpus2.c.
 * Código próprio.
 */
#include "sys.h"

typedef unsigned __int128 u128;
typedef __int128 i128;

#define U128_MAX (~(u128)0)
#define I128_MAX ((i128)(U128_MAX >> 1))
#define I128_MIN (-I128_MAX - 1)

/* |valor| = m * 2^(e) com m inteiro de 'bits' bits; trunca para zero */
static u128 mag_trunc(u64 m, int e) {
    if (e >= 0) return (u128)m << e;
    if (e <= -64) return 0;
    return (u128)(m >> -e);
}

/* ---------------------------------------------------------------- double */
static int dparts(double a, int *sign, u64 *m, int *e) {    /* 1 se finito e não nulo; e = expoente de m (inteiro) */
    u64 b; __builtin_memcpy(&b, &a, 8);
    *sign = (int)(b >> 63);
    int ex = (int)((b >> 52) & 0x7ff);
    u64 fr = b & ((1ull << 52) - 1);
    if (ex == 0x7ff) { *m = fr; *e = 0x7fff; return 0; }  /* inf/NaN: e marca */
    if (ex == 0) { *m = fr; *e = -1074; return fr != 0; }
    *m = fr | (1ull << 52);
    *e = ex - 1075;
    return 1;
}
u128 __fixunsdfti(double a) {
    int s, e; u64 m;
    int fin = dparts(a, &s, &m, &e);
    if (e == 0x7fff) return (s || m) ? 0 : U128_MAX;       /* -inf/NaN -> 0, +inf -> ~0 */
    if (!fin || s) return 0;
    if (e + 53 > 128) return U128_MAX;
    return mag_trunc(m, e);
}
i128 __fixdfti(double a) {
    int s, e; u64 m;
    int fin = dparts(a, &s, &m, &e);
    if (e == 0x7fff) return s ? I128_MIN : I128_MAX;
    if (!fin) return 0;
    if (e + 53 > 127) return s ? I128_MIN : I128_MAX;
    u128 r = mag_trunc(m, e);
    return s ? -(i128)r : (i128)r;
}

/* ---------------------------------------------------------------- float */
static int fparts(float a, int *sign, u64 *m, int *e) {
    u32 b; __builtin_memcpy(&b, &a, 4);
    *sign = (int)(b >> 31);
    int ex = (int)((b >> 23) & 0xff);
    u32 fr = b & ((1u << 23) - 1);
    if (ex == 0xff) { *m = fr; *e = 0x7fff; return 0; }
    if (ex == 0) { *m = fr; *e = -149; return fr != 0; }
    *m = fr | (1u << 23);
    *e = ex - 150;
    return 1;
}
u128 __fixunssfti(float a) {
    int s, e; u64 m;
    int fin = fparts(a, &s, &m, &e);
    if (e == 0x7fff) return (s || m) ? 0 : U128_MAX;
    if (!fin || s) return 0;
    if (e + 24 > 128) return U128_MAX;
    return mag_trunc(m, e);
}
i128 __fixsfti(float a) {
    int s, e; u64 m;
    int fin = fparts(a, &s, &m, &e);
    if (e == 0x7fff) return s ? I128_MIN : I128_MAX;
    if (!fin) return 0;
    if (e + 24 > 127) return s ? I128_MIN : I128_MAX;
    u128 r = mag_trunc(m, e);
    return s ? -(i128)r : (i128)r;
}

/* u128 -> float: reduz a 64 bits com bit pegajoso e converte uma vez (o hardware arredonda ao par) */
static float u64_to_f(u64 v) {
#if defined(__x86_64__)
    float r;
    if ((i64)v >= 0) { __asm__("cvtsi2ssq %1, %0" : "=x"(r) : "r"((i64)v)); return r; }
    __asm__("cvtsi2ssq %1, %0" : "=x"(r) : "r"((i64)(v >> 1 | (v & 1))));
    return r * 2.0f;
#else
    float r;
    __asm__("ucvtf %s0, %x1" : "=w"(r) : "r"(v));
    return r;
#endif
}
static float pow2f(int e) {                                   /* 2^e para 0 <= e < 128 */
    u32 b = (u32)(e + 127) << 23;
    float r; __builtin_memcpy(&r, &b, 4);
    return r;
}
float __floatuntisf(u128 a) {
    u64 hi = (u64)(a >> 64), lo = (u64)a;
    if (!hi) return u64_to_f(lo);
    int sh = 64 - __builtin_clzll(hi);
    u64 top = (u64)(a >> sh);
    if (a & (((u128)1 << sh) - 1)) top |= 1;                  /* bit pegajoso: o hardware arredonda uma vez só */
    return u64_to_f(top) * pow2f(sh);
}
float __floattisf(i128 a) {
    if (a < 0) return -__floatuntisf((u128)0 - (u128)a);
    return __floatuntisf((u128)a);
}

/* ---------------------------------------------------------------- long double (x87, 80 bits) */
#if defined(__x86_64__)
typedef union { long double ld; struct { u64 m; u16 se; } p; } xf_t;

u128 __fixunsxfti(long double a) {
    xf_t u; u.ld = a;
    int s = u.p.se >> 15, ex = u.p.se & 0x7fff;
    u64 m = u.p.m;
    if (ex == 0x7fff) return (s || (m << 1)) ? 0 : U128_MAX;
    if (s || !m) return 0;
    int e = ex - 16383 - 63;                                  /* valor = m * 2^e */
    if (e + 64 > 128) return U128_MAX;
    return mag_trunc(m, e);
}
i128 __fixxfti(long double a) {
    xf_t u; u.ld = a;
    int s = u.p.se >> 15, ex = u.p.se & 0x7fff;
    u64 m = u.p.m;
    if (ex == 0x7fff) return s ? I128_MIN : I128_MAX;
    if (!m) return 0;
    int e = ex - 16383 - 63;
    if (e + 64 > 127) {
        /* -2^127 cabe: m = 2^63, e = 64 */
        if (s && e == 64 && m == (1ull << 63)) return I128_MIN;
        return s ? I128_MIN : I128_MAX;
    }
    u128 r = mag_trunc(m, e);
    return s ? -(i128)r : (i128)r;
}
/* |a| com 64 bits de mantissa: arredonda ao par quando passa de 64 bits */
static long double u128_to_xf(u128 a, int neg) {
    xf_t u;
    if (!a) { u.p.m = 0; u.p.se = (u16)(neg << 15); return u.ld; }
    u64 hi = (u64)(a >> 64);
    int nb = hi ? 128 - __builtin_clzll(hi) : 64 - __builtin_clzll((u64)a);   /* bits significativos */
    u64 m;
    int e = nb - 1;                                            /* expoente do bit mais alto */
    if (nb <= 64) m = (u64)a << (64 - nb);
    else {
        int sh = nb - 64;
        m = (u64)(a >> sh);
        u128 rest = a & (((u128)1 << sh) - 1), half = (u128)1 << (sh - 1);
        if (rest > half || (rest == half && (m & 1))) {
            if (++m == 0) { m = 1ull << 63; e++; }             /* passou de 64 bits: 1.000... * 2^(e+1) */
        }
    }
    u.p.m = m;
    u.p.se = (u16)((neg << 15) | (e + 16383));
    return u.ld;
}
long double __floattixf(i128 a) {
    if (a < 0) return u128_to_xf((u128)0 - (u128)a, 1);
    return u128_to_xf((u128)a, 0);
}
#endif
