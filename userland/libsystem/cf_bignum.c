/*
 * mOS libSystem — _CFBigNum: o inteiro grande do CFNumber (SPI do CoreFoundation usada pelo NSNumber/NSDecimal
 * para somar, comparar e formatar inteiros de até 128 bits sem perder precisão).
 *
 * Layout do CF: 5 "dígitos" de 32 bits na base 10^9, do menos para o mais significativo, e o sinal (-1 ou 0) num
 * campo de 8 bits logo depois. Cabe qualquer valor de 128 bits (10^45 > 2^128). Soma/subtração devolvem o
 * "vai um" que transbordou o quinto dígito, como no CF.
 *
 * As conversões de/para 128 bits dividem por 10^9 em limbs de 32 bits, sem __udivti3.
 */
#include "foundation.h"
#include "libc.h"

typedef struct { u32 digits[5]; i32 sign : 8; u32 pad : 24; } cfbn_t;
#define CFBN_BASE 1000000000u
typedef unsigned __int128 cfbn_u128;
typedef __int128 cfbn_i128;

id CFNumberCreate(void *alloc, long type, const void *p);
u8 CFNumberGetValue(id n, long type, void *out);
u8 CFNumberIsFloatType(id n);

/* ---- conversões com o magnitude de 128 bits */
static void cfbn_from_u128(cfbn_t *r, cfbn_u128 v, int neg) {
    u32 limb[4] = { (u32)v, (u32)(v >> 32), (u32)(v >> 64), (u32)(v >> 96) };
    memset(r, 0, sizeof *r);
    for (int d = 0; d < 5; d++) {
        u64 rem = 0;
        for (int i = 3; i >= 0; i--) {
            u64 cur = (rem << 32) | limb[i];
            limb[i] = (u32)(cur / CFBN_BASE);
            rem = cur % CFBN_BASE;
        }
        r->digits[d] = (u32)rem;
    }
    int zero = 1;
    for (int d = 0; d < 5; d++) if (r->digits[d]) zero = 0;
    r->sign = neg && !zero ? -1 : 0;
}
/* magnitude truncada a 128 bits (o quinto dígito pode passar de 2^128) */
static cfbn_u128 cfbn_mag(const cfbn_t *a) {
    cfbn_u128 v = 0;
    for (int d = 4; d >= 0; d--) v = v * CFBN_BASE + a->digits[d];
    return v;
}
static cfbn_i128 cfbn_signed(const cfbn_t *a) { cfbn_u128 m = cfbn_mag(a); return a->sign < 0 ? -(cfbn_i128)m : (cfbn_i128)m; }

void _CFBigNumInitWithInt8(cfbn_t *r, i8 v) { cfbn_from_u128(r, v < 0 ? (cfbn_u128)(-(i64)v) : (cfbn_u128)v, v < 0); }
void _CFBigNumInitWithInt16(cfbn_t *r, i16 v) { cfbn_from_u128(r, v < 0 ? (cfbn_u128)(-(i64)v) : (cfbn_u128)v, v < 0); }
void _CFBigNumInitWithInt32(cfbn_t *r, i32 v) { cfbn_from_u128(r, v < 0 ? (cfbn_u128)(-(i64)v) : (cfbn_u128)v, v < 0); }
void _CFBigNumInitWithInt64(cfbn_t *r, i64 v) { cfbn_from_u128(r, v < 0 ? (cfbn_u128)0 - (cfbn_u128)(u64)v : (cfbn_u128)v, v < 0); }
void _CFBigNumInitWithInt128(cfbn_t *r, cfbn_i128 v) { cfbn_from_u128(r, v < 0 ? (cfbn_u128)0 - (cfbn_u128)v : (cfbn_u128)v, v < 0); }
void _CFBigNumInitWithUInt8(cfbn_t *r, u8 v) { cfbn_from_u128(r, v, 0); }
void _CFBigNumInitWithUInt16(cfbn_t *r, u16 v) { cfbn_from_u128(r, v, 0); }
void _CFBigNumInitWithUInt32(cfbn_t *r, u32 v) { cfbn_from_u128(r, v, 0); }
void _CFBigNumInitWithUInt64(cfbn_t *r, u64 v) { cfbn_from_u128(r, v, 0); }
void _CFBigNumInitWithUInt128(cfbn_t *r, cfbn_u128 v) { cfbn_from_u128(r, v, 0); }
/* leitura: o valor convertido para o tipo pedido (os bits baixos, como o cast do C) */
i8 _CFBigNumGetInt8(const cfbn_t *a) { return (i8)cfbn_signed(a); }
i16 _CFBigNumGetInt16(const cfbn_t *a) { return (i16)cfbn_signed(a); }
i32 _CFBigNumGetInt32(const cfbn_t *a) { return (i32)cfbn_signed(a); }
i64 _CFBigNumGetInt64(const cfbn_t *a) { return (i64)cfbn_signed(a); }
cfbn_i128 _CFBigNumGetInt128(const cfbn_t *a) { return cfbn_signed(a); }
u8 _CFBigNumGetUInt8(const cfbn_t *a) { return (u8)cfbn_signed(a); }
u16 _CFBigNumGetUInt16(const cfbn_t *a) { return (u16)cfbn_signed(a); }
u32 _CFBigNumGetUInt32(const cfbn_t *a) { return (u32)cfbn_signed(a); }
u64 _CFBigNumGetUInt64(const cfbn_t *a) { return (u64)cfbn_signed(a); }
cfbn_u128 _CFBigNumGetUInt128(const cfbn_t *a) { return (cfbn_u128)cfbn_signed(a); }

/* kCFNumberSInt8Type=1 ... kCFNumberCGFloatType=16 (os de ponto flutuante viram inteiro, truncados) */
void _CFBigNumInitWithBytes(cfbn_t *r, const void *b, long type) {
    memset(r, 0, sizeof *r);
    if (!b) return;
    switch (type) {
    case 1: case 7: _CFBigNumInitWithInt8(r, *(const i8 *)b); break;
    case 2: case 8: _CFBigNumInitWithInt16(r, *(const i16 *)b); break;
    case 3: case 9: _CFBigNumInitWithInt32(r, *(const i32 *)b); break;
    case 5: case 12: { double d = *(const float *)b; _CFBigNumInitWithInt64(r, (i64)d); break; }
    case 6: case 13: case 16: { double d = *(const double *)b; _CFBigNumInitWithInt64(r, (i64)d); break; }
    case 17: _CFBigNumInitWithInt128(r, *(const cfbn_i128 *)b); break;   /* kCFNumberSInt128Type (SPI) */
    default: _CFBigNumInitWithInt64(r, *(const i64 *)b); break;
    }
}
void _CFBigNumInitWithCFNumber(cfbn_t *r, id n) {
    i64 v = 0;
    memset(r, 0, sizeof *r);
    if (!n) return;
    if (CFNumberIsFloatType(n)) { double d = 0; CFNumberGetValue(n, 13, &d); v = (i64)d; }
    else CFNumberGetValue(n, 4, &v);
    _CFBigNumInitWithInt64(r, v);
}
/* NSNumber de 64 bits quando cabe; senão um double com o valor mais próximo */
id _CFNumberCreateWithBigNum(const cfbn_t *a) {
    if (!a) return 0;
    cfbn_i128 v = cfbn_signed(a);
    if (v >= -(cfbn_i128)0x7FFFFFFFFFFFFFFFLL - 1 && v <= (cfbn_i128)0x7FFFFFFFFFFFFFFFLL) { i64 x = (i64)v; return CFNumberCreate(0, 4, &x); }
    double d = 0;
    for (int i = 4; i >= 0; i--) d = d * CFBN_BASE + a->digits[i];
    if (a->sign < 0) d = -d;
    return CFNumberCreate(0, 13, &d);
}

/* ---- aritmética */
static int cfbn_cmp_mag(const cfbn_t *a, const cfbn_t *b) {
    for (int i = 4; i >= 0; i--) if (a->digits[i] != b->digits[i]) return a->digits[i] < b->digits[i] ? -1 : 1;
    return 0;
}
long _CFBigNumCompare(const cfbn_t *a, const cfbn_t *b) {
    int an = a->sign < 0, bn = b->sign < 0;
    if (an != bn) return an ? -1 : 1;
    int c = cfbn_cmp_mag(a, b);
    return an ? -c : c;
}
void _CFBigNumNeg(cfbn_t *r, const cfbn_t *a) {
    cfbn_t t = *a;
    int zero = 1;
    for (int i = 0; i < 5; i++) if (t.digits[i]) zero = 0;
    t.sign = zero ? 0 : (a->sign < 0 ? 0 : -1);
    *r = t;
}
/* |a| + |b| em r; devolve o vai-um final */
static u8 cfbn_add_mag(cfbn_t *r, const cfbn_t *a, const cfbn_t *b) {
    u32 carry = 0;
    for (int i = 0; i < 5; i++) {
        u32 s = a->digits[i] + b->digits[i] + carry;
        carry = s >= CFBN_BASE;
        r->digits[i] = carry ? s - CFBN_BASE : s;
    }
    return (u8)carry;
}
/* |a| - |b| em r, com |a| >= |b| */
static void cfbn_sub_mag(cfbn_t *r, const cfbn_t *a, const cfbn_t *b) {
    i64 borrow = 0;
    for (int i = 0; i < 5; i++) {
        i64 d = (i64)a->digits[i] - b->digits[i] - borrow;
        borrow = d < 0;
        r->digits[i] = (u32)(borrow ? d + CFBN_BASE : d);
    }
}
u8 _CFBigNumAdd(cfbn_t *r, const cfbn_t *a, const cfbn_t *b) {
    cfbn_t t;
    u8 carry = 0;
    memset(&t, 0, sizeof t);
    if ((a->sign < 0) == (b->sign < 0)) {
        carry = cfbn_add_mag(&t, a, b);
        t.sign = a->sign < 0 ? -1 : 0;
    } else if (cfbn_cmp_mag(a, b) >= 0) {
        cfbn_sub_mag(&t, a, b);
        t.sign = a->sign < 0 ? -1 : 0;
    } else {
        cfbn_sub_mag(&t, b, a);
        t.sign = b->sign < 0 ? -1 : 0;
    }
    int zero = 1;
    for (int i = 0; i < 5; i++) if (t.digits[i]) zero = 0;
    if (zero) t.sign = 0;
    *r = t;
    return carry;
}
u8 _CFBigNumSub(cfbn_t *r, const cfbn_t *a, const cfbn_t *b) {
    cfbn_t nb;
    _CFBigNumNeg(&nb, b);
    return _CFBigNumAdd(r, a, &nb);
}

/* ---- texto */
void _CFBigNumToCString(const cfbn_t *a, u8 leading_zeros, u8 leading_plus, char *buf, size_t cap) {
    char t[64];
    int n = 0;
    if (!buf || !cap) return;
    if (a->sign < 0) t[n++] = '-';
    else if (leading_plus) t[n++] = '+';
    int started = leading_zeros;
    for (int i = 4; i >= 0; i--) {
        char d[16];
        if (started) snprintf(d, sizeof d, "%09u", a->digits[i]);
        else if (a->digits[i] || i == 0) { snprintf(d, sizeof d, "%u", a->digits[i]); started = 1; }
        else continue;
        for (char *p = d; *p && n < (int)sizeof t - 1; p++) t[n++] = *p;
    }
    t[n] = 0;
    size_t len = (size_t)n < cap - 1 ? (size_t)n : cap - 1;
    memcpy(buf, t, len);
    buf[len] = 0;
}
/* aceita espaço, sinal e dígitos decimais; para no primeiro caractere que não é dígito */
void _CFBigNumFromCString(cfbn_t *r, const char *s) {
    memset(r, 0, sizeof *r);
    if (!s) return;
    while (*s == ' ' || *s == '\t') s++;
    int neg = 0;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    while (*s == '0') s++;
    const char *e = s;
    while (*e >= '0' && *e <= '9') e++;
    /* lê de trás para frente em blocos de 9 dígitos */
    for (int d = 0; d < 5 && e > s; d++) {
        const char *b = e - 9 < s ? s : e - 9;
        u32 v = 0;
        for (const char *p = b; p < e; p++) v = v * 10 + (u32)(*p - '0');
        r->digits[d] = v;
        e = b;
    }
    int zero = 1;
    for (int i = 0; i < 5; i++) if (r->digits[i]) zero = 0;
    r->sign = neg && !zero ? -1 : 0;
}
char *_CFBigNumCopyDescription(const cfbn_t *a) {
    char *b = malloc(64);
    if (b) _CFBigNumToCString(a, 0, 0, b, 64);
    return b;
}
