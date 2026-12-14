/*
 * mOS — LAPACK (accelerate_lapackref.c), onda 4, parte 1: variantes "_2stage", formato RFP (empacotado
 * retangular), refinamento iterativo e drivers especialistas (xxRFS, xxSVX), banda generalizada (xSBGV*,
 * xPBSTF, xSBEVX) e xLAQSB. Mesmo esquema do resto do motor: g_<rotina>(k, w, a) com os argumentos Fortran.
 * Código original do mOS (MIT).
 *
 * Diferenças assumidas (documentadas aqui e no relatório):
 *  - as variantes "_2stage" da referência recusam JOBZ = 'V' ("não disponível nesta versão"); aqui elas
 *    calculam os vetores também, com o mesmo algoritmo da variante de um estágio;
 *  - xxRFS refina com uma LU própria de op(A) (A cheia) em vez do fator AF recebido: em aritmética exata é a
 *    mesma correção; FERR sai do |inv(op(A))| exato em vez da estimativa de Hager;
 *  - nos drivers xxSVX o fator AF/IPIV é o da rotina de fatoração da família (formato da referência), e o
 *    RCOND é o exato, como nas rotinas xxCON deste motor.
 */

/* ---------------------------------------------------------------- composição: inteiros e escalares */
/* inteiro da largura do chamador num espaço local de 8 bytes */
static void *ipt(long *s, int w, long v) { if (w == 4) *(int *)s = (int)v; else *s = v; return s; }
static long igt(const long *s, int w) { return w == 4 ? *(const int *)s : *s; }
static size_t esz(int k) { return (size_t)(KCPLX(k) ? 2 : 1) * (KFLT(k) ? 4 : 8); }
static void *ub(int k, long n) { return calloc((size_t)(n > 0 ? n : 1), esz(k)); }
static double epsk(int k) { return KFLT(k) ? 5.9604644775390625e-08 : EPSD; }
static double sfmk(int k) { return KFLT(k) ? 1.1754943508222875e-38 : SFMIN; }
static void sb_store(int k, void *ab, long ldab, int up, long n, long kd, const cd *A) {
    for (long j = 0; j < n; j++)
        for (long i = (up ? MAX(0, j - kd) : j); i <= (up ? j : MIN(n - 1, j + kd)); i++)
            sel(k, ab, (up ? kd + i - j : i - j) + j * ldab, A[i + j * n]);
}
static void gb_store(int k, void *ab, long ldab, long m, long n, long kl, long ku, long kv, const cd *A) {
    for (long j = 0; j < n; j++)
        for (long i = MAX(0, j - ku); i <= MIN(m - 1, j + kl); i++) sel(k, ab, kv + i - j + j * ldab, A[i + j * m]);
}
/* matriz cheia de um triângulo guardado: simétrica (herm 0) ou hermitiana (herm 1) */
static cd *sy_full(int k, const void *a, long lda, int up, long n, int herm) {
    cd *A = ldm(k, a, lda, n, n);
    if (A) zfull(A, n, n, up, herm);
    return A;
}
static cd *sp_full(int k, const void *ap, int up, long n, int herm) {
    cd *A = pk_load(k, ap, up, n);
    if (A) zfull(A, n, n, up, herm);
    return A;
}
static cd *sbf(int k, const void *ab, long ldab, int up, long n, long kd, int herm) {
    cd *A = sb_load(k, ab, ldab, up, n, kd);
    if (A) zfull(A, n, n, up, herm);
    return A;
}
/* tridiagonal geral (dl, d, du) em cheia */
static cd *gt_full(int k, const void *dl, const void *d, const void *du, long n) {
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long i = 0; i < n; i++) {
        A[i + i * n] = gel(k, d, i);
        if (i + 1 < n) { A[i + 1 + i * n] = gel(k, dl, i); A[i + (i + 1) * n] = gel(k, du, i); }
    }
    return A;
}
/* tridiagonal hermitiana positiva definida: d real, e real (s, d) ou complexo; up: e é a superdiagonal */
static cd *pt_full(int k, const void *d, const void *e, long n, int up) {
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long i = 0; i < n; i++) {
        A[i + i * n] = grl(k, d, i);
        if (i + 1 < n) {
            cd x = KCPLX(k) ? gel(k, e, i) : grl(k, e, i);
            if (up) { A[i + (i + 1) * n] = x; A[i + 1 + i * n] = ccj(x); }
            else { A[i + 1 + i * n] = x; A[i + (i + 1) * n] = ccj(x); }
        }
    }
    return A;
}
/* op(A) explícita (md 0 = N, 1 = T, 2 = C) */
static cd *opfull(int md, long n, const cd *A) {
    cd *M = zal(n * n);
    if (M) for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) M[i + j * n] = zop(A, n, i, j, md);
    return M;
}

/* ---------------------------------------------------------------- refinamento iterativo (xxRFS) */
/* M = op(A) cheia (n x n); B, X (n x nr, ld n); refina X (refina = 1) e calcula ferr/berr como a referência
 * (ITMAX = 5, parada quando berr <= eps ou não cai pela metade); nz = máximo de não nulos por linha + 1 */
static void rfs_core(long n, long nr, const cd *M, const cd *B, cd *X, double *ferr, double *berr, long nz, int refina,
                     double eps, double safmin) {
    double safe1 = nz * safmin, safe2 = safe1 / eps;
    cd *LU = zal(n * n), *Mi = zal(n * n), *r = zal(n);
    double *den = ral(n), *wv = ral(n);
    long *p = lal(n);
    if (!LU || !Mi || !r || !den || !wv || !p) goto fim;
    memcpy(LU, M, sizeof(cd) * (size_t)(n * n));
    int sing = lin_getrf(n, n, LU, n, p) != 0;
    if (!sing) {
        for (long i = 0; i < n; i++) Mi[i + i * n] = 1;
        lin_getrs(0, n, n, LU, n, p, Mi, n);
    }
    for (long j = 0; j < nr; j++) {
        cd *x = &X[j * n];
        const cd *b = &B[j * n];
        double lst = 3;
        int cnt = 1;
        for (;;) {
            for (long i = 0; i < n; i++) {
                cd s = b[i];
                double d = cab1(b[i]);
                for (long l = 0; l < n; l++) { s -= cmul(M[i + l * n], x[l]); d += cab1(M[i + l * n]) * cab1(x[l]); }
                r[i] = s; den[i] = d;
            }
            double s = 0;
            for (long i = 0; i < n; i++) {
                double q = den[i] > safe2 ? cab1(r[i]) / den[i] : (cab1(r[i]) + safe1) / (den[i] + safe1);
                if (q > s) s = q;
            }
            berr[j] = s;
            if (refina && !sing && s > eps && 2 * s <= lst && cnt <= 5) {
                lin_getrs(0, n, 1, LU, n, p, r, n);
                for (long i = 0; i < n; i++) x[i] += r[i];
                lst = s; cnt++;
                continue;
            }
            break;
        }
        /* ferr = || |inv(M)| (|r| + nz eps (|M||x| + |b|)) ||_inf / ||x||_inf */
        for (long i = 0; i < n; i++) wv[i] = den[i] > safe2 ? cab1(r[i]) + nz * eps * den[i] : cab1(r[i]) + nz * eps * den[i] + safe1;
        double fe = 0, xn = 0;
        if (sing) fe = 1.0 / 0.0;
        else
            for (long i = 0; i < n; i++) {
                double s2 = 0;
                for (long l = 0; l < n; l++) s2 += cab(Mi[i + l * n]) * wv[l];
                if (s2 > fe) fe = s2;
            }
        for (long i = 0; i < n; i++) if (cab(x[i]) > xn) xn = cab(x[i]);
        ferr[j] = xn > 0 ? fe / xn : fe;
    }
fim:
    free(LU); free(Mi); free(r); free(den); free(wv); free(p);
}
/* chama rfs_core com os ponteiros do chamador: A cheia (n x n, já op), b/x do usuário */
static void rfs_user(int k, long n, long nr, cd *M, void *pb, long ldb, void *px, long ldx, void *pf, void *pbe, long nz, int refina) {
    cd *B = ldm(k, pb, ldb, n, nr), *X = ldm(k, px, ldx, n, nr);
    double *fe = ral(nr), *be = ral(nr);
    if (B && X && fe && be) {
        rfs_core(n, nr, M, B, X, fe, be, nz, refina, epsk(k), sfmk(k));
        if (refina) stm(k, px, ldx, X, n, nr);
        str_(k, pf, fe, nr); str_(k, pbe, be, nr);
    }
    free(B); free(X); free(fe); free(be);
}
/* xGERFS (trans, n, nrhs, a, lda, af, ldaf, ipiv, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_gerfs(int k, int w, void **a) {
    INF(16);
    int md = mdk(k, CH(0));
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(9), ldx = NI(11);
    CK(md < 0, "GERFS", 1); CK(n < 0, "GERFS", 2); CK(nr < 0, "GERFS", 3); CK(lda < MAX(1, n), "GERFS", 5);
    CK(NI(6) < MAX(1, n), "GERFS", 7); CK(ldb < MAX(1, n), "GERFS", 10); CK(ldx < MAX(1, n), "GERFS", 12);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[12], j, 0); srl(k, a[13], j, 0); } return; }
    cd *A = ldm(k, a[3], lda, n, n), *M = A ? opfull(md, n, A) : 0;
    if (M) rfs_user(k, n, nr, M, a[8], ldb, a[10], ldx, a[12], a[13], n + 1, 1);
    free(A); free(M);
}
/* xGBRFS (trans, n, kl, ku, nrhs, ab, ldab, afb, ldafb, ipiv, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_gbrfs(int k, int w, void **a) {
    INF(18);
    int md = mdk(k, CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), nr = NI(4), ldab = NI(6), ldb = NI(11), ldx = NI(13);
    CK(md < 0, "GBRFS", 1); CK(n < 0, "GBRFS", 2); CK(kl < 0, "GBRFS", 3); CK(ku < 0, "GBRFS", 4); CK(nr < 0, "GBRFS", 5);
    CK(ldab < kl + ku + 1, "GBRFS", 7); CK(NI(8) < 2 * kl + ku + 1, "GBRFS", 9); CK(ldb < MAX(1, n), "GBRFS", 12); CK(ldx < MAX(1, n), "GBRFS", 14);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[14], j, 0); srl(k, a[15], j, 0); } return; }
    cd *A = gb_load(k, a[5], ldab, n, n, kl, ku, ku), *M = A ? opfull(md, n, A) : 0;
    if (M) rfs_user(k, n, nr, M, a[10], ldb, a[12], ldx, a[14], a[15], MIN(n + 1, kl + ku + 2), 1);
    free(A); free(M);
}
/* xGTRFS (trans, n, nrhs, dl, d, du, dlf, df, duf, du2, ipiv, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_gtrfs(int k, int w, void **a) {
    INF(19);
    int md = mdk(k, CH(0));
    long n = NI(1), nr = NI(2), ldb = NI(12), ldx = NI(14);
    CK(md < 0, "GTRFS", 1); CK(n < 0, "GTRFS", 2); CK(nr < 0, "GTRFS", 3); CK(ldb < MAX(1, n), "GTRFS", 13); CK(ldx < MAX(1, n), "GTRFS", 15);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[15], j, 0); srl(k, a[16], j, 0); } return; }
    cd *A = gt_full(k, a[3], a[4], a[5], n), *M = A ? opfull(md, n, A) : 0;
    if (M) rfs_user(k, n, nr, M, a[11], ldb, a[13], ldx, a[15], a[16], 4, 1);
    free(A); free(M);
}
/* xPTRFS real (n, nrhs, d, e, df, ef, b, ldb, x, ldx, ferr, berr, work, info);
 * complexo (uplo, n, nrhs, d, e, df, ef, b, ldb, x, ldx, ferr, berr, work, rwork, info) */
static void g_ptrfs(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? 1 : 0;
    INF(c ? 15 : 13);
    long n = NI(o), nr = NI(o + 1), ldb = NI(o + 7), ldx = NI(o + 9);
    if (c) CK(CH(0) != 'U' && CH(0) != 'L', "PTRFS", 1);
    CK(n < 0, "PTRFS", o + 1); CK(nr < 0, "PTRFS", o + 2); CK(ldb < MAX(1, n), "PTRFS", o + 8); CK(ldx < MAX(1, n), "PTRFS", o + 10);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[o + 10], j, 0); srl(k, a[o + 11], j, 0); } return; }
    cd *M = pt_full(k, a[o + 2], a[o + 3], n, c ? CH(0) == 'U' : 0);
    if (M) rfs_user(k, n, nr, M, a[o + 6], ldb, a[o + 8], ldx, a[o + 10], a[o + 11], 4, 1);
    free(M);
}
/* xPORFS (uplo, n, nrhs, a, lda, af, ldaf, b, ldb, x, ldx, ferr, berr, work, iwork, info) e xSYRFS / xHERFS
 * (uplo, n, nrhs, a, lda, af, ldaf, ipiv, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_syrfs_(int k, int w, void **a, int herm, int piv, const char *nm) {
    int o = piv ? 1 : 0;
    INF(15 + o);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(8 + o), ldx = NI(10 + o);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(NI(6) < MAX(1, n), nm, 7);
    CK(ldb < MAX(1, n), nm, 9 + o); CK(ldx < MAX(1, n), nm, 11 + o);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[11 + o], j, 0); srl(k, a[12 + o], j, 0); } return; }
    cd *M = sy_full(k, a[3], lda, u == 'U', n, herm);
    if (M) rfs_user(k, n, nr, M, a[7 + o], ldb, a[9 + o], ldx, a[11 + o], a[12 + o], n + 1, 1);
    free(M);
}
static void g_porfs(int k, int w, void **a) { g_syrfs_(k, w, a, 1, 0, "PORFS"); }
static void g_syrfs(int k, int w, void **a) { g_syrfs_(k, w, a, 0, 1, "SYRFS"); }
static void g_herfs(int k, int w, void **a) { g_syrfs_(k, w, a, 1, 1, "HERFS"); }
/* xPPRFS (uplo, n, nrhs, ap, afp, b, ldb, x, ldx, ferr, berr, work, iwork, info) e xSPRFS / xHPRFS (uplo, n,
 * nrhs, ap, afp, ipiv, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_sprfs_(int k, int w, void **a, int herm, int piv, const char *nm) {
    int o = piv ? 1 : 0;
    INF(13 + o);
    int u = CH(0);
    long n = NI(1), nr = NI(2), ldb = NI(6 + o), ldx = NI(8 + o);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(ldb < MAX(1, n), nm, 7 + o); CK(ldx < MAX(1, n), nm, 9 + o);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[9 + o], j, 0); srl(k, a[10 + o], j, 0); } return; }
    cd *M = sp_full(k, a[3], u == 'U', n, herm);
    if (M) rfs_user(k, n, nr, M, a[5 + o], ldb, a[7 + o], ldx, a[9 + o], a[10 + o], n + 1, 1);
    free(M);
}
static void g_pprfs(int k, int w, void **a) { g_sprfs_(k, w, a, 1, 0, "PPRFS"); }
static void g_sprfs(int k, int w, void **a) { g_sprfs_(k, w, a, 0, 1, "SPRFS"); }
static void g_hprfs(int k, int w, void **a) { g_sprfs_(k, w, a, 1, 1, "HPRFS"); }
/* xPBRFS (uplo, n, kd, nrhs, ab, ldab, afb, ldafb, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_pbrfs(int k, int w, void **a) {
    INF(16);
    int u = CH(0);
    long n = NI(1), kd = NI(2), nr = NI(3), ldab = NI(5), ldb = NI(9), ldx = NI(11);
    CK(u != 'U' && u != 'L', "PBRFS", 1); CK(n < 0, "PBRFS", 2); CK(kd < 0, "PBRFS", 3); CK(nr < 0, "PBRFS", 4);
    CK(ldab < kd + 1, "PBRFS", 6); CK(NI(7) < kd + 1, "PBRFS", 8); CK(ldb < MAX(1, n), "PBRFS", 10); CK(ldx < MAX(1, n), "PBRFS", 12);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[12], j, 0); srl(k, a[13], j, 0); } return; }
    cd *M = sbf(k, a[4], ldab, u == 'U', n, kd, 1);
    if (M) rfs_user(k, n, nr, M, a[8], ldb, a[10], ldx, a[12], a[13], MIN(n + 1, 2 * kd + 2), 1);
    free(M);
}
/* triangulares: só as cotas (a solução X não muda, como na referência) */
/* xTRRFS (uplo, trans, diag, n, nrhs, a, lda, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_trrfs(int k, int w, void **a) {
    INF(15);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), nr = NI(4), lda = NI(6), ldb = NI(8), ldx = NI(10);
    CK(u != 'U' && u != 'L', "TRRFS", 1); CK(md < 0, "TRRFS", 2); CK(dg != 'N' && dg != 'U', "TRRFS", 3); CK(n < 0, "TRRFS", 4);
    CK(nr < 0, "TRRFS", 5); CK(lda < MAX(1, n), "TRRFS", 7); CK(ldb < MAX(1, n), "TRRFS", 9); CK(ldx < MAX(1, n), "TRRFS", 11);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[11], j, 0); srl(k, a[12], j, 0); } return; }
    cd *T = tr_load(k, a[5], lda, u == 'U', dg == 'U', n, n), *M = T ? opfull(md, n, T) : 0;
    if (M) rfs_user(k, n, nr, M, a[7], ldb, a[9], ldx, a[11], a[12], n + 1, 0);
    free(T); free(M);
}
/* xTPRFS (uplo, trans, diag, n, nrhs, ap, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_tprfs(int k, int w, void **a) {
    INF(14);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), nr = NI(4), ldb = NI(7), ldx = NI(9);
    CK(u != 'U' && u != 'L', "TPRFS", 1); CK(md < 0, "TPRFS", 2); CK(dg != 'N' && dg != 'U', "TPRFS", 3); CK(n < 0, "TPRFS", 4);
    CK(nr < 0, "TPRFS", 5); CK(ldb < MAX(1, n), "TPRFS", 8); CK(ldx < MAX(1, n), "TPRFS", 10);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[10], j, 0); srl(k, a[11], j, 0); } return; }
    cd *T = pk_load(k, a[5], u == 'U', n), *M = 0;
    if (T) { if (dg == 'U') for (long i = 0; i < n; i++) T[i + i * n] = 1; M = opfull(md, n, T); }
    if (M) rfs_user(k, n, nr, M, a[6], ldb, a[8], ldx, a[10], a[11], n + 1, 0);
    free(T); free(M);
}
/* xTBRFS (uplo, trans, diag, n, kd, nrhs, ab, ldab, b, ldb, x, ldx, ferr, berr, work, iwork, info) */
static void g_tbrfs(int k, int w, void **a) {
    INF(16);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), kd = NI(4), nr = NI(5), ldab = NI(7), ldb = NI(9), ldx = NI(11);
    CK(u != 'U' && u != 'L', "TBRFS", 1); CK(md < 0, "TBRFS", 2); CK(dg != 'N' && dg != 'U', "TBRFS", 3); CK(n < 0, "TBRFS", 4);
    CK(kd < 0, "TBRFS", 5); CK(nr < 0, "TBRFS", 6); CK(ldab < kd + 1, "TBRFS", 8); CK(ldb < MAX(1, n), "TBRFS", 10); CK(ldx < MAX(1, n), "TBRFS", 12);
    if (n == 0 || nr == 0) { for (long j = 0; j < nr; j++) { srl(k, a[12], j, 0); srl(k, a[13], j, 0); } return; }
    cd *T = sb_load(k, a[6], ldab, u == 'U', n, kd), *M = 0;
    if (T) { if (dg == 'U') for (long i = 0; i < n; i++) T[i + i * n] = 1; M = opfull(md, n, T); }
    if (M) rfs_user(k, n, nr, M, a[8], ldb, a[10], ldx, a[12], a[13], kd + 2, 0);
    free(T); free(M);
}

/* ---------------------------------------------------------------- drivers especialistas (xxSVX) */
/* parte comum depois da fatoração: M = op(A) já equilibrada (cheia), B do usuário escalado por bs (ou 0),
 * X = solução refinada, escalada por xs (ou 0) e ferr dividido por fdiv; rcond exato de A na norma 1 de op(A).
 * Devolve n + 1 se rcond < eps (info da referência), 0 senão. */
static long svx_tail(int k, long n, long nr, const cd *M, void *pb, long ldb, const double *bs, void *px, long ldx,
                     const double *xs, double fdiv, void *prc, void *pf, void *pbe, long nz) {
    cd *B = ldm(k, pb, ldb, n, nr), *X = zal(n * nr), *LU = zal(n * n);
    double *fe = ral(nr), *be = ral(nr), rc = 0;
    long *p = lal(n), r = 0;
    if (!B || !X || !LU || !fe || !be || !p) goto fim;
    if (bs) {   /* B sai escalada, como na referência */
        for (long j = 0; j < nr; j++) for (long i = 0; i < n; i++) B[i + j * n] = csc(bs[i], B[i + j * n]);
        stm(k, pb, ldb, B, n, nr);
    }
    memcpy(X, B, sizeof(cd) * (size_t)(n * nr));
    memcpy(LU, M, sizeof(cd) * (size_t)(n * n));
    if (lin_getrf(n, n, LU, n, p) == 0) {
        lin_getrs(0, n, nr, LU, n, p, X, n);
        cd *Mi = zal(n * n);
        if (Mi) {
            for (long i = 0; i < n; i++) Mi[i + i * n] = 1;
            lin_getrs(0, n, n, LU, n, p, Mi, n);
            double an = nrm_full(1, n, n, M, n), ai = nrm_full(1, n, n, Mi, n);
            rc = (an > 0 && ai > 0) ? 1 / an / ai : 0;
            free(Mi);
        }
    }
    rfs_core(n, nr, M, B, X, fe, be, nz, 1, epsk(k), sfmk(k));
    if (xs) for (long j = 0; j < nr; j++) for (long i = 0; i < n; i++) X[i + j * n] = csc(xs[i], X[i + j * n]);
    for (long j = 0; j < nr; j++) fe[j] /= fdiv;
    stm(k, px, ldx, X, n, nr);
    str_(k, pf, fe, nr); str_(k, pbe, be, nr);
    srl(k, prc, 0, rc);
    if (rc < epsk(k)) r = n + 1;
fim:
    free(B); free(X); free(LU); free(fe); free(be); free(p);
    return r;
}
/* crescimento recíproco de pivô (como a referência): max|A(:, 0:ncol-1)| / max|U(0:ncol-1, 0:ncol-1)|, U = triângulo
 * superior do fator LU (n x n, ld n); 1 se U é nula */
static double rpvgrw(long n, long ncol, const cd *A, const cd *U) {
    double am = 0, um = 0;
    for (long j = 0; j < ncol; j++) {
        for (long i = 0; i < n; i++) if (cab(A[i + j * n]) > am) am = cab(A[i + j * n]);
        for (long i = 0; i <= j; i++) if (cab(U[i + j * n]) > um) um = cab(U[i + j * n]);
    }
    return um == 0 ? 1 : am / um;
}
static void ex_minmax(const double *v, long n, double *mn, double *mx) {
    *mn = 1.0 / 0.0; *mx = 0;
    for (long i = 0; i < n; i++) { if (v[i] < *mn) *mn = v[i]; if (v[i] > *mx) *mx = v[i]; }
    if (n == 0) *mn = 1;
}
/* xGESVX (fact, trans, n, nrhs, a, lda, af, ldaf, ipiv, equed, r, c, b, ldb, x, ldx, rcond, ferr, berr, work,
 * iwork|rwork, info) e xGBSVX (fact, trans, n, kl, ku, nrhs, ab, ldab, afb, ldafb, ipiv, equed, r, c, b, ldb, x,
 * ldx, rcond, ferr, berr, work, iwork|rwork, info): band = 1 */
static void g_gesvx_(int k, int w, void **a, int band) {
    int o = band ? 2 : 0;
    INF(21 + o);
    const char *nm = band ? "GBSVX" : "GESVX";
    int fa = CH(0), md = mdk(k, CH(1));
    long n = NI(2), kl = band ? NI(3) : 0, ku = band ? NI(4) : 0, nr = NI(3 + o), lda = NI(5 + o), ldaf = NI(7 + o);
    long ldb = NI(13 + o), ldx = NI(15 + o);
    char *eq = (char *)a[9 + o];
    CK(fa != 'F' && fa != 'N' && fa != 'E', nm, 1); CK(md < 0, nm, 2); CK(n < 0, nm, 3);
    if (band) { CK(kl < 0, nm, 4); CK(ku < 0, nm, 5); }
    CK(nr < 0, nm, 4 + o);
    if (band) { CK(lda < kl + ku + 1, nm, 8); CK(ldaf < 2 * kl + ku + 1, nm, 10); }
    else { CK(lda < MAX(1, n), nm, 6); CK(ldaf < MAX(1, n), nm, 8); }
    CK(ldb < MAX(1, n), nm, 14 + o); CK(ldx < MAX(1, n), nm, 16 + o);
    int e = fa == 'F' ? upc(eq) : 'N';
    if (fa == 'F') CK(e != 'N' && e != 'R' && e != 'C' && e != 'B', nm, 10 + o);
    void *wrk = KCPLX(k) ? a[20 + o] : a[19 + o];   /* rpvgrw: work(1) real, rwork(1) complexo */
    if (n == 0) { srl(k, a[16 + o], 0, 1); srl(k, wrk, 0, 1); for (long j = 0; j < nr; j++) { srl(k, a[17 + o], j, 0); srl(k, a[18 + o], j, 0); } return; }
    cd *A = band ? gb_load(k, a[4 + o], lda, n, n, kl, ku, ku) : ldm(k, a[4], lda, n, n);
    double *R = ral(n), *C = ral(n), rc = 1, cc = 1, am = 0;
    if (!A || !R || !C) goto fim;
    if (fa == 'F') {
        if (e == 'R' || e == 'B') { for (long i = 0; i < n; i++) R[i] = grl(k, a[10 + o], i); double mn, mx; ex_minmax(R, n, &mn, &mx); rc = mx > 0 ? mn / mx : 0; }
        if (e == 'C' || e == 'B') { for (long i = 0; i < n; i++) C[i] = grl(k, a[11 + o], i); double mn, mx; ex_minmax(C, n, &mn, &mx); cc = mx > 0 ? mn / mx : 0; }
    } else if (fa == 'E') {
        long r0 = lin_geequ(n, n, A, n, R, C, &rc, &cc, &am, 0, KFLT(k));
        if (r0 == 0) {
            e = lin_laqge(n, n, A, n, R, C, rc, cc, am, KFLT(k));
            if (e != 'N') { if (band) gb_store(k, a[4 + o], lda, n, n, kl, ku, ku, A); else stm(k, a[4], lda, A, n, n); }
        }
        *eq = (char)e;
        str_(k, a[10 + o], R, n); str_(k, a[11 + o], C, n);
    } else *eq = 'N';
    int re = e == 'R' || e == 'B', ce = e == 'C' || e == 'B';
    if (fa != 'F') {   /* AF = fator da família */
        long inf = 0;
        if (band) {
            for (long j = 0; j < n; j++) for (long i = 0; i < 2 * kl + ku + 1; i++) sel(k, a[8], i + j * ldaf, 0);
            gb_store(k, a[8], ldaf, n, n, kl, ku, kl + ku, A);
            void *b[8] = {a[2], a[2], a[3], a[4], a[8], a[9], a[10], ipt(&inf, w, 0)};
            g_gbtrf(k, w, b);
        } else {
            stm(k, a[6], ldaf, A, n, n);
            void *b[6] = {a[2], a[2], a[6], a[7], a[8], ipt(&inf, w, 0)};
            g_getrf(k, w, b);
        }
        long r = igt(&inf, w);
        if (r > 0) {   /* singular: rcond = 0 e o crescimento das r primeiras colunas */
            cd *U = band ? 0 : ldm(k, a[6], ldaf, n, n);
            if (band) { U = zal(n * n); if (U) for (long j = 0; j < n; j++) for (long i = MAX(0, j - kl - ku); i <= j; i++) U[i + j * n] = gel(k, a[8], kl + ku + i - j + j * ldaf); }
            srl(k, wrk, 0, U ? rpvgrw(n, r, A, U) : 0);
            srl(k, a[16 + o], 0, 0);
            free(U);
            is(info, 0, r);
            goto fim;
        }
    }
    {
        cd *U = 0;
        if (band) { U = zal(n * n); if (U) for (long j = 0; j < n; j++) for (long i = MAX(0, j - kl - ku); i <= j; i++) U[i + j * n] = gel(k, a[8], kl + ku + i - j + j * ldaf); }
        else U = ldm(k, a[6], ldaf, n, n);
        srl(k, wrk, 0, U ? rpvgrw(n, n, A, U) : 1);
        free(U);
    }
    cd *M = opfull(md, n, A);
    if (M) {
        int nt = md == 0;
        long r = svx_tail(k, n, nr, M, a[12 + o], ldb, nt ? (re ? R : 0) : (ce ? C : 0), a[14 + o], ldx, nt ? (ce ? C : 0) : (re ? R : 0),
                          nt ? (ce ? cc : 1) : (re ? rc : 1), a[16 + o], a[17 + o], a[18 + o], band ? MIN(n + 1, kl + ku + 2) : n + 1);
        is(info, 0, r);
        free(M);
    }
fim:
    free(A); free(R); free(C);
}
static void g_gesvx(int k, int w, void **a) { g_gesvx_(k, w, a, 0); }
static void g_gbsvx(int k, int w, void **a) { g_gesvx_(k, w, a, 1); }
/* xGTSVX (fact, trans, n, nrhs, dl, d, du, dlf, df, duf, du2, ipiv, b, ldb, x, ldx, rcond, ferr, berr, work,
 * iwork|rwork, info) */
static void g_gtsvx(int k, int w, void **a) {
    INF(21);
    int fa = CH(0), md = mdk(k, CH(1));
    long n = NI(2), nr = NI(3), ldb = NI(13), ldx = NI(15);
    CK(fa != 'F' && fa != 'N', "GTSVX", 1); CK(md < 0, "GTSVX", 2); CK(n < 0, "GTSVX", 3); CK(nr < 0, "GTSVX", 4);
    CK(ldb < MAX(1, n), "GTSVX", 14); CK(ldx < MAX(1, n), "GTSVX", 16);
    if (n == 0) { srl(k, a[16], 0, 1); return; }
    if (fa == 'N') {
        size_t es = esz(k);
        memcpy(a[8], a[5], es * (size_t)n);
        if (n > 1) { memcpy(a[7], a[4], es * (size_t)(n - 1)); memcpy(a[9], a[6], es * (size_t)(n - 1)); }
        long inf = 0;
        void *b[7] = {a[2], a[7], a[8], a[9], a[10], a[11], ipt(&inf, w, 0)};
        g_gttrf(k, w, b);
        long r = igt(&inf, w);
        if (r > 0) { srl(k, a[16], 0, 0); is(info, 0, r); return; }
    }
    cd *A = gt_full(k, a[4], a[5], a[6], n), *M = A ? opfull(md, n, A) : 0;
    if (M) is(info, 0, svx_tail(k, n, nr, M, a[12], ldb, 0, a[14], ldx, 0, 1, a[16], a[17], a[18], 4));
    free(A); free(M);
}
/* xPTSVX (fact, n, nrhs, d, e, df, ef, b, ldb, x, ldx, rcond, ferr, berr, work, [rwork,] info) */
static void g_ptsvx(int k, int w, void **a) {
    INF(KCPLX(k) ? 16 : 15);
    int fa = CH(0);
    long n = NI(1), nr = NI(2), ldb = NI(8), ldx = NI(10);
    CK(fa != 'F' && fa != 'N', "PTSVX", 1); CK(n < 0, "PTSVX", 2); CK(nr < 0, "PTSVX", 3); CK(ldb < MAX(1, n), "PTSVX", 9); CK(ldx < MAX(1, n), "PTSVX", 11);
    if (n == 0) { srl(k, a[11], 0, 1); return; }
    if (fa == 'N') {
        memcpy(a[5], a[3], (KFLT(k) ? 4 : 8) * (size_t)n);
        if (n > 1) memcpy(a[6], a[4], esz(k) * (size_t)(n - 1));
        long inf = 0;
        void *b[4] = {a[1], a[5], a[6], ipt(&inf, w, 0)};
        g_pttrf(k, w, b);
        long r = igt(&inf, w);
        if (r > 0) { srl(k, a[11], 0, 0); is(info, 0, r); return; }
    }
    cd *M = pt_full(k, a[3], a[4], n, 0);
    if (M) is(info, 0, svx_tail(k, n, nr, M, a[7], ldb, 0, a[9], ldx, 0, 1, a[11], a[12], a[13], 4));
    free(M);
}
/* simétricas/hermitianas positivas definidas: xPOSVX (fact, uplo, n, nrhs, a, lda, af, ldaf, equed, s, b, ldb, x,
 * ldx, rcond, ferr, berr, work, iwork|rwork, info), xPPSVX (fact, uplo, n, nrhs, ap, afp, equed, s, b, ldb, x,
 * ldx, rcond, ferr, berr, work, iwork|rwork, info), xPBSVX (fact, uplo, n, kd, nrhs, ab, ldab, afb, ldafb, equed,
 * s, b, ldb, x, ldx, rcond, ferr, berr, work, iwork|rwork, info). forma: 0 = cheia, 1 = empacotada, 2 = banda */
static void g_posvx_(int k, int w, void **a, int fm) {
    /* índices: nrhs, A, lda, AF, ldaf, equed, s, b, ldb, x, ldx, rcond, ferr, berr, info */
    int ix[15];
    static const int I0[15] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 19};
    static const int I1[15] = {3, 4, -1, 5, -1, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17};
    static const int I2[15] = {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 20};
    for (int i = 0; i < 15; i++) ix[i] = fm == 0 ? I0[i] : fm == 1 ? I1[i] : I2[i];
    INF(ix[14]);
    const char *nm = fm == 0 ? "POSVX" : fm == 1 ? "PPSVX" : "PBSVX";
    int fa = CH(0), u = CH(1), up = u == 'U';
    long n = NI(2), kd = fm == 2 ? NI(3) : 0, nr = NI(ix[0]), ldb = NI(ix[8]), ldx = NI(ix[10]);
    long lda = ix[2] >= 0 ? NI(ix[2]) : 0, ldaf = ix[4] >= 0 ? NI(ix[4]) : 0;
    char *eq = (char *)a[ix[5]];
    CK(fa != 'F' && fa != 'N' && fa != 'E', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3);
    if (fm == 2) CK(kd < 0, nm, 4);
    CK(nr < 0, nm, ix[0] + 1);
    if (fm == 0) { CK(lda < MAX(1, n), nm, 6); CK(ldaf < MAX(1, n), nm, 8); }
    if (fm == 2) { CK(lda < kd + 1, nm, 7); CK(ldaf < kd + 1, nm, 9); }
    CK(ldb < MAX(1, n), nm, ix[8] + 1); CK(ldx < MAX(1, n), nm, ix[10] + 1);
    int e = fa == 'F' ? upc(eq) : 'N';
    if (fa == 'F') CK(e != 'N' && e != 'Y', nm, ix[5] + 1);
    if (n == 0) { srl(k, a[ix[11]], 0, 1); return; }
    cd *A = fm == 0 ? sy_full(k, a[ix[1]], lda, up, n, 1) : fm == 1 ? sp_full(k, a[ix[1]], up, n, 1) : sbf(k, a[ix[1]], lda, up, n, kd, 1);
    double *S = ral(n), sc = 1, am = 0;
    if (!A || !S) goto fim;
    if (fa == 'F' && e == 'Y') {
        for (long i = 0; i < n; i++) S[i] = grl(k, a[ix[6]], i);
        double mn, mx; ex_minmax(S, n, &mn, &mx); sc = mx > 0 ? mn / mx : 0;
    } else if (fa == 'E') {
        if (lin_poequ(n, A, n, S, &sc, &am, 0) == 0) {
            e = lin_laqsy(1, n, A, n, S, sc, am, KFLT(k));
            if (e == 'Y') {
                zfull(A, n, n, 1, 1);
                if (fm == 0) st_tri(k, a[ix[1]], lda, A, n, up);
                else if (fm == 1) pk_store(k, a[ix[1]], up, n, A);
                else sb_store(k, a[ix[1]], lda, up, n, kd, A);
            }
        }
        *eq = (char)e;
        str_(k, a[ix[6]], S, n);
    } else *eq = 'N';
    if (fa != 'F') {
        long inf = 0;
        if (fm == 0) { st_tri(k, a[ix[3]], ldaf, A, n, up); void *b[5] = {a[1], a[2], a[ix[3]], a[ix[4]], ipt(&inf, w, 0)}; g_potrf(k, w, b); }
        else if (fm == 1) { pk_store(k, a[ix[3]], up, n, A); void *b[4] = {a[1], a[2], a[ix[3]], ipt(&inf, w, 0)}; g_pptrf(k, w, b); }
        else { sb_store(k, a[ix[3]], ldaf, up, n, kd, A); void *b[6] = {a[1], a[2], a[3], a[ix[3]], a[ix[4]], ipt(&inf, w, 0)}; g_pbtrf(k, w, b); }
        long r = igt(&inf, w);
        if (r > 0) { srl(k, a[ix[11]], 0, 0); is(info, 0, r); goto fim; }
    }
    {
        int y = e == 'Y';
        is(info, 0, svx_tail(k, n, nr, A, a[ix[7]], ldb, y ? S : 0, a[ix[9]], ldx, y ? S : 0, y ? sc : 1, a[ix[11]], a[ix[12]], a[ix[13]],
                             fm == 2 ? MIN(n + 1, 2 * kd + 2) : n + 1));
    }
fim:
    free(A); free(S);
}
static void g_posvx(int k, int w, void **a) { g_posvx_(k, w, a, 0); }
static void g_ppsvx(int k, int w, void **a) { g_posvx_(k, w, a, 1); }
static void g_pbsvx(int k, int w, void **a) { g_posvx_(k, w, a, 2); }
/* indefinidas: xSYSVX / xHESVX (fact, uplo, n, nrhs, a, lda, af, ldaf, ipiv, b, ldb, x, ldx, rcond, ferr, berr,
 * work, lwork, iwork|rwork, info); xSPSVX / xHPSVX (fact, uplo, n, nrhs, ap, afp, ipiv, b, ldb, x, ldx, rcond,
 * ferr, berr, work, iwork|rwork, info) */
static void g_sysvx_(int k, int w, void **a, int herm, int pk) {
    int o = pk ? -2 : 0;
    INF(pk ? 16 : 19);
    const char *nm = pk ? (herm ? "HPSVX" : "SPSVX") : (herm ? "HESVX" : "SYSVX");
    int fa = CH(0), u = CH(1), up = u == 'U';
    long n = NI(2), nr = NI(3), ldb = NI(10 + o), ldx = NI(12 + o);
    CK(fa != 'F' && fa != 'N', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(nr < 0, nm, 4);
    if (!pk) { CK(NI(5) < MAX(1, n), nm, 6); CK(NI(7) < MAX(1, n), nm, 8); }
    CK(ldb < MAX(1, n), nm, 11 + o); CK(ldx < MAX(1, n), nm, 13 + o);
    if (!pk) { long lw = NI(17); if (la_qry(k, a[16], lw, MAX(1, 3 * n) * 32)) return; }
    if (n == 0) { srl(k, a[13 + o], 0, 1); return; }
    cd *A = pk ? sp_full(k, a[4], up, n, herm) : sy_full(k, a[4], NI(5), up, n, herm);
    if (!A) return;
    if (fa == 'N') {
        long inf = 0;
        if (pk) {
            memcpy(a[5], a[4], esz(k) * (size_t)(n * (n + 1) / 2));
            void *b[5] = {a[1], a[2], a[5], a[6], ipt(&inf, w, 0)};
            if (herm) g_hptrf(k, w, b); else g_sptrf(k, w, b);
        } else {
            cd *T = ldm(k, a[4], NI(5), n, n);
            if (T) { st_tri(k, a[6], NI(7), T, n, up); free(T); }
            long lw1 = 0;
            void *b[8] = {a[1], a[2], a[6], a[7], a[8], a[16], ipt(&lw1, w, MAX(1, n)), ipt(&inf, w, 0)};
            if (herm) g_hetrf(k, w, b); else g_sytrf(k, w, b);
        }
        long r = igt(&inf, w);
        if (r > 0) { srl(k, a[13 + o], 0, 0); is(info, 0, r); free(A); return; }
    }
    is(info, 0, svx_tail(k, n, nr, A, a[9 + o], ldb, 0, a[11 + o], ldx, 0, 1, a[13 + o], a[14 + o], a[15 + o], n + 1));
    free(A);
}
static void g_sysvx(int k, int w, void **a) { g_sysvx_(k, w, a, 0, 0); }
static void g_hesvx(int k, int w, void **a) { g_sysvx_(k, w, a, 1, 0); }
static void g_spsvx(int k, int w, void **a) { g_sysvx_(k, w, a, 0, 1); }
static void g_hpsvx(int k, int w, void **a) { g_sysvx_(k, w, a, 1, 1); }

/* ---------------------------------------------------------------- variantes "_2stage" */
/* mesmas listas de argumentos de xSYEV, xSYEVD, xSYEVR, xSYEVX, xSYGV (e as hermitianas) */
static void g_syev2(int k, int w, void **a) { g_syev(k, w, a); }
static void g_syevd2(int k, int w, void **a) { g_syevd(k, w, a); }
static void g_syevr2(int k, int w, void **a) { g_syevr(k, w, a); }
static void g_syevx2(int k, int w, void **a) { g_syevx(k, w, a); }
static void g_sygv2(int k, int w, void **a) { g_sygv(k, w, a); }
/* xSBEV_2STAGE (jobz, uplo, n, kd, ab, ldab, w, z, ldz, work, lwork, [rwork,] info): xSBEV sem lwork */
static void g_sbev2(int k, int w, void **a) {
    int c = KCPLX(k);
    long lw = NI(10), n = NI(2);
    if (lw == -1) { wq(k, a[9], MAX(1, (c ? 1 : 3) * n) + n * 32); is(VI(c ? 12 : 11), 0, 0); return; }
    void *b[12];
    for (int i = 0; i < 10; i++) b[i] = a[i];
    if (c) { b[10] = a[11]; b[11] = a[12]; } else b[10] = a[11];
    g_sbev(k, w, b);
}
static void g_sbevd2(int k, int w, void **a) { g_sbevd(k, w, a); }
/* xSYTRD_2STAGE (vect, uplo, n, a, lda, d, e, tau, hous2, lhous2, work, lwork, info): a referência só aceita
 * vect = 'N'; aqui a redução é a de um estágio (xSYTD2), os refletores ficam em A/tau como em xSYTRD e hous2
 * (sem uso fora da segunda etapa) sai zerado */
static void g_sytrd2(int k, int w, void **a) {
    INF(12);
    const char *nm = NOMEOU("SYTRD_2STAGE", "HETRD_2STAGE");
    int u = CH(1);
    long n = NI(2), lda = NI(4), lh = NI(9), lw = NI(11);
    CK(CH(0) != 'N' && CH(0) != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    if (lh == -1 || lw == -1) { wq(k, a[8], MAX(1, 4 * n)); wq(k, a[10], MAX(1, n * 32)); return; }
    if (n == 0) { wq(k, a[10], 1); return; }
    for (long i = 0; i < lh; i++) sel(k, a[8], i, 0);
    long inf = 0;
    void *b[8] = {a[1], a[2], a[3], a[4], a[5], a[6], a[7], ipt(&inf, w, 0)};
    g_sytd2(k, w, b);
    is(info, 0, igt(&inf, w));
    wq(k, a[10], MAX(1, n * 32));
}
/* xSYTRD_SB2ST (stage1, vect, uplo, n, kd, ab, ldab, d, e, hous, lhous, work, lwork, info): banda ->
 * tridiagonal (só d e e; a referência também só devolve d, e com vect = 'N') */
static void g_sb2st(int k, int w, void **a) {
    INF(13);
    const char *nm = NOMEOU("SYTRD_SB2ST", "HETRD_HB2ST");
    int u = CH(2);
    long n = NI(3), kd = NI(4), ldab = NI(6), lh = NI(10), lw = NI(12);
    CK(CH(0) != 'N' && CH(0) != 'Y', nm, 1); CK(CH(1) != 'N' && CH(1) != 'V', nm, 2); CK(u != 'U' && u != 'L', nm, 3);
    CK(n < 0, nm, 4); CK(kd < 0, nm, 5); CK(ldab < kd + 1, nm, 7);
    if (lh == -1 || lw == -1) { wq(k, a[9], MAX(1, 4 * n)); wq(k, a[11], MAX(1, 4 * n)); return; }
    if (n == 0) return;
    cd *A = sbf(k, a[5], ldab, u == 'U', n, kd, 1);
    double *d = ral(n), *e = ral(n);
    cd *tau = zal(n);
    if (A && d && e && tau) {
        eig_hetd2(u == 'U', n, A, d, e, tau);
        str_(k, a[7], d, n); str_(k, a[8], e, n - 1);
    }
    for (long i = 0; i < lh; i++) sel(k, a[9], i, 0);
    free(A); free(d); free(e); free(tau);
}

/* ---------------------------------------------------------------- banda: xPBSTF, xLAQSB, xSBGV*, xSBEVX, xSPGVX */
/* Cholesky "dividido" de uma hermitiana positiva definida em banda (xPBSTF): B = S^H S, S com as linhas 0..m-1
 * triangulares superiores e as linhas m..n-1 inferiores, m = (n + kd) / 2. A é a cheia (ld n). */
static long pb_stf(int up, long n, long kd, cd *A) {
    long m = (n + kd) / 2;
#define S_(i, j) A[(long)(i) + (long)(j) * n]
    if (up) {
        for (long j = n - 1; j >= m; j--) {
            double ajj = CR(S_(j, j));
            if (ajj <= 0) { S_(j, j) = ajj; return j + 1; }
            ajj = sqrt(ajj); S_(j, j) = ajj;
            long km = MIN(j, kd);
            for (long i = j - km; i < j; i++) S_(i, j) = csc(1 / ajj, S_(i, j));
            for (long q = j - km; q < j; q++) for (long p = j - km; p <= q; p++) S_(p, q) -= cmul(S_(p, j), ccj(S_(q, j)));
        }
        for (long j = 0; j < m; j++) {
            double ajj = CR(S_(j, j));
            if (ajj <= 0) { S_(j, j) = ajj; return j + 1; }
            ajj = sqrt(ajj); S_(j, j) = ajj;
            long km = MIN(kd, m - 1 - j);
            for (long i = j + 1; i <= j + km; i++) S_(j, i) = csc(1 / ajj, S_(j, i));
            for (long q = j + 1; q <= j + km; q++) for (long p = j + 1; p <= q; p++) S_(p, q) -= cmul(ccj(S_(j, p)), S_(j, q));
        }
    } else {
        for (long j = n - 1; j >= m; j--) {
            double ajj = CR(S_(j, j));
            if (ajj <= 0) { S_(j, j) = ajj; return j + 1; }
            ajj = sqrt(ajj); S_(j, j) = ajj;
            long km = MIN(j, kd);
            for (long i = j - km; i < j; i++) S_(j, i) = csc(1 / ajj, S_(j, i));
            for (long q = j - km; q < j; q++) for (long p = q; p < j; p++) S_(p, q) -= cmul(ccj(S_(j, p)), S_(j, q));
        }
        for (long j = 0; j < m; j++) {
            double ajj = CR(S_(j, j));
            if (ajj <= 0) { S_(j, j) = ajj; return j + 1; }
            ajj = sqrt(ajj); S_(j, j) = ajj;
            long km = MIN(kd, m - 1 - j);
            for (long i = j + 1; i <= j + km; i++) S_(i, j) = csc(1 / ajj, S_(i, j));
            for (long q = j + 1; q <= j + km; q++) for (long p = q; p <= j + km; p++) S_(p, q) -= cmul(S_(p, j), ccj(S_(q, j)));
        }
    }
#undef S_
    return 0;
}
/* xPBSTF (uplo, n, kd, ab, ldab, info) */
static void g_pbstf(int k, int w, void **a) {
    INF(5);
    int u = CH(0);
    long n = NI(1), kd = NI(2), ldab = NI(4);
    CK(u != 'U' && u != 'L', "PBSTF", 1); CK(n < 0, "PBSTF", 2); CK(kd < 0, "PBSTF", 3); CK(ldab < kd + 1, "PBSTF", 5);
    if (n == 0) return;
    cd *A = sb_load(k, a[3], ldab, u == 'U', n, kd);
    if (!A) return;
    is(info, 0, pb_stf(u == 'U', n, kd, A));
    sb_store(k, a[3], ldab, u == 'U', n, kd, A);
    free(A);
}
/* xLAQSB / xLAQHB (uplo, n, kd, ab, ldab, s, scond, amax, equed) */
static void g_laqsb(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long n = NI(1), kd = NI(2), ldab = NI(4);
    if (n <= 0) { *(char *)a[8] = 'N'; return; }
    cd *A = sb_load(k, a[3], ldab, up, n, kd);
    double *s = ldr(k, a[5], n);
    if (A && s) {
        char e = lin_laqsy(up, n, A, n, s, NR(6), NR(7), KFLT(k));
        *(char *)a[8] = e;
        if (e == 'Y') sb_store(k, a[3], ldab, up, n, kd, A);
    }
    free(A); free(s);
}
/* problema generalizado em banda: A x = l B x. Os autovalores e vetores (Z^H B Z = I) saem da forma cheia
 * (xHEGV); BB sai com o fator dividido de xPBSTF, como na referência. info > n: B não é positiva definida. */
static long sbg_core(int k, int up, long n, long ka, long kb, void *ab, long ldab, void *bb, long ldbb, int vec, cd **Zo, double *wv) {
    cd *A = sbf(k, ab, ldab, up, n, ka, 1), *B = sbf(k, bb, ldbb, up, n, kb, 1), *S = sb_load(k, bb, ldbb, up, n, kb);
    long r = -1;
    if (A && B && S) {
        long rs = pb_stf(up, n, kb, S);
        if (rs) r = n + rs;
        else {
            sb_store(k, bb, ldbb, up, n, kb, S);
            r = eig_hegv(1, vec, 1, n, A, n, B, n, wv);
            if (r > 0 && r <= n) { /* não converge */ }
            if (r == 0 && Zo) { *Zo = A; A = 0; }
        }
    }
    free(A); free(B); free(S);
    return r;
}
/* xSBGV (jobz, uplo, n, ka, kb, ab, ldab, bb, ldbb, w, z, ldz, work, [rwork,] info) e xSBGVD (..., z, ldz, work,
 * lwork, [rwork, lrwork,] iwork, liwork, info) */
static void g_sbgv_(int k, int w, void **a, int dd) {
    int c = KCPLX(k);
    INF(dd ? (c ? 18 : 16) : (c ? 14 : 13));
    const char *nm = dd ? NOMEOU("SBGVD", "HBGVD") : NOMEOU("SBGV", "HBGV");
    int jz = CH(0), u = CH(1);
    long n = NI(2), ka = NI(3), kb = NI(4), ldab = NI(6), ldbb = NI(8), ldz = NI(11);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(ka < 0, nm, 4);
    CK(kb < 0 || kb > ka, nm, 5); CK(ldab < ka + 1, nm, 7); CK(ldbb < kb + 1, nm, 9); CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 12);
    if (dd) {
        long lw = NI(13), liw = NI(c ? 17 : 15), lrw = c ? NI(15) : 0;
        if (lw == -1 || liw == -1 || lrw == -1) {
            int v = jz == 'V';
            if (c) { wq(k, a[12], v ? 2 * n * n : n); srl(k, a[14], 0, v ? 1 + 5 * n + 2 * n * n : n); }
            else wq(k, a[12], v ? 1 + 5 * n + 2 * n * n : 2 * n);
            is(VI(c ? 16 : 14), 0, v ? 3 + 5 * n : 1);
            return;
        }
    }
    if (n == 0) return;
    double *wv = ral(n);
    cd *Z = 0;
    if (!wv) return;
    long r = sbg_core(k, u == 'U', n, ka, kb, a[5], ldab, a[7], ldbb, jz == 'V', &Z, wv);
    is(info, 0, r < 0 ? 0 : r);
    if (r == 0) { str_(k, a[9], wv, n); if (jz == 'V' && Z) stm(k, a[10], ldz, Z, n, n); }
    free(Z); free(wv);
}
static void g_sbgv(int k, int w, void **a) { g_sbgv_(k, w, a, 0); }
static void g_sbgvd(int k, int w, void **a) { g_sbgv_(k, w, a, 1); }
/* xSBGVX real (jobz, range, uplo, n, ka, kb, ab, ldab, bb, ldbb, q, ldq, vl, vu, il, iu, abstol, m, w, z, ldz,
 * work, iwork, ifail, info); complexo (..., z, ldz, work, rwork, iwork, ifail, info). Q sai com a matriz Z de
 * todos os autovetores (Q^H A Q diagonal, logo tridiagonal; Q^H B Q = I), uma redução válida. */
static void g_sbgvx(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 25 : 24);
    const char *nm = NOMEOU("SBGVX", "HBGVX");
    int jz = CH(0), rg = CH(1), u = CH(2);
    long n = NI(3), ka = NI(4), kb = NI(5), ldab = NI(7), ldbb = NI(9), ldq = NI(11), il = NI(14), iu = NI(15), ldz = NI(20);
    double vl = NR(12), vu = NR(13);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 2); CK(u != 'U' && u != 'L', nm, 3);
    CK(n < 0, nm, 4); CK(ka < 0, nm, 5); CK(kb < 0 || kb > ka, nm, 6); CK(ldab < ka + 1, nm, 8); CK(ldbb < kb + 1, nm, 10);
    CK(ldq < 1 || (jz == 'V' && ldq < n), nm, 12);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 14);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 15); CK(iu < MIN(n, il) || iu > n, nm, 16); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 21);
    is(VI(17), 0, 0);
    if (n == 0) return;
    double *wv = ral(n);
    cd *Z = 0;
    if (!wv) return;
    long r = sbg_core(k, u == 'U', n, ka, kb, a[6], ldab, a[8], ldbb, 1, &Z, wv);
    is(info, 0, r < 0 ? 0 : r);
    if (r == 0 && Z) {
        if (jz == 'V') stm(k, a[10], ldq, Z, n, n);
        sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? Z : 0, a[17], a[18], jz == 'V' ? a[19] : 0, ldz, 0, jz == 'V' ? a[c ? 24 : 23] : 0);
    }
    free(Z); free(wv);
}
/* xSBEVX / xHBEVX (jobz, range, uplo, n, kd, ab, ldab, q, ldq, vl, vu, il, iu, abstol, m, w, z, ldz, work,
 * [rwork,] iwork, ifail, info) e as "_2STAGE" (com lwork depois de work). Q como em xSBGVX. */
static void g_sbevx_(int k, int w, void **a, int st2) {
    int c = KCPLX(k), o = st2 ? 1 : 0;
    INF((c ? 22 : 21) + o);
    const char *nm = NOMEOU("SBEVX", "HBEVX");
    int jz = CH(0), rg = CH(1), u = CH(2);
    long n = NI(3), kd = NI(4), ldab = NI(6), ldq = NI(8), il = NI(11), iu = NI(12), ldz = NI(17);
    double vl = NR(9), vu = NR(10);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 2); CK(u != 'U' && u != 'L', nm, 3);
    CK(n < 0, nm, 4); CK(kd < 0, nm, 5); CK(ldab < kd + 1, nm, 7); CK(ldq < 1 || (jz == 'V' && ldq < n), nm, 9);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 11);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 12); CK(iu < MIN(n, il) || iu > n, nm, 13); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 18);
    if (st2 && la_qry(k, a[18], NI(19), MAX(1, 7 * n) + n * 32)) return;
    is(VI(14), 0, 0);
    if (n == 0) return;
    cd *A = sbf(k, a[5], ldab, u == 'U', n, kd, 1);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(1, 1, n, A, n, wv);
        is(info, 0, r);
        if (!r) {
            if (jz == 'V') stm(k, a[7], ldq, A, n, n);
            sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? A : 0, a[14], a[15], jz == 'V' ? a[16] : 0, ldz, 0,
                    jz == 'V' ? a[(c ? 21 : 20) + o] : 0);
        }
    }
    free(A); free(wv);
}
static void g_sbevx(int k, int w, void **a) { g_sbevx_(k, w, a, 0); }
static void g_sbevx2(int k, int w, void **a) { g_sbevx_(k, w, a, 1); }
/* xSPGVX real (itype, jobz, range, uplo, n, ap, bp, vl, vu, il, iu, abstol, m, w, z, ldz, work, iwork, ifail,
 * info); xHPGVX (..., work, rwork, iwork, ifail, info). BP sai com o Cholesky de xPPTRF. */
static void g_spgvx(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 20 : 19);
    const char *nm = NOMEOU("SPGVX", "HPGVX");
    long it = NI(0), n = NI(4), il = NI(9), iu = NI(10), ldz = NI(15);
    int jz = CH(1), rg = CH(2), u = CH(3), up = u == 'U';
    double vl = NR(7), vu = NR(8);
    CK(it < 1 || it > 3, nm, 1); CK(jz != 'N' && jz != 'V', nm, 2); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 3);
    CK(u != 'U' && u != 'L', nm, 4); CK(n < 0, nm, 5);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 9);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 10); CK(iu < MIN(n, il) || iu > n, nm, 11); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 16);
    is(VI(12), 0, 0);
    if (n == 0) return;
    cd *A = pk_load(k, a[5], up, n), *B = pk_load(k, a[6], up, n);
    double *wv = ral(n);
    if (A && B && wv) {
        long r = eig_hegv((int)it, jz == 'V', up, n, A, n, B, n, wv);
        is(info, 0, r);
        pk_store(k, a[6], up, n, B);
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? A : 0, a[12], a[13], jz == 'V' ? a[14] : 0, ldz, 0, jz == 'V' ? a[c ? 19 : 18] : 0);
    }
    free(A); free(B); free(wv);
}

/* ---------------------------------------------------------------- formato RFP (empacotado retangular) */
/* posição do elemento (i, j) do triângulo (up: i <= j; lo: i >= j) no vetor RFP de ordem n; cj = 1 se o valor
 * guardado é o conjugado (só complexo). TRANSR = 'N': matriz (n + 1) x n/2 (n par) ou n x (n + 1)/2 (ímpar);
 * TRANSR = 'T'/'C': a transposta (conjugada) dessa. */
static long rfp_ix(long n, int tr, int up, long i, long j, int *cj) {
    long r, c, ld;
    int t = 0;
    if (n % 2 == 0) {
        long kk = n / 2;
        ld = n + 1;
        if (up) { if (j >= kk) { r = i; c = j - kk; } else { r = kk + 1 + j; c = i; t = 1; } }
        else { if (j < kk) { r = i + 1; c = j; } else { r = j - kk; c = i - kk; t = 1; } }
        if (tr) { long x = r; r = c; c = x; ld = kk; t ^= 1; }
    } else {
        long n1 = n / 2, n2 = n - n1;
        ld = n;
        if (up) { if (j >= n1) { r = i; c = j - n1; } else { r = n1 + 1 + j; c = i; t = 1; } }
        else { if (j < n2) { r = i; c = j; } else { r = j - n2; c = i - n1; t = 1; } }
        if (tr) { long x = r; r = c; c = x; ld = n2; t ^= 1; }
    }
    *cj = t;
    return r + c * ld;
}
static cd *rf_load(int k, const void *arf, int tr, int up, long n) {
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) {
            int cj;
            cd v = gel(k, arf, rfp_ix(n, tr, up, i, j, &cj));
            A[i + j * n] = (cj && KCPLX(k)) ? ccj(v) : v;
        }
    return A;
}
static void rf_store(int k, void *arf, int tr, int up, long n, const cd *A) {
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) {
            int cj;
            long p = rfp_ix(n, tr, up, i, j, &cj);
            sel(k, arf, p, (cj && KCPLX(k)) ? ccj(A[i + j * n]) : A[i + j * n]);
        }
}
static int tr_ok(int k, int c) { return c == 'N' || c == (KCPLX(k) ? 'C' : 'T'); }
/* xTRTTF (transr, uplo, n, a, lda, arf, info) */
static void g_trttf(int k, int w, void **a) {
    INF(6);
    int t = CH(0), u = CH(1);
    long n = NI(2), lda = NI(4);
    CK(!tr_ok(k, t), "TRTTF", 1); CK(u != 'U' && u != 'L', "TRTTF", 2); CK(n < 0, "TRTTF", 3); CK(lda < MAX(1, n), "TRTTF", 5);
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n);
    if (A) rf_store(k, a[5], t != 'N', u == 'U', n, A);
    free(A);
}
/* xTFTTR (transr, uplo, n, arf, a, lda, info) */
static void g_tfttr(int k, int w, void **a) {
    INF(6);
    int t = CH(0), u = CH(1);
    long n = NI(2), lda = NI(5);
    CK(!tr_ok(k, t), "TFTTR", 1); CK(u != 'U' && u != 'L', "TFTTR", 2); CK(n < 0, "TFTTR", 3); CK(lda < MAX(1, n), "TFTTR", 6);
    if (n == 0) return;
    cd *A = rf_load(k, a[3], t != 'N', u == 'U', n);
    if (A) st_tri(k, a[4], lda, A, n, u == 'U');
    free(A);
}
/* xTPTTF (transr, uplo, n, ap, arf, info) e xTFTTP (transr, uplo, n, arf, ap, info) */
static void g_tpttf(int k, int w, void **a) {
    INF(5);
    int t = CH(0), u = CH(1);
    long n = NI(2);
    CK(!tr_ok(k, t), "TPTTF", 1); CK(u != 'U' && u != 'L', "TPTTF", 2); CK(n < 0, "TPTTF", 3);
    if (n == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n);
    if (A) rf_store(k, a[4], t != 'N', u == 'U', n, A);
    free(A);
}
static void g_tfttp(int k, int w, void **a) {
    INF(5);
    int t = CH(0), u = CH(1);
    long n = NI(2);
    CK(!tr_ok(k, t), "TFTTP", 1); CK(u != 'U' && u != 'L', "TFTTP", 2); CK(n < 0, "TFTTP", 3);
    if (n == 0) return;
    cd *A = rf_load(k, a[3], t != 'N', u == 'U', n);
    if (A) pk_store(k, a[4], u == 'U', n, A);
    free(A);
}
/* xTRTTP (uplo, n, a, lda, ap, info) e xTPTTR (uplo, n, ap, a, lda, info) */
static void g_trttp(int k, int w, void **a) {
    INF(5);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', "TRTTP", 1); CK(n < 0, "TRTTP", 2); CK(lda < MAX(1, n), "TRTTP", 4);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    if (A) pk_store(k, a[4], u == 'U', n, A);
    free(A);
}
static void g_tpttr(int k, int w, void **a) {
    INF(5);
    int u = CH(0);
    long n = NI(1), lda = NI(4);
    CK(u != 'U' && u != 'L', "TPTTR", 1); CK(n < 0, "TPTTR", 2); CK(lda < MAX(1, n), "TPTTR", 5);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], u == 'U', n);
    if (A) st_tri(k, a[3], lda, A, n, u == 'U');
    free(A);
}
/* xPFTRF (transr, uplo, n, a, info) */
static void g_pftrf(int k, int w, void **a) {
    INF(4);
    int t = CH(0), u = CH(1);
    long n = NI(2);
    CK(!tr_ok(k, t), "PFTRF", 1); CK(u != 'U' && u != 'L', "PFTRF", 2); CK(n < 0, "PFTRF", 3);
    if (n == 0) return;
    cd *A = rf_load(k, a[3], t != 'N', u == 'U', n);
    if (!A) return;
    is(info, 0, lin_potrf(u == 'U', n, A, n));
    rf_store(k, a[3], t != 'N', u == 'U', n, A);
    free(A);
}
/* xPFTRS (transr, uplo, n, nrhs, a, b, ldb, info) */
static void g_pftrs(int k, int w, void **a) {
    INF(7);
    int t = CH(0), u = CH(1);
    long n = NI(2), nr = NI(3), ldb = NI(6);
    CK(!tr_ok(k, t), "PFTRS", 1); CK(u != 'U' && u != 'L', "PFTRS", 2); CK(n < 0, "PFTRS", 3); CK(nr < 0, "PFTRS", 4); CK(ldb < MAX(1, n), "PFTRS", 7);
    if (n == 0 || nr == 0) return;
    cd *A = rf_load(k, a[4], t != 'N', u == 'U', n), *B = ldm(k, a[5], ldb, n, nr);
    if (A && B) { lin_potrs(u == 'U', n, nr, A, n, B, n); stm(k, a[5], ldb, B, n, nr); }
    free(A); free(B);
}
/* xPFTRI (transr, uplo, n, a, info): inversa a partir do Cholesky */
static void g_pftri(int k, int w, void **a) {
    INF(4);
    int t = CH(0), u = CH(1);
    long n = NI(2);
    CK(!tr_ok(k, t), "PFTRI", 1); CK(u != 'U' && u != 'L', "PFTRI", 2); CK(n < 0, "PFTRI", 3);
    if (n == 0) return;
    cd *A = rf_load(k, a[3], t != 'N', u == 'U', n);
    if (!A) return;
    long r = lin_potri(u == 'U', n, A, n);
    is(info, 0, r);
    if (!r) rf_store(k, a[3], t != 'N', u == 'U', n, A);
    free(A);
}
/* xTFTRI (transr, uplo, diag, n, a, info) */
static void g_tftri(int k, int w, void **a) {
    INF(5);
    int t = CH(0), u = CH(1), dg = CH(2);
    long n = NI(3);
    CK(!tr_ok(k, t), "TFTRI", 1); CK(u != 'U' && u != 'L', "TFTRI", 2); CK(dg != 'N' && dg != 'U', "TFTRI", 3); CK(n < 0, "TFTRI", 4);
    if (n == 0) return;
    cd *A = rf_load(k, a[4], t != 'N', u == 'U', n);
    if (!A) return;
    long r = lin_trtri(u == 'U', dg == 'U', n, A, n);
    is(info, 0, r);
    if (!r) {
        if (dg == 'U') {   /* a diagonal guardada não é tocada */
            cd *O = rf_load(k, a[4], t != 'N', u == 'U', n);
            if (O) { for (long i = 0; i < n; i++) A[i + i * n] = O[i + i * n]; free(O); }
        }
        rf_store(k, a[4], t != 'N', u == 'U', n, A);
    }
    free(A);
}
/* xTFSM (transr, side, uplo, trans, diag, m, n, alpha, a, b, ldb): B = alpha op(A)^-1 B ou alpha B op(A)^-1 */
static void g_tfsm(int k, int w, void **a) {
    int t = CH(0), left = CH(1) == 'L', u = CH(2), md = mdk(k, CH(3)), unit = CH(4) == 'U';
    long m = NI(5), n = NI(6), ldb = NI(10);
    int bad = !tr_ok(k, t) ? 1 : (CH(1) != 'L' && CH(1) != 'R') ? 2 : (u != 'U' && u != 'L') ? 3 : md < 0 ? 4 :
              (CH(4) != 'N' && CH(4) != 'U') ? 5 : m < 0 ? 6 : n < 0 ? 7 : ldb < MAX(1, m) ? 11 : 0;
    if (bad) { char nm[8] = {"SDCZ"[k], 'T', 'F', 'S', 'M', 0}; int p = bad; mbl_xerbla_32(nm, &p); return; }
    if (m == 0 || n == 0) return;
    long q = left ? m : n;
    cd al = NC(7);
    cd *B = ldm(k, a[9], ldb, m, n), *A = 0;
    if (!B) return;
    if (cz(al)) { for (long i = 0; i < m * n; i++) B[i] = 0; stm(k, a[9], ldb, B, m, n); free(B); return; }
    A = rf_load(k, a[8], t != 'N', u == 'U', q);
    if (A) {
        for (long i = 0; i < m * n; i++) B[i] = cmul(al, B[i]);
        if (left) ztrsm_l(u == 'U', md, unit, m, n, A, q, B, m); else ztrsm_r(u == 'U', md, unit, m, n, A, q, B, m);
        stm(k, a[9], ldb, B, m, n);
    }
    free(A); free(B);
}
/* xSFRK / xHFRK (transr, uplo, trans, n, k, alpha, a, lda, beta, c): C = alpha A A^H + beta C (trans = 'N') ou
 * alpha A^H A + beta C; C em RFP, alpha e beta reais */
static void g_sfrk(int k, int w, void **a) {
    int t = CH(0), u = CH(1), tn = CH(2) == 'N';
    long n = NI(3), kk = NI(4), lda = NI(7);
    int bad = !tr_ok(k, t) ? 1 : (u != 'U' && u != 'L') ? 2 : (CH(2) != 'N' && CH(2) != (KCPLX(k) ? 'C' : 'T')) ? 3 : n < 0 ? 4 :
              kk < 0 ? 5 : lda < MAX(1, tn ? n : kk) ? 8 : 0;
    if (bad) { char nm[8] = {"SDCZ"[k], KCPLX(k) ? 'H' : 'S', 'F', 'R', 'K', 0}; int p = bad; mbl_xerbla_32(nm, &p); return; }
    double al = grl(k, a[5], 0), be = grl(k, a[8], 0);
    if (n == 0 || ((al == 0 || kk == 0) && be == 1)) return;
    long ar = tn ? n : kk, ac = tn ? kk : n;
    cd *C = rf_load(k, a[9], t != 'N', u == 'U', n), *A = ldm(k, a[6], lda, ar, ac);
    if (C && A) {
        for (long j = 0; j < n; j++)
            for (long i = (u == 'U' ? 0 : j); i <= (u == 'U' ? j : n - 1); i++) {
                cd s = 0;
                for (long l = 0; l < kk; l++)
                    s += tn ? cmul(A[i + l * ar], ccj(A[j + l * ar])) : cmul(ccj(A[l + i * ar]), A[l + j * ar]);
                cd c0 = be == 0 ? 0 : csc(be, C[i + j * n]);
                C[i + j * n] = c0 + csc(al, s);
                if (i == j && KCPLX(k)) C[i + j * n] = CM(CR(C[i + j * n]), 0);
            }
        rf_store(k, a[9], t != 'N', u == 'U', n, C);
    }
    free(C); free(A);
}
/* xLANSF / xLANHF (norm, transr, uplo, n, a, work) */
static double g_lansf(int k, int w, void **a) {
    long n = NI(3);
    if (n <= 0) return 0;
    cd *A = rf_load(k, a[4], CH(1) != 'N', CH(2) == 'U', n);
    double v = A ? sym_norm((const char *)a[0], n, A, CH(2) == 'U', KCPLX(k)) : 0;
    free(A);
    return v;
}
