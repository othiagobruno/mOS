/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 5, parte C: núcleo do QZ (problema generalizado).
 *
 * xLAG2, xLAGV2, xGGBAL, xGGBAK, xGGHRD, xGGHD3, xHGEQZ (real de deslocamento duplo e complexo), xLAQZ0,
 * xLAQZ1 e xTGEVC, com os passos da referência. Diferenças assumidas:
 *  - xGGHD3 faz a mesma redução de xGGHRD (rotações uma a uma, sem os blocos); xLAQZ0 usa o laço de
 *    xHGEQZ (deslocamento simples/duplo, sem a deflação agressiva): mesmos autovalores, a ordem em que
 *    saem na forma de Schur pode mudar;
 *  - xTGEVC real calcula as partes fora dos blocos com aritmética complexa (a referência usa xLALN2 com os
 *    blocos 2 x 2 reais): as componentes iniciais e a normalização são as da referência.
 */

/* ---------------------------------------------------------------- auxiliares */
static double *x5_c2r(const cd *z, long n) { double *r = ral(n); if (r && z) for (long i = 0; i < n; i++) r[i] = CR(z[i]); return r; }
static void x5_r2c(cd *z, const double *r, long n) { if (z && r) for (long i = 0; i < n; i++) z[i] = r[i]; }
static double x5_safmin(int flt) { return flt ? 1.1754943508222875e-38 : SFMIN; }
static double x5_ulp(int flt) { return flt ? 1.1920928955078125e-07 : 2.220446049250313e-16; }
/* zrot: x = c x + s y, y = c y - conj(s) x */
static void x5_zrot(long n, cd *x, long ix, cd *y, long iy, double c, cd s) {
    for (long i = 0; i < n; i++) {
        cd a = x[i * ix], b = y[i * iy];
        x[i * ix] = csc(c, a) + cmul(s, b);
        y[i * iy] = csc(c, b) - cmul(ccj(s), a);
    }
}
static double x5_frob_hs(long n, const cd *H, long ld) {
    double s = 0;
    for (long j = 0; j < n; j++) for (long i = 0; i <= MIN(j + 1, n - 1); i++) { double v = cab(H[i + j * ld]); s += v * v; }
    return sqrt(s);
}

/* ---------------------------------------------------------------- xLAG2 */
static void x5_lag2(const double *A, long lda, const double *B, long ldb, double safmin, double *scale1, double *scale2,
                    double *wr1, double *wr2, double *wi) {
    const double fuzzy1 = 1 + 1e-5;
    double rtmin = sqrt(safmin), rtmax = 1 / rtmin, safmax = 1 / safmin;
    double anorm = MAX(MAX(fabs(A[0]) + fabs(A[1]), fabs(A[lda]) + fabs(A[1 + lda])), safmin), ascale = 1 / anorm;
    double a11 = ascale * A[0], a21 = ascale * A[1], a12 = ascale * A[lda], a22 = ascale * A[1 + lda];
    double b11 = B[0], b12 = B[ldb], b22 = B[1 + ldb];
    double bmin = rtmin * MAX(MAX(fabs(b11), fabs(b12)), MAX(fabs(b22), rtmin));
    if (fabs(b11) < bmin) b11 = sgn_(bmin, b11);
    if (fabs(b22) < bmin) b22 = sgn_(bmin, b22);
    double bnorm = MAX(MAX(fabs(b11), fabs(b12) + fabs(b22)), safmin), bsize = MAX(fabs(b11), fabs(b22)), bscale = 1 / bsize;
    b11 *= bscale; b12 *= bscale; b22 *= bscale;
    double binv11 = 1 / b11, binv22 = 1 / b22, s1 = a11 * binv11, s2 = a22 * binv22, as12, as22, as11, ss, abi22, pp, shift;
    if (fabs(s1) <= fabs(s2)) {
        as12 = a12 - s1 * b12; as22 = a22 - s1 * b22; ss = a21 * (binv11 * binv22);
        abi22 = as22 * binv22 - ss * b12; pp = 0.5 * abi22; shift = s1;
    } else {
        as12 = a12 - s2 * b12; as11 = a11 - s2 * b11; ss = a21 * (binv11 * binv22);
        abi22 = -ss * b12; pp = 0.5 * (as11 * binv11 + abi22); shift = s2;
    }
    double qq = ss * as12, discr, r;
    if (fabs(pp * rtmin) >= 1) { discr = (rtmin * pp) * (rtmin * pp) + qq * safmin; r = sqrt(fabs(discr)) * rtmax; }
    else if (pp * pp + fabs(qq) <= safmin) { discr = (rtmax * pp) * (rtmax * pp) + qq * safmax; r = sqrt(fabs(discr)) * rtmin; }
    else { discr = pp * pp + qq; r = sqrt(fabs(discr)); }
    if (discr >= 0 || r == 0) {
        double sum = pp + sgn_(r, pp), diff = pp - sgn_(r, pp), wbig = shift + sum, wsmall = shift + diff;
        if (0.5 * fabs(wbig) > MAX(fabs(wsmall), safmin)) { double wdet = (a11 * a22 - a12 * a21) * (binv11 * binv22); wsmall = wdet / wbig; }
        if (pp > abi22) { *wr1 = MIN(wbig, wsmall); *wr2 = MAX(wbig, wsmall); }
        else { *wr1 = MAX(wbig, wsmall); *wr2 = MIN(wbig, wsmall); }
        *wi = 0;
    } else { *wr1 = shift + pp; *wr2 = *wr1; *wi = r; }
    double c1 = bsize * (safmin * MAX(1, ascale)), c2 = safmin * MAX(1, bnorm), c3 = bsize * safmin, c4, c5;
    c4 = (ascale <= 1 && bsize <= 1) ? MIN(1, (ascale / safmin) * bsize) : 1;
    c5 = (ascale <= 1 || bsize <= 1) ? MIN(1, ascale * bsize) : 1;
    double wabs = fabs(*wr1) + fabs(*wi);
    double wsize = MAX(MAX(safmin, c1), MAX(fuzzy1 * (wabs * c2 + c3), MIN(c4, 0.5 * MAX(wabs, c5))));
    if (wsize != 1) {
        double wscale = 1 / wsize;
        *scale1 = wsize > 1 ? (MAX(ascale, bsize) * wscale) * MIN(ascale, bsize) : (MIN(ascale, bsize) * wscale) * MAX(ascale, bsize);
        *wr1 *= wscale;
        if (*wi != 0) { *wi *= wscale; *wr2 = *wr1; *scale2 = *scale1; }
    } else { *scale1 = ascale * bsize; *scale2 = *scale1; }
    if (*wi == 0) {
        wsize = MAX(MAX(safmin, c1), MAX(fuzzy1 * (fabs(*wr2) * c2 + c3), MIN(c4, 0.5 * MAX(fabs(*wr2), c5))));
        if (wsize != 1) {
            double wscale = 1 / wsize;
            *scale2 = wsize > 1 ? (MAX(ascale, bsize) * wscale) * MIN(ascale, bsize) : (MIN(ascale, bsize) * wscale) * MAX(ascale, bsize);
            *wr2 *= wscale;
        } else *scale2 = ascale * bsize;
    }
}
/* (a, lda, b, ldb, safmin, scale1, scale2, wr1, wr2, wi) */
static void g_lag2(int k, int w, void **a) {
    long lda = NI(1), ldb = NI(3);
    double *A = ldrm(k, a[0], lda, 2, 2), *B = ldrm(k, a[2], ldb, 2, 2), s1, s2, w1, w2, wi;
    if (A && B) {
        x5_lag2(A, 2, B, 2, NR(4), &s1, &s2, &w1, &w2, &wi);
        srl(k, a[5], 0, s1); srl(k, a[6], 0, s2); srl(k, a[7], 0, w1); srl(k, a[8], 0, w2); srl(k, a[9], 0, wi);
    }
    free(A); free(B);
}

/* ---------------------------------------------------------------- xLAGV2 */
static void x5_lagv2(double *A, long lda, double *B, long ldb, double *alphar, double *alphai, double *beta,
                     double *csl, double *snl, double *csr, double *snr, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
    double safmin = x5_safmin(flt), ulp = x5_ulp(flt), r, t, wi, wr1, wr2, scale1, scale2;
    double anorm = MAX(MAX(fabs(A_(1, 1)) + fabs(A_(2, 1)), fabs(A_(1, 2)) + fabs(A_(2, 2))), safmin), ascale = 1 / anorm;
    A_(1, 1) *= ascale; A_(1, 2) *= ascale; A_(2, 1) *= ascale; A_(2, 2) *= ascale;
    double bnorm = MAX(MAX(fabs(B_(1, 1)), fabs(B_(1, 2)) + fabs(B_(2, 2))), safmin), bscale = 1 / bnorm;
    B_(1, 1) *= bscale; B_(1, 2) *= bscale; B_(2, 2) *= bscale;
    if (fabs(A_(2, 1)) <= ulp) {
        *csl = 1; *snl = 0; *csr = 1; *snr = 0; A_(2, 1) = 0; B_(2, 1) = 0; wi = 0;
    } else if (fabs(B_(1, 1)) <= ulp) {
        la_lartg(A_(1, 1), A_(2, 1), csl, snl, &r);
        *csr = 1; *snr = 0;
        r_rot(2, &A_(1, 1), lda, &A_(2, 1), lda, *csl, *snl);
        r_rot(2, &B_(1, 1), ldb, &B_(2, 1), ldb, *csl, *snl);
        A_(2, 1) = 0; B_(1, 1) = 0; B_(2, 1) = 0; wi = 0;
    } else if (fabs(B_(2, 2)) <= ulp) {
        la_lartg(A_(2, 2), A_(2, 1), csr, snr, &t);
        *snr = -*snr;
        r_rot(2, &A_(1, 1), 1, &A_(1, 2), 1, *csr, *snr);
        r_rot(2, &B_(1, 1), 1, &B_(1, 2), 1, *csr, *snr);
        *csl = 1; *snl = 0; A_(2, 1) = 0; B_(2, 1) = 0; B_(2, 2) = 0; wi = 0;
    } else {
        x5_lag2(A, lda, B, ldb, safmin, &scale1, &scale2, &wr1, &wr2, &wi);
        if (wi == 0) {
            double h1 = scale1 * A_(1, 1) - wr1 * B_(1, 1), h2 = scale1 * A_(1, 2) - wr1 * B_(1, 2), h3 = scale1 * A_(2, 2) - wr1 * B_(2, 2);
            double rr = la_lapy2(h1, h2), qq = la_lapy2(scale1 * A_(2, 1), h3);
            if (rr > qq) la_lartg(h2, h1, csr, snr, &t);
            else la_lartg(h3, scale1 * A_(2, 1), csr, snr, &t);
            *snr = -*snr;
            r_rot(2, &A_(1, 1), 1, &A_(1, 2), 1, *csr, *snr);
            r_rot(2, &B_(1, 1), 1, &B_(1, 2), 1, *csr, *snr);
            h1 = MAX(fabs(A_(1, 1)) + fabs(A_(1, 2)), fabs(A_(2, 1)) + fabs(A_(2, 2)));
            h2 = MAX(fabs(B_(1, 1)) + fabs(B_(1, 2)), fabs(B_(2, 1)) + fabs(B_(2, 2)));
            if (scale1 * h1 >= fabs(wr1) * h2) la_lartg(B_(1, 1), B_(2, 1), csl, snl, &r);
            else la_lartg(A_(1, 1), A_(2, 1), csl, snl, &r);
            r_rot(2, &A_(1, 1), lda, &A_(2, 1), lda, *csl, *snl);
            r_rot(2, &B_(1, 1), ldb, &B_(2, 1), ldb, *csl, *snl);
            A_(2, 1) = 0; B_(2, 1) = 0;
        } else {
            la_lasv2(B_(1, 1), B_(1, 2), B_(2, 2), &r, &t, snr, csr, snl, csl);
            r_rot(2, &A_(1, 1), lda, &A_(2, 1), lda, *csl, *snl);
            r_rot(2, &B_(1, 1), ldb, &B_(2, 1), ldb, *csl, *snl);
            r_rot(2, &A_(1, 1), 1, &A_(1, 2), 1, *csr, *snr);
            r_rot(2, &B_(1, 1), 1, &B_(1, 2), 1, *csr, *snr);
            B_(2, 1) = 0; B_(1, 2) = 0;
        }
    }
    A_(1, 1) *= anorm; A_(2, 1) *= anorm; A_(1, 2) *= anorm; A_(2, 2) *= anorm;
    B_(1, 1) *= bnorm; B_(2, 1) *= bnorm; B_(1, 2) *= bnorm; B_(2, 2) *= bnorm;
    if (wi == 0) {
        alphar[0] = A_(1, 1); alphar[1] = A_(2, 2); alphai[0] = 0; alphai[1] = 0; beta[0] = B_(1, 1); beta[1] = B_(2, 2);
    } else {
        alphar[0] = anorm * wr1 / scale1 / bnorm; alphai[0] = anorm * wi / scale1 / bnorm;
        alphar[1] = alphar[0]; alphai[1] = -alphai[0]; beta[0] = 1; beta[1] = 1;
    }
#undef A_
#undef B_
}
/* (a, lda, b, ldb, alphar, alphai, beta, csl, snl, csr, snr) */
static void g_lagv2(int k, int w, void **a) {
    long lda = NI(1), ldb = NI(3);
    double *A = ldrm(k, a[0], lda, 2, 2), *B = ldrm(k, a[2], ldb, 2, 2), ar[2], ai[2], be[2], c1, s1, c2, s2;
    if (A && B) {
        x5_lagv2(A, 2, B, 2, ar, ai, be, &c1, &s1, &c2, &s2, KFLT(k));
        strm(k, a[0], lda, A, 2, 2); strm(k, a[2], ldb, B, 2, 2);
        str_(k, a[4], ar, 2); str_(k, a[5], ai, 2); str_(k, a[6], be, 2);
        srl(k, a[7], 0, c1); srl(k, a[8], 0, s1); srl(k, a[9], 0, c2); srl(k, a[10], 0, s2);
    }
    free(A); free(B);
}

/* ---------------------------------------------------------------- xGGBAL / xGGBAK */
/* índices 1-based internos; ls/rs com n posições */
static void x5_ggbal(int job, long n, cd *A, long lda, cd *B, long ldb, long *pilo, long *pihi, double *ls, double *rs, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
#define NZ(i, j) (!cz(A_(i, j)) || !cz(B_(i, j)))
    if (n == 0) { *pilo = 1; *pihi = 0; return; }
    if (n == 1) { *pilo = 1; *pihi = 1; ls[0] = 1; rs[0] = 1; return; }
    if (job == 'N') { *pilo = 1; *pihi = n; for (long i = 0; i < n; i++) ls[i] = rs[i] = 1; return; }
    long k = 1, l = n, lm1 = 0, i, j, m, iflow;
    if (job != 'S') {
        /* procura de linhas e colunas que isolam autovalores */
        for (;;) {
            int achou = 0;
            lm1 = l - 1;
            for (i = l; i >= 1; i--) {
                long jp1 = 0;
                for (j = 1; j <= lm1; j++) { jp1 = j + 1; if (NZ(i, j)) break; }
                if (j > lm1) j = l;
                else {
                    long jj;
                    for (jj = jp1; jj <= l; jj++) if (NZ(i, jj)) break;
                    if (jj <= l) continue;
                    j = jp1 - 1;
                }
                achou = 1;
                break;
            }
            if (!achou) break;
            m = l; iflow = 1;
            ls[m - 1] = (double)i;
            if (i != m) { zswapr(n - k + 1, &A_(i, k), lda, &A_(m, k), lda); zswapr(n - k + 1, &B_(i, k), ldb, &B_(m, k), ldb); }
            rs[m - 1] = (double)j;
            if (j != m) { zswapr(l, &A_(1, j), 1, &A_(1, m), 1); zswapr(l, &B_(1, j), 1, &B_(1, m), 1); }
            (void)iflow;
            l = lm1;
            if (l == 1) { rs[0] = 1; ls[0] = 1; goto fim_perm; }
        }
        for (;;) {
            int achou = 0;
            for (j = k; j <= l; j++) {
                long ip1 = 0;
                for (i = k; i <= lm1; i++) { ip1 = i + 1; if (NZ(i, j)) break; }
                if (i > lm1) i = l;
                else {
                    long ii;
                    for (ii = ip1; ii <= l; ii++) if (NZ(ii, j)) break;
                    if (ii <= l) continue;
                    i = ip1 - 1;
                }
                achou = 1;
                break;
            }
            if (!achou) break;
            m = k;
            ls[m - 1] = (double)i;
            if (i != m) { zswapr(n - k + 1, &A_(i, k), lda, &A_(m, k), lda); zswapr(n - k + 1, &B_(i, k), ldb, &B_(m, k), ldb); }
            rs[m - 1] = (double)j;
            if (j != m) { zswapr(l, &A_(1, j), 1, &A_(1, m), 1); zswapr(l, &B_(1, j), 1, &B_(1, m), 1); }
            k++;
        }
    }
fim_perm:
    *pilo = k; *pihi = l;
    if (job == 'P') { for (i = k; i <= l; i++) ls[i - 1] = rs[i - 1] = 1; return; }
    if (k == l) return;
    /* escala: gradiente conjugado generalizado da referência */
    long ilo = k, ihi = l, nr = ihi - ilo + 1;
    double *wk = ral(6 * n);
    if (!wk) return;
#define W_(i, q) wk[((i) - 1) + (q) * n]
    for (i = ilo; i <= ihi; i++) { rs[i - 1] = ls[i - 1] = 0; for (int q = 0; q < 6; q++) W_(i, q) = 0; }
    const double sclfac = 10;
    double basl = log10(sclfac);
    for (i = ilo; i <= ihi; i++)
        for (j = ilo; j <= ihi; j++) {
            double ta = cab1(A_(i, j)), tb = cab1(B_(i, j));
            if (ta != 0) ta = log10(ta) / basl;
            if (tb != 0) tb = log10(tb) / basl;
            W_(i, 4) = W_(i, 4) - ta - tb;
            W_(j, 5) = W_(j, 5) - ta - tb;
        }
    double coef = 1 / (double)(2 * nr), coef2 = coef * coef, coef5 = 0.5 * coef2, beta = 0, pgamma = 0;
    long nrp2 = nr + 2, it = 1;
    for (;;) {
        double gamma = 0, ew = 0, ewc = 0;
        for (i = ilo; i <= ihi; i++) gamma += W_(i, 4) * W_(i, 4);
        for (i = ilo; i <= ihi; i++) gamma += W_(i, 5) * W_(i, 5);
        for (i = ilo; i <= ihi; i++) { ew += W_(i, 4); ewc += W_(i, 5); }
        gamma = coef * gamma - coef2 * (ew * ew + ewc * ewc) - coef5 * (ew - ewc) * (ew - ewc);
        if (gamma == 0) break;
        if (it != 1) beta = gamma / pgamma;
        double t = coef5 * (ewc - 3 * ew), tc = coef5 * (ew - 3 * ewc);
        for (i = ilo; i <= ihi; i++) { W_(i, 0) *= beta; W_(i, 1) *= beta; }
        for (i = ilo; i <= ihi; i++) { W_(i, 1) += coef * W_(i, 4); W_(i, 0) += coef * W_(i, 5); }
        for (i = ilo; i <= ihi; i++) { W_(i, 0) += tc; W_(i, 1) += t; }
        for (i = ilo; i <= ihi; i++) {
            long kount = 0; double sum = 0;
            for (j = ilo; j <= ihi; j++) {
                if (!cz(A_(i, j))) { kount++; sum += W_(j, 0); }
                if (!cz(B_(i, j))) { kount++; sum += W_(j, 0); }
            }
            W_(i, 2) = (double)kount * W_(i, 1) + sum;
        }
        for (j = ilo; j <= ihi; j++) {
            long kount = 0; double sum = 0;
            for (i = ilo; i <= ihi; i++) {
                if (!cz(A_(i, j))) { kount++; sum += W_(i, 1); }
                if (!cz(B_(i, j))) { kount++; sum += W_(i, 1); }
            }
            W_(j, 3) = (double)kount * W_(j, 0) + sum;
        }
        double sum = 0;
        for (i = ilo; i <= ihi; i++) sum += W_(i, 1) * W_(i, 2);
        for (i = ilo; i <= ihi; i++) sum += W_(i, 0) * W_(i, 3);
        double alpha = gamma / sum, cmax = 0;
        for (i = ilo; i <= ihi; i++) {
            double cor = alpha * W_(i, 1);
            if (fabs(cor) > cmax) cmax = fabs(cor);
            ls[i - 1] += cor;
            cor = alpha * W_(i, 0);
            if (fabs(cor) > cmax) cmax = fabs(cor);
            rs[i - 1] += cor;
        }
        if (cmax < 0.5) break;
        for (i = ilo; i <= ihi; i++) { W_(i, 4) -= alpha * W_(i, 2); W_(i, 5) -= alpha * W_(i, 3); }
        pgamma = gamma;
        it++;
        if (it > nrp2) break;
    }
    double sfmin = x5_safmin(flt), sfmax = 1 / sfmin;
    long lsfmin = (long)(log10(sfmin) / basl + 1), lsfmax = (long)(log10(sfmax) / basl);
    for (i = ilo; i <= ihi; i++) {
        long irab = ziamax(n - ilo + 1, &A_(i, ilo), lda);
        double rab = cab(A_(i, irab + ilo));
        irab = ziamax(n - ilo + 1, &B_(i, ilo), ldb);
        rab = MAX(rab, cab(B_(i, irab + ilo)));
        long lrab = (long)(log10(rab + sfmin) / basl + 1);
        long ir = (long)(ls[i - 1] + sgn_(0.5, ls[i - 1]));
        ir = MIN(MIN(MAX(ir, lsfmin), lsfmax), lsfmax - lrab);
        ls[i - 1] = pow(sclfac, (double)ir);
        long icab = ziamax(ihi, &A_(1, i), 1);
        double cabv = cab(A_(icab + 1, i));
        icab = ziamax(ihi, &B_(1, i), 1);
        cabv = MAX(cabv, cab(B_(icab + 1, i)));
        long lcab = (long)(log10(cabv + sfmin) / basl + 1);
        long jc = (long)(rs[i - 1] + sgn_(0.5, rs[i - 1]));
        jc = MIN(MIN(MAX(jc, lsfmin), lsfmax), lsfmax - lcab);
        rs[i - 1] = pow(sclfac, (double)jc);
    }
    for (i = ilo; i <= ihi; i++)
        for (j = ilo; j <= n; j++) { A_(i, j) = csc(ls[i - 1], A_(i, j)); B_(i, j) = csc(ls[i - 1], B_(i, j)); }
    for (j = ilo; j <= ihi; j++)
        for (i = 1; i <= ihi; i++) { A_(i, j) = csc(rs[j - 1], A_(i, j)); B_(i, j) = csc(rs[j - 1], B_(i, j)); }
    free(wk);
#undef W_
#undef NZ
#undef A_
#undef B_
}
/* (job, n, a, lda, b, ldb, ilo, ihi, lscale, rscale, work, info) */
static void g_ggbal(int k, int w, void **a) {
    INF(11);
    int job = CH(0);
    long n = NI(1), lda = NI(3), ldb = NI(5);
    CK(job != 'N' && job != 'P' && job != 'S' && job != 'B', "GGBAL", 1);
    CK(n < 0, "GGBAL", 2); CK(lda < MAX(1, n), "GGBAL", 4); CK(ldb < MAX(1, n), "GGBAL", 6);
    long ilo, ihi;
    cd *A = n ? ldm(k, a[2], lda, n, n) : 0, *B = n ? ldm(k, a[4], ldb, n, n) : 0;
    double *ls = ral(n + 1), *rs = ral(n + 1);
    if ((n == 0 || (A && B)) && ls && rs) {
        for (long i = 0; i < n; i++) { ls[i] = grl(k, a[8], i); rs[i] = grl(k, a[9], i); }
        x5_ggbal(job, n, A, n, B, n, &ilo, &ihi, ls, rs, KFLT(k));
        if (n) { stm(k, a[2], lda, A, n, n); stm(k, a[4], ldb, B, n, n); str_(k, a[8], ls, n); str_(k, a[9], rs, n); }
        is(VI(6), 0, ilo); is(VI(7), 0, n == 0 ? 0 : ihi);
    }
    free(A); free(B); free(ls); free(rs);
}
static void x5_ggbak(int job, int right, long n, long ilo, long ihi, const double *ls, const double *rs, long m, cd *V, long ldv) {
    if (n == 0 || m == 0 || job == 'N') return;
    const double *sc = right ? rs : ls;
    if (ilo != ihi && (job == 'S' || job == 'B'))
        for (long i = ilo; i <= ihi; i++) for (long j = 0; j < m; j++) V[(i - 1) + j * ldv] = csc(sc[i - 1], V[(i - 1) + j * ldv]);
    if (job == 'P' || job == 'B') {
        for (long i = ilo - 1; i >= 1; i--) { long kk = (long)sc[i - 1]; if (kk != i) zswapr(m, &V[i - 1], ldv, &V[kk - 1], ldv); }
        for (long i = ihi + 1; i <= n; i++) { long kk = (long)sc[i - 1]; if (kk != i) zswapr(m, &V[i - 1], ldv, &V[kk - 1], ldv); }
    }
}
/* (job, side, n, ilo, ihi, lscale, rscale, m, v, ldv, info) */
static void g_ggbak(int k, int w, void **a) {
    INF(10);
    int job = CH(0), sd = CH(1);
    long n = NI(2), ilo = NI(3), ihi = NI(4), m = NI(7), ldv = NI(9);
    CK(job != 'N' && job != 'P' && job != 'S' && job != 'B', "GGBAK", 1);
    CK(sd != 'R' && sd != 'L', "GGBAK", 2);
    CK(n < 0, "GGBAK", 3);
    CK(ilo < 1, "GGBAK", 4);
    CK(n == 0 && ihi == 0 && ilo != 1, "GGBAK", 4);
    CK(n > 0 && (ihi < ilo || ihi > MAX(1, n)), "GGBAK", 5);
    CK(n == 0 && ilo == 1 && ihi != 0, "GGBAK", 5);
    CK(m < 0, "GGBAK", 8); CK(ldv < MAX(1, n), "GGBAK", 10);
    if (n == 0 || m == 0 || job == 'N') return;
    cd *V = ldm(k, a[8], ldv, n, m);
    double *ls = ral(n), *rs = ral(n);
    if (V && ls && rs) {
        for (long i = 0; i < n; i++) { ls[i] = grl(k, a[5], i); rs[i] = grl(k, a[6], i); }
        x5_ggbak(job, sd == 'R', n, ilo, ihi, ls, rs, m, V, n);
        stm(k, a[8], ldv, V, n, m);
    }
    free(V); free(ls); free(rs);
}

/* ---------------------------------------------------------------- xGGHRD / xGGHD3 */
static void x5_gghrd(int iq, int iz, long n, long ilo, long ihi, cd *A, long lda, cd *B, long ldb, cd *Q, long ldq, cd *Z, long ldz) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
#define Q_(i, j) Q[((i) - 1) + ((j) - 1) * ldq]
#define Z_(i, j) Z[((i) - 1) + ((j) - 1) * ldz]
    if (iq == 'I') for (long j = 1; j <= n; j++) for (long i = 1; i <= n; i++) Q_(i, j) = i == j;
    if (iz == 'I') for (long j = 1; j <= n; j++) for (long i = 1; i <= n; i++) Z_(i, j) = i == j;
    if (n <= 1) return;
    for (long jc = 1; jc <= n - 1; jc++) for (long jr = jc + 1; jr <= n; jr++) B_(jr, jc) = 0;
    for (long jcol = ilo; jcol <= ihi - 2; jcol++)
        for (long jrow = ihi; jrow >= jcol + 2; jrow--) {
            double c; cd s, r;
            z_lartg(A_(jrow - 1, jcol), A_(jrow, jcol), &c, &s, &r);
            A_(jrow - 1, jcol) = r; A_(jrow, jcol) = 0;
            x5_zrot(n - jcol, &A_(jrow - 1, jcol + 1), lda, &A_(jrow, jcol + 1), lda, c, s);
            x5_zrot(n + 2 - jrow, &B_(jrow - 1, jrow - 1), ldb, &B_(jrow, jrow - 1), ldb, c, s);
            if (iq != 'N') x5_zrot(n, &Q_(1, jrow - 1), 1, &Q_(1, jrow), 1, c, ccj(s));
            z_lartg(B_(jrow, jrow), B_(jrow, jrow - 1), &c, &s, &r);
            B_(jrow, jrow) = r; B_(jrow, jrow - 1) = 0;
            x5_zrot(ihi, &A_(1, jrow), 1, &A_(1, jrow - 1), 1, c, s);
            x5_zrot(jrow - 1, &B_(1, jrow), 1, &B_(1, jrow - 1), 1, c, s);
            if (iz != 'N') x5_zrot(n, &Z_(1, jrow), 1, &Z_(1, jrow - 1), 1, c, s);
        }
#undef A_
#undef B_
#undef Q_
#undef Z_
}
/* (compq, compz, n, ilo, ihi, a, lda, b, ldb, q, ldq, z, ldz, [work, lwork,] info) */
static void x5_gghrd_e(int k, int w, void **a, int d3) {
    const char *nm = d3 ? "GGHD3" : "GGHRD";
    INF(d3 ? 15 : 13);
    int cq = CH(0), cz_ = CH(1);
    long n = NI(2), ilo = NI(3), ihi = NI(4), lda = NI(6), ldb = NI(8), ldq = NI(10), ldz = NI(12);
    CK(cq != 'N' && cq != 'V' && cq != 'I', nm, 1);
    CK(cz_ != 'N' && cz_ != 'V' && cz_ != 'I', nm, 2);
    CK(n < 0, nm, 3); CK(ilo < 1, nm, 4); CK(ihi > n || ihi < ilo - 1, nm, 5);
    CK(lda < MAX(1, n), nm, 7); CK(ldb < MAX(1, n), nm, 9);
    CK((cq != 'N' && ldq < n) || ldq < 1, nm, 11);
    CK((cz_ != 'N' && ldz < n) || ldz < 1, nm, 13);
    if (d3) {
        long lw = NI(14), nb = 32;
        double lwk = MAX(1.0, 6.0 * n * nb);
        CK(lw < 1 && lw != -1, nm, 15);
        if (lw == -1) { wq(k, a[13], lwk); return; }
        wq(k, a[13], lwk);
    }
    cd *A = ldm(k, a[5], lda, n, n), *B = ldm(k, a[7], ldb, n, n);
    cd *Q = cq != 'N' ? ldm(k, a[9], ldq, n, n) : 0, *Z = cz_ != 'N' ? ldm(k, a[11], ldz, n, n) : 0;
    if (n == 0 || (A && B && (cq == 'N' || Q) && (cz_ == 'N' || Z))) {
        x5_gghrd(cq, cz_, n, ilo, ihi, A, n, B, n, Q, n, Z, n);
        if (n) {
            stm(k, a[5], lda, A, n, n); stm(k, a[7], ldb, B, n, n);
            if (Q) stm(k, a[9], ldq, Q, n, n);
            if (Z) stm(k, a[11], ldz, Z, n, n);
        }
    }
    free(A); free(B); free(Q); free(Z);
}
static void g_gghrd(int k, int w, void **a) { x5_gghrd_e(k, w, a, 0); }
static void g_gghd3(int k, int w, void **a) { x5_gghrd_e(k, w, a, 1); }

/* ---------------------------------------------------------------- xHGEQZ complexo */
static long x5_zhgeqz(int schur, int ilq, int ilz, long n, long ilo, long ihi, cd *H, long ldh, cd *T, long ldt,
                      cd *alpha, cd *beta, cd *Q, long ldq, cd *Z, long ldz, int flt) {
#define H_(i, j) H[((i) - 1) + ((j) - 1) * ldh]
#define T_(i, j) T[((i) - 1) + ((j) - 1) * ldt]
#define Q_(i, j) Q[((i) - 1) + ((j) - 1) * ldq]
#define Z_(i, j) Z[((i) - 1) + ((j) - 1) * ldz]
    long in = ihi + 1 - ilo, j, jch, ilast, ifrstm, ilastm, iiter, maxit, jiter, ifirst = 0, istart;
    double safmin = x5_safmin(flt), ulp = x5_ulp(flt);
    double anorm = in > 0 ? x5_frob_hs(in, &H_(ilo, ilo), ldh) : 0, bnorm = in > 0 ? x5_frob_hs(in, &T_(ilo, ilo), ldt) : 0;
    double atol = MAX(safmin, ulp * anorm), btol = MAX(safmin, ulp * bnorm);
    double ascale = 1 / MAX(safmin, anorm), bscale = 1 / MAX(safmin, bnorm), c;
    cd s, eshift, shift, ctemp, r;
    for (j = ihi + 1; j <= n; j++) {
        double absb = cab(T_(j, j));
        if (absb > safmin) {
            cd sg = ccj(csc(1 / absb, T_(j, j)));
            T_(j, j) = absb;
            if (schur) { for (long i = 1; i < j; i++) T_(i, j) = cmul(sg, T_(i, j)); for (long i = 1; i <= j; i++) H_(i, j) = cmul(sg, H_(i, j)); }
            else H_(j, j) = cmul(sg, H_(j, j));
            if (ilz) for (long i = 1; i <= n; i++) Z_(i, j) = cmul(sg, Z_(i, j));
        } else T_(j, j) = 0;
        alpha[j - 1] = H_(j, j); beta[j - 1] = T_(j, j);
    }
    if (ihi < ilo) goto fim;
    ilast = ihi;
    if (schur) { ifrstm = 1; ilastm = n; } else { ifrstm = ilo; ilastm = ihi; }
    iiter = 0; eshift = 0; maxit = 30 * (ihi - ilo + 1);
    for (jiter = 1; jiter <= maxit; jiter++) {
        int ilazro, ilazr2;
        if (ilast == ilo) goto l60;
        if (cab1(H_(ilast, ilast - 1)) <= MAX(safmin, ulp * (cab1(H_(ilast, ilast)) + cab1(H_(ilast - 1, ilast - 1))))) {
            H_(ilast, ilast - 1) = 0; goto l60;
        }
        if (cab(T_(ilast, ilast)) <= btol) { T_(ilast, ilast) = 0; goto l50; }
        for (j = ilast - 1; j >= ilo; j--) {
            if (j == ilo) ilazro = 1;
            else if (cab1(H_(j, j - 1)) <= MAX(safmin, ulp * (cab1(H_(j, j)) + cab1(H_(j - 1, j - 1))))) { H_(j, j - 1) = 0; ilazro = 1; }
            else ilazro = 0;
            if (cab(T_(j, j)) < btol) {
                T_(j, j) = 0;
                ilazr2 = 0;
                if (!ilazro)
                    if (cab1(H_(j, j - 1)) * (ascale * cab1(H_(j + 1, j))) <= cab1(H_(j, j)) * (ascale * atol)) ilazr2 = 1;
                if (ilazro || ilazr2) {
                    for (jch = j; jch <= ilast - 1; jch++) {
                        z_lartg(H_(jch, jch), H_(jch + 1, jch), &c, &s, &r);
                        H_(jch, jch) = r; H_(jch + 1, jch) = 0;
                        x5_zrot(ilastm - jch, &H_(jch, jch + 1), ldh, &H_(jch + 1, jch + 1), ldh, c, s);
                        x5_zrot(ilastm - jch, &T_(jch, jch + 1), ldt, &T_(jch + 1, jch + 1), ldt, c, s);
                        if (ilq) x5_zrot(n, &Q_(1, jch), 1, &Q_(1, jch + 1), 1, c, ccj(s));
                        if (ilazr2) H_(jch, jch - 1) = csc(c, H_(jch, jch - 1));
                        ilazr2 = 0;
                        if (cab1(T_(jch + 1, jch + 1)) >= btol) {
                            if (jch + 1 >= ilast) goto l60;
                            ifirst = jch + 1; goto l70;
                        }
                        T_(jch + 1, jch + 1) = 0;
                    }
                    goto l50;
                } else {
                    for (jch = j; jch <= ilast - 1; jch++) {
                        z_lartg(T_(jch, jch + 1), T_(jch + 1, jch + 1), &c, &s, &r);
                        T_(jch, jch + 1) = r; T_(jch + 1, jch + 1) = 0;
                        if (jch < ilastm - 1) x5_zrot(ilastm - jch - 1, &T_(jch, jch + 2), ldt, &T_(jch + 1, jch + 2), ldt, c, s);
                        x5_zrot(ilastm - jch + 2, &H_(jch, jch - 1), ldh, &H_(jch + 1, jch - 1), ldh, c, s);
                        if (ilq) x5_zrot(n, &Q_(1, jch), 1, &Q_(1, jch + 1), 1, c, ccj(s));
                        z_lartg(H_(jch + 1, jch), H_(jch + 1, jch - 1), &c, &s, &r);
                        H_(jch + 1, jch) = r; H_(jch + 1, jch - 1) = 0;
                        x5_zrot(jch + 1 - ifrstm, &H_(ifrstm, jch), 1, &H_(ifrstm, jch - 1), 1, c, s);
                        x5_zrot(jch - ifrstm, &T_(ifrstm, jch), 1, &T_(ifrstm, jch - 1), 1, c, s);
                        if (ilz) x5_zrot(n, &Z_(1, jch), 1, &Z_(1, jch - 1), 1, c, s);
                    }
                    goto l50;
                }
            } else if (ilazro) { ifirst = j; goto l70; }
        }
        return 2 * n + 1;
    l50:
        z_lartg(H_(ilast, ilast), H_(ilast, ilast - 1), &c, &s, &r);
        H_(ilast, ilast) = r; H_(ilast, ilast - 1) = 0;
        x5_zrot(ilast - ifrstm, &H_(ifrstm, ilast), 1, &H_(ifrstm, ilast - 1), 1, c, s);
        x5_zrot(ilast - ifrstm, &T_(ifrstm, ilast), 1, &T_(ifrstm, ilast - 1), 1, c, s);
        if (ilz) x5_zrot(n, &Z_(1, ilast), 1, &Z_(1, ilast - 1), 1, c, s);
    l60: {
            double absb = cab(T_(ilast, ilast));
            if (absb > safmin) {
                cd sg = ccj(csc(1 / absb, T_(ilast, ilast)));
                T_(ilast, ilast) = absb;
                if (schur) {
                    for (long i = ifrstm; i < ilast; i++) T_(i, ilast) = cmul(sg, T_(i, ilast));
                    for (long i = ifrstm; i <= ilast; i++) H_(i, ilast) = cmul(sg, H_(i, ilast));
                } else H_(ilast, ilast) = cmul(sg, H_(ilast, ilast));
                if (ilz) for (long i = 1; i <= n; i++) Z_(i, ilast) = cmul(sg, Z_(i, ilast));
            } else T_(ilast, ilast) = 0;
            alpha[ilast - 1] = H_(ilast, ilast); beta[ilast - 1] = T_(ilast, ilast);
            ilast--;
            if (ilast < ilo) goto fim;
            iiter = 0; eshift = 0;
            if (!schur) { ilastm = ilast; if (ifrstm > ilast) ifrstm = ilo; }
            continue;
        }
    l70:
        iiter++;
        if (!schur) ifrstm = ifirst;
        if ((iiter / 10) * 10 != iiter) {
            cd u12 = cdv(csc(bscale, T_(ilast - 1, ilast)), csc(bscale, T_(ilast, ilast)));
            cd ad11 = cdv(csc(ascale, H_(ilast - 1, ilast - 1)), csc(bscale, T_(ilast - 1, ilast - 1)));
            cd ad21 = cdv(csc(ascale, H_(ilast, ilast - 1)), csc(bscale, T_(ilast - 1, ilast - 1)));
            cd ad12 = cdv(csc(ascale, H_(ilast - 1, ilast)), csc(bscale, T_(ilast, ilast)));
            cd ad22 = cdv(csc(ascale, H_(ilast, ilast)), csc(bscale, T_(ilast, ilast)));
            cd abi22 = ad22 - cmul(u12, ad21), abi12 = ad12 - cmul(u12, ad11);
            shift = abi22;
            ctemp = cmul(zsqrt_(abi12), zsqrt_(ad21));
            double temp = cab1(ctemp);
            if (!cz(ctemp)) {
                cd x = csc(0.5, ad11 - shift);
                double temp2 = cab1(x);
                temp = MAX(temp, cab1(x));
                cd xt = csc(1 / temp, x), ct = csc(1 / temp, ctemp);
                cd y = csc(temp, zsqrt_(cmul(xt, xt) + cmul(ct, ct)));
                if (temp2 > 0) {
                    cd xx = csc(1 / temp2, x);
                    if (CR(xx) * CR(y) + CI(xx) * CI(y) < 0) y = -y;
                }
                shift = shift - cmul(ctemp, cdv(ctemp, x + y));
            }
        } else {
            if ((iiter / 20) * 20 == iiter && bscale * cab1(T_(ilast, ilast)) > safmin)
                eshift = eshift + cdv(csc(ascale, H_(ilast, ilast)), csc(bscale, T_(ilast, ilast)));
            else
                eshift = eshift + cdv(csc(ascale, H_(ilast, ilast - 1)), csc(bscale, T_(ilast - 1, ilast - 1)));
            shift = eshift;
        }
        for (j = ilast - 1; j >= ifirst + 1; j--) {
            istart = j;
            ctemp = csc(ascale, H_(j, j)) - cmul(shift, csc(bscale, T_(j, j)));
            double temp = cab1(ctemp), temp2 = ascale * cab1(H_(j + 1, j)), tempr = MAX(temp, temp2);
            if (tempr < 1 && tempr != 0) { temp /= tempr; temp2 /= tempr; }
            if (cab1(H_(j, j - 1)) * temp2 <= temp * atol) goto l90;
        }
        istart = ifirst;
        ctemp = csc(ascale, H_(ifirst, ifirst)) - cmul(shift, csc(bscale, T_(ifirst, ifirst)));
    l90: {
            cd ctemp2 = csc(ascale, H_(istart + 1, istart)), ctemp3;
            z_lartg(ctemp, ctemp2, &c, &s, &ctemp3);
            for (j = istart; j <= ilast - 1; j++) {
                if (j > istart) {
                    z_lartg(H_(j, j - 1), H_(j + 1, j - 1), &c, &s, &r);
                    H_(j, j - 1) = r; H_(j + 1, j - 1) = 0;
                }
                for (long jc = j; jc <= ilastm; jc++) {
                    cd t1 = csc(c, H_(j, jc)) + cmul(s, H_(j + 1, jc));
                    H_(j + 1, jc) = -cmul(ccj(s), H_(j, jc)) + csc(c, H_(j + 1, jc));
                    H_(j, jc) = t1;
                    cd t2 = csc(c, T_(j, jc)) + cmul(s, T_(j + 1, jc));
                    T_(j + 1, jc) = -cmul(ccj(s), T_(j, jc)) + csc(c, T_(j + 1, jc));
                    T_(j, jc) = t2;
                }
                if (ilq)
                    for (long jr = 1; jr <= n; jr++) {
                        cd t1 = csc(c, Q_(jr, j)) + cmul(ccj(s), Q_(jr, j + 1));
                        Q_(jr, j + 1) = -cmul(s, Q_(jr, j)) + csc(c, Q_(jr, j + 1));
                        Q_(jr, j) = t1;
                    }
                z_lartg(T_(j + 1, j + 1), T_(j + 1, j), &c, &s, &r);
                T_(j + 1, j + 1) = r; T_(j + 1, j) = 0;
                for (long jr = ifrstm; jr <= MIN(j + 2, ilast); jr++) {
                    cd t1 = csc(c, H_(jr, j + 1)) + cmul(s, H_(jr, j));
                    H_(jr, j) = -cmul(ccj(s), H_(jr, j + 1)) + csc(c, H_(jr, j));
                    H_(jr, j + 1) = t1;
                }
                for (long jr = ifrstm; jr <= j; jr++) {
                    cd t1 = csc(c, T_(jr, j + 1)) + cmul(s, T_(jr, j));
                    T_(jr, j) = -cmul(ccj(s), T_(jr, j + 1)) + csc(c, T_(jr, j));
                    T_(jr, j + 1) = t1;
                }
                if (ilz)
                    for (long jr = 1; jr <= n; jr++) {
                        cd t1 = csc(c, Z_(jr, j + 1)) + cmul(s, Z_(jr, j));
                        Z_(jr, j) = -cmul(ccj(s), Z_(jr, j + 1)) + csc(c, Z_(jr, j));
                        Z_(jr, j + 1) = t1;
                    }
            }
        }
    }
    return ilast;
fim:
    for (j = 1; j <= ilo - 1; j++) {
        double absb = cab(T_(j, j));
        if (absb > safmin) {
            cd sg = ccj(csc(1 / absb, T_(j, j)));
            T_(j, j) = absb;
            if (schur) { for (long i = 1; i < j; i++) T_(i, j) = cmul(sg, T_(i, j)); for (long i = 1; i <= j; i++) H_(i, j) = cmul(sg, H_(i, j)); }
            else H_(j, j) = cmul(sg, H_(j, j));
            if (ilz) for (long i = 1; i <= n; i++) Z_(i, j) = cmul(sg, Z_(i, j));
        } else T_(j, j) = 0;
        alpha[j - 1] = H_(j, j); beta[j - 1] = T_(j, j);
    }
    return 0;
#undef H_
#undef T_
#undef Q_
#undef Z_
}

/* ---------------------------------------------------------------- xHGEQZ real (deslocamento duplo de Francis) */
static long x5_dhgeqz(int schur, int ilq, int ilz, long n, long ilo, long ihi, double *H, long ldh, double *T, long ldt,
                      double *alphar, double *alphai, double *beta, double *Q, long ldq, double *Z, long ldz, int flt) {
#define H_(i, j) H[((i) - 1) + ((j) - 1) * ldh]
#define T_(i, j) T[((i) - 1) + ((j) - 1) * ldt]
#define Q_(i, j) Q[((i) - 1) + ((j) - 1) * ldq]
#define Z_(i, j) Z[((i) - 1) + ((j) - 1) * ldz]
    const double safety = 100;
    long in = ihi + 1 - ilo, j, jch, jr, jc, ilast, ifrstm, ilastm, iiter, maxit, jiter, ifirst = 0, istart;
    double safmin = x5_safmin(flt), safmax = 1 / safmin, ulp = x5_ulp(flt), c, s, temp, temp2, tempr, eshift, s1, wr, wr2, wi, s2;
    double anorm = 0, bnorm = 0;
    {
        double sa = 0, sb = 0;
        for (long q = 1; q <= in; q++) for (long p = 1; p <= MIN(q + 1, in); p++) {
            double x = H_(ilo + p - 1, ilo + q - 1), y = T_(ilo + p - 1, ilo + q - 1); sa += x * x; sb += y * y;
        }
        anorm = sqrt(sa); bnorm = sqrt(sb);
    }
    double atol = MAX(safmin, ulp * anorm), btol = MAX(safmin, ulp * bnorm);
    double ascale = 1 / MAX(safmin, anorm), bscale = 1 / MAX(safmin, bnorm);
    double v[3], tau;
    for (j = ihi + 1; j <= n; j++) {
        if (T_(j, j) < 0) {
            if (schur) for (jr = 1; jr <= j; jr++) { H_(jr, j) = -H_(jr, j); T_(jr, j) = -T_(jr, j); }
            else { H_(j, j) = -H_(j, j); T_(j, j) = -T_(j, j); }
            if (ilz) for (jr = 1; jr <= n; jr++) Z_(jr, j) = -Z_(jr, j);
        }
        alphar[j - 1] = H_(j, j); alphai[j - 1] = 0; beta[j - 1] = T_(j, j);
    }
    if (ihi < ilo) goto fim;
    ilast = ihi;
    if (schur) { ifrstm = 1; ilastm = n; } else { ifrstm = ilo; ilastm = ihi; }
    iiter = 0; eshift = 0; maxit = 30 * (ihi - ilo + 1);
    for (jiter = 1; jiter <= maxit; jiter++) {
        int ilazro, ilazr2;
        if (ilast == ilo) goto l80;
        if (fabs(H_(ilast, ilast - 1)) <= MAX(safmin, ulp * (fabs(H_(ilast, ilast)) + fabs(H_(ilast - 1, ilast - 1))))) {
            H_(ilast, ilast - 1) = 0; goto l80;
        }
        if (fabs(T_(ilast, ilast)) <= btol) { T_(ilast, ilast) = 0; goto l70; }
        for (j = ilast - 1; j >= ilo; j--) {
            if (j == ilo) ilazro = 1;
            else if (fabs(H_(j, j - 1)) <= MAX(safmin, ulp * (fabs(H_(j, j)) + fabs(H_(j - 1, j - 1))))) { H_(j, j - 1) = 0; ilazro = 1; }
            else ilazro = 0;
            if (fabs(T_(j, j)) < btol) {
                T_(j, j) = 0;
                ilazr2 = 0;
                if (!ilazro) {
                    temp = fabs(H_(j, j - 1)); temp2 = fabs(H_(j, j)); tempr = MAX(temp, temp2);
                    if (tempr < 1 && tempr != 0) { temp /= tempr; temp2 /= tempr; }
                    if (temp * (ascale * fabs(H_(j + 1, j))) <= temp2 * (ascale * atol)) ilazr2 = 1;
                }
                if (ilazro || ilazr2) {
                    for (jch = j; jch <= ilast - 1; jch++) {
                        temp = H_(jch, jch);
                        la_lartg(temp, H_(jch + 1, jch), &c, &s, &H_(jch, jch));
                        H_(jch + 1, jch) = 0;
                        r_rot(ilastm - jch, &H_(jch, jch + 1), ldh, &H_(jch + 1, jch + 1), ldh, c, s);
                        r_rot(ilastm - jch, &T_(jch, jch + 1), ldt, &T_(jch + 1, jch + 1), ldt, c, s);
                        if (ilq) r_rot(n, &Q_(1, jch), 1, &Q_(1, jch + 1), 1, c, s);
                        if (ilazr2) H_(jch, jch - 1) *= c;
                        ilazr2 = 0;
                        if (fabs(T_(jch + 1, jch + 1)) >= btol) {
                            if (jch + 1 >= ilast) goto l80;
                            ifirst = jch + 1; goto l110;
                        }
                        T_(jch + 1, jch + 1) = 0;
                    }
                    goto l70;
                } else {
                    for (jch = j; jch <= ilast - 1; jch++) {
                        temp = T_(jch, jch + 1);
                        la_lartg(temp, T_(jch + 1, jch + 1), &c, &s, &T_(jch, jch + 1));
                        T_(jch + 1, jch + 1) = 0;
                        if (jch < ilastm - 1) r_rot(ilastm - jch - 1, &T_(jch, jch + 2), ldt, &T_(jch + 1, jch + 2), ldt, c, s);
                        r_rot(ilastm - jch + 2, &H_(jch, jch - 1), ldh, &H_(jch + 1, jch - 1), ldh, c, s);
                        if (ilq) r_rot(n, &Q_(1, jch), 1, &Q_(1, jch + 1), 1, c, s);
                        temp = H_(jch + 1, jch);
                        la_lartg(temp, H_(jch + 1, jch - 1), &c, &s, &H_(jch + 1, jch));
                        H_(jch + 1, jch - 1) = 0;
                        r_rot(jch + 1 - ifrstm, &H_(ifrstm, jch), 1, &H_(ifrstm, jch - 1), 1, c, s);
                        r_rot(jch - ifrstm, &T_(ifrstm, jch), 1, &T_(ifrstm, jch - 1), 1, c, s);
                        if (ilz) r_rot(n, &Z_(1, jch), 1, &Z_(1, jch - 1), 1, c, s);
                    }
                    goto l70;
                }
            } else if (ilazro) { ifirst = j; goto l110; }
        }
        return n + 1;
    l70:
        temp = H_(ilast, ilast);
        la_lartg(temp, H_(ilast, ilast - 1), &c, &s, &H_(ilast, ilast));
        H_(ilast, ilast - 1) = 0;
        r_rot(ilast - ifrstm, &H_(ifrstm, ilast), 1, &H_(ifrstm, ilast - 1), 1, c, s);
        r_rot(ilast - ifrstm, &T_(ifrstm, ilast), 1, &T_(ifrstm, ilast - 1), 1, c, s);
        if (ilz) r_rot(n, &Z_(1, ilast), 1, &Z_(1, ilast - 1), 1, c, s);
    l80:
        if (T_(ilast, ilast) < 0) {
            if (schur) for (j = ifrstm; j <= ilast; j++) { H_(j, ilast) = -H_(j, ilast); T_(j, ilast) = -T_(j, ilast); }
            else { H_(ilast, ilast) = -H_(ilast, ilast); T_(ilast, ilast) = -T_(ilast, ilast); }
            if (ilz) for (j = 1; j <= n; j++) Z_(j, ilast) = -Z_(j, ilast);
        }
        alphar[ilast - 1] = H_(ilast, ilast); alphai[ilast - 1] = 0; beta[ilast - 1] = T_(ilast, ilast);
        ilast--;
        if (ilast < ilo) goto fim;
        iiter = 0; eshift = 0;
        if (!schur) { ilastm = ilast; if (ifrstm > ilast) ifrstm = ilo; }
        continue;
    l110:
        iiter++;
        if (!schur) ifrstm = ifirst;
        if ((iiter / 10) * 10 == iiter) {
            if (((double)maxit * safmin) * fabs(H_(ilast, ilast - 1)) < fabs(T_(ilast - 1, ilast - 1)))
                eshift = H_(ilast, ilast - 1) / T_(ilast - 1, ilast - 1);
            else
                eshift = eshift + 1 / (safmin * (double)maxit);
            s1 = 1; wr = eshift;
        } else {
            x5_lag2(&H_(ilast - 1, ilast - 1), ldh, &T_(ilast - 1, ilast - 1), ldt, safmin * safety, &s1, &s2, &wr, &wr2, &wi);
            if (fabs((wr / s1) * T_(ilast, ilast) - H_(ilast, ilast)) > fabs((wr2 / s2) * T_(ilast, ilast) - H_(ilast, ilast))) {
                temp = wr; wr = wr2; wr2 = temp; temp = s1; s1 = s2; s2 = temp;
            }
            if (wi != 0) goto l200;
        }
        {
            double scale;
            temp = MIN(ascale, 1) * (0.5 * safmax);
            scale = s1 > temp ? temp / s1 : 1;
            temp = MIN(bscale, 1) * (0.5 * safmax);
            if (fabs(wr) > temp) scale = MIN(scale, temp / fabs(wr));
            s1 = scale * s1; wr = scale * wr;
        }
        for (j = ilast - 1; j >= ifirst + 1; j--) {
            istart = j;
            temp = fabs(s1 * H_(j, j - 1)); temp2 = fabs(s1 * H_(j, j) - wr * T_(j, j)); tempr = MAX(temp, temp2);
            if (tempr < 1 && tempr != 0) { temp /= tempr; temp2 /= tempr; }
            if (fabs((ascale * H_(j + 1, j)) * temp) <= (ascale * atol) * temp2) goto l130;
        }
        istart = ifirst;
    l130:
        temp = s1 * H_(istart, istart) - wr * T_(istart, istart);
        temp2 = s1 * H_(istart + 1, istart);
        la_lartg(temp, temp2, &c, &s, &tempr);
        for (j = istart; j <= ilast - 1; j++) {
            if (j > istart) {
                temp = H_(j, j - 1);
                la_lartg(temp, H_(j + 1, j - 1), &c, &s, &H_(j, j - 1));
                H_(j + 1, j - 1) = 0;
            }
            for (jc = j; jc <= ilastm; jc++) {
                temp = c * H_(j, jc) + s * H_(j + 1, jc);
                H_(j + 1, jc) = -s * H_(j, jc) + c * H_(j + 1, jc);
                H_(j, jc) = temp;
                temp2 = c * T_(j, jc) + s * T_(j + 1, jc);
                T_(j + 1, jc) = -s * T_(j, jc) + c * T_(j + 1, jc);
                T_(j, jc) = temp2;
            }
            if (ilq) for (jr = 1; jr <= n; jr++) {
                temp = c * Q_(jr, j) + s * Q_(jr, j + 1);
                Q_(jr, j + 1) = -s * Q_(jr, j) + c * Q_(jr, j + 1);
                Q_(jr, j) = temp;
            }
            temp = T_(j + 1, j + 1);
            la_lartg(temp, T_(j + 1, j), &c, &s, &T_(j + 1, j + 1));
            T_(j + 1, j) = 0;
            for (jr = ifrstm; jr <= MIN(j + 2, ilast); jr++) {
                temp = c * H_(jr, j + 1) + s * H_(jr, j);
                H_(jr, j) = -s * H_(jr, j + 1) + c * H_(jr, j);
                H_(jr, j + 1) = temp;
            }
            for (jr = ifrstm; jr <= j; jr++) {
                temp = c * T_(jr, j + 1) + s * T_(jr, j);
                T_(jr, j) = -s * T_(jr, j + 1) + c * T_(jr, j);
                T_(jr, j + 1) = temp;
            }
            if (ilz) for (jr = 1; jr <= n; jr++) {
                temp = c * Z_(jr, j + 1) + s * Z_(jr, j);
                Z_(jr, j) = -s * Z_(jr, j + 1) + c * Z_(jr, j);
                Z_(jr, j + 1) = temp;
            }
        }
        continue;
    l200:
        if (ifirst + 1 == ilast) {
            double b11, b22, sr, cr, sl, cl;
            la_lasv2(T_(ilast - 1, ilast - 1), T_(ilast - 1, ilast), T_(ilast, ilast), &b22, &b11, &sr, &cr, &sl, &cl);
            if (b11 < 0) { cr = -cr; sr = -sr; b11 = -b11; b22 = -b22; }
            r_rot(ilastm + 1 - ifirst, &H_(ilast - 1, ilast - 1), ldh, &H_(ilast, ilast - 1), ldh, cl, sl);
            r_rot(ilast + 1 - ifrstm, &H_(ifrstm, ilast - 1), 1, &H_(ifrstm, ilast), 1, cr, sr);
            if (ilast < ilastm) r_rot(ilastm - ilast, &T_(ilast - 1, ilast + 1), ldt, &T_(ilast, ilast + 1), ldt, cl, sl);
            if (ifrstm < ilast - 1) r_rot(ifirst - ifrstm, &T_(ifrstm, ilast - 1), 1, &T_(ifrstm, ilast), 1, cr, sr);
            if (ilq) r_rot(n, &Q_(1, ilast - 1), 1, &Q_(1, ilast), 1, cl, sl);
            if (ilz) r_rot(n, &Z_(1, ilast - 1), 1, &Z_(1, ilast), 1, cr, sr);
            T_(ilast - 1, ilast - 1) = b11; T_(ilast - 1, ilast) = 0; T_(ilast, ilast - 1) = 0; T_(ilast, ilast) = b22;
            if (b22 < 0) {
                for (j = ifrstm; j <= ilast; j++) { H_(j, ilast) = -H_(j, ilast); T_(j, ilast) = -T_(j, ilast); }
                if (ilz) for (j = 1; j <= n; j++) Z_(j, ilast) = -Z_(j, ilast);
                b22 = -b22;
            }
            x5_lag2(&H_(ilast - 1, ilast - 1), ldh, &T_(ilast - 1, ilast - 1), ldt, safmin * safety, &s1, &temp, &wr, &temp2, &wi);
            if (wi == 0) continue;
            double s1inv = 1 / s1;
            double a11 = H_(ilast - 1, ilast - 1), a21 = H_(ilast, ilast - 1), a12 = H_(ilast - 1, ilast), a22 = H_(ilast, ilast);
            double c11r = s1 * a11 - wr * b11, c11i = -wi * b11, c12 = s1 * a12, c21 = s1 * a21, c22r = s1 * a22 - wr * b22, c22i = -wi * b22;
            double cz, szr, szi, cq, sqr, sqi, t1, tempi;
            if (fabs(c11r) + fabs(c11i) + fabs(c12) > fabs(c21) + fabs(c22r) + fabs(c22i)) {
                t1 = la_lapy3(c12, c11r, c11i); cz = c12 / t1; szr = -c11r / t1; szi = -c11i / t1;
            } else {
                cz = la_lapy2(c22r, c22i);
                if (cz <= safmin) { cz = 0; szr = 1; szi = 0; }
                else {
                    tempr = c22r / cz; tempi = c22i / cz; t1 = la_lapy2(cz, c21);
                    cz = cz / t1; szr = -c21 * tempr / t1; szi = c21 * tempi / t1;
                }
            }
            double an = fabs(a11) + fabs(a12) + fabs(a21) + fabs(a22), bn = fabs(b11) + fabs(b22), wabs = fabs(wr) + fabs(wi);
            if (s1 * an > wabs * bn) { cq = cz * b11; sqr = szr * b22; sqi = -szi * b22; }
            else {
                double a1r = cz * a11 + szr * a12, a1i = szi * a12, a2r = cz * a21 + szr * a22, a2i = szi * a22;
                cq = la_lapy2(a1r, a1i);
                if (cq <= safmin) { cq = 0; sqr = 1; sqi = 0; }
                else { tempr = a1r / cq; tempi = a1i / cq; sqr = tempr * a2r + tempi * a2i; sqi = tempi * a2r - tempr * a2i; }
            }
            t1 = la_lapy3(cq, sqr, sqi); cq /= t1; sqr /= t1; sqi /= t1;
            tempr = sqr * szr - sqi * szi; tempi = sqr * szi + sqi * szr;
            double b1r = cq * cz * b11 + tempr * b22, b1i = tempi * b22, b1a = la_lapy2(b1r, b1i);
            double b2r = cq * cz * b22 + tempr * b11, b2i = -tempi * b11, b2a = la_lapy2(b2r, b2i);
            beta[ilast - 2] = b1a; beta[ilast - 1] = b2a;
            alphar[ilast - 2] = (wr * b1a) * s1inv; alphai[ilast - 2] = (wi * b1a) * s1inv;
            alphar[ilast - 1] = (wr * b2a) * s1inv; alphai[ilast - 1] = -(wi * b2a) * s1inv;
            ilast = ifirst - 1;
            if (ilast < ilo) goto fim;
            iiter = 0; eshift = 0;
            if (!schur) { ilastm = ilast; if (ifrstm > ilast) ifrstm = ilo; }
            continue;
        } else {
            double ad11 = (ascale * H_(ilast - 1, ilast - 1)) / (bscale * T_(ilast - 1, ilast - 1));
            double ad21 = (ascale * H_(ilast, ilast - 1)) / (bscale * T_(ilast - 1, ilast - 1));
            double ad12 = (ascale * H_(ilast - 1, ilast)) / (bscale * T_(ilast, ilast));
            double ad22 = (ascale * H_(ilast, ilast)) / (bscale * T_(ilast, ilast));
            double u12 = T_(ilast - 1, ilast) / T_(ilast, ilast);
            double ad11l = (ascale * H_(ifirst, ifirst)) / (bscale * T_(ifirst, ifirst));
            double ad21l = (ascale * H_(ifirst + 1, ifirst)) / (bscale * T_(ifirst, ifirst));
            double ad12l = (ascale * H_(ifirst, ifirst + 1)) / (bscale * T_(ifirst + 1, ifirst + 1));
            double ad22l = (ascale * H_(ifirst + 1, ifirst + 1)) / (bscale * T_(ifirst + 1, ifirst + 1));
            double ad32l = (ascale * H_(ifirst + 2, ifirst + 1)) / (bscale * T_(ifirst + 1, ifirst + 1));
            double u12l = T_(ifirst, ifirst + 1) / T_(ifirst + 1, ifirst + 1);
            v[0] = (ad11 - ad11l) * (ad22 - ad11l) - ad12 * ad21 + ad21 * u12 * ad11l + (ad12l - ad11l * u12l) * ad21l;
            v[1] = ((ad22l - ad11l) - ad21l * u12l - (ad11 - ad11l) - (ad22 - ad11l) + ad21 * u12) * ad21l;
            v[2] = ad32l * ad21l;
            istart = ifirst;
            tau = r_larfg(3, &v[0], &v[1]);
            v[0] = 1;
            for (j = istart; j <= ilast - 2; j++) {
                if (j > istart) {
                    v[1] = H_(j + 1, j - 1); v[2] = H_(j + 2, j - 1);
                    tau = r_larfg(3, &H_(j, j - 1), &v[1]);
                    v[0] = 1;
                    H_(j + 1, j - 1) = 0; H_(j + 2, j - 1) = 0;
                }
                double t2 = tau * v[1], t3 = tau * v[2];
                for (jc = j; jc <= ilastm; jc++) {
                    temp = H_(j, jc) + v[1] * H_(j + 1, jc) + v[2] * H_(j + 2, jc);
                    H_(j, jc) -= temp * tau; H_(j + 1, jc) -= temp * t2; H_(j + 2, jc) -= temp * t3;
                    temp2 = T_(j, jc) + v[1] * T_(j + 1, jc) + v[2] * T_(j + 2, jc);
                    T_(j, jc) -= temp2 * tau; T_(j + 1, jc) -= temp2 * t2; T_(j + 2, jc) -= temp2 * t3;
                }
                if (ilq) for (jr = 1; jr <= n; jr++) {
                    temp = Q_(jr, j) + v[1] * Q_(jr, j + 1) + v[2] * Q_(jr, j + 2);
                    Q_(jr, j) -= temp * tau; Q_(jr, j + 1) -= temp * t2; Q_(jr, j + 2) -= temp * t3;
                }
                int ilpivt = 0;
                double w11, w21, w12, w22, u1, u2, scale;
                temp = MAX(fabs(T_(j + 1, j + 1)), fabs(T_(j + 1, j + 2)));
                temp2 = MAX(fabs(T_(j + 2, j + 1)), fabs(T_(j + 2, j + 2)));
                if (MAX(temp, temp2) < safmin) { scale = 0; u1 = 1; u2 = 0; goto l250; }
                else if (temp >= temp2) {
                    w11 = T_(j + 1, j + 1); w21 = T_(j + 2, j + 1); w12 = T_(j + 1, j + 2); w22 = T_(j + 2, j + 2);
                    u1 = T_(j + 1, j); u2 = T_(j + 2, j);
                } else {
                    w21 = T_(j + 1, j + 1); w11 = T_(j + 2, j + 1); w22 = T_(j + 1, j + 2); w12 = T_(j + 2, j + 2);
                    u2 = T_(j + 1, j); u1 = T_(j + 2, j);
                }
                if (fabs(w12) > fabs(w11)) {
                    ilpivt = 1;
                    temp = w12; temp2 = w22; w12 = w11; w22 = w21; w11 = temp; w21 = temp2;
                }
                temp = w21 / w11;
                u2 = u2 - temp * u1; w22 = w22 - temp * w12; w21 = 0;
                scale = 1;
                if (fabs(w22) < safmin) { scale = 0; u2 = 1; u1 = -w12 / w11; goto l250; }
                if (fabs(w22) < fabs(u2)) scale = fabs(w22 / u2);
                if (fabs(w11) < fabs(u1)) scale = MIN(scale, fabs(w11 / u1));
                u2 = (scale * u2) / w22;
                u1 = (scale * u1 - w12 * u2) / w11;
            l250:
                if (ilpivt) { temp = u2; u2 = u1; u1 = temp; }
                {
                    double t1 = sqrt(scale * scale + u1 * u1 + u2 * u2);
                    tau = 1 + scale / t1;
                    double vs = -1 / (scale + t1);
                    v[0] = 1; v[1] = vs * u1; v[2] = vs * u2;
                }
                t2 = tau * v[1]; t3 = tau * v[2];
                for (jr = ifrstm; jr <= MIN(j + 3, ilast); jr++) {
                    temp = H_(jr, j) + v[1] * H_(jr, j + 1) + v[2] * H_(jr, j + 2);
                    H_(jr, j) -= temp * tau; H_(jr, j + 1) -= temp * t2; H_(jr, j + 2) -= temp * t3;
                }
                for (jr = ifrstm; jr <= j + 2; jr++) {
                    temp = T_(jr, j) + v[1] * T_(jr, j + 1) + v[2] * T_(jr, j + 2);
                    T_(jr, j) -= temp * tau; T_(jr, j + 1) -= temp * t2; T_(jr, j + 2) -= temp * t3;
                }
                if (ilz) for (jr = 1; jr <= n; jr++) {
                    temp = Z_(jr, j) + v[1] * Z_(jr, j + 1) + v[2] * Z_(jr, j + 2);
                    Z_(jr, j) -= temp * tau; Z_(jr, j + 1) -= temp * t2; Z_(jr, j + 2) -= temp * t3;
                }
                T_(j + 1, j) = 0; T_(j + 2, j) = 0;
            }
            j = ilast - 1;
            temp = H_(j, j - 1);
            la_lartg(temp, H_(j + 1, j - 1), &c, &s, &H_(j, j - 1));
            H_(j + 1, j - 1) = 0;
            for (jc = j; jc <= ilastm; jc++) {
                temp = c * H_(j, jc) + s * H_(j + 1, jc);
                H_(j + 1, jc) = -s * H_(j, jc) + c * H_(j + 1, jc);
                H_(j, jc) = temp;
                temp2 = c * T_(j, jc) + s * T_(j + 1, jc);
                T_(j + 1, jc) = -s * T_(j, jc) + c * T_(j + 1, jc);
                T_(j, jc) = temp2;
            }
            if (ilq) for (jr = 1; jr <= n; jr++) {
                temp = c * Q_(jr, j) + s * Q_(jr, j + 1);
                Q_(jr, j + 1) = -s * Q_(jr, j) + c * Q_(jr, j + 1);
                Q_(jr, j) = temp;
            }
            temp = T_(j + 1, j + 1);
            la_lartg(temp, T_(j + 1, j), &c, &s, &T_(j + 1, j + 1));
            T_(j + 1, j) = 0;
            for (jr = ifrstm; jr <= ilast; jr++) {
                temp = c * H_(jr, j + 1) + s * H_(jr, j);
                H_(jr, j) = -s * H_(jr, j + 1) + c * H_(jr, j);
                H_(jr, j + 1) = temp;
            }
            for (jr = ifrstm; jr <= ilast - 1; jr++) {
                temp = c * T_(jr, j + 1) + s * T_(jr, j);
                T_(jr, j) = -s * T_(jr, j + 1) + c * T_(jr, j);
                T_(jr, j + 1) = temp;
            }
            if (ilz) for (jr = 1; jr <= n; jr++) {
                temp = c * Z_(jr, j + 1) + s * Z_(jr, j);
                Z_(jr, j) = -s * Z_(jr, j + 1) + c * Z_(jr, j);
                Z_(jr, j + 1) = temp;
            }
        }
    }
    return ilast;
fim:
    for (j = 1; j <= ilo - 1; j++) {
        if (T_(j, j) < 0) {
            if (schur) for (jr = 1; jr <= j; jr++) { H_(jr, j) = -H_(jr, j); T_(jr, j) = -T_(jr, j); }
            else { H_(j, j) = -H_(j, j); T_(j, j) = -T_(j, j); }
            if (ilz) for (jr = 1; jr <= n; jr++) Z_(jr, j) = -Z_(jr, j);
        }
        alphar[j - 1] = H_(j, j); alphai[j - 1] = 0; beta[j - 1] = T_(j, j);
    }
    return 0;
#undef H_
#undef T_
#undef Q_
#undef Z_
}
/* QZ no tipo k sobre matrizes complexas de trabalho (real: converte e volta); alpha em cd (real: alphar + i alphai) */
static long x5_hgeqz_any(int k, int schur, int ilq, int ilz, long n, long ilo, long ihi, cd *H, cd *T, cd *Q, cd *Z, cd *alpha, double *beta) {
    if (KCPLX(k)) {
        cd *be = zal(n + 1);
        if (!be) return -1;
        long inf = x5_zhgeqz(schur, ilq, ilz, n, ilo, ihi, H, n, T, n, alpha, be, Q, n, Z, n, KFLT(k));
        for (long i = 0; i < n; i++) beta[i] = CR(be[i]);
        free(be);
        return inf;
    }
    double *h = x5_c2r(H, n * n), *t = x5_c2r(T, n * n), *q = ilq ? x5_c2r(Q, n * n) : 0, *z = ilz ? x5_c2r(Z, n * n) : 0;
    double *ar = ral(n + 1), *ai = ral(n + 1);
    long inf = -1;
    if (h && t && ar && ai && (!ilq || q) && (!ilz || z)) {
        inf = x5_dhgeqz(schur, ilq, ilz, n, ilo, ihi, h, n, t, n, ar, ai, beta, q, n, z, n, KFLT(k));
        x5_r2c(H, h, n * n); x5_r2c(T, t, n * n);
        if (ilq) x5_r2c(Q, q, n * n);
        if (ilz) x5_r2c(Z, z, n * n);
        for (long i = 0; i < n; i++) alpha[i] = CM(ar[i], ai[i]);
    }
    free(h); free(t); free(q); free(z); free(ar); free(ai);
    return inf;
}
/* real: (job, compq, compz, n, ilo, ihi, h, ldh, t, ldt, alphar, alphai, beta, q, ldq, z, ldz, work, lwork, info)
 * complexo: (job, compq, compz, n, ilo, ihi, h, ldh, t, ldt, alpha, beta, q, ldq, z, ldz, work, lwork, rwork, info)
 * xLAQZ0 tem os mesmos argumentos, com rec antes de info */
static void x5_hgeqz_e(int k, int w, void **a, int qz0) {
    int c = KCPLX(k), o = c ? 0 : 1;
    const char *nm = qz0 ? "LAQZ0" : "HGEQZ";
    INF(c ? 19 + qz0 : 19 + qz0);
    int job = CH(0), cq = CH(1), cz_ = CH(2);
    long n = NI(3), ilo = NI(4), ihi = NI(5), ldh = NI(7), ldt = NI(9), ldq = NI(13 + o), ldz = NI(15 + o), lw = NI(17 + o);
    CK(job != 'E' && job != 'S', nm, 1);
    CK(cq != 'N' && cq != 'V' && cq != 'I', nm, 2);
    CK(cz_ != 'N' && cz_ != 'V' && cz_ != 'I', nm, 3);
    CK(n < 0, nm, 4); CK(ilo < 1, nm, 5); CK(ihi > n || ihi < ilo - 1, nm, 6);
    CK(ldh < n, nm, 8); CK(ldt < n, nm, 10);
    CK(ldq < 1 || (cq != 'N' && ldq < n), nm, 15 + o - 1);
    CK(ldz < 1 || (cz_ != 'N' && ldz < n), nm, 17 + o - 1);
    CK(lw < MAX(1, n) && lw != -1, nm, 19 + o - 1);
    wq(k, a[16 + o], MAX(1, n));
    if (lw == -1) return;
    if (n <= 0) { wq(k, a[16 + o], 1); return; }
    cd *H = ldm(k, a[6], ldh, n, n), *T = ldm(k, a[8], ldt, n, n), *al = zal(n);
    cd *Q = cq != 'N' ? ldm(k, a[12 + o], ldq, n, n) : 0, *Z = cz_ != 'N' ? ldm(k, a[14 + o], ldz, n, n) : 0;
    double *be = ral(n);
    if (H && T && al && be && (cq == 'N' || Q) && (cz_ == 'N' || Z)) {
        if (cq == 'I') for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Q[i + j * n] = i == j;
        if (cz_ == 'I') for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Z[i + j * n] = i == j;
        long inf = x5_hgeqz_any(k, job == 'S', cq != 'N', cz_ != 'N', n, ilo, ihi, H, T, Q, Z, al, be);
        is(info, 0, inf);
        stm(k, a[6], ldh, H, n, n); stm(k, a[8], ldt, T, n, n);
        if (Q) stm(k, a[12 + o], ldq, Q, n, n);
        if (Z) stm(k, a[14 + o], ldz, Z, n, n);
        if (c) { stv(k, a[10], al, n); cd *bz = zal(n); if (bz) { for (long i = 0; i < n; i++) bz[i] = be[i]; stv(k, a[11], bz, n); free(bz); } }
        else {
            for (long i = 0; i < n; i++) { srl(k, a[10], i, CR(al[i])); srl(k, a[11], i, CI(al[i])); srl(k, a[12], i, be[i]); }
        }
        wq(k, a[16 + o], (double)n);
    }
    free(H); free(T); free(al); free(Q); free(Z); free(be);
}
static void g_hgeqz(int k, int w, void **a) { x5_hgeqz_e(k, w, a, 0); }
static void g_laqz0(int k, int w, void **a) { x5_hgeqz_e(k, w, a, 1); }

/* ---------------------------------------------------------------- xLAQZ1 */
/* real: (a, lda, b, ldb, sr1, sr2, si, beta1, beta2, v): primeira coluna de
 *   (beta1 A - sr1 B) inv(B) (beta2 A - sr2 B) inv(B) com si, nos 3 primeiros elementos de v
 * complexo: (ilq, ilz, k, istartm, istopm, ihi, a, lda, b, ldb, nq, qstart, q, ldq, nz, zstart, z, ldz) */
static void x5_dlaqz1(const double *A, long lda, const double *B, long ldb, double sr1, double sr2, double si, double beta1,
                      double beta2, double *v, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
    double safmin = x5_safmin(flt), safmax = 1 / safmin, w[2], scale1, scale2;
    w[0] = beta1 * A_(1, 1) - sr1 * B_(1, 1);
    w[1] = beta1 * A_(2, 1) - sr1 * B_(2, 1);
    scale1 = sqrt(fabs(w[0])) * sqrt(fabs(w[1]));
    if (scale1 >= safmin && scale1 <= safmax) { w[0] /= scale1; w[1] /= scale1; }
    w[1] = w[1] / B_(2, 2);
    w[0] = (w[0] - B_(1, 2) * w[1]) / B_(1, 1);
    scale2 = sqrt(fabs(w[0])) * sqrt(fabs(w[1]));
    if (scale2 >= safmin && scale2 <= safmax) { w[0] /= scale2; w[1] /= scale2; }
    v[0] = beta2 * (A_(1, 1) * w[0] + A_(1, 2) * w[1]) - sr2 * (B_(1, 1) * w[0] + B_(1, 2) * w[1]);
    v[1] = beta2 * (A_(2, 1) * w[0] + A_(2, 2) * w[1]) - sr2 * (B_(2, 1) * w[0] + B_(2, 2) * w[1]);
    v[2] = beta2 * (A_(3, 1) * w[0] + A_(3, 2) * w[1]) - sr2 * (B_(3, 1) * w[0] + B_(3, 2) * w[1]);
    v[0] = v[0] + si * si * B_(1, 1) / scale1 / scale2;
    if (fabs(v[0]) > safmax || fabs(v[1]) > safmax || fabs(v[2]) > safmax || v[0] != v[0] || v[1] != v[1] || v[2] != v[2]) {
        v[0] = 0; v[1] = 0; v[2] = 0;
    }
#undef A_
#undef B_
}
static void x5_zlaqz1(int ilq, int ilz, long kk, long istartm, long istopm, long ihi, cd *A, long lda, cd *B, long ldb,
                      long nq, long qstart, cd *Q, long ldq, long nz, long zstart, cd *Z, long ldz) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
#define Q_(i, j) Q[((i) - 1) + ((j) - 1) * ldq]
#define Z_(i, j) Z[((i) - 1) + ((j) - 1) * ldz]
    double c; cd s, temp;
    if (kk + 1 == ihi) {
        z_lartg(B_(ihi, ihi), B_(ihi, ihi - 1), &c, &s, &temp);
        B_(ihi, ihi) = temp; B_(ihi, ihi - 1) = 0;
        x5_zrot(ihi - istartm, &B_(istartm, ihi), 1, &B_(istartm, ihi - 1), 1, c, s);
        x5_zrot(ihi - istartm + 1, &A_(istartm, ihi), 1, &A_(istartm, ihi - 1), 1, c, s);
        if (ilz) x5_zrot(nz, &Z_(1, ihi - zstart + 1), 1, &Z_(1, ihi - 1 - zstart + 1), 1, c, s);
    } else {
        z_lartg(B_(kk + 1, kk + 1), B_(kk + 1, kk), &c, &s, &temp);
        B_(kk + 1, kk + 1) = temp; B_(kk + 1, kk) = 0;
        x5_zrot(kk + 2 - istartm + 1, &A_(istartm, kk + 1), 1, &A_(istartm, kk), 1, c, s);
        x5_zrot(kk - istartm + 1, &B_(istartm, kk + 1), 1, &B_(istartm, kk), 1, c, s);
        if (ilz) x5_zrot(nz, &Z_(1, kk + 1 - zstart + 1), 1, &Z_(1, kk - zstart + 1), 1, c, s);
        z_lartg(A_(kk + 1, kk), A_(kk + 2, kk), &c, &s, &temp);
        A_(kk + 1, kk) = temp; A_(kk + 2, kk) = 0;
        x5_zrot(istopm - kk, &A_(kk + 1, kk + 1), lda, &A_(kk + 2, kk + 1), lda, c, s);
        x5_zrot(istopm - kk, &B_(kk + 1, kk + 1), ldb, &B_(kk + 2, kk + 1), ldb, c, s);
        if (ilq) x5_zrot(nq, &Q_(1, kk + 1 - qstart + 1), 1, &Q_(1, kk + 2 - qstart + 1), 1, c, ccj(s));
    }
    (void)nq;
#undef A_
#undef B_
#undef Q_
#undef Z_
}
static void g_laqz1(int k, int w, void **a) {
    if (!KCPLX(k)) {
        long lda = NI(1), ldb = NI(3);
        double *A = ldrm(k, a[0], lda, 3, 2), *B = ldrm(k, a[2], ldb, 3, 2), v[3];
        if (A && B) {
            x5_dlaqz1(A, 3, B, 3, NR(4), NR(5), NR(6), NR(7), NR(8), v, KFLT(k));
            str_(k, a[9], v, 3);
        }
        free(A); free(B);
        return;
    }
    int ilq = ig(VI(0), 0) != 0, ilz = ig(VI(1), 0) != 0;
    long kk = NI(2), istartm = NI(3), istopm = NI(4), ihi = NI(5), lda = NI(7), ldb = NI(9), nq = NI(10), qstart = NI(11);
    long ldq = NI(13), nz = NI(14), zstart = NI(15), ldz = NI(17);
    long nr = MAX(ihi, istopm);
    cd *A = ldm(k, a[6], lda, nr, nr), *B = ldm(k, a[8], ldb, nr, nr);
    cd *Q = ilq ? ldm(k, a[12], ldq, nq, nq) : 0, *Z = ilz ? ldm(k, a[16], ldz, nz, nz) : 0;
    if (A && B && (!ilq || Q) && (!ilz || Z)) {
        x5_zlaqz1(ilq, ilz, kk, istartm, istopm, ihi, A, nr, B, nr, nq, qstart, Q, nq, nz, zstart, Z, nz);
        stm(k, a[6], lda, A, nr, nr); stm(k, a[8], ldb, B, nr, nr);
        if (Q) stm(k, a[12], ldq, Q, nq, nq);
        if (Z) stm(k, a[16], ldz, Z, nz, nz);
    }
    free(A); free(B); free(Q); free(Z);
}

/* ---------------------------------------------------------------- xTGEVC */
/* resolve o sistema 2 x 2 complexo M x = b com pivô total; perturba o pivô menor que smin */
static void x5_solve2(cd m11, cd m12, cd m21, cd m22, cd *b1, cd *b2, double smin) {
    double a11 = cab1(m11), a12 = cab1(m12), a21 = cab1(m21), a22 = cab1(m22);
    int pr = 0, pc = 0;
    double best = a11;
    if (a12 > best) { best = a12; pr = 0; pc = 1; }
    if (a21 > best) { best = a21; pr = 1; pc = 0; }
    if (a22 > best) { best = a22; pr = 1; pc = 1; }
    cd M[2][2] = {{m11, m12}, {m21, m22}}, r[2] = {*b1, *b2};
    if (pr) { cd t = M[0][0]; M[0][0] = M[1][0]; M[1][0] = t; t = M[0][1]; M[0][1] = M[1][1]; M[1][1] = t; t = r[0]; r[0] = r[1]; r[1] = t; }
    if (pc) { cd t = M[0][0]; M[0][0] = M[0][1]; M[0][1] = t; t = M[1][0]; M[1][0] = M[1][1]; M[1][1] = t; }
    if (cab1(M[0][0]) < smin) M[0][0] = smin;
    cd l = cdv(M[1][0], M[0][0]), u22 = M[1][1] - cmul(l, M[0][1]);
    if (cab1(u22) < smin) u22 = smin;
    r[1] = r[1] - cmul(l, r[0]);
    cd x1 = cdv(r[1], u22), x0 = cdv(r[0] - cmul(M[0][1], x1), M[0][0]);
    if (pc) { cd t = x0; x0 = x1; x1 = t; }
    *b1 = x0; *b2 = x1;
}
/* coeficientes da referência para o autovalor real je: (acoef, bcoef) */
static void x5_tgevc_coef(double sjj, double pjj, double ascale, double bscale, double anorm, double bnorm, double safmin,
                          double small, double big, double *acoef, double *bcoefr) {
    double temp = 1 / MAX(MAX(fabs(sjj) * ascale, fabs(pjj) * bscale), safmin);
    double salfar = (temp * sjj) * ascale, sbeta = (temp * pjj) * bscale;
    *acoef = sbeta * ascale; *bcoefr = salfar * bscale;
    int lsa = fabs(sbeta) >= safmin && fabs(*acoef) < small, lsb = fabs(salfar) >= safmin && fabs(*bcoefr) < small;
    double scale = 1;
    if (lsa) scale = (small / fabs(sbeta)) * MIN(anorm, big);
    if (lsb) scale = MAX(scale, (small / fabs(salfar)) * MIN(bnorm, big));
    if (lsa || lsb) {
        scale = MIN(scale, 1 / (safmin * MAX(MAX(1, fabs(*acoef)), fabs(*bcoefr))));
        *acoef = lsa ? ascale * (scale * sbeta) : scale * *acoef;
        *bcoefr = lsb ? bscale * (scale * salfar) : scale * *bcoefr;
    }
}
/* real: S quase triangular, P triangular (n x n, ld n). side 'R','L','B'; howmny 'A','B','S'.
 * VL/VR (n x mm, ld n) entram com as matrizes para a volta quando howmny = 'B'. Devolve info; *m = colunas usadas */
static long x5_dtgevc(int side, int howmny, const int *sel, long n, const double *S, const double *P, double *VL, double *VR,
                      long mm, long *pm, int flt) {
#define S_(i, j) S[((i) - 1) + ((j) - 1) * n]
#define P_(i, j) P[((i) - 1) + ((j) - 1) * n]
    int compl_ = side == 'L' || side == 'B', compr = side == 'R' || side == 'B', ilall = howmny != 'S', ilback = howmny == 'B';
    long im = 0, je;
    for (je = 1; je <= n; je++) {
        if (je < n && S_(je + 1, je) != 0) {
            if (ilall || sel[je - 1] || sel[je]) im += 2;
            je++;
        } else if (ilall || sel[je - 1]) im++;
    }
    *pm = im;
    if (im > mm) return -1000;
    if (n == 0) return 0;
    for (long j = 1; j <= n - 1; j++) if (S_(j + 1, j) != 0 && (P_(j + 1, j) != 0 || (j < n - 1 && S_(j + 2, j + 1) != 0))) return -2000;
    const double safety = 100;
    double safmin = x5_safmin(flt), ulp = x5_ulp(flt), small = safmin * n / ulp, big = 1 / small;
    double anorm = fabs(S_(1, 1)), bnorm = fabs(P_(1, 1)), *cs = ral(2 * n + 2);
    cd *x = zal(n + 1), *y = zal(n + 1);
    if (!cs || !x || !y) { free(cs); free(x); free(y); return 0; }
    if (n > 1) anorm += fabs(S_(2, 1));
    cs[0] = 0; cs[n] = 0;
    for (long j = 2; j <= n; j++) {
        double ts = 0, tp = 0;
        long iend = S_(j, j - 1) == 0 ? j - 1 : j - 2;
        for (long i = 1; i <= iend; i++) { ts += fabs(S_(i, j)); tp += fabs(P_(i, j)); }
        cs[j - 1] = ts; cs[n + j - 1] = tp;
        for (long i = iend + 1; i <= MIN(j + 1, n); i++) { ts += fabs(S_(i, j)); tp += fabs(P_(i, j)); }
        anorm = MAX(anorm, ts); bnorm = MAX(bnorm, tp);
    }
    double ascale = 1 / MAX(anorm, safmin), bscale = 1 / MAX(bnorm, safmin);
    long info = 0;
    if (compl_) {
        long ieig = 0;
        for (je = 1; je <= n; je++) {
            int ilcplx = je < n && S_(je + 1, je) != 0, ilcomp = ilall || sel[je - 1] || (ilcplx && sel[je]);
            if (!ilcomp) { if (ilcplx) je++; continue; }
            long nw = ilcplx ? 2 : 1;
            if (!ilcplx && fabs(S_(je, je)) <= safmin && fabs(P_(je, je)) <= safmin) {
                ieig++;
                for (long jr = 1; jr <= n; jr++) VL[(jr - 1) + (ieig - 1) * n] = 0;
                VL[(ieig - 1) + (ieig - 1) * n] = 1;
                continue;
            }
            for (long jr = 0; jr <= n; jr++) x[jr] = 0;
            double acoef, dmin;
            cd b;
            if (!ilcplx) {
                double bcoefr;
                x5_tgevc_coef(S_(je, je), P_(je, je), ascale, bscale, anorm, bnorm, safmin, small, big, &acoef, &bcoefr);
                b = bcoefr;
                x[je] = 1;
                dmin = MAX(MAX(ulp * fabs(acoef) * anorm, ulp * fabs(bcoefr) * bnorm), safmin);
            } else {
                double t1, t2, bcoefr, bcoefi;
                x5_lag2(&S_(je, je), n, &P_(je, je), n, safmin * safety, &acoef, &t1, &bcoefr, &t2, &bcoefi);
                bcoefi = -bcoefi;
                if (bcoefi == 0) { info = je; break; }
                double acoefa = fabs(acoef), bcoefa = fabs(bcoefr) + fabs(bcoefi), scale = 1;
                if (acoefa * ulp < safmin && acoefa >= safmin) scale = (safmin / ulp) / acoefa;
                if (bcoefa * ulp < safmin && bcoefa >= safmin) scale = MAX(scale, (safmin / ulp) / bcoefa);
                if (safmin * acoefa > ascale) scale = ascale / (safmin * acoefa);
                if (safmin * bcoefa > bscale) scale = MIN(scale, bscale / (safmin * bcoefa));
                if (scale != 1) { acoef *= scale; bcoefr *= scale; bcoefi *= scale; }
                b = CM(bcoefr, bcoefi);
                double temp = acoef * S_(je + 1, je), temp2r = acoef * S_(je, je) - bcoefr * P_(je, je), temp2i = -bcoefi * P_(je, je);
                if (fabs(temp) > fabs(temp2r) + fabs(temp2i)) { x[je] = 1; x[je + 1] = CM(-temp2r / temp, -temp2i / temp); }
                else {
                    x[je + 1] = 1;
                    temp = acoef * S_(je, je + 1);
                    x[je] = CM((bcoefr * P_(je + 1, je + 1) - acoef * S_(je + 1, je + 1)) / temp, bcoefi * P_(je + 1, je + 1) / temp);
                }
                dmin = MAX(MAX(ulp * fabs(acoef) * anorm, ulp * (fabs(bcoefr) + fabs(bcoefi)) * bnorm), safmin);
            }
            /* (a S^T - b P^T) x = 0, para a frente a partir de je + nw */
            for (long j = je + nw; j <= n; j++) {
                int b2 = j < n && S_(j + 1, j) != 0;
                long na = b2 ? 2 : 1;
                cd r0 = 0, r1 = 0;
                for (long l = je; l < j; l++) {
                    r0 -= csc(acoef, x[l]) * S_(l, j) - cmul(b, x[l]) * P_(l, j);
                    if (b2) r1 -= csc(acoef, x[l]) * S_(l, j + 1) - cmul(b, x[l]) * P_(l, j + 1);
                }
                if (!b2) {
                    cd d = CM(acoef * S_(j, j), 0) - csc(P_(j, j), b);
                    if (cab1(d) < dmin) d = dmin;
                    x[j] = cdv(r0, d);
                } else {
                    cd m11 = CM(acoef * S_(j, j), 0) - csc(P_(j, j), b), m12 = CM(acoef * S_(j + 1, j), 0) - csc(P_(j + 1, j), b);
                    cd m21 = CM(acoef * S_(j, j + 1), 0) - csc(P_(j, j + 1), b), m22 = CM(acoef * S_(j + 1, j + 1), 0) - csc(P_(j + 1, j + 1), b);
                    x5_solve2(m11, m12, m21, m22, &r0, &r1, dmin);
                    x[j] = r0; x[j + 1] = r1;
                    j += na - 1;
                }
            }
            long ibeg;
            if (ilback) {
                for (long jr = 1; jr <= n; jr++) {
                    cd sacc = 0;
                    for (long l = je; l <= n; l++) sacc += csc(VL[(jr - 1) + (l - 1) * n], x[l]);
                    y[jr] = sacc;
                }
                ibeg = 1;
            } else { for (long jr = 1; jr <= n; jr++) y[jr] = x[jr]; ibeg = je; }
            double xmax = 0;
            for (long jr = ibeg; jr <= n; jr++) xmax = MAX(xmax, ilcplx ? cab1(y[jr]) : fabs(CR(y[jr])));
            if (xmax > safmin) {
                double t = 1 / xmax;
                for (long jr = ibeg; jr <= n; jr++) {
                    VL[(jr - 1) + ieig * n] = t * CR(y[jr]);
                    if (ilcplx) VL[(jr - 1) + (ieig + 1) * n] = t * CI(y[jr]);
                }
            } else ibeg = n + 1;
            for (long jw = 0; jw < nw; jw++) for (long jr = 1; jr < ibeg; jr++) VL[(jr - 1) + (ieig + jw) * n] = 0;
            ieig += nw;
            if (ilcplx) je++;
        }
    }
    if (compr && !info) {
        long ieig = im + 1;
        for (je = n; je >= 1; je--) {
            int ilcplx = je > 1 && S_(je, je - 1) != 0, ilcomp = ilall || sel[je - 1] || (ilcplx && sel[je - 2]);
            if (!ilcomp) { if (ilcplx) je--; continue; }
            long nw = ilcplx ? 2 : 1;
            if (!ilcplx && fabs(S_(je, je)) <= safmin && fabs(P_(je, je)) <= safmin) {
                ieig--;
                for (long jr = 1; jr <= n; jr++) VR[(jr - 1) + (ieig - 1) * n] = 0;
                VR[(ieig - 1) + (ieig - 1) * n] = 1;
                continue;
            }
            for (long jr = 0; jr <= n; jr++) x[jr] = 0;
            double acoef, dmin;
            cd b;
            long jtop;
            if (!ilcplx) {
                double bcoefr;
                x5_tgevc_coef(S_(je, je), P_(je, je), ascale, bscale, anorm, bnorm, safmin, small, big, &acoef, &bcoefr);
                b = bcoefr;
                x[je] = 1;
                dmin = MAX(MAX(ulp * fabs(acoef) * anorm, ulp * fabs(bcoefr) * bnorm), safmin);
                jtop = je - 1;
            } else {
                double t1, t2, bcoefr, bcoefi;
                x5_lag2(&S_(je - 1, je - 1), n, &P_(je - 1, je - 1), n, safmin * safety, &acoef, &t1, &bcoefr, &t2, &bcoefi);
                if (bcoefi == 0) { info = je - 1; break; }
                double acoefa = fabs(acoef), bcoefa = fabs(bcoefr) + fabs(bcoefi), scale = 1;
                if (acoefa * ulp < safmin && acoefa >= safmin) scale = (safmin / ulp) / acoefa;
                if (bcoefa * ulp < safmin && bcoefa >= safmin) scale = MAX(scale, (safmin / ulp) / bcoefa);
                if (safmin * acoefa > ascale) scale = ascale / (safmin * acoefa);
                if (safmin * bcoefa > bscale) scale = MIN(scale, bscale / (safmin * bcoefa));
                if (scale != 1) { acoef *= scale; bcoefr *= scale; bcoefi *= scale; }
                b = CM(bcoefr, bcoefi);
                double temp = acoef * S_(je, je - 1), temp2r = acoef * S_(je, je) - bcoefr * P_(je, je), temp2i = -bcoefi * P_(je, je);
                if (fabs(temp) >= fabs(temp2r) + fabs(temp2i)) { x[je] = 1; x[je - 1] = CM(-temp2r / temp, -temp2i / temp); }
                else {
                    x[je - 1] = 1;
                    temp = acoef * S_(je - 1, je);
                    x[je] = CM((bcoefr * P_(je - 1, je - 1) - acoef * S_(je - 1, je - 1)) / temp, bcoefi * P_(je - 1, je - 1) / temp);
                }
                dmin = MAX(MAX(ulp * fabs(acoef) * anorm, ulp * (fabs(bcoefr) + fabs(bcoefi)) * bnorm), safmin);
                jtop = je - 2;
            }
            long jbot = ilcplx ? je - 1 : je;
            for (long j = jtop; j >= 1; j--) {
                int b2 = j > 1 && S_(j, j - 1) != 0;
                long j0 = b2 ? j - 1 : j;
                cd r0 = 0, r1 = 0;
                for (long l = j + 1; l <= je; l++) {
                    r1 -= csc(acoef * S_(j, l), x[l]) - cmul(b, csc(P_(j, l), x[l]));
                    if (b2) r0 -= csc(acoef * S_(j0, l), x[l]) - cmul(b, csc(P_(j0, l), x[l]));
                }
                if (!b2) {
                    cd d = CM(acoef * S_(j, j), 0) - csc(P_(j, j), b);
                    if (cab1(d) < dmin) d = dmin;
                    x[j] = cdv(r1, d);
                } else {
                    cd m11 = CM(acoef * S_(j0, j0), 0) - csc(P_(j0, j0), b), m12 = CM(acoef * S_(j0, j), 0) - csc(P_(j0, j), b);
                    cd m21 = CM(acoef * S_(j, j0), 0) - csc(P_(j, j0), b), m22 = CM(acoef * S_(j, j), 0) - csc(P_(j, j), b);
                    x5_solve2(m11, m12, m21, m22, &r0, &r1, dmin);
                    x[j0] = r0; x[j] = r1;
                    j = j0;
                }
            }
            (void)jbot;
            long iend;
            if (ilback) {
                for (long jr = 1; jr <= n; jr++) {
                    cd sacc = 0;
                    for (long l = 1; l <= je; l++) sacc += csc(VR[(jr - 1) + (l - 1) * n], x[l]);
                    y[jr] = sacc;
                }
                iend = n;
            } else { for (long jr = 1; jr <= n; jr++) y[jr] = x[jr]; iend = je; }
            ieig -= nw;
            double xmax = 0;
            for (long jr = 1; jr <= iend; jr++) xmax = MAX(xmax, ilcplx ? cab1(y[jr]) : fabs(CR(y[jr])));
            if (xmax > safmin) {
                double t = 1 / xmax;
                for (long jr = 1; jr <= iend; jr++) {
                    VR[(jr - 1) + (ieig - 1) * n] = t * CR(y[jr]);
                    if (ilcplx) VR[(jr - 1) + ieig * n] = t * CI(y[jr]);
                }
            } else iend = 0;
            for (long jw = 0; jw < nw; jw++) for (long jr = iend + 1; jr <= n; jr++) VR[(jr - 1) + (ieig - 1 + jw) * n] = 0;
            if (ilcplx) je--;
        }
    }
    free(cs); free(x); free(y);
    return info;
#undef S_
#undef P_
}
/* complexo: segue o xTGEVC complexo da referência */
static long x5_ztgevc(int side, int howmny, const int *sel, long n, const cd *S, const cd *P, cd *VL, cd *VR, long mm, long *pm, int flt) {
#define S_(i, j) S[((i) - 1) + ((j) - 1) * n]
#define P_(i, j) P[((i) - 1) + ((j) - 1) * n]
    int compl_ = side == 'L' || side == 'B', compr = side == 'R' || side == 'B', ilall = howmny != 'S', ilback = howmny == 'B';
    long im = 0, je;
    for (je = 1; je <= n; je++) if (ilall || sel[je - 1]) im++;
    *pm = im;
    if (im > mm) return -1000;
    for (long j = 1; j <= n - 1; j++) if (!cz(P_(j + 1, j)) || !cz(S_(j + 1, j))) return -2000;
    if (n == 0) return 0;
    double safmin = x5_safmin(flt), ulp = x5_ulp(flt), small = safmin * n / ulp, big = 1 / small, bignum = 1 / (safmin * n);
    double *rw = ral(2 * n);
    cd *wk = zal(2 * n);
    if (!rw || !wk) { free(rw); free(wk); return 0; }
    double anorm = cab1(S_(1, 1)), bnorm = cab1(P_(1, 1));
    rw[0] = 0; rw[n] = 0;
    for (long j = 2; j <= n; j++) {
        rw[j - 1] = 0; rw[n + j - 1] = 0;
        for (long i = 1; i <= j - 1; i++) { rw[j - 1] += cab1(S_(i, j)); rw[n + j - 1] += cab1(P_(i, j)); }
        anorm = MAX(anorm, rw[j - 1] + cab1(S_(j, j)));
        bnorm = MAX(bnorm, rw[n + j - 1] + cab1(P_(j, j)));
    }
    double ascale = 1 / MAX(anorm, safmin), bscale = 1 / MAX(bnorm, safmin);
#define CO_() \
    double temp = 1 / MAX(MAX(cab1(S_(je, je)) * ascale, fabs(CR(P_(je, je))) * bscale), safmin); \
    cd salpha = csc(ascale, csc(temp, S_(je, je))); \
    double sbeta = (temp * CR(P_(je, je))) * bscale, acoeff = sbeta * ascale; \
    cd bcoeff = csc(bscale, salpha); \
    int lsa = fabs(sbeta) >= safmin && fabs(acoeff) < small, lsb = cab1(salpha) >= safmin && cab1(bcoeff) < small; \
    double scale = 1; \
    if (lsa) scale = (small / fabs(sbeta)) * MIN(anorm, big); \
    if (lsb) scale = MAX(scale, (small / cab1(salpha)) * MIN(bnorm, big)); \
    if (lsa || lsb) { \
        scale = MIN(scale, 1 / (safmin * MAX(MAX(1, fabs(acoeff)), cab1(bcoeff)))); \
        acoeff = lsa ? ascale * (scale * sbeta) : scale * acoeff; \
        bcoeff = lsb ? csc(bscale, csc(scale, salpha)) : csc(scale, bcoeff); \
    } \
    double acoefa = fabs(acoeff), bcoefa = cab1(bcoeff);
    if (compl_) {
        long ieig = 0;
        for (je = 1; je <= n; je++) {
            if (!(ilall || sel[je - 1])) continue;
            ieig++;
            if (cab1(S_(je, je)) <= safmin && fabs(CR(P_(je, je))) <= safmin) {
                for (long jr = 1; jr <= n; jr++) VL[(jr - 1) + (ieig - 1) * n] = 0;
                VL[(ieig - 1) + (ieig - 1) * n] = 1;
                continue;
            }
            CO_()
            double xmax = 1;
            for (long jr = 1; jr <= n; jr++) wk[jr - 1] = 0;
            wk[je - 1] = 1;
            double dmin = MAX(MAX(ulp * acoefa * anorm, ulp * bcoefa * bnorm), safmin);
            for (long j = je + 1; j <= n; j++) {
                temp = 1 / xmax;
                if (acoefa * rw[j - 1] + bcoefa * rw[n + j - 1] > bignum * temp) {
                    for (long jr = je; jr <= j - 1; jr++) wk[jr - 1] = csc(temp, wk[jr - 1]);
                    xmax = 1;
                }
                cd suma = 0, sumb = 0;
                for (long jr = je; jr <= j - 1; jr++) { suma += cmul(ccj(S_(jr, j)), wk[jr - 1]); sumb += cmul(ccj(P_(jr, j)), wk[jr - 1]); }
                cd sum = csc(acoeff, suma) - cmul(ccj(bcoeff), sumb);
                cd d = ccj(csc(acoeff, S_(j, j)) - cmul(bcoeff, P_(j, j)));
                if (cab1(d) <= dmin) d = dmin;
                if (cab1(d) < 1 && cab1(sum) >= bignum * cab1(d)) {
                    temp = 1 / cab1(sum);
                    for (long jr = je; jr <= j - 1; jr++) wk[jr - 1] = csc(temp, wk[jr - 1]);
                    xmax = temp * xmax;
                    sum = csc(temp, sum);
                }
                wk[j - 1] = cdv(-sum, d);
                xmax = MAX(xmax, cab1(wk[j - 1]));
            }
            long isrc, ibeg;
            if (ilback) {
                for (long jr = 1; jr <= n; jr++) {
                    cd sacc = 0;
                    for (long l = je; l <= n; l++) sacc += cmul(VL[(jr - 1) + (l - 1) * n], wk[l - 1]);
                    wk[n + jr - 1] = sacc;
                }
                isrc = 2; ibeg = 1;
            } else { isrc = 1; ibeg = je; }
            xmax = 0;
            for (long jr = ibeg; jr <= n; jr++) xmax = MAX(xmax, cab1(wk[(isrc - 1) * n + jr - 1]));
            if (xmax > safmin) {
                temp = 1 / xmax;
                for (long jr = ibeg; jr <= n; jr++) VL[(jr - 1) + (ieig - 1) * n] = csc(temp, wk[(isrc - 1) * n + jr - 1]);
            } else ibeg = n + 1;
            for (long jr = 1; jr <= ibeg - 1; jr++) VL[(jr - 1) + (ieig - 1) * n] = 0;
        }
    }
    if (compr) {
        long ieig = im + 1;
        for (je = n; je >= 1; je--) {
            if (!(ilall || sel[je - 1])) continue;
            ieig--;
            if (cab1(S_(je, je)) <= safmin && fabs(CR(P_(je, je))) <= safmin) {
                for (long jr = 1; jr <= n; jr++) VR[(jr - 1) + (ieig - 1) * n] = 0;
                VR[(ieig - 1) + (ieig - 1) * n] = 1;
                continue;
            }
            CO_()
            for (long jr = 1; jr <= n; jr++) wk[jr - 1] = 0;
            wk[je - 1] = 1;
            double dmin = MAX(MAX(ulp * acoefa * anorm, ulp * bcoefa * bnorm), safmin);
            for (long jr = 1; jr <= je - 1; jr++) wk[jr - 1] = csc(acoeff, S_(jr, je)) - cmul(bcoeff, P_(jr, je));
            wk[je - 1] = 1;
            for (long j = je - 1; j >= 1; j--) {
                cd d = csc(acoeff, S_(j, j)) - cmul(bcoeff, P_(j, j));
                if (cab1(d) <= dmin) d = dmin;
                if (cab1(d) < 1 && cab1(wk[j - 1]) >= bignum * cab1(d)) {
                    temp = 1 / cab1(wk[j - 1]);
                    for (long jr = 1; jr <= je; jr++) wk[jr - 1] = csc(temp, wk[jr - 1]);
                }
                wk[j - 1] = cdv(-wk[j - 1], d);
                if (j > 1) {
                    if (cab1(wk[j - 1]) > 1) {
                        temp = 1 / cab1(wk[j - 1]);
                        if (acoefa * rw[j - 1] + bcoefa * rw[n + j - 1] >= bignum * temp)
                            for (long jr = 1; jr <= je; jr++) wk[jr - 1] = csc(temp, wk[jr - 1]);
                    }
                    cd ca = csc(acoeff, wk[j - 1]), cb = cmul(bcoeff, wk[j - 1]);
                    for (long jr = 1; jr <= j - 1; jr++) wk[jr - 1] = wk[jr - 1] + cmul(ca, S_(jr, j)) - cmul(cb, P_(jr, j));
                }
            }
            long isrc, iend;
            if (ilback) {
                for (long jr = 1; jr <= n; jr++) {
                    cd sacc = 0;
                    for (long l = 1; l <= je; l++) sacc += cmul(VR[(jr - 1) + (l - 1) * n], wk[l - 1]);
                    wk[n + jr - 1] = sacc;
                }
                isrc = 2; iend = n;
            } else { isrc = 1; iend = je; }
            double xmax = 0;
            for (long jr = 1; jr <= iend; jr++) xmax = MAX(xmax, cab1(wk[(isrc - 1) * n + jr - 1]));
            if (xmax > safmin) {
                temp = 1 / xmax;
                for (long jr = 1; jr <= iend; jr++) VR[(jr - 1) + (ieig - 1) * n] = csc(temp, wk[(isrc - 1) * n + jr - 1]);
            } else iend = 0;
            for (long jr = iend + 1; jr <= n; jr++) VR[(jr - 1) + (ieig - 1) * n] = 0;
        }
    }
#undef CO_
    free(rw); free(wk);
    return 0;
#undef S_
#undef P_
}
/* real: (side, howmny, select, n, s, lds, p, ldp, vl, ldvl, vr, ldvr, mm, m, work, info)
 * complexo: (side, howmny, select, n, s, lds, p, ldp, vl, ldvl, vr, ldvr, mm, m, work, rwork, info) */
static void g_tgevc(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 16 : 15);
    int sd = CH(0), hw = CH(1);
    long n = NI(3), lds = NI(5), ldp = NI(7), ldvl = NI(9), ldvr = NI(11), mm = NI(12);
    CK(sd != 'R' && sd != 'L' && sd != 'B', "TGEVC", 1);
    CK(hw != 'A' && hw != 'B' && hw != 'S', "TGEVC", 2);
    CK(n < 0, "TGEVC", 4); CK(lds < MAX(1, n), "TGEVC", 6); CK(ldp < MAX(1, n), "TGEVC", 8);
    int cl = sd == 'L' || sd == 'B', cr = sd == 'R' || sd == 'B';
    CK(ldvl < 1 || (cl && ldvl < n), "TGEVC", 10);
    CK(ldvr < 1 || (cr && ldvr < n), "TGEVC", 12);
    int *sel = (int *)calloc((size_t)(n + 1), sizeof(int));
    if (!sel) return;
    if (hw == 'S') for (long i = 0; i < n; i++) sel[i] = ig(VI(2), i) != 0;
    long m = 0, inf;
    if (c) {
        cd *S = ldm(k, a[4], lds, n, n), *P = ldm(k, a[6], ldp, n, n);
        cd *VL = cl ? ldm(k, a[8], ldvl, n, mm) : 0, *VR = cr ? ldm(k, a[10], ldvr, n, mm) : 0;
        if (n == 0 || (S && P && (!cl || VL) && (!cr || VR))) {
            inf = x5_ztgevc(sd, hw, sel, n, S, P, VL, VR, mm, &m, KFLT(k));
            if (inf == -1000) { free(S); free(P); free(VL); free(VR); free(sel); XE("TGEVC", 13); }
            else if (inf == -2000) { free(S); free(P); free(VL); free(VR); free(sel); XE("TGEVC", 6); }
            else {
                is(VI(13), 0, m);
                if (VL) stm(k, a[8], ldvl, VL, n, m);
                if (VR) stm(k, a[10], ldvr, VR, n, m);
            }
        }
        free(S); free(P); free(VL); free(VR);
    } else {
        double *S = ldrm(k, a[4], lds, n, n), *P = ldrm(k, a[6], ldp, n, n);
        double *VL = cl ? ldrm(k, a[8], ldvl, n, mm) : 0, *VR = cr ? ldrm(k, a[10], ldvr, n, mm) : 0;
        if (n == 0 || (S && P && (!cl || VL) && (!cr || VR))) {
            inf = x5_dtgevc(sd, hw, sel, n, S, P, VL, VR, mm, &m, KFLT(k));
            if (inf == -1000) { free(S); free(P); free(VL); free(VR); free(sel); XE("TGEVC", 13); }
            else if (inf == -2000) { free(S); free(P); free(VL); free(VR); free(sel); XE("TGEVC", 6); }
            else {
                is(VI(13), 0, m);
                if (inf > 0) is(info, 0, inf);
                if (VL) strm(k, a[8], ldvl, VL, n, m);
                if (VR) strm(k, a[10], ldvr, VR, n, m);
            }
        }
        free(S); free(P); free(VL); free(VR);
    }
    free(sel);
}
