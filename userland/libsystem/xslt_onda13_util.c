/*
 * mOS libSystem — libxslt: a tabela de funções da libxml2, as variáveis globais, erros e mensagens
 * (xsltutils.h), segurança (security.h), locale (xsltlocale.h), depurador e profiler, gravação do resultado
 * (xsltSaveResultTo*), registro de extensões (extensions.h, extra.h) e init/cleanup (xslt.h).
 */
#include "xslt_onda13.h"

/* ================================================================ tabela da libxml2 */
static xslt13_lib_t g_lib;
static int g_lib_ok;
#define C(campo, nome) g_lib.campo = (void *)xml13_fn(#nome)
const xslt13_lib_t *xslt13_lib(void) {
    if (g_lib_ok) return &g_lib;
    C(NewDoc, xmlNewDoc); C(FreeDoc, xmlFreeDoc); C(NewDocNode, xmlNewDocNode); C(NewDocText, xmlNewDocText);
    C(NewDocTextLen, xmlNewDocTextLen); C(NewDocComment, xmlNewDocComment); C(NewDocPI, xmlNewDocPI);
    C(NewCDataBlock, xmlNewCDataBlock); C(AddChild, xmlAddChild); C(AddNextSibling, xmlAddNextSibling);
    C(UnlinkNode, xmlUnlinkNode); C(FreeNode, xmlFreeNode); C(FreeNodeList, xmlFreeNodeList); C(NewNs, xmlNewNs);
    C(SearchNs, xmlSearchNs); C(SearchNsByHref, xmlSearchNsByHref); C(GetNsList, xmlGetNsList);
    C(SetNsProp, xmlSetNsProp); C(HasNsProp, xmlHasNsProp); C(GetNsProp, xmlGetNsProp);
    C(NodeGetContent, xmlNodeGetContent); C(DocCopyNode, xmlDocCopyNode); C(DocGetRootElement, xmlDocGetRootElement);
    C(CreateIntSubset, xmlCreateIntSubset); C(NodeAddContentLen, xmlNodeAddContentLen); C(NodeGetBase, xmlNodeGetBase);
    C(BuildURI, xmlBuildURI); C(GetLineNo, xmlGetLineNo); C(htmlNewDocNoDtD, htmlNewDocNoDtD);
    C(StringTextNoenc, xmlStringTextNoenc); C(ReadFile, xmlReadFile); C(GetDocEntity, xmlGetDocEntity);
    C(XPNewContext, xmlXPathNewContext); C(XPFreeContext, xmlXPathFreeContext); C(XPCompile, xmlXPathCompile);
    C(XPCompiledEval, xmlXPathCompiledEval); C(XPFreeCompExpr, xmlXPathFreeCompExpr);
    C(XPFreeObject, xmlXPathFreeObject); C(XPCastToString, xmlXPathCastToString);
    C(XPCastToNumber, xmlXPathCastToNumber); C(XPCastToBoolean, xmlXPathCastToBoolean);
    C(XPCastNodeToString, xmlXPathCastNodeToString); C(XPCastStringToNumber, xmlXPathCastStringToNumber);
    C(XPNewNodeSet, xmlXPathNewNodeSet); C(XPNewString, xmlXPathNewString); C(XPNewFloat, xmlXPathNewFloat);
    C(XPNewBoolean, xmlXPathNewBoolean); C(XPNewValueTree, xmlXPathNewValueTree); C(XPWrapString, xmlXPathWrapString);
    C(XPWrapNodeSet, xmlXPathWrapNodeSet); C(XPObjectCopy, xmlXPathObjectCopy); C(XPNodeSetCreate, xmlXPathNodeSetCreate);
    C(XPNodeSetAdd, xmlXPathNodeSetAdd); C(XPNodeSetMerge, xmlXPathNodeSetMerge); C(XPFreeNodeSet, xmlXPathFreeNodeSet);
    C(XPCmpNodes, xmlXPathCmpNodes); C(XPNodeSetSort, xmlXPathNodeSetSort);
    C(XPRegisterVariableLookup, xmlXPathRegisterVariableLookup); C(XPRegisterFuncLookup, xmlXPathRegisterFuncLookup);
    C(XPFunctionLookup, xmlXPathFunctionLookup); C(valuePop, valuePop); C(valuePush, valuePush); C(XPErr, xmlXPathErr);
    C(XPOrderDocElems, xmlXPathOrderDocElems); C(XPIsNaN, xmlXPathIsNaN); C(XPIsInf, xmlXPathIsInf);
    C(XPtrEval, xmlXPtrEval); C(XPtrNewContext, xmlXPtrNewContext); C(HashCreate, xmlHashCreate);
    C(HashFree, xmlHashFree); C(HashAddEntry2, xmlHashAddEntry2); C(HashLookup2, xmlHashLookup2);
    C(HashUpdateEntry2, xmlHashUpdateEntry2); C(HashRemoveEntry2, xmlHashRemoveEntry2); C(HashScan, xmlHashScan);
    C(HashScanFull, xmlHashScanFull); C(HashSize, xmlHashSize); C(OBCreateFile, xmlOutputBufferCreateFile);
    C(OBCreateFilename, xmlOutputBufferCreateFilename); C(OBCreateFd, xmlOutputBufferCreateFd);
    C(AllocOB, xmlAllocOutputBuffer); C(OBWrite, xmlOutputBufferWrite); C(OBWriteString, xmlOutputBufferWriteString);
    C(OBFlush, xmlOutputBufferFlush); C(OBClose, xmlOutputBufferClose); C(OBGetContent, xmlOutputBufferGetContent);
    C(OBGetSize, xmlOutputBufferGetSize); C(NodeDumpOutput, xmlNodeDumpOutput);
    C(htmlDocContentDumpFormatOutput, htmlDocContentDumpFormatOutput);
    C(FindCharEncodingHandler, xmlFindCharEncodingHandler); C(DictCreate, xmlDictCreate); C(DictFree, xmlDictFree);
    C(DictReference, xmlDictReference); C(DictLookup, xmlDictLookup); C(UTF8Strsize, xmlUTF8Strsize);
    C(GetUTF8Char, xmlGetUTF8Char); C(URIEscapeStr, xmlURIEscapeStr); C(XIncludeProcessFlags, xmlXIncludeProcessFlags);
    C(XPRegisterFunc, xmlXPathRegisterFunc); C(XPRegisterFuncNS, xmlXPathRegisterFuncNS); C(XPRegisterNs, xmlXPathRegisterNs);
    C(XPPopString, xmlXPathPopString); C(XPPopNumber, xmlXPathPopNumber); C(XPPopNodeSet, xmlXPathPopNodeSet);
    C(XPNewNodeSetList, xmlXPathNewNodeSetList); C(NodeListGetString, xmlNodeListGetString);
    C(NewDocProp, xmlNewDocProp); C(FreeProp, xmlFreeProp); C(StrEqual, xmlStrEqual);
    g_lib_ok = 1;
    return &g_lib;
}

/* ================================================================ variáveis globais */
const char *xsltEngineVersion = "1.1.35";
const int xsltLibxsltVersion = 10135;
const int xsltLibxmlVersion = 20913;
int xsltMaxDepth = 3000;
int xsltMaxVars = 15000;
int xslDebugStatus;
const xmlChar *xsltExtMarker = (const xmlChar *)"Extension Element";

static void xslt13_err_padrao(void *ctx, const char *msg, ...) {
    (void)ctx;
    char b[2048];
    va_list ap;
    va_start(ap, msg);
    vsnprintf(b, sizeof b, msg, ap);
    va_end(ap);
    fputs(b, __stderrp);
}
void (*xsltGenericError)(void *ctx, const char *msg, ...) = xslt13_err_padrao;
void *xsltGenericErrorContext;
void (*xsltGenericDebug)(void *ctx, const char *msg, ...) = xslt13_err_padrao;
void *xsltGenericDebugContext;

void xsltSetGenericErrorFunc(void *ctx, xmlGenericErrorFunc handler) {
    xsltGenericErrorContext = ctx;
    xsltGenericError = handler ? handler : xslt13_err_padrao;
}
void xsltSetGenericDebugFunc(void *ctx, xmlGenericErrorFunc handler) {
    xsltGenericDebugContext = ctx;
    xsltGenericDebug = handler ? handler : xslt13_err_padrao;
}
void xsltSetTransformErrorFunc(xsltTransformContextPtr ctxt, void *ctx, xmlGenericErrorFunc handler) {
    if (!ctxt) return;
    ctxt->error = handler;
    ctxt->errctx = ctx;
}

void xsltPrintErrorContext(xsltTransformContextPtr ctxt, xsltStylesheetPtr style, xmlNodePtr node) {
    xmlGenericErrorFunc error = xsltGenericError;
    void *errctx = xsltGenericErrorContext;
    const xmlChar *file = 0, *name = 0;
    long line = 0;
    const char *type = "error";
    if (ctxt) {
        if (ctxt->state == XSLT_STATE_OK) ctxt->state = XSLT_STATE_ERROR;
        if (ctxt->error) { error = ctxt->error; errctx = ctxt->errctx; }
    }
    if (!node && ctxt) node = ctxt->inst;
    if (node) {
        if (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE) {
            file = ((xmlDocPtr)node)->URL;
        } else {
            line = L.GetLineNo ? L.GetLineNo(node) : 0;
            if (node->doc && node->doc->URL) file = node->doc->URL;
            if (node->name) name = node->name;
        }
    }
    if (ctxt) type = "runtime error";
    else if (style) type = "compilation error";
    if (file && line && name) error(errctx, "%s: file %s line %ld element %s\n", type, file, line, name);
    else if (file && name) error(errctx, "%s: file %s element %s\n", type, file, name);
    else if (file && line) error(errctx, "%s: file %s line %ld\n", type, file, line);
    else if (file) error(errctx, "%s: file %s\n", type, file);
    else if (name) error(errctx, "%s: element %s\n", type, name);
    else error(errctx, "%s\n", type);
}
void xsltTransformError(xsltTransformContextPtr ctxt, xsltStylesheetPtr style, xmlNodePtr node, const char *msg, ...) {
    xmlGenericErrorFunc error = xsltGenericError;
    void *errctx = xsltGenericErrorContext;
    if (ctxt && ctxt->error) { error = ctxt->error; errctx = ctxt->errctx; }
    xsltPrintErrorContext(ctxt, style, node);
    char b[4096];
    va_list ap;
    va_start(ap, msg);
    vsnprintf(b, sizeof b, msg, ap);
    va_end(ap);
    error(errctx, "%s", b);
}

/* ================================================================ utilidades */
int xslt13_whitespace(const xmlChar *s) {
    if (!s) return 1;
    for (; *s; s++) if (*s != ' ' && *s != '\t' && *s != '\n' && *s != '\r') return 0;
    return 1;
}
int xsltIsBlank(xmlChar *str) { return xslt13_whitespace(str); }
xmlChar *xslt13_strcat(xmlChar *a, const xmlChar *b) {
    if (!b) return a;
    size_t la = a ? strlen((const char *)a) : 0, lb = strlen((const char *)b);
    xmlChar *r = xml13_malloc(la + lb + 1);
    if (!r) return a;
    if (a) memcpy(r, a, la);
    memcpy(r + la, b, lb + 1);
    xml13_free(a);
    return r;
}
const xmlChar *xslt13_dict(xsltStylesheetPtr style, const xmlChar *s) {
    if (!s) return 0;
    if (style && style->dict && L.DictLookup) return L.DictLookup(style->dict, s, -1);
    static xmlDictPtr d;
    if (!d && L.DictCreate) d = L.DictCreate();
    return d && L.DictLookup ? L.DictLookup(d, s, -1) : s;
}
int xslt13_eh_xsl(xmlNodePtr n, const char *nome) {
    return n && n->type == XML_ELEMENT_NODE && n->ns && n->ns->href &&
           !strcmp((const char *)n->ns->href, (const char *)XSLT_NAMESPACE) && (!nome || !strcmp((const char *)n->name, nome));
}
xmlChar *xslt13_attr(xmlNodePtr n, const char *nome) {
    if (!n || n->type != XML_ELEMENT_NODE) return 0;
    for (xmlAttrPtr a = n->properties; a; a = a->next)
        if (!a->ns && !strcmp((const char *)a->name, nome)) return L.NodeListGetString(n->doc, a->children, 1);
    return 0;
}
xmlNsPtr *xslt13_ns_lista(xmlNodePtr n, int *nr) {
    xmlNsPtr *l = L.GetNsList ? L.GetNsList(n ? n->doc : 0, n) : 0;
    int k = 0;
    if (l) while (l[k]) k++;
    if (nr) *nr = k;
    return l;
}

xmlChar *xsltGetNsProp(xmlNodePtr node, const xmlChar *name, const xmlChar *nameSpace) {
    if (!node || !name || node->type != XML_ELEMENT_NODE) return 0;
    if (!nameSpace) return L.GetNsProp(node, name, 0);
    for (xmlAttrPtr a = node->properties; a; a = a->next) {
        if (strcmp((const char *)a->name, (const char *)name)) continue;
        if ((a->ns && a->ns->href && !strcmp((const char *)a->ns->href, (const char *)nameSpace)) ||
            (!a->ns && node->ns && node->ns->href && !strcmp((const char *)node->ns->href, (const char *)nameSpace)))
            return L.NodeListGetString(node->doc, a->children, 1);
    }
    return 0;
}
const xmlChar *xsltGetCNsProp(xsltStylesheetPtr style, xmlNodePtr node, const xmlChar *name, const xmlChar *nameSpace) {
    xmlChar *v = xsltGetNsProp(node, name, nameSpace);
    if (!v) return 0;
    const xmlChar *r = xslt13_dict(style, v);
    xml13_free(v);
    return r;
}
int xsltGetUTF8Char(const unsigned char *utf, int *len) {
    if (!utf || !len || *len < 1) goto erro;
    unsigned c = utf[0];
    int n;
    if (c < 0x80) { *len = 1; return (int)c; }
    if ((c & 0xE0) == 0xC0) { n = 2; c &= 0x1F; }
    else if ((c & 0xF0) == 0xE0) { n = 3; c &= 0x0F; }
    else if ((c & 0xF8) == 0xF0) { n = 4; c &= 0x07; }
    else goto erro;
    if (*len < n) goto erro;
    for (int i = 1; i < n; i++) {
        if ((utf[i] & 0xC0) != 0x80) goto erro;
        c = (c << 6) | (utf[i] & 0x3F);
    }
    if ((n == 2 && c < 0x80) || (n == 3 && c < 0x800) || (n == 4 && (c < 0x10000 || c > 0x10FFFF))) goto erro;
    *len = n;
    return (int)c;
erro:
    if (len) *len = 0;
    return -1;
}
const xmlChar *xsltSplitQName(xmlDictPtr dict, const xmlChar *name, const xmlChar **prefix) {
    if (prefix) *prefix = 0;
    if (!name || !dict) return name;
    if (name[0] == ':') return L.DictLookup(dict, name, -1);
    const xmlChar *c = (const xmlChar *)strchr((const char *)name, ':');
    if (!c) return L.DictLookup(dict, name, -1);
    if (prefix) *prefix = L.DictLookup(dict, name, (int)(c - name));
    return L.DictLookup(dict, c + 1, -1);
}
const xmlChar *xsltGetQNameURI(xmlNodePtr node, xmlChar **name) {
    if (!name) return 0;
    xmlChar *qn = *name;
    if (!qn || !qn[0]) return 0;
    if (!node) { xsltGenericError(xsltGenericErrorContext, "QName: no element for namespace lookup %s\n", qn); xml13_free(qn); *name = 0; return 0; }
    if (qn[0] == 'x' && qn[1] == 'm' && qn[2] == 'l' && qn[3] == 'n' && qn[4] == 's' && qn[5] == ':') return 0;
    char *dp = strchr((char *)qn, ':');
    if (!dp) return 0;
    *dp = 0;
    if (!strcmp((const char *)qn, "xml")) {
        xmlChar *loc = xml13_strdup(dp + 1);
        xml13_free(qn);
        *name = loc;
        return XML_XML_NAMESPACE;
    }
    xmlNsPtr ns = L.SearchNs(node->doc, node, qn);
    if (!ns) {
        *dp = ':';
        xsltGenericError(xsltGenericErrorContext, "%s:%s : no namespace bound to prefix %s\n", qn, dp + 1, qn);
        xml13_free(qn);
        *name = 0;
        return 0;
    }
    xmlChar *loc = xml13_strdup(dp + 1);
    xml13_free(qn);
    *name = loc;
    return ns->href;
}
const xmlChar *xsltGetQNameURI2(xsltStylesheetPtr style, xmlNodePtr node, const xmlChar **name) {
    if (!name || !*name) return 0;
    const xmlChar *qn = *name;
    const char *dp = strchr((const char *)qn, ':');
    if (!dp) return 0;
    xmlChar *pre = xml13_strndup((const char *)qn, (size_t)(dp - (const char *)qn));
    const xmlChar *uri = 0;
    if (!strcmp((const char *)pre, "xml")) uri = XML_XML_NAMESPACE;
    else {
        xmlNsPtr ns = node ? L.SearchNs(node->doc, node, pre) : 0;
        if (!ns) {
            xsltGenericError(xsltGenericErrorContext, "%s : no namespace bound to prefix %s\n", qn, pre);
            *name = 0;
            xml13_free(pre);
            return 0;
        }
        uri = ns->href;
    }
    *name = xslt13_dict(style, (const xmlChar *)dp + 1);
    xml13_free(pre);
    return xslt13_dict(style, uri);
}
/* QName de um atributo (resolvido no escopo do inst); devolve o nome local em xmlMalloc e a URI do dicionário */
xmlChar *xslt13_qname(xsltStylesheetPtr style, xmlNodePtr inst, const xmlChar *qn, const xmlChar **uri) {
    if (uri) *uri = 0;
    if (!qn) return 0;
    while (*qn == ' ' || *qn == '\t' || *qn == '\n' || *qn == '\r') qn++;
    size_t n = strlen((const char *)qn);
    while (n && (qn[n - 1] == ' ' || qn[n - 1] == '\t' || qn[n - 1] == '\n' || qn[n - 1] == '\r')) n--;
    xmlChar *t = xml13_strndup((const char *)qn, n);
    char *dp = strchr((char *)t, ':');
    if (!dp) return t;
    *dp = 0;
    const xmlChar *h = 0;
    if (!strcmp((const char *)t, "xml")) h = XML_XML_NAMESPACE;
    else {
        xmlNsPtr ns = inst ? L.SearchNs(inst->doc, inst, t) : 0;
        if (ns) h = ns->href;
        else xsltTransformError(0, style, inst, "%s:%s : no namespace bound to prefix %s\n", t, dp + 1, t);
    }
    if (uri && h) *uri = xslt13_dict(style, h);
    xmlChar *loc = xml13_strdup(dp + 1);
    xml13_free(t);
    return loc;
}

/* ================================================================ segurança */
struct _xsltSecurityPrefs { xsltSecurityCheck readFile, createFile, createDir, readNet, writeNet; };
static xsltSecurityPrefsPtr g_sec_padrao;

xsltSecurityPrefsPtr xsltNewSecurityPrefs(void) {
    xsltInitGlobals();
    xsltSecurityPrefsPtr s = xml13_malloc(sizeof *s);
    if (!s) { xsltTransformError(0, 0, 0, "xsltNewSecurityPrefs : malloc failed\n"); return 0; }
    memset(s, 0, sizeof *s);
    return s;
}
void xsltFreeSecurityPrefs(xsltSecurityPrefsPtr sec) {
    if (!sec) return;
    if (sec == g_sec_padrao) g_sec_padrao = 0;
    xml13_free(sec);
}
int xsltSetSecurityPrefs(xsltSecurityPrefsPtr sec, xsltSecurityOption option, xsltSecurityCheck func) {
    xsltInitGlobals();
    if (!sec) return -1;
    switch (option) {
    case XSLT_SECPREF_READ_FILE: sec->readFile = func; return 0;
    case XSLT_SECPREF_WRITE_FILE: sec->createFile = func; return 0;
    case XSLT_SECPREF_CREATE_DIRECTORY: sec->createDir = func; return 0;
    case XSLT_SECPREF_READ_NETWORK: sec->readNet = func; return 0;
    case XSLT_SECPREF_WRITE_NETWORK: sec->writeNet = func; return 0;
    }
    return -1;
}
xsltSecurityCheck xsltGetSecurityPrefs(xsltSecurityPrefsPtr sec, xsltSecurityOption option) {
    if (!sec) return 0;
    switch (option) {
    case XSLT_SECPREF_READ_FILE: return sec->readFile;
    case XSLT_SECPREF_WRITE_FILE: return sec->createFile;
    case XSLT_SECPREF_CREATE_DIRECTORY: return sec->createDir;
    case XSLT_SECPREF_READ_NETWORK: return sec->readNet;
    case XSLT_SECPREF_WRITE_NETWORK: return sec->writeNet;
    }
    return 0;
}
void xsltSetDefaultSecurityPrefs(xsltSecurityPrefsPtr sec) { g_sec_padrao = sec; }
xsltSecurityPrefsPtr xsltGetDefaultSecurityPrefs(void) { return g_sec_padrao; }
int xsltSetCtxtSecurityPrefs(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt) {
    if (!ctxt) return -1;
    ctxt->sec = sec;
    return 0;
}
int xsltSecurityAllow(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const char *value) {
    (void)sec; (void)ctxt; (void)value;
    return 1;
}
int xsltSecurityForbid(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const char *value) {
    (void)sec; (void)ctxt; (void)value;
    return 0;
}
/* esquema da URI ("file" se não houver) e o caminho local */
static int uri_local(const char *url, const char **caminho) {
    const char *p = url;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.') p++;
    if (*p != ':' || p == url || (p - url == 1)) { *caminho = url; return 1; }
    if (!strncasecmp(url, "file:", 5)) {
        const char *c = url + 5;
        if (!strncmp(c, "//localhost/", 12)) c += 11;
        else if (!strncmp(c, "///", 3)) c += 2;
        *caminho = c;
        return 1;
    }
    *caminho = url;
    return 0;
}
static int existe_dir(const char *d) {
    int fd = open(d, 0);
    if (fd < 0) return 0;
    close(fd);
    return 1;
}
int xsltCheckWrite(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const xmlChar *URL) {
    if (!sec || !URL) return 1;
    const char *cam;
    if (uri_local((const char *)URL, &cam)) {
        if (sec->createFile && sec->createFile(sec, ctxt, cam) == 0) {
            xsltTransformError(ctxt, 0, 0, "File write for %s refused\n", URL);
            return 0;
        }
        const char *barra = strrchr(cam, '/');
        if (barra && barra != cam && sec->createDir) {
            char *dir = (char *)xml13_strndup(cam, (size_t)(barra - cam));
            int ok = existe_dir(dir) || sec->createDir(sec, ctxt, dir) != 0;
            if (!ok) xsltTransformError(ctxt, 0, 0, "Directory creation for %s refused\n", URL);
            xml13_free(dir);
            if (!ok) return 0;
        }
    } else if (sec->writeNet && sec->writeNet(sec, ctxt, (const char *)URL) == 0) {
        xsltTransformError(ctxt, 0, 0, "File write for %s refused\n", URL);
        return 0;
    }
    return 1;
}
int xsltCheckRead(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const xmlChar *URL) {
    if (!sec || !URL) return 1;
    const char *cam;
    if (uri_local((const char *)URL, &cam)) {
        if (sec->readFile && sec->readFile(sec, ctxt, cam) == 0) {
            xsltTransformError(ctxt, 0, 0, "Local file read for %s refused\n", URL);
            return 0;
        }
    } else if (sec->readNet && sec->readNet(sec, ctxt, (const char *)URL) == 0) {
        xsltTransformError(ctxt, 0, 0, "Network file read for %s refused\n", URL);
        return 0;
    }
    return 1;
}

/* ================================================================ locale (coleção do POSIX: ordem dos bytes UTF-8) */
typedef struct xslt13_loc { struct xslt13_loc *prox; char nome[32]; } xslt13_loc;
static xslt13_loc *g_locs;
xsltLocale xsltNewLocale(const xmlChar *languageTag) {
    if (!languageTag) return 0;
    char ll[4] = {0}, cc[3] = {0};
    const xmlChar *p = languageTag;
    int i = 0;
    while (i < 3 && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) ll[i++] = (char)(*p++ | 0x20);
    if (i < 2) return 0;
    if (*p == '-' || *p == '_') {
        p++;
        int k = 0;
        while (k < 2 && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) cc[k++] = (char)(*p++ & ~0x20);
        if (k != 2) return 0;
    }
    if (*p) return 0;
    xslt13_loc *l = calloc(1, sizeof *l);
    if (!l) return 0;
    snprintf(l->nome, sizeof l->nome, cc[0] ? "%s_%s.UTF-8" : "%s.UTF-8", ll, cc);
    l->prox = g_locs;
    g_locs = l;
    return l;
}
void xsltFreeLocale(xsltLocale locale) {
    for (xslt13_loc **pp = &g_locs; *pp; pp = &(*pp)->prox)
        if (*pp == locale) { xslt13_loc *l = *pp; *pp = l->prox; free(l); return; }
}
void xsltFreeLocales(void) {
    while (g_locs) { xslt13_loc *l = g_locs; g_locs = l->prox; free(l); }
}
xsltLocaleChar *xsltStrxfrm(xsltLocale locale, const xmlChar *string) {
    (void)locale;
    return string ? xml13_strdup((const char *)string) : 0;
}
int xsltLocaleStrcmp(xsltLocale locale, const xsltLocaleChar *str1, const xsltLocaleChar *str2) {
    (void)locale;
    if (str1 == str2) return 0;
    if (!str1) return -1;
    if (!str2) return 1;
    return strcmp((const char *)str1, (const char *)str2);
}

/* ================================================================ depurador */
static struct { xsltHandleDebuggerCallback handler; xsltAddCallCallback add; xsltDropCallCallback drop; } g_dbg;
int xsltSetDebuggerCallbacks(int no, void *block) {
    if (no != 3 || !block) return -1;
    void **b = block;
    g_dbg.handler = (xsltHandleDebuggerCallback)b[0];
    g_dbg.add = (xsltAddCallCallback)b[1];
    g_dbg.drop = (xsltDropCallCallback)b[2];
    return 0;
}
void xslHandleDebugger(xmlNodePtr cur, xmlNodePtr node, xsltTemplatePtr templ, xsltTransformContextPtr ctxt) {
    if (g_dbg.handler) g_dbg.handler(cur, node, templ, ctxt);
}
int xslAddCall(xsltTemplatePtr templ, xmlNodePtr source) { return g_dbg.add ? g_dbg.add(templ, source) : 0; }
void xslDropCall(void) { if (g_dbg.drop) g_dbg.drop(); }
void xsltSetDebuggerStatus(int value) { xslDebugStatus = value; }
int xsltGetDebuggerStatus(void) { return xslDebugStatus; }
static xsltDebugTraceCodes g_trace = XSLT_TRACE_ALL;
void xsltDebugSetDefaultTrace(xsltDebugTraceCodes val) { g_trace = val; }
xsltDebugTraceCodes xsltDebugGetDefaultTrace(void) { return g_trace; }

/* ================================================================ profiler */
struct xslt13_ts { long tv_sec; long tv_nsec; };
int clock_gettime(int clk, struct xslt13_ts *ts);
static long g_calib = -1;
long xsltTimestamp(void) {
    static struct xslt13_ts ini;
    static int tem;
    struct xslt13_ts t;
    if (!tem) { clock_gettime(6 /* CLOCK_MONOTONIC */, &ini); tem = 1; }
    clock_gettime(6, &t);
    return (t.tv_sec - ini.tv_sec) * 100000L + (t.tv_nsec - ini.tv_nsec) / 10000L;
}
void xsltCalibrateAdjust(long delta) {
    if (g_calib < 0) g_calib = 0;
    g_calib += delta;
}
static int templ_ordem(const void *a, const void *b) {
    xsltTemplatePtr x = *(xsltTemplatePtr const *)a, y = *(xsltTemplatePtr const *)b;
    return x->time < y->time ? 1 : x->time > y->time ? -1 : 0;
}
static int coleta_templ(xsltTransformContextPtr ctxt, xsltTemplatePtr **out) {
    int n = 0, cap = 0;
    xsltTemplatePtr *v = 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltTemplatePtr t = s->templates; t; t = t->next) {
            if (t->nbCalls <= 0) continue;
            if (n >= cap) { cap = cap ? cap * 2 : 32; v = realloc(v, (size_t)cap * sizeof *v); if (!v) return 0; }
            v[n++] = t;
        }
    if (n) qsort(v, (size_t)n, sizeof *v, templ_ordem);
    *out = v;
    return n;
}
void xsltSaveProfiling(xsltTransformContextPtr ctxt, FILE *output) {
    if (!ctxt || !output || !ctxt->profile) return;
    xsltTemplatePtr *v = 0;
    int n = coleta_templ(ctxt, &v);
    fprintf(output, "%6s%20s%20s%10s  Calls Tot 100us Avg\n\n", "number", "match", "name", "mode");
    long tot = 0;
    int chamadas = 0;
    for (int i = 0; i < n; i++) {
        xsltTemplatePtr t = v[i];
        fprintf(output, "%5d ", i);
        fprintf(output, "%20s", t->match ? (const char *)t->match : "");
        fprintf(output, "%20s", t->name ? (const char *)t->name : "");
        fprintf(output, "%10s", t->mode ? (const char *)t->mode : "");
        fprintf(output, " %6d", t->nbCalls);
        fprintf(output, " %6ld %6ld\n", (long)t->time, (long)(t->time / (unsigned long)t->nbCalls));
        chamadas += t->nbCalls;
        tot += (long)t->time;
    }
    fprintf(output, "\n%30s%26s %6d %6ld\n", "Total", "", chamadas, tot);
    free(v);
}
xmlDocPtr xsltGetProfileInformation(xsltTransformContextPtr ctxt) {
    if (!ctxt || !ctxt->profile) return 0;
    xmlDocPtr d = L.NewDoc((const xmlChar *)"1.0");
    xmlNodePtr raiz = L.NewDocNode(d, 0, (const xmlChar *)"profile", 0);
    L.AddChild((xmlNodePtr)d, raiz);
    xsltTemplatePtr *v = 0;
    int n = coleta_templ(ctxt, &v);
    char b[64];
    for (int i = 0; i < n; i++) {
        xsltTemplatePtr t = v[i];
        xmlNodePtr e = L.NewDocNode(d, 0, (const xmlChar *)"template", 0);
        L.AddChild(raiz, e);
        snprintf(b, sizeof b, "%d", i + 1);
        L.SetNsProp(e, 0, (const xmlChar *)"rank", (const xmlChar *)b);
        L.SetNsProp(e, 0, (const xmlChar *)"match", t->match ? t->match : (const xmlChar *)"");
        L.SetNsProp(e, 0, (const xmlChar *)"name", t->name ? t->name : (const xmlChar *)"");
        L.SetNsProp(e, 0, (const xmlChar *)"mode", t->mode ? t->mode : (const xmlChar *)"");
        snprintf(b, sizeof b, "%d", t->nbCalls);
        L.SetNsProp(e, 0, (const xmlChar *)"calls", (const xmlChar *)b);
        snprintf(b, sizeof b, "%ld", (long)t->time);
        L.SetNsProp(e, 0, (const xmlChar *)"time", (const xmlChar *)b);
        snprintf(b, sizeof b, "%ld", (long)(t->time / (unsigned long)t->nbCalls));
        L.SetNsProp(e, 0, (const xmlChar *)"average", (const xmlChar *)b);
    }
    free(v);
    return d;
}

/* ================================================================ gravação do resultado */
static const xmlChar *imp_ptr(xsltStylesheetPtr s, size_t off) {
    for (; s; s = xsltNextImport(s)) {
        const xmlChar *v = *(const xmlChar **)((char *)s + off);
        if (v) return v;
    }
    return 0;
}
static int imp_int(xsltStylesheetPtr s, size_t off) {
    for (; s; s = xsltNextImport(s)) {
        int v = *(int *)((char *)s + off);
        if (v != -1) return v;
    }
    return -1;
}
#define IMP_PTR(s, campo) imp_ptr((s), offsetof(xsltStylesheet, campo))
#define IMP_INT(s, campo) imp_int((s), offsetof(xsltStylesheet, campo))

static void texto_saida(xmlOutputBufferPtr buf, xmlNodePtr cur) {
    for (; cur; cur = cur->next) {
        if ((cur->type == XML_TEXT_NODE || cur->type == XML_CDATA_SECTION_NODE) && cur->content)
            L.OBWriteString(buf, (const char *)cur->content);
        else if (cur->type == XML_ELEMENT_NODE || cur->type == XML_DOCUMENT_FRAG_NODE) texto_saida(buf, cur->children);
    }
}
int xsltSaveResultTo(xmlOutputBufferPtr buf, xmlDocPtr result, xsltStylesheetPtr style) {
    if (!buf || !result) return -1;
    if (!result->children || (result->children->type == XML_DTD_NODE && !result->children->next)) return 0;
    const xmlChar *method = style ? IMP_PTR(style, method) : 0;
    const xmlChar *encoding = style ? IMP_PTR(style, encoding) : 0;
    int indent = style ? IMP_INT(style, indent) : -1;
    int base = ((xslt13_ob *)buf)->written;
    if (!method && result->type == XML_HTML_DOCUMENT_NODE) method = (const xmlChar *)"html";
    if (method && !strcmp((const char *)method, "html")) {
        int (*meta)(xmlDocPtr, const xmlChar *) = XF(int (*)(xmlDocPtr, const xmlChar *), htmlSetMetaEncoding);
        if (meta) meta(result, encoding ? encoding : (const xmlChar *)"UTF-8");
        if (indent == -1) indent = 1;
        L.htmlDocContentDumpFormatOutput(buf, result, (const char *)encoding, indent);
        L.OBFlush(buf);
    } else if (method && !strcmp((const char *)method, "xhtml")) {
        L.OBWriteString(buf, "<?xml version=\"1.0\"");
        if (encoding) { L.OBWriteString(buf, " encoding=\""); L.OBWriteString(buf, (const char *)encoding); L.OBWriteString(buf, "\""); }
        L.OBWriteString(buf, "?>\n");
        for (xmlNodePtr c = result->children; c; c = c->next) L.NodeDumpOutput(buf, result, c, 0, indent == 1, (const char *)encoding);
        L.OBWriteString(buf, "\n");
        L.OBFlush(buf);
    } else if (method && !strcmp((const char *)method, "text")) {
        texto_saida(buf, result->children);
        L.OBFlush(buf);
    } else {
        int omit = style ? IMP_INT(style, omitXmlDeclaration) : -1;
        int standalone = style ? IMP_INT(style, standalone) : -1;
        if (omit != 1) {
            L.OBWriteString(buf, "<?xml version=");
            if (result->version) {
                L.OBWriteString(buf, "\"");
                L.OBWriteString(buf, (const char *)result->version);
                L.OBWriteString(buf, "\"");
            } else L.OBWriteString(buf, "\"1.0\"");
            const xmlChar *enc = encoding ? encoding : result->encoding;
            if (enc) {
                L.OBWriteString(buf, " encoding=\"");
                L.OBWriteString(buf, (const char *)enc);
                L.OBWriteString(buf, "\"");
            }
            if (standalone == 0) L.OBWriteString(buf, " standalone=\"no\"");
            else if (standalone == 1) L.OBWriteString(buf, " standalone=\"yes\"");
            L.OBWriteString(buf, "?>\n");
        }
        xmlNodePtr filhos = result->children;
        for (xmlNodePtr c = filhos; c; c = c->next) {
            L.NodeDumpOutput(buf, result, c, 0, indent == 1, (const char *)encoding);
            if (indent && (c->type == XML_DTD_NODE || (c->type == XML_COMMENT_NODE && c->next)))
                L.OBWriteString(buf, "\n");
        }
        if (indent) L.OBWriteString(buf, "\n");
        L.OBFlush(buf);
    }
    return ((xslt13_ob *)buf)->written - base;
}
static void *codificador(xsltStylesheetPtr style, xmlDocPtr result) {
    const xmlChar *enc = style ? IMP_PTR(style, encoding) : 0;
    if (!enc && result) enc = result->encoding;
    if (!enc || !strcasecmp((const char *)enc, "UTF-8")) return 0;
    return L.FindCharEncodingHandler ? L.FindCharEncodingHandler((const char *)enc) : 0;
}
int xsltSaveResultToFilename(const char *URL, xmlDocPtr result, xsltStylesheetPtr style, int compression) {
    if (!URL || !result) return -1;
    if (!result->children) return 0;
    xmlOutputBufferPtr buf = L.OBCreateFilename(URL, codificador(style, result), compression);
    if (!buf) return -1;
    xsltSaveResultTo(buf, result, style);
    return L.OBClose(buf);
}
int xsltSaveResultToFile(FILE *file, xmlDocPtr result, xsltStylesheetPtr style) {
    if (!file || !result) return -1;
    if (!result->children) return 0;
    xmlOutputBufferPtr buf = L.OBCreateFile(file, codificador(style, result));
    if (!buf) return -1;
    xsltSaveResultTo(buf, result, style);
    return L.OBClose(buf);
}
int xsltSaveResultToFd(int fd, xmlDocPtr result, xsltStylesheetPtr style) {
    if (fd < 0 || !result) return -1;
    if (!result->children) return 0;
    xmlOutputBufferPtr buf = L.OBCreateFd(fd, codificador(style, result));
    if (!buf) return -1;
    xsltSaveResultTo(buf, result, style);
    return L.OBClose(buf);
}
int xsltSaveResultToString(xmlChar **doc_txt_ptr, int *doc_txt_len, xmlDocPtr result, xsltStylesheetPtr style) {
    if (!doc_txt_ptr || !doc_txt_len) return -1;
    *doc_txt_ptr = 0;
    *doc_txt_len = 0;
    if (!result) return -1;
    if (!result->children) return 0;
    xmlOutputBufferPtr buf = L.AllocOB(codificador(style, result));
    if (!buf) return -1;
    xsltSaveResultTo(buf, result, style);
    /* com codificador o texto convertido fica em conv, senão em buffer (como no libxslt) */
    void *alvo = ((xslt13_ob *)buf)->conv ? ((xslt13_ob *)buf)->conv : ((xslt13_ob *)buf)->buffer;
    const xmlChar *(*conteudo)(const void *) = XF(const xmlChar *(*)(const void *), xmlBufContent);
    size_t (*uso)(void *) = XF(size_t (*)(void *), xmlBufUse);
    const xmlChar *c = (conteudo && alvo) ? conteudo(alvo) : L.OBGetContent(buf);
    size_t n = (uso && alvo) ? uso(alvo) : L.OBGetSize(buf);
    if (c) {
        *doc_txt_ptr = xml13_strndup((const char *)c, n);
        *doc_txt_len = (int)n;
    }
    L.OBClose(buf);
    return 0;
}

/* ================================================================ XPath compilado */
xmlXPathCompExprPtr xsltXPathCompileFlags(xsltStylesheetPtr style, const xmlChar *str, int flags) {
    (void)flags;
    if (!str) return 0;
    xmlXPathCompExprPtr c = L.XPCompile(str);
    (void)style;
    return c;
}
xmlXPathCompExprPtr xsltXPathCompile(xsltStylesheetPtr style, const xmlChar *str) {
    return xsltXPathCompileFlags(style, str, 0);
}

/* ================================================================ extensões */
typedef struct { xsltExtInitFunction initFunc; xsltExtShutdownFunction shutdownFunc;
                 xsltStyleExtInitFunction styleInitFunc; xsltStyleExtShutdownFunction styleShutdownFunc; } ext_mod;
typedef struct { xsltPreComputeFunction precomp; xsltTransformFunction transform; } ext_elem;
typedef struct { ext_mod *mod; void *data; } ext_dado;
typedef struct ext_def { struct ext_def *next; xmlChar *prefix, *URI; void *data; } ext_def;

static xmlHashTablePtr g_mods, g_funcs, g_elems, g_tops;

static xmlHashTablePtr hash_de(xmlHashTablePtr *h) {
    if (!*h) *h = L.HashCreate(10);
    return *h;
}
static void libera_entrada(void *p, const xmlChar *n) { (void)n; xml13_free(p); }

int xsltRegisterExtModuleFull(const xmlChar *URI, xsltExtInitFunction initFunc, xsltExtShutdownFunction shutdownFunc,
                              xsltStyleExtInitFunction styleInitFunc, xsltStyleExtShutdownFunction styleShutdownFunc) {
    if (!URI || !initFunc) return -1;
    xmlHashTablePtr h = hash_de(&g_mods);
    if (!h) return -1;
    ext_mod *m = L.HashLookup2(h, URI, 0);
    if (m) return m->initFunc == initFunc ? 0 : -1;
    m = xml13_malloc(sizeof *m);
    if (!m) return -1;
    m->initFunc = initFunc; m->shutdownFunc = shutdownFunc;
    m->styleInitFunc = styleInitFunc; m->styleShutdownFunc = styleShutdownFunc;
    return L.HashAddEntry2(h, URI, 0, m);
}
int xsltRegisterExtModule(const xmlChar *URI, xsltExtInitFunction initFunc, xsltExtShutdownFunction shutdownFunc) {
    return xsltRegisterExtModuleFull(URI, initFunc, shutdownFunc, 0, 0);
}
int xsltUnregisterExtModule(const xmlChar *URI) {
    if (!URI || !g_mods) return -1;
    return L.HashRemoveEntry2(g_mods, URI, 0, libera_entrada);
}
int xsltRegisterExtModuleFunction(const xmlChar *name, const xmlChar *URI, xmlXPathFunction function) {
    if (!name || !URI || !function) return -1;
    xmlHashTablePtr h = hash_de(&g_funcs);
    return h ? L.HashUpdateEntry2(h, name, URI, (void *)function, 0) : -1;
}
xmlXPathFunction xsltExtModuleFunctionLookup(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_funcs) return 0;
    return (xmlXPathFunction)L.HashLookup2(g_funcs, name, URI);
}
int xsltUnregisterExtModuleFunction(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_funcs) return -1;
    return L.HashRemoveEntry2(g_funcs, name, URI, 0);
}
int xsltRegisterExtModuleElement(const xmlChar *name, const xmlChar *URI, xsltPreComputeFunction precomp,
                                 xsltTransformFunction transform) {
    if (!name || !URI || !transform) return -1;
    xmlHashTablePtr h = hash_de(&g_elems);
    if (!h) return -1;
    ext_elem *e = xml13_malloc(sizeof *e);
    if (!e) return -1;
    e->precomp = precomp;
    e->transform = transform;
    return L.HashUpdateEntry2(h, name, URI, e, libera_entrada);
}
xsltTransformFunction xsltExtModuleElementLookup(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_elems) return 0;
    ext_elem *e = L.HashLookup2(g_elems, name, URI);
    return e ? e->transform : 0;
}
xsltPreComputeFunction xsltExtModuleElementPreComputeLookup(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_elems) return 0;
    ext_elem *e = L.HashLookup2(g_elems, name, URI);
    return e ? e->precomp : 0;
}
int xsltUnregisterExtModuleElement(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_elems) return -1;
    return L.HashRemoveEntry2(g_elems, name, URI, libera_entrada);
}
int xsltRegisterExtModuleTopLevel(const xmlChar *name, const xmlChar *URI, xsltTopLevelFunction function) {
    if (!name || !URI || !function) return -1;
    xmlHashTablePtr h = hash_de(&g_tops);
    return h ? L.HashUpdateEntry2(h, name, URI, (void *)function, 0) : -1;
}
xsltTopLevelFunction xsltExtModuleTopLevelLookup(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_tops) return 0;
    return (xsltTopLevelFunction)L.HashLookup2(g_tops, name, URI);
}
int xsltUnregisterExtModuleTopLevel(const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI || !g_tops) return -1;
    return L.HashRemoveEntry2(g_tops, name, URI, 0);
}

/* prefixos de extensão do stylesheet (style->nsDefs) */
int xsltRegisterExtPrefix(xsltStylesheetPtr style, const xmlChar *prefix, const xmlChar *URI) {
    if (!style || !URI) return -1;
    for (ext_def *d = style->nsDefs; d; d = d->next)
        if (((!prefix && !d->prefix) || (prefix && d->prefix && !strcmp((const char *)prefix, (const char *)d->prefix))) &&
            !strcmp((const char *)URI, (const char *)d->URI))
            return 1;
    ext_def *d = xml13_malloc(sizeof *d);
    if (!d) return -1;
    memset(d, 0, sizeof *d);
    d->prefix = prefix ? xml13_strdup((const char *)prefix) : 0;
    d->URI = xml13_strdup((const char *)URI);
    d->next = style->nsDefs;
    style->nsDefs = d;
    /* um módulo registrado pode pedir os dados do stylesheet já agora */
    if (g_mods && L.HashLookup2(g_mods, URI, 0)) xsltStyleGetExtData(style, URI);
    return 0;
}
int xsltCheckExtPrefix(xsltStylesheetPtr style, const xmlChar *URI) {
    if (!style || !style->nsDefs) return 0;
    const xmlChar *pre = URI ? URI : (const xmlChar *)"#default";
    for (ext_def *d = style->nsDefs; d; d = d->next) {
        const xmlChar *p = d->prefix ? d->prefix : (const xmlChar *)"#default";
        if (!strcmp((const char *)p, (const char *)pre)) return 1;
    }
    return 0;
}
int xsltCheckExtURI(xsltStylesheetPtr style, const xmlChar *URI) {
    if (!style || !URI) return 0;
    for (ext_def *d = style->nsDefs; d; d = d->next) if (!strcmp((const char *)d->URI, (const char *)URI)) return 1;
    return 0;
}
void xsltFreeExts(xsltStylesheetPtr style) {
    if (!style) return;
    ext_def *d = style->nsDefs;
    while (d) { ext_def *n = d->next; xml13_free(d->prefix); xml13_free(d->URI); xml13_free(d); d = n; }
    style->nsDefs = 0;
}
void *xsltStyleGetExtData(xsltStylesheetPtr style, const xmlChar *URI) {
    if (!style || !URI) return 0;
    xsltStylesheetPtr p = style->principal ? style->principal : style;
    for (xsltStylesheetPtr s = p; s; s = xsltNextImport(s))
        if (s->extInfos) {
            ext_dado *e = L.HashLookup2(s->extInfos, URI, 0);
            if (e) return e->data;
        }
    ext_mod *m = g_mods ? L.HashLookup2(g_mods, URI, 0) : 0;
    if (!m) return 0;
    void *data = m->styleInitFunc ? m->styleInitFunc(p, URI) : 0;
    if (!p->extInfos) p->extInfos = L.HashCreate(10);
    ext_dado *e = xml13_malloc(sizeof *e);
    if (!e || !p->extInfos) return data;
    e->mod = m;
    e->data = data;
    L.HashAddEntry2(p->extInfos, URI, 0, e);
    return data;
}
xmlHashTablePtr xsltGetExtInfo(xsltStylesheetPtr style, const xmlChar *URI) {
    if (!style || !style->extInfos || !URI) return 0;
    ext_dado *e = L.HashLookup2(style->extInfos, URI, 0);
    return e ? e->data : 0;
}
typedef struct { xsltStylesheetPtr style; } st_scan;
static void style_shut(void *payload, void *data, const xmlChar *name) {
    ext_dado *e = payload;
    st_scan *s = data;
    if (e && e->mod && e->mod->styleShutdownFunc) e->mod->styleShutdownFunc(s->style, name, e->data);
}
void xsltShutdownExts(xsltStylesheetPtr style) {
    if (!style || !style->extInfos) return;
    st_scan s = {style};
    L.HashScan(style->extInfos, style_shut, &s);
    L.HashFree(style->extInfos, libera_entrada);
    style->extInfos = 0;
}
void *xsltGetExtData(xsltTransformContextPtr ctxt, const xmlChar *URI) {
    if (!ctxt || !URI) return 0;
    if (ctxt->extInfos) {
        ext_dado *e = L.HashLookup2(ctxt->extInfos, URI, 0);
        if (e) return e->data;
    }
    ext_mod *m = g_mods ? L.HashLookup2(g_mods, URI, 0) : 0;
    if (!m) return 0;
    if (!ctxt->extInfos) ctxt->extInfos = L.HashCreate(10);
    ext_dado *e = xml13_malloc(sizeof *e);
    if (!e || !ctxt->extInfos) return 0;
    e->mod = m;
    e->data = 0;
    L.HashAddEntry2(ctxt->extInfos, URI, 0, e);
    e->data = m->initFunc(ctxt, URI);
    return e->data;
}
int xsltInitCtxtExts(xsltTransformContextPtr ctxt) {
    if (!ctxt) return -1;
    int n = 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (ext_def *d = s->nsDefs; d; d = d->next)
            if (g_mods && L.HashLookup2(g_mods, d->URI, 0)) {
                int tinha = ctxt->extInfos && L.HashLookup2(ctxt->extInfos, d->URI, 0);
                xsltGetExtData(ctxt, d->URI);
                if (!tinha) n++;
            }
    return n;
}
typedef struct { xsltTransformContextPtr ctxt; } ct_scan;
static void ctxt_shut(void *payload, void *data, const xmlChar *name) {
    ext_dado *e = payload;
    ct_scan *s = data;
    if (e && e->mod && e->mod->shutdownFunc) e->mod->shutdownFunc(s->ctxt, name, e->data);
}
void xsltShutdownCtxtExts(xsltTransformContextPtr ctxt) {
    if (!ctxt || !ctxt->extInfos) return;
    ct_scan s = {ctxt};
    L.HashScan(ctxt->extInfos, ctxt_shut, &s);
    L.HashFree(ctxt->extInfos, libera_entrada);
    ctxt->extInfos = 0;
}
int xsltRegisterExtFunction(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI,
                            xmlXPathFunction function) {
    if (!ctxt || !name || !URI || !function) return -1;
    if (ctxt->xpathCtxt) L.XPRegisterFuncNS(ctxt->xpathCtxt, name, URI, function);
    if (!ctxt->extFunctions) ctxt->extFunctions = L.HashCreate(10);
    if (!ctxt->extFunctions) return -1;
    return L.HashAddEntry2(ctxt->extFunctions, name, URI, (void *)function);
}
int xsltRegisterExtElement(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI,
                           xsltTransformFunction function) {
    if (!ctxt || !name || !URI || !function) return -1;
    if (!ctxt->extElements) ctxt->extElements = L.HashCreate(10);
    if (!ctxt->extElements) return -1;
    return L.HashAddEntry2(ctxt->extElements, name, URI, (void *)function);
}
void xsltFreeCtxtExts(xsltTransformContextPtr ctxt) {
    if (!ctxt) return;
    if (ctxt->extElements) L.HashFree(ctxt->extElements, 0);
    if (ctxt->extFunctions) L.HashFree(ctxt->extFunctions, 0);
    ctxt->extElements = ctxt->extFunctions = 0;
}
xsltTransformFunction xsltExtElementLookup(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI) {
    if (!name || !URI) return 0;
    if (ctxt && ctxt->extElements) {
        xsltTransformFunction f = (xsltTransformFunction)L.HashLookup2(ctxt->extElements, name, URI);
        if (f) return f;
    }
    return xsltExtModuleElementLookup(name, URI);
}
xsltTransformContextPtr xsltXPathGetTransformContext(xmlXPathParserContextPtr ctxt) {
    if (!ctxt || !ctxt->context) return 0;
    return ctxt->context->extra;
}
static void elem_precomp_livre(xsltElemPreCompPtr comp) { xml13_free(comp); }
void xsltInitElemPreComp(xsltElemPreCompPtr comp, xsltStylesheetPtr style, xmlNodePtr inst,
                         xsltTransformFunction function, xsltElemPreCompDeallocator freeFunc) {
    if (!comp) return;
    comp->type = XSLT_FUNC_EXTENSION;
    comp->func = function;
    comp->inst = inst;
    comp->free = freeFunc;
    if (style) {
        comp->next = style->preComps;
        style->preComps = comp;
    }
}
xsltElemPreCompPtr xsltNewElemPreComp(xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction function) {
    xsltElemPreCompPtr c = xml13_malloc(sizeof *c);
    if (!c) { xsltTransformError(0, style, 0, "xsltNewExtElement : malloc failed\n"); return 0; }
    memset(c, 0, sizeof *c);
    xsltInitElemPreComp(c, style, inst, function, elem_precomp_livre);
    return c;
}
xsltElemPreCompPtr xsltPreComputeExtModuleElement(xsltStylesheetPtr style, xmlNodePtr inst) {
    if (!style || !inst || inst->type != XML_ELEMENT_NODE || !inst->ns) return 0;
    ext_elem *e = g_elems ? L.HashLookup2(g_elems, inst->name, inst->ns->href) : 0;
    if (!e) return 0;
    if (e->precomp) return e->precomp(style, inst, e->transform);
    return xsltNewElemPreComp(style, inst, e->transform);
}

static void dump_func(void *payload, void *data, const xmlChar *name, const xmlChar *ns, const xmlChar *n3) {
    (void)payload; (void)n3;
    fprintf((FILE *)data, "{%s}%s\n", ns ? (const char *)ns : "", name ? (const char *)name : "");
}
static void dump_mod(void *payload, void *data, const xmlChar *name, const xmlChar *ns, const xmlChar *n3) {
    (void)payload; (void)ns; (void)n3;
    fprintf((FILE *)data, "%s\n", name ? (const char *)name : "");
}
void xsltDebugDumpExtensions(FILE *output) {
    FILE *o = output ? output : __stdoutp;
    fputs("Registered XSLT Extensions\n--------------------------\n", o);
    if (!g_funcs) fputs("No registered extension functions\n", o);
    else { fputs("Registered Extension Functions:\n", o); L.HashScanFull(g_funcs, dump_func, o); }
    if (!g_elems) fputs("\nNo registered extension elements\n", o);
    else { fputs("\nRegistered Extension Elements:\n", o); L.HashScanFull(g_elems, dump_func, o); }
    if (!g_mods) fputs("\nNo registered extension modules\n", o);
    else { fputs("\nRegistered Extension Modules:\n", o); L.HashScanFull(g_mods, dump_mod, o); }
}

/* módulo de teste do libxslt (http://xmlsoft.org/XSLT/) */
static void *teste_init(xsltTransformContextPtr ctxt, const xmlChar *URI) {
    (void)ctxt;
    xsltGenericDebug(xsltGenericDebugContext, "Registered test module : %s\n", URI);
    return (void *)"test data";
}
static void teste_shut(xsltTransformContextPtr ctxt, const xmlChar *URI, void *data) {
    (void)ctxt; (void)data;
    xsltGenericDebug(xsltGenericDebugContext, "Unregistered test module : %s\n", URI);
}
static void *teste_style_init(xsltStylesheetPtr style, const xmlChar *URI) {
    (void)style;
    xsltGenericDebug(xsltGenericDebugContext, "Registered test module : %s\n", URI);
    return (void *)"test data";
}
static void teste_style_shut(xsltStylesheetPtr style, const xmlChar *URI, void *data) {
    (void)style; (void)data;
    xsltGenericDebug(xsltGenericDebugContext, "Unregistered test module : %s\n", URI);
}
static void teste_func(xmlXPathParserContextPtr ctxt, int nargs) {
    (void)nargs;
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (!tc) { xsltTransformError(0, 0, 0, "xsltExtFunctionTest: failed to get the transformation context\n"); return; }
    if (!xsltGetExtData(tc, (const xmlChar *)XSLT_DEFAULT_URL)) {
        xsltTransformError(tc, 0, 0, "xsltExtFunctionTest: failed to get module data\n");
        return;
    }
}
static xsltElemPreCompPtr teste_precomp(xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction f) {
    if (!style) return 0;
    if (!xsltStyleGetExtData(style, (const xmlChar *)XSLT_DEFAULT_URL)) {
        xsltTransformError(0, style, inst, "xsltExtElementPreCompTest: not initialized\n");
        if (style) style->errors++;
    }
    return xsltNewElemPreComp(style, inst, f);
}
static void teste_elem(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node; (void)comp;
    if (!ctxt || !ctxt->insert) return;
    xmlNodePtr c = L.NewDocComment(ctxt->output, (const xmlChar *)"libxslt:test element test worked");
    if (c) L.AddChild(ctxt->insert, c);
    (void)inst;
}
void xsltRegisterTestModule(void) {
    xsltInitGlobals();
    xsltRegisterExtModuleFull((const xmlChar *)XSLT_DEFAULT_URL, teste_init, teste_shut, teste_style_init, teste_style_shut);
    xsltRegisterExtModuleFunction((const xmlChar *)"test", (const xmlChar *)XSLT_DEFAULT_URL, teste_func);
    xsltRegisterExtModuleElement((const xmlChar *)"test", (const xmlChar *)XSLT_DEFAULT_URL, teste_precomp, teste_elem);
}

/* extra.h: node-set() e libxslt:debug */
void xsltFunctionNodeSet(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 1) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "node-set() : expects one result-tree arg\n");
        if (ctxt) ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    if (!ctxt->value || (ctxt->value->type != XPATH_XSLT_TREE && ctxt->value->type != XPATH_NODESET)) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "node-set() invalid arg expecting a result tree\n");
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    if (ctxt->value->type == XPATH_XSLT_TREE) ctxt->value->type = XPATH_NODESET;
}
void xsltDebug(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node; (void)inst; (void)comp;
    if (!ctxt) return;
    xsltGenericError(xsltGenericErrorContext, "Templates:\n");
    for (int i = 0, j = ctxt->templNr - 1; i < 15 && j >= 0; i++, j--) {
        xsltTemplatePtr t = ctxt->templTab[j];
        xsltGenericError(xsltGenericErrorContext, "#%d ", i);
        if (t && t->name) xsltGenericError(xsltGenericErrorContext, "name %s ", t->name);
        if (t && t->match) xsltGenericError(xsltGenericErrorContext, "name %s ", t->match);
        if (t && t->mode) xsltGenericError(xsltGenericErrorContext, "name %s ", t->mode);
        xsltGenericError(xsltGenericErrorContext, "\n");
    }
    xsltGenericError(xsltGenericErrorContext, "Variables:\n");
    for (int i = 0, j = ctxt->varsNr - 1; i < 15 && j >= 0; i++, j--) {
        if (!ctxt->varsTab[j]) continue;
        xsltGenericError(xsltGenericErrorContext, "#%d\n", i);
        for (xsltStackElemPtr v = ctxt->varsTab[j]; v; v = v->next) {
            if (!v->comp) xsltGenericError(xsltGenericErrorContext, "corrupted !!!\n");
            else if (v->comp->type == XSLT_FUNC_PARAM) xsltGenericError(xsltGenericErrorContext, "param ");
            else if (v->comp->type == XSLT_FUNC_VARIABLE) xsltGenericError(xsltGenericErrorContext, "var ");
            if (v->name) xsltGenericError(xsltGenericErrorContext, "%s ", v->name);
            else xsltGenericError(xsltGenericErrorContext, "noname !!!!");
            if (v->value) {
                if (xsltGenericDebugContext == (void *)__stdoutp || xsltGenericDebugContext == (void *)__stderrp) {
                    void (*dump)(FILE *, xmlXPathObjectPtr, int) =
                        XF(void (*)(FILE *, xmlXPathObjectPtr, int), xmlXPathDebugDumpObject);
                    if (dump) dump((FILE *)xsltGenericDebugContext, v->value, 1);
                }
            } else xsltGenericError(xsltGenericErrorContext, "NULL !!!!");
            xsltGenericError(xsltGenericErrorContext, "\n");
        }
    }
}
void xsltRegisterAllExtras(void) {
    xsltRegisterExtModuleFunction((const xmlChar *)"node-set", XSLT_LIBXSLT_NAMESPACE, xsltFunctionNodeSet);
    xsltRegisterExtModuleFunction((const xmlChar *)"node-set", XSLT_SAXON_NAMESPACE, xsltFunctionNodeSet);
    xsltRegisterExtModuleFunction((const xmlChar *)"node-set", XSLT_XT_NAMESPACE, xsltFunctionNodeSet);
    xsltRegisterExtModuleElement((const xmlChar *)"debug", XSLT_LIBXSLT_NAMESPACE, 0, xsltDebug);
    xsltRegisterExtModuleElement((const xmlChar *)"output", XSLT_SAXON_NAMESPACE, xsltDocumentComp, xsltDocumentElem);
    xsltRegisterExtModuleElement((const xmlChar *)"write", XSLT_XALAN_NAMESPACE, xsltDocumentComp, xsltDocumentElem);
    xsltRegisterExtModuleElement((const xmlChar *)"document", XSLT_XT_NAMESPACE, xsltDocumentComp, xsltDocumentElem);
    xsltRegisterExtModuleElement((const xmlChar *)"document", XSLT_NAMESPACE, xsltDocumentComp, xsltDocumentElem);
}
void xsltRegisterExtras(xsltTransformContextPtr ctxt) {
    (void)ctxt;
    xsltRegisterAllExtras();
}

/* ================================================================ init e cleanup */
static int g_iniciado;
void xsltInitGlobals(void) {
    xslt13_lib();
}
void xsltInit(void) {
    if (g_iniciado) return;
    g_iniciado = 1;
    xsltInitGlobals();
    xsltRegisterAllExtras();
}
void xsltUninit(void) { g_iniciado = 0; }
void xsltCleanupGlobals(void) {
    if (g_mods) { L.HashFree(g_mods, libera_entrada); g_mods = 0; }
    if (g_funcs) { L.HashFree(g_funcs, 0); g_funcs = 0; }
    if (g_elems) { L.HashFree(g_elems, libera_entrada); g_elems = 0; }
    if (g_tops) { L.HashFree(g_tops, 0); g_tops = 0; }
    xsltFreeLocales();
    xsltUninit();
}
static int g_xinclude;
void xsltSetXIncludeDefault(int xinclude) { g_xinclude = xinclude != 0; }
int xsltGetXIncludeDefault(void) { return g_xinclude; }

/* carregador de documentos */
static xmlDocPtr carregador_padrao(const xmlChar *URI, xmlDictPtr dict, int options, void *ctxt, xsltLoadType type) {
    (void)dict; (void)ctxt; (void)type;
    if (!URI) return 0;
    const char *cam = (const char *)URI;
    if (!strncmp(cam, "file://localhost/", 17)) cam += 16;
    else if (!strncmp(cam, "file:///", 8)) cam += 7;
    xmlDocPtr d = L.ReadFile(cam, 0, options);
    if (d && cam != (const char *)URI) {
        /* o documento guarda a URI pedida, como o carregador do libxslt */
        xml13_free((void *)d->URL);
        d->URL = xml13_strdup((const char *)URI);
    }
    if (d && g_xinclude && L.XIncludeProcessFlags) L.XIncludeProcessFlags(d, options);
    return d;
}
xsltDocLoaderFunc xsltDocDefaultLoader = carregador_padrao;
void xsltSetLoaderFunc(xsltDocLoaderFunc f) { xsltDocDefaultLoader = f ? f : carregador_padrao; }
int xsltSetCtxtParseOptions(xsltTransformContextPtr ctxt, int options) {
    if (!ctxt) return -1;
    int old = ctxt->parserOptions;
    ctxt->parserOptions = options;
    return old;
}

/* realocação pelo xmlRealloc da libxml2; se falhar, libera o bloco antigo */
void *xml13_realloc_seguro(void *p, size_t n) {
    xslt13_realloc_fn *r = XF(xslt13_realloc_fn *, xmlRealloc);
    void *q = (r && *r) ? (*r)(p, n) : realloc(p, n);
    if (!q && p) xml13_free(p);
    return q;
}
