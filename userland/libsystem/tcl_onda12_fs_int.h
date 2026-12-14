/*
 * mOS libSystem — Tcl 8.5, parte de sistema de arquivos, pacotes e interpretadores (onda 12): o que os arquivos
 * tcl_onda12_fs*.c dividem entre si (nomes mos_tcl12f_*). Código original do mOS.
 */
#ifndef MOS_TCL_ONDA12_FS_INT_H
#define MOS_TCL_ONDA12_FS_INT_H
#include "tcl_onda12.h"
#include <string.h>
char *strcat(char *d, const char *s);     /* o kshim/string.h não declara; o libSystem exporta */

#ifndef R_OK                 /* access(2) do Darwin */
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#endif

#define MOS_ERRNO (*__error())

/* índice num vetor de nomes com prefixo único, com a mensagem do Tcl: bad option "x": must be a, b, or c */
int mos_tcl12f_indice(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *msg, int exato, int *idx);
/* "wrong # args: should be \"...\"" quando o F1 não está à mão para a forma curta */
void mos_tcl12f_erro(Tcl_Interp *interp, const char *fmt, ...);
/* resultado de erro com a mensagem do errno: prefixo + ": " + posix */
int mos_tcl12f_erro_posix(Tcl_Interp *interp, const char *fmt, ...);
/* modo de abertura do Tcl ("r+", "WRONLY CREAT"...) para flags O_*; *busca = 1 se é para ir ao fim; *bin = 'b' */
int mos_tcl12f_modo(Tcl_Interp *interp, const char *modo, int *busca, int *bin);
/* "info script": o arquivo que o source está lendo neste interp (NULL fora dele); o F1 pode usar no info script */
Tcl_Obj *mos_tcl12f_script(Tcl_Interp *interp);
void mos_tcl12f_script_def(Tcl_Interp *interp, Tcl_Obj *caminho);
/* TclUpdateReturnInfo pela API pública: um "return" no nível de um source/proc vira o código pedido */
int mos_tcl12f_atualiza_retorno(Tcl_Interp *interp);
/* comandos de cada arquivo */
void mos_tcl12f_cmds_arquivo(Tcl_Interp *interp);     /* file glob cd pwd source clock (tcl_onda12_fs_cmds.c) */
void mos_tcl12f_cmds_pacote(Tcl_Interp *interp);      /* package load ::tcl::pkgconfig (tcl_onda12_fs_pkg.c) */
void mos_tcl12f_cmds_interp(Tcl_Interp *interp);      /* interp (tcl_onda12_fs_interp.c) */
/* tempo em microssegundos (gettimeofday) */
long long mos_tcl12f_agora_us(void);
#endif
