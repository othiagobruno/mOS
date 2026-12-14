/*
 * mOS — LAPACK (accelerate_lapackref.c): auxiliares. Tudo em cd, índices a partir de 0. Código original do mOS (MIT).
 */

/* ---------------------------------------------------------------- constantes da máquina (xLAMCH) */
static double la_lamch(const char *c, int flt) {
    int x = upc(c);
    if (flt)
        switch (x) {
        case 'E': return 5.9604644775390625e-08;   /* 2^-24 (arredondamento) */
        case 'S': case 'U': return 1.17549435082228751e-38;
        case 'B': return 2;
        case 'P': return 1.1920928955078125e-07;   /* eps * base */
        case 'N': return 24;
        case 'R': return 1;
        case 'M': return -125;
        case 'L': return 128;
        case 'O': return 3.40282346638528860e+38;
        default: return 0;
        }
    switch (x) {
    case 'E': return EPSD;
    case 'S': case 'U': return SFMIN;
    case 'B': return 2;
    case 'P': return 2.2204460492503131e-16;
    case 'N': return 53;
    case 'R': return 1;
    case 'M': return -1021;
    case 'L': return 1024;
    case 'O': return 1.7976931348623157e+308;
    default: return 0;
    }
}
static double la_lapy2(double x, double y) {
    if (x != x) return x;
    if (y != y) return y;
    return hypot(x, y);
}
static double la_lapy3(double x, double y, double z) {
    double xa = fabs(x), ya = fabs(y), za = fabs(z), w = MAX(xa, MAX(ya, za));
    if (w == 0) return xa + ya + za;
    return w * sqrt((xa / w) * (xa / w) + (ya / w) * (ya / w) + (za / w) * (za / w));
}

/* ---------------------------------------------------------------- refletores de Householder */
/* H^H [alpha; x] = [beta; 0], H = I - tau v v^H, v = [1; x']. Devolve tau; alpha vira beta (real). */
static cd z_larfg(long n, cd *alpha, cd *x, long inc) {
    if (n <= 0) return 0;   /* n = 1 com alpha complexo ainda gera o refletor que deixa alpha real (como o ZLARFG) */
    double xnorm = lz_nrm2(n - 1, x, inc), ar = CR(*alpha), ai = CI(*alpha);
    if (xnorm == 0 && ai == 0) return 0;
    double beta = -__builtin_copysign(la_lapy3(ar, ai, xnorm), ar);
    double safmin = SFMIN / EPSD, rsafmn = 1 / safmin;
    int knt = 0;
    if (fabs(beta) < safmin) {
        do {
            knt++;
            for (long i = 0; i < n - 1; i++) x[i * inc] = csc(rsafmn, x[i * inc]);
            beta *= rsafmn; ar *= rsafmn; ai *= rsafmn;
        } while (fabs(beta) < safmin && knt < 20);
        xnorm = lz_nrm2(n - 1, x, inc);
        beta = -__builtin_copysign(la_lapy3(ar, ai, xnorm), ar);
    }
    cd tau = CM((beta - ar) / beta, -ai / beta);
    cd s = cdv(CM(1, 0), CM(ar - beta, ai));
    lz_scal(n - 1, s, x, inc);
    for (int j = 0; j < knt; j++) beta *= safmin;
    *alpha = CM(beta, 0);
    return tau;
}
/* C = H C, H = I - tau v v^H (C m x n, v com passo inc) */
static void larf_l(long m, long n, const cd *v, long inc, cd tau, cd *C, long ldc) {
    if (cz(tau) || m <= 0 || n <= 0) return;
    for (long j = 0; j < n; j++) {
        cd w = 0;
        for (long i = 0; i < m; i++) w += cmul(ccj(v[i * inc]), C[i + j * ldc]);
        w = cmul(tau, w);
        for (long i = 0; i < m; i++) C[i + j * ldc] -= cmul(v[i * inc], w);
    }
}
/* C = C H */
static void larf_r(long m, long n, const cd *v, long inc, cd tau, cd *C, long ldc) {
    if (cz(tau) || m <= 0 || n <= 0) return;
    for (long i = 0; i < m; i++) {
        cd w = 0;
        for (long j = 0; j < n; j++) w += cmul(C[i + j * ldc], v[j * inc]);
        w = cmul(tau, w);
        for (long j = 0; j < n; j++) C[i + j * ldc] -= cmul(w, ccj(v[j * inc]));
    }
}
/* V explícito (n x k por colunas, ou k x n por linhas vira colunas): unidade e zeros implícitos do xLARFT */
static cd *v_expl(int fwd, int col, long n, long k, const cd *V, long ldv) {
    cd *W = zal(n * k);   /* colunas: W(:, i) = v_i (n x k) */
    if (!W) return 0;
    for (long i = 0; i < k; i++)
        for (long r = 0; r < n; r++) {
            cd x = col ? V[r + i * ldv] : ccj(V[i + r * ldv]);
            long one = fwd ? i : n - k + i;
            if (r == one) x = 1;
            else if (fwd ? r < one : r > one) x = 0;
            W[r + i * n] = x;
        }
    return W;
}
/* T (k x k) do refletor em bloco: fwd: H(1)...H(k) = I - V T V^H (T superior); senão H(k)...H(1) (T inferior).
 * Por linhas (storev = R) os v_i são as linhas de V (conjugadas, como no xLARFT). */
static void z_larft(int fwd, int col, long n, long k, const cd *V, long ldv, const cd *tau, cd *T, long ldt) {
    cd *W = v_expl(fwd, col, n, k, V, ldv);
    if (!W) return;
    if (fwd) {
        for (long i = 0; i < k; i++) {
            for (long r = 0; r < k; r++) if (r > i) T[r + i * ldt] = 0;
            T[i + i * ldt] = tau[i];
            if (i == 0) continue;
            cd *g = zal(i);
            for (long l = 0; l < i; l++) {
                cd s = 0;
                for (long r = 0; r < n; r++) s += cmul(ccj(W[r + l * n]), W[r + i * n]);
                g[l] = cmul(-tau[i], s);
            }
            for (long r = 0; r < i; r++) {
                cd s = 0;
                for (long l = r; l < i; l++) s += cmul(T[r + l * ldt], g[l]);
                T[r + i * ldt] = cz(tau[i]) ? 0 : s;
            }
            free(g);
        }
    } else {
        for (long i = k - 1; i >= 0; i--) {
            for (long r = 0; r < i; r++) T[r + i * ldt] = 0;
            T[i + i * ldt] = tau[i];
            if (i == k - 1) continue;
            long q = k - 1 - i;
            cd *g = zal(q);
            for (long l = 0; l < q; l++) {
                cd s = 0;
                for (long r = 0; r < n; r++) s += cmul(ccj(W[r + (i + 1 + l) * n]), W[r + i * n]);
                g[l] = cmul(-tau[i], s);
            }
            for (long r = i + 1; r < k; r++) {
                cd s = 0;
                for (long l = i + 1; l <= r; l++) s += cmul(T[r + l * ldt], g[l - i - 1]);
                T[r + i * ldt] = cz(tau[i]) ? 0 : s;
            }
            free(g);
        }
    }
    free(W);
}
/* aplica H = I - V T V^H (ou H^H) pela esquerda ou direita em C m x n (xLARFB) */
static void z_larfb(int left, int trans, int fwd, int col, long m, long n, long k, const cd *V, long ldv,
                    const cd *T, long ldt, cd *C, long ldc) {
    long q = left ? m : n;
    if (m <= 0 || n <= 0 || k <= 0) return;
    cd *W = v_expl(fwd, col, q, k, V, ldv), *Tm = zal(k * k), *Y = zal(k * (left ? n : m));
    if (!W || !Tm || !Y) { free(W); free(Tm); free(Y); return; }
    for (long j = 0; j < k; j++)
        for (long i = 0; i < k; i++) {
            int tri = fwd ? i <= j : i >= j;
            cd t = tri ? T[i + j * ldt] : 0;
            Tm[i + j * k] = t;
        }
    if (left) {
        /* Y = V^H C (k x n); C -= V op(T) Y; op = T (H) ou T^H (H^H) */
        lz_gemm(2, 0, k, n, m, 1, W, q, C, ldc, 0, Y, k);
        cd *Z = zal(k * n);
        lz_gemm(trans ? 2 : 0, 0, k, n, k, 1, Tm, k, Y, k, 0, Z, k);
        lz_gemm(0, 0, m, n, k, -1, W, q, Z, k, 1, C, ldc);
        free(Z);
    } else {
        /* Y = C V (m x k); C -= Y op(T) V^H */
        lz_gemm(0, 0, m, k, n, 1, C, ldc, W, q, 0, Y, m);
        cd *Z = zal(m * k);
        lz_gemm(0, trans ? 2 : 0, m, k, k, 1, Y, m, Tm, k, 0, Z, m);
        lz_gemm(0, 2, m, n, k, -1, Z, m, W, q, 1, C, ldc);
        free(Z);
    }
    free(W); free(Tm); free(Y);
}

/* ---------------------------------------------------------------- normas */
/* norm: 'M' maior |a|, '1'/'O' maior soma de coluna, 'I' maior soma de linha, 'F'/'E' Frobenius */
static int nkind(const char *c) {
    int x = upc(c);
    return x == 'M' ? 0 : (x == '1' || x == 'O') ? 1 : x == 'I' ? 2 : (x == 'F' || x == 'E') ? 3 : -1;
}
static double nrm_full(int nk, long m, long n, const cd *A, long lda) {
    double v = 0;
    if (m <= 0 || n <= 0) return 0;
    if (nk == 0) {
        for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) { double t = cab(A[i + j * lda]); if (t > v || t != t) v = t; }
    } else if (nk == 1) {
        for (long j = 0; j < n; j++) { double s = 0; for (long i = 0; i < m; i++) s += cab(A[i + j * lda]); if (s > v || s != s) v = s; }
    } else if (nk == 2) {
        double *w = ral(m);
        for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) w[i] += cab(A[i + j * lda]);
        for (long i = 0; i < m; i++) if (w[i] > v || w[i] != w[i]) v = w[i];
        free(w);
    } else {
        double scale = 0, ssq = 1;
        for (long j = 0; j < n; j++) {
            double p[2];
            for (long i = 0; i < m; i++) {
                p[0] = CR(A[i + j * lda]); p[1] = CI(A[i + j * lda]);
                for (int t = 0; t < 2; t++)
                    if (p[t] != 0) {
                        double a = fabs(p[t]);
                        if (scale < a) { ssq = 1 + ssq * (scale / a) * (scale / a); scale = a; }
                        else ssq += (a / scale) * (a / scale);
                    }
            }
        }
        v = scale * sqrt(ssq);
    }
    return v;
}
/* tridiagonal: dl (n-1), d (n), du (n-1); simétrica/hermitiana: du = conj(dl) */
static double nrm_tri(int nk, long n, const cd *dl, const cd *d, const cd *du) {
    if (n <= 0) return 0;
    cd *A = zal(3 * n);   /* colunas: sub, diag, super */
    for (long i = 0; i < n; i++) { A[i] = i < n - 1 ? dl[i] : 0; A[n + i] = d[i]; A[2 * n + i] = i < n - 1 ? du[i] : 0; }
    double v = 0;
    if (nk == 0) { for (long i = 0; i < 3 * n; i++) { double t = cab(A[i]); if (t > v || t != t) v = t; } }
    else if (nk == 1 || nk == 2) {
        /* coluna j: du(j-1), d(j), dl(j); linha i: dl(i-1), d(i), du(i) */
        for (long j = 0; j < n; j++) {
            double s = cab(d[j]);
            if (nk == 1) { if (j > 0) s += cab(du[j - 1]); if (j < n - 1) s += cab(dl[j]); }
            else { if (j > 0) s += cab(dl[j - 1]); if (j < n - 1) s += cab(du[j]); }
            if (s > v || s != s) v = s;
        }
    } else v = nrm_full(3, 3 * n, 1, A, 3 * n);
    free(A);
    return v;
}

/* ---------------------------------------------------------------- cópias, escalas, permutações */
/* uplo: 'U' = 1, 'L' = 0, outro = -1 (matriz toda) */
static int uplo3(const char *c) { int x = upc(c); return x == 'U' ? 1 : x == 'L' ? 0 : -1; }
/* laswp: troca de linhas k1..k2 (0-based) conforme ipiv (1-based), com passo incx */
static void z_laswp(long n, cd *A, long lda, long k1, long k2, iv ipiv, long incx) {
    if (incx == 0) return;
    long ix0, i1, i2, inc;
    if (incx > 0) { ix0 = k1; i1 = k1; i2 = k2; inc = 1; }
    else { ix0 = k1 + (k1 - k2) * incx; i1 = k2; i2 = k1; inc = -1; }
    long ix = ix0;
    for (long i = i1; inc > 0 ? i <= i2 : i >= i2; i += inc) {
        long ip = ig(ipiv, ix) - 1;
        if (ip != i) zswapr(n, &A[i], lda, &A[ip], lda);
        ix += incx;
    }
}
/* lascl: A = A * (cto / cfrom) sem estouro, na região do tipo (G, L, U, H, B, Q, Z) */
static int z_lascl(int ty, long kl, long ku, double cfrom, double cto, long m, long n, cd *A, long lda) {
    double smlnum = SFMIN, bignum = 1 / smlnum, cfromc = cfrom, ctoc = cto, mul;
    int done;
    if (cfrom == 0 || cfrom != cfrom || cto != cto) return -4;
    do {
        double cfrom1 = cfromc * smlnum;
        if (cfrom1 == cfromc) { mul = ctoc / cfromc; done = 1; }
        else {
            double cto1 = ctoc / bignum;
            if (cto1 == ctoc) { mul = ctoc; done = 1; cfromc = 1; }
            else if (fabs(cfrom1) > fabs(ctoc) && ctoc != 0) { mul = smlnum; done = 0; cfromc = cfrom1; }
            else if (fabs(cto1) > fabs(cfromc)) { mul = bignum; done = 0; ctoc = cto1; }
            else { mul = ctoc / cfromc; done = 1; if (mul == 1) return 0; }
        }
        for (long j = 0; j < n; j++) {
            long i0 = 0, i1 = m - 1;
            switch (ty) {
            case 'L': i0 = j; break;
            case 'U': i1 = MIN(j, m - 1); break;
            case 'H': i1 = MIN(j + 1, m - 1); break;
            case 'B': i0 = 0; i1 = MIN(kl, n - 1 - j); break;
            case 'Q': i0 = MAX(ku - j, 0); i1 = ku; break;
            case 'Z': i0 = MAX(kl + ku - j, kl); i1 = MIN(2 * kl + ku, kl + ku + m - 1 - j); break;
            default: break;
            }
            for (long i = i0; i <= i1; i++) A[i + j * lda] = csc(mul, A[i + j * lda]);
        }
    } while (!done);
    return 0;
}

/* ---------------------------------------------------------------- rotações e problemas 2 x 2 */
/* lartg real: [c s; -s c] [f; g] = [r; 0] (como a 3.10) */
static void la_lartg(double f, double g, double *c, double *s, double *r) {
    if (g == 0) { *c = 1; *s = 0; *r = f; }
    else if (f == 0) { *c = 0; *s = __builtin_copysign(1.0, g); *r = fabs(g); }
    else {
        double d = hypot(f, g);
        *c = fabs(f) / d; *r = __builtin_copysign(d, f); *s = g / *r;
    }
}
/* lartg complexo: c real, s e r complexos */
static void z_lartg(cd f, cd g, double *c, cd *s, cd *r) {
    if (cz(g)) { *c = 1; *s = 0; *r = f; return; }
    if (cz(f)) { double ag = cab(g); *c = 0; *s = csc(1 / ag, ccj(g)); *r = ag; return; }
    double af = cab(f), ag = cab(g), d = hypot(af, ag);
    cd sf = csc(1 / af, f);
    *c = af / d;
    *s = csc(1 / d, cmul(sf, ccj(g)));
    *r = csc(d, sf);
}
/* autovalores de [a b; b c] (rt1 de maior módulo) e o vetor (cs1, sn1) de rt1 */
static void la_laev2(double a, double b, double c, double *rt1, double *rt2, double *cs1, double *sn1) {
    double sm = a + c, df = a - c, adf = fabs(df), tb = b + b, ab = fabs(tb), acmx, acmn, rt, cs, ct, tn;
    int sgn1, sgn2;
    if (fabs(a) > fabs(c)) { acmx = a; acmn = c; } else { acmx = c; acmn = a; }
    if (adf > ab) rt = adf * sqrt(1 + (ab / adf) * (ab / adf));
    else if (adf < ab) rt = ab * sqrt(1 + (adf / ab) * (adf / ab));
    else rt = ab * sqrt(2.0);
    if (sm < 0) { *rt1 = 0.5 * (sm - rt); sgn1 = -1; *rt2 = (acmx / *rt1) * acmn - (b / *rt1) * b; }
    else if (sm > 0) { *rt1 = 0.5 * (sm + rt); sgn1 = 1; *rt2 = (acmx / *rt1) * acmn - (b / *rt1) * b; }
    else { *rt1 = 0.5 * rt; *rt2 = -0.5 * rt; sgn1 = 1; }
    if (df >= 0) { cs = df + rt; sgn2 = 1; } else { cs = df - rt; sgn2 = -1; }
    if (!cs1) return;
    if (fabs(cs) > ab) { ct = -tb / cs; *sn1 = 1 / sqrt(1 + ct * ct); *cs1 = ct * *sn1; }
    else if (ab == 0) { *cs1 = 1; *sn1 = 0; }
    else { tn = -cs / tb; *cs1 = 1 / sqrt(1 + tn * tn); *sn1 = tn * *cs1; }
    if (sgn1 == sgn2) { tn = *cs1; *cs1 = -*sn1; *sn1 = tn; }
}
/* valores singulares de [f g; 0 h] com os vetores (xLASV2) */
static void la_lasv2(double f, double g, double h, double *ssmin, double *ssmax, double *snr, double *csr,
                     double *snl, double *csl) {
    double ft = f, fa = fabs(ft), ht = h, ha = fabs(h), gt = g, ga, clt, crt, slt, srt, tmp, tsign = 1;
    int pmax = 1, swap = ha > fa;
    if (swap) { pmax = 3; tmp = ft; ft = ht; ht = tmp; tmp = fa; fa = ha; ha = tmp; }
    ga = fabs(gt);
    if (ga == 0) { *ssmin = ha; *ssmax = fa; clt = 1; crt = 1; slt = 0; srt = 0; }
    else {
        int gasmal = 1;
        clt = crt = 1; slt = srt = 0;
        if (ga > fa) {
            pmax = 2;
            if (fa / ga < EPSD) {
                gasmal = 0; *ssmax = ga;
                *ssmin = ha > 1 ? fa / (ga / ha) : (fa / ga) * ha;
                clt = 1; slt = ht / gt; srt = 1; crt = ft / gt;
            }
        }
        if (gasmal) {
            double d = fa - ha, l = d == fa ? 1 : d / fa, mm = gt / ft, t = 2 - l, mm2 = mm * mm, tt = t * t;
            double s = sqrt(tt + mm2), r = l == 0 ? fabs(mm) : sqrt(l * l + mm2), a = 0.5 * (s + r);
            *ssmin = ha / a; *ssmax = fa * a;
            if (mm2 == 0) {
                if (l == 0) t = __builtin_copysign(2.0, ft) * __builtin_copysign(1.0, gt);
                else t = gt / __builtin_copysign(d, ft) + mm / t;
            } else t = (mm / (s + t) + mm / (r + l)) * (1 + a);
            l = sqrt(t * t + 4);
            crt = 2 / l; srt = t / l; clt = (crt + srt * mm) / a; slt = (ht / ft) * srt / a;
        }
    }
    double vcsl, vsnl, vcsr, vsnr;
    if (swap) { vcsl = srt; vsnl = crt; vcsr = slt; vsnr = clt; }
    else { vcsl = clt; vsnl = slt; vcsr = crt; vsnr = srt; }
    if (pmax == 1) tsign = __builtin_copysign(1.0, vcsr) * __builtin_copysign(1.0, vcsl) * __builtin_copysign(1.0, f);
    if (pmax == 2) tsign = __builtin_copysign(1.0, vsnr) * __builtin_copysign(1.0, vcsl) * __builtin_copysign(1.0, g);
    if (pmax == 3) tsign = __builtin_copysign(1.0, vsnr) * __builtin_copysign(1.0, vsnl) * __builtin_copysign(1.0, h);
    *ssmax = __builtin_copysign(*ssmax, tsign);
    *ssmin = __builtin_copysign(*ssmin, tsign * __builtin_copysign(1.0, f) * __builtin_copysign(1.0, h));
    if (csl) { *csl = vcsl; *snl = vsnl; *csr = vcsr; *snr = vsnr; }
}
/* só os valores singulares (xLAS2), não negativos */
static void la_las2(double f, double g, double h, double *ssmin, double *ssmax) {
    double fa = fabs(f), ga = fabs(g), ha = fabs(h), fhmn = MIN(fa, ha), fhmx = MAX(fa, ha), as, at, au, c;
    if (fhmn == 0) {
        *ssmin = 0;
        if (fhmx == 0) *ssmax = ga;
        else { double mx = MAX(fhmx, ga), mn = MIN(fhmx, ga); *ssmax = mx * sqrt(1 + (mn / mx) * (mn / mx)); }
    } else if (ga < fhmx) {
        as = 1 + fhmn / fhmx; at = (fhmx - fhmn) / fhmx; au = (ga / fhmx) * (ga / fhmx);
        c = 2 / (sqrt(as * as + au) + sqrt(at * at + au));
        *ssmin = fhmn * c; *ssmax = fhmx / c;
    } else {
        au = fhmx / ga;
        if (au == 0) { *ssmin = (fhmn * fhmx) / ga; *ssmax = ga; }
        else {
            as = 1 + fhmn / fhmx; at = (fhmx - fhmn) / fhmx;
            c = 1 / (sqrt(1 + (as * au) * (as * au)) + sqrt(1 + (at * au) * (at * au)));
            *ssmin = (fhmn * c) * au; *ssmin += *ssmin; *ssmax = ga / (c + c);
        }
    }
}

/* ---------------------------------------------------------------- números aleatórios (xLARUV/xLARNV) */
/* gerador congruente multiplicativo de 48 bits sobre iseed(1..4) (12 bits cada, iseed(4) ímpar), com o
 * multiplicador documentado da referência; uniforme em (0, 1) */
static double la_ruv1(iv seed) {
    uint64_t s = ((uint64_t)(ig(seed, 0) & 4095) << 36) | ((uint64_t)(ig(seed, 1) & 4095) << 24) |
                 ((uint64_t)(ig(seed, 2) & 4095) << 12) | (uint64_t)(ig(seed, 3) & 4095);
    double r;
    do {
        s = (s * 33952834046453ULL) & ((1ULL << 48) - 1);
        r = (double)s / 281474976710656.0;
    } while (r <= 0 || r >= 1);
    is(seed, 0, (long)((s >> 36) & 4095)); is(seed, 1, (long)((s >> 24) & 4095));
    is(seed, 2, (long)((s >> 12) & 4095)); is(seed, 3, (long)(s & 4095));
    return r;
}
static cd la_rnv1(long dist, iv seed) {
    double u1, u2;
    switch (dist) {
    case 1: return la_ruv1(seed);
    case 2: return 2 * la_ruv1(seed) - 1;
    case 3: u1 = la_ruv1(seed); u2 = la_ruv1(seed); return sqrt(-2 * log(u1)) * cos(6.283185307179586 * u2);
    default: return 0;
    }
}
/* complexo: 1 = re e im em (0,1), 2 = em (-1,1), 3 = normal, 4 = disco unitário, 5 = círculo */
static cd la_rnv1c(long dist, iv seed) {
    double a = la_ruv1(seed), b = la_ruv1(seed);
    switch (dist) {
    case 1: return CM(a, b);
    case 2: return CM(2 * a - 1, 2 * b - 1);
    case 3: return csc(sqrt(-2 * log(a)), CM(cos(6.283185307179586 * b), sin(6.283185307179586 * b)));
    case 4: return csc(sqrt(a), CM(cos(6.283185307179586 * b), sin(6.283185307179586 * b)));
    case 5: return CM(cos(6.283185307179586 * b), sin(6.283185307179586 * b));
    default: return 0;
    }
}

/* ---------------------------------------------------------------- ordenação */
static void la_sortd(double *d, long n, int incr, cd *Z, long ldz, long zm) {
    /* seleção: estável o bastante e leva as colunas de Z junto */
    for (long i = 0; i < n - 1; i++) {
        long k = i;
        for (long j = i + 1; j < n; j++) if (incr ? d[j] < d[k] : d[j] > d[k]) k = j;
        if (k != i) {
            double t = d[i]; d[i] = d[k]; d[k] = t;
            if (Z) zswapr(zm, &Z[i * ldz], 1, &Z[k * ldz], 1);
        }
    }
}
