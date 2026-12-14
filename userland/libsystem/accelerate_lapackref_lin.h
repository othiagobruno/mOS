/*
 * mOS — LAPACK (accelerate_lapackref.c): sistemas lineares. Matrizes cd em ordem de coluna, índices a partir de 0;
 * os vetores de pivôs (long) guardam os valores da referência (a partir de 1, negativos nos blocos 2 x 2).
 * Código original do mOS (MIT).
 */

/* ---------------------------------------------------------------- LU com pivô parcial (xGETRF/xGETF2/xGETRF2) */
static long lin_getrf(long m, long n, cd *A, long lda, long *piv) {
    long info = 0, mn = MIN(m, n);
    for (long j = 0; j < mn; j++) {
        long p = j + ziamax(m - j, &A[j + j * lda], 1);
        piv[j] = p + 1;
        if (!cz(A[p + j * lda])) {
            if (p != j) zswapr(n, &A[j], lda, &A[p], lda);
            if (j < m - 1) {
                cd ajj = A[j + j * lda];
                if (cab(ajj) >= SFMIN) { cd r = cdv(1, ajj); for (long i = j + 1; i < m; i++) A[i + j * lda] = cmul(r, A[i + j * lda]); }
                else for (long i = j + 1; i < m; i++) A[i + j * lda] = cdv(A[i + j * lda], ajj);
            }
        } else if (!info) info = j + 1;
        for (long c = j + 1; c < n; c++) {
            cd t = A[j + c * lda];
            if (cz(t)) continue;
            for (long i = j + 1; i < m; i++) A[i + c * lda] -= cmul(A[i + j * lda], t);
        }
    }
    return info;
}
/* op(A) X = B com o LU de getrf; md 0 = N, 1 = T, 2 = C */
static void lin_getrs(int md, long n, long nrhs, const cd *A, long lda, const long *piv, cd *B, long ldb) {
    if (n <= 0 || nrhs <= 0) return;
    if (md == 0) {
        for (long i = 0; i < n; i++) { long p = piv[i] - 1; if (p != i) zswapr(nrhs, &B[i], ldb, &B[p], ldb); }
        ztrsm_l(0, 0, 1, n, nrhs, A, lda, B, ldb);
        ztrsm_l(1, 0, 0, n, nrhs, A, lda, B, ldb);
    } else {
        ztrsm_l(1, md, 0, n, nrhs, A, lda, B, ldb);
        ztrsm_l(0, md, 1, n, nrhs, A, lda, B, ldb);
        for (long i = n - 1; i >= 0; i--) { long p = piv[i] - 1; if (p != i) zswapr(nrhs, &B[i], ldb, &B[p], ldb); }
    }
}
/* inversa a partir do LU (xGETRI): resolve A X = I */
static long lin_getri(long n, cd *A, long lda, const long *piv) {
    for (long i = 0; i < n; i++) if (cz(A[i + i * lda])) return i + 1;
    cd *X = zal(n * n);
    if (!X) return 0;
    for (long i = 0; i < n; i++) X[i + i * n] = 1;
    lin_getrs(0, n, n, A, lda, piv, X, n);
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) A[i + j * lda] = X[i + j * n];
    free(X);
    return 0;
}

/* ---------------------------------------------------------------- Cholesky (xPOTRF/xPOTF2/xPOTRF2) */
static long lin_potrf(int up, long n, cd *A, long lda) {
    for (long j = 0; j < n; j++) {
        double ajj = CR(A[j + j * lda]);
        for (long k = 0; k < j; k++) {
            cd v = up ? A[k + j * lda] : A[j + k * lda];
            ajj -= CR(v) * CR(v) + CI(v) * CI(v);
        }
        if (ajj <= 0 || ajj != ajj) { A[j + j * lda] = ajj; return j + 1; }
        ajj = sqrt(ajj);
        A[j + j * lda] = ajj;
        for (long i = j + 1; i < n; i++) {
            cd s;
            if (up) {
                s = A[j + i * lda];
                for (long k = 0; k < j; k++) s -= cmul(ccj(A[k + j * lda]), A[k + i * lda]);
                A[j + i * lda] = csc(1 / ajj, s);
            } else {
                s = A[i + j * lda];
                for (long k = 0; k < j; k++) s -= cmul(A[i + k * lda], ccj(A[j + k * lda]));
                A[i + j * lda] = csc(1 / ajj, s);
            }
        }
    }
    return 0;
}
static void lin_potrs(int up, long n, long nrhs, const cd *A, long lda, cd *B, long ldb) {
    if (up) { ztrsm_l(1, 2, 0, n, nrhs, A, lda, B, ldb); ztrsm_l(1, 0, 0, n, nrhs, A, lda, B, ldb); }
    else { ztrsm_l(0, 0, 0, n, nrhs, A, lda, B, ldb); ztrsm_l(0, 2, 0, n, nrhs, A, lda, B, ldb); }
}
/* inversa de triangular no lugar (xTRTRI/xTRTI2) */
static long lin_trtri(int up, int unit, long n, cd *A, long lda) {
    if (!unit) for (long i = 0; i < n; i++) if (cz(A[i + i * lda])) return i + 1;
    if (up) {
        for (long j = 0; j < n; j++) {
            cd ajj;
            if (!unit) { A[j + j * lda] = cdv(1, A[j + j * lda]); ajj = -A[j + j * lda]; } else ajj = -1;
            /* x = T(0:j-1, 0:j-1)^-1 (já invertida) * A(0:j-1, j) */
            for (long i = 0; i < j; i++) {
                cd s = unit ? A[i + j * lda] : cmul(A[i + i * lda], A[i + j * lda]);
                for (long l = i + 1; l < j; l++) s += cmul(A[i + l * lda], A[l + j * lda]);
                A[i + j * lda] = s;
            }
            for (long i = 0; i < j; i++) A[i + j * lda] = cmul(A[i + j * lda], ajj);
        }
    } else {
        for (long j = n - 1; j >= 0; j--) {
            cd ajj;
            if (!unit) { A[j + j * lda] = cdv(1, A[j + j * lda]); ajj = -A[j + j * lda]; } else ajj = -1;
            for (long i = n - 1; i > j; i--) {
                cd s = unit ? A[i + j * lda] : cmul(A[i + i * lda], A[i + j * lda]);
                for (long l = j + 1; l < i; l++) s += cmul(A[i + l * lda], A[l + j * lda]);
                A[i + j * lda] = s;
            }
            for (long i = j + 1; i < n; i++) A[i + j * lda] = cmul(A[i + j * lda], ajj);
        }
    }
    return 0;
}
/* U U^H (up) ou L^H L, no triângulo (xLAUUM/xLAUU2) */
static void lin_lauum(int up, long n, cd *A, long lda) {
    cd *R = zal(n * n);
    if (!R) return;
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) {
            cd s = 0;
            if (up) for (long k = j; k < n; k++) s += cmul(A[i + k * lda], ccj(A[j + k * lda]));
            else for (long k = i; k < n; k++) s += cmul(ccj(A[k + i * lda]), A[k + j * lda]);
            R[i + j * n] = s;
        }
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) A[i + j * lda] = R[i + j * n];
    free(R);
}
static long lin_potri(int up, long n, cd *A, long lda) {
    long info = lin_trtri(up, 0, n, A, lda);
    if (info) return info;
    lin_lauum(up, n, A, lda);
    return 0;
}

/* ---------------------------------------------------------------- condição (exata) */
/* rcond = 1 / (anorm * |inv(A)|) na norma nk (1 ou infinito) */
static double rc_of(int nk, long n, const cd *Ainv, long ld, double anorm) {
    if (n == 0) return 1;
    if (anorm == 0) return 0;
    double ai = nrm_full(nk, n, n, Ainv, ld);
    if (ai == 0 || ai != ai) return 0;
    return (1 / anorm) / ai;
}

/* ---------------------------------------------------------------- equilíbrio (xGEEQU/xGEEQUB/xPOEQU/xLAQGE/xLAQSY) */
static long lin_geequ(long m, long n, const cd *A, long lda, double *r, double *c, double *rowcnd, double *colcnd,
                      double *amax, int pot2, int flt) {
    double smlnum = la_lamch("S", flt), bignum = 1 / smlnum, rcmin, rcmax;
    *rowcnd = *colcnd = 0; *amax = 0;
    if (m == 0 || n == 0) { *rowcnd = 1; *colcnd = 1; return 0; }
    for (long i = 0; i < m; i++) r[i] = 0;
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) r[i] = MAX(r[i], cab1(A[i + j * lda]));
    if (pot2) for (long i = 0; i < m; i++) if (r[i] > 0) r[i] = pow(2, floor(log(r[i]) / log(2.0)));
    rcmin = bignum; rcmax = 0;
    for (long i = 0; i < m; i++) { rcmax = MAX(rcmax, r[i]); rcmin = MIN(rcmin, r[i]); }
    *amax = rcmax;
    if (rcmin == 0) { for (long i = 0; i < m; i++) if (r[i] == 0) return i + 1; }
    for (long i = 0; i < m; i++) r[i] = 1 / MIN(MAX(r[i], smlnum), bignum);
    *rowcnd = MAX(rcmin, smlnum) / MIN(rcmax, bignum);
    for (long j = 0; j < n; j++) c[j] = 0;
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) c[j] = MAX(c[j], cab1(A[i + j * lda]) * r[i]);
    if (pot2) for (long j = 0; j < n; j++) if (c[j] > 0) c[j] = pow(2, floor(log(c[j]) / log(2.0)));
    rcmin = bignum; rcmax = 0;
    for (long j = 0; j < n; j++) { rcmin = MIN(rcmin, c[j]); rcmax = MAX(rcmax, c[j]); }
    if (rcmin == 0) { for (long j = 0; j < n; j++) if (c[j] == 0) return m + j + 1; }
    for (long j = 0; j < n; j++) c[j] = 1 / MIN(MAX(c[j], smlnum), bignum);
    *colcnd = MAX(rcmin, smlnum) / MIN(rcmax, bignum);
    return 0;
}
/* equed: 'N', 'R', 'C' ou 'B' */
static char lin_laqge(long m, long n, cd *A, long lda, const double *r, const double *c, double rowcnd, double colcnd,
                      double amax, int flt) {
    const double thresh = 0.1;
    double small = la_lamch("S", flt) / la_lamch("P", flt), large = 1 / small;
    if (m <= 0 || n <= 0) return 'N';
    if (rowcnd >= thresh && amax >= small && amax <= large) {
        if (colcnd >= thresh) return 'N';
        for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * lda] = csc(c[j], A[i + j * lda]);
        return 'C';
    }
    if (colcnd >= thresh) {
        for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * lda] = csc(r[i], A[i + j * lda]);
        return 'R';
    }
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) A[i + j * lda] = csc(r[i] * c[j], A[i + j * lda]);
    return 'B';
}
static long lin_poequ(long n, const cd *A, long lda, double *s, double *scond, double *amax, int pot2) {
    *scond = 0; *amax = 0;
    if (n == 0) { *scond = 1; return 0; }
    double smin = CR(A[0]);
    for (long i = 0; i < n; i++) { s[i] = CR(A[i + i * lda]); smin = MIN(smin, s[i]); *amax = MAX(*amax, s[i]); }
    if (smin <= 0) { for (long i = 0; i < n; i++) if (s[i] <= 0) return i + 1; }
    for (long i = 0; i < n; i++) {
        s[i] = 1 / sqrt(s[i]);
        if (pot2) s[i] = pow(2, floor(log(s[i]) / log(2.0)));
    }
    *scond = sqrt(smin) / sqrt(*amax);
    return 0;
}
static char lin_laqsy(int up, long n, cd *A, long lda, const double *s, double scond, double amax, int flt) {
    const double thresh = 0.1;
    double small = la_lamch("S", flt) / la_lamch("P", flt), large = 1 / small;
    if (n <= 0) return 'N';
    if (scond >= thresh && amax >= small && amax <= large) return 'N';
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) A[i + j * lda] = csc(s[i] * s[j], A[i + j * lda]);
    return 'Y';
}

/* ---------------------------------------------------------------- banda geral (xGBTRF/xGBTF2/xGBTRS) */
/* AB com ldab >= 2 kl + ku + 1: A(i, j) em AB(kl + ku + i - j, j); os multiplicadores de L ficam abaixo, como na
 * referência (as trocas não voltam às colunas já fatoradas) */
static long lin_gbtrf(long m, long n, long kl, long ku, cd *AB, long ldab, long *piv) {
    long kv = ku + kl, info = 0, ju = 0, mn = MIN(m, n);
#define BA(i, j) AB[kv + (i) - (j) + (long)(j) * ldab]
    /* zera o espaço de preenchimento */
    for (long j = ku + 1; j < MIN(kv, n); j++) for (long i = kv - j; i < kl; i++) AB[i + j * ldab] = 0;
    for (long j = 0; j < mn; j++) {
        if (j + kv < n) for (long i = 0; i < kl; i++) AB[i + (j + kv) * ldab] = 0;
        long km = MIN(kl, m - 1 - j);
        long jp = ziamax(km + 1, &BA(j, j), 1);
        piv[j] = jp + j + 1;
        if (!cz(BA(j + jp, j))) {
            ju = MAX(ju, MIN(j + ku + jp, n - 1));
            if (jp != 0) for (long c = j; c <= ju; c++) { cd t = BA(j + jp, c); BA(j + jp, c) = BA(j, c); BA(j, c) = t; }
            if (km > 0) {
                cd r = cdv(1, BA(j, j));
                for (long i = 1; i <= km; i++) BA(j + i, j) = cmul(r, BA(j + i, j));
                for (long c = j + 1; c <= ju; c++) {
                    cd t = BA(j, c);
                    if (cz(t)) continue;
                    for (long i = 1; i <= km; i++) BA(j + i, c) -= cmul(BA(j + i, j), t);
                }
            }
        } else if (!info) info = j + 1;
    }
#undef BA
    return info;
}
static void lin_gbtrs(int md, long n, long kl, long ku, long nrhs, const cd *AB, long ldab, const long *piv, cd *B, long ldb) {
    long kv = kl + ku;
#define BA(i, j) AB[kv + (i) - (j) + (long)(j) * ldab]
    if (n <= 0 || nrhs <= 0) return;
    if (md == 0) {
        if (kl > 0)
            for (long j = 0; j < n - 1; j++) {
                long lm = MIN(kl, n - 1 - j), l = piv[j] - 1;
                if (l != j) zswapr(nrhs, &B[l], ldb, &B[j], ldb);
                for (long c = 0; c < nrhs; c++) {
                    cd t = B[j + c * ldb];
                    for (long i = 1; i <= lm; i++) B[j + i + c * ldb] -= cmul(BA(j + i, j), t);
                }
            }
        for (long c = 0; c < nrhs; c++)
            for (long i = n - 1; i >= 0; i--) {
                cd s = B[i + c * ldb];
                for (long l = i + 1; l <= MIN(n - 1, i + kv); l++) s -= cmul(BA(i, l), B[l + c * ldb]);
                B[i + c * ldb] = cdv(s, BA(i, i));
            }
    } else {
        for (long c = 0; c < nrhs; c++)
            for (long i = 0; i < n; i++) {
                cd s = B[i + c * ldb];
                for (long l = MAX(0, i - kv); l < i; l++) { cd u = BA(l, i); if (md == 2) u = ccj(u); s -= cmul(u, B[l + c * ldb]); }
                cd d = BA(i, i); if (md == 2) d = ccj(d);
                B[i + c * ldb] = cdv(s, d);
            }
        if (kl > 0)
            for (long j = n - 2; j >= 0; j--) {
                long lm = MIN(kl, n - 1 - j), l = piv[j] - 1;
                for (long c = 0; c < nrhs; c++) {
                    cd s = 0;
                    for (long i = 1; i <= lm; i++) { cd v = BA(j + i, j); if (md == 2) v = ccj(v); s += cmul(v, B[j + i + c * ldb]); }
                    B[j + c * ldb] -= s;
                }
                if (l != j) zswapr(nrhs, &B[l], ldb, &B[j], ldb);
            }
    }
#undef BA
}

/* ---------------------------------------------------------------- banda positiva definida (xPBTRF/xPBTF2/xPBTRS) */
/* up: A(i, j) em AB(kd + i - j, j) para i <= j; lo: AB(i - j, j) para i >= j */
static inline cd *pb_at(cd *AB, long ldab, long kd, int up, long i, long j) {
    return up ? &AB[kd + i - j + j * ldab] : &AB[i - j + j * ldab];
}
static long lin_pbtrf(int up, long n, long kd, cd *AB, long ldab) {
    for (long j = 0; j < n; j++) {
        cd *d = pb_at(AB, ldab, kd, up, j, j);
        double ajj = CR(*d);
        if (ajj <= 0 || ajj != ajj) { *d = ajj; return j + 1; }
        ajj = sqrt(ajj); *d = ajj;
        long kn = MIN(kd, n - 1 - j);
        if (up) {
            for (long l = 1; l <= kn; l++) { cd *u = pb_at(AB, ldab, kd, 1, j, j + l); *u = csc(1 / ajj, *u); }
            for (long a = 1; a <= kn; a++)
                for (long b = a; b <= kn; b++) {
                    cd *t = pb_at(AB, ldab, kd, 1, j + a, j + b);
                    *t -= cmul(ccj(*pb_at(AB, ldab, kd, 1, j, j + a)), *pb_at(AB, ldab, kd, 1, j, j + b));
                }
        } else {
            for (long l = 1; l <= kn; l++) { cd *u = pb_at(AB, ldab, kd, 0, j + l, j); *u = csc(1 / ajj, *u); }
            for (long b = 1; b <= kn; b++)
                for (long a = b; a <= kn; a++) {
                    cd *t = pb_at(AB, ldab, kd, 0, j + a, j + b);
                    *t -= cmul(*pb_at(AB, ldab, kd, 0, j + a, j), ccj(*pb_at(AB, ldab, kd, 0, j + b, j)));
                }
        }
        for (long a = 1; a <= kn; a++) { cd *t = pb_at(AB, ldab, kd, up, j + a, j + a); *t = CM(CR(*t), 0); }
    }
    return 0;
}
static void lin_pbtrs(int up, long n, long kd, long nrhs, cd *AB, long ldab, cd *B, long ldb) {
    for (long c = 0; c < nrhs; c++) {
        cd *b = &B[c * ldb];
        /* up: U^H y = b, U x = y; lo: L y = b, L^H x = y */
        for (long i = 0; i < n; i++) {
            cd s = b[i];
            for (long l = MAX(0, i - kd); l < i; l++) s -= cmul(up ? ccj(*pb_at(AB, ldab, kd, 1, l, i)) : *pb_at(AB, ldab, kd, 0, i, l), b[l]);
            b[i] = csc(1 / CR(*pb_at(AB, ldab, kd, up, i, i)), s);
        }
        for (long i = n - 1; i >= 0; i--) {
            cd s = b[i];
            for (long l = i + 1; l <= MIN(n - 1, i + kd); l++) s -= cmul(up ? *pb_at(AB, ldab, kd, 1, i, l) : ccj(*pb_at(AB, ldab, kd, 0, l, i)), b[l]);
            b[i] = csc(1 / CR(*pb_at(AB, ldab, kd, up, i, i)), s);
        }
    }
}

/* ---------------------------------------------------------------- tridiagonal positiva definida (xPTTRF/xPTTRS) */
/* A = L D L^H: d real (n), e (n-1) vira o subdiagonal de L */
static long lin_pttrf(long n, double *d, cd *e) {
    for (long i = 0; i < n - 1; i++) {
        if (d[i] <= 0 || d[i] != d[i]) return i + 1;
        cd ei = e[i];
        e[i] = csc(1 / d[i], ei);
        d[i + 1] -= CR(e[i]) * CR(ei) + CI(e[i]) * CI(ei);
    }
    if (n > 0 && (d[n - 1] <= 0 || d[n - 1] != d[n - 1])) return n;
    return 0;
}
/* cje: e é o superdiagonal de U (A = U^H D U), então L tem conj(e) */
static void lin_pttrs(long n, long nrhs, const double *d, const cd *e, int cje, cd *B, long ldb) {
    for (long c = 0; c < nrhs; c++) {
        cd *b = &B[c * ldb];
        for (long i = 1; i < n; i++) { cd l = cje ? ccj(e[i - 1]) : e[i - 1]; b[i] -= cmul(l, b[i - 1]); }
        for (long i = 0; i < n; i++) b[i] = csc(1 / d[i], b[i]);
        for (long i = n - 2; i >= 0; i--) { cd l = cje ? ccj(e[i]) : e[i]; b[i] -= cmul(ccj(l), b[i + 1]); }
    }
}

/* ---------------------------------------------------------------- tridiagonal geral (xGTTRF/xGTTRS) */
static long lin_gttrf(long n, cd *dl, cd *d, cd *du, cd *du2, long *piv) {
    long info = 0;
    for (long i = 0; i < n; i++) piv[i] = i + 1;
    for (long i = 0; i < n - 2; i++) du2[i] = 0;
    for (long i = 0; i < n - 1; i++) {
        if (cab1(d[i]) >= cab1(dl[i])) {
            if (!cz(d[i])) { cd f = cdv(dl[i], d[i]); dl[i] = f; d[i + 1] -= cmul(f, du[i]); }
        } else {
            cd f = cdv(d[i], dl[i]);
            d[i] = dl[i]; dl[i] = f;
            cd t = du[i]; du[i] = d[i + 1]; d[i + 1] = t - cmul(f, d[i + 1]);
            if (i < n - 2) { du2[i] = du[i + 1]; du[i + 1] = cmul(-f, du[i + 1]); }
            piv[i] = i + 2;
        }
    }
    for (long i = 0; i < n; i++) if (cz(d[i])) { info = i + 1; break; }
    return info;
}
static void lin_gttrs(int md, long n, long nrhs, const cd *dl, const cd *d, const cd *du, const cd *du2,
                      const long *piv, cd *B, long ldb) {
#define CJ_(x) (md == 2 ? ccj(x) : (x))
    for (long c = 0; c < nrhs; c++) {
        cd *b = &B[c * ldb];
        if (md == 0) {
            for (long i = 0; i < n - 1; i++) {
                if (piv[i] == i + 1) b[i + 1] -= cmul(dl[i], b[i]);
                else { cd t = b[i]; b[i] = b[i + 1]; b[i + 1] = t - cmul(dl[i], b[i]); }
            }
            if (n > 0) b[n - 1] = cdv(b[n - 1], d[n - 1]);
            if (n > 1) b[n - 2] = cdv(b[n - 2] - cmul(du[n - 2], b[n - 1]), d[n - 2]);
            for (long i = n - 3; i >= 0; i--) b[i] = cdv(b[i] - cmul(du[i], b[i + 1]) - cmul(du2[i], b[i + 2]), d[i]);
        } else {
            if (n > 0) b[0] = cdv(b[0], CJ_(d[0]));
            if (n > 1) b[1] = cdv(b[1] - cmul(CJ_(du[0]), b[0]), CJ_(d[1]));
            for (long i = 2; i < n; i++)
                b[i] = cdv(b[i] - cmul(CJ_(du[i - 1]), b[i - 1]) - cmul(CJ_(du2[i - 2]), b[i - 2]), CJ_(d[i]));
            for (long i = n - 2; i >= 0; i--) {
                if (piv[i] == i + 1) b[i] -= cmul(CJ_(dl[i]), b[i + 1]);
                else { cd t = b[i + 1]; b[i + 1] = b[i] - cmul(CJ_(dl[i]), t); b[i] = t; }
            }
        }
    }
#undef CJ_
}

/* ---------------------------------------------------------------- simétrica indefinida (Bunch-Kaufman) */
/* xSYTF2 (herm = 0, simétrica real ou complexa) e xHETF2 (herm = 1). A em ld lda, índices da referência
 * convertidos para 0. piv: k+1 (1 x 1) ou -(kp+1) nas duas posições do bloco 2 x 2. */
static double bk_abs(cd a, int herm) { (void)herm; return cab1(a); }
static long lin_sytf2(int up, long n, cd *A, long lda, long *piv, int herm) {
    const double alpha = (1 + sqrt(17.0)) / 8;
    long info = 0;
#define X(i, j) A[(long)(i) + (long)(j) * lda]
#define DG(v) (herm ? fabs(CR(v)) : cab1(v))
#define CJH(v) (herm ? ccj(v) : (v))
    if (up) {
        long k = n - 1;
        while (k >= 0) {
            long kstep = 1, kp, imax = 0;
            double absakk = DG(X(k, k)), colmax = 0, rowmax;
            if (k > 0) { imax = ziamax(k, &X(0, k), 1); colmax = bk_abs(X(imax, k), herm); }
            if (MAX(absakk, colmax) == 0 || absakk != absakk) {
                if (!info) info = k + 1;
                kp = k;
                if (herm) X(k, k) = CM(CR(X(k, k)), 0);
            } else {
                if (absakk >= alpha * colmax) kp = k;
                else {
                    long jmax = imax + 1 + ziamax(k - imax, &X(imax, imax + 1), lda);
                    rowmax = bk_abs(X(imax, jmax), herm);
                    if (imax > 0) { jmax = ziamax(imax, &X(0, imax), 1); rowmax = MAX(rowmax, bk_abs(X(jmax, imax), herm)); }
                    if (absakk >= alpha * colmax * (colmax / rowmax)) kp = k;
                    else if (DG(X(imax, imax)) >= alpha * rowmax) kp = imax;
                    else { kp = imax; kstep = 2; }
                }
                long kk = k - kstep + 1;
                if (kp != kk) {
                    zswapr(kp, &X(0, kk), 1, &X(0, kp), 1);
                    for (long j = kp + 1; j < kk; j++) { cd t = CJH(X(j, kk)); X(j, kk) = CJH(X(kp, j)); X(kp, j) = t; }
                    if (herm) X(kp, kk) = ccj(X(kp, kk));
                    cd t = X(kk, kk); X(kk, kk) = X(kp, kp); X(kp, kp) = t;
                    if (herm) { X(kk, kk) = CM(CR(X(kk, kk)), 0); X(kp, kp) = CM(CR(X(kp, kp)), 0); }
                    if (kstep == 2) {
                        if (herm) X(k, k) = CM(CR(X(k, k)), 0);
                        t = X(k - 1, k); X(k - 1, k) = X(kp, k); X(kp, k) = t;
                    }
                } else if (herm) {
                    X(k, k) = CM(CR(X(k, k)), 0);
                    if (kstep == 2) X(k - 1, k - 1) = CM(CR(X(k - 1, k - 1)), 0);
                }
                if (kstep == 1) {
                    cd r1 = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                    for (long j = 0; j < k; j++) {
                        cd t = cmul(r1, CJH(X(j, k)));
                        for (long i = 0; i <= j; i++) X(i, j) -= cmul(X(i, k), t);
                        if (herm) X(j, j) = CM(CR(X(j, j)), 0);
                    }
                    for (long i = 0; i < k; i++) X(i, k) = cmul(r1, X(i, k));
                } else if (k > 1) {
                    if (herm) {
                        double d = la_lapy2(CR(X(k - 1, k)), CI(X(k - 1, k)));
                        double d22 = CR(X(k - 1, k - 1)) / d, d11 = CR(X(k, k)) / d, tt = 1 / (d11 * d22 - 1);
                        cd d12 = csc(1 / d, X(k - 1, k));
                        d = tt / d;
                        for (long j = k - 2; j >= 0; j--) {
                            cd wkm1 = csc(d, csc(d11, X(j, k - 1)) - cmul(ccj(d12), X(j, k)));
                            cd wk = csc(d, csc(d22, X(j, k)) - cmul(d12, X(j, k - 1)));
                            for (long i = j; i >= 0; i--) X(i, j) -= cmul(X(i, k), ccj(wk)) + cmul(X(i, k - 1), ccj(wkm1));
                            X(j, k) = wk; X(j, k - 1) = wkm1;
                            X(j, j) = CM(CR(X(j, j)), 0);
                        }
                    } else {
                        cd d12 = X(k - 1, k), d22 = cdv(X(k - 1, k - 1), d12), d11 = cdv(X(k, k), d12);
                        cd t = cdv(1, cmul(d11, d22) - 1);
                        d12 = cdv(t, d12);
                        for (long j = k - 2; j >= 0; j--) {
                            cd wkm1 = cmul(d12, cmul(d11, X(j, k - 1)) - X(j, k));
                            cd wk = cmul(d12, cmul(d22, X(j, k)) - X(j, k - 1));
                            for (long i = j; i >= 0; i--) X(i, j) -= cmul(X(i, k), wk) + cmul(X(i, k - 1), wkm1);
                            X(j, k) = wk; X(j, k - 1) = wkm1;
                        }
                    }
                }
            }
            if (kstep == 1) piv[k] = kp + 1;
            else { piv[k] = -(kp + 1); piv[k - 1] = -(kp + 1); }
            k -= kstep;
        }
    } else {
        long k = 0;
        while (k < n) {
            long kstep = 1, kp, imax = 0;
            double absakk = DG(X(k, k)), colmax = 0, rowmax;
            if (k < n - 1) { imax = k + 1 + ziamax(n - k - 1, &X(k + 1, k), 1); colmax = bk_abs(X(imax, k), herm); }
            if (MAX(absakk, colmax) == 0 || absakk != absakk) {
                if (!info) info = k + 1;
                kp = k;
                if (herm) X(k, k) = CM(CR(X(k, k)), 0);
            } else {
                if (absakk >= alpha * colmax) kp = k;
                else {
                    long jmax = k + ziamax(imax - k, &X(imax, k), lda);
                    rowmax = bk_abs(X(imax, jmax), herm);
                    if (imax < n - 1) { jmax = imax + 1 + ziamax(n - imax - 1, &X(imax + 1, imax), 1); rowmax = MAX(rowmax, bk_abs(X(jmax, imax), herm)); }
                    if (absakk >= alpha * colmax * (colmax / rowmax)) kp = k;
                    else if (DG(X(imax, imax)) >= alpha * rowmax) kp = imax;
                    else { kp = imax; kstep = 2; }
                }
                long kk = k + kstep - 1;
                if (kp != kk) {
                    if (kp < n - 1) zswapr(n - kp - 1, &X(kp + 1, kk), 1, &X(kp + 1, kp), 1);
                    for (long j = kk + 1; j < kp; j++) { cd t = CJH(X(j, kk)); X(j, kk) = CJH(X(kp, j)); X(kp, j) = t; }
                    if (herm) X(kp, kk) = ccj(X(kp, kk));
                    cd t = X(kk, kk); X(kk, kk) = X(kp, kp); X(kp, kp) = t;
                    if (herm) { X(kk, kk) = CM(CR(X(kk, kk)), 0); X(kp, kp) = CM(CR(X(kp, kp)), 0); }
                    if (kstep == 2) {
                        if (herm) X(k, k) = CM(CR(X(k, k)), 0);
                        t = X(k + 1, k); X(k + 1, k) = X(kp, k); X(kp, k) = t;
                    }
                } else if (herm) {
                    X(k, k) = CM(CR(X(k, k)), 0);
                    if (kstep == 2) X(k + 1, k + 1) = CM(CR(X(k + 1, k + 1)), 0);
                }
                if (kstep == 1) {
                    if (k < n - 1) {
                        cd r1 = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                        for (long j = k + 1; j < n; j++) {
                            cd t = cmul(r1, CJH(X(j, k)));
                            for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), t);
                            if (herm) X(j, j) = CM(CR(X(j, j)), 0);
                        }
                        for (long i = k + 1; i < n; i++) X(i, k) = cmul(r1, X(i, k));
                    }
                } else if (k < n - 2) {
                    if (herm) {
                        double d = la_lapy2(CR(X(k + 1, k)), CI(X(k + 1, k)));
                        double d11 = CR(X(k + 1, k + 1)) / d, d22 = CR(X(k, k)) / d, tt = 1 / (d11 * d22 - 1);
                        cd d21 = csc(1 / d, X(k + 1, k));
                        d = tt / d;
                        for (long j = k + 2; j < n; j++) {
                            cd wk = csc(d, csc(d11, X(j, k)) - cmul(d21, X(j, k + 1)));
                            cd wkp1 = csc(d, csc(d22, X(j, k + 1)) - cmul(ccj(d21), X(j, k)));
                            for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), ccj(wk)) + cmul(X(i, k + 1), ccj(wkp1));
                            X(j, k) = wk; X(j, k + 1) = wkp1;
                            X(j, j) = CM(CR(X(j, j)), 0);
                        }
                    } else {
                        cd d21 = X(k + 1, k), d11 = cdv(X(k + 1, k + 1), d21), d22 = cdv(X(k, k), d21);
                        cd t = cdv(1, cmul(d11, d22) - 1);
                        d21 = cdv(t, d21);
                        for (long j = k + 2; j < n; j++) {
                            cd wk = cmul(d21, cmul(d11, X(j, k)) - X(j, k + 1));
                            cd wkp1 = cmul(d21, cmul(d22, X(j, k + 1)) - X(j, k));
                            for (long i = j; i < n; i++) X(i, j) -= cmul(X(i, k), wk) + cmul(X(i, k + 1), wkp1);
                            X(j, k) = wk; X(j, k + 1) = wkp1;
                        }
                    }
                }
            }
            if (kstep == 1) piv[k] = kp + 1;
            else { piv[k] = -(kp + 1); piv[k + 1] = -(kp + 1); }
            k += kstep;
        }
    }
    return info;
}
/* resolve A X = B com o fator de lin_sytf2 (xSYTRS/xHETRS) */
static void lin_sytrs(int up, long n, long nrhs, const cd *A, long lda, const long *piv, cd *B, long ldb, int herm) {
#define BB(i, j) B[(long)(i) + (long)(j) * ldb]
    if (up) {
        long k = n - 1;
        while (k >= 0) {
            if (piv[k] > 0) {
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                for (long c = 0; c < nrhs; c++) { cd t = BB(k, c); for (long i = 0; i < k; i++) BB(i, c) -= cmul(X(i, k), t); }
                cd r = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                for (long c = 0; c < nrhs; c++) BB(k, c) = cmul(r, BB(k, c));
                k--;
            } else {
                long kp = -piv[k] - 1;
                if (kp != k - 1) zswapr(nrhs, &BB(k - 1, 0), ldb, &BB(kp, 0), ldb);
                for (long c = 0; c < nrhs; c++) {
                    cd t1 = BB(k, c), t2 = BB(k - 1, c);
                    for (long i = 0; i < k - 1; i++) BB(i, c) -= cmul(X(i, k), t1) + cmul(X(i, k - 1), t2);
                }
                cd akm1k = X(k - 1, k), akm1 = cdv(X(k - 1, k - 1), akm1k), ak = cdv(X(k, k), CJH(akm1k));
                cd denom = cmul(akm1, ak) - 1;
                for (long c = 0; c < nrhs; c++) {
                    cd bkm1 = cdv(BB(k - 1, c), akm1k), bk = cdv(BB(k, c), CJH(akm1k));
                    BB(k - 1, c) = cdv(cmul(ak, bkm1) - bk, denom);
                    BB(k, c) = cdv(cmul(akm1, bk) - bkm1, denom);
                }
                k -= 2;
            }
        }
        k = 0;
        while (k < n) {
            if (piv[k] > 0) {
                for (long c = 0; c < nrhs; c++) { cd s = 0; for (long i = 0; i < k; i++) s += cmul(CJH(X(i, k)), BB(i, c)); BB(k, c) -= s; }
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                k++;
            } else {
                for (long c = 0; c < nrhs; c++) {
                    cd s1 = 0, s2 = 0;
                    for (long i = 0; i < k; i++) { s1 += cmul(CJH(X(i, k)), BB(i, c)); s2 += cmul(CJH(X(i, k + 1)), BB(i, c)); }
                    BB(k, c) -= s1; BB(k + 1, c) -= s2;
                }
                long kp = -piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                k += 2;
            }
        }
    } else {
        long k = 0;
        while (k < n) {
            if (piv[k] > 0) {
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                for (long c = 0; c < nrhs; c++) { cd t = BB(k, c); for (long i = k + 1; i < n; i++) BB(i, c) -= cmul(X(i, k), t); }
                cd r = herm ? CM(1 / CR(X(k, k)), 0) : cdv(1, X(k, k));
                for (long c = 0; c < nrhs; c++) BB(k, c) = cmul(r, BB(k, c));
                k++;
            } else {
                long kp = -piv[k] - 1;
                if (kp != k + 1) zswapr(nrhs, &BB(k + 1, 0), ldb, &BB(kp, 0), ldb);
                for (long c = 0; c < nrhs; c++) {
                    cd t1 = BB(k, c), t2 = BB(k + 1, c);
                    for (long i = k + 2; i < n; i++) BB(i, c) -= cmul(X(i, k), t1) + cmul(X(i, k + 1), t2);
                }
                cd akm1k = X(k + 1, k), akm1 = cdv(X(k, k), CJH(akm1k)), ak = cdv(X(k + 1, k + 1), akm1k);
                cd denom = cmul(akm1, ak) - 1;
                for (long c = 0; c < nrhs; c++) {
                    cd bkm1 = cdv(BB(k, c), CJH(akm1k)), bk = cdv(BB(k + 1, c), akm1k);
                    BB(k, c) = cdv(cmul(ak, bkm1) - bk, denom);
                    BB(k + 1, c) = cdv(cmul(akm1, bk) - bkm1, denom);
                }
                k += 2;
            }
        }
        k = n - 1;
        while (k >= 0) {
            if (piv[k] > 0) {
                for (long c = 0; c < nrhs; c++) { cd s = 0; for (long i = k + 1; i < n; i++) s += cmul(CJH(X(i, k)), BB(i, c)); BB(k, c) -= s; }
                long kp = piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                k--;
            } else {
                for (long c = 0; c < nrhs; c++) {
                    cd s1 = 0, s2 = 0;
                    for (long i = k + 1; i < n; i++) { s1 += cmul(CJH(X(i, k)), BB(i, c)); s2 += cmul(CJH(X(i, k - 1)), BB(i, c)); }
                    BB(k, c) -= s1; BB(k - 1, c) -= s2;
                }
                long kp = -piv[k] - 1;
                if (kp != k) zswapr(nrhs, &BB(k, 0), ldb, &BB(kp, 0), ldb);
                k -= 2;
            }
        }
    }
#undef BB
}
/* inversa a partir do fator (xSYTRI/xHETRI): resolve A X = I e devolve o triângulo; info se D é singular */
static long lin_sytri(int up, long n, cd *A, long lda, const long *piv, int herm) {
    for (long k = 0; k < n; k++) if (piv[k] > 0 && cz(X(k, k))) return k + 1;
    cd *Y = zal(n * n);
    if (!Y) return 0;
    for (long i = 0; i < n; i++) Y[i + i * n] = 1;
    lin_sytrs(up, n, n, A, lda, piv, Y, n, herm);
    for (long j = 0; j < n; j++)
        for (long i = (up ? 0 : j); i <= (up ? j : n - 1); i++) X(i, j) = Y[i + j * n];
    if (herm) for (long i = 0; i < n; i++) X(i, i) = CM(CR(X(i, i)), 0);
    free(Y);
    return 0;
}
#undef X
#undef DG
#undef CJH
