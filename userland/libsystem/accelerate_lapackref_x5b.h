/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 5, parte B: simétricas indefinidas.
 *
 * Pivoteamento "rook" (xSYTF2_ROOK, xSYTRF_ROOK, xLASYF_ROOK e as hermitianas), o formato "rk" com D fora da
 * diagonal em E e as trocas aplicadas a todo o fator (xSYTF2_RK, xSYTRF_RK, xLASYF_RK, xSYTRS_3, xSYTRI_3,
 * xSYTRI_3X, xSYCON_3, xSYSV_RK), Bunch-Kaufman em painel (xLASYF, xLAHEF), conversões (xSYCONVF,
 * xSYCONVF_ROOK), Aasen (xSYTRF_AA, xLASYF_AA, xSYTRS_AA, xSYSV_AA) e os _ROOK de solução, inversa e condição.
 *
 * Diferenças assumidas:
 *  - as rotinas em bloco (xSYTRF_ROOK/RK/AA) fatoram a matriz inteira com o laço não blocado: o fator é o mesmo
 *    da referência a menos de arredondamento; os painéis xLASYF* devolvem A e KB como a referência e não
 *    preenchem W (área de trabalho);
 *  - xSYTRI_ROOK/3/3X montam a inversa resolvendo A X = I com o próprio fator;
 *  - xSYCON_ROOK/3 usam o mesmo xLACN2 da referência sobre a solução com o fator (mesma estimativa);
 *  - xSYCONVF com WAY = 'R' a partir do formato de xSYTRF: a referência lê IPIV(I) já convertido (positivo)
 *    como -IPIV(I) e troca linhas fora da matriz; aqui a reversão é a inversa exata da conversão.
 */

/* ---------------------------------------------------------------- motor: BK / rook / rk, sem bloco */
/* troca simétrica das linhas/colunas p < q da submatriz [lo, hi] (triângulo up guardado), com conjugação na
 * hermitiana: equivale às trocas e conjugações da referência */
static void x5_sswap(cd *A, long lda, int up, int herm, long lo, long hi, long p, long q) {
    if (p == q) return;
    if (p > q) { long t = p; p = q; q = t; }
#define S_(i, j) A[(i) + (j) * lda]
    for (long r = lo; r <= hi; r++) {
        if (r == p || r == q) continue;
        /* elementos (r, p) e (r, q) da matriz cheia, guardados conforme up */
        cd *ep, *eq;
        int cp_, cq_;
        if (up) { ep = r < p ? &S_(r, p) : &S_(p, r); cp_ = r > p; eq = r < q ? &S_(r, q) : &S_(q, r); cq_ = r > q; }
        else { ep = r > p ? &S_(r, p) : &S_(p, r); cp_ = r < p; eq = r > q ? &S_(r, q) : &S_(q, r); cq_ = r < q; }
        /* valor cheio (r, x) = guardado ou conjugado */
        cd vp = (herm && cp_) ? ccj(*ep) : *ep, vq = (herm && cq_) ? ccj(*eq) : *eq;
        *ep = (herm && cp_) ? ccj(vq) : vq;
        *eq = (herm && cq_) ? ccj(vp) : vp;
    }
    cd t = S_(p, p); S_(p, p) = S_(q, q); S_(q, q) = t;
    if (herm) { cd *e = up ? &S_(p, q) : &S_(q, p); *e = ccj(*e); }
#undef S_
}
/* troca simples das linhas p e q nas colunas [c0, c1) */
static void x5_rswap(cd *A, long lda, long p, long q, long c0, long c1) {
    if (p == q) return;
    for (long j = c0; j < c1; j++) { cd t = A[p + j * lda]; A[p + j * lda] = A[q + j * lda]; A[q + j * lda] = t; }
}
/* modo: 0 BK, 1 rook. rk: formato rk (E e trocas no fator inteiro). nbp > 0: painel (para em KB). Índices 0.
 * piv no formato da referência (base 1). Devolve info; *kb recebe as colunas fatoradas. */
static long x5_sytf(int modo, int rk, int up, int herm, long n, cd *A, long lda, long *piv, cd *E, long nbp, long *kbo, double sfmin) {
    const double alpha = (1 + sqrt(17.0)) / 8;
    long info = 0;
#define X(i, j) A[(long)(i) + (long)(j) * lda]
#define DG(v) (herm ? fabs(CR(v)) : cab1(v))
#define CJ(v) (herm ? ccj(v) : (v))
    if (herm) for (long i = 0; i < n; i++) X(i, i) = CR(X(i, i));
    if (E && n > 0) E[up ? 0 : n - 1] = 0;
    if (up) {
        long k = n - 1;
        while (k >= 0) {
            if (nbp > 0 && nbp < n && k + 1 <= n - nbp + 1) break;
            long kstep = 1, kp, p = k, imax = 0, jmax = 0;
            double absakk = DG(X(k, k)), colmax = 0, rowmax;
            if (k > 0) { imax = ziamax(k, &X(0, k), 1); colmax = cab1(X(imax, k)); }
            int zero = MAX(absakk, colmax) == 0 || (modo == 0 && absakk != absakk);
            if (zero) {
                if (!info) info = k + 1;
                kp = k;
                if (E && k > 0) E[k] = 0;
            } else {
                if (modo == 0) {
                    if (absakk >= alpha * colmax) kp = k;
                    else {
                        jmax = imax + 1 + ziamax(k - imax, &X(imax, imax + 1), lda);
                        rowmax = cab1(X(imax, jmax));
                        if (imax > 0) { jmax = ziamax(imax, &X(0, imax), 1); rowmax = MAX(rowmax, cab1(X(jmax, imax))); }
                        if (absakk >= alpha * colmax * (colmax / rowmax)) kp = k;
                        else if (DG(X(imax, imax)) >= alpha * rowmax) kp = imax;
                        else { kp = imax; kstep = 2; }
                    }
                } else {
                    if (!(absakk < alpha * colmax)) kp = k;
                    else for (;;) {
                        if (imax != k) { jmax = imax + 1 + ziamax(k - imax, &X(imax, imax + 1), lda); rowmax = cab1(X(imax, jmax)); }
                        else rowmax = 0;
                        if (imax > 0) {
                            long it = ziamax(imax, &X(0, imax), 1);
                            double dt = cab1(X(it, imax));
                            if (dt > rowmax) { rowmax = dt; jmax = it; }
                        }
                        if (!(DG(X(imax, imax)) < alpha * rowmax)) { kp = imax; break; }
                        if (p == jmax || rowmax <= colmax) { kp = imax; kstep = 2; break; }
                        p = imax; colmax = rowmax; imax = jmax;
                    }
                }
                if (kstep == 2 && p != k) {
                    x5_sswap(A, lda, 1, herm, 0, k, p, k);
                    if (rk && k < n - 1) x5_rswap(A, lda, k, p, k + 1, n);
                }
                long kk = k - kstep + 1;
                if (kp != kk) {
                    /* a referência troca (kk, kp) só na submatriz 1:k; com 2 x 2, A(k-1, k) <-> A(kp, k) */
                    x5_sswap(A, lda, 1, herm, 0, k, kp, kk);
                    if (rk && k < n - 1) x5_rswap(A, lda, kk, kp, k + 1, n);
                }
                if (kstep == 1) {
                    if (k > 0) {
                        double ad = herm ? fabs(CR(X(k, k))) : cab1(X(k, k));
                        int dv = modo == 1 && !(ad >= sfmin);
                        cd d11 = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                        if (dv) {
                            d11 = herm ? CM(CR(X(k, k)), 0) : X(k, k);
                            for (long i = 0; i < k; i++) X(i, k) = herm ? csc(1 / CR(d11), X(i, k)) : cdv(X(i, k), d11);
                        }
                        for (long j = 0; j < k; j++) {
                            cd t = cmul(d11, CJ(X(j, k)));
                            for (long i = 0; i <= j; i++) X(i, j) -= cmul(X(i, k), t);
                            if (herm) X(j, j) = CR(X(j, j));
                        }
                        if (!dv) for (long i = 0; i < k; i++) X(i, k) = cmul(d11, X(i, k));
                    }
                    if (E) E[k] = 0;
                } else {
                    if (k > 1) {
                        if (herm) {
                            double d = la_lapy2(CR(X(k - 1, k)), CI(X(k - 1, k)));
                            if (modo == 0) {
                                double d22 = CR(X(k - 1, k - 1)) / d, d11 = CR(X(k, k)) / d, tt = 1 / (d11 * d22 - 1);
                                cd d12 = csc(1 / d, X(k - 1, k));
                                double dd = tt / d;
                                for (long j = k - 2; j >= 0; j--) {
                                    cd wkm1 = csc(dd, csc(d11, X(j, k - 1)) - cmul(ccj(d12), X(j, k)));
                                    cd wk = csc(dd, csc(d22, X(j, k)) - cmul(d12, X(j, k - 1)));
                                    for (long i = j; i >= 0; i--) X(i, j) -= cmul(X(i, k), ccj(wk)) + cmul(X(i, k - 1), ccj(wkm1));
                                    X(j, k) = wk; X(j, k - 1) = wkm1; X(j, j) = CR(X(j, j));
                                }
                            } else {
                                double d11 = CR(csc(1 / d, X(k, k))), d22 = CR(csc(1 / d, X(k - 1, k - 1)));
                                cd d12 = csc(1 / d, X(k - 1, k));
                                double tt = 1 / (d11 * d22 - 1);
                                for (long j = k - 2; j >= 0; j--) {
                                    cd wkm1 = csc(tt, csc(d11, X(j, k - 1)) - cmul(ccj(d12), X(j, k)));
                                    cd wk = csc(tt, csc(d22, X(j, k)) - cmul(d12, X(j, k - 1)));
                                    for (long i = j; i >= 0; i--)
                                        X(i, j) -= cmul(csc(1 / d, X(i, k)), ccj(wk)) + cmul(csc(1 / d, X(i, k - 1)), ccj(wkm1));
                                    X(j, k) = csc(1 / d, wk); X(j, k - 1) = csc(1 / d, wkm1); X(j, j) = CR(X(j, j));
                                }
                            }
                        } else if (modo == 0) {
                            cd d12 = X(k - 1, k), d22 = cdv(X(k - 1, k - 1), d12), d11 = cdv(X(k, k), d12);
                            cd t = cdv(1, cmul(d11, d22) - 1);
                            d12 = cdv(t, d12);
                            for (long j = k - 2; j >= 0; j--) {
                                cd wkm1 = cmul(d12, cmul(d11, X(j, k - 1)) - X(j, k));
                                cd wk = cmul(d12, cmul(d22, X(j, k)) - X(j, k - 1));
                                for (long i = j; i >= 0; i--) X(i, j) -= cmul(X(i, k), wk) + cmul(X(i, k - 1), wkm1);
                                X(j, k) = wk; X(j, k - 1) = wkm1;
                            }
                        } else {
                            cd d12 = X(k - 1, k), d22 = cdv(X(k - 1, k - 1), d12), d11 = cdv(X(k, k), d12);
                            cd t = cdv(1, cmul(d11, d22) - 1);
                            for (long j = k - 2; j >= 0; j--) {
                                cd wkm1 = cmul(t, cmul(d11, X(j, k - 1)) - X(j, k));
                                cd wk = cmul(t, cmul(d22, X(j, k)) - X(j, k - 1));
                                for (long i = j; i >= 0; i--) X(i, j) -= cmul(cdv(X(i, k), d12), wk) + cmul(cdv(X(i, k - 1), d12), wkm1);
                                X(j, k) = cdv(wk, d12); X(j, k - 1) = cdv(wkm1, d12);
                            }
                        }
                    }
                    if (E) { E[k] = X(k - 1, k); E[k - 1] = 0; X(k - 1, k) = 0; }
                }
            }
            if (kstep == 1) piv[k] = kp + 1;
            else if (modo == 0) { piv[k] = -(kp + 1); piv[k - 1] = -(kp + 1); }
            else { piv[k] = -(p + 1); piv[k - 1] = -(kp + 1); }
            k -= kstep;
        }
        if (kbo) *kbo = n - 1 - k;
    } else {
        long k = 0;
        while (k < n) {
            if (nbp > 0 && nbp < n && k + 1 >= nbp) break;
            long kstep = 1, kp, p = k, imax = 0, jmax = 0;
            double absakk = DG(X(k, k)), colmax = 0, rowmax;
            if (k < n - 1) { imax = k + 1 + ziamax(n - k - 1, &X(k + 1, k), 1); colmax = cab1(X(imax, k)); }
            int zero = MAX(absakk, colmax) == 0 || (modo == 0 && absakk != absakk);
            if (zero) {
                if (!info) info = k + 1;
                kp = k;
                if (E && k < n - 1) E[k] = 0;
            } else {
                if (modo == 0) {
                    if (absakk >= alpha * colmax) kp = k;
                    else {
                        jmax = k + ziamax(imax - k, &X(imax, k), lda);
                        rowmax = cab1(X(imax, jmax));
                        if (imax < n - 1) { jmax = imax + 1 + ziamax(n - imax - 1, &X(imax + 1, imax), 1); rowmax = MAX(rowmax, cab1(X(jmax, imax))); }
                        if (absakk >= alpha * colmax * (colmax / rowmax)) kp = k;
                        else if (DG(X(imax, imax)) >= alpha * rowmax) kp = imax;
                        else { kp = imax; kstep = 2; }
                    }
                } else {
                    if (!(absakk < alpha * colmax)) kp = k;
                    else for (;;) {
                        if (imax != k) { jmax = k + ziamax(imax - k, &X(imax, k), lda); rowmax = cab1(X(imax, jmax)); }
                        else rowmax = 0;
                        if (imax < n - 1) {
                            long it = imax + 1 + ziamax(n - imax - 1, &X(imax + 1, imax), 1);
                            double dt = cab1(X(it, imax));
                            if (dt > rowmax) { rowmax = dt; jmax = it; }
                        }
                        if (!(DG(X(imax, imax)) < alpha * rowmax)) { kp = imax; break; }
                        if (p == jmax || rowmax <= colmax) { kp = imax; kstep = 2; break; }
                        p = imax; colmax = rowmax; imax = jmax;
                    }
                }
                if (kstep == 2 && p != k) {
                    x5_sswap(A, lda, 0, herm, k, n - 1, k, p);
                    if (rk && k > 0) x5_rswap(A, lda, k, p, 0, k);
                }
                long kk = k + kstep - 1;
                if (kp != kk) {
                    x5_sswap(A, lda, 0, herm, k, n - 1, kk, kp);
                    if (rk && k > 0) x5_rswap(A, lda, kk, kp, 0, k);
                }
                if (kstep == 1) {
                    if (k < n - 1) {
                        double ad = herm ? fabs(CR(X(k, k))) : cab1(X(k, k));
                        int dv = modo == 1 && !(ad >= sfmin);
                        cd d11 = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                        if (dv) {
                            d11 = herm ? CM(CR(X(k, k)), 0) : X(k, k);
                            for (long i = k + 1; i < n; i++) X(i, k) = herm ? csc(1 / CR(d11), X(i, k)) : cdv(X(i, k), d11);
                        }
                        for (long j = k + 1; j < n; j++) {
                            cd t = cmul(d11, CJ(X(j, k)));
                            for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), t);
                            if (herm) X(j, j) = CR(X(j, j));
                        }
                        if (!dv) for (long i = k + 1; i < n; i++) X(i, k) = cmul(d11, X(i, k));
                    }
                    if (E) E[k] = 0;
                } else {
                    if (k < n - 2) {
                        if (herm) {
                            double d = la_lapy2(CR(X(k + 1, k)), CI(X(k + 1, k)));
                            double d11 = CR(X(k + 1, k + 1)) / d, d22 = CR(X(k, k)) / d, tt = 1 / (d11 * d22 - 1);
                            cd d21 = csc(1 / d, X(k + 1, k));
                            if (modo == 0) {
                                double dd = tt / d;
                                for (long j = k + 2; j < n; j++) {
                                    cd wk = csc(dd, csc(d11, X(j, k)) - cmul(d21, X(j, k + 1)));
                                    cd wkp1 = csc(dd, csc(d22, X(j, k + 1)) - cmul(ccj(d21), X(j, k)));
                                    for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), ccj(wk)) + cmul(X(i, k + 1), ccj(wkp1));
                                    X(j, k) = wk; X(j, k + 1) = wkp1; X(j, j) = CR(X(j, j));
                                }
                            } else {
                                for (long j = k + 2; j < n; j++) {
                                    cd wk = csc(tt, csc(d11, X(j, k)) - cmul(d21, X(j, k + 1)));
                                    cd wkp1 = csc(tt, csc(d22, X(j, k + 1)) - cmul(ccj(d21), X(j, k)));
                                    for (long i = j; i < n; i++)
                                        X(i, j) -= cmul(csc(1 / d, X(i, k)), ccj(wk)) + cmul(csc(1 / d, X(i, k + 1)), ccj(wkp1));
                                    X(j, k) = csc(1 / d, wk); X(j, k + 1) = csc(1 / d, wkp1); X(j, j) = CR(X(j, j));
                                }
                            }
                        } else if (modo == 0) {
                            cd d21 = X(k + 1, k), d11 = cdv(X(k + 1, k + 1), d21), d22 = cdv(X(k, k), d21);
                            cd t = cdv(1, cmul(d11, d22) - 1);
                            d21 = cdv(t, d21);
                            for (long j = k + 2; j < n; j++) {
                                cd wk = cmul(d21, cmul(d11, X(j, k)) - X(j, k + 1));
                                cd wkp1 = cmul(d21, cmul(d22, X(j, k + 1)) - X(j, k));
                                for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), wk) + cmul(X(i, k + 1), wkp1);
                                X(j, k) = wk; X(j, k + 1) = wkp1;
                            }
                        } else {
                            cd d21 = X(k + 1, k), d11 = cdv(X(k + 1, k + 1), d21), d22 = cdv(X(k, k), d21);
                            cd t = cdv(1, cmul(d11, d22) - 1);
                            for (long j = k + 2; j < n; j++) {
                                cd wk = cmul(t, cmul(d11, X(j, k)) - X(j, k + 1));
                                cd wkp1 = cmul(t, cmul(d22, X(j, k + 1)) - X(j, k));
                                for (long i = j; i < n; i++) X(i, j) -= cmul(cdv(X(i, k), d21), wk) + cmul(cdv(X(i, k + 1), d21), wkp1);
                                X(j, k) = cdv(wk, d21); X(j, k + 1) = cdv(wkp1, d21);
                            }
                        }
                    }
                    if (E) { E[k] = X(k + 1, k); E[k + 1] = 0; X(k + 1, k) = 0; }
                }
            }
            if (kstep == 1) piv[k] = kp + 1;
            else if (modo == 0) { piv[k] = -(kp + 1); piv[k + 1] = -(kp + 1); }
            else { piv[k] = -(p + 1); piv[k + 1] = -(kp + 1); }
            k += kstep;
        }
        if (kbo) *kbo = k;
    }
#undef X
#undef DG
#undef CJ
    return info;
}

/* ---------------------------------------------------------------- soluções */
static long x5_iabs(long v) { return v < 0 ? -v : v; }
/* bloco 2 x 2 [d1 u; l d2] x = b (fórmula da referência, escalada pelos fora da diagonal) */
static void x5_d2(cd d1, cd d2, cd u, cd l, cd *b1, cd *b2) {
    cd akm1 = cdv(d1, u), ak = cdv(d2, l), den = cmul(akm1, ak) - 1, bkm1 = cdv(*b1, u), bk = cdv(*b2, l);
    *b1 = cdv(cmul(ak, bkm1) - bk, den);
    *b2 = cdv(cmul(akm1, bk) - bkm1, den);
}
/* forma de produto (BK: rook = 0; rook: rook = 1): resolve A X = B */
static void x5_sytrs_pf(int up, int herm, int rook, long n, long nr, const cd *A, long lda, const long *piv, cd *B, long ldb) {
#define X(i, j) A[(long)(i) + (long)(j) * lda]
#define CJ(v) (herm ? ccj(v) : (v))
    if (up) {
        long k = n - 1;
        while (k >= 0) {
            if (piv[k] > 0) {
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                for (long j = 0; j < nr; j++) for (long i = 0; i < k; i++) B[i + j * ldb] -= cmul(X(i, k), B[k + j * ldb]);
                for (long j = 0; j < nr; j++) B[k + j * ldb] = herm ? csc(1 / CR(X(k, k)), B[k + j * ldb]) : cdv(B[k + j * ldb], X(k, k));
                k--;
            } else {
                long kp = -piv[k] - 1;
                if (rook) { if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); kp = -piv[k - 1] - 1; }
                if (kp != k - 1) zswapr(nr, &B[k - 1], ldb, &B[kp], ldb);
                for (long j = 0; j < nr; j++)
                    for (long i = 0; i < k - 1; i++) B[i + j * ldb] -= cmul(X(i, k), B[k + j * ldb]) + cmul(X(i, k - 1), B[k - 1 + j * ldb]);
                for (long j = 0; j < nr; j++) x5_d2(X(k - 1, k - 1), X(k, k), X(k - 1, k), CJ(X(k - 1, k)), &B[k - 1 + j * ldb], &B[k + j * ldb]);
                k -= 2;
            }
        }
        k = 0;
        while (k < n) {
            if (piv[k] > 0) {
                for (long j = 0; j < nr; j++) { cd s = 0; for (long i = 0; i < k; i++) s += cmul(CJ(X(i, k)), B[i + j * ldb]); B[k + j * ldb] -= s; }
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                k++;
            } else {
                for (long j = 0; j < nr; j++) {
                    cd s0 = 0, s1 = 0;
                    for (long i = 0; i < k; i++) { s0 += cmul(CJ(X(i, k)), B[i + j * ldb]); s1 += cmul(CJ(X(i, k + 1)), B[i + j * ldb]); }
                    B[k + j * ldb] -= s0; B[k + 1 + j * ldb] -= s1;
                }
                long kp = -piv[k] - 1;
                if (rook) { if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); kp = -piv[k + 1] - 1; if (kp != k + 1) zswapr(nr, &B[k + 1], ldb, &B[kp], ldb); }
                else if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                k += 2;
            }
        }
    } else {
        long k = 0;
        while (k < n) {
            if (piv[k] > 0) {
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                for (long j = 0; j < nr; j++) for (long i = k + 1; i < n; i++) B[i + j * ldb] -= cmul(X(i, k), B[k + j * ldb]);
                for (long j = 0; j < nr; j++) B[k + j * ldb] = herm ? csc(1 / CR(X(k, k)), B[k + j * ldb]) : cdv(B[k + j * ldb], X(k, k));
                k++;
            } else {
                long kp = -piv[k] - 1;
                if (rook) { if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); kp = -piv[k + 1] - 1; }
                if (kp != k + 1) zswapr(nr, &B[k + 1], ldb, &B[kp], ldb);
                for (long j = 0; j < nr; j++)
                    for (long i = k + 2; i < n; i++) B[i + j * ldb] -= cmul(X(i, k), B[k + j * ldb]) + cmul(X(i, k + 1), B[k + 1 + j * ldb]);
                for (long j = 0; j < nr; j++) x5_d2(X(k, k), X(k + 1, k + 1), CJ(X(k + 1, k)), X(k + 1, k), &B[k + j * ldb], &B[k + 1 + j * ldb]);
                k += 2;
            }
        }
        k = n - 1;
        while (k >= 0) {
            if (piv[k] > 0) {
                for (long j = 0; j < nr; j++) { cd s = 0; for (long i = k + 1; i < n; i++) s += cmul(CJ(X(i, k)), B[i + j * ldb]); B[k + j * ldb] -= s; }
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                k--;
            } else {
                for (long j = 0; j < nr; j++) {
                    cd s0 = 0, s1 = 0;
                    for (long i = k + 1; i < n; i++) { s0 += cmul(CJ(X(i, k)), B[i + j * ldb]); s1 += cmul(CJ(X(i, k - 1)), B[i + j * ldb]); }
                    B[k + j * ldb] -= s0; B[k - 1 + j * ldb] -= s1;
                }
                long kp = -piv[k] - 1;
                if (rook) { if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); kp = -piv[k - 1] - 1; if (kp != k - 1) zswapr(nr, &B[k - 1], ldb, &B[kp], ldb); }
                else if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb);
                k -= 2;
            }
        }
    }
#undef X
#undef CJ
}
/* formato rk: A = P U D U^T P^T (ou L), D fora da diagonal em E */
static void x5_sytrs3(int up, int herm, long n, long nr, const cd *A, long lda, const cd *E, const long *piv, cd *B, long ldb) {
    int md = herm ? 2 : 1;
    if (up) for (long k = n - 1; k >= 0; k--) { long kp = x5_iabs(piv[k]) - 1; if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); }
    else for (long k = 0; k < n; k++) { long kp = x5_iabs(piv[k]) - 1; if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); }
    ztrsm_l(up, 0, 1, n, nr, A, lda, B, ldb);
    if (up) {
        long i = n - 1;
        while (i >= 0) {
            if (piv[i] > 0) { for (long j = 0; j < nr; j++) B[i + j * ldb] = herm ? csc(1 / CR(A[i + i * lda]), B[i + j * ldb]) : cdv(B[i + j * ldb], A[i + i * lda]); }
            else if (i > 0) {
                cd e = E[i];
                for (long j = 0; j < nr; j++) x5_d2(A[i - 1 + (i - 1) * lda], A[i + i * lda], e, herm ? ccj(e) : e, &B[i - 1 + j * ldb], &B[i + j * ldb]);
                i--;
            }
            i--;
        }
    } else {
        long i = 0;
        while (i < n) {
            if (piv[i] > 0) { for (long j = 0; j < nr; j++) B[i + j * ldb] = herm ? csc(1 / CR(A[i + i * lda]), B[i + j * ldb]) : cdv(B[i + j * ldb], A[i + i * lda]); }
            else if (i < n - 1) {
                cd e = E[i];
                for (long j = 0; j < nr; j++) x5_d2(A[i + i * lda], A[i + 1 + (i + 1) * lda], herm ? ccj(e) : e, e, &B[i + j * ldb], &B[i + 1 + j * ldb]);
                i++;
            }
            i++;
        }
    }
    ztrsm_l(up, md, 1, n, nr, A, lda, B, ldb);
    if (up) for (long k = 0; k < n; k++) { long kp = x5_iabs(piv[k]) - 1; if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); }
    else for (long k = n - 1; k >= 0; k--) { long kp = x5_iabs(piv[k]) - 1; if (kp != k) zswapr(nr, &B[k], ldb, &B[kp], ldb); }
}

/* ---------------------------------------------------------------- entradas: fatoração */
static double x5_sfmin(int k) { return sfmk(k); }
/* (uplo, n, a, lda, [e,] ipiv, [work, lwork,] info) */
static void x5_trf(int k, int w, void **a, int herm, int modo, int rk, int lwi, const char *nm) {
    int ie = rk ? 4 : -1, ip = rk ? 5 : 4, iw = ip + 1, ii = lwi ? ip + 3 : ip + 1;
    INF(ii);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    if (lwi) { long lw = NI(iw + 1); CK(lw < 1 && lw != -1, nm, iw + 2); if (la_qry(k, a[iw], lw, (double)n * 64)) return; }
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *E = rk ? zal(n) : 0;
    long *p = lal(n);
    if (A && p && (!rk || E)) {
        is(info, 0, x5_sytf(modo, rk, u == 'U', herm, n, A, n, p, E, 0, 0, x5_sfmin(k)));
        st_tri(k, a[2], lda, A, n, u == 'U');
        stpiv(VI(ip), p, n);
        if (rk) stv(k, a[ie], E, n);
    }
    free(A); free(p); free(E);
}
static void g_sytf2_rook(int k, int w, void **a) { x5_trf(k, w, a, 0, 1, 0, 0, "SYTF2_ROOK"); }
static void g_sytrf_rook(int k, int w, void **a) { x5_trf(k, w, a, 0, 1, 0, 1, "SYTRF_ROOK"); }
static void g_hetf2_rook(int k, int w, void **a) { x5_trf(k, w, a, 1, 1, 0, 0, "HETF2_ROOK"); }
static void g_hetrf_rook(int k, int w, void **a) { x5_trf(k, w, a, 1, 1, 0, 1, "HETRF_ROOK"); }
static void g_sytf2_rk(int k, int w, void **a) { x5_trf(k, w, a, 0, 1, 1, 0, "SYTF2_RK"); }
static void g_sytrf_rk(int k, int w, void **a) { x5_trf(k, w, a, 0, 1, 1, 1, "SYTRF_RK"); }
static void g_hetf2_rk(int k, int w, void **a) { x5_trf(k, w, a, 1, 1, 1, 0, "HETF2_RK"); }
static void g_hetrf_rk(int k, int w, void **a) { x5_trf(k, w, a, 1, 1, 1, 1, "HETRF_RK"); }
/* painéis: (uplo, n, nb, kb, a, lda, [e,] ipiv, w, ldw, info) */
static void x5_lasyf(int k, int w, void **a, int herm, int modo, int rk) {
    int ip = rk ? 7 : 6;
    INF(ip + 3);
    int u = CH(0);
    long n = NI(1), nb = NI(2), lda = NI(5), kb = 0;
    if (n <= 0) { is(VI(3), 0, 0); return; }
    cd *A = ldm(k, a[4], lda, n, n), *E = rk ? ldv(k, a[6], n) : 0;
    long *p = ldpiv(VI(ip), n);
    if (A && p && (!rk || E)) {
        is(info, 0, x5_sytf(modo, rk, u == 'U', herm, n, A, n, p, E, nb, &kb, x5_sfmin(k)));
        st_tri(k, a[4], lda, A, n, u == 'U');
        stpiv(VI(ip), p, n);
        if (rk) stv(k, a[6], E, n);
        is(VI(3), 0, kb);
    }
    free(A); free(p); free(E);
}
static void g_lasyf(int k, int w, void **a) { x5_lasyf(k, w, a, 0, 0, 0); }
static void g_lahef(int k, int w, void **a) { x5_lasyf(k, w, a, 1, 0, 0); }
static void g_lasyf_rook(int k, int w, void **a) { x5_lasyf(k, w, a, 0, 1, 0); }
static void g_lahef_rook(int k, int w, void **a) { x5_lasyf(k, w, a, 1, 1, 0); }
static void g_lasyf_rk(int k, int w, void **a) { x5_lasyf(k, w, a, 0, 1, 1); }
static void g_lahef_rk(int k, int w, void **a) { x5_lasyf(k, w, a, 1, 1, 1); }

/* ---------------------------------------------------------------- entradas: soluções */
/* rook: (uplo, n, nrhs, a, lda, ipiv, b, ldb, info) */
static void x5_trs_rook(int k, int w, void **a, int herm, const char *nm) {
    INF(8);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 8);
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = ldpiv(VI(5), n);
    if (A && B && p) { x5_sytrs_pf(u == 'U', herm, 1, n, nr, A, n, p, B, n); stm(k, a[6], ldb, B, n, nr); }
    free(A); free(B); free(p);
}
static void g_sytrs_rook(int k, int w, void **a) { x5_trs_rook(k, w, a, 0, "SYTRS_ROOK"); }
static void g_hetrs_rook(int k, int w, void **a) { x5_trs_rook(k, w, a, 1, "HETRS_ROOK"); }
/* rk: (uplo, n, nrhs, a, lda, e, ipiv, b, ldb, info) */
static void x5_trs3(int k, int w, void **a, int herm, const char *nm) {
    INF(9);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(8);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5); CK(ldb < MAX(1, n), nm, 9);
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *E = ldv(k, a[5], n), *B = ldm(k, a[7], ldb, n, nr);
    long *p = ldpiv(VI(6), n);
    if (A && E && B && p) { x5_sytrs3(u == 'U', herm, n, nr, A, n, E, p, B, n); stm(k, a[7], ldb, B, n, nr); }
    free(A); free(E); free(B); free(p);
}
static void g_sytrs_3(int k, int w, void **a) { x5_trs3(k, w, a, 0, "SYTRS_3"); }
static void g_hetrs_3(int k, int w, void **a) { x5_trs3(k, w, a, 1, "HETRS_3"); }

/* ---------------------------------------------------------------- inversas e condição pelo fator */
typedef struct { int up, herm, fmt; long n; const cd *A; const cd *E; const long *pv; } x5_fz;
static void x5_fz_solve(const x5_fz *f, cd *B, long nr) {
    if (f->fmt == 1) x5_sytrs3(f->up, f->herm, f->n, nr, f->A, f->n, f->E, f->pv, B, f->n);
    else x5_sytrs_pf(f->up, f->herm, f->fmt == 2, f->n, nr, f->A, f->n, f->pv, B, f->n);
}
static void x5_fz_op(void *c, int kase, cd *x) { (void)kase; x5_fz_solve(c, x, 1); }
/* D singular? (bloco 1 x 1 com zero na diagonal): devolve o índice base 1 ou 0 */
static long x5_dsing(int up, long n, const cd *A, const long *pv) {
    if (up) { for (long i = n - 1; i >= 0; i--) if (pv[i] > 0 && cz(A[i + i * n])) return i + 1; }
    else for (long i = 0; i < n; i++) if (pv[i] > 0 && cz(A[i + i * n])) return i + 1;
    return 0;
}
/* fmt: 1 = rk (E em a[4]), 2 = rook. (uplo, n, a, lda, [e,] ipiv, work, [lwork|nb,] info) */
static void x5_tri(int k, int w, void **a, int herm, int fmt, int extra, const char *nm) {
    int ie = 4, ip = fmt == 1 ? 5 : 4, ii = ip + 1 + (extra ? 2 : 1);
    INF(ii);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    if (extra == 1) {                                   /* xSYTRI_3: lwork */
        long lw = NI(ip + 2), nb = 1;   /* ILAENV não conhece xSYTRI_3: NB = 1 */
        double lwk = n == 0 ? 1 : (double)(n + nb + 1) * (nb + 3);
        CK(lw < lwk && lw != -1, nm, 8);
        if (lw == -1) { wq(k, a[ip + 1], lwk); return; }
    }
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *E = fmt == 1 ? ldv(k, a[ie], n) : 0, *X = zal(n * n);
    long *p = ldpiv(VI(ip), n);
    if (A && p && X && (fmt != 1 || E)) {
        long s = x5_dsing(u == 'U', n, A, p);
        if (s) is(info, 0, s);
        else {
            for (long i = 0; i < n; i++) X[i + i * n] = 1;
            x5_fz f = {u == 'U', herm, fmt, n, A, E, p};
            x5_fz_solve(&f, X, n);
            if (herm) for (long i = 0; i < n; i++) X[i + i * n] = CR(X[i + i * n]);
            st_tri(k, a[2], lda, X, n, u == 'U');
        }
    }
    free(A); free(E); free(X); free(p);
}
static void g_sytri_rook(int k, int w, void **a) { x5_tri(k, w, a, 0, 2, 0, "SYTRI_ROOK"); }
static void g_hetri_rook(int k, int w, void **a) { x5_tri(k, w, a, 1, 2, 0, "HETRI_ROOK"); }
static void g_sytri_3(int k, int w, void **a) { x5_tri(k, w, a, 0, 1, 1, "SYTRI_3"); }
static void g_hetri_3(int k, int w, void **a) { x5_tri(k, w, a, 1, 1, 1, "HETRI_3"); }
static void g_sytri_3x(int k, int w, void **a) { x5_tri(k, w, a, 0, 1, 2, "SYTRI_3X"); }
static void g_hetri_3x(int k, int w, void **a) { x5_tri(k, w, a, 1, 1, 2, "HETRI_3X"); }
/* condição: rook (uplo, n, a, lda, ipiv, anorm, rcond, work, [iwork,] info); rk com e depois de lda */
static void x5_con(int k, int w, void **a, int herm, int fmt, const char *nm) {
    int ie = 4, ip = fmt == 1 ? 5 : 4, ian = ip + 1, irc = ip + 2;
    int ii = ip + 3 + ((KCPLX(k)) ? 1 : 2);
    INF(ii);
    int u = CH(0);
    long n = NI(1), lda = NI(3);
    double anorm = grl(k, a[ian], 0);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4); CK(anorm < 0, nm, ian + 1);
    srl(k, a[irc], 0, 0);
    if (n == 0) { srl(k, a[irc], 0, 1); return; }
    if (anorm <= 0) return;
    cd *A = ldm(k, a[2], lda, n, n), *E = fmt == 1 ? ldv(k, a[ie], n) : 0;
    long *p = ldpiv(VI(ip), n);
    if (A && p && (fmt != 1 || E) && !x5_dsing(u == 'U', n, A, p)) {
        x5_fz f = {u == 'U', herm, fmt, n, A, E, p};
        double est = est_norm1(KCPLX(k), n, x5_fz_op, &f);
        if (est != 0) srl(k, a[irc], 0, (1 / est) / anorm);
    }
    free(A); free(E); free(p);
}
static void g_sycon_rook(int k, int w, void **a) { x5_con(k, w, a, 0, 2, "SYCON_ROOK"); }
static void g_hecon_rook(int k, int w, void **a) { x5_con(k, w, a, 1, 2, "HECON_ROOK"); }
static void g_sycon_3(int k, int w, void **a) { x5_con(k, w, a, 0, 1, "SYCON_3"); }
static void g_hecon_3(int k, int w, void **a) { x5_con(k, w, a, 1, 1, "HECON_3"); }

/* ---------------------------------------------------------------- drivers xSYSV_ROOK / xSYSV_RK */
/* rook: (uplo, n, nrhs, a, lda, ipiv, b, ldb, work, lwork, info); rk: (..., lda, e, ipiv, b, ldb, work, lwork, info) */
static void x5_sv(int k, int w, void **a, int herm, int rk, const char *nm) {
    int o = rk ? 1 : 0;
    INF(10 + o);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7 + o), lw = NI(9 + o);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    CK(ldb < MAX(1, n), nm, 8 + o); CK(lw < 1 && lw != -1, nm, 10 + o);
    if (la_qry(k, a[8 + o], lw, n == 0 ? 1 : (double)n * 64)) return;
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *E = rk ? zal(n) : 0, *B = ldm(k, a[6 + o], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p && (!rk || E)) {
        long inf = x5_sytf(1, rk, u == 'U', herm, n, A, n, p, E, 0, 0, x5_sfmin(k));
        is(info, 0, inf);
        st_tri(k, a[3], lda, A, n, u == 'U');
        stpiv(VI(5 + o), p, n);
        if (rk) stv(k, a[5], E, n);
        if (inf == 0) {
            if (rk) x5_sytrs3(u == 'U', herm, n, nr, A, n, E, p, B, n);
            else x5_sytrs_pf(u == 'U', herm, 1, n, nr, A, n, p, B, n);
            stm(k, a[6 + o], ldb, B, n, nr);
        }
    }
    free(A); free(E); free(B); free(p);
}
static void g_sysv_rook(int k, int w, void **a) { x5_sv(k, w, a, 0, 0, "SYSV_ROOK"); }
static void g_hesv_rook(int k, int w, void **a) { x5_sv(k, w, a, 1, 0, "HESV_ROOK"); }
static void g_sysv_rk(int k, int w, void **a) { x5_sv(k, w, a, 0, 1, "SYSV_RK"); }
static void g_hesv_rk(int k, int w, void **a) { x5_sv(k, w, a, 1, 1, "HESV_RK"); }

/* ---------------------------------------------------------------- xSYCONVF / xSYCONVF_ROOK */
/* (uplo, way, n, a, lda, e, ipiv, info): BK (sytrf) <-> rk; rook (sytrf_rook) <-> rk */
static void x5_convf(int k, int w, void **a, int rook, const char *nm) {
    INF(7);
    int up = CH(0) == 'U', cv = CH(1) == 'C';
    long n = NI(2), lda = NI(4);
    CK(!up && CH(0) != 'L', nm, 1); CK(!cv && CH(1) != 'R', nm, 2); CK(n < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    if (n == 0) return;
    iv pv = VI(6);
    cd *A = ldm(k, a[3], lda, n, n), *E = ldv(k, a[5], n);
    if (!A || !E) { free(A); free(E); return; }
#define P_(i) ig(pv, (i) - 1)
#define SP_(i, v) is(pv, (i) - 1, v)
#define RS_(p, q, c0, c1) x5_rswap(A, n, (p) - 1, (q) - 1, (c0) - 1, (c1))   /* colunas c0..c1 base 1 */
    if (up) {
        if (cv) {
            long i = n;
            E[0] = 0;
            while (i > 1) {
                if (P_(i) < 0) { E[i - 1] = A[(i - 2) + (i - 1) * n]; E[i - 2] = 0; A[(i - 2) + (i - 1) * n] = 0; i--; }
                else E[i - 1] = 0;
                i--;
            }
            i = n;
            while (i >= 1) {
                if (P_(i) > 0) { long ip = P_(i); if (i < n && ip != i) RS_(i, ip, i + 1, n); }
                else {
                    long ip = -P_(i);
                    if (rook) {
                        if (i < n && ip != i) RS_(i, ip, i + 1, n);
                        long ip2 = -P_(i - 1);
                        if (i < n && ip2 != i - 1) RS_(i - 1, ip2, i + 1, n);
                    } else {
                        if (i < n && ip != i - 1) RS_(i - 1, ip, i + 1, n);
                        SP_(i, i);
                    }
                    i--;
                }
                i--;
            }
        } else {
            long i = 1;
            while (i <= n) {
                if (P_(i) > 0) { long ip = P_(i); if (i < n && ip != i) RS_(ip, i, i + 1, n); }
                else {
                    i++;
                    if (rook) {
                        long ip = -P_(i), ip2 = -P_(i - 1);
                        if (i < n && ip2 != i - 1) RS_(ip2, i - 1, i + 1, n);
                        if (i < n && ip != i) RS_(ip, i, i + 1, n);
                    } else {
                        long ip = -P_(i - 1);
                        if (i < n && ip != i - 1) RS_(ip, i - 1, i + 1, n);
                        SP_(i, P_(i - 1));
                    }
                }
                i++;
            }
            i = n;
            while (i > 1) { if (P_(i) < 0) { A[(i - 2) + (i - 1) * n] = E[i - 1]; i--; } i--; }
        }
    } else {
        if (cv) {
            long i = 1;
            E[n - 1] = 0;
            while (i <= n) {
                if (i < n && P_(i) < 0) { E[i - 1] = A[i + (i - 1) * n]; E[i] = 0; A[i + (i - 1) * n] = 0; i++; }
                else E[i - 1] = 0;
                i++;
            }
            i = 1;
            while (i <= n) {
                if (P_(i) > 0) { long ip = P_(i); if (i > 1 && ip != i) RS_(i, ip, 1, i - 1); }
                else {
                    long ip = -P_(i);
                    if (rook) {
                        if (i > 1 && ip != i) RS_(i, ip, 1, i - 1);
                        long ip2 = -P_(i + 1);
                        if (i > 1 && ip2 != i + 1) RS_(i + 1, ip2, 1, i - 1);
                    } else {
                        if (i > 1 && ip != i + 1) RS_(i + 1, ip, 1, i - 1);
                        SP_(i, i);
                    }
                    i++;
                }
                i++;
            }
        } else {
            long i = n;
            while (i >= 1) {
                if (P_(i) > 0) { long ip = P_(i); if (i > 1 && ip != i) RS_(ip, i, 1, i - 1); }
                else {
                    i--;
                    if (rook) {
                        long ip = -P_(i), ip2 = -P_(i + 1);
                        if (i > 1 && ip2 != i + 1) RS_(ip2, i + 1, 1, i - 1);
                        if (i > 1 && ip != i) RS_(ip, i, 1, i - 1);
                    } else {
                        long ip = -P_(i + 1);
                        if (i > 1 && ip != i + 1) RS_(ip, i + 1, 1, i - 1);
                        SP_(i, P_(i + 1));
                    }
                }
                i--;
            }
            i = 1;
            while (i <= n - 1) { if (P_(i) < 0) { A[i + (i - 1) * n] = E[i - 1]; i++; } i++; }
        }
    }
#undef P_
#undef SP_
#undef RS_
    stm(k, a[3], lda, A, n, n); stv(k, a[5], E, n);
    free(A); free(E);
}
static void g_syconvf(int k, int w, void **a) { x5_convf(k, w, a, 0, "SYCONVF"); }
static void g_syconvf_rook(int k, int w, void **a) { x5_convf(k, w, a, 1, "SYCONVF_ROOK"); }

/* ---------------------------------------------------------------- Aasen: xSYTRF_AA / xLASYF_AA / xSYTRS_AA */
/* painel da referência (xLASYF_AA / xLAHEF_AA) com J1, M, NB; A em ld lda, H em ld ldh, piv base 1 relativo */
static void x5_lasyf_aa(int up, int herm, long j1, long m, long nb, cd *A, long lda, long *piv, cd *H, long ldh, cd *wk) {
    long k1 = (2 - j1) + 1;
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define H_(i, j) H[((i) - 1) + ((j) - 1) * ldh]
#define CJ(v) (herm ? ccj(v) : (v))
    for (long j = 1; j <= MIN(m, nb); j++) {
        long kk = j1 + j - 1, mj = j == m ? 1 : m - j + 1;
        if (up) {
            if (kk > 2) {
                if (herm) lz_lacgv(j - k1, &A_(1, j), 1);
                x5_gemv(0, mj, j - k1, -1, &H_(j, k1), ldh, &A_(1, j), 1, 1, &H_(j, j), 1);
                if (herm) lz_lacgv(j - k1, &A_(1, j), 1);
            }
            for (long i = 0; i < mj; i++) wk[i] = H_(j + i, j);
            if (j > k1) {
                cd al = -CJ(A_(kk - 1, j));
                for (long i = 0; i < mj; i++) wk[i] += cmul(al, A_(kk - 2, j + i));
            }
            A_(kk, j) = herm ? CM(CR(wk[0]), 0) : wk[0];
            if (j < m) {
                if (kk > 1) {
                    cd al = -A_(kk, j);
                    for (long i = 0; i < m - j; i++) wk[1 + i] += cmul(al, A_(kk - 1, j + 1 + i));
                }
                long i2 = ziamax(m - j, &wk[1], 1) + 2;
                cd pv = wk[i2 - 1];
                if (i2 != 2 && !cz(pv)) {
                    long i1 = 2;
                    wk[i2 - 1] = wk[i1 - 1]; wk[i1 - 1] = pv;
                    i1 = i1 + j - 1; i2 = i2 + j - 1;
                    for (long t = 0; t < i2 - i1 - 1; t++) {
                        cd x = A_(j1 + i1 - 1, i1 + 1 + t); A_(j1 + i1 - 1, i1 + 1 + t) = A_(j1 + i1 + t, i2); A_(j1 + i1 + t, i2) = x;
                    }
                    if (herm) {
                        for (long t = 0; t < i2 - i1; t++) A_(j1 + i1 - 1, i1 + 1 + t) = ccj(A_(j1 + i1 - 1, i1 + 1 + t));
                        for (long t = 0; t < i2 - i1 - 1; t++) A_(j1 + i1 + t, i2) = ccj(A_(j1 + i1 + t, i2));
                    }
                    for (long t = 0; t < m - i2; t++) {
                        cd x = A_(j1 + i1 - 1, i2 + 1 + t); A_(j1 + i1 - 1, i2 + 1 + t) = A_(j1 + i2 - 1, i2 + 1 + t); A_(j1 + i2 - 1, i2 + 1 + t) = x;
                    }
                    cd x = A_(j1 + i1 - 1, i1); A_(j1 + i1 - 1, i1) = A_(j1 + i2 - 1, i2); A_(j1 + i2 - 1, i2) = x;
                    for (long t = 1; t <= i1 - 1; t++) { cd y = H_(i1, t); H_(i1, t) = H_(i2, t); H_(i2, t) = y; }
                    piv[i1 - 1] = i2;
                    if (i1 > k1 - 1)
                        for (long t = 1; t <= i1 - k1 + 1; t++) { cd y = A_(t, i1); A_(t, i1) = A_(t, i2); A_(t, i2) = y; }
                } else piv[j] = j + 1;
                A_(kk, j + 1) = wk[1];
                if (j < nb) {
                    for (long t = 0; t < m - j; t++) H_(j + 1 + t, j + 1) = A_(kk + 1, j + 1 + t);
                }
                if (j < m - 1) {
                    if (!cz(A_(kk, j + 1))) {
                        cd al = cdv(1, A_(kk, j + 1));
                        for (long t = 0; t < m - j - 1; t++) A_(kk, j + 2 + t) = cmul(al, wk[2 + t]);
                    } else for (long t = 0; t < m - j - 1; t++) A_(kk, j + 2 + t) = 0;
                }
            }
        } else {
            if (kk > 2) {
                if (herm) lz_lacgv(j - k1, &A_(j, 1), lda);
                x5_gemv(0, mj, j - k1, -1, &H_(j, k1), ldh, &A_(j, 1), lda, 1, &H_(j, j), 1);
                if (herm) lz_lacgv(j - k1, &A_(j, 1), lda);
            }
            for (long i = 0; i < mj; i++) wk[i] = H_(j + i, j);
            if (j > k1) {
                cd al = -CJ(A_(j, kk - 1));
                for (long i = 0; i < mj; i++) wk[i] += cmul(al, A_(j + i, kk - 2));
            }
            A_(j, kk) = herm ? CM(CR(wk[0]), 0) : wk[0];
            if (j < m) {
                if (kk > 1) {
                    cd al = -A_(j, kk);
                    for (long i = 0; i < m - j; i++) wk[1 + i] += cmul(al, A_(j + 1 + i, kk - 1));
                }
                long i2 = ziamax(m - j, &wk[1], 1) + 2;
                cd pv = wk[i2 - 1];
                if (i2 != 2 && !cz(pv)) {
                    long i1 = 2;
                    wk[i2 - 1] = wk[i1 - 1]; wk[i1 - 1] = pv;
                    i1 = i1 + j - 1; i2 = i2 + j - 1;
                    for (long t = 0; t < i2 - i1 - 1; t++) {
                        cd x = A_(i1 + 1 + t, j1 + i1 - 1); A_(i1 + 1 + t, j1 + i1 - 1) = A_(i2, j1 + i1 + t); A_(i2, j1 + i1 + t) = x;
                    }
                    if (herm) {
                        for (long t = 0; t < i2 - i1; t++) A_(i1 + 1 + t, j1 + i1 - 1) = ccj(A_(i1 + 1 + t, j1 + i1 - 1));
                        for (long t = 0; t < i2 - i1 - 1; t++) A_(i2, j1 + i1 + t) = ccj(A_(i2, j1 + i1 + t));
                    }
                    for (long t = 0; t < m - i2; t++) {
                        cd x = A_(i2 + 1 + t, j1 + i1 - 1); A_(i2 + 1 + t, j1 + i1 - 1) = A_(i2 + 1 + t, j1 + i2 - 1); A_(i2 + 1 + t, j1 + i2 - 1) = x;
                    }
                    cd x = A_(i1, j1 + i1 - 1); A_(i1, j1 + i1 - 1) = A_(i2, j1 + i2 - 1); A_(i2, j1 + i2 - 1) = x;
                    for (long t = 1; t <= i1 - 1; t++) { cd y = H_(i1, t); H_(i1, t) = H_(i2, t); H_(i2, t) = y; }
                    piv[i1 - 1] = i2;
                    if (i1 > k1 - 1)
                        for (long t = 1; t <= i1 - k1 + 1; t++) { cd y = A_(i1, t); A_(i1, t) = A_(i2, t); A_(i2, t) = y; }
                } else piv[j] = j + 1;
                A_(j + 1, kk) = wk[1];
                if (j < nb) for (long t = 0; t < m - j; t++) H_(j + 1 + t, j + 1) = A_(j + 1 + t, kk + 1);
                if (j < m - 1) {
                    if (!cz(A_(j + 1, kk))) {
                        cd al = cdv(1, A_(j + 1, kk));
                        for (long t = 0; t < m - j - 1; t++) A_(j + 2 + t, kk) = cmul(al, wk[2 + t]);
                    } else for (long t = 0; t < m - j - 1; t++) A_(j + 2 + t, kk) = 0;
                }
            }
        }
    }
#undef A_
#undef H_
#undef CJ
}
/* fatoração inteira num só painel (J1 = 1, NB = N) */
static void x5_aa(int up, int herm, long n, cd *A, long *piv) {
    cd *H = zal(n * n), *wk = zal(n);
    if (!H || !wk) { free(H); free(wk); return; }
    piv[0] = 1;
    if (n > 1) {
        for (long i = 0; i < n; i++) H[i] = up ? A[i * n] : A[i];
        x5_lasyf_aa(up, herm, 1, n, n, A, n, piv, H, n, wk);
    } else if (herm) A[0] = CR(A[0]);
    free(H); free(wk);
}
/* (uplo, n, a, lda, ipiv, work, lwork, info) */
static void x5_trf_aa(int k, int w, void **a, int herm, const char *nm) {
    INF(7);
    int u = CH(0);
    long n = NI(1), lda = NI(3), lw = NI(6);
    double lwk = (double)(64 + 1) * n;
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(lda < MAX(1, n), nm, 4);
    CK(lw < MAX(1, 2 * n) && lw != -1, nm, 7);
    if (lw == -1) { wq(k, a[5], MAX(lwk, 1)); return; }
    if (n == 0) return;
    cd *A = ldm(k, a[2], lda, n, n);
    long *p = lal(n);
    if (A && p) {
        x5_aa(u == 'U', herm, n, A, p);
        st_tri(k, a[2], lda, A, n, u == 'U');
        stpiv(VI(4), p, n);
    }
    free(A); free(p);
}
static void g_sytrf_aa(int k, int w, void **a) { x5_trf_aa(k, w, a, 0, "SYTRF_AA"); }
static void g_hetrf_aa(int k, int w, void **a) { x5_trf_aa(k, w, a, 1, "HETRF_AA"); }
/* painel: (uplo, j1, m, nb, a, lda, ipiv, h, ldh, work) */
static void x5_lasyf_aa_e(int k, int w, void **a, int herm) {
    int up = CH(0) == 'U';
    long j1 = NI(1), m = NI(2), nb = NI(3), lda = NI(5), ldh = NI(8);
    if (m <= 0 || nb <= 0) return;
    /* região tocada: (j1 - 1 + m) x m no superior e m x (j1 - 1 + m) no inferior */
    long ra = up ? m + j1 - 1 : m, ca = up ? m : m + j1 - 1;
    cd *A = ldm(k, a[4], lda, ra, ca), *H = ldm(k, a[7], ldh, m, nb), *wk = zal(m);
    long *p = ldpiv(VI(6), m);
    if (A && H && wk && p) {
        x5_lasyf_aa(up, herm, j1, m, nb, A, ra, p, H, m, wk);
        stm(k, a[4], lda, A, ra, ca); stm(k, a[7], ldh, H, m, nb); stpiv(VI(6), p, m);
    }
    free(A); free(H); free(wk); free(p);
}
static void g_lasyf_aa(int k, int w, void **a) { x5_lasyf_aa_e(k, w, a, 0); }
static void g_lahef_aa(int k, int w, void **a) { x5_lasyf_aa_e(k, w, a, 1); }
/* resolve com o fator de Aasen: P^T A P = U^T T U (ou L T L^T), T tridiagonal na diagonal e na primeira
 * sub/superdiagonal, U com a primeira linha e1 deslocada de uma linha */
static long x5_trs_aa_core(int up, int herm, long n, long nr, const cd *A, const long *piv, cd *B) {
    if (n > 1) {
        for (long kk = 0; kk < n; kk++) { long kp = piv[kk] - 1; if (kp != kk) zswapr(nr, &B[kk], n, &B[kp], n); }
        if (up) ztrsm_l(1, herm ? 2 : 1, 1, n - 1, nr, &A[n], n, &B[1], n);
        else ztrsm_l(0, 0, 1, n - 1, nr, &A[1], n, &B[1], n);
    }
    cd *dl = zal(n), *d = zal(n), *du = zal(n), *d2 = zal(n);
    long *gp = lal(n), inf = 0;
    if (dl && d && du && d2 && gp) {
        for (long i = 0; i < n; i++) d[i] = herm ? CR(A[i + i * n]) : A[i + i * n];
        for (long i = 0; i < n - 1; i++) {
            cd s = up ? A[i + (i + 1) * n] : A[i + 1 + i * n];
            if (up) { du[i] = s; dl[i] = herm ? ccj(s) : s; } else { dl[i] = s; du[i] = herm ? ccj(s) : s; }
        }
        inf = lin_gttrf(n, dl, d, du, d2, gp);
        if (!inf) lin_gttrs(0, n, nr, dl, d, du, d2, gp, B, n);
    }
    free(dl); free(d); free(du); free(d2); free(gp);
    if (inf) return inf;
    if (n > 1) {
        if (up) ztrsm_l(1, 0, 1, n - 1, nr, &A[n], n, &B[1], n);
        else ztrsm_l(0, herm ? 2 : 1, 1, n - 1, nr, &A[1], n, &B[1], n);
        for (long kk = n - 1; kk >= 0; kk--) { long kp = piv[kk] - 1; if (kp != kk) zswapr(nr, &B[kk], n, &B[kp], n); }
    }
    return 0;
}
/* (uplo, n, nrhs, a, lda, ipiv, b, ldb, work, lwork, info) */
static void x5_trs_aa(int k, int w, void **a, int herm, const char *nm) {
    INF(10);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7), lw = NI(9);
    double lwk = MAX(1, 3 * n - 2);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    CK(ldb < MAX(1, n), nm, 8); CK(lw < lwk && lw != -1, nm, 10);
    if (lw == -1) { wq(k, a[8], lwk); return; }
    if (n == 0 || nr == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = ldpiv(VI(5), n);
    if (A && B && p) { x5_trs_aa_core(u == 'U', herm, n, nr, A, p, B); stm(k, a[6], ldb, B, n, nr); }
    free(A); free(B); free(p);
}
static void g_sytrs_aa(int k, int w, void **a) { x5_trs_aa(k, w, a, 0, "SYTRS_AA"); }
static void g_hetrs_aa(int k, int w, void **a) { x5_trs_aa(k, w, a, 1, "HETRS_AA"); }
/* (uplo, n, nrhs, a, lda, ipiv, b, ldb, work, lwork, info) */
static void x5_sv_aa(int k, int w, void **a, int herm, const char *nm) {
    INF(10);
    int u = CH(0);
    long n = NI(1), nr = NI(2), lda = NI(4), ldb = NI(7), lw = NI(9);
    double lwk = MAX((double)(64 + 1) * n, 3.0 * n - 2);
    CK(u != 'U' && u != 'L', nm, 1); CK(n < 0, nm, 2); CK(nr < 0, nm, 3); CK(lda < MAX(1, n), nm, 5);
    CK(ldb < MAX(1, n), nm, 8); CK(lw < MAX(2 * n, 3 * n - 2) && lw != -1, nm, 10);
    if (lw == -1) { wq(k, a[8], MAX(lwk, 1)); return; }
    if (n == 0) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[6], ldb, n, nr);
    long *p = lal(n);
    if (A && B && p) {
        x5_aa(u == 'U', herm, n, A, p);
        st_tri(k, a[3], lda, A, n, u == 'U');
        stpiv(VI(5), p, n);
        long inf = x5_trs_aa_core(u == 'U', herm, n, nr, A, p, B);
        is(info, 0, inf);
        if (!inf) stm(k, a[6], ldb, B, n, nr);
    }
    free(A); free(B); free(p);
}
static void g_sysv_aa(int k, int w, void **a) { x5_sv_aa(k, w, a, 0, "SYSV_AA"); }
static void g_hesv_aa(int k, int w, void **a) { x5_sv_aa(k, w, a, 1, "HESV_AA"); }
