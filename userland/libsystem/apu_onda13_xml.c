/*
 * mOS libSystem — APR-util: XML (apr_xml.h). Um parser XML 1.0 incremental próprio (prólogo, DOCTYPE, comentários,
 * PIs, CDATA, referências de caractere e de entidade, normalização de fim de linha e de valor de atributo,
 * UTF-8/US-ASCII/ISO-8859-1) monta a mesma árvore do apr_xml: namespaces por escopo (xmlns e xmlns:x),
 * xml:lang herdado, atributos em ordem inversa e o texto em pedaços, como o expat entrega. Como o APR, a leitura
 * para ("parsing aborted") em qualquer declaração de entidade do DTD, contra a expansão exponencial. Os erros têm o
 * código e o texto do expat. Código original do mOS escrito a partir do header público.
 */
#include "apu_onda13_int.h"

#define XML_ERRO_EXPAT 1
#define XML_ERRO_FIM 2
#define NS_ERRO_PREFIXO (APR_XML_NS_ERROR_BASE)
#define NS_ERRO_DECL (APR_XML_NS_ERROR_BASE - 1)

struct apr_xml_ns_scope {
    const char *prefix;
    int ns;
    int emptyURI;
    struct apr_xml_ns_scope *next;
};
struct apr_xml_parser {
    apr_xml_doc *doc;
    apr_pool_t *p;
    apr_xml_elem *cur_elem;
    int error;
    int xp_err;
    int ativo;
    char *buf;
    apr_size_t len, cap, pos;
    int estado;              /* 0 prólogo, 1 dentro da raiz, 2 depois dela */
    int comecou;             /* já consumiu algo: a declaração XML não vale mais */
    int latin1;
    int dtd_externo;
    int em_cdata;
    int parado;              /* parou numa declaração de entidade: o expat fica em "parsing finished" */
    char **pilha;
    int npilha, cpilha;
};

static const char *const msg_expat[] = {
    "", "out of memory", "syntax error", "no element found", "not well-formed (invalid token)", "unclosed token",
    "partial character", "mismatched tag", "duplicate attribute", "junk after document element",
    "illegal parameter entity reference", "undefined entity", "recursive entity reference", "asynchronous entity",
    "reference to invalid character number", "reference to binary entity", "reference to external entity in attribute",
    "XML or text declaration not at start of entity", "unknown encoding", "encoding specified in XML declaration is incorrect",
    "unclosed CDATA section", "error in processing external entity reference", "document is not standalone",
    "unexpected parser state - please send a bug report", "entity declared in parameter entity",
    "requested feature requires XML_DTD support in Expat", "cannot change setting once parsing has begun",
    "unbound prefix", "must not undeclare prefix", "incomplete markup in parameter entity", "XML declaration not well-formed",
    "text declaration not well-formed", "illegal character(s) in public id", "parser suspended", "parser not suspended",
    "parsing aborted", "parsing finished",
};
#define E_SINTAXE 2
#define E_SEM_ELEM 3
#define E_TOKEN 4
#define E_ABERTO 5
#define E_TAG 7
#define E_DUPLICADO 8
#define E_LIXO 9
#define E_ENTIDADE 11
#define E_NUMERO 14
#define E_DECL 17
#define E_CODIFICACAO 18
#define E_CDATA 20
#define E_ABORTADO 35
#define E_TERMINADO 36
#define PRECISA 1

/* ================================================================ utilitários públicos */
void apr_text_append(apr_pool_t *p, apr_text_header *hdr, const char *text) {
    if (!text) return;
    apr_text *t = apr_palloc(p, sizeof *t);
    t->text = text;
    t->next = NULL;
    if (!hdr->first) hdr->first = hdr->last = t;
    else {
        hdr->last->next = t;
        hdr->last = t;
    }
}
const char *apr_xml_quote_string(apr_pool_t *p, const char *s, int quotes) {
    apr_size_t n = 0, extra = 0;
    for (const char *c = s; *c; c++, n++) {
        if (*c == '<' || *c == '>') extra += 3;
        else if (*c == '&') extra += 4;
        else if (quotes && *c == '"') extra += 5;
    }
    if (!extra) return s;
    char *r = apr_palloc(p, n + extra + 1), *o = r;
    for (const char *c = s; *c; c++) {
        const char *t = NULL;
        if (*c == '<') t = "&lt;";
        else if (*c == '>') t = "&gt;";
        else if (*c == '&') t = "&amp;";
        else if (quotes && *c == '"') t = "&quot;";
        if (t) { while (*t) *o++ = *t++; }
        else *o++ = *c;
    }
    *o = 0;
    return r;
}
void apr_xml_quote_elem(apr_pool_t *p, apr_xml_elem *elem) {
    for (apr_text *t = elem->first_cdata.first; t; t = t->next) t->text = apr_xml_quote_string(p, t->text, 0);
    for (apr_text *t = elem->following_cdata.first; t; t = t->next) t->text = apr_xml_quote_string(p, t->text, 0);
    for (apr_xml_attr *a = elem->attr; a; a = a->next) a->value = apr_xml_quote_string(p, a->value, 1);
    for (apr_xml_elem *e = elem->first_child; e; e = e->next) apr_xml_quote_elem(p, e);
}
int apr_xml_insert_uri(apr_array_header_t *uri_array, const char *uri) {
    if (!*uri) return APR_XML_NS_NONE;
    for (int i = uri_array->nelts; i--;)
        if (!strcmp(uri, APR_XML_GET_URI_ITEM(uri_array, i))) return i;
    *(const char **)apr_array_push(uri_array) = uri;
    return uri_array->nelts - 1;
}
const char *apr_xml_empty_elem(apr_pool_t *p, const apr_xml_elem *elem) {
    /* o APR termina com CRLF */
    if (elem->ns == APR_XML_NS_NONE) return apr_psprintf(p, "<%s/>\r\n", elem->name);
    return apr_psprintf(p, "<ns%d:%s/>\r\n", elem->ns, elem->name);
}

/* ================================================================ apr_xml_to_text: o tamanho segue a conta do APR
 * (que reserva o xml:lang duas vezes no estilo FULL_NS_LANG); o que sobra fica zerado */
static apr_size_t ns_len(int ns) {
    apr_size_t n = 1;
    while (ns >= 10) { ns /= 10; n++; }
    return n;
}
static apr_size_t texto_tam(const apr_text *t) {
    apr_size_t n = 0;
    for (; t; t = t->next) n += strlen(t->text);
    return n;
}
static const char *uri_de(apr_array_header_t *ns, int i) {
    return (i >= 0 && ns && i < ns->nelts) ? APR_XML_GET_URI_ITEM(ns, i) : "";
}
/* estilo PARSED: o prefixo original, achado pelo escopo que declarou o namespace */
static const char *prefixo_de(const apr_xml_elem *e, int ns) {
    for (; e; e = e->parent)
        for (const struct apr_xml_ns_scope *s = e->ns_scope; s; s = s->next)
            if (s->ns == ns && !s->emptyURI) return s->prefix;
    return NULL;
}
static apr_size_t nome_tam(const apr_xml_elem *ctx, int estilo, int ns, int *ns_map, const char *nome) {
    if (ns == APR_XML_NS_NONE) return strlen(nome);
    if (estilo == APR_XML_X2T_PARSED) {
        const char *pf = prefixo_de(ctx, ns);
        if (pf) return strlen(pf) + 1 + strlen(nome);
    }
    return 2 + ns_len(ns_map ? ns_map[ns] : ns) + 1 + strlen(nome);
}
static apr_size_t elem_tam(const apr_xml_elem *e, int estilo, apr_array_header_t *nss, int *ns_map) {
    apr_size_t n;
    if (estilo == APR_XML_X2T_FULL || estilo == APR_XML_X2T_FULL_NS_LANG || estilo == APR_XML_X2T_PARSED) {
        n = 0;
        if (estilo == APR_XML_X2T_FULL_NS_LANG) {
            for (int i = nss->nelts; i--;) n += 9 + ns_len(i) + 2 + strlen(APR_XML_GET_URI_ITEM(nss, i)) + 1;
            if (e->lang) n += 11 + strlen(e->lang) + 1;
        } else if (estilo == APR_XML_X2T_PARSED) {
            for (struct apr_xml_ns_scope *s = e->ns_scope; s; s = s->next)
                n += 7 + strlen(s->prefix) + 2 + strlen(uri_de(nss, s->ns)) + 1;
            if (e->lang) n += 11 + strlen(e->lang) + 1;
        }
        int pm = estilo == APR_XML_X2T_PARSED ? 1 : 0;
        int *mapa = pm ? NULL : ns_map;
        n += 1 + nome_tam(e, estilo, e->ns, mapa, e->name) + 1;
        if (APR_XML_ELEM_IS_EMPTY(e)) n += 1;
        else n = 2 * n + 1;
        for (const apr_xml_attr *a = e->attr; a; a = a->next)
            n += 1 + nome_tam(e, estilo, a->ns, mapa, a->name) + 2 + strlen(a->value) + 1;
        if (e->lang && (!e->parent || e->lang != e->parent->lang)) n += 11 + strlen(e->lang) + 1;
    } else if (estilo == APR_XML_X2T_LANG_INNER) {
        n = e->lang ? strlen(e->lang) + 1 : 1;
    } else {
        n = 0;
    }
    n += texto_tam(e->first_cdata.first);
    int filho = estilo == APR_XML_X2T_PARSED ? APR_XML_X2T_PARSED : APR_XML_X2T_FULL;
    for (e = e->first_child; e; e = e->next) n += elem_tam(e, filho, filho == APR_XML_X2T_PARSED ? nss : NULL, ns_map) + texto_tam(e->following_cdata.first);
    return n;
}
static char *poe(char *s, const char *t) {
    apr_size_t n = strlen(t);
    memcpy(s, t, n);
    return s + n;
}
static char *poe_ns(char *s, int ns) {
    char d[16];
    int k = 0;
    do { d[k++] = (char)('0' + ns % 10); ns /= 10; } while (ns);
    while (k) *s++ = d[--k];
    return s;
}
static char *poe_nome(char *s, const apr_xml_elem *ctx, int estilo, int ns, int *ns_map, const char *nome) {
    if (ns != APR_XML_NS_NONE) {
        const char *pf = estilo == APR_XML_X2T_PARSED ? prefixo_de(ctx, ns) : NULL;
        if (pf) {
            s = poe(s, pf);       /* namespace padrão: o APR escreve ":nome" */
            *s++ = ':';
        } else {
            s = poe(s, "ns");
            s = poe_ns(s, ns_map ? ns_map[ns] : ns);
            *s++ = ':';
        }
    }
    return poe(s, nome);
}
static char *escreve_texto(char *s, const apr_text *t) {
    for (; t; t = t->next) s = poe(s, t->text);
    return s;
}
static char *escreve_elem(char *s, const apr_xml_elem *e, int estilo, apr_array_header_t *nss, int *ns_map) {
    int completo = estilo == APR_XML_X2T_FULL || estilo == APR_XML_X2T_FULL_NS_LANG || estilo == APR_XML_X2T_PARSED;
    if (completo) {
        int vazio = APR_XML_ELEM_IS_EMPTY(e);
        int *mapa = estilo == APR_XML_X2T_PARSED ? NULL : ns_map;
        *s++ = '<';
        s = poe_nome(s, e, estilo, e->ns, mapa, e->name);
        for (const apr_xml_attr *a = e->attr; a; a = a->next) {
            *s++ = ' ';
            s = poe_nome(s, e, estilo, a->ns, mapa, a->name);
            s = poe(s, "=\"");
            s = poe(s, a->value);
            *s++ = '"';
        }
        if (e->lang && (estilo == APR_XML_X2T_FULL_NS_LANG || !e->parent || e->lang != e->parent->lang)) {
            s = poe(s, " xml:lang=\"");
            s = poe(s, e->lang);
            *s++ = '"';
        }
        if (estilo == APR_XML_X2T_FULL_NS_LANG) {
            for (int i = nss->nelts; i--;) {
                s = poe(s, " xmlns:ns");
                s = poe_ns(s, i);
                s = poe(s, "=\"");
                s = poe(s, APR_XML_GET_URI_ITEM(nss, i));
                *s++ = '"';
            }
        } else if (estilo == APR_XML_X2T_PARSED) {
            for (struct apr_xml_ns_scope *sc = e->ns_scope; sc; sc = sc->next) {
                s = poe(s, " xmlns");
                if (*sc->prefix) { *s++ = ':'; s = poe(s, sc->prefix); }
                s = poe(s, "=\"");
                s = poe(s, uri_de(nss, sc->ns));
                *s++ = '"';
            }
        }
        if (vazio) {
            *s++ = '/';
            *s++ = '>';
            return s;
        }
        *s++ = '>';
    } else if (estilo == APR_XML_X2T_LANG_INNER) {
        if (e->lang) s = poe(s, e->lang);
        *s++ = 0;
    }
    s = escreve_texto(s, e->first_cdata.first);
    int filho = estilo == APR_XML_X2T_PARSED ? APR_XML_X2T_PARSED : APR_XML_X2T_FULL;
    for (const apr_xml_elem *c = e->first_child; c; c = c->next) {
        s = escreve_elem(s, c, filho, filho == APR_XML_X2T_PARSED ? nss : NULL, ns_map);
        s = escreve_texto(s, c->following_cdata.first);
    }
    if (completo) {
        s = poe(s, "</");
        s = poe_nome(s, e, estilo, e->ns, estilo == APR_XML_X2T_PARSED ? NULL : ns_map, e->name);
        *s++ = '>';
    }
    return s;
}
void apr_xml_to_text(apr_pool_t *p, const apr_xml_elem *elem, int style, apr_array_header_t *namespaces, int *ns_map,
                     const char **pbuf, apr_size_t *psize) {
    apr_size_t tam = elem_tam(elem, style, namespaces, ns_map) + 1;
    /* folga para o caso em que a escrita passaria da conta do APR (xmlns sem prefixo no estilo PARSED) */
    apr_size_t folga = 64;
    for (const struct apr_xml_ns_scope *s = elem->ns_scope; s; s = s->next) folga += 8;
    char *s = apr_pcalloc(p, tam + folga);
    char *fim = escreve_elem(s, elem, style, namespaces, ns_map);
    if ((apr_size_t)(fim - s) >= tam) *fim = 0;
    else s[tam - 1] = 0;
    *pbuf = s;
    if (psize) *psize = tam;
}

/* ================================================================ montagem da árvore (os callbacks do apr_xml) */
static int acha_prefixo(apr_xml_parser *x, const char *pref) {
    for (apr_xml_elem *e = x->cur_elem; e; e = e->parent)
        for (struct apr_xml_ns_scope *s = e->ns_scope; s; s = s->next)
            if (!strcmp(pref, s->prefix)) return s->emptyURI ? APR_XML_NS_NONE : s->ns;
    if (!*pref) return APR_XML_NS_NONE;
    return NS_ERRO_PREFIXO;
}
static int reservado(const char *n) {
    return (n[0] == 'x' || n[0] == 'X') && (n[1] == 'm' || n[1] == 'M') && (n[2] == 'l' || n[2] == 'L');
}
static void cb_inicio(apr_xml_parser *x, const char *nome, char **atr, int natr) {
    if (x->error) return;
    apr_xml_elem *e = apr_pcalloc(x->p, sizeof *e);
    char *nm = apr_pstrdup(x->p, nome);
    e->name = nm;
    for (int i = 0; i < natr; i++) {
        apr_xml_attr *a = apr_palloc(x->p, sizeof *a);
        a->name = apr_pstrdup(x->p, atr[2 * i]);
        a->value = apr_pstrdup(x->p, atr[2 * i + 1]);
        a->ns = 0;
        a->next = e->attr;
        e->attr = a;
    }
    if (!x->cur_elem) x->cur_elem = x->doc->root = e;
    else {
        e->parent = x->cur_elem;
        if (!e->parent->last_child) e->parent->first_child = e->parent->last_child = e;
        else {
            e->parent->last_child->next = e;
            e->parent->last_child = e;
        }
        x->cur_elem = e;
    }
    apr_xml_attr *ant = NULL;
    for (apr_xml_attr *a = e->attr; a; a = a->next) {
        if (!strncmp(a->name, "xmlns", 5)) {
            const char *pref = a->name + 5;
            if (*pref == ':') {
                if (!a->value[0]) { x->error = NS_ERRO_DECL; return; }
                pref++;
            } else if (*pref) {
                ant = a;
                continue;
            }
            a->value = apr_xml_quote_string(x->p, a->value, 1);
            struct apr_xml_ns_scope *s = apr_pcalloc(x->p, sizeof *s);
            s->prefix = pref;
            s->ns = apr_xml_insert_uri(x->doc->namespaces, a->value);
            s->emptyURI = *a->value == 0;
            s->next = e->ns_scope;
            e->ns_scope = s;
            if (!ant) e->attr = a->next;
            else ant->next = a->next;
        } else if (!strcmp(a->name, "xml:lang")) {
            e->lang = apr_xml_quote_string(x->p, a->value, 1);
            if (!ant) e->attr = a->next;
            else ant->next = a->next;
        } else {
            ant = a;
        }
    }
    if (!e->lang && e->parent) e->lang = e->parent->lang;
    char *c = strchr(nm, ':');
    if (!c) e->ns = acha_prefixo(x, "");
    else if (reservado(e->name)) e->ns = APR_XML_NS_NONE;
    else {
        *c = 0;
        e->ns = acha_prefixo(x, e->name);
        e->name = c + 1;
        if (APR_XML_NS_IS_ERROR(e->ns)) { x->error = e->ns; return; }
    }
    for (apr_xml_attr *a = e->attr; a; a = a->next) {
        char *an = (char *)a->name, *ac = strchr(an, ':');
        if (!ac || reservado(a->name)) a->ns = APR_XML_NS_NONE;
        else {
            *ac = 0;
            a->ns = acha_prefixo(x, a->name);
            a->name = ac + 1;
            if (APR_XML_NS_IS_ERROR(a->ns)) { x->error = a->ns; return; }
        }
    }
}
static void cb_fim(apr_xml_parser *x) {
    if (x->error) return;
    x->cur_elem = x->cur_elem->parent;
}
static void cb_texto(apr_xml_parser *x, const char *d, apr_size_t n) {
    if (x->error || !x->cur_elem) return;
    apr_xml_elem *e = x->cur_elem;
    apr_text_header *h = e->last_child ? &e->last_child->following_cdata : &e->first_cdata;
    apr_text_append(x->p, h, apr_pstrndup(x->p, d, n));
}

/* ================================================================ tokenizador */
static int falha(apr_xml_parser *x, int cod) {
    x->xp_err = cod;
    return -1;
}
static int eh_espaco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int ini_nome(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == ':' || c >= 0x80; }
static int car_nome(unsigned char c) { return ini_nome(c) || (c >= '0' && c <= '9') || c == '.' || c == '-'; }

/* texto de saída em UTF-8: converte do Latin-1 se o documento declarou */
typedef struct { char *d; apr_size_t n, cap; } sbuf;
static void sb_poe(sbuf *b, const char *s, apr_size_t n) {
    if (b->n + n + 1 > b->cap) {
        apr_size_t c = b->cap ? b->cap * 2 : 64;
        while (c < b->n + n + 1) c *= 2;
        b->d = realloc(b->d, c);
        b->cap = c;
    }
    memcpy(b->d + b->n, s, n);
    b->n += n;
    b->d[b->n] = 0;
}
static void sb_cru(apr_xml_parser *x, sbuf *b, const char *s, apr_size_t n) {
    if (!x->latin1) { sb_poe(b, s, n); return; }
    for (apr_size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) sb_poe(b, (const char *)&s[i], 1);
        else {
            char u[2] = {(char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F))};
            sb_poe(b, u, 2);
        }
    }
}
static void sb_cp(sbuf *b, unsigned long cp) {
    char u[4];
    int n;
    if (cp < 0x80) { u[0] = (char)cp; n = 1; }
    else if (cp < 0x800) { u[0] = (char)(0xC0 | cp >> 6); u[1] = (char)(0x80 | (cp & 0x3F)); n = 2; }
    else if (cp < 0x10000) { u[0] = (char)(0xE0 | cp >> 12); u[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[2] = (char)(0x80 | (cp & 0x3F)); n = 3; }
    else { u[0] = (char)(0xF0 | cp >> 18); u[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); u[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[3] = (char)(0x80 | (cp & 0x3F)); n = 4; }
    sb_poe(b, u, (apr_size_t)n);
}
static int cp_valido(unsigned long c) {
    return c == 9 || c == 10 || c == 13 || (c >= 0x20 && c <= 0xD7FF) || (c >= 0xE000 && c <= 0xFFFD) || (c >= 0x10000 && c <= 0x10FFFF);
}
/* uma referência &...; em s[0..n): devolve o tamanho consumido, 0 se incompleta, -1 em erro.
 * *pulada = 1 quando a entidade é desconhecida mas o DTD externo pode defini-la (o expat a pula) */
static long referencia(apr_xml_parser *x, const char *s, apr_size_t n, sbuf *out, int *pulada) {
    *pulada = 0;
    const char *f = memchr(s, ';', n);
    if (!f) {
        for (apr_size_t i = 1; i < n; i++)
            if (!(car_nome((unsigned char)s[i]) || s[i] == '#')) return falha(x, E_TOKEN);
        return 0;
    }
    apr_size_t k = (apr_size_t)(f - s);
    if (k < 2) return falha(x, E_TOKEN);
    if (s[1] == '#') {
        unsigned long v = 0;
        apr_size_t i = 2;
        int hex = 0;
        if (s[2] == 'x') { hex = 1; i = 3; }
        if (i >= k) return falha(x, E_TOKEN);
        for (; i < k; i++) {
            int d = hex ? (s[i] >= '0' && s[i] <= '9' ? s[i] - '0' : s[i] >= 'a' && s[i] <= 'f' ? s[i] - 'a' + 10 : s[i] >= 'A' && s[i] <= 'F' ? s[i] - 'A' + 10 : -1)
                        : (s[i] >= '0' && s[i] <= '9' ? s[i] - '0' : -1);
            if (d < 0) return falha(x, E_TOKEN);
            v = v * (hex ? 16 : 10) + (unsigned long)d;
            if (v > 0x10FFFF) v = 0x110000;
        }
        if (!cp_valido(v)) return falha(x, E_NUMERO);
        sb_cp(out, v);
        return (long)k + 1;
    }
    if (!ini_nome((unsigned char)s[1])) return falha(x, E_TOKEN);
    for (apr_size_t i = 2; i < k; i++)
        if (!car_nome((unsigned char)s[i])) return falha(x, E_TOKEN);
    apr_size_t ln = k - 1;
    static const struct { const char *n; char c; } pre[] = {{"lt", '<'}, {"gt", '>'}, {"amp", '&'}, {"quot", '"'}, {"apos", '\''}};
    for (unsigned i = 0; i < 5; i++)
        if (strlen(pre[i].n) == ln && !memcmp(s + 1, pre[i].n, ln)) {
            sb_poe(out, &pre[i].c, 1);
            return (long)k + 1;
        }
    if (x->dtd_externo) { *pulada = 1; return (long)k + 1; }
    return falha(x, E_ENTIDADE);
}

/* acha o fim de uma tag: '>' fora de aspas; devolve o índice ou -1 se ainda não chegou */
static long fim_tag(const char *s, apr_size_t n) {
    char q = 0;
    for (apr_size_t i = 1; i < n; i++) {
        if (q) { if (s[i] == q) q = 0; }
        else if (s[i] == '"' || s[i] == '\'') q = s[i];
        else if (s[i] == '>') return (long)i;
    }
    return -1;
}
static long acha(const char *s, apr_size_t n, const char *pad) {
    apr_size_t m = strlen(pad);
    for (apr_size_t i = 0; i + m <= n; i++)
        if (!memcmp(s + i, pad, m)) return (long)i;
    return -1;
}
static void empilha(apr_xml_parser *x, const char *nome) {
    if (x->npilha == x->cpilha) {
        x->cpilha = x->cpilha ? x->cpilha * 2 : 16;
        x->pilha = realloc(x->pilha, (apr_size_t)x->cpilha * sizeof *x->pilha);
    }
    x->pilha[x->npilha++] = strdup(nome);
}

/* valor de atributo: referências expandidas e espaços em branco viram ' ' */
static int valor_atr(apr_xml_parser *x, const char *s, apr_size_t n, sbuf *out) {
    apr_size_t i = 0;
    while (i < n) {
        char c = s[i];
        if (c == '<') return falha(x, E_TOKEN);
        if (c == '&') {
            int pul;
            long r = referencia(x, s + i, n - i, out, &pul);
            if (r <= 0) return r < 0 ? -1 : falha(x, E_TOKEN);
            i += (apr_size_t)r;
            continue;
        }
        if (c == '\r') {
            sb_poe(out, " ", 1);
            i += (i + 1 < n && s[i + 1] == '\n') ? 2 : 1;
            continue;
        }
        if (c == '\t' || c == '\n') { sb_poe(out, " ", 1); i++; continue; }
        apr_size_t j = i;
        while (j < n && s[j] != '<' && s[j] != '&' && s[j] != '\r' && s[j] != '\t' && s[j] != '\n') j++;
        sb_cru(x, out, s + i, j - i);
        i = j;
    }
    return 0;
}
/* <nome atr="v" ...> ou <nome/>; s[0] == '<', s[fim] == '>' */
static int tag_inicio(apr_xml_parser *x, const char *s, apr_size_t fim) {
    apr_size_t i = 1;
    if (!ini_nome((unsigned char)s[i])) return falha(x, E_TOKEN);
    while (i < fim && car_nome((unsigned char)s[i])) i++;
    sbuf nome = {0};
    sb_cru(x, &nome, s + 1, i - 1);
    int vazio = s[fim - 1] == '/';
    apr_size_t lim = vazio ? fim - 1 : fim;
    char **atr = NULL;
    int natr = 0, catr = 0, rc = 0;
    while (1) {
        apr_size_t ini = i;
        while (i < lim && eh_espaco(s[i])) i++;
        if (i >= lim) break;
        if (i == ini || !ini_nome((unsigned char)s[i])) { rc = falha(x, E_TOKEN); goto fora; }
        apr_size_t a0 = i;
        while (i < lim && car_nome((unsigned char)s[i])) i++;
        apr_size_t a1 = i;
        while (i < lim && eh_espaco(s[i])) i++;
        if (i >= lim || s[i] != '=') { rc = falha(x, E_TOKEN); goto fora; }
        i++;
        while (i < lim && eh_espaco(s[i])) i++;
        if (i >= lim || (s[i] != '"' && s[i] != '\'')) { rc = falha(x, E_TOKEN); goto fora; }
        char q = s[i++];
        apr_size_t v0 = i;
        while (i < lim && s[i] != q) i++;
        if (i >= lim) { rc = falha(x, E_TOKEN); goto fora; }
        sbuf an = {0}, av = {0};
        sb_cru(x, &an, s + a0, a1 - a0);
        sb_poe(&av, "", 0);
        if (valor_atr(x, s + v0, i - v0, &av) < 0) { free(an.d); free(av.d); rc = -1; goto fora; }
        i++;
        for (int k = 0; k < natr; k++)
            if (!strcmp(atr[2 * k], an.d)) { free(an.d); free(av.d); rc = falha(x, E_DUPLICADO); goto fora; }
        if (natr == catr) {
            catr = catr ? catr * 2 : 8;
            atr = realloc(atr, (apr_size_t)catr * 2 * sizeof *atr);
        }
        atr[2 * natr] = an.d;
        atr[2 * natr + 1] = av.d;
        natr++;
    }
    if (x->estado == 2) { rc = falha(x, E_LIXO); goto fora; }
    x->estado = 1;
    cb_inicio(x, nome.d, atr, natr);
    if (vazio) {
        cb_fim(x);
        if (!x->npilha) x->estado = 2;
    } else {
        empilha(x, nome.d);
    }
fora:
    for (int k = 0; k < 2 * natr; k++) free(atr[k]);
    free(atr);
    free(nome.d);
    return rc;
}
static int tag_fim(apr_xml_parser *x, const char *s, apr_size_t fim) {
    apr_size_t i = 2;
    if (!ini_nome((unsigned char)s[i])) return falha(x, E_TOKEN);
    while (i < fim && car_nome((unsigned char)s[i])) i++;
    apr_size_t n1 = i;
    while (i < fim && eh_espaco(s[i])) i++;
    if (i != fim) return falha(x, E_TOKEN);
    if (!x->npilha) return falha(x, x->estado == 2 ? E_LIXO : E_TOKEN);
    sbuf nome = {0};
    sb_cru(x, &nome, s + 2, n1 - 2);
    char *topo = x->pilha[x->npilha - 1];
    int igual = !strcmp(topo, nome.d);
    free(nome.d);
    if (!igual) return falha(x, E_TAG);
    free(topo);
    x->npilha--;
    cb_fim(x);
    if (!x->npilha) x->estado = 2;
    return 0;
}
/* declaração XML: só a codificação importa aqui */
static int decl_xml(apr_xml_parser *x, const char *s, apr_size_t n) {
    long e = acha(s, n, "encoding");
    if (e < 0) return 0;
    apr_size_t i = (apr_size_t)e + 8;
    while (i < n && eh_espaco(s[i])) i++;
    if (i >= n || s[i] != '=') return falha(x, E_SINTAXE);
    i++;
    while (i < n && eh_espaco(s[i])) i++;
    if (i >= n || (s[i] != '"' && s[i] != '\'')) return falha(x, E_SINTAXE);
    char q = s[i++];
    apr_size_t v0 = i;
    while (i < n && s[i] != q) i++;
    char enc[32];
    apr_size_t m = i - v0 < sizeof enc - 1 ? i - v0 : sizeof enc - 1;
    memcpy(enc, s + v0, m);
    enc[m] = 0;
    if (!strcasecmp(enc, "UTF-8") || !strcasecmp(enc, "US-ASCII") || !strcasecmp(enc, "ASCII")) return 0;
    if (!strcasecmp(enc, "ISO-8859-1") || !strcasecmp(enc, "latin1") || !strcasecmp(enc, "ISO_8859-1")) { x->latin1 = 1; return 0; }
    /* UTF-16 e as demais codificações precisariam de conversor por byte: o mOS recusa como codificação desconhecida */
    return falha(x, E_CODIFICACAO);
}
/* DOCTYPE: nota se há subconjunto externo; uma declaração de entidade para a leitura, como no APR */
static int doctype(apr_xml_parser *x, const char *s, apr_size_t n) {
    long ab = acha(s, n, "[");
    apr_size_t cab = ab < 0 ? n : (apr_size_t)ab;
    if (acha(s, cab, "SYSTEM") >= 0 || acha(s, cab, "PUBLIC") >= 0) x->dtd_externo = 1;
    if (ab >= 0 && acha(s + ab, n - (apr_size_t)ab, "<!ENTITY") >= 0) {
        x->parado = 1;
        return falha(x, E_ABORTADO);
    }
    return 0;
}
/* bytes que faltam para fechar um caractere UTF-8 no fim do buffer */
static apr_size_t utf8_cortado(const char *s, apr_size_t n) {
    apr_size_t k = 0;
    while (k < n && k < 4 && ((unsigned char)s[n - 1 - k] & 0xC0) == 0x80) k++;
    if (k >= n) return 0;
    unsigned char c = (unsigned char)s[n - 1 - k];
    apr_size_t prec = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    return prec > k + 1 ? k + 1 : 0;
}
/* um passo sobre o buffer: 0 consumiu algo, PRECISA quer mais dados, -1 erro */
static int passo(apr_xml_parser *x, int final) {
    const char *s = x->buf + x->pos;
    apr_size_t n = x->len - x->pos;
    if (!x->comecou && n >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) {
        x->pos += 3;
        return 0;
    }
    if (x->em_cdata) {
        /* o expat entrega o CDATA como texto, cada fim de linha em separado, e o que já chegou no fim do buffer */
        long f = acha(s, n, "]]>");
        apr_size_t lim = f < 0 ? n : (apr_size_t)f;
        if (f < 0) {
            while (lim && s[lim - 1] == ']' && n - lim < 2) lim--;
            if (!x->latin1) lim -= utf8_cortado(s, lim);
        }
        apr_size_t i = 0;
        while (i < lim) {
            if (s[i] == '\n' || s[i] == '\r') {
                if (s[i] == '\r' && i + 1 == lim && f < 0) break;
                cb_texto(x, "\n", 1);
                i += (s[i] == '\r' && i + 1 < lim && s[i + 1] == '\n') ? 2 : 1;
                continue;
            }
            apr_size_t j = i;
            while (j < lim && s[j] != '\n' && s[j] != '\r') j++;
            sbuf b = {0};
            sb_cru(x, &b, s + i, j - i);
            cb_texto(x, b.d, b.n);
            free(b.d);
            i = j;
        }
        x->pos += i;
        if (f >= 0 && i == lim) {
            x->pos += 3;
            x->em_cdata = 0;
            return 0;
        }
        return PRECISA;
    }
    if (s[0] == '<') {
        if (n < 2) return PRECISA;
        if (s[1] == '?') {
            long f = acha(s, n, "?>");
            if (f < 0) return PRECISA;
            apr_size_t t = 2;
            while (t < (apr_size_t)f && car_nome((unsigned char)s[t])) t++;
            if (t == 2) return falha(x, E_TOKEN);
            int eh_xml = t == 5 && !strncasecmp(s + 2, "xml", 3);
            if (eh_xml) {
                if (x->comecou || memcmp(s + 2, "xml", 3)) return falha(x, E_DECL);
                if (decl_xml(x, s, (apr_size_t)f) < 0) return -1;
            }
            x->comecou = 1;
            x->pos += (apr_size_t)f + 2;
            return 0;
        }
        x->comecou = 1;
        if (s[1] == '!') {
            if (n < 4) return PRECISA;
            if (s[2] == '-' && s[3] == '-') {
                long f = acha(s + 4, n - 4, "--");
                if (f < 0) return PRECISA;
                apr_size_t fim = 4 + (apr_size_t)f;
                if (fim + 2 >= n) return PRECISA;
                if (s[fim + 2] != '>') return falha(x, E_TOKEN);
                x->pos += fim + 3;
                return 0;
            }
            if (n < 9) return (memcmp(s, "<![CDATA[", n) && memcmp(s, "<!DOCTYPE", n)) ? falha(x, E_TOKEN) : PRECISA;
            if (!memcmp(s, "<![CDATA[", 9)) {
                if (x->estado != 1) return falha(x, x->estado == 2 ? E_LIXO : E_TOKEN);
                x->em_cdata = 1;
                x->pos += 9;
                return 0;
            }
            if (!memcmp(s, "<!DOCTYPE", 9)) {
                if (x->estado != 0) return falha(x, x->estado == 2 ? E_LIXO : E_SINTAXE);
                int prof = 0;
                char q = 0;
                apr_size_t i;
                for (i = 9; i < n; i++) {
                    char c = s[i];
                    if (q) { if (c == q) q = 0; continue; }
                    if (c == '"' || c == '\'') q = c;
                    else if (c == '[') prof++;
                    else if (c == ']') prof--;
                    else if (c == '>' && prof <= 0) break;
                }
                if (i >= n) return PRECISA;
                if (doctype(x, s, i) < 0) return -1;
                x->pos += i + 1;
                return 0;
            }
            return falha(x, E_TOKEN);
        }
        long f = fim_tag(s, n);
        if (f < 0) return PRECISA;
        int r = s[1] == '/' ? tag_fim(x, s, (apr_size_t)f) : tag_inicio(x, s, (apr_size_t)f);
        if (r < 0) return -1;
        x->pos += (apr_size_t)f + 1;
        return 0;
    }
    if (x->estado != 1) {
        apr_size_t i = 0;
        while (i < n && eh_espaco(s[i])) i++;
        if (i) { x->comecou = 1; x->pos += i; return 0; }
        return falha(x, x->estado == 2 ? E_LIXO : E_TOKEN);
    }
    x->comecou = 1;
    if (s[0] == '&') {
        sbuf b = {0};
        int pul;
        long r = referencia(x, s, n, &b, &pul);
        if (r < 0) { free(b.d); return -1; }
        if (r == 0) { free(b.d); return PRECISA; }
        if (!pul) cb_texto(x, b.d ? b.d : "", b.n);
        free(b.d);
        x->pos += (apr_size_t)r;
        return 0;
    }
    if (s[0] == '\r') {
        if (n < 2 && !final) return PRECISA;
        cb_texto(x, "\n", 1);
        x->pos += (n >= 2 && s[1] == '\n') ? 2 : 1;
        return 0;
    }
    if (s[0] == '\n') {
        cb_texto(x, "\n", 1);
        x->pos++;
        return 0;
    }
    apr_size_t j = 0;
    while (j < n && s[j] != '<' && s[j] != '&' && s[j] != '\n' && s[j] != '\r') {
        if (s[j] == ']' && j + 2 < n && s[j + 1] == ']' && s[j + 2] == '>') return falha(x, E_TOKEN);
        j++;
    }
    if (j == n && !final) return PRECISA;       /* o expat só entrega o texto ao achar o delimitador */
    sbuf b = {0};
    sb_cru(x, &b, s, j);
    cb_texto(x, b.d, b.n);
    free(b.d);
    x->pos += j;
    return 0;
}
static int processa(apr_xml_parser *x, int final) {
    while (x->pos < x->len) {
        int r = passo(x, final);
        if (r < 0) return -1;
        if (r == PRECISA) break;
    }
    if (x->pos) {
        memmove(x->buf, x->buf + x->pos, x->len - x->pos);
        x->len -= x->pos;
        x->pos = 0;
    }
    if (final) {
        if (x->em_cdata) return falha(x, E_CDATA);
        if (x->len) return falha(x, E_ABERTO);
        if (x->estado != 2) return falha(x, E_SEM_ELEM);
    }
    return 0;
}

/* ================================================================ API */
static apr_status_t parser_limpa(void *d) {
    apr_xml_parser *x = d;
    free(x->buf);
    x->buf = NULL;
    for (int i = 0; i < x->npilha; i++) free(x->pilha[i]);
    free(x->pilha);
    x->pilha = NULL;
    x->npilha = x->cpilha = 0;
    x->ativo = 0;
    return APR_SUCCESS;
}
apr_xml_parser *apr_xml_parser_create(apr_pool_t *pool) {
    apr_xml_parser *x = apr_pcalloc(pool, sizeof *x);
    x->p = pool;
    x->doc = apr_pcalloc(pool, sizeof *x->doc);
    x->doc->namespaces = apr_array_make(pool, 5, sizeof(const char *));
    apr_xml_insert_uri(x->doc->namespaces, "DAV:");
    x->ativo = 1;
    apr_pool_cleanup_register(pool, x, parser_limpa, apr_pool_cleanup_null);
    return x;
}
static apr_status_t analisa(apr_xml_parser *x, const char *data, apr_size_t len, int final) {
    if (!x->ativo) x->error = XML_ERRO_FIM;
    else if (!x->xp_err) {
        if (x->len + len > x->cap) {
            apr_size_t c = x->cap ? x->cap : 4096;
            while (c < x->len + len) c *= 2;
            char *nb = realloc(x->buf, c);
            if (!nb) {
                x->error = XML_ERRO_EXPAT;
                x->xp_err = 1;
                return APR_EGENERAL;
            }
            x->buf = nb;
            x->cap = c;
        }
        memcpy(x->buf + x->len, data, len);
        x->len += len;
        if (processa(x, final) < 0) x->error = XML_ERRO_EXPAT;
    } else {
        /* o expat fica no mesmo erro; depois de parado, responde "parsing finished" */
        if (x->parado) x->xp_err = E_TERMINADO;
        x->error = XML_ERRO_EXPAT;
    }
    return x->error ? APR_EGENERAL : APR_SUCCESS;
}
apr_status_t apr_xml_parser_feed(apr_xml_parser *parser, const char *data, apr_size_t len) {
    return analisa(parser, data, len, 0);
}
apr_status_t apr_xml_parser_done(apr_xml_parser *parser, apr_xml_doc **pdoc) {
    apr_status_t st = analisa(parser, "", 0, 1);
    apr_pool_cleanup_run(parser->p, parser, parser_limpa);
    if (st) return st;
    if (pdoc) *pdoc = parser->doc;
    return APR_SUCCESS;
}
char *apr_xml_parser_geterror(apr_xml_parser *parser, char *errbuf, apr_size_t errbufsize) {
    int e = parser->error;
    const char *m;
    parser->error = 0;
    switch (e) {
    case 0: m = "No error."; break;
    case NS_ERRO_PREFIXO: m = "An undefined namespace prefix was used."; break;
    case NS_ERRO_DECL: m = "A namespace prefix was defined with an empty URI."; break;
    case XML_ERRO_EXPAT: {
        int c = parser->xp_err;
        const char *t = (c > 0 && c < (int)(sizeof msg_expat / sizeof *msg_expat)) ? msg_expat[c] : "";
        apr_snprintf(errbuf, errbufsize, "XML parser error code: %s (%d)", t, c);
        return errbuf;
    }
    case XML_ERRO_FIM: m = "The parser is not active."; break;
    default: m = "There was an unknown error within the XML body."; break;
    }
    apr_cpystrn(errbuf, m, errbufsize);
    return errbuf;
}
apr_status_t apr_xml_parse_file(apr_pool_t *p, apr_xml_parser **parser, apr_xml_doc **ppdoc, apr_file_t *xmlfd, apr_size_t buffer_length) {
    *parser = apr_xml_parser_create(p);
    if (!*parser) return APR_EGENERAL;
    char *buf = apr_palloc(p, buffer_length);
    apr_size_t n = buffer_length;
    apr_status_t st = apr_file_read(xmlfd, buf, &n);
    while (st == APR_SUCCESS) {
        st = apr_xml_parser_feed(*parser, buf, n);
        if (st != APR_SUCCESS) return st;
        n = buffer_length;
        st = apr_file_read(xmlfd, buf, &n);
    }
    if (st != APR_EOF) return st;
    st = apr_xml_parser_done(*parser, ppdoc);
    *parser = NULL;
    return st;
}
