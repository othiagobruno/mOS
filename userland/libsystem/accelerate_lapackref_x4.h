/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 4, parte 4: auxiliares de tridiagonal e rotações.
 *
 * xDISNA, xLAGTM, xLAGTF/xLAGTS, xGTTS2, xPTTS2, xLANEG, xLAMRG, xLACRT, xLAR2V, xLARGV, xLARTV,
 * xLARMM, xLAPLL, xSYSWAPR/xHESWAPR, xLA_WWADDW, xLARTGP, xLARTGS, xLASDT.
 *
 * Seguem a referência passo a passo. Contas em double; xLANEG e xLA_WWADDW (que dependem do
 * arredondamento do tipo) refazem cada operação em float para s/c.
 */

/* 2^e sem libm */
static double x4_p2(int e) { double r = 1; for (; e > 0; e--) r *= 2; for (; e < 0; e++) r *= 0.5; return r; }
static double x4_fr(int flt, double x) { return flt ? (double)(float)x : x; }
static double x4_ovf(int k) { return KFLT(k) ? 3.4028234663852886e38 : 1.7976931348623157e308; }

/* (job, m, n, d, sep, info) */
static void g_disna(int k, int w, void **a) {
    INF(5);
    int job = CH(0), eig = job == 'E', left = job == 'L', right = job == 'R', sing = left || right;
    long m = NI(1), n = NI(2), kk = eig ? m : MIN(m, n);
    CK(!eig && !sing, "DISNA", 1);
    CK(m < 0, "DISNA", 2);
    CK(kk < 0, "DISNA", 3);
    double *d = ldr(k, a[3], kk > 0 ? kk : 1);
    if (!d) return;
    int incr = 1, decr = 1;
    for (long i = 0; i < kk - 1; i++) { if (incr) incr = d[i] <= d[i + 1]; if (decr) decr = d[i] >= d[i + 1]; }
    if (sing && kk > 0) { if (incr) incr = 0 <= d[0]; if (decr) decr = d[kk - 1] >= 0; }
    if (!(incr || decr)) { free(d); XE("DISNA", 4); }
    if (kk == 0) { free(d); return; }
    double *s = ral(kk);
    if (!s) { free(d); return; }
    if (kk == 1) s[0] = x4_ovf(k);
    else {
        double og = fabs(d[1] - d[0]);
        s[0] = og;
        for (long i = 1; i < kk - 1; i++) { double ng = fabs(d[i + 1] - d[i]); s[i] = MIN(og, ng); og = ng; }
        s[kk - 1] = og;
    }
    if (sing && ((left && m > n) || (right && m < n))) {
        if (incr) s[0] = MIN(s[0], d[0]);
        if (decr) s[kk - 1] = MIN(s[kk - 1], d[kk - 1]);
    }
    double eps = epsk(k), an = MAX(fabs(d[0]), fabs(d[kk - 1])), th = an == 0 ? eps : MAX(eps * an, sfmk(k));
    for (long i = 0; i < kk; i++) s[i] = MAX(s[i], th);
    str_(k, a[4], s, kk);
    free(d); free(s);
}

/* (trans, n, nrhs, alpha, dl, d, du, x, ldx, beta, b, ldb): alpha, beta reais em {-1, 0, 1} */
static void g_lagtm(int k, int w, void **a) {
    int tr = CH(0), cj = tr == 'C' && KCPLX(k), tt = tr != 'N';
    long n = NI(1), nr = NI(2), ldx = NI(8), ldb = NI(11);
    double al = grl(k, a[3], 0), be = grl(k, a[9], 0);
    if (n == 0) return;
    cd *dl = ldv(k, a[4], MAX(1, n - 1)), *d = ldv(k, a[5], n), *du = ldv(k, a[6], MAX(1, n - 1));
    cd *X = ldm(k, a[7], ldx, n, nr), *B = ldm(k, a[10], ldb, n, nr);
    if (dl && d && du && X && B) {
        if (be != 1) for (long j = 0; j < nr; j++) for (long i = 0; i < n; i++) B[i + j * n] = be == 0 ? 0 : (be == -1 ? -B[i + j * n] : B[i + j * n]);
        if (cj) { for (long i = 0; i < n; i++) d[i] = ccj(d[i]); for (long i = 0; i < n - 1; i++) { dl[i] = ccj(dl[i]); du[i] = ccj(du[i]); } }
        /* op(A): sub = dl (N) ou du (T/C) na posição (i, i-1); sup = du (N) ou dl (T/C) em (i, i+1) */
        cd *lo = tt ? du : dl, *up = tt ? dl : du;
        if (al == 1 || al == -1) {
            for (long j = 0; j < nr; j++) {
                cd *x = &X[j * n], *b = &B[j * n];
                if (n == 1) { b[0] = al == 1 ? b[0] + cmul(d[0], x[0]) : b[0] - cmul(d[0], x[0]); continue; }
                for (long i = 0; i < n; i++) {
                    cd s = b[i];
                    if (al == 1) {
                        if (i > 0) s = s + cmul(lo[i - 1], x[i - 1]);
                        s = s + cmul(d[i], x[i]);
                        if (i < n - 1) s = s + cmul(up[i], x[i + 1]);
                    } else {
                        if (i > 0) s = s - cmul(lo[i - 1], x[i - 1]);
                        s = s - cmul(d[i], x[i]);
                        if (i < n - 1) s = s - cmul(up[i], x[i + 1]);
                    }
                    b[i] = s;
                }
            }
        }
        stm(k, a[10], ldb, B, n, nr);
    }
    free(dl); free(d); free(du); free(X); free(B);
}

/* xLAGTF (real): (n, a, lambda, b, c, tol, d, in, info) */
static void g_lagtf(int k, int w, void **a) {
    INF(8);
    long n = NI(0);
    CK(n < 0, "LAGTF", 1);
    if (n == 0) return;
    double lam = NR(2), tol = NR(5), *A = ldr(k, a[1], n), *B = ldr(k, a[3], n), *C = ldr(k, a[4], n), *D = ldr(k, a[6], n);
    long *in = lal(n);
    if (A && B && C && D && in) {
        A[0] -= lam;
        in[n - 1] = 0;
        if (n == 1) { if (A[0] == 0) in[0] = 1; }
        else {
            double tl = MAX(tol, epsk(k)), s1 = fabs(A[0]) + fabs(B[0]);
            for (long j = 0; j < n - 1; j++) {
                A[j + 1] -= lam;
                double s2 = fabs(C[j]) + fabs(A[j + 1]), p1, p2;
                if (j < n - 2) s2 += fabs(B[j + 1]);
                p1 = A[j] == 0 ? 0 : fabs(A[j]) / s1;
                if (C[j] == 0) { in[j] = 0; p2 = 0; s1 = s2; if (j < n - 2) D[j] = 0; }
                else {
                    p2 = fabs(C[j]) / s2;
                    if (p2 <= p1) {
                        in[j] = 0; s1 = s2;
                        C[j] /= A[j];
                        A[j + 1] -= C[j] * B[j];
                        if (j < n - 2) D[j] = 0;
                    } else {
                        in[j] = 1;
                        double mu = A[j] / C[j];
                        A[j] = C[j];
                        double t = A[j + 1];
                        A[j + 1] = B[j] - mu * t;
                        if (j < n - 2) { D[j] = B[j + 1]; B[j + 1] = -mu * D[j]; }
                        B[j] = t;
                        C[j] = mu;
                    }
                }
                if (MAX(p1, p2) <= tl && in[n - 1] == 0) in[n - 1] = j + 1;
            }
            if (fabs(A[n - 1]) <= s1 * tl && in[n - 1] == 0) in[n - 1] = n;
        }
        str_(k, a[1], A, n); str_(k, a[3], B, n - 1); str_(k, a[4], C, n - 1);
        if (n > 2) str_(k, a[6], D, n - 2);
        stpiv(VI(7), in, n);
    }
    free(A); free(B); free(C); free(D); free(in);
}
/* divisão de xLAGTS com teste de estouro; pert != 0 perturba em vez de falhar */
static int x4_gtsdiv(double *temp, double ak, double pert, double sfmin, double big, double *y) {
    for (;;) {
        double absak = fabs(ak);
        if (absak < 1) {
            if (absak < sfmin) {
                if (absak == 0 || fabs(*temp) * sfmin > absak) { if (pert == 0) return 1; ak += pert; pert *= 2; continue; }
                *temp *= big; ak *= big;
            } else if (fabs(*temp) > absak * big) { if (pert == 0) return 1; ak += pert; pert *= 2; continue; }
        }
        *y = *temp / ak;
        return 0;
    }
}
/* xLAGTS (real): (job, n, a, b, c, d, in, y, tol, info) */
static void g_lagts(int k, int w, void **a) {
    INF(9);
    long job = NI(0), n = NI(1);
    CK((job < 0 ? -job : job) > 2 || job == 0, "LAGTS", 1);
    CK(n < 0, "LAGTS", 2);
    if (n == 0) return;
    double *A = ldr(k, a[2], n), *B = ldr(k, a[3], n), *C = ldr(k, a[4], n), *D = ldr(k, a[5], n), *Y = ldr(k, a[7], n);
    long *in = ldpiv(VI(6), n);
    double tol = NR(8), eps = epsk(k), sfmin = sfmk(k), big = 1 / sfmin;
    if (!A || !B || !C || !D || !Y || !in) goto fim;
    if (job < 0 && tol <= 0) {
        tol = fabs(A[0]);
        if (n > 1) tol = MAX(tol, MAX(fabs(A[1]), fabs(B[0])));
        for (long j = 2; j < n; j++) tol = MAX(tol, MAX(fabs(A[j]), MAX(fabs(B[j - 1]), fabs(D[j - 2]))));
        tol *= eps;
        if (tol == 0) tol = eps;
        srl(k, a[8], 0, tol);
    }
    if ((job < 0 ? -job : job) == 1) {
        for (long j = 1; j < n; j++) {
            if (in[j - 1] == 0) Y[j] -= C[j - 1] * Y[j - 1];
            else { double t = Y[j - 1]; Y[j - 1] = Y[j]; Y[j] = t - C[j - 1] * Y[j]; }
        }
        for (long j = n - 1; j >= 0; j--) {
            double t = j <= n - 3 ? Y[j] - B[j] * Y[j + 1] - D[j] * Y[j + 2] : j == n - 2 ? Y[j] - B[j] * Y[j + 1] : Y[j];
            if (x4_gtsdiv(&t, A[j], job == 1 ? 0 : __builtin_copysign(tol, A[j]), sfmin, big, &Y[j])) { is(info, 0, j + 1); goto grava; }
        }
    } else {
        for (long j = 0; j < n; j++) {
            double t = j >= 2 ? Y[j] - B[j - 1] * Y[j - 1] - D[j - 2] * Y[j - 2] : j == 1 ? Y[j] - B[j - 1] * Y[j - 1] : Y[j];
            if (x4_gtsdiv(&t, A[j], job == 2 ? 0 : __builtin_copysign(tol, A[j]), sfmin, big, &Y[j])) { is(info, 0, j + 1); goto grava; }
        }
        for (long j = n - 1; j >= 1; j--) {
            if (in[j - 1] == 0) Y[j - 1] -= C[j - 1] * Y[j];
            else { double t = Y[j - 1]; Y[j - 1] = Y[j]; Y[j] = t - C[j - 1] * Y[j]; }
        }
    }
grava:
    str_(k, a[7], Y, n);
fim:
    free(A); free(B); free(C); free(D); free(Y); free(in);
}

/* xGTTS2: (itrans, n, nrhs, dl, d, du, du2, ipiv, b, ldb); itrans 0 = N, 1 = T, 2 = C */
static void g_gtts2(int k, int w, void **a) {
    long it = NI(0), n = NI(1), nr = NI(2), ldb = NI(9);
    if (n == 0 || nr == 0) return;
    cd *dl = ldv(k, a[3], MAX(1, n - 1)), *d = ldv(k, a[4], n), *du = ldv(k, a[5], MAX(1, n - 1)), *du2 = ldv(k, a[6], MAX(1, n - 2));
    long *ip = ldpiv(VI(7), n);
    cd *B = ldm(k, a[8], ldb, n, nr);
    if (dl && d && du && du2 && ip && B) {
        if (it == 2 && KCPLX(k)) {
            for (long i = 0; i < n; i++) d[i] = ccj(d[i]);
            for (long i = 0; i < n - 1; i++) { dl[i] = ccj(dl[i]); du[i] = ccj(du[i]); }
            for (long i = 0; i < n - 2; i++) du2[i] = ccj(du2[i]);
        }
        for (long j = 0; j < nr; j++) {
            cd *b = &B[j * n];
            if (it == 0) {
                for (long i = 0; i < n - 1; i++) {
                    if (ip[i] == i + 1) b[i + 1] -= cmul(dl[i], b[i]);
                    else { cd t = b[i]; b[i] = b[i + 1]; b[i + 1] = t - cmul(dl[i], b[i]); }
                }
                b[n - 1] = cdv(b[n - 1], d[n - 1]);
                if (n > 1) b[n - 2] = cdv(b[n - 2] - cmul(du[n - 2], b[n - 1]), d[n - 2]);
                for (long i = n - 3; i >= 0; i--) b[i] = cdv(b[i] - cmul(du[i], b[i + 1]) - cmul(du2[i], b[i + 2]), d[i]);
            } else {
                b[0] = cdv(b[0], d[0]);
                if (n > 1) b[1] = cdv(b[1] - cmul(du[0], b[0]), d[1]);
                for (long i = 2; i < n; i++) b[i] = cdv(b[i] - cmul(du[i - 1], b[i - 1]) - cmul(du2[i - 2], b[i - 2]), d[i]);
                for (long i = n - 2; i >= 0; i--) {
                    if (ip[i] == i + 1) b[i] -= cmul(dl[i], b[i + 1]);
                    else { cd t = b[i + 1]; b[i + 1] = b[i] - cmul(dl[i], t); b[i] = t; }
                }
            }
        }
        stm(k, a[8], ldb, B, n, nr);
    }
    free(dl); free(d); free(du); free(du2); free(ip); free(B);
}
/* xPTTS2: real (n, nrhs, d, e, b, ldb); complexo (iuplo, n, nrhs, d, e, b, ldb), iuplo 1 = U^H D U */
static void g_ptts2(int k, int w, void **a) {
    int o = KCPLX(k) ? 1 : 0, up = o ? NI(0) == 1 : 0;
    long n = NI(o), nr = NI(o + 1), ldb = NI(o + 5);
    if (n <= 0) return;
    double *d = ldr(k, a[o + 2], n);
    cd *e = ldv(k, a[o + 3], MAX(1, n - 1)), *B = ldm(k, a[o + 4], ldb, n, nr);
    if (d && e && B) {
        for (long j = 0; j < nr; j++) {
            cd *b = &B[j * n];
            if (n == 1) { b[0] = csc(1 / d[0], b[0]); continue; }
            for (long i = 1; i < n; i++) b[i] -= cmul(b[i - 1], up ? ccj(e[i - 1]) : e[i - 1]);
            b[n - 1] = CM(CR(b[n - 1]) / d[n - 1], CI(b[n - 1]) / d[n - 1]);
            for (long i = n - 2; i >= 0; i--) b[i] = CM(CR(b[i]) / d[i], CI(b[i]) / d[i]) - cmul(b[i + 1], up ? e[i] : ccj(e[i]));
        }
        stm(k, a[o + 4], ldb, B, n, nr);
    }
    free(d); free(e); free(B);
}

/* xLANEG (real): (n, d, lld, sigma, pivmin, r) -> número de autovalores menores que sigma */
static long g_laneg(int k, int w, void **a) {
    long n = NI(0), r = NI(5), neg = 0;
    const long blk = 128;
    int f = KFLT(k);
    double sg = NR(3);
    if (n <= 0) return 0;
    double *d = ldr(k, a[1], n), *l = ldr(k, a[2], n);
    if (!d || !l) { free(d); free(l); return 0; }
    double t = -sg;
    for (long bj = 1; bj <= r - 1; bj += blk) {
        long n1 = 0, fim = MIN(bj + blk - 1, r - 1);
        double sv = t;
        for (long j = bj; j <= fim; j++) {
            double dp = x4_fr(f, d[j - 1] + t);
            if (dp < 0) n1++;
            double q = x4_fr(f, t / dp);
            t = x4_fr(f, x4_fr(f, q * l[j - 1]) - sg);
        }
        if (t != t) {
            n1 = 0; t = sv;
            for (long j = bj; j <= fim; j++) {
                double dp = x4_fr(f, d[j - 1] + t);
                if (dp < 0) n1++;
                double q = x4_fr(f, t / dp);
                if (q != q) q = 1;
                t = x4_fr(f, x4_fr(f, q * l[j - 1]) - sg);
            }
        }
        neg += n1;
    }
    double p = x4_fr(f, d[n - 1] - sg);
    for (long bj = n - 1; bj >= r; bj -= blk) {
        long n2 = 0, fim = MAX(bj - blk + 1, r);
        double sv = p;
        for (long j = bj; j >= fim; j--) {
            double dm = x4_fr(f, l[j - 1] + p);
            if (dm < 0) n2++;
            double q = x4_fr(f, p / dm);
            p = x4_fr(f, x4_fr(f, q * d[j - 1]) - sg);
        }
        if (p != p) {
            n2 = 0; p = sv;
            for (long j = bj; j >= fim; j--) {
                double dm = x4_fr(f, l[j - 1] + p);
                if (dm < 0) n2++;
                double q = x4_fr(f, p / dm);
                if (q != q) q = 1;
                p = x4_fr(f, x4_fr(f, q * d[j - 1]) - sg);
            }
        }
        neg += n2;
    }
    double gm = x4_fr(f, x4_fr(f, t + sg) + p);
    if (gm < 0) neg++;
    free(d); free(l);
    return neg;
}

/* xLAMRG (real): (n1, n2, a, dtrd1, dtrd2, index) */
static void g_lamrg(int k, int w, void **a) {
    long n1 = NI(0), n2 = NI(1), s1 = NI(3), s2 = NI(4), nt = n1 + n2;
    if (nt <= 0) return;
    double *A = ldr(k, a[2], nt);
    if (!A) return;
    iv ix = VI(5);
    long i1 = s1 > 0 ? 1 : n1, i2 = s2 > 0 ? 1 + n1 : n1 + n2, i = 0;
    while (n1 > 0 && n2 > 0) {
        if (A[i1 - 1] <= A[i2 - 1]) { is(ix, i++, i1); i1 += s1; n1--; }
        else { is(ix, i++, i2); i2 += s2; n2--; }
    }
    if (n1 == 0) for (; n2 > 0; n2--) { is(ix, i++, i2); i2 += s2; }
    else for (; n1 > 0; n1--) { is(ix, i++, i1); i1 += s1; }
    free(A);
}

/* xLACRT (complexo): (n, cx, incx, cy, incy, c, s) */
static void g_lacrt(int k, int w, void **a) {
    long n = NI(0), ix = NI(2), iy = NI(4);
    if (n <= 0) return;
    cd c = NC(5), s = NC(6), *x = x3_ldvs(k, a[1], n, ix), *y = x3_ldvs(k, a[3], n, iy);
    if (x && y) {
        for (long i = 0; i < n; i++) { cd t = cmul(c, x[i]) + cmul(s, y[i]); y[i] = cmul(c, y[i]) - cmul(s, x[i]); x[i] = t; }
        x3_stvs(k, a[1], x, n, ix); x3_stvs(k, a[3], y, n, iy);
    }
    free(x); free(y);
}
/* xLAR2V: (n, x, y, z, incx, c, s, incc) */
static void g_lar2v(int k, int w, void **a) {
    long n = NI(0), inx = NI(4), inc = NI(7);
    for (long i = 0, px = 0, pc = 0; i < n; i++, px += inx, pc += inc) {
        double ci = grl(k, a[5], pc);
        if (!KCPLX(k)) {
            double xi = grl(k, a[1], px), yi = grl(k, a[2], px), zi = grl(k, a[3], px), si = grl(k, a[6], pc);
            double t1 = si * zi, t2 = ci * zi, t3 = t2 - si * xi, t4 = t2 + si * yi, t5 = ci * xi + t1, t6 = ci * yi - t1;
            srl(k, a[1], px, ci * t5 + si * t4);
            srl(k, a[2], px, ci * t6 - si * t3);
            srl(k, a[3], px, ci * t4 - si * t5);
        } else {
            double xi = CR(gel(k, a[1], px)), yi = CR(gel(k, a[2], px));
            cd zi = gel(k, a[3], px), si = gel(k, a[6], pc);
            double zr = CR(zi), zim = CI(zi), sr = CR(si), sim = CI(si);
            double t1r = sr * zr - sim * zim, t1i = sr * zim + sim * zr;
            cd t2 = csc(ci, zi), t3 = t2 - csc(xi, ccj(si)), t4 = ccj(t2) + csc(yi, si);
            double t5 = ci * xi + t1r, t6 = ci * yi - t1r;
            sel(k, a[1], px, CM(ci * t5 + (sr * CR(t4) + sim * CI(t4)), 0));
            sel(k, a[2], px, CM(ci * t6 - (sr * CR(t3) - sim * CI(t3)), 0));
            sel(k, a[3], px, csc(ci, t3) + cmul(ccj(si), CM(t6, t1i)));
        }
    }
}
/* xLARGV: (n, x, incx, y, incy, c, incc) */
static void g_largv(int k, int w, void **a) {
    long n = NI(0), inx = NI(2), iny = NI(4), inc = NI(6);
    double safmin = sfmk(k), eps = KFLT(k) ? 5.9604644775390625e-08 : EPSD;
    double sm2 = x4_p2((int)(log(safmin / eps) / log(2.0) / 2)), sx2 = 1 / sm2;
    for (long i = 0, px = 0, py = 0, pc = 0; i < n; i++, px += inx, py += iny, pc += inc) {
        if (!KCPLX(k)) {
            double f = grl(k, a[1], px), g = grl(k, a[3], py), c;
            if (g == 0) c = 1;
            else if (f == 0) { c = 0; srl(k, a[3], py, 1); srl(k, a[1], px, g); }
            else if (fabs(f) > fabs(g)) { double t = g / f, tt = sqrt(1 + t * t); c = 1 / tt; srl(k, a[3], py, t * c); srl(k, a[1], px, f * tt); }
            else { double t = f / g, tt = sqrt(1 + t * t), s = 1 / tt; c = t * s; srl(k, a[3], py, s); srl(k, a[1], px, g * tt); }
            srl(k, a[5], pc, c);
            continue;
        }
        cd f = gel(k, a[1], px), g = gel(k, a[3], py), fs = f, gs = g, sn, r;
        double cs;
#define X4A1(z) MAX(fabs(CR(z)), fabs(CI(z)))
#define X4SQ(z) (CR(z) * CR(z) + CI(z) * CI(z))
        double sc = MAX(X4A1(f), X4A1(g));
        int cnt = 0;
        if (sc >= sx2) {
            do { cnt++; fs = csc(sm2, fs); gs = csc(sm2, gs); sc *= sm2; } while (sc >= sx2 && cnt < 20);
        } else if (sc <= sm2) {
            if (cz(g)) { cs = 1; sn = 0; r = f; goto pronto; }
            do { cnt--; fs = csc(sx2, fs); gs = csc(sx2, gs); sc *= sx2; } while (sc <= sm2);
        }
        {
            double f2 = X4SQ(fs), g2 = X4SQ(gs);
            if (f2 <= MAX(g2, 1) * safmin) {
                if (cz(f)) {
                    cs = 0;
                    r = CM(la_lapy2(CR(g), CI(g)), 0);
                    double dd = la_lapy2(CR(gs), CI(gs));
                    sn = CM(CR(gs) / dd, -CI(gs) / dd);
                    goto pronto;
                }
                double f2s = la_lapy2(CR(fs), CI(fs)), g2s = sqrt(g2);
                cs = f2s / g2s;
                cd ff;
                if (X4A1(f) > 1) { double dd = la_lapy2(CR(f), CI(f)); ff = CM(CR(f) / dd, CI(f) / dd); }
                else { double dr = sx2 * CR(f), di = sx2 * CI(f), dd = la_lapy2(dr, di); ff = CM(dr / dd, di / dd); }
                sn = cmul(ff, CM(CR(gs) / g2s, -CI(gs) / g2s));
                r = csc(cs, f) + cmul(sn, g);
            } else {
                double f2s = sqrt(1 + g2 / f2);
                r = CM(f2s * CR(fs), f2s * CI(fs));
                cs = 1 / f2s;
                double dd = f2 + g2;
                sn = CM(CR(r) / dd, CI(r) / dd);
                sn = cmul(sn, ccj(gs));
                if (cnt > 0) for (int j = 0; j < cnt; j++) r = csc(sx2, r);
                else for (int j = 0; j < -cnt; j++) r = csc(sm2, r);
            }
        }
#undef X4A1
#undef X4SQ
    pronto:
        srl(k, a[5], pc, cs);
        sel(k, a[3], py, sn);
        sel(k, a[1], px, r);
    }
}
/* xLARTV: (n, x, incx, y, incy, c, s, incc) */
static void g_lartv(int k, int w, void **a) {
    long n = NI(0), inx = NI(2), iny = NI(4), inc = NI(7);
    for (long i = 0, px = 0, py = 0, pc = 0; i < n; i++, px += inx, py += iny, pc += inc) {
        cd xi = gel(k, a[1], px), yi = gel(k, a[3], py), s = gel(k, a[6], pc);
        double c = grl(k, a[5], pc);
        sel(k, a[1], px, csc(c, xi) + cmul(s, yi));
        sel(k, a[3], py, csc(c, yi) - cmul(ccj(s), xi));
    }
}
/* xLARMM (real): (anorm, bnorm, cnorm) -> fator de escala */
static double g_larmm(int k, int w, void **a) {
    double an = NR(0), bn = NR(1), cn = NR(2);
    double prec = KFLT(k) ? 1.1920928955078125e-07 : 2.220446049250313e-16;
    double sml = sfmk(k) / prec, big = (1 / sml) / 4;
    if (bn <= 1) return an * bn > big - cn ? 0.5 : 1;
    return an > (big - cn) / bn ? 0.5 / bn : 1;
}
/* xLAPLL: (n, x, incx, y, incy, ssmin) */
static void g_lapll(int k, int w, void **a) {
    long n = NI(0), ix = NI(2), iy = NI(4);
    if (n <= 1) { srl(k, a[5], 0, 0); return; }
    cd *x = x3_ldvs(k, a[1], n, ix), *y = x3_ldvs(k, a[3], n, iy);
    if (x && y) {
        cd tau = z_larfg(n, &x[0], &x[1], 1);
        cd a11 = x[0];
        x[0] = 1;
        cd s = 0;
        for (long i = 0; i < n; i++) s += cmul(ccj(x[i]), y[i]);
        cd c = -cmul(ccj(tau), s);
        for (long i = 0; i < n; i++) y[i] += cmul(c, x[i]);
        z_larfg(n - 1, &y[1], &y[2 < n ? 2 : 1], 1);
        cd a12 = y[0], a22 = y[1];
        double smin, smax;
        if (KCPLX(k)) la_las2(cab(a11), cab(a12), cab(a22), &smin, &smax);
        else la_las2(CR(a11), CR(a12), CR(a22), &smin, &smax);
        srl(k, a[5], 0, smin);
        x3_stvs(k, a[1], x, n, ix); x3_stvs(k, a[3], y, n, iy);
    }
    free(x); free(y);
}
/* xSYSWAPR/xHESWAPR: (uplo, n, a, lda, i1, i2) — troca linhas e colunas i1, i2 da matriz guardada num triângulo */
static void g_syswapr_(int k, int w, void **a, int her) {
    int up = CH(0) == 'U';
    long n = NI(1), lda = NI(3), i1 = NI(4) - 1, i2 = NI(5) - 1;
    if (n <= 0 || i1 < 0 || i2 < 0 || i1 >= n || i2 >= n || i1 == i2) return;
    cd *F = zal(n * n);
    if (!F) return;
    for (long j = 0; j < n; j++)
        for (long i = 0; i < n; i++) {
            int dentro = up ? i <= j : i >= j;
            cd v = dentro ? gel(k, a[2], i + j * lda) : gel(k, a[2], j + i * lda);
            F[i + j * n] = !dentro && her ? ccj(v) : v;
        }
    zswapr(n, &F[i1], n, &F[i2], n);
    zswapr(n, &F[i1 * n], 1, &F[i2 * n], 1);
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) if (up ? i <= j : i >= j) sel(k, a[2], i + j * lda, F[i + j * n]);
    free(F);
}
static void g_syswapr(int k, int w, void **a) { g_syswapr_(k, w, a, 0); }
static void g_heswapr(int k, int w, void **a) { g_syswapr_(k, w, a, 1); }
/* xLA_WWADDW: (n, x, y, w) — soma em precisão dupla "x + w" guardada como x (cabeça) e y (cauda) */
static void g_la_wwaddw(int k, int w, void **a) {
    long n = NI(0);
    for (long i = 0; i < n; i++) {
        cd xv = gel(k, a[1], i), yv = gel(k, a[2], i), wv = gel(k, a[3], i), s, y;
        if (KFLT(k)) {
            float xr = (float)CR(xv), xi = (float)CI(xv), wr = (float)CR(wv), wi = (float)CI(wv), yr = (float)CR(yv), yi = (float)CI(yv);
            volatile float sr = xr + wr, si = xi + wi;
            sr = (sr + sr) - sr; si = (si + si) - si;
            volatile float tr = xr - sr, ti = xi - si;
            tr = tr + wr; ti = ti + wi;
            s = CM(sr, si); y = CM(tr + yr, ti + yi);
        } else {
            volatile double sr = CR(xv) + CR(wv), si = CI(xv) + CI(wv);
            sr = (sr + sr) - sr; si = (si + si) - si;
            volatile double tr = CR(xv) - sr, ti = CI(xv) - si;
            tr = tr + CR(wv); ti = ti + CI(wv);
            s = CM(sr, si); y = CM(tr + CR(yv), ti + CI(yv));
        }
        sel(k, a[2], i, y);
        sel(k, a[1], i, s);
    }
}
/* xLARTGP (real): (f, g, cs, sn, r), r >= 0 */
static void x4_lartgp(int k, double f, double g, double *cs, double *sn, double *r) {
    double safmin = sfmk(k), eps = KFLT(k) ? 5.9604644775390625e-08 : EPSD;
    double sm2 = x4_p2((int)(log(safmin / eps) / log(2.0) / 2)), sx2 = 1 / sm2;
    if (g == 0) { *cs = __builtin_copysign(1, f); *sn = 0; *r = fabs(f); return; }
    if (f == 0) { *cs = 0; *sn = __builtin_copysign(1, g); *r = fabs(g); return; }
    double f1 = f, g1 = g, sc = MAX(fabs(f1), fabs(g1)), rr;
    int cnt = 0;
    if (sc >= sx2) {
        do { cnt++; f1 *= sm2; g1 *= sm2; sc = MAX(fabs(f1), fabs(g1)); } while (sc >= sx2 && cnt < 20);
        rr = sqrt(f1 * f1 + g1 * g1); *cs = f1 / rr; *sn = g1 / rr;
        for (int i = 0; i < cnt; i++) rr *= sx2;
    } else if (sc <= sm2) {
        do { cnt++; f1 *= sx2; g1 *= sx2; sc = MAX(fabs(f1), fabs(g1)); } while (sc <= sm2);
        rr = sqrt(f1 * f1 + g1 * g1); *cs = f1 / rr; *sn = g1 / rr;
        for (int i = 0; i < cnt; i++) rr *= sm2;
    } else { rr = sqrt(f1 * f1 + g1 * g1); *cs = f1 / rr; *sn = g1 / rr; }
    if (rr < 0) { *cs = -*cs; *sn = -*sn; rr = -rr; }
    *r = rr;
}
static void g_lartgp(int k, int w, void **a) {
    double cs, sn, r;
    x4_lartgp(k, NR(0), NR(1), &cs, &sn, &r);
    srl(k, a[2], 0, cs); srl(k, a[3], 0, sn); srl(k, a[4], 0, r);
}
/* xLARTGS (real): (x, y, sigma, cs, sn) — rotação do passo de bidiagonal com deslocamento (xBBCSD) */
static void g_lartgs(int k, int w, void **a) {
    double x = NR(0), y = NR(1), sg = NR(2), th = KFLT(k) ? 5.9604644775390625e-08 : EPSD, z, ww;
    if ((sg == 0 && fabs(x) < th) || (fabs(x) == sg && y == 0)) { z = 0; ww = 0; }
    else if (sg == 0) { if (x >= 0) { z = x; ww = y; } else { z = -x; ww = -y; } }
    else if (fabs(x) < th) { z = -sg * sg; ww = 0; }
    else { double s = x >= 0 ? 1 : -1; z = s * (fabs(x) - sg) * (s + sg / x); ww = s * y; }
    double cs, sn, r;
    x4_lartgp(k, ww, z, &sn, &cs, &r);
    srl(k, a[3], 0, cs); srl(k, a[4], 0, sn);
}
/* xLASDT (real): (n, lvl, nd, inode, ndiml, ndimr, msub) — árvore do dividir-e-conquistar */
static void g_lasdt(int k, int w, void **a) {
    long n = NI(0), ms = NI(6), mx = MAX(1, n);
    double t = KFLT(k) ? (double)((float)log((float)mx / (float)(ms + 1)) / (float)log(2.0)) : log((double)mx / (double)(ms + 1)) / log(2.0);
    long lvl = (long)t + 1, i = n / 2;
    iv in = VI(3), dl = VI(4), dr = VI(5);
    is(VI(1), 0, lvl);
    is(in, 0, i + 1); is(dl, 0, i); is(dr, 0, n - i - 1);
    long il = -1, ir = 0, ll = 1;
    for (long nl = 1; nl <= lvl - 1; nl++) {
        for (long j = 0; j <= ll - 1; j++) {
            il += 2; ir += 2;
            long nc = ll + j - 1;
            long a1 = ig(dl, nc) / 2; is(dl, il, a1);
            is(dr, il, ig(dl, nc) - a1 - 1);
            is(in, il, ig(in, nc) - ig(dr, il) - 1);
            long b1 = ig(dr, nc) / 2; is(dl, ir, b1);
            is(dr, ir, ig(dr, nc) - b1 - 1);
            is(in, ir, ig(in, nc) + b1 + 1);
        }
        ll *= 2;
    }
    is(VI(2), 0, ll * 2 - 1);
}
