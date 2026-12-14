/*
 * mOS — LAPACK (accelerate_lapackref.c): entradas genéricas. Cada g_<rotina>(k, w, a) recebe o tipo (K_S, K_D,
 * K_C, K_Z), a largura dos inteiros do chamador (4 = interface clássica e $NEWLAPACK, 8 = $NEWLAPACK$ILP64) e os
 * argumentos Fortran (todos ponteiros) na ordem da referência. As funções tipadas que chamam estas estão em
 * accelerate_lapackref_w.h (geradas a partir do lapack.h do SDK: só a contagem e o tipo de retorno).
 * Código original do mOS (MIT).
 */

#define NI(i) ig((iv){a[i], w}, 0)
#define VI(i) ((iv){a[i], w})
#define NR(i) grl(k, a[i], 0)
#define NC(i) gel(k, a[i], 0)
#define CH(i) upc((const char *)a[i])
#define INF(i) iv info = VI(i); is(info, 0, 0)
#define XE(nm, pos) do { la_xe(k, nm, pos, info); return; } while (0)
#define CK(c, nm, pos) do { if (c) XE(nm, pos); } while (0)
#define CK0(c, nm, pos) do { if (c) { la_xe(k, nm, pos, info); return 0; } } while (0)
#define RN(r, c) (KCPLX(k) ? (c) : (r))
#define NOMEOU(r, c) (KCPLX(k) ? (c) : (r))

static void la_xe(int k, const char *b, long pos, iv info) {
    char nm[32];
    int p = (int)pos;
    size_t i = 0;
    nm[0] = "SDCZ"[k];
    while (b[i] && i < sizeof nm - 2) { nm[i + 1] = b[i]; i++; }
    nm[i + 1] = 0;
    is(info, 0, -pos);
    mbl_xerbla_32(nm, &p);
}
/* lwork = -1: devolve o tamanho em work[0] */
static int la_qry(int k, void *work, long lw, double n) {
    if (lw != -1) return 0;
    wq(k, work, n > 1 ? n : 1);
    return 1;
}
static long *ldpiv(iv p, long n) {
    long *r = lal(n);
    if (r && p.p) for (long i = 0; i < n; i++) r[i] = ig(p, i);
    return r;
}
static void stpiv(iv p, const long *r, long n) { if (r) for (long i = 0; i < n; i++) is(p, i, r[i]); }
static int mdof(int c) { return c == 'N' ? 0 : c == 'T' ? 1 : c == 'C' ? 2 : -1; }
/* T real vira transposta (C = T para real) */
static int mdk(int k, int c) { int m = mdof(c); if (m == 2 && !KCPLX(k)) m = 1; return m; }

/* empacotada (xSP/xHP/xTP/xPP) <-> cheia */
static long pk_ix(int up, long n, long i, long j) {
    return up ? i + j * (j + 1) / 2 : (i - j) + j * (2 * n - j + 1) / 2;
}
static cd *pk_load(int k, const void *ap, int up, long n) {
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) A[i + j * n] = gel(k, ap, pk_ix(up, n, i, j));
    return A;
}
static void pk_store(int k, void *ap, int up, long n, const cd *A) {
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) sel(k, ap, pk_ix(up, n, i, j), A[i + j * n]);
}
/* banda simétrica/triangular (kd) <-> cheia; geral (kl, ku, deslocamento kv) */
static cd *sb_load(int k, const void *ab, long ldab, int up, long n, long kd) {
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long j = 0; j < n; j++)
        for (long i = (up ? MAX(0, j - kd) : j); i <= (up ? j : MIN(n - 1, j + kd)); i++)
            A[i + j * n] = gel(k, ab, (up ? kd + i - j : i - j) + j * ldab);
    return A;
}
static cd *gb_load(int k, const void *ab, long ldab, long m, long n, long kl, long ku, long kv) {
    cd *A = zal(m * n);
    if (!A) return 0;
    for (long j = 0; j < n; j++)
        for (long i = MAX(0, j - ku); i <= MIN(m - 1, j + kl); i++) A[i + j * m] = gel(k, ab, kv + i - j + j * ldab);
    return A;
}
/* triângulo m x n de A em matriz cheia (o resto zero; unit: diagonal 1) */
static cd *tr_load(int k, const void *a, long lda, int up, int unit, long m, long n) {
    cd *T = zal(m * n);
    if (!T) return 0;
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            if (up ? i > j : i < j) continue;
            T[i + j * m] = (unit && i == j) ? 1 : gel(k, a, i + j * lda);
        }
    return T;
}

/* ================================================================ auxiliares */
static double g_lamch(int k, int w, void **a) { (void)w; return la_lamch((const char *)a[0], KFLT(k)); }
static double g_lapy2(int k, int w, void **a) { (void)w; return la_lapy2(NR(0), NR(1)); }
static double g_lapy3(int k, int w, void **a) { (void)w; return la_lapy3(NR(0), NR(1), NR(2)); }
static void g_labad(int k, int w, void **a) { (void)k; (void)w; (void)a; /* IEEE: nada a fazer (como a referência) */ }
static long g_isnan(int k, int w, void **a) { (void)w; double x = NR(0); return x != x; }
static long g_laisnan(int k, int w, void **a) { (void)w; return NR(0) != NR(1); }
/* xLADIV real: p + iq = (a + ib) / (c + id) */
static void g_ladiv_r(int k, int w, void **a) {
    (void)w;
    cd r = cdv(CM(NR(0), NR(1)), CM(NR(2), NR(3)));
    srl(k, a[4], 0, CR(r)); srl(k, a[5], 0, CI(r));
}
/* cladiv/zladiv: retorno complexo pelo ponteiro escondido */
static void g_ladiv_c(int k, int w, void **a) { (void)w; sel(k, a[0], 0, cdv(gel(k, a[1], 0), gel(k, a[2], 0))); }
static double g_lamc3(int k, int w, void **a) { (void)w; return NR(0) + NR(1); }
static void g_lamc1(int k, int w, void **a) {
    is(VI(0), 0, 2); is(VI(1), 0, KFLT(k) ? 24 : 53); is(VI(2), 0, 1); is(VI(3), 0, 1);
}
static void g_lamc2(int k, int w, void **a) {
    int f = KFLT(k);
    is(VI(0), 0, 2); is(VI(1), 0, f ? 24 : 53); is(VI(2), 0, 1);
    srl(k, a[3], 0, la_lamch("E", f)); is(VI(4), 0, (long)la_lamch("M", f));
    srl(k, a[5], 0, la_lamch("U", f)); is(VI(6), 0, (long)la_lamch("L", f)); srl(k, a[7], 0, la_lamch("O", f));
}
static void g_lamc4(int k, int w, void **a) { is(VI(0), 0, (long)la_lamch("M", KFLT(k))); }
static void g_lamc5(int k, int w, void **a) {
    int f = KFLT(k);
    is(VI(4), 0, (long)la_lamch("L", f)); srl(k, a[5], 0, la_lamch("O", f));
}
static void g_lacpy(int k, int w, void **a) {
    int up = uplo3((const char *)a[0]);
    long m = NI(1), n = NI(2), lda = NI(4), ldb = NI(6);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            if (up == 1 && i > j) continue;
            if (up == 0 && i < j) continue;
            sel(k, a[5], i + j * ldb, gel(k, a[3], i + j * lda));
        }
}
static void g_laset(int k, int w, void **a) {
    int up = uplo3((const char *)a[0]);
    long m = NI(1), n = NI(2), lda = NI(6);
    cd al = NC(3), be = NC(4);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            if (up == 1 && i > j) continue;
            if (up == 0 && i < j) continue;
            sel(k, a[5], i + j * lda, i == j ? be : al);
        }
}
static void g_laswp(int k, int w, void **a) {
    long n = NI(0), lda = NI(2), k1 = NI(3), k2 = NI(4), incx = NI(6);
    if (n <= 0 || k1 > k2 || incx == 0) return;
    iv piv = VI(5);
    long rows = k2, ix = incx > 0 ? k1 - 1 : (k1 - 1) + (k1 - k2) * incx;
    for (long t = 0; t <= k2 - k1; t++, ix += incx) { long p = ig(piv, ix); if (p > rows) rows = p; }
    cd *A = ldm(k, a[1], lda, rows, n);
    if (!A) return;
    z_laswp(n, A, rows, k1 - 1, k2 - 1, piv, incx);
    stm(k, a[1], lda, A, rows, n);
    free(A);
}
/* xLASSQ: scale^2 sumsq = soma |x|^2 + scale_in^2 sumsq_in */
static void g_lassq(int k, int w, void **a) {
    long n = NI(0), inc = NI(2);
    double scale = grl(k, a[3], 0), ssq = grl(k, a[4], 0);
    if (scale != scale || ssq != ssq) return;
    if (ssq == 0) scale = 1;
    if (scale == 0) { scale = 1; ssq = 0; }
    long ix = inc > 0 ? 0 : (1 - n) * inc;
    for (long i = 0; i < n; i++, ix += inc) {
        cd x = gel(k, a[1], ix);
        double p[2] = {CR(x), CI(x)};
        for (int t = 0; t < (KCPLX(k) ? 2 : 1); t++) {
            double v = fabs(p[t]);
            if (v != 0 || v != v) {
                if (scale < v) { ssq = 1 + ssq * (scale / v) * (scale / v); scale = v; }
                else ssq += (v / scale) * (v / scale);
            }
        }
    }
    srl(k, a[3], 0, scale); srl(k, a[4], 0, ssq);
}
static void g_combssq(int k, int w, void **a) {
    (void)w;
    double s1 = grl(k, a[0], 0), q1 = grl(k, a[0], 1), s2 = grl(k, a[1], 0), q2 = grl(k, a[1], 1);
    if (s1 >= s2) { if (s1 != 0) q1 += (s2 / s1) * (s2 / s1) * q2; else q1 += q2; }
    else { q1 = q2 + (s1 / s2) * (s1 / s2) * q1; s1 = s2; }
    srl(k, a[0], 0, s1); srl(k, a[0], 1, q1);
}
static double nrm_of(const char *c, long m, long n, const cd *A, long lda) {
    int nk = nkind(c);
    if (nk < 0) return 0;
    return nrm_full(nk, m, n, A, lda);
}
static double g_lange(int k, int w, void **a) {
    long m = NI(1), n = NI(2), lda = NI(4);
    if (MIN(m, n) <= 0) return 0;
    cd *A = ldm(k, a[3], lda, m, n);
    double v = A ? nrm_of((const char *)a[0], m, n, A, m) : 0;
    free(A);
    return v;
}
static double sym_norm(const char *c, long n, cd *A, int up, int herm) {
    zfull(A, n, n, up, herm);
    return nrm_of(c, n, n, A, n);
}
static double g_lansy(int k, int w, void **a) {
    long n = NI(2), lda = NI(4);
    if (n <= 0) return 0;
    cd *A = ldm(k, a[3], lda, n, n);
    double v = A ? sym_norm((const char *)a[0], n, A, CH(1) == 'U', 0) : 0;
    free(A);
    return v;
}
static double g_lanhe(int k, int w, void **a) {
    long n = NI(2), lda = NI(4);
    if (n <= 0) return 0;
    cd *A = ldm(k, a[3], lda, n, n);
    double v = A ? sym_norm((const char *)a[0], n, A, CH(1) == 'U', 1) : 0;
    free(A);
    return v;
}
static double g_lantr(int k, int w, void **a) {
    long m = NI(3), n = NI(4), lda = NI(6);
    if (MIN(m, n) <= 0) return 0;
    cd *T = tr_load(k, a[5], lda, CH(1) == 'U', CH(2) == 'U', m, n);
    double v = T ? nrm_of((const char *)a[0], m, n, T, m) : 0;
    free(T);
    return v;
}
static double g_langt(int k, int w, void **a) {
    long n = NI(1);
    if (n <= 0) return 0;
    cd *dl = ldv(k, a[2], n - 1), *d = ldv(k, a[3], n), *du = ldv(k, a[4], n - 1);
    double v = (dl && d && du) ? nrm_tri(nkind((const char *)a[0]) < 0 ? 0 : nkind((const char *)a[0]), n, dl, d, du) : 0;
    free(dl); free(d); free(du);
    return v;
}
/* xLANST (real: d, e) e xLANHT (d real, e complexo) */
static double g_lanst(int k, int w, void **a) {
    long n = NI(1);
    if (n <= 0) return 0;
    cd *d = zal(n), *e = zal(n), *ec = zal(n);
    for (long i = 0; i < n; i++) d[i] = grl(k, a[2], i);
    for (long i = 0; i < n - 1; i++) { e[i] = KCPLX(k) ? gel(k, a[3], i) : grl(k, a[3], i); ec[i] = ccj(e[i]); }
    double v = nrm_tri(nkind((const char *)a[0]) < 0 ? 0 : nkind((const char *)a[0]), n, e, d, ec);
    free(d); free(e); free(ec);
    return v;
}
static double g_lansp_(int k, int w, void **a, int herm) {
    long n = NI(2);
    if (n <= 0) return 0;
    cd *A = pk_load(k, a[3], CH(1) == 'U', n);
    double v = A ? sym_norm((const char *)a[0], n, A, CH(1) == 'U', herm) : 0;
    free(A);
    return v;
}
static double g_lansp(int k, int w, void **a) { return g_lansp_(k, w, a, 0); }
static double g_lanhp(int k, int w, void **a) { return g_lansp_(k, w, a, 1); }
static double g_lantp(int k, int w, void **a) {
    long n = NI(3);
    int up = CH(1) == 'U';
    if (n <= 0) return 0;
    cd *A = pk_load(k, a[4], up, n);
    if (!A) return 0;
    if (CH(2) == 'U') for (long i = 0; i < n; i++) A[i + i * n] = 1;
    double v = nrm_of((const char *)a[0], n, n, A, n);
    free(A);
    return v;
}
static double g_langb(int k, int w, void **a) {
    long n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5);
    if (n <= 0) return 0;
    cd *A = gb_load(k, a[4], ldab, n, n, kl, ku, ku);
    double v = A ? nrm_of((const char *)a[0], n, n, A, n) : 0;
    free(A);
    return v;
}
static double g_lansb_(int k, int w, void **a, int herm) {
    long n = NI(2), kd = NI(3), ldab = NI(5);
    int up = CH(1) == 'U';
    if (n <= 0) return 0;
    cd *A = sb_load(k, a[4], ldab, up, n, kd);
    double v = A ? sym_norm((const char *)a[0], n, A, up, herm) : 0;
    free(A);
    return v;
}
static double g_lansb(int k, int w, void **a) { return g_lansb_(k, w, a, 0); }
static double g_lanhb(int k, int w, void **a) { return g_lansb_(k, w, a, 1); }
static double g_lantb(int k, int w, void **a) {
    long n = NI(3), kd = NI(4), ldab = NI(6);
    int up = CH(1) == 'U';
    if (n <= 0) return 0;
    cd *A = sb_load(k, a[5], ldab, up, n, kd);
    if (!A) return 0;
    if (CH(2) == 'U') for (long i = 0; i < n; i++) A[i + i * n] = 1;
    double v = nrm_of((const char *)a[0], n, n, A, n);
    free(A);
    return v;
}
static double g_lanhs(int k, int w, void **a) {
    long n = NI(1), lda = NI(3);
    if (n <= 0) return 0;
    cd *A = zal(n * n);
    if (!A) return 0;
    for (long j = 0; j < n; j++) for (long i = 0; i <= MIN(n - 1, j + 1); i++) A[i + j * n] = gel(k, a[2], i + j * lda);
    double v = nrm_of((const char *)a[0], n, n, A, n);
    free(A);
    return v;
}
static void g_lacgv(int k, int w, void **a) {
    long n = NI(0), inc = NI(2);
    long ix = inc > 0 ? 0 : (1 - n) * inc;
    for (long i = 0; i < n; i++, ix += inc) sel(k, a[1], ix, ccj(gel(k, a[1], ix)));
}
static void g_lacp2(int k, int w, void **a) {
    int up = uplo3((const char *)a[0]);
    long m = NI(1), n = NI(2), lda = NI(4), ldb = NI(6);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            if (up == 1 && i > j) continue;
            if (up == 0 && i < j) continue;
            sel(k, a[5], i + j * ldb, CM(grl(k, a[3], i + j * lda), 0));
        }
}
/* xLACRM: C = A B, A complexa m x n, B real n x n; xLARCM: C = A B, A real m x m, B complexa m x n */
static void g_lacrm(int k, int w, void **a) {
    long m = NI(0), n = NI(1), lda = NI(3), ldb = NI(5), ldc = NI(7);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            cd s = 0;
            for (long l = 0; l < n; l++) s += csc(grl(k, a[4], l + j * ldb), gel(k, a[2], i + l * lda));
            sel(k, a[6], i + j * ldc, s);
        }
}
static void g_larcm(int k, int w, void **a) {
    long m = NI(0), n = NI(1), lda = NI(3), ldb = NI(5), ldc = NI(7);
    cd *C = zal(m * n);
    if (!C) return;
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            cd s = 0;
            for (long l = 0; l < m; l++) s += csc(grl(k, a[2], i + l * lda), gel(k, a[4], l + j * ldb));
            C[i + j * m] = s;
        }
    stm(k, a[6], ldc, C, m, n);
    free(C);
}
static void g_lascl(int k, int w, void **a) {
    INF(9);
    int ty = CH(0);
    long kl = NI(1), ku = NI(2), m = NI(5), n = NI(6), lda = NI(8);
    double cf = NR(3), ct = NR(4);
    CK(!(ty == 'G' || ty == 'L' || ty == 'U' || ty == 'H' || ty == 'B' || ty == 'Q' || ty == 'Z'), "LASCL", 1);
    CK(cf == 0 || cf != cf, "LASCL", 4);
    CK(ct != ct, "LASCL", 5);
    CK(m < 0, "LASCL", 6);
    CK(n < 0, "LASCL", 7);
    if (m == 0 || n == 0) return;
    long rows = (ty == 'B' || ty == 'Q' || ty == 'Z') ? lda : m;
    cd *A = ldm(k, a[7], lda, rows, n);
    if (!A) return;
    z_lascl(ty, kl, ku, cf, ct, m, n, A, rows);
    stm(k, a[7], lda, A, rows, n);
    free(A);
}
static void g_larfg(int k, int w, void **a) {
    long n = NI(0), inc = NI(3);
    if (n <= 1) { sel(k, a[4], 0, 0); return; }
    long ai = inc < 0 ? -inc : inc;
    cd *x = zal(n), al = NC(1);
    for (long i = 0; i < n - 1; i++) x[i] = gel(k, a[2], i * ai);
    cd t = z_larfg(n, &al, x, 1);
    for (long i = 0; i < n - 1; i++) sel(k, a[2], i * ai, x[i]);
    sel(k, a[1], 0, al); sel(k, a[4], 0, t);
    free(x);
}
/* v de passo incv (negativo: do fim para o começo, como em Fortran) */
static cd *ld_inc(int k, const void *v, long n, long inc) {
    cd *x = zal(n);
    if (!x) return 0;
    long ix = inc > 0 ? 0 : (1 - n) * inc;
    for (long i = 0; i < n; i++, ix += inc) x[i] = gel(k, v, ix);
    return x;
}
static void g_larf(int k, int w, void **a) {
    int left = CH(0) == 'L';
    long m = NI(1), n = NI(2), inc = NI(4), ldc = NI(7);
    long lv = left ? m : n;
    if (m <= 0 || n <= 0) return;
    cd *v = ld_inc(k, a[3], lv, inc), *C = ldm(k, a[6], ldc, m, n), t = NC(5);
    if (v && C) {
        if (left) larf_l(m, n, v, 1, t, C, m); else larf_r(m, n, v, 1, t, C, m);
        stm(k, a[6], ldc, C, m, n);
    }
    free(v); free(C);
}
static void g_larfx(int k, int w, void **a) {
    int left = CH(0) == 'L';
    long m = NI(1), n = NI(2), ldc = NI(6);
    if (m <= 0 || n <= 0) return;
    cd *v = ldv(k, a[3], left ? m : n), *C = ldm(k, a[5], ldc, m, n), t = NC(4);
    if (v && C) {
        if (left) larf_l(m, n, v, 1, t, C, m); else larf_r(m, n, v, 1, t, C, m);
        stm(k, a[5], ldc, C, m, n);
    }
    free(v); free(C);
}
static void g_larft(int k, int w, void **a) {
    int fwd = CH(0) == 'F', col = CH(1) == 'C';
    long n = NI(2), kk = NI(3), ldvv = NI(5), ldt = NI(8);
    if (n <= 0 || kk <= 0) return;
    cd *V = col ? ldm(k, a[4], ldvv, n, kk) : ldm(k, a[4], ldvv, kk, n), *tau = ldv(k, a[6], kk), *T = ldm(k, a[7], ldt, kk, kk);
    if (V && tau && T) {
        z_larft(fwd, col, n, kk, V, col ? n : kk, tau, T, kk);
        for (long j = 0; j < kk; j++)
            for (long i = 0; i < kk; i++) {
                if (fwd ? i > j : i < j) continue;
                sel(k, a[7], i + j * ldt, T[i + j * kk]);
            }
    }
    free(V); free(tau); free(T);
}
static void g_larfb(int k, int w, void **a) {
    int left = CH(0) == 'L', tr = CH(1) != 'N', fwd = CH(2) == 'F', col = CH(3) == 'C';
    long m = NI(4), n = NI(5), kk = NI(6), ldvv = NI(8), ldt = NI(10), ldc = NI(12);
    long q = left ? m : n;
    if (m <= 0 || n <= 0) return;
    cd *V = col ? ldm(k, a[7], ldvv, q, kk) : ldm(k, a[7], ldvv, kk, q), *T = ldm(k, a[9], ldt, kk, kk), *C = ldm(k, a[11], ldc, m, n);
    if (V && T && C) {
        z_larfb(left, tr, fwd, col, m, n, kk, V, col ? q : kk, T, kk, C, m);
        stm(k, a[11], ldc, C, m, n);
    }
    free(V); free(T); free(C);
}
static void g_lartg(int k, int w, void **a) {
    (void)w;
    if (!KCPLX(k)) {
        double c, s, r;
        la_lartg(NR(0), NR(1), &c, &s, &r);
        srl(k, a[2], 0, c); srl(k, a[3], 0, s); srl(k, a[4], 0, r);
    } else {
        double c; cd s, r;
        z_lartg(NC(0), NC(1), &c, &s, &r);
        srl(k, a[2], 0, c); sel(k, a[3], 0, s); sel(k, a[4], 0, r);
    }
}
static void g_lasrt(int k, int w, void **a) {
    INF(3);
    int id = CH(0);
    long n = NI(1);
    CK(id != 'I' && id != 'D', "LASRT", 1);
    CK(n < 0, "LASRT", 2);
    double *d = ldr(k, a[2], n);
    if (!d) return;
    la_sortd(d, n, id == 'I', 0, 0, 0);
    str_(k, a[2], d, n);
    free(d);
}
static void g_larnv(int k, int w, void **a) {
    long dist = NI(0), n = NI(2);
    iv seed = VI(1);
    for (long i = 0; i < n; i++) sel(k, a[3], i, KCPLX(k) ? la_rnv1c(dist, seed) : la_rnv1(dist, seed));
}
static void g_laruv(int k, int w, void **a) {
    long n = MIN(NI(1), 128);
    iv seed = VI(0);
    for (long i = 0; i < n; i++) srl(k, a[2], i, la_ruv1(seed));
}
/* xRSCL: x = x / a sem estouro (sa real; crscl/zrscl com a complexo) */
static void g_rscl(int k, int w, void **a) {
    long n = NI(0), inc = NI(3), ix = 0;
    cd r = cdv(1, NC(1));
    for (long i = 0; i < n; i++, ix += inc) sel(k, a[2], ix, cmul(r, gel(k, a[2], ix)));
}
/* csrscl/zdrscl: sa real, x complexo */
static void g_rscl_cr(int k, int w, void **a) {
    long n = NI(0), inc = NI(3);
    double sa = grl(k, a[1], 0);
    long ix = 0;
    for (long i = 0; i < n; i++, ix += inc) sel(k, a[2], ix, csc(1 / sa, gel(k, a[2], ix)));
}
static void g_lapm(int k, int w, void **a, int cols) {
    int fwd = NI(0) != 0;
    long m = NI(1), n = NI(2), ldx = NI(4);
    iv kv = VI(5);
    long q = cols ? n : m;
    if (q <= 1) return;
    cd *X = ldm(k, a[3], ldx, m, n);
    long *p = ldpiv(kv, q);
    if (!X || !p) { free(X); free(p); return; }
    cd *Y = zal(m * n);
    /* forwrd: coluna/linha i de X vira a k(i) original; senão a inversa */
    for (long i = 0; i < q; i++) {
        long s = p[i] - 1, d = i;
        if (!fwd) { d = s; s = i; }
        if (cols) for (long r = 0; r < m; r++) Y[r + d * m] = X[r + s * m];
        else for (long c = 0; c < n; c++) Y[d + c * m] = X[s + c * m];
    }
    stm(k, a[3], ldx, Y, m, n);
    free(X); free(Y); free(p);
}
static void g_lapmt(int k, int w, void **a) { g_lapm(k, w, a, 1); }
static void g_lapmr(int k, int w, void **a) { g_lapm(k, w, a, 0); }
static void g_lae2(int k, int w, void **a) {
    double r1, r2;
    (void)w;
    la_laev2(NR(0), NR(1), NR(2), &r1, &r2, 0, 0);
    srl(k, a[3], 0, r1); srl(k, a[4], 0, r2);
}
static void g_laev2(int k, int w, void **a) {
    (void)w;
    if (!KCPLX(k)) {
        double r1, r2, c1, s1;
        la_laev2(NR(0), NR(1), NR(2), &r1, &r2, &c1, &s1);
        srl(k, a[3], 0, r1); srl(k, a[4], 0, r2); srl(k, a[5], 0, c1); srl(k, a[6], 0, s1);
    } else {
        /* [a b; conj(b) c] hermitiana: w = conj(b) / |b| e o problema real [a |b|; |b| c] */
        cd b = NC(1);
        double ab = cab(b), r1, r2, c1, s1;
        cd wph = ab == 0 ? CM(1, 0) : csc(1 / ab, ccj(b));
        la_laev2(CR(NC(0)), ab, CR(NC(2)), &r1, &r2, &c1, &s1);
        srl(k, a[3], 0, r1); srl(k, a[4], 0, r2); srl(k, a[5], 0, c1);
        sel(k, a[6], 0, csc(s1, wph));
    }
}
static void g_lasv2(int k, int w, void **a) {
    double mn, mx, snr, csr, snl, csl;
    (void)w;
    la_lasv2(NR(0), NR(1), NR(2), &mn, &mx, &snr, &csr, &snl, &csl);
    srl(k, a[3], 0, mn); srl(k, a[4], 0, mx); srl(k, a[5], 0, snr); srl(k, a[6], 0, csr); srl(k, a[7], 0, snl); srl(k, a[8], 0, csl);
}
static void g_las2(int k, int w, void **a) {
    double mn, mx;
    (void)w;
    la_las2(NR(0), NR(1), NR(2), &mn, &mx);
    srl(k, a[3], 0, mn); srl(k, a[4], 0, mx);
}
static long g_ilalr(int k, int w, void **a) {
    long m = NI(0), n = NI(1), lda = NI(3), r = 0;
    for (long j = 0; j < n; j++)
        for (long i = m - 1; i >= 0; i--) if (!cz(gel(k, a[2], i + j * lda))) { if (i + 1 > r) r = i + 1; break; }
    return r;
}
static long g_ilalc(int k, int w, void **a) {
    long m = NI(0), n = NI(1), lda = NI(3);
    for (long j = n - 1; j >= 0; j--)
        for (long i = 0; i < m; i++) if (!cz(gel(k, a[2], i + j * lda))) return j + 1;
    return 0;
}
/* conversões de precisão: info = 1 se algum valor não cabe em float */
static void conv_prec(int ks, int kd, int w, void **a, int tri) {
    /* (m, n, a, lda, sa, ldsa, info) ou, triangular, (uplo, n, a, lda, sa, ldsa, info) */
    int up = tri ? upc((const char *)a[0]) == 'U' : -1;
    long n = ig((iv){a[1], w}, 0), m = tri ? n : ig((iv){a[0], w}, 0);
    long lds = ig((iv){a[3], w}, 0), ldd = ig((iv){a[5], w}, 0);
    iv info = {a[6], w};
    double ov = la_lamch("O", 1);
    is(info, 0, 0);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            if (tri && (up ? i > j : i < j)) continue;
            cd v = gel(ks, a[2], i + j * lds);
            if (KFLT(kd) && (fabs(CR(v)) > ov || fabs(CI(v)) > ov)) { is(info, 0, 1); return; }
            sel(kd, a[4], i + j * ldd, v);
        }
}
static void g_lag2s(int k, int w, void **a) { (void)k; conv_prec(K_D, K_S, w, a, 0); }
static void g_lag2d(int k, int w, void **a) { (void)k; conv_prec(K_S, K_D, w, a, 0); }
static void g_lag2c(int k, int w, void **a) { (void)k; conv_prec(K_Z, K_C, w, a, 0); }
static void g_lag2z(int k, int w, void **a) { (void)k; conv_prec(K_C, K_Z, w, a, 0); }
static void g_lat2s(int k, int w, void **a) { (void)k; conv_prec(K_D, K_S, w, a, 1); }
static void g_lat2c(int k, int w, void **a) { (void)k; conv_prec(K_Z, K_C, w, a, 1); }
/* xLASCL2 / xLARSCL2: X = D X e X = inv(D) X (D real diagonal, m linhas) */
static void g_lascl2_(int k, int w, void **a, int inv) {
    long m = NI(0), n = NI(1), ldx = NI(4);
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            double d = grl(k, a[2], i);
            sel(k, a[3], i + j * ldx, csc(inv ? 1 / d : d, gel(k, a[3], i + j * ldx)));
        }
}
static void g_lascl2(int k, int w, void **a) { g_lascl2_(k, w, a, 0); }
static void g_larscl2(int k, int w, void **a) { g_lascl2_(k, w, a, 1); }
/* crot/zrot: x = c x + s y, y = c y - conj(s) x */
static void g_rot_c(int k, int w, void **a) {
    long n = NI(0), ix = NI(2), iy = NI(4);
    double c = grl(k, a[5], 0);
    cd s = gel(k, a[6], 0);
    long px = ix > 0 ? 0 : (1 - n) * ix, py = iy > 0 ? 0 : (1 - n) * iy;
    for (long i = 0; i < n; i++, px += ix, py += iy) {
        cd x = gel(k, a[1], px), y = gel(k, a[3], py);
        sel(k, a[1], px, csc(c, x) + cmul(s, y));
        sel(k, a[3], py, csc(c, y) - cmul(ccj(s), x));
    }
}
/* xLASR: sequência de rotações planas (side L/R, pivot V/T/B, direct F/B) */
static void g_lasr(int k, int w, void **a) {
    int left = CH(0) == 'L', pv = CH(1), fw = CH(2) == 'F';
    long m = NI(3), n = NI(4), lda = NI(8);
    long q = left ? m : n;
    if (m <= 0 || n <= 0) return;
    cd *A = ldm(k, a[7], lda, m, n);
    if (!A) return;
    for (long t = 0; t < q - 1; t++) {
        long j = fw ? t : q - 2 - t;
        double c = grl(k, a[5], j), s = grl(k, a[6], j);
        if (c == 1 && s == 0) continue;
        long p1, p2;   /* o plano (p1, p2) e o papel da rotação */
        if (pv == 'V') { p1 = j; p2 = j + 1; }
        else if (pv == 'T') { p1 = 0; p2 = j + 1; }
        else { p1 = j; p2 = q - 1; }
        /* os três pivôs usam a mesma fórmula da referência no plano (p1, p2) */
        if (left)
            for (long c2 = 0; c2 < n; c2++) {
                cd x = A[p1 + c2 * m], y = A[p2 + c2 * m];
                A[p2 + c2 * m] = csc(c, y) - csc(s, x); A[p1 + c2 * m] = csc(s, y) + csc(c, x);
            }
        else
            for (long r = 0; r < m; r++) {
                cd x = A[r + p1 * m], y = A[r + p2 * m];
                A[r + p2 * m] = csc(c, y) - csc(s, x); A[r + p1 * m] = csc(s, y) + csc(c, x);
            }
    }
    stm(k, a[7], lda, A, m, n);
    free(A);
}
static long g_ilaenv(int k, int w, void **a) {
    (void)k;
    long ispec = NI(0), n1 = NI(3), n2 = NI(4);
    switch (ispec) {
    case 1: return 32;      /* bloco: o mOS não usa blocos, qualquer valor >= 1 serve */
    case 2: return 2;
    case 3: return 128;
    case 4: return 6;
    case 5: return 2;
    case 6: return (long)((double)MIN(n1, n2) * 1.6);
    case 7: return 1;
    case 8: return 50;
    case 9: return 25;
    case 10: case 11: return 1;
    default:
        if (ispec >= 12 && ispec <= 17) {
            long nh = NI(5) - NI(4) + 1, ns = 2;
            if (nh >= 30) ns = 4;
            if (nh >= 60) ns = 10;
            if (nh >= 150) { long l = (long)(log((double)nh) / log(2.0) + 0.5); ns = MAX(10, nh / (l > 0 ? l : 1)); }
            if (nh >= 590) ns = 64;
            if (nh >= 3000) ns = 128;
            if (nh >= 6000) ns = 256;
            ns = MAX(2, ns - ns % 2);
            switch (ispec) { case 12: return 75; case 13: return nh <= 500 ? ns : 3 * ns / 2; case 14: return 14; case 15: return ns; case 16: return ns >= 14 ? 2 : 0; default: return 10; }
        }
        return -1;
    }
}
/* xIPARMQ(ispec, name, opts, n, ilo, ihi, lwork): as regras documentadas da referência */
static long g_iparmq(int k, int w, void **a) {
    (void)k;
    long ispec = NI(0), nh = NI(5) - NI(4) + 1, ns = 2;
    if (nh >= 30) ns = 4;
    if (nh >= 60) ns = 10;
    if (nh >= 150) { long l = (long)(log((double)nh) / log(2.0) + 0.5); ns = MAX(10, nh / (l > 0 ? l : 1)); }
    if (nh >= 590) ns = 64;
    if (nh >= 3000) ns = 128;
    if (nh >= 6000) ns = 256;
    ns = MAX(2, ns - ns % 2);
    switch (ispec) {
    case 12: return 75;
    case 13: return nh <= 500 ? ns : 3 * ns / 2;
    case 14: return 14;
    case 15: return ns;
    case 16: return ns >= 14 ? 2 : 0;
    case 17: return 10;
    default: return -1;
    }
}
static long g_ieeeck(int k, int w, void **a) { (void)k; (void)w; (void)a; return 1; }
/* a interface do SDK inclui rotinas da LAPACK 3.12 (xGEQP3RK), a versão informada é essa */
static void g_ilaver(int k, int w, void **a) { (void)k; is(VI(0), 0, 3); is(VI(1), 0, 12); is(VI(2), 0, 0); }
static long g_lsamen(int k, int w, void **a) {
    (void)k;
    long n = NI(0);
    const char *x = a[1], *y = a[2];
    for (long i = 0; i < n; i++) {
        int cx = upc(x + i), cy = upc(y + i);
        if (cx != cy) return 0;
        if (!x[i]) return 0;
    }
    return 1;
}
static long g_ilaprec(int k, int w, void **a) { (void)k; (void)w; int c = CH(0); return c == 'S' ? 211 : c == 'D' ? 212 : c == 'I' ? 213 : (c == 'X' || c == 'E') ? 214 : -1; }
static long g_ilatrans(int k, int w, void **a) { (void)k; (void)w; int c = CH(0); return c == 'N' ? 111 : c == 'T' ? 112 : c == 'C' ? 113 : -1; }
static long g_ilauplo(int k, int w, void **a) { (void)k; (void)w; int c = CH(0); return c == 'U' ? 121 : c == 'L' ? 122 : -1; }
static long g_iladiag(int k, int w, void **a) { (void)k; (void)w; int c = CH(0); return c == 'N' ? 131 : c == 'U' ? 132 : -1; }
/* chla_transtype(ret, ret_len por valor, trans) */
static void g_hla_transtype(int k, int w, void **a) {
    (void)k;
    long t = NI(2);
    *(char *)a[0] = t == 111 ? 'N' : t == 112 ? 'T' : t == 113 ? 'C' : 'X';
}

/* ================================================================ sistemas lineares */
static void g_getrf(int k, int w, void **a) {
    INF(5);
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, "GETRF", 1); CK(n < 0, "GETRF", 2); CK(lda < MAX(1, m), "GETRF", 4);
    if (m == 0 || n == 0) return;
    cd *A = ldm(k, a[2], lda, m, n);
    long *p = lal(MIN(m, n));
    if (A && p) {
        is(info, 0, lin_getrf(m, n, A, m, p));
        stm(k, a[2], lda, A, m, n);
        stpiv(VI(4), p, MIN(m, n));
    }
    free(A); free(p);
}
static void g_getrs(int k, int w, void **a) {
    INF(8);
    int md = mdk(k, CH(0));
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7);
    CK(md < 0, "GETRS", 1); CK(n < 0, "GETRS", 2); CK(nr < 0, "GETRS", 3);
    CK(lda < MAX(1, n), "GETRS", 5); CK(ldb < MAX(1, n), "GETRS", 8);
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = ldpiv(VI(5), n);
    if (A && B && p) { lin_getrs(md, n, nr, A, n, p, B, n); stm(k, a[6], ldb, B, n, nr); }
    free(A); free(B); free(p);
}
static void g_getri(int k, int w, void **a) {
    INF(6);
    long n = NI(0), lda = NI(2), lw = NI(5);
    CK(n < 0, "GETRI", 1); CK(lda < MAX(1, n), "GETRI", 3); CK(lw < MAX(1, n) && lw != -1, "GETRI", 6);
    if (la_qry(k, a[4], lw, n)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[1], lda, n, n);
    long *p = ldpiv(VI(3), n);
    if (A && p) {
        long r = lin_getri(n, A, n, p);
        is(info, 0, r);
        if (!r) stm(k, a[1], lda, A, n, n);
    }
    free(A); free(p);
}
static void g_gesv(int k, int w, void **a) {
    INF(7);
    long n = NI(0), nr = NI(1), lda = NI(3), ldb = NI(6);
    CK(n < 0, "GESV", 1); CK(nr < 0, "GESV", 2); CK(lda < MAX(1, n), "GESV", 4); CK(ldb < MAX(1, n), "GESV", 7);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *B = ldm(k, a[5], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p) {
        long r = lin_getrf(n, n, A, n, p);
        is(info, 0, r);
        if (!r) { lin_getrs(0, n, nr, A, n, p, B, n); stm(k, a[5], ldb, B, n, nr); }
        stm(k, a[2], lda, A, n, n);
        stpiv(VI(4), p, n);
    }
    free(A); free(B); free(p);
}
/* dsgesv/zcgesv e dsposv/zcposv: o refinamento em precisão menor não é feito; resolve direto na precisão
 * dupla e devolve iter = -1 ("voltou à precisão cheia por motivo da implementação", documentado) */
static void g_dsgesv(int k, int w, void **a) {
    /* (n, nrhs, a, lda, ipiv, b, ldb, x, ldx, work, swork, [rwork], iter, info) */
    int c = KCPLX(k);
    iv info = VI(c ? 13 : 12), iter = VI(c ? 12 : 11);
    is(info, 0, 0); is(iter, 0, -1);
    long n = NI(0), nr = NI(1), lda = NI(3), ldb = NI(6), ldx = NI(8);
    CK(n < 0, "SGESV", 1); CK(nr < 0, "SGESV", 2); CK(lda < MAX(1, n), "SGESV", 4); CK(ldb < MAX(1, n), "SGESV", 7); CK(ldx < MAX(1, n), "SGESV", 9);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *B = ldm(k, a[5], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p) {
        long r = lin_getrf(n, n, A, n, p);
        is(info, 0, r);
        if (!r) { lin_getrs(0, n, nr, A, n, p, B, n); stm(k, a[7], ldx, B, n, nr); }
        stm(k, a[2], lda, A, n, n);
        stpiv(VI(4), p, n);
    }
    free(A); free(B); free(p);
}
static void g_dsposv(int k, int w, void **a) {
    /* (uplo, n, nrhs, a, lda, b, ldb, x, ldx, work, swork, [rwork], iter, info) */
    int c = KCPLX(k);
    iv info = VI(c ? 13 : 12), iter = VI(c ? 12 : 11);
    is(info, 0, 0); is(iter, 0, -1);
    int up = CH(0) == 'U';
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(6), ldx = NI(8);
    CK(CH(0) != 'U' && CH(0) != 'L', "SPOSV", 1); CK(n < 0, "SPOSV", 2); CK(nr < 0, "SPOSV", 3);
    CK(lda < MAX(1, n), "SPOSV", 5); CK(ldb < MAX(1, n), "SPOSV", 7); CK(ldx < MAX(1, n), "SPOSV", 9);
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, nr);
    if (A && B) {
        long r = lin_potrf(up, n, A, n);
        is(info, 0, r);
        if (!r) { lin_potrs(up, n, nr, A, n, B, n); stm(k, a[7], ldx, B, n, nr); }
        for (long j = 0; j < n; j++) for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) sel(k, a[3], i + j * lda, A[i + j * n]);
    }
    free(A); free(B);
}
/* inversa explícita para as estimativas de condição */
static double rc_tail(int nk, long n, cd *Ainv, double anorm) { return rc_of(nk, n, Ainv, n, anorm); }
static int nk_1i(int c) { return (c == '1' || c == 'O') ? 1 : c == 'I' ? 2 : -1; }
static void g_gecon(int k, int w, void **a) {
    INF(8);
    int nk = nk_1i(CH(0));
    long n = NI(1), lda = NI(3);
    double anorm = NR(4);
    CK(nk < 0, "GECON", 1); CK(n < 0, "GECON", 2); CK(lda < MAX(1, n), "GECON", 4); CK(anorm < 0, "GECON", 5);
    srl(k, a[5], 0, 0);
    if (n == 0) { srl(k, a[5], 0, 1); return; }
    if (anorm == 0 || anorm != anorm) return;
    cd *A = ldm(k, a[2], lda, n, n), *X = zal(n * n);
    if (A && X) {
        for (long i = 0; i < n; i++) if (cz(A[i + i * n])) { free(A); free(X); return; }
        for (long i = 0; i < n; i++) X[i + i * n] = 1;
        ztrsm_l(0, 0, 1, n, n, A, n, X, n);
        ztrsm_l(1, 0, 0, n, n, A, n, X, n);
        /* X = inv(U) inv(L) = inv(P A) P ... a norma de inv(A) é a de X com as colunas permutadas: mesma norma */
        srl(k, a[5], 0, rc_tail(nk, n, X, anorm));
    }
    free(A); free(X);
}
static void g_geequ_(int k, int w, void **a, int b2) {
    INF(9);
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, b2 ? "GEEQUB" : "GEEQU", 1); CK(n < 0, b2 ? "GEEQUB" : "GEEQU", 2); CK(lda < MAX(1, m), b2 ? "GEEQUB" : "GEEQU", 4);
    cd *A = ldm(k, a[2], lda, m, n);
    double *r = ral(m), *c = ral(n), rc, cc, am;
    if (A && r && c) {
        is(info, 0, lin_geequ(m, n, A, m, r, c, &rc, &cc, &am, b2, KFLT(k)));
        str_(k, a[4], r, m); str_(k, a[5], c, n);
        srl(k, a[6], 0, rc); srl(k, a[7], 0, cc); srl(k, a[8], 0, am);
    }
    free(A); free(r); free(c);
}
static void g_geequ(int k, int w, void **a) { g_geequ_(k, w, a, 0); }
static void g_geequb(int k, int w, void **a) { g_geequ_(k, w, a, 1); }
static void g_laqge(int k, int w, void **a) {
    long m = NI(0), n = NI(1), lda = NI(3);
    cd *A = ldm(k, a[2], lda, m, n);
    double *r = ldr(k, a[4], m), *c = ldr(k, a[5], n);
    if (A && r && c) {
        char e = lin_laqge(m, n, A, m, r, c, NR(6), NR(7), NR(8), KFLT(k));
        *(char *)a[9] = e;
        stm(k, a[2], lda, A, m, n);
    }
    free(A); free(r); free(c);
}
static void g_potrf(int k, int w, void **a) {
    INF(4);
    int u = CH(0), up = u == 'U';
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', "POTRF", 1); CK(n < 0, "POTRF", 2); CK(lda < MAX(1, n), "POTRF", 4);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    if (!A) return;
    is(info, 0, lin_potrf(up, n, A, n));
    for (long j = 0; j < n; j++) for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) sel(k, a[2], i + j * lda, A[i + j * n]);
    free(A);
}
static void g_potrs(int k, int w, void **a) {
    INF(7);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(6);
    CK(u != 'U' && u != 'L', "POTRS", 1); CK(n < 0, "POTRS", 2); CK(nr < 0, "POTRS", 3);
    CK(lda < MAX(1, n), "POTRS", 5); CK(ldb < MAX(1, n), "POTRS", 7);
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, nr);
    if (A && B) { lin_potrs(u == 'U', n, nr, A, n, B, n); stm(k, a[5], ldb, B, n, nr); }
    free(A); free(B);
}
static void st_tri(int k, void *a, long lda, const cd *A, long n, int up) {
    for (long j = 0; j < n; j++) for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) sel(k, a, i + j * lda, A[i + j * n]);
}
static void g_potri(int k, int w, void **a) {
    INF(4);
    int u = CH(0), up = u == 'U';
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', "POTRI", 1); CK(n < 0, "POTRI", 2); CK(lda < MAX(1, n), "POTRI", 4);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    if (!A) return;
    long r = lin_potri(up, n, A, n);
    is(info, 0, r);
    if (!r) st_tri(k, a[2], lda, A, n, up);
    free(A);
}
static void g_posv(int k, int w, void **a) {
    INF(7);
    int u = CH(0), up = u == 'U';
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(6);
    CK(u != 'U' && u != 'L', "POSV", 1); CK(n < 0, "POSV", 2); CK(nr < 0, "POSV", 3);
    CK(lda < MAX(1, n), "POSV", 5); CK(ldb < MAX(1, n), "POSV", 7);
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, nr);
    if (A && B) {
        long r = lin_potrf(up, n, A, n);
        is(info, 0, r);
        st_tri(k, a[3], lda, A, n, up);
        if (!r) { lin_potrs(up, n, nr, A, n, B, n); stm(k, a[5], ldb, B, n, nr); }
    }
    free(A); free(B);
}
static void g_pocon(int k, int w, void **a) {
    INF(8);
    int u = CH(0), up = u == 'U';
    long n = NI(1), lda = NI(3);
    double anorm = NR(4);
    CK(u != 'U' && u != 'L', "POCON", 1); CK(n < 0, "POCON", 2); CK(lda < MAX(1, n), "POCON", 4); CK(anorm < 0, "POCON", 5);
    srl(k, a[5], 0, 0);
    if (n == 0) { srl(k, a[5], 0, 1); return; }
    if (anorm == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    if (!A) return;
    if (!lin_potri(up, n, A, n)) { zfull(A, n, n, up, 1); srl(k, a[5], 0, rc_tail(1, n, A, anorm)); }
    free(A);
}
static void g_poequ_(int k, int w, void **a, int b2) {
    INF(6);
    long n = NI(0), lda = NI(2);
    CK(n < 0, b2 ? "POEQUB" : "POEQU", 1); CK(lda < MAX(1, n), b2 ? "POEQUB" : "POEQU", 3);
    cd *A = ldm(k, a[1], lda, n, n);
    double *s = ral(n), sc, am;
    if (A && s) {
        is(info, 0, lin_poequ(n, A, n, s, &sc, &am, b2));
        str_(k, a[3], s, n); srl(k, a[4], 0, sc); srl(k, a[5], 0, am);
    }
    free(A); free(s);
}
static void g_poequ(int k, int w, void **a) { g_poequ_(k, w, a, 0); }
static void g_poequb(int k, int w, void **a) { g_poequ_(k, w, a, 1); }
static void g_laqsy(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long n = NI(1), lda = NI(3);
    cd *A = ldm(k, a[2], lda, n, n);
    double *s = ldr(k, a[4], n);
    if (A && s) {
        *(char *)a[7] = lin_laqsy(up, n, A, n, s, NR(5), NR(6), KFLT(k));
        st_tri(k, a[2], lda, A, n, up);
    }
    free(A); free(s);
}
/* empacotadas positivas definidas */
static void g_pptrf(int k, int w, void **a) {
    INF(3);
    int u = CH(0), up = u == 'U';
    long n = NI(1);
    CK(u != 'U' && u != 'L', "PPTRF", 1); CK(n < 0, "PPTRF", 2);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], up, n);
    if (!A) return;
    is(info, 0, lin_potrf(up, n, A, n));
    pk_store(k, a[2], up, n, A);
    free(A);
}
static void g_pptrs(int k, int w, void **a) {
    INF(6);
    int u = CH(0);
    long n = NI(1), nr = NI(2), ldb = NI(5);
    CK(u != 'U' && u != 'L', "PPTRS", 1); CK(n < 0, "PPTRS", 2); CK(nr < 0, "PPTRS", 3); CK(ldb < MAX(1, n), "PPTRS", 6);
    if (n == 0 || nr == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n), *B = ldm(k, a[4], ldb, n, nr);
    if (A && B) { lin_potrs(u == 'U', n, nr, A, n, B, n); stm(k, a[4], ldb, B, n, nr); }
    free(A); free(B);
}
static void g_pptri(int k, int w, void **a) {
    INF(3);
    int u = CH(0), up = u == 'U';
    long n = NI(1);
    CK(u != 'U' && u != 'L', "PPTRI", 1); CK(n < 0, "PPTRI", 2);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], up, n);
    if (!A) return;
    long r = lin_potri(up, n, A, n);
    is(info, 0, r);
    if (!r) pk_store(k, a[2], up, n, A);
    free(A);
}
static void g_ppsv(int k, int w, void **a) {
    INF(6);
    int u = CH(0), up = u == 'U';
    long n = NI(1), nr = NI(2), ldb = NI(5);
    CK(u != 'U' && u != 'L', "PPSV", 1); CK(n < 0, "PPSV", 2); CK(nr < 0, "PPSV", 3); CK(ldb < MAX(1, n), "PPSV", 6);
    if (n == 0) return;
    cd *A = pk_load(k, a[3], up, n), *B = ldm(k, a[4], ldb, n, nr);
    if (A && B) {
        long r = lin_potrf(up, n, A, n);
        is(info, 0, r);
        pk_store(k, a[3], up, n, A);
        if (!r) { lin_potrs(up, n, nr, A, n, B, n); stm(k, a[4], ldb, B, n, nr); }
    }
    free(A); free(B);
}
static void g_ppcon(int k, int w, void **a) {
    INF(7);
    int up = CH(0) == 'U';
    long n = NI(1);
    double anorm = NR(3);
    CK(CH(0) != 'U' && CH(0) != 'L', "PPCON", 1); CK(n < 0, "PPCON", 2); CK(anorm < 0, "PPCON", 4);
    srl(k, a[4], 0, 0);
    if (n == 0) { srl(k, a[4], 0, 1); return; }
    if (anorm == 0) return;
    cd *A = pk_load(k, a[2], up, n);
    if (!A) return;
    if (!lin_potri(up, n, A, n)) { zfull(A, n, n, up, 1); srl(k, a[4], 0, rc_tail(1, n, A, anorm)); }
    free(A);
}
static void g_ppequ(int k, int w, void **a) {
    INF(6);
    int up = CH(0) == 'U';
    long n = NI(1);
    CK(CH(0) != 'U' && CH(0) != 'L', "PPEQU", 1); CK(n < 0, "PPEQU", 2);
    cd *A = pk_load(k, a[2], up, n);
    double *s = ral(n), sc, am;
    if (A && s) {
        is(info, 0, lin_poequ(n, A, n, s, &sc, &am, 0));
        str_(k, a[3], s, n); srl(k, a[4], 0, sc); srl(k, a[5], 0, am);
    }
    free(A); free(s);
}
static void g_laqsp(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long n = NI(1);
    cd *A = pk_load(k, a[2], up, n);
    double *s = ldr(k, a[3], n);
    if (A && s) { *(char *)a[6] = lin_laqsy(up, n, A, n, s, NR(4), NR(5), KFLT(k)); pk_store(k, a[2], up, n, A); }
    free(A); free(s);
}
/* banda positiva definida */
static cd *pb_ld(int k, const void *ab, long ldab, long n, long kd) {
    cd *B = zal(ldab * n);
    if (B) for (long j = 0; j < n; j++) for (long i = 0; i <= kd; i++) B[i + j * ldab] = gel(k, ab, i + j * ldab);
    return B;
}
static void pb_st(int k, void *ab, long ldab, long n, long kd, const cd *B) {
    for (long j = 0; j < n; j++) for (long i = 0; i <= kd; i++) sel(k, ab, i + j * ldab, B[i + j * ldab]);
}
static void g_pbtrf(int k, int w, void **a) {
    INF(5);
    int u = CH(0);
    long n = NI(1), kd = NI(2), ldab = NI(4);
    CK(u != 'U' && u != 'L', "PBTRF", 1); CK(n < 0, "PBTRF", 2); CK(kd < 0, "PBTRF", 3); CK(ldab < kd + 1, "PBTRF", 5);
    if (n == 0) return;
    cd *B = pb_ld(k, a[3], ldab, n, kd);
    if (!B) return;
    is(info, 0, lin_pbtrf(u == 'U', n, kd, B, ldab));
    pb_st(k, a[3], ldab, n, kd, B);
    free(B);
}
static void g_pbtrs(int k, int w, void **a) {
    INF(8);
    int u = CH(0);
    long n = NI(1), kd = NI(2), nr = NI(3), ldab = NI(5), ldb = NI(7);
    CK(u != 'U' && u != 'L', "PBTRS", 1); CK(n < 0, "PBTRS", 2); CK(kd < 0, "PBTRS", 3); CK(nr < 0, "PBTRS", 4);
    CK(ldab < kd + 1, "PBTRS", 6); CK(ldb < MAX(1, n), "PBTRS", 8);
    if (n == 0 || nr == 0) return;
    cd *AB = pb_ld(k, a[4], ldab, n, kd), *B = ldm(k, a[6], ldb, n, nr);
    if (AB && B) { lin_pbtrs(u == 'U', n, kd, nr, AB, ldab, B, n); stm(k, a[6], ldb, B, n, nr); }
    free(AB); free(B);
}
static void g_pbsv(int k, int w, void **a) {
    INF(8);
    int u = CH(0);
    long n = NI(1), kd = NI(2), nr = NI(3), ldab = NI(5), ldb = NI(7);
    CK(u != 'U' && u != 'L', "PBSV", 1); CK(n < 0, "PBSV", 2); CK(kd < 0, "PBSV", 3); CK(nr < 0, "PBSV", 4);
    CK(ldab < kd + 1, "PBSV", 6); CK(ldb < MAX(1, n), "PBSV", 8);
    if (n == 0) return;
    cd *AB = pb_ld(k, a[4], ldab, n, kd), *B = ldm(k, a[6], ldb, n, nr);
    if (AB && B) {
        long r = lin_pbtrf(u == 'U', n, kd, AB, ldab);
        is(info, 0, r);
        pb_st(k, a[4], ldab, n, kd, AB);
        if (!r) { lin_pbtrs(u == 'U', n, kd, nr, AB, ldab, B, n); stm(k, a[6], ldb, B, n, nr); }
    }
    free(AB); free(B);
}
static void g_pbcon(int k, int w, void **a) {
    INF(9);
    int u = CH(0);
    long n = NI(1), kd = NI(2), ldab = NI(4);
    double anorm = NR(5);
    CK(u != 'U' && u != 'L', "PBCON", 1); CK(n < 0, "PBCON", 2); CK(kd < 0, "PBCON", 3); CK(ldab < kd + 1, "PBCON", 5); CK(anorm < 0, "PBCON", 6);
    srl(k, a[6], 0, 0);
    if (n == 0) { srl(k, a[6], 0, 1); return; }
    if (anorm == 0) return;
    cd *AB = pb_ld(k, a[3], ldab, n, kd), *X = zal(n * n);
    if (AB && X) {
        for (long i = 0; i < n; i++) X[i + i * n] = 1;
        lin_pbtrs(u == 'U', n, kd, n, AB, ldab, X, n);
        srl(k, a[6], 0, rc_tail(1, n, X, anorm));
    }
    free(AB); free(X);
}
static void g_pbequ(int k, int w, void **a) {
    INF(8);
    int up = CH(0) == 'U';
    long n = NI(1), kd = NI(2), ldab = NI(4);
    CK(CH(0) != 'U' && CH(0) != 'L', "PBEQU", 1); CK(n < 0, "PBEQU", 2); CK(kd < 0, "PBEQU", 3); CK(ldab < kd + 1, "PBEQU", 5);
    cd *A = sb_load(k, a[3], ldab, up, n, kd);
    double *s = ral(n), sc, am;
    if (A && s) {
        is(info, 0, lin_poequ(n, A, n, s, &sc, &am, 0));
        str_(k, a[5], s, n); srl(k, a[6], 0, sc); srl(k, a[7], 0, am);
    }
    free(A); free(s);
}
/* tridiagonal positiva definida: d real, e real (s, d) ou complexo (c, z) */
static cd *ld_e(int k, const void *e, long n) {
    cd *x = zal(n);
    if (x) for (long i = 0; i < n; i++) x[i] = KCPLX(k) ? gel(k, e, i) : grl(k, e, i);
    return x;
}
static void st_e(int k, void *e, const cd *x, long n) {
    for (long i = 0; i < n; i++) { if (KCPLX(k)) sel(k, e, i, x[i]); else srl(k, e, i, CR(x[i])); }
}
static void g_pttrf(int k, int w, void **a) {
    INF(3);
    long n = NI(0);
    CK(n < 0, "PTTRF", 1);
    if (n == 0) return;
    double *d = ldr(k, a[1], n);
    cd *e = ld_e(k, a[2], n);
    if (d && e) { is(info, 0, lin_pttrf(n, d, e)); str_(k, a[1], d, n); st_e(k, a[2], e, n - 1); }
    free(d); free(e);
}
/* real: (n, nrhs, d, e, b, ldb, info); complexo: (uplo, n, nrhs, d, e, b, ldb, info) */
static void g_pttrs(int k, int w, void **a) {
    int c = KCPLX(k), o = c ? 1 : 0;
    INF(6 + o);
    long n = NI(o), nr = NI(o + 1), ldb = NI(o + 5);
    int cje = c && CH(0) == 'U';
    CK(c && CH(0) != 'U' && CH(0) != 'L', "PTTRS", 1);
    CK(n < 0, "PTTRS", 1 + o); CK(nr < 0, "PTTRS", 2 + o); CK(ldb < MAX(1, n), "PTTRS", 6 + o);
    if (n == 0 || nr == 0) return;
    double *d = ldr(k, a[o + 2], n);
    cd *e = ld_e(k, a[o + 3], n), *B = ldm(k, a[o + 4], ldb, n, nr);
    if (d && e && B) { lin_pttrs(n, nr, d, e, cje, B, n); stm(k, a[o + 4], ldb, B, n, nr); }
    free(d); free(e); free(B);
}
static void g_ptsv(int k, int w, void **a) {
    INF(6);
    long n = NI(0), nr = NI(1), ldb = NI(5);
    CK(n < 0, "PTSV", 1); CK(nr < 0, "PTSV", 2); CK(ldb < MAX(1, n), "PTSV", 6);
    if (n == 0) return;
    double *d = ldr(k, a[2], n);
    cd *e = ld_e(k, a[3], n), *B = ldm(k, a[4], ldb, n, nr);
    if (d && e && B) {
        long r = lin_pttrf(n, d, e);
        is(info, 0, r);
        str_(k, a[2], d, n); st_e(k, a[3], e, n - 1);
        if (!r) { lin_pttrs(n, nr, d, e, 0, B, n); stm(k, a[4], ldb, B, n, nr); }
    }
    free(d); free(e); free(B);
}
static void g_ptcon(int k, int w, void **a) {
    INF(6);
    long n = NI(0);
    double anorm = NR(3);
    CK(n < 0, "PTCON", 1); CK(anorm < 0, "PTCON", 4);
    srl(k, a[4], 0, 0);
    if (n == 0) { srl(k, a[4], 0, 1); return; }
    if (anorm == 0) return;
    double *d = ldr(k, a[1], n);
    cd *e = ld_e(k, a[2], n), *X = zal(n * n);
    if (d && e && X) {
        int okd = 1;
        for (long i = 0; i < n; i++) if (d[i] <= 0) okd = 0;
        if (okd) {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            lin_pttrs(n, n, d, e, 0, X, n);
            srl(k, a[4], 0, rc_tail(1, n, X, anorm));
        }
    }
    free(d); free(e); free(X);
}
static void g_pteqr(int k, int w, void **a);
/* tridiagonal geral */
static void g_gttrf(int k, int w, void **a) {
    INF(6);
    long n = NI(0);
    CK(n < 0, "GTTRF", 1);
    if (n == 0) return;
    cd *dl = ldv(k, a[1], n), *d = ldv(k, a[2], n), *du = ldv(k, a[3], n), *du2 = zal(n);
    long *p = lal(n);
    if (dl && d && du && du2 && p) {
        is(info, 0, lin_gttrf(n, dl, d, du, du2, p));
        stv(k, a[1], dl, n - 1); stv(k, a[2], d, n); stv(k, a[3], du, n - 1);
        if (n > 2) stv(k, a[4], du2, n - 2);
        stpiv(VI(5), p, n);
    }
    free(dl); free(d); free(du); free(du2); free(p);
}
static void g_gttrs(int k, int w, void **a) {
    INF(10);
    int md = mdk(k, CH(0));
    long n = NI(1), nr = NI(2), ldb = NI(9);
    CK(md < 0, "GTTRS", 1); CK(n < 0, "GTTRS", 2); CK(nr < 0, "GTTRS", 3); CK(ldb < MAX(1, n), "GTTRS", 10);
    if (n == 0 || nr == 0) return;
    cd *dl = ldv(k, a[3], n), *d = ldv(k, a[4], n), *du = ldv(k, a[5], n), *du2 = ldv(k, a[6], n), *B = ldm(k, a[8], ldb, n, nr);
    long *p = ldpiv(VI(7), n);
    if (dl && d && du && du2 && B && p) { lin_gttrs(md, n, nr, dl, d, du, du2, p, B, n); stm(k, a[8], ldb, B, n, nr); }
    free(dl); free(d); free(du); free(du2); free(B); free(p);
}
/* xGTSV: eliminação com pivô parcial no formato de saída da referência (dl vira a 2a superdiagonal de U) */
static void g_gtsv(int k, int w, void **a) {
    INF(7);
    long n = NI(0), nr = NI(1), ldb = NI(6);
    CK(n < 0, "GTSV", 1); CK(nr < 0, "GTSV", 2); CK(ldb < MAX(1, n), "GTSV", 7);
    if (n == 0) return;
    cd *dl = ldv(k, a[2], n), *d = ldv(k, a[3], n), *du = ldv(k, a[4], n), *B = ldm(k, a[5], ldb, n, nr);
    if (!dl || !d || !du || !B) { free(dl); free(d); free(du); free(B); return; }
    long r = 0;
    for (long i = 0; i < n - 1 && !r; i++) {
        if (cab1(d[i]) >= cab1(dl[i])) {
            if (cz(d[i])) { r = i + 1; break; }
            cd f = cdv(dl[i], d[i]);
            d[i + 1] -= cmul(f, du[i]);
            for (long c = 0; c < nr; c++) B[i + 1 + c * n] -= cmul(f, B[i + c * n]);
            if (i < n - 2) dl[i] = 0;
        } else {
            cd f = cdv(d[i], dl[i]);
            d[i] = dl[i];
            cd t = d[i + 1];
            d[i + 1] = du[i] - cmul(f, t);
            if (i < n - 2) { dl[i] = du[i + 1]; du[i + 1] = cmul(-f, dl[i]); }
            du[i] = t;
            for (long c = 0; c < nr; c++) { cd tb = B[i + c * n]; B[i + c * n] = B[i + 1 + c * n]; B[i + 1 + c * n] = tb - cmul(f, B[i + 1 + c * n]); }
        }
    }
    if (!r && cz(d[n - 1])) r = n;
    if (!r)
        for (long c = 0; c < nr; c++) {
            cd *b = &B[c * n];
            b[n - 1] = cdv(b[n - 1], d[n - 1]);
            if (n > 1) b[n - 2] = cdv(b[n - 2] - cmul(du[n - 2], b[n - 1]), d[n - 2]);
            for (long i = n - 3; i >= 0; i--) b[i] = cdv(b[i] - cmul(du[i], b[i + 1]) - cmul(dl[i], b[i + 2]), d[i]);
        }
    is(info, 0, r);
    stv(k, a[2], dl, n - 1); stv(k, a[3], d, n); stv(k, a[4], du, n - 1);
    if (!r) stm(k, a[5], ldb, B, n, nr);
    free(dl); free(d); free(du); free(B);
}
static void g_gtcon(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 10 : 11);
    int nk = nk_1i(CH(0));
    long n = NI(1);
    double anorm = NR(7);
    CK(nk < 0, "GTCON", 1); CK(n < 0, "GTCON", 2); CK(anorm < 0, "GTCON", 8);
    srl(k, a[8], 0, 0);
    if (n == 0) { srl(k, a[8], 0, 1); return; }
    if (anorm == 0) return;
    cd *dl = ldv(k, a[2], n), *d = ldv(k, a[3], n), *du = ldv(k, a[4], n), *du2 = ldv(k, a[5], n), *X = zal(n * n);
    long *p = ldpiv(VI(6), n);
    if (dl && d && du && du2 && X && p) {
        int ok = 1;
        for (long i = 0; i < n; i++) if (cz(d[i])) ok = 0;
        if (ok) {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            lin_gttrs(0, n, n, dl, d, du, du2, p, X, n);
            srl(k, a[8], 0, rc_tail(nk, n, X, anorm));
        }
    }
    free(dl); free(d); free(du); free(du2); free(X); free(p);
}
/* banda geral */
static cd *gbf_ld(int k, const void *ab, long ldab, long n) { return ldm(k, ab, ldab, ldab, n); }
static void g_gbtrf(int k, int w, void **a) {
    INF(7);
    long m = NI(0), n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5);
    CK(m < 0, "GBTRF", 1); CK(n < 0, "GBTRF", 2); CK(kl < 0, "GBTRF", 3); CK(ku < 0, "GBTRF", 4); CK(ldab < 2 * kl + ku + 1, "GBTRF", 6);
    if (m == 0 || n == 0) return;
    cd *AB = gbf_ld(k, a[4], ldab, n);
    long *p = lal(MIN(m, n));
    if (AB && p) {
        is(info, 0, lin_gbtrf(m, n, kl, ku, AB, ldab, p));
        stm(k, a[4], ldab, AB, ldab, n);
        stpiv(VI(6), p, MIN(m, n));
    }
    free(AB); free(p);
}
static void g_gbtrs(int k, int w, void **a) {
    INF(10);
    int md = mdk(k, CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), nr = NI(4), ldab = NI(6), ldb = NI(9);
    CK(md < 0, "GBTRS", 1); CK(n < 0, "GBTRS", 2); CK(kl < 0, "GBTRS", 3); CK(ku < 0, "GBTRS", 4); CK(nr < 0, "GBTRS", 5);
    CK(ldab < 2 * kl + ku + 1, "GBTRS", 7); CK(ldb < MAX(1, n), "GBTRS", 10);
    if (n == 0 || nr == 0) return;
    cd *AB = gbf_ld(k, a[5], ldab, n), *B = ldm(k, a[8], ldb, n, nr);
    long *p = ldpiv(VI(7), n);
    if (AB && B && p) { lin_gbtrs(md, n, kl, ku, nr, AB, ldab, p, B, n); stm(k, a[8], ldb, B, n, nr); }
    free(AB); free(B); free(p);
}
static void g_gbsv(int k, int w, void **a) {
    INF(9);
    long n = NI(0), kl = NI(1), ku = NI(2), nr = NI(3), ldab = NI(5), ldb = NI(8);
    CK(n < 0, "GBSV", 1); CK(kl < 0, "GBSV", 2); CK(ku < 0, "GBSV", 3); CK(nr < 0, "GBSV", 4);
    CK(ldab < 2 * kl + ku + 1, "GBSV", 6); CK(ldb < MAX(1, n), "GBSV", 9);
    if (n == 0) return;
    cd *AB = gbf_ld(k, a[4], ldab, n), *B = ldm(k, a[7], ldb, n, nr);
    long *p = lal(n);
    if (AB && B && p) {
        long r = lin_gbtrf(n, n, kl, ku, AB, ldab, p);
        is(info, 0, r);
        stm(k, a[4], ldab, AB, ldab, n);
        stpiv(VI(6), p, n);
        if (!r) { lin_gbtrs(0, n, kl, ku, nr, AB, ldab, p, B, n); stm(k, a[7], ldb, B, n, nr); }
    }
    free(AB); free(B); free(p);
}
static void g_gbcon(int k, int w, void **a) {
    INF(11);
    int nk = nk_1i(CH(0));
    long n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5);
    double anorm = NR(7);
    CK(nk < 0, "GBCON", 1); CK(n < 0, "GBCON", 2); CK(kl < 0, "GBCON", 3); CK(ku < 0, "GBCON", 4);
    CK(ldab < 2 * kl + ku + 1, "GBCON", 6); CK(anorm < 0, "GBCON", 8);
    srl(k, a[8], 0, 0);
    if (n == 0) { srl(k, a[8], 0, 1); return; }
    if (anorm == 0) return;
    cd *AB = gbf_ld(k, a[4], ldab, n), *X = zal(n * n);
    long *p = ldpiv(VI(6), n);
    if (AB && X && p) {
        int ok = 1;
        for (long i = 0; i < n; i++) if (cz(AB[kl + ku + i * ldab])) ok = 0;
        if (ok) {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            lin_gbtrs(0, n, kl, ku, n, AB, ldab, p, X, n);
            srl(k, a[8], 0, rc_tail(nk, n, X, anorm));
        }
    }
    free(AB); free(X); free(p);
}
static void g_gbequ_(int k, int w, void **a, int b2) {
    INF(11);
    long m = NI(0), n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5);
    CK(m < 0, "GBEQU", 1); CK(n < 0, "GBEQU", 2); CK(kl < 0, "GBEQU", 3); CK(ku < 0, "GBEQU", 4); CK(ldab < kl + ku + 1, "GBEQU", 6);
    cd *A = gb_load(k, a[4], ldab, m, n, kl, ku, ku);
    double *r = ral(m), *c = ral(n), rc, cc, am;
    if (A && r && c) {
        is(info, 0, lin_geequ(m, n, A, m, r, c, &rc, &cc, &am, b2, KFLT(k)));
        str_(k, a[6], r, m); str_(k, a[7], c, n);
        srl(k, a[8], 0, rc); srl(k, a[9], 0, cc); srl(k, a[10], 0, am);
    }
    free(A); free(r); free(c);
}
static void g_gbequ(int k, int w, void **a) { g_gbequ_(k, w, a, 0); }
static void g_gbequb(int k, int w, void **a) { g_gbequ_(k, w, a, 1); }
static void g_laqgb(int k, int w, void **a) {
    long m = NI(0), n = NI(1), kl = NI(2), ku = NI(3), ldab = NI(5);
    cd *A = gb_load(k, a[4], ldab, m, n, kl, ku, ku);
    double *r = ldr(k, a[6], m), *c = ldr(k, a[7], n);
    if (A && r && c) {
        char e = lin_laqge(m, n, A, m, r, c, NR(8), NR(9), NR(10), KFLT(k));
        *(char *)a[11] = e;
        for (long j = 0; j < n; j++)
            for (long i = MAX(0, j - ku); i <= MIN(m - 1, j + kl); i++) sel(k, a[4], ku + i - j + j * ldab, A[i + j * m]);
    }
    free(A); free(r); free(c);
}
/* triangulares */
static void g_trtrs(int k, int w, void **a) {
    INF(9);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), nr = NI(4), lda = NI(6), ldb = NI(8);
    CK(u != 'U' && u != 'L', "TRTRS", 1); CK(md < 0, "TRTRS", 2); CK(dg != 'N' && dg != 'U', "TRTRS", 3);
    CK(n < 0, "TRTRS", 4); CK(nr < 0, "TRTRS", 5); CK(lda < MAX(1, n), "TRTRS", 7); CK(ldb < MAX(1, n), "TRTRS", 9);
    if (n == 0) return;
    cd *A = ldm(k, a[5], lda, n, n), *B = ldm(k, a[7], ldb, n, nr);
    if (A && B) {
        long r = 0;
        if (dg == 'N') for (long i = 0; i < n; i++) if (cz(A[i + i * n])) { r = i + 1; break; }
        is(info, 0, r);
        if (!r) { ztrsm_l(u == 'U', md, dg == 'U', n, nr, A, n, B, n); stm(k, a[7], ldb, B, n, nr); }
    }
    free(A); free(B);
}
static void g_trtri(int k, int w, void **a) {
    INF(5);
    int u = CH(0), dg = CH(1);
    long n = NI(2), lda = NI(4);
    CK(u != 'U' && u != 'L', "TRTRI", 1); CK(dg != 'N' && dg != 'U', "TRTRI", 2); CK(n < 0, "TRTRI", 3); CK(lda < MAX(1, n), "TRTRI", 5);
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n);
    if (!A) return;
    long r = lin_trtri(u == 'U', dg == 'U', n, A, n);
    is(info, 0, r);
    if (!r) for (long j = 0; j < n; j++) for (long i = (u == 'U' ? 0 : j); i <= (u == 'U' ? j : n - 1); i++) {
        if (i == j && dg == 'U') continue;
        sel(k, a[3], i + j * lda, A[i + j * n]);
    }
    free(A);
}
static void g_trcon(int k, int w, void **a) {
    INF(9);
    int nk = nk_1i(CH(0)), u = CH(1), dg = CH(2);
    long n = NI(3), lda = NI(5);
    CK(nk < 0, "TRCON", 1); CK(u != 'U' && u != 'L', "TRCON", 2); CK(dg != 'N' && dg != 'U', "TRCON", 3);
    CK(n < 0, "TRCON", 4); CK(lda < MAX(1, n), "TRCON", 6);
    srl(k, a[6], 0, 0);
    if (n == 0) { srl(k, a[6], 0, 1); return; }
    cd *T = tr_load(k, a[4], lda, u == 'U', dg == 'U', n, n);
    if (!T) return;
    double an = nrm_full(nk, n, n, T, n);
    if (an > 0 && !lin_trtri(u == 'U', 0, n, T, n)) srl(k, a[6], 0, rc_tail(nk, n, T, an));
    free(T);
}
static void g_tptrs(int k, int w, void **a) {
    INF(8);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), nr = NI(4), ldb = NI(7);
    CK(u != 'U' && u != 'L', "TPTRS", 1); CK(md < 0, "TPTRS", 2); CK(dg != 'N' && dg != 'U', "TPTRS", 3);
    CK(n < 0, "TPTRS", 4); CK(nr < 0, "TPTRS", 5); CK(ldb < MAX(1, n), "TPTRS", 8);
    if (n == 0) return;
    cd *A = pk_load(k, a[5], u == 'U', n), *B = ldm(k, a[6], ldb, n, nr);
    if (A && B) {
        long r = 0;
        if (dg == 'N') for (long i = 0; i < n; i++) if (cz(A[i + i * n])) { r = i + 1; break; }
        is(info, 0, r);
        if (!r) { ztrsm_l(u == 'U', md, dg == 'U', n, nr, A, n, B, n); stm(k, a[6], ldb, B, n, nr); }
    }
    free(A); free(B);
}
static void g_tptri(int k, int w, void **a) {
    INF(4);
    int u = CH(0), dg = CH(1);
    long n = NI(2);
    CK(u != 'U' && u != 'L', "TPTRI", 1); CK(dg != 'N' && dg != 'U', "TPTRI", 2); CK(n < 0, "TPTRI", 3);
    if (n == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n);
    if (!A) return;
    long r = lin_trtri(u == 'U', dg == 'U', n, A, n);
    is(info, 0, r);
    if (!r) {
        if (dg == 'U') for (long i = 0; i < n; i++) A[i + i * n] = gel(k, a[3], pk_ix(u == 'U', n, i, i));
        pk_store(k, a[3], u == 'U', n, A);
    }
    free(A);
}
static void g_tpcon(int k, int w, void **a) {
    INF(8);
    int nk = nk_1i(CH(0)), u = CH(1), dg = CH(2);
    long n = NI(3);
    CK(nk < 0, "TPCON", 1); CK(u != 'U' && u != 'L', "TPCON", 2); CK(dg != 'N' && dg != 'U', "TPCON", 3); CK(n < 0, "TPCON", 4);
    srl(k, a[5], 0, 0);
    if (n == 0) { srl(k, a[5], 0, 1); return; }
    cd *T = pk_load(k, a[4], u == 'U', n);
    if (!T) return;
    if (dg == 'U') for (long i = 0; i < n; i++) T[i + i * n] = 1;
    double an = nrm_full(nk, n, n, T, n);
    if (an > 0 && !lin_trtri(u == 'U', 0, n, T, n)) srl(k, a[5], 0, rc_tail(nk, n, T, an));
    free(T);
}
static void g_tbtrs(int k, int w, void **a) {
    INF(10);
    int u = CH(0), md = mdk(k, CH(1)), dg = CH(2);
    long n = NI(3), kd = NI(4), nr = NI(5), ldab = NI(7), ldb = NI(9);
    CK(u != 'U' && u != 'L', "TBTRS", 1); CK(md < 0, "TBTRS", 2); CK(dg != 'N' && dg != 'U', "TBTRS", 3);
    CK(n < 0, "TBTRS", 4); CK(kd < 0, "TBTRS", 5); CK(nr < 0, "TBTRS", 6); CK(ldab < kd + 1, "TBTRS", 8); CK(ldb < MAX(1, n), "TBTRS", 10);
    if (n == 0) return;
    cd *A = sb_load(k, a[6], ldab, u == 'U', n, kd), *B = ldm(k, a[8], ldb, n, nr);
    if (A && B) {
        long r = 0;
        if (dg == 'N') for (long i = 0; i < n; i++) if (cz(A[i + i * n])) { r = i + 1; break; }
        is(info, 0, r);
        if (!r) { ztrsm_l(u == 'U', md, dg == 'U', n, nr, A, n, B, n); stm(k, a[8], ldb, B, n, nr); }
    }
    free(A); free(B);
}
static void g_tbcon(int k, int w, void **a) {
    INF(10);
    int nk = nk_1i(CH(0)), u = CH(1), dg = CH(2);
    long n = NI(3), kd = NI(4), ldab = NI(6);
    CK(nk < 0, "TBCON", 1); CK(u != 'U' && u != 'L', "TBCON", 2); CK(dg != 'N' && dg != 'U', "TBCON", 3);
    CK(n < 0, "TBCON", 4); CK(kd < 0, "TBCON", 5); CK(ldab < kd + 1, "TBCON", 7);
    srl(k, a[7], 0, 0);
    if (n == 0) { srl(k, a[7], 0, 1); return; }
    cd *T = sb_load(k, a[5], ldab, u == 'U', n, kd);
    if (!T) return;
    if (dg == 'U') for (long i = 0; i < n; i++) T[i + i * n] = 1;
    double an = nrm_full(nk, n, n, T, n);
    if (an > 0 && !lin_trtri(u == 'U', 0, n, T, n)) srl(k, a[7], 0, rc_tail(nk, n, T, an));
    free(T);
}
static void g_lauum(int k, int w, void **a) {
    INF(4);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', "LAUUM", 1); CK(n < 0, "LAUUM", 2); CK(lda < MAX(1, n), "LAUUM", 4);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    if (!A) return;
    lin_lauum(u == 'U', n, A, n);
    st_tri(k, a[2], lda, A, n, u == 'U');
    free(A);
}
/* Bunch-Kaufman: herm = 1 para xHE*, xHP* */
static void g_sytrf_(int k, int w, void **a, int herm, int lwi) {
    /* (uplo, n, a, lda, ipiv, [work, lwork,] info) */
    INF(lwi ? 7 : 5);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    const char *nm = herm ? "HETRF" : "SYTRF";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    if (lwi) { long lw = NI(6); CK(lw < 1 && lw != -1, nm, 7); if (la_qry(k, a[5], lw, n * 32)) return; }
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    long *p = lal(n);
    if (A && p) {
        is(info, 0, lin_sytf2(u == 'U', n, A, n, p, herm));
        st_tri(k, a[2], lda, A, n, u == 'U');
        stpiv(VI(4), p, n);
    }
    free(A); free(p);
}
static void g_sytf2(int k, int w, void **a) { g_sytrf_(k, w, a, 0, 0); }
static void g_sytrf(int k, int w, void **a) { g_sytrf_(k, w, a, 0, 1); }
static void g_hetf2(int k, int w, void **a) { g_sytrf_(k, w, a, 1, 0); }
static void g_hetrf(int k, int w, void **a) { g_sytrf_(k, w, a, 1, 1); }
static void g_sytrs_(int k, int w, void **a, int herm) {
    INF(8);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7);
    const char *nm = herm ? "HETRS" : "SYTRS";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 8);
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = ldpiv(VI(5), n);
    if (A && B && p) { lin_sytrs(u == 'U', n, nr, A, n, p, B, n, herm); stm(k, a[6], ldb, B, n, nr); }
    free(A); free(B); free(p);
}
static void g_sytrs(int k, int w, void **a) { g_sytrs_(k, w, a, 0); }
static void g_hetrs(int k, int w, void **a) { g_sytrs_(k, w, a, 1); }
/* xSYTRS2 recebe o mesmo fator de xSYTRF (a referência converte internamente); work não é usado */
static void g_sytrs2(int k, int w, void **a) { void *b[9]; for (int i = 0; i < 8; i++) b[i] = a[i]; b[8] = a[9]; g_sytrs_(k, w, b, 0); }
static void g_hetrs2(int k, int w, void **a) { void *b[9]; for (int i = 0; i < 8; i++) b[i] = a[i]; b[8] = a[9]; g_sytrs_(k, w, b, 1); }
static void g_sysv_(int k, int w, void **a, int herm) {
    INF(10);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7), lw = NI(9);
    const char *nm = herm ? "HESV" : "SYSV";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 8);
    CK(lw < 1 && lw != -1, nm, 10);
    if (la_qry(k, a[8], lw, n * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p) {
        long r = lin_sytf2(u == 'U', n, A, n, p, herm);
        is(info, 0, r);
        st_tri(k, a[3], lda, A, n, u == 'U');
        stpiv(VI(5), p, n);
        if (!r) { lin_sytrs(u == 'U', n, nr, A, n, p, B, n, herm); stm(k, a[6], ldb, B, n, nr); }
    }
    free(A); free(B); free(p);
}
static void g_sysv(int k, int w, void **a) { g_sysv_(k, w, a, 0); }
static void g_hesv(int k, int w, void **a) { g_sysv_(k, w, a, 1); }
static void g_sytri_(int k, int w, void **a, int herm, int ii) {
    INF(ii);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    const char *nm = herm ? "HETRI" : "SYTRI";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    long *p = ldpiv(VI(4), n);
    if (A && p) {
        long r = lin_sytri(u == 'U', n, A, n, p, herm);
        is(info, 0, r);
        if (!r) st_tri(k, a[2], lda, A, n, u == 'U');
    }
    free(A); free(p);
}
static void g_sytri(int k, int w, void **a) { g_sytri_(k, w, a, 0, 6); }
static void g_hetri(int k, int w, void **a) { g_sytri_(k, w, a, 1, 6); }
static void g_sytri2(int k, int w, void **a) {
    long lw = NI(6);
    if (la_qry(k, a[5], lw, NI(1) + 2)) { is(VI(7), 0, 0); return; }
    g_sytri_(k, w, a, 0, 7);
}
static void g_hetri2(int k, int w, void **a) {
    long lw = NI(6);
    if (la_qry(k, a[5], lw, NI(1) + 2)) { is(VI(7), 0, 0); return; }
    g_sytri_(k, w, a, 1, 7);
}
static void g_sytri2x(int k, int w, void **a) { g_sytri_(k, w, a, 0, 7); }
static void g_hetri2x(int k, int w, void **a) { g_sytri_(k, w, a, 1, 7); }
static void g_sycon_(int k, int w, void **a, int herm) {
    /* (uplo, n, a, lda, ipiv, anorm, rcond, work, [iwork real], info) */
    int c = KCPLX(k);
    INF((herm || c) ? 8 : 9);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    double anorm = NR(5);
    const char *nm = herm ? "HECON" : "SYCON";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4); CK(anorm < 0, nm, 6);
    srl(k, a[6], 0, 0);
    if (n == 0) { srl(k, a[6], 0, 1); return; }
    if (anorm <= 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *X = zal(n * n);
    long *p = ldpiv(VI(4), n);
    if (A && X && p) {
        int ok = 1;
        for (long i = 0; i < n; i++) if (p[i] > 0 && cz(A[i + i * n])) ok = 0;
        if (ok) {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            lin_sytrs(u == 'U', n, n, A, n, p, X, n, herm);
            srl(k, a[6], 0, rc_tail(1, n, X, anorm));
        }
    }
    free(A); free(X); free(p);
}
static void g_sycon(int k, int w, void **a) { g_sycon_(k, w, a, 0); }
static void g_hecon(int k, int w, void **a) { g_sycon_(k, w, a, 1); }
/* empacotadas simétricas/hermitianas indefinidas */
static void g_sptrf_(int k, int w, void **a, int herm) {
    INF(4);
    int u = CH(0);
    long n = NI(1);
    const char *nm = herm ? "HPTRF" : "SPTRF";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], u == 'U', n);
    long *p = lal(n);
    if (A && p) {
        is(info, 0, lin_sytf2(u == 'U', n, A, n, p, herm));
        pk_store(k, a[2], u == 'U', n, A);
        stpiv(VI(3), p, n);
    }
    free(A); free(p);
}
static void g_sptrf(int k, int w, void **a) { g_sptrf_(k, w, a, 0); }
static void g_hptrf(int k, int w, void **a) { g_sptrf_(k, w, a, 1); }
static void g_sptrs_(int k, int w, void **a, int herm) {
    INF(7);
    int u = CH(0);
    long n = NI(1), nr = NI(2), ldb = NI(6);
    const char *nm = herm ? "HPTRS" : "SPTRS";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(ldb < MAX(1, n), nm, 7);
    if (n == 0 || nr == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n), *B = ldm(k, a[5], ldb, n, nr);
    long *p = ldpiv(VI(4), n);
    if (A && B && p) { lin_sytrs(u == 'U', n, nr, A, n, p, B, n, herm); stm(k, a[5], ldb, B, n, nr); }
    free(A); free(B); free(p);
}
static void g_sptrs(int k, int w, void **a) { g_sptrs_(k, w, a, 0); }
static void g_hptrs(int k, int w, void **a) { g_sptrs_(k, w, a, 1); }
static void g_spsv_(int k, int w, void **a, int herm) {
    INF(7);
    int u = CH(0);
    long n = NI(1), nr = NI(2), ldb = NI(6);
    const char *nm = herm ? "HPSV" : "SPSV";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(ldb < MAX(1, n), nm, 7);
    if (n == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n), *B = ldm(k, a[5], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p) {
        long r = lin_sytf2(u == 'U', n, A, n, p, herm);
        is(info, 0, r);
        pk_store(k, a[3], u == 'U', n, A);
        stpiv(VI(4), p, n);
        if (!r) { lin_sytrs(u == 'U', n, nr, A, n, p, B, n, herm); stm(k, a[5], ldb, B, n, nr); }
    }
    free(A); free(B); free(p);
}
static void g_spsv(int k, int w, void **a) { g_spsv_(k, w, a, 0); }
static void g_hpsv(int k, int w, void **a) { g_spsv_(k, w, a, 1); }
static void g_sptri_(int k, int w, void **a, int herm) {
    INF(5);
    int u = CH(0);
    long n = NI(1);
    const char *nm = herm ? "HPTRI" : "SPTRI";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], u == 'U', n);
    long *p = ldpiv(VI(3), n);
    if (A && p) {
        long r = lin_sytri(u == 'U', n, A, n, p, herm);
        is(info, 0, r);
        if (!r) pk_store(k, a[2], u == 'U', n, A);
    }
    free(A); free(p);
}
static void g_sptri(int k, int w, void **a) { g_sptri_(k, w, a, 0); }
static void g_hptri(int k, int w, void **a) { g_sptri_(k, w, a, 1); }
static void g_spcon_(int k, int w, void **a, int herm) {
    /* (uplo, n, ap, ipiv, anorm, rcond, work, [iwork real], info) */
    INF((herm || KCPLX(k)) ? 7 : 8);
    int u = CH(0);
    long n = NI(1);
    double anorm = NR(4);
    const char *nm = herm ? "HPCON" : "SPCON";
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(anorm < 0, nm, 5);
    srl(k, a[5], 0, 0);
    if (n == 0) { srl(k, a[5], 0, 1); return; }
    if (anorm <= 0) return;
    cd *A = pk_load(k, a[2], u == 'U', n), *X = zal(n * n);
    long *p = ldpiv(VI(3), n);
    if (A && X && p) {
        int ok = 1;
        for (long i = 0; i < n; i++) if (p[i] > 0 && cz(A[i + i * n])) ok = 0;
        if (ok) {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            lin_sytrs(u == 'U', n, n, A, n, p, X, n, herm);
            srl(k, a[5], 0, rc_tail(1, n, X, anorm));
        }
    }
    free(A); free(X); free(p);
}
static void g_spcon(int k, int w, void **a) { g_spcon_(k, w, a, 0); }
static void g_hpcon(int k, int w, void **a) { g_spcon_(k, w, a, 1); }
/* Cholesky com pivô (xPSTRF/xPSTF2): (uplo, n, a, lda, piv, rank, tol, work, info) */
static void g_pstrf(int k, int w, void **a) {
    INF(8);
    int u = CH(0), up = u == 'U';
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', "PSTRF", 1); CK(n < 0, "PSTRF", 2); CK(lda < MAX(1, n), "PSTRF", 4);
    if (n == 0) { is(VI(5), 0, 0); return; }
    cd *A = ldm(k, a[2], lda, n, n);
    long *p = lal(n);
    if (!A || !p) { free(A); free(p); return; }
    zfull(A, n, n, up, 1);
    for (long i = 0; i < n; i++) p[i] = i + 1;
    double tol = NR(6), dmax = 0;
    for (long i = 0; i < n; i++) dmax = MAX(dmax, CR(A[i + i * n]));
    if (tol < 0) tol = (double)n * la_lamch("E", KFLT(k)) * dmax;
    long rank = n, r = 0;
    /* fator L L^H com pivô simétrico, no triângulo inferior de A cheia */
    for (long j = 0; j < n; j++) {
        long q = j;
        double best = -1;
        for (long i = j; i < n; i++) {
            double v = CR(A[i + i * n]);
            for (long l = 0; l < j; l++) v -= CR(A[i + l * n]) * CR(A[i + l * n]) + CI(A[i + l * n]) * CI(A[i + l * n]);
            if (v > best) { best = v; q = i; }
        }
        if (j == 0 && best <= 0) { rank = 0; r = 1; break; }
        if (best <= tol) { rank = j; r = 1; break; }
        if (q != j) {
            /* troca simétrica das linhas/colunas j e q da matriz cheia (as colunas < j são de L) */
            zswapr(n, &A[j], n, &A[q], n);
            zswapr(n, &A[j * n], 1, &A[q * n], 1);
            long t = p[j]; p[j] = p[q]; p[q] = t;
        }
        double ajj = CR(A[j + j * n]);
        for (long l = 0; l < j; l++) ajj -= CR(A[j + l * n]) * CR(A[j + l * n]) + CI(A[j + l * n]) * CI(A[j + l * n]);
        ajj = sqrt(ajj);
        A[j + j * n] = ajj;
        for (long i = j + 1; i < n; i++) {
            cd s = A[i + j * n];
            for (long l = 0; l < j; l++) s -= cmul(A[i + l * n], ccj(A[j + l * n]));
            A[i + j * n] = csc(1 / ajj, s);
        }
    }
    /* devolve no triângulo pedido: up = L^H */
    for (long j = 0; j < n; j++)
        for (long i = j; i < n; i++) {
            cd v = A[i + j * n];
            if (up) sel(k, a[2], j + i * lda, ccj(v)); else sel(k, a[2], i + j * lda, v);
        }
    stpiv(VI(4), p, n);
    is(VI(5), 0, rank);
    is(info, 0, r);
    free(A); free(p);
}

/* ================================================================ fatorações ortogonais */
static void g_qrfam(int k, int w, void **a, int tipo, int lwi) {
    /* (m, n, a, lda, tau, work, [lwork,] info) */
    INF(lwi ? 7 : 6);
    static const char *nm[] = {"GEQRF", "GELQF", "GEQLF", "GERQF"};
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, nm[tipo], 1); CK(n < 0, nm[tipo], 2); CK(lda < MAX(1, m), nm[tipo], 4);
    if (lwi) { long lw = NI(6); CK(lw < MAX(1, tipo == 1 || tipo == 3 ? m : n) && lw != -1, nm[tipo], 7); if (la_qry(k, a[5], lw, (tipo == 1 || tipo == 3 ? m : n) * 32)) return; }
    long mn = MIN(m, n);
    if (mn == 0) { if (lwi) wq(k, a[5], 1); return; }
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(mn);
    if (A && tau) {
        if (tipo == 0) ort_geqr2(m, n, A, m, tau);
        else if (tipo == 1) ort_gelq2(m, n, A, m, tau);
        else if (tipo == 2) ort_geql2(m, n, A, m, tau);
        else ort_gerq2(m, n, A, m, tau);
        stm(k, a[2], lda, A, m, n);
        stv(k, a[4], tau, mn);
    }
    free(A); free(tau);
}
static void g_geqr2(int k, int w, void **a) { g_qrfam(k, w, a, 0, 0); }
static void g_geqrf(int k, int w, void **a) { g_qrfam(k, w, a, 0, 1); }
static void g_gelq2(int k, int w, void **a) { g_qrfam(k, w, a, 1, 0); }
static void g_gelqf(int k, int w, void **a) { g_qrfam(k, w, a, 1, 1); }
static void g_geql2(int k, int w, void **a) { g_qrfam(k, w, a, 2, 0); }
static void g_geqlf(int k, int w, void **a) { g_qrfam(k, w, a, 2, 1); }
static void g_gerq2(int k, int w, void **a) { g_qrfam(k, w, a, 3, 0); }
static void g_gerqf(int k, int w, void **a) { g_qrfam(k, w, a, 3, 1); }
/* xGEQP3: real (m, n, a, lda, jpvt, tau, work, lwork, info); complexo (+ rwork antes de info) */
static void g_geqp3(int k, int w, void **a) {
    INF(KCPLX(k) ? 9 : 8);
    long m = NI(0), n = NI(1), lda = NI(3), lw = NI(7);
    CK(m < 0, "GEQP3", 1); CK(n < 0, "GEQP3", 2); CK(lda < MAX(1, m), "GEQP3", 4);
    CK(lw < (KCPLX(k) ? n + 1 : 3 * n + 1) && lw != -1, "GEQP3", 8);
    if (la_qry(k, a[6], lw, (KCPLX(k) ? n + 1 : 3 * n + 1) + n * 32)) return;
    long mn = MIN(m, n);
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(mn);
    long *p = ldpiv(VI(4), n);
    if (A && tau && p) {
        ort_geqp3(m, n, A, m, p, tau);
        stm(k, a[2], lda, A, m, n); stv(k, a[5], tau, mn); stpiv(VI(4), p, n);
    }
    free(A); free(tau); free(p);
}
/* xGEQPF (antiga): real (m, n, a, lda, jpvt, tau, work, info); complexo (+ rwork) */
static void g_geqpf(int k, int w, void **a) {
    INF(KCPLX(k) ? 8 : 7);
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, "GEQPF", 1); CK(n < 0, "GEQPF", 2); CK(lda < MAX(1, m), "GEQPF", 4);
    long mn = MIN(m, n);
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(mn);
    long *p = ldpiv(VI(4), n);
    if (A && tau && p) {
        ort_geqp3(m, n, A, m, p, tau);
        stm(k, a[2], lda, A, m, n); stv(k, a[5], tau, mn); stpiv(VI(4), p, n);
    }
    free(A); free(tau); free(p);
}
/* xORGQR & cia.: (m, n, k, a, lda, tau, work, [lwork,] info) */
static void g_orgfam(int k, int w, void **a, int tipo, int lwi) {
    INF(lwi ? 8 : 7);
    static const char *nr_[] = {"ORGQR", "ORGLQ", "ORGQL", "ORGRQ"}, *nc_[] = {"UNGQR", "UNGLQ", "UNGQL", "UNGRQ"};
    const char *nm = KCPLX(k) ? nc_[tipo] : nr_[tipo];
    long m = NI(0), n = NI(1), kk = NI(2), lda = NI(4);
    int rows = tipo == 1 || tipo == 3;
    CK(m < 0, nm, 1);
    CK(rows ? n < m : (n < 0 || n > m), nm, 2);
    CK(kk < 0 || kk > (rows ? m : n), nm, 3);
    CK(lda < MAX(1, m), nm, 5);
    if (lwi) { long lw = NI(7); CK(lw < MAX(1, rows ? m : n) && lw != -1, nm, 8); if (la_qry(k, a[6], lw, (rows ? m : n) * 32)) return; }
    if (m == 0 || n == 0) return;
    cd *A = ldm(k, a[3], lda, m, n), *tau = ldv(k, a[5], kk > 0 ? kk : 1);
    if (A && tau) { ort_gen(tipo, m, n, kk, A, m, tau); stm(k, a[3], lda, A, m, n); }
    free(A); free(tau);
}
static void g_org2r(int k, int w, void **a) { g_orgfam(k, w, a, 0, 0); }
static void g_orgqr(int k, int w, void **a) { g_orgfam(k, w, a, 0, 1); }
static void g_orgl2(int k, int w, void **a) { g_orgfam(k, w, a, 1, 0); }
static void g_orglq(int k, int w, void **a) { g_orgfam(k, w, a, 1, 1); }
static void g_org2l(int k, int w, void **a) { g_orgfam(k, w, a, 2, 0); }
static void g_orgql(int k, int w, void **a) { g_orgfam(k, w, a, 2, 1); }
static void g_orgr2(int k, int w, void **a) { g_orgfam(k, w, a, 3, 0); }
static void g_orgrq(int k, int w, void **a) { g_orgfam(k, w, a, 3, 1); }
/* xORMQR & cia.: (side, trans, m, n, k, a, lda, tau, c, ldc, work, [lwork,] info) */
static void g_ormfam(int k, int w, void **a, int tipo, int lwi) {
    INF(lwi ? 12 : 11);
    static const char *nr_[] = {"ORMQR", "ORMLQ", "ORMQL", "ORMRQ"}, *nc_[] = {"UNMQR", "UNMLQ", "UNMQL", "UNMRQ"};
    const char *nm = KCPLX(k) ? nc_[tipo] : nr_[tipo];
    int sd = CH(0), tr = CH(1);
    long m = NI(2), n = NI(3), kk = NI(4), lda = NI(6), ldc = NI(9);
    int left = sd == 'L', ct = tr != 'N';
    long nq = left ? m : n, nw = left ? n : m;
    int rows = tipo == 1 || tipo == 3;
    CK(sd != 'L' && sd != 'R', nm, 1);
    CK(tr != 'N' && tr != (KCPLX(k) ? 'C' : 'T'), nm, 2);
    CK(m < 0, nm, 3); CK(n < 0, nm, 4); CK(kk < 0 || kk > nq, nm, 5);
    CK(lda < MAX(1, rows ? kk : nq), nm, 7); CK(ldc < MAX(1, m), nm, 10);
    if (lwi) { long lw = NI(11); CK(lw < MAX(1, nw) && lw != -1, nm, 12); if (la_qry(k, a[10], lw, MAX(1, nw) * 32)) return; }
    if (m == 0 || n == 0 || kk == 0) return;
    cd *A = rows ? ldm(k, a[5], lda, kk, nq) : ldm(k, a[5], lda, nq, kk), *tau = ldv(k, a[7], kk), *C = ldm(k, a[8], ldc, m, n);
    if (A && tau && C) { ort_mul(tipo, left, ct, m, n, kk, A, rows ? kk : nq, tau, C, m); stm(k, a[8], ldc, C, m, n); }
    free(A); free(tau); free(C);
}
static void g_orm2r(int k, int w, void **a) { g_ormfam(k, w, a, 0, 0); }
static void g_ormqr(int k, int w, void **a) { g_ormfam(k, w, a, 0, 1); }
static void g_orml2(int k, int w, void **a) { g_ormfam(k, w, a, 1, 0); }
static void g_ormlq(int k, int w, void **a) { g_ormfam(k, w, a, 1, 1); }
static void g_orm2l(int k, int w, void **a) { g_ormfam(k, w, a, 2, 0); }
static void g_ormql(int k, int w, void **a) { g_ormfam(k, w, a, 2, 1); }
static void g_ormr2(int k, int w, void **a) { g_ormfam(k, w, a, 3, 0); }
static void g_ormrq(int k, int w, void **a) { g_ormfam(k, w, a, 3, 1); }
static void g_gels(int k, int w, void **a) {
    INF(10);
    int tr = CH(0);
    long m = NI(1), n = NI(2), nr = NI(3), lda = NI(5), ldb = NI(7), lw = NI(9);
    int ct = tr != 'N';
    CK(tr != 'N' && tr != (KCPLX(k) ? 'C' : 'T'), "GELS", 1);
    CK(m < 0, "GELS", 2); CK(n < 0, "GELS", 3); CK(nr < 0, "GELS", 4);
    CK(lda < MAX(1, m), "GELS", 6); CK(ldb < MAX(1, MAX(m, n)), "GELS", 8);
    CK(lw < MAX(1, MIN(m, n) + MAX(MIN(m, n), nr)) && lw != -1, "GELS", 10);
    if (la_qry(k, a[8], lw, MIN(m, n) + MAX(MIN(m, n), nr) * 32)) return;
    long mx = MAX(m, n);
    cd *A = ldm(k, a[4], lda, m, n), *B = ldm(k, a[6], ldb, mx, nr);
    if (A && B) {
        long r = ort_gels(ct, m, n, nr, A, m, B, mx);
        is(info, 0, r);
        stm(k, a[4], lda, A, m, n);
        if (!r) stm(k, a[6], ldb, B, mx, nr);
    }
    free(A); free(B);
}
/* mínimos quadrados de norma mínima pela SVD (xGELSS, xGELSD) */
static long ls_svd(long m, long n, long nr, cd *A, long lda, cd *B, long ldb, double *s, double rcond, long *rank, int flt) {
    long mn = MIN(m, n), mx = MAX(m, n);
    cd *U = zal(m * mn), *VH = zal(mn * n);
    if (!U || !VH) { free(U); free(VH); return 0; }
    long info = svd_core(m, n, A, lda, s, U, m, mn, VH, mn, mn);
    double th = rcond < 0 ? la_lamch("E", flt) : rcond;
    th *= mn > 0 ? s[0] : 0;
    long r = 0;
    for (long i = 0; i < mn; i++) if (s[i] > th) r++;
    *rank = r;
    cd *X = zal(n * (nr > 0 ? nr : 1)), *Y = zal(mn * (nr > 0 ? nr : 1));
    if (X && Y) {
        /* Y = S^-1 U^H B (só as r primeiras), X = V Y */
        for (long c = 0; c < nr; c++)
            for (long i = 0; i < r; i++) {
                cd t = 0;
                for (long l = 0; l < m; l++) t += cmul(ccj(U[l + i * m]), B[l + c * ldb]);
                Y[i + c * mn] = csc(1 / s[i], t);
            }
        for (long c = 0; c < nr; c++)
            for (long j = 0; j < n; j++) {
                cd t = 0;
                for (long i = 0; i < r; i++) t += cmul(ccj(VH[i + j * mn]), Y[i + c * mn]);
                X[j + c * n] = t;
            }
        for (long c = 0; c < nr; c++) for (long i = 0; i < mx; i++) B[i + c * ldb] = i < n ? X[i + c * n] : 0;
    }
    /* A sai com as linhas de V^H (como a referência deixa os vetores singulares à direita) */
    for (long j = 0; j < n; j++) for (long i = 0; i < mn; i++) A[i + j * lda] = VH[i + j * mn];
    free(U); free(VH); free(X); free(Y);
    return info;
}
static void g_gelss_(int k, int w, void **a, int dd) {
    /* gelss: real (m, n, nrhs, a, lda, b, ldb, s, rcond, rank, work, lwork, info), complexo + rwork
     * gelsd: real (... work, lwork, iwork, info), complexo (... work, lwork, rwork, iwork, info) */
    int c = KCPLX(k);
    INF(dd ? (c ? 14 : 13) : (c ? 13 : 12));
    const char *nm = dd ? "GELSD" : "GELSS";
    long m = NI(0), n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(6), lw = NI(11);
    CK(m < 0, nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, m), nm, 5); CK(ldb < MAX(1, MAX(m, n)), nm, 7);
    long mn = MIN(m, n), mx = MAX(m, n);
    if (lw == -1) {
        wq(k, a[10], 3 * mn + MAX(2 * mn, MAX(mx, nr)) + mn * 32);
        if (dd) {
            if (c) { srl(k, a[12], 0, 10 * mn + 2 * mn * 25 + 8 * mn + 3 * 25 * nr + 26 * 26); is(VI(13), 0, MAX(1, 3 * mn * 4 + 11 * mn)); }
            else is(VI(12), 0, MAX(1, 3 * mn * 4 + 11 * mn));
        }
        return;
    }
    cd *A = ldm(k, a[3], lda, m, n), *B = ldm(k, a[5], ldb, mx, nr);
    double *s = ral(mn), rank_r = 0;
    (void)rank_r;
    if (A && B && s) {
        long rank = 0;
        long r = ls_svd(m, n, nr, A, m, B, mx, s, NR(8), &rank, KFLT(k));
        is(info, 0, r);
        str_(k, a[7], s, mn);
        is(VI(9), 0, rank);
        stm(k, a[3], lda, A, m, n);
        stm(k, a[5], ldb, B, mx, nr);
    }
    free(A); free(B); free(s);
}
static void g_gelss(int k, int w, void **a) { g_gelss_(k, w, a, 0); }
static void g_gelsd(int k, int w, void **a) { g_gelss_(k, w, a, 1); }
/* xGELSY: real (m, n, nrhs, a, lda, b, ldb, jpvt, rcond, rank, work, lwork, info), complexo + rwork
 * xGELSX (antiga): real (m, n, nrhs, a, lda, b, ldb, jpvt, rcond, rank, work, info), complexo + rwork */
static void g_gelsy_(int k, int w, void **a, int lwi) {
    int c = KCPLX(k);
    INF(lwi ? (c ? 13 : 12) : (c ? 12 : 11));
    const char *nm = lwi ? "GELSY" : "GELSX";
    long m = NI(0), n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(6);
    CK(m < 0, nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, m), nm, 5); CK(ldb < MAX(1, MAX(m, n)), nm, 7);
    long mn = MIN(m, n), mx = MAX(m, n);
    if (lwi && la_qry(k, a[10], NI(11), mn + 3 * n + 1 + MAX(2 * mn, nr) + n * 32)) return;
    cd *A = ldm(k, a[3], lda, m, n), *B = ldm(k, a[5], ldb, mx, nr);
    long *p = ldpiv(VI(7), n);
    if (A && B && p) {
        long rank = ort_gelsy(m, n, nr, A, m, B, mx, p, NR(8));
        is(VI(9), 0, rank);
        stm(k, a[3], lda, A, m, n); stm(k, a[5], ldb, B, mx, nr); stpiv(VI(7), p, n);
    }
    free(A); free(B); free(p);
}
static void g_gelsy(int k, int w, void **a) { g_gelsy_(k, w, a, 1); }
static void g_gelsx(int k, int w, void **a) { g_gelsy_(k, w, a, 0); }

/* ================================================================ SVD */
/* xGESVD: real (jobu, jobvt, m, n, a, lda, s, u, ldu, vt, ldvt, work, lwork, info), complexo (+ rwork) */
static void g_gesvd(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 14 : 13);
    int ju = CH(0), jv = CH(1);
    long m = NI(2), n = NI(3), lda = NI(5), ldu = NI(8), ldvt = NI(10), lw = NI(12);
    long mn = MIN(m, n);
    CK(!(ju == 'A' || ju == 'S' || ju == 'O' || ju == 'N'), "GESVD", 1);
    CK(!(jv == 'A' || jv == 'S' || jv == 'O' || jv == 'N') || (ju == 'O' && jv == 'O'), "GESVD", 2);
    CK(m < 0, "GESVD", 3); CK(n < 0, "GESVD", 4); CK(lda < MAX(1, m), "GESVD", 6);
    CK(ldu < 1 || ((ju == 'A' || ju == 'S') && ldu < m), "GESVD", 9);
    CK(ldvt < 1 || (jv == 'A' && ldvt < n) || (jv == 'S' && ldvt < mn), "GESVD", 11);
    long need = c ? 2 * mn + MAX(m, n) : MAX(3 * mn + MAX(m, n), 5 * mn);
    CK(lw < MAX(1, need) && lw != -1, "GESVD", 13);
    if (la_qry(k, a[11], lw, need + mn * 32)) return;
    if (mn == 0) return;
    long uc = ju == 'A' ? m : (ju == 'S' || ju == 'O') ? mn : 0;
    long vr = jv == 'A' ? n : (jv == 'S' || jv == 'O') ? mn : 0;
    cd *A = ldm(k, a[4], lda, m, n), *U = uc ? zal(m * uc) : 0, *VH = vr ? zal(vr * n) : 0;
    double *s = ral(mn);
    if (A && s && (!uc || U) && (!vr || VH)) {
        long r = svd_core(m, n, A, m, s, U, m, uc, VH, vr, vr);
        is(info, 0, r);
        str_(k, a[6], s, mn);
        if (ju == 'O') stm(k, a[4], lda, U, m, mn);
        else if (uc) stm(k, a[7], ldu, U, m, uc);
        if (jv == 'O') stm(k, a[4], lda, VH, mn, n);
        else if (vr) stm(k, a[9], ldvt, VH, vr, n);
        if (!c && lw > 1) for (long i = 1; i < mn; i++) sel(k, a[11], i, 0);   /* work(2:mn): superdiagonal não convergida */
    }
    free(A); free(U); free(VH); free(s);
}
/* xGESDD: real (jobz, m, n, a, lda, s, u, ldu, vt, ldvt, work, lwork, iwork, info), complexo (rwork, iwork) */
static void g_gesdd(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 14 : 13);
    int jz = CH(0);
    long m = NI(1), n = NI(2), lda = NI(4), ldu = NI(7), ldvt = NI(9), lw = NI(11);
    long mn = MIN(m, n), mx = MAX(m, n);
    CK(!(jz == 'A' || jz == 'S' || jz == 'O' || jz == 'N'), "GESDD", 1);
    CK(m < 0, "GESDD", 2); CK(n < 0, "GESDD", 3); CK(lda < MAX(1, m), "GESDD", 5);
    CK(ldu < 1 || ((jz == 'A' || jz == 'S' || (jz == 'O' && m < n)) && ldu < m), "GESDD", 8);
    CK(ldvt < 1 || (jz == 'A' && ldvt < n) || (jz == 'S' && ldvt < mn) || (jz == 'O' && m >= n && ldvt < n), "GESDD", 10);
    if (lw == -1) { wq(k, a[10], (jz == 'N' ? 3 * mn + MAX(mx, 7 * mn) : 4 * mn * mn + 7 * mn + mx) + mn * 32); return; }
    if (mn == 0) return;
    long uc, vr;
    if (jz == 'A') { uc = m; vr = n; }
    else if (jz == 'S') { uc = mn; vr = mn; }
    else if (jz == 'O') { uc = m >= n ? mn : m; vr = m >= n ? n : mn; }
    else { uc = 0; vr = 0; }
    cd *A = ldm(k, a[3], lda, m, n), *U = uc ? zal(m * uc) : 0, *VH = vr ? zal(vr * n) : 0;
    double *s = ral(mn);
    if (A && s && (!uc || U) && (!vr || VH)) {
        long r = svd_core(m, n, A, m, s, U, m, uc, VH, vr, vr);
        is(info, 0, r);
        str_(k, a[5], s, mn);
        if (jz == 'O') {
            if (m >= n) { stm(k, a[3], lda, U, m, mn); stm(k, a[8], ldvt, VH, n, n); }
            else { stm(k, a[6], ldu, U, m, m); stm(k, a[3], lda, VH, mn, n); }
        } else {
            if (uc) stm(k, a[6], ldu, U, m, uc);
            if (vr) stm(k, a[8], ldvt, VH, vr, n);
        }
    }
    free(A); free(U); free(VH); free(s);
}
/* xGESVDX: real (jobu, jobvt, range, m, n, a, lda, vl, vu, il, iu, ns, s, u, ldu, vt, ldvt, work, lwork, iwork,
 * info), complexo (... work, lwork, rwork, iwork, info) */
static void g_gesvdx(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 21 : 20);
    int ju = CH(0), jv = CH(1), rg = CH(2);
    long m = NI(3), n = NI(4), lda = NI(6), il = NI(9), iu = NI(10), ldu = NI(14), ldvt = NI(16), lw = NI(18);
    long mn = MIN(m, n);
    double vl = NR(7), vu = NR(8);
    CK(ju != 'V' && ju != 'N', "GESVDX", 1); CK(jv != 'V' && jv != 'N', "GESVDX", 2);
    CK(rg != 'A' && rg != 'V' && rg != 'I', "GESVDX", 3);
    CK(m < 0, "GESVDX", 4); CK(n < 0, "GESVDX", 5); CK(lda < MAX(1, m), "GESVDX", 7);
    if (rg == 'V') { CK(vl < 0, "GESVDX", 8); CK(vu <= vl, "GESVDX", 9); }
    if (rg == 'I' && mn > 0) { CK(il < 1 || il > mn, "GESVDX", 10); CK(iu < il || iu > mn, "GESVDX", 11); }
    if (la_qry(k, a[17], lw, mn * (mn * 2 + 20))) { if (!c) is(VI(19), 0, 12 * mn); return; }
    is(VI(11), 0, 0);
    if (mn == 0) return;
    cd *A = ldm(k, a[5], lda, m, n), *U = zal(m * mn), *VH = zal(mn * n);
    double *s = ral(mn);
    if (A && U && VH && s) {
        long r = svd_core(m, n, A, m, s, U, m, mn, VH, mn, mn);
        is(info, 0, r);
        /* seleção: V = (vl, vu]; I = il..iu (decrescente) */
        long ns = 0;
        for (long i = 0; i < mn; i++) {
            int ok = rg == 'A' || (rg == 'V' && s[i] > vl && s[i] <= vu) || (rg == 'I' && i + 1 >= il && i + 1 <= iu);
            if (!ok) continue;
            srl(k, a[12], ns, s[i]);
            if (ju == 'V') for (long r2 = 0; r2 < m; r2++) sel(k, a[13], r2 + ns * ldu, U[r2 + i * m]);
            if (jv == 'V') for (long c2 = 0; c2 < n; c2++) sel(k, a[15], ns + c2 * ldvt, VH[i + c2 * mn]);
            ns++;
        }
        is(VI(11), 0, ns);
    }
    free(A); free(U); free(VH); free(s);
}
/* xBDSQR: (uplo, n, ncvt, nru, ncc, d, e, vt, ldvt, u, ldu, c, ldc, work, info) */
static void g_bdsqr(int k, int w, void **a) {
    INF(14);
    int u = CH(0);
    long n = NI(1), ncvt = NI(2), nru = NI(3), ncc = NI(4), ldvt = NI(8), ldu = NI(10), ldc = NI(12);
    CK(u != 'U' && u != 'L', "BDSQR", 1); CK(n < 0, "BDSQR", 2); CK(ncvt < 0, "BDSQR", 3); CK(nru < 0, "BDSQR", 4); CK(ncc < 0, "BDSQR", 5);
    CK((ncvt == 0 && ldvt < 1) || (ncvt > 0 && ldvt < MAX(1, n)), "BDSQR", 9);
    CK(ldu < MAX(1, nru), "BDSQR", 11);
    CK((ncc == 0 && ldc < 1) || (ncc > 0 && ldc < MAX(1, n)), "BDSQR", 13);
    if (n == 0) return;
    double *d = ldr(k, a[5], n), *e = ldr(k, a[6], n);
    cd *B = zal(n * n), *Ub = zal(n * n), *VHb = zal(n * n);
    if (!d || !e || !B || !Ub || !VHb) { free(d); free(e); free(B); free(Ub); free(VHb); return; }
    for (long i = 0; i < n; i++) {
        B[i + i * n] = d[i];
        if (i < n - 1) { if (u == 'U') B[i + (i + 1) * n] = e[i]; else B[i + 1 + i * n] = e[i]; }
    }
    double *s = ral(n);
    long r = svd_core(n, n, B, n, s, Ub, n, n, VHb, n, n);
    is(info, 0, r);
    str_(k, a[5], s, n);
    for (long i = 0; i < n - 1; i++) srl(k, a[6], i, 0);
    /* B = Ub S VHb: VT := VHb VT, U := U Ub, C := Ub^H C (para real, Ub^T) */
    if (ncvt > 0) {
        cd *VT = ldm(k, a[7], ldvt, n, ncvt), *R = zal(n * ncvt);
        if (VT && R) { lz_gemm(0, 0, n, ncvt, n, 1, VHb, n, VT, n, 0, R, n); stm(k, a[7], ldvt, R, n, ncvt); }
        free(VT); free(R);
    }
    if (nru > 0) {
        cd *U = ldm(k, a[9], ldu, nru, n), *R = zal(nru * n);
        if (U && R) { lz_gemm(0, 0, nru, n, n, 1, U, nru, Ub, n, 0, R, nru); stm(k, a[9], ldu, R, nru, n); }
        free(U); free(R);
    }
    if (ncc > 0) {
        cd *C = ldm(k, a[11], ldc, n, ncc), *R = zal(n * ncc);
        if (C && R) { lz_gemm(2, 0, n, ncc, n, 1, Ub, n, C, n, 0, R, n); stm(k, a[11], ldc, R, n, ncc); }
        free(C); free(R);
    }
    free(d); free(e); free(B); free(Ub); free(VHb); free(s);
}
/* xBDSDC (s, d): (uplo, compq, n, d, e, u, ldu, vt, ldvt, q, iq, work, iwork, info). compq = 'P' (forma
 * compacta da divisão e conquista) não tem equivalente aqui: devolve info = -2, como para um compq inválido. */
static void g_bdsdc(int k, int w, void **a) {
    INF(13);
    int u = CH(0), cq = CH(1);
    long n = NI(2), ldu = NI(6), ldvt = NI(8);
    CK(u != 'U' && u != 'L', "BDSDC", 1);
    CK(cq != 'N' && cq != 'I', "BDSDC", 2);
    CK(n < 0, "BDSDC", 3);
    CK(ldu < 1 || (cq == 'I' && ldu < n), "BDSDC", 7);
    CK(ldvt < 1 || (cq == 'I' && ldvt < n), "BDSDC", 9);
    if (n == 0) return;
    double *d = ldr(k, a[3], n), *e = ldr(k, a[4], n), *s = ral(n);
    cd *B = zal(n * n), *U = cq == 'I' ? zal(n * n) : 0, *VH = cq == 'I' ? zal(n * n) : 0;
    if (d && e && s && B) {
        for (long i = 0; i < n; i++) {
            B[i + i * n] = d[i];
            if (i < n - 1) { if (u == 'U') B[i + (i + 1) * n] = e[i]; else B[i + 1 + i * n] = e[i]; }
        }
        long r = svd_core(n, n, B, n, s, U, n, U ? n : 0, VH, n, VH ? n : 0);
        is(info, 0, r);
        str_(k, a[3], s, n);
        for (long i = 0; i < n - 1; i++) srl(k, a[4], i, 0);
        if (U) { stm(k, a[5], ldu, U, n, n); stm(k, a[7], ldvt, VH, n, n); }
    }
    free(d); free(e); free(s); free(B); free(U); free(VH);
}
/* xGEBD2 / xGEBRD: (m, n, a, lda, d, e, tauq, taup, work, [lwork,] info) */
static void g_gebrd_(int k, int w, void **a, int lwi) {
    INF(lwi ? 10 : 9);
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, "GEBRD", 1); CK(n < 0, "GEBRD", 2); CK(lda < MAX(1, m), "GEBRD", 4);
    if (lwi) { long lw = NI(9); CK(lw < MAX(1, MAX(m, n)) && lw != -1, "GEBRD", 10); if (la_qry(k, a[8], lw, (m + n) * 32)) return; }
    long mn = MIN(m, n);
    if (mn == 0) return;
    cd *A = ldm(k, a[2], lda, m, n), *tq = zal(mn), *tp = zal(mn);
    double *d = ral(mn), *e = ral(mn);
    if (A && tq && tp && d && e) {
        eig_gebd2(m, n, A, m, d, e, tq, tp);
        stm(k, a[2], lda, A, m, n);
        str_(k, a[4], d, mn); str_(k, a[5], e, mn - 1);
        stv(k, a[6], tq, mn); stv(k, a[7], tp, mn);
    }
    free(A); free(tq); free(tp); free(d); free(e);
}
static void g_gebd2(int k, int w, void **a) { g_gebrd_(k, w, a, 0); }
static void g_gebrd(int k, int w, void **a) { g_gebrd_(k, w, a, 1); }
/* xORGBR/xUNGBR: (vect, m, n, k, a, lda, tau, work, lwork, info) */
static void g_orgbr(int k, int w, void **a) {
    INF(9);
    const char *nm = NOMEOU("ORGBR", "UNGBR");
    int vq = CH(0) == 'Q';
    long m = NI(1), n = NI(2), kk = NI(3), lda = NI(5), lw = NI(8);
    CK(CH(0) != 'Q' && CH(0) != 'P', nm, 1);
    CK(m < 0 || (vq ? (n > m || n < MIN(m, kk)) : (m > n || m < MIN(n, kk))), vq ? nm : nm, 2);
    CK(kk < 0, nm, 4); CK(lda < MAX(1, m), nm, 6);
    CK(lw < MAX(1, MIN(m, n)) && lw != -1, nm, 9);
    if (la_qry(k, a[7], lw, MIN(m, n) * 32)) return;
    if (m == 0 || n == 0) return;
    long nq = vq ? m : n;
    cd *A = ldm(k, a[4], lda, m, n), *tau = ldv(k, a[6], MAX(1, MIN(nq, kk)));
    if (A && tau) {
        rseq s;
        if (rs_br(&s, vq, nq, kk, A, m, tau)) {
            cd *Q = rs_full(&s);   /* vq: Q (m x m); senão P^H (n x n) */
            if (Q) { for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * m] = Q[i + j * nq]; free(Q); }
            rs_free(&s);
            stm(k, a[4], lda, A, m, n);
        }
    }
    free(A); free(tau);
}
/* xORMBR/xUNMBR: (vect, side, trans, m, n, k, a, lda, tau, c, ldc, work, lwork, info) */
static void g_ormbr(int k, int w, void **a) {
    INF(13);
    const char *nm = NOMEOU("ORMBR", "UNMBR");
    int vq = CH(0) == 'Q', left = CH(1) == 'L', ct = CH(2) != 'N';
    long m = NI(3), n = NI(4), kk = NI(5), lda = NI(7), ldc = NI(10), lw = NI(12);
    long nq = left ? m : n, nw = left ? n : m;
    CK(CH(0) != 'Q' && CH(0) != 'P', nm, 1); CK(CH(1) != 'L' && CH(1) != 'R', nm, 2);
    CK(CH(2) != 'N' && CH(2) != (KCPLX(k) ? 'C' : 'T'), nm, 3);
    CK(m < 0, nm, 4); CK(n < 0, nm, 5); CK(kk < 0, nm, 6);
    CK((vq && lda < MAX(1, nq)) || (!vq && lda < MAX(1, MIN(nq, kk))), nm, 8);
    CK(ldc < MAX(1, m), nm, 11);
    CK(lw < MAX(1, nw) && lw != -1, nm, 13);
    if (la_qry(k, a[11], lw, MAX(1, nw) * 32)) return;
    if (m == 0 || n == 0) return;
    long ar = vq ? nq : MIN(nq, kk), ac = vq ? MIN(nq, kk) : nq;
    cd *A = ldm(k, a[6], lda, ar, ac), *tau = ldv(k, a[8], MAX(1, MIN(nq, kk))), *C = ldm(k, a[9], ldc, m, n);
    if (A && tau && C) {
        rseq s;
        if (rs_br(&s, vq, nq, kk, A, ar, tau)) {
            /* vq: aplica op(Q); senão a sequência é P^H: op(P) = P (N) = (P^H)^H */
            int ctq = vq ? ct : !ct;
            rs_apply(&s, left, ctq, m, n, C, m);
            rs_free(&s);
            stm(k, a[9], ldc, C, m, n);
        }
    }
    free(A); free(tau); free(C);
}

/* ================================================================ autovalores simétricos/hermitianos */
/* (uplo, n, a, lda, d, e, tau, [work, lwork,] info) */
static void g_sytrd_(int k, int w, void **a, int lwi) {
    INF(lwi ? 9 : 7);
    const char *nm = NOMEOU("SYTRD", "HETRD");
    int u = CH(0), up = u == 'U';
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    if (lwi) { long lw = NI(8); CK(lw < 1 && lw != -1, nm, 9); if (la_qry(k, a[7], lw, n * 32)) return; }
    if (n == 0) return;
    cd *F = ldm(k, a[2], lda, n, n), *tau = zal(n);
    double *d = ral(n), *e = ral(n);
    if (F && tau && d && e) {
        zfull(F, n, n, up, 1);
        eig_hetd2(up, n, F, d, e, tau);
        st_tri(k, a[2], lda, F, n, up);
        str_(k, a[4], d, n); str_(k, a[5], e, n - 1); stv(k, a[6], tau, n - 1);
    }
    free(F); free(tau); free(d); free(e);
}
static void g_sytd2(int k, int w, void **a) { g_sytrd_(k, w, a, 0); }
static void g_sytrd(int k, int w, void **a) { g_sytrd_(k, w, a, 1); }
/* xORGTR/xUNGTR: (uplo, n, a, lda, tau, work, lwork, info) */
static void g_orgtr(int k, int w, void **a) {
    INF(7);
    const char *nm = NOMEOU("ORGTR", "UNGTR");
    int u = CH(0);
    long n = NI(1), lda = NI(3), lw = NI(6);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4); CK(lw < MAX(1, n - 1) && lw != -1, nm, 7);
    if (la_qry(k, a[5], lw, n * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *tau = ldv(k, a[4], MAX(1, n - 1));
    if (A && tau) {
        rseq s;
        if (rs_tr(&s, u == 'U', n, A, n, tau)) {
            cd *Q = rs_full(&s);
            if (Q) { stm(k, a[2], lda, Q, n, n); free(Q); }
            rs_free(&s);
        }
    }
    free(A); free(tau);
}
/* xORMTR/xUNMTR: (side, uplo, trans, m, n, a, lda, tau, c, ldc, work, lwork, info) */
static void g_ormtr(int k, int w, void **a) {
    INF(12);
    const char *nm = NOMEOU("ORMTR", "UNMTR");
    int left = CH(0) == 'L', up = CH(1) == 'U', ct = CH(2) != 'N';
    long m = NI(3), n = NI(4), lda = NI(6), ldc = NI(9), lw = NI(11);
    long nq = left ? m : n, nw = left ? n : m;
    CK(CH(0) != 'L' && CH(0) != 'R', nm, 1); CK(CH(1) != 'U' && CH(1) != 'L', nm, 2);
    CK(CH(2) != 'N' && CH(2) != (KCPLX(k) ? 'C' : 'T'), nm, 3);
    CK(m < 0, nm, 4); CK(n < 0, nm, 5); CK(lda < MAX(1, nq), nm, 7); CK(ldc < MAX(1, m), nm, 10);
    CK(lw < MAX(1, nw) && lw != -1, nm, 12);
    if (la_qry(k, a[10], lw, MAX(1, nw) * 32)) return;
    if (m == 0 || n == 0 || nq == 1) return;
    cd *A = ldm(k, a[5], lda, nq, nq), *tau = ldv(k, a[7], nq - 1), *C = ldm(k, a[8], ldc, m, n);
    if (A && tau && C) {
        rseq s;
        if (rs_tr(&s, up, nq, A, nq, tau)) { rs_apply(&s, left, ct, m, n, C, m); rs_free(&s); stm(k, a[8], ldc, C, m, n); }
    }
    free(A); free(tau); free(C);
}
/* xSPTRD/xHPTRD: (uplo, n, ap, d, e, tau, info) */
static void g_sptrd(int k, int w, void **a) {
    INF(6);
    int up = CH(0) == 'U';
    long n = NI(1);
    CK(CH(0) != 'U' && CH(0) != 'L', NOMEOU("SPTRD", "HPTRD"), 1); CK(n < 0, NOMEOU("SPTRD", "HPTRD"), 2);
    if (n == 0) return;
    cd *F = pk_load(k, a[2], up, n), *tau = zal(n);
    double *d = ral(n), *e = ral(n);
    if (F && tau && d && e) {
        zfull(F, n, n, up, 1);
        eig_hetd2(up, n, F, d, e, tau);
        pk_store(k, a[2], up, n, F);
        str_(k, a[3], d, n); str_(k, a[4], e, n - 1); stv(k, a[5], tau, n - 1);
    }
    free(F); free(tau); free(d); free(e);
}
/* xOPGTR/xUPGTR: (uplo, n, ap, tau, q, ldq, work, info) */
static void g_opgtr(int k, int w, void **a) {
    INF(7);
    int up = CH(0) == 'U';
    long n = NI(1), ldq = NI(5);
    CK(CH(0) != 'U' && CH(0) != 'L', NOMEOU("OPGTR", "UPGTR"), 1); CK(n < 0, NOMEOU("OPGTR", "UPGTR"), 2); CK(ldq < MAX(1, n), NOMEOU("OPGTR", "UPGTR"), 6);
    if (n == 0) return;
    cd *A = pk_load(k, a[2], up, n), *tau = ldv(k, a[3], MAX(1, n - 1));
    if (A && tau) {
        rseq s;
        if (rs_tr(&s, up, n, A, n, tau)) { cd *Q = rs_full(&s); if (Q) { stm(k, a[4], ldq, Q, n, n); free(Q); } rs_free(&s); }
    }
    free(A); free(tau);
}
/* xOPMTR/xUPMTR: (side, uplo, trans, m, n, ap, tau, c, ldc, work, info) */
static void g_opmtr(int k, int w, void **a) {
    INF(10);
    const char *nm = NOMEOU("OPMTR", "UPMTR");
    int left = CH(0) == 'L', up = CH(1) == 'U', ct = CH(2) != 'N';
    long m = NI(3), n = NI(4), ldc = NI(8);
    long nq = left ? m : n;
    CK(CH(0) != 'L' && CH(0) != 'R', nm, 1); CK(CH(1) != 'U' && CH(1) != 'L', nm, 2);
    CK(CH(2) != 'N' && CH(2) != (KCPLX(k) ? 'C' : 'T'), nm, 3);
    CK(m < 0, nm, 4); CK(n < 0, nm, 5); CK(ldc < MAX(1, m), nm, 9);
    if (m == 0 || n == 0 || nq == 1) return;
    cd *A = pk_load(k, a[5], up, nq), *tau = ldv(k, a[6], nq - 1), *C = ldm(k, a[7], ldc, m, n);
    if (A && tau && C) {
        rseq s;
        if (rs_tr(&s, up, nq, A, nq, tau)) { rs_apply(&s, left, ct, m, n, C, m); rs_free(&s); stm(k, a[7], ldc, C, m, n); }
    }
    free(A); free(tau); free(C);
}
/* xSTEQR (todos os tipos; Z complexo em c/z) e xPTEQR: (compz, n, d, e, z, ldz, work, info) */
static void g_steqr_(int k, int w, void **a, int pt) {
    INF(7);
    const char *nm = pt ? "PTEQR" : "STEQR";
    int cz_ = CH(0);
    long n = NI(1), ldz = NI(5);
    CK(cz_ != 'N' && cz_ != 'V' && cz_ != 'I', nm, 1); CK(n < 0, nm, 2);
    CK(ldz < 1 || (cz_ != 'N' && ldz < MAX(1, n)), nm, 6);
    if (n == 0) return;
    double *d = ldr(k, a[2], n), *e = ldr(k, a[3], n);
    cd *Z = 0;
    if (!d || !e) { free(d); free(e); return; }
    if (pt) {
        /* positiva definida: confere pela fatoração L D L^T */
        double *dd = ral(n);
        cd *ee = zal(n);
        for (long i = 0; i < n; i++) { dd[i] = d[i]; ee[i] = i < n - 1 ? e[i] : 0; }
        long r = lin_pttrf(n, dd, ee);
        free(dd); free(ee);
        if (r) { is(info, 0, n + r); free(d); free(e); return; }
    }
    if (cz_ != 'N') {
        Z = cz_ == 'V' ? ldm(k, a[4], ldz, n, n) : zal(n * n);
        if (!Z) { free(d); free(e); return; }
        if (cz_ == 'I') for (long i = 0; i < n; i++) Z[i + i * n] = 1;
    }
    long r = eig_steqr(n, d, e, Z, n, Z ? n : 0);
    is(info, 0, r);
    if (pt) {
        /* xPTEQR devolve em ordem decrescente */
        for (long i = 0; i < n / 2; i++) {
            double t = d[i]; d[i] = d[n - 1 - i]; d[n - 1 - i] = t;
            if (Z) zswapr(n, &Z[i * n], 1, &Z[(n - 1 - i) * n], 1);
        }
    }
    str_(k, a[2], d, n);
    if (!r) for (long i = 0; i < n - 1; i++) srl(k, a[3], i, 0);
    if (Z) stm(k, a[4], ldz, Z, n, n);
    free(d); free(e); free(Z);
}
static void g_steqr(int k, int w, void **a) { g_steqr_(k, w, a, 0); }
static void g_pteqr(int k, int w, void **a) { g_steqr_(k, w, a, 1); }
/* xSTEDC: real (compz, n, d, e, z, ldz, work, lwork, iwork, liwork, info); complexo (compz, n, d, e, z, ldz,
 * work, lwork, rwork, lrwork, iwork, liwork, info). Resolvida pelo QL implícito. */
static void g_stedc(int k, int w, void **a) {
    int c = KCPLX(k);
    long n = NI(1);
    long lw = NI(7), liw = NI(c ? 11 : 9), lrw = c ? NI(9) : 0;
    if (lw == -1 || liw == -1 || lrw == -1) {
        wq(k, a[6], c ? n * n : 1 + 4 * n + n * n);
        if (c) srl(k, a[8], 0, 1 + 4 * n + 2 * n * n);
        is(VI(c ? 10 : 8), 0, 6 + 6 * n + 5 * n * 3);
        is(VI(c ? 12 : 10), 0, 0);
        return;
    }
    void *b[8] = {a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[c ? 12 : 10]};
    g_steqr_(k, w, b, 0);
}
static void g_sterf(int k, int w, void **a) {
    INF(3);
    long n = NI(0);
    CK(n < 0, "STERF", 1);
    if (n == 0) return;
    double *d = ldr(k, a[1], n), *e = ldr(k, a[2], n);
    if (d && e) {
        long r = eig_steqr(n, d, e, 0, 0, 0);
        is(info, 0, r);
        str_(k, a[1], d, n);
        if (!r) for (long i = 0; i < n - 1; i++) srl(k, a[2], i, 0);
    }
    free(d); free(e);
}
/* xSTEV (jobz, n, d, e, z, ldz, work, info) e xSTEVD (..., work, lwork, iwork, liwork, info) */
static void g_stev_(int k, int w, void **a, int dd) {
    INF(dd ? 10 : 7);
    int jz = CH(0);
    long n = NI(1), ldz = NI(5);
    const char *nm = dd ? "STEVD" : "STEV";
    CK(jz != 'N' && jz != 'V', nm, 1); CK(n < 0, nm, 2); CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 6);
    if (dd && (NI(7) == -1 || NI(9) == -1)) {
        wq(k, a[6], jz == 'V' ? 1 + 4 * n + n * n : 1);
        is(VI(8), 0, jz == 'V' ? 3 + 5 * n : 1);
        return;
    }
    if (n == 0) return;
    double *d = ldr(k, a[2], n), *e = ldr(k, a[3], n);
    cd *Z = jz == 'V' ? zal(n * n) : 0;
    if (d && e && (jz != 'V' || Z)) {
        if (Z) for (long i = 0; i < n; i++) Z[i + i * n] = 1;
        long r = eig_steqr(n, d, e, Z, n, Z ? n : 0);
        is(info, 0, r);
        str_(k, a[2], d, n);
        if (Z) stm(k, a[4], ldz, Z, n, n);
    }
    free(d); free(e); free(Z);
}
static void g_stev(int k, int w, void **a) { g_stev_(k, w, a, 0); }
static void g_stevd(int k, int w, void **a) { g_stev_(k, w, a, 1); }
/* seleção por faixa a partir de (w, Z) completos: escreve m, w(1:m), Z(:, 1:m), isuppz/ifail */
static void sel_out(int k, int w, long n, int rg, double vl, double vu, long il, long iu, const double *wv, const cd *Z,
                    void *pm, void *pw, void *pz, long ldz, void *psupp, void *pifail) {
    long *ix = lal(n), m = eig_sel(rg, n, wv, vl, vu, il, iu, ix);
    is((iv){pm, w}, 0, m);
    for (long j = 0; j < m; j++) {
        srl(k, pw, j, wv[ix[j]]);
        if (Z && pz) {
            long first = -1, last = -1;
            for (long i = 0; i < n; i++) {
                cd v = Z[i + ix[j] * n];
                sel(k, pz, i + j * ldz, v);
                if (!cz(v)) { if (first < 0) first = i; last = i; }
            }
            if (psupp) { is((iv){psupp, w}, 2 * j, first + 1); is((iv){psupp, w}, 2 * j + 1, last + 1); }
        }
        if (pifail) is((iv){pifail, w}, j, 0);
    }
    free(ix);
}
/* xSTEVR / xSTEGR / xSTEMR? (jobz, range, n, d, e, vl, vu, il, iu, abstol, m, w, z, ldz, isuppz, work, lwork,
 * iwork, liwork, info) e xSTEVX (jobz, range, n, d, e, vl, vu, il, iu, abstol, m, w, z, ldz, work, iwork, ifail,
 * info). abstol não muda nada: os autovalores saem com a precisão do QL implícito. */
static void g_stevr_(int k, int w, void **a, int vx) {
    INF(vx ? 17 : 19);
    int jz = CH(0), rg = CH(1);
    long n = NI(2), il = NI(7), iu = NI(8), ldz = NI(13);
    double vl = NR(5), vu = NR(6);
    const char *nm = vx ? "STEVX" : "STEVR";
    CK(jz != 'N' && jz != 'V', nm, 1); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 2); CK(n < 0, nm, 3);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 7);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 8); CK(iu < MIN(n, il) || iu > n, nm, 9); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 14);
    if (!vx && (NI(16) == -1 || NI(18) == -1)) { wq(k, a[15], 20 * n); is(VI(17), 0, 10 * n); return; }
    is(VI(10), 0, 0);
    if (n == 0) return;
    double *d = ldr(k, a[3], n), *e = ldr(k, a[4], n);
    cd *Z = jz == 'V' ? zal(n * n) : 0;
    if (d && e && (jz != 'V' || Z)) {
        if (Z) for (long i = 0; i < n; i++) Z[i + i * n] = 1;
        long r = eig_steqr(n, d, e, Z, n, Z ? n : 0);
        is(info, 0, r);
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, d, Z, a[10], a[11], jz == 'V' ? a[12] : 0, ldz, (!vx && jz == 'V') ? a[14] : 0, (vx && jz == 'V') ? a[16] : 0);
    }
    free(d); free(e); free(Z);
}
static void g_stevr(int k, int w, void **a) { g_stevr_(k, w, a, 0); }
static void g_stevx(int k, int w, void **a) { g_stevr_(k, w, a, 1); }
/* xSTEGR (todos os tipos, Z complexo em c/z): mesma lista de xSTEVR */
static void g_stegr(int k, int w, void **a) { g_stevr_(k, w, a, 0); }
/* xSYEV / xHEEV: real (jobz, uplo, n, a, lda, w, work, lwork, info); complexo (+ rwork antes de info) */
static void g_syev(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 9 : 8);
    const char *nm = NOMEOU("SYEV", "HEEV");
    int jz = CH(0), u = CH(1);
    long n = NI(2), lda = NI(4), lw = NI(7);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    CK(lw < MAX(1, c ? 2 * n - 1 : 3 * n - 1) && lw != -1, nm, 8);
    if (la_qry(k, a[6], lw, (n + 2) * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        str_(k, a[5], wv, n);
        if (jz == 'V' && !r) stm(k, a[3], lda, A, n, n);
    }
    free(A); free(wv);
}
/* xSYEVD / xHEEVD: real (jobz, uplo, n, a, lda, w, work, lwork, iwork, liwork, info); complexo (jobz, uplo, n, a,
 * lda, w, work, lwork, rwork, lrwork, iwork, liwork, info) */
static void g_syevd(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 12 : 10);
    const char *nm = NOMEOU("SYEVD", "HEEVD");
    int jz = CH(0), u = CH(1);
    long n = NI(2), lda = NI(4), lw = NI(7), liw = NI(c ? 11 : 9), lrw = c ? NI(9) : 0;
    CK(jz != 'N' && jz != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    if (lw == -1 || liw == -1 || lrw == -1) {
        int v = jz == 'V';
        if (c) { wq(k, a[6], v ? 2 * n + n * n : n + 1); srl(k, a[8], 0, v ? 1 + 5 * n + 2 * n * n : n); }
        else wq(k, a[6], v ? 1 + 6 * n + 2 * n * n : 2 * n + 1);
        is(VI(c ? 10 : 8), 0, v ? 3 + 5 * n : 1);
        return;
    }
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        str_(k, a[5], wv, n);
        if (jz == 'V' && !r) stm(k, a[3], lda, A, n, n);
    }
    free(A); free(wv);
}
/* xSYEVR: real (jobz, range, uplo, n, a, lda, vl, vu, il, iu, abstol, m, w, z, ldz, isuppz, work, lwork, iwork,
 * liwork, info); xHEEVR (... isuppz, work, lwork, rwork, lrwork, iwork, liwork, info)
 * xSYEVX: real (jobz, range, uplo, n, a, lda, vl, vu, il, iu, abstol, m, w, z, ldz, work, lwork, iwork, ifail,
 * info); xHEEVX (... work, lwork, rwork, iwork, ifail, info) */
static void g_syevr_(int k, int w, void **a, int vx) {
    int c = KCPLX(k);
    INF(vx ? (c ? 20 : 19) : (c ? 22 : 20));
    const char *nm = vx ? NOMEOU("SYEVX", "HEEVX") : NOMEOU("SYEVR", "HEEVR");
    int jz = CH(0), rg = CH(1), u = CH(2);
    long n = NI(3), lda = NI(5), il = NI(8), iu = NI(9), ldz = NI(14);
    double vl = NR(6), vu = NR(7);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 2); CK(u != 'U' && u != 'L', nm, 3);
    CK(n < 0, nm, 4); CK(lda < MAX(1, n), nm, 6);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 8);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 9); CK(iu < MIN(n, il) || iu > n, nm, 10); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 15);
    if (vx) {
        long lw = NI(16);
        if (la_qry(k, a[15], lw, (c ? 2 * n : 8 * n) + n * 32)) return;
    } else {
        long lw = NI(17), lrw = c ? NI(19) : 0, liw = NI(c ? 21 : 19);
        if (lw == -1 || lrw == -1 || liw == -1) {
            wq(k, a[16], c ? 2 * n + n * 32 : 26 * n + n * 32);
            if (c) srl(k, a[18], 0, 24 * n);
            is(VI(c ? 20 : 18), 0, 10 * n);
            return;
        }
    }
    is(VI(11), 0, 0);
    if (n == 0) return;
    cd *A = ldm(k, a[4], lda, n, n);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? A : 0, a[11], a[12], jz == 'V' ? a[13] : 0, ldz,
                        (!vx && jz == 'V') ? a[15] : 0, (vx && jz == 'V') ? a[c ? 19 : 18] : 0);
    }
    free(A); free(wv);
}
static void g_syevr(int k, int w, void **a) { g_syevr_(k, w, a, 0); }
static void g_syevx(int k, int w, void **a) { g_syevr_(k, w, a, 1); }
/* xSYGST / xHEGST / xSYGS2 / xHEGS2: (itype, uplo, n, a, lda, b, ldb, info) */
static void g_sygst(int k, int w, void **a) {
    INF(7);
    const char *nm = NOMEOU("SYGST", "HEGST");
    long it = NI(0), n = NI(2), lda = NI(4), ldb = NI(6);
    int u = CH(1);
    CK(it < 1 || it > 3, nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 7);
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, n);
    if (A && B) { eig_hegst((int)it, u == 'U', n, A, n, B, n); st_tri(k, a[3], lda, A, n, u == 'U'); }
    free(A); free(B);
}
/* xSYGV real (itype, jobz, uplo, n, a, lda, b, ldb, w, work, lwork, info); xHEGV (+ rwork antes de info)
 * xSYGVD real (..., w, work, lwork, iwork, liwork, info); xHEGVD (..., w, work, lwork, rwork, lrwork, iwork,
 * liwork, info) */
static void g_sygv_(int k, int w, void **a, int dd) {
    int c = KCPLX(k);
    INF(dd ? (c ? 15 : 13) : (c ? 12 : 11));
    const char *nm = dd ? NOMEOU("SYGVD", "HEGVD") : NOMEOU("SYGV", "HEGV");
    long it = NI(0), n = NI(3), lda = NI(5), ldb = NI(7), lw = NI(10);
    int jz = CH(1), u = CH(2);
    CK(it < 1 || it > 3, nm, 1); CK(jz != 'N' && jz != 'V', nm, 2); CK(u != 'U' && u != 'L', nm, 3);
    CK(n < 0, nm, 4); CK(lda < MAX(1, n), nm, 6); CK(ldb < MAX(1, n), nm, 8);
    if (dd) {
        long liw = NI(c ? 14 : 12), lrw = c ? NI(12) : 0;
        if (lw == -1 || liw == -1 || lrw == -1) {
            int v = jz == 'V';
            if (c) { wq(k, a[9], v ? 2 * n + n * n : n + 1); srl(k, a[11], 0, v ? 1 + 5 * n + 2 * n * n : n); }
            else wq(k, a[9], v ? 1 + 6 * n + 2 * n * n : 2 * n + 1);
            is(VI(c ? 13 : 11), 0, v ? 3 + 5 * n : 1);
            return;
        }
    } else if (la_qry(k, a[9], lw, (n + 2) * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[4], lda, n, n), *B = ldm(k, a[6], ldb, n, n);
    double *wv = ral(n);
    if (A && B && wv) {
        long r = eig_hegv((int)it, jz == 'V', u == 'U', n, A, n, B, n, wv);
        is(info, 0, r);
        st_tri(k, a[6], ldb, B, n, u == 'U');
        if (!r) { str_(k, a[8], wv, n); if (jz == 'V') stm(k, a[4], lda, A, n, n); }
    }
    free(A); free(B); free(wv);
}
static void g_sygv(int k, int w, void **a) { g_sygv_(k, w, a, 0); }
static void g_sygvd(int k, int w, void **a) { g_sygv_(k, w, a, 1); }
/* xSYGVX real (itype, jobz, range, uplo, n, a, lda, b, ldb, vl, vu, il, iu, abstol, m, w, z, ldz, work, lwork,
 * iwork, ifail, info); xHEGVX (..., work, lwork, rwork, iwork, ifail, info) */
static void g_sygvx(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 23 : 22);
    const char *nm = NOMEOU("SYGVX", "HEGVX");
    long it = NI(0), n = NI(4), lda = NI(6), ldb = NI(8), il = NI(11), iu = NI(12), ldz = NI(17);
    int jz = CH(1), rg = CH(2), u = CH(3);
    double vl = NR(9), vu = NR(10);
    CK(it < 1 || it > 3, nm, 1); CK(jz != 'N' && jz != 'V', nm, 2); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 3);
    CK(u != 'U' && u != 'L', nm, 4); CK(n < 0, nm, 5); CK(lda < MAX(1, n), nm, 7); CK(ldb < MAX(1, n), nm, 9);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 11);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 12); CK(iu < MIN(n, il) || iu > n, nm, 13); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 18);
    if (la_qry(k, a[18], NI(19), (c ? 2 * n : 8 * n) + n * 32)) return;
    is(VI(14), 0, 0);
    if (n == 0) return;
    cd *A = ldm(k, a[5], lda, n, n), *B = ldm(k, a[7], ldb, n, n);
    double *wv = ral(n);
    if (A && B && wv) {
        long r = eig_hegv((int)it, jz == 'V', u == 'U', n, A, n, B, n, wv);
        is(info, 0, r);
        st_tri(k, a[7], ldb, B, n, u == 'U');
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? A : 0, a[14], a[15], jz == 'V' ? a[16] : 0, ldz, 0, jz == 'V' ? a[c ? 22 : 21] : 0);
    }
    free(A); free(B); free(wv);
}
/* empacotadas: xSPEV real (jobz, uplo, n, ap, w, z, ldz, work, info); xHPEV (+ rwork)
 * xSPEVD real (jobz, uplo, n, ap, w, z, ldz, work, lwork, iwork, liwork, info); xHPEVD (work, lwork, rwork,
 * lrwork, iwork, liwork, info) */
static void g_spev_(int k, int w, void **a, int dd) {
    int c = KCPLX(k);
    INF(dd ? (c ? 13 : 11) : (c ? 9 : 8));
    const char *nm = dd ? NOMEOU("SPEVD", "HPEVD") : NOMEOU("SPEV", "HPEV");
    int jz = CH(0), u = CH(1);
    long n = NI(2), ldz = NI(6);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 7);
    if (dd) {
        long lw = NI(8), liw = NI(c ? 12 : 10), lrw = c ? NI(10) : 0;
        if (lw == -1 || liw == -1 || lrw == -1) {
            int v = jz == 'V';
            if (c) { wq(k, a[7], v ? 2 * n : n); srl(k, a[9], 0, v ? 1 + 5 * n + 2 * n * n : n); }
            else wq(k, a[7], v ? 1 + 6 * n + n * n : 2 * n);
            is(VI(c ? 11 : 9), 0, v ? 3 + 5 * n : 1);
            return;
        }
    }
    if (n == 0) return;
    cd *A = pk_load(k, a[3], u == 'U', n);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        str_(k, a[4], wv, n);
        if (jz == 'V' && !r) stm(k, a[5], ldz, A, n, n);
    }
    free(A); free(wv);
}
static void g_spev(int k, int w, void **a) { g_spev_(k, w, a, 0); }
static void g_spevd(int k, int w, void **a) { g_spev_(k, w, a, 1); }
/* xSPEVX real (jobz, range, uplo, n, ap, vl, vu, il, iu, abstol, m, w, z, ldz, work, iwork, ifail, info);
 * xHPEVX (work, rwork, iwork, ifail, info) */
static void g_spevx(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 18 : 17);
    const char *nm = NOMEOU("SPEVX", "HPEVX");
    int jz = CH(0), rg = CH(1), u = CH(2);
    long n = NI(3), il = NI(7), iu = NI(8), ldz = NI(13);
    double vl = NR(5), vu = NR(6);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(rg != 'A' && rg != 'V' && rg != 'I', nm, 2); CK(u != 'U' && u != 'L', nm, 3); CK(n < 0, nm, 4);
    if (rg == 'V' && n > 0) CK(vl >= vu, nm, 7);
    if (rg == 'I') { CK(il < 1 || il > MAX(1, n), nm, 8); CK(iu < MIN(n, il) || iu > n, nm, 9); }
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 14);
    is(VI(10), 0, 0);
    if (n == 0) return;
    cd *A = pk_load(k, a[4], u == 'U', n);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, wv, jz == 'V' ? A : 0, a[10], a[11], jz == 'V' ? a[12] : 0, ldz, 0, jz == 'V' ? a[c ? 17 : 16] : 0);
    }
    free(A); free(wv);
}
/* xSPGST / xHPGST: (itype, uplo, n, ap, bp, info) com bp já fatorada por xPPTRF */
static void g_spgst(int k, int w, void **a) {
    INF(5);
    long it = NI(0), n = NI(2);
    int up = CH(1) == 'U';
    CK(it < 1 || it > 3, NOMEOU("SPGST", "HPGST"), 1); CK(CH(1) != 'U' && CH(1) != 'L', NOMEOU("SPGST", "HPGST"), 2); CK(n < 0, NOMEOU("SPGST", "HPGST"), 3);
    if (n == 0) return;
    cd *A = pk_load(k, a[3], up, n), *B = pk_load(k, a[4], up, n);
    if (A && B) { eig_hegst((int)it, up, n, A, n, B, n); pk_store(k, a[3], up, n, A); }
    free(A); free(B);
}
/* xSPGV real (itype, jobz, uplo, n, ap, bp, w, z, ldz, work, info); xHPGV (+ rwork)
 * xSPGVD real (..., z, ldz, work, lwork, iwork, liwork, info); xHPGVD (work, lwork, rwork, lrwork, iwork, liwork) */
static void g_spgv_(int k, int w, void **a, int dd) {
    int c = KCPLX(k);
    INF(dd ? (c ? 15 : 13) : (c ? 11 : 10));
    const char *nm = dd ? NOMEOU("SPGVD", "HPGVD") : NOMEOU("SPGV", "HPGV");
    long it = NI(0), n = NI(3), ldz = NI(8);
    int jz = CH(1), up = CH(2) == 'U';
    CK(it < 1 || it > 3, nm, 1); CK(jz != 'N' && jz != 'V', nm, 2); CK(CH(2) != 'U' && CH(2) != 'L', nm, 3); CK(n < 0, nm, 4);
    CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 9);
    if (dd) {
        long lw = NI(10), liw = NI(c ? 14 : 12), lrw = c ? NI(12) : 0;
        if (lw == -1 || liw == -1 || lrw == -1) {
            int v = jz == 'V';
            if (c) { wq(k, a[9], v ? 2 * n : n); srl(k, a[11], 0, v ? 1 + 5 * n + 2 * n * n : n); }
            else wq(k, a[9], v ? 1 + 6 * n + 2 * n * n : 2 * n);
            is(VI(c ? 13 : 11), 0, v ? 3 + 5 * n : 1);
            return;
        }
    }
    if (n == 0) return;
    cd *A = pk_load(k, a[4], up, n), *B = pk_load(k, a[5], up, n);
    double *wv = ral(n);
    if (A && B && wv) {
        long r = eig_hegv((int)it, jz == 'V', up, n, A, n, B, n, wv);
        is(info, 0, r);
        pk_store(k, a[5], up, n, B);
        if (!r) { str_(k, a[6], wv, n); if (jz == 'V') stm(k, a[7], ldz, A, n, n); }
    }
    free(A); free(B); free(wv);
}
static void g_spgv(int k, int w, void **a) { g_spgv_(k, w, a, 0); }
static void g_spgvd(int k, int w, void **a) { g_spgv_(k, w, a, 1); }
/* banda: xSBEV real (jobz, uplo, n, kd, ab, ldab, w, z, ldz, work, info); xHBEV (+ rwork)
 * xSBEVD real (..., z, ldz, work, lwork, iwork, liwork, info); xHBEVD (work, lwork, rwork, lrwork, iwork, liwork) */
static void g_sbev_(int k, int w, void **a, int dd) {
    int c = KCPLX(k);
    INF(dd ? (c ? 15 : 13) : (c ? 11 : 10));
    const char *nm = dd ? NOMEOU("SBEVD", "HBEVD") : NOMEOU("SBEV", "HBEV");
    int jz = CH(0), u = CH(1);
    long n = NI(2), kd = NI(3), ldab = NI(5), ldz = NI(8);
    CK(jz != 'N' && jz != 'V', nm, 1); CK(u != 'U' && u != 'L', nm, 2); CK(n < 0, nm, 3); CK(kd < 0, nm, 4);
    CK(ldab < kd + 1, nm, 6); CK(ldz < 1 || (jz == 'V' && ldz < n), nm, 9);
    if (dd) {
        long lw = NI(10), liw = NI(c ? 14 : 12), lrw = c ? NI(12) : 0;
        if (lw == -1 || liw == -1 || lrw == -1) {
            int v = jz == 'V';
            if (c) { wq(k, a[9], v ? 2 * n * n : n); srl(k, a[11], 0, v ? 1 + 5 * n + 2 * n * n : n); }
            else wq(k, a[9], v ? 1 + 5 * n + 2 * n * n : 2 * n);
            is(VI(c ? 13 : 11), 0, v ? 3 + 5 * n : 1);
            return;
        }
    }
    if (n == 0) return;
    cd *A = sb_load(k, a[4], ldab, u == 'U', n, kd);
    double *wv = ral(n);
    if (A && wv) {
        long r = eig_heev(jz == 'V', u == 'U', n, A, n, wv);
        is(info, 0, r);
        str_(k, a[6], wv, n);
        if (jz == 'V' && !r) stm(k, a[7], ldz, A, n, n);
    }
    free(A); free(wv);
}
static void g_sbev(int k, int w, void **a) { g_sbev_(k, w, a, 0); }
static void g_sbevd(int k, int w, void **a) { g_sbev_(k, w, a, 1); }
/* xSBTRD / xHBTRD: (vect, uplo, n, kd, ab, ldab, d, e, q, ldq, work, info). A redução é feita na matriz cheia
 * por Householder; AB sai com a tridiagonal (diagonal e primeira sub/superdiagonal) e o resto zerado. */
static void g_sbtrd(int k, int w, void **a) {
    INF(11);
    const char *nm = NOMEOU("SBTRD", "HBTRD");
    int vt = CH(0), up = CH(1) == 'U';
    long n = NI(2), kd = NI(3), ldab = NI(5), ldq = NI(9);
    CK(vt != 'N' && vt != 'V' && vt != 'U', nm, 1); CK(CH(1) != 'U' && CH(1) != 'L', nm, 2); CK(n < 0, nm, 3); CK(kd < 0, nm, 4);
    CK(ldab < kd + 1, nm, 6); CK(ldq < MAX(1, n) && vt != 'N', nm, 10);
    if (n == 0) return;
    cd *F = sb_load(k, a[4], ldab, up, n, kd), *tau = zal(n);
    double *d = ral(n), *e = ral(n);
    if (F && tau && d && e) {
        zfull(F, n, n, up, 1);
        eig_hetd2(up, n, F, d, e, tau);
        str_(k, a[6], d, n); str_(k, a[7], e, n - 1);
        if (vt != 'N') {
            rseq s;
            if (rs_tr(&s, up, n, F, n, tau)) {
                cd *Q0 = rs_full(&s);
                rs_free(&s);
                if (Q0) {
                    if (vt == 'U') stm(k, a[8], ldq, Q0, n, n);
                    else {
                        cd *Q = ldm(k, a[8], ldq, n, n), *R = zal(n * n);
                        if (Q && R) { lz_gemm(0, 0, n, n, n, 1, Q, n, Q0, n, 0, R, n); stm(k, a[8], ldq, R, n, n); }
                        free(Q); free(R);
                    }
                    free(Q0);
                }
            }
        }
        /* AB: só a tridiagonal */
        for (long j = 0; j < n; j++)
            for (long i = 0; i <= kd; i++) {
                cd v = 0;
                if (up) { if (i == kd) v = d[j]; else if (i == kd - 1 && j > 0) v = e[j - 1]; }
                else { if (i == 0) v = d[j]; else if (i == 1 && j < n - 1) v = e[j]; }
                sel(k, a[4], i + j * ldab, v);
            }
    }
    free(F); free(tau); free(d); free(e);
}

/* ================================================================ Hessenberg e balanceamento */
/* xGEHD2 (n, ilo, ihi, a, lda, tau, work, info) e xGEHRD (..., work, lwork, info) */
static void g_gehrd_(int k, int w, void **a, int lwi) {
    INF(lwi ? 8 : 7);
    long n = NI(0), ilo = NI(1), ihi = NI(2), lda = NI(4);
    CK(n < 0, "GEHRD", 1); CK(ilo < 1 || ilo > MAX(1, n), "GEHRD", 2); CK(ihi < MIN(ilo, n) || ihi > n, "GEHRD", 3);
    CK(lda < MAX(1, n), "GEHRD", 5);
    if (lwi) { long lw = NI(7); CK(lw < MAX(1, n) && lw != -1, "GEHRD", 8); if (la_qry(k, a[6], lw, n * 32)) return; }
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *tau = zal(n);
    if (A && tau) { eig_gehd2(n, ilo - 1, ihi - 1, A, n, tau); stm(k, a[3], lda, A, n, n); stv(k, a[5], tau, n - 1); }
    free(A); free(tau);
}
static void g_gehd2(int k, int w, void **a) { g_gehrd_(k, w, a, 0); }
static void g_gehrd(int k, int w, void **a) { g_gehrd_(k, w, a, 1); }
/* xORGHR/xUNGHR: (n, ilo, ihi, a, lda, tau, work, lwork, info) */
static void g_orghr(int k, int w, void **a) {
    INF(8);
    const char *nm = NOMEOU("ORGHR", "UNGHR");
    long n = NI(0), ilo = NI(1), ihi = NI(2), lda = NI(4), lw = NI(7);
    CK(n < 0, nm, 1); CK(ilo < 1 || ilo > MAX(1, n), nm, 2); CK(ihi < MIN(ilo, n) || ihi > n, nm, 3); CK(lda < MAX(1, n), nm, 5);
    CK(lw < MAX(1, ihi - ilo) && lw != -1, nm, 8);
    if (la_qry(k, a[6], lw, n * 32)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *tau = ldv(k, a[5], MAX(1, n - 1));
    if (A && tau) {
        rseq s;
        if (rs_hr(&s, n, ilo - 1, ihi - 1, A, n, tau)) { cd *Q = rs_full(&s); if (Q) { stm(k, a[3], lda, Q, n, n); free(Q); } rs_free(&s); }
    }
    free(A); free(tau);
}
/* xORMHR/xUNMHR: (side, trans, m, n, ilo, ihi, a, lda, tau, c, ldc, work, lwork, info) */
static void g_ormhr(int k, int w, void **a) {
    INF(13);
    const char *nm = NOMEOU("ORMHR", "UNMHR");
    int left = CH(0) == 'L', ct = CH(1) != 'N';
    long m = NI(2), n = NI(3), ilo = NI(4), ihi = NI(5), lda = NI(7), ldc = NI(10), lw = NI(12);
    long nq = left ? m : n, nw = left ? n : m;
    CK(CH(0) != 'L' && CH(0) != 'R', nm, 1); CK(CH(1) != 'N' && CH(1) != (KCPLX(k) ? 'C' : 'T'), nm, 2);
    CK(m < 0, nm, 3); CK(n < 0, nm, 4); CK(ilo < 1 || ilo > MAX(1, nq), nm, 5); CK(ihi < MIN(ilo, nq) || ihi > nq, nm, 6);
    CK(lda < MAX(1, nq), nm, 8); CK(ldc < MAX(1, m), nm, 11); CK(lw < MAX(1, nw) && lw != -1, nm, 13);
    if (la_qry(k, a[11], lw, MAX(1, nw) * 32)) return;
    if (m == 0 || n == 0 || ihi == ilo) return;
    cd *A = ldm(k, a[6], lda, nq, nq), *tau = ldv(k, a[8], MAX(1, nq - 1)), *C = ldm(k, a[9], ldc, m, n);
    if (A && tau && C) {
        rseq s;
        if (rs_hr(&s, nq, ilo - 1, ihi - 1, A, nq, tau)) { rs_apply(&s, left, ct, m, n, C, m); rs_free(&s); stm(k, a[9], ldc, C, m, n); }
    }
    free(A); free(tau); free(C);
}
/* xGEBAL: (job, n, a, lda, ilo, ihi, scale, info) */
static void g_gebal(int k, int w, void **a) {
    INF(7);
    int job = CH(0);
    long n = NI(1), lda = NI(3);
    CK(job != 'N' && job != 'P' && job != 'S' && job != 'B', "GEBAL", 1); CK(n < 0, "GEBAL", 2); CK(lda < MAX(1, n), "GEBAL", 4);
    cd *A = ldm(k, a[2], lda, n, n);
    double *sc = ral(n);
    if (A && sc) {
        long ilo, ihi;
        eig_gebal(job, n, A, n, &ilo, &ihi, sc, KFLT(k));
        stm(k, a[2], lda, A, n, n);
        is(VI(4), 0, ilo); is(VI(5), 0, ihi);
        str_(k, a[6], sc, n);
    }
    free(A); free(sc);
}
/* xGEBAK: (job, side, n, ilo, ihi, scale, m, v, ldv, info) */
static void g_gebak(int k, int w, void **a) {
    INF(9);
    int job = CH(0), sd = CH(1);
    long n = NI(2), ilo = NI(3), ihi = NI(4), m = NI(6), ldvv = NI(8);
    CK(job != 'N' && job != 'P' && job != 'S' && job != 'B', "GEBAK", 1); CK(sd != 'L' && sd != 'R', "GEBAK", 2);
    CK(n < 0, "GEBAK", 3); CK(ilo < 1 || ilo > MAX(1, n), "GEBAK", 4); CK(ihi < MIN(ilo, n) || ihi > n, "GEBAK", 5);
    CK(m < 0, "GEBAK", 7); CK(ldvv < MAX(1, n), "GEBAK", 9);
    if (n == 0 || m == 0) return;
    double *sc = ldr(k, a[5], n);
    cd *V = ldm(k, a[7], ldvv, n, m);
    if (sc && V) { eig_gebak(job, sd == 'R', n, ilo, ihi, sc, m, V, n); stm(k, a[7], ldvv, V, n, m); }
    free(sc); free(V);
}
/* xGEEV na forma sem sublinhado e $NEWLAPACK$ILP64: chama a implementação de 32 bits do accelerate_lapack.c */
void sgeev_(const char *, const char *, const int *, float *, const int *, float *, float *, float *, const int *, float *, const int *, float *, const int *, int *);
void dgeev_(const char *, const char *, const int *, double *, const int *, double *, double *, double *, const int *, double *, const int *, double *, const int *, int *);
void cgeev_(const char *, const char *, const int *, void *, const int *, void *, void *, const int *, void *, const int *, void *, const int *, float *, int *);
void zgeev_(const char *, const char *, const int *, void *, const int *, void *, void *, const int *, void *, const int *, void *, const int *, double *, int *);
static void g_geev(int k, int w, void **a) {
    int n = (int)NI(2), lda = (int)NI(4), info = 0;
    if (!KCPLX(k)) {
        int ldvl = (int)NI(8), ldvr = (int)NI(10), lw = (int)NI(12);
        if (k == K_S) sgeev_(a[0], a[1], &n, a[3], &lda, a[5], a[6], a[7], &ldvl, a[9], &ldvr, a[11], &lw, &info);
        else dgeev_(a[0], a[1], &n, a[3], &lda, a[5], a[6], a[7], &ldvl, a[9], &ldvr, a[11], &lw, &info);
        is(VI(13), 0, info);
    } else {
        int ldvl = (int)NI(7), ldvr = (int)NI(9), lw = (int)NI(11);
        if (k == K_C) cgeev_(a[0], a[1], &n, a[3], &lda, a[5], a[6], &ldvl, a[8], &ldvr, a[10], &lw, a[12], &info);
        else zgeev_(a[0], a[1], &n, a[3], &lda, a[5], a[6], &ldvl, a[8], &ldvr, a[10], &lw, a[12], &info);
        is(VI(13), 0, info);
    }
}
