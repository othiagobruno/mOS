/*
 * mOS libSystem — texto do Script Manager clássico do CarbonCore (CoreServices), sobre o script romano:
 *   PLStringFuncs.h   PLstrcpy, PLstrcmp, PLpos... (strings Pascal: byte de tamanho + até 255 bytes);
 *   StringCompare.h   EqualString, RelString, CompareString/CompareText, IdenticalString/Text, StringOrder...;
 *   TextUtils.h       Munger (busca e troca dentro de um Handle) e ReplaceText;
 *   NumberFormatting.h NumToString/StringToNum e os formatos de número (StringToFormatRec, ExtendedToString...);
 *   Script.h          CharacterType/CharacterByteType, FillParseTable, IntlTokenize, TransliterateText,
 *                     GetIntlResource ('itl0'/'itl1' montados do idioma atual), GetScriptVariable, direção;
 *   LowMem.h          fonte da aplicação/sistema, disco de boot e IntlSpec.
 * O texto das strings Pascal é Mac Roman. O mOS só tem o script romano habilitado (GetScriptManagerVariable em
 * cs_legacy.c), então os outros scripts respondem "não habilitado", como num Mac sem o kit de idioma.
 * Comparação: nível primário sem caixa e sem acento; empate desfeito pelo acento e depois pela caixa (itl2 romano).
 */
#include "sys.h"
#include "libc.h"

typedef short OSErr;
typedef u8 Boolean;
typedef char **Handle;
typedef char *Ptr;
typedef u8 *StringPtr;
typedef const u8 *ConstStr255Param;
typedef short ScriptCode;
typedef short LangCode;
Handle NewHandle(long size);
Handle NewHandleClear(long size);
void DisposeHandle(Handle h);
long GetHandleSize(Handle h);
void SetHandleSize(Handle h, long size);
OSErr MemError(void);
long GetScriptManagerVariable(short sel);
const char *cx_locale_id(void);
int snprintf(char *b, size_t n, const char *fmt, ...);
double strtod(const char *s, char **end);
double floor(double x);
double pow(double x, double y);
double x80tod(const void *x80);
void dtox80(const double *x, void *x80);

/* ======================================================================== PLStringFuncs */
StringPtr PLstrcpy(StringPtr dest, ConstStr255Param source) { memmove(dest, source, (size_t)source[0] + 1); return dest; }
StringPtr PLstrncpy(StringPtr dest, ConstStr255Param source, short num) {
    int n = source[0] < num ? source[0] : num;
    if (n < 0) n = 0;
    memmove(dest + 1, source + 1, (size_t)n);
    dest[0] = (u8)n;
    return dest;
}
StringPtr PLstrcat(StringPtr str, ConstStr255Param append) {
    int n = append[0];
    if (str[0] + n > 255) n = 255 - str[0];
    memmove(str + 1 + str[0], append + 1, (size_t)n);
    str[0] = (u8)(str[0] + n);
    return str;
}
StringPtr PLstrncat(StringPtr str1, ConstStr255Param append, short num) {
    int n = append[0] < num ? append[0] : num;
    if (n < 0) n = 0;
    if (str1[0] + n > 255) n = 255 - str1[0];
    memmove(str1 + 1 + str1[0], append + 1, (size_t)n);
    str1[0] = (u8)(str1[0] + n);
    return str1;
}
static short pcmp(ConstStr255Param a, ConstStr255Param b, int lim) {
    int na = a[0] < lim ? a[0] : lim, nb = b[0] < lim ? b[0] : lim;
    for (int i = 0; i < na && i < nb; i++) if (a[1 + i] != b[1 + i]) return a[1 + i] < b[1 + i] ? -1 : 1;
    return na < nb ? -1 : na > nb ? 1 : 0;
}
short PLstrcmp(ConstStr255Param str1, ConstStr255Param str2) { return pcmp(str1, str2, 256); }
short PLstrncmp(ConstStr255Param str1, ConstStr255Param str2, short num) { return pcmp(str1, str2, num < 0 ? 0 : num); }
short PLstrlen(ConstStr255Param str) { return str[0]; }
Ptr PLstrchr(ConstStr255Param str1, short ch1) {
    for (int i = 1; i <= str1[0]; i++) if (str1[i] == (u8)ch1) return (Ptr)(str1 + i);
    return 0;
}
Ptr PLstrrchr(ConstStr255Param str1, short ch1) {
    for (int i = str1[0]; i >= 1; i--) if (str1[i] == (u8)ch1) return (Ptr)(str1 + i);
    return 0;
}
Ptr PLstrpbrk(ConstStr255Param str1, ConstStr255Param charSet) {
    for (int i = 1; i <= str1[0]; i++)
        for (int j = 1; j <= charSet[0]; j++) if (str1[i] == charSet[j]) return (Ptr)(str1 + i);
    return 0;
}
short PLstrspn(ConstStr255Param str1, ConstStr255Param charSet) {
    int i = 1;
    for (; i <= str1[0]; i++) {
        int in = 0;
        for (int j = 1; j <= charSet[0] && !in; j++) in = str1[i] == charSet[j];
        if (!in) break;
    }
    return (short)(i - 1);
}
Ptr PLstrstr(ConstStr255Param str1, ConstStr255Param searchStr) {
    int n = str1[0], m = searchStr[0];
    if (!m) return (Ptr)(str1 + 1);
    for (int i = 1; i + m - 1 <= n; i++) if (!memcmp(str1 + i, searchStr + 1, (size_t)m)) return (Ptr)(str1 + i);
    return 0;
}
/* posição (1 = primeiro caractere) de searchStr em str1, ou 0 */
short PLpos(ConstStr255Param str1, ConstStr255Param searchStr) {
    Ptr p = PLstrstr(str1, searchStr);
    return p ? (short)((const u8 *)p - str1) : 0;
}

/* ======================================================================== Mac Roman: caixa e acentos */
/* letra base sem acento (mantendo a caixa) e maiúscula de cada byte; montadas na primeira vez */
static u8 g_base[256], g_upper[256], g_lower[256];
static volatile int g_tabs;
static void tabs(void) {
    if (__atomic_load_n(&g_tabs, __ATOMIC_ACQUIRE)) return;
    static const u8 acc[][3] = {                                   /* byte, base, maiúscula */
        {0x80, 'A', 0x80}, {0x81, 'A', 0x81}, {0x82, 'C', 0x82}, {0x83, 'E', 0x83}, {0x84, 'N', 0x84}, {0x85, 'O', 0x85},
        {0x86, 'U', 0x86}, {0x87, 'a', 0xE7}, {0x88, 'a', 0xCB}, {0x89, 'a', 0xE5}, {0x8A, 'a', 0x80}, {0x8B, 'a', 0xCC},
        {0x8C, 'a', 0x81}, {0x8D, 'c', 0x82}, {0x8E, 'e', 0x83}, {0x8F, 'e', 0xE9}, {0x90, 'e', 0xE6}, {0x91, 'e', 0xE8},
        {0x92, 'i', 0xEA}, {0x93, 'i', 0xED}, {0x94, 'i', 0xEB}, {0x95, 'i', 0xEC}, {0x96, 'n', 0x84}, {0x97, 'o', 0xEE},
        {0x98, 'o', 0xF1}, {0x99, 'o', 0xEF}, {0x9A, 'o', 0x85}, {0x9B, 'o', 0xCD}, {0x9C, 'u', 0xF2}, {0x9D, 'u', 0xF4},
        {0x9E, 'u', 0xF3}, {0x9F, 'u', 0x86}, {0xAF, 'O', 0xAF}, {0xBF, 'o', 0xAF}, {0xCB, 'A', 0xCB}, {0xCC, 'A', 0xCC},
        {0xCD, 'O', 0xCD}, {0xD8, 'y', 0xD9}, {0xD9, 'Y', 0xD9}, {0xE5, 'A', 0xE5}, {0xE6, 'E', 0xE6}, {0xE7, 'A', 0xE7},
        {0xE8, 'E', 0xE8}, {0xE9, 'E', 0xE9}, {0xEA, 'I', 0xEA}, {0xEB, 'I', 0xEB}, {0xEC, 'I', 0xEC}, {0xED, 'I', 0xED},
        {0xEE, 'O', 0xEE}, {0xEF, 'O', 0xEF}, {0xF1, 'O', 0xF1}, {0xF2, 'U', 0xF2}, {0xF3, 'U', 0xF3}, {0xF4, 'U', 0xF4},
        {0xBE, 0xBE, 0xAE}, {0xAE, 0xAE, 0xAE}, {0xCF, 0xCF, 0xCE}, {0xCE, 0xCE, 0xCE},
    };
    for (int i = 0; i < 256; i++) {
        g_base[i] = (u8)i;
        g_upper[i] = (u8)(i >= 'a' && i <= 'z' ? i - 32 : i);
        g_lower[i] = (u8)(i >= 'A' && i <= 'Z' ? i + 32 : i);
    }
    for (unsigned k = 0; k < sizeof acc / sizeof acc[0]; k++) { g_base[acc[k][0]] = acc[k][1]; g_upper[acc[k][0]] = acc[k][2]; }
    for (unsigned k = 0; k < sizeof acc / sizeof acc[0]; k++) if (acc[k][2] != acc[k][0]) g_lower[acc[k][2]] = acc[k][0];
    __atomic_store_n(&g_tabs, 1, __ATOMIC_RELEASE);
}
static int is_letter(u8 c) { tabs(); return (g_base[c] >= 'A' && g_base[c] <= 'Z') || (g_base[c] >= 'a' && g_base[c] <= 'z') || c == 0xAE || c == 0xBE || c == 0xCE || c == 0xCF || c == 0xA7; }
static u8 key_of(u8 c, int cs, int ds) {
    tabs();
    if (!ds) c = g_base[c];
    if (!cs) c = g_upper[c];
    return c;
}
/* chave de ordenação primária: ß conta como "SS" no Mac, mas aqui fica como um S depois de S */
static int ord_cmp(const u8 *a, int an, const u8 *b, int bn, int cs, int ds) {
    for (int i = 0; i < an && i < bn; i++) {
        u8 x = key_of(a[i], cs, ds), y = key_of(b[i], cs, ds);
        if (x != y) {
            /* letras antes de pontuação acima de 0x7F; letras comparam pela base */
            return x < y ? -1 : 1;
        }
    }
    return an < bn ? -1 : an > bn ? 1 : 0;
}
static short text_compare(const u8 *a, int an, const u8 *b, int bn) {
    int r = ord_cmp(a, an, b, bn, 0, 0);
    if (!r) r = ord_cmp(a, an, b, bn, 0, 1);                           /* depois os acentos */
    if (!r) r = ord_cmp(a, an, b, bn, 1, 1);                           /* por fim a caixa */
    return (short)r;
}
Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive) {
    return ord_cmp(str1 + 1, str1[0], str2 + 1, str2[0], caseSensitive, diacSensitive) == 0;
}
short RelString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive) {
    return (short)ord_cmp(str1 + 1, str1[0], str2 + 1, str2[0], caseSensitive, diacSensitive);
}
short relstring(const char *str1, const char *str2, Boolean caseSensitive, Boolean diacSensitive) {
    return (short)ord_cmp((const u8 *)str1, (int)strlen(str1), (const u8 *)str2, (int)strlen(str2), caseSensitive, diacSensitive);
}
short CompareText(const void *aPtr, const void *bPtr, short aLen, short bLen, Handle itl2Handle) {
    (void)itl2Handle;
    return text_compare(aPtr, aLen < 0 ? 0 : aLen, bPtr, bLen < 0 ? 0 : bLen);
}
short CompareString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle) {
    (void)itl2Handle;
    return text_compare(aStr + 1, aStr[0], bStr + 1, bStr[0]);
}
/* 0 = idênticas, 1 = diferentes */
short IdenticalText(const void *aPtr, const void *bPtr, short aLen, short bLen, Handle itl2Handle) {
    (void)itl2Handle;
    return !(aLen == bLen && (aLen <= 0 || !memcmp(aPtr, bPtr, (size_t)aLen)));
}
short IdenticalString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle) {
    return IdenticalText(aStr + 1, bStr + 1, aStr[0], bStr[0], itl2Handle);
}
short ScriptOrder(ScriptCode script1, ScriptCode script2) {
    if (script1 == script2) return 0;
    if (script1 == 0) return -1;                                       /* o romano vem primeiro */
    if (script2 == 0) return 1;
    return script1 < script2 ? -1 : 1;
}
short LanguageOrder(LangCode language1, LangCode language2) { return language1 == language2 ? 0 : language1 < language2 ? -1 : 1; }
short TextOrder(const void *aPtr, const void *bPtr, short aLen, short bLen, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang) {
    if (aScript != bScript && aScript >= 0 && bScript >= 0) return ScriptOrder(aScript, bScript);
    short r = CompareText(aPtr, bPtr, aLen, bLen, 0);
    return r ? r : (aLang == bLang || aLang < 0 || bLang < 0 ? 0 : LanguageOrder(aLang, bLang));
}
short StringOrder(ConstStr255Param aStr, ConstStr255Param bStr, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang) {
    return TextOrder(aStr + 1, bStr + 1, aStr[0], bStr[0], aScript, bScript, aLang, bLang);
}

/* ======================================================================== Munger e ReplaceText */
/* troca os len1 bytes em offset (ptr1 nulo) ou a primeira ocorrência de ptr1 a partir de offset por ptr2/len2.
 * Devolve o deslocamento logo depois do que foi trocado; com ptr2 nulo só procura (devolve onde achou); negativo =
 * não achou. len1 < 0 com ptr1 nulo = até o fim do Handle. */
long Munger(Handle h, long offset, const void *ptr1, long len1, const void *ptr2, long len2) {
    if (!h || offset < 0) return -1;
    long size = GetHandleSize(h);
    if (offset > size) return -1;
    long at = offset, n = len1;
    if (ptr1) {
        if (len1 <= 0) n = 0;
        else {
            at = -1;
            for (long i = offset; i + len1 <= size; i++) if (!memcmp(*h + i, ptr1, (size_t)len1)) { at = i; break; }
            if (at < 0) return -1;
        }
    } else if (len1 < 0 || offset + len1 > size) n = size - offset;
    if (!ptr2) return at;
    if (len2 < 0) len2 = 0;
    long ns = size - n + len2;
    if (len2 > n) { SetHandleSize(h, ns); if (MemError()) return -1; }
    memmove(*h + at + len2, *h + at + n, (size_t)(size - at - n));
    if (len2) memmove(*h + at, ptr2, (size_t)len2);
    if (len2 < n) SetHandleSize(h, ns);
    return at + len2;
}
/* troca todas as ocorrências de key (Str15) em baseText pelo conteúdo de substitutionText; devolve quantas */
short ReplaceText(Handle baseText, Handle substitutionText, const u8 *key) {
    if (!baseText || !substitutionText || !key) return -50;
    long sl = GetHandleSize(substitutionText);
    char *sub = malloc(sl ? (size_t)sl : 1);
    if (!sub) return -108;
    if (sl) memcpy(sub, *substitutionText, (size_t)sl);
    short count = 0;
    long off = 0;
    for (;;) {
        long r = Munger(baseText, off, key + 1, key[0], sub, sl);
        if (r < 0) break;
        off = r;
        count++;
        if (!key[0]) break;
    }
    free(sub);
    return count;
}

/* ======================================================================== NumToString e StringToNum */
void numtostring(long theNum, char *theString) {
    if (!theString) return;
    snprintf(theString, 32, "%ld", theNum);
}
void NumToString(long theNum, u8 *theString) {
    if (!theString) return;
    char b[32];
    int n = snprintf(b, sizeof b, "%ld", theNum);
    if (n < 0) n = 0;
    theString[0] = (u8)n;
    memcpy(theString + 1, b, (size_t)n);
}
/* sem checagem, como o Toolbox: sinal opcional e algarismos; o resto é ignorado */
void StringToNum(ConstStr255Param theString, long *theNum) {
    if (!theNum) return;
    long v = 0;
    int i = 1, neg = 0, n = theString ? theString[0] : 0;
    if (i <= n && (theString[i] == '-' || theString[i] == '+')) neg = theString[i++] == '-';
    for (; i <= n; i++) v = (long)((unsigned long)v * 10 + (unsigned long)((theString[i] - '0') & 0xf));
    *theNum = neg ? -v : v;
}

/* ======================================================================== formatos de número
 * NumFormatString.data (privado) guarda o formato canônico: até 3 partes (positivo; negativo; zero) separadas por
 * um byte 0, com os símbolos já traduzidos para códigos neutros: 'D' algarismo obrigatório ('0'), 'd' opcional ('#'),
 * 'l' algarismo com espaço ('^'), '.' decimal, ',' milhar, '%' porcentagem, 'E'/'e' expoente com/sem sinal,
 * literais precedidos de 0x01. O NumberParts diz qual caractere é cada símbolo (data[tok - 1]). */
typedef union { char a[2]; short b; } WideChar;
typedef struct { short size; WideChar data[10]; } WideCharArr;
typedef struct { short version; WideChar data[31]; WideCharArr pePlus, peMinus, peMinusPlus, altNumTable; char reserved[20]; } NumberParts;
typedef struct { u8 fLength, fVersion; char data[254]; } NumFormatString;
typedef struct { short start, length; } FVector;
typedef short FormatStatus;
enum { fFormatOK = 0, fBestGuess = 1, fOutOfSynch = 2, fSpuriousChars = 3, fMissingDelimiter = 4, fExtraDecimal = 5,
       fMissingLiteral = 6, fExtraExp = 7, fFormatOverflow = 8, fFormStrIsNAN = 9, fBadPartsTable = 10,
       fExtraPercent = 11, fExtraSeparator = 12, fEmptyFormatString = 13 };
enum { tokLeftQuote = 1, tokRightQuote = 2, tokLeadPlacer = 3, tokLeader = 4, tokNonLeader = 5, tokZeroLead = 6,
       tokPercent = 7, tokPlusSign = 8, tokMinusSign = 9, tokThousands = 10, tokSeparator = 12, tokEscape = 13,
       tokDecPoint = 14, tokEPlus = 15, tokEMinus = 16 };
/* caractere do símbolo tok (um byte; o padrão americano quando o NumberParts não diz) */
static char part_ch(const NumberParts *p, int tok) {
    static const char def[17] = {0, '\'', '\'', '^', '#', '#', '0', '%', '+', '-', ',', 0, ';', '\\', '.', 'E', 'E'};
    if (p && tok >= 1 && tok <= 31) {
        WideChar w = p->data[tok - 1];
        char c = w.a[1] ? w.a[1] : w.a[0];
        if (w.b && c) return c;
    }
    return tok < 17 ? def[tok] : 0;
}
static int ep_match(const WideCharArr *w, const u8 *s, int n, int i, char fallback0, char fallback1) {
    if (w && w->size > 0 && w->size <= 10) {
        int k = 0;
        for (int j = 0; j < w->size; j++) {
            char c = w->data[j].a[1] ? w->data[j].a[1] : w->data[j].a[0];
            if (i + k >= n || s[i + k] != (u8)c) return 0;
            k++;
        }
        return k;
    }
    if (i + 1 < n && s[i] == (u8)fallback0 && s[i + 1] == (u8)fallback1) return 2;
    return 0;
}
FormatStatus StringToFormatRec(ConstStr255Param inString, const NumberParts *partsTable, NumFormatString *outString) {
    if (!inString || !outString) return fBadPartsTable;
    memset(outString, 0, sizeof *outString);
    int n = inString[0];
    if (!n) return fEmptyFormatString;
    const u8 *s = inString + 1;
    char lq = part_ch(partsTable, tokLeftQuote), rq = part_ch(partsTable, tokRightQuote), esc = part_ch(partsTable, tokEscape);
    char sep = part_ch(partsTable, tokSeparator), dec = part_ch(partsTable, tokDecPoint), th = part_ch(partsTable, tokThousands);
    char z = part_ch(partsTable, tokZeroLead), nl = part_ch(partsTable, tokNonLeader), lp = part_ch(partsTable, tokLeadPlacer);
    char pc = part_ch(partsTable, tokPercent);
    int o = 0, parts = 1, decs = 0, exps = 0, pcts = 0;
    for (int i = 0; i < n; i++) {
        if (o > 250) return fFormatOverflow;
        u8 c = s[i];
        int k;
        if (c == (u8)sep) {
            if (parts == 3) return fExtraSeparator;
            outString->data[o++] = 0; parts++; decs = exps = pcts = 0;
            continue;
        }
        if (c == (u8)esc && i + 1 < n) { outString->data[o++] = 1; outString->data[o++] = (char)s[++i]; continue; }
        if (c == (u8)lq) {
            int j = i + 1;
            while (j < n && s[j] != (u8)rq) { if (o > 250) return fFormatOverflow; outString->data[o++] = 1; outString->data[o++] = (char)s[j++]; }
            if (j >= n) return fMissingLiteral;
            i = j;
            continue;
        }
        if ((k = ep_match(partsTable ? &partsTable->peMinus : 0, s, n, i, 'E', '-')) ||
            (k = ep_match(partsTable ? &partsTable->pePlus : 0, s, n, i, 'E', '+'))) {
            if (exps++) return fExtraExp;
            outString->data[o++] = s[i + 1] == '-' ? 'e' : 'E';
            i += k - 1;
            continue;
        }
        if (c == (u8)z) outString->data[o++] = 'D';
        else if (c == (u8)nl) outString->data[o++] = 'd';
        else if (c == (u8)lp) outString->data[o++] = 'l';
        else if (c == (u8)dec) { if (decs++) return fExtraDecimal; outString->data[o++] = '.'; }
        else if (c == (u8)th) outString->data[o++] = ',';
        else if (c == (u8)pc) { if (pcts++) return fExtraPercent; outString->data[o++] = '%'; }
        else { outString->data[o++] = 1; outString->data[o++] = (char)c; }   /* qualquer outro caractere é literal */
    }
    outString->fLength = (u8)o;
    outString->fVersion = 0;
    return fFormatOK;
}
/* parte k (0 positivo, 1 negativo, 2 zero) do formato canônico; sem a parte, usa a positiva */
static int fmt_part(const NumFormatString *f, int k, const char **p) {
    int start = 0, idx = 0;
    for (int i = 0; i <= f->fLength; i++) {
        if (i == f->fLength || (f->data[i] == 0 && (i == 0 || f->data[i - 1] != 1))) {
            if (idx == k) { *p = f->data + start; return i - start; }
            idx++; start = i + 1;
        } else if (f->data[i] == 1) i++;
    }
    if (k) return fmt_part(f, 0, p);
    *p = f->data;
    return 0;
}
FormatStatus FormatRecToString(const NumFormatString *myCanonical, const NumberParts *partsTable, u8 *outString, FVector positions[3]) {
    if (!myCanonical || !outString) return fBadPartsTable;
    int o = 0;
    for (int k = 0; k < 3; k++) {
        if (positions) { positions[k].start = 0; positions[k].length = 0; }
    }
    int part = 0, pstart = 1;
    for (int i = 0; i < myCanonical->fLength && o < 255; i++) {
        char c = myCanonical->data[i], out = 0;
        if (c == 0) {
            if (positions && part < 3) { positions[part].start = (short)pstart; positions[part].length = (short)(o + 1 - pstart); }
            part++;
            outString[++o] = (u8)part_ch(partsTable, tokSeparator);
            pstart = o + 1;
            continue;
        }
        if (c == 1 && i + 1 < myCanonical->fLength) {
            char lit = myCanonical->data[++i];
            outString[++o] = (u8)part_ch(partsTable, tokEscape);
            if (o < 255) outString[++o] = (u8)lit;
            continue;
        }
        switch (c) {
        case 'D': out = part_ch(partsTable, tokZeroLead); break;
        case 'd': out = part_ch(partsTable, tokNonLeader); break;
        case 'l': out = part_ch(partsTable, tokLeadPlacer); break;
        case '.': out = part_ch(partsTable, tokDecPoint); break;
        case ',': out = part_ch(partsTable, tokThousands); break;
        case '%': out = part_ch(partsTable, tokPercent); break;
        case 'E': case 'e':
            outString[++o] = (u8)part_ch(partsTable, tokEPlus);
            if (o < 255) outString[++o] = c == 'E' ? '+' : '-';
            continue;
        default: out = c;
        }
        outString[++o] = (u8)out;
    }
    outString[0] = (u8)o;
    if (positions && part < 3) { positions[part].start = (short)pstart; positions[part].length = (short)(o + 1 - pstart); }
    return fFormatOK;
}
/* já passou o separador decimal antes da posição i da parte? */
static int dec_seen_before(const char *p, int i) {
    for (int j = 0; j < i; j++) { if (p[j] == 1) { j++; continue; } if (p[j] == '.' || p[j] == 'E' || p[j] == 'e') return 1; }
    return 0;
}
/* número -> texto pelo formato */
static FormatStatus fmt_number(double x, const NumFormatString *f, const NumberParts *pt, u8 *out) {
    out[0] = 0;
    if (x != x) return fFormStrIsNAN;
    const char *p;
    int k = x < 0 ? 1 : x == 0 ? 2 : 0;
    int has_neg_part = 0;
    if (k == 1) { const char *q; fmt_part(f, 1, &q); has_neg_part = q != f->data; }
    int pn = fmt_part(f, k, &p);
    double v = x < 0 ? -x : x;
    int ipl = 0, fpl = 0, fmin = 0, imin = 0, dec = 0, thou = 0, pct = 0, expo = 0, eneg = 0, epl = 0;
    for (int i = 0; i < pn; i++) {
        char c = p[i];
        if (c == 1) { i++; continue; }
        if (c == 'E' || c == 'e') { expo = 1; eneg = c == 'e'; continue; }
        if (c == 'D' || c == 'd' || c == 'l') {
            if (expo) epl++;
            else if (dec) { fpl++; if (c == 'D') fmin = fpl; }
            else { ipl++; if (c == 'D') imin++; }
        } else if (c == '.') dec = 1;
        else if (c == ',') thou = 1;
        else if (c == '%') pct = 1;
    }
    if (pct) v *= 100;
    int e10 = 0;
    if (expo && v != 0) {
        while (v >= pow(10, ipl ? ipl : 1)) { v /= 10; e10++; }
        while (v < pow(10, (ipl ? ipl : 1) - 1)) { v *= 10; e10--; }
    }
    char num[128];
    int nn = snprintf(num, sizeof num, "%.*f", fpl, v);
    if (nn <= 0 || nn >= (int)sizeof num) return fFormatOverflow;
    char *dp = strchr(num, '.');
    int ilen = dp ? (int)(dp - num) : nn;
    if (ilen > ipl && ipl > 0) return fFormatOverflow;
    /* algarismos inteiros com zeros à esquerda até imin */
    char idig[64];
    int il = 0;
    if (!(ilen == 1 && num[0] == '0' && imin == 0)) for (int i = 0; i < ilen && il < 63; i++) idig[il++] = num[i];
    while (il < imin && il < 63) { memmove(idig + 1, idig, (size_t)il); idig[0] = '0'; il++; }
    char fdig[64];
    int fl = 0;
    if (dp) for (const char *q = dp + 1; *q && fl < 63; q++) fdig[fl++] = *q;
    while (fl > fmin && fdig[fl - 1] == '0') fl--;                     /* '#' depois da vírgula some quando é zero */
    char decc = part_ch(pt, tokDecPoint), thc = part_ch(pt, tokThousands);
    char r[300];
    int o = 0;
    if (k == 1 && !has_neg_part) r[o++] = part_ch(pt, tokMinusSign);
    int int_done = 0, frac_done = 0;
    for (int i = 0; i < pn && o < 250; i++) {
        char c = p[i];
        if (c == 1) { r[o++] = p[++i]; continue; }
        if (c == 'E' || c == 'e') {
            r[o++] = part_ch(pt, tokEPlus);
            if (e10 < 0) r[o++] = '-'; else if (!eneg) r[o++] = '+';
            char eb[16];
            int en = snprintf(eb, sizeof eb, "%0*d", epl ? epl : 1, e10 < 0 ? -e10 : e10);
            for (int j = 0; j < en && o < 250; j++) r[o++] = eb[j];
            while (i + 1 < pn && (p[i + 1] == 'D' || p[i + 1] == 'd' || p[i + 1] == 'l')) i++;
            continue;
        }
        if (c == 'D' || c == 'd' || c == 'l' || c == ',') {
            if (!dec_seen_before(p, i)) {
                if (!int_done) {
                    for (int j = 0; j < il && o < 250; j++) {
                        r[o++] = idig[j];
                        int left = il - j - 1;
                        if (thou && left > 0 && left % 3 == 0) r[o++] = thc;
                    }
                    int_done = 1;
                }
            } else if (!frac_done) {
                for (int j = 0; j < fl && o < 250; j++) r[o++] = fdig[j];
                frac_done = 1;
            }
            continue;
        }
        if (c == '.') { if (fl || fmin) r[o++] = decc; continue; }
        if (c == '%') { r[o++] = part_ch(pt, tokPercent); continue; }
        r[o++] = c;
    }
    if (!int_done && il) for (int j = 0; j < il && o < 250; j++) r[o++] = idig[j];
    if (o > 255) return fFormatOverflow;
    out[0] = (u8)o;
    memcpy(out + 1, r, (size_t)o);
    return fFormatOK;
}
/* extended80 só existe no 32 bits do Mac, mas o símbolo é exportado: lê o valor pela conversão de cs_fixmath.c */
FormatStatus ExtendedToString(const void *x, const NumFormatString *myCanonical, const NumberParts *partsTable, u8 *outString) {
    if (!x || !myCanonical || !outString) return fBadPartsTable;
    return fmt_number(x80tod(x), myCanonical, partsTable, outString);
}
/* texto -> número: tira os literais e os separadores de milhar do formato, aceita o decimal e o sinal das partes */
FormatStatus StringToExtended(ConstStr255Param source, const NumFormatString *myCanonical, const NumberParts *partsTable, void *x) {
    if (!source || !x) return fBadPartsTable;
    char decc = part_ch(partsTable, tokDecPoint), thc = part_ch(partsTable, tokThousands);
    char minus = part_ch(partsTable, tokMinusSign), plus = part_ch(partsTable, tokPlusSign), pc = part_ch(partsTable, tokPercent);
    char b[300];
    int o = 0, neg = 0, pct = 0, spurious = 0, digits = 0, n = source[0];
    const char *np = 0;
    int nlen = myCanonical ? fmt_part(myCanonical, 1, &np) : 0;
    int has_neg = myCanonical && np != myCanonical->data;
    for (int i = 1; i <= n; i++) {
        u8 c = source[i];
        if (c >= '0' && c <= '9') { b[o++] = (char)c; digits = 1; }
        else if (c == (u8)decc) b[o++] = '.';
        else if (c == (u8)thc || c == ' ') { }
        else if (c == (u8)minus || c == '(') neg = 1;
        else if (c == (u8)plus || c == ')') { }
        else if (c == (u8)pc) pct = 1;
        else if ((c == 'E' || c == 'e') && digits) {
            b[o++] = 'e';
            if (i + 1 <= n && (source[i + 1] == '+' || source[i + 1] == '-')) b[o++] = (char)source[++i];
        } else {
            /* literal da parte negativa (ex.: "CR") marca número negativo; outros literais do formato são aceitos */
            int lit = 0;
            for (int j = 0; has_neg && j < nlen; j++) { if (np[j] == 1 && j + 1 < nlen && (u8)np[j + 1] == c) { lit = 1; neg = 1; } if (np[j] == 1) j++; }
            if (!lit && myCanonical) for (int j = 0; j < myCanonical->fLength; j++) {
                if (myCanonical->data[j] == 1 && j + 1 < myCanonical->fLength && (u8)myCanonical->data[j + 1] == c) { lit = 1; break; }
                if (myCanonical->data[j] == 1) j++;
            }
            if (!lit) spurious = 1;
        }
        if (o > 290) break;
    }
    b[o] = 0;
    double v = o ? strtod(b, 0) : 0;
    if (pct) v /= 100;
    if (neg) v = -v;
    dtox80(&v, x);
    if (!digits) return fFormStrIsNAN;
    return spurious ? fSpuriousChars : fFormatOK;
}

/* ======================================================================== Script Manager */
enum { smRoman = 0, smJapanese = 1, smTradChinese = 2, smKorean = 3, smSimpChinese = 25 };
static short g_sysdir;                                                 /* 0 = esquerda para a direita, -1 = direita para a esquerda */
short GetSysDirection(void) { return g_sysdir; }
void SetSysDirection(short value) { g_sysdir = value; }
short IntlScript(void) { return (short)GetScriptManagerVariable(18 /* smSysScript */); }
short FontScript(void) { return IntlScript(); }
/* fontes 0x4000..0xBFFF são dos scripts não romanos (512 números por script, a partir do 1) */
short FontToScript(short fontNumber) {
    u16 f = (u16)fontNumber;
    if (f >= 0x4000 && f < 0xC000) return (short)((f - 0x4000) / 512 + 1);
    return smRoman;
}
/* 1 se c é byte inicial de um caractere de 2 bytes no script */
static int lead_byte(u8 c, ScriptCode s) {
    switch (s) {
    case smJapanese: return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);   /* Shift-JIS */
    case smTradChinese: return c >= 0x81 && c <= 0xFE;                               /* Big5 */
    case smKorean: case smSimpChinese: return c >= 0xA1 && c <= 0xFE;                /* EUC-KR, EUC-CN */
    default: return 0;
    }
}
short CharacterByteType(Ptr textBuf, short textOffset, ScriptCode script) {
    if (!textBuf || textOffset < 0) return 0;
    if (script < 0) script = IntlScript();
    if (script != smJapanese && script != smTradChinese && script != smKorean && script != smSimpChinese) return 0;
    const u8 *t = (const u8 *)textBuf;
    int i = 0;
    while (i < textOffset) i += lead_byte(t[i], script) ? 2 : 1;          /* anda desde o começo do texto */
    if (i > textOffset) return 1;                                           /* smLastByte */
    return lead_byte(t[i], script) ? -1 : 0;                                /* smFirstByte ou smSingleByte */
}
Boolean FillParseTable(char *table, ScriptCode script) {
    if (!table) return 0;
    if (script < 0) script = IntlScript();
    for (int i = 0; i < 256; i++) table[i] = (char)lead_byte((u8)i, script);
    return 1;
}
short CharacterType(Ptr textBuf, short textOffset, ScriptCode script) {
    if (!textBuf || textOffset < 0) return 0;
    (void)script;
    u8 c = ((const u8 *)textBuf)[textOffset];
    tabs();
    if (c < 0x80 && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))
        return (short)(0x0001 | (c <= 'Z' ? 0x4000 : 0));                  /* smCharAscii (+ smCharUpper) */
    if (c >= 0x80 && is_letter(c)) return (short)(0x0007 | (g_upper[c] == c && g_lower[c] != c ? 0x4000 : 0));   /* smCharEuro */
    if (c >= '0' && c <= '9') return 0x0100;                                /* smCharPunct | smPunctNumber */
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0xCA) return 0x0300;   /* smPunctBlank */
    if (c == '$' || c == '+' || c == '<' || c == '=' || c == '>' || c == '^' || c == '`' || c == '|' || c == '~' ||
        (c >= 0xA0 && c <= 0xA9) || c == 0xAD || c == 0xB0 || c == 0xB1 || c == 0xB2 || c == 0xB3 || c == 0xB4 || c == 0xD6)
        return 0x0200;                                                       /* smPunctSymbol */
    return 0x0000;                                                           /* smPunctNormal */
}
/* troca de caixa (smTransUpper/Lower) e passagem para ASCII (tira acentos) no script romano */
OSErr TransliterateText(Handle srcHandle, Handle dstHandle, short target, long srcMask, ScriptCode script) {
    (void)srcMask;
    if (!srcHandle || !dstHandle) return -50;
    if (script < 0) script = IntlScript();
    if (script != smRoman) return -50;
    int kind = target & 0xff;
    if (kind != 0 && kind != 1 && kind != 2 && kind != 0xFE && kind != 0xFF) return -50;   /* sem kana/hangul no romano */
    long n = GetHandleSize(srcHandle);
    SetHandleSize(dstHandle, n);
    OSErr e = MemError();
    if (e) return e;
    tabs();
    for (long i = 0; i < n; i++) {
        u8 c = (u8)(*srcHandle)[i];
        if (kind == 0 || kind == 2) c = g_base[c] < 0x80 ? g_base[c] : c;
        if (target & 0x8000) c = g_upper[c];
        else if (target & 0x4000) c = g_lower[c];
        (*dstHandle)[i] = (char)c;
    }
    return 0;
}

/* ---- variáveis por script */
static long g_svar[64];                                                /* sobreposições de SetScriptVariable (romano) */
static u64 g_svar_set;
long GetScriptVariable(short script, short selector) {
    if (script < 0) script = IntlScript();
    if (script != smRoman) return selector == 4 ? 0 : 0;               /* script não instalado: tudo 0 (smScriptEnabled = 0) */
    if (selector >= 0 && selector < 128 && !(selector & 1) && (g_svar_set >> (selector / 2) & 1)) return g_svar[selector / 2];
    switch (selector) {
    case 0: return 0x0710;                                             /* smScriptVersion */
    case 4: return 0xFF;                                               /* smScriptEnabled */
    case 6: return 0;                                                  /* smScriptRight */
    case 12: return 0;                                                 /* smScriptSysFond: fonte do sistema */
    case 14: return 1;                                                 /* smScriptAppFond: fonte da aplicação */
    case 16: case 18: case 20: case 24: return 0;                      /* ids itl0/itl1/itl2/itl4 */
    case 28: {                                                         /* smScriptLang */
        const char *l = cx_locale_id();
        return l && !strncmp(l, "pt", 2) ? 8 : 0;
    }
    case 32: return 0;                                                 /* smScriptKeys: KCHR U.S. */
    case 78: return 4 << 16 | 9;                                       /* monoespaçada (Monaco 9) */
    case 80: case 86: return 1 << 16 | 12;                             /* preferida e da aplicação */
    case 82: return 1 << 16 | 9;
    case 84: return 0 << 16 | 12;                                      /* do sistema 12 */
    case 88: return 1 << 16 | 10;                                      /* Help */
    case 90: return 0x7F;                                              /* todos os estilos */
    case 92: return 0x02;                                              /* itálico para apelidos */
    default: return 0;
    }
}
OSErr SetScriptVariable(short script, short selector, long param) {
    if (script < 0) script = IntlScript();
    if (script != smRoman) return -2;                                  /* smBadScript */
    if (selector < 0 || selector >= 128 || (selector & 1)) return -1;  /* smBadVerb */
    g_svar[selector / 2] = param;
    g_svar_set |= 1ULL << (selector / 2);
    return 0;
}

/* ---- recursos internacionais, montados do idioma atual (pt_BR ou en_US, como o cx_locale_id) */
typedef struct {
    char decimalPt, thousSep, listSep, currSym1, currSym2, currSym3;
    u8 currFmt, dateOrder, shrtDateFmt;
    char dateSep;
    u8 timeCycle, timeFmt;
    char mornStr[4], eveStr[4];
    char timeSep, time1Suff, time2Suff, time3Suff, time4Suff, time5Suff, time6Suff, time7Suff, time8Suff;
    u8 metricSys;
    short intl0Vers;
} Intl0Rec;
typedef struct {
    u8 days[7][16], months[12][16];
    u8 suppressDay, lngDateFmt, dayLeading0, abbrLen;
    char st0[4], st1[4], st2[4], st3[4], st4[4];
    short intl1Vers;
    short localRtn[1];
} Intl1Rec;
static Handle g_itl[2];
static int pt_locale(void) { const char *l = cx_locale_id(); return l && !strncmp(l, "pt", 2); }
static void pset(u8 *d, const char *s) { size_t n = strlen(s); if (n > 15) n = 15; d[0] = (u8)n; memcpy(d + 1, s, n); }
static Handle build_itl0(void) {
    Handle h = NewHandleClear(sizeof(Intl0Rec));
    if (!h) return 0;
    Intl0Rec *r = (Intl0Rec *)*h;
    int pt = pt_locale();
    r->decimalPt = pt ? ',' : '.'; r->thousSep = pt ? '.' : ','; r->listSep = ';';
    r->currSym1 = pt ? 'R' : '$'; r->currSym2 = pt ? '$' : 0;
    r->currFmt = 16 | 64 | 128 | (pt ? 0 : 32);                        /* símbolo antes, zeros à esquerda e à direita */
    r->dateOrder = pt ? 1 : 0;                                          /* dmy / mdy */
    r->shrtDateFmt = pt ? (32 | 64 | 128) : 128;
    r->dateSep = '/';
    r->timeCycle = pt ? 0 : 255;                                        /* 24 h / 12 h */
    r->timeFmt = 32 | 64 | (pt ? 128 : 0);
    if (!pt) { memcpy(r->mornStr, " AM", 3); memcpy(r->eveStr, " PM", 3); }
    r->timeSep = ':';
    r->metricSys = pt ? 255 : 0;
    r->intl0Vers = (short)((pt ? 71 : 0) << 8 | 1);
    return h;
}
static Handle build_itl1(void) {
    Handle h = NewHandleClear(sizeof(Intl1Rec));
    if (!h) return 0;
    Intl1Rec *r = (Intl1Rec *)*h;
    static const char *const dpt[7] = {"Domingo", "Segunda-feira", "Ter\x8d" "a-feira", "Quarta-feira", "Quinta-feira", "Sexta-feira", "S\x87" "bado"};
    static const char *const mpt[12] = {"janeiro", "fevereiro", "mar\x8d" "o", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"};
    static const char *const den[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *const men[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    int pt = pt_locale();
    for (int i = 0; i < 7; i++) pset(r->days[i], pt ? dpt[i] : den[i]);
    for (int i = 0; i < 12; i++) pset(r->months[i], pt ? mpt[i] : men[i]);
    r->suppressDay = 0;
    r->lngDateFmt = pt ? (1 << 6 | 0 << 4 | 2 << 2 | 3) : (1 << 6 | 2 << 4 | 0 << 2 | 3);   /* semana, dia/mês, mês/dia, ano */
    r->dayLeading0 = 0;
    r->abbrLen = 3;
    memcpy(r->st1, ", ", 2);
    if (pt) { memcpy(r->st2, " de ", 4); memcpy(r->st3, " de ", 4); }
    else { memcpy(r->st2, " ", 1); memcpy(r->st3, ", ", 2); }
    r->intl1Vers = (short)((pt ? 71 : 0) << 8 | 1);
    return h;
}
/* 0 = itl0, 1 = itl1; os outros (itl2 ordenação, itl4 tokens) não existem como recurso no mOS: NULL, como sem o recurso */
Handle GetIntlResource(short theID) {
    if (theID < 0 || theID > 1) return 0;
    if (!g_itl[theID]) g_itl[theID] = theID ? build_itl1() : build_itl0();
    return g_itl[theID];
}
void ClearIntlResourceCache(void) {
    for (int i = 0; i < 2; i++) if (g_itl[i]) { DisposeHandle(g_itl[i]); g_itl[i] = 0; }
}
/* tabelas de itl2/itl4 (quebra de palavra, partes de número...): o romano do mOS não as tem em recurso */
void GetIntlResourceTable(ScriptCode script, short tableCode, Handle *itlHandle, long *offset, long *length) {
    (void)script; (void)tableCode;
    if (itlHandle) *itlHandle = 0;
    if (offset) *offset = 0;
    if (length) *length = 0;
}

/* ---- IntlTokenize: divide o texto em tokens do script romano */
typedef struct { short theToken; Ptr position; long length; u8 *stringPosition; } TokenRec;
typedef struct {
    Ptr source; long sourceLength; Ptr tokenList; long tokenLength, tokenCount; Ptr stringList; long stringLength, stringCount;
    Boolean doString, doAppend, doAlphanumeric, doNest;
    short leftDelims[2], rightDelims[2], leftComment[4], rightComment[4], escapeCode, decimalCode;
    Handle itlResource;
    long reserved[8];
} TokenBlock;
static short punct_token(u8 c) {
    switch (c) {
    case '(': return 16; case ')': return 17; case '[': return 18; case ']': return 19; case '{': return 20; case '}': return 21;
    case 0xC7: return 22; case 0xC8: return 23; case '+': return 24; case '-': return 25; case '*': return 26; case 0xD6: return 27;
    case 0xB1: return 28; case '/': return 29; case '\\': return 30; case '<': return 31; case '>': return 32; case '=': return 33;
    case 0xB2: return 35; case 0xB3: return 37; case 0xAD: return 40; case '!': return 43; case '~': return 44; case ',': return 45;
    case '.': return 46; case 0xD2: return 47; case 0xD3: return 48; case 0xD4: return 49; case 0xD5: return 50; case '"': return 51;
    case '\'': return 52; case ';': return 53; case '%': return 54; case '^': return 55; case '_': return 56; case '&': return 57;
    case '@': return 58; case '|': return 59; case '?': return 60; case 0xB9: return 61; case 0xC3: return 62; case 0xB7: return 63;
    case 0xBA: return 64; case 0xB5: return 65; case 0xB8: return 66; case 0xB0: return 67; case ':': return 68; case '#': return 69;
    case '$': return 70; case 0xCA: return 71; case 0xDA: return 72; case 0xDB: return 73; case 0xDC: return 74; case 0xDD: return 75;
    case 0xE4: return 76; case 0xC9: return 77; case 0xE1: return 78;
    default: return 0;
    }
}
static int tok_is(const TokenBlock *b, const short *list, int n, short t) { for (int i = 0; i < n; i++) if (list[i] && list[i] == t) return 1; return 0; }
signed char IntlTokenize(TokenBlock *b) {
    if (!b || !b->tokenList || (b->sourceLength && !b->source)) return 5;   /* crash */
    if (!b->doAppend) { b->tokenCount = 0; b->stringCount = 0; }
    TokenRec *out = (TokenRec *)b->tokenList;
    const u8 *s = (const u8 *)b->source;
    long n = b->sourceLength, i = 0;
    int depth = 0;
    tabs();
    while (i < n) {
        long st = i;
        short t;
        u8 c = s[i];
        if (c == ' ' || c == '\t' || c == 0xCA) { while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == 0xCA)) i++; t = 1; }
        else if (c == '\r' || c == '\n') { i++; if (c == '\r' && i < n && s[i] == '\n') i++; t = 6; }
        else if (c >= '0' && c <= '9') {
            while (i < n && s[i] >= '0' && s[i] <= '9') i++;
            t = 5;
            u8 dch = b->decimalCode == 46 ? '.' : b->decimalCode == 45 ? ',' : 0;
            if (dch && i + 1 < n && s[i] == dch && s[i + 1] >= '0' && s[i + 1] <= '9') {
                i++;
                while (i < n && s[i] >= '0' && s[i] <= '9') i++;
                t = 12;                                                     /* tokenRealNum */
            }
            if (b->doAlphanumeric && i < n && is_letter(s[i])) { while (i < n && (is_letter(s[i]) || (s[i] >= '0' && s[i] <= '9'))) i++; t = 4; }
        } else if (is_letter(c)) {
            while (i < n && (is_letter(s[i]) || (b->doAlphanumeric && s[i] >= '0' && s[i] <= '9'))) i++;
            t = 4;
        } else {
            t = punct_token(c);
            i++;
            /* operadores de 2 caracteres */
            if (i < n) {
                u8 d = s[i];
                short t2 = 0;
                if (c == '<' && d == '=') t2 = 34; else if (c == '>' && d == '=') t2 = 36; else if (c == ':' && d == '=') t2 = 39;
                else if (c == '<' && d == '>') t2 = 41; else if (c == '!' && d == '=') t2 = 42;
                if (t2) { t = t2; i++; }
            }
            if (t && tok_is(b, b->escapeCode ? &b->escapeCode : 0, b->escapeCode ? 1 : 0, t) && i < n) { t = 10; i++; }
            else if (t && tok_is(b, b->leftComment, 4, t)) { t = 7; depth++; }
            else if (t && tok_is(b, b->rightComment, 4, t)) { if (!depth) return 4; t = 8; depth--; }   /* badEnding */
            else if (t && tok_is(b, b->leftDelims, 2, t)) {
                /* literal até o delimitador de fechamento */
                if (b->tokenCount >= b->tokenLength) return 1;
                out[b->tokenCount++] = (TokenRec){2, (Ptr)(s + st), i - st, 0};
                long ls = i;
                while (i < n && !tok_is(b, b->rightDelims, 2, punct_token(s[i]))) i++;
                if (i >= n) return 3;                                       /* badDelim */
                if (b->tokenCount >= b->tokenLength) return 1;
                out[b->tokenCount++] = (TokenRec){9, (Ptr)(s + ls), i - ls, 0};
                st = i; i++; t = 3;
            }
        }
        if (b->tokenCount >= b->tokenLength) return 1;                       /* tokenOverflow */
        TokenRec *r = &out[b->tokenCount++];
        r->theToken = t;
        r->position = (Ptr)(s + st);
        r->length = i - st;
        r->stringPosition = 0;
        if (b->doString && b->stringList) {
            long need = r->length + 2;                                       /* Pascal + par de alinhamento */
            if (b->stringCount + need > b->stringLength) return 2;          /* stringOverflow */
            u8 *sp = (u8 *)b->stringList + b->stringCount;
            sp[0] = (u8)(r->length > 255 ? 255 : r->length);
            memcpy(sp + 1, s + st, sp[0]);
            r->stringPosition = sp;
            b->stringCount += (sp[0] + 2) & ~1L;
        }
    }
    if (depth && !b->doNest) return 4;
    return 0;                                                                 /* tokenOK */
}

/* ======================================================================== LowMem (fontes, boot, IntlSpec) */
static short g_apfont = 1, g_sysfontsize = 12, g_sysfontfam = 0, g_bootdrive = -100;
static Ptr g_intlspec;
short LMGetApFontID(void) { return g_apfont; }
void LMSetApFontID(short value) { g_apfont = value; }
short LMGetSysFontSize(void) { return g_sysfontsize; }
void LMSetSysFontSize(short value) { g_sysfontsize = value; }
void LMSetSysFontFam(short value) { g_sysfontfam = value; }
short LMGetSysFontFam(void) { return g_sysfontfam; }
/* as versões NoInit (SPI do CarbonCore) leem o mesmo valor sem inicializar o Script Manager */
short LMGetSysFontFamNoInit(void) { return g_sysfontfam; }
short LMGetApFontIDNoInit(void) { return g_apfont; }
short LMGetBootDrive(void) { return g_bootdrive; }
void LMSetBootDrive(short value) { g_bootdrive = value; }
Ptr LMGetIntlSpec(void) { return g_intlspec; }
void LMSetIntlSpec(Ptr value) { g_intlspec = value; }
