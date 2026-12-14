/*
 * mOS libSystem — Tcl 8.5 (onda 12): inteiros de precisão arbitrária com a API do tclTomMath.h (TclBN_*, dígitos de
 * 28 bits em mp_digit, mp_word de 64 bits), o tipo de objeto "bignum" (Tcl_NewBignumObj...) e a leitura de números
 * do texto do Tcl. Código original do mOS: multiplicação escolar em colunas (comba), Karatsuba e Toom-3,
 * divisão longa normalizada (algoritmo D de Knuth), raiz por Newton.
 */
#include "tcl_onda12_expr.h"

#define BN_MASCARA ((mp_digit)MP_MASK)
#define BN_PREC MP_PREC
static const int g_corte_karatsuba = 80, g_corte_toom = 350;

static mp_digit *bn_aloca(int n) { return (mp_digit *)Tcl_Alloc((unsigned)(n > 0 ? n : 1) * sizeof(mp_digit)); }

/* ------------------------------------------------------------------ básico */
int TclBN_epoch(void) { return TCLTOMMATH_EPOCH; }
int TclBN_revision(void) { return TCLTOMMATH_REVISION; }

int TclBN_mp_init(mp_int *a) {
    a->dp = bn_aloca(BN_PREC);
    memset(a->dp, 0, BN_PREC * sizeof(mp_digit));
    a->used = 0; a->alloc = BN_PREC; a->sign = MP_ZPOS;
    return MP_OKAY;
}
int TclBN_mp_init_size(mp_int *a, int size) {
    if (size < 0) size = 0;
    size += (BN_PREC * 2) - (size % BN_PREC);
    a->dp = bn_aloca(size);
    memset(a->dp, 0, (size_t)size * sizeof(mp_digit));
    a->used = 0; a->alloc = size; a->sign = MP_ZPOS;
    return MP_OKAY;
}
int TclBN_mp_grow(mp_int *a, int size) {
    if (a->alloc < size) {
        size += (BN_PREC * 2) - (size % BN_PREC);
        mp_digit *n = a->dp ? (mp_digit *)Tcl_Realloc((char *)a->dp, (unsigned)size * sizeof(mp_digit)) : bn_aloca(size);
        memset(n + a->alloc, 0, (size_t)(size - a->alloc) * sizeof(mp_digit));
        a->dp = n; a->alloc = size;
    }
    return MP_OKAY;
}
void TclBN_mp_clear(mp_int *a) {
    if (a->dp) { memset(a->dp, 0, (size_t)a->alloc * sizeof(mp_digit)); Tcl_Free((char *)a->dp); }
    a->dp = 0; a->alloc = a->used = 0; a->sign = MP_ZPOS;
}
int TclBN_mp_init_multi(mp_int *a, ...) {
    va_list ap;
    va_start(ap, a);
    for (mp_int *p = a; p; p = va_arg(ap, mp_int *)) TclBN_mp_init(p);
    va_end(ap);
    return MP_OKAY;
}
void TclBN_mp_clear_multi(mp_int *a, ...) {
    va_list ap;
    va_start(ap, a);
    for (mp_int *p = a; p; p = va_arg(ap, mp_int *)) TclBN_mp_clear(p);
    va_end(ap);
}
void TclBN_mp_clamp(mp_int *a) {
    while (a->used > 0 && a->dp[a->used - 1] == 0) a->used--;
    if (a->used == 0) a->sign = MP_ZPOS;
}
void TclBN_mp_zero(mp_int *a) {
    a->sign = MP_ZPOS; a->used = 0;
    if (a->dp) memset(a->dp, 0, (size_t)a->alloc * sizeof(mp_digit));
}
void TclBN_mp_set(mp_int *a, mp_digit b) {
    TclBN_mp_zero(a);
    if (!a->dp) TclBN_mp_grow(a, 1);
    a->dp[0] = b & BN_MASCARA;
    a->used = a->dp[0] ? 1 : 0;
}
int TclBN_mp_init_set(mp_int *a, mp_digit b) { TclBN_mp_init(a); TclBN_mp_set(a, b); return MP_OKAY; }
int TclBN_mp_copy(mp_int *a, mp_int *b) {
    if (a == b) return MP_OKAY;
    TclBN_mp_grow(b, a->used);
    memcpy(b->dp, a->dp, (size_t)a->used * sizeof(mp_digit));
    if (b->alloc > a->used) memset(b->dp + a->used, 0, (size_t)(b->alloc - a->used) * sizeof(mp_digit));
    b->used = a->used; b->sign = a->sign;
    return MP_OKAY;
}
int TclBN_mp_init_copy(mp_int *a, mp_int *b) { TclBN_mp_init_size(a, b->used); return TclBN_mp_copy(b, a); }
void TclBN_mp_exch(mp_int *a, mp_int *b) { mp_int t = *a; *a = *b; *b = t; }
int TclBN_mp_neg(mp_int *a, mp_int *b) {
    TclBN_mp_copy(a, b);
    if (b->used) b->sign = a->sign == MP_ZPOS ? MP_NEG : MP_ZPOS;
    return MP_OKAY;
}
int TclBN_mp_shrink(mp_int *a) {
    if (a->alloc != a->used && a->used > 0) {
        a->dp = (mp_digit *)Tcl_Realloc((char *)a->dp, (unsigned)a->used * sizeof(mp_digit));
        a->alloc = a->used;
    }
    return MP_OKAY;
}
int TclBN_mp_count_bits(mp_int *a) {
    if (a->used == 0) return 0;
    int r = (a->used - 1) * DIGIT_BIT;
    for (mp_digit q = a->dp[a->used - 1]; q; q >>= 1) r++;
    return r;
}

/* ------------------------------------------------------------------ comparação */
int TclBN_mp_cmp_mag(mp_int *a, mp_int *b) {
    if (a->used != b->used) return a->used > b->used ? MP_GT : MP_LT;
    for (int i = a->used - 1; i >= 0; i--)
        if (a->dp[i] != b->dp[i]) return a->dp[i] > b->dp[i] ? MP_GT : MP_LT;
    return MP_EQ;
}
int TclBN_mp_cmp(mp_int *a, mp_int *b) {
    if (a->sign != b->sign) return a->sign == MP_NEG ? MP_LT : MP_GT;
    return a->sign == MP_NEG ? TclBN_mp_cmp_mag(b, a) : TclBN_mp_cmp_mag(a, b);
}
int TclBN_mp_cmp_d(mp_int *a, mp_digit b) {
    if (a->sign == MP_NEG) return MP_LT;
    if (a->used > 1) return MP_GT;
    mp_digit v = a->used ? a->dp[0] : 0;
    return v > b ? MP_GT : v < b ? MP_LT : MP_EQ;
}

/* ------------------------------------------------------------------ soma e subtração */
int TclBN_s_mp_add(mp_int *a, mp_int *b, mp_int *c) {
    mp_int *x = a->used >= b->used ? a : b, *y = x == a ? b : a;
    int max = x->used, min = y->used, old = c->used;
    TclBN_mp_grow(c, max + 1);
    mp_digit car = 0;
    int i = 0;
    for (; i < min; i++) { mp_digit t = a->dp[i] + b->dp[i] + car; car = t >> DIGIT_BIT; c->dp[i] = t & BN_MASCARA; }
    for (; i < max; i++) { mp_digit t = x->dp[i] + car; car = t >> DIGIT_BIT; c->dp[i] = t & BN_MASCARA; }
    c->dp[i++] = car;
    for (; i < old; i++) c->dp[i] = 0;
    c->used = max + 1;
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
/* |c| = |a| - |b|, com |a| >= |b| */
int TclBN_s_mp_sub(mp_int *a, mp_int *b, mp_int *c) {
    int max = a->used, min = b->used, old = c->used;
    TclBN_mp_grow(c, max);
    mp_digit bor = 0;
    int i = 0;
    for (; i < min; i++) { mp_digit t = a->dp[i] - b->dp[i] - bor; bor = t >> (sizeof(mp_digit) * 8 - 1); c->dp[i] = t & BN_MASCARA; }
    for (; i < max; i++) { mp_digit t = a->dp[i] - bor; bor = t >> (sizeof(mp_digit) * 8 - 1); c->dp[i] = t & BN_MASCARA; }
    for (; i < old; i++) c->dp[i] = 0;
    c->used = max;
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
int TclBN_mp_add(mp_int *a, mp_int *b, mp_int *c) {
    int sa = a->sign, sb = b->sign;
    if (sa == sb) { TclBN_s_mp_add(a, b, c); c->sign = c->used ? sa : MP_ZPOS; }
    else if (TclBN_mp_cmp_mag(a, b) != MP_LT) { TclBN_s_mp_sub(a, b, c); c->sign = c->used ? sa : MP_ZPOS; }
    else { TclBN_s_mp_sub(b, a, c); c->sign = c->used ? sb : MP_ZPOS; }
    return MP_OKAY;
}
int TclBN_mp_sub(mp_int *a, mp_int *b, mp_int *c) {
    int sa = a->sign, sb = b->sign;
    if (sa != sb) { TclBN_s_mp_add(a, b, c); c->sign = c->used ? sa : MP_ZPOS; }
    else if (TclBN_mp_cmp_mag(a, b) != MP_LT) { TclBN_s_mp_sub(a, b, c); c->sign = c->used ? sa : MP_ZPOS; }
    else { TclBN_s_mp_sub(b, a, c); c->sign = c->used ? (sa == MP_ZPOS ? MP_NEG : MP_ZPOS) : MP_ZPOS; }
    return MP_OKAY;
}
int TclBN_mp_add_d(mp_int *a, mp_digit b, mp_int *c) {
    mp_int t;
    TclBN_mp_init_set(&t, b);
    TclBN_mp_add(a, &t, c);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_sub_d(mp_int *a, mp_digit b, mp_int *c) {
    mp_int t;
    TclBN_mp_init_set(&t, b);
    TclBN_mp_sub(a, &t, c);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}

/* ------------------------------------------------------------------ deslocamentos */
int TclBN_mp_lshd(mp_int *a, int b) {
    if (b <= 0 || a->used == 0) return MP_OKAY;
    TclBN_mp_grow(a, a->used + b);
    memmove(a->dp + b, a->dp, (size_t)a->used * sizeof(mp_digit));
    memset(a->dp, 0, (size_t)b * sizeof(mp_digit));
    a->used += b;
    return MP_OKAY;
}
void TclBN_mp_rshd(mp_int *a, int b) {
    if (b <= 0) return;
    if (a->used <= b) { TclBN_mp_zero(a); return; }
    memmove(a->dp, a->dp + b, (size_t)(a->used - b) * sizeof(mp_digit));
    memset(a->dp + a->used - b, 0, (size_t)b * sizeof(mp_digit));
    a->used -= b;
}
int TclBN_mp_mul_2d(mp_int *a, int b, mp_int *c) {
    if (b < 0) return MP_VAL;
    TclBN_mp_copy(a, c);
    TclBN_mp_grow(c, c->used + b / DIGIT_BIT + 1);
    if (b >= DIGIT_BIT) TclBN_mp_lshd(c, b / DIGIT_BIT);
    int d = b % DIGIT_BIT;
    if (d) {
        mp_digit car = 0, m = ((mp_digit)1 << d) - 1;
        for (int i = 0; i < c->used; i++) {
            mp_digit r = (c->dp[i] >> (DIGIT_BIT - d)) & m;
            c->dp[i] = ((c->dp[i] << d) | car) & BN_MASCARA;
            car = r;
        }
        if (car) c->dp[c->used++] = car;
    }
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
int TclBN_mp_mod_2d(mp_int *a, int b, mp_int *c) {
    if (b <= 0) { TclBN_mp_zero(c); return MP_OKAY; }
    TclBN_mp_copy(a, c);
    if (b >= a->used * DIGIT_BIT) return MP_OKAY;
    int nd = b / DIGIT_BIT + ((b % DIGIT_BIT) ? 1 : 0);
    for (int i = nd; i < c->used; i++) c->dp[i] = 0;
    if (b % DIGIT_BIT) c->dp[b / DIGIT_BIT] &= ((mp_digit)1 << (b % DIGIT_BIT)) - 1;
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
int TclBN_mp_div_2d(mp_int *a, int b, mp_int *c, mp_int *d) {
    if (b < 0) return MP_VAL;
    mp_int r;
    TclBN_mp_init(&r);
    if (d) TclBN_mp_mod_2d(a, b, &r);
    TclBN_mp_copy(a, c);
    if (b >= DIGIT_BIT) TclBN_mp_rshd(c, b / DIGIT_BIT);
    int k = b % DIGIT_BIT;
    if (k) {
        mp_digit m = ((mp_digit)1 << k) - 1, car = 0;
        for (int i = c->used - 1; i >= 0; i--) {
            mp_digit rr = c->dp[i] & m;
            c->dp[i] = (c->dp[i] >> k) | (car << (DIGIT_BIT - k));
            car = rr;
        }
    }
    TclBN_mp_clamp(c);
    if (d) TclBN_mp_exch(&r, d);
    TclBN_mp_clear(&r);
    return MP_OKAY;
}
int TclBN_mp_mul_2(mp_int *a, mp_int *b) { return TclBN_mp_mul_2d(a, 1, b); }
int TclBN_mp_div_2(mp_int *a, mp_int *b) { return TclBN_mp_div_2d(a, 1, b, 0); }

/* ------------------------------------------------------------------ multiplicação */
/* |c| = |a|*|b| módulo B^digs, linha por linha */
int TclBN_s_mp_mul_digs(mp_int *a, mp_int *b, mp_int *c, int digs) {
    mp_int t;
    TclBN_mp_init_size(&t, digs);
    t.used = digs;
    for (int i = 0; i < a->used; i++) {
        mp_digit u = 0;
        int lim = b->used < digs - i ? b->used : digs - i;
        int j = 0;
        for (; j < lim; j++) {
            mp_word r = (mp_word)t.dp[i + j] + (mp_word)a->dp[i] * b->dp[j] + u;
            t.dp[i + j] = (mp_digit)(r & BN_MASCARA);
            u = (mp_digit)(r >> DIGIT_BIT);
        }
        if (i + j < digs) t.dp[i + j] = u;
    }
    TclBN_mp_clamp(&t);
    TclBN_mp_exch(&t, c);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
/* o mesmo produto coluna por coluna, com um acumulador de 128 bits (sem limite de tamanho) */
int TclBN_fast_s_mp_mul_digs(mp_int *a, mp_int *b, mp_int *c, int digs) {
    int pa = a->used + b->used < digs ? a->used + b->used : digs;
    mp_digit *w = bn_aloca(pa);
    unsigned __int128 acc = 0;
    for (int ix = 0; ix < pa; ix++) {
        int ty = ix < b->used - 1 ? ix : b->used - 1;
        int tx = ix - ty;
        int iy = a->used - tx < ty + 1 ? a->used - tx : ty + 1;
        for (int z = 0; z < iy; z++) acc += (mp_word)a->dp[tx + z] * b->dp[ty - z];
        w[ix] = (mp_digit)(acc & BN_MASCARA);
        acc >>= DIGIT_BIT;
    }
    TclBN_mp_grow(c, digs > pa ? digs : pa);
    int old = c->used;
    memcpy(c->dp, w, (size_t)pa * sizeof(mp_digit));
    for (int i = pa; i < old; i++) c->dp[i] = 0;
    c->used = pa; c->sign = MP_ZPOS;
    Tcl_Free((char *)w);
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
int TclBN_s_mp_sqr(mp_int *a, mp_int *b) {
    int n = a->used;
    mp_int t;
    TclBN_mp_init_size(&t, 2 * n + 1);
    t.used = 2 * n + 1;
    for (int i = 0; i < n; i++) {
        mp_word r = (mp_word)t.dp[2 * i] + (mp_word)a->dp[i] * a->dp[i];
        t.dp[2 * i] = (mp_digit)(r & BN_MASCARA);
        mp_word u = r >> DIGIT_BIT;
        for (int j = i + 1; j < n; j++) {
            /* o produto cruzado aparece duas vezes: 2*a*b + t + u cabe em 2^58 */
            r = 2 * ((mp_word)a->dp[i] * a->dp[j]) + t.dp[i + j] + u;
            t.dp[i + j] = (mp_digit)(r & BN_MASCARA);
            u = r >> DIGIT_BIT;
        }
        int k = i + n;
        while (u) {
            r = (mp_word)t.dp[k] + u;
            t.dp[k++] = (mp_digit)(r & BN_MASCARA);
            u = r >> DIGIT_BIT;
        }
    }
    TclBN_mp_clamp(&t);
    TclBN_mp_exch(&t, b);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
/* quadrado em colunas: os produtos cruzados somados uma vez e dobrados */
int TclBN_fast_s_mp_sqr(mp_int *a, mp_int *b) {
    int pa = a->used * 2;
    mp_digit *w = bn_aloca(pa ? pa : 1);
    unsigned __int128 acc = 0;
    for (int ix = 0; ix < pa; ix++) {
        int ty = ix < a->used - 1 ? ix : a->used - 1;
        int tx = ix - ty;
        int iy = a->used - tx < ty + 1 ? a->used - tx : ty + 1;
        if (iy > (ty - tx + 1) / 2) iy = (ty - tx + 1) / 2;
        unsigned __int128 col = 0;
        for (int z = 0; z < iy; z++) col += (mp_word)a->dp[tx + z] * a->dp[ty - z];
        col *= 2;
        if ((ix & 1) == 0) col += (mp_word)a->dp[ix >> 1] * a->dp[ix >> 1];
        acc += col;
        w[ix] = (mp_digit)(acc & BN_MASCARA);
        acc >>= DIGIT_BIT;
    }
    TclBN_mp_grow(b, pa);
    int old = b->used;
    memcpy(b->dp, w, (size_t)pa * sizeof(mp_digit));
    for (int i = pa; i < old; i++) b->dp[i] = 0;
    b->used = pa; b->sign = MP_ZPOS;
    Tcl_Free((char *)w);
    TclBN_mp_clamp(b);
    return MP_OKAY;
}
/* pedaço de digitos [de, de+n) de a, como mp_int positivo */
static void bn_fatia(mp_int *a, int de, int n, mp_int *r) {
    TclBN_mp_init_size(r, n > 0 ? n : 1);
    int k = 0;
    for (int i = de; i < de + n && i < a->used; i++) r->dp[k++] = a->dp[i];
    r->used = k;
    TclBN_mp_clamp(r);
}
static void bn_abs(mp_int *a, mp_int *b) { TclBN_mp_copy(a, b); b->sign = MP_ZPOS; }
/* Karatsuba: a*b = z2*B^2m + ((a0+a1)(b0+b1) - z0 - z2)*B^m + z0 */
int TclBN_mp_karatsuba_mul(mp_int *a, mp_int *b, mp_int *c) {
    int m = (a->used < b->used ? a->used : b->used) >> 1;
    if (m == 0) { TclBN_fast_s_mp_mul_digs(a, b, c, a->used + b->used + 1); return MP_OKAY; }
    mp_int x0, x1, y0, y1, z0, z1, z2, s1, s2;
    bn_fatia(a, 0, m, &x0); bn_fatia(a, m, a->used - m, &x1);
    bn_fatia(b, 0, m, &y0); bn_fatia(b, m, b->used - m, &y1);
    TclBN_mp_init_multi(&z0, &z1, &z2, &s1, &s2, (mp_int *)0);
    TclBN_mp_mul(&x0, &y0, &z0);
    TclBN_mp_mul(&x1, &y1, &z2);
    TclBN_s_mp_add(&x0, &x1, &s1);
    TclBN_s_mp_add(&y0, &y1, &s2);
    TclBN_mp_mul(&s1, &s2, &z1);
    TclBN_mp_sub(&z1, &z0, &z1);
    TclBN_mp_sub(&z1, &z2, &z1);
    TclBN_mp_lshd(&z1, m);
    TclBN_mp_lshd(&z2, 2 * m);
    TclBN_mp_add(&z0, &z1, &z0);
    TclBN_mp_add(&z0, &z2, c);
    c->sign = MP_ZPOS;
    TclBN_mp_clear_multi(&x0, &x1, &y0, &y1, &z0, &z1, &z2, &s1, &s2, (mp_int *)0);
    return MP_OKAY;
}
int TclBN_mp_karatsuba_sqr(mp_int *a, mp_int *b) {
    int m = a->used >> 1;
    if (m == 0) return TclBN_fast_s_mp_sqr(a, b);
    mp_int x0, x1, z0, z1, z2, s;
    bn_fatia(a, 0, m, &x0); bn_fatia(a, m, a->used - m, &x1);
    TclBN_mp_init_multi(&z0, &z1, &z2, &s, (mp_int *)0);
    TclBN_mp_sqr(&x0, &z0);
    TclBN_mp_sqr(&x1, &z2);
    TclBN_s_mp_add(&x0, &x1, &s);
    TclBN_mp_sqr(&s, &z1);
    TclBN_mp_sub(&z1, &z0, &z1);
    TclBN_mp_sub(&z1, &z2, &z1);
    TclBN_mp_lshd(&z1, m);
    TclBN_mp_lshd(&z2, 2 * m);
    TclBN_mp_add(&z0, &z1, &z0);
    TclBN_mp_add(&z0, &z2, b);
    b->sign = MP_ZPOS;
    TclBN_mp_clear_multi(&x0, &x1, &z0, &z1, &z2, &s, (mp_int *)0);
    return MP_OKAY;
}
/* Toom-3 com os pontos 0, 1, -1, 2 e infinito; as divisões por 2 e 3 da interpolação são exatas */
static int bn_toom(mp_int *a, mp_int *b, mp_int *c, int quadrado) {
    int mn = a->used < b->used ? a->used : b->used;
    int B = mn / 3;
    if (B == 0) return quadrado ? TclBN_mp_karatsuba_sqr(a, c) : TclBN_mp_karatsuba_mul(a, b, c);
    mp_int a0, a1, a2, b0, b1, b2, p0, p1, pm1, p2, pinf, t1, t2, c1, c2, c3;
    mp_digit resto;
    bn_fatia(a, 0, B, &a0); bn_fatia(a, B, B, &a1); bn_fatia(a, 2 * B, a->used - 2 * B, &a2);
    bn_fatia(b, 0, B, &b0); bn_fatia(b, B, B, &b1); bn_fatia(b, 2 * B, b->used - 2 * B, &b2);
    TclBN_mp_init_multi(&p0, &p1, &pm1, &p2, &pinf, &t1, &t2, &c1, &c2, &c3, (mp_int *)0);
    TclBN_mp_mul(&a0, &b0, &p0);
    TclBN_mp_mul(&a2, &b2, &pinf);
    /* p1 = (a0+a1+a2)(b0+b1+b2), pm1 = (a0-a1+a2)(b0-b1+b2) */
    TclBN_mp_add(&a0, &a2, &t1); TclBN_mp_add(&t1, &a1, &c1); TclBN_mp_sub(&t1, &a1, &c2);
    TclBN_mp_add(&b0, &b2, &t2); TclBN_mp_add(&t2, &b1, &c3); TclBN_mp_sub(&t2, &b1, &t1);
    TclBN_mp_mul(&c1, &c3, &p1);
    TclBN_mp_mul(&c2, &t1, &pm1);
    /* p2 = (a0+2a1+4a2)(b0+2b1+4b2) */
    TclBN_mp_mul_2d(&a2, 2, &t1); TclBN_mp_mul_2d(&a1, 1, &t2); TclBN_mp_add(&t1, &t2, &t1); TclBN_mp_add(&t1, &a0, &c1);
    TclBN_mp_mul_2d(&b2, 2, &t1); TclBN_mp_mul_2d(&b1, 1, &t2); TclBN_mp_add(&t1, &t2, &t1); TclBN_mp_add(&t1, &b0, &c3);
    TclBN_mp_mul(&c1, &c3, &p2);
    /* c2 = (p1+pm1)/2 - p0 - pinf; r = (p1-pm1)/2 = c1+c3; s = (p2-pm1)/3; c3 = (s - c2 - 5pinf - r)/2; c1 = r - c3 */
    TclBN_mp_add(&p1, &pm1, &t1); TclBN_mp_div_2(&t1, &t1); TclBN_mp_sub(&t1, &p0, &t1); TclBN_mp_sub(&t1, &pinf, &c2);
    TclBN_mp_sub(&p1, &pm1, &t1); TclBN_mp_div_2(&t1, &c1);                                   /* c1 = r */
    TclBN_mp_sub(&p2, &pm1, &t2); TclBN_mp_div_3(&t2, &t2, &resto);                            /* t2 = s */
    TclBN_mp_sub(&t2, &c2, &t2);
    TclBN_mp_mul_d(&pinf, 5, &t1); TclBN_mp_sub(&t2, &t1, &t2);
    TclBN_mp_sub(&t2, &c1, &t2); TclBN_mp_div_2(&t2, &c3);
    TclBN_mp_sub(&c1, &c3, &c1);
    /* resultado = p0 + c1 B + c2 B^2 + c3 B^3 + pinf B^4 */
    TclBN_mp_lshd(&c1, B); TclBN_mp_lshd(&c2, 2 * B); TclBN_mp_lshd(&c3, 3 * B); TclBN_mp_lshd(&pinf, 4 * B);
    TclBN_mp_add(&p0, &c1, &t1); TclBN_mp_add(&t1, &c2, &t1); TclBN_mp_add(&t1, &c3, &t1); TclBN_mp_add(&t1, &pinf, c);
    c->sign = MP_ZPOS;
    TclBN_mp_clear_multi(&a0, &a1, &a2, &b0, &b1, &b2, &p0, &p1, &pm1, &p2, &pinf, &t1, &t2, &c1, &c2, &c3, (mp_int *)0);
    return MP_OKAY;
}
int TclBN_mp_toom_mul(mp_int *a, mp_int *b, mp_int *c) {
    mp_int x, y;
    TclBN_mp_init(&x); TclBN_mp_init(&y);
    bn_abs(a, &x); bn_abs(b, &y);
    int r = bn_toom(&x, &y, c, 0);
    TclBN_mp_clear(&x); TclBN_mp_clear(&y);
    return r;
}
int TclBN_mp_toom_sqr(mp_int *a, mp_int *b) {
    mp_int x;
    TclBN_mp_init(&x);
    bn_abs(a, &x);
    int r = bn_toom(&x, &x, b, 1);
    TclBN_mp_clear(&x);
    return r;
}
int TclBN_mp_mul(mp_int *a, mp_int *b, mp_int *c) {
    int neg = a->sign != b->sign;
    int mn = a->used < b->used ? a->used : b->used;
    mp_int t;
    TclBN_mp_init(&t);
    if (mn >= g_corte_toom) TclBN_mp_toom_mul(a, b, &t);
    else if (mn >= g_corte_karatsuba) TclBN_mp_karatsuba_mul(a, b, &t);
    else TclBN_fast_s_mp_mul_digs(a, b, &t, a->used + b->used + 1);
    t.sign = t.used ? (neg ? MP_NEG : MP_ZPOS) : MP_ZPOS;
    TclBN_mp_exch(&t, c);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_sqr(mp_int *a, mp_int *b) {
    mp_int t;
    TclBN_mp_init(&t);
    if (a->used >= g_corte_toom) TclBN_mp_toom_sqr(a, &t);
    else if (a->used >= g_corte_karatsuba) TclBN_mp_karatsuba_sqr(a, &t);
    else TclBN_fast_s_mp_sqr(a, &t);
    t.sign = MP_ZPOS;
    TclBN_mp_exch(&t, b);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_mul_d(mp_int *a, mp_digit b, mp_int *c) {
    int old = c->used, n = a->used, sg = a->sign;
    TclBN_mp_grow(c, n + 1);
    mp_digit u = 0;
    int i = 0;
    for (; i < n; i++) {
        mp_word r = (mp_word)u + (mp_word)a->dp[i] * b;
        c->dp[i] = (mp_digit)(r & BN_MASCARA);
        u = (mp_digit)(r >> DIGIT_BIT);
    }
    c->dp[i++] = u;
    for (; i < old; i++) c->dp[i] = 0;
    c->used = n + 1; c->sign = sg;
    TclBN_mp_clamp(c);
    return MP_OKAY;
}
int TclBN_mp_expt_d(mp_int *a, mp_digit b, mp_int *c) {
    mp_int g, r;
    TclBN_mp_init_copy(&g, a);
    TclBN_mp_init_set(&r, 1);
    while (b) {
        if (b & 1) TclBN_mp_mul(&r, &g, &r);
        b >>= 1;
        if (b) TclBN_mp_sqr(&g, &g);
    }
    TclBN_mp_exch(&r, c);
    TclBN_mp_clear(&g); TclBN_mp_clear(&r);
    return MP_OKAY;
}

/* ------------------------------------------------------------------ divisão */
int TclBN_mp_div_d(mp_int *a, mp_digit b, mp_int *c, mp_digit *d) {
    if (b == 0) return MP_VAL;
    if (b == 1 || a->used == 0) { if (d) *d = 0; if (c) TclBN_mp_copy(a, c); return MP_OKAY; }
    mp_int q;
    TclBN_mp_init_size(&q, a->used);
    q.used = a->used; q.sign = a->sign;
    mp_word w = 0;
    for (int i = a->used - 1; i >= 0; i--) {
        w = (w << DIGIT_BIT) | a->dp[i];
        mp_digit t = 0;
        if (w >= b) { t = (mp_digit)(w / b); w -= (mp_word)t * b; }
        q.dp[i] = t;
    }
    if (d) *d = (mp_digit)w;
    TclBN_mp_clamp(&q);
    if (c) TclBN_mp_exch(&q, c);
    TclBN_mp_clear(&q);
    return MP_OKAY;
}
int TclBN_mp_div_3(mp_int *a, mp_int *c, mp_digit *d) { return TclBN_mp_div_d(a, 3, c, d); }

/* |a| = q|b| + r (magnitudes, b com dois dígitos ou mais e |a| >= |b|) */
static void bn_div_mag(mp_int *a, mp_int *b, mp_int *q, mp_int *r) {
    int s = DIGIT_BIT - 0;
    for (mp_digit t = b->dp[b->used - 1]; t; t >>= 1) s--;
    mp_int x, y;
    TclBN_mp_init(&x); TclBN_mp_init(&y);
    bn_abs(a, &x); bn_abs(b, &y);
    TclBN_mp_mul_2d(&x, s, &x);
    TclBN_mp_mul_2d(&y, s, &y);
    int n = y.used, m = x.used - n;
    TclBN_mp_grow(&x, x.used + 1);
    x.dp[x.used] = 0;
    TclBN_mp_init_size(q, m + 1);
    q->used = m + 1;
    mp_digit *u = x.dp, *v = y.dp;
    const mp_word B = (mp_word)1 << DIGIT_BIT;
    for (int j = m; j >= 0; j--) {
        mp_word num = ((mp_word)u[j + n] << DIGIT_BIT) | u[j + n - 1];
        mp_word qh = num / v[n - 1], rh = num % v[n - 1];
        while (qh >= B || qh * v[n - 2] > ((rh << DIGIT_BIT) | u[j + n - 2])) {
            qh--; rh += v[n - 1];
            if (rh >= B) break;
        }
        long long k = 0, t;
        for (int i = 0; i < n; i++) {
            mp_word p = qh * v[i];
            t = (long long)u[i + j] - k - (long long)(p & BN_MASCARA);
            u[i + j] = (mp_digit)(t & BN_MASCARA);
            k = (long long)(p >> DIGIT_BIT) - (t >> DIGIT_BIT);
        }
        t = (long long)u[j + n] - k;
        if (t < 0) {
            qh--;
            long long c = 0;
            for (int i = 0; i < n; i++) {
                long long s2 = (long long)u[i + j] + v[i] + c;
                u[i + j] = (mp_digit)(s2 & BN_MASCARA);
                c = s2 >> DIGIT_BIT;
            }
            t += c;
        }
        u[j + n] = (mp_digit)(t & BN_MASCARA);
        q->dp[j] = (mp_digit)qh;
    }
    TclBN_mp_clamp(q);
    x.used = n;
    memset(x.dp + n, 0, (size_t)(x.alloc - n) * sizeof(mp_digit));
    TclBN_mp_clamp(&x);
    TclBN_mp_div_2d(&x, s, &x, 0);
    TclBN_mp_exch(&x, r);
    TclBN_mp_clear(&x); TclBN_mp_clear(&y);
}
int TclBN_mp_div(mp_int *a, mp_int *b, mp_int *c, mp_int *d) {
    if (b->used == 0) return MP_VAL;
    int sq = a->sign != b->sign ? MP_NEG : MP_ZPOS, sr = a->sign;
    mp_int q, r;
    TclBN_mp_init(&q); TclBN_mp_init(&r);
    if (TclBN_mp_cmp_mag(a, b) == MP_LT) bn_abs(a, &r);
    else if (b->used == 1) {
        mp_digit rd;
        mp_int x;
        TclBN_mp_init(&x); bn_abs(a, &x);
        TclBN_mp_div_d(&x, b->dp[0], &q, &rd);
        TclBN_mp_set(&r, rd);
        TclBN_mp_clear(&x);
    } else {
        TclBN_mp_clear(&q);
        bn_div_mag(a, b, &q, &r);
    }
    q.sign = q.used ? sq : MP_ZPOS;
    r.sign = r.used ? sr : MP_ZPOS;
    if (c) TclBN_mp_exch(&q, c);
    if (d) TclBN_mp_exch(&r, d);
    TclBN_mp_clear(&q); TclBN_mp_clear(&r);
    return MP_OKAY;
}
int TclBN_mp_mod(mp_int *a, mp_int *b, mp_int *c) {
    mp_int t;
    TclBN_mp_init(&t);
    int e = TclBN_mp_div(a, b, 0, &t);
    if (e != MP_OKAY) { TclBN_mp_clear(&t); return e; }
    if (t.used && t.sign != b->sign) TclBN_mp_add(b, &t, c);
    else TclBN_mp_exch(&t, c);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
/* raiz inteira por Newton a partir de uma potência de 2 acima da raiz */
int TclBN_mp_sqrt(mp_int *a, mp_int *b) {
    if (a->sign == MP_NEG) return MP_VAL;
    if (a->used == 0) { TclBN_mp_zero(b); return MP_OKAY; }
    mp_int x, y, t;
    TclBN_mp_init_multi(&x, &y, &t, (mp_int *)0);
    TclBN_mp_set(&x, 1);
    TclBN_mp_mul_2d(&x, (TclBN_mp_count_bits(a) + 1) / 2 + 1, &x);
    for (;;) {
        TclBN_mp_div(a, &x, &t, 0);
        TclBN_mp_add(&x, &t, &y);
        TclBN_mp_div_2(&y, &y);
        if (TclBN_mp_cmp(&y, &x) != MP_LT) break;
        TclBN_mp_exch(&x, &y);
    }
    TclBN_mp_exch(&x, b);
    TclBN_mp_clear_multi(&x, &y, &t, (mp_int *)0);
    return MP_OKAY;
}

/* ------------------------------------------------------------------ bits (sobre as magnitudes; o sinal vem do maior) */
static int bn_bits(mp_int *a, mp_int *b, mp_int *c, int op) {
    mp_int t, *x;
    int px;
    if (a->used > b->used) { TclBN_mp_init_copy(&t, a); px = b->used; x = b; }
    else { TclBN_mp_init_copy(&t, b); px = a->used; x = a; }
    if (op == 0) {
        for (int i = 0; i < px; i++) t.dp[i] &= x->dp[i];
        for (int i = px; i < t.used; i++) t.dp[i] = 0;
    } else if (op == 1) for (int i = 0; i < px; i++) t.dp[i] |= x->dp[i];
    else for (int i = 0; i < px; i++) t.dp[i] ^= x->dp[i];
    TclBN_mp_clamp(&t);
    TclBN_mp_exch(c, &t);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_and(mp_int *a, mp_int *b, mp_int *c) { return bn_bits(a, b, c, 0); }
int TclBN_mp_or(mp_int *a, mp_int *b, mp_int *c) { return bn_bits(a, b, c, 1); }
int TclBN_mp_xor(mp_int *a, mp_int *b, mp_int *c) { return bn_bits(a, b, c, 2); }

/* ------------------------------------------------------------------ texto e bytes */
static const char g_bn_mapa[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+/";
static int bn_valor_digito(int ch, int radix) {
    if (radix <= 36 && ch >= 'a' && ch <= 'z') ch -= 32;
    for (int i = 0; i < radix; i++) if (g_bn_mapa[i] == ch) return i;
    return -1;
}
int TclBN_mp_read_radix(mp_int *a, const char *str, int radix) {
    TclBN_mp_zero(a);
    if (radix < 2 || radix > 64) return MP_VAL;
    int neg = 0;
    if (*str == '-') { neg = 1; str++; }
    for (; *str; str++) {
        int v = bn_valor_digito((unsigned char)*str, radix);
        if (v < 0) break;
        TclBN_mp_mul_d(a, (mp_digit)radix, a);
        TclBN_mp_add_d(a, (mp_digit)v, a);
    }
    if (a->used) a->sign = neg ? MP_NEG : MP_ZPOS;
    return MP_OKAY;
}
void TclBN_reverse(unsigned char *s, int len) {
    for (int i = 0, j = len - 1; i < j; i++, j--) { unsigned char t = s[i]; s[i] = s[j]; s[j] = t; }
}
int TclBN_mp_radix_size(mp_int *a, int radix, int *size) {
    *size = 0;
    if (radix < 2 || radix > 64) return MP_VAL;
    if (a->used == 0) { *size = 2; return MP_OKAY; }
    int n = a->sign == MP_NEG ? 1 : 0;
    mp_int t;
    TclBN_mp_init_copy(&t, a);
    t.sign = MP_ZPOS;
    while (t.used) { mp_digit d; TclBN_mp_div_d(&t, (mp_digit)radix, &t, &d); n++; }
    TclBN_mp_clear(&t);
    *size = n + 1;
    return MP_OKAY;
}
int TclBN_mp_toradix_n(mp_int *a, char *str, int radix, int maxlen) {
    if (maxlen < 2 || radix < 2 || radix > 64) return MP_VAL;
    if (a->used == 0) { str[0] = '0'; str[1] = 0; return MP_OKAY; }
    mp_int t;
    TclBN_mp_init_copy(&t, a);
    char *s = str;
    if (t.sign == MP_NEG) { *s++ = '-'; t.sign = MP_ZPOS; maxlen--; }
    char *ini = s;
    while (t.used && maxlen > 1) {
        mp_digit d;
        TclBN_mp_div_d(&t, (mp_digit)radix, &t, &d);
        *s++ = g_bn_mapa[d];
        maxlen--;
    }
    TclBN_reverse((unsigned char *)ini, (int)(s - ini));
    *s = 0;
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_unsigned_bin_size(mp_int *a) { return (TclBN_mp_count_bits(a) + 7) / 8; }
int TclBN_mp_to_unsigned_bin(mp_int *a, unsigned char *b) {
    mp_int t;
    TclBN_mp_init_copy(&t, a);
    int x = 0;
    while (t.used) {
        b[x++] = (unsigned char)(t.dp[0] & 255);
        TclBN_mp_div_2d(&t, 8, &t, 0);
    }
    TclBN_reverse(b, x);
    TclBN_mp_clear(&t);
    return MP_OKAY;
}
int TclBN_mp_to_unsigned_bin_n(mp_int *a, unsigned char *b, unsigned long *outlen) {
    unsigned long n = (unsigned long)TclBN_mp_unsigned_bin_size(a);
    if (*outlen < n) return MP_VAL;
    *outlen = n;
    return TclBN_mp_to_unsigned_bin(a, b);
}

/* ================================================================== números do Tcl */
static int bn_branco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }
static int bn_dig(int c, int base) {
    int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
    return v < base ? v : -1;
}
static int bn_igual_ci(const char *s, int n, const char *p) {
    int k = (int)strlen(p);
    if (n != k) return 0;
    for (int i = 0; i < k; i++) { int c = s[i]; if (c >= 'A' && c <= 'Z') c += 32; if (c != p[i]) return 0; }
    return 1;
}
void mos_tcl12x_num_livra(mos_tcl12x_num *n) { if (n->k == MOS_N_BIG) TclBN_mp_clear(&n->b); n->k = 0; }

/* inteiro em base b no texto [p, e): cabe em long ou vira bignum */
static void bn_inteiro(const char *p, const char *e, int base, int neg, mos_tcl12x_num *n) {
    unsigned long u = 0;
    int estourou = 0;
    const char *q = p;
    for (; q < e; q++) {
        unsigned long d = (unsigned long)bn_dig((unsigned char)*q, base);
        if (u > (~0UL - d) / (unsigned long)base) { estourou = 1; break; }
        u = u * (unsigned long)base + d;
    }
    if (!estourou && (neg ? u <= 0x8000000000000000UL : u <= 0x7fffffffffffffffUL)) {
        n->k = MOS_N_INT;
        n->i = neg ? (long)(0 - u) : (long)u;
        return;
    }
    n->k = MOS_N_BIG;
    TclBN_mp_init(&n->b);
    for (q = p; q < e; q++) {
        TclBN_mp_mul_d(&n->b, (mp_digit)base, &n->b);
        TclBN_mp_add_d(&n->b, (mp_digit)bn_dig((unsigned char)*q, base), &n->b);
    }
    if (neg && n->b.used) n->b.sign = MP_NEG;
}

int mos_tcl12x_le_num(const char *s, int len, mos_tcl12x_num *n) {
    if (!s) return 0;
    if (len < 0) len = (int)strlen(s);
    const char *p = s, *e = s + len;
    n->k = 0;
    while (p < e && bn_branco((unsigned char)*p)) p++;
    while (e > p && bn_branco((unsigned char)e[-1])) e--;
    if (p == e) return 0;
    int neg = 0;
    const char *sinal = p;
    if (*p == '-' || *p == '+') { neg = *p == '-'; p++; }
    if (p == e) return 0;
    /* Inf, Infinity, NaN */
    if (bn_igual_ci(p, (int)(e - p), "inf") || bn_igual_ci(p, (int)(e - p), "infinity")) {
        n->k = MOS_N_DBL; n->d = neg ? -1.0 / 0.0 : 1.0 / 0.0; return 1;
    }
    if (bn_igual_ci(p, (int)(e - p), "nan")) { n->k = MOS_N_DBL; n->d = 0.0 / 0.0; return 1; }
    if (p[0] == '0' && e - p > 1) {
        int base = 0;
        char c = p[1];
        if (c == 'x' || c == 'X') base = 16;
        else if (c == 'o' || c == 'O') base = 8;
        else if (c == 'b' || c == 'B') base = 2;
        if (base) {
            const char *q = p + 2;
            if (q == e) return 0;
            for (const char *r = q; r < e; r++) if (bn_dig((unsigned char)*r, base) < 0) return 0;
            bn_inteiro(q, e, base, neg, n);
            return 1;
        }
    }
    /* decimal, octal com zero à esquerda, ou double */
    const char *q = p;
    while (q < e && *q >= '0' && *q <= '9') q++;
    if (q == e) {
        if (p[0] == '0' && e - p > 1) {
            for (const char *r = p; r < e; r++) if (*r > '7') return 0;     /* "looks like invalid octal number" */
            bn_inteiro(p + 1, e, 8, neg, n);
        } else bn_inteiro(p, e, 10, neg, n);
        return 1;
    }
    /* double: dígitos [. dígitos] [e[+-]dígitos] */
    int nd = (int)(q - p);
    if (q < e && *q == '.') { q++; while (q < e && *q >= '0' && *q <= '9') { q++; nd++; } }
    if (nd == 0) return 0;
    if (q < e && (*q == 'e' || *q == 'E')) {
        q++;
        if (q < e && (*q == '+' || *q == '-')) q++;
        const char *r = q;
        while (q < e && *q >= '0' && *q <= '9') q++;
        if (q == r) return 0;
    }
    if (q != e) return 0;
    char tmp[128], *buf = tmp;
    int k = (int)(e - sinal);
    if (k >= (int)sizeof tmp) buf = Tcl_Alloc((unsigned)k + 1);
    memcpy(buf, sinal, (size_t)k); buf[k] = 0;
    n->k = MOS_N_DBL;
    n->d = strtod(buf, 0);
    if (buf != tmp) Tcl_Free(buf);
    return 1;
}

/* ------------------------------------------------------------------ tipo "bignum": otherValuePtr aponta um mp_int */
static void big_livra(Tcl_Obj *o) {
    mp_int *m = (mp_int *)o->internalRep.otherValuePtr;
    if (m) { TclBN_mp_clear(m); Tcl_Free((char *)m); }
    o->internalRep.otherValuePtr = 0;
}
static void big_dup(Tcl_Obj *src, Tcl_Obj *dup) {
    mp_int *m = (mp_int *)Tcl_Alloc(sizeof(mp_int));
    TclBN_mp_init_copy(m, (mp_int *)src->internalRep.otherValuePtr);
    dup->internalRep.otherValuePtr = m;
    dup->typePtr = src->typePtr;
}
static void big_str(Tcl_Obj *o) {
    mp_int *m = (mp_int *)o->internalRep.otherValuePtr;
    int n;
    TclBN_mp_radix_size(m, 10, &n);
    o->bytes = Tcl_Alloc((unsigned)n);
    TclBN_mp_toradix_n(m, o->bytes, 10, n);
    o->length = (int)strlen(o->bytes);
}
static int big_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_big = {"bignum", big_livra, big_dup, big_str, big_de};
static void bn_poe_rep(Tcl_Obj *o, mp_int *v) {
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    mp_int *m = (mp_int *)Tcl_Alloc(sizeof(mp_int));
    *m = *v;
    v->dp = 0; v->used = v->alloc = 0; v->sign = MP_ZPOS;
    o->internalRep.otherValuePtr = m;
    o->typePtr = &g_tipo_big;
}
static int big_de(Tcl_Interp *interp, Tcl_Obj *o) {
    if (o->typePtr == &g_tipo_big) return TCL_OK;
    int len;
    const char *s = Tcl_GetStringFromObj(o, &len);
    mos_tcl12x_num n;
    if (!mos_tcl12x_le_num(s, len, &n) || n.k == MOS_N_DBL) {
        if (interp) mos_tcl12x_erro(interp, "expected integer but got \"%s\"", s);
        return TCL_ERROR;
    }
    if (n.k == MOS_N_INT) {
        n.k = MOS_N_BIG;
        TclBN_mp_init(&n.b);
        unsigned long u = n.i < 0 ? 0UL - (unsigned long)n.i : (unsigned long)n.i;
        for (int i = 0; u; i++) { TclBN_mp_grow(&n.b, i + 1); n.b.dp[i] = (mp_digit)(u & BN_MASCARA); u >>= DIGIT_BIT; n.b.used = i + 1; }
        if (n.i < 0) n.b.sign = MP_NEG;
    }
    bn_poe_rep(o, &n.b);
    return TCL_OK;
}
static int g_tipo_big_reg;
Tcl_ObjType *mos_tcl12x_tipo_bignum(void) {
    if (!g_tipo_big_reg) { g_tipo_big_reg = 1; Tcl_RegisterObjType(&g_tipo_big); }
    return &g_tipo_big;
}

/* cabe em long? */
static int bn_cabe_long(mp_int *m, long *v) {
    if (TclBN_mp_count_bits(m) > 64) return 0;
    unsigned long u = 0;
    for (int i = m->used - 1; i >= 0; i--) u = (u << DIGIT_BIT) | m->dp[i];
    if (m->sign == MP_NEG) { if (u > 0x8000000000000000UL) return 0; *v = (long)(0 - u); }
    else { if (u > 0x7fffffffffffffffUL) return 0; *v = (long)u; }
    return 1;
}
static void bn_de_long(mp_int *m, long v) {
    TclBN_mp_zero(m);
    unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
    for (int i = 0; u; i++) { TclBN_mp_grow(m, i + 1); m->dp[i] = (mp_digit)(u & BN_MASCARA); u >>= DIGIT_BIT; m->used = i + 1; }
    if (v < 0 && m->used) m->sign = MP_NEG;
}

void Tcl_SetBignumObj(Tcl_Obj *o, mp_int *v) {
    if (o->refCount > 1) Tcl_Panic("%s called with shared object", "Tcl_SetBignumObj");
    long l;
    if (bn_cabe_long(v, &l)) { TclBN_mp_clear(v); Tcl_SetLongObj(o, l); return; }
    mos_tcl12x_tipo_bignum();
    Tcl_InvalidateStringRep(o);
    bn_poe_rep(o, v);
}
Tcl_Obj *Tcl_NewBignumObj(mp_int *v) { Tcl_Obj *o = Tcl_NewObj(); Tcl_SetBignumObj(o, v); return o; }
Tcl_Obj *Tcl_DbNewBignumObj(mp_int *v, const char *arq, int linha) { (void)arq; (void)linha; return Tcl_NewBignumObj(v); }

static int bn_de_obj(Tcl_Interp *interp, Tcl_Obj *o, mp_int *v, int tomar) {
    Tcl_ObjType *ti = Tcl_GetObjType("int");
    if (o->typePtr && o->typePtr == ti) { TclBN_mp_init(v); bn_de_long(v, o->internalRep.longValue); return TCL_OK; }
    if (o->typePtr != &g_tipo_big) {
        mos_tcl12x_tipo_bignum();
        int len;
        const char *s = Tcl_GetStringFromObj(o, &len);
        mos_tcl12x_num n;
        if (!mos_tcl12x_le_num(s, len, &n) || n.k == MOS_N_DBL) {
            mos_tcl12x_erro(interp, "expected integer but got \"%s\"", s);
            return TCL_ERROR;
        }
        if (n.k == MOS_N_INT) { TclBN_mp_init(v); bn_de_long(v, n.i); return TCL_OK; }
        *v = n.b;
        return TCL_OK;
    }
    mp_int *m = (mp_int *)o->internalRep.otherValuePtr;
    if (tomar && o->refCount <= 1) {
        Tcl_GetString(o);                                 /* fica o texto; a representação interna vai embora */
        *v = *m;
        m->dp = 0; m->used = m->alloc = 0;
        Tcl_Free((char *)m);
        o->internalRep.otherValuePtr = 0;
        o->typePtr = 0;
        return TCL_OK;
    }
    TclBN_mp_init_copy(v, m);
    return TCL_OK;
}
int Tcl_GetBignumFromObj(Tcl_Interp *interp, Tcl_Obj *o, mp_int *v) { return bn_de_obj(interp, o, v, 0); }
int Tcl_TakeBignumFromObj(Tcl_Interp *interp, Tcl_Obj *o, mp_int *v) { return bn_de_obj(interp, o, v, 1); }

/* parte inteira de um double, de qualquer tamanho */
int Tcl_InitBignumFromDouble(Tcl_Interp *interp, double d, mp_int *b) {
    if (d != d || d - d != 0) {                           /* NaN ou infinito */
        mos_tcl12x_erro(interp, "integer value too large to represent");
        if (interp) Tcl_SetErrorCode(interp, "ARITH", "IOVERFLOW", "integer value too large to represent", (char *)0);
        return TCL_ERROR;
    }
    TclBN_mp_init(b);
    double f = trunc(d), a = fabs(f);
    if (a < 1.0) return TCL_OK;
    int e;
    double m = frexp(a, &e);                              /* a = m * 2^e, 0.5 <= m < 1 */
    unsigned long mant = (unsigned long)ldexp(m, 53);
    bn_de_long(b, (long)mant);
    if (e > 53) TclBN_mp_mul_2d(b, e - 53, b);
    else if (e < 53) TclBN_mp_div_2d(b, 53 - e, b, 0);
    if (f < 0 && b->used) b->sign = MP_NEG;
    return TCL_OK;
}

/* ------------------------------------------------------------------ número de um objeto */
int mos_tcl12x_obj_num(Tcl_Obj *o, mos_tcl12x_num *n) {
    static Tcl_ObjType *ti, *td;
    if (!ti) { ti = Tcl_GetObjType("int"); td = Tcl_GetObjType("double"); }
    n->k = 0;
    if (o->typePtr && o->typePtr == ti) { n->k = MOS_N_INT; n->i = o->internalRep.longValue; return 1; }
    if (o->typePtr && o->typePtr == td) { n->k = MOS_N_DBL; n->d = o->internalRep.doubleValue; return 1; }
    if (o->typePtr == &g_tipo_big) {
        n->k = MOS_N_BIG;
        TclBN_mp_init_copy(&n->b, (mp_int *)o->internalRep.otherValuePtr);
        return 1;
    }
    int len;
    const char *s = Tcl_GetStringFromObj(o, &len);
    return mos_tcl12x_le_num(s, len, n);
}
Tcl_Obj *mos_tcl12x_num_obj(mos_tcl12x_num *n) {
    if (n->k == MOS_N_INT) return Tcl_NewWideIntObj(n->i);
    if (n->k == MOS_N_DBL) return Tcl_NewDoubleObj(n->d);
    Tcl_Obj *o = Tcl_NewBignumObj(&n->b);
    n->k = 0;
    return o;
}
