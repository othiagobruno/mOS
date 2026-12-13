/* Host: userland/libsystem/accelerate_blas_ref.c (+ accelerate_blas.c para conferir float contra double).
 * cc -O1 -o /tmp/abr tools/accelerate_blas_ref_test.c userland/libsystem/accelerate_blas_ref.c \
 *    userland/libsystem/accelerate_blas.c -lm && /tmp/abr   → "accelerate_blas_ref: N/N ok"
 * Confere cada rotina contra a conta direta em double, os três nomes (x_, x, x$NEWLAPACK) e o retorno float da
 * interface nova contra o double da clássica. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { float r, i; } cf;
typedef struct { double r, i; } cd;
#if defined(__APPLE__)
# define NL(n) __asm__("_" n)
#else
# define NL(n) __asm__(n)
#endif

void saxpy_(const int *, const float *, const float *, const int *, float *, const int *);
void saxpy_p(const int *, const float *, const float *, const int *, float *, const int *) NL("saxpy");
void saxpy_n(const int *, const float *, const float *, const int *, float *, const int *) NL("saxpy$NEWLAPACK");
void caxpy_(const int *, const cf *, const cf *, const int *, cf *, const int *);
void zswap_(const int *, cd *, const int *, cd *, const int *);
void dcopy_(const int *, const double *, const int *, double *, const int *);
double snrm2_(const int *, const float *, const int *);
float snrm2_n(const int *, const float *, const int *) NL("snrm2$NEWLAPACK");
double snrm2_p(const int *, const float *, const int *) NL("snrm2");
double dznrm2_(const int *, const cd *, const int *);
double sasum_(const int *, const float *, const int *);
float scasum_n(const int *, const cf *, const int *) NL("scasum$NEWLAPACK");
int isamax_(const int *, const float *, const int *);
int izamax_n(const int *, const cd *, const int *) NL("izamax$NEWLAPACK");
int lsame_(const char *, const char *);
double dcabs1_(const cd *);
void sgemm_(const char *, const char *, const int *, const int *, const int *, const float *, const float *, const int *,
            const float *, const int *, const float *, float *, const int *);
void sgemm_p(const char *, const char *, const int *, const int *, const int *, const float *, const float *, const int *,
             const float *, const int *, const float *, float *, const int *) NL("sgemm");
void dgemm_p(const char *, const char *, const int *, const int *, const int *, const double *, const double *, const int *,
             const double *, const int *, const double *, double *, const int *) NL("dgemm");
void sgemv_n(const char *, const int *, const int *, const float *, const float *, const int *, const float *, const int *,
             const float *, float *, const int *) NL("sgemv$NEWLAPACK");
void strsm_(const char *, const char *, const char *, const char *, const int *, const int *, const float *,
            const float *, const int *, float *, const int *);
void strsv_(const char *, const char *, const char *, const int *, const float *, const int *, float *, const int *);
void cgemm_(const char *, const char *, const int *, const int *, const int *, const cf *, const cf *, const int *,
            const cf *, const int *, const cf *, cf *, const int *);
void zgemm_(const char *, const char *, const int *, const int *, const int *, const cd *, const cd *, const int *,
            const cd *, const int *, const cd *, cd *, const int *);
void cgemv_(const char *, const int *, const int *, const cf *, const cf *, const int *, const cf *, const int *,
            const cf *, cf *, const int *);
void ctrsm_(const char *, const char *, const char *, const char *, const int *, const int *, const cf *,
            const cf *, const int *, cf *, const int *);
void ctrsv_(const char *, const char *, const char *, const int *, const cf *, const int *, cf *, const int *);

static int ok, tot;
static void chk(int c, const char *m) { tot++; if (c) ok++; else printf("FALHA: %s\n", m); }
static double rnd(void) { return (double)rand() / RAND_MAX * 2 - 1; }

int main(void) {
    srand(7);
    int n = 5, one = 1, two = 2, m1 = -1;
    float x[10], y[10], y2[10], y3[10], a = 0.5f;
    for (int i = 0; i < 10; i++) { x[i] = (float)rnd(); y[i] = y2[i] = y3[i] = (float)rnd(); }
    float ref[10];
    for (int i = 0; i < 10; i++) ref[i] = y[i];
    /* inc 2 em x, -1 em y: x[0],x[2].. somados a y[4],y[3].. */
    for (int i = 0; i < n; i++) ref[n - 1 - i] += a * x[2 * i];
    saxpy_(&n, &a, x, &two, y, &m1);
    saxpy_p(&n, &a, x, &two, y2, &m1);
    saxpy_n(&n, &a, x, &two, y3, &m1);
    int same = 1;
    for (int i = 0; i < 10; i++) same &= fabsf(y[i] - ref[i]) < 1e-6f && y[i] == y2[i] && y[i] == y3[i];
    chk(same, "saxpy inc 2/-1 nos três nomes");

    cf cx[4] = {{1, 2}, {3, -1}, {0, 1}, {-2, 0}}, cy[4] = {{0, 0}, {1, 1}, {2, 0}, {0, -3}}, ca = {0, 1};
    int four = 4;
    caxpy_(&four, &ca, cx, &one, cy, &one);   /* i*(1+2i) = -2+i */
    chk(cy[0].r == -2 && cy[0].i == 1 && cy[1].r == 2 && cy[1].i == 4, "caxpy");

    cd zx[3] = {{1, 1}, {2, 2}, {3, 3}}, zy[3] = {{-1, 0}, {-2, 0}, {-3, 0}};
    int three = 3;
    zswap_(&three, zx, &one, zy, &one);
    chk(zx[2].r == -3 && zy[0].r == 1 && zy[0].i == 1, "zswap");
    double dx[3] = {1, 2, 3}, dy[6] = {0};
    dcopy_(&three, dx, &one, dy, &two);
    chk(dy[0] == 1 && dy[2] == 2 && dy[4] == 3 && dy[1] == 0, "dcopy_ inc 2");

    float v[4] = {3, 4, 0, 0};
    int two_ = 2;
    double r1 = snrm2_(&two_, v, &one), r3 = snrm2_p(&two_, v, &one);
    float r2 = snrm2_n(&two_, v, &one);
    chk(r1 == 5.0 && r2 == 5.0f && r3 == 5.0, "snrm2: double na clássica, float na nova");
    float big[2] = {3e30f, 4e30f};
    chk(fabs(snrm2_(&two_, big, &one) / 5e30 - 1) < 1e-6, "snrm2 sem estouro");
    cd zz[2] = {{3, 0}, {0, 4}};
    chk(fabs(dznrm2_(&two_, zz, &one) - 5) < 1e-12, "dznrm2");
    float sv[3] = {-1, 2, -3};
    chk(sasum_(&three, sv, &one) == 6.0, "sasum");
    cf cs[2] = {{1, -2}, {-3, 4}};
    chk(scasum_n(&two_, cs, &one) == 10.0f, "scasum$NEWLAPACK");
    float im[5] = {1, -7, 7, 3, -2};
    int five = 5;
    chk(isamax_(&five, im, &one) == 2, "isamax primeiro máximo");
    cd izz[3] = {{1, 1}, {-2, 1.5}, {3, 0}};
    chk(izamax_n(&three, izz, &one) == 2, "izamax por |re|+|im|");
    chk(lsame_("u", "U") && !lsame_("L", "U"), "lsame_");
    cd c1 = {-1.5, 2};
    chk(dcabs1_(&c1) == 3.5, "dcabs1_");

    /* sgemm (N/T e T/N) contra dgemm em double */
    enum { M = 4, K = 3, NN = 5 };
    float A[M * K], AT[K * M], B[K * NN], BT[NN * K], C[M * NN], C2[M * NN];
    double Ad[M * K], Bd[K * NN], Cd[M * NN];
    for (int i = 0; i < M * K; i++) { A[i] = (float)rnd(); Ad[i] = A[i]; }
    for (int i = 0; i < M; i++) for (int j = 0; j < K; j++) AT[j + i * K] = A[i + j * M];
    for (int i = 0; i < K * NN; i++) { B[i] = (float)rnd(); Bd[i] = B[i]; }
    for (int i = 0; i < K; i++) for (int j = 0; j < NN; j++) BT[j + i * NN] = B[i + j * K];
    for (int i = 0; i < M * NN; i++) { C[i] = C2[i] = (float)rnd(); Cd[i] = C[i]; }
    int m = M, k = K, nn = NN;
    float al = 1.5f, be = -0.5f;
    double ald = 1.5, bed = -0.5;
    sgemm_("N", "T", &m, &nn, &k, &al, A, &m, BT, &nn, &be, C, &m);
    sgemm_p("t", "n", &m, &nn, &k, &al, AT, &k, B, &k, &be, C2, &m);
    dgemm_p("N", "N", &m, &nn, &k, &ald, Ad, &m, Bd, &k, &bed, Cd, &m);
    double e = 0;
    for (int i = 0; i < M * NN; i++) { e = fmax(e, fabs(C[i] - Cd[i])); e = fmax(e, fabs(C2[i] - Cd[i])); }
    chk(e < 1e-5, "sgemm N/T e T/N = dgemm");

    float yv[M], xv[K];
    for (int i = 0; i < K; i++) xv[i] = (float)rnd();
    for (int i = 0; i < M; i++) yv[i] = 1;
    float zero = 0, onef = 1;
    sgemv_n("N", &m, &k, &onef, A, &m, xv, &one, &zero, yv, &one);
    e = 0;
    for (int i = 0; i < M; i++) { double s = 0; for (int j = 0; j < K; j++) s += A[i + j * M] * xv[j]; e = fmax(e, fabs(s - yv[i])); }
    chk(e < 1e-6, "sgemv$NEWLAPACK com beta 0");

    /* strsm/strsv: resolve e multiplica de volta */
    float T[9] = {2, 0, 0, 1, 3, 0, -1, 0.5f, 4};   /* triangular superior, coluna-maior */
    float Bm[6] = {1, 2, 3, 4, 5, 6}, Bo[6];
    for (int i = 0; i < 6; i++) Bo[i] = Bm[i];
    int two2 = 2;
    strsm_("L", "U", "N", "N", &three, &two2, &onef, T, &three, Bm, &three);
    e = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 3; i++) {
        double s = 0; for (int l = 0; l < 3; l++) s += T[i + l * 3] * Bm[l + j * 3]; e = fmax(e, fabs(s - Bo[i + j * 3]));
    }
    chk(e < 1e-5, "strsm L/U/N");
    float Br[6] = {1, 2, 3, 4, 5, 6};
    /* X * T^T = B, com B 2x3 */
    strsm_("R", "U", "T", "N", &two2, &three, &onef, T, &three, Br, &two2);
    e = 0;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 3; j++) {
        double s = 0; for (int l = 0; l < 3; l++) s += Br[i + l * 2] * T[j + l * 3]; e = fmax(e, fabs(s - (1 + i + 2 * j)));
    }
    chk(e < 1e-5, "strsm R/U/T");
    float xs[3] = {1, 2, 3};
    strsv_("U", "T", "N", &three, T, &three, xs, &one);
    e = 0;
    for (int i = 0; i < 3; i++) { double s = 0; for (int l = 0; l < 3; l++) s += T[l + i * 3] * xs[l]; e = fmax(e, fabs(s - (i + 1))); }
    chk(e < 1e-5, "strsv U/T");

    /* cgemm (C/N) contra zgemm */
    cf CA[6], CB[6], CC[4];
    cd ZA[6], ZB[6], ZC[4];
    for (int i = 0; i < 6; i++) {
        CA[i].r = (float)rnd(); CA[i].i = (float)rnd(); ZA[i].r = CA[i].r; ZA[i].i = CA[i].i;
        CB[i].r = (float)rnd(); CB[i].i = (float)rnd(); ZB[i].r = CB[i].r; ZB[i].i = CB[i].i;
    }
    for (int i = 0; i < 4; i++) { CC[i].r = (float)rnd(); CC[i].i = 0; ZC[i].r = CC[i].r; ZC[i].i = 0; }
    cf cal = {1, -1}, cbe = {0.5f, 0};
    cd zal = {1, -1}, zbe = {0.5, 0};
    /* A^H (2x3)^H: A é 3x2, B é 3x2, C = A^H B é 2x2 */
    cgemm_("C", "N", &two2, &two2, &three, &cal, CA, &three, CB, &three, &cbe, CC, &two2);
    zgemm_("C", "N", &two2, &two2, &three, &zal, ZA, &three, ZB, &three, &zbe, ZC, &two2);
    e = 0;
    for (int i = 0; i < 4; i++) e = fmax(e, fabs(CC[i].r - ZC[i].r) + fabs(CC[i].i - ZC[i].i));
    chk(e < 1e-5, "cgemm C/N = zgemm");
    cf cxv[2] = {{1, 0}, {0, 1}}, cyv[3] = {{0, 0}, {0, 0}, {0, 0}};
    cf cone = {1, 0}, czero = {0, 0};
    cgemv_("N", &three, &two2, &cone, CA, &three, cxv, &one, &czero, cyv, &one);
    e = 0;
    for (int i = 0; i < 3; i++) {
        double r = CA[i].r - CA[i + 3].i, im2 = CA[i].i + CA[i + 3].r;
        e = fmax(e, fabs(cyv[i].r - r) + fabs(cyv[i].i - im2));
    }
    chk(e < 1e-6, "cgemv N");
    cf CT[4] = {{2, 1}, {0, 0}, {1, -1}, {3, 0}};   /* superior 2x2 */
    cf cb[2] = {{1, 0}, {0, 1}}, cb0[2] = {{1, 0}, {0, 1}};
    ctrsv_("U", "N", "N", &two2, CT, &two2, cb, &one);
    e = 0;
    for (int i = 0; i < 2; i++) {
        cd s = {0, 0};
        for (int l = 0; l < 2; l++) {
            cf t = CT[i + l * 2];
            s.r += t.r * cb[l].r - t.i * cb[l].i; s.i += t.r * cb[l].i + t.i * cb[l].r;
        }
        e = fmax(e, fabs(s.r - cb0[i].r) + fabs(s.i - cb0[i].i));
    }
    chk(e < 1e-5, "ctrsv U/N");
    cf cm[2] = {{1, 0}, {0, 1}};
    ctrsm_("L", "U", "C", "N", &two2, &one, &cone, CT, &two2, cm, &two2);   /* T^H x = b */
    e = 0;
    for (int i = 0; i < 2; i++) {
        cd s = {0, 0};
        for (int l = 0; l < 2; l++) {
            cf t = CT[l + i * 2]; t.i = -t.i;
            s.r += t.r * cm[l].r - t.i * cm[l].i; s.i += t.r * cm[l].i + t.i * cm[l].r;
        }
        e = fmax(e, fabs(s.r - cb0[i].r) + fabs(s.i - cb0[i].i));
    }
    chk(e < 1e-5, "ctrsm L/U/C");

    printf("accelerate_blas_ref: %d/%d ok\n", ok, tot);
    return ok == tot ? 0 : 1;
}
