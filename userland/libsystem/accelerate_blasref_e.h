/*
 * mOS — molde das entradas do BLAS (accelerate_blasref.c): interface Fortran (?gemm_, ...) e cblas_* de um tipo e
 * de uma largura de inteiro. Incluído oito vezes: P, T, R, CPLX, RFLT (R é float) e os nomes especiais
 * (NRM2N, ASUMN, IAMAXN, RSCALN, ROTRN) do tipo; I (int ou long) e SUF (_32 ou _64) da largura.
 * As funções saem com nomes internos (mbl_*, mcb_*); os nomes da Apple são apelidos (accelerate_blasref_nomes.h).
 * Código original do mOS (MIT).
 */

#define NM(x) XCAT3(bl_, P, x)
#define EN(x) XCAT4(mbl_, P, x, SUF)
#define XN(x) XCAT3(mbl_, x, SUF)
#define CB(x) XCAT4(mcb_cblas_, P, x, SUF)
#define XCB(x) XCAT3(mcb_cblas_, x, SUF)
#define ST NM(st_t)
#define NAME(x) XSTR(P) #x

#if CPLX
# define ZT(p) (*(const T *)(p))
#else
# define ZT(p) (p)
#endif

/* ================================================================ Fortran, nível 1 */
void EN(axpy)(const I *n, const T *a, const T *x, const I *ix, T *y, const I *iy) { NM(axpy)(*n, *a, x, *ix, y, *iy); }
void EN(axpby)(const I *n, const T *a, const T *x, const I *ix, const T *b, T *y, const I *iy) {
    NM(axpby)(*n, *a, x, *ix, *b, y, *iy);
}
void EN(copy)(const I *n, const T *x, const I *ix, T *y, const I *iy) { NM(copy)(*n, x, *ix, y, *iy); }
void EN(swap)(const I *n, T *x, const I *ix, T *y, const I *iy) { NM(swap)(*n, x, *ix, y, *iy); }
void EN(scal)(const I *n, const T *a, T *x, const I *ix) { NM(scal)(*n, *a, x, *ix); }
R XN(NRM2N)(const I *n, const T *x, const I *ix) { return NM(nrm2)(*n, x, *ix); }
R XN(ASUMN)(const I *n, const T *x, const I *ix) { return NM(asum)(*n, x, *ix); }
I XN(IAMAXN)(const I *n, const T *x, const I *ix) { return (I)NM(iamax)(*n, x, *ix); }
#if CPLX
void XN(RSCALN)(const I *n, const R *a, T *x, const I *ix) { NM(rscal)(*n, *a, x, *ix); }
void XN(ROTRN)(const I *n, T *x, const I *ix, T *y, const I *iy, const R *c, const R *s) { NM(rot)(*n, x, *ix, y, *iy, *c, *s); }
void EN(dotc)(T *ret, const I *n, const T *x, const I *ix, const T *y, const I *iy) { *ret = NM(dot)(*n, x, *ix, y, *iy, 1); }
void EN(dotu)(T *ret, const I *n, const T *x, const I *ix, const T *y, const I *iy) { *ret = NM(dot)(*n, x, *ix, y, *iy, 0); }
void EN(rotg)(T *a, const T *b, R *c, T *s) { NM(rotgc)(a, *b, c, s); }
/* LAPACK auxiliar: maior |x_i| verdadeiro (não |re| + |im|) e soma dos |x_i| */
I XN(IMAX1N)(const I *n, const T *x, const I *ix) {
    long nn = *n, inc = *ix;
    if (nn < 1 || inc <= 0) return 0;
    long k = 0; R m = 0;
    for (long i = 0; i < nn; i++) { R v = HYPOT(__real__ x[i * inc], __imag__ x[i * inc]); if (v > m) { m = v; k = i; } }
    return (I)(k + 1);
}
R XN(SUM1N)(const I *n, const T *x, const I *ix) {
    long nn = *n, inc = *ix; double s = 0;
    if (nn <= 0 || inc <= 0) return 0;
    for (long i = 0; i < nn; i++) s += HYPOT(__real__ x[i * inc], __imag__ x[i * inc]);
    return (R)s;
}
#else
R EN(dot)(const I *n, const T *x, const I *ix, const T *y, const I *iy) { return NM(dot)(*n, x, *ix, y, *iy, 0); }
void EN(rot)(const I *n, T *x, const I *ix, T *y, const I *iy, const R *c, const R *s) { NM(rot)(*n, x, *ix, y, *iy, *c, *s); }
void EN(rotg)(T *a, T *b, T *c, T *s) { NM(rotgr)(a, b, c, s); }
void EN(rotm)(const I *n, T *x, const I *ix, T *y, const I *iy, const T *p) { NM(rotm)(*n, x, *ix, y, *iy, p); }
void EN(rotmg)(T *d1, T *d2, T *x1, const T *y1, T *p) { NM(rotmg)(d1, d2, x1, *y1, p); }
#endif
#if RFLT && IS32
/* interface clássica (f2c): as funções REAL devolvem double */
double XCAT3(mbl_, NRM2N, _32o)(const I *n, const T *x, const I *ix) { return NM(nrm2)(*n, x, *ix); }
double XCAT3(mbl_, ASUMN, _32o)(const I *n, const T *x, const I *ix) { return NM(asum)(*n, x, *ix); }
# if CPLX
double XCAT3(mbl_, SUM1N, _32o)(const I *n, const T *x, const I *ix) { return XN(SUM1N)(n, x, ix); }
# else
double XCAT3(mbl_, P, dot_32o)(const I *n, const T *x, const I *ix, const T *y, const I *iy) { return NM(dot)(*n, x, *ix, y, *iy, 0); }
# endif
#endif
#if RFLT && !CPLX
/* sdsdot = sb + soma em double; dsdot = soma em double */
float XN(sdsdot)(const I *n, const float *sb, const float *x, const I *ix, const float *y, const I *iy) {
    return (float)((double)*sb + (double)NM(dot)(*n, x, *ix, y, *iy, 0));
}
double XN(dsdot)(const I *n, const float *x, const I *ix, const float *y, const I *iy) {
    double s = 0; long nn = *n;
    if (nn <= 0) return 0;
    long px = bl_st(nn, *ix), py = bl_st(nn, *iy);
    for (long i = 0; i < nn; i++) s += (double)x[px + i * *ix] * (double)y[py + i * *iy];
    return s;
}
# if IS32
double mbl_sdsdot_32o(const I *n, const float *sb, const float *x, const I *ix, const float *y, const I *iy) {
    return (double)*sb + (double)NM(dot)(*n, x, *ix, y, *iy, 0);
}
# endif
#endif

/* ================================================================ Fortran, nível 2 */
void EN(gemv)(const char *tr, const I *m, const I *n, const T *alpha, const T *a, const I *lda, const T *x,
              const I *ix, const T *beta, T *y, const I *iy) {
    int md = bl_ftr(tr, CPLX);
    BCHK(md < 0, NAME(GEMV), 1); BCHK(*m < 0, NAME(GEMV), 2); BCHK(*n < 0, NAME(GEMV), 3);
    BCHK(*lda < (*m > 1 ? *m : 1), NAME(GEMV), 6); BCHK(*ix == 0, NAME(GEMV), 8); BCHK(*iy == 0, NAME(GEMV), 11);
    NM(gemv)(md, *m, *n, *alpha, a, *lda, x, *ix, *beta, y, *iy);
}
void EN(gbmv)(const char *tr, const I *m, const I *n, const I *kl, const I *ku, const T *alpha, const T *a,
              const I *lda, const T *x, const I *ix, const T *beta, T *y, const I *iy) {
    int md = bl_ftr(tr, CPLX);
    BCHK(md < 0, NAME(GBMV), 1); BCHK(*m < 0, NAME(GBMV), 2); BCHK(*n < 0, NAME(GBMV), 3);
    BCHK(*kl < 0, NAME(GBMV), 4); BCHK(*ku < 0, NAME(GBMV), 5); BCHK(*lda < *kl + *ku + 1, NAME(GBMV), 8);
    BCHK(*ix == 0, NAME(GBMV), 10); BCHK(*iy == 0, NAME(GBMV), 13);
    NM(gbmv)(md, *m, *n, *kl, *ku, *alpha, a, *lda, x, *ix, *beta, y, *iy);
}
#define DEF_SYMV(nome, herm)                                                                                           \
void EN(nome)(const char *u, const I *n, const T *alpha, const T *a, const I *lda, const T *x, const I *ix,           \
              const T *beta, T *y, const I *iy) {                                                                     \
    ST s = {(T *)a, *lda, 0, *n, 0, bl_up(u)};                                                                        \
    BCHK(bl_up(u) < 0, NAME(nome), 1); BCHK(*n < 0, NAME(nome), 2); BCHK(*lda < (*n > 1 ? *n : 1), NAME(nome), 5);     \
    BCHK(*ix == 0, NAME(nome), 7); BCHK(*iy == 0, NAME(nome), 10);                                                      \
    NM(symv)(&s, *n, *alpha, x, *ix, *beta, y, *iy, herm, 0);                                                          \
}
#define DEF_SBMV(nome, herm)                                                                                           \
void EN(nome)(const char *u, const I *n, const I *k, const T *alpha, const T *a, const I *lda, const T *x,           \
              const I *ix, const T *beta, T *y, const I *iy) {                                                        \
    ST s = {(T *)a, *lda, *k, *n, 1, bl_up(u)};                                                                       \
    BCHK(bl_up(u) < 0, NAME(nome), 1); BCHK(*n < 0, NAME(nome), 2); BCHK(*k < 0, NAME(nome), 3);                       \
    BCHK(*lda < *k + 1, NAME(nome), 6); BCHK(*ix == 0, NAME(nome), 8); BCHK(*iy == 0, NAME(nome), 11);                  \
    NM(symv)(&s, *n, *alpha, x, *ix, *beta, y, *iy, herm, 0);                                                          \
}
#define DEF_SPMV(nome, herm)                                                                                           \
void EN(nome)(const char *u, const I *n, const T *alpha, const T *ap, const T *x, const I *ix, const T *beta, T *y,  \
              const I *iy) {                                                                                          \
    ST s = {(T *)ap, 0, 0, *n, 2, bl_up(u)};                                                                          \
    BCHK(bl_up(u) < 0, NAME(nome), 1); BCHK(*n < 0, NAME(nome), 2); BCHK(*ix == 0, NAME(nome), 6);                     \
    BCHK(*iy == 0, NAME(nome), 9);                                                                                    \
    NM(symv)(&s, *n, *alpha, x, *ix, *beta, y, *iy, herm, 0);                                                          \
}
DEF_SYMV(symv, 0) DEF_SPMV(spmv, 0)
#if CPLX
DEF_SYMV(hemv, 1) DEF_SBMV(hbmv, 1) DEF_SPMV(hpmv, 1)
#else
DEF_SBMV(sbmv, 0)
#endif
/* trmv/trsv, tbmv/tbsv, tpmv/tpsv */
#define DEF_TR2(nome, kind, solve, KARGS, KVAL, LD, AN)                                                                \
void EN(nome)(const char *u, const char *tr, const char *dg, const I *n KARGS, const T *a LD, T *x, const I *ix) {    \
    int md = bl_ftr(tr, CPLX), up = bl_up(u), un = bl_diag(dg);                                                       \
    BCHK(up < 0, NAME(nome), 1); BCHK(md < 0, NAME(nome), 2); BCHK(un < 0, NAME(nome), 3); BCHK(*n < 0, NAME(nome), 4); \
    BCHK(*ix == 0, NAME(nome), AN);                                                                                   \
    ST s = {(T *)a, LDV, KVAL, *n, kind, up};                                                                 \
    if (solve) NM(trsv)(&s, md, un, *n, x, *ix); else NM(trmv)(&s, md, un, *n, x, *ix);                              \
}
#define NOARG
#define LDARG , const I *lda
#define KARG , const I *k
#define LDV *lda
DEF_TR2(trmv, 0, 0, NOARG, 0, LDARG, 8) DEF_TR2(trsv, 0, 1, NOARG, 0, LDARG, 8)
DEF_TR2(tbmv, 1, 0, KARG, *k, LDARG, 9) DEF_TR2(tbsv, 1, 1, KARG, *k, LDARG, 9)
#undef LDV
#define LDV 0
DEF_TR2(tpmv, 2, 0, NOARG, 0, NOARG, 7) DEF_TR2(tpsv, 2, 1, NOARG, 0, NOARG, 7)
#undef LDV
#if CPLX
void EN(geru)(const I *m, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *a, const I *lda) {
    BCHK(*m < 0, NAME(GERU), 1); BCHK(*n < 0, NAME(GERU), 2); BCHK(*ix == 0, NAME(GERU), 5); BCHK(*iy == 0, NAME(GERU), 7);
    BCHK(*lda < (*m > 1 ? *m : 1), NAME(GERU), 9);
    NM(ger)(*m, *n, *alpha, x, *ix, y, *iy, a, *lda, 0, 0);
}
void EN(gerc)(const I *m, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *a, const I *lda) {
    BCHK(*m < 0, NAME(GERC), 1); BCHK(*n < 0, NAME(GERC), 2); BCHK(*ix == 0, NAME(GERC), 5); BCHK(*iy == 0, NAME(GERC), 7);
    BCHK(*lda < (*m > 1 ? *m : 1), NAME(GERC), 9);
    NM(ger)(*m, *n, *alpha, x, *ix, y, *iy, a, *lda, 0, 1);
}
void EN(her)(const char *u, const I *n, const R *alpha, const T *x, const I *ix, T *a, const I *lda) {
    ST s = {a, *lda, 0, *n, 0, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(HER), 1); BCHK(*n < 0, NAME(HER), 2); BCHK(*ix == 0, NAME(HER), 5);
    BCHK(*lda < (*n > 1 ? *n : 1), NAME(HER), 7);
    NM(syr)(&s, *n, __builtin_complex(*alpha, (R)0), x, *ix, 1, 0);
}
void EN(hpr)(const char *u, const I *n, const R *alpha, const T *x, const I *ix, T *ap) {
    ST s = {ap, 0, 0, *n, 2, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(HPR), 1); BCHK(*n < 0, NAME(HPR), 2); BCHK(*ix == 0, NAME(HPR), 5);
    NM(syr)(&s, *n, __builtin_complex(*alpha, (R)0), x, *ix, 1, 0);
}
void EN(her2)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *a, const I *lda) {
    ST s = {a, *lda, 0, *n, 0, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(HER2), 1); BCHK(*n < 0, NAME(HER2), 2); BCHK(*ix == 0, NAME(HER2), 5);
    BCHK(*iy == 0, NAME(HER2), 7); BCHK(*lda < (*n > 1 ? *n : 1), NAME(HER2), 9);
    NM(syr2)(&s, *n, *alpha, x, *ix, y, *iy, 1, 0);
}
void EN(hpr2)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *ap) {
    ST s = {ap, 0, 0, *n, 2, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(HPR2), 1); BCHK(*n < 0, NAME(HPR2), 2); BCHK(*ix == 0, NAME(HPR2), 5); BCHK(*iy == 0, NAME(HPR2), 7);
    NM(syr2)(&s, *n, *alpha, x, *ix, y, *iy, 1, 0);
}
#else
void EN(ger)(const I *m, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *a, const I *lda) {
    BCHK(*m < 0, NAME(GER), 1); BCHK(*n < 0, NAME(GER), 2); BCHK(*ix == 0, NAME(GER), 5); BCHK(*iy == 0, NAME(GER), 7);
    BCHK(*lda < (*m > 1 ? *m : 1), NAME(GER), 9);
    NM(ger)(*m, *n, *alpha, x, *ix, y, *iy, a, *lda, 0, 0);
}
void EN(syr2)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *a, const I *lda) {
    ST s = {a, *lda, 0, *n, 0, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(SYR2), 1); BCHK(*n < 0, NAME(SYR2), 2); BCHK(*ix == 0, NAME(SYR2), 5);
    BCHK(*iy == 0, NAME(SYR2), 7); BCHK(*lda < (*n > 1 ? *n : 1), NAME(SYR2), 9);
    NM(syr2)(&s, *n, *alpha, x, *ix, y, *iy, 0, 0);
}
void EN(spr2)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, const T *y, const I *iy, T *ap) {
    ST s = {ap, 0, 0, *n, 2, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(SPR2), 1); BCHK(*n < 0, NAME(SPR2), 2); BCHK(*ix == 0, NAME(SPR2), 5); BCHK(*iy == 0, NAME(SPR2), 7);
    NM(syr2)(&s, *n, *alpha, x, *ix, y, *iy, 0, 0);
}
#endif
/* csyr/zsyr e cspr/zspr são auxiliares do LAPACK com a mesma forma */
void EN(syr)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, T *a, const I *lda) {
    ST s = {a, *lda, 0, *n, 0, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(SYR), 1); BCHK(*n < 0, NAME(SYR), 2); BCHK(*ix == 0, NAME(SYR), 5);
    BCHK(*lda < (*n > 1 ? *n : 1), NAME(SYR), 7);
    NM(syr)(&s, *n, *alpha, x, *ix, 0, 0);
}
void EN(spr)(const char *u, const I *n, const T *alpha, const T *x, const I *ix, T *ap) {
    ST s = {ap, 0, 0, *n, 2, bl_up(u)};
    BCHK(bl_up(u) < 0, NAME(SPR), 1); BCHK(*n < 0, NAME(SPR), 2); BCHK(*ix == 0, NAME(SPR), 5);
    NM(syr)(&s, *n, *alpha, x, *ix, 0, 0);
}

/* ================================================================ Fortran, nível 3 */
void EN(gemm)(const char *ta, const char *tb, const I *m, const I *n, const I *k, const T *alpha, const T *a,
              const I *lda, const T *b, const I *ldb, const T *beta, T *c, const I *ldc) {
    int ma = bl_ftr(ta, CPLX), mb = bl_ftr(tb, CPLX);
    long ra = ma == 0 ? *m : *k, rb = mb == 0 ? *k : *n;
    BCHK(ma < 0, NAME(GEMM), 1); BCHK(mb < 0, NAME(GEMM), 2); BCHK(*m < 0, NAME(GEMM), 3); BCHK(*n < 0, NAME(GEMM), 4);
    BCHK(*k < 0, NAME(GEMM), 5); BCHK(*lda < (ra > 1 ? ra : 1), NAME(GEMM), 8); BCHK(*ldb < (rb > 1 ? rb : 1), NAME(GEMM), 10);
    BCHK(*ldc < (*m > 1 ? *m : 1), NAME(GEMM), 13);
    NM(gemm)(ma, mb, *m, *n, *k, *alpha, a, *lda, b, *ldb, *beta, c, *ldc);
}
#define DEF_SYMM(nome, herm)                                                                                           \
void EN(nome)(const char *sd, const char *u, const I *m, const I *n, const T *alpha, const T *a, const I *lda,        \
              const T *b, const I *ldb, const T *beta, T *c, const I *ldc) {                                          \
    int l = bl_side(sd), up = bl_up(u); long na = l == 1 ? *m : *n;                                                    \
    BCHK(l < 0, NAME(nome), 1); BCHK(up < 0, NAME(nome), 2); BCHK(*m < 0, NAME(nome), 3); BCHK(*n < 0, NAME(nome), 4);  \
    BCHK(*lda < (na > 1 ? na : 1), NAME(nome), 7); BCHK(*ldb < (*m > 1 ? *m : 1), NAME(nome), 9);                       \
    BCHK(*ldc < (*m > 1 ? *m : 1), NAME(nome), 12);                                                                   \
    NM(symm)(l, up, *m, *n, *alpha, a, *lda, b, *ldb, *beta, c, *ldc, herm);                                           \
}
DEF_SYMM(symm, 0)
void EN(syrk)(const char *u, const char *tr, const I *n, const I *k, const T *alpha, const T *a, const I *lda,
              const T *beta, T *c, const I *ldc) {
    int up = bl_up(u), t = bl_ftr(tr, 0); long ra = t == 0 ? *n : *k;
    BCHK(up < 0, NAME(SYRK), 1); BCHK(t < 0 || (CPLX && bl_ftr(tr, 1) == 2), NAME(SYRK), 2); BCHK(*n < 0, NAME(SYRK), 3);
    BCHK(*k < 0, NAME(SYRK), 4); BCHK(*lda < (ra > 1 ? ra : 1), NAME(SYRK), 7); BCHK(*ldc < (*n > 1 ? *n : 1), NAME(SYRK), 10);
    NM(syrk)(up, t != 0, *n, *k, *alpha, a, *lda, *beta, c, *ldc, 0);
}
void EN(syr2k)(const char *u, const char *tr, const I *n, const I *k, const T *alpha, const T *a, const I *lda,
               const T *b, const I *ldb, const T *beta, T *c, const I *ldc) {
    int up = bl_up(u), t = bl_ftr(tr, 0); long ra = t == 0 ? *n : *k;
    BCHK(up < 0, NAME(SYR2K), 1); BCHK(t < 0 || (CPLX && bl_ftr(tr, 1) == 2), NAME(SYR2K), 2); BCHK(*n < 0, NAME(SYR2K), 3);
    BCHK(*k < 0, NAME(SYR2K), 4); BCHK(*lda < (ra > 1 ? ra : 1), NAME(SYR2K), 7); BCHK(*ldb < (ra > 1 ? ra : 1), NAME(SYR2K), 9);
    BCHK(*ldc < (*n > 1 ? *n : 1), NAME(SYR2K), 12);
    NM(syr2k)(up, t != 0, *n, *k, *alpha, a, *lda, b, *ldb, *beta, c, *ldc, 0);
}
#if CPLX
DEF_SYMM(hemm, 1)
void EN(herk)(const char *u, const char *tr, const I *n, const I *k, const R *alpha, const T *a, const I *lda,
              const R *beta, T *c, const I *ldc) {
    int up = bl_up(u), t = bl_ftr(tr, 1); long ra = t == 0 ? *n : *k;
    BCHK(up < 0, NAME(HERK), 1); BCHK(t != 0 && t != 2, NAME(HERK), 2); BCHK(*n < 0, NAME(HERK), 3);
    BCHK(*k < 0, NAME(HERK), 4); BCHK(*lda < (ra > 1 ? ra : 1), NAME(HERK), 7); BCHK(*ldc < (*n > 1 ? *n : 1), NAME(HERK), 10);
    NM(syrk)(up, t != 0, *n, *k, __builtin_complex(*alpha, (R)0), a, *lda, __builtin_complex(*beta, (R)0), c, *ldc, 1);
}
void EN(her2k)(const char *u, const char *tr, const I *n, const I *k, const T *alpha, const T *a, const I *lda,
               const T *b, const I *ldb, const R *beta, T *c, const I *ldc) {
    int up = bl_up(u), t = bl_ftr(tr, 1); long ra = t == 0 ? *n : *k;
    BCHK(up < 0, NAME(HER2K), 1); BCHK(t != 0 && t != 2, NAME(HER2K), 2); BCHK(*n < 0, NAME(HER2K), 3);
    BCHK(*k < 0, NAME(HER2K), 4); BCHK(*lda < (ra > 1 ? ra : 1), NAME(HER2K), 7); BCHK(*ldb < (ra > 1 ? ra : 1), NAME(HER2K), 9);
    BCHK(*ldc < (*n > 1 ? *n : 1), NAME(HER2K), 12);
    NM(syr2k)(up, t != 0, *n, *k, *alpha, a, *lda, b, *ldb, __builtin_complex(*beta, (R)0), c, *ldc, 1);
}
#endif
#define DEF_TRMM(nome, solve)                                                                                          \
void EN(nome)(const char *sd, const char *u, const char *tr, const char *dg, const I *m, const I *n, const T *alpha,  \
              const T *a, const I *lda, T *b, const I *ldb) {                                                         \
    int l = bl_side(sd), up = bl_up(u), md = bl_ftr(tr, CPLX), un = bl_diag(dg); long na = l == 1 ? *m : *n;          \
    BCHK(l < 0, NAME(nome), 1); BCHK(up < 0, NAME(nome), 2); BCHK(md < 0, NAME(nome), 3); BCHK(un < 0, NAME(nome), 4);  \
    BCHK(*m < 0, NAME(nome), 5); BCHK(*n < 0, NAME(nome), 6); BCHK(*lda < (na > 1 ? na : 1), NAME(nome), 9);          \
    BCHK(*ldb < (*m > 1 ? *m : 1), NAME(nome), 11);                                                                   \
    NM(trmm)(l, up, md, un, *m, *n, *alpha, a, *lda, b, *ldb, solve);                                                 \
}
DEF_TRMM(trmm, 0) DEF_TRMM(trsm, 1)

/* ================================================================ cblas */
#if CPLX
# define CS const void *
#else
# define CS const T
#endif
/* nível 1 */
void CB(axpy)(const I n, CS alpha, const void *x, const I ix, void *y, const I iy) { NM(axpy)(n, ZT(alpha), x, ix, y, iy); }
void CB(copy)(const I n, const void *x, const I ix, void *y, const I iy) { NM(copy)(n, x, ix, y, iy); }
void CB(swap)(const I n, void *x, const I ix, void *y, const I iy) { NM(swap)(n, x, ix, y, iy); }
void CB(scal)(const I n, CS alpha, void *x, const I ix) { NM(scal)(n, ZT(alpha), x, ix); }
R XCB(NRM2N)(const I n, const void *x, const I ix) { return NM(nrm2)(n, x, ix); }
R XCB(ASUMN)(const I n, const void *x, const I ix) { return NM(asum)(n, x, ix); }
I XCB(IAMAXN)(const I n, const void *x, const I ix) { long k = NM(iamax)(n, x, ix); return (I)(k > 0 ? k - 1 : 0); }
void XCAT4(mcb_catlas_, P, axpby, SUF)(const I n, CS alpha, const void *x, const I ix, CS beta, void *y, const I iy) {
    NM(axpby)(n, ZT(alpha), x, ix, ZT(beta), y, iy);
}
void XCAT4(mcb_catlas_, P, set, SUF)(const I n, CS alpha, void *x, const I ix) { NM(set)(n, ZT(alpha), x, ix); }
#if CPLX
void XCB(RSCALN)(const I n, const R alpha, void *x, const I ix) { NM(rscal)(n, alpha, x, ix); }
void XCB(ROTRN)(const I n, void *x, const I ix, void *y, const I iy, const R c, const R s) { NM(rot)(n, x, ix, y, iy, c, s); }
void CB(dotu_sub)(const I n, const void *x, const I ix, const void *y, const I iy, void *r) { *(T *)r = NM(dot)(n, x, ix, y, iy, 0); }
void CB(dotc_sub)(const I n, const void *x, const I ix, const void *y, const I iy, void *r) { *(T *)r = NM(dot)(n, x, ix, y, iy, 1); }
void CB(rotg)(void *a, void *b, R *c, void *s) { NM(rotgc)(a, *(T *)b, c, s); }
#else
T CB(dot)(const I n, const T *x, const I ix, const T *y, const I iy) { return NM(dot)(n, x, ix, y, iy, 0); }
void CB(rot)(const I n, T *x, const I ix, T *y, const I iy, const T c, const T s) { NM(rot)(n, x, ix, y, iy, c, s); }
void CB(rotg)(T *a, T *b, T *c, T *s) { NM(rotgr)(a, b, c, s); }
void CB(rotm)(const I n, T *x, const I ix, T *y, const I iy, const T *p) { NM(rotm)(n, x, ix, y, iy, p); }
void CB(rotmg)(T *d1, T *d2, T *b1, const T b2, T *p) { NM(rotmg)(d1, d2, b1, b2, p); }
# if RFLT
float XCB(sdsdot)(const I n, const float sb, const float *x, const I ix, const float *y, const I iy) {
    return (float)((double)sb + (double)NM(dot)(n, x, ix, y, iy, 0));
}
double XCB(dsdot)(const I n, const float *x, const I ix, const float *y, const I iy) {
    I nn = n; return XN(dsdot)(&nn, x, &ix, y, &iy);
}
# endif
#endif
/* nível 2 */
void CB(gemv)(const int o, const int tr, const I m, const I n, CS alpha, const void *a, const I lda, const void *x,
              const I ix, CS beta, void *y, const I iy) {
    int md = bl_ctr(tr), rm = o == 101;
    CCHK(o != 101 && o != 102, NAME(cblas_gemv), 1); CCHK(md < 0, NAME(cblas_gemv), 2);
    CCHK(m < 0, NAME(cblas_gemv), 3); CCHK(n < 0, NAME(cblas_gemv), 4);
    CCHK(lda < ((rm ? n : m) > 1 ? (rm ? n : m) : 1), NAME(cblas_gemv), 7); CCHK(ix == 0, NAME(cblas_gemv), 9);
    CCHK(iy == 0, NAME(cblas_gemv), 12);
    if (rm) NM(gemv)(bl_mdt[md], n, m, ZT(alpha), a, lda, x, ix, ZT(beta), y, iy);
    else NM(gemv)(md, m, n, ZT(alpha), a, lda, x, ix, ZT(beta), y, iy);
}
void CB(gbmv)(const int o, const int tr, const I m, const I n, const I kl, const I ku, CS alpha, const void *a,
              const I lda, const void *x, const I ix, CS beta, void *y, const I iy) {
    int md = bl_ctr(tr), rm = o == 101;
    CCHK(o != 101 && o != 102, NAME(cblas_gbmv), 1); CCHK(md < 0, NAME(cblas_gbmv), 2);
    CCHK(m < 0 || n < 0 || kl < 0 || ku < 0, NAME(cblas_gbmv), 3); CCHK(lda < kl + ku + 1, NAME(cblas_gbmv), 9);
    CCHK(ix == 0, NAME(cblas_gbmv), 11); CCHK(iy == 0, NAME(cblas_gbmv), 14);
    if (rm) NM(gbmv)(bl_mdt[md], n, m, ku, kl, ZT(alpha), a, lda, x, ix, ZT(beta), y, iy);
    else NM(gbmv)(md, m, n, kl, ku, ZT(alpha), a, lda, x, ix, ZT(beta), y, iy);
}
#define DEF_CSYMV(nome, herm, kind, KARG, KV, AARG, LDV)                                                               \
void CB(nome)(const int o, const int u, const I n KARG, CS alpha, const void *a AARG, const void *x, const I ix,      \
              CS beta, void *y, const I iy) {                                                                         \
    int up = bl_cup(u), rm = o == 101;                                                                                \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(up < 0, NAME(cblas_##nome), 2);                            \
    CCHK(n < 0, NAME(cblas_##nome), 3); CCHK(ix == 0 || iy == 0, NAME(cblas_##nome), 9);                               \
    ST s = {(T *)a, LDV, KV, n, kind, rm ? !up : up};                                                                 \
    NM(symv)(&s, n, ZT(alpha), x, ix, ZT(beta), y, iy, herm, rm && herm);                                             \
}
#define CKARG , const I k
#define CLDARG , const I lda
DEF_CSYMV(spmv, 0, 2, NOARG, 0, NOARG, 0)
#if CPLX
DEF_CSYMV(hemv, 1, 0, NOARG, 0, CLDARG, lda) DEF_CSYMV(hbmv, 1, 1, CKARG, k, CLDARG, lda) DEF_CSYMV(hpmv, 1, 2, NOARG, 0, NOARG, 0)
#else
DEF_CSYMV(symv, 0, 0, NOARG, 0, CLDARG, lda) DEF_CSYMV(sbmv, 0, 1, CKARG, k, CLDARG, lda)
#endif
#define DEF_CTR2(nome, kind, solve, KARG, KV, AARG, LDV)                                                               \
void CB(nome)(const int o, const int u, const int tr, const int dg, const I n KARG, const void *a AARG, void *x,     \
              const I ix) {                                                                                           \
    int up = bl_cup(u), md = bl_ctr(tr), un = bl_cdiag(dg), rm = o == 101;                                            \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(up < 0, NAME(cblas_##nome), 2);                            \
    CCHK(md < 0, NAME(cblas_##nome), 3); CCHK(un < 0, NAME(cblas_##nome), 4); CCHK(n < 0, NAME(cblas_##nome), 5);       \
    CCHK(ix == 0, NAME(cblas_##nome), 9);                                                                             \
    ST s = {(T *)a, LDV, KV, n, kind, rm ? !up : up};                                                                 \
    if (rm) md = bl_mdt[md];                                                                                          \
    if (solve) NM(trsv)(&s, md, un, n, x, ix); else NM(trmv)(&s, md, un, n, x, ix);                                  \
}
DEF_CTR2(trmv, 0, 0, NOARG, 0, CLDARG, lda) DEF_CTR2(trsv, 0, 1, NOARG, 0, CLDARG, lda)
DEF_CTR2(tbmv, 1, 0, CKARG, k, CLDARG, lda) DEF_CTR2(tbsv, 1, 1, CKARG, k, CLDARG, lda)
DEF_CTR2(tpmv, 2, 0, NOARG, 0, NOARG, 0) DEF_CTR2(tpsv, 2, 1, NOARG, 0, NOARG, 0)
#define DEF_CGER(nome, cjfirst, cjy)                                                                                   \
void CB(nome)(const int o, const I m, const I n, CS alpha, const void *x, const I ix, const void *y, const I iy,     \
              void *a, const I lda) {                                                                                 \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(m < 0, NAME(cblas_##nome), 2);                             \
    CCHK(n < 0, NAME(cblas_##nome), 3); CCHK(ix == 0, NAME(cblas_##nome), 6); CCHK(iy == 0, NAME(cblas_##nome), 8);     \
    if (o == 101) NM(ger)(n, m, ZT(alpha), y, iy, x, ix, a, lda, cjfirst, 0);                                          \
    else NM(ger)(m, n, ZT(alpha), x, ix, y, iy, a, lda, 0, cjy);                                                       \
}
#if CPLX
DEF_CGER(geru, 0, 0) DEF_CGER(gerc, 1, 1)
#else
DEF_CGER(ger, 0, 0)
#endif
#define DEF_CSYR(nome, herm, AT_, kind, AARG, LDV)                                                                     \
void CB(nome)(const int o, const int u, const I n, AT_ alpha, const void *x, const I ix, void *a AARG) {             \
    int up = bl_cup(u), rm = o == 101;                                                                                \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(up < 0, NAME(cblas_##nome), 2);                            \
    CCHK(n < 0, NAME(cblas_##nome), 3); CCHK(ix == 0, NAME(cblas_##nome), 6);                                          \
    ST s = {a, LDV, 0, n, kind, rm ? !up : up};                                                                       \
    NM(syr)(&s, n, herm ? MKR(alpha) : ZTA(alpha), x, ix, herm, rm && herm);                                          \
}
#define DEF_CSYR2(nome, herm, kind, AARG, LDV)                                                                         \
void CB(nome)(const int o, const int u, const I n, CS alpha, const void *x, const I ix, const void *y, const I iy,    \
              void *a AARG) {                                                                                         \
    int up = bl_cup(u), rm = o == 101;                                                                                \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(up < 0, NAME(cblas_##nome), 2);                            \
    CCHK(n < 0, NAME(cblas_##nome), 3); CCHK(ix == 0 || iy == 0, NAME(cblas_##nome), 6);                               \
    ST s = {a, LDV, 0, n, kind, rm ? !up : up};                                                                       \
    if (rm && herm) NM(syr2)(&s, n, ZT(alpha), y, iy, x, ix, 1, 1);                                                   \
    else NM(syr2)(&s, n, ZT(alpha), x, ix, y, iy, herm, 0);                                                           \
}
#if CPLX
# define MKR(a) __builtin_complex((R)(a), (R)0)
# define ZTA(a) MKR(a)
DEF_CSYR(her, 1, const R, 0, CLDARG, lda) DEF_CSYR(hpr, 1, const R, 2, NOARG, 0)
DEF_CSYR2(her2, 1, 0, CLDARG, lda) DEF_CSYR2(hpr2, 1, 2, NOARG, 0)
#else
# define MKR(a) (a)
# define ZTA(a) (a)
DEF_CSYR(syr, 0, const T, 0, CLDARG, lda) DEF_CSYR(spr, 0, const T, 2, NOARG, 0)
DEF_CSYR2(syr2, 0, 0, CLDARG, lda) DEF_CSYR2(spr2, 0, 2, NOARG, 0)
#endif
#undef MKR
#undef ZTA
/* nível 3 */
void CB(gemm)(const int o, const int ta, const int tb, const I m, const I n, const I k, CS alpha, const void *a,
              const I lda, const void *b, const I ldb, CS beta, void *c, const I ldc) {
    int ma = bl_ctr(ta), mb = bl_ctr(tb);
    CCHK(o != 101 && o != 102, NAME(cblas_gemm), 1); CCHK(ma < 0, NAME(cblas_gemm), 2); CCHK(mb < 0, NAME(cblas_gemm), 3);
    CCHK(m < 0, NAME(cblas_gemm), 4); CCHK(n < 0, NAME(cblas_gemm), 5); CCHK(k < 0, NAME(cblas_gemm), 6);
    if (o == 101) NM(gemm)(mb, ma, n, m, k, ZT(alpha), b, ldb, a, lda, ZT(beta), c, ldc);
    else NM(gemm)(ma, mb, m, n, k, ZT(alpha), a, lda, b, ldb, ZT(beta), c, ldc);
}
void CB(gemm_singlecore)(const int o, const int ta, const int tb, const I m, const I n, const I k, CS alpha,
                         const void *a, const I lda, const void *b, const I ldb, CS beta, void *c, const I ldc) {
    CB(gemm)(o, ta, tb, m, n, k, alpha, a, lda, b, ldb, beta, c, ldc);
}
void CB(gemv_singlecore)(const int o, const int tr, const I m, const I n, CS alpha, const void *a, const I lda,
                         const void *x, const I ix, CS beta, void *y, const I iy) {
    CB(gemv)(o, tr, m, n, alpha, a, lda, x, ix, beta, y, iy);
}
#define DEF_CSYMM(nome, herm)                                                                                          \
void CB(nome)(const int o, const int sd, const int u, const I m, const I n, CS alpha, const void *a, const I lda,     \
              const void *b, const I ldb, CS beta, void *c, const I ldc) {                                            \
    int l = bl_cside(sd), up = bl_cup(u);                                                                             \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(l < 0, NAME(cblas_##nome), 2);                             \
    CCHK(up < 0, NAME(cblas_##nome), 3); CCHK(m < 0 || n < 0, NAME(cblas_##nome), 4);                                  \
    if (o == 101) NM(symm)(!l, !up, n, m, ZT(alpha), a, lda, b, ldb, ZT(beta), c, ldc, herm);                          \
    else NM(symm)(l, up, m, n, ZT(alpha), a, lda, b, ldb, ZT(beta), c, ldc, herm);                                     \
}
DEF_CSYMM(symm, 0)
#if CPLX
DEF_CSYMM(hemm, 1)
#endif
void CB(syrk)(const int o, const int u, const int tr, const I n, const I k, CS alpha, const void *a, const I lda,
              CS beta, void *c, const I ldc) {
    int up = bl_cup(u), t = bl_ctr(tr);
    CCHK(o != 101 && o != 102, NAME(cblas_syrk), 1); CCHK(up < 0, NAME(cblas_syrk), 2);
    CCHK(t < 0 || (CPLX && t == 2), NAME(cblas_syrk), 3); CCHK(n < 0 || k < 0, NAME(cblas_syrk), 4);
    if (o == 101) { up = !up; t = !t; }
    NM(syrk)(up, t != 0, n, k, ZT(alpha), a, lda, ZT(beta), c, ldc, 0);
}
void CB(syr2k)(const int o, const int u, const int tr, const I n, const I k, CS alpha, const void *a, const I lda,
               const void *b, const I ldb, CS beta, void *c, const I ldc) {
    int up = bl_cup(u), t = bl_ctr(tr);
    CCHK(o != 101 && o != 102, NAME(cblas_syr2k), 1); CCHK(up < 0, NAME(cblas_syr2k), 2);
    CCHK(t < 0 || (CPLX && t == 2), NAME(cblas_syr2k), 3); CCHK(n < 0 || k < 0, NAME(cblas_syr2k), 4);
    if (o == 101) { up = !up; t = !t; }
    NM(syr2k)(up, t != 0, n, k, ZT(alpha), a, lda, b, ldb, ZT(beta), c, ldc, 0);
}
#if CPLX
void CB(herk)(const int o, const int u, const int tr, const I n, const I k, const R alpha, const void *a, const I lda,
              const R beta, void *c, const I ldc) {
    int up = bl_cup(u), t = bl_ctr(tr);
    CCHK(o != 101 && o != 102, NAME(cblas_herk), 1); CCHK(up < 0, NAME(cblas_herk), 2);
    CCHK(t != 0 && t != 2, NAME(cblas_herk), 3); CCHK(n < 0 || k < 0, NAME(cblas_herk), 4);
    if (o == 101) { up = !up; t = t ? 0 : 2; }
    NM(syrk)(up, t != 0, n, k, __builtin_complex(alpha, (R)0), a, lda, __builtin_complex(beta, (R)0), c, ldc, 1);
}
void CB(her2k)(const int o, const int u, const int tr, const I n, const I k, const void *alpha, const void *a,
               const I lda, const void *b, const I ldb, const R beta, void *c, const I ldc) {
    int up = bl_cup(u), t = bl_ctr(tr);
    T al = *(const T *)alpha;
    CCHK(o != 101 && o != 102, NAME(cblas_her2k), 1); CCHK(up < 0, NAME(cblas_her2k), 2);
    CCHK(t != 0 && t != 2, NAME(cblas_her2k), 3); CCHK(n < 0 || k < 0, NAME(cblas_her2k), 4);
    if (o == 101) { up = !up; t = t ? 0 : 2; al = __builtin_complex(__real__ al, -__imag__ al); }
    NM(syr2k)(up, t != 0, n, k, al, a, lda, b, ldb, __builtin_complex(beta, (R)0), c, ldc, 1);
}
#endif
#define DEF_CTRMM(nome, solve)                                                                                         \
void CB(nome)(const int o, const int sd, const int u, const int tr, const int dg, const I m, const I n, CS alpha,    \
              const void *a, const I lda, void *b, const I ldb) {                                                     \
    int l = bl_cside(sd), up = bl_cup(u), md = bl_ctr(tr), un = bl_cdiag(dg);                                         \
    CCHK(o != 101 && o != 102, NAME(cblas_##nome), 1); CCHK(l < 0, NAME(cblas_##nome), 2);                             \
    CCHK(up < 0, NAME(cblas_##nome), 3); CCHK(md < 0, NAME(cblas_##nome), 4); CCHK(un < 0, NAME(cblas_##nome), 5);      \
    CCHK(m < 0 || n < 0, NAME(cblas_##nome), 6);                                                                      \
    if (o == 101) NM(trmm)(!l, !up, md, un, n, m, ZT(alpha), a, lda, b, ldb, solve);                                  \
    else NM(trmm)(l, up, md, un, m, n, ZT(alpha), a, lda, b, ldb, solve);                                             \
}
DEF_CTRMM(trmm, 0) DEF_CTRMM(trsm, 1)
#if !CPLX
void XCAT4(mcb_appleblas_, P, geadd, SUF)(const int o, const int ta, const int tb, const I m, const I n, const T alpha,
                                          const T *a, const I lda, const T beta, const T *b, const I ldb, T *c, const I ldc) {
    int ma = bl_ctr(ta), mb = bl_ctr(tb);
    CCHK(o != 101 && o != 102, NAME(appleblas_geadd), 1); CCHK(ma < 0, NAME(appleblas_geadd), 2);
    CCHK(mb < 0, NAME(appleblas_geadd), 3); CCHK(m < 0 || n < 0, NAME(appleblas_geadd), 4);
    if (o == 101) NM(geadd)(ma, mb, n, m, alpha, a, lda, beta, b, ldb, c, ldc);
    else NM(geadd)(ma, mb, m, n, alpha, a, lda, beta, b, ldb, c, ldc);
}
#endif

#undef CS
#undef ZT
#undef NM
#undef EN
#undef XN
#undef CB
#undef XCB
#undef ST
#undef NAME
#undef DEF_SYMV
#undef DEF_SBMV
#undef DEF_SPMV
#undef DEF_TR2
#undef NOARG
#undef LDARG
#undef KARG
#undef DEF_SYMM
#undef DEF_TRMM
#undef DEF_CSYMV
#undef CKARG
#undef CLDARG
#undef DEF_CTR2
#undef DEF_CGER
#undef DEF_CSYR
#undef DEF_CSYR2
#undef DEF_CSYMM
#undef DEF_CTRMM
