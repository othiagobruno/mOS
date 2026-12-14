/* mOS — LAPACK (accelerate_lapackref.c), onda 6: tridiagonal e bidiagonal (xSTEMR, xSTEBZ, xSTEIN, xBDSVDX,
 * xLASQ1, xLARRC, xLARRK), equação secular (xLAED4, xLAED5, xLAED6), xLAESY e xORM22/xUNM22.
 * Os autovalores e valores singulares saem do QL implícito (eig_steqr) e do Jacobi (svd_core) já usados pelos
 * drivers xSTEVR/xGESVD, e não do MRRR, da bisseção ou do dqds da referência: os valores coincidem até o
 * arredondamento, mas o sinal dos vetores de xSTEMR e xBDSVDX não segue o do Accelerate (o xSTEIN normaliza como a
 * referência: maior componente positiva). ABSTOL/TRYRAC não mudam o resultado. xLAED4 resolve a equação secular por
 * bisseção com a origem no polo mais próximo (DELTA(j) = D(j) - lambda sem cancelamento); N = 2 vai para o xLAED5,
 * que devolve em DELTA o autovetor normalizado, como na referência. xLAESY com B = 0 devolve EVSCAL = 1.
 * Código original do mOS (MIT). */

/* arredonda para o tipo (float em s/c) */
static double x6_r(int flt, double v) { return flt ? (double)(float)v : v; }

/* ---------------------------------------------------------------- xSTEMR */
/* (jobz, range, n, d, e, vl, vu, il, iu, m, w, z, ldz, nzc, isuppz, tryrac, work, lwork, iwork, liwork, info) */
static void g_stemr(int k, int w, void **a) {
    INF(20);
    int jz = CH(0), rg = CH(1), wz = jz == 'V';
    long n = NI(2), il = NI(7), iu = NI(8), ldz = NI(12), nzc = NI(13), lw = NI(17), liw = NI(19);
    double vl = NR(5), vu = NR(6);
    int lq = lw == -1 || liw == -1, zq = nzc == -1;
    long lwmin = MAX(1, wz ? 18 * n : 12 * n), liwmin = MAX(1, wz ? 10 * n : 8 * n);
    CK(!wz && jz != 'N', "STEMR", 1);
    CK(rg != 'A' && rg != 'V' && rg != 'I', "STEMR", 2);
    CK(n < 0, "STEMR", 3);
    CK(rg == 'V' && n > 0 && vu <= vl, "STEMR", 7);
    CK(rg == 'I' && (il < 1 || il > n), "STEMR", 8);
    CK(rg == 'I' && (iu < il || iu > n), "STEMR", 9);
    CK(ldz < 1 || (wz && ldz < n), "STEMR", 13);
    CK(lw < lwmin && !lq, "STEMR", 17);
    CK(liw < liwmin && !lq, "STEMR", 19);
    wq(k, a[16], (double)lwmin);
    is(VI(18), 0, liwmin);
    double *d = n > 0 ? ldr(k, a[3], n) : 0, *e = n > 0 ? ldr(k, a[4], n) : 0;
    double *ev = 0;
    long nzcmin = 0;
    if (wz) {
        if (rg == 'A') nzcmin = n;
        else if (rg == 'I') nzcmin = iu - il + 1;
        else if (n > 0 && d && e) {
            ev = ral(n);
            if (ev) {
                for (long i = 0; i < n; i++) ev[i] = d[i];
                eig_steqr(n, ev, e, 0, 0, 0);
                for (long i = 0; i < n; i++) if (ev[i] > vl && ev[i] <= vu) nzcmin++;
            }
        }
    }
    free(ev);
    if (zq) { if (a[11]) sel(k, a[11], 0, CM((double)nzcmin, 0)); }
    else if (nzc < nzcmin) { free(d); free(e); XE("STEMR", 14); }
    if (lq || zq) { free(d); free(e); return; }
    is(VI(9), 0, 0);
    if (n == 0) { free(d); free(e); return; }
    cd *Z = wz ? zal(n * n) : 0;
    if (d && e && (!wz || Z)) {
        if (Z) for (long i = 0; i < n; i++) Z[i + i * n] = 1;
        long r = eig_steqr(n, d, e, Z, n, Z ? n : 0);
        is(info, 0, r);
        if (!r) sel_out(k, w, n, rg, vl, vu, il, iu, d, Z, a[9], a[10], wz ? a[11] : 0, ldz, wz ? a[14] : 0, 0);
    }
    free(d); free(e); free(Z);
}

/* ---------------------------------------------------------------- xSTEBZ */
/* (range, order, n, vl, vu, il, iu, abstol, d, e, m, nsplit, w, iblock, isplit, work, iwork, info) */
static void g_stebz(int k, int w, void **a) {
    INF(17);
    int rg = CH(0), od = CH(1), flt = KFLT(k);
    long n = NI(2), il = NI(5), iu = NI(6);
    double vl = NR(3), vu = NR(4);
    CK(rg != 'A' && rg != 'V' && rg != 'I', "STEBZ", 1);
    CK(od != 'B' && od != 'E', "STEBZ", 2);
    CK(n < 0, "STEBZ", 3);
    CK(rg == 'V' && vl >= vu, "STEBZ", 5);
    CK(rg == 'I' && (il < 1 || il > MAX(1, n)), "STEBZ", 6);
    CK(rg == 'I' && (iu < MIN(n, il) || iu > n), "STEBZ", 7);
    is(VI(10), 0, 0);
    if (n == 0) return;
    double *d = ldr(k, a[8], n), *e = ral(n), *ev = ral(n);
    if (e) for (long i = 0; i < n - 1; i++) e[i] = grl(k, a[9], i);   /* E tem n - 1 elementos */
    long *blk = lal(n), *ord = lal(n);
    unsigned char *pega = calloc((size_t)n, 1);
    if (!d || !e || !ev || !blk || !ord || !pega) { free(d); free(e); free(ev); free(blk); free(ord); free(pega); return; }
    double ulp = x5_ulp(flt), safemn = x5_safmin(flt);
    long ns = 0, ini = 0, falhou = 0;
    for (long j = 1; j <= n; j++) {
        int corta = j == n;
        if (!corta) {
            double t = e[j - 1] * e[j - 1];
            if (fabs(d[j] * d[j - 1]) * ulp * ulp + safemn > t) corta = 1;
        }
        if (!corta) continue;
        is(VI(14), ns, j);
        ns++;
        long bn = j - ini;
        for (long i = 0; i < bn; i++) { ev[ini + i] = d[ini + i]; blk[ini + i] = ns; }
        if (bn > 1 && eig_steqr(bn, &ev[ini], &e[ini], 0, 0, 0)) falhou = 1;
        ini = j;
    }
    is(VI(11), 0, ns);
    /* ordem global crescente (estável na ordem dos blocos) */
    for (long i = 0; i < n; i++) {
        long t = i;
        while (t > 0 && ev[ord[t - 1]] > ev[i]) { ord[t] = ord[t - 1]; t--; }
        ord[t] = i;
    }
    for (long r = 0; r < n; r++) {
        long i = ord[r];
        pega[i] = rg == 'A' || (rg == 'V' && ev[i] > vl && ev[i] <= vu) || (rg == 'I' && r + 1 >= il && r + 1 <= iu);
    }
    long m = 0;
    for (long r = 0; r < n; r++) {
        long i = od == 'E' ? ord[r] : r;
        if (!pega[i]) continue;
        srl(k, a[12], m, x6_r(flt, ev[i]));
        is(VI(13), m, blk[i]);
        m++;
    }
    is(VI(10), 0, m);
    if (falhou) is(info, 0, 1);
    free(d); free(e); free(ev); free(blk); free(ord); free(pega);
}

/* ---------------------------------------------------------------- xSTEIN */
/* (n, d, e, m, w, iblock, isplit, z, ldz, work, iwork, ifail, info); Z complexo em c/z, vetores reais */
static void g_stein(int k, int w, void **a) {
    INF(12);
    long n = NI(0), m = NI(3), ldz = NI(8);
    for (long j = 0; j < m; j++) is(VI(11), j, 0);
    CK(n < 0, "STEIN", 1);
    CK(m < 0 || m > n, "STEIN", 4);
    CK(ldz < MAX(1, n), "STEIN", 9);
    for (long j = 1; j < m; j++) {
        long b1 = ig(VI(5), j - 1), b2 = ig(VI(5), j);
        CK(b2 < b1, "STEIN", 6);
        CK(b2 == b1 && grl(k, a[4], j) < grl(k, a[4], j - 1), "STEIN", 5);
    }
    if (n == 0 || m == 0) return;
    if (n == 1) { sel(k, a[7], 0, CM(1, 0)); return; }
    long falhas = 0, j = 0;
    while (j < m) {
        long b = ig(VI(5), j), jf = j;
        while (j < m && ig(VI(5), j) == b) j++;
        long s = b > 1 ? ig(VI(6), b - 2) : 0, en = b >= 1 ? ig(VI(6), b - 1) : 0, bn = en - s;
        if (b < 1 || bn <= 0 || en > n) {
            for (long t = jf; t < j; t++) { is(VI(11), falhas, t + 1); falhas++; }
            continue;
        }
        double *dv = ral(bn), *ev = ral(bn);
        cd *Z = zal(bn * bn);
        unsigned char *usado = calloc((size_t)bn, 1);
        long r = 1;
        if (dv && ev && Z && usado) {
            for (long i = 0; i < bn; i++) {
                dv[i] = grl(k, a[1], s + i);
                if (i < bn - 1) ev[i] = grl(k, a[2], s + i);
                Z[i + i * bn] = 1;
            }
            r = eig_steqr(bn, dv, ev, Z, bn, bn);
        }
        for (long t = jf; t < j; t++) {
            if (r) { is(VI(11), falhas, t + 1); falhas++; continue; }
            double wt = grl(k, a[4], t);
            long best = -1;
            for (int livre = 1; livre >= 0 && best < 0; livre--)
                for (long i = 0; i < bn; i++) {
                    if (livre && usado[i]) continue;
                    if (best < 0 || fabs(dv[i] - wt) < fabs(dv[best] - wt)) best = i;
                }
            usado[best] = 1;
            long jm = 0;
            for (long i = 1; i < bn; i++) if (fabs(CR(Z[i + best * bn])) > fabs(CR(Z[jm + best * bn]))) jm = i;
            double sg = CR(Z[jm + best * bn]) < 0 ? -1 : 1;
            for (long i = 0; i < n; i++) sel(k, a[7], i + t * ldz, CM(0, 0));
            for (long i = 0; i < bn; i++) sel(k, a[7], s + i + t * ldz, CM(sg * CR(Z[i + best * bn]), 0));
        }
        free(dv); free(ev); free(Z); free(usado);
    }
    is(info, 0, falhas);
}

/* ---------------------------------------------------------------- xBDSVDX */
/* (uplo, jobz, range, n, d, e, vl, vu, il, iu, ns, s, z, ldz, work, iwork, info); Z (2n x ns): U em cima, V embaixo */
static void g_bdsvdx(int k, int w, void **a) {
    INF(16);
    int up = CH(0), jz = CH(1), rg = CH(2), wz = jz == 'V', flt = KFLT(k);
    long n = NI(3), il = NI(8), iu = NI(9), ldz = NI(13);
    double vl = NR(6), vu = NR(7);
    CK(up != 'U' && up != 'L', "BDSVDX", 1);
    CK(!wz && jz != 'N', "BDSVDX", 2);
    CK(rg != 'A' && rg != 'V' && rg != 'I', "BDSVDX", 3);
    CK(n < 0, "BDSVDX", 4);
    if (n > 0) {
        if (rg == 'V') { CK(vl < 0, "BDSVDX", 7); CK(vu <= vl, "BDSVDX", 8); }
        else if (rg == 'I') { CK(il < 1 || il > MAX(1, n), "BDSVDX", 9); CK(iu < MIN(n, il) || iu > n, "BDSVDX", 10); }
    }
    CK(ldz < 1 || (wz && ldz < 2 * n), "BDSVDX", 14);
    is(VI(10), 0, 0);
    if (n == 0) return;
    if (n == 1) {
        double d0 = grl(k, a[4], 0), s0 = fabs(d0);
        if (rg != 'V' || (vl < s0 && vu >= s0)) {
            is(VI(10), 0, 1);
            srl(k, a[11], 0, s0);
            if (wz) { srl(k, a[12], 0, d0 < 0 ? -1 : 1); srl(k, a[12], 1, 1); }
        }
        return;
    }
    cd *B = zal(n * n), *U = wz ? zal(n * n) : 0, *VH = wz ? zal(n * n) : 0;
    double *s = ral(n);
    if (B && s && (!wz || (U && VH))) {
        for (long i = 0; i < n; i++) {
            B[i + i * n] = grl(k, a[4], i);
            if (i < n - 1) {
                double ei = grl(k, a[5], i);
                if (up == 'U') B[i + (i + 1) * n] = ei; else B[(i + 1) + i * n] = ei;
            }
        }
        long r = svd_core(n, n, B, n, s, U, n, wz ? n : 0, VH, n, wz ? n : 0);
        /* decrescente, levando U e VH junto */
        for (long i = 0; i < n - 1; i++) {
            long t = i;
            for (long j2 = i + 1; j2 < n; j2++) if (s[j2] > s[t]) t = j2;
            if (t != i) {
                double x = s[i]; s[i] = s[t]; s[t] = x;
                if (wz) { zswapr(n, &U[i * n], 1, &U[t * n], 1); zswapr(n, &VH[i], n, &VH[t], n); }
            }
        }
        long ns = 0;
        for (long i = 0; i < n; i++) {
            double v = x6_r(flt, s[i]);
            int ok = rg == 'A' || (rg == 'V' && v > vl && v <= vu) || (rg == 'I' && i + 1 >= il && i + 1 <= iu);
            if (!ok) continue;
            srl(k, a[11], ns, v);
            if (wz) {
                for (long q = 0; q < n; q++) {
                    srl(k, a[12], q + ns * ldz, CR(U[q + i * n]));
                    srl(k, a[12], n + q + ns * ldz, CR(VH[i + q * n]));
                }
            }
            ns++;
        }
        is(VI(10), 0, ns);
        if (r) is(info, 0, 1);
    }
    free(B); free(U); free(VH); free(s);
}

/* ---------------------------------------------------------------- xLASQ1 */
/* (n, d, e, work, info): valores singulares da bidiagonal superior, decrescentes em D */
static void g_lasq1(int k, int w, void **a) {
    INF(4);
    long n = NI(0);
    CK(n < 0, "LASQ1", 1);
    if (n == 0) return;
    if (n == 1) { srl(k, a[1], 0, fabs(grl(k, a[1], 0))); return; }
    if (n == 2) {
        double smin, smax;
        la_las2(grl(k, a[1], 0), grl(k, a[2], 0), grl(k, a[1], 1), &smin, &smax);
        srl(k, a[1], 0, smax);
        srl(k, a[1], 1, smin);
        return;
    }
    cd *B = zal(n * n);
    double *s = ral(n);
    if (B && s) {
        for (long i = 0; i < n; i++) {
            B[i + i * n] = grl(k, a[1], i);
            if (i < n - 1) B[i + (i + 1) * n] = grl(k, a[2], i);
        }
        long r = svd_core(n, n, B, n, s, 0, 0, 0, 0, 0, 0);
        la_sortd(s, n, 0, 0, 0, 0);
        str_(k, a[1], s, n);
        if (r) is(info, 0, 1);
    }
    free(B); free(s);
}

/* ---------------------------------------------------------------- xLARRC e xLARRK */
/* (jobt, n, vl, vu, d, e, pivmin, eigcnt, lcnt, rcnt, info): contagem de Sturm em VL e VU */
static void g_larrc(int k, int w, void **a) {
    INF(10);
    int jt = CH(0), flt = KFLT(k);
    long n = NI(1), lc = 0, rc = 0;
    double vl = NR(2), vu = NR(3);
    is(VI(8), 0, 0); is(VI(9), 0, 0); is(VI(7), 0, 0);
    if (n <= 0) return;
    if (jt == 'T') {
        double lp = x6_r(flt, grl(k, a[4], 0) - vl), rp = x6_r(flt, grl(k, a[4], 0) - vu);
        if (lp <= 0) lc++;
        if (rp <= 0) rc++;
        for (long i = 0; i < n - 1; i++) {
            double ei = grl(k, a[5], i), t = x6_r(flt, ei * ei), di = grl(k, a[4], i + 1);
            lp = x6_r(flt, x6_r(flt, di - vl) - x6_r(flt, t / lp));
            rp = x6_r(flt, x6_r(flt, di - vu) - x6_r(flt, t / rp));
            if (lp <= 0) lc++;
            if (rp <= 0) rc++;
        }
    } else {
        double sl = -vl, su = -vu;
        for (long i = 0; i < n - 1; i++) {
            double di = grl(k, a[4], i), ei = grl(k, a[5], i);
            double lp = x6_r(flt, di + sl), rp = x6_r(flt, di + su);
            if (lp <= 0) lc++;
            if (rp <= 0) rc++;
            double t = x6_r(flt, x6_r(flt, ei * di) * ei), t2 = x6_r(flt, t / lp);
            sl = t2 == 0 ? x6_r(flt, t - vl) : x6_r(flt, x6_r(flt, sl * t2) - vl);
            t2 = x6_r(flt, t / rp);
            su = t2 == 0 ? x6_r(flt, t - vu) : x6_r(flt, x6_r(flt, su * t2) - vu);
        }
        double dn = grl(k, a[4], n - 1);
        if (x6_r(flt, dn + sl) <= 0) lc++;
        if (x6_r(flt, dn + su) <= 0) rc++;
    }
    is(VI(8), 0, lc); is(VI(9), 0, rc); is(VI(7), 0, rc - lc);
}
/* (n, iw, gl, gu, d, e2, pivmin, reltol, w, werr, info): o IW-ésimo autovalor por bisseção; INFO = -1 se não convergir */
static void g_larrk(int k, int w, void **a) {
    INF(10);
    int flt = KFLT(k);
    long n = NI(0), iw = NI(1);
    if (n <= 0) return;
    double gl = NR(2), gu = NR(3), pivmin = NR(6), rtoli = NR(7), eps = x5_ulp(flt), fudge = 2;
    double tnorm = MAX(fabs(gl), fabs(gu)), atoli = fudge * 2 * pivmin;
    long itmax = (long)((log(tnorm + pivmin) - log(pivmin)) / log(2.0)) + 2, it = 0;
    double left = x6_r(flt, gl - fudge * tnorm * eps * (double)n - fudge * 2 * pivmin);
    double right = x6_r(flt, gu + fudge * tnorm * eps * (double)n + fudge * 2 * pivmin);
    long st = -1;
    for (;;) {
        double t1 = fabs(right - left), t2 = MAX(fabs(right), fabs(left));
        if (t1 < MAX(MAX(atoli, pivmin), rtoli * t2)) { st = 0; break; }
        if (it > itmax) break;
        it++;
        double mid = x6_r(flt, 0.5 * (left + right));
        long neg = 0;
        double t = x6_r(flt, grl(k, a[4], 0) - mid);
        if (fabs(t) < pivmin) t = -pivmin;
        if (t <= 0) neg++;
        for (long i = 1; i < n; i++) {
            t = x6_r(flt, x6_r(flt, grl(k, a[4], i) - x6_r(flt, grl(k, a[5], i - 1) / t)) - mid);
            if (fabs(t) < pivmin) t = -pivmin;
            if (t <= 0) neg++;
        }
        if (neg >= iw) right = mid; else left = mid;
    }
    is(info, 0, st);
    srl(k, a[8], 0, 0.5 * (left + right));
    srl(k, a[9], 0, 0.5 * fabs(right - left));
}

/* ---------------------------------------------------------------- equação secular (xLAED4, xLAED5, xLAED6) */
/* 2 x 2: DELTA recebe o autovetor normalizado */
static void x6_laed5(long i, const double *d, const double *z, double *delta, double rho, double *dlam) {
    double del = d[1] - d[0], z1 = z[0] * z[0], z2 = z[1] * z[1], tau, b, c;
    if (i == 1) {
        double wv = 1 + 2 * rho * (z2 - z1) / del;
        if (wv > 0) {
            b = del + rho * (z1 + z2);
            c = rho * z1 * del;
            tau = 2 * c / (b + sqrt(fabs(b * b - 4 * c)));
            *dlam = d[0] + tau;
            delta[0] = -z[0] / tau;
            delta[1] = z[1] / (del - tau);
        } else {
            b = -del + rho * (z1 + z2);
            c = rho * z2 * del;
            tau = b > 0 ? -2 * c / (b + sqrt(b * b + 4 * c)) : (b - sqrt(b * b + 4 * c)) / 2;
            *dlam = d[1] + tau;
            delta[0] = -z[0] / (del + tau);
            delta[1] = -z[1] / tau;
        }
    } else {
        b = -del + rho * (z1 + z2);
        c = rho * z2 * del;
        tau = b > 0 ? (b + sqrt(b * b + 4 * c)) / 2 : 2 * c / (-b + sqrt(b * b + 4 * c));
        *dlam = d[1] + tau;
        delta[0] = -z[0] / (del + tau);
        delta[1] = -z[1] / tau;
    }
    double t = sqrt(delta[0] * delta[0] + delta[1] * delta[1]);
    delta[0] /= t;
    delta[1] /= t;
}
static void g_laed5(int k, int w, void **a) {
    long i = NI(0);
    double d[2] = {grl(k, a[1], 0), grl(k, a[1], 1)}, z[2] = {grl(k, a[2], 0), grl(k, a[2], 1)}, dl[2], lam;
    x6_laed5(i, d, z, dl, NR(4), &lam);
    srl(k, a[3], 0, dl[0]); srl(k, a[3], 1, dl[1]);
    srl(k, a[5], 0, lam);
}
/* (n, i, d, z, delta, rho, dlam, info): I-ésimo autovalor de D + rho z z^T (D crescente, rho > 0) */
static void g_laed4(int k, int w, void **a) {
    INF(7);
    long n = NI(0), i = NI(1);
    double rho = NR(5);
    if (n <= 0) return;
    double *d = ldr(k, a[2], n), *z = ldr(k, a[3], n), *dd = ral(n);
    if (!d || !z || !dd) { free(d); free(z); free(dd); return; }
    if (n == 1) {
        srl(k, a[6], 0, d[0] + rho * z[0] * z[0]);
        srl(k, a[4], 0, 1);
    } else if (n == 2) {
        double dl[2], lam;
        x6_laed5(i, d, z, dl, rho, &lam);
        srl(k, a[4], 0, dl[0]); srl(k, a[4], 1, dl[1]);
        srl(k, a[6], 0, lam);
    } else {
        long ii = i - 1;
        double org, lo, hi, zz = 0;
        for (long j = 0; j < n; j++) zz += z[j] * z[j];
        if (ii < n - 1) {
            double mid = 0.5 * (d[ii] + d[ii + 1]), f = 1;
            for (long j = 0; j < n; j++) f += rho * z[j] * z[j] / (d[j] - mid);
            if (f >= 0) { org = d[ii]; lo = 0; hi = 0.5 * (d[ii + 1] - d[ii]); }
            else { org = d[ii + 1]; lo = -0.5 * (d[ii + 1] - d[ii]); hi = 0; }
        } else { org = d[n - 1]; lo = 0; hi = rho * zz; }
        for (long j = 0; j < n; j++) dd[j] = d[j] - org;
        for (int it = 0; it < 400; it++) {
            double mid = 0.5 * (lo + hi);
            if (mid <= lo || mid >= hi) break;
            double g = 1;
            for (long j = 0; j < n; j++) g += rho * z[j] * z[j] / (dd[j] - mid);
            if (g < 0) lo = mid; else hi = mid;
        }
        double tau = 0.5 * (lo + hi);
        for (long j = 0; j < n; j++) srl(k, a[4], j, dd[j] - tau);
        srl(k, a[6], 0, org + tau);
    }
    free(d); free(z); free(dd);
}
/* (kniter, orgati, rho, d(3), z(3), finit, tau, info): raiz de rho + sum z(i)/(d(i) - x) entre d(2) e d(3) (orgati)
 * ou entre d(1) e d(2) */
static void g_laed6(int k, int w, void **a) {
    INF(7);
    int org = NI(1) != 0;
    double rho = NR(2), d[3], z[3];
    for (int i = 0; i < 3; i++) { d[i] = grl(k, a[3], i); z[i] = grl(k, a[4], i); }
    double lo = org ? d[1] : d[0], hi = org ? d[2] : d[1];
    for (int it = 0; it < 400; it++) {
        double mid = 0.5 * (lo + hi);
        if (mid <= lo || mid >= hi) break;
        double f = rho;
        for (int i = 0; i < 3; i++) f += z[i] / (d[i] - mid);
        if (f < 0) lo = mid; else hi = mid;
    }
    srl(k, a[6], 0, 0.5 * (lo + hi));
}

/* ---------------------------------------------------------------- xLAESY (c, z) */
static cd x6_csqrt(cd v) {
    double x = CR(v), y = CI(v), r = cab(v);
    if (r == 0) return CM(0, 0);
    double t = sqrt(0.5 * (r + fabs(x)));
    if (x >= 0) return CM(t, y / (2 * t));
    return CM(fabs(y) / (2 * t), y >= 0 ? t : -t);
}
/* (a, b, c, rt1, rt2, evscal, cs1, sn1): autodecomposição da simétrica complexa [[A, B], [B, C]] */
static void g_laesy(int k, int w, void **a) {
    (void)w;
    cd A = gel(k, a[0], 0), B = gel(k, a[1], 0), C = gel(k, a[2], 0), rt1, rt2, ev, cs1, sn1;
    if (cab(B) == 0) {
        rt1 = A; rt2 = C;
        if (cab(rt1) < cab(rt2)) { cd t = rt1; rt1 = rt2; rt2 = t; cs1 = 0; sn1 = 1; }
        else { cs1 = 1; sn1 = 0; }
        ev = 1;
    } else {
        cd s = csc(0.5, A + C), t = csc(0.5, A - C);
        double babs = cab(B), tabs = cab(t), zm = MAX(babs, tabs);
        if (zm > 0) {
            cd tz = csc(1 / zm, t), bz = csc(1 / zm, B);
            t = csc(zm, x6_csqrt(cmul(tz, tz) + cmul(bz, bz)));
        }
        rt1 = s + t; rt2 = s - t;
        if (cab(rt1) < cab(rt2)) { cd x = rt1; rt1 = rt2; rt2 = x; }
        sn1 = cdv(rt1 - A, B);
        tabs = cab(sn1);
        if (tabs > 1) {
            cd q = csc(1 / tabs, sn1);
            t = csc(tabs, x6_csqrt(CM(1 / (tabs * tabs), 0) + cmul(q, q)));
        } else t = x6_csqrt(CM(1, 0) + cmul(sn1, sn1));
        if (cab(t) >= 0.1) { ev = cdv(CM(1, 0), t); cs1 = ev; sn1 = cmul(sn1, ev); }
        else { ev = 0; cs1 = 0; }
    }
    sel(k, a[3], 0, rt1); sel(k, a[4], 0, rt2); sel(k, a[5], 0, ev); sel(k, a[6], 0, cs1); sel(k, a[7], 0, sn1);
}

/* ---------------------------------------------------------------- xORM22 / xUNM22 */
/* (side, trans, m, n, n1, n2, q, ldq, c, ldc, work, lwork, info): Q = [Q11 Q12; Q21 Q22] com Q12 (n1 x n1)
 * triangular inferior e Q21 (n2 x n2) triangular superior; só essas partes de Q são lidas */
static void g_orm22(int k, int w, void **a) {
    INF(12);
    int sd = CH(0), tr = CH(1), cplx = KCPLX(k), left = sd == 'L';
    long m = NI(2), n = NI(3), n1 = NI(4), n2 = NI(5), ldq = NI(7), ldc = NI(9), lw = NI(11);
    const char *nm = cplx ? "UNM22" : "ORM22";
    long nq = left ? m : n, nw = (n1 == 0 || n2 == 0) ? 1 : nq;
    CK(!left && sd != 'R', nm, 1);
    CK(tr != 'N' && tr != (cplx ? 'C' : 'T'), nm, 2);
    CK(m < 0, nm, 3);
    CK(n < 0, nm, 4);
    CK(n1 < 0 || n1 + n2 != nq, nm, 5);
    CK(n2 < 0, nm, 6);
    CK(ldq < MAX(1, nq), nm, 8);
    CK(ldc < MAX(1, m), nm, 10);
    CK(lw < nw && lw != -1, nm, 12);
    wq(k, a[10], (double)(m * n));
    if (lw == -1) return;
    if (m == 0 || n == 0) { wq(k, a[10], 1); return; }
    cd *Q = zal(nq * nq), *C = ldm(k, a[8], ldc, m, n), *R = zal(m * n);
    if (Q && C && R) {
        for (long j = 0; j < nq; j++)
            for (long i = 0; i < nq; i++) {
                int usa = i < n1 ? (j < n2 || i >= j - n2) : (j >= n2 || i - n1 <= j);
                if (usa) Q[i + j * nq] = gel(k, a[6], i + j * ldq);
            }
        int md = tr == 'N' ? 0 : (cplx ? 2 : 1);
        if (left) lz_gemm(md, 0, m, n, m, CM(1, 0), Q, nq, C, m, CM(0, 0), R, m);
        else lz_gemm(0, md, m, n, n, CM(1, 0), C, m, Q, nq, CM(0, 0), R, m);
        stm(k, a[8], ldc, R, m, n);
    }
    free(Q); free(C); free(R);
}
