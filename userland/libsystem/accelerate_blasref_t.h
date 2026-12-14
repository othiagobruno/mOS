/*
 * mOS — molde do BLAS de referência do Accelerate (accelerate_blasref.c): o núcleo de um tipo.
 * Incluído quatro vezes, com P (s, d, c, z), T (elemento), R (real do elemento) e CPLX (0 ou 1) definidos.
 * Tudo em ordem de coluna, índices long, incrementos negativos como na referência (o vetor começa do fim).
 * Os modos de acesso a uma matriz: 0 = A, 1 = A^T, 2 = A^H, 3 = conj(A) sem transpor (o cblas em ordem de linha
 * cai nele). Código original do mOS (MIT).
 */

#define NM(x) XCAT3(bl_, P, x)

#if CPLX
# define RE(a) (__real__(a))
# define IM(a) (__imag__(a))
# define MK(r, i) __builtin_complex((R)(r), (R)(i))
# define CJ(a) MK(RE(a), -IM(a))
# define MUL(a, b) MK(RE(a) * RE(b) - IM(a) * IM(b), RE(a) * IM(b) + IM(a) * RE(b))
# define RS(r, a) MK((r) * RE(a), (r) * IM(a))
# define ABS1(a) (FABS(RE(a)) + FABS(IM(a)))
# define ISZ(a) (RE(a) == 0 && IM(a) == 0)
# define ISONE(a) (RE(a) == 1 && IM(a) == 0)
#else
# define RE(a) (a)
# define IM(a) ((R)0)
# define MK(r, i) ((R)(r))
# define CJ(a) (a)
# define MUL(a, b) ((a) * (b))
# define RS(r, a) ((r) * (a))
# define ABS1(a) FABS(a)
# define ISZ(a) ((a) == 0)
# define ISONE(a) ((a) == 1)
#endif

static inline T NM(div)(T a, T b) {
#if CPLX
    /* Smith: evita estouro em |b|^2 */
    R br = RE(b), bi = IM(b), r, d;
    if (FABS(br) >= FABS(bi)) {
        if (br == 0 && bi == 0) return MK(RE(a) / br, IM(a) / br);
        r = bi / br; d = br + bi * r;
        return MK((RE(a) + IM(a) * r) / d, (IM(a) - RE(a) * r) / d);
    }
    r = br / bi; d = bi + br * r;
    return MK((RE(a) * r + IM(a)) / d, (IM(a) * r - RE(a)) / d);
#else
    return a / b;
#endif
}

static inline T NM(op)(const T *A, long ld, long i, long j, int md) {
    switch (md) {
    case 0: return A[i + j * ld];
    case 1: return A[j + i * ld];
    case 2: return CJ(A[j + i * ld]);
    default: return CJ(A[i + j * ld]);
    }
}

/* ---------------------------------------------------------------- nível 1 */
static void NM(scal)(long n, T a, T *x, long inc) {
    if (n <= 0 || inc <= 0) return;
    for (long i = 0; i < n; i++) x[i * inc] = MUL(a, x[i * inc]);
}
static __attribute__((unused)) void NM(rscal)(long n, R a, T *x, long inc) {
    if (n <= 0 || inc <= 0) return;
    for (long i = 0; i < n; i++) x[i * inc] = RS(a, x[i * inc]);
}
static void NM(set)(long n, T a, T *x, long inc) {
    if (n <= 0) return;
    long px = bl_st(n, inc);
    for (long i = 0; i < n; i++) x[px + i * inc] = a;
}
static void NM(copy)(long n, const T *x, long ix, T *y, long iy) {
    if (n <= 0) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) y[py + i * iy] = x[px + i * ix];
}
static void NM(swap)(long n, T *x, long ix, T *y, long iy) {
    if (n <= 0) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) { T t = x[px + i * ix]; x[px + i * ix] = y[py + i * iy]; y[py + i * iy] = t; }
}
static void NM(axpy)(long n, T a, const T *x, long ix, T *y, long iy) {
    if (n <= 0 || ISZ(a)) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) y[py + i * iy] += MUL(a, x[px + i * ix]);
}
/* y = a x + b y (catlas_?axpby e ?axpby_) */
static void NM(axpby)(long n, T a, const T *x, long ix, T b, T *y, long iy) {
    if (n <= 0) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) {
        T v = ISZ(b) ? MK(0, 0) : MUL(b, y[py + i * iy]);
        y[py + i * iy] = v + MUL(a, x[px + i * ix]);
    }
}
/* soma de x_i y_i (cj: conjuga x) em precisão dupla */
static T NM(dot)(long n, const T *x, long ix, const T *y, long iy, int cj) {
    double sr = 0, si = 0;
    if (n <= 0) return MK(0, 0);
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) {
        T a = x[px + i * ix], b = y[py + i * iy];
        double ar = RE(a), ai = cj ? -(double)IM(a) : (double)IM(a), br = RE(b), bi = IM(b);
        sr += ar * br - ai * bi; si += ar * bi + ai * br;
    }
    (void)si;
    return MK(sr, si);
}
static R NM(asum)(long n, const T *x, long inc) {
    double s = 0;
    if (n <= 0 || inc <= 0) return 0;
    for (long i = 0; i < n; i++) s += ABS1(x[i * inc]);
    return (R)s;
}
/* norma 2 com escala (sem estouro), como o xNRM2 */
static R NM(nrm2)(long n, const T *x, long inc) {
    double scale = 0, ssq = 1;
    if (n <= 0 || inc <= 0) return 0;
    for (long i = 0; i < n; i++) {
        double v[2] = {RE(x[i * inc]), IM(x[i * inc])};
        for (int k = 0; k < 1 + CPLX; k++) {
            if (v[k] != 0) {
                double a = v[k] < 0 ? -v[k] : v[k];
                if (scale < a) { ssq = 1 + ssq * (scale / a) * (scale / a); scale = a; }
                else ssq += (a / scale) * (a / scale);
            }
        }
    }
    return (R)(scale * sqrt(ssq));
}
static long NM(iamax)(long n, const T *x, long inc) {
    if (n < 1 || inc <= 0) return 0;
    long k = 0; R m = ABS1(x[0]);
    for (long i = 1; i < n; i++) { R v = ABS1(x[i * inc]); if (v > m) { m = v; k = i; } }
    return k + 1;
}
/* rotação plana com c e s reais (srot, drot, csrot, zdrot) */
static void NM(rot)(long n, T *x, long ix, T *y, long iy, R c, R s) {
    if (n <= 0) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) {
        T a = x[px + i * ix], b = y[py + i * iy];
        x[px + i * ix] = RS(c, a) + RS(s, b);
        y[py + i * iy] = RS(c, b) - RS(s, a);
    }
}


#if CPLX
/* crotg/zrotg: c real, s complexo, como a referência clássica */
static void NM(rotgc)(T *a, T b, R *c, T *s) {
    R aa = HYPOT(RE(*a), IM(*a));
    if (aa == 0) { *c = 0; *s = MK(1, 0); *a = b; return; }
    R ab = HYPOT(RE(b), IM(b)), scale = aa + ab;
    R norm = scale * SQRT((aa / scale) * (aa / scale) + (ab / scale) * (ab / scale));
    T alpha = MK(RE(*a) / aa, IM(*a) / aa);
    *c = aa / norm;
    *s = RS((R)1 / norm, MUL(alpha, CJ(b)));
    *a = RS(norm, alpha);
}
#else
static void NM(rotgr)(T *a, T *b, T *c, T *s) {
    T aa = *a, bb = *b, roe = FABS(aa) > FABS(bb) ? aa : bb, scale = FABS(aa) + FABS(bb), r, z;
    if (scale == 0) { *c = 1; *s = 0; r = 0; z = 0; }
    else {
        r = scale * SQRT((aa / scale) * (aa / scale) + (bb / scale) * (bb / scale));
        if (roe < 0) r = -r;
        *c = aa / r; *s = bb / r; z = 1;
        if (FABS(aa) > FABS(bb)) z = *s;
        else if (*c != 0) z = 1 / *c;
    }
    *a = r; *b = z;
}
/* rotação modificada de Givens: p[0] = flag, p[1..4] = h11, h21, h12, h22 */
static void NM(rotm)(long n, T *x, long ix, T *y, long iy, const T *p) {
    T fl = p[0], h11, h12, h21, h22;
    if (n <= 0 || fl == -2) return;
    if (fl < 0) { h11 = p[1]; h21 = p[2]; h12 = p[3]; h22 = p[4]; }
    else if (fl == 0) { h11 = 1; h21 = p[2]; h12 = p[3]; h22 = 1; }
    else { h11 = p[1]; h21 = -1; h12 = 1; h22 = p[4]; }
    long px = bl_st(n, ix), py = bl_st(n, iy);
    for (long i = 0; i < n; i++) {
        T w = x[px + i * ix], z = y[py + i * iy];
        x[px + i * ix] = w * h11 + z * h12;
        y[py + i * iy] = w * h21 + z * h22;
    }
}
static void NM(rotmg)(T *d1, T *d2, T *x1, T y1, T *p) {
    const T gam = 4096, gsq = gam * gam, rgsq = 1 / gsq;
    T fl, h11 = 0, h12 = 0, h21 = 0, h22 = 0;
    if (*d1 < 0) { fl = -1; *d1 = 0; *d2 = 0; *x1 = 0; }
    else {
        T p2 = *d2 * y1;
        if (p2 == 0) { p[0] = -2; return; }
        T p1 = *d1 * *x1, q2 = p2 * y1, q1 = p1 * *x1;
        if (FABS(q1) > FABS(q2)) {
            h21 = -y1 / *x1; h12 = p2 / p1;
            T u = 1 - h12 * h21;
            if (u > 0) { fl = 0; *d1 /= u; *d2 /= u; *x1 *= u; }
            else { fl = -1; h11 = h12 = h21 = h22 = 0; *d1 = 0; *d2 = 0; *x1 = 0; }
        } else if (q2 < 0) {
            fl = -1; h11 = h12 = h21 = h22 = 0; *d1 = 0; *d2 = 0; *x1 = 0;
        } else {
            fl = 1; h11 = p1 / p2; h22 = *x1 / y1;
            T u = 1 + h11 * h22, t = *d2 / u;
            *d2 = *d1 / u; *d1 = t; *x1 = y1 * u;
        }
        if (*d1 != 0)
            while (*d1 <= rgsq || *d1 >= gsq) {
                if (fl == 0) { h11 = 1; h22 = 1; fl = -1; } else { h21 = -1; h12 = 1; fl = -1; }
                if (*d1 <= rgsq) { *d1 *= gsq; *x1 /= gam; h11 /= gam; h12 /= gam; }
                else { *d1 /= gsq; *x1 *= gam; h11 *= gam; h12 *= gam; }
            }
        if (*d2 != 0)
            while (FABS(*d2) <= rgsq || FABS(*d2) >= gsq) {
                if (fl == 0) { h11 = 1; h22 = 1; fl = -1; } else { h21 = -1; h12 = 1; fl = -1; }
                if (FABS(*d2) <= rgsq) { *d2 *= gsq; h21 /= gam; h22 /= gam; }
                else { *d2 /= gsq; h21 *= gam; h22 *= gam; }
            }
    }
    if (fl < 0) { p[1] = h11; p[2] = h21; p[3] = h12; p[4] = h22; }
    else if (fl == 0) { p[2] = h21; p[3] = h12; }
    else { p[1] = h11; p[4] = h22; }
    p[0] = fl;
}
#endif

/* ---------------------------------------------------------------- armazenamento triangular/simétrico */
/* kind 0: cheio (ld); 1: banda (k diagonais, ld); 2: empacotado. up: triângulo superior guardado. */
typedef struct { T *a; long ld, k, n; int kind, up; } NM(st_t);
static inline T *NM(sp)(const NM(st_t) *s, long i, long j) {
    if (s->kind == 0) return &s->a[i + j * s->ld];
    if (s->kind == 1) return s->up ? &s->a[s->k + i - j + j * s->ld] : &s->a[i - j + j * s->ld];
    return s->up ? &s->a[i + j * (j + 1) / 2] : &s->a[i + j * (2 * s->n - j - 1) / 2];
}
/* elemento (i, j) da matriz simétrica (herm: hermitiana) a partir do triângulo guardado */
static inline T NM(sget)(const NM(st_t) *s, long i, long j, int herm) {
    T v;
    if (s->up ? i <= j : i >= j) v = *NM(sp)(s, i, j);
    else { v = *NM(sp)(s, j, i); if (herm) v = CJ(v); }
    if (herm && i == j) v = MK(RE(v), 0);
    return v;
}
/* y = alpha S x + beta y; cja conjuga S (hemv em ordem de linha) */
static void NM(symv)(const NM(st_t) *s, long n, T alpha, const T *x, long ix, T beta, T *y, long iy, int herm, int cja) {
    if (n <= 0 || (ISZ(alpha) && ISONE(beta))) return;
    long px = bl_st(n, ix), py = bl_st(n, iy), k = s->kind == 1 ? s->k : n;
    for (long i = 0; i < n; i++) {
        T *yi = &y[py + i * iy];
        *yi = ISZ(beta) ? MK(0, 0) : MUL(beta, *yi);
    }
    if (ISZ(alpha)) return;
    for (long i = 0; i < n; i++) {
        long j0 = i - k < 0 ? 0 : i - k, j1 = i + k > n - 1 ? n - 1 : i + k;
        T acc = MK(0, 0);
        for (long j = j0; j <= j1; j++) {
            T v = NM(sget)(s, i, j, herm);
            if (cja) v = CJ(v);
            acc += MUL(v, x[px + j * ix]);
        }
        y[py + i * iy] += MUL(alpha, acc);
    }
}
/* elemento (i, j) de op(A) triangular: modo md sobre o triângulo guardado, unit = diagonal 1 */
static inline T NM(tget)(const NM(st_t) *s, long i, long j, int md, int unit) {
    if (i == j && unit) return MK(1, 0);
    T v = (md == 0 || md == 3) ? *NM(sp)(s, i, j) : *NM(sp)(s, j, i);
    return (md == 2 || md == 3) ? CJ(v) : v;
}
/* x = op(A) x */
static void NM(trmv)(const NM(st_t) *s, int md, int unit, long n, T *x, long ix) {
    if (n <= 0) return;
    long px = bl_st(n, ix), k = s->kind == 1 ? s->k : n;
    int eu = s->up ^ (md == 1 || md == 2);
    if (eu) {
        for (long i = 0; i < n; i++) {
            long j1 = i + k > n - 1 ? n - 1 : i + k;
            T acc = MK(0, 0);
            for (long j = i; j <= j1; j++) acc += MUL(NM(tget)(s, i, j, md, unit), x[px + j * ix]);
            x[px + i * ix] = acc;
        }
    } else {
        for (long i = n - 1; i >= 0; i--) {
            long j0 = i - k < 0 ? 0 : i - k;
            T acc = MK(0, 0);
            for (long j = j0; j <= i; j++) acc += MUL(NM(tget)(s, i, j, md, unit), x[px + j * ix]);
            x[px + i * ix] = acc;
        }
    }
}
/* resolve op(A) x = b no lugar */
static void NM(trsv)(const NM(st_t) *s, int md, int unit, long n, T *x, long ix) {
    if (n <= 0) return;
    long px = bl_st(n, ix), k = s->kind == 1 ? s->k : n;
    int eu = s->up ^ (md == 1 || md == 2);
    if (eu) {
        for (long i = n - 1; i >= 0; i--) {
            long j1 = i + k > n - 1 ? n - 1 : i + k;
            T acc = x[px + i * ix];
            for (long j = i + 1; j <= j1; j++) acc -= MUL(NM(tget)(s, i, j, md, 0), x[px + j * ix]);
            x[px + i * ix] = unit ? acc : NM(div)(acc, NM(tget)(s, i, i, md, 0));
        }
    } else {
        for (long i = 0; i < n; i++) {
            long j0 = i - k < 0 ? 0 : i - k;
            T acc = x[px + i * ix];
            for (long j = j0; j < i; j++) acc -= MUL(NM(tget)(s, i, j, md, 0), x[px + j * ix]);
            x[px + i * ix] = unit ? acc : NM(div)(acc, NM(tget)(s, i, i, md, 0));
        }
    }
}

/* ---------------------------------------------------------------- nível 2 */
/* y = alpha op(A) x + beta y; A m x n */
static void NM(gemv)(int md, long m, long n, T alpha, const T *A, long lda, const T *x, long ix, T beta, T *y, long iy) {
    if (m <= 0 || n <= 0 || (ISZ(alpha) && ISONE(beta))) return;
    int nt = md == 0 || md == 3;
    long lx = nt ? n : m, ly = nt ? m : n;
    long px = bl_st(lx, ix), py = bl_st(ly, iy);
    for (long i = 0; i < ly; i++) { T *v = &y[py + i * iy]; *v = ISZ(beta) ? MK(0, 0) : MUL(beta, *v); }
    if (ISZ(alpha)) return;
    if (nt) {
        for (long j = 0; j < n; j++) {
            T t = MUL(alpha, x[px + j * ix]);
            if (ISZ(t)) continue;
            const T *c = &A[j * lda];
            if (md == 0) for (long i = 0; i < m; i++) y[py + i * iy] += MUL(c[i], t);
            else for (long i = 0; i < m; i++) y[py + i * iy] += MUL(CJ(c[i]), t);
        }
    } else {
        for (long j = 0; j < n; j++) {
            const T *c = &A[j * lda];
            T acc = MK(0, 0);
            if (md == 1) for (long i = 0; i < m; i++) acc += MUL(c[i], x[px + i * ix]);
            else for (long i = 0; i < m; i++) acc += MUL(CJ(c[i]), x[px + i * ix]);
            y[py + j * iy] += MUL(alpha, acc);
        }
    }
}
/* banda geral: A(i, j) em A[ku + i - j + j lda] */
static void NM(gbmv)(int md, long m, long n, long kl, long ku, T alpha, const T *A, long lda, const T *x, long ix,
                     T beta, T *y, long iy) {
    if (m <= 0 || n <= 0 || (ISZ(alpha) && ISONE(beta))) return;
    int nt = md == 0 || md == 3, cj = md == 2 || md == 3;
    long lx = nt ? n : m, ly = nt ? m : n;
    long px = bl_st(lx, ix), py = bl_st(ly, iy);
    for (long i = 0; i < ly; i++) { T *v = &y[py + i * iy]; *v = ISZ(beta) ? MK(0, 0) : MUL(beta, *v); }
    if (ISZ(alpha)) return;
    for (long j = 0; j < n; j++) {
        long i0 = j - ku < 0 ? 0 : j - ku, i1 = j + kl > m - 1 ? m - 1 : j + kl;
        if (nt) {
            T t = MUL(alpha, x[px + j * ix]);
            for (long i = i0; i <= i1; i++) { T a = A[ku + i - j + j * lda]; y[py + i * iy] += MUL(cj ? CJ(a) : a, t); }
        } else {
            T acc = MK(0, 0);
            for (long i = i0; i <= i1; i++) { T a = A[ku + i - j + j * lda]; acc += MUL(cj ? CJ(a) : a, x[px + i * ix]); }
            y[py + j * iy] += MUL(alpha, acc);
        }
    }
}
/* A += alpha x y^T (cjx/cjy conjugam os vetores) */
static void NM(ger)(long m, long n, T alpha, const T *x, long ix, const T *y, long iy, T *A, long lda, int cjx, int cjy) {
    if (m <= 0 || n <= 0 || ISZ(alpha)) return;
    long px = bl_st(m, ix), py = bl_st(n, iy);
    for (long j = 0; j < n; j++) {
        T yj = y[py + j * iy];
        T t = MUL(alpha, cjy ? CJ(yj) : yj);
        if (ISZ(t)) continue;
        for (long i = 0; i < m; i++) { T xi = x[px + i * ix]; A[i + j * lda] += MUL(cjx ? CJ(xi) : xi, t); }
    }
}
/* A += alpha x x' (her: x x^H com alpha real), no triângulo guardado (cheio ou empacotado) */
static void NM(syr)(const NM(st_t) *s, long n, T alpha, const T *x, long ix, int herm, int cjx) {
    if (n <= 0 || ISZ(alpha)) return;
    long px = bl_st(n, ix);
    for (long j = 0; j < n; j++) {
        T xj = x[px + j * ix]; if (cjx) xj = CJ(xj);
        T t = MUL(alpha, herm ? CJ(xj) : xj);
        long i0 = s->up ? 0 : j, i1 = s->up ? j : n - 1;
        for (long i = i0; i <= i1; i++) {
            T xi = x[px + i * ix]; if (cjx) xi = CJ(xi);
            T *a = NM(sp)(s, i, j);
            *a += MUL(xi, t);
            if (herm && i == j) *a = MK(RE(*a), 0);
        }
    }
}
/* A += alpha x y' + alpha' y x' (her2: y^H, conj(alpha), x^H) */
static void NM(syr2)(const NM(st_t) *s, long n, T alpha, const T *x, long ix, const T *y, long iy, int herm, int cj) {
    if (n <= 0 || ISZ(alpha)) return;
    long px = bl_st(n, ix), py = bl_st(n, iy);
    T alpha2 = herm ? CJ(alpha) : alpha;
    for (long j = 0; j < n; j++) {
        T xj = x[px + j * ix], yj = y[py + j * iy];
        if (cj) { xj = CJ(xj); yj = CJ(yj); }
        T t1 = MUL(alpha, herm ? CJ(yj) : yj), t2 = MUL(alpha2, herm ? CJ(xj) : xj);
        long i0 = s->up ? 0 : j, i1 = s->up ? j : n - 1;
        for (long i = i0; i <= i1; i++) {
            T xi = x[px + i * ix], yi = y[py + i * iy];
            if (cj) { xi = CJ(xi); yi = CJ(yi); }
            T *a = NM(sp)(s, i, j);
            *a += MUL(xi, t1) + MUL(yi, t2);
            if (herm && i == j) *a = MK(RE(*a), 0);
        }
    }
}

/* ---------------------------------------------------------------- nível 3 */
static void NM(scalm)(long m, long n, T beta, T *C, long ldc) {
    if (ISONE(beta)) return;
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) C[i + j * ldc] = ISZ(beta) ? MK(0, 0) : MUL(beta, C[i + j * ldc]);
}
/* C = alpha op(A) op(B) + beta C */
static void NM(gemm)(int ma, int mb, long m, long n, long k, T alpha, const T *A, long lda, const T *B, long ldb,
                     T beta, T *C, long ldc) {
    if (m <= 0 || n <= 0 || ((ISZ(alpha) || k <= 0) && ISONE(beta))) return;
    NM(scalm)(m, n, beta, C, ldc);
    if (ISZ(alpha) || k <= 0) return;
    if (ma == 0 || ma == 3) {
        for (long j = 0; j < n; j++) {
            T *c = &C[j * ldc];
            for (long l = 0; l < k; l++) {
                T t = MUL(alpha, NM(op)(B, ldb, l, j, mb));
                if (ISZ(t)) continue;
                const T *a = &A[l * lda];
                if (ma == 0) for (long i = 0; i < m; i++) c[i] += MUL(a[i], t);
                else for (long i = 0; i < m; i++) c[i] += MUL(CJ(a[i]), t);
            }
        }
    } else {
        for (long j = 0; j < n; j++)
            for (long i = 0; i < m; i++) {
                const T *a = &A[i * lda];
                T acc = MK(0, 0);
                if (ma == 1) for (long l = 0; l < k; l++) acc += MUL(a[l], NM(op)(B, ldb, l, j, mb));
                else for (long l = 0; l < k; l++) acc += MUL(CJ(a[l]), NM(op)(B, ldb, l, j, mb));
                C[i + j * ldc] += MUL(alpha, acc);
            }
    }
}
/* C = alpha S B + beta C (esq.) ou alpha B S + beta C (dir.); S simétrica ou hermitiana */
static void NM(symm)(int left, int up, long m, long n, T alpha, const T *A, long lda, const T *B, long ldb, T beta,
                     T *C, long ldc, int herm) {
    if (m <= 0 || n <= 0 || (ISZ(alpha) && ISONE(beta))) return;
    NM(st_t) s = {(T *)A, lda, 0, 0, 0, up};
    NM(scalm)(m, n, beta, C, ldc);
    if (ISZ(alpha)) return;
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            T acc = MK(0, 0);
            if (left) for (long l = 0; l < m; l++) acc += MUL(NM(sget)(&s, i, l, herm), B[l + j * ldb]);
            else for (long l = 0; l < n; l++) acc += MUL(B[i + l * ldb], NM(sget)(&s, l, j, herm));
            C[i + j * ldc] += MUL(alpha, acc);
        }
}
/* C = alpha A A' + beta C (tr = 0) ou alpha A' A + beta C, só no triângulo up; herm usa ^H, alpha e beta reais */
static void NM(syrk)(int up, int tr, long n, long k, T alpha, const T *A, long lda, T beta, T *C, long ldc, int herm) {
    if (n <= 0 || ((ISZ(alpha) || k <= 0) && ISONE(beta) && !herm)) return;
    for (long j = 0; j < n; j++) {
        long i0 = up ? 0 : j, i1 = up ? j : n - 1;
        for (long i = i0; i <= i1; i++) {
            T acc = MK(0, 0);
            if (!ISZ(alpha))
                for (long l = 0; l < k; l++) {
                    T a = tr ? A[l + i * lda] : A[i + l * lda], b = tr ? A[l + j * lda] : A[j + l * lda];
                    if (herm) { if (tr) a = CJ(a); else b = CJ(b); }
                    acc += MUL(a, b);
                }
            T *c = &C[i + j * ldc];
            T old = ISZ(beta) ? MK(0, 0) : MUL(beta, *c);
            *c = old + MUL(alpha, acc);
            if (herm && i == j) *c = MK(RE(*c), 0);
        }
    }
}
/* C = alpha A B' + alpha' B A' + beta C (tr = 0) ou com A' B + B' A; herm: ^H e conj(alpha) */
static void NM(syr2k)(int up, int tr, long n, long k, T alpha, const T *A, long lda, const T *B, long ldb, T beta,
                      T *C, long ldc, int herm) {
    if (n <= 0 || ((ISZ(alpha) || k <= 0) && ISONE(beta) && !herm)) return;
    T alpha2 = herm ? CJ(alpha) : alpha;
    for (long j = 0; j < n; j++) {
        long i0 = up ? 0 : j, i1 = up ? j : n - 1;
        for (long i = i0; i <= i1; i++) {
            T s1 = MK(0, 0), s2 = MK(0, 0);
            if (!ISZ(alpha))
                for (long l = 0; l < k; l++) {
                    T ai = tr ? A[l + i * lda] : A[i + l * lda], bj = tr ? B[l + j * ldb] : B[j + l * ldb];
                    T bi = tr ? B[l + i * ldb] : B[i + l * ldb], aj = tr ? A[l + j * lda] : A[j + l * lda];
                    if (herm) { if (tr) { ai = CJ(ai); bi = CJ(bi); } else { bj = CJ(bj); aj = CJ(aj); } }
                    s1 += MUL(ai, bj); s2 += MUL(bi, aj);
                }
            T *c = &C[i + j * ldc];
            T old = ISZ(beta) ? MK(0, 0) : MUL(beta, *c);
            *c = old + MUL(alpha, s1) + MUL(alpha2, s2);
            if (herm && i == j) *c = MK(RE(*c), 0);
        }
    }
}
/* B = alpha op(A) B (esq.) ou alpha B op(A) (dir.); solve: op(A) X = alpha B ou X op(A) = alpha B */
static const int NM(mdt)[4] = {1, 0, 3, 2};   /* op(A)^T expresso como modo */
static void NM(trmm)(int left, int up, int md, int unit, long m, long n, T alpha, const T *A, long lda, T *B, long ldb,
                     int solve) {
    if (m <= 0 || n <= 0) return;
    if (ISZ(alpha)) { NM(scalm)(m, n, alpha, B, ldb); return; }
    NM(st_t) s = {(T *)A, lda, 0, left ? m : n, 0, up};
    if (left) {
        for (long j = 0; j < n; j++) {
            T *b = &B[j * ldb];
            if (solve) { if (!ISONE(alpha)) for (long i = 0; i < m; i++) b[i] = MUL(alpha, b[i]); NM(trsv)(&s, md, unit, m, b, 1); }
            else { NM(trmv)(&s, md, unit, m, b, 1); if (!ISONE(alpha)) for (long i = 0; i < m; i++) b[i] = MUL(alpha, b[i]); }
        }
    } else {
        int mt = NM(mdt)[md];
        for (long i = 0; i < m; i++) {
            T *b = &B[i];
            if (solve) { if (!ISONE(alpha)) for (long j = 0; j < n; j++) b[j * ldb] = MUL(alpha, b[j * ldb]); NM(trsv)(&s, mt, unit, n, b, ldb); }
            else { NM(trmv)(&s, mt, unit, n, b, ldb); if (!ISONE(alpha)) for (long j = 0; j < n; j++) b[j * ldb] = MUL(alpha, b[j * ldb]); }
        }
    }
}
/* C = alpha op(A) + beta op(B) (appleblas_?geadd), m x n */
static __attribute__((unused)) void NM(geadd)(int ma, int mb, long m, long n, T alpha, const T *A, long lda, T beta, const T *B, long ldb,
                      T *C, long ldc) {
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            T v = ISZ(alpha) ? MK(0, 0) : MUL(alpha, NM(op)(A, lda, i, j, ma));
            if (!ISZ(beta)) v += MUL(beta, NM(op)(B, ldb, i, j, mb));
            C[i + j * ldc] = v;
        }
}

#undef NM
#undef RE
#undef IM
#undef MK
#undef CJ
#undef MUL
#undef RS
#undef ABS1
#undef ISZ
#undef ISONE
