/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), núcleo dos canais (onda 12): Tcl_CreateChannel e a pilha de
 * camadas, buffers de entrada e saída com codificação e tradução de fim de linha, opções genéricas,
 * handlers de evento e de fechamento, registro por intérprete, canais padrão e as consultas do Tcl_ChannelType.
 * Código original do mOS (MIT).
 */
#include "tcl_onda12_es_int.h"

Tcl_Channel mos_tcl12e_cria_std(int tipo);               /* tcl_onda12_es_drv.c */
void mos_tcl12e_limpa_scripts(Tcl_Interp *interp, Tcl_Channel c);   /* tcl_onda12_es_cmds.c */
void mos_tcl12e_para_copia(Tcl_Channel c);

typedef struct EsInterp { Tcl_HashTable canais; Tcl_Obj *msg; Tcl_Interp *interp; } EsInterp;

static pthread_mutex_t g_mcan = PTHREAD_MUTEX_INITIALIZER;
static Estado *g_estados;
static Tcl_Channel g_std[3];
static int g_stdIni[3];
static int g_saida_reg;

#define TOPO(s) ((Tcl_Channel)(s)->topo)

Estado *mos_tcl12e_estado(Tcl_Channel c) { return c ? ((Camada *)c)->st : 0; }

/* ---------------------------------------------------------------- consultas do Tcl_ChannelType */
const char *Tcl_ChannelName(const Tcl_ChannelType *t) { return t->typeName; }
Tcl_ChannelTypeVersion Tcl_ChannelVersion(const Tcl_ChannelType *t) {
    Tcl_ChannelTypeVersion v = t->version;
    if (v == TCL_CHANNEL_VERSION_2 || v == TCL_CHANNEL_VERSION_3 || v == TCL_CHANNEL_VERSION_4 || v == TCL_CHANNEL_VERSION_5) return v;
    return TCL_CHANNEL_VERSION_1;                      /* na versão 1 o campo guarda o blockModeProc */
}
static int versao(const Tcl_ChannelType *t) { return (int)(intptr_t)Tcl_ChannelVersion(t); }
Tcl_DriverBlockModeProc *Tcl_ChannelBlockModeProc(const Tcl_ChannelType *t) {
    if (versao(t) == 1) return (Tcl_DriverBlockModeProc *)(void *)t->version;
    return t->blockModeProc;
}
Tcl_DriverCloseProc *Tcl_ChannelCloseProc(const Tcl_ChannelType *t) { return t->closeProc; }
Tcl_DriverClose2Proc *Tcl_ChannelClose2Proc(const Tcl_ChannelType *t) { return t->close2Proc; }
Tcl_DriverInputProc *Tcl_ChannelInputProc(const Tcl_ChannelType *t) { return t->inputProc; }
Tcl_DriverOutputProc *Tcl_ChannelOutputProc(const Tcl_ChannelType *t) { return t->outputProc; }
Tcl_DriverSeekProc *Tcl_ChannelSeekProc(const Tcl_ChannelType *t) { return t->seekProc; }
Tcl_DriverSetOptionProc *Tcl_ChannelSetOptionProc(const Tcl_ChannelType *t) { return t->setOptionProc; }
Tcl_DriverGetOptionProc *Tcl_ChannelGetOptionProc(const Tcl_ChannelType *t) { return t->getOptionProc; }
Tcl_DriverWatchProc *Tcl_ChannelWatchProc(const Tcl_ChannelType *t) { return t->watchProc; }
Tcl_DriverGetHandleProc *Tcl_ChannelGetHandleProc(const Tcl_ChannelType *t) { return t->getHandleProc; }
Tcl_DriverFlushProc *Tcl_ChannelFlushProc(const Tcl_ChannelType *t) { return versao(t) >= 2 ? t->flushProc : 0; }
Tcl_DriverHandlerProc *Tcl_ChannelHandlerProc(const Tcl_ChannelType *t) { return versao(t) >= 2 ? t->handlerProc : 0; }
Tcl_DriverWideSeekProc *Tcl_ChannelWideSeekProc(const Tcl_ChannelType *t) { return versao(t) >= 3 ? t->wideSeekProc : 0; }
Tcl_DriverThreadActionProc *Tcl_ChannelThreadActionProc(const Tcl_ChannelType *t) { return versao(t) >= 4 ? t->threadActionProc : 0; }
Tcl_DriverTruncateProc *Tcl_ChannelTruncateProc(const Tcl_ChannelType *t) { return versao(t) >= 5 ? t->truncateProc : 0; }

/* ---------------------------------------------------------------- chamadas ao driver */
static int drv_le(Camada *c, char *buf, int n, int *err) {
    *err = 0;
    if (c->nvolta > 0) {                              /* o que foi devolvido a esta camada sai primeiro */
        int k = n < c->nvolta ? n : c->nvolta;
        memcpy(buf, c->volta, (size_t)k);
        memmove(c->volta, c->volta + k, (size_t)(c->nvolta - k));
        c->nvolta -= k;
        return k;
    }
    if (!c->tipo->inputProc) { *err = EINVAL; return -1; }
    return c->tipo->inputProc(c->dados, buf, n, err);
}
static int drv_escreve(Camada *c, const char *buf, int n, int *err) {
    *err = 0;
    if (!c->tipo->outputProc) { *err = EINVAL; return -1; }
    return c->tipo->outputProc(c->dados, buf, n, err);
}
static Tcl_WideInt drv_busca(Camada *c, Tcl_WideInt off, int modo, int *err) {
    *err = 0;
    Tcl_DriverWideSeekProc *w = Tcl_ChannelWideSeekProc(c->tipo);
    if (w) return w(c->dados, off, modo, err);
    if (!c->tipo->seekProc) { *err = EINVAL; return -1; }
    if (off > 0x7fffffffL || off < -0x7fffffffL - 1) { *err = EOVERFLOW; return -1; }
    return c->tipo->seekProc(c->dados, (long)off, modo, err);
}
static int drv_fecha(Camada *c, Tcl_Interp *interp) {
    if (c->tipo->closeProc == TCL_CLOSE2PROC) return c->tipo->close2Proc ? c->tipo->close2Proc(c->dados, interp, 0) : 0;
    return c->tipo->closeProc ? c->tipo->closeProc(c->dados, interp) : 0;
}
static int tem_busca(Camada *c) { return Tcl_ChannelWideSeekProc(c->tipo) || c->tipo->seekProc; }

/* ---------------------------------------------------------------- buffers */
static void cresce(char **p, int *cap, int precisa) {
    if (precisa <= *cap) return;
    int n = *cap ? *cap : 256;
    while (n < precisa) n *= 2;
    char *q = realloc(*p, (size_t)n);
    if (!q) Tcl_Panic("canal: sem memória");
    *p = q; *cap = n;
}
static int cru_n(Estado *s) { return s->cruFim - s->cruIni; }
static void cru_poe_frente(Estado *s, const char *b, int n) {
    if (n <= 0) return;
    if (s->cruIni >= n) { s->cruIni -= n; memcpy(s->cru + s->cruIni, b, (size_t)n); return; }
    int k = cru_n(s);
    cresce(&s->cru, &s->cruCap, k + n);
    memmove(s->cru + n, s->cru + s->cruIni, (size_t)k);
    memcpy(s->cru, b, (size_t)n);
    s->cruIni = 0; s->cruFim = k + n;
}
static void cru_poe_fim(Estado *s, const char *b, int n) {
    if (n <= 0) return;
    if (s->cruIni > 0 && s->cruFim + n > s->cruCap) {
        memmove(s->cru, s->cru + s->cruIni, (size_t)cru_n(s));
        s->cruFim -= s->cruIni; s->cruIni = 0;
    }
    cresce(&s->cru, &s->cruCap, s->cruFim + n);
    memcpy(s->cru + s->cruFim, b, (size_t)n);
    s->cruFim += n;
}

/* tradução de fim de linha na entrada; dst tem espaço para n + 1 bytes */
static int traduz_ent(int tr, const char *src, int n, int fim, char *dst, int *crV, int *crP) {
    int o = 0, i = 0;
    if (*crP) {
        if (n > 0) { if (src[0] == '\n') { dst[o++] = '\n'; i = 1; } else dst[o++] = '\r'; *crP = 0; }
        else if (fim) { dst[o++] = '\r'; *crP = 0; }
    }
    for (; i < n; i++) {
        char c = src[i];
        switch (tr) {
        case TR_LF: dst[o++] = c; break;
        case TR_CR: dst[o++] = c == '\r' ? '\n' : c; break;
        case TR_CRLF:
            if (c != '\r') { dst[o++] = c; break; }
            if (i + 1 < n) { if (src[i + 1] == '\n') { dst[o++] = '\n'; i++; } else dst[o++] = '\r'; }
            else if (fim) dst[o++] = '\r';
            else *crP = 1;
            break;
        default:                                      /* auto */
            if (*crV && c == '\n') { *crV = 0; break; }
            *crV = 0;
            if (c == '\r') { dst[o++] = '\n'; *crV = 1; }
            else dst[o++] = c;
        }
    }
    return o;
}

/* converte até um caractere (ou um byte no modo binário); devolve bytes crus lidos, 0 se incompleto */
static int conv1(Estado *s, const char *src, int n, int fim, Tcl_EncodingState *est, int ini, char *dst, int *w) {
    *w = 0;
    if (n <= 0) return 0;
    if (s->binario) { *w = Tcl_UniCharToUtf((unsigned char)src[0], dst); return 1; }
    for (int dl = 1; dl <= 6; dl++) {
        Tcl_EncodingState e = *est;
        int l = 0, ww = 0, ch = 0;
        int fl = (ini ? TCL_ENCODING_START : 0) | (fim ? TCL_ENCODING_END : 0);
        Tcl_ExternalToUtf(0, s->enc, src, n, fl, &e, dst, dl + 1, &l, &ww, &ch);
        if (l > 0 || ww > 0) {
            *est = e; *w = ww;
            return l;
        }
    }
    return 0;
}

/* refaz a conversão de orig para achar quantos bytes crus deram os primeiros 'alvo' bytes de dec */
static int refaz(Estado *s, int alvo, Tcl_EncodingState *estOut, int *crV, int *crP, int *iniOut) {
    Tcl_EncodingState est = s->origEst;
    int v = s->origCr, p = s->origPend, ini = s->origIni, i = 0, out = 0;
    while (out < alvo && i < s->origLen) {
        char tmp[16], tr[24];
        int w;
        int l = conv1(s, s->orig + i, s->origLen - i, 0, &est, ini, tmp, &w);
        if (l <= 0) l = conv1(s, s->orig + i, s->origLen - i, 1, &est, ini, tmp, &w);
        if (l <= 0) { i = s->origLen; break; }
        ini = 0; i += l;
        out += traduz_ent(s->trEnt, tmp, w, 0, tr, &v, &p);
    }
    while (out >= alvo && i < s->origLen) {           /* o \n depois do \r no modo auto já foi consumido */
        Tcl_EncodingState e2 = est;
        int v2 = v, p2 = p, w;
        char tmp[16], tr[24];
        int l = conv1(s, s->orig + i, s->origLen - i, 0, &e2, ini, tmp, &w);
        if (l <= 0 || traduz_ent(s->trEnt, tmp, w, 0, tr, &v2, &p2) != 0 || p2) break;
        est = e2; v = v2; p = p2; ini = 0; i += l;
    }
    if (estOut) *estOut = est;
    if (crV) *crV = v;
    if (crP) *crP = p;
    if (iniOut) *iniOut = ini;
    return i;
}

/* devolve ao buffer cru a parte ainda não lida do texto convertido */
static void devolve_dec(Estado *s) {
    if (s->decPos < s->decLen) {
        Tcl_EncodingState e; int v, p, ini;
        int k = refaz(s, s->decPos, &e, &v, &p, &ini);
        cru_poe_frente(s, s->orig + k, s->origLen - k);
        s->estEnt = e; s->crVisto = v; s->crPend = p; s->iniEnt = ini;
    }
    s->decLen = s->decPos = 0;
    s->origLen = 0;
}
static int dec_pendente(Estado *s) { return s->decLen - s->decPos; }
static int entrada_bytes(Estado *s) {
    int n = cru_n(s);
    if (s->decPos < s->decLen) n += s->origLen - refaz(s, s->decPos, 0, 0, 0, 0);
    return n;
}
static void descarta_entrada(Estado *s) {
    s->cruIni = s->cruFim = 0;
    s->decLen = s->decPos = 0; s->origLen = 0;
    s->crVisto = s->crPend = 0;
    s->estEnt = 0; s->iniEnt = 1;
    s->eof = s->eofChar = s->bloqueado = s->precisaMais = s->fimCru = 0;
}

/* converte mais bytes crus para dec; devolve 1 se andou */
static int converte_mais(Estado *s, int fim) {
    int n = cru_n(s);
    int lim = n;
    if (s->eofEnt && !s->eofChar) {
        const char *q = memchr(s->cru + s->cruIni, s->eofEnt, (size_t)n);
        if (q) { lim = (int)(q - (s->cru + s->cruIni)); s->eofChar = 1; }
    } else if (s->eofChar && s->eofEnt) {
        const char *q = memchr(s->cru + s->cruIni, s->eofEnt, (size_t)n);
        lim = q ? (int)(q - (s->cru + s->cruIni)) : n;
    }
    int fimEf = fim || s->eofChar;
    if (lim == 0 && !(fimEf && s->crPend)) return 0;
    if (s->decPos >= s->decLen) {                     /* texto anterior todo lido: recomeça o par dec/orig */
        s->decLen = s->decPos = 0; s->origLen = 0;
        s->origEst = s->estEnt; s->origCr = s->crVisto; s->origPend = s->crPend; s->origIni = s->iniEnt;
    }
    const char *src = s->cru + s->cruIni;
    int cap = lim * 3 + 16, lidos = 0, w = 0;
    char *tmp = malloc((size_t)cap + 1);
    if (!tmp) Tcl_Panic("canal: sem memória");
    if (s->binario) {
        for (int i = 0; i < lim; i++) w += Tcl_UniCharToUtf((unsigned char)src[i], tmp + w);
        lidos = lim;
    } else {
        for (;;) {
            int l = 0, ww = 0, ch = 0;
            int fl = (s->iniEnt ? TCL_ENCODING_START : 0) | (fimEf ? TCL_ENCODING_END : 0);
            int r = Tcl_ExternalToUtf(0, s->enc, src + lidos, lim - lidos, fl, &s->estEnt, tmp + w, cap - w + 1, &l, &ww, &ch);
            if (l > 0 || ww > 0) s->iniEnt = 0;
            lidos += l; w += ww;
            if (r == TCL_CONVERT_NOSPACE) {
                cap *= 2;
                char *t2 = realloc(tmp, (size_t)cap + 1);
                if (!t2) Tcl_Panic("canal: sem memória");
                tmp = t2;
                continue;
            }
            if (r != TCL_OK && l == 0 && lidos < lim && fimEf) {   /* lixo que nem com END converte: passa como Latin-1 */
                w += Tcl_UniCharToUtf((unsigned char)src[lidos], tmp + w);
                lidos++;
                continue;
            }
            break;
        }
    }
    if (lidos == 0 && w == 0 && !(fimEf && s->crPend)) { free(tmp); return 0; }
    cresce(&s->dec, &s->decCap, s->decLen + w + 2);
    s->decLen += traduz_ent(s->trEnt, tmp, w, fimEf && lidos == lim, s->dec + s->decLen, &s->crVisto, &s->crPend);
    free(tmp);
    cresce(&s->orig, &s->origCap, s->origLen + lidos);
    memcpy(s->orig + s->origLen, src, (size_t)lidos);
    s->origLen += lidos;
    s->cruIni += lidos;
    return 1;
}

/* lê do driver do topo para o buffer cru: >0 bytes, 0 fim, -1 erro (bloqueado com EAGAIN) */
static int enche(Estado *s) {
    if (s->cruIni > 0 && s->cruIni == s->cruFim) s->cruIni = s->cruFim = 0;
    if (s->cruIni > 0 && s->cruFim + s->bufsize > s->cruCap) {
        memmove(s->cru, s->cru + s->cruIni, (size_t)cru_n(s));
        s->cruFim -= s->cruIni; s->cruIni = 0;
    }
    cresce(&s->cru, &s->cruCap, s->cruFim + s->bufsize);
    int err;
    int n = drv_le(s->topo, s->cru + s->cruFim, s->bufsize, &err);
    if (n > 0) { s->cruFim += n; s->precisaMais = 0; return n; }
    if (n == 0) { s->fimCru = 1; return 0; }
    if (err == EAGAIN) s->bloqueado = 1;
    MOS_E = err;
    return -1;
}

static int checa(Estado *s, int dir) {
    if (s->erroAdiado) { MOS_E = s->erroAdiado; s->erroAdiado = 0; return -1; }
    if (s->fechado || !(s->mask & dir)) { MOS_E = EACCES; return -1; }
    if (s->copiando) { MOS_E = EBUSY; return -1; }
    return 0;
}
static void inicio_leitura(Estado *s) {
    s->bloqueado = 0;
    s->precisaMais = 0;
    if (!s->eofChar) { s->eof = 0; s->fimCru = 0; }
}

/* ---------------------------------------------------------------- leitura */
int Tcl_GetsObj(Tcl_Channel chan, Tcl_Obj *obj) {
    Estado *s = mos_tcl12e_estado(chan);
    if (checa(s, TCL_READABLE)) return -1;
    inicio_leitura(s);
    for (;;) {
        char *ini = s->dec + s->decPos;
        char *nl = dec_pendente(s) ? memchr(ini, '\n', (size_t)dec_pendente(s)) : 0;
        if (nl) {
            int k = (int)(nl - ini);
            Tcl_AppendToObj(obj, ini, k);
            s->decPos += k + 1;
            return Tcl_NumUtfChars(ini, k);
        }
        if (s->eofChar || s->fimCru) {
            if (cru_n(s) > 0 && converte_mais(s, 1)) continue;
            if (s->crPend && converte_mais(s, 1)) continue;
            s->eof = 1;
            if (dec_pendente(s)) {
                int k = dec_pendente(s);
                Tcl_AppendToObj(obj, ini, k);
                s->decPos += k;
                return Tcl_NumUtfChars(ini, k);
            }
            return -1;
        }
        if (cru_n(s) > 0 && converte_mais(s, 0)) {
            if (dec_pendente(s) && memchr(s->dec + s->decPos, '\n', (size_t)dec_pendente(s))) continue;
        }
        int r = enche(s);
        if (r >= 0) continue;
        if (s->bloqueado) s->precisaMais = 1;
        return -1;
    }
}

int Tcl_Gets(Tcl_Channel chan, Tcl_DString *ds) {
    Tcl_Obj *o = Tcl_NewObj();
    Tcl_IncrRefCount(o);
    int n = Tcl_GetsObj(chan, o);
    if (n > 0) { int len; const char *t = Tcl_GetStringFromObj(o, &len); Tcl_DStringAppend(ds, t, len); }
    Tcl_DecrRefCount(o);
    return n;
}

/* lê bytes sem codificação (binário), com tradução e caractere de fim */
static int le_bytes(Estado *s, char *buf, int n, int tudoBloq) {
    devolve_dec(s);
    inicio_leitura(s);
    int o = 0;
    while (o < n) {
        int k = cru_n(s);
        if (s->eofEnt) {
            const char *q = memchr(s->cru + s->cruIni, s->eofEnt, (size_t)k);
            if (q) { k = (int)(q - (s->cru + s->cruIni)); s->eofChar = 1; }
        }
        if (k > 0) {
            if (s->trEnt == TR_LF) {
                int m = n - o < k ? n - o : k;
                memcpy(buf + o, s->cru + s->cruIni, (size_t)m);
                s->cruIni += m; o += m;
            } else {
                while (k > 0 && o < n) {              /* um byte por vez: a tradução pode encolher */
                    char t[4];
                    int last = (k == 1);
                    int w = traduz_ent(s->trEnt, s->cru + s->cruIni, 1, last && (s->eofChar || s->fimCru), t, &s->crVisto, &s->crPend);
                    if (w > n - o) break;
                    memcpy(buf + o, t, (size_t)w);
                    o += w; s->cruIni++; k--;
                }
            }
            continue;
        }
        if (s->eofChar || s->fimCru) {
            if (s->crPend && o < n) { buf[o++] = '\r'; s->crPend = 0; }
            s->eof = 1;
            break;
        }
        if (o > 0 && !tudoBloq) break;
        int r = enche(s);
        if (r >= 0) continue;
        if (s->bloqueado) break;
        return o > 0 ? o : -1;
    }
    return o;
}
int mos_tcl12e_le_bytes(Tcl_Channel c, char *buf, int n) {
    Estado *s = mos_tcl12e_estado(c);
    if (checa(s, TCL_READABLE)) return -1;
    return le_bytes(s, buf, n, 1);
}

int Tcl_Read(Tcl_Channel chan, char *buf, int n) {
    Estado *s = mos_tcl12e_estado(chan);
    if (checa(s, TCL_READABLE)) return -1;
    if (n <= 0) return 0;
    return le_bytes(s, buf, n, 1);
}

int Tcl_ReadRaw(Tcl_Channel chan, char *buf, int n) {
    Camada *c = (Camada *)chan;
    Estado *s = c->st;
    if (s->fechado || !(s->mask & TCL_READABLE)) { MOS_E = EACCES; return -1; }
    if (n <= 0) return 0;
    int o = 0;
    if (c == s->topo) {
        devolve_dec(s);
        int k = cru_n(s) < n ? cru_n(s) : n;
        memcpy(buf, s->cru + s->cruIni, (size_t)k);
        s->cruIni += k; o = k;
        if (o == n) return o;
    }
    int err;
    int r = drv_le(c, buf + o, n - o, &err);
    if (r > 0) return o + r;
    if (r == 0) { if (c == s->topo && !o) s->eof = 1; return o; }
    if (err == EAGAIN && c == s->topo) s->bloqueado = 1;
    if (o) return o;
    MOS_E = err;
    return -1;
}

int Tcl_ReadChars(Tcl_Channel chan, Tcl_Obj *obj, int quantos, int junta) {
    Estado *s = mos_tcl12e_estado(chan);
    if (checa(s, TCL_READABLE)) return -1;
    if (s->binario && s->trEnt == TR_LF) {            /* caminho binário: o objeto vira bytearray */
        int base = 0;
        if (junta) Tcl_GetByteArrayFromObj(obj, &base);
        else Tcl_SetByteArrayObj(obj, 0, 0);
        int total = 0;
        for (;;) {
            int pede = quantos < 0 ? (s->bufsize > 4096 ? s->bufsize : 4096) : quantos - total;
            if (pede <= 0) break;
            unsigned char *b = Tcl_SetByteArrayLength(obj, base + total + pede);
            int r = le_bytes(s, (char *)b + base + total, pede, 0);
            if (r < 0) { Tcl_SetByteArrayLength(obj, base + total); return total ? total : -1; }
            total += r;
            Tcl_SetByteArrayLength(obj, base + total);
            if (r == 0 || s->eof || s->bloqueado) break;
        }
        return total;
    }
    if (!junta) Tcl_SetStringObj(obj, "", 0);
    if (quantos == 0) return 0;
    inicio_leitura(s);
    int total = 0;
    Tcl_DString acc;
    Tcl_DStringInit(&acc);
    for (;;) {
        int pend = dec_pendente(s);
        if (pend) {
            const char *p = s->dec + s->decPos;
            int bytes = pend;
            if (quantos >= 0) {
                int falta = quantos - total, k = 0;
                const char *q = p, *fim = p + pend;
                while (q < fim && k < falta) { Tcl_UniChar ch; q += Tcl_UtfCharComplete(q, (int)(fim - q)) ? Tcl_UtfToUniChar(q, &ch) : 1; k++; }
                bytes = (int)(q - p);
                total += k;
            } else total += Tcl_NumUtfChars(p, pend);
            Tcl_DStringAppend(&acc, p, bytes);
            s->decPos += bytes;
        }
        if (quantos >= 0 && total >= quantos) break;
        if (s->eofChar || s->fimCru) {
            if (cru_n(s) > 0 && converte_mais(s, 1)) continue;
            if (s->crPend && converte_mais(s, 1)) continue;
            s->eof = 1;
            break;
        }
        if (cru_n(s) > 0 && converte_mais(s, 0)) continue;
        int r = enche(s);
        if (r >= 0) continue;
        if (s->bloqueado) break;
        if (total == 0) { Tcl_DStringFree(&acc); return -1; }
        break;
    }
    if (s->binario) {                                 /* binário com tradução: devolve bytes */
        Tcl_Obj *t = Tcl_NewStringObj(Tcl_DStringValue(&acc), Tcl_DStringLength(&acc));
        int nb; unsigned char *b = Tcl_GetByteArrayFromObj(t, &nb);
        if (junta) {
            int base; Tcl_GetByteArrayFromObj(obj, &base);
            unsigned char *d = Tcl_SetByteArrayLength(obj, base + nb);
            memcpy(d + base, b, (size_t)nb);
        } else Tcl_SetByteArrayObj(obj, b, nb);
        Tcl_DecrRefCount(t);
    } else Tcl_AppendToObj(obj, Tcl_DStringValue(&acc), Tcl_DStringLength(&acc));
    Tcl_DStringFree(&acc);
    return total;
}

int Tcl_Ungets(Tcl_Channel chan, const char *str, int len, int cabeca) {
    Estado *s = mos_tcl12e_estado(chan);
    if (checa(s, TCL_READABLE)) return -1;
    if (len < 0) len = (int)strlen(str);
    if (s->eofChar) return len;                       /* depois do caractere de fim nada mais é lido */
    s->bloqueado = 0; s->eof = 0;
    if (cabeca) { devolve_dec(s); cru_poe_frente(s, str, len); }
    else cru_poe_fim(s, str, len);
    s->fimCru = 0;
    return len;
}

int Tcl_Eof(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->eof; }
int Tcl_InputBlocked(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->bloqueado; }
int Tcl_InputBuffered(Tcl_Channel chan) { return entrada_bytes(mos_tcl12e_estado(chan)); }
int Tcl_OutputBuffered(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->saiLen; }
int Tcl_ChannelBuffered(Tcl_Channel chan) { return ((Camada *)chan)->nvolta; }

/* ---------------------------------------------------------------- escrita */
static void atualiza_interesse(Estado *s);

static int descarrega(Estado *s) {
    int feito = 0;
    while (feito < s->saiLen) {
        int err;
        int n = drv_escreve(s->topo, s->sai + feito, s->saiLen - feito, &err);
        if (n > 0) { feito += n; continue; }
        if (n < 0 && err == EINTR) continue;
        if ((n < 0 && err == EAGAIN) || n == 0) {
            if (!s->bloqueante) {
                memmove(s->sai, s->sai + feito, (size_t)(s->saiLen - feito));
                s->saiLen -= feito;
                if (!s->bgFlush) { s->bgFlush = 1; atualiza_interesse(s); }
                return 0;
            }
            if (n == 0) err = EIO;
        }
        s->saiLen = 0;                                /* como o Tcl: a saída com erro é descartada */
        if (s->bgFlush) { s->bgFlush = 0; atualiza_interesse(s); }
        MOS_E = err;
        return -1;
    }
    s->saiLen = 0;
    if (s->bgFlush) { s->bgFlush = 0; atualiza_interesse(s); }
    return 0;
}

static void sai_poe(Estado *s, const char *b, int n) {
    cresce(&s->sai, &s->saiCap, s->saiLen + n);
    memcpy(s->sai + s->saiLen, b, (size_t)n);
    s->saiLen += n;
}

/* escreve com tradução; cod: 1 converte do UTF pela codificação, 0 manda os bytes como estão */
static int escreve(Estado *s, const char *src, int n, int cod) {
    if (checa(s, TCL_WRITABLE)) return -1;
    if (n < 0) n = (int)strlen(src);
    int temNl = memchr(src, '\n', (size_t)n) != 0;
    Tcl_DString t;
    Tcl_DStringInit(&t);
    if (s->trSai == TR_LF || !temNl) Tcl_DStringAppend(&t, src, n);
    else {
        int a = 0;
        for (int i = 0; i < n; i++) {
            if (src[i] != '\n') continue;
            Tcl_DStringAppend(&t, src + a, i - a);
            Tcl_DStringAppend(&t, s->trSai == TR_CR ? "\r" : "\r\n", -1);
            a = i + 1;
        }
        Tcl_DStringAppend(&t, src + a, n - a);
    }
    const char *u = Tcl_DStringValue(&t);
    int un = Tcl_DStringLength(&t);
    if (!cod) sai_poe(s, u, un);
    else if (s->binario) {                            /* binário: o byte baixo de cada caractere */
        cresce(&s->sai, &s->saiCap, s->saiLen + un);
        const char *q = u, *fim = u + un;
        while (q < fim) {
            Tcl_UniChar ch;
            q += Tcl_UtfCharComplete(q, (int)(fim - q)) ? Tcl_UtfToUniChar(q, &ch) : (ch = (unsigned char)*q, 1);
            s->sai[s->saiLen++] = (char)(ch & 0xFF);
        }
    } else {
        int feito = 0;
        while (feito < un) {
            int cap = (un - feito) * 2 + 16;
            cresce(&s->sai, &s->saiCap, s->saiLen + cap + 2);
            int l = 0, w = 0, ch = 0;
            int fl = (s->iniSai ? TCL_ENCODING_START : 0) | TCL_ENCODING_END;
            int r = Tcl_UtfToExternal(0, s->enc, u + feito, un - feito, fl, &s->estSai, s->sai + s->saiLen, cap + 2, &l, &w, &ch);
            s->iniSai = 0;
            s->saiLen += w; feito += l;
            if (r != TCL_CONVERT_NOSPACE && l == 0) break;
        }
    }
    Tcl_DStringFree(&t);
    int r = 0;
    if (s->buffering == BUF_NONE || (s->buffering == BUF_LINE && temNl) || s->saiLen >= s->bufsize) r = descarrega(s);
    return r < 0 ? -1 : n;
}

int Tcl_WriteChars(Tcl_Channel chan, const char *src, int n) { return escreve(mos_tcl12e_estado(chan), src, n, 1); }
int Tcl_Write(Tcl_Channel chan, const char *src, int n) { return escreve(mos_tcl12e_estado(chan), src, n, 0); }
int Tcl_WriteObj(Tcl_Channel chan, Tcl_Obj *obj) {
    Estado *s = mos_tcl12e_estado(chan);
    int n;
    if (s->binario) {
        unsigned char *b = Tcl_GetByteArrayFromObj(obj, &n);
        return escreve(s, (const char *)b, n, 0);
    }
    const char *t = Tcl_GetStringFromObj(obj, &n);
    return escreve(s, t, n, 1);
}
int Tcl_WriteRaw(Tcl_Channel chan, const char *src, int n) {
    Camada *c = (Camada *)chan;
    Estado *s = c->st;
    if (s->fechado || !(s->mask & TCL_WRITABLE)) { MOS_E = EACCES; return -1; }
    if (n < 0) n = (int)strlen(src);
    int err;
    int r = drv_escreve(c, src, n, &err);
    if (r < 0) MOS_E = err;
    return r;
}

int Tcl_Flush(Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    if (checa(s, TCL_WRITABLE)) return TCL_ERROR;
    return descarrega(s) < 0 ? TCL_ERROR : TCL_OK;
}

/* ---------------------------------------------------------------- posição */
static void modo_bloq(Estado *s, int bloq) {
    for (Camada *c = s->topo; c; c = c->abaixo) {
        Tcl_DriverBlockModeProc *b = Tcl_ChannelBlockModeProc(c->tipo);
        if (b) b(c->dados, bloq ? TCL_MODE_BLOCKING : TCL_MODE_NONBLOCKING);
    }
}

Tcl_WideInt Tcl_Seek(Tcl_Channel chan, Tcl_WideInt off, int modo) {
    Estado *s = mos_tcl12e_estado(chan);
    if (s->fechado) { MOS_E = EACCES; return -1; }
    if (s->copiando) { MOS_E = EBUSY; return -1; }
    if (!tem_busca(s->topo)) { MOS_E = EINVAL; return -1; }
    int ent = entrada_bytes(s);
    if (ent && s->saiLen) { MOS_E = EFAULT; return -1; }
    if (modo == SEEK_CUR) off -= ent;
    int erBloq = !s->bloqueante;
    if (erBloq) modo_bloq(s, 1);
    int bq = s->bloqueante;
    s->bloqueante = 1;
    int fr = descarrega(s);
    s->bloqueante = bq;
    if (erBloq) modo_bloq(s, 0);
    if (fr < 0) return -1;
    descarta_entrada(s);
    int err;
    Tcl_WideInt r = drv_busca(s->topo, off, modo, &err);
    if (r < 0) { MOS_E = err; return -1; }
    return r;
}

Tcl_WideInt Tcl_Tell(Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    if (s->fechado) { MOS_E = EACCES; return -1; }
    if (!tem_busca(s->topo)) { MOS_E = EINVAL; return -1; }
    int ent = entrada_bytes(s);
    if (ent && s->saiLen) { MOS_E = EFAULT; return -1; }
    int err;
    Tcl_WideInt p = drv_busca(s->topo, 0, SEEK_CUR, &err);
    if (p < 0) { MOS_E = err; return -1; }
    return p - ent + s->saiLen;
}

int Tcl_SeekOld(Tcl_Channel chan, int off, int modo) { return (int)Tcl_Seek(chan, (Tcl_WideInt)off, modo); }
int Tcl_TellOld(Tcl_Channel chan) { return (int)Tcl_Tell(chan); }

int Tcl_TruncateChannel(Tcl_Channel chan, Tcl_WideInt len) {
    Estado *s = mos_tcl12e_estado(chan);
    Tcl_DriverTruncateProc *tp = Tcl_ChannelTruncateProc(s->topo->tipo);
    if (!tp) { MOS_E = EINVAL; return TCL_ERROR; }
    if (!(s->mask & TCL_WRITABLE)) { MOS_E = EINVAL; return TCL_ERROR; }
    if (descarrega(s) < 0) return TCL_ERROR;
    descarta_entrada(s);
    int r = tp(s->topo->dados, len);
    if (r != 0) { MOS_E = r; return TCL_ERROR; }
    return TCL_OK;
}

/* ---------------------------------------------------------------- opções */
void mos_tcl12e_ds_elem(Tcl_DString *ds, const char *v) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(v, -1));
    int n = Tcl_DStringLength(ds);
    if (n > 0 && Tcl_DStringValue(ds)[n - 1] != '{') Tcl_DStringAppend(ds, " ", 1);
    Tcl_DStringAppend(ds, Tcl_GetString(l), -1);
    Tcl_DecrRefCount(l);
}

int Tcl_BadChannelOption(Tcl_Interp *interp, const char *opt, const char *lista) {
    if (interp) {
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        Tcl_DStringAppend(&ds, "blocking buffering buffersize encoding eofchar translation", -1);
        if (lista && *lista) { Tcl_DStringAppend(&ds, " ", 1); Tcl_DStringAppend(&ds, lista, -1); }
        int n; const char **v;
        if (Tcl_SplitList(0, Tcl_DStringValue(&ds), &n, &v) == TCL_OK) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "bad option \"", opt, "\": should be one of ", (char *)0);
            for (int i = 0; i < n - 1; i++) Tcl_AppendResult(interp, "-", v[i], ", ", (char *)0);
            Tcl_AppendResult(interp, "or -", v[n - 1], (char *)0);
            Tcl_Free((char *)v);
        }
        Tcl_DStringFree(&ds);
    }
    MOS_E = EINVAL;
    return TCL_ERROR;
}

static int tem_opt(const char *nome, int len, int min, const char *opt) {
    return len >= min && !strncmp(nome, opt, (size_t)len);
}
static const char *nome_tr(int t) { return t == TR_AUTO ? "auto" : t == TR_CR ? "cr" : t == TR_CRLF ? "crlf" : "lf"; }

int Tcl_GetChannelOption(Tcl_Interp *interp, Tcl_Channel chan, const char *opt, Tcl_DString *ds) {
    Estado *s = mos_tcl12e_estado(chan);
    Camada *c = s->topo;
    int len = opt ? (int)strlen(opt) : 0;
    int rw = (s->mask & (TCL_READABLE | TCL_WRITABLE)) == (TCL_READABLE | TCL_WRITABLE);
    char b[32];
    if (len == 0 || tem_opt(opt, len, 2, "-blocking")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-blocking");
        mos_tcl12e_ds_elem(ds, s->bloqueante ? "1" : "0");
        if (len) return TCL_OK;
    }
    if (len == 0 || tem_opt(opt, len, 7, "-buffering")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-buffering");
        mos_tcl12e_ds_elem(ds, s->buffering == BUF_LINE ? "line" : s->buffering == BUF_NONE ? "none" : "full");
        if (len) return TCL_OK;
    }
    if (len == 0 || tem_opt(opt, len, 7, "-buffersize")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-buffersize");
        snprintf(b, sizeof b, "%d", s->bufsize);
        mos_tcl12e_ds_elem(ds, b);
        if (len) return TCL_OK;
    }
    if (len == 0 || tem_opt(opt, len, 2, "-encoding")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-encoding");
        mos_tcl12e_ds_elem(ds, s->binario ? "binary" : Tcl_GetEncodingName(s->enc));
        if (len) return TCL_OK;
    }
    if (len == 0 || tem_opt(opt, len, 2, "-eofchar")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-eofchar");
        if (rw && !len) Tcl_DStringStartSublist(ds);
        if (s->mask & TCL_READABLE) { b[0] = (char)s->eofEnt; b[1] = 0; mos_tcl12e_ds_elem(ds, b); }
        if (s->mask & TCL_WRITABLE) { b[0] = (char)s->eofSai; b[1] = 0; mos_tcl12e_ds_elem(ds, b); }
        if (!(s->mask & (TCL_READABLE | TCL_WRITABLE))) mos_tcl12e_ds_elem(ds, "");
        if (rw && !len) Tcl_DStringEndSublist(ds);
        if (len) return TCL_OK;
    }
    if (len == 0 || tem_opt(opt, len, 1, "-translation")) {
        if (!len) mos_tcl12e_ds_elem(ds, "-translation");
        if (rw && !len) Tcl_DStringStartSublist(ds);
        if (s->mask & TCL_READABLE) mos_tcl12e_ds_elem(ds, nome_tr(s->trEnt));
        if (s->mask & TCL_WRITABLE) mos_tcl12e_ds_elem(ds, nome_tr(s->trSai));
        if (!(s->mask & (TCL_READABLE | TCL_WRITABLE))) mos_tcl12e_ds_elem(ds, "auto");
        if (rw && !len) Tcl_DStringEndSublist(ds);
        if (len) return TCL_OK;
    }
    if (c->tipo->getOptionProc) {
        if (len == 0) {                               /* o driver acrescenta as dele separadas por espaço */
            Tcl_DString d2;
            Tcl_DStringInit(&d2);
            int r = c->tipo->getOptionProc(c->dados, interp, 0, &d2);
            if (Tcl_DStringLength(&d2)) { Tcl_DStringAppend(ds, " ", 1); Tcl_DStringAppend(ds, Tcl_DStringValue(&d2), Tcl_DStringLength(&d2)); }
            Tcl_DStringFree(&d2);
            return r;
        }
        return c->tipo->getOptionProc(c->dados, interp, opt, ds);
    }
    if (len == 0) return TCL_OK;
    return Tcl_BadChannelOption(interp, opt, 0);
}

static int erro_valor(Tcl_Interp *interp, const char *msg) {
    if (interp) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, msg, (char *)0); }
    return TCL_ERROR;
}

int Tcl_SetChannelOption(Tcl_Interp *interp, Tcl_Channel chan, const char *opt, const char *val) {
    Estado *s = mos_tcl12e_estado(chan);
    Camada *c = s->topo;
    int len = (int)strlen(opt);
    if (tem_opt(opt, len, 2, "-blocking")) {
        int b;
        if (Tcl_GetBoolean(interp, val, &b) != TCL_OK) {
            if (interp && !*Tcl_GetStringResult(interp)) Tcl_AppendResult(interp, "expected boolean value but got \"", val, "\"", (char *)0);
            return TCL_ERROR;
        }
        if (!b && s->bloqueante) { modo_bloq(s, 0); s->bloqueante = 0; }
        else if (b && !s->bloqueante) { modo_bloq(s, 1); s->bloqueante = 1; }
        return TCL_OK;
    }
    if (tem_opt(opt, len, 7, "-buffering")) {
        if (!strcmp(val, "full")) s->buffering = BUF_FULL;
        else if (!strcmp(val, "line")) s->buffering = BUF_LINE;
        else if (!strcmp(val, "none")) s->buffering = BUF_NONE;
        else return erro_valor(interp, "bad value for -buffering: must be one of full, line, or none");
        if (s->buffering == BUF_NONE && s->saiLen) descarrega(s);
        return TCL_OK;
    }
    if (tem_opt(opt, len, 7, "-buffersize")) {
        int n;
        if (Tcl_GetInt(interp, val, &n) != TCL_OK) {
            if (interp && !*Tcl_GetStringResult(interp)) Tcl_AppendResult(interp, "expected integer but got \"", val, "\"", (char *)0);
            return TCL_ERROR;
        }
        Tcl_SetChannelBufferSize(chan, n);
        return TCL_OK;
    }
    if (tem_opt(opt, len, 2, "-encoding")) {
        Tcl_Encoding e = 0;
        int bin = !*val || !strcmp(val, "binary");
        if (!bin) {
            e = Tcl_GetEncoding(interp, val);
            if (!e) return TCL_ERROR;
        }
        if (s->mask & TCL_WRITABLE) descarrega(s);
        devolve_dec(s);
        if (s->enc) Tcl_FreeEncoding(s->enc);
        s->enc = e; s->binario = bin;
        s->estEnt = s->estSai = 0; s->iniEnt = s->iniSai = 1;
        s->precisaMais = 0;
        atualiza_interesse(s);
        return TCL_OK;
    }
    if (tem_opt(opt, len, 2, "-eofchar")) {
        int n; const char **v;
        if (Tcl_SplitList(interp, val, &n, &v) != TCL_OK) return TCL_ERROR;
        if (n == 0) s->eofEnt = s->eofSai = 0;
        else if (n == 1 || n == 2) {
            int ent = (unsigned char)v[0][0], sai = (unsigned char)v[n - 1][0];
            if ((ent & 0x80) || (sai & 0x80)) { Tcl_Free((char *)v); return erro_valor(interp, "bad value for -eofchar: must be non-NUL ASCII character"); }
            if (s->mask & TCL_READABLE) s->eofEnt = ent;
            if (s->mask & TCL_WRITABLE) s->eofSai = sai;
        } else { Tcl_Free((char *)v); return erro_valor(interp, "bad value for -eofchar: should be a list of zero, one, or two elements"); }
        Tcl_Free((char *)v);
        devolve_dec(s);
        s->eof = s->eofChar = s->bloqueado = 0;
        return TCL_OK;
    }
    if (tem_opt(opt, len, 1, "-translation")) {
        int n; const char **v;
        if (Tcl_SplitList(interp, val, &n, &v) != TCL_OK) return TCL_ERROR;
        const char *me = 0, *ms = 0;
        if (n == 1) { me = (s->mask & TCL_READABLE) ? v[0] : 0; ms = (s->mask & TCL_WRITABLE) ? v[0] : 0; }
        else if (n == 2) { me = (s->mask & TCL_READABLE) ? v[0] : 0; ms = (s->mask & TCL_WRITABLE) ? v[1] : 0; }
        else { Tcl_Free((char *)v); return erro_valor(interp, "bad value for -translation: must be a one or two element list"); }
        int binEnt = 0, binSai = 0, te = s->trEnt, ts = s->trSai;
        if (me) {
            if (!*me) {}
            else if (!strcmp(me, "auto")) te = TR_AUTO;
            else if (!strcmp(me, "binary")) { te = TR_LF; binEnt = 1; }
            else if (!strcmp(me, "lf") || !strcmp(me, "platform")) te = TR_LF;
            else if (!strcmp(me, "cr")) te = TR_CR;
            else if (!strcmp(me, "crlf")) te = TR_CRLF;
            else { Tcl_Free((char *)v); return erro_valor(interp, "bad value for -translation: must be one of auto, binary, cr, lf, crlf, or platform"); }
        }
        if (ms) {
            if (!*ms) {}
            else if (!strcmp(ms, "auto")) ts = (s->base->tipo->typeName && !strcmp(s->base->tipo->typeName, "tcp")) ? TR_CRLF : TR_LF;
            else if (!strcmp(ms, "binary")) { ts = TR_LF; binSai = 1; }
            else if (!strcmp(ms, "lf") || !strcmp(ms, "platform")) ts = TR_LF;
            else if (!strcmp(ms, "cr")) ts = TR_CR;
            else if (!strcmp(ms, "crlf")) ts = TR_CRLF;
            else { Tcl_Free((char *)v); return erro_valor(interp, "bad value for -translation: must be one of auto, binary, cr, lf, crlf, or platform"); }
        }
        Tcl_Free((char *)v);
        if (ts != s->trSai && s->saiLen) descarrega(s);
        if (te != s->trEnt) { devolve_dec(s); s->trEnt = te; s->crVisto = s->crPend = 0; s->precisaMais = 0; }
        s->trSai = ts;
        if (binEnt || binSai) {
            if (binEnt) s->eofEnt = 0;
            if (binSai) s->eofSai = 0;
            devolve_dec(s);
            if (s->enc) Tcl_FreeEncoding(s->enc);
            s->enc = 0; s->binario = 1;
        }
        atualiza_interesse(s);
        return TCL_OK;
    }
    if (c->tipo->setOptionProc) return c->tipo->setOptionProc(c->dados, interp, opt, val);
    return Tcl_BadChannelOption(interp, opt, 0);
}

int Tcl_GetChannelBufferSize(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->bufsize; }
void Tcl_SetChannelBufferSize(Tcl_Channel chan, int n) {
    if (n < 10 || n > 1024 * 1024) return;            /* fora da faixa: o Tcl ignora */
    mos_tcl12e_estado(chan)->bufsize = n;
}

/* ---------------------------------------------------------------- handlers */
static void timer_canal(ClientData cd);

static int ha_entrada(Estado *s) { return cru_n(s) > 0 || dec_pendente(s) > 0 || s->topo->nvolta > 0; }

static void atualiza_interesse(Estado *s) {
    if (s->fechado) return;
    int m = 0;
    for (Handler *h = s->handlers; h; h = h->prox) m |= h->mask;
    if (s->bgFlush) m |= TCL_WRITABLE;
    m &= s->mask | TCL_EXCEPTION;
    if ((m & TCL_READABLE) && !s->precisaMais && ha_entrada(s)) {
        m &= ~TCL_READABLE;
        if (!s->timer) s->timer = Tcl_CreateTimerHandler(0, timer_canal, s);
    }
    s->interesse = m;
    Camada *c = s->topo;
    if (c->tipo->watchProc) c->tipo->watchProc(c->dados, m);
}

static void timer_canal(ClientData cd) {
    Estado *s = cd;
    s->timer = 0;
    int quer = 0;
    for (Handler *h = s->handlers; h; h = h->prox) quer |= h->mask;
    if ((quer & TCL_READABLE) && !s->precisaMais && ha_entrada(s)) {
        s->timer = Tcl_CreateTimerHandler(0, timer_canal, s);
        Tcl_NotifyChannel(TOPO(s), TCL_READABLE);
    } else atualiza_interesse(s);
}

void Tcl_NotifyChannel(Tcl_Channel chan, int mask) {
    Camada *c = (Camada *)chan;
    Estado *s = c->st;
    while (mask && c->acima) {                        /* sobe pelas transformações */
        Camada *u = c->acima;
        Tcl_DriverHandlerProc *hp = Tcl_ChannelHandlerProc(u->tipo);
        if (hp) mask = hp(u->dados, mask);
        c = u;
    }
    if (!mask) return;
    Tcl_Preserve(s);
    if ((mask & TCL_WRITABLE) && s->bgFlush) {
        if (descarrega(s) < 0) s->erroAdiado = MOS_E;
        mask &= ~TCL_WRITABLE;
    }
    Handler *salvo = s->iterProx;
    for (Handler *h = s->handlers; h && !s->fechado; h = s->iterProx) {
        s->iterProx = h->prox;
        if (h->mask & mask) h->proc(h->cd, h->mask & mask);
    }
    s->iterProx = salvo;
    if (!s->fechado) atualiza_interesse(s);
    Tcl_Release(s);
}

void Tcl_CreateChannelHandler(Tcl_Channel chan, int mask, Tcl_ChannelProc *proc, ClientData cd) {
    Estado *s = mos_tcl12e_estado(chan);
    Handler *h;
    for (h = s->handlers; h; h = h->prox) if (h->proc == proc && h->cd == cd) break;
    if (!h) { h = calloc(1, sizeof *h); h->proc = proc; h->cd = cd; h->prox = s->handlers; s->handlers = h; }
    h->mask = mask;
    atualiza_interesse(s);
}
void Tcl_DeleteChannelHandler(Tcl_Channel chan, Tcl_ChannelProc *proc, ClientData cd) {
    Estado *s = mos_tcl12e_estado(chan);
    for (Handler **pp = &s->handlers; *pp; pp = &(*pp)->prox) {
        Handler *h = *pp;
        if (h->proc != proc || h->cd != cd) continue;
        if (s->iterProx == h) s->iterProx = h->prox;
        *pp = h->prox;
        free(h);
        atualiza_interesse(s);
        return;
    }
}
void Tcl_ClearChannelHandlers(Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    mos_tcl12e_limpa_scripts(0, TOPO(s));
    mos_tcl12e_para_copia(TOPO(s));
    while (s->handlers) { Handler *h = s->handlers; s->handlers = h->prox; free(h); }
    s->iterProx = 0;
    if (s->timer) { Tcl_DeleteTimerHandler(s->timer); s->timer = 0; }
    s->interesse = 0;
    Camada *c = s->topo;
    if (c->tipo->watchProc) c->tipo->watchProc(c->dados, 0);
}

void Tcl_CreateCloseHandler(Tcl_Channel chan, Tcl_CloseProc *proc, ClientData cd) {
    Estado *s = mos_tcl12e_estado(chan);
    Fecha *f = calloc(1, sizeof *f);
    f->proc = proc; f->cd = cd;
    Fecha **pp = &s->fechas;
    while (*pp) pp = &(*pp)->prox;
    *pp = f;
}
void Tcl_DeleteCloseHandler(Tcl_Channel chan, Tcl_CloseProc *proc, ClientData cd) {
    Estado *s = mos_tcl12e_estado(chan);
    for (Fecha **pp = &s->fechas; *pp; pp = &(*pp)->prox)
        if ((*pp)->proc == proc && (*pp)->cd == cd) { Fecha *f = *pp; *pp = f->prox; free(f); return; }
}

/* ---------------------------------------------------------------- criação e pilha */
static void saida_flush(ClientData cd) { (void)cd; mos_tcl12e_flush_todos(); }

void mos_tcl12e_flush_todos(void) {
    pthread_mutex_lock(&g_mcan);
    Estado *l = g_estados;
    pthread_mutex_unlock(&g_mcan);
    for (Estado *s = l; s; s = s->prox) {
        if (s->fechado || !s->saiLen || !(s->mask & TCL_WRITABLE)) continue;
        int b = s->bloqueante;
        if (!b) modo_bloq(s, 1);
        s->bloqueante = 1;
        descarrega(s);
        s->bloqueante = b;
        if (!b) modo_bloq(s, 0);
    }
}

Tcl_Channel Tcl_CreateChannel(Tcl_ChannelType *tipo, const char *nome, ClientData dados, int mask) {
    Estado *s = calloc(1, sizeof *s);
    Camada *c = calloc(1, sizeof *c);
    if (!s || !c) Tcl_Panic("Tcl_CreateChannel: sem memória");
    c->tipo = tipo; c->dados = dados; c->mask = mask; c->st = s;
    s->topo = s->base = c;
    s->nome = strdup(nome ? nome : "");
    s->mask = mask;
    s->bloqueante = 1;
    s->buffering = BUF_FULL;
    s->bufsize = 4096;
    s->trEnt = TR_AUTO; s->trSai = TR_LF;
    s->enc = Tcl_GetEncoding(0, 0);
    if (s->enc && !strcmp(Tcl_GetEncodingName(s->enc), "identity")) { Tcl_FreeEncoding(s->enc); s->enc = 0; s->binario = 1; }
    s->iniEnt = s->iniSai = 1;
    s->thr = Tcl_GetCurrentThread();
    pthread_mutex_lock(&g_mcan);
    s->prox = g_estados; g_estados = s;
    int reg = !g_saida_reg; g_saida_reg = 1;
    pthread_mutex_unlock(&g_mcan);
    if (reg) Tcl_CreateExitHandler(saida_flush, 0);
    Tcl_DriverThreadActionProc *ta = Tcl_ChannelThreadActionProc(tipo);
    if (ta) ta(dados, TCL_CHANNEL_THREAD_INSERT);
    Tcl_Channel ch = (Tcl_Channel)c;
    for (int i = 0; i < 3; i++)                       /* um canal padrão fechado é ocupado pelo próximo canal */
        if (!g_std[i] && g_stdIni[i] == 1) { g_std[i] = ch; Tcl_RegisterChannel(0, ch); break; }
    return ch;
}

Tcl_Channel Tcl_StackChannel(Tcl_Interp *interp, Tcl_ChannelType *tipo, ClientData dados, int mask, Tcl_Channel prev) {
    Estado *s = mos_tcl12e_estado(prev);
    if (!s || s->fechado) {
        if (interp) Tcl_AppendResult(interp, "couldn't find state for channel", (char *)0);
        return 0;
    }
    if ((mask & s->mask) == 0) {
        if (interp) Tcl_AppendResult(interp, "reading and writing both disallowed for channel \"", s->nome, "\"", (char *)0);
        return 0;
    }
    if ((s->mask & TCL_WRITABLE) && s->saiLen) {
        int b = s->bloqueante;
        s->bloqueante = 1;
        int r = descarrega(s);
        s->bloqueante = b;
        if (r < 0) {
            if (interp) Tcl_AppendResult(interp, "could not flush channel \"", s->nome, "\"", (char *)0);
            return 0;
        }
    }
    devolve_dec(s);
    Camada *velho = s->topo;
    if (cru_n(s) > 0) {                               /* a entrada ainda não lida passa pela transformação nova */
        int k = cru_n(s);
        char *nv = malloc((size_t)(k + velho->nvolta));
        memcpy(nv, s->cru + s->cruIni, (size_t)k);
        if (velho->nvolta) memcpy(nv + k, velho->volta, (size_t)velho->nvolta);
        free(velho->volta);
        velho->volta = nv; velho->nvolta += k;
        s->cruIni = s->cruFim = 0;
    }
    Camada *c = calloc(1, sizeof *c);
    c->tipo = tipo; c->dados = dados; c->mask = mask & s->mask; c->st = s;
    c->abaixo = velho; velho->acima = c;
    s->topo = c;
    s->mask = c->mask;
    s->eof = s->eofChar = s->fimCru = s->bloqueado = 0;
    if (velho->tipo->watchProc) velho->tipo->watchProc(velho->dados, 0);
    atualiza_interesse(s);
    return (Tcl_Channel)c;
}

int Tcl_UnstackChannel(Tcl_Interp *interp, Tcl_Channel chan) {
    Camada *c = (Camada *)chan;
    Estado *s = c->st;
    if (!c->abaixo) {                                 /* não é transformação: fechar o canal */
        if (s->refs <= 0) return Tcl_Close(interp, chan);
        return TCL_OK;
    }
    if ((s->mask & TCL_WRITABLE) && s->saiLen) {
        int b = s->bloqueante;
        s->bloqueante = 1;
        int r = descarrega(s);
        s->bloqueante = b;
        if (r < 0) {
            if (interp && !*Tcl_GetStringResult(interp)) Tcl_AppendResult(interp, "could not flush channel \"", s->nome, "\"", (char *)0);
            return TCL_ERROR;
        }
    }
    if (c->tipo->watchProc) c->tipo->watchProc(c->dados, 0);
    /* o que já passou pela transformação e não foi lido é descartado, como no Tcl */
    descarta_entrada(s);
    Camada *b = c->abaixo;
    if (s->topo == c) s->topo = b;
    if (c->acima) c->acima->abaixo = b;
    b->acima = c->acima;
    s->mask = s->topo->mask;
    int r = drv_fecha(c, interp);
    free(c->volta);
    free(c);
    atualiza_interesse(s);
    if (r != 0) {
        MOS_E = r;
        if (interp && !*Tcl_GetStringResult(interp)) Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_PosixError(interp), -1));
        return TCL_ERROR;
    }
    return TCL_OK;
}

Tcl_Channel Tcl_GetStackedChannel(Tcl_Channel chan) { return (Tcl_Channel)((Camada *)chan)->abaixo; }
Tcl_Channel Tcl_GetTopChannel(Tcl_Channel chan) { return TOPO(((Camada *)chan)->st); }

void Tcl_CutChannel(Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    for (int i = 0; i < 3; i++) if (g_std[i] && mos_tcl12e_estado(g_std[i]) == s) g_std[i] = 0;
    s->thr = 0;
    for (Camada *c = s->topo; c; c = c->abaixo) {
        Tcl_DriverThreadActionProc *ta = Tcl_ChannelThreadActionProc(c->tipo);
        if (ta) ta(c->dados, TCL_CHANNEL_THREAD_REMOVE);
    }
}
void Tcl_SpliceChannel(Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    s->thr = Tcl_GetCurrentThread();
    for (Camada *c = s->base; c; c = c->acima) {
        Tcl_DriverThreadActionProc *ta = Tcl_ChannelThreadActionProc(c->tipo);
        if (ta) ta(c->dados, TCL_CHANNEL_THREAD_INSERT);
    }
}

/* ---------------------------------------------------------------- acesso */
const char *Tcl_GetChannelName(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->nome; }
Tcl_ChannelType *Tcl_GetChannelType(Tcl_Channel chan) { return ((Camada *)chan)->tipo; }
ClientData Tcl_GetChannelInstanceData(Tcl_Channel chan) { return ((Camada *)chan)->dados; }
int Tcl_GetChannelMode(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->mask & (TCL_READABLE | TCL_WRITABLE); }
Tcl_ThreadId Tcl_GetChannelThread(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->thr; }
int Tcl_GetChannelHandle(Tcl_Channel chan, int dir, ClientData *h) {
    Camada *b = mos_tcl12e_estado(chan)->base;
    if (!b->tipo->getHandleProc) return TCL_ERROR;
    ClientData x = 0;
    int r = b->tipo->getHandleProc(b->dados, dir, &x);
    if (h) *h = x;
    return r;
}
int mos_tcl12e_preso(Tcl_Channel c) { return mos_tcl12e_estado(c)->precisaMais; }

/* mensagens de erro guardadas no canal e no intérprete (TIP 219) */
void Tcl_SetChannelError(Tcl_Channel chan, Tcl_Obj *msg) {
    Estado *s = mos_tcl12e_estado(chan);
    if (s->msgCanal) Tcl_DecrRefCount(s->msgCanal);
    s->msgCanal = msg;
    if (msg) Tcl_IncrRefCount(msg);
}
void Tcl_GetChannelError(Tcl_Channel chan, Tcl_Obj **msg) {
    Estado *s = mos_tcl12e_estado(chan);
    *msg = s->msgCanal;                               /* a referência passa para quem pediu */
    s->msgCanal = 0;
}

/* ---------------------------------------------------------------- registro por intérprete */
static void tira_interp(Estado *s, Tcl_Interp *interp) {
    for (int i = 0; i < s->ninterps; i++)
        if (s->interps[i] == interp) { s->interps[i] = s->interps[--s->ninterps]; return; }
}

static void limpa_interp(ClientData cd, Tcl_Interp *interp) {
    EsInterp *ei = cd;
    mos_tcl12e_limpa_scripts(interp, 0);
    for (;;) {                                        /* um fechamento pode mexer na tabela: recomeça a busca */
        Tcl_HashSearch hs;
        Tcl_HashEntry *e = Tcl_FirstHashEntry(&ei->canais, &hs);
        if (!e) break;
        Estado *s = Tcl_GetHashValue(e);
        Tcl_DeleteHashEntry(e);
        tira_interp(s, interp);
        /* como o DeleteChannelTable do Tcl: aqui não há o tratamento dos canais padrão do Tcl_UnregisterChannel, então
         * a referência do Tcl_GetStdChannel segura stdin/stdout/stderr abertos depois do último intérprete */
        s->refs--;
        if (s->refs <= 0) Tcl_Close(interp, TOPO(s));
    }
    Tcl_DeleteHashTable(&ei->canais);
    if (ei->msg) Tcl_DecrRefCount(ei->msg);
    *mos_tcl12_vaga(interp, MOS_TCL12_VAGA_ES) = 0;
    free(ei);
}

static EsInterp *es_interp(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_ES);
    if (*v) return *v;
    EsInterp *ei = calloc(1, sizeof *ei);
    Tcl_InitHashTable(&ei->canais, TCL_STRING_KEYS);
    ei->interp = interp;
    *v = ei;
    Tcl_CallWhenDeleted(interp, limpa_interp, ei);
    for (int t = TCL_STDIN; t <= TCL_STDERR; t <<= 1) {   /* os canais padrão entram em todo intérprete novo */
        Tcl_Channel c = Tcl_GetStdChannel(t);
        if (c) Tcl_RegisterChannel(interp, c);
    }
    return ei;
}
void mos_tcl12e_inicia_interp(Tcl_Interp *interp) { (void)es_interp(interp); }

void Tcl_SetChannelErrorInterp(Tcl_Interp *interp, Tcl_Obj *msg) {
    EsInterp *ei = es_interp(interp);
    if (ei->msg) Tcl_DecrRefCount(ei->msg);
    ei->msg = msg;
    if (msg) Tcl_IncrRefCount(msg);
}
void Tcl_GetChannelErrorInterp(Tcl_Interp *interp, Tcl_Obj **msg) {
    EsInterp *ei = es_interp(interp);
    *msg = ei->msg;
    ei->msg = 0;
}

void Tcl_RegisterChannel(Tcl_Interp *interp, Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    if (interp) {
        EsInterp *ei = es_interp(interp);
        int novo;
        Tcl_HashEntry *e = Tcl_CreateHashEntry(&ei->canais, s->nome, &novo);
        if (!novo) {
            if (Tcl_GetHashValue(e) == s) return;
            Tcl_Panic("Tcl_RegisterChannel: duplicate channel names");
        }
        Tcl_SetHashValue(e, s);
        s->interps = realloc(s->interps, sizeof(Tcl_Interp *) * (size_t)(s->ninterps + 1));
        s->interps[s->ninterps++] = interp;
    }
    s->refs++;
}

static int desliga(Tcl_Interp *interp, Estado *s) {
    if (interp) {
        EsInterp *ei = es_interp(interp);
        Tcl_HashEntry *e = Tcl_FindHashEntry(&ei->canais, s->nome);
        if (!e || Tcl_GetHashValue(e) != s) return TCL_ERROR;
        Tcl_DeleteHashEntry(e);
        tira_interp(s, interp);
        mos_tcl12e_limpa_scripts(interp, TOPO(s));
    }
    s->refs--;
    return TCL_OK;
}
static void std_fechando(Estado *s) {
    for (int i = 0; i < 3; i++)
        if (g_std[i] && mos_tcl12e_estado(g_std[i]) == s && g_stdIni[i] && s->refs < 2) { s->refs = 0; g_std[i] = 0; return; }
}

int Tcl_UnregisterChannel(Tcl_Interp *interp, Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    if (s->fechando) {
        if (interp) Tcl_AppendResult(interp, "Illegal recursive call to close through close-handler of channel", (char *)0);
        return TCL_ERROR;
    }
    if (desliga(interp, s) != TCL_OK) return TCL_OK;
    std_fechando(s);
    if (s->refs <= 0) return Tcl_Close(interp, TOPO(s));
    return TCL_OK;
}

int Tcl_DetachChannel(Tcl_Interp *interp, Tcl_Channel chan) {
    if (Tcl_IsStandardChannel(chan)) return TCL_ERROR;
    return desliga(interp, mos_tcl12e_estado(chan));
}

int Tcl_IsChannelRegistered(Tcl_Interp *interp, Tcl_Channel chan) {
    Estado *s = mos_tcl12e_estado(chan);
    EsInterp *ei = es_interp(interp);
    Tcl_HashEntry *e = Tcl_FindHashEntry(&ei->canais, s->nome);
    return e && Tcl_GetHashValue(e) == s;
}
int Tcl_IsChannelShared(Tcl_Channel chan) { return mos_tcl12e_estado(chan)->refs > 1; }
int Tcl_IsChannelExisting(const char *nome) {
    Tcl_ThreadId eu = Tcl_GetCurrentThread();
    pthread_mutex_lock(&g_mcan);
    int r = 0;
    for (Estado *s = g_estados; s; s = s->prox)
        if (!s->fechado && s->thr == eu && !strcmp(s->nome, nome)) { r = 1; break; }
    pthread_mutex_unlock(&g_mcan);
    return r;
}

Tcl_Channel Tcl_GetChannel(Tcl_Interp *interp, const char *nome, int *modo) {
    const char *n = nome;
    if (nome[0] == 's' && nome[1] == 't') {
        Tcl_Channel c = 0;
        if (!strcmp(nome, "stdin")) c = Tcl_GetStdChannel(TCL_STDIN);
        else if (!strcmp(nome, "stdout")) c = Tcl_GetStdChannel(TCL_STDOUT);
        else if (!strcmp(nome, "stderr")) c = Tcl_GetStdChannel(TCL_STDERR);
        if (c) n = Tcl_GetChannelName(c);
    }
    EsInterp *ei = es_interp(interp);
    Tcl_HashEntry *e = Tcl_FindHashEntry(&ei->canais, n);
    if (!e) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "can not find channel named \"", nome, "\"", (char *)0);
        return 0;
    }
    Estado *s = Tcl_GetHashValue(e);
    if (modo) *modo = s->mask & (TCL_READABLE | TCL_WRITABLE);
    return TOPO(s);
}

int Tcl_GetChannelNamesEx(Tcl_Interp *interp, const char *padrao) {
    if (!interp) return TCL_OK;
    EsInterp *ei = es_interp(interp);
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *e = Tcl_FirstHashEntry(&ei->canais, &hs); e; e = Tcl_NextHashEntry(&hs)) {
        Estado *s = Tcl_GetHashValue(e);
        const char *nm = s->nome;
        if (padrao && !Tcl_StringMatch(nm, padrao)) continue;
        Tcl_ListObjAppendElement(interp, l, Tcl_NewStringObj(nm, -1));
    }
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
int Tcl_GetChannelNames(Tcl_Interp *interp) { return Tcl_GetChannelNamesEx(interp, 0); }

/* ---------------------------------------------------------------- canais padrão */
Tcl_Channel Tcl_GetStdChannel(int tipo) {
    int i = tipo == TCL_STDIN ? 0 : tipo == TCL_STDOUT ? 1 : tipo == TCL_STDERR ? 2 : -1;
    if (i < 0) return 0;
    if (!g_stdIni[i]) {
        g_stdIni[i] = -1;                             /* em criação: o CreateChannel não deve ocupar a vaga */
        Tcl_Channel c = mos_tcl12e_cria_std(tipo);
        g_stdIni[i] = 1;
        if (c) { g_std[i] = c; Tcl_RegisterChannel(0, c); }
    }
    return g_std[i];
}
void Tcl_SetStdChannel(Tcl_Channel chan, int tipo) {
    int i = tipo == TCL_STDIN ? 0 : tipo == TCL_STDOUT ? 1 : tipo == TCL_STDERR ? 2 : -1;
    if (i < 0) return;
    g_stdIni[i] = 1;
    g_std[i] = chan;
}
int Tcl_IsStandardChannel(Tcl_Channel chan) {
    if (!chan) return 0;
    Estado *s = mos_tcl12e_estado(chan);
    for (int i = 0; i < 3; i++) if (g_std[i] && mos_tcl12e_estado(g_std[i]) == s) return 1;
    return 0;
}

/* ---------------------------------------------------------------- fechamento */
static void libera_estado(char *p) {
    Estado *s = (Estado *)p;
    for (Camada *c = s->base; c;) { Camada *a = c->acima; free(c->volta); free(c); c = a; }
    if (s->enc) Tcl_FreeEncoding(s->enc);
    if (s->msgCanal) Tcl_DecrRefCount(s->msgCanal);
    free(s->cru); free(s->dec); free(s->orig); free(s->sai); free(s->interps); free(s->nome);
    free(s);
}

int Tcl_Close(Tcl_Interp *interp, Tcl_Channel chan) {
    if (!chan) return TCL_OK;
    Estado *s = mos_tcl12e_estado(chan);
    std_fechando(s);
    if (s->fechando) {
        if (interp) Tcl_AppendResult(interp, "Illegal recursive call to close through close-handler of channel", (char *)0);
        return TCL_ERROR;
    }
    while (s->ninterps > 0) {                         /* ainda registrado: tira de todas as tabelas */
        Tcl_Interp *ip = s->interps[0];
        desliga(ip, s);
    }
    for (int i = 0; i < 3; i++) if (g_std[i] && mos_tcl12e_estado(g_std[i]) == s) g_std[i] = 0;
    s->refs = 0;
    Tcl_Preserve(s);
    Tcl_ClearChannelHandlers(chan);
    while (s->fechas) { Fecha *f = s->fechas; s->fechas = f->prox; f->proc(f->cd); free(f); }
    s->fechando = 1;
    s->copiando = 0;
    int res = 0;
    if (s->topo->tipo->closeProc == TCL_CLOSE2PROC && s->topo->tipo->close2Proc && (s->mask & TCL_READABLE))
        res = s->topo->tipo->close2Proc(s->topo->dados, interp, TCL_CLOSE_READ);
    int errF = 0;
    if (s->mask & TCL_WRITABLE) {
        if (!s->bloqueante) modo_bloq(s, 1);
        s->bloqueante = 1;
        if (descarrega(s) < 0) errF = MOS_E;
        if (s->eofSai) { char ch = (char)s->eofSai; int e; drv_escreve(s->topo, &ch, 1, &e); }
    }
    if (s->erroAdiado && !errF) errF = s->erroAdiado;
    for (Camada *c = s->topo; c; c = c->abaixo) {
        int r = drv_fecha(c, interp);
        if (r && !res) res = r;
    }
    s->fechado = 1;
    pthread_mutex_lock(&g_mcan);
    for (Estado **pp = &g_estados; *pp; pp = &(*pp)->prox) if (*pp == s) { *pp = s->prox; break; }
    pthread_mutex_unlock(&g_mcan);
    if (!res && errF) res = errF;
    int rc = TCL_OK;
    if (res != 0) {
        MOS_E = res;
        if (interp) {
            if (s->msgCanal) { Tcl_SetObjResult(interp, s->msgCanal); }
            else if (!*Tcl_GetStringResult(interp)) Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_PosixError(interp), -1));
        }
        rc = TCL_ERROR;
    }
    Tcl_Release(s);
    Tcl_EventuallyFree(s, libera_estado);
    return rc;
}

/* lista das opções de um canal (para chan configure sem argumentos) */
Tcl_Obj *mos_tcl12e_lista_opcoes(Tcl_Channel c) {
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_GetChannelOption(0, c, 0, &ds);
    Tcl_Obj *o = Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds));
    Tcl_DStringFree(&ds);
    return o;
}
