/*
 * mOS libSystem — libxslt 1.1.35 do macOS (o /usr/lib/libxslt.1.dylib do mOS é o próprio libSystem). Layouts das
 * structs públicas de xsltInternals.h (escritos a partir dos headers do MacOSX.sdk, MIT), as funções da libxml2
 * que o processador usa (tabela carregada uma vez da /usr/lib/libxml2.2.dylib) e as declarações internas
 * comuns aos arquivos xslt_onda13_*.c. É um processador XSLT 1.0 próprio sobre a árvore e o XPath da libxml2.
 */
#ifndef MOS_XSLT_ONDA13_H
#define MOS_XSLT_ONDA13_H
#include "xml_onda13.h"

#define XSLT_NAMESPACE ((const xmlChar *)"http://www.w3.org/1999/XSL/Transform")
#define XSLT_LIBXSLT_NAMESPACE ((const xmlChar *)"http://xmlsoft.org/XSLT/namespace")
#define XSLT_SAXON_NAMESPACE ((const xmlChar *)"http://icl.com/saxon")
#define XSLT_XT_NAMESPACE ((const xmlChar *)"http://www.jclark.com/xt")
#define XSLT_XALAN_NAMESPACE ((const xmlChar *)"org.apache.xalan.xslt.extensions.Redirect")
#define XSLT_PARSE_OPTIONS (2 | 4 | 8 | 16384) /* NOENT | DTDLOAD | DTDATTR | NOCDATA */
#define XSLT_DEFAULT_VERSION "1.0"
#define XSLT_DEFAULT_VENDOR "libxslt"
#define XSLT_DEFAULT_URL "http://xmlsoft.org/XSLT/"

typedef void *xsltLocale;
typedef xmlChar xsltLocaleChar;
struct _xsltCompMatch;
typedef struct _xsltCompMatch xsltCompMatch, *xsltCompMatchPtr;

typedef struct _xsltNumberData {
    const xmlChar *level, *count, *from, *value, *format;
    int has_format, digitsPerGroup, groupingCharacter, groupingCharacterLen;
    xmlDocPtr doc;
    xmlNodePtr node;
    struct _xsltCompMatch *countPat, *fromPat;
} xsltNumberData, *xsltNumberDataPtr;
typedef struct _xsltFormatNumberInfo {
    int integer_hash, integer_digits, frac_digits, frac_hash, group, multiplier;
    char add_decimal, is_multiplier_set, is_negative_pattern;
} xsltFormatNumberInfo, *xsltFormatNumberInfoPtr;
typedef struct _xsltRuntimeExtra {
    void *info;
    xmlFreeFunc deallocate;
    union { void *ptr; int ival; } val;
} xsltRuntimeExtra, *xsltRuntimeExtraPtr;

typedef struct _xsltStylesheet xsltStylesheet, *xsltStylesheetPtr;
typedef struct _xsltTransformContext xsltTransformContext, *xsltTransformContextPtr;
typedef struct _xsltTemplate xsltTemplate, *xsltTemplatePtr;
struct _xsltTemplate {
    struct _xsltTemplate *next;
    struct _xsltStylesheet *style;
    xmlChar *match;
    float priority;
    const xmlChar *name, *nameURI, *mode, *modeURI;
    xmlNodePtr content, elem;
    int inheritedNsNr;
    xmlNsPtr *inheritedNs;
    int nbCalls;
    unsigned long time;
    void *params;
    int templNr, templMax;
    xsltTemplatePtr *templCalledTab;
    int *templCountTab;
    int position;
};
typedef struct _xsltDecimalFormat {
    struct _xsltDecimalFormat *next;
    xmlChar *name, *digit, *patternSeparator, *minusSign, *infinity, *noNumber, *decimalPoint, *grouping, *percent,
        *permille, *zeroDigit;
    const xmlChar *nsUri;
} xsltDecimalFormat, *xsltDecimalFormatPtr;
typedef struct _xsltDocument {
    struct _xsltDocument *next;
    int main;
    xmlDocPtr doc;
    void *keys;
    struct _xsltDocument *includes;
    int preproc, nbKeysComputed;
} xsltDocument, *xsltDocumentPtr;
typedef struct _xsltKeyDef {
    struct _xsltKeyDef *next;
    xmlNodePtr inst;
    xmlChar *name, *nameURI, *match, *use;
    xmlXPathCompExprPtr comp, usecomp;
    xmlNsPtr *nsList;
    int nsNr;
} xsltKeyDef, *xsltKeyDefPtr;
typedef struct _xsltKeyTable {
    struct _xsltKeyTable *next;
    xmlChar *name, *nameURI;
    xmlHashTablePtr keys;
} xsltKeyTable, *xsltKeyTablePtr;

typedef struct _xsltElemPreComp xsltElemPreComp, *xsltElemPreCompPtr;
typedef void (*xsltTransformFunction)(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst,
                                      xsltElemPreCompPtr comp);
typedef void (*xsltSortFunc)(xsltTransformContextPtr ctxt, xmlNodePtr *sorts, int nbsorts);
typedef enum {
    XSLT_FUNC_COPY = 1, XSLT_FUNC_SORT, XSLT_FUNC_TEXT, XSLT_FUNC_ELEMENT, XSLT_FUNC_ATTRIBUTE, XSLT_FUNC_COMMENT,
    XSLT_FUNC_PI, XSLT_FUNC_COPYOF, XSLT_FUNC_VALUEOF, XSLT_FUNC_NUMBER, XSLT_FUNC_APPLYIMPORTS,
    XSLT_FUNC_CALLTEMPLATE, XSLT_FUNC_APPLYTEMPLATES, XSLT_FUNC_CHOOSE, XSLT_FUNC_IF, XSLT_FUNC_FOREACH,
    XSLT_FUNC_DOCUMENT, XSLT_FUNC_WITHPARAM, XSLT_FUNC_PARAM, XSLT_FUNC_VARIABLE, XSLT_FUNC_WHEN,
    XSLT_FUNC_EXTENSION
} xsltStyleType;
typedef void (*xsltElemPreCompDeallocator)(xsltElemPreCompPtr comp);
struct _xsltElemPreComp {
    xsltElemPreCompPtr next;
    xsltStyleType type;
    xsltTransformFunction func;
    xmlNodePtr inst;
    xsltElemPreCompDeallocator free;
};
typedef struct _xsltStylePreComp {
    xsltElemPreCompPtr next;
    xsltStyleType type;
    xsltTransformFunction func;
    xmlNodePtr inst;
    const xmlChar *stype;
    int has_stype, number;
    const xmlChar *order;
    int has_order, descending;
    const xmlChar *lang;
    int has_lang;
    xsltLocale locale;
    const xmlChar *case_order;
    int lower_first;
    const xmlChar *use;
    int has_use, noescape;
    const xmlChar *name;
    int has_name;
    const xmlChar *ns;
    int has_ns;
    const xmlChar *mode, *modeURI, *test;
    xsltTemplatePtr templ;
    const xmlChar *select;
    int ver11;
    const xmlChar *filename;
    int has_filename;
    xsltNumberData numdata;
    xmlXPathCompExprPtr comp;
    xmlNsPtr *nsList;
    int nsNr;
} xsltStylePreComp, *xsltStylePreCompPtr;

typedef struct _xsltRVTList xsltRVTList, *xsltRVTListPtr;
struct _xsltRVTList { xmlDocPtr RVT; xsltRVTListPtr next; };
typedef struct _xsltStackElem xsltStackElem, *xsltStackElemPtr;
struct _xsltStackElem {
    struct _xsltStackElem *next;
    xsltStylePreCompPtr comp;
    int computed;
    const xmlChar *name, *nameURI, *select;
    xmlNodePtr tree;
    xmlXPathObjectPtr value;
    xsltRVTListPtr fragment;
    int level;
    xsltTransformContextPtr context;
    int flags;
};

struct _xsltStylesheet {
    struct _xsltStylesheet *parent, *next, *imports;
    xsltDocumentPtr docList;
    xmlDocPtr doc;
    xmlHashTablePtr stripSpaces;
    int stripAll;
    xmlHashTablePtr cdataSection;
    xsltStackElemPtr variables;
    xsltTemplatePtr templates;
    xmlHashTablePtr templatesHash;
    struct _xsltCompMatch *rootMatch, *keyMatch, *elemMatch, *attrMatch, *parentMatch, *textMatch, *piMatch,
        *commentMatch;
    xmlHashTablePtr nsAliases, attributeSets, nsHash;
    void *nsDefs;
    void *keys;
    xmlChar *method, *methodURI, *version, *encoding;
    int omitXmlDeclaration;
    xsltDecimalFormatPtr decimalFormat;
    int standalone;
    xmlChar *doctypePublic, *doctypeSystem;
    int indent;
    xmlChar *mediaType;
    xsltElemPreCompPtr preComps;
    int warnings, errors;
    xmlChar *exclPrefix;
    xmlChar **exclPrefixTab;
    int exclPrefixNr, exclPrefixMax;
    void *_private;
    xmlHashTablePtr extInfos;
    int extrasNr;
    xsltDocumentPtr includes;
    xmlDictPtr dict;
    void *attVTs;
    const xmlChar *defaultAlias;
    int nopreproc, internalized, literal_result;
    xsltStylesheetPtr principal;
    int forwards_compatible;
    xmlHashTablePtr namedTemplates;
    xmlXPathContextPtr xpathCtxt;
};

typedef struct _xsltTransformCache {
    xsltRVTListPtr rvtList;
    int nbRVT;
    xsltStackElemPtr stackItems;
    int nbStackItems;
} xsltTransformCache, *xsltTransformCachePtr;
typedef enum { XSLT_OUTPUT_XML = 0, XSLT_OUTPUT_HTML, XSLT_OUTPUT_TEXT } xsltOutputType;
typedef enum { XSLT_STATE_OK = 0, XSLT_STATE_ERROR, XSLT_STATE_STOPPED } xsltTransformState;
struct _xsltTransformContext {
    xsltStylesheetPtr style;
    xsltOutputType type;
    xsltTemplatePtr templ;
    int templNr, templMax;
    xsltTemplatePtr *templTab;
    xsltStackElemPtr vars;
    int varsNr, varsMax;
    xsltStackElemPtr *varsTab;
    int varsBase;
    xmlHashTablePtr extFunctions, extElements, extInfos;
    const xmlChar *mode, *modeURI;
    xsltDocumentPtr docList, document;
    xmlNodePtr node;
    xmlNodeSetPtr nodeList;
    xmlDocPtr output;
    xmlNodePtr insert;
    xmlXPathContextPtr xpathCtxt;
    xsltTransformState state;
    xmlHashTablePtr globalVars;
    xmlNodePtr inst;
    int xinclude;
    const char *outputFile;
    int profile;
    long prof;
    int profNr, profMax;
    long *profTab;
    void *_private;
    int extrasNr, extrasMax;
    xsltRuntimeExtraPtr extras;
    xsltDocumentPtr styleList;
    void *sec;
    xmlGenericErrorFunc error;
    void *errctx;
    xsltSortFunc sortfunc;
    xsltRVTListPtr tmpRVTList, persistRVTList;
    int ctxtflags;
    const xmlChar *lasttext;
    int lasttsize, lasttuse, debugStatus;
    unsigned long *traceCode;
    int parserOptions;
    xmlDictPtr dict;
    xmlDocPtr tmpDoc;
    int internalized, nbKeys, hasTemplKeyPatterns;
    xsltTemplatePtr currentTemplateRule;
    xmlNodePtr initialContextNode;
    xmlDocPtr initialContextDoc;
    xsltTransformCachePtr cache;
    void *contextVariable;
    xsltRVTListPtr localRVTList;
    xmlDocPtr localRVTBase;
    int keyInitLevel, depth, maxTemplateDepth, maxTemplateVars;
    unsigned long opLimit, opCount;
    int sourceDocDirty;
    unsigned long currentId;
};

typedef struct _xsltSecurityPrefs xsltSecurityPrefs, *xsltSecurityPrefsPtr;
typedef int (*xsltSecurityCheck)(xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const char *value);
typedef enum { XSLT_SECPREF_READ_FILE = 1, XSLT_SECPREF_WRITE_FILE, XSLT_SECPREF_CREATE_DIRECTORY,
               XSLT_SECPREF_READ_NETWORK, XSLT_SECPREF_WRITE_NETWORK } xsltSecurityOption;
typedef enum { XSLT_LOAD_START = 0, XSLT_LOAD_STYLESHEET = 1, XSLT_LOAD_DOCUMENT = 2 } xsltLoadType;
typedef xmlDocPtr (*xsltDocLoaderFunc)(const xmlChar *URI, xmlDictPtr dict, int options, void *ctxt,
                                       xsltLoadType type);
typedef void *(*xsltStyleExtInitFunction)(xsltStylesheetPtr style, const xmlChar *URI);
typedef void (*xsltStyleExtShutdownFunction)(xsltStylesheetPtr style, const xmlChar *URI, void *data);
typedef void *(*xsltExtInitFunction)(xsltTransformContextPtr ctxt, const xmlChar *URI);
typedef void (*xsltExtShutdownFunction)(xsltTransformContextPtr ctxt, const xmlChar *URI, void *data);
typedef xsltElemPreCompPtr (*xsltPreComputeFunction)(xsltStylesheetPtr style, xmlNodePtr inst,
                                                    xsltTransformFunction function);
typedef void (*xsltTopLevelFunction)(xsltStylesheetPtr style, xmlNodePtr inst);
typedef void (*xsltHandleDebuggerCallback)(xmlNodePtr cur, xmlNodePtr node, xsltTemplatePtr templ,
                                           xsltTransformContextPtr ctxt);
typedef int (*xsltAddCallCallback)(xsltTemplatePtr templ, xmlNodePtr source);
typedef void (*xsltDropCallCallback)(void);

/* ---------------------------------------------------------------- funções da libxml2 (uma busca só) */
typedef struct {
    xmlDocPtr (*NewDoc)(const xmlChar *);
    void (*FreeDoc)(xmlDocPtr);
    xmlNodePtr (*NewDocNode)(xmlDocPtr, xmlNsPtr, const xmlChar *, const xmlChar *);
    xmlNodePtr (*NewDocText)(xmlDocPtr, const xmlChar *);
    xmlNodePtr (*NewDocTextLen)(xmlDocPtr, const xmlChar *, int);
    xmlNodePtr (*NewDocComment)(xmlDocPtr, const xmlChar *);
    xmlNodePtr (*NewDocPI)(xmlDocPtr, const xmlChar *, const xmlChar *);
    xmlNodePtr (*NewCDataBlock)(xmlDocPtr, const xmlChar *, int);
    xmlNodePtr (*AddChild)(xmlNodePtr, xmlNodePtr);
    xmlNodePtr (*AddNextSibling)(xmlNodePtr, xmlNodePtr);
    void (*UnlinkNode)(xmlNodePtr);
    void (*FreeNode)(xmlNodePtr);
    void (*FreeNodeList)(xmlNodePtr);
    xmlNsPtr (*NewNs)(xmlNodePtr, const xmlChar *, const xmlChar *);
    xmlNsPtr (*SearchNs)(xmlDocPtr, xmlNodePtr, const xmlChar *);
    xmlNsPtr (*SearchNsByHref)(xmlDocPtr, xmlNodePtr, const xmlChar *);
    xmlNsPtr *(*GetNsList)(const xmlDoc *, const xmlNode *);
    xmlAttrPtr (*SetNsProp)(xmlNodePtr, xmlNsPtr, const xmlChar *, const xmlChar *);
    xmlAttrPtr (*HasNsProp)(const xmlNode *, const xmlChar *, const xmlChar *);
    xmlChar *(*GetNsProp)(const xmlNode *, const xmlChar *, const xmlChar *);
    xmlChar *(*NodeGetContent)(const xmlNode *);
    xmlNodePtr (*DocCopyNode)(xmlNodePtr, xmlDocPtr, int);
    xmlNodePtr (*DocGetRootElement)(const xmlDoc *);
    xmlDtdPtr (*CreateIntSubset)(xmlDocPtr, const xmlChar *, const xmlChar *, const xmlChar *);
    void (*NodeAddContentLen)(xmlNodePtr, const xmlChar *, int);
    xmlChar *(*NodeGetBase)(const xmlDoc *, const xmlNode *);
    xmlChar *(*BuildURI)(const xmlChar *, const xmlChar *);
    long (*GetLineNo)(const xmlNode *);
    xmlDocPtr (*htmlNewDocNoDtD)(const xmlChar *, const xmlChar *);
    const xmlChar *StringTextNoenc;
    xmlDocPtr (*ReadFile)(const char *, const char *, int);
    xmlEntityPtr (*GetDocEntity)(const xmlDoc *, const xmlChar *);
    xmlXPathContextPtr (*XPNewContext)(xmlDocPtr);
    void (*XPFreeContext)(xmlXPathContextPtr);
    xmlXPathCompExprPtr (*XPCompile)(const xmlChar *);
    xmlXPathObjectPtr (*XPCompiledEval)(xmlXPathCompExprPtr, xmlXPathContextPtr);
    void (*XPFreeCompExpr)(xmlXPathCompExprPtr);
    void (*XPFreeObject)(xmlXPathObjectPtr);
    xmlChar *(*XPCastToString)(xmlXPathObjectPtr);
    double (*XPCastToNumber)(xmlXPathObjectPtr);
    int (*XPCastToBoolean)(xmlXPathObjectPtr);
    xmlChar *(*XPCastNodeToString)(xmlNodePtr);
    double (*XPCastStringToNumber)(const xmlChar *);
    xmlXPathObjectPtr (*XPNewNodeSet)(xmlNodePtr);
    xmlXPathObjectPtr (*XPNewString)(const xmlChar *);
    xmlXPathObjectPtr (*XPNewFloat)(double);
    xmlXPathObjectPtr (*XPNewBoolean)(int);
    xmlXPathObjectPtr (*XPNewValueTree)(xmlNodePtr);
    xmlXPathObjectPtr (*XPWrapString)(xmlChar *);
    xmlXPathObjectPtr (*XPWrapNodeSet)(xmlNodeSetPtr);
    xmlXPathObjectPtr (*XPObjectCopy)(xmlXPathObjectPtr);
    xmlNodeSetPtr (*XPNodeSetCreate)(xmlNodePtr);
    int (*XPNodeSetAdd)(xmlNodeSetPtr, xmlNodePtr);
    xmlNodeSetPtr (*XPNodeSetMerge)(xmlNodeSetPtr, xmlNodeSetPtr);
    void (*XPFreeNodeSet)(xmlNodeSetPtr);
    int (*XPCmpNodes)(xmlNodePtr, xmlNodePtr);
    void (*XPNodeSetSort)(xmlNodeSetPtr);
    void (*XPRegisterVariableLookup)(xmlXPathContextPtr, xmlXPathVariableLookupFunc, void *);
    void (*XPRegisterFuncLookup)(xmlXPathContextPtr, xmlXPathFuncLookupFunc, void *);
    xmlXPathFunction (*XPFunctionLookup)(xmlXPathContextPtr, const xmlChar *);
    xmlXPathObjectPtr (*valuePop)(xmlXPathParserContextPtr);
    int (*valuePush)(xmlXPathParserContextPtr, xmlXPathObjectPtr);
    void (*XPErr)(xmlXPathParserContextPtr, int);
    long (*XPOrderDocElems)(xmlDocPtr);
    int (*XPIsNaN)(double);
    int (*XPIsInf)(double);
    xmlXPathObjectPtr (*XPtrEval)(const xmlChar *, xmlXPathContextPtr);
    xmlXPathContextPtr (*XPtrNewContext)(xmlDocPtr, xmlNodePtr, xmlNodePtr);
    xmlHashTablePtr (*HashCreate)(int);
    void (*HashFree)(xmlHashTablePtr, void (*)(void *, const xmlChar *));
    int (*HashAddEntry2)(xmlHashTablePtr, const xmlChar *, const xmlChar *, void *);
    void *(*HashLookup2)(xmlHashTablePtr, const xmlChar *, const xmlChar *);
    int (*HashUpdateEntry2)(xmlHashTablePtr, const xmlChar *, const xmlChar *, void *, void (*)(void *, const xmlChar *));
    int (*HashRemoveEntry2)(xmlHashTablePtr, const xmlChar *, const xmlChar *, void (*)(void *, const xmlChar *));
    void (*HashScan)(xmlHashTablePtr, void (*)(void *, void *, const xmlChar *), void *);
    void (*HashScanFull)(xmlHashTablePtr, void (*)(void *, void *, const xmlChar *, const xmlChar *, const xmlChar *),
                         void *);
    int (*HashSize)(xmlHashTablePtr);
    xmlOutputBufferPtr (*OBCreateFile)(FILE *, void *);
    xmlOutputBufferPtr (*OBCreateFilename)(const char *, void *, int);
    xmlOutputBufferPtr (*OBCreateFd)(int, void *);
    xmlOutputBufferPtr (*AllocOB)(void *);
    int (*OBWrite)(xmlOutputBufferPtr, int, const char *);
    int (*OBWriteString)(xmlOutputBufferPtr, const char *);
    int (*OBFlush)(xmlOutputBufferPtr);
    int (*OBClose)(xmlOutputBufferPtr);
    const xmlChar *(*OBGetContent)(xmlOutputBufferPtr);
    size_t (*OBGetSize)(xmlOutputBufferPtr);
    void (*NodeDumpOutput)(xmlOutputBufferPtr, xmlDocPtr, xmlNodePtr, int, int, const char *);
    void (*htmlDocContentDumpFormatOutput)(xmlOutputBufferPtr, xmlDocPtr, const char *, int);
    void *(*FindCharEncodingHandler)(const char *);
    xmlDictPtr (*DictCreate)(void);
    void (*DictFree)(xmlDictPtr);
    int (*DictReference)(xmlDictPtr);
    const xmlChar *(*DictLookup)(xmlDictPtr, const xmlChar *, int);
    int (*UTF8Strsize)(const xmlChar *, int);
    int (*GetUTF8Char)(const unsigned char *, int *);
    xmlChar *(*URIEscapeStr)(const xmlChar *, const xmlChar *);
    int (*XIncludeProcessFlags)(xmlDocPtr, int);
    int (*XPRegisterFunc)(xmlXPathContextPtr, const xmlChar *, xmlXPathFunction);
    int (*XPRegisterFuncNS)(xmlXPathContextPtr, const xmlChar *, const xmlChar *, xmlXPathFunction);
    int (*XPRegisterNs)(xmlXPathContextPtr, const xmlChar *, const xmlChar *);
    xmlChar *(*XPPopString)(xmlXPathParserContextPtr);
    double (*XPPopNumber)(xmlXPathParserContextPtr);
    xmlNodeSetPtr (*XPPopNodeSet)(xmlXPathParserContextPtr);
    xmlXPathObjectPtr (*XPNewNodeSetList)(xmlNodeSetPtr);
    xmlChar *(*NodeListGetString)(xmlDocPtr, const xmlNode *, int);
    xmlAttrPtr (*NewDocProp)(xmlDocPtr, const xmlChar *, const xmlChar *);
    void (*FreeProp)(xmlAttrPtr);
    int (*StrEqual)(const xmlChar *, const xmlChar *);
} xslt13_lib_t;
const xslt13_lib_t *xslt13_lib(void);
#define L (*xslt13_lib())

/* ---------------------------------------------------------------- internas (prefixo xslt13_) */
char *strpbrk(const char *s, const char *a);
typedef void *(*xslt13_realloc_fn)(void *, size_t);
void *xml13_realloc_seguro(void *p, size_t n);   /* xmlRealloc; em falha libera p e devolve NULL */
extern void (*xsltGenericError)(void *ctx, const char *msg, ...);
extern void *xsltGenericErrorContext;
extern void (*xsltGenericDebug)(void *ctx, const char *msg, ...);
extern void *xsltGenericDebugContext;
extern int xsltMaxDepth, xsltMaxVars;
void qsort(void *b, size_t n, size_t sz, int (*cmp)(const void *, const void *));
double floor(double x);
double fmod(double x, double y);
double pow(double x, double y);

#define XSLT_PAT_NO_PRIORITY -12345789
#define XSLT13_RVT_LOCAL ((void *)1)
#define XSLT13_RVT_FUNC_RESULT ((void *)2)
#define XSLT13_RVT_GLOBAL ((void *)3)
#define XSLT13_VAR_EM_AVALIACAO 2

/* começo comum do xmlOutputBuffer (igual na 2.9 e na 2.13) */
typedef struct { void *context, *wcb, *ccb, *encoder, *buffer, *conv; int written, error; } xslt13_ob;

/* pattern compilado: uma alternativa do match (a lista ligada é o pattern inteiro) */
struct _xsltCompMatch {
    struct _xsltCompMatch *next;    /* próxima alternativa do mesmo pattern */
    struct _xsltCompMatch *ordem;   /* próxima na lista ordenada de regras do stylesheet */
    xmlChar *pattern;
    xmlXPathCompExprPtr comp;
    float priority;
    int kind;                       /* XSLT13_K_* */
    int simples;                    /* um passo, sem predicado: decide sem XPath */
    int absoluto;                   /* começa com /, id( ou key(: avalia uma vez por documento */
    int passos, desc;               /* passos do caminho relativo; tem // no meio */
    xmlChar *local;                 /* nome local do último passo (NULL = qualquer) */
    const xmlChar *uri;             /* namespace do último passo, quando simples */
    int uri_qualquer;               /* teste sem prefixo e sem nome (* ou node()) */
    xsltTemplatePtr templ;
    const xmlChar *mode, *modeURI;
    xmlNsPtr *nsList;
    int nsNr;
    int position;
    xmlDocPtr cache_doc;            /* cache do conjunto do pattern absoluto */
    xmlNodeSetPtr cache_set;
};
enum { XSLT13_K_QUALQUER, XSLT13_K_RAIZ, XSLT13_K_ELEM, XSLT13_K_ATTR, XSLT13_K_TEXTO, XSLT13_K_COMENT, XSLT13_K_PI,
       XSLT13_K_NO };

/* AVT compilado (attr->psvi) */
typedef struct xslt13_avt {
    struct xslt13_avt *next;        /* lista de liberação do stylesheet */
    int n;
    xmlChar **partes;               /* texto literal ou expressão */
    xmlXPathCompExprPtr *comps;     /* NULL nas partes literais */
    xmlNsPtr *nsList;
    int nsNr;
} xslt13_avt;

/* elemento literal do resultado (inst->psvi): mesmo começo do xsltElemPreComp, type 0 */
typedef struct xslt13_lre {
    xsltElemPreCompPtr next;
    xsltStyleType type;             /* sempre 0 */
    xsltTransformFunction func;
    xmlNodePtr inst;
    xsltElemPreCompDeallocator free;
    xmlNsPtr *ns;                   /* namespaces a declarar no resultado */
    int nns;
    xmlChar *usar_conjuntos;        /* xsl:use-attribute-sets */
} xslt13_lre;

/* dados privados do stylesheet (em style->attVTs) */
typedef struct xslt13_priv {
    xsltCompMatchPtr regras;        /* alternativas de todos os templates, por prioridade */
    int ntempl;
    xslt13_avt *avts;
    xmlHashTablePtr conjuntos;      /* não usado: os conjuntos ficam em style->attributeSets */
} xslt13_priv;

/* conjunto de atributos (payload de style->attributeSets) */
typedef struct xslt13_aset {
    xmlNodePtr *attrs;              /* elementos xsl:attribute */
    int n, cap;
    xmlNodePtr *usos;               /* elementos xsl:attribute-set com use-attribute-sets */
    int nusos, capusos;
    int visitando;
} xslt13_aset;

/* estado de execução estendido (ctxt->cache aponta para cá) */
typedef struct xslt13_exec {
    xsltTransformCache base;
    xmlHashTablePtr ids;            /* generate-id: endereço do nó -> número */
    int nivel;                      /* nível do construtor de sequência */
    xsltStylesheetPtr modulo;       /* stylesheet do template em execução */
    const char *global_msg;         /* nome dado na falha da global em avaliação (como no libxslt) */
} xslt13_exec;

xslt13_priv *xslt13_priv_de(xsltStylesheetPtr style);
int xslt13_eh_xsl(xmlNodePtr n, const char *nome);
xmlChar *xslt13_attr(xmlNodePtr n, const char *nome);
const xmlChar *xslt13_dict(xsltStylesheetPtr style, const xmlChar *s);
xmlNsPtr *xslt13_ns_lista(xmlNodePtr n, int *nr);
xmlChar *xslt13_qname(xsltStylesheetPtr style, xmlNodePtr inst, const xmlChar *qn, const xmlChar **uri);
xmlChar *xslt13_strcat(xmlChar *a, const xmlChar *b);
int xslt13_whitespace(const xmlChar *s);
int xslt13_streq(const xmlChar *a, const xmlChar *b);
xslt13_exec *xslt13_exec_de(xsltTransformContextPtr ctxt);
/* avaliação XPath com nó, namespaces e posição dados; salva e restaura o contexto */
xmlXPathObjectPtr xslt13_avalia(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, xmlNodePtr no,
                                xmlNsPtr *ns, int nsNr);
int xslt13_casa(xsltTransformContextPtr ctxt, xsltCompMatchPtr alt, xmlNodePtr node);
void xslt13_seq(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr list);
xmlNodePtr xslt13_copia(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr insert, int raso, int topo);
int xslt13_eh_ext(xsltStylesheetPtr style, xmlNodePtr inst);
int xslt13_excluido(xsltStylesheetPtr style, xmlNodePtr lre, const xmlChar *href);
xmlNsPtr xslt13_alias(xsltStylesheetPtr style, const xmlChar *href, int *sem_ns);
xslt13_aset *xslt13_conjunto(xsltStylesheetPtr style, const xmlChar *nome, const xmlChar *uri);
void xslt13_saida_props(xsltStylesheetPtr style, xmlNodePtr cur);
/* ---------------------------------------------------------------- API pública (assinaturas do SDK) */
int xslAddCall (xsltTemplatePtr templ, xmlNodePtr source);
extern int xslDebugStatus;
void xslDropCall (void);
void xslHandleDebugger (xmlNodePtr cur, xmlNodePtr node, xsltTemplatePtr templ, xsltTransformContextPtr ctxt);
int xsltAddKey (xsltStylesheetPtr style, const xmlChar *name, const xmlChar *nameURI, const xmlChar *match, const xmlChar *use, xmlNodePtr inst);
int xsltAddStackElemList (xsltTransformContextPtr ctxt, xsltStackElemPtr elems);
int xsltAddTemplate (xsltStylesheetPtr style, xsltTemplatePtr cur, const xmlChar *mode, const xmlChar *modeURI);
int xsltAllocateExtra (xsltStylesheetPtr style);
int xsltAllocateExtraCtxt (xsltTransformContextPtr ctxt);
void xsltApplyAttributeSet (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, const xmlChar *attributes);
void xsltApplyImports (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltApplyOneTemplate (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr list, xsltTemplatePtr templ, xsltStackElemPtr params);
void xsltApplyStripSpaces (xsltTransformContextPtr ctxt, xmlNodePtr node);
xmlDocPtr xsltApplyStylesheet (xsltStylesheetPtr style, xmlDocPtr doc, const char **params);
xmlDocPtr xsltApplyStylesheetUser (xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output, FILE * profile, xsltTransformContextPtr userCtxt);
void xsltApplyTemplates (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlAttrPtr xsltAttrListTemplateProcess (xsltTransformContextPtr ctxt, xmlNodePtr target, xmlAttrPtr cur);
xmlAttrPtr xsltAttrTemplateProcess (xsltTransformContextPtr ctxt, xmlNodePtr target, xmlAttrPtr attr);
xmlChar * xsltAttrTemplateValueProcess (xsltTransformContextPtr ctxt, const xmlChar* attr);
xmlChar * xsltAttrTemplateValueProcessNode(xsltTransformContextPtr ctxt, const xmlChar* str, xmlNodePtr node);
void xsltAttribute (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltCalibrateAdjust (long delta);
void xsltCallTemplate (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
int xsltCheckExtPrefix (xsltStylesheetPtr style, const xmlChar *URI);
int xsltCheckExtURI (xsltStylesheetPtr style, const xmlChar *URI);
int xsltCheckRead (xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const xmlChar *URL);
int xsltCheckWrite (xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const xmlChar *URL);
void xsltChoose (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltCleanupGlobals (void);
void xsltCleanupTemplates (xsltStylesheetPtr style);
void xsltComment (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltCompMatchClearCache (xsltTransformContextPtr ctxt, xsltCompMatchPtr comp);
void xsltCompileAttr (xsltStylesheetPtr style, xmlAttrPtr attr);
xsltCompMatchPtr xsltCompilePattern (const xmlChar *pattern, xmlDocPtr doc, xmlNodePtr node, xsltStylesheetPtr style, xsltTransformContextPtr runtime);
xmlXPathObjectPtr * xsltComputeSortResult (xsltTransformContextPtr ctxt, xmlNodePtr sort);
void xsltCopy (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlNsPtr xsltCopyNamespace (xsltTransformContextPtr ctxt, xmlNodePtr elem, xmlNsPtr ns);
xmlNsPtr xsltCopyNamespaceList (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNsPtr cur);
void xsltCopyOf (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlNodePtr xsltCopyTextString (xsltTransformContextPtr ctxt, xmlNodePtr target, const xmlChar *string, int noescape);
xmlDocPtr xsltCreateRVT (xsltTransformContextPtr ctxt);
void xsltDebug (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltDebugDumpExtensions (FILE * output);
typedef enum { XSLT_TRACE_ALL = -1, XSLT_TRACE_NONE = 0 } xsltDebugTraceCodes;
xsltDebugTraceCodes xsltDebugGetDefaultTrace(void);
void xsltDebugSetDefaultTrace(xsltDebugTraceCodes val);
xsltDecimalFormatPtr xsltDecimalFormatGetByName(xsltStylesheetPtr style, xmlChar *name);
xsltDecimalFormatPtr xsltDecimalFormatGetByQName(xsltStylesheetPtr style, const xmlChar *nsUri, const xmlChar *name);
void xsltDefaultSortFunction (xsltTransformContextPtr ctxt, xmlNodePtr *sorts, int nbsorts);
void xsltDoSortFunction (xsltTransformContextPtr ctxt, xmlNodePtr * sorts, int nbsorts);
extern xsltDocLoaderFunc xsltDocDefaultLoader;
xsltElemPreCompPtr xsltDocumentComp (xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction function);
void xsltDocumentElem (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltDocumentFunction (xmlXPathParserContextPtr ctxt, int nargs);
void xsltDocumentSortFunction (xmlNodeSetPtr list);
void xsltElement (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltElementAvailableFunction (xmlXPathParserContextPtr ctxt, int nargs);
extern const char *xsltEngineVersion;
xmlChar * xsltEvalAVT (xsltTransformContextPtr ctxt, void *avt, xmlNodePtr node);
xmlChar * xsltEvalAttrValueTemplate (xsltTransformContextPtr ctxt, xmlNodePtr node, const xmlChar *name, const xmlChar *ns);
int xsltEvalGlobalVariables (xsltTransformContextPtr ctxt);
int xsltEvalOneUserParam (xsltTransformContextPtr ctxt, const xmlChar * name, const xmlChar * value);
const xmlChar * xsltEvalStaticAttrValueTemplate (xsltStylesheetPtr style, xmlNodePtr node, const xmlChar *name, const xmlChar *ns, int *found);
xmlChar * xsltEvalTemplateString (xsltTransformContextPtr ctxt, xmlNodePtr contextNode, xmlNodePtr inst);
int xsltEvalUserParams (xsltTransformContextPtr ctxt, const char **params);
int xsltEvalXPathPredicate (xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, xmlNsPtr *nsList, int nsNr);
xmlChar * xsltEvalXPathString (xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp);
xmlChar * xsltEvalXPathStringNs (xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, int nsNr, xmlNsPtr *nsList);
xsltTransformFunction xsltExtElementLookup (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI);
extern const xmlChar *xsltExtMarker;
xsltTransformFunction xsltExtModuleElementLookup (const xmlChar *name, const xmlChar *URI);
xsltPreComputeFunction xsltExtModuleElementPreComputeLookup (const xmlChar *name, const xmlChar *URI);
xmlXPathFunction xsltExtModuleFunctionLookup (const xmlChar *name, const xmlChar *URI);
xsltTopLevelFunction xsltExtModuleTopLevelLookup (const xmlChar *name, const xmlChar *URI);
int xsltExtensionInstructionResultFinalize( xsltTransformContextPtr ctxt);
int xsltExtensionInstructionResultRegister( xsltTransformContextPtr ctxt, xmlXPathObjectPtr obj);
xsltDocumentPtr xsltFindDocument (xsltTransformContextPtr ctxt, xmlDocPtr doc);
int xsltFindElemSpaceHandling(xsltTransformContextPtr ctxt, xmlNodePtr node);
xsltTemplatePtr xsltFindTemplate (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *nameURI);
int xsltFlagRVTs( xsltTransformContextPtr ctxt, xmlXPathObjectPtr obj, intptr_t val);
void xsltForEach (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlXPathError xsltFormatNumberConversion(xsltDecimalFormatPtr self, xmlChar *format, double number, xmlChar **result);
void xsltFormatNumberFunction (xmlXPathParserContextPtr ctxt, int nargs);
void xsltFreeAVTList (void *avt);
void xsltFreeAttributeSetsHashes (xsltStylesheetPtr style);
void xsltFreeCompMatchList (xsltCompMatchPtr comp);
void xsltFreeCtxtExts (xsltTransformContextPtr ctxt);
void xsltFreeDocumentKeys (xsltDocumentPtr doc);
void xsltFreeDocuments (xsltTransformContextPtr ctxt);
void xsltFreeExts (xsltStylesheetPtr style);
void xsltFreeGlobalVariables (xsltTransformContextPtr ctxt);
void xsltFreeKeys (xsltStylesheetPtr style);
void xsltFreeLocale (xsltLocale locale);
void xsltFreeLocales (void);
void xsltFreeNamespaceAliasHashes (xsltStylesheetPtr style);
void xsltFreeRVTs (xsltTransformContextPtr ctxt);
void xsltFreeSecurityPrefs (xsltSecurityPrefsPtr sec);
void xsltFreeStackElemList (xsltStackElemPtr elem);
void xsltFreeStyleDocuments (xsltStylesheetPtr style);
void xsltFreeStylePreComps (xsltStylesheetPtr style);
void xsltFreeStylesheet (xsltStylesheetPtr style);
void xsltFreeTemplateHashes (xsltStylesheetPtr style);
void xsltFreeTransformContext(xsltTransformContextPtr ctxt);
void xsltFunctionAvailableFunction (xmlXPathParserContextPtr ctxt, int nargs);
void xsltFunctionNodeSet (xmlXPathParserContextPtr ctxt, int nargs);
void xsltGenerateIdFunction (xmlXPathParserContextPtr ctxt, int nargs);
extern xmlGenericErrorFunc xsltGenericDebug;
extern void *xsltGenericDebugContext;
extern xmlGenericErrorFunc xsltGenericError;
extern void *xsltGenericErrorContext;
const xmlChar * xsltGetCNsProp (xsltStylesheetPtr style, xmlNodePtr node, const xmlChar *name, const xmlChar *nameSpace);
int xsltGetDebuggerStatus (void);
xsltSecurityPrefsPtr xsltGetDefaultSecurityPrefs (void);
void * xsltGetExtData (xsltTransformContextPtr ctxt, const xmlChar *URI);
xmlHashTablePtr xsltGetExtInfo (xsltStylesheetPtr style, const xmlChar *URI);
xmlNodeSetPtr xsltGetKey (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *nameURI, const xmlChar *value);
xmlNsPtr xsltGetNamespace (xsltTransformContextPtr ctxt, xmlNodePtr cur, xmlNsPtr ns, xmlNodePtr out);
xmlChar * xsltGetNsProp (xmlNodePtr node, const xmlChar *name, const xmlChar *nameSpace);
xmlNsPtr xsltGetPlainNamespace (xsltTransformContextPtr ctxt, xmlNodePtr cur, xmlNsPtr ns, xmlNodePtr out);
xmlDocPtr xsltGetProfileInformation (xsltTransformContextPtr ctxt);
const xmlChar * xsltGetQNameURI (xmlNodePtr node, xmlChar **name);
const xmlChar * xsltGetQNameURI2 (xsltStylesheetPtr style, xmlNodePtr node, const xmlChar **name);
xsltSecurityCheck xsltGetSecurityPrefs (xsltSecurityPrefsPtr sec, xsltSecurityOption option);
xmlNsPtr xsltGetSpecialNamespace (xsltTransformContextPtr ctxt, xmlNodePtr cur, const xmlChar *URI, const xmlChar *prefix, xmlNodePtr out);
xsltTemplatePtr xsltGetTemplate (xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStylesheetPtr style);
int xsltGetUTF8Char (const unsigned char *utf, int *len);
int xsltGetXIncludeDefault (void);
void xsltIf (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltInit (void);
int xsltInitAllDocKeys (xsltTransformContextPtr ctxt);
int xsltInitCtxtExts (xsltTransformContextPtr ctxt);
int xsltInitCtxtKey (xsltTransformContextPtr ctxt, xsltDocumentPtr doc, xsltKeyDefPtr keyd);
void xsltInitCtxtKeys (xsltTransformContextPtr ctxt, xsltDocumentPtr doc);
void xsltInitElemPreComp (xsltElemPreCompPtr comp, xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction function, xsltElemPreCompDeallocator freeFunc);
void xsltInitGlobals (void);
int xsltIsBlank (xmlChar *str);
void xsltKeyFunction (xmlXPathParserContextPtr ctxt, int nargs);
extern const int xsltLibxmlVersion;
extern const int xsltLibxsltVersion;
xsltDocumentPtr xsltLoadDocument (xsltTransformContextPtr ctxt, const xmlChar *URI);
xsltDocumentPtr xsltLoadStyleDocument (xsltStylesheetPtr style, const xmlChar *URI);
xsltStylesheetPtr xsltLoadStylesheetPI (xmlDocPtr doc);
void xsltLocalVariablePop (xsltTransformContextPtr ctxt, int limitNr, int level);
int xsltLocalVariablePush (xsltTransformContextPtr ctxt, xsltStackElemPtr variable, int level);
int xsltLocaleStrcmp (xsltLocale locale, const xsltLocaleChar *str1, const xsltLocaleChar *str2);
void xsltMessage (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst);
void xsltNamespaceAlias (xsltStylesheetPtr style, xmlNodePtr node);
int xsltNeedElemSpaceHandling(xsltTransformContextPtr ctxt);
xsltDocumentPtr xsltNewDocument (xsltTransformContextPtr ctxt, xmlDocPtr doc);
xsltElemPreCompPtr xsltNewElemPreComp (xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction function);
xsltLocale xsltNewLocale (const xmlChar *langName);
xsltSecurityPrefsPtr xsltNewSecurityPrefs (void);
xsltDocumentPtr xsltNewStyleDocument (xsltStylesheetPtr style, xmlDocPtr doc);
xsltStylesheetPtr xsltNewStylesheet (void);
xsltTransformContextPtr xsltNewTransformContext (xsltStylesheetPtr style, xmlDocPtr doc);
xsltStylesheetPtr xsltNextImport (xsltStylesheetPtr style);
void xsltNormalizeCompSteps (void *payload, void *data, const xmlChar *name);
void xsltNumber (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
void xsltNumberFormat (xsltTransformContextPtr ctxt, xsltNumberDataPtr data, xmlNodePtr node);
void xsltParseGlobalParam (xsltStylesheetPtr style, xmlNodePtr cur);
void xsltParseGlobalVariable (xsltStylesheetPtr style, xmlNodePtr cur);
void xsltParseStylesheetAttributeSet (xsltStylesheetPtr style, xmlNodePtr cur);
xsltStackElemPtr xsltParseStylesheetCallerParam (xsltTransformContextPtr ctxt, xmlNodePtr cur);
xsltStylesheetPtr xsltParseStylesheetDoc (xmlDocPtr doc);
xsltStylesheetPtr xsltParseStylesheetFile (const xmlChar* filename);
int xsltParseStylesheetImport(xsltStylesheetPtr style, xmlNodePtr cur);
xsltStylesheetPtr xsltParseStylesheetImportedDoc(xmlDocPtr doc, xsltStylesheetPtr style);
int xsltParseStylesheetInclude (xsltStylesheetPtr style, xmlNodePtr cur);
void xsltParseStylesheetOutput(xsltStylesheetPtr style, xmlNodePtr cur);
void xsltParseStylesheetParam (xsltTransformContextPtr ctxt, xmlNodePtr cur);
xsltStylesheetPtr xsltParseStylesheetProcess(xsltStylesheetPtr ret, xmlDocPtr doc);
int xsltParseStylesheetUser(xsltStylesheetPtr style, xmlDocPtr doc);
void xsltParseStylesheetVariable (xsltTransformContextPtr ctxt, xmlNodePtr cur);
void xsltParseTemplateContent(xsltStylesheetPtr style, xmlNodePtr templ);
xsltElemPreCompPtr xsltPreComputeExtModuleElement (xsltStylesheetPtr style, xmlNodePtr inst);
void xsltPrintErrorContext (xsltTransformContextPtr ctxt, xsltStylesheetPtr style, xmlNodePtr node);
void xsltProcessOneNode (xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStackElemPtr params);
void xsltProcessingInstruction(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlDocPtr xsltProfileStylesheet (xsltStylesheetPtr style, xmlDocPtr doc, const char **params, FILE * output);
int xsltQuoteOneUserParam (xsltTransformContextPtr ctxt, const xmlChar * name, const xmlChar * value);
int xsltQuoteUserParams (xsltTransformContextPtr ctxt, const char **params);
void xsltRegisterAllElement (xsltTransformContextPtr ctxt);
void xsltRegisterAllExtras (void);
void xsltRegisterAllFunctions (xmlXPathContextPtr ctxt);
int xsltRegisterExtElement (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI, xsltTransformFunction function);
int xsltRegisterExtFunction (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *URI, xmlXPathFunction function);
int xsltRegisterExtModule (const xmlChar *URI, xsltExtInitFunction initFunc, xsltExtShutdownFunction shutdownFunc);
int xsltRegisterExtModuleElement (const xmlChar *name, const xmlChar *URI, xsltPreComputeFunction precomp, xsltTransformFunction transform);
int xsltRegisterExtModuleFull (const xmlChar * URI, xsltExtInitFunction initFunc, xsltExtShutdownFunction shutdownFunc, xsltStyleExtInitFunction styleInitFunc, xsltStyleExtShutdownFunction styleShutdownFunc);
int xsltRegisterExtModuleFunction (const xmlChar *name, const xmlChar *URI, xmlXPathFunction function);
int xsltRegisterExtModuleTopLevel (const xmlChar *name, const xmlChar *URI, xsltTopLevelFunction function);
int xsltRegisterExtPrefix (xsltStylesheetPtr style, const xmlChar *prefix, const xmlChar *URI);
void xsltRegisterExtras (xsltTransformContextPtr ctxt);
int xsltRegisterLocalRVT (xsltTransformContextPtr ctxt, xmlDocPtr RVT);
int xsltRegisterPersistRVT (xsltTransformContextPtr ctxt, xmlDocPtr RVT);
void xsltRegisterTestModule (void);
int xsltRegisterTmpRVT (xsltTransformContextPtr ctxt, xmlDocPtr RVT);
void xsltReleaseRVT (xsltTransformContextPtr ctxt, xmlDocPtr RVT);
void xsltReleaseRVTList (xsltTransformContextPtr ctxt, xsltRVTListPtr list);
void xsltResolveStylesheetAttributeSet(xsltStylesheetPtr style);
int xsltRunStylesheet (xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output, xmlSAXHandlerPtr SAX, xmlOutputBufferPtr IObuf);
int xsltRunStylesheetUser (xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output, xmlSAXHandlerPtr SAX, xmlOutputBufferPtr IObuf, FILE * profile, xsltTransformContextPtr userCtxt);
void xsltSaveProfiling (xsltTransformContextPtr ctxt, FILE *output);
int xsltSaveResultTo (xmlOutputBufferPtr buf, xmlDocPtr result, xsltStylesheetPtr style);
int xsltSaveResultToFd (int fd, xmlDocPtr result, xsltStylesheetPtr style);
int xsltSaveResultToFile (FILE *file, xmlDocPtr result, xsltStylesheetPtr style);
int xsltSaveResultToFilename (const char *URI, xmlDocPtr result, xsltStylesheetPtr style, int compression);
int xsltSaveResultToString (xmlChar **doc_txt_ptr, int * doc_txt_len, xmlDocPtr result, xsltStylesheetPtr style);
int xsltSecurityAllow (xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const char *value);
int xsltSecurityForbid (xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt, const char *value);
int xsltSetCtxtParseOptions (xsltTransformContextPtr ctxt, int options);
int xsltSetCtxtSecurityPrefs (xsltSecurityPrefsPtr sec, xsltTransformContextPtr ctxt);
void xsltSetCtxtSortFunc (xsltTransformContextPtr ctxt, xsltSortFunc handler);
int xsltSetDebuggerCallbacks (int no, void *block);
void xsltSetDebuggerStatus (int value);
void xsltSetDefaultSecurityPrefs (xsltSecurityPrefsPtr sec);
void xsltSetGenericDebugFunc (void *ctx, xmlGenericErrorFunc handler);
void xsltSetGenericErrorFunc (void *ctx, xmlGenericErrorFunc handler);
void xsltSetLoaderFunc (xsltDocLoaderFunc f);
int xsltSetSecurityPrefs (xsltSecurityPrefsPtr sec, xsltSecurityOption option, xsltSecurityCheck func);
void xsltSetSortFunc (xsltSortFunc handler);
void xsltSetTransformErrorFunc (xsltTransformContextPtr ctxt, void *ctx, xmlGenericErrorFunc handler);
void xsltSetXIncludeDefault (int xinclude);
void xsltShutdownCtxtExts (xsltTransformContextPtr ctxt);
void xsltShutdownExts (xsltStylesheetPtr style);
void xsltSort (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
const xmlChar * xsltSplitQName (xmlDictPtr dict, const xmlChar *name, const xmlChar **prefix);
xsltLocaleChar * xsltStrxfrm (xsltLocale locale, const xmlChar *string);
void * xsltStyleGetExtData (xsltStylesheetPtr style, const xmlChar *URI);
void xsltStylePreCompute (xsltStylesheetPtr style, xmlNodePtr inst);
void xsltSystemPropertyFunction (xmlXPathParserContextPtr ctxt, int nargs);
xmlNodePtr * xsltTemplateProcess (xsltTransformContextPtr ctxt, xmlNodePtr node);
int xsltTestCompMatchList (xsltTransformContextPtr ctxt, xmlNodePtr node, xsltCompMatchPtr comp);
void xsltText (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
long xsltTimestamp (void);
void xsltTransformError (xsltTransformContextPtr ctxt, xsltStylesheetPtr style, xmlNodePtr node, const char *msg, ...);
void xsltUninit (void);
void xsltUnparsedEntityURIFunction (xmlXPathParserContextPtr ctxt, int nargs);
int xsltUnregisterExtModule (const xmlChar * URI);
int xsltUnregisterExtModuleElement (const xmlChar *name, const xmlChar *URI);
int xsltUnregisterExtModuleFunction (const xmlChar *name, const xmlChar *URI);
int xsltUnregisterExtModuleTopLevel (const xmlChar *name, const xmlChar *URI);
void xsltValueOf (xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp);
xmlXPathObjectPtr xsltVariableLookup (xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *ns_uri);
xmlXPathCompExprPtr xsltXPathCompile (xsltStylesheetPtr style, const xmlChar *str);
xmlXPathCompExprPtr xsltXPathCompileFlags (xsltStylesheetPtr style, const xmlChar *str, int flags);
xmlXPathFunction xsltXPathFunctionLookup (void *vctxt, const xmlChar *name, const xmlChar *ns_uri);
xsltTransformContextPtr xsltXPathGetTransformContext (xmlXPathParserContextPtr ctxt);
xmlXPathObjectPtr xsltXPathVariableLookup (void *ctxt, const xmlChar *name, const xmlChar *ns_uri);
#endif
