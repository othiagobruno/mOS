/*
 * mOS — LAPACK (accelerate_lapackref.c), onda 4, parte 2: problema de autovalores não simétrico. QR de Francis
 * com deslocamento duplo na Hessenberg real (forma de Schur real, blocos 2 x 2 padronizados como o xLANV2) e com
 * deslocamento simples na complexa (xLAHQR, xHSEQR, xLAQR0/4/1), autovetores da forma de Schur (xTREVC, xTREVC3),
 * troca de blocos (xLAEXC, xTREXC), reordenação (xTRSEN), equação de Sylvester (xTRSYL, xTRSYL3, xLASY2),
 * sistemas pequenos (xLALN2), condição (xTRSNA), iteração inversa (xHSEIN, xLAEIN) e os drivers xGEES, xGEESX e
 * xGEEVX. Escrito do zero a partir da semântica documentada. Código original do mOS (MIT).
 *
 * Diferenças assumidas (medidas no host contra o Accelerate do macOS):
 *  - xTRSYL não reescala contra estouro (scale = 1).
 *  - SEP em xTRSNA/xTRSEN/xGEESX/xGEEVX: a mesma máquina de estados do xLACN2 (idêntica à do Accelerate em 20
 *    casos aleatórios) sobre a solução exata do operador de Sylvester. Em empates do estimador o caminho pode
 *    divergir: num caso de teste o Accelerate deu 0,0474 e aqui 0,0344 (o valor exato de 1/||inv||_1).
 *  - QR de Hessenberg (real e complexo): a forma de Schur sai válida (resíduo ||HZ - ZT|| ~ 1e-15, Z ortogonal,
 *    autovalores iguais aos do Accelerate a 1e-15), mas a sequência de iterações pode diferir; então os blocos
 *    2 x 2 reais podem sair numa rotação diferente, e no complexo a fase de T fora da diagonal e das colunas de Z
 *    difere (n >= 3). Os autovetores de xGEEVX coincidem com os do Accelerate a menos do sinal.
 *  - xHSEIN/xLAEIN: para autovalor real o vetor coincide com o do Accelerate; para par complexo sai o mesmo
 *    autovetor multiplicado por outro fator complexo (vetor inicial diferente), com resíduo ~1e-16 nos dois.
 */

/* ---------------------------------------------------------------- real: rotações e o bloco 2 x 2 */
static double sgn_(double a, double b) { return b >= 0 ? fabs(a) : -fabs(a); }
static void r_rot(long n, double *x, long ix, double *y, long iy, double c, double s) {
    for (long i = 0; i < n; i++) { double a = x[i * ix], b = y[i * iy]; x[i * ix] = c * a + s * b; y[i * iy] = c * b - s * a; }
}
/* rotação de Givens com a convenção do xLARTG do LAPACK 3.9 (a do Accelerate, medida no host): r = +sqrt(f^2 + g^2),
 * cs com o sinal de f, trocado só quando |f| > |g| e cs < 0 */
static void r_lartg39(double f, double g, double *cs, double *sn, double *r) {
    if (g == 0) { *cs = 1; *sn = 0; *r = f; return; }
    if (f == 0) { *cs = 0; *sn = 1; *r = g; return; }
    double rr = hypot(f, g);
    *cs = f / rr; *sn = g / rr; *r = rr;
    if (fabs(f) > fabs(g) && *cs < 0) { *cs = -*cs; *sn = -*sn; *r = -*r; }
}
/* xLANV2: forma padrão de [a b; c d] = [cs -sn; sn cs] [aa bb; cc dd] [cs sn; -sn cs] */
static void r_lanv2(double *a, double *b, double *c, double *d, double *rt1r, double *rt1i, double *rt2r, double *rt2i,
                    double *cs, double *sn) {
    const double eps = 2.220446049250313e-16;
    if (*c == 0) { *cs = 1; *sn = 0; }
    else if (*b == 0) { *cs = 0; *sn = 1; double t = *d; *d = *a; *a = t; *b = -*c; *c = 0; }
    else if ((*a - *d) == 0 && (*b >= 0) != (*c >= 0)) { *cs = 1; *sn = 0; }
    else {
        double temp = *a - *d, p = 0.5 * temp, bcmax = MAX(fabs(*b), fabs(*c));
        double bcmis = MIN(fabs(*b), fabs(*c)) * sgn_(1, *b) * sgn_(1, *c), scale = MAX(fabs(p), bcmax);
        double z = p / scale * p + bcmax / scale * bcmis;
        if (z >= 4 * eps) {   /* autovalores reais: triangular */
            z = p + sgn_(sqrt(scale) * sqrt(z), p);
            *a = *d + z; *d = *d - bcmax / z * bcmis;
            double tau = la_lapy2(*c, z);
            *cs = z / tau; *sn = *c / tau; *b = *b - *c; *c = 0;
        } else {   /* complexos ou reais quase iguais: diagonal igual */
            double sigma = *b + *c, tau = la_lapy2(sigma, temp);
            *cs = sqrt(0.5 * (1 + fabs(sigma) / tau));
            *sn = -(p / (tau * *cs)) * sgn_(1, sigma);
            double aa = *a * *cs + *b * *sn, bb = -*a * *sn + *b * *cs, cc = *c * *cs + *d * *sn, dd = -*c * *sn + *d * *cs;
            *a = aa * *cs + cc * *sn; *b = bb * *cs + dd * *sn; *c = -aa * *sn + cc * *cs; *d = -bb * *sn + dd * *cs;
            temp = 0.5 * (*a + *d); *a = temp; *d = temp;
            if (*c != 0) {
                if (*b != 0) {
                    if ((*b >= 0) == (*c >= 0)) {   /* reais */
                        double sab = sqrt(fabs(*b)), sac = sqrt(fabs(*c));
                        p = sgn_(sab * sac, *c);
                        tau = 1 / sqrt(fabs(*b + *c));
                        *a = temp + p; *d = temp - p; *b = *b - *c; *c = 0;
                        double cs1 = sab * tau, sn1 = sac * tau;
                        temp = *cs * cs1 - *sn * sn1; *sn = *cs * sn1 + *sn * cs1; *cs = temp;
                    }
                } else { *b = -*c; *c = 0; temp = *cs; *cs = -*sn; *sn = temp; }
            }
        }
    }
    *rt1r = *a; *rt2r = *d;
    if (*c == 0) { *rt1i = 0; *rt2i = 0; }
    else { *rt1i = sqrt(fabs(*b)) * sqrt(fabs(*c)); *rt2i = -*rt1i; }
}
static double r_larfg(int n, double *alpha, double *x) {
    double xn = 0;
    for (int i = 0; i < n - 1; i++) xn = la_lapy2(xn, x[i]);
    if (xn == 0) return 0;
    double beta = -sgn_(la_lapy2(*alpha, xn), *alpha), tau = (beta - *alpha) / beta, sc = 1 / (*alpha - beta);
    for (int i = 0; i < n - 1; i++) x[i] *= sc;
    *alpha = beta;
    return tau;
}

/* ---------------------------------------------------------------- QR de Francis real (xLAHQR) */
/* índices 1-based como a referência; devolve info (0 ou i > 0 se não convergiu) */
static long r_lahqr(int wantt, int wantz, long n, long ilo, long ihi, double *h, long ldh, double *wr, double *wi,
                    long iloz, long ihiz, double *z, long ldz, int flt) {
#define H(i, j) h[((i) - 1) + (long)((j) - 1) * ldh]
#define Z(i, j) z[((i) - 1) + (long)((j) - 1) * ldz]
    if (n == 0) return 0;
    if (ilo == ihi) { wr[ilo - 1] = H(ilo, ilo); wi[ilo - 1] = 0; return 0; }
    for (long j = ilo; j <= ihi - 3; j++) { H(j + 2, j) = 0; H(j + 3, j) = 0; }
    if (ilo <= ihi - 2) H(ihi, ihi - 2) = 0;
    long nh = ihi - ilo + 1, nz = ihiz - iloz + 1, i1 = 1, i2 = n;
    double safmin = la_lamch("S", flt), ulp = la_lamch("P", flt), smlnum = safmin * ((double)nh / ulp);
    long itmax = 30 * MAX(10, nh), i = ihi;
    const long kexsh = 10;
    while (i >= ilo) {
        long l = ilo, its;
        int conv = 0;
        for (its = 0; its <= itmax; its++) {
            long kk;
            for (kk = i; kk > l; kk--) {
                if (fabs(H(kk, kk - 1)) <= smlnum) break;
                double tst = fabs(H(kk - 1, kk - 1)) + fabs(H(kk, kk));
                if (tst == 0) { if (kk - 2 >= ilo) tst += fabs(H(kk - 1, kk - 2)); if (kk + 1 <= ihi) tst += fabs(H(kk + 1, kk)); }
                if (fabs(H(kk, kk - 1)) <= ulp * tst) {
                    double ab = MAX(fabs(H(kk, kk - 1)), fabs(H(kk - 1, kk))), ba = MIN(fabs(H(kk, kk - 1)), fabs(H(kk - 1, kk)));
                    double aa = MAX(fabs(H(kk, kk)), fabs(H(kk - 1, kk - 1) - H(kk, kk))), bb = MIN(fabs(H(kk, kk)), fabs(H(kk - 1, kk - 1) - H(kk, kk)));
                    double s = aa + ab;
                    if (ba * (ab / s) <= MAX(smlnum, ulp * (bb * (aa / s)))) break;
                }
            }
            l = kk;
            if (l > ilo) H(l, l - 1) = 0;
            if (l >= i - 1) { conv = 1; break; }
            if (!wantt) { i1 = l; i2 = i; }
            double h11, h12, h21, h22, s;
            if (its == 2 * kexsh) {   /* deslocamentos excepcionais nas iterações 10 e 20, como o LAPACK 3.9 do Accelerate */
                s = fabs(H(i, i - 1)) + fabs(H(i - 1, i - 2));
                h11 = 0.75 * s + H(i, i); h12 = -0.4375 * s; h21 = s; h22 = h11;
            } else if (its == kexsh) {
                s = fabs(H(l + 1, l)) + fabs(H(l + 2, l + 1));
                h11 = 0.75 * s + H(l, l); h12 = -0.4375 * s; h21 = s; h22 = h11;
            } else { h11 = H(i - 1, i - 1); h21 = H(i, i - 1); h12 = H(i - 1, i); h22 = H(i, i); }
            s = fabs(h11) + fabs(h12) + fabs(h21) + fabs(h22);
            double rt1r, rt1i, rt2r, rt2i;
            if (s == 0) rt1r = rt1i = rt2r = rt2i = 0;
            else {
                h11 /= s; h21 /= s; h12 /= s; h22 /= s;
                double tr = (h11 + h22) / 2, det = (h11 - tr) * (h22 - tr) - h12 * h21, rtdisc = sqrt(fabs(det));
                if (det >= 0) { rt1r = tr * s; rt2r = rt1r; rt1i = rtdisc * s; rt2i = -rt1i; }
                else {
                    rt1r = tr + rtdisc; rt2r = tr - rtdisc;
                    if (fabs(rt1r - h22) <= fabs(rt2r - h22)) { rt1r *= s; rt2r = rt1r; } else { rt2r *= s; rt1r = rt2r; }
                    rt1i = rt2i = 0;
                }
            }
            long m;
            double v[3];
            for (m = i - 2; m >= l; m--) {
                double h21s = H(m + 1, m);
                s = fabs(H(m, m) - rt2r) + fabs(rt2i) + fabs(h21s);
                h21s = H(m + 1, m) / s;
                v[0] = h21s * H(m, m + 1) + (H(m, m) - rt1r) * ((H(m, m) - rt2r) / s) - rt1i * (rt2i / s);
                v[1] = h21s * (H(m, m) + H(m + 1, m + 1) - rt1r - rt2r);
                v[2] = h21s * H(m + 2, m + 1);
                s = fabs(v[0]) + fabs(v[1]) + fabs(v[2]);
                v[0] /= s; v[1] /= s; v[2] /= s;
                if (m == l) break;
                double h00 = fabs(H(m, m - 1)) * (fabs(v[1]) + fabs(v[2]));
                double h01 = fabs(v[0]) * (fabs(H(m - 1, m - 1)) + fabs(H(m, m)) + fabs(H(m + 1, m + 1)));
                if (h00 <= ulp * h01) break;
            }
            for (long k = m; k <= i - 1; k++) {
                long nr = MIN(3, i - k + 1);
                if (k > m) for (long q = 0; q < nr; q++) v[q] = H(k + q, k - 1);
                double t1 = r_larfg((int)nr, &v[0], &v[1]);
                if (k > m) { H(k, k - 1) = v[0]; H(k + 1, k - 1) = 0; if (k < i - 1) H(k + 2, k - 1) = 0; }
                else if (m > l) H(k, k - 1) = H(k, k - 1) * (1 - t1);
                double v2 = v[1], t2 = t1 * v2;
                if (nr == 3) {
                    double v3 = v[2], t3 = t1 * v3;
                    for (long j = k; j <= i2; j++) {
                        double sm = H(k, j) + v2 * H(k + 1, j) + v3 * H(k + 2, j);
                        H(k, j) -= sm * t1; H(k + 1, j) -= sm * t2; H(k + 2, j) -= sm * t3;
                    }
                    for (long j = i1; j <= MIN(k + 3, i); j++) {
                        double sm = H(j, k) + v2 * H(j, k + 1) + v3 * H(j, k + 2);
                        H(j, k) -= sm * t1; H(j, k + 1) -= sm * t2; H(j, k + 2) -= sm * t3;
                    }
                    if (wantz)
                        for (long j = iloz; j <= ihiz; j++) {
                            double sm = Z(j, k) + v2 * Z(j, k + 1) + v3 * Z(j, k + 2);
                            Z(j, k) -= sm * t1; Z(j, k + 1) -= sm * t2; Z(j, k + 2) -= sm * t3;
                        }
                } else if (nr == 2) {
                    for (long j = k; j <= i2; j++) { double sm = H(k, j) + v2 * H(k + 1, j); H(k, j) -= sm * t1; H(k + 1, j) -= sm * t2; }
                    for (long j = i1; j <= i; j++) { double sm = H(j, k) + v2 * H(j, k + 1); H(j, k) -= sm * t1; H(j, k + 1) -= sm * t2; }
                    if (wantz) for (long j = iloz; j <= ihiz; j++) { double sm = Z(j, k) + v2 * Z(j, k + 1); Z(j, k) -= sm * t1; Z(j, k + 1) -= sm * t2; }
                }
            }
        }
        if (!conv) return i;
        if (l == i) { wr[i - 1] = H(i, i); wi[i - 1] = 0; }
        else if (l == i - 1) {
            double cs, sn;
            r_lanv2(&H(i - 1, i - 1), &H(i - 1, i), &H(i, i - 1), &H(i, i), &wr[i - 2], &wi[i - 2], &wr[i - 1], &wi[i - 1], &cs, &sn);
            if (wantt) {
                if (i2 > i) r_rot(i2 - i, &H(i - 1, i + 1), ldh, &H(i, i + 1), ldh, cs, sn);
                r_rot(i - i1 - 1, &H(i1, i - 1), 1, &H(i1, i), 1, cs, sn);
            }
            if (wantz) r_rot(nz, &Z(iloz, i - 1), 1, &Z(iloz, i), 1, cs, sn);
        }
        i = l - 1;
    }
    return 0;
#undef H
#undef Z
}

/* ---------------------------------------------------------------- QR complexo (xLAHQR) */
static cd zsqrt_(cd a) {
    double r = cab(a);
    if (r == 0) return 0;
    double x = sqrt(0.5 * (r + fabs(CR(a)))), y = CI(a) / (2 * x);
    if (CR(a) >= 0) return CM(x, y);
    return CI(a) >= 0 ? CM(fabs(y), x) : CM(fabs(y), -x);
}
static long z_lahqr(int wantt, int wantz, long n, long ilo, long ihi, cd *h, long ldh, cd *w, long iloz, long ihiz,
                    cd *z, long ldz, int flt) {
#define H(i, j) h[((i) - 1) + (long)((j) - 1) * ldh]
#define Z(i, j) z[((i) - 1) + (long)((j) - 1) * ldz]
    if (n == 0) return 0;
    if (ilo == ihi) { w[ilo - 1] = H(ilo, ilo); return 0; }
    for (long j = ilo; j <= ihi - 3; j++) { H(j + 2, j) = 0; H(j + 3, j) = 0; }
    if (ilo <= ihi - 2) H(ihi, ihi - 2) = 0;
    long jlo = wantt ? 1 : ilo, jhi = wantt ? n : ihi;
    for (long i = ilo + 1; i <= ihi; i++)
        if (CI(H(i, i - 1)) != 0) {
            cd sc = csc(1 / cab1(H(i, i - 1)), H(i, i - 1));
            sc = csc(1 / cab(sc), ccj(sc));
            H(i, i - 1) = cab(H(i, i - 1));
            for (long j = i; j <= jhi; j++) H(i, j) = cmul(sc, H(i, j));
            for (long j = jlo; j <= MIN(jhi, i + 1); j++) H(j, i) = cmul(ccj(sc), H(j, i));
            if (wantz) for (long j = iloz; j <= ihiz; j++) Z(j, i) = cmul(ccj(sc), Z(j, i));
        }
    long nh = ihi - ilo + 1, nz = ihiz - iloz + 1, i1 = 1, i2 = n;
    double safmin = la_lamch("S", flt), ulp = la_lamch("P", flt), smlnum = safmin * ((double)nh / ulp);
    long itmax = 30 * MAX(10, nh), i = ihi;
    const long kexsh = 10;
    while (i >= ilo) {
        long l = ilo;
        int conv = 0;
        for (long its = 0; its <= itmax; its++) {
            long kk;
            for (kk = i; kk > l; kk--) {
                if (cab1(H(kk, kk - 1)) <= smlnum) break;
                double tst = cab1(H(kk - 1, kk - 1)) + cab1(H(kk, kk));
                if (tst == 0) { if (kk - 2 >= ilo) tst += fabs(CR(H(kk - 1, kk - 2))); if (kk + 1 <= ihi) tst += fabs(CR(H(kk + 1, kk))); }
                if (fabs(CR(H(kk, kk - 1))) <= ulp * tst) {
                    double ab = MAX(cab1(H(kk, kk - 1)), cab1(H(kk - 1, kk))), ba = MIN(cab1(H(kk, kk - 1)), cab1(H(kk - 1, kk)));
                    double aa = MAX(cab1(H(kk, kk)), cab1(H(kk - 1, kk - 1) - H(kk, kk))), bb = MIN(cab1(H(kk, kk)), cab1(H(kk - 1, kk - 1) - H(kk, kk)));
                    double s = aa + ab;
                    if (ba * (ab / s) <= MAX(smlnum, ulp * (bb * (aa / s)))) break;
                }
            }
            l = kk;
            if (l > ilo) H(l, l - 1) = 0;
            if (l >= i) { conv = 1; break; }
            if (!wantt) { i1 = l; i2 = i; }
            cd t;
            if (its == 2 * kexsh) t = 0.75 * fabs(CR(H(i, i - 1))) + H(i, i);
            else if (its == kexsh) t = 0.75 * fabs(CR(H(l + 1, l))) + H(l, l);
            else {
                t = H(i, i);
                cd u = cmul(zsqrt_(H(i - 1, i)), zsqrt_(H(i, i - 1)));
                double s = cab1(u);
                if (s != 0) {
                    cd x = csc(0.5, H(i - 1, i - 1) - t);
                    double sx = cab1(x);
                    s = MAX(s, sx);
                    cd xs = csc(1 / s, x), us = csc(1 / s, u);
                    cd y = csc(s, zsqrt_(cmul(xs, xs) + cmul(us, us)));
                    if (sx > 0) { cd q = csc(1 / sx, x); if (CR(q) * CR(y) + CI(q) * CI(y) < 0) y = -y; }
                    t = t - cmul(u, cdv(u, x + y));
                }
            }
            long m;
            cd v[2];
            for (m = i - 1; m > l; m--) {
                cd h11 = H(m, m), h22 = H(m + 1, m + 1), h11s = h11 - t;
                double h21 = CR(H(m + 1, m)), s = cab1(h11s) + fabs(h21);
                h11s = csc(1 / s, h11s); h21 /= s;
                v[0] = h11s; v[1] = h21;
                double h10 = CR(H(m, m - 1));
                if (fabs(h10) * fabs(h21) <= ulp * (cab1(h11s) * (cab1(h11) + cab1(h22)))) break;
            }
            if (m == l) {
                cd h11s = H(l, l) - t;
                double h21 = CR(H(l + 1, l)), s = cab1(h11s) + fabs(h21);
                v[0] = csc(1 / s, h11s); v[1] = h21 / s;
            }
            for (long k = m; k <= i - 1; k++) {
                if (k > m) { v[0] = H(k, k - 1); v[1] = H(k + 1, k - 1); }
                cd t1 = z_larfg(2, &v[0], &v[1], 1);
                if (k > m) { H(k, k - 1) = v[0]; H(k + 1, k - 1) = 0; }
                cd v2 = v[1];
                double t2 = CR(cmul(t1, v2));
                for (long j = k; j <= i2; j++) {
                    cd sm = cmul(ccj(t1), H(k, j)) + csc(t2, H(k + 1, j));
                    H(k, j) -= sm; H(k + 1, j) -= cmul(sm, v2);
                }
                for (long j = i1; j <= MIN(k + 2, i); j++) {
                    cd sm = cmul(t1, H(j, k)) + csc(t2, H(j, k + 1));
                    H(j, k) -= sm; H(j, k + 1) -= cmul(sm, ccj(v2));
                }
                if (wantz)
                    for (long j = iloz; j <= ihiz; j++) {
                        cd sm = cmul(t1, Z(j, k)) + csc(t2, Z(j, k + 1));
                        Z(j, k) -= sm; Z(j, k + 1) -= cmul(sm, ccj(v2));
                    }
                if (k == m && m > l) {
                    cd temp = 1 - t1;
                    temp = csc(1 / cab(temp), temp);
                    H(m + 1, m) = cmul(H(m + 1, m), ccj(temp));
                    if (m + 2 <= i) H(m + 2, m + 1) = cmul(H(m + 2, m + 1), temp);
                    for (long j = m; j <= i; j++)
                        if (j != m + 1) {
                            if (i2 > j) for (long q = j + 1; q <= i2; q++) H(j, q) = cmul(temp, H(j, q));
                            for (long q = i1; q < j; q++) H(q, j) = cmul(ccj(temp), H(q, j));
                            if (wantz) for (long q = iloz; q <= ihiz; q++) Z(q, j) = cmul(ccj(temp), Z(q, j));
                        }
                }
            }
            cd temp = H(i, i - 1);
            if (CI(temp) != 0) {
                double rt = cab(temp);
                H(i, i - 1) = rt;
                temp = csc(1 / rt, temp);
                if (i2 > i) for (long q = i + 1; q <= i2; q++) H(i, q) = cmul(ccj(temp), H(i, q));
                for (long q = i1; q < i; q++) H(q, i) = cmul(temp, H(q, i));
                if (wantz) for (long q = iloz; q <= ihiz; q++) Z(q, i) = cmul(temp, Z(q, i));
            }
        }
        if (!conv) return i;
        w[i - 1] = H(i, i);
        i = l - 1;
    }
    (void)nz;
    return 0;
#undef H
#undef Z
}

/* ---------------------------------------------------------------- sistemas pequenos e Sylvester por blocos */
/* resolve M y = r (p <= 8, M p x p coluna, destruída) por eliminação com pivô total; pivôs menores que smin viram
 * smin (devolve 1 nesse caso, o "perturbado" da referência) */
static int sm_solve(int p, cd *M, cd *r, double smin) {
    int pr[8], pc[8], pert = 0;
    for (int i = 0; i < p; i++) pc[i] = i;
    for (int c = 0; c < p; c++) {
        int bi = c, bj = c;
        double bm = -1;
        for (int j = c; j < p; j++) for (int i = c; i < p; i++) if (cab1(M[i + j * p]) > bm) { bm = cab1(M[i + j * p]); bi = i; bj = j; }
        pr[c] = bi;
        if (bi != c) { for (int j = 0; j < p; j++) { cd t = M[c + j * p]; M[c + j * p] = M[bi + j * p]; M[bi + j * p] = t; } cd t = r[c]; r[c] = r[bi]; r[bi] = t; }
        if (bj != c) { for (int i = 0; i < p; i++) { cd t = M[i + c * p]; M[i + c * p] = M[i + bj * p]; M[i + bj * p] = t; } int t = pc[c]; pc[c] = pc[bj]; pc[bj] = t; }
        if (cab(M[c + c * p]) < smin) { M[c + c * p] = smin; pert = 1; }
        for (int i = c + 1; i < p; i++) {
            cd f = cdv(M[i + c * p], M[c + c * p]);
            if (cz(f)) continue;
            for (int j = c; j < p; j++) M[i + j * p] -= cmul(f, M[c + j * p]);
            r[i] -= cmul(f, r[c]);
        }
    }
    (void)pr;
    for (int i = p - 1; i >= 0; i--) {
        cd s = r[i];
        for (int j = i + 1; j < p; j++) s -= cmul(M[i + j * p], r[j]);
        r[i] = cdv(s, M[i + i * p]);
    }
    cd y[8];
    for (int i = 0; i < p; i++) y[pc[i]] = r[i];
    for (int i = 0; i < p; i++) r[i] = y[i];
    return pert;
}
/* blocos diagonais de uma (quase) triangular superior T (ld): bs[i] = início do bloco que contém i; devolve o
 * número de blocos e os inícios em st (st[nb] = n) */
static long qt_blocks(long n, const cd *T, long ldt, int real, long *st) {
    long nb = 0;
    for (long i = 0; i < n;) {
        st[nb++] = i;
        i += (real && i + 1 < n && !cz(T[i + 1 + i * ldt])) ? 2 : 1;
    }
    st[nb] = n;
    return nb;
}
/* op(A) X + isgn X op(B) = C (A m x m, B n x n quase triangulares superiores, cheias ld m / ld n; C m x n ld m,
 * sai X). real: blocos 2 x 2 onde a subdiagonal é não nula. Devolve 1 se algum sistema foi perturbado. */
static int syl_blk(int ta, int tb, double isgn, long m, long n, const cd *A, const cd *B, cd *C, int real, double smin) {
    long *sa = lal(m + 1), *sb = lal(n + 1);
    cd *OA = zal(m * m), *OB = zal(n * n);
    int pert = 0;
    if (!sa || !sb || !OA || !OB) goto fim;
    long na = qt_blocks(m, A, m, real, sa), nb = qt_blocks(n, B, n, real, sb);
    for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) OA[i + j * m] = zop(A, m, i, j, ta);
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) OB[i + j * n] = zop(B, n, i, j, tb);
    /* op(A) superior (ta = 0): blocos de linha de baixo para cima; op(B) superior (tb = 0): colunas da esquerda */
    for (long jj = 0; jj < nb; jj++) {
        long J = tb == 0 ? jj : nb - 1 - jj, j0 = sb[J], q = sb[J + 1] - j0;
        for (long ii = 0; ii < na; ii++) {
            long I = ta == 0 ? na - 1 - ii : ii, i0 = sa[I], p = sa[I + 1] - i0;
            cd rhs[4], M[16];
            for (long c = 0; c < q; c++)
                for (long r = 0; r < p; r++) {
                    long gi = i0 + r, gj = j0 + c;
                    cd s = C[gi + gj * m];
                    for (long l = 0; l < m; l++) if (l < i0 || l >= i0 + p) s -= cmul(OA[gi + l * m], C[l + gj * m]);
                    for (long l = 0; l < n; l++) if (l < j0 || l >= j0 + q) s -= csc(isgn, cmul(C[gi + l * m], OB[l + gj * n]));
                    rhs[r + c * p] = s;
                }
            /* zera o bloco ainda não resolvido para as somas seguintes não o usarem */
            int d = (int)(p * q);
            for (int x = 0; x < d * d; x++) M[x] = 0;
            for (long c = 0; c < q; c++)
                for (long r = 0; r < p; r++) {
                    int row = (int)(r + c * p);
                    for (long r2 = 0; r2 < p; r2++) M[row + (r2 + c * p) * d] += OA[(i0 + r) + (i0 + r2) * m];
                    for (long c2 = 0; c2 < q; c2++) M[row + (r + c2 * p) * d] += csc(isgn, OB[(j0 + c2) + (j0 + c) * n]);
                }
            pert |= sm_solve(d, M, rhs, smin);
            for (long c = 0; c < q; c++) for (long r = 0; r < p; r++) C[(i0 + r) + (j0 + c) * m] = rhs[r + c * p];
        }
    }
    /* as somas acima usam C(l, gj) de blocos já resolvidos e ainda não resolvidos: a ordem garante que os
     * coeficientes dos não resolvidos são nulos (triangularidade), então o valor de C neles não importa */
fim:
    free(sa); free(sb); free(OA); free(OB);
    return pert;
}

/* ---------------------------------------------------------------- autovetores da forma de Schur */
/* vetor à direita de T (cd, ld n, quase triangular se real) para o bloco [b0, b0 + p): (T - l I) x = 0, x nulo
 * abaixo do bloco. No caso real 2 x 2, x é o vetor do autovalor de parte imaginária positiva, inicializado como o
 * xTREVC. */
static void sv_right(long n, const cd *T, const long *st, long nb, long bi, int real, cd *x, double smin) {
    long b0 = st[bi], p = st[bi + 1] - b0;
    cd lam;
    for (long i = 0; i < n; i++) x[i] = 0;
    if (p == 1) { lam = T[b0 + b0 * n]; x[b0] = 1; }
    else {
        double a = CR(T[b0 + b0 * n]), b = CR(T[b0 + (b0 + 1) * n]), c = CR(T[b0 + 1 + b0 * n]);
        double wi = sqrt(fabs(b)) * sqrt(fabs(c));
        lam = CM(a, wi);
        if (fabs(b) >= fabs(c)) { x[b0] = 1; x[b0 + 1] = CM(0, wi / b); }
        else { x[b0] = -wi / c; x[b0 + 1] = CM(0, 1); }
    }
    for (long J = bi - 1; J >= 0; J--) {
        long j0 = st[J], q = st[J + 1] - j0;
        cd r[2], M[4];
        for (long r_ = 0; r_ < q; r_++) {
            cd s = 0;
            for (long l = j0 + q; l < b0 + p; l++) s -= cmul(T[j0 + r_ + l * n], x[l]);
            r[r_] = s;
        }
        for (long c_ = 0; c_ < q; c_++) for (long r_ = 0; r_ < q; r_++) M[r_ + c_ * q] = T[j0 + r_ + (j0 + c_) * n] - (r_ == c_ ? lam : 0);
        sm_solve((int)q, M, r, smin);
        for (long r_ = 0; r_ < q; r_++) x[j0 + r_] = r[r_];
    }
    (void)nb; (void)real;
}
/* vetor à esquerda: y^H T = l y^H, isto é (T^H - conj(l) I) y = 0, y nulo acima do bloco */
static void sv_left(long n, const cd *T, const long *st, long nb, long bi, int real, cd *y, double smin) {
    long b0 = st[bi], p = st[bi + 1] - b0;
    cd lam;
    for (long i = 0; i < n; i++) y[i] = 0;
    if (p == 1) { lam = T[b0 + b0 * n]; y[b0] = 1; }
    else {
        double a = CR(T[b0 + b0 * n]), b = CR(T[b0 + (b0 + 1) * n]), c = CR(T[b0 + 1 + b0 * n]);
        double wi = sqrt(fabs(b)) * sqrt(fabs(c));
        lam = CM(a, wi);
        if (fabs(b) >= fabs(c)) { y[b0] = wi / b; y[b0 + 1] = CM(0, 1); }
        else { y[b0] = 1; y[b0 + 1] = CM(0, -wi / c); }
    }
    for (long J = bi + 1; J < nb; J++) {
        long j0 = st[J], q = st[J + 1] - j0;
        cd r[2], M[4];
        for (long r_ = 0; r_ < q; r_++) {
            cd s = 0;
            for (long l = b0; l < j0; l++) s -= cmul(ccj(T[l + (j0 + r_) * n]), y[l]);
            r[r_] = s;
        }
        for (long c_ = 0; c_ < q; c_++) for (long r_ = 0; r_ < q; r_++) M[r_ + c_ * q] = ccj(T[j0 + c_ + (j0 + r_) * n]) - (r_ == c_ ? ccj(lam) : 0);
        sm_solve((int)q, M, r, smin);
        for (long r_ = 0; r_ < q; r_++) y[j0 + r_] = r[r_];
    }
    (void)real;
}
/* escala: real (cpx = 0) maior |x| = 1; par complexo ou complexo: maior |re| + |im| = 1 */
static void ev_norm(cd *x, long n) {
    double m = 0;
    for (long i = 0; i < n; i++) if (cab1(x[i]) > m) m = cab1(x[i]);
    if (m > 0) for (long i = 0; i < n; i++) x[i] = csc(1 / m, x[i]);
}
/* xTREVC / xTREVC3 no geral: T (cd n x n), real = forma de Schur real. side: 'R', 'L', 'B'; how: 'A', 'B', 'S'.
 * VL/VR do usuário (ld, colunas mm); sel (largura w, 0 se how != 'S'); devolve m ou -1 se mm pequeno */
static long trevc_core(int k, int w, int side, int how, iv slv, long n, const cd *T, void *pvl, long ldvl, void *pvr,
                       long ldvr, long mm) {
    int real = !KCPLX(k), wr_ = side == 'R' || side == 'B', wl = side == 'L' || side == 'B';
    long *st = lal(n + 1), nb = qt_blocks(n, T, n, real, st), m = 0;
    /* conta e normaliza a seleção (real: o par fica marcado no primeiro) */
    for (long b = 0; b < nb; b++) {
        long b0 = st[b], p = st[b + 1] - b0;
        int on = how != 'S';
        if (how == 'S') {
            on = ig(slv, b0) != 0 || (p == 2 && ig(slv, b0 + 1) != 0);
            if (p == 2) { is(slv, b0, on); is(slv, b0 + 1, 0); }
        }
        if (on) m += p;
    }
    if (mm < m) { free(st); return -1; }
    cd *x = zal(n), *Q = 0, *y = zal(n);
    double smin = MAX(epsk(k) * nrm_full(1, n, n, T, n) * 1e-3, sfmk(k) * n / epsk(k));
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0 && !wr_) continue;
        if (pass == 1 && !wl) continue;
        void *pv = pass == 0 ? pvr : pvl;
        long ldv = pass == 0 ? ldvr : ldvl;
        if (how == 'B') Q = ldm(k, pv, ldv, n, n);
        long col = 0;
        for (long b = 0; b < nb; b++) {
            long b0 = st[b], p = st[b + 1] - b0;
            if (how == 'S' && !ig(slv, b0)) continue;
            if (pass == 0) sv_right(n, T, st, nb, b, real, x, smin); else sv_left(n, T, st, nb, b, real, x, smin);
            long c0 = how == 'S' ? col : b0;
            if (how == 'B' && Q) {
                for (long i = 0; i < n; i++) { cd s = 0; for (long l = 0; l < n; l++) s += cmul(Q[i + l * n], x[l]); y[i] = s; }
                for (long i = 0; i < n; i++) x[i] = y[i];
            }
            ev_norm(x, n);
            if (p == 1) for (long i = 0; i < n; i++) sel(k, pv, i + c0 * ldv, real ? CM(CR(x[i]), 0) : x[i]);
            else for (long i = 0; i < n; i++) { sel(k, pv, i + c0 * ldv, CR(x[i])); sel(k, pv, i + (c0 + 1) * ldv, CI(x[i])); }
            col += p;
        }
        free(Q); Q = 0;
    }
    free(x); free(y); free(st);
    return m;
}
/* xTREVC (side, howmny, select, n, t, ldt, vl, ldvl, vr, ldvr, mm, m, work, [rwork,] info) e xTREVC3 (... work,
 * lwork, [rwork, lrwork,] info) */
static void g_trevc_(int k, int w, void **a, int v3) {
    int c = KCPLX(k);
    INF(v3 ? (c ? 16 : 14) : (c ? 14 : 13));
    const char *nm = v3 ? "TREVC3" : "TREVC";
    int sd = CH(0), hw = CH(1);
    long n = NI(3), ldt = NI(5), ldvl = NI(7), ldvr = NI(9), mm = NI(10);
    CK(sd != 'R' && sd != 'L' && sd != 'B', nm, 1); CK(hw != 'A' && hw != 'B' && hw != 'S', nm, 2); CK(n < 0, nm, 4);
    CK(ldt < MAX(1, n), nm, 6); CK(ldvl < 1 || ((sd == 'L' || sd == 'B') && ldvl < n), nm, 8);
    CK(ldvr < 1 || ((sd == 'R' || sd == 'B') && ldvr < n), nm, 10);
    if (v3) {
        long lw = NI(13), lrw = c ? NI(15) : 0;
        if (lw == -1 || lrw == -1) { wq(k, a[12], MAX(1, 3 * n)); if (c) srl(k, a[14], 0, MAX(1, n)); return; }
    }
    if (n == 0) { is(VI(11), 0, 0); return; }
    cd *T = ldm(k, a[4], ldt, n, n);
    if (!T) return;
    long m = trevc_core(k, w, sd, hw, VI(2), n, T, a[6], ldvl, a[8], ldvr, mm);
    if (m < 0) { free(T); XE(nm, 11); }
    is(VI(11), 0, m);
    free(T);
}
static void g_trevc(int k, int w, void **a) { g_trevc_(k, w, a, 0); }
static void g_trevc3(int k, int w, void **a) { g_trevc_(k, w, a, 1); }

/* ---------------------------------------------------------------- troca de blocos (xLAEXC, xTREXC) */
/* real: troca os blocos T11 (n1, começa em j1, 0-based) e T22 (n2) de T (double, ld) e acumula em Q. Devolve 1
 * se a troca ficaria instável (T não muda), como a referência. */
static int r_laexc(int wantq, long n, double *t, long ldt, double *q, long ldq, long j1, long n1, long n2) {
#define T_(i, j) t[(i) + (long)(j) * ldt]
    if (n1 == 0 || n2 == 0 || j1 + n1 + n2 > n) return 0;
    long j2 = j1 + 1, j3 = j1 + 2;
    if (n1 == 1 && n2 == 1) {
        double t11 = T_(j1, j1), t22 = T_(j2, j2), cs, sn, r;
        r_lartg39(T_(j1, j2), t22 - t11, &cs, &sn, &r);
        if (j3 < n) r_rot(n - j3, &T_(j1, j3), ldt, &T_(j2, j3), ldt, cs, sn);
        r_rot(j1, &T_(0, j1), 1, &T_(0, j2), 1, cs, sn);
        T_(j1, j1) = t22; T_(j2, j2) = t11;
        if (wantq) r_rot(n, &q[j1 * ldq], 1, &q[j2 * ldq], 1, cs, sn);
        return 0;
    }
    long nd = n1 + n2;
    cd X[4], Ac[4], Bc[4];
    double D[16], dn = 0;
    for (long j = 0; j < nd; j++) for (long i = 0; i < nd; i++) { D[i + j * 4] = T_(j1 + i, j1 + j); dn = MAX(dn, fabs(D[i + j * 4])); }
    double eps = 2.220446049250313e-16, smin = MAX(eps * dn, SFMIN / eps), thresh = MAX(10 * eps * dn, SFMIN / eps);
    for (long j = 0; j < n1; j++) for (long i = 0; i < n1; i++) Ac[i + j * n1] = D[i + j * 4];
    for (long j = 0; j < n2; j++) for (long i = 0; i < n2; i++) Bc[i + j * n2] = D[n1 + i + (n1 + j) * 4];
    for (long j = 0; j < n2; j++) for (long i = 0; i < n1; i++) X[i + j * n1] = D[i + (n1 + j) * 4];
    /* T11 X - X T22 = T12 (scale = 1) */
    syl_blk(0, 0, -1, n1, n2, Ac, Bc, X, 1, smin);
#define XR(i, j) CR(X[(i) + (j) * n1])
    double u[3], u2[3], tau, tau2 = 0, ws;
    /* refletor H = I - tau u u^T aplicado em linhas r0.. (3) das colunas c0..c1 de M (ld), ou nas colunas */
#define RFL(M, ld, uu, tt, r0, c0, c1) for (long c_ = (c0); c_ <= (c1); c_++) { double s_ = 0; for (int q_ = 0; q_ < 3; q_++) s_ += uu[q_] * M[(r0) + q_ + c_ * (ld)]; s_ *= tt; for (int q_ = 0; q_ < 3; q_++) M[(r0) + q_ + c_ * (ld)] -= s_ * uu[q_]; }
#define RFR(M, ld, uu, tt, c0, r0, r1) for (long r_ = (r0); r_ <= (r1); r_++) { double s_ = 0; for (int q_ = 0; q_ < 3; q_++) s_ += uu[q_] * M[r_ + ((c0) + q_) * (ld)]; s_ *= tt; for (int q_ = 0; q_ < 3; q_++) M[r_ + ((c0) + q_) * (ld)] -= s_ * uu[q_]; }
    if (n1 == 1 && n2 == 2) {
        u[0] = 1; u[1] = XR(0, 0); u[2] = XR(0, 1);
        tau = r_larfg(3, &u[2], u);
        u[2] = 1;
        double t11 = T_(j1, j1);
        RFL(D, 4, u, tau, 0, 0, 2); RFR(D, 4, u, tau, 0, 0, 2);
        ws = MAX(MAX(fabs(D[2]), fabs(D[2 + 4])), fabs(D[2 + 8] - t11));
        if (ws > thresh) return 1;
        RFL(t, ldt, u, tau, j1, j1, n - 1); RFR(t, ldt, u, tau, j1, 0, j1 + 1);
        T_(j1 + 2, j1) = 0; T_(j1 + 2, j1 + 1) = 0; T_(j1 + 2, j1 + 2) = t11;
        if (wantq) RFR(q, ldq, u, tau, j1, 0, n - 1);
    } else if (n1 == 2 && n2 == 1) {
        u[0] = -XR(0, 0); u[1] = -XR(1, 0); u[2] = 1;
        tau = r_larfg(3, &u[0], &u[1]);
        u[0] = 1;
        double t33 = T_(j1 + 2, j1 + 2);
        RFL(D, 4, u, tau, 0, 0, 2); RFR(D, 4, u, tau, 0, 0, 2);
        ws = MAX(MAX(fabs(D[1]), fabs(D[2])), fabs(D[0] - t33));
        if (ws > thresh) return 1;
        RFR(t, ldt, u, tau, j1, 0, j1 + 2); RFL(t, ldt, u, tau, j1, j1 + 1, n - 1);
        T_(j1, j1) = t33; T_(j1 + 1, j1) = 0; T_(j1 + 2, j1) = 0;
        if (wantq) RFR(q, ldq, u, tau, j1, 0, n - 1);
    } else {
        u[0] = -XR(0, 0); u[1] = -XR(1, 0); u[2] = 1;
        tau = r_larfg(3, &u[0], &u[1]);
        u[0] = 1;
        double temp = -tau * (XR(0, 1) + u[1] * XR(1, 1));
        u2[0] = -temp * u[1] - XR(1, 1); u2[1] = -temp * u[2]; u2[2] = 1;
        tau2 = r_larfg(3, &u2[0], &u2[1]);
        u2[0] = 1;
        RFL(D, 4, u, tau, 0, 0, 3); RFR(D, 4, u, tau, 0, 0, 3);
        RFL(D, 4, u2, tau2, 1, 0, 3); RFR(D, 4, u2, tau2, 1, 0, 3);
        ws = MAX(MAX(fabs(D[2]), fabs(D[2 + 4])), MAX(fabs(D[3]), fabs(D[3 + 4])));
        if (ws > thresh) return 1;
        RFL(t, ldt, u, tau, j1, j1, n - 1); RFR(t, ldt, u, tau, j1, 0, j1 + 3);
        RFL(t, ldt, u2, tau2, j1 + 1, j1, n - 1); RFR(t, ldt, u2, tau2, j1 + 1, 0, j1 + 3);
        T_(j1 + 2, j1) = 0; T_(j1 + 2, j1 + 1) = 0; T_(j1 + 3, j1) = 0; T_(j1 + 3, j1 + 1) = 0;
        if (wantq) { RFR(q, ldq, u, tau, j1, 0, n - 1); RFR(q, ldq, u2, tau2, j1 + 1, 0, n - 1); }
    }
#undef RFL
#undef RFR
#undef XR
    /* padroniza os blocos 2 x 2 novos (T11 novo de ordem n2, T22 novo de ordem n1) */
    double cs, sn, a1, a2, a3, a4;
    if (n2 == 2) {
        r_lanv2(&T_(j1, j1), &T_(j1, j1 + 1), &T_(j1 + 1, j1), &T_(j1 + 1, j1 + 1), &a1, &a2, &a3, &a4, &cs, &sn);
        if (j1 + 2 < n) r_rot(n - j1 - 2, &T_(j1, j1 + 2), ldt, &T_(j1 + 1, j1 + 2), ldt, cs, sn);
        r_rot(j1, &T_(0, j1), 1, &T_(0, j1 + 1), 1, cs, sn);
        if (wantq) r_rot(n, &q[j1 * ldq], 1, &q[(j1 + 1) * ldq], 1, cs, sn);
    }
    if (n1 == 2) {
        long p3 = j1 + n2;
        r_lanv2(&T_(p3, p3), &T_(p3, p3 + 1), &T_(p3 + 1, p3), &T_(p3 + 1, p3 + 1), &a1, &a2, &a3, &a4, &cs, &sn);
        if (p3 + 2 < n) r_rot(n - p3 - 2, &T_(p3, p3 + 2), ldt, &T_(p3 + 1, p3 + 2), ldt, cs, sn);
        r_rot(p3, &T_(0, p3), 1, &T_(0, p3 + 1), 1, cs, sn);
        if (wantq) r_rot(n, &q[p3 * ldq], 1, &q[(p3 + 1) * ldq], 1, cs, sn);
    }
    return 0;
#undef T_
}
/* xTREXC real no geral (T double, ld; ifst/ilst 1-based de entrada/saída); devolve info */
static long r_trexc(int wantq, long n, double *t, long ldt, double *q, long ldq, long *pifst, long *pilst) {
#define T_(i, j) t[((i) - 1) + (long)((j) - 1) * ldt]
    long ifst = *pifst, ilst = *pilst;
    if (n <= 1) return 0;
    if (ifst > 1 && T_(ifst, ifst - 1) != 0) ifst--;
    long nbf = (ifst < n && T_(ifst + 1, ifst) != 0) ? 2 : 1;
    if (ilst > 1 && T_(ilst, ilst - 1) != 0) ilst--;
    long nbl = (ilst < n && T_(ilst + 1, ilst) != 0) ? 2 : 1;
    *pifst = ifst;
    if (ifst == ilst) { *pilst = ilst; return 0; }
    long here = ifst;
#define EXC(j, a_, b_) do { if (r_laexc(wantq, n, t, ldt, q, ldq, (j) - 1, (a_), (b_))) { *pilst = here; return 1; } } while (0)
    if (ifst < ilst) {
        if (nbf == 2 && nbl == 1) ilst--;
        if (nbf == 1 && nbl == 2) ilst++;
        while (here < ilst) {
            if (nbf == 1 || nbf == 2) {
                long nbn = 1;
                if (here + nbf + 1 <= n && T_(here + nbf + 1, here + nbf) != 0) nbn = 2;
                EXC(here, nbf, nbn);
                here += nbn;
                if (nbf == 2 && T_(here + 1, here) == 0) nbf = 3;
            } else {   /* dois 1 x 1 que se movem um de cada vez */
                long nbn = 1;
                if (here + 3 <= n && T_(here + 3, here + 2) != 0) nbn = 2;
                EXC(here + 1, 1, nbn);
                if (nbn == 1) { EXC(here, 1, 1); here++; }
                else {
                    if (T_(here + 2, here + 1) == 0) nbn = 1;
                    if (nbn == 2) { EXC(here, 1, nbn); here += 2; }
                    else { EXC(here, 1, 1); EXC(here + 1, 1, 1); here += 2; }
                }
            }
        }
    } else {
        while (here > ilst) {
            if (nbf == 1 || nbf == 2) {
                long nbn = 1;
                if (here >= 3 && T_(here - 1, here - 2) != 0) nbn = 2;
                EXC(here - nbn, nbn, nbf);
                here -= nbn;
                if (nbf == 2 && T_(here + 1, here) == 0) nbf = 3;
            } else {
                long nbn = 1;
                if (here >= 3 && T_(here - 1, here - 2) != 0) nbn = 2;
                EXC(here - nbn, nbn, 1);
                if (nbn == 1) { EXC(here, nbn, 1); here--; }
                else {
                    if (T_(here, here - 1) == 0) nbn = 1;
                    if (nbn == 2) { EXC(here - 1, 2, 1); here -= 2; }
                    else { EXC(here, 1, 1); EXC(here - 1, 1, 1); here -= 2; }
                }
            }
        }
    }
#undef EXC
    *pilst = here;
    return 0;
#undef T_
}
/* complexo: move a entrada ifst para ilst (1-based) por rotações */
static void z_trexc(int wantq, long n, cd *T, long ldt, cd *Q, long ldq, long ifst, long ilst) {
    if (n <= 1 || ifst == ilst) return;
    long m1 = ifst < ilst ? 0 : -1, m2 = ifst < ilst ? -1 : 0, m3 = ifst < ilst ? 1 : -1;
    for (long kk = ifst + m1; m3 > 0 ? kk <= ilst + m2 : kk >= ilst + m2; kk += m3) {
        long k0 = kk - 1;   /* troca k0 e k0 + 1 */
        cd t11 = T[k0 + k0 * ldt], t22 = T[k0 + 1 + (k0 + 1) * ldt], sn, r;
        double cs;
        z_lartg(T[k0 + (k0 + 1) * ldt], t22 - t11, &cs, &sn, &r);
        for (long j = k0 + 2; j < n; j++) {
            cd x = T[k0 + j * ldt], y = T[k0 + 1 + j * ldt];
            T[k0 + j * ldt] = csc(cs, x) + cmul(sn, y); T[k0 + 1 + j * ldt] = csc(cs, y) - cmul(ccj(sn), x);
        }
        for (long i = 0; i < k0; i++) {
            cd x = T[i + k0 * ldt], y = T[i + (k0 + 1) * ldt];
            T[i + k0 * ldt] = csc(cs, x) + cmul(ccj(sn), y); T[i + (k0 + 1) * ldt] = csc(cs, y) - cmul(sn, x);
        }
        T[k0 + k0 * ldt] = t22; T[k0 + 1 + (k0 + 1) * ldt] = t11;
        if (wantq)
            for (long i = 0; i < n; i++) {
                cd x = Q[i + k0 * ldq], y = Q[i + (k0 + 1) * ldq];
                Q[i + k0 * ldq] = csc(cs, x) + cmul(ccj(sn), y); Q[i + (k0 + 1) * ldq] = csc(cs, y) - cmul(sn, x);
            }
    }
}
static double *ldrm(int k, const void *a, long lda, long m, long n) {   /* real m x n */
    double *r = ral(m * n);
    if (r && a) for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) r[i + j * m] = grl(k, a, i + j * lda);
    return r;
}
static void strm(int k, void *a, long lda, const double *r, long m, long n) {
    if (a && r) for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) srl(k, a, i + j * lda, r[i + j * m]);
}
/* xTREXC real (compq, n, t, ldt, q, ldq, ifst, ilst, work, info); complexo (compq, n, t, ldt, q, ldq, ifst, ilst, info) */
static void g_trexc(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 8 : 9);
    int cq = CH(0);
    long n = NI(1), ldt = NI(3), ldq = NI(5), ifst = NI(6), ilst = NI(7);
    CK(cq != 'N' && cq != 'V', "TREXC", 1); CK(n < 0, "TREXC", 2); CK(ldt < MAX(1, n), "TREXC", 4);
    CK(ldq < 1 || (cq == 'V' && ldq < MAX(1, n)), "TREXC", 6);
    CK((ifst < 1 || ifst > n) && n > 0, "TREXC", 7); CK((ilst < 1 || ilst > n) && n > 0, "TREXC", 8);
    if (n <= 1) return;
    if (c) {
        cd *T = ldm(k, a[2], ldt, n, n), *Q = cq == 'V' ? ldm(k, a[4], ldq, n, n) : 0;
        if (T && (cq != 'V' || Q)) {
            z_trexc(cq == 'V', n, T, n, Q, n, ifst, ilst);
            stm(k, a[2], ldt, T, n, n);
            if (Q) stm(k, a[4], ldq, Q, n, n);
        }
        free(T); free(Q);
    } else {
        double *T = ldrm(k, a[2], ldt, n, n), *Q = cq == 'V' ? ldrm(k, a[4], ldq, n, n) : 0;
        if (T && (cq != 'V' || Q)) {
            long r = r_trexc(cq == 'V', n, T, n, Q, n, &ifst, &ilst);
            strm(k, a[2], ldt, T, n, n);
            if (Q) strm(k, a[4], ldq, Q, n, n);
            is(VI(6), 0, ifst); is(VI(7), 0, ilst);
            is(info, 0, r);
        }
        free(T); free(Q);
    }
}
/* xLAEXC (wantq, n, t, ldt, q, ldq, j1, n1, n2, work, info) */
static void g_laexc(int k, int w, void **a) {
    long n = NI(1), ldt = NI(3), ldq = NI(5), j1 = NI(6), n1 = NI(7), n2 = NI(8);
    int wq_ = ig(VI(0), 0) != 0;
    is(VI(10), 0, 0);
    if (n == 0 || n1 == 0 || n2 == 0 || j1 + n1 > n) return;
    double *T = ldrm(k, a[2], ldt, n, n), *Q = wq_ ? ldrm(k, a[4], ldq, n, n) : 0;
    if (T && (!wq_ || Q)) {
        int r = r_laexc(wq_, n, T, n, Q, n, j1 - 1, n1, n2);
        is(VI(10), 0, r);
        if (!r) { strm(k, a[2], ldt, T, n, n); if (Q) strm(k, a[4], ldq, Q, n, n); }
    }
    free(T); free(Q);
}
/* xLANV2 (a, b, c, d, rt1r, rt1i, rt2r, rt2i, cs, sn) */
static void g_lanv2(int k, int w, void **a) {
    double v[10];
    for (int i = 0; i < 4; i++) v[i] = NR(i);
    r_lanv2(&v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9]);
    for (int i = 0; i < 10; i++) srl(k, a[i], 0, v[i]);
}

/* ---------------------------------------------------------------- Sylvester (xTRSYL, xTRSYL3, xLASY2) e xLALN2 */
/* xTRSYL (trana, tranb, isgn, m, n, a, lda, b, ldb, c, ldc, scale, info); xTRSYL3 (... scale, iwork, liwork,
 * swork, ldswork, info) */
static void g_trsyl_(int k, int w, void **a, int v3) {
    INF(v3 ? 16 : 12);
    const char *nm = v3 ? "TRSYL3" : "TRSYL";
    int ta = mdk(k, CH(0)), tb = mdk(k, CH(1));
    long isg = NI(2), m = NI(3), n = NI(4), lda = NI(6), ldb = NI(8), ldc = NI(10);
    CK(ta < 0, nm, 1); CK(tb < 0, nm, 2); CK(isg != 1 && isg != -1, nm, 3); CK(m < 0, nm, 4); CK(n < 0, nm, 5);
    CK(lda < MAX(1, m), nm, 7); CK(ldb < MAX(1, n), nm, 9); CK(ldc < MAX(1, m), nm, 11);
    if (v3) {
        long liw = NI(13);
        if (liw == -1 || ig(VI(15), 0) == -1) {   /* consulta: iwork(1) e swork(1,1) com o tamanho mínimo */
            is(VI(12), 0, MAX(1, m + n + 2)); is(VI(15), 0, MAX(1, m + n)); srl(k, a[14], 0, MAX(2, 2 * (m + n)));
            return;
        }
    }
    srl(k, a[11], 0, 1);
    if (m == 0 || n == 0) return;
    cd *A = ldm(k, a[5], lda, m, m), *B = ldm(k, a[7], ldb, n, n), *C = ldm(k, a[9], ldc, m, n);
    if (A && B && C) {
        double an = MAX(nrm_full(0, m, m, A, m), nrm_full(0, n, n, B, n));
        double smin = MAX(epsk(k) * an, sfmk(k) / epsk(k));
        int r = syl_blk(ta, tb, (double)isg, m, n, A, B, C, !KCPLX(k), smin);
        stm(k, a[9], ldc, C, m, n);
        is(info, 0, r);
    }
    free(A); free(B); free(C);
}
static void g_trsyl(int k, int w, void **a) { g_trsyl_(k, w, a, 0); }
static void g_trsyl3(int k, int w, void **a) { g_trsyl_(k, w, a, 1); }
/* xLASY2 (ltranl, ltranr, isgn, n1, n2, tl, ldtl, tr, ldtr, b, ldb, scale, x, ldx, xnorm, info) */
static void g_lasy2(int k, int w, void **a) {
    int tl = ig(VI(0), 0) != 0, tr = ig(VI(1), 0) != 0;
    long isg = NI(2), n1 = NI(3), n2 = NI(4), ldtl = NI(6), ldtr = NI(8), ldb = NI(10), ldx = NI(13);
    is(VI(15), 0, 0);
    srl(k, a[11], 0, 1); srl(k, a[14], 0, 0);
    if (n1 == 0 || n2 == 0) return;
    cd *A = ldm(k, a[5], ldtl, n1, n1), *B = ldm(k, a[7], ldtr, n2, n2), *C = ldm(k, a[9], ldb, n1, n2);
    if (A && B && C) {
        /* blocos 2 x 2 cheios: sem estrutura triangular, resolve o sistema de Kronecker inteiro */
        int d = (int)(n1 * n2);
        cd M[16], r[4];
        for (int x = 0; x < 16; x++) M[x] = 0;
        for (long c2 = 0; c2 < n2; c2++)
            for (long r1 = 0; r1 < n1; r1++) {
                int row = (int)(r1 + c2 * n1);
                r[row] = C[r1 + c2 * n1];
                for (long r2 = 0; r2 < n1; r2++) M[row + (r2 + c2 * n1) * d] += zop(A, n1, r1, r2, tl);
                for (long c3 = 0; c3 < n2; c3++) M[row + (r1 + c3 * n1) * d] += csc((double)isg, zop(B, n2, c3, c2, tr));
            }
        double an = MAX(nrm_full(0, n1, n1, A, n1), nrm_full(0, n2, n2, B, n2));
        int pert = sm_solve(d, M, r, MAX(EPSD * an, SFMIN));
        double xn = 0;
        for (long r1 = 0; r1 < n1; r1++) { double s = 0; for (long c2 = 0; c2 < n2; c2++) { s += fabs(CR(r[r1 + c2 * n1])); sel(k, a[12], r1 + c2 * ldx, r[r1 + c2 * n1]); } xn = MAX(xn, s); }
        srl(k, a[14], 0, xn);
        is(VI(15), 0, pert);
    }
    free(A); free(B); free(C);
}
/* xLALN2 (ltrans, na, nw, smin, ca, a, lda, d1, d2, b, ldb, wr, wi, x, ldx, scale, xnorm, info):
 * (ca op(A) - w D) X = scale B, w = wr + i wi (nw = 2: B e X com as colunas real e imaginária) */
static void g_laln2(int k, int w, void **a) {
    int tr = ig(VI(0), 0) != 0;
    long na = NI(1), nw = NI(2), lda = NI(6), ldb = NI(10), ldx = NI(14);
    double smin = NR(3), ca = NR(4), d1 = NR(7), d2 = NR(8), wr = NR(11), wi = NR(12);
    cd wv = CM(wr, nw == 2 ? wi : 0), M[4], r[2];
    for (long j = 0; j < na; j++)
        for (long i = 0; i < na; i++) {
            double aij = tr ? grl(k, a[5], j + i * lda) : grl(k, a[5], i + j * lda);
            M[i + j * na] = ca * aij - (i == j ? cmul(wv, CM(i == 0 ? d1 : d2, 0)) : 0);
        }
    for (long i = 0; i < na; i++) r[i] = CM(grl(k, a[9], i), nw == 2 ? grl(k, a[9], i + ldb) : 0);
    int pert = sm_solve((int)na, M, r, MAX(smin, SFMIN));
    double xn = 0;
    for (long i = 0; i < na; i++) {
        srl(k, a[13], i, CR(r[i]));
        if (nw == 2) srl(k, a[13], i + ldx, CI(r[i]));
        xn = MAX(xn, fabs(CR(r[i])) + (nw == 2 ? fabs(CI(r[i])) : 0));
    }
    srl(k, a[15], 0, 1); srl(k, a[16], 0, xn);
    is(VI(17), 0, pert);
}

/* ---------------------------------------------------------------- xHSEQR, xLAHQR, xLAQR0/4, xLAQR1 */
/* Hessenberg (cd, ld n) -> Schur; real converte para double. wantt/wantz; Z (cd n x n) já com a matriz inicial.
 * w: autovalores (cd); devolve info */
static long hqr_any(int k, int wantt, int wantz, long n, long ilo, long ihi, cd *Hc, cd *Zc, cd *wv, long iloz, long ihiz) {
    long r = 0;
    if (KCPLX(k)) return z_lahqr(wantt, wantz, n, ilo, ihi, Hc, n, wv, iloz, ihiz, Zc, n, KFLT(k));
    double *h = ral(n * n), *z = wantz ? ral(n * n) : 0, *wr = ral(n), *wi = ral(n);
    if (!h || !wr || !wi || (wantz && !z)) { free(h); free(z); free(wr); free(wi); return ihi; }
    for (long i = 0; i < n * n; i++) { h[i] = CR(Hc[i]); if (z) z[i] = CR(Zc[i]); }
    for (long i = 0; i < n; i++) { wr[i] = CR(wv[i]); wi[i] = CI(wv[i]); }
    r = r_lahqr(wantt, wantz, n, ilo, ihi, h, n, wr, wi, iloz, ihiz, z, n, KFLT(k));
    for (long i = 0; i < n * n; i++) { Hc[i] = h[i]; if (z) Zc[i] = z[i]; }
    for (long i = 0; i < n; i++) wv[i] = CM(wr[i], wi[i]);
    free(h); free(z); free(wr); free(wi);
    return r;
}
static void st_w(int k, void *pwr, void *pwi, const cd *wv, long n) {
    if (KCPLX(k)) { for (long i = 0; i < n; i++) sel(k, pwr, i, wv[i]); }
    else for (long i = 0; i < n; i++) { srl(k, pwr, i, CR(wv[i])); srl(k, pwi, i, CI(wv[i])); }
}
static cd *ld_w(int k, const void *pwr, const void *pwi, long n) {
    cd *wv = zal(n);
    if (wv) for (long i = 0; i < n; i++) wv[i] = KCPLX(k) ? gel(k, pwr, i) : CM(grl(k, pwr, i), grl(k, pwi, i));
    return wv;
}
/* xLAHQR real (wantt, wantz, n, ilo, ihi, h, ldh, wr, wi, iloz, ihiz, z, ldz, info); complexo (..., h, ldh, w,
 * iloz, ihiz, z, ldz, info). xLAQR0/xLAQR4: o mesmo com work, lwork antes de info. */
static void g_lahqr_(int k, int w, void **a, int wk) {
    int c = KCPLX(k), o = c ? -1 : 0;
    INF((c ? 12 : 13) + (wk ? 2 : 0));
    int wt = ig(VI(0), 0) != 0, wz = ig(VI(1), 0) != 0;
    long n = NI(2), ilo = NI(3), ihi = NI(4), ldh = NI(6), iloz = NI(9 + o), ihiz = NI(10 + o), ldz = NI(12 + o);
    if (wk && la_qry(k, a[13 + o], NI(14 + o), MAX(1, n))) return;
    if (n == 0) return;
    cd *Hc = ldm(k, a[5], ldh, n, n), *Zc = wz ? zal(n * n) : 0, *wv = ld_w(k, a[7], c ? 0 : a[8], n);
    if (Hc && wv && (!wz || Zc)) {
        if (wz) for (long j = 0; j < n; j++) for (long i = iloz - 1; i < ihiz; i++) Zc[i + j * n] = gel(k, a[11 + o], i + j * ldz);
        long r = hqr_any(k, wt, wz, n, ilo, ihi, Hc, Zc, wv, iloz, ihiz);
        is(info, 0, r);
        stm(k, a[5], ldh, Hc, n, n);
        if (wz) for (long j = 0; j < n; j++) for (long i = iloz - 1; i < ihiz; i++) sel(k, a[11 + o], i + j * ldz, Zc[i + j * n]);
        /* só os autovalores calculados (ilo..ihi, ou os que convergiram de r + 1 em diante) */
        for (long i = MAX(ilo, r + 1) - 1; i < ihi; i++) {
            if (c) sel(k, a[7], i, wv[i]); else { srl(k, a[7], i, CR(wv[i])); srl(k, a[8], i, CI(wv[i])); }
        }
    }
    free(Hc); free(Zc); free(wv);
}
static void g_lahqr(int k, int w, void **a) { g_lahqr_(k, w, a, 0); }
static void g_laqr0(int k, int w, void **a) { g_lahqr_(k, w, a, 1); }
/* xHSEQR real (job, compz, n, ilo, ihi, h, ldh, wr, wi, z, ldz, work, lwork, info); complexo (job, compz, n,
 * ilo, ihi, h, ldh, w, z, ldz, work, lwork, info) */
static void g_hseqr(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? -1 : 0;
    INF(13 + o);
    int job = CH(0), cz_ = CH(1);
    long n = NI(2), ilo = NI(3), ihi = NI(4), ldh = NI(6), ldz = NI(10 + o), lw = NI(12 + o);
    CK(job != 'E' && job != 'S', "HSEQR", 1); CK(cz_ != 'N' && cz_ != 'I' && cz_ != 'V', "HSEQR", 2); CK(n < 0, "HSEQR", 3);
    CK(ilo < 1 || ilo > MAX(1, n), "HSEQR", 4); CK(ihi < MIN(ilo, n) || ihi > n, "HSEQR", 5); CK(ldh < MAX(1, n), "HSEQR", 7);
    CK(ldz < 1 || (cz_ != 'N' && ldz < MAX(1, n)), "HSEQR", 11 + o); CK(lw < MAX(1, n) && lw != -1, "HSEQR", 13 + o);
    if (la_qry(k, a[11 + o], lw, MAX(1, n))) return;
    if (n == 0) return;
    cd *Hc = ldm(k, a[5], ldh, n, n), *Zc = cz_ != 'N' ? zal(n * n) : 0, *wv = zal(n);
    if (Hc && wv && (cz_ == 'N' || Zc)) {
        if (cz_ == 'I') for (long i = 0; i < n; i++) Zc[i + i * n] = 1;
        else if (cz_ == 'V') for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Zc[i + j * n] = gel(k, a[9 + o], i + j * ldz);
        for (long i = 0; i < ilo - 1; i++) wv[i] = Hc[i + i * n];
        for (long i = ihi; i < n; i++) wv[i] = Hc[i + i * n];
        long r = hqr_any(k, job == 'S', cz_ != 'N', n, ilo, ihi, Hc, Zc, wv, ilo, ihi);
        is(info, 0, r);
        if (job == 'S' || r) for (long j = 0; j < n; j++) for (long i = j + 2; i < n; i++) Hc[i + j * n] = 0;
        stm(k, a[5], ldh, Hc, n, n);
        if (Zc) stm(k, a[9 + o], ldz, Zc, n, n);
        st_w(k, a[7], c ? 0 : a[8], wv, n);
    }
    free(Hc); free(Zc); free(wv);
}
/* xLAQR1 real (n, h, ldh, sr1, si1, sr2, si2, v); complexo (n, h, ldh, s1, s2, v): múltiplo da primeira coluna
 * de (H - s1 I)(H - s2 I), n = 2 ou 3 */
static void g_laqr1(int k, int w, void **a) {
    long n = NI(0), ldh = NI(2);
    if (n != 2 && n != 3) return;
    cd s1, s2;
    void *pv;
    if (KCPLX(k)) { s1 = NC(3); s2 = NC(4); pv = a[5]; }
    else { s1 = CM(NR(3), NR(4)); s2 = CM(NR(5), NR(6)); pv = a[7]; }
    cd Hm[9], v[3];
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Hm[i + j * n] = gel(k, a[1], i + j * ldh);
    double s = 0;
    for (long i = 0; i < n; i++) s += cab1(Hm[i] - (i == 0 ? s2 : 0));
    if (s == 0) { for (long i = 0; i < n; i++) sel(k, pv, i, 0); return; }
    cd c0[3];
    for (long i = 0; i < n; i++) c0[i] = csc(1 / s, Hm[i] - (i == 0 ? s2 : 0));
    for (long i = 0; i < n; i++) {
        cd t = 0;
        for (long l = 0; l < n; l++) t += cmul(Hm[i + l * n] - (i == l ? s1 : 0), c0[l]);
        v[i] = t;
    }
    for (long i = 0; i < n; i++) sel(k, pv, i, KCPLX(k) ? v[i] : CM(CR(v[i]), 0));
}

/* ---------------------------------------------------------------- reordenação (xTRSEN) e condição */
/* ---------------------------------------------------------------- estimativa da norma 1 (xLACN2 / xLACON) */
/* um passo da comunicação reversa do xLACN2 (Higham), real (cplx = 0, partes imaginárias nulas) ou complexo;
 * isave[0..2] como na referência (índices 1-based em isave[1]) */
static void lacn2_cd(int cplx, long n, cd *v, cd *x, long *isgn, double *est, int *kase, long *isave) {
    const long itmax = 5;
    const double safmin = SFMIN;
#define SUM1(z) ({ double s_ = 0; for (long i_ = 0; i_ < n; i_++) s_ += cplx ? cab((z)[i_]) : fabs(CR((z)[i_])); s_; })
#define IMAX(z) ({ long b_ = 0; double m_ = -1; for (long i_ = 0; i_ < n; i_++) { double t_ = cplx ? cab((z)[i_]) : fabs(CR((z)[i_])); if (t_ > m_) { m_ = t_; b_ = i_; } } b_ + 1; })
    if (*kase == 0) {
        for (long i = 0; i < n; i++) x[i] = 1.0 / (double)n;
        *kase = 1; isave[0] = 1;
        return;
    }
    long st = isave[0];
    if (st == 1) {
        if (n == 1) { v[0] = x[0]; *est = cplx ? cab(v[0]) : fabs(CR(v[0])); *kase = 0; return; }
        *est = SUM1(x);
        for (long i = 0; i < n; i++) {
            if (cplx) { double ax = cab(x[i]); x[i] = ax > safmin ? csc(1 / ax, x[i]) : 1; }
            else { x[i] = CR(x[i]) >= 0 ? 1 : -1; isgn[i] = CR(x[i]) > 0 ? 1 : -1; }
        }
        *kase = 2; isave[0] = 2;
        return;
    }
    int fin = 0;
    if (st == 2) { isave[1] = IMAX(x); isave[2] = 2; }
    else if (st == 3) {
        for (long i = 0; i < n; i++) v[i] = x[i];
        double old = *est;
        *est = SUM1(v);
        int conv = 0;
        if (!cplx) {
            conv = 1;
            for (long i = 0; i < n; i++) { long xs = CR(x[i]) >= 0 ? 1 : -1; if (xs != isgn[i]) { conv = 0; break; } }
        }
        if (conv || *est <= old) fin = 1;
        else {
            for (long i = 0; i < n; i++) {
                if (cplx) { double ax = cab(x[i]); x[i] = ax > safmin ? csc(1 / ax, x[i]) : 1; }
                else { x[i] = CR(x[i]) >= 0 ? 1 : -1; isgn[i] = CR(x[i]) > 0 ? 1 : -1; }
            }
            *kase = 2; isave[0] = 4;
            return;
        }
    } else if (st == 4) {
        long jl = isave[1];
        isave[1] = IMAX(x);
        double a1 = cplx ? cab(x[jl - 1]) : CR(x[jl - 1]), a2 = cplx ? cab(x[isave[1] - 1]) : fabs(CR(x[isave[1] - 1]));
        if (a1 != a2 && isave[2] < itmax) isave[2]++;
        else fin = 1;
    } else if (st == 5) {
        double t = 2 * (SUM1(x) / (double)(3 * n));
        if (t > *est) { for (long i = 0; i < n; i++) v[i] = x[i]; *est = t; }
        *kase = 0;
        return;
    }
    if (fin) {
        double alt = 1;
        for (long i = 0; i < n; i++) { x[i] = alt * (1 + (double)i / (double)(n - 1)); alt = -alt; }
        *kase = 1; isave[0] = 5;
        return;
    }
    for (long i = 0; i < n; i++) x[i] = 0;
    x[isave[1] - 1] = 1;
    *kase = 1; isave[0] = 3;
#undef SUM1
#undef IMAX
}
/* xLACN2 real (n, v, x, isgn, est, kase, isave); complexo (n, v, x, est, kase, isave) */
static void lacn2_user(int k, int w, void **a, long *isv, int has_isave) {
    int c = KCPLX(k);
    long n = NI(0);
    iv kp = VI(c ? 4 : 5);
    if (n < 1) return;
    cd *v = zal(n), *x = zal(n);
    long *sg = lal(n);
    if (!v || !x || !sg) { free(v); free(x); free(sg); return; }
    for (long i = 0; i < n; i++) { v[i] = gel(k, a[1], i); x[i] = gel(k, a[2], i); if (!c) sg[i] = ig(VI(3), i); }
    long sv[3] = {0, 0, 0};
    if (has_isave) for (int i = 0; i < 3; i++) sv[i] = ig(VI(c ? 5 : 6), i);
    else for (int i = 0; i < 3; i++) sv[i] = isv[i];
    int kase = (int)ig(kp, 0);
    double est = grl(k, a[c ? 3 : 4], 0);
    lacn2_cd(c, n, v, x, sg, &est, &kase, sv);
    for (long i = 0; i < n; i++) { sel(k, a[1], i, v[i]); sel(k, a[2], i, x[i]); if (!c) is(VI(3), i, sg[i]); }
    if (has_isave) for (int i = 0; i < 3; i++) is(VI(c ? 5 : 6), i, sv[i]);
    else for (int i = 0; i < 3; i++) isv[i] = sv[i];
    srl(k, a[c ? 3 : 4], 0, est);
    is(kp, 0, kase);
    free(v); free(x); free(sg);
}
static void g_lacn2(int k, int w, void **a) { lacn2_user(k, w, a, 0, 1); }
/* xLACON guarda o estado entre chamadas, como o SAVE da referência (um estado por tipo, não reentrante) */
static long lacon_isv[4][3];
static void g_lacon(int k, int w, void **a) { lacn2_user(k, w, a, lacon_isv[k & 3], 0); }

/* estimativa de ||A||_1 com o xLACN2; op(ctx, kase, x) troca x por A x (kase 1) ou A^T x / A^H x (kase 2) */
static double est_norm1(int cplx, long n, void (*op)(void *, int, cd *), void *ctx) {
    cd *v = zal(n), *x = zal(n);
    long *sg = lal(n), sv[3] = {0, 0, 0};
    double est = 0;
    int kase = 0;
    if (v && x && sg)
        for (int g = 0; g < 100; g++) {
            lacn2_cd(cplx, n, v, x, sg, &est, &kase, sv);
            if (!kase) break;
            op(ctx, kase, x);
        }
    free(v); free(x); free(sg);
    return est;
}
/* operador inverso de Sylvester: kase 1 resolve T11 X - X T22 = X, kase 2 resolve op(T11) X - X op(T22) = X
 * com op = transposta (real) ou adjunta (complexa), como o xTRSEN faz com o xTRSYL */
typedef struct { long p, q; const cd *A, *B; int real; double smin; } syl_ctx;
static void syl_op(void *c_, int kase, cd *x) {
    syl_ctx *c = c_;
    int md = kase == 1 ? 0 : (c->real ? 1 : 2);
    syl_blk(md, md, -1, c->p, c->q, c->A, c->B, x, c->real, c->smin);
}
/* SEP(T11, T22) do xTRSEN: 1 / estimativa de ||inv(K)||_1 */
static double sep_est(int k, long p, long q, const cd *T11, long ld1, const cd *T22, long ld2) {
    if (p * q == 0) return 0;
    cd *A = zal(p * p), *B = zal(q * q);
    double r = 0;
    if (A && B) {
        for (long j = 0; j < p; j++) for (long i = 0; i < p; i++) A[i + j * p] = T11[i + j * ld1];
        for (long j = 0; j < q; j++) for (long i = 0; i < q; i++) B[i + j * q] = T22[i + j * ld2];
        double an = MAX(nrm_full(0, p, p, A, p), nrm_full(0, q, q, B, q));
        syl_ctx c = {p, q, A, B, !KCPLX(k), MAX(epsk(k) * an, sfmk(k))};
        double est = est_norm1(KCPLX(k), p * q, syl_op, &c);
        double sml = sfmk(k) / (2 * epsk(k));
        r = 1 / MAX(est, sml);
    }
    free(A); free(B);
    return r;
}
/* sistema de ordem n com matriz M já fatorada (LU): kase 1 resolve op1(M), kase 2 resolve op2(M); stk: o vetor do
 * xLACN2 é real de tamanho 2 n com [Re; Im] (o xLAQTR complexo do xTRSNA real) */
typedef struct { long n; cd *M; long *pv; int md1, md2, stk; } lu_ctx;
static void lu_op(void *c_, int kase, cd *x) {
    lu_ctx *c = c_;
    long n = c->n;
    int md = kase == 1 ? c->md1 : c->md2;
    if (!c->stk) { lin_getrs(md, n, 1, c->M, n, c->pv, x, n); return; }
    cd *z = zal(n);
    if (!z) return;
    for (long i = 0; i < n; i++) z[i] = CM(CR(x[i]), CR(x[n + i]));
    lin_getrs(md, n, 1, c->M, n, c->pv, z, n);
    for (long i = 0; i < n; i++) { x[i] = CR(z[i]); x[n + i] = CI(z[i]); }
    free(z);
}
/* SEP do autovalor (ou par) no bloco [b0, b0 + p) da forma de Schur T (cd n x n), como o xTRSNA: leva o bloco ao
 * alto numa cópia e estima a norma da inversa de C = T22 - lambda I */
static double trsna_sep(int k, long n, const cd *T, long b0, long p) {
    int c = KCPLX(k);
    if (n == 1) return cab(T[0]);
    cd *W = zal(n * n);
    double r = 0;
    if (!W) return 0;
    memcpy(W, T, sizeof(cd) * (size_t)(n * n));
    if (c) z_trexc(0, n, W, n, 0, n, b0 + 1, 1);
    else {
        double *t = ral(n * n);
        if (t) {
            for (long i = 0; i < n * n; i++) t[i] = CR(W[i]);
            long f = b0 + 1, l = 1;
            r_trexc(0, n, t, n, 0, n, &f, &l);
            for (long i = 0; i < n * n; i++) W[i] = t[i];
            free(t);
        }
    }
    long m = n - 1;
    cd *M = zal(m * m);
    long *pv = lal(m);
#define W_(i, j) W[(i) + (j) * n]
    if (M && pv) {
        lu_ctx cx = {m, M, pv, c ? 2 : 1, 0, 0};
        long ne = m;
        if (p == 1) {
            for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) M[i + j * m] = W_(i + 1, j + 1) - (i == j ? W_(0, 0) : 0);
        } else {
            /* par complexo: triangulariza o bloco e monta T' + i B do xTRSNA (ordem n - 1, vetor real 2 (n - 1)) */
            double mu = sqrt(fabs(CR(W_(0, 1)))) * sqrt(fabs(CR(W_(1, 0)))), dl = la_lapy2(mu, CR(W_(1, 0)));
            double cs = mu / dl, sn = -CR(W_(1, 0)) / dl;
            for (long j = 0; j < m; j++)
                for (long i = 0; i < m; i++) {
                    long gi = i + 1, gj = j + 1;
                    double tv = CR(W_(gi, gj));
                    if (gi == 1 && gj >= 2) tv *= cs;
                    if (gi == gj && gj >= 2) tv -= CR(W_(0, 0));
                    if (gi == 1 && gj == 1) tv = 0;
                    double bv = 0;
                    if (i == 0) bv = j == 0 ? 2 * mu : sn * CR(W_(0, j + 1));
                    else if (i == j) bv = mu;
                    M[i + j * m] = CM(tv, bv);
                }
            cx.md1 = 2; cx.stk = 1; ne = 2 * m;   /* o xLAQTR transposto complexo usa a adjunta */
        }
#undef W_
        if (lin_getrf(m, m, M, m, pv) == 0) {
            double est = est_norm1(c, ne, lu_op, &cx);
            r = 1 / MAX(est, sfmk(k) / (2 * epsk(k)));
        }
    }
    free(M); free(pv); free(W);
    return r;
}
/* xLAQTR (ltran, lreal, n, t, ldt, b, w, scale, x, work, info): op(T) p = scale c (lreal) ou op(T + i B) (p + i q)
 * = scale (c + i d), com B = [b(1) ... b(n); w na diagonal das linhas 2..n]; no caso complexo, op transposto
 * é a adjunta (T + i B)^H, que é a transposta da forma real 2n x 2n. Resolvido em complexo por LU (scale = 1);
 * pivô nulo vira eps |T| e info = 1, a perturbação da referência. */
static void g_laqtr(int k, int w, void **a) {
    int lt = ig(VI(0), 0) != 0, lr = ig(VI(1), 0) != 0;
    long n = NI(2), ldt = NI(4);
    is(VI(10), 0, 0);
    srl(k, a[7], 0, 1);
    if (n == 0) return;
    double wv = lr ? 0 : NR(6);
    cd *M = zal(n * n), *z = zal(n);
    long *pv = lal(n);
    if (M && z && pv) {
        for (long j = 0; j < n; j++)
            for (long i = 0; i < n; i++) {
                double bv = 0;
                if (!lr) { if (i == 0) bv = grl(k, a[5], j); else if (i == j) bv = wv; }
                M[i + j * n] = CM(grl(k, a[3], i + j * ldt), bv);
            }
        double tn = MAX(nrm_full(0, n, n, M, n), sfmk(k)), smin = MAX(epsk(k) * tn, sfmk(k) / epsk(k));
        if (lin_getrf(n, n, M, n, pv)) is(VI(10), 0, 1);
        for (long i = 0; i < n; i++) if (cab(M[i + i * n]) < smin) { M[i + i * n] = smin; is(VI(10), 0, 1); }
        for (long i = 0; i < n; i++) z[i] = CM(grl(k, a[8], i), lr ? 0 : grl(k, a[8], n + i));
        lin_getrs(lt ? (lr ? 1 : 2) : 0, n, 1, M, n, pv, z, n);   /* complexo: op é a adjunta (medido no host) */
        for (long i = 0; i < n; i++) { srl(k, a[8], i, CR(z[i])); if (!lr) srl(k, a[8], n + i, CI(z[i])); }
    }
    free(M); free(z); free(pv);
}

/* reordena: os blocos selecionados para o alto; real: T e Q double; devolve m (autovalores selecionados) ou
 * -1 se uma troca falhou. sel_of(b) diz se o bloco b0 está selecionado. */
static long reorder_real(long n, double *t, double *q, int wantq, const int *selv, long *info) {
    long ks = 0, m = 0;
    *info = 0;
    for (long kk = 1; kk <= n;) {
        int pair = kk < n && t[kk + (kk - 1) * n] != 0;
        int s = selv[kk - 1] || (pair && selv[kk]);
        long sz = pair ? 2 : 1;
        if (s) {
            m += sz;
            ks++;
            if (kk != ks) {
                long ifst = kk, ilst = ks;
                if (r_trexc(wantq, n, t, n, q, n, &ifst, &ilst)) { *info = 1; return m; }
            }
            if (pair) ks++;
        }
        kk += sz;
    }
    return m;
}
/* xTRSEN real (job, compq, select, n, t, ldt, q, ldq, wr, wi, m, s, sep, work, lwork, iwork, liwork, info);
 * complexo (job, compq, select, n, t, ldt, q, ldq, w, m, s, sep, work, lwork, info) */
static void g_trsen(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? -1 : 0;
    INF(c ? 14 : 17);
    int job = CH(0), cq = CH(1);
    long n = NI(3), ldt = NI(5), ldq = NI(7);
    CK(job != 'N' && job != 'E' && job != 'V' && job != 'B', "TRSEN", 1); CK(cq != 'N' && cq != 'V', "TRSEN", 2);
    CK(n < 0, "TRSEN", 4); CK(ldt < MAX(1, n), "TRSEN", 6); CK(ldq < 1 || (cq == 'V' && ldq < n), "TRSEN", 8);
    long lw = NI(14 + o);
    if (lw == -1 || (!c && NI(16) == -1)) { wq(k, a[13 + o], MAX(1, n * n)); if (!c) is(VI(15), 0, MAX(1, n * n)); return; }
    iv sv = VI(2);
    int *selv = calloc((size_t)(n > 0 ? n : 1), sizeof(int));
    if (!selv) return;
    for (long i = 0; i < n; i++) selv[i] = ig(sv, i) != 0;
    long m = 0;
    cd *Tc = ldm(k, a[4], ldt, n, n), *Qc = cq == 'V' ? ldm(k, a[6], ldq, n, n) : 0;
    if (!Tc || (cq == 'V' && !Qc)) goto fim;
    if (c) {
        long ks = 0;
        for (long kk = 0; kk < n; kk++) if (selv[kk]) { m++; if (kk != ks) z_trexc(cq == 'V', n, Tc, n, Qc, n, kk + 1, ks + 1); ks++; }
    } else {
        double *t = ral(n * n), *q = cq == 'V' ? ral(n * n) : 0;
        long inf2 = 0;
        if (t && (cq != 'V' || q)) {
            for (long i = 0; i < n * n; i++) { t[i] = CR(Tc[i]); if (q) q[i] = CR(Qc[i]); }
            m = reorder_real(n, t, q, cq == 'V', selv, &inf2);
            for (long i = 0; i < n * n; i++) { Tc[i] = t[i]; if (q) Qc[i] = q[i]; }
        }
        free(t); free(q);
        if (inf2) is(info, 0, 1);
    }
    is(VI(10 + o), 0, m);
    stm(k, a[4], ldt, Tc, n, n);
    if (Qc) stm(k, a[6], ldq, Qc, n, n);
    /* autovalores na ordem nova */
    {
        cd *wv = zal(n);
        if (wv) {
            for (long i = 0; i < n; i++) {
                if (!c && i + 1 < n && !cz(Tc[i + 1 + i * n])) {
                    double wi = sqrt(fabs(CR(Tc[i + (i + 1) * n]))) * sqrt(fabs(CR(Tc[i + 1 + i * n])));
                    wv[i] = CM(CR(Tc[i + i * n]), wi); wv[i + 1] = CM(CR(Tc[i + 1 + (i + 1) * n]), -wi); i++;
                } else wv[i] = Tc[i + i * n];
            }
            st_w(k, a[8], c ? 0 : a[9], wv, n);
            free(wv);
        }
    }
    if (job != 'N') {
        double s = 1, sp = nrm_full(1, n, n, Tc, n);
        if (m > 0 && m < n) {
            long n2 = n - m;
            cd *T11 = zal(m * m), *T22 = zal(n2 * n2), *R = zal(m * n2);
            if (T11 && T22 && R) {
                for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) T11[i + j * m] = Tc[i + j * n];
                for (long j = 0; j < n2; j++) for (long i = 0; i < n2; i++) T22[i + j * n2] = Tc[m + i + (m + j) * n];
                for (long j = 0; j < n2; j++) for (long i = 0; i < m; i++) R[i + j * m] = Tc[i + (m + j) * n];
                if (job == 'E' || job == 'B') {
                    syl_blk(0, 0, -1, m, n2, T11, T22, R, !c, MAX(epsk(k) * sp, sfmk(k)));
                    double rn = nrm_full(3, m, n2, R, m);
                    s = 1 / sqrt(1 + rn * rn);
                }
                if (job == 'V' || job == 'B') sp = sep_est(k, m, n2, T11, m, T22, n2);
            }
            free(T11); free(T22); free(R);
        }
        if (job == 'E' || job == 'B') srl(k, a[11 + o], 0, s);
        if (job == 'V' || job == 'B') srl(k, a[12 + o], 0, sp);
    }
fim:
    free(selv); free(Tc); free(Qc);
}
/* xTRSNA real (job, howmny, select, n, t, ldt, vl, ldvl, vr, ldvr, s, sep, mm, m, work, ldwork, iwork, info);
 * complexo (..., work, ldwork, rwork, info). S(j) = |y^H x| / (|x| |y|); SEP(j) exato (menor valor singular de
 * T22 - l I depois de levar o autovalor ao alto). */
static void g_trsna(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 17 : 17);
    int job = CH(0), hw = CH(1);
    long n = NI(3), ldt = NI(5), ldvl = NI(7), ldvr = NI(9), mm = NI(12);
    CK(job != 'E' && job != 'V' && job != 'B', "TRSNA", 1); CK(hw != 'A' && hw != 'S', "TRSNA", 2); CK(n < 0, "TRSNA", 4);
    CK(ldt < MAX(1, n), "TRSNA", 6);
    if (n == 0) { is(VI(13), 0, 0); return; }
    cd *T = ldm(k, a[4], ldt, n, n);
    long *st = lal(n + 1);
    if (!T || !st) { free(T); free(st); return; }
    long nb = qt_blocks(n, T, n, !c, st), m = 0;
    for (long b = 0; b < nb; b++) {
        long b0 = st[b], p = st[b + 1] - b0;
        if (hw == 'A' || ig(VI(2), b0) || (p == 2 && ig(VI(2), b0 + 1))) m += p;
    }
    is(VI(13), 0, m);
    if (mm < m) { free(T); free(st); XE("TRSNA", 13); }
    long col = 0;
    for (long b = 0; b < nb; b++) {
        long b0 = st[b], p = st[b + 1] - b0;
        if (!(hw == 'A' || ig(VI(2), b0) || (p == 2 && ig(VI(2), b0 + 1)))) continue;
        if (job == 'E' || job == 'B') {
            cd yx = 0;
            double xn = 0, yn = 0;
            for (long i = 0; i < n; i++) {
                cd x = p == 1 ? gel(k, a[8], i + col * ldvr) : CM(grl(k, a[8], i + col * ldvr), grl(k, a[8], i + (col + 1) * ldvr));
                cd y = p == 1 ? gel(k, a[6], i + col * ldvl) : CM(grl(k, a[6], i + col * ldvl), grl(k, a[6], i + (col + 1) * ldvl));
                yx += cmul(ccj(y), x); xn += CR(x) * CR(x) + CI(x) * CI(x); yn += CR(y) * CR(y) + CI(y) * CI(y);
            }
            double s = (xn > 0 && yn > 0) ? cab(yx) / sqrt(xn) / sqrt(yn) : 0;
            for (long q = 0; q < p; q++) srl(k, a[10], col + q, s);
        }
        if (job == 'V' || job == 'B') {
            double sp = trsna_sep(k, n, T, b0, p);
            for (long q = 0; q < p; q++) srl(k, a[11], col + q, sp);
        }
        col += p;
    }
    free(T); free(st);
}

/* ---------------------------------------------------------------- iteração inversa (xLAEIN, xHSEIN) */
/* resolve (H - l I) x = b algumas vezes (H n x n cheia, cd), x normalizado com maior |re| + |im| = 1; esq:
 * (H - l I)^H y = b. Devolve 1 se não convergiu (crescimento pequeno em 3 tentativas). */
static int inv_iter(long n, const cd *H, long ldh, cd lam, int left, cd *x, int noinit, double eps3) {
    cd *M = zal(n * n), *b = zal(n);
    long *p = lal(n);
    int fail = 1;
    if (!M || !b || !p) goto fim;
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) {
        cd v = left ? ccj(H[j + i * ldh]) : H[i + j * ldh];
        M[i + j * n] = v - (i == j ? (left ? ccj(lam) : lam) : 0);
    }
    for (long it = 0; it < 2 && lin_getrf(n, n, M, n, p); it++) {
        for (long i = 0; i < n; i++) if (cab(M[i + i * n]) < eps3) M[i + i * n] = eps3;
    }
    for (long i = 0; i < n; i++) if (cab(M[i + i * n]) < eps3) M[i + i * n] = eps3;
    if (!noinit) for (long i = 0; i < n; i++) x[i] = 1;
    for (int its = 0; its < 3; its++) {
        double xn = 0;
        for (long i = 0; i < n; i++) xn += cab1(x[i]);
        for (long i = 0; i < n; i++) b[i] = xn > 0 ? csc(eps3 / xn * n, x[i]) : eps3;
        lin_getrs(0, n, 1, M, n, p, b, n);
        double gr = 0;
        for (long i = 0; i < n; i++) gr += cab1(b[i]);
        for (long i = 0; i < n; i++) x[i] = b[i];
        if (gr >= 0.1 / sqrt((double)n) * n * eps3 / eps3) { fail = 0; break; }
        fail = 0;   /* aceita: o vetor ainda é a melhor aproximação */
    }
    ev_norm(x, n);
fim:
    free(M); free(b); free(p);
    return fail;
}
/* xLAEIN real (rightv, noinit, n, h, ldh, wr, wi, vr, vi, b, ldb, work, eps3, smlnum, bignum, info); complexo
 * (rightv, noinit, n, h, ldh, w, v, b, ldb, rwork, eps3, smlnum, info) */
static void g_laein(int k, int w, void **a) {
    int c = KCPLX(k);
    int rv = ig(VI(0), 0) != 0, ni = ig(VI(1), 0) != 0;
    long n = NI(2), ldh = NI(4);
    double eps3 = c ? NR(10) : NR(12);
    iv info = VI(c ? 12 : 15);
    is(info, 0, 0);
    if (n <= 0) return;
    cd *H = ldm(k, a[3], ldh, n, n), *x = zal(n), lam = c ? NC(5) : CM(NR(5), NR(6));
    if (H && x) {
        if (ni) for (long i = 0; i < n; i++) x[i] = c ? gel(k, a[6], i) : CM(grl(k, a[7], i), CI(lam) != 0 ? grl(k, a[8], i) : 0);
        int r = inv_iter(n, H, n, lam, !rv, x, ni, eps3 > 0 ? eps3 : epsk(k));
        is(info, 0, r);
        for (long i = 0; i < n; i++) {
            if (c) sel(k, a[6], i, x[i]);
            else { srl(k, a[7], i, CR(x[i])); if (CI(lam) != 0) srl(k, a[8], i, CI(x[i])); }
        }
    }
    free(H); free(x);
}
/* xHSEIN real (side, eigsrc, initv, select, n, h, ldh, wr, wi, vl, ldvl, vr, ldvr, mm, m, work, ifaill, ifailr,
 * info); complexo (side, eigsrc, initv, select, n, h, ldh, w, vl, ldvl, vr, ldvr, mm, m, work, rwork, ifaill,
 * ifailr, info). Cada vetor sai do bloco de Hessenberg não reduzido que contém o autovalor (eigsrc = 'Q') ou da
 * matriz toda. */
static void g_hsein(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? -1 : 0;
    INF(18);
    int sd = CH(0), es = CH(1), iv_ = CH(2);
    long n = NI(4), ldh = NI(6), ldvl = NI(10 + o), ldvr = NI(12 + o), mm = NI(13 + o);
    CK(sd != 'R' && sd != 'L' && sd != 'B', "HSEIN", 1); CK(es != 'Q' && es != 'N', "HSEIN", 2); CK(iv_ != 'N' && iv_ != 'U', "HSEIN", 3);
    CK(n < 0, "HSEIN", 5); CK(ldh < MAX(1, n), "HSEIN", 7);
    iv sv = VI(3), fl = VI(16), fr = VI(17);
    cd *Hc = ldm(k, a[5], ldh, n, n), *wv = ld_w(k, a[7], c ? 0 : a[8], n), *x = zal(n);
    if (!Hc || !wv || !x) { free(Hc); free(wv); free(x); return; }
    long m = 0;
    for (long j = 0; j < n; j++) {
        int pair = !c && CI(wv[j]) != 0 && j + 1 < n;
        int on = ig(sv, j) != 0 || (pair && ig(sv, j + 1) != 0);
        if (pair) { if (!c) { is(sv, j, on); is(sv, j + 1, 0); } }
        if (on) m += pair ? 2 : 1;
        if (pair) j++;
    }
    is(VI(14 + o), 0, m);
    if (mm < m) { free(Hc); free(wv); free(x); XE("HSEIN", 14 + o); }
    double hn = nrm_full(0, n, n, Hc, n), eps3 = MAX(hn, 1e-300) * epsk(k);
    long col = 0, nfail = 0;
    for (long j = 0; j < n; j++) {
        int pair = !c && CI(wv[j]) != 0 && j + 1 < n;
        if (!ig(sv, j)) { if (pair) j++; continue; }
        /* bloco não reduzido [kl, kr] que contém j */
        long kl = 0, kr = n - 1;
        if (es == 'Q') {
            for (kl = j; kl > 0; kl--) if (cz(Hc[kl + (kl - 1) * n])) break;
            for (kr = j + (pair ? 1 : 0); kr < n - 1; kr++) if (cz(Hc[kr + 1 + kr * n])) break;
        }
        cd lam = wv[j];
        for (int side = 0; side < 2; side++) {
            if (side == 0 && sd == 'L') continue;
            if (side == 1 && sd == 'R') continue;
            void *pv = side == 0 ? a[11 + o] : a[9 + o];
            long ldv = side == 0 ? ldvr : ldvl, lo = side == 0 ? 0 : kl, hi = side == 0 ? kr : n - 1, nn = hi - lo + 1;
            for (long i = 0; i < n; i++) x[i] = 0;
            int ni = iv_ == 'U';
            if (ni) for (long i = 0; i < nn; i++) x[i] = pair ? CM(grl(k, pv, lo + i + col * ldv), grl(k, pv, lo + i + (col + 1) * ldv)) : gel(k, pv, lo + i + col * ldv);
            int r = inv_iter(nn, &Hc[lo + lo * n], n, lam, side == 1, x, ni, eps3);
            iv f = side == 0 ? fr : fl;
            if (r) { nfail++; is(f, col, j + 1); if (pair) is(f, col + 1, j + 1); }
            else { is(f, col, 0); if (pair) is(f, col + 1, 0); }
            for (long i = 0; i < n; i++) {
                cd v = (i >= lo && i <= hi) ? x[i - lo] : 0;
                if (pair) { sel(k, pv, i + col * ldv, CR(v)); sel(k, pv, i + (col + 1) * ldv, CI(v)); }
                else sel(k, pv, i + col * ldv, c ? v : CM(CR(v), 0));
            }
        }
        col += pair ? 2 : 1;
        if (pair) j++;
    }
    is(info, 0, nfail);
    free(Hc); free(wv); free(x);
}

/* ---------------------------------------------------------------- drivers: xGEES, xGEESX, xGEEVX */
/* forma de Schur de A (cd n x n): balanceamento (job 'N', 'P', 'S', 'B'), Hessenberg, Q, QR. Saem T (em A),
 * Z (n x n, ou nulo), wv, ilo, ihi, scale; devolve info do QR */
static long schur_full(int k, int bal, int wantz, long n, cd *A, cd *Z, cd *wv, long *pilo, long *pihi, double *scale) {
    long ilo = 1, ihi = n;
    eig_gebal(bal, n, A, n, &ilo, &ihi, scale, KFLT(k));
    cd *tau = zal(n);
    if (!tau) return n;
    eig_gehd2(n, ilo - 1, ihi - 1, A, n, tau);
    if (wantz) {
        rseq s;
        for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Z[i + j * n] = i == j;
        if (ihi > ilo && rs_hr(&s, n, ilo - 1, ihi - 1, A, n, tau)) { rs_apply(&s, 1, 0, n, n, Z, n); rs_free(&s); }
    }
    for (long j = 0; j < n; j++) for (long i = j + 2; i < n; i++) A[i + j * n] = 0;
    free(tau);
    for (long i = 0; i < ilo - 1; i++) wv[i] = A[i + i * n];
    for (long i = ihi; i < n; i++) wv[i] = A[i + i * n];
    long r = hqr_any(k, 1, wantz, n, ilo, ihi, A, Z, wv, ilo, ihi);
    for (long j = 0; j < n; j++) for (long i = j + 2; i < n; i++) A[i + j * n] = 0;
    *pilo = ilo; *pihi = ihi;
    return r;
}
/* chama SELECT do usuário com os autovalores no tipo dele; real: (wr, wi), complexo: (w); retorno lógico da largura */
static int call_sel(int k, int w, void *fn, cd v) {
    if (!fn) return 0;
    if (KCPLX(k)) {
        if (KFLT(k)) { float x[2] = {(float)CR(v), (float)CI(v)}; return w == 4 ? ((int (*)(void *))fn)(x) != 0 : ((long (*)(void *))fn)(x) != 0; }
        double x[2] = {CR(v), CI(v)};
        return w == 4 ? ((int (*)(void *))fn)(x) != 0 : ((long (*)(void *))fn)(x) != 0;
    }
    if (KFLT(k)) { float r = (float)CR(v), i = (float)CI(v); return w == 4 ? ((int (*)(void *, void *))fn)(&r, &i) != 0 : ((long (*)(void *, void *))fn)(&r, &i) != 0; }
    double r = CR(v), i = CI(v);
    return w == 4 ? ((int (*)(void *, void *))fn)(&r, &i) != 0 : ((long (*)(void *, void *))fn)(&r, &i) != 0;
}
static void wv_of_T(int c, long n, const cd *T, cd *wv) {
    for (long i = 0; i < n; i++) {
        if (!c && i + 1 < n && !cz(T[i + 1 + i * n])) {
            double wi = sqrt(fabs(CR(T[i + (i + 1) * n]))) * sqrt(fabs(CR(T[i + 1 + i * n])));
            wv[i] = CM(CR(T[i + i * n]), wi); wv[i + 1] = CM(CR(T[i + 1 + (i + 1) * n]), -wi); i++;
        } else wv[i] = T[i + i * n];
    }
}
/* xGEES / xGEESX no geral; sense: 'N' (xGEES), 'E', 'V', 'B'. Índices dos argumentos por tipo e driver em ix:
 * jobvs, sort, select, n, a, lda, sdim, wr|w, wi, vs, ldvs, rconde, rcondv, bwork, info */
static void gees_core(int k, int w, void **a, const int *ix, int sense) {
    int c = KCPLX(k);
    iv info = VI(ix[14]);
    is(info, 0, 0);
    const char *nm = ix[11] >= 0 ? "GEESX" : "GEES";
    int jv = CH(ix[0]), so = CH(ix[1]);
    long n = NI(ix[3]), lda = NI(ix[5]), ldvs = NI(ix[10]);
    CK(jv != 'N' && jv != 'V', nm, 1); CK(so != 'N' && so != 'S', nm, 2);
    if (ix[11] >= 0) CK(sense != 'N' && sense != 'E' && sense != 'V' && sense != 'B', nm, 4);
    CK(n < 0, nm, ix[3] + 1); CK(lda < MAX(1, n), nm, ix[5] + 1); CK(ldvs < 1 || (jv == 'V' && ldvs < n), nm, ix[10] + 1);
    is(VI(ix[6]), 0, 0);
    if (n == 0) return;
    cd *A = ldm(k, a[ix[4]], lda, n, n), *Z = zal(n * n), *wv = zal(n);
    double *sc = ral(n);
    if (!A || !Z || !wv || !sc) goto fim;
    long ilo, ihi;
    long r = schur_full(k, 'P', 1, n, A, Z, wv, &ilo, &ihi, sc);
    if (r) { is(info, 0, r); st_w(k, a[ix[7]], c ? 0 : a[ix[8]], wv, n); goto fim; }
    /* volta o balanceamento (só permutação) em Z: Z = P Z */
    eig_gebak('P', 1, n, ilo, ihi, sc, n, Z, n);
    long sdim = 0;
    if (so == 'S') {
        int *selv = calloc((size_t)n, sizeof(int));
        if (!selv) goto fim;
        for (long i = 0; i < n; i++) selv[i] = call_sel(k, w, a[ix[2]], wv[i]);
        if (!c) for (long i = 0; i + 1 < n; i++) if (CI(wv[i]) != 0) { int s = selv[i] || selv[i + 1]; selv[i] = selv[i + 1] = s; i++; }
        long fail = 0;
        if (c) {
            long ks = 0;
            for (long kk = 0; kk < n; kk++) if (selv[kk]) { sdim++; if (kk != ks) z_trexc(1, n, A, n, Z, n, kk + 1, ks + 1); ks++; }
        } else {
            double *t = ral(n * n), *q = ral(n * n);
            if (t && q) {
                for (long i = 0; i < n * n; i++) { t[i] = CR(A[i]); q[i] = CR(Z[i]); }
                sdim = reorder_real(n, t, q, 1, selv, &fail);
                for (long i = 0; i < n * n; i++) { A[i] = t[i]; Z[i] = q[i]; }
            }
            free(t); free(q);
        }
        wv_of_T(c, n, A, wv);
        /* conferência da referência: os sdim primeiros ainda satisfazem SELECT */
        long cnt = 0;
        for (long i = 0; i < n; i++) { int s = call_sel(k, w, a[ix[2]], wv[i]); if (ix[13] >= 0) is(VI(ix[13]), i, s); if (i < sdim && s) cnt++; }
        if (!c) { cnt = 0; for (long i = 0; i < sdim; i++) if (call_sel(k, w, a[ix[2]], wv[i]) || (CI(wv[i]) != 0)) cnt++; }
        if (fail) is(info, 0, n + 1);
        else if (cnt < sdim && c) is(info, 0, n + 2);
        free(selv);
        /* condição do grupo (xGEESX) */
        if (ix[11] >= 0 && sense != 'N') {
            double s = 1, sp = nrm_full(1, n, n, A, n);
            if (sdim > 0 && sdim < n) {
                long n2 = n - sdim;
                cd *T11 = zal(sdim * sdim), *T22 = zal(n2 * n2), *R = zal(sdim * n2);
                if (T11 && T22 && R) {
                    for (long j = 0; j < sdim; j++) for (long i = 0; i < sdim; i++) T11[i + j * sdim] = A[i + j * n];
                    for (long j = 0; j < n2; j++) for (long i = 0; i < n2; i++) T22[i + j * n2] = A[sdim + i + (sdim + j) * n];
                    for (long j = 0; j < n2; j++) for (long i = 0; i < sdim; i++) R[i + j * sdim] = A[i + (sdim + j) * n];
                    if (sense == 'E' || sense == 'B') {
                        syl_blk(0, 0, -1, sdim, n2, T11, T22, R, !c, MAX(epsk(k) * sp, sfmk(k)));
                        double rn = nrm_full(3, sdim, n2, R, sdim);
                        s = 1 / sqrt(1 + rn * rn);
                    }
                    if (sense == 'V' || sense == 'B') sp = sep_est(k, sdim, n2, T11, sdim, T22, n2);
                }
                free(T11); free(T22); free(R);
            }
            if (sense == 'E' || sense == 'B') srl(k, a[ix[11]], 0, s);
            if (sense == 'V' || sense == 'B') srl(k, a[ix[12]], 0, sp);
        }
    }
    is(VI(ix[6]), 0, sdim);
    stm(k, a[ix[4]], lda, A, n, n);
    if (jv == 'V') stm(k, a[ix[9]], ldvs, Z, n, n);
    st_w(k, a[ix[7]], c ? 0 : a[ix[8]], wv, n);
fim:
    free(A); free(Z); free(wv); free(sc);
}
static void g_gees(int k, int w, void **a) {
    static const int R[15] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, -1, -1, 13, 14}, C[15] = {0, 1, 2, 3, 4, 5, 6, 7, -1, 8, 9, -1, -1, 13, 14};
    const int *ix = KCPLX(k) ? C : R;
    long lw = NI(KCPLX(k) ? 11 : 12);
    if (la_qry(k, a[KCPLX(k) ? 10 : 11], lw, MAX(1, (KCPLX(k) ? 2 : 3) * NI(3)) + NI(3) * 32)) { is(VI(14), 0, 0); return; }
    gees_core(k, w, a, ix, 'N');
}
static void g_geesx(int k, int w, void **a) {
    static const int R[15] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 18, 19}, C[15] = {0, 1, 2, 4, 5, 6, 7, 8, -1, 9, 10, 11, 12, 16, 17};
    int c = KCPLX(k);
    const int *ix = c ? C : R;
    long n = NI(4), lw = NI(c ? 14 : 15);
    if (lw == -1 || (!c && NI(17) == -1)) {
        wq(k, a[c ? 13 : 14], MAX(1, (c ? 2 : 3) * n) + n * n / 2 + n * 32);
        if (!c) is(VI(16), 0, MAX(1, n * n / 4));
        is(VI(c ? 17 : 19), 0, 0);
        return;
    }
    gees_core(k, w, a, ix, CH(3));
}
/* xGEEVX real (balanc, jobvl, jobvr, sense, n, a, lda, wr, wi, vl, ldvl, vr, ldvr, ilo, ihi, scale, abnrm, rconde,
 * rcondv, work, lwork, iwork, info); complexo (..., a, lda, w, vl, ldvl, vr, ldvr, ilo, ihi, scale, abnrm, rconde,
 * rcondv, work, lwork, rwork, info). Vetores com norma 2 igual a 1 e a maior componente real, como xGEEV. */
static void g_geevx(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? -1 : 0;
    INF(22 + o);
    int bal = CH(0), jl = CH(1), jr = CH(2), sen = CH(3);
    long n = NI(4), lda = NI(6), ldvl = NI(10 + o), ldvr = NI(12 + o), lw = NI(20 + o);
    CK(bal != 'N' && bal != 'P' && bal != 'S' && bal != 'B', "GEEVX", 1); CK(jl != 'N' && jl != 'V', "GEEVX", 2);
    CK(jr != 'N' && jr != 'V', "GEEVX", 3); CK(sen != 'N' && sen != 'E' && sen != 'V' && sen != 'B', "GEEVX", 4);
    CK((sen == 'E' || sen == 'B') && !(jl == 'V' && jr == 'V'), "GEEVX", 4);
    CK(n < 0, "GEEVX", 5); CK(lda < MAX(1, n), "GEEVX", 7);
    CK(ldvl < 1 || (jl == 'V' && ldvl < n), "GEEVX", 11 + o); CK(ldvr < 1 || (jr == 'V' && ldvr < n), "GEEVX", 13 + o);
    if (la_qry(k, a[19 + o], lw, MAX(1, n * (n + 6)) + n * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[5], lda, n, n), *Z = zal(n * n), *wv = zal(n), *T = 0;
    double *sc = ral(n);
    if (!A || !Z || !wv || !sc) goto fim;
    long ilo, ihi;
    int wantv = jl == 'V' || jr == 'V' || sen != 'N';
    long r = 0;
    {
        /* balanceamento separado para devolver abnrm da matriz balanceada */
        eig_gebal(bal, n, A, n, &ilo, &ihi, sc, KFLT(k));
        srl(k, a[16 + o], 0, nrm_full(1, n, n, A, n));
        cd *tau = zal(n);
        if (!tau) goto fim;
        eig_gehd2(n, ilo - 1, ihi - 1, A, n, tau);
        for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) Z[i + j * n] = i == j;
        rseq s;
        if (wantv && ihi > ilo && rs_hr(&s, n, ilo - 1, ihi - 1, A, n, tau)) { rs_apply(&s, 1, 0, n, n, Z, n); rs_free(&s); }
        free(tau);
        for (long j = 0; j < n; j++) for (long i = j + 2; i < n; i++) A[i + j * n] = 0;
        for (long i = 0; i < ilo - 1; i++) wv[i] = A[i + i * n];
        for (long i = ihi; i < n; i++) wv[i] = A[i + i * n];
        r = hqr_any(k, 1, wantv, n, ilo, ihi, A, Z, wv, ilo, ihi);
        for (long j = 0; j < n; j++) for (long i = j + 2; i < n; i++) A[i + j * n] = 0;
    }
    is(VI(13 + o), 0, ilo); is(VI(14 + o), 0, ihi);
    str_(k, a[15 + o], sc, n);
    st_w(k, a[7], c ? 0 : a[8], wv, n);
    if (r) { is(info, 0, r); goto fim; }
    /* autovetores da forma de Schur, de volta pela Z e pelo balanceamento */
    T = zal(n * n);
    cd *VL = zal(n * n), *VR = zal(n * n), *x = zal(n);
    long *st = lal(n + 1);
    if (T && VL && VR && x && st) {
        memcpy(T, A, sizeof(cd) * (size_t)(n * n));
        long nb = qt_blocks(n, T, n, !c, st);
        double smin = MAX(epsk(k) * nrm_full(1, n, n, T, n) * 1e-3, sfmk(k) * n / epsk(k));
        for (long b = 0; b < nb; b++) {
            long b0 = st[b], p = st[b + 1] - b0;
            for (int side = 0; side < 2; side++) {
                cd *V = side ? VL : VR;
                if (side) sv_left(n, T, st, nb, b, !c, x, smin); else sv_right(n, T, st, nb, b, !c, x, smin);
                cd *y = &V[b0 * n];
                for (long i = 0; i < n; i++) { cd s2 = 0; for (long l = 0; l < n; l++) s2 += cmul(Z[i + l * n], x[l]); y[i] = s2; }
                if (p == 2) for (long i = 0; i < n; i++) V[i + (b0 + 1) * n] = 0;
            }
        }
        /* xTRSNA antes de desfazer o balanceamento (condição da matriz balanceada, como a referência) */
        if (sen != 'N') {
            for (long b = 0; b < nb; b++) {
                long b0 = st[b], p = st[b + 1] - b0;
                if (sen == 'E' || sen == 'B') {
                    cd yx = 0; double xn = 0, yn = 0;
                    for (long i = 0; i < n; i++) { cd xv = VR[i + b0 * n], yv = VL[i + b0 * n]; yx += cmul(ccj(yv), xv); xn += cab(xv) * cab(xv); yn += cab(yv) * cab(yv); }
                    double s = (xn > 0 && yn > 0) ? cab(yx) / sqrt(xn) / sqrt(yn) : 0;
                    for (long q = 0; q < p; q++) srl(k, a[17 + o], b0 + q, s);
                }
                if (sen == 'V' || sen == 'B') {
                    double sp = trsna_sep(k, n, T, b0, p);
                    for (long q = 0; q < p; q++) srl(k, a[18 + o], b0 + q, sp);
                }
            }
        }
        for (int side = 0; side < 2; side++) {
            int want = side ? jl == 'V' : jr == 'V';
            if (!want) continue;
            cd *V = side ? VL : VR;
            void *pv = side ? a[9 + o] : a[11 + o];
            long ldv = side ? ldvl : ldvr;
            /* xGEBAK: direita multiplica pela escala, esquerda divide */
            for (long b = 0; b < nb; b++) {
                long b0 = st[b], p = st[b + 1] - b0;
                cd *y = &V[b0 * n];
                eig_gebak(bal, side == 0, n, ilo, ihi, sc, 1, y, n);
                double nn = 0, big = -1; long bi = 0;
                for (long i = 0; i < n; i++) { double q = CR(y[i]) * CR(y[i]) + CI(y[i]) * CI(y[i]); nn += q; if (q > big) { big = q; bi = i; } }
                nn = sqrt(nn);
                cd ph = cab(y[bi]) > 0 ? csc(1 / cab(y[bi]), ccj(y[bi])) : 1;
                for (long i = 0; i < n; i++) y[i] = nn > 0 ? csc(1 / nn, cmul(y[i], ph)) : y[i];
                y[bi] = CM(CR(y[bi]), 0);
                if (p == 1) for (long i = 0; i < n; i++) sel(k, pv, i + b0 * ldv, c ? y[i] : CM(CR(y[i]), 0));
                else for (long i = 0; i < n; i++) { sel(k, pv, i + b0 * ldv, CR(y[i])); sel(k, pv, i + (b0 + 1) * ldv, CI(y[i])); }
            }
        }
    }
    free(VL); free(VR); free(x); free(st);
fim:
    free(A); free(Z); free(wv); free(sc); free(T);
}
