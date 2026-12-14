/* CoreFoundation, onda 6: CFXMLNode, CFXMLParser e CFXMLTree (API antiga do CF, ainda exportada no macOS).
 * Parser próprio, de passada única, com os callbacks do CFXMLParserCallBacks na ordem documentada
 * (createXMLStructure, addChild, filhos, endXMLStructure), os códigos de CFXMLParserStatusCode e as opções
 * kCFXMLParserSkipMetaData, kCFXMLParserReplacePhysicalEntities e kCFXMLParserSkipWhitespace. Entra UTF-8,
 * UTF-16 com BOM, Latin-1 e o que o CFStringCreateWithBytes do mOS converter (pela declaração encoding=).
 * A DTD interna vira nós (ELEMENT, ATTLIST, ENTITY, NOTATION); validar contra ela não é feito (o macOS também
 * não: kCFXMLParserValidateDocument e kCFXMLParserAddImpliedAttributes são "currently not supported").
 * CFXMLTree é o CFTree de corpus2.c com o CFXMLNode no info do contexto. */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id object_dispose(id o);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
id CFDataCreate(void *alloc, const u8 *bytes, long n);
const unsigned char *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFURLCreateWithString(void *alloc, id s, id base);
id CFURLGetString(id url);
u8 CFURLCreateDataAndPropertiesFromResource(void *alloc, id u, id *data, id *props, id want, int *err);
extern const void *kCFXMLTreeErrorDescription, *kCFXMLTreeErrorLineNumber, *kCFXMLTreeErrorLocation, *kCFXMLTreeErrorStatusCode;

/* CFTree (corpus2.c) */
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *); id (*desc)(const void *); } xt_ctx_t;
void *CFTreeCreate(void *alloc, const xt_ctx_t *c);
void CFTreeGetContext(void *t, xt_ctx_t *c);
void *CFTreeGetFirstChild(void *t);
void *CFTreeGetNextSibling(void *t);
void CFTreeAppendChild(void *t, void *c);

#define UTF8 0x08000100u
#define X_TID_NODE   0x43460005
#define X_TID_PARSER 0x43460006

static BOOL resp(id o, const char *sel) { return o && cx_responds(object_getClass(o), sel_registerName(sel)); }
static id cpy(id o) { return !o ? 0 : resp(o, "copy") ? MSG0(id, o, "copy") : objc_retain(o); }
static void rel(id o) { if (o) objc_release(o); }

/* ======================================================================== tipos públicos (CFXMLNode.h) */
enum { XN_DOC = 1, XN_ELEM, XN_ATTR, XN_PI, XN_COMMENT, XN_TEXT, XN_CDATA, XN_FRAG, XN_ENTITY, XN_ENTREF,
       XN_DOCTYPE, XN_WS, XN_NOTATION, XN_ELEMDECL, XN_ATTLIST };
enum { XE_PARAM = 0, XE_INTERNAL, XE_EXTERNAL, XE_UNPARSED, XE_CHAR };
typedef struct { id attributes; id attributeOrder; u8 isEmpty; char reserved[3]; } x_elem_info;
typedef struct { id dataString; } x_pi_info;
typedef struct { id sourceURL; u32 encoding; } x_doc_info;
typedef struct { id systemID; id publicID; } x_extid;
typedef struct { x_extid externalID; } x_doctype_info;          /* = CFXMLNotationInfo */
typedef struct { id contentDescription; } x_elemdecl_info;
typedef struct { id attributeName, typeString, defaultString; } x_attrdecl;
typedef struct { long numberOfAttributes; x_attrdecl *attributes; } x_attlist_info;
typedef struct { long entityType; id replacementText; x_extid entityID; id notationName; } x_entity_info;
typedef struct { long entityType; } x_entref_info;

/* ======================================================================== CFXMLNode */
typedef struct { cx_class_t *isa; long type; id str; long version; void *info; } xnode_t;
static cx_class_t xnode_c, xnode_m;
static int xnode_ready;
static u64 xnode_tid(id self, SEL s) { (void)self; (void)s; return X_TID_NODE; }
static void xnode_free_info(long type, void *info) {
    if (!info) return;
    switch (type) {
    case XN_DOC: rel(((x_doc_info *)info)->sourceURL); break;
    case XN_ELEM: rel(((x_elem_info *)info)->attributes); rel(((x_elem_info *)info)->attributeOrder); break;
    case XN_PI: rel(((x_pi_info *)info)->dataString); break;
    case XN_DOCTYPE: case XN_NOTATION: rel(((x_doctype_info *)info)->externalID.systemID); rel(((x_doctype_info *)info)->externalID.publicID); break;
    case XN_ELEMDECL: rel(((x_elemdecl_info *)info)->contentDescription); break;
    case XN_ATTLIST: {
        x_attlist_info *a = info;
        for (long i = 0; a->attributes && i < a->numberOfAttributes; i++) {
            rel(a->attributes[i].attributeName); rel(a->attributes[i].typeString); rel(a->attributes[i].defaultString);
        }
        free(a->attributes);
        break;
    }
    case XN_ENTITY: {
        x_entity_info *e = info;
        rel(e->replacementText); rel(e->entityID.systemID); rel(e->entityID.publicID); rel(e->notationName);
        break;
    }
    }
    free(info);
}
static void xnode_dealloc(id self, SEL s) {
    (void)s;
    xnode_t *x = (xnode_t *)self;
    xnode_free_info(x->type, x->info);
    rel(x->str);
    object_dispose(self);
}
static xnode_t *xnode_of(id o) { return o && xnode_ready && object_getClass(o) == &xnode_c ? (xnode_t *)o : 0; }
/* cópia funda da estrutura do tipo (as referências CF são retidas ou copiadas, como o CF faz) */
static void *xnode_copy_info(long type, const void *src) {
    if (!src) return 0;
    switch (type) {
    case XN_DOC: {
        const x_doc_info *a = src; x_doc_info *b = calloc(1, sizeof *b);
        if (b) { b->sourceURL = a->sourceURL ? objc_retain(a->sourceURL) : 0; b->encoding = a->encoding; }
        return b;
    }
    case XN_ELEM: {
        const x_elem_info *a = src; x_elem_info *b = calloc(1, sizeof *b);
        if (b) { b->attributes = cpy(a->attributes); b->attributeOrder = cpy(a->attributeOrder); b->isEmpty = a->isEmpty; }
        return b;
    }
    case XN_PI: {
        const x_pi_info *a = src; x_pi_info *b = calloc(1, sizeof *b);
        if (b) b->dataString = cpy(a->dataString);
        return b;
    }
    case XN_DOCTYPE: case XN_NOTATION: {
        const x_doctype_info *a = src; x_doctype_info *b = calloc(1, sizeof *b);
        if (b) { b->externalID.systemID = a->externalID.systemID ? objc_retain(a->externalID.systemID) : 0; b->externalID.publicID = cpy(a->externalID.publicID); }
        return b;
    }
    case XN_ELEMDECL: {
        const x_elemdecl_info *a = src; x_elemdecl_info *b = calloc(1, sizeof *b);
        if (b) b->contentDescription = cpy(a->contentDescription);
        return b;
    }
    case XN_ATTLIST: {
        const x_attlist_info *a = src; x_attlist_info *b = calloc(1, sizeof *b);
        if (!b) return 0;
        long n = a->numberOfAttributes > 0 && a->attributes ? a->numberOfAttributes : 0;
        b->attributes = n ? calloc((size_t)n, sizeof *b->attributes) : 0;
        b->numberOfAttributes = b->attributes ? n : 0;
        for (long i = 0; i < b->numberOfAttributes; i++) {
            b->attributes[i].attributeName = cpy(a->attributes[i].attributeName);
            b->attributes[i].typeString = cpy(a->attributes[i].typeString);
            b->attributes[i].defaultString = cpy(a->attributes[i].defaultString);
        }
        return b;
    }
    case XN_ENTITY: {
        const x_entity_info *a = src; x_entity_info *b = calloc(1, sizeof *b);
        if (!b) return 0;
        b->entityType = a->entityType;
        b->replacementText = cpy(a->replacementText);
        b->entityID.systemID = a->entityID.systemID ? objc_retain(a->entityID.systemID) : 0;
        b->entityID.publicID = cpy(a->entityID.publicID);
        b->notationName = cpy(a->notationName);
        return b;
    }
    case XN_ENTREF: {
        const x_entref_info *a = src; x_entref_info *b = calloc(1, sizeof *b);
        if (b) b->entityType = a->entityType;
        return b;
    }
    }
    return 0;   /* comentário, texto, CDATA, espaço: sem estrutura extra */
}
u64 CFXMLNodeGetTypeID(void) { return X_TID_NODE; }
id CFXMLNodeCreate(void *alloc, long xmlType, id dataString, const void *additionalInfoPtr, long version) {
    (void)alloc;
    if (xmlType < XN_DOC || xmlType > XN_ATTLIST) return 0;
    if (!xnode_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&xnode_c, &xnode_m, "__mOSCFXMLNode", ns, (u32)(sizeof(xnode_t) - 8));
        cx_add_method(&xnode_c, "_cfTypeID", (void *)xnode_tid);
        cx_add_method(&xnode_c, "dealloc", (void *)xnode_dealloc);
        xnode_ready = 1;
    }
    xnode_t *x = (xnode_t *)cx_alloc_instance(&xnode_c);
    if (!x) return 0;
    x->type = xmlType;
    x->str = cpy(dataString);
    x->version = version;
    x->info = xnode_copy_info(xmlType, additionalInfoPtr);
    return (id)x;
}
id CFXMLNodeCreateCopy(void *alloc, id origNode) {
    xnode_t *o = xnode_of(origNode);
    return o ? CFXMLNodeCreate(alloc, o->type, o->str, o->info, o->version) : 0;
}
long CFXMLNodeGetTypeCode(id node) { xnode_t *x = xnode_of(node); return x ? x->type : 0; }
id CFXMLNodeGetString(id node) { xnode_t *x = xnode_of(node); return x ? x->str : 0; }
const void *CFXMLNodeGetInfoPtr(id node) { xnode_t *x = xnode_of(node); return x ? x->info : 0; }
long CFXMLNodeGetVersion(id node) { xnode_t *x = xnode_of(node); return x ? x->version : 0; }

/* ======================================================================== CFXMLTree */
static const void *xt_retain(const void *p) { return p ? (const void *)objc_retain((id)p) : 0; }
static void xt_release(const void *p) { if (p) objc_release((id)p); }
id CFXMLTreeCreateWithNode(void *alloc, id node) {
    xt_ctx_t c = {0, (void *)node, xt_retain, xt_release, 0};
    return (id)CFTreeCreate(alloc, &c);
}
id CFXMLTreeGetNode(id tree) {
    xt_ctx_t c;
    if (!tree) return 0;
    CFTreeGetContext(tree, &c);
    return (id)c.info;
}

/* ======================================================================== CFXMLParser */
typedef void *(*x_create_f)(id parser, id nodeDesc, void *info);
typedef void (*x_add_f)(id parser, void *parent, void *child, void *info);
typedef void (*x_end_f)(id parser, void *xmlType, void *info);
typedef id (*x_resolve_f)(id parser, x_extid *extID, void *info);
typedef u8 (*x_error_f)(id parser, long error, void *info);
typedef struct { long version; x_create_f create; x_add_f add; x_end_f end; x_resolve_f resolve; x_error_f error; } x_callbacks;
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *); id (*desc)(const void *); } x_context;

enum { XS_NOT_BEGUN = -2, XS_IN_PROGRESS = -1, XS_OK = 0, XE_EOF = 1, XE_UNKNOWN_ENC, XE_ENC_CONV, XE_BAD_PI, XE_BAD_DTD,
       XE_BAD_NAME, XE_BAD_CDATA, XE_BAD_CLOSE, XE_BAD_START, XE_BAD_DOC, XE_NO_ELEMENT, XE_BAD_COMMENT, XE_BAD_CHARREF,
       XE_BAD_PCDATA, XE_NO_DATA };
enum { XO_VALIDATE = 1, XO_SKIP_META = 2, XO_REPLACE_ENT = 4, XO_SKIP_WS = 8, XO_RESOLVE_EXT = 16, XO_IMPLIED = 32 };

typedef struct { char *name; long type; id text; x_extid ext; } x_ent_t;
typedef struct {
    cx_class_t *isa;
    id data, url;
    u64 opts;
    long version;
    x_callbacks cb;
    x_context ctx;
    long status;
    id err;
    void *doc;
    char *b;                 /* texto em UTF-8 (cópia própria) */
    long n, p;
    u32 enc;
    int running, stop, depth, edepth;   /* aninhamento de elementos / de entidades externas */
    x_ent_t *ents;
    long nents, capents;
} xparser_t;
static cx_class_t xparser_c, xparser_m;
static int xparser_ready;
static u64 xparser_tid(id self, SEL s) { (void)self; (void)s; return X_TID_PARSER; }
static void xparser_dealloc(id self, SEL s) {
    (void)s;
    xparser_t *P = (xparser_t *)self;
    rel(P->data); rel(P->url); rel(P->err);
    free(P->b);
    for (long i = 0; i < P->nents; i++) { free(P->ents[i].name); rel(P->ents[i].text); rel(P->ents[i].ext.systemID); rel(P->ents[i].ext.publicID); }
    free(P->ents);
    if (P->ctx.release && P->ctx.info) P->ctx.release(P->ctx.info);
    object_dispose(self);
}
static xparser_t *xparser_of(id o) { return o && xparser_ready && object_getClass(o) == &xparser_c ? (xparser_t *)o : 0; }
u64 CFXMLParserGetTypeID(void) { return X_TID_PARSER; }

id CFXMLParserCreate(void *alloc, id xmlData, id dataSource, u64 parseOptions, long versionOfNodes, x_callbacks *callBacks, x_context *context) {
    (void)alloc;
    if (!xmlData || !callBacks || !callBacks->create || !callBacks->add || !callBacks->end) return 0;
    if (!xparser_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&xparser_c, &xparser_m, "__mOSCFXMLParser", ns, (u32)(sizeof(xparser_t) - 8));
        cx_add_method(&xparser_c, "_cfTypeID", (void *)xparser_tid);
        cx_add_method(&xparser_c, "dealloc", (void *)xparser_dealloc);
        xparser_ready = 1;
    }
    xparser_t *P = (xparser_t *)cx_alloc_instance(&xparser_c);
    if (!P) return 0;
    P->data = objc_retain(xmlData);
    P->url = dataSource ? objc_retain(dataSource) : 0;
    P->opts = parseOptions;
    P->version = versionOfNodes;
    P->cb = *callBacks;
    if (context) {
        P->ctx = *context;
        if (P->ctx.retain && P->ctx.info) P->ctx.info = (void *)P->ctx.retain(P->ctx.info);
    }
    P->status = XS_NOT_BEGUN;
    return (id)P;
}
/* os bytes de uma URL: file:// lido direto, o resto pelo CFURLCreateDataAndPropertiesFromResource */
static id x_url_data(id url) {
    if (!url) return 0;
    if (resp(url, "isFileURL") && MSG0(BOOL, url, "isFileURL")) {
        id p = MSG0(id, url, "path");
        int fd = p ? open(cx_cstr(p), 0) : -1;
        if (fd < 0) return 0;
        u64 cap = 1 << 16, n = 0;
        u8 *buf = malloc(cap);
        for (long r; buf && (r = (long)read(fd, buf + n, cap - n)) > 0;) {
            n += (u64)r;
            if (n == cap) { u8 *nb = realloc(buf, cap * 2); if (!nb) break; buf = nb; cap *= 2; }
        }
        close(fd);
        id d = buf ? CFDataCreate(0, buf, (long)n) : 0;
        free(buf);
        return d;
    }
    id d = 0;
    int e = 0;
    if (!CFURLCreateDataAndPropertiesFromResource(0, url, &d, 0, 0, &e)) { rel(d); return 0; }
    return d;
}
id CFXMLParserCreateWithDataFromURL(void *alloc, id dataSource, u64 parseOptions, long versionOfNodes, x_callbacks *callBacks, x_context *context) {
    id d = x_url_data(dataSource);
    if (!d) return 0;
    id P = CFXMLParserCreate(alloc, d, dataSource, parseOptions, versionOfNodes, callBacks, context);
    objc_release(d);
    return P;
}
void CFXMLParserGetContext(id parser, x_context *context) {
    xparser_t *P = xparser_of(parser);
    if (!context) return;
    if (P) *context = P->ctx; else memset(context, 0, sizeof *context);
}
void CFXMLParserGetCallBacks(id parser, x_callbacks *callBacks) {
    xparser_t *P = xparser_of(parser);
    if (!callBacks) return;
    if (P) *callBacks = P->cb; else memset(callBacks, 0, sizeof *callBacks);
}
id CFXMLParserGetSourceURL(id parser) { xparser_t *P = xparser_of(parser); return P ? P->url : 0; }
long CFXMLParserGetLocation(id parser) { xparser_t *P = xparser_of(parser); return P ? P->p : 0; }
long CFXMLParserGetLineNumber(id parser) {
    xparser_t *P = xparser_of(parser);
    if (!P) return 0;
    long line = 1;
    for (long i = 0; P->b && i < P->p && i < P->n; i++) if (P->b[i] == '\n') line++;
    return line;
}
void *CFXMLParserGetDocument(id parser) { xparser_t *P = xparser_of(parser); return P ? P->doc : 0; }
long CFXMLParserGetStatusCode(id parser) { xparser_t *P = xparser_of(parser); return P ? P->status : 0; }
id CFXMLParserCopyErrorDescription(id parser) { xparser_t *P = xparser_of(parser); return P && P->err ? objc_retain(P->err) : 0; }
/* só de dentro de um callback: o código tem que ser positivo e a descrição não nula */
void CFXMLParserAbort(id parser, long errorCode, id errorDescription) {
    xparser_t *P = xparser_of(parser);
    if (!P || errorCode <= 0 || !errorDescription) return;
    rel(P->err);
    P->err = cpy(errorDescription);
    P->status = errorCode;
    P->stop = 1;
}

/* ---- erros */
static void x_fail(xparser_t *P, long code, const char *what) {
    if (P->stop) return;
    char msg[200];
    long line = 1;
    for (long i = 0; P->b && i < P->p && i < P->n; i++) if (P->b[i] == '\n') line++;
    cx_snprintf(msg, sizeof msg, "%s on line %ld", what, line);
    rel(P->err);
    P->err = cx_str(msg);
    P->status = code;
    P->stop = 1;
    if (P->cb.error) P->cb.error((id)P, code, P->ctx.info);   /* erro fatal: o parse para de qualquer jeito */
}

/* ---- texto de saída que cresce */
typedef struct { char *b; long n, cap; } x_sb;
static void sb_putn(x_sb *s, const char *t, long n) {
    if (n <= 0) return;
    if (s->n + n + 1 > s->cap) {
        long nc = s->cap ? s->cap : 256;
        while (s->n + n + 1 > nc) nc *= 2;
        char *nb = realloc(s->b, (size_t)nc);
        if (!nb) return;
        s->b = nb; s->cap = nc;
    }
    memcpy(s->b + s->n, t, (size_t)n);
    s->n += n;
    s->b[s->n] = 0;
}
static void sb_puts(x_sb *s, const char *t) { sb_putn(s, t, (long)strlen(t)); }
static void sb_cp(x_sb *s, u32 cp) {
    char u[4];
    if (cp < 0x80) { u[0] = (char)cp; sb_putn(s, u, 1); }
    else if (cp < 0x800) { u[0] = (char)(0xC0 | (cp >> 6)); u[1] = (char)(0x80 | (cp & 0x3F)); sb_putn(s, u, 2); }
    else if (cp < 0x10000) { u[0] = (char)(0xE0 | (cp >> 12)); u[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[2] = (char)(0x80 | (cp & 0x3F)); sb_putn(s, u, 3); }
    else { u[0] = (char)(0xF0 | (cp >> 18)); u[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); u[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); u[3] = (char)(0x80 | (cp & 0x3F)); sb_putn(s, u, 4); }
}
static id sb_str(x_sb *s) { return cx_str_n(s->b ? s->b : "", (u64)s->n); }

/* ---- leitura */
static int x_eof(xparser_t *P) { return P->p >= P->n; }
static char x_ch(xparser_t *P) { return P->p < P->n ? P->b[P->p] : 0; }
static int x_at(xparser_t *P, const char *s) { long l = (long)strlen(s); return P->p + l <= P->n && !memcmp(P->b + P->p, s, (size_t)l); }
static int x_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static void x_skip_ws(xparser_t *P) { while (P->p < P->n && x_ws(P->b[P->p])) P->p++; }
static int x_name_start(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == ':' || c >= 0x80; }
static int x_name_char(unsigned char c) { return x_name_start(c) || (c >= '0' && c <= '9') || c == '-' || c == '.'; }
/* nome XML como string nova (+1), ou 0 */
static id x_name(xparser_t *P) {
    long a = P->p;
    if (x_eof(P) || !x_name_start((unsigned char)P->b[a])) return 0;
    while (P->p < P->n && x_name_char((unsigned char)P->b[P->p])) P->p++;
    return cx_str_n(P->b + a, (u64)(P->p - a));
}
static x_ent_t *x_ent_find(xparser_t *P, const char *name, long nlen) {
    for (long i = 0; i < P->nents; i++)
        if ((long)strlen(P->ents[i].name) == nlen && !memcmp(P->ents[i].name, name, (size_t)nlen)) return &P->ents[i];
    return 0;
}
static int x_predef(const char *s, long n, char *out) {
    static const char *nm[5] = {"lt", "gt", "amp", "quot", "apos"};
    static const char ch[5] = {'<', '>', '&', '"', '\''};
    for (int i = 0; i < 5; i++) if ((long)strlen(nm[i]) == n && !memcmp(nm[i], s, (size_t)n)) { *out = ch[i]; return 1; }
    return 0;
}
/* &#...; em P->p (depois do '&'): devolve o ponto de código ou -1 */
static long x_charref(xparser_t *P) {
    long v = 0, digits = 0;
    if (x_ch(P) != '#') return -1;
    P->p++;
    int hex = x_ch(P) == 'x';
    if (hex) P->p++;
    for (; !x_eof(P) && x_ch(P) != ';'; P->p++, digits++) {
        char c = x_ch(P);
        int d = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0 || v > 0x10FFFF) return -1;
        v = v * (hex ? 16 : 10) + d;
    }
    if (x_ch(P) != ';' || !digits || v <= 0 || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) return -1;
    P->p++;
    return v;
}
/* literal entre aspas; em valores de atributo (attr = 1) as entidades são trocadas e \t\n\r viram espaço */
static id x_literal(xparser_t *P, int attr, long errcode) {
    char q = x_ch(P);
    if (q != '"' && q != '\'') { x_fail(P, errcode, "Expected quoted string"); return 0; }
    P->p++;
    x_sb s = {0, 0, 0};
    while (!x_eof(P) && x_ch(P) != q) {
        char c = x_ch(P);
        if (attr && c == '<') { free(s.b); x_fail(P, errcode, "Unexpected '<' in attribute value"); return 0; }
        if (attr && c == '&') {
            P->p++;
            if (x_ch(P) == '#') {
                long cp = x_charref(P);
                if (cp < 0) { free(s.b); x_fail(P, XE_BAD_CHARREF, "Malformed character reference"); return 0; }
                sb_cp(&s, (u32)cp);
                continue;
            }
            long a = P->p;
            while (!x_eof(P) && x_name_char((unsigned char)x_ch(P))) P->p++;
            if (x_ch(P) != ';' || P->p == a) { free(s.b); x_fail(P, errcode, "Malformed entity reference in attribute value"); return 0; }
            char pc;
            x_ent_t *e = 0;
            if (x_predef(P->b + a, P->p - a, &pc)) sb_putn(&s, &pc, 1);
            else if ((e = x_ent_find(P, P->b + a, P->p - a)) && e->text) sb_puts(&s, cx_cstr(e->text));
            else { sb_putn(&s, "&", 1); sb_putn(&s, P->b + a, P->p - a); sb_putn(&s, ";", 1); }   /* sem definição: fica como está */
            P->p++;
            continue;
        }
        if (attr && (c == '\t' || c == '\n' || c == '\r')) c = ' ';
        sb_putn(&s, &c, 1);
        P->p++;
    }
    if (x_eof(P)) { free(s.b); x_fail(P, XE_EOF, "Unexpected EOF in quoted string"); return 0; }
    P->p++;
    id r = sb_str(&s);
    free(s.b);
    return r;
}

/* ---- emissão: createXMLStructure + addChild; endXMLStructure depois dos filhos */
static void *x_emit(xparser_t *P, void *parent, int report, long type, id str, const void *info) {
    if (!report || P->stop) return 0;
    id node = CFXMLNodeCreate(0, type, str, info, P->version);
    void *r = node ? P->cb.create((id)P, node, P->ctx.info) : 0;
    rel(node);
    if (r && parent && !P->stop) P->cb.add((id)P, parent, r, P->ctx.info);
    return r;
}
static void x_finish(xparser_t *P, void *s) { if (s && !P->stop) P->cb.end((id)P, s, P->ctx.info); }
static void x_leaf(xparser_t *P, void *parent, int report, long type, id str, const void *info) { x_finish(P, x_emit(P, parent, report, type, str, info)); }

static void x_element(xparser_t *P, void *parent, int report);
static void x_content(xparser_t *P, void *parent, int report, id ename);

static void x_comment(xparser_t *P, void *parent, int report) {
    P->p += 4;
    long a = P->p;
    for (;;) {
        if (P->p + 2 >= P->n) { x_fail(P, XE_BAD_COMMENT, "Unterminated comment"); return; }
        if (P->b[P->p] == '-' && P->b[P->p + 1] == '-') {
            if (P->b[P->p + 2] != '>') { x_fail(P, XE_BAD_COMMENT, "Double-hyphen within comment"); return; }
            break;
        }
        P->p++;
    }
    id s = cx_str_n(P->b + a, (u64)(P->p - a));
    P->p += 3;
    x_leaf(P, parent, report && !(P->opts & XO_SKIP_META), XN_COMMENT, s, 0);
    rel(s);
}
static void x_pi(xparser_t *P, void *parent, int report) {
    P->p += 2;
    id target = x_name(P);
    if (!target) { x_fail(P, XE_BAD_PI, "Malformed processing instruction"); return; }
    if (!x_eof(P) && !x_ws(x_ch(P)) && !x_at(P, "?>")) { rel(target); x_fail(P, XE_BAD_PI, "Malformed processing instruction"); return; }
    x_skip_ws(P);
    long a = P->p;
    while (P->p + 1 < P->n && !(P->b[P->p] == '?' && P->b[P->p + 1] == '>')) P->p++;
    if (P->p + 1 >= P->n) { rel(target); x_fail(P, XE_BAD_PI, "Unterminated processing instruction"); return; }
    long e = P->p;
    while (e > a && x_ws(P->b[e - 1])) e--;
    x_pi_info info = {e > a ? cx_str_n(P->b + a, (u64)(e - a)) : 0};
    P->p += 2;
    x_leaf(P, parent, report, XN_PI, target, &info);
    rel(info.dataString);
    rel(target);
}
static void x_cdata(xparser_t *P, void *parent, int report) {
    P->p += 9;
    long a = P->p;
    while (P->p + 2 < P->n && !(P->b[P->p] == ']' && P->b[P->p + 1] == ']' && P->b[P->p + 2] == '>')) P->p++;
    if (P->p + 2 >= P->n) { x_fail(P, XE_BAD_CDATA, "Unterminated CDATA section"); return; }
    id s = cx_str_n(P->b + a, (u64)(P->p - a));
    P->p += 3;
    x_leaf(P, parent, report, XN_CDATA, s, 0);
    rel(s);
}

/* ---- DTD */
static int x_read_extid(xparser_t *P, x_extid *out, int system_optional) {
    out->systemID = out->publicID = 0;
    id sys = 0;
    if (x_at(P, "SYSTEM")) {
        P->p += 6; x_skip_ws(P);
        sys = x_literal(P, 0, XE_BAD_DTD);
        if (!sys) return 0;
    } else if (x_at(P, "PUBLIC")) {
        P->p += 6; x_skip_ws(P);
        out->publicID = x_literal(P, 0, XE_BAD_DTD);
        if (!out->publicID) return 0;
        x_skip_ws(P);
        if (x_ch(P) == '"' || x_ch(P) == '\'') sys = x_literal(P, 0, XE_BAD_DTD);
        else if (!system_optional) x_fail(P, XE_BAD_DTD, "Missing system identifier");
        if (P->stop) { rel(out->publicID); out->publicID = 0; return 0; }
    } else return 1;
    if (sys) { out->systemID = CFURLCreateWithString(0, sys, P->url); rel(sys); }
    return 1;
}
/* até o '>' da declaração (respeitando aspas), devolvendo o texto aparado */
static id x_decl_rest(xparser_t *P) {
    long a = P->p;
    char q = 0;
    while (!x_eof(P) && (q || x_ch(P) != '>')) {
        char c = x_ch(P);
        if (q) { if (c == q) q = 0; } else if (c == '"' || c == '\'') q = c;
        P->p++;
    }
    if (x_eof(P)) { x_fail(P, XE_BAD_DTD, "Unterminated markup declaration"); return 0; }
    long e = P->p;
    while (e > a && x_ws(P->b[e - 1])) e--;
    P->p++;
    return cx_str_n(P->b + a, (u64)(e - a));
}
static void x_decl_element(xparser_t *P, void *parent, int report) {
    P->p += 9; x_skip_ws(P);
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_DTD, "Malformed element type declaration"); return; }
    x_skip_ws(P);
    x_elemdecl_info info = {x_decl_rest(P)};
    if (info.contentDescription) x_leaf(P, parent, report, XN_ELEMDECL, name, &info);
    rel(info.contentDescription);
    rel(name);
}
/* um token do ATTLIST: (a|b), palavra, #FIXED "v" ou literal, como escrito */
static id x_att_token(xparser_t *P) {
    long a = P->p;
    if (x_ch(P) == '(') { while (!x_eof(P) && x_ch(P) != ')') P->p++; if (!x_eof(P)) P->p++; }
    else if (x_ch(P) == '"' || x_ch(P) == '\'') { char q = x_ch(P); P->p++; while (!x_eof(P) && x_ch(P) != q) P->p++; if (!x_eof(P)) P->p++; }
    else {
        while (!x_eof(P) && !x_ws(x_ch(P)) && x_ch(P) != '>') P->p++;
        if (P->p - a == 6 && !memcmp(P->b + a, "#FIXED", 6)) {
            x_skip_ws(P);
            if (x_ch(P) == '"' || x_ch(P) == '\'') { char q = x_ch(P); P->p++; while (!x_eof(P) && x_ch(P) != q) P->p++; if (!x_eof(P)) P->p++; }
        } else if (P->p - a == 8 && !memcmp(P->b + a, "NOTATION", 8)) {
            x_skip_ws(P);
            if (x_ch(P) == '(') { while (!x_eof(P) && x_ch(P) != ')') P->p++; if (!x_eof(P)) P->p++; }
        }
    }
    return P->p > a ? cx_str_n(P->b + a, (u64)(P->p - a)) : 0;
}
static void x_decl_attlist(xparser_t *P, void *parent, int report) {
    P->p += 9; x_skip_ws(P);
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_DTD, "Malformed attribute list declaration"); return; }
    x_attlist_info info = {0, 0};
    long cap = 0;
    for (;;) {
        x_skip_ws(P);
        if (x_eof(P)) { x_fail(P, XE_BAD_DTD, "Unterminated attribute list declaration"); break; }
        if (x_ch(P) == '>') { P->p++; break; }
        x_attrdecl d = {x_name(P), 0, 0};
        if (!d.attributeName) { x_fail(P, XE_BAD_DTD, "Malformed attribute list declaration"); break; }
        x_skip_ws(P); d.typeString = x_att_token(P);
        x_skip_ws(P); d.defaultString = x_att_token(P);
        if (!d.typeString || !d.defaultString) { rel(d.attributeName); rel(d.typeString); rel(d.defaultString); x_fail(P, XE_BAD_DTD, "Malformed attribute list declaration"); break; }
        if (info.numberOfAttributes == cap) {
            long nc = cap ? cap * 2 : 4;
            x_attrdecl *na = realloc(info.attributes, (size_t)nc * sizeof *na);
            if (!na) { rel(d.attributeName); rel(d.typeString); rel(d.defaultString); break; }
            info.attributes = na; cap = nc;
        }
        info.attributes[info.numberOfAttributes++] = d;
    }
    x_leaf(P, parent, report, XN_ATTLIST, name, &info);
    for (long i = 0; i < info.numberOfAttributes; i++) { rel(info.attributes[i].attributeName); rel(info.attributes[i].typeString); rel(info.attributes[i].defaultString); }
    free(info.attributes);
    rel(name);
}
static void x_decl_entity(xparser_t *P, void *parent, int report) {
    P->p += 8; x_skip_ws(P);
    int pe = 0;
    if (x_ch(P) == '%') { pe = 1; P->p++; x_skip_ws(P); }
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_DTD, "Malformed entity declaration"); return; }
    x_skip_ws(P);
    x_entity_info info = {pe ? XE_PARAM : XE_INTERNAL, 0, {0, 0}, 0};
    if (x_ch(P) == '"' || x_ch(P) == '\'') info.replacementText = x_literal(P, 0, XE_BAD_DTD);
    else {
        if (!x_read_extid(P, &info.entityID, 0)) { rel(name); return; }
        if (!info.entityID.systemID) { rel(name); rel(info.entityID.publicID); x_fail(P, XE_BAD_DTD, "Malformed entity declaration"); return; }
        info.entityType = pe ? XE_PARAM : XE_EXTERNAL;
        x_skip_ws(P);
        if (x_at(P, "NDATA")) { P->p += 5; x_skip_ws(P); info.notationName = x_name(P); info.entityType = XE_UNPARSED; }
    }
    x_skip_ws(P);
    if (!P->stop && x_ch(P) != '>') x_fail(P, XE_BAD_DTD, "Malformed entity declaration");
    if (!P->stop) {
        P->p++;
        if (!pe && !x_ent_find(P, cx_cstr(name), (long)strlen(cx_cstr(name)))) {   /* a primeira definição vale (XML 1.0, 4.2) */
            if (P->nents == P->capents) {
                long nc = P->capents ? P->capents * 2 : 8;
                x_ent_t *ne = realloc(P->ents, (size_t)nc * sizeof *ne);
                if (ne) { P->ents = ne; P->capents = nc; }
            }
            if (P->nents < P->capents) {
                x_ent_t *e = &P->ents[P->nents++];
                e->name = strdup(cx_cstr(name));
                e->type = info.entityType;
                e->text = info.replacementText ? objc_retain(info.replacementText) : 0;
                e->ext.systemID = info.entityID.systemID ? objc_retain(info.entityID.systemID) : 0;
                e->ext.publicID = info.entityID.publicID ? objc_retain(info.entityID.publicID) : 0;
            }
        }
        x_leaf(P, parent, report, XN_ENTITY, name, &info);
    }
    rel(info.replacementText); rel(info.entityID.systemID); rel(info.entityID.publicID); rel(info.notationName);
    rel(name);
}
static void x_decl_notation(xparser_t *P, void *parent, int report) {
    P->p += 10; x_skip_ws(P);
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_DTD, "Malformed notation declaration"); return; }
    x_skip_ws(P);
    x_doctype_info info = {{0, 0}};
    if (x_read_extid(P, &info.externalID, 1)) {
        x_skip_ws(P);
        if (x_ch(P) != '>') x_fail(P, XE_BAD_DTD, "Malformed notation declaration");
        else { P->p++; x_leaf(P, parent, report, XN_NOTATION, name, &info); }
    }
    rel(info.externalID.systemID); rel(info.externalID.publicID);
    rel(name);
}
static void x_doctype(xparser_t *P, void *parent, int report) {
    P->p += 9;
    if (!x_ws(x_ch(P))) { x_fail(P, XE_BAD_DTD, "Malformed DTD"); return; }
    x_skip_ws(P);
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_DTD, "Malformed DTD"); return; }
    x_skip_ws(P);
    x_doctype_info info = {{0, 0}};
    if (!x_read_extid(P, &info.externalID, 0)) { rel(name); return; }
    int rep = report && !(P->opts & XO_SKIP_META);
    void *dt = x_emit(P, parent, rep, XN_DOCTYPE, name, &info);
    rep = rep && dt;
    x_skip_ws(P);
    if (x_ch(P) == '[') {
        P->p++;
        while (!P->stop) {
            x_skip_ws(P);
            if (x_eof(P)) { x_fail(P, XE_EOF, "Unexpected EOF in DTD"); break; }
            if (x_ch(P) == ']') { P->p++; break; }
            if (x_at(P, "<!ELEMENT")) x_decl_element(P, dt, rep);
            else if (x_at(P, "<!ATTLIST")) x_decl_attlist(P, dt, rep);
            else if (x_at(P, "<!ENTITY")) x_decl_entity(P, dt, rep);
            else if (x_at(P, "<!NOTATION")) x_decl_notation(P, dt, rep);
            else if (x_at(P, "<!--")) x_comment(P, dt, rep);
            else if (x_at(P, "<?")) x_pi(P, dt, rep);
            else if (x_ch(P) == '%') { while (!x_eof(P) && x_ch(P) != ';') P->p++; if (x_eof(P)) x_fail(P, XE_BAD_DTD, "Malformed parameter entity reference"); else P->p++; }
            else x_fail(P, XE_BAD_DTD, "Malformed DTD");
        }
        x_skip_ws(P);
    }
    if (!P->stop && x_ch(P) != '>') x_fail(P, XE_BAD_DTD, "Malformed DTD");
    if (!P->stop) P->p++;
    x_finish(P, dt);
    rel(info.externalID.systemID); rel(info.externalID.publicID);
    rel(name);
}

/* ---- conteúdo */
static void x_text(xparser_t *P, void *parent, int report, x_sb *t) {
    if (!t->n) return;
    int allws = 1;
    for (long i = 0; i < t->n && allws; i++) if (!x_ws(t->b[i])) allws = 0;
    if (!(allws && (P->opts & XO_SKIP_WS))) {
        id s = sb_str(t);
        x_leaf(P, parent, report, allws ? XN_WS : XN_TEXT, s, 0);
        rel(s);
    }
    t->n = 0;
}
/* entidade conhecida externa: o resolveExternalEntity entrega os bytes e eles entram no lugar da referência */
static int x_external(xparser_t *P, void *parent, int report, x_ent_t *e) {
    if (!P->cb.resolve || P->edepth >= 8) return 0;
    x_extid ext = e->ext;
    id d = P->cb.resolve((id)P, &ext, P->ctx.info);
    if (!d) return 0;
    char *ob = P->b;
    long on = P->n, op = P->p;
    long n = CFDataGetLength(d);
    char *nb = malloc((size_t)n + 1);
    if (!nb) { rel(d); return 0; }
    memcpy(nb, CFDataGetBytePtr(d), (size_t)n);
    nb[n] = 0;
    rel(d);
    P->b = nb; P->n = n; P->p = 0;
    if (P->n >= 3 && (unsigned char)nb[0] == 0xEF && (unsigned char)nb[1] == 0xBB && (unsigned char)nb[2] == 0xBF) P->p = 3;
    if (x_at(P, "<?xml")) { while (P->p + 1 < P->n && !(P->b[P->p] == '?' && P->b[P->p + 1] == '>')) P->p++; P->p += 2; }   /* declaração de texto */
    P->edepth++;
    x_content(P, parent, report, 0);
    P->edepth--;
    free(nb);
    P->b = ob; P->n = on; P->p = op;
    return 1;
}
/* "&...;" em P->p. Com kCFXMLParserReplacePhysicalEntities, as cinco predefinidas e as de caractere vão para o
 * texto; o resto (e todas, sem a opção) vira um nó kCFXMLNodeTypeEntityReference. */
static void x_reference(xparser_t *P, void *parent, int report, x_sb *t) {
    long start = P->p;
    P->p++;
    if (x_ch(P) == '#') {
        long cp = x_charref(P);
        if (cp < 0) { x_fail(P, XE_BAD_CHARREF, "Malformed character reference"); return; }
        if (P->opts & XO_REPLACE_ENT) { sb_cp(t, (u32)cp); return; }
        x_text(P, parent, report, t);
        id s = cx_str_n(P->b + start + 1, (u64)(P->p - start - 2));
        x_entref_info info = {XE_CHAR};
        x_leaf(P, parent, report, XN_ENTREF, s, &info);
        rel(s);
        return;
    }
    long a = P->p;
    while (!x_eof(P) && x_name_char((unsigned char)x_ch(P))) P->p++;
    if (P->p == a || x_ch(P) != ';' || !x_name_start((unsigned char)P->b[a])) { x_fail(P, XE_BAD_NAME, "Malformed entity reference"); return; }
    long nlen = P->p - a;
    P->p++;
    char pc;
    int pre = x_predef(P->b + a, nlen, &pc);
    if (pre && (P->opts & XO_REPLACE_ENT)) { sb_putn(t, &pc, 1); return; }
    x_text(P, parent, report, t);
    x_ent_t *e = pre ? 0 : x_ent_find(P, P->b + a, nlen);
    if (e && e->type == XE_EXTERNAL && x_external(P, parent, report, e)) return;
    id s = cx_str_n(P->b + a, (u64)nlen);
    x_entref_info info = {e ? e->type : XE_INTERNAL};
    x_leaf(P, parent, report, XN_ENTREF, s, &info);
    rel(s);
}
/* filhos até "</ename>" (ename 0: até o fim dos dados, para entidade externa) */
static void x_content(xparser_t *P, void *parent, int report, id ename) {
    x_sb t = {0, 0, 0};
    while (!P->stop) {
        if (x_eof(P)) {
            if (ename) x_fail(P, XE_EOF, "Unexpected EOF");
            else x_text(P, parent, report, &t);
            break;
        }
        char c = x_ch(P);
        if (c != '<' && c != '&') {
            if (c == ']' && x_at(P, "]]>")) { x_fail(P, XE_BAD_PCDATA, "']]>' not allowed in character data"); break; }
            sb_putn(&t, &c, 1);
            P->p++;
            continue;
        }
        if (c == '&') { x_reference(P, parent, report, &t); continue; }
        if (x_at(P, "</")) {
            x_text(P, parent, report, &t);
            P->p += 2;
            id nm = x_name(P);
            int same = nm && ename && !strcmp(cx_cstr(nm), cx_cstr(ename));
            rel(nm);
            x_skip_ws(P);
            if (!same || x_ch(P) != '>') { x_fail(P, XE_BAD_CLOSE, "Malformed close tag"); break; }
            P->p++;
            break;
        }
        x_text(P, parent, report, &t);
        if (x_at(P, "<!--")) x_comment(P, parent, report);
        else if (x_at(P, "<![CDATA[")) x_cdata(P, parent, report);
        else if (x_at(P, "<?")) x_pi(P, parent, report);
        else if (x_at(P, "<!")) x_fail(P, XE_BAD_DOC, "Unexpected markup declaration in content");
        else x_element(P, parent, report);
    }
    free(t.b);
}
static void x_element(xparser_t *P, void *parent, int report) {
    if (P->depth > 4096) { x_fail(P, XE_BAD_DOC, "Elements nested too deeply"); return; }
    P->p++;
    id name = x_name(P);
    if (!name) { x_fail(P, XE_BAD_NAME, "Malformed element name"); return; }
    id attrs = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    id order = MSG0(id, (id)cx_class_named("NSMutableArray"), "new");
    u8 empty = 0;
    while (!P->stop) {
        int had_ws = x_ws(x_ch(P));
        x_skip_ws(P);
        if (x_eof(P)) { x_fail(P, XE_EOF, "Unexpected EOF in start tag"); break; }
        if (x_at(P, "/>")) { P->p += 2; empty = 1; break; }
        if (x_ch(P) == '>') { P->p++; break; }
        id an = had_ws ? x_name(P) : 0;
        if (!an) { x_fail(P, XE_BAD_START, "Malformed start tag"); break; }
        x_skip_ws(P);
        if (x_ch(P) != '=') { rel(an); x_fail(P, XE_BAD_START, "Malformed start tag"); break; }
        P->p++;
        x_skip_ws(P);
        id av = x_literal(P, 1, XE_BAD_START);
        if (!av) { rel(an); break; }
        if (MSG(id, attrs, "objectForKey:", an)) { rel(an); rel(av); x_fail(P, XE_BAD_START, "Duplicate attribute"); break; }
        MSG(void, attrs, "setObject:forKey:", av, an);
        MSG(void, order, "addObject:", an);
        rel(an); rel(av);
    }
    if (!P->stop) {
        x_elem_info info = {attrs, order, empty, {0, 0, 0}};
        void *el = x_emit(P, parent, report, XN_ELEM, name, &info);
        if (!empty) { P->depth++; x_content(P, el, report && el, name); P->depth--; }
        x_finish(P, el);
    }
    rel(attrs); rel(order); rel(name);
}

/* ---- entrada: decodifica para UTF-8 */
static void x_put_utf16(x_sb *s, const u8 *b, long n, int be) {
    for (long i = 0; i + 1 < n; i += 2) {
        u32 c = be ? (u32)(b[i] << 8 | b[i + 1]) : (u32)(b[i + 1] << 8 | b[i]);
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) {
            u32 d = be ? (u32)(b[i + 2] << 8 | b[i + 3]) : (u32)(b[i + 3] << 8 | b[i + 2]);
            if (d >= 0xDC00 && d < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); i += 2; }
        }
        sb_cp(s, c);
    }
}
/* nome IANA da declaração encoding= -> CFStringEncoding; ~0u = desconhecido */
static u32 x_iana(const char *s, long n) {
    char l[32];
    if (n <= 0 || n >= (long)sizeof l) return ~0u;
    for (long i = 0; i < n; i++) l[i] = (char)tolower((unsigned char)s[i]);
    l[n] = 0;
    if (!strcmp(l, "utf-8") || !strcmp(l, "utf8")) return UTF8;
    if (!strcmp(l, "us-ascii") || !strcmp(l, "ascii")) return 0x0600;
    if (!strcmp(l, "iso-8859-1") || !strcmp(l, "latin1") || !strcmp(l, "iso_8859-1")) return 0x0201;
    if (!strcmp(l, "windows-1252") || !strcmp(l, "cp1252")) return 0x0500;
    if (!strcmp(l, "macintosh") || !strcmp(l, "x-mac-roman") || !strcmp(l, "macroman")) return 0;
    if (!strcmp(l, "utf-16") || !strcmp(l, "utf-16le") || !strcmp(l, "utf-16be")) return 0x100;
    if (!strcmp(l, "iso-8859-2")) return 0x0202;
    if (!strcmp(l, "shift_jis")) return 0x0A01;
    if (!strcmp(l, "euc-jp")) return 0x0920;
    if (!strcmp(l, "gb2312")) return 0x0930;
    if (!strcmp(l, "big5")) return 0x0A03;
    return ~0u;
}
static int x_decode(xparser_t *P) {
    const u8 *b = CFDataGetBytePtr(P->data);
    long n = CFDataGetLength(P->data);
    x_sb s = {0, 0, 0};
    P->enc = UTF8;
    if (!b || n <= 0) { x_fail(P, XE_NO_DATA, "No data"); return 0; }
    if (n >= 2 && ((b[0] == 0xFF && b[1] == 0xFE) || (b[0] == 0xFE && b[1] == 0xFF))) {
        x_put_utf16(&s, b + 2, n - 2, b[0] == 0xFE);
        P->enc = 0x100;
    } else if (n >= 4 && b[0] == '<' && b[1] == 0 && b[2] == '?' && b[3] == 0) { x_put_utf16(&s, b, n, 0); P->enc = 0x100; }
    else if (n >= 4 && b[0] == 0 && b[1] == '<' && b[2] == 0 && b[3] == '?') { x_put_utf16(&s, b, n, 1); P->enc = 0x100; }
    else {
        if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) { b += 3; n -= 3; }
        u32 enc = UTF8;
        if (n >= 5 && !memcmp(b, "<?xml", 5)) {                         /* encoding= da declaração */
            long e = 5;
            while (e + 1 < n && !(b[e] == '?' && b[e + 1] == '>')) e++;
            for (long i = 5; i + 8 < e; i++)
                if (!memcmp(b + i, "encoding", 8)) {
                    long j = i + 8;
                    while (j < e && (b[j] == ' ' || b[j] == '=' || b[j] == '\t')) j++;
                    if (j < e && (b[j] == '"' || b[j] == '\'')) {
                        char q = (char)b[j++];
                        long k = j;
                        while (k < e && b[k] != (u8)q) k++;
                        enc = x_iana((const char *)b + j, k - j);
                        if (enc == ~0u) { x_fail(P, XE_UNKNOWN_ENC, "Unknown encoding"); return 0; }
                    }
                    break;
                }
        }
        P->enc = enc;
        if (enc == UTF8 || enc == 0x0600 || enc == 0x100) sb_putn(&s, (const char *)b, n);   /* UTF-16 sem BOM: lido como UTF-8 */
        else if (enc == 0x0201) for (long i = 0; i < n; i++) sb_cp(&s, b[i]);
        else {
            id str = CFStringCreateWithBytes(0, b, n, enc, 0);
            if (!str) { x_fail(P, XE_ENC_CONV, "Encoding conversion failure"); return 0; }
            sb_puts(&s, cx_cstr(str));
            rel(str);
        }
    }
    if (!s.b) { x_fail(P, XE_NO_DATA, "No data"); return 0; }
    free(P->b);
    P->b = s.b; P->n = s.n; P->p = 0;
    return 1;
}

u8 CFXMLParserParse(id parser) {
    xparser_t *P = xparser_of(parser);
    if (!P || P->running) return 0;
    P->running = 1; P->stop = 0; P->depth = 0; P->edepth = 0;
    for (long i = 0; i < P->nents; i++) { free(P->ents[i].name); rel(P->ents[i].text); rel(P->ents[i].ext.systemID); rel(P->ents[i].ext.publicID); }
    P->nents = 0;
    P->status = XS_IN_PROGRESS;
    rel(P->err); P->err = 0;
    P->doc = 0;
    if (!x_decode(P)) { P->running = 0; return 0; }
    x_doc_info di = {P->url, P->enc};
    void *doc = x_emit(P, 0, 1, XN_DOC, 0, &di);
    P->doc = doc;
    int root = 0;
    /* prólogo, elemento raiz e o que vem depois; a raiz é relatada mesmo que o documento tenha vindo NULL */
    while (!P->stop && !x_eof(P)) {
        if (x_ws(x_ch(P))) {
            long a = P->p;
            x_skip_ws(P);
            if (!(P->opts & XO_SKIP_WS)) { id s = cx_str_n(P->b + a, (u64)(P->p - a)); x_leaf(P, doc, 1, XN_WS, s, 0); rel(s); }
        } else if (x_at(P, "<?")) x_pi(P, doc, 1);
        else if (x_at(P, "<!--")) x_comment(P, doc, 1);
        else if (x_at(P, "<!DOCTYPE")) { if (root) x_fail(P, XE_BAD_DOC, "DOCTYPE after the root element"); else x_doctype(P, doc, 1); }
        else if (x_ch(P) == '<' && !x_at(P, "<!")) {
            if (root) x_fail(P, XE_BAD_DOC, "Extra content after the root element");
            else { x_element(P, doc, 1); root = 1; }
        } else x_fail(P, XE_BAD_DOC, "Malformed document");
    }
    if (!P->stop && !root) x_fail(P, XE_NO_ELEMENT, "Document has no root element");
    if (!P->stop) { x_finish(P, doc); P->status = XS_OK; }
    P->running = 0;
    return P->status == XS_OK;
}

/* ======================================================================== CFXMLTree a partir de dados */
static void *xt_create(id parser, id node, void *info) {
    (void)parser; (void)info;
    id copy = CFXMLNodeCreateCopy(0, node);                 /* o nó do parser não pode ser retido */
    id t = copy ? CFXMLTreeCreateWithNode(0, copy) : 0;
    rel(copy);
    return t;
}
static void xt_add(id parser, void *parent, void *child, void *info) {
    (void)parser; (void)info;
    CFTreeAppendChild(parent, child);                        /* o pai retém; a referência do create sai aqui */
    objc_release((id)child);
}
static void xt_end(id parser, void *xmlType, void *info) { (void)parser; (void)xmlType; (void)info; }
static id x_tree_parse(id data, id url, u64 opts, long version, id *errorDict) {
    if (errorDict) *errorDict = 0;
    if (!data) return 0;
    x_callbacks cb = {0, xt_create, xt_add, xt_end, 0, 0};
    id parser = CFXMLParserCreate(0, data, url, opts, version, &cb, 0);
    if (!parser) return 0;
    u8 ok = CFXMLParserParse(parser);
    id doc = (id)CFXMLParserGetDocument(parser);
    if (!ok) {
        if (errorDict) {
            id d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
            xparser_t *P = xparser_of(parser);
            id line = cx_num_i(CFXMLParserGetLineNumber(parser)), loc = cx_num_i(P->p), st = cx_num_i(P->status);
            if (P->err) MSG(void, d, "setObject:forKey:", P->err, (id)kCFXMLTreeErrorDescription);
            MSG(void, d, "setObject:forKey:", line, (id)kCFXMLTreeErrorLineNumber);
            MSG(void, d, "setObject:forKey:", loc, (id)kCFXMLTreeErrorLocation);
            MSG(void, d, "setObject:forKey:", st, (id)kCFXMLTreeErrorStatusCode);
            rel(line); rel(loc); rel(st);
            *errorDict = d;
        }
        rel(doc);
        doc = 0;
    }
    objc_release(parser);
    return doc;
}
id CFXMLTreeCreateFromData(void *alloc, id xmlData, id dataSource, u64 parseOptions, long versionOfNodes) {
    (void)alloc;
    return x_tree_parse(xmlData, dataSource, parseOptions, versionOfNodes, 0);
}
id CFXMLTreeCreateFromDataWithError(void *alloc, id xmlData, id dataSource, u64 parseOptions, long versionOfNodes, id *errorDict) {
    (void)alloc;
    return x_tree_parse(xmlData, dataSource, parseOptions, versionOfNodes, errorDict);
}
id CFXMLTreeCreateWithDataFromURL(void *alloc, id dataSource, u64 parseOptions, long versionOfNodes) {
    (void)alloc;
    id d = x_url_data(dataSource);
    if (!d) return 0;
    id t = x_tree_parse(d, dataSource, parseOptions, versionOfNodes, 0);
    objc_release(d);
    return t;
}

/* ======================================================================== CFXMLTreeCreateXMLData */
static void sb_esc(x_sb *s, const char *t, int attr) {
    for (; *t; t++) {
        if (*t == '&') sb_puts(s, "&amp;");
        else if (*t == '<') sb_puts(s, "&lt;");
        else if (*t == '>' && !attr) sb_puts(s, "&gt;");
        else if (*t == '"' && attr) sb_puts(s, "&quot;");
        else sb_putn(s, t, 1);
    }
}
static const char *x_cs(id o) { return o ? cx_cstr(o) : ""; }
static void sb_extid(x_sb *s, const x_extid *e) {
    const char *sys = e->systemID ? x_cs(CFURLGetString(e->systemID)) : 0;
    if (e->publicID) { sb_puts(s, " PUBLIC \""); sb_puts(s, x_cs(e->publicID)); sb_puts(s, "\""); if (sys) { sb_puts(s, " \""); sb_puts(s, sys); sb_puts(s, "\""); } }
    else if (sys) { sb_puts(s, " SYSTEM \""); sb_puts(s, sys); sb_puts(s, "\""); }
}
static void x_ser(x_sb *s, void *tree, int depth);
static void x_ser_children(x_sb *s, void *tree, int depth) { for (void *c = CFTreeGetFirstChild(tree); c; c = CFTreeGetNextSibling(c)) x_ser(s, c, depth + 1); }
static void x_ser(x_sb *s, void *tree, int depth) {
    xnode_t *x = xnode_of(CFXMLTreeGetNode((id)tree));
    if (!x || depth > 4096) return;
    const char *name = x_cs(x->str);
    switch (x->type) {
    case XN_DOC: case XN_FRAG: x_ser_children(s, tree, depth); break;
    case XN_ELEM: {
        x_elem_info *e = x->info;
        sb_puts(s, "<"); sb_puts(s, name);
        id keys = e && e->attributeOrder ? e->attributeOrder : e && e->attributes ? MSG0(id, e->attributes, "allKeys") : 0;
        for (u64 i = 0, n = keys ? MSG0(u64, keys, "count") : 0; i < n; i++) {
            id k = MSG(id, keys, "objectAtIndex:", i);
            id v = e->attributes ? MSG(id, e->attributes, "objectForKey:", k) : 0;
            if (!v) continue;
            sb_puts(s, " "); sb_puts(s, x_cs(k)); sb_puts(s, "=\""); sb_esc(s, x_cs(v), 1); sb_puts(s, "\"");
        }
        if (!CFTreeGetFirstChild(tree) && e && e->isEmpty) { sb_puts(s, "/>"); break; }
        sb_puts(s, ">");
        x_ser_children(s, tree, depth);
        sb_puts(s, "</"); sb_puts(s, name); sb_puts(s, ">");
        break;
    }
    case XN_PI: {
        x_pi_info *pi = x->info;
        sb_puts(s, "<?"); sb_puts(s, name);
        if (pi && pi->dataString) { sb_puts(s, " "); sb_puts(s, x_cs(pi->dataString)); }
        sb_puts(s, "?>");
        break;
    }
    case XN_COMMENT: sb_puts(s, "<!--"); sb_puts(s, name); sb_puts(s, "-->"); break;
    case XN_TEXT: sb_esc(s, name, 0); break;
    case XN_CDATA: sb_puts(s, "<![CDATA["); sb_puts(s, name); sb_puts(s, "]]>"); break;
    case XN_WS: sb_puts(s, name); break;
    case XN_ENTREF: sb_puts(s, "&"); sb_puts(s, name); sb_puts(s, ";"); break;
    case XN_DOCTYPE: {
        x_doctype_info *d = x->info;
        sb_puts(s, "<!DOCTYPE "); sb_puts(s, name);
        if (d) sb_extid(s, &d->externalID);
        if (CFTreeGetFirstChild(tree)) { sb_puts(s, " ["); x_ser_children(s, tree, depth); sb_puts(s, "]"); }
        sb_puts(s, ">");
        break;
    }
    case XN_ELEMDECL: {
        x_elemdecl_info *d = x->info;
        sb_puts(s, "<!ELEMENT "); sb_puts(s, name);
        if (d && d->contentDescription) { sb_puts(s, " "); sb_puts(s, x_cs(d->contentDescription)); }
        sb_puts(s, ">");
        break;
    }
    case XN_ATTLIST: {
        x_attlist_info *a = x->info;
        sb_puts(s, "<!ATTLIST "); sb_puts(s, name);
        for (long i = 0; a && a->attributes && i < a->numberOfAttributes; i++) {
            sb_puts(s, " "); sb_puts(s, x_cs(a->attributes[i].attributeName));
            sb_puts(s, " "); sb_puts(s, x_cs(a->attributes[i].typeString));
            sb_puts(s, " "); sb_puts(s, x_cs(a->attributes[i].defaultString));
        }
        sb_puts(s, ">");
        break;
    }
    case XN_ENTITY: {
        x_entity_info *e = x->info;
        sb_puts(s, "<!ENTITY ");
        if (e && e->entityType == XE_PARAM) sb_puts(s, "% ");
        sb_puts(s, name);
        if (e && e->replacementText) {
            const char *t = x_cs(e->replacementText);
            char q = strchr(t, '"') ? '\'' : '"';
            sb_puts(s, " "); sb_putn(s, &q, 1); sb_puts(s, t); sb_putn(s, &q, 1);
        } else if (e) {
            sb_extid(s, &e->entityID);
            if (e->notationName) { sb_puts(s, " NDATA "); sb_puts(s, x_cs(e->notationName)); }
        }
        sb_puts(s, ">");
        break;
    }
    case XN_NOTATION: {
        x_doctype_info *d = x->info;
        sb_puts(s, "<!NOTATION "); sb_puts(s, name);
        if (d) sb_extid(s, &d->externalID);
        sb_puts(s, ">");
        break;
    }
    }
}
id CFXMLTreeCreateXMLData(void *alloc, id xmlTree) {
    (void)alloc;
    if (!xmlTree || !xnode_of(CFXMLTreeGetNode(xmlTree))) return 0;
    x_sb s = {0, 0, 0};
    x_ser(&s, xmlTree, 0);
    id d = CFDataCreate(0, (const u8 *)(s.b ? s.b : ""), s.n);
    free(s.b);
    return d;
}
