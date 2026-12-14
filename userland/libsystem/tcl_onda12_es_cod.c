/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), encodings (onda 12): Tcl_Encoding com identity, utf-8, unicode
 * (UCS-2 na ordem de bytes da máquina), as tabelas de byte único de tcl_onda12_es_tab.h (ascii, iso8859-*, cp*,
 * koi8-*, mac*...) e os arquivos .enc de tabela ("S" e "D") achados no caminho de busca de encodings.
 * O UTF-8 interno é o do Tcl 8.5: Tcl_UniChar de 16 bits e o NUL como C0 80. Código original do mOS (MIT).
 */
#include "tcl_onda12.h"

typedef struct Codif {
    char *nome;
    Tcl_EncodingConvertProc *paraUtf, *deUtf;
    Tcl_EncodingFreeProc *livra;
    ClientData dados;
    int nullSize;
    int refs;
    struct Codif *prox;
} Codif;

/* tabela de byte único ou duplo: unicode[byte] (ou [lead][byte]) e o inverso montado sob demanda */
typedef struct {
    int duplo;                                       /* 0: "S", 1: "D" */
    unsigned short *pag[256];                        /* páginas de 256 entradas; S só usa pag[0] */
    unsigned char lead[256];                         /* D: bytes que começam um par */
    unsigned short *inverso;                         /* 65536 entradas: código (0 = sem) */
    unsigned short reserva;                          /* caractere de reserva da tabela */
    int proprio;                                     /* as páginas foram alocadas (arquivo .enc) */
} Tabela;

#include "tcl_onda12_es_tab.h"

static pthread_mutex_t g_mcod = PTHREAD_MUTEX_INITIALIZER;
static Codif *g_cods;
static Codif *g_sistema;
static char *g_dir_padrao;
static Tcl_Obj *g_caminho;

/* ---------------------------------------------------------------- conversores */
static int ident_conv(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                      int *lidos, int *escritos, int *chars) {
    (void)cd; (void)fl; (void)st;
    int k = n < dn ? n : dn;
    memcpy(dst, src, (size_t)k);
    *lidos = k; *escritos = k; *chars = k;
    return k < n ? TCL_CONVERT_NOSPACE : TCL_OK;
}

/* UTF-8 de fora -> UTF do Tcl: NUL vira C0 80; byte inválido ou de 4 bytes vira o caractere Latin-1 do byte */
static int utf8_para(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                     int *lidos, int *escritos, int *chars) {
    (void)cd; (void)st;
    const unsigned char *s = (const unsigned char *)src;
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i < n) {
        unsigned b = s[i];
        int tam = 1;
        if (b >= 0xC2 && b < 0xE0) tam = 2;
        else if (b >= 0xE0 && b < 0xF0) tam = 3;
        if (tam > 1 && i + tam > n && !(fl & TCL_ENCODING_END)) { r = TCL_CONVERT_MULTIBYTE; break; }
        int ok = tam > 1 && i + tam <= n;
        for (int j = 1; ok && j < tam; j++) if ((s[i + j] & 0xC0) != 0x80) ok = 0;
        if (ok && tam == 3 && b == 0xE0 && s[i + 1] < 0xA0) ok = 0;   /* forma longa */
        char tmp[4];
        int k;
        if (b == 0) { tmp[0] = (char)0xC0; tmp[1] = (char)0x80; k = 2; tam = 1; }
        else if (b < 0x80) { tmp[0] = (char)b; k = 1; tam = 1; }
        else if (ok) { memcpy(tmp, s + i, (size_t)tam); k = tam; }
        else {
            if (fl & TCL_ENCODING_STOPONERROR) { r = TCL_CONVERT_SYNTAX; break; }
            k = Tcl_UniCharToUtf((int)b, tmp); tam = 1;
        }
        if (o + k > dn) { r = TCL_CONVERT_NOSPACE; break; }
        memcpy(dst + o, tmp, (size_t)k);
        o += k; i += tam; c++;
    }
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

/* UTF do Tcl -> UTF-8 de fora: C0 80 volta a ser NUL */
static int utf8_de(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                   int *lidos, int *escritos, int *chars) {
    (void)cd; (void)st;
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i < n) {
        if (!Tcl_UtfCharComplete(src + i, n - i) && !(fl & TCL_ENCODING_END)) { r = TCL_CONVERT_MULTIBYTE; break; }
        const unsigned char *s = (const unsigned char *)src + i;
        int tam;
        char tmp[4];
        int k;
        if (s[0] == 0xC0 && i + 1 < n && s[1] == 0x80) { tmp[0] = 0; k = 1; tam = 2; }
        else {
            Tcl_UniChar ch;
            tam = Tcl_UtfCharComplete(src + i, n - i) ? Tcl_UtfToUniChar(src + i, &ch) : 1;
            if (tam == 1 && s[0] >= 0x80) k = Tcl_UniCharToUtf(s[0], tmp);   /* byte solto: vira o Latin-1 */
            else { memcpy(tmp, s, (size_t)tam); k = tam; }
        }
        if (o + k > dn) { r = TCL_CONVERT_NOSPACE; break; }
        memcpy(dst + o, tmp, (size_t)k);
        o += k; i += tam; c++;
    }
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

static int uni_para(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                    int *lidos, int *escritos, int *chars) {
    (void)cd; (void)st;
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i + 1 < n) {
        Tcl_UniChar ch;
        memcpy(&ch, src + i, 2);
        char tmp[4];
        int k = Tcl_UniCharToUtf(ch, tmp);
        if (o + k > dn) { r = TCL_CONVERT_NOSPACE; break; }
        memcpy(dst + o, tmp, (size_t)k);
        o += k; i += 2; c++;
    }
    if (r == TCL_OK && i < n && !(fl & TCL_ENCODING_END)) r = TCL_CONVERT_MULTIBYTE;
    else if (r == TCL_OK && i < n) i = n;            /* byte ímpar no fim: descartado, como o Tcl */
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

static int uni_de(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                  int *lidos, int *escritos, int *chars) {
    (void)cd; (void)st;
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i < n) {
        if (!Tcl_UtfCharComplete(src + i, n - i) && !(fl & TCL_ENCODING_END)) { r = TCL_CONVERT_MULTIBYTE; break; }
        if (o + 2 > dn) { r = TCL_CONVERT_NOSPACE; break; }
        Tcl_UniChar ch;
        int tam = Tcl_UtfCharComplete(src + i, n - i) ? Tcl_UtfToUniChar(src + i, &ch) : (ch = (unsigned char)src[i], 1);
        memcpy(dst + o, &ch, 2);
        o += 2; i += tam; c++;
    }
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

static void tab_inverso(Tabela *t) {
    if (t->inverso) return;
    unsigned short *inv = calloc(65536, sizeof *inv);
    if (!inv) return;
    for (int hi = 255; hi >= 0; hi--) {
        if (!t->pag[hi]) continue;
        if (t->duplo && hi && !t->lead[hi]) continue;
        for (int lo = 255; lo >= 0; lo--) {
            unsigned short u = t->pag[hi][lo];
            if (!u && !(hi == 0 && lo == 0)) continue;
            if (t->duplo && hi == 0 && t->lead[lo]) continue;
            if (!inv[u] || (hi == 0)) inv[u] = (unsigned short)(t->duplo && hi ? (hi << 8) | lo : lo);
        }
    }
    t->inverso = inv;
}

static int tab_para(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                    int *lidos, int *escritos, int *chars) {
    (void)st;
    Tabela *t = cd;
    const unsigned char *s = (const unsigned char *)src;
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i < n) {
        unsigned b = s[i];
        unsigned u;
        int tam = 1;
        if (t->duplo && t->lead[b]) {
            if (i + 1 >= n) { if (!(fl & TCL_ENCODING_END)) { r = TCL_CONVERT_MULTIBYTE; break; } u = 0; }
            else { u = t->pag[b] ? t->pag[b][s[i + 1]] : 0; tam = 2; }
        } else u = t->pag[0] ? t->pag[0][b] : 0;
        if (!u && b) {
            if (fl & TCL_ENCODING_STOPONERROR) { r = TCL_CONVERT_UNKNOWN; break; }
            u = b;                                   /* sem mapeamento: o Tcl passa o byte como caractere */
        }
        char tmp[4];
        int k = Tcl_UniCharToUtf((int)u, tmp);
        if (o + k > dn) { r = TCL_CONVERT_NOSPACE; break; }
        memcpy(dst + o, tmp, (size_t)k);
        o += k; i += tam; c++;
    }
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

static int tab_de(ClientData cd, const char *src, int n, int fl, Tcl_EncodingState *st, char *dst, int dn,
                  int *lidos, int *escritos, int *chars) {
    (void)st;
    Tabela *t = cd;
    tab_inverso(t);
    int i = 0, o = 0, c = 0, r = TCL_OK;
    while (i < n) {
        if (!Tcl_UtfCharComplete(src + i, n - i) && !(fl & TCL_ENCODING_END)) { r = TCL_CONVERT_MULTIBYTE; break; }
        Tcl_UniChar ch;
        int tam = Tcl_UtfToUniChar(src + i, &ch);
        unsigned v = t->inverso ? t->inverso[ch] : (ch < 128 ? ch : 0);
        if (!v && ch) {
            if (fl & TCL_ENCODING_STOPONERROR) { r = TCL_CONVERT_UNKNOWN; break; }
            v = t->inverso ? t->inverso[t->reserva] : '?';
            if (!v) v = '?';
        }
        int k = v > 0xFF ? 2 : 1;
        if (o + k > dn) { r = TCL_CONVERT_NOSPACE; break; }
        if (k == 2) { dst[o] = (char)(v >> 8); dst[o + 1] = (char)v; }
        else dst[o] = (char)v;
        o += k; i += tam; c++;
    }
    *lidos = i; *escritos = o; *chars = c;
    return r;
}

static void tab_livra(ClientData cd) {
    Tabela *t = cd;
    if (t->proprio) for (int i = 0; i < 256; i++) free(t->pag[i]);
    free(t->inverso);
    free(t);
}

/* ---------------------------------------------------------------- registro */
static Codif *cria_cod(const char *nome, Tcl_EncodingConvertProc *pu, Tcl_EncodingConvertProc *du,
                       Tcl_EncodingFreeProc *fr, ClientData cd, int nulo) {
    Codif *e = calloc(1, sizeof *e);
    if (!e) return 0;
    e->nome = strdup(nome ? nome : "");
    e->paraUtf = pu; e->deUtf = du; e->livra = fr; e->dados = cd;
    e->nullSize = nulo == 2 ? 2 : 1;
    e->refs = 1;
    return e;
}

static void inicia_cods(void) {                       /* chamada com g_mcod travado */
    if (g_cods) return;
    Codif *l = 0, *e;
    e = cria_cod("identity", ident_conv, ident_conv, 0, 0, 1); e->prox = l; l = e;
    e = cria_cod("unicode", uni_para, uni_de, 0, 0, 2); e->prox = l; l = e;
    for (int i = (int)(sizeof g_tabelas_sb / sizeof g_tabelas_sb[0]) - 1; i >= 0; i--) {
        Tabela *t = calloc(1, sizeof *t);
        if (!t) continue;
        t->pag[0] = (unsigned short *)g_tabelas_sb[i].tab;
        t->reserva = '?';
        e = cria_cod(g_tabelas_sb[i].nome, tab_para, tab_de, tab_livra, t, 1);
        e->prox = l; l = e;
    }
    e = cria_cod("utf-8", utf8_para, utf8_de, 0, 0, 1); e->prox = l; l = e;
    g_cods = l;
    g_sistema = l;                                    /* utf-8, como no macOS */
    g_sistema->refs++;
}

static Codif *acha_cod(const char *nome) {
    for (Codif *e = g_cods; e; e = e->prox) if (!strcmp(e->nome, nome)) return e;
    return 0;
}

/* lê um arquivo .enc do Tcl ("S" e "D"; "M" e "E" ficam de fora: devolvem NULL) */
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static Codif *carrega_enc(const char *nome) {
    if (!g_caminho) return 0;
    int n = 0;
    Tcl_Obj **v;
    if (Tcl_ListObjGetElements(0, g_caminho, &n, &v) != TCL_OK) return 0;
    for (int d = 0; d < n; d++) {
        char p[1024];
        snprintf(p, sizeof p, "%s/%s.enc", Tcl_GetString(v[d]), nome);
        int fd = open(p, O_RDONLY);
        if (fd < 0) continue;
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        char b[4096];
        ssize_t k;
        while ((k = read(fd, b, sizeof b)) > 0) Tcl_DStringAppend(&ds, b, (int)k);
        close(fd);
        const char *s = Tcl_DStringValue(&ds), *fim = s + Tcl_DStringLength(&ds);
        while (s < fim && *s == '#') { while (s < fim && *s != '\n') s++; if (s < fim) s++; }   /* comentários */
        while (s < fim && (*s == ' ' || *s == '\r' || *s == '\n')) s++;
        char tipo = s < fim ? *s++ : 0;
        Codif *res = 0;
        if (tipo == 'S' || tipo == 'D') {
            Tabela *t = calloc(1, sizeof *t);
            t->duplo = tipo == 'D'; t->proprio = 1;
            unsigned reserva = 0; int simb = 0, npag = 0;
            const char *q = s;
            while (q < fim && (*q == '\r' || *q == '\n')) q++;
            reserva = (unsigned)strtoul(q, (char **)&q, 16);
            simb = (int)strtol(q, (char **)&q, 10);
            npag = (int)strtol(q, (char **)&q, 10);
            (void)simb;
            t->reserva = (unsigned short)reserva;
            for (int pg = 0; pg < npag && q < fim; pg++) {
                while (q < fim && !(hexv(*q) >= 0)) q++;
                int hi = (int)strtoul(q, (char **)&q, 16) & 0xFF;
                unsigned short *pag = calloc(256, sizeof *pag);
                for (int j = 0; j < 256 && q < fim; j++) {
                    while (q < fim && hexv(*q) < 0) q++;
                    unsigned val = 0;
                    for (int dgt = 0; dgt < 4 && q < fim && hexv(*q) >= 0; dgt++) val = val * 16 + (unsigned)hexv(*q++);
                    pag[j] = (unsigned short)val;
                }
                free(t->pag[hi]);
                t->pag[hi] = pag;
                if (t->duplo && hi) t->lead[hi] = 1;
            }
            if (!t->pag[0]) t->pag[0] = calloc(256, sizeof(unsigned short));
            res = cria_cod(nome, tab_para, tab_de, tab_livra, t, 1);
        }
        Tcl_DStringFree(&ds);
        if (res) return res;
    }
    return 0;
}

/* ---------------------------------------------------------------- API */
Tcl_Encoding Tcl_CreateEncoding(const Tcl_EncodingType *tp) {
    if (!tp) return 0;
    Codif *e = cria_cod(tp->encodingName, tp->toUtfProc, tp->fromUtfProc, tp->freeProc, tp->clientData, tp->nullSize);
    if (!e) return 0;
    pthread_mutex_lock(&g_mcod);
    inicia_cods();
    /* um nome repetido substitui o antigo, que sai da lista e vive enquanto tiver referências */
    for (Codif **pp = &g_cods; *pp; pp = &(*pp)->prox)
        if (!strcmp((*pp)->nome, e->nome)) {
            Codif *v = *pp;
            *pp = v->prox;
            v->prox = 0;
            if (--v->refs <= 0) { if (v->livra) v->livra(v->dados); free(v->nome); free(v); }
            break;
        }
    e->refs++;                                        /* uma da tabela, uma de quem criou */
    e->prox = g_cods;
    g_cods = e;
    pthread_mutex_unlock(&g_mcod);
    return (Tcl_Encoding)e;
}

Tcl_Encoding Tcl_GetEncoding(Tcl_Interp *interp, const char *nome) {
    pthread_mutex_lock(&g_mcod);
    inicia_cods();
    Codif *e;
    if (!nome || !*nome) e = g_sistema;
    else {
        e = acha_cod(nome);
        if (!e) {
            e = carrega_enc(nome);
            if (e) { e->prox = g_cods; g_cods = e; }
        }
    }
    if (e) e->refs++;
    pthread_mutex_unlock(&g_mcod);
    if (!e && interp) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "unknown encoding \"", nome, "\"", (char *)0);
    }
    return (Tcl_Encoding)e;
}

void Tcl_FreeEncoding(Tcl_Encoding enc) {
    Codif *e = (Codif *)enc;
    if (!e) return;
    pthread_mutex_lock(&g_mcod);
    if (--e->refs <= 0) {
        for (Codif **pp = &g_cods; *pp; pp = &(*pp)->prox) if (*pp == e) { *pp = e->prox; break; }
        pthread_mutex_unlock(&g_mcod);
        if (e->livra) e->livra(e->dados);
        free(e->nome);
        free(e);
        return;
    }
    pthread_mutex_unlock(&g_mcod);
}

const char *Tcl_GetEncodingName(Tcl_Encoding enc) {
    Codif *e = (Codif *)enc;
    if (!e) {
        pthread_mutex_lock(&g_mcod);
        inicia_cods();
        e = g_sistema;
        pthread_mutex_unlock(&g_mcod);
    }
    return e->nome;
}

static int ja_tem(Tcl_Obj *l, const char *n) {
    int k; Tcl_Obj **v;
    Tcl_ListObjGetElements(0, l, &k, &v);
    for (int i = 0; i < k; i++) if (!strcmp(Tcl_GetString(v[i]), n)) return 1;
    return 0;
}
void Tcl_GetEncodingNames(Tcl_Interp *interp) {
    Tcl_Obj *l = Tcl_NewObj();
    pthread_mutex_lock(&g_mcod);
    inicia_cods();
    for (Codif *e = g_cods; e; e = e->prox) if (!ja_tem(l, e->nome)) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(e->nome, -1));
    Tcl_Obj *cam = g_caminho;
    if (cam) Tcl_IncrRefCount(cam);
    pthread_mutex_unlock(&g_mcod);
    if (cam) {
        int n; Tcl_Obj **v;
        Tcl_ListObjGetElements(0, cam, &n, &v);
        for (int d = 0; d < n; d++) {
            DIR *dir = opendir(Tcl_GetString(v[d]));
            if (!dir) continue;
            struct dirent *de;
            while ((de = readdir(dir))) {
                size_t k = strlen(de->d_name);
                if (k > 4 && !strcmp(de->d_name + k - 4, ".enc")) {
                    char nm[256];
                    snprintf(nm, sizeof nm, "%.*s", (int)(k - 4), de->d_name);
                    if (!ja_tem(l, nm)) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(nm, -1));
                }
            }
            closedir(dir);
        }
        Tcl_DecrRefCount(cam);
    }
    if (interp) Tcl_SetObjResult(interp, l);
    else Tcl_DecrRefCount(l);
}

int Tcl_GetEncodingFromObj(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Encoding *ep) {
    const char *n = o ? Tcl_GetString(o) : 0;
    Tcl_Encoding e = Tcl_GetEncoding(interp, n);
    if (!e) return TCL_ERROR;
    *ep = e;
    return TCL_OK;
}

int Tcl_SetSystemEncoding(Tcl_Interp *interp, const char *nome) {
    Tcl_Encoding e = Tcl_GetEncoding(interp, (nome && *nome) ? nome : "utf-8");
    if (!e) return TCL_ERROR;
    pthread_mutex_lock(&g_mcod);
    Codif *v = g_sistema;
    g_sistema = (Codif *)e;                           /* a referência do Tcl_GetEncoding fica com o sistema */
    pthread_mutex_unlock(&g_mcod);
    Tcl_FreeEncoding((Tcl_Encoding)v);
    return TCL_OK;
}

const char *Tcl_GetEncodingNameFromEnvironment(Tcl_DString *buf) {
    Tcl_DStringInit(buf);
    const char *v = getenv("LC_ALL");
    if (!v || !*v) v = getenv("LC_CTYPE");
    if (!v || !*v) v = getenv("LANG");
    const char *nome = "utf-8";
    char cs[64];
    const char *pt = v ? strchr(v, '.') : 0;
    if (pt) {
        int k = 0;
        for (pt++; *pt && *pt != '@' && k < 63; pt++) {
            char c = *pt;
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c != '-' && c != '_') cs[k++] = c;
        }
        cs[k] = 0;
        static char res[64];
        if (!strncmp(cs, "iso8859", 7) && cs[7]) { snprintf(res, sizeof res, "iso8859-%s", cs + 7); nome = res; }
        else if (!strcmp(cs, "koi8r")) nome = "koi8-r";
        else if (!strcmp(cs, "koi8u")) nome = "koi8-u";
        else if (!strncmp(cs, "cp", 2) || !strncmp(cs, "windows", 7)) { snprintf(res, sizeof res, "cp%s", cs + (cs[0] == 'c' ? 2 : 7)); nome = res; }
        else if (!strcmp(cs, "usascii") || !strcmp(cs, "ascii")) nome = "ascii";
    } else if (v && (!strcmp(v, "C") || !strcmp(v, "POSIX"))) nome = "utf-8";   /* o macOS usa UTF-8 mesmo no C */
    Tcl_DStringAppend(buf, nome, -1);
    return Tcl_DStringValue(buf);
}

const char *Tcl_GetDefaultEncodingDir(void) { return g_dir_padrao; }
void Tcl_SetDefaultEncodingDir(const char *p) {
    pthread_mutex_lock(&g_mcod);
    free(g_dir_padrao);
    g_dir_padrao = p ? strdup(p) : 0;
    if (p && !g_caminho) { g_caminho = Tcl_NewListObj(0, 0); Tcl_IncrRefCount(g_caminho); }
    if (p) {
        Tcl_Obj *nova = Tcl_NewListObj(0, 0);
        Tcl_ListObjAppendElement(0, nova, Tcl_NewStringObj(p, -1));
        int n; Tcl_Obj **v;
        Tcl_ListObjGetElements(0, g_caminho, &n, &v);
        for (int i = 0; i < n; i++) if (strcmp(Tcl_GetString(v[i]), p)) Tcl_ListObjAppendElement(0, nova, v[i]);
        Tcl_IncrRefCount(nova);
        Tcl_DecrRefCount(g_caminho);
        g_caminho = nova;
    }
    pthread_mutex_unlock(&g_mcod);
}
Tcl_Obj *Tcl_GetEncodingSearchPath(void) {
    pthread_mutex_lock(&g_mcod);
    if (!g_caminho) { g_caminho = Tcl_NewListObj(0, 0); Tcl_IncrRefCount(g_caminho); }
    Tcl_Obj *r = g_caminho;
    pthread_mutex_unlock(&g_mcod);
    return r;
}
int Tcl_SetEncodingSearchPath(Tcl_Obj *cam) {
    int n;
    if (!cam || Tcl_ListObjLength(0, cam, &n) != TCL_OK) return TCL_ERROR;
    Tcl_IncrRefCount(cam);
    pthread_mutex_lock(&g_mcod);
    Tcl_Obj *v = g_caminho;
    g_caminho = cam;
    pthread_mutex_unlock(&g_mcod);
    if (v) Tcl_DecrRefCount(v);
    return TCL_OK;
}

/* ---------------------------------------------------------------- conversão */
static Codif *cod_ou_sistema(Tcl_Encoding enc) {
    if (enc) return (Codif *)enc;
    pthread_mutex_lock(&g_mcod);
    inicia_cods();
    Codif *e = g_sistema;
    pthread_mutex_unlock(&g_mcod);
    return e;
}

static int comprimento_externo(Codif *e, const char *s) {
    if (e->nullSize == 2) { int k = 0; while (s[k] || s[k + 1]) k += 2; return k; }
    return (int)strlen(s);
}

int Tcl_ExternalToUtf(Tcl_Interp *interp, Tcl_Encoding enc, const char *src, int n, int fl, Tcl_EncodingState *st,
                      char *dst, int dn, int *lidos, int *escritos, int *chars) {
    (void)interp;
    Codif *e = cod_ou_sistema(enc);
    if (!src) { src = ""; n = 0; }
    else if (n < 0) n = comprimento_externo(e, src);
    int l0, e0, c0;
    Tcl_EncodingState s0 = 0;
    if (!lidos) lidos = &l0;
    if (!escritos) escritos = &e0;
    if (!chars) chars = &c0;
    if (!st) { st = &s0; fl |= TCL_ENCODING_START | TCL_ENCODING_END; }
    if (fl & TCL_ENCODING_START) *st = 0;
    if (dn < 1) { *lidos = *escritos = *chars = 0; return TCL_CONVERT_NOSPACE; }
    int r = e->paraUtf(e->dados, src, n, fl, st, dst, dn - 1, lidos, escritos, chars);   /* reserva o NUL final */
    dst[*escritos] = 0;
    return r;
}

int Tcl_UtfToExternal(Tcl_Interp *interp, Tcl_Encoding enc, const char *src, int n, int fl, Tcl_EncodingState *st,
                      char *dst, int dn, int *lidos, int *escritos, int *chars) {
    (void)interp;
    Codif *e = cod_ou_sistema(enc);
    if (!src) { src = ""; n = 0; }
    else if (n < 0) n = (int)strlen(src);
    int l0, e0, c0;
    Tcl_EncodingState s0 = 0;
    if (!lidos) lidos = &l0;
    if (!escritos) escritos = &e0;
    if (!chars) chars = &c0;
    if (!st) { st = &s0; fl |= TCL_ENCODING_START | TCL_ENCODING_END; }
    if (fl & TCL_ENCODING_START) *st = 0;
    if (dn < e->nullSize) { *lidos = *escritos = *chars = 0; return TCL_CONVERT_NOSPACE; }
    int r = e->deUtf(e->dados, src, n, fl, st, dst, dn - e->nullSize, lidos, escritos, chars);
    dst[*escritos] = 0;
    if (e->nullSize == 2) dst[*escritos + 1] = 0;
    return r;
}

/* converte tudo para o DString, crescendo enquanto o conversor pedir espaço */
static char *converte_ds(Codif *e, int paraUtf, const char *src, int n, Tcl_DString *ds) {
    Tcl_DStringInit(ds);
    Tcl_EncodingState st = 0;
    int fl = TCL_ENCODING_START | TCL_ENCODING_END;
    int feito = 0;
    int cap = n * (paraUtf ? 3 : 2) + 16;
    for (;;) {
        Tcl_DStringSetLength(ds, feito + cap);
        int l, w, c;
        int r = (paraUtf ? e->paraUtf : e->deUtf)(e->dados, src, n, fl, &st, Tcl_DStringValue(ds) + feito, cap, &l, &w, &c);
        feito += w; src += l; n -= l;
        fl &= ~TCL_ENCODING_START;
        if (r != TCL_CONVERT_NOSPACE || (l == 0 && w == 0 && cap > (1 << 26))) break;
        cap *= 2;
    }
    Tcl_DStringSetLength(ds, feito + 1);
    if (e->nullSize == 2 && !paraUtf) { Tcl_DStringValue(ds)[feito] = 0; }
    Tcl_DStringSetLength(ds, feito);
    return Tcl_DStringValue(ds);
}

char *Tcl_ExternalToUtfDString(Tcl_Encoding enc, const char *src, int n, Tcl_DString *ds) {
    Codif *e = cod_ou_sistema(enc);
    if (!src) { src = ""; n = 0; }
    else if (n < 0) n = comprimento_externo(e, src);
    return converte_ds(e, 1, src, n, ds);
}

char *Tcl_UtfToExternalDString(Tcl_Encoding enc, const char *src, int n, Tcl_DString *ds) {
    Codif *e = cod_ou_sistema(enc);
    if (!src) { src = ""; n = 0; }
    else if (n < 0) n = (int)strlen(src);
    char *r = converte_ds(e, 0, src, n, ds);
    if (e->nullSize == 2) {                           /* o Tcl deixa dois NULs no fim do texto UCS-2 */
        int k = Tcl_DStringLength(ds);
        Tcl_DStringSetLength(ds, k + 1);
        Tcl_DStringSetLength(ds, k);
        r = Tcl_DStringValue(ds);
    }
    return r;
}

/* para os canais: o nullSize e a conversão passo a passo com o estado do canal */
int mos_tcl12e_nulo(Tcl_Encoding enc) { return cod_ou_sistema(enc)->nullSize; }
