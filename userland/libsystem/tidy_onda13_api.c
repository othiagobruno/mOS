/*
 * mOS libSystem — libtidy (onda 13): a API pública do tidy.h e do buffio.h: documento, opções (valores, escolhas,
 * instantâneo, cópia, arquivo de configuração), buffers, fontes e destinos de bytes, relatório de mensagens, entrada
 * e saída (string, buffer, arquivo, stdin/stdout, fonte e destino do usuário) e a navegação na árvore, inclusive os
 * tidyNodeIs* / tidyAttrIs* / tidyAttrGet* exportados pelo libtidy do macOS.
 */
#include "tidy_onda13.h"

#ifdef MOS_HOST_TEST
#include <errno.h>
#define T13_STDIN stdin
#define T13_STDOUT stdout
#define T13_STDERR stderr
#define T13_ERRNO errno
#else
extern void *__stdinp, *__stdoutp, *__stderrp;
int *__error(void);
long strtol(const char *s, char **e, int b);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
char *getenv(const char *nome);
#define T13_STDIN ((FILE *)__stdinp)
#define T13_STDOUT ((FILE *)__stdoutp)
#define T13_STDERR ((FILE *)__stderrp)
#define T13_ERRNO (*__error())
#endif
#define T13_EINVAL 22
#define T13_ENOMEM 12
#define T13_ENOENT 2

/* ================================================================ alocação */
static TidyMalloc g_malloc;
static TidyRealloc g_realloc;
static TidyFree g_free;
static TidyPanic g_panic;

void *tdy13_malloc(size_t n) {
    void *p = g_malloc ? g_malloc(n) : malloc(n);
    if (!p) tdy13_panic("Out of memory!");
    return p;
}
void *tdy13_realloc(void *p, size_t n) {
    void *q = g_realloc ? g_realloc(p, n) : realloc(p, n);
    if (!q && n) tdy13_panic("Out of memory!");
    return q;
}
void tdy13_free(void *p) { if (p) { if (g_free) g_free(p); else free(p); } }
void tdy13_panic(const char *m) {
    if (g_panic) g_panic(m);
    else { fwrite(m, 1, strlen(m), T13_STDERR); fwrite("\n", 1, 1, T13_STDERR); }
    exit(2);
}
char *tdy13_strndup(const char *s, size_t n) {
    char *d = tdy13_malloc(n + 1);
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}
char *tdy13_strdup(const char *s) { return s ? tdy13_strndup(s, strlen(s)) : 0; }
int tdy13_ncasecmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int x = tolower((unsigned char)a[i]), y = tolower((unsigned char)b[i]);
        if (x != y) return x - y;
        if (!x) return 0;
    }
    return 0;
}
int tdy13_casecmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
}

Bool tidySetMallocCall(TidyMalloc fmalloc) { g_malloc = fmalloc; return yes; }
Bool tidySetReallocCall(TidyRealloc frealloc) { g_realloc = frealloc; return yes; }
Bool tidySetFreeCall(TidyFree ffree) { g_free = ffree; return yes; }
Bool tidySetPanicCall(TidyPanic fpanic) { g_panic = fpanic; return yes; }

/* ================================================================ string crescente e UTF-8 */
void tdy13_s_put(tdy13_str *s, const char *p, size_t n) {
    if (s->n + n + 1 > s->cap) {
        size_t c = s->cap ? s->cap : 64;
        while (c < s->n + n + 1) c *= 2;
        s->p = tdy13_realloc(s->p, c);
        s->cap = c;
    }
    memcpy(s->p + s->n, p, n);
    s->n += n;
    s->p[s->n] = 0;
}
void tdy13_s_puts(tdy13_str *s, const char *p) { tdy13_s_put(s, p, strlen(p)); }
void tdy13_s_putc(tdy13_str *s, int c) { char ch = (char)c; tdy13_s_put(s, &ch, 1); }
void tdy13_s_utf8(tdy13_str *s, unsigned cp) {
    char b[4];
    if (cp < 0x80) { b[0] = (char)cp; tdy13_s_put(s, b, 1); }
    else if (cp < 0x800) { b[0] = (char)(0xC0 | cp >> 6); b[1] = (char)(0x80 | (cp & 63)); tdy13_s_put(s, b, 2); }
    else if (cp < 0x10000) {
        b[0] = (char)(0xE0 | cp >> 12); b[1] = (char)(0x80 | (cp >> 6 & 63)); b[2] = (char)(0x80 | (cp & 63));
        tdy13_s_put(s, b, 3);
    } else {
        b[0] = (char)(0xF0 | cp >> 18); b[1] = (char)(0x80 | (cp >> 12 & 63)); b[2] = (char)(0x80 | (cp >> 6 & 63));
        b[3] = (char)(0x80 | (cp & 63));
        tdy13_s_put(s, b, 4);
    }
}
void tdy13_s_free(tdy13_str *s) { tdy13_free(s->p); s->p = 0; s->n = s->cap = 0; }
int tdy13_utf8_dec(const char *p, size_t n, unsigned *cp) {
    const unsigned char *u = (const unsigned char *)p;
    if (!n) { *cp = 0; return 1; }
    if (u[0] < 0x80) { *cp = u[0]; return 1; }
    int k = u[0] >= 0xF0 ? 4 : u[0] >= 0xE0 ? 3 : u[0] >= 0xC0 ? 2 : 0;
    if (!k || (size_t)k > n) { *cp = 0xFFFD; return 1; }
    unsigned c = u[0] & (0x3F >> (k - 1));
    for (int i = 1; i < k; i++) {
        if ((u[i] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        c = c << 6 | (u[i] & 63);
    }
    *cp = c;
    return k;
}

/* ================================================================ buffers (buffio.h) */
void tidyBufInit(TidyBuffer *buf) { if (buf) memset(buf, 0, sizeof *buf); }
void tidyBufCheckAlloc(TidyBuffer *buf, uint allocSize, uint chunkSize) {
    if (!buf || allocSize <= buf->allocated) return;
    if (!chunkSize) chunkSize = 256;
    uint a = buf->allocated ? buf->allocated : chunkSize;
    while (a < allocSize) a *= 2;
    byte *bp = tdy13_realloc(buf->bp, a);
    memset(bp + buf->allocated, 0, a - buf->allocated);
    buf->bp = bp;
    buf->allocated = a;
}
void tidyBufAlloc(TidyBuffer *buf, uint allocSize) {
    if (!buf) return;
    tidyBufInit(buf);
    tidyBufCheckAlloc(buf, allocSize, 0);
    buf->next = 0;
}
void tidyBufFree(TidyBuffer *buf) { if (buf) { tdy13_free(buf->bp); tidyBufInit(buf); } }
void tidyBufClear(TidyBuffer *buf) {
    if (!buf) return;
    if (buf->bp) memset(buf->bp, 0, buf->allocated);
    buf->size = buf->next = 0;
}
void tidyBufAttach(TidyBuffer *buf, byte *bp, uint size) {
    if (!buf) return;
    buf->bp = bp;
    buf->size = buf->allocated = size;
    buf->next = 0;
}
void tidyBufDetach(TidyBuffer *buf) { tidyBufInit(buf); }
void tidyBufAppend(TidyBuffer *buf, void *vp, uint size) {
    if (!buf || !vp || !size) return;
    tidyBufCheckAlloc(buf, buf->size + size + 1, 0);
    memcpy(buf->bp + buf->size, vp, size);
    buf->size += size;
    buf->bp[buf->size] = 0;              /* o conteúdo fica terminado em NUL, como no Tidy */
}
void tidyBufPutByte(TidyBuffer *buf, byte bv) { tidyBufAppend(buf, &bv, 1); }
int tidyBufPopByte(TidyBuffer *buf) {
    if (!buf || !buf->size) return -1;
    int b = buf->bp[--buf->size];
    buf->bp[buf->size] = 0;
    if (buf->next > buf->size) buf->next = buf->size;
    return b;
}
int tidyBufGetByte(TidyBuffer *buf) {
    if (!buf || buf->next >= buf->size) return (int)EndOfStream;
    return buf->bp[buf->next++];
}
Bool tidyBufEndOfInput(TidyBuffer *buf) { return !buf || buf->next >= buf->size ? yes : no; }
void tidyBufUngetByte(TidyBuffer *buf, byte bv) {
    if (buf && buf->next > 0) { buf->next--; buf->bp[buf->next] = bv; }
}
static int buf_get(void *d) { return tidyBufGetByte(d); }
static void buf_unget(void *d, byte b) { tidyBufUngetByte(d, b); }
static Bool buf_eof(void *d) { return tidyBufEndOfInput(d); }
static void buf_put(void *d, byte b) { tidyBufPutByte(d, b); }
void tidyInitInputBuffer(TidyInputSource *inp, TidyBuffer *buf) { tidyInitSource(inp, buf, buf_get, buf_unget, buf_eof); }
void tidyInitOutputBuffer(TidyOutputSink *outp, TidyBuffer *buf) { tidyInitSink(outp, buf, buf_put); }

/* ================================================================ fontes e destinos */
Bool tidyInitSource(TidyInputSource *source, void *srcData, TidyGetByteFunc gbFunc, TidyUngetByteFunc ugbFunc,
                    TidyEOFFunc endFunc) {
    if (!source || !gbFunc || !ugbFunc || !endFunc) return no;
    source->sourceData = srcData;
    source->getByte = gbFunc;
    source->ungetByte = ugbFunc;
    source->eof = endFunc;
    return yes;
}
uint tidyGetByte(TidyInputSource *source) { return (uint)source->getByte(source->sourceData); }
void tidyUngetByte(TidyInputSource *source, uint byteValue) { source->ungetByte(source->sourceData, (byte)byteValue); }
Bool tidyIsEOF(TidyInputSource *source) { return source->eof(source->sourceData); }
Bool tidyInitSink(TidyOutputSink *sink, void *snkData, TidyPutByteFunc pbFunc) {
    if (!sink || !pbFunc) return no;
    sink->sinkData = snkData;
    sink->putByte = pbFunc;
    return yes;
}
void tidyPutByte(TidyOutputSink *sink, uint byteValue) { sink->putByte(sink->sinkData, (byte)byteValue); }

typedef struct { FILE *f; int volta[8]; int nvolta; int fim; } fonte_arq;
static int arq_get(void *d) {
    fonte_arq *a = d;
    if (a->nvolta) return a->volta[--a->nvolta];
    unsigned char c;
    if (a->fim || fread(&c, 1, 1, a->f) != 1) { a->fim = 1; return (int)EndOfStream; }
    return c;
}
static void arq_unget(void *d, byte b) { fonte_arq *a = d; if (a->nvolta < 8) a->volta[a->nvolta++] = b; }
static Bool arq_eof(void *d) {
    fonte_arq *a = d;
    if (a->nvolta) return no;
    int c = arq_get(a);
    if (c == (int)EndOfStream) return yes;
    arq_unget(a, (byte)c);
    return no;
}
static void arq_put(void *d, byte b) { fwrite(&b, 1, 1, (FILE *)d); }

/* ================================================================ relatório */
void tdy13_put_err(tdy13_doc *d, const char *p, size_t n) {
    if (d->errbuf) tidyBufAppend(d->errbuf, (void *)p, (uint)n);
    else if (d->err.putByte) for (size_t i = 0; i < n; i++) d->err.putByte(d->err.sinkData, (byte)p[i]);
    else fwrite(p, 1, n, d->errfile ? d->errfile : T13_STDERR);
}
static void put_nl(tdy13_doc *d) {
    ulong nl = cfg(d, TidyNewline);
    tdy13_put_err(d, nl == TidyCRLF ? "\r\n" : nl == TidyCR ? "\r" : "\n", nl == TidyCRLF ? 2 : 1);
}
void tdy13_msg(tdy13_doc *d, const char *fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    for (char *p = b, *q; *p; p = q) {      /* os \n do texto viram o fim de linha configurado */
        q = strchr(p, '\n');
        if (!q) { tdy13_put_err(d, p, strlen(p)); break; }
        tdy13_put_err(d, p, (size_t)(q - p));
        put_nl(d);
        q++;
    }
}
static const char *nome_nivel(TidyReportLevel n) {
    switch (n) {
    case TidyInfo: return "Info";
    case TidyWarning: return "Warning";
    case TidyConfig: return "Config";
    case TidyAccess: return "Access";
    case TidyError: return "Error";
    case TidyBadDocument: return "Document";
    default: return "panic";
    }
}
void tdy13_relata(tdy13_doc *d, TidyReportLevel nivel, uint linha, uint coluna, const char *fmt, ...) {
    char msg[1024], pre[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    int mostra = 1;
    switch (nivel) {
    case TidyWarning: d->avisos++; mostra = cfg(d, TidyShowWarnings) && d->erros < cfg(d, TidyShowErrors); break;
    case TidyAccess: d->avisos_acesso++; mostra = cfg(d, TidyShowWarnings) && d->erros < cfg(d, TidyShowErrors); break;
    case TidyConfig: d->erros_config++; break;
    case TidyError: case TidyBadDocument: case TidyFatal:
        d->erros++;
        mostra = d->mostrados_erros < cfg(d, TidyShowErrors);
        if (mostra) d->mostrados_erros++;
        break;
    default: d->infos++; mostra = d->erros < cfg(d, TidyShowErrors); break;
    }
    if (d->filtro && !d->filtro((TidyDoc)d, nivel, linha, coluna, msg)) return;
    if (!mostra) {
        if ((nivel == TidyWarning || nivel == TidyAccess) && !cfg(d, TidyShowWarnings)) d->ocultos++;
        return;
    }
    pre[0] = 0;
    if (linha > 0 && nivel != TidyConfig) {
        if (cfg(d, TidyEmacs) && cfgs(d, TidyEmacsFile))
            snprintf(pre, sizeof pre, "%s:%u:%u: ", cfgs(d, TidyEmacsFile), linha, coluna);
        else snprintf(pre, sizeof pre, "line %u column %u - ", linha, coluna);
    }
    tdy13_put_err(d, pre, strlen(pre));
    tdy13_msg(d, "%s: %s\n", nome_nivel(nivel), msg);
}

/* ================================================================ documento */
static void opcao_padrao(tdy13_doc *d, int id) {
    const tdy13_opcao *o = &tdy13_opcoes[id];
    if (o->tipo == TidyString) { tdy13_free(d->val[id].s); d->val[id].s = 0; }
    else d->val[id].n = o->padrao;
}
static void decl_libera(tdy13_doc *d) {
    while (d->decl) { tdy13_decl *x = d->decl; d->decl = x->prox; tdy13_free(x->nome); tdy13_free(x); }
}
TidyDoc tidyCreate(void) {
    tdy13_doc *d = tdy13_malloc(sizeof *d);
    memset(d, 0, sizeof *d);
    for (int i = 0; i < N_TIDY_OPTIONS; i++) opcao_padrao(d, i);
    return (TidyDoc)d;
}
static void arvore_libera(tdy13_doc *d) {
    if (d->raiz) tdy13_no_libera(d->raiz);
    d->raiz = 0;
    tdy13_free(d->fpi_dado);
    d->fpi_dado = 0;
}
void tidyRelease(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d) return;
    arvore_libera(d);
    for (int i = 0; i < N_TIDY_OPTIONS; i++)
        if (tdy13_opcoes[i].tipo == TidyString) { tdy13_free(d->val[i].s); if (d->tem_snap) tdy13_free(d->snap[i].s); }
    decl_libera(d);
    if (d->errfile) fclose(d->errfile);
    tdy13_free(d);
}
void tidySetAppData(TidyDoc tdoc, void *appData) { if (tdoc) DOC(tdoc)->app = appData; }
void *tidyGetAppData(TidyDoc tdoc) { return tdoc ? DOC(tdoc)->app : 0; }
const char *tdy13_marca(void) { return "31 October 2006 - mOS"; }
ctmbstr tidyReleaseDate(void) { return tdy13_marca(); }
int tdy13_status(tdy13_doc *d) {
    if (d->status_es < 0) return d->status_es;
    return d->erros ? 2 : d->avisos || d->avisos_acesso ? 1 : 0;
}
int tidyStatus(TidyDoc tdoc) { return tdoc ? tdy13_status(DOC(tdoc)) : -T13_EINVAL; }
/* "Detected HTML version: 0, 2, 3 or 4" (tidy.h): pelo doctype da entrada; sem ele, pelo que o conteúdo admite */
int tidyDetectedHtmlVersion(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d || !d->raiz) return 0;
    unsigned v = d->doctype_dado ? d->doctype_dado : d->versoes;
    if (!d->doctype_dado && (v & V_H32)) return 3;      /* a mesma preferência do "looks like" */
    if (v & V_HTML4) return 4;
    if (v & V_H32) return 3;
    if (v & V_H20) return 2;
    return 0;
}
Bool tidyDetectedXhtml(TidyDoc tdoc) { return tdoc && DOC(tdoc)->xhtml_entrada ? yes : no; }
Bool tidyDetectedGenericXml(TidyDoc tdoc) { return tdoc && DOC(tdoc)->xml_entrada ? yes : no; }
uint tidyErrorCount(TidyDoc tdoc) { return tdoc ? DOC(tdoc)->erros : 0; }
uint tidyWarningCount(TidyDoc tdoc) { return tdoc ? DOC(tdoc)->avisos : 0; }
uint tidyAccessWarningCount(TidyDoc tdoc) { return tdoc ? DOC(tdoc)->avisos_acesso : 0; }
uint tidyConfigErrorCount(TidyDoc tdoc) { return tdoc ? DOC(tdoc)->erros_config : 0; }

/* ================================================================ opções */
static int id_ok(int id) { return id > TidyUnknownOption && id < N_TIDY_OPTIONS; }
TidyOptionId tidyOptGetIdForName(ctmbstr optnam) {
    if (optnam)
        for (int i = 1; i < N_TIDY_OPTIONS; i++) if (!tdy13_casecmp(optnam, tdy13_opcoes[i].nome)) return (TidyOptionId)i;
    return N_TIDY_OPTIONS;
}
TidyIterator tidyGetOptionList(TidyDoc tdoc) { return tdoc ? (TidyIterator)(size_t)1 : 0; }
TidyOption tidyGetNextOption(TidyDoc tdoc, TidyIterator *pos) {
    size_t i = pos ? (size_t)*pos : 0;
    if (!tdoc || !i || i >= N_TIDY_OPTIONS) { if (pos) *pos = 0; return 0; }
    *pos = i + 1 < N_TIDY_OPTIONS ? (TidyIterator)(i + 1) : 0;
    return (TidyOption)&tdy13_opcoes[i];
}
TidyOption tidyGetOption(TidyDoc tdoc, TidyOptionId optId) {
    return tdoc && id_ok(optId) ? (TidyOption)&tdy13_opcoes[optId] : 0;
}
TidyOption tidyGetOptionByName(TidyDoc tdoc, ctmbstr optnam) { return tidyGetOption(tdoc, tidyOptGetIdForName(optnam)); }
#define OPT(o) ((const tdy13_opcao *)(o))
TidyOptionId tidyOptGetId(TidyOption opt) { return opt ? (TidyOptionId)OPT(opt)->id : N_TIDY_OPTIONS; }
ctmbstr tidyOptGetName(TidyOption opt) { return opt ? OPT(opt)->nome : 0; }
TidyOptionType tidyOptGetType(TidyOption opt) { return opt ? (TidyOptionType)OPT(opt)->tipo : (TidyOptionType)-1; }
Bool tidyOptIsReadOnly(TidyOption opt) { return !opt || OPT(opt)->somente_leitura ? yes : no; }
TidyConfigCategory tidyOptGetCategory(TidyOption opt) {
    return opt ? (TidyConfigCategory)OPT(opt)->categoria : (TidyConfigCategory)-1;
}
/* as opções string do Tidy não têm valor padrão (NULL); o das numéricas sai em tidyOptGetDefaultInt */
ctmbstr tidyOptGetDefault(TidyOption opt) { return opt && OPT(opt)->tipo == TidyString ? tdy13_padrao_str(OPT(opt)->id) : 0; }
ulong tidyOptGetDefaultInt(TidyOption opt) {
    if (!opt) return ~0ul;
    return OPT(opt)->tipo == TidyString ? (ulong)~0u : OPT(opt)->padrao;
}
Bool tidyOptGetDefaultBool(TidyOption opt) { return opt && OPT(opt)->tipo != TidyString && OPT(opt)->padrao ? yes : no; }
TidyIterator tidyOptGetPickList(TidyOption opt) {
    return opt && OPT(opt)->escolhas ? (TidyIterator)(size_t)1 : 0;
}
ctmbstr tidyOptGetNextPick(TidyOption opt, TidyIterator *pos) {
    size_t i = pos ? (size_t)*pos : 0;
    if (!opt || !OPT(opt)->escolhas || !i) { if (pos) *pos = 0; return 0; }
    const char *s = OPT(opt)->escolhas[i - 1];
    *pos = s && OPT(opt)->escolhas[i] ? (TidyIterator)(i + 1) : 0;
    return s;
}
ctmbstr tidyOptGetEncName(TidyDoc tdoc, TidyOptionId optId) {
    if (!tdoc) return 0;
    if (optId != TidyCharEncoding && optId != TidyInCharEncoding && optId != TidyOutCharEncoding) return "unknown";
    ulong e = cfg(DOC(tdoc), optId);
    return e < E_N ? tdy13_nomes_enc[e] : "unknown";
}
ctmbstr tidyOptGetCurrPick(TidyDoc tdoc, TidyOptionId optId) {
    if (!tdoc || !id_ok(optId)) return 0;
    const tdy13_opcao *o = &tdy13_opcoes[optId];
    if (!o->escolhas) return 0;
    ulong v = optId == TidyDoctype ? cfg(DOC(tdoc), TidyDoctypeMode) : cfg(DOC(tdoc), optId);
    for (ulong i = 0; o->escolhas[i]; i++) if (i == v) return o->escolhas[i];
    return 0;
}

static void poe_string(tdy13_doc *d, int id, const char *s) {
    tdy13_free(d->val[id].s);
    d->val[id].s = s && *s ? tdy13_strdup(s) : 0;
}
static int le_bool(const char *v, ulong *out) {
    /* como o tidy: vale a primeira letra (y/t/1 ou n/f/0) */
    while (isspace((unsigned char)*v)) v++;
    int c = tolower((unsigned char)*v);
    if (c == 'y' || c == 't' || c == '1') { *out = 1; return 1; }
    if (c == 'n' || c == 'f' || c == '0') { *out = 0; return 1; }
    return 0;
}
static int le_num(const char *v, ulong *out) {
    ulong n = 0;
    if (!isdigit((unsigned char)*v)) return 0;
    while (isdigit((unsigned char)*v)) n = n * 10 + (ulong)(*v++ - '0');
    while (isspace((unsigned char)*v)) v++;
    if (*v) return 0;
    *out = n;
    return 1;
}
/* new-*-tags: declara as etiquetas da lista (vírgulas ou espaços) com o modelo do tipo da opção */
static void declara_etiquetas(tdy13_doc *d, int id, const char *v) {
    tdy13_str lista = {0};
    for (const char *p = v; *p;) {
        while (*p == ',' || isspace((unsigned char)*p)) p++;
        const char *q = p;
        while (*q && *q != ',' && !isspace((unsigned char)*q)) q++;
        if (q > p) {
            tdy13_decl *x = tdy13_malloc(sizeof *x);
            x->nome = tdy13_strndup(p, (size_t)(q - p));
            for (char *c = x->nome; *c; c++) *c = (char)tolower((unsigned char)*c);
            x->opt = id;
            x->prox = 0;
            tdy13_decl **pp = &d->decl;
            while (*pp) pp = &(*pp)->prox;
            *pp = x;
            if (lista.n) tdy13_s_puts(&lista, ", ");
            tdy13_s_puts(&lista, x->nome);
        }
        p = q;
    }
    /* o valor da opção junta as declarações anteriores do mesmo tipo */
    tdy13_str tudo = {0};
    for (tdy13_decl *x = d->decl; x; x = x->prox)
        if (x->opt == id) { if (tudo.n) tdy13_s_puts(&tudo, ", "); tdy13_s_puts(&tudo, x->nome); }
    poe_string(d, id, tudo.p);
    tdy13_s_free(&tudo);
    tdy13_s_free(&lista);
}
static int aplica_enc(tdy13_doc *d, int id, int e) {
    if (id == TidyCharEncoding) {
        d->val[TidyCharEncoding].n = (ulong)e;
        d->val[TidyInCharEncoding].n = (ulong)(e == E_ASCII ? E_LATIN1 : e);
        d->val[TidyOutCharEncoding].n = (ulong)e;
    } else d->val[id].n = (ulong)e;
    return 1;
}
/* interpreta o valor pelo tipo da opção; 1 aceitou */
static int parse_valor(tdy13_doc *d, int id, const char *v) {
    ulong n;
    const tdy13_opcao *o = &tdy13_opcoes[id];
    if (!v) v = "";
    while (isspace((unsigned char)*v)) v++;
    char limpo[1024];
    snprintf(limpo, sizeof limpo, "%s", v);
    for (size_t k = strlen(limpo); k && isspace((unsigned char)limpo[k - 1]); k--) limpo[k - 1] = 0;
    v = limpo;
    switch (id) {
    case TidyCharEncoding: case TidyInCharEncoding: case TidyOutCharEncoding: {
        int e = tdy13_enc_por_nome(v);
        return e >= 0 && aplica_enc(d, id, e);
    }
    case TidyNewline:
        if (!tdy13_casecmp(v, "lf")) n = TidyLF;
        else if (!tdy13_casecmp(v, "crlf")) n = TidyCRLF;
        else if (!tdy13_casecmp(v, "cr")) n = TidyCR;
        else return 0;
        d->val[id].n = n;
        return 1;
    case TidyDoctype: {
        if (*v == '"' || *v == '\'') {
            char q = *v++;
            const char *f = strchr(v, q);
            size_t k = f ? (size_t)(f - v) : strlen(v);
            tdy13_free(d->val[id].s);
            d->val[id].s = tdy13_strndup(v, k);
            d->val[TidyDoctypeMode].n = TidyDoctypeUser;
            return 1;
        }
        static const char *const m[] = {"omit", "auto", "strict", "loose", "user"};
        for (int i = 0; i < 5; i++)
            if (!tdy13_casecmp(v, m[i]) || (i == 3 && !tdy13_casecmp(v, "transitional"))) {
                if (i == TidyDoctypeUser) return 0;            /* "user" pede o identificador entre aspas */
                d->val[TidyDoctypeMode].n = (ulong)i;
                poe_string(d, id, 0);
                return 1;
            }
        return 0;
    }
    case TidyDuplicateAttrs:
        if (!tdy13_casecmp(v, "keep-first")) n = TidyKeepFirst;
        else if (!tdy13_casecmp(v, "keep-last")) n = TidyKeepLast;
        else return 0;
        d->val[id].n = n;
        return 1;
    case TidyInlineTags: case TidyBlockTags: case TidyEmptyTags: case TidyPreTags:
        declara_etiquetas(d, id, v);
        return 1;
    case TidyAccessibilityCheckLevel:
        if (!isdigit((unsigned char)*v) || *v > '3') return 0;
        d->val[id].n = (ulong)(*v - '0');
        return 1;
    case TidyIndentContent: case TidyMergeDivs: case TidyOutputBOM:
        if (!tdy13_casecmp(v, "auto")) n = TidyAutoState;
        else if (!le_bool(v, &n)) return 0;
        d->val[id].n = n;
        return 1;
    }
    switch (o->tipo) {
    case TidyBoolean: if (!le_bool(v, &n)) return 0; d->val[id].n = n; return 1;
    case TidyInteger: if (!le_num(v, &n)) return 0; d->val[id].n = n; return 1;
    default: poe_string(d, id, v); return 1;
    }
}
Bool tidyOptSetValue(TidyDoc tdoc, TidyOptionId optId, ctmbstr val) {
    if (!tdoc || !id_ok(optId)) return no;
    if (parse_valor(DOC(tdoc), optId, val)) return yes;
    tdy13_relata(DOC(tdoc), TidyConfig, 0, 0, "missing or malformed argument for option: %s", tdy13_opcoes[optId].nome);
    return no;
}
Bool tidyOptParseValue(TidyDoc tdoc, ctmbstr optnam, ctmbstr val) {
    if (!tdoc || !optnam) return no;
    TidyOptionId id = tidyOptGetIdForName(optnam);
    if (id == N_TIDY_OPTIONS) {
        if (DOC(tdoc)->optcb && DOC(tdoc)->optcb(optnam, val)) return yes;
        tdy13_relata(DOC(tdoc), TidyConfig, 0, 0, "unknown option: %s", optnam);
        return no;
    }
    return tidyOptSetValue(tdoc, id, val);
}
ctmbstr tidyOptGetValue(TidyDoc tdoc, TidyOptionId optId) {
    static char num[32];
    if (!tdoc || !id_ok(optId)) return 0;
    tdy13_doc *d = DOC(tdoc);
    const tdy13_opcao *o = &tdy13_opcoes[optId];
    if (o->tipo == TidyString) {
        if (optId == TidyDoctype && !d->val[optId].s) return 0;
        return d->val[optId].s;
    }
    if (o->escolhas) return tidyOptGetCurrPick(tdoc, optId);
    snprintf(num, sizeof num, "%lu", d->val[optId].n);
    return num;
}
ulong tidyOptGetInt(TidyDoc tdoc, TidyOptionId optId) {
    if (!tdoc || !id_ok(optId) || tdy13_opcoes[optId].tipo == TidyString) return 0;
    return DOC(tdoc)->val[optId].n;
}
Bool tidyOptSetInt(TidyDoc tdoc, TidyOptionId optId, ulong val) {
    if (!tdoc || !id_ok(optId) || tdy13_opcoes[optId].tipo == TidyString) return no;
    if (optId == TidyCharEncoding && val < E_N) { aplica_enc(DOC(tdoc), optId, (int)val); return yes; }
    DOC(tdoc)->val[optId].n = val;
    return yes;
}
Bool tidyOptGetBool(TidyDoc tdoc, TidyOptionId optId) {
    if (!tdoc || !id_ok(optId) || tdy13_opcoes[optId].tipo == TidyString) return no;
    return DOC(tdoc)->val[optId].n ? yes : no;
}
Bool tidyOptSetBool(TidyDoc tdoc, TidyOptionId optId, Bool val) {
    if (!tdoc || !id_ok(optId) || tdy13_opcoes[optId].tipo == TidyString) return no;
    DOC(tdoc)->val[optId].n = val ? 1 : 0;
    return yes;
}
Bool tidyOptResetToDefault(TidyDoc tdoc, TidyOptionId opt) {
    if (!tdoc || !id_ok(opt)) return no;
    opcao_padrao(DOC(tdoc), opt);
    if (opt >= TidyInlineTags && opt <= TidyPreTags) {
        tdy13_decl **pp = &DOC(tdoc)->decl;
        while (*pp) {
            tdy13_decl *x = *pp;
            if (x->opt == (int)opt) { *pp = x->prox; tdy13_free(x->nome); tdy13_free(x); }
            else pp = &x->prox;
        }
    }
    return yes;
}
Bool tidyOptResetAllToDefault(TidyDoc tdoc) {
    if (!tdoc) return no;
    for (int i = 1; i < N_TIDY_OPTIONS; i++) opcao_padrao(DOC(tdoc), i);
    decl_libera(DOC(tdoc));
    return yes;
}
static int iguais(const tdy13_valor *a, const tdy13_valor *b, int i) {
    if (tdy13_opcoes[i].tipo != TidyString) return a[i].n == b[i].n;
    if (!a[i].s || !b[i].s) return a[i].s == b[i].s;
    return !strcmp(a[i].s, b[i].s);
}
Bool tidyOptSnapshot(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d) return no;
    for (int i = 0; i < N_TIDY_OPTIONS; i++) {
        if (tdy13_opcoes[i].tipo == TidyString) {
            if (d->tem_snap) tdy13_free(d->snap[i].s);
            d->snap[i].s = tdy13_strdup(d->val[i].s);
        } else d->snap[i].n = d->val[i].n;
    }
    d->tem_snap = 1;
    return yes;
}
Bool tidyOptResetToSnapshot(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d) return no;
    if (!d->tem_snap) return tidyOptResetAllToDefault(tdoc);
    for (int i = 0; i < N_TIDY_OPTIONS; i++) {
        if (tdy13_opcoes[i].tipo == TidyString) poe_string(d, i, d->snap[i].s);
        else d->val[i].n = d->snap[i].n;
    }
    return yes;
}
Bool tidyOptDiffThanDefault(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d) return no;
    for (int i = 1; i < N_TIDY_OPTIONS; i++) {
        const tdy13_opcao *o = &tdy13_opcoes[i];
        if (o->tipo == TidyString ? d->val[i].s != 0 : d->val[i].n != o->padrao) return yes;
    }
    return no;
}
Bool tidyOptDiffThanSnapshot(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d) return no;
    if (!d->tem_snap) return tidyOptDiffThanDefault(tdoc);
    for (int i = 1; i < N_TIDY_OPTIONS; i++) if (!iguais(d->val, d->snap, i)) return yes;
    return no;
}
Bool tidyOptCopyConfig(TidyDoc tdocTo, TidyDoc tdocFrom) {
    tdy13_doc *a = DOC(tdocTo), *b = DOC(tdocFrom);
    if (!a || !b) return no;
    if (a == b) return yes;
    for (int i = 0; i < N_TIDY_OPTIONS; i++) {
        if (tdy13_opcoes[i].tipo == TidyString) poe_string(a, i, b->val[i].s);
        else a->val[i].n = b->val[i].n;
    }
    decl_libera(a);
    tdy13_decl **pp = &a->decl;
    for (tdy13_decl *x = b->decl; x; x = x->prox) {
        tdy13_decl *y = tdy13_malloc(sizeof *y);
        y->nome = tdy13_strdup(x->nome);
        y->opt = x->opt;
        y->prox = 0;
        *pp = y;
        pp = &y->prox;
    }
    return yes;
}
TidyIterator tidyOptGetDeclTagList(TidyDoc tdoc) { return tdoc ? (TidyIterator)DOC(tdoc)->decl : 0; }
ctmbstr tidyOptGetNextDeclTag(TidyDoc tdoc, TidyOptionId optId, TidyIterator *iter) {
    if (!tdoc || !iter) return 0;
    tdy13_decl *x = (tdy13_decl *)*iter;
    while (x && x->opt != (int)optId) x = x->prox;
    if (!x) { *iter = 0; return 0; }
    tdy13_decl *p = x->prox;
    while (p && p->opt != (int)optId) p = p->prox;
    *iter = (TidyIterator)p;
    return x->nome;
}
ctmbstr tidyOptGetDoc(TidyDoc tdoc, TidyOption opt) { return opt ? OPT(opt)->doc : 0; }
TidyIterator tidyOptGetDocLinksList(TidyDoc tdoc, TidyOption opt) {
    return opt && OPT(opt)->ligadas ? (TidyIterator)OPT(opt)->ligadas : 0;
}
TidyOption tidyOptGetNextDocLinks(TidyDoc tdoc, TidyIterator *pos) {
    if (!pos || !*pos) return 0;
    const int *p = (const int *)*pos;
    if (*p < 0) { *pos = 0; return 0; }
    TidyOption o = (TidyOption)&tdy13_opcoes[*p];
    *pos = p[1] >= 0 ? (TidyIterator)(p + 1) : 0;
    return o;
}
Bool tidySetOptionCallback(TidyDoc tdoc, TidyOptCallback pOptCallback) {
    if (!tdoc) return no;
    DOC(tdoc)->optcb = pOptCallback;
    return yes;
}

/* ---- codificação */
static int set_enc(TidyDoc tdoc, ctmbstr encnam, int id) {
    if (!tdoc) return -T13_EINVAL;
    int e = tdy13_enc_por_nome(encnam);
    if (e < 0) {
        tdy13_relata(DOC(tdoc), TidyConfig, 0, 0, "missing or malformed argument for option: %s", tdy13_opcoes[id].nome);
        return -T13_EINVAL;
    }
    aplica_enc(DOC(tdoc), id, e);
    return 0;
}
int tidySetCharEncoding(TidyDoc tdoc, ctmbstr encnam) { return set_enc(tdoc, encnam, TidyCharEncoding); }
int tidySetInCharEncoding(TidyDoc tdoc, ctmbstr encnam) { return set_enc(tdoc, encnam, TidyInCharEncoding); }
int tidySetOutCharEncoding(TidyDoc tdoc, ctmbstr encnam) { return set_enc(tdoc, encnam, TidyOutCharEncoding); }

/* ---- arquivo de configuração: "nome: valor", continuação com espaço no início da linha, # e // comentam */
static int config_texto(tdy13_doc *d, const char *t, size_t n) {
    uint antes = d->erros_config;
    size_t i = 0;
    while (i < n) {
        size_t a = i;
        while (i < n && t[i] != '\n' && t[i] != '\r') i++;
        size_t b = i;
        while (i < n && (t[i] == '\n' || t[i] == '\r')) i++;
        while (a < b && isspace((unsigned char)t[a])) a++;
        if (a == b || t[a] == '#' || (t[a] == '/' && a + 1 < b && t[a + 1] == '/')) continue;
        size_t c = a;
        while (c < b && t[c] != ':' && t[c] != '=' && !isspace((unsigned char)t[c])) c++;
        char nome[128];
        snprintf(nome, sizeof nome, "%.*s", (int)(c - a), t + a);
        while (c < b && isspace((unsigned char)t[c])) c++;
        if (c < b && (t[c] == ':' || t[c] == '=')) c++;
        tdy13_str val = {0};
        tdy13_s_put(&val, t + c, b - c);
        while (i < n && (t[i] == ' ' || t[i] == '\t')) {        /* linhas de continuação */
            size_t a2 = i, b2;
            while (i < n && t[i] != '\n' && t[i] != '\r') i++;
            b2 = i;
            while (i < n && (t[i] == '\n' || t[i] == '\r')) i++;
            while (a2 < b2 && isspace((unsigned char)t[a2])) a2++;
            if (a2 < b2) {
                if (val.n && val.p[val.n - 1] != ',') tdy13_s_putc(&val, ' ');
                else if (val.n) tdy13_s_putc(&val, ' ');
                tdy13_s_put(&val, t + a2, b2 - a2);
            }
        }
        tidyOptParseValue((TidyDoc)d, nome, val.p ? val.p : "");
        tdy13_s_free(&val);
    }
    return d->erros_config > antes ? 1 : 0;
}
static int le_arquivo(const char *nome, tdy13_str *out) {
    FILE *f = fopen(nome, "rb");
    if (!f) return -1;
    char b[4096];
    size_t k;
    while ((k = fread(b, 1, sizeof b, f)) > 0) tdy13_s_put(out, b, k);
    fclose(f);
    if (!out->p) tdy13_s_put(out, "", 0);
    return 0;
}
static char *expande_til(const char *nome) {
    if (nome && nome[0] == '~' && nome[1] == '/') {
        const char *h = getenv("HOME");
        if (h) {
            tdy13_str s = {0};
            tdy13_s_puts(&s, h);
            tdy13_s_puts(&s, nome + 1);
            return s.p;
        }
    }
    return tdy13_strdup(nome);
}
int tidyLoadConfig(TidyDoc tdoc, ctmbstr configFile) {
    if (!tdoc || !configFile) return -T13_EINVAL;
    tdy13_str s = {0};
    char *nome = expande_til(configFile);
    int r = le_arquivo(nome, &s);
    tdy13_free(nome);
    if (r < 0) {
        tdy13_relata(DOC(tdoc), TidyConfig, 0, 0, "Can't open \"%s\"\n", configFile);
        return -1;
    }
    r = config_texto(DOC(tdoc), s.p, s.n);
    tdy13_s_free(&s);
    return r;
}
int tidyLoadConfigEnc(TidyDoc tdoc, ctmbstr configFile, ctmbstr charenc) {
    if (charenc && tdy13_enc_por_nome(charenc) < 0) return -T13_EINVAL;
    return tidyLoadConfig(tdoc, configFile);       /* os nomes e valores das opções são ASCII em toda codificação */
}
Bool tidyFileExists(ctmbstr filename) {
    if (!filename) return no;
    char *nome = expande_til(filename);
    FILE *f = fopen(nome, "rb");
    tdy13_free(nome);
    if (!f) return no;
    fclose(f);
    return yes;
}
static void grava_opcoes(tdy13_doc *d, void (*put)(void *, const char *, size_t), void *ctx) {
    char linha[1200];
    for (int i = 1; i < N_TIDY_OPTIONS; i++) {
        const tdy13_opcao *o = &tdy13_opcoes[i];
        if (o->somente_leitura) continue;
        const char *v;
        if (o->tipo == TidyString) {
            if (i == TidyDoctype) {
                if (d->val[TidyDoctypeMode].n == TidyDoctypeUser && d->val[i].s)
                    snprintf(linha, sizeof linha, "%s: \"%s\"\n", o->nome, d->val[i].s);
                else if (d->val[TidyDoctypeMode].n != o->padrao && d->val[TidyDoctypeMode].n != TidyDoctypeAuto)
                    snprintf(linha, sizeof linha, "%s: %s\n", o->nome, tidyOptGetCurrPick((TidyDoc)d, TidyDoctype));
                else continue;
                put(ctx, linha, strlen(linha));
                continue;
            }
            if (!d->val[i].s) continue;
            v = d->val[i].s;
        } else {
            if (d->val[i].n == o->padrao) continue;
            v = tidyOptGetValue((TidyDoc)d, (TidyOptionId)i);
        }
        snprintf(linha, sizeof linha, "%s: %s\n", o->nome, v ? v : "");
        put(ctx, linha, strlen(linha));
    }
}
static void put_arq(void *f, const char *p, size_t n) { fwrite(p, 1, n, (FILE *)f); }
static void put_sink(void *s, const char *p, size_t n) {
    for (size_t i = 0; i < n; i++) ((TidyOutputSink *)s)->putByte(((TidyOutputSink *)s)->sinkData, (byte)p[i]);
}
int tidyOptSaveFile(TidyDoc tdoc, ctmbstr cfgfil) {
    if (!tdoc || !cfgfil) return -T13_EINVAL;
    FILE *f = fopen(cfgfil, "wb");
    if (!f) return -T13_ERRNO;
    grava_opcoes(DOC(tdoc), put_arq, f);
    fclose(f);
    return 0;
}
int tidyOptSaveSink(TidyDoc tdoc, TidyOutputSink *sink) {
    if (!tdoc || !sink || !sink->putByte) return -T13_EINVAL;
    grava_opcoes(DOC(tdoc), put_sink, sink);
    return 0;
}

/* ---- destino das mensagens */
Bool tidySetReportFilter(TidyDoc tdoc, TidyReportFilter filtCallback) {
    if (!tdoc) return no;
    DOC(tdoc)->filtro = filtCallback;
    return yes;
}
FILE *tidySetErrorFile(TidyDoc tdoc, ctmbstr errfilnam) {
    tdy13_doc *d = DOC(tdoc);
    if (!d || !errfilnam) return 0;
    FILE *f = fopen(errfilnam, "wb");
    if (!f) { d->status_es = -T13_ERRNO; if (!d->status_es) d->status_es = -T13_ENOENT; return 0; }
    if (d->errfile) fclose(d->errfile);
    d->errfile = f;
    d->errbuf = 0;
    d->err.putByte = 0;
    return f;
}
int tidySetErrorBuffer(TidyDoc tdoc, TidyBuffer *errbuf) {
    if (!tdoc || !errbuf) return -T13_EINVAL;
    DOC(tdoc)->errbuf = errbuf;
    DOC(tdoc)->err.putByte = 0;
    return 0;
}
int tidySetErrorSink(TidyDoc tdoc, TidyOutputSink *sink) {
    if (!tdoc || !sink || !sink->putByte) return -T13_EINVAL;
    DOC(tdoc)->err = *sink;
    DOC(tdoc)->errbuf = 0;
    return 0;
}

/* ================================================================ análise e gravação */
static void reinicia(tdy13_doc *d) {
    arvore_libera(d);
    d->erros = d->avisos = d->avisos_acesso = d->infos = d->mostrados_erros = d->ocultos = 0;
    d->status_es = 0;
    d->versoes = 0;
    d->doctype_dado = 0;
    d->xhtml_entrada = d->xml_entrada = d->tem_doctype = 0;
    d->limpo = d->diagnosticado = 0;
}
int tidyParseSource(TidyDoc tdoc, TidyInputSource *source) {
    if (!tdoc || !source || !source->getByte) return -T13_EINVAL;
    tdy13_doc *d = DOC(tdoc);
    reinicia(d);
    return tdy13_le(d, source);
}
int tidyParseBuffer(TidyDoc tdoc, TidyBuffer *buf) {
    if (!tdoc || !buf) return -T13_EINVAL;
    TidyInputSource src;
    tidyInitInputBuffer(&src, buf);
    return tidyParseSource(tdoc, &src);
}
int tidyParseString(TidyDoc tdoc, ctmbstr content) {
    if (!tdoc || !content) return -T13_EINVAL;
    TidyBuffer b;
    tidyBufInit(&b);
    tidyBufAttach(&b, (byte *)content, (uint)strlen(content));
    int r = tidyParseBuffer(tdoc, &b);
    tidyBufDetach(&b);
    return r;
}
int tidyParseFile(TidyDoc tdoc, ctmbstr filename) {
    if (!tdoc || !filename) return -T13_EINVAL;
    FILE *f = fopen(filename, "rb");
    if (!f) {
        tdy13_doc *d = DOC(tdoc);
        reinicia(d);
        int e = T13_ERRNO;
        tdy13_relata(d, TidyFatal, 0, 0, "Can't open \"%s\"", filename);
        d->status_es = -(e ? e : T13_ENOENT);
        return d->status_es;
    }
    fonte_arq a = {f, {0}, 0, 0};
    TidyInputSource src;
    tidyInitSource(&src, &a, arq_get, arq_unget, arq_eof);
    int r = tidyParseSource(tdoc, &src);
    fclose(f);
    return r;
}
int tidyParseStdin(TidyDoc tdoc) {
    if (!tdoc) return -T13_EINVAL;
    fonte_arq a = {T13_STDIN, {0}, 0, 0};
    TidyInputSource src;
    tidyInitSource(&src, &a, arq_get, arq_unget, arq_eof);
    return tidyParseSource(tdoc, &src);
}
int tidyCleanAndRepair(TidyDoc tdoc) { return tdoc ? tdy13_limpa(DOC(tdoc)) : -T13_EINVAL; }
int tidyRunDiagnostics(TidyDoc tdoc) { return tdoc ? tdy13_diagnostica(DOC(tdoc)) : -T13_EINVAL; }
int tidySaveSink(TidyDoc tdoc, TidyOutputSink *sink) {
    if (!tdoc || !sink || !sink->putByte) return -T13_EINVAL;
    return tdy13_grava(DOC(tdoc), sink);
}
int tidySaveBuffer(TidyDoc tdoc, TidyBuffer *buf) {
    if (!tdoc || !buf) return -T13_EINVAL;
    TidyOutputSink s;
    tidyInitOutputBuffer(&s, buf);
    return tidySaveSink(tdoc, &s);
}
int tidySaveFile(TidyDoc tdoc, ctmbstr filename) {
    if (!tdoc || !filename) return -T13_EINVAL;
    tdy13_doc *d = DOC(tdoc);
    if (d->erros && !cfg(d, TidyForceOutput)) return tdy13_status(d);   /* sem saída: o arquivo não é tocado */
    FILE *f = fopen(filename, "wb");
    if (!f) {
        int e = T13_ERRNO;
        tdy13_relata(d, TidyFatal, 0, 0, "Can't open \"%s\"", filename);
        return -(e ? e : T13_ENOENT);
    }
    TidyOutputSink s;
    tidyInitSink(&s, f, arq_put);
    int r = tdy13_grava(d, &s);
    fclose(f);
    return r;
}
int tidySaveStdout(TidyDoc tdoc) {
    if (!tdoc) return -T13_EINVAL;
    TidyOutputSink s;
    tidyInitSink(&s, T13_STDOUT, arq_put);
    return tdy13_grava(DOC(tdoc), &s);
}
int tidySaveString(TidyDoc tdoc, tmbstr buffer, uint *buflen) {
    if (!tdoc || !buflen) return -T13_EINVAL;
    TidyBuffer b;
    tidyBufInit(&b);
    int r = tidySaveBuffer(tdoc, &b);
    if (b.size > *buflen) r = -T13_ENOMEM;
    else if (buffer && b.size) memcpy(buffer, b.bp, b.size);
    *buflen = b.size;
    tidyBufFree(&b);
    return r;
}
void tidyErrorSummary(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d || cfg(d, TidyQuiet)) return;
    if (d->erros) {
        tdy13_msg(d, "This document has errors that must be fixed before\n"
                     "using HTML Tidy to generate a tidied up version.\n\n");
        if (d->erros > d->mostrados_erros)
            tdy13_msg(d, "%u errors were not shown (raise show-errors to see them).\n\n", d->erros - d->mostrados_erros);
    }
    if (d->faltou_alt)
        tdy13_msg(d, "Images need an alt attribute with a short text equivalent; a longer\n"
                     "description can be linked with longdesc. Readers that do not show\n"
                     "images depend on them. Accessibility guidelines: http://www.w3.org/WAI/GL\n\n");
}
void tidyGeneralInfo(TidyDoc tdoc) {
    tdy13_doc *d = DOC(tdoc);
    if (!d || cfg(d, TidyQuiet)) return;
    tdy13_msg(d, "To learn more about HTML Tidy see http://tidy.sourceforge.net\n"
                 "Please send bug reports to html-tidy@w3.org\n"
                 "HTML and CSS specifications are available from http://www.w3.org/\n"
                 "Lobby your company to join W3C, see http://www.w3.org/Consortium\n");
}

/* ================================================================ árvore */
#define NO(n) ((tdy13_no *)(n))
#define AT_(a) ((tdy13_attr *)(a))
static tdy13_no *acha_tag(tdy13_no *n, int tag) {
    for (; n; n = n->prox) {
        if (tdy13_e(n, tag)) return n;
        tdy13_no *r = acha_tag(n->filho, tag);
        if (r) return r;
    }
    return 0;
}
TidyNode tidyGetRoot(TidyDoc tdoc) { return tdoc ? (TidyNode)DOC(tdoc)->raiz : 0; }
TidyNode tidyGetHtml(TidyDoc tdoc) {
    if (!tdoc || !DOC(tdoc)->raiz) return 0;
    return (TidyNode)tdy13_acha_filho(DOC(tdoc)->raiz, TidyTag_HTML);
}
TidyNode tidyGetHead(TidyDoc tdoc) {
    tdy13_no *h = NO(tidyGetHtml(tdoc));
    return (TidyNode)(h ? tdy13_acha_filho(h, TidyTag_HEAD) : 0);
}
TidyNode tidyGetBody(TidyDoc tdoc) {
    tdy13_no *h = NO(tidyGetHtml(tdoc));
    if (!h) return 0;
    tdy13_no *b = tdy13_acha_filho(h, TidyTag_BODY);
    if (!b) {
        tdy13_no *fs = tdy13_acha_filho(h, TidyTag_FRAMESET);     /* frameset: o body fica no noframes */
        if (fs) b = acha_tag(fs->filho, TidyTag_BODY);
    }
    return (TidyNode)b;
}
TidyNode tidyGetParent(TidyNode tnod) { return tnod ? (TidyNode)NO(tnod)->pai : 0; }
TidyNode tidyGetChild(TidyNode tnod) { return tnod ? (TidyNode)NO(tnod)->filho : 0; }
TidyNode tidyGetNext(TidyNode tnod) { return tnod ? (TidyNode)NO(tnod)->prox : 0; }
TidyNode tidyGetPrev(TidyNode tnod) { return tnod ? (TidyNode)NO(tnod)->ant : 0; }
TidyAttr tidyAttrFirst(TidyNode tnod) { return tnod ? (TidyAttr)NO(tnod)->attrs : 0; }
TidyAttr tidyAttrNext(TidyAttr tattr) { return tattr ? (TidyAttr)AT_(tattr)->prox : 0; }
ctmbstr tidyAttrName(TidyAttr tattr) { return tattr ? AT_(tattr)->nome : 0; }
ctmbstr tidyAttrValue(TidyAttr tattr) { return tattr ? AT_(tattr)->valor : 0; }
TidyNodeType tidyNodeGetType(TidyNode tnod) {
    if (!tnod) return TidyNode_Root;
    /* <img> sem "/>" é uma etiqueta de início para o tidy, mesmo sendo vazio */
    if (NO(tnod)->tipo == TidyNode_StartEnd && !NO(tnod)->barra) return TidyNode_Start;
    return (TidyNodeType)NO(tnod)->tipo;
}
ctmbstr tidyNodeGetName(TidyNode tnod) { return tnod ? NO(tnod)->nome : 0; }
Bool tidyNodeIsText(TidyNode tnod) { return tnod && NO(tnod)->tipo == TidyNode_Text ? yes : no; }
Bool tidyNodeIsProp(TidyDoc tdoc, TidyNode tnod) {
    tdy13_no *n = NO(tnod);
    if (!n) return no;
    switch (n->tipo) {
    case TidyNode_Start: case TidyNode_End: case TidyNode_StartEnd:
        return !n->def || (n->def->versoes & V_PROP) ? yes : no;
    case TidyNode_Asp: case TidyNode_Jste: case TidyNode_Php: case TidyNode_Section:
        return yes;          /* marcação de servidor não é HTML */
    default:
        return no;
    }
}
Bool tidyNodeIsHeader(TidyNode tnod) {
    return tnod && NO(tnod)->def && (NO(tnod)->def->modelo & M_TITULO) ? yes : no;
}
Bool tidyNodeHasText(TidyDoc tdoc, TidyNode tnod) {
    tdy13_no *n = NO(tnod);
    if (!n) return no;
    switch (n->tipo) {
    case TidyNode_Text: return n->ntexto ? yes : no;
    case TidyNode_Comment: case TidyNode_CDATA: case TidyNode_ProcIns: case TidyNode_Section: case TidyNode_Asp:
    case TidyNode_Jste: case TidyNode_Php: case TidyNode_DocType: case TidyNode_XmlDecl: return yes;
    default: return no;
    }
}
Bool tidyNodeGetText(TidyDoc tdoc, TidyNode tnod, TidyBuffer *buf) {
    tdy13_no *n = NO(tnod);
    if (!tdoc || !n || !buf) return no;
    /* o nó sai como na gravação (com as entidades que a saída pede), terminado em quebra de linha */
    tdy13_texto_escapado(DOC(tdoc), n, buf);
    return yes;
}
TidyTagId tidyNodeGetId(TidyNode tnod) { return tnod && NO(tnod)->def ? (TidyTagId)NO(tnod)->def->id : TidyTag_UNKNOWN; }
uint tidyNodeLine(TidyNode tnod) { return tnod ? NO(tnod)->linha : 0; }
uint tidyNodeColumn(TidyNode tnod) { return tnod ? NO(tnod)->coluna : 0; }

/* tidyNodeIs<X>: o nó é o elemento X */
#define NODE_IS(X) Bool tidyNodeIs##X(TidyNode tnod) { return tnod && tdy13_e(NO(tnod), TidyTag_##X) ? yes : no; }
NODE_IS(HTML) NODE_IS(HEAD) NODE_IS(TITLE) NODE_IS(BASE) NODE_IS(META) NODE_IS(BODY) NODE_IS(FRAMESET)
NODE_IS(FRAME) NODE_IS(IFRAME) NODE_IS(NOFRAMES) NODE_IS(HR) NODE_IS(H1) NODE_IS(H2) NODE_IS(PRE) NODE_IS(LISTING)
NODE_IS(P) NODE_IS(UL) NODE_IS(OL) NODE_IS(DL) NODE_IS(DIR) NODE_IS(LI) NODE_IS(DT) NODE_IS(DD) NODE_IS(TABLE)
NODE_IS(CAPTION) NODE_IS(TD) NODE_IS(TH) NODE_IS(TR) NODE_IS(COL) NODE_IS(COLGROUP) NODE_IS(BR) NODE_IS(A)
NODE_IS(LINK) NODE_IS(B) NODE_IS(I) NODE_IS(STRONG) NODE_IS(EM) NODE_IS(BIG) NODE_IS(SMALL) NODE_IS(PARAM)
NODE_IS(OPTION) NODE_IS(OPTGROUP) NODE_IS(IMG) NODE_IS(MAP) NODE_IS(AREA) NODE_IS(NOBR) NODE_IS(WBR) NODE_IS(FONT)
NODE_IS(LAYER) NODE_IS(SPACER) NODE_IS(CENTER) NODE_IS(STYLE) NODE_IS(SCRIPT) NODE_IS(NOSCRIPT) NODE_IS(FORM)
NODE_IS(TEXTAREA) NODE_IS(BLOCKQUOTE) NODE_IS(APPLET) NODE_IS(OBJECT) NODE_IS(DIV) NODE_IS(SPAN) NODE_IS(INPUT)
NODE_IS(Q) NODE_IS(LABEL) NODE_IS(H3) NODE_IS(H4) NODE_IS(H5) NODE_IS(H6) NODE_IS(ADDRESS) NODE_IS(XMP)
NODE_IS(SELECT) NODE_IS(BLINK) NODE_IS(MARQUEE) NODE_IS(EMBED) NODE_IS(BASEFONT) NODE_IS(ISINDEX) NODE_IS(S)
NODE_IS(STRIKE) NODE_IS(U) NODE_IS(MENU)

TidyAttrId tidyAttrGetId(TidyAttr tattr) { return tattr && AT_(tattr)->def ? (TidyAttrId)AT_(tattr)->def->id : TidyAttr_UNKNOWN; }
Bool tidyAttrIsEvent(TidyAttr tattr) { return tattr && AT_(tattr)->def && AT_(tattr)->def->evento ? yes : no; }
Bool tidyAttrIsProp(TidyAttr tattr) {
    return tattr && (!AT_(tattr)->def || (AT_(tattr)->def->versoes & V_PROP)) ? yes : no;
}
TidyAttr tidyAttrGetById(TidyNode tnod, TidyAttrId attId) {
    if (!tnod) return 0;
    for (tdy13_attr *a = NO(tnod)->attrs; a; a = a->prox) if (a->def && a->def->id == (int)attId) return (TidyAttr)a;
    return 0;
}
/* tidyAttrIs<X> e tidyAttrGet<X>: o atributo é X / o atributo X do nó */
#define ATTR_X(X) \
    Bool tidyAttrIs##X(TidyAttr tattr) { return tattr && AT_(tattr)->def && AT_(tattr)->def->id == TidyAttr_##X ? yes : no; } \
    TidyAttr tidyAttrGet##X(TidyNode tnod) { return tidyAttrGetById(tnod, TidyAttr_##X); }
ATTR_X(HREF) ATTR_X(SRC) ATTR_X(ID) ATTR_X(NAME) ATTR_X(SUMMARY) ATTR_X(ALT) ATTR_X(LONGDESC) ATTR_X(USEMAP)
ATTR_X(ISMAP) ATTR_X(LANGUAGE) ATTR_X(TYPE) ATTR_X(VALUE) ATTR_X(CONTENT) ATTR_X(TITLE) ATTR_X(XMLNS)
ATTR_X(DATAFLD) ATTR_X(WIDTH) ATTR_X(HEIGHT) ATTR_X(FOR) ATTR_X(SELECTED) ATTR_X(CHECKED) ATTR_X(LANG)
ATTR_X(TARGET) ATTR_X(HTTP_EQUIV) ATTR_X(REL) ATTR_X(OnMOUSEMOVE) ATTR_X(OnMOUSEDOWN) ATTR_X(OnMOUSEUP)
ATTR_X(OnCLICK) ATTR_X(OnMOUSEOVER) ATTR_X(OnMOUSEOUT) ATTR_X(OnKEYDOWN) ATTR_X(OnKEYUP) ATTR_X(OnKEYPRESS)
ATTR_X(OnFOCUS) ATTR_X(OnBLUR) ATTR_X(BGCOLOR) ATTR_X(LINK) ATTR_X(ALINK) ATTR_X(VLINK) ATTR_X(TEXT) ATTR_X(STYLE)
ATTR_X(ABBR) ATTR_X(COLSPAN) ATTR_X(ROWSPAN)

/* ---- operações de nós usadas pelo léxico e pela limpeza */
tdy13_no *tdy13_no_novo(int tipo) {
    tdy13_no *n = tdy13_malloc(sizeof *n);
    memset(n, 0, sizeof *n);
    n->tipo = tipo;
    return n;
}
void tdy13_no_libera(tdy13_no *n) {
    while (n->filho) { tdy13_no *f = n->filho; tdy13_no_remove(f); tdy13_no_libera(f); }
    while (n->attrs) { tdy13_attr *a = n->attrs; n->attrs = a->prox; tdy13_free(a->nome); tdy13_free(a->valor); tdy13_free(a); }
    tdy13_free(n->nome);
    tdy13_free(n->texto);
    tdy13_free(n);
}
void tdy13_no_anexa(tdy13_no *pai, tdy13_no *n) {
    n->pai = pai;
    n->prox = 0;
    n->ant = pai->ultimo;
    if (pai->ultimo) pai->ultimo->prox = n; else pai->filho = n;
    pai->ultimo = n;
}
void tdy13_no_insere_antes(tdy13_no *ref, tdy13_no *n) {
    tdy13_no *pai = ref->pai;
    n->pai = pai;
    n->prox = ref;
    n->ant = ref->ant;
    if (ref->ant) ref->ant->prox = n; else pai->filho = n;
    ref->ant = n;
}
void tdy13_no_remove(tdy13_no *n) {
    tdy13_no *pai = n->pai;
    if (!pai) return;
    if (n->ant) n->ant->prox = n->prox; else pai->filho = n->prox;
    if (n->prox) n->prox->ant = n->ant; else pai->ultimo = n->ant;
    n->pai = n->prox = n->ant = 0;
}
tdy13_no *tdy13_no_elem(tdy13_doc *d, const char *nome) {
    tdy13_no *n = tdy13_no_novo(TidyNode_Start);
    n->nome = tdy13_strdup(nome);
    n->def = tdy13_def_de(d, nome, strlen(nome));
    if (n->def && (n->def->modelo & M_VAZIA)) n->tipo = TidyNode_StartEnd;
    n->implicito = 1;
    return n;
}
tdy13_attr *tdy13_attr_acha(tdy13_no *n, const char *nome) {
    for (tdy13_attr *a = n->attrs; a; a = a->prox) if (!tdy13_casecmp(a->nome, nome)) return a;
    return 0;
}
tdy13_attr *tdy13_attr_poe(tdy13_no *n, const char *nome, const char *valor) {
    tdy13_attr *a = tdy13_attr_acha(n, nome);
    if (!a) {
        a = tdy13_malloc(sizeof *a);
        memset(a, 0, sizeof *a);
        a->nome = tdy13_strdup(nome);
        a->def = tdy13_atributo_nome(nome, strlen(nome));
        tdy13_attr **pp = &n->attrs;
        while (*pp) pp = &(*pp)->prox;
        *pp = a;
    } else tdy13_free(a->valor);
    a->valor = tdy13_strdup(valor);
    a->aspa = '"';
    return a;
}
void tdy13_attr_tira(tdy13_no *n, tdy13_attr *a) {
    for (tdy13_attr **pp = &n->attrs; *pp; pp = &(*pp)->prox)
        if (*pp == a) {
            *pp = a->prox;
            tdy13_free(a->nome);
            tdy13_free(a->valor);
            tdy13_free(a);
            return;
        }
}
tdy13_no *tdy13_acha_filho(tdy13_no *n, int tag) {
    for (tdy13_no *f = n ? n->filho : 0; f; f = f->prox) if (tdy13_e(f, tag)) return f;
    return 0;
}
int tdy13_e(const tdy13_no *n, int tag) {
    return n && n->def && n->def->id == tag && (n->tipo == TidyNode_Start || n->tipo == TidyNode_StartEnd);
}
