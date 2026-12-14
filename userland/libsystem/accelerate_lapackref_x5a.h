/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 5, parte A: auxiliares.
 *
 * xLADIV1/xLADIV2, xMAXLOC, xLARF1F/xLARF1L, xLA_GEAMV/GBAMV/SYAMV/HEAMV, xLA_xxRCOND (Skeel, com o mesmo
 * estimador xLACN2 da referência sobre o operador exato), xLA_xxRPVGRW, xLA_LIN_BERR, xSYEQUB/xHEEQUB,
 * xSYCONV, xLAIC1, xLABRD, xLAHR2, xLAHRD, xLATRD, xLATRS/xLATBS/xLATPS/xLATRS3.
 *
 * Seguem a semântica documentada da referência, escritas do zero. Contas em double (s/c arredondam na
 * saída): o último bit de um resultado em float pode diferir do Accelerate.
 */

/* ---------------------------------------------------------------- utilidades da onda 5 */
#define XEN(nm, pos) do { la_xe(k, nm, pos, (iv){0, w}); } while (0)
static double x5_sgn(double a, double b) { return b >= 0 ? fabs(a) : -fabs(a); }
/* y = alpha op(A) x + beta y, op por md (0 N, 1 T, 2 C); x e y com passo */
static void x5_gemv(int md, long m, long n, cd alpha, const cd *A, long lda, const cd *x, long ix, cd beta, cd *y, long iy) {
    long ly = md == 0 ? m : n, lx = md == 0 ? n : m;
    for (long i = 0; i < ly; i++) {
        cd s = 0;
        for (long j = 0; j < lx; j++) {
            cd aij = md == 0 ? A[i + j * lda] : md == 1 ? A[j + i * lda] : ccj(A[j + i * lda]);
            s += cmul(aij, x[j * ix]);
        }
        y[i * iy] = (cz(beta) ? 0 : cmul(beta, y[i * iy])) + cmul(alpha, s);
    }
}
/* x = op(T) x, T n x n triangular (up), unit */
static void x5_trmv(int up, int md, int unit, long n, const cd *T, long ldt, cd *x, long ix) {
    cd *t = zal(n);
    if (!t) return;
    for (long i = 0; i < n; i++) t[i] = x[i * ix];
    ztrmm_l(up, md, unit, n, 1, T, ldt, t, n);
    for (long i = 0; i < n; i++) x[i * ix] = t[i];
    free(t);
}
static cd x5_dotc(long n, const cd *x, long ix, const cd *y, long iy) {   /* sum conj(x) y */
    cd s = 0;
    for (long i = 0; i < n; i++) s += cmul(ccj(x[i * ix]), y[i * iy]);
    return s;
}
/* arredonda para o tipo (float em s/c) */
static double x5_fr(int k, double v) { return KFLT(k) ? (double)(float)v : v; }

/* ---------------------------------------------------------------- xLADIV1 / xLADIV2 (reais) */
/* contas no tipo: em s cada operação arredonda para float, como a referência */
#define X5_F(v) (flt ? (double)(float)(v) : (v))
static double x5_ladiv2(int flt, double a, double b, double c, double d, double r, double t) {
    if (r != 0) {
        double br = X5_F(b * r);
        if (br != 0) return X5_F(X5_F(a + br) * t);
        return X5_F(X5_F(a * t) + X5_F(X5_F(b * t) * r));
    }
    return X5_F(X5_F(a + X5_F(d * X5_F(b / c))) * t);
}
/* (a, b, c, d, r, t) */
static double g_ladiv2(int k, int w, void **a) {
    int flt = KFLT(k);
    return x5_ladiv2(flt, NR(0), NR(1), NR(2), NR(3), NR(4), NR(5));
}
/* (a, b, c, d, p, q): a é negado na saída, como na referência */
static void g_ladiv1(int k, int w, void **a) {
    int flt = KFLT(k);
    double A = NR(0), B = NR(1), C = NR(2), D = NR(3);
    double r = X5_F(D / C), t = X5_F(1 / X5_F(C + X5_F(D * r)));
    double p = x5_ladiv2(flt, A, B, C, D, r, t);
    A = -A;
    double q = x5_ladiv2(flt, B, A, C, D, r, t);
    srl(k, a[0], 0, A); srl(k, a[4], 0, p); srl(k, a[5], 0, q);
}

/* xMAXLOC (a, dimm): primeiro índice (base 1) do maior elemento */
static long g_maxloc(int k, int w, void **a) {
    long n = NI(1), r = 1;
    if (n < 1) return 1;
    double m = grl(k, a[0], 0);
    for (long i = 1; i < n; i++) { double v = grl(k, a[0], i); if (m < v) { m = v; r = i + 1; } }
    return r;
}

/* ---------------------------------------------------------------- xLARF1F / xLARF1L */
/* (side, m, n, v, incv, tau, c, ldc, work): v(1) = 1 (1F) ou v(último) = 1 (1L) implícito */
static void g_larf1_(int k, int w, void **a, int last) {
    int left = CH(0) == 'L';
    long m = NI(1), n = NI(2), inc = NI(4), ldc = NI(7), lv = left ? m : n;
    cd tau = NC(5);
    if (lv <= 0 || m <= 0 || n <= 0 || cz(tau)) return;
    cd *v = x3_ldvs(k, a[3], lv, inc), *C = ldm(k, a[6], ldc, m, n);
    if (v && C) {
        v[last ? lv - 1 : 0] = 1;
        if (left) larf_l(m, n, v, 1, tau, C, m); else larf_r(m, n, v, 1, tau, C, m);
        stm(k, a[6], ldc, C, m, n);
    }
    free(v); free(C);
}
static void g_larf1f(int k, int w, void **a) { g_larf1_(k, w, a, 0); }
static void g_larf1l(int k, int w, void **a) { g_larf1_(k, w, a, 1); }

/* ---------------------------------------------------------------- xLA_GEAMV / GBAMV / SYAMV / HEAMV */
/* y = alpha |op(A)| |x| + beta |y| (|.| = |re| + |im| no complexo), com o "zero simbólico" da referência */
static double x5_ab(int k, cd v) { return KCPLX(k) ? cab1(v) : fabs(CR(v)); }
typedef struct { int tipo; long m, n, kl, ku, ld; const void *a; int up; } x5_amv;
static double x5_amv_el(int k, const x5_amv *s, long i, long j, int *ok) {   /* |op(A)(i, j)| */
    *ok = 1;
    if (s->tipo == 0) return x5_ab(k, gel(k, s->a, i + j * s->ld));
    if (s->tipo == 1) {                                  /* banda: AB(ku + i - j, j) */
        if (i - j > s->kl || j - i > s->ku) { *ok = 0; return 0; }
        return x5_ab(k, gel(k, s->a, s->ku + i - j + j * s->ld));
    }
    long r = i, c = j;                                   /* simétrica: lê o triângulo guardado */
    if (s->up ? r > c : r < c) { r = j; c = i; }
    return x5_ab(k, gel(k, s->a, r + c * s->ld));
}
static void x5_amv_run(int k, const x5_amv *s, int tr, double alpha, const void *px, long incx, double beta, void *py, long incy) {
    long ly = tr ? s->n : s->m, lx = tr ? s->m : s->n;
    double safe1 = (s->n + 1) * sfmk(k);
    if (s->tipo == 2) safe1 = (s->n + 1) * sfmk(k);
    long kx = incx > 0 ? 0 : -(lx - 1) * incx, ky = incy > 0 ? 0 : -(ly - 1) * incy;
    for (long i = 0; i < ly; i++) {
        long oy = ky + i * incy;
        double y = grl(k, py, oy);
        int sz;
        if (beta == 0) { sz = 1; y = 0; }
        else if (y == 0) sz = 1;
        else { sz = 0; y = beta * fabs(y); }
        if (alpha != 0)
            for (long j = 0; j < lx; j++) {
                int ok;
                double t = tr ? x5_amv_el(k, s, j, i, &ok) : x5_amv_el(k, s, i, j, &ok);
                if (!ok) continue;
                double xa = x5_ab(k, gel(k, px, kx + j * incx));
                sz = sz && (xa == 0 || t == 0);
                y += alpha * xa * t;
            }
        if (!sz) y += x5_sgn(safe1, y);
        srl(k, py, oy, y);
    }
}
static int x5_trint(long t) { return t == 111 ? 0 : (t == 112 || t == 113) ? 1 : -1; }
/* (trans, m, n, alpha, a, lda, x, incx, beta, y, incy) */
static void g_la_geamv(int k, int w, void **a) {
    long t = NI(0), m = NI(1), n = NI(2), lda = NI(5), incx = NI(7), incy = NI(10);
    int tr = x5_trint(t), e = 0;
    if (tr < 0) e = 1; else if (m < 0) e = 2; else if (n < 0) e = 3; else if (lda < MAX(1, m)) e = 6;
    else if (incx == 0) e = 8; else if (incy == 0) e = 11;
    if (e) { XEN("LA_GEAMV", e); return; }
    double al = NR(3), be = NR(8);
    if (m == 0 || n == 0 || (al == 0 && be == 1)) return;
    x5_amv s = {0, m, n, 0, 0, lda, a[4], 0};
    x5_amv_run(k, &s, tr, al, a[6], incx, be, a[9], incy);
}
/* (trans, m, n, kl, ku, alpha, ab, ldab, x, incx, beta, y, incy) */
static void g_la_gbamv(int k, int w, void **a) {
    long t = NI(0), m = NI(1), n = NI(2), kl = NI(3), ku = NI(4), ld = NI(7), incx = NI(9), incy = NI(12);
    int tr = x5_trint(t), e = 0;
    if (tr < 0) e = 1; else if (m < 0) e = 2; else if (n < 0) e = 3; else if (kl < 0 || kl > m - 1) e = 4;
    else if (ku < 0 || ku > n - 1) e = 5; else if (ld < kl + ku + 1) e = 6; else if (incx == 0) e = 8; else if (incy == 0) e = 11;
    if (e) { XEN("LA_GBAMV", e); return; }
    double al = NR(5), be = NR(10);
    if (m == 0 || n == 0 || (al == 0 && be == 1)) return;
    x5_amv s = {1, m, n, kl, ku, ld, a[6], 0};
    x5_amv_run(k, &s, tr, al, a[8], incx, be, a[11], incy);
}
/* (uplo, n, alpha, a, lda, x, incx, beta, y, incy): uplo = 121 (superior) ou 122 (inferior) */
static void g_la_syamv(int k, int w, void **a) {
    long u = NI(0), n = NI(1), lda = NI(4), incx = NI(6), incy = NI(9);
    int e = 0;
    if (u != 121 && u != 122) e = 1; else if (n < 0) e = 2; else if (lda < MAX(1, n)) e = 5;
    else if (incx == 0) e = 7; else if (incy == 0) e = 10;
    if (e) { XEN(KCPLX(k) && 0 ? "LA_HEAMV" : "LA_SYAMV", e); return; }
    double al = NR(2), be = NR(7);
    if (n == 0 || (al == 0 && be == 1)) return;
    x5_amv s = {2, n, n, 0, 0, lda, a[3], u == 121};
    x5_amv_run(k, &s, 0, al, a[5], incx, be, a[8], incy);
}
static void g_la_heamv(int k, int w, void **a) { g_la_syamv(k, w, a); }

/* ---------------------------------------------------------------- xLA_xxRCOND (condição de Skeel) */
/* operador M = D^-1 inv(op(A)) R (kase 2) e M^T (kase 1), como os laços da referência sobre o xLACN2 */
typedef struct {
    int k, fam, md, mdt, up, herm; long n, kl, ku;
    cd *F; long ldf; long *pv;
    double *R; cd *D; int dmode;      /* dmode: 0 nada, 1 divide por D, 2 multiplica por D (D real ou complexo) */
} x5_rc;
static void x5_rc_solve(x5_rc *c, int md, cd *x) {
    long n = c->n;
    switch (c->fam) {
    case 0: lin_getrs(md, n, 1, c->F, c->ldf, c->pv, x, n); break;
    case 1: lin_gbtrs(md, n, c->kl, c->ku, 1, c->F, c->ldf, c->pv, x, n); break;
    case 2: lin_potrs(c->up, n, 1, c->F, c->ldf, x, n); break;
    default: lin_sytrs(c->up, n, 1, c->F, c->ldf, c->pv, x, n, c->herm); break;
    }
}
static void x5_rc_d(x5_rc *c, cd *x, int conj) {
    if (!c->dmode) return;
    for (long i = 0; i < c->n; i++) {
        cd d = conj ? ccj(c->D[i]) : c->D[i];
        x[i] = c->dmode == 1 ? cdv(x[i], d) : cmul(x[i], d);
    }
}
static void x5_rc_op(void *c_, int kase, cd *x) {
    x5_rc *c = c_;
    if (kase == 2) {
        for (long i = 0; i < c->n; i++) x[i] = csc(c->R[i], x[i]);
        x5_rc_solve(c, c->md, x);
        x5_rc_d(c, x, 0);
    } else {
        x5_rc_d(c, x, 1);
        x5_rc_solve(c, c->mdt, x);
        for (long i = 0; i < c->n; i++) x[i] = csc(c->R[i], x[i]);
    }
}
/* fam: 0 GE, 1 GB, 2 PO, 3 SY, 4 HE. sc: 0 nenhum, 1 = op(A) diag(c) (real), -1 = op(A) inv(diag(c)), 2 = op(A) diag(x)
 * (complexo). Devolve 1 / estimativa. */
static double x5_rcond(int k, int fam, int tr, int up, long n, long kl, long ku, const void *pa, long lda, const void *paf,
                       long ldaf, const void *ppiv, int w, int sc, const void *pc) {
    if (n == 0) return 1;
    x5_rc c = {k, fam, 0, 0, up, fam == 4, n, kl, ku, 0, 0, 0, 0, 0, 0};
    int cp = KCPLX(k);
    if (fam <= 1) {
        c.md = tr ? (cp ? 2 : 1) : 0;
        c.mdt = tr ? 0 : (cp ? 2 : 1);
    }
    long nf = fam == 1 ? 2 * kl + ku + 1 : n;
    c.F = ldm(k, paf, ldaf, nf, n); c.ldf = nf;
    c.pv = fam == 2 ? lal(1) : ldpiv((iv){(void *)ppiv, w}, n);
    c.R = ral(n); c.D = zal(n);
    double r = 0;
    if (c.F && c.pv && c.R && c.D) {
        if (sc == 1 || sc == -1) for (long i = 0; i < n; i++) c.D[i] = CM(grl(k, pc, i), 0);
        else if (sc == 2) for (long i = 0; i < n; i++) c.D[i] = gel(k, pc, i);
        /* sc = 1: R = |A| c, divide por c; sc = -1: R = |A| / c, multiplica por c; sc = 2: R = |A x|, divide por x */
        c.dmode = sc == 1 ? 1 : sc == -1 ? 2 : sc == 2 ? 1 : 0;
        for (long i = 0; i < n; i++) {
            double t = 0;
            for (long j = 0; j < n; j++) {
                long r0 = tr ? j : i, c0 = tr ? i : j;
                cd v;
                if (fam == 1) {
                    if (i - j > kl || j - i > ku) continue;
                    /* como a referência: sem transposição AB(KU+1+I-J, J); transposta AB(KL+1-I+J, I) */
                    v = tr ? gel(k, pa, kl - i + j + i * lda) : gel(k, pa, ku + i - j + j * lda);
                } else if (fam >= 2) {
                    long rr = r0, cc = c0;
                    if (up ? rr > cc : rr < cc) { rr = c0; cc = r0; }
                    v = gel(k, pa, rr + cc * lda);
                } else v = gel(k, pa, r0 + c0 * lda);
                if (sc == 1) t += x5_ab(k, cmul(v, c.D[j]));
                else if (sc == -1) t += cp ? x5_ab(k, v) / CR(c.D[j]) : x5_ab(k, cdv(v, c.D[j]));
                else if (sc == 2) t += x5_ab(k, cmul(v, c.D[j]));
                else t += x5_ab(k, v);
            }
            c.R[i] = t;
        }
        double est = est_norm1(cp, n, x5_rc_op, &c);
        r = est != 0 ? 1 / est : 0;
    }
    free(c.F); free(c.pv); free(c.R); free(c.D);
    return r;
}
static int x5_trc(int t) { return t == 'N' ? 0 : (t == 'T' || t == 'C') ? 1 : -1; }
/* real: (trans, n, a, lda, af, ldaf, ipiv, cmode, c, info, work, iwork) */
static double g_la_gercond(int k, int w, void **a) {
    INF(9);
    int tr = x5_trc(CH(0));
    long n = NI(1), lda = NI(3), ldaf = NI(5);
    CK0(tr < 0, "LA_GERCOND", 1); CK0(n < 0, "LA_GERCOND", 2); CK0(lda < MAX(1, n), "LA_GERCOND", 4); CK0(ldaf < MAX(1, n), "LA_GERCOND", 6);
    long cm = NI(7);
    return x5_rcond(k, 0, tr, 0, n, 0, 0, a[2], lda, a[4], ldaf, a[6], w, cm == 1 ? 1 : cm == -1 ? -1 : 0, a[8]);
}
/* complexo _c: (trans, n, a, lda, af, ldaf, ipiv, c, capply, info, work, rwork); _x: (..., ipiv, x, info, ...) */
static double g_la_gercond_c(int k, int w, void **a) {
    INF(9);
    int tr = x5_trc(CH(0));
    long n = NI(1), lda = NI(3), ldaf = NI(5);
    CK0(tr < 0, "LA_GERCOND_C", 1); CK0(n < 0, "LA_GERCOND_C", 2); CK0(lda < MAX(1, n), "LA_GERCOND_C", 4); CK0(ldaf < MAX(1, n), "LA_GERCOND_C", 6);
    int cap = a[8] && *(const int *)a[8];
    return x5_rcond(k, 0, tr, 0, n, 0, 0, a[2], lda, a[4], ldaf, a[6], w, cap ? -1 : 0, a[7]);
}
static double g_la_gercond_x(int k, int w, void **a) {
    INF(8);
    int tr = x5_trc(CH(0));
    long n = NI(1), lda = NI(3), ldaf = NI(5);
    CK0(tr < 0, "LA_GERCOND_X", 1); CK0(n < 0, "LA_GERCOND_X", 2); CK0(lda < MAX(1, n), "LA_GERCOND_X", 4); CK0(ldaf < MAX(1, n), "LA_GERCOND_X", 6);
    return x5_rcond(k, 0, tr, 0, n, 0, 0, a[2], lda, a[4], ldaf, a[6], w, 2, a[7]);
}
/* banda real: (trans, n, kl, ku, ab, ldab, afb, ldafb, ipiv, cmode, c, info, work, iwork) */
static double g_la_gbrcond(int k, int w, void **a) {
    INF(11);
    int tr = x5_trc(CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5), ldafb = NI(7);
    CK0(tr < 0, "LA_GBRCOND", 1); CK0(n < 0, "LA_GBRCOND", 2); CK0(kl < 0 || kl > n - 1, "LA_GBRCOND", 3);
    CK0(ku < 0 || ku > n - 1, "LA_GBRCOND", 4); CK0(ldab < kl + ku + 1, "LA_GBRCOND", 6); CK0(ldafb < 2 * kl + ku + 1, "LA_GBRCOND", 8);
    long cm = NI(9);
    return x5_rcond(k, 1, tr, 0, n, kl, ku, a[4], ldab, a[6], ldafb, a[8], w, cm == 1 ? 1 : cm == -1 ? -1 : 0, a[10]);
}
static double g_la_gbrcond_c(int k, int w, void **a) {
    INF(11);
    int tr = x5_trc(CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5), ldafb = NI(7);
    CK0(tr < 0, "LA_GBRCOND_C", 1); CK0(n < 0, "LA_GBRCOND_C", 2); CK0(kl < 0 || kl > n - 1, "LA_GBRCOND_C", 3);
    CK0(ku < 0 || ku > n - 1, "LA_GBRCOND_C", 4); CK0(ldab < kl + ku + 1, "LA_GBRCOND_C", 6); CK0(ldafb < 2 * kl + ku + 1, "LA_GBRCOND_C", 8);
    int cap = a[10] && *(const int *)a[10];
    return x5_rcond(k, 1, tr, 0, n, kl, ku, a[4], ldab, a[6], ldafb, a[8], w, cap ? -1 : 0, a[9]);
}
static double g_la_gbrcond_x(int k, int w, void **a) {
    INF(10);
    int tr = x5_trc(CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5), ldafb = NI(7);
    CK0(tr < 0, "LA_GBRCOND_X", 1); CK0(n < 0, "LA_GBRCOND_X", 2); CK0(kl < 0 || kl > n - 1, "LA_GBRCOND_X", 3);
    CK0(ku < 0 || ku > n - 1, "LA_GBRCOND_X", 4); CK0(ldab < kl + ku + 1, "LA_GBRCOND_X", 6); CK0(ldafb < 2 * kl + ku + 1, "LA_GBRCOND_X", 8);
    return x5_rcond(k, 1, tr, 0, n, kl, ku, a[4], ldab, a[6], ldafb, a[8], w, 2, a[9]);
}
/* simétricas/hermitianas/positivas: (uplo, n, a, lda, af, ldaf, [ipiv,] cmode|c..., info, ...) */
static double x5_symrc(int k, int w, void **a, int fam, int piv, int modo, const char *nm) {
    /* modo 0: real com cmode; 1: complexo _c (c, capply); 2: complexo _x (x) */
    int b = piv ? 7 : 6, up = CH(0) == 'U';
    iv info = VI(modo == 0 ? b + 2 : modo == 1 ? b + 2 : b + 1);
    is(info, 0, 0);
    long n = NI(1), lda = NI(3), ldaf = NI(5);
    CK0(!up && CH(0) != 'L', nm, 1); CK0(n < 0, nm, 2); CK0(lda < MAX(1, n), nm, 4); CK0(ldaf < MAX(1, n), nm, 6);
    int sc;
    const void *pc;
    if (modo == 0) { long cm = NI(b); sc = cm == 1 ? 1 : cm == -1 ? -1 : 0; pc = a[b + 1]; }
    else if (modo == 1) { sc = (a[b + 1] && *(const int *)a[b + 1]) ? -1 : 0; pc = a[b]; }
    else { sc = 2; pc = a[b]; }
    return x5_rcond(k, fam, 0, up, n, 0, 0, a[2], lda, a[4], ldaf, piv ? a[6] : 0, w, sc, pc);
}
static double g_la_porcond(int k, int w, void **a) { return x5_symrc(k, w, a, 2, 0, 0, "LA_PORCOND"); }
static double g_la_porcond_c(int k, int w, void **a) { return x5_symrc(k, w, a, 2, 0, 1, "LA_PORCOND_C"); }
static double g_la_porcond_x(int k, int w, void **a) { return x5_symrc(k, w, a, 2, 0, 2, "LA_PORCOND_X"); }
static double g_la_syrcond(int k, int w, void **a) { return x5_symrc(k, w, a, 3, 1, 0, "LA_SYRCOND"); }
static double g_la_syrcond_c(int k, int w, void **a) { return x5_symrc(k, w, a, 3, 1, 1, "LA_SYRCOND_C"); }
static double g_la_syrcond_x(int k, int w, void **a) { return x5_symrc(k, w, a, 3, 1, 2, "LA_SYRCOND_X"); }
static double g_la_hercond_c(int k, int w, void **a) { return x5_symrc(k, w, a, 4, 1, 1, "LA_HERCOND_C"); }
static double g_la_hercond_x(int k, int w, void **a) { return x5_symrc(k, w, a, 4, 1, 2, "LA_HERCOND_X"); }

/* ---------------------------------------------------------------- xLA_xxRPVGRW */
/* (n, ncols, a, lda, af, ldaf) */
static double g_la_gerpvgrw(int k, int w, void **a) {
    long n = NI(0), nc = NI(1), lda = NI(3), ldaf = NI(5);
    double r = 1;
    for (long j = 0; j < nc; j++) {
        double am = 0, um = 0;
        for (long i = 0; i < n; i++) am = MAX(x5_ab(k, gel(k, a[2], i + j * lda)), am);
        for (long i = 0; i <= j; i++) um = MAX(x5_ab(k, gel(k, a[4], i + j * ldaf)), um);
        if (um != 0) r = MIN(am / um, r);
    }
    return r;
}
/* (n, kl, ku, ncols, ab, ldab, afb, ldafb) */
static double g_la_gbrpvgrw(int k, int w, void **a) {
    long n = NI(0), kl = NI(1), ku = NI(2), nc = NI(3), ldab = NI(5), ldafb = NI(7);
    double r = 1;
    for (long j = 0; j < nc; j++) {
        double am = 0, um = 0;
        for (long i = MAX(j - ku, 0); i <= MIN(j + kl, n - 1); i++) am = MAX(x5_ab(k, gel(k, a[4], ku + i - j + j * ldab)), am);
        for (long i = MAX(j - ku, 0); i <= j; i++) um = MAX(x5_ab(k, gel(k, a[6], ku + i - j + j * ldafb)), um);
        if (um != 0) r = MIN(am / um, r);
    }
    return r;
}
/* (uplo, ncols, a, lda, af, ldaf, work) */
static double g_la_porpvgrw(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long nc = NI(1), lda = NI(3), ldaf = NI(5);
    double *wk = ral(2 * nc), r = 1;
    if (!wk) return 1;
    for (long j = 0; j < nc; j++)
        for (long i = up ? 0 : j; i <= (up ? j : nc - 1); i++) {
            wk[nc + j] = MAX(x5_ab(k, gel(k, a[2], i + j * lda)), wk[nc + j]);
            wk[j] = MAX(x5_ab(k, gel(k, a[4], i + j * ldaf)), wk[j]);
        }
    for (long i = 0; i < nc; i++) if (wk[i] != 0) r = MIN(wk[nc + i] / wk[i], r);
    if (a[6]) str_(k, a[6], wk, 2 * nc);
    free(wk);
    return r;
}
/* (uplo, n, info, a, lda, af, ldaf, ipiv, work): segue os laços da referência (inclusive o caso superior) */
static double g_la_syrpvgrw(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long n = NI(1), inf = NI(2), lda = NI(4), ldaf = NI(6), nc;
    iv pv = VI(7);
    if (n <= 0) return 1;
    nc = inf == 0 ? (up ? 1 : n) : inf;
    double *W = ral(2 * n), r = 1, t;
    if (!W) return 1;
#define AA(i, j) x5_ab(k, gel(k, a[3], (i) + (j) * lda))
#define FF(i, j) x5_ab(k, gel(k, a[5], (i) + (j) * ldaf))
#define SWW(p, q) do { t = W[n + (p)]; W[n + (p)] = W[n + (q)]; W[n + (q)] = t; } while (0)
    for (long j = 0; j < n; j++)
        for (long i = up ? 0 : j; i <= (up ? j : n - 1); i++) {
            W[n + i] = MAX(AA(i, j), W[n + i]);
            W[n + j] = MAX(AA(i, j), W[n + j]);
        }
    if (up) {
        long kk = n;                                       /* base 1 */
        while (kk < nc && kk > 0) {
            long p = ig(pv, kk - 1);
            if (p > 0) {
                if (p != kk) SWW(kk - 1, p - 1);
                for (long i = 0; i < kk; i++) W[kk - 1] = MAX(FF(i, kk - 1), W[kk - 1]);
                kk--;
            } else {
                p = -p;
                SWW(kk - 2, p - 1);
                for (long i = 0; i < kk - 1; i++) { W[kk - 1] = MAX(FF(i, kk - 1), W[kk - 1]); W[kk - 2] = MAX(FF(i, kk - 2), W[kk - 2]); }
                W[kk - 1] = MAX(FF(kk - 1, kk - 1), W[kk - 1]);
                kk -= 2;
            }
        }
        kk = nc;
        while (kk <= n) {
            long p = ig(pv, kk - 1);
            if (p > 0) { if (p != kk) SWW(kk - 1, p - 1); kk++; }
            else { SWW(kk - 1, -p - 1); kk += 2; }
        }
        for (long i = nc - 1; i < n; i++) if (W[i] != 0) r = MIN(W[n + i] / W[i], r);
    } else {
        long kk = 1;
        while (kk <= nc) {
            long p = ig(pv, kk - 1);
            if (p > 0) {
                if (p != kk) SWW(kk - 1, p - 1);
                for (long i = kk - 1; i < n; i++) W[kk - 1] = MAX(FF(i, kk - 1), W[kk - 1]);
                kk++;
            } else {
                p = -p;
                SWW(kk, p - 1);
                for (long i = kk; i < n; i++) { W[kk - 1] = MAX(FF(i, kk - 1), W[kk - 1]); W[kk] = MAX(FF(i, kk), W[kk]); }
                W[kk - 1] = MAX(FF(kk - 1, kk - 1), W[kk - 1]);
                kk += 2;
            }
        }
        kk = nc;
        while (kk >= 1) {
            long p = ig(pv, kk - 1);
            if (p > 0) { if (p != kk) SWW(kk - 1, p - 1); kk--; }
            else { SWW(kk - 1, -p - 1); kk -= 2; }
        }
        for (long i = 0; i < nc; i++) if (W[i] != 0) r = MIN(W[n + i] / W[i], r);
    }
#undef AA
#undef FF
#undef SWW
    if (a[8]) str_(k, a[8], W, 2 * n);
    free(W);
    return r;
}
static double g_la_herpvgrw(int k, int w, void **a) { return g_la_syrpvgrw(k, w, a); }

/* xLA_LIN_BERR (n, nz, nrhs, res, ayb, berr) */
static void g_la_lin_berr(int k, int w, void **a) {
    long n = NI(0), nz = NI(1), nr = NI(2);
    double safe1 = (nz + 1) * sfmk(k);
    for (long j = 0; j < nr; j++) {
        double b = 0;
        for (long i = 0; i < n; i++) {
            double ay = grl(0 * k + (KFLT(k) ? K_S : K_D), a[4], i + j * n);
            if (ay != 0) b = MAX(b, (safe1 + x5_ab(k, gel(k, a[3], i + j * n))) / ay);
        }
        srl(k, a[5], j, b);
    }
}

/* ---------------------------------------------------------------- xSYEQUB / xHEEQUB */
/* (uplo, n, a, lda, s, scond, amax, work, info): escala iterativa da referência (até 100 passos) */
static void g_syequb(int k, int w, void **a) {
    INF(8);
    int up = CH(0) == 'U';
    long n = NI(1), lda = NI(3);
    CK(!up && CH(0) != 'L', "SYEQUB", 1); CK(n < 0, "SYEQUB", 2); CK(lda < MAX(1, n), "SYEQUB", 4);
    srl(k, a[6], 0, 0);
    if (n == 0) { srl(k, a[5], 0, 1); return; }
    double *S = ral(n), *W = ral(2 * n), amax = 0;
    if (!S || !W) { free(S); free(W); return; }
#define AB_(i, j) x5_ab(k, gel(k, a[2], (i) + (j) * lda))
    for (long j = 0; j < n; j++) {
        for (long i = up ? 0 : j + 1; i < (up ? j : n); i++) {
            double t = AB_(i, j);
            S[i] = MAX(S[i], t); S[j] = MAX(S[j], t); amax = MAX(amax, t);
        }
        double t = AB_(j, j);
        S[j] = MAX(S[j], t); amax = MAX(amax, t);
    }
    for (long j = 0; j < n; j++) S[j] = 1 / S[j];
    double tol = 1 / sqrt(2.0 * n), avg = 0;
    for (int it = 0; it < 100; it++) {
        for (long i = 0; i < n; i++) W[i] = 0;
        for (long j = 0; j < n; j++) {
            for (long i = up ? 0 : j + 1; i < (up ? j : n); i++) {
                double t = AB_(i, j);
                W[i] += t * S[j]; W[j] += t * S[i];
            }
            W[j] += AB_(j, j) * S[j];
        }
        avg = 0;
        for (long i = 0; i < n; i++) avg += S[i] * W[i];
        avg /= n;
        double scale = 0, ssq = 1;
        for (long i = 0; i < n; i++) {
            double v = S[i] * W[i] - avg;
            if (v != 0) {
                double av = fabs(v);
                if (scale < av) { ssq = 1 + ssq * (scale / av) * (scale / av); scale = av; }
                else ssq += (av / scale) * (av / scale);
            }
        }
        double sd = scale * sqrt(ssq / n);
        if (sd < tol * avg) break;
        for (long i = 0; i < n; i++) {
            double t = AB_(i, i), si = S[i], c2 = (n - 1) * t, c1 = (n - 2) * (W[i] - t * si);
            double c0 = -(t * si) * si + 2 * W[i] * si - n * avg, d = c1 * c1 - 4 * c0 * c2;
            if (d <= 0) { is(info, 0, -1); free(S); free(W); return; }
            si = -2 * c0 / (c1 + sqrt(d));
            d = si - S[i];
            double u = 0;
            for (long j = 0; j < n; j++) {
                double tt = (up ? (j <= i ? AB_(j, i) : AB_(i, j)) : (j < i ? AB_(i, j) : AB_(j, i)));
                u += S[j] * tt; W[j] += d * tt;
            }
            avg += (u + W[i]) * d / n;
            S[i] = si;
        }
    }
#undef AB_
    double sml = sfmk(k), big = 1 / sml, smin = big, smax = 0, t = 1 / sqrt(avg), u = 1 / log(2.0);
    for (long i = 0; i < n; i++) {
        long e = (long)(u * log(S[i] * t));
        S[i] = x4_p2((int)e);
        smin = MIN(smin, S[i]); smax = MAX(smax, S[i]);
    }
    str_(k, a[4], S, n);
    srl(k, a[5], 0, MAX(smin, sml) / MIN(smax, big));
    srl(k, a[6], 0, amax);
    free(S); free(W);
}
static void g_heequb(int k, int w, void **a) { g_syequb(k, w, a); }

/* ---------------------------------------------------------------- xSYCONV */
/* (uplo, way, n, a, lda, ipiv, e, info) */
static void g_syconv(int k, int w, void **a) {
    INF(7);
    int up = CH(0) == 'U', cv = CH(1) == 'C';
    long n = NI(2), lda = NI(4);
    CK(!up && CH(0) != 'L', "SYCONV", 1); CK(!cv && CH(1) != 'R', "SYCONV", 2); CK(n < 0, "SYCONV", 3);
    CK(lda < MAX(1, n), "SYCONV", 5);
    if (n == 0) return;
    iv pv = VI(5);
    cd *A = ldm(k, a[3], lda, n, n), *E = ldv(k, a[6], n);
    if (!A || !E) { free(A); free(E); return; }
#define P_(i) ig(pv, (i) - 1)
#define X_(i, j) A[((i) - 1) + ((j) - 1) * n]
#define SW_(i1, j1, i2, j2) do { cd t_ = X_(i1, j1); X_(i1, j1) = X_(i2, j2); X_(i2, j2) = t_; } while (0)
    if (up) {
        if (cv) {
            long i = n;
            E[0] = 0;
            while (i > 1) {
                if (P_(i) < 0) { E[i - 1] = X_(i - 1, i); E[i - 2] = 0; X_(i - 1, i) = 0; i--; }
                else E[i - 1] = 0;
                i--;
            }
            i = n;
            while (i >= 1) {
                if (P_(i) > 0) { long ip = P_(i); for (long j = i + 1; j <= n; j++) SW_(ip, j, i, j); }
                else { long ip = -P_(i); for (long j = i + 1; j <= n; j++) SW_(ip, j, i - 1, j); i--; }
                i--;
            }
        } else {
            long i = 1;
            while (i <= n) {
                if (P_(i) > 0) { long ip = P_(i); for (long j = i + 1; j <= n; j++) SW_(ip, j, i, j); }
                else { long ip = -P_(i); i++; for (long j = i + 1; j <= n; j++) SW_(ip, j, i - 1, j); }
                i++;
            }
            i = n;
            while (i > 1) { if (P_(i) < 0) { X_(i - 1, i) = E[i - 1]; i--; } i--; }
        }
    } else {
        if (cv) {
            long i = 1;
            E[n - 1] = 0;
            while (i <= n) {
                if (i < n && P_(i) < 0) { E[i - 1] = X_(i + 1, i); E[i] = 0; X_(i + 1, i) = 0; i++; }
                else E[i - 1] = 0;
                i++;
            }
            i = 1;
            while (i <= n) {
                if (P_(i) > 0) { long ip = P_(i); for (long j = 1; j < i; j++) SW_(ip, j, i, j); }
                else { long ip = -P_(i); for (long j = 1; j < i; j++) SW_(ip, j, i + 1, j); i++; }
                i++;
            }
        } else {
            long i = n;
            while (i >= 1) {
                if (P_(i) > 0) { long ip = P_(i); for (long j = 1; j < i; j++) SW_(i, j, ip, j); }
                else { long ip = -P_(i); i--; for (long j = 1; j < i; j++) SW_(i + 1, j, ip, j); }
                i--;
            }
            i = 1;
            while (i <= n - 1) { if (P_(i) < 0) { X_(i + 1, i) = E[i - 1]; i++; } i++; }
        }
    }
#undef P_
#undef X_
#undef SW_
    stm(k, a[3], lda, A, n, n); stv(k, a[6], E, n);
    free(A); free(E);
}

/* ---------------------------------------------------------------- xLAIC1 */
/* (job, j, x, sest, w, gamma, sestpr, s, c): fórmulas complexas da referência (no real coincidem) */
static void g_laic1(int k, int w, void **a) {
    long job = NI(0), j = NI(1);
    double eps = epsk(k) * (KFLT(k) ? 1 : 1), sest = NR(3), sestpr = 0;
    cd *x = ldv(k, a[2], j), *wv = ldv(k, a[4], j), gam = NC(5), s = 0, c = 0;
    if (!x || !wv) { free(x); free(wv); return; }
    eps = KFLT(k) ? 5.9604644775390625e-08 : EPSD;
    cd alpha = KCPLX(k) ? x5_dotc(j, x, 1, wv, 1) : 0;
    if (!KCPLX(k)) for (long i = 0; i < j; i++) alpha += cmul(x[i], wv[i]);
    double absalp = cab(alpha), absgam = cab(gam), absest = fabs(sest);
    if (job == 1) {
        if (sest == 0) {
            double s1 = MAX(absgam, absalp);
            if (s1 == 0) { s = 0; c = 1; sestpr = 0; }
            else {
                s = csc(1 / s1, alpha); c = csc(1 / s1, gam);
                double t = sqrt(CR(s) * CR(s) + CI(s) * CI(s) + CR(c) * CR(c) + CI(c) * CI(c));
                s = csc(1 / t, s); c = csc(1 / t, c); sestpr = s1 * t;
            }
        } else if (absgam <= eps * absest) {
            s = 1; c = 0;
            double t = MAX(absest, absalp), s1 = absest / t, s2 = absalp / t;
            sestpr = t * sqrt(s1 * s1 + s2 * s2);
        } else if (absalp <= eps * absest) {
            if (absgam <= absest) { s = 1; c = 0; sestpr = absest; } else { s = 0; c = 1; sestpr = absgam; }
        } else if (absest <= eps * absalp || absest <= eps * absgam) {
            double s1 = absgam, s2 = absalp;
            if (s1 <= s2) {
                double t = s1 / s2, ss = sqrt(1 + t * t);
                sestpr = s2 * ss; c = csc(1 / ss, cdv(gam, CM(s2, 0))); s = csc(1 / ss, cdv(alpha, CM(s2, 0)));
            } else {
                double t = s2 / s1, cc = sqrt(1 + t * t);
                sestpr = s1 * cc; s = csc(1 / cc, cdv(alpha, CM(s1, 0))); c = csc(1 / cc, cdv(gam, CM(s1, 0)));
            }
        } else {
            cd z1 = csc(1 / absest, alpha), z2 = csc(1 / absest, gam);
            double a1 = cab(z1), a2 = cab(z2), b = (1 - a1 * a1 - a2 * a2) * 0.5, cc = a1 * a1, t;
            if (b > 0) t = cc / (b + sqrt(b * b + cc)); else t = sqrt(b * b + cc) - b;
            cd sine = csc(-1 / t, z1), cosine = csc(-1 / (1 + t), z2);
            double tmp = sqrt(CR(sine) * CR(sine) + CI(sine) * CI(sine) + CR(cosine) * CR(cosine) + CI(cosine) * CI(cosine));
            s = csc(1 / tmp, sine); c = csc(1 / tmp, cosine); sestpr = sqrt(t + 1) * absest;
        }
    } else if (job == 2) {
        if (sest == 0) {
            cd sine, cosine;
            sestpr = 0;
            if (MAX(absgam, absalp) == 0) { sine = 1; cosine = 0; }
            else { sine = -ccj(gam); cosine = ccj(alpha); }
            double s1 = MAX(cab(sine), cab(cosine));
            s = csc(1 / s1, sine); c = csc(1 / s1, cosine);
            double t = sqrt(CR(s) * CR(s) + CI(s) * CI(s) + CR(c) * CR(c) + CI(c) * CI(c));
            s = csc(1 / t, s); c = csc(1 / t, c);
        } else if (absgam <= eps * absest) { s = 0; c = 1; sestpr = absgam; }
        else if (absalp <= eps * absest) {
            if (absgam <= absest) { s = 0; c = 1; sestpr = absgam; } else { s = 1; c = 0; sestpr = absest; }
        } else if (absest <= eps * absalp || absest <= eps * absgam) {
            double s1 = absgam, s2 = absalp;
            if (s1 <= s2) {
                double t = s1 / s2, cc = sqrt(1 + t * t);
                sestpr = absest * (t / cc);
                s = csc(-1 / cc, ccj(cdv(gam, CM(s2, 0)))); c = csc(1 / cc, ccj(cdv(alpha, CM(s2, 0))));
            } else {
                double t = s2 / s1, ss = sqrt(1 + t * t);
                sestpr = absest / ss;
                c = csc(1 / ss, ccj(cdv(alpha, CM(s1, 0)))); s = csc(-1 / ss, ccj(cdv(gam, CM(s1, 0))));
            }
        } else {
            cd z1 = csc(1 / absest, alpha), z2 = csc(1 / absest, gam), sine, cosine;
            double a1 = cab(z1), a2 = cab(z2);
            double norma = MAX(1 + a1 * a1 + a1 * a2, a1 * a2 + a2 * a2);
            double test = 1 + 2 * (a1 - a2) * (a1 + a2), t;
            if (test >= 0) {
                double b = (a1 * a1 + a2 * a2 + 1) * 0.5, cc = a2 * a2;
                t = cc / (b + sqrt(fabs(b * b - cc)));
                sine = csc(1 / (1 - t), z1); cosine = csc(-1 / t, z2);
                sestpr = sqrt(t + 4 * eps * eps * norma) * absest;
            } else {
                double b = (a2 * a2 + a1 * a1 - 1) * 0.5, cc = a1 * a1;
                if (b >= 0) t = -cc / (b + sqrt(b * b + cc)); else t = b - sqrt(b * b + cc);
                sine = csc(-1 / t, z1); cosine = csc(-1 / (1 + t), z2);
                sestpr = sqrt(1 + t + 4 * eps * eps * norma) * absest;
            }
            double tmp = sqrt(CR(sine) * CR(sine) + CI(sine) * CI(sine) + CR(cosine) * CR(cosine) + CI(cosine) * CI(cosine));
            s = csc(1 / tmp, sine); c = csc(1 / tmp, cosine);
        }
    }
    srl(k, a[6], 0, sestpr);
    sel(k, a[7], 0, s); sel(k, a[8], 0, c);
    free(x); free(wv);
}

/* ---------------------------------------------------------------- xLABRD */
/* (m, n, nb, a, lda, d, e, tauq, taup, x, ldx, y, ldy) */
static void g_labrd(int k, int w, void **a) {
    long m = NI(0), n = NI(1), nb = NI(2), lda = NI(4), ldx = NI(10), ldy = NI(12);
    if (m <= 0 || n <= 0) return;
    int cp = KCPLX(k), T = cp ? 2 : 1;
    cd *A = ldm(k, a[3], lda, m, n), *X = ldm(k, a[9], ldx, m, nb), *Y = ldm(k, a[11], ldy, n, nb);
    cd *tq = zal(nb), *tp = zal(nb);
    double *d = ral(nb), *e = ral(nb);
    if (!A || !X || !Y || !tq || !tp || !d || !e) goto fim;
#define A_(i, j) A[(i) + (j) * m]
#define X_(i, j) X[(i) + (j) * m]
#define Y_(i, j) Y[(i) + (j) * n]
    if (m >= n) {
        for (long i = 0; i < nb; i++) {
            if (cp) lz_lacgv(i, &Y_(i, 0), n);
            x5_gemv(0, m - i, i, -1, &A_(i, 0), m, &Y_(i, 0), n, 1, &A_(i, i), 1);
            if (cp) lz_lacgv(i, &Y_(i, 0), n);
            x5_gemv(0, m - i, i, -1, &X_(i, 0), m, &A_(0, i), 1, 1, &A_(i, i), 1);
            cd al = A_(i, i);
            tq[i] = z_larfg(m - i, &al, &A_(MIN(i + 1, m - 1), i), 1);
            d[i] = CR(al);
            if (i < n - 1) {
                A_(i, i) = 1;
                x5_gemv(T, m - i, n - i - 1, 1, &A_(i, i + 1), m, &A_(i, i), 1, 0, &Y_(i + 1, i), 1);
                x5_gemv(T, m - i, i, 1, &A_(i, 0), m, &A_(i, i), 1, 0, &Y_(0, i), 1);
                x5_gemv(0, n - i - 1, i, -1, &Y_(i + 1, 0), n, &Y_(0, i), 1, 1, &Y_(i + 1, i), 1);
                x5_gemv(T, m - i, i, 1, &X_(i, 0), m, &A_(i, i), 1, 0, &Y_(0, i), 1);
                x5_gemv(T, i, n - i - 1, -1, &A_(0, i + 1), m, &Y_(0, i), 1, 1, &Y_(i + 1, i), 1);
                lz_scal(n - i - 1, tq[i], &Y_(i + 1, i), 1);
                if (cp) { lz_lacgv(n - i - 1, &A_(i, i + 1), m); lz_lacgv(i + 1, &A_(i, 0), m); }
                x5_gemv(0, n - i - 1, i + 1, -1, &Y_(i + 1, 0), n, &A_(i, 0), m, 1, &A_(i, i + 1), m);
                if (cp) { lz_lacgv(i + 1, &A_(i, 0), m); lz_lacgv(i, &X_(i, 0), m); }
                x5_gemv(T, i, n - i - 1, -1, &A_(0, i + 1), m, &X_(i, 0), m, 1, &A_(i, i + 1), m);
                if (cp) lz_lacgv(i, &X_(i, 0), m);
                al = A_(i, i + 1);
                tp[i] = z_larfg(n - i - 1, &al, &A_(i, MIN(i + 2, n - 1)), m);
                e[i] = CR(al);
                A_(i, i + 1) = 1;
                x5_gemv(0, m - i - 1, n - i - 1, 1, &A_(i + 1, i + 1), m, &A_(i, i + 1), m, 0, &X_(i + 1, i), 1);
                x5_gemv(T, n - i - 1, i + 1, 1, &Y_(i + 1, 0), n, &A_(i, i + 1), m, 0, &X_(0, i), 1);
                x5_gemv(0, m - i - 1, i + 1, -1, &A_(i + 1, 0), m, &X_(0, i), 1, 1, &X_(i + 1, i), 1);
                x5_gemv(0, i, n - i - 1, 1, &A_(0, i + 1), m, &A_(i, i + 1), m, 0, &X_(0, i), 1);
                x5_gemv(0, m - i - 1, i, -1, &X_(i + 1, 0), m, &X_(0, i), 1, 1, &X_(i + 1, i), 1);
                lz_scal(m - i - 1, tp[i], &X_(i + 1, i), 1);
                if (cp) lz_lacgv(n - i - 1, &A_(i, i + 1), m);
            }
        }
    } else {
        for (long i = 0; i < nb; i++) {
            if (cp) { lz_lacgv(n - i, &A_(i, i), m); lz_lacgv(i, &A_(i, 0), m); }
            x5_gemv(0, n - i, i, -1, &Y_(i, 0), n, &A_(i, 0), m, 1, &A_(i, i), m);
            if (cp) { lz_lacgv(i, &A_(i, 0), m); lz_lacgv(i, &X_(i, 0), m); }
            x5_gemv(T, i, n - i, -1, &A_(0, i), m, &X_(i, 0), m, 1, &A_(i, i), m);
            if (cp) lz_lacgv(i, &X_(i, 0), m);
            cd al = A_(i, i);
            tp[i] = z_larfg(n - i, &al, &A_(i, MIN(i + 1, n - 1)), m);
            d[i] = CR(al);
            if (i < m - 1) {
                A_(i, i) = 1;
                x5_gemv(0, m - i - 1, n - i, 1, &A_(i + 1, i), m, &A_(i, i), m, 0, &X_(i + 1, i), 1);
                x5_gemv(T, n - i, i, 1, &Y_(i, 0), n, &A_(i, i), m, 0, &X_(0, i), 1);
                x5_gemv(0, m - i - 1, i, -1, &A_(i + 1, 0), m, &X_(0, i), 1, 1, &X_(i + 1, i), 1);
                x5_gemv(0, i, n - i, 1, &A_(0, i), m, &A_(i, i), m, 0, &X_(0, i), 1);
                x5_gemv(0, m - i - 1, i, -1, &X_(i + 1, 0), m, &X_(0, i), 1, 1, &X_(i + 1, i), 1);
                lz_scal(m - i - 1, tp[i], &X_(i + 1, i), 1);
                if (cp) { lz_lacgv(n - i, &A_(i, i), m); lz_lacgv(i, &Y_(i, 0), n); }
                x5_gemv(0, m - i - 1, i, -1, &A_(i + 1, 0), m, &Y_(i, 0), n, 1, &A_(i + 1, i), 1);
                if (cp) lz_lacgv(i, &Y_(i, 0), n);
                x5_gemv(0, m - i - 1, i + 1, -1, &X_(i + 1, 0), m, &A_(0, i), 1, 1, &A_(i + 1, i), 1);
                al = A_(i + 1, i);
                tq[i] = z_larfg(m - i - 1, &al, &A_(MIN(i + 2, m - 1), i), 1);
                e[i] = CR(al);
                A_(i + 1, i) = 1;
                x5_gemv(T, m - i - 1, n - i - 1, 1, &A_(i + 1, i + 1), m, &A_(i + 1, i), 1, 0, &Y_(i + 1, i), 1);
                x5_gemv(T, m - i - 1, i, 1, &A_(i + 1, 0), m, &A_(i + 1, i), 1, 0, &Y_(0, i), 1);
                x5_gemv(0, n - i - 1, i, -1, &Y_(i + 1, 0), n, &Y_(0, i), 1, 1, &Y_(i + 1, i), 1);
                x5_gemv(T, m - i - 1, i + 1, 1, &X_(i + 1, 0), m, &A_(i + 1, i), 1, 0, &Y_(0, i), 1);
                x5_gemv(T, i + 1, n - i - 1, -1, &A_(0, i + 1), m, &Y_(0, i), 1, 1, &Y_(i + 1, i), 1);
                lz_scal(n - i - 1, tq[i], &Y_(i + 1, i), 1);
            } else if (cp) lz_lacgv(n - i, &A_(i, i), m);
        }
    }
#undef A_
#undef X_
#undef Y_
    stm(k, a[3], lda, A, m, n); stm(k, a[9], ldx, X, m, nb); stm(k, a[11], ldy, Y, n, nb);
    str_(k, a[5], d, nb); str_(k, a[6], e, nb); stv(k, a[7], tq, nb); stv(k, a[8], tp, nb);
fim:
    free(A); free(X); free(Y); free(tq); free(tp); free(d); free(e);
}

/* ---------------------------------------------------------------- xLAHR2 / xLAHRD */
/* (n, k, nb, a, lda, tau, t, ldt, y, ldy): v2 = 1 é o xLAHR2, 0 o xLAHRD (Y = A V T com todas as n linhas) */
static void x5_lahr(int k, int w, void **a, int v2) {
    long n = NI(0), kk = NI(1), nb = NI(2), lda = NI(4), ldt = NI(7), ldy = NI(9);
    if (n <= 1) return;
    int cp = KCPLX(k), T = cp ? 2 : 1;
    long nc = n - kk + 1;                       /* colunas tocadas: A(:, 1:n-k+1) */
    cd *A = ldm(k, a[3], lda, n, nc), *Tm = ldm(k, a[6], ldt, nb, nb), *Y = ldm(k, a[8], ldy, n, nb), *tau = zal(nb);
    if (!A || !Tm || !Y || !tau) goto fim;
#define A_(i, j) A[(i) + (j) * n]
#define T_(i, j) Tm[(i) + (j) * nb]
#define Y_(i, j) Y[(i) + (j) * n]
    cd ei = 0;
    long r0 = v2 ? kk : 0, nr = v2 ? n - kk : n;   /* linhas de Y atualizadas no laço */
    for (long i = 0; i < nb; i++) {
        if (i > 0) {
            if (cp) lz_lacgv(i, &A_(kk + i - 1, 0), n);
            x5_gemv(0, nr, i, -1, &Y_(r0, 0), n, &A_(kk + i - 1, 0), n, 1, &A_(r0, i), 1);
            if (cp) lz_lacgv(i, &A_(kk + i - 1, 0), n);
            for (long j = 0; j < i; j++) T_(j, nb - 1) = A_(kk + j, i);
            x5_trmv(0, T, 1, i, &A_(kk, 0), n, &T_(0, nb - 1), 1);
            x5_gemv(T, n - kk - i, i, 1, &A_(kk + i, 0), n, &A_(kk + i, i), 1, 1, &T_(0, nb - 1), 1);
            x5_trmv(1, T, 0, i, Tm, nb, &T_(0, nb - 1), 1);
            x5_gemv(0, n - kk - i, i, -1, &A_(kk + i, 0), n, &T_(0, nb - 1), 1, 1, &A_(kk + i, i), 1);
            x5_trmv(0, 0, 1, i, &A_(kk, 0), n, &T_(0, nb - 1), 1);
            for (long j = 0; j < i; j++) A_(kk + j, i) -= T_(j, nb - 1);
            A_(kk + i - 1, i - 1) = ei;
        }
        if (v2) {
            cd al = A_(kk + i, i);
            tau[i] = z_larfg(n - kk - i, &al, &A_(MIN(kk + i + 1, n - 1), i), 1);
            A_(kk + i, i) = al;
            ei = al;
        } else {
            ei = A_(kk + i, i);
            tau[i] = z_larfg(n - kk - i, &ei, &A_(MIN(kk + i + 1, n - 1), i), 1);
        }
        A_(kk + i, i) = 1;
        x5_gemv(0, nr, n - kk - i, 1, &A_(r0, i + 1), n, &A_(kk + i, i), 1, 0, &Y_(r0, i), 1);
        x5_gemv(T, n - kk - i, i, 1, &A_(kk + i, 0), n, &A_(kk + i, i), 1, 0, &T_(0, i), 1);
        x5_gemv(0, nr, i, -1, &Y_(r0, 0), n, &T_(0, i), 1, 1, &Y_(r0, i), 1);
        lz_scal(nr, tau[i], &Y_(r0, i), 1);
        lz_scal(i, -tau[i], &T_(0, i), 1);
        x5_trmv(1, 0, 0, i, Tm, nb, &T_(0, i), 1);
        T_(i, i) = tau[i];
    }
    A_(kk + nb - 1, nb - 1) = ei;
    if (v2 && kk > 0) {
        /* Y(1:k, 1:nb) = A(1:k, 2:nb+1) V1 + A(1:k, nb+2:n-k+1) V2, depois * T */
        for (long j = 0; j < nb; j++) for (long i = 0; i < kk; i++) Y_(i, j) = A_(i, j + 1);
        ztrmm_r(0, 0, 1, kk, nb, &A_(kk, 0), n, Y, n);
        if (n > kk + nb) lz_gemm(0, 0, kk, nb, n - kk - nb, 1, &A_(0, nb + 1), n, &A_(kk + nb, 0), n, 1, Y, n);
        ztrmm_r(1, 0, 0, kk, nb, Tm, nb, Y, n);
    }
#undef A_
#undef T_
#undef Y_
    stm(k, a[3], lda, A, n, nc); stm(k, a[6], ldt, Tm, nb, nb); stm(k, a[8], ldy, Y, n, nb); stv(k, a[5], tau, nb);
fim:
    free(A); free(Tm); free(Y); free(tau);
}
static void g_lahr2(int k, int w, void **a) { x5_lahr(k, w, a, 1); }
static void g_lahrd(int k, int w, void **a) { x5_lahr(k, w, a, 0); }

/* ---------------------------------------------------------------- xLATRD */
/* w = A v com A simétrica (herm: hermitiana) n x n guardada no triângulo up */
static void x5_symv(int up, int herm, long n, const cd *A, long lda, const cd *x, cd *y) {
    for (long i = 0; i < n; i++) {
        cd s = 0;
        for (long j = 0; j < n; j++) {
            cd v;
            if (i == j) v = herm ? CM(CR(A[i + i * lda]), 0) : A[i + i * lda];
            else if (up ? i < j : i > j) v = A[i + j * lda];
            else v = herm ? ccj(A[j + i * lda]) : A[j + i * lda];
            s += cmul(v, x[j]);
        }
        y[i] = s;
    }
}
/* (uplo, n, nb, a, lda, e, tau, w, ldw) */
static void g_latrd(int k, int w, void **a) {
    int up = CH(0) == 'U', cp = KCPLX(k), T = cp ? 2 : 1;
    long n = NI(1), nb = NI(2), lda = NI(4), ldw = NI(8);
    if (n <= 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *W = ldm(k, a[7], ldw, n, nb), *tau = ldv(k, a[6], MAX(1, n - 1));
    double *e = ldr(k, a[5], MAX(1, n - 1));
    if (!A || !W || !tau || !e) goto fim;
#define A_(i, j) A[(i) + (j) * n]
#define W_(i, j) W[(i) + (j) * n]
    if (up) {
        for (long i = n - 1; i >= n - nb; i--) {
            long iw = i - n + nb;
            if (i < n - 1) {
                if (cp) { A_(i, i) = CR(A_(i, i)); lz_lacgv(n - i - 1, &W_(i, iw + 1), n); }
                x5_gemv(0, i + 1, n - i - 1, -1, &A_(0, i + 1), n, &W_(i, iw + 1), n, 1, &A_(0, i), 1);
                if (cp) { lz_lacgv(n - i - 1, &W_(i, iw + 1), n); lz_lacgv(n - i - 1, &A_(i, i + 1), n); }
                x5_gemv(0, i + 1, n - i - 1, -1, &W_(0, iw + 1), n, &A_(i, i + 1), n, 1, &A_(0, i), 1);
                if (cp) { lz_lacgv(n - i - 1, &A_(i, i + 1), n); A_(i, i) = CR(A_(i, i)); }
            }
            if (i > 0) {
                cd al = A_(i - 1, i);
                tau[i - 1] = z_larfg(i, &al, &A_(0, i), 1);
                e[i - 1] = CR(al);
                A_(i - 1, i) = 1;
                x5_symv(1, cp, i, A, n, &A_(0, i), &W_(0, iw));
                if (i < n - 1) {
                    x5_gemv(T, i, n - i - 1, 1, &W_(0, iw + 1), n, &A_(0, i), 1, 0, &W_(i + 1, iw), 1);
                    x5_gemv(0, i, n - i - 1, -1, &A_(0, i + 1), n, &W_(i + 1, iw), 1, 1, &W_(0, iw), 1);
                    x5_gemv(T, i, n - i - 1, 1, &A_(0, i + 1), n, &A_(0, i), 1, 0, &W_(i + 1, iw), 1);
                    x5_gemv(0, i, n - i - 1, -1, &W_(0, iw + 1), n, &W_(i + 1, iw), 1, 1, &W_(0, iw), 1);
                }
                lz_scal(i, tau[i - 1], &W_(0, iw), 1);
                cd dt = cp ? x5_dotc(i, &W_(0, iw), 1, &A_(0, i), 1) : 0;
                if (!cp) for (long j = 0; j < i; j++) dt += cmul(W_(j, iw), A_(j, i));
                cd alpha = cmul(csc(-0.5, tau[i - 1]), dt);
                for (long j = 0; j < i; j++) W_(j, iw) += cmul(alpha, A_(j, i));
            }
        }
    } else {
        for (long i = 0; i < nb; i++) {
            if (cp) { A_(i, i) = CR(A_(i, i)); lz_lacgv(i, &W_(i, 0), n); }
            x5_gemv(0, n - i, i, -1, &A_(i, 0), n, &W_(i, 0), n, 1, &A_(i, i), 1);
            if (cp) { lz_lacgv(i, &W_(i, 0), n); lz_lacgv(i, &A_(i, 0), n); }
            x5_gemv(0, n - i, i, -1, &W_(i, 0), n, &A_(i, 0), n, 1, &A_(i, i), 1);
            if (cp) { lz_lacgv(i, &A_(i, 0), n); A_(i, i) = CR(A_(i, i)); }
            if (i < n - 1) {
                cd al = A_(i + 1, i);
                tau[i] = z_larfg(n - i - 1, &al, &A_(MIN(i + 2, n - 1), i), 1);
                e[i] = CR(al);
                A_(i + 1, i) = 1;
                x5_symv(0, cp, n - i - 1, &A_(i + 1, i + 1), n, &A_(i + 1, i), &W_(i + 1, i));
                x5_gemv(T, n - i - 1, i, 1, &W_(i + 1, 0), n, &A_(i + 1, i), 1, 0, &W_(0, i), 1);
                x5_gemv(0, n - i - 1, i, -1, &A_(i + 1, 0), n, &W_(0, i), 1, 1, &W_(i + 1, i), 1);
                x5_gemv(T, n - i - 1, i, 1, &A_(i + 1, 0), n, &A_(i + 1, i), 1, 0, &W_(0, i), 1);
                x5_gemv(0, n - i - 1, i, -1, &W_(i + 1, 0), n, &W_(0, i), 1, 1, &W_(i + 1, i), 1);
                lz_scal(n - i - 1, tau[i], &W_(i + 1, i), 1);
                cd dt = cp ? x5_dotc(n - i - 1, &W_(i + 1, i), 1, &A_(i + 1, i), 1) : 0;
                if (!cp) for (long j = i + 1; j < n; j++) dt += cmul(W_(j, i), A_(j, i));
                cd alpha = cmul(csc(-0.5, tau[i]), dt);
                for (long j = i + 1; j < n; j++) W_(j, i) += cmul(alpha, A_(j, i));
            }
        }
    }
#undef A_
#undef W_
    stm(k, a[3], lda, A, n, n); stm(k, a[7], ldw, W, n, nb);
    if (n > 1) { str_(k, a[5], e, n - 1); stv(k, a[6], tau, n - 1); }
fim:
    free(A); free(W); free(tau); free(e);
}

/* ---------------------------------------------------------------- xLATRS / xLATBS / xLATPS / xLATRS3 */
/* resolve op(T) x = s b com escala contra estouro (laço cuidadoso da referência). T denso n x n (ld n).
 * cnorm: normas das colunas fora da diagonal (calculadas se normin = 'N'). Devolve info (0). */
static double x5_c1(int cp, cd v) { return cp ? cab1(v) : fabs(CR(v)); }
static void x5_latrs_core(int k, int up, int md, int unit, int normin, long n, const cd *T, cd *x, double *scale, double *cnorm) {
    int cp = KCPLX(k);
    double smlnum = sfmk(k) / epsk(k), bignum = 1 / smlnum;
    *scale = 1;
    if (n == 0) return;
    if (!normin)
        for (long j = 0; j < n; j++) {
            double s = 0;
            if (up) for (long i = 0; i < j; i++) s += x5_c1(cp, T[i + j * n]);
            else for (long i = j + 1; i < n; i++) s += x5_c1(cp, T[i + j * n]);
            cnorm[j] = s;
        }
    long imax = 0;
    for (long j = 1; j < n; j++) if (cnorm[j] > cnorm[imax]) imax = j;
    double tmax = cnorm[imax], tscal = 1;
    if (tmax > bignum) { tscal = 1 / (smlnum * tmax); for (long j = 0; j < n; j++) cnorm[j] *= tscal; }
    double xmax = 0;
    for (long j = 0; j < n; j++) xmax = MAX(xmax, x5_c1(cp, x[j]));
    /* op(T) superior: resolve de baixo para cima */
    int eu = up ^ (md != 0);
    for (long t = 0; t < n; t++) {
        long j = eu ? n - 1 - t : t;
        cd sumj = 0;
        if (md != 0) {
            /* x(j) = x(j) - sum op(T)(j, i) x(i) sobre os já resolvidos; antes, escala se preciso */
            double xj = x5_c1(cp, x[j]), uscal = tscal;
            double rec = 1 / MAX(xmax, 1.0);
            if (cnorm[j] > (bignum - xj) * rec) {
                rec *= 0.5;
                double tjj = unit ? tscal : x5_c1(cp, T[j + j * n]) * tscal;
                if (tjj > 1) { rec = MIN(1.0, rec * tjj); uscal /= tjj; }
                if (rec < 1) { for (long i = 0; i < n; i++) x[i] = csc(rec, x[i]); *scale *= rec; xmax *= rec; }
            }
            (void)uscal;
            if (eu) for (long i = j + 1; i < n; i++) sumj += cmul(zop(T, n, j, i, md), x[i]);
            else for (long i = 0; i < j; i++) sumj += cmul(zop(T, n, j, i, md), x[i]);
            x[j] -= csc(tscal, sumj);
        }
        double xj = x5_c1(cp, x[j]);
        cd tjjs = unit ? CM(tscal, 0) : csc(tscal, zop(T, n, j, j, md));
        double tjj = x5_c1(cp, tjjs);
        if (!(unit && tscal == 1)) {
            if (tjj > smlnum) {
                if (tjj < 1 && xj > tjj * bignum) {
                    double rec = 1 / xj;
                    for (long i = 0; i < n; i++) x[i] = csc(rec, x[i]);
                    *scale *= rec; xmax *= rec;
                }
                x[j] = cdv(x[j], tjjs);
            } else if (tjj > 0) {
                if (xj > tjj * bignum) {
                    double rec = (tjj * bignum) / xj;
                    if (md == 0 && cnorm[j] > 1) rec /= cnorm[j];
                    for (long i = 0; i < n; i++) x[i] = csc(rec, x[i]);
                    *scale *= rec; xmax *= rec;
                }
                x[j] = cdv(x[j], tjjs);
            } else {
                for (long i = 0; i < n; i++) x[i] = 0;
                x[j] = 1; *scale = 0; xmax = 0;
            }
        }
        xj = x5_c1(cp, x[j]);
        if (md == 0) {
            if (xj > 1) {
                double rec = 1 / xj;
                if (cnorm[j] > (bignum - xmax) * rec) {
                    rec *= 0.5;
                    for (long i = 0; i < n; i++) x[i] = csc(rec, x[i]);
                    *scale *= rec;
                }
            } else if (xj * cnorm[j] > bignum - xmax) {
                for (long i = 0; i < n; i++) x[i] = csc(0.5, x[i]);
                *scale *= 0.5;
            }
            cd xs = csc(tscal, x[j]);
            if (up) for (long i = 0; i < j; i++) x[i] -= cmul(xs, T[i + j * n]);
            else for (long i = j + 1; i < n; i++) x[i] -= cmul(xs, T[i + j * n]);
            xmax = 0;
            for (long i = 0; i < n; i++) xmax = MAX(xmax, x5_c1(cp, x[i]));
        } else xmax = MAX(xmax, x5_c1(cp, x[j]));
    }
    *scale /= tscal;
    if (tscal != 1) for (long j = 0; j < n; j++) cnorm[j] /= tscal;
}
static int x5_trs_args(int k, int w, void **a, int *up, int *md, int *unit, int *nrm) {
    *up = CH(0) == 'U'; *md = mdk(k, CH(1)); *unit = CH(2) == 'U'; *nrm = CH(3) == 'Y';
    if (!*up && CH(0) != 'L') return 1;
    if (*md < 0) return 2;
    if (!*unit && CH(2) != 'N') return 3;
    if (!*nrm && CH(3) != 'N') return 4;
    return 0;
}
/* (uplo, trans, diag, normin, n, a, lda, x, scale, cnorm, info) */
static void g_latrs(int k, int w, void **a) {
    INF(10);
    int up, md, unit, nrm, e = x5_trs_args(k, w, a, &up, &md, &unit, &nrm);
    long n = NI(4), lda = NI(6);
    CK(e, "LATRS", e); CK(n < 0, "LATRS", 5); CK(lda < MAX(1, n), "LATRS", 7);
    if (n == 0) { srl(k, a[8], 0, 1); return; }
    cd *T = ldm(k, a[5], lda, n, n), *x = ldv(k, a[7], n);
    double *cn = ldr(k, a[9], n), sc = 1;
    if (T && x && cn) {
        x5_latrs_core(k, up, md, unit, nrm, n, T, x, &sc, cn);
        stv(k, a[7], x, n); str_(k, a[9], cn, n); srl(k, a[8], 0, sc);
    }
    free(T); free(x); free(cn);
}
/* (uplo, trans, diag, normin, n, kd, ab, ldab, x, scale, cnorm, info) */
static void g_latbs(int k, int w, void **a) {
    INF(11);
    int up, md, unit, nrm, e = x5_trs_args(k, w, a, &up, &md, &unit, &nrm);
    long n = NI(4), kd = NI(5), ld = NI(7);
    CK(e, "LATBS", e); CK(n < 0, "LATBS", 5); CK(kd < 0, "LATBS", 6); CK(ld < kd + 1, "LATBS", 8);
    if (n == 0) { srl(k, a[9], 0, 1); return; }
    cd *T = zal(n * n), *x = ldv(k, a[8], n);
    double *cn = ldr(k, a[10], n), sc = 1;
    if (T && x && cn) {
        for (long j = 0; j < n; j++)
            for (long i = up ? MAX(0, j - kd) : j; i <= (up ? j : MIN(n - 1, j + kd)); i++)
                T[i + j * n] = gel(k, a[6], (up ? kd + i - j : i - j) + j * ld);
        x5_latrs_core(k, up, md, unit, nrm, n, T, x, &sc, cn);
        stv(k, a[8], x, n); str_(k, a[10], cn, n); srl(k, a[9], 0, sc);
    }
    free(T); free(x); free(cn);
}
/* (uplo, trans, diag, normin, n, ap, x, scale, cnorm, info) */
static void g_latps(int k, int w, void **a) {
    INF(9);
    int up, md, unit, nrm, e = x5_trs_args(k, w, a, &up, &md, &unit, &nrm);
    long n = NI(4);
    CK(e, "LATPS", e); CK(n < 0, "LATPS", 5);
    if (n == 0) { srl(k, a[7], 0, 1); return; }
    cd *T = pk_load(k, a[5], up, n), *x = ldv(k, a[6], n);
    double *cn = ldr(k, a[8], n), sc = 1;
    if (T && x && cn) {
        x5_latrs_core(k, up, md, unit, nrm, n, T, x, &sc, cn);
        stv(k, a[6], x, n); str_(k, a[8], cn, n); srl(k, a[7], 0, sc);
    }
    free(T); free(x); free(cn);
}
/* (uplo, trans, diag, normin, n, nrhs, a, lda, x, ldx, scale, cnorm, work, lwork, info): coluna a coluna */
static void g_latrs3(int k, int w, void **a) {
    INF(14);
    int up, md, unit, nrm, e = x5_trs_args(k, w, a, &up, &md, &unit, &nrm);
    long n = NI(4), nr = NI(5), lda = NI(7), ldx = NI(9), lw = NI(13);
    long nb = 32, nba = MAX(1, (n + nb - 1) / nb);
    double lwmin = nba * MAX(nba, MIN(nr, 32)) + nba * nba;   /* LSCALE + LANRM da referência */
    CK(e, "LATRS3", e); CK(n < 0, "LATRS3", 5); CK(nr < 0, "LATRS3", 6); CK(lda < MAX(1, n), "LATRS3", 8);
    CK(ldx < MAX(1, n), "LATRS3", 10);
    if (lw == -1) { srl(k, a[12], 0, lwmin); return; }
    CK(lw < lwmin, "LATRS3", 14);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) srl(k, a[10], j, 1); return; }
    cd *T = ldm(k, a[6], lda, n, n), *X = ldm(k, a[8], ldx, n, nr);
    double *cn = ldr(k, a[11], n), *sv = ral(nr);
    if (T && X && cn && sv) {
        for (long j = 0; j < nr; j++) x5_latrs_core(k, up, md, unit, nrm || j > 0, n, T, &X[j * n], &sv[j], cn);
        stm(k, a[8], ldx, X, n, nr); str_(k, a[11], cn, n); str_(k, a[10], sv, nr);
    }
    free(T); free(X); free(cn); free(sv);
}
