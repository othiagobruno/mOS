/*
 * mOS libSystem — o resto utilitário do libcups: cupsEncodeOption(s)(2) com a tabela de opções do CUPS, as
 * conversões de charset (cups/transcode.h) sobre os conversores do CFString, cupsLangEncoding/Flush, cupsHash*
 * (MD5, SHA-1 e SHA-2, incluindo SHA-512/224 e /256), cupsNotify*, o User-Agent e cupsGetPassword2.
 * Os casos de borda (arredondamentos, truncamento, o que vira '?') foram medidos no libcups do macOS.
 */
#include "cups_onda13.h"

#include "cups_onda13_opcoes.inc"

#define N_OPCOES ((int)(sizeof cups13_opcoes / sizeof cups13_opcoes[0]))

/* ---------------------------------------------------------------- cupsEncodeOption */
static int achar_opcao(const char *nome) {
    for (int i = 0; i < N_OPCOES; i++) if (!strcmp(cups13_opcoes[i].nome, nome)) return i;
    return -1;
}
static int igual_ci(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return 0;
    }
    return *a == *b;
}
static int termina_com(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && !strcmp(s + a - b, suf);
}

/* divide em valores pelas vírgulas fora de chaves; a barra invertida escapa o próximo caractere */
static int divide(const char *v, char ***out, int chaves) {
    int cap = 4, n = 0, prof = 0;
    char **r = malloc(sizeof(char *) * (size_t)cap);
    size_t L = strlen(v);
    char *b = malloc(L + 1), *w = b;
    if (!r || !b) { free(r); free(b); return 0; }
    for (const char *p = v;; p++) {
        if (*p == '\\' && p[1] && !chaves) { *w++ = *++p; continue; }
        if (chaves && *p == '\\' && p[1]) { *w++ = *p++; *w++ = *p; continue; }
        if (chaves && *p == '{') prof++;
        if (chaves && *p == '}') prof--;
        if (!*p || (*p == ',' && prof <= 0)) {
            *w = 0;
            if (n == cap) { cap *= 2; char **t = realloc(r, sizeof(char *) * (size_t)cap); if (!t) break; r = t; }
            r[n++] = strdup(b);
            w = b;
            if (!*p) break;
            continue;
        }
        *w++ = *p;
    }
    free(b);
    *out = r;
    return n;
}
static void libera_lista(char **l, int n) { for (int i = 0; i < n; i++) free(l[i]); free(l); }

/* "{a=1 b="x y" c={...}}": nome=valor separados por espaço, aspas e barras retiradas, chaves aninhadas */
typedef struct { char *nome, *valor; } cups13_par_opc;
static int compara_par(const void *a, const void *b) {
    return strcmp(((const cups13_par_opc *)a)->nome, ((const cups13_par_opc *)b)->nome);
}
static void ordena_pares(cups13_par_opc *v, int n) {
    for (int i = 1; i < n; i++) {
        cups13_par_opc t = v[i];
        int j = i - 1;
        while (j >= 0 && compara_par(&v[j], &t) > 0) { v[j + 1] = v[j]; j--; }
        v[j + 1] = t;
    }
}
static int pares_colecao(const char *s, cups13_par_opc **out) {
    int cap = 8, n = 0;
    cups13_par_opc *r = malloc(sizeof *r * (size_t)cap);
    if (!r) return 0;
    size_t L = strlen(s);
    if (*s == '{') { s++; L--; }
    if (L && s[L - 1] == '}') L--;
    char *b = malloc(L + 1);
    if (!b) { free(r); return 0; }
    const char *p = s, *fim = s + L;
    while (p < fim) {
        while (p < fim && (*p == ' ' || *p == '\t' || *p == '\n')) p++;
        if (p >= fim) break;
        const char *ni = p;
        while (p < fim && *p != '=' && *p != ' ' && *p != '\t') p++;
        char *nome = malloc((size_t)(p - ni) + 1);
        if (!nome) break;
        memcpy(nome, ni, (size_t)(p - ni)); nome[p - ni] = 0;
        char *w = b;
        int tem = 0;
        if (p < fim && *p == '=') {
            tem = 1;
            p++;
            int prof = 0;
            char aspa = 0;
            while (p < fim) {
                char c = *p;
                if (!aspa && !prof && (c == ' ' || c == '\t' || c == '\n')) break;
                if (c == '\\' && p + 1 < fim) { if (prof) *w++ = c; *w++ = p[1]; p += 2; continue; }
                if (!prof && !aspa && (c == '"' || c == '\'')) { aspa = c; p++; continue; }
                if (aspa && c == aspa) { aspa = 0; p++; continue; }
                if (!aspa && c == '{') prof++;
                if (!aspa && c == '}') prof--;
                *w++ = c;
                p++;
            }
        }
        *w = 0;
        if (n == cap) { cap *= 2; cups13_par_opc *t = realloc(r, sizeof *r * (size_t)cap); if (!t) { free(nome); break; } r = t; }
        r[n].nome = nome;
        r[n].valor = strdup(tem ? b : "true");
        n++;
    }
    free(b);
    *out = r;
    return n;
}
static ipp_t *colecao_de(const char *s) {
    ipp_t *c = ippNew();
    if (!c) return 0;
    cups13_par_opc *v = 0;
    int n = pares_colecao(s, &v);
    ordena_pares(v, n);
    for (int i = 0; i < n; i++) {
        if (*v[i].nome) cupsEncodeOption(c, IPP_TAG_JOB, v[i].nome, v[i].valor);
        free(v[i].nome); free(v[i].valor);
    }
    free(v);
    return c;
}

static void le_faixa(const char *s, int *lo, int *hi) {
    char *f;
    if (*s == '-') { *lo = 1; *hi = (int)strtol(s + 1, 0, 10); return; }
    *lo = (int)strtol(s, &f, 10);
    if (*f == '-') *hi = f[1] ? (int)strtol(f + 1, 0, 10) : 0x7fffffff;
    else *hi = *lo;
}

ipp_attribute_t *cupsEncodeOption(ipp_t *ipp, ipp_tag_t grupo, const char *nome, const char *valor) {
    if (!ipp || !nome || !valor) return 0;
    int k = achar_opcao(nome);
    ipp_tag_t tipo = k >= 0 ? cups13_opcoes[k].tipo : IPP_TAG_NAME;
    int multi = k >= 0 ? cups13_opcoes[k].multi : 0;
    if (k < 0 && *valor == '{') { tipo = IPP_TAG_BEGIN_COLLECTION; multi = 1; }
    /* opção desconhecida com true/false (sem caixa) vira boolean, como medido no libcups */
    if (k < 0 && (igual_ci(valor, "true") || igual_ci(valor, "false"))) tipo = IPP_TAG_BOOLEAN;
    char **v = 0;
    int n;
    if (multi) n = divide(valor, &v, tipo == IPP_TAG_BEGIN_COLLECTION);
    else { v = malloc(sizeof(char *)); if (!v) return 0; v[0] = strdup(valor); n = 1; }
    if (n < 1) { libera_lista(v, n); return 0; }
    if (tipo == IPP_TAG_BOOLEAN && !igual_ci(v[0], "true") && !igual_ci(v[0], "false")) tipo = IPP_TAG_NAME;
    ipp_attribute_t *a = 0;
    switch (tipo) {
    case IPP_TAG_INTEGER: case IPP_TAG_ENUM: {
        int *x = malloc(sizeof(int) * (size_t)n);
        if (!x) break;
        for (int i = 0; i < n; i++) x[i] = (int)strtol(v[i], 0, 10);
        a = ippAddIntegers(ipp, grupo, tipo, nome, n, x);
        free(x);
        break;
    }
    case IPP_TAG_BOOLEAN: {
        char *x = malloc((size_t)n);
        if (!x) break;
        for (int i = 0; i < n; i++) x[i] = (char)igual_ci(v[i], "true");
        a = ippAddBooleans(ipp, grupo, nome, n, x);
        free(x);
        break;
    }
    case IPP_TAG_RANGE: {
        int *lo = malloc(sizeof(int) * (size_t)n), *hi = malloc(sizeof(int) * (size_t)n);
        if (lo && hi) {
            for (int i = 0; i < n; i++) le_faixa(v[i], &lo[i], &hi[i]);
            a = ippAddRanges(ipp, grupo, nome, n, lo, hi);
        }
        free(lo); free(hi);
        break;
    }
    case IPP_TAG_RESOLUTION: {
        int *x = malloc(sizeof(int) * (size_t)n), *y = malloc(sizeof(int) * (size_t)n);
        ipp_res_t u = IPP_RES_PER_INCH;
        int valido = 1;
        if (x && y) {
            for (int i = 0; i < n; i++) {
                char *f;
                x[i] = (int)strtol(v[i], &f, 10);
                if (*f == 'x') y[i] = (int)strtol(f + 1, &f, 10); else y[i] = x[i];
                if (!strcmp(f, "dpc") || !strcmp(f, "dpcm")) u = IPP_RES_PER_CM;
                if (x[i] <= 0 || y[i] <= 0) valido = 0;
            }
            /* resolução inválida: o CUPS deixa os valores zerados */
            a = ippAddResolutions(ipp, grupo, nome, n, u, valido ? x : 0, valido ? y : 0);
        }
        free(x); free(y);
        break;
    }
    case IPP_TAG_STRING:
        a = ippAddOctetString(ipp, grupo, nome, v[0], (int)strlen(v[0]));
        break;
    case IPP_TAG_DATE: {
        ipp_uchar_t d[11];
        memset(d, 0, sizeof d);
        a = ippAddDate(ipp, grupo, nome, d);
        break;
    }
    case IPP_TAG_BEGIN_COLLECTION: {
        ipp_t **c = malloc(sizeof(ipp_t *) * (size_t)n);
        if (!c) break;
        for (int i = 0; i < n; i++) c[i] = colecao_de(v[i]);
        a = ippAddCollections(ipp, grupo, nome, n, (const ipp_t **)c);
        for (int i = 0; i < n; i++) ippDelete(c[i]);
        free(c);
        break;
    }
    default:
        a = ippAddStrings(ipp, grupo, tipo, nome, n, 0, (const char *const *)v);
        break;
    }
    libera_lista(v, n);
    return a;
}

static unsigned bit_grupo(ipp_tag_t g) {
    switch (g) {
    case IPP_TAG_ZERO: case IPP_TAG_OPERATION: return 1;
    case IPP_TAG_JOB: return 2;
    case IPP_TAG_SUBSCRIPTION: return 4;
    case IPP_TAG_PRINTER: return 8;
    case IPP_TAG_DOCUMENT: return 16;
    default: return 0;
    }
}
void cupsEncodeOptions2(ipp_t *ipp, int n, cups_option_t *o, ipp_tag_t grupo) {
    if (!ipp || n < 1 || !o) return;
    unsigned b = bit_grupo(grupo);
    for (int i = 0; i < n; i++) {
        const char *nome = o[i].name;
        if (!nome || !*nome || !strcmp(nome, "raw") || !strcmp(nome, "document-format")) continue;
        int k = achar_opcao(nome);
        unsigned gs = k >= 0 ? cups13_opcoes[k].grupos
                             : (termina_com(nome, "-default") || termina_com(nome, "-supported")) ? 8u : (2u | 16u);
        if (!(gs & b)) continue;
        cupsEncodeOption(ipp, grupo, nome, o[i].value ? o[i].value : "");
    }
}
void cupsEncodeOptions(ipp_t *ipp, int n, cups_option_t *o) {
    cupsEncodeOptions2(ipp, n, o, IPP_TAG_OPERATION);
    cupsEncodeOptions2(ipp, n, o, IPP_TAG_JOB);
    cupsEncodeOptions2(ipp, n, o, IPP_TAG_SUBSCRIPTION);
}

/* ---------------------------------------------------------------- idioma */
static const char *const cups13_nomes_cod[] = {
    "us-ascii", "iso-8859-1", "iso-8859-2", "iso-8859-3", "iso-8859-4", "iso-8859-5", "iso-8859-6", "iso-8859-7",
    "iso-8859-8", "iso-8859-9", "iso-8859-10", "utf-8", "iso-8859-13", "iso-8859-14", "iso-8859-15", "cp874",
    "cp1250", "cp1251", "cp1252", "cp1253", "cp1254", "cp1255", "cp1256", "cp1257", "cp1258", "koi8-r", "koi8-u",
    "iso-8859-11", "iso-8859-16", "mac"};
static const char *const cups13_nomes_dbcs[] = {"cp932", "cp936", "cp949", "cp950", "cp1361"};
static const char *const cups13_nomes_vbcs[] = {"euc-cn", "euc-jp", "euc-kr", "euc-tw", "shift_jisx0213"};
const char *cupsLangEncoding(cups_lang_t *l) {
    if (!l) return "us-ascii";
    int e = (int)l->encoding;
    if (e >= 0 && e <= CUPS_MAC_ROMAN) return cups13_nomes_cod[e];
    if (e > CUPS_MAC_ROMAN && e <= CUPS_ENCODING_SBCS_END) return "unknown";
    if (e >= CUPS_WINDOWS_932 && e <= CUPS_WINDOWS_1361) return cups13_nomes_dbcs[e - CUPS_WINDOWS_932];
    if (e > CUPS_WINDOWS_1361 && e <= CUPS_ENCODING_DBCS_END) return "unknown";
    if (e >= CUPS_EUC_CN && e <= CUPS_JIS_X0213) return cups13_nomes_vbcs[e - CUPS_EUC_CN];
    return "us-ascii";
}
/* os idiomas do cupsLangGet não são guardados em cache aqui (cada um é estático), então não há o que soltar */
void cupsLangFlush(void) {}

/* ---------------------------------------------------------------- transcode */
typedef void *cups13_cfstr;
cups13_cfstr CFStringCreateWithBytes(void *alloc, const unsigned char *b, long n, unsigned enc, unsigned char ext);
long CFStringGetBytes(cups13_cfstr s, long loc, long len, unsigned enc, unsigned char perda, unsigned char ext,
                      unsigned char *buf, long max, long *usado);
long CFStringGetLength(cups13_cfstr s);
void CFRelease(const void *o);

#define CF_UTF8 0x08000100u
/* cups_encoding_t -> CFStringEncoding; 0xffffffff = sem conversor (copia como o CUPS faz com o desconhecido) */
static unsigned cf_da_codificacao(int e) {
    if (e >= CUPS_ISO8859_1 && e <= CUPS_ISO8859_10) return 0x0201u + (unsigned)(e - CUPS_ISO8859_1);
    switch (e) {
    case CUPS_ISO8859_13: return 0x020D; case CUPS_ISO8859_14: return 0x020E; case CUPS_ISO8859_15: return 0x020F;
    case CUPS_ISO8859_16: return 0x0210; case CUPS_ISO8859_11: return 0x020B; case CUPS_WINDOWS_874: return 0x041D;
    case CUPS_WINDOWS_1250: return 0x0501; case CUPS_WINDOWS_1251: return 0x0502; case CUPS_WINDOWS_1252: return 0x0500;
    case CUPS_WINDOWS_1253: return 0x0503; case CUPS_WINDOWS_1254: return 0x0504; case CUPS_WINDOWS_1255: return 0x0505;
    case CUPS_WINDOWS_1256: return 0x0506; case CUPS_WINDOWS_1257: return 0x0507; case CUPS_WINDOWS_1258: return 0x0508;
    case CUPS_KOI8_R: return 0x0A02; case CUPS_KOI8_U: return 0x0A08; case CUPS_MAC_ROMAN: return 0;
    case CUPS_WINDOWS_932: return 0x0420; case CUPS_WINDOWS_936: return 0x0421; case CUPS_WINDOWS_949: return 0x0422;
    case CUPS_WINDOWS_950: return 0x0423; case CUPS_WINDOWS_1361: return 0x0510;
    case CUPS_EUC_CN: return 0x0930; case CUPS_EUC_JP: return 0x0920; case CUPS_EUC_KR: return 0x0940;
    case CUPS_EUC_TW: return 0x0931; case CUPS_JIS_X0213: return 0x0628;
    default: return 0xffffffffu;
    }
}
static int copia_limitada(char *d, const char *s, int max) {
    int i = 0;
    for (; s[i] && i < max - 1; i++) d[i] = s[i];
    d[i] = 0;
    return i;
}
/* converte até o primeiro caractere que não tem representação no destino (como o iconv do macOS) */
static int converte_cf(unsigned char *d, int max, const unsigned char *s, unsigned de, unsigned para) {
    cups13_cfstr str = CFStringCreateWithBytes(0, s, (long)strlen((const char *)s), de, 0);
    if (!str) { *d = 0; return -1; }
    long n = CFStringGetLength(str), usado = 0;
    long k = CFStringGetBytes(str, 0, n, para, 0, 0, d, max - 1, &usado);
    (void)k;
    CFRelease(str);
    if (usado < 0) usado = 0;
    if (usado > max - 1) usado = max - 1;
    d[usado] = 0;
    return (int)usado;
}
int cupsCharsetToUTF8(cups_utf8_t *d, const char *s, const int max, const cups_encoding_t enc) {
    if (!d || !s || max < 1) { if (d && max > 0) *d = 0; return -1; }
    if (enc == CUPS_UTF8 || (int)enc <= CUPS_US_ASCII || (int)enc >= CUPS_ENCODING_VBCS_END)
        return copia_limitada((char *)d, s, max);
    if (enc == CUPS_ISO8859_1) {
        unsigned char *w = d, *fim = d + max - 2;
        const unsigned char *p = (const unsigned char *)s;
        while (*p && w < fim) {
            unsigned c = *p++;
            if (c & 0x80) { *w++ = (unsigned char)(0xc0 | (c >> 6)); *w++ = (unsigned char)(0x80 | (c & 0x3f)); }
            else *w++ = (unsigned char)c;
        }
        *w = 0;
        return (int)(w - d);
    }
    unsigned cf = cf_da_codificacao((int)enc);
    if (cf == 0xffffffffu) return copia_limitada((char *)d, s, max);
    return converte_cf(d, max, (const unsigned char *)s, cf, CF_UTF8);
}
int cupsUTF8ToCharset(char *d, const cups_utf8_t *s, const int max, const cups_encoding_t enc) {
    if (!d || !s || max < 1) { if (d && max > 0) *d = 0; return -1; }
    if (enc == CUPS_UTF8 || (int)enc >= CUPS_ENCODING_VBCS_END) return copia_limitada(d, (const char *)s, max);
    if (enc == CUPS_ISO8859_1 || (int)enc <= CUPS_US_ASCII) {
        unsigned teto = enc == CUPS_ISO8859_1 ? 256 : 128;
        char *w = d, *fim = d + max - 1;
        const unsigned char *p = s;
        while (*p && w < fim) {
            unsigned c = *p++;
            if ((c & 0xe0) == 0xc0) {
                c = ((c & 0x1f) << 6) | (*p ? (*p++ & 0x3f) : 0);
                *w++ = c < teto ? (char)c : '?';
            } else if ((c & 0xf0) == 0xe0 || (c & 0xf8) == 0xf0) *w++ = '?';
            else if (!(c & 0x80)) *w++ = (char)c;
        }
        *w = 0;
        return (int)(w - d);
    }
    unsigned cf = cf_da_codificacao((int)enc);
    if (cf == 0xffffffffu) return copia_limitada(d, (const char *)s, max);
    return converte_cf((unsigned char *)d, max, s, CF_UTF8, cf);
}
int cupsUTF8ToUTF32(cups_utf32_t *d, const cups_utf8_t *s, const int max) {
    if (!d) return -1;
    *d = 0;
    if (!s || max < 1) return -1;
    int i = 0;
    while (*s && i < max - 1) {
        unsigned c = *s++, k, min;
        if (c < 0x80) { d[i++] = c; continue; }
        if ((c & 0xe0) == 0xc0) { k = 1; c &= 0x1f; min = 0x80; }
        else if ((c & 0xf0) == 0xe0) { k = 2; c &= 0x0f; min = 0x800; }
        else if ((c & 0xf8) == 0xf0) { k = 3; c &= 0x07; min = 0x10000; }
        else { d[i] = 0; return -1; }
        for (unsigned j = 0; j < k; j++) {
            if ((*s & 0xc0) != 0x80) { d[i] = 0; return -1; }
            c = (c << 6) | (*s++ & 0x3f);
        }
        if (c < min) { d[i] = 0; return -1; }
        d[i++] = c;
    }
    d[i] = 0;
    return i;
}
int cupsUTF32ToUTF8(cups_utf8_t *d, const cups_utf32_t *s, const int max) {
    if (!d) return -1;
    *d = 0;
    if (!s || max < 1) return -1;
    int troca = 0;
    if (*s == 0xfffe0000ul) { troca = 1; s++; }
    else if (*s == 0xfeff) s++;
    cups_utf8_t *w = d, *fim = d + max - 1;
    for (; *s; s++) {
        unsigned long c = *s;
        if (troca) c = ((c & 0xff) << 24) | ((c & 0xff00) << 8) | ((c >> 8) & 0xff00) | ((c >> 24) & 0xff);
        if (c > 0x10ffff) { *d = 0; return -1; }
        int k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        if (w + k > fim) { *d = 0; return -1; }
        if (k == 1) *w++ = (cups_utf8_t)c;
        else if (k == 2) { *w++ = (cups_utf8_t)(0xc0 | (c >> 6)); *w++ = (cups_utf8_t)(0x80 | (c & 0x3f)); }
        else if (k == 3) { *w++ = (cups_utf8_t)(0xe0 | (c >> 12)); *w++ = (cups_utf8_t)(0x80 | ((c >> 6) & 0x3f)); *w++ = (cups_utf8_t)(0x80 | (c & 0x3f)); }
        else { *w++ = (cups_utf8_t)(0xf0 | (c >> 18)); *w++ = (cups_utf8_t)(0x80 | ((c >> 12) & 0x3f)); *w++ = (cups_utf8_t)(0x80 | ((c >> 6) & 0x3f)); *w++ = (cups_utf8_t)(0x80 | (c & 0x3f)); }
    }
    *w = 0;
    return (int)(w - d);
}

/* ---------------------------------------------------------------- hash */
unsigned char *CC_MD5(const void *d, unsigned n, unsigned char *md);
unsigned char *CC_SHA1(const void *d, unsigned n, unsigned char *md);
unsigned char *CC_SHA224(const void *d, unsigned n, unsigned char *md);
unsigned char *CC_SHA256(const void *d, unsigned n, unsigned char *md);
unsigned char *CC_SHA384(const void *d, unsigned n, unsigned char *md);
unsigned char *CC_SHA512(const void *d, unsigned n, unsigned char *md);
typedef struct { unsigned long long count[2], hash[8], wbuf[16]; } cups13_sha512_ctx;
int CC_SHA512_Init(cups13_sha512_ctx *c);
int CC_SHA512_Update(cups13_sha512_ctx *c, const void *d, unsigned n);
int CC_SHA512_Final(unsigned char *md, cups13_sha512_ctx *c);

/* valores iniciais da FIPS 180-4 para SHA-512/224 e SHA-512/256 */
static const unsigned long long cups13_iv512_224[8] = {
    0x8C3D37C819544DA2ull, 0x73E1996689DCD4D6ull, 0x1DFAB7AE32FF9C82ull, 0x679DD514582F9FCFull,
    0x0F6D2B697BD44DA8ull, 0x77E36F7304C48942ull, 0x3F9D85A86A1D36C8ull, 0x1112E6AD91D692A1ull};
static const unsigned long long cups13_iv512_256[8] = {
    0x22312194FC2BF72Cull, 0x9F555FA3C84C64C2ull, 0x2393B86B6F53B151ull, 0x963877195940EABDull,
    0x96283EE2A88EFFE3ull, 0xBE5E1E2553863992ull, 0x2B0199FC2C85B8AAull, 0x0EB72DDC81C52CA2ull};
static void sha512t(const void *d, size_t n, const unsigned long long *iv, unsigned char *out, size_t tam) {
    cups13_sha512_ctx c;
    unsigned char md[64];
    CC_SHA512_Init(&c);
    memcpy(c.hash, iv, sizeof c.hash);
    CC_SHA512_Update(&c, d, (unsigned)n);
    CC_SHA512_Final(md, &c);
    memcpy(out, md, tam);
}
ssize_t cupsHashData(const char *alg, const void *d, size_t n, unsigned char *h, size_t hsize) {
    if (!alg || !d || !n || !h || !hsize || n > 0xffffffffu) return -1;
    size_t t;
    if (!strcmp(alg, "md5")) t = 16;
    else if (!strcmp(alg, "sha")) t = 20;
    else if (!strcmp(alg, "sha2-224") || !strcmp(alg, "sha2-512_224")) t = 28;
    else if (!strcmp(alg, "sha2-256") || !strcmp(alg, "sha2-512_256")) t = 32;
    else if (!strcmp(alg, "sha2-384")) t = 48;
    else if (!strcmp(alg, "sha2-512")) t = 64;
    else return -1;
    if (hsize < t) return -1;
    unsigned m = (unsigned)n;
    if (!strcmp(alg, "md5")) CC_MD5(d, m, h);
    else if (!strcmp(alg, "sha")) CC_SHA1(d, m, h);
    else if (!strcmp(alg, "sha2-224")) CC_SHA224(d, m, h);
    else if (!strcmp(alg, "sha2-256")) CC_SHA256(d, m, h);
    else if (!strcmp(alg, "sha2-384")) CC_SHA384(d, m, h);
    else if (!strcmp(alg, "sha2-512")) CC_SHA512(d, m, h);
    else if (!strcmp(alg, "sha2-512_224")) sha512t(d, n, cups13_iv512_224, h, 28);
    else sha512t(d, n, cups13_iv512_256, h, 32);
    return (ssize_t)t;
}
const char *cupsHashString(const unsigned char *h, size_t hsize, char *buf, size_t bsize) {
    static const char hex[] = "0123456789abcdef";
    if (!h || !buf || hsize < 1 || bsize < 2 * hsize + 1) { if (buf && bsize) *buf = 0; return 0; }
    for (size_t i = 0; i < hsize; i++) { buf[2 * i] = hex[h[i] >> 4]; buf[2 * i + 1] = hex[h[i] & 15]; }
    buf[2 * hsize] = 0;
    return buf;
}

/* ---------------------------------------------------------------- notificações */
char *cupsNotifySubject(cups_lang_t *l, ipp_t *ev) {
    (void)l;
    if (!ev) return 0;
    ipp_attribute_t *a = ippFindAttribute(ev, "notify-subscribed-event", IPP_TAG_KEYWORD);
    const char *s = a ? ippGetString(a, 0, 0) : 0;
    return s ? strdup(s) : 0;
}
char *cupsNotifyText(cups_lang_t *l, ipp_t *ev) {
    (void)l;
    if (!ev) return 0;
    ipp_attribute_t *a = ippFindAttribute(ev, "notify-text", IPP_TAG_TEXT);
    const char *s = a ? ippGetString(a, 0, 0) : 0;
    return s ? strdup(s) : 0;
}

/* ---------------------------------------------------------------- User-Agent e senha */
int sysctlbyname(const char *nome, void *old, size_t *oldlen, void *novo, size_t novolen);
static char cups13_agente[256];
void cupsSetUserAgent(const char *ua) {
    if (ua && *ua) { snprintf(cups13_agente, sizeof cups13_agente, "%s", ua); return; }
    char v[64] = "27.0";
    size_t n = sizeof v;
    if (sysctlbyname("kern.osproductversion", v, &n, 0, 0) != 0) snprintf(v, sizeof v, "27.0");
#if defined(__aarch64__)
    const char *arq = "arm64";
#else
    const char *arq = "x86_64";
#endif
    snprintf(cups13_agente, sizeof cups13_agente, "CUPS/2.3.4 (macOS %s; %s) IPP/2.0", v, arq);
}
const char *cupsUserAgent(void) {
    if (!cups13_agente[0]) cupsSetUserAgent(0);
    return cups13_agente;
}
/* sem terminal nem callback registrado (o cupsSetPasswordCB2 do mOS não guarda um), não há de onde ler a senha:
   o macOS também devolve NULL nesse caso */
const char *cupsGetPassword2(const char *prompt, http_t *http, const char *metodo, const char *recurso) {
    (void)prompt; (void)http; (void)metodo; (void)recurso;
    return 0;
}
