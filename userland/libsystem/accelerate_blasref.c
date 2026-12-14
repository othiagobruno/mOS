/*
 * mOS — BLAS completo do Accelerate (libBLAS): níveis 1, 2 e 3 para s, d, c e z, nas três interfaces que a Apple
 * exporta para cada rotina:
 *   - Fortran clássica (DGEMM, DGEMM_, dgemm, dgemm_): inteiros de 32 bits e, nas funções REAL, retorno double (f2c);
 *   - "$NEWLAPACK": inteiros de 32 bits, retorno float (a interface do macOS 13.3);
 *   - "$NEWLAPACK$ILP64": inteiros de 64 bits.
 * E o cblas_* (ordem de linha e de coluna) nas mesmas larguras, os catlas_?axpby/?set, appleblas_?geadd, os
 * *_singlecore e o tratamento de erro (xerbla_, cblas_xerbla, SetBLASParamErrorProc).
 * Cada algoritmo existe uma vez (accelerate_blasref_t.h, genérico no tipo) e as entradas saem de
 * accelerate_blasref_e.h (genérico no tipo e na largura). Os nomes da Apple são apelidos das funções internas
 * (accelerate_blasref_nomes.h, gerado a partir da lista de símbolos que faltavam ao mOS).
 * Os comprimentos ocultos dos argumentos char (gfortran) são ignorados. Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>

double sqrt(double), fabs(double), hypot(double, double);
float sqrtf(float), fabsf(float), hypotf(float, float);
long write(int fd, const void *p, unsigned long n);
int snprintf(char *s, size_t n, const char *f, ...);
int vsnprintf(char *s, size_t n, const char *f, __builtin_va_list ap);
void exit(int);

#define CAT3(a, b, c) a##b##c
#define XCAT3(a, b, c) CAT3(a, b, c)
#define CAT4(a, b, c, d) a##b##c##d
#define XCAT4(a, b, c, d) CAT4(a, b, c, d)
#define STR_(x) #x
#define XSTR(x) STR_(x)

/* início do vetor com incremento negativo (o BLAS percorre a partir do fim) */
static inline long bl_st(long n, long inc) { return inc < 0 ? (1 - n) * inc : 0; }
static int bl_upc(const char *c) { int x = c ? *c : 0; return x >= 'a' && x <= 'z' ? x - 32 : x; }
/* trans Fortran: N = 0, T = 1, C = 2 (1 nos reais); -1 se inválido */
static int bl_ftr(const char *c, int cplx) {
    int x = bl_upc(c);
    return x == 'N' ? 0 : x == 'T' ? 1 : x == 'C' ? (cplx ? 2 : 1) : -1;
}
static int bl_up(const char *c) { int x = bl_upc(c); return x == 'U' ? 1 : x == 'L' ? 0 : -1; }
static int bl_diag(const char *c) { int x = bl_upc(c); return x == 'U' ? 1 : x == 'N' ? 0 : -1; }
static int bl_side(const char *c) { int x = bl_upc(c); return x == 'L' ? 1 : x == 'R' ? 0 : -1; }
/* enums do cblas: CblasNoTrans 111, CblasTrans 112, CblasConjTrans 113, AtlasConj 114 (conjuga sem transpor) */
static int bl_ctr(int t) { return t == 111 ? 0 : t == 112 ? 1 : t == 113 ? 2 : t == 114 ? 3 : -1; }
static int bl_cup(int u) { return u == 121 ? 1 : u == 122 ? 0 : -1; }
static int bl_cdiag(int d) { return d == 132 ? 1 : d == 131 ? 0 : -1; }
static int bl_cside(int s) { return s == 141 ? 1 : s == 142 ? 0 : -1; }
/* op(A)^T como modo (ordem de linha): A -> A^T, A^T -> A, A^H -> conj(A), conj(A) -> A^H */
static const int bl_mdt[4] = {1, 0, 3, 2};

/* ---------------------------------------------------------------- erros */
typedef void (*bl_errproc_t)(const char *func, const char *param, const void *pos, const void *val);
static bl_errproc_t bl_errproc;
static int bl_errproc64;   /* instalado pela variante ILP64: posição e valor em long */
static void bl_chama_proc(const char *rout, long pos) {
    if (bl_errproc64) { long p = pos, v = 0; bl_errproc(rout, "", &p, &v); }
    else { int p = (int)pos, v = 0; bl_errproc(rout, "", &p, &v); }
}

static void bl_puts(const char *s) { size_t n = 0; while (s[n]) n++; write(2, s, n); }
/* erro de parâmetro do BLAS: o tratador instalado por SetBLASParamErrorProc ou, como no macOS, a mensagem e exit() */
static void bl_xerbla(const char *rout, int pos) {
    if (bl_errproc) { bl_chama_proc(rout, pos); return; }
    char b[160];
    snprintf(b, sizeof b, "BLAS error: Parameter number %d passed to %s had an invalid value\n", pos, rout);
    bl_puts(b);
    exit(1);
}
#define BCHK(c, nome, pos) do { if (c) { bl_xerbla(nome, pos); return; } } while (0)
#define CCHK(c, nome, pos) BCHK(c, nome, pos)

void mcb_SetBLASParamErrorProc_32(bl_errproc_t p) { bl_errproc = p; bl_errproc64 = 0; }
void mcb_SetBLASParamErrorProc_64(bl_errproc_t p) { bl_errproc = p; bl_errproc64 = 1; }
/* xerbla_ do LAPACK: imprime o aviso da referência e volta (o info negativo chega a quem chamou) */
static void bl_xerbla_msg(const char *nome, size_t len, long info) {
    char n[40], b[200];
    size_t k = 0;
    while (k < len && k < sizeof n - 1 && nome && nome[k] && nome[k] != ' ') { n[k] = nome[k]; k++; }
    n[k] = 0;
    snprintf(b, sizeof b, " ** On entry to %s parameter number %ld had an illegal value\n", n, info);
    bl_puts(b);
}
void mbl_xerbla_32(const char *nome, const int *info) { bl_xerbla_msg(nome, 32, *info); }
void mbl_xerbla_64(const char *nome, const long *info) { bl_xerbla_msg(nome, 32, *info); }
void mbl_xerbla_array_32(const char *nome, const int *len, const int *info) { bl_xerbla_msg(nome, *len > 0 ? (size_t)*len : 0, *info); }
void mbl_xerbla_array_64(const char *nome, const long *len, const long *info) { bl_xerbla_msg(nome, *len > 0 ? (size_t)*len : 0, *info); }
/* lsame: compara duas letras sem caixa */
int mbl_lsame_32(const char *a, const char *b) { return bl_upc(a) == bl_upc(b); }
long mbl_lsame_64(const char *a, const char *b) { return bl_upc(a) == bl_upc(b); }
/* cblas_xerbla(p, rotina, formato, ...): mensagem do formato (ou a padrão) e o tratamento acima */
static void bl_cxerbla(long p, const char *rout, const char *form, __builtin_va_list ap) {
    if (bl_errproc) { bl_chama_proc(rout, p); return; }
    char b[256];
    if (form && *form) vsnprintf(b, sizeof b, form, ap);
    else snprintf(b, sizeof b, "Parameter %ld to routine %s was incorrect\n", p, rout);
    bl_puts(b);
    exit(1);
}
void mcb_cblas_xerbla_32(int p, const char *rout, const char *form, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, form); bl_cxerbla(p, rout, form, ap); __builtin_va_end(ap);
}
void mcb_cblas_xerbla_64(long p, const char *rout, const char *form, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, form); bl_cxerbla(p, rout, form, ap); __builtin_va_end(ap);
}
/* cblas_errprn (ATLAS): imprime o formato e devolve min(ierr, info) */
int mcb_cblas_errprn_32(int ierr, int info, const char *form, ...) {
    char b[256]; __builtin_va_list ap; __builtin_va_start(ap, form);
    vsnprintf(b, sizeof b, form ? form : "", ap); __builtin_va_end(ap);
    bl_puts(b);
    return ierr < info ? ierr : info;
}
long mcb_cblas_errprn_64(long ierr, long info, const char *form, ...) {
    char b[256]; __builtin_va_list ap; __builtin_va_start(ap, form);
    vsnprintf(b, sizeof b, form ? form : "", ap); __builtin_va_end(ap);
    bl_puts(b);
    return ierr < info ? ierr : info;
}

/* BLASSetThreading/BLASGetThreading (macOS 15): o BLAS do mOS roda sempre numa thread, então as duas opções
 * (0 = multi, 1 = single) são aceitas e só ficam guardadas por thread, como no Accelerate; outra devolve -1 */
static __thread unsigned bl_threading;
int mcb_BLASSetThreading_32(unsigned t) { if (t > 1) return -1; bl_threading = t; return 0; }
unsigned mcb_BLASGetThreading_32(void) { return bl_threading; }

/* |re| + |im| (dcabs1_, scabs1_) */
double mbl_dcabs1_32(const double *z) { return fabs(z[0]) + fabs(z[1]); }
float mbl_scabs1_32(const float *z) { return fabsf(z[0]) + fabsf(z[1]); }
double mbl_scabs1_32o(const float *z) { return fabsf(z[0]) + fabsf(z[1]); }

/* ---------------------------------------------------------------- tipos */
#define P s
#define T float
#define R float
#define CPLX 0
#define RFLT 1
#define FABS fabsf
#define SQRT sqrtf
#define HYPOT hypotf
#define NRM2N snrm2
#define ASUMN sasum
#define IAMAXN isamax
#include "accelerate_blasref_t.h"
#define I int
#define SUF _32
#define IS32 1
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#define I long
#define SUF _64
#define IS32 0
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#undef P
#undef T
#undef R
#undef CPLX
#undef RFLT
#undef FABS
#undef SQRT
#undef HYPOT
#undef NRM2N
#undef ASUMN
#undef IAMAXN

#define P d
#define T double
#define R double
#define CPLX 0
#define RFLT 0
#define FABS fabs
#define SQRT sqrt
#define HYPOT hypot
#define NRM2N dnrm2
#define ASUMN dasum
#define IAMAXN idamax
#include "accelerate_blasref_t.h"
#define I int
#define SUF _32
#define IS32 1
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#define I long
#define SUF _64
#define IS32 0
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#undef P
#undef T
#undef R
#undef CPLX
#undef RFLT
#undef FABS
#undef SQRT
#undef HYPOT
#undef NRM2N
#undef ASUMN
#undef IAMAXN

#define P c
#define T _Complex float
#define R float
#define CPLX 1
#define RFLT 1
#define FABS fabsf
#define SQRT sqrtf
#define HYPOT hypotf
#define NRM2N scnrm2
#define ASUMN scasum
#define IAMAXN icamax
#define RSCALN csscal
#define ROTRN csrot
#define IMAX1N icmax1
#define SUM1N scsum1
#include "accelerate_blasref_t.h"
#define I int
#define SUF _32
#define IS32 1
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#define I long
#define SUF _64
#define IS32 0
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#undef P
#undef T
#undef R
#undef CPLX
#undef RFLT
#undef FABS
#undef SQRT
#undef HYPOT
#undef NRM2N
#undef ASUMN
#undef IAMAXN
#undef RSCALN
#undef ROTRN
#undef IMAX1N
#undef SUM1N

#define P z
#define T _Complex double
#define R double
#define CPLX 1
#define RFLT 0
#define FABS fabs
#define SQRT sqrt
#define HYPOT hypot
#define NRM2N dznrm2
#define ASUMN dzasum
#define IAMAXN izamax
#define RSCALN zdscal
#define ROTRN zdrot
#define IMAX1N izmax1
#define SUM1N dzsum1
#include "accelerate_blasref_t.h"
#define I int
#define SUF _32
#define IS32 1
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#define I long
#define SUF _64
#define IS32 0
#include "accelerate_blasref_e.h"
#undef I
#undef SUF
#undef IS32
#undef P
#undef T
#undef R
#undef CPLX
#undef RFLT
#undef FABS
#undef SQRT
#undef HYPOT
#undef NRM2N
#undef ASUMN
#undef IAMAXN
#undef RSCALN
#undef ROTRN
#undef IMAX1N
#undef SUM1N

/* ---------------------------------------------------------------- nomes da Apple */
/* No ELF um alias da função interna; no Mach-O arm64 (que não aceita alias) um salto com o mesmo nome. */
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
#ifndef MLA_SEM_NOMES
# include "accelerate_blasref_nomes.h"
#endif
