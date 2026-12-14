/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), canais refletidos (chan create / chan postevent, onda 12): o canal
 * chama o prefixo de comando dado com initialize, finalize, watch, read, write, seek, configure, cget, cgetall
 * e blocking. Código original do mOS (MIT).
 */
#include "tcl_onda12_es_int.h"

enum { M_INIT, M_FIN, M_WATCH, M_READ, M_WRITE, M_SEEK, M_CONF, M_CGET, M_CGETALL, M_BLOCK, M_N };
static const char *const g_metodos[] = {"initialize", "finalize", "watch", "read", "write", "seek",
                                        "configure", "cget", "cgetall", "blocking", 0};

typedef struct Refl {
    Tcl_Interp *interp;
    Tcl_Obj *cmd;                                     /* prefixo do comando */
    Tcl_Obj *nome;
    int metodos;                                      /* bits de M_* */
    int modo, interesse;
    Tcl_Channel canal;
    int morto;
    struct Refl *prox;
} Refl;
static Refl *g_refl;
static int g_refl_id;
static pthread_mutex_t g_mrefl = PTHREAD_MUTEX_INITIALIZER;

/* roda "cmd método canal args...": TCL_OK com o resultado em *res (com referência) */
static int chama(Refl *r, int m, Tcl_Obj *a1, Tcl_Obj *a2, Tcl_Obj **res) {
    if (r->morto) { MOS_E = EINVAL; return TCL_ERROR; }
    Tcl_Obj *c = Tcl_DuplicateObj(r->cmd);
    Tcl_IncrRefCount(c);
    Tcl_ListObjAppendElement(0, c, Tcl_NewStringObj(g_metodos[m], -1));
    Tcl_ListObjAppendElement(0, c, r->nome);
    if (a1) Tcl_ListObjAppendElement(0, c, a1);
    if (a2) Tcl_ListObjAppendElement(0, c, a2);
    Tcl_Interp *ip = r->interp;
    Tcl_Preserve(ip);
    Tcl_Obj *antes = Tcl_GetObjResult(ip);           /* o resultado do chamador fica intacto */
    Tcl_IncrRefCount(antes);
    int rc = Tcl_EvalObjEx(ip, c, TCL_EVAL_GLOBAL);
    Tcl_Obj *o = Tcl_GetObjResult(ip);
    Tcl_IncrRefCount(o);
    Tcl_SetObjResult(ip, antes);
    Tcl_DecrRefCount(antes);
    Tcl_Release(ip);
    Tcl_DecrRefCount(c);
    if (rc == TCL_ERROR) {
        const char *s = Tcl_GetString(o);
        MOS_E = !strcmp(s, "EAGAIN") ? EAGAIN : EINVAL;
    }
    if (res) *res = o; else Tcl_DecrRefCount(o);
    return rc == TCL_OK || rc == TCL_RETURN ? TCL_OK : TCL_ERROR;
}

/* a mensagem de erro do manipulador vira o erro do canal (TIP 219) */
static void erro_canal(Refl *r, Tcl_Obj *msg) {
    if (msg && strcmp(Tcl_GetString(msg), "EAGAIN")) Tcl_SetChannelError(r->canal, msg);
}

static int rf_le(ClientData cd, char *buf, int n, int *err) {
    Refl *r = cd;
    Tcl_Obj *res;
    if (!(r->metodos & (1 << M_READ))) { *err = EINVAL; return -1; }
    if (chama(r, M_READ, Tcl_NewIntObj(n), 0, &res) != TCL_OK) {
        *err = MOS_E;
        erro_canal(r, res);
        Tcl_DecrRefCount(res);
        return -1;
    }
    int k;
    unsigned char *b = Tcl_GetByteArrayFromObj(res, &k);
    if (k > n) {
        Tcl_SetChannelError(r->canal, Tcl_NewStringObj("read delivered more than requested", -1));
        Tcl_DecrRefCount(res);
        *err = EINVAL;
        return -1;
    }
    memcpy(buf, b, (size_t)k);
    Tcl_DecrRefCount(res);
    return k;
}
static int rf_escreve(ClientData cd, const char *buf, int n, int *err) {
    Refl *r = cd;
    Tcl_Obj *res;
    if (!(r->metodos & (1 << M_WRITE))) { *err = EINVAL; return -1; }
    if (chama(r, M_WRITE, Tcl_NewByteArrayObj((const unsigned char *)buf, n), 0, &res) != TCL_OK) {
        *err = MOS_E;
        erro_canal(r, res);
        Tcl_DecrRefCount(res);
        return -1;
    }
    int k;
    if (Tcl_GetIntFromObj(0, res, &k) != TCL_OK || k < 0 || k > n) {
        Tcl_SetChannelError(r->canal, Tcl_NewStringObj(k > n ? "write wrote more than requested" : "write wrote negative count", -1));
        Tcl_DecrRefCount(res);
        *err = EINVAL;
        return -1;
    }
    Tcl_DecrRefCount(res);
    if (k == 0) { *err = EAGAIN; return -1; }
    return k;
}
static Tcl_WideInt rf_busca_w(ClientData cd, Tcl_WideInt off, int modo, int *err) {
    Refl *r = cd;
    static const char *const base[] = {"start", "current", "end"};
    Tcl_Obj *res;
    if (chama(r, M_SEEK, Tcl_NewWideIntObj(off), Tcl_NewStringObj(base[modo == SEEK_CUR ? 1 : modo == SEEK_END ? 2 : 0], -1), &res) != TCL_OK) {
        *err = MOS_E;
        erro_canal(r, res);
        Tcl_DecrRefCount(res);
        return -1;
    }
    Tcl_WideInt p;
    if (Tcl_GetWideIntFromObj(0, res, &p) != TCL_OK || p < 0) { Tcl_DecrRefCount(res); *err = EINVAL; return -1; }
    Tcl_DecrRefCount(res);
    return p;
}
static int rf_busca(ClientData cd, long off, int modo, int *err) { return (int)rf_busca_w(cd, off, modo, err); }

static int rf_setopt(ClientData cd, Tcl_Interp *interp, const char *opt, const char *val) {
    Refl *r = cd;
    if (!(r->metodos & (1 << M_CONF))) return Tcl_BadChannelOption(interp, opt, "");
    Tcl_Obj *res;
    if (chama(r, M_CONF, Tcl_NewStringObj(opt, -1), Tcl_NewStringObj(val, -1), &res) != TCL_OK) {
        if (interp) Tcl_SetObjResult(interp, res);
        Tcl_DecrRefCount(res);
        return TCL_ERROR;
    }
    Tcl_DecrRefCount(res);
    return TCL_OK;
}
static int rf_getopt(ClientData cd, Tcl_Interp *interp, const char *opt, Tcl_DString *ds) {
    Refl *r = cd;
    int m = opt ? M_CGET : M_CGETALL;
    if (!(r->metodos & (1 << m))) return opt ? Tcl_BadChannelOption(interp, opt, "") : TCL_OK;
    Tcl_Obj *res;
    if (chama(r, m, opt ? Tcl_NewStringObj(opt, -1) : 0, 0, &res) != TCL_OK) {
        if (interp) Tcl_SetObjResult(interp, res);
        Tcl_DecrRefCount(res);
        return TCL_ERROR;
    }
    if (opt) Tcl_DStringAppend(ds, Tcl_GetString(res), -1);
    else {
        int n; Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, res, &n, &v) != TCL_OK || (n & 1)) {
            if (interp) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "Expected list with even number of elements, got ", (char *)0); }
            Tcl_DecrRefCount(res);
            return TCL_ERROR;
        }
        for (int i = 0; i < n; i++) mos_tcl12e_ds_elem(ds, Tcl_GetString(v[i]));
    }
    Tcl_DecrRefCount(res);
    return TCL_OK;
}
static void rf_vigia(ClientData cd, int mask) {
    Refl *r = cd;
    mask &= r->modo;
    if (mask == r->interesse) return;
    r->interesse = mask;
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    if (mask & TCL_READABLE) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj("read", -1));
    if (mask & TCL_WRITABLE) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj("write", -1));
    chama(r, M_WATCH, l, 0, 0);
}
static int rf_bloqueio(ClientData cd, int modo) {
    Refl *r = cd;
    if (!(r->metodos & (1 << M_BLOCK))) return 0;
    Tcl_Obj *res;
    int rc = chama(r, M_BLOCK, Tcl_NewIntObj(modo == TCL_MODE_BLOCKING), 0, &res);
    if (rc != TCL_OK) erro_canal(r, res);
    Tcl_DecrRefCount(res);
    return rc == TCL_OK ? 0 : EINVAL;
}
static int rf_fecha(ClientData cd, Tcl_Interp *interp) {
    Refl *r = cd;
    Tcl_Obj *res = 0;
    int rc = r->morto ? TCL_OK : chama(r, M_FIN, 0, 0, &res);
    pthread_mutex_lock(&g_mrefl);
    for (Refl **pp = &g_refl; *pp; pp = &(*pp)->prox) if (*pp == r) { *pp = r->prox; break; }
    pthread_mutex_unlock(&g_mrefl);
    if (rc != TCL_OK && interp && res) Tcl_SetObjResult(interp, res);
    if (res) Tcl_DecrRefCount(res);
    Tcl_DecrRefCount(r->cmd);
    Tcl_DecrRefCount(r->nome);
    free(r);
    return rc == TCL_OK ? 0 : EINVAL;
}
static int rf_handle(ClientData cd, int dir, ClientData *h) { (void)cd; (void)dir; (void)h; return TCL_ERROR; }

static Tcl_ChannelType g_tipo_refl = {
    "tclrchannel", TCL_CHANNEL_VERSION_5, rf_fecha, rf_le, rf_escreve, rf_busca, rf_setopt, rf_getopt, rf_vigia,
    rf_handle, 0, rf_bloqueio, 0, 0, rf_busca_w, 0, 0,
};

/* o intérprete some: os canais dele param de chamar scripts */
static void refl_some(ClientData cd, Tcl_Interp *interp) {
    (void)cd;
    pthread_mutex_lock(&g_mrefl);
    for (Refl *r = g_refl; r; r = r->prox) if (r->interp == interp) r->morto = 1;
    pthread_mutex_unlock(&g_mrefl);
}

int mos_tcl12e_chan_create(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    if (objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "mode cmdprefix"); return TCL_ERROR; }
    int n; Tcl_Obj **v;
    if (Tcl_ListObjGetElements(interp, objv[2], &n, &v) != TCL_OK) return TCL_ERROR;
    int modo = 0;
    for (int i = 0; i < n; i++) {
        const char *s = Tcl_GetString(v[i]);
        if (!strcmp(s, "read")) modo |= TCL_READABLE;
        else if (!strcmp(s, "write")) modo |= TCL_WRITABLE;
        else {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "bad mode \"", s, "\": must be read or write", (char *)0);
            return TCL_ERROR;
        }
    }
    if (!modo) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "bad mode list: is empty", (char *)0); return TCL_ERROR; }
    int nc;
    if (Tcl_ListObjLength(interp, objv[3], &nc) != TCL_OK) return TCL_ERROR;
    if (nc == 0) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "command prefix is empty", (char *)0); return TCL_ERROR; }

    Refl *r = calloc(1, sizeof *r);
    r->interp = interp; r->modo = modo;
    r->cmd = Tcl_DuplicateObj(objv[3]); Tcl_IncrRefCount(r->cmd);
    char nome[32];
    pthread_mutex_lock(&g_mrefl);
    snprintf(nome, sizeof nome, "rc%d", g_refl_id++);
    pthread_mutex_unlock(&g_mrefl);
    r->nome = Tcl_NewStringObj(nome, -1); Tcl_IncrRefCount(r->nome);

    Tcl_Obj *res;
    Tcl_Obj *lm = Tcl_NewListObj(0, 0);
    if (modo & TCL_READABLE) Tcl_ListObjAppendElement(0, lm, Tcl_NewStringObj("read", -1));
    if (modo & TCL_WRITABLE) Tcl_ListObjAppendElement(0, lm, Tcl_NewStringObj("write", -1));
    if (chama(r, M_INIT, lm, 0, &res) != TCL_OK) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "Initialize failure: ", Tcl_GetString(res), (char *)0);
        goto falha;
    }
    if (Tcl_ListObjGetElements(0, res, &n, &v) != TCL_OK) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" returned non-list: ", Tcl_GetString(res), (char *)0);
        goto falha;
    }
    for (int i = 0; i < n; i++) {
        int k = -1;
        for (int j = 0; g_metodos[j]; j++) if (!strcmp(Tcl_GetString(v[i]), g_metodos[j])) k = j;
        if (k < 0) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "bad method \"", Tcl_GetString(v[i]), "\": must be blocking, cget, cgetall, configure, finalize, initialize, read, seek, watch, or write", (char *)0);
            goto falha;
        }
        r->metodos |= 1 << k;
    }
    static const int obrig[] = {M_INIT, M_FIN, M_WATCH};
    for (int i = 0; i < 3; i++)
        if (!(r->metodos & (1 << obrig[i]))) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" does not support all required methods", (char *)0);
            goto falha;
        }
    if ((modo & TCL_READABLE) && !(r->metodos & (1 << M_READ))) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" lacks a \"read\" method", (char *)0);
        goto falha;
    }
    if ((modo & TCL_WRITABLE) && !(r->metodos & (1 << M_WRITE))) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" lacks a \"write\" method", (char *)0);
        goto falha;
    }
    if ((r->metodos & (1 << M_CGET)) && !(r->metodos & (1 << M_CGETALL))) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" supports \"cget\" but not \"cgetall\"", (char *)0);
        goto falha;
    }
    if ((r->metodos & (1 << M_CGETALL)) && !(r->metodos & (1 << M_CGET))) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "chan handler \"", Tcl_GetString(r->cmd), " initialize\" supports \"cgetall\" but not \"cget\"", (char *)0);
        goto falha;
    }
    Tcl_DecrRefCount(res);
    /* sem seek o tipo não pode anunciar seekProc */
    r->canal = Tcl_CreateChannel(&g_tipo_refl, nome, r, modo);
    if (!(r->metodos & (1 << M_SEEK))) {
        static Tcl_ChannelType sem_seek;
        static int pronto;
        pthread_mutex_lock(&g_mrefl);
        if (!pronto) { sem_seek = g_tipo_refl; sem_seek.seekProc = 0; sem_seek.wideSeekProc = 0; pronto = 1; }
        pthread_mutex_unlock(&g_mrefl);
        mos_tcl12e_estado(r->canal)->topo->tipo = &sem_seek;
    }
    pthread_mutex_lock(&g_mrefl);
    int primeiro = 1;
    for (Refl *x = g_refl; x; x = x->prox) if (x->interp == interp) primeiro = 0;
    r->prox = g_refl; g_refl = r;
    pthread_mutex_unlock(&g_mrefl);
    if (primeiro) Tcl_CallWhenDeleted(interp, refl_some, 0);
    Tcl_RegisterChannel(interp, r->canal);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(nome, -1));
    return TCL_OK;
falha:
    Tcl_DecrRefCount(res);
    Tcl_DecrRefCount(r->cmd);
    Tcl_DecrRefCount(r->nome);
    free(r);
    return TCL_ERROR;
}

int mos_tcl12e_chan_postevent(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    if (objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "channel eventspec"); return TCL_ERROR; }
    const char *nome = Tcl_GetString(objv[2]);
    Tcl_Channel c = Tcl_GetChannel(interp, nome, 0);
    if (!c) return TCL_ERROR;
    Tcl_Channel base = (Tcl_Channel)mos_tcl12e_estado(c)->base;
    const Tcl_ChannelType *t = Tcl_GetChannelType(base);
    if (!t || strcmp(t->typeName, "tclrchannel")) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "channel \"", nome, "\" is not a reflected channel", (char *)0);
        return TCL_ERROR;
    }
    Refl *r = Tcl_GetChannelInstanceData(base);
    if (r->interp != interp) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "postevent for channel \"", nome, "\" called from outside interpreter", (char *)0);
        return TCL_ERROR;
    }
    int n; Tcl_Obj **v;
    if (Tcl_ListObjGetElements(interp, objv[3], &n, &v) != TCL_OK) return TCL_ERROR;
    if (n == 0) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "bad event list: is empty", (char *)0); return TCL_ERROR; }
    int mask = 0;
    for (int i = 0; i < n; i++) {
        const char *s = Tcl_GetString(v[i]);
        if (!strcmp(s, "read")) mask |= TCL_READABLE;
        else if (!strcmp(s, "write")) mask |= TCL_WRITABLE;
        else { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "bad event \"", s, "\": must be read or write", (char *)0); return TCL_ERROR; }
    }
    if (mask & ~r->interesse) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "tried to post events channel \"", nome, "\" is not interested in", (char *)0);
        return TCL_ERROR;
    }
    Tcl_NotifyChannel(r->canal, mask);
    Tcl_ResetResult(interp);
    return TCL_OK;
}
