/*
 * mOS libSystem — o resto da família vis(3) (<vis.h> do SDK): caracteres extras a codificar (svis/strsvis...),
 * tamanho de destino (nvis/strnvisx...), VIS_GLOB/VIS_SHELL/VIS_DQ, os estilos HTTP (%XX) e MIME (=XX), stravis
 * e o decodificador caractere a caractere unvis(3) com strunvisx/strnunvis/strnunvisx.
 * A codificação básica de um caractere é a de vis() (services_corpus.c); um caractere extra sai em octal \ooo.
 */
#include "sys.h"

char *vis(char *dst, int c, int flag, int next);
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
size_t strlen(const char *s);
char *strchr(const char *s, int c);
void *memcpy(void *d, const void *s, size_t n);

enum {
    V_OCTAL = 0x1, V_CSTYLE = 0x2, V_SP = 0x4, V_TAB = 0x8, V_NL = 0x10, V_SAFE = 0x20, V_NOSLASH = 0x40,
    V_HTTP = 0x80, V_GLOB = 0x100, V_MIME = 0x200, V_NOESCAPE = 0x800, V_END = 0x1000, V_SHELL = 0x2000, V_DQ = 0x8000,
};
static const char hx[] = "0123456789ABCDEF";

static int extra_tem(const char *extra, int flag, int c) {
    if (!c) return 0;
    if (extra && strchr(extra, c)) return 1;
    if ((flag & V_GLOB) && strchr("*?[#", c)) return 1;
    if ((flag & V_SHELL) && strchr("'`\";&<>()|{}]\\$!^~", c)) return 1;
    if ((flag & V_DQ) && c == '"') return 1;
    return 0;
}
/* um caractere em até 4 bytes + NUL */
static char *um(char *d, int c, int flag, int next, const char *extra) {
    u8 ch = (u8)c;
    if (flag & V_HTTP) {
        int ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch && strchr("$-_.+!*'(),", ch));
        if (!ok || extra_tem(extra, flag, ch)) { *d++ = '%'; *d++ = hx[ch >> 4]; *d++ = hx[ch & 15]; *d = 0; return d; }
        *d++ = (char)ch; *d = 0; return d;
    }
    if (flag & V_MIME) {
        int fim_de_linha_branco = (ch == ' ' || ch == '\t') && (next == '\n' || next == 0);
        if (ch == '=' || ch >= 0x7f || (ch < 0x20 && ch != '\n' && ch != '\t') || fim_de_linha_branco || extra_tem(extra, flag, ch)) {
            *d++ = '='; *d++ = hx[ch >> 4]; *d++ = hx[ch & 15]; *d = 0; return d;
        }
        *d++ = (char)ch; *d = 0; return d;
    }
    if (extra_tem(extra, flag, ch)) {
        if (flag & V_CSTYLE) {
            char e = ch == '\n' ? 'n' : ch == '\r' ? 'r' : ch == '\b' ? 'b' : ch == '\a' ? 'a' : ch == '\v' ? 'v' : ch == '\t' ? 't' : ch == '\f' ? 'f' : ch == ' ' ? 's' : 0;
            if (e) { *d++ = '\\'; *d++ = e; *d = 0; return d; }
        }
        if (!(flag & V_NOSLASH)) *d++ = '\\';
        *d++ = (char)('0' + (ch >> 6)); *d++ = (char)('0' + ((ch >> 3) & 7)); *d++ = (char)('0' + (ch & 7));
        *d = 0;
        return d;
    }
    return vis(d, ch, flag & 0xff, next);
}
char *svis(char *dst, int c, int flag, int next, const char *extra) { return um(dst, c, flag, next, extra); }
/* com tamanho: NULL (ENOSPC) se não couber, como no NetBSD */
char *snvis(char *dst, size_t dlen, int c, int flag, int next, const char *extra) {
    char t[8];
    char *e = um(t, c, flag, next, extra);
    size_t n = (size_t)(e - t);
    if (n + 1 > dlen) { cx_errno = 28; return 0; }
    memcpy(dst, t, n + 1);
    return dst + n;
}
char *nvis(char *dst, size_t dlen, int c, int flag, int next) { return snvis(dst, dlen, c, flag, next, 0); }

/* núcleo: len bytes de src (com NUL no meio, se houver); dlen (size_t)-1 = sem limite. -1 e ENOSPC se faltar espaço */
static int codifica(char *dst, size_t dlen, const char *src, size_t len, int flag, const char *extra, int *cerr) {
    char *d = dst;
    if (cerr) *cerr = 0;
    for (size_t i = 0; i < len; i++) {
        char t[8];
        int next = i + 1 < len ? (u8)src[i + 1] : 0;
        char *e = um(t, (u8)src[i], flag, next, extra);
        size_t n = (size_t)(e - t);
        if (dlen != (size_t)-1 && (size_t)(d - dst) + n + 1 > dlen) { *d = 0; cx_errno = 28; return -1; }
        memcpy(d, t, n);
        d += n;
    }
    *d = 0;
    return (int)(d - dst);
}
int strsvis(char *dst, const char *src, int flag, const char *extra) { return codifica(dst, (size_t)-1, src, strlen(src), flag, extra, 0); }
int strsnvis(char *dst, size_t dlen, const char *src, int flag, const char *extra) { return codifica(dst, dlen, src, strlen(src), flag, extra, 0); }
int strsvisx(char *dst, const char *src, size_t len, int flag, const char *extra) { return codifica(dst, (size_t)-1, src, len, flag, extra, 0); }
int strsnvisx(char *dst, size_t dlen, const char *src, size_t len, int flag, const char *extra) { return codifica(dst, dlen, src, len, flag, extra, 0); }
int strsenvisx(char *dst, size_t dlen, const char *src, size_t len, int flag, const char *extra, int *cerr) { return codifica(dst, dlen, src, len, flag, extra, cerr); }
int strvisx(char *dst, const char *src, size_t len, int flag) { return codifica(dst, (size_t)-1, src, len, flag, 0, 0); }
int strnvisx(char *dst, size_t dlen, const char *src, size_t len, int flag) { return codifica(dst, dlen, src, len, flag, 0, 0); }
int strenvisx(char *dst, size_t dlen, const char *src, size_t len, int flag, int *cerr) { return codifica(dst, dlen, src, len, flag, 0, cerr); }
/* aloca o pior caso (4 bytes por caractere + NUL) e encolhe */
int stravis(char **out, const char *src, int flag) {
    size_t l = strlen(src);
    char *b = malloc(l * 4 + 1);
    if (!b) return -1;
    int n = codifica(b, l * 4 + 1, src, l, flag, 0, 0);
    if (n < 0) { free(b); return -1; }
    char *r = realloc(b, (size_t)n + 1);
    *out = r ? r : b;
    return n;
}

/* ================================================================ unvis */
enum { S_GROUND, S_START, S_META, S_META1, S_CTRL, S_OCT2, S_OCT3, S_HEX1, S_HEX2, S_MIME1, S_MIME2 };
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int unvis(char *cp, int c, int *astate, int flag) {
    int st = *astate & 0xff;
    u8 ch = (u8)c;
    if (flag & V_END) {
        if (st == S_OCT2 || st == S_OCT3) { *astate = S_GROUND; return 1; }   /* octal curto no fim vale */
        return st == S_GROUND ? 3 : -1;
    }
    switch (st) {
    case S_GROUND:
        *cp = 0;
        if (!(flag & V_NOESCAPE) && ch == '\\') { *astate = S_START; return 3; }
        if ((flag & V_HTTP) && ch == '%') { *astate = S_HEX1; return 3; }
        if ((flag & V_MIME) && ch == '=') { *astate = S_MIME1; return 3; }
        *cp = (char)ch;
        return 1;
    case S_START:
        switch (ch) {
        case '\\': *cp = '\\'; *astate = S_GROUND; return 1;
        case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7':
            *cp = (char)(ch - '0'); *astate = S_OCT2; return 3;
        case 'M': *cp = (char)0x80; *astate = S_META; return 3;
        case '^': *astate = S_CTRL; return 3;
        case 'n': *cp = '\n'; *astate = S_GROUND; return 1;
        case 'r': *cp = '\r'; *astate = S_GROUND; return 1;
        case 'b': *cp = '\b'; *astate = S_GROUND; return 1;
        case 'a': *cp = '\a'; *astate = S_GROUND; return 1;
        case 'v': *cp = '\v'; *astate = S_GROUND; return 1;
        case 't': *cp = '\t'; *astate = S_GROUND; return 1;
        case 'f': *cp = '\f'; *astate = S_GROUND; return 1;
        case 's': *cp = ' '; *astate = S_GROUND; return 1;
        case 'E': *cp = '\033'; *astate = S_GROUND; return 1;
        case '\n': case '$': *astate = S_GROUND; return 3;   /* continuação de linha e marcador vazio */
        case '-': *cp = '-'; *astate = S_GROUND; return 1;
        default:
            if (ch > 0x20 && ch < 0x7f) { *cp = (char)ch; *astate = S_GROUND; return 1; }
            *astate = S_GROUND; return -1;
        }
    case S_META:
        if (ch == '-') { *astate = S_META1; return 3; }
        if (ch == '^') { *astate = S_CTRL; return 3; }
        *astate = S_GROUND; return -1;
    case S_META1:
        *cp = (char)((u8)*cp | ch); *astate = S_GROUND; return 1;
    case S_CTRL:
        *cp = (char)((u8)*cp | (ch == '?' ? 0x7f : (ch & 0x1f)));
        *astate = S_GROUND; return 1;
    case S_OCT2:
        if (ch >= '0' && ch <= '7') { *cp = (char)(((u8)*cp << 3) + (ch - '0')); *astate = S_OCT3; return 3; }
        *astate = S_GROUND; return 2;   /* o octal acabou: este caractere volta para a entrada */
    case S_OCT3:
        *astate = S_GROUND;
        if (ch >= '0' && ch <= '7') { *cp = (char)(((u8)*cp << 3) + (ch - '0')); return 1; }
        return 2;
    case S_HEX1: case S_MIME1: {
        int v = hexv(ch);
        if (st == S_MIME1 && (ch == '\n' || ch == '\r')) { *astate = S_GROUND; return 3; }   /* quebra suave do MIME */
        if (v < 0) { *astate = S_GROUND; return -1; }
        *cp = (char)(v << 4); *astate = st == S_HEX1 ? S_HEX2 : S_MIME2; return 3;
    }
    case S_HEX2: case S_MIME2: {
        int v = hexv(ch);
        *astate = S_GROUND;
        if (v < 0) return -1;
        *cp = (char)((u8)*cp | v);
        return 1;
    }
    default:
        *astate = S_GROUND;
        return -2;
    }
}
/* dlen (size_t)-1 = sem limite; -1 e EINVAL em sequência inválida, ENOSPC sem espaço */
static int decodifica(char *dst, size_t dlen, const char *src, int flag) {
    char *d = dst, c;
    int st = 0;
    for (;;) {
        u8 ch = (u8)*src;
        int r = ch ? unvis(&c, ch, &st, flag & ~V_END) : unvis(&c, 0, &st, flag | V_END);
        if (r == 1 || r == 2) {
            if (dlen != (size_t)-1 && (size_t)(d - dst) + 1 >= dlen) { cx_errno = 28; return -1; }
            *d++ = c;
            if (r == 2) continue;   /* o mesmo caractere de novo */
        } else if (r < 0) { cx_errno = CX_EINVAL; return -1; }
        if (!ch) break;
        src++;
    }
    *d = 0;
    return (int)(d - dst);
}
int strunvisx(char *dst, const char *src, int flag) { return decodifica(dst, (size_t)-1, src, flag); }
int strnunvis(char *dst, size_t dlen, const char *src) { return decodifica(dst, dlen, src, 0); }
int strnunvisx(char *dst, size_t dlen, const char *src, int flag) { return decodifica(dst, dlen, src, flag); }
