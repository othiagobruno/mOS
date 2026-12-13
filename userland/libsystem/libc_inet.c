/*
 * mOS libSystem — endereços IPv4 por classe e as conversões do BIND/BSD que faltavam:
 * inet_lnaof/inet_netof/inet_makeaddr/inet_network, inet_net_ntop, inet_neta, inet_nsap_addr/inet_nsap_ntoa,
 * addr2ascii/ascii2addr e link_addr (o inverso do link_ntoa de corpus2.c). Código próprio.
 */
#include "sys.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
size_t strlen(const char *s);
size_t strlcpy(char *d, const char *s, size_t n);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
const char *inet_ntop(int af, const void *src, char *dst, u32 n);
int inet_aton(const char *s, void *in);
char *link_ntoa(const void *sdl);

static u32 bs(u32 v) { return __builtin_bswap32(v); }
typedef struct { u32 s_addr; } in_addr_t_;

/* classes A (0xxx), B (10xx), C (110x): máscara de rede e de host em ordem do host */
static u32 mascara_rede(u32 h) { return (h & 0x80000000u) == 0 ? 0xff000000u : (h & 0xc0000000u) == 0x80000000u ? 0xffff0000u : 0xffffff00u; }
static int deslocamento(u32 h) { return (h & 0x80000000u) == 0 ? 24 : (h & 0xc0000000u) == 0x80000000u ? 16 : 8; }
u32 inet_lnaof(in_addr_t_ in) { u32 h = bs(in.s_addr); return h & ~mascara_rede(h); }
u32 inet_netof(in_addr_t_ in) { u32 h = bs(in.s_addr); return (h & mascara_rede(h)) >> deslocamento(h); }
in_addr_t_ inet_makeaddr(u32 net, u32 host) {
    u32 a;
    if (net < 128) a = (net << 24) | (host & 0x00ffffffu);
    else if (net < 65536) a = (net << 16) | (host & 0x0000ffffu);
    else if (net < 16777216) a = (net << 8) | (host & 0x000000ffu);
    else a = net | host;
    in_addr_t_ r = {bs(a)};
    return r;
}
/* "a.b.c" -> número da rede em ordem do host (cada parte em decimal, octal 0.. ou hexa 0x..) */
u32 inet_network(const char *cp) {
    u32 v = 0;
    int partes = 0;
    while (*cp) {
        u32 x = 0, base = 10;
        if (*cp == '0') { base = 8; cp++; if (*cp == 'x' || *cp == 'X') { base = 16; cp++; } }
        int dig = base == 8;
        for (;; cp++) {
            int c = (unsigned char)*cp, d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (base == 16 && c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else break;
            if ((u32)d >= base) return 0xffffffffu;
            x = x * base + (u32)d; dig = 1;
            if (x > 255) return 0xffffffffu;
        }
        if (!dig || partes == 4) return 0xffffffffu;
        v = (v << 8) | x; partes++;
        if (*cp == '.') { cp++; if (!*cp) break; }
        else if (*cp && *cp != ' ' && *cp != '\t') return 0xffffffffu;
        else break;
    }
    return partes ? v : 0xffffffffu;
}
/* "a.b/bits": só os octetos que os bits cobrem (no mínimo um) */
char *inet_net_ntop(int af, const void *src, int bits, char *dst, size_t size) {
    if (af == 2) {
        if (bits < 0 || bits > 32) { cx_errno = CX_EINVAL; return 0; }
        const u8 *b = src;
        int oct = bits == 0 ? 1 : (bits + 7) / 8;
        char t[32];
        int n = 0;
        for (int i = 0; i < oct; i++) n += snprintf(t + n, sizeof t - (size_t)n, i ? ".%u" : "%u", b[i]);
        snprintf(t + n, sizeof t - (size_t)n, "/%d", bits);
        if (strlen(t) + 1 > size) { cx_errno = 28; return 0; }   /* ENOSPC */
        strlcpy(dst, t, size);
        return dst;
    }
    if (af == 30) {
        if (bits < 0 || bits > 128) { cx_errno = CX_EINVAL; return 0; }
        u8 a[16];
        memcpy(a, src, 16);
        for (int i = bits; i < 128; i++) a[i / 8] &= (u8)~(0x80 >> (i % 8));   /* zera os bits de host */
        char t[64];
        if (!inet_ntop(30, a, t, sizeof t)) return 0;
        size_t l = strlen(t);
        snprintf(t + l, sizeof t - l, "/%d", bits);
        if (strlen(t) + 1 > size) { cx_errno = 28; return 0; }
        strlcpy(dst, t, size);
        return dst;
    }
    cx_errno = 47;   /* EAFNOSUPPORT */
    return 0;
}
/* número de rede (ordem do host) em octetos, sem os octetos zero à esquerda; 0 vira "0.0.0.0" */
char *inet_neta(u32 src, char *dst, size_t size) {
    char t[20];
    int n = 0, comecou = 0;
    for (int s = 24; s >= 0; s -= 8) {
        u32 o = (src >> s) & 0xff;
        if (!o && !comecou && s) continue;
        n += snprintf(t + n, sizeof t - (size_t)n, comecou ? ".%u" : "%u", o);
        comecou = 1;
    }
    if (!src) strlcpy(t, "0.0.0.0", sizeof t);
    if (strlen(t) + 1 > size) { cx_errno = 28; return 0; }
    strlcpy(dst, t, size);
    return dst;
}
/* NSAP: "0x47.0005.80ff..." (pontos opcionais) <-> binário */
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
u32 inet_nsap_addr(const char *a, u8 *bin, int maxlen) {
    if (a[0] != '0' || (a[1] != 'x' && a[1] != 'X')) return 0;
    a += 2;
    int n = 0;
    while (*a && n < maxlen) {
        if (*a == '.' || *a == '+' || *a == '/') { a++; continue; }
        int h = hexval((unsigned char)a[0]), l = a[1] ? hexval((unsigned char)a[1]) : -1;
        if (h < 0 || l < 0) return 0;
        bin[n++] = (u8)(h * 16 + l);
        a += 2;
    }
    return *a ? 0 : (u32)n;
}
char *inet_nsap_ntoa(int len, const u8 *bin, char *ascii) {
    static char tmp[2 + 255 * 3 + 1];
    char *s = ascii ? ascii : tmp, *p = s;
    static const char hx[] = "0123456789ABCDEF";
    if (len > 255) len = 255;
    *p++ = '0'; *p++ = 'x';
    for (int i = 0; i < len; i++) {
        *p++ = hx[bin[i] >> 4]; *p++ = hx[bin[i] & 15];
        if (((i % 2) == 0 && i + 1 < len)) *p++ = '.';   /* um ponto depois do 1º byte e a cada 2 */
    }
    *p = 0;
    return s;
}

/* sockaddr_dl (net/if_dl.h): len, family (18), index, type, nlen, alen, slen, data[12] (nome e depois endereço) */
typedef struct { u8 len, family; u16 index; u8 type, nlen, alen, slen; char data[12]; } sdl_t;
/* "nome:xx.xx.xx" ou só "xx.xx.xx" (separadores '.', ':' depois do nome) */
void link_addr(const char *addr, sdl_t *sdl) {
    u8 len = sdl->len < 8 ? (u8)sizeof *sdl : sdl->len;
    memset(sdl, 0, len);
    sdl->len = len; sdl->family = 18;
    char *cp = sdl->data, *fim = (char *)sdl + len;
    const char *dp = 0;
    for (const char *q = addr; *q; q++) if (*q == ':') { dp = q; break; }
    if (dp) {
        int nl = 0;
        for (const char *q = addr; q < dp && cp < fim; q++, nl++) *cp++ = *q;
        sdl->nlen = (u8)nl;
        addr = dp + 1;
    }
    int byte = 0, metade = 0, alen = 0;
    for (;; addr++) {
        int c = (unsigned char)*addr, h = hexval(c);
        if (h >= 0) { byte = byte * 16 + h; metade = 1; continue; }
        if (metade && cp < fim) { *cp++ = (char)byte; alen++; }
        byte = 0; metade = 0;
        if (!c) break;
        if (c != '.' && c != ':') break;
    }
    sdl->alen = (u8)alen;
}
/* AF_INET (2) e AF_LINK (18) */
char *addr2ascii(int af, const void *addrp, int len, char *buf) {
    static char b[64];
    char *r = buf ? buf : b;
    if (af == 2 && len == 4) return inet_ntop(2, addrp, r, 64) ? r : 0;
    if (af == 18) { strlcpy(r, link_ntoa(addrp), 64); return r; }
    cx_errno = 47;
    return 0;
}
int ascii2addr(int af, const char *ascii, void *result) {
    if (af == 2) return inet_aton(ascii, result) ? 4 : -1;
    if (af == 18) {
        sdl_t *s = result;
        s->len = sizeof *s;
        link_addr(ascii, s);
        return s->len;
    }
    cx_errno = 47;
    return -1;
}
