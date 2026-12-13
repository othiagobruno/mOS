/*
 * mOS libSystem — libsystem_info, rede: opções e cabeçalho de roteamento do IPv6 (RFC 3542 inet6_opt_* e inet6_rth_*
 * e a API antiga da RFC 2292 inet6_option_* e inet6_rthdr_*, sobre cmsghdr), os endereços multicast in6addr_*,
 * ether_aton/ether_line/ether_ntohost/ether_hostton (/etc/ethers), herror, getipnodebyname/addr + freehostent,
 * gethostent (/etc/hosts), getnetent/getnetbyname/getnetbyaddr (/etc/networks) e ntohl.
 * Código próprio, escrito a partir das RFCs e de <netinet6/in6.h>/<netdb.h> do SDK.
 */
#include "sys.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
char *strdup(const char *s);
int strcmp(const char *a, const char *b);
int strcasecmp(const char *a, const char *b);
unsigned long strtoul(const char *s, char **e, int b);
void *fopen(const char *p, const char *m);
char *fgets(char *b, int n, void *f);
int fclose(void *f);
int fprintf(void *f, const char *fmt, ...);
extern void *__stderrp;
extern int h_errno;
const char *hstrerror(int e);
int inet_pton(int af, const char *src, void *dst);

/* ================================================================ RFC 3542: opções Hop-by-Hop / Destination */
/* opção: tipo, tamanho, dados. Pad1 = 0 (um byte), PadN = 1 */
static void poe_pad(u8 *p, int n) {
    if (n <= 0) return;
    if (n == 1) { p[0] = 0; return; }
    p[0] = 1; p[1] = (u8)(n - 2);
    memset(p + 2, 0, (size_t)(n - 2));
}
int inet6_opt_init(void *ext, u32 extlen) {
    if (ext) {
        if (extlen < 8 || (extlen & 7)) return -1;
        ((u8 *)ext)[1] = (u8)((extlen >> 3) - 1);   /* ip6e_len, em unidades de 8 bytes sem contar as primeiras 8 */
    }
    return 2;
}
int inet6_opt_append(void *ext, u32 extlen, int off, u8 type, u32 len, u8 align, void **data) {
    if (off < 2 || type < 2 || len > 255) return -1;
    if (align != 1 && align != 2 && align != 4 && align != 8) return -1;
    if (align > len) return -1;
    int pad = (int)((align - ((u32)off + 2) % align) % align);
    int fim = off + pad + 2 + (int)len;
    if (ext) {
        if ((u32)fim > extlen) return -1;
        u8 *p = (u8 *)ext + off;
        poe_pad(p, pad);
        p += pad;
        p[0] = type; p[1] = (u8)len;
        if (data) *data = p + 2;
    }
    return fim;
}
int inet6_opt_finish(void *ext, u32 extlen, int off) {
    int fim = (off + 7) & ~7;
    if (ext) {
        if ((u32)fim > extlen) return -1;
        poe_pad((u8 *)ext + off, fim - off);
    }
    return fim;
}
int inet6_opt_set_val(void *data, int off, void *val, u32 vallen) { memcpy((u8 *)data + off, val, vallen); return off + (int)vallen; }
int inet6_opt_get_val(void *data, int off, void *val, u32 vallen) { memcpy(val, (u8 *)data + off, vallen); return off + (int)vallen; }
/* próxima opção depois de off (0 = a primeira); pula Pad1/PadN */
static int proxima(void *ext, u32 extlen, int off, int quer_tipo, u8 tipo_alvo, u8 *tipo, u32 *len, void **data) {
    u8 *b = ext;
    if (!ext || extlen < 2) return -1;
    u32 total = ((u32)b[1] + 1) * 8;
    if (total > extlen) total = extlen;
    u32 i = off == 0 ? 2 : (u32)off;
    while (i < total) {
        if (b[i] == 0) { i++; continue; }
        if (i + 2 > total) return -1;
        u32 l = b[i + 1];
        if (i + 2 + l > total) return -1;
        if (b[i] != 1 && (!quer_tipo || b[i] == tipo_alvo)) {
            if (tipo) *tipo = b[i];
            if (len) *len = l;
            if (data) *data = b + i + 2;
            return (int)(i + 2 + l);
        }
        i += 2 + l;
    }
    return -1;
}
int inet6_opt_next(void *ext, u32 extlen, int off, u8 *tipo, u32 *len, void **data) { return proxima(ext, extlen, off, 0, 0, tipo, len, data); }
int inet6_opt_find(void *ext, u32 extlen, int off, u8 tipo, u32 *len, void **data) { return proxima(ext, extlen, off, 1, tipo, 0, len, data); }

/* ================================================================ RFC 3542: cabeçalho de roteamento tipo 0 */
/* ip6_rthdr0: nxt, len (unidades de 8), type, segleft, 4 reservados, depois os endereços de 16 bytes */
u32 inet6_rth_space(int type, int segs) {
    if (type != 0 || segs < 0 || segs > 127) return 0;
    return 8u + (u32)segs * 16u;
}
void *inet6_rth_init(void *bp, u32 bplen, int type, int segs) {
    u32 t = inet6_rth_space(type, segs);
    if (!t || bplen < t || !bp) return 0;
    memset(bp, 0, t);
    u8 *h = bp;
    h[1] = (u8)(segs * 2);
    h[2] = 0;
    return bp;
}
int inet6_rth_add(void *bp, const void *addr) {
    u8 *h = bp;
    if (h[2] != 0 || h[3] >= h[1] / 2) return -1;
    memcpy(h + 8 + (u32)h[3] * 16, addr, 16);
    h[3]++;
    return 0;
}
int inet6_rth_segments(const void *bp) { const u8 *h = bp; return h[2] == 0 ? h[1] / 2 : -1; }
void *inet6_rth_getaddr(const void *bp, int i) {
    const u8 *h = bp;
    if (h[2] != 0 || i < 0 || i >= h[1] / 2) return 0;
    return (void *)(h + 8 + (u32)i * 16);
}
int inet6_rth_reverse(const void *in, void *out) {
    const u8 *a = in;
    u8 *b = out;
    if (a[2] != 0) return -1;
    int n = a[1] / 2;
    u8 tmp[16];
    if (in != out) memcpy(b, a, 8);
    for (int i = 0, j = n - 1; i <= j; i++, j--) {
        memcpy(tmp, a + 8 + i * 16, 16);
        memcpy(b + 8 + i * 16, a + 8 + j * 16, 16);
        memcpy(b + 8 + j * 16, tmp, 16);
    }
    b[3] = (u8)n;
    return 0;
}

/* ================================================================ RFC 2292 (API antiga, sobre cmsghdr) */
/* cmsghdr do macOS: cmsg_len (u32), cmsg_level, cmsg_type; dados alinhados a 4 (CMSG_DATA = +12) */
typedef struct { u32 len; int level, type; } cmsg_t;
#define AL4(n) (((n) + 3u) & ~3u)
#define CMSG_DADOS(c) ((u8 *)(c) + AL4(sizeof(cmsg_t)))
#define CMSG_ESPACO(l) (AL4(sizeof(cmsg_t)) + AL4(l))
#define CMSG_TAM(l) (AL4(sizeof(cmsg_t)) + (l))
enum { IPPROTO_IPV6_ = 41, IPV6_2292RTHDR_ = 24 };

int inet6_option_space(int nbytes) { return (int)CMSG_ESPACO(((u32)nbytes + 2 + 7) & ~7u); }
int inet6_option_init(void *bp, void **cmsgp, int type) {
    cmsg_t *c = bp;
    if (!bp || !cmsgp) return -1;
    c->level = IPPROTO_IPV6_;
    c->type = type;
    c->len = CMSG_TAM(0);
    *cmsgp = c;
    return 0;
}
/* reserva no cmsg uma opção de datalen bytes (dados alinhados a multx com deslocamento plusy, RFC 2292 6.3) */
static u8 *reserva(cmsg_t *c, int datalen, int multx, int plusy, int tem_cab) {
    if ((multx != 1 && multx != 2 && multx != 4 && multx != 8) || plusy < 0 || plusy > 7) return 0;
    u8 *eh = CMSG_DADOS(c), *bp = (u8 *)c + c->len;
    if (bp == eh) { eh[0] = 0; eh[1] = 0; bp += 2; c->len += 2; }   /* primeiro: nxt e len do cabeçalho */
    u32 o = (u32)(bp - eh);
    /* o primeiro byte dos dados (depois de tipo e tamanho, se tem_cab) cai em multx*k + plusy */
    u32 inicio = o + (tem_cab ? 2u : 0u);
    int pad = (int)(((u32)plusy - inicio % (u32)multx + (u32)multx * 8) % (u32)multx);
    poe_pad(bp, pad);
    bp += pad; c->len += (u32)pad;
    u8 *op = bp;
    int tam = datalen + (tem_cab ? 2 : 0);
    bp += tam; c->len += (u32)tam;
    o = (u32)(bp - eh);
    int pad2 = (int)(((o + 7) & ~7u) - o);
    poe_pad(bp, pad2);
    c->len += (u32)pad2;
    bp += pad2;
    eh[1] = (u8)(((u32)(bp - eh) >> 3) - 1);
    return op;
}
int inet6_option_append(void *cmsg, const u8 *typep, int multx, int plusy) {
    int l = typep[0] == 0 ? 1 : typep[1] + 2;
    u8 *op = reserva(cmsg, l, multx, plusy, 0);
    if (!op) return -1;
    memcpy(op, typep, (size_t)l);
    return 0;
}
u8 *inet6_option_alloc(void *cmsg, int datalen, int multx, int plusy) {
    if (datalen < 0 || datalen > 255) return 0;
    u8 *op = reserva(cmsg, datalen, multx, plusy, 1);
    if (!op) return 0;
    op[1] = (u8)datalen;   /* o tipo (op[0]) o chamador preenche */
    return op;
}
static int opcao_seguinte(const cmsg_t *c, u8 **tptrp, int quer, int alvo) {
    const u8 *eh = CMSG_DADOS(c);
    if (c->level != IPPROTO_IPV6_ || c->len < CMSG_TAM(2)) return -1;
    u32 total = ((u32)eh[1] + 1) * 8;
    if (CMSG_TAM(total) > c->len) return -1;
    u32 i = *tptrp ? (u32)(*tptrp - eh) : 2;
    if (*tptrp) i += eh[i] == 0 ? 1 : 2u + eh[i + 1];   /* passa a opção devolvida antes */
    while (i < total) {
        if (eh[i] == 0) { i++; continue; }
        if (i + 2 > total || i + 2 + eh[i + 1] > total) { *tptrp = 0; return -1; }
        if (eh[i] != 1 && (!quer || eh[i] == alvo)) { *tptrp = (u8 *)eh + i; return 0; }
        i += 2u + eh[i + 1];
    }
    *tptrp = 0;
    return -1;
}
int inet6_option_next(const void *cmsg, u8 **tptrp) { return opcao_seguinte(cmsg, tptrp, 0, 0); }
int inet6_option_find(const void *cmsg, u8 **tptrp, int type) { return opcao_seguinte(cmsg, tptrp, 1, type); }

/* cabeçalho de roteamento pela API antiga: os bits "strict" de cada salto ficam nos 4 bytes reservados */
u32 inet6_rthdr_space(int type, int segs) {
    if (type != 0 || segs < 1 || segs > 23) return 0;
    return CMSG_ESPACO(8u + (u32)segs * 16u);
}
void *inet6_rthdr_init(void *bp, int type) {
    cmsg_t *c = bp;
    if (!bp || type != 0) return 0;
    c->level = IPPROTO_IPV6_;
    c->type = IPV6_2292RTHDR_;
    c->len = CMSG_TAM(8);
    memset(CMSG_DADOS(c), 0, 8);
    return c;
}
int inet6_rthdr_add(void *cmsg, const void *addr, u32 flags) {
    cmsg_t *c = cmsg;
    u8 *h = CMSG_DADOS(c);
    if (h[2] != 0 || flags > 1 || h[3] >= 23) return -1;
    if (flags) h[4 + (h[3] + 1) / 8] |= (u8)(0x80 >> ((h[3] + 1) % 8));   /* bit do salto, contando o primeiro */
    memcpy(h + 8 + (u32)h[3] * 16, addr, 16);
    h[3]++;
    h[1] = (u8)(h[3] * 2);
    c->len += 16;
    return 0;
}
int inet6_rthdr_lasthop(void *cmsg, u32 flags) {
    u8 *h = CMSG_DADOS((cmsg_t *)cmsg);
    if (h[2] != 0 || flags > 1 || h[3] > 23) return -1;
    if (flags) h[4 + (h[3] + 1) / 8] |= (u8)(0x80 >> ((h[3] + 1) % 8));
    return 0;
}
int inet6_rthdr_segments(const void *cmsg) {
    const u8 *h = CMSG_DADOS((const cmsg_t *)cmsg);
    if (h[2] != 0) return -1;
    return h[1] / 2;
}
/* índice de 1 a segments, como na RFC 2292 */
void *inet6_rthdr_getaddr(void *cmsg, int i) {
    u8 *h = CMSG_DADOS((cmsg_t *)cmsg);
    if (h[2] != 0 || i < 1 || i > h[1] / 2) return 0;
    return h + 8 + (u32)(i - 1) * 16;
}
int inet6_rthdr_getflags(const void *cmsg, int i) {
    const u8 *h = CMSG_DADOS((const cmsg_t *)cmsg);
    if (h[2] != 0 || i < 0 || i > h[1] / 2) return -1;
    return (h[4 + i / 8] & (0x80 >> (i % 8))) ? 1 : 0;
}

/* ================================================================ endereços multicast (RFC 4291) */
typedef struct { u8 b[16]; } in6_t;
const in6_t in6addr_nodelocal_allnodes = {{0xff, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x01}};
const in6_t in6addr_linklocal_allnodes = {{0xff, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x01}};
const in6_t in6addr_linklocal_allrouters = {{0xff, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x02}};
const in6_t in6addr_linklocal_allv2routers = {{0xff, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x16}};

u32 ntohl(u32 v) { return __builtin_bswap32(v); }

/* ================================================================ Ethernet */
typedef struct { u8 octet[6]; } ether_t;
static int hexd(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
/* "x:x:x:x:x:x" (1 ou 2 dígitos hex por byte); devolve o fim ou NULL */
static const char *le_mac(const char *s, ether_t *e) {
    for (int i = 0; i < 6; i++) {
        int a = hexd((unsigned char)*s);
        if (a < 0) return 0;
        s++;
        int b = hexd((unsigned char)*s);
        if (b >= 0) { a = a * 16 + b; s++; }
        e->octet[i] = (u8)a;
        if (i < 5) { if (*s != ':') return 0; s++; }
    }
    return s;
}
ether_t *ether_aton(const char *s) {
    static ether_t e;
    const char *f = s ? le_mac(s, &e) : 0;
    return f && (*f == 0 || *f == ' ' || *f == '\t' || *f == '\n') ? &e : 0;
}
/* linha de /etc/ethers: "<mac> <nome>"; '#' começa comentário */
int ether_line(const char *l, ether_t *e, char *host) {
    while (*l == ' ' || *l == '\t') l++;
    const char *f = le_mac(l, e);
    if (!f || (*f != ' ' && *f != '\t')) return -1;
    while (*f == ' ' || *f == '\t') f++;
    int n = 0;
    while (*f && *f != ' ' && *f != '\t' && *f != '\n' && *f != '#' && n < 255) host[n++] = *f++;
    host[n] = 0;
    return n ? 0 : -1;
}
static int procura_ethers(const char *nome, ether_t *e, char *host_saida) {
    void *f = fopen("/etc/ethers", "r");
    if (!f) return -1;
    char l[512], h[256];
    ether_t t;
    int r = -1;
    while (r && fgets(l, sizeof l, f)) {
        if (ether_line(l, &t, h) != 0) continue;
        if (nome && !strcmp(h, nome)) { *e = t; r = 0; }
        else if (!nome && !memcmp(t.octet, e->octet, 6)) { memcpy(host_saida, h, strlen(h) + 1); r = 0; }
    }
    fclose(f);
    return r;
}
int ether_ntohost(char *host, const ether_t *e) { ether_t t = *e; return procura_ethers(0, &t, host); }
int ether_hostton(const char *host, ether_t *e) { return procura_ethers(host, e, 0); }

/* ================================================================ hostent */
struct hostent { char *h_name; char **h_aliases; int h_addrtype; int h_length; char **h_addr_list; };
struct hostent *gethostbyname2(const char *name, int af);
struct hostent *gethostbyaddr(const void *a, u32 len, int af);

void herror(const char *s) {
    if (s && *s) fprintf(__stderrp, "%s: %s\n", s, hstrerror(h_errno));
    else fprintf(__stderrp, "%s\n", hstrerror(h_errno));
}
static int conta(char **v) { int n = 0; while (v && v[n]) n++; return n; }
/* cópia funda numa só alocação (freehostent libera tudo de uma vez) */
static struct hostent *copia_he(const struct hostent *h) {
    int na = conta(h->h_aliases), nd = conta(h->h_addr_list);
    size_t t = sizeof *h + (size_t)(na + 1 + nd + 1) * sizeof(char *) + strlen(h->h_name ? h->h_name : "") + 1 + (size_t)nd * (size_t)h->h_length;
    for (int i = 0; i < na; i++) t += strlen(h->h_aliases[i]) + 1;
    struct hostent *r = malloc(t);
    if (!r) return 0;
    char **pa = (char **)(r + 1), **pd = pa + na + 1;
    char *p = (char *)(pd + nd + 1);
    r->h_addrtype = h->h_addrtype; r->h_length = h->h_length;
    r->h_aliases = pa; r->h_addr_list = pd;
    for (int i = 0; i < nd; i++) { memcpy(p, h->h_addr_list[i], (size_t)h->h_length); pd[i] = p; p += h->h_length; }
    pd[nd] = 0;
    size_t l = strlen(h->h_name ? h->h_name : "") + 1;
    memcpy(p, h->h_name ? h->h_name : "", l); r->h_name = p; p += l;
    for (int i = 0; i < na; i++) { l = strlen(h->h_aliases[i]) + 1; memcpy(p, h->h_aliases[i], l); pa[i] = p; p += l; }
    pa[na] = 0;
    return r;
}
void freehostent(struct hostent *h) { free(h); }
/* AI_V4MAPPED (0x800) com af=AF_INET6: sem endereço IPv6, devolve os IPv4 como ::ffff:a.b.c.d */
struct hostent *getipnodebyname(const char *name, int af, int flags, int *err) {
    struct hostent *h = gethostbyname2(name, af);
    if (!h && af == 30 && (flags & 0x800)) {
        struct hostent *h4 = gethostbyname2(name, 2);
        if (h4) {
            u8 m[16][16];
            char *pd[17];
            int n = 0;
            for (; h4->h_addr_list[n] && n < 16; n++) {
                memset(m[n], 0, 10); m[n][10] = m[n][11] = 0xff;
                memcpy(m[n] + 12, h4->h_addr_list[n], 4);
                pd[n] = (char *)m[n];
            }
            pd[n] = 0;
            struct hostent t = {h4->h_name, h4->h_aliases, 30, 16, pd};
            struct hostent *r = copia_he(&t);
            if (err) *err = r ? 0 : -1;
            return r;
        }
    }
    if (!h) { if (err) *err = h_errno; return 0; }
    struct hostent *r = copia_he(h);
    if (err) *err = r ? 0 : -1;   /* NETDB_INTERNAL */
    return r;
}
struct hostent *getipnodebyaddr(const void *src, size_t len, int af, int *err) {
    struct hostent *h = gethostbyaddr(src, (u32)len, af);
    if (!h) { if (err) *err = h_errno; return 0; }
    struct hostent *r = copia_he(h);
    if (err) *err = r ? 0 : -1;
    return r;
}

/* ---- /etc/hosts: "<endereço> <nome> [apelidos...]" */
static void *hosts_f;
static int hosts_manter;
static struct hostent hent;
static char hent_linha[512], hent_end[16];
static char *hent_al[36], *hent_lista[2];
void sethostent(int stay) { if (!hosts_f) hosts_f = fopen("/etc/hosts", "r"); else { fclose(hosts_f); hosts_f = fopen("/etc/hosts", "r"); } hosts_manter = stay; }
void endhostent(void) { if (hosts_f) fclose(hosts_f); hosts_f = 0; hosts_manter = 0; }
static int separa(char *l, char **v, int max) {
    int n = 0;
    for (char *p = l; *p && n < max;) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') *p++ = 0;
        if (!*p || *p == '#') { *p = 0; break; }
        v[n++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != '#') p++;
        if (*p == '#') { *p = 0; break; }
    }
    return n;
}
struct hostent *gethostent(void) {
    if (!hosts_f && !(hosts_f = fopen("/etc/hosts", "r"))) return 0;
    while (fgets(hent_linha, sizeof hent_linha, hosts_f)) {
        char *v[36];
        int n = separa(hent_linha, v, 35);
        if (n < 2) continue;
        int af = 2, len = 4;
        if (inet_pton(2, v[0], hent_end) != 1) { if (inet_pton(30, v[0], hent_end) != 1) continue; af = 30; len = 16; }
        hent.h_name = v[1];
        for (int i = 2; i < n; i++) hent_al[i - 2] = v[i];
        hent_al[n - 2] = 0;
        hent.h_aliases = hent_al;
        hent.h_addrtype = af; hent.h_length = len;
        hent_lista[0] = hent_end; hent_lista[1] = 0;
        hent.h_addr_list = hent_lista;
        return &hent;
    }
    return 0;
}

/* ---- /etc/networks: "<nome> <rede> [apelidos...]" */
struct netent { char *n_name; char **n_aliases; int n_addrtype; u32 n_net; };
static void *nets_f;
static struct netent nent;
static char nent_linha[512];
static char *nent_al[36];
void setnetent(int stay) { (void)stay; if (nets_f) fclose(nets_f); nets_f = fopen("/etc/networks", "r"); }
void endnetent(void) { if (nets_f) fclose(nets_f); nets_f = 0; }
/* "a.b.c" -> número da rede sem os octetos a zero à direita, como inet_network */
static int le_rede(const char *s, u32 *out) {
    u32 v = 0; int partes = 0;
    while (*s) {
        char *e; unsigned long x = strtoul(s, &e, 0);
        if (e == s || x > 255 || partes == 4) return 0;
        v = (v << 8) | (u32)x; partes++;
        s = e;
        if (*s == '.') s++; else if (*s) return 0;
    }
    if (!partes) return 0;
    *out = v;
    return 1;
}
struct netent *getnetent(void) {
    if (!nets_f && !(nets_f = fopen("/etc/networks", "r"))) return 0;
    while (fgets(nent_linha, sizeof nent_linha, nets_f)) {
        char *v[36];
        int n = separa(nent_linha, v, 35);
        if (n < 2 || !le_rede(v[1], &nent.n_net)) continue;
        nent.n_name = v[0];
        for (int i = 2; i < n; i++) nent_al[i - 2] = v[i];
        nent_al[n - 2] = 0;
        nent.n_aliases = nent_al;
        nent.n_addrtype = 2;
        return &nent;
    }
    return 0;
}
struct netent *getnetbyname(const char *name) {
    struct netent *r;
    setnetent(0);
    while ((r = getnetent())) {
        if (!strcasecmp(r->n_name, name)) break;
        int ok = 0;
        for (char **a = r->n_aliases; *a && !ok; a++) ok = !strcasecmp(*a, name);
        if (ok) break;
    }
    endnetent();
    return r;
}
struct netent *getnetbyaddr(u32 net, int type) {
    struct netent *r;
    setnetent(0);
    while ((r = getnetent())) if (r->n_addrtype == type && r->n_net == net) break;
    endnetent();
    return r;
}
