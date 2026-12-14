/*
 * mOS libSystem — estruturas internas do interpretador Tcl 8.5 (tcl_onda12_interp*.c). Código original do mOS.
 *   Interp     começa com os campos públicos de Tcl_Interp e o stubTable (a libtclstub lê o 4º campo);
 *   Namespace  começa com os campos públicos de Tcl_Namespace;
 *   CallFrame  cabe no Tcl_CallFrame público (104 bytes), que o chamador de Tcl_PushCallFrame aloca;
 *   Command, Var, Proc e os traces só existem aqui.
 * Nomes não estáticos entre os arquivos: mos_tcl12i_*.
 */
#ifndef MOS_TCL_ONDA12_INT_H
#define MOS_TCL_ONDA12_INT_H
#include "tcl_onda12.h"

typedef struct Interp Interp;
typedef struct Namespace Namespace;
typedef struct Command Command;
typedef struct Var Var;
typedef struct CallFrame CallFrame;
typedef struct Proc Proc;
typedef struct Ensemble Ensemble;

/* ---- flags do Interp */
#define I_APAGADO        0x0001      /* Tcl_DeleteInterp já chamado */
#define I_ERR_REGISTRADO 0x0004      /* o comando atual já deixou a sua linha no errorInfo */
#define I_PERMITE_EXC    0x0010      /* Tcl_AllowExceptions: a próxima avaliação de topo pode devolver break/continue */
#define I_INVOCA_OCULTO  0x0040

typedef struct DelCb { Tcl_InterpDeleteProc *proc; ClientData cd; struct DelCb *prox; } DelCb;
typedef struct Assoc { Tcl_InterpDeleteProc *proc; ClientData cd; } Assoc;
typedef struct Resolver {
    char *nome;
    Tcl_ResolveCmdProc *cmdProc;
    Tcl_ResolveVarProc *varProc;
    Tcl_ResolveCompiledVarProc *compProc;
    struct Resolver *prox;
} Resolver;
typedef struct ExecTrace {           /* Tcl_CreateTrace / Tcl_CreateObjTrace */
    int nivel, flags;
    Tcl_CmdObjTraceProc *proc;
    ClientData cd;
    Tcl_CmdObjTraceDeleteProc *delProc;
    Tcl_CmdTraceProc *procStr;       /* Tcl_CreateTrace guarda a rotina de strings aqui */
    ClientData cdStr;
    int apagado;
    struct ExecTrace *prox;
} ExecTrace;
typedef struct VarTraceAtivo {       /* iteração em curso sobre os traces de uma variável */
    Var *var;
    struct VarTrace *prox;
    struct VarTraceAtivo *ant;
} VarTraceAtivo;

struct CallFrame {
    Namespace *nsPtr;                /* = Tcl_CallFrame.nsPtr */
    int isProc;
    int objc;
    Tcl_Obj *const *objv;
    CallFrame *callerPtr;            /* quem chamou (pilha de chamadas) */
    CallFrame *callerVarPtr;         /* quadro de variáveis de quem chamou */
    int level;
    int flags;
    Proc *procPtr;
    Tcl_HashTable *locais;           /* variáveis locais (só em quadro de proc) */
    Tcl_Obj *lambda;                 /* apply: a expressão lambda */
    Interp *iPtr;
};
_Static_assert(sizeof(CallFrame) <= sizeof(Tcl_CallFrame), "CallFrame não cabe em Tcl_CallFrame");

struct Interp {
    char *result;                    /* ---- campos públicos de Tcl_Interp */
    Tcl_FreeProc *freeProc;
    int errorLine;
    TclStubs *stubTable;             /* ---- o que a libtclstub lê */
    Tcl_Obj *objResult;
    char *appendResult;              /* Tcl_AppendResult no resultado de string */
    int appendAvl, appendUsed;
    char resultSpace[TCL_RESULT_SIZE + 1];
    int flags;
    Namespace *globalNs;
    CallFrame rootFrame;             /* quadro global (nível 0) */
    CallFrame *framePtr, *varFramePtr;
    int numLevels, maxNesting;
    long cmdCount;
    Tcl_Obj *errorInfo, *errorCode;
    int returnLevel, returnCode;
    Tcl_Obj *returnOpts;             /* opções extras do return (lista chave valor) */
    Tcl_HashTable assoc;
    Tcl_HashTable ocultos;
    DelCb *delCbs;
    ExecTrace *execTraces;
    int execTraceAtivo;
    Resolver *resolvers;
    VarTraceAtivo *varTracesAtivos;
    Tcl_Obj *scriptFile;
    struct { Tcl_Obj *const *orig; Tcl_Obj *const *novo; int removidos, inseridos; } ens;   /* reescrita de ensemble p/ WrongNumArgs */
    int emUso, liberaPendente;       /* avaliações em curso; Tcl_DeleteInterp adia a liberação até zerar */
    struct PassoAtivo *passos;       /* comandos com trace enterstep/leavestep em execução */
    void *vagas[MOS_TCL12_NVAGAS];
    int nUnknown;                    /* chamadas aninhadas do handler unknown */
    long linkEpoch;
};

#define NS_MORRENDO 1
#define NS_MORTO    2
struct Namespace {
    char *name, *fullName;           /* ---- campos públicos de Tcl_Namespace */
    ClientData clientData;
    Tcl_NamespaceDeleteProc *deleteProc;
    Namespace *parentPtr;
    Tcl_HashTable filhos, cmds, vars;
    Interp *iPtr;
    int flags, refCount;
    char **export; int nExport, capExport;
    Namespace **path; int nPath;
    Tcl_Obj *unknown;
    Tcl_ResolveCmdProc *cmdResProc;
    Tcl_ResolveVarProc *varResProc;
    Tcl_ResolveCompiledVarProc *compResProc;
    Ensemble *ensembles;
    long id;
};
/* flags internos de mos_tcl12i_ns_qual */
#define NSQ_CRIA   0x40000000      /* cria os namespaces que faltarem */
#define NSQ_SO_NS  0x20000000      /* o nome inteiro é de namespace (sem cauda) */

typedef struct CmdTrace {            /* Tcl_TraceCommand (rename/delete) */
    int flags;
    Tcl_CommandTraceProc *proc;
    ClientData cd;
    struct CmdTrace *prox;
} CmdTrace;
typedef struct ExecCmdTrace {        /* trace add execution */
    int flags;                       /* 1 enter, 2 leave, 4 enterstep, 8 leavestep */
    Tcl_Obj *script;
    int ativo;
    struct ExecCmdTrace *prox;
} ExecCmdTrace;
typedef struct PassoAtivo { Command *cmd; int nivel; struct PassoAtivo *prox; } PassoAtivo;
typedef struct ImportRef { Command *importado; struct ImportRef *prox; } ImportRef;

#define CMD_APAGADO 1
#define CMD_OCULTO  2
#define CMD_APAGANDO 4
struct Command {
    Tcl_HashEntry *hPtr;
    Namespace *nsPtr;
    int refCount, flags;
    Tcl_ObjCmdProc *objProc;
    ClientData objClientData;
    Tcl_CmdProc *proc;
    ClientData clientData;
    Tcl_CmdDeleteProc *deleteProc;
    ClientData deleteData;
    ImportRef *importRefs;           /* comandos importados que apontam para este */
    Command *real;                   /* se este é um import: o comando de origem */
    CmdTrace *traces;
    ExecCmdTrace *execTraces;
    Ensemble *ens;
    Proc *procPtr;                   /* se é um proc Tcl */
};

#define VAR_ARRAY   0x01
#define VAR_LINK    0x02
#define VAR_NS      0x04             /* variável de namespace (na tabela do namespace) */
#define VAR_TRACE_ATIVO 0x08
#define VAR_ARG     0x10
#define VAR_MORTO   0x20             /* fora da tabela, espera refCount 0 */
#define VAR_SEARCH  0x40
struct Var {
    int flags;
    Tcl_Obj *value;
    Tcl_HashTable *arr;
    Var *link;
    struct VarTrace *traces;
    int refCount;
    Tcl_HashEntry *hPtr;
    Namespace *nsPtr;
    Var *arrayPtr;                   /* elemento: o array que o contém */
    struct ArrSearch *buscas;
};
typedef struct ArrSearch { int id; Tcl_HashSearch hs; Tcl_HashEntry *prox; struct ArrSearch *seg; } ArrSearch;
typedef struct VarTrace {
    Tcl_VarTraceProc *proc;
    ClientData cd;
    int flags;
    struct VarTrace *prox;
} VarTrace;
#define VAR_INDEFINIDA(v) (!(v)->value && !((v)->flags & (VAR_ARRAY | VAR_LINK)))

typedef struct ProcArg { Tcl_Obj *nome, *def; } ProcArg;
struct Proc {
    Interp *iPtr;
    int refCount;
    Command *cmdPtr;
    Tcl_Obj *body;
    int nArgs;
    ProcArg *args;
    int temArgs;                     /* o último parâmetro é "args" */
    Namespace *nsPtr;                /* apply: namespace da lambda */
};

struct Ensemble {
    Namespace *ns;
    Command *cmd;
    int flags;
    Tcl_Obj *subcmds, *mapa, *unknown;
    Ensemble *prox;
};

/* ---- entre os arquivos */
#define IP(i) ((Interp *)(i))
/* interp.c */
void mos_tcl12i_poe_errinfo(Interp *iPtr);
int mos_tcl12i_atualiza_return(Interp *iPtr);
void mos_tcl12i_msg(Tcl_Interp *interp, const char *fmt, ...);
int mos_tcl12i_indice(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *msg, int *idx);
int mos_tcl12i_codigo_inesperado(Interp *iPtr, int code);
int mos_tcl12i_return(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int *code);
int mos_tcl12i_fim_topo(Interp *iPtr, int code);
/* parse.c */
int mos_tcl12i_invoca(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], const char *cmd, int len, int flags);
int mos_tcl12i_eval_str(Tcl_Interp *interp, const char *s, int n, int flags);
void mos_tcl12i_solta_interp(Interp *iPtr);
/* ns.c */
Namespace *mos_tcl12i_ns_novo(Interp *iPtr, const char *nome, Namespace *pai);
int mos_tcl12i_ns_qual(Interp *iPtr, const char *qual, Namespace *ctx, int flags, Namespace **nsOut,
                       Namespace **altOut, const char **cauda);
Namespace *mos_tcl12i_ns_atual(Interp *iPtr);
void mos_tcl12i_ns_libera(Namespace *ns);
void mos_tcl12i_ns_apaga_tudo(Interp *iPtr);
void mos_tcl12i_cmd_libera(Command *c);
void mos_tcl12i_nome_completo(Command *c, Tcl_Obj *o);
int mos_tcl12i_renomeia(Tcl_Interp *interp, const char *velho, const char *novo);
int mos_tcl12i_ensemble_invoca(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
int mos_tcl12i_ns_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
int mos_tcl12i_exec_traces(Interp *iPtr, Command *c, int fase, int objc, Tcl_Obj *const objv[], int code);
Command *mos_tcl12i_acha_cmd(Interp *iPtr, const char *nome, Namespace *ctx, int flags);
/* var.c */
Var *mos_tcl12i_var_busca(Interp *iPtr, const char *p1, const char *p2, int flags, const char *msg, int cria1,
                          int cria2, Var **arrOut);
void mos_tcl12i_var_tabela_apaga(Interp *iPtr, Tcl_HashTable *t, int flags);
void mos_tcl12i_var_solta(Var *v);
Tcl_Obj *mos_tcl12i_var_le(Interp *iPtr, Var *v, Var *arr, const char *p1, const char *p2, int flags);
Tcl_Obj *mos_tcl12i_var_escreve(Interp *iPtr, Var *v, Var *arr, const char *p1, const char *p2, Tcl_Obj *val,
                                int flags);
int mos_tcl12i_var_traces(Interp *iPtr, Var *arr, Var *v, const char *p1, const char *p2, int flags, int erro,
                          const char *oper);
int mos_tcl12i_quadro(Tcl_Interp *interp, const char *nome, CallFrame **out);
int mos_tcl12i_proc_invoca(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
void mos_tcl12i_proc_solta(ClientData cd);
int mos_tcl12i_link(Interp *iPtr, Var *outra, Var *outraArr, const char *outroNome, const char *meuNome, int flags,
                    CallFrame *quadro, const char *ops);
void mos_tcl12i_var_nomes(Interp *iPtr, Tcl_HashTable *t, const char *pat, int soLocais, Tcl_Obj *lista,
                          Namespace *nsPref);
Proc *mos_tcl12i_proc_de_cmd(Command *c);
int mos_tcl12i_cria_proc(Tcl_Interp *interp, Tcl_Obj *nome, Tcl_Obj *args, Tcl_Obj *corpo, Proc **out);
int mos_tcl12i_proc_executa(Tcl_Interp *interp, Proc *p, Namespace *ns, Tcl_Obj *nomeObj, int objc,
                            Tcl_Obj *const objv[], int pula, Tcl_Obj *lambda);
void mos_tcl12i_env_cria(Interp *iPtr);
/* cmds.c */
void mos_tcl12i_cmds_registra(Tcl_Interp *interp);
void mos_tcl12i_trace_cmds_registra(Tcl_Interp *interp);
#endif
