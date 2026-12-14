/*
 * mOS libSystem — libapr-1, apr_escape.h e apr_encode.h: escapes de shell, URL, caminho, entidades HTML, echo, hex e
 * LDAP (com as versões de pool) e base64/base32/base16 nos dois sentidos, com as flags APR_ENCODE_*.
 * Os conjuntos de caracteres e os comprimentos devolvidos seguem o que a libapr-1 do macOS faz (medido no host).
 * Código original do mOS.
 */
#include "apr_onda12_n.h"

static const char hexmin[] = "0123456789abcdef";
static const char hexmai[] = "0123456789ABCDEF";

static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* ================================================================ classes de caractere */
#define C_SHELL 1
#define C_SEG   2   /* segmento de caminho (RFC 1808) */
#define C_PATH  4   /* caminho: o mesmo sem a barra */
#define C_FORM  8   /* x-www-form-urlencoded: tudo menos alnum e "*-._" */
#define C_LDN   16  /* RFC 4514 */
#define C_LFI   32  /* RFC 4515 */

static unsigned char classe(unsigned char c) {
    unsigned char r = 0;
    if (c && strchr("\n\"$&'()*;<>?[\\]^`{|}~", c)) r |= C_SHELL;
    int seg = c < 0x21 || c >= 0x7f || strchr("\"#%/;<>?[\\]^`{|}", c);
    if (seg) r |= C_SEG;
    if (seg && c != '/') r |= C_PATH;
    if (!(isalnum(c) || c == '*' || c == '-' || c == '.' || c == '_')) r |= C_FORM;
    if (c < 0x20 || c >= 0x7f || strchr("\"+,;<>\\", c)) r |= C_LDN;
    if (c < 0x20 || c >= 0x7f || strchr("()*\\", c)) r |= C_LFI;
    return r;
}

/* fim da cadeia: com APR_ESCAPE_STRING vai até o NUL; com tamanho, até ele ou até um NUL antes */
#define FIM(s, i, slen) ((slen) == APR_ESCAPE_STRING ? (s)[i] != 0 : ((apr_ssize_t)(i) < (slen) && (s)[i] != 0))

/* escreve se houver destino e sempre conta; o tamanho devolvido inclui o NUL */
#define PUT(c) do { if (d) d[n] = (char)(c); n++; } while (0)

static apr_status_t esc_pct(char *d, const char *str, apr_ssize_t slen, apr_size_t *len, unsigned char cl, int mais) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!str) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        if (mais && c == ' ') { PUT('+'); mudou = 1; }
        else if (classe(c) & cl) { PUT('%'); PUT(hexmin[c >> 4]); PUT(hexmin[c & 15]); mudou = 1; }
        else PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_shell(char *d, const char *str, apr_ssize_t slen, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!str) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        if (classe(c) & C_SHELL) { PUT('\\'); mudou = 1; }
        PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_path_segment(char *d, const char *str, apr_ssize_t slen, apr_size_t *len) {
    return esc_pct(d, str, slen, len, C_SEG, 0);
}

apr_status_t apr_escape_path(char *d, const char *path, apr_ssize_t slen, int partial, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!path) { if (len) *len = 1; return APR_NOTFOUND; }
    if (!partial) {
        /* um ':' antes da primeira '/' faria o caminho parecer um esquema: prefixa "./" */
        for (apr_size_t i = 0; FIM(path, i, slen); i++) {
            if (path[i] == '/') break;
            if (path[i] == ':') { PUT('.'); PUT('/'); mudou = 1; break; }
        }
    }
    for (apr_size_t i = 0; FIM(path, i, slen); i++) {
        unsigned char c = (unsigned char)path[i];
        if (classe(c) & C_PATH) { PUT('%'); PUT(hexmin[c >> 4]); PUT(hexmin[c & 15]); mudou = 1; }
        else PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_urlencoded(char *d, const char *str, apr_ssize_t slen, apr_size_t *len) {
    return esc_pct(d, str, slen, len, C_FORM, 1);
}

apr_status_t apr_unescape_url(char *d, const char *url, apr_ssize_t slen, const char *forbid, const char *reserved,
                              int plus, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0, ruim = 0, proibido = 0;
    if (!url) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(url, i, slen); i++) {
        unsigned char c = (unsigned char)url[i];
        if (plus && c == '+') { PUT(' '); mudou = 1; continue; }
        if (c != '%') { PUT(c); continue; }   /* o forbid vale só para o que sai de um escape */
        int h = FIM(url, i + 1, slen) ? hexval((unsigned char)url[i + 1]) : -1;
        int l = h >= 0 && FIM(url, i + 2, slen) ? hexval((unsigned char)url[i + 2]) : -1;
        if (h < 0 || l < 0) { ruim = 1; PUT(c); continue; }
        unsigned char v = (unsigned char)(h * 16 + l);
        if (v && reserved && strchr(reserved, v)) {
            /* reservado: o escape fica como veio */
            PUT(url[i]); PUT(url[i + 1]); PUT(url[i + 2]);
        } else {
            if (!v || (forbid && strchr(forbid, v))) proibido = 1;
            PUT(v);
            mudou = 1;
        }
        i += 2;
    }
    PUT(0);
    if (len) *len = n;
    if (ruim) return APR_EINVAL;
    if (proibido) return APR_BADCH;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_entity(char *d, const char *str, apr_ssize_t slen, int toasc, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!str) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        const char *e = c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : c == '"' ? "&quot;" : NULL;
        if (e) { for (; *e; e++) PUT(*e); mudou = 1; }
        else if (toasc && c > 127) {
            char t[8];
            int k = snprintf(t, sizeof t, "&#%u;", c);
            for (int j = 0; j < k; j++) PUT(t[j]);
            mudou = 1;
        } else PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

/* nomes do ISO-Latin-1 do HTML 2.0, de 192 a 255 (215 e 247 não têm nome nessa tabela) */
static const char *const lat1[64] = {
    "Agrave", "Aacute", "Acirc", "Atilde", "Auml", "Aring", "AElig", "Ccedil", "Egrave", "Eacute", "Ecirc", "Euml",
    "Igrave", "Iacute", "Icirc", "Iuml", "ETH", "Ntilde", "Ograve", "Oacute", "Ocirc", "Otilde", "Ouml", NULL,
    "Oslash", "Ugrave", "Uacute", "Ucirc", "Uuml", "Yacute", "THORN", "szlig", "agrave", "aacute", "acirc", "atilde",
    "auml", "aring", "aelig", "ccedil", "egrave", "eacute", "ecirc", "euml", "igrave", "iacute", "icirc", "iuml",
    "eth", "ntilde", "ograve", "oacute", "ocirc", "otilde", "ouml", NULL, "oslash", "ugrave", "uacute", "ucirc",
    "uuml", "yacute", "thorn", "yuml"};

/* caracteres que uma referência numérica pode produzir */
static int num_ok(unsigned v) { return v == 9 || v == 10 || (v >= 32 && v <= 126) || (v >= 161 && v <= 255); }

apr_status_t apr_unescape_entity(char *d, const char *str, apr_ssize_t slen, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!str) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        if (c != '&') { PUT(c); continue; }
        apr_size_t j = i + 1;
        while (FIM(str, j, slen) && str[j] != ';' && j - i < 32) j++;
        if (!FIM(str, j, slen) || str[j] != ';') { PUT(c); continue; }
        const char *nome = str + i + 1;
        apr_size_t ln = j - i - 1;
        if (ln && nome[0] == '#') {
            /* referência numérica: decimal; inválida ou fora dos caracteres usados, some inteira */
            unsigned v = 0;
            int ok = ln > 1;
            for (apr_size_t k = 1; k < ln && ok; k++) {
                if (!isdigit((unsigned char)nome[k])) ok = 0;
                else if (v < 100000) v = v * 10 + (unsigned)(nome[k] - '0');
            }
            if (ok && num_ok(v)) PUT(v);
            mudou = 1;
            i = j;
            continue;
        }
        int v = -1;
        if (ln == 2 && !strncmp(nome, "lt", 2)) v = '<';
        else if (ln == 2 && !strncmp(nome, "gt", 2)) v = '>';
        else if (ln == 3 && !strncmp(nome, "amp", 3)) v = '&';
        else if (ln == 4 && !strncmp(nome, "quot", 4)) v = '"';
        else
            for (int k = 0; k < 64; k++)
                if (lat1[k] && strlen(lat1[k]) == ln && !strncmp(lat1[k], nome, ln)) { v = 192 + k; break; }
        if (v < 0) { PUT(c); continue; }   /* desconhecida: fica como está */
        PUT(v);
        mudou = 1;
        i = j;
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_echo(char *d, const char *str, apr_ssize_t slen, int quote, apr_size_t *len) {
    apr_size_t n = 0;
    int mudou = 0;
    if (!str) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        char e = c == '\a' ? 'a' : c == '\b' ? 'b' : c == '\f' ? 'f' : c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't'
               : c == '\v' ? 'v' : c == '\\' ? '\\' : (quote && c == '"') ? '"' : 0;
        if (e) { PUT('\\'); PUT(e); mudou = 1; }
        else if (c < 0x20 || c >= 0x7f) { PUT('\\'); PUT('x'); PUT(hexmin[c >> 4]); PUT(hexmin[c & 15]); mudou = 1; }
        else PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

apr_status_t apr_escape_hex(char *d, const void *src, apr_size_t srclen, int colon, apr_size_t *len) {
    apr_size_t n = 0;
    const unsigned char *s = src;
    if (!src) return APR_NOTFOUND;
    for (apr_size_t i = 0; i < srclen; i++) {
        if (colon && i) PUT(':');
        PUT(hexmin[s[i] >> 4]);
        PUT(hexmin[s[i] & 15]);
    }
    PUT(0);
    if (len) *len = n;
    return APR_SUCCESS;
}

apr_status_t apr_unescape_hex(void *dest, const char *str, apr_ssize_t slen, int colon, apr_size_t *len) {
    unsigned char *d = dest;
    apr_size_t n = 0;
    int meio = -1;
    if (!str) return APR_NOTFOUND;
    for (apr_size_t i = 0; FIM(str, i, slen); i++) {
        unsigned char c = (unsigned char)str[i];
        if (colon && c == ':') continue;
        int v = hexval(c);
        if (v < 0) { if (len) *len = n; return APR_BADCH; }
        if (meio < 0) meio = v;
        else { if (d) d[n] = (unsigned char)(meio * 16 + v); n++; meio = -1; }
    }
    /* o meio byte que sobra entra como o nibble alto */
    if (meio >= 0) { if (d) d[n] = (unsigned char)(meio << 4); n++; }
    if (len) *len = n;
    return APR_SUCCESS;
}

apr_status_t apr_escape_ldap(char *d, const void *src, apr_ssize_t srclen, int flags, apr_size_t *len) {
    const unsigned char *s = src;
    apr_size_t n = 0;
    int mudou = 0;
    unsigned char cl = (flags & APR_ESCAPE_LDAP_DN ? C_LDN : 0) | (flags & APR_ESCAPE_LDAP_FILTER ? C_LFI : 0);
    if (!src) { if (len) *len = 1; return APR_NOTFOUND; }
    for (apr_size_t i = 0; srclen == APR_ESCAPE_STRING ? s[i] != 0 : (apr_ssize_t)i < srclen; i++) {
        unsigned char c = s[i];
        if (classe(c) & cl) { PUT('\\'); PUT(hexmin[c >> 4]); PUT(hexmin[c & 15]); mudou = 1; }
        else PUT(c);
    }
    PUT(0);
    if (len) *len = n;
    return mudou ? APR_SUCCESS : APR_NOTFOUND;
}

/* versões de pool: sem mudança devolvem a própria cadeia */
#define PESC(chamada_tam, chamada_esc)                                                                               \
    do {                                                                                                             \
        apr_size_t n;                                                                                                \
        if (chamada_tam != APR_SUCCESS) return str;                                                                  \
        char *r = apr_palloc(p, n);                                                                                  \
        chamada_esc;                                                                                                 \
        return r;                                                                                                    \
    } while (0)

const char *apr_pescape_shell(apr_pool_t *p, const char *str) {
    PESC(apr_escape_shell(NULL, str, APR_ESCAPE_STRING, &n), apr_escape_shell(r, str, APR_ESCAPE_STRING, NULL));
}
const char *apr_punescape_url(apr_pool_t *p, const char *str, const char *forbid, const char *reserved, int plus) {
    apr_size_t n;
    apr_status_t st = apr_unescape_url(NULL, str, APR_ESCAPE_STRING, forbid, reserved, plus, &n);
    if (st == APR_NOTFOUND) return str;
    if (st != APR_SUCCESS) return NULL;
    char *r = apr_palloc(p, n);
    apr_unescape_url(r, str, APR_ESCAPE_STRING, forbid, reserved, plus, NULL);
    return r;
}
const char *apr_pescape_path_segment(apr_pool_t *p, const char *str) {
    PESC(apr_escape_path_segment(NULL, str, APR_ESCAPE_STRING, &n), apr_escape_path_segment(r, str, APR_ESCAPE_STRING, NULL));
}
const char *apr_pescape_path(apr_pool_t *p, const char *str, int partial) {
    PESC(apr_escape_path(NULL, str, APR_ESCAPE_STRING, partial, &n), apr_escape_path(r, str, APR_ESCAPE_STRING, partial, NULL));
}
const char *apr_pescape_urlencoded(apr_pool_t *p, const char *str) {
    PESC(apr_escape_urlencoded(NULL, str, APR_ESCAPE_STRING, &n), apr_escape_urlencoded(r, str, APR_ESCAPE_STRING, NULL));
}
const char *apr_pescape_entity(apr_pool_t *p, const char *str, int toasc) {
    PESC(apr_escape_entity(NULL, str, APR_ESCAPE_STRING, toasc, &n), apr_escape_entity(r, str, APR_ESCAPE_STRING, toasc, NULL));
}
const char *apr_punescape_entity(apr_pool_t *p, const char *str) {
    PESC(apr_unescape_entity(NULL, str, APR_ESCAPE_STRING, &n), apr_unescape_entity(r, str, APR_ESCAPE_STRING, NULL));
}
const char *apr_pescape_echo(apr_pool_t *p, const char *str, int quote) {
    PESC(apr_escape_echo(NULL, str, APR_ESCAPE_STRING, quote, &n), apr_escape_echo(r, str, APR_ESCAPE_STRING, quote, NULL));
}
const char *apr_pescape_hex(apr_pool_t *p, const void *src, apr_size_t slen, int colon) {
    apr_size_t n;
    if (apr_escape_hex(NULL, src, slen, colon, &n) != APR_SUCCESS) return NULL;
    char *r = apr_palloc(p, n);
    apr_escape_hex(r, src, slen, colon, NULL);
    return r;
}
const void *apr_punescape_hex(apr_pool_t *p, const char *str, int colon, apr_size_t *len) {
    apr_size_t n;
    if (apr_unescape_hex(NULL, str, APR_ESCAPE_STRING, colon, &n) != APR_SUCCESS) return NULL;
    void *r = apr_palloc(p, n ? n : 1);
    apr_unescape_hex(r, str, APR_ESCAPE_STRING, colon, len);
    return r;
}
const char *apr_pescape_ldap(apr_pool_t *p, const void *src, apr_ssize_t slen, int flags) {
    apr_size_t n;
    if (apr_escape_ldap(NULL, src, slen, flags, &n) != APR_SUCCESS) return src;
    char *r = apr_palloc(p, n);
    apr_escape_ldap(r, src, slen, flags, NULL);
    return r;
}
#undef PUT

/* ================================================================ base64 / base32 / base16 */
static const char b64std[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char b64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char b32std[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
static const char b32hex[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";

/* verifica os argumentos comuns; devolve o tamanho da fonte em *n */
static apr_status_t args(const void *dest, const void *src, apr_ssize_t slen, apr_size_t *n) {
    if (slen < 0 && slen != APR_ENCODE_STRING) return APR_EINVAL;
    if (dest && !src) return APR_NOTFOUND;
    if (!src && slen == APR_ENCODE_STRING) return APR_NOTFOUND;
    *n = slen == APR_ENCODE_STRING ? strlen(src) : (apr_size_t)slen;
    return APR_SUCCESS;
}

static apr_status_t enc64(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    apr_size_t n;
    apr_status_t st = args(dest, src, slen, &n);
    if (st) return st;
    if (n > ((apr_size_t)-1 / 4) * 3 - 3) return APR_ENOSPC;
    if (!dest) { if (len) *len = (n + 2) / 3 * 4 + 1; return APR_SUCCESS; }
    /* como na libapr do macOS: qualquer bit do APR_ENCODE_BASE64URL escolhe o alfabeto de URL */
    const char *alf = flags & APR_ENCODE_BASE64URL ? b64url : b64std;
    char *d = dest;
    apr_size_t i = 0;
    for (; i + 2 < n; i += 3) {
        apr_uint32_t v = (apr_uint32_t)src[i] << 16 | (apr_uint32_t)src[i + 1] << 8 | src[i + 2];
        *d++ = alf[v >> 18]; *d++ = alf[(v >> 12) & 63]; *d++ = alf[(v >> 6) & 63]; *d++ = alf[v & 63];
    }
    if (i < n) {
        apr_uint32_t v = (apr_uint32_t)src[i] << 16 | (i + 1 < n ? (apr_uint32_t)src[i + 1] << 8 : 0);
        *d++ = alf[v >> 18];
        *d++ = alf[(v >> 12) & 63];
        if (i + 1 < n) *d++ = alf[(v >> 6) & 63];
        else if (!(flags & APR_ENCODE_NOPADDING)) *d++ = '=';
        if (!(flags & APR_ENCODE_NOPADDING)) *d++ = '=';
    }
    *d = 0;
    if (len) *len = (apr_size_t)(d - dest);
    return APR_SUCCESS;
}

static apr_status_t enc32(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    apr_size_t n;
    apr_status_t st = args(dest, src, slen, &n);
    if (st) return st;
    if (n > ((apr_size_t)-1 / 8) * 5 - 5) return APR_ENOSPC;
    if (!dest) { if (len) *len = (n + 4) / 5 * 8 + 1; return APR_SUCCESS; }
    const char *alf = flags & APR_ENCODE_BASE32HEX ? b32hex : b32std;
    static const unsigned char saida[6] = {0, 2, 4, 5, 7, 8};   /* caracteres úteis por bytes no último grupo */
    char *d = dest;
    for (apr_size_t i = 0; i < n; i += 5) {
        unsigned char b[5] = {0, 0, 0, 0, 0};
        apr_size_t k = n - i < 5 ? n - i : 5;
        memcpy(b, src + i, k);
        apr_uint64_t v = (apr_uint64_t)b[0] << 32 | (apr_uint64_t)b[1] << 24 | (apr_uint64_t)b[2] << 16 |
                         (apr_uint64_t)b[3] << 8 | b[4];
        int uteis = saida[k];
        for (int j = 0; j < 8; j++) {
            if (j < uteis) *d++ = alf[(v >> (35 - 5 * j)) & 31];
            else if (!(flags & APR_ENCODE_NOPADDING)) *d++ = '=';
        }
    }
    *d = 0;
    if (len) *len = (apr_size_t)(d - dest);
    return APR_SUCCESS;
}

static apr_status_t enc16(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    apr_size_t n;
    apr_status_t st = args(dest, src, slen, &n);
    if (st) return st;
    if (n > (apr_size_t)-1 / 3 - 1) return APR_ENOSPC;
    int col = flags & APR_ENCODE_COLON;
    if (!dest) { if (len) *len = n * 2 + (col && n ? n - 1 : 0) + 1; return APR_SUCCESS; }
    const char *h = flags & APR_ENCODE_LOWER ? hexmin : hexmai;
    char *d = dest;
    for (apr_size_t i = 0; i < n; i++) {
        if (col && i) *d++ = ':';
        *d++ = h[src[i] >> 4];
        *d++ = h[src[i] & 15];
    }
    *d = 0;
    if (len) *len = (apr_size_t)(d - dest);
    return APR_SUCCESS;
}

/* posição no alfabeto, ou -1 */
static int pos64(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}
static int pos32(unsigned char c, int hex) {
    if (hex) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'V') return c - 'A' + 10;
        return -1;
    }
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '2' && c <= '7') return c - '2' + 26;
    return -1;
}

/*
 * Decodificação: conta os caracteres válidos até o primeiro inválido; '=' só pode vir no fim. Um resto que não
 * forma byte inteiro dá APR_EINCOMPLETE (decodifica o que dá); um caractere inválido sem APR_ENCODE_RELAXED dá
 * APR_BADCH. O tamanho pedido (dest NULL) é o exato mais o NUL.
 */
static apr_status_t dec_bits(unsigned char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len,
                             int bits, int hex, int txt) {
    apr_size_t n;
    apr_status_t st = args(dest, src, slen, &n);
    if (st) return st;
    const unsigned char *s = (const unsigned char *)src;
    apr_size_t validos = 0, i = 0;
    if (s) {
        while (i < n) {
            int v = bits == 6 ? pos64(s[i]) : pos32(s[i], hex);
            if (v < 0) break;
            validos++;
            i++;
        }
    }
    apr_size_t fim = i;
    /* no máximo 2 '=' no base64 e 6 no base32; um '=' a mais conta como caractere inválido */
    for (apr_size_t np = 0; i < n && s[i] == '=' && np < (bits == 6 ? 2u : 6u); np++) i++;
    int grupo = bits == 6 ? 4 : 8;
    apr_size_t resto = validos % (apr_size_t)grupo;
    int incompleto = bits == 6 ? resto == 1 : (resto == 1 || resto == 3 || resto == 6);
    apr_size_t saida = validos * (apr_size_t)bits / 8;
    if (!dest) {
        if (len) *len = saida + 1;
    } else {
        apr_uint64_t acc = 0;
        int nb = 0;
        apr_size_t k = 0;
        for (apr_size_t j = 0; j < fim; j++) {
            acc = acc << bits | (apr_uint64_t)(bits == 6 ? pos64(s[j]) : pos32(s[j], hex));
            nb += bits;
            if (nb >= 8) { nb -= 8; dest[k++] = (unsigned char)(acc >> nb); }
        }
        if (txt) dest[k] = 0;
        if (len) *len = k;
    }
    if (incompleto) return APR_EINCOMPLETE;
    if (i < n && !(flags & APR_ENCODE_RELAXED)) return APR_BADCH;
    return APR_SUCCESS;
}

static apr_status_t dec16(unsigned char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len, int txt) {
    apr_size_t n;
    apr_status_t st = args(dest, src, slen, &n);
    if (st) return st;
    const unsigned char *s = (const unsigned char *)src;
    apr_size_t k = 0, i = 0;
    int meio = -1, ruim = 0;
    for (; s && i < n; i++) {
        if (s[i] == ':' && (flags & APR_ENCODE_COLON) && meio < 0) continue;
        int v = hexval(s[i]);
        if (v < 0) { ruim = 1; break; }
        if (meio < 0) meio = v;
        else { if (dest) dest[k] = (unsigned char)(meio << 4 | v); k++; meio = -1; }
    }
    if (dest) { if (txt) dest[k] = 0; if (len) *len = k; }
    else if (len) *len = k + 1;
    if (meio >= 0) return APR_EINCOMPLETE;
    if (ruim && !(flags & APR_ENCODE_RELAXED)) return APR_BADCH;
    return APR_SUCCESS;
}

apr_status_t apr_encode_base64(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return enc64(dest, (const unsigned char *)src, slen, flags, len);
}
apr_status_t apr_encode_base64_binary(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    if (slen == APR_ENCODE_STRING) return APR_EINVAL;
    return enc64(dest, src, slen, flags, len);
}
apr_status_t apr_decode_base64(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec_bits((unsigned char *)dest, src, slen, flags, len, 6, 0, 1);
}
apr_status_t apr_decode_base64_binary(unsigned char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec_bits(dest, src, slen, flags, len, 6, 0, 0);
}
apr_status_t apr_encode_base32(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return enc32(dest, (const unsigned char *)src, slen, flags, len);
}
apr_status_t apr_encode_base32_binary(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    if (slen == APR_ENCODE_STRING) return APR_EINVAL;
    return enc32(dest, src, slen, flags, len);
}
apr_status_t apr_decode_base32(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec_bits((unsigned char *)dest, src, slen, flags, len, 5, flags & APR_ENCODE_BASE32HEX, 1);
}
apr_status_t apr_decode_base32_binary(unsigned char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec_bits(dest, src, slen, flags, len, 5, flags & APR_ENCODE_BASE32HEX, 0);
}
apr_status_t apr_encode_base16(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return enc16(dest, (const unsigned char *)src, slen, flags, len);
}
apr_status_t apr_encode_base16_binary(char *dest, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    if (slen == APR_ENCODE_STRING) return APR_EINVAL;
    return enc16(dest, src, slen, flags, len);
}
apr_status_t apr_decode_base16(char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec16((unsigned char *)dest, src, slen, flags, len, 1);
}
apr_status_t apr_decode_base16_binary(unsigned char *dest, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    return dec16(dest, src, slen, flags, len, 0);
}

/* versões de pool: mede, aloca e codifica; NULL em erro */
#define PENC(fn, tipo_src)                                                                                      \
    do {                                                                                                             \
        apr_size_t n;                                                                                                \
        if (fn(NULL, (tipo_src)src, slen, flags, &n) != APR_SUCCESS) return NULL;                                   \
        char *r = apr_palloc(p, n);                                                                                  \
        if (!r) return NULL;                                                                                         \
        apr_status_t st_ = fn((void *)r, (tipo_src)src, slen, flags, len);                                          \
        if (st_ != APR_SUCCESS) return NULL;                                                                         \
        return (void *)r;                                                                                            \
    } while (0)

const char *apr_pencode_base64(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base64, const char *);
}
const char *apr_pencode_base64_binary(apr_pool_t *p, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base64_binary, const unsigned char *);
}
const char *apr_pencode_base32(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base32, const char *);
}
const char *apr_pencode_base32_binary(apr_pool_t *p, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base32_binary, const unsigned char *);
}
const char *apr_pencode_base16(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base16, const char *);
}
const char *apr_pencode_base16_binary(apr_pool_t *p, const unsigned char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PENC(apr_encode_base16_binary, const unsigned char *);
}

/* decodificação no pool: o tamanho do NULL já conta o NUL final */
#define PDEC(fn, tipo_dst)                                                                                           \
    do {                                                                                                             \
        apr_size_t n;                                                                                                \
        apr_status_t st_ = fn(NULL, src, slen, flags, &n);                                                          \
        if (st_ != APR_SUCCESS) return NULL;                                                                         \
        tipo_dst r = apr_palloc(p, n);                                                                               \
        if (!r) return NULL;                                                                                         \
        if (fn(r, src, slen, flags, len) != APR_SUCCESS) return NULL;                                               \
        ((char *)r)[n - 1] = 0;                                                                                      \
        return r;                                                                                                    \
    } while (0)

const char *apr_pdecode_base64(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base64, char *);
}
const unsigned char *apr_pdecode_base64_binary(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base64_binary, unsigned char *);
}
const char *apr_pdecode_base32(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base32, char *);
}
const unsigned char *apr_pdecode_base32_binary(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base32_binary, unsigned char *);
}
const char *apr_pdecode_base16(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base16, char *);
}
const unsigned char *apr_pdecode_base16_binary(apr_pool_t *p, const char *src, apr_ssize_t slen, int flags, apr_size_t *len) {
    PDEC(apr_decode_base16_binary, unsigned char *);
}
