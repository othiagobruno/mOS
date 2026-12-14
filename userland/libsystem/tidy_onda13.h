/*
 * mOS libSystem — libtidy (onda 13): HTML Tidy do macOS (/usr/lib/libtidy.A.dylib) em código original do mOS.
 * Tipos, enums e assinaturas transcritos de tidy.h, tidyenum.h, buffio.h e platform.h do MacOSX.sdk (só as
 * declarações; nenhum código do Tidy). O resto do arquivo é o contrato entre os tidy_onda13_*.c (nomes tdy13_*).
 *   tidy_onda13_dados.c   entidades e tabelas de codificação (dados públicos)
 *   tidy_onda13_tab.c     etiquetas, atributos, opções e doctypes do W3C
 *   tidy_onda13_api.c     documento, opções, configuração, buffers, fontes e destinos, relatório, árvore
 *   tidy_onda13_lex.c     decodificação da entrada, léxico e montagem da árvore com os reparos
 *   tidy_onda13_saida.c   limpeza (clean, bare, word-2000...), diagnóstico e impressão (HTML, XHTML, XML)
 */
#ifndef MOS_TIDY_ONDA13_H
#define MOS_TIDY_ONDA13_H
#include <stddef.h>
#include <stdarg.h>
#ifdef MOS_HOST_TEST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#else
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "ctype.h"
#endif

/* ---- platform.h */
typedef unsigned int uint;
typedef unsigned long ulong;
typedef unsigned char byte;
typedef uint tchar;
typedef char tmbchar;
typedef tmbchar *tmbstr;
typedef const tmbchar *ctmbstr;
typedef enum { no, yes } Bool;
#define opaque_type(typenam) struct _##typenam { int _opaque; }; typedef struct _##typenam *typenam
opaque_type(TidyIterator);

/* ---- tidyenum.h (SUPPORT_ASIAN_ENCODINGS, SUPPORT_UTF16_ENCODINGS e TIDY_APPLE_CHANGES ligados, como no macOS) */
typedef enum
{
  TidyMarkup,
  TidyDiagnostics,
  TidyPrettyPrint,
  TidyEncoding,
  TidyMiscellaneous
} TidyConfigCategory;
typedef enum
{
  TidyUnknownOption,
  TidyIndentSpaces,
  TidyWrapLen,
  TidyTabSize,
  TidyCharEncoding,
  TidyInCharEncoding,
  TidyOutCharEncoding,
  TidyNewline,
  TidyDoctypeMode,
  TidyDoctype,
  TidyDuplicateAttrs,
  TidyAltText,
  TidySlideStyle,
  TidyErrFile,
  TidyOutFile,
  TidyWriteBack,
  TidyShowMarkup,
  TidyShowWarnings,
  TidyQuiet,
  TidyIndentContent,
  TidyHideEndTags,
  TidyXmlTags,
  TidyXmlOut,
  TidyXhtmlOut,
  TidyHtmlOut,
  TidyXmlDecl,
  TidyUpperCaseTags,
  TidyUpperCaseAttrs,
  TidyMakeBare,
  TidyMakeClean,
  TidyLogicalEmphasis,
  TidyDropPropAttrs,
  TidyDropFontTags,
  TidyDropEmptyParas,
  TidyFixComments,
  TidyBreakBeforeBR,
  TidyBurstSlides,
  TidyNumEntities,
  TidyQuoteMarks,
  TidyQuoteNbsp,
  TidyQuoteAmpersand,
  TidyWrapAttVals,
  TidyWrapScriptlets,
  TidyWrapSection,
  TidyWrapAsp,
  TidyWrapJste,
  TidyWrapPhp,
  TidyFixBackslash,
  TidyIndentAttributes,
  TidyXmlPIs,
  TidyXmlSpace,
  TidyEncloseBodyText,
  TidyEncloseBlockText,
  TidyKeepFileTimes,
  TidyWord2000,
  TidyMark,
  TidyEmacs,
  TidyEmacsFile,
  TidyLiteralAttribs,
  TidyBodyOnly,
  TidyFixUri,
  TidyLowerLiterals,
  TidyHideComments,
  TidyIndentCdata,
  TidyForceOutput,
  TidyShowErrors,
  TidyAsciiChars,
  TidyJoinClasses,
  TidyJoinStyles,
  TidyEscapeCdata,
  TidyLanguage,
  TidyNCR,
  TidyOutputBOM,
  TidyReplaceColor,
  TidyCSSPrefix,
  TidyInlineTags,
  TidyBlockTags,
  TidyEmptyTags,
  TidyPreTags,
  TidyAccessibilityCheckLevel,
  TidyVertSpace,
  TidyPunctWrap,
  TidyMergeDivs,
  TidyDecorateInferredUL,
  TidyRelativePathBaseUri,
  TidyAbsolutePathBaseUri,
  TidyDropClassesWithPrefix,
  TidyDropIdsWithPrefix,
  TidySanitizeAgainstXSS,
  N_TIDY_OPTIONS
} TidyOptionId;
typedef enum
{
  TidyString,
  TidyInteger,
  TidyBoolean
} TidyOptionType;
typedef enum
{
   TidyNoState,
   TidyYesState,
   TidyAutoState
} TidyTriState;
typedef enum
{
    TidyLF,
    TidyCRLF,
    TidyCR
} TidyLineEnding;
typedef enum
{
    TidyDoctypeOmit,
    TidyDoctypeAuto,
    TidyDoctypeStrict,
    TidyDoctypeLoose,
    TidyDoctypeUser
} TidyDoctypeModes;
typedef enum
{
    TidyKeepFirst,
    TidyKeepLast
} TidyDupAttrModes;
typedef enum
{
  TidyInfo,
  TidyWarning,
  TidyConfig,
  TidyAccess,
  TidyError,
  TidyBadDocument,
  TidyFatal
} TidyReportLevel;
typedef enum
{
  TidyNode_Root,
  TidyNode_DocType,
  TidyNode_Comment,
  TidyNode_ProcIns,
  TidyNode_Text,
  TidyNode_Start,
  TidyNode_End,
  TidyNode_StartEnd,
  TidyNode_CDATA,
  TidyNode_Section,
  TidyNode_Asp,
  TidyNode_Jste,
  TidyNode_Php,
  TidyNode_XmlDecl
} TidyNodeType;
typedef enum
{
  TidyTag_UNKNOWN,
  TidyTag_A,
  TidyTag_ABBR,
  TidyTag_ACRONYM,
  TidyTag_ADDRESS,
  TidyTag_ALIGN,
  TidyTag_APPLET,
  TidyTag_AREA,
  TidyTag_B,
  TidyTag_BASE,
  TidyTag_BASEFONT,
  TidyTag_BDO,
  TidyTag_BGSOUND,
  TidyTag_BIG,
  TidyTag_BLINK,
  TidyTag_BLOCKQUOTE,
  TidyTag_BODY,
  TidyTag_BR,
  TidyTag_BUTTON,
  TidyTag_CAPTION,
  TidyTag_CENTER,
  TidyTag_CITE,
  TidyTag_CODE,
  TidyTag_COL,
  TidyTag_COLGROUP,
  TidyTag_COMMENT,
  TidyTag_DD,
  TidyTag_DEL,
  TidyTag_DFN,
  TidyTag_DIR,
  TidyTag_DIV,
  TidyTag_DL,
  TidyTag_DT,
  TidyTag_EM,
  TidyTag_EMBED,
  TidyTag_FIELDSET,
  TidyTag_FONT,
  TidyTag_FORM,
  TidyTag_FRAME,
  TidyTag_FRAMESET,
  TidyTag_H1,
  TidyTag_H2,
  TidyTag_H3,
  TidyTag_H4,
  TidyTag_H5,
  TidyTag_H6,
  TidyTag_HEAD,
  TidyTag_HR,
  TidyTag_HTML,
  TidyTag_I,
  TidyTag_IFRAME,
  TidyTag_ILAYER,
  TidyTag_IMG,
  TidyTag_INPUT,
  TidyTag_INS,
  TidyTag_ISINDEX,
  TidyTag_KBD,
  TidyTag_KEYGEN,
  TidyTag_LABEL,
  TidyTag_LAYER,
  TidyTag_LEGEND,
  TidyTag_LI,
  TidyTag_LINK,
  TidyTag_LISTING,
  TidyTag_MAP,
  TidyTag_MARQUEE,
  TidyTag_MENU,
  TidyTag_META,
  TidyTag_MULTICOL,
  TidyTag_NOBR,
  TidyTag_NOEMBED,
  TidyTag_NOFRAMES,
  TidyTag_NOLAYER,
  TidyTag_NOSAVE,
  TidyTag_NOSCRIPT,
  TidyTag_OBJECT,
  TidyTag_OL,
  TidyTag_OPTGROUP,
  TidyTag_OPTION,
  TidyTag_P,
  TidyTag_PARAM,
  TidyTag_PLAINTEXT,
  TidyTag_PRE,
  TidyTag_Q,
  TidyTag_RB,
  TidyTag_RBC,
  TidyTag_RP,
  TidyTag_RT,
  TidyTag_RTC,
  TidyTag_RUBY,
  TidyTag_S,
  TidyTag_SAMP,
  TidyTag_SCRIPT,
  TidyTag_SELECT,
  TidyTag_SERVER,
  TidyTag_SERVLET,
  TidyTag_SMALL,
  TidyTag_SPACER,
  TidyTag_SPAN,
  TidyTag_STRIKE,
  TidyTag_STRONG,
  TidyTag_STYLE,
  TidyTag_SUB,
  TidyTag_SUP,
  TidyTag_TABLE,
  TidyTag_TBODY,
  TidyTag_TD,
  TidyTag_TEXTAREA,
  TidyTag_TFOOT,
  TidyTag_TH,
  TidyTag_THEAD,
  TidyTag_TITLE,
  TidyTag_TR,
  TidyTag_TT,
  TidyTag_U,
  TidyTag_UL,
  TidyTag_VAR,
  TidyTag_WBR,
  TidyTag_XMP,
  TidyTag_NEXTID,
  N_TIDY_TAGS
} TidyTagId;
typedef enum
{
  TidyAttr_UNKNOWN,
  TidyAttr_ABBR,
  TidyAttr_ACCEPT,
  TidyAttr_ACCEPT_CHARSET,
  TidyAttr_ACCESSKEY,
  TidyAttr_ACTION,
  TidyAttr_ADD_DATE,
  TidyAttr_ALIGN,
  TidyAttr_ALINK,
  TidyAttr_ALT,
  TidyAttr_ARCHIVE,
  TidyAttr_AXIS,
  TidyAttr_BACKGROUND,
  TidyAttr_BGCOLOR,
  TidyAttr_BGPROPERTIES,
  TidyAttr_BORDER,
  TidyAttr_BORDERCOLOR,
  TidyAttr_BOTTOMMARGIN,
  TidyAttr_CELLPADDING,
  TidyAttr_CELLSPACING,
  TidyAttr_CHAR,
  TidyAttr_CHAROFF,
  TidyAttr_CHARSET,
  TidyAttr_CHECKED,
  TidyAttr_CITE,
  TidyAttr_CLASS,
  TidyAttr_CLASSID,
  TidyAttr_CLEAR,
  TidyAttr_CODE,
  TidyAttr_CODEBASE,
  TidyAttr_CODETYPE,
  TidyAttr_COLOR,
  TidyAttr_COLS,
  TidyAttr_COLSPAN,
  TidyAttr_COMPACT,
  TidyAttr_CONTENT,
  TidyAttr_COORDS,
  TidyAttr_DATA,
  TidyAttr_DATAFLD,
  TidyAttr_DATAFORMATAS,
  TidyAttr_DATAPAGESIZE,
  TidyAttr_DATASRC,
  TidyAttr_DATETIME,
  TidyAttr_DECLARE,
  TidyAttr_DEFER,
  TidyAttr_DIR,
  TidyAttr_DISABLED,
  TidyAttr_ENCODING,
  TidyAttr_ENCTYPE,
  TidyAttr_FACE,
  TidyAttr_FOR,
  TidyAttr_FRAME,
  TidyAttr_FRAMEBORDER,
  TidyAttr_FRAMESPACING,
  TidyAttr_GRIDX,
  TidyAttr_GRIDY,
  TidyAttr_HEADERS,
  TidyAttr_HEIGHT,
  TidyAttr_HREF,
  TidyAttr_HREFLANG,
  TidyAttr_HSPACE,
  TidyAttr_HTTP_EQUIV,
  TidyAttr_ID,
  TidyAttr_ISMAP,
  TidyAttr_LABEL,
  TidyAttr_LANG,
  TidyAttr_LANGUAGE,
  TidyAttr_LAST_MODIFIED,
  TidyAttr_LAST_VISIT,
  TidyAttr_LEFTMARGIN,
  TidyAttr_LINK,
  TidyAttr_LONGDESC,
  TidyAttr_LOWSRC,
  TidyAttr_MARGINHEIGHT,
  TidyAttr_MARGINWIDTH,
  TidyAttr_MAXLENGTH,
  TidyAttr_MEDIA,
  TidyAttr_METHOD,
  TidyAttr_MULTIPLE,
  TidyAttr_NAME,
  TidyAttr_NOHREF,
  TidyAttr_NORESIZE,
  TidyAttr_NOSHADE,
  TidyAttr_NOWRAP,
  TidyAttr_OBJECT,
  TidyAttr_OnAFTERUPDATE,
  TidyAttr_OnBEFOREUNLOAD,
  TidyAttr_OnBEFOREUPDATE,
  TidyAttr_OnBLUR,
  TidyAttr_OnCHANGE,
  TidyAttr_OnCLICK,
  TidyAttr_OnDATAAVAILABLE,
  TidyAttr_OnDATASETCHANGED,
  TidyAttr_OnDATASETCOMPLETE,
  TidyAttr_OnDBLCLICK,
  TidyAttr_OnERRORUPDATE,
  TidyAttr_OnFOCUS,
  TidyAttr_OnKEYDOWN,
  TidyAttr_OnKEYPRESS,
  TidyAttr_OnKEYUP,
  TidyAttr_OnLOAD,
  TidyAttr_OnMOUSEDOWN,
  TidyAttr_OnMOUSEMOVE,
  TidyAttr_OnMOUSEOUT,
  TidyAttr_OnMOUSEOVER,
  TidyAttr_OnMOUSEUP,
  TidyAttr_OnRESET,
  TidyAttr_OnROWENTER,
  TidyAttr_OnROWEXIT,
  TidyAttr_OnSELECT,
  TidyAttr_OnSUBMIT,
  TidyAttr_OnUNLOAD,
  TidyAttr_PROFILE,
  TidyAttr_PROMPT,
  TidyAttr_RBSPAN,
  TidyAttr_READONLY,
  TidyAttr_REL,
  TidyAttr_REV,
  TidyAttr_RIGHTMARGIN,
  TidyAttr_ROWS,
  TidyAttr_ROWSPAN,
  TidyAttr_RULES,
  TidyAttr_SCHEME,
  TidyAttr_SCOPE,
  TidyAttr_SCROLLING,
  TidyAttr_SELECTED,
  TidyAttr_SHAPE,
  TidyAttr_SHOWGRID,
  TidyAttr_SHOWGRIDX,
  TidyAttr_SHOWGRIDY,
  TidyAttr_SIZE,
  TidyAttr_SPAN,
  TidyAttr_SRC,
  TidyAttr_STANDBY,
  TidyAttr_START,
  TidyAttr_STYLE,
  TidyAttr_SUMMARY,
  TidyAttr_TABINDEX,
  TidyAttr_TARGET,
  TidyAttr_TEXT,
  TidyAttr_TITLE,
  TidyAttr_TOPMARGIN,
  TidyAttr_TYPE,
  TidyAttr_USEMAP,
  TidyAttr_VALIGN,
  TidyAttr_VALUE,
  TidyAttr_VALUETYPE,
  TidyAttr_VERSION,
  TidyAttr_VLINK,
  TidyAttr_VSPACE,
  TidyAttr_WIDTH,
  TidyAttr_WRAP,
  TidyAttr_XML_LANG,
  TidyAttr_XML_SPACE,
  TidyAttr_XMLNS,
  TidyAttr_EVENT,
  TidyAttr_METHODS,
  TidyAttr_N,
  TidyAttr_SDAFORM,
  TidyAttr_SDAPREF,
  TidyAttr_SDASUFF,
  TidyAttr_URN,
  N_TIDY_ATTRIBS
} TidyAttrId;

/* ---- tidy.h e buffio.h */
opaque_type(TidyDoc);
opaque_type(TidyOption);
opaque_type(TidyNode);
opaque_type(TidyAttr);
typedef struct _TidyBuffer TidyBuffer;
struct _TidyBuffer { byte *bp; uint size; uint allocated; uint next; };
typedef Bool (*TidyOptCallback)(ctmbstr option, ctmbstr value);
typedef int (*TidyGetByteFunc)(void *sourceData);
typedef void (*TidyUngetByteFunc)(void *sourceData, byte bt);
typedef Bool (*TidyEOFFunc)(void *sourceData);
#define EndOfStream (~0u)
typedef struct _TidyInputSource { void *sourceData; TidyGetByteFunc getByte; TidyUngetByteFunc ungetByte; TidyEOFFunc eof; } TidyInputSource;
typedef void (*TidyPutByteFunc)(void *sinkData, byte bt);
typedef struct _TidyOutputSink { void *sinkData; TidyPutByteFunc putByte; } TidyOutputSink;
typedef Bool (*TidyReportFilter)(TidyDoc tdoc, TidyReportLevel lvl, uint line, uint col, ctmbstr mssg);
typedef void *(*TidyMalloc)(size_t len);
typedef void *(*TidyRealloc)(void *buf, size_t len);
typedef void (*TidyFree)(void *buf);
typedef void (*TidyPanic)(ctmbstr mssg);

/* ================================================================ contrato interno (tdy13_*) */
/* alocação (tidySetMallocCall...) */
void *tdy13_malloc(size_t n);
void *tdy13_realloc(void *p, size_t n);
void tdy13_free(void *p);
char *tdy13_strdup(const char *s);
char *tdy13_strndup(const char *s, size_t n);
void tdy13_panic(const char *m);
int tdy13_casecmp(const char *a, const char *b);
int tdy13_ncasecmp(const char *a, const char *b, size_t n);

/* buffer de bytes crescente */
typedef struct { char *p; size_t n, cap; } tdy13_str;
void tdy13_s_put(tdy13_str *s, const char *p, size_t n);
void tdy13_s_puts(tdy13_str *s, const char *p);
void tdy13_s_putc(tdy13_str *s, int c);
void tdy13_s_utf8(tdy13_str *s, unsigned cp);
void tdy13_s_free(tdy13_str *s);
int tdy13_utf8_dec(const char *p, size_t n, unsigned *cp);    /* bytes consumidos (>= 1) */

/* ---- tabelas (tidy_onda13_tab.c e tidy_onda13_dados.c) */
typedef struct { const char *nome; unsigned cp; } tdy13_entidade;
extern const tdy13_entidade tdy13_entidades[];
extern const int tdy13_n_entidades;
extern const unsigned short tdy13_macroman[128], tdy13_win1252[32], tdy13_latin0[96], tdy13_ibm858[128];
int tdy13_entidade_cp(const char *nome, size_t n, unsigned *cp);      /* 1 achou */
const char *tdy13_entidade_nome(unsigned cp);                          /* NULL sem nome */

/* versões do HTML (máscara) */
#define V_H20  0x0001u
#define V_H32  0x0002u
#define V_H40S 0x0004u
#define V_H40T 0x0008u
#define V_H40F 0x0010u
#define V_H41S 0x0020u
#define V_H41T 0x0040u
#define V_H41F 0x0080u
#define V_X10S 0x0100u
#define V_X10T 0x0200u
#define V_X10F 0x0400u
#define V_X11  0x0800u
#define V_PROP 0x8000u
#define V_STRICT (V_H40S | V_H41S | V_X10S | V_X11)
#define V_LOOSE  (V_H40T | V_H41T | V_X10T)
#define V_FRAMES (V_H40F | V_H41F | V_X10F)
#define V_HTML4  (V_STRICT | V_LOOSE | V_FRAMES)
#define V_TODAS  (V_H20 | V_H32 | V_HTML4)

/* modelo de conteúdo das etiquetas */
#define M_VAZIA   0x00000001u   /* sem conteúdo nem fechamento (br, img...) */
#define M_HTML    0x00000002u
#define M_CABECA  0x00000004u   /* pode ficar no head */
#define M_BLOCO   0x00000008u
#define M_INLINE  0x00000010u
#define M_LISTA   0x00000020u   /* ul, ol, dir, menu */
#define M_DEFL    0x00000040u   /* dl */
#define M_TABELA  0x00000080u
#define M_GRUPO   0x00000100u   /* thead, tbody, tfoot */
#define M_LINHA   0x00000200u   /* tr */
#define M_CELULA  0x00000400u   /* td, th */
#define M_FIMOPC  0x00000800u   /* o fechamento é opcional */
#define M_PRE     0x00001000u   /* espaço em branco preservado */
#define M_CRU     0x00002000u   /* conteúdo CDATA até </nome> (script, style, xmp...) */
#define M_RCDATA  0x00004000u   /* texto com entidades até </nome> (title, textarea) */
#define M_TITULO  0x00008000u   /* h1..h6 */
#define M_QUADROS 0x00010000u   /* frameset, frame, noframes */
#define M_OBJETO  0x00020000u   /* object, applet */
#define M_CAMPO   0x00040000u   /* select, optgroup, option */
#define M_MISTO   0x00080000u   /* bloco ou inline conforme o lugar (ins, del, script, noscript, button...) */
#define M_ITEM    0x00100000u   /* li */
#define M_DEFITEM 0x00200000u   /* dt, dd */
#define M_OBSOLETA 0x00400000u  /* listing, xmp, plaintext, dir, menu */
#define M_NOVA    0x00800000u   /* declarada pelo usuário (new-*-tags) */
#define M_SEMIND  0x01000000u   /* não indenta o conteúdo */

typedef struct {
    const char *nome;
    int id;                 /* TidyTagId */
    unsigned modelo;        /* M_* */
    unsigned versoes;       /* V_* */
} tdy13_etiqueta;
typedef struct {
    const char *nome;
    int id;                 /* TidyAttrId */
    unsigned versoes;
    int evento;             /* on* */
    int url;                /* o valor é um URI (fix-uri) */
} tdy13_atributo;
const tdy13_etiqueta *tdy13_etiqueta_id(int id);
const tdy13_etiqueta *tdy13_etiqueta_nome(const char *nome, size_t n);
const tdy13_atributo *tdy13_atributo_id(int id);
const tdy13_atributo *tdy13_atributo_nome(const char *nome, size_t n);

typedef struct {
    int id;                 /* TidyOptionId */
    const char *nome;
    int tipo;               /* TidyOptionType */
    int categoria;          /* TidyConfigCategory */
    int somente_leitura;
    ulong padrao;           /* inteiro, booleano ou escolha */
    const char *const *escolhas;   /* lista de escolhas (NULL-terminada) ou NULL */
    const char *doc;
    const int *ligadas;     /* opções relacionadas, terminadas em -1 */
} tdy13_opcao;
extern const tdy13_opcao tdy13_opcoes[N_TIDY_OPTIONS];

/* codificações (tidyOptGetEncName / char-encoding) */
enum { E_RAW, E_ASCII, E_LATIN0, E_LATIN1, E_UTF8, E_ISO2022, E_MAC, E_WIN1252, E_IBM858, E_UTF16LE, E_UTF16BE,
       E_UTF16, E_BIG5, E_SHIFTJIS, E_N };
extern const char *const tdy13_nomes_enc[];
int tdy13_enc_por_nome(const char *nome);   /* -1 desconhecida */

typedef struct { unsigned vers; const char *nome, *fpi, *si; } tdy13_doctype;
extern const tdy13_doctype tdy13_doctypes[];
const tdy13_doctype *tdy13_doctype_vers(unsigned v);
const tdy13_doctype *tdy13_doctype_fpi(const char *fpi);

/* ---- árvore */
typedef struct tdy13_attr {
    struct tdy13_attr *prox;
    const tdy13_atributo *def;      /* NULL: desconhecido */
    char *nome;
    char *valor;                    /* NULL: atributo sem valor */
    int aspa;                       /* ' ou " da entrada, 0 sem aspas */
} tdy13_attr;
typedef struct tdy13_no {
    struct tdy13_no *pai, *filho, *ultimo, *prox, *ant;
    int tipo;                       /* TidyNodeType */
    const tdy13_etiqueta *def;      /* NULL em texto, comentário... e etiqueta desconhecida */
    char *nome;
    tdy13_attr *attrs;
    char *texto;                    /* texto (UTF-8), comentário, doctype, PI, CDATA, seções */
    size_t ntexto;
    uint linha, coluna;
    int implicito;                  /* inserido pelo Tidy */
    int barra;                      /* escrito com "/>" na entrada */
} tdy13_no;

/* ---- documento */
typedef union { ulong n; char *s; } tdy13_valor;
typedef struct tdy13_decl { char *nome; int opt; struct tdy13_decl *prox; } tdy13_decl;
typedef struct tdy13_doc {
    tdy13_valor val[N_TIDY_OPTIONS], snap[N_TIDY_OPTIONS];
    int tem_snap;
    void *app;
    TidyOptCallback optcb;
    TidyReportFilter filtro;
    TidyOutputSink err;             /* destino das mensagens */
    TidyBuffer *errbuf;
    FILE *errfile;
    tdy13_no *raiz;
    uint erros, avisos, avisos_acesso, erros_config, infos, mostrados_erros;
    int status_es;                  /* < 0: -errno da última E/S */
    unsigned versoes;               /* versões compatíveis com o conteúdo */
    unsigned doctype_dado;          /* versão do doctype da entrada (0 sem) */
    char *fpi_dado;
    int xhtml_entrada, xml_entrada, tem_doctype, bom_entrada;
    uint ocultos;                   /* avisos e erros contados mas não mostrados */
    int faltou_alt;                 /* houve img sem alt (para o tidyErrorSummary) */
    tdy13_decl *decl;               /* etiquetas declaradas (new-*-tags) */
    tdy13_etiqueta *decl_defs;      /* defs alocadas para elas */
    int ndecl_defs;
    int limpo, diagnosticado;
} tdy13_doc;

#define DOC(t) ((tdy13_doc *)(t))
#define cfg(d, id) ((d)->val[(id)].n)
#define cfgs(d, id) ((d)->val[(id)].s)

/* relatório */
void tdy13_relata(tdy13_doc *d, TidyReportLevel nivel, uint linha, uint coluna, const char *fmt, ...);
void tdy13_msg(tdy13_doc *d, const char *fmt, ...);         /* texto livre no destino das mensagens */
void tdy13_put_err(tdy13_doc *d, const char *p, size_t n);

/* árvore */
tdy13_no *tdy13_no_novo(int tipo);
void tdy13_no_libera(tdy13_no *n);
void tdy13_no_anexa(tdy13_no *pai, tdy13_no *n);
void tdy13_no_insere_antes(tdy13_no *ref, tdy13_no *n);
void tdy13_no_remove(tdy13_no *n);
tdy13_no *tdy13_no_elem(tdy13_doc *d, const char *nome);
tdy13_attr *tdy13_attr_acha(tdy13_no *n, const char *nome);
tdy13_attr *tdy13_attr_poe(tdy13_no *n, const char *nome, const char *valor);
void tdy13_attr_tira(tdy13_no *n, tdy13_attr *a);
tdy13_no *tdy13_acha_filho(tdy13_no *n, int tag);
int tdy13_e(const tdy13_no *n, int tag);

/* etapas */
int tdy13_le(tdy13_doc *d, TidyInputSource *src);        /* status ou -errno */
int tdy13_limpa(tdy13_doc *d);
int tdy13_diagnostica(tdy13_doc *d);
int tdy13_grava(tdy13_doc *d, TidyOutputSink *sink);
int tdy13_status(tdy13_doc *d);
const tdy13_etiqueta *tdy13_def_de(tdy13_doc *d, const char *nome, size_t n);
unsigned tdy13_versao_saida(tdy13_doc *d);
const char *tdy13_marca(void);
const char *tdy13_padrao_str(int id);                    /* padrão das opções string (NULL em todas) */
void tdy13_texto_escapado(tdy13_doc *d, tdy13_no *n, TidyBuffer *buf);

/* ---- API pública (declarada aqui para os tidy_onda13_*.c verem as assinaturas) */
TidyDoc tidyCreate(void);
void tidyRelease(TidyDoc tdoc);
ctmbstr tidyReleaseDate(void);
int tidyStatus(TidyDoc tdoc);
Bool tidyOptSetValue(TidyDoc tdoc, TidyOptionId optId, ctmbstr val);
Bool tidyOptParseValue(TidyDoc tdoc, ctmbstr optnam, ctmbstr val);
void tidyBufInit(TidyBuffer *buf);
void tidyBufAppend(TidyBuffer *buf, void *vp, uint size);
void tidyBufPutByte(TidyBuffer *buf, byte bv);
void tidyBufFree(TidyBuffer *buf);
void tidyInitInputBuffer(TidyInputSource *inp, TidyBuffer *buf);
void tidyInitOutputBuffer(TidyOutputSink *outp, TidyBuffer *buf);
Bool tidyInitSource(TidyInputSource *source, void *srcData, TidyGetByteFunc gbFunc, TidyUngetByteFunc ugbFunc, TidyEOFFunc endFunc);
Bool tidyInitSink(TidyOutputSink *sink, void *snkData, TidyPutByteFunc pbFunc);
#endif
