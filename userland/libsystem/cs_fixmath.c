/*
 * mOS libSystem — aritmética e utilitários pequenos do CarbonCore (CoreServices):
 *   FixMath.h      Fixed (16.16), Fract (2.30), wide de 64 bits e as conversões para double;
 *   Math64.h       S64Absolute, U64Compare;
 *   ToolUtils.h    BitTst/BitSet/BitClr (bit 0 = bit mais alto do primeiro byte, como no 68k), BitAnd...;
 *   DriverSynchronization.h  AddAtomic*, BitAndAtomic*..., CompareAndSwap, TestAndSet/TestAndClear;
 *   OSUtils.h      filas do sistema (Enqueue/Dequeue), Delay, IsMetric, SysError, UPP de tarefa adiada;
 *   Endian.h       flippers registráveis (CoreEndianInstallFlipper) e Endian64_Swap;
 *   fp.h           decimal do SANE (num2dec, dec2num, str2dec, dec2str...), extended80 <-> double/long double,
 *                  randomx, compound, annuity, relation e a constante pi.
 * Saturação como o Mac: estouro de Fixed/Fract vira 0x7FFFFFFF ou 0x80000000.
 * UPP no Mac OS X 64 bits é o próprio ponteiro de função: New*UPP devolve a rotina, Dispose*UPP não tem o que soltar.
 */
#include "sys.h"
#include "libc.h"

typedef i32 Fixed;
typedef i32 Fract;
typedef u32 UnsignedFixed;
typedef i32 OSStatus;
typedef short OSErr;
typedef u8 Boolean;
typedef u32 OSType;
typedef unsigned long ByteCount;
typedef struct { u32 lo; i32 hi; } wide;   /* little-endian: mesmo layout do int64 */
_Static_assert(sizeof(wide) == 8, "wide");

double sqrt(double x);
double sin(double x);
double cos(double x);
double atan2(double y, double x);
double floor(double x);
double log1p(double x);
double expm1(double x);
double exp(double x);
double strtod(const char *s, char **end);
int snprintf(char *b, size_t n, const char *fmt, ...);
int usleep(unsigned us);
unsigned TickCount(void);
const char *cx_locale_id(void);

/* ======================================================================== Fixed / Fract */
static i32 sat64(i64 v) { return v > 0x7fffffffLL ? 0x7fffffff : v < -0x80000000LL ? (i32)0x80000000 : (i32)v; }
static i32 sat_d(double v) {
    if (v != v) return 0;
    if (v >= 2147483647.0) return 0x7fffffff;
    if (v <= -2147483648.0) return (i32)0x80000000;
    return (i32)(v < 0 ? v - 0.5 : v + 0.5);
}
/* divisão com arredondamento para o mais próximo (metade se afasta do zero) */
static i64 div_round(i64 n, i64 d) {
    int neg = (n < 0) != (d < 0);
    u64 un = n < 0 ? (u64)-n : (u64)n, ud = d < 0 ? (u64)-d : (u64)d;
    u64 q = (un + ud / 2) / ud;
    return neg ? -(i64)q : (i64)q;
}
Fixed FixMul(Fixed a, Fixed b) {
    i64 p = (i64)a * b;
    return sat64((p + (p >= 0 ? 0x8000 : 0x7fff)) >> 16);
}
Fixed FixDiv(Fixed x, Fixed y) {
    if (!y) return x >= 0 ? 0x7fffffff : (i32)0x80000000;
    return sat64(div_round((i64)x << 16, y));
}
Fixed FixRatio(short numer, short denom) {
    if (!denom) return numer >= 0 ? 0x7fffffff : (i32)0x80000000;
    return sat64(div_round((i64)numer << 16, denom));
}
short FixRound(Fixed x) { return (short)(((i64)x + 0x8000) >> 16); }
i32 Fix2Long(Fixed x) { return (i32)(((i64)x + 0x8000) >> 16); }
Fixed Long2Fix(i32 x) { return sat64((i64)x << 16); }
Fract Fix2Frac(Fixed x) { return sat64((i64)x << 14); }
Fixed Frac2Fix(Fract x) { return (i32)(((i64)x + 0x2000) >> 14); }
double Fix2X(Fixed x) { return (double)x / 65536.0; }
Fixed X2Fix(double x) { return sat_d(x * 65536.0); }
double Frac2X(Fract x) { return (double)x / 1073741824.0; }
Fract X2Frac(double x) { return sat_d(x * 1073741824.0); }
Fract FracMul(Fract x, Fract y) {
    i64 p = (i64)x * y;
    return sat64((p + (p >= 0 ? 0x20000000 : 0x1fffffff)) >> 30);
}
Fract FracDiv(Fract x, Fract y) {
    if (!y) return x >= 0 ? 0x7fffffff : (i32)0x80000000;
    return sat64(div_round((i64)x << 30, y));
}
static u64 isqrt64(u64 v) {
    u64 r = 0, bit = 1ULL << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
        bit >>= 2;
    }
    return r;
}
/* o argumento é lido sem sinal (0 a 4), como no Mac; resultado também em Fract */
Fract FracSqrt(Fract x) {
    u64 r = isqrt64((u64)(u32)x << 30);
    return r > 0x7fffffffULL ? (i32)0xffffffffu : (i32)r;
}
Fract FracSin(Fixed x) { return X2Frac(sin(Fix2X(x))); }
Fract FracCos(Fixed x) { return X2Frac(cos(Fix2X(x))); }
/* ângulo de (x, y) em radianos, em Fixed */
Fixed FixATan2(i32 x, i32 y) { return (x == 0 && y == 0) ? 0 : X2Fix(atan2((double)y, (double)x)); }
UnsignedFixed UnsignedFixedMulDiv(UnsignedFixed value, UnsignedFixed multiplier, UnsignedFixed divisor) {
    if (!divisor) return 0xffffffffu;
    u64 r = ((u64)value * multiplier + divisor / 2) / divisor;
    return r > 0xffffffffULL ? 0xffffffffu : (u32)r;
}

/* ======================================================================== wide (64 bits com sinal) */
static i64 wget(const wide *w) { i64 v; memcpy(&v, w, 8); return v; }
static wide *wput(wide *w, i64 v) { memcpy(w, &v, 8); return w; }
wide *WideAdd(wide *target, const wide *source) { return wput(target, (i64)((u64)wget(target) + (u64)wget(source))); }
wide *WideSubtract(wide *target, const wide *source) { return wput(target, (i64)((u64)wget(target) - (u64)wget(source))); }
wide *WideNegate(wide *target) { return wput(target, (i64)(0 - (u64)wget(target))); }
short WideCompare(const wide *target, const wide *source) {
    i64 a = wget(target), b = wget(source);
    return a < b ? -1 : a > b ? 1 : 0;
}
wide *WideMultiply(i32 multiplicand, i32 multiplier, wide *target) { return wput(target, (i64)multiplicand * multiplier); }
/* positivo = para a direita, com o resto arredondado para cima; negativo = para a esquerda */
wide *WideShift(wide *target, i32 shift) {
    i64 v = wget(target);
    if (shift > 0) {
        if (shift >= 64) return wput(target, 0);
        i64 r = v >> shift;
        if ((v >> (shift - 1)) & 1) r++;
        return wput(target, r);
    }
    if (shift < 0) return wput(target, -shift >= 64 ? 0 : (i64)((u64)v << -shift));
    return target;
}
/* sem arredondamento */
wide *WideBitShift(wide *target, i32 shift) {
    i64 v = wget(target);
    if (shift > 0) return wput(target, shift >= 64 ? (v < 0 ? -1 : 0) : v >> shift);
    if (shift < 0) return wput(target, -shift >= 64 ? 0 : (i64)((u64)v << -shift));
    return target;
}
u32 WideSquareRoot(const wide *source) { return (u32)isqrt64((u64)wget(source)); }
/* quociente de 32 bits; estouro vira positiveInfinity/negativeInfinity; remainder == (SInt32 *)-1: estouro vai para
 * negativeInfinity e não há resto a gravar */
i32 WideDivide(const wide *dividend, i32 divisor, i32 *remainder) {
    i64 n = wget(dividend);
    int norem = remainder == (i32 *)-1L;
    if (!divisor) { if (remainder && !norem) *remainder = 0; return norem || n < 0 ? (i32)0x80000000 : 0x7fffffff; }
    i64 q = n / divisor, r = n % divisor;
    if (remainder && !norem) *remainder = (i32)r;
    if (q > 0x7fffffffLL) return norem ? (i32)0x80000000 : 0x7fffffff;
    if (q < -0x80000000LL) return (i32)0x80000000;
    return (i32)q;
}
wide *WideWideDivide(wide *dividend, i32 divisor, i32 *remainder) {
    i64 n = wget(dividend);
    int norem = remainder == (i32 *)-1L;
    if (!divisor) { if (remainder && !norem) *remainder = 0; return wput(dividend, n < 0 ? (i64)0x8000000000000000ULL : 0x7fffffffffffffffLL); }
    if (divisor == -1 && n == (i64)0x8000000000000000ULL) { if (remainder && !norem) *remainder = 0; return wput(dividend, 0x7fffffffffffffffLL); }
    if (remainder && !norem) *remainder = (i32)(n % divisor);
    return wput(dividend, n / divisor);
}

/* ======================================================================== Math64 */
i64 S64Absolute(i64 value) { return value < 0 ? (i64)(0 - (u64)value) : value; }
i32 U64Compare(u64 left, u64 right) { return left < right ? -1 : left > right ? 1 : 0; }

/* ======================================================================== ToolUtils: bits */
Boolean BitTst(const void *bytePtr, long bitNum) { return (((const u8 *)bytePtr)[bitNum >> 3] & (0x80 >> (bitNum & 7))) != 0; }
void BitSet(void *bytePtr, long bitNum) { ((u8 *)bytePtr)[bitNum >> 3] |= (u8)(0x80 >> (bitNum & 7)); }
void BitClr(void *bytePtr, long bitNum) { ((u8 *)bytePtr)[bitNum >> 3] &= (u8)~(0x80 >> (bitNum & 7)); }
long BitAnd(long value1, long value2) { return value1 & value2; }
long BitOr(long value1, long value2) { return value1 | value2; }
long BitXor(long value1, long value2) { return value1 ^ value2; }
long BitNot(long value) { return ~value; }
/* positivo = para a esquerda, negativo = para a direita (lógico); contagem módulo 32, como no Toolbox */
long BitShift(long value, short count) {
    if (count >= 0) return (long)((unsigned long)value << (count & 31));
    return (long)((unsigned long)value >> ((-count) & 31));
}

/* ======================================================================== DriverSynchronization: atômicos
 * Todos devolvem o valor anterior. */
i32 AddAtomic(i32 amount, i32 *address) { return __atomic_fetch_add(address, amount, __ATOMIC_SEQ_CST); }
i16 AddAtomic16(i32 amount, i16 *address) { return __atomic_fetch_add(address, (i16)amount, __ATOMIC_SEQ_CST); }
i8 AddAtomic8(i32 amount, i8 *address) { return __atomic_fetch_add(address, (i8)amount, __ATOMIC_SEQ_CST); }
i16 IncrementAtomic16(i16 *address) { return __atomic_fetch_add(address, 1, __ATOMIC_SEQ_CST); }
i8 IncrementAtomic8(i8 *address) { return __atomic_fetch_add(address, 1, __ATOMIC_SEQ_CST); }
i16 DecrementAtomic16(i16 *address) { return __atomic_fetch_sub(address, 1, __ATOMIC_SEQ_CST); }
i8 DecrementAtomic8(i8 *address) { return __atomic_fetch_sub(address, 1, __ATOMIC_SEQ_CST); }
u32 BitAndAtomic(u32 mask, u32 *address) { return __atomic_fetch_and(address, mask, __ATOMIC_SEQ_CST); }
u16 BitAndAtomic16(u32 mask, u16 *address) { return __atomic_fetch_and(address, (u16)mask, __ATOMIC_SEQ_CST); }
u8 BitAndAtomic8(u32 mask, u8 *address) { return __atomic_fetch_and(address, (u8)mask, __ATOMIC_SEQ_CST); }
u32 BitOrAtomic(u32 mask, u32 *address) { return __atomic_fetch_or(address, mask, __ATOMIC_SEQ_CST); }
u16 BitOrAtomic16(u32 mask, u16 *address) { return __atomic_fetch_or(address, (u16)mask, __ATOMIC_SEQ_CST); }
u8 BitOrAtomic8(u32 mask, u8 *address) { return __atomic_fetch_or(address, (u8)mask, __ATOMIC_SEQ_CST); }
u32 BitXorAtomic(u32 mask, u32 *address) { return __atomic_fetch_xor(address, mask, __ATOMIC_SEQ_CST); }
u16 BitXorAtomic16(u32 mask, u16 *address) { return __atomic_fetch_xor(address, (u16)mask, __ATOMIC_SEQ_CST); }
u8 BitXorAtomic8(u32 mask, u8 *address) { return __atomic_fetch_xor(address, (u8)mask, __ATOMIC_SEQ_CST); }
Boolean CompareAndSwap(u32 oldValue, u32 newValue, u32 *address) {
    return __atomic_compare_exchange_n(address, &oldValue, newValue, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
/* bit 0 = bit mais alto do byte apontado (numeração do 68k); devolve o estado anterior do bit */
Boolean TestAndSet(u32 bit, u8 *address) {
    u8 m = (u8)(0x80 >> (bit & 7));
    return (__atomic_fetch_or(address + (bit >> 3), m, __ATOMIC_SEQ_CST) & m) != 0;
}
Boolean TestAndClear(u32 bit, u8 *address) {
    u8 m = (u8)(0x80 >> (bit & 7));
    return (__atomic_fetch_and(address + (bit >> 3), (u8)~m, __ATOMIC_SEQ_CST) & m) != 0;
}

/* ======================================================================== OSUtils */
typedef struct QElem { struct QElem *qLink; short qType; short qData[1]; } QElem;
typedef struct { volatile short qFlags; QElem *volatile qHead; QElem *volatile qTail; } QHdr;
static volatile int g_qlock;
static void qlock(void) { while (__atomic_exchange_n(&g_qlock, 1, __ATOMIC_ACQUIRE)) while (__atomic_load_n(&g_qlock, __ATOMIC_RELAXED)) { } }
static void qunlock(void) { __atomic_store_n(&g_qlock, 0, __ATOMIC_RELEASE); }
void Enqueue(QElem *qElement, QHdr *qHeader) {
    if (!qElement || !qHeader) return;
    qlock();
    qElement->qLink = 0;
    if (qHeader->qTail) qHeader->qTail->qLink = qElement;
    else qHeader->qHead = qElement;
    qHeader->qTail = qElement;
    qunlock();
}
/* qErr (-1) se o elemento não está na fila */
OSErr Dequeue(QElem *qElement, QHdr *qHeader) {
    if (!qElement || !qHeader) return -1;
    qlock();
    QElem *prev = 0, *e = qHeader->qHead;
    while (e && e != qElement) { prev = e; e = e->qLink; }
    if (!e) { qunlock(); return -1; }
    if (prev) prev->qLink = e->qLink; else qHeader->qHead = e->qLink;
    if (qHeader->qTail == e) qHeader->qTail = prev;
    e->qLink = 0;
    qunlock();
    return 0;
}
/* espera numTicks sexagésimos de segundo */
void Delay(unsigned long numTicks, unsigned long *finalTicks) {
    u64 us = (u64)numTicks * 1000000ULL / 60ULL;
    while (us) { unsigned step = us > 1000000ULL ? 1000000u : (unsigned)us; usleep(step); us -= step; }
    if (finalTicks) *finalTicks = TickCount();
}
/* sistema métrico, a não ser nas regiões que usam o sistema americano (EUA, Libéria, Mianmar) */
Boolean IsMetric(void) {
    const char *l = cx_locale_id();
    const char *u = l ? strchr(l, '_') : 0;
    if (!u) return 1;
    u++;
    return !(!strncmp(u, "US", 2) || !strncmp(u, "LR", 2) || !strncmp(u, "MM", 2));
}
/* erro de sistema irrecuperável: o Mac OS X registra e encerra o processo */
void SysError(short errorCode) {
    char b[64];
    int n = snprintf(b, sizeof b, "SysError %d\n", (int)errorCode);
    if (n > 0) write(2, b, (size_t)n);
    abort();
}
typedef void (*DeferredTaskProcPtr)(long dtParam);
DeferredTaskProcPtr NewDeferredTaskUPP(DeferredTaskProcPtr userRoutine) { return userRoutine; }
void DisposeDeferredTaskUPP(DeferredTaskProcPtr userUPP) { (void)userUPP; }
void InvokeDeferredTaskUPP(long dtParam, DeferredTaskProcPtr userUPP) { if (userUPP) userUPP(dtParam); }

/* ======================================================================== Endian: flippers */
typedef OSStatus (*CoreEndianFlipProc)(OSType dataDomain, OSType dataType, i16 id, void *dataPtr, ByteCount dataSize,
                                       Boolean currentlyNative, void *refcon);
typedef struct flipper { struct flipper *next; OSType domain, type; CoreEndianFlipProc proc; void *refcon; } flipper_t;
static flipper_t *g_flippers;
static volatile int g_flock;
static void flock_(void) { while (__atomic_exchange_n(&g_flock, 1, __ATOMIC_ACQUIRE)) { } }
static void funlock(void) { __atomic_store_n(&g_flock, 0, __ATOMIC_RELEASE); }
#define handlerNotFoundErr (-1856)
OSStatus CoreEndianInstallFlipper(OSType dataDomain, OSType dataType, CoreEndianFlipProc proc, void *refcon) {
    flock_();
    flipper_t *f = g_flippers;
    while (f && !(f->domain == dataDomain && f->type == dataType)) f = f->next;
    if (!f) {
        if (!proc) { funlock(); return 0; }
        f = calloc(1, sizeof *f);
        if (!f) { funlock(); return -108; }
        f->domain = dataDomain; f->type = dataType;
        f->next = g_flippers; g_flippers = f;
    }
    f->proc = proc; f->refcon = refcon;
    funlock();
    return 0;
}
OSStatus CoreEndianGetFlipper(OSType dataDomain, OSType dataType, CoreEndianFlipProc *proc, void **refcon) {
    if (!proc) return -50;
    flock_();
    flipper_t *f = g_flippers;
    while (f && !(f->domain == dataDomain && f->type == dataType && f->proc)) f = f->next;
    *proc = f ? f->proc : 0;
    if (refcon) *refcon = f ? f->refcon : 0;
    funlock();
    return f ? 0 : handlerNotFoundErr;
}
OSStatus CoreEndianFlipData(OSType dataDomain, OSType dataType, i16 id, void *data, ByteCount dataLen, Boolean currentlyNative) {
    CoreEndianFlipProc p = 0;
    void *rc = 0;
    OSStatus st = CoreEndianGetFlipper(dataDomain, dataType, &p, &rc);
    if (st) return st;
    return p(dataDomain, dataType, id, data, dataLen, currentlyNative, rc);
}
u64 Endian64_Swap(u64 value) { return __builtin_bswap64(value); }

/* ======================================================================== fp.h: SANE */
#define SIGDIGLEN 36
typedef struct { char sgn, unused; short exp; struct { u8 length; u8 text[SIGDIGLEN]; u8 unused; } sig; } decimal;
typedef struct { char style, unused; short digits; } decform;
typedef struct { i16 exp; u16 man[4]; } extended80;   /* man[0] = 16 bits mais altos da mantissa */
#ifdef MOS_ARM64
typedef double ldbl_t;   /* no arm64 da Apple long double é double */
#else
typedef long double ldbl_t;
#endif
_Static_assert(sizeof(decimal) == 42, "decimal");

const double pi = 3.14159265358979323846264338327950288;

static double scale2(double v, int e) {
    while (e > 0) { int s = e > 60 ? 60 : e; v *= (double)(1ULL << s); e -= s; }
    while (e < 0) { int s = -e > 60 ? 60 : -e; v /= (double)(1ULL << s); e += s; }
    return v;
}
static u64 dbits(double d) { u64 b; memcpy(&b, &d, 8); return b; }
static double bitsd(u64 b) { double d; memcpy(&d, &b, 8); return d; }
static double rint_even(double x) {
    if (!(x == x) || x >= 4503599627370496.0 || x <= -4503599627370496.0) return x;
    double f = floor(x), d = x - f;
    if (d > 0.5) return f + 1;
    if (d < 0.5) return f;
    return ((i64)f & 1) ? f + 1 : f;
}

/* ---- extended80 */
static void x80_from_parts(int neg, int e, u64 mant, extended80 *x) {
    x->exp = (i16)((neg ? 0x8000 : 0) | (e & 0x7fff));
    for (int i = 0; i < 4; i++) x->man[i] = (u16)(mant >> (48 - 16 * i));
}
static u64 x80_mant(const extended80 *x) {
    u64 m = 0;
    for (int i = 0; i < 4; i++) m = m << 16 | x->man[i];
    return m;
}
double x80tod(const extended80 *x80) {
    int neg = (x80->exp & 0x8000) != 0, e = x80->exp & 0x7fff;
    u64 m = x80_mant(x80);
    double r;
    if (e == 0x7fff) {
        if ((m << 1) == 0) r = __builtin_inf();
        else r = bitsd(0x7ff8000000000000ULL | ((m >> 11) & 0x000fffffffffffffULL));
    } else if (m == 0) r = 0.0;
    else {
        u64 top = m >> 11, rem = m & 0x7ff;
        if (rem > 0x400 || (rem == 0x400 && (top & 1))) top++;
        r = scale2((double)top, (e ? e : 1) - 16383 - 52);
    }
    return neg ? -r : r;
}
void dtox80(const double *x, extended80 *x80) {
    u64 b = dbits(*x);
    int neg = (int)(b >> 63), e = (int)((b >> 52) & 0x7ff);
    u64 f = b & 0x000fffffffffffffULL;
    if (e == 0x7ff) { x80_from_parts(neg, 0x7fff, 0x8000000000000000ULL | f << 11, x80); return; }
    if (e == 0) {
        if (!f) { x80_from_parts(neg, 0, 0, x80); return; }
        int sh = 0;
        while (!(f & (1ULL << 52))) { f <<= 1; sh++; }
        x80_from_parts(neg, 1 - 1023 + 16383 - sh, f << 11, x80);
        return;
    }
    x80_from_parts(neg, e - 1023 + 16383, 0x8000000000000000ULL | f << 11, x80);
}
#ifdef MOS_ARM64
void x80told(const extended80 *x80, ldbl_t *x) { *x = x80tod(x80); }
void ldtox80(const ldbl_t *x, extended80 *x80) { double d = *x; dtox80(&d, x80); }
#else
/* long double do x86 na memória: 8 bytes de mantissa (com o bit inteiro explícito) e 2 de sinal/expoente */
void x80told(const extended80 *x80, ldbl_t *x) {
    u8 b[16] = {0};
    u64 m = x80_mant(x80);
    u16 se = (u16)x80->exp;
    memcpy(b, &m, 8);
    memcpy(b + 8, &se, 2);
    memcpy(x, b, sizeof *x < 16 ? sizeof *x : 16);
}
void ldtox80(const ldbl_t *x, extended80 *x80) {
    u8 b[16] = {0};
    memcpy(b, x, sizeof *x < 16 ? sizeof *x : 16);
    u64 m;
    u16 se;
    memcpy(&m, b, 8);
    memcpy(&se, b + 8, 2);
    x80_from_parts(se >> 15, se & 0x7fff, m, x80);
}
#endif

/* ---- decimal */
static void dec_set(decimal *d, int neg, const char *digits, int n, int exp) {
    d->sgn = (char)neg; d->unused = 0;
    while (n > 1 && digits[0] == '0') { digits++; n--; }          /* zeros à esquerda não são significativos */
    if (n > SIGDIGLEN) { exp += n - SIGDIGLEN; n = SIGDIGLEN; }
    d->exp = (short)exp;
    d->sig.length = (u8)n;
    memcpy(d->sig.text, digits, (size_t)n);
    d->sig.unused = 0;
}
static void num2dec_d(const decform *f, double x, decimal *d) {
    u64 b = dbits(x);
    int neg = (int)(b >> 63);
    memset(d, 0, sizeof *d);
    d->sgn = (char)neg;
    if (x != x) {                                                   /* NaN: 'N' seguido do código em hexadecimal */
        char t[24];
        int n = snprintf(t, sizeof t, "N%04X", (unsigned)((b >> 32) & 0xffff));
        d->sig.length = (u8)n;
        memcpy(d->sig.text, t, (size_t)n);
        return;
    }
    if (x == __builtin_inf() || x == -__builtin_inf()) { d->sig.length = 1; d->sig.text[0] = 'I'; return; }
    if (x == 0) { d->sig.length = 1; d->sig.text[0] = '0'; return; }
    double ax = neg ? -x : x;
    char t[400];
    if (f && f->style == 1) {                                       /* FIXEDDECIMAL: digits casas depois da vírgula */
        int dg = f->digits;
        if (dg > 80) dg = 80;
        if (dg < -80) dg = -80;
        double v = ax;
        int post = dg;
        if (dg < 0) { for (int i = 0; i < -dg; i++) v /= 10; post = 0; }
        int n = snprintf(t, sizeof t, "%.*f", post, v);
        if (n <= 0 || n >= (int)sizeof t) { d->sig.length = 1; d->sig.text[0] = '?'; return; }
        char digs[400];
        int k = 0;
        for (int i = 0; i < n; i++) if (t[i] >= '0' && t[i] <= '9') digs[k++] = t[i];
        int lead = 0;
        while (lead < k - 1 && digs[lead] == '0') lead++;
        if (k - lead > SIGDIGLEN) { d->sig.length = 1; d->sig.text[0] = '?'; return; }   /* não cabe: '?' como o SANE */
        dec_set(d, neg, digs + lead, k - lead, -post + (dg < 0 ? -dg : 0));
        if (d->sig.length == 1 && d->sig.text[0] == '0') d->exp = 0;
        return;
    }
    int dg = f ? f->digits : 17;
    if (dg < 1) dg = 1;
    if (dg > SIGDIGLEN) dg = SIGDIGLEN;
    int n = snprintf(t, sizeof t, "%.*e", dg - 1, ax);
    if (n <= 0) { d->sig.length = 1; d->sig.text[0] = '?'; return; }
    char digs[64];
    int k = 0, i = 0;
    for (; i < n && t[i] != 'e' && t[i] != 'E'; i++) if (t[i] >= '0' && t[i] <= '9' && k < SIGDIGLEN) digs[k++] = t[i];
    int e10 = 0;
    if (i < n) e10 = (int)strtol(t + i + 1, 0, 10);
    dec_set(d, neg, digs, k, e10 - (k - 1));
}
void num2dec(const decform *f, double x, decimal *d) { if (d) num2dec_d(f, x, d); }
void num2decl(const decform *f, ldbl_t x, decimal *d) { if (d) num2dec_d(f, (double)x, d); }
double dec2num(const decimal *d) {
    if (!d) return 0;
    int n = d->sig.length > SIGDIGLEN ? SIGDIGLEN : d->sig.length;
    double r;
    if (!n || d->sig.text[0] == '0') r = 0;
    else if (d->sig.text[0] == 'I') r = __builtin_inf();
    else if (d->sig.text[0] == 'N' || d->sig.text[0] == '?') r = __builtin_nan("");
    else {
        char t[80];
        int k = 0;
        for (int i = 0; i < n; i++) if (d->sig.text[i] >= '0' && d->sig.text[i] <= '9') t[k++] = (char)d->sig.text[i];
        if (!k) t[k++] = '0';
        k += snprintf(t + k, sizeof t - (size_t)k, "e%d", (int)d->exp);
        t[k] = 0;
        r = strtod(t, 0);
    }
    return d->sgn ? -r : r;
}
ldbl_t dec2numl(const decimal *d) { return (ldbl_t)dec2num(d); }
float dec2f(const decimal *d) { return (float)dec2num(d); }
short dec2s(const decimal *d) {
    double v = rint_even(dec2num(d));
    if (v != v) return (short)0x8000;
    return v > 32767 ? 32767 : v < -32768 ? (short)-32768 : (short)v;
}
long dec2l(const decimal *d) {
    double v = rint_even(dec2num(d));
    if (v != v) return (long)0x8000000000000000ULL;
    return v >= 9.2233720368547758e18 ? 0x7fffffffffffffffL : v <= -9.2233720368547758e18 ? (long)0x8000000000000000ULL : (long)v;
}
/* número decimal em s a partir de s[*ix]; *ix vai para o fim do que foi lido; *vp = 1 se o prefixo é um número
 * válido que pode terminar ali */
void str2dec(const char *s, short *ix, decimal *d, short *vp) {
    if (!s || !ix || !d) return;
    int i = *ix, start = i;
    while (s[i] == ' ' || s[i] == '\t') i++;
    int neg = 0;
    if (s[i] == '+' || s[i] == '-') neg = s[i++] == '-';
    memset(d, 0, sizeof *d);
    d->sgn = (char)neg;
    if ((s[i] == 'I' || s[i] == 'i') && (s[i + 1] == 'N' || s[i + 1] == 'n') && (s[i + 2] == 'F' || s[i + 2] == 'f')) {
        d->sig.length = 1; d->sig.text[0] = 'I';
        *ix = (short)(i + 3);
        if (vp) *vp = 1;
        return;
    }
    if ((s[i] == 'N' || s[i] == 'n') && (s[i + 1] == 'A' || s[i + 1] == 'a') && (s[i + 2] == 'N' || s[i + 2] == 'n')) {
        i += 3;
        d->sig.length = 1; d->sig.text[0] = 'N';
        if (s[i] == '(') { int j = i + 1; while (s[j] >= '0' && s[j] <= '9') j++; if (s[j] == ')') i = j + 1; }
        *ix = (short)i;
        if (vp) *vp = 1;
        return;
    }
    char digs[SIGDIGLEN];
    int k = 0, exp = 0, seen = 0, lead = 1;
    while (s[i] >= '0' && s[i] <= '9') {
        seen = 1;
        if (lead && s[i] == '0') { i++; continue; }
        lead = 0;
        if (k < SIGDIGLEN) digs[k++] = s[i]; else exp++;
        i++;
    }
    if (s[i] == '.') {
        i++;
        while (s[i] >= '0' && s[i] <= '9') {
            seen = 1;
            if (lead && s[i] == '0') { exp--; i++; continue; }
            lead = 0;
            if (k < SIGDIGLEN) { digs[k++] = s[i]; exp--; }
            i++;
        }
    }
    if (!seen) { *ix = (short)start; if (vp) *vp = 0; d->sig.length = 1; d->sig.text[0] = 'N'; return; }
    int valid = 1;
    if (s[i] == 'e' || s[i] == 'E') {
        int j = i + 1, en = 0, eneg = 0, ed = 0;
        if (s[j] == '+' || s[j] == '-') eneg = s[j++] == '-';
        while (s[j] >= '0' && s[j] <= '9') { if (en < 100000) en = en * 10 + (s[j] - '0'); j++; ed = 1; }
        if (ed) { exp += eneg ? -en : en; i = j; } else { i = j; valid = 0; }   /* "1e" sozinho ainda não terminou */
    }
    if (!k) { d->sig.length = 1; d->sig.text[0] = '0'; d->exp = 0; }
    else dec_set(d, neg, digs, k, exp);
    *ix = (short)i;
    if (vp) *vp = (short)valid;
}
/* decimal -> texto (até DECSTROUTLEN = 80) no estilo do decform */
void dec2str(const decform *f, const decimal *d, char *s) {
    if (!s) return;
    if (!d) { s[0] = 0; return; }
    char *o = s;
    int n = d->sig.length > SIGDIGLEN ? SIGDIGLEN : d->sig.length;
    if (d->sgn) *o++ = '-';
    else if (f && f->style == 0) *o++ = ' ';
    if (n && d->sig.text[0] == 'I') { strcpy(o, "INF"); return; }
    if (n && (d->sig.text[0] == 'N' || d->sig.text[0] == '?')) { if (d->sig.text[0] == '?') strcpy(o, "?"); else strcpy(o, "NAN"); return; }
    char digs[SIGDIGLEN + 1];
    int k = 0;
    for (int i = 0; i < n; i++) if (d->sig.text[i] >= '0' && d->sig.text[i] <= '9') digs[k++] = (char)d->sig.text[i];
    if (!k) digs[k++] = '0';
    int zero = k == 1 && digs[0] == '0';
    int exp = zero ? 0 : d->exp;
    if (f && f->style == 1) {                                       /* FIXEDDECIMAL */
        int post = f->digits < 0 ? 0 : f->digits > 70 ? 70 : f->digits;
        int ipos = k + exp;                                         /* algarismos antes da vírgula */
        char *lim = s + 79;
        if (ipos <= 0) *o++ = '0';
        else for (int i = 0; i < ipos && o < lim; i++) *o++ = i < k ? digs[i] : '0';
        if (post > 0 && o < lim) {
            *o++ = '.';
            for (int j = 0; j < post && o < lim; j++) {
                int idx = ipos + j;
                *o++ = idx >= 0 && idx < k ? digs[idx] : '0';
            }
        }
        *o = 0;
        return;
    }
    int dg = f ? f->digits : k;                                     /* FLOATDECIMAL: d.ddde[+-]x */
    if (dg < 1) dg = 1;
    if (dg > SIGDIGLEN) dg = SIGDIGLEN;
    *o++ = digs[0];
    if (dg > 1) {
        *o++ = '.';
        for (int i = 1; i < dg; i++) *o++ = i < k ? digs[i] : '0';
    }
    int e10 = exp + k - 1;
    snprintf(o, 16, "e%c%d", e10 < 0 ? '-' : '+', e10 < 0 ? -e10 : e10);
}

/* ---- finanças e números aleatórios */
double compound(double rate, double periods) {
    if (rate == 0) return 1.0;
    return exp(periods * log1p(rate));
}
double annuity(double rate, double periods) {
    if (rate == 0) return periods;
    return -expm1(-periods * log1p(rate)) / rate;
}
/* gerador de Lehmer do SANE: x = 7^5 * x mod (2^31 - 1) */
double randomx(double *x) {
    if (!x) return 0;
    double v = *x;
    u64 s = v >= 1 && v < 2147483647.0 ? (u64)v : 1;
    s = s * 16807ULL % 2147483647ULL;
    *x = (double)s;
    return *x;
}
short relation(double x, double y) { return (x != x || y != y) ? 3 : x > y ? 0 : x < y ? 1 : 2; }
short relationl(ldbl_t x, ldbl_t y) { return (x != x || y != y) ? 3 : x > y ? 0 : x < y ? 1 : 2; }
