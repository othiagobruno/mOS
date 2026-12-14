/*
 * mOS — LAPACK (accelerate_lapackref.c): fatorações ortogonais (QR, LQ, QL, RQ, QR com pivô), geração e
 * aplicação de Q e mínimos quadrados. Código original do mOS (MIT).
 *
 * Toda matriz ortogonal/unitária guardada como refletores (de QR, LQ, QL, RQ, tridiagonal, Hessenberg,
 * bidiagonal) vira uma "sequência": Q = E(1) E(2) ... E(k), E(j) = I - t(j) v(j) v(j)^H, com v(j) de ordem q
 * já explícito (unidade e zeros no lugar). Uma só rotina aplica op(Q) pela esquerda ou direita.
 */

typedef struct { long q, k; cd *V, *t; } rseq;
static void rs_free(rseq *s) { free(s->V); free(s->t); s->V = s->t = 0; }
static int rs_new(rseq *s, long q, long k) {
    s->q = q; s->k = k; s->V = zal(q * (k > 0 ? k : 1)); s->t = zal(k);
    if (!s->V || !s->t) { rs_free(s); return 0; }
    return 1;
}
/* C (m x n) = op(Q) C (left) ou C op(Q); ct: Q^H */
static void rs_apply(const rseq *s, int left, int ct, long m, long n, cd *C, long ldc) {
    long k = s->k;
    if (left) {
        if (!ct) for (long j = k - 1; j >= 0; j--) larf_l(m, n, &s->V[j * s->q], 1, s->t[j], C, ldc);
        else for (long j = 0; j < k; j++) larf_l(m, n, &s->V[j * s->q], 1, ccj(s->t[j]), C, ldc);
    } else {
        if (!ct) for (long j = 0; j < k; j++) larf_r(m, n, &s->V[j * s->q], 1, s->t[j], C, ldc);
        else for (long j = k - 1; j >= 0; j--) larf_r(m, n, &s->V[j * s->q], 1, ccj(s->t[j]), C, ldc);
    }
}
/* QR: Q = H(1)...H(k), v_i(i) = 1, v_i(i+1:q) = A(off+i+1.., i) */
static int rs_qr(rseq *s, long q, long k, const cd *A, long lda, const cd *tau, long roff, long coff) {
    if (!rs_new(s, q, k)) return 0;
    for (long i = 0; i < k; i++) {
        cd *v = &s->V[i * q];
        v[i] = 1;
        for (long r = i + 1; r < q; r++) v[r] = A[(r + roff) + (i + coff) * lda];
        s->t[i] = tau[i];
    }
    return 1;
}
/* LQ: Q = H(k)^H ... H(1)^H, v_i(i) = 1, v_i(i+1:q) = conj(A(i, i+1..)) */
static int rs_lq(rseq *s, long q, long k, const cd *A, long lda, const cd *tau, long roff, long coff) {
    if (!rs_new(s, q, k)) return 0;
    for (long j = 0; j < k; j++) {
        long i = k - 1 - j;
        cd *v = &s->V[j * q];
        v[i] = 1;
        for (long c = i + 1; c < q; c++) v[c] = ccj(A[(i + roff) + (c + coff) * lda]);
        s->t[j] = ccj(tau[i]);
    }
    return 1;
}
/* QL: Q = H(k)...H(1), v_i(q-k+i) = 1, v_i(0:q-k+i-1) = A(.., ccol + i) */
static int rs_ql(rseq *s, long q, long k, const cd *A, long lda, const cd *tau, long ccol) {
    if (!rs_new(s, q, k)) return 0;
    for (long j = 0; j < k; j++) {
        long i = k - 1 - j, u = q - k + i;
        cd *v = &s->V[j * q];
        v[u] = 1;
        for (long r = 0; r < u; r++) v[r] = A[r + (ccol + i) * lda];
        s->t[j] = tau[i];
    }
    return 1;
}
/* RQ: Q = H(1)^H ... H(k)^H, v_i(q-k+i) = 1, v_i(0:q-k+i-1) = conj(A(rrow + i, ..)) */
static int rs_rq(rseq *s, long q, long k, const cd *A, long lda, const cd *tau, long rrow) {
    if (!rs_new(s, q, k)) return 0;
    for (long i = 0; i < k; i++) {
        long u = q - k + i;
        cd *v = &s->V[i * q];
        v[u] = 1;
        for (long c = 0; c < u; c++) v[c] = ccj(A[(rrow + i) + c * lda]);
        s->t[i] = ccj(tau[i]);
    }
    return 1;
}
/* Q explícita q x q */
static cd *rs_full(const rseq *s) {
    cd *Q = zal(s->q * s->q);
    if (!Q) return 0;
    for (long i = 0; i < s->q; i++) Q[i + i * s->q] = 1;
    rs_apply(s, 1, 0, s->q, s->q, Q, s->q);
    return Q;
}

/* ---------------------------------------------------------------- fatorações sem bloco */
static void ort_geqr2(long m, long n, cd *A, long lda, cd *tau) {
    long k = MIN(m, n);
    for (long i = 0; i < k; i++) {
        tau[i] = z_larfg(m - i, &A[i + i * lda], &A[MIN(i + 1, m - 1) + i * lda], 1);
        if (i < n - 1) {
            cd alpha = A[i + i * lda];
            A[i + i * lda] = 1;
            larf_l(m - i, n - i - 1, &A[i + i * lda], 1, ccj(tau[i]), &A[i + (i + 1) * lda], lda);
            A[i + i * lda] = alpha;
        }
    }
}
static void ort_gelq2(long m, long n, cd *A, long lda, cd *tau) {
    long k = MIN(m, n);
    for (long i = 0; i < k; i++) {
        lz_lacgv(n - i, &A[i + i * lda], lda);
        cd alpha = A[i + i * lda];
        tau[i] = z_larfg(n - i, &alpha, &A[i + MIN(i + 1, n - 1) * lda], lda);
        if (i < m - 1) {
            A[i + i * lda] = 1;
            larf_r(m - i - 1, n - i, &A[i + i * lda], lda, tau[i], &A[i + 1 + i * lda], lda);
        }
        A[i + i * lda] = alpha;
        lz_lacgv(n - i, &A[i + i * lda], lda);
    }
}
static void ort_geql2(long m, long n, cd *A, long lda, cd *tau) {
    long k = MIN(m, n);
    for (long i = k - 1; i >= 0; i--) {
        long r = m - k + i, c = n - k + i;
        cd alpha = A[r + c * lda];
        tau[i] = z_larfg(r + 1, &alpha, &A[c * lda], 1);
        A[r + c * lda] = 1;
        larf_l(r + 1, c, &A[c * lda], 1, ccj(tau[i]), A, lda);
        A[r + c * lda] = alpha;
    }
}
static void ort_gerq2(long m, long n, cd *A, long lda, cd *tau) {
    long k = MIN(m, n);
    for (long i = k - 1; i >= 0; i--) {
        long r = m - k + i, c = n - k + i;
        lz_lacgv(c + 1, &A[r], lda);
        cd alpha = A[r + c * lda];
        tau[i] = z_larfg(c + 1, &alpha, &A[r], lda);
        A[r + c * lda] = 1;
        larf_r(r, c + 1, &A[r], lda, tau[i], A, lda);
        A[r + c * lda] = alpha;
        lz_lacgv(c + 1, &A[r], lda);
    }
}
/* QR com pivô de colunas (xGEQP3/xGEQPF): jpvt de entrada != 0 fixa a coluna na frente; saída 1-based */
static void ort_geqp3(long m, long n, cd *A, long lda, long *jp, cd *tau) {
    long nfix = 0, k = MIN(m, n);
    for (long j = 0; j < n; j++) {
        if (jp[j] != 0) {
            if (j != nfix) { zswapr(m, &A[j * lda], 1, &A[nfix * lda], 1); jp[j] = jp[nfix]; jp[nfix] = j + 1; }
            else jp[j] = j + 1;
            nfix++;
        } else jp[j] = j + 1;
    }
    /* as fixas: QR sem pivô e Q^H no resto */
    long nf = MIN(nfix, k);
    if (nf > 0) {
        ort_geqr2(m, nf, A, lda, tau);
        rseq s;
        if (n > nf && rs_qr(&s, m, nf, A, lda, tau, 0, 0)) { rs_apply(&s, 1, 1, m, n - nf, &A[nf * lda], lda); rs_free(&s); }
    }
    double *vn1 = ral(n), *vn2 = ral(n);
    for (long j = nf; j < n; j++) { vn1[j] = lz_nrm2(m - nf, &A[nf + j * lda], 1); vn2[j] = vn1[j]; }
    double tol3z = sqrt(EPSD);
    for (long i = nf; i < k; i++) {
        long p = i;
        for (long j = i + 1; j < n; j++) if (vn1[j] > vn1[p]) p = j;
        if (p != i) {
            zswapr(m, &A[p * lda], 1, &A[i * lda], 1);
            long t = jp[p]; jp[p] = jp[i]; jp[i] = t;
            vn1[p] = vn1[i]; vn2[p] = vn2[i];
        }
        tau[i] = z_larfg(m - i, &A[i + i * lda], &A[MIN(i + 1, m - 1) + i * lda], 1);
        if (i < n - 1) {
            cd aii = A[i + i * lda];
            A[i + i * lda] = 1;
            larf_l(m - i, n - i - 1, &A[i + i * lda], 1, ccj(tau[i]), &A[i + (i + 1) * lda], lda);
            A[i + i * lda] = aii;
        }
        /* atualiza as normas parciais, recalculando quando a queda é grande (como a referência) */
        for (long j = i + 1; j < n; j++)
            if (vn1[j] != 0) {
                double t = cab(A[i + j * lda]) / vn1[j];
                t = 1 - t * t; if (t < 0) t = 0;
                double t2 = t * (vn1[j] / vn2[j]) * (vn1[j] / vn2[j]);
                if (t2 <= tol3z) {
                    if (i < m - 1) { vn1[j] = lz_nrm2(m - i - 1, &A[i + 1 + j * lda], 1); vn2[j] = vn1[j]; }
                    else { vn1[j] = 0; vn2[j] = 0; }
                } else vn1[j] *= sqrt(t);
            }
    }
    free(vn1); free(vn2);
}

/* ---------------------------------------------------------------- geração e aplicação de Q */
/* tipo: 0 = QR, 1 = LQ, 2 = QL, 3 = RQ; gera a matriz m x n com k refletores no lugar de A */
static void ort_gen(int tipo, long m, long n, long k, cd *A, long lda, const cd *tau) {
    rseq s;
    int ok;
    if (m <= 0 || n <= 0) return;
    switch (tipo) {
    case 0: ok = rs_qr(&s, m, k, A, lda, tau, 0, 0); break;
    case 1: ok = rs_lq(&s, n, k, A, lda, tau, 0, 0); break;
    case 2: ok = rs_ql(&s, m, k, A, lda, tau, n - k); break;
    default: ok = rs_rq(&s, n, k, A, lda, tau, m - k); break;
    }
    if (!ok) return;
    cd *X = zal(m * n);
    if (!X) { rs_free(&s); return; }
    if (tipo == 0) { for (long i = 0; i < MIN(m, n); i++) X[i + i * m] = 1; rs_apply(&s, 1, 0, m, n, X, m); }
    else if (tipo == 1) { for (long i = 0; i < MIN(m, n); i++) X[i + i * m] = 1; rs_apply(&s, 0, 0, m, n, X, m); }
    else if (tipo == 2) { for (long j = 0; j < n; j++) X[(m - n + j) + j * m] = 1; rs_apply(&s, 1, 0, m, n, X, m); }
    else { for (long i = 0; i < m; i++) X[i + (n - m + i) * m] = 1; rs_apply(&s, 0, 0, m, n, X, m); }
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * lda] = X[i + j * m];
    free(X); rs_free(&s);
}
/* aplica op(Q) de uma fatoração (tipo como acima) em C m x n; nq = ordem de Q */
static void ort_mul(int tipo, int left, int ct, long m, long n, long k, const cd *A, long lda, const cd *tau, cd *C, long ldc) {
    long nq = left ? m : n;
    rseq s;
    int ok;
    if (m <= 0 || n <= 0 || k <= 0) return;
    switch (tipo) {
    case 0: ok = rs_qr(&s, nq, k, A, lda, tau, 0, 0); break;
    case 1: ok = rs_lq(&s, nq, k, A, lda, tau, 0, 0); break;
    case 2: ok = rs_ql(&s, nq, k, A, lda, tau, 0); break;
    default: ok = rs_rq(&s, nq, k, A, lda, tau, 0); break;
    }
    if (!ok) return;
    rs_apply(&s, left, ct, m, n, C, ldc);
    rs_free(&s);
}

/* ---------------------------------------------------------------- mínimos quadrados (xGELS) */
static long ort_gels(int ct, long m, long n, long nrhs, cd *A, long lda, cd *B, long ldb) {
    long mn = MIN(m, n);
    if (mn == 0 || nrhs == 0) { for (long j = 0; j < nrhs; j++) for (long i = 0; i < MAX(m, n); i++) B[i + j * ldb] = 0; return 0; }
    cd *tau = zal(mn);
    if (!tau) return 0;
    long info = 0;
    if (m >= n) {
        ort_geqr2(m, n, A, lda, tau);
        for (long i = 0; i < n; i++) if (cz(A[i + i * lda])) { info = i + 1; break; }
        if (!info) {
            if (!ct) {
                ort_mul(0, 1, 1, m, nrhs, n, A, lda, tau, B, ldb);
                ztrsm_l(1, 0, 0, n, nrhs, A, lda, B, ldb);
            } else {
                ztrsm_l(1, 2, 0, n, nrhs, A, lda, B, ldb);
                for (long j = 0; j < nrhs; j++) for (long i = n; i < m; i++) B[i + j * ldb] = 0;
                ort_mul(0, 1, 0, m, nrhs, n, A, lda, tau, B, ldb);
            }
        }
    } else {
        ort_gelq2(m, n, A, lda, tau);
        for (long i = 0; i < m; i++) if (cz(A[i + i * lda])) { info = i + 1; break; }
        if (!info) {
            if (!ct) {
                ztrsm_l(0, 0, 0, m, nrhs, A, lda, B, ldb);
                for (long j = 0; j < nrhs; j++) for (long i = m; i < n; i++) B[i + j * ldb] = 0;
                ort_mul(1, 1, 1, n, nrhs, m, A, lda, tau, B, ldb);
            } else {
                ort_mul(1, 1, 0, n, nrhs, m, A, lda, tau, B, ldb);
                ztrsm_l(0, 2, 0, m, nrhs, A, lda, B, ldb);
            }
        }
    }
    free(tau);
    return info;
}
/* xGELSY: QR com pivô, posto pela razão |R(i,i)| / |R(0,0)| > rcond, e a solução de norma mínima do problema
 * de posto r pela LQ de [R11 R12] (a mesma solução da decomposição ortogonal completa da referência). A sai com
 * o R da QR com pivô (a referência deixa ali o fator RZ). */
static long ort_gelsy(long m, long n, long nrhs, cd *A, long lda, cd *B, long ldb, long *jp, double rcond) {
    long mn = MIN(m, n), ldx = MAX(m, n), r = 0;
    cd *tau = zal(mn), *X = zal(ldx * (nrhs > 0 ? nrhs : 1));
    if (!tau || !X) { free(tau); free(X); return 0; }
    ort_geqp3(m, n, A, lda, jp, tau);
    if (mn > 0 && cab(A[0]) != 0) {
        double a0 = cab(A[0]);
        r = 1;
        while (r < mn && cab(A[r + r * lda]) > rcond * a0) r++;
    }
    /* c = Q^H B */
    ort_mul(0, 1, 1, m, nrhs, mn, A, lda, tau, B, ldb);
    if (r > 0) {
        cd *T = zal(r * n), *tl = zal(r);
        for (long j = 0; j < n; j++) for (long i = 0; i <= MIN(j, r - 1); i++) T[i + j * r] = A[i + j * lda];
        ort_gelq2(r, n, T, r, tl);
        cd *Y = zal(n * (nrhs > 0 ? nrhs : 1));
        for (long c = 0; c < nrhs; c++) for (long i = 0; i < r; i++) Y[i + c * n] = B[i + c * ldb];
        ztrsm_l(0, 0, 0, r, nrhs, T, r, Y, n);
        ort_mul(1, 1, 1, n, nrhs, r, T, r, tl, Y, n);
        /* desfaz a permutação: x(jp(j)) = y(j) */
        for (long c = 0; c < nrhs; c++) for (long j = 0; j < n; j++) X[(jp[j] - 1) + c * ldx] = Y[j + c * n];
        free(T); free(tl); free(Y);
    }
    for (long c = 0; c < nrhs; c++) for (long i = 0; i < ldx; i++) B[i + c * ldb] = i < n ? X[i + c * ldx] : 0;
    free(tau); free(X);
    return r;
}
