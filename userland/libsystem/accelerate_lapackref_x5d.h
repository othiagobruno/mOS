/* mOS — LAPACK genérico (accelerate_lapackref.c), onda 5, parte D: Sylvester generalizado, troca de blocos e
 * drivers do QZ.
 *
 * xLATDF, xTGSY2, xTGSYL, xTGEX2, xTGEXC, xTGSEN, xTGSNA e os drivers xGGEV, xGGEV3, xGEGV, xGGES, xGGES3, xGEGS,
 * xGGESX e xGGEVX, com os passos da referência. Diferenças assumidas:
 *  - xTGSYL resolve o problema inteiro com o xTGSY2 (a referência parte em blocos com o ILAENV; os sistemas
 *    pequenos resolvidos, a ordem e a estimativa de Dif são os mesmos);
 *  - QR/RQ e aplicações de Q sem bloco; xGGHD3 = xGGHRD e xLAQZ0 = laço do xHGEQZ (parte C);
 *  - xLATDF com IJOB = 2 usa a estimativa do xGECON sem o reescalonamento do xLATRS (só muda em sistemas
 *    perto de estourar);
 *  - xGEGV/xGEGS (antigos) passam pelo mesmo núcleo do xGGEV/xGGES, com a escala e os códigos de erro deles.
 */

/* ---------------------------------------------------------------- auxiliares */
/* xLASSQ como o da Apple (algoritmo de Blue, LAPACK 3.10): três acumuladores e escala 1 na faixa média */
static void x5_lassqf(long n, const cd *x, long inc, int cplx, double *scale, double *sumsq, int flt) {
    double tsml = flt ? 0x1p-63 : 0x1p-511, tbig = flt ? 0x1p52 : 0x1p486, ssml = flt ? 0x1p75 : 0x1p537, sbig = flt ? 0x1p-76 : 0x1p-538;
    if (*scale != *scale || *sumsq != *sumsq) return;
    if (*sumsq == 0) *scale = 1;
    if (*scale == 0) { *scale = 1; *sumsq = 0; }
    if (n <= 0) return;
    int notbig = 1;
    double asml = 0, amed = 0, abig = 0;
    for (long i = 0; i < n; i++) {
        double p[2] = {CR(x[i * inc]), CI(x[i * inc])};
        for (int t = 0; t < (cplx ? 2 : 1); t++) {
            double ax = fabs(p[t]);
            if (ax > tbig) { abig += (ax * sbig) * (ax * sbig); notbig = 0; }
            else if (ax < tsml) { if (notbig) asml += (ax * ssml) * (ax * ssml); }
            else amed += ax * ax;
        }
    }
    if (*sumsq > 0) {
        double ax = *scale * sqrt(*sumsq);
        if (ax > tbig) {
            if (*scale > 1) { *scale *= sbig; abig += *scale * (*scale * *sumsq); }
            else abig += *scale * (*scale * (sbig * (sbig * *sumsq)));
        } else if (ax < tsml) {
            if (notbig) {
                if (*scale < 1) { *scale *= ssml; asml += *scale * (*scale * *sumsq); }
                else asml += *scale * (*scale * (ssml * (ssml * *sumsq)));
            }
        } else amed += *scale * (*scale * *sumsq);
    }
    if (abig > 0) {
        if (amed > 0 || amed != amed) abig += (amed * sbig) * sbig;
        *scale = 1 / sbig; *sumsq = abig;
    } else if (asml > 0) {
        if (amed > 0 || amed != amed) {
            amed = sqrt(amed); asml = sqrt(asml) / ssml;
            double ymin = asml > amed ? amed : asml, ymax = asml > amed ? asml : amed;
            *scale = 1; *sumsq = ymax * ymax * (1 + (ymin / ymax) * (ymin / ymax));
        } else { *scale = 1 / ssml; *sumsq = asml; }
    } else { *scale = 1; *sumsq = amed; }
}
static void x5_lassq(long n, const cd *x, long inc, int cplx, double *scale, double *ssq) { x5_lassqf(n, x, inc, cplx, scale, ssq, 0); }
static double x5_fro(long m, long n, const cd *A, long lda, int cplx) {
    double s = 0, q = 1;
    for (long j = 0; j < n; j++) x5_lassq(m, &A[j * lda], 1, cplx, &s, &q);
    return s * sqrt(q);
}
/* xLASCL: tipo 'G' cheia, 'U' triangular superior, 'H' Hessenberg superior */
static void x5_lascl(int tipo, double cfrom, double cto, long m, long n, cd *A, long lda) {
    double smlnum = SFMIN, bignum = 1 / smlnum, cfromc = cfrom, ctoc = cto, mul;
    int done;
    if (m <= 0 || n <= 0) return;
    do {
        double cfrom1 = cfromc * smlnum, cto1;
        if (cfrom1 == cfromc) { mul = ctoc / cfromc; done = 1; }
        else {
            cto1 = ctoc / bignum;
            if (cto1 == ctoc) { mul = ctoc; done = 1; cfromc = 1; }
            else if (fabs(cfrom1) > fabs(ctoc) && ctoc != 0) { mul = smlnum; done = 0; cfromc = cfrom1; }
            else if (fabs(cto1) > fabs(cfromc)) { mul = bignum; done = 0; ctoc = cto1; }
            else { mul = ctoc / cfromc; done = 1; if (mul == 1) return; }
        }
        for (long j = 0; j < n; j++) {
            long i1 = tipo == 'U' ? MIN(j + 1, m) : tipo == 'H' ? MIN(j + 2, m) : m;
            for (long i = 0; i < i1; i++) A[i + j * lda] = csc(mul, A[i + j * lda]);
        }
    } while (!done);
}
static void x5_lascl_r(double cfrom, double cto, double *x, long n) {
    cd *z = zal(n);
    if (!z) return;
    for (long i = 0; i < n; i++) z[i] = x[i];
    x5_lascl('G', cfrom, cto, n, 1, z, n);
    for (long i = 0; i < n; i++) x[i] = CR(z[i]);
    free(z);
}
static cd x5_cj(int cplx, cd a) { return cplx ? ccj(a) : a; }

/* ---------------------------------------------------------------- xGETC2 / xGESC2 (pivôs base 0) */
static long x5_getc2(long n, cd *A, long lda, long *ip, long *jp, int flt) {
    double eps = x5_ulp(flt), smlnum = x5_safmin(flt) / eps, smin = 0;
    long r = 0;
    if (n == 1) { ip[0] = jp[0] = 0; if (cab(A[0]) < smlnum) { r = 1; A[0] = smlnum; } return r; }
    for (long i = 0; i < n - 1; i++) {
        double xmax = 0;
        long ipv = i, jpv = i;
        for (long p = i; p < n; p++)
            for (long q = i; q < n; q++)
                if (cab(A[p + q * lda]) >= xmax) { xmax = cab(A[p + q * lda]); ipv = p; jpv = q; }
        if (i == 0) smin = MAX(eps * xmax, smlnum);
        if (ipv != i) zswapr(n, &A[ipv], lda, &A[i], lda);
        ip[i] = ipv;
        if (jpv != i) zswapr(n, &A[jpv * lda], 1, &A[i * lda], 1);
        jp[i] = jpv;
        if (cab(A[i + i * lda]) < smin) { r = i + 1; A[i + i * lda] = smin; }
        for (long j = i + 1; j < n; j++) A[j + i * lda] = cdv(A[j + i * lda], A[i + i * lda]);
        for (long j = i + 1; j < n; j++) for (long l = i + 1; l < n; l++) A[l + j * lda] -= cmul(A[l + i * lda], A[i + j * lda]);
    }
    if (cab(A[(n - 1) * (lda + 1)]) < smin) { r = n; A[(n - 1) * (lda + 1)] = smin; }
    ip[n - 1] = jp[n - 1] = n - 1;
    return r;
}
static void x5_gesc2(int cplx, long n, const cd *A, long lda, cd *b, const long *ip, const long *jp, double *scale, int flt) {
    double smlnum = x5_safmin(flt) / x5_ulp(flt);
    for (long i = 0; i < n - 1; i++) if (ip[i] != i) { cd t = b[i]; b[i] = b[ip[i]]; b[ip[i]] = t; }
    for (long i = 0; i < n - 1; i++) for (long j = i + 1; j < n; j++) b[j] -= cmul(A[j + i * lda], b[i]);
    *scale = 1;
    long im = 0;
    double best = -1;
    for (long i = 0; i < n; i++) { double v = cplx ? cab1(b[i]) : fabs(CR(b[i])); if (v > best) { best = v; im = i; } }
    if (2 * smlnum * cab(b[im]) > cab(A[(n - 1) * (lda + 1)])) {
        double t = 0.5 / cab(b[im]);
        for (long i = 0; i < n; i++) b[i] = csc(t, b[i]);
        *scale *= t;
    }
    for (long i = n - 1; i >= 0; i--) {
        cd t = cdv(1, A[i + i * lda]);
        b[i] = cmul(b[i], t);
        for (long j = i + 1; j < n; j++) b[i] -= cmul(b[j], cmul(A[i + j * lda], t));
    }
    for (long i = n - 2; i >= 0; i--) if (jp[i] != i) { cd t = b[i]; b[i] = b[jp[i]]; b[jp[i]] = t; }
}
/* vetor V final do xLACN2 dentro do xGECON('I') sobre a LU de xGETC2 (L unitária, U) */
static void x5_gecon_v(int cplx, long n, const cd *Z, long ldz, cd *vout) {
    cd *v = zal(n), *x = zal(n);
    long *sg = lal(n), sv[3] = {0, 0, 0};
    double est = 0;
    int kase = 0;
    if (v && x && sg)
        for (int g = 0; g < 100; g++) {
            lacn2_cd(cplx, n, v, x, sg, &est, &kase, sv);
            if (!kase) break;
            if (kase == 2) {
                for (long i = 0; i < n; i++) for (long j = 0; j < i; j++) x[i] -= cmul(Z[i + j * ldz], x[j]);
                for (long i = n - 1; i >= 0; i--) {
                    for (long j = i + 1; j < n; j++) x[i] -= cmul(Z[i + j * ldz], x[j]);
                    x[i] = cdv(x[i], Z[i + i * ldz]);
                }
            } else {
                for (long i = 0; i < n; i++) {
                    for (long j = 0; j < i; j++) x[i] -= cmul(x5_cj(cplx, Z[j + i * ldz]), x[j]);
                    x[i] = cdv(x[i], x5_cj(cplx, Z[i + i * ldz]));
                }
                for (long i = n - 1; i >= 0; i--) for (long j = i + 1; j < n; j++) x[i] -= cmul(x5_cj(cplx, Z[j + i * ldz]), x[j]);
            }
        }
    for (long i = 0; i < n; i++) vout[i] = v ? v[i] : 0;
    free(v); free(x); free(sg);
}

/* ---------------------------------------------------------------- xLATDF */
static void x5_latdf(int cplx, int ijob, long n, const cd *Z, long ldz, cd *rhs, double *rdsum, double *rdscal,
                     const long *ip, const long *jp, int flt) {
    cd *xp = zal(n), *xm = zal(n);
    if (!xp || !xm) { free(xp); free(xm); return; }
    if (ijob != 2) {
        for (long i = 0; i < n - 1; i++) if (ip[i] != i) { cd t = rhs[i]; rhs[i] = rhs[ip[i]]; rhs[ip[i]] = t; }
        cd pmone = -1;
        for (long j = 0; j < n - 1; j++) {
            cd bp = rhs[j] + 1, bm = rhs[j] - 1, s1 = 0, s2 = 0;
            for (long i = j + 1; i < n; i++) { s1 += cmul(x5_cj(cplx, Z[i + j * ldz]), Z[i + j * ldz]); s2 += cmul(x5_cj(cplx, Z[i + j * ldz]), rhs[i]); }
            double splus = (1 + CR(s1)) * CR(rhs[j]), sminu = CR(s2);
            if (splus > sminu) rhs[j] = bp;
            else if (sminu > splus) rhs[j] = bm;
            else { rhs[j] += pmone; pmone = 1; }
            cd t = -rhs[j];
            for (long i = j + 1; i < n; i++) rhs[i] += cmul(t, Z[i + j * ldz]);
        }
        for (long i = 0; i < n - 1; i++) xp[i] = rhs[i];
        xp[n - 1] = rhs[n - 1] + 1;
        rhs[n - 1] -= 1;
        double splus = 0, sminu = 0;
        for (long i = n - 1; i >= 0; i--) {
            cd t = cdv(1, Z[i + i * ldz]);
            xp[i] = cmul(xp[i], t); rhs[i] = cmul(rhs[i], t);
            for (long q = i + 1; q < n; q++) { xp[i] -= cmul(xp[q], cmul(Z[i + q * ldz], t)); rhs[i] -= cmul(rhs[q], cmul(Z[i + q * ldz], t)); }
            splus += cab(xp[i]); sminu += cab(rhs[i]);
        }
        if (splus > sminu) for (long i = 0; i < n; i++) rhs[i] = xp[i];
        for (long i = n - 2; i >= 0; i--) if (jp[i] != i) { cd t = rhs[i]; rhs[i] = rhs[jp[i]]; rhs[jp[i]] = t; }
    } else {
        x5_gecon_v(cplx, n, Z, ldz, xm);
        for (long i = n - 2; i >= 0; i--) if (ip[i] != i) { cd t = xm[i]; xm[i] = xm[ip[i]]; xm[ip[i]] = t; }
        double s = 0;
        for (long i = 0; i < n; i++) s += CR(xm[i]) * CR(xm[i]) + CI(xm[i]) * CI(xm[i]);
        double t = 1 / sqrt(s), sc, a1 = 0, a2 = 0;
        for (long i = 0; i < n; i++) { xm[i] = csc(t, xm[i]); xp[i] = xm[i] + rhs[i]; rhs[i] -= xm[i]; }
        x5_gesc2(cplx, n, Z, ldz, rhs, ip, jp, &sc, flt);
        x5_gesc2(cplx, n, Z, ldz, xp, ip, jp, &sc, flt);
        for (long i = 0; i < n; i++) { a1 += cplx ? cab1(xp[i]) : fabs(CR(xp[i])); a2 += cplx ? cab1(rhs[i]) : fabs(CR(rhs[i])); }
        if (a1 > a2) for (long i = 0; i < n; i++) rhs[i] = xp[i];
    }
    x5_lassqf(n, rhs, 1, cplx, rdscal, rdsum, flt);
    free(xp); free(xm);
}
/* (ijob, n, z, ldz, rhs, rdsum, rdscal, ipiv, jpiv) */
static void g_latdf(int k, int w, void **a) {
    long n = NI(1), ldz = NI(3);
    if (n <= 0) return;
    cd *Z = ldm(k, a[2], ldz, n, n), *r = ldv(k, a[4], n);
    long *ip = lal(n), *jp = lal(n);
    if (Z && r && ip && jp) {
        for (long i = 0; i < n; i++) { ip[i] = ig(VI(7), i) - 1; jp[i] = ig(VI(8), i) - 1; }
        double sum = grl(k, a[5], 0), scl = grl(k, a[6], 0);
        x5_latdf(KCPLX(k), (int)NI(0), n, Z, n, r, &sum, &scl, ip, jp, KFLT(k));
        stv(k, a[4], r, n); srl(k, a[5], 0, sum); srl(k, a[6], 0, scl);
    }
    free(Z); free(r); free(ip); free(jp);
}

/* ---------------------------------------------------------------- xTGSY2 */
/* tr = 0: A R - L B = s C, D R - L E = s F; tr = 1: A^H R + D^H L = s C, R B^H + L E^H = -s F.
 * Blocos de A e B: 1 x 1 ou 2 x 2 (real). Saída: R em C e L em F. pq = número de pares de blocos */
static long x5_tgsy2(int cplx, int tr, int ijob, long m, long n, const cd *A, long lda, const cd *B, long ldb, cd *C, long ldc,
                     const cd *D, long ldd, const cd *E, long lde, cd *F, long ldf, double *scale, double *rdsum, double *rdscal,
                     long *pq, int flt) {
    long *ia = lal(m + 1), *ib = lal(n + 1), p = 0, q = 0, info = 0;
    *scale = 1;
    if (!ia || !ib) { free(ia); free(ib); return 0; }
    for (long i = 0; i < m;) { ia[p++] = i; if (!cplx && i < m - 1 && !cz(A[i + 1 + i * lda])) i += 2; else i++; }
    ia[p] = m;
    for (long j = 0; j < n;) { ib[q++] = j; if (!cplx && j < n - 1 && !cz(B[j + 1 + j * ldb])) j += 2; else j++; }
    ib[q] = n;
    *pq = p * q;
    cd Zm[64], Zt[64], rhs[8];
    long ipv[8], jpv[8];
    for (long t1 = 0; t1 < (tr ? p : q); t1++)
        for (long t2 = 0; t2 < (tr ? q : p); t2++) {
            long bi = tr ? t1 : p - 1 - t2, bj = tr ? q - 1 - t2 : t1;
            long is = ia[bi], mb = ia[bi + 1] - is, js = ib[bj], nb = ib[bj + 1] - js, zd = 2 * mb * nb, h = mb * nb;
            for (long i = 0; i < zd * zd; i++) Zm[i] = 0;
            for (long c = 0; c < nb; c++)
                for (long r = 0; r < mb; r++) {
                    long row = r + c * mb, row2 = h + row;
                    for (long kk = 0; kk < mb; kk++) {
                        Zm[row + (kk + c * mb) * zd] += A[(is + r) + (is + kk) * lda];
                        if (kk >= r) Zm[row2 + (kk + c * mb) * zd] += D[(is + r) + (is + kk) * ldd];
                    }
                    for (long kk = 0; kk < nb; kk++) {
                        Zm[row + (h + r + kk * mb) * zd] -= B[(js + kk) + (js + c) * ldb];
                        if (kk <= c) Zm[row2 + (h + r + kk * mb) * zd] -= E[(js + kk) + (js + c) * lde];
                    }
                }
            if (tr) {
                for (long i = 0; i < zd; i++) for (long j = 0; j < zd; j++) Zt[j + i * zd] = x5_cj(cplx, Zm[i + j * zd]);
                for (long i = 0; i < zd * zd; i++) Zm[i] = Zt[i];
            }
            for (long c = 0; c < nb; c++)
                for (long r = 0; r < mb; r++) { rhs[r + c * mb] = C[(is + r) + (js + c) * ldc]; rhs[h + r + c * mb] = F[(is + r) + (js + c) * ldf]; }
            long ierr = x5_getc2(zd, Zm, zd, ipv, jpv, flt);
            if (ierr > 0) info = ierr;
            if (ijob == 0 || tr) {
                double sc;
                x5_gesc2(cplx, zd, Zm, zd, rhs, ipv, jpv, &sc, flt);
                if (sc != 1) {
                    for (long jj = 0; jj < n; jj++) for (long ii = 0; ii < m; ii++) { C[ii + jj * ldc] = csc(sc, C[ii + jj * ldc]); F[ii + jj * ldf] = csc(sc, F[ii + jj * ldf]); }
                    *scale *= sc;
                }
            } else x5_latdf(cplx, ijob, zd, Zm, zd, rhs, rdsum, rdscal, ipv, jpv, flt);
            for (long c = 0; c < nb; c++)
                for (long r = 0; r < mb; r++) { C[(is + r) + (js + c) * ldc] = rhs[r + c * mb]; F[(is + r) + (js + c) * ldf] = rhs[h + r + c * mb]; }
            const cd *R = rhs, *L = rhs + h;
            if (!tr) {
                if (bi > 0)
                    for (long c = 0; c < nb; c++)
                        for (long r2 = 0; r2 < is; r2++) {
                            cd s1 = 0, s2 = 0;
                            for (long kk = 0; kk < mb; kk++) { s1 += cmul(A[r2 + (is + kk) * lda], R[kk + c * mb]); s2 += cmul(D[r2 + (is + kk) * ldd], R[kk + c * mb]); }
                            C[r2 + (js + c) * ldc] -= s1; F[r2 + (js + c) * ldf] -= s2;
                        }
                if (bj < q - 1)
                    for (long r = 0; r < mb; r++)
                        for (long c2 = js + nb; c2 < n; c2++) {
                            cd s1 = 0, s2 = 0;
                            for (long kk = 0; kk < nb; kk++) { s1 += cmul(L[r + kk * mb], B[(js + kk) + c2 * ldb]); s2 += cmul(L[r + kk * mb], E[(js + kk) + c2 * lde]); }
                            C[(is + r) + c2 * ldc] += s1; F[(is + r) + c2 * ldf] += s2;
                        }
            } else {
                if (bj > 0)
                    for (long r = 0; r < mb; r++)
                        for (long c2 = 0; c2 < js; c2++) {
                            cd s = 0;
                            for (long kk = 0; kk < nb; kk++)
                                s += cmul(R[r + kk * mb], x5_cj(cplx, B[c2 + (js + kk) * ldb])) + cmul(L[r + kk * mb], x5_cj(cplx, E[c2 + (js + kk) * lde]));
                            F[(is + r) + c2 * ldf] += s;
                        }
                if (bi < p - 1)
                    for (long r2 = is + mb; r2 < m; r2++)
                        for (long c = 0; c < nb; c++) {
                            cd s = 0;
                            for (long kk = 0; kk < mb; kk++)
                                s += cmul(x5_cj(cplx, A[(is + kk) + r2 * lda]), R[kk + c * mb]) + cmul(x5_cj(cplx, D[(is + kk) + r2 * ldd]), L[kk + c * mb]);
                            C[r2 + (js + c) * ldc] -= s;
                        }
            }
        }
    free(ia); free(ib);
    return info;
}
/* real: (trans, ijob, m, n, a, lda, b, ldb, c, ldc, d, ldd, e, lde, f, ldf, scale, rdsum, rdscal, iwork, pq, info)
 * complexo: (trans, ijob, m, n, a, lda, b, ldb, c, ldc, d, ldd, e, lde, f, ldf, scale, rdsum, rdscal, info) */
static void g_tgsy2(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 19 : 21);
    int tr = CH(0);
    long ijob = NI(1), m = NI(2), n = NI(3), lda = NI(5), ldb = NI(7), ldc = NI(9), ldd = NI(11), lde = NI(13), ldf = NI(15);
    CK(tr != 'N' && tr != (c ? 'C' : 'T'), "TGSY2", 1);
    CK(tr == 'N' && (ijob < 0 || ijob > 2), "TGSY2", 2);
    CK(m <= 0, "TGSY2", 3); CK(n <= 0, "TGSY2", 4);
    CK(lda < MAX(1, m), "TGSY2", 6); CK(ldb < MAX(1, n), "TGSY2", 8); CK(ldc < MAX(1, m), "TGSY2", 10);
    CK(ldd < MAX(1, m), "TGSY2", 12); CK(lde < MAX(1, n), "TGSY2", 14); CK(ldf < MAX(1, m), "TGSY2", 16);
    cd *A = ldm(k, a[4], lda, m, m), *B = ldm(k, a[6], ldb, n, n), *C = ldm(k, a[8], ldc, m, n);
    cd *D = ldm(k, a[10], ldd, m, m), *E = ldm(k, a[12], lde, n, n), *F = ldm(k, a[14], ldf, m, n);
    if (A && B && C && D && E && F) {
        double sc, sum = grl(k, a[17], 0), scl = grl(k, a[18], 0);
        long pq;
        long r = x5_tgsy2(c, tr != 'N', (int)ijob, m, n, A, m, B, n, C, m, D, m, E, n, F, m, &sc, &sum, &scl, &pq, KFLT(k));
        stm(k, a[8], ldc, C, m, n); stm(k, a[14], ldf, F, m, n);
        srl(k, a[16], 0, sc); srl(k, a[17], 0, sum); srl(k, a[18], 0, scl);
        if (!c) is(VI(20), 0, pq);
        is(info, 0, r);
    }
    free(A); free(B); free(C); free(D); free(E); free(F);
}

/* ---------------------------------------------------------------- xTGSYL */
static long x5_tgsyl(int cplx, int tr, int ijob, long m, long n, const cd *A, long lda, const cd *B, long ldb, cd *C, long ldc,
                     const cd *D, long ldd, const cd *E, long lde, cd *F, long ldf, double *scale, double *dif, int flt) {
    int isolve = 1, ifunc = 0;
    long info = 0, pq;
    if (!tr) {
        if (ijob >= 3) {
            ifunc = ijob - 2;
            for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) { C[i + j * ldc] = 0; F[i + j * ldf] = 0; }
        } else if (ijob >= 1) isolve = 2;
    }
    cd *sv = isolve == 2 ? zal(2 * m * n) : 0;
    double scale2 = 1;
    for (int ir = 1; ir <= isolve; ir++) {
        double dscale = 0, dsum = 1;
        info = x5_tgsy2(cplx, tr, ifunc, m, n, A, lda, B, ldb, C, ldc, D, ldd, E, lde, F, ldf, scale, &dsum, &dscale, &pq, flt);
        if (cplx) pq = m * n;
        if (dscale != 0) {
            if (ijob == 1 || ijob == 3) *dif = sqrt((double)(2 * m * n)) / (dscale * sqrt(dsum));
            else *dif = sqrt((double)pq) / (dscale * sqrt(dsum));
        }
        if (isolve == 2 && ir == 1) {
            if (!tr) ifunc = ijob;
            scale2 = *scale;
            for (long j = 0; j < n; j++)
                for (long i = 0; i < m; i++) {
                    if (sv) { sv[i + j * m] = C[i + j * ldc]; sv[m * n + i + j * m] = F[i + j * ldf]; }
                    C[i + j * ldc] = 0; F[i + j * ldf] = 0;
                }
        } else if (isolve == 2 && ir == 2) {
            if (sv) for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) { C[i + j * ldc] = sv[i + j * m]; F[i + j * ldf] = sv[m * n + i + j * m]; }
            *scale = scale2;
        }
    }
    free(sv);
    return info;
}
/* (trans, ijob, m, n, a, lda, b, ldb, c, ldc, d, ldd, e, lde, f, ldf, scale, dif, work, lwork, iwork, info) */
static void g_tgsyl(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(21);
    int tr = CH(0);
    long ijob = NI(1), m = NI(2), n = NI(3), lda = NI(5), ldb = NI(7), ldc = NI(9), ldd = NI(11), lde = NI(13), ldf = NI(15), lw = NI(19);
    CK(tr != 'N' && tr != (c ? 'C' : 'T'), "TGSYL", 1);
    CK(tr == 'N' && (ijob < 0 || ijob > 4), "TGSYL", 2);
    CK(m <= 0, "TGSYL", 3); CK(n <= 0, "TGSYL", 4);
    CK(lda < MAX(1, m), "TGSYL", 6); CK(ldb < MAX(1, n), "TGSYL", 8); CK(ldc < MAX(1, m), "TGSYL", 10);
    CK(ldd < MAX(1, m), "TGSYL", 12); CK(lde < MAX(1, n), "TGSYL", 14); CK(ldf < MAX(1, m), "TGSYL", 16);
    long lwmin = (tr == 'N' && (ijob == 1 || ijob == 2)) ? MAX(1, 2 * m * n) : 1;
    wq(k, a[18], (double)lwmin);
    CK(lw < lwmin && lw != -1, "TGSYL", 20);
    if (lw == -1) return;
    cd *A = ldm(k, a[4], lda, m, m), *B = ldm(k, a[6], ldb, n, n), *C = ldm(k, a[8], ldc, m, n);
    cd *D = ldm(k, a[10], ldd, m, m), *E = ldm(k, a[12], lde, n, n), *F = ldm(k, a[14], ldf, m, n);
    if (A && B && C && D && E && F) {
        double sc = 1, dif = grl(k, a[17], 0);
        long r = x5_tgsyl(c, tr != 'N', (int)ijob, m, n, A, m, B, n, C, m, D, m, E, n, F, m, &sc, &dif, KFLT(k));
        stm(k, a[8], ldc, C, m, n); stm(k, a[14], ldf, F, m, n);
        srl(k, a[16], 0, sc);
        if (tr == 'N' && ijob != 0) srl(k, a[17], 0, dif);
        is(info, 0, r);
        wq(k, a[18], (double)lwmin);
    }
    free(A); free(B); free(C); free(D); free(E); free(F);
}

/* ---------------------------------------------------------------- xTGEX2 complexo */
static long x5_ztgex2(int wq_, int wz, long n, cd *A, long lda, cd *B, long ldb, cd *Q, long ldq, cd *Z, long ldz, long j1, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
    if (n <= 1) return 0;
    cd S[4] = {A_(j1, j1), A_(j1 + 1, j1), A_(j1, j1 + 1), A_(j1 + 1, j1 + 1)};
    cd T[4] = {B_(j1, j1), B_(j1 + 1, j1), B_(j1, j1 + 1), B_(j1 + 1, j1 + 1)}, W[8], f, g, cdum, sz, sq;
    double eps = x5_ulp(flt), smlnum = x5_safmin(flt) / eps, cz_, cq;
    double sa = x5_fro(2, 2, S, 2, 1), sb = x5_fro(2, 2, T, 2, 1);
    double thra = MAX(20 * eps * sa, smlnum), thrb = MAX(20 * eps * sb, smlnum);
    f = cmul(S[3], T[0]) - cmul(T[3], S[0]);
    g = cmul(S[3], T[2]) - cmul(T[3], S[2]);
    sa = cab(S[3]) * cab(T[0]);
    sb = cab(S[0]) * cab(T[3]);
    z_lartg(g, f, &cz_, &sz, &cdum);
    sz = -sz;
    x5_zrot(2, &S[0], 1, &S[2], 1, cz_, ccj(sz));
    x5_zrot(2, &T[0], 1, &T[2], 1, cz_, ccj(sz));
    if (sa >= sb) z_lartg(S[0], S[1], &cq, &sq, &cdum);
    else z_lartg(T[0], T[1], &cq, &sq, &cdum);
    x5_zrot(2, &S[0], 2, &S[1], 2, cq, sq);
    x5_zrot(2, &T[0], 2, &T[1], 2, cq, sq);
    if (!(cab(S[1]) <= thra && cab(T[1]) <= thrb)) return 1;
    for (int i = 0; i < 4; i++) { W[i] = S[i]; W[4 + i] = T[i]; }
    x5_zrot(2, &W[0], 1, &W[2], 1, cz_, -ccj(sz));
    x5_zrot(2, &W[4], 1, &W[6], 1, cz_, -ccj(sz));
    x5_zrot(2, &W[0], 2, &W[1], 2, cq, -sq);
    x5_zrot(2, &W[4], 2, &W[5], 2, cq, -sq);
    for (int i = 0; i < 2; i++) {
        W[i] -= A_(j1 + i, j1); W[i + 2] -= A_(j1 + i, j1 + 1);
        W[i + 4] -= B_(j1 + i, j1); W[i + 6] -= B_(j1 + i, j1 + 1);
    }
    sa = x5_fro(4, 1, W, 4, 1); sb = x5_fro(4, 1, W + 4, 4, 1);
    if (!(sa <= thra && sb <= thrb)) return 1;
    x5_zrot(j1 + 1, &A_(1, j1), 1, &A_(1, j1 + 1), 1, cz_, ccj(sz));
    x5_zrot(j1 + 1, &B_(1, j1), 1, &B_(1, j1 + 1), 1, cz_, ccj(sz));
    x5_zrot(n - j1 + 1, &A_(j1, j1), lda, &A_(j1 + 1, j1), lda, cq, sq);
    x5_zrot(n - j1 + 1, &B_(j1, j1), ldb, &B_(j1 + 1, j1), ldb, cq, sq);
    A_(j1 + 1, j1) = 0; B_(j1 + 1, j1) = 0;
    if (wz) x5_zrot(n, &Z[(j1 - 1) * ldz], 1, &Z[j1 * ldz], 1, cz_, ccj(sz));
    if (wq_) x5_zrot(n, &Q[(j1 - 1) * ldq], 1, &Q[j1 * ldq], 1, cq, ccj(sq));
    return 0;
#undef A_
#undef B_
}

/* ---------------------------------------------------------------- xTGEX2 real (matrizes de valores reais em cd) */
static void x5_mm(int ta, int tb, long m, long n, long kk, const cd *X, long ldx, const cd *Y, long ldy, cd *R, long ldr) {
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            cd s = 0;
            for (long l = 0; l < kk; l++) s += cmul(ta ? X[l + i * ldx] : X[i + l * ldx], tb ? Y[j + l * ldy] : Y[l + j * ldy]);
            R[i + j * ldr] = s;
        }
}
static void x5_lagv2c(cd *A, long lda, cd *B, long ldb, double *csl, double *snl, double *csr, double *snr, int flt) {
    double a2[4] = {CR(A[0]), CR(A[1]), CR(A[lda]), CR(A[1 + lda])}, b2[4] = {CR(B[0]), CR(B[1]), CR(B[ldb]), CR(B[1 + ldb])}, ar[2], ai[2], be[2];
    x5_lagv2(a2, 2, b2, 2, ar, ai, be, csl, snl, csr, snr, flt);
    A[0] = a2[0]; A[1] = a2[1]; A[lda] = a2[2]; A[1 + lda] = a2[3];
    B[0] = b2[0]; B[1] = b2[1]; B[ldb] = b2[2]; B[1 + ldb] = b2[3];
}
static long x5_dtgex2(int wq_, int wz, long n, cd *A, long lda, cd *B, long ldb, cd *Q, long ldq, cd *Z, long ldz, long j1, long n1,
                      long n2, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * lda]
#define B_(i, j) B[((i) - 1) + ((j) - 1) * ldb]
#define S_(i, j) S[((i) - 1) + ((j) - 1) * 4]
#define T_(i, j) T[((i) - 1) + ((j) - 1) * 4]
#define LI_(i, j) LI[((i) - 1) + ((j) - 1) * 4]
#define IR_(i, j) IR[((i) - 1) + ((j) - 1) * 4]
    if (n <= 1 || n1 <= 0 || n2 <= 0) return 0;
    if (n1 > n || j1 + n1 > n) return 0;
    long m = n1 + n2;
    cd S[16] = {0}, T[16] = {0}, LI[16] = {0}, IR[16] = {0}, W[16], W2[16], SC[16], TC[16], IRC[16], LIC[16], taul[4], taur[4];
    for (long j = 1; j <= m; j++) for (long i = 1; i <= m; i++) { S_(i, j) = A_(j1 + i - 1, j1 + j - 1); T_(i, j) = B_(j1 + i - 1, j1 + j - 1); }
    double eps = x5_ulp(flt), smlnum = x5_safmin(flt) / eps;
    double dna = x5_fro(m, m, S, 4, 0), dnb = x5_fro(m, m, T, 4, 0);
    double thra = MAX(20 * eps * dna, smlnum), thrb = MAX(20 * eps * dnb, smlnum), sa, sb;
    if (m == 2) {
        double f = CR(S_(2, 2)) * CR(T_(1, 1)) - CR(T_(2, 2)) * CR(S_(1, 1));
        double g = CR(S_(2, 2)) * CR(T_(1, 2)) - CR(T_(2, 2)) * CR(S_(1, 2)), ddum, c1, s1, c2, s2;
        sa = fabs(CR(S_(2, 2))) * fabs(CR(T_(1, 1)));
        sb = fabs(CR(S_(1, 1))) * fabs(CR(T_(2, 2)));
        la_lartg(f, g, &s1, &c1, &ddum);   /* IR(1,2) = c, IR(1,1) = s */
        double ir11 = c1, ir12 = s1, ir21 = -ir12, ir22 = ir11;
        x5_zrot(2, &S_(1, 1), 1, &S_(1, 2), 1, ir11, ir21);
        x5_zrot(2, &T_(1, 1), 1, &T_(1, 2), 1, ir11, ir21);
        if (sa >= sb) la_lartg(CR(S_(1, 1)), CR(S_(2, 1)), &c2, &s2, &ddum);
        else la_lartg(CR(T_(1, 1)), CR(T_(2, 1)), &c2, &s2, &ddum);
        x5_zrot(2, &S_(1, 1), 4, &S_(2, 1), 4, c2, s2);
        x5_zrot(2, &T_(1, 1), 4, &T_(2, 1), 4, c2, s2);
        double li11 = c2, li21 = s2, li22 = li11, li12 = -li21;
        if (!(fabs(CR(S_(2, 1))) <= thra && fabs(CR(T_(2, 1))) <= thrb)) return 1;
        LI_(1, 1) = li11; LI_(2, 1) = li21; LI_(1, 2) = li12; LI_(2, 2) = li22;
        IR_(1, 1) = ir11; IR_(2, 1) = ir21; IR_(1, 2) = ir12; IR_(2, 2) = ir22;
        for (int pass = 0; pass < 2; pass++) {
            const cd *X = pass ? T : S;
            x5_mm(0, 0, 2, 2, 2, LI, 4, X, 4, W, 2);
            x5_mm(0, 1, 2, 2, 2, W, 2, IR, 4, W2, 2);
            for (long j = 1; j <= 2; j++) for (long i = 1; i <= 2; i++) W2[(i - 1) + (j - 1) * 2] = (pass ? B_(j1 + i - 1, j1 + j - 1) : A_(j1 + i - 1, j1 + j - 1)) - W2[(i - 1) + (j - 1) * 2];
            if (pass) sb = x5_fro(2, 2, W2, 2, 0); else sa = x5_fro(2, 2, W2, 2, 0);
        }
        if (!(sa <= thra && sb <= thrb)) return 1;
        x5_zrot(j1 + 1, &A_(1, j1), 1, &A_(1, j1 + 1), 1, ir11, ir21);
        x5_zrot(j1 + 1, &B_(1, j1), 1, &B_(1, j1 + 1), 1, ir11, ir21);
        x5_zrot(n - j1 + 1, &A_(j1, j1), lda, &A_(j1 + 1, j1), lda, li11, li21);
        x5_zrot(n - j1 + 1, &B_(j1, j1), ldb, &B_(j1 + 1, j1), ldb, li11, li21);
        A_(j1 + 1, j1) = 0; B_(j1 + 1, j1) = 0;
        if (wz) x5_zrot(n, &Z[(j1 - 1) * ldz], 1, &Z[j1 * ldz], 1, ir11, ir21);
        if (wq_) x5_zrot(n, &Q[(j1 - 1) * ldq], 1, &Q[j1 * ldq], 1, li11, li21);
        return 0;
    }
    /* 1 x 1 com 2 x 2 ou 2 x 2 com 2 x 2: Sylvester S11 R - L S22 = s S12, T11 R - L T22 = s T12 */
    for (long j = 1; j <= n2; j++) for (long i = 1; i <= n1; i++) { LI_(i, j) = T_(i, n1 + j); IR_(n2 + i, n1 + j) = S_(i, n1 + j); }
    double scale, dsum = 1, dscale = 0;
    long pq;
    if (x5_tgsy2(0, 0, 0, n1, n2, S, 4, &S_(n1 + 1, n1 + 1), 4, &IR_(n2 + 1, n1 + 1), 4, T, 4, &T_(n1 + 1, n1 + 1), 4, LI, 4, &scale, &dsum,
                 &dscale, &pq, flt)) return 1;
    for (long i = 1; i <= n2; i++) { for (long r = 1; r <= n1; r++) LI_(r, i) = -LI_(r, i); LI_(n1 + i, i) = scale; }
    ort_geqr2(m, n2, LI, 4, taul);
    ort_gen(0, m, m, n2, LI, 4, taul);
    for (long i = 1; i <= n1; i++) IR_(n2 + i, i) = scale;
    ort_gerq2(n1, m, &IR_(n2 + 1, 1), 4, taur);
    ort_gen(3, m, m, n1, IR, 4, taur);
    x5_mm(1, 0, m, m, m, LI, 4, S, 4, W, 4); x5_mm(0, 1, m, m, m, W, 4, IR, 4, S, 4);
    x5_mm(1, 0, m, m, m, LI, 4, T, 4, W, 4); x5_mm(0, 1, m, m, m, W, 4, IR, 4, T, 4);
    for (int i = 0; i < 16; i++) { SC[i] = S[i]; TC[i] = T[i]; IRC[i] = IR[i]; LIC[i] = LI[i]; }
    ort_gerq2(m, m, T, 4, taur);
    ort_mul(3, 0, 1, m, m, m, T, 4, taur, S, 4);
    ort_mul(3, 1, 0, m, m, m, T, 4, taur, IR, 4);
    double s0 = 0, q0 = 1;
    for (long i = 1; i <= n2; i++) x5_lassq(n1, &S_(n2 + 1, i), 1, 0, &s0, &q0);
    double brqa21 = s0 * sqrt(q0);
    ort_geqr2(m, m, TC, 4, taul);
    ort_mul(0, 1, 1, m, m, m, TC, 4, taul, SC, 4);
    ort_mul(0, 0, 0, m, m, m, TC, 4, taul, LIC, 4);
    s0 = 0; q0 = 1;
    for (long i = 1; i <= n2; i++) x5_lassq(n1, &SC[(n2) + (i - 1) * 4], 1, 0, &s0, &q0);
    double bqra21 = s0 * sqrt(q0);
    if (bqra21 <= brqa21 && bqra21 <= thra) {
        for (int i = 0; i < 16; i++) { S[i] = SC[i]; T[i] = TC[i]; IR[i] = IRC[i]; LI[i] = LIC[i]; }
    } else if (brqa21 >= thra) return 1;
    for (long j = 1; j < m; j++) for (long i = j + 1; i <= m; i++) T_(i, j) = 0;
    for (int pass = 0; pass < 2; pass++) {
        const cd *X = pass ? T : S;
        x5_mm(0, 0, m, m, m, LI, 4, X, 4, W, 4);
        x5_mm(0, 0, m, m, m, W, 4, IR, 4, W2, 4);
        for (long j = 1; j <= m; j++) for (long i = 1; i <= m; i++) W2[(i - 1) + (j - 1) * 4] = (pass ? B_(j1 + i - 1, j1 + j - 1) : A_(j1 + i - 1, j1 + j - 1)) - W2[(i - 1) + (j - 1) * 4];
        if (pass) sb = x5_fro(m, m, W2, 4, 0); else sa = x5_fro(m, m, W2, 4, 0);
    }
    if (!(sa <= thra && sb <= thrb)) return 1;
    for (long j = 1; j <= n2; j++) for (long i = 1; i <= n1; i++) S_(n2 + i, j) = 0;
    for (long j = 1; j <= m; j++) for (long i = 1; i <= m; i++) { A_(j1 + i - 1, j1 + j - 1) = S_(i, j); B_(j1 + i - 1, j1 + j - 1) = T_(i, j); }
    for (int i = 0; i < 16; i++) T[i] = 0;
    /* padroniza os blocos 2 x 2 */
    cd Wm[16] = {0};
#define W_(i, j) Wm[((i) - 1) + ((j) - 1) * m]
    W_(1, 1) = 1; T_(1, 1) = 1;
    if (n2 > 1) {
        double c1, s1, c2, s2;
        x5_lagv2c(&A_(j1, j1), lda, &B_(j1, j1), ldb, &c1, &s1, &c2, &s2, flt);
        W_(1, 1) = c1; W_(2, 1) = s1; T_(1, 1) = c2; T_(2, 1) = s2;
        W_(1, 2) = -W_(2, 1); W_(2, 2) = W_(1, 1);
        T_(n2, n2) = T_(1, 1); T_(1, 2) = -T_(2, 1);
    }
    W_(m, m) = 1; T_(m, m) = 1;
    if (n1 > 1) {
        double c1, s1, c2, s2;
        x5_lagv2c(&A_(j1 + n2, j1 + n2), lda, &B_(j1 + n2, j1 + n2), ldb, &c1, &s1, &c2, &s2, flt);
        W_(n2 + 1, n2 + 1) = c1; W_(n2 + 2, n2 + 1) = s1; T_(n2 + 1, n2 + 1) = c2; T_(m, m - 1) = s2;
        W_(m, m) = W_(n2 + 1, n2 + 1); W_(m - 1, m) = -W_(n2 + 2, n2 + 1);
        T_(m, m) = T_(n2 + 1, n2 + 1); T_(m - 1, m) = -T_(m, m - 1);
    }
    cd X[16];
    x5_mm(1, 0, n2, n1, n2, Wm, m, &A_(j1, j1 + n2), lda, X, n2);
    for (long j = 0; j < n1; j++) for (long i = 0; i < n2; i++) A_(j1 + i, j1 + n2 + j) = X[i + j * n2];
    x5_mm(1, 0, n2, n1, n2, Wm, m, &B_(j1, j1 + n2), ldb, X, n2);
    for (long j = 0; j < n1; j++) for (long i = 0; i < n2; i++) B_(j1 + i, j1 + n2 + j) = X[i + j * n2];
    x5_mm(0, 0, m, m, m, LI, 4, Wm, m, X, m);
    for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) LI[i + j * 4] = X[i + j * m];
    x5_mm(0, 0, n2, n1, n1, &A_(j1, j1 + n2), lda, &T_(n2 + 1, n2 + 1), 4, X, n2);
    for (long j = 0; j < n1; j++) for (long i = 0; i < n2; i++) A_(j1 + i, j1 + n2 + j) = X[i + j * n2];
    x5_mm(0, 0, n2, n1, n1, &B_(j1, j1 + n2), ldb, &T_(n2 + 1, n2 + 1), 4, X, n2);
    for (long j = 0; j < n1; j++) for (long i = 0; i < n2; i++) B_(j1 + i, j1 + n2 + j) = X[i + j * n2];
    x5_mm(1, 0, m, m, m, IR, 4, T, 4, X, m);
    for (long j = 0; j < m; j++) for (long i = 0; i < m; i++) IR[i + j * 4] = X[i + j * m];
    cd *Y = zal(n * m);
    if (Y) {
        if (wq_) { x5_mm(0, 0, n, m, m, &Q[(j1 - 1) * ldq], ldq, LI, 4, Y, n); for (long j = 0; j < m; j++) for (long i = 0; i < n; i++) Q[i + (j1 - 1 + j) * ldq] = Y[i + j * n]; }
        if (wz) { x5_mm(0, 0, n, m, m, &Z[(j1 - 1) * ldz], ldz, IR, 4, Y, n); for (long j = 0; j < m; j++) for (long i = 0; i < n; i++) Z[i + (j1 - 1 + j) * ldz] = Y[i + j * n]; }
        long i0 = j1 + m;
        if (i0 <= n) {
            x5_mm(1, 0, m, n - i0 + 1, m, LI, 4, &A_(j1, i0), lda, Y, m);
            for (long j = 0; j < n - i0 + 1; j++) for (long i = 0; i < m; i++) A_(j1 + i, i0 + j) = Y[i + j * m];
            x5_mm(1, 0, m, n - i0 + 1, m, LI, 4, &B_(j1, i0), ldb, Y, m);
            for (long j = 0; j < n - i0 + 1; j++) for (long i = 0; i < m; i++) B_(j1 + i, i0 + j) = Y[i + j * m];
        }
        i0 = j1 - 1;
        if (i0 > 0) {
            x5_mm(0, 0, i0, m, m, &A[(j1 - 1) * lda], lda, IR, 4, Y, i0);
            for (long j = 0; j < m; j++) for (long i = 0; i < i0; i++) A[i + (j1 - 1 + j) * lda] = Y[i + j * i0];
            x5_mm(0, 0, i0, m, m, &B[(j1 - 1) * ldb], ldb, IR, 4, Y, i0);
            for (long j = 0; j < m; j++) for (long i = 0; i < i0; i++) B[i + (j1 - 1 + j) * ldb] = Y[i + j * i0];
        }
        free(Y);
    }
    return 0;
#undef W_
#undef A_
#undef B_
#undef S_
#undef T_
#undef LI_
#undef IR_
}
/* (wantq, wantz, n, a, lda, b, ldb, q, ldq, z, ldz, j1, n1, n2, work, lwork, info) real;
 * (wantq, wantz, n, a, lda, b, ldb, q, ldq, z, ldz, j1, info) complexo */
static void g_tgex2(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 12 : 16);
    int wq_ = ig(VI(0), 0) != 0, wz = ig(VI(1), 0) != 0;
    long n = NI(2), lda = NI(4), ldb = NI(6), ldq = NI(8), ldz = NI(10), j1 = NI(11), n1 = c ? 1 : NI(12), n2 = c ? 1 : NI(13);
    if (n <= 1 || n1 <= 0 || n2 <= 0) return;
    if (n1 > n || j1 + n1 > n || j1 < 1 || j1 + n1 + n2 - 1 > n) return;
    if (!c) {
        long m = n1 + n2, lmin = MAX(n * m, 2 * m * m);
        if (NI(15) < lmin) { is(info, 0, -16); wq(k, a[14], (double)lmin); return; }
    }
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, n);
    cd *Q = wq_ ? ldm(k, a[7], ldq, n, n) : 0, *Z = wz ? ldm(k, a[9], ldz, n, n) : 0;
    if (A && B && (!wq_ || Q) && (!wz || Z)) {
        long r = c ? x5_ztgex2(wq_, wz, n, A, n, B, n, Q, n, Z, n, j1, KFLT(k)) : x5_dtgex2(wq_, wz, n, A, n, B, n, Q, n, Z, n, j1, n1, n2, KFLT(k));
        stm(k, a[3], lda, A, n, n); stm(k, a[5], ldb, B, n, n);
        if (Q) stm(k, a[7], ldq, Q, n, n);
        if (Z) stm(k, a[9], ldz, Z, n, n);
        is(info, 0, r);
    }
    free(A); free(B); free(Q); free(Z);
}

/* ---------------------------------------------------------------- xTGEXC */
static long x5_dtgexc(int wq_, int wz, long n, cd *A, cd *B, cd *Q, cd *Z, long *pifst, long *pilst, int flt) {
#define A_(i, j) A[((i) - 1) + ((j) - 1) * n]
#define EX(j, p1, p2) x5_dtgex2(wq_, wz, n, A, n, B, n, Q, n, Z, n, j, p1, p2, flt)
#define TRY(e) do { if ((e) != 0) { *pilst = here; return 1; } } while (0)
    long ifst = *pifst, ilst = *pilst, here, nbf, nbl, nbnext;
    if (n <= 1) return 0;
    if (ifst > 1 && !cz(A_(ifst, ifst - 1))) ifst--;
    nbf = 1;
    if (ifst < n && !cz(A_(ifst + 1, ifst))) nbf = 2;
    if (ilst > 1 && !cz(A_(ilst, ilst - 1))) ilst--;
    nbl = 1;
    if (ilst < n && !cz(A_(ilst + 1, ilst))) nbl = 2;
    *pifst = ifst;
    *pilst = ilst;
    if (ifst == ilst) return 0;
    if (ifst < ilst) {
        if (nbf == 2 && nbl == 1) ilst--;
        if (nbf == 1 && nbl == 2) ilst++;
        here = ifst;
        do {
            if (nbf == 1 || nbf == 2) {
                nbnext = 1;
                if (here + nbf + 1 <= n && !cz(A_(here + nbf + 1, here + nbf))) nbnext = 2;
                TRY(EX(here, nbf, nbnext));
                here += nbnext;
                if (nbf == 2 && cz(A_(here + 1, here))) nbf = 3;
            } else {
                nbnext = 1;
                if (here + 3 <= n && !cz(A_(here + 3, here + 2))) nbnext = 2;
                TRY(EX(here + 1, 1, nbnext));
                if (nbnext == 1) { TRY(EX(here, 1, 1)); here++; }
                else {
                    if (cz(A_(here + 2, here + 1))) nbnext = 1;
                    if (nbnext == 2) { TRY(EX(here, 1, nbnext)); here += 2; }
                    else { TRY(EX(here, 1, 1)); here++; TRY(EX(here, 1, 1)); here++; }
                }
            }
        } while (here < ilst);
    } else {
        here = ifst;
        do {
            if (nbf == 1 || nbf == 2) {
                nbnext = 1;
                if (here >= 3 && !cz(A_(here - 1, here - 2))) nbnext = 2;
                TRY(EX(here - nbnext, nbnext, nbf));
                here -= nbnext;
                if (nbf == 2 && cz(A_(here + 1, here))) nbf = 3;
            } else {
                nbnext = 1;
                if (here >= 3 && !cz(A_(here - 1, here - 2))) nbnext = 2;
                TRY(EX(here - nbnext, nbnext, 1));
                if (nbnext == 1) { TRY(EX(here, nbnext, 1)); here--; }
                else {
                    if (cz(A_(here, here - 1))) nbnext = 1;
                    if (nbnext == 2) { TRY(EX(here - 1, 2, 1)); here -= 2; }
                    else { TRY(EX(here, 1, 1)); here--; TRY(EX(here, 1, 1)); here--; }
                }
            }
        } while (here > ilst);
    }
    *pilst = here;
    return 0;
#undef TRY
#undef EX
#undef A_
}
static long x5_ztgexc(int wq_, int wz, long n, cd *A, cd *B, cd *Q, cd *Z, long ifst, long *pilst, int flt) {
    long ilst = *pilst, here;
    if (n <= 1 || ifst == ilst) return 0;
    if (ifst < ilst) {
        here = ifst;
        do {
            if (x5_ztgex2(wq_, wz, n, A, n, B, n, Q, n, Z, n, here, flt)) { *pilst = here; return 1; }
            here++;
        } while (here < ilst);
        here--;
    } else {
        here = ifst - 1;
        do {
            if (x5_ztgex2(wq_, wz, n, A, n, B, n, Q, n, Z, n, here, flt)) { *pilst = here; return 1; }
            here--;
        } while (here >= ilst);
        here++;
    }
    *pilst = here;
    return 0;
}
/* (wantq, wantz, n, a, lda, b, ldb, q, ldq, z, ldz, ifst, ilst, [work, lwork,] info) */
static void g_tgexc(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(c ? 13 : 15);
    int wq_ = ig(VI(0), 0) != 0, wz = ig(VI(1), 0) != 0;
    long n = NI(2), lda = NI(4), ldb = NI(6), ldq = NI(8), ldz = NI(10), ifst = NI(11), ilst = NI(12);
    CK(n < 0, "TGEXC", 3); CK(lda < MAX(1, n), "TGEXC", 5); CK(ldb < MAX(1, n), "TGEXC", 7);
    CK(ldq < 1 || (wq_ && ldq < MAX(1, n)), "TGEXC", 9); CK(ldz < 1 || (wz && ldz < MAX(1, n)), "TGEXC", 11);
    CK(ifst < 1 || ifst > n, "TGEXC", 12); CK(ilst < 1 || ilst > n, "TGEXC", 13);
    if (!c) {
        long lw = NI(14), lwmin = n <= 1 ? 1 : 4 * n + 16;
        wq(k, a[13], (double)lwmin);
        CK(lw < lwmin && lw != -1, "TGEXC", 15);
        if (lw == -1) return;
    }
    if (n <= 1) return;
    cd *A = ldm(k, a[3], lda, n, n), *B = ldm(k, a[5], ldb, n, n);
    cd *Q = wq_ ? ldm(k, a[7], ldq, n, n) : 0, *Z = wz ? ldm(k, a[9], ldz, n, n) : 0;
    if (A && B && (!wq_ || Q) && (!wz || Z)) {
        long r = c ? x5_ztgexc(wq_, wz, n, A, B, Q, Z, ifst, &ilst, KFLT(k)) : x5_dtgexc(wq_, wz, n, A, B, Q, Z, &ifst, &ilst, KFLT(k));
        stm(k, a[3], lda, A, n, n); stm(k, a[5], ldb, B, n, n);
        if (Q) stm(k, a[7], ldq, Q, n, n);
        if (Z) stm(k, a[9], ldz, Z, n, n);
        if (!c) is(VI(11), 0, ifst);
        is(VI(12), 0, ilst);
        is(info, 0, r);
        if (!c) wq(k, a[13], (double)(4 * n + 16));
    }
    free(A); free(B); free(Q); free(Z);
}

/* ---------------------------------------------------------------- xTGSEN */
static long x5_tgsen_m(int cplx, const int *sel, long n, const cd *A) {
    long m = 0;
    int pair = 0;
    for (long kk = 1; kk <= n; kk++) {
        if (cplx) { if (sel[kk - 1]) m++; continue; }
        if (pair) { pair = 0; continue; }
        if (kk < n) {
            if (cz(A[kk + (kk - 1) * n])) { if (sel[kk - 1]) m++; }
            else { pair = 1; if (sel[kk - 1] || sel[kk]) m += 2; }
        } else if (sel[n - 1]) m++;
    }
    return m;
}
/* autovalores do par na forma de Schur e normalização (rótulo 60/70 da referência) */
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

/* ---------------------------------------------------------------- xTGSNA */
static cd x5_dotcv(int cplx, long n, const cd *x, const cd *y) {
    cd s = 0;
    for (long i = 0; i < n; i++) s += cmul(x5_cj(cplx, x[i]), y[i]);
    return s;
}
static void x5_mv(long n, const cd *A, const cd *x, cd *y) {
    for (long i = 0; i < n; i++) y[i] = 0;
    for (long j = 0; j < n; j++) for (long i = 0; i < n; i++) y[i] += cmul(A[i + j * n], x[j]);
}
/* A, B na forma de Schur (ld n), VL/VR com as colunas dos autovetores pedidos (ld n); s e dif por posição ks */
static void x5_tgsna(int cplx, int job, int somcon, const int *sel, long n, const cd *A, const cd *B, const cd *VL, const cd *VR,
                     double *s, double *dif, int flt) {
    int wantbh = job == 'B', wants = job == 'E' || wantbh, wantdf = job == 'V' || wantbh;
    double eps = x5_ulp(flt), smlnum = x5_safmin(flt) / eps;
    cd *WA = zal(n * n), *WB = zal(n * n), *wv = zal(n);
    if (!WA || !WB || !wv) { free(WA); free(WB); free(wv); return; }
    long ks = 0;
    int pair = 0;
    for (long kk = 1; kk <= n; kk++) {
        if (!cplx) {
            if (pair) { pair = 0; continue; }
            if (kk < n) pair = !cz(A[kk + (kk - 1) * n]);
            if (somcon && (pair ? (!sel[kk - 1] && !sel[kk]) : !sel[kk - 1])) continue;
        } else if (somcon && !sel[kk - 1]) continue;
        ks++;
        if (wants) {
            const cd *vr = &VR[(ks - 1) * n], *vl = &VL[(ks - 1) * n];
            if (!cplx && pair) {
                double rnrm = la_lapy2(x5_fro(n, 1, vr, n, 0), x5_fro(n, 1, vr + n, n, 0));
                double lnrm = la_lapy2(x5_fro(n, 1, vl, n, 0), x5_fro(n, 1, vl + n, n, 0)), u[2];
                for (int t = 0; t < 2; t++) {
                    const cd *M = t ? B : A;
                    x5_mv(n, M, vr, wv);
                    double rr = CR(x5_dotcv(0, n, wv, vl)), ri = CR(x5_dotcv(0, n, wv, vl + n));
                    x5_mv(n, M, vr + n, wv);
                    double ii = CR(x5_dotcv(0, n, wv, vl + n)), ir = CR(x5_dotcv(0, n, wv, vl));
                    u[t] = la_lapy2(rr + ii, ir - ri);
                }
                s[ks - 1] = la_lapy2(u[0], u[1]) / (rnrm * lnrm);
                s[ks] = s[ks - 1];
            } else {
                double rnrm = x5_fro(n, 1, vr, n, cplx), lnrm = x5_fro(n, 1, vl, n, cplx);
                x5_mv(n, A, vr, wv);
                cd ya = x5_dotcv(cplx, n, wv, vl);
                x5_mv(n, B, vr, wv);
                cd yb = x5_dotcv(cplx, n, wv, vl);
                double cond = cplx ? la_lapy2(cab(ya), cab(yb)) : la_lapy2(CR(ya), CR(yb));
                s[ks - 1] = cond == 0 ? -1 : cond / (rnrm * lnrm);
            }
        }
        if (wantdf) {
            if (n == 1) {
                dif[ks - 1] = cplx ? la_lapy2(cab(A[0]), cab(B[0])) : la_lapy2(CR(A[0]), CR(B[0]));
                continue;
            }
            double cond = 0, alprqt = 1;
            if (!cplx && pair) {
                long q = kk - 1;
                double w1[4] = {CR(A[q + q * n]), CR(A[q + 1 + q * n]), CR(A[q + (q + 1) * n]), CR(A[q + 1 + (q + 1) * n])};
                double w2[4] = {CR(B[q + q * n]), CR(B[q + 1 + q * n]), CR(B[q + (q + 1) * n]), CR(B[q + 1 + (q + 1) * n])};
                double be, d1, ar, d2, ai;
                x5_lag2(w1, 2, w2, 2, smlnum * eps, &be, &d1, &ar, &d2, &ai);
                double c1 = 2 * (ar * ar + ai * ai + be * be), c2 = 4 * be * be * ai * ai;
                double r1 = (c1 + sqrt(c1 * c1 - 4 * c2)) / 2, r2 = c2 / r1;
                cond = MIN(sqrt(r1), sqrt(r2));
            }
            for (long i = 0; i < n * n; i++) { WA[i] = A[i]; WB[i] = B[i]; }
            long ifst = kk, ilst = 1;
            long ierr = cplx ? x5_ztgexc(0, 0, n, WA, WB, 0, 0, ifst, &ilst, flt) : x5_dtgexc(0, 0, n, WA, WB, 0, 0, &ifst, &ilst, flt);
            if (ierr > 0) dif[ks - 1] = 0;
            else {
                long n1 = (!cplx && !cz(WA[1])) ? 2 : 1, n2 = n - n1;
                if (n2 == 0) dif[ks - 1] = cond;
                else {
                    double sc, d = dif[ks - 1];
                    x5_tgsyl(cplx, 0, 3, n2, n1, &WA[n1 + n1 * n], n, WA, n, &WA[n1], n, &WB[n1 + n1 * n], n, WB, n, &WB[n1], n, &sc, &d, flt);
                    dif[ks - 1] = d;
                    if (!cplx && pair) dif[ks - 1] = MIN(MAX(1, alprqt) * d, cond);
                }
            }
            if (!cplx && pair) dif[ks] = dif[ks - 1];
        }
        if (!cplx && pair) ks++;
    }
    free(WA); free(WB); free(wv);
}
/* (job, howmny, select, n, a, lda, b, ldb, vl, ldvl, vr, ldvr, s, dif, mm, m, work, lwork, iwork, info) */
static void g_tgsna(int k, int w, void **a) {
    int c = KCPLX(k);
    INF(19);
    int job = CH(0), hw = CH(1);
    long n = NI(3), lda = NI(5), ldb = NI(7), ldvl = NI(9), ldvr = NI(11), mm = NI(14), lw = NI(17);
    int wantbh = job == 'B', wants = job == 'E' || wantbh, wantdf = job == 'V' || wantbh, somcon = hw == 'S';
    CK(!wants && !wantdf, "TGSNA", 1); CK(hw != 'A' && !somcon, "TGSNA", 2);
    CK(n < 0, "TGSNA", 4); CK(lda < MAX(1, n), "TGSNA", 6); CK(ldb < MAX(1, n), "TGSNA", 8);
    CK(wants && ldvl < n, "TGSNA", 10); CK(wants && ldvr < n, "TGSNA", 12);
    int *sl = (int *)calloc((size_t)(n + 1), sizeof(int));
    cd *A = ldm(k, a[4], lda, n, n), *B = ldm(k, a[6], ldb, n, n);
    if (!sl || !A || !B) { free(sl); free(A); free(B); return; }
    if (somcon) for (long i = 0; i < n; i++) sl[i] = ig(VI(2), i) != 0;
    long m = somcon ? x5_tgsen_m(c, sl, n, A) : n;
    long lwmin = n == 0 ? 1 : (job == 'V' || job == 'B') ? (c ? 2 * n * n : 2 * n * (n + 2) + 16) : n;
    wq(k, a[16], (double)lwmin);
    is(VI(15), 0, m);
    if (mm < m) { free(sl); free(A); free(B); XE("TGSNA", 15); }
    if (lw < lwmin && lw != -1) { free(sl); free(A); free(B); XE("TGSNA", 18); }
    if (lw == -1 || n == 0) { free(sl); free(A); free(B); return; }
    cd *VL = wants ? ldm(k, a[8], ldvl, n, mm) : 0, *VR = wants ? ldm(k, a[10], ldvr, n, mm) : 0;
    double *s = ldr(k, a[12], mm), *dif = ldr(k, a[13], mm);
    if (s && dif && (!wants || (VL && VR))) {
        if (!wants) { free(s); s = ral(mm); }
        if (!wantdf) { free(dif); dif = ral(mm); }
        if (s && dif) {
            x5_tgsna(c, job, somcon, sl, n, A, B, VL, VR, s, dif, KFLT(k));
            if (wants) str_(k, a[12], s, m);
            if (wantdf) str_(k, a[13], dif, m);
            wq(k, a[16], (double)lwmin);
        }
    }
    free(sl); free(A); free(B); free(VL); free(VR); free(s); free(dif);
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
