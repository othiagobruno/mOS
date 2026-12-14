/*
 * mOS libSystem — declarações da libxml2 (layouts das structs públicas e assinaturas, escritos a partir dos headers
 * do MacOSX.sdk, libxml2 2.9.13, MIT) para os arquivos xml_onda13_*.c e xslt_onda13_*.c. A libxml2 de verdade do
 * mOS é a 2.13.8 em /usr/lib/libxml2.2.dylib (Mach-O); estes arquivos cobrem os nomes do SDK que ela não exporta
 * mais (DOCBparser, SAX1, nanohttp/nanoftp, catálogos, debugXML, xpointer antigo) e a libxslt. Os layouts usados
 * aqui são iguais nas duas versões (a 2.13 só acrescentou campos no fim de xmlAttr, xmlEntity e xmlParserCtxt).
 * O que precisa do parser ou do XPath chama a dylib por dlopen/dlsym (xml13_fn).
 */
#ifndef MOS_XML_ONDA13_H
#define MOS_XML_ONDA13_H
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

typedef unsigned char xmlChar;
typedef struct __sFILE FILE;

/* ---- libc (o libSystem exporta todos) */
void *malloc(size_t n);
void *calloc(size_t n, size_t m);
void *realloc(void *p, size_t n);
void free(void *p);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *a, const char *b);
char *strdup(const char *s);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int fprintf(FILE *f, const char *fmt, ...);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
size_t fread(void *p, size_t s, size_t n, FILE *f);
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
int fflush(FILE *f);
char *fgets(char *b, int n, FILE *f);
long strtol(const char *s, char **e, int b);
double strtod(const char *s, char **e);
char *getenv(const char *n);
int atoi(const char *s);
void *dlopen(const char *path, int mode);
void *dlsym(void *h, const char *name);
int dlclose(void *h);
char *dlerror(void);
long time(long *t);
int open(const char *p, int fl, ...);
long read(int fd, void *b, size_t n);
long write(int fd, const void *b, size_t n);
int close(int fd);
int unlink(const char *p);
extern FILE *__stdoutp, *__stderrp, *__stdinp;

/* ---- enums e constantes (tree.h, xpath.h, parser.h, catalog.h) */
typedef enum {
    XML_ELEMENT_NODE = 1, XML_ATTRIBUTE_NODE, XML_TEXT_NODE, XML_CDATA_SECTION_NODE, XML_ENTITY_REF_NODE,
    XML_ENTITY_NODE, XML_PI_NODE, XML_COMMENT_NODE, XML_DOCUMENT_NODE, XML_DOCUMENT_TYPE_NODE,
    XML_DOCUMENT_FRAG_NODE, XML_NOTATION_NODE, XML_HTML_DOCUMENT_NODE, XML_DTD_NODE, XML_ELEMENT_DECL,
    XML_ATTRIBUTE_DECL, XML_ENTITY_DECL, XML_NAMESPACE_DECL, XML_XINCLUDE_START, XML_XINCLUDE_END,
    XML_DOCB_DOCUMENT_NODE
} xmlElementType;
#define XML_LOCAL_NAMESPACE XML_NAMESPACE_DECL
typedef xmlElementType xmlNsType;
typedef enum {
    XPATH_UNDEFINED = 0, XPATH_NODESET = 1, XPATH_BOOLEAN = 2, XPATH_NUMBER = 3, XPATH_STRING = 4,
    XPATH_POINT = 5, XPATH_RANGE = 6, XPATH_LOCATIONSET = 7, XPATH_USERS = 8, XPATH_XSLT_TREE = 9
} xmlXPathObjectType;
typedef int xmlXPathError;
enum { XPATH_EXPRESSION_OK = 0, XPATH_NUMBER_ERROR, XPATH_UNFINISHED_LITERAL_ERROR, XPATH_START_LITERAL_ERROR,
       XPATH_VARIABLE_REF_ERROR, XPATH_UNDEF_VARIABLE_ERROR, XPATH_INVALID_PREDICATE_ERROR, XPATH_EXPR_ERROR,
       XPATH_UNCLOSED_ERROR, XPATH_UNKNOWN_FUNC_ERROR, XPATH_INVALID_OPERAND, XPATH_INVALID_TYPE,
       XPATH_INVALID_ARITY, XPATH_INVALID_CTXT_SIZE, XPATH_INVALID_CTXT_POSITION, XPATH_MEMORY_ERROR,
       XPTR_SYNTAX_ERROR, XPTR_RESOURCE_ERROR, XPTR_SUB_RESOURCE_ERROR, XPATH_UNDEF_PREFIX_ERROR,
       XPATH_ENCODING_ERROR, XPATH_INVALID_CHAR_ERROR, XPATH_INVALID_CTXT, XPATH_STACK_ERROR,
       XPATH_FORBID_VARIABLE_ERROR, XPATH_OP_LIMIT_EXCEEDED, XPATH_RECURSION_LIMIT_EXCEEDED };
#define XML_XML_NAMESPACE ((const xmlChar *)"http://www.w3.org/XML/1998/namespace")
#define XML_ERR_NO_MEMORY 2
#define XML_PARSER_EOF (-1)

/* ---- estruturas públicas */
typedef struct _xmlDoc xmlDoc, *xmlDocPtr;
typedef struct _xmlNode xmlNode, *xmlNodePtr;
typedef struct _xmlAttr xmlAttr, *xmlAttrPtr;
typedef struct _xmlNs xmlNs, *xmlNsPtr;
typedef struct _xmlDtd xmlDtd, *xmlDtdPtr;
typedef struct _xmlEntity xmlEntity, *xmlEntityPtr;
typedef struct _xmlDict xmlDict, *xmlDictPtr;
typedef struct _xmlHashTable xmlHashTable, *xmlHashTablePtr;
typedef struct _xmlParserInput xmlParserInput, *xmlParserInputPtr;
typedef struct _xmlParserCtxt xmlParserCtxt, *xmlParserCtxtPtr;
typedef struct _xmlSAXHandler xmlSAXHandler, *xmlSAXHandlerPtr;
typedef struct _xmlSAXHandlerV1 xmlSAXHandlerV1, *xmlSAXHandlerV1Ptr;
typedef struct _xmlSAXLocator xmlSAXLocator, *xmlSAXLocatorPtr;
typedef struct _xmlEnumeration xmlEnumeration, *xmlEnumerationPtr;
typedef struct _xmlElementContent xmlElementContent, *xmlElementContentPtr;
typedef struct _xmlElement xmlElement, *xmlElementPtr;
typedef struct _xmlAttribute xmlAttribute, *xmlAttributePtr;
typedef struct _xmlNodeSet xmlNodeSet, *xmlNodeSetPtr;
typedef struct _xmlXPathObject xmlXPathObject, *xmlXPathObjectPtr;
typedef struct _xmlXPathContext xmlXPathContext, *xmlXPathContextPtr;
typedef struct _xmlXPathParserContext xmlXPathParserContext, *xmlXPathParserContextPtr;
typedef struct _xmlXPathCompExpr xmlXPathCompExpr, *xmlXPathCompExprPtr;
typedef struct _xmlLocationSet xmlLocationSet, *xmlLocationSetPtr;
typedef struct _xmlOutputBuffer xmlOutputBuffer, *xmlOutputBufferPtr;
typedef struct _xmlBuffer xmlBuffer, *xmlBufferPtr;
typedef int xmlCharEncoding;
typedef void (*xmlGenericErrorFunc)(void *ctx, const char *msg, ...);
typedef void (*xmlFreeFunc)(void *mem);
typedef void *(*xmlMallocFunc)(size_t size);
typedef void (*xmlXPathFunction)(xmlXPathParserContextPtr ctxt, int nargs);
typedef xmlXPathObjectPtr (*xmlXPathVariableLookupFunc)(void *ctxt, const xmlChar *name, const xmlChar *ns_uri);
typedef xmlXPathFunction (*xmlXPathFuncLookupFunc)(void *ctxt, const xmlChar *name, const xmlChar *ns_uri);

struct _xmlNs { struct _xmlNs *next; xmlNsType type; const xmlChar *href; const xmlChar *prefix; void *_private; struct _xmlDoc *context; };
struct _xmlNode {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last, *parent, *next, *prev;
    struct _xmlDoc *doc; xmlNs *ns; xmlChar *content; struct _xmlAttr *properties; xmlNs *nsDef; void *psvi;
    unsigned short line, extra;
};
struct _xmlAttr {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last, *parent;
    struct _xmlAttr *next, *prev; struct _xmlDoc *doc; xmlNs *ns; int atype; void *psvi;
};
struct _xmlDoc {
    void *_private; xmlElementType type; char *name; struct _xmlNode *children, *last, *parent, *next, *prev;
    struct _xmlDoc *doc; int compression; int standalone; struct _xmlDtd *intSubset, *extSubset; struct _xmlNs *oldNs;
    const xmlChar *version, *encoding; void *ids, *refs; const xmlChar *URL; int charset; struct _xmlDict *dict;
    void *psvi; int parseFlags; int properties;
};
struct _xmlDtd {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last; struct _xmlDoc *parent;
    struct _xmlNode *next, *prev; struct _xmlDoc *doc; void *notations, *elements, *attributes, *entities;
    const xmlChar *ExternalID, *SystemID; void *pentities;
};
struct _xmlEntity {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last; struct _xmlDtd *parent;
    struct _xmlNode *next, *prev; struct _xmlDoc *doc; xmlChar *orig, *content; int length; int etype;
    const xmlChar *ExternalID, *SystemID; struct _xmlEntity *nexte; const xmlChar *URI; int owner; int checked;
};
struct _xmlEnumeration { struct _xmlEnumeration *next; const xmlChar *name; };
struct _xmlElementContent {
    int type, ocur; const xmlChar *name; struct _xmlElementContent *c1, *c2, *parent; const xmlChar *prefix;
};
struct _xmlElement {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last; struct _xmlDtd *parent;
    struct _xmlNode *next, *prev; struct _xmlDoc *doc; int etype; xmlElementContentPtr content;
    xmlAttributePtr attributes; const xmlChar *prefix; void *contModel;
};
struct _xmlAttribute {
    void *_private; xmlElementType type; const xmlChar *name; struct _xmlNode *children, *last; struct _xmlDtd *parent;
    struct _xmlNode *next, *prev; struct _xmlDoc *doc; struct _xmlAttribute *nexth; int atype; int def;
    const xmlChar *defaultValue; xmlEnumerationPtr tree; const xmlChar *prefix, *elem;
};
struct _xmlNodeSet { int nodeNr; int nodeMax; xmlNodePtr *nodeTab; };
struct _xmlXPathObject {
    xmlXPathObjectType type; xmlNodeSetPtr nodesetval; int boolval; double floatval; xmlChar *stringval;
    void *user; int index; void *user2; int index2;
};
struct _xmlLocationSet { int locNr; int locMax; xmlXPathObjectPtr *locTab; };
typedef struct _xmlError {
    int domain, code; char *message; int level; char *file; int line; char *str1, *str2, *str3; int int1, int2;
    void *ctxt, *node;
} xmlError;
struct _xmlXPathContext {
    xmlDocPtr doc; xmlNodePtr node; int nb_variables_unused, max_variables_unused; xmlHashTablePtr varHash;
    int nb_types, max_types; void *types; int nb_funcs_unused, max_funcs_unused; xmlHashTablePtr funcHash;
    int nb_axis, max_axis; void *axis; xmlNsPtr *namespaces; int nsNr; void *user; int contextSize;
    int proximityPosition; int xptr; xmlNodePtr here, origin; xmlHashTablePtr nsHash;
    xmlXPathVariableLookupFunc varLookupFunc; void *varLookupData; void *extra; const xmlChar *function, *functionURI;
    xmlXPathFuncLookupFunc funcLookupFunc; void *funcLookupData; xmlNsPtr *tmpNsList; int tmpNsNr; void *userData;
    void *error; xmlError lastError; xmlNodePtr debugNode; xmlDictPtr dict; int flags; void *cache;
    unsigned long opLimit, opCount; int depth;
};
struct _xmlXPathParserContext {
    const xmlChar *cur, *base; int error; xmlXPathContextPtr context; xmlXPathObjectPtr value; int valueNr, valueMax;
    xmlXPathObjectPtr *valueTab; xmlXPathCompExprPtr comp; int xptr; xmlNodePtr ancestor; int valueFrame;
};
struct _xmlSAXLocator {
    const xmlChar *(*getPublicId)(void *); const xmlChar *(*getSystemId)(void *); int (*getLineNumber)(void *);
    int (*getColumnNumber)(void *);
};
struct _xmlParserInput {
    void *buf; const char *filename, *directory; const xmlChar *base, *cur, *end; int length, line, col;
    unsigned long consumed; void *free; const xmlChar *encoding, *version; int standalone, id;
};
typedef struct { void *userData; void *error, *warning; xmlNodePtr node; int nodeNr, nodeMax; xmlNodePtr *nodeTab;
    unsigned int finishDtd; xmlDocPtr doc; int valid; void *vstate; int vstateNr, vstateMax; void *vstateTab;
    void *am, *state; } xml13_ValidCtxt;
struct _xmlParserCtxt {
    xmlSAXHandlerPtr sax; void *userData; xmlDocPtr myDoc; int wellFormed, replaceEntities; const xmlChar *version, *encoding;
    int standalone, html; xmlParserInputPtr input; int inputNr, inputMax; xmlParserInputPtr *inputTab;
    xmlNodePtr node; int nodeNr, nodeMax; xmlNodePtr *nodeTab; int record_info;
    struct { unsigned long maximum, length; void *buffer; } node_seq;
    int errNo, hasExternalSubset, hasPErefs, external, valid, validate; xml13_ValidCtxt vctxt; int instate, token;
    char *directory; const xmlChar *name; int nameNr, nameMax; const xmlChar **nameTab; long nbChars, checkIndex;
    int keepBlanks, disableSAX, inSubset; const xmlChar *intSubName; xmlChar *extSubURI, *extSubSystem;
    int *space; int spaceNr, spaceMax; int *spaceTab; int depth; xmlParserInputPtr entity; int charset;
    int nodelen, nodemem, pedantic; void *_private; int loadsubset, linenumbers; void *catalogs; int recovery, progressive;
    /* o resto não é usado aqui */
};

/* SAX: os 28 primeiros campos são o xmlSAXHandlerV1 */
#define XML13_SAX_CAMPOS \
    void *internalSubset, *isStandalone, *hasInternalSubset, *hasExternalSubset, *resolveEntity, *getEntity, \
         *entityDecl, *notationDecl, *attributeDecl, *elementDecl, *unparsedEntityDecl, *setDocumentLocator, \
         *startDocument, *endDocument, *startElement, *endElement, *reference, *characters, *ignorableWhitespace, \
         *processingInstruction, *comment, *warning, *error, *fatalError, *getParameterEntity, *cdataBlock, \
         *externalSubset; \
    unsigned int initialized;
struct _xmlSAXHandlerV1 { XML13_SAX_CAMPOS };
struct _xmlSAXHandler { XML13_SAX_CAMPOS void *_private, *startElementNs, *endElementNs, *serror; };

/* shell do debugXML */
typedef char *(*xmlShellReadlineFunc)(char *prompt);
typedef struct _xmlShellCtxt {
    char *filename; xmlDocPtr doc; xmlNodePtr node; xmlXPathContextPtr pctxt; int loaded; FILE *output;
    xmlShellReadlineFunc input;
} xmlShellCtxt, *xmlShellCtxtPtr;

/* ---- ponte para a dylib real (xml_onda13_base.c) */
void *xml13_fn(const char *nome);                         /* dlsym na libxml2; 0 se não houver */
#define XF(tipo, nome) ((tipo)xml13_fn(#nome))
void *xml13_malloc(size_t n);                             /* xmlMalloc: o chamador libera com xmlFree */
void xml13_free(void *p);                                 /* xmlFree */
xmlChar *xml13_strdup(const char *s);                     /* cópia com xmlMalloc */
xmlChar *xml13_strndup(const char *s, size_t n);
void xml13_erro(const char *fmt, ...);                    /* xmlGenericError(xmlGenericErrorContext, ...) */
void xml13_obsoleta(int *aviso, const char *nome);        /* "<nome>() deprecated function reached", uma vez */
xmlChar *xml13_conteudo(xmlNodePtr n);                    /* xmlNodeGetContent */
xmlChar *xml13_caminho(xmlNodePtr n);                     /* xmlGetNodePath */
FILE *xml13_saida(FILE *f);                               /* NULL vira stdout */

/* buffer de bytes simples */
typedef struct { char *p; size_t n, cap; } xml13_buf;
void xml13_buf_put(xml13_buf *b, const void *s, size_t n);
void xml13_buf_str(xml13_buf *b, const char *s);
void xml13_buf_ch(xml13_buf *b, char c);
#endif
