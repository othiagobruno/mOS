/*
 * mOS — LAPACK do Accelerate (libLAPACK), segunda parte: o núcleo das rotinas que o accelerate_lapack.c não tinha
 * e as três interfaces de cada uma (clássica NOME/NOME_/nome/nome_, "$NEWLAPACK" e "$NEWLAPACK$ILP64").
 *
 * Como o accelerate_lapack.c, tudo calcula em complexo double (cd): s, d, c e z são convertidos na entrada e na
 * saída, e cada algoritmo existe uma vez. Os algoritmos seguem a semântica documentada da referência (mesmo
 * formato de saída: refletores de Householder com tau, pivôs de Bunch-Kaufman, fatores de banda, ordem dos
 * autovalores...), escritos do zero:
 *   accelerate_lapackref_aux.h  auxiliares (lamch, normas, larfg/larf/larft/larfb, lascl, lacpy, laswp, ...)
 *   accelerate_lapackref_lin.h  sistemas lineares (LU, Cholesky, banda, tridiagonal, triangular, Bunch-Kaufman)
 *   accelerate_lapackref_ort.h  QR, LQ, QL, RQ, QR com pivô, mínimos quadrados
 *   accelerate_lapackref_eig.h  autovalores simétricos/hermitianos, problema generalizado, Hessenberg e
 *                               balanceamento, bidiagonal e SVD
 *   accelerate_lapackref_ent.h  as entradas tipadas (4 tipos x 2 larguras de inteiro)
 * Diferenças assumidas: as estimativas de condição (?gecon, ?pocon, ...) devolvem o valor exato 1/(|A| |A^-1|)
 * em vez da estimativa de Hager; as divisões e conquistas (?stedc, ?syevd...) usam o QL implícito; o tamanho de
 * lwork só é conferido na consulta (lwork = -1), o espaço de verdade é alocado aqui.
 * Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double sqrt(double), fabs(double), hypot(double, double), log(double), pow(double, double), cos(double),
       sin(double), log10(double), floor(double);
void mbl_xerbla_32(const char *nome, const int *info);

typedef _Complex double cd;
#define CR(a) (__real__(a))
#define CI(a) (__imag__(a))
#define CM(r, i) __builtin_complex((double)(r), (double)(i))
static inline cd cmul(cd a, cd b) { return CM(CR(a) * CR(b) - CI(a) * CI(b), CR(a) * CI(b) + CI(a) * CR(b)); }
static inline cd ccj(cd a) { return CM(CR(a), -CI(a)); }
static inline cd csc(double s, cd a) { return CM(s * CR(a), s * CI(a)); }
static inline double cab(cd a) { return hypot(CR(a), CI(a)); }
static inline double cab1(cd a) { return fabs(CR(a)) + fabs(CI(a)); }
static inline int cz(cd a) { return CR(a) == 0 && CI(a) == 0; }
static inline cd cdv(cd a, cd b) {
    double br = CR(b), bi = CI(b), r, d;
    if (fabs(br) >= fabs(bi)) {
        if (br == 0 && bi == 0) return CM(CR(a) / br, CI(a) / br);
        r = bi / br; d = br + bi * r;
        return CM((CR(a) + CI(a) * r) / d, (CI(a) - CR(a) * r) / d);
    }
    r = br / bi; d = bi + br * r;
    return CM((CR(a) * r + CI(a)) / d, (CI(a) * r - CR(a)) / d);
}
#define AE(A, ld, i, j) (A)[(long)(i) + (long)(j) * (long)(ld)]
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define EPSD 1.1102230246251565e-16      /* dlamch('E'): 2^-53 */
#define SFMIN 2.2250738585072014e-308    /* dlamch('S') */

/* ---------------------------------------------------------------- tipos e conversões */
enum { K_S, K_D, K_C, K_Z };
#define KCPLX(k) ((k) >= K_C)
#define KFLT(k) ((k) == K_S || (k) == K_C)
static cd gel(int k, const void *a, long o) {
    switch (k) {
    case K_S: return CM(((const float *)a)[o], 0);
    case K_D: return CM(((const double *)a)[o], 0);
    case K_C: return CM(((const float *)a)[2 * o], ((const float *)a)[2 * o + 1]);
    default: return CM(((const double *)a)[2 * o], ((const double *)a)[2 * o + 1]);
    }
}
static void sel(int k, void *a, long o, cd v) {
    switch (k) {
    case K_S: ((float *)a)[o] = (float)CR(v); break;
    case K_D: ((double *)a)[o] = CR(v); break;
    case K_C: ((float *)a)[2 * o] = (float)CR(v); ((float *)a)[2 * o + 1] = (float)CI(v); break;
    default: ((double *)a)[2 * o] = CR(v); ((double *)a)[2 * o + 1] = CI(v); break;
    }
}
/* real do tipo (float para s/c, double para d/z) */
static double grl(int k, const void *a, long o) { return KFLT(k) ? ((const float *)a)[o] : ((const double *)a)[o]; }
static void srl(int k, void *a, long o, double v) { if (KFLT(k)) ((float *)a)[o] = (float)v; else ((double *)a)[o] = v; }

static cd *zal(long n) { return calloc((size_t)(n > 0 ? n : 1), sizeof(cd)); }
static double *ral(long n) { return calloc((size_t)(n > 0 ? n : 1), sizeof(double)); }
static long *lal(long n) { return calloc((size_t)(n > 0 ? n : 1), sizeof(long)); }
/* matriz m x n de a (ld) para um bloco denso de ld m */
static cd *ldm(int k, const void *a, long lda, long m, long n) {
    cd *z = zal(m * n);
    if (!z) return 0;
    if (a) for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) z[i + j * m] = gel(k, a, i + j * lda);
    return z;
}
static void stm(int k, void *a, long lda, const cd *z, long m, long n) {
    if (!a || !z) return;
    for (long j = 0; j < n; j++) for (long i = 0; i < m; i++) sel(k, a, i + j * lda, z[i + j * m]);
}
static cd *ldv(int k, const void *a, long n) { return ldm(k, a, n, n, 1); }
static void stv(int k, void *a, const cd *z, long n) { stm(k, a, n, z, n, 1); }
static double *ldr(int k, const void *a, long n) {
    double *r = ral(n);
    if (r && a) for (long i = 0; i < n; i++) r[i] = grl(k, a, i);
    return r;
}
static void str_(int k, void *a, const double *r, long n) { if (a && r) for (long i = 0; i < n; i++) srl(k, a, i, r[i]); }

/* inteiros da largura do chamador (int ou long) */
typedef struct { void *p; int w; } iv;
static inline long ig(iv v, long i) { return v.w == 4 ? ((int *)v.p)[i] : ((long *)v.p)[i]; }
static inline void is(iv v, long i, long x) { if (!v.p) return; if (v.w == 4) ((int *)v.p)[i] = (int)x; else ((long *)v.p)[i] = x; }

static int upc(const char *c) { int x = c ? *c : 0; return x >= 'a' && x <= 'z' ? x - 32 : x; }
/* consulta de espaço: work[0] = tamanho ótimo */
static void wq(int k, void *work, double n) { if (work) sel(k, work, 0, CM(n, 0)); }

/* ---------------------------------------------------------------- BLAS mínimo em cd */
static double lz_nrm2(long n, const cd *x, long inc) {
    double scale = 0, ssq = 1;
    for (long i = 0; i < n; i++) {
        double v[2] = {CR(x[i * inc]), CI(x[i * inc])};
        for (int t = 0; t < 2; t++)
            if (v[t] != 0) {
                double a = fabs(v[t]);
                if (scale < a) { ssq = 1 + ssq * (scale / a) * (scale / a); scale = a; }
                else ssq += (a / scale) * (a / scale);
            }
    }
    return scale * sqrt(ssq);
}
static void lz_scal(long n, cd a, cd *x, long inc) { for (long i = 0; i < n; i++) x[i * inc] = cmul(a, x[i * inc]); }
static void lz_lacgv(long n, cd *x, long inc) { for (long i = 0; i < n; i++) x[i * inc] = ccj(x[i * inc]); }
static void zswapr(long n, cd *x, long ix, cd *y, long iy) { for (long i = 0; i < n; i++) { cd t = x[i * ix]; x[i * ix] = y[i * iy]; y[i * iy] = t; } }
static long ziamax(long n, const cd *x, long inc) {   /* 0-based, |re| + |im| */
    long k = 0; double m = -1;
    for (long i = 0; i < n; i++) { double v = cab1(x[i * inc]); if (v > m) { m = v; k = i; } }
    return k;
}
/* C = alpha op(A) op(B) + beta C com modos 0 = N, 1 = T, 2 = C */
static cd zop(const cd *A, long ld, long i, long j, int md) {
    return md == 0 ? A[i + j * ld] : md == 1 ? A[j + i * ld] : ccj(A[j + i * ld]);
}
static void lz_gemm(int ma, int mb, long m, long n, long k, cd alpha, const cd *A, long lda, const cd *B, long ldb,
                  cd beta, cd *C, long ldc) {
    for (long j = 0; j < n; j++)
        for (long i = 0; i < m; i++) {
            cd s = 0;
            for (long l = 0; l < k; l++) s += cmul(zop(A, lda, i, l, ma), zop(B, ldb, l, j, mb));
            cd c = cz(beta) ? 0 : cmul(beta, C[i + j * ldc]);
            C[i + j * ldc] = c + cmul(alpha, s);
        }
}
/* matriz cheia n x n (ld n) a partir do triângulo guardado: herm = hermitiana, senão simétrica */
static void zfull(cd *A, long n, long lda, int up, int herm) {
    for (long j = 0; j < n; j++) {
        if (herm) A[j + j * lda] = CM(CR(A[j + j * lda]), 0);
        for (long i = 0; i < j; i++) {
            if (up) A[j + i * lda] = herm ? ccj(A[i + j * lda]) : A[i + j * lda];
            else A[i + j * lda] = herm ? ccj(A[j + i * lda]) : A[j + i * lda];
        }
    }
}
/* resolve op(T) X = B (esq.) com T triangular (ld), B m x n; unit: diagonal 1 */
static void ztrsm_l(int up, int md, int unit, long m, long n, const cd *T, long ldt, cd *B, long ldb) {
    int eu = up ^ (md != 0);
    for (long j = 0; j < n; j++) {
        cd *b = &B[j * ldb];
        if (eu)
            for (long i = m - 1; i >= 0; i--) {
                cd s = b[i];
                for (long l = i + 1; l < m; l++) s -= cmul(zop(T, ldt, i, l, md), b[l]);
                b[i] = unit ? s : cdv(s, zop(T, ldt, i, i, md));
            }
        else
            for (long i = 0; i < m; i++) {
                cd s = b[i];
                for (long l = 0; l < i; l++) s -= cmul(zop(T, ldt, i, l, md), b[l]);
                b[i] = unit ? s : cdv(s, zop(T, ldt, i, i, md));
            }
    }
}
/* B = op(T) B (esq.) */
static void ztrmm_l(int up, int md, int unit, long m, long n, const cd *T, long ldt, cd *B, long ldb) {
    int eu = up ^ (md != 0);
    for (long j = 0; j < n; j++) {
        cd *b = &B[j * ldb];
        if (eu)
            for (long i = 0; i < m; i++) {
                cd s = unit ? b[i] : cmul(zop(T, ldt, i, i, md), b[i]);
                for (long l = i + 1; l < m; l++) s += cmul(zop(T, ldt, i, l, md), b[l]);
                b[i] = s;
            }
        else
            for (long i = m - 1; i >= 0; i--) {
                cd s = unit ? b[i] : cmul(zop(T, ldt, i, i, md), b[i]);
                for (long l = 0; l < i; l++) s += cmul(zop(T, ldt, i, l, md), b[l]);
                b[i] = s;
            }
    }
}
/* X op(T) = B e B op(T) (dir.): transpondo, op(T)^T X^T = B^T */
static void ztrsm_r(int up, int md, int unit, long m, long n, const cd *T, long ldt, cd *B, long ldb) {
    int eu = up ^ (md != 0);   /* op(T) superior? */
    for (long i = 0; i < m; i++) {
        /* x op(T) = b: para op(T) superior, x_j = (b_j - sum_{l<j} x_l op(T)(l,j)) / op(T)(j,j) */
        if (eu)
            for (long j = 0; j < n; j++) {
                cd s = B[i + j * ldb];
                for (long l = 0; l < j; l++) s -= cmul(B[i + l * ldb], zop(T, ldt, l, j, md));
                B[i + j * ldb] = unit ? s : cdv(s, zop(T, ldt, j, j, md));
            }
        else
            for (long j = n - 1; j >= 0; j--) {
                cd s = B[i + j * ldb];
                for (long l = j + 1; l < n; l++) s -= cmul(B[i + l * ldb], zop(T, ldt, l, j, md));
                B[i + j * ldb] = unit ? s : cdv(s, zop(T, ldt, j, j, md));
            }
    }
}
static void ztrmm_r(int up, int md, int unit, long m, long n, const cd *T, long ldt, cd *B, long ldb) {
    int eu = up ^ (md != 0);
    for (long i = 0; i < m; i++) {
        if (eu)
            for (long j = n - 1; j >= 0; j--) {
                cd s = unit ? B[i + j * ldb] : cmul(B[i + j * ldb], zop(T, ldt, j, j, md));
                for (long l = 0; l < j; l++) s += cmul(B[i + l * ldb], zop(T, ldt, l, j, md));
                B[i + j * ldb] = s;
            }
        else
            for (long j = 0; j < n; j++) {
                cd s = unit ? B[i + j * ldb] : cmul(B[i + j * ldb], zop(T, ldt, j, j, md));
                for (long l = j + 1; l < n; l++) s += cmul(B[i + l * ldb], zop(T, ldt, l, j, md));
                B[i + j * ldb] = s;
            }
    }
}

#include "accelerate_lapackref_aux.h"
#include "accelerate_lapackref_lin.h"
#include "accelerate_lapackref_ort.h"
#include "accelerate_lapackref_eig.h"
#include "accelerate_lapackref_ent.h"
#include "accelerate_lapackref_w.h"
#include "accelerate_lapackref_x1.h"
#include "accelerate_lapackref_x2.h"
#include "accelerate_lapackref_x3.h"
#include "accelerate_lapackref_x4.h"
#include "accelerate_lapackref_w2.h"
#include "accelerate_lapackref_x5.h"
#include "accelerate_lapackref_x6.h"

/* ---------------------------------------------------------------- nomes da Apple */
#if defined(__MACH__)
# if defined(__aarch64__)
#  define MOS_UP_S2(x) #x
#  define MOS_UP_S(x) MOS_UP_S2(x)
#  define MOS_UP MOS_UP_S(__USER_LABEL_PREFIX__)
#  define MLA_NOME(id, n, t) __asm__(".text\n.globl \"" MOS_UP n "\"\n.p2align 2\n\"" MOS_UP n "\":\n\tb " MOS_UP #t "\n");
# else
#  define MLA_NOME(id, n, t) __asm__(".text\n.globl \"_" n "\"\n\"_" n "\":\n\tjmp _" #t "\n");
# endif
#else
# define MLA_NOME(id, n, t) extern __typeof(t) id __asm__(n) __attribute__((alias(#t)));
#endif
#include "accelerate_lapackref_nomes.h"
#include "accelerate_lapackref_nomes2.h"
#include "accelerate_lapackref_x5n.h"
#include "accelerate_lapackref_x6n.h"
#include "accelerate_lapackref_x5r.h"
