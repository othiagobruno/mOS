/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), interpretador, parte 4 (onda 12): variáveis (escalares, arrays,
 * locais de proc e de namespace, com a busca relativa do 8.5), traces de variável (read/write/unset/array,
 * na ordem e com as mensagens do Tcl), Tcl_LinkVar, upvar, quadros de chamada, procs (proc/apply) e o
 * array env ligado ao ambiente do processo. Código original do mOS.
 */
#include "tcl_onda12_int.h"

extern char **environ;

static const char g_semVar[] = "no such variable";
static const char g_ehArray[] = "variable is array";
static const char g_naoArray[] = "variable isn't array";
static const char g_semElem[] = "no such element in array";
static const char g_elemMorto[] = "upvar refers to element in deleted array";
static const char g_varMorta[] = "upvar refers to variable in deleted namespace";
static const char g_semNs[] = "parent namespace doesn't exist";
static const char g_ehElem[] = "name refers to an element in an array";

static void var_erro(Tcl_Interp *interp, const char *p1, const char *p2, const char *op, const char *motivo) {
    Tcl_ResetResult(interp);
    if (p2) mos_tcl12i_msg(interp, "can't %s \"%s(%s)\": %s", op, p1, p2, motivo);
    else mos_tcl12i_msg(interp, "can't %s \"%s\": %s", op, p1, motivo);
}

/* ================================================================ criação e limpeza */
static Var *var_nova(Tcl_HashTable *t, const char *nome, Namespace *ns, int *novo) {
    Tcl_HashEntry *h = Tcl_CreateHashEntry(t, nome, novo);
    if (!*novo) return Tcl_GetHashValue(h);
    Var *v = (Var *)Tcl_Alloc(sizeof *v);
    memset(v, 0, sizeof *v);
    v->hPtr = h;
    v->nsPtr = ns;
    Tcl_SetHashValue(h, v);
    return v;
}
static const char *var_chave(Var *v) { return v->hPtr ? v->hPtr->key.string : ""; }
static void apaga_buscas(Var *arr) {
    while (arr->buscas) {
        ArrSearch *b = arr->buscas;
        arr->buscas = b->seg;
        Tcl_Free((char *)b);
    }
}
/* tira a variável indefinida e sem uso da tabela (TclCleanupVar) */
static void var_limpa(Var *v, Var *arr) {
    if (VAR_INDEFINIDA(v) && !v->traces && v->refCount == 0 && !(v->flags & (VAR_TRACE_ATIVO | VAR_NS))) {
        if (v->hPtr) Tcl_DeleteHashEntry(v->hPtr);
        Tcl_Free((char *)v);
    }
    if (arr && VAR_INDEFINIDA(arr) && !arr->traces && arr->refCount == 0 && !(arr->flags & (VAR_TRACE_ATIVO | VAR_NS))) {
        if (arr->hPtr) Tcl_DeleteHashEntry(arr->hPtr);
        Tcl_Free((char *)arr);
    }
}
void mos_tcl12i_var_solta(Var *v) {
    if (--v->refCount <= 0) { v->refCount = 0; var_limpa(v, NULL); }
}

/* ================================================================ busca */
/* TclLookupSimpleVar: o nome de uma variável (sem índice) no quadro atual */
static Var *busca_simples(Interp *iPtr, const char *nome, int flags, int cria, const char **motivo) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    CallFrame *f = iPtr->varFramePtr;
    Namespace *ctx = (flags & TCL_GLOBAL_ONLY) ? iPtr->globalNs : f->nsPtr;
    *motivo = g_semVar;
    if (iPtr->resolvers || ctx->varResProc) {
        Tcl_Var r = NULL;
        int code = TCL_CONTINUE;
        for (Resolver *rs = iPtr->resolvers; rs && code == TCL_CONTINUE; rs = rs->prox)
            if (rs->varProc) code = rs->varProc(interp, nome, (Tcl_Namespace *)ctx, flags, &r);
        if (code == TCL_CONTINUE && ctx->varResProc) code = ctx->varResProc(interp, nome, (Tcl_Namespace *)ctx, flags, &r);
        if (code == TCL_OK) return (Var *)r;
        if (code == TCL_ERROR) { *motivo = NULL; return NULL; }
    }
    if ((flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) || !f->isProc || strstr(nome, "::")) {
        Namespace *ns, *alt;
        const char *cauda;
        mos_tcl12i_ns_qual(iPtr, nome, NULL, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY), &ns, &alt, &cauda);
        Tcl_HashEntry *h = NULL;
        if (cauda) {
            if (ns && !(ns->flags & NS_MORTO)) h = Tcl_FindHashEntry(&ns->vars, cauda);
            if (!h && alt) h = Tcl_FindHashEntry(&alt->vars, cauda);
        }
        if (h) return Tcl_GetHashValue(h);
        if (!cria) return NULL;
        if (!ns || (ns->flags & NS_MORTO)) { *motivo = g_semNs; return NULL; }
        if (strchr(cauda, '(')) { *motivo = g_ehElem; return NULL; }
        int novo;
        return var_nova(&ns->vars, cauda, ns, &novo);
    }
    if (f->locais) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(f->locais, nome);
        if (h) return Tcl_GetHashValue(h);
    }
    if (!cria) return NULL;
    if (!f->locais) {
        f->locais = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
        Tcl_InitHashTable(f->locais, TCL_STRING_KEYS);
    }
    int novo;
    return var_nova(f->locais, nome, NULL, &novo);
}
Var *mos_tcl12i_var_busca(Interp *iPtr, const char *p1, const char *p2, int flags, const char *msg, int cria1,
                          int cria2, Var **arrOut) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    *arrOut = NULL;
    char pilha[128], *n1 = (char *)p1, *idx = (char *)p2;
    if (!p2) {
        const char *abre = strchr(p1, '(');
        size_t n = strlen(p1);
        if (abre && n > 0 && p1[n - 1] == ')') {
            size_t a = (size_t)(abre - p1);
            n1 = n + 1 <= sizeof pilha ? pilha : Tcl_Alloc((unsigned)n + 1);
            memcpy(n1, p1, n + 1);
            n1[a] = 0;
            n1[n - 1] = 0;
            idx = n1 + a + 1;
        }
    }
    const char *motivo;
    Var *v = busca_simples(iPtr, n1, flags, cria1, &motivo);
    Var *r = NULL;
    if (!v) {
        if ((flags & TCL_LEAVE_ERR_MSG) && motivo) var_erro(interp, n1, idx, msg, motivo);
        goto fim;
    }
    while (v->flags & VAR_LINK) v = v->link;
    if (!idx) { r = v; goto fim; }
    if (VAR_INDEFINIDA(v) && !v->arrayPtr) {
        if (!cria1) {
            if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, n1, idx, msg, g_semVar);
            goto fim;
        }
        if ((v->flags & VAR_MORTO) && v->nsPtr) {
            if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, n1, idx, msg, g_varMorta);
            goto fim;
        }
        v->flags |= VAR_ARRAY;
        v->arr = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
        Tcl_InitHashTable(v->arr, TCL_STRING_KEYS);
    } else if (!(v->flags & VAR_ARRAY)) {
        if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, n1, idx, msg, g_naoArray);
        goto fim;
    }
    Tcl_HashEntry *h = Tcl_FindHashEntry(v->arr, idx);
    if (h) { r = Tcl_GetHashValue(h); *arrOut = v; goto fim; }
    if (!cria2) {
        if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, n1, idx, msg, g_semElem);
        goto fim;
    }
    if (v->buscas) apaga_buscas(v);
    int novo;
    r = var_nova(v->arr, idx, NULL, &novo);
    r->arrayPtr = v;
    *arrOut = v;
fim:
    if (n1 != p1 && n1 != pilha) Tcl_Free(n1);
    return r;
}

/* ================================================================ traces de variável */
static const char *op_de(int flags) {
    if (flags & TCL_TRACE_READS) return "read";
    if (flags & TCL_TRACE_WRITES) return "set";
    if (flags & TCL_TRACE_UNSETS) return "unset";
    return "trace array";
}
static int chama_lista(Interp *iPtr, Var *v, const char *p1, const char *p2, int flags, char **msgOut,
                       Tcl_InterpState *st) {
    VarTraceAtivo at;
    at.var = v;
    at.ant = iPtr->varTracesAtivos;
    iPtr->varTracesAtivos = &at;
    int erro = 0;
    for (VarTrace *t = v->traces; t; t = at.prox) {
        at.prox = t->prox;
        if (!(t->flags & flags)) continue;
        if (!*st) *st = Tcl_SaveInterpState((Tcl_Interp *)iPtr, TCL_OK);
        int fl = flags;
        if (iPtr->flags & I_APAGADO) fl |= TCL_INTERP_DESTROYED;
        char *r = t->proc(t->cd, (Tcl_Interp *)iPtr, p1, p2, fl);
        if (!r) continue;
        if (flags & TCL_TRACE_UNSETS) {          /* erro em trace de unset é ignorado */
            if (t->flags & TCL_TRACE_RESULT_DYNAMIC) Tcl_Free(r);
            else if (t->flags & TCL_TRACE_RESULT_OBJECT) Tcl_DecrRefCount((Tcl_Obj *)r);
            continue;
        }
        const char *s;
        if (t->flags & TCL_TRACE_RESULT_OBJECT) s = Tcl_GetString((Tcl_Obj *)r);
        else s = r;
        size_t n = strlen(s);
        *msgOut = Tcl_Alloc((unsigned)n + 1);
        memcpy(*msgOut, s, n + 1);
        if (t->flags & TCL_TRACE_RESULT_DYNAMIC) Tcl_Free(r);
        else if (t->flags & TCL_TRACE_RESULT_OBJECT) Tcl_DecrRefCount((Tcl_Obj *)r);
        erro = 1;
        break;
    }
    iPtr->varTracesAtivos = at.ant;
    return erro;
}
/* TclCallVarTraces: traces do array e depois da variável. Devolve TCL_ERROR se um trace falhou. */
int mos_tcl12i_var_traces(Interp *iPtr, Var *arr, Var *v, const char *p1, const char *p2, int flags, int erro,
                          const char *oper) {
    if (v->flags & VAR_TRACE_ATIVO) return TCL_OK;
    if (!v->traces && !(arr && arr->traces && !(arr->flags & VAR_TRACE_ATIVO))) return TCL_OK;
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    /* nome "a(b)" sem part2: separa para os traces */
    char pilha[128], *n1 = (char *)p1;
    const char *n2 = p2;
    if (!p2) {
        const char *abre = strchr(p1, '(');
        size_t n = strlen(p1);
        if (abre && n > 0 && p1[n - 1] == ')') {
            n1 = n + 1 <= sizeof pilha ? pilha : Tcl_Alloc((unsigned)n + 1);
            memcpy(n1, p1, n + 1);
            n1[abre - p1] = 0;
            n1[n - 1] = 0;
            n2 = n1 + (abre - p1) + 1;
        }
    }
    v->flags |= VAR_TRACE_ATIVO;
    v->refCount++;
    if (arr) arr->refCount++;
    char *msg = NULL;
    Tcl_InterpState st = NULL;
    int falhou = 0;
    if (arr && arr->traces && !(arr->flags & VAR_TRACE_ATIVO)) {
        arr->flags |= VAR_TRACE_ATIVO;
        falhou = chama_lista(iPtr, arr, n1, n2, flags, &msg, &st);
        arr->flags &= ~VAR_TRACE_ATIVO;
    }
    if (!falhou) {
        int fl = flags;
        if (flags & TCL_TRACE_UNSETS) fl |= TCL_TRACE_DESTROYED;
        falhou = chama_lista(iPtr, v, n1, n2, fl, &msg, &st);
    }
    if (st) {
        if (falhou) Tcl_DiscardInterpState(st);
        else Tcl_RestoreInterpState(interp, st);
    }
    if (falhou) {
        if (erro) var_erro(interp, n1, n2, oper ? oper : op_de(flags), msg);
        Tcl_Free(msg);
    }
    v->flags &= ~VAR_TRACE_ATIVO;
    v->refCount--;
    if (arr) arr->refCount--;
    if (n1 != p1 && n1 != pilha) Tcl_Free(n1);
    return falhou ? TCL_ERROR : TCL_OK;
}

/* ================================================================ leitura, escrita e unset */
Tcl_Obj *mos_tcl12i_var_le(Interp *iPtr, Var *v, Var *arr, const char *p1, const char *p2, int flags) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    int esc = flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY);
    if ((v->traces || (arr && arr->traces)) &&
        mos_tcl12i_var_traces(iPtr, arr, v, p1, p2, esc | TCL_TRACE_READS, flags & TCL_LEAVE_ERR_MSG, "read") != TCL_OK) {
        var_limpa(v, arr);
        return NULL;
    }
    if (!(v->flags & VAR_ARRAY) && v->value) return v->value;
    if (flags & TCL_LEAVE_ERR_MSG) {
        const char *m = g_semVar;
        if (VAR_INDEFINIDA(v) && arr && !VAR_INDEFINIDA(arr)) m = g_semElem;
        else if (v->flags & VAR_ARRAY) m = g_ehArray;
        var_erro(interp, p1, p2, "read", m);
    }
    var_limpa(v, arr);
    return NULL;
}
Tcl_Obj *mos_tcl12i_var_escreve(Interp *iPtr, Var *v, Var *arr, const char *p1, const char *p2, Tcl_Obj *val,
                                int flags) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    int esc = flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY);
    if (v->flags & VAR_MORTO) {                 /* upvar para algo que já foi apagado */
        if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, p1, p2, "set", v->nsPtr ? g_varMorta : g_elemMorto);
        return NULL;
    }
    if (v->flags & VAR_ARRAY) {
        if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, p1, p2, "set", g_ehArray);
        var_limpa(v, arr);
        return NULL;
    }
    Tcl_IncrRefCount(val);
    /* append/lappend lê antes (dispara os traces de leitura) */
    if ((flags & (TCL_APPEND_VALUE | TCL_LIST_ELEMENT)) && (v->traces || (arr && arr->traces))) {
        if (mos_tcl12i_var_traces(iPtr, arr, v, p1, p2, esc | TCL_TRACE_READS, flags & TCL_LEAVE_ERR_MSG, "read") != TCL_OK) {
            Tcl_DecrRefCount(val);
            var_limpa(v, arr);
            return NULL;
        }
    }
    Tcl_Obj *velho = v->value;
    if (flags & TCL_LIST_ELEMENT) {
        Tcl_Obj *l;
        if (!velho || !(flags & TCL_APPEND_VALUE)) l = Tcl_NewObj();
        else if (Tcl_IsShared(velho)) l = Tcl_DuplicateObj(velho);
        else l = velho;
        if (l != velho) Tcl_IncrRefCount(l);
        if (Tcl_ListObjAppendElement(interp, l, val) != TCL_OK) {
            if (l != velho) Tcl_DecrRefCount(l);
            Tcl_DecrRefCount(val);
            var_limpa(v, arr);
            return NULL;
        }
        if (l != velho) { v->value = l; if (velho) Tcl_DecrRefCount(velho); }
    } else if ((flags & TCL_APPEND_VALUE) && velho) {
        if (Tcl_IsShared(velho)) {
            Tcl_Obj *d = Tcl_DuplicateObj(velho);
            Tcl_IncrRefCount(d);
            Tcl_DecrRefCount(velho);
            v->value = velho = d;
        }
        Tcl_AppendObjToObj(velho, val);
    } else if (val != velho) {
        v->value = val;
        Tcl_IncrRefCount(val);
        if (velho) Tcl_DecrRefCount(velho);
    }
    if ((v->traces || (arr && arr->traces)) &&
        mos_tcl12i_var_traces(iPtr, arr, v, p1, p2, esc | TCL_TRACE_WRITES, flags & TCL_LEAVE_ERR_MSG, "set") != TCL_OK) {
        Tcl_DecrRefCount(val);
        var_limpa(v, arr);
        return NULL;
    }
    Tcl_Obj *r = (!(v->flags & VAR_ARRAY) && v->value) ? v->value : val;
    Tcl_DecrRefCount(val);
    return r;
}
static void apaga_array(Interp *iPtr, const char *nome, Tcl_HashTable *t, int flags);
/* UnsetVarStruct: a variável fica indefinida, os traces de unset rodam e o valor/elementos saem */
static void desfaz(Interp *iPtr, Var *v, Var *arr, const char *p1, const char *p2, int flags) {
    Var copia = *v;
    v->value = NULL;
    v->arr = NULL;
    v->flags &= ~VAR_ARRAY;
    v->traces = NULL;
    v->buscas = NULL;
    if (copia.buscas) apaga_buscas(&copia);
    if (copia.traces || (arr && arr->traces)) {
        copia.flags &= ~VAR_TRACE_ATIVO;
        copia.refCount = 1;
        v->refCount++;
        mos_tcl12i_var_traces(iPtr, arr, &copia, p1, p2, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | TCL_TRACE_UNSETS, 0, NULL);
        v->refCount--;
        while (copia.traces) { VarTrace *t = copia.traces; copia.traces = t->prox; Tcl_Free((char *)t); }
        for (VarTraceAtivo *a = iPtr->varTracesAtivos; a; a = a->ant) if (a->var == &copia || a->var == v) a->prox = NULL;
    }
    if ((copia.flags & VAR_ARRAY) && copia.arr) {
        apaga_array(iPtr, p1, copia.arr, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | TCL_TRACE_UNSETS);
        Tcl_DeleteHashTable(copia.arr);
        Tcl_Free((char *)copia.arr);
    }
    if (copia.value) Tcl_DecrRefCount(copia.value);
}
static void apaga_array(Interp *iPtr, const char *nome, Tcl_HashTable *t, int flags) {
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(t, &hs); h; h = Tcl_NextHashEntry(&hs)) {
        Var *e = Tcl_GetHashValue(h);
        if (e->value) { Tcl_DecrRefCount(e->value); e->value = NULL; }
        if (e->traces) {
            e->flags &= ~VAR_TRACE_ATIVO;
            mos_tcl12i_var_traces(iPtr, NULL, e, nome, h->key.string, flags, 0, NULL);
            while (e->traces) { VarTrace *tr = e->traces; e->traces = tr->prox; Tcl_Free((char *)tr); }
            for (VarTraceAtivo *a = iPtr->varTracesAtivos; a; a = a->ant) if (a->var == e) a->prox = NULL;
        }
        e->hPtr = NULL;
        e->arrayPtr = NULL;
        if (e->refCount == 0) Tcl_Free((char *)e);
        else e->flags |= VAR_MORTO;     /* um upvar ainda aponta para o elemento */
    }
}
void mos_tcl12i_var_tabela_apaga(Interp *iPtr, Tcl_HashTable *t, int flags) {
    for (int volta = 0; volta < 1000000; volta++) {
        Tcl_HashSearch hs;
        Tcl_HashEntry *h = Tcl_FirstHashEntry(t, &hs);
        if (!h) break;
        Var *v = Tcl_GetHashValue(h);
        v->refCount++;
        if (v->flags & VAR_LINK) {
            Var *alvo = v->link;
            v->flags &= ~VAR_LINK;
            v->link = NULL;
            mos_tcl12i_var_solta(alvo);
        } else {
            Tcl_Obj *nome = Tcl_NewObj();
            Tcl_IncrRefCount(nome);
            if (v->nsPtr) Tcl_GetVariableFullName((Tcl_Interp *)iPtr, (Tcl_Var)v, nome);
            else Tcl_AppendToObj(nome, h->key.string, -1);
            desfaz(iPtr, v, NULL, Tcl_GetString(nome), NULL, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY));
            Tcl_DecrRefCount(nome);
        }
        /* os traces criados durante o unset também saem */
        while (v->traces) { VarTrace *tr = v->traces; v->traces = tr->prox; Tcl_Free((char *)tr); }
        if (v->hPtr) { Tcl_DeleteHashEntry(v->hPtr); v->hPtr = NULL; }
        if (v->value) { Tcl_DecrRefCount(v->value); v->value = NULL; }
        if (--v->refCount <= 0) Tcl_Free((char *)v);
        else v->flags |= VAR_MORTO;
    }
}

/* ================================================================ API de variáveis */
Tcl_Obj *Tcl_GetVar2Ex(Tcl_Interp *interp, const char *p1, const char *p2, int flags) {
    Interp *iPtr = IP(interp);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, p1, p2, flags, "read", 0, 1, &arr);
    if (!v) return NULL;
    return mos_tcl12i_var_le(iPtr, v, arr, p1, p2, flags);
}
const char *Tcl_GetVar2(Tcl_Interp *interp, const char *p1, const char *p2, int flags) {
    Tcl_Obj *o = Tcl_GetVar2Ex(interp, p1, p2, flags);
    return o ? Tcl_GetString(o) : NULL;
}
const char *Tcl_GetVar(Tcl_Interp *interp, const char *name, int flags) { return Tcl_GetVar2(interp, name, NULL, flags); }
Tcl_Obj *Tcl_ObjGetVar2(Tcl_Interp *interp, Tcl_Obj *p1, Tcl_Obj *p2, int flags) {
    return Tcl_GetVar2Ex(interp, Tcl_GetString(p1), p2 ? Tcl_GetString(p2) : NULL, flags);
}
Tcl_Obj *Tcl_SetVar2Ex(Tcl_Interp *interp, const char *p1, const char *p2, Tcl_Obj *val, int flags) {
    Interp *iPtr = IP(interp);
    Var *arr;
    Tcl_IncrRefCount(val);
    Var *v = mos_tcl12i_var_busca(iPtr, p1, p2, flags, "set", 1, 1, &arr);
    Tcl_Obj *r = v ? mos_tcl12i_var_escreve(iPtr, v, arr, p1, p2, val, flags) : NULL;
    if (r == val && val->refCount == 1) { val->refCount--; return val; }   /* devolve sem a nossa referência */
    Tcl_DecrRefCount(val);
    return r;
}
const char *Tcl_SetVar2(Tcl_Interp *interp, const char *p1, const char *p2, const char *val, int flags) {
    Tcl_Obj *o = Tcl_SetVar2Ex(interp, p1, p2, Tcl_NewStringObj(val, -1), flags);
    return o ? Tcl_GetString(o) : NULL;
}
const char *Tcl_SetVar(Tcl_Interp *interp, const char *name, const char *val, int flags) {
    return Tcl_SetVar2(interp, name, NULL, val, flags);
}
Tcl_Obj *Tcl_ObjSetVar2(Tcl_Interp *interp, Tcl_Obj *p1, Tcl_Obj *p2, Tcl_Obj *val, int flags) {
    return Tcl_SetVar2Ex(interp, Tcl_GetString(p1), p2 ? Tcl_GetString(p2) : NULL, val, flags);
}
int Tcl_UnsetVar2(Tcl_Interp *interp, const char *p1, const char *p2, int flags) {
    Interp *iPtr = IP(interp);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, p1, p2, flags, "unset", 0, 0, &arr);
    if (!v) return TCL_ERROR;
    if (VAR_INDEFINIDA(v)) {
        if (flags & TCL_LEAVE_ERR_MSG) var_erro(interp, p1, p2, "unset", arr ? g_semElem : g_semVar);
        var_limpa(v, arr);
        return TCL_ERROR;
    }
    if (arr && arr->buscas) apaga_buscas(arr);
    v->refCount++;
    desfaz(iPtr, v, arr, p1, p2, flags);
    v->refCount--;
    v->flags &= ~VAR_NS;
    var_limpa(v, arr);
    return TCL_OK;
}
int Tcl_UnsetVar(Tcl_Interp *interp, const char *name, int flags) { return Tcl_UnsetVar2(interp, name, NULL, flags); }

int Tcl_TraceVar2(Tcl_Interp *interp, const char *p1, const char *p2, int flags, Tcl_VarTraceProc *proc, ClientData cd) {
    Interp *iPtr = IP(interp);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, p1, p2, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | TCL_LEAVE_ERR_MSG,
                                  "trace", 1, 1, &arr);
    if (!v) return TCL_ERROR;
    VarTrace *t = (VarTrace *)Tcl_Alloc(sizeof *t);
    t->proc = proc;
    t->cd = cd;
    t->flags = flags & (TCL_TRACE_READS | TCL_TRACE_WRITES | TCL_TRACE_UNSETS | TCL_TRACE_ARRAY |
                        TCL_TRACE_RESULT_DYNAMIC | TCL_TRACE_RESULT_OBJECT);
    t->prox = v->traces;
    v->traces = t;
    return TCL_OK;
}
int Tcl_TraceVar(Tcl_Interp *interp, const char *name, int flags, Tcl_VarTraceProc *proc, ClientData cd) {
    return Tcl_TraceVar2(interp, name, NULL, flags, proc, cd);
}
void Tcl_UntraceVar2(Tcl_Interp *interp, const char *p1, const char *p2, int flags, Tcl_VarTraceProc *proc, ClientData cd) {
    Interp *iPtr = IP(interp);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, p1, p2, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY), NULL, 0, 0, &arr);
    if (!v) return;
    int m = flags & (TCL_TRACE_READS | TCL_TRACE_WRITES | TCL_TRACE_UNSETS | TCL_TRACE_ARRAY |
                     TCL_TRACE_RESULT_DYNAMIC | TCL_TRACE_RESULT_OBJECT);
    for (VarTrace **pp = &v->traces; *pp; pp = &(*pp)->prox) {
        VarTrace *t = *pp;
        if (t->proc != proc || t->cd != cd || t->flags != m) continue;
        for (VarTraceAtivo *a = iPtr->varTracesAtivos; a; a = a->ant) if (a->prox == t) a->prox = t->prox;
        *pp = t->prox;
        Tcl_Free((char *)t);
        break;
    }
    var_limpa(v, arr);
}
void Tcl_UntraceVar(Tcl_Interp *interp, const char *name, int flags, Tcl_VarTraceProc *proc, ClientData cd) {
    Tcl_UntraceVar2(interp, name, NULL, flags, proc, cd);
}
ClientData Tcl_VarTraceInfo2(Tcl_Interp *interp, const char *p1, const char *p2, int flags, Tcl_VarTraceProc *proc,
                             ClientData prev) {
    Var *arr;
    Var *v = mos_tcl12i_var_busca(IP(interp), p1, p2, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY), NULL, 0, 0, &arr);
    if (!v) return NULL;
    VarTrace *t = v->traces;
    if (prev) for (; t; t = t->prox) if (t->proc == proc && t->cd == prev) { t = t->prox; break; }
    for (; t; t = t->prox) if (t->proc == proc) return t->cd;
    return NULL;
}
ClientData Tcl_VarTraceInfo(Tcl_Interp *interp, const char *name, int flags, Tcl_VarTraceProc *proc, ClientData prev) {
    return Tcl_VarTraceInfo2(interp, name, NULL, flags, proc, prev);
}
Tcl_Var Tcl_FindNamespaceVar(Tcl_Interp *interp, const char *name, Tcl_Namespace *ctx, int flags) {
    Interp *iPtr = IP(interp);
    Namespace *c = ctx ? (Namespace *)ctx : mos_tcl12i_ns_atual(iPtr);
    if (iPtr->resolvers || c->varResProc) {
        Tcl_Var r = NULL;
        int code = TCL_CONTINUE;
        for (Resolver *rs = iPtr->resolvers; rs && code == TCL_CONTINUE; rs = rs->prox)
            if (rs->varProc) code = rs->varProc(interp, name, (Tcl_Namespace *)c, flags, &r);
        if (code == TCL_CONTINUE && c->varResProc) code = c->varResProc(interp, name, (Tcl_Namespace *)c, flags, &r);
        if (code == TCL_OK) return r;
        if (code == TCL_ERROR) return NULL;
    }
    Namespace *ns, *alt;
    const char *cauda;
    mos_tcl12i_ns_qual(iPtr, name, c, flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY), &ns, &alt, &cauda);
    Tcl_HashEntry *h = NULL;
    if (cauda) {
        if (ns) h = Tcl_FindHashEntry(&ns->vars, cauda);
        if (!h && alt) h = Tcl_FindHashEntry(&alt->vars, cauda);
    }
    if (!h) {
        if (flags & TCL_LEAVE_ERR_MSG) {
            Tcl_ResetResult(interp);
            mos_tcl12i_msg(interp, "unknown variable \"%s\"", name);
            Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "VARNAME", name, (char *)NULL);
        }
        return NULL;
    }
    return (Tcl_Var)Tcl_GetHashValue(h);
}
void Tcl_GetVariableFullName(Tcl_Interp *interp, Tcl_Var var, Tcl_Obj *o) {
    Var *v = (Var *)var;
    if (!v || !v->hPtr) return;
    if (v->nsPtr) {
        Tcl_AppendToObj(o, v->nsPtr->fullName, -1);
        if (v->nsPtr->parentPtr) Tcl_AppendToObj(o, "::", 2);
    }
    Tcl_AppendToObj(o, var_chave(v), -1);
}
/* nomes das variáveis definidas de uma tabela */
void mos_tcl12i_var_nomes(Interp *iPtr, Tcl_HashTable *t, const char *pat, int soLocais, Tcl_Obj *lista,
                          Namespace *nsPref) {
    (void)iPtr;
    if (!t) return;
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(t, &hs); h; h = Tcl_NextHashEntry(&hs)) {
        Var *v = Tcl_GetHashValue(h);
        if (soLocais && (v->flags & VAR_LINK)) continue;
        Var *r = v;
        while (r->flags & VAR_LINK) r = r->link;
        if (VAR_INDEFINIDA(r)) continue;
        const char *nome = h->key.string;
        if (pat && !Tcl_StringMatch(nome, pat)) continue;
        if (nsPref) {
            Tcl_Obj *o = Tcl_NewStringObj(nsPref->fullName, -1);
            if (nsPref->parentPtr) Tcl_AppendToObj(o, "::", 2);
            Tcl_AppendToObj(o, nome, -1);
            Tcl_ListObjAppendElement(NULL, lista, o);
        } else Tcl_ListObjAppendElement(NULL, lista, Tcl_NewStringObj(nome, -1));
    }
}

/* ================================================================ Tcl_LinkVar */
typedef struct Link {
    Tcl_Interp *interp;
    Tcl_Obj *nome;
    char *addr;
    int tipo, soLeitura, atualizando;
    union { int i; double d; Tcl_WideInt w; char c; unsigned char uc; short s; unsigned short us; unsigned int ui;
            long l; unsigned long ul; float f; Tcl_WideUInt uw; char *p; } ultimo;
} Link;
static Tcl_Obj *link_valor(Link *k) {
    char *a = k->addr;
    switch (k->tipo) {
    case TCL_LINK_INT: k->ultimo.i = *(int *)a; return Tcl_NewIntObj(k->ultimo.i);
    case TCL_LINK_DOUBLE: k->ultimo.d = *(double *)a; return Tcl_NewDoubleObj(k->ultimo.d);
    case TCL_LINK_BOOLEAN: k->ultimo.i = *(int *)a; return Tcl_NewBooleanObj(k->ultimo.i != 0);
    case TCL_LINK_WIDE_INT: k->ultimo.w = *(Tcl_WideInt *)a; return Tcl_NewWideIntObj(k->ultimo.w);
    case TCL_LINK_CHAR: k->ultimo.c = *(char *)a; return Tcl_NewIntObj(k->ultimo.c);
    case TCL_LINK_UCHAR: k->ultimo.uc = *(unsigned char *)a; return Tcl_NewIntObj(k->ultimo.uc);
    case TCL_LINK_SHORT: k->ultimo.s = *(short *)a; return Tcl_NewIntObj(k->ultimo.s);
    case TCL_LINK_USHORT: k->ultimo.us = *(unsigned short *)a; return Tcl_NewIntObj(k->ultimo.us);
    case TCL_LINK_UINT: k->ultimo.ui = *(unsigned int *)a; return Tcl_NewWideIntObj((Tcl_WideInt)k->ultimo.ui);
    case TCL_LINK_LONG: k->ultimo.l = *(long *)a; return Tcl_NewLongObj(k->ultimo.l);
    case TCL_LINK_ULONG: k->ultimo.ul = *(unsigned long *)a; return Tcl_NewWideIntObj((Tcl_WideInt)k->ultimo.ul);
    case TCL_LINK_FLOAT: k->ultimo.f = *(float *)a; return Tcl_NewDoubleObj(k->ultimo.f);
    case TCL_LINK_WIDE_UINT: k->ultimo.uw = *(Tcl_WideUInt *)a; return Tcl_NewWideIntObj((Tcl_WideInt)k->ultimo.uw);
    case TCL_LINK_STRING: {
        char *p = *(char **)a;
        k->ultimo.p = p;
        return Tcl_NewStringObj(p ? p : "NULL", -1);
    }
    }
    return Tcl_NewStringObj("??", 2);
}
static int link_mudou(Link *k) {
    char *a = k->addr;
    switch (k->tipo) {
    case TCL_LINK_INT: case TCL_LINK_BOOLEAN: return *(int *)a != k->ultimo.i;
    case TCL_LINK_DOUBLE: return *(double *)a != k->ultimo.d;
    case TCL_LINK_WIDE_INT: return *(Tcl_WideInt *)a != k->ultimo.w;
    case TCL_LINK_CHAR: return *(char *)a != k->ultimo.c;
    case TCL_LINK_UCHAR: return *(unsigned char *)a != k->ultimo.uc;
    case TCL_LINK_SHORT: return *(short *)a != k->ultimo.s;
    case TCL_LINK_USHORT: return *(unsigned short *)a != k->ultimo.us;
    case TCL_LINK_UINT: return *(unsigned int *)a != k->ultimo.ui;
    case TCL_LINK_LONG: return *(long *)a != k->ultimo.l;
    case TCL_LINK_ULONG: return *(unsigned long *)a != k->ultimo.ul;
    case TCL_LINK_FLOAT: return *(float *)a != k->ultimo.f;
    case TCL_LINK_WIDE_UINT: return *(Tcl_WideUInt *)a != k->ultimo.uw;
    }
    return 1;
}
static char *link_trace(ClientData cd, Tcl_Interp *interp, const char *n1, const char *n2, int flags);
static void link_repoe(Link *k) {
    Tcl_ObjSetVar2(k->interp, k->nome, NULL, link_valor(k), TCL_GLOBAL_ONLY);
}
static char *link_trace(ClientData cd, Tcl_Interp *interp, const char *n1, const char *n2, int flags) {
    Link *k = cd;
    (void)n1; (void)n2;
    if (flags & TCL_TRACE_UNSETS) {
        if (flags & TCL_INTERP_DESTROYED) {
            Tcl_DecrRefCount(k->nome);
            Tcl_Free((char *)k);
        } else if (flags & TCL_TRACE_DESTROYED) {
            link_repoe(k);
            Tcl_TraceVar(interp, Tcl_GetString(k->nome), TCL_GLOBAL_ONLY | TCL_TRACE_READS | TCL_TRACE_WRITES |
                         TCL_TRACE_UNSETS, link_trace, k);
        }
        return NULL;
    }
    if (k->atualizando) return NULL;
    if (flags & TCL_TRACE_READS) {
        if (link_mudou(k)) link_repoe(k);
        return NULL;
    }
    if (k->soLeitura) {
        link_repoe(k);
        return "linked variable is read-only";
    }
    Tcl_Obj *v = Tcl_ObjGetVar2(interp, k->nome, NULL, TCL_GLOBAL_ONLY);
    if (!v) return "internal error: linked variable couldn't be read";
    char *a = k->addr;
    Tcl_WideInt w;
    int i;
    double d;
    const char *erro = NULL;
    switch (k->tipo) {
    case TCL_LINK_INT:
        if (Tcl_GetIntFromObj(NULL, v, &i) != TCL_OK) { erro = "variable must have integer value"; break; }
        *(int *)a = k->ultimo.i = i;
        break;
    case TCL_LINK_WIDE_INT:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK) { erro = "variable must have integer value"; break; }
        *(Tcl_WideInt *)a = k->ultimo.w = w;
        break;
    case TCL_LINK_DOUBLE:
        if (Tcl_GetDoubleFromObj(NULL, v, &d) != TCL_OK) { erro = "variable must have real value"; break; }
        *(double *)a = k->ultimo.d = d;
        break;
    case TCL_LINK_FLOAT:
        if (Tcl_GetDoubleFromObj(NULL, v, &d) != TCL_OK || d < -3.4028234663852886e38 || d > 3.4028234663852886e38) {
            erro = "variable must have float value"; break;
        }
        *(float *)a = k->ultimo.f = (float)d;
        break;
    case TCL_LINK_BOOLEAN:
        if (Tcl_GetBooleanFromObj(NULL, v, &i) != TCL_OK) { erro = "variable must have boolean value"; break; }
        *(int *)a = k->ultimo.i = i;
        break;
    case TCL_LINK_CHAR:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < -128 || w > 127) { erro = "variable must have char value"; break; }
        *(char *)a = k->ultimo.c = (char)w;
        break;
    case TCL_LINK_UCHAR:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < 0 || w > 255) { erro = "variable must have unsigned char value"; break; }
        *(unsigned char *)a = k->ultimo.uc = (unsigned char)w;
        break;
    case TCL_LINK_SHORT:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < -32768 || w > 32767) { erro = "variable must have short value"; break; }
        *(short *)a = k->ultimo.s = (short)w;
        break;
    case TCL_LINK_USHORT:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < 0 || w > 65535) { erro = "variable must have unsigned short value"; break; }
        *(unsigned short *)a = k->ultimo.us = (unsigned short)w;
        break;
    case TCL_LINK_UINT:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < 0 || w > 4294967295LL) { erro = "variable must have unsigned int value"; break; }
        *(unsigned int *)a = k->ultimo.ui = (unsigned int)w;
        break;
    case TCL_LINK_LONG:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK) { erro = "variable must have long value"; break; }
        *(long *)a = k->ultimo.l = (long)w;
        break;
    case TCL_LINK_ULONG:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK || w < 0) { erro = "variable must have unsigned long value"; break; }
        *(unsigned long *)a = k->ultimo.ul = (unsigned long)w;
        break;
    case TCL_LINK_WIDE_UINT:
        if (Tcl_GetWideIntFromObj(NULL, v, &w) != TCL_OK) { erro = "variable must have unsigned wide int value"; break; }
        *(Tcl_WideUInt *)a = k->ultimo.uw = (Tcl_WideUInt)w;
        break;
    case TCL_LINK_STRING: {
        int n;
        const char *s = Tcl_GetStringFromObj(v, &n);
        char *p = Tcl_Alloc((unsigned)n + 1);
        memcpy(p, s, (size_t)n + 1);
        if (*(char **)a) Tcl_Free(*(char **)a);
        *(char **)a = k->ultimo.p = p;
        break;
    }
    default:
        return "internal error: bad linked variable type";
    }
    if (erro) {
        link_repoe(k);
        return (char *)erro;
    }
    return NULL;
}
int Tcl_LinkVar(Tcl_Interp *interp, const char *name, char *addr, int type) {
    Link *k = (Link *)Tcl_Alloc(sizeof *k);
    memset(k, 0, sizeof *k);
    k->interp = interp;
    k->nome = Tcl_NewStringObj(name, -1);
    Tcl_IncrRefCount(k->nome);
    k->addr = addr;
    k->tipo = type & ~TCL_LINK_READ_ONLY;
    k->soLeitura = (type & TCL_LINK_READ_ONLY) != 0;
    if (!Tcl_ObjSetVar2(interp, k->nome, NULL, link_valor(k), TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG)) {
        Tcl_DecrRefCount(k->nome);
        Tcl_Free((char *)k);
        return TCL_ERROR;
    }
    int code = Tcl_TraceVar(interp, name, TCL_GLOBAL_ONLY | TCL_TRACE_READS | TCL_TRACE_WRITES | TCL_TRACE_UNSETS,
                            link_trace, k);
    if (code != TCL_OK) {
        Tcl_DecrRefCount(k->nome);
        Tcl_Free((char *)k);
    }
    return code;
}
void Tcl_UnlinkVar(Tcl_Interp *interp, const char *name) {
    Link *k = Tcl_VarTraceInfo(interp, name, TCL_GLOBAL_ONLY, link_trace, NULL);
    if (!k) return;
    Tcl_UntraceVar(interp, name, TCL_GLOBAL_ONLY | TCL_TRACE_READS | TCL_TRACE_WRITES | TCL_TRACE_UNSETS, link_trace, k);
    Tcl_DecrRefCount(k->nome);
    Tcl_Free((char *)k);
}
void Tcl_UpdateLinkedVar(Tcl_Interp *interp, const char *name) {
    Link *k = Tcl_VarTraceInfo(interp, name, TCL_GLOBAL_ONLY, link_trace, NULL);
    if (!k) return;
    int salvo = k->atualizando;
    k->atualizando = 1;
    Tcl_ObjSetVar2(interp, k->nome, NULL, link_valor(k), TCL_GLOBAL_ONLY);
    k->atualizando = salvo;
}

/* ================================================================ quadros e upvar */
int Tcl_PushCallFrame(Tcl_Interp *interp, Tcl_CallFrame *frame, Tcl_Namespace *nsp, int isProc) {
    Interp *iPtr = IP(interp);
    CallFrame *f = (CallFrame *)frame;
    Namespace *ns = nsp ? (Namespace *)nsp : mos_tcl12i_ns_atual(iPtr);
    if (ns->flags & NS_MORTO) Tcl_Panic("Trying to push call frame for dead namespace");
    memset(f, 0, sizeof *f);
    f->nsPtr = ns;
    ns->refCount++;
    f->isProc = isProc;
    f->callerPtr = iPtr->framePtr;
    f->callerVarPtr = iPtr->varFramePtr;
    f->level = iPtr->varFramePtr ? iPtr->varFramePtr->level + 1 : 0;
    f->iPtr = iPtr;
    iPtr->framePtr = iPtr->varFramePtr = f;
    return TCL_OK;
}
void Tcl_PopCallFrame(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    CallFrame *f = iPtr->framePtr;
    if (!f || f == &iPtr->rootFrame) return;
    iPtr->framePtr = f->callerPtr;
    iPtr->varFramePtr = f->callerVarPtr;
    if (f->locais) {
        Tcl_HashTable *t = f->locais;
        f->locais = NULL;
        mos_tcl12i_var_tabela_apaga(iPtr, t, 0);
        Tcl_DeleteHashTable(t);
        Tcl_Free((char *)t);
    }
    Namespace *ns = f->nsPtr;
    if (--ns->refCount == 0 && (ns->flags & NS_MORRENDO) && !(ns->flags & NS_MORTO)) Tcl_DeleteNamespace((Tcl_Namespace *)ns);
    else if (ns->refCount == 0 && (ns->flags & NS_MORTO) && ns != iPtr->globalNs) mos_tcl12i_ns_libera(ns);
}
/* TclGetFrame: 1 se o nome era um nível, 0 se não (usa 1), -1 no erro */
int mos_tcl12i_quadro(Tcl_Interp *interp, const char *nome, CallFrame **out) {
    Interp *iPtr = IP(interp);
    int atual = iPtr->varFramePtr->level, alvo, r = 1;
    const char *s = nome;
    if (s && *s == '#') {
        char *e;
        long v = strtol(s + 1, &e, 10);
        if (!s[1] || *e || v < 0) goto ruim;
        alvo = (int)v;
    } else if (s && *s >= '0' && *s <= '9') {
        char *e;
        long v = strtol(s, &e, 10);
        if (*e) goto ruim;
        alvo = atual - (int)v;
    } else {
        alvo = atual - 1;
        r = 0;
    }
    if (alvo < 0) goto ruim;
    CallFrame *f = iPtr->varFramePtr;
    while (f && f->level != alvo) f = f->callerVarPtr;
    if (!f) goto ruim;
    *out = f;
    return r;
ruim:
    if (r == 0 || !nome) nome = "1";
    mos_tcl12i_msg(interp, "bad level \"%s\"", nome);
    Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "LEVEL", nome, (char *)NULL);
    return -1;
}
/* TclPtrMakeUpvar: meuNome (no quadro dado) passa a ser outro nome da variável outra */
int mos_tcl12i_link(Interp *iPtr, Var *outra, Var *outraArr, const char *outroNome, const char *meuNome, int flags,
                    CallFrame *quadro, const char *ops) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    (void)outraArr; (void)outroNome; (void)ops;
    size_t n = strlen(meuNome);
    const char *abre = strchr(meuNome, '(');
    if (abre && n && meuNome[n - 1] == ')') {
        mos_tcl12i_msg(interp, "bad variable name \"%s\": upvar won't create a scalar variable that looks like an array element", meuNome);
        Tcl_SetErrorCode(interp, "TCL", "UPVAR", "LOCAL_ELEMENT", (char *)NULL);
        return TCL_ERROR;
    }
    Var *meu;
    if (quadro->isProc && !(flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) && !strstr(meuNome, "::")) {
        if (!quadro->locais) {
            quadro->locais = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
            Tcl_InitHashTable(quadro->locais, TCL_STRING_KEYS);
        }
        int novo;
        meu = var_nova(quadro->locais, meuNome, NULL, &novo);
    } else {
        if (strstr(meuNome, "::") && !outra->nsPtr && !(outra->arrayPtr && outra->arrayPtr->nsPtr)) {
            mos_tcl12i_msg(interp, "bad variable name \"%s\": upvar won't create namespace variable that refers to procedure variable", meuNome);
            Tcl_SetErrorCode(interp, "TCL", "UPVAR", "INVERTED", (char *)NULL);
            return TCL_ERROR;
        }
        CallFrame *salvo = iPtr->varFramePtr;
        iPtr->varFramePtr = quadro;
        const char *motivo;
        meu = busca_simples(iPtr, meuNome, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | TCL_NAMESPACE_ONLY, 1, &motivo);
        iPtr->varFramePtr = salvo;
        if (!meu) {
            if (motivo) var_erro(interp, meuNome, NULL, "create", motivo);
            return TCL_ERROR;
        }
    }
    if (meu == outra) {
        mos_tcl12i_msg(interp, "can't upvar from variable to itself");
        Tcl_SetErrorCode(interp, "TCL", "UPVAR", "SELF", (char *)NULL);
        return TCL_ERROR;
    }
    if (meu->traces) {
        mos_tcl12i_msg(interp, "variable \"%s\" has traces: can't use for upvar", meuNome);
        Tcl_SetErrorCode(interp, "TCL", "UPVAR", "TRACED", (char *)NULL);
        return TCL_ERROR;
    }
    if (meu->flags & VAR_LINK) {
        if (meu->link == outra) return TCL_OK;
        Var *velho = meu->link;
        meu->link = NULL;
        meu->flags &= ~VAR_LINK;
        mos_tcl12i_var_solta(velho);
    } else if (!VAR_INDEFINIDA(meu)) {
        mos_tcl12i_msg(interp, "variable \"%s\" already exists", meuNome);
        Tcl_SetErrorCode(interp, "TCL", "UPVAR", "EXISTS", (char *)NULL);
        return TCL_ERROR;
    }
    meu->flags |= VAR_LINK;
    meu->link = outra;
    outra->refCount++;
    return TCL_OK;
}
int Tcl_UpVar2(Tcl_Interp *interp, const char *frameName, const char *p1, const char *p2, const char *local, int flags) {
    Interp *iPtr = IP(interp);
    CallFrame *f;
    if (mos_tcl12i_quadro(interp, frameName, &f) < 0) return TCL_ERROR;
    CallFrame *salvo = iPtr->varFramePtr;
    iPtr->varFramePtr = f;
    Var *arr;
    Var *outra = mos_tcl12i_var_busca(iPtr, p1, p2, (flags & (TCL_GLOBAL_ONLY | TCL_NAMESPACE_ONLY)) | TCL_LEAVE_ERR_MSG,
                                      "access", 1, 1, &arr);
    iPtr->varFramePtr = salvo;
    if (!outra) return TCL_ERROR;
    outra->refCount++;
    int code = mos_tcl12i_link(iPtr, outra, arr, p1, local, 0, iPtr->varFramePtr, "upvar");
    outra->refCount--;
    if (code != TCL_OK) var_limpa(outra, arr);
    return code;
}
int Tcl_UpVar(Tcl_Interp *interp, const char *frameName, const char *varName, const char *local, int flags) {
    return Tcl_UpVar2(interp, frameName, varName, NULL, local, flags);
}

/* ================================================================ procs */
static void proc_livra(Proc *p) {
    for (int i = 0; i < p->nArgs; i++) {
        Tcl_DecrRefCount(p->args[i].nome);
        if (p->args[i].def) Tcl_DecrRefCount(p->args[i].def);
    }
    if (p->args) Tcl_Free((char *)p->args);
    Tcl_DecrRefCount(p->body);
    Tcl_Free((char *)p);
}
void mos_tcl12i_proc_solta(ClientData cd) {
    Proc *p = cd;
    p->cmdPtr = NULL;
    if (--p->refCount <= 0) proc_livra(p);
}
int mos_tcl12i_cria_proc(Tcl_Interp *interp, Tcl_Obj *nome, Tcl_Obj *args, Tcl_Obj *corpo, Proc **out) {
    int n;
    Tcl_Obj **av;
    if (Tcl_ListObjGetElements(interp, args, &n, &av) != TCL_OK) return TCL_ERROR;
    Proc *p = (Proc *)Tcl_Alloc(sizeof *p);
    memset(p, 0, sizeof *p);
    p->iPtr = IP(interp);
    p->refCount = 1;
    p->body = corpo;
    Tcl_IncrRefCount(corpo);
    p->args = n ? (ProcArg *)Tcl_Alloc((unsigned)(n * (int)sizeof(ProcArg))) : NULL;
    (void)nome;
    for (int i = 0; i < n; i++) {
        int k;
        Tcl_Obj **campos;
        if (Tcl_ListObjGetElements(interp, av[i], &k, &campos) != TCL_OK) goto erro;
        if (k > 2) {
            mos_tcl12i_msg(interp, "too many fields in argument specifier \"%s\"", Tcl_GetString(av[i]));
            goto erro;
        }
        if (k == 0 || !*Tcl_GetString(campos[0])) {
            mos_tcl12i_msg(interp, "argument with no name");
            goto erro;
        }
        const char *an = Tcl_GetString(campos[0]);
        for (const char *q = an; *q; q++) {
            if (*q == '(') {
                size_t l = strlen(an);
                if (an[l - 1] == ')') { mos_tcl12i_msg(interp, "formal parameter \"%s\" is an array element", an); goto erro; }
            } else if (q[0] == ':' && q[1] == ':') {
                mos_tcl12i_msg(interp, "formal parameter \"%s\" is not a simple name", an);
                goto erro;
            }
        }
        p->args[i].nome = campos[0];
        Tcl_IncrRefCount(campos[0]);
        p->args[i].def = k == 2 ? campos[1] : NULL;
        if (p->args[i].def) Tcl_IncrRefCount(p->args[i].def);
        p->nArgs = i + 1;
    }
    p->temArgs = n > 0 && !strcmp(Tcl_GetString(p->args[n - 1].nome), "args");
    *out = p;
    return TCL_OK;
erro:
    proc_livra(p);
    return TCL_ERROR;
}
static void proc_args_erro(Tcl_Interp *interp, Proc *p, int skip, Tcl_Obj *const objv[]) {
    Tcl_Obj *m = Tcl_NewStringObj("wrong # args: should be \"", -1);
    for (int i = 0; i < skip; i++) {
        if (i) Tcl_AppendToObj(m, " ", 1);
        Tcl_AppendObjToObj(m, objv[i]);
    }
    for (int i = 0; i < p->nArgs; i++) {
        const char *an = Tcl_GetString(p->args[i].nome);
        Tcl_AppendToObj(m, " ", 1);
        if (p->args[i].def) Tcl_AppendStringsToObj(m, "?", an, "?", (char *)NULL);
        else if (i == p->nArgs - 1 && p->temArgs) Tcl_AppendToObj(m, "...", 3);
        else Tcl_AppendToObj(m, an, -1);
    }
    Tcl_AppendToObj(m, "\"", 1);
    Tcl_SetObjResult(interp, m);
    Tcl_SetErrorCode(interp, "TCL", "WRONGARGS", (char *)NULL);
}
int mos_tcl12i_proc_executa(Tcl_Interp *interp, Proc *p, Namespace *ns, Tcl_Obj *nomeObj, int objc,
                            Tcl_Obj *const objv[], int pula, Tcl_Obj *lambda) {
    Interp *iPtr = IP(interp);
    Tcl_CallFrame quadro;
    p->refCount++;
    Tcl_PushCallFrame(interp, &quadro, (Tcl_Namespace *)ns, 1);
    CallFrame *f = (CallFrame *)&quadro;
    f->objc = objc;
    f->objv = objv;
    f->procPtr = p;
    f->lambda = lambda;
    int n = objc - pula, code;
    const Tcl_Obj *const *a = (const Tcl_Obj *const *)objv + pula;
    if (n > p->nArgs && !p->temArgs) goto argErro;
    if (p->nArgs) {
        f->locais = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
        Tcl_InitHashTable(f->locais, TCL_STRING_KEYS);
    }
    for (int i = 0; i < p->nArgs; i++) {
        Tcl_Obj *v;
        if (i == p->nArgs - 1 && p->temArgs) {
            v = Tcl_NewListObj(n > i ? n - i : 0, n > i ? (Tcl_Obj *const *)(a + i) : NULL);
        } else if (i < n) v = (Tcl_Obj *)a[i];
        else if (p->args[i].def) v = p->args[i].def;
        else goto argErro;
        int novo;
        Var *lv = var_nova(f->locais, Tcl_GetString(p->args[i].nome), NULL, &novo);
        lv->flags |= VAR_ARG;
        if (lv->value) Tcl_DecrRefCount(lv->value);
        lv->value = v;
        Tcl_IncrRefCount(v);
    }
    code = Tcl_EvalObjEx(interp, p->body, 0);
    if (code == TCL_RETURN) code = mos_tcl12i_atualiza_return(iPtr);
    else if (code == TCL_ERROR || code == TCL_BREAK || code == TCL_CONTINUE) {
        if (code != TCL_ERROR) {
            Tcl_ResetResult(interp);
            mos_tcl12i_msg(interp, "invoked \"%s\" outside of a loop", code == TCL_BREAK ? "break" : "continue");
        }
        int nn;
        const char *nome = Tcl_GetStringFromObj(nomeObj, &nn);
        int corta = nn > 60;
        if (lambda) {
            Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (lambda term \"%.*s%s\" line %d)", corta ? 60 : nn, nome,
                                                           corta ? "..." : "", iPtr->errorLine));
        } else {
            Tcl_AppendObjToErrorInfo(interp, Tcl_ObjPrintf("\n    (procedure \"%.*s%s\" line %d)", corta ? 60 : nn, nome,
                                                           corta ? "..." : "", iPtr->errorLine));
        }
        code = TCL_ERROR;
    }
    goto fim;
argErro:
    proc_args_erro(interp, p, pula, objv);
    code = TCL_ERROR;
fim:
    Tcl_PopCallFrame(interp);
    if (--p->refCount <= 0) proc_livra(p);
    return code;
}
int mos_tcl12i_proc_invoca(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Proc *p = cd;
    Namespace *ns = p->cmdPtr ? p->cmdPtr->nsPtr : IP(interp)->globalNs;
    return mos_tcl12i_proc_executa(interp, p, ns, objv[0], objc, objv, 1, NULL);
}
Proc *mos_tcl12i_proc_de_cmd(Command *c) {
    while (c && c->real) c = c->real;
    if (!c || c->objProc != mos_tcl12i_proc_invoca) return NULL;
    return c->objClientData;
}
int Tcl_ProcObjCmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Interp *iPtr = IP(interp);
    (void)cd;
    if (objc != 4) { Tcl_WrongNumArgs(interp, 1, objv, "name args body"); return TCL_ERROR; }
    const char *nome = Tcl_GetString(objv[1]);
    Namespace *ns, *alt;
    const char *cauda;
    mos_tcl12i_ns_qual(iPtr, nome, NULL, NSQ_CRIA | TCL_NAMESPACE_ONLY, &ns, &alt, &cauda);
    if (!ns) {
        mos_tcl12i_msg(interp, "can't create procedure \"%s\": unknown namespace", nome);
        Tcl_SetErrorCode(interp, "TCL", "VALUE", "COMMAND", (char *)NULL);
        return TCL_ERROR;
    }
    if (!cauda || !*cauda) {
        mos_tcl12i_msg(interp, "can't create procedure \"%s\": bad procedure name", nome);
        Tcl_SetErrorCode(interp, "TCL", "VALUE", "COMMAND", (char *)NULL);
        return TCL_ERROR;
    }
    if (*cauda == ':' && ns != iPtr->globalNs) {
        mos_tcl12i_msg(interp, "can't create procedure \"%s\" in non-global namespace with name starting with \":\"", cauda);
        Tcl_SetErrorCode(interp, "TCL", "VALUE", "COMMAND", (char *)NULL);
        return TCL_ERROR;
    }
    Proc *p;
    if (mos_tcl12i_cria_proc(interp, objv[1], objv[2], objv[3], &p) != TCL_OK) return TCL_ERROR;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, ns->fullName, -1);
    if (ns->parentPtr) Tcl_DStringAppend(&ds, "::", 2);
    Tcl_DStringAppend(&ds, cauda, -1);
    Command *c = (Command *)Tcl_CreateObjCommand(interp, Tcl_DStringValue(&ds), mos_tcl12i_proc_invoca, p,
                                                 mos_tcl12i_proc_solta);
    Tcl_DStringFree(&ds);
    if (!c) { proc_livra(p); mos_tcl12i_msg(interp, "can't create procedure \"%s\"", nome); return TCL_ERROR; }
    p->cmdPtr = c;
    c->procPtr = p;
    Tcl_ResetResult(interp);
    return TCL_OK;
}

/* ================================================================ env */
static void env_carrega(Tcl_Interp *interp) {
    char **e = environ;
    for (; e && *e; e++) {
        const char *ig = strchr(*e, '=');
        if (!ig || ig == *e) continue;
        int n = (int)(ig - *e);
        char b[256], *k = b;
        if (n >= (int)sizeof b) k = Tcl_Alloc((unsigned)n + 1);
        memcpy(k, *e, (size_t)n);
        k[n] = 0;
        Interp *iPtr = IP(interp);
        Var *arr;
        Var *v = mos_tcl12i_var_busca(iPtr, "env", k, TCL_GLOBAL_ONLY, "set", 1, 1, &arr);
        if (v) {
            Tcl_Obj *val = Tcl_NewStringObj(ig + 1, -1);
            Tcl_IncrRefCount(val);
            if (v->value) Tcl_DecrRefCount(v->value);
            v->value = val;
        }
        if (k != b) Tcl_Free(k);
    }
}
static char *env_trace(ClientData cd, Tcl_Interp *interp, const char *n1, const char *n2, int flags) {
    (void)cd; (void)n1;
    Interp *iPtr = IP(interp);
    if (flags & TCL_TRACE_UNSETS) {
        if (n2) { unsetenv(n2); return NULL; }
        if ((flags & TCL_TRACE_DESTROYED) && !(flags & TCL_INTERP_DESTROYED) && !(iPtr->flags & I_APAGADO)) {
            mos_tcl12i_env_cria(iPtr);
        }
        return NULL;
    }
    if (flags & TCL_TRACE_ARRAY) {
        env_carrega(interp);
        return NULL;
    }
    if (!n2) return NULL;
    if (flags & TCL_TRACE_WRITES) {
        const char *v = Tcl_GetVar2(interp, "env", n2, TCL_GLOBAL_ONLY);
        if (v) setenv(n2, v, 1);
        return NULL;
    }
    if (flags & TCL_TRACE_READS) {
        const char *v = getenv(n2);
        Var *arr;
        Var *el = mos_tcl12i_var_busca(iPtr, "env", n2, TCL_GLOBAL_ONLY, "read", 0, 0, &arr);
        if (!v) {
            if (el && el->value) { Tcl_DecrRefCount(el->value); el->value = NULL; }
            return (char *)"no such variable";
        }
        if (el && (!el->value || strcmp(Tcl_GetString(el->value), v))) {
            Tcl_Obj *o = Tcl_NewStringObj(v, -1);
            Tcl_IncrRefCount(o);
            if (el->value) Tcl_DecrRefCount(el->value);
            el->value = o;
        }
    }
    return NULL;
}
void mos_tcl12i_env_cria(Interp *iPtr) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    env_carrega(interp);
    Var *arr;
    Var *v = mos_tcl12i_var_busca(iPtr, "env", NULL, TCL_GLOBAL_ONLY, "set", 1, 0, &arr);
    if (v && !(v->flags & VAR_ARRAY)) {          /* ambiente vazio: o array existe mesmo assim */
        v->flags |= VAR_ARRAY;
        v->arr = (Tcl_HashTable *)Tcl_Alloc(sizeof(Tcl_HashTable));
        Tcl_InitHashTable(v->arr, TCL_STRING_KEYS);
    }
    Tcl_TraceVar2(interp, "env", NULL, TCL_GLOBAL_ONLY | TCL_TRACE_READS | TCL_TRACE_WRITES | TCL_TRACE_UNSETS |
                  TCL_TRACE_ARRAY, env_trace, NULL);
}
