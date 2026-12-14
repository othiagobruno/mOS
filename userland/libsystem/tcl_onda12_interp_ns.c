/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), interpretador, parte 3 (onda 12): namespaces (criação, busca de
 * nomes qualificados, remoção adiada enquanto há quadro ativo, export/import/forget, path, handler unknown,
 * resolvers), comandos (criação, remoção, info, rename, ocultos, traces de rename/delete), ensembles e o
 * comando namespace. Código original do mOS.
 */
#include "tcl_onda12_int.h"

static long g_ns_id;

/* ================================================================ namespaces */
static char *dup_str(const char *s) {
    size_t n = strlen(s);
    char *d = Tcl_Alloc((unsigned)n + 1);
    memcpy(d, s, n + 1);
    return d;
}
Namespace *mos_tcl12i_ns_novo(Interp *iPtr, const char *nome, Namespace *pai) {
    Namespace *ns = (Namespace *)Tcl_Alloc(sizeof *ns);
    memset(ns, 0, sizeof *ns);
    ns->name = dup_str(nome);
    if (!pai) ns->fullName = dup_str("::");
    else {
        size_t a = strlen(pai->fullName), b = strlen(nome);
        ns->fullName = Tcl_Alloc((unsigned)(a + b + 3));
        memcpy(ns->fullName, pai->fullName, a);
        size_t k = a;
        if (pai->parentPtr) { ns->fullName[k++] = ':'; ns->fullName[k++] = ':'; }
        memcpy(ns->fullName + k, nome, b + 1);
    }
    ns->parentPtr = pai;
    ns->iPtr = iPtr;
    ns->id = ++g_ns_id;
    Tcl_InitHashTable(&ns->filhos, TCL_STRING_KEYS);
    Tcl_InitHashTable(&ns->cmds, TCL_STRING_KEYS);
    Tcl_InitHashTable(&ns->vars, TCL_STRING_KEYS);
    if (pai) {
        int novo;
        Tcl_HashEntry *h = Tcl_CreateHashEntry(&pai->filhos, nome, &novo);
        Tcl_SetHashValue(h, ns);
    }
    return ns;
}
Namespace *mos_tcl12i_ns_atual(Interp *iPtr) {
    return iPtr->varFramePtr ? iPtr->varFramePtr->nsPtr : iPtr->globalNs;
}
/* separa o próximo componente de um nome com "::" */
static const char *componente(const char *s, int *len, int *temSep) {
    const char *q = s;
    while (*q && !(q[0] == ':' && q[1] == ':')) q++;
    *len = (int)(q - s);
    *temSep = 0;
    if (*q) { *temSep = 1; while (*q == ':') q++; }
    return q;
}
static Namespace *filho(Namespace *ns, const char *nome, int n) {
    if (!ns) return NULL;
    char b[128], *k = b;
    if (n >= (int)sizeof b) k = Tcl_Alloc((unsigned)n + 1);
    memcpy(k, nome, (size_t)n);
    k[n] = 0;
    Tcl_HashEntry *h = Tcl_FindHashEntry(&ns->filhos, k);
    if (k != b) Tcl_Free(k);
    return h ? (Namespace *)Tcl_GetHashValue(h) : NULL;
}
/* TclGetNamespaceForQualName: *nsOut = namespace do nome no contexto, *altOut = o mesmo a partir do global
 * (nome relativo), *cauda = o último componente (NULL com NSQ_SO_NS). */
int mos_tcl12i_ns_qual(Interp *iPtr, const char *qual, Namespace *ctx, int flags, Namespace **nsOut,
                       Namespace **altOut, const char **cauda) {
    Namespace *glob = iPtr->globalNs;
    if (!ctx || (flags & TCL_GLOBAL_ONLY)) ctx = (flags & TCL_GLOBAL_ONLY) ? glob : mos_tcl12i_ns_atual(iPtr);
    Namespace *ns = ctx, *alt = NULL;
    const char *s = qual;
    if (s[0] == ':' && s[1] == ':') {
        ns = glob;
        while (*s == ':') s++;
    } else if (!(flags & TCL_NAMESPACE_ONLY) && ctx != glob) alt = glob;
    if (cauda) *cauda = s;
    while (*s) {
        int n, sep;
        const char *prox = componente(s, &n, &sep);
        if (!sep && !(flags & NSQ_SO_NS)) {    /* último componente: é a cauda */
            if (cauda) *cauda = s;
            break;
        }
        Namespace *f = filho(ns, s, n);
        if (!f && ns && (flags & NSQ_CRIA) && n > 0) {
            char b[128], *k = b;
            if (n >= (int)sizeof b) k = Tcl_Alloc((unsigned)n + 1);
            memcpy(k, s, (size_t)n);
            k[n] = 0;
            f = mos_tcl12i_ns_novo(iPtr, k, ns);
            if (k != b) Tcl_Free(k);
        }
        if (n == 0) f = ns;                    /* "a::::b" e afins */
        ns = f;
        alt = alt ? filho(alt, s, n) : NULL;
        s = prox;
        if (cauda) *cauda = s;
        if (!ns && !alt) break;
    }
    if (flags & NSQ_SO_NS) { if (cauda) *cauda = NULL; }
    *nsOut = ns;
    if (altOut) *altOut = alt;
    return TCL_OK;
}
Tcl_Namespace *Tcl_FindNamespace(Tcl_Interp *interp, const char *name, Tcl_Namespace *ctx, int flags) {
    Interp *iPtr = IP(interp);
    Namespace *ns, *alt;
    if (!strcmp(name, "::")) return (Tcl_Namespace *)iPtr->globalNs;
    mos_tcl12i_ns_qual(iPtr, name, (Namespace *)ctx, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | NSQ_SO_NS,
                       &ns, &alt, NULL);
    if (!ns) ns = alt;
    if (!ns && (flags & TCL_LEAVE_ERR_MSG)) {
        Tcl_ResetResult(interp);
        mos_tcl12i_msg(interp, "unknown namespace \"%s\"", name);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "NAMESPACE", name, (char *)NULL);
    }
    return (Tcl_Namespace *)ns;
}
Tcl_Namespace *Tcl_GetCurrentNamespace(Tcl_Interp *interp) { return (Tcl_Namespace *)mos_tcl12i_ns_atual(IP(interp)); }
Tcl_Namespace *Tcl_GetGlobalNamespace(Tcl_Interp *interp) { return (Tcl_Namespace *)IP(interp)->globalNs; }

Tcl_Namespace *Tcl_CreateNamespace(Tcl_Interp *interp, const char *name, ClientData cd,
                                   Tcl_NamespaceDeleteProc *delProc) {
    Interp *iPtr = IP(interp);
    if (!*name || !strcmp(name, "::")) {
        if (!iPtr->globalNs) return NULL;
        mos_tcl12i_msg(interp, "can't create namespace \"\": only global namespace can have empty name");
        return NULL;
    }
    Namespace *pai, *alt;
    const char *cauda;
    mos_tcl12i_ns_qual(iPtr, name, NULL, NSQ_CRIA | TCL_NAMESPACE_ONLY, &pai, &alt, &cauda);
    if (!pai || !cauda || !*cauda) {
        mos_tcl12i_msg(interp, "can't create namespace \"%s\": bad namespace name", name);
        return NULL;
    }
    if (Tcl_FindHashEntry(&pai->filhos, cauda)) {
        mos_tcl12i_msg(interp, "can't create namespace \"%s\": already exists", name);
        return NULL;
    }
    Namespace *ns = mos_tcl12i_ns_novo(iPtr, cauda, pai);
    ns->clientData = cd;
    ns->deleteProc = delProc;
    return (Tcl_Namespace *)ns;
}
/* tira os comandos, as variáveis e os filhos do namespace (TclTeardownNamespace) */
static void ns_esvazia(Namespace *ns) {
    Interp *iPtr = ns->iPtr;
    int fl = TCL_TRACE_UNSETS | TCL_NAMESPACE_ONLY | ((iPtr->flags & I_APAGADO) ? TCL_INTERP_DESTROYED : 0);
    mos_tcl12i_var_tabela_apaga(iPtr, &ns->vars, fl);
    for (;;) {
        Tcl_HashSearch hs;
        Tcl_HashEntry *h = Tcl_FirstHashEntry(&ns->filhos, &hs);
        if (!h) break;
        Namespace *f = Tcl_GetHashValue(h);
        Tcl_DeleteHashEntry(h);                     /* sai da árvore antes: o filho pode ser liberado */
        Tcl_DeleteNamespace((Tcl_Namespace *)f);
    }
    for (int volta = 0; volta < 100000; volta++) {   /* um deleteProc pode criar outro comando */
        Tcl_HashSearch hs;
        Tcl_HashEntry *h = Tcl_FirstHashEntry(&ns->cmds, &hs);
        if (!h) break;
        Tcl_DeleteCommandFromToken((Tcl_Interp *)iPtr, (Tcl_Command)Tcl_GetHashValue(h));
    }
    mos_tcl12i_var_tabela_apaga(iPtr, &ns->vars, fl);
    for (int i = 0; i < ns->nExport; i++) Tcl_Free(ns->export[i]);
    if (ns->export) Tcl_Free((char *)ns->export);
    ns->export = NULL; ns->nExport = ns->capExport = 0;
    if (ns->path) Tcl_Free((char *)ns->path);
    ns->path = NULL; ns->nPath = 0;
    if (ns->unknown) { Tcl_DecrRefCount(ns->unknown); ns->unknown = NULL; }
    if (ns->deleteProc) { Tcl_NamespaceDeleteProc *p = ns->deleteProc; ns->deleteProc = NULL; p(ns->clientData); }
}
void mos_tcl12i_ns_libera(Namespace *ns) {
    if (!ns) return;
    Tcl_DeleteHashTable(&ns->filhos);
    Tcl_DeleteHashTable(&ns->cmds);
    Tcl_DeleteHashTable(&ns->vars);
    Tcl_Free(ns->name);
    Tcl_Free(ns->fullName);
    Tcl_Free((char *)ns);
}
/* tira o namespace dos caminhos (namespace path) dos outros */
static void tira_dos_paths(Namespace *raiz, Namespace *alvo) {
    for (int i = 0; i < raiz->nPath; i++) if (raiz->path[i] == alvo) {
        memmove(raiz->path + i, raiz->path + i + 1, (size_t)(raiz->nPath - i - 1) * sizeof(Namespace *));
        raiz->nPath--; i--;
    }
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&raiz->filhos, &hs); h; h = Tcl_NextHashEntry(&hs))
        tira_dos_paths(Tcl_GetHashValue(h), alvo);
}
void Tcl_DeleteNamespace(Tcl_Namespace *nsp) {
    Namespace *ns = (Namespace *)nsp;
    Interp *iPtr = ns->iPtr;
    Namespace *glob = iPtr->globalNs;
    /* os ensembles do namespace saem antes */
    while (ns->ensembles) {
        Ensemble *e = ns->ensembles;
        ns->ensembles = e->prox;
        e->prox = NULL;
        e->ns = NULL;
        if (e->cmd && !(e->cmd->flags & CMD_APAGANDO)) Tcl_DeleteCommandFromToken((Tcl_Interp *)iPtr, (Tcl_Command)e->cmd);
    }
    if (ns->refCount - (ns == glob) > 0) {
        /* há quadro ativo: some da árvore agora, esvazia quando o último quadro sair */
        ns->flags |= NS_MORRENDO;
        if (ns->parentPtr) {
            Tcl_HashEntry *h = Tcl_FindHashEntry(&ns->parentPtr->filhos, ns->name);
            if (h && Tcl_GetHashValue(h) == ns) Tcl_DeleteHashEntry(h);
        }
        ns->parentPtr = NULL;
        return;
    }
    if (ns->flags & NS_MORTO) return;
    ns->flags |= NS_MORRENDO | NS_MORTO;
    if (ns->parentPtr) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(&ns->parentPtr->filhos, ns->name);
        if (h && Tcl_GetHashValue(h) == ns) Tcl_DeleteHashEntry(h);
    }
    ns->parentPtr = NULL;
    ns_esvazia(ns);
    if (ns != glob) {
        tira_dos_paths(glob, ns);
        if (ns->refCount == 0) mos_tcl12i_ns_libera(ns);
    }
}
/* remoção do interpretador: o namespace global e os comandos ocultos */
void mos_tcl12i_ns_apaga_tudo(Interp *iPtr) {
    Tcl_DeleteNamespace((Tcl_Namespace *)iPtr->globalNs);
    for (;;) {
        Tcl_HashSearch hs;
        Tcl_HashEntry *h = Tcl_FirstHashEntry(&iPtr->ocultos, &hs);
        if (!h) break;
        Tcl_DeleteCommandFromToken((Tcl_Interp *)iPtr, (Tcl_Command)Tcl_GetHashValue(h));
    }
    Tcl_DeleteHashTable(&iPtr->ocultos);
    mos_tcl12i_var_tabela_apaga(iPtr, &iPtr->globalNs->vars, TCL_TRACE_UNSETS | TCL_INTERP_DESTROYED);
}

/* ================================================================ busca de comandos */
static Command *busca_tab(Namespace *ns, const char *nome) {
    if (!ns || (ns->flags & NS_MORTO)) return NULL;
    Tcl_HashEntry *h = Tcl_FindHashEntry(&ns->cmds, nome);
    return h ? (Command *)Tcl_GetHashValue(h) : NULL;
}
Command *mos_tcl12i_acha_cmd(Interp *iPtr, const char *nome, Namespace *ctx, int flags) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    if (!ctx) ctx = (flags & TCL_GLOBAL_ONLY) ? iPtr->globalNs : mos_tcl12i_ns_atual(iPtr);
    if (iPtr->resolvers || ctx->cmdResProc) {
        Tcl_Command r = NULL;
        int code = TCL_CONTINUE;
        for (Resolver *rs = iPtr->resolvers; rs && code == TCL_CONTINUE; rs = rs->prox)
            if (rs->cmdProc) code = rs->cmdProc(interp, nome, (Tcl_Namespace *)ctx, flags, &r);
        if (code == TCL_CONTINUE && ctx->cmdResProc) code = ctx->cmdResProc(interp, nome, (Tcl_Namespace *)ctx, flags, &r);
        if (code == TCL_OK) return (Command *)r;
        if (code == TCL_ERROR) return NULL;
    }
    if (strstr(nome, "::")) {
        Namespace *ns, *alt;
        const char *cauda;
        mos_tcl12i_ns_qual(iPtr, nome, ctx, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY), &ns, &alt, &cauda);
        if (!cauda) return NULL;
        Command *c = busca_tab(ns, cauda);
        if (!c) c = busca_tab(alt, cauda);
        return c;
    }
    Command *c = busca_tab(ctx, nome);
    if (c) return c;
    if (flags & TCL_NAMESPACE_ONLY) return NULL;
    for (int i = 0; i < ctx->nPath; i++) if ((c = busca_tab(ctx->path[i], nome))) return c;
    return busca_tab(iPtr->globalNs, nome);
}
Tcl_Command Tcl_FindCommand(Tcl_Interp *interp, const char *name, Tcl_Namespace *ctx, int flags) {
    Command *c = mos_tcl12i_acha_cmd(IP(interp), name, (Namespace *)ctx, flags);
    if (!c && (flags & TCL_LEAVE_ERR_MSG)) {
        Tcl_ResetResult(interp);
        mos_tcl12i_msg(interp, "unknown command \"%s\"", name);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "COMMAND", name, (char *)NULL);
    }
    return (Tcl_Command)c;
}
Tcl_Command Tcl_GetCommandFromObj(Tcl_Interp *interp, Tcl_Obj *obj) {
    return (Tcl_Command)mos_tcl12i_acha_cmd(IP(interp), Tcl_GetString(obj), NULL, 0);
}
static Command *original(Command *c) {
    while (c && c->real) c = c->real;
    return c;
}

/* ================================================================ criação de comandos */
static int invoca_string(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Command *c = cd;
    const char *pilha[20], **argv = pilha;
    if (objc + 1 > 20) argv = (const char **)Tcl_Alloc((unsigned)((objc + 1) * (int)sizeof(char *)));
    for (int i = 0; i < objc; i++) argv[i] = Tcl_GetString(objv[i]);
    argv[objc] = NULL;
    int code = c->proc(c->clientData, interp, objc, argv);
    if (argv != pilha) Tcl_Free((char *)argv);
    return code;
}
static int invoca_obj_compat(ClientData cd, Tcl_Interp *interp, int argc, const char *argv[]) {
    Command *c = cd;
    Tcl_Obj *pilha[20], **ov = pilha;
    if (argc > 20) ov = (Tcl_Obj **)Tcl_Alloc((unsigned)(argc * (int)sizeof(Tcl_Obj *)));
    for (int i = 0; i < argc; i++) { ov[i] = Tcl_NewStringObj(argv[i], -1); Tcl_IncrRefCount(ov[i]); }
    int code = c->objProc(c->objClientData, interp, argc, ov);
    /* o resultado volta como string, para quem chamou pela via antiga */
    Tcl_SetResult(interp, (char *)Tcl_GetString(Tcl_GetObjResult(interp)), TCL_VOLATILE);
    for (int i = 0; i < argc; i++) Tcl_DecrRefCount(ov[i]);
    if (ov != pilha) Tcl_Free((char *)ov);
    return code;
}
static Command *cria_cmd(Tcl_Interp *interp, const char *nome, Tcl_ObjCmdProc *objProc, ClientData objCd,
                         Tcl_CmdProc *proc, ClientData cd, Tcl_CmdDeleteProc *del) {
    Interp *iPtr = IP(interp);
    if (iPtr->flags & I_APAGADO) return NULL;
    Namespace *ns, *alt;
    const char *cauda;
    if (strstr(nome, "::")) {
        mos_tcl12i_ns_qual(iPtr, nome, NULL, NSQ_CRIA | TCL_NAMESPACE_ONLY, &ns, &alt, &cauda);
        if (!ns || !cauda || !*cauda) return NULL;
    } else {
        ns = iPtr->globalNs;
        cauda = nome;
    }
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&ns->cmds, cauda, &novo);
    ImportRef *refs = NULL;
    if (!novo) {
        /* substitui: os imports que apontavam para o velho passam para o novo */
        Command *velho = Tcl_GetHashValue(h);
        refs = velho->importRefs;
        velho->importRefs = NULL;
        Tcl_DeleteCommandFromToken(interp, (Tcl_Command)velho);
        h = Tcl_CreateHashEntry(&ns->cmds, cauda, &novo);
        if (!novo) {                            /* o deleteProc recriou o comando: fica o recriado */
            Command *outro = Tcl_GetHashValue(h);
            Tcl_DeleteCommandFromToken(interp, (Tcl_Command)outro);
            h = Tcl_CreateHashEntry(&ns->cmds, cauda, &novo);
        }
    }
    Command *c = (Command *)Tcl_Alloc(sizeof *c);
    memset(c, 0, sizeof *c);
    c->hPtr = h;
    c->nsPtr = ns;
    c->refCount = 1;
    if (objProc) {
        c->objProc = objProc; c->objClientData = objCd;
        c->proc = invoca_obj_compat; c->clientData = c;
    } else {
        c->objProc = invoca_string; c->objClientData = c;
        c->proc = proc; c->clientData = cd;
    }
    c->deleteProc = del;
    c->deleteData = objProc ? objCd : cd;
    c->importRefs = refs;
    for (ImportRef *r = refs; r; r = r->prox) r->importado->real = c;
    Tcl_SetHashValue(h, c);
    return c;
}
Tcl_Command Tcl_CreateObjCommand(Tcl_Interp *interp, const char *name, Tcl_ObjCmdProc *proc, ClientData cd,
                                 Tcl_CmdDeleteProc *del) {
    return (Tcl_Command)cria_cmd(interp, name, proc, cd, NULL, NULL, del);
}
Tcl_Command Tcl_CreateCommand(Tcl_Interp *interp, const char *name, Tcl_CmdProc *proc, ClientData cd,
                              Tcl_CmdDeleteProc *del) {
    return (Tcl_Command)cria_cmd(interp, name, NULL, NULL, proc, cd, del);
}

/* ================================================================ traces de comando */
static void chama_cmd_traces(Interp *iPtr, Command *c, const char *velho, const char *novo, int flags) {
    if (!c->traces || (c->flags & 8)) return;
    c->flags |= 8;                              /* trace de comando em curso */
    c->refCount++;
    Tcl_InterpState st = Tcl_SaveInterpState((Tcl_Interp *)iPtr, TCL_OK);
    for (CmdTrace *t = c->traces; t;) {
        CmdTrace *prox = t->prox;
        if (t->flags & flags & (TCL_TRACE_RENAME | TCL_TRACE_DELETE)) {
            int fl = flags;
            if (iPtr->flags & I_APAGADO) fl |= TCL_INTERP_DESTROYED;
            t->proc(t->cd, (Tcl_Interp *)iPtr, velho, novo, fl);
        }
        t = prox;
    }
    Tcl_RestoreInterpState((Tcl_Interp *)iPtr, st);
    c->flags &= ~8;
    c->refCount--;
}
int Tcl_TraceCommand(Tcl_Interp *interp, const char *name, int flags, Tcl_CommandTraceProc *proc, ClientData cd) {
    Command *c = (Command *)Tcl_FindCommand(interp, name, NULL, TCL_LEAVE_ERR_MSG);
    if (!c) return TCL_ERROR;
    CmdTrace *t = (CmdTrace *)Tcl_Alloc(sizeof *t);
    t->flags = flags & (TCL_TRACE_RENAME | TCL_TRACE_DELETE);
    t->proc = proc; t->cd = cd;
    t->prox = c->traces;
    c->traces = t;
    return TCL_OK;
}
void Tcl_UntraceCommand(Tcl_Interp *interp, const char *name, int flags, Tcl_CommandTraceProc *proc, ClientData cd) {
    Command *c = (Command *)Tcl_FindCommand(interp, name, NULL, 0);
    if (!c) return;
    flags &= TCL_TRACE_RENAME | TCL_TRACE_DELETE;
    for (CmdTrace **pp = &c->traces; *pp; pp = &(*pp)->prox) {
        CmdTrace *t = *pp;
        if (t->proc == proc && t->cd == cd && t->flags == flags) { *pp = t->prox; Tcl_Free((char *)t); return; }
    }
}
ClientData Tcl_CommandTraceInfo(Tcl_Interp *interp, const char *name, int flags, Tcl_CommandTraceProc *proc,
                                ClientData prev) {
    Command *c = (Command *)Tcl_FindCommand(interp, name, NULL, 0);
    if (!c) return NULL;
    CmdTrace *t = c->traces;
    if (prev) {
        for (; t; t = t->prox) if (t->proc == proc && t->cd == prev) { t = t->prox; break; }
    }
    for (; t; t = t->prox) if (t->proc == proc) return t->cd;
    return NULL;
}

/* ================================================================ remoção e informação */
void mos_tcl12i_cmd_libera(Command *c) {
    while (c->execTraces) {
        ExecCmdTrace *t = c->execTraces;
        c->execTraces = t->prox;
        if (t->script) Tcl_DecrRefCount(t->script);
        Tcl_Free((char *)t);
    }
    Tcl_Free((char *)c);
}
int Tcl_DeleteCommandFromToken(Tcl_Interp *interp, Tcl_Command tok) {
    Interp *iPtr = IP(interp);
    Command *c = (Command *)tok;
    if (c->flags & CMD_APAGANDO) {
        if (c->hPtr) { Tcl_DeleteHashEntry(c->hPtr); c->hPtr = NULL; }
        return 0;
    }
    c->flags |= CMD_APAGANDO;
    if (c->traces) {
        Tcl_Obj *nome = Tcl_NewObj();
        Tcl_IncrRefCount(nome);
        mos_tcl12i_nome_completo(c, nome);
        chama_cmd_traces(iPtr, c, Tcl_GetString(nome), NULL, TCL_TRACE_DELETE | TCL_TRACE_DESTROYED);
        Tcl_DecrRefCount(nome);
        while (c->traces) { CmdTrace *t = c->traces; c->traces = t->prox; Tcl_Free((char *)t); }
    }
    c->flags |= CMD_APAGADO;
    if (c->ens) {
        Ensemble *e = c->ens;
        c->ens = NULL;
        if (e->ns) for (Ensemble **pp = &e->ns->ensembles; *pp; pp = &(*pp)->prox) if (*pp == e) { *pp = e->prox; break; }
        if (e->subcmds) Tcl_DecrRefCount(e->subcmds);
        if (e->mapa) Tcl_DecrRefCount(e->mapa);
        if (e->unknown) Tcl_DecrRefCount(e->unknown);
        Tcl_Free((char *)e);
    }
    if (c->deleteProc) c->deleteProc(c->deleteData);
    /* os imports deste comando também saem */
    while (c->importRefs) {
        ImportRef *r = c->importRefs;
        c->importRefs = r->prox;
        Command *imp = r->importado;
        Tcl_Free((char *)r);
        imp->real = NULL;
        Tcl_DeleteCommandFromToken(interp, (Tcl_Command)imp);
    }
    if (c->real) {
        for (ImportRef **pp = &c->real->importRefs; *pp; pp = &(*pp)->prox)
            if ((*pp)->importado == c) { ImportRef *r = *pp; *pp = r->prox; Tcl_Free((char *)r); break; }
        c->real = NULL;
    }
    if (c->hPtr) { Tcl_DeleteHashEntry(c->hPtr); c->hPtr = NULL; }
    c->objProc = NULL;
    if (--c->refCount <= 0) mos_tcl12i_cmd_libera(c);
    return 0;
}
int Tcl_DeleteCommand(Tcl_Interp *interp, const char *name) {
    Command *c = mos_tcl12i_acha_cmd(IP(interp), name, NULL, 0);
    if (!c) return -1;
    return Tcl_DeleteCommandFromToken(interp, (Tcl_Command)c);
}
int Tcl_GetCommandInfoFromToken(Tcl_Command tok, Tcl_CmdInfo *info) {
    Command *c = (Command *)tok;
    if (!c) return 0;
    info->isNativeObjectProc = c->objProc != invoca_string;
    info->objProc = c->objProc;
    info->objClientData = c->objClientData;
    info->proc = c->proc;
    info->clientData = c->clientData;
    info->deleteProc = c->deleteProc;
    info->deleteData = c->deleteData;
    info->namespacePtr = (Tcl_Namespace *)c->nsPtr;
    return 1;
}
int Tcl_GetCommandInfo(Tcl_Interp *interp, const char *name, Tcl_CmdInfo *info) {
    return Tcl_GetCommandInfoFromToken((Tcl_Command)mos_tcl12i_acha_cmd(IP(interp), name, NULL, 0), info);
}
int Tcl_SetCommandInfoFromToken(Tcl_Command tok, const Tcl_CmdInfo *info) {
    Command *c = (Command *)tok;
    if (!c) return 0;
    c->proc = info->proc;
    c->clientData = info->clientData;
    if (!info->objProc) { c->objProc = invoca_string; c->objClientData = c; }
    else { c->objProc = info->objProc; c->objClientData = info->objClientData; }
    c->deleteProc = info->deleteProc;
    c->deleteData = info->deleteData;
    return 1;
}
int Tcl_SetCommandInfo(Tcl_Interp *interp, const char *name, const Tcl_CmdInfo *info) {
    return Tcl_SetCommandInfoFromToken((Tcl_Command)mos_tcl12i_acha_cmd(IP(interp), name, NULL, 0), info);
}
const char *Tcl_GetCommandName(Tcl_Interp *interp, Tcl_Command tok) {
    Command *c = (Command *)tok;
    if (!c || !c->hPtr) return "";
    Tcl_HashTable *t = (c->flags & CMD_OCULTO) ? &IP(interp)->ocultos : &c->nsPtr->cmds;
    return Tcl_GetHashKey(t, c->hPtr);
}
void mos_tcl12i_nome_completo(Command *c, Tcl_Obj *o) {
    if (!c || !c->hPtr) return;
    if (c->flags & CMD_OCULTO) { Tcl_AppendToObj(o, Tcl_GetHashKey(&c->nsPtr->iPtr->ocultos, c->hPtr), -1); return; }
    Tcl_AppendToObj(o, c->nsPtr->fullName, -1);
    if (c->nsPtr->parentPtr) Tcl_AppendToObj(o, "::", 2);
    Tcl_AppendToObj(o, Tcl_GetHashKey(&c->nsPtr->cmds, c->hPtr), -1);
}
void Tcl_GetCommandFullName(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj *o) {
    mos_tcl12i_nome_completo((Command *)tok, o);
}

/* ================================================================ rename */
int mos_tcl12i_renomeia(Tcl_Interp *interp, const char *velho, const char *novo) {
    Interp *iPtr = IP(interp);
    Command *c = mos_tcl12i_acha_cmd(iPtr, velho, NULL, 0);
    if (!c) {
        mos_tcl12i_msg(interp, "can't %s \"%s\": command doesn't exist", *novo ? "rename" : "delete", velho);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "COMMAND", velho, (char *)NULL);
        return TCL_ERROR;
    }
    if (!*novo) { Tcl_DeleteCommandFromToken(interp, (Tcl_Command)c); return TCL_OK; }
    Namespace *ns, *alt;
    const char *cauda;
    mos_tcl12i_ns_qual(iPtr, novo, NULL, NSQ_CRIA | TCL_NAMESPACE_ONLY, &ns, &alt, &cauda);
    if (!ns || !cauda || !*cauda) {
        mos_tcl12i_msg(interp, "can't rename to \"%s\": bad command name", novo);
        return TCL_ERROR;
    }
    if (Tcl_FindHashEntry(&ns->cmds, cauda)) {
        mos_tcl12i_msg(interp, "can't rename to \"%s\": command already exists", novo);
        return TCL_ERROR;
    }
    Tcl_Obj *nv = Tcl_NewObj(), *nn = Tcl_NewObj();
    Tcl_IncrRefCount(nv); Tcl_IncrRefCount(nn);
    mos_tcl12i_nome_completo(c, nv);
    int n;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&ns->cmds, cauda, &n);
    Tcl_SetHashValue(h, c);
    Tcl_DeleteHashEntry(c->hPtr);
    c->hPtr = h;
    c->nsPtr = ns;
    mos_tcl12i_nome_completo(c, nn);
    chama_cmd_traces(iPtr, c, Tcl_GetString(nv), Tcl_GetString(nn), TCL_TRACE_RENAME);
    Tcl_DecrRefCount(nv); Tcl_DecrRefCount(nn);
    Tcl_ResetResult(interp);
    return TCL_OK;
}

/* ================================================================ comandos ocultos */
int Tcl_HideCommand(Tcl_Interp *interp, const char *cmdName, const char *oculto) {
    Interp *iPtr = IP(interp);
    if (strstr(oculto, "::")) {
        mos_tcl12i_msg(interp, "cannot use namespace qualifiers in hidden command token (rename)");
        Tcl_SetErrorCode(interp, "TCL", "VALUE", "HIDDENTOKEN", (char *)NULL);
        return TCL_ERROR;
    }
    Command *c = (Command *)Tcl_FindCommand(interp, cmdName, NULL, TCL_LEAVE_ERR_MSG);
    if (!c) return TCL_ERROR;
    if (c->nsPtr != iPtr->globalNs) {
        mos_tcl12i_msg(interp, "can only hide global namespace commands (use rename then hide)");
        Tcl_SetErrorCode(interp, "TCL", "HIDE", "NON_GLOBAL", (char *)NULL);
        return TCL_ERROR;
    }
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&iPtr->ocultos, oculto, &novo);
    if (!novo) {
        mos_tcl12i_msg(interp, "hidden command named \"%s\" already exists", oculto);
        Tcl_SetErrorCode(interp, "TCL", "HIDE", "ALREADY_HIDDEN", (char *)NULL);
        return TCL_ERROR;
    }
    Tcl_DeleteHashEntry(c->hPtr);
    c->hPtr = h;
    c->flags |= CMD_OCULTO;
    Tcl_SetHashValue(h, c);
    return TCL_OK;
}
int Tcl_ExposeCommand(Tcl_Interp *interp, const char *oculto, const char *cmdName) {
    Interp *iPtr = IP(interp);
    if (strstr(cmdName, "::")) {
        mos_tcl12i_msg(interp, "cannot expose to a namespace (use expose to toplevel, then rename)");
        Tcl_SetErrorCode(interp, "TCL", "EXPOSE", "NON_GLOBAL", (char *)NULL);
        return TCL_ERROR;
    }
    Tcl_HashEntry *h = Tcl_FindHashEntry(&iPtr->ocultos, oculto);
    if (!h) {
        mos_tcl12i_msg(interp, "unknown hidden command \"%s\"", oculto);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "HIDDENTOKEN", oculto, (char *)NULL);
        return TCL_ERROR;
    }
    Command *c = Tcl_GetHashValue(h);
    if (c->nsPtr != iPtr->globalNs) {
        mos_tcl12i_msg(interp, "trying to expose a non-global command namespace command");
        return TCL_ERROR;
    }
    int novo;
    Tcl_HashEntry *n = Tcl_CreateHashEntry(&iPtr->globalNs->cmds, cmdName, &novo);
    if (!novo) {
        mos_tcl12i_msg(interp, "exposed command \"%s\" already exists", cmdName);
        Tcl_SetErrorCode(interp, "TCL", "EXPOSE", "COMMAND_EXISTS", cmdName, (char *)NULL);
        return TCL_ERROR;
    }
    Tcl_DeleteHashEntry(h);
    c->hPtr = n;
    c->flags &= ~CMD_OCULTO;
    Tcl_SetHashValue(n, c);
    return TCL_OK;
}

/* ================================================================ export / import */
static Namespace *ns_ou_atual(Tcl_Interp *interp, Tcl_Namespace *ns) {
    return ns ? (Namespace *)ns : mos_tcl12i_ns_atual(IP(interp));
}
int Tcl_Export(Tcl_Interp *interp, Tcl_Namespace *nsp, const char *pat, int reset) {
    Namespace *ns = ns_ou_atual(interp, nsp);
    if (reset) {
        for (int i = 0; i < ns->nExport; i++) Tcl_Free(ns->export[i]);
        ns->nExport = 0;
    }
    Namespace *ens, *alt;
    const char *simples;
    mos_tcl12i_ns_qual(IP(interp), pat, ns, TCL_NAMESPACE_ONLY, &ens, &alt, &simples);
    if (ens != ns || !simples || strcmp(pat, simples)) {
        mos_tcl12i_msg(interp, "invalid export pattern \"%s\": pattern can't specify a namespace", pat);
        Tcl_SetErrorCode(interp, "TCL", "EXPORT", "INVALID", (char *)NULL);
        return TCL_ERROR;
    }
    for (int i = 0; i < ns->nExport; i++) if (!strcmp(ns->export[i], simples)) return TCL_OK;
    if (ns->nExport == ns->capExport) {
        int nc = ns->capExport ? ns->capExport * 2 : 8;
        char **n = (char **)Tcl_Alloc((unsigned)(nc * (int)sizeof(char *)));
        if (ns->nExport) memcpy(n, ns->export, (size_t)ns->nExport * sizeof(char *));
        if (ns->export) Tcl_Free((char *)ns->export);
        ns->export = n;
        ns->capExport = nc;
    }
    ns->export[ns->nExport++] = dup_str(simples);
    return TCL_OK;
}
int Tcl_AppendExportList(Tcl_Interp *interp, Tcl_Namespace *nsp, Tcl_Obj *o) {
    Namespace *ns = ns_ou_atual(interp, nsp);
    for (int i = 0; i < ns->nExport; i++)
        if (Tcl_ListObjAppendElement(interp, o, Tcl_NewStringObj(ns->export[i], -1)) != TCL_OK) return TCL_ERROR;
    return TCL_OK;
}
static int exportado(Namespace *ns, const char *nome) {
    for (int i = 0; i < ns->nExport; i++) if (Tcl_StringMatch(nome, ns->export[i])) return 1;
    return 0;
}
static int invoca_importado(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Command *r = original((Command *)cd);
    if (!r || !r->objProc) {
        mos_tcl12i_msg(interp, "invalid command name \"%s\"", Tcl_GetString(objv[0]));
        return TCL_ERROR;
    }
    return r->objProc(r->objClientData, interp, objc, objv);
}
static int importa_um(Tcl_Interp *interp, Namespace *ns, Namespace *de, Command *alvo, const char *nome, int sobrescreve) {
    Tcl_HashEntry *h = Tcl_FindHashEntry(&ns->cmds, nome);
    if (h) {
        Command *ex = Tcl_GetHashValue(h);
        if (original(ex) == original(alvo)) return TCL_OK;     /* já importado */
        if (!sobrescreve) {
            mos_tcl12i_msg(interp, "can't import command \"%s\": already exists", nome);
            Tcl_SetErrorCode(interp, "TCL", "IMPORT", "OVERWRITE", (char *)NULL);
            return TCL_ERROR;
        }
    }
    /* não pode fechar um laço de imports */
    for (Command *k = alvo; k->real;) {
        k = k->real;
        if (k->nsPtr == ns) {
            Tcl_Obj *f = Tcl_NewObj();
            mos_tcl12i_nome_completo(alvo, f);
            mos_tcl12i_msg(interp, "import pattern \"%s\" would create a loop containing command \"%s\"",
                           nome, Tcl_GetString(f));
            Tcl_DecrRefCount(f);
            Tcl_SetErrorCode(interp, "TCL", "IMPORT", "LOOP", (char *)NULL);
            return TCL_ERROR;
        }
    }
    (void)de;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, ns->fullName, -1);
    if (ns->parentPtr) Tcl_DStringAppend(&ds, "::", 2);
    Tcl_DStringAppend(&ds, nome, -1);
    Command *imp = cria_cmd(interp, Tcl_DStringValue(&ds), invoca_importado, NULL, NULL, NULL, NULL);
    Tcl_DStringFree(&ds);
    if (!imp) return TCL_ERROR;
    imp->objClientData = imp;
    imp->deleteData = imp;
    imp->real = alvo;
    ImportRef *r = (ImportRef *)Tcl_Alloc(sizeof *r);
    r->importado = imp;
    r->prox = alvo->importRefs;
    alvo->importRefs = r;
    return TCL_OK;
}
int Tcl_Import(Tcl_Interp *interp, Tcl_Namespace *nsp, const char *pat, int sobrescreve) {
    Interp *iPtr = IP(interp);
    Namespace *ns = ns_ou_atual(interp, nsp);
    if (!*pat) {
        mos_tcl12i_msg(interp, "empty import pattern");
        Tcl_SetErrorCode(interp, "TCL", "IMPORT", "EMPTY", (char *)NULL);
        return TCL_ERROR;
    }
    Namespace *de, *alt;
    const char *simples;
    mos_tcl12i_ns_qual(iPtr, pat, ns, 0, &de, &alt, &simples);
    if (!de) de = alt;
    if (!de || !simples || simples == pat) {
        mos_tcl12i_msg(interp, "unknown namespace in import pattern \"%s\"", pat);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "NAMESPACE", pat, (char *)NULL);
        return TCL_ERROR;
    }
    if (de == ns) {
        if (!strcmp(simples, pat)) return TCL_OK;
        mos_tcl12i_msg(interp, "import pattern \"%s\" tries to import from namespace \"%s\" into itself", pat, ns->name);
        Tcl_SetErrorCode(interp, "TCL", "IMPORT", "SELF", (char *)NULL);
        return TCL_ERROR;
    }
    int literal = !strpbrk(simples, "*?[\\");
    if (literal) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(&de->cmds, simples);
        if (!h || !exportado(de, simples)) return TCL_OK;
        return importa_um(interp, ns, de, Tcl_GetHashValue(h), simples, sobrescreve);
    }
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&de->cmds, &hs); h; h = Tcl_NextHashEntry(&hs)) {
        const char *nome = Tcl_GetHashKey(&de->cmds, h);
        if (!Tcl_StringMatch(nome, simples) || !exportado(de, nome)) continue;
        if (importa_um(interp, ns, de, Tcl_GetHashValue(h), nome, sobrescreve) != TCL_OK) return TCL_ERROR;
    }
    return TCL_OK;
}
int Tcl_ForgetImport(Tcl_Interp *interp, Tcl_Namespace *nsp, const char *pat) {
    Interp *iPtr = IP(interp);
    Namespace *ns = ns_ou_atual(interp, nsp);
    Namespace *de, *alt;
    const char *simples;
    mos_tcl12i_ns_qual(iPtr, pat, ns, 0, &de, &alt, &simples);
    if (!de) de = alt;
    if (!de || !simples) {
        mos_tcl12i_msg(interp, "unknown namespace in namespace forget pattern \"%s\"", pat);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "NAMESPACE", pat, (char *)NULL);
        return TCL_ERROR;
    }
    int simplesmente = !strcmp(simples, pat);
    for (int mudou = 1; mudou;) {
        mudou = 0;
        Tcl_HashSearch hs;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&ns->cmds, &hs); h; h = Tcl_NextHashEntry(&hs)) {
            Command *c = Tcl_GetHashValue(h);
            const char *nome = Tcl_GetHashKey(&ns->cmds, h);
            if (!c->real || !Tcl_StringMatch(nome, simples)) continue;
            if (!simplesmente) {
                int vem = 0;
                for (Command *k = c->real; k; k = k->real) if (k->nsPtr == de) vem = 1;
                if (!vem) continue;
            }
            Tcl_DeleteCommandFromToken(interp, (Tcl_Command)c);
            mudou = 1;
            break;
        }
    }
    return TCL_OK;
}

/* ================================================================ unknown e resolvers */
Tcl_Obj *Tcl_GetNamespaceUnknownHandler(Tcl_Interp *interp, Tcl_Namespace *nsp) {
    Interp *iPtr = IP(interp);
    Namespace *ns = ns_ou_atual(interp, nsp);
    if (!ns->unknown && ns == iPtr->globalNs) {
        ns->unknown = Tcl_NewStringObj("::unknown", -1);
        Tcl_IncrRefCount(ns->unknown);
    }
    return ns->unknown;
}
int Tcl_SetNamespaceUnknownHandler(Tcl_Interp *interp, Tcl_Namespace *nsp, Tcl_Obj *h) {
    Namespace *ns = ns_ou_atual(interp, nsp);
    int n = 0;
    if (h) {
        Tcl_Obj **e;
        if (Tcl_ListObjGetElements(interp, h, &n, &e) != TCL_OK) return TCL_ERROR;
        Tcl_IncrRefCount(h);
    }
    if (ns->unknown) Tcl_DecrRefCount(ns->unknown);
    ns->unknown = NULL;
    if (h && n > 0) ns->unknown = h;
    else if (h) Tcl_DecrRefCount(h);
    return TCL_OK;
}
void Tcl_AddInterpResolvers(Tcl_Interp *interp, const char *name, Tcl_ResolveCmdProc *cmdProc,
                            Tcl_ResolveVarProc *varProc, Tcl_ResolveCompiledVarProc *compProc) {
    Interp *iPtr = IP(interp);
    for (Resolver *r = iPtr->resolvers; r; r = r->prox)
        if (!strcmp(r->nome, name)) { r->cmdProc = cmdProc; r->varProc = varProc; r->compProc = compProc; return; }
    Resolver *r = (Resolver *)Tcl_Alloc(sizeof *r);
    r->nome = dup_str(name);
    r->cmdProc = cmdProc; r->varProc = varProc; r->compProc = compProc;
    r->prox = iPtr->resolvers;
    iPtr->resolvers = r;
}
int Tcl_GetInterpResolvers(Tcl_Interp *interp, const char *name, Tcl_ResolverInfo *info) {
    for (Resolver *r = IP(interp)->resolvers; r; r = r->prox)
        if (!strcmp(r->nome, name)) {
            info->cmdResProc = r->cmdProc; info->varResProc = r->varProc; info->compiledVarResProc = r->compProc;
            return 1;
        }
    return 0;
}
int Tcl_RemoveInterpResolvers(Tcl_Interp *interp, const char *name) {
    for (Resolver **pp = &IP(interp)->resolvers; *pp; pp = &(*pp)->prox)
        if (!strcmp((*pp)->nome, name)) {
            Resolver *r = *pp;
            *pp = r->prox;
            Tcl_Free(r->nome);
            Tcl_Free((char *)r);
            return 1;
        }
    return 0;
}
void Tcl_SetNamespaceResolvers(Tcl_Namespace *nsp, Tcl_ResolveCmdProc *cmdProc, Tcl_ResolveVarProc *varProc,
                               Tcl_ResolveCompiledVarProc *compProc) {
    Namespace *ns = (Namespace *)nsp;
    ns->cmdResProc = cmdProc; ns->varResProc = varProc; ns->compResProc = compProc;
}
int Tcl_GetNamespaceResolvers(Tcl_Namespace *nsp, Tcl_ResolverInfo *info) {
    Namespace *ns = (Namespace *)nsp;
    info->cmdResProc = ns->cmdResProc; info->varResProc = ns->varResProc; info->compiledVarResProc = ns->compResProc;
    return ns->cmdResProc || ns->varResProc || ns->compResProc;
}

/* ================================================================ ensembles */
static int ens_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* nomes dos subcomandos (ordenados) e, para cada um, o alvo */
typedef struct { int n; char **nomes; } Subs;
static void subs_monta(Ensemble *e, Subs *s) {
    s->n = 0; s->nomes = NULL;
    int cap = 0;
    if (e->subcmds) {
        int n;
        Tcl_Obj **v;
        Tcl_ListObjGetElements(NULL, e->subcmds, &n, &v);
        s->nomes = (char **)Tcl_Alloc((unsigned)((n + 1) * (int)sizeof(char *)));
        for (int i = 0; i < n; i++) s->nomes[s->n++] = Tcl_GetString(v[i]);
    } else if (e->mapa) {
        int n;
        Tcl_Obj **v;
        Tcl_ListObjGetElements(NULL, e->mapa, &n, &v);
        s->nomes = (char **)Tcl_Alloc((unsigned)((n / 2 + 1) * (int)sizeof(char *)));
        for (int i = 0; i + 1 < n; i += 2) s->nomes[s->n++] = Tcl_GetString(v[i]);
    } else if (e->ns) {
        Tcl_HashSearch hs;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->ns->cmds, &hs); h; h = Tcl_NextHashEntry(&hs)) {
            char *nome = Tcl_GetHashKey(&e->ns->cmds, h);
            if (!exportado(e->ns, nome)) continue;
            if (s->n == cap) {
                cap = cap ? cap * 2 : 16;
                char **nv = (char **)Tcl_Alloc((unsigned)(cap * (int)sizeof(char *)));
                if (s->n) memcpy(nv, s->nomes, (size_t)s->n * sizeof(char *));
                if (s->nomes) Tcl_Free((char *)s->nomes);
                s->nomes = nv;
            }
            s->nomes[s->n++] = nome;
        }
    }
    if (s->n > 1) qsort(s->nomes, (size_t)s->n, sizeof(char *), ens_cmp);
}
static void subs_livra(Subs *s) { if (s->nomes) Tcl_Free((char *)s->nomes); }
/* o alvo de um subcomando: do -map ou ns::nome */
static Tcl_Obj *ens_alvo(Ensemble *e, const char *nome) {
    if (e->mapa) {
        int n;
        Tcl_Obj **v;
        Tcl_ListObjGetElements(NULL, e->mapa, &n, &v);
        for (int i = n - 2; i >= 0; i -= 2) if (!strcmp(Tcl_GetString(v[i]), nome)) return v[i + 1];
    }
    Tcl_Obj *o = Tcl_NewStringObj(e->ns ? e->ns->fullName : "::", -1);
    if (e->ns && e->ns->parentPtr) Tcl_AppendToObj(o, "::", 2);
    Tcl_AppendToObj(o, nome, -1);
    return o;
}
int mos_tcl12i_ensemble_invoca(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Interp *iPtr = IP(interp);
    Ensemble *e = cd;
    if (!e->ns || (e->ns->flags & NS_MORRENDO)) {
        mos_tcl12i_msg(interp, "ensemble activated for deleted namespace");
        Tcl_SetErrorCode(interp, "TCL", "ENSEMBLE", "DELETED", (char *)NULL);
        return TCL_ERROR;
    }
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "subcommand ?argument ...?");
        return TCL_ERROR;
    }
    for (int tentativa = 0; tentativa < 2; tentativa++) {
        Subs s;
        subs_monta(e, &s);
        const char *pedido = Tcl_GetString(objv[1]);
        const char *achou = NULL;
        for (int i = 0; i < s.n; i++) if (!strcmp(s.nomes[i], pedido)) { achou = s.nomes[i]; break; }
        if (!achou && (e->flags & TCL_ENSEMBLE_PREFIX) && *pedido) {
            size_t n = strlen(pedido);
            int amb = 0;
            for (int i = 0; i < s.n; i++) if (!strncmp(s.nomes[i], pedido, n)) { if (achou) amb = 1; achou = s.nomes[i]; }
            if (amb) achou = NULL;
        }
        if (achou) {
            Tcl_Obj *alvo = ens_alvo(e, achou);
            Tcl_IncrRefCount(alvo);
            subs_livra(&s);
            int na;
            Tcl_Obj **av;
            if (Tcl_ListObjGetElements(interp, alvo, &na, &av) != TCL_OK || na == 0) { Tcl_DecrRefCount(alvo); return TCL_ERROR; }
            int nn = na + objc - 2;
            Tcl_Obj **nv = (Tcl_Obj **)Tcl_Alloc((unsigned)(nn * (int)sizeof(Tcl_Obj *)));
            for (int i = 0; i < na; i++) { nv[i] = av[i]; Tcl_IncrRefCount(nv[i]); }
            for (int i = 2; i < objc; i++) { nv[na + i - 2] = objv[i]; Tcl_IncrRefCount(objv[i]); }
            /* reescrita do ensemble: o Tcl_WrongNumArgs do subcomando mostra "ens sub" */
            Tcl_Obj *const *oOrig = iPtr->ens.orig, *const *oNovo = iPtr->ens.novo;
            int oRem = iPtr->ens.removidos, oIns = iPtr->ens.inseridos;
            if (oOrig && objv == oNovo && oIns <= 2) {
                iPtr->ens.removidos = oRem + 2 - oIns;
            } else {
                iPtr->ens.orig = objv;
                iPtr->ens.removidos = 2;
            }
            iPtr->ens.inseridos = na;
            iPtr->ens.novo = nv;
            int code = mos_tcl12i_invoca(interp, nn, nv, NULL, 0, 0);
            iPtr->ens.orig = oOrig; iPtr->ens.novo = oNovo; iPtr->ens.removidos = oRem; iPtr->ens.inseridos = oIns;
            for (int i = 0; i < nn; i++) Tcl_DecrRefCount(nv[i]);
            Tcl_Free((char *)nv);
            Tcl_DecrRefCount(alvo);
            return code;
        }
        if (e->unknown && tentativa == 0) {
            /* handler: unknown ensemble sub args... → lista com o comando a usar (vazia = tentar de novo) */
            subs_livra(&s);
            Tcl_Obj *cmd = Tcl_DuplicateObj(e->unknown);
            Tcl_IncrRefCount(cmd);
            Tcl_ListObjAppendElement(NULL, cmd, objv[0]);
            for (int i = 1; i < objc; i++) Tcl_ListObjAppendElement(NULL, cmd, objv[i]);
            int code = Tcl_EvalObjEx(interp, cmd, 0);
            Tcl_DecrRefCount(cmd);
            if (code != TCL_OK) {
                if (code == TCL_ERROR) Tcl_AddErrorInfo(interp, "\n    (ensemble unknown subcommand handler)");
                return code;
            }
            Tcl_Obj *r = Tcl_GetObjResult(interp);
            int nr;
            Tcl_Obj **rv;
            if (Tcl_ListObjGetElements(NULL, r, &nr, &rv) != TCL_OK) {
                mos_tcl12i_msg(interp, "unknown subcommand handler returned bad value: %s", Tcl_GetString(r));
                return TCL_ERROR;
            }
            if (nr == 0) continue;
            Tcl_Obj *novo = Tcl_NewListObj(nr, rv);
            for (int i = 2; i < objc; i++) Tcl_ListObjAppendElement(NULL, novo, objv[i]);
            Tcl_IncrRefCount(novo);
            Tcl_ResetResult(interp);
            code = Tcl_EvalObjEx(interp, novo, 0);
            Tcl_DecrRefCount(novo);
            return code;
        }
        Tcl_Obj *m = Tcl_NewObj();
        Tcl_AppendStringsToObj(m, "unknown or ambiguous subcommand \"", pedido, "\": must be ", (char *)NULL);
        for (int i = 0; i < s.n; i++) {
            if (i) Tcl_AppendToObj(m, i == s.n - 1 ? ", or " : ", ", -1);
            Tcl_AppendToObj(m, s.nomes[i], -1);
        }
        subs_livra(&s);
        Tcl_SetObjResult(interp, m);
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "SUBCOMMAND", pedido, (char *)NULL);
        return TCL_ERROR;
    }
    return TCL_ERROR;
}
Tcl_Command Tcl_CreateEnsemble(Tcl_Interp *interp, const char *name, Tcl_Namespace *nsp, int flags) {
    Namespace *ns = ns_ou_atual(interp, nsp);
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    if (!(name[0] == ':' && name[1] == ':')) {
        Tcl_DStringAppend(&ds, ns->fullName, -1);
        if (ns->parentPtr) Tcl_DStringAppend(&ds, "::", 2);
    }
    Tcl_DStringAppend(&ds, name, -1);
    Ensemble *e = (Ensemble *)Tcl_Alloc(sizeof *e);
    memset(e, 0, sizeof *e);
    e->ns = ns;
    e->flags = flags;
    Command *c = cria_cmd(interp, Tcl_DStringValue(&ds), mos_tcl12i_ensemble_invoca, e, NULL, NULL, NULL);
    Tcl_DStringFree(&ds);
    if (!c) { Tcl_Free((char *)e); return NULL; }
    c->deleteData = NULL;
    c->ens = e;
    e->cmd = c;
    e->prox = ns->ensembles;
    ns->ensembles = e;
    return (Tcl_Command)c;
}
static Ensemble *ens_de(Tcl_Interp *interp, Tcl_Command tok) {
    Command *c = original((Command *)tok);
    if (!c || !c->ens) {
        if (interp) {
            mos_tcl12i_msg(interp, "command is not an ensemble");
            Tcl_SetErrorCode(interp, "TCL", "ENSEMBLE", "NOT_ENSEMBLE", (char *)NULL);
        }
        return NULL;
    }
    return c->ens;
}
Tcl_Command Tcl_FindEnsemble(Tcl_Interp *interp, Tcl_Obj *nome, int flags) {
    Command *c = (Command *)Tcl_GetCommandFromObj(interp, nome);
    if (!c) {
        if (flags & TCL_LEAVE_ERR_MSG) {
            mos_tcl12i_msg(interp, "unknown command \"%s\"", Tcl_GetString(nome));
            Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "COMMAND", Tcl_GetString(nome), (char *)NULL);
        }
        return NULL;
    }
    Command *o = original(c);
    if (!o->ens) {
        if (flags & TCL_LEAVE_ERR_MSG) {
            mos_tcl12i_msg(interp, "\"%s\" is not an ensemble command", Tcl_GetString(nome));
            Tcl_SetErrorCode(interp, "TCL", "ENSEMBLE", "NOT_ENSEMBLE", Tcl_GetString(nome), (char *)NULL);
        }
        return NULL;
    }
    return (Tcl_Command)c;
}
int Tcl_IsEnsemble(Tcl_Command tok) {
    Command *c = original((Command *)tok);
    return c && c->ens != NULL;
}
int Tcl_GetEnsembleFlags(Tcl_Interp *interp, Tcl_Command tok, int *flags) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    *flags = e->flags;
    return TCL_OK;
}
int Tcl_SetEnsembleFlags(Tcl_Interp *interp, Tcl_Command tok, int flags) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    e->flags = flags;
    return TCL_OK;
}
static int troca_obj(Tcl_Obj **campo, Tcl_Obj *novo) {
    if (novo) Tcl_IncrRefCount(novo);
    if (*campo) Tcl_DecrRefCount(*campo);
    *campo = novo;
    return TCL_OK;
}
int Tcl_GetEnsembleSubcommandList(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj **out) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    *out = e->subcmds;
    return TCL_OK;
}
int Tcl_SetEnsembleSubcommandList(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj *l) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    if (l) {
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, l, &n, &v) != TCL_OK) return TCL_ERROR;
        if (n == 0) l = NULL;
    }
    return troca_obj(&e->subcmds, l);
}
int Tcl_GetEnsembleMappingDict(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj **out) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    *out = e->mapa;
    return TCL_OK;
}
int Tcl_SetEnsembleMappingDict(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj *d) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    if (d) {
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(NULL, d, &n, &v) != TCL_OK || (n & 1)) {
            mos_tcl12i_msg(interp, "missing value to go with key");
            Tcl_SetErrorCode(interp, "TCL", "VALUE", "DICTIONARY", (char *)NULL);
            return TCL_ERROR;
        }
        for (int i = 1; i < n; i += 2) {
            int k;
            Tcl_Obj **kv;
            if (Tcl_ListObjGetElements(NULL, v[i], &k, &kv) != TCL_OK || k == 0) {
                mos_tcl12i_msg(interp, "ensemble target is not a fully-qualified command");
                Tcl_SetErrorCode(interp, "TCL", "ENSEMBLE", "UNQUALIFIED_TARGET", (char *)NULL);
                return TCL_ERROR;
            }
        }
        if (n == 0) d = NULL;
    }
    return troca_obj(&e->mapa, d);
}
int Tcl_GetEnsembleUnknownHandler(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj **out) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    *out = e->unknown;
    return TCL_OK;
}
int Tcl_SetEnsembleUnknownHandler(Tcl_Interp *interp, Tcl_Command tok, Tcl_Obj *l) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    if (l) {
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, l, &n, &v) != TCL_OK) return TCL_ERROR;
        if (n == 0) l = NULL;
    }
    return troca_obj(&e->unknown, l);
}
int Tcl_GetEnsembleNamespace(Tcl_Interp *interp, Tcl_Command tok, Tcl_Namespace **out) {
    Ensemble *e = ens_de(interp, tok);
    if (!e) return TCL_ERROR;
    *out = (Tcl_Namespace *)e->ns;
    return TCL_OK;
}

/* ================================================================ comando namespace */
static Tcl_Obj *nome_ns(Namespace *ns) { return Tcl_NewStringObj(ns->fullName, -1); }
static Namespace *pega_ns(Tcl_Interp *interp, Tcl_Obj *o, const char *ctx) {
    Namespace *ns = (Namespace *)Tcl_FindNamespace(interp, Tcl_GetString(o), NULL, 0);
    if (!ns) {
        if (ctx) mos_tcl12i_msg(interp, "unknown namespace \"%s\" in namespace %s command", Tcl_GetString(o), ctx);
        else mos_tcl12i_msg(interp, "unknown namespace \"%s\"", Tcl_GetString(o));
        Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "NAMESPACE", Tcl_GetString(o), (char *)NULL);
    }
    return ns;
}
/* namespace eval / inscope: avalia num quadro do namespace */
static int avalia_em(Tcl_Interp *interp, Namespace *ns, Tcl_Obj *script, int objc, Tcl_Obj *const objv[],
                     const char *rotulo) {
    Tcl_CallFrame quadro;
    if (Tcl_PushCallFrame(interp, &quadro, (Tcl_Namespace *)ns, 0) != TCL_OK) return TCL_ERROR;
    CallFrame *f = (CallFrame *)&quadro;
    f->objc = objc;
    f->objv = objv;
    int code = Tcl_EvalObjEx(interp, script, 0);
    if (code == TCL_ERROR) {
        int n = (int)strlen(ns->fullName);
        Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (in namespace %s \"%.*s%s\" script line %d)", rotulo,
                                                       n > 50 ? 50 : n, ns->fullName, n > 50 ? "..." : "",
                                                       IP(interp)->errorLine));
    }
    Tcl_PopCallFrame(interp);
    return code;
}
static int ns_ensemble(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Interp *iPtr = IP(interp);
    static const char *const subs[] = {"configure", "create", "exists", NULL};
    static const char *const opts[] = {"-command", "-map", "-namespace", "-prefixes", "-subcommands", "-unknown", NULL};
    int sub;
    if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "subcommand ?arg ...?"); return TCL_ERROR; }
    if (mos_tcl12i_indice(interp, objv[2], subs, "subcommand", &sub) != TCL_OK) return TCL_ERROR;
    Namespace *atual = mos_tcl12i_ns_atual(iPtr);
    if (sub == 1) {   /* create */
        Tcl_Obj *nome = NULL, *mapa = NULL, *lista = NULL, *unk = NULL;
        int prefixo = 1;
        if (!(objc & 1)) { Tcl_WrongNumArgs(interp, 3, objv, "?option value ...?"); return TCL_ERROR; }
        for (int i = 3; i < objc; i += 2) {
            int o;
            if (mos_tcl12i_indice(interp, objv[i], opts, "option", &o) != TCL_OK) return TCL_ERROR;
            switch (o) {
            case 0: nome = objv[i + 1]; break;
            case 1: mapa = objv[i + 1]; break;
            case 2: mos_tcl12i_msg(interp, "option -namespace is read-only"); return TCL_ERROR;
            case 3: if (Tcl_GetBooleanFromObj(interp, objv[i + 1], &prefixo) != TCL_OK) return TCL_ERROR; break;
            case 4: lista = objv[i + 1]; break;
            case 5: unk = objv[i + 1]; break;
            }
        }
        const char *n = nome ? Tcl_GetString(nome) : atual->fullName;
        Tcl_Command c = Tcl_CreateEnsemble(interp, n, (Tcl_Namespace *)atual, prefixo ? TCL_ENSEMBLE_PREFIX : 0);
        if (!c) { mos_tcl12i_msg(interp, "can't create ensemble \"%s\"", n); return TCL_ERROR; }
        if ((lista && Tcl_SetEnsembleSubcommandList(interp, c, lista) != TCL_OK) ||
            (mapa && Tcl_SetEnsembleMappingDict(interp, c, mapa) != TCL_OK) ||
            (unk && Tcl_SetEnsembleUnknownHandler(interp, c, unk) != TCL_OK)) {
            Tcl_DeleteCommandFromToken(interp, c);
            return TCL_ERROR;
        }
        Tcl_Obj *r = Tcl_NewObj();
        mos_tcl12i_nome_completo((Command *)c, r);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    if (objc < 4) { Tcl_WrongNumArgs(interp, 3, objv, sub == 2 ? "cmdname" : "cmdname ?opt? ?value? ..."); return TCL_ERROR; }
    if (sub == 2) {   /* exists */
        if (objc != 4) { Tcl_WrongNumArgs(interp, 3, objv, "cmdname"); return TCL_ERROR; }
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_FindEnsemble(interp, objv[3], 0) != NULL));
        return TCL_OK;
    }
    Tcl_Command c = Tcl_FindEnsemble(interp, objv[3], TCL_LEAVE_ERR_MSG);
    if (!c) return TCL_ERROR;
    Ensemble *e = ens_de(interp, c);
    if (objc == 4) {   /* todas as opções */
        Tcl_Obj *r = Tcl_NewObj();
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("-map", -1));
        Tcl_ListObjAppendElement(NULL, r, e->mapa ? e->mapa : Tcl_NewObj());
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("-namespace", -1));
        Tcl_ListObjAppendElement(NULL, r, e->ns ? nome_ns(e->ns) : Tcl_NewObj());
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("-prefixes", -1));
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewBooleanObj((e->flags & TCL_ENSEMBLE_PREFIX) != 0));
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("-subcommands", -1));
        Tcl_ListObjAppendElement(NULL, r, e->subcmds ? e->subcmds : Tcl_NewObj());
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("-unknown", -1));
        Tcl_ListObjAppendElement(NULL, r, e->unknown ? e->unknown : Tcl_NewObj());
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    if (objc == 5) {   /* uma opção */
        int o;
        if (mos_tcl12i_indice(interp, objv[4], opts + 1, "option", &o) != TCL_OK) return TCL_ERROR;
        Tcl_Obj *r = NULL;
        switch (o) {
        case 0: r = e->mapa; break;
        case 1: r = e->ns ? nome_ns(e->ns) : NULL; break;
        case 2: r = Tcl_NewBooleanObj((e->flags & TCL_ENSEMBLE_PREFIX) != 0); break;
        case 3: r = e->subcmds; break;
        case 4: r = e->unknown; break;
        }
        Tcl_SetObjResult(interp, r ? r : Tcl_NewObj());
        return TCL_OK;
    }
    if (!(objc & 1)) { Tcl_WrongNumArgs(interp, 4, objv, "?opt value ...?"); return TCL_ERROR; }
    for (int i = 4; i < objc; i += 2) {
        int o, b;
        if (mos_tcl12i_indice(interp, objv[i], opts + 1, "option", &o) != TCL_OK) return TCL_ERROR;
        int r = TCL_OK;
        switch (o) {
        case 0: r = Tcl_SetEnsembleMappingDict(interp, c, objv[i + 1]); break;
        case 1: mos_tcl12i_msg(interp, "option -namespace is read-only"); return TCL_ERROR;
        case 2:
            if (Tcl_GetBooleanFromObj(interp, objv[i + 1], &b) != TCL_OK) return TCL_ERROR;
            e->flags = b ? (e->flags | TCL_ENSEMBLE_PREFIX) : (e->flags & ~TCL_ENSEMBLE_PREFIX);
            break;
        case 3: r = Tcl_SetEnsembleSubcommandList(interp, c, objv[i + 1]); break;
        case 4: r = Tcl_SetEnsembleUnknownHandler(interp, c, objv[i + 1]); break;
        }
        if (r != TCL_OK) return r;
    }
    Tcl_ResetResult(interp);
    return TCL_OK;
}
/* último "::" de um nome */
static const char *ultimo_sep(const char *s) {
    const char *p = s + strlen(s), *r = NULL;
    while (p > s) {
        p--;
        if (*p == ':' && p > s && p[-1] == ':') { r = p - 1; while (r > s && r[-1] == ':') r--; break; }
    }
    return r;
}
int mos_tcl12i_ns_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Interp *iPtr = IP(interp);
    static const char *const subs[] = {"children", "code", "current", "delete", "ensemble", "eval", "exists",
        "export", "forget", "import", "inscope", "origin", "parent", "path", "qualifiers", "tail", "unknown",
        "upvar", "which", NULL};
    enum { CHILDREN, CODE, CURRENT, DELETE, ENSEMBLE, EVAL, EXISTS, EXPORT, FORGET, IMPORT, INSCOPE, ORIGIN,
           PARENT, PATH, QUALIFIERS, TAIL, UNKNOWN, UPVAR, WHICH };
    int sub;
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "subcommand ?arg ...?"); return TCL_ERROR; }
    if (mos_tcl12i_indice(interp, objv[1], subs, "option", &sub) != TCL_OK) return TCL_ERROR;
    Namespace *atual = mos_tcl12i_ns_atual(iPtr);
    switch (sub) {
    case CHILDREN: {
        if (objc > 4) { Tcl_WrongNumArgs(interp, 2, objv, "?name? ?pattern?"); return TCL_ERROR; }
        Namespace *ns = atual;
        if (objc >= 3 && !(ns = pega_ns(interp, objv[2], NULL))) return TCL_ERROR;
        Tcl_DString pat;
        Tcl_DStringInit(&pat);
        if (objc == 4) {
            const char *p = Tcl_GetString(objv[3]);
            if (!(p[0] == ':' && p[1] == ':')) {
                Tcl_DStringAppend(&pat, ns->fullName, -1);
                if (ns->parentPtr) Tcl_DStringAppend(&pat, "::", 2);
            }
            Tcl_DStringAppend(&pat, p, -1);
        }
        Tcl_Obj *r = Tcl_NewObj();
        Tcl_HashSearch hs;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&ns->filhos, &hs); h; h = Tcl_NextHashEntry(&hs)) {
            Namespace *f = Tcl_GetHashValue(h);
            if (objc == 4 && !Tcl_StringMatch(f->fullName, Tcl_DStringValue(&pat))) continue;
            Tcl_ListObjAppendElement(NULL, r, nome_ns(f));
        }
        Tcl_DStringFree(&pat);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case CODE: {
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "arg"); return TCL_ERROR; }
        const char *s = Tcl_GetString(objv[2]);
        if (!strncmp(s, "::namespace inscope ", 20)) { Tcl_SetObjResult(interp, objv[2]); return TCL_OK; }
        Tcl_Obj *r = Tcl_NewObj();
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("::namespace", -1));
        Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj("inscope", -1));
        Tcl_ListObjAppendElement(NULL, r, nome_ns(atual));
        Tcl_ListObjAppendElement(NULL, r, objv[2]);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case CURRENT:
        if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, NULL); return TCL_ERROR; }
        Tcl_SetObjResult(interp, nome_ns(atual));
        return TCL_OK;
    case DELETE: {
        for (int i = 2; i < objc; i++) if (!pega_ns(interp, objv[i], "delete")) return TCL_ERROR;
        for (int i = 2; i < objc; i++) {
            Tcl_Namespace *ns = Tcl_FindNamespace(interp, Tcl_GetString(objv[i]), NULL, 0);
            if (ns) Tcl_DeleteNamespace(ns);
        }
        return TCL_OK;
    }
    case ENSEMBLE:
        return ns_ensemble(interp, objc, objv);
    case EVAL: {
        if (objc < 4) { Tcl_WrongNumArgs(interp, 2, objv, "name arg ?arg...?"); return TCL_ERROR; }
        Namespace *ns = (Namespace *)Tcl_FindNamespace(interp, Tcl_GetString(objv[2]), NULL, 0);
        if (!ns) {
            ns = (Namespace *)Tcl_CreateNamespace(interp, Tcl_GetString(objv[2]), NULL, NULL);
            if (!ns) return TCL_ERROR;
        }
        Tcl_Obj *script = objc == 4 ? objv[3] : Tcl_ConcatObj(objc - 3, objv + 3);
        Tcl_IncrRefCount(script);
        int code = avalia_em(interp, ns, script, objc, objv, "eval");
        Tcl_DecrRefCount(script);
        return code;
    }
    case EXISTS:
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "name"); return TCL_ERROR; }
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_FindNamespace(interp, Tcl_GetString(objv[2]), NULL, 0) != NULL));
        return TCL_OK;
    case EXPORT: {
        if (objc == 2) {
            Tcl_Obj *r = Tcl_NewObj();
            Tcl_AppendExportList(interp, (Tcl_Namespace *)atual, r);
            Tcl_SetObjResult(interp, r);
            return TCL_OK;
        }
        int i = 2, limpa = 0;
        if (!strcmp(Tcl_GetString(objv[2]), "-clear")) { limpa = 1; i++; }
        if (limpa && i == objc) {
            for (int k = 0; k < atual->nExport; k++) Tcl_Free(atual->export[k]);
            atual->nExport = 0;
        }
        for (; i < objc; i++) {
            if (Tcl_Export(interp, (Tcl_Namespace *)atual, Tcl_GetString(objv[i]), limpa) != TCL_OK) return TCL_ERROR;
            limpa = 0;
        }
        return TCL_OK;
    }
    case FORGET:
        for (int i = 2; i < objc; i++)
            if (Tcl_ForgetImport(interp, NULL, Tcl_GetString(objv[i])) != TCL_OK) return TCL_ERROR;
        return TCL_OK;
    case IMPORT: {
        if (objc == 2) {
            Tcl_Obj *r = Tcl_NewObj();
            Tcl_HashSearch hs;
            for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&atual->cmds, &hs); h; h = Tcl_NextHashEntry(&hs))
                if (((Command *)Tcl_GetHashValue(h))->real)
                    Tcl_ListObjAppendElement(NULL, r, Tcl_NewStringObj(Tcl_GetHashKey(&atual->cmds, h), -1));
            Tcl_SetObjResult(interp, r);
            return TCL_OK;
        }
        int i = 2, forca = 0;
        if (!strcmp(Tcl_GetString(objv[2]), "-force")) { forca = 1; i++; }
        for (; i < objc; i++)
            if (Tcl_Import(interp, NULL, Tcl_GetString(objv[i]), forca) != TCL_OK) return TCL_ERROR;
        return TCL_OK;
    }
    case INSCOPE: {
        if (objc < 4) { Tcl_WrongNumArgs(interp, 2, objv, "name arg ?arg...?"); return TCL_ERROR; }
        Namespace *ns = pega_ns(interp, objv[2], "inscope");
        if (!ns) return TCL_ERROR;
        Tcl_Obj *script;
        if (objc == 4) script = objv[3];
        else {
            script = Tcl_DuplicateObj(objv[3]);
            for (int i = 4; i < objc; i++) {
                Tcl_Obj *l = Tcl_NewListObj(1, &objv[i]);
                Tcl_AppendToObj(script, " ", 1);
                Tcl_AppendObjToObj(script, l);
                Tcl_DecrRefCount(l);
            }
        }
        Tcl_IncrRefCount(script);
        int code = avalia_em(interp, ns, script, objc, objv, "inscope");
        Tcl_DecrRefCount(script);
        return code;
    }
    case ORIGIN: {
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "name"); return TCL_ERROR; }
        Command *c = (Command *)Tcl_GetCommandFromObj(interp, objv[2]);
        if (!c) {
            mos_tcl12i_msg(interp, "invalid command name \"%s\"", Tcl_GetString(objv[2]));
            Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "COMMAND", Tcl_GetString(objv[2]), (char *)NULL);
            return TCL_ERROR;
        }
        Tcl_Obj *r = Tcl_NewObj();
        mos_tcl12i_nome_completo(original(c), r);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case PARENT: {
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?name?"); return TCL_ERROR; }
        Namespace *ns = atual;
        if (objc == 3 && !(ns = pega_ns(interp, objv[2], NULL))) return TCL_ERROR;
        Tcl_SetObjResult(interp, ns->parentPtr ? nome_ns(ns->parentPtr) : Tcl_NewObj());
        return TCL_OK;
    }
    case PATH: {
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?pathList?"); return TCL_ERROR; }
        if (objc == 2) {
            Tcl_Obj *r = Tcl_NewObj();
            for (int i = 0; i < atual->nPath; i++) Tcl_ListObjAppendElement(NULL, r, nome_ns(atual->path[i]));
            Tcl_SetObjResult(interp, r);
            return TCL_OK;
        }
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, objv[2], &n, &v) != TCL_OK) return TCL_ERROR;
        Namespace **novo = n ? (Namespace **)Tcl_Alloc((unsigned)(n * (int)sizeof(Namespace *))) : NULL;
        for (int i = 0; i < n; i++) {
            if (!(novo[i] = pega_ns(interp, v[i], NULL))) { Tcl_Free((char *)novo); return TCL_ERROR; }
        }
        if (atual->path) Tcl_Free((char *)atual->path);
        atual->path = novo;
        atual->nPath = n;
        return TCL_OK;
    }
    case QUALIFIERS: {
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "string"); return TCL_ERROR; }
        const char *s = Tcl_GetString(objv[2]), *p = ultimo_sep(s);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(s, p ? (int)(p - s) : 0));
        return TCL_OK;
    }
    case TAIL: {
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "string"); return TCL_ERROR; }
        const char *s = Tcl_GetString(objv[2]), *p = ultimo_sep(s);
        if (p) { while (*p == ':') p++; } else p = s;
        Tcl_SetObjResult(interp, Tcl_NewStringObj(p, -1));
        return TCL_OK;
    }
    case UNKNOWN: {
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?script?"); return TCL_ERROR; }
        if (objc == 3) {
            if (Tcl_SetNamespaceUnknownHandler(interp, (Tcl_Namespace *)atual, objv[2]) != TCL_OK) return TCL_ERROR;
            Tcl_SetObjResult(interp, objv[2]);
            return TCL_OK;
        }
        Tcl_Obj *h = Tcl_GetNamespaceUnknownHandler(interp, (Tcl_Namespace *)atual);
        Tcl_SetObjResult(interp, h ? h : Tcl_NewObj());
        return TCL_OK;
    }
    case UPVAR: {
        if (objc < 3 || !(objc & 1)) { Tcl_WrongNumArgs(interp, 2, objv, "ns otherVar myVar ?otherVar myVar ...?"); return TCL_ERROR; }
        Namespace *ns = pega_ns(interp, objv[2], NULL);
        if (!ns) return TCL_ERROR;
        for (int i = 3; i + 1 < objc; i += 2) {
            Tcl_CallFrame q;
            /* acha (ou cria) a variável no contexto do namespace */
            Tcl_PushCallFrame(interp, &q, (Tcl_Namespace *)ns, 0);
            Var *arr = NULL;
            Var *v = mos_tcl12i_var_busca(iPtr, Tcl_GetString(objv[i]), NULL, TCL_NAMESPACE_ONLY | TCL_LEAVE_ERR_MSG,
                                          "access", 1, 1, &arr);
            if (v) v->refCount++;
            Tcl_PopCallFrame(interp);
            if (!v) return TCL_ERROR;
            v->refCount--;
            if (mos_tcl12i_link(iPtr, v, arr, Tcl_GetString(objv[i]), Tcl_GetString(objv[i + 1]), 0,
                                iPtr->varFramePtr, "namespace upvar") != TCL_OK) return TCL_ERROR;
        }
        return TCL_OK;
    }
    case WHICH: {
        int i = 2, var = 0;
        if (objc == 4) {
            const char *o = Tcl_GetString(objv[2]);
            if (!strcmp(o, "-variable")) var = 1;
            else if (strcmp(o, "-command")) { mos_tcl12i_msg(interp, "bad option \"%s\": must be -command or -variable", o); return TCL_ERROR; }
            i = 3;
        } else if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "?-command? ?-variable? name"); return TCL_ERROR; }
        Tcl_Obj *r = Tcl_NewObj();
        if (var) {
            Tcl_Var v = Tcl_FindNamespaceVar(interp, Tcl_GetString(objv[i]), NULL, 0);
            if (v) Tcl_GetVariableFullName(interp, v, r);
        } else {
            Command *c = (Command *)Tcl_GetCommandFromObj(interp, objv[i]);
            if (c) mos_tcl12i_nome_completo(c, r);
        }
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    }
    return TCL_ERROR;
}
