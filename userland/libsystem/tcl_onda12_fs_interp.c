/*
 * mOS libSystem — Tcl.framework (Tcl 8.5 do macOS), onda 12: interpretadores escravos, aliases, interpretadores
 * seguros, limites de recursos e tratadores assíncronos. Código original do mOS (MIT), escrito a partir de tcl.h /
 * tclDecls.h do SDK e do comportamento documentado do comando interp do 8.5.
 *   - estado por interpretador na vaga MOS_TCL12_VAGA_INTERP: mestre, nome no mestre, tabela de escravos, aliases
 *     definidos nele, aliases que apontam para ele (para apagá-los quando ele morre), seguro, bgerror;
 *   - o comando interp e o comando de cada escravo no mestre;
 *   - limites (vaga MOS_TCL12_VAGA_LIMITE): o Tcl_LimitReady conta cada comando (o F1 chama uma vez por comando)
 *     e só pede o Tcl_LimitCheck quando há limite ativo e o passo da granularidade foi atingido;
 *   - Tcl_Async*: o Tcl_AsyncMark só escreve inteiros voláteis (seguro dentro de um tratador de sinal).
 */
#include "tcl_onda12_fs_int.h"

/* ================================================================ resultado entre interpretadores */
static int transfere(Tcl_Interp *de, int r, Tcl_Interp *para) {
    if (de == para) return r;
    if (r == TCL_OK) {
        Tcl_SetObjResult(para, Tcl_GetObjResult(de));
        Tcl_ResetResult(de);
        return TCL_OK;
    }
    Tcl_Obj *op = Tcl_GetReturnOptions(de, r);
    Tcl_Obj *res = Tcl_GetObjResult(de);
    Tcl_IncrRefCount(op);
    Tcl_IncrRefCount(res);
    Tcl_ResetResult(para);
    Tcl_SetObjResult(para, res);
    int c = Tcl_SetReturnOptions(para, op);
    Tcl_DecrRefCount(op);
    Tcl_DecrRefCount(res);
    Tcl_ResetResult(de);
    return c;
}

/* ================================================================ estado */
typedef struct EstadoInterp EstadoInterp;
typedef struct Alias {
    Tcl_Interp *escravo;
    EstadoInterp *es;           /* estado do escravo (NULL quando ele morreu) */
    char *nome;
    Tcl_Command token;
    Tcl_Interp *alvo;
    EstadoInterp *ea;           /* estado do alvo (NULL quando ele morreu) */
    Tcl_Obj *prefixo;           /* targetCmd arg... */
    const char **argv;          /* cache do Tcl_GetAlias */
    struct Alias *prox_alvo, *ant_alvo;
} Alias;
typedef struct Ligacao { Tcl_Interp *s; int refs; } Ligacao;
struct EstadoInterp {
    Tcl_Interp *eu;
    Tcl_Interp *mestre;
    char *nome;
    Tcl_Command cmd_no_mestre;
    Ligacao *lig;
    Tcl_HashTable escravos;     /* nome -> Tcl_Interp * */
    Tcl_HashTable aliases;      /* nome -> Alias * */
    Alias *alvos;
    int seguro;
    Tcl_Obj *bgerror;
};

static void solta_ligacao(Ligacao *l) { if (--l->refs <= 0) free(l); }
static EstadoInterp *estado_interp(Tcl_Interp *interp);

static void livra_estado_interp(ClientData cd, Tcl_Interp *interp) {
    EstadoInterp *e = (EstadoInterp *)cd;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    if (v && *v == e) *v = 0;
    /* escravos morrem junto */
    Tcl_HashSearch b;
    int n = 0;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->escravos, &b); h; h = Tcl_NextHashEntry(&b)) n++;
    Tcl_Interp **lista = n ? malloc(sizeof *lista * (size_t)n) : 0;
    n = 0;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->escravos, &b); h; h = Tcl_NextHashEntry(&b))
        lista[n++] = (Tcl_Interp *)Tcl_GetHashValue(h);
    Tcl_DeleteHashTable(&e->escravos);
    Tcl_InitHashTable(&e->escravos, TCL_STRING_KEYS);
    for (int i = 0; i < n; i++) {
        void **vs = mos_tcl12_vaga(lista[i], MOS_TCL12_VAGA_INTERP);
        EstadoInterp *es = vs ? (EstadoInterp *)*vs : 0;
        if (es) { es->mestre = 0; es->cmd_no_mestre = 0; }
        if (!Tcl_InterpDeleted(lista[i])) Tcl_DeleteInterp(lista[i]);
    }
    free(lista);
    /* aliases que apontam para mim: apaga os comandos nos escravos */
    while (e->alvos) {
        Alias *a = e->alvos;
        e->alvos = a->prox_alvo;
        if (e->alvos) e->alvos->ant_alvo = 0;
        a->ea = 0;
        a->prox_alvo = a->ant_alvo = 0;
        if (a->escravo != interp && a->es && !Tcl_InterpDeleted(a->escravo))
            Tcl_DeleteCommandFromToken(a->escravo, a->token);
    }
    /* aliases definidos em mim: os comandos somem com o interp; aqui só desligo */
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->aliases, &b); h; h = Tcl_NextHashEntry(&b)) {
        Alias *a = (Alias *)Tcl_GetHashValue(h);
        a->es = 0;
    }
    Tcl_DeleteHashTable(&e->aliases);
    /* saio do mestre */
    if (e->mestre) {
        void **vm = mos_tcl12_vaga(e->mestre, MOS_TCL12_VAGA_INTERP);
        EstadoInterp *em = vm ? (EstadoInterp *)*vm : 0;
        if (em && e->nome) {
            Tcl_HashEntry *h = Tcl_FindHashEntry(&em->escravos, e->nome);
            if (h && Tcl_GetHashValue(h) == interp) Tcl_DeleteHashEntry(h);
        }
        if (e->cmd_no_mestre && !Tcl_InterpDeleted(e->mestre)) {
            Tcl_Command c = e->cmd_no_mestre;
            e->cmd_no_mestre = 0;
            if (e->lig) e->lig->s = 0;
            Tcl_DeleteCommandFromToken(e->mestre, c);
        }
    }
    if (e->lig) { e->lig->s = 0; solta_ligacao(e->lig); }
    if (e->bgerror) Tcl_DecrRefCount(e->bgerror);
    free(e->nome);
    free(e);
}
static EstadoInterp *estado_interp(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    if (!v) return 0;
    if (!*v) {
        EstadoInterp *e = calloc(1, sizeof *e);
        e->eu = interp;
        Tcl_InitHashTable(&e->escravos, TCL_STRING_KEYS);
        Tcl_InitHashTable(&e->aliases, TCL_STRING_KEYS);
        *v = e;
        Tcl_CallWhenDeleted(interp, livra_estado_interp, e);
    }
    return (EstadoInterp *)*v;
}

/* ================================================================ caminhos */
Tcl_Interp *Tcl_GetSlave(Tcl_Interp *interp, const char *caminho) {
    int n;
    const char **v;
    if (Tcl_SplitList(interp, caminho, &n, &v) != TCL_OK) return 0;
    Tcl_Interp *cur = interp;
    for (int i = 0; i < n; i++) {
        EstadoInterp *e = estado_interp(cur);
        Tcl_HashEntry *h = e ? Tcl_FindHashEntry(&e->escravos, v[i]) : 0;
        if (!h) {
            mos_tcl12f_erro(interp, "could not find interpreter \"%s\"", caminho);
            Tcl_Free((char *)v);
            return 0;
        }
        cur = (Tcl_Interp *)Tcl_GetHashValue(h);
    }
    Tcl_Free((char *)v);
    return cur;
}
static Tcl_Interp *escravo_de_obj(Tcl_Interp *interp, Tcl_Obj *o) { return Tcl_GetSlave(interp, Tcl_GetString(o)); }
Tcl_Interp *Tcl_GetMaster(Tcl_Interp *interp) {
    if (!interp) return 0;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
    return e ? e->mestre : 0;
}
int Tcl_GetInterpPath(Tcl_Interp *pergunta, Tcl_Interp *escravo) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_Interp *cur = escravo;
    while (cur && cur != pergunta) {
        void **v = mos_tcl12_vaga(cur, MOS_TCL12_VAGA_INTERP);
        EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
        if (!e || !e->mestre) { Tcl_IncrRefCount(l); Tcl_DecrRefCount(l); return TCL_ERROR; }
        Tcl_Obj *nm = Tcl_NewStringObj(e->nome, -1);
        Tcl_ListObjReplace(0, l, 0, 0, 1, &nm);
        cur = e->mestre;
    }
    if (cur != pergunta) { Tcl_IncrRefCount(l); Tcl_DecrRefCount(l); return TCL_ERROR; }
    Tcl_SetObjResult(pergunta, l);
    return TCL_OK;
}

/* ================================================================ seguro */
static const char *const g_inseguros[] = {"cd", "encoding", "exec", "exit", "fconfigure", "file", "glob", "load",
                                          "open", "pwd", "socket", "source", "unload", 0};
int Tcl_IsSafe(Tcl_Interp *interp) {
    if (!interp) return 0;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
    return e ? e->seguro : 0;
}
int Tcl_MakeSafe(Tcl_Interp *interp) {
    EstadoInterp *e = estado_interp(interp);
    if (!e) return TCL_ERROR;
    Tcl_Obj *salvo = Tcl_GetObjResult(interp);
    Tcl_IncrRefCount(salvo);
    for (int i = 0; g_inseguros[i]; i++) {
        Tcl_CmdInfo ci;
        if (Tcl_GetCommandInfo(interp, g_inseguros[i], &ci)) Tcl_HideCommand(interp, g_inseguros[i], g_inseguros[i]);
    }
    /* o que diz onde e como o processo roda não vai para o interp seguro */
    Tcl_UnsetVar2(interp, "env", 0, TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tcl_platform", "os", TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tcl_platform", "osVersion", TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tcl_platform", "machine", TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tcl_platform", "user", TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tclDefaultLibrary", 0, TCL_GLOBAL_ONLY);
    Tcl_UnsetVar2(interp, "tcl_pkgPath", 0, TCL_GLOBAL_ONLY);
    static const int padrao[] = {TCL_STDIN, TCL_STDOUT, TCL_STDERR};
    for (int i = 0; i < 3; i++) {
        Tcl_Channel c = Tcl_GetStdChannel(padrao[i]);
        if (c && Tcl_GetChannel(interp, Tcl_GetChannelName(c), 0) == c) Tcl_UnregisterChannel(interp, c);
    }
    e->seguro = 1;
    Tcl_SetObjResult(interp, salvo);
    Tcl_DecrRefCount(salvo);
    return TCL_OK;
}

/* ================================================================ aliases */
static int cmd_alias(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Alias *a = (Alias *)cd;
    if (!a->ea && a->alvo != a->escravo) {
        mos_tcl12f_erro(interp, "target interpreter for alias \"%s\" was deleted", a->nome);
        return TCL_ERROR;
    }
    int np;
    Tcl_Obj **pv;
    Tcl_ListObjGetElements(0, a->prefixo, &np, &pv);
    int n = np + objc - 1;
    Tcl_Obj *pequeno[16];
    Tcl_Obj **v = n <= 16 ? pequeno : malloc(sizeof *v * (size_t)n);
    for (int i = 0; i < np; i++) v[i] = pv[i];
    for (int i = 1; i < objc; i++) v[np + i - 1] = objv[i];
    for (int i = 0; i < n; i++) Tcl_IncrRefCount(v[i]);
    Tcl_Interp *alvo = a->alvo;
    Tcl_Preserve(alvo);
    if (alvo != interp) { Tcl_ResetResult(alvo); Tcl_AllowExceptions(alvo); }
    int r = Tcl_EvalObjv(alvo, n, v, TCL_EVAL_INVOKE);
    r = transfere(alvo, r, interp);
    Tcl_Release(alvo);
    for (int i = 0; i < n; i++) Tcl_DecrRefCount(v[i]);
    if (v != pequeno) free(v);
    return r;
}
static void desliga_do_alvo(Alias *a) {
    if (!a->ea) return;
    if (a->ant_alvo) a->ant_alvo->prox_alvo = a->prox_alvo;
    else a->ea->alvos = a->prox_alvo;
    if (a->prox_alvo) a->prox_alvo->ant_alvo = a->ant_alvo;
    a->ea = 0;
}
static void apaga_alias(ClientData cd) {
    Alias *a = (Alias *)cd;
    if (a->es) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(&a->es->aliases, a->nome);
        if (h && Tcl_GetHashValue(h) == a) Tcl_DeleteHashEntry(h);
    }
    desliga_do_alvo(a);
    Tcl_DecrRefCount(a->prefixo);
    free(a->argv);
    free(a->nome);
    free(a);
}
static Alias *acha_alias(Tcl_Interp *interp, const char *nome) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
    Tcl_HashEntry *h = e ? Tcl_FindHashEntry(&e->aliases, nome) : 0;
    return h ? (Alias *)Tcl_GetHashValue(h) : 0;
}
static const char *sem_raiz(const char *n) { while (n[0] == ':' && n[1] == ':') n += 2; return n; }
static int cria_laco(Tcl_Interp *escravo, const char *nome, Tcl_Interp *alvo, const char *alvo_cmd) {
    Tcl_Interp *ci = alvo;
    const char *cn = alvo_cmd;
    for (int passo = 0; passo < 10000; passo++) {
        if (ci == escravo && !strcmp(sem_raiz(cn), sem_raiz(nome))) return 1;
        Alias *a = acha_alias(ci, cn);
        if (!a) {
            char q[512];
            snprintf(q, sizeof q, "::%s", sem_raiz(cn));
            a = acha_alias(ci, q);
            if (!a) a = acha_alias(ci, sem_raiz(cn));
        }
        if (!a) return 0;
        int np;
        Tcl_Obj **pv;
        Tcl_ListObjGetElements(0, a->prefixo, &np, &pv);
        ci = a->alvo;
        cn = Tcl_GetString(pv[0]);
    }
    return 1;
}
int Tcl_CreateAliasObj(Tcl_Interp *escravo, const char *nome, Tcl_Interp *alvo, const char *alvo_cmd, int objc,
                       Tcl_Obj *const objv[]) {
    EstadoInterp *es = estado_interp(escravo), *ea = estado_interp(alvo);
    if (!es || !ea || !nome || !alvo_cmd) return TCL_ERROR;
    if (cria_laco(escravo, nome, alvo, alvo_cmd)) {
        mos_tcl12f_erro(escravo, "cannot define or rename alias \"%s\": would create a loop", nome);
        return TCL_ERROR;
    }
    Alias *a = calloc(1, sizeof *a);
    a->escravo = escravo;
    a->es = es;
    a->nome = strdup(nome);
    a->alvo = alvo;
    a->prefixo = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(a->prefixo);
    Tcl_ListObjAppendElement(0, a->prefixo, Tcl_NewStringObj(alvo_cmd, -1));
    for (int i = 0; i < objc; i++) Tcl_ListObjAppendElement(0, a->prefixo, objv[i]);
    a->token = Tcl_CreateObjCommand(escravo, nome, cmd_alias, a, apaga_alias);
    if (!a->token) {
        Tcl_DecrRefCount(a->prefixo);
        free(a->nome);
        free(a);
        return TCL_ERROR;
    }
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&es->aliases, nome, &novo);
    Tcl_SetHashValue(h, a);
    a->ea = ea;
    a->prox_alvo = ea->alvos;
    if (ea->alvos) ea->alvos->ant_alvo = a;
    ea->alvos = a;
    return TCL_OK;
}
int Tcl_CreateAlias(Tcl_Interp *escravo, const char *nome, Tcl_Interp *alvo, const char *alvo_cmd, int argc,
                    const char *const *argv) {
    Tcl_Obj **v = argc > 0 ? malloc(sizeof *v * (size_t)argc) : 0;
    for (int i = 0; i < argc; i++) { v[i] = Tcl_NewStringObj(argv[i], -1); Tcl_IncrRefCount(v[i]); }
    int r = Tcl_CreateAliasObj(escravo, nome, alvo, alvo_cmd, argc, v);
    for (int i = 0; i < argc; i++) Tcl_DecrRefCount(v[i]);
    free(v);
    return r;
}
int Tcl_GetAliasObj(Tcl_Interp *interp, const char *nome, Tcl_Interp **alvo, const char **alvo_cmd, int *objcp,
                    Tcl_Obj ***objvp) {
    Alias *a = acha_alias(interp, nome);
    if (!a) { mos_tcl12f_erro(interp, "alias \"%s\" not found", nome); return TCL_ERROR; }
    int np;
    Tcl_Obj **pv;
    Tcl_ListObjGetElements(0, a->prefixo, &np, &pv);
    if (alvo) *alvo = a->alvo;
    if (alvo_cmd) *alvo_cmd = Tcl_GetString(pv[0]);
    if (objcp) *objcp = np - 1;
    if (objvp) *objvp = pv + 1;
    return TCL_OK;
}
int Tcl_GetAlias(Tcl_Interp *interp, const char *nome, Tcl_Interp **alvo, const char **alvo_cmd, int *argcp,
                 const char ***argvp) {
    Alias *a = acha_alias(interp, nome);
    if (!a) { mos_tcl12f_erro(interp, "alias \"%s\" not found", nome); return TCL_ERROR; }
    int np;
    Tcl_Obj **pv;
    Tcl_ListObjGetElements(0, a->prefixo, &np, &pv);
    if (alvo) *alvo = a->alvo;
    if (alvo_cmd) *alvo_cmd = Tcl_GetString(pv[0]);
    if (argcp) *argcp = np - 1;
    if (argvp) {
        if (!a->argv) {
            a->argv = malloc(sizeof(char *) * (size_t)np);
            for (int i = 1; i < np; i++) a->argv[i - 1] = Tcl_GetString(pv[i]);
            a->argv[np - 1] = 0;
        }
        *argvp = a->argv;
    }
    return TCL_OK;
}

/* ================================================================ criar e apagar escravos */
static int cmd_escravo(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
static void apaga_cmd_escravo(ClientData cd) {
    Ligacao *l = (Ligacao *)cd;
    Tcl_Interp *s = l->s;
    if (s) {
        void **v = mos_tcl12_vaga(s, MOS_TCL12_VAGA_INTERP);
        EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
        if (e) e->cmd_no_mestre = 0;
        if (!Tcl_InterpDeleted(s)) Tcl_DeleteInterp(s);
    }
    solta_ligacao(l);
}
Tcl_Interp *Tcl_CreateSlave(Tcl_Interp *interp, const char *caminho, int seguro) {
    int n;
    const char **v;
    if (!interp || !caminho) return 0;
    if (Tcl_SplitList(interp, caminho, &n, &v) != TCL_OK) return 0;
    if (n == 0) {
        mos_tcl12f_erro(interp, "interpreter named \"\" already exists, cannot create");
        Tcl_Free((char *)v);
        return 0;
    }
    Tcl_Interp *mestre = interp;
    if (n > 1) {
        Tcl_Obj *pai = Tcl_NewListObj(0, 0);
        Tcl_IncrRefCount(pai);
        for (int i = 0; i < n - 1; i++) Tcl_ListObjAppendElement(0, pai, Tcl_NewStringObj(v[i], -1));
        mestre = Tcl_GetSlave(interp, Tcl_GetString(pai));
        Tcl_DecrRefCount(pai);
        if (!mestre) { Tcl_Free((char *)v); return 0; }
    }
    char *nome = strdup(v[n - 1]);
    Tcl_Free((char *)v);
    EstadoInterp *em = estado_interp(mestre);
    if (Tcl_FindHashEntry(&em->escravos, nome)) {
        mos_tcl12f_erro(interp, "interpreter named \"%s\" already exists, cannot create", caminho);
        free(nome);
        return 0;
    }
    if (em->seguro) seguro = 1;
    Tcl_Interp *s = Tcl_CreateInterp();
    if (!s) { free(nome); return 0; }
    EstadoInterp *es = estado_interp(s);
    es->mestre = mestre;
    es->nome = nome;
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&em->escravos, nome, &novo);
    Tcl_SetHashValue(h, s);
    Ligacao *l = malloc(sizeof *l);
    l->s = s;
    l->refs = 2;
    es->lig = l;
    es->cmd_no_mestre = Tcl_CreateObjCommand(mestre, nome, cmd_escravo, l, apaga_cmd_escravo);
    /* o escravo herda o limite de recursão do mestre */
    int lim = Tcl_SetRecursionLimit(mestre, 0);
    if (lim > 0) Tcl_SetRecursionLimit(s, lim);
    int r;
    if (seguro) r = Tcl_MakeSafe(s);
    else r = Tcl_Init(s);
    if (r != TCL_OK) {
        Tcl_SetObjResult(interp, Tcl_GetObjResult(s));
        Tcl_DeleteInterp(s);
        return 0;
    }
    return s;
}

/* ================================================================ limites */
typedef struct Trat {
    Tcl_LimitHandlerProc *proc;
    ClientData cd;
    Tcl_LimitHandlerDeleteProc *apaga;
    int morto, em_uso;
    struct Trat *prox;
} Trat;
typedef struct {
    int ativos, excedidos;
    long contagem;              /* comandos contados pelo Tcl_LimitReady */
    long ticker;
    int cmds;                   /* limite de comandos (absoluto, como o info cmdcount) */
    int gran[2];                /* 0 = comandos, 1 = tempo */
    Tcl_Time tempo;
    Trat *trats[2];
    /* o -command do interp limit, para ler de volta */
    Tcl_Obj *script[2];
    Tcl_Interp *dono[2];
} EstadoLimite;
static int tipo_idx(int t) { return t == TCL_LIMIT_TIME ? 1 : 0; }

static void livra_trats(Trat *t) {
    while (t) {
        Trat *n = t->prox;
        if (!t->morto && t->apaga) t->apaga(t->cd);
        free(t);
        t = n;
    }
}
static void livra_limite(ClientData cd, Tcl_Interp *interp) {
    EstadoLimite *e = (EstadoLimite *)cd;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_LIMITE);
    if (v && *v == e) *v = 0;
    livra_trats(e->trats[0]);
    livra_trats(e->trats[1]);
    for (int i = 0; i < 2; i++) if (e->script[i]) Tcl_DecrRefCount(e->script[i]);
    free(e);
}
static EstadoLimite *estado_limite(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_LIMITE);
    if (!v) return 0;
    if (!*v) {
        EstadoLimite *e = calloc(1, sizeof *e);
        e->gran[0] = 1;
        e->gran[1] = 10;
        *v = e;
        Tcl_CallWhenDeleted(interp, livra_limite, e);
    }
    return (EstadoLimite *)*v;
}

int Tcl_LimitReady(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_LIMITE);
    EstadoLimite *e = v ? (EstadoLimite *)*v : 0;
    if (!e) e = estado_limite(interp);
    if (!e) return 0;
    e->contagem++;
    if (!e->ativos) return 0;
    long t = ++e->ticker;
    if ((e->ativos & TCL_LIMIT_COMMANDS) && (e->gran[0] == 1 || t % e->gran[0] == 0)) return 1;
    if ((e->ativos & TCL_LIMIT_TIME) && (e->gran[1] == 1 || t % e->gran[1] == 0)) return 1;
    return 0;
}
static void roda_trats(EstadoLimite *e, int i, Tcl_Interp *interp) {
    for (Trat *t = e->trats[i]; t; t = t->prox) {
        if (t->morto) continue;
        t->em_uso++;
        t->proc(t->cd, interp);
        t->em_uso--;
    }
    /* libera os que foram removidos durante a volta */
    Trat **pp = &e->trats[i];
    while (*pp) {
        Trat *t = *pp;
        if (t->morto && !t->em_uso) { *pp = t->prox; free(t); }
        else pp = &t->prox;
    }
}
static int tempo_passou(EstadoLimite *e) {
    Tcl_Time agora;
    Tcl_GetTime(&agora);
    return agora.sec > e->tempo.sec || (agora.sec == e->tempo.sec && agora.usec >= e->tempo.usec);
}
int Tcl_LimitCheck(Tcl_Interp *interp) {
    EstadoLimite *e = estado_limite(interp);
    if (!e || !e->ativos) return TCL_OK;
    long t = e->ticker;
    if ((e->ativos & TCL_LIMIT_COMMANDS) && (e->gran[0] == 1 || t % e->gran[0] == 0) && e->cmds < e->contagem) {
        e->excedidos |= TCL_LIMIT_COMMANDS;
        Tcl_Preserve(interp);
        roda_trats(e, 0, interp);
        e = estado_limite(interp);
        if (e && (!(e->ativos & TCL_LIMIT_COMMANDS) || e->cmds >= e->contagem)) e->excedidos &= ~TCL_LIMIT_COMMANDS;
        else if (e && (e->excedidos & TCL_LIMIT_COMMANDS)) {
            Tcl_ResetResult(interp);
            Tcl_SetObjResult(interp, Tcl_NewStringObj("command count limit exceeded", -1));
            Tcl_Release(interp);
            return TCL_ERROR;
        }
        Tcl_Release(interp);
    }
    if (e && (e->ativos & TCL_LIMIT_TIME) && (e->gran[1] == 1 || t % e->gran[1] == 0) && tempo_passou(e)) {
        e->excedidos |= TCL_LIMIT_TIME;
        Tcl_Preserve(interp);
        roda_trats(e, 1, interp);
        e = estado_limite(interp);
        if (e && (!(e->ativos & TCL_LIMIT_TIME) || !tempo_passou(e))) e->excedidos &= ~TCL_LIMIT_TIME;
        else if (e && (e->excedidos & TCL_LIMIT_TIME)) {
            Tcl_ResetResult(interp);
            Tcl_SetObjResult(interp, Tcl_NewStringObj("time limit exceeded", -1));
            Tcl_Release(interp);
            return TCL_ERROR;
        }
        Tcl_Release(interp);
    }
    return TCL_OK;
}
int Tcl_LimitExceeded(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_LIMITE);
    EstadoLimite *e = v ? (EstadoLimite *)*v : 0;
    return e && e->excedidos != 0;
}
int Tcl_LimitTypeEnabled(Tcl_Interp *interp, int tipo) {
    EstadoLimite *e = estado_limite(interp);
    return e && (e->ativos & tipo) != 0;
}
int Tcl_LimitTypeExceeded(Tcl_Interp *interp, int tipo) {
    EstadoLimite *e = estado_limite(interp);
    return e && (e->excedidos & tipo) != 0;
}
void Tcl_LimitTypeSet(Tcl_Interp *interp, int tipo) {
    EstadoLimite *e = estado_limite(interp);
    if (e) e->ativos |= tipo & (TCL_LIMIT_COMMANDS | TCL_LIMIT_TIME);
}
void Tcl_LimitTypeReset(Tcl_Interp *interp, int tipo) {
    EstadoLimite *e = estado_limite(interp);
    if (!e) return;
    e->ativos &= ~tipo;
    e->excedidos &= ~tipo;
}
void Tcl_LimitSetCommands(Tcl_Interp *interp, int n) {
    EstadoLimite *e = estado_limite(interp);
    if (!e) return;
    e->cmds = n;
    e->excedidos &= ~TCL_LIMIT_COMMANDS;
}
int Tcl_LimitGetCommands(Tcl_Interp *interp) {
    EstadoLimite *e = estado_limite(interp);
    return e ? e->cmds : 0;
}
void Tcl_LimitSetTime(Tcl_Interp *interp, Tcl_Time *t) {
    EstadoLimite *e = estado_limite(interp);
    if (!e || !t) return;
    e->tempo = *t;
    e->excedidos &= ~TCL_LIMIT_TIME;
}
void Tcl_LimitGetTime(Tcl_Interp *interp, Tcl_Time *t) {
    EstadoLimite *e = estado_limite(interp);
    if (!t) return;
    if (e) *t = e->tempo;
    else t->sec = t->usec = 0;
}
void Tcl_LimitSetGranularity(Tcl_Interp *interp, int tipo, int g) {
    EstadoLimite *e = estado_limite(interp);
    if (!e || g < 1) return;
    if (tipo & TCL_LIMIT_COMMANDS) e->gran[0] = g;
    if (tipo & TCL_LIMIT_TIME) e->gran[1] = g;
}
int Tcl_LimitGetGranularity(Tcl_Interp *interp, int tipo) {
    EstadoLimite *e = estado_limite(interp);
    if (!e) return tipo == TCL_LIMIT_TIME ? 10 : 1;
    return e->gran[tipo_idx(tipo)];
}
void Tcl_LimitAddHandler(Tcl_Interp *interp, int tipo, Tcl_LimitHandlerProc *p, ClientData cd,
                         Tcl_LimitHandlerDeleteProc *apaga) {
    EstadoLimite *e = estado_limite(interp);
    if (!e || !p) return;
    /* TCL_DYNAMIC como deleteProc quer dizer "libere com Tcl_Free" */
    if (apaga == (Tcl_LimitHandlerDeleteProc *)TCL_DYNAMIC) apaga = (Tcl_LimitHandlerDeleteProc *)Tcl_Free;
    for (int i = 0; i < 2; i++) {
        int bit = i ? TCL_LIMIT_TIME : TCL_LIMIT_COMMANDS;
        if (!(tipo & bit)) continue;
        Trat *t = calloc(1, sizeof *t);
        t->proc = p;
        t->cd = cd;
        t->apaga = apaga;
        Trat **pp = &e->trats[i];                /* na ordem de registro */
        while (*pp) pp = &(*pp)->prox;
        *pp = t;
        break;                                    /* um tipo por chamada, como no Tcl */
    }
}
void Tcl_LimitRemoveHandler(Tcl_Interp *interp, int tipo, Tcl_LimitHandlerProc *p, ClientData cd) {
    EstadoLimite *e = estado_limite(interp);
    if (!e) return;
    int i = tipo_idx(tipo);
    for (Trat **pp = &e->trats[i]; *pp; pp = &(*pp)->prox) {
        Trat *t = *pp;
        if (t->morto || t->proc != p || t->cd != cd) continue;
        t->morto = 1;
        if (t->apaga) t->apaga(t->cd);
        if (!t->em_uso) { *pp = t->prox; free(t); }
        return;
    }
}

/* ---------------------------------------------------------------- -command do interp limit */
typedef struct { Tcl_Interp *dono; Tcl_Obj *script; } TratScript;
static void trat_script(ClientData cd, Tcl_Interp *interp) {
    (void)interp;
    TratScript *t = (TratScript *)cd;
    Tcl_Interp *d = t->dono;
    Tcl_Obj *s = t->script;
    Tcl_IncrRefCount(s);
    Tcl_Preserve(d);
    if (Tcl_EvalObjEx(d, s, TCL_EVAL_GLOBAL) != TCL_OK) {
        Tcl_AddErrorInfo(d, "\n    (while running limit handler)");
        Tcl_BackgroundError(d);
    }
    Tcl_ResetResult(d);
    Tcl_Release(d);
    Tcl_DecrRefCount(s);
}
static void apaga_trat_script(ClientData cd) {
    TratScript *t = (TratScript *)cd;
    Tcl_DecrRefCount(t->script);
    free(t);
}
static void poe_script_limite(Tcl_Interp *dono, Tcl_Interp *alvo, int tipo, Tcl_Obj *script) {
    EstadoLimite *e = estado_limite(alvo);
    int i = tipo_idx(tipo);
    /* tira o anterior registrado pelo interp limit */
    for (Trat *t = e->trats[i]; t; t = t->prox)
        if (!t->morto && t->proc == trat_script) { Tcl_LimitRemoveHandler(alvo, tipo, trat_script, t->cd); break; }
    if (e->script[i]) Tcl_DecrRefCount(e->script[i]);
    e->script[i] = 0;
    e->dono[i] = 0;
    if (!script || !*Tcl_GetString(script)) return;
    TratScript *t = malloc(sizeof *t);
    t->dono = dono;
    t->script = script;
    Tcl_IncrRefCount(script);
    Tcl_LimitAddHandler(alvo, tipo, trat_script, t, apaga_trat_script);
    e->script[i] = script;
    Tcl_IncrRefCount(script);
    e->dono[i] = dono;
}

static Tcl_Obj *vazio(void) { return Tcl_NewObj(); }
static int limite_cmd(Tcl_Interp *interp, Tcl_Interp *alvo, int objc, Tcl_Obj *const objv[]) {
    /* objv[0] = tipo, objv[1..] = opções */
    static const char *const tipos[] = {"commands", "time", 0};
    static const char *const op_cmd[] = {"-command", "-granularity", "-value", 0};
    static const char *const op_tempo[] = {"-command", "-granularity", "-milliseconds", "-seconds", 0};
    if (alvo == interp) {
        mos_tcl12f_erro(interp, "limits on current interpreter inaccessible");
        return TCL_ERROR;
    }
    int t;
    if (mos_tcl12f_indice(interp, objv[0], tipos, "limit type", 0, &t) != TCL_OK) return TCL_ERROR;
    int tipo = t ? TCL_LIMIT_TIME : TCL_LIMIT_COMMANDS;
    const char *const *ops = t ? op_tempo : op_cmd;
    EstadoLimite *e = estado_limite(alvo);
    int ativo = (e->ativos & tipo) != 0;
    /* leitura de uma opção ou de todas */
    if (objc <= 2) {
        Tcl_Obj *r = Tcl_NewListObj(0, 0);
        int so = -1;
        if (objc == 2 && mos_tcl12f_indice(interp, objv[1], ops, "option", 0, &so) != TCL_OK) return TCL_ERROR;
        for (int i = 0; ops[i]; i++) {
            if (so >= 0 && i != so) continue;
            Tcl_Obj *v;
            if (i == 0) v = e->script[t] ? e->script[t] : vazio();
            else if (i == 1) v = Tcl_NewIntObj(e->gran[t]);
            else if (!t) v = ativo ? Tcl_NewIntObj(e->cmds) : vazio();
            else if (i == 2) v = ativo ? Tcl_NewLongObj(e->tempo.usec / 1000) : vazio();
            else v = ativo ? Tcl_NewWideIntObj((Tcl_WideInt)e->tempo.sec) : vazio();
            if (so >= 0) { Tcl_SetObjResult(interp, v); return TCL_OK; }
            Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(ops[i], -1));
            Tcl_ListObjAppendElement(0, r, v);
        }
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    if ((objc - 1) % 2) {
        Tcl_Obj *m = Tcl_NewObj();
        Tcl_AppendStringsToObj(m, "value missing for option \"", Tcl_GetString(objv[objc - 1]), "\"", (char *)0);
        Tcl_SetObjResult(interp, m);
        return TCL_ERROR;
    }
    Tcl_Obj *script = 0, *gran = 0, *val = 0, *ms = 0, *seg = 0;
    for (int i = 1; i + 1 < objc; i += 2) {
        int o;
        if (mos_tcl12f_indice(interp, objv[i], ops, "option", 0, &o) != TCL_OK) return TCL_ERROR;
        if (o == 0) script = objv[i + 1];
        else if (o == 1) gran = objv[i + 1];
        else if (!t) val = objv[i + 1];
        else if (o == 2) ms = objv[i + 1];
        else seg = objv[i + 1];
    }
    int g = 0;
    if (gran) {
        if (Tcl_GetIntFromObj(interp, gran, &g) != TCL_OK) return TCL_ERROR;
        if (g < 1) { mos_tcl12f_erro(interp, "granularity must be at least 1"); return TCL_ERROR; }
    }
    int nv = 0, desliga = 0;
    Tcl_Time novo = e->tempo;
    if (!t && val) {
        if (!*Tcl_GetString(val)) desliga = 1;
        else {
            if (Tcl_GetIntFromObj(interp, val, &nv) != TCL_OK) return TCL_ERROR;
            if (nv < 0) { mos_tcl12f_erro(interp, "command limit value must be at least 0"); return TCL_ERROR; }
        }
    }
    if (t && (ms || seg)) {
        int ms_vazio = !ms || !*Tcl_GetString(ms), seg_vazio = !seg || !*Tcl_GetString(seg);
        if (seg && seg_vazio && ms && !ms_vazio) {
            mos_tcl12f_erro(interp, "may only set -milliseconds if -seconds is not also being reset");
            return TCL_ERROR;
        }
        if (ms && ms_vazio && seg && !seg_vazio) {
            mos_tcl12f_erro(interp, "may only reset -milliseconds if -seconds is also being reset");
            return TCL_ERROR;
        }
        if (seg_vazio && (!ms || ms_vazio) && seg) desliga = 1;
        else {
            if (seg && !seg_vazio) {
                Tcl_WideInt w;
                if (Tcl_GetWideIntFromObj(interp, seg, &w) != TCL_OK) return TCL_ERROR;
                if (w < 0) { mos_tcl12f_erro(interp, "seconds must be at least 0"); return TCL_ERROR; }
                novo.sec = (long)w;
                if (!ms) novo.usec = 0;
            }
            if (ms && !ms_vazio) {
                int m;
                if (Tcl_GetIntFromObj(interp, ms, &m) != TCL_OK) return TCL_ERROR;
                if (m < 0) { mos_tcl12f_erro(interp, "milliseconds must be at least 0"); return TCL_ERROR; }
                long us = (long)m * 1000;
                novo.sec += us / 1000000;
                novo.usec = us % 1000000;
            }
        }
    }
    if (script) poe_script_limite(interp, alvo, tipo, script);
    if (gran) Tcl_LimitSetGranularity(alvo, tipo, g);
    if (!t && val) {
        if (desliga) Tcl_LimitTypeReset(alvo, TCL_LIMIT_COMMANDS);
        else { Tcl_LimitSetCommands(alvo, nv); Tcl_LimitTypeSet(alvo, TCL_LIMIT_COMMANDS); }
    }
    if (t && (ms || seg)) {
        if (desliga) Tcl_LimitTypeReset(alvo, TCL_LIMIT_TIME);
        else { Tcl_LimitSetTime(alvo, &novo); Tcl_LimitTypeSet(alvo, TCL_LIMIT_TIME); }
    }
    return TCL_OK;
}

/* ================================================================ assíncrono */
struct Tcl_AsyncHandler_ {
    volatile int marcado;
    Tcl_AsyncProc *proc;
    ClientData cd;
    Tcl_ThreadId dono;
    struct Tcl_AsyncHandler_ *prox;
};
static struct Tcl_AsyncHandler_ *g_async;
static volatile int g_async_pronto;
static Tcl_Mutex g_masync;

Tcl_AsyncHandler Tcl_AsyncCreate(Tcl_AsyncProc *p, ClientData cd) {
    struct Tcl_AsyncHandler_ *h = (struct Tcl_AsyncHandler_ *)Tcl_Alloc(sizeof *h);
    h->marcado = 0;
    h->proc = p;
    h->cd = cd;
    h->dono = Tcl_GetCurrentThread();
    Tcl_MutexLock(&g_masync);
    h->prox = 0;
    struct Tcl_AsyncHandler_ **pp = &g_async;      /* na ordem de criação, como no Tcl */
    while (*pp) pp = &(*pp)->prox;
    *pp = h;
    Tcl_MutexUnlock(&g_masync);
    return (Tcl_AsyncHandler)h;
}
void Tcl_AsyncDelete(Tcl_AsyncHandler t) {
    struct Tcl_AsyncHandler_ *h = (struct Tcl_AsyncHandler_ *)t;
    Tcl_MutexLock(&g_masync);
    for (struct Tcl_AsyncHandler_ **pp = &g_async; *pp; pp = &(*pp)->prox)
        if (*pp == h) { *pp = h->prox; break; }
    Tcl_MutexUnlock(&g_masync);
    Tcl_Free((char *)h);
}
void Tcl_AsyncMark(Tcl_AsyncHandler t) {
    /* pode vir de um tratador de sinal: só escritas de inteiros, sem trava nem alocação */
    ((struct Tcl_AsyncHandler_ *)t)->marcado = 1;
    g_async_pronto = 1;
}
int Tcl_AsyncReady(void) { return g_async_pronto; }
int Tcl_AsyncInvoke(Tcl_Interp *interp, int code) {
    if (!g_async_pronto) return code;
    g_async_pronto = 0;
    Tcl_ThreadId eu = Tcl_GetCurrentThread();
    int outros = 0;
    for (;;) {
        struct Tcl_AsyncHandler_ *h;
        Tcl_MutexLock(&g_masync);
        for (h = g_async; h; h = h->prox) {
            if (!h->marcado) continue;
            if (h->dono != eu) { outros = 1; continue; }
            break;
        }
        if (!h) { Tcl_MutexUnlock(&g_masync); break; }
        h->marcado = 0;
        Tcl_AsyncProc *p = h->proc;
        ClientData cd = h->cd;
        Tcl_MutexUnlock(&g_masync);
        /* a volta recomeça do início: o tratador pode apagar a si mesmo ou marcar outros */
        code = p(cd, interp, code);
    }
    if (outros) g_async_pronto = 1;              /* ficam para a thread dona */
    return code;
}

/* ================================================================ o comando interp */
static Tcl_Obj *lista_escravos(Tcl_Interp *i) {
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    EstadoInterp *e = estado_interp(i);
    Tcl_HashSearch b;
    if (e)
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->escravos, &b); h; h = Tcl_NextHashEntry(&b))
            Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(Tcl_GetHashKey(&e->escravos, h), -1));
    return r;
}
static Tcl_Obj *lista_aliases(Tcl_Interp *i) {
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    EstadoInterp *e = estado_interp(i);
    Tcl_HashSearch b;
    if (e)
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->aliases, &b); h; h = Tcl_NextHashEntry(&b))
            Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(((Alias *)Tcl_GetHashValue(h))->nome, -1));
    return r;
}
/* interp alias / slave alias: objv = srcCmd ?targetPath|{} targetCmd arg...? (targetPath já resolvido p/ alvo) */
static int faz_alias(Tcl_Interp *interp, Tcl_Interp *escravo, Tcl_Obj *nome, Tcl_Interp *alvo, int objc,
                     Tcl_Obj *const objv[]) {
    const char *n = Tcl_GetString(nome);
    if (objc == 0) {                               /* leitura */
        Alias *a = acha_alias(escravo, n);
        if (!a) { mos_tcl12f_erro(interp, "alias \"%s\" not found", n); return TCL_ERROR; }
        Tcl_SetObjResult(interp, a->prefixo);
        return TCL_OK;
    }
    if (!alvo) {                                   /* apagar: alvo {} e sem comando */
        Alias *a = acha_alias(escravo, n);
        if (!a) { mos_tcl12f_erro(interp, "alias \"%s\" not found", n); return TCL_ERROR; }
        Tcl_DeleteCommandFromToken(escravo, a->token);
        return TCL_OK;
    }
    int r = Tcl_CreateAliasObj(escravo, n, alvo, Tcl_GetString(objv[0]), objc - 1, objv + 1);
    if (r != TCL_OK) {
        if (escravo != interp) { Tcl_SetObjResult(interp, Tcl_GetObjResult(escravo)); Tcl_ResetResult(escravo); }
        return TCL_ERROR;
    }
    Tcl_SetObjResult(interp, nome);
    return TCL_OK;
}
static int faz_eval(Tcl_Interp *interp, Tcl_Interp *s, int objc, Tcl_Obj *const objv[]) {
    Tcl_Obj *o = objc == 1 ? objv[0] : Tcl_ConcatObj(objc, objv);
    Tcl_IncrRefCount(o);
    Tcl_Preserve(s);
    if (s != interp) Tcl_AllowExceptions(s);
    int r = Tcl_EvalObjEx(s, o, 0);
    r = transfere(s, r, interp);
    Tcl_Release(s);
    Tcl_DecrRefCount(o);
    return r;
}
static int faz_invokehidden(Tcl_Interp *interp, Tcl_Interp *s, int objc, Tcl_Obj *const objv[]) {
    int i = 0, global = 0;
    Tcl_Obj *ns = 0;
    while (i < objc) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] != '-') break;
        if (!strcmp(a, "-global")) { global = 1; i++; }
        else if (!strcmp(a, "-namespace") && i + 1 < objc) { ns = objv[i + 1]; i += 2; }
        else if (!strcmp(a, "--")) { i++; break; }
        else {
            mos_tcl12f_erro(interp, "bad option \"%s\": must be -global, -namespace, or --", a);
            return TCL_ERROR;
        }
    }
    if (i >= objc) {
        mos_tcl12f_erro(interp, "wrong # args: should be \"interp invokehidden path ?-option value ...? cmd ?arg ..?\"");
        return TCL_ERROR;
    }
    if (Tcl_IsSafe(interp)) {
        mos_tcl12f_erro(interp, "not allowed to invoke hidden commands from safe interpreter");
        return TCL_ERROR;
    }
    Tcl_Preserve(s);
    if (s != interp) { Tcl_ResetResult(s); Tcl_AllowExceptions(s); }
    int r;
    if (ns) {
        Tcl_Namespace *n = Tcl_FindNamespace(s, Tcl_GetString(ns), 0, TCL_LEAVE_ERR_MSG);
        if (!n) r = TCL_ERROR;
        else {
            Tcl_CallFrame q;
            r = Tcl_PushCallFrame(s, &q, n, 0);
            if (r == TCL_OK) {
                r = mos_tcl12_invoca_oculto(s, objc - i, objv + i, 0);
                Tcl_PopCallFrame(s);
            }
        }
    } else r = mos_tcl12_invoca_oculto(s, objc - i, objv + i, global);
    r = transfere(s, r, interp);
    Tcl_Release(s);
    return r;
}
static int faz_recursao(Tcl_Interp *interp, Tcl_Interp *s, int objc, Tcl_Obj *const objv[]) {
    if (objc == 0) {
        Tcl_SetObjResult(interp, Tcl_NewIntObj(Tcl_SetRecursionLimit(s, 0)));
        return TCL_OK;
    }
    if (Tcl_IsSafe(interp)) {
        mos_tcl12f_erro(interp, "permission denied: safe interpreters cannot change recursion limit");
        return TCL_ERROR;
    }
    int n;
    if (Tcl_GetIntFromObj(interp, objv[0], &n) != TCL_OK) return TCL_ERROR;
    if (n <= 0) { mos_tcl12f_erro(interp, "recursion limit must be > 0"); return TCL_ERROR; }
    Tcl_SetRecursionLimit(s, n);
    Tcl_SetObjResult(interp, objv[0]);
    return TCL_OK;
}
static int faz_bgerror(Tcl_Interp *interp, Tcl_Interp *s, int objc, Tcl_Obj *const objv[]) {
    EstadoInterp *e = estado_interp(s);
    if (objc == 1) {
        int n;
        if (Tcl_ListObjLength(interp, objv[0], &n) != TCL_OK) return TCL_ERROR;
        if (n < 1) { mos_tcl12f_erro(interp, "cmdPrefix must be list of length >= 1"); return TCL_ERROR; }
        if (e->bgerror) Tcl_DecrRefCount(e->bgerror);
        e->bgerror = objv[0];
        Tcl_IncrRefCount(objv[0]);
    }
    Tcl_SetObjResult(interp, e->bgerror ? e->bgerror : Tcl_NewStringObj("::tcl::Bgerror", -1));
    return TCL_OK;
}
/* o prefixo de interp bgerror deste interp (NULL se não houve), para quem trata os erros de fundo */
Tcl_Obj *mos_tcl12f_bgerror(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_INTERP);
    EstadoInterp *e = v ? (EstadoInterp *)*v : 0;
    return e ? e->bgerror : 0;
}
static int faz_hide(Tcl_Interp *interp, Tcl_Interp *s, int objc, Tcl_Obj *const objv[], int esconde) {
    if (esconde && Tcl_IsSafe(interp)) {
        mos_tcl12f_erro(interp, "permission denied: safe interpreter cannot hide commands");
        return TCL_ERROR;
    }
    if (!esconde && Tcl_IsSafe(interp)) {
        mos_tcl12f_erro(interp, "permission denied: safe interpreter cannot expose commands");
        return TCL_ERROR;
    }
    const char *a = Tcl_GetString(objv[0]), *b = objc > 1 ? Tcl_GetString(objv[1]) : a;
    if (!esconde && objc == 1) {                   /* expose: sem nome novo, o nome é o oculto sem namespace */
        const char *u = strrchr(a, ':');
        if (u) b = u + 1;
    }
    int r = esconde ? Tcl_HideCommand(s, a, b) : Tcl_ExposeCommand(s, a, b);
    r = transfere(s, r, interp);
    return r;
}
static int faz_canal(Tcl_Interp *interp, Tcl_Obj *const objv[], int move) {
    Tcl_Interp *de = escravo_de_obj(interp, objv[0]);
    if (!de) return TCL_ERROR;
    Tcl_Interp *para = escravo_de_obj(interp, objv[2]);
    if (!para) return TCL_ERROR;
    Tcl_Channel c = Tcl_GetChannel(de, Tcl_GetString(objv[1]), 0);
    if (!c) {
        transfere(de, TCL_ERROR, interp);
        return TCL_ERROR;
    }
    Tcl_RegisterChannel(para, c);
    if (move && Tcl_UnregisterChannel(de, c) != TCL_OK) {
        transfere(de, TCL_ERROR, interp);
        return TCL_ERROR;
    }
    return TCL_OK;
}

enum { S_ALIAS, S_ALIASES, S_BGERROR, S_EVAL, S_EXPOSE, S_HIDE, S_HIDDEN, S_ISSAFE, S_INVOKEHIDDEN, S_LIMIT,
       S_MARKTRUSTED, S_RECURSIONLIMIT };
static int sub_escravo(Tcl_Interp *interp, Tcl_Interp *s, int sub, int objc, Tcl_Obj *const objv[], const char *uso) {
    /* objv começa nos argumentos do subcomando; uso = prefixo para o wrong # args */
#define USO(x) do { mos_tcl12f_erro(interp, "wrong # args: should be \"%s %s\"", uso, x); return TCL_ERROR; } while (0)
    switch (sub) {
    case S_ALIAS: {
        if (objc < 1) USO("alias aliasName ?targetName? ?args..?");
        if (objc == 1) return faz_alias(interp, s, objv[0], 0, 0, 0);
        if (objc == 2 && !*Tcl_GetString(objv[1])) return faz_alias(interp, s, objv[0], 0, 1, objv + 1);
        return faz_alias(interp, s, objv[0], interp, objc - 1, objv + 1);
    }
    case S_ALIASES:
        if (objc) USO("aliases");
        Tcl_SetObjResult(interp, lista_aliases(s));
        return TCL_OK;
    case S_BGERROR:
        if (objc > 1) USO("bgerror ?cmdPrefix?");
        return faz_bgerror(interp, s, objc, objv);
    case S_EVAL:
        if (objc < 1) USO("eval arg ?arg ...?");
        return faz_eval(interp, s, objc, objv);
    case S_EXPOSE:
        if (objc < 1 || objc > 2) USO("expose hiddenCmdName ?cmdName?");
        return faz_hide(interp, s, objc, objv, 0);
    case S_HIDE:
        if (objc < 1 || objc > 2) USO("hide cmdName ?hiddenCmdName?");
        return faz_hide(interp, s, objc, objv, 1);
    case S_HIDDEN:
        if (objc) USO("hidden");
        Tcl_SetObjResult(interp, mos_tcl12_lista_ocultos(s));
        return TCL_OK;
    case S_ISSAFE:
        if (objc) USO("issafe");
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_IsSafe(s)));
        return TCL_OK;
    case S_INVOKEHIDDEN:
        return faz_invokehidden(interp, s, objc, objv);
    case S_LIMIT:
        if (objc < 1) USO("limit limitType ?-option value ...?");
        return limite_cmd(interp, s, objc, objv);
    case S_MARKTRUSTED: {
        if (objc) USO("marktrusted");
        if (Tcl_IsSafe(interp)) {
            mos_tcl12f_erro(interp, "permission denied: safe interpreter cannot mark trusted");
            return TCL_ERROR;
        }
        EstadoInterp *e = estado_interp(s);
        if (e) e->seguro = 0;
        return TCL_OK;
    }
    case S_RECURSIONLIMIT:
        if (objc > 1) USO("recursionlimit ?newlimit?");
        return faz_recursao(interp, s, objc, objv);
    }
#undef USO
    return TCL_ERROR;
}
static const char *const g_subs_escravo[] = {"alias", "aliases", "bgerror", "eval", "expose", "hide", "hidden",
                                             "issafe", "invokehidden", "limit", "marktrusted", "recursionlimit", 0};
static int cmd_escravo(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Ligacao *l = (Ligacao *)cd;
    if (!l->s) { mos_tcl12f_erro(interp, "interpreter was deleted"); return TCL_ERROR; }
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "cmd ?arg ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12f_indice(interp, objv[1], g_subs_escravo, "option", 0, &sub) != TCL_OK) return TCL_ERROR;
    char uso[300];
    snprintf(uso, sizeof uso, "%s", Tcl_GetString(objv[0]));
    return sub_escravo(interp, l->s, sub, objc - 2, objv + 2, uso);
}

static int cmd_interp(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const subs[] = {"alias", "aliases", "bgerror", "create", "delete", "eval", "exists", "expose",
                                       "hide", "hidden", "issafe", "invokehidden", "limit", "marktrusted",
                                       "recursionlimit", "slaves", "share", "target", "transfer", 0};
    enum { ALIAS, ALIASES, BGERROR, CREATE, DELETE, EVAL, EXISTS, EXPOSE, HIDE, HIDDEN, ISSAFE, INVOKEHIDDEN, LIMIT,
           MARKTRUSTED, RECURSIONLIMIT, SLAVES, SHARE, TARGET, TRANSFER };
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "cmd ?arg ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12f_indice(interp, objv[1], subs, "option", 0, &sub) != TCL_OK) return TCL_ERROR;
#define USO(x) do { Tcl_WrongNumArgs(interp, 2, objv, x); return TCL_ERROR; } while (0)
    switch (sub) {
    case ALIAS: {
        if (objc < 4) USO("slavePath slaveCmd ?masterPath masterCmd? ?args ..?");
        Tcl_Interp *s = escravo_de_obj(interp, objv[2]);
        if (!s) return TCL_ERROR;
        if (objc == 4) return faz_alias(interp, s, objv[3], 0, 0, 0);
        if (objc == 5 && !*Tcl_GetString(objv[4])) return faz_alias(interp, s, objv[3], 0, 1, objv + 4);
        if (objc < 6) USO("slavePath slaveCmd ?masterPath masterCmd? ?args ..?");
        Tcl_Interp *alvo = escravo_de_obj(interp, objv[4]);
        if (!alvo) return TCL_ERROR;
        return faz_alias(interp, s, objv[3], alvo, objc - 5, objv + 5);
    }
    case CREATE: {
        int seguro = 0, i = 2;
        Tcl_Obj *cam = 0;
        for (; i < objc; i++) {
            const char *a = Tcl_GetString(objv[i]);
            if (a[0] == '-' && !cam) {
                if (!strcmp(a, "-safe")) { seguro = 1; continue; }
                if (!strcmp(a, "--")) { i++; break; }
                mos_tcl12f_erro(interp, "bad option \"%s\": must be -safe or --", a);
                return TCL_ERROR;
            }
            break;
        }
        if (i < objc) cam = objv[i++];
        if (i < objc) USO("?-safe? ?--? ?path?");
        Tcl_Obj *nome;
        if (cam) nome = cam;
        else {
            EstadoInterp *e = estado_interp(interp);
            char b[64];
            for (int k = 0;; k++) {
                snprintf(b, sizeof b, "interp%d", k);
                Tcl_CmdInfo ci;
                if (!Tcl_FindHashEntry(&e->escravos, b) && !Tcl_GetCommandInfo(interp, b, &ci)) break;
            }
            nome = Tcl_NewStringObj(b, -1);
        }
        Tcl_IncrRefCount(nome);
        Tcl_Interp *s = Tcl_CreateSlave(interp, Tcl_GetString(nome), seguro);
        if (!s) { Tcl_DecrRefCount(nome); return TCL_ERROR; }
        Tcl_SetObjResult(interp, nome);
        Tcl_DecrRefCount(nome);
        return TCL_OK;
    }
    case DELETE:
        for (int i = 2; i < objc; i++) {
            Tcl_Interp *s = escravo_de_obj(interp, objv[i]);
            if (!s) return TCL_ERROR;
            if (s == interp) { mos_tcl12f_erro(interp, "cannot delete the current interpreter"); return TCL_ERROR; }
            EstadoInterp *e = estado_interp(s);
            Tcl_Interp *m = e->mestre;
            /* tira da tabela do mestre e o comando dele agora; o interp morre quando ninguém mais o segura */
            if (m) {
                EstadoInterp *em = estado_interp(m);
                Tcl_HashEntry *h = Tcl_FindHashEntry(&em->escravos, e->nome);
                if (h) Tcl_DeleteHashEntry(h);
                if (e->cmd_no_mestre) {
                    Tcl_Command c = e->cmd_no_mestre;
                    e->cmd_no_mestre = 0;
                    if (e->lig) e->lig->s = 0;
                    Tcl_DeleteCommandFromToken(m, c);
                }
                e->mestre = 0;
            }
            if (!Tcl_InterpDeleted(s)) Tcl_DeleteInterp(s);
        }
        return TCL_OK;
    case EXISTS: {
        if (objc > 3) USO("?path?");
        Tcl_Interp *s = Tcl_GetSlave(interp, objc == 3 ? Tcl_GetString(objv[2]) : "");
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(s != 0));
        return TCL_OK;
    }
    case SLAVES: {
        if (objc > 3) USO("?path?");
        Tcl_Interp *s = objc == 3 ? escravo_de_obj(interp, objv[2]) : interp;
        if (!s) return TCL_ERROR;
        Tcl_SetObjResult(interp, lista_escravos(s));
        return TCL_OK;
    }
    case SHARE:
    case TRANSFER:
        if (objc != 5) USO("srcPath channelId destPath");
        return faz_canal(interp, objv + 2, sub == TRANSFER);
    case TARGET: {
        if (objc != 4) USO("path alias");
        Tcl_Interp *s = escravo_de_obj(interp, objv[2]);
        if (!s) return TCL_ERROR;
        Alias *a = acha_alias(s, Tcl_GetString(objv[3]));
        if (!a) { mos_tcl12f_erro(interp, "alias \"%s\" in path \"%s\" not found", Tcl_GetString(objv[3]), Tcl_GetString(objv[2])); return TCL_ERROR; }
        if (Tcl_GetInterpPath(interp, a->alvo) != TCL_OK) {
            mos_tcl12f_erro(interp, "target interpreter for alias \"%s\" in path \"%s\" is not my descendant",
                            Tcl_GetString(objv[3]), Tcl_GetString(objv[2]));
            return TCL_ERROR;
        }
        return TCL_OK;
    }
    case ISSAFE: {
        if (objc > 3) USO("?path?");
        Tcl_Interp *s = objc == 3 ? escravo_de_obj(interp, objv[2]) : interp;
        if (!s) return TCL_ERROR;
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_IsSafe(s)));
        return TCL_OK;
    }
    case ALIASES: {
        if (objc > 3) USO("?path?");
        Tcl_Interp *s = objc == 3 ? escravo_de_obj(interp, objv[2]) : interp;
        if (!s) return TCL_ERROR;
        Tcl_SetObjResult(interp, lista_aliases(s));
        return TCL_OK;
    }
    default: {
        /* os que têm "path" como primeiro argumento e correspondem a um subcomando do escravo */
        static const int mapa[] = {[BGERROR] = S_BGERROR, [EVAL] = S_EVAL, [EXPOSE] = S_EXPOSE, [HIDE] = S_HIDE,
                                   [HIDDEN] = S_HIDDEN, [INVOKEHIDDEN] = S_INVOKEHIDDEN, [LIMIT] = S_LIMIT,
                                   [MARKTRUSTED] = S_MARKTRUSTED, [RECURSIONLIMIT] = S_RECURSIONLIMIT};
        static const char *const usos[] = {[BGERROR] = "path ?cmdPrefix?", [EVAL] = "path arg ?arg ...?",
                                           [EXPOSE] = "path hiddenCmdName ?cmdName?",
                                           [HIDE] = "path cmdName ?hiddenCmdName?", [HIDDEN] = "?path?",
                                           [INVOKEHIDDEN] = "path ?-option value ...? cmd ?arg ..?",
                                           [LIMIT] = "path limitType ?-option value ...?", [MARKTRUSTED] = "path",
                                           [RECURSIONLIMIT] = "path ?newlimit?"};
        if (objc < 3) {
            if (sub == HIDDEN) { Tcl_SetObjResult(interp, mos_tcl12_lista_ocultos(interp)); return TCL_OK; }
            USO(usos[sub]);
        }
        Tcl_Interp *s = escravo_de_obj(interp, objv[2]);
        if (!s) return TCL_ERROR;
        if (sub == MARKTRUSTED && objc != 3) USO(usos[sub]);
        return sub_escravo(interp, s, mapa[sub], objc - 3, objv + 3, Tcl_GetString(objv[0]));
    }
    }
#undef USO
}

void mos_tcl12f_cmds_interp(Tcl_Interp *interp) {
    Tcl_CreateObjCommand(interp, "interp", cmd_interp, 0, 0);
    estado_interp(interp);
}
