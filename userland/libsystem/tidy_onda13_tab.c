/*
 * mOS libSystem — libtidy (onda 13): etiquetas e atributos do HTML (modelo de conteúdo e versões do W3C onde
 * aparecem), as 89 opções do Tidy do macOS (nome, tipo, categoria, padrão e escolhas lidos do libtidy.A.dylib do Mac
 * com ctypes; a descrição de cada uma é do mOS), as codificações e os doctypes públicos do W3C.
 */
#include "tidy_onda13.h"

/* ================================================================ etiquetas */
#define TODAS V_TODAS
#define H4 V_HTML4
#define H3_4 (V_H32 | V_HTML4)
#define SOLTA (V_H32 | V_LOOSE | V_FRAMES)
#define VELHA (V_H20 | V_H32 | V_LOOSE | V_FRAMES)
#define PROP V_PROP

static const tdy13_etiqueta g_etiquetas[] = {
    {"a", TidyTag_A, M_INLINE, TODAS},
    {"abbr", TidyTag_ABBR, M_INLINE, H4},
    {"acronym", TidyTag_ACRONYM, M_INLINE, H4},
    {"address", TidyTag_ADDRESS, M_BLOCO, TODAS},
    {"align", TidyTag_ALIGN, M_BLOCO, PROP},
    {"applet", TidyTag_APPLET, M_OBJETO | M_MISTO | M_INLINE, SOLTA},
    {"area", TidyTag_AREA, M_VAZIA, H3_4},
    {"b", TidyTag_B, M_INLINE, TODAS},
    {"base", TidyTag_BASE, M_VAZIA | M_CABECA, TODAS},
    {"basefont", TidyTag_BASEFONT, M_VAZIA | M_INLINE, SOLTA},
    {"bdo", TidyTag_BDO, M_INLINE, H4},
    {"bgsound", TidyTag_BGSOUND, M_VAZIA | M_CABECA, PROP},
    {"big", TidyTag_BIG, M_INLINE, H3_4},
    {"blink", TidyTag_BLINK, M_INLINE, PROP},
    {"blockquote", TidyTag_BLOCKQUOTE, M_BLOCO, TODAS},
    {"body", TidyTag_BODY, M_HTML | M_FIMOPC, TODAS},
    {"br", TidyTag_BR, M_VAZIA | M_INLINE, TODAS},
    {"button", TidyTag_BUTTON, M_INLINE | M_MISTO, H4},
    {"caption", TidyTag_CAPTION, M_TABELA, H3_4},
    {"center", TidyTag_CENTER, M_BLOCO, SOLTA},
    {"cite", TidyTag_CITE, M_INLINE, TODAS},
    {"code", TidyTag_CODE, M_INLINE, TODAS},
    {"col", TidyTag_COL, M_VAZIA | M_TABELA, H4},
    {"colgroup", TidyTag_COLGROUP, M_TABELA | M_FIMOPC, H4},
    {"comment", TidyTag_COMMENT, M_INLINE, PROP},
    {"dd", TidyTag_DD, M_DEFITEM | M_FIMOPC, TODAS},
    {"del", TidyTag_DEL, M_INLINE | M_MISTO, H4},
    {"dfn", TidyTag_DFN, M_INLINE, TODAS},
    {"dir", TidyTag_DIR, M_LISTA | M_BLOCO | M_OBSOLETA, VELHA},
    {"div", TidyTag_DIV, M_BLOCO, H3_4},
    {"dl", TidyTag_DL, M_DEFL | M_BLOCO, TODAS},
    {"dt", TidyTag_DT, M_DEFITEM | M_FIMOPC, TODAS},
    {"em", TidyTag_EM, M_INLINE, TODAS},
    {"embed", TidyTag_EMBED, M_VAZIA | M_INLINE, PROP},
    {"fieldset", TidyTag_FIELDSET, M_BLOCO, H4},
    {"font", TidyTag_FONT, M_INLINE, SOLTA},
    {"form", TidyTag_FORM, M_BLOCO, TODAS},
    {"frame", TidyTag_FRAME, M_VAZIA | M_QUADROS, V_FRAMES},
    {"frameset", TidyTag_FRAMESET, M_HTML | M_QUADROS, V_FRAMES},
    {"h1", TidyTag_H1, M_BLOCO | M_TITULO, TODAS},
    {"h2", TidyTag_H2, M_BLOCO | M_TITULO, TODAS},
    {"h3", TidyTag_H3, M_BLOCO | M_TITULO, TODAS},
    {"h4", TidyTag_H4, M_BLOCO | M_TITULO, TODAS},
    {"h5", TidyTag_H5, M_BLOCO | M_TITULO, TODAS},
    {"h6", TidyTag_H6, M_BLOCO | M_TITULO, TODAS},
    {"head", TidyTag_HEAD, M_HTML | M_FIMOPC, TODAS},
    {"hr", TidyTag_HR, M_VAZIA | M_BLOCO, TODAS},
    {"html", TidyTag_HTML, M_HTML | M_FIMOPC, TODAS},
    {"i", TidyTag_I, M_INLINE, TODAS},
    {"iframe", TidyTag_IFRAME, M_INLINE | M_MISTO, V_LOOSE | V_FRAMES},
    {"ilayer", TidyTag_ILAYER, M_INLINE, PROP},
    {"img", TidyTag_IMG, M_VAZIA | M_INLINE, TODAS},
    {"input", TidyTag_INPUT, M_VAZIA | M_INLINE, TODAS},
    {"ins", TidyTag_INS, M_INLINE | M_MISTO, H4},
    {"isindex", TidyTag_ISINDEX, M_VAZIA | M_BLOCO | M_CABECA, VELHA},
    {"kbd", TidyTag_KBD, M_INLINE, TODAS},
    {"keygen", TidyTag_KEYGEN, M_VAZIA | M_INLINE, PROP},
    {"label", TidyTag_LABEL, M_INLINE, H4},
    {"layer", TidyTag_LAYER, M_BLOCO, PROP},
    {"legend", TidyTag_LEGEND, M_INLINE, H4},
    {"li", TidyTag_LI, M_ITEM | M_FIMOPC, TODAS},
    {"link", TidyTag_LINK, M_VAZIA | M_CABECA, TODAS},
    {"listing", TidyTag_LISTING, M_BLOCO | M_PRE | M_CRU | M_OBSOLETA, V_H20 | V_H32},
    {"map", TidyTag_MAP, M_INLINE, H3_4},
    {"marquee", TidyTag_MARQUEE, M_INLINE, PROP},
    {"menu", TidyTag_MENU, M_LISTA | M_BLOCO | M_OBSOLETA, VELHA},
    {"meta", TidyTag_META, M_VAZIA | M_CABECA, TODAS},
    {"multicol", TidyTag_MULTICOL, M_BLOCO, PROP},
    {"nobr", TidyTag_NOBR, M_INLINE, PROP},
    {"noembed", TidyTag_NOEMBED, M_INLINE, PROP},
    {"noframes", TidyTag_NOFRAMES, M_BLOCO | M_QUADROS, V_LOOSE | V_FRAMES},
    {"nolayer", TidyTag_NOLAYER, M_BLOCO | M_INLINE, PROP},
    {"nosave", TidyTag_NOSAVE, M_BLOCO, PROP},
    {"noscript", TidyTag_NOSCRIPT, M_BLOCO | M_MISTO, H4},
    {"object", TidyTag_OBJECT, M_OBJETO | M_MISTO | M_INLINE | M_CABECA, H4},
    {"ol", TidyTag_OL, M_LISTA | M_BLOCO, TODAS},
    {"optgroup", TidyTag_OPTGROUP, M_CAMPO, H4},
    {"option", TidyTag_OPTION, M_CAMPO | M_FIMOPC, TODAS},
    {"p", TidyTag_P, M_BLOCO | M_FIMOPC, TODAS},
    {"param", TidyTag_PARAM, M_VAZIA, H3_4},
    {"plaintext", TidyTag_PLAINTEXT, M_BLOCO | M_CRU | M_PRE | M_OBSOLETA, V_H20 | V_H32},
    {"pre", TidyTag_PRE, M_BLOCO | M_PRE, TODAS},
    {"q", TidyTag_Q, M_INLINE, H4},
    {"rb", TidyTag_RB, M_INLINE, V_X11},
    {"rbc", TidyTag_RBC, M_INLINE, V_X11},
    {"rp", TidyTag_RP, M_INLINE, V_X11},
    {"rt", TidyTag_RT, M_INLINE, V_X11},
    {"rtc", TidyTag_RTC, M_INLINE, V_X11},
    {"ruby", TidyTag_RUBY, M_INLINE, V_X11},
    {"s", TidyTag_S, M_INLINE, V_LOOSE | V_FRAMES},
    {"samp", TidyTag_SAMP, M_INLINE, TODAS},
    {"script", TidyTag_SCRIPT, M_MISTO | M_CABECA | M_CRU, H3_4},
    {"select", TidyTag_SELECT, M_INLINE | M_CAMPO, TODAS},
    {"server", TidyTag_SERVER, M_MISTO | M_CRU, PROP},
    {"servlet", TidyTag_SERVLET, M_OBJETO | M_INLINE, PROP},
    {"small", TidyTag_SMALL, M_INLINE, H3_4},
    {"spacer", TidyTag_SPACER, M_VAZIA | M_INLINE, PROP},
    {"span", TidyTag_SPAN, M_INLINE, H4},
    {"strike", TidyTag_STRIKE, M_INLINE, SOLTA},
    {"strong", TidyTag_STRONG, M_INLINE, TODAS},
    {"style", TidyTag_STYLE, M_CABECA | M_CRU, H3_4},
    {"sub", TidyTag_SUB, M_INLINE, H3_4},
    {"sup", TidyTag_SUP, M_INLINE, H3_4},
    {"table", TidyTag_TABLE, M_BLOCO | M_TABELA, H3_4},
    {"tbody", TidyTag_TBODY, M_GRUPO | M_FIMOPC, H4},
    {"td", TidyTag_TD, M_CELULA | M_FIMOPC, H3_4},
    {"textarea", TidyTag_TEXTAREA, M_INLINE | M_CAMPO | M_RCDATA | M_PRE, TODAS},
    {"tfoot", TidyTag_TFOOT, M_GRUPO | M_FIMOPC, H4},
    {"th", TidyTag_TH, M_CELULA | M_FIMOPC, H3_4},
    {"thead", TidyTag_THEAD, M_GRUPO | M_FIMOPC, H4},
    {"title", TidyTag_TITLE, M_CABECA | M_RCDATA, TODAS},
    {"tr", TidyTag_TR, M_LINHA | M_FIMOPC, H3_4},
    {"tt", TidyTag_TT, M_INLINE, TODAS},
    {"u", TidyTag_U, M_INLINE, SOLTA},
    {"ul", TidyTag_UL, M_LISTA | M_BLOCO, TODAS},
    {"var", TidyTag_VAR, M_INLINE, TODAS},
    {"wbr", TidyTag_WBR, M_VAZIA | M_INLINE, PROP},
    {"xmp", TidyTag_XMP, M_BLOCO | M_CRU | M_PRE | M_OBSOLETA, V_H20 | V_H32},
    {"nextid", TidyTag_NEXTID, M_VAZIA | M_CABECA, V_H20},
};
#define N_ETIQUETAS ((int)(sizeof g_etiquetas / sizeof g_etiquetas[0]))

const tdy13_etiqueta *tdy13_etiqueta_id(int id) {
    for (int i = 0; i < N_ETIQUETAS; i++) if (g_etiquetas[i].id == id) return &g_etiquetas[i];
    return 0;
}
const tdy13_etiqueta *tdy13_etiqueta_nome(const char *nome, size_t n) {
    for (int i = 0; i < N_ETIQUETAS; i++)
        if (strlen(g_etiquetas[i].nome) == n && !tdy13_ncasecmp(g_etiquetas[i].nome, nome, n)) return &g_etiquetas[i];
    return 0;
}

/* ================================================================ atributos */
#define AT(n, id, v) {n, TidyAttr_##id, v, 0, 0}
#define EV(n, id) {n, TidyAttr_##id, H4, 1, 0}
#define EVP(n, id) {n, TidyAttr_##id, PROP, 1, 0}
#define UR(n, id, v) {n, TidyAttr_##id, v, 0, 1}
static const tdy13_atributo g_atributos[] = {
    AT("abbr", ABBR, H4), AT("accept", ACCEPT, TODAS), AT("accept-charset", ACCEPT_CHARSET, H4),
    AT("accesskey", ACCESSKEY, H4), UR("action", ACTION, TODAS), AT("add_date", ADD_DATE, PROP),
    AT("align", ALIGN, TODAS), AT("alink", ALINK, SOLTA), AT("alt", ALT, TODAS), AT("archive", ARCHIVE, H4),
    AT("axis", AXIS, H4), UR("background", BACKGROUND, SOLTA), AT("bgcolor", BGCOLOR, SOLTA),
    AT("bgproperties", BGPROPERTIES, PROP), AT("border", BORDER, TODAS), AT("bordercolor", BORDERCOLOR, PROP),
    AT("bottommargin", BOTTOMMARGIN, PROP), AT("cellpadding", CELLPADDING, H3_4), AT("cellspacing", CELLSPACING, H3_4),
    AT("char", CHAR, H4), AT("charoff", CHAROFF, H4), AT("charset", CHARSET, H4), AT("checked", CHECKED, TODAS),
    UR("cite", CITE, H4), AT("class", CLASS, H4), UR("classid", CLASSID, H4), AT("clear", CLEAR, SOLTA),
    AT("code", CODE, SOLTA), UR("codebase", CODEBASE, SOLTA), AT("codetype", CODETYPE, H4), AT("color", COLOR, SOLTA),
    AT("cols", COLS, TODAS), AT("colspan", COLSPAN, H3_4), AT("compact", COMPACT, VELHA), AT("content", CONTENT, TODAS),
    AT("coords", COORDS, H3_4), UR("data", DATA, H4), AT("datafld", DATAFLD, PROP), AT("dataformatas", DATAFORMATAS, PROP),
    AT("datapagesize", DATAPAGESIZE, PROP), AT("datasrc", DATASRC, PROP), AT("datetime", DATETIME, H4),
    AT("declare", DECLARE, H4), AT("defer", DEFER, H4), AT("dir", DIR, H4), AT("disabled", DISABLED, H4),
    AT("encoding", ENCODING, V_X10S | V_X10T | V_X10F | V_X11), AT("enctype", ENCTYPE, TODAS), AT("face", FACE, V_LOOSE | V_FRAMES),
    AT("for", FOR, H4), AT("frame", FRAME, H4), AT("frameborder", FRAMEBORDER, V_LOOSE | V_FRAMES),
    AT("framespacing", FRAMESPACING, PROP), AT("gridx", GRIDX, PROP), AT("gridy", GRIDY, PROP),
    AT("headers", HEADERS, H4), AT("height", HEIGHT, H3_4), UR("href", HREF, TODAS), AT("hreflang", HREFLANG, H4),
    AT("hspace", HSPACE, SOLTA), AT("http-equiv", HTTP_EQUIV, TODAS), AT("id", ID, H4), AT("ismap", ISMAP, TODAS),
    AT("label", LABEL, H4), AT("lang", LANG, H4), AT("language", LANGUAGE, SOLTA), AT("last_modified", LAST_MODIFIED, PROP),
    AT("last_visit", LAST_VISIT, PROP), AT("leftmargin", LEFTMARGIN, PROP), AT("link", LINK, SOLTA),
    UR("longdesc", LONGDESC, H4), UR("lowsrc", LOWSRC, PROP), AT("marginheight", MARGINHEIGHT, V_LOOSE | V_FRAMES),
    AT("marginwidth", MARGINWIDTH, V_LOOSE | V_FRAMES), AT("maxlength", MAXLENGTH, TODAS), AT("media", MEDIA, H4),
    AT("method", METHOD, TODAS), AT("multiple", MULTIPLE, TODAS), AT("name", NAME, TODAS), AT("nohref", NOHREF, H3_4),
    AT("noresize", NORESIZE, V_FRAMES), AT("noshade", NOSHADE, SOLTA), AT("nowrap", NOWRAP, SOLTA),
    AT("object", OBJECT, PROP), EV("onafterupdate", OnAFTERUPDATE), EV("onbeforeunload", OnBEFOREUNLOAD),
    EV("onbeforeupdate", OnBEFOREUPDATE), EV("onblur", OnBLUR), EV("onchange", OnCHANGE), EV("onclick", OnCLICK),
    EV("ondataavailable", OnDATAAVAILABLE), EV("ondatasetchanged", OnDATASETCHANGED),
    EV("ondatasetcomplete", OnDATASETCOMPLETE), EV("ondblclick", OnDBLCLICK), EV("onerrorupdate", OnERRORUPDATE),
    EV("onfocus", OnFOCUS), EV("onkeydown", OnKEYDOWN), EV("onkeypress", OnKEYPRESS), EV("onkeyup", OnKEYUP),
    EV("onload", OnLOAD), EV("onmousedown", OnMOUSEDOWN), EV("onmousemove", OnMOUSEMOVE), EV("onmouseout", OnMOUSEOUT),
    EV("onmouseover", OnMOUSEOVER), EV("onmouseup", OnMOUSEUP), EV("onreset", OnRESET), EVP("onrowenter", OnROWENTER),
    EVP("onrowexit", OnROWEXIT), EV("onselect", OnSELECT), EV("onsubmit", OnSUBMIT), EV("onunload", OnUNLOAD),
    UR("profile", PROFILE, H4), AT("prompt", PROMPT, VELHA), AT("rbspan", RBSPAN, V_X11), AT("readonly", READONLY, H4),
    AT("rel", REL, TODAS), AT("rev", REV, TODAS), AT("rightmargin", RIGHTMARGIN, PROP), AT("rows", ROWS, TODAS),
    AT("rowspan", ROWSPAN, H3_4), AT("rules", RULES, H4), AT("scheme", SCHEME, H4), AT("scope", SCOPE, H4),
    AT("scrolling", SCROLLING, V_LOOSE | V_FRAMES), AT("selected", SELECTED, TODAS), AT("shape", SHAPE, H3_4),
    AT("showgrid", SHOWGRID, PROP), AT("showgridx", SHOWGRIDX, PROP), AT("showgridy", SHOWGRIDY, PROP),
    AT("size", SIZE, TODAS), AT("span", SPAN, H4), UR("src", SRC, TODAS), AT("standby", STANDBY, H4),
    AT("start", START, VELHA), AT("style", STYLE, H4), AT("summary", SUMMARY, H4), AT("tabindex", TABINDEX, H4),
    AT("target", TARGET, V_LOOSE | V_FRAMES), AT("text", TEXT, SOLTA), AT("title", TITLE, TODAS),
    AT("topmargin", TOPMARGIN, PROP), AT("type", TYPE, TODAS), UR("usemap", USEMAP, H3_4), AT("valign", VALIGN, H3_4),
    AT("value", VALUE, TODAS), AT("valuetype", VALUETYPE, H4), AT("version", VERSION, VELHA), AT("vlink", VLINK, SOLTA),
    AT("vspace", VSPACE, SOLTA), AT("width", WIDTH, H3_4), AT("wrap", WRAP, PROP),
    AT("xml:lang", XML_LANG, V_X10S | V_X10T | V_X10F | V_X11), AT("xml:space", XML_SPACE, V_X10S | V_X10T | V_X10F | V_X11),
    AT("xmlns", XMLNS, V_X10S | V_X10T | V_X10F | V_X11), AT("event", EVENT, H4), AT("methods", METHODS, V_H20),
    AT("n", N, V_H20), AT("sdaform", SDAFORM, V_H20), AT("sdapref", SDAPREF, V_H20), AT("sdasuff", SDASUFF, V_H20),
    AT("urn", URN, V_H20),
};
#define N_ATRIBUTOS ((int)(sizeof g_atributos / sizeof g_atributos[0]))

const tdy13_atributo *tdy13_atributo_id(int id) {
    for (int i = 0; i < N_ATRIBUTOS; i++) if (g_atributos[i].id == id) return &g_atributos[i];
    return 0;
}
const tdy13_atributo *tdy13_atributo_nome(const char *nome, size_t n) {
    for (int i = 0; i < N_ATRIBUTOS; i++)
        if (strlen(g_atributos[i].nome) == n && !tdy13_ncasecmp(g_atributos[i].nome, nome, n)) return &g_atributos[i];
    return 0;
}

/* ================================================================ entidades */
int tdy13_entidade_cp(const char *nome, size_t n, unsigned *cp) {
    int lo = 0, hi = tdy13_n_entidades - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        const char *e = tdy13_entidades[m].nome;
        int c = strncmp(e, nome, n);
        if (!c && e[n]) c = 1;
        if (!c) { *cp = tdy13_entidades[m].cp; return 1; }
        if (c < 0) lo = m + 1; else hi = m - 1;
    }
    return 0;
}
const char *tdy13_entidade_nome(unsigned cp) {
    if (cp == 39) return 0;                  /* &apos; só no XML: o HTML 4 não o tem */
    for (int i = 0; i < tdy13_n_entidades; i++) if (tdy13_entidades[i].cp == cp) return tdy13_entidades[i].nome;
    return 0;
}

/* ================================================================ codificações */
const char *const tdy13_nomes_enc[] = {"raw", "ascii", "latin0", "latin1", "utf8", "iso2022", "mac", "win1252",
                                       "ibm858", "utf16le", "utf16be", "utf16", "big5", "shiftjis", 0};
int tdy13_enc_por_nome(const char *nome) {
    if (!nome) return -1;
    for (int i = 0; tdy13_nomes_enc[i]; i++) if (!tdy13_casecmp(nome, tdy13_nomes_enc[i])) return i;
    if (!tdy13_casecmp(nome, "utf-8")) return E_UTF8;
    if (!tdy13_casecmp(nome, "iso-8859-1")) return E_LATIN1;
    if (!tdy13_casecmp(nome, "iso-8859-15")) return E_LATIN0;
    if (!tdy13_casecmp(nome, "macintosh") || !tdy13_casecmp(nome, "macroman")) return E_MAC;
    if (!tdy13_casecmp(nome, "windows-1252")) return E_WIN1252;
    if (!tdy13_casecmp(nome, "us-ascii")) return E_ASCII;
    return -1;
}

/* ================================================================ doctypes do W3C */
const tdy13_doctype tdy13_doctypes[] = {
    {V_H20, "HTML 2.0", "-//IETF//DTD HTML 2.0//EN", 0},
    {V_H32, "HTML 3.2", "-//W3C//DTD HTML 3.2//EN", 0},
    {V_H32, "HTML 3.2", "-//W3C//DTD HTML 3.2 Final//EN", 0},
    {V_H40S, "HTML 4.0 Strict", "-//W3C//DTD HTML 4.0//EN", "http://www.w3.org/TR/REC-html40/strict.dtd"},
    {V_H40T, "HTML 4.0 Transitional", "-//W3C//DTD HTML 4.0 Transitional//EN", "http://www.w3.org/TR/REC-html40/loose.dtd"},
    {V_H40F, "HTML 4.0 Frameset", "-//W3C//DTD HTML 4.0 Frameset//EN", "http://www.w3.org/TR/REC-html40/frameset.dtd"},
    {V_H41S, "HTML 4.01 Strict", "-//W3C//DTD HTML 4.01//EN", "http://www.w3.org/TR/html4/strict.dtd"},
    {V_H41T, "HTML 4.01 Transitional", "-//W3C//DTD HTML 4.01 Transitional//EN", "http://www.w3.org/TR/html4/loose.dtd"},
    {V_H41F, "HTML 4.01 Frameset", "-//W3C//DTD HTML 4.01 Frameset//EN", "http://www.w3.org/TR/html4/frameset.dtd"},
    {V_X10S, "XHTML 1.0 Strict", "-//W3C//DTD XHTML 1.0 Strict//EN", "http://www.w3.org/TR/xhtml1/DTD/xhtml1-strict.dtd"},
    {V_X10T, "XHTML 1.0 Transitional", "-//W3C//DTD XHTML 1.0 Transitional//EN", "http://www.w3.org/TR/xhtml1/DTD/xhtml1-transitional.dtd"},
    {V_X10F, "XHTML 1.0 Frameset", "-//W3C//DTD XHTML 1.0 Frameset//EN", "http://www.w3.org/TR/xhtml1/DTD/xhtml1-frameset.dtd"},
    {V_X11, "XHTML 1.1", "-//W3C//DTD XHTML 1.1//EN", "http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd"},
    {0, 0, 0, 0},
};
const tdy13_doctype *tdy13_doctype_vers(unsigned v) {
    for (int i = 0; tdy13_doctypes[i].nome; i++) if (tdy13_doctypes[i].vers == v) return &tdy13_doctypes[i];
    return 0;
}
const tdy13_doctype *tdy13_doctype_fpi(const char *fpi) {
    if (!fpi) return 0;
    for (int i = 0; tdy13_doctypes[i].nome; i++) if (!tdy13_casecmp(tdy13_doctypes[i].fpi, fpi)) return &tdy13_doctypes[i];
    return 0;
}

/* ================================================================ opções */
static const char *const c_bool[] = {"no", "yes", 0};
static const char *const c_auto[] = {"no", "yes", "auto", 0};
static const char *const c_nl[] = {"LF", "CRLF", "CR", 0};
static const char *const c_doctype[] = {"omit", "auto", "strict", "transitional", "user", 0};
static const char *const c_rep[] = {"keep-first", "keep-last", 0};
static const char *const c_acc[] = {"0 (Tidy Classic)", "1 (Priority 1 Checks)", "2 (Priority 2 Checks)",
                                    "3 (Priority 3 Checks)", 0};
static const int l_1[] = {TidyIndentContent, -1}, l_4[] = {TidyInCharEncoding, TidyOutCharEncoding, -1},
                 l_5[] = {TidyCharEncoding, -1}, l_10[] = {TidyJoinClasses, TidyJoinStyles, -1},
                 l_13[] = {TidyOutFile, -1}, l_14[] = {TidyErrFile, -1}, l_19[] = {TidyIndentSpaces, -1},
                 l_25[] = {TidyCharEncoding, TidyOutCharEncoding, -1}, l_37[] = {TidyDoctype, -1},
                 l_41[] = {TidyWrapScriptlets, -1}, l_42[] = {TidyWrapAttVals, -1}, l_66[] = {TidyMakeClean, -1},
                 l_67[] = {TidyJoinStyles, TidyDuplicateAttrs, -1}, l_68[] = {TidyJoinClasses, TidyDuplicateAttrs, -1},
                 l_75[] = {TidyBlockTags, TidyEmptyTags, TidyPreTags, -1},
                 l_76[] = {TidyEmptyTags, TidyInlineTags, TidyPreTags, -1},
                 l_77[] = {TidyBlockTags, TidyInlineTags, TidyPreTags, -1},
                 l_78[] = {TidyBlockTags, TidyEmptyTags, TidyInlineTags, -1};

#define S_ ~0u
const tdy13_opcao tdy13_opcoes[N_TIDY_OPTIONS] = {
    {TidyUnknownOption, "unknown!", TidyInteger, TidyMiscellaneous, 1, 0, 0, 0, 0},
    {TidyIndentSpaces, "indent-spaces", TidyInteger, TidyPrettyPrint, 0, 2, 0,
     "Quantos espaços cada nível de indentação usa.", l_1},
    {TidyWrapLen, "wrap", TidyInteger, TidyPrettyPrint, 0, 68, 0,
     "Margem direita para quebrar as linhas; 0 não quebra.", 0},
    {TidyTabSize, "tab-size", TidyInteger, TidyPrettyPrint, 0, 8, 0,
     "Colunas entre as paradas de tabulação, para expandir os tabs da entrada.", 0},
    {TidyCharEncoding, "char-encoding", TidyInteger, TidyEncoding, 0, E_ASCII, tdy13_nomes_enc,
     "Codificação da entrada e da saída ao mesmo tempo.", l_4},
    {TidyInCharEncoding, "input-encoding", TidyInteger, TidyEncoding, 0, E_LATIN1, tdy13_nomes_enc,
     "Codificação com que a entrada é lida.", l_5},
    {TidyOutCharEncoding, "output-encoding", TidyInteger, TidyEncoding, 0, E_ASCII, tdy13_nomes_enc,
     "Codificação da saída; o que ela não representa sai como entidade.", l_5},
    {TidyNewline, "newline", TidyInteger, TidyEncoding, 0, TidyLF, c_nl,
     "Fim de linha da saída: LF, CRLF ou CR.", 0},
    {TidyDoctypeMode, "doctype-mode", TidyInteger, TidyMarkup, 1, TidyDoctypeAuto, c_doctype, 0, 0},
    {TidyDoctype, "doctype", TidyString, TidyMarkup, 0, S_, c_doctype,
     "DOCTYPE da saída: omit, auto, strict, transitional, user ou um identificador público entre aspas.", 0},
    {TidyDuplicateAttrs, "repeated-attributes", TidyInteger, TidyMarkup, 0, TidyKeepLast, c_rep,
     "Qual valor fica quando um atributo se repete: o primeiro ou o último.", l_10},
    {TidyAltText, "alt-text", TidyString, TidyMarkup, 0, S_, 0,
     "Texto posto no alt das imagens que não o têm.", 0},
    {TidySlideStyle, "slide-style", TidyString, TidyMiscellaneous, 0, S_, 0, "Folha de estilo dos slides.", 0},
    {TidyErrFile, "error-file", TidyString, TidyMiscellaneous, 0, S_, 0,
     "Arquivo que recebe os avisos e os erros.", l_13},
    {TidyOutFile, "output-file", TidyString, TidyMiscellaneous, 0, S_, 0,
     "Arquivo que recebe a saída arrumada.", l_14},
    {TidyWriteBack, "write-back", TidyBoolean, TidyMiscellaneous, 0, 0, c_bool,
     "Grava a saída no próprio arquivo de entrada.", 0},
    {TidyShowMarkup, "markup", TidyBoolean, TidyPrettyPrint, 0, 1, c_bool,
     "Gera a marcação arrumada (sem ela, só o relatório).", 0},
    {TidyShowWarnings, "show-warnings", TidyBoolean, TidyDiagnostics, 0, 1, c_bool,
     "Mostra os avisos (os erros aparecem sempre).", 0},
    {TidyQuiet, "quiet", TidyBoolean, TidyMiscellaneous, 0, 0, c_bool,
     "Omite o resumo e as informações gerais.", 0},
    {TidyIndentContent, "indent", TidyInteger, TidyPrettyPrint, 0, TidyNoState, c_auto,
     "Indenta o conteúdo dos elementos de bloco; auto só quando ajuda a leitura.", l_19},
    {TidyHideEndTags, "hide-endtags", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Omite os fechamentos opcionais.", 0},
    {TidyXmlTags, "input-xml", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Trata a entrada como XML genérico.", 0},
    {TidyXmlOut, "output-xml", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Gera XML bem formado.", 0},
    {TidyXhtmlOut, "output-xhtml", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Gera XHTML: nomes em minúsculas, elementos vazios fechados e atributos com aspas.", 0},
    {TidyHtmlOut, "output-html", TidyBoolean, TidyMarkup, 0, 0, c_bool, "Gera HTML.", 0},
    {TidyXmlDecl, "add-xml-decl", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Põe a declaração <?xml ...?> na saída XML.", l_25},
    {TidyUpperCaseTags, "uppercase-tags", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Escreve as etiquetas em maiúsculas.", 0},
    {TidyUpperCaseAttrs, "uppercase-attributes", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Escreve os nomes dos atributos em maiúsculas.", 0},
    {TidyMakeBare, "bare", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Troca as aspas e travessões tipográficos por ASCII e tira o HTML específico do Word.", 0},
    {TidyMakeClean, "clean", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Troca as etiquetas de apresentação (font, center...) por estilo.", 0},
    {TidyLogicalEmphasis, "logical-emphasis", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Troca <i> por <em> e <b> por <strong>.", 0},
    {TidyDropPropAttrs, "drop-proprietary-attributes", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Tira os atributos proprietários.", 0},
    {TidyDropFontTags, "drop-font-tags", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Tira as etiquetas <font> e <center>, mantendo o conteúdo.", 0},
    {TidyDropEmptyParas, "drop-empty-paras", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Tira os parágrafos vazios.", 0},
    {TidyFixComments, "fix-bad-comments", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Troca os hífens repetidos dentro dos comentários.", 0},
    {TidyBreakBeforeBR, "break-before-br", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Quebra a linha antes de cada <br>.", 0},
    {TidyBurstSlides, "split", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Divide o documento em slides a cada <h2>.", 0},
    {TidyNumEntities, "numeric-entities", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Escreve as entidades como números (&#160;) em vez de nomes.", l_37},
    {TidyQuoteMarks, "quote-marks", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Escreve as aspas do texto como &quot;.", 0},
    {TidyQuoteNbsp, "quote-nbsp", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Escreve o espaço inseparável como entidade.", 0},
    {TidyQuoteAmpersand, "quote-ampersand", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Escreve o & solto como &amp;.", 0},
    {TidyWrapAttVals, "wrap-attributes", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Quebra dentro dos valores dos atributos.", l_41},
    {TidyWrapScriptlets, "wrap-script-literals", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Quebra as strings dos scripts nos atributos.", l_42},
    {TidyWrapSection, "wrap-sections", TidyBoolean, TidyPrettyPrint, 0, 1, c_bool,
     "Quebra dentro das seções <![ ... ]>.", 0},
    {TidyWrapAsp, "wrap-asp", TidyBoolean, TidyPrettyPrint, 0, 1, c_bool, "Quebra dentro do ASP (<% %>).", 0},
    {TidyWrapJste, "wrap-jste", TidyBoolean, TidyPrettyPrint, 0, 1, c_bool, "Quebra dentro do JSTE (<# #>).", 0},
    {TidyWrapPhp, "wrap-php", TidyBoolean, TidyPrettyPrint, 0, 1, c_bool, "Quebra dentro do PHP (<?php ?>).", 0},
    {TidyFixBackslash, "fix-backslash", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Troca \\ por / nos URIs.", 0},
    {TidyIndentAttributes, "indent-attributes", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Põe cada atributo numa linha.", 0},
    {TidyXmlPIs, "assume-xml-procins", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "As instruções de processamento terminam em ?>.", 0},
    {TidyXmlSpace, "add-xml-space", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Põe xml:space=\"preserve\" nos elementos que preservam espaço.", 0},
    {TidyEncloseBodyText, "enclose-text", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Põe o texto solto do body dentro de <p>.", 0},
    {TidyEncloseBlockText, "enclose-block-text", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Põe o texto solto dos blocos dentro de <p>.", 0},
    {TidyKeepFileTimes, "keep-time", TidyBoolean, TidyMiscellaneous, 0, 0, c_bool,
     "Mantém a data de modificação dos arquivos regravados.", 0},
    {TidyWord2000, "word-2000", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Tira o HTML que o Word 2000 acrescenta.", 0},
    {TidyMark, "tidy-mark", TidyBoolean, TidyMiscellaneous, 0, 1, c_bool,
     "Põe o <meta name=\"generator\"> do Tidy no head.", 0},
    {TidyEmacs, "gnu-emacs", TidyBoolean, TidyMiscellaneous, 0, 0, c_bool,
     "Mensagens no formato do GNU Emacs.", 0},
    {TidyEmacsFile, "gnu-emacs-file", TidyString, TidyMiscellaneous, 0, S_, 0, "Nome usado nas mensagens do Emacs.", 0},
    {TidyLiteralAttribs, "literal-attributes", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Mantém o espaço em branco dos valores dos atributos.", 0},
    {TidyBodyOnly, "show-body-only", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Gera só o conteúdo do body.", 0},
    {TidyFixUri, "fix-uri", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Escapa os caracteres inválidos dos URIs com %XX.", 0},
    {TidyLowerLiterals, "lower-literals", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Passa para minúsculas os valores enumerados dos atributos.", 0},
    {TidyHideComments, "hide-comments", TidyBoolean, TidyMarkup, 0, 0, c_bool, "Tira os comentários.", 0},
    {TidyIndentCdata, "indent-cdata", TidyBoolean, TidyMarkup, 0, 0, c_bool, "Indenta as seções CDATA.", 0},
    {TidyForceOutput, "force-output", TidyBoolean, TidyMiscellaneous, 0, 0, c_bool,
     "Gera a saída mesmo com erros.", 0},
    {TidyShowErrors, "show-errors", TidyInteger, TidyDiagnostics, 0, 6, 0,
     "Quantos erros mostrar no máximo.", 0},
    {TidyAsciiChars, "ascii-chars", TidyBoolean, TidyEncoding, 0, 0, c_bool,
     "Com clean, troca as entidades tipográficas por ASCII.", l_66},
    {TidyJoinClasses, "join-classes", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Junta os class repetidos num só.", l_67},
    {TidyJoinStyles, "join-styles", TidyBoolean, TidyMarkup, 0, 1, c_bool,
     "Junta os style repetidos num só.", l_68},
    {TidyEscapeCdata, "escape-cdata", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Troca as seções CDATA por texto normal.", 0},
    {TidyLanguage, "language", TidyString, TidyEncoding, 0, S_, 0, "Língua do documento (para as quebras).", 0},
    {TidyNCR, "ncr", TidyBoolean, TidyMarkup, 0, 1, c_bool, "Aceita referências numéricas de caractere.", 0},
    {TidyOutputBOM, "output-bom", TidyInteger, TidyEncoding, 0, TidyAutoState, c_auto,
     "Escreve a marca de ordem de bytes nas saídas Unicode; auto repete a da entrada.", 0},
    {TidyReplaceColor, "replace-color", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Troca as cores numéricas pelos nomes do HTML.", 0},
    {TidyCSSPrefix, "css-prefix", TidyString, TidyMarkup, 0, S_, 0, "Prefixo das classes criadas pelo clean.", 0},
    {TidyInlineTags, "new-inline-tags", TidyString, TidyMarkup, 0, S_, 0,
     "Etiquetas novas que se comportam como inline.", l_75},
    {TidyBlockTags, "new-blocklevel-tags", TidyString, TidyMarkup, 0, S_, 0,
     "Etiquetas novas que se comportam como bloco.", l_76},
    {TidyEmptyTags, "new-empty-tags", TidyString, TidyMarkup, 0, S_, 0,
     "Etiquetas novas sem conteúdo.", l_77},
    {TidyPreTags, "new-pre-tags", TidyString, TidyMarkup, 0, S_, 0,
     "Etiquetas novas que preservam o espaço como <pre>.", l_78},
    {TidyAccessibilityCheckLevel, "accessibility-check", TidyInteger, TidyDiagnostics, 0, 0, c_acc,
     "Nível das verificações de acessibilidade (0 a 3).", 0},
    {TidyVertSpace, "vertical-space", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Linhas em branco extras para a leitura.", 0},
    {TidyPunctWrap, "punctuation-wrap", TidyBoolean, TidyPrettyPrint, 0, 0, c_bool,
     "Quebra depois da pontuação.", 0},
    {TidyMergeDivs, "merge-divs", TidyInteger, TidyMarkup, 0, TidyAutoState, c_auto,
     "Junta <div> aninhados (com clean).", l_66},
    {TidyDecorateInferredUL, "decorate-inferred-ul", TidyBoolean, TidyMarkup, 0, 0, c_bool,
     "Marca com estilo os <ul> inferidos.", 0},
    {TidyRelativePathBaseUri, "_relative-path-base-uri", TidyString, TidyMarkup, 0, S_, 0, 0, 0},
    {TidyAbsolutePathBaseUri, "_absolute-path-base-uri", TidyString, TidyMarkup, 0, S_, 0, 0, 0},
    {TidyDropClassesWithPrefix, "_drop-classes-with-prefix", TidyString, TidyMarkup, 0, S_, 0, 0, 0},
    {TidyDropIdsWithPrefix, "_drop-ids-with-prefix", TidyString, TidyMarkup, 0, S_, 0, 0, 0},
    {TidySanitizeAgainstXSS, "_sanitize-against-xss", TidyBoolean, TidyMarkup, 0, 0, c_bool, 0, 0},
};

/* nenhuma opção string do Tidy 2006 tem valor padrão: alt-text, doctype, css-prefix... começam vazias */
const char *tdy13_padrao_str(int id) { (void)id; return 0; }
