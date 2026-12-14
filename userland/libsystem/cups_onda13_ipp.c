/*
 * mOS libSystem — o IPP do libcups (cups/ipp.h) de verdade, em memória: ipp_t com cabeçalho (versão, operação ou
 * status, request-id), a lista de atributos com os valores de todos os tipos do RFC 8010/8011 (inteiros, enums,
 * booleanos, datas, resoluções, faixas, strings com e sem idioma, octetString, coleções e os valores fora de
 * banda), busca com caminho "pai/membro", cópia, conversão de tipo e a codificação binária (ippReadIO/ippWriteIO,
 * ippReadFile/ippWriteFile, ippLength). Sem cupsd a mensagem não vai a um servidor, mas é montada, gravada e lida
 * como no macOS (arquivos de spool, testes, servidores IPP próprios).
 */
#include "cups_onda13.h"

typedef union {
    int integer;
    char boolean;
    ipp_uchar_t date[11];
    struct { int xres, yres; ipp_res_t units; } resolution;
    struct { int lower, upper; } range;
    struct { char *language, *text; } string;
    struct { int length; void *data; } unknown;
    ipp_t *collection;
} cups13_valor;

struct _ipp_attribute_s {
    ipp_attribute_t *next;
    ipp_tag_t group_tag, value_tag;     /* value_tag pode ter IPP_TAG_CUPS_CONST: strings não são copiadas */
    char *name;
    int num_values, alocados;
    cups13_valor *values;
};

struct _ipp_s {
    ipp_state_t state;
    ipp_uchar_t version[2];
    int op_status, request_id;
    ipp_attribute_t *attrs, *last, *current;
    ipp_tag_t curtag;
    int use;
    ipp_attribute_t **achados;          /* busca com caminho: lista dos atributos achados */
    int nachados, iachado;
};

#define TAG(a) ((ipp_tag_t)((a)->value_tag & IPP_TAG_CUPS_MASK))
#define CONSTANTE(a) (((a)->value_tag & IPP_TAG_CUPS_CONST) != 0)
static int eh_string(ipp_tag_t t) { return t == IPP_TAG_TEXTLANG || t == IPP_TAG_NAMELANG || (t >= IPP_TAG_TEXT && t <= IPP_TAG_MEMBERNAME); }
static int fora_de_banda(ipp_tag_t t) { return t >= IPP_TAG_UNSUPPORTED_VALUE && t <= IPP_TAG_ADMINDEFINE; }

/* ---------------------------------------------------------------- porta e cabeçalho */
static int cups13_porta_ipp;
int ippPort(void) {
    if (!cups13_porta_ipp) {
        const char *e = getenv("IPP_PORT");
        int p = e ? atoi(e) : 0;
        cups13_porta_ipp = p > 0 ? p : IPP_PORT;
    }
    return cups13_porta_ipp;
}
void ippSetPort(int p) { cups13_porta_ipp = p > 0 ? p : 0; }

ipp_t *ippNew(void) {
    ipp_t *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->state = IPP_STATE_IDLE;
    p->version[0] = 2; p->version[1] = 0;
    p->use = 1;
    return p;
}

static int cups13_req_id;
/* "pt_BR" -> "pt-br"; "C" e "POSIX" -> "en" */
static void codigo_idioma(const char *in, char *out, size_t n) {
    if (!in || !*in || !strcmp(in, "C") || !strcmp(in, "POSIX")) in = "en";
    size_t i = 0;
    for (; in[i] && in[i] != '.' && in[i] != '@' && i + 1 < n; i++) {
        char c = in[i];
        out[i] = c == '_' ? '-' : (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    }
    out[i] = 0;
}
/* o idioma do processo (cupsLangDefault), no formato do IPP */
static const char *idioma_padrao(char *b, size_t n) {
    cups_lang_t *l = cupsLangDefault();
    codigo_idioma(l && l->language[0] ? l->language : "en", b, n);
    return b;
}

ipp_t *ippNewRequest(ipp_op_t op) {
    ipp_t *p = ippNew();
    if (!p) return 0;
    p->op_status = op;
    p->request_id = ++cups13_req_id;
    char lang[64];
    ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_CHARSET, "attributes-charset", 0, "utf-8");
    ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_LANGUAGE, "attributes-natural-language", 0, idioma_padrao(lang, sizeof lang));
    return p;
}
ipp_t *ippNewResponse(ipp_t *req) {
    ipp_t *p = ippNew();
    if (!p) return 0;
    if (!req) return p;
    p->version[0] = req->version[0]; p->version[1] = req->version[1];
    p->request_id = req->request_id;
    p->op_status = IPP_STATUS_OK;
    ipp_attribute_t *a = req->attrs;
    if (a && a->name && !strcmp(a->name, "attributes-charset") && a->group_tag == IPP_TAG_OPERATION && TAG(a) == IPP_TAG_CHARSET)
        ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_CHARSET, "attributes-charset", 0, a->values[0].string.text);
    else ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_CHARSET, "attributes-charset", 0, "utf-8");
    a = a ? a->next : 0;
    if (a && a->name && !strcmp(a->name, "attributes-natural-language") && a->group_tag == IPP_TAG_OPERATION && TAG(a) == IPP_TAG_LANGUAGE)
        ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_LANGUAGE, "attributes-natural-language", 0, a->values[0].string.text);
    else ippAddString(p, IPP_TAG_OPERATION, IPP_TAG_LANGUAGE, "attributes-natural-language", 0, "en");
    return p;
}

/* ---------------------------------------------------------------- liberação */
static void libera_valores(ipp_attribute_t *a, int de, int n) {
    ipp_tag_t t = TAG(a);
    for (int i = de; i < de + n; i++) {
        cups13_valor *v = &a->values[i];
        if (eh_string(t)) {
            if (!CONSTANTE(a)) {
                free(v->string.text);
                if (i == 0 || v->string.language != a->values[0].string.language) free(v->string.language);
            }
        } else if (t == IPP_TAG_BEGIN_COLLECTION) ippDelete(v->collection);
        else if (t != IPP_TAG_INTEGER && t != IPP_TAG_ENUM && t != IPP_TAG_BOOLEAN && t != IPP_TAG_DATE &&
                 t != IPP_TAG_RESOLUTION && t != IPP_TAG_RANGE && !fora_de_banda(t) && t != IPP_TAG_NOTSETTABLE &&
                 t != IPP_TAG_ZERO) {
            if (!CONSTANTE(a)) free(v->unknown.data);     /* octetString e tags desconhecidas guardam os bytes */
        }
        memset(v, 0, sizeof *v);
    }
}
static void libera_attr(ipp_attribute_t *a) {
    libera_valores(a, 0, a->num_values);
    free(a->values);
    free(a->name);
    free(a);
}
void ippDelete(ipp_t *p) {
    if (!p) return;
    if (--p->use > 0) return;
    ipp_attribute_t *a = p->attrs, *n;
    for (; a; a = n) { n = a->next; libera_attr(a); }
    free(p->achados);
    free(p);
}
void ippDeleteAttribute(ipp_t *p, ipp_attribute_t *a) {
    if (!a) return;
    if (p) {
        ipp_attribute_t *prev = 0, *c;
        for (c = p->attrs; c && c != a; prev = c, c = c->next);
        if (!c) return;
        if (prev) prev->next = a->next; else p->attrs = a->next;
        if (p->last == a) p->last = prev;
        if (p->current == a) p->current = prev;
        free(p->achados); p->achados = 0; p->nachados = 0;
    }
    libera_attr(a);
}

/* ---------------------------------------------------------------- criação */
static ipp_attribute_t *novo_attr(ipp_t *p, const char *nome, ipp_tag_t grupo, ipp_tag_t tag, int n) {
    if (!p || n < 0) return 0;
    ipp_attribute_t *a = calloc(1, sizeof *a);
    if (!a) return 0;
    int aloc = n <= 1 ? 1 : n;
    a->values = calloc((size_t)aloc, sizeof(cups13_valor));
    if (!a->values) { free(a); return 0; }
    if (nome && !(a->name = strdup(nome))) { free(a->values); free(a); return 0; }
    a->alocados = aloc;
    a->num_values = n;
    a->group_tag = grupo;
    a->value_tag = tag;
    if (p->last) p->last->next = a; else p->attrs = a;
    p->last = p->current = a;
    return a;
}
/* garante o elemento 'el' (pode ser num_values, que acrescenta) e devolve o valor */
static cups13_valor *valor_em(ipp_attribute_t *a, int el) {
    if (el < a->num_values) return &a->values[el];
    if (el >= a->alocados) {
        int n = a->alocados < 8 ? 8 : a->alocados * 2;
        cups13_valor *nv = realloc(a->values, (size_t)n * sizeof *nv);
        if (!nv) return 0;
        memset(nv + a->alocados, 0, (size_t)(n - a->alocados) * sizeof *nv);
        a->values = nv; a->alocados = n;
    }
    a->num_values = el + 1;
    return &a->values[el];
}
static char *dup_ou(const char *s, int constante) { return !s ? 0 : constante ? (char *)s : strdup(s); }
static int grupo_ok(ipp_tag_t g) { return (g >= IPP_TAG_ZERO && g < IPP_TAG_UNSUPPORTED_VALUE && g != IPP_TAG_END) || g == IPP_TAG_ZERO; }

ipp_attribute_t *ippAddSeparator(ipp_t *p) { return novo_attr(p, 0, IPP_TAG_ZERO, IPP_TAG_ZERO, 0); }

ipp_attribute_t *ippAddIntegers(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, int n, const int *v) {
    tag = (ipp_tag_t)(tag & IPP_TAG_CUPS_MASK);
    if (!p || !nome || !grupo_ok(g) || n < 1 || (tag != IPP_TAG_INTEGER && tag != IPP_TAG_ENUM)) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, tag, n);
    if (a && v) for (int i = 0; i < n; i++) a->values[i].integer = v[i];
    return a;
}
ipp_attribute_t *ippAddInteger(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, int v) {
    return ippAddIntegers(p, g, tag, nome, 1, &v);
}
ipp_attribute_t *ippAddBooleans(ipp_t *p, ipp_tag_t g, const char *nome, int n, const char *v) {
    if (!p || !nome || !grupo_ok(g) || n < 1) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_BOOLEAN, n);
    if (a && v) for (int i = 0; i < n; i++) a->values[i].boolean = v[i];
    return a;
}
ipp_attribute_t *ippAddBoolean(ipp_t *p, ipp_tag_t g, const char *nome, char v) { return ippAddBooleans(p, g, nome, 1, &v); }
ipp_attribute_t *ippAddDate(ipp_t *p, ipp_tag_t g, const char *nome, const ipp_uchar_t *v) {
    if (!p || !nome || !v || !grupo_ok(g)) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_DATE, 1);
    if (a) memcpy(a->values[0].date, v, 11);
    return a;
}
ipp_attribute_t *ippAddRanges(ipp_t *p, ipp_tag_t g, const char *nome, int n, const int *lo, const int *hi) {
    if (!p || !nome || !grupo_ok(g) || n < 1) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_RANGE, n);
    if (a && lo && hi) for (int i = 0; i < n; i++) { a->values[i].range.lower = lo[i]; a->values[i].range.upper = hi[i]; }
    return a;
}
ipp_attribute_t *ippAddRange(ipp_t *p, ipp_tag_t g, const char *nome, int lo, int hi) { return ippAddRanges(p, g, nome, 1, &lo, &hi); }
ipp_attribute_t *ippAddResolutions(ipp_t *p, ipp_tag_t g, const char *nome, int n, ipp_res_t u, const int *x, const int *y) {
    if (!p || !nome || !grupo_ok(g) || n < 1 || u < IPP_RES_PER_INCH || u > IPP_RES_PER_CM) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_RESOLUTION, n);
    if (a && x && y) for (int i = 0; i < n; i++) { a->values[i].resolution.xres = x[i]; a->values[i].resolution.yres = y[i]; a->values[i].resolution.units = u; }
    return a;
}
ipp_attribute_t *ippAddResolution(ipp_t *p, ipp_tag_t g, const char *nome, ipp_res_t u, int x, int y) {
    return ippAddResolutions(p, g, nome, 1, u, &x, &y);
}
ipp_attribute_t *ippAddOctetString(ipp_t *p, ipp_tag_t g, const char *nome, const void *d, int n) {
    if (!p || !nome || !grupo_ok(g) || n < 0 || n > IPP_MAX_LENGTH) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_STRING, 1);
    if (!a) return 0;
    a->values[0].unknown.length = n;
    if (d && n) {
        if (!(a->values[0].unknown.data = malloc((size_t)n))) { ippDeleteAttribute(p, a); return 0; }
        memcpy(a->values[0].unknown.data, d, (size_t)n);
    }
    return a;
}
ipp_attribute_t *ippAddOutOfBand(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome) {
    tag = (ipp_tag_t)(tag & IPP_TAG_CUPS_MASK);
    if (!p || !nome || !grupo_ok(g) || !(fora_de_banda(tag) || tag == IPP_TAG_NOTSETTABLE)) return 0;
    return novo_attr(p, nome, g, tag, 1);
}
ipp_attribute_t *ippAddCollections(ipp_t *p, ipp_tag_t g, const char *nome, int n, const ipp_t **v) {
    if (!p || !nome || !grupo_ok(g) || n < 1) return 0;
    ipp_attribute_t *a = novo_attr(p, nome, g, IPP_TAG_BEGIN_COLLECTION, n);
    if (a && v) for (int i = 0; i < n; i++) { a->values[i].collection = (ipp_t *)v[i]; if (v[i]) ((ipp_t *)v[i])->use++; }
    return a;
}
ipp_attribute_t *ippAddCollection(ipp_t *p, ipp_tag_t g, const char *nome, ipp_t *v) {
    const ipp_t *u = v;
    return ippAddCollections(p, g, nome, 1, &u);
}

/* charset e naturalLanguage são guardados no formato do IPP (minúsculas, '-') */
static char *normaliza(ipp_tag_t t, const char *s, int constante) {
    if (!s) return 0;
    if (t == IPP_TAG_LANGUAGE || t == IPP_TAG_CHARSET) {
        char b[IPP_MAX_LANGUAGE];
        if (t == IPP_TAG_LANGUAGE) codigo_idioma(s, b, sizeof b);
        else { size_t i = 0; for (; s[i] && i + 1 < sizeof b; i++) b[i] = (s[i] >= 'A' && s[i] <= 'Z') ? (char)(s[i] + 32) : s[i]; b[i] = 0; }
        if (strcmp(b, s)) return strdup(b);
    }
    return dup_ou(s, constante);
}
ipp_attribute_t *ippAddStrings(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, int n, const char *lang,
                               const char *const *v) {
    ipp_tag_t t = (ipp_tag_t)(tag & IPP_TAG_CUPS_MASK);
    int c = (tag & IPP_TAG_CUPS_CONST) != 0;
    if (!p || !nome || !grupo_ok(g) || n < 1 || !eh_string(t)) return 0;
    if ((t == IPP_TAG_LANGUAGE || t == IPP_TAG_CHARSET)) c = 0, tag = t;     /* o valor pode ser reescrito */
    ipp_attribute_t *a = novo_attr(p, nome, g, tag, n);
    if (!a) return 0;
    char codigo[IPP_MAX_LANGUAGE];
    char *l = 0;
    if (lang) { codigo_idioma(lang, codigo, sizeof codigo); l = c && !strcmp(codigo, lang) ? (char *)lang : strdup(codigo); }
    for (int i = 0; i < n; i++) {
        a->values[i].string.language = i == 0 ? l : a->values[0].string.language;
        a->values[i].string.text = v ? normaliza(t, v[i], c) : 0;
    }
    return a;
}
ipp_attribute_t *ippAddString(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, const char *lang, const char *v) {
    return ippAddStrings(p, g, tag, nome, 1, lang, &v);
}
ipp_attribute_t *ippAddStringfv(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, const char *lang, const char *fmt, va_list ap) {
    ipp_tag_t t = (ipp_tag_t)(tag & IPP_TAG_CUPS_MASK);
    if (!p || !nome || !fmt || !grupo_ok(g) || !eh_string(t)) return 0;
    char b[IPP_MAX_TEXT + 1];
    vsnprintf(b, sizeof b, fmt, ap);
    return ippAddString(p, g, t, nome, lang, b);   /* o texto formatado não é constante */
}
ipp_attribute_t *ippAddStringf(ipp_t *p, ipp_tag_t g, ipp_tag_t tag, const char *nome, const char *lang, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    ipp_attribute_t *a = ippAddStringfv(p, g, tag, nome, lang, fmt, ap);
    va_end(ap);
    return a;
}

/* ---------------------------------------------------------------- leitura dos campos */
int ippGetCount(ipp_attribute_t *a) { return a ? a->num_values : 0; }
const char *ippGetName(ipp_attribute_t *a) { return a ? a->name : 0; }
ipp_tag_t ippGetGroupTag(ipp_attribute_t *a) { return a ? a->group_tag : IPP_TAG_CUPS_INVALID; }
ipp_tag_t ippGetValueTag(ipp_attribute_t *a) { return a ? TAG(a) : IPP_TAG_CUPS_INVALID; }
#define EL_OK(a, el) ((a) && (el) >= 0 && (el) < (a)->num_values)
int ippGetBoolean(ipp_attribute_t *a, int el) { return EL_OK(a, el) && TAG(a) == IPP_TAG_BOOLEAN ? a->values[el].boolean : 0; }
int ippGetInteger(ipp_attribute_t *a, int el) {
    return EL_OK(a, el) && (TAG(a) == IPP_TAG_INTEGER || TAG(a) == IPP_TAG_ENUM) ? a->values[el].integer : 0;
}
const ipp_uchar_t *ippGetDate(ipp_attribute_t *a, int el) { return EL_OK(a, el) && TAG(a) == IPP_TAG_DATE ? a->values[el].date : 0; }
int ippGetRange(ipp_attribute_t *a, int el, int *hi) {
    if (!EL_OK(a, el) || TAG(a) != IPP_TAG_RANGE) { if (hi) *hi = -1; return -1; }
    if (hi) *hi = a->values[el].range.upper;
    return a->values[el].range.lower;
}
int ippGetResolution(ipp_attribute_t *a, int el, int *y, ipp_res_t *u) {
    if (!EL_OK(a, el) || TAG(a) != IPP_TAG_RESOLUTION) { if (y) *y = 0; if (u) *u = (ipp_res_t)0; return 0; }
    if (y) *y = a->values[el].resolution.yres;
    if (u) *u = a->values[el].resolution.units;
    return a->values[el].resolution.xres;
}
const char *ippGetString(ipp_attribute_t *a, int el, const char **lang) {
    if (!EL_OK(a, el) || !eh_string(TAG(a))) { if (lang) *lang = 0; return 0; }
    if (lang) *lang = a->values[el].string.language ? a->values[el].string.language : a->values[0].string.language;
    return a->values[el].string.text;
}
void *ippGetOctetString(ipp_attribute_t *a, int el, int *n) {
    if (!EL_OK(a, el) || TAG(a) != IPP_TAG_STRING) { if (n) *n = 0; return 0; }
    if (n) *n = a->values[el].unknown.length;
    return a->values[el].unknown.data;
}
ipp_t *ippGetCollection(ipp_attribute_t *a, int el) {
    return EL_OK(a, el) && TAG(a) == IPP_TAG_BEGIN_COLLECTION ? a->values[el].collection : 0;
}
ipp_op_t ippGetOperation(ipp_t *p) { return p ? (ipp_op_t)p->op_status : IPP_OP_CUPS_INVALID; }
ipp_status_t ippGetStatusCode(ipp_t *p) { return p ? (ipp_status_t)p->op_status : IPP_STATUS_ERROR_INTERNAL; }
int ippGetRequestId(ipp_t *p) { return p ? p->request_id : -1; }
ipp_state_t ippGetState(ipp_t *p) { return p ? p->state : IPP_STATE_IDLE; }
int ippGetVersion(ipp_t *p, int *menor) {
    if (!p) { if (menor) *menor = -1; return -1; }
    if (menor) *menor = p->version[1];
    return p->version[0];
}

/* ---------------------------------------------------------------- cabeçalho */
int ippSetOperation(ipp_t *p, ipp_op_t op) { if (!p) return 0; p->op_status = op; return 1; }
int ippSetStatusCode(ipp_t *p, ipp_status_t st) { if (!p) return 0; p->op_status = st; return 1; }
int ippSetRequestId(ipp_t *p, int id) { if (!p || id <= 0) return 0; p->request_id = id; return 1; }
int ippSetState(ipp_t *p, ipp_state_t st) { if (!p) return 0; p->state = st; p->current = 0; return 1; }
int ippSetVersion(ipp_t *p, int maior, int menor) {
    if (!p || maior < 0 || menor < 0) return 0;
    p->version[0] = (ipp_uchar_t)maior; p->version[1] = (ipp_uchar_t)menor;
    return 1;
}

/* ---------------------------------------------------------------- iteração e busca */
ipp_attribute_t *ippFirstAttribute(ipp_t *p) { if (!p) return 0; return p->current = p->attrs; }
ipp_attribute_t *ippNextAttribute(ipp_t *p) { if (!p || !p->current) return 0; return p->current = p->current->next; }

static int tag_casa(ipp_attribute_t *a, ipp_tag_t tipo) {
    ipp_tag_t t = TAG(a);
    tipo = (ipp_tag_t)(tipo & IPP_TAG_CUPS_MASK);
    return tipo == IPP_TAG_ZERO || t == tipo || (t == IPP_TAG_TEXTLANG && tipo == IPP_TAG_TEXT) ||
           (t == IPP_TAG_NAMELANG && tipo == IPP_TAG_NAME);
}
static void acha_caminho(ipp_t *raiz, ipp_t *col, const char *caminho, ipp_tag_t tipo) {
    const char *barra = strchr(caminho, '/');
    size_t L = barra ? (size_t)(barra - caminho) : strlen(caminho);
    for (ipp_attribute_t *a = col->attrs; a; a = a->next) {
        if (!a->name || strlen(a->name) != L || strncmp(a->name, caminho, L)) continue;
        if (!barra) {
            if (!tag_casa(a, tipo)) continue;
            ipp_attribute_t **n = realloc(raiz->achados, (size_t)(raiz->nachados + 1) * sizeof *n);
            if (!n) return;
            raiz->achados = n;
            raiz->achados[raiz->nachados++] = a;
        } else if (TAG(a) == IPP_TAG_BEGIN_COLLECTION) {
            for (int i = 0; i < a->num_values; i++) if (a->values[i].collection) acha_caminho(raiz, a->values[i].collection, barra + 1, tipo);
        }
    }
}
ipp_attribute_t *ippFindNextAttribute(ipp_t *p, const char *nome, ipp_tag_t tipo) {
    if (!p || !nome) return 0;
    if (strchr(nome, '/')) {
        if (p->iachado < p->nachados) return p->current = p->achados[p->iachado++];
        p->current = 0;
        return 0;
    }
    ipp_attribute_t *a = p->current ? p->current->next : p->attrs;
    for (; a; a = a->next) if (a->name && !strcasecmp(a->name, nome) && tag_casa(a, tipo)) return p->current = a;
    p->current = 0;
    return 0;
}
ipp_attribute_t *ippFindAttribute(ipp_t *p, const char *nome, ipp_tag_t tipo) {
    if (!p || !nome) return 0;
    p->current = 0;
    if (strchr(nome, '/')) {
        free(p->achados); p->achados = 0; p->nachados = 0; p->iachado = 0;
        acha_caminho(p, p, nome, tipo);
    }
    return ippFindNextAttribute(p, nome, tipo);
}

int ippContainsInteger(ipp_attribute_t *a, int v) {
    if (!a) return 0;
    ipp_tag_t t = TAG(a);
    for (int i = 0; i < a->num_values; i++) {
        if ((t == IPP_TAG_INTEGER || t == IPP_TAG_ENUM) && a->values[i].integer == v) return 1;
        if (t == IPP_TAG_RANGE && v >= a->values[i].range.lower && v <= a->values[i].range.upper) return 1;
    }
    return 0;
}
int ippContainsString(ipp_attribute_t *a, const char *v) {
    if (!a || !v) return 0;
    ipp_tag_t t = TAG(a);
    int sensivel;
    switch (t) {
    case IPP_TAG_CHARSET: case IPP_TAG_KEYWORD: case IPP_TAG_LANGUAGE: case IPP_TAG_URI: case IPP_TAG_URISCHEME: sensivel = 1; break;
    case IPP_TAG_MIMETYPE: case IPP_TAG_NAME: case IPP_TAG_NAMELANG: case IPP_TAG_TEXT: case IPP_TAG_TEXTLANG: sensivel = 0; break;
    default: return 0;
    }
    for (int i = 0; i < a->num_values; i++) {
        const char *s = a->values[i].string.text;
        if (s && (sensivel ? !strcmp(v, s) : !strcasecmp(v, s))) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- cópia */
static int copia_valores(ipp_attribute_t *d, ipp_attribute_t *s, int rapida) {
    ipp_tag_t t = TAG(s);
    for (int i = 0; i < s->num_values; i++) {
        cups13_valor *dv = &d->values[i], *sv = &s->values[i];
        if (eh_string(t)) {
            if (i == 0) dv->string.language = sv->string.language ? strdup(sv->string.language) : 0;
            else dv->string.language = d->values[0].string.language;
            dv->string.text = sv->string.text ? strdup(sv->string.text) : 0;
        } else if (t == IPP_TAG_BEGIN_COLLECTION) {
            if (rapida || !sv->collection) { dv->collection = sv->collection; if (sv->collection) sv->collection->use++; }
            else {
                dv->collection = ippNew();
                if (!dv->collection || !ippCopyAttributes(dv->collection, sv->collection, 0, 0, 0)) return 0;
            }
        } else if (t == IPP_TAG_INTEGER || t == IPP_TAG_ENUM || t == IPP_TAG_BOOLEAN || t == IPP_TAG_DATE ||
                   t == IPP_TAG_RESOLUTION || t == IPP_TAG_RANGE || fora_de_banda(t) || t == IPP_TAG_NOTSETTABLE) {
            *dv = *sv;
        } else {                                       /* octetString e tags desconhecidas: bytes */
            dv->unknown.length = sv->unknown.length;
            if (sv->unknown.length && sv->unknown.data) {
                if (!(dv->unknown.data = malloc((size_t)sv->unknown.length))) return 0;
                memcpy(dv->unknown.data, sv->unknown.data, (size_t)sv->unknown.length);
            }
        }
    }
    return 1;
}
ipp_attribute_t *ippCopyAttribute(ipp_t *dst, ipp_attribute_t *s, int rapida) {
    if (!dst || !s) return 0;
    ipp_attribute_t *d = novo_attr(dst, s->name, s->group_tag, TAG(s), s->num_values);   /* as strings ficam com cópia */
    if (!d) return 0;
    if (!copia_valores(d, s, rapida)) { ippDeleteAttribute(dst, d); return 0; }
    return d;
}
int ippCopyAttributes(ipp_t *dst, ipp_t *src, int rapida, ipp_copycb_t cb, void *ctx) {
    if (!dst || !src) return 0;
    for (ipp_attribute_t *a = src->attrs; a; a = a->next) {
        if (!a->name) continue;
        if (cb && !cb(ctx, dst, a)) continue;
        if (!ippCopyAttribute(dst, a, rapida)) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- alteração */
static int pode_mudar(ipp_t *p, ipp_attribute_t **a, int el) {
    return p && a && *a && el >= 0 && el <= (*a)->num_values;
}
static int sem_valor(ipp_attribute_t *a) { return TAG(a) == IPP_TAG_UNKNOWN || TAG(a) == IPP_TAG_NOVALUE; }
static cups13_valor *prepara(ipp_attribute_t *a, int el, ipp_tag_t novo) {
    if (sem_valor(a)) { a->num_values = 0; a->value_tag = novo; if (el > 0) return 0; }
    return valor_em(a, el);
}
int ippSetBoolean(ipp_t *p, ipp_attribute_t **a, int el, int v) {
    if (!pode_mudar(p, a, el) || (TAG(*a) != IPP_TAG_BOOLEAN && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_BOOLEAN);
    if (!x) return 0;
    x->boolean = (char)(v != 0);
    return 1;
}
int ippSetInteger(ipp_t *p, ipp_attribute_t **a, int el, int v) {
    if (!pode_mudar(p, a, el) || (TAG(*a) != IPP_TAG_INTEGER && TAG(*a) != IPP_TAG_ENUM && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_INTEGER);
    if (!x) return 0;
    x->integer = v;
    return 1;
}
int ippSetDate(ipp_t *p, ipp_attribute_t **a, int el, const ipp_uchar_t *v) {
    if (!pode_mudar(p, a, el) || !v || (TAG(*a) != IPP_TAG_DATE && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_DATE);
    if (!x) return 0;
    memcpy(x->date, v, 11);
    return 1;
}
int ippSetRange(ipp_t *p, ipp_attribute_t **a, int el, int lo, int hi) {
    if (!pode_mudar(p, a, el) || lo > hi || (TAG(*a) != IPP_TAG_RANGE && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_RANGE);
    if (!x) return 0;
    x->range.lower = lo; x->range.upper = hi;
    return 1;
}
int ippSetResolution(ipp_t *p, ipp_attribute_t **a, int el, ipp_res_t u, int xr, int yr) {
    if (!pode_mudar(p, a, el) || u < IPP_RES_PER_INCH || u > IPP_RES_PER_CM || xr <= 0 || yr <= 0 ||
        (TAG(*a) != IPP_TAG_RESOLUTION && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_RESOLUTION);
    if (!x) return 0;
    x->resolution.xres = xr; x->resolution.yres = yr; x->resolution.units = u;
    return 1;
}
int ippSetCollection(ipp_t *p, ipp_attribute_t **a, int el, ipp_t *col) {
    if (!pode_mudar(p, a, el) || !col || (TAG(*a) != IPP_TAG_BEGIN_COLLECTION && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_BEGIN_COLLECTION);
    if (!x) return 0;
    ipp_t *c = ippNew();                         /* o macOS guarda uma cópia */
    if (!c) return 0;
    ippCopyAttributes(c, col, 0, 0, 0);
    if (el < (*a)->num_values - 1 || x->collection) ippDelete(x->collection);
    x->collection = c;
    return 1;
}
int ippSetOctetString(ipp_t *p, ipp_attribute_t **a, int el, const void *d, int n) {
    if (!pode_mudar(p, a, el) || n < 0 || n > IPP_MAX_LENGTH || (TAG(*a) != IPP_TAG_STRING && !sem_valor(*a))) return 0;
    cups13_valor *x = prepara(*a, el, IPP_TAG_STRING);
    if (!x) return 0;
    void *c = 0;
    if (n) {
        if (!(c = malloc((size_t)n))) return 0;
        memcpy(c, d, (size_t)n);
    }
    if (!CONSTANTE(*a)) free(x->unknown.data);
    (*a)->value_tag = TAG(*a);
    x->unknown.data = c; x->unknown.length = n;
    return 1;
}
int ippSetString(ipp_t *p, ipp_attribute_t **a, int el, const char *s) {
    if (!pode_mudar(p, a, el) || !s || (!eh_string(TAG(*a)) && !sem_valor(*a))) return 0;
    if (sem_valor(*a)) { (*a)->num_values = 0; (*a)->value_tag = IPP_TAG_KEYWORD; if (el > 0) return 0; }
    char *c = normaliza(TAG(*a), s, 0);
    if (!c) return 0;
    if (CONSTANTE(*a)) {                         /* passa a ter cópias próprias */
        ipp_attribute_t *x = *a;
        for (int i = 0; i < x->num_values; i++) {
            x->values[i].string.text = x->values[i].string.text ? strdup(x->values[i].string.text) : 0;
            if (i == 0 && x->values[0].string.language) x->values[0].string.language = strdup(x->values[0].string.language);
            else if (i) x->values[i].string.language = x->values[0].string.language;
        }
        x->value_tag = TAG(x);
    }
    int novo = el == (*a)->num_values;
    cups13_valor *x = valor_em(*a, el);
    if (!x) { free(c); return 0; }
    if (novo) x->string.language = el ? (*a)->values[0].string.language : 0;
    else free(x->string.text);
    x->string.text = c;
    return 1;
}
int ippSetStringfv(ipp_t *p, ipp_attribute_t **a, int el, const char *fmt, va_list ap) {
    if (!fmt) return 0;
    char b[IPP_MAX_TEXT + 1];
    vsnprintf(b, sizeof b, fmt, ap);
    return ippSetString(p, a, el, b);
}
int ippSetStringf(ipp_t *p, ipp_attribute_t **a, int el, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = ippSetStringfv(p, a, el, fmt, ap);
    va_end(ap);
    return r;
}
int ippSetGroupTag(ipp_t *p, ipp_attribute_t **a, ipp_tag_t g) {
    if (!p || !a || !*a || g < IPP_TAG_ZERO || g >= IPP_TAG_UNSUPPORTED_VALUE) return 0;
    (*a)->group_tag = g;
    return 1;
}
int ippSetName(ipp_t *p, ipp_attribute_t **a, const char *nome) {
    if (!p || !a || !*a) return 0;
    char *n = nome ? strdup(nome) : 0;
    if (nome && !n) return 0;
    free((*a)->name);
    (*a)->name = n;
    return 1;
}
int ippSetValueTag(ipp_t *p, ipp_attribute_t **a, ipp_tag_t tag) {
    if (!p || !a || !*a) return 0;
    ipp_attribute_t *x = *a;
    ipp_tag_t atual = TAG(x);
    tag = (ipp_tag_t)(tag & IPP_TAG_CUPS_MASK);
    if (atual == tag) return 1;
    switch (tag) {
    case IPP_TAG_UNSUPPORTED_VALUE: case IPP_TAG_DEFAULT: case IPP_TAG_UNKNOWN: case IPP_TAG_NOVALUE:
    case IPP_TAG_NOTSETTABLE: case IPP_TAG_DELETEATTR: case IPP_TAG_ADMINDEFINE:
        libera_valores(x, 0, x->num_values);
        x->num_values = 0;
        x->value_tag = tag;
        return 1;
    case IPP_TAG_RANGE:
        if (atual != IPP_TAG_INTEGER) return 0;
        for (int i = 0; i < x->num_values; i++) { int v = x->values[i].integer; x->values[i].range.lower = x->values[i].range.upper = v; }
        x->value_tag = tag;
        return 1;
    case IPP_TAG_INTEGER: case IPP_TAG_ENUM:
        if (atual != IPP_TAG_INTEGER && atual != IPP_TAG_ENUM) return 0;
        x->value_tag = tag;
        return 1;
    case IPP_TAG_NAME:
        if (atual != IPP_TAG_KEYWORD) return 0;
        x->value_tag = (ipp_tag_t)(tag | (x->value_tag & IPP_TAG_CUPS_CONST));
        return 1;
    case IPP_TAG_NAMELANG: case IPP_TAG_TEXTLANG: {
        if (tag == IPP_TAG_NAMELANG && atual != IPP_TAG_NAME && atual != IPP_TAG_KEYWORD) return 0;
        if (tag == IPP_TAG_TEXTLANG && atual != IPP_TAG_TEXT) return 0;
        if (x->num_values && !x->values[0].string.language) {
            ipp_attribute_t *l = p->attrs ? p->attrs->next : 0;
            char cod[64];
            const char *lang = l && l->name && !strcmp(l->name, "attributes-natural-language") && TAG(l) == IPP_TAG_LANGUAGE ?
                               l->values[0].string.text : idioma_padrao(cod, sizeof cod);
            char *c = strdup(lang ? lang : "en");
            if (!c) return 0;
            if (CONSTANTE(x)) {
                for (int i = 0; i < x->num_values; i++) x->values[i].string.text = x->values[i].string.text ? strdup(x->values[i].string.text) : 0;
            }
            for (int i = 0; i < x->num_values; i++) x->values[i].string.language = c;
        }
        x->value_tag = tag;
        return 1;
    }
    case IPP_TAG_TEXT:
        if (atual != IPP_TAG_NAME && atual != IPP_TAG_KEYWORD && atual != IPP_TAG_URI && atual != IPP_TAG_URISCHEME &&
            atual != IPP_TAG_LANGUAGE && atual != IPP_TAG_MIMETYPE) return 0;
        x->value_tag = (ipp_tag_t)(tag | (x->value_tag & IPP_TAG_CUPS_CONST));
        return 1;
    default:
        return 0;
    }
}
int ippDeleteValues(ipp_t *p, ipp_attribute_t **a, int el, int n) {
    if (!p || !a || !*a || el < 0 || el >= (*a)->num_values || n <= 0 || el + n > (*a)->num_values) return 0;
    if (n == (*a)->num_values) { ippDeleteAttribute(p, *a); *a = 0; return 1; }
    ipp_attribute_t *x = *a;
    int lang0 = eh_string(TAG(x)) && el == 0;
    char *l = lang0 ? x->values[0].string.language : 0;
    if (lang0) for (int i = 0; i < n; i++) if (i) x->values[i].string.language = 0;
    if (lang0) {                                  /* o idioma do primeiro valor é compartilhado: preserva */
        for (int i = el; i < el + n; i++) { if (!CONSTANTE(x)) free(x->values[i].string.text); x->values[i].string.text = 0; }
    } else libera_valores(x, el, n);
    memmove(x->values + el, x->values + el + n, (size_t)(x->num_values - el - n) * sizeof *x->values);
    x->num_values -= n;
    if (lang0) x->values[0].string.language = l;
    return 1;
}

/* ---------------------------------------------------------------- datas (RFC 2579) */
time_t ippDateToTime(const ipp_uchar_t *d) {
    if (!d) return 0;
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = ((d[0] << 8) | d[1]) - 1900;
    tm.tm_mon = d[2] - 1; tm.tm_mday = d[3];
    tm.tm_hour = d[4]; tm.tm_min = d[5]; tm.tm_sec = d[6];
    time_t t = timegm(&tm);
    long desl = d[9] * 3600L + d[10] * 60L;
    return d[8] == '-' ? t + desl : t - desl;
}
const ipp_uchar_t *ippTimeToDate(time_t t) {
    static ipp_uchar_t d[11];
    struct tm tm;
    gmtime_r(&t, &tm);
    int a = tm.tm_year + 1900;
    d[0] = (ipp_uchar_t)(a >> 8); d[1] = (ipp_uchar_t)a;
    d[2] = (ipp_uchar_t)(tm.tm_mon + 1); d[3] = (ipp_uchar_t)tm.tm_mday;
    d[4] = (ipp_uchar_t)tm.tm_hour; d[5] = (ipp_uchar_t)tm.tm_min; d[6] = (ipp_uchar_t)tm.tm_sec;
    d[7] = 0; d[8] = '+'; d[9] = 0; d[10] = 0;
    return d;
}

/* ---------------------------------------------------------------- texto de um atributo */
typedef struct { char *b, *p, *fim; size_t total; } saida13;
static void poe(saida13 *s, const char *x, size_t n) {
    for (size_t i = 0; i < n; i++) { if (s->p < s->fim) *s->p++ = x[i]; }
    s->total += n;
}
static void poes(saida13 *s, const char *x) { poe(s, x, strlen(x)); }
static void poef(saida13 *s, const char *fmt, ...) {
    char t[128];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n > 0) poe(s, t, (size_t)n < sizeof t ? (size_t)n : sizeof t - 1);
}
static void texto_col(saida13 *s, ipp_t *c);
static void texto_valores(saida13 *s, ipp_attribute_t *a) {
    ipp_tag_t t = TAG(a);
    for (int i = 0; i < a->num_values; i++) {
        cups13_valor *v = &a->values[i];
        if (i) poe(s, ",", 1);
        switch (t) {
        case IPP_TAG_ENUM: poes(s, ippEnumString(a->name, v->integer)); break;
        case IPP_TAG_INTEGER: poef(s, "%d", v->integer); break;
        case IPP_TAG_BOOLEAN: poes(s, v->boolean ? "true" : "false"); break;
        case IPP_TAG_RANGE: poef(s, "%d-%d", v->range.lower, v->range.upper); break;
        case IPP_TAG_RESOLUTION:
            if (v->resolution.xres == v->resolution.yres) poef(s, "%d%s", v->resolution.xres, v->resolution.units == IPP_RES_PER_INCH ? "dpi" : "dpcm");
            else poef(s, "%dx%d%s", v->resolution.xres, v->resolution.yres, v->resolution.units == IPP_RES_PER_INCH ? "dpi" : "dpcm");
            break;
        case IPP_TAG_DATE: {
            const ipp_uchar_t *d = v->date;
            /* deslocamento zero sai como "Z", como no CUPS */
            if (!d[9] && !d[10]) poef(s, "%04d-%02d-%02dT%02d:%02d:%02dZ", (d[0] << 8) | d[1], d[2], d[3], d[4], d[5], d[6]);
            else poef(s, "%04d-%02d-%02dT%02d:%02d:%02d%c%02d%02d", (d[0] << 8) | d[1], d[2], d[3], d[4], d[5], d[6],
                      d[8] ? d[8] : '+', d[9], d[10]);
            break;
        }
        case IPP_TAG_BEGIN_COLLECTION: texto_col(s, v->collection); break;
        case IPP_TAG_STRING: {
            const unsigned char *d = v->unknown.data;
            for (int k = 0; k < v->unknown.length; k++) {
                if (d[k] == '\\' || d[k] == '\"') { poe(s, "\\", 1); poe(s, (const char *)d + k, 1); }
                else if (d[k] < ' ' || d[k] >= 0x7f) poef(s, "\\%03o", d[k]);
                else poe(s, (const char *)d + k, 1);
            }
            break;
        }
        default:
            if (eh_string(t)) {
                const char *x = v->string.text ? v->string.text : "";
                for (; *x; x++) {
                    if (*x == '\\' || *x == '\"' || *x == '[') poe(s, "\\", 1);
                    poe(s, x, 1);
                }
            } else if (!fora_de_banda(t) && t != IPP_TAG_NOTSETTABLE) {
                poes(s, "<");
                for (int k = 0; k < v->unknown.length; k++) poef(s, "%02X", ((unsigned char *)v->unknown.data)[k]);
                poes(s, ">");
            } else poes(s, ippTagString(t));
        }
    }
    if (!a->num_values && (fora_de_banda(t) || t == IPP_TAG_NOTSETTABLE)) poes(s, ippTagString(t));
}
static void texto_col(saida13 *s, ipp_t *c) {
    poe(s, "{", 1);
    int primeiro = 1;
    for (ipp_attribute_t *a = c ? c->attrs : 0; a; a = a->next) {
        if (!a->name) continue;
        if (!primeiro) poe(s, " ", 1);
        primeiro = 0;
        poes(s, a->name);
        poe(s, "=", 1);
        texto_valores(s, a);
    }
    poe(s, "}", 1);
}
size_t ippAttributeString(ipp_attribute_t *a, char *b, size_t n) {
    if (!a || !a->name) { if (b && n) *b = 0; return 0; }
    saida13 s = {b, b, b && n ? b + n - 1 : b, 0};
    texto_valores(&s, a);
    if (b && n) *s.p = 0;
    return s.total;
}

/* ---------------------------------------------------------------- requested-attributes */
#include "cups_onda13_reqgrupos.inc"
cups_array_t *ippCreateRequestedArray(ipp_t *req) {
    if (!req) return 0;
    ipp_attribute_t *ra = ippFindAttribute(req, "requested-attributes", IPP_TAG_KEYWORD);
    if (!ra) return 0;
    for (int i = 0; i < ra->num_values; i++) if (ra->values[i].string.text && !strcmp(ra->values[i].string.text, "all")) return 0;
    cups_array_t *arr = cups13_array_strings();
    if (!arr) return 0;
    for (int i = 0; i < ra->num_values; i++) {
        const char *v = ra->values[i].string.text;
        if (!v) continue;
        const char *lista = 0;
        for (size_t g = 0; g < sizeof cups13_grupos_req / sizeof *cups13_grupos_req; g++)
            if (!strcmp(v, cups13_grupos_req[g].grupo)) { lista = cups13_grupos_req[g].nomes; break; }
        if (!lista) { if (!cupsArrayFind(arr, (void *)v)) cupsArrayAdd(arr, (void *)v); continue; }
        while (*lista) {
            char nome[128];
            size_t k = 0;
            while (lista[k] && lista[k] != ' ' && k + 1 < sizeof nome) { nome[k] = lista[k]; k++; }
            nome[k] = 0;
            lista += k;
            while (*lista == ' ') lista++;
            if (*nome && !cupsArrayFind(arr, nome)) cupsArrayAdd(arr, nome);
        }
    }
    return arr;
}

/* ---------------------------------------------------------------- validação (RFC 8011, seção 5.1) */
static int utf8_ok(const char *s, size_t max) {
    const unsigned char *p = (const unsigned char *)s;
    size_t n = 0;
    while (*p) {
        int k = *p < 0x80 ? 0 : (*p & 0xe0) == 0xc0 ? 1 : (*p & 0xf0) == 0xe0 ? 2 : (*p & 0xf8) == 0xf0 ? 3 : -1;
        if (k < 0) return 0;
        if (*p < 0x80 && *p < ' ' && *p != '\t' && *p != '\n' && *p != '\r') return 0;
        p++;
        for (int i = 0; i < k; i++, p++) if ((*p & 0xc0) != 0x80) return 0;
        n += (size_t)k + 1;
    }
    return n <= max;
}
static int chars_ok(const char *s, const char *extra, int maiusc, size_t max) {
    size_t n = 0;
    for (; *s; s++, n++) {
        char c = *s;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (maiusc && c >= 'A' && c <= 'Z') || strchr(extra, c)) continue;
        return 0;
    }
    return n && n <= max;
}
int ippValidateAttribute(ipp_attribute_t *a) {
    if (!a || !a->name) return 1;                 /* separador */
    {
        const char *n = a->name;
        if (!*n || strlen(n) > IPP_MAX_NAME - 1) return 0;
        for (; *n; n++) if (!((*n >= 'a' && *n <= 'z') || (*n >= 'A' && *n <= 'Z') || (*n >= '0' && *n <= '9') || *n == '-' || *n == '.' || *n == '_')) return 0;
    }
    ipp_tag_t t = TAG(a);
    for (int i = 0; i < a->num_values; i++) {
        cups13_valor *v = &a->values[i];
        const char *s = eh_string(t) ? v->string.text : 0;
        switch (t) {
        case IPP_TAG_BOOLEAN: if (v->boolean != 0 && v->boolean != 1) return 0; break;
        case IPP_TAG_ENUM: if (v->integer < 1) return 0; break;
        case IPP_TAG_STRING: if (v->unknown.length > IPP_MAX_OCTETSTRING) return 0; break;
        case IPP_TAG_DATE: {
            const ipp_uchar_t *d = v->date;
            if (d[2] < 1 || d[2] > 12 || d[3] < 1 || d[3] > 31 || d[4] > 23 || d[5] > 59 || d[6] > 60 || d[7] > 9 ||
                (d[8] != '-' && d[8] != '+') || d[9] > 11 || d[10] > 59) return 0;
            break;
        }
        case IPP_TAG_RESOLUTION:
            if (v->resolution.xres <= 0 || v->resolution.yres <= 0 ||
                (v->resolution.units != IPP_RES_PER_INCH && v->resolution.units != IPP_RES_PER_CM)) return 0;
            break;
        case IPP_TAG_RANGE: if (v->range.lower > v->range.upper) return 0; break;
        case IPP_TAG_BEGIN_COLLECTION:
            for (ipp_attribute_t *m = v->collection ? v->collection->attrs : 0; m; m = m->next) if (!ippValidateAttribute(m)) return 0;
            break;
        case IPP_TAG_TEXT: case IPP_TAG_TEXTLANG: if (!s || !utf8_ok(s, IPP_MAX_TEXT - 1)) return 0; break;
        case IPP_TAG_NAME: case IPP_TAG_NAMELANG: if (!s || !utf8_ok(s, IPP_MAX_NAME - 1)) return 0; break;
        case IPP_TAG_KEYWORD: if (!s || !chars_ok(s, "-._", 1, IPP_MAX_KEYWORD - 1)) return 0; break;
        case IPP_TAG_URI: {
            if (!s || strlen(s) > IPP_MAX_URI - 1) return 0;
            const char *c = s;
            if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z'))) return 0;
            while ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '+' || *c == '.') c++;
            if (*c != ':') return 0;
            for (; *c; c++) if ((unsigned char)*c <= ' ' || (unsigned char)*c >= 0x7f) return 0;
            break;
        }
        case IPP_TAG_URISCHEME:
            if (!s || !(*s >= 'a' && *s <= 'z') || !chars_ok(s, "-+.", 0, IPP_MAX_URISCHEME - 1)) return 0;
            break;
        case IPP_TAG_CHARSET: if (!s || !chars_ok(s, "-_.:()", 1, IPP_MAX_CHARSET - 1)) return 0; break;
        case IPP_TAG_LANGUAGE: {
            if (!s || strlen(s) > IPP_MAX_LANGUAGE - 1) return 0;
            const char *c = s;
            int k = 0;
            while ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z')) c++, k++;
            if (k < 2 || k > 8) return 0;
            while (*c == '-') {
                c++; k = 0;
                while ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9')) c++, k++;
                if (k < 1 || k > 8) return 0;
            }
            if (*c) return 0;
            break;
        }
        case IPP_TAG_MIMETYPE: {
            if (!s || strlen(s) > IPP_MAX_MIMETYPE - 1) return 0;
            const char *barra = strchr(s, '/');
            if (!barra || barra == s || !barra[1]) return 0;
            for (const char *c = s; *c && *c != ';'; c++)
                if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr("!#$&-^_.+/", *c))) return 0;
            break;
        }
        default: break;
        }
    }
    return 1;
}
int ippValidateAttributes(ipp_t *p) {
    if (!p) return 0;
    for (ipp_attribute_t *a = p->attrs; a; a = a->next) if (!ippValidateAttribute(a)) return 0;
    return 1;
}

/* ---------------------------------------------------------------- codificação binária (RFC 8010) */
typedef struct { unsigned char *b; size_t n, cap; int erro; } buf13;
static void bp(buf13 *b, const void *d, size_t n) {
    if (b->erro) return;
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap * 2 : 1024;
        while (c < b->n + n) c *= 2;
        unsigned char *nb = realloc(b->b, c);
        if (!nb) { b->erro = 1; return; }
        b->b = nb; b->cap = c;
    }
    memcpy(b->b + b->n, d, n);
    b->n += n;
}
static void b1(buf13 *b, int v) { unsigned char c = (unsigned char)v; bp(b, &c, 1); }
static void b2(buf13 *b, int v) { unsigned char c[2] = {(unsigned char)(v >> 8), (unsigned char)v}; bp(b, c, 2); }
static void b4(buf13 *b, int v) { unsigned char c[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v}; bp(b, c, 4); }
static void btag(buf13 *b, ipp_tag_t t) { if (t > 0xfe) { b1(b, IPP_TAG_EXTENSION); b4(b, t); } else b1(b, t); }
static void bstr(buf13 *b, const char *s) { size_t n = s ? strlen(s) : 0; if (n > IPP_MAX_LENGTH) { b->erro = 1; return; } b2(b, (int)n); bp(b, s, n); }

static void codifica_col(buf13 *b, ipp_t *c);
static void codifica_valor(buf13 *b, ipp_attribute_t *a, int i) {
    ipp_tag_t t = TAG(a);
    cups13_valor *v = &a->values[i];
    switch (t) {
    case IPP_TAG_INTEGER: case IPP_TAG_ENUM: b2(b, 4); b4(b, v->integer); break;
    case IPP_TAG_BOOLEAN: b2(b, 1); b1(b, v->boolean); break;
    case IPP_TAG_DATE: b2(b, 11); bp(b, v->date, 11); break;
    case IPP_TAG_RESOLUTION: b2(b, 9); b4(b, v->resolution.xres); b4(b, v->resolution.yres); b1(b, v->resolution.units); break;
    case IPP_TAG_RANGE: b2(b, 8); b4(b, v->range.lower); b4(b, v->range.upper); break;
    case IPP_TAG_TEXTLANG: case IPP_TAG_NAMELANG: {
        const char *l = v->string.language ? v->string.language : a->values[0].string.language;
        size_t nl = l ? strlen(l) : 0, nt = v->string.text ? strlen(v->string.text) : 0;
        if (nl + nt + 4 > IPP_MAX_LENGTH) { b->erro = 1; return; }
        b2(b, (int)(nl + nt + 4)); bstr(b, l); bstr(b, v->string.text);
        break;
    }
    case IPP_TAG_BEGIN_COLLECTION: b2(b, 0); codifica_col(b, v->collection); break;
    default:
        if (eh_string(t)) bstr(b, v->string.text);
        else if (fora_de_banda(t) || t == IPP_TAG_NOTSETTABLE) b2(b, 0);
        else { if (v->unknown.length > IPP_MAX_LENGTH) { b->erro = 1; return; } b2(b, v->unknown.length); bp(b, v->unknown.data, (size_t)v->unknown.length); }
    }
}
static void codifica_attr(buf13 *b, ipp_attribute_t *a, int membro) {
    ipp_tag_t t = TAG(a);
    if (membro) {                                  /* memberAttrName + valores sem nome */
        b1(b, IPP_TAG_MEMBERNAME); b2(b, 0); bstr(b, a->name);
    }
    int n = a->num_values ? a->num_values : 1;
    for (int i = 0; i < n; i++) {
        btag(b, t);
        if (i == 0 && !membro) bstr(b, a->name); else b2(b, 0);
        if (a->num_values) codifica_valor(b, a, i); else b2(b, 0);
    }
}
static void codifica_col(buf13 *b, ipp_t *c) {
    for (ipp_attribute_t *a = c ? c->attrs : 0; a; a = a->next) if (a->name) codifica_attr(b, a, 1);
    b1(b, IPP_TAG_END_COLLECTION); b2(b, 0); b2(b, 0);
}
static void codifica(buf13 *b, ipp_t *p) {
    bp(b, p->version, 2);
    b2(b, p->op_status);
    b4(b, p->request_id);
    ipp_tag_t grupo = IPP_TAG_ZERO;
    for (ipp_attribute_t *a = p->attrs; a; a = a->next) {
        if (a->group_tag == IPP_TAG_ZERO) { grupo = IPP_TAG_ZERO; continue; }   /* separador: repete o grupo */
        if (!a->name) continue;
        if (a->group_tag != grupo) { grupo = a->group_tag; b1(b, grupo); }
        codifica_attr(b, a, 0);
    }
    b1(b, IPP_TAG_END);
}
size_t ippLength(ipp_t *p) {
    if (!p) return 0;
    buf13 b = {0, 0, 0, 0};
    codifica(&b, p);
    size_t n = b.erro ? 0 : b.n;
    free(b.b);
    return n;
}
ipp_state_t ippWriteIO(void *dst, ipp_iocb_t cb, int bloq, ipp_t *pai, ipp_t *p) {
    (void)bloq;
    if (!dst || !cb || !p) return IPP_STATE_ERROR;
    if (p->state == IPP_STATE_DATA) return IPP_STATE_DATA;
    buf13 b = {0, 0, 0, 0};
    if (pai) codifica_col(&b, p); else codifica(&b, p);
    if (b.erro) { free(b.b); p->state = IPP_STATE_ERROR; return IPP_STATE_ERROR; }
    size_t k = 0;
    while (k < b.n) {
        size_t c = b.n - k > 32768 ? 32768 : b.n - k;
        ssize_t w = cb(dst, b.b + k, c);
        if (w <= 0) { free(b.b); p->state = IPP_STATE_ERROR; return IPP_STATE_ERROR; }
        k += (size_t)w;
    }
    free(b.b);
    p->state = IPP_STATE_DATA;
    return IPP_STATE_DATA;
}

typedef struct { void *src; ipp_iocb_t cb; } fonte13;
static int le_n(fonte13 *f, void *d, size_t n) {
    size_t k = 0;
    while (k < n) {
        ssize_t r = f->cb(f->src, (ipp_uchar_t *)d + k, n - k);
        if (r <= 0) return -1;
        k += (size_t)r;
    }
    return 0;
}
static int le_tag(fonte13 *f, ipp_tag_t *t) {
    unsigned char c[4];
    if (le_n(f, c, 1)) return -1;
    if (c[0] == IPP_TAG_EXTENSION) {
        if (le_n(f, c, 4)) return -1;
        *t = (ipp_tag_t)(((unsigned)c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3]) & 0x7fffffff);
    } else *t = (ipp_tag_t)c[0];
    return 0;
}
static int le_2(fonte13 *f) { unsigned char c[2]; if (le_n(f, c, 2)) return -1; return c[0] << 8 | c[1]; }
static int be4(const unsigned char *c) { return (int)((unsigned)c[0] << 24 | (unsigned)c[1] << 16 | (unsigned)c[2] << 8 | c[3]); }

static int le_atributos(fonte13 *f, ipp_t *p, int col);
/* lê o valor de 'n' bytes de um atributo e põe em v; 0 se ok */
static int le_valor(fonte13 *f, ipp_t *p, ipp_attribute_t *a, cups13_valor *v, ipp_tag_t t, int n) {
    unsigned char *d = 0;
    if (t == IPP_TAG_BEGIN_COLLECTION) {
        if (n) { d = malloc((size_t)n); if (!d || le_n(f, d, (size_t)n)) { free(d); return -1; } free(d); }
        ipp_t *c = ippNew();
        if (!c) return -1;
        v->collection = c;
        return le_atributos(f, c, 1);
    }
    if (n) { if (!(d = malloc((size_t)n + 1)) || le_n(f, d, (size_t)n)) { free(d); return -1; } d[n] = 0; }
    int r = 0;
    switch (t) {
    case IPP_TAG_INTEGER: case IPP_TAG_ENUM: if (n != 4) r = -1; else v->integer = be4(d); break;
    case IPP_TAG_BOOLEAN: if (n != 1) r = -1; else v->boolean = (char)d[0]; break;
    case IPP_TAG_DATE: if (n != 11) r = -1; else memcpy(v->date, d, 11); break;
    case IPP_TAG_RESOLUTION:
        if (n != 9) r = -1;
        else { v->resolution.xres = be4(d); v->resolution.yres = be4(d + 4); v->resolution.units = (ipp_res_t)d[8]; }
        break;
    case IPP_TAG_RANGE: if (n != 8) r = -1; else { v->range.lower = be4(d); v->range.upper = be4(d + 4); } break;
    case IPP_TAG_TEXTLANG: case IPP_TAG_NAMELANG: {
        if (n < 4) { r = -1; break; }
        int nl = d[0] << 8 | d[1];
        if (nl + 4 > n) { r = -1; break; }
        int nt = d[2 + nl] << 8 | d[3 + nl];
        if (nl + nt + 4 != n) { r = -1; break; }
        char *l = malloc((size_t)nl + 1), *x = malloc((size_t)nt + 1);
        if (!l || !x) { free(l); free(x); r = -1; break; }
        memcpy(l, d + 2, (size_t)nl); l[nl] = 0;
        memcpy(x, d + 4 + nl, (size_t)nt); x[nt] = 0;
        v->string.language = l; v->string.text = x;
        break;
    }
    default:
        if (eh_string(t)) { v->string.text = n ? (char *)d : strdup(""); d = 0; if (a->num_values > 1) v->string.language = a->values[0].string.language; }
        else if (fora_de_banda(t) || t == IPP_TAG_NOTSETTABLE) { if (n) r = 0; }
        else { v->unknown.length = n; v->unknown.data = d; d = 0; }
    }
    free(d);
    (void)p;
    return r;
}

/* lê atributos até end-of-attributes (mensagem) ou endCollection (col) */
static int le_atributos(fonte13 *f, ipp_t *p, int col) {
    ipp_attribute_t *a = 0;
    char *membro = 0;
    for (;;) {
        ipp_tag_t t;
        if (le_tag(f, &t)) { free(membro); return -1; }
        if (!col && t == IPP_TAG_END) { free(membro); return 0; }
        if (!col && t < IPP_TAG_UNSUPPORTED_VALUE) {             /* delimitador de grupo */
            if (t == p->curtag) ippAddSeparator(p);
            p->curtag = t;
            a = 0;
            continue;
        }
        int nn = le_2(f);
        if (nn < 0) { free(membro); return -1; }
        char *nome = 0;
        if (nn) { if (!(nome = malloc((size_t)nn + 1)) || le_n(f, nome, (size_t)nn)) { free(nome); free(membro); return -1; } nome[nn] = 0; }
        int n = le_2(f);
        if (n < 0) { free(nome); free(membro); return -1; }
        if (col) {
            if (t == IPP_TAG_END_COLLECTION) {
                free(nome); free(membro);
                if (n) { unsigned char lixo[2]; (void)lixo; return -1; }
                return 0;
            }
            if (t == IPP_TAG_MEMBERNAME) {
                free(membro); free(nome);
                if (!(membro = malloc((size_t)n + 1)) || le_n(f, membro, (size_t)n)) { free(membro); return -1; }
                membro[n] = 0;
                a = 0;
                continue;
            }
            if (nome) { free(nome); nome = 0; }               /* nas coleções o nome vem do memberAttrName */
            if (!a) { nome = membro; membro = 0; if (!nome) return -1; }
        }
        cups13_valor *v;
        if (nome) {
            a = novo_attr(p, nome, col ? IPP_TAG_ZERO : p->curtag, t, 1);
            free(nome);
            if (!a) { free(membro); return -1; }
            v = &a->values[0];
        } else {
            if (!a) { free(membro); return -1; }                /* valor adicional sem atributo */
            ipp_tag_t at = TAG(a);
            if (t != at) {
                if (t == IPP_TAG_INTEGER && at == IPP_TAG_RANGE) t = IPP_TAG_RANGE;           /* 1setOf (integer | rangeOfInteger) */
                else if (t == IPP_TAG_RANGE && at == IPP_TAG_INTEGER) {
                    for (int i = 0; i < a->num_values; i++) { int x = a->values[i].integer; a->values[i].range.lower = a->values[i].range.upper = x; }
                    a->value_tag = IPP_TAG_RANGE;
                } else if ((t == IPP_TAG_TEXT && at == IPP_TAG_TEXTLANG) || (t == IPP_TAG_NAME && at == IPP_TAG_NAMELANG)) t = at;
                else if (!((at == IPP_TAG_TEXT && t == IPP_TAG_TEXTLANG) || (at == IPP_TAG_NAME && t == IPP_TAG_NAMELANG)) &&
                         !(eh_string(t) && eh_string(at)) && !(fora_de_banda(t) || fora_de_banda(at))) { free(membro); return -1; }
            }
            v = valor_em(a, a->num_values);
            if (!v) { free(membro); return -1; }
            if (t == IPP_TAG_RANGE && n == 4) {                /* inteiro numa faixa: vira faixa i-i */
                unsigned char c[4];
                if (le_n(f, c, 4)) { free(membro); return -1; }
                v->range.lower = v->range.upper = be4(c);
                continue;
            }
        }
        if (col) a->group_tag = IPP_TAG_ZERO;
        if (le_valor(f, p, a, v, t, n)) { free(membro); return -1; }
    }
}
ipp_state_t ippReadIO(void *src, ipp_iocb_t cb, int bloq, ipp_t *pai, ipp_t *p) {
    (void)bloq;
    if (!src || !cb || !p) return IPP_STATE_ERROR;
    if (p->state == IPP_STATE_DATA) return IPP_STATE_DATA;
    fonte13 f = {src, cb};
    if (!pai) {
        unsigned char h[8];
        if (le_n(&f, h, 8)) { p->state = IPP_STATE_ERROR; return IPP_STATE_ERROR; }
        p->version[0] = h[0]; p->version[1] = h[1];
        p->op_status = h[2] << 8 | h[3];
        p->request_id = be4(h + 4);
        p->curtag = IPP_TAG_ZERO;
    }
    if (le_atributos(&f, p, pai != 0)) { p->state = IPP_STATE_ERROR; return IPP_STATE_ERROR; }
    p->current = 0;
    p->state = IPP_STATE_DATA;
    return IPP_STATE_DATA;
}
static ssize_t le_fd(void *c, ipp_uchar_t *b, size_t n) {
    for (;;) { ssize_t r = read(*(int *)c, b, n); if (r < 0 && errno == EINTR) continue; return r; }
}
static ssize_t escreve_fd(void *c, ipp_uchar_t *b, size_t n) {
    for (;;) { ssize_t r = write(*(int *)c, b, n); if (r < 0 && errno == EINTR) continue; return r; }
}
ipp_state_t ippReadFile(int fd, ipp_t *p) { return ippReadIO(&fd, le_fd, 1, 0, p); }
ipp_state_t ippWriteFile(int fd, ipp_t *p) { return ippWriteIO(&fd, escreve_fd, 1, 0, p); }
