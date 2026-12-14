/*
 * mOS libSystem — ponte para a libxml2 real (/usr/lib/libxml2.2.dylib) usada pelos arquivos xml_onda13_*.c e
 * xslt_onda13_*.c: o dlsym das funções da dylib, o alocador dela (as strings devolvidas ao app saem do xmlMalloc,
 * para o app soltar com xmlFree) e o canal de erro genérico (xmlGenericError).
 */
#include "xml_onda13.h"

static void *g_dylib;
static int g_tentou;

void *xml13_fn(const char *nome) {
    if (!g_tentou) {
        g_tentou = 1;
        g_dylib = dlopen("/usr/lib/libxml2.2.dylib", 2 /* RTLD_NOW */);
    }
    void *f = g_dylib ? dlsym(g_dylib, nome) : 0;
    if (!f) f = dlsym((void *)(long)-2 /* RTLD_DEFAULT */, nome);
    return f;
}

void *xml13_malloc(size_t n) {
    xmlMallocFunc *m = XF(xmlMallocFunc *, xmlMalloc);   /* variável global da libxml2 */
    return m && *m ? (*m)(n) : malloc(n);
}
void xml13_free(void *p) {
    if (!p) return;
    xmlFreeFunc *f = XF(xmlFreeFunc *, xmlFree);
    if (f && *f) (*f)(p); else free(p);
}
xmlChar *xml13_strndup(const char *s, size_t n) {
    if (!s) return 0;
    xmlChar *r = xml13_malloc(n + 1);
    if (!r) return 0;
    memcpy(r, s, n);
    r[n] = 0;
    return r;
}
xmlChar *xml13_strdup(const char *s) { return s ? xml13_strndup(s, strlen(s)) : 0; }

FILE *xml13_saida(FILE *f) { return f ? f : __stdoutp; }

void xml13_erro(const char *fmt, ...) {
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    xmlGenericErrorFunc *(*ge)(void) = XF(xmlGenericErrorFunc *(*)(void), __xmlGenericError);
    void **(*gc)(void) = XF(void **(*)(void), __xmlGenericErrorContext);
    xmlGenericErrorFunc h = ge ? *ge() : 0;
    void *c = gc ? *gc() : 0;
    if (h) h(c, "%s", msg);
    else fputs(msg, __stderrp);
}

void xml13_obsoleta(int *aviso, const char *nome) {
    if (*aviso) return;
    *aviso = 1;
    xml13_erro("%s() deprecated function reached\n", nome);
}

xmlChar *xml13_conteudo(xmlNodePtr n) {
    xmlChar *(*f)(const xmlNode *) = XF(xmlChar *(*)(const xmlNode *), xmlNodeGetContent);
    return f && n ? f(n) : 0;
}
xmlChar *xml13_caminho(xmlNodePtr n) {
    xmlChar *(*f)(const xmlNode *) = XF(xmlChar *(*)(const xmlNode *), xmlGetNodePath);
    return f && n ? f(n) : 0;
}

void xml13_buf_put(xml13_buf *b, const void *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        size_t c = b->cap ? b->cap * 2 : 256;
        while (c < b->n + n + 1) c *= 2;
        char *q = realloc(b->p, c);
        if (!q) return;
        b->p = q;
        b->cap = c;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = 0;
}
void xml13_buf_str(xml13_buf *b, const char *s) { if (s) xml13_buf_put(b, s, strlen(s)); }
void xml13_buf_ch(xml13_buf *b, char c) { xml13_buf_put(b, &c, 1); }
