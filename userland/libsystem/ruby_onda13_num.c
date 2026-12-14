/*
 * mOS libSystem — Ruby.framework (onda 13): números. Integer (Fixnum + Bignum de dígitos de 32 bits, com divisão
 * de Knuth, potência, deslocamentos e operações de bit em complemento de dois), Float (flonum + heap, to_s com a
 * menor representação que volta ao mesmo double), Numeric, Rational, Complex, Math, Random (MT19937) e as
 * conversões rb_num2* / rb_*2inum / rb_integer_pack.
 */
#include "ruby_onda13.h"

VALUE rb_num_coerce_bit(VALUE x, VALUE y, ID func);
VALUE rb_cNumeric, rb_cInteger, rb_cFloat, rb_cRational, rb_cComplex, rb_mMath, rb_cRandom, rb_eMathDomainError;

/* ------------------------------------------------------------------ Float: flonum e heap */
static inline uint64_t rotl64(uint64_t x, int n) { return (x << n) | (x >> (64 - n)); }
static inline uint64_t rotr64(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }
VALUE rb_float_new_in_heap(double d) {
    VALUE o = rb13_newobj(rb_cFloat, T_FLOAT | FL_FREEZE);
    ((struct RFloat *)o)->v = d;
    return o;
}
VALUE rb_float_new(double d) {
    union { double d; uint64_t u; } t = {d};
    int bits = (int)((t.u >> 60) & 7);
    if (t.u != 0x3000000000000000ULL && !((bits - 3 + 1) & ~0x01)) return (VALUE)((rotl64(t.u, 3) & ~(uint64_t)1) | 2);
    if (t.u == 0) return (VALUE)0x8000000000000002ULL;
    return rb_float_new_in_heap(d);
}
double rb_float_value(VALUE v) {
    if (FLONUM_P(v)) {
        if (v == (VALUE)0x8000000000000002ULL) return 0.0;
        uint64_t b63 = (uint64_t)v >> 63;
        union { double d; uint64_t u; } t;
        t.u = (2 - b63) | ((uint64_t)v & ~(uint64_t)3);
        t.u = rotr64(t.u, 3);
        return t.d;
    }
    return ((struct RFloat *)v)->v;
}
#define RFLOAT_VALUE(v) rb_float_value(v)
static const double DINF = 1.0 / 0.0;

/* ------------------------------------------------------------------ Bignum */
static VALUE big_alloc(long len, int sign) {
    VALUE b = rb13_newobj(rb_cInteger, T_BIGNUM | FL_FREEZE);
    RBIGNUM(b)->len = len;
    RBIGNUM(b)->d = calloc((size_t)(len ? len : 1), 4);
    RBIGNUM(b)->sign = sign;
    return b;
}
VALUE rb_big_new(size_t len, int sign) { return big_alloc((long)len, sign); }
static void big_trim(VALUE b) {
    while (RBIGNUM(b)->len > 0 && RBIGNUM(b)->d[RBIGNUM(b)->len - 1] == 0) RBIGNUM(b)->len--;
}
void rb_big_resize(VALUE b, size_t len) {
    long old = RBIGNUM(b)->len;
    RBIGNUM(b)->d = realloc(RBIGNUM(b)->d, (len ? len : 1) * 4);
    for (long i = old; i < (long)len; i++) RBIGNUM(b)->d[i] = 0;
    RBIGNUM(b)->len = (long)len;
}
VALUE rb_big_clone(VALUE b) {
    VALUE n = big_alloc(RBIGNUM(b)->len, RBIGNUM(b)->sign);
    memcpy(RBIGNUM(n)->d, RBIGNUM(b)->d, (size_t)RBIGNUM(b)->len * 4);
    return n;
}
int rb_bigzero_p(VALUE b) {
    for (long i = 0; i < RBIGNUM(b)->len; i++) if (RBIGNUM(b)->d[i]) return 0;
    return 1;
}
VALUE rb_big_norm(VALUE b) {
    if (!BIGNUM_P(b)) return b;
    big_trim(b);
    long n = RBIGNUM(b)->len;
    if (n == 0) return INT2FIX(0);
    if (n <= 2) {
        uint64_t u = RBIGNUM(b)->d[0] | (n > 1 ? (uint64_t)RBIGNUM(b)->d[1] << 32 : 0);
        if (RBIGNUM(b)->sign && u <= (uint64_t)FIXNUM_MAX) return LONG2FIX((long)u);
        if (!RBIGNUM(b)->sign && u <= (uint64_t)FIXNUM_MAX + 1) return LONG2FIX(-(long)(u - 1) - 1);
    }
    return b;
}
static VALUE big_from_u64(uint64_t u, int sign) {
    VALUE b = big_alloc(2, sign);
    RBIGNUM(b)->d[0] = (uint32_t)u;
    RBIGNUM(b)->d[1] = (uint32_t)(u >> 32);
    big_trim(b);
    return b;
}
VALUE rb_int2big(intptr_t n) {
    return n < 0 ? big_from_u64((uint64_t)(-(n + 1)) + 1, 0) : big_from_u64((uint64_t)n, 1);
}
VALUE rb_uint2big(uintptr_t n) { return big_from_u64(n, 1); }
VALUE rb_int2inum(intptr_t n) { return FIXABLE(n) ? LONG2FIX(n) : rb_int2big(n); }
VALUE rb_uint2inum(uintptr_t n) { return n <= (uintptr_t)FIXNUM_MAX ? LONG2FIX((long)n) : rb_uint2big(n); }
VALUE rb_ll2inum(long long n) { return rb_int2inum((intptr_t)n); }
VALUE rb_ull2inum(unsigned long long n) { return rb_uint2inum((uintptr_t)n); }
static VALUE to_big(VALUE x) { return FIXNUM_P(x) ? rb_int2big(FIX2LONG(x)) : x; }
static int abs_cmp(VALUE a, VALUE b) {
    long la = RBIGNUM(a)->len, lb = RBIGNUM(b)->len;
    while (la > 0 && RBIGNUM(a)->d[la - 1] == 0) la--;
    while (lb > 0 && RBIGNUM(b)->d[lb - 1] == 0) lb--;
    if (la != lb) return la > lb ? 1 : -1;
    for (long i = la - 1; i >= 0; i--)
        if (RBIGNUM(a)->d[i] != RBIGNUM(b)->d[i]) return RBIGNUM(a)->d[i] > RBIGNUM(b)->d[i] ? 1 : -1;
    return 0;
}
static VALUE abs_add(VALUE a, VALUE b, int sign) {
    long la = RBIGNUM(a)->len, lb = RBIGNUM(b)->len, n = (la > lb ? la : lb) + 1;
    VALUE r = big_alloc(n, sign);
    uint64_t c = 0;
    for (long i = 0; i < n; i++) {
        c += (i < la ? RBIGNUM(a)->d[i] : 0) + (uint64_t)(i < lb ? RBIGNUM(b)->d[i] : 0);
        RBIGNUM(r)->d[i] = (uint32_t)c;
        c >>= 32;
    }
    big_trim(r);
    return r;
}
static VALUE abs_sub(VALUE a, VALUE b, int sign) {   /* |a| >= |b| */
    long la = RBIGNUM(a)->len, lb = RBIGNUM(b)->len;
    VALUE r = big_alloc(la, sign);
    int64_t br = 0;
    for (long i = 0; i < la; i++) {
        int64_t v = (int64_t)RBIGNUM(a)->d[i] - (i < lb ? RBIGNUM(b)->d[i] : 0) - br;
        br = v < 0;
        if (v < 0) v += (int64_t)1 << 32;
        RBIGNUM(r)->d[i] = (uint32_t)v;
    }
    big_trim(r);
    return r;
}
static VALUE big_add_sub(VALUE a, VALUE b, int negb) {
    a = to_big(a); b = to_big(b);
    int sa = RBIGNUM(a)->sign, sb = RBIGNUM(b)->sign ^ negb;
    if (sa == sb) return rb_big_norm(abs_add(a, b, sa));
    int c = abs_cmp(a, b);
    if (c == 0) return INT2FIX(0);
    return rb_big_norm(c > 0 ? abs_sub(a, b, sa) : abs_sub(b, a, sb));
}
static VALUE big_mul_raw(VALUE a, VALUE b) {
    long la = RBIGNUM(a)->len, lb = RBIGNUM(b)->len;
    VALUE r = big_alloc(la + lb, RBIGNUM(a)->sign == RBIGNUM(b)->sign);
    uint32_t *d = RBIGNUM(r)->d;
    for (long i = 0; i < la; i++) {
        uint64_t c = 0, x = RBIGNUM(a)->d[i];
        if (!x) continue;
        for (long j = 0; j < lb; j++) {
            c += x * RBIGNUM(b)->d[j] + d[i + j];
            d[i + j] = (uint32_t)c;
            c >>= 32;
        }
        for (long k = i + lb; c; k++) { c += d[k]; d[k] = (uint32_t)c; c >>= 32; }
    }
    big_trim(r);
    return r;
}
/* divisão de Knuth (algoritmo D): q e r em módulo */
static void big_divmod_abs(VALUE a, VALUE b, VALUE *qp, VALUE *rp) {
    long n = RBIGNUM(b)->len, m = RBIGNUM(a)->len - n;
    while (n > 0 && RBIGNUM(b)->d[n - 1] == 0) n--;
    if (n == 0) rb_num_zerodiv();
    if (abs_cmp(a, b) < 0) {
        if (qp) *qp = big_alloc(0, 1);
        if (rp) *rp = rb_big_clone(a);
        return;
    }
    m = RBIGNUM(a)->len - n;
    if (n == 1) {
        uint64_t rem = 0, dv = RBIGNUM(b)->d[0];
        VALUE q = big_alloc(RBIGNUM(a)->len, 1);
        for (long i = RBIGNUM(a)->len - 1; i >= 0; i--) {
            uint64_t cur = (rem << 32) | RBIGNUM(a)->d[i];
            RBIGNUM(q)->d[i] = (uint32_t)(cur / dv);
            rem = cur % dv;
        }
        big_trim(q);
        if (qp) *qp = q;
        if (rp) *rp = big_from_u64(rem, 1);
        return;
    }
    int s = __builtin_clz(RBIGNUM(b)->d[n - 1]);
    uint32_t *vn = calloc((size_t)n, 4), *un = calloc((size_t)(m + n + 1), 4);
    const uint32_t *v = RBIGNUM(b)->d, *u = RBIGNUM(a)->d;
    for (long i = n - 1; i > 0; i--) vn[i] = (v[i] << s) | (s ? (uint32_t)((uint64_t)v[i - 1] >> (32 - s)) : 0);
    vn[0] = v[0] << s;
    un[m + n] = s ? (uint32_t)((uint64_t)u[m + n - 1] >> (32 - s)) : 0;
    for (long i = m + n - 1; i > 0; i--) un[i] = (u[i] << s) | (s ? (uint32_t)((uint64_t)u[i - 1] >> (32 - s)) : 0);
    un[0] = u[0] << s;
    VALUE q = big_alloc(m + 1, 1);
    for (long j = m; j >= 0; j--) {
        uint64_t num = ((uint64_t)un[j + n] << 32) | un[j + n - 1];
        uint64_t qhat = num / vn[n - 1], rhat = num % vn[n - 1];
        while (qhat >= ((uint64_t)1 << 32) || qhat * vn[n - 2] > ((rhat << 32) | un[j + n - 2])) {
            qhat--;
            rhat += vn[n - 1];
            if (rhat >= ((uint64_t)1 << 32)) break;
        }
        int64_t t, k = 0;
        for (long i = 0; i < n; i++) {
            uint64_t p = qhat * vn[i];
            t = (int64_t)un[i + j] - k - (int64_t)(p & 0xffffffffu);
            un[i + j] = (uint32_t)t;
            k = (int64_t)(p >> 32) - (t >> 32);
        }
        t = (int64_t)un[j + n] - k;
        un[j + n] = (uint32_t)t;
        if (t < 0) {
            qhat--;
            uint64_t c = 0;
            for (long i = 0; i < n; i++) {
                c += (uint64_t)un[i + j] + vn[i];
                un[i + j] = (uint32_t)c;
                c >>= 32;
            }
            un[j + n] += (uint32_t)c;
        }
        RBIGNUM(q)->d[j] = (uint32_t)qhat;
    }
    big_trim(q);
    if (qp) *qp = q;
    if (rp) {
        VALUE r = big_alloc(n, 1);
        for (long i = 0; i < n; i++) RBIGNUM(r)->d[i] = (un[i] >> s) | (s ? (uint32_t)((uint64_t)un[i + 1] << (32 - s)) : 0);
        big_trim(r);
        *rp = r;
    }
    free(vn);
    free(un);
}
/* divisão com arredondamento para baixo (semântica do Ruby) */
static void int_divmod(VALUE x, VALUE y, VALUE *qp, VALUE *mp) {
    if (FIXNUM_P(x) && FIXNUM_P(y)) {
        long a = FIX2LONG(x), b = FIX2LONG(y);
        if (b == 0) rb_num_zerodiv();
        if (b == -1 && a == FIXNUM_MIN) { if (qp) *qp = rb_int2big(-(intptr_t)a); if (mp) *mp = INT2FIX(0); return; }
        long q = a / b, m = a % b;
        if (m != 0 && ((m < 0) != (b < 0))) { q--; m += b; }
        if (qp) *qp = LONG2NUM(q);
        if (mp) *mp = LONG2FIX(m);
        return;
    }
    VALUE a = to_big(x), b = to_big(y);
    if (rb_bigzero_p(b)) rb_num_zerodiv();
    VALUE q, r;
    big_divmod_abs(a, b, &q, &r);
    int sa = RBIGNUM(a)->sign, sb = RBIGNUM(b)->sign;
    RBIGNUM(q)->sign = sa == sb;
    RBIGNUM(r)->sign = sa;
    VALUE qn = rb_big_norm(q), rn = rb_big_norm(r);
    if (sa != sb && rn != INT2FIX(0)) {
        qn = rb13_int_minus(qn, INT2FIX(1));
        rn = rb13_int_plus(rn, y);
    }
    if (qp) *qp = qn;
    if (mp) *mp = rn;
}
VALUE rb13_int_plus(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) { long r = FIX2LONG(a) + FIX2LONG(b); return LONG2NUM(r); }
    return big_add_sub(a, b, 0);
}
VALUE rb13_int_minus(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) { long r = FIX2LONG(a) - FIX2LONG(b); return LONG2NUM(r); }
    return big_add_sub(a, b, 1);
}
VALUE rb13_int_mul(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) {
        long r;
        if (!__builtin_mul_overflow(FIX2LONG(a), FIX2LONG(b), &r)) return LONG2NUM(r);
    }
    return rb_big_norm(big_mul_raw(to_big(a), to_big(b)));
}
VALUE rb13_int_cmp(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) { long x = FIX2LONG(a), y = FIX2LONG(b); return INT2FIX(x < y ? -1 : x > y); }
    a = to_big(a); b = to_big(b);
    int sa = RBIGNUM(a)->sign, sb = RBIGNUM(b)->sign;
    if (rb_bigzero_p(a)) sa = 1;
    if (rb_bigzero_p(b)) sb = 1;
    if (sa != sb) return INT2FIX(sa ? 1 : -1);
    int c = abs_cmp(a, b);
    return INT2FIX(sa ? c : -c);
}
static int int_sign(VALUE x) {
    if (FIXNUM_P(x)) return FIX2LONG(x) < 0 ? -1 : FIX2LONG(x) > 0;
    return rb_bigzero_p(x) ? 0 : RBIGNUM(x)->sign ? 1 : -1;
}
static VALUE int_neg(VALUE x) { return rb13_int_minus(INT2FIX(0), x); }
static VALUE int_pow_int(VALUE x, unsigned long e) {
    VALUE r = INT2FIX(1), b = x;
    while (e) {
        if (e & 1) r = rb13_int_mul(r, b);
        e >>= 1;
        if (e) b = rb13_int_mul(b, b);
    }
    return r;
}
double rb_big2dbl(VALUE b) {
    double d = 0;
    for (long i = RBIGNUM(b)->len - 1; i >= 0; i--) d = d * 4294967296.0 + RBIGNUM(b)->d[i];
    if (d == DINF) rb_warning("Integer out of Float range");
    return RBIGNUM(b)->sign ? d : -d;
}
VALUE rb_dbl2big(double d) {
    if (d != d) rb_raise(rb_eFloatDomainError, "NaN");
    if (d == DINF || d == -DINF) rb_raise(rb_eFloatDomainError, d < 0 ? "-Infinity" : "Infinity");
    d = trunc(d);
    if (fabs(d) < 9.2e18) { long l = (long)d; return LONG2NUM(l); }
    int sign = d >= 0;
    d = fabs(d);
    int ex;
    frexp(d, &ex);
    long n = ex / 32 + 1;
    VALUE b = big_alloc(n, sign);
    for (long i = n - 1; i >= 0; i--) {
        double p = ldexp(1.0, (int)(32 * i));
        double q = floor(d / p);
        RBIGNUM(b)->d[i] = (uint32_t)q;
        d -= q * p;
    }
    return rb_big_norm(b);
}
long rb_big2long(VALUE b) {
    big_trim(b);
    if (RBIGNUM(b)->len > 2) rb_raise(rb_eRangeError, "bignum too big to convert into `long'");
    uint64_t u = RBIGNUM(b)->d[0] | (RBIGNUM(b)->len > 1 ? (uint64_t)RBIGNUM(b)->d[1] << 32 : 0);
    if (RBIGNUM(b)->sign) {
        if (u > 0x7fffffffffffffffULL) rb_raise(rb_eRangeError, "bignum too big to convert into `long'");
        return (long)u;
    }
    if (u > 0x8000000000000000ULL) rb_raise(rb_eRangeError, "bignum too big to convert into `long'");
    return (long)(0 - u);
}
unsigned long rb_big2ulong(VALUE b) {
    big_trim(b);
    if (RBIGNUM(b)->len > 2) rb_raise(rb_eRangeError, "bignum too big to convert into `unsigned long'");
    uint64_t u = RBIGNUM(b)->d[0] | (RBIGNUM(b)->len > 1 ? (uint64_t)RBIGNUM(b)->d[1] << 32 : 0);
    if (!RBIGNUM(b)->sign) {
        if (u > 0x8000000000000000ULL) rb_raise(rb_eRangeError, "bignum out of range of unsigned long");
        return (unsigned long)(0 - u);
    }
    return u;
}
long long rb_big2ll(VALUE b) { return rb_big2long(b); }
unsigned long long rb_big2ull(VALUE b) { return rb_big2ulong(b); }
VALUE rb13_int_to_s(VALUE v, int base) {
    if (base < 2 || base > 36) rb_raise(rb_eArgError, "invalid radix %d", base);
    static const char dg[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    if (FIXNUM_P(v)) {
        char buf[80], *p = buf + sizeof buf;
        long l = FIX2LONG(v);
        unsigned long u = l < 0 ? (unsigned long)(-(l + 1)) + 1 : (unsigned long)l;
        *--p = 0;
        do { *--p = dg[u % (unsigned)base]; u /= (unsigned)base; } while (u);
        if (l < 0) *--p = '-';
        return rb_usascii_str_new(p, (long)(buf + sizeof buf - 1 - p));
    }
    VALUE t = rb_big_clone(v);
    RBIGNUM(t)->sign = 1;
    long cap = RBIGNUM(t)->len * 33 + 4;
    char *buf = malloc((size_t)cap), *p = buf + cap;
    /* divide por base^k cabendo em 32 bits */
    uint32_t chunk = (uint32_t)base;
    int per = 1;
    while ((uint64_t)chunk * (unsigned)base <= 0xffffffffu) { chunk *= (uint32_t)base; per++; }
    while (RBIGNUM(t)->len > 0) {
        uint64_t rem = 0;
        for (long i = RBIGNUM(t)->len - 1; i >= 0; i--) {
            uint64_t cur = (rem << 32) | RBIGNUM(t)->d[i];
            RBIGNUM(t)->d[i] = (uint32_t)(cur / chunk);
            rem = cur % chunk;
        }
        big_trim(t);
        for (int k = 0; k < per; k++) {
            *--p = dg[rem % (unsigned)base];
            rem /= (unsigned)base;
            if (RBIGNUM(t)->len == 0 && rem == 0) break;
        }
    }
    while (*p == '0' && p < buf + cap - 1) p++;
    if (!RBIGNUM(v)->sign) *--p = '-';
    VALUE s = rb_usascii_str_new(p, (long)(buf + cap - p));
    free(buf);
    return s;
}
VALUE rb_big2str(VALUE b, int base) { return rb13_int_to_s(b, base); }
VALUE rb_fix2str(VALUE f, int base) { return rb13_int_to_s(f, base); }
VALUE rb_cstr_to_inum(const char *s, int base, int badcheck) {
    const char *p = s;
    while (*p == ' ' || (*p >= '\t' && *p <= '\r')) p++;
    int neg = 0;
    if (*p == '+' || *p == '-') neg = *p++ == '-';
    if (base <= 0 || base == 16 || base == 8 || base == 2 || base == 10) {
        int b = base < 0 ? -base : base;
        if (p[0] == '0' && (p[1] | 32) == 'x' && (b == 0 || b == 16)) { base = 16; p += 2; }
        else if (p[0] == '0' && (p[1] | 32) == 'b' && (b == 0 || b == 2)) { base = 2; p += 2; }
        else if (p[0] == '0' && (p[1] | 32) == 'o' && (b == 0 || b == 8)) { base = 8; p += 2; }
        else if (p[0] == '0' && (p[1] | 32) == 'd' && (b == 0 || b == 10)) { base = 10; p += 2; }
        else if (b == 0 && p[0] == '0' && p[1]) { base = 8; }
        else if (b <= 1) base = 10;
        else base = b;
    }
    if (base < 2 || base > 36) rb_raise(rb_eArgError, "invalid radix %d", base);
    VALUE r = INT2FIX(0);
    int any = 0, us = 0;
    long acc = 0;
    int accn = 0;
    VALUE bigb = Qnil;
    for (; *p; p++) {
        int c = (unsigned char)*p, d;
        if (c == '_') {
            if (us || !any) { if (badcheck) goto bad; break; }
            us = 1;
            continue;
        }
        if (c >= '0' && c <= '9') d = c - '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'z') d = (c | 32) - 'a' + 10;
        else break;
        if (d >= base) break;
        us = 0;
        any = 1;
        acc = acc * base + d;
        accn++;
        if (accn == 9) {
            if (NIL_P(bigb)) bigb = LONG2FIX((long)pow(base, 9));
            r = rb13_int_plus(rb13_int_mul(r, bigb), LONG2FIX(acc));
            acc = 0;
            accn = 0;
        }
    }
    if (accn) {
        long m = 1;
        for (int i = 0; i < accn; i++) m *= base;
        r = rb13_int_plus(rb13_int_mul(r, LONG2FIX(m)), LONG2FIX(acc));
    }
    if (badcheck) {
        if (!any || us) goto bad;
        while (*p == ' ' || (*p >= '\t' && *p <= '\r')) p++;
        if (*p) goto bad;
    }
    return neg ? int_neg(r) : r;
bad:
    rb_raise(rb_eArgError, "invalid value for Integer(): %s", RSTRING_PTR(rb_str_inspect(rb_str_new_cstr(s))));
}
VALUE rb_cstr2inum(const char *s, int base) { return rb_cstr_to_inum(s, base, base == 0); }
VALUE rb_str_to_inum(VALUE s, int base, int badcheck) {
    s = rb_str_to_str(s);
    if (badcheck && memchr(RSTRING_PTR(s), 0, (size_t)RSTRING_LEN(s)))
        rb_raise(rb_eArgError, "string contains null byte");
    rb13_str_cstr(s);
    return rb_cstr_to_inum(RSTRING_PTR(s), base, badcheck);
}
VALUE rb_str2inum(VALUE s, int base) { return rb_str_to_inum(s, base, base == 0); }
VALUE rb_big_plus(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_plus(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_big2dbl(a) + RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '+');
}
VALUE rb_big_minus(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_minus(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_big2dbl(a) - RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '-');
}
VALUE rb_big_mul(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_mul(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_big2dbl(a) * RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '*');
}
VALUE rb_big_div(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE q; int_divmod(a, b, &q, NULL); return q; }
    if (FLOAT_P(b)) return DBL2NUM(rb_big2dbl(a) / RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '/');
}
VALUE rb_big_idiv(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return rb_dbl2big(floor(rb_big2dbl(a) / RFLOAT_VALUE(b)));
    return rb_big_div(a, b);
}
VALUE rb_big_modulo(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE m; int_divmod(a, b, NULL, &m); return m; }
    return rb_num_coerce_bin(a, b, '%');
}
VALUE rb_big_divmod(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE q, m; int_divmod(a, b, &q, &m); return rb_assoc_new(q, m); }
    return rb_num_coerce_bin(a, b, rb13_id_divmod);
}
VALUE rb_big_pow(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return DBL2NUM(pow(rb_big2dbl(a), RFLOAT_VALUE(b)));
    if (FIXNUM_P(b)) {
        long e = FIX2LONG(b);
        if (e < 0) return rb_funcall(rb_rational_raw(a, INT2FIX(1)), rb13_id_pow, 1, b);
        return int_pow_int(a, (unsigned long)e);
    }
    if (BIGNUM_P(b)) {
        rb_warn("in a**b, b may be too big");
        return DBL2NUM(pow(rb_big2dbl(a), rb_big2dbl(b)));
    }
    return rb_num_coerce_bin(a, b, rb13_id_pow);
}
VALUE rb_big_cmp(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_cmp(a, b);
    if (FLOAT_P(b)) {
        double x = rb_big2dbl(a), y = RFLOAT_VALUE(b);
        if (y != y) return Qnil;
        return INT2FIX(x < y ? -1 : x > y);
    }
    return rb_num_coerce_cmp(a, b, rb13_id_cmp);
}
VALUE rb_big_eq(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return RB_BOOL(rb13_int_cmp(a, b) == INT2FIX(0));
    if (FLOAT_P(b)) return RB_BOOL(rb_big2dbl(a) == RFLOAT_VALUE(b));
    return rb_equal(b, a);
}
VALUE rb_big_eql(VALUE a, VALUE b) { return RB_BOOL(BIGNUM_P(b) && rb13_int_cmp(a, b) == INT2FIX(0)); }
int rb_big_sign(VALUE b) { return RBIGNUM(b)->sign; }
/* complemento de dois sobre n dígitos */
static VALUE to_twos(VALUE x, long n) {
    VALUE b = rb_big_clone(to_big(x));
    rb_big_resize(b, (size_t)n);
    if (!RBIGNUM(b)->sign) {
        uint64_t c = 1;
        for (long i = 0; i < n; i++) { c += (uint32_t)~RBIGNUM(b)->d[i]; RBIGNUM(b)->d[i] = (uint32_t)c; c >>= 32; }
    }
    return b;
}
static VALUE from_twos(VALUE b, long n, int neg) {
    RBIGNUM(b)->sign = !neg;
    if (neg) {
        uint64_t c = 1;
        for (long i = 0; i < n; i++) { c += (uint32_t)~RBIGNUM(b)->d[i]; RBIGNUM(b)->d[i] = (uint32_t)c; c >>= 32; }
    }
    RBIGNUM(b)->len = n;
    return rb_big_norm(b);
}
void rb_big_2comp(VALUE b) {
    long n = RBIGNUM(b)->len;
    uint64_t c = 1;
    for (long i = 0; i < n; i++) { c += (uint32_t)~RBIGNUM(b)->d[i]; RBIGNUM(b)->d[i] = (uint32_t)c; c >>= 32; }
}
static VALUE big_bitop(VALUE a, VALUE b, int op) {
    long n = 1;
    VALUE A = to_big(a), B = to_big(b);
    n = (RBIGNUM(A)->len > RBIGNUM(B)->len ? RBIGNUM(A)->len : RBIGNUM(B)->len) + 1;
    int na = !RBIGNUM(A)->sign && !rb_bigzero_p(A), nb = !RBIGNUM(B)->sign && !rb_bigzero_p(B);
    VALUE x = to_twos(A, n), y = to_twos(B, n);
    int neg;
    for (long i = 0; i < n; i++) {
        uint32_t p = RBIGNUM(x)->d[i], q = RBIGNUM(y)->d[i];
        RBIGNUM(x)->d[i] = op == '&' ? (p & q) : op == '|' ? (p | q) : (p ^ q);
    }
    neg = op == '&' ? (na && nb) : op == '|' ? (na || nb) : (na != nb);
    return from_twos(x, n, neg);
}
VALUE rb_big_and(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) return LONG2FIX(FIX2LONG(a) & FIX2LONG(b));
    if (!INTEGER_P(b)) return rb_num_coerce_bit(a, b, '&');
    return big_bitop(a, b, '&');
}
VALUE rb_big_or(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) return LONG2FIX(FIX2LONG(a) | FIX2LONG(b));
    if (!INTEGER_P(b)) return rb_num_coerce_bit(a, b, '|');
    return big_bitop(a, b, '|');
}
VALUE rb_big_xor(VALUE a, VALUE b) {
    if (FIXNUM_P(a) && FIXNUM_P(b)) return LONG2FIX(FIX2LONG(a) ^ FIX2LONG(b));
    if (!INTEGER_P(b)) return rb_num_coerce_bit(a, b, '^');
    return big_bitop(a, b, '^');
}
static VALUE int_lshift_n(VALUE x, long s) {
    if (s < 0) {
        long r = -s;
        if (FIXNUM_P(x)) { long v = FIX2LONG(x); return LONG2FIX(r >= 63 ? (v < 0 ? -1 : 0) : v >> r); }
        VALUE q;
        int_divmod(x, int_pow_int(INT2FIX(2), (unsigned long)r), &q, NULL);
        return q;
    }
    if (FIXNUM_P(x) && s < 62) {
        long v = FIX2LONG(x);
        if (v == 0) return x;
        if ((v < 0 ? -v : v) < (1L << (61 - s))) return LONG2NUM(v << s);
    }
    VALUE b = to_big(x);
    long words = s / 32, bits = s % 32, n = RBIGNUM(b)->len;
    VALUE r = big_alloc(n + words + 1, RBIGNUM(b)->sign);
    for (long i = 0; i < n; i++) {
        uint64_t v = (uint64_t)RBIGNUM(b)->d[i] << bits;
        RBIGNUM(r)->d[i + words] |= (uint32_t)v;
        RBIGNUM(r)->d[i + words + 1] |= (uint32_t)(v >> 32);
    }
    return rb_big_norm(r);
}
VALUE rb_big_lshift(VALUE x, VALUE y) { return int_lshift_n(x, NUM2LONG(y)); }
VALUE rb_big_rshift(VALUE x, VALUE y) { return int_lshift_n(x, -NUM2LONG(y)); }

/* empacotar/desempacotar (rb_integer_pack) */
#define INTEGER_PACK_MSWORD_FIRST 0x01
#define INTEGER_PACK_LSWORD_FIRST 0x02
#define INTEGER_PACK_MSBYTE_FIRST 0x10
#define INTEGER_PACK_LSBYTE_FIRST 0x20
#define INTEGER_PACK_NATIVE 0x40
#define INTEGER_PACK_2COMP 0x80
#define INTEGER_PACK_NEGATIVE 0x200
static int byte_of(VALUE absb, size_t i) {
    size_t w = i / 4;
    if ((long)w >= RBIGNUM(absb)->len) return 0;
    return (RBIGNUM(absb)->d[w] >> (8 * (i % 4))) & 0xff;
}
int rb_integer_pack(VALUE val, void *words, size_t numwords, size_t wordsize, size_t nails, int flags) {
    if (nails) rb_raise(rb_eArgError, "nails not supported");
    val = rb_to_int(val);
    int sign = int_sign(val);
    size_t total = numwords * wordsize;
    VALUE b = rb_big_clone(to_big(val));
    RBIGNUM(b)->sign = 1;
    int twos = flags & INTEGER_PACK_2COMP;
    unsigned char *tmp = calloc(total ? total : 1, 1);
    for (size_t i = 0; i < total; i++) tmp[i] = (unsigned char)byte_of(b, i);
    int overflow = 0;
    for (size_t i = total; i < (size_t)RBIGNUM(b)->len * 4; i++) if (byte_of(b, i)) overflow = 1;
    if (twos && sign < 0) {
        unsigned c = 1;
        for (size_t i = 0; i < total; i++) { c += (unsigned char)~tmp[i]; tmp[i] = (unsigned char)c; c >>= 8; }
    }
    int msword = flags & INTEGER_PACK_MSWORD_FIRST, msbyte = flags & INTEGER_PACK_MSBYTE_FIRST;
    if (flags & INTEGER_PACK_NATIVE) msbyte = 0;
    unsigned char *out = words;
    for (size_t w = 0; w < numwords; w++) {
        size_t sw = msword ? numwords - 1 - w : w;
        for (size_t k = 0; k < wordsize; k++) {
            size_t sb = msbyte ? wordsize - 1 - k : k;
            out[w * wordsize + k] = tmp[sw * wordsize + sb];
        }
    }
    free(tmp);
    if (overflow) return sign < 0 ? -2 : 2;
    return sign;
}
VALUE rb_integer_unpack(const void *words, size_t numwords, size_t wordsize, size_t nails, int flags) {
    if (nails) rb_raise(rb_eArgError, "nails not supported");
    size_t total = numwords * wordsize;
    unsigned char *tmp = calloc(total ? total : 1, 1);
    const unsigned char *in = words;
    int msword = flags & INTEGER_PACK_MSWORD_FIRST, msbyte = flags & INTEGER_PACK_MSBYTE_FIRST;
    if (flags & INTEGER_PACK_NATIVE) msbyte = 0;
    for (size_t w = 0; w < numwords; w++) {
        size_t sw = msword ? numwords - 1 - w : w;
        for (size_t k = 0; k < wordsize; k++) {
            size_t sb = msbyte ? wordsize - 1 - k : k;
            tmp[sw * wordsize + sb] = in[w * wordsize + k];
        }
    }
    int neg = 0;
    if ((flags & INTEGER_PACK_2COMP) && total && (tmp[total - 1] & 0x80)) {
        neg = 1;
        unsigned c = 1;
        for (size_t i = 0; i < total; i++) { c += (unsigned char)~tmp[i]; tmp[i] = (unsigned char)c; c >>= 8; }
    }
    if (flags & INTEGER_PACK_NEGATIVE) neg = !neg ? 1 : 0;
    VALUE b = big_alloc((long)(total + 3) / 4, !neg);
    for (size_t i = 0; i < total; i++) RBIGNUM(b)->d[i / 4] |= (uint32_t)tmp[i] << (8 * (i % 4));
    free(tmp);
    if ((flags & INTEGER_PACK_2COMP) && neg && rb_bigzero_p(b) && total) {
        /* -2**(8*total) */
        return int_neg(int_lshift_n(INT2FIX(1), (long)(8 * total)));
    }
    return rb_big_norm(b);
}
size_t rb_absint_size(VALUE val, int *nlz_bits_ret) {
    VALUE b = to_big(val);
    long n = RBIGNUM(b)->len;
    while (n > 0 && RBIGNUM(b)->d[n - 1] == 0) n--;
    if (n == 0) { if (nlz_bits_ret) *nlz_bits_ret = 0; return 0; }
    uint32_t top = RBIGNUM(b)->d[n - 1];
    int nlz = __builtin_clz(top);
    size_t bytes = (size_t)(n - 1) * 4 + (size_t)(32 - nlz + 7) / 8;
    if (nlz_bits_ret) *nlz_bits_ret = (int)(bytes * 8 - ((size_t)(n - 1) * 32 + (size_t)(32 - nlz)));
    return bytes;
}
size_t rb_absint_numwords(VALUE val, size_t word_numbits, size_t *nlz_bits_ret) {
    int nlz;
    size_t bytes = rb_absint_size(val, &nlz);
    size_t bits = bytes * 8 - (size_t)nlz;
    size_t words = (bits + word_numbits - 1) / word_numbits;
    if (nlz_bits_ret) *nlz_bits_ret = words * word_numbits - bits;
    return words;
}
int rb_absint_singlebit_p(VALUE val) {
    VALUE b = to_big(val);
    int ones = 0;
    for (long i = 0; i < RBIGNUM(b)->len; i++) ones += __builtin_popcount(RBIGNUM(b)->d[i]);
    return ones == 1;
}
VALUE rb_big_pack(VALUE val, unsigned long *buf, long num_longs) {
    rb_integer_pack(val, buf, (size_t)num_longs, sizeof(long), 0, INTEGER_PACK_LSWORD_FIRST | INTEGER_PACK_NATIVE | INTEGER_PACK_2COMP);
    return val;
}
VALUE rb_big_unpack(unsigned long *buf, long num_longs) {
    return rb_integer_unpack(buf, (size_t)num_longs, sizeof(long), 0, INTEGER_PACK_LSWORD_FIRST | INTEGER_PACK_NATIVE | INTEGER_PACK_2COMP);
}

/* ------------------------------------------------------------------ conversões para C */
void rb_num_zerodiv(void) { rb_raise(rb_eZeroDivError, "divided by 0"); }
double rb_num2dbl(VALUE v) {
    if (FLOAT_P(v)) return RFLOAT_VALUE(v);
    if (FIXNUM_P(v)) return (double)FIX2LONG(v);
    if (BIGNUM_P(v)) return rb_big2dbl(v);
    if (STRING_P(v)) rb_raise(rb_eTypeError, "no implicit conversion to float from string");
    if (NIL_P(v)) rb_raise(rb_eTypeError, "no implicit conversion to float from nil");
    if (v == Qtrue || v == Qfalse) rb_raise(rb_eTypeError, "no implicit conversion to float from %s", v == Qtrue ? "true" : "false");
    return RFLOAT_VALUE(rb_to_float(v));
}
long rb_num2long(VALUE v) {
    if (FIXNUM_P(v)) return FIX2LONG(v);
    if (NIL_P(v)) rb_raise(rb_eTypeError, "no implicit conversion from nil to integer");
    if (FLOAT_P(v)) {
        double d = RFLOAT_VALUE(v);
        if (d < 9223372036854775808.0 && d >= -9223372036854775808.0) return (long)d;
        rb_raise(rb_eRangeError, "float %s out of range of integer", RSTRING_PTR(rb13_flo_to_s(d)));
    }
    if (BIGNUM_P(v)) return rb_big2long(v);
    return rb_num2long(rb_to_int(v));
}
unsigned long rb_num2ulong(VALUE v) {
    if (FIXNUM_P(v)) return (unsigned long)FIX2LONG(v);
    if (NIL_P(v)) rb_raise(rb_eTypeError, "no implicit conversion from nil to integer");
    if (FLOAT_P(v)) {
        double d = RFLOAT_VALUE(v);
        if (d < 18446744073709551616.0 && d > -9223372036854775809.0) return d < 0 ? (unsigned long)(long)d : (unsigned long)d;
        rb_raise(rb_eRangeError, "float %s out of range of integer", RSTRING_PTR(rb13_flo_to_s(d)));
    }
    if (BIGNUM_P(v)) return rb_big2ulong(v);
    return rb_num2ulong(rb_to_int(v));
}
long long rb_num2ll(VALUE v) { return rb_num2long(v); }
unsigned long long rb_num2ull(VALUE v) { return rb_num2ulong(v); }
static void check_int(long n) {
    if (n < -2147483648L || n > 2147483647L)
        rb_raise(rb_eRangeError, "integer %ld too %s to convert to `int'", n, n < 0 ? "small" : "big");
}
static void check_uint(long n, VALUE v) {
    if (n < -2147483648L || (n > 0xffffffffL)) {
        (void)v;
        rb_raise(rb_eRangeError, "integer %ld too %s to convert to `unsigned int'", n, n < 0 ? "small" : "big");
    }
}
long rb_num2int(VALUE v) { long n = rb_num2long(v); check_int(n); return n; }
long rb_fix2int(VALUE v) { long n = FIXNUM_P(v) ? FIX2LONG(v) : rb_num2long(v); check_int(n); return n; }
unsigned long rb_num2uint(VALUE v) { long n = rb_num2long(v); check_uint(n, v); return (unsigned long)n; }
unsigned long rb_fix2uint(VALUE v) { long n = FIXNUM_P(v) ? FIX2LONG(v) : rb_num2long(v); check_uint(n, v); return (unsigned long)n; }
short rb_num2short(VALUE v) {
    long n = rb_num2long(v);
    if (n < -32768 || n > 32767) rb_raise(rb_eRangeError, "integer %ld too %s to convert to `short'", n, n < 0 ? "small" : "big");
    return (short)n;
}
short rb_fix2short(VALUE v) { return rb_num2short(v); }
unsigned short rb_num2ushort(VALUE v) {
    long n = rb_num2long(v);
    if (n < -32768 || n > 65535) rb_raise(rb_eRangeError, "integer %ld too %s to convert to `unsigned short'", n, n < 0 ? "small" : "big");
    return (unsigned short)n;
}
unsigned short rb_fix2ushort(VALUE v) { return rb_num2ushort(v); }
VALUE rb_num2fix(VALUE v) {
    long n = rb_num2long(v);
    if (!FIXABLE(n)) rb_raise(rb_eRangeError, "integer %ld out of range of fixnum", n);
    return LONG2FIX(n);
}

/* ------------------------------------------------------------------ coerção */
static VALUE do_coerce(VALUE *x, VALUE *y, int err) {
    VALUE a = rb_check_funcall(*y, rb13_id_coerce, 1, x);
    if (a == Qundef) {
        if (err) {
            if (SPECIAL_CONST_P(*y) || FLOAT_P(*y)) rb_raise(rb_eTypeError, "%s can't be coerced into %s", RSTRING_PTR(rb_inspect(*y)), rb_obj_classname(*x));
            rb_raise(rb_eTypeError, "%s can't be coerced into %s", rb_obj_classname(*y), rb_obj_classname(*x));
        }
        return Qfalse;
    }
    if (!ARRAY_P(a) || RARRAY_LEN(a) != 2) {
        if (err) rb_raise(rb_eTypeError, "coerce must return [x, y]");
        return Qfalse;
    }
    *x = RARRAY_AREF(a, 0);
    *y = RARRAY_AREF(a, 1);
    return Qtrue;
}
VALUE rb_num_coerce_bin(VALUE x, VALUE y, ID func) {
    do_coerce(&x, &y, 1);
    return rb_funcall(x, func, 1, y);
}
VALUE rb_num_coerce_cmp(VALUE x, VALUE y, ID func) {
    if (!RTEST(do_coerce(&x, &y, 0))) return Qnil;
    return rb_funcall(x, func, 1, y);
}
VALUE rb_num_coerce_relop(VALUE x, VALUE y, ID func) {
    VALUE x0 = x, y0 = y;
    if (!RTEST(do_coerce(&x, &y, 0))) rb_cmperr(x0, y0);
    VALUE r = rb_funcall(x, func, 1, y);
    if (NIL_P(r)) rb_cmperr(x0, y0);
    return r;
}
VALUE rb_num_coerce_bit(VALUE x, VALUE y, ID func) {
    VALUE a[2] = {x, y};
    do_coerce(&a[0], &a[1], 1);
    if (!INTEGER_P(a[0]) && !RTEST(rb_obj_is_kind_of(a[0], rb_cInteger))) rb_raise(rb_eTypeError, "%s can't be coerced into Integer", rb_obj_classname(y));
    return rb_funcall(a[0], func, 1, a[1]);
}

/* ------------------------------------------------------------------ Float#to_s */
VALUE rb13_flo_to_s(double d) {
    if (d != d) return RB13_STR("NaN");
    if (d == DINF) return RB13_STR("Infinity");
    if (d == -DINF) return RB13_STR("-Infinity");
    if (d == 0) return (1.0 / d < 0) ? RB13_STR("-0.0") : RB13_STR("0.0");
    char buf[64], digits[32];
    int prec;
    for (prec = 1; prec <= 17; prec++) {
        snprintf(buf, sizeof buf, "%.*e", prec - 1, d);
        if (strtod(buf, NULL) == d) break;
    }
    /* buf: [-]d.ddde[+-]XX */
    const char *p = buf;
    int neg = *p == '-';
    if (neg) p++;
    int nd = 0;
    for (; *p && *p != 'e'; p++) if (*p != '.') digits[nd++] = *p;
    while (nd > 1 && digits[nd - 1] == '0') nd--;
    int ex = 0;
    if (*p == 'e') ex = (int)strtod(p + 1, NULL);
    int decpt = ex + 1;
    char out[64];
    int o = 0;
    if (neg) out[o++] = '-';
    if (decpt > 0 && decpt <= 16) {
        for (int i = 0; i < decpt; i++) out[o++] = i < nd ? digits[i] : '0';
        out[o++] = '.';
        if (decpt >= nd) out[o++] = '0';
        else for (int i = decpt; i < nd; i++) out[o++] = digits[i];
    } else if (decpt <= 0 && decpt > -4) {
        out[o++] = '0';
        out[o++] = '.';
        for (int i = 0; i < -decpt; i++) out[o++] = '0';
        for (int i = 0; i < nd; i++) out[o++] = digits[i];
    } else {
        out[o++] = digits[0];
        out[o++] = '.';
        if (nd == 1) out[o++] = '0';
        else for (int i = 1; i < nd; i++) out[o++] = digits[i];
        o += snprintf(out + o, sizeof out - (size_t)o, "e%+03d", decpt - 1);
    }
    return rb_usascii_str_new(out, o);
}

/* ------------------------------------------------------------------ Integer */
static VALUE int_plus(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_plus(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) + RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '+');
}
static VALUE int_minus(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_minus(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) - RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '-');
}
static VALUE int_mul(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_mul(a, b);
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) * RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '*');
}
static VALUE int_div(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE q; int_divmod(a, b, &q, NULL); return q; }
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) / RFLOAT_VALUE(b));
    return rb_num_coerce_bin(a, b, '/');
}
static double flo_mod(double x, double y) {
    double m = fmod(x, y);
    if (y * m < 0) m += y;
    return m;
}
static VALUE int_mod(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE m; int_divmod(a, b, NULL, &m); return m; }
    if (FLOAT_P(b)) return DBL2NUM(flo_mod(rb_num2dbl(a), RFLOAT_VALUE(b)));
    return rb_num_coerce_bin(a, b, '%');
}
static VALUE int_divmod_m(VALUE a, VALUE b) {
    if (INTEGER_P(b)) { VALUE q, m; int_divmod(a, b, &q, &m); return rb_assoc_new(q, m); }
    if (FLOAT_P(b)) {
        double x = rb_num2dbl(a), y = RFLOAT_VALUE(b);
        if (y == 0) rb_num_zerodiv();
        double m = flo_mod(x, y), q = floor((x - m) / y + 0.5);
        return rb_assoc_new(rb_dbl2big(q), DBL2NUM(m));
    }
    return rb_num_coerce_bin(a, b, rb13_id_divmod);
}
static VALUE int_remainder(VALUE a, VALUE b) {
    if (INTEGER_P(b)) {
        VALUE m = int_mod(a, b);
        if (m != INT2FIX(0) && int_sign(m) != int_sign(a)) m = rb13_int_minus(m, b);
        return m;
    }
    return rb_funcall(DBL2NUM(rb_num2dbl(a)), rb_intern("remainder"), 1, b);
}
static VALUE int_pow(VALUE a, VALUE b) {
    if (FIXNUM_P(b)) {
        long e = FIX2LONG(b);
        if (e < 0) {
            if (a == INT2FIX(0)) rb_num_zerodiv();
            if (a == INT2FIX(1)) return a;
            if (a == INT2FIX(-1)) return (e & 1) ? a : INT2FIX(1);
            return rb_funcall(rb_rational_raw(a, INT2FIX(1)), rb13_id_pow, 1, b);
        }
        return int_pow_int(a, (unsigned long)e);
    }
    if (BIGNUM_P(b)) {
        if (a == INT2FIX(1)) return a;
        if (a == INT2FIX(0)) return int_sign(b) < 0 ? (rb_num_zerodiv(), Qnil) : a;
        if (a == INT2FIX(-1)) return rb_funcall(b, rb_intern("even?"), 0) == Qtrue ? INT2FIX(1) : a;
        rb_warn("in a**b, b may be too big");
        return DBL2NUM(pow(rb_num2dbl(a), rb_big2dbl(b)));
    }
    if (FLOAT_P(b)) {
        double x = rb_num2dbl(a), y = RFLOAT_VALUE(b);
        if (x < 0 && y != floor(y)) return rb_funcall(rb_complex_raw(a, INT2FIX(0)), rb13_id_pow, 1, b);
        return DBL2NUM(pow(x, y));
    }
    return rb_num_coerce_bin(a, b, rb13_id_pow);
}
static VALUE int_powm(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 1, 2);
    if (argc == 1) return int_pow(a, argv[0]);
    VALUE e = argv[0], m = argv[1];
    if (!INTEGER_P(e) || !INTEGER_P(m)) rb_raise(rb_eTypeError, "Integer#pow() 2nd argument not allowed unless all arguments are integers");
    if (int_sign(e) < 0) rb_raise(rb_eRangeError, "Integer#pow() 1st argument cannot be negative when 2nd argument specified");
    VALUE r = INT2FIX(1), b = int_mod(a, m);
    while (int_sign(e) > 0) {
        if (RTEST(rb_big_and(e, INT2FIX(1))) && rb_big_and(e, INT2FIX(1)) != INT2FIX(0)) r = int_mod(rb13_int_mul(r, b), m);
        e = int_lshift_n(e, -1);
        if (int_sign(e) > 0) b = int_mod(rb13_int_mul(b, b), m);
    }
    return r;
}
static VALUE int_cmp_m(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb13_int_cmp(a, b);
    if (FLOAT_P(b)) {
        double y = RFLOAT_VALUE(b);
        if (y != y) return Qnil;
        if (FIXNUM_P(a) && fabs(y) < 9e15) { double x = (double)FIX2LONG(a); return INT2FIX(x < y ? -1 : x > y); }
        if (y == DINF) return INT2FIX(-1);
        if (y == -DINF) return INT2FIX(1);
        VALUE yi = rb_dbl2big(y);
        VALUE c = rb13_int_cmp(a, yi);
        if (c != INT2FIX(0)) return c;
        double fr = y - trunc(y);
        return INT2FIX(fr > 0 ? -1 : fr < 0 ? 1 : 0);
    }
    return rb_num_coerce_cmp(a, b, rb13_id_cmp);
}
static int int_cmp_rel(VALUE a, VALUE b, ID op) {
    VALUE c;
    if (INTEGER_P(b) || FLOAT_P(b)) {
        c = int_cmp_m(a, b);
        if (NIL_P(c)) return -2;
        return (int)FIX2LONG(c);
    }
    return RTEST(rb_num_coerce_relop(a, b, op)) ? 99 : 98;
}
static VALUE int_gt(VALUE a, VALUE b) { int c = int_cmp_rel(a, b, '>'); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == 1); }
static VALUE int_ge(VALUE a, VALUE b) { int c = int_cmp_rel(a, b, rb13_id_ge); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == 1 || c == 0); }
static VALUE int_lt(VALUE a, VALUE b) { int c = int_cmp_rel(a, b, '<'); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == -1); }
static VALUE int_le(VALUE a, VALUE b) { int c = int_cmp_rel(a, b, rb13_id_le); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == -1 || c == 0); }
static VALUE int_eq(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return RB_BOOL(rb13_int_cmp(a, b) == INT2FIX(0));
    if (FLOAT_P(b)) return RB_BOOL(int_cmp_m(a, b) == INT2FIX(0));
    return rb_equal(b, a);
}
static VALUE int_eql(VALUE a, VALUE b) { return RB_BOOL(INTEGER_P(b) && rb13_int_cmp(a, b) == INT2FIX(0)); }
static VALUE int_hash(VALUE a) {
    if (FIXNUM_P(a)) return LONG2FIX((long)(st_hash_end(st_hash_uint(st_hash_start(7), (st_index_t)a)) >> 2));
    st_index_t h = st_hash(RBIGNUM(a)->d, (size_t)RBIGNUM(a)->len * 4, (st_index_t)RBIGNUM(a)->sign);
    return LONG2FIX((long)(h >> 2));
}
static VALUE int_uminus(VALUE a) { return int_neg(a); }
static VALUE int_and(VALUE a, VALUE b) { return rb_big_and(a, b); }
static VALUE int_or(VALUE a, VALUE b) { return rb_big_or(a, b); }
static VALUE int_xor(VALUE a, VALUE b) { return rb_big_xor(a, b); }
static VALUE int_not(VALUE a) { return rb13_int_minus(INT2FIX(-1), a); }
static VALUE int_lshift(VALUE a, VALUE b) { return int_lshift_n(a, NUM2LONG(rb_to_int(b))); }
static VALUE int_rshift(VALUE a, VALUE b) { return int_lshift_n(a, -NUM2LONG(rb_to_int(b))); }
static VALUE int_aref(VALUE a, VALUE i) {
    i = rb_to_int(i);
    if (int_sign(i) < 0) return INT2FIX(0);
    if (BIGNUM_P(i)) return INT2FIX(int_sign(a) < 0 ? 1 : 0);
    VALUE s = int_lshift_n(a, -FIX2LONG(i));
    return rb_big_and(s, INT2FIX(1));
}
static VALUE int_to_s(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    return rb13_int_to_s(a, argc ? NUM2INT(argv[0]) : 10);
}
static VALUE int_to_f(VALUE a) { return DBL2NUM(rb_num2dbl(a)); }
static VALUE int_to_i(VALUE a) { return a; }
static VALUE int_abs(VALUE a) { return int_sign(a) < 0 ? int_neg(a) : a; }
static VALUE int_succ(VALUE a) { return rb13_int_plus(a, INT2FIX(1)); }
static VALUE int_pred(VALUE a) { return rb13_int_minus(a, INT2FIX(1)); }
static VALUE int_even(VALUE a) { return RB_BOOL(FIXNUM_P(a) ? !(FIX2LONG(a) & 1) : !(RBIGNUM(a)->d[0] & 1)); }
static VALUE int_odd(VALUE a) { return RB_BOOL(!RTEST(int_even(a))); }
static VALUE int_zero(VALUE a) { return RB_BOOL(int_sign(a) == 0); }
static VALUE int_size(VALUE a) { return FIXNUM_P(a) ? INT2FIX(8) : LONG2FIX(((RBIGNUM(a)->len * 4 + 7) / 8) * 8); }
static VALUE int_bit_length(VALUE a) {
    VALUE x = int_sign(a) < 0 ? int_not(a) : a;
    if (FIXNUM_P(x)) { long v = FIX2LONG(x); return INT2FIX(v ? 64 - __builtin_clzl((unsigned long)v) : 0); }
    int nlz;
    size_t bytes = rb_absint_size(x, &nlz);
    return LONG2FIX((long)(bytes * 8) - nlz);
}
static VALUE int_chr(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    long c = NUM2LONG(a);
    if (argc == 0) {
        if (c < 0 || c > 0xff) rb_raise(rb_eRangeError, "%ld out of char range", c);
        char ch = (char)c;
        return c < 0x80 ? rb_usascii_str_new(&ch, 1) : rb_enc_str_new(&ch, 1, rb_ascii8bit_encoding());
    }
    rb_encoding *enc = rb_to_encoding(argv[0]);
    if (c < 0 || c > 0x10ffff) rb_raise(rb_eRangeError, "%ld out of char range", c);
    if (rb_enc_to_index(enc) == ENCI_UTF8) {
        char buf[4];
        int n = rb13_utf8_encode((unsigned)c, buf);
        return rb_enc_str_new(buf, n, enc);
    }
    if (c > 0xff) rb_raise(rb_eRangeError, "%ld out of char range", c);
    char ch = (char)c;
    return rb_enc_str_new(&ch, 1, enc);
}
static VALUE int_ord(VALUE a) { return a; }
static VALUE int_times_size(VALUE a) { (void)a; return a; }
static VALUE int_times(VALUE a) {
    RETURN_ENUMERATOR(a, 0, NULL);
    if (FIXNUM_P(a)) { long n = FIX2LONG(a); for (long i = 0; i < n; i++) rb_yield(LONG2FIX(i)); }
    else for (VALUE i = INT2FIX(0); RTEST(int_lt(i, a)); i = int_succ(i)) rb_yield(i);
    return a;
}
static VALUE int_upto(VALUE a, VALUE to) {
    RETURN_ENUMERATOR(a, 1, &to);
    if (FIXNUM_P(a) && FIXNUM_P(to)) { long e = FIX2LONG(to); for (long i = FIX2LONG(a); i <= e; i++) rb_yield(LONG2FIX(i)); }
    else for (VALUE i = a; !RTEST(rb_funcall(i, '>', 1, to)); i = rb_funcall(i, '+', 1, INT2FIX(1))) rb_yield(i);
    return a;
}
static VALUE int_downto(VALUE a, VALUE to) {
    RETURN_ENUMERATOR(a, 1, &to);
    if (FIXNUM_P(a) && FIXNUM_P(to)) { long e = FIX2LONG(to); for (long i = FIX2LONG(a); i >= e; i--) rb_yield(LONG2FIX(i)); }
    else for (VALUE i = a; !RTEST(rb_funcall(i, '<', 1, to)); i = rb_funcall(i, '-', 1, INT2FIX(1))) rb_yield(i);
    return a;
}
static VALUE int_gcd_v(VALUE a, VALUE b) {
    a = int_abs(a); b = int_abs(b);
    while (b != INT2FIX(0)) { VALUE t = int_mod(a, b); a = b; b = t; }
    return a;
}
static VALUE int_gcd(VALUE a, VALUE b) { if (!INTEGER_P(b)) rb_raise(rb_eTypeError, "not an integer"); return int_gcd_v(a, b); }
static VALUE int_lcm(VALUE a, VALUE b) {
    if (!INTEGER_P(b)) rb_raise(rb_eTypeError, "not an integer");
    if (int_sign(a) == 0 || int_sign(b) == 0) return INT2FIX(0);
    return int_abs(int_div(rb13_int_mul(a, b), int_gcd_v(a, b)));
}
static VALUE int_gcdlcm(VALUE a, VALUE b) { return rb_assoc_new(int_gcd(a, b), int_lcm(a, b)); }
static VALUE int_digits(int argc, const VALUE *argv, VALUE a) {
    rb13_check_arity(argc, 0, 1);
    VALUE base = argc ? rb_to_int(argv[0]) : INT2FIX(10);
    if (int_sign(base) < 0) rb_raise(rb_eArgError, "negative radix");
    if (FIXNUM_P(base) && FIX2LONG(base) < 2) rb_raise(rb_eArgError, "invalid radix %ld", FIX2LONG(base));
    if (int_sign(a) < 0) rb_raise(rb_eMathDomainError, "out of domain");
    VALUE r = rb_ary_new();
    if (a == INT2FIX(0)) { rb_ary_push(r, a); return r; }
    while (int_sign(a) > 0) { VALUE q, m; int_divmod(a, base, &q, &m); rb_ary_push(r, m); a = q; }
    return r;
}
static VALUE int_round_common(int argc, const VALUE *argv, VALUE a, int mode) {
    rb13_check_arity(argc, 0, 2);
    if (argc == 0 || HASH_P(argv[0])) return a;
    long nd = NUM2LONG(argv[0]);
    if (nd >= 0) return a;
    VALUE p = int_pow_int(INT2FIX(10), (unsigned long)-nd);
    VALUE q, m;
    int_divmod(a, p, &q, &m);
    VALUE base = rb13_int_mul(q, p);
    if (m == INT2FIX(0)) return a;
    switch (mode) {
    case 0: return base;                                   /* floor */
    case 1: return rb13_int_plus(base, p);                 /* ceil */
    case 2: return int_sign(a) < 0 ? rb13_int_plus(base, p) : base;   /* truncate */
    default: {
        VALUE twice = rb13_int_mul(m, INT2FIX(2));
        VALUE c = rb13_int_cmp(twice, p);
        if (c == INT2FIX(1) || (c == INT2FIX(0) && int_sign(a) > 0)) return rb13_int_plus(base, p);
        return base;
    }
    }
}
static VALUE int_floor(int argc, const VALUE *argv, VALUE a) { return int_round_common(argc, argv, a, 0); }
static VALUE int_ceil(int argc, const VALUE *argv, VALUE a) { return int_round_common(argc, argv, a, 1); }
static VALUE int_truncate(int argc, const VALUE *argv, VALUE a) { return int_round_common(argc, argv, a, 2); }
static VALUE int_round(int argc, const VALUE *argv, VALUE a) { return int_round_common(argc, argv, a, 3); }
static VALUE int_coerce(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb_assoc_new(b, a);
    return rb_assoc_new(rb_Float(b), DBL2NUM(rb_num2dbl(a)));
}
static VALUE int_fdiv(VALUE a, VALUE b) {
    if (INTEGER_P(b) || FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) / rb_num2dbl(b));
    return rb_num_coerce_bin(a, b, rb13_id_fdiv);
}
static VALUE int_integer_p(VALUE a) { (void)a; return Qtrue; }
static VALUE int_numerator(VALUE a) { return a; }
static VALUE int_denominator(VALUE a) { (void)a; return INT2FIX(1); }
static VALUE int_allbits(VALUE a, VALUE m) { m = rb_to_int(m); return RB_BOOL(rb13_int_cmp(rb_big_and(a, m), m) == INT2FIX(0)); }
static VALUE int_anybits(VALUE a, VALUE m) { m = rb_to_int(m); return RB_BOOL(rb_big_and(a, m) != INT2FIX(0)); }
static VALUE int_nobits(VALUE a, VALUE m) { m = rb_to_int(m); return RB_BOOL(rb_big_and(a, m) == INT2FIX(0)); }
static VALUE int_s_sqrt(VALUE k, VALUE n) {
    (void)k;
    n = rb_to_int(n);
    if (int_sign(n) < 0) rb_raise(rb_eMathDomainError, "Numerical argument is out of domain - \"isqrt\"");
    if (FIXNUM_P(n)) {
        unsigned long v = (unsigned long)FIX2LONG(n), r = (unsigned long)sqrt((double)v);
        while (r * r > v) r--;
        while ((r + 1) * (r + 1) <= v) r++;
        return LONG2FIX((long)r);
    }
    VALUE x = rb_dbl2big(sqrt(rb_big2dbl(n)));
    for (;;) {
        VALUE y = int_div(rb13_int_plus(x, int_div(n, x)), INT2FIX(2));
        if (RTEST(int_ge(y, x))) break;
        x = y;
    }
    while (RTEST(int_gt(rb13_int_mul(x, x), n))) x = int_pred(x);
    while (RTEST(int_le(rb13_int_mul(int_succ(x), int_succ(x)), n))) x = int_succ(x);
    return x;
}

/* ------------------------------------------------------------------ Float */
static double fv(VALUE v) { return RFLOAT_VALUE(v); }
static VALUE flo_plus(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) return DBL2NUM(fv(a) + rb_num2dbl(b));
    return rb_num_coerce_bin(a, b, '+');
}
static VALUE flo_minus(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) return DBL2NUM(fv(a) - rb_num2dbl(b));
    return rb_num_coerce_bin(a, b, '-');
}
static VALUE flo_mul(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) return DBL2NUM(fv(a) * rb_num2dbl(b));
    return rb_num_coerce_bin(a, b, '*');
}
static VALUE flo_div(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) return DBL2NUM(fv(a) / rb_num2dbl(b));
    return rb_num_coerce_bin(a, b, '/');
}
static VALUE flo_mod_m(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) return DBL2NUM(flo_mod(fv(a), rb_num2dbl(b)));
    return rb_num_coerce_bin(a, b, '%');
}
static VALUE flo_divmod(VALUE a, VALUE b) {
    if (!FLOAT_P(b) && !INTEGER_P(b)) return rb_num_coerce_bin(a, b, rb13_id_divmod);
    double x = fv(a), y = rb_num2dbl(b);
    if (y == 0) rb_num_zerodiv();
    double m = flo_mod(x, y), q = (x - m) / y;
    q = round(q);
    return rb_assoc_new(rb_dbl2big(q), DBL2NUM(m));
}
static VALUE flo_pow(VALUE a, VALUE b) {
    if (FLOAT_P(b) || INTEGER_P(b)) {
        double x = fv(a), y = rb_num2dbl(b);
        if (x < 0 && y != floor(y)) return rb_funcall(rb_complex_raw(a, INT2FIX(0)), rb13_id_pow, 1, b);
        return DBL2NUM(pow(x, y));
    }
    return rb_num_coerce_bin(a, b, rb13_id_pow);
}
VALUE rb_dbl_cmp(double a, double b) {
    if (a != a || b != b) return Qnil;
    return INT2FIX(a < b ? -1 : a > b);
}
static VALUE flo_cmp(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return rb_dbl_cmp(fv(a), fv(b));
    if (INTEGER_P(b)) {
        VALUE c = int_cmp_m(b, a);
        return NIL_P(c) ? Qnil : INT2FIX(-FIX2LONG(c));
    }
    if (fv(a) == DINF || fv(a) == -DINF) {
        VALUE r = rb_check_funcall(b, rb_intern("infinite?"), 0, NULL);
        if (r != Qundef && !NIL_P(r)) {
            int s = NUM2INT(r);
            double x = fv(a);
            return INT2FIX(x > 0 ? (s > 0 ? 0 : 1) : (s < 0 ? 0 : -1));
        }
    }
    return rb_num_coerce_cmp(a, b, rb13_id_cmp);
}
static int flo_rel(VALUE a, VALUE b, ID op) {
    if (FLOAT_P(b) || INTEGER_P(b)) {
        VALUE c = flo_cmp(a, b);
        return NIL_P(c) ? -2 : (int)FIX2LONG(c);
    }
    return RTEST(rb_num_coerce_relop(a, b, op)) ? 99 : 98;
}
static VALUE flo_gt(VALUE a, VALUE b) { int c = flo_rel(a, b, '>'); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == 1); }
static VALUE flo_ge(VALUE a, VALUE b) { int c = flo_rel(a, b, rb13_id_ge); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == 1 || c == 0); }
static VALUE flo_lt(VALUE a, VALUE b) { int c = flo_rel(a, b, '<'); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == -1); }
static VALUE flo_le(VALUE a, VALUE b) { int c = flo_rel(a, b, rb13_id_le); return c >= 98 ? RB_BOOL(c == 99) : RB_BOOL(c == -1 || c == 0); }
static VALUE flo_eq(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return RB_BOOL(fv(a) == fv(b));
    if (INTEGER_P(b)) return RB_BOOL(flo_cmp(a, b) == INT2FIX(0));
    return rb_equal(b, a);
}
static VALUE flo_eql(VALUE a, VALUE b) { return RB_BOOL(FLOAT_P(b) && fv(a) == fv(b)); }
static VALUE flo_hash(VALUE a) {
    double d = fv(a);
    if (d == 0) d = 0;
    return LONG2FIX((long)(st_hash(&d, sizeof d, 0x51) >> 2));
}
static VALUE flo_to_s(VALUE a) { return rb13_flo_to_s(fv(a)); }
static VALUE flo_uminus(VALUE a) { return DBL2NUM(-fv(a)); }
static VALUE flo_abs(VALUE a) { return DBL2NUM(fabs(fv(a))); }
static VALUE flo_zero(VALUE a) { return RB_BOOL(fv(a) == 0); }
static VALUE flo_nan(VALUE a) { return RB_BOOL(fv(a) != fv(a)); }
static VALUE flo_infinite(VALUE a) { double d = fv(a); return d == DINF ? INT2FIX(1) : d == -DINF ? INT2FIX(-1) : Qnil; }
static VALUE flo_finite(VALUE a) { double d = fv(a); return RB_BOOL(d == d && d != DINF && d != -DINF); }
static void flo_check_int(double d) {
    if (d != d) rb_raise(rb_eFloatDomainError, "NaN");
    if (d == DINF || d == -DINF) rb_raise(rb_eFloatDomainError, d < 0 ? "-Infinity" : "Infinity");
}
static VALUE flo_to_i(VALUE a) { flo_check_int(fv(a)); return rb_dbl2big(fv(a)); }
static double round_half_up(double x, double s) {
    double xs = x * s, f = round(xs);
    if (s == 1.0) return f;
    if (x > 0 && (f + 0.5) / s <= x) f += 1;
    if (x < 0 && (f - 0.5) / s >= x) f -= 1;
    return f;
}
static VALUE flo_round_common(int argc, const VALUE *argv, VALUE a, int mode) {
    rb13_check_arity(argc, 0, 2);
    double d = fv(a);
    long nd = 0;
    int half_even = 0;
    if (argc > 0 && !HASH_P(argv[0])) nd = NUM2LONG(argv[0]);
    VALUE h = argc > 0 && HASH_P(argv[argc - 1]) ? argv[argc - 1] : Qnil;
    if (!NIL_P(h)) {
        VALUE hv = rb_hash_lookup2(h, rb_id2sym(rb_intern("half")), Qnil);
        if (SYMBOL_P(hv) && rb_sym2id(hv) == rb_intern("even")) half_even = 1;
        else if (SYMBOL_P(hv) && rb_sym2id(hv) == rb_intern("down")) half_even = 2;
    }
    if (nd > 0) {
        if (d != d || d == DINF || d == -DINF) return a;
        if (nd > 15) return a;
        double s = pow(10, (double)nd), r;
        switch (mode) {
        case 0: r = floor(d * s) / s; if (r > d) r = (floor(d * s) - 1) / s; break;
        case 1: r = ceil(d * s) / s; if (r < d) r = (ceil(d * s) + 1) / s; break;
        case 2: r = trunc(d * s) / s; break;
        default:
            if (half_even == 1) { double x = d * s, f = floor(x), diff = x - f; r = (diff > 0.5 || (diff == 0.5 && fmod(f, 2) != 0) ? f + 1 : f) / s; }
            else if (half_even == 2) { double x = d * s, f = floor(x); r = ((x - f) > 0.5 ? f + 1 : f) / s; }
            else r = round_half_up(d, s) / s;
        }
        char buf[64];
        snprintf(buf, sizeof buf, "%.*f", (int)nd, r);
        return DBL2NUM(strtod(buf, NULL));
    }
    flo_check_int(d);
    double r;
    switch (mode) {
    case 0: r = floor(d); break;
    case 1: r = ceil(d); break;
    case 2: r = trunc(d); break;
    default:
        if (half_even == 1) { double f = floor(d), diff = d - f; r = diff > 0.5 || (diff == 0.5 && fmod(f, 2) != 0) ? f + 1 : f; }
        else if (half_even == 2) { r = d > 0 ? ceil(d - 0.5) : floor(d + 0.5); }
        else r = round(d);
    }
    VALUE i = rb_dbl2big(r);
    if (nd < 0) {
        VALUE nargv[1] = {LONG2FIX(nd)};
        return int_round_common(1, nargv, i, mode);
    }
    return i;
}
static VALUE flo_floor(int argc, const VALUE *argv, VALUE a) { return flo_round_common(argc, argv, a, 0); }
static VALUE flo_ceil(int argc, const VALUE *argv, VALUE a) { return flo_round_common(argc, argv, a, 1); }
static VALUE flo_truncate(int argc, const VALUE *argv, VALUE a) { return flo_round_common(argc, argv, a, 2); }
static VALUE flo_round(int argc, const VALUE *argv, VALUE a) { return flo_round_common(argc, argv, a, 3); }
static VALUE flo_coerce(VALUE a, VALUE b) { return rb_assoc_new(rb_Float(b), a); }
static VALUE flo_to_f(VALUE a) { return a; }
static VALUE flo_quo(VALUE a, VALUE b) { return rb_funcall(a, '/', 1, b); }
static VALUE flo_next_float(VALUE a) {
    double d = fv(a);
    if (d != d || d == DINF) return a;
    union { double d; int64_t i; } u = {d};
    if (d == 0) { u.i = 1; return DBL2NUM(u.d); }
    u.i += d > 0 ? 1 : -1;
    return DBL2NUM(u.d);
}
static VALUE flo_prev_float(VALUE a) {
    double d = fv(a);
    if (d != d || d == -DINF) return a;
    union { double d; int64_t i; } u = {d};
    if (d == 0) { u.i = (int64_t)0x8000000000000001ULL; return DBL2NUM(u.d); }
    u.i += d > 0 ? -1 : 1;
    return DBL2NUM(u.d);
}
static VALUE flo_to_r(VALUE a) {
    double d = fv(a);
    flo_check_int(d);
    int ex;
    double m = frexp(d, &ex);
    m = ldexp(m, 53);
    ex -= 53;
    VALUE num = rb_dbl2big(m);
    if (ex >= 0) return rb_rational_new(int_lshift_n(num, ex), INT2FIX(1));
    return rb_rational_new(num, int_lshift_n(INT2FIX(1), -ex));
}

/* ------------------------------------------------------------------ Numeric genérico */
static VALUE num_coerce(VALUE a, VALUE b) {
    if (rb_obj_class(a) == rb_obj_class(b)) return rb_assoc_new(b, a);
    return rb_assoc_new(rb_Float(b), rb_Float(a));
}
static VALUE num_uplus(VALUE a) { return a; }
static VALUE num_uminus(VALUE a) {
    VALUE z = INT2FIX(0);
    do_coerce(&z, &a, 1);
    return rb_funcall(z, '-', 1, a);
}
static VALUE num_abs(VALUE a) { return RTEST(rb_funcall(a, '<', 1, INT2FIX(0))) ? rb_funcall(a, rb13_id_uminus, 0) : a; }
static VALUE num_zero_p(VALUE a) { return rb_equal(a, INT2FIX(0)); }
static VALUE num_nonzero_p(VALUE a) { return RTEST(rb_funcall(a, rb13_id_zero_p, 0)) ? Qnil : a; }
static VALUE num_positive_p(VALUE a) { return rb_funcall(a, '>', 1, INT2FIX(0)); }
static VALUE num_negative_p(VALUE a) { return rb_funcall(a, '<', 1, INT2FIX(0)); }
static VALUE num_integer_p(VALUE a) { (void)a; return Qfalse; }
static VALUE num_finite_p(VALUE a) { (void)a; return Qtrue; }
static VALUE num_infinite_p(VALUE a) { (void)a; return Qnil; }
static VALUE num_div(VALUE a, VALUE b) {
    if (rb_equal(b, INT2FIX(0)) == Qtrue) rb_num_zerodiv();
    return rb_funcall(rb_funcall(a, '/', 1, b), rb13_id_floor, 0);
}
static VALUE num_modulo(VALUE a, VALUE b) { return rb_funcall(a, '-', 1, rb_funcall(b, '*', 1, rb_funcall(a, rb_intern("div"), 1, b))); }
static VALUE num_divmod(VALUE a, VALUE b) { return rb_assoc_new(num_div(a, b), rb_funcall(a, '%', 1, b)); }
static VALUE num_remainder(VALUE a, VALUE b) {
    VALUE m = rb_funcall(a, '%', 1, b);
    if (!RTEST(rb_equal(m, INT2FIX(0))) && RTEST(rb_funcall(a, '<', 1, INT2FIX(0))) != RTEST(rb_funcall(b, '<', 1, INT2FIX(0))))
        return rb_funcall(m, '-', 1, b);
    return m;
}
static VALUE num_fdiv(VALUE a, VALUE b) { return rb_funcall(rb_Float(a), '/', 1, b); }
static VALUE num_quo(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return num_fdiv(a, b);
    return rb_funcall(rb_funcall(a, rb13_id_to_r, 0), '/', 1, b);
}
static VALUE num_floor(int argc, const VALUE *argv, VALUE a) { return flo_floor(argc, argv, rb_Float(a)); }
static VALUE num_ceil(int argc, const VALUE *argv, VALUE a) { return flo_ceil(argc, argv, rb_Float(a)); }
static VALUE num_round(int argc, const VALUE *argv, VALUE a) { return flo_round(argc, argv, rb_Float(a)); }
static VALUE num_truncate(int argc, const VALUE *argv, VALUE a) { return flo_truncate(argc, argv, rb_Float(a)); }
static VALUE num_to_int(VALUE a) { return rb_funcall(a, rb13_id_to_i, 0); }
static VALUE num_real_p(VALUE a) { (void)a; return Qtrue; }
static VALUE num_real(VALUE a) { return a; }
static VALUE num_imag(VALUE a) { (void)a; return INT2FIX(0); }
static VALUE num_conj(VALUE a) { return a; }
static VALUE num_arg(VALUE a) { return RTEST(rb_funcall(a, '<', 1, INT2FIX(0))) ? DBL2NUM(3.141592653589793) : INT2FIX(0); }
static VALUE num_rect(VALUE a) { return rb_assoc_new(a, INT2FIX(0)); }
static VALUE num_polar(VALUE a) { return rb_assoc_new(rb_funcall(a, rb13_id_abs, 0), num_arg(a)); }
static VALUE num_to_c(VALUE a) { return rb_complex_new(a, INT2FIX(0)); }
static VALUE num_i(VALUE a) { return rb_complex_new(INT2FIX(0), a); }
static VALUE num_step(int argc, const VALUE *argv, VALUE from) {
    rb13_check_arity(argc, 0, 3);
    VALUE to = Qnil, step = INT2FIX(1);
    int ai = 0;
    if (argc > 0 && HASH_P(argv[argc - 1])) {
        VALUE h = argv[argc - 1];
        to = rb_hash_lookup2(h, rb_id2sym(rb_intern("to")), Qnil);
        step = rb_hash_lookup2(h, rb_id2sym(rb_intern("by")), INT2FIX(1));
        argc--;
    }
    if (argc > ai) to = argv[ai];
    if (argc > ai + 1) step = argv[ai + 1];
    if (!rb_block_given_p()) {
        VALUE a[2] = {to, step};
        return rb13_enumeratorize(from, rb_intern("step"), 2, a);
    }
    if (rb_equal(step, INT2FIX(0)) == Qtrue) rb_raise(rb_eArgError, "step can't be 0");
    int desc = RTEST(rb_funcall(step, '<', 1, INT2FIX(0)));
    if (FLOAT_P(from) || FLOAT_P(to) || FLOAT_P(step)) {
        double b = rb_num2dbl(from), e = NIL_P(to) ? (desc ? -DINF : DINF) : rb_num2dbl(to), s = rb_num2dbl(step);
        double n = floor((e - b) / s + 1e-9);
        if (e == DINF || e == -DINF) for (double i = 0;; i++) rb_yield(DBL2NUM(b + i * s));
        for (long i = 0; i <= (long)n; i++) rb_yield(DBL2NUM(i == (long)n && n > 0 && fabs(b + i * s - e) < fabs(s) * 1e-9 ? e : b + i * s));
        return from;
    }
    for (VALUE i = from; NIL_P(to) || !RTEST(rb_funcall(i, desc ? '<' : '>', 1, to)); i = rb_funcall(i, '+', 1, step)) rb_yield(i);
    return from;
}

/* ------------------------------------------------------------------ Rational */
static VALUE rat_alloc(VALUE klass) {
    VALUE r = rb13_newobj(klass, T_RATIONAL | FL_FREEZE);
    ((struct RRational *)r)->num = INT2FIX(0);
    ((struct RRational *)r)->den = INT2FIX(1);
    return r;
}
#define RRAT(o) ((struct RRational *)(o))
#define RCOMP(o) ((struct RComplex *)(o))
VALUE rb_rational_raw(VALUE n, VALUE d) {
    VALUE r = rat_alloc(rb_cRational);
    RRAT(r)->num = n;
    RRAT(r)->den = d;
    return r;
}
VALUE rb_rational_new(VALUE n, VALUE d) {
    if (!INTEGER_P(n) || !INTEGER_P(d)) return rb_funcall(n, rb13_id_quo, 1, d);
    if (int_sign(d) == 0) rb_num_zerodiv();
    if (int_sign(d) < 0) { n = int_neg(n); d = int_neg(d); }
    VALUE g = int_gcd_v(n, d);
    if (g != INT2FIX(1) && g != INT2FIX(0)) { n = int_div(n, g); d = int_div(d, g); }
    return rb_rational_raw(n, d);
}
VALUE rb_rational_num(VALUE r) { return RRAT(r)->num; }
VALUE rb_rational_den(VALUE r) { return RRAT(r)->den; }
static int is_rat(VALUE v) { return !SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_RATIONAL; }
static int is_comp(VALUE v) { return !SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_COMPLEX; }
static VALUE to_rat(VALUE v) {
    if (is_rat(v)) return v;
    if (INTEGER_P(v)) return rb_rational_raw(v, INT2FIX(1));
    if (FLOAT_P(v)) return flo_to_r(v);
    if (STRING_P(v)) return rb_funcall(v, rb13_id_to_r, 0);
    return rb_funcall(v, rb13_id_to_r, 0);
}
VALUE rb_Rational(VALUE a, VALUE b) {
    VALUE x = to_rat(a), y = to_rat(b);
    return rb_rational_new(rb13_int_mul(RRAT(x)->num, RRAT(y)->den), rb13_int_mul(RRAT(x)->den, RRAT(y)->num));
}
static VALUE rat_norm(VALUE r) {
    return r;
}
static VALUE rat_plus(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) + fv(b));
    if (!INTEGER_P(b) && !is_rat(b)) return rb_num_coerce_bin(a, b, '+');
    VALUE y = to_rat(b);
    return rb_rational_new(rb13_int_plus(rb13_int_mul(RRAT(a)->num, RRAT(y)->den), rb13_int_mul(RRAT(y)->num, RRAT(a)->den)),
                           rb13_int_mul(RRAT(a)->den, RRAT(y)->den));
}
static VALUE rat_minus(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) - fv(b));
    if (!INTEGER_P(b) && !is_rat(b)) return rb_num_coerce_bin(a, b, '-');
    VALUE y = to_rat(b);
    return rb_rational_new(rb13_int_minus(rb13_int_mul(RRAT(a)->num, RRAT(y)->den), rb13_int_mul(RRAT(y)->num, RRAT(a)->den)),
                           rb13_int_mul(RRAT(a)->den, RRAT(y)->den));
}
static VALUE rat_mul(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) * fv(b));
    if (!INTEGER_P(b) && !is_rat(b)) return rb_num_coerce_bin(a, b, '*');
    VALUE y = to_rat(b);
    return rb_rational_new(rb13_int_mul(RRAT(a)->num, RRAT(y)->num), rb13_int_mul(RRAT(a)->den, RRAT(y)->den));
}
static VALUE rat_div(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return DBL2NUM(rb_num2dbl(a) / fv(b));
    if (!INTEGER_P(b) && !is_rat(b)) return rb_num_coerce_bin(a, b, '/');
    VALUE y = to_rat(b);
    if (int_sign(RRAT(y)->num) == 0) rb_num_zerodiv();
    return rb_rational_new(rb13_int_mul(RRAT(a)->num, RRAT(y)->den), rb13_int_mul(RRAT(a)->den, RRAT(y)->num));
}
static VALUE rat_pow(VALUE a, VALUE b) {
    if (FIXNUM_P(b)) {
        long e = FIX2LONG(b);
        VALUE n = RRAT(a)->num, d = RRAT(a)->den;
        if (e < 0) { if (int_sign(n) == 0) rb_num_zerodiv(); VALUE t = n; n = d; d = t; e = -e; }
        return rb_rational_new(int_pow_int(n, (unsigned long)e), int_pow_int(d, (unsigned long)e));
    }
    if (FLOAT_P(b) || is_rat(b)) return DBL2NUM(pow(rb_num2dbl(a), rb_num2dbl(b)));
    return rb_num_coerce_bin(a, b, rb13_id_pow);
}
static VALUE rat_cmp(VALUE a, VALUE b) {
    if (FLOAT_P(b)) return rb_dbl_cmp(rb_num2dbl(a), fv(b));
    if (!INTEGER_P(b) && !is_rat(b)) return rb_num_coerce_cmp(a, b, rb13_id_cmp);
    VALUE y = to_rat(b);
    return rb13_int_cmp(rb13_int_mul(RRAT(a)->num, RRAT(y)->den), rb13_int_mul(RRAT(y)->num, RRAT(a)->den));
}
static VALUE rat_eq(VALUE a, VALUE b) {
    if (INTEGER_P(b) || is_rat(b) || FLOAT_P(b)) { VALUE c = rat_cmp(a, b); return RB_BOOL(c == INT2FIX(0)); }
    return rb_equal(b, a);
}
static VALUE rat_coerce(VALUE a, VALUE b) {
    if (INTEGER_P(b)) return rb_assoc_new(rb_rational_raw(b, INT2FIX(1)), a);
    if (FLOAT_P(b)) return rb_assoc_new(b, DBL2NUM(rb_num2dbl(a)));
    if (is_rat(b)) return rb_assoc_new(b, a);
    if (is_comp(b)) return rb_assoc_new(b, rb_complex_raw(a, INT2FIX(0)));
    rb_raise(rb_eTypeError, "%s can't be coerced into %s", rb_obj_classname(b), rb_obj_classname(a));
}
static VALUE rat_num(VALUE a) { return RRAT(a)->num; }
static VALUE rat_den(VALUE a) { return RRAT(a)->den; }
static VALUE rat_to_f(VALUE a) {
    VALUE n = RRAT(a)->num, d = RRAT(a)->den;
    if (FIXNUM_P(n) && FIXNUM_P(d)) return DBL2NUM((double)FIX2LONG(n) / (double)FIX2LONG(d));
    return DBL2NUM(rb_num2dbl(n) / rb_num2dbl(d));
}
static VALUE rat_to_i(VALUE a) {
    VALUE q = int_div(int_abs(RRAT(a)->num), RRAT(a)->den);
    return int_sign(RRAT(a)->num) < 0 ? int_neg(q) : q;
}
static VALUE rat_floor_v(VALUE a) { return int_div(RRAT(a)->num, RRAT(a)->den); }
static VALUE rat_round_common(int argc, const VALUE *argv, VALUE a, int mode) {
    rb13_check_arity(argc, 0, 2);
    long nd = argc && !HASH_P(argv[0]) ? NUM2LONG(argv[0]) : 0;
    VALUE s = int_pow_int(INT2FIX(10), (unsigned long)(nd < 0 ? -nd : nd));
    VALUE x = nd >= 0 ? rat_mul(a, s) : rat_div(a, s);
    if (INTEGER_P(x)) x = rb_rational_raw(x, INT2FIX(1));
    VALUE i;
    switch (mode) {
    case 0: i = rat_floor_v(x); break;
    case 1: i = int_neg(rat_floor_v(rb_rational_raw(int_neg(RRAT(x)->num), RRAT(x)->den))); break;
    case 2: i = rat_to_i(x); break;
    default: {
        VALUE twice = rb_rational_new(rb13_int_plus(rb13_int_mul(int_abs(RRAT(x)->num), INT2FIX(2)), RRAT(x)->den),
                                      rb13_int_mul(RRAT(x)->den, INT2FIX(2)));
        i = is_rat(twice) ? rat_floor_v(twice) : twice;
        if (int_sign(RRAT(x)->num) < 0) i = int_neg(i);
    }
    }
    if (nd == 0) return i;
    if (nd > 0) return rb_rational_new(i, s);
    return rb13_int_mul(i, s);
}
static VALUE rat_floor(int argc, const VALUE *argv, VALUE a) { return rat_round_common(argc, argv, a, 0); }
static VALUE rat_ceil(int argc, const VALUE *argv, VALUE a) { return rat_round_common(argc, argv, a, 1); }
static VALUE rat_truncate(int argc, const VALUE *argv, VALUE a) { return rat_round_common(argc, argv, a, 2); }
static VALUE rat_round(int argc, const VALUE *argv, VALUE a) { return rat_round_common(argc, argv, a, 3); }
static VALUE rat_to_s(VALUE a) {
    VALUE s = rb13_int_to_s(RRAT(a)->num, 10);
    rb_str_cat(s, "/", 1);
    rb_str_append(s, rb13_int_to_s(RRAT(a)->den, 10));
    return s;
}
static VALUE rat_inspect(VALUE a) {
    VALUE s = rb_str_new_cstr("(");
    rb_str_append(s, rat_to_s(a));
    rb_str_cat(s, ")", 1);
    return s;
}
static VALUE rat_hash(VALUE a) { return LONG2FIX(FIX2LONG(int_hash(RRAT(a)->num)) ^ (FIX2LONG(int_hash(RRAT(a)->den)) * 31)); }
static VALUE rat_to_r(VALUE a) { return a; }
static VALUE rat_uminus(VALUE a) { return rb_rational_raw(int_neg(RRAT(a)->num), RRAT(a)->den); }
static VALUE rat_abs(VALUE a) { return int_sign(RRAT(a)->num) < 0 ? rat_uminus(a) : a; }
static VALUE rat_zero(VALUE a) { return RB_BOOL(int_sign(RRAT(a)->num) == 0); }
static VALUE int_to_r(VALUE a) { return rb_rational_raw(a, INT2FIX(1)); }
static VALUE f_rational(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 3);
    if (argc > 1 && HASH_P(argv[argc - 1])) argc--;
    if (argc == 1) {
        VALUE a = argv[0];
        if (STRING_P(a)) {
            const char *p = RSTRING_PTR(rb13_str_cstr(a));
            const char *sl = strchr(p, '/');
            if (sl) return rb_Rational(rb_str_to_inum(rb_str_new(p, sl - p), 10, 1), rb_str_to_inum(rb_str_new_cstr(sl + 1), 10, 1));
            if (strchr(p, '.') || strchr(p, 'e') || strchr(p, 'E')) {
                const char *dot = strchr(p, '.');
                if (dot && !strchr(p, 'e') && !strchr(p, 'E')) {
                    long fr = (long)strlen(dot + 1);
                    VALUE digits = rb_str_new(p, dot - p);
                    rb_str_cat_cstr(digits, dot + 1);
                    return rb_rational_new(rb_str_to_inum(digits, 10, 1), int_pow_int(INT2FIX(10), (unsigned long)fr));
                }
                return flo_to_r(DBL2NUM(rb_str_to_dbl(a, 1)));
            }
            return rb_rational_raw(rb_str_to_inum(a, 10, 1), INT2FIX(1));
        }
        if (NIL_P(a)) rb_raise(rb_eTypeError, "can't convert nil into Rational");
        return to_rat(a);
    }
    return rb_Rational(argv[0], argv[1]);
}
static VALUE str_to_r_unused(VALUE s) { return s; }

/* ------------------------------------------------------------------ Complex */
VALUE rb_complex_raw(VALUE r, VALUE i) {
    VALUE c = rb13_newobj(rb_cComplex, T_COMPLEX | FL_FREEZE);
    RCOMP(c)->real = r;
    RCOMP(c)->imag = i;
    return c;
}
VALUE rb_complex_new(VALUE r, VALUE i) { return rb_complex_raw(r, i); }
VALUE rb_Complex(VALUE r, VALUE i) {
    if (is_comp(r) || is_comp(i)) {
        VALUE ri = rb_funcall(i, '*', 1, rb_complex_raw(INT2FIX(0), INT2FIX(1)));
        return rb_funcall(r, '+', 1, ri);
    }
    return rb_complex_raw(r, i);
}
VALUE rb_dbl_complex_new(double real, double imag) { return rb_complex_raw(DBL2NUM(real), DBL2NUM(imag)); }
VALUE rb_complex_real(VALUE c) { return RCOMP(c)->real; }
VALUE rb_complex_imag(VALUE c) { return RCOMP(c)->imag; }
static VALUE C_(VALUE v) { return is_comp(v) ? v : rb_complex_raw(v, INT2FIX(0)); }
#define F(a, op, b) rb_funcall((a), (op), 1, (b))
VALUE rb_complex_plus(VALUE a, VALUE b) {
    if (!is_comp(b) && !RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return rb_num_coerce_bin(a, b, '+');
    b = C_(b);
    return rb_complex_raw(F(RCOMP(a)->real, '+', RCOMP(b)->real), F(RCOMP(a)->imag, '+', RCOMP(b)->imag));
}
VALUE rb_complex_minus(VALUE a, VALUE b) {
    if (!is_comp(b) && !RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return rb_num_coerce_bin(a, b, '-');
    b = C_(b);
    return rb_complex_raw(F(RCOMP(a)->real, '-', RCOMP(b)->real), F(RCOMP(a)->imag, '-', RCOMP(b)->imag));
}
VALUE rb_complex_mul(VALUE a, VALUE b) {
    if (!is_comp(b) && !RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return rb_num_coerce_bin(a, b, '*');
    b = C_(b);
    VALUE ar = RCOMP(a)->real, ai = RCOMP(a)->imag, br = RCOMP(b)->real, bi = RCOMP(b)->imag;
    return rb_complex_raw(F(F(ar, '*', br), '-', F(ai, '*', bi)), F(F(ar, '*', bi), '+', F(ai, '*', br)));
}
VALUE rb_complex_div(VALUE a, VALUE b) {
    if (!is_comp(b) && !RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return rb_num_coerce_bin(a, b, '/');
    b = C_(b);
    VALUE ar = RCOMP(a)->real, ai = RCOMP(a)->imag, br = RCOMP(b)->real, bi = RCOMP(b)->imag;
    VALUE den = F(F(br, '*', br), '+', F(bi, '*', bi));
    int flo = FLOAT_P(ar) || FLOAT_P(ai) || FLOAT_P(br) || FLOAT_P(bi);
    ID q = flo ? '/' : rb13_id_quo;
    return rb_complex_raw(F(F(F(ar, '*', br), '+', F(ai, '*', bi)), q, den), F(F(F(ai, '*', br), '-', F(ar, '*', bi)), q, den));
}
VALUE rb_complex_uminus(VALUE a) { return rb_complex_raw(rb_funcall(RCOMP(a)->real, rb13_id_uminus, 0), rb_funcall(RCOMP(a)->imag, rb13_id_uminus, 0)); }
VALUE rb_complex_conjugate(VALUE a) { return rb_complex_raw(RCOMP(a)->real, rb_funcall(RCOMP(a)->imag, rb13_id_uminus, 0)); }
VALUE rb_complex_abs(VALUE a) {
    double r = rb_num2dbl(RCOMP(a)->real), i = rb_num2dbl(RCOMP(a)->imag);
    if (INTEGER_P(RCOMP(a)->real) && RCOMP(a)->imag == INT2FIX(0)) return int_abs(RCOMP(a)->real);
    return DBL2NUM(hypot(r, i));
}
VALUE rb_complex_arg(VALUE a) { return DBL2NUM(atan2(rb_num2dbl(RCOMP(a)->imag), rb_num2dbl(RCOMP(a)->real))); }
VALUE rb_complex_polar(VALUE abs, VALUE arg) {
    double r = rb_num2dbl(abs), t = rb_num2dbl(arg);
    if (t == 0) return rb_complex_raw(abs, INT2FIX(0));
    return rb_complex_raw(DBL2NUM(r * cos(t)), DBL2NUM(r * sin(t)));
}
VALUE rb_complex_new_polar(VALUE abs, VALUE arg) { return rb_complex_polar(abs, arg); }
VALUE rb_complex_pow(VALUE a, VALUE b) {
    if (FIXNUM_P(b)) {
        long e = FIX2LONG(b);
        VALUE r = rb_complex_raw(INT2FIX(1), INT2FIX(0)), x = a;
        long n = e < 0 ? -e : e;
        while (n) { if (n & 1) r = rb_complex_mul(r, x); n >>= 1; if (n) x = rb_complex_mul(x, x); }
        if (e < 0) r = rb_complex_div(rb_complex_raw(INT2FIX(1), INT2FIX(0)), r);
        return r;
    }
    if (is_comp(b) || FLOAT_P(b) || is_rat(b) || BIGNUM_P(b)) {
        VALUE bc = C_(b);
        double r = rb_num2dbl(rb_complex_abs(a)), t = rb_num2dbl(rb_complex_arg(a));
        double br = rb_num2dbl(RCOMP(bc)->real), bi = rb_num2dbl(RCOMP(bc)->imag);
        double lr = log(r);
        double nr = exp(br * lr - bi * t), nt = bi * lr + br * t;
        return rb_complex_polar(DBL2NUM(nr), DBL2NUM(nt));
    }
    return rb_num_coerce_bin(a, b, rb13_id_pow);
}
static VALUE comp_eq(VALUE a, VALUE b) {
    if (is_comp(b)) return RB_BOOL(rb13_obj_equal(RCOMP(a)->real, RCOMP(b)->real) && rb13_obj_equal(RCOMP(a)->imag, RCOMP(b)->imag));
    if (RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return RB_BOOL(rb13_obj_equal(RCOMP(a)->real, b) && rb13_obj_equal(RCOMP(a)->imag, INT2FIX(0)));
    return rb_equal(b, a);
}
static VALUE comp_coerce(VALUE a, VALUE b) {
    if (is_comp(b)) return rb_assoc_new(b, a);
    if (RTEST(rb_obj_is_kind_of(b, rb_cNumeric))) return rb_assoc_new(rb_complex_raw(b, INT2FIX(0)), a);
    rb_raise(rb_eTypeError, "%s can't be coerced into Complex", rb_obj_classname(b));
}
static VALUE comp_to_s_core(VALUE a) {
    VALUE s = rb_obj_as_string(RCOMP(a)->real);
    VALUE im = RCOMP(a)->imag;
    int neg = FLOAT_P(im) ? (__builtin_signbit(rb_num2dbl(im)) != 0) : RTEST(rb_funcall(im, '<', 1, INT2FIX(0)));
    rb_str_cat(s, neg ? "-" : "+", 1);
    VALUE ia = neg ? rb_funcall(im, rb13_id_uminus, 0) : im;
    rb_str_append(s, rb_obj_as_string(ia));
    if (FLOAT_P(ia) && (rb_num2dbl(ia) != rb_num2dbl(ia) || rb_num2dbl(ia) == DINF)) rb_str_cat(s, "*", 1);
    rb_str_cat(s, "i", 1);
    return s;
}
static VALUE comp_inspect(VALUE a) {
    VALUE s = rb_str_new_cstr("(");
    rb_str_append(s, comp_to_s_core(a));
    rb_str_cat(s, ")", 1);
    return s;
}
static VALUE comp_hash(VALUE a) { return LONG2FIX(FIX2LONG(rb_hash(RCOMP(a)->real)) ^ (FIX2LONG(rb_hash(RCOMP(a)->imag)) * 17)); }
static VALUE comp_real_p(VALUE a) { (void)a; return Qfalse; }
static VALUE comp_rect(VALUE a) { return rb_assoc_new(RCOMP(a)->real, RCOMP(a)->imag); }
static VALUE comp_polar_m(VALUE a) { return rb_assoc_new(rb_complex_abs(a), rb_complex_arg(a)); }
static VALUE comp_abs2(VALUE a) { return F(F(RCOMP(a)->real, '*', RCOMP(a)->real), '+', F(RCOMP(a)->imag, '*', RCOMP(a)->imag)); }
static VALUE comp_finite(VALUE a) { return RB_BOOL(RTEST(rb_funcall(RCOMP(a)->real, rb_intern("finite?"), 0)) && RTEST(rb_funcall(RCOMP(a)->imag, rb_intern("finite?"), 0))); }
static VALUE comp_s_rect(int argc, const VALUE *argv, VALUE k) { (void)k; rb13_check_arity(argc, 1, 2); return rb_complex_raw(argv[0], argc > 1 ? argv[1] : INT2FIX(0)); }
static VALUE comp_s_polar(int argc, const VALUE *argv, VALUE k) { (void)k; rb13_check_arity(argc, 1, 2); return rb_complex_polar(argv[0], argc > 1 ? argv[1] : INT2FIX(0)); }
static VALUE f_complex(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 3);
    if (argc > 1 && HASH_P(argv[argc - 1])) argc--;
    if (argc == 1 && STRING_P(argv[0])) {
        const char *p = RSTRING_PTR(rb13_str_cstr(argv[0]));
        char *end;
        double re = strtod(p, &end);
        if (*end == 'i' && end > p) return rb_complex_raw(INT2FIX(0), DBL2NUM(re));
        double im = 0;
        if (*end == '+' || *end == '-') { char *e2; im = strtod(end, &e2); if (e2 == end + 1) im = *end == '-' ? -1 : 1; }
        int intre = !strchr(p, '.') && !strchr(p, 'e') && !strchr(p, 'E');
        return rb_complex_raw(intre ? LONG2NUM((long)re) : DBL2NUM(re), intre ? LONG2NUM((long)im) : DBL2NUM(im));
    }
    return rb_Complex(argv[0], argc > 1 ? argv[1] : INT2FIX(0));
}

/* ------------------------------------------------------------------ Math */
static double mdom(double x, const char *name, int bad) {
    if (bad) rb_raise(rb_eMathDomainError, "Numerical argument is out of domain - \"%s\"", name);
    return x;
}
#define M1(n, expr) static VALUE math_##n(VALUE m, VALUE x) { (void)m; double v = rb_num2dbl(rb_to_float(x)); return DBL2NUM(expr); }
M1(sin, sin(v)) M1(cos, cos(v)) M1(tan, tan(v)) M1(atan, atan(v)) M1(exp, exp(v)) M1(sinh, sinh(v)) M1(cosh, cosh(v))
M1(tanh, tanh(v)) M1(asinh, asinh(v)) M1(cbrt, cbrt(v)) M1(erf, erf(v)) M1(erfc, erfc(v))
M1(asin, mdom(asin(v), "asin", v < -1 || v > 1)) M1(acos, mdom(acos(v), "acos", v < -1 || v > 1))
M1(acosh, mdom(acosh(v), "acosh", v < 1)) M1(atanh, mdom(atanh(v), "atanh", v < -1 || v > 1))
M1(sqrt, mdom(v == 0 ? 0.0 : sqrt(v), "sqrt", v < 0)) M1(log2, mdom(log2(v), "log2", v < 0))
M1(log10, mdom(log10(v), "log10", v < 0)) M1(gamma, mdom(v == floor(v) && v > 0 && v < 24 ? round(tgamma(v)) : tgamma(v), "gamma", v == -DINF || (v < 0 && v == floor(v))))
static VALUE math_log(int argc, const VALUE *argv, VALUE m) {
    (void)m;
    rb13_check_arity(argc, 1, 2);
    double x = rb_num2dbl(rb_to_float(argv[0]));
    if (x < 0) mdom(0, "log", 1);
    double r = log(x);
    if (argc == 2) {
        double b = rb_num2dbl(rb_to_float(argv[1]));
        if (b < 0) mdom(0, "log", 1);
        r /= log(b);
    }
    return DBL2NUM(r);
}
static VALUE math_atan2(VALUE m, VALUE y, VALUE x) { (void)m; return DBL2NUM(atan2(rb_num2dbl(rb_to_float(y)), rb_num2dbl(rb_to_float(x)))); }
static VALUE math_hypot(VALUE m, VALUE y, VALUE x) { (void)m; return DBL2NUM(hypot(rb_num2dbl(rb_to_float(y)), rb_num2dbl(rb_to_float(x)))); }
static VALUE math_ldexp(VALUE m, VALUE x, VALUE e) { (void)m; return DBL2NUM(ldexp(rb_num2dbl(rb_to_float(x)), NUM2INT(e))); }
static VALUE math_frexp(VALUE m, VALUE x) { (void)m; int e; double f = frexp(rb_num2dbl(rb_to_float(x)), &e); return rb_assoc_new(DBL2NUM(f), INT2FIX(e)); }
static VALUE math_lgamma(VALUE m, VALUE x) {
    (void)m;
    double v = rb_num2dbl(rb_to_float(x));
    double g = tgamma(v);
    return rb_assoc_new(DBL2NUM(lgamma(v)), INT2FIX(g < 0 ? -1 : 1));
}

/* ------------------------------------------------------------------ Random (MT19937) */
typedef struct { uint32_t mt[624]; int mti; VALUE seed; } rb13_mt_t;
static void mt_init(rb13_mt_t *m, uint32_t s) {
    m->mt[0] = s;
    for (int i = 1; i < 624; i++) m->mt[i] = 1812433253U * (m->mt[i - 1] ^ (m->mt[i - 1] >> 30)) + (uint32_t)i;
    m->mti = 624;
}
static void mt_init_by_array(rb13_mt_t *m, const uint32_t *key, int len) {
    mt_init(m, 19650218U);
    int i = 1, j = 0, k = 624 > len ? 624 : len;
    for (; k; k--) {
        m->mt[i] = (m->mt[i] ^ ((m->mt[i - 1] ^ (m->mt[i - 1] >> 30)) * 1664525U)) + key[j] + (uint32_t)j;
        i++; j++;
        if (i >= 624) { m->mt[0] = m->mt[623]; i = 1; }
        if (j >= len) j = 0;
    }
    for (k = 623; k; k--) {
        m->mt[i] = (m->mt[i] ^ ((m->mt[i - 1] ^ (m->mt[i - 1] >> 30)) * 1566083941U)) - (uint32_t)i;
        i++;
        if (i >= 624) { m->mt[0] = m->mt[623]; i = 1; }
    }
    m->mt[0] = 0x80000000U;
}
static uint32_t mt_next(rb13_mt_t *m) {
    if (m->mti >= 624) {
        for (int k = 0; k < 624; k++) {
            uint32_t y = (m->mt[k] & 0x80000000U) | (m->mt[(k + 1) % 624] & 0x7fffffffU);
            m->mt[k] = m->mt[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1) ? 0x9908b0dfU : 0);
        }
        m->mti = 0;
    }
    uint32_t y = m->mt[m->mti++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680U;
    y ^= (y << 15) & 0xefc60000U;
    y ^= y >> 18;
    return y;
}
static double mt_real(rb13_mt_t *m) {
    uint32_t a = mt_next(m) >> 5, b = mt_next(m) >> 6;
    return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}
static void mt_seed_value(rb13_mt_t *m, VALUE seed) {
    VALUE s = int_abs(rb_to_int(seed));
    size_t n = rb_absint_numwords(s, 32, NULL);
    if (n == 0) n = 1;
    uint32_t *k = calloc(n, 4);
    rb_integer_pack(s, k, n, 4, 0, INTEGER_PACK_LSWORD_FIRST | INTEGER_PACK_NATIVE);
    mt_init_by_array(m, k, (int)n);
    free(k);
    m->seed = seed;
}
static VALUE new_seed(void) {
    uint32_t b[4];
    arc4random_buf(b, sizeof b);
    return rb_integer_unpack(b, 4, 4, 0, INTEGER_PACK_LSWORD_FIRST | INTEGER_PACK_NATIVE);
}
static rb13_mt_t default_mt;
static int default_inited;
static rb13_mt_t *default_rand(void) {
    if (!default_inited) {
        VALUE s = new_seed();
        mt_seed_value(&default_mt, s);
        rb_gc_register_address(&default_mt.seed);
        default_inited = 1;
    }
    return &default_mt;
}
static void rand_mark(void *p) { rb_gc_mark(((rb13_mt_t *)p)->seed); }
static size_t rand_size(const void *p) { (void)p; return sizeof(rb13_mt_t); }
static const rb_data_type_t random_type = {"random", {rand_mark, RUBY_DEFAULT_FREE, rand_size, {0, 0}}, NULL, NULL, 0};
static rb13_mt_t *get_rnd(VALUE obj) {
    if (NIL_P(obj) || obj == rb_cRandom) return default_rand();
    if (!rb_typeddata_is_kind_of(obj, &random_type)) return NULL;
    return rb_check_typeddata(obj, &random_type);
}
unsigned int rb_genrand_int32(void) { return mt_next(default_rand()); }
double rb_genrand_real(void) { return mt_real(default_rand()); }
static unsigned long limited(rb13_mt_t *m, unsigned long limit) {
    if (limit == 0) return 0;
    unsigned long mask = limit;
    mask |= mask >> 1; mask |= mask >> 2; mask |= mask >> 4; mask |= mask >> 8; mask |= mask >> 16; mask |= mask >> 32;
    for (;;) {
        unsigned long v = ((unsigned long)mt_next(m) << 32 | mt_next(m)) & mask;
        if (v <= limit) return v;
    }
}
unsigned long rb_genrand_ulong_limited(unsigned long limit) { return limited(default_rand(), limit); }
unsigned int rb_random_int32(VALUE obj) {
    rb13_mt_t *m = get_rnd(obj);
    if (!m) return (unsigned)NUM2LONG(rb_funcall(obj, rb_intern("rand"), 1, rb_uint2inum(0x100000000UL)));
    return mt_next(m);
}
double rb_random_real(VALUE obj) {
    rb13_mt_t *m = get_rnd(obj);
    if (!m) return rb_num2dbl(rb_funcall(obj, rb_intern("rand"), 0));
    return mt_real(m);
}
unsigned long rb_random_ulong_limited(VALUE obj, unsigned long limit) {
    rb13_mt_t *m = get_rnd(obj);
    if (!m) {
        VALUE v = rb_funcall(obj, rb_intern("rand"), 1, rb_uint2inum(limit + 1));
        long r = NUM2LONG(v);
        if (r < 0) rb_raise(rb_eRangeError, "random number too small %ld", r);
        if ((unsigned long)r > limit) rb_raise(rb_eRangeError, "random number too big %ld", r);
        return (unsigned long)r;
    }
    return limited(m, limit);
}
VALUE rb_random_bytes(VALUE obj, long n) {
    rb13_mt_t *m = get_rnd(obj);
    VALUE s = rb_str_new(0, n);
    unsigned char *p = (unsigned char *)RSTRING_PTR(s);
    for (long i = 0; i < n; i += 4) {
        uint32_t v = m ? mt_next(m) : (uint32_t)rb_random_int32(obj);
        for (int k = 0; k < 4 && i + k < n; k++) p[i + k] = (unsigned char)(v >> (8 * k));
    }
    return s;
}
void rb_reset_random_seed(void) { default_inited = 0; }
static VALUE rand_alloc(VALUE klass) {
    rb13_mt_t *m = ruby_xcalloc(1, sizeof *m);
    m->seed = INT2FIX(0);
    return rb_data_typed_object_wrap(klass, m, &random_type);
}
static VALUE rand_init(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    rb13_mt_t *m = rb_check_typeddata(obj, &random_type);
    mt_seed_value(m, argc ? rb_to_int(argv[0]) : new_seed());
    return obj;
}
static VALUE rand_range(rb13_mt_t *m, VALUE obj, VALUE lim, int raise);
static VALUE rand_m(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    rb13_mt_t *m = get_rnd(obj);
    if (argc == 0 || NIL_P(argv[0])) return DBL2NUM(mt_real(m));
    return rand_range(m, obj, argv[0], 1);
}
static VALUE rand_range(rb13_mt_t *m, VALUE obj, VALUE lim, int raise) {
    (void)obj;
    if (FLOAT_P(lim)) {
        double max = fv(lim);
        if (max <= 0 || max != max) { if (raise) rb_raise(rb_eArgError, "invalid argument - %s", RSTRING_PTR(rb13_flo_to_s(max))); return Qnil; }
        return DBL2NUM(mt_real(m) * max);
    }
    if (INTEGER_P(lim)) {
        if (int_sign(lim) <= 0) { if (raise) rb_raise(rb_eArgError, "invalid argument - %s", RSTRING_PTR(rb13_int_to_s(lim, 10))); return Qnil; }
        if (FIXNUM_P(lim)) return LONG2NUM((long)limited(m, (unsigned long)FIX2LONG(lim) - 1));
        /* bignum: monta palavras aleatórias e rejeita acima do limite */
        size_t n = rb_absint_numwords(lim, 32, NULL);
        uint32_t *w = calloc(n, 4);
        VALUE r;
        do {
            for (size_t i = 0; i < n; i++) w[i] = mt_next(m);
            r = rb_integer_unpack(w, n, 4, 0, INTEGER_PACK_LSWORD_FIRST | INTEGER_PACK_NATIVE);
            int nlz;
            rb_absint_size(lim, &nlz);
            r = int_lshift_n(r, -(long)(n * 32 - (rb_absint_size(lim, NULL) * 8 - (size_t)nlz)));
        } while (!RTEST(int_lt(r, lim)));
        free(w);
        return r;
    }
    VALUE b, e;
    int excl;
    if (rb_range_values(lim, &b, &e, &excl)) {
        if (INTEGER_P(b) && INTEGER_P(e)) {
            VALUE span = rb13_int_minus(e, b);
            if (!excl) span = rb13_int_plus(span, INT2FIX(1));
            if (int_sign(span) <= 0) return Qnil;
            return rb13_int_plus(b, rand_range(m, obj, span, 1));
        }
        double x = rb_num2dbl(b), y = rb_num2dbl(e);
        if (y < x) return Qnil;
        double r = mt_real(m);
        if (!excl) r = (double)((mt_next(m) >> 5) * 67108864.0 + (mt_next(m) >> 6)) / 9007199254740991.0;
        return DBL2NUM(x + r * (y - x));
    }
    long l = NUM2LONG(rb_to_int(lim));
    if (l <= 0) { if (raise) rb_raise(rb_eArgError, "invalid argument - %ld", l); return Qnil; }
    return LONG2NUM((long)limited(m, (unsigned long)l - 1));
}
static VALUE f_rand(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    rb13_mt_t *m = default_rand();
    if (argc == 0 || NIL_P(argv[0])) return DBL2NUM(mt_real(m));
    VALUE v = argv[0];
    VALUE b, e;
    int excl;
    if (!FLOAT_P(v) && rb_range_values(v, &b, &e, &excl)) {
        VALUE r = rand_range(m, Qnil, v, 0);
        return r;
    }
    if (FLOAT_P(v)) v = rb_dbl2big(fv(v));
    v = int_abs(rb_to_int(v));
    if (v == INT2FIX(0)) return DBL2NUM(mt_real(m));
    return rand_range(m, Qnil, v, 1);
}
static VALUE f_srand(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    rb13_mt_t *m = default_rand();
    VALUE old = m->seed;
    mt_seed_value(m, argc ? rb_to_int(argv[0]) : new_seed());
    return old;
}
static VALUE rand_seed(VALUE obj) { return get_rnd(obj)->seed; }
static VALUE rand_bytes_m(VALUE obj, VALUE n) { return rb_random_bytes(obj, NUM2LONG(n)); }
static VALUE rand_s_new_seed(VALUE k) { (void)k; return new_seed(); }

/* ------------------------------------------------------------------ registro */
void rb13_init_numeric(void) {
    rb_cNumeric = rb_define_class("Numeric", rb_cObject);
    rb_include_module(rb_cNumeric, rb_mComparable);
    VALUE N = rb_cNumeric;
    rb_define_method(N, "coerce", (VALUE(*)())num_coerce, 1);
    rb_define_method(N, "+@", (VALUE(*)())num_uplus, 0);
    rb_define_method(N, "-@", (VALUE(*)())num_uminus, 0);
    rb_define_method(N, "abs", (VALUE(*)())num_abs, 0);
    rb_define_method(N, "magnitude", (VALUE(*)())num_abs, 0);
    rb_define_method(N, "zero?", (VALUE(*)())num_zero_p, 0);
    rb_define_method(N, "nonzero?", (VALUE(*)())num_nonzero_p, 0);
    rb_define_method(N, "positive?", (VALUE(*)())num_positive_p, 0);
    rb_define_method(N, "negative?", (VALUE(*)())num_negative_p, 0);
    rb_define_method(N, "integer?", (VALUE(*)())num_integer_p, 0);
    rb_define_method(N, "finite?", (VALUE(*)())num_finite_p, 0);
    rb_define_method(N, "infinite?", (VALUE(*)())num_infinite_p, 0);
    rb_define_method(N, "div", (VALUE(*)())num_div, 1);
    rb_define_method(N, "modulo", (VALUE(*)())num_modulo, 1);
    rb_define_method(N, "%", (VALUE(*)())num_modulo, 1);
    rb_define_method(N, "divmod", (VALUE(*)())num_divmod, 1);
    rb_define_method(N, "remainder", (VALUE(*)())num_remainder, 1);
    rb_define_method(N, "fdiv", (VALUE(*)())num_fdiv, 1);
    rb_define_method(N, "quo", (VALUE(*)())num_quo, 1);
    rb_define_method(N, "floor", (VALUE(*)())num_floor, -1);
    rb_define_method(N, "ceil", (VALUE(*)())num_ceil, -1);
    rb_define_method(N, "round", (VALUE(*)())num_round, -1);
    rb_define_method(N, "truncate", (VALUE(*)())num_truncate, -1);
    rb_define_method(N, "to_int", (VALUE(*)())num_to_int, 0);
    rb_define_method(N, "real?", (VALUE(*)())num_real_p, 0);
    rb_define_method(N, "real", (VALUE(*)())num_real, 0);
    rb_define_method(N, "imaginary", (VALUE(*)())num_imag, 0);
    rb_define_method(N, "imag", (VALUE(*)())num_imag, 0);
    rb_define_method(N, "conjugate", (VALUE(*)())num_conj, 0);
    rb_define_method(N, "conj", (VALUE(*)())num_conj, 0);
    rb_define_method(N, "arg", (VALUE(*)())num_arg, 0);
    rb_define_method(N, "angle", (VALUE(*)())num_arg, 0);
    rb_define_method(N, "rectangular", (VALUE(*)())num_rect, 0);
    rb_define_method(N, "rect", (VALUE(*)())num_rect, 0);
    rb_define_method(N, "polar", (VALUE(*)())num_polar, 0);
    rb_define_method(N, "to_c", (VALUE(*)())num_to_c, 0);
    rb_define_method(N, "i", (VALUE(*)())num_i, 0);
    rb_define_method(N, "step", (VALUE(*)())num_step, -1);

    rb_cInteger = rb_define_class("Integer", N);
    VALUE I = rb_cInteger;
    rb_undef_alloc_func(I);
    rb_undef_method(RBASIC(I)->klass, "new");
    rb_define_singleton_method(I, "sqrt", (VALUE(*)())int_s_sqrt, 1);
    rb_define_method(I, "+", (VALUE(*)())int_plus, 1);
    rb_define_method(I, "-", (VALUE(*)())int_minus, 1);
    rb_define_method(I, "*", (VALUE(*)())int_mul, 1);
    rb_define_method(I, "/", (VALUE(*)())int_div, 1);
    rb_define_method(I, "div", (VALUE(*)())int_div, 1);
    rb_define_method(I, "%", (VALUE(*)())int_mod, 1);
    rb_define_method(I, "modulo", (VALUE(*)())int_mod, 1);
    rb_define_method(I, "remainder", (VALUE(*)())int_remainder, 1);
    rb_define_method(I, "divmod", (VALUE(*)())int_divmod_m, 1);
    rb_define_method(I, "**", (VALUE(*)())int_pow, 1);
    rb_define_method(I, "pow", (VALUE(*)())int_powm, -1);
    rb_define_method(I, "<=>", (VALUE(*)())int_cmp_m, 1);
    rb_define_method(I, ">", (VALUE(*)())int_gt, 1);
    rb_define_method(I, ">=", (VALUE(*)())int_ge, 1);
    rb_define_method(I, "<", (VALUE(*)())int_lt, 1);
    rb_define_method(I, "<=", (VALUE(*)())int_le, 1);
    rb_define_method(I, "==", (VALUE(*)())int_eq, 1);
    rb_define_method(I, "===", (VALUE(*)())int_eq, 1);
    rb_define_method(I, "eql?", (VALUE(*)())int_eql, 1);
    rb_define_method(I, "hash", (VALUE(*)())int_hash, 0);
    rb_define_method(I, "-@", (VALUE(*)())int_uminus, 0);
    rb_define_method(I, "~", (VALUE(*)())int_not, 0);
    rb_define_method(I, "&", (VALUE(*)())int_and, 1);
    rb_define_method(I, "|", (VALUE(*)())int_or, 1);
    rb_define_method(I, "^", (VALUE(*)())int_xor, 1);
    rb_define_method(I, "<<", (VALUE(*)())int_lshift, 1);
    rb_define_method(I, ">>", (VALUE(*)())int_rshift, 1);
    rb_define_method(I, "[]", (VALUE(*)())int_aref, 1);
    rb_define_method(I, "to_s", (VALUE(*)())int_to_s, -1);
    rb_define_alias(I, "inspect", "to_s");
    rb_define_method(I, "to_f", (VALUE(*)())int_to_f, 0);
    rb_define_method(I, "to_i", (VALUE(*)())int_to_i, 0);
    rb_define_method(I, "to_int", (VALUE(*)())int_to_i, 0);
    rb_define_method(I, "to_r", (VALUE(*)())int_to_r, 0);
    rb_define_method(I, "abs", (VALUE(*)())int_abs, 0);
    rb_define_method(I, "magnitude", (VALUE(*)())int_abs, 0);
    rb_define_method(I, "succ", (VALUE(*)())int_succ, 0);
    rb_define_method(I, "next", (VALUE(*)())int_succ, 0);
    rb_define_method(I, "pred", (VALUE(*)())int_pred, 0);
    rb_define_method(I, "even?", (VALUE(*)())int_even, 0);
    rb_define_method(I, "odd?", (VALUE(*)())int_odd, 0);
    rb_define_method(I, "zero?", (VALUE(*)())int_zero, 0);
    rb_define_method(I, "size", (VALUE(*)())int_size, 0);
    rb_define_method(I, "bit_length", (VALUE(*)())int_bit_length, 0);
    rb_define_method(I, "chr", (VALUE(*)())int_chr, -1);
    rb_define_method(I, "ord", (VALUE(*)())int_ord, 0);
    rb_define_method(I, "times", (VALUE(*)())int_times, 0);
    rb_define_method(I, "upto", (VALUE(*)())int_upto, 1);
    rb_define_method(I, "downto", (VALUE(*)())int_downto, 1);
    rb_define_method(I, "gcd", (VALUE(*)())int_gcd, 1);
    rb_define_method(I, "lcm", (VALUE(*)())int_lcm, 1);
    rb_define_method(I, "gcdlcm", (VALUE(*)())int_gcdlcm, 1);
    rb_define_method(I, "digits", (VALUE(*)())int_digits, -1);
    rb_define_method(I, "floor", (VALUE(*)())int_floor, -1);
    rb_define_method(I, "ceil", (VALUE(*)())int_ceil, -1);
    rb_define_method(I, "truncate", (VALUE(*)())int_truncate, -1);
    rb_define_method(I, "round", (VALUE(*)())int_round, -1);
    rb_define_method(I, "coerce", (VALUE(*)())int_coerce, 1);
    rb_define_method(I, "fdiv", (VALUE(*)())int_fdiv, 1);
    rb_define_method(I, "integer?", (VALUE(*)())int_integer_p, 0);
    rb_define_method(I, "numerator", (VALUE(*)())int_numerator, 0);
    rb_define_method(I, "denominator", (VALUE(*)())int_denominator, 0);
    rb_define_method(I, "allbits?", (VALUE(*)())int_allbits, 1);
    rb_define_method(I, "anybits?", (VALUE(*)())int_anybits, 1);
    rb_define_method(I, "nobits?", (VALUE(*)())int_nobits, 1);
    (void)int_times_size;
    rb_define_const(rb_cObject, "Fixnum", I);
    rb_define_const(rb_cObject, "Bignum", I);

    rb_cFloat = rb_define_class("Float", N);
    VALUE Fl = rb_cFloat;
    rb_undef_alloc_func(Fl);
    rb_undef_method(RBASIC(Fl)->klass, "new");
    rb_define_const(Fl, "INFINITY", DBL2NUM(DINF));
    rb_define_const(Fl, "NAN", DBL2NUM(0.0 / 0.0));
    rb_define_const(Fl, "EPSILON", DBL2NUM(2.220446049250313e-16));
    rb_define_const(Fl, "MAX", DBL2NUM(1.7976931348623157e308));
    rb_define_const(Fl, "MIN", DBL2NUM(2.2250738585072014e-308));
    rb_define_const(Fl, "DIG", INT2FIX(15));
    rb_define_const(Fl, "MANT_DIG", INT2FIX(53));
    rb_define_const(Fl, "RADIX", INT2FIX(2));
    rb_define_const(Fl, "MAX_EXP", INT2FIX(1024));
    rb_define_const(Fl, "MIN_EXP", INT2FIX(-1021));
    rb_define_const(Fl, "MAX_10_EXP", INT2FIX(308));
    rb_define_const(Fl, "MIN_10_EXP", INT2FIX(-307));
    rb_define_method(Fl, "+", (VALUE(*)())flo_plus, 1);
    rb_define_method(Fl, "-", (VALUE(*)())flo_minus, 1);
    rb_define_method(Fl, "*", (VALUE(*)())flo_mul, 1);
    rb_define_method(Fl, "/", (VALUE(*)())flo_div, 1);
    rb_define_method(Fl, "quo", (VALUE(*)())flo_quo, 1);
    rb_define_method(Fl, "fdiv", (VALUE(*)())flo_quo, 1);
    rb_define_method(Fl, "%", (VALUE(*)())flo_mod_m, 1);
    rb_define_method(Fl, "modulo", (VALUE(*)())flo_mod_m, 1);
    rb_define_method(Fl, "divmod", (VALUE(*)())flo_divmod, 1);
    rb_define_method(Fl, "**", (VALUE(*)())flo_pow, 1);
    rb_define_method(Fl, "<=>", (VALUE(*)())flo_cmp, 1);
    rb_define_method(Fl, ">", (VALUE(*)())flo_gt, 1);
    rb_define_method(Fl, ">=", (VALUE(*)())flo_ge, 1);
    rb_define_method(Fl, "<", (VALUE(*)())flo_lt, 1);
    rb_define_method(Fl, "<=", (VALUE(*)())flo_le, 1);
    rb_define_method(Fl, "==", (VALUE(*)())flo_eq, 1);
    rb_define_method(Fl, "===", (VALUE(*)())flo_eq, 1);
    rb_define_method(Fl, "eql?", (VALUE(*)())flo_eql, 1);
    rb_define_method(Fl, "hash", (VALUE(*)())flo_hash, 0);
    rb_define_method(Fl, "to_s", (VALUE(*)())flo_to_s, 0);
    rb_define_alias(Fl, "inspect", "to_s");
    rb_define_method(Fl, "-@", (VALUE(*)())flo_uminus, 0);
    rb_define_method(Fl, "abs", (VALUE(*)())flo_abs, 0);
    rb_define_method(Fl, "magnitude", (VALUE(*)())flo_abs, 0);
    rb_define_method(Fl, "zero?", (VALUE(*)())flo_zero, 0);
    rb_define_method(Fl, "nan?", (VALUE(*)())flo_nan, 0);
    rb_define_method(Fl, "infinite?", (VALUE(*)())flo_infinite, 0);
    rb_define_method(Fl, "finite?", (VALUE(*)())flo_finite, 0);
    rb_define_method(Fl, "to_i", (VALUE(*)())flo_to_i, 0);
    rb_define_method(Fl, "to_int", (VALUE(*)())flo_to_i, 0);
    rb_define_method(Fl, "to_f", (VALUE(*)())flo_to_f, 0);
    rb_define_method(Fl, "to_r", (VALUE(*)())flo_to_r, 0);
    rb_define_method(Fl, "floor", (VALUE(*)())flo_floor, -1);
    rb_define_method(Fl, "ceil", (VALUE(*)())flo_ceil, -1);
    rb_define_method(Fl, "truncate", (VALUE(*)())flo_truncate, -1);
    rb_define_method(Fl, "round", (VALUE(*)())flo_round, -1);
    rb_define_method(Fl, "coerce", (VALUE(*)())flo_coerce, 1);
    rb_define_method(Fl, "next_float", (VALUE(*)())flo_next_float, 0);
    rb_define_method(Fl, "prev_float", (VALUE(*)())flo_prev_float, 0);

    rb_cRational = rb_define_class("Rational", N);
    VALUE R = rb_cRational;
    rb_undef_alloc_func(R);
    rb_undef_method(RBASIC(R)->klass, "new");
    rb_define_method(R, "+", (VALUE(*)())rat_plus, 1);
    rb_define_method(R, "-", (VALUE(*)())rat_minus, 1);
    rb_define_method(R, "*", (VALUE(*)())rat_mul, 1);
    rb_define_method(R, "/", (VALUE(*)())rat_div, 1);
    rb_define_method(R, "quo", (VALUE(*)())rat_div, 1);
    rb_define_method(R, "**", (VALUE(*)())rat_pow, 1);
    rb_define_method(R, "<=>", (VALUE(*)())rat_cmp, 1);
    rb_define_method(R, "==", (VALUE(*)())rat_eq, 1);
    rb_define_method(R, "coerce", (VALUE(*)())rat_coerce, 1);
    rb_define_method(R, "numerator", (VALUE(*)())rat_num, 0);
    rb_define_method(R, "denominator", (VALUE(*)())rat_den, 0);
    rb_define_method(R, "to_f", (VALUE(*)())rat_to_f, 0);
    rb_define_method(R, "to_i", (VALUE(*)())rat_to_i, 0);
    rb_define_method(R, "to_r", (VALUE(*)())rat_to_r, 0);
    rb_define_method(R, "floor", (VALUE(*)())rat_floor, -1);
    rb_define_method(R, "ceil", (VALUE(*)())rat_ceil, -1);
    rb_define_method(R, "truncate", (VALUE(*)())rat_truncate, -1);
    rb_define_method(R, "round", (VALUE(*)())rat_round, -1);
    rb_define_method(R, "to_s", (VALUE(*)())rat_to_s, 0);
    rb_define_method(R, "inspect", (VALUE(*)())rat_inspect, 0);
    rb_define_method(R, "hash", (VALUE(*)())rat_hash, 0);
    rb_define_method(R, "-@", (VALUE(*)())rat_uminus, 0);
    rb_define_method(R, "abs", (VALUE(*)())rat_abs, 0);
    rb_define_method(R, "zero?", (VALUE(*)())rat_zero, 0);
    rb_define_global_function("Rational", (VALUE(*)())f_rational, -1);
    (void)rat_norm; (void)str_to_r_unused;

    rb_cComplex = rb_define_class("Complex", N);
    VALUE Cx = rb_cComplex;
    rb_undef_alloc_func(Cx);
    rb_undef_method(RBASIC(Cx)->klass, "new");
    rb_define_singleton_method(Cx, "rectangular", (VALUE(*)())comp_s_rect, -1);
    rb_define_singleton_method(Cx, "rect", (VALUE(*)())comp_s_rect, -1);
    rb_define_singleton_method(Cx, "polar", (VALUE(*)())comp_s_polar, -1);
    rb_define_method(Cx, "real", (VALUE(*)())rb_complex_real, 0);
    rb_define_method(Cx, "imaginary", (VALUE(*)())rb_complex_imag, 0);
    rb_define_method(Cx, "imag", (VALUE(*)())rb_complex_imag, 0);
    rb_define_method(Cx, "+", (VALUE(*)())rb_complex_plus, 1);
    rb_define_method(Cx, "-", (VALUE(*)())rb_complex_minus, 1);
    rb_define_method(Cx, "*", (VALUE(*)())rb_complex_mul, 1);
    rb_define_method(Cx, "/", (VALUE(*)())rb_complex_div, 1);
    rb_define_method(Cx, "quo", (VALUE(*)())rb_complex_div, 1);
    rb_define_method(Cx, "**", (VALUE(*)())rb_complex_pow, 1);
    rb_define_method(Cx, "-@", (VALUE(*)())rb_complex_uminus, 0);
    rb_define_method(Cx, "==", (VALUE(*)())comp_eq, 1);
    rb_define_method(Cx, "coerce", (VALUE(*)())comp_coerce, 1);
    rb_define_method(Cx, "abs", (VALUE(*)())rb_complex_abs, 0);
    rb_define_method(Cx, "magnitude", (VALUE(*)())rb_complex_abs, 0);
    rb_define_method(Cx, "abs2", (VALUE(*)())comp_abs2, 0);
    rb_define_method(Cx, "arg", (VALUE(*)())rb_complex_arg, 0);
    rb_define_method(Cx, "angle", (VALUE(*)())rb_complex_arg, 0);
    rb_define_method(Cx, "phase", (VALUE(*)())rb_complex_arg, 0);
    rb_define_method(Cx, "conjugate", (VALUE(*)())rb_complex_conjugate, 0);
    rb_define_method(Cx, "conj", (VALUE(*)())rb_complex_conjugate, 0);
    rb_define_method(Cx, "rectangular", (VALUE(*)())comp_rect, 0);
    rb_define_method(Cx, "rect", (VALUE(*)())comp_rect, 0);
    rb_define_method(Cx, "polar", (VALUE(*)())comp_polar_m, 0);
    rb_define_method(Cx, "real?", (VALUE(*)())comp_real_p, 0);
    rb_define_method(Cx, "finite?", (VALUE(*)())comp_finite, 0);
    rb_define_method(Cx, "to_s", (VALUE(*)())comp_to_s_core, 0);
    rb_define_method(Cx, "inspect", (VALUE(*)())comp_inspect, 0);
    rb_define_method(Cx, "hash", (VALUE(*)())comp_hash, 0);
    rb_define_const(Cx, "I", rb_complex_raw(INT2FIX(0), INT2FIX(1)));
    rb_undef_method(Cx, "<");
    rb_undef_method(Cx, ">");
    rb_undef_method(Cx, "<=");
    rb_undef_method(Cx, ">=");
    rb_undef_method(Cx, "between?");
    rb_undef_method(Cx, "clamp");
    rb_undef_method(Cx, "step");
    rb_define_global_function("Complex", (VALUE(*)())f_complex, -1);

    rb_mMath = rb_define_module("Math");
    rb_eMathDomainError = rb_define_class_under(rb_mMath, "DomainError", rb_eArgError);
    rb_define_const(rb_mMath, "PI", DBL2NUM(3.141592653589793));
    rb_define_const(rb_mMath, "E", DBL2NUM(2.718281828459045));
#define MF(n, a) rb_define_module_function(rb_mMath, #n, (VALUE(*)())math_##n, a)
    MF(sin, 1); MF(cos, 1); MF(tan, 1); MF(asin, 1); MF(acos, 1); MF(atan, 1); MF(atan2, 2); MF(sinh, 1);
    MF(cosh, 1); MF(tanh, 1); MF(asinh, 1); MF(acosh, 1); MF(atanh, 1); MF(exp, 1); MF(log, -1); MF(log2, 1);
    MF(log10, 1); MF(sqrt, 1); MF(cbrt, 1); MF(hypot, 2); MF(erf, 1); MF(erfc, 1); MF(gamma, 1); MF(lgamma, 1);
    MF(ldexp, 2); MF(frexp, 1);
#undef MF

    rb_cRandom = rb_define_class("Random", rb_cObject);
    rb_define_alloc_func(rb_cRandom, rand_alloc);
    rb_define_private_method(rb_cRandom, "initialize", (VALUE(*)())rand_init, -1);
    rb_define_method(rb_cRandom, "rand", (VALUE(*)())rand_m, -1);
    rb_define_method(rb_cRandom, "seed", (VALUE(*)())rand_seed, 0);
    rb_define_method(rb_cRandom, "bytes", (VALUE(*)())rand_bytes_m, 1);
    rb_define_singleton_method(rb_cRandom, "rand", (VALUE(*)())f_rand, -1);
    rb_define_singleton_method(rb_cRandom, "srand", (VALUE(*)())f_srand, -1);
    rb_define_singleton_method(rb_cRandom, "new_seed", (VALUE(*)())rand_s_new_seed, 0);
    rb_define_global_function("rand", (VALUE(*)())f_rand, -1);
    rb_define_global_function("srand", (VALUE(*)())f_srand, -1);
}
