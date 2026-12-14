/*
 * mOS libSystem — Tcl 8.5, parte de expr/bignum/dict/regexp/format (onda 12): declarações internas comuns aos
 * arquivos tcl_onda12_expr*.c. Nomes não estáticos com prefixo mos_tcl12x_.
 */
#ifndef MOS_TCL_ONDA12_EXPR_H
#define MOS_TCL_ONDA12_EXPR_H
#include "tcl_onda12.h"

/* número do expr: inteiro de máquina, inteiro grande ou double */
enum { MOS_N_INT = 1, MOS_N_BIG = 2, MOS_N_DBL = 3 };
typedef struct {
    int k;
    long i;
    double d;
    mp_int b;               /* só com k == MOS_N_BIG; quem recebe limpa com mos_tcl12x_num_livra */
} mos_tcl12x_num;

/* lê um número do texto do Tcl 8.5 (decimal, 0x, 0o, 0b, zero à esquerda octal, double, Inf/NaN), com espaços
 * em volta; devolve 1 se o texto inteiro é um número */
int mos_tcl12x_le_num(const char *s, int len, mos_tcl12x_num *n);
/* número de um Tcl_Obj (atalhos pelos tipos int, double e bignum) */
int mos_tcl12x_obj_num(Tcl_Obj *o, mos_tcl12x_num *n);
/* Tcl_Obj novo com o número (o bignum é consumido e normalizado para int quando cabe) */
Tcl_Obj *mos_tcl12x_num_obj(mos_tcl12x_num *n);
void mos_tcl12x_num_livra(mos_tcl12x_num *n);
/* o tipo "bignum" registrado */
Tcl_ObjType *mos_tcl12x_tipo_bignum(void);
/* índices "end", "end-N", "N", "N+M", "N-M" */
int mos_tcl12x_indice(Tcl_Interp *interp, Tcl_Obj *o, int fim, int *idx);
/* booleano de texto/obj sem mexer no resultado do interp (1 ok) */
int mos_tcl12x_booleano(Tcl_Obj *o, int *v);
/* mensagem no resultado do interp (interp pode ser NULL) */
void mos_tcl12x_erro(Tcl_Interp *interp, const char *fmt, ...);
/* opção por prefixo único, com a mensagem do Tcl ("bad option ..." ou, com oque NULL, a do subcomando) */
int mos_tcl12x_opcao(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *oque, int *idx);
/* comparação "dictionary" do lsort (números dentro do texto pelo valor) */
int mos_tcl12x_cmp_dicionario(const char *a, const char *b);
/* dict: uma chave de cada vez, para os comandos de lista e o "lsort -stride" */
Tcl_ObjType *mos_tcl12x_tipo_dict(void);
/* estado por interpretador (vaga MOS_TCL12_VAGA_EXPR): o rand e o cache do Tcl_RegExpCompile */
#define MOS_RE_CACHE 16
typedef struct {
    int rand_iniciado;
    long semente;
    char *re_pat[MOS_RE_CACHE];
    void *re_re[MOS_RE_CACHE];
} mos_tcl12x_estado;
mos_tcl12x_estado *mos_tcl12x_estado_de(Tcl_Interp *interp);
void mos_tcl12x_re_solta(void *re);

/* registro dos comandos de cada arquivo */
void mos_tcl12x_cmds_string(Tcl_Interp *interp);
void mos_tcl12x_cmds_lista(Tcl_Interp *interp);
void mos_tcl12x_cmds_dict(Tcl_Interp *interp);
void mos_tcl12x_cmds_re(Tcl_Interp *interp);
void mos_tcl12x_cmds_fmt(Tcl_Interp *interp);
void mos_tcl12x_cmds_bin(Tcl_Interp *interp);

/* libm do libSystem */
double sin(double), cos(double), tan(double), asin(double), acos(double), atan(double), atan2(double, double);
double sinh(double), cosh(double), tanh(double), exp(double), log(double), log10(double), pow(double, double);
double sqrt(double), fmod(double, double), hypot(double, double), floor(double), ceil(double), fabs(double);
double ldexp(double, int), frexp(double, int *), modf(double, double *), trunc(double);
#endif
