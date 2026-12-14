/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), canais (onda 12): estruturas internas compartilhadas pelos
 * arquivos tcl_onda12_es*.c. Código original do mOS (MIT).
 */
#ifndef MOS_TCL12_ES_INT_H
#define MOS_TCL12_ES_INT_H
#include "tcl_onda12.h"

#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif
#ifndef SOMAXCONN
#define SOMAXCONN 128
#endif
#define MOS_E (*__error())

enum { TR_AUTO, TR_LF, TR_CR, TR_CRLF };            /* tradução de fim de linha */
enum { BUF_FULL, BUF_LINE, BUF_NONE };

typedef struct Estado Estado;

typedef struct Camada {                               /* uma camada da pilha: o Tcl_Channel que o C vê */
    Tcl_ChannelType *tipo;
    ClientData dados;
    int mask;
    Estado *st;
    struct Camada *abaixo, *acima;
    char *volta; int nvolta;                          /* bytes devolvidos a esta camada (Tcl_ChannelBuffered) */
} Camada;

typedef struct Handler { int mask; Tcl_ChannelProc *proc; ClientData cd; struct Handler *prox; } Handler;
typedef struct Fecha { Tcl_CloseProc *proc; ClientData cd; struct Fecha *prox; } Fecha;

struct Estado {
    char *nome;
    Camada *topo, *base;
    int mask;
    int refs;
    Tcl_Interp **interps; int ninterps;               /* intérpretes onde está registrado */
    int bloqueante;
    int buffering, bufsize;
    int trEnt, trSai;
    int eofEnt, eofSai;                               /* 0 = sem caractere de fim */
    int binario;
    Tcl_Encoding enc;
    Tcl_EncodingState estEnt, estSai;
    int iniEnt, iniSai;                               /* próxima conversão leva TCL_ENCODING_START */
    /* entrada: bytes crus ainda não convertidos */
    char *cru; int cruIni, cruFim, cruCap;
    /* entrada já convertida (UTF do Tcl, traduzida) e os bytes crus que a produziram */
    char *dec; int decLen, decPos, decCap;
    char *orig; int origLen, origCap;
    Tcl_EncodingState origEst; int origCr, origPend, origIni;
    int crVisto, crPend;                              /* auto: pular o \n seguinte; crlf: \r retido */
    int eof, eofChar, bloqueado, precisaMais, fimCru;
    /* saída */
    char *sai; int saiLen, saiCap;
    int bgFlush;
    int erroAdiado;                                   /* errno de um flush em segundo plano */
    Handler *handlers, *iterProx;
    Fecha *fechas;
    int interesse;
    Tcl_TimerToken timer;
    Tcl_Obj *msgCanal;
    Tcl_ThreadId thr;
    int fechando, fechado;
    int copiando;                                     /* fcopy em andamento */
    struct Estado *prox;
};

/* tcl_onda12_es_canal.c */
Estado *mos_tcl12e_estado(Tcl_Channel c);
int mos_tcl12e_le_bytes(Tcl_Channel c, char *buf, int n);
void mos_tcl12e_flush_todos(void);
int mos_tcl12e_preso(Tcl_Channel c);
Tcl_Obj *mos_tcl12e_lista_opcoes(Tcl_Channel c);
void mos_tcl12e_inicia_interp(Tcl_Interp *interp);
void mos_tcl12e_ds_elem(Tcl_DString *ds, const char *v);

/* tcl_onda12_es_drv.c */
int mos_tcl12e_e_pipe(Tcl_Channel c);
void mos_tcl12e_pids(Tcl_Channel c, Tcl_Obj *lista, int desliga);
int mos_tcl12e_pipeline(Tcl_Interp *interp, int argc, const char **argv, int *npid, Tcl_Pid **pids,
                        int *fdEnt, int *fdSai, int *fdErr);
int mos_tcl12e_limpa_filhos(Tcl_Interp *interp, int npid, Tcl_Pid *pids, int fdErr);
void mos_tcl12e_erro_posix(Tcl_Interp *interp, const char *fmt, const char *arg);
Tcl_Channel mos_tcl12e_cria_std(int tipo);
const char *mos_tcl12e_tmpdir(void);

/* tcl_onda12_es_cod.c / tcl_onda12_es_evento.c */
int mos_tcl12e_nulo(Tcl_Encoding enc);
void mos_tcl12e_agora(Tcl_Time *t);
int mos_tcl12e_ha_ociosos(void);

#endif
