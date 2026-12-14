/*
 * mOS — LAPACK (accelerate_lapackref.c): autovalores e valores singulares. Código original do mOS (MIT).
 *   tridiagonalização de Householder (xSYTD2/xHETD2) no formato da referência, QL implícito com deslocamento
 *   de Wilkinson (xSTEQR/xSTERF), Hessenberg (xGEHD2), balanceamento (xGEBAL/xGEBAK), bidiagonal (xGEBD2),
 *   SVD por Jacobi de um lado (Hestenes), usada por xGESVD, xGESDD, xGELSS e xBDSQR.
 */

/* ---------------------------------------------------------------- tridiagonalização */
/* F: matriz cheia hermitiana n x n (ld n); sai d, e, tau e F com os refletores no triângulo up/lo */
static void eig_hetd2(int up, long n, cd *F, double *d, double *e, cd *tau) {
    cd *w = zal(n);
    if (!w) return;
#define F_(i, j) F[(long)(i) + (long)(j) * n]
    if (!up) {
        for (long i = 0; i < n - 1; i++) {
            cd alpha = F_(i + 1, i);
            cd ti = z_larfg(n - i - 1, &alpha, &F_(MIN(i + 2, n - 1), i), 1);
            e[i] = CR(alpha);
            long q = n - i - 1;
            if (!cz(ti)) {
                F_(i + 1, i) = 1;
                cd *v = &F_(i + 1, i);
                for (long r = 0; r < q; r++) {
                    cd s = 0;
                    for (long c = 0; c < q; c++) s += cmul(F_(i + 1 + r, i + 1 + c), v[c]);
                    w[r] = cmul(ti, s);
                }
                cd dt = 0;
                for (long r = 0; r < q; r++) dt += cmul(ccj(w[r]), v[r]);
                cd a2 = cmul(csc(-0.5, ti), dt);
                for (long r = 0; r < q; r++) w[r] += cmul(a2, v[r]);
                for (long c = 0; c < q; c++)
                    for (long r = 0; r < q; r++)
                        F_(i + 1 + r, i + 1 + c) -= cmul(v[r], ccj(w[c])) + cmul(w[r], ccj(v[c]));
                for (long r = 0; r < q; r++) F_(i + 1 + r, i + 1 + r) = CM(CR(F_(i + 1 + r, i + 1 + r)), 0);
            } else F_(i + 1, i + 1) = CM(CR(F_(i + 1, i + 1)), 0);
            F_(i + 1, i) = e[i];
            d[i] = CR(F_(i, i));
            tau[i] = ti;
        }
        if (n > 0) d[n - 1] = CR(F_(n - 1, n - 1));
    } else {
        if (n > 0) F_(n - 1, n - 1) = CM(CR(F_(n - 1, n - 1)), 0);
        for (long i = n - 2; i >= 0; i--) {
            cd alpha = F_(i, i + 1);
            cd ti = z_larfg(i + 1, &alpha, &F_(0, i + 1), 1);
            e[i] = CR(alpha);
            long q = i + 1;
            if (!cz(ti)) {
                F_(i, i + 1) = 1;
                cd *v = &F_(0, i + 1);
                for (long r = 0; r < q; r++) {
                    cd s = 0;
                    for (long c = 0; c < q; c++) s += cmul(F_(r, c), v[c]);
                    w[r] = cmul(ti, s);
                }
                cd dt = 0;
                for (long r = 0; r < q; r++) dt += cmul(ccj(w[r]), v[r]);
                cd a2 = cmul(csc(-0.5, ti), dt);
                for (long r = 0; r < q; r++) w[r] += cmul(a2, v[r]);
                for (long c = 0; c < q; c++)
                    for (long r = 0; r < q; r++) F_(r, c) -= cmul(v[r], ccj(w[c])) + cmul(w[r], ccj(v[c]));
                for (long r = 0; r < q; r++) F_(r, r) = CM(CR(F_(r, r)), 0);
            } else F_(i, i) = CM(CR(F_(i, i)), 0);
            F_(i, i + 1) = e[i];
            d[i + 1] = CR(F_(i + 1, i + 1));
            tau[i] = ti;
        }
        if (n > 0) d[0] = CR(F_(0, 0));
    }
#undef F_
    free(w);
}
/* Q da tridiagonalização: up: H(n-1)...H(1), v(i) = 1, v(0:i-1) = A(0:i-1, i+1); lo: H(1)...H(n-1),
 * v(i+1) = 1, v(i+2:) = A(i+2:, i) */
static int rs_tr(rseq *s, int up, long n, const cd *A, long lda, const cd *tau) {
    long k = n > 0 ? n - 1 : 0;
    if (!rs_new(s, n, k)) return 0;
    for (long j = 0; j < k; j++) {
        cd *v = &s->V[j * n];
        if (up) {
            long i = n - 2 - j;
            v[i] = 1;
            for (long r = 0; r < i; r++) v[r] = A[r + (i + 1) * lda];
            s->t[j] = tau[i];
        } else {
            long i = j;
            v[i + 1] = 1;
            for (long r = i + 2; r < n; r++) v[r] = A[r + i * lda];
            s->t[j] = tau[i];
        }
    }
    return 1;
}
/* Hessenberg: Q = H(ilo)...H(ihi-1), v(i+1) = 1, v(i+2:ihi) = A(i+2:ihi, i) (0-based, ihi inclusivo) */
static int rs_hr(rseq *s, long n, long ilo, long ihi, const cd *A, long lda, const cd *tau) {
    long k = ihi > ilo ? ihi - ilo : 0;
    if (!rs_new(s, n, k)) return 0;
    for (long j = 0; j < k; j++) {
        long i = ilo + j;
        cd *v = &s->V[j * n];
        v[i + 1] = 1;
        for (long r = i + 2; r <= ihi; r++) v[r] = A[r + i * lda];
        s->t[j] = tau[i];
    }
    return 1;
}

/* ---------------------------------------------------------------- QL implícito (tridiagonal simétrica) */
/* d (n), e (n-1); Z (ldz, nz linhas) acumula as rotações se não nulo; ordena crescente; devolve info */
static long eig_steqr(long n, double *d, const double *e_in, cd *Z, long ldz, long nz) {
    if (n <= 0) return 0;
    double *e = ral(n);
    if (!e) return 0;
    for (long i = 0; i < n - 1; i++) e[i] = e_in ? e_in[i] : 0;
    e[n - 1] = 0;
    long maxit = 30 * n, it = 0;
    for (long l = 0; l < n; l++) {
        for (;;) {
            long m;
            for (m = l; m < n - 1; m++) {
                double dd = fabs(d[m]) + fabs(d[m + 1]);
                if (fabs(e[m]) <= EPSD * dd || fabs(e[m]) < SFMIN) break;
            }
            if (m == l) break;
            if (++it > maxit) {
                long cnt = 0;
                for (long i = 0; i < n - 1; i++) if (e[i] != 0) cnt++;
                free(e);
                return cnt ? cnt : 1;
            }
            double g = (d[l + 1] - d[l]) / (2 * e[l]), r = hypot(g, 1.0);
            g = d[m] - d[l] + e[l] / (g + __builtin_copysign(r, g));
            double s = 1, c = 1, p = 0;
            long i;
            int quebra = 0;
            for (i = m - 1; i >= l; i--) {
                double f = s * e[i], b = c * e[i];
                r = hypot(f, g);
                e[i + 1] = r;
                if (r == 0) { d[i + 1] -= p; e[m] = 0; quebra = 1; break; }
                s = f / r; c = g / r;
                g = d[i + 1] - p;
                r = (d[i] - g) * s + 2 * c * b;
                p = s * r;
                d[i + 1] = g + p;
                g = c * r - b;
                if (Z)
                    for (long k = 0; k < nz; k++) {
                        cd zf = Z[k + (i + 1) * ldz], zi = Z[k + i * ldz];
                        Z[k + (i + 1) * ldz] = csc(s, zi) + csc(c, zf);
                        Z[k + i * ldz] = csc(c, zi) - csc(s, zf);
                    }
            }
            if (quebra) continue;
            d[l] -= p; e[l] = g; e[m] = 0;
        }
    }
    free(e);
    la_sortd(d, n, 1, Z, ldz, nz);
    return 0;
}
/* autovalores e vetores de uma hermitiana cheia (A n x n, ld lda): w crescente; se vec, A vira Z */
static long eig_heev(int vec, int up, long n, cd *A, long lda, double *w) {
    if (n <= 0) return 0;
    cd *F = zal(n * n), *tau = zal(n);
    double *e = ral(n);
    if (!F || !tau || !e) { free(F); free(tau); free(e); return 0; }
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) F[i + j * n] = A[i + j * lda];
    zfull(F, n, n, up, 1);
    eig_hetd2(up, n, F, w, e, tau);
    long info;
    if (vec) {
        rseq s;
        cd *Q = 0;
        if (rs_tr(&s, up, n, F, n, tau)) { Q = rs_full(&s); rs_free(&s); }
        if (!Q) { free(F); free(tau); free(e); return 0; }
        info = eig_steqr(n, w, e, Q, n, n);
        for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) A[i + j * lda] = Q[i + j * n];
        free(Q);
    } else info = eig_steqr(n, w, e, 0, 0, 0);
    free(F); free(tau); free(e);
    return info;
}
/* seleção por faixa (A / V / I): devolve quantos e os índices (0-based) em ix */
static long eig_sel(int rg, long n, const double *w, double vl, double vu, long il, long iu, long *ix) {
    long m = 0;
    for (long i = 0; i < n; i++) {
        int ok = rg == 'A' || (rg == 'V' && w[i] > vl && w[i] <= vu) || (rg == 'I' && i + 1 >= il && i + 1 <= iu);
        if (ok) ix[m++] = i;
    }
    return m;
}

/* ---------------------------------------------------------------- problema generalizado (xSYGST/xHEGST) */
/* B já fatorada (U^H U ou L L^H); A cheia hermitiana n x n (ld n) */
static void eig_hegst(int itype, int up, long n, cd *A, long lda, const cd *B, long ldb) {
    /* itype 1: inv(U^H) A inv(U) | inv(L) A inv(L^H); 2 e 3: U A U^H | L^H A L */
    cd *F = zal(n * n);
    if (!F) return;
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) F[i + j * n] = A[i + j * lda];
    zfull(F, n, n, up, 1);
    if (itype == 1) {
        if (up) {   /* X = inv(U^H) F; F = X inv(U) */
            ztrsm_l(1, 2, 0, n, n, B, ldb, F, n);
            ztrsm_r(1, 0, 0, n, n, B, ldb, F, n);
        } else {
            ztrsm_l(0, 0, 0, n, n, B, ldb, F, n);
            ztrsm_r(0, 2, 0, n, n, B, ldb, F, n);
        }
    } else {
        if (up) { ztrmm_l(1, 0, 0, n, n, B, ldb, F, n); ztrmm_r(1, 2, 0, n, n, B, ldb, F, n); }
        else { ztrmm_l(0, 2, 0, n, n, B, ldb, F, n); ztrmm_r(0, 0, 0, n, n, B, ldb, F, n); }
    }
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) A[i + j * lda] = i == j ? CM(CR(F[i + j * n]), 0) : F[i + j * n];
    free(F);
}
/* xSYGV/xHEGV: info > n se B não é positiva definida (n + ordem do menor) */
static long eig_hegv(int itype, int vec, int up, long n, cd *A, long lda, cd *B, long ldb, double *w) {
    long info = lin_potrf(up, n, B, ldb);
    if (info) return n + info;
    eig_hegst(itype, up, n, A, lda, B, ldb);
    info = eig_heev(vec, up, n, A, lda, w);
    if (info || !vec) return info;
    /* volta: itype 1, 2: x = inv(U) y | inv(L^H) y; itype 3: x = U^H y | L y */
    if (itype == 1 || itype == 2) {
        if (up) ztrsm_l(1, 0, 0, n, n, B, ldb, A, lda); else ztrsm_l(0, 2, 0, n, n, B, ldb, A, lda);
    } else {
        if (up) ztrmm_l(1, 2, 0, n, n, B, ldb, A, lda); else ztrmm_l(0, 0, 0, n, n, B, ldb, A, lda);
    }
    return 0;
}

/* ---------------------------------------------------------------- Hessenberg e balanceamento */
static void eig_gehd2(long n, long ilo, long ihi, cd *A, long lda, cd *tau) {
    for (long i = 0; i < ilo; i++) if (i < n - 1) tau[i] = 0;
    for (long i = MAX(ihi, 0); i < n - 1; i++) tau[i] = 0;
    for (long i = ilo; i < ihi; i++) {
        cd alpha = A[i + 1 + i * lda];
        tau[i] = z_larfg(ihi - i, &alpha, &A[MIN(i + 2, n - 1) + i * lda], 1);
        A[i + 1 + i * lda] = 1;
        larf_r(ihi + 1, ihi - i, &A[i + 1 + i * lda], 1, tau[i], &A[(i + 1) * lda], lda);
        larf_l(ihi - i, n - i - 1, &A[i + 1 + i * lda], 1, ccj(tau[i]), &A[i + 1 + (i + 1) * lda], lda);
        A[i + 1 + i * lda] = alpha;
    }
}
/* xGEBAL: job 'N', 'P', 'S', 'B'; ilo/ihi 1-based na saída */
static void eig_gebal(int job, long n, cd *A, long lda, long *ilo, long *ihi, double *scale, int flt) {
    long k = 0, l = n - 1;
    if (n == 0) { *ilo = 1; *ihi = 0; return; }
    if (job == 'N') { for (long i = 0; i < n; i++) scale[i] = 1; *ilo = 1; *ihi = n; return; }
    if (job == 'P' || job == 'B') {
        int achou = 1;
        while (achou && l >= 0) {
            achou = 0;
            for (long i = l; i >= 0; i--) {
                int iso = 1;
                for (long j = 0; j <= l; j++) if (i != j && !cz(A[i + j * lda])) { iso = 0; break; }
                if (!iso) continue;
                scale[l] = i + 1;
                if (i != l) { zswapr(l + 1, &A[i * lda], 1, &A[l * lda], 1); zswapr(n - k, &A[i + k * lda], lda, &A[l + k * lda], lda); }
                if (l == 0) { *ilo = 1; *ihi = 1; return; }
                l--; achou = 1;
                break;
            }
        }
        achou = 1;
        while (achou) {
            achou = 0;
            for (long j = k; j <= l; j++) {
                int iso = 1;
                for (long i = k; i <= l; i++) if (i != j && !cz(A[i + j * lda])) { iso = 0; break; }
                if (!iso) continue;
                scale[k] = j + 1;
                if (j != k) { zswapr(l + 1, &A[j * lda], 1, &A[k * lda], 1); zswapr(n - k, &A[j + k * lda], lda, &A[k + k * lda], lda); }
                k++; achou = 1;
                break;
            }
        }
    }
    for (long i = k; i <= l; i++) scale[i] = 1;
    if (job == 'P') { *ilo = k + 1; *ihi = l + 1; return; }
    const double radix = 2, factor = 0.95;
    double sfmin1 = la_lamch("S", flt) / la_lamch("P", flt), sfmax1 = 1 / sfmin1, sfmin2 = sfmin1 * radix, sfmax2 = 1 / sfmin2;
    int noconv = 1;
    while (noconv) {
        noconv = 0;
        for (long i = k; i <= l; i++) {
            double c = lz_nrm2(l - k + 1, &A[k + i * lda], 1), r = lz_nrm2(l - k + 1, &A[i + k * lda], lda);
            long ica = ziamax(l + 1, &A[i * lda], 1), ira = ziamax(n - k, &A[i + k * lda], lda);
            double ca = cab(A[ica + i * lda]), ra = cab(A[i + (ira + k) * lda]);
            if (c == 0 || r == 0) continue;
            if (c != c || r != r) return;   /* NaN: a referência devolve info = -3 */
            double g = r / radix, f = 1, s = c + r;
            while (c < g && MAX(f, MAX(c, ca)) < sfmax2 && MIN(r, MIN(g, ra)) > sfmin2) {
                f *= radix; c *= radix; ca *= radix; r /= radix; g /= radix; ra /= radix;
            }
            g = c / radix;
            while (g >= r && MAX(r, ra) < sfmax2 && MIN(MIN(f, c), MIN(g, ca)) > sfmin2) {
                f /= radix; c /= radix; g /= radix; ca /= radix; r *= radix; ra *= radix;
            }
            if (c + r >= factor * s) continue;
            if (f < 1 && scale[i] < 1 && f * scale[i] <= sfmin1) continue;
            if (f > 1 && scale[i] > 1 && scale[i] >= sfmax1 / f) continue;
            g = 1 / f; scale[i] *= f; noconv = 1;
            for (long j = k; j < n; j++) A[i + j * lda] = csc(g, A[i + j * lda]);
            for (long j = 0; j <= l; j++) A[j + i * lda] = csc(f, A[j + i * lda]);
        }
    }
    *ilo = k + 1; *ihi = l + 1;
}
/* xGEBAK: V (n x m) */
static void eig_gebak(int job, int right, long n, long ilo, long ihi, const double *scale, long m, cd *V, long ldv) {
    if (n == 0 || m == 0 || job == 'N') return;
    if (ilo != ihi && (job == 'S' || job == 'B'))
        for (long i = ilo - 1; i < ihi; i++) {
            double s = right ? scale[i] : 1 / scale[i];
            for (long j = 0; j < m; j++) V[i + j * ldv] = csc(s, V[i + j * ldv]);
        }
    if (job == 'P' || job == 'B')
        for (long ii = 1; ii <= n; ii++) {
            long i = ii;
            if (i >= ilo && i <= ihi) continue;
            if (i < ilo) i = ilo - ii;
            long kk = (long)scale[i - 1];
            if (kk == i) continue;
            zswapr(m, &V[i - 1], ldv, &V[kk - 1], ldv);
        }
}

/* ---------------------------------------------------------------- bidiagonal (xGEBD2) */
static void eig_gebd2(long m, long n, cd *A, long lda, double *d, double *e, cd *tq, cd *tp) {
    if (m >= n) {
        for (long i = 0; i < n; i++) {
            cd alpha = A[i + i * lda];
            tq[i] = z_larfg(m - i, &alpha, &A[MIN(i + 1, m - 1) + i * lda], 1);
            d[i] = CR(alpha);
            A[i + i * lda] = 1;
            if (i < n - 1) larf_l(m - i, n - i - 1, &A[i + i * lda], 1, ccj(tq[i]), &A[i + (i + 1) * lda], lda);
            A[i + i * lda] = d[i];
            if (i < n - 1) {
                lz_lacgv(n - i - 1, &A[i + (i + 1) * lda], lda);
                alpha = A[i + (i + 1) * lda];
                tp[i] = z_larfg(n - i - 1, &alpha, &A[i + MIN(i + 2, n - 1) * lda], lda);
                e[i] = CR(alpha);
                A[i + (i + 1) * lda] = 1;
                larf_r(m - i - 1, n - i - 1, &A[i + (i + 1) * lda], lda, tp[i], &A[i + 1 + (i + 1) * lda], lda);
                lz_lacgv(n - i - 1, &A[i + (i + 1) * lda], lda);
                A[i + (i + 1) * lda] = e[i];
            } else tp[i] = 0;
        }
    } else {
        for (long i = 0; i < m; i++) {
            lz_lacgv(n - i, &A[i + i * lda], lda);
            cd alpha = A[i + i * lda];
            tp[i] = z_larfg(n - i, &alpha, &A[i + MIN(i + 1, n - 1) * lda], lda);
            d[i] = CR(alpha);
            A[i + i * lda] = 1;
            if (i < m - 1) larf_r(m - i - 1, n - i, &A[i + i * lda], lda, tp[i], &A[i + 1 + i * lda], lda);
            lz_lacgv(n - i, &A[i + i * lda], lda);
            A[i + i * lda] = d[i];
            if (i < m - 1) {
                alpha = A[i + 1 + i * lda];
                tq[i] = z_larfg(m - i - 1, &alpha, &A[MIN(i + 2, m - 1) + i * lda], 1);
                e[i] = CR(alpha);
                A[i + 1 + i * lda] = 1;
                larf_l(m - i - 1, n - i - 1, &A[i + 1 + i * lda], 1, ccj(tq[i]), &A[i + 1 + (i + 1) * lda], lda);
                A[i + 1 + i * lda] = e[i];
            } else tq[i] = 0;
        }
    }
}
/* Q (vectq) ou P^H de xGEBRD como sequência de ordem nq, com k = dimensão original (xORMBR/xORGBR) */
static int rs_br(rseq *s, int vq, long nq, long k, const cd *A, long lda, const cd *tau) {
    if (vq) {
        if (nq >= k) return rs_qr(s, nq, k, A, lda, tau, 0, 0);
        /* H(1)...H(nq-1) deslocados uma linha: ordem nq, v(i+1) = 1 */
        if (!rs_new(s, nq, nq - 1)) return 0;
        for (long i = 0; i < nq - 1; i++) {
            cd *v = &s->V[i * nq];
            v[i + 1] = 1;
            for (long r = i + 2; r < nq; r++) v[r] = A[r + i * lda];
            s->t[i] = tau[i];
        }
        return 1;
    }
    /* P^H = G(k)^H ... G(1)^H por linhas */
    if (k < nq) return rs_lq(s, nq, k, A, lda, tau, 0, 0);
    if (!rs_new(s, nq, nq - 1)) return 0;
    long kk = nq - 1;
    for (long j = 0; j < kk; j++) {
        long i = kk - 1 - j;
        cd *v = &s->V[j * nq];
        v[i + 1] = 1;
        for (long c = i + 2; c < nq; c++) v[c] = ccj(A[i + c * lda]);
        s->t[j] = ccj(tau[i]);
    }
    return 1;
}

/* ---------------------------------------------------------------- SVD por Jacobi de um lado */
/* completa as colunas de U (m x nc, ld ldu) marcadas como inválidas e as de índice >= nv com uma base
 * ortonormal do complemento (QR de Householder das válidas) */
static void svd_completa(long m, long nc, cd *U, long ldu, const unsigned char *ok, long nv) {
    long r = 0;
    for (long j = 0; j < nc; j++) if (j < nv && ok[j]) r++;
    if (r == nc) return;
    cd *W = zal(m * (r > 0 ? r : 1)), *tau = zal(r);
    if (!W || !tau) { free(W); free(tau); return; }
    long c = 0;
    for (long j = 0; j < nc; j++) if (j < nv && ok[j]) { for (long i = 0; i < m; i++) W[i + c * m] = U[i + j * ldu]; c++; }
    ort_geqr2(m, r, W, m, tau);
    rseq s;
    cd *Q = 0;
    if (rs_qr(&s, m, r, W, m, tau, 0, 0)) { Q = rs_full(&s); rs_free(&s); }
    if (Q) {
        long nxt = r;
        for (long j = 0; j < nc; j++)
            if (!(j < nv && ok[j]) && nxt < m) { for (long i = 0; i < m; i++) U[i + j * ldu] = Q[i + nxt * m]; nxt++; }
        free(Q);
    }
    free(W); free(tau);
}
/* A (m x n, m >= n, ld m) = U S V^H: W = A V ortogonalizado; s decrescente; U m x n; V n x n */
static long svd_jacobi_alto(long m, long n, cd *W, double *s, cd *V) {
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) V[i + j * n] = i == j ? 1 : 0;
    long sweeps = 0;
    int mudou = 1;
    while (mudou && sweeps < 80) {
        mudou = 0; sweeps++;
        for (long p = 0; p < n - 1; p++)
            for (long q = p + 1; q < n; q++) {
                double al = 0, be = 0;
                cd ga = 0;
                cd *wp = &W[p * m], *wq = &W[q * m];
                for (long i = 0; i < m; i++) {
                    al += CR(wp[i]) * CR(wp[i]) + CI(wp[i]) * CI(wp[i]);
                    be += CR(wq[i]) * CR(wq[i]) + CI(wq[i]) * CI(wq[i]);
                    ga += cmul(ccj(wp[i]), wq[i]);
                }
                double g = cab(ga);
                if (g == 0 || g <= EPSD * sqrt(al * be)) continue;
                mudou = 1;
                cd ph = csc(1 / g, ccj(ga));   /* coluna q vezes conj(fase) deixa gamma real */
                double zeta = (be - al) / (2 * g);
                double t = __builtin_copysign(1.0, zeta) / (fabs(zeta) + sqrt(1 + zeta * zeta));
                double c = 1 / sqrt(1 + t * t), sn = c * t;
                for (long i = 0; i < m; i++) {
                    cd a = wp[i], b = cmul(wq[i], ph);
                    wp[i] = csc(c, a) - csc(sn, b);
                    wq[i] = csc(sn, a) + csc(c, b);
                }
                cd *vp = &V[p * n], *vq = &V[q * n];
                for (long i = 0; i < n; i++) {
                    cd a = vp[i], b = cmul(vq[i], ph);
                    vp[i] = csc(c, a) - csc(sn, b);
                    vq[i] = csc(sn, a) + csc(c, b);
                }
            }
    }
    for (long j = 0; j < n; j++) s[j] = lz_nrm2(m, &W[j * m], 1);
    /* ordena decrescente levando W e V */
    for (long i = 0; i < n - 1; i++) {
        long k = i;
        for (long j = i + 1; j < n; j++) if (s[j] > s[k]) k = j;
        if (k != i) {
            double t = s[i]; s[i] = s[k]; s[k] = t;
            zswapr(m, &W[i * m], 1, &W[k * m], 1);
            zswapr(n, &V[i * n], 1, &V[k * n], 1);
        }
    }
    return sweeps >= 80 && mudou ? 1 : 0;
}
/* SVD de A (m x n, ld lda, cd): s (min), U (m x ucols, ld ldu) e VH (vrows x n, ld ldvh), com ucols = mn ou m
 * e vrows = mn ou n (0 = não quer). Devolve info (> 0 se o Jacobi não convergiu). */
static long svd_core(long m, long n, const cd *A, long lda, double *s, cd *U, long ldu, long ucols, cd *VH, long ldvh, long vrows) {
    long mn = MIN(m, n), info = 0;
    if (mn == 0) {
        if (U) { for (long j = 0; j < ucols; j++) for (long i = 0; i < m; i++) U[i + j * ldu] = i == j; }
        if (VH) { for (long j = 0; j < n; j++) for (long i = 0; i < vrows; i++) VH[i + j * ldvh] = i == j; }
        return 0;
    }
    int alto = m >= n;
    long mm = alto ? m : n, nn = alto ? n : m;   /* trabalha com B = A ou A^H, mm >= nn */
    cd *W = zal(mm * nn), *V = zal(nn * nn);
    unsigned char *ok = calloc((size_t)(mm > 0 ? mm : 1), 1);
    if (!W || !V || !ok) { free(W); free(V); free(ok); return 0; }
    for (long j = 0; j < nn; j++)
        for (long i = 0; i < mm; i++) W[i + j * mm] = alto ? A[i + j * lda] : ccj(A[j + i * lda]);
    info = svd_jacobi_alto(mm, nn, W, s, V);
    double tol = s[0] * EPSD * (double)mm;
    for (long j = 0; j < nn; j++) {
        if (s[j] > tol && s[j] > SFMIN) { ok[j] = 1; lz_scal(mm, CM(1 / s[j], 0), &W[j * mm], 1); }
        else ok[j] = 0;
    }
    /* BU = W (mm x nn, colunas ortonormais), BV = V (nn x nn): B = BU S BV^H */
    if (alto) {
        if (U) {
            for (long j = 0; j < ucols; j++) for (long i = 0; i < m; i++) U[i + j * ldu] = j < nn ? W[i + j * mm] : 0;
            svd_completa(m, ucols, U, ldu, ok, nn);
        }
        if (VH) {
            /* V é unitária; só as linhas pedidas */
            for (long i = 0; i < vrows; i++) for (long j = 0; j < n; j++) VH[i + j * ldvh] = ccj(V[j + i * nn]);
        }
    } else {
        /* A = BV S BU^H: U_A = BV (m x m), VH_A = BU^H */
        if (U) for (long j = 0; j < ucols; j++) for (long i = 0; i < m; i++) U[i + j * ldu] = V[i + j * nn];
        if (VH) {
            cd *T = zal(n * vrows);
            if (T) {
                for (long j = 0; j < vrows; j++) for (long i = 0; i < n; i++) T[i + j * n] = j < nn ? W[i + j * mm] : 0;
                svd_completa(n, vrows, T, n, ok, nn);
                for (long i = 0; i < vrows; i++) for (long j = 0; j < n; j++) VH[i + j * ldvh] = ccj(T[j + i * n]);
                free(T);
            }
        }
    }
    free(W); free(V); free(ok);
    return info;
}
