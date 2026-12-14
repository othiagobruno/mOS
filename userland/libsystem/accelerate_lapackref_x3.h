/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 4, parte 3: variantes de QR/LQ/RZ.
 *
 * xGEQRT/xGEQRT2/xGEQRT3/xGEMQRT, xGELQT/xGELQT3/xGEMLQT, xTPQRT/xTPQRT2/xTPMQRT,
 * xTPLQT/xTPLQT2/xTPMLQT, xTPRFB, xGEQR/xGELQ/xGEMQR/xGEMLQ, xGETSLS/xGELST, xGEQRFP/xGEQR2P/xLARFGP,
 * xTZRZF/xLATRZ/xLARZ/xLARZB/xLARZT/xORMRZ(xUNMRZ)/xORMR3(xUNMR3), xTZRQF/xLATZM, xLARFY,
 * xGGQRF/xGGRQF/xGGGLM/xGGLSE, xGETC2/xGESC2, xLAQP2, xGBBRD.
 *
 * Como o resto do motor: tudo em complexo double, uma implementação para s/d/c/z.
 * Desvios documentados (o contrato da rotina vale, a representação interna pode mudar):
 *  - xGEQRT/xGELQT/xTPQRT/xTPLQT fatoram coluna a coluna e montam cada bloco T a partir dos refletores
 *    (os vetores e os T são os mesmos da referência, a menos de arredondamento; a referência usa a
 *    recursão de xGEQRT3).
 *  - xGEQR/xGELQ sempre usam o caminho xGEQRT/xGELQT (T(2) = MB, T(3) = NB, T(6:) = T do xGEQRT),
 *    nunca o TSQR de xLATSQR. O conteúdo de T é opaco pelo contrato; xGEMQR/xGEMLQ daqui leem esse formato.
 *  - xGBBRD reduz a banda pela bidiagonalização densa de Householder (xGEBRD), não pelas rotações de
 *    Givens da referência: Q, P^T e B satisfazem A = Q B P^T, mas os sinais de d/e e de Q/P podem diferir.
 *    O conteúdo de AB na saída não é o da referência (ela o usa como rascunho).
 *  - xTPRFB segue a fórmula documentada (H = I - U T U^H). No caminho direct = F, storev = R, side = L a
 *    referência 3.9 (e o Accelerate) passa LDB no lugar de LDWORK a um xTRMM; aqui o resultado só coincide com o
 *    do Accelerate quando LDWORK = LDB (no complexo, com parte imaginária, o Accelerate devolve lixo nesse caminho).
 */

/* ---------------------------------------------------------------- utilidades */
/* posição do i-ésimo elemento de um vetor BLAS com passo inc (inc < 0 começa do fim) */
static long x3_vo(long n, long inc, long i) { return inc >= 0 ? i * inc : (n - 1 - i) * (-inc); }
static cd *x3_ldvs(int k, const void *p, long n, long inc) {
    cd *z = zal(n);
    if (z && p) for (long i = 0; i < n; i++) z[i] = gel(k, p, x3_vo(n, inc, i));
    return z;
}
static void x3_stvs(int k, void *p, const cd *z, long n, long inc) { if (p && z) for (long i = 0; i < n; i++) sel(k, p, x3_vo(n, inc, i), z[i]); }
/* resolve U x = b (U n x n triangular superior); devolve i (1-based) do primeiro pivô nulo */
static long x3_trsu(long n, const cd *U, long ld, cd *b) {
    for (long i = 0; i < n; i++) if (cz(U[i + i * ld])) return i + 1;
    for (long i = n - 1; i >= 0; i--) {
        cd s = b[i];
        for (long j = i + 1; j < n; j++) s -= cmul(U[i + j * ld], b[j]);
        b[i] = cdv(s, U[i + i * ld]);
    }
    return 0;
}
/* T (ib x ib, triangular superior) de H(1)...H(ib) = I - W T W^H para colunas explícitas W (n x ib) */
static void x3_tfwd(long n, long ib, const cd *W, long ldw, const cd *tau, cd *T, long ldt) {
    for (long i = 0; i < ib; i++) {
        for (long r = i + 1; r < ib; r++) T[r + i * ldt] = 0;
        T[i + i * ldt] = tau[i];
        if (!i) continue;
        cd *g = zal(i);
        if (!g) return;
        for (long l = 0; l < i; l++) {
            cd s = 0;
            for (long r = 0; r < n; r++) s += cmul(ccj(W[r + l * ldw]), W[r + i * ldw]);
            g[l] = cmul(-tau[i], s);
        }
        for (long r = 0; r < i; r++) {
            cd s = 0;
            for (long l = r; l < i; l++) s += cmul(T[r + l * ldt], g[l]);
            T[r + i * ldt] = cz(tau[i]) ? 0 : s;
        }
        free(g);
    }
}
/* conjugada transposta (m x n -> n x m) */
static cd *x3_ht(const cd *A, long lda, long m, long n) {
    cd *B = zal(m * n);
    if (B) for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) B[j + i * n] = ccj(A[i + j * lda]);
    return B;
}
static int x3_trok(int k, int tr) { return tr == 'N' || tr == (KCPLX(k) ? 'C' : 'T'); }

/* ================================================================ xGEQRT & cia. */
/* QR de m x n com T em blocos de nb colunas (T: ldt x min(m,n), bloco i em T(0:ib-1, i:i+ib-1)) */
static void x3_geqrt(long m, long n, long nb, cd *A, long lda, cd *T, long ldt) {
    long kk = MIN(m, n);
    cd *tau = zal(kk);
    if (!tau) return;
    ort_geqr2(m, n, A, lda, tau);
    for (long i = 0; i < kk; i += nb) {
        long ib = MIN(nb, kk - i);
        z_larft(1, 1, m - i, ib, &A[i + i * lda], lda, &tau[i], &T[i * ldt], ldt);
    }
    free(tau);
}
static void g_geqrt(int k, int w, void **a) {
    INF(8);
    long m = NI(0), n = NI(1), nb = NI(2), lda = NI(4), ldt = NI(6), mn = MIN(m, n);
    CK(m < 0, "GEQRT", 1); CK(n < 0, "GEQRT", 2); CK(nb < 1 || (nb > mn && mn > 0), "GEQRT", 3);
    CK(lda < MAX(1, m), "GEQRT", 5); CK(ldt < nb, "GEQRT", 7);
    if (mn == 0) return;
    cd *A = ldm(k, a[3], lda, m, n), *T = ldm(k, a[5], ldt, ldt, mn);
    if (A && T) { x3_geqrt(m, n, nb, A, m, T, ldt); stm(k, a[3], lda, A, m, n); stm(k, a[5], ldt, T, nb, mn); }
    free(A); free(T);
}
/* xGEQRT2/xGEQRT3: (m, n, a, lda, t, ldt, info), m >= n, T n x n */
static void g_geqrt2_(int k, int w, void **a, const char *nm) {
    INF(6);
    long m = NI(0), n = NI(1), lda = NI(3), ldt = NI(5);
    CK(n < 0, nm, 2); CK(m < n, nm, 1); CK(lda < MAX(1, m), nm, 4); CK(ldt < MAX(1, n), nm, 6);
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, m, n), *T = ldm(k, a[4], ldt, n, n);
    if (A && T) { x3_geqrt(m, n, n, A, m, T, n); stm(k, a[2], lda, A, m, n); stm(k, a[4], ldt, T, n, n); }
    free(A); free(T);
}
static void g_geqrt2(int k, int w, void **a) { g_geqrt2_(k, w, a, "GEQRT2"); }
static void g_geqrt3(int k, int w, void **a) { g_geqrt2_(k, w, a, "GEQRT3"); }
/* tau = diagonais dos blocos de T */
static cd *x3_tdiag(int k, const void *t, long ldt, long kk, long nb) {
    cd *tau = zal(kk);
    if (tau) for (long i = 0; i < kk; i++) tau[i] = gel(k, t, (i % nb) + i * ldt);
    return tau;
}
/* xGEMQRT: (side, trans, m, n, k, nb, v, ldv, t, ldt, c, ldc, work, info) */
static void g_gemqrt(int k, int w, void **a) {
    INF(13);
    int sd = CH(0), tr = CH(1), left = sd == 'L';
    long m = NI(2), n = NI(3), kk = NI(4), nb = NI(5), ldv = NI(7), ldt = NI(9), ldc = NI(11), q = left ? m : n;
    CK(sd != 'L' && sd != 'R', "GEMQRT", 1); CK(!x3_trok(k, tr), "GEMQRT", 2);
    CK(m < 0, "GEMQRT", 3); CK(n < 0, "GEMQRT", 4); CK(kk < 0 || kk > q, "GEMQRT", 5);
    CK(nb < 1 || (nb > kk && kk > 0), "GEMQRT", 6); CK(ldv < MAX(1, q), "GEMQRT", 8);
    CK(ldt < nb, "GEMQRT", 10); CK(ldc < MAX(1, m), "GEMQRT", 12);
    if (m == 0 || n == 0 || kk == 0) return;
    cd *V = ldm(k, a[6], ldv, q, kk), *tau = x3_tdiag(k, a[8], ldt, kk, nb), *C = ldm(k, a[10], ldc, m, n);
    if (V && tau && C) { ort_mul(0, left, tr != 'N', m, n, kk, V, q, tau, C, m); stm(k, a[10], ldc, C, m, n); }
    free(V); free(tau); free(C);
}
/* LQ = conjugada transposta do QR de A^H (mesmos refletores, mesmos T) */
static void x3_gelqt(long m, long n, long mb, cd *A, long lda, cd *T, long ldt) {
    cd *B = x3_ht(A, lda, m, n);
    if (!B) return;
    x3_geqrt(n, m, mb, B, n, T, ldt);
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * lda] = ccj(B[j + i * n]);
    free(B);
}
static void g_gelqt(int k, int w, void **a) {
    INF(8);
    long m = NI(0), n = NI(1), mb = NI(2), lda = NI(4), ldt = NI(6), mn = MIN(m, n);
    CK(m < 0, "GELQT", 1); CK(n < 0, "GELQT", 2); CK(mb < 1 || (mb > mn && mn > 0), "GELQT", 3);
    CK(lda < MAX(1, m), "GELQT", 5); CK(ldt < mb, "GELQT", 7);
    if (mn == 0) return;
    cd *A = ldm(k, a[3], lda, m, n), *T = ldm(k, a[5], ldt, ldt, mn);
    if (A && T) { x3_gelqt(m, n, mb, A, m, T, ldt); stm(k, a[3], lda, A, m, n); stm(k, a[5], ldt, T, mb, mn); }
    free(A); free(T);
}
/* xGELQT3: (m, n, a, lda, t, ldt, info), n >= m, T m x m */
static void g_gelqt3(int k, int w, void **a) {
    INF(6);
    long m = NI(0), n = NI(1), lda = NI(3), ldt = NI(5);
    CK(m < 0, "GELQT3", 1); CK(n < m, "GELQT3", 2); CK(lda < MAX(1, m), "GELQT3", 4); CK(ldt < MAX(1, m), "GELQT3", 6);
    if (m == 0) return;
    cd *A = ldm(k, a[2], lda, m, n), *T = ldm(k, a[4], ldt, m, m);
    if (A && T) { x3_gelqt(m, n, m, A, m, T, m); stm(k, a[2], lda, A, m, n); stm(k, a[4], ldt, T, m, m); }
    free(A); free(T);
}
/* xGEMLQT: (side, trans, m, n, k, mb, v, ldv, t, ldt, c, ldc, work, info); V k x q por linhas */
static void g_gemlqt(int k, int w, void **a) {
    INF(13);
    int sd = CH(0), tr = CH(1), left = sd == 'L';
    long m = NI(2), n = NI(3), kk = NI(4), mb = NI(5), ldv = NI(7), ldt = NI(9), ldc = NI(11), q = left ? m : n;
    CK(sd != 'L' && sd != 'R', "GEMLQT", 1); CK(!x3_trok(k, tr), "GEMLQT", 2);
    CK(m < 0, "GEMLQT", 3); CK(n < 0, "GEMLQT", 4); CK(kk < 0 || kk > q, "GEMLQT", 5);
    CK(mb < 1 || (mb > kk && kk > 0), "GEMLQT", 6); CK(ldv < MAX(1, kk), "GEMLQT", 8);
    CK(ldt < mb, "GEMLQT", 10); CK(ldc < MAX(1, m), "GEMLQT", 12);
    if (m == 0 || n == 0 || kk == 0) return;
    cd *V = ldm(k, a[6], ldv, kk, q), *tau = x3_tdiag(k, a[8], ldt, kk, mb), *C = ldm(k, a[10], ldc, m, n);
    if (V && tau && C) { ort_mul(1, left, tr != 'N', m, n, kk, V, kk, tau, C, m); stm(k, a[10], ldc, C, m, n); }
    free(V); free(tau); free(C);
}

/* ================================================================ triangular-pentagonal (xTPQRT & cia.) */
/* W ((kk + q) x kk) explícito de [I; V]: V q x kk com as últimas l linhas trapezoidais superiores
 * (V(i, c) entra se i < q - l + c + 1, 0-based); fwd = 0 usa [V; I] com as primeiras l linhas trapezoidais
 * inferiores (V(i, c) entra se i >= c - (kk - l)). */
static cd *x3_tpw(int fwd, long q, long kk, long l, const cd *V, long ldv) {
    long nt = kk + q;
    cd *W = zal(nt * kk);
    if (!W) return 0;
    for (long c = 0; c < kk; c++) {
        if (fwd) {
            W[c + c * nt] = 1;
            for (long i = 0; i < q; i++) if (i < q - l + c + 1) W[kk + i + c * nt] = V[i + c * ldv];
        } else {
            W[q + c + c * nt] = 1;
            for (long i = 0; i < q; i++) if (i >= c - (kk - l)) W[i + c * nt] = V[i + c * ldv];
        }
    }
    return W;
}
/* QR de [A; B] (A n x n triangular superior, B m x n pentagonal com l): refletores coluna a coluna */
static void x3_tpqrt2(long m, long n, long l, cd *A, long lda, cd *B, long ldb, cd *tau) {
    for (long i = 0; i < n; i++) {
        long p = m - l + MIN(l, i + 1);
        tau[i] = z_larfg(p + 1, &A[i + i * lda], &B[i * ldb], 1);
        if (cz(tau[i])) continue;
        cd ct = ccj(tau[i]);
        for (long j = i + 1; j < n; j++) {
            cd s = A[i + j * lda];
            for (long r = 0; r < p; r++) s += cmul(ccj(B[r + i * ldb]), B[r + j * ldb]);
            s = cmul(ct, s);
            A[i + j * lda] -= s;
            for (long r = 0; r < p; r++) B[r + j * ldb] -= cmul(B[r + i * ldb], s);
        }
    }
}
/* T em blocos de nb (bloco i em T(0:ib-1, i:i+ib-1)) para os refletores [e; V] */
static void x3_tpT(long q, long n, long l, long nb, const cd *B, long ldb, const cd *tau, cd *T, long ldt) {
    cd *W = x3_tpw(1, q, n, l, B, ldb);
    if (!W) return;
    long nt = n + q;
    for (long i = 0; i < n; i += nb) {
        long ib = MIN(nb, n - i);
        x3_tfwd(nt, ib, &W[i * nt], nt, &tau[i], &T[i * ldt], ldt);
    }
    free(W);
}
static void g_tpqrt_(int k, int w, void **a, int blk) {
    /* blk: (m, n, l, nb, a, lda, b, ldb, t, ldt, work, info); senão (m, n, l, a, lda, b, ldb, t, ldt, info) */
    int o = blk ? 1 : 0;
    INF(blk ? 11 : 9);
    const char *nm = blk ? "TPQRT" : "TPQRT2";
    long m = NI(0), n = NI(1), l = NI(2), nb = blk ? NI(3) : MAX(1, n), lda = NI(4 + o), ldb = NI(6 + o), ldt = NI(8 + o);
    CK(m < 0, nm, 1); CK(n < 0, nm, 2);
    CK(l < 0 || (l > MIN(m, n) && MIN(m, n) >= 0), nm, 3);
    if (blk) CK(nb < 1 || (nb > n && n > 0), nm, 4);
    CK(lda < MAX(1, n), nm, 5 + o); CK(ldb < MAX(1, m), nm, 7 + o); CK(ldt < (blk ? nb : MAX(1, n)), nm, 9 + o);
    if (m == 0 || n == 0) return;
    cd *A = ldm(k, a[3 + o], lda, n, n), *B = ldm(k, a[5 + o], ldb, m, n), *tau = zal(n), *T = zal(nb * n);
    if (A && B && tau && T) {
        x3_tpqrt2(m, n, l, A, n, B, m, tau);
        x3_tpT(m, n, l, nb, B, m, tau, T, nb);
        for (long j = 0; j < n; j++) for (long i = 0; i <= j; i++) sel(k, a[3 + o], i + j * lda, A[i + j * n]);
        stm(k, a[5 + o], ldb, B, m, n);
        stm(k, a[7 + o], ldt, T, nb, n);
    }
    free(A); free(B); free(tau); free(T);
}
static void g_tpqrt(int k, int w, void **a) { g_tpqrt_(k, w, a, 1); }
static void g_tpqrt2(int k, int w, void **a) { g_tpqrt_(k, w, a, 0); }
/* aplica Q = H(1)...H(kk) (H(i) = I - tau_i w_i w_i^H) em C (left: nt x nc; right: nr x nt) */
static void x3_hseq(int left, int ct, long nt, long kk, const cd *W, const cd *tau, long nr, long nc, cd *C, long ldc) {
    /* Q C: aplica H(kk) primeiro; Q^H C: H(1)^H primeiro; C Q: H(1) primeiro; C Q^H: H(kk)^H primeiro */
    int fwd = left ? ct : !ct;
    for (long s = 0; s < kk; s++) {
        long i = fwd ? s : kk - 1 - s;
        cd t = ct ? ccj(tau[i]) : tau[i];
        if (left) larf_l(nt, nc, &W[i * nt], 1, t, C, ldc); else larf_r(nr, nt, &W[i * nt], 1, t, C, ldc);
    }
}
/* núcleo comum de xTPMQRT/xTPMLQT: V (q x kk, por colunas), tau, A/B na forma da rotina */
static void x3_tpm(int left, int ct, long m, long n, long kk, long l, const cd *V, long ldv, const cd *tau, cd *A, long lda, cd *B, long ldb) {
    long q = left ? m : n, nt = kk + q;
    cd *W = x3_tpw(1, q, kk, l, V, ldv);
    if (!W) return;
    if (left) {
        cd *C = zal(nt * n);
        if (C) {
            for (long j = 0; j < n; j++) { for (long i = 0; i < kk; i++) C[i + j * nt] = A[i + j * lda]; for (long i = 0; i < m; i++) C[kk + i + j * nt] = B[i + j * ldb]; }
            x3_hseq(1, ct, nt, kk, W, tau, nt, n, C, nt);
            for (long j = 0; j < n; j++) { for (long i = 0; i < kk; i++) A[i + j * lda] = C[i + j * nt]; for (long i = 0; i < m; i++) B[i + j * ldb] = C[kk + i + j * nt]; }
        }
        free(C);
    } else {
        cd *C = zal(m * nt);
        if (C) {
            for (long i = 0; i < m; i++) { for (long j = 0; j < kk; j++) C[i + j * m] = A[i + j * lda]; for (long j = 0; j < n; j++) C[i + (kk + j) * m] = B[i + j * ldb]; }
            x3_hseq(0, ct, nt, kk, W, tau, m, nt, C, m);
            for (long i = 0; i < m; i++) { for (long j = 0; j < kk; j++) A[i + j * lda] = C[i + j * m]; for (long j = 0; j < n; j++) B[i + j * ldb] = C[i + (kk + j) * m]; }
        }
        free(C);
    }
    free(W);
}
/* xTPMQRT/xTPMLQT: (side, trans, m, n, k, l, nb, v, ldv, t, ldt, a, lda, b, ldb, work, info) */
static void g_tpmqrt_(int k, int w, void **a, int lq) {
    INF(16);
    const char *nm = lq ? "TPMLQT" : "TPMQRT";
    int sd = CH(0), tr = CH(1), left = sd == 'L';
    long m = NI(2), n = NI(3), kk = NI(4), l = NI(5), nb = NI(6), ldv = NI(8), ldt = NI(10), lda = NI(12), ldb = NI(14);
    long q = left ? m : n;
    CK(sd != 'L' && sd != 'R', nm, 1); CK(!x3_trok(k, tr), nm, 2);
    CK(m < 0, nm, 3); CK(n < 0, nm, 4); CK(kk < 0, nm, 5); CK(l < 0 || l > kk, nm, 6);
    CK(nb < 1 || (nb > kk && kk > 0), nm, 7);
    CK(ldv < (lq ? kk : MAX(1, q)), nm, 9); CK(ldt < nb, nm, 11);
    CK(lda < MAX(1, left ? kk : m), nm, 13); CK(ldb < MAX(1, m), nm, 15);
    if (m == 0 || n == 0 || kk == 0) return;
    cd *V = lq ? 0 : ldm(k, a[7], ldv, q, kk), *tau = x3_tdiag(k, a[9], ldt, kk, nb);
    if (lq) { cd *R = ldm(k, a[7], ldv, kk, q); if (R) { V = x3_ht(R, kk, kk, q); free(R); } }
    long ar = left ? kk : m, ac = left ? n : kk;
    cd *A = ldm(k, a[11], lda, ar, ac), *B = ldm(k, a[13], ldb, m, n);
    if (V && tau && A && B) {
        /* LQ: Q_lq = Q_qr^H dos vetores V^H, então inverte a transposição */
        x3_tpm(left, lq ? tr == 'N' : tr != 'N', m, n, kk, l, V, q, tau, A, ar, B, m);
        stm(k, a[11], lda, A, ar, ac); stm(k, a[13], ldb, B, m, n);
    }
    free(V); free(tau); free(A); free(B);
}
static void g_tpmqrt(int k, int w, void **a) { g_tpmqrt_(k, w, a, 0); }
static void g_tpmlqt(int k, int w, void **a) { g_tpmqrt_(k, w, a, 1); }
/* xTPLQT/xTPLQT2: [A B] = [L 0] Q; A m x m triangular inferior, B m x n pentagonal (últimas l colunas
 * trapezoidais inferiores). É o QR de [A^H; B^H] com a transposta conjugada na saída. */
static void g_tplqt_(int k, int w, void **a, int blk) {
    int o = blk ? 1 : 0;
    INF(blk ? 11 : 9);
    const char *nm = blk ? "TPLQT" : "TPLQT2";
    long m = NI(0), n = NI(1), l = NI(2), mb = blk ? NI(3) : MAX(1, m), lda = NI(4 + o), ldb = NI(6 + o), ldt = NI(8 + o);
    CK(m < 0, nm, 1); CK(n < 0, nm, 2);
    CK(l < 0 || (l > MIN(m, n) && MIN(m, n) >= 0), nm, 3);
    if (blk) CK(mb < 1 || (mb > m && m > 0), nm, 4);
    CK(lda < MAX(1, m), nm, 5 + o); CK(ldb < MAX(1, m), nm, 7 + o); CK(ldt < (blk ? mb : MAX(1, m)), nm, 9 + o);
    if (m == 0 || n == 0) return;
    cd *A = ldm(k, a[3 + o], lda, m, m), *B = ldm(k, a[5 + o], ldb, m, n), *tau = zal(m), *T = zal(mb * m);
    cd *Ah = A ? x3_ht(A, m, m, m) : 0, *Bh = B ? x3_ht(B, m, m, n) : 0;
    if (Ah && Bh && tau && T) {
        x3_tpqrt2(n, m, l, Ah, m, Bh, n, tau);
        x3_tpT(n, m, l, mb, Bh, n, tau, T, mb);
        for (long j = 0; j < m; j++) for (long i = j; i < m; i++) sel(k, a[3 + o], i + j * lda, ccj(Ah[j + i * m]));
        for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) sel(k, a[5 + o], i + j * ldb, ccj(Bh[j + i * n]));
        stm(k, a[7 + o], ldt, T, mb, m);
    }
    free(A); free(B); free(Ah); free(Bh); free(tau); free(T);
}
static void g_tplqt(int k, int w, void **a) { g_tplqt_(k, w, a, 1); }
static void g_tplqt2(int k, int w, void **a) { g_tplqt_(k, w, a, 0); }
/* xTPRFB: (side, trans, direct, storev, m, n, k, l, v, ldv, t, ldt, a, lda, b, ldb, work, ldwork).
 * H = I - U T U^H com U = [I; V] (direct F) ou [V; I] (B); storev R guarda V^H por linhas. Sem INFO. */
static void g_tprfb(int k, int w, void **a) {
    int left = CH(0) == 'L', ct = CH(1) != 'N', fwd = CH(2) == 'F', col = CH(3) == 'C';
    long m = NI(4), n = NI(5), kk = NI(6), l = NI(7), ldv = NI(9), ldt = NI(11), lda = NI(13), ldb = NI(15);
    if (m <= 0 || n <= 0 || kk <= 0 || l < 0) return;
    long q = left ? m : n, nt = kk + q;
    cd *V = 0, *Tm = ldm(k, a[10], ldt, kk, kk);
    if (col) V = ldm(k, a[8], ldv, q, kk);
    else { cd *R = ldm(k, a[8], ldv, kk, q); if (R) { V = x3_ht(R, kk, kk, q); free(R); } }
    long ar = left ? kk : m, ac = left ? n : kk;
    cd *A = ldm(k, a[12], lda, ar, ac), *B = ldm(k, a[14], ldb, m, n), *U = V ? x3_tpw(fwd, q, kk, l, V, q) : 0;
    long cr = left ? nt : m, cc = left ? n : nt;
    cd *C = zal(cr * cc), *Y = zal(kk * (left ? cc : cr)), *Z = zal(kk * (left ? cc : cr));
    if (Tm && A && B && U && C && Y && Z) {
        for (long j = 0; j < kk; j++) for (long i = 0; i < kk; i++) if (fwd ? i > j : i < j) Tm[i + j * kk] = 0;
        /* C = [A; B] (F) ou [B; A] (B); por colunas no lado direito */
        long ao = fwd ? 0 : q, bo = fwd ? kk : 0;
        if (left) { for (long j = 0; j < n; j++) { for (long i = 0; i < kk; i++) C[ao + i + j * nt] = A[i + j * kk]; for (long i = 0; i < m; i++) C[bo + i + j * nt] = B[i + j * m]; } }
        else { for (long i = 0; i < m; i++) { for (long j = 0; j < kk; j++) C[i + (ao + j) * m] = A[i + j * m]; for (long j = 0; j < n; j++) C[i + (bo + j) * m] = B[i + j * m]; } }
        if (left) {
            lz_gemm(2, 0, kk, n, nt, 1, U, nt, C, nt, 0, Y, kk);
            lz_gemm(ct ? 2 : 0, 0, kk, n, kk, 1, Tm, kk, Y, kk, 0, Z, kk);
            lz_gemm(0, 0, nt, n, kk, -1, U, nt, Z, kk, 1, C, nt);
            for (long j = 0; j < n; j++) { for (long i = 0; i < kk; i++) A[i + j * kk] = C[ao + i + j * nt]; for (long i = 0; i < m; i++) B[i + j * m] = C[bo + i + j * nt]; }
        } else {
            lz_gemm(0, 0, m, kk, nt, 1, C, m, U, nt, 0, Y, m);
            lz_gemm(0, ct ? 2 : 0, m, kk, kk, 1, Y, m, Tm, kk, 0, Z, m);
            lz_gemm(0, 2, m, nt, kk, -1, Z, m, U, nt, 1, C, m);
            for (long i = 0; i < m; i++) { for (long j = 0; j < kk; j++) A[i + j * m] = C[i + (ao + j) * m]; for (long j = 0; j < n; j++) B[i + j * m] = C[i + (bo + j) * m]; }
        }
        stm(k, a[12], lda, A, ar, ac); stm(k, a[14], ldb, B, m, n);
    }
    free(V); free(Tm); free(A); free(B); free(U); free(C); free(Y); free(Z);
}

/* ================================================================ xGEQR/xGELQ/xGEMQR/xGEMLQ/xGETSLS */
static long x3_nb(long m, long n) { return MAX(1, MIN(32, MIN(m, n))); }
/* (m, n, a, lda, t, tsize, work, lwork, info) */
static void g_geqr_(int k, int w, void **a, int lq) {
    INF(8);
    const char *nm = lq ? "GELQ" : "GEQR";
    long m = NI(0), n = NI(1), lda = NI(3), ts = NI(5), lw = NI(7), mn = MIN(m, n);
    long nb = x3_nb(m, n), bl = lq ? m : n, tsz = nb * MAX(1, mn) + 5, lwr = MAX(1, nb * bl);
    int lqy = ts == -1 || ts == -2 || lw == -1 || lw == -2;
    CK(m < 0, nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, m), nm, 4);
    CK(ts < tsz && !lqy, nm, 6); CK(lw < lwr && !lqy, nm, 8);
    if (a[4]) {
        sel(k, a[4], 0, CM(tsz, 0));
        sel(k, a[4], 1, CM(lq ? nb : (m > 0 ? m : 1), 0));
        sel(k, a[4], 2, CM(lq ? (n > 0 ? n : 1) : nb, 0));
    }
    wq(k, a[6], lwr);
    if (lqy || mn == 0) return;
    cd *A = ldm(k, a[2], lda, m, n), *T = zal(nb * mn);
    if (A && T) {
        if (lq) x3_gelqt(m, n, nb, A, m, T, nb); else x3_geqrt(m, n, nb, A, m, T, nb);
        stm(k, a[2], lda, A, m, n);
        for (long j = 0; j < mn; j++) for (long i = 0; i < nb; i++) sel(k, a[4], 5 + i + j * nb, T[i + j * nb]);
    }
    free(A); free(T);
}
static void g_geqr(int k, int w, void **a) { g_geqr_(k, w, a, 0); }
static void g_gelq(int k, int w, void **a) { g_geqr_(k, w, a, 1); }
/* (side, trans, m, n, k, a, lda, t, tsize, c, ldc, work, lwork, info) */
static void g_gemqr_(int k, int w, void **a, int lq) {
    INF(13);
    const char *nm = lq ? "GEMLQ" : "GEMQR";
    int sd = CH(0), tr = CH(1), left = sd == 'L';
    long m = NI(2), n = NI(3), kk = NI(4), lda = NI(6), ts = NI(8), ldc = NI(10), lw = NI(12), q = left ? m : n;
    long nb = a[7] && ts >= 5 ? (long)CR(gel(k, a[7], lq ? 1 : 2)) : 1;
    if (nb < 1) nb = 1;
    long lwr = MAX(1, nb * (left ? n : m));
    int lqy = lw == -1 || lw == -2;
    CK(sd != 'L' && sd != 'R', nm, 1); CK(!x3_trok(k, tr), nm, 2);
    CK(m < 0, nm, 3); CK(n < 0, nm, 4); CK(kk < 0 || kk > q, nm, 5);
    CK(lda < MAX(1, lq ? kk : q), nm, 7); CK(ts < 5, nm, 9); CK(ldc < MAX(1, m), nm, 11);
    CK(lw < lwr && !lqy, nm, 13);
    wq(k, a[11], lwr);
    if (lqy || MIN(m, MIN(n, kk)) == 0) return;
    cd *V = lq ? ldm(k, a[5], lda, kk, q) : ldm(k, a[5], lda, q, kk), *C = ldm(k, a[9], ldc, m, n), *tau = zal(kk);
    if (V && C && tau) {
        for (long i = 0; i < kk; i++) tau[i] = gel(k, a[7], 5 + (i % nb) + i * nb);
        ort_mul(lq ? 1 : 0, left, tr != 'N', m, n, kk, V, lq ? kk : q, tau, C, m);
        stm(k, a[9], ldc, C, m, n);
    }
    free(V); free(C); free(tau);
}
static void g_gemqr(int k, int w, void **a) { g_gemqr_(k, w, a, 0); }
static void g_gemlq(int k, int w, void **a) { g_gemqr_(k, w, a, 1); }
/* xGETSLS/xGELST: (trans, m, n, nrhs, a, lda, b, ldb, work, lwork, info) — mesma solução do xGELS */
static void g_getsls_(int k, int w, void **a, const char *nm) {
    INF(10);
    int tr = CH(0);
    long m = NI(1), n = NI(2), nr = NI(3), lda = NI(5), ldb = NI(7), lw = NI(9), mn = MIN(m, n);
    long lwr = MAX(1, mn + MAX(mn, nr) * x3_nb(m, n));
    int lqy = lw == -1 || lw == -2;
    CK(!x3_trok(k, tr), nm, 1); CK(m < 0, nm, 2); CK(n < 0, nm, 3); CK(nr < 0, nm, 4);
    CK(lda < MAX(1, m), nm, 6); CK(ldb < MAX(1, MAX(m, n)), nm, 8);
    CK(lw < MAX(1, mn + MAX(mn, nr)) && !lqy, nm, 10);
    wq(k, a[8], lwr);
    if (lqy) return;
    if (MIN(mn, nr) == 0) {
        for (long j = 0; j < nr; j++) for (long i = 0; i < MAX(m, n); i++) sel(k, a[6], i + j * ldb, 0);
        return;
    }
    long mx = MAX(m, n);
    cd *A = ldm(k, a[4], lda, m, n), *B = ldm(k, a[6], ldb, mx, nr);
    if (A && B) {
        long r = ort_gels(tr != 'N', m, n, nr, A, m, B, mx);
        is(info, 0, r);
        stm(k, a[4], lda, A, m, n);
        if (!r) stm(k, a[6], ldb, B, mx, nr);
    }
    free(A); free(B);
}
static void g_getsls(int k, int w, void **a) { g_getsls_(k, w, a, "GETSLS"); }
static void g_gelst(int k, int w, void **a) { g_getsls_(k, w, a, "GELST"); }

/* ================================================================ R com diagonal não negativa */
/* xLARFGP: como xLARFG, mas beta >= 0 */
static cd x3_larfgp(int k, long n, cd *alpha, cd *x, long inc) {
    if (n <= 0) return 0;
    double smlnum = sfmk(k) / epsk(k);
    double xnorm = lz_nrm2(n - 1, x, inc), ar = CR(*alpha), ai = CI(*alpha);
    cd tau;
    if (xnorm == 0) {
        if (ai == 0) {
            if (ar >= 0) return 0;
            for (long j = 0; j < n - 1; j++) x[j * inc] = 0;
            *alpha = CM(-ar, 0);
            return 2;
        }
        xnorm = la_lapy2(ar, ai);
        for (long j = 0; j < n - 1; j++) x[j * inc] = 0;
        *alpha = CM(xnorm, 0);
        return CM(1 - ar / xnorm, -ai / xnorm);
    }
    double beta = __builtin_copysign(la_lapy3(ar, ai, xnorm), ar);
    int knt = 0;
    if (fabs(beta) < smlnum) {
        double bignum = 1 / smlnum;
        do {
            knt++;
            for (long j = 0; j < n - 1; j++) x[j * inc] = csc(bignum, x[j * inc]);
            beta *= bignum; ar *= bignum; ai *= bignum;
        } while (fabs(beta) < smlnum && knt < 20);
        xnorm = lz_nrm2(n - 1, x, inc);
        beta = __builtin_copysign(la_lapy3(ar, ai, xnorm), ar);
    }
    cd save = CM(ar, ai), al = CM(ar + beta, ai);
    if (beta < 0) {
        beta = -beta;
        tau = csc(-1 / beta, al);
    } else {
        double r = ai * (ai / CR(al)) + xnorm * (xnorm / CR(al));
        tau = CM(r / beta, -ai / beta);
        al = CM(-r, ai);
    }
    al = cdv(1, al);
    if (cab(tau) <= smlnum) {
        double sr = CR(save), si = CI(save);
        if (si == 0) {
            if (sr >= 0) tau = 0;
            else { tau = 2; for (long j = 0; j < n - 1; j++) x[j * inc] = 0; beta = -sr; }
        } else {
            xnorm = la_lapy2(sr, si);
            tau = CM(1 - sr / xnorm, -si / xnorm);
            for (long j = 0; j < n - 1; j++) x[j * inc] = 0;
            beta = xnorm;
        }
    } else {
        for (long j = 0; j < n - 1; j++) x[j * inc] = cmul(al, x[j * inc]);
    }
    for (int j = 0; j < knt; j++) beta *= smlnum;
    *alpha = CM(beta, 0);
    return tau;
}
/* (n, alpha, x, incx, tau) */
static void g_larfgp(int k, int w, void **a) {
    long n = NI(0), inc = NI(3);
    if (n <= 0) { sel(k, a[4], 0, 0); return; }
    cd al = gel(k, a[1], 0), *x = x3_ldvs(k, a[2], n - 1, inc);
    if (!x) return;
    cd t = x3_larfgp(k, n, &al, x, 1);
    x3_stvs(k, a[2], x, n - 1, inc);
    sel(k, a[1], 0, al); sel(k, a[4], 0, t);
    free(x);
}
static void x3_geqr2p(int k, long m, long n, cd *A, long lda, cd *tau) {
    long kk = MIN(m, n);
    for (long i = 0; i < kk; i++) {
        tau[i] = x3_larfgp(k, m - i, &A[i + i * lda], &A[MIN(i + 1, m - 1) + i * lda], 1);
        if (i < n - 1) {
            cd alpha = A[i + i * lda];
            A[i + i * lda] = 1;
            larf_l(m - i, n - i - 1, &A[i + i * lda], 1, ccj(tau[i]), &A[i + (i + 1) * lda], lda);
            A[i + i * lda] = alpha;
        }
    }
}
/* xGEQR2P (m, n, a, lda, tau, work, info) / xGEQRFP (+ lwork) */
static void g_geqrfp_(int k, int w, void **a, int lwi) {
    INF(lwi ? 7 : 6);
    const char *nm = lwi ? "GEQRFP" : "GEQR2P";
    long m = NI(0), n = NI(1), lda = NI(3), mn = MIN(m, n);
    CK(m < 0, nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, m), nm, 4);
    if (lwi) {
        long lw = NI(6);
        CK(lw < (mn == 0 ? 1 : MAX(1, n)) && lw != -1, nm, 7);
        if (la_qry(k, a[5], lw, mn == 0 ? 1 : n * 32)) return;
    }
    if (mn == 0) return;
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(mn);
    if (A && tau) { x3_geqr2p(k, m, n, A, m, tau); stm(k, a[2], lda, A, m, n); stv(k, a[4], tau, mn); }
    free(A); free(tau);
}
static void g_geqr2p(int k, int w, void **a) { g_geqrfp_(k, w, a, 0); }
static void g_geqrfp(int k, int w, void **a) { g_geqrfp_(k, w, a, 1); }

/* ================================================================ xLARFY */
/* (uplo, n, v, incv, tau, c, ldc, work): C = H C H^H, H = I - tau v v^H, C hermitiana num triângulo */
static void g_larfy(int k, int w, void **a) {
    int up = CH(0) == 'U';
    long n = NI(1), inc = NI(3), ldc = NI(6);
    cd tau = NC(4);
    if (n <= 0 || cz(tau)) return;
    cd *v = x3_ldvs(k, a[2], n, inc), *C = zal(n * n), *X = zal(n * n), *Y = zal(n * n);
    if (v && C && X && Y) {
        for (long j = 0; j < n; j++)
            for (long i = 0; i < n; i++) {
                int dentro = up ? i <= j : i >= j;
                cd c = dentro ? gel(k, a[5], i + j * ldc) : ccj(gel(k, a[5], j + i * ldc));
                C[i + j * n] = i == j ? CM(CR(c), 0) : c;
            }
        /* H = I - tau v v^H explícita; X = H C; Y = X H^H */
        cd *H = zal(n * n);
        if (H) {
            for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) H[i + j * n] = (i == j ? 1 : 0) - cmul(tau, cmul(v[i], ccj(v[j])));
            lz_gemm(0, 0, n, n, n, 1, H, n, C, n, 0, X, n);
            lz_gemm(0, 2, n, n, n, 1, X, n, H, n, 0, Y, n);
            for (long j = 0; j < n; j++)
                for (long i = 0; i < n; i++)
                    if (up ? i <= j : i >= j) sel(k, a[5], i + j * ldc, i == j && KCPLX(k) ? CM(CR(Y[i + j * n]), 0) : Y[i + j * n]);
            free(H);
        }
    }
    free(v); free(C); free(X); free(Y);
}

/* ================================================================ RZ (xTZRZF & cia.) */
/* xLARZ: H = I - tau v v^H, v = [1; 0; v(1:l)] atuando na linha/coluna 1 e nas últimas l */
static void x3_larz(int left, long m, long n, long l, const cd *v, cd tau, cd *C, long ldc) {
    if (cz(tau)) return;
    if (left) {
        for (long j = 0; j < n; j++) {
            cd s = C[j * ldc];
            for (long r = 0; r < l; r++) s += cmul(ccj(v[r]), C[m - l + r + j * ldc]);
            s = cmul(tau, s);
            C[j * ldc] -= s;
            for (long r = 0; r < l; r++) C[m - l + r + j * ldc] -= cmul(v[r], s);
        }
    } else {
        for (long i = 0; i < m; i++) {
            cd s = C[i];
            for (long r = 0; r < l; r++) s += cmul(C[i + (n - l + r) * ldc], v[r]);
            s = cmul(tau, s);
            C[i] -= s;
            for (long r = 0; r < l; r++) C[i + (n - l + r) * ldc] -= cmul(s, ccj(v[r]));
        }
    }
}
/* (side, m, n, l, v, incv, tau, c, ldc, work) */
static void g_larz(int k, int w, void **a) {
    int left = CH(0) == 'L';
    long m = NI(1), n = NI(2), l = NI(3), inc = NI(5), ldc = NI(8);
    cd tau = NC(6);
    if (cz(tau) || m <= 0 || n <= 0) return;
    cd *v = x3_ldvs(k, a[4], l, inc), *C = ldm(k, a[7], ldc, m, n);
    if (v && C) { x3_larz(left, m, n, l, v, tau, C, m); stm(k, a[7], ldc, C, m, n); }
    free(v); free(C);
}
/* xLATRZ: [A1 A2] (m x n, A1 m x m triangular superior, A2 m x l) = [R 0] Z */
static void x3_latrz(long m, long n, long l, cd *A, long lda, cd *tau) {
    if (m == 0) return;
    if (m == n) { for (long i = 0; i < n; i++) tau[i] = 0; return; }
    cd *v = zal(l);
    if (!v) return;
    for (long i = m - 1; i >= 0; i--) {
        for (long r = 0; r < l; r++) A[i + (n - l + r) * lda] = ccj(A[i + (n - l + r) * lda]);
        cd alpha = ccj(A[i + i * lda]);
        for (long r = 0; r < l; r++) v[r] = A[i + (n - l + r) * lda];
        cd t = z_larfg(l + 1, &alpha, v, 1);
        for (long r = 0; r < l; r++) A[i + (n - l + r) * lda] = v[r];
        tau[i] = ccj(t);
        /* aplica H(i) em A(0:i-1, i:n-1) pela direita */
        x3_larz(0, i, n - i, l, v, ccj(tau[i]), &A[i * lda], lda);
        A[i + i * lda] = ccj(alpha);
    }
    free(v);
}
/* (m, n, l, a, lda, tau, work) */
static void g_latrz(int k, int w, void **a) {
    long m = NI(0), n = NI(1), l = NI(2), lda = NI(4);
    if (m <= 0) return;
    cd *A = ldm(k, a[3], lda, m, n), *tau = zal(m);
    if (A && tau) { x3_latrz(m, n, l, A, m, tau); stm(k, a[3], lda, A, m, n); stv(k, a[5], tau, m); }
    free(A); free(tau);
}
/* (m, n, a, lda, tau, work, lwork, info) */
static void g_tzrzf(int k, int w, void **a) {
    INF(7);
    long m = NI(0), n = NI(1), lda = NI(3), lw = NI(6);
    long lmin = (m == 0 || m == n) ? 1 : MAX(1, m), lopt = (m == 0 || m == n) ? 1 : m * 32;
    CK(m < 0, "TZRZF", 1); CK(n < m, "TZRZF", 2); CK(lda < MAX(1, m), "TZRZF", 4);
    CK(lw < lmin && lw != -1, "TZRZF", 7);
    wq(k, a[5], lopt);
    if (lw == -1 || m == 0) return;
    if (m == n) { for (long i = 0; i < n; i++) sel(k, a[4], i, 0); return; }
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(m);
    if (A && tau) { x3_latrz(m, n, n - m, A, m, tau); stm(k, a[2], lda, A, m, n); stv(k, a[4], tau, m); }
    free(A); free(tau);
}
/* xLARZT: só direct = B, storev = R (como a referência). (direct, storev, n, k, v, ldv, tau, t, ldt) */
static void g_larzt(int k, int w, void **a) {
    iv info = {0, 4};
    long n = NI(2), kk = NI(3), lv = NI(5), ldt = NI(8);
    if (CH(0) != 'B') XE("LARZT", 1);
    if (CH(1) != 'R') XE("LARZT", 2);
    if (kk <= 0) return;
    cd *V = ldm(k, a[4], lv, kk, n), *tau = ldv(k, a[6], kk), *T = ldm(k, a[7], ldt, kk, kk);
    if (V && tau && T) {
        for (long i = kk - 1; i >= 0; i--) {
            if (cz(tau[i])) { for (long j = i; j < kk; j++) T[j + i * kk] = 0; continue; }
            if (i < kk - 1) {
                /* T(i+1:k, i) = -tau(i) V(i+1:k, :) V(i, :)^H; depois T(i+1:k, i) = T(i+1:k, i+1:k) T(i+1:k, i) */
                long q = kk - 1 - i;
                cd *g = zal(q);
                if (!g) break;
                for (long r = 0; r < q; r++) {
                    cd s = 0;
                    for (long c = 0; c < n; c++) s += cmul(V[i + 1 + r + c * kk], ccj(V[i + c * kk]));
                    g[r] = cmul(-tau[i], s);
                }
                for (long r = q - 1; r >= 0; r--) {
                    cd s = 0;
                    for (long c = 0; c <= r; c++) s += cmul(T[i + 1 + r + (i + 1 + c) * kk], g[c]);
                    T[i + 1 + r + i * kk] = s;
                }
                free(g);
            }
            T[i + i * kk] = tau[i];
        }
        for (long j = 0; j < kk; j++) for (long i = j; i < kk; i++) sel(k, a[7], i + j * ldt, T[i + j * kk]);
    }
    free(V); free(tau); free(T);
}
/* xLARZB: (side, trans, direct, storev, m, n, k, l, v, ldv, t, ldt, c, ldc, work, ldwork), só B/R */
static void g_larzb(int k, int w, void **a) {
    iv info = {0, 4};
    int left = CH(0) == 'L', notr = CH(1) == 'N';
    long m = NI(4), n = NI(5), kk = NI(6), l = NI(7), ldv = NI(9), ldt = NI(11), ldc = NI(13);
    if (m <= 0 || n <= 0) return;
    if (CH(2) != 'B') XE("LARZB", 3);
    if (CH(3) != 'R') XE("LARZB", 4);
    cd *V = ldm(k, a[8], ldv, kk, l), *T = ldm(k, a[10], ldt, kk, kk), *C = ldm(k, a[12], ldc, m, n);
    cd *W = zal((left ? n : m) * kk), *X = zal((left ? n : m) * kk);
    if (V && T && C && W && X) {
        for (long j = 0; j < kk; j++) for (long i = 0; i < j; i++) T[i + j * kk] = 0;   /* T triangular inferior */
        if (left) {
            /* W (n x k) = C(0:k-1, :)^T + C(m-l:m-1, :)^T V^H; W = W op(T), op = T^H se trans = N (TRANST = C), senão T */
            for (long j = 0; j < kk; j++) for (long c = 0; c < n; c++) {
                cd s = C[j + c * m];
                for (long r = 0; r < l; r++) s += cmul(C[m - l + r + c * m], ccj(V[j + r * kk]));
                W[c + j * n] = s;
            }
            lz_gemm(0, notr ? 2 : 0, n, kk, kk, 1, W, n, T, kk, 0, X, n);
            for (long c = 0; c < n; c++) for (long i = 0; i < kk; i++) C[i + c * m] -= X[c + i * n];
            for (long r = 0; r < l; r++) for (long c = 0; c < n; c++) {
                cd s = 0;
                for (long i = 0; i < kk; i++) s += cmul(V[i + r * kk], X[c + i * n]);
                C[m - l + r + c * m] -= s;
            }
        } else {
            /* W (m x k) = C(:, 0:k-1) + C(:, n-l:n-1) V^T; W = W conj(T) (trans = N) ou W T^T; C -= ... */
            for (long j = 0; j < kk; j++) for (long i = 0; i < m; i++) {
                cd s = C[i + j * m];
                for (long r = 0; r < l; r++) s += cmul(C[i + (n - l + r) * m], V[j + r * kk]);
                W[i + j * m] = s;
            }
            for (long j = 0; j < kk; j++) for (long i = 0; i < m; i++) {
                cd s = 0;
                for (long c = 0; c < kk; c++) s += cmul(W[i + c * m], notr ? ccj(T[c + j * kk]) : T[j + c * kk]);
                X[i + j * m] = s;
            }
            for (long j = 0; j < kk; j++) for (long i = 0; i < m; i++) C[i + j * m] -= X[i + j * m];
            for (long r = 0; r < l; r++) for (long i = 0; i < m; i++) {
                cd s = 0;
                for (long c = 0; c < kk; c++) s += cmul(X[i + c * m], ccj(V[c + r * kk]));
                C[i + (n - l + r) * m] -= s;
            }
        }
        stm(k, a[12], ldc, C, m, n);
    }
    free(V); free(T); free(C); free(W); free(X);
}
/* xORMR3/xUNMR3 (side, trans, m, n, k, l, a, lda, tau, c, ldc, work, info) e xORMRZ (+ lwork) */
static void g_ormr3_(int k, int w, void **a, int lwi) {
    INF(lwi ? 13 : 12);
    const char *nm = lwi ? NOMEOU("ORMRZ", "UNMRZ") : NOMEOU("ORMR3", "UNMR3");
    int sd = CH(0), tr = CH(1), left = sd == 'L', notr = tr == 'N';
    long m = NI(2), n = NI(3), kk = NI(4), l = NI(5), lda = NI(7), ldc = NI(10), nq = left ? m : n, nw = left ? n : m;
    CK(sd != 'L' && sd != 'R', nm, 1); CK(!x3_trok(k, tr), nm, 2);
    CK(m < 0, nm, 3); CK(n < 0, nm, 4); CK(kk < 0 || kk > nq, nm, 5);
    CK(l < 0 || (left && l > m) || (!left && l > n), nm, 6);
    CK(lda < MAX(1, kk), nm, 8); CK(ldc < MAX(1, m), nm, 11);
    if (lwi) {
        long lw = NI(12);
        CK(lw < MAX(1, nw) && lw != -1, nm, 13);
        wq(k, a[11], (m == 0 || n == 0) ? 1 : MAX(1, nw) * 32);
        if (lw == -1) return;
    }
    if (m == 0 || n == 0 || kk == 0) return;
    cd *A = ldm(k, a[6], lda, kk, nq), *tau = ldv(k, a[8], kk), *C = ldm(k, a[9], ldc, m, n), *v = zal(l);
    if (A && tau && C && v) {
        int fwd = (left && !notr) || (!left && notr);
        for (long s = 0; s < kk; s++) {
            long i = fwd ? s : kk - 1 - s;
            for (long r = 0; r < l; r++) v[r] = A[i + (nq - l + r) * kk];
            cd t = notr ? tau[i] : ccj(tau[i]);
            if (left) x3_larz(1, m - i, n, l, v, t, &C[i], m);
            else x3_larz(0, m, n - i, l, v, t, &C[i * m], m);
        }
        stm(k, a[9], ldc, C, m, n);
    }
    free(A); free(tau); free(C); free(v);
}
static void g_ormr3(int k, int w, void **a) { g_ormr3_(k, w, a, 0); }
static void g_ormrz(int k, int w, void **a) { g_ormr3_(k, w, a, 1); }
/* xTZRQF (antiga): (m, n, a, lda, tau, info) */
static void g_tzrqf(int k, int w, void **a) {
    INF(5);
    long m = NI(0), n = NI(1), lda = NI(3);
    CK(m < 0, "TZRQF", 1); CK(n < m, "TZRQF", 2); CK(lda < MAX(1, m), "TZRQF", 4);
    if (m == 0) return;
    if (m == n) { for (long i = 0; i < n; i++) sel(k, a[4], i, 0); return; }
    cd *A = ldm(k, a[2], lda, m, n), *tau = zal(m), *z = zal(n - m), *wv = zal(m);
    if (A && tau && z && wv) {
        long l = n - m, m1 = MIN(m + 1, n) - 1;
        for (long kk = m - 1; kk >= 0; kk--) {
            A[kk + kk * m] = ccj(A[kk + kk * m]);
            for (long r = 0; r < l; r++) A[kk + (m1 + r) * m] = ccj(A[kk + (m1 + r) * m]);
            cd alpha = A[kk + kk * m];
            for (long r = 0; r < l; r++) z[r] = A[kk + (m1 + r) * m];
            cd t = z_larfg(l + 1, &alpha, z, 1);
            for (long r = 0; r < l; r++) A[kk + (m1 + r) * m] = z[r];
            A[kk + kk * m] = alpha;
            tau[kk] = ccj(t);
            if (!cz(tau[kk]) && kk > 0) {
                /* w = a(k) + B z; a(k) -= conj(tau) w; B -= conj(tau) w z^H */
                cd ct = ccj(tau[kk]);
                for (long i = 0; i < kk; i++) {
                    cd s = A[i + kk * m];
                    for (long r = 0; r < l; r++) s += cmul(A[i + (m1 + r) * m], z[r]);
                    wv[i] = s;
                }
                for (long i = 0; i < kk; i++) A[i + kk * m] -= cmul(ct, wv[i]);
                for (long r = 0; r < l; r++) for (long i = 0; i < kk; i++) A[i + (m1 + r) * m] -= cmul(ct, cmul(wv[i], ccj(z[r])));
            }
        }
        stm(k, a[2], lda, A, m, n); stv(k, a[4], tau, m);
    }
    free(A); free(tau); free(z); free(wv);
}
/* xLATZM (antiga): (side, m, n, v, incv, tau, c1, c2, ldc, work) */
static void g_latzm(int k, int w, void **a) {
    int left = CH(0) == 'L';
    long m = NI(1), n = NI(2), inc = NI(4), ldc = NI(8);
    cd tau = NC(5);
    if (MIN(m, n) == 0 || cz(tau)) return;
    long nv = left ? m - 1 : n - 1;
    cd *v = x3_ldvs(k, a[3], nv, inc);
    cd *C1 = left ? ldm(k, a[6], ldc, 1, n) : ldm(k, a[6], 1, m, 1), *C2 = left ? ldm(k, a[7], ldc, m - 1, n) : ldm(k, a[7], ldc, m, n - 1);
    if (v && C1 && C2) {
        if (left) {
            for (long j = 0; j < n; j++) {
                cd s = C1[j];
                for (long r = 0; r < m - 1; r++) s += cmul(ccj(v[r]), C2[r + j * (m - 1)]);
                C1[j] -= cmul(tau, s);
                for (long r = 0; r < m - 1; r++) C2[r + j * (m - 1)] -= cmul(tau, cmul(v[r], s));
            }
            stm(k, a[6], ldc, C1, 1, n); stm(k, a[7], ldc, C2, m - 1, n);
        } else {
            for (long i = 0; i < m; i++) {
                cd s = C1[i];
                for (long c = 0; c < n - 1; c++) s += cmul(C2[i + c * m], v[c]);
                C1[i] -= cmul(tau, s);
                for (long c = 0; c < n - 1; c++) C2[i + c * m] -= cmul(tau, cmul(s, ccj(v[c])));
            }
            stm(k, a[6], 1, C1, m, 1); stm(k, a[7], ldc, C2, m, n - 1);
        }
    }
    free(v); free(C1); free(C2);
}

/* ================================================================ fatorações generalizadas QR/RQ e GLM/LSE */
static void x3_ggqrf(long n, long m, long p, cd *A, long lda, cd *ta, cd *B, long ldb, cd *tb) {
    ort_geqr2(n, m, A, lda, ta);
    ort_mul(0, 1, 1, n, p, MIN(n, m), A, lda, ta, B, ldb);
    ort_gerq2(n, p, B, ldb, tb);
}
static void x3_ggrqf(long m, long p, long n, cd *A, long lda, cd *ta, cd *B, long ldb, cd *tb) {
    ort_gerq2(m, n, A, lda, ta);
    ort_mul(3, 0, 1, p, n, MIN(m, n), &A[MAX(0, m - n)], lda, ta, B, ldb);
    ort_geqr2(p, n, B, ldb, tb);
}
/* xGGQRF (n, m, p, a, lda, taua, b, ldb, taub, work, lwork, info) */
static void g_ggqrf(int k, int w, void **a) {
    INF(11);
    long n = NI(0), m = NI(1), p = NI(2), lda = NI(4), ldb = NI(7), lw = NI(10), mx = MAX(n, MAX(m, p));
    CK(n < 0, "GGQRF", 1); CK(m < 0, "GGQRF", 2); CK(p < 0, "GGQRF", 3);
    CK(lda < MAX(1, n), "GGQRF", 5); CK(ldb < MAX(1, n), "GGQRF", 8);
    CK(lw < MAX(1, mx) && lw != -1, "GGQRF", 11);
    wq(k, a[9], MAX(1, mx * 32));
    if (lw == -1) return;
    cd *A = ldm(k, a[3], lda, n, m), *B = ldm(k, a[6], ldb, n, p), *ta = zal(MIN(n, m)), *tb = zal(MIN(n, p));
    if (A && B && ta && tb) {
        x3_ggqrf(n, m, p, A, n, ta, B, n, tb);
        stm(k, a[3], lda, A, n, m); stm(k, a[6], ldb, B, n, p);
        stv(k, a[5], ta, MIN(n, m)); stv(k, a[8], tb, MIN(n, p));
    }
    free(A); free(B); free(ta); free(tb);
}
/* xGGRQF (m, p, n, a, lda, taua, b, ldb, taub, work, lwork, info) */
static void g_ggrqf(int k, int w, void **a) {
    INF(11);
    long m = NI(0), p = NI(1), n = NI(2), lda = NI(4), ldb = NI(7), lw = NI(10), mx = MAX(n, MAX(m, p));
    CK(m < 0, "GGRQF", 1); CK(p < 0, "GGRQF", 2); CK(n < 0, "GGRQF", 3);
    CK(lda < MAX(1, m), "GGRQF", 5); CK(ldb < MAX(1, p), "GGRQF", 8);
    CK(lw < MAX(1, mx) && lw != -1, "GGRQF", 11);
    wq(k, a[9], MAX(1, mx * 32));
    if (lw == -1) return;
    cd *A = ldm(k, a[3], lda, m, n), *B = ldm(k, a[6], ldb, p, n), *ta = zal(MIN(m, n)), *tb = zal(MIN(p, n));
    if (A && B && ta && tb) {
        x3_ggrqf(m, p, n, A, m, ta, B, p, tb);
        stm(k, a[3], lda, A, m, n); stm(k, a[6], ldb, B, p, n);
        stv(k, a[5], ta, MIN(m, n)); stv(k, a[8], tb, MIN(p, n));
    }
    free(A); free(B); free(ta); free(tb);
}
/* xGGGLM (n, m, p, a, lda, b, ldb, d, x, y, work, lwork, info): min ||y|| com d = A x + B y */
static void g_ggglm(int k, int w, void **a) {
    INF(12);
    long n = NI(0), m = NI(1), p = NI(2), lda = NI(4), ldb = NI(6), lw = NI(11), np = MIN(n, p);
    long lmin = n == 0 ? 1 : m + n + p, lopt = n == 0 ? 1 : m + np + MAX(n, p) * 32;
    CK(n < 0, "GGGLM", 1); CK(m < 0 || m > n, "GGGLM", 2); CK(p < 0 || p < n - m, "GGGLM", 3);
    CK(lda < MAX(1, n), "GGGLM", 5); CK(ldb < MAX(1, n), "GGGLM", 7);
    CK(lw < lmin && lw != -1, "GGGLM", 12);
    wq(k, a[10], lopt);
    if (lw == -1) return;
    if (n == 0) { for (long i = 0; i < m; i++) sel(k, a[8], i, 0); for (long i = 0; i < p; i++) sel(k, a[9], i, 0); return; }
    cd *A = ldm(k, a[3], lda, n, m), *B = ldm(k, a[5], ldb, n, p), *D = ldv(k, a[7], n), *X = zal(m), *Y = zal(p);
    cd *ta = zal(MIN(n, m)), *tb = zal(np);
    if (A && B && D && X && Y && ta && tb) {
        long r = 0;
        x3_ggqrf(n, m, p, A, n, ta, B, n, tb);
        ort_mul(0, 1, 1, n, 1, m, A, n, ta, D, n);
        if (n > m) {
            if (x3_trsu(n - m, &B[m + (m + p - n) * n], n, &D[m])) r = 1;
            else for (long i = 0; i < n - m; i++) Y[m + p - n + i] = D[m + i];
        }
        if (!r) {
            for (long i = 0; i < m; i++) {
                cd s = 0;
                for (long j = 0; j < n - m; j++) s += cmul(B[i + (m + p - n + j) * n], Y[m + p - n + j]);
                D[i] -= s;
            }
            if (m > 0) { if (x3_trsu(m, A, n, D)) r = 2; else for (long i = 0; i < m; i++) X[i] = D[i]; }
        }
        if (!r) {
            ort_mul(3, 1, 1, p, 1, np, &B[MAX(0, n - p)], n, tb, Y, p);
            stv(k, a[8], X, m); stv(k, a[9], Y, p);
        }
        is(info, 0, r);
        stm(k, a[3], lda, A, n, m); stm(k, a[5], ldb, B, n, p); stv(k, a[7], D, n);
    }
    free(A); free(B); free(D); free(X); free(Y); free(ta); free(tb);
}
/* xGGLSE (m, n, p, a, lda, b, ldb, c, d, x, work, lwork, info): min ||c - A x|| com B x = d */
static void g_gglse(int k, int w, void **a) {
    INF(12);
    long m = NI(0), n = NI(1), p = NI(2), lda = NI(4), ldb = NI(6), lw = NI(11), mn = MIN(m, n);
    long lmin = n == 0 ? 1 : m + n + p, lopt = n == 0 ? 1 : p + mn + MAX(m, n) * 32;
    CK(m < 0, "GGLSE", 1); CK(n < 0, "GGLSE", 2); CK(p < 0 || p > n || p < n - m, "GGLSE", 3);
    CK(lda < MAX(1, m), "GGLSE", 5); CK(ldb < MAX(1, p), "GGLSE", 7);
    CK(lw < lmin && lw != -1, "GGLSE", 12);
    wq(k, a[10], lopt);
    if (lw == -1 || n == 0) return;
    cd *A = ldm(k, a[3], lda, m, n), *B = ldm(k, a[5], ldb, p, n), *C = ldv(k, a[7], m), *D = ldv(k, a[8], p), *X = zal(n);
    cd *tb = zal(MIN(p, n)), *ta = zal(mn);
    if (A && B && C && D && X && tb && ta) {
        long r = 0;
        x3_ggrqf(p, m, n, B, p, tb, A, m, ta);
        ort_mul(0, 1, 1, m, 1, mn, A, m, ta, C, m);
        if (p > 0) {
            if (x3_trsu(p, &B[(n - p) * p], p, D)) r = 1;
            else {
                for (long i = 0; i < p; i++) X[n - p + i] = D[i];
                for (long i = 0; i < n - p; i++) {
                    cd s = 0;
                    for (long j = 0; j < p; j++) s += cmul(A[i + (n - p + j) * m], D[j]);
                    C[i] -= s;
                }
            }
        }
        if (!r && n > p) { if (x3_trsu(n - p, A, m, C)) r = 2; else for (long i = 0; i < n - p; i++) X[i] = C[i]; }
        if (!r) {
            long nr;
            if (m < n) {
                nr = m + p - n;
                for (long i = 0; i < nr; i++) {
                    cd s = 0;
                    for (long j = 0; j < n - m; j++) s += cmul(A[n - p + i + (m + j) * m], D[nr + j]);
                    C[n - p + i] -= s;
                }
            } else nr = p;
            if (nr > 0) {
                for (long i = 0; i < nr; i++) {
                    cd s = 0;
                    for (long j = i; j < nr; j++) s += cmul(A[n - p + i + (n - p + j) * m], D[j]);
                    D[i] = s;
                }
                for (long i = 0; i < nr; i++) C[n - p + i] -= D[i];
            }
            ort_mul(3, 1, 1, n, 1, p, B, p, tb, X, n);
            stv(k, a[9], X, n);
        }
        is(info, 0, r);
        stm(k, a[3], lda, A, m, n); stm(k, a[5], ldb, B, p, n); stv(k, a[7], C, m); stv(k, a[8], D, p);
    }
    free(A); free(B); free(C); free(D); free(X); free(tb); free(ta);
}

/* ================================================================ xGETC2/xGESC2 (pivô completo) */
/* (n, a, lda, ipiv, jpiv, info) */
static void g_getc2(int k, int w, void **a) {
    iv info = VI(5);
    is(info, 0, 0);
    long n = NI(0), lda = NI(2);
    if (n <= 0) return;
    double eps = epsk(k), smlnum = sfmk(k) / eps;
    cd *A = ldm(k, a[1], lda, n, n);
    if (!A) return;
    long r = 0;
    if (n == 1) {
        is(VI(3), 0, 1); is(VI(4), 0, 1);
        if (cab(A[0]) < smlnum) { r = 1; A[0] = CM(smlnum, 0); }
    } else {
        double smin = 0;
        for (long i = 0; i < n - 1; i++) {
            double xmax = 0;
            long ipv = i, jpv = i;
            for (long ip = i; ip < n; ip++)
                for (long jp = i; jp < n; jp++)
                    if (cab(A[ip + jp * n]) >= xmax) { xmax = cab(A[ip + jp * n]); ipv = ip; jpv = jp; }
            if (i == 0) smin = MAX(eps * xmax, smlnum);
            if (ipv != i) zswapr(n, &A[ipv], n, &A[i], n);
            is(VI(3), i, ipv + 1);
            if (jpv != i) zswapr(n, &A[jpv * n], 1, &A[i * n], 1);
            is(VI(4), i, jpv + 1);
            if (cab(A[i + i * n]) < smin) { r = i + 1; A[i + i * n] = CM(smin, 0); }
            for (long j = i + 1; j < n; j++) A[j + i * n] = cdv(A[j + i * n], A[i + i * n]);
            for (long j = i + 1; j < n; j++) for (long l = i + 1; l < n; l++) A[l + j * n] -= cmul(A[l + i * n], A[i + j * n]);
        }
        if (cab(A[(n - 1) + (n - 1) * n]) < smin) { r = n; A[(n - 1) + (n - 1) * n] = CM(smin, 0); }
        is(VI(3), n - 1, n); is(VI(4), n - 1, n);
    }
    stm(k, a[1], lda, A, n, n);
    is(info, 0, r);
    free(A);
}
/* (n, a, lda, rhs, ipiv, jpiv, scale) */
static void g_gesc2(int k, int w, void **a) {
    long n = NI(0), lda = NI(2);
    if (n <= 0) { srl(k, a[6], 0, 1); return; }
    double smlnum = sfmk(k) / epsk(k);
    cd *A = ldm(k, a[1], lda, n, n), *b = ldv(k, a[3], n);
    if (!A || !b) { free(A); free(b); return; }
    iv ip = VI(4), jp = VI(5);
    for (long i = 0; i < n - 1; i++) { long p = ig(ip, i) - 1; if (p != i && p >= 0 && p < n) { cd t = b[i]; b[i] = b[p]; b[p] = t; } }
    for (long i = 0; i < n - 1; i++) for (long j = i + 1; j < n; j++) b[j] -= cmul(A[j + i * n], b[i]);
    double scale = 1;
    long im = 0;
    double best = -1;
    for (long i = 0; i < n; i++) { double v = KCPLX(k) ? cab1(b[i]) : fabs(CR(b[i])); if (v > best) { best = v; im = i; } }
    if (2 * smlnum * cab(b[im]) > cab(A[(n - 1) + (n - 1) * n])) {
        double t = 0.5 / cab(b[im]);
        for (long i = 0; i < n; i++) b[i] = csc(t, b[i]);
        scale *= t;
    }
    for (long i = n - 1; i >= 0; i--) {
        cd t = cdv(1, A[i + i * n]);
        b[i] = cmul(b[i], t);
        for (long j = i + 1; j < n; j++) b[i] -= cmul(b[j], cmul(A[i + j * n], t));
    }
    for (long i = n - 2; i >= 0; i--) { long p = ig(jp, i) - 1; if (p != i && p >= 0 && p < n) { cd t = b[i]; b[i] = b[p]; b[p] = t; } }
    stv(k, a[3], b, n);
    srl(k, a[6], 0, scale);
    free(A); free(b);
}

/* ================================================================ xLAQP2 */
/* (m, n, offset, a, lda, jpvt, tau, vn1, vn2, work) */
static void g_laqp2(int k, int w, void **a) {
    long m = NI(0), n = NI(1), off = NI(2), lda = NI(4), mn = MIN(m - off, n);
    if (mn <= 0 || n <= 0) return;
    double tol3z = sqrt(epsk(k));
    cd *A = ldm(k, a[3], lda, m, n), *tau = zal(mn);
    double *v1 = ldr(k, a[7], n), *v2 = ldr(k, a[8], n);
    long *jp = ldpiv(VI(5), n);
    if (A && tau && v1 && v2 && jp) {
        for (long i = 0; i < mn; i++) {
            long op = off + i;
            long pvt = i;
            double best = -1;
            for (long j = i; j < n; j++) if (fabs(v1[j]) > best) { best = fabs(v1[j]); pvt = j; }
            if (pvt != i) {
                zswapr(m, &A[pvt * m], 1, &A[i * m], 1);
                long t = jp[pvt]; jp[pvt] = jp[i]; jp[i] = t;
                v1[pvt] = v1[i]; v2[pvt] = v2[i];
            }
            if (op < m - 1) tau[i] = z_larfg(m - op, &A[op + i * m], &A[op + 1 + i * m], 1);
            else tau[i] = z_larfg(1, &A[(m - 1) + i * m], &A[(m - 1) + i * m], 1);
            if (i < n - 1) {
                cd aii = A[op + i * m];
                A[op + i * m] = 1;
                larf_l(m - op, n - i - 1, &A[op + i * m], 1, ccj(tau[i]), &A[op + (i + 1) * m], m);
                A[op + i * m] = aii;
            }
            for (long j = i + 1; j < n; j++) {
                if (v1[j] == 0) continue;
                double t = 1 - (cab(A[op + j * m]) / v1[j]) * (cab(A[op + j * m]) / v1[j]);
                t = MAX(t, 0);
                double t2 = t * (v1[j] / v2[j]) * (v1[j] / v2[j]);
                if (t2 <= tol3z) {
                    if (op < m - 1) { v1[j] = lz_nrm2(m - op - 1, &A[op + 1 + j * m], 1); v2[j] = v1[j]; }
                    else { v1[j] = 0; v2[j] = 0; }
                } else v1[j] *= sqrt(t);
            }
        }
        stm(k, a[3], lda, A, m, n); stv(k, a[6], tau, mn);
        str_(k, a[7], v1, n); str_(k, a[8], v2, n); stpiv(VI(5), jp, n);
    }
    free(A); free(tau); free(v1); free(v2); free(jp);
}

/* ================================================================ xGBBRD */
/* real (vect, m, n, ncc, kl, ku, ab, ldab, d, e, q, ldq, pt, ldpt, c, ldc, work, info); complexo + rwork */
static void g_gbbrd(int k, int w, void **a) {
    INF(KCPLX(k) ? 18 : 17);
    int vt = CH(0), wq_ = vt == 'Q' || vt == 'B', wp = vt == 'P' || vt == 'B';
    long m = NI(1), n = NI(2), ncc = NI(3), kl = NI(4), ku = NI(5), ldab = NI(7), ldq = NI(11), ldpt = NI(13), ldc = NI(15);
    CK(vt != 'N' && !wq_ && !wp, "GBBRD", 1);
    CK(m < 0, "GBBRD", 2); CK(n < 0, "GBBRD", 3); CK(ncc < 0, "GBBRD", 4);
    CK(kl < 0, "GBBRD", 5); CK(ku < 0, "GBBRD", 6); CK(ldab < kl + ku + 1, "GBBRD", 8);
    CK(ldq < 1 || (wq_ && ldq < MAX(1, m)), "GBBRD", 12);
    CK(ldpt < 1 || (wp && ldpt < MAX(1, n)), "GBBRD", 14);
    CK(ldc < 1 || (ncc > 0 && ldc < MAX(1, m)), "GBBRD", 16);
    if (wq_) for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) sel(k, a[10], i + j * ldq, i == j ? 1 : 0);
    if (wp) for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) sel(k, a[12], i + j * ldpt, i == j ? 1 : 0);
    if (m == 0 || n == 0) return;
    long mn = MIN(m, n);
    cd *A = zal(m * n), *tq = zal(mn), *tp = zal(mn);
    double *d = ral(mn), *e = ral(mn);
    if (A && tq && tp && d && e) {
        for (long j = 0; j < n; j++)
            for (long i = MAX(0, j - ku); i <= MIN(m - 1, j + kl); i++) A[i + j * m] = gel(k, a[6], ku + i - j + j * ldab);
        eig_gebd2(m, n, A, m, d, e, tq, tp);
        str_(k, a[8], d, mn); str_(k, a[9], e, mn - 1);
        rseq s;
        if ((wq_ || ncc > 0) && rs_br(&s, 1, m, n, A, m, tq)) {
            if (wq_) { cd *Q = rs_full(&s); if (Q) { stm(k, a[10], ldq, Q, m, m); free(Q); } }
            if (ncc > 0) { cd *C = ldm(k, a[14], ldc, m, ncc); if (C) { rs_apply(&s, 1, 1, m, ncc, C, m); stm(k, a[14], ldc, C, m, ncc); free(C); } }
            rs_free(&s);
        }
        if (wp && rs_br(&s, 0, n, m, A, m, tp)) {
            cd *P = rs_full(&s);
            if (P) { stm(k, a[12], ldpt, P, n, n); free(P); }
            rs_free(&s);
        }
    }
    free(A); free(tq); free(tp); free(d); free(e);
}
