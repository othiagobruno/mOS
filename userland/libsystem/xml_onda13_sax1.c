/*
 * mOS libSystem — o que a libxml2 2.9.13 do macOS ainda exporta e a 2.13 do mOS tirou: o SAX1 de SAX.h (os
 * handlers globais attribute, characters, startElement... e os init*DefaultSAXHandler), o DOCBparser e as funções
 * do legacy.c (xmlDecodeEntities, xmlScanName, xmlGetFeature/xmlSetFeature...). O comportamento é o da 2.9:
 * os handlers SAX1 avisam uma vez ("Use of deprecated SAXv1 function") e repassam para o xmlSAX2* da dylib; o
 * DOCBparser avisa e repassa para o parser XML; as funções de parser do legacy.c avisam e devolvem NULL.
 */
#include "xml_onda13.h"

static int g_aviso_sax1;
static void sax1_obsoleta(const char *n) {
    if (g_aviso_sax1) return;
    g_aviso_sax1 = 1;
    xml13_erro("Use of deprecated SAXv1 function %s\n", n);
}
#define SAX2(tipo, nome) XF(tipo, xmlSAX2##nome)

/* ---------------------------------------------------------------- handlers SAX1 (SAX.h) */
const xmlChar *getPublicId(void *ctx) {
    sax1_obsoleta("getPublicId");
    const xmlChar *(*f)(void *) = SAX2(const xmlChar *(*)(void *), GetPublicId);
    return f ? f(ctx) : 0;
}
const xmlChar *getSystemId(void *ctx) {
    sax1_obsoleta("getSystemId");
    const xmlChar *(*f)(void *) = SAX2(const xmlChar *(*)(void *), GetSystemId);
    return f ? f(ctx) : 0;
}
int getLineNumber(void *ctx) {
    sax1_obsoleta("getLineNumber");
    int (*f)(void *) = SAX2(int (*)(void *), GetLineNumber);
    return f ? f(ctx) : 0;
}
int getColumnNumber(void *ctx) {
    sax1_obsoleta("getColumnNumber");
    int (*f)(void *) = SAX2(int (*)(void *), GetColumnNumber);
    return f ? f(ctx) : 0;
}
int isStandalone(void *ctx) {
    sax1_obsoleta("isStandalone");
    int (*f)(void *) = SAX2(int (*)(void *), IsStandalone);
    return f ? f(ctx) : 0;
}
int hasInternalSubset(void *ctx) {
    sax1_obsoleta("hasInternalSubset");
    int (*f)(void *) = SAX2(int (*)(void *), HasInternalSubset);
    return f ? f(ctx) : 0;
}
int hasExternalSubset(void *ctx) {
    sax1_obsoleta("hasExternalSubset");
    int (*f)(void *) = SAX2(int (*)(void *), HasExternalSubset);
    return f ? f(ctx) : 0;
}
void internalSubset(void *ctx, const xmlChar *name, const xmlChar *eid, const xmlChar *sid) {
    sax1_obsoleta("internalSubset");
    void (*f)(void *, const xmlChar *, const xmlChar *, const xmlChar *) =
        SAX2(void (*)(void *, const xmlChar *, const xmlChar *, const xmlChar *), InternalSubset);
    if (f) f(ctx, name, eid, sid);
}
void externalSubset(void *ctx, const xmlChar *name, const xmlChar *eid, const xmlChar *sid) {
    sax1_obsoleta("externalSubset");
    void (*f)(void *, const xmlChar *, const xmlChar *, const xmlChar *) =
        SAX2(void (*)(void *, const xmlChar *, const xmlChar *, const xmlChar *), ExternalSubset);
    if (f) f(ctx, name, eid, sid);
}
xmlParserInputPtr resolveEntity(void *ctx, const xmlChar *pub, const xmlChar *sys) {
    sax1_obsoleta("resolveEntity");
    xmlParserInputPtr (*f)(void *, const xmlChar *, const xmlChar *) =
        SAX2(xmlParserInputPtr (*)(void *, const xmlChar *, const xmlChar *), ResolveEntity);
    return f ? f(ctx, pub, sys) : 0;
}
xmlEntityPtr getEntity(void *ctx, const xmlChar *name) {
    sax1_obsoleta("getEntity");
    xmlEntityPtr (*f)(void *, const xmlChar *) = SAX2(xmlEntityPtr (*)(void *, const xmlChar *), GetEntity);
    return f ? f(ctx, name) : 0;
}
xmlEntityPtr getParameterEntity(void *ctx, const xmlChar *name) {
    sax1_obsoleta("getParameterEntity");
    xmlEntityPtr (*f)(void *, const xmlChar *) = SAX2(xmlEntityPtr (*)(void *, const xmlChar *), GetParameterEntity);
    return f ? f(ctx, name) : 0;
}
void entityDecl(void *ctx, const xmlChar *name, int type, const xmlChar *pub, const xmlChar *sys, xmlChar *content) {
    sax1_obsoleta("entityDecl");
    void (*f)(void *, const xmlChar *, int, const xmlChar *, const xmlChar *, xmlChar *) =
        SAX2(void (*)(void *, const xmlChar *, int, const xmlChar *, const xmlChar *, xmlChar *), EntityDecl);
    if (f) f(ctx, name, type, pub, sys, content);
}
void attributeDecl(void *ctx, const xmlChar *elem, const xmlChar *fullname, int type, int def,
                   const xmlChar *defaultValue, xmlEnumerationPtr tree) {
    sax1_obsoleta("attributeDecl");
    void (*f)(void *, const xmlChar *, const xmlChar *, int, int, const xmlChar *, xmlEnumerationPtr) =
        SAX2(void (*)(void *, const xmlChar *, const xmlChar *, int, int, const xmlChar *, xmlEnumerationPtr), AttributeDecl);
    if (f) f(ctx, elem, fullname, type, def, defaultValue, tree);
}
void elementDecl(void *ctx, const xmlChar *name, int type, xmlElementContentPtr content) {
    sax1_obsoleta("elementDecl");
    void (*f)(void *, const xmlChar *, int, xmlElementContentPtr) =
        SAX2(void (*)(void *, const xmlChar *, int, xmlElementContentPtr), ElementDecl);
    if (f) f(ctx, name, type, content);
}
void notationDecl(void *ctx, const xmlChar *name, const xmlChar *pub, const xmlChar *sys) {
    sax1_obsoleta("notationDecl");
    void (*f)(void *, const xmlChar *, const xmlChar *, const xmlChar *) =
        SAX2(void (*)(void *, const xmlChar *, const xmlChar *, const xmlChar *), NotationDecl);
    if (f) f(ctx, name, pub, sys);
}
void unparsedEntityDecl(void *ctx, const xmlChar *name, const xmlChar *pub, const xmlChar *sys, const xmlChar *nota) {
    sax1_obsoleta("unparsedEntityDecl");
    void (*f)(void *, const xmlChar *, const xmlChar *, const xmlChar *, const xmlChar *) =
        SAX2(void (*)(void *, const xmlChar *, const xmlChar *, const xmlChar *, const xmlChar *), UnparsedEntityDecl);
    if (f) f(ctx, name, pub, sys, nota);
}
/* setDocumentLocator: na 2.9 o SAX2 não usa o localizador; o SAX1 só avisa (o xmlSAX2SetDocumentLocator é vazio) */
void setDocumentLocator(void *ctx, xmlSAXLocatorPtr loc) {
    sax1_obsoleta("setDocumentLocator");
    void (*f)(void *, xmlSAXLocatorPtr) = SAX2(void (*)(void *, xmlSAXLocatorPtr), SetDocumentLocator);
    if (f) f(ctx, loc);
}
void startDocument(void *ctx) {
    sax1_obsoleta("startDocument");
    void (*f)(void *) = SAX2(void (*)(void *), StartDocument);
    if (f) f(ctx);
}
void endDocument(void *ctx) {
    sax1_obsoleta("endDocument");
    void (*f)(void *) = SAX2(void (*)(void *), EndDocument);
    if (f) f(ctx);
}
/* attribute: o SAX1 da 2.9 não trata o atributo à parte (o startElement já recebe todos): só avisa */
void attribute(void *ctx, const xmlChar *fullname, const xmlChar *value) {
    (void)ctx; (void)fullname; (void)value;
    sax1_obsoleta("attribute");
}
void startElement(void *ctx, const xmlChar *fullname, const xmlChar **atts) {
    sax1_obsoleta("startElement");
    void (*f)(void *, const xmlChar *, const xmlChar **) = SAX2(void (*)(void *, const xmlChar *, const xmlChar **), StartElement);
    if (f) f(ctx, fullname, atts);
}
void endElement(void *ctx, const xmlChar *name) {
    sax1_obsoleta("endElement");
    void (*f)(void *, const xmlChar *) = SAX2(void (*)(void *, const xmlChar *), EndElement);
    if (f) f(ctx, name);
}
void reference(void *ctx, const xmlChar *name) {
    sax1_obsoleta("reference");
    void (*f)(void *, const xmlChar *) = SAX2(void (*)(void *, const xmlChar *), Reference);
    if (f) f(ctx, name);
}
void characters(void *ctx, const xmlChar *ch, int len) {
    sax1_obsoleta("characters");
    void (*f)(void *, const xmlChar *, int) = SAX2(void (*)(void *, const xmlChar *, int), Characters);
    if (f) f(ctx, ch, len);
}
/* ignorableWhitespace: na 2.9 o SAX1 descarta o branco ignorável (só avisa), como o xmlSAX2IgnorableWhitespace */
void ignorableWhitespace(void *ctx, const xmlChar *ch, int len) {
    sax1_obsoleta("ignorableWhitespace");
    void (*f)(void *, const xmlChar *, int) = SAX2(void (*)(void *, const xmlChar *, int), IgnorableWhitespace);
    if (f) f(ctx, ch, len);
}
void processingInstruction(void *ctx, const xmlChar *target, const xmlChar *data) {
    sax1_obsoleta("processingInstruction");
    void (*f)(void *, const xmlChar *, const xmlChar *) = SAX2(void (*)(void *, const xmlChar *, const xmlChar *), ProcessingInstruction);
    if (f) f(ctx, target, data);
}
void comment(void *ctx, const xmlChar *value) {
    sax1_obsoleta("comment");
    void (*f)(void *, const xmlChar *) = SAX2(void (*)(void *, const xmlChar *), Comment);
    if (f) f(ctx, value);
}
void cdataBlock(void *ctx, const xmlChar *value, int len) {
    sax1_obsoleta("cdataBlock");
    void (*f)(void *, const xmlChar *, int) = SAX2(void (*)(void *, const xmlChar *, int), CDataBlock);
    if (f) f(ctx, value, len);
}
/* Namespaces do SAX1: a 2.9 já não os trata por aqui (o startElement do SAX2 resolve os xmlns): avisam e nada mais */
void globalNamespace(void *ctx, const xmlChar *href, const xmlChar *prefix) {
    (void)ctx; (void)href; (void)prefix;
    sax1_obsoleta("globalNamespace");
}
void setNamespace(void *ctx, const xmlChar *name) {
    (void)ctx; (void)name;
    sax1_obsoleta("setNamespace");
}
xmlNsPtr getNamespace(void *ctx) {
    (void)ctx;
    sax1_obsoleta("getNamespace");
    return 0;
}
int checkNamespace(void *ctx, xmlChar *ns) {
    (void)ctx; (void)ns;
    sax1_obsoleta("checkNamespace");
    return 0;
}
void namespaceDecl(void *ctx, const xmlChar *href, const xmlChar *prefix) {
    (void)ctx; (void)href; (void)prefix;
    sax1_obsoleta("namespaceDecl");
}

/* ---------------------------------------------------------------- init*DefaultSAXHandler */
static void sax_comuns(xmlSAXHandlerV1 *h) {
    h->getEntity = SAX2(void *, GetEntity);
    h->setDocumentLocator = SAX2(void *, SetDocumentLocator);
    h->startDocument = SAX2(void *, StartDocument);
    h->endDocument = SAX2(void *, EndDocument);
    h->startElement = SAX2(void *, StartElement);
    h->endElement = SAX2(void *, EndElement);
    h->characters = SAX2(void *, Characters);
    h->processingInstruction = SAX2(void *, ProcessingInstruction);
    h->comment = SAX2(void *, Comment);
    h->warning = XF(void *, xmlParserWarning);
    h->error = XF(void *, xmlParserError);
    h->fatalError = XF(void *, xmlParserError);
}
void initxmlDefaultSAXHandler(xmlSAXHandlerV1 *h, int warning) {
    if (!h || h->initialized == 1) return;
    sax_comuns(h);
    h->internalSubset = SAX2(void *, InternalSubset);
    h->externalSubset = SAX2(void *, ExternalSubset);
    h->isStandalone = SAX2(void *, IsStandalone);
    h->hasInternalSubset = SAX2(void *, HasInternalSubset);
    h->hasExternalSubset = SAX2(void *, HasExternalSubset);
    h->resolveEntity = SAX2(void *, ResolveEntity);
    h->getParameterEntity = SAX2(void *, GetParameterEntity);
    h->entityDecl = SAX2(void *, EntityDecl);
    h->attributeDecl = SAX2(void *, AttributeDecl);
    h->elementDecl = SAX2(void *, ElementDecl);
    h->notationDecl = SAX2(void *, NotationDecl);
    h->unparsedEntityDecl = SAX2(void *, UnparsedEntityDecl);
    h->reference = SAX2(void *, Reference);
    h->ignorableWhitespace = SAX2(void *, Characters);
    h->cdataBlock = SAX2(void *, CDataBlock);
    if (!warning) h->warning = 0;
    h->initialized = 1;
}
void inithtmlDefaultSAXHandler(xmlSAXHandlerV1 *h) {
    if (!h || h->initialized == 1) return;
    sax_comuns(h);
    h->internalSubset = SAX2(void *, InternalSubset);
    h->externalSubset = 0; h->isStandalone = 0; h->hasInternalSubset = 0; h->hasExternalSubset = 0;
    h->resolveEntity = 0; h->getParameterEntity = 0; h->entityDecl = 0; h->attributeDecl = 0;
    h->elementDecl = 0; h->notationDecl = 0; h->unparsedEntityDecl = 0; h->reference = 0;
    h->ignorableWhitespace = SAX2(void *, IgnorableWhitespace);
    h->cdataBlock = SAX2(void *, CDataBlock);
    h->initialized = 1;
}
void initdocbDefaultSAXHandler(xmlSAXHandlerV1 *h) {
    if (!h || h->initialized == 1) return;
    sax_comuns(h);
    h->internalSubset = SAX2(void *, InternalSubset);
    h->externalSubset = 0;
    h->isStandalone = SAX2(void *, IsStandalone);
    h->hasInternalSubset = SAX2(void *, HasInternalSubset);
    h->hasExternalSubset = SAX2(void *, HasExternalSubset);
    h->resolveEntity = SAX2(void *, ResolveEntity);
    h->getParameterEntity = 0;
    h->entityDecl = SAX2(void *, EntityDecl);
    h->attributeDecl = 0; h->elementDecl = 0; h->notationDecl = 0; h->unparsedEntityDecl = 0;
    h->reference = SAX2(void *, Reference);
    h->ignorableWhitespace = SAX2(void *, IgnorableWhitespace);
    h->cdataBlock = 0;
    h->initialized = 1;
}
/* xmlSAX2InitDocbDefaultSAXHandler: o handler completo (SAX2) com o subconjunto do DocBook; sem startElementNs */
void xmlSAX2InitDocbDefaultSAXHandler(xmlSAXHandler *h) {
    if (!h || h->initialized) return;
    initdocbDefaultSAXHandler((xmlSAXHandlerV1 *)h);
    h->_private = 0; h->startElementNs = 0; h->endElementNs = 0; h->serror = 0;
    h->initialized = 1;
}

/* o handler global do DOCB (globals.h: __docbDefaultSAXHandler() devolve o endereço dele) */
static xmlSAXHandlerV1 g_docb_sax;
xmlSAXHandlerV1 *__docbDefaultSAXHandler(void) {
    if (!g_docb_sax.initialized) initdocbDefaultSAXHandler(&g_docb_sax);
    return &g_docb_sax;
}
void docbDefaultSAXHandlerInit(void) {
    g_docb_sax.initialized = 0;
    initdocbDefaultSAXHandler(&g_docb_sax);
}

/* ---------------------------------------------------------------- DOCBparser (obsoleto desde a 2.6: vira XML) */
static int av_docb_enc, av_docb_doc, av_docb_free, av_docb_chunk, av_docb_push, av_docb_saxdoc, av_docb_pdoc,
    av_docb_fctx, av_docb_saxfile, av_docb_file;
int docbEncodeEntities(unsigned char *out, int *outlen, const unsigned char *in, int *inlen, int quoteChar) {
    (void)out; (void)outlen; (void)in; (void)inlen; (void)quoteChar;
    xml13_obsoleta(&av_docb_enc, "docbEncodeEntities");
    return -1;
}
int docbParseDocument(xmlParserCtxtPtr ctxt) {
    xml13_obsoleta(&av_docb_doc, "docbParseDocument");
    int (*f)(xmlParserCtxtPtr) = XF(int (*)(xmlParserCtxtPtr), xmlParseDocument);
    return f ? f(ctxt) : -1;
}
void docbFreeParserCtxt(xmlParserCtxtPtr ctxt) {
    xml13_obsoleta(&av_docb_free, "docbFreeParserCtxt");
    void (*f)(xmlParserCtxtPtr) = XF(void (*)(xmlParserCtxtPtr), xmlFreeParserCtxt);
    if (f && ctxt) f(ctxt);
}
int docbParseChunk(xmlParserCtxtPtr ctxt, const char *chunk, int size, int terminate) {
    xml13_obsoleta(&av_docb_chunk, "docbParseChunk");
    int (*f)(xmlParserCtxtPtr, const char *, int, int) = XF(int (*)(xmlParserCtxtPtr, const char *, int, int), xmlParseChunk);
    return f ? f(ctxt, chunk, size, terminate) : -1;
}
xmlParserCtxtPtr docbCreatePushParserCtxt(xmlSAXHandlerPtr sax, void *ud, const char *chunk, int size,
                                          const char *filename, xmlCharEncoding enc) {
    (void)enc;
    xml13_obsoleta(&av_docb_push, "docbCreatePushParserCtxt");
    xmlParserCtxtPtr (*f)(xmlSAXHandlerPtr, void *, const char *, int, const char *) =
        XF(xmlParserCtxtPtr (*)(xmlSAXHandlerPtr, void *, const char *, int, const char *), xmlCreatePushParserCtxt);
    return f ? f(sax, ud, chunk, size, filename) : 0;
}
xmlDocPtr docbSAXParseDoc(xmlChar *cur, const char *encoding, xmlSAXHandlerPtr sax, void *ud) {
    (void)encoding;
    xml13_obsoleta(&av_docb_saxdoc, "docbSAXParseDoc");
    if (!cur) return 0;
    xmlDocPtr (*f)(xmlSAXHandlerPtr, const char *, int, int, void *) =
        XF(xmlDocPtr (*)(xmlSAXHandlerPtr, const char *, int, int, void *), xmlSAXParseMemoryWithData);
    return f ? f(sax, (const char *)cur, (int)strlen((const char *)cur), 0, ud) : 0;
}
xmlDocPtr docbParseDoc(xmlChar *cur, const char *encoding) {
    (void)encoding;
    xml13_obsoleta(&av_docb_pdoc, "docbParseDoc");
    xmlDocPtr (*f)(const xmlChar *) = XF(xmlDocPtr (*)(const xmlChar *), xmlParseDoc);
    return f && cur ? f(cur) : 0;
}
xmlParserCtxtPtr docbCreateFileParserCtxt(const char *filename, const char *encoding) {
    (void)encoding;
    xml13_obsoleta(&av_docb_fctx, "docbCreateFileParserCtxt");
    xmlParserCtxtPtr (*f)(const char *) = XF(xmlParserCtxtPtr (*)(const char *), xmlCreateFileParserCtxt);
    return f && filename ? f(filename) : 0;
}
xmlDocPtr docbSAXParseFile(const char *filename, const char *encoding, xmlSAXHandlerPtr sax, void *ud) {
    (void)encoding;
    xml13_obsoleta(&av_docb_saxfile, "docbSAXParseFile");
    xmlDocPtr (*f)(xmlSAXHandlerPtr, const char *, int, void *) =
        XF(xmlDocPtr (*)(xmlSAXHandlerPtr, const char *, int, void *), xmlSAXParseFileWithData);
    return f && filename ? f(sax, filename, 0, ud) : 0;
}
xmlDocPtr docbParseFile(const char *filename, const char *encoding) {
    (void)encoding;
    xml13_obsoleta(&av_docb_file, "docbParseFile");
    xmlDocPtr (*f)(const char *) = XF(xmlDocPtr (*)(const char *), xmlParseFile);
    return f && filename ? f(filename) : 0;
}

/* ---------------------------------------------------------------- legacy.c: funções de parser retiradas */
static int av_dec, av_ncn, av_nsdef, av_qn, av_qs, av_pns, av_scan, av_ref, av_ent, av_enc, av_gns;
static void (*g_entity_ref)(xmlEntityPtr, xmlNodePtr, xmlNodePtr);

xmlChar *xmlDecodeEntities(xmlParserCtxtPtr ctxt, int len, int what, xmlChar end, xmlChar end2, xmlChar end3) {
    (void)ctxt; (void)len; (void)what; (void)end; (void)end2; (void)end3;
    xml13_obsoleta(&av_dec, "xmlDecodeEntities");
    return 0;
}
xmlChar *xmlNamespaceParseNCName(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_ncn, "xmlNamespaceParseNCName");
    return 0;
}
xmlChar *xmlNamespaceParseQName(xmlParserCtxtPtr ctxt, xmlChar **prefix) {
    (void)ctxt;
    if (prefix) *prefix = 0;
    xml13_obsoleta(&av_qn, "xmlNamespaceParseQName");
    return 0;
}
xmlChar *xmlNamespaceParseNSDef(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_nsdef, "xmlNamespaceParseNSDef");
    return 0;
}
xmlChar *xmlParseQuotedString(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_qs, "xmlParseQuotedString");
    return 0;
}
void xmlParseNamespace(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_pns, "xmlParseNamespace");
}
xmlChar *xmlScanName(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_scan, "xmlScanName");
    return 0;
}
void xmlParserHandleReference(xmlParserCtxtPtr ctxt) {
    (void)ctxt;
    xml13_obsoleta(&av_ref, "xmlParserHandleReference");
}
void xmlHandleEntity(xmlParserCtxtPtr ctxt, xmlEntityPtr entity) {
    (void)ctxt; (void)entity;
    xml13_obsoleta(&av_ent, "xmlHandleEntity");
}
xmlNsPtr xmlNewGlobalNs(xmlDocPtr doc, const xmlChar *href, const xmlChar *prefix) {
    (void)doc; (void)href; (void)prefix;
    xml13_obsoleta(&av_gns, "xmlNewGlobalNs");
    return 0;
}
const xmlChar *xmlEncodeEntities(xmlDocPtr doc, const xmlChar *input) {
    (void)doc; (void)input;
    xml13_obsoleta(&av_enc, "xmlEncodeEntities");
    return 0;
}
/* xmlSetEntityReferenceFunc: guarda a função; na 2.9 só o caminho obsoleto de cópia de entidades a chamava */
void xmlSetEntityReferenceFunc(void (*func)(xmlEntityPtr, xmlNodePtr, xmlNodePtr)) { g_entity_ref = func; }
/* As entidades predefinidas (lt, gt, amp, apos, quot) são estáticas desde a 2.6: init e cleanup são documentadas
 * como sem efeito no legacy.c da 2.9. Aqui conferem que a tabela da dylib responde. */
void xmlInitializePredefinedEntities(void) {
    xmlEntityPtr (*f)(const xmlChar *) = XF(xmlEntityPtr (*)(const xmlChar *), xmlGetPredefinedEntity);
    if (f) (void)f((const xmlChar *)"amp");
}
void xmlCleanupPredefinedEntities(void) {
    xmlEntityPtr (*f)(const xmlChar *) = XF(xmlEntityPtr (*)(const xmlChar *), xmlGetPredefinedEntity);
    if (f) (void)f((const xmlChar *)"lt");
}

/* xmlErrMemory: marca o erro de memória no contexto e para o parser, como o parserInternals.c */
void xmlErrMemory(xmlParserCtxtPtr ctxt, const char *extra) {
    if (ctxt && ctxt->disableSAX == 2 && ctxt->instate == XML_PARSER_EOF) return;
    if (ctxt) {
        ctxt->errNo = XML_ERR_NO_MEMORY;
        ctxt->instate = XML_PARSER_EOF;
        ctxt->disableSAX = 1;
    }
    if (extra) xml13_erro("Memory allocation failed : %s\n", extra);
    else xml13_erro("Memory allocation failed\n");
}

/* ---------------------------------------------------------------- xmlGetFeature / xmlSetFeature */
static const char *const g_feat[] = {
    "validate", "load subset", "keep blanks", "disable SAX", "fetch external entities", "substitute entities",
    "gather line info", "user data", "is html", "is standalone", "stop parser", "document", "is well formed",
    "is valid", "SAX block", "SAX function internalSubset", "SAX function isStandalone",
    "SAX function hasInternalSubset", "SAX function hasExternalSubset", "SAX function resolveEntity",
    "SAX function getEntity", "SAX function entityDecl", "SAX function notationDecl", "SAX function attributeDecl",
    "SAX function elementDecl", "SAX function unparsedEntityDecl", "SAX function setDocumentLocator",
    "SAX function startDocument", "SAX function endDocument", "SAX function startElement",
    "SAX function endElement", "SAX function reference", "SAX function characters",
    "SAX function ignorableWhitespace", "SAX function processingInstruction", "SAX function comment",
    "SAX function warning", "SAX function error", "SAX function fatalError", "SAX function getParameterEntity",
    "SAX function cdataBlock", "SAX function externalSubset",
};
#define NFEAT ((int)(sizeof g_feat / sizeof g_feat[0]))

int xmlGetFeaturesList(int *len, const char **result) {
    if (!len || !result) return NFEAT;
    if (*len < 0 || *len >= 1000) return -1;
    if (*len > NFEAT) *len = NFEAT;
    for (int i = 0; i < *len; i++) result[i] = g_feat[i];
    return NFEAT;
}

/* índice do campo do SAX ("SAX function X" -> ponteiro do campo no xmlSAXHandlerV1) */
static void **campo_sax(xmlSAXHandlerPtr s, const char *nome) {
    static const char *const ordem[] = {
        "internalSubset", "isStandalone", "hasInternalSubset", "hasExternalSubset", "resolveEntity", "getEntity",
        "entityDecl", "notationDecl", "attributeDecl", "elementDecl", "unparsedEntityDecl", "setDocumentLocator",
        "startDocument", "endDocument", "startElement", "endElement", "reference", "characters",
        "ignorableWhitespace", "processingInstruction", "comment", "warning", "error", "fatalError",
        "getParameterEntity", "cdataBlock", "externalSubset",
    };
    if (!s || strncmp(nome, "SAX function ", 13)) return 0;
    for (unsigned i = 0; i < sizeof ordem / sizeof ordem[0]; i++)
        if (!strcmp(nome + 13, ordem[i])) return &((void **)s)[i];
    return 0;
}

int xmlGetFeature(xmlParserCtxtPtr ctxt, const char *name, void *result) {
    if (!ctxt || !name || !result) return -1;
    if (!strcmp(name, "validate")) *(int *)result = ctxt->validate;
    else if (!strcmp(name, "keep blanks")) *(int *)result = ctxt->keepBlanks;
    else if (!strcmp(name, "disable SAX")) *(int *)result = ctxt->disableSAX;
    else if (!strcmp(name, "fetch external entities") || !strcmp(name, "load subset")) *(int *)result = ctxt->loadsubset;
    else if (!strcmp(name, "substitute entities")) *(int *)result = ctxt->replaceEntities;
    else if (!strcmp(name, "gather line info")) *(int *)result = ctxt->record_info;
    else if (!strcmp(name, "user data")) *(void **)result = ctxt->userData;
    else if (!strcmp(name, "is html")) *(int *)result = ctxt->html;
    else if (!strcmp(name, "is standalone")) *(int *)result = ctxt->standalone;
    else if (!strcmp(name, "document")) *(xmlDocPtr *)result = ctxt->myDoc;
    else if (!strcmp(name, "is well formed")) *(int *)result = ctxt->wellFormed;
    else if (!strcmp(name, "is valid")) *(int *)result = ctxt->valid;
    else if (!strcmp(name, "SAX block")) *(xmlSAXHandlerPtr *)result = ctxt->sax;
    else {
        void **c = campo_sax(ctxt->sax, name);
        if (!c) return -1;
        *(void **)result = *c;
    }
    return 0;
}

int xmlSetFeature(xmlParserCtxtPtr ctxt, const char *name, void *value) {
    if (!ctxt || !name || !value) return -1;
    int v = *(int *)value;
    if (!strcmp(name, "validate")) {
        if (!ctxt->validate && v) {
            if (!ctxt->vctxt.warning) ctxt->vctxt.warning = XF(void *, xmlParserValidityWarning);
            if (!ctxt->vctxt.error) ctxt->vctxt.error = XF(void *, xmlParserValidityError);
            ctxt->vctxt.nodeMax = 0;
        }
        ctxt->validate = v;
    } else if (!strcmp(name, "keep blanks")) {
        ctxt->keepBlanks = v;
        if (!v && ctxt->sax) ctxt->sax->ignorableWhitespace = SAX2(void *, IgnorableWhitespace);
    } else if (!strcmp(name, "disable SAX")) ctxt->disableSAX = v;
    else if (!strcmp(name, "fetch external entities") || !strcmp(name, "load subset")) ctxt->loadsubset = v;
    else if (!strcmp(name, "substitute entities")) ctxt->replaceEntities = v;
    else if (!strcmp(name, "gather line info")) ctxt->record_info = v;
    else if (!strcmp(name, "user data")) ctxt->userData = *(void **)value;
    else if (!strcmp(name, "is html")) ctxt->html = v;
    else if (!strcmp(name, "is standalone")) ctxt->standalone = v;
    else if (!strcmp(name, "stop parser")) {
        void (*f)(xmlParserCtxtPtr) = XF(void (*)(xmlParserCtxtPtr), xmlStopParser);
        if (v && f) f(ctxt);
    } else if (!strcmp(name, "document")) ctxt->myDoc = *(xmlDocPtr *)value;
    else if (!strcmp(name, "is well formed")) ctxt->wellFormed = v;
    else if (!strcmp(name, "is valid")) ctxt->valid = v;
    else if (!strcmp(name, "SAX block")) ctxt->sax = *(xmlSAXHandlerPtr *)value;
    else {
        void **c = campo_sax(ctxt->sax, name);
        if (!c) return -1;
        *c = *(void **)value;
    }
    return 0;
}
