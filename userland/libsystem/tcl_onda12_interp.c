/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), interpretador, parte 1 (onda 12): ciclo de vida do Tcl_Interp,
 * resultado (o objeto e a string legada interp->result, que extensões antigas escrevem direto), erros
 * (errorInfo/errorCode, opções do return), estado salvo, dados associados, erro de fundo (bgerror) e as
 * variáveis globais da criação (tcl_version, tcl_platform, env). Código original do mOS.
 */
#include "tcl_onda12_int.h"

int uname(void *u);

/* ================================================================ utilidades */
void mos_tcl12i_msg(Tcl_Interp *interp, const char *fmt, ...) {
    if (!interp) return;
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n >= (int)sizeof b) {
        char *g = malloc((size_t)n + 1);
        if (g) {
            va_start(ap, fmt);
            vsnprintf(g, (size_t)n + 1, fmt, ap);
            va_end(ap);
            Tcl_SetObjResult(interp, Tcl_NewStringObj(g, n));
            free(g);
            return;
        }
        n = (int)sizeof b - 1;
    }
    Tcl_SetObjResult(interp, Tcl_NewStringObj(b, n));
}

/* Tcl_GetIndexFromObj com as mensagens do Tcl ("bad option "x": must be a, b, or c"). */
int mos_tcl12i_indice(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *msg, int *idx) {
    const char *k = Tcl_GetString(o);
    size_t n = strlen(k);
    int achou = -1, amb = 0;
    for (int i = 0; tab[i]; i++) {
        if (!strcmp(tab[i], k)) { *idx = i; return TCL_OK; }
        if (n && !strncmp(tab[i], k, n)) { if (achou >= 0) amb = 1; else achou = i; }
    }
    if (achou >= 0 && !amb) { *idx = achou; return TCL_OK; }
    if (interp) {
        Tcl_Obj *r = Tcl_NewObj();
        Tcl_AppendStringsToObj(r, amb ? "ambiguous " : "bad ", msg, " \"", k, "\": must be ", (char *)NULL);
        int tot = 0;
        while (tab[tot]) tot++;
        for (int i = 0; i < tot; i++) {
            if (i) Tcl_AppendToObj(r, i == tot - 1 ? (tot > 2 ? ", or " : " or ") : ", ", -1);
            Tcl_AppendToObj(r, tab[i], -1);
        }
        Tcl_SetObjResult(interp, r);
    }
    return TCL_ERROR;
}

/* ================================================================ resultado */
static void livra_str(Interp *iPtr) {
    if (iPtr->freeProc) {
        if (iPtr->freeProc == TCL_DYNAMIC) Tcl_Free(iPtr->result);
        else iPtr->freeProc(iPtr->result);
        iPtr->freeProc = 0;
    }
    iPtr->result = iPtr->resultSpace;
    iPtr->resultSpace[0] = 0;
}
static void zera_obj(Interp *iPtr) {
    Tcl_Obj *o = iPtr->objResult;
    if (o->refCount > 1) {
        Tcl_DecrRefCount(o);
        iPtr->objResult = Tcl_NewObj();
        Tcl_IncrRefCount(iPtr->objResult);
    } else if (o->typePtr || (o->bytes && o->length) || !o->bytes) {
        Tcl_SetStringObj(o, "", 0);
    }
}
void Tcl_SetResult(Tcl_Interp *interp, char *s, Tcl_FreeProc *fp) {
    Interp *iPtr = IP(interp);
    Tcl_FreeProc *velhoFp = iPtr->freeProc;
    char *velho = iPtr->result;
    if (!s) {
        iPtr->resultSpace[0] = 0;
        iPtr->result = iPtr->resultSpace;
        iPtr->freeProc = 0;
    } else if (fp == TCL_VOLATILE) {
        size_t n = strlen(s);
        char *d;
        if (n > TCL_RESULT_SIZE) { d = Tcl_Alloc((unsigned)n + 1); iPtr->freeProc = TCL_DYNAMIC; }
        else { d = (s == iPtr->resultSpace) ? iPtr->resultSpace : iPtr->resultSpace; iPtr->freeProc = 0; }
        memmove(d, s, n + 1);
        iPtr->result = d;
    } else {
        iPtr->result = s;
        iPtr->freeProc = fp;
    }
    if (velhoFp && velho != iPtr->result) {
        if (velhoFp == TCL_DYNAMIC) Tcl_Free(velho);
        else velhoFp(velho);
    }
    zera_obj(iPtr);
}
const char *Tcl_GetStringResult(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    if (!*iPtr->result) Tcl_SetResult(interp, Tcl_GetString(iPtr->objResult), TCL_VOLATILE);
    return iPtr->result;
}
Tcl_Obj *Tcl_GetObjResult(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    if (*iPtr->result) {
        zera_obj(iPtr);
        Tcl_SetStringObj(iPtr->objResult, iPtr->result, -1);
        livra_str(iPtr);
    }
    return iPtr->objResult;
}
void Tcl_SetObjResult(Tcl_Interp *interp, Tcl_Obj *o) {
    Interp *iPtr = IP(interp);
    Tcl_Obj *velho = iPtr->objResult;
    iPtr->objResult = o;
    Tcl_IncrRefCount(o);
    Tcl_DecrRefCount(velho);
    livra_str(iPtr);
}
void Tcl_FreeResult(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    livra_str(iPtr);
    zera_obj(iPtr);
}
void Tcl_ResetResult(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    zera_obj(iPtr);
    livra_str(iPtr);
    if (iPtr->appendResult) { iPtr->appendResult[0] = 0; iPtr->appendUsed = 0; }
    if (iPtr->errorCode) { Tcl_DecrRefCount(iPtr->errorCode); iPtr->errorCode = 0; }
    if (iPtr->errorInfo) { Tcl_DecrRefCount(iPtr->errorInfo); iPtr->errorInfo = 0; }
    if (iPtr->returnOpts) { Tcl_DecrRefCount(iPtr->returnOpts); iPtr->returnOpts = 0; }
    iPtr->returnLevel = 1;
    iPtr->returnCode = TCL_OK;
    iPtr->flags &= ~I_ERR_REGISTRADO;
}
static Tcl_Obj *resultado_proprio(Tcl_Interp *interp) {
    Tcl_Obj *o = Tcl_GetObjResult(interp);
    if (Tcl_IsShared(o)) { o = Tcl_DuplicateObj(o); Tcl_SetObjResult(interp, o); }
    return o;
}
void Tcl_AppendResultVA(Tcl_Interp *interp, va_list ap) {
    Tcl_Obj *o = resultado_proprio(interp);
    Tcl_GetString(o);
    for (;;) {
        const char *s = va_arg(ap, const char *);
        if (!s) break;
        Tcl_AppendToObj(o, s, -1);
    }
}
void Tcl_AppendResult(Tcl_Interp *interp, ...) {
    va_list ap;
    va_start(ap, interp);
    Tcl_AppendResultVA(interp, ap);
    va_end(ap);
}
/* TclNeedSpace: precisa de espaço antes de um novo elemento de lista? */
static int precisa_espaco(const char *ini, const char *fim) {
    if (fim == ini) return 0;
    const char *p = fim - 1;
    if (*p == '{') { if (p == ini || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\n') return 0; }
    if (*p == ' ' || *p == '\t' || *p == '\n') {
        int bs = 0;
        for (const char *q = p - 1; q >= ini && *q == '\\'; q--) bs++;
        if (!(bs & 1)) return 0;
    }
    return 1;
}
static void anexa_elem(Tcl_Obj *o, const char *el, int primeiro) {
    int fl, n = (int)strlen(el);
    int tam = Tcl_ScanCountedElement(el, n, &fl);
    char *b = Tcl_Alloc((unsigned)tam + 1);
    int k = Tcl_ConvertCountedElement(el, n, b, fl | (primeiro ? 0 : TCL_DONT_QUOTE_HASH));
    Tcl_AppendToObj(o, b, k);
    Tcl_Free(b);
}
void Tcl_AppendElement(Tcl_Interp *interp, const char *el) {
    Tcl_Obj *o = resultado_proprio(interp);
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    if (precisa_espaco(s, s + n)) Tcl_AppendToObj(o, " ", 1);
    anexa_elem(o, el ? el : "", n == 0);
}
char *Tcl_DStringAppendElement(Tcl_DString *ds, const char *el) {
    if (!el) el = "";
    int primeiro = ds->length == 0;
    if (precisa_espaco(ds->string, ds->string + ds->length)) Tcl_DStringAppend(ds, " ", 1);
    int fl, n = (int)strlen(el);
    int tam = Tcl_ScanCountedElement(el, n, &fl);
    int base = ds->length;
    Tcl_DStringSetLength(ds, base + tam);
    int k = Tcl_ConvertCountedElement(el, n, ds->string + base, fl | (primeiro ? 0 : TCL_DONT_QUOTE_HASH));
    Tcl_DStringSetLength(ds, base + k);
    return ds->string;
}
void Tcl_DStringResult(Tcl_Interp *interp, Tcl_DString *ds) {
    Tcl_SetObjResult(interp, Tcl_NewStringObj(ds->string, ds->length));
    Tcl_DStringFree(ds);
}
void Tcl_DStringGetResult(Tcl_Interp *interp, Tcl_DString *ds) {
    Tcl_DStringFree(ds);
    Interp *iPtr = IP(interp);
    if (*iPtr->result) Tcl_DStringAppend(ds, iPtr->result, -1);
    else { int n; const char *s = Tcl_GetStringFromObj(iPtr->objResult, &n); Tcl_DStringAppend(ds, s, n); }
    Tcl_ResetResult(interp);
}
void Tcl_SaveResult(Tcl_Interp *interp, Tcl_SavedResult *st) {
    Interp *iPtr = IP(interp);
    st->objResultPtr = iPtr->objResult;
    iPtr->objResult = Tcl_NewObj();
    Tcl_IncrRefCount(iPtr->objResult);
    if (iPtr->result == iPtr->resultSpace) {
        memcpy(st->resultSpace, iPtr->resultSpace, sizeof st->resultSpace);
        st->result = st->resultSpace;
    } else st->result = iPtr->result;
    st->freeProc = iPtr->freeProc;
    st->appendResult = iPtr->appendResult;
    st->appendAvl = iPtr->appendAvl;
    st->appendUsed = iPtr->appendUsed;
    iPtr->appendResult = 0; iPtr->appendAvl = iPtr->appendUsed = 0;
    iPtr->result = iPtr->resultSpace;
    iPtr->resultSpace[0] = 0;
    iPtr->freeProc = 0;
}
void Tcl_RestoreResult(Tcl_Interp *interp, Tcl_SavedResult *st) {
    Interp *iPtr = IP(interp);
    Tcl_ResetResult(interp);
    if (iPtr->appendResult) Tcl_Free(iPtr->appendResult);
    iPtr->appendResult = st->appendResult;
    iPtr->appendAvl = st->appendAvl;
    iPtr->appendUsed = st->appendUsed;
    if (st->result == st->resultSpace) {
        memcpy(iPtr->resultSpace, st->resultSpace, sizeof iPtr->resultSpace);
        iPtr->result = iPtr->resultSpace;
    } else iPtr->result = st->result;
    iPtr->freeProc = st->freeProc;
    Tcl_DecrRefCount(iPtr->objResult);
    iPtr->objResult = st->objResultPtr;
}
void Tcl_DiscardResult(Tcl_SavedResult *st) {
    Tcl_DecrRefCount(st->objResultPtr);
    if (st->freeProc) {
        if (st->freeProc == TCL_DYNAMIC) Tcl_Free(st->result);
        else st->freeProc(st->result);
    }
    if (st->appendResult) Tcl_Free(st->appendResult);
}

/* ================================================================ erros */
static void poe_var_global(Interp *iPtr, const char *nome, Tcl_Obj *v) {
    if ((iPtr->flags & I_APAGADO) || !iPtr->globalNs || (iPtr->globalNs->flags & NS_MORRENDO) || !v) return;
    Tcl_SetVar2Ex((Tcl_Interp *)iPtr, nome, NULL, v, TCL_GLOBAL_ONLY);
}
void mos_tcl12i_poe_errinfo(Interp *iPtr) {
    poe_var_global(iPtr, "errorInfo", iPtr->errorInfo);
    poe_var_global(iPtr, "errorCode", iPtr->errorCode);
}
void Tcl_SetObjErrorCode(Tcl_Interp *interp, Tcl_Obj *o) {
    Interp *iPtr = IP(interp);
    Tcl_IncrRefCount(o);
    if (iPtr->errorCode) Tcl_DecrRefCount(iPtr->errorCode);
    iPtr->errorCode = o;
    poe_var_global(iPtr, "errorCode", o);
}
void Tcl_SetErrorCodeVA(Tcl_Interp *interp, va_list ap) {
    Tcl_Obj *l = Tcl_NewObj();
    for (;;) {
        const char *s = va_arg(ap, const char *);
        if (!s) break;
        Tcl_ListObjAppendElement(NULL, l, Tcl_NewStringObj(s, -1));
    }
    Tcl_SetObjErrorCode(interp, l);
}
void Tcl_SetErrorCode(Tcl_Interp *interp, ...) {
    va_list ap;
    va_start(ap, interp);
    Tcl_SetErrorCodeVA(interp, ap);
    va_end(ap);
}
void Tcl_AddObjErrorInfo(Tcl_Interp *interp, const char *msg, int n) {
    Interp *iPtr = IP(interp);
    if (!iPtr->errorInfo) {
        if (*iPtr->result) iPtr->errorInfo = Tcl_NewStringObj(iPtr->result, -1);
        else iPtr->errorInfo = Tcl_DuplicateObj(iPtr->objResult);
        Tcl_IncrRefCount(iPtr->errorInfo);
        if (!iPtr->errorCode) Tcl_SetObjErrorCode(interp, Tcl_NewStringObj("NONE", 4));
    }
    if (n != 0 && msg) {
        if (Tcl_IsShared(iPtr->errorInfo)) {
            Tcl_Obj *d = Tcl_DuplicateObj(iPtr->errorInfo);
            Tcl_DecrRefCount(iPtr->errorInfo);
            iPtr->errorInfo = d;
            Tcl_IncrRefCount(d);
        }
        Tcl_AppendToObj(iPtr->errorInfo, msg, n);
    }
    poe_var_global(iPtr, "errorInfo", iPtr->errorInfo);
}
void Tcl_AddErrorInfo(Tcl_Interp *interp, const char *msg) { Tcl_AddObjErrorInfo(interp, msg, -1); }
void Tcl_AppendObjToErrorInfo(Tcl_Interp *interp, Tcl_Obj *o) {
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    Tcl_IncrRefCount(o);
    Tcl_AddObjErrorInfo(interp, s, n);
    Tcl_DecrRefCount(o);
}
/* "\n    while executing\n"cmd"" (o primeiro) ou "\n    invoked from within\n"cmd"" (os de fora) */
void Tcl_LogCommandInfo(Tcl_Interp *interp, const char *script, const char *cmd, int len) {
    Interp *iPtr = IP(interp);
    if (iPtr->flags & I_ERR_REGISTRADO) return;
    if (script && cmd && cmd >= script) {
        int l = 1;
        for (const char *p = script; p < cmd; p++) if (*p == '\n') l++;
        iPtr->errorLine = l;
    }
    if (!cmd) cmd = "";
    if (len < 0) len = (int)strlen(cmd);
    int corta = len > 150;
    int n = corta ? 150 : len;
    if (corta) while (n > 0 && ((unsigned char)cmd[n] & 0xC0) == 0x80) n--;   /* não parte um caractere UTF-8 */
    Tcl_Obj *m = Tcl_NewStringObj(iPtr->errorInfo ? "\n    invoked from within\n\"" : "\n    while executing\n\"", -1);
    Tcl_AppendToObj(m, cmd, n);
    Tcl_AppendToObj(m, corta ? "...\"" : "\"", -1);
    Tcl_AppendObjToErrorInfo(interp, m);
}
void Tcl_WrongNumArgs(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], const char *msg) {
    Interp *iPtr = IP(interp);
    Tcl_Obj *r = Tcl_NewStringObj("wrong # args: should be \"", -1);
    int i = 0, sep = 0;
    if (iPtr->ens.orig && objv == iPtr->ens.novo && objc >= iPtr->ens.inseridos) {
        for (int k = 0; k < iPtr->ens.removidos; k++) {
            if (sep) Tcl_AppendToObj(r, " ", 1);
            anexa_elem(r, Tcl_GetString(iPtr->ens.orig[k]), !sep);
            sep = 1;
        }
        i = iPtr->ens.inseridos;
    }
    for (; i < objc; i++) {
        if (sep) Tcl_AppendToObj(r, " ", 1);
        anexa_elem(r, Tcl_GetString(objv[i]), !sep);
        sep = 1;
    }
    if (msg && *msg) {
        if (sep) Tcl_AppendToObj(r, " ", 1);
        Tcl_AppendToObj(r, msg, -1);
    }
    Tcl_AppendToObj(r, "\"", 1);
    Tcl_SetObjResult(interp, r);
}
int mos_tcl12i_codigo_inesperado(Interp *iPtr, int code) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    Tcl_ResetResult(interp);
    if (code == TCL_BREAK) mos_tcl12i_msg(interp, "invoked \"break\" outside of a loop");
    else if (code == TCL_CONTINUE) mos_tcl12i_msg(interp, "invoked \"continue\" outside of a loop");
    else mos_tcl12i_msg(interp, "command returned bad code: %d", code);
    return TCL_ERROR;
}
void Tcl_AllowExceptions(Tcl_Interp *interp) { IP(interp)->flags |= I_PERMITE_EXC; }
int Tcl_SetRecursionLimit(Tcl_Interp *interp, int depth) {
    Interp *iPtr = IP(interp);
    int velho = iPtr->maxNesting;
    if (depth > 0) iPtr->maxNesting = depth;
    return velho;
}

/* ================================================================ opções do return */
static const char *const g_codigos[] = {"ok", "error", "return", "break", "continue", NULL};
static int le_codigo(Tcl_Interp *interp, Tcl_Obj *o, int *c) {
    const char *s = Tcl_GetString(o);
    for (int i = 0; g_codigos[i]; i++) if (!strcmp(s, g_codigos[i])) { *c = i; return TCL_OK; }
    char *e;
    long v = strtol(s, &e, 0);
    if (*s && !*e) { *c = (int)v; return TCL_OK; }
    mos_tcl12i_msg(interp, "bad completion code \"%s\": must be ok, error, return, break, continue, or an integer", s);
    Tcl_SetErrorCode(interp, "TCL", "RESULT", "ILLEGAL_CODE", (char *)NULL);
    return TCL_ERROR;
}
int mos_tcl12i_atualiza_return(Interp *iPtr) {
    int code = TCL_RETURN;
    if (--iPtr->returnLevel <= 0) {
        code = iPtr->returnCode;
        iPtr->returnLevel = 1;
        iPtr->returnCode = TCL_OK;
        if (code == TCL_ERROR && !iPtr->errorCode)
            Tcl_SetObjErrorCode((Tcl_Interp *)iPtr, Tcl_NewStringObj("NONE", 4));
    }
    return code;
}
Tcl_Obj *Tcl_GetReturnOptions(Tcl_Interp *interp, int result) {
    Interp *iPtr = IP(interp);
    Tcl_Obj *o = Tcl_NewObj();
    if (result == TCL_RETURN) {
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-code", -1));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewIntObj(iPtr->returnCode));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-level", -1));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewIntObj(iPtr->returnLevel));
    } else {
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-code", -1));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewIntObj(result));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-level", -1));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewIntObj(0));
    }
    if (iPtr->returnOpts) Tcl_ListObjAppendList(NULL, o, iPtr->returnOpts);
    if (result == TCL_ERROR) {
        Tcl_AddObjErrorInfo(interp, "", -1);
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-errorcode", -1));
        Tcl_ListObjAppendElement(NULL, o, iPtr->errorCode ? iPtr->errorCode : Tcl_NewStringObj("NONE", 4));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-errorinfo", -1));
        Tcl_ListObjAppendElement(NULL, o, iPtr->errorInfo ? iPtr->errorInfo : Tcl_NewObj());
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewStringObj("-errorline", -1));
        Tcl_ListObjAppendElement(NULL, o, Tcl_NewIntObj(iPtr->errorLine));
    }
    return o;
}
/* TclMergeReturnOptions + TclProcessReturn: devolve o código que o comando deve devolver */
static int processa_opcoes(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int *codeOut) {
    Interp *iPtr = IP(interp);
    int code = TCL_OK, level = 1;
    Tcl_Obj *extras = Tcl_NewObj(), *errInfo = 0, *errCode = 0, *errLine = 0;
    Tcl_IncrRefCount(extras);
    for (int i = 0; i < objc; i += 2) {
        const char *k = Tcl_GetString(objv[i]);
        if (i + 1 >= objc) {
            mos_tcl12i_msg(interp, "missing value to go with key");
            goto erro;
        }
        Tcl_Obj *v = objv[i + 1];
        if (!strcmp(k, "-code")) { if (le_codigo(interp, v, &code) != TCL_OK) goto erro; }
        else if (!strcmp(k, "-level")) {
            int l;
            if (Tcl_GetIntFromObj(NULL, v, &l) != TCL_OK || l < 0) {
                mos_tcl12i_msg(interp, "bad -level value: expected non-negative integer but got \"%s\"", Tcl_GetString(v));
                Tcl_SetErrorCode(interp, "TCL", "RESULT", "ILLEGAL_LEVEL", (char *)NULL);
                goto erro;
            }
            level = l;
        } else if (!strcmp(k, "-options")) {
            int n;
            Tcl_Obj **e;
            if (Tcl_ListObjGetElements(interp, v, &n, &e) != TCL_OK || (n & 1)) {
                mos_tcl12i_msg(interp, "bad -options value: expected dictionary but got \"%s\"", Tcl_GetString(v));
                goto erro;
            }
            int c2;
            Tcl_IncrRefCount(v);
            int r = processa_opcoes(interp, n, e, &c2);
            Tcl_DecrRefCount(v);
            if (r != TCL_OK) goto erro;
            code = iPtr->returnCode; level = iPtr->returnLevel;
            if (r == TCL_OK && c2 != TCL_RETURN) { code = c2; level = 0; }
        } else if (!strcmp(k, "-errorinfo")) { if (*Tcl_GetString(v)) errInfo = v; }   /* vazio: ignorado */
        else if (!strcmp(k, "-errorcode")) {
            int n;
            Tcl_Obj **e;
            if (Tcl_ListObjGetElements(NULL, v, &n, &e) != TCL_OK) {
                mos_tcl12i_msg(interp, "bad -errorcode value: expected a list but got \"%s\"", Tcl_GetString(v));
                Tcl_SetErrorCode(interp, "TCL", "RESULT", "ILLEGAL_ERRORCODE", (char *)NULL);
                goto erro;
            }
            errCode = v;
        } else if (!strcmp(k, "-errorline")) errLine = v;
        else { Tcl_ListObjAppendElement(NULL, extras, objv[i]); Tcl_ListObjAppendElement(NULL, extras, v); }
    }
    if (code == TCL_RETURN) { level++; code = TCL_OK; }
    int n;
    Tcl_ListObjLength(NULL, extras, &n);
    if (iPtr->returnOpts) Tcl_DecrRefCount(iPtr->returnOpts);
    iPtr->returnOpts = 0;
    if (n) { iPtr->returnOpts = extras; Tcl_IncrRefCount(extras); }
    if (code == TCL_ERROR) {
        if (errInfo) {
            Tcl_IncrRefCount(errInfo);
            if (iPtr->errorInfo) Tcl_DecrRefCount(iPtr->errorInfo);
            iPtr->errorInfo = errInfo;
            poe_var_global(iPtr, "errorInfo", errInfo);
        }
        if (errCode) Tcl_SetObjErrorCode(interp, errCode);
        else if (!iPtr->errorCode) Tcl_SetObjErrorCode(interp, Tcl_NewStringObj("NONE", 4));
        if (errLine) { int l; if (Tcl_GetIntFromObj(NULL, errLine, &l) == TCL_OK) iPtr->errorLine = l; }
    }
    Tcl_DecrRefCount(extras);
    if (level) {
        iPtr->returnLevel = level;
        iPtr->returnCode = code;
        *codeOut = TCL_RETURN;
    } else {
        if (code == TCL_ERROR && errInfo) iPtr->flags |= I_ERR_REGISTRADO;
        *codeOut = code;
    }
    return TCL_OK;
erro:
    Tcl_DecrRefCount(extras);
    return TCL_ERROR;
}
int mos_tcl12i_return(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int *code) {
    return processa_opcoes(interp, objc, objv, code);
}
int Tcl_SetReturnOptions(Tcl_Interp *interp, Tcl_Obj *opts) {
    int n, code;
    Tcl_Obj **e;
    Tcl_IncrRefCount(opts);
    if (Tcl_ListObjGetElements(interp, opts, &n, &e) != TCL_OK || (n & 1)) {
        mos_tcl12i_msg(interp, "expected dict but got \"%s\"", Tcl_GetString(opts));
        Tcl_DecrRefCount(opts);
        return TCL_ERROR;
    }
    int r = processa_opcoes(interp, n, e, &code);
    Tcl_DecrRefCount(opts);
    return r != TCL_OK ? TCL_ERROR : code;
}

/* ================================================================ estado salvo */
typedef struct Estado {
    int status, flags, returnLevel, returnCode, errorLine;
    Tcl_Obj *res, *errorInfo, *errorCode, *returnOpts;
} Estado;
static Tcl_Obj *ref(Tcl_Obj *o) { if (o) Tcl_IncrRefCount(o); return o; }
static void desref(Tcl_Obj *o) { if (o) Tcl_DecrRefCount(o); }
Tcl_InterpState Tcl_SaveInterpState(Tcl_Interp *interp, int status) {
    Interp *iPtr = IP(interp);
    Estado *e = (void *)Tcl_Alloc(sizeof *e);
    e->status = status;
    e->flags = iPtr->flags & I_ERR_REGISTRADO;
    e->returnLevel = iPtr->returnLevel;
    e->returnCode = iPtr->returnCode;
    e->errorLine = iPtr->errorLine;
    e->res = ref(Tcl_GetObjResult(interp));
    e->errorInfo = ref(iPtr->errorInfo);
    e->errorCode = ref(iPtr->errorCode);
    e->returnOpts = ref(iPtr->returnOpts);
    return (Tcl_InterpState)e;
}
int Tcl_RestoreInterpState(Tcl_Interp *interp, Tcl_InterpState st) {
    Interp *iPtr = IP(interp);
    Estado *e = (Estado *)st;
    int status = e->status;
    Tcl_ResetResult(interp);
    iPtr->flags |= e->flags;
    iPtr->returnLevel = e->returnLevel;
    iPtr->returnCode = e->returnCode;
    iPtr->errorLine = e->errorLine;
    iPtr->errorInfo = ref(e->errorInfo);
    if (e->errorInfo) poe_var_global(iPtr, "errorInfo", e->errorInfo);
    iPtr->errorCode = ref(e->errorCode);
    if (e->errorCode) poe_var_global(iPtr, "errorCode", e->errorCode);
    iPtr->returnOpts = ref(e->returnOpts);
    Tcl_SetObjResult(interp, e->res);
    Tcl_DiscardInterpState(st);
    return status;
}
void Tcl_DiscardInterpState(Tcl_InterpState st) {
    Estado *e = (Estado *)st;
    if (!e) return;
    desref(e->res); desref(e->errorInfo); desref(e->errorCode); desref(e->returnOpts);
    Tcl_Free((char *)e);
}

/* ================================================================ dados associados e callbacks de remoção */
void Tcl_SetAssocData(Tcl_Interp *interp, const char *nome, Tcl_InterpDeleteProc *proc, ClientData cd) {
    Interp *iPtr = IP(interp);
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&iPtr->assoc, nome, &novo);
    Assoc *a = novo ? (Assoc *)Tcl_Alloc(sizeof *a) : Tcl_GetHashValue(h);
    a->proc = proc;
    a->cd = cd;
    Tcl_SetHashValue(h, a);
}
ClientData Tcl_GetAssocData(Tcl_Interp *interp, const char *nome, Tcl_InterpDeleteProc **procPtr) {
    Tcl_HashEntry *h = Tcl_FindHashEntry(&IP(interp)->assoc, nome);
    if (!h) return NULL;
    Assoc *a = Tcl_GetHashValue(h);
    if (procPtr) *procPtr = a->proc;
    return a->cd;
}
void Tcl_DeleteAssocData(Tcl_Interp *interp, const char *nome) {
    Tcl_HashEntry *h = Tcl_FindHashEntry(&IP(interp)->assoc, nome);
    if (!h) return;
    Assoc *a = Tcl_GetHashValue(h);
    Tcl_DeleteHashEntry(h);
    if (a->proc) a->proc(a->cd, interp);
    Tcl_Free((char *)a);
}
void Tcl_CallWhenDeleted(Tcl_Interp *interp, Tcl_InterpDeleteProc *proc, ClientData cd) {
    Interp *iPtr = IP(interp);
    DelCb *d = (void *)Tcl_Alloc(sizeof *d);
    d->proc = proc; d->cd = cd; d->prox = 0;
    DelCb **pp = &iPtr->delCbs;
    while (*pp) pp = &(*pp)->prox;
    *pp = d;
}
void Tcl_DontCallWhenDeleted(Tcl_Interp *interp, Tcl_InterpDeleteProc *proc, ClientData cd) {
    for (DelCb **pp = &IP(interp)->delCbs; *pp; pp = &(*pp)->prox)
        if ((*pp)->proc == proc && (*pp)->cd == cd) { DelCb *d = *pp; *pp = d->prox; Tcl_Free((char *)d); return; }
}
void **mos_tcl12_vaga(Tcl_Interp *interp, int qual) {
    if (!interp || qual < 0 || qual >= MOS_TCL12_NVAGAS) return NULL;
    return &IP(interp)->vagas[qual];
}

/* ================================================================ criação e remoção */
static void apaga_interp(char *p) {
    Interp *iPtr = (Interp *)p;
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    /* comandos, variáveis e namespaces filhos (os comandos ocultos também) */
    mos_tcl12i_ns_apaga_tudo(iPtr);
    /* callbacks e dados associados: um callback pode registrar outro */
    for (;;) {
        DelCb *d = iPtr->delCbs;
        if (d) { iPtr->delCbs = d->prox; d->proc(d->cd, interp); Tcl_Free((char *)d); continue; }
        Tcl_HashSearch s;
        Tcl_HashEntry *h = Tcl_FirstHashEntry(&iPtr->assoc, &s);
        if (!h) break;
        Assoc *a = Tcl_GetHashValue(h);
        Tcl_DeleteHashEntry(h);
        if (a->proc) a->proc(a->cd, interp);
        Tcl_Free((char *)a);
    }
    Tcl_DeleteHashTable(&iPtr->assoc);
    while (iPtr->execTraces) {
        ExecTrace *t = iPtr->execTraces;
        iPtr->execTraces = t->prox;
        if (t->delProc) t->delProc(t->cd);
        Tcl_Free((char *)t);
    }
    while (iPtr->resolvers) {
        Resolver *r = iPtr->resolvers;
        iPtr->resolvers = r->prox;
        Tcl_Free(r->nome);
        Tcl_Free((char *)r);
    }
    mos_tcl12i_ns_libera(iPtr->globalNs);
    livra_str(iPtr);
    Tcl_DecrRefCount(iPtr->objResult);
    desref(iPtr->errorInfo); desref(iPtr->errorCode); desref(iPtr->returnOpts); desref(iPtr->scriptFile);
    if (iPtr->appendResult) Tcl_Free(iPtr->appendResult);
    Tcl_Free((char *)iPtr);
}
void Tcl_DeleteInterp(Tcl_Interp *interp) {
    Interp *iPtr = IP(interp);
    if (iPtr->flags & I_APAGADO) return;
    iPtr->flags |= I_APAGADO;
    if (iPtr->emUso > 0) iPtr->liberaPendente = 1;      /* ainda há avaliação em curso: libera no fim dela */
    else Tcl_EventuallyFree((ClientData)interp, apaga_interp);
}
void mos_tcl12i_solta_interp(Interp *iPtr) {
    if (--iPtr->emUso == 0 && iPtr->liberaPendente) {
        iPtr->liberaPendente = 0;
        Tcl_EventuallyFree((ClientData)iPtr, apaga_interp);
    }
}
int Tcl_InterpDeleted(Tcl_Interp *interp) { return (IP(interp)->flags & I_APAGADO) != 0; }

static void plataforma(Tcl_Interp *interp) {
    Tcl_SetVar2(interp, "tcl_platform", "byteOrder", "littleEndian", TCL_GLOBAL_ONLY);
#if defined(__aarch64__)
    Tcl_SetVar2(interp, "tcl_platform", "machine", "arm64", TCL_GLOBAL_ONLY);
#else
    Tcl_SetVar2(interp, "tcl_platform", "machine", "x86_64", TCL_GLOBAL_ONLY);
#endif
    Tcl_SetVar2(interp, "tcl_platform", "os", "Darwin", TCL_GLOBAL_ONLY);
    /* struct utsname do macOS: 5 campos de 256 bytes; release é o 3º */
    char u[5 * 256];
    memset(u, 0, sizeof u);
    Tcl_SetVar2(interp, "tcl_platform", "osVersion", uname(u) == 0 && u[512] ? u + 512 : "", TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tcl_platform", "platform", "unix", TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tcl_platform", "pointerSize", "8", TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tcl_platform", "wordSize", "8", TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tcl_platform", "threaded", "1", TCL_GLOBAL_ONLY);
    const char *usr = getenv("USER");
    if (!usr || !*usr) { struct passwd *pw = getpwuid(getuid()); usr = pw && pw->pw_name ? pw->pw_name : ""; }
    Tcl_SetVar2(interp, "tcl_platform", "user", usr, TCL_GLOBAL_ONLY);
}
Tcl_Interp *Tcl_CreateInterp(void) {
    Interp *iPtr = calloc(1, sizeof *iPtr);
    if (!iPtr) Tcl_Panic("Tcl_CreateInterp: out of memory");
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    iPtr->result = iPtr->resultSpace;
    iPtr->objResult = Tcl_NewObj();
    Tcl_IncrRefCount(iPtr->objResult);
    iPtr->stubTable = tclStubsPtr;
    iPtr->maxNesting = 1000;
    iPtr->returnLevel = 1;
    Tcl_InitHashTable(&iPtr->assoc, TCL_STRING_KEYS);
    Tcl_InitHashTable(&iPtr->ocultos, TCL_STRING_KEYS);
    iPtr->globalNs = mos_tcl12i_ns_novo(iPtr, "", NULL);
    iPtr->rootFrame.nsPtr = iPtr->globalNs;
    iPtr->rootFrame.iPtr = iPtr;
    iPtr->globalNs->refCount++;
    iPtr->framePtr = iPtr->varFramePtr = &iPtr->rootFrame;
    mos_tcl12i_cmds_registra(interp);
    mos_tcl12i_trace_cmds_registra(interp);
    Tcl_SetVar2(interp, "tcl_version", NULL, TCL_VERSION, TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tcl_patchLevel", NULL, TCL_PATCH_LEVEL, TCL_GLOBAL_ONLY);
    plataforma(interp);
    mos_tcl12i_env_cria(iPtr);
    mos_tcl12_cmds_expr(interp);
    mos_tcl12_cmds_es(interp);
    mos_tcl12_cmds_fs(interp);
    Tcl_PkgProvideEx(interp, "Tcl", TCL_PATCH_LEVEL, (ClientData)tclStubsPtr);
    /* TclTomMathInitializeStubs da libtclstub pede este pacote para achar a tabela dos TclBN_* */
    Tcl_PkgProvideEx(interp, "tcl::tommath", TCL_VERSION, (ClientData)tclTomMathStubsPtr);
    Tcl_ResetResult(interp);
    return interp;
}

/* ================================================================ erro de fundo */
typedef struct Fundo { Tcl_Interp *interp; Tcl_InterpState st; } Fundo;
static void escreve_stderr(const char *s, int n) { if (n < 0) n = (int)strlen(s); while (n > 0) { int k = (int)write(2, s, (size_t)n); if (k <= 0) break; s += k; n -= k; } }
static void trata_fundo(ClientData cd) {
    Fundo *f = cd;
    Tcl_Interp *interp = f->interp;
    if (Tcl_InterpDeleted(interp)) { Tcl_DiscardInterpState(f->st); Tcl_Release(interp); Tcl_Free((char *)f); return; }
    Tcl_RestoreInterpState(interp, f->st);
    Tcl_Obj *msg = Tcl_DuplicateObj(Tcl_GetObjResult(interp));
    Tcl_IncrRefCount(msg);
    Tcl_Obj *info = IP(interp)->errorInfo ? IP(interp)->errorInfo : msg;
    Tcl_IncrRefCount(info);
    Tcl_Command c = Tcl_FindCommand(interp, "bgerror", NULL, TCL_GLOBAL_ONLY);
    if (c) {
        Tcl_Obj *v[2] = {Tcl_NewStringObj("bgerror", -1), msg};
        Tcl_IncrRefCount(v[0]);
        int r = Tcl_EvalObjv(interp, 2, v, TCL_EVAL_GLOBAL);
        Tcl_DecrRefCount(v[0]);
        if (r == TCL_ERROR) {
            escreve_stderr("bgerror failed to handle background error.\n    Original error: ", -1);
            escreve_stderr(Tcl_GetString(msg), -1);
            escreve_stderr("\n    Error in bgerror: ", -1);
            escreve_stderr(Tcl_GetStringResult(interp), -1);
            escreve_stderr("\n", 1);
        }
    } else {
        escreve_stderr(Tcl_GetString(info), -1);
        escreve_stderr("\n", 1);
    }
    Tcl_DecrRefCount(info);
    Tcl_DecrRefCount(msg);
    Tcl_ResetResult(interp);
    Tcl_Release(interp);
    Tcl_Free((char *)f);
}
void Tcl_BackgroundError(Tcl_Interp *interp) {
    Fundo *f = (void *)Tcl_Alloc(sizeof *f);
    Tcl_AddObjErrorInfo(interp, "", 0);
    f->interp = interp;
    f->st = Tcl_SaveInterpState(interp, TCL_ERROR);
    Tcl_Preserve(interp);
    Tcl_ResetResult(interp);
    Tcl_DoWhenIdle(trata_fundo, f);
}

/* ================================================================ histórico */
int Tcl_RecordAndEvalObj(Tcl_Interp *interp, Tcl_Obj *cmd, int flags) {
    Tcl_IncrRefCount(cmd);
    Tcl_Command h = Tcl_FindCommand(interp, "history", NULL, TCL_GLOBAL_ONLY);
    if (h) {
        Tcl_Obj *v[3] = {Tcl_NewStringObj("history", -1), Tcl_NewStringObj("add", -1), cmd};
        Tcl_IncrRefCount(v[0]); Tcl_IncrRefCount(v[1]);
        Tcl_EvalObjv(interp, 3, v, TCL_EVAL_GLOBAL);
        Tcl_DecrRefCount(v[0]); Tcl_DecrRefCount(v[1]);
        Tcl_ResetResult(interp);
    }
    int r = TCL_OK;
    if (!(flags & TCL_NO_EVAL)) r = Tcl_EvalObjEx(interp, cmd, (flags & TCL_EVAL_DIRECT) | TCL_EVAL_GLOBAL);
    Tcl_DecrRefCount(cmd);
    return r;
}
int Tcl_RecordAndEval(Tcl_Interp *interp, const char *cmd, int flags) {
    Tcl_Obj *o = Tcl_NewStringObj(cmd, -1);
    Tcl_IncrRefCount(o);
    int r = Tcl_RecordAndEvalObj(interp, o, flags);
    if (r == TCL_OK) {                                  /* o resultado volta como string, como no Tcl */
        Tcl_SetResult(interp, (char *)Tcl_GetString(Tcl_GetObjResult(interp)), TCL_VOLATILE);
    }
    Tcl_DecrRefCount(o);
    return r;
}
