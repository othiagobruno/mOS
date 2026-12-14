/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), interpretador, parte 5 (onda 12): os comandos do núcleo
 * (set unset global upvar uplevel variable proc apply return break continue error catch if while for
 * foreach eval rename info namespace array incr append lappend trace subst switch exit time), com as
 * mensagens e as linhas de errorInfo do Tcl 8.5. O info é um ensemble sobre ::tcl::info, como no 8.5.
 * Código original do mOS.
 */
#include "tcl_onda12_int.h"

#define WNA(n, msg) do { Tcl_WrongNumArgs(interp, (n), objv, (msg)); return TCL_ERROR; } while (0)

/* conversões com a mensagem do Tcl, mesmo se a conversão de baixo não deixar mensagem */
static int sem_msg(Tcl_Interp *interp) { return !*Tcl_GetStringResult(interp); }
static int le_wide(Tcl_Interp *interp, Tcl_Obj *o, Tcl_WideInt *w) {
    if (Tcl_GetWideIntFromObj(interp, o, w) == TCL_OK) return TCL_OK;
    if (sem_msg(interp)) mos_tcl12i_msg(interp, "expected integer but got \"%s\"", Tcl_GetString(o));
    return TCL_ERROR;
}
static int le_int(Tcl_Interp *interp, Tcl_Obj *o, int *v) {
    if (Tcl_GetIntFromObj(interp, o, v) == TCL_OK) return TCL_OK;
    if (sem_msg(interp)) mos_tcl12i_msg(interp, "expected integer but got \"%s\"", Tcl_GetString(o));
    return TCL_ERROR;
}
static int ha_locais(CallFrame *f) { return f && f->isProc; }
static const char *cauda_de(const char *nome) {
    const char *t = nome;
    for (const char *p = nome; *p; p++) if (p[0] == ':' && p[1] == ':') t = p + 2;
    while (*t == ':') t++;
    return t;
}

/* ================================================================ variáveis */
static int cmd_set(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Tcl_Obj *v;
    if (objc == 2) v = Tcl_ObjGetVar2(interp, objv[1], NULL, TCL_LEAVE_ERR_MSG);
    else if (objc == 3) v = Tcl_ObjSetVar2(interp, objv[1], NULL, objv[2], TCL_LEAVE_ERR_MSG);
    else WNA(1, "varName ?newValue?");
    if (!v) return TCL_ERROR;
    Tcl_SetObjResult(interp, v);
    return TCL_OK;
}
static int cmd_unset(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int flags = TCL_LEAVE_ERR_MSG, i = 1;
    if (objc == 1) return TCL_OK;
    const char *n = Tcl_GetString(objv[i]);
    if (n[0] == '-') {
        if (!strcmp(n, "-nocomplain")) {
            if (++i == objc) return TCL_OK;
            flags = 0;
            n = Tcl_GetString(objv[i]);
        }
        if (!strcmp(n, "--")) i++;
    }
    for (; i < objc; i++)
        if (Tcl_UnsetVar2(interp, Tcl_GetString(objv[i]), NULL, flags) != TCL_OK && flags) return TCL_ERROR;
    if (!flags) Tcl_ResetResult(interp);
    return TCL_OK;
}
/* liga um nome local do quadro atual a outra variável, achada com os flags dados */
static int liga(Tcl_Interp *interp, CallFrame *de, const char *outro, int flagsOutro, const char *local) {
    Interp *iPtr = IP(interp);
    CallFrame *salvo = iPtr->varFramePtr;
    iPtr->varFramePtr = de;
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, outro, NULL, flagsOutro | TCL_LEAVE_ERR_MSG, "access", 1, 1, &arr);
    iPtr->varFramePtr = salvo;
    if (!v) return TCL_ERROR;
    v->refCount++;
    int code = mos_tcl12i_link(iPtr, v, arr, outro, local, 0, iPtr->varFramePtr, "upvar");
    mos_tcl12i_var_solta(v);
    return code;
}
static int cmd_global(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc < 2) WNA(1, "varName ?varName ...?");
    if (!ha_locais(iPtr->varFramePtr)) return TCL_OK;
    for (int i = 1; i < objc; i++) {
        const char *n = Tcl_GetString(objv[i]);
        if (liga(interp, iPtr->varFramePtr, n, TCL_GLOBAL_ONLY, cauda_de(n)) != TCL_OK) return TCL_ERROR;
    }
    return TCL_OK;
}
static int cmd_variable(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc < 2) WNA(1, "?name value...? name ?value?");
    for (int i = 1; i < objc; i += 2) {
        const char *n = Tcl_GetString(objv[i]);
        size_t l = strlen(n);
        if (l && n[l - 1] == ')' && strchr(n, '(')) {
            mos_tcl12i_msg(interp, "can't define \"%s\": name refers to an element in an array", n);
            return TCL_ERROR;
        }
        Var *arr;
        Var *v = mos_tcl12i_var_busca(iPtr, n, NULL, TCL_NAMESPACE_ONLY | TCL_LEAVE_ERR_MSG, "define", 1, 0, &arr);
        if (!v) return TCL_ERROR;
        v->flags |= VAR_NS;
        if (i + 1 < objc && !Tcl_SetVar2Ex(interp, n, NULL, objv[i + 1], TCL_NAMESPACE_ONLY | TCL_LEAVE_ERR_MSG))
            return TCL_ERROR;
        if (ha_locais(iPtr->varFramePtr)) {
            v->refCount++;
            int code = mos_tcl12i_link(iPtr, v, NULL, n, cauda_de(n), 0, iPtr->varFramePtr, "variable");
            mos_tcl12i_var_solta(v);
            if (code != TCL_OK) return TCL_ERROR;
        }
    }
    Tcl_ResetResult(interp);
    return TCL_OK;
}
static int cmd_upvar(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) WNA(1, "?level? otherVar localVar ?otherVar localVar ...?");
    CallFrame *f;
    int r = mos_tcl12i_quadro(interp, Tcl_GetString(objv[1]), &f);
    if (r < 0) return TCL_ERROR;
    int n = objc - (r + 1);
    if (n == 0 || (n & 1)) WNA(1, "?level? otherVar localVar ?otherVar localVar ...?");
    for (int i = r + 1; i < objc; i += 2)
        if (liga(interp, f, Tcl_GetString(objv[i]), 0, Tcl_GetString(objv[i + 1])) != TCL_OK) return TCL_ERROR;
    return TCL_OK;
}
static int cmd_uplevel(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc < 2) WNA(1, "?level? command ?arg ...?");
    CallFrame *f;
    int r = mos_tcl12i_quadro(interp, Tcl_GetString(objv[1]), &f);
    if (r < 0) return TCL_ERROR;
    objc -= r + 1;
    objv += r + 1;
    if (objc == 0) { objv -= r + 1; WNA(1, "?level? command ?arg ...?"); }
    CallFrame *salvo = iPtr->varFramePtr;
    iPtr->varFramePtr = f;
    int code;
    if (objc == 1) code = Tcl_EvalObjEx(interp, objv[0], 0);
    else code = Tcl_EvalObjEx(interp, Tcl_ConcatObj(objc, objv), 0);
    if (code == TCL_ERROR)
        Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"uplevel\" body line %d)", iPtr->errorLine));
    iPtr->varFramePtr = salvo;
    return code;
}
static int cmd_incr(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc != 2 && objc != 3) WNA(1, "varName ?increment?");
    Tcl_WideInt inc = 1, velho = 0;
    if (objc == 3 && le_wide(interp, objv[2], &inc) != TCL_OK) {
        Tcl_AddErrorInfo(interp, "\n    (reading increment)");
        return TCL_ERROR;
    }
    const char *nome = Tcl_GetString(objv[1]);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, nome, NULL, TCL_LEAVE_ERR_MSG, "read", 1, 1, &arr);
    if (!v) return TCL_ERROR;
    v->refCount++;
    if (!VAR_INDEFINIDA(v) || v->traces || (arr && arr->traces)) {
        Tcl_Obj *o = mos_tcl12i_var_le(iPtr, v, arr, nome, NULL, TCL_LEAVE_ERR_MSG);
        if (o && le_wide(interp, o, &velho) != TCL_OK) o = NULL;
        if (!o && !(VAR_INDEFINIDA(v) && !(v->flags & VAR_ARRAY) && !strstr(Tcl_GetStringResult(interp), "trace"))) {
            mos_tcl12i_var_solta(v);
            Tcl_AddErrorInfo(interp, "\n    (reading value of variable to increment)");
            return TCL_ERROR;
        }
        if (!o) Tcl_ResetResult(interp);
    }
    Tcl_Obj *novo = Tcl_NewWideIntObj((Tcl_WideInt)((Tcl_WideUInt)velho + (Tcl_WideUInt)inc));
    Tcl_Obj *r = mos_tcl12i_var_escreve(iPtr, v, arr, nome, NULL, novo, TCL_LEAVE_ERR_MSG);
    mos_tcl12i_var_solta(v);
    if (!r) return TCL_ERROR;
    Tcl_SetObjResult(interp, r);
    return TCL_OK;
}
static int cmd_append(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) WNA(1, "varName ?value value ...?");
    Tcl_Obj *v = NULL;
    if (objc == 2) v = Tcl_ObjGetVar2(interp, objv[1], NULL, TCL_LEAVE_ERR_MSG);
    for (int i = 2; i < objc; i++) {
        v = Tcl_ObjSetVar2(interp, objv[1], NULL, objv[i], TCL_APPEND_VALUE | TCL_LEAVE_ERR_MSG);
        if (!v) break;
    }
    if (!v) return TCL_ERROR;
    Tcl_SetObjResult(interp, v);
    return TCL_OK;
}
static int cmd_lappend(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) WNA(1, "varName ?value value ...?");
    Tcl_Obj *v;
    if (objc == 2) {
        v = Tcl_ObjGetVar2(interp, objv[1], NULL, 0);
        if (!v) v = Tcl_ObjSetVar2(interp, objv[1], NULL, Tcl_NewObj(), TCL_LEAVE_ERR_MSG);
        else {
            int n;
            if (Tcl_ListObjLength(interp, v, &n) != TCL_OK) return TCL_ERROR;
        }
    } else {
        v = NULL;
        for (int i = 2; i < objc; i++) {
            v = Tcl_ObjSetVar2(interp, objv[1], NULL, objv[i], TCL_APPEND_VALUE | TCL_LIST_ELEMENT | TCL_LEAVE_ERR_MSG);
            if (!v) break;
        }
    }
    if (!v) return TCL_ERROR;
    Tcl_SetObjResult(interp, v);
    return TCL_OK;
}

/* ================================================================ array */
static int ve_array(Interp *iPtr, const char *nome, Var **vOut) {
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, nome, NULL, 0, NULL, 0, 0, &arr);
    if (v && v->traces && ((v->flags & VAR_ARRAY) || VAR_INDEFINIDA(v))) {
        v->refCount++;
        int r = mos_tcl12i_var_traces(iPtr, NULL, v, nome, NULL, TCL_TRACE_ARRAY, 1, NULL);
        mos_tcl12i_var_solta(v);
        if (r != TCL_OK) return TCL_ERROR;
        v = mos_tcl12i_var_busca(iPtr, nome, NULL, 0, NULL, 0, 0, &arr);
    }
    *vOut = (v && (v->flags & VAR_ARRAY)) ? v : NULL;
    return TCL_OK;
}
static ArrSearch *acha_busca(Tcl_Interp *interp, Var *v, const char *nome, Tcl_Obj *idObj) {
    const char *s = Tcl_GetString(idObj);
    char *e;
    if (s[0] != 's' || s[1] != '-') goto ruim;
    long id = strtol(s + 2, &e, 10);
    if (e == s + 2 || *e != '-' || strcmp(e + 1, nome)) goto ruim;
    for (ArrSearch *b = v->buscas; b; b = b->seg) if (b->id == id) return b;
    mos_tcl12i_msg(interp, "couldn't find search \"%s\"", s);
    return NULL;
ruim:
    mos_tcl12i_msg(interp, "illegal search identifier \"%s\"", s);
    return NULL;
}
static int casa_nome(const char *k, const char *pat, int modo, Tcl_Interp *interp, Tcl_RegExp re, int *erro) {
    if (!pat) return 1;
    if (modo == 0) return !strcmp(k, pat);
    if (modo == 1) return Tcl_StringMatch(k, pat);
    int r = Tcl_RegExpExec(interp, re, k, k);
    if (r < 0) *erro = 1;
    return r > 0;
}
static int cmd_array(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    static const char *const ops[] = {"anymore", "donesearch", "exists", "get", "names", "nextelement", "set",
                                      "size", "startsearch", "statistics", "unset", NULL};
    enum { ANY, DONE, EXISTS, GET, NAMES, NEXT, SET, SIZE, START, STATS, UNSET };
    if (objc < 3) WNA(1, "option arrayName ?arg ...?");
    int op;
    if (mos_tcl12i_indice(interp, objv[1], ops, "option", &op) != TCL_OK) return TCL_ERROR;
    const char *nome = Tcl_GetString(objv[2]);
    Var *v;
    if (ve_array(iPtr, nome, &v) != TCL_OK) return TCL_ERROR;
    switch (op) {
    case ANY: case DONE: case NEXT: {
        if (objc != 4) WNA(2, "arrayName searchId");
        if (!v) { mos_tcl12i_msg(interp, "\"%s\" isn't an array", nome); return TCL_ERROR; }
        ArrSearch *b = acha_busca(interp, v, nome, objv[3]);
        if (!b) return TCL_ERROR;
        if (op == DONE) {
            for (ArrSearch **pp = &v->buscas; *pp; pp = &(*pp)->seg) if (*pp == b) { *pp = b->seg; break; }
            Tcl_Free((char *)b);
            return TCL_OK;
        }
        /* pula os elementos indefinidos */
        while (b->prox && VAR_INDEFINIDA((Var *)Tcl_GetHashValue(b->prox))) b->prox = Tcl_NextHashEntry(&b->hs);
        if (op == ANY) { Tcl_SetObjResult(interp, Tcl_NewBooleanObj(b->prox != NULL)); return TCL_OK; }
        if (b->prox) {
            Tcl_SetObjResult(interp, Tcl_NewStringObj(b->prox->key.string, -1));
            b->prox = Tcl_NextHashEntry(&b->hs);
        }
        return TCL_OK;
    }
    case EXISTS:
        if (objc != 3) WNA(2, "arrayName");
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(v != NULL));
        return TCL_OK;
    case GET: case NAMES: case UNSET: {
        int modo = 1;
        const char *pat = NULL;
        if (op == NAMES) {
            if (objc > 5) WNA(2, "arrayName ?mode? ?pattern?");
            if (objc == 5) {
                static const char *const modos[] = {"-exact", "-glob", "-regexp", NULL};
                if (mos_tcl12i_indice(interp, objv[3], modos, "option", &modo) != TCL_OK) return TCL_ERROR;
                pat = Tcl_GetString(objv[4]);
            } else if (objc == 4) pat = Tcl_GetString(objv[3]);
        } else {
            if (objc > 4) WNA(2, "arrayName ?pattern?");
            if (objc == 4) pat = Tcl_GetString(objv[3]);
        }
        if (op == UNSET && !pat) {
            if (!v) return TCL_OK;
            return Tcl_UnsetVar2(interp, nome, NULL, TCL_LEAVE_ERR_MSG);
        }
        if (!v) return TCL_OK;
        Tcl_RegExp re = NULL;
        if (modo == 2 && !(re = Tcl_GetRegExpFromObj(interp, objv[4], TCL_REG_ADVANCED))) return TCL_ERROR;
        /* junta os nomes antes: um trace pode mexer no array */
        Tcl_Obj *nomes = Tcl_NewObj();
        Tcl_IncrRefCount(nomes);
        Tcl_HashSearch hs;
        int erro = 0;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(v->arr, &hs); h; h = Tcl_NextHashEntry(&hs)) {
            Var *e = Tcl_GetHashValue(h);
            if (VAR_INDEFINIDA(e)) continue;
            if (!casa_nome(h->key.string, pat, modo, interp, re, &erro)) { if (erro) break; continue; }
            Tcl_ListObjAppendElement(NULL, nomes, Tcl_NewStringObj(h->key.string, -1));
        }
        if (erro) { Tcl_DecrRefCount(nomes); return TCL_ERROR; }
        if (op == NAMES) { Tcl_SetObjResult(interp, nomes); Tcl_DecrRefCount(nomes); return TCL_OK; }
        int n;
        Tcl_Obj **ev;
        Tcl_ListObjGetElements(NULL, nomes, &n, &ev);
        if (op == UNSET) {
            for (int i = 0; i < n; i++) Tcl_UnsetVar2(interp, nome, Tcl_GetString(ev[i]), 0);
            Tcl_DecrRefCount(nomes);
            Tcl_ResetResult(interp);
            return TCL_OK;
        }
        Tcl_Obj *res = Tcl_NewObj();
        Tcl_IncrRefCount(res);
        for (int i = 0; i < n; i++) {
            Tcl_Obj *val = Tcl_GetVar2Ex(interp, nome, Tcl_GetString(ev[i]), TCL_LEAVE_ERR_MSG);
            if (!val) {
                if (strstr(Tcl_GetStringResult(interp), "no such element")) { Tcl_ResetResult(interp); continue; }
                Tcl_DecrRefCount(nomes); Tcl_DecrRefCount(res);
                return TCL_ERROR;
            }
            Tcl_ListObjAppendElement(NULL, res, ev[i]);
            Tcl_ListObjAppendElement(NULL, res, val);
        }
        Tcl_DecrRefCount(nomes);
        Tcl_SetObjResult(interp, res);
        Tcl_DecrRefCount(res);
        return TCL_OK;
    }
    case SET: {
        if (objc != 4) WNA(2, "arrayName list");
        int n;
        Tcl_Obj **ev;
        if (Tcl_ListObjGetElements(interp, objv[3], &n, &ev) != TCL_OK) return TCL_ERROR;
        if (n & 1) { mos_tcl12i_msg(interp, "list must have an even number of elements"); return TCL_ERROR; }
        Tcl_Obj *l = objv[3];
        Tcl_IncrRefCount(l);
        Tcl_ListObjGetElements(NULL, l, &n, &ev);
        int code = TCL_OK;
        if (n == 0) {
            Var *arr;
            Var *x = mos_tcl12i_var_busca(iPtr, nome, NULL, TCL_LEAVE_ERR_MSG, "array set", 1, 0, &arr);
            if (!x) code = TCL_ERROR;
            else if (arr || (!VAR_INDEFINIDA(x) && !(x->flags & VAR_ARRAY))) {
                mos_tcl12i_msg(interp, "can't array set \"%s\": variable isn't array", nome);
                code = TCL_ERROR;
            } else if (!(x->flags & VAR_ARRAY)) {
                x->flags |= VAR_ARRAY;
                x->arr = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
                Tcl_InitHashTable(x->arr, TCL_STRING_KEYS);
            }
        }
        for (int i = 0; i < n && code == TCL_OK; i += 2)
            if (!Tcl_SetVar2Ex(interp, nome, Tcl_GetString(ev[i]), ev[i + 1], TCL_LEAVE_ERR_MSG)) code = TCL_ERROR;
        Tcl_DecrRefCount(l);
        if (code == TCL_OK) Tcl_ResetResult(interp);
        return code;
    }
    case SIZE: {
        if (objc != 3) WNA(2, "arrayName");
        int n = 0;
        if (v) {
            Tcl_HashSearch hs;
            for (Tcl_HashEntry *h = Tcl_FirstHashEntry(v->arr, &hs); h; h = Tcl_NextHashEntry(&hs))
                if (!VAR_INDEFINIDA((Var *)Tcl_GetHashValue(h))) n++;
        }
        Tcl_SetObjResult(interp, Tcl_NewIntObj(n));
        return TCL_OK;
    }
    case START: {
        if (objc != 3) WNA(2, "arrayName");
        if (!v) { mos_tcl12i_msg(interp, "\"%s\" isn't an array", nome); return TCL_ERROR; }
        ArrSearch *b = (ArrSearch *)Tcl_Alloc(sizeof *b);
        b->id = v->buscas ? v->buscas->id + 1 : 1;
        b->prox = Tcl_FirstHashEntry(v->arr, &b->hs);
        b->seg = v->buscas;
        v->buscas = b;
        Tcl_SetObjResult(interp, Tcl_ObjPrintf("s-%d-%s", b->id, nome));
        return TCL_OK;
    }
    case STATS: {
        if (objc != 3) WNA(2, "arrayName");
        if (!v) { mos_tcl12i_msg(interp, "\"%s\" isn't an array", nome); return TCL_ERROR; }
        char *s = Tcl_HashStats(v->arr);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(s, -1));
        Tcl_Free(s);
        return TCL_OK;
    }
    }
    return TCL_OK;
}

/* ================================================================ procs e controle */
static int cmd_apply(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) WNA(1, "lambdaExpr ?arg1 arg2 ...?");
    Tcl_Obj *lambda = objv[1];
    Tcl_IncrRefCount(lambda);
    int n;
    Tcl_Obj **ev;
    if (Tcl_ListObjGetElements(NULL, lambda, &n, &ev) != TCL_OK || n < 2 || n > 3) {
        Tcl_DecrRefCount(lambda);
        mos_tcl12i_msg(interp, "can't interpret \"%s\" as a lambda expression", Tcl_GetString(objv[1]));
        Tcl_SetErrorCode(interp, "TCL", "VALUE", "LAMBDA", (char *)NULL);
        return TCL_ERROR;
    }
    Namespace *ns = IP(interp)->globalNs;
    if (n == 3) {
        const char *nn = Tcl_GetString(ev[2]);
        Tcl_Obj *q = Tcl_NewStringObj(nn[0] == ':' && nn[1] == ':' ? "" : "::", -1);
        Tcl_IncrRefCount(q);
        Tcl_AppendToObj(q, nn, -1);
        ns = (Namespace *)Tcl_FindNamespace(interp, Tcl_GetString(q), NULL, TCL_LEAVE_ERR_MSG);
        Tcl_DecrRefCount(q);
        if (!ns) { Tcl_DecrRefCount(lambda); return TCL_ERROR; }
    }
    Proc *p;
    if (mos_tcl12i_cria_proc(interp, lambda, ev[0], ev[1], &p) != TCL_OK) {
        Tcl_AddErrorInfo(interp, "\n    (parsing lambda expression \"");
        Tcl_AddErrorInfo(interp, Tcl_GetString(lambda));
        Tcl_AddErrorInfo(interp, "\")");
        Tcl_DecrRefCount(lambda);
        return TCL_ERROR;
    }
    p->nsPtr = ns;
    int code = mos_tcl12i_proc_executa(interp, p, ns, lambda, objc, objv, 2, lambda);
    mos_tcl12i_proc_solta(p);
    Tcl_DecrRefCount(lambda);
    return code;
}
static int cmd_return(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int expl = (objc % 2) == 0, code;
    if (mos_tcl12i_return(interp, objc - 1 - expl, objv + 1, &code) != TCL_OK) return TCL_ERROR;
    if (expl) Tcl_SetObjResult(interp, objv[objc - 1]);
    return code;
}
static int cmd_break(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    return TCL_BREAK;
}
static int cmd_continue(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    return TCL_CONTINUE;
}
static int cmd_error(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2 || objc > 4) WNA(1, "message ?errorInfo? ?errorCode?");
    Tcl_Obj *o = Tcl_NewStringObj("-code error -level 0", -1);
    Tcl_IncrRefCount(o);
    if (objc >= 3) {
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-errorinfo", -1));
        Tcl_ListObjAppendElement(NULL, o, objv[2]);
    }
    if (objc == 4) {
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-errorcode", -1));
        Tcl_ListObjAppendElement(NULL, o, objv[3]);
    }
    Tcl_SetObjResult(interp, objv[1]);
    int code = Tcl_SetReturnOptions(interp, o);
    Tcl_DecrRefCount(o);
    return code;
}
static int cmd_catch(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2 || objc > 4) WNA(1, "script ?resultVarName? ?optionVarName?");
    int code = Tcl_EvalObjEx(interp, objv[1], 0);
    if (objc >= 3 && !Tcl_ObjSetVar2(interp, objv[2], NULL, Tcl_GetObjResult(interp), 0)) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "couldn't save command result in variable", (char *)NULL);
        return TCL_ERROR;
    }
    if (objc == 4) {
        Tcl_Obj *op = Tcl_GetReturnOptions(interp, code);
        Tcl_IncrRefCount(op);
        Tcl_Obj *r = Tcl_ObjSetVar2(interp, objv[3], NULL, op, 0);
        Tcl_DecrRefCount(op);
        if (!r) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "couldn't save return options in variable", (char *)NULL);
            return TCL_ERROR;
        }
    }
    Tcl_ResetResult(interp);
    Tcl_SetObjResult(interp, Tcl_NewIntObj(code));
    return TCL_OK;
}
static int cmd_if(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int i = 1, escolhido = 0, achou = 0;
    const char *clausula = "if";
    for (;;) {
        if (i >= objc) {
            mos_tcl12i_msg(interp, "wrong # args: no expression after \"%s\" argument", clausula);
            return TCL_ERROR;
        }
        if (!achou) {
            int v;
            if (Tcl_ExprBooleanObj(interp, objv[i], &v) != TCL_OK) return TCL_ERROR;
            if (v) achou = 1, escolhido = -1;
        }
        i++;
        if (i >= objc) goto semScript;
        if (!strcmp(Tcl_GetString(objv[i]), "then")) i++;
        if (i >= objc) goto semScript;
        if (escolhido == -1) escolhido = i;
        i++;
        if (i >= objc) return escolhido ? Tcl_EvalObjEx(interp, objv[escolhido], 0) : TCL_OK;
        clausula = Tcl_GetString(objv[i]);
        if (!strcmp(clausula, "elseif")) { i++; continue; }
        break;
    }
    if (!strcmp(clausula, "else")) {
        i++;
        if (i >= objc) {
            mos_tcl12i_msg(interp, "wrong # args: no script following \"else\" argument");
            return TCL_ERROR;
        }
    }
    if (i < objc - 1) {
        mos_tcl12i_msg(interp, "wrong # args: extra words after \"else\" clause in \"if\" command");
        return TCL_ERROR;
    }
    return Tcl_EvalObjEx(interp, objv[escolhido ? escolhido : i], 0);
semScript:
    mos_tcl12i_msg(interp, "wrong # args: no script following \"%s\" argument", Tcl_GetString(objv[i - 1]));
    return TCL_ERROR;
}
static int cmd_while(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 3) WNA(1, "test command");
    int code = TCL_OK;
    for (;;) {
        int v;
        code = Tcl_ExprBooleanObj(interp, objv[1], &v);
        if (code != TCL_OK) return code;
        if (!v) break;
        code = Tcl_EvalObjEx(interp, objv[2], 0);
        if (code != TCL_OK && code != TCL_CONTINUE) {
            if (code == TCL_ERROR)
                Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"while\" body line %d)", interp->errorLine));
            break;
        }
    }
    if (code == TCL_BREAK) code = TCL_OK;
    if (code == TCL_OK || code == TCL_CONTINUE) { code = TCL_OK; Tcl_ResetResult(interp); }
    return code;
}
static int cmd_for(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 5) WNA(1, "start test next command");
    int code = Tcl_EvalObjEx(interp, objv[1], 0);
    if (code != TCL_OK) {
        if (code == TCL_ERROR) Tcl_AddErrorInfo(interp, "\n    (\"for\" initial command)");
        return code;
    }
    for (;;) {
        int v;
        Tcl_ResetResult(interp);
        code = Tcl_ExprBooleanObj(interp, objv[2], &v);
        if (code != TCL_OK) return code;
        if (!v) break;
        code = Tcl_EvalObjEx(interp, objv[4], 0);
        if (code != TCL_OK && code != TCL_CONTINUE) {
            if (code == TCL_ERROR)
                Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"for\" body line %d)", interp->errorLine));
            break;
        }
        code = Tcl_EvalObjEx(interp, objv[3], 0);
        if (code == TCL_BREAK) break;
        if (code != TCL_OK) {
            if (code == TCL_ERROR) Tcl_AddErrorInfo(interp, "\n    (\"for\" loop-end command)");
            return code;
        }
    }
    if (code == TCL_BREAK) code = TCL_OK;
    if (code == TCL_OK) Tcl_ResetResult(interp);
    return code;
}
static int cmd_foreach(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 4 || (objc % 2) != 0) WNA(1, "varList list ?varList list ...? command");
    int nl = (objc - 2) / 2, code = TCL_OK, voltas = 0;
    Tcl_Obj **vars = (Tcl_Obj **)Tcl_Alloc((unsigned)(2 * nl * (int)sizeof(Tcl_Obj *)));
    Tcl_Obj **vals = vars + nl;
    for (int i = 0; i < nl; i++) { vars[i] = NULL; vals[i] = NULL; }
    for (int i = 0; i < nl; i++) {
        int nv, nx;
        vars[i] = Tcl_DuplicateObj(objv[1 + 2 * i]);
        Tcl_IncrRefCount(vars[i]);
        if (Tcl_ListObjLength(interp, vars[i], &nv) != TCL_OK) { code = TCL_ERROR; goto fim; }
        if (nv == 0) { mos_tcl12i_msg(interp, "foreach varlist is empty"); code = TCL_ERROR; goto fim; }
        vals[i] = Tcl_DuplicateObj(objv[2 + 2 * i]);
        Tcl_IncrRefCount(vals[i]);
        if (Tcl_ListObjLength(interp, vals[i], &nx) != TCL_OK) { code = TCL_ERROR; goto fim; }
        int k = (nx + nv - 1) / nv;
        if (k > voltas) voltas = k;
    }
    Tcl_Obj *corpo = objv[objc - 1];
    for (int j = 0; j < voltas; j++) {
        for (int i = 0; i < nl; i++) {
            int nv, nx;
            Tcl_Obj **vv, **xv;
            Tcl_ListObjGetElements(NULL, vars[i], &nv, &vv);
            Tcl_ListObjGetElements(NULL, vals[i], &nx, &xv);
            for (int v = 0; v < nv; v++) {
                int k = j * nv + v;
                Tcl_Obj *val = k < nx ? xv[k] : Tcl_NewObj();
                if (!Tcl_ObjSetVar2(interp, vv[v], NULL, val, TCL_LEAVE_ERR_MSG)) {   /* fica a mensagem do set */
                    code = TCL_ERROR;
                    goto fim;
                }
            }
        }
        code = Tcl_EvalObjEx(interp, corpo, 0);
        if (code != TCL_OK) {
            if (code == TCL_CONTINUE) code = TCL_OK;
            else if (code == TCL_BREAK) { code = TCL_OK; break; }
            else {
                if (code == TCL_ERROR)
                    Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"foreach\" body line %d)", interp->errorLine));
                break;
            }
        }
    }
    if (code == TCL_OK) Tcl_ResetResult(interp);
fim:
    for (int i = 0; i < nl; i++) {
        if (vars[i]) Tcl_DecrRefCount(vars[i]);
        if (vals[i]) Tcl_DecrRefCount(vals[i]);
    }
    Tcl_Free((char *)vars);
    return code;
}
static int cmd_eval(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) WNA(1, "arg ?arg ...?");
    int code;
    if (objc == 2) code = Tcl_EvalObjEx(interp, objv[1], 0);
    else code = Tcl_EvalObjEx(interp, Tcl_ConcatObj(objc - 1, objv + 1), 0);
    if (code == TCL_ERROR)
        Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"eval\" body line %d)", interp->errorLine));
    return code;
}
static int cmd_rename(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 3) WNA(1, "oldName newName");
    return mos_tcl12i_renomeia(interp, Tcl_GetString(objv[1]), Tcl_GetString(objv[2]));
}
static int cmd_subst(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const ops[] = {"-nobackslashes", "-nocommands", "-novariables", NULL};
    static const int bits[] = {TCL_SUBST_BACKSLASHES, TCL_SUBST_COMMANDS, TCL_SUBST_VARIABLES};
    int flags = TCL_SUBST_ALL, i;
    for (i = 1; i < objc - 1; i++) {
        int k;
        if (mos_tcl12i_indice(interp, objv[i], ops, "switch", &k) != TCL_OK) return TCL_ERROR;
        flags &= ~bits[k];
    }
    if (i != objc - 1) WNA(1, "?-nobackslashes? ?-nocommands? ?-novariables? string");
    Tcl_Obj *r = Tcl_SubstObj(interp, objv[i], flags);
    if (!r) return TCL_ERROR;
    Tcl_SetObjResult(interp, r);
    return TCL_OK;
}
static int cmd_switch(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const ops[] = {"-exact", "-glob", "-indexvar", "-matchvar", "-nocase", "-regexp", "--", NULL};
    enum { EXACT, GLOB, IDXVAR, MATCHVAR, NOCASE, REGEXP, FIM };
    int modo = EXACT, semCaixa = 0, i;
    Tcl_Obj *idxVar = NULL, *matchVar = NULL;
    for (i = 1; i < objc - 2; i++) {
        if (Tcl_GetString(objv[i])[0] != '-') break;
        int k;
        if (mos_tcl12i_indice(interp, objv[i], ops, "option", &k) != TCL_OK) return TCL_ERROR;
        if (k == FIM) { i++; break; }
        if (k == NOCASE) semCaixa = 1;
        else if (k == IDXVAR) {
            if (++i >= objc - 2) { mos_tcl12i_msg(interp, "missing variable name argument to -indexvar option"); return TCL_ERROR; }
            idxVar = objv[i];
        } else if (k == MATCHVAR) {
            if (++i >= objc - 2) { mos_tcl12i_msg(interp, "missing variable name argument to -matchvar option"); return TCL_ERROR; }
            matchVar = objv[i];
        } else modo = k;
    }
    if (objc - i < 2) WNA(1, "?switches? string pattern body ... ?default body?");
    if (idxVar && modo != REGEXP) { mos_tcl12i_msg(interp, "-indexvar option requires -regexp option"); return TCL_ERROR; }
    if (matchVar && modo != REGEXP) { mos_tcl12i_msg(interp, "-matchvar option requires -regexp option"); return TCL_ERROR; }
    Tcl_Obj *str = objv[i];
    int n = objc - i - 1;
    Tcl_Obj *const *pv = objv + i + 1;
    Tcl_Obj *lista = NULL;
    if (n == 1) {
        lista = pv[0];
        Tcl_IncrRefCount(lista);
        Tcl_Obj **ev;
        if (Tcl_ListObjGetElements(interp, lista, &n, &ev) != TCL_OK) { Tcl_DecrRefCount(lista); return TCL_ERROR; }
        pv = ev;
        if (n < 1) { Tcl_DecrRefCount(lista); WNA(1, "?switches? string {pattern body ... ?default body?}"); }
    }
    int code = TCL_OK;
    if (n % 2) { mos_tcl12i_msg(interp, "extra switch pattern with no body"); code = TCL_ERROR; goto fim; }
    if (!strcmp(Tcl_GetString(pv[n - 1]), "-")) {
        mos_tcl12i_msg(interp, "no body specified for pattern \"%s\"", Tcl_GetString(pv[n - 2]));
        code = TCL_ERROR;
        goto fim;
    }
    const char *s = Tcl_GetString(str);
    int achou = -1;
    Tcl_RegExp re = NULL;
    for (int k = 0; k < n; k += 2) {
        const char *pat = Tcl_GetString(pv[k]);
        if (k == n - 2 && !strcmp(pat, "default")) { achou = k; re = NULL; break; }
        int casa = 0;
        if (modo == EXACT) {
            if (semCaixa) {
                int a = Tcl_GetCharLength(str), b = Tcl_GetCharLength(pv[k]);
                casa = a == b && Tcl_UtfNcasecmp(s, pat, (unsigned long)a) == 0;
            } else casa = !strcmp(s, pat);
        } else if (modo == GLOB) casa = Tcl_StringCaseMatch(s, pat, semCaixa);
        else {
            re = Tcl_GetRegExpFromObj(interp, pv[k], TCL_REG_ADVANCED | (semCaixa ? TCL_REG_NOCASE : 0));
            if (!re) { code = TCL_ERROR; goto fim; }
            int r = Tcl_RegExpExecObj(interp, re, str, 0, (idxVar || matchVar) ? -1 : 0, 0);
            if (r < 0) { code = TCL_ERROR; goto fim; }
            casa = r > 0;
        }
        if (casa) { achou = k; break; }
    }
    if (achou < 0) { Tcl_ResetResult(interp); goto fim; }
    if (idxVar || matchVar) {
        Tcl_Obj *li = Tcl_NewObj(), *lm = Tcl_NewObj();
        Tcl_IncrRefCount(li); Tcl_IncrRefCount(lm);
        if (re) {
            Tcl_RegExpInfo info;
            Tcl_RegExpGetInfo(re, &info);
            for (int j = 0; j <= info.nsubs; j++) {
                long a = info.matches[j].start, b = info.matches[j].end;
                Tcl_Obj *par[2];
                if (b > 0 || (a >= 0 && b >= 0 && b > a)) {
                    par[0] = Tcl_NewLongObj(a); par[1] = Tcl_NewLongObj(b - 1);
                    Tcl_ListObjAppendElement(NULL, lm, Tcl_GetRange(str, (int)a, (int)b - 1));
                } else {
                    par[0] = Tcl_NewIntObj(-1); par[1] = Tcl_NewIntObj(-1);
                    Tcl_ListObjAppendElement(NULL, lm, Tcl_NewObj());
                }
                Tcl_ListObjAppendElement(NULL, li, Tcl_NewListObj(2, par));
            }
        }
        int ok = 1;
        if (matchVar && !Tcl_ObjSetVar2(interp, matchVar, NULL, lm, TCL_LEAVE_ERR_MSG)) ok = 0;
        if (ok && idxVar && !Tcl_ObjSetVar2(interp, idxVar, NULL, li, TCL_LEAVE_ERR_MSG)) ok = 0;
        Tcl_DecrRefCount(li); Tcl_DecrRefCount(lm);
        if (!ok) { code = TCL_ERROR; goto fim; }
    }
    int j = achou + 1;
    while (j < n && !strcmp(Tcl_GetString(pv[j]), "-")) j += 2;
    code = Tcl_EvalObjEx(interp, pv[j], 0);
    if (code == TCL_ERROR) {
        int pl;
        const char *pat = Tcl_GetStringFromObj(pv[achou], &pl);
        int corta = pl > 50;
        Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (\"%.*s%s\" arm line %d)", corta ? 50 : pl, pat,
                                                       corta ? "..." : "", interp->errorLine));
    }
fim:
    if (lista) Tcl_DecrRefCount(lista);
    return code;
}
static int cmd_exit(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int v = 0;
    if (objc != 1 && objc != 2) WNA(1, "?returnCode?");
    if (objc == 2 && le_int(interp, objv[1], &v) != TCL_OK) return TCL_ERROR;
    Tcl_Exit(v);
    return TCL_OK;
}
static int cmd_time(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    int n = 1;
    if (objc == 3) { if (le_int(interp, objv[2], &n) != TCL_OK) return TCL_ERROR; }
    else if (objc != 2) WNA(1, "command ?count?");
    Tcl_Time a, b;
    Tcl_GetTime(&a);
    for (int i = n; i > 0; i--) {
        int code = Tcl_EvalObjEx(interp, objv[1], 0);
        if (code != TCL_OK) return code;
    }
    Tcl_GetTime(&b);
    double us = (double)(b.sec - a.sec) * 1.0e6 + (double)(b.usec - a.usec);
    Tcl_Obj *o[4];
    if (n <= 1) o[0] = Tcl_NewWideIntObj(n <= 0 ? 0 : (Tcl_WideInt)us);
    else o[0] = Tcl_NewDoubleObj(us / n);
    o[1] = Tcl_NewStringObj("microseconds", -1);
    o[2] = Tcl_NewStringObj("per", -1);
    o[3] = Tcl_NewStringObj("iteration", -1);
    Tcl_SetObjResult(interp, Tcl_NewListObj(4, o));
    return TCL_OK;
}

/* ================================================================ info (ensemble ::tcl::info) */
static Proc *acha_proc(Tcl_Interp *interp, Tcl_Obj *nome) {
    Command *c = (Command *)Tcl_FindCommand(interp, Tcl_GetString(nome), NULL, 0);
    Proc *p = c ? mos_tcl12i_proc_de_cmd(c) : NULL;
    if (!p) mos_tcl12i_msg(interp, "\"%s\" isn't a procedure", Tcl_GetString(nome));
    return p;
}
static int info_args(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2) WNA(1, "procname");
    Proc *p = acha_proc(interp, objv[1]);
    if (!p) return TCL_ERROR;
    Tcl_Obj *l = Tcl_NewObj();
    for (int i = 0; i < p->nArgs; i++) Tcl_ListObjAppendElement(NULL, l, p->args[i].nome);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
static int info_body(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2) WNA(1, "procname");
    Proc *p = acha_proc(interp, objv[1]);
    if (!p) return TCL_ERROR;
    Tcl_SetObjResult(interp, p->body);
    return TCL_OK;
}
static int info_default(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 4) WNA(1, "procname arg varname");
    Proc *p = acha_proc(interp, objv[1]);
    if (!p) return TCL_ERROR;
    const char *a = Tcl_GetString(objv[2]);
    for (int i = 0; i < p->nArgs; i++) {
        if (strcmp(Tcl_GetString(p->args[i].nome), a)) continue;
        Tcl_Obj *d = p->args[i].def;
        if (!Tcl_ObjSetVar2(interp, objv[3], NULL, d ? d : Tcl_NewObj(), 0)) {
            mos_tcl12i_msg(interp, "couldn't store default value in variable \"%s\"", Tcl_GetString(objv[3]));
            return TCL_ERROR;
        }
        Tcl_SetObjResult(interp, Tcl_NewIntObj(d != NULL));
        return TCL_OK;
    }
    mos_tcl12i_msg(interp, "procedure \"%s\" doesn't have an argument \"%s\"", Tcl_GetString(objv[1]), a);
    return TCL_ERROR;
}
static int info_cmdcount(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    Tcl_SetObjResult(interp, Tcl_NewLongObj(IP(interp)->cmdCount));
    return TCL_OK;
}
static int info_complete(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2) WNA(1, "command");
    Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_CommandComplete(Tcl_GetString(objv[1]))));
    return TCL_OK;
}
static int info_exists(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc != 2) WNA(1, "varName");
    const char *n = Tcl_GetString(objv[1]);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, n, NULL, 0, NULL, 0, 0, &arr);
    int r = 0;
    if (v) {
        v->refCount++;
        if (v->traces || (arr && arr->traces))   /* como no 8.5: os traces de leitura rodam (o env se atualiza) */
            mos_tcl12i_var_traces(iPtr, arr, v, n, NULL, TCL_TRACE_READS, 0, NULL);
        r = !VAR_INDEFINIDA(v);
        mos_tcl12i_var_solta(v);
    }
    Tcl_ResetResult(interp);
    Tcl_SetObjResult(interp, Tcl_NewBooleanObj(r));
    return TCL_OK;
}
/* junta nomes sem repetir */
static void junta_sem_rep(Tcl_Obj *lista, Tcl_HashTable *vistos, Tcl_Obj *nome) {
    int novo;
    Tcl_CreateHashEntry(vistos, Tcl_GetString(nome), &novo);
    if (novo) Tcl_ListObjAppendElement(NULL, lista, nome);
    else { Tcl_IncrRefCount(nome); Tcl_DecrRefCount(nome); }
}
static int lista_cmds(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int soProcs) {
    Interp *iPtr = IP(interp);
    if (objc > 2) WNA(1, "?pattern?");
    const char *pat = objc == 2 ? Tcl_GetString(objv[1]) : NULL;
    Namespace *ns = mos_tcl12i_ns_atual(iPtr), *alt;
    int qual = 0;
    if (pat && strstr(pat, "::")) {
        const char *cauda;
        mos_tcl12i_ns_qual(iPtr, pat, NULL, 0, &ns, &alt, &cauda);
        qual = 1;
        pat = cauda;
        if (!ns) return TCL_OK;
    }
    Tcl_Obj *l = Tcl_NewObj();
    Tcl_HashTable vistos;
    Tcl_InitHashTable(&vistos, TCL_STRING_KEYS);
    for (int volta = 0; volta < 2; volta++) {
        Namespace *n = volta == 0 ? ns : iPtr->globalNs;
        if (volta == 1 && (qual || soProcs || ns == iPtr->globalNs)) break;
        Tcl_HashSearch hs;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&n->cmds, &hs); h; h = Tcl_NextHashEntry(&hs)) {
            const char *k = h->key.string;
            if (pat && !Tcl_StringMatch(k, pat)) continue;
            Command *c = Tcl_GetHashValue(h);
            if (soProcs && !mos_tcl12i_proc_de_cmd(c)) continue;
            Tcl_Obj *o;
            if (qual) { o = Tcl_NewObj(); mos_tcl12i_nome_completo(c, o); }
            else o = Tcl_NewStringObj(k, -1);
            junta_sem_rep(l, &vistos, o);
        }
    }
    Tcl_DeleteHashTable(&vistos);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
static int info_commands(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    return lista_cmds(interp, objc, objv, 0);
}
static int info_procs(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    return lista_cmds(interp, objc, objv, 1);
}
static int info_globals(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc > 2) WNA(1, "?pattern?");
    const char *pat = objc == 2 ? Tcl_GetString(objv[1]) : NULL;
    if (pat && pat[0] == ':' && pat[1] == ':') pat += 2;
    Tcl_Obj *l = Tcl_NewObj();
    mos_tcl12i_var_nomes(iPtr, &iPtr->globalNs->vars, pat, 0, l, NULL);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
static int info_locals(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc > 2) WNA(1, "?pattern?");
    Tcl_Obj *l = Tcl_NewObj();
    CallFrame *f = iPtr->varFramePtr;
    if (ha_locais(f)) mos_tcl12i_var_nomes(iPtr, f->locais, objc == 2 ? Tcl_GetString(objv[1]) : NULL, 1, l, NULL);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
static int info_vars(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc > 2) WNA(1, "?pattern?");
    const char *pat = objc == 2 ? Tcl_GetString(objv[1]) : NULL;
    CallFrame *f = iPtr->varFramePtr;
    Tcl_Obj *l = Tcl_NewObj();
    if (pat && strstr(pat, "::")) {
        Namespace *ns, *alt;
        const char *cauda;
        mos_tcl12i_ns_qual(iPtr, pat, NULL, 0, &ns, &alt, &cauda);
        if (ns) mos_tcl12i_var_nomes(iPtr, &ns->vars, cauda, 0, l, ns);
    } else if (!ha_locais(f)) {
        Namespace *ns = f->nsPtr;
        mos_tcl12i_var_nomes(iPtr, &ns->vars, pat, 0, l, NULL);
        if (ns != iPtr->globalNs) {
            Tcl_Obj *g = Tcl_NewObj();
            Tcl_IncrRefCount(g);
            mos_tcl12i_var_nomes(iPtr, &iPtr->globalNs->vars, pat, 0, g, NULL);
            int n;
            Tcl_Obj **ev;
            Tcl_ListObjGetElements(NULL, g, &n, &ev);
            for (int i = 0; i < n; i++)
                if (!Tcl_FindHashEntry(&ns->vars, Tcl_GetString(ev[i]))) Tcl_ListObjAppendElement(NULL, l, ev[i]);
            Tcl_DecrRefCount(g);
        }
    } else mos_tcl12i_var_nomes(iPtr, f->locais, pat, 0, l, NULL);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
static int info_level(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc == 1) { Tcl_SetObjResult(interp, Tcl_NewIntObj(iPtr->varFramePtr->level)); return TCL_OK; }
    if (objc != 2) WNA(1, "?number?");
    int nivel;
    if (le_int(interp, objv[1], &nivel) != TCL_OK) return TCL_ERROR;
    if (nivel <= 0) nivel += iPtr->varFramePtr->level;
    CallFrame *f = iPtr->varFramePtr;
    while (f && f->level != nivel) f = f->callerVarPtr;
    if (!f || nivel <= 0) {
        if (!(f && nivel == 0)) {
            mos_tcl12i_msg(interp, "bad level \"%s\"", Tcl_GetString(objv[1]));
            return TCL_ERROR;
        }
    }
    Tcl_SetObjResult(interp, Tcl_NewListObj(f->objc, f->objv));
    return TCL_OK;
}
static int info_simples(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], Tcl_Obj *r) {
    if (objc != 1) { if (r) { Tcl_IncrRefCount(r); Tcl_DecrRefCount(r); } WNA(1, NULL); }
    if (!r) return TCL_ERROR;
    Tcl_SetObjResult(interp, r);
    return TCL_OK;
}
static int info_hostname(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    char b[256];
    if (objc != 1) WNA(1, NULL);
    if (gethostname(b, sizeof b) != 0) { mos_tcl12i_msg(interp, "unable to determine name of host"); return TCL_ERROR; }
    b[sizeof b - 1] = 0;
    return info_simples(interp, objc, objv, Tcl_NewStringObj(b, -1));
}
static int info_library(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    Tcl_Obj *v = Tcl_GetVar2Ex(interp, "tcl_library", NULL, TCL_GLOBAL_ONLY);
    if (!v) { mos_tcl12i_msg(interp, "no library has been specified for Tcl"); return TCL_ERROR; }
    return info_simples(interp, objc, objv, v);
}
static int info_nameofexecutable(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    const char *n = Tcl_GetNameOfExecutable();
    return info_simples(interp, objc, objv, Tcl_NewStringObj(n ? n : "", -1));
}
static int info_patchlevel(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    return info_simples(interp, objc, objv, Tcl_GetVar2Ex(interp, "tcl_patchLevel", NULL, TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG));
}
static int info_tclversion(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    return info_simples(interp, objc, objv, Tcl_GetVar2Ex(interp, "tcl_version", NULL, TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG));
}
static int info_sharedlibextension(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) WNA(1, NULL);
    return info_simples(interp, objc, objv, Tcl_NewStringObj(".dylib", -1));
}
static int info_script(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Interp *iPtr = IP(interp);
    if (objc > 2) WNA(1, "?filename?");
    if (objc == 2) {
        Tcl_IncrRefCount(objv[1]);
        if (iPtr->scriptFile) Tcl_DecrRefCount(iPtr->scriptFile);
        iPtr->scriptFile = objv[1];
    }
    Tcl_SetObjResult(interp, iPtr->scriptFile ? iPtr->scriptFile : Tcl_NewObj());
    return TCL_OK;
}
static int info_functions(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc > 2) WNA(1, "?pattern?");
    Tcl_Obj *l = Tcl_ListMathFuncs(interp, objc == 2 ? Tcl_GetString(objv[1]) : NULL);
    if (!l) return TCL_ERROR;
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}

/* ================================================================ trace */
static const char *const g_opsVar[] = {"array", "read", "unset", "write", NULL};
static const int g_bitsVar[] = {TCL_TRACE_ARRAY, TCL_TRACE_READS, TCL_TRACE_UNSETS, TCL_TRACE_WRITES};
static const char *const g_opsCmd[] = {"delete", "rename", NULL};
static const int g_bitsCmd[] = {TCL_TRACE_DELETE, TCL_TRACE_RENAME};
static const char *const g_opsExec[] = {"enter", "leave", "enterstep", "leavestep", NULL};
static const int g_bitsExec[] = {1, 2, 4, 8};

typedef struct TrScript {
    int ops;                         /* operações pedidas pelo usuário */
    int reg;                         /* flags passados ao Tcl_TraceVar2/Tcl_TraceCommand */
    int antigo;                      /* criado por "trace variable" */
    int refs, removido;
    Tcl_Obj *cmd;
} TrScript;
static void tr_solta(TrScript *t) {
    if (t->refs == 0 && t->removido) {
        Tcl_DecrRefCount(t->cmd);
        Tcl_Free((char *)t);
    }
}
static char *tr_var(ClientData cd, Tcl_Interp *interp, const char *n1, const char *n2, int flags) {
    TrScript *t = cd;
    char *r = NULL;
    if (!(flags & TCL_INTERP_DESTROYED) && !t->removido && (t->ops & flags)) {
        const char *op = (flags & TCL_TRACE_ARRAY) ? "array" : (flags & TCL_TRACE_READS) ? "read"
                       : (flags & TCL_TRACE_WRITES) ? "write" : "unset";
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        Tcl_DStringAppend(&ds, Tcl_GetString(t->cmd), -1);
        Tcl_DStringAppendElement(&ds, n1);
        Tcl_DStringAppendElement(&ds, n2 ? n2 : "");
        Tcl_DStringAppendElement(&ds, op);
        t->refs++;
        int code = Tcl_EvalEx(interp, Tcl_DStringValue(&ds), Tcl_DStringLength(&ds), 0);
        t->refs--;
        Tcl_DStringFree(&ds);
        if (code != TCL_OK && code != TCL_RETURN && !(flags & TCL_TRACE_UNSETS)) {
            Tcl_Obj *o = Tcl_GetObjResult(interp);
            Tcl_IncrRefCount(o);
            r = (char *)o;
        }
    }
    if (flags & TCL_TRACE_DESTROYED) t->removido = 1;
    tr_solta(t);
    return r;
}
static void tr_cmd(ClientData cd, Tcl_Interp *interp, const char *velho, const char *novo, int flags) {
    TrScript *t = cd;
    if (!(flags & TCL_INTERP_DESTROYED) && !t->removido && (t->ops & flags)) {
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        Tcl_DStringAppend(&ds, Tcl_GetString(t->cmd), -1);
        Tcl_DStringAppendElement(&ds, velho);
        Tcl_DStringAppendElement(&ds, novo ? novo : "");
        Tcl_DStringAppendElement(&ds, (flags & TCL_TRACE_RENAME) ? "rename" : "delete");
        t->refs++;
        Tcl_EvalEx(interp, Tcl_DStringValue(&ds), Tcl_DStringLength(&ds), 0);   /* erros ignorados, como no Tcl */
        t->refs--;
        Tcl_DStringFree(&ds);
    }
    if (flags & TCL_TRACE_DESTROYED) t->removido = 1;
    tr_solta(t);
}
/* lista de operações → bits */
static int le_ops(Tcl_Interp *interp, Tcl_Obj *o, const char *const *nomes, const int *bits, const char *todas, int *out) {
    int n;
    Tcl_Obj **ev;
    if (Tcl_ListObjGetElements(interp, o, &n, &ev) != TCL_OK) return TCL_ERROR;
    if (n == 0) {
        mos_tcl12i_msg(interp, "bad operation list \"\": must be one or more of %s", todas);
        return TCL_ERROR;
    }
    *out = 0;
    for (int i = 0; i < n; i++) {
        int k;
        if (mos_tcl12i_indice(interp, ev[i], nomes, "operation", &k) != TCL_OK) return TCL_ERROR;
        *out |= bits[k];
    }
    return TCL_OK;
}
static Tcl_Obj *ops_lista(int ops, const char *const *nomes, const int *bits) {
    Tcl_Obj *l = Tcl_NewObj();
    for (int i = 0; nomes[i]; i++) if (ops & bits[i]) Tcl_ListObjAppendElement(NULL, l, Tcl_NewStringObj(nomes[i], -1));
    return l;
}
static Tcl_Obj *ops_letras(int ops) {
    char b[8];
    int n = 0;
    if (ops & TCL_TRACE_READS) b[n++] = 'r';
    if (ops & TCL_TRACE_WRITES) b[n++] = 'w';
    if (ops & TCL_TRACE_UNSETS) b[n++] = 'u';
    if (ops & TCL_TRACE_ARRAY) b[n++] = 'a';
    return Tcl_NewStringObj(b, n);
}
static int var_add(Tcl_Interp *interp, const char *nome, int ops, Tcl_Obj *cmd, int antigo) {
    TrScript *t = (TrScript *)Tcl_Alloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->ops = ops;
    t->antigo = antigo;
    t->reg = ops | TCL_TRACE_UNSETS | TCL_TRACE_RESULT_OBJECT;
    t->cmd = Tcl_DuplicateObj(cmd);
    Tcl_IncrRefCount(t->cmd);
    if (Tcl_TraceVar2(interp, nome, NULL, t->reg, tr_var, t) != TCL_OK) {
        Tcl_DecrRefCount(t->cmd);
        Tcl_Free((char *)t);
        return TCL_ERROR;
    }
    return TCL_OK;
}
static void var_remove(Tcl_Interp *interp, const char *nome, int ops, Tcl_Obj *cmd) {
    for (ClientData cd = NULL; (cd = Tcl_VarTraceInfo2(interp, nome, NULL, 0, tr_var, cd)) != NULL;) {
        TrScript *t = cd;
        if (t->ops != ops || t->removido || strcmp(Tcl_GetString(t->cmd), Tcl_GetString(cmd))) continue;
        Tcl_UntraceVar2(interp, nome, NULL, t->reg, tr_var, t);
        t->removido = 1;
        tr_solta(t);
        break;
    }
}
static Tcl_Obj *var_info(Tcl_Interp *interp, const char *nome, int letras) {
    Tcl_Obj *l = Tcl_NewObj();
    for (ClientData cd = NULL; (cd = Tcl_VarTraceInfo2(interp, nome, NULL, 0, tr_var, cd)) != NULL;) {
        TrScript *t = cd;
        if (t->removido) continue;
        Tcl_Obj *par[2];
        par[0] = letras ? ops_letras(t->ops) : ops_lista(t->ops, g_opsVar, g_bitsVar);
        par[1] = t->cmd;
        Tcl_ListObjAppendElement(NULL, l, Tcl_NewListObj(2, par));
    }
    return l;
}
static int trace_variable(Tcl_Interp *interp, int acao, int objc, Tcl_Obj *const objv[]) {
    const char *todas = "array, read, unset, or write";
    if (acao == 2) {                                   /* info */
        if (objc != 4) WNA(3, "name");
        Tcl_SetObjResult(interp, var_info(interp, Tcl_GetString(objv[3]), 0));
        return TCL_OK;
    }
    if (objc != 6) WNA(3, "name opList command");
    int ops;
    if (le_ops(interp, objv[4], g_opsVar, g_bitsVar, todas, &ops) != TCL_OK) return TCL_ERROR;
    if (acao == 0) return var_add(interp, Tcl_GetString(objv[3]), ops, objv[5], 0);
    var_remove(interp, Tcl_GetString(objv[3]), ops, objv[5]);
    return TCL_OK;
}
static int trace_command(Tcl_Interp *interp, int acao, int objc, Tcl_Obj *const objv[]) {
    if (acao == 2) {
        if (objc != 4) WNA(3, "name");
        const char *nome = Tcl_GetString(objv[3]);
        if (!Tcl_FindCommand(interp, nome, NULL, TCL_LEAVE_ERR_MSG)) return TCL_ERROR;
        Tcl_Obj *l = Tcl_NewObj();
        for (ClientData cd = NULL; (cd = Tcl_CommandTraceInfo(interp, nome, 0, tr_cmd, cd)) != NULL;) {
            TrScript *t = cd;
            if (t->removido) continue;
            Tcl_Obj *par[2] = {ops_lista(t->ops, g_opsCmd, g_bitsCmd), t->cmd};
            Tcl_ListObjAppendElement(NULL, l, Tcl_NewListObj(2, par));
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    if (objc != 6) WNA(3, "name opList command");
    int ops;
    if (le_ops(interp, objv[4], g_opsCmd, g_bitsCmd, "delete or rename", &ops) != TCL_OK) return TCL_ERROR;
    const char *nome = Tcl_GetString(objv[3]);
    if (acao == 0) {
        TrScript *t = (TrScript *)Tcl_Alloc(sizeof *t);
        memset(t, 0, sizeof *t);
        t->ops = ops;
        t->reg = ops | TCL_TRACE_DELETE;
        t->cmd = Tcl_DuplicateObj(objv[5]);
        Tcl_IncrRefCount(t->cmd);
        if (Tcl_TraceCommand(interp, nome, t->reg, tr_cmd, t) != TCL_OK) {
            Tcl_DecrRefCount(t->cmd);
            Tcl_Free((char *)t);
            return TCL_ERROR;
        }
        return TCL_OK;
    }
    for (ClientData cd = NULL; (cd = Tcl_CommandTraceInfo(interp, nome, 0, tr_cmd, cd)) != NULL;) {
        TrScript *t = cd;
        if (t->ops != ops || t->removido || strcmp(Tcl_GetString(t->cmd), Tcl_GetString(objv[5]))) continue;
        Tcl_UntraceCommand(interp, nome, t->reg, tr_cmd, t);
        t->removido = 1;
        tr_solta(t);
        break;
    }
    return TCL_OK;
}
static int trace_execution(Tcl_Interp *interp, int acao, int objc, Tcl_Obj *const objv[]) {
    if (acao == 2 ? objc != 4 : objc != 6) WNA(3, acao == 2 ? "name" : "name opList command");
    Command *c = (Command *)Tcl_GetCommandFromObj(interp, objv[3]);
    if (!c) {
        mos_tcl12i_msg(interp, "unknown command \"%s\"", Tcl_GetString(objv[3]));
        return TCL_ERROR;
    }
    if (acao == 2) {
        Tcl_Obj *l = Tcl_NewObj();
        for (ExecCmdTrace *t = c->execTraces; t; t = t->prox) {
            if (!t->flags) continue;
            Tcl_Obj *par[2] = {ops_lista(t->flags, g_opsExec, g_bitsExec), t->script};
            Tcl_ListObjAppendElement(NULL, l, Tcl_NewListObj(2, par));
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    int ops;
    if (le_ops(interp, objv[4], g_opsExec, g_bitsExec, "enter, leave, enterstep, or leavestep", &ops) != TCL_OK)
        return TCL_ERROR;
    if (acao == 0) {
        ExecCmdTrace *t = (ExecCmdTrace *)Tcl_Alloc(sizeof *t);
        t->flags = ops;
        t->script = Tcl_DuplicateObj(objv[5]);
        Tcl_IncrRefCount(t->script);
        t->ativo = 0;
        t->prox = c->execTraces;
        c->execTraces = t;
        return TCL_OK;
    }
    for (ExecCmdTrace **pp = &c->execTraces; *pp; pp = &(*pp)->prox) {
        ExecCmdTrace *t = *pp;
        if (t->flags != ops || strcmp(Tcl_GetString(t->script), Tcl_GetString(objv[5]))) continue;
        if (t->ativo) { t->flags = 0; break; }        /* em execução: some depois, com o comando */
        *pp = t->prox;
        Tcl_DecrRefCount(t->script);
        Tcl_Free((char *)t);
        break;
    }
    return TCL_OK;
}
static int le_letras(Tcl_Interp *interp, Tcl_Obj *o, int *ops) {
    const char *s = Tcl_GetString(o);
    int ok = *s != 0;
    *ops = 0;
    for (const char *p = s; *p && ok; p++) {
        if (*p == 'r') *ops |= TCL_TRACE_READS;
        else if (*p == 'w') *ops |= TCL_TRACE_WRITES;
        else if (*p == 'u') *ops |= TCL_TRACE_UNSETS;
        else if (*p == 'a') *ops |= TCL_TRACE_ARRAY;
        else ok = 0;
    }
    if (!ok) {
        mos_tcl12i_msg(interp, "bad operations \"%s\": should be one or more of rwua", s);
        return TCL_ERROR;
    }
    return TCL_OK;
}
static int cmd_trace(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const ops[] = {"add", "info", "remove", "variable", "vdelete", "vinfo", NULL};
    static const char *const tipos[] = {"execution", "command", "variable", NULL};
    if (objc < 2) WNA(1, "option ?arg arg ...?");
    int op;
    if (mos_tcl12i_indice(interp, objv[1], ops, "option", &op) != TCL_OK) return TCL_ERROR;
    if (op <= 2) {
        int acao = op == 0 ? 0 : op == 2 ? 1 : 2;     /* 0 add, 1 remove, 2 info */
        if (objc < 3) WNA(2, acao == 2 ? "type name" : "type ?arg arg ...?");
        int tipo;
        if (mos_tcl12i_indice(interp, objv[2], tipos, "option", &tipo) != TCL_OK) return TCL_ERROR;
        if (tipo == 0) return trace_execution(interp, acao, objc, objv);
        if (tipo == 1) return trace_command(interp, acao, objc, objv);
        return trace_variable(interp, acao, objc, objv);
    }
    if (op == 5) {
        if (objc != 3) WNA(2, "name");
        Tcl_SetObjResult(interp, var_info(interp, Tcl_GetString(objv[2]), 1));
        return TCL_OK;
    }
    if (objc != 5) WNA(2, "name ops command");
    int bits;
    if (le_letras(interp, objv[3], &bits) != TCL_OK) return TCL_ERROR;
    if (op == 3) return var_add(interp, Tcl_GetString(objv[2]), bits, objv[4], 1);
    var_remove(interp, Tcl_GetString(objv[2]), bits, objv[4]);
    return TCL_OK;
}

/* ================================================================ registro */
typedef struct { const char *nome; Tcl_ObjCmdProc *proc; } Reg;
static const Reg g_cmds[] = {
    {"set", cmd_set}, {"unset", cmd_unset}, {"global", cmd_global}, {"upvar", cmd_upvar},
    {"uplevel", cmd_uplevel}, {"variable", cmd_variable}, {"proc", Tcl_ProcObjCmd}, {"apply", cmd_apply},
    {"return", cmd_return}, {"break", cmd_break}, {"continue", cmd_continue}, {"error", cmd_error},
    {"catch", cmd_catch}, {"if", cmd_if}, {"while", cmd_while}, {"for", cmd_for}, {"foreach", cmd_foreach},
    {"eval", cmd_eval}, {"rename", cmd_rename}, {"namespace", mos_tcl12i_ns_cmd}, {"array", cmd_array},
    {"incr", cmd_incr}, {"append", cmd_append}, {"lappend", cmd_lappend}, {"subst", cmd_subst},
    {"switch", cmd_switch}, {"exit", cmd_exit}, {"time", cmd_time}, {NULL, NULL}};
static const Reg g_info[] = {
    {"args", info_args}, {"body", info_body}, {"cmdcount", info_cmdcount}, {"commands", info_commands},
    {"complete", info_complete}, {"default", info_default}, {"exists", info_exists},
    {"functions", info_functions}, {"globals", info_globals}, {"hostname", info_hostname},
    {"level", info_level}, {"library", info_library}, {"locals", info_locals},
    {"nameofexecutable", info_nameofexecutable}, {"patchlevel", info_patchlevel}, {"procs", info_procs},
    {"script", info_script}, {"sharedlibextension", info_sharedlibextension},
    {"tclversion", info_tclversion}, {"vars", info_vars}, {NULL, NULL}};

void mos_tcl12i_cmds_registra(Tcl_Interp *interp) {
    Tcl_DString ds;
    for (const Reg *r = g_cmds; r->nome; r++) {
        Tcl_DStringInit(&ds);
        Tcl_DStringAppend(&ds, "::", 2);
        Tcl_DStringAppend(&ds, r->nome, -1);
        Tcl_CreateObjCommand(interp, Tcl_DStringValue(&ds), r->proc, NULL, NULL);
        Tcl_DStringFree(&ds);
    }
    Tcl_Namespace *ns = Tcl_CreateNamespace(interp, "::tcl::info", NULL, NULL);
    if (!ns) return;
    for (const Reg *r = g_info; r->nome; r++) {
        Tcl_DStringInit(&ds);
        Tcl_DStringAppend(&ds, "::tcl::info::", -1);
        Tcl_DStringAppend(&ds, r->nome, -1);
        Tcl_CreateObjCommand(interp, Tcl_DStringValue(&ds), r->proc, NULL, NULL);
        Tcl_DStringFree(&ds);
    }
    Tcl_Export(interp, ns, "*", 0);
    Tcl_CreateEnsemble(interp, "::info", ns, TCL_ENSEMBLE_PREFIX);
}
void mos_tcl12i_trace_cmds_registra(Tcl_Interp *interp) {
    Tcl_CreateObjCommand(interp, "::trace", cmd_trace, NULL, NULL);
}
