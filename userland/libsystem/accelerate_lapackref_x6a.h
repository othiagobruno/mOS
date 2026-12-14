/* mOS — LAPACK (accelerate_lapackref.c), onda 6: drivers do problema generalizado não simétrico (QZ).
 * xGGEV, xGGEV3, xGEGV (autovalores e vetores), xGGES, xGGES3, xGGESX, xGEGS (forma de Schur generalizada, com
 * ordenação opcional por xTGSEN), xGGEVX (com balanceamento e números de condição) e xTGSEN. Seguem o fluxo do
 * LAPACK de referência (escala por xLANGE/xLASCL, xGGBAL, QR de B, xGGHRD, xHGEQZ, xTGEVC, xGGBAK, normalização)
 * sobre as rotinas internas dos accelerate_lapackref_x5*.h. O xTGSEN real e a ordenação dos drivers reais usam o
 * xTGEXC real do x5d.h, que ainda diverge do Accelerate na troca de blocos 2x2 (por isso só o CTGSEN/ZTGSEN são
 * exportados); sem ordenação (SORT = 'N') o caminho real não passa por ele. Código original do mOS (MIT). */

/* xLASCL 'G'/'L'/'U'/'H' sobre a matriz complexa interna (ld lda) */
static void x5_lascl(int ty, double cf, double ct, long m, long n, cd *A, long lda) { z_lascl(ty, 0, 0, cf, ct, m, n, A, lda); }
/* xLASCL 'G' de um vetor real de n elementos */
static void x5_lascl_r(double cf, double ct, double *r, long n) {
    if (!r || n <= 0) return;
    cd *t = zal(n);
    if (!t) return;
    for (long i = 0; i < n; i++) t[i] = r[i];
    z_lascl('G', 0, 0, cf, ct, n, 1, t, n);
    for (long i = 0; i < n; i++) r[i] = CR(t[i]);
    free(t);
}

static void x5_tgsen_eig(int cplx, int wq_, long n, cd *A, cd *B, cd *Q, cd *alpha, double *beta, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * n]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * n]
    if (cplx) {
        double safmin = x5_safmin(flt);
        for (long kk = 1; kk <= n; kk++) {
            double ds = cab(B_(kk, kk));
            if (ds > safmin) {
                cd t1 = ccj(csc(1 / ds, B_(kk, kk))), t2 = csc(1 / ds, B_(kk, kk));
                B_(kk, kk) = ds;
                for (long j = kk + 1; j <= n; j++) B_(kk, j) = cmul(t1, B_(kk, j));
                for (long j = kk; j <= n; j++) A_(kk, j) = cmul(t1, A_(kk, j));
                if (wq_) for (long i = 0; i < n; i++) Q[i + (kk - 1) * n] = cmul(t2, Q[i + (kk - 1) * n]);
            } else B_(kk, kk) = 0;
            alpha[kk - 1] = A_(kk, kk);
            beta[kk - 1] = CR(B_(kk, kk));
        }
        return;
    }
    double eps = x5_ulp(flt), smlnum = x5_safmin(flt) / eps;
    int pair = 0;
    for (long kk = 1; kk <= n; kk++) {
        if (pair) { pair = 0; continue; }
        if (kk < n && !cz(A_(kk + 1, kk))) pair = 1;
        if (pair) {
            double w1[4] = {CR(A_(kk, kk)), CR(A_(kk + 1, kk)), CR(A_(kk, kk + 1)), CR(A_(kk + 1, kk + 1))};
            double w2[4] = {CR(B_(kk, kk)), CR(B_(kk + 1, kk)), CR(B_(kk, kk + 1)), CR(B_(kk + 1, kk + 1))}, ar1, ar2, ai;
            x5_lag2(w1, 2, w2, 2, smlnum * eps, &beta[kk - 1], &beta[kk], &ar1, &ar2, &ai);
            alpha[kk - 1] = CM(ar1, ai); alpha[kk] = CM(ar2, -ai);
        } else {
            if (__builtin_signbit(CR(B_(kk, kk))))
                for (long i = 1; i <= n; i++) {
                    A_(kk, i) = -A_(kk, i); B_(kk, i) = -B_(kk, i);
                    if (wq_) Q[(i - 1) + (kk - 1) * n] = -Q[(i - 1) + (kk - 1) * n];
                }
            alpha[kk - 1] = CM(CR(A_(kk, kk)), 0);
            beta[kk - 1] = CR(B_(kk, kk));
        }
    }
#undef A_
#undef B_
}
/* A, B, Q, Z com ld n; devolve 0 ou 1 (troca recusada) */
static long x5_tgsen(int cplx, int ijob, int wq_, int wz, const int *sel, long n, cd *A, cd *B, cd *Q, cd *Z, cd *alpha, double *beta,
                     long *pm, double *pl, double *pr, double *dif, int flt) {
    int wantp = ijob == 1 || ijob >= 4, wantd1 = ijob == 2 || ijob == 4, wantd2 = ijob == 3 || ijob == 5, wantd = wantd1 || wantd2;
    long m = x5_tgsen_m(cplx, sel, n, A), info = 0;
    *pm = m;
    if (m == n || m == 0) {
        if (wantp) { *pl = 1; *pr = 1; }
        if (wantd) {
            double s = 0, q = 1;
            for (long j = 0; j < n; j++) { x5_lassqf(n, &A[j * n], 1, cplx, &s, &q, flt); x5_lassqf(n, &B[j * n], 1, cplx, &s, &q, flt); }
            dif[0] = dif[1] = s * sqrt(q);
        }
        x5_tgsen_eig(cplx, wq_, n, A, B, Q, alpha, beta, flt);
        return 0;
    }
    long ks = 0;
    int pair = 0, rej = 0;
    for (long kk = 1; kk <= n && !rej; kk++) {
        if (cplx) {
            if (!sel[kk - 1]) continue;
            ks++;
            if (kk != ks && x5_ztgexc(wq_, wz, n, A, B, Q, Z, kk, &ks, flt) > 0) rej = 1;
            continue;
        }
        if (pair) { pair = 0; continue; }
        int swap = sel[kk - 1];
        if (kk < n && !cz(A[kk + (kk - 1) * n])) { pair = 1; swap = swap || sel[kk]; }
        if (swap) {
            ks++;
            long kf = kk;
            if (kk != ks && x5_dtgexc(wq_, wz, n, A, B, Q, Z, &kf, &ks, flt) > 0) rej = 1;
            else if (pair) ks++;
        }
    }
    if (rej) {
        info = 1;
        if (wantp) { *pl = 0; *pr = 0; }
        if (wantd) { dif[0] = 0; dif[1] = 0; }
        x5_tgsen_eig(cplx, wq_, n, A, B, Q, alpha, beta, flt);
        return info;
    }
    long n1 = m, n2 = n - m, mn = n1 * n2;
    cd *W = zal(2 * mn), *A22 = &A[n1 + n1 * n], *B22 = &B[n1 + n1 * n];
    double dscale = 1, dtmp = 0;
    if (W && wantp) {
        for (long j = 0; j < n2; j++) for (long i = 0; i < n1; i++) { W[i + j * n1] = A[i + (n1 + j) * n]; W[mn + i + j * n1] = B[i + (n1 + j) * n]; }
        x5_tgsyl(cplx, 0, 0, n1, n2, A, n, A22, n, W, n1, B, n, B22, n, W + mn, n1, &dscale, &dtmp, flt);
        for (int t = 0; t < 2; t++) {
            double rs = 0, ds = 1, p;
            x5_lassqf(mn, W + t * mn, 1, cplx, &rs, &ds, flt);
            p = rs * sqrt(ds);
            p = p == 0 ? 1 : dscale / (sqrt(dscale * dscale / p + p) * sqrt(p));
            if (t) *pr = p; else *pl = p;
        }
    }
    if (W && wantd) {
        if (wantd1) {
            x5_tgsyl(cplx, 0, 3, n1, n2, A, n, A22, n, W, n1, B, n, B22, n, W + mn, n1, &dscale, &dif[0], flt);
            x5_tgsyl(cplx, 0, 3, n2, n1, A22, n, A, n, W, n2, B22, n, B, n, W + mn, n2, &dscale, &dif[1], flt);
        } else {
            long mn2 = 2 * mn, *sg = lal(mn2), sv[3] = {0, 0, 0};
            cd *v = zal(mn2);
            int kase = 0;
            double est = 0;
            for (int t = 0; t < 2 && v && sg; t++) {
                long p1 = t ? n2 : n1, p2 = t ? n1 : n2;
                cd *Aa = t ? A22 : A, *Ab = t ? A : A22, *Ba = t ? B22 : B, *Bb = t ? B : B22;
                est = 0; kase = 0;
                for (int g = 0; g < 1000; g++) {
                    lacn2_cd(cplx, mn2, v, W, sg, &est, &kase, sv);
                    if (!kase) break;
                    x5_tgsyl(cplx, kase != 1, 0, p1, p2, Aa, n, Ab, n, W, p1, Ba, n, Bb, n, W + mn, p1, &dscale, &dtmp, flt);
                }
                dif[t] = dscale / est;
            }
            free(v); free(sg);
        }
    }
    free(W);
    x5_tgsen_eig(cplx, wq_, n, A, B, Q, alpha, beta, flt);
    return info;
}
/* real: (ijob, wantq, wantz, select, n, a, lda, b, ldb, alphar, alphai, beta, q, ldq, z, ldz, m, pl, pr, dif, work, lwork,
 *        iwork, liwork, info); complexo: alpha, beta no lugar de alphar, alphai, beta */
static void g_tgsen(int k, int w, void **a) {
    int c = KCPLX(k), o = c;
    INF(24 - o);
    long ijob = NI(0), n = NI(4), lda = NI(6), ldb = NI(8), ldq = NI(13 - o), ldz = NI(15 - o), lw = NI(21 - o), liw = NI(23 - o);
    int wq_ = ig(VI(1), 0) != 0, wz = ig(VI(2), 0) != 0, lq = lw == -1 || liw == -1;
    CK(ijob < 0 || ijob > 5, "TGSEN", 1); CK(n < 0, "TGSEN", 5);
    CK(lda < MAX(1, n), "TGSEN", 7); CK(ldb < MAX(1, n), "TGSEN", 9);
    CK(ldq < 1 || (wq_ && ldq < n), "TGSEN", 14 - o); CK(ldz < 1 || (wz && ldz < n), "TGSEN", 16 - o);
    int *sl = (int *)calloc((size_t)(n + 1), sizeof(int));
    cd *A = ldm(k, a[5], lda, n, n), *B = ldm(k, a[7], ldb, n, n);
    if (!sl || !A || !B) { free(sl); free(A); free(B); return; }
    for (long i = 0; i < n; i++) sl[i] = ig(VI(3), i) != 0;
    long m = (!lq || ijob != 0) ? x5_tgsen_m(c, sl, n, A) : 0, lwmin, liwmin, mm = m * (n - m);
    if (c && (!lq || ijob != 0)) for (long i = 0; i < n; i++) { sel(k, a[9], i, A[i + i * n]); sel(k, a[10], i, B[i + i * n]); }
    if (ijob == 1 || ijob == 2 || ijob == 4) { lwmin = c ? MAX(1, 2 * mm) : MAX(MAX(1, 4 * n + 16), 2 * mm); liwmin = MAX(1, n + (c ? 2 : 6)); }
    else if (ijob == 3 || ijob == 5) { lwmin = c ? MAX(1, 4 * mm) : MAX(MAX(1, 4 * n + 16), 4 * mm); liwmin = MAX(MAX(1, 2 * mm), n + (c ? 2 : 6)); }
    else { lwmin = c ? 1 : MAX(1, 4 * n + 16); liwmin = 1; }
    is(VI(16 - o), 0, m);
    wq(k, a[20 - o], (double)lwmin);
    is(VI(22 - o), 0, liwmin);
    if (lw < lwmin && !lq) { free(sl); free(A); free(B); XE("TGSEN", 22 - o); }
    if (liw < liwmin && !lq) { free(sl); free(A); free(B); XE("TGSEN", 24 - o); }
    if (lq) { free(sl); free(A); free(B); return; }
    cd *Q = wq_ ? ldm(k, a[12 - o], ldq, n, n) : 0, *Z = wz ? ldm(k, a[14 - o], ldz, n, n) : 0, *al = zal(n);
    double *be = ral(n), pl = 0, pr = 0, dif[2] = {0, 0};
    if (al && be && (!wq_ || Q) && (!wz || Z)) {
        long r = x5_tgsen(c, (int)ijob, wq_, wz, sl, n, A, B, Q, Z, al, be, &m, &pl, &pr, dif, KFLT(k));
        stm(k, a[5], lda, A, n, n); stm(k, a[7], ldb, B, n, n);
        if (Q) stm(k, a[12 - o], ldq, Q, n, n);
        if (Z) stm(k, a[14 - o], ldz, Z, n, n);
        if (c) { for (long i = 0; i < n; i++) { sel(k, a[9], i, al[i]); sel(k, a[10], i, be[i]); } }
        else for (long i = 0; i < n; i++) { srl(k, a[9], i, CR(al[i])); srl(k, a[10], i, CI(al[i])); srl(k, a[11], i, be[i]); }
        is(VI(16 - o), 0, m);
        if (ijob == 1 || ijob >= 4) { srl(k, a[17 - o], 0, pl); srl(k, a[18 - o], 0, pr); }
        if (ijob >= 2) { srl(k, a[19 - o], 0, dif[0]); srl(k, a[19 - o], 1, dif[1]); }
        is(info, 0, r);
        wq(k, a[20 - o], (double)lwmin);
        is(VI(22 - o), 0, liwmin);
    }
    free(sl); free(A); free(B); free(Q); free(Z); free(al); free(be);
}

/* ---------------------------------------------------------------- drivers do QZ */
static int x5_selg(int k, int w, void *fn, cd al, double be) {
    if (!fn) return 0;
    if (KCPLX(k)) {
        if (KFLT(k)) {
            float x[2] = {(float)CR(al), (float)CI(al)}, y[2] = {(float)be, 0};
            return w == 4 ? ((int (*)(void *, void *))fn)(x, y) != 0 : ((long (*)(void *, void *))fn)(x, y) != 0;
        }
        double x[2] = {CR(al), CI(al)}, y[2] = {be, 0};
        return w == 4 ? ((int (*)(void *, void *))fn)(x, y) != 0 : ((long (*)(void *, void *))fn)(x, y) != 0;
    }
    if (KFLT(k)) {
        float r = (float)CR(al), i = (float)CI(al), b = (float)be;
        return w == 4 ? ((int (*)(void *, void *, void *))fn)(&r, &i, &b) != 0 : ((long (*)(void *, void *, void *))fn)(&r, &i, &b) != 0;
    }
    double r = CR(al), i = CI(al), b = be;
    return w == 4 ? ((int (*)(void *, void *, void *))fn)(&r, &i, &b) != 0 : ((long (*)(void *, void *, void *))fn)(&r, &i, &b) != 0;
}
static long x5_tgevc_any(int k, int side, int howmny, const int *sl, long n, const cd *S, const cd *P, cd *VL, cd *VR, long mm, long *pm) {
    if (KCPLX(k)) return x5_ztgevc(side, howmny, sl, n, S, P, VL, VR, mm, pm, KFLT(k));
    double *s = x5_c2r(S, n * n), *p = x5_c2r(P, n * n), *vl = VL ? x5_c2r(VL, n * mm) : 0, *vr = VR ? x5_c2r(VR, n * mm) : 0;
    long r = -1;
    if (s && p && (!VL || vl) && (!VR || vr)) {
        r = x5_dtgevc(side, howmny, sl, n, s, p, vl, vr, mm, pm, KFLT(k));
        if (VL) x5_r2c(VL, vl, n * mm);
        if (VR) x5_r2c(VR, vr, n * mm);
    }
    free(s); free(p); free(vl); free(vr);
    return r;
}
/* balanceamento, QR de B, Q^H A, VL = Q, VR = I, Hessenberg e QZ (A, B, VL, VR com ld n). whole: matriz inteira.
 * abn/bbn (se não nulos): norma 1 de A e B depois do balanceamento. Devolve o info do xHGEQZ */
static long x5_qz_base(int k, int bal, long n, cd *A, cd *B, cd *VL, cd *VR, int whole, cd *alpha, double *beta,
                       long *pilo, long *pihi, double *ls, double *rs, double *abn, double *bbn) {
    long ilo = 1, ihi = n;
    x5_ggbal(bal, n, A, n, B, n, &ilo, &ihi, ls, rs, KFLT(k));
    *pilo = ilo; *pihi = ihi;
    if (abn) *abn = nrm_full(1, n, n, A, n);
    if (bbn) *bbn = nrm_full(1, n, n, B, n);
    long irows = ihi + 1 - ilo, icols = whole ? n + 1 - ilo : irows;
    cd *tau = zal(irows), *As = &A[(ilo - 1) * (n + 1)], *Bs = &B[(ilo - 1) * (n + 1)];
    if (!tau) return -1;
    if (irows > 0) {
        ort_geqr2(irows, icols, Bs, n, tau);
        ort_mul(0, 1, 1, irows, icols, irows, Bs, n, tau, As, n);
    }
    if (VL) {
        for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) VL[i + j * n] = i == j;
        cd *Vs = &VL[(ilo - 1) * (n + 1)];
        for (long j = 0; j + 1 < irows; j++) for (long i = j + 1; i < irows; i++) Vs[i + j * n] = Bs[i + j * n];
        if (irows > 0) ort_gen(0, irows, irows, irows, Vs, n, tau);
    }
    if (VR) for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) VR[i + j * n] = i == j;
    free(tau);
    if (whole) x5_gghrd(VL ? 'V' : 'N', VR ? 'V' : 'N', n, ilo, ihi, A, n, B, n, VL, n, VR, n);
    else if (irows > 0) x5_gghrd('N', 'N', irows, 1, irows, As, n, Bs, n, 0, n, 0, n);
    return x5_hgeqz_any(k, whole, VL != 0, VR != 0, n, ilo, ihi, A, B, VL, VR, alpha, beta);
}
/* normaliza os autovetores (maior |re|+|im| ou soma do par = 1) */
static void x5_qz_norm(int cplx, long n, cd *V, const cd *alpha, double lim) {
    for (long jc = 0; jc < n; jc++) {
        int par = !cplx && CI(alpha[jc]) != 0;
        if (!cplx && CI(alpha[jc]) < 0) continue;
        double t = 0;
        for (long jr = 0; jr < n; jr++) {
            if (cplx) t = MAX(t, cab1(V[jr + jc * n]));
            else if (!par) t = MAX(t, fabs(CR(V[jr + jc * n])));
            else if (jc + 1 < n) t = MAX(t, fabs(CR(V[jr + jc * n])) + fabs(CR(V[jr + (jc + 1) * n])));
        }
        if (t < lim) continue;
        t = 1 / t;
        for (long jr = 0; jr < n; jr++) {
            V[jr + jc * n] = csc(t, V[jr + jc * n]);
            if (par && jc + 1 < n) V[jr + (jc + 1) * n] = csc(t, V[jr + (jc + 1) * n]);
        }
    }
}
static void x5_st_ab(int k, void **a, long ia, long ib, const cd *al, const double *be, long n) {
    if (KCPLX(k)) { for (long i = 0; i < n; i++) { sel(k, a[ia], i, al[i]); sel(k, a[ib], i, be[i]); } }
    else for (long i = 0; i < n; i++) { srl(k, a[ia], i, CR(al[i])); srl(k, a[ia + 1], i, CI(al[i])); srl(k, a[ib], i, be[i]); }
}
/* desfaz o limite de escala do xGEGV/xGEGS antigos sobre (alpha, beta) */
static void x5_gegv_unscale(int cplx, long n, cd *al, double *be, double anrm, double anrm1, double anrm2, double bnrm, double bnrm1,
                            double bnrm2, int flt) {
    double safmin = x5_safmin(flt), eps = x5_ulp(flt), onepls = cplx ? 1 : 1 + 4 * eps;
    for (long jc = 0; jc < n; jc++) {
        double absar = fabs(CR(al[jc])), absai = fabs(CI(al[jc])), absb = fabs(be[jc]);
        double sar = anrm * CR(al[jc]), sai = anrm * CI(al[jc]), sb = bnrm * be[jc], scale = 1;
        int ilimit = 0;
        if (fabs(sai) < safmin && absai >= MAX(MAX(safmin, eps * absar), eps * absb)) {
            ilimit = 1;
            scale = (onepls * safmin / anrm1) / MAX(onepls * safmin, anrm2 * absai);
        } else if (!cplx && sai == 0) {
            if (CI(al[jc]) < 0 && jc > 0) al[jc - 1] = CM(CR(al[jc - 1]), 0);
            else if (CI(al[jc]) > 0 && jc + 1 < n) al[jc + 1] = CM(CR(al[jc + 1]), 0);
        }
        if (fabs(sar) < safmin && absar >= MAX(MAX(safmin, eps * absai), eps * absb)) {
            ilimit = 1;
            scale = MAX(scale, (onepls * safmin / anrm1) / MAX(onepls * safmin, anrm2 * absar));
        }
        if (fabs(sb) < safmin && absb >= MAX(MAX(safmin, eps * absar), eps * absai)) {
            ilimit = 1;
            scale = MAX(scale, (onepls * safmin / bnrm1) / MAX(onepls * safmin, bnrm2 * absb));
        }
        if (ilimit) {
            double t = (scale * safmin) * MAX(MAX(fabs(sar), fabs(sai)), fabs(sb));
            if (t > 1) scale /= t;
            if (scale < 1) ilimit = 0;
        }
        if (ilimit) { sar = (scale * CR(al[jc])) * anrm; sai = (scale * CI(al[jc])) * anrm; sb = (scale * be[jc]) * bnrm; }
        al[jc] = CM(sar, sai);
        be[jc] = sb;
    }
}
/* escala de A ou B para [smlnum, bignum] (xGGEV, xGGES): devolve 1 se escalou */
static int x5_qz_esc(long n, cd *M, double smlnum, double bignum, double *nrm, double *nrmto) {
    *nrm = nrm_full(0, n, n, M, n);
    if (*nrm > 0 && *nrm < smlnum) { *nrmto = smlnum; x5_lascl('G', *nrm, *nrmto, n, n, M, n); return 1; }
    if (*nrm > bignum) { *nrmto = bignum; x5_lascl('G', *nrm, *nrmto, n, n, M, n); return 1; }
    return 0;
}

/* xGGEV (var 0), xGGEV3 (1), xGEGV (2). Real: (jobvl, jobvr, n, a, lda, b, ldb, alphar, alphai, beta, vl, ldvl, vr, ldvr,
 * work, lwork, info); complexo: (jobvl, jobvr, n, a, lda, b, ldb, alpha, beta, vl, ldvl, vr, ldvr, work, lwork, rwork, info) */
static void x5_ggev_drv(int k, int w, void **a, int var) {
    int c = KCPLX(k), o = c, flt = KFLT(k);
    const char *nm = var == 0 ? "GGEV" : var == 1 ? "GGEV3" : "GEGV";
    INF(16);
    int jl = CH(0), jr = CH(1), ilvl = jl == 'V', ilvr = jr == 'V', ilv = ilvl || ilvr;
    long n = NI(2), lda = NI(4), ldb = NI(6), ldvl = NI(11 - o), ldvr = NI(13 - o), lw = NI(15 - o);
    CK(jl != 'N' && jl != 'V', nm, 1); CK(jr != 'N' && jr != 'V', nm, 2);
    CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 7);
    CK(ldvl < 1 || (ilvl && ldvl < n), nm, 12 - o); CK(ldvr < 1 || (ilvr && ldvr < n), nm, 14 - o);
    double minw, maxw, nb = 32, d = (double)n;
    if (var == 0) { minw = MAX(1, (c ? 2 : 8) * d); maxw = MAX(1, d * ((c ? 1 : 7) + nb)); }
    else if (var == 1) {
        double off = c ? d : 3 * d;
        minw = MAX(1, (c ? 2 : 8) * d);
        maxw = MAX(minw, off + nb * d);
        maxw = MAX(maxw, off + nb * d + 4160);
        maxw = MAX(maxw, off + MAX(1, 6 * d * nb));
        maxw = MAX(maxw, (c ? d : 2 * d) + MAX(1, d));
        if (n == 0) maxw = 1;
    } else {
        minw = MAX(1, (c ? 2 : 8) * d);
        maxw = c ? MAX(1, d * (nb + 1)) : 2 * d + MAX(6 * d, d * (nb + 1));
    }
    wq(k, a[14 - o], maxw);
    CK(lw < minw && lw != -1, nm, 16 - o);
    if (lw == -1 || n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, n), *VL = ilvl ? zal(n * n) : 0, *VR = ilvr ? zal(n * n) : 0, *al = zal(n);
    double *be = ral(n), *ls = ral(n), *rs = ral(n);
    if (A && B && al && be && ls && rs && (!ilvl || VL) && (!ilvr || VR)) {
        double eps = x5_ulp(flt), safmin = x5_safmin(flt), smlnum = sqrt(safmin) / eps, bignum = 1 / smlnum;
        double anrm = 0, anrmto = 1, bnrm = 0, bnrmto = 1, anrm1 = 0, anrm2 = 1, bnrm1 = 0, bnrm2 = 1;
        int ilascl = 0, ilbscl = 0;
        if (var == 2) {
            anrm = nrm_full(0, n, n, A, n); anrm1 = anrm; anrm2 = 1;
            if (anrm < 1 && (1 / safmin) * anrm < 1) { anrm1 = safmin; anrm2 = (1 / safmin) * anrm; }
            if (anrm > 0) x5_lascl('G', anrm, 1, n, n, A, n);
            bnrm = nrm_full(0, n, n, B, n); bnrm1 = bnrm; bnrm2 = 1;
            if (bnrm < 1 && (1 / safmin) * bnrm < 1) { bnrm1 = safmin; bnrm2 = (1 / safmin) * bnrm; }
            if (bnrm > 0) x5_lascl('G', bnrm, 1, n, n, B, n);
        } else {
            ilascl = x5_qz_esc(n, A, smlnum, bignum, &anrm, &anrmto);
            ilbscl = x5_qz_esc(n, B, smlnum, bignum, &bnrm, &bnrmto);
        }
        long ilo, ihi, inf = 0;
        long ierr = x5_qz_base(k, 'P', n, A, B, VL, VR, ilv, al, be, &ilo, &ihi, ls, rs, 0, 0);
        if (ierr != 0) inf = (ierr > 0 && ierr <= n) ? ierr : (ierr > n && ierr <= 2 * n) ? ierr - n : n + (var == 2 ? 6 : 1);
        else if (ilv) {
            int *sl = (int *)calloc((size_t)(n + 1), sizeof(int));
            long m = 0, e = sl ? x5_tgevc_any(k, ilvl ? (ilvr ? 'B' : 'L') : 'R', 'B', sl, n, A, B, VL, VR, n, &m) : -1;
            free(sl);
            if (e != 0) inf = n + (var == 2 ? 7 : 2);
            else {
                double lim = var == 2 ? safmin : smlnum;
                if (ilvl) { x5_ggbak('P', 0, n, ilo, ihi, ls, rs, n, VL, n); x5_qz_norm(c, n, VL, al, lim); }
                if (ilvr) { x5_ggbak('P', 1, n, ilo, ihi, ls, rs, n, VR, n); x5_qz_norm(c, n, VR, al, lim); }
            }
        }
        if (var == 2) {
            if (inf == 0) x5_gegv_unscale(c, n, al, be, anrm, anrm1, anrm2, bnrm, bnrm1, bnrm2, flt);
        } else {
            if (ilascl) x5_lascl('G', anrmto, anrm, n, 1, al, n);
            if (ilbscl) x5_lascl_r(bnrmto, bnrm, be, n);
        }
        stm(k, a[3], lda, A, n, n); stm(k, a[5], ldb, B, n, n);
        x5_st_ab(k, a, 7, 9 - o, al, be, n);
        if (VL) stm(k, a[10 - o], ldvl, VL, n, n);
        if (VR) stm(k, a[12 - o], ldvr, VR, n, n);
        is(info, 0, inf);
        wq(k, a[14 - o], maxw);
    }
    free(A); free(B); free(VL); free(VR); free(al); free(be); free(ls); free(rs);
}
static void g_ggev(int k, int w, void **a) { x5_ggev_drv(k, w, a, 0); }
static void g_ggev3(int k, int w, void **a) { x5_ggev_drv(k, w, a, 1); }
static void g_gegv(int k, int w, void **a) { x5_ggev_drv(k, w, a, 2); }

/* xGGES (var 0), xGGES3 (1), xGGESX (2). Real: (jobvsl, jobvsr, sort, selctg, [sense,] n, a, lda, b, ldb, sdim, alphar,
 * alphai, beta, vsl, ldvsl, vsr, ldvsr, [rconde, rcondv,] work, lwork, [iwork, liwork,] bwork, info); complexo: alpha, beta
 * no lugar de alphar, alphai, beta e rwork depois de lwork */
static void x5_gges_drv(int k, int w, void **a, int var) {
    int c = KCPLX(k), o = c, x = var == 2, flt = KFLT(k);
    const char *nm = var == 0 ? "GGES" : var == 1 ? "GGES3" : "GGESX";
    INF(20 + 5 * x);
    int jl = CH(0), jr = CH(1), so = CH(2), sense = x ? CH(4) : 'N';
    int ilvsl = jl == 'V', ilvsr = jr == 'V', wantst = so == 'S', wantsn = sense == 'N';
    long n = NI(4 + x), lda = NI(6 + x), ldb = NI(8 + x), ldvsl = NI(14 + x - o), ldvsr = NI(16 + x - o), lw = NI(18 + 3 * x - o);
    long liw = x ? NI(23) : 0;
    int lq = lw == -1 || (x && liw == -1);
    CK(jl != 'N' && jl != 'V', nm, 1); CK(jr != 'N' && jr != 'V', nm, 2);
    CK(!wantst && so != 'N', nm, 3);
    if (x) CK((sense != 'N' && sense != 'E' && sense != 'V' && sense != 'B') || (!wantst && !wantsn), nm, 5);
    CK(n < 0, nm, 5 + x); CK(lda < MAX(1, n), nm, 7 + x); CK(ldb < MAX(1, n), nm, 9 + x);
    CK(ldvsl < 1 || (ilvsl && ldvsl < n), nm, 15 + x - o); CK(ldvsr < 1 || (ilvsr && ldvsr < n), nm, 17 + x - o);
    int ijob = sense == 'E' ? 1 : sense == 'V' ? 2 : sense == 'B' ? 4 : 0;
    double d = (double)n, nb = 32, minw, maxw, lwrk;
    long liwmin = 1;
    if (var == 1) {
        double off = c ? d : 3 * d;
        minw = c ? MAX(1, 2 * d) : 6 * d + 16;
        maxw = c ? MAX(1, 2 * d) : 6 * d + 16;
        maxw = MAX(maxw, off + nb * d);
        maxw = MAX(maxw, off + nb * d + 4160);
        maxw = MAX(maxw, off + MAX(1, 6 * d * nb));
        maxw = MAX(maxw, (c ? 0 : 2 * d) + MAX(1, d));
        if (wantst) maxw = MAX(maxw, (c ? 0 : 2 * d) + (c ? 1 : MAX(1, 4 * d + 16)));
        if (n == 0) maxw = 1;
    } else if (n > 0) {
        minw = c ? 2 * d : MAX(8 * d, 6 * d + 16);
        maxw = c ? d * (1 + nb) : minw - d + d * nb;
    } else minw = maxw = 1;
    lwrk = maxw;
    if (x) {
        if (ijob >= 1 && n > 0) lwrk = MAX(lwrk, (double)(n * n / 2));
        liwmin = (wantsn || n == 0) ? 1 : n + (c ? 2 : 6);
        is(VI(22), 0, liwmin);
    }
    wq(k, a[17 + 3 * x - o], lwrk);
    if (lw < minw && !lq) XE(nm, 19 + 3 * x - o);
    if (x && liw < liwmin && !lq) XE(nm, 24);
    if (lq) return;
    iv sdim = VI(9 + x);
    if (n == 0) { is(sdim, 0, 0); return; }
    cd *A = ldm(k, a[5 + x], lda, n, n), *B = ldm(k, a[7 + x], ldb, n, n), *VL = ilvsl ? zal(n * n) : 0, *VR = ilvsr ? zal(n * n) : 0;
    cd *al = zal(n);
    double *be = ral(n), *ls = ral(n), *rs = ral(n);
    int *sl = (int *)calloc((size_t)(n + 1), sizeof(int));
    void *fn = a[3];
    if (A && B && al && be && ls && rs && sl && (!ilvsl || VL) && (!ilvsr || VR)) {
        double eps = x5_ulp(flt), safmin = x5_safmin(flt), safmax = 1 / safmin, smlnum = sqrt(safmin) / eps, bignum = 1 / smlnum;
        double anrm, anrmto = 1, bnrm, bnrmto = 1, pl = 0, pr = 0, dif[2] = {0, 0};
        int ilascl = x5_qz_esc(n, A, smlnum, bignum, &anrm, &anrmto), ilbscl = x5_qz_esc(n, B, smlnum, bignum, &bnrm, &bnrmto);
        long ilo, ihi, inf = 0, sd = 0;
        long ierr = x5_qz_base(k, 'P', n, A, B, VL, VR, 1, al, be, &ilo, &ihi, ls, rs, 0, 0);
        if (ierr != 0) inf = (ierr > 0 && ierr <= n) ? ierr : (ierr > n && ierr <= 2 * n) ? ierr - n : n + 1;
        else {
            if (wantst) {
                if (ilascl) x5_lascl('G', anrmto, anrm, n, 1, al, n);
                if (ilbscl) x5_lascl_r(bnrmto, bnrm, be, n);
                for (long i = 0; i < n; i++) sl[i] = x5_selg(k, w, fn, al[i], be[i]);
                long e = x5_tgsen(c, ijob, ilvsl, ilvsr, sl, n, A, B, VL, VR, al, be, &sd, &pl, &pr, dif, flt);
                if (x && ijob >= 1) maxw = MAX(maxw, 2.0 * sd * (n - sd));
                if (x) {
                    if (ijob == 1 || ijob == 4) { srl(k, a[17 + x - o], 0, pl); srl(k, a[17 + x - o], 1, pr); }
                    if (ijob == 2 || ijob == 4) { srl(k, a[18 + x - o], 0, dif[0]); srl(k, a[18 + x - o], 1, dif[1]); }
                }
                if (e == 1) inf = n + 3;
            }
            if (ilvsl) x5_ggbak('P', 0, n, ilo, ihi, ls, rs, n, VL, n);
            if (ilvsr) x5_ggbak('P', 1, n, ilo, ihi, ls, rs, n, VR, n);
            if (!c) {
                for (long i = 0; i < n && ilascl; i++) {
                    double ar = CR(al[i]), ai = CI(al[i]), f;
                    if (ai == 0) continue;
                    if (ar / safmax > anrmto / anrm || safmin / ar > anrm / anrmto) f = fabs(CR(A[i + i * n]) / ar);
                    else if (ai / safmax > anrmto / anrm || safmin / ai > anrm / anrmto) f = fabs(CR(A[i + (i + 1) * n]) / ai);
                    else continue;
                    be[i] *= f; al[i] = csc(f, al[i]);
                }
                for (long i = 0; i < n && ilbscl; i++) {
                    if (CI(al[i]) == 0) continue;
                    if (be[i] / safmax > bnrmto / bnrm || safmin / be[i] > bnrm / bnrmto) {
                        double f = fabs(CR(B[i + i * n]) / be[i]);
                        be[i] *= f; al[i] = csc(f, al[i]);
                    }
                }
            }
            if (ilascl) { x5_lascl(c ? 'U' : 'H', anrmto, anrm, n, n, A, n); x5_lascl('G', anrmto, anrm, n, 1, al, n); }
            if (ilbscl) { x5_lascl('U', bnrmto, bnrm, n, n, B, n); x5_lascl_r(bnrmto, bnrm, be, n); }
            if (wantst) {
                int lastsl = 1, lst2sl = 1, ip = 0;
                sd = 0;
                for (long i = 0; i < n; i++) {
                    int cursl = x5_selg(k, w, fn, al[i], be[i]);
                    if (c || CI(al[i]) == 0) {
                        if (cursl) sd++;
                        ip = 0;
                        if (cursl && !lastsl) inf = n + 2;
                    } else if (ip == 1) {
                        cursl = cursl || lastsl;
                        lastsl = cursl;
                        if (cursl) sd += 2;
                        ip = -1;
                        if (cursl && !lst2sl) inf = n + 2;
                    } else ip = 1;
                    lst2sl = lastsl;
                    lastsl = cursl;
                }
            }
        }
        is(sdim, 0, sd);
        stm(k, a[5 + x], lda, A, n, n); stm(k, a[7 + x], ldb, B, n, n);
        x5_st_ab(k, a, 10 + x, 12 + x - o, al, be, n);
        if (VL) stm(k, a[13 + x - o], ldvsl, VL, n, n);
        if (VR) stm(k, a[15 + x - o], ldvsr, VR, n, n);
        is(info, 0, inf);
        wq(k, a[17 + 3 * x - o], maxw);
        if (x) is(VI(22), 0, liwmin);
    }
    free(A); free(B); free(VL); free(VR); free(al); free(be); free(ls); free(rs); free(sl);
}
static void g_gges(int k, int w, void **a) { x5_gges_drv(k, w, a, 0); }
static void g_gges3(int k, int w, void **a) { x5_gges_drv(k, w, a, 1); }
static void g_ggesx(int k, int w, void **a) { x5_gges_drv(k, w, a, 2); }

/* xGEGS antigo: mesmos argumentos do xGEGV */
static void g_gegs(int k, int w, void **a) {
    int c = KCPLX(k), o = c, flt = KFLT(k);
    INF(16);
    int jl = CH(0), jr = CH(1), ilvsl = jl == 'V', ilvsr = jr == 'V';
    long n = NI(2), lda = NI(4), ldb = NI(6), ldvsl = NI(11 - o), ldvsr = NI(13 - o), lw = NI(15 - o);
    CK(jl != 'N' && jl != 'V', "GEGS", 1); CK(jr != 'N' && jr != 'V', "GEGS", 2);
    CK(n < 0, "GEGS", 3); CK(lda < MAX(1, n), "GEGS", 5); CK(ldb < MAX(1, n), "GEGS", 7);
    CK(ldvsl < 1 || (ilvsl && ldvsl < n), "GEGS", 12 - o); CK(ldvsr < 1 || (ilvsr && ldvsr < n), "GEGS", 14 - o);
    double d = (double)n, minw = MAX(1, (c ? 2 : 4) * d), lopt = c ? MAX(1, d * 33) : 2 * d + d * 33;
    wq(k, a[14 - o], lopt);
    CK(lw < minw && lw != -1, "GEGS", 16 - o);
    if (lw == -1 || n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, n), *VL = ilvsl ? zal(n * n) : 0, *VR = ilvsr ? zal(n * n) : 0, *al = zal(n);
    double *be = ral(n), *ls = ral(n), *rs = ral(n);
    if (A && B && al && be && ls && rs && (!ilvsl || VL) && (!ilvsr || VR)) {
        double eps = x5_ulp(flt), safmin = x5_safmin(flt), smlnum = d * safmin / eps, bignum = 1 / smlnum, anrm, anrmto = 1, bnrm, bnrmto = 1;
        int ilascl = x5_qz_esc(n, A, smlnum, bignum, &anrm, &anrmto), ilbscl = x5_qz_esc(n, B, smlnum, bignum, &bnrm, &bnrmto);
        long ilo, ihi, inf = 0;
        long ierr = x5_qz_base(k, 'P', n, A, B, VL, VR, 1, al, be, &ilo, &ihi, ls, rs, 0, 0);
        if (ierr != 0) inf = (ierr > 0 && ierr <= n) ? ierr : (ierr > n && ierr <= 2 * n) ? ierr - n : n + 6;
        else {
            if (ilvsl) x5_ggbak('P', 0, n, ilo, ihi, ls, rs, n, VL, n);
            if (ilvsr) x5_ggbak('P', 1, n, ilo, ihi, ls, rs, n, VR, n);
            if (ilascl) { x5_lascl(c ? 'U' : 'H', anrmto, anrm, n, n, A, n); x5_lascl('G', anrmto, anrm, n, 1, al, n); }
            if (ilbscl) { x5_lascl('U', bnrmto, bnrm, n, n, B, n); x5_lascl_r(bnrmto, bnrm, be, n); }
        }
        stm(k, a[3], lda, A, n, n); stm(k, a[5], ldb, B, n, n);
        x5_st_ab(k, a, 7, 9 - o, al, be, n);
        if (VL) stm(k, a[10 - o], ldvsl, VL, n, n);
        if (VR) stm(k, a[12 - o], ldvsr, VR, n, n);
        is(info, 0, inf);
        wq(k, a[14 - o], lopt);
    }
    free(A); free(B); free(VL); free(VR); free(al); free(be); free(ls); free(rs);
}

/* xGGEVX. Real: (balanc, jobvl, jobvr, sense, n, a, lda, b, ldb, alphar, alphai, beta, vl, ldvl, vr, ldvr, ilo, ihi, lscale,
 * rscale, abnrm, bbnrm, rconde, rcondv, work, lwork, iwork, bwork, info); complexo: alpha, beta e rwork depois de lwork */
static void g_ggevx(int k, int w, void **a) {
    int c = KCPLX(k), o = c, flt = KFLT(k);
    INF(28);
    int bal = CH(0), jl = CH(1), jr = CH(2), sense = CH(3), ilvl = jl == 'V', ilvr = jr == 'V', ilv = ilvl || ilvr;
    int noscl = bal == 'N' || bal == 'P', wantsn = sense == 'N', wantse = sense == 'E', wantsv = sense == 'V', wantsb = sense == 'B';
    long n = NI(4), lda = NI(6), ldb = NI(8), ldvl = NI(13 - o), ldvr = NI(15 - o), lw = NI(25 - o);
    CK(!(noscl || bal == 'S' || bal == 'B'), "GGEVX", 1);
    CK(jl != 'N' && jl != 'V', "GGEVX", 2); CK(jr != 'N' && jr != 'V', "GGEVX", 3);
    CK(!(wantsn || wantse || wantsb || wantsv), "GGEVX", 4);
    CK(n < 0, "GGEVX", 5); CK(lda < MAX(1, n), "GGEVX", 7); CK(ldb < MAX(1, n), "GGEVX", 9);
    CK(ldvl < 1 || (ilvl && ldvl < n), "GGEVX", 14 - o); CK(ldvr < 1 || (ilvr && ldvr < n), "GGEVX", 16 - o);
    double d = (double)n, minw, maxw;
    if (n == 0) minw = maxw = 1;
    else {
        if (c) {
            minw = 2 * d;
            if (wantse) minw = 4 * d;
            else if (wantsv || wantsb) minw = 2 * d * (d + 1);
        } else {
            minw = (noscl && !ilv) ? 2 * d : 6 * d;
            if (wantse || wantsb) minw = 10 * d;
            if (wantsv || wantsb) minw = MAX(minw, 2 * d * (d + 4) + 16);
        }
        maxw = MAX(minw, d + d * 32);
    }
    wq(k, a[24 - o], maxw);
    CK(lw < minw && lw != -1, "GGEVX", 26 - o);
    if (lw == -1 || n == 0) return;
    cd *A = ldm(k, a[5], lda, n, n), *B = ldm(k, a[7], ldb, n, n), *VL = ilvl ? zal(n * n) : 0, *VR = ilvr ? zal(n * n) : 0, *al = zal(n);
    double *be = ral(n), *ls = ral(n), *rs = ral(n), *rce = ldr(k, a[22 - o], n), *rcv = ldr(k, a[23 - o], n);
    if (A && B && al && be && ls && rs && rce && rcv && (!ilvl || VL) && (!ilvr || VR)) {
        double eps = x5_ulp(flt), safmin = x5_safmin(flt), smlnum = sqrt(safmin) / eps, bignum = 1 / smlnum;
        double anrm, anrmto = 1, bnrm, bnrmto = 1, abn = 0, bbn = 0;
        int ilascl = x5_qz_esc(n, A, smlnum, bignum, &anrm, &anrmto), ilbscl = x5_qz_esc(n, B, smlnum, bignum, &bnrm, &bnrmto);
        long ilo, ihi, inf = 0, whole = ilv || !wantsn;
        long ierr = x5_qz_base(k, bal, n, A, B, VL, VR, (int)whole, al, be, &ilo, &ihi, ls, rs, &abn, &bbn);
        if (ilascl) abn = abn * (anrm / anrmto);
        if (ilbscl) bbn = bbn * (bnrm / bnrmto);
        if (ierr != 0) inf = (ierr > 0 && ierr <= n) ? ierr : (ierr > n && ierr <= 2 * n) ? ierr - n : n + 1;
        else {
            int *sl = (int *)calloc((size_t)(n + 1), sizeof(int));
            cd *WL = zal(2 * n), *WR = zal(2 * n);
            long m = 0;
            if (!sl || !WL || !WR) inf = -1;
            if (!inf && ilv && x5_tgevc_any(k, ilvl ? (ilvr ? 'B' : 'L') : 'R', 'B', sl, n, A, B, VL, VR, n, &m) != 0) inf = n + 2;
            if (!inf && !wantsn) {
                int pair = 0;
                for (long i = 0; i < n && !inf; i++) {
                    if (pair) { pair = 0; continue; }
                    long mm = 1;
                    if (!c && i + 1 < n && !cz(A[i + 1 + i * n])) { pair = 1; mm = 2; }
                    for (long j = 0; j < n; j++) sl[j] = 0;
                    sl[i] = 1;
                    if (mm == 2) sl[i + 1] = 1;
                    if ((wantse || wantsb) && x5_tgevc_any(k, 'B', 'S', sl, n, A, B, WL, WR, mm, &m) != 0) { inf = n + 2; break; }
                    x5_tgsna(c, sense, 1, sl, n, A, B, WL, WR, &rce[i], &rcv[i], flt);
                }
            }
            if (inf == -1) inf = 0;
            free(sl); free(WL); free(WR);
            if (!inf) {
                if (ilvl) { x5_ggbak(bal, 0, n, ilo, ihi, ls, rs, n, VL, n); x5_qz_norm(c, n, VL, al, smlnum); }
                if (ilvr) { x5_ggbak(bal, 1, n, ilo, ihi, ls, rs, n, VR, n); x5_qz_norm(c, n, VR, al, smlnum); }
            }
        }
        if (ilascl) x5_lascl('G', anrmto, anrm, n, 1, al, n);
        if (ilbscl) x5_lascl_r(bnrmto, bnrm, be, n);
        stm(k, a[5], lda, A, n, n); stm(k, a[7], ldb, B, n, n);
        x5_st_ab(k, a, 9, 11 - o, al, be, n);
        if (VL) stm(k, a[12 - o], ldvl, VL, n, n);
        if (VR) stm(k, a[14 - o], ldvr, VR, n, n);
        is(VI(16 - o), 0, ilo); is(VI(17 - o), 0, ihi);
        str_(k, a[18 - o], ls, n); str_(k, a[19 - o], rs, n);
        srl(k, a[20 - o], 0, abn); srl(k, a[21 - o], 0, bbn);
        if (!wantsn) {
            if (wantse || wantsb) str_(k, a[22 - o], rce, n);
            if (wantsv || wantsb) str_(k, a[23 - o], rcv, n);
        }
        is(info, 0, inf);
        wq(k, a[24 - o], maxw);
    }
    free(A); free(B); free(VL); free(VR); free(al); free(be); free(ls); free(rs); free(rce); free(rcv);
}
