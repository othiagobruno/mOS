/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), comandos de E/S e de eventos (onda 12): puts gets read open close
 * flush eof seek tell fconfigure fblocked fcopy fileevent chan socket after update vwait exec pid encoding,
 * registrados por mos_tcl12_cmds_es. Mensagens de erro no formato do Tcl 8.5. Código original do mOS (MIT).
 */
#include "tcl_onda12_es_int.h"

int mos_tcl12e_chan_create(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);     /* tcl_onda12_es_rcanal.c */
int mos_tcl12e_chan_postevent(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);

static pthread_mutex_t g_mcmd = PTHREAD_MUTEX_INITIALIZER;

/* ---------------------------------------------------------------- utilidades */
static int erro(Tcl_Interp *interp, const char *a, const char *b, const char *c) {
    Tcl_ResetResult(interp);
    Tcl_AppendResult(interp, a, b, c, (char *)0);
    return TCL_ERROR;
}

/* índice numa tabela, aceitando prefixo único; mensagem no formato do Tcl_GetIndexFromObj */
static int indice(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *oque, int *idx) {
    const char *s = Tcl_GetString(o);
    size_t n = strlen(s);
    int achado = -1, nach = 0;
    for (int i = 0; tab[i]; i++) {
        if (!strcmp(s, tab[i])) { *idx = i; return TCL_OK; }
        if (n && !strncmp(s, tab[i], n)) { achado = i; nach++; }
    }
    if (nach == 1) { *idx = achado; return TCL_OK; }
    if (interp) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, (nach > 1 && n) ? "ambiguous " : "bad ", oque, " \"", s, "\": must be ", (char *)0);
        int k = 0;
        while (tab[k]) k++;
        for (int i = 0; i < k; i++) {
            if (i) Tcl_AppendResult(interp, (i == k - 1) ? (k > 2 ? ", or " : " or ") : ", ", (char *)0);
            Tcl_AppendResult(interp, tab[i], (char *)0);
        }
    }
    return TCL_ERROR;
}

/* canal pelo nome, conferindo o modo pedido */
static Tcl_Channel canal_modo(Tcl_Interp *interp, Tcl_Obj *nome, int quer) {
    int modo;
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(nome), &modo);
    if (!c) return 0;
    if (quer && !(modo & quer)) {
        erro(interp, "channel \"", Tcl_GetString(nome), quer == TCL_WRITABLE ? "\" wasn't opened for writing" : "\" wasn't opened for reading");
        return 0;
    }
    return c;
}

/* mensagem posta pelo driver (TIP 219) ou a do errno */
static int erro_es(Tcl_Interp *interp, Tcl_Channel c, const char *oque, const char *nome) {
    Tcl_Obj *m = 0;
    Tcl_GetChannelErrorInterp(interp, &m);
    if (!m && c) Tcl_GetChannelError(c, &m);
    if (m) { Tcl_SetObjResult(interp, m); Tcl_DecrRefCount(m); return TCL_ERROR; }
    int e = MOS_E;
    Tcl_ResetResult(interp);
    MOS_E = e;
    Tcl_SetErrorCode(interp, "POSIX", Tcl_ErrnoId(), Tcl_ErrnoMsg(e), (char *)0);
    Tcl_AppendResult(interp, oque, nome, "\": ", Tcl_ErrnoMsg(e), (char *)0);
    return TCL_ERROR;
}

static void tira_nl(Tcl_Obj *o) {
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    if (n > 0 && s[n - 1] == '\n') Tcl_SetObjLength(o, n - 1);
}
static void tira_nl_resultado(Tcl_Interp *interp) {
    Tcl_Obj *r = Tcl_GetObjResult(interp);
    int n;
    const char *s = Tcl_GetStringFromObj(r, &n);
    if (n > 0 && s[n - 1] == '\n') {
        if (Tcl_IsShared(r)) { r = Tcl_DuplicateObj(r); Tcl_SetObjResult(interp, r); }
        Tcl_SetObjLength(r, n - 1);
    }
}

/* ---------------------------------------------------------------- scripts de fileevent */
typedef struct Script { Tcl_Interp *interp; Tcl_Channel canal; int mask; Tcl_Obj *script; struct Script *prox; } Script;
static Script *g_scripts;

static Script *acha_script(Tcl_Interp *interp, Tcl_Channel c, int mask) {
    for (Script *s = g_scripts; s; s = s->prox) if (s->interp == interp && s->canal == c && s->mask == mask) return s;
    return 0;
}
static void script_ev(ClientData cd, int mask);
static void apaga_script(Script *sc) {
    pthread_mutex_lock(&g_mcmd);
    for (Script **pp = &g_scripts; *pp; pp = &(*pp)->prox) if (*pp == sc) { *pp = sc->prox; break; }
    pthread_mutex_unlock(&g_mcmd);
    Tcl_DeleteChannelHandler(sc->canal, script_ev, sc);
    Tcl_DecrRefCount(sc->script);
    free(sc);
}
static void script_ev(ClientData cd, int mask) {
    (void)mask;
    Script *sc = cd;
    Tcl_Interp *ip = sc->interp;
    Tcl_Channel c = sc->canal;
    int m = sc->mask;
    Tcl_Obj *o = sc->script;
    Tcl_IncrRefCount(o);
    Tcl_Preserve(ip);
    int r = Tcl_EvalObjEx(ip, o, TCL_EVAL_GLOBAL);
    if (r != TCL_OK) {
        Script *ainda = acha_script(ip, c, m);        /* o script pode ter apagado o próprio handler */
        if (ainda) apaga_script(ainda);
        Tcl_BackgroundError(ip);
    }
    Tcl_DecrRefCount(o);
    Tcl_Release(ip);
}
void mos_tcl12e_limpa_scripts(Tcl_Interp *interp, Tcl_Channel c) {
    for (;;) {
        Script *alvo = 0;
        pthread_mutex_lock(&g_mcmd);
        for (Script *s = g_scripts; s; s = s->prox)
            if ((!interp || s->interp == interp) && (!c || mos_tcl12e_estado(s->canal) == mos_tcl12e_estado(c))) { alvo = s; break; }
        pthread_mutex_unlock(&g_mcmd);
        if (!alvo) return;
        apaga_script(alvo);
    }
}

static int c_fileevent(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const ev[] = {"readable", "writable", 0};
    if (objc != nb + 2 && objc != nb + 3) { Tcl_WrongNumArgs(interp, nb, objv, "channelId event ?script?"); return TCL_ERROR; }
    int i;
    if (indice(interp, objv[nb + 1], ev, "event name", &i) != TCL_OK) return TCL_ERROR;
    int mask = i ? TCL_WRITABLE : TCL_READABLE;
    int modo;
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), &modo);
    if (!c) return TCL_ERROR;
    if (!(modo & mask)) return erro(interp, "channel is not ", mask == TCL_READABLE ? "readable" : "writable", "");
    Script *sc = acha_script(interp, c, mask);
    if (objc == nb + 2) {
        if (sc) Tcl_SetObjResult(interp, sc->script);
        return TCL_OK;
    }
    int n;
    Tcl_GetStringFromObj(objv[nb + 2], &n);
    if (n == 0) { if (sc) apaga_script(sc); return TCL_OK; }
    if (!sc) {
        sc = calloc(1, sizeof *sc);
        sc->interp = interp; sc->canal = c; sc->mask = mask;
        sc->script = objv[nb + 2];
        Tcl_IncrRefCount(sc->script);
        pthread_mutex_lock(&g_mcmd);
        sc->prox = g_scripts; g_scripts = sc;
        pthread_mutex_unlock(&g_mcmd);
        Tcl_CreateChannelHandler(c, mask, script_ev, sc);
    } else {
        Tcl_IncrRefCount(objv[nb + 2]);
        Tcl_DecrRefCount(sc->script);
        sc->script = objv[nb + 2];
    }
    return TCL_OK;
}

/* ---------------------------------------------------------------- comandos de canal */
static int c_puts(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    Tcl_Obj *canalNome = 0, *texto;
    int semNl = 0;
    int a = objc - nb;
    if (a == 1) texto = objv[nb];
    else if (a == 2) {
        if (!strcmp(Tcl_GetString(objv[nb]), "-nonewline")) semNl = 1;
        else canalNome = objv[nb];
        texto = objv[nb + 1];
    } else if (a == 3) {
        if (!strcmp(Tcl_GetString(objv[nb]), "-nonewline")) { semNl = 1; canalNome = objv[nb + 1]; texto = objv[nb + 2]; }
        else if (!strcmp(Tcl_GetString(objv[nb + 2]), "nonewline")) { semNl = 1; canalNome = objv[nb]; texto = objv[nb + 1]; }
        else return erro(interp, "bad argument \"", Tcl_GetString(objv[nb + 2]), "\": should be \"nonewline\"");
    } else { Tcl_WrongNumArgs(interp, nb, objv, "?-nonewline? ?channelId? string"); return TCL_ERROR; }
    Tcl_Channel c;
    const char *nome = canalNome ? Tcl_GetString(canalNome) : "stdout";
    if (canalNome) c = canal_modo(interp, canalNome, TCL_WRITABLE);
    else {
        Tcl_Obj *o = Tcl_NewStringObj("stdout", -1);
        Tcl_IncrRefCount(o);
        c = canal_modo(interp, o, TCL_WRITABLE);
        Tcl_DecrRefCount(o);
    }
    if (!c) return TCL_ERROR;
    if (Tcl_WriteObj(c, texto) < 0) return erro_es(interp, c, "error writing \"", nome);
    if (!semNl && Tcl_WriteChars(c, "\n", 1) < 0) return erro_es(interp, c, "error writing \"", nome);
    return TCL_OK;
}

static int c_gets(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1 && objc != nb + 2) { Tcl_WrongNumArgs(interp, nb, objv, "channelId ?varName?"); return TCL_ERROR; }
    Tcl_Channel c = canal_modo(interp, objv[nb], TCL_READABLE);
    if (!c) return TCL_ERROR;
    Tcl_Obj *linha = Tcl_NewObj();
    Tcl_IncrRefCount(linha);
    int n = Tcl_GetsObj(c, linha);
    if (n < 0) {
        if (!Tcl_Eof(c) && !Tcl_InputBlocked(c)) {
            Tcl_DecrRefCount(linha);
            return erro_es(interp, c, "error reading \"", Tcl_GetString(objv[nb]));
        }
        n = -1;
    }
    if (objc == nb + 2) {
        if (!Tcl_ObjSetVar2(interp, objv[nb + 1], 0, linha, TCL_LEAVE_ERR_MSG)) { Tcl_DecrRefCount(linha); return TCL_ERROR; }
        Tcl_SetObjResult(interp, Tcl_NewIntObj(n));
    } else Tcl_SetObjResult(interp, linha);
    Tcl_DecrRefCount(linha);
    return TCL_OK;
}

static int c_read(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1 && objc != nb + 2) goto args;
    int i = nb, semNl = 0;
    if (!strcmp(Tcl_GetString(objv[i]), "-nonewline")) { semNl = 1; i++; }
    if (i == objc) goto args;
    Tcl_Channel c = canal_modo(interp, objv[i], TCL_READABLE);
    if (!c) return TCL_ERROR;
    const char *nome = Tcl_GetString(objv[i]);
    i++;
    int quantos = -1;
    if (i < objc) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] >= '0' && a[0] <= '9') { if (Tcl_GetIntFromObj(interp, objv[i], &quantos) != TCL_OK) return TCL_ERROR; }
        else if (!strcmp(a, "nonewline")) semNl = 1;
        else return erro(interp, "bad argument \"", a, "\": should be \"nonewline\"");
    }
    Tcl_Obj *r = Tcl_NewObj();
    Tcl_IncrRefCount(r);
    int n = Tcl_ReadChars(c, r, quantos, 0);
    if (n < 0) { Tcl_DecrRefCount(r); return erro_es(interp, c, "error reading \"", nome); }
    if (n > 0 && semNl) {
        if (mos_tcl12e_estado(c)->binario) {
            int k; unsigned char *b = Tcl_GetByteArrayFromObj(r, &k);
            if (k > 0 && b[k - 1] == '\n') Tcl_SetByteArrayLength(r, k - 1);
        } else tira_nl(r);
    }
    Tcl_SetObjResult(interp, r);
    Tcl_DecrRefCount(r);
    return TCL_OK;
args:
    Tcl_WrongNumArgs(interp, nb, objv, "channelId ?numChars?");
    Tcl_AppendResult(interp, " or \"", Tcl_GetString(objv[0]), nb > 1 ? " " : "", nb > 1 ? Tcl_GetString(objv[1]) : "", " ?-nonewline? channelId\"", (char *)0);
    return TCL_ERROR;
}

static int c_close(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "channelId"); return TCL_ERROR; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    if (Tcl_UnregisterChannel(interp, c) != TCL_OK) {
        tira_nl_resultado(interp);                    /* o stderr dos filhos termina em \n */
        return TCL_ERROR;
    }
    return TCL_OK;
}

static int c_flush(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "channelId"); return TCL_ERROR; }
    Tcl_Channel c = canal_modo(interp, objv[nb], TCL_WRITABLE);
    if (!c) return TCL_ERROR;
    if (Tcl_Flush(c) != TCL_OK) return erro_es(interp, c, "error flushing \"", Tcl_GetString(objv[nb]));
    return TCL_OK;
}

static int c_eof(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "channelId"); return TCL_ERROR; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_Eof(c)));
    return TCL_OK;
}

static int c_seek(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const orig[] = {"start", "current", "end", 0};
    static const int modos[] = {SEEK_SET, SEEK_CUR, SEEK_END};
    if (objc != nb + 2 && objc != nb + 3) { Tcl_WrongNumArgs(interp, nb, objv, "channelId offset ?origin?"); return TCL_ERROR; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    Tcl_WideInt off;
    if (Tcl_GetWideIntFromObj(interp, objv[nb + 1], &off) != TCL_OK) return TCL_ERROR;
    int m = 0;
    if (objc == nb + 3 && indice(interp, objv[nb + 2], orig, "origin", &m) != TCL_OK) return TCL_ERROR;
    if (Tcl_Seek(c, off, modos[m]) < 0) return erro_es(interp, c, "error during seek on \"", Tcl_GetString(objv[nb]));
    Tcl_ResetResult(interp);
    return TCL_OK;
}

static int c_tell(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "channelId"); return TCL_ERROR; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    Tcl_SetObjResult(interp, Tcl_NewWideIntObj(Tcl_Tell(c)));
    return TCL_OK;
}

static int c_fblocked(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "channelId"); return TCL_ERROR; }
    Tcl_Channel c = canal_modo(interp, objv[nb], TCL_READABLE);
    if (!c) return TCL_ERROR;
    Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_InputBlocked(c)));
    return TCL_OK;
}

static int c_fconfigure(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc < nb + 1 || ((objc - nb) % 2 == 0 && objc != nb + 2)) {
        Tcl_WrongNumArgs(interp, nb, objv, "channelId ?optionName? ?value? ?optionName value?...");
        return TCL_ERROR;
    }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    if (objc == nb + 1 || objc == nb + 2) {
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        if (Tcl_GetChannelOption(interp, c, objc == nb + 2 ? Tcl_GetString(objv[nb + 1]) : 0, &ds) != TCL_OK) {
            Tcl_DStringFree(&ds);
            return TCL_ERROR;
        }
        Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds)));
        Tcl_DStringFree(&ds);
        return TCL_OK;
    }
    for (int i = nb + 1; i < objc; i += 2)
        if (Tcl_SetChannelOption(interp, c, Tcl_GetString(objv[i]), Tcl_GetString(objv[i + 1])) != TCL_OK) return TCL_ERROR;
    Tcl_ResetResult(interp);
    return TCL_OK;
}

static int c_open(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc < nb + 1 || objc > nb + 3) { Tcl_WrongNumArgs(interp, nb, objv, "fileName ?access? ?permissions?"); return TCL_ERROR; }
    int perm = 0666;
    const char *modo = objc > nb + 1 ? Tcl_GetString(objv[nb + 1]) : "r";
    if (objc == nb + 3 && Tcl_GetIntFromObj(interp, objv[nb + 2], &perm) != TCL_OK) return TCL_ERROR;
    const char *nome = Tcl_GetString(objv[nb]);
    Tcl_Channel c;
    if (nome[0] != '|') c = Tcl_FSOpenFileChannel(interp, objv[nb], modo, perm);
    else {
        int n; const char **v;
        if (Tcl_SplitList(interp, nome + 1, &n, &v) != TCL_OK) return TCL_ERROR;
        int busca = 0;
        int fl;
        /* o modo do pipeline segue as mesmas regras de leitura e escrita do open de arquivo */
        if (modo[0] >= 'a' && modo[0] <= 'z') {
            int rw = strchr(modo, '+') != 0;
            if (modo[0] == 'r') fl = rw ? O_RDWR : O_RDONLY;
            else if (modo[0] == 'w' || modo[0] == 'a') fl = rw ? O_RDWR : O_WRONLY;
            else { Tcl_Free((char *)v); return erro(interp, "illegal access mode \"", modo, "\""); }
        } else {
            fl = strstr(modo, "RDWR") ? O_RDWR : strstr(modo, "WRONLY") ? O_WRONLY : O_RDONLY;
        }
        (void)busca;
        int flags = TCL_ENFORCE_MODE | TCL_STDERR;
        flags |= fl == O_RDWR ? (TCL_STDIN | TCL_STDOUT) : fl == O_WRONLY ? TCL_STDIN : TCL_STDOUT;
        c = Tcl_OpenCommandChannel(interp, n, v, flags);
        Tcl_Free((char *)v);
    }
    if (!c) return TCL_ERROR;
    Tcl_RegisterChannel(interp, c);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_GetChannelName(c), -1));
    return TCL_OK;
}

/* ---------------------------------------------------------------- fcopy */
typedef struct Copia {
    Tcl_Interp *interp;
    Tcl_Channel in, out;
    int resta;
    long total;
    Tcl_Obj *cmd, *buf;
    int bloqIn, bloqOut, bufOut;
    int handlers;
    struct Copia *prox;
} Copia;
static Copia *g_copias;

static void copia_ev(ClientData cd, int mask);
static void copia_solta(Copia *c) {
    pthread_mutex_lock(&g_mcmd);
    for (Copia **pp = &g_copias; *pp; pp = &(*pp)->prox) if (*pp == c) { *pp = c->prox; break; }
    pthread_mutex_unlock(&g_mcmd);
    Estado *ei = mos_tcl12e_estado(c->in), *eo = mos_tcl12e_estado(c->out);
    ei->copiando = eo->copiando = 0;
    if (c->handlers & TCL_READABLE) Tcl_DeleteChannelHandler(c->in, copia_ev, c);
    if (c->handlers & TCL_WRITABLE) Tcl_DeleteChannelHandler(c->out, copia_ev, c);
    if (!ei->fechando) Tcl_SetChannelOption(0, c->in, "-blocking", c->bloqIn ? "1" : "0");
    if (!eo->fechando) {
        Tcl_SetChannelOption(0, c->out, "-blocking", c->bloqOut ? "1" : "0");
        eo->buffering = c->bufOut;
    }
    if (c->cmd) Tcl_DecrRefCount(c->cmd);
    Tcl_DecrRefCount(c->buf);
    free(c);
}
void mos_tcl12e_para_copia(Tcl_Channel ch) {
    Estado *s = mos_tcl12e_estado(ch);
    for (;;) {
        Copia *alvo = 0;
        pthread_mutex_lock(&g_mcmd);
        for (Copia *c = g_copias; c; c = c->prox)
            if (mos_tcl12e_estado(c->in) == s || mos_tcl12e_estado(c->out) == s) { alvo = c; break; }
        pthread_mutex_unlock(&g_mcmd);
        if (!alvo) return;
        copia_solta(alvo);
    }
}

static void copia_espera(Copia *c, int mask) {
    if ((mask & TCL_READABLE) && !(c->handlers & TCL_READABLE)) Tcl_CreateChannelHandler(c->in, TCL_READABLE, copia_ev, c);
    if (!(mask & TCL_READABLE) && (c->handlers & TCL_READABLE)) Tcl_DeleteChannelHandler(c->in, copia_ev, c);
    if ((mask & TCL_WRITABLE) && !(c->handlers & TCL_WRITABLE)) Tcl_CreateChannelHandler(c->out, TCL_WRITABLE, copia_ev, c);
    if (!(mask & TCL_WRITABLE) && (c->handlers & TCL_WRITABLE)) Tcl_DeleteChannelHandler(c->out, copia_ev, c);
    c->handlers = mask;
}

/* um passo da cópia: 1 terminou (msg com o erro, se houve), 0 esperando evento */
static int copia_passo(Copia *c, Tcl_Obj **msg) {
    Estado *ei = mos_tcl12e_estado(c->in), *eo = mos_tcl12e_estado(c->out);
    int bs = ei->bufsize > eo->bufsize ? ei->bufsize : eo->bufsize;
    *msg = 0;
    for (;;) {
        if (c->resta == 0) return 1;
        int pede = c->resta < 0 || c->resta > bs ? bs : c->resta;
        ei->copiando = eo->copiando = 0;
        int n = Tcl_ReadChars(c->in, c->buf, pede, 0);
        if (n < 0) {
            int e = MOS_E;
            *msg = Tcl_NewStringObj("error reading \"", -1);
            Tcl_AppendStringsToObj(*msg, Tcl_GetChannelName(c->in), "\": ", Tcl_ErrnoMsg(e), (char *)0);
            return 1;
        }
        if (n == 0) {
            if (Tcl_Eof(c->in)) return 1;
            ei->copiando = eo->copiando = 1;
            if (!c->cmd) { Tcl_Sleep(1); continue; }  /* síncrona: os canais já estão bloqueantes */
            copia_espera(c, TCL_READABLE);
            return 0;
        }
        if (Tcl_WriteObj(c->out, c->buf) < 0) {
            int e = MOS_E;
            *msg = Tcl_NewStringObj("error writing \"", -1);
            Tcl_AppendStringsToObj(*msg, Tcl_GetChannelName(c->out), "\": ", Tcl_ErrnoMsg(e), (char *)0);
            return 1;
        }
        c->total += n;
        if (c->resta > 0) c->resta -= n;
        ei->copiando = eo->copiando = 1;
        if (c->cmd && eo->bgFlush) { copia_espera(c, TCL_WRITABLE); return 0; }
        if (c->cmd && Tcl_Eof(c->in)) return 1;
    }
}

static void copia_fim(Copia *c, Tcl_Obj *msg) {
    Estado *eo = mos_tcl12e_estado(c->out);
    eo->copiando = 0;
    if (!msg && Tcl_Flush(c->out) != TCL_OK) {
        int e = MOS_E;
        msg = Tcl_NewStringObj("error writing \"", -1);
        Tcl_AppendStringsToObj(msg, Tcl_GetChannelName(c->out), "\": ", Tcl_ErrnoMsg(e), (char *)0);
    }
    Tcl_Interp *ip = c->interp;
    Tcl_Obj *cmd = Tcl_DuplicateObj(c->cmd);
    Tcl_IncrRefCount(cmd);
    Tcl_ListObjAppendElement(ip, cmd, Tcl_NewLongObj(c->total));
    if (msg) Tcl_ListObjAppendElement(ip, cmd, msg);
    copia_solta(c);
    Tcl_Preserve(ip);
    if (Tcl_EvalObjEx(ip, cmd, TCL_EVAL_GLOBAL) != TCL_OK) Tcl_BackgroundError(ip);
    Tcl_Release(ip);
    Tcl_DecrRefCount(cmd);
}

static void copia_ev(ClientData cd, int mask) {
    (void)mask;
    Copia *c = cd;
    Tcl_Obj *msg;
    if (copia_passo(c, &msg)) copia_fim(c, msg);
}

static int c_fcopy(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const sw[] = {"-size", "-command", 0};
    if (objc < nb + 2 || objc > nb + 6 || (objc - nb) % 2) {
        Tcl_WrongNumArgs(interp, nb, objv, "input output ?-size size? ?-command callback?");
        return TCL_ERROR;
    }
    Tcl_Channel in = canal_modo(interp, objv[nb], TCL_READABLE);
    if (!in) return TCL_ERROR;
    Tcl_Channel out = canal_modo(interp, objv[nb + 1], TCL_WRITABLE);
    if (!out) return TCL_ERROR;
    int tam = -1;
    Tcl_Obj *cmd = 0;
    for (int i = nb + 2; i < objc; i += 2) {
        int k;
        if (indice(interp, objv[i], sw, "switch", &k) != TCL_OK) return TCL_ERROR;
        if (k == 0) {
            if (Tcl_GetIntFromObj(interp, objv[i + 1], &tam) != TCL_OK) return TCL_ERROR;
            if (tam < 0) tam = -1;
        } else cmd = objv[i + 1];
    }
    Estado *ei = mos_tcl12e_estado(in), *eo = mos_tcl12e_estado(out);
    if (ei->copiando) return erro(interp, "channel \"", Tcl_GetString(objv[nb]), "\" is busy");
    if (eo->copiando) return erro(interp, "channel \"", Tcl_GetString(objv[nb + 1]), "\" is busy");
    Copia *c = calloc(1, sizeof *c);
    c->interp = interp; c->in = in; c->out = out; c->resta = tam;
    c->buf = Tcl_NewObj(); Tcl_IncrRefCount(c->buf);
    c->bloqIn = ei->bloqueante; c->bloqOut = eo->bloqueante; c->bufOut = eo->buffering;
    if (cmd) { c->cmd = cmd; Tcl_IncrRefCount(cmd); }
    const char *b = cmd ? "0" : "1";                  /* síncrona bloqueia, em segundo plano não */
    Tcl_SetChannelOption(0, in, "-blocking", b);
    if (eo != ei) Tcl_SetChannelOption(0, out, "-blocking", b);
    eo->buffering = BUF_FULL;
    pthread_mutex_lock(&g_mcmd);
    c->prox = g_copias; g_copias = c;
    pthread_mutex_unlock(&g_mcmd);
    ei->copiando = eo->copiando = 1;
    if (cmd) { copia_espera(c, TCL_READABLE); return TCL_OK; }
    Tcl_Obj *msg;
    copia_passo(c, &msg);
    eo->copiando = 0;
    int fr = Tcl_Flush(out);
    long total = c->total;
    copia_solta(c);
    if (msg) { Tcl_SetObjResult(interp, msg); return TCL_ERROR; }
    if (fr != TCL_OK) return erro_es(interp, out, "error writing \"", Tcl_GetString(objv[nb + 1]));
    Tcl_SetObjResult(interp, Tcl_NewLongObj(total));
    return TCL_OK;
}

/* ---------------------------------------------------------------- socket */
typedef struct Aceite { Tcl_Interp *interp; Tcl_Obj *script; struct Aceite *prox; } Aceite;
static Aceite *g_aceites;

static void aceite_cb(ClientData cd, Tcl_Channel c, char *end, int porta) {
    Aceite *a = cd;
    if (!a->interp) { Tcl_Close(0, c); return; }
    Tcl_Interp *ip = a->interp;
    Tcl_RegisterChannel(ip, c);
    Tcl_RegisterChannel(0, c);                        /* protege o canal enquanto o script roda */
    char p[16];
    snprintf(p, sizeof p, "%d", porta);
    Tcl_Obj *s = Tcl_DuplicateObj(a->script);
    Tcl_IncrRefCount(s);
    Tcl_AppendStringsToObj(s, " ", Tcl_GetChannelName(c), " ", end, " ", p, (char *)0);
    Tcl_Preserve(ip);
    if (Tcl_EvalObjEx(ip, s, TCL_EVAL_GLOBAL) != TCL_OK) {
        Tcl_BackgroundError(ip);
        Tcl_UnregisterChannel(ip, c);
    }
    Tcl_Release(ip);
    Tcl_DecrRefCount(s);
    Tcl_UnregisterChannel(0, c);
}
static void aceite_fecha(ClientData cd) {
    Aceite *a = cd;
    pthread_mutex_lock(&g_mcmd);
    for (Aceite **pp = &g_aceites; *pp; pp = &(*pp)->prox) if (*pp == a) { *pp = a->prox; break; }
    pthread_mutex_unlock(&g_mcmd);
    Tcl_DecrRefCount(a->script);
    free(a);
}

static int porta_de(Tcl_Interp *interp, Tcl_Obj *o, int *p) {
    if (Tcl_GetIntFromObj(interp, o, p) != TCL_OK) return TCL_ERROR;
    if (*p < 0 || *p > 0xFFFF) return erro(interp, "couldn't open socket: port number too high", "", "");
    return TCL_OK;
}

static int c_socket(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const op[] = {"-async", "-myaddr", "-myport", "-server", 0};
    int async = 0, minhaPorta = 0, i;
    const char *meu = 0;
    Tcl_Obj *script = 0;
    for (i = nb; i < objc; i++) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] != '-') break;
        int k;
        if (indice(interp, objv[i], op, "option", &k) != TCL_OK) return TCL_ERROR;
        if (k == 0) {
            if (script) return erro(interp, "cannot set -async option for server sockets", "", "");
            async = 1;
        } else {
            if (++i >= objc) return erro(interp, "no argument given for ", op[k], " option");
            if (k == 1) meu = Tcl_GetString(objv[i]);
            else if (k == 2) { if (porta_de(interp, objv[i], &minhaPorta) != TCL_OK) return TCL_ERROR; }
            else {
                if (async) return erro(interp, "cannot set -async option for server sockets", "", "");
                script = objv[i];
            }
        }
    }
    if (script) {
        if (minhaPorta) return erro(interp, "option -myport is not valid for servers", "", "");
        if (i != objc - 1) goto args;
        int porta;
        if (porta_de(interp, objv[i], &porta) != TCL_OK) return TCL_ERROR;
        Aceite *a = calloc(1, sizeof *a);
        a->interp = interp;
        a->script = script; Tcl_IncrRefCount(script);
        Tcl_Channel c = Tcl_OpenTcpServer(interp, porta, meu, aceite_cb, a);
        if (!c) { Tcl_DecrRefCount(script); free(a); return TCL_ERROR; }
        pthread_mutex_lock(&g_mcmd);
        a->prox = g_aceites; g_aceites = a;
        pthread_mutex_unlock(&g_mcmd);
        Tcl_CreateCloseHandler(c, aceite_fecha, a);
        Tcl_RegisterChannel(interp, c);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_GetChannelName(c), -1));
        return TCL_OK;
    }
    if (i != objc - 2) goto args;
    int porta;
    if (porta_de(interp, objv[i + 1], &porta) != TCL_OK) return TCL_ERROR;
    Tcl_Channel c = Tcl_OpenTcpClient(interp, porta, Tcl_GetString(objv[i]), meu, minhaPorta, async);
    if (!c) return TCL_ERROR;
    Tcl_RegisterChannel(interp, c);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_GetChannelName(c), -1));
    return TCL_OK;
args:
    Tcl_ResetResult(interp);
    Tcl_AppendResult(interp, "wrong # args: should be either:\n", Tcl_GetString(objv[0]),
                     " ?-myaddr addr? ?-myport myport? ?-async? host port\n", Tcl_GetString(objv[0]),
                     " -server command ?-myaddr addr? port", (char *)0);
    return TCL_ERROR;
}

/* ---------------------------------------------------------------- after, update, vwait */
typedef struct Depois { Tcl_Interp *interp; int id; Tcl_Obj *script; Tcl_TimerToken tok; int ocioso; struct Depois *prox; } Depois;
static Depois *g_depois;
static int g_depois_id;

static void depois_tira(Depois *d) {
    pthread_mutex_lock(&g_mcmd);
    for (Depois **pp = &g_depois; *pp; pp = &(*pp)->prox) if (*pp == d) { *pp = d->prox; break; }
    pthread_mutex_unlock(&g_mcmd);
}
static void depois_roda(ClientData cd) {
    Depois *d = cd;
    depois_tira(d);
    Tcl_Interp *ip = d->interp;
    Tcl_Preserve(ip);
    if (Tcl_EvalObjEx(ip, d->script, TCL_EVAL_GLOBAL) != TCL_OK) Tcl_BackgroundError(ip);
    Tcl_Release(ip);
    Tcl_DecrRefCount(d->script);
    free(d);
}
static void depois_cancela(Depois *d) {
    depois_tira(d);
    if (d->ocioso) Tcl_CancelIdleCall(depois_roda, d);
    else Tcl_DeleteTimerHandler(d->tok);
    Tcl_DecrRefCount(d->script);
    free(d);
}
static Depois *depois_id(Tcl_Interp *interp, const char *s) {
    if (strncmp(s, "after#", 6)) return 0;
    char *f;
    long n = strtol(s + 6, &f, 10);
    if (*f || f == s + 6) return 0;
    for (Depois *d = g_depois; d; d = d->prox) if (d->interp == interp && d->id == n) return d;
    return 0;
}
static Depois *depois_novo(Tcl_Interp *interp, Tcl_Obj *script, int ocioso) {
    Depois *d = calloc(1, sizeof *d);
    d->interp = interp; d->script = script; d->ocioso = ocioso;
    Tcl_IncrRefCount(script);
    pthread_mutex_lock(&g_mcmd);
    d->id = g_depois_id++;
    d->prox = g_depois; g_depois = d;
    pthread_mutex_unlock(&g_mcmd);
    return d;
}

static int c_after(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const op[] = {"cancel", "idle", "info", 0};
    if (objc < nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "option ?arg arg ...?"); return TCL_ERROR; }
    int ms;
    char id[32];
    if (Tcl_GetIntFromObj(0, objv[nb], &ms) == TCL_OK) {
        if (ms < 0) ms = 0;
        if (objc == nb + 1) {
            Tcl_Time t0, t1;
            mos_tcl12e_agora(&t0);
            for (;;) {                                /* respeita os limites de tempo do intérprete */
                mos_tcl12e_agora(&t1);
                long passou = (t1.sec - t0.sec) * 1000 + (t1.usec - t0.usec) / 1000;
                if (passou >= ms) break;
                if (Tcl_LimitExceeded(interp)) return erro(interp, "limit exceeded", "", "");
                long falta = ms - passou;
                Tcl_Sleep(falta > 50 ? 50 : (int)falta);
            }
            Tcl_ResetResult(interp);
            return TCL_OK;
        }
        Tcl_Obj *s = objc == nb + 2 ? objv[nb + 1] : Tcl_ConcatObj(objc - nb - 1, objv + nb + 1);
        Depois *d = depois_novo(interp, s, 0);
        d->tok = Tcl_CreateTimerHandler(ms, depois_roda, d);
        snprintf(id, sizeof id, "after#%d", d->id);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(id, -1));
        return TCL_OK;
    }
    int k;
    if (indice(0, objv[nb], op, "argument", &k) != TCL_OK)
        return erro(interp, "bad argument \"", Tcl_GetString(objv[nb]), "\": must be cancel, idle, info, or an integer");
    if (k == 0) {
        if (objc < nb + 2) { Tcl_WrongNumArgs(interp, nb + 1, objv, "id|command"); return TCL_ERROR; }
        Tcl_Obj *s = objc == nb + 2 ? objv[nb + 1] : Tcl_ConcatObj(objc - nb - 1, objv + nb + 1);
        Tcl_IncrRefCount(s);
        const char *t = Tcl_GetString(s);
        Depois *d = depois_id(interp, t);
        if (!d)
            for (Depois *x = g_depois; x; x = x->prox) if (x->interp == interp && !strcmp(Tcl_GetString(x->script), t)) { d = x; break; }
        if (d) depois_cancela(d);
        Tcl_DecrRefCount(s);
        Tcl_ResetResult(interp);
        return TCL_OK;
    }
    if (k == 1) {
        if (objc < nb + 2) { Tcl_WrongNumArgs(interp, nb + 1, objv, "script script ..."); return TCL_ERROR; }
        Tcl_Obj *s = objc == nb + 2 ? objv[nb + 1] : Tcl_ConcatObj(objc - nb - 1, objv + nb + 1);
        Depois *d = depois_novo(interp, s, 1);
        Tcl_DoWhenIdle(depois_roda, d);
        snprintf(id, sizeof id, "after#%d", d->id);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(id, -1));
        return TCL_OK;
    }
    if (objc == nb + 1) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        for (Depois *d = g_depois; d; d = d->prox)
            if (d->interp == interp) { snprintf(id, sizeof id, "after#%d", d->id); Tcl_ListObjAppendElement(interp, l, Tcl_NewStringObj(id, -1)); }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    if (objc != nb + 2) { Tcl_WrongNumArgs(interp, nb + 1, objv, "?id?"); return TCL_ERROR; }
    Depois *d = depois_id(interp, Tcl_GetString(objv[nb + 1]));
    if (!d) return erro(interp, "event \"", Tcl_GetString(objv[nb + 1]), "\" doesn't exist");
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(interp, l, d->script);
    Tcl_ListObjAppendElement(interp, l, Tcl_NewStringObj(d->ocioso ? "idle" : "timer", -1));
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}

static int c_update(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const op[] = {"idletasks", 0};
    int fl;
    if (objc == nb) fl = TCL_ALL_EVENTS | TCL_DONT_WAIT;
    else if (objc == nb + 1) {
        int k;
        if (indice(interp, objv[nb], op, "option", &k) != TCL_OK) return TCL_ERROR;
        fl = TCL_WINDOW_EVENTS | TCL_IDLE_EVENTS | TCL_DONT_WAIT;
    } else { Tcl_WrongNumArgs(interp, nb, objv, "?idletasks?"); return TCL_ERROR; }
    while (Tcl_DoOneEvent(fl)) {
        if (Tcl_LimitExceeded(interp)) return erro(interp, "limit exceeded", "", "");
    }
    Tcl_ResetResult(interp);
    return TCL_OK;
}

static char *vwait_traco(ClientData cd, Tcl_Interp *interp, const char *n1, const char *n2, int fl) {
    (void)interp; (void)n1; (void)n2; (void)fl;
    *(int *)cd = 1;
    return 0;
}
static int c_vwait(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "name"); return TCL_ERROR; }
    const char *nome = Tcl_GetString(objv[nb]);
    int feito = 0, achou = 1, limite = 0;
    int fl = TCL_GLOBAL_ONLY | TCL_TRACE_WRITES | TCL_TRACE_UNSETS;
    if (Tcl_TraceVar(interp, nome, fl, vwait_traco, &feito) != TCL_OK) return TCL_ERROR;
    while (!feito) {
        if (Tcl_LimitExceeded(interp)) { limite = 1; break; }
        if (!Tcl_DoOneEvent(TCL_ALL_EVENTS)) { achou = 0; break; }
    }
    Tcl_UntraceVar(interp, nome, fl, vwait_traco, &feito);
    Tcl_ResetResult(interp);
    if (limite) return erro(interp, "limit exceeded", "", "");
    if (!achou) return erro(interp, "can't wait for variable \"", nome, "\": would wait forever");
    return TCL_OK;
}

/* ---------------------------------------------------------------- exec e pid */
static int c_exec(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const sw[] = {"-ignorestderr", "-keepnewline", "--", 0};
    int manterNl = 0, ignErr = 0, i;
    for (i = nb; i < objc; i++) {
        if (Tcl_GetString(objv[i])[0] != '-') break;
        int k;
        if (indice(interp, objv[i], sw, "switch", &k) != TCL_OK) return TCL_ERROR;
        if (k == 0) ignErr = 1;
        else if (k == 1) manterNl = 1;
        else { i++; break; }
    }
    if (i >= objc) { Tcl_WrongNumArgs(interp, nb, objv, "?switches? arg ?arg ...?"); return TCL_ERROR; }
    int fundo = 0, fim = objc;
    const char *u = Tcl_GetString(objv[objc - 1]);
    if (u[0] == '&' && !u[1]) { fim--; fundo = 1; }
    int argc = fim - i;
    if (argc <= 0) { Tcl_WrongNumArgs(interp, nb, objv, "?switches? arg ?arg ...?"); return TCL_ERROR; }
    const char **argv = malloc(sizeof(char *) * (size_t)(argc + 1));
    for (int k = 0; k < argc; k++) argv[k] = Tcl_GetString(objv[i + k]);
    argv[argc] = 0;
    int flags = fundo ? 0 : (ignErr ? TCL_STDOUT : (TCL_STDOUT | TCL_STDERR));
    Tcl_ResetResult(interp);
    Tcl_Channel c = Tcl_OpenCommandChannel(interp, argc, argv, flags);
    free((void *)argv);
    if (!c) return TCL_ERROR;
    if (fundo) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        Tcl_IncrRefCount(l);
        mos_tcl12e_pids(c, l, 1);
        if (Tcl_Close(interp, c) != TCL_OK) { Tcl_DecrRefCount(l); return TCL_ERROR; }
        Tcl_SetObjResult(interp, l);
        Tcl_DecrRefCount(l);
        return TCL_OK;
    }
    Tcl_Obj *r = Tcl_NewObj();
    Tcl_IncrRefCount(r);
    if (Tcl_GetChannelHandle(c, TCL_READABLE, 0) == TCL_OK && Tcl_ReadChars(c, r, -1, 0) < 0) {
        int e = MOS_E;
        Tcl_Close(0, c);
        Tcl_DecrRefCount(r);
        MOS_E = e;
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "error reading output from command: ", Tcl_PosixError(interp), (char *)0);
        return TCL_ERROR;
    }
    if (Tcl_Close(interp, c) != TCL_OK) {
        Tcl_DecrRefCount(r);
        tira_nl_resultado(interp);
        return TCL_ERROR;
    }
    if (!manterNl) tira_nl(r);
    Tcl_SetObjResult(interp, r);
    Tcl_DecrRefCount(r);
    return TCL_OK;
}

static int c_pid(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc > nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "?channelId?"); return TCL_ERROR; }
    if (objc == nb) { Tcl_SetObjResult(interp, Tcl_NewLongObj((long)getpid())); return TCL_OK; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    mos_tcl12e_pids(c, l, 0);
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}

/* ---------------------------------------------------------------- encoding */
static int c_encoding(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const op[] = {"convertfrom", "convertto", "dirs", "names", "system", 0};
    if (objc < nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "option ?arg ...?"); return TCL_ERROR; }
    int k;
    if (indice(interp, objv[nb], op, "option", &k) != TCL_OK) return TCL_ERROR;
    switch (k) {
    case 0: case 1: {
        Tcl_Obj *dado;
        Tcl_Encoding e;
        if (objc == nb + 2) { e = Tcl_GetEncoding(interp, 0); dado = objv[nb + 1]; }
        else if (objc == nb + 3) { if (Tcl_GetEncodingFromObj(interp, objv[nb + 1], &e) != TCL_OK) return TCL_ERROR; dado = objv[nb + 2]; }
        else { Tcl_WrongNumArgs(interp, nb + 1, objv, k == 0 ? "?encoding? data" : "?encoding? string"); return TCL_ERROR; }
        Tcl_DString ds;
        if (k == 0) {
            int n; unsigned char *b = Tcl_GetByteArrayFromObj(dado, &n);
            Tcl_ExternalToUtfDString(e, (const char *)b, n, &ds);
            Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds)));
        } else {
            int n; const char *s = Tcl_GetStringFromObj(dado, &n);
            Tcl_UtfToExternalDString(e, s, n, &ds);
            Tcl_SetObjResult(interp, Tcl_NewByteArrayObj((const unsigned char *)Tcl_DStringValue(&ds), Tcl_DStringLength(&ds)));
        }
        Tcl_DStringFree(&ds);
        Tcl_FreeEncoding(e);
        return TCL_OK;
    }
    case 2:
        if (objc > nb + 2) { Tcl_WrongNumArgs(interp, nb + 1, objv, "?dirList?"); return TCL_ERROR; }
        if (objc == nb + 1) { Tcl_SetObjResult(interp, Tcl_GetEncodingSearchPath()); return TCL_OK; }
        if (Tcl_SetEncodingSearchPath(objv[nb + 1]) != TCL_OK)
            return erro(interp, "expected directory list but got \"", Tcl_GetString(objv[nb + 1]), "\"");
        Tcl_SetObjResult(interp, objv[nb + 1]);
        return TCL_OK;
    case 3:
        if (objc > nb + 1) { Tcl_WrongNumArgs(interp, nb + 1, objv, 0); return TCL_ERROR; }
        Tcl_GetEncodingNames(interp);
        return TCL_OK;
    default:
        if (objc > nb + 2) { Tcl_WrongNumArgs(interp, nb + 1, objv, "?encoding?"); return TCL_ERROR; }
        if (objc == nb + 1) { Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_GetEncodingName(0), -1)); return TCL_OK; }
        return Tcl_SetSystemEncoding(interp, Tcl_GetString(objv[nb + 1]));
    }
}

/* ---------------------------------------------------------------- chan */
static int c_pending(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    static const char *const op[] = {"input", "output", 0};
    if (objc != nb + 2) { Tcl_WrongNumArgs(interp, nb, objv, "mode channelId"); return TCL_ERROR; }
    int k, modo;
    if (indice(interp, objv[nb], op, "mode", &k) != TCL_OK) return TCL_ERROR;
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb + 1]), &modo);
    if (!c) return TCL_ERROR;
    int n = -1;
    if (k == 0 && (modo & TCL_READABLE)) n = Tcl_InputBuffered(c) + Tcl_ChannelBuffered(c);
    if (k == 1 && (modo & TCL_WRITABLE)) n = Tcl_OutputBuffered(c);
    Tcl_SetObjResult(interp, Tcl_NewIntObj(n));
    return TCL_OK;
}

static int c_truncate(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc != nb + 1 && objc != nb + 2) { Tcl_WrongNumArgs(interp, nb, objv, "channelId ?length?"); return TCL_ERROR; }
    Tcl_Channel c = Tcl_GetChannel(interp, Tcl_GetString(objv[nb]), 0);
    if (!c) return TCL_ERROR;
    Tcl_WideInt len;
    if (objc == nb + 2) {
        if (Tcl_GetWideIntFromObj(interp, objv[nb + 1], &len) != TCL_OK) return TCL_ERROR;
        if (len < 0) return erro(interp, "cannot truncate to negative length of file", "", "");
    } else {
        len = Tcl_Tell(c);
        if (len < 0) return erro_es(interp, c, "could not determine current location in \"", Tcl_GetString(objv[nb]));
    }
    if (Tcl_TruncateChannel(c, len) != TCL_OK) return erro_es(interp, c, "error during truncate on \"", Tcl_GetString(objv[nb]));
    return TCL_OK;
}

static int c_names(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) {
    if (objc > nb + 1) { Tcl_WrongNumArgs(interp, nb, objv, "?pattern?"); return TCL_ERROR; }
    return Tcl_GetChannelNamesEx(interp, objc == nb + 1 ? Tcl_GetString(objv[nb]) : 0);
}

typedef int (*Impl)(Tcl_Interp *, int, Tcl_Obj *const[], int);
#define OBJCMD(nome, impl) static int nome(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) { (void)cd; return impl(interp, objc, objv, 1); }
OBJCMD(cmd_puts, c_puts) OBJCMD(cmd_gets, c_gets) OBJCMD(cmd_read, c_read) OBJCMD(cmd_open, c_open)
OBJCMD(cmd_close, c_close) OBJCMD(cmd_flush, c_flush) OBJCMD(cmd_eof, c_eof) OBJCMD(cmd_seek, c_seek)
OBJCMD(cmd_tell, c_tell) OBJCMD(cmd_fconfigure, c_fconfigure) OBJCMD(cmd_fblocked, c_fblocked)
OBJCMD(cmd_fcopy, c_fcopy) OBJCMD(cmd_fileevent, c_fileevent) OBJCMD(cmd_socket, c_socket)
OBJCMD(cmd_after, c_after) OBJCMD(cmd_update, c_update) OBJCMD(cmd_vwait, c_vwait) OBJCMD(cmd_exec, c_exec)
OBJCMD(cmd_pid, c_pid) OBJCMD(cmd_encoding, c_encoding)

static int c_create(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) { (void)nb; return mos_tcl12e_chan_create(interp, objc, objv); }
static int c_postevent(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int nb) { (void)nb; return mos_tcl12e_chan_postevent(interp, objc, objv); }

static int cmd_chan(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const sub[] = {"blocked", "close", "configure", "copy", "create", "eof", "event", "flush",
                                      "gets", "names", "pending", "postevent", "puts", "read", "seek", "tell", "truncate", 0};
    static const Impl impl[] = {c_fblocked, c_close, c_fconfigure, c_fcopy, c_create, c_eof, c_fileevent, c_flush,
                                c_gets, c_names, c_pending, c_postevent, c_puts, c_read, c_seek, c_tell, c_truncate};
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "subcommand ?argument ...?"); return TCL_ERROR; }
    int k;
    if (indice(0, objv[1], sub, "subcommand", &k) != TCL_OK) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "unknown or ambiguous subcommand \"", Tcl_GetString(objv[1]), "\": must be ", (char *)0);
        for (int i = 0; sub[i]; i++) Tcl_AppendResult(interp, i ? (sub[i + 1] ? ", " : ", or ") : "", sub[i], (char *)0);
        return TCL_ERROR;
    }
    return impl[k](interp, objc, objv, 2);
}

/* ---------------------------------------------------------------- registro */
static void cmds_some(ClientData cd, Tcl_Interp *interp) {
    (void)cd;
    for (;;) {
        Depois *d = 0;
        pthread_mutex_lock(&g_mcmd);
        for (Depois *x = g_depois; x; x = x->prox) if (x->interp == interp) { d = x; break; }
        pthread_mutex_unlock(&g_mcmd);
        if (!d) break;
        depois_cancela(d);
    }
    pthread_mutex_lock(&g_mcmd);
    for (Aceite *a = g_aceites; a; a = a->prox) if (a->interp == interp) a->interp = 0;
    pthread_mutex_unlock(&g_mcmd);
    for (;;) {
        Copia *c = 0;
        pthread_mutex_lock(&g_mcmd);
        for (Copia *x = g_copias; x; x = x->prox) if (x->interp == interp) { c = x; break; }
        pthread_mutex_unlock(&g_mcmd);
        if (!c) break;
        copia_solta(c);
    }
    mos_tcl12e_limpa_scripts(interp, 0);
}

void mos_tcl12_cmds_es(Tcl_Interp *interp) {
    static const struct { const char *nome; Tcl_ObjCmdProc *p; } t[] = {
        {"puts", cmd_puts}, {"gets", cmd_gets}, {"read", cmd_read}, {"open", cmd_open}, {"close", cmd_close},
        {"flush", cmd_flush}, {"eof", cmd_eof}, {"seek", cmd_seek}, {"tell", cmd_tell},
        {"fconfigure", cmd_fconfigure}, {"fblocked", cmd_fblocked}, {"fcopy", cmd_fcopy},
        {"fileevent", cmd_fileevent}, {"chan", cmd_chan}, {"socket", cmd_socket}, {"after", cmd_after},
        {"update", cmd_update}, {"vwait", cmd_vwait}, {"exec", cmd_exec}, {"pid", cmd_pid},
        {"encoding", cmd_encoding},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) Tcl_CreateObjCommand(interp, t[i].nome, t[i].p, 0, 0);
    Tcl_CallWhenDeleted(interp, cmds_some, 0);
    mos_tcl12e_inicia_interp(interp);
}
