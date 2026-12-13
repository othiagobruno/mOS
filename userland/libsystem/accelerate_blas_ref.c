/*
 * mOS — BLAS de referência do Accelerate que ainda faltavam (docs/lacunas/isabela.md):
 *   nível 1 nos quatro tipos: ?axpy, ?swap, ?copy (com sufixo "_"), ?nrm2, ?asum, i?amax;
 *   nível 2/3 em float e complexo float: sgemm/sgemv/strsv/strsm e cgemm/cgemv/ctrsv/ctrsm
 *   (dgemm/zgemm e companhia ficam em accelerate_blas.c);
 *   lsame_, dcabs1_ e xerbla_array__ (auxiliares do LAPACK de referência).
 * Cada rotina tem três nomes, como no libBLAS da Apple: "x_" (interface Fortran clássica), "x" (sem sufixo) e
 * "x$NEWLAPACK" (interface nova do macOS 13.3, mesmos argumentos com inteiros de 32 bits). A única diferença de
 * ABI entre eles é o retorno das funções REAL: na interface clássica (fortran_blas.h, convenção do f2c) snrm2_,
 * sasum_, scnrm2_ e scasum_ devolvem double; na nova (blas_new.h) devolvem float. O nome sem sufixo segue a
 * clássica (é o apelido antigo do libBLAS); isso não foi medido contra o macOS.
 * Coluna-maior, incrementos negativos como no BLAS de referência, comprimentos ocultos de char ignorados.
 * Teste de host: tools/accelerate_blas_ref_test.c. Código original do mOS (MIT).
 */
#include <stddef.h>

double sqrt(double);
double fabs(double);

typedef struct { float r, i; } cf;
typedef struct { double r, i; } cd;

/* x$NEWLAPACK e o nome sem sufixo: no ELF x86_64, alias (mesma unidade) ou salto; no Mach-O (host, libSystem
 * arm64) um salto em assembly com o nome, como em accelerate_lapack.c */
#if defined(__aarch64__)
# define MOS_UP_S2(x) #x
# define MOS_UP_S(x) MOS_UP_S2(x)
# define MOS_UP MOS_UP_S(__USER_LABEL_PREFIX__)
# define TRAMP(n, t) __asm__(".text\n.globl \"" MOS_UP n "\"\n.p2align 2\n\"" MOS_UP n "\":\n\tb " MOS_UP t "\n");
# define LBL(n) MOS_UP n
#elif defined(__MACH__)
# define TRAMP(n, t) __asm__(".text\n.globl \"_" n "\"\n\"_" n "\":\n\tjmp _" t "\n");
# define LBL(n) "_" n
#else
# define TRAMP(n, t) __asm__(".text\n.globl \"" n "\"\n.type \"" n "\",@function\n\"" n "\":\n\tjmp " t "\n");
# define LBL(n) n
#endif
/* os dois apelidos de uma rotina com a mesma ABI nos três nomes */
#define NAMES(f) TRAMP(#f "$NEWLAPACK", #f "_") TRAMP(#f, #f "_")

static int up(const char *c) { int x = c ? *c : 'N'; return x >= 'a' && x <= 'z' ? x - 32 : x; }
static long st(int n, int inc) { return inc < 0 ? (long)(1 - n) * inc : 0; }

/* ---------------------------------------------------------------- nível 1 */
#define AXPY_R(p, T) void p##axpy_(const int *pn, const T *pa, const T *x, const int *pix, T *y, const int *piy) { \
    int n = *pn, ix = *pix, iy = *piy; T a = *pa; if (n <= 0 || a == 0) return; long px = st(n, ix), py = st(n, iy); \
    for (int i = 0; i < n; i++, px += ix, py += iy) y[py] += a * x[px]; } NAMES(p##axpy)
#define AXPY_C(p, T) void p##axpy_(const int *pn, const T *pa, const T *x, const int *pix, T *y, const int *piy) { \
    int n = *pn, ix = *pix, iy = *piy; T a = *pa; if (n <= 0 || (a.r == 0 && a.i == 0)) return; long px = st(n, ix), py = st(n, iy); \
    for (int i = 0; i < n; i++, px += ix, py += iy) { T v = x[px]; y[py].r += a.r * v.r - a.i * v.i; y[py].i += a.r * v.i + a.i * v.r; } } NAMES(p##axpy)
AXPY_R(s, float) AXPY_R(d, double) AXPY_C(c, cf) AXPY_C(z, cd)

#define SWAP(p, T) void p##swap_(const int *pn, T *x, const int *pix, T *y, const int *piy) { \
    int n = *pn, ix = *pix, iy = *piy; if (n <= 0) return; long px = st(n, ix), py = st(n, iy); \
    for (int i = 0; i < n; i++, px += ix, py += iy) { T t = x[px]; x[px] = y[py]; y[py] = t; } } NAMES(p##swap)
SWAP(s, float) SWAP(d, double) SWAP(c, cf) SWAP(z, cd)

/* ?copy (sem sufixo) está em accelerate_mais.c; aqui o "_" clássico */
#define COPY_(p, T) void p##copy_(const int *pn, const T *x, const int *pix, T *y, const int *piy) { \
    int n = *pn, ix = *pix, iy = *piy; if (n <= 0) return; long px = st(n, ix), py = st(n, iy); \
    for (int i = 0; i < n; i++, px += ix, py += iy) y[py] = x[px]; }
COPY_(s, float) COPY_(d, double) COPY_(c, cf) COPY_(z, cd)

/* norma 2 com escala, como o ?nrm2 de referência (sem estouro em valores grandes) */
static double nrm2_acc(int n, const void *x, int inc, int kind /* 0 s, 1 d, 2 c, 3 z */) {
    if (n <= 0 || inc <= 0) return 0;
    double scale = 0, ssq = 1;
    int parts = kind >= 2 ? 2 : 1;
    for (int i = 0; i < n; i++)
        for (int q = 0; q < parts; q++) {
            long k = (long)i * inc * parts + q;
            double v = kind == 0 || kind == 2 ? ((const float *)x)[k] : ((const double *)x)[k];
            if (v != 0) {
                double a = fabs(v);
                if (scale < a) { ssq = 1 + ssq * (scale / a) * (scale / a); scale = a; }
                else ssq += (a / scale) * (a / scale);
            }
        }
    return scale * sqrt(ssq);
}
static double asum_acc(int n, const void *x, int inc, int kind) {
    if (n <= 0 || inc <= 0) return 0;
    double s = 0;
    int parts = kind >= 2 ? 2 : 1;
    for (int i = 0; i < n; i++)
        for (int q = 0; q < parts; q++) {
            long k = (long)i * inc * parts + q;
            s += fabs(kind == 0 || kind == 2 ? ((const float *)x)[k] : ((const double *)x)[k]);
        }
    return s;
}
/* clássico (double) e novo (float) para as funções REAL de precisão simples */
double snrm2_(const int *n, const float *x, const int *inc) { return (float)nrm2_acc(*n, x, *inc, 0); }
double scnrm2_(const int *n, const cf *x, const int *inc) { return (float)nrm2_acc(*n, x, *inc, 2); }
double sasum_(const int *n, const float *x, const int *inc) { return (float)asum_acc(*n, x, *inc, 0); }
double scasum_(const int *n, const cf *x, const int *inc) { return (float)asum_acc(*n, x, *inc, 2); }
float snrm2_nl(const int *n, const float *x, const int *inc) __asm__(LBL("snrm2$NEWLAPACK"));
float scnrm2_nl(const int *n, const cf *x, const int *inc) __asm__(LBL("scnrm2$NEWLAPACK"));
float sasum_nl(const int *n, const float *x, const int *inc) __asm__(LBL("sasum$NEWLAPACK"));
float scasum_nl(const int *n, const cf *x, const int *inc) __asm__(LBL("scasum$NEWLAPACK"));
float snrm2_nl(const int *n, const float *x, const int *inc) { return (float)nrm2_acc(*n, x, *inc, 0); }
float scnrm2_nl(const int *n, const cf *x, const int *inc) { return (float)nrm2_acc(*n, x, *inc, 2); }
float sasum_nl(const int *n, const float *x, const int *inc) { return (float)asum_acc(*n, x, *inc, 0); }
float scasum_nl(const int *n, const cf *x, const int *inc) { return (float)asum_acc(*n, x, *inc, 2); }
TRAMP("snrm2", "snrm2_") TRAMP("scnrm2", "scnrm2_") TRAMP("sasum", "sasum_") TRAMP("scasum", "scasum_")
double dnrm2_(const int *n, const double *x, const int *inc) { return nrm2_acc(*n, x, *inc, 1); }
double dznrm2_(const int *n, const cd *x, const int *inc) { return nrm2_acc(*n, x, *inc, 3); }
double dasum_(const int *n, const double *x, const int *inc) { return asum_acc(*n, x, *inc, 1); }
double dzasum_(const int *n, const cd *x, const int *inc) { return asum_acc(*n, x, *inc, 3); }
NAMES(dnrm2) NAMES(dznrm2) NAMES(dasum) NAMES(dzasum)

/* i?amax: índice (base 1) do primeiro máximo de |x| (|re| + |im| nos complexos, como dcabs1); 0 se n < 1 */
static int iamax_acc(int n, const void *x, int inc, int kind) {
    if (n < 1 || inc <= 0) return 0;
    int best = 1;
    double m = -1;
    for (int i = 0; i < n; i++) {
        long k = (long)i * inc;
        double v;
        if (kind == 0) v = fabs(((const float *)x)[k]);
        else if (kind == 1) v = fabs(((const double *)x)[k]);
        else if (kind == 2) v = fabs(((const float *)x)[2 * k]) + fabs(((const float *)x)[2 * k + 1]);
        else v = fabs(((const double *)x)[2 * k]) + fabs(((const double *)x)[2 * k + 1]);
        if (v > m) { m = v; best = i + 1; }
    }
    return best;
}
int isamax_(const int *n, const float *x, const int *inc) { return iamax_acc(*n, x, *inc, 0); }
int idamax_(const int *n, const double *x, const int *inc) { return iamax_acc(*n, x, *inc, 1); }
int icamax_(const int *n, const cf *x, const int *inc) { return iamax_acc(*n, x, *inc, 2); }
int izamax_(const int *n, const cd *x, const int *inc) { return iamax_acc(*n, x, *inc, 3); }
NAMES(isamax) NAMES(idamax) NAMES(icamax) NAMES(izamax)

/* ---------------------------------------------------------------- auxiliares do LAPACK */
int lsame_(const char *a, const char *b) { return up(a) == up(b); }
double dcabs1_(const cd *z) { return fabs(z->r) + fabs(z->i); }
/* xerbla_array__: o LAPACK de referência chama xerbla com o nome; aqui só devolve (o macOS imprime e segue) */
void xerbla_array__(const char *name, const int *len, const int *info) { (void)name; (void)len; (void)info; }

/* ---------------------------------------------------------------- nível 2/3 em float (real) */
#define A_(i, j) A[(long)(i) + (long)(j) * lda]
#define B_(i, j) B[(long)(i) + (long)(j) * ldb]
#define C_(i, j) C[(long)(i) + (long)(j) * ldc]

void sgemm_(const char *ta, const char *tb, const int *pm, const int *pn, const int *pk, const float *palpha,
            const float *A, const int *plda, const float *B, const int *pldb, const float *pbeta, float *C, const int *pldc) {
    int m = *pm, n = *pn, k = *pk, lda = *plda, ldb = *pldb, ldc = *pldc;
    float alpha = *palpha, beta = *pbeta;
    int na = up(ta) == 'N', nb = up(tb) == 'N';
    if (m <= 0 || n <= 0) return;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < m; i++) {
            double s = 0;
            if (alpha != 0)
                for (int l = 0; l < k; l++) s += (double)(na ? A_(i, l) : A_(l, i)) * (nb ? B_(l, j) : B_(j, l));
            double c = beta == 0 ? 0 : (double)beta * C_(i, j);
            C_(i, j) = (float)(c + alpha * s);
        }
}
NAMES(sgemm)

void sgemv_(const char *tr, const int *pm, const int *pn, const float *palpha, const float *A, const int *plda,
            const float *x, const int *pincx, const float *pbeta, float *y, const int *pincy) {
    int m = *pm, n = *pn, lda = *plda, incx = *pincx, incy = *pincy;
    float alpha = *palpha, beta = *pbeta;
    if (m <= 0 || n <= 0) return;
    int t = up(tr) != 'N';
    int lx = t ? m : n, ly = t ? n : m;
    long kx = st(lx, incx), ky = st(ly, incy);
    for (int i = 0; i < ly; i++) {
        double s = 0;
        if (alpha != 0)
            for (int l = 0; l < lx; l++) s += (double)(t ? A_(l, i) : A_(i, l)) * x[kx + (long)l * incx];
        float *yi = &y[ky + (long)i * incy];
        *yi = (float)((beta == 0 ? 0 : (double)beta * *yi) + alpha * s);
    }
}
NAMES(sgemv)

void strsv_(const char *pu, const char *ptr, const char *pd, const int *pn, const float *A, const int *plda,
            float *x, const int *pincx) {
    int n = *pn, lda = *plda, incx = *pincx;
    if (n <= 0) return;
    int upper = up(pu) == 'U', t = up(ptr) != 'N', unit = up(pd) == 'U';
    long kx = st(n, incx);
#define X(i) x[kx + (long)(i) * incx]
#define OPA(i, j) (t ? A_(j, i) : A_(i, j))
    if (upper == t) {
        for (int i = 0; i < n; i++) {
            double s = X(i);
            for (int l = 0; l < i; l++) s -= (double)OPA(i, l) * X(l);
            X(i) = (float)(unit ? s : s / A_(i, i));
        }
    } else {
        for (int i = n - 1; i >= 0; i--) {
            double s = X(i);
            for (int l = i + 1; l < n; l++) s -= (double)OPA(i, l) * X(l);
            X(i) = (float)(unit ? s : s / A_(i, i));
        }
    }
#undef X
}
NAMES(strsv)

void strsm_(const char *ps, const char *pu, const char *pt, const char *pd, const int *pm, const int *pn,
            const float *palpha, const float *A, const int *plda, float *B, const int *pldb) {
    int m = *pm, n = *pn, lda = *plda, ldb = *pldb;
    float alpha = *palpha;
    if (m <= 0 || n <= 0) return;
    int left = up(ps) == 'L', upper = up(pu) == 'U', t = up(pt) != 'N', unit = up(pd) == 'U';
    for (int j = 0; j < n; j++) for (int i = 0; i < m; i++) B_(i, j) = alpha == 0 ? 0 : alpha * B_(i, j);
    if (alpha == 0) return;
    int lower_eff = upper == t;
    if (left) {
        for (int j = 0; j < n; j++) {
            if (lower_eff)
                for (int i = 0; i < m; i++) {
                    double s = B_(i, j);
                    for (int l = 0; l < i; l++) s -= (double)OPA(i, l) * B_(l, j);
                    B_(i, j) = (float)(unit ? s : s / A_(i, i));
                }
            else
                for (int i = m - 1; i >= 0; i--) {
                    double s = B_(i, j);
                    for (int l = i + 1; l < m; l++) s -= (double)OPA(i, l) * B_(l, j);
                    B_(i, j) = (float)(unit ? s : s / A_(i, i));
                }
        }
    } else {
        for (int i = 0; i < m; i++) {
            if (lower_eff)
                for (int j = n - 1; j >= 0; j--) {
                    double s = B_(i, j);
                    for (int l = j + 1; l < n; l++) s -= (double)B_(i, l) * OPA(l, j);
                    B_(i, j) = (float)(unit ? s : s / A_(j, j));
                }
            else
                for (int j = 0; j < n; j++) {
                    double s = B_(i, j);
                    for (int l = 0; l < j; l++) s -= (double)B_(i, l) * OPA(l, j);
                    B_(i, j) = (float)(unit ? s : s / A_(j, j));
                }
        }
    }
#undef OPA
}
NAMES(strsm)

/* ---------------------------------------------------------------- nível 2/3 em complexo float */
/* acumula em double; op: 0 = N, 1 = T, 2 = C (conjugada transposta) */
static cd W(cf a) { cd r = {a.r, a.i}; return r; }
static cf N(cd a) { cf r = {(float)a.r, (float)a.i}; return r; }
static cd cmul(cd a, cd b) { cd r = {a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r}; return r; }
static cd cadd(cd a, cd b) { cd r = {a.r + b.r, a.i + b.i}; return r; }
static cd csub(cd a, cd b) { cd r = {a.r - b.r, a.i - b.i}; return r; }
static cd cdiv(cd a, cd b) {
    double d = b.r * b.r + b.i * b.i;
    cd r = {(a.r * b.r + a.i * b.i) / d, (a.i * b.r - a.r * b.i) / d};
    return r;
}
static int czero(cf a) { return a.r == 0 && a.i == 0; }
static int cop(const char *c) { int x = up(c); return x == 'N' ? 0 : x == 'T' ? 1 : 2; }
static cd cat(const cf *A, int lda, int op, int i, int j) {
    cd v = W(op == 0 ? A_(i, j) : A_(j, i));
    if (op == 2) v.i = -v.i;
    return v;
}

void cgemm_(const char *ta, const char *tb, const int *pm, const int *pn, const int *pk, const cf *palpha,
            const cf *A, const int *plda, const cf *B, const int *pldb, const cf *pbeta, cf *C, const int *pldc) {
    int m = *pm, n = *pn, k = *pk, lda = *plda, ldb = *pldb, ldc = *pldc;
    cd alpha = W(*palpha), beta = W(*pbeta);
    int oa = cop(ta), ob = cop(tb);
    if (m <= 0 || n <= 0) return;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < m; i++) {
            cd s = {0, 0};
            if (!czero(*palpha))
                for (int l = 0; l < k; l++) s = cadd(s, cmul(cat(A, lda, oa, i, l), cat(B, ldb, ob, l, j)));
            cd c = czero(*pbeta) ? (cd){0, 0} : cmul(beta, W(C_(i, j)));
            C_(i, j) = N(cadd(c, cmul(alpha, s)));
        }
}
NAMES(cgemm)

void cgemv_(const char *tr, const int *pm, const int *pn, const cf *palpha, const cf *A, const int *plda,
            const cf *x, const int *pincx, const cf *pbeta, cf *y, const int *pincy) {
    int m = *pm, n = *pn, lda = *plda, incx = *pincx, incy = *pincy;
    cd alpha = W(*palpha), beta = W(*pbeta);
    if (m <= 0 || n <= 0) return;
    int op = cop(tr);
    int lx = op ? m : n, ly = op ? n : m;
    long kx = st(lx, incx), ky = st(ly, incy);
    for (int i = 0; i < ly; i++) {
        cd s = {0, 0};
        if (!czero(*palpha))
            for (int l = 0; l < lx; l++) s = cadd(s, cmul(cat(A, lda, op, i, l), W(x[kx + (long)l * incx])));
        cf *yi = &y[ky + (long)i * incy];
        *yi = N(cadd(czero(*pbeta) ? (cd){0, 0} : cmul(beta, W(*yi)), cmul(alpha, s)));
    }
}
NAMES(cgemv)

void ctrsv_(const char *pu, const char *ptr, const char *pd, const int *pn, const cf *A, const int *plda,
            cf *x, const int *pincx) {
    int n = *pn, lda = *plda, incx = *pincx;
    if (n <= 0) return;
    int upper = up(pu) == 'U', op = cop(ptr), unit = up(pd) == 'U';
    long kx = st(n, incx);
#define X(i) x[kx + (long)(i) * incx]
    if (upper == (op != 0)) {
        for (int i = 0; i < n; i++) {
            cd s = W(X(i));
            for (int l = 0; l < i; l++) s = csub(s, cmul(cat(A, lda, op, i, l), W(X(l))));
            X(i) = N(unit ? s : cdiv(s, cat(A, lda, op, i, i)));
        }
    } else {
        for (int i = n - 1; i >= 0; i--) {
            cd s = W(X(i));
            for (int l = i + 1; l < n; l++) s = csub(s, cmul(cat(A, lda, op, i, l), W(X(l))));
            X(i) = N(unit ? s : cdiv(s, cat(A, lda, op, i, i)));
        }
    }
#undef X
}
NAMES(ctrsv)

void ctrsm_(const char *ps, const char *pu, const char *pt, const char *pd, const int *pm, const int *pn,
            const cf *palpha, const cf *A, const int *plda, cf *B, const int *pldb) {
    int m = *pm, n = *pn, lda = *plda, ldb = *pldb;
    cd alpha = W(*palpha);
    if (m <= 0 || n <= 0) return;
    int left = up(ps) == 'L', upper = up(pu) == 'U', op = cop(pt), unit = up(pd) == 'U';
    int z = czero(*palpha);
    for (int j = 0; j < n; j++) for (int i = 0; i < m; i++) B_(i, j) = z ? (cf){0, 0} : N(cmul(alpha, W(B_(i, j))));
    if (z) return;
    int lower_eff = upper == (op != 0);
    if (left) {
        for (int j = 0; j < n; j++) {
            if (lower_eff)
                for (int i = 0; i < m; i++) {
                    cd s = W(B_(i, j));
                    for (int l = 0; l < i; l++) s = csub(s, cmul(cat(A, lda, op, i, l), W(B_(l, j))));
                    B_(i, j) = N(unit ? s : cdiv(s, cat(A, lda, op, i, i)));
                }
            else
                for (int i = m - 1; i >= 0; i--) {
                    cd s = W(B_(i, j));
                    for (int l = i + 1; l < m; l++) s = csub(s, cmul(cat(A, lda, op, i, l), W(B_(l, j))));
                    B_(i, j) = N(unit ? s : cdiv(s, cat(A, lda, op, i, i)));
                }
        }
    } else {
        for (int i = 0; i < m; i++) {
            if (lower_eff)
                for (int j = n - 1; j >= 0; j--) {
                    cd s = W(B_(i, j));
                    for (int l = j + 1; l < n; l++) s = csub(s, cmul(W(B_(i, l)), cat(A, lda, op, l, j)));
                    B_(i, j) = N(unit ? s : cdiv(s, cat(A, lda, op, j, j)));
                }
            else
                for (int j = 0; j < n; j++) {
                    cd s = W(B_(i, j));
                    for (int l = 0; l < j; l++) s = csub(s, cmul(W(B_(i, l)), cat(A, lda, op, l, j)));
                    B_(i, j) = N(unit ? s : cdiv(s, cat(A, lda, op, j, j)));
                }
        }
    }
}
NAMES(ctrsm)

/* nomes sem sufixo das rotinas de accelerate_blas.c (dgemm_, zgemm_...), que só tinham "_" e "$NEWLAPACK" */
TRAMP("dgemm", "dgemm_") TRAMP("dgemv", "dgemv_") TRAMP("dtrsv", "dtrsv_") TRAMP("dtrsm", "dtrsm_")
TRAMP("zgemm", "zgemm_") TRAMP("zgemv", "zgemv_") TRAMP("ztrsv", "ztrsv_") TRAMP("ztrsm", "ztrsm_")
