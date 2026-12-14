/*
 * mOS libSystem — o HTTP do libcups (cups/http.h): conexões HTTP/1.1 de cliente e de servidor sobre os sockets
 * do libSystem (pedido, campos, Content-Length e chunked, keep-alive, Expect, cookies), endereços
 * (httpAddr*), base64, MD5 do Digest, datas do RFC 1123, os textos de estado e os URIs. TLS não existe no libcups
 * do mOS: pedir HTTP_ENCRYPTION_REQUIRED/ALWAYS falha a conexão. Sem cupsd, conectar ao servidor do CUPS falha
 * como num Mac sem o serviço (ECONNREFUSED/ENOENT).
 */
#include "cups_onda13.h"

struct hostent *gethostbyname(const char *n);
void (*signal(int s, void (*h)(int)))(int);
unsigned char *CC_MD5(const void *d, unsigned n, unsigned char *md);

/* "hh:mm:ss" */
static int le_hms(const char *s, int *h, int *m, int *sec) {
    int v[3] = {0, 0, 0}, i = 0;
    for (; i < 3; i++) {
        if (!(*s >= '0' && *s <= '9')) return 0;
        while (*s >= '0' && *s <= '9') v[i] = v[i] * 10 + (*s++ - '0');
        if (i < 2) { if (*s != ':') return 0; s++; }
    }
    *h = v[0]; *m = v[1]; *sec = v[2];
    return 1;
}
/* IPv4 em notação de pontos, sem nada depois */
static int le_ipv4(const char *s, unsigned *a, unsigned *b, unsigned *c, unsigned *d) {
    unsigned v[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; i++) {
        if (!(*s >= '0' && *s <= '9')) return 0;
        while (*s >= '0' && *s <= '9') { v[i] = v[i] * 10 + (unsigned)(*s++ - '0'); if (v[i] > 255) return 0; }
        if (i < 3) { if (*s != '.') return 0; s++; }
    }
    if (*s) return 0;
    *a = v[0]; *b = v[1]; *c = v[2]; *d = v[3];
    return 1;
}

#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif
#define TAMB 32768
struct _http_s {
    int fd, bloqueante, erro, servidor;
    time_t atividade;
    http_state_t estado;
    http_status_t status, expect;
    http_version_t versao;
    http_keepalive_t keepalive;
    http_encryption_t cifra;
    http_encoding_t codificacao;
    off_t restante;
    char host[HTTP_MAX_HOST];
    int porta;
    http_addrlist_t *enderecos, *atual;
    char *campos[HTTP_FIELD_MAX], *padroes[HTTP_FIELD_MAX];
    char *cookie, *auth;
    char rbuf[TAMB];
    int rusado;
    char wbuf[TAMB];
    int wusado;
    double timeout;
    http_timeout_cb_t tcb;
    void *tdados;
    cups_array_t *credenciais;
    bearer_token_callback_t token_cb;               /* cupsSetBearerTokenCB */
    void *token_dado;
};

static const char *const cups13_nomes_campos[HTTP_FIELD_MAX] = {
    "Accept-Language", "Accept-Ranges", "Authorization", "Connection", "Content-Encoding", "Content-Language",
    "Content-Length", "Content-Location", "Content-MD5", "Content-Range", "Content-Type", "Content-Version", "Date",
    "Host", "If-Modified-Since", "If-Unmodified-since", "Keep-Alive", "Last-Modified", "Link", "Location", "Range",
    "Referer", "Retry-After", "Transfer-Encoding", "Upgrade", "User-Agent", "WWW-Authenticate", "Accept-Encoding",
    "Allow", "Server", "Authentication-Info",
};

/* ================================================================ textos */
http_field_t httpFieldValue(const char *nome) {
    if (!nome) return HTTP_FIELD_UNKNOWN;
    for (int i = 0; i < HTTP_FIELD_MAX; i++) if (!strcasecmp(nome, cups13_nomes_campos[i])) return (http_field_t)i;
    return HTTP_FIELD_UNKNOWN;
}
const char *httpStateString(http_state_t st) {
    static const char *const n[] = {"HTTP_STATE_ERROR", "HTTP_STATE_WAITING", "HTTP_STATE_OPTIONS", "HTTP_STATE_GET",
        "HTTP_STATE_GET_SEND", "HTTP_STATE_HEAD", "HTTP_STATE_POST", "HTTP_STATE_POST_RECV", "HTTP_STATE_POST_SEND",
        "HTTP_STATE_PUT", "HTTP_STATE_PUT_RECV", "HTTP_STATE_DELETE", "HTTP_STATE_TRACE", "HTTP_STATE_CONNECT",
        "HTTP_STATE_STATUS", "HTTP_STATE_UNKNOWN_METHOD", "HTTP_STATE_UNKNOWN_VERSION"};
    return (int)st >= -1 && (int)st <= HTTP_STATE_UNKNOWN_VERSION ? n[st + 1] : "HTTP_STATE_???";
}
const char *httpStatus(http_status_t s) {
    switch ((int)s) {
    case -1: return strerror(errno);
    case 100: return "Continue";
    case 101: return "Switching Protocols";
    case 200: return "OK";
    case 201: return "Created";
    case 202: return "Accepted";
    case 204: return "No Content";
    case 301: return "Moved Permanently";
    case 302: return "Found";
    case 303: return "See Other";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 413: return "Request Entity Too Large";
    case 414: return "URI Too Long";
    case 417: return "Expectation Failed";
    case 426: return "Upgrade Required";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    case 503: return "Service Unavailable";
    case 505: return "HTTP Version Not Supported";
    case 1000: return "Authorization canceled";
    case 1001: return "PKI error";
    case 1002: return "Web interface is disabled";
    default: return "Unknown";
    }
}
const char *httpURIStatusString(http_uri_status_t s) {
    switch ((int)s) {
    case -8: return "URI too large";
    case -7: return "Bad arguments to function";
    case -6: return "Bad resource in URI";
    case -5: return "Bad port number in URI";
    case -4: return "Bad hostname/address in URI";
    case -3: return "Bad username in URI";
    case -2: return "Bad scheme in URI";
    case -1: return "Bad/empty URI";
    case 0: return "OK";
    case 1: return "Missing scheme in URI";
    case 2: return "Unknown scheme in URI";
    case 3: return "Missing resource in URI";
    default: return "Unknown";
    }
}

/* ================================================================ base64 */
static const char cups13_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
char *httpEncode64_2(char *out, int outlen, const char *in, int inlen) {
    if (!out || outlen < 1 || !in) return 0;
    char *o = out, *fim = out + outlen - 1;
    const unsigned char *p = (const unsigned char *)in;
    for (int i = 0; i < inlen; i += 3) {
        unsigned v = (unsigned)p[i] << 16 | (i + 1 < inlen ? (unsigned)p[i + 1] << 8 : 0) | (i + 2 < inlen ? p[i + 2] : 0);
        char q[4] = {cups13_b64[(v >> 18) & 63], cups13_b64[(v >> 12) & 63], i + 1 < inlen ? cups13_b64[(v >> 6) & 63] : '=', i + 2 < inlen ? cups13_b64[v & 63] : '='};
        for (int k = 0; k < 4; k++) if (o < fim) *o++ = q[k];
    }
    *o = 0;
    return out;
}
char *httpEncode64(char *out, const char *in) { return httpEncode64_2(out, 512, in, in ? (int)strlen(in) : 0); }
static int b64v(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}
char *httpDecode64_2(char *out, int *outlen, const char *in) {
    if (!out || !outlen || *outlen < 1 || !in) return 0;
    int n = 0, max = *outlen, pos = 0;
    unsigned acc = 0;
    for (; *in && *in != '='; in++) {
        int v = b64v((unsigned char)*in);
        if (v < 0) continue;                                   /* espaços e quebras são ignorados */
        acc = acc << 6 | (unsigned)v;
        if (++pos == 4) {
            for (int k = 2; k >= 0; k--) if (n < max - 1 + (k == 0 ? 0 : 0)) { if (n < max) out[n++] = (char)(acc >> (8 * k)); }
            acc = 0; pos = 0;
        }
    }
    if (pos >= 2) { if (n < max) out[n++] = (char)(acc >> (pos == 3 ? 10 : 4)); }
    if (pos == 3) { if (n < max) out[n++] = (char)(acc >> 2); }
    if (n < max) out[n] = 0;
    *outlen = n;
    return out;
}
char *httpDecode64(char *out, const char *in) { int n = 512; return httpDecode64_2(out, &n, in); }

/* ================================================================ MD5 (Digest) */
char *httpMD5String(const unsigned char *s, char md5[33]) {
    static const char hex[] = "0123456789abcdef";
    if (!s || !md5) return 0;
    for (int i = 0; i < 16; i++) { md5[2 * i] = hex[s[i] >> 4]; md5[2 * i + 1] = hex[s[i] & 15]; }
    md5[32] = 0;
    return md5;
}
char *httpMD5(const char *user, const char *realm, const char *pass, char md5[33]) {
    if (!user || !realm || !pass || !md5) return 0;
    char b[1024];
    unsigned char s[16];
    int n = snprintf(b, sizeof b, "%s:%s:%s", user, realm, pass);
    CC_MD5(b, (unsigned)(n < (int)sizeof b ? n : (int)sizeof b - 1), s);
    return httpMD5String(s, md5);
}
char *httpMD5Final(const char *nonce, const char *metodo, const char *rec, char md5[33]) {
    if (!nonce || !metodo || !rec || !md5) return 0;
    char b[1024], a2[33];
    unsigned char s[16];
    int n = snprintf(b, sizeof b, "%s:%s", metodo, rec);
    CC_MD5(b, (unsigned)(n < (int)sizeof b ? n : (int)sizeof b - 1), s);
    httpMD5String(s, a2);
    n = snprintf(b, sizeof b, "%s:%s:%s", md5, nonce, a2);
    CC_MD5(b, (unsigned)(n < (int)sizeof b ? n : (int)sizeof b - 1), s);
    return httpMD5String(s, md5);
}

/* ================================================================ datas (RFC 1123) */
static const char *const cups13_dias[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const cups13_meses[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char *httpGetDateString2(time_t t, char *s, int n) {
    if (!s || n <= 0) return 0;
    struct tm tm;
    gmtime_r(&t, &tm);
    snprintf(s, (size_t)n, "%s, %02d %s %d %02d:%02d:%02d GMT", cups13_dias[tm.tm_wday], tm.tm_mday, cups13_meses[tm.tm_mon],
             tm.tm_year + 1900, tm.tm_hour, tm.tm_min, tm.tm_sec);
    return s;
}
const char *httpGetDateString(time_t t) { static char b[256]; return httpGetDateString2(t, b, sizeof b); }
time_t httpGetDateTime(const char *s) {
    if (!s) return 0;
    while (*s && *s != ' ') s++;                     /* "Sun," */
    int dia = 0, ano = 0, h = 0, m = 0, sec = 0;
    char mes[16] = {0};
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') dia = dia * 10 + (*s++ - '0');
    while (*s == ' ' || *s == '-') s++;
    int k = 0;
    while (*s && *s != ' ' && *s != '-' && k < 15) mes[k++] = *s++;
    while (*s == ' ' || *s == '-') s++;
    while (*s >= '0' && *s <= '9') ano = ano * 10 + (*s++ - '0');
    while (*s == ' ') s++;
    le_hms(s, &h, &m, &sec);
    int im = -1;
    for (int i = 0; i < 12; i++) if (!strcasecmp(mes, cups13_meses[i])) im = i;
    if (im < 0 || !dia) return 0;
    if (ano < 100) ano += ano < 70 ? 2000 : 1900;
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = ano - 1900; tm.tm_mon = im; tm.tm_mday = dia;
    tm.tm_hour = h; tm.tm_min = m; tm.tm_sec = sec;
    return timegm(&tm);
}

/* ================================================================ URIs */
http_uri_status_t httpSchemeFromURI(const char *uri, char *esq, int n) {
    if (!uri || !esq || n <= 0) { if (esq && n > 0) *esq = 0; return HTTP_URI_STATUS_BAD_ARGUMENTS; }
    const char *p = uri;
    int k = 0;
    while (*p && *p != ':') {
        char c = *p++;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.')) { *esq = 0; return HTTP_URI_STATUS_BAD_SCHEME; }
        if (k + 1 < n) esq[k++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    }
    esq[k] = 0;
    if (*p != ':' || !k) { *esq = 0; return HTTP_URI_STATUS_MISSING_SCHEME; }
    return HTTP_URI_STATUS_OK;
}
void httpSeparate2(const char *uri, char *met, int ml, char *user, int ul, char *host, int hl, int *port, char *res, int rl) {
    httpSeparateURI(HTTP_URI_CODING_ALL, uri, met, ml, user, ul, host, hl, port, res, rl);
}
void httpSeparate(const char *uri, char *met, char *user, char *host, int *port, char *res) {
    httpSeparateURI(HTTP_URI_CODING_ALL, uri, met, 32, user, 256, host, 256, port, res, 256);   /* os tamanhos do CUPS 1.1 */
}
char *httpAssembleUUID(const char *srv, int porta, const char *nome, int num, char *b, size_t n) {
    if (!b || n < 46) { if (b && n) *b = 0; return b; }
    char d[1024];
    unsigned char s[16];
    int k = snprintf(d, sizeof d, "%s:%d:%s:%d:%04x:%04x", srv ? srv : "", porta, nome ? nome : "", num,
                     (unsigned)arc4random() & 0xffff, (unsigned)arc4random() & 0xffff);
    CC_MD5(d, (unsigned)(k < (int)sizeof d ? k : (int)sizeof d - 1), s);
    s[6] = (unsigned char)((s[6] & 0x0f) | 0x30);   /* versão 3 (MD5) */
    s[8] = (unsigned char)((s[8] & 0x3f) | 0x80);
    snprintf(b, n, "urn:uuid:%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7], s[8], s[9], s[10], s[11], s[12], s[13], s[14], s[15]);
    return b;
}

/* ================================================================ endereços */
int httpAddrFamily(http_addr_t *a) { return a ? a->addr.sa_family : 0; }
int httpAddrAny(const http_addr_t *a) {
    if (!a) return 0;
    if (a->addr.sa_family == AF_INET) return a->ipv4.sin_addr.s_addr == 0;
    if (a->addr.sa_family == AF_INET6) {
        for (int i = 0; i < 16; i++) if (a->ipv6.sin6_addr.__u6_addr.__u6_addr8[i]) return 0;
        return 1;
    }
    return 0;
}
int httpAddrLocalhost(const http_addr_t *a) {
    if (!a) return 1;                                 /* como no CUPS: sem endereço é local */
    if (a->addr.sa_family == AF_LOCAL) return 1;
    if (a->addr.sa_family == AF_INET) return (ntohl(a->ipv4.sin_addr.s_addr) & 0xff000000) == 0x7f000000;
    if (a->addr.sa_family == AF_INET6) {
        const unsigned char *b = a->ipv6.sin6_addr.__u6_addr.__u6_addr8;
        for (int i = 0; i < 15; i++) if (b[i]) return 0;
        return b[15] == 1;
    }
    return 0;
}
int httpAddrEqual(const http_addr_t *x, const http_addr_t *y) {
    if (!x && !y) return 1;
    if (!x || !y || x->addr.sa_family != y->addr.sa_family) return 0;
    if (x->addr.sa_family == AF_LOCAL) return !strcmp(x->un.sun_path, y->un.sun_path);
    if (x->addr.sa_family == AF_INET) return x->ipv4.sin_addr.s_addr == y->ipv4.sin_addr.s_addr;
    if (x->addr.sa_family == AF_INET6) return !memcmp(&x->ipv6.sin6_addr, &y->ipv6.sin6_addr, 16);
    return 0;
}
char *httpAddrString(const http_addr_t *a, char *s, int n) {
    if (!a || !s || n < 2) { if (s && n > 0) *s = 0; return 0; }
    if (a->addr.sa_family == AF_LOCAL) {
        snprintf(s, (size_t)n, "%s", a->un.sun_path[0] == '/' ? a->un.sun_path : "localhost");
    } else if (a->addr.sa_family == AF_INET) {
        unsigned v = ntohl(a->ipv4.sin_addr.s_addr);
        snprintf(s, (size_t)n, "%u.%u.%u.%u", v >> 24, (v >> 16) & 255, (v >> 8) & 255, v & 255);
    } else if (a->addr.sa_family == AF_INET6) {
        char t[64];
        if (!inet_ntop(AF_INET6, &a->ipv6.sin6_addr, t, sizeof t)) { *s = 0; return 0; }
        snprintf(s, (size_t)n, "[v1.%s]", t);          /* a forma de literal IPv6 que o CUPS usa em URIs */
    } else { snprintf(s, (size_t)n, "UNKNOWN"); }
    return s;
}
char *httpAddrLookup(const http_addr_t *a, char *nome, int n) {
    if (!a || !nome || n <= 2) { if (nome && n >= 1) *nome = 0; return 0; }
    if (a->addr.sa_family == AF_LOCAL) { snprintf(nome, (size_t)n, "%s", a->un.sun_path); return nome; }
    if (httpAddrLocalhost(a)) { snprintf(nome, (size_t)n, "localhost"); return nome; }
    socklen_t L = a->addr.sa_family == AF_INET6 ? sizeof(struct sockaddr_in6) : sizeof(struct sockaddr_in);
    if (getnameinfo(&a->addr, L, nome, (socklen_t)n, 0, 0, 0)) return httpAddrString(a, nome, n);
    return nome;
}
http_addrlist_t *httpAddrCopyList(http_addrlist_t *src) {
    http_addrlist_t *ini = 0, **fim = &ini;
    for (; src; src = src->next) {
        http_addrlist_t *c = malloc(sizeof *c);
        if (!c) { httpAddrFreeList(ini); return 0; }
        memcpy(&c->addr, &src->addr, sizeof c->addr);
        c->next = 0;
        *fim = c; fim = &c->next;
    }
    return ini;
}
void httpAddrFreeList(http_addrlist_t *l) { while (l) { http_addrlist_t *n = l->next; free(l); l = n; } }
http_addrlist_t *httpAddrGetList(const char *host, int fam, const char *serv) {
    if (host && host[0] == '/') {                     /* socket de domínio */
        if (fam != AF_UNSPEC && fam != AF_LOCAL) return 0;
        http_addrlist_t *l = calloc(1, sizeof *l);
        if (!l) return 0;
        l->addr.un.sun_family = AF_LOCAL;
        snprintf(l->addr.un.sun_path, sizeof l->addr.un.sun_path, "%s", host);
        l->addr.un.sun_len = (unsigned char)SUN_LEN(&l->addr.un);
        return l;
    }
    struct addrinfo dica, *r = 0;
    memset(&dica, 0, sizeof dica);
    dica.ai_family = fam;
    dica.ai_socktype = SOCK_STREAM;
    if (!host) dica.ai_flags = AI_PASSIVE;
    char porta[16];
    if (!serv) serv = "0";
    if (!strcmp(serv, "ipp") || !strcmp(serv, "ipps")) { snprintf(porta, sizeof porta, "%d", ippPort()); serv = porta; }
    if (getaddrinfo(host && strcmp(host, "localhost") ? host : (host ? "127.0.0.1" : 0), serv, &dica, &r)) return 0;
    http_addrlist_t *ini = 0, **fim = &ini;
    for (struct addrinfo *a = r; a; a = a->ai_next) {
        if (a->ai_family != AF_INET && a->ai_family != AF_INET6) continue;
        http_addrlist_t *c = calloc(1, sizeof *c);
        if (!c) break;
        memcpy(&c->addr, a->ai_addr, a->ai_addrlen < sizeof c->addr ? a->ai_addrlen : sizeof c->addr);
        *fim = c; fim = &c->next;
    }
    freeaddrinfo(r);
    return ini;
}
static socklen_t tam_addr(const http_addr_t *a) {
    return a->addr.sa_family == AF_INET6 ? (socklen_t)sizeof(struct sockaddr_in6) :
           a->addr.sa_family == AF_LOCAL ? (socklen_t)SUN_LEN(&a->un) : (socklen_t)sizeof(struct sockaddr_in);
}
http_addrlist_t *httpAddrConnect2(http_addrlist_t *l, int *sock, int msec, int *cancel) {
    if (!sock) { errno = EINVAL; return 0; }
    *sock = -1;
    for (; l; l = l->next) {
        if (cancel && *cancel) return 0;
        int fd = socket(l->addr.addr.sa_family, SOCK_STREAM, 0);
        if (fd < 0) continue;
        int um = 1;
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &um, sizeof um);
        if (l->addr.addr.sa_family != AF_LOCAL) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &um, sizeof um);
        int fl = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, fl | O_NONBLOCK);
        int r = connect(fd, &l->addr.addr, tam_addr(&l->addr));
        if (r < 0 && errno == EINPROGRESS) {
            struct pollfd p = {fd, POLLOUT, 0};
            int espera = msec < 0 ? -1 : msec;
            for (;;) {
                int pr = poll(&p, 1, espera < 0 || espera > 250 ? 250 : espera);
                if (pr > 0) {
                    int e = 0; socklen_t el = sizeof e;
                    getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &el);
                    r = e ? -1 : 0;
                    if (e) errno = e;
                    break;
                }
                if (pr < 0 && errno != EINTR) { r = -1; break; }
                if (cancel && *cancel) { close(fd); return 0; }
                if (espera >= 0) { espera -= 250; if (espera <= 0) { errno = ETIMEDOUT; r = -1; break; } }
            }
        }
        if (!r) { fcntl(fd, F_SETFL, fl); *sock = fd; return l; }
        int e = errno;
        close(fd);
        errno = e;
    }
    return 0;
}
http_addrlist_t *httpAddrConnect(http_addrlist_t *l, int *sock) { return httpAddrConnect2(l, sock, 30000, 0); }
int httpAddrListen(http_addr_t *a, int porta) {
    if (!a || porta < 0) { errno = EINVAL; return -1; }
    int fd = socket(a->addr.sa_family, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int um = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
    if (a->addr.sa_family == AF_INET6) setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &um, sizeof um);
    if (a->addr.sa_family == AF_INET) a->ipv4.sin_port = htons((unsigned short)porta);
    else if (a->addr.sa_family == AF_INET6) a->ipv6.sin6_port = htons((unsigned short)porta);
    else if (a->addr.sa_family == AF_LOCAL) unlink(a->un.sun_path);
    if (bind(fd, &a->addr, tam_addr(a)) || listen(fd, 128)) { int e = errno; close(fd); errno = e; return -1; }
    if (a->addr.sa_family == AF_LOCAL) chmod(a->un.sun_path, 0140777);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
}
int httpAddrClose(http_addr_t *a, int fd) {
    if (fd < 0) return -1;
    int r = close(fd);
    if (a && a->addr.sa_family == AF_LOCAL) { if (unlink(a->un.sun_path)) return -1; }
    return r;
}
struct hostent *httpGetHostByName(const char *nome) {
    static struct hostent h;
    static unsigned ip;
    static char *lista[2];
    if (!nome) return 0;
    if (nome[0] == '/') {                            /* socket local: o CUPS devolve 127.0.0.1 */
        ip = htonl(INADDR_LOOPBACK);
        lista[0] = (char *)&ip; lista[1] = 0;
        h.h_name = (char *)nome; h.h_aliases = 0; h.h_addrtype = AF_INET; h.h_length = 4; h.h_addr_list = lista;
        return &h;
    }
    unsigned a, b, c, d;
    if (le_ipv4(nome, &a, &b, &c, &d)) {
        ip = htonl(a << 24 | b << 16 | c << 8 | d);
        lista[0] = (char *)&ip; lista[1] = 0;
        h.h_name = (char *)nome; h.h_aliases = 0; h.h_addrtype = AF_INET; h.h_length = 4; h.h_addr_list = lista;
        return &h;
    }
    return gethostbyname(nome);
}

/* ================================================================ conexão */
static void erro_de(http_t *h, int e) { h->erro = e; h->estado = HTTP_STATE_ERROR; h->status = HTTP_STATUS_ERROR; }

static http_t *novo_http(const char *host, int porta, http_addrlist_t *l, int fam, http_encryption_t enc, int bloq) {
    http_t *h = calloc(1, sizeof *h);
    if (!h) return 0;
    h->fd = -1;
    h->bloqueante = bloq;
    h->versao = HTTP_VERSION_1_1;
    h->keepalive = HTTP_KEEPALIVE_OFF;
    h->status = HTTP_STATUS_CONTINUE;
    h->expect = (http_status_t)0;
    h->cifra = enc;
    h->timeout = 30.0;
    h->atividade = time(0);
    snprintf(h->host, sizeof h->host, "%s", host ? host : "localhost");
    h->porta = porta;
    h->enderecos = l ? httpAddrCopyList(l) : 0;
    (void)fam;
    return h;
}
static int abre(http_t *h, int msec, int *cancel) {
    if (h->cifra == HTTP_ENCRYPTION_ALWAYS || h->cifra == HTTP_ENCRYPTION_REQUIRED) { erro_de(h, EPROTONOSUPPORT); return -1; }   /* sem TLS */
    if (!h->enderecos) {
        char p[16];
        snprintf(p, sizeof p, "%d", h->porta);
        h->enderecos = httpAddrGetList(h->host, AF_UNSPEC, p);
        if (!h->enderecos) { erro_de(h, EHOSTUNREACH); return -1; }
    }
    if (h->fd >= 0) { close(h->fd); h->fd = -1; }
    h->atual = httpAddrConnect2(h->enderecos, &h->fd, msec, cancel);
    if (!h->atual) { erro_de(h, errno ? errno : ECONNREFUSED); return -1; }
    h->erro = 0;
    h->estado = HTTP_STATE_WAITING;
    h->status = HTTP_STATUS_CONTINUE;
    h->rusado = h->wusado = 0;
    h->atividade = time(0);
    return 0;
}
http_t *httpConnect2(const char *host, int porta, http_addrlist_t *l, int fam, http_encryption_t enc, int bloq, int msec, int *cancel) {
    if (!host) return 0;
    http_t *h = novo_http(host, porta, l, fam, enc, bloq);
    if (!h) return 0;
    if (msec == 0) return h;                          /* o CUPS adia a conexão quando msec é 0 */
    if (abre(h, msec, cancel)) { int e = h->erro; httpClose(h); errno = e; return 0; }
    return h;
}
http_t *httpConnectEncrypt(const char *host, int porta, http_encryption_t enc) {
    return httpConnect2(host, porta, 0, AF_UNSPEC, enc, 1, 30000, 0);
}
http_t *httpConnect(const char *host, int porta) { return httpConnectEncrypt(host, porta, HTTP_ENCRYPTION_IF_REQUESTED); }
int httpReconnect2(http_t *h, int msec, int *cancel) { if (!h) { errno = EINVAL; return -1; } return abre(h, msec, cancel); }
int httpReconnect(http_t *h) { return httpReconnect2(h, 30000, 0); }
http_t *httpAcceptConnection(int fd, int bloq) {
    if (fd < 0) return 0;
    http_t *h = novo_http(0, 0, 0, AF_UNSPEC, HTTP_ENCRYPTION_IF_REQUESTED, bloq);
    if (!h) return 0;
    h->enderecos = calloc(1, sizeof *h->enderecos);
    socklen_t L = sizeof h->enderecos->addr;
    if (!h->enderecos || (h->fd = accept(fd, &h->enderecos->addr.addr, &L)) < 0) { int e = errno; httpClose(h); errno = e; return 0; }
    h->atual = h->enderecos;
    httpAddrString(&h->atual->addr, h->host, sizeof h->host);
    int um = 1;
    setsockopt(h->fd, SOL_SOCKET, SO_NOSIGPIPE, &um, sizeof um);
    fcntl(h->fd, F_SETFD, FD_CLOEXEC);
    h->servidor = 1;
    h->estado = HTTP_STATE_WAITING;
    return h;
}
static void limpa_campos(http_t *h) {
    for (int i = 0; i < HTTP_FIELD_MAX; i++) { free(h->campos[i]); h->campos[i] = 0; }
}
void httpClose(http_t *h) {
    if (!h) return;
    if (h->fd >= 0) close(h->fd);
    limpa_campos(h);
    for (int i = 0; i < HTTP_FIELD_MAX; i++) free(h->padroes[i]);
    free(h->cookie);
    free(h->auth);
    httpAddrFreeList(h->enderecos);
    httpFreeCredentials(h->credenciais);
    free(h);
}
void httpShutdown(http_t *h) { if (h && h->fd >= 0) shutdown(h->fd, SHUT_RDWR); }

/* ================================================================ acessores */
int httpError(http_t *h) { return h ? h->erro : EINVAL; }
void httpBlocking(http_t *h, int b) { if (h) h->bloqueante = b; }
int httpGetBlocking(http_t *h) { return h ? h->bloqueante : 0; }
int httpGetFd(http_t *h) { return h ? h->fd : -1; }
time_t httpGetActivity(http_t *h) { return h ? h->atividade : 0; }
http_encryption_t httpGetEncryption(http_t *h) { return h ? h->cifra : HTTP_ENCRYPTION_IF_REQUESTED; }
int httpIsEncrypted(http_t *h) { (void)h; return 0; }        /* nenhuma conexão do mOS tem TLS */
int httpEncryption(http_t *h, http_encryption_t e) {
    if (!h) return 0;
    h->cifra = e;
    if (e == HTTP_ENCRYPTION_ALWAYS || e == HTTP_ENCRYPTION_REQUIRED) { erro_de(h, EPROTONOSUPPORT); return -1; }
    return 0;
}
http_status_t httpGetExpect(http_t *h) { return h ? h->expect : HTTP_STATUS_ERROR; }
void httpSetExpect(http_t *h, http_status_t e) { if (h) h->expect = e; }
http_keepalive_t httpGetKeepAlive(http_t *h) { return h ? h->keepalive : HTTP_KEEPALIVE_OFF; }
void httpSetKeepAlive(http_t *h, http_keepalive_t k) { if (h) h->keepalive = k; }
http_state_t httpGetState(http_t *h) { return h ? h->estado : HTTP_STATE_ERROR; }
http_status_t httpGetStatus(http_t *h) { return h ? h->status : HTTP_STATUS_ERROR; }
http_version_t httpGetVersion(http_t *h) { return h ? h->versao : HTTP_VERSION_1_0; }
int httpIsChunked(http_t *h) { return h ? h->codificacao == HTTP_ENCODING_CHUNKED : 0; }
size_t httpGetPending(http_t *h) { return h ? (size_t)h->wusado : 0; }
size_t httpGetReady(http_t *h) { return h ? (size_t)h->rusado : 0; }
size_t httpGetRemaining(http_t *h) { return h ? (size_t)h->restante : 0; }
http_addr_t *httpGetAddress(http_t *h) { return h && h->atual ? &h->atual->addr : 0; }
const char *httpGetCookie(http_t *h) { return h ? h->cookie : 0; }
void httpSetCookie(http_t *h, const char *c) { if (!h) return; free(h->cookie); h->cookie = c ? strdup(c) : 0; }
void httpClearCookie(http_t *h) { if (!h) return; free(h->cookie); h->cookie = 0; }
char *httpGetAuthString(http_t *h) { return h ? h->auth : 0; }
void httpSetAuthString(http_t *h, const char *esq, const char *dados) {
    if (!h) return;
    free(h->auth); h->auth = 0;
    if (!esq) return;
    size_t n = strlen(esq) + (dados ? strlen(dados) + 1 : 0) + 1;
    if ((h->auth = malloc(n))) snprintf(h->auth, n, dados ? "%s %s" : "%s", esq, dados);
}
void httpSetTimeout(http_t *h, double t, http_timeout_cb_t cb, void *d) {
    if (!h || t <= 0.0) return;
    h->timeout = t; h->tcb = cb; h->tdados = d;
}
int httpSetCredentials(http_t *h, cups_array_t *c) {
    if (!h) return -1;
    httpFreeCredentials(h->credenciais);
    h->credenciais = 0;
    if (c) {
        h->credenciais = cupsArrayNew(0, 0);
        for (http_credential_t *x = cupsArrayFirst(c); x; x = cupsArrayNext(c)) httpAddCredential(h->credenciais, x->data, x->datalen);
    }
    return 0;
}
/* o callback de token Bearer fica na conexão; cupsDoIORequest pede o token quando o servidor responde 401 Bearer */
void cupsSetBearerTokenCB(http_t *h, bearer_token_callback_t cb, void *dado) {
    if (!h) return;
    h->token_cb = cb;
    h->token_dado = dado;
}
char *cups13_http_token(http_t *h, const char *rec) { return h && h->token_cb ? h->token_cb(h, rec, h->token_dado) : 0; }
int httpCopyCredentials(http_t *h, cups_array_t **c) {
    if (c) *c = 0;
    if (!h || !c) return -1;
    return -1;                                        /* credenciais do par só existem em TLS, que o mOS não tem */
}
const char *httpGetHostname(http_t *h, char *s, int n) {
    if (!s || n <= 1) return 0;
    if (h) {
        if (h->host[0] == '/') snprintf(s, (size_t)n, "localhost");
        else snprintf(s, (size_t)n, "%s", h->host);
    } else {
        if (gethostname(s, (size_t)n)) snprintf(s, (size_t)n, "localhost");
        s[n - 1] = 0;
        if (!strchr(s, '.')) {                        /* o macOS acrescenta .local ao nome Bonjour */
            size_t L = strlen(s);
            if (L + 7 < (size_t)n) memcpy(s + L, ".local", 7);
        }
    }
    return s;
}
const char *httpResolveHostname(http_t *h, char *b, size_t n) {
    if (!h) return 0;
    if ((h->host[0] >= '0' && h->host[0] <= '9') || h->host[0] == '[') {
        char t[256];
        if (h->atual && httpAddrLookup(&h->atual->addr, t, sizeof t)) snprintf(h->host, sizeof h->host, "%s", t);
    }
    if (b && n) { snprintf(b, n, "%s", h->host); return b; }
    return h->host;
}

/* ---- campos */
const char *httpGetField(http_t *h, http_field_t f) {
    if (!h || f <= HTTP_FIELD_UNKNOWN || f >= HTTP_FIELD_MAX) return 0;
    return h->campos[f] ? h->campos[f] : "";
}
static void poe_campo(http_t *h, http_field_t f, const char *v, int juntar) {
    if (juntar && h->campos[f] && *h->campos[f]) {        /* campos repetidos viram lista com vírgula */
        size_t n = strlen(h->campos[f]) + strlen(v) + 3;
        char *x = malloc(n);
        if (!x) return;
        snprintf(x, n, "%s, %s", h->campos[f], v);
        free(h->campos[f]); h->campos[f] = x;
        return;
    }
    free(h->campos[f]);
    h->campos[f] = strdup(v);
}
void httpSetField(http_t *h, http_field_t f, const char *v) {
    if (!h || f <= HTTP_FIELD_UNKNOWN || f >= HTTP_FIELD_MAX || !v) return;
    if (f == HTTP_FIELD_HOST) {                           /* sem o ponto final e com colchetes em IPv6 */
        char b[HTTP_MAX_HOST + 2];
        size_t L = strlen(v);
        if (strchr(v, ':') && v[0] != '[') snprintf(b, sizeof b, "[%s]", v);
        else snprintf(b, sizeof b, "%.*s", (int)(L && v[L - 1] == '.' ? L - 1 : L), v);
        poe_campo(h, f, b, 0);
        return;
    }
    poe_campo(h, f, v, 0);
}
void httpSetDefaultField(http_t *h, http_field_t f, const char *v) {
    if (!h || f <= HTTP_FIELD_UNKNOWN || f >= HTTP_FIELD_MAX) return;
    free(h->padroes[f]);
    h->padroes[f] = v ? strdup(v) : 0;
}
void httpClearFields(http_t *h) {
    if (!h) return;
    limpa_campos(h);
    h->expect = (http_status_t)0;
}
void httpSetLength(http_t *h, size_t n) {
    if (!h) return;
    if (!n) { httpSetField(h, HTTP_FIELD_TRANSFER_ENCODING, "chunked"); free(h->campos[HTTP_FIELD_CONTENT_LENGTH]); h->campos[HTTP_FIELD_CONTENT_LENGTH] = 0; }
    else {
        char b[32];
        snprintf(b, sizeof b, "%lu", (unsigned long)n);
        httpSetField(h, HTTP_FIELD_CONTENT_LENGTH, b);
        free(h->campos[HTTP_FIELD_TRANSFER_ENCODING]); h->campos[HTTP_FIELD_TRANSFER_ENCODING] = 0;
    }
}
off_t httpGetLength2(http_t *h) {
    if (!h) return -1;
    const char *te = h->campos[HTTP_FIELD_TRANSFER_ENCODING];
    if (te && !strcasecmp(te, "chunked")) return 0;
    const char *cl = h->campos[HTTP_FIELD_CONTENT_LENGTH];
    if (cl && *cl) { long long v = strtoll(cl, 0, 10); return v < 0 ? -1 : (off_t)v; }
    /* sem tamanho: o corpo vai até o fim da conexão, exceto nas respostas que não têm corpo */
    if (h->status >= HTTP_STATUS_MULTIPLE_CHOICES || h->estado == HTTP_STATE_HEAD ||
        (h->estado == HTTP_STATE_PUT && h->servidor) || h->estado == HTTP_STATE_POST || h->status == HTTP_STATUS_NO_CONTENT)
        return 0;
    return 2147483647;
}
int httpGetLength(http_t *h) { return (int)httpGetLength2(h); }
/* valor de "nome=valor" dentro de um campo (WWW-Authenticate etc.); com nome NULL, o primeiro */
char *httpGetSubField2(http_t *h, http_field_t f, const char *nome, char *v, int vn) {
    if (!v || vn < 2) return 0;
    *v = 0;
    if (!h || f <= HTTP_FIELD_UNKNOWN || f >= HTTP_FIELD_MAX || !h->campos[f]) return 0;
    const char *p = h->campos[f];
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        char n[HTTP_MAX_VALUE];
        int k = 0;
        while (*p && *p != '=' && *p != ' ' && *p != '\t' && *p != ',' && k + 1 < (int)sizeof n) n[k++] = *p++;
        n[k] = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '=') { if (!*p) break; continue; }          /* esquema ("Digest") ou palavra solta */
        p++;
        while (*p == ' ' || *p == '\t') p++;
        int i = 0;
        if (*p == '"') {
            p++;
            while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; if (i + 1 < vn) v[i++] = *p; p++; }
            if (*p == '"') p++;
        } else {
            while (*p && *p != ',' && *p != ' ' && *p != '\t') { if (i + 1 < vn) v[i++] = *p; p++; }
        }
        v[i] = 0;
        if (!nome || !strcmp(n, nome)) return v;
        *v = 0;
    }
    return 0;
}
char *httpGetSubField(http_t *h, http_field_t f, const char *nome, char *v) { return httpGetSubField2(h, f, nome, v, HTTP_MAX_VALUE); }
const char *httpGetContentEncoding(http_t *h) {
    (void)h;
    return 0;            /* o libcups do mOS não comprime o corpo (gzip/deflate): não há codificação em comum */
}

/* ================================================================ E/S de baixo nível */
static int espera_dados(http_t *h, int msec) {
    if (h->rusado) return 1;
    struct pollfd p = {h->fd, POLLIN, 0};
    for (;;) {
        int r = poll(&p, 1, msec);
        if (r >= 0) return r > 0;
        if (errno != EINTR) return 0;
    }
}
int httpWait(http_t *h, int msec) {
    if (!h) return 0;
    if (h->rusado) return 1;
    if (h->wusado && httpFlushWrite(h) < 0) return 0;
    return espera_dados(h, msec);
}
int httpCheck(http_t *h) { return httpWait(h, 0); }
static ssize_t le_sock(http_t *h, char *b, size_t n) {
    for (;;) {
        if (!h->bloqueante || h->timeout > 0) {
            int ms = h->bloqueante ? (int)(h->timeout * 1000) : 10000;
            if (!espera_dados(h, ms)) {
                if (h->tcb && h->tcb(h, h->tdados)) continue;
                erro_de(h, ETIMEDOUT);
                return -1;
            }
        }
        ssize_t r = read(h->fd, b, n);
        if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (r < 0) { erro_de(h, errno); return -1; }
        if (r == 0) { h->erro = EPIPE; return 0; }
        h->atividade = time(0);
        return r;
    }
}
static int enche_r(http_t *h) {
    if (h->fd < 0) { h->erro = ENOTCONN; return -1; }
    if (h->rusado >= TAMB) return h->rusado;
    ssize_t r = le_sock(h, h->rbuf + h->rusado, (size_t)(TAMB - h->rusado));
    if (r <= 0) return -1;
    h->rusado += (int)r;
    return h->rusado;
}
static void consome(http_t *h, int n) { memmove(h->rbuf, h->rbuf + n, (size_t)(h->rusado - n)); h->rusado -= n; }
static ssize_t escreve_sock(http_t *h, const char *b, size_t n) {
    size_t k = 0;
    while (k < n) {
        ssize_t w = write(h->fd, b + k, n - k);
        if (w < 0) {
            if (errno == EINTR || errno == EAGAIN) { struct pollfd p = {h->fd, POLLOUT, 0}; poll(&p, 1, 1000); continue; }
            erro_de(h, errno);
            return -1;
        }
        k += (size_t)w;
    }
    h->atividade = time(0);
    return (ssize_t)k;
}
int httpFlushWrite(http_t *h) {
    if (!h || h->fd < 0) return -1;
    if (!h->wusado) return 0;
    ssize_t r = escreve_sock(h, h->wbuf, (size_t)h->wusado);
    h->wusado = 0;
    return r < 0 ? -1 : (int)r;
}
static ssize_t escreve_buf(http_t *h, const char *b, size_t n) {
    if (h->wusado + n > TAMB && httpFlushWrite(h) < 0) return -1;
    if (n >= TAMB) return escreve_sock(h, b, n);
    memcpy(h->wbuf + h->wusado, b, n);
    h->wusado += (int)n;
    return (ssize_t)n;
}
int httpPrintf(http_t *h, const char *fmt, ...) {
    if (!h || !fmt) return -1;
    char b[TAMB];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
    if (h->wusado && httpFlushWrite(h) < 0) return -1;
    return escreve_sock(h, b, (size_t)n) < 0 ? -1 : n;
}
char *httpGets(char *linha, int n, http_t *h) {
    if (!h || !linha || n <= 1) return 0;
    for (;;) {
        for (int i = 0; i < h->rusado; i++) {
            if (h->rbuf[i] == '\n') {
                int L = i;
                if (L && h->rbuf[L - 1] == '\r') L--;
                if (L > n - 1) L = n - 1;
                memcpy(linha, h->rbuf, (size_t)L);
                linha[L] = 0;
                consome(h, i + 1);
                return linha;
            }
        }
        if (h->rusado >= TAMB || h->rusado >= n - 1) {      /* linha longa: devolve o pedaço */
            int L = h->rusado < n - 1 ? h->rusado : n - 1;
            memcpy(linha, h->rbuf, (size_t)L);
            linha[L] = 0;
            consome(h, L);
            return linha;
        }
        if (enche_r(h) < 0) return 0;
    }
}
void httpFlush(http_t *h) {
    if (!h) return;
    http_state_t st = h->estado;
    char b[8192];
    int bloq = h->bloqueante;
    h->bloqueante = 0;
    while (httpRead2(h, b, sizeof b) > 0);
    h->bloqueante = bloq;
    if (h->estado == st && st != HTTP_STATE_WAITING) {    /* não deu para esvaziar: fecha a conexão */
        if (h->fd >= 0) { close(h->fd); h->fd = -1; }
        h->estado = HTTP_STATE_WAITING;
    }
}

/* ================================================================ corpo */
static void fim_do_corpo(http_t *h) {
    h->codificacao = HTTP_ENCODING_FIELDS;
    h->restante = 0;
    if (h->estado == HTTP_STATE_POST_RECV) h->estado++;   /* o cliente ainda vai ler a resposta */
    else if (h->estado == HTTP_STATE_GET_SEND || h->estado == HTTP_STATE_POST_SEND) h->estado = HTTP_STATE_WAITING;
    else h->estado = HTTP_STATE_WAITING;
}
static void prepara_corpo(http_t *h) {
    const char *te = h->campos[HTTP_FIELD_TRANSFER_ENCODING];
    if (te && !strcasecmp(te, "chunked")) { h->codificacao = HTTP_ENCODING_CHUNKED; h->restante = 0; }
    else { h->codificacao = HTTP_ENCODING_LENGTH; h->restante = httpGetLength2(h); }
}
static ssize_t le_cru(http_t *h, char *b, size_t n) {
    if (h->rusado) {
        size_t c = (size_t)h->rusado < n ? (size_t)h->rusado : n;
        memcpy(b, h->rbuf, c);
        consome(h, (int)c);
        return (ssize_t)c;
    }
    return le_sock(h, b, n);
}
ssize_t httpPeek(http_t *h, char *b, size_t n) {
    if (!h || !b) return -1;
    if (!n) return 0;
    if (h->codificacao == HTTP_ENCODING_LENGTH && h->restante <= 0) return 0;
    if (!h->rusado && enche_r(h) < 0) return h->erro == EPIPE ? 0 : -1;
    size_t c = (size_t)h->rusado < n ? (size_t)h->rusado : n;
    if (h->codificacao == HTTP_ENCODING_LENGTH && (off_t)c > h->restante) c = (size_t)h->restante;
    memcpy(b, h->rbuf, c);
    return (ssize_t)c;
}
ssize_t httpRead2(http_t *h, char *b, size_t n) {
    if (!h || !b) return -1;
    h->atividade = time(0);
    if (!n) return 0;
    if (h->codificacao == HTTP_ENCODING_CHUNKED) {
        if (h->restante <= 0) {
            char linha[64];
            if (!httpGets(linha, sizeof linha, h)) return -1;
            if (!linha[0] && !httpGets(linha, sizeof linha, h)) return -1;   /* CRLF depois do pedaço anterior */
            h->restante = (off_t)strtoll(linha, 0, 16);
            if (h->restante < 0) return -1;
            if (h->restante == 0) {                       /* último pedaço: trailers até a linha vazia */
                while (httpGets(linha, sizeof linha, h) && linha[0]);
                fim_do_corpo(h);
                return 0;
            }
        }
        if ((off_t)n > h->restante) n = (size_t)h->restante;
        ssize_t r = le_cru(h, b, n);
        if (r <= 0) return -1;
        h->restante -= r;
        return r;
    }
    if (h->codificacao == HTTP_ENCODING_LENGTH) {
        if (h->restante <= 0) { fim_do_corpo(h); return 0; }
        if ((off_t)n > h->restante) n = (size_t)h->restante;
        ssize_t r = le_cru(h, b, n);
        if (r < 0) return -1;
        if (r == 0) { fim_do_corpo(h); return 0; }
        h->restante -= r;
        if (h->restante <= 0) fim_do_corpo(h);
        return r;
    }
    return 0;
}
int httpRead(http_t *h, char *b, int n) { return (int)httpRead2(h, b, n < 0 ? 0 : (size_t)n); }
ssize_t httpWrite2(http_t *h, const char *b, size_t n) {
    if (!h || (n && !b)) return -1;
    h->atividade = time(0);
    ssize_t r = 0;
    if (h->codificacao == HTTP_ENCODING_CHUNKED) {
        char cab[32];
        if (n) {
            int k = snprintf(cab, sizeof cab, "%x\r\n", (unsigned)n);
            if (escreve_buf(h, cab, (size_t)k) < 0 || escreve_buf(h, b, n) < 0 || escreve_buf(h, "\r\n", 2) < 0) return -1;
            r = (ssize_t)n;
        } else {
            if (escreve_buf(h, "0\r\n\r\n", 5) < 0 || httpFlushWrite(h) < 0) return -1;
        }
    } else if (n) {
        if ((r = escreve_buf(h, b, n)) < 0) return -1;
        if (h->codificacao == HTTP_ENCODING_LENGTH) h->restante -= r;
    }
    int terminou = h->codificacao == HTTP_ENCODING_CHUNKED ? n == 0 : (h->codificacao == HTTP_ENCODING_LENGTH && h->restante <= 0);
    if (terminou) {
        httpFlushWrite(h);
        if (h->servidor) h->estado = HTTP_STATE_WAITING;
        else if (h->estado == HTTP_STATE_POST || h->estado == HTTP_STATE_PUT) h->estado++;   /* POST_RECV / PUT_RECV */
        h->codificacao = HTTP_ENCODING_FIELDS;
    }
    return r;
}
int httpWrite(http_t *h, const char *b, int n) { return (int)httpWrite2(h, b, n < 0 ? 0 : (size_t)n); }

/* ================================================================ pedidos (cliente) */
static int envia(http_t *h, http_state_t st, const char *metodo, const char *uri) {
    if (!h || !uri) return -1;
    if (h->fd < 0 || h->estado == HTTP_STATE_ERROR) { if (abre(h, 30000, 0)) return -1; }
    char rec[HTTP_MAX_URI];
    size_t k = 0;
    for (const char *p = uri; *p && k + 4 < sizeof rec; p++) {      /* espaços e controles viram %XX */
        if ((unsigned char)*p <= ' ' || *p == 0x7f) { snprintf(rec + k, 4, "%%%02X", (unsigned char)*p); k += 3; }
        else rec[k++] = *p;
    }
    rec[k] = 0;
    if (!h->campos[HTTP_FIELD_HOST] || !*h->campos[HTTP_FIELD_HOST]) {
        char b[HTTP_MAX_HOST + 16];
        if (h->host[0] == '/') snprintf(b, sizeof b, "localhost");
        else if (h->porta && h->porta != 80) snprintf(b, sizeof b, "%s:%d", h->host, h->porta);
        else snprintf(b, sizeof b, "%s", h->host);
        httpSetField(h, HTTP_FIELD_HOST, b);
    }
    if (!h->campos[HTTP_FIELD_USER_AGENT] && !h->padroes[HTTP_FIELD_USER_AGENT]) {
        extern const char *cupsUserAgent(void);
        httpSetField(h, HTTP_FIELD_USER_AGENT, cupsUserAgent());
    }
    char linha[HTTP_MAX_URI + 64];
    int n = snprintf(linha, sizeof linha, "%s %s HTTP/1.1\r\n", metodo, rec);
    if (escreve_buf(h, linha, (size_t)n) < 0) return -1;
    for (int f = 0; f < HTTP_FIELD_MAX; f++) {
        const char *v = h->campos[f] && *h->campos[f] ? h->campos[f] : h->padroes[f];
        if (f == HTTP_FIELD_AUTHORIZATION && h->auth) v = h->auth;
        if (!v || !*v) continue;
        n = snprintf(linha, sizeof linha, "%s: %s\r\n", cups13_nomes_campos[f], v);
        if (escreve_buf(h, linha, (size_t)(n < (int)sizeof linha ? n : (int)sizeof linha - 1)) < 0) return -1;
    }
    if (h->cookie) { n = snprintf(linha, sizeof linha, "Cookie: $Version=0; %s\r\n", h->cookie); escreve_buf(h, linha, (size_t)n); }
    if (h->expect == HTTP_STATUS_CONTINUE && (st == HTTP_STATE_POST || st == HTTP_STATE_PUT)) escreve_buf(h, "Expect: 100-continue\r\n", 22);
    if (escreve_buf(h, "\r\n", 2) < 0 || httpFlushWrite(h) < 0) return -1;
    h->estado = st;
    h->status = HTTP_STATUS_CONTINUE;
    if (st == HTTP_STATE_POST || st == HTTP_STATE_PUT) prepara_corpo(h);
    else h->codificacao = HTTP_ENCODING_FIELDS;
    return 0;
}
int httpGet(http_t *h, const char *u) { return envia(h, HTTP_STATE_GET, "GET", u); }
int httpHead(http_t *h, const char *u) { return envia(h, HTTP_STATE_HEAD, "HEAD", u); }
int httpPost(http_t *h, const char *u) { return envia(h, HTTP_STATE_POST, "POST", u); }
int httpPut(http_t *h, const char *u) { return envia(h, HTTP_STATE_PUT, "PUT", u); }
int httpDelete(http_t *h, const char *u) { return envia(h, HTTP_STATE_DELETE, "DELETE", u); }
int httpOptions(http_t *h, const char *u) { return envia(h, HTTP_STATE_OPTIONS, "OPTIONS", u); }
int httpTrace(http_t *h, const char *u) { return envia(h, HTTP_STATE_TRACE, "TRACE", u); }

/* lê uma linha de cabeçalho; 1 = campo, 0 = fim dos cabeçalhos, -1 = erro */
static int le_cabecalho(http_t *h) {
    char linha[HTTP_MAX_BUFFER * 2];
    if (!httpGets(linha, sizeof linha, h)) return -1;
    if (!linha[0]) return 0;
    char *dp = strchr(linha, ':');
    if (!dp) return 1;
    *dp++ = 0;
    while (*dp == ' ' || *dp == '\t') dp++;
    if (!strcasecmp(linha, "Set-Cookie")) { httpSetCookie(h, dp); return 1; }
    if (!strcasecmp(linha, "Cookie") && h->servidor) { httpSetCookie(h, dp); return 1; }
    if (!strcasecmp(linha, "Expect") && h->servidor) { if (!strncasecmp(dp, "100", 3)) h->expect = HTTP_STATUS_CONTINUE; return 1; }
    http_field_t f = httpFieldValue(linha);
    if (f != HTTP_FIELD_UNKNOWN) poe_campo(h, f, dp, f != HTTP_FIELD_CONTENT_LENGTH && f != HTTP_FIELD_HOST);
    return 1;
}
http_status_t httpUpdate(http_t *h) {
    if (!h) return HTTP_STATUS_ERROR;
    if (h->wusado && httpFlushWrite(h) < 0) return HTTP_STATUS_ERROR;
    if (h->estado == HTTP_STATE_WAITING && !h->servidor) return HTTP_STATUS_CONTINUE;
    if (h->servidor) {                                   /* depois do httpReadRequest: os campos do pedido */
        int r;
        while ((r = le_cabecalho(h)) > 0);
        if (r < 0) { erro_de(h, h->erro ? h->erro : EPIPE); return HTTP_STATUS_ERROR; }
        prepara_corpo(h);
        h->status = HTTP_STATUS_OK;
        return HTTP_STATUS_OK;
    }
    for (;;) {
        char linha[HTTP_MAX_BUFFER];
        if (!httpGets(linha, sizeof linha, h)) { erro_de(h, h->erro ? h->erro : EPIPE); return HTTP_STATUS_ERROR; }
        if (strncmp(linha, "HTTP/", 5)) continue;
        int maior = 0, menor = 0, st = 0;
        const char *p = linha + 5;
        while (*p >= '0' && *p <= '9') maior = maior * 10 + (*p++ - '0');
        if (*p == '.') { p++; while (*p >= '0' && *p <= '9') menor = menor * 10 + (*p++ - '0'); }
        while (*p == ' ') p++;
        while (*p >= '0' && *p <= '9') st = st * 10 + (*p++ - '0');
        h->versao = (http_version_t)(maior * 100 + menor);
        limpa_campos(h);
        int r;
        while ((r = le_cabecalho(h)) > 0);
        if (r < 0) { erro_de(h, h->erro ? h->erro : EPIPE); return HTTP_STATUS_ERROR; }
        h->status = (http_status_t)st;
        if (st == HTTP_STATUS_CONTINUE) return HTTP_STATUS_CONTINUE;     /* 100: o corpo pode seguir */
        const char *con = h->campos[HTTP_FIELD_CONNECTION];
        h->keepalive = con && !strcasecmp(con, "Keep-Alive") ? HTTP_KEEPALIVE_ON : h->versao >= HTTP_VERSION_1_1 && !(con && !strcasecmp(con, "close")) ? HTTP_KEEPALIVE_ON : HTTP_KEEPALIVE_OFF;
        switch (h->estado) {
        case HTTP_STATE_GET: case HTTP_STATE_POST_RECV: case HTTP_STATE_PUT:
            h->estado = h->estado == HTTP_STATE_PUT ? HTTP_STATE_PUT_RECV : (http_state_t)(h->estado + 1);
            prepara_corpo(h);
            if (h->estado == HTTP_STATE_PUT_RECV) h->estado = HTTP_STATE_WAITING;
            break;
        case HTTP_STATE_POST:                            /* resposta antes do corpo (erro): lê como resposta */
            h->estado = HTTP_STATE_POST_SEND;
            prepara_corpo(h);
            break;
        case HTTP_STATE_HEAD: case HTTP_STATE_OPTIONS: case HTTP_STATE_DELETE: case HTTP_STATE_TRACE:
            if (h->estado == HTTP_STATE_DELETE || h->estado == HTTP_STATE_TRACE) { h->estado = HTTP_STATE_GET_SEND; prepara_corpo(h); }
            else { h->estado = HTTP_STATE_WAITING; h->codificacao = HTTP_ENCODING_FIELDS; }
            break;
        default:
            h->estado = HTTP_STATE_WAITING;
        }
        if (h->codificacao == HTTP_ENCODING_LENGTH && h->restante <= 0 && h->estado != HTTP_STATE_WAITING) h->estado = HTTP_STATE_WAITING;
        return h->status;
    }
}

/* ================================================================ servidor */
http_state_t httpReadRequest(http_t *h, char *rec, size_t n) {
    if (rec && n) *rec = 0;
    if (!h || !rec || n < 2) return HTTP_STATE_ERROR;
    if (h->estado != HTTP_STATE_WAITING) return HTTP_STATE_ERROR;
    limpa_campos(h);
    httpClearCookie(h);
    h->expect = (http_status_t)0;
    h->servidor = 1;
    char linha[HTTP_MAX_URI + 64];
    do {
        if (!httpGets(linha, sizeof linha, h)) { h->erro = h->erro ? h->erro : EPIPE; return HTTP_STATE_ERROR; }
    } while (!linha[0]);
    char metodo[16], uri[HTTP_MAX_URI], ver[16];
    metodo[0] = uri[0] = ver[0] = 0;
    const char *p = linha;
    int k = 0;
    while (*p && *p != ' ' && k < 15) metodo[k++] = *p++;
    metodo[k] = 0;
    while (*p == ' ') p++;
    k = 0;
    while (*p && *p != ' ' && k < (int)sizeof uri - 1) uri[k++] = *p++;
    uri[k] = 0;
    while (*p == ' ') p++;
    snprintf(ver, sizeof ver, "%s", p);
    if (!uri[0]) { h->status = HTTP_STATUS_BAD_REQUEST; return HTTP_STATE_UNKNOWN_METHOD; }
    static const struct { const char *m; http_state_t s; } tab[] = {
        {"OPTIONS", HTTP_STATE_OPTIONS}, {"GET", HTTP_STATE_GET}, {"HEAD", HTTP_STATE_HEAD}, {"POST", HTTP_STATE_POST},
        {"PUT", HTTP_STATE_PUT}, {"DELETE", HTTP_STATE_DELETE}, {"TRACE", HTTP_STATE_TRACE}, {"CONNECT", HTTP_STATE_CONNECT},
    };
    http_state_t st = HTTP_STATE_UNKNOWN_METHOD;
    for (size_t i = 0; i < sizeof tab / sizeof *tab; i++) if (!strcmp(metodo, tab[i].m)) st = tab[i].s;
    if (st == HTTP_STATE_UNKNOWN_METHOD) return st;
    if (!ver[0]) h->versao = HTTP_VERSION_0_9;
    else if (!strcmp(ver, "HTTP/1.1")) h->versao = HTTP_VERSION_1_1;
    else if (!strcmp(ver, "HTTP/1.0")) h->versao = HTTP_VERSION_1_0;
    else return HTTP_STATE_UNKNOWN_VERSION;
    snprintf(rec, n, "%s", uri);
    h->estado = st;
    h->status = HTTP_STATUS_CONTINUE;
    h->codificacao = HTTP_ENCODING_FIELDS;
    return st;
}
http_state_t httpWriteResponse(http_t *h, http_status_t st) {
    if (!h) return HTTP_STATE_ERROR;
    if (st == HTTP_STATUS_CONTINUE) {
        if (httpPrintf(h, "HTTP/%d.%d 100 Continue\r\n\r\n", h->versao / 100, h->versao % 100) < 0) return HTTP_STATE_ERROR;
        return h->estado;
    }
    h->status = st;
    char b[256];
    if (httpPrintf(h, "HTTP/%d.%d %d %s\r\n", h->versao / 100, h->versao % 100, (int)st, httpStatus(st)) < 0) return HTTP_STATE_ERROR;
    if (!h->campos[HTTP_FIELD_DATE]) httpSetField(h, HTTP_FIELD_DATE, httpGetDateString2(time(0), b, sizeof b));
    if (!h->campos[HTTP_FIELD_SERVER] && h->padroes[HTTP_FIELD_SERVER]) httpSetField(h, HTTP_FIELD_SERVER, h->padroes[HTTP_FIELD_SERVER]);
    if (h->keepalive && h->versao >= HTTP_VERSION_1_0 && !h->campos[HTTP_FIELD_CONNECTION]) httpSetField(h, HTTP_FIELD_CONNECTION, "Keep-Alive");
    int tem_corpo = st >= HTTP_STATUS_OK && st != HTTP_STATUS_NO_CONTENT && st != HTTP_STATUS_NOT_MODIFIED && h->estado != HTTP_STATE_HEAD;
    if (tem_corpo && !h->campos[HTTP_FIELD_CONTENT_LENGTH] && !h->campos[HTTP_FIELD_TRANSFER_ENCODING] && h->versao >= HTTP_VERSION_1_1)
        httpSetField(h, HTTP_FIELD_TRANSFER_ENCODING, "chunked");
    for (int f = 0; f < HTTP_FIELD_MAX; f++) {
        if (f == HTTP_FIELD_HOST || f == HTTP_FIELD_USER_AGENT || f == HTTP_FIELD_AUTHORIZATION) continue;
        const char *v = h->campos[f];
        if (v && *v && httpPrintf(h, "%s: %s\r\n", cups13_nomes_campos[f], v) < 0) return HTTP_STATE_ERROR;
    }
    if (h->cookie && httpPrintf(h, "Set-Cookie: %s; path=/; httponly;\r\n", h->cookie) < 0) return HTTP_STATE_ERROR;
    if (httpPrintf(h, "\r\n") < 0) return HTTP_STATE_ERROR;
    if (!tem_corpo || st == HTTP_STATUS_CONTINUE) { h->estado = HTTP_STATE_WAITING; h->codificacao = HTTP_ENCODING_FIELDS; return h->estado; }
    switch (h->estado) {
    case HTTP_STATE_GET: case HTTP_STATE_POST: case HTTP_STATE_POST_RECV: case HTTP_STATE_PUT: case HTTP_STATE_PUT_RECV:
    case HTTP_STATE_OPTIONS: case HTTP_STATE_DELETE: case HTTP_STATE_TRACE:
        h->estado = h->estado == HTTP_STATE_GET ? HTTP_STATE_GET_SEND : HTTP_STATE_POST_SEND;
        break;
    default: break;
    }
    const char *te = h->campos[HTTP_FIELD_TRANSFER_ENCODING];
    if (te && !strcasecmp(te, "chunked")) { h->codificacao = HTTP_ENCODING_CHUNKED; h->restante = 0; }
    else { h->codificacao = HTTP_ENCODING_LENGTH; h->restante = h->campos[HTTP_FIELD_CONTENT_LENGTH] ? (off_t)strtoll(h->campos[HTTP_FIELD_CONTENT_LENGTH], 0, 10) : 0; }
    if (h->codificacao == HTTP_ENCODING_LENGTH && h->restante <= 0) h->estado = HTTP_STATE_WAITING;
    return h->estado;
}

/* inicialização: o CUPS ignora o SIGPIPE para que uma conexão fechada vire erro de escrita */
void httpInitialize(void) {
    static int feito;
    if (feito) return;
    feito = 1;
    signal(SIGPIPE, SIG_IGN);
}

/* ================================================================ IPP sobre HTTP */
static ssize_t ipp_le_http(void *c, ipp_uchar_t *b, size_t n) { return httpRead2((http_t *)c, (char *)b, n); }
static ssize_t ipp_escreve_http(void *c, ipp_uchar_t *b, size_t n) { return httpWrite2((http_t *)c, (const char *)b, n); }
ipp_state_t ippRead(http_t *h, ipp_t *p) {
    if (!h) return IPP_STATE_ERROR;
    return ippReadIO(h, ipp_le_http, h->bloqueante, 0, p);
}
ipp_state_t ippWrite(http_t *h, ipp_t *p) {
    if (!h) return IPP_STATE_ERROR;
    return ippWriteIO(h, ipp_escreve_http, h->bloqueante, 0, p);
}
