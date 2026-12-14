/*
 * mOS libSystem — nanohttp.h e nanoftp.h da libxml2 2.9.13 do macOS (a 2.13 do mOS foi compilada --without-http
 * --without-ftp): cliente HTTP/1.0 e FTP mínimos sobre os sockets do libSystem (getaddrinfo, socket, connect,
 * send, recv, poll), com proxy por http_proxy/ftp_proxy e no_proxy, redirecionamento até 10 vezes, os
 * callbacks de E/S (xmlIOHTTP*, xmlIOFTP*) e o POST por xmlRegisterHTTPPostCallbacks. Como a nanohttp da 2.9,
 * só fala http:// (sem TLS) e o FTP usa o modo passivo.
 */
#include "xml_onda13.h"

/* ---- sockets do libSystem (layout do macOS) */
typedef struct xml13_ai {
    int flags, family, socktype, protocol;
    uint32_t addrlen;
    char *canonname;
    void *addr;
    struct xml13_ai *next;
} xml13_ai;
typedef struct { int fd; short events, revents; } xml13_pfd;
int getaddrinfo(const char *host, const char *svc, const xml13_ai *hints, xml13_ai **res);
void freeaddrinfo(xml13_ai *ai);
int socket(int domain, int type, int proto);
int connect(int fd, const void *addr, unsigned len);
long send(int fd, const void *b, unsigned long n, int flags);
long recv(int fd, void *b, unsigned long n, int flags);
int poll(xml13_pfd *p, unsigned n, int timeout);
int getsockname(int fd, void *addr, unsigned *len);

#define TEMPO_MS 60000

static int conecta(const char *host, int porta) {
    char sp[16];
    snprintf(sp, sizeof sp, "%d", porta);
    xml13_ai dica, *res = 0;
    memset(&dica, 0, sizeof dica);
    dica.socktype = 1; /* SOCK_STREAM */
    if (getaddrinfo(host, sp, &dica, &res) != 0 || !res) {
        xml13_erro("getaddrinfo failed for %s\n", host);
        return -1;
    }
    int fd = -1;
    for (xml13_ai *a = res; a; a = a->next) {
        fd = socket(a->family, a->socktype, a->protocol);
        if (fd < 0) continue;
        if (connect(fd, a->addr, a->addrlen) == 0) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) xml13_erro("error connecting to %s:%d\n", host, porta);
    return fd;
}
static int envia_tudo(int fd, const char *p, size_t n) {
    while (n) {
        long r = send(fd, p, n, 0);
        if (r <= 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}
static long recebe(int fd, void *b, size_t n) {
    xml13_pfd p = {fd, 1, 0};
    int r = poll(&p, 1, TEMPO_MS);
    if (r <= 0) return -1;
    return recv(fd, b, n, 0);
}

/* URL: esquema://[user[:pass]@]host[:porta]/caminho */
typedef struct { char *esquema, *user, *pass, *host, *caminho; int porta; } url_t;
static void url_livre(url_t *u) { free(u->esquema); free(u->user); free(u->pass); free(u->host); free(u->caminho); memset(u, 0, sizeof *u); }
static char *dup_n(const char *s, size_t n) { char *r = malloc(n + 1); if (r) { memcpy(r, s, n); r[n] = 0; } return r; }
static int url_le(const char *URL, url_t *u, int porta_padrao) {
    memset(u, 0, sizeof *u);
    if (!URL) return -1;
    const char *p = strstr(URL, "://");
    if (!p) return -1;
    u->esquema = dup_n(URL, (size_t)(p - URL));
    p += 3;
    const char *fim = p;
    while (*fim && *fim != '/') fim++;
    const char *arroba = 0;
    for (const char *q = p; q < fim; q++) if (*q == '@') arroba = q;
    if (arroba) {
        const char *dp = p;
        while (dp < arroba && *dp != ':') dp++;
        u->user = dup_n(p, (size_t)(dp - p));
        if (dp < arroba) u->pass = dup_n(dp + 1, (size_t)(arroba - dp - 1));
        p = arroba + 1;
    }
    const char *hfim = fim, *pp = 0;
    if (*p == '[') {
        const char *f = p;
        while (f < fim && *f != ']') f++;
        u->host = dup_n(p + 1, (size_t)(f - p - 1));
        if (f < fim && f[1] == ':') pp = f + 2;
    } else {
        for (const char *q = p; q < fim; q++) if (*q == ':') { hfim = q; pp = q + 1; break; }
        u->host = dup_n(p, (size_t)(hfim - p));
    }
    u->porta = pp ? atoi(pp) : porta_padrao;
    if (u->porta <= 0) u->porta = porta_padrao;
    u->caminho = strdup(*fim ? fim : "/");
    if (!u->host || !u->host[0]) { url_livre(u); return -1; }
    return 0;
}

/* ================================================================ HTTP */
static char *g_proxy;
static int g_proxy_porta, g_http_init;

typedef struct {
    char *url, *caminho, *host;
    int porta, fd;
    int ret;                      /* código de retorno */
    char *ctype, *encoding, *mime, *location, *auth;
    int clen;                     /* -1 sem Content-Length */
    xml13_buf in;                 /* corpo recebido até agora */
    size_t lido;                  /* consumido pelo Read */
    int fim;
} http_ctx;

void xmlNanoHTTPScanProxy(const char *URL) {
    free(g_proxy);
    g_proxy = 0;
    g_proxy_porta = 0;
    if (!URL) return;
    url_t u;
    if (url_le(URL, &u, 80) < 0 || strcmp(u.esquema, "http")) {
        xml13_erro("Syntax Error\n");
        if (u.esquema) url_livre(&u);
        return;
    }
    g_proxy = strdup(u.host);
    g_proxy_porta = u.porta;
    url_livre(&u);
}
void xmlNanoHTTPInit(void) {
    if (g_http_init) return;
    if (!g_proxy) {
        g_proxy_porta = 80;
        const char *np = getenv("no_proxy");
        if (np && np[0] == '*' && np[1] == 0) { g_http_init = 1; return; }
        const char *e = getenv("http_proxy");
        if (!e) e = getenv("HTTP_PROXY");
        if (e) xmlNanoHTTPScanProxy(e);
    }
    g_http_init = 1;
}
void xmlNanoHTTPCleanup(void) {
    free(g_proxy);
    g_proxy = 0;
    g_http_init = 0;
}

static void http_livre(http_ctx *c) {
    if (!c) return;
    if (c->fd >= 0) close(c->fd);
    free(c->url); free(c->caminho); free(c->host); free(c->ctype); free(c->encoding); free(c->mime);
    free(c->location); free(c->auth); free(c->in.p);
    free(c);
}
static http_ctx *http_novo(const char *URL) {
    url_t u;
    if (url_le(URL, &u, 80) < 0) return 0;
    if (strcmp(u.esquema, "http")) { url_livre(&u); return 0; }
    http_ctx *c = calloc(1, sizeof *c);
    if (!c) { url_livre(&u); return 0; }
    c->url = strdup(URL);
    c->host = u.host; u.host = 0;
    c->caminho = u.caminho; u.caminho = 0;
    c->porta = u.porta;
    c->fd = -1;
    c->clen = -1;
    c->ret = 0;
    url_livre(&u);
    return c;
}

/* lê uma linha do cabeçalho; volta NULL no fim da conexão */
static char *linha(http_ctx *c) {
    xml13_buf b = {0};
    char ch;
    for (;;) {
        long r = recebe(c->fd, &ch, 1);
        if (r <= 0) { if (!b.p) return 0; break; }
        if (ch == '\n') break;
        if (ch != '\r') xml13_buf_ch(&b, ch);
    }
    if (!b.p) b.p = calloc(1, 1);
    return b.p;
}
static char *apara(const char *s) {
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
    return dup_n(s, n);
}
static void cabecalho(http_ctx *c, const char *l) {
    if (!strncmp(l, "HTTP/", 5)) {
        const char *p = l + 5;
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
        c->ret = atoi(p);
        return;
    }
    if (!strncasecmp(l, "Content-Type:", 13)) {
        free(c->ctype);
        c->ctype = apara(l + 13);
        free(c->mime);
        const char *pv = strchr(c->ctype, ';');
        c->mime = pv ? dup_n(c->ctype, (size_t)(pv - c->ctype)) : strdup(c->ctype);
        size_t n = strlen(c->mime);
        while (n && c->mime[n - 1] == ' ') c->mime[--n] = 0;
        const char *cs = strstr(c->ctype, "charset=");
        if (cs) {
            cs += 8;
            if (*cs == '"') cs++;
            const char *f = cs;
            while (*f && *f != ';' && *f != ' ' && *f != '"') f++;
            free(c->encoding);
            c->encoding = dup_n(cs, (size_t)(f - cs));
        }
    } else if (!strncasecmp(l, "Location:", 9)) {
        free(c->location);
        char *v = apara(l + 9);
        if (v[0] == '/') {
            xml13_buf b = {0};
            char tmp[300];
            snprintf(tmp, sizeof tmp, "http://%s:%d", c->host, c->porta);
            xml13_buf_str(&b, tmp);
            xml13_buf_str(&b, v);
            free(v);
            c->location = b.p;
        } else c->location = v;
    } else if (!strncasecmp(l, "WWW-Authenticate:", 17) || !strncasecmp(l, "Proxy-Authenticate:", 19)) {
        free(c->auth);
        c->auth = apara(strchr(l, ':') + 1);
    } else if (!strncasecmp(l, "Content-Length:", 15)) {
        c->clen = atoi(l + 15);
    }
}

static int http_pedido(http_ctx *c, const char *metodo, const char *input, int ilen, const char *headers) {
    const char *alvo_host = g_proxy ? g_proxy : c->host;
    int alvo_porta = g_proxy ? g_proxy_porta : c->porta;
    c->fd = conecta(alvo_host, alvo_porta);
    if (c->fd < 0) return -1;
    xml13_buf b = {0};
    char tmp[600];
    if (g_proxy) {
        if (c->porta != 80) snprintf(tmp, sizeof tmp, "%s http://%s:%d%s", metodo, c->host, c->porta, c->caminho);
        else snprintf(tmp, sizeof tmp, "%s http://%s%s", metodo, c->host, c->caminho);
    } else snprintf(tmp, sizeof tmp, "%s %s", metodo, c->caminho);
    xml13_buf_str(&b, tmp);
    xml13_buf_str(&b, " HTTP/1.0\r\nHost: ");
    xml13_buf_str(&b, c->host);
    if (c->porta != 80) { snprintf(tmp, sizeof tmp, ":%d", c->porta); xml13_buf_str(&b, tmp); }
    xml13_buf_str(&b, "\r\n");
    if (headers) xml13_buf_str(&b, headers);
    if (input) { snprintf(tmp, sizeof tmp, "Content-Length: %d\r\n", ilen); xml13_buf_str(&b, tmp); }
    xml13_buf_str(&b, "\r\n");
    int r = envia_tudo(c->fd, b.p, b.n);
    free(b.p);
    if (r == 0 && input && ilen > 0) r = envia_tudo(c->fd, input, (size_t)ilen);
    if (r < 0) return -1;
    char *l;
    while ((l = linha(c))) {
        if (!l[0]) { free(l); break; }
        cabecalho(c, l);
        free(l);
    }
    return c->ret ? 0 : -1;
}

void *xmlNanoHTTPMethodRedir(const char *URL, const char *method, const char *input, char **contentType,
                             char **redir, const char *headers, int ilen) {
    if (!URL) return 0;
    if (!method) method = "GET";
    xmlNanoHTTPInit();
    char *atual = strdup(URL);
    int voltas = 0;
    http_ctx *c = 0;
    for (;;) {
        c = http_novo(atual);
        if (!c) { xml13_erro("Not a valid HTTP URI\n"); free(atual); return 0; }
        if (http_pedido(c, method, input, ilen, headers) < 0) { http_livre(c); free(atual); return 0; }
        if (c->location && c->ret >= 300 && c->ret < 400) {
            if (++voltas >= 10) { xml13_erro("Too many redirects, aborting ...\n"); http_livre(c); free(atual); return 0; }
            free(atual);
            atual = strdup(c->location);
            http_livre(c);
            continue;
        }
        break;
    }
    if (contentType) *contentType = c->ctype ? strdup(c->ctype) : 0;
    if (redir) *redir = voltas && strcmp(atual, URL) ? strdup(atual) : 0;
    free(atual);
    return c;
}
void *xmlNanoHTTPMethod(const char *URL, const char *method, const char *input, char **contentType,
                        const char *headers, int ilen) {
    return xmlNanoHTTPMethodRedir(URL, method, input, contentType, 0, headers, ilen);
}
void *xmlNanoHTTPOpen(const char *URL, char **contentType) {
    if (contentType) *contentType = 0;
    return xmlNanoHTTPMethod(URL, 0, 0, contentType, 0, 0);
}
void *xmlNanoHTTPOpenRedir(const char *URL, char **contentType, char **redir) {
    if (contentType) *contentType = 0;
    if (redir) *redir = 0;
    return xmlNanoHTTPMethodRedir(URL, 0, 0, contentType, redir, 0, 0);
}

int xmlNanoHTTPRead(void *ctx, void *dest, int len) {
    http_ctx *c = ctx;
    if (!c || !dest || len <= 0) return -1;
    if (c->clen >= 0 && (long)c->lido >= c->clen) return 0;
    while (c->in.n - c->lido < (size_t)len && !c->fim) {
        char tmp[4096];
        long r = recebe(c->fd, tmp, sizeof tmp);
        if (r <= 0) { c->fim = 1; break; }
        xml13_buf_put(&c->in, tmp, (size_t)r);
        if (c->clen >= 0 && c->in.n >= (size_t)c->clen) c->fim = 1;
    }
    size_t disp = c->in.n - c->lido;
    if (c->clen >= 0 && c->lido + disp > (size_t)c->clen) disp = (size_t)c->clen - c->lido;
    if (disp > (size_t)len) disp = (size_t)len;
    memcpy(dest, c->in.p + c->lido, disp);
    c->lido += disp;
    return (int)disp;
}
void xmlNanoHTTPClose(void *ctx) { http_livre(ctx); }
int xmlNanoHTTPReturnCode(void *ctx) { return ctx ? ((http_ctx *)ctx)->ret : -1; }
const char *xmlNanoHTTPAuthHeader(void *ctx) { return ctx ? ((http_ctx *)ctx)->auth : 0; }
int xmlNanoHTTPContentLength(void *ctx) { return ctx ? ((http_ctx *)ctx)->clen : -1; }
const char *xmlNanoHTTPRedir(void *ctx) { return ctx ? ((http_ctx *)ctx)->location : 0; }
const char *xmlNanoHTTPEncoding(void *ctx) { return ctx ? ((http_ctx *)ctx)->encoding : 0; }
const char *xmlNanoHTTPMimeType(void *ctx) { return ctx ? ((http_ctx *)ctx)->mime : 0; }

static int salva_em(void *ctx, int fd) {
    char b[4096];
    int n, ret = 0;
    while ((n = xmlNanoHTTPRead(ctx, b, sizeof b)) > 0)
        if (write(fd, b, (size_t)n) != n) { ret = -1; break; }
    return ret;
}
int xmlNanoHTTPSave(void *ctxt, const char *filename) {
    if (!ctxt || !filename) return -1;
    int fd, fecha = 1;
    if (!strcmp(filename, "-")) { fd = 1; fecha = 0; }
    else fd = open(filename, 0x0001 | 0x0200 | 0x0400, 0666); /* O_WRONLY|O_CREAT|O_TRUNC */
    if (fd < 0) { xmlNanoHTTPClose(ctxt); return -1; }
    int r = salva_em(ctxt, fd);
    if (fecha) close(fd);
    xmlNanoHTTPClose(ctxt);
    return r;
}
int xmlNanoHTTPFetch(const char *URL, const char *filename, char **contentType) {
    if (!filename) return -1;
    void *c = xmlNanoHTTPOpen(URL, contentType);
    if (!c) return -1;
    return xmlNanoHTTPSave(c, filename);
}

/* ---- callbacks de E/S */
int xmlIOHTTPMatch(const char *filename) { return filename && !strncasecmp(filename, "http://", 7); }
void *xmlIOHTTPOpen(const char *filename) { return xmlNanoHTTPOpen(filename, 0); }
int xmlIOHTTPRead(void *context, char *buffer, int len) {
    if (!buffer || len < 0) return -1;
    return xmlNanoHTTPRead(context, buffer, len);
}
int xmlIOHTTPClose(void *context) { xmlNanoHTTPClose(context); return 0; }

typedef struct { char *uri; xml13_buf b; } http_post;
void *xmlIOHTTPOpenW(const char *post_uri, int compression) {
    (void)compression; /* a 2.9 só comprime com zlib; aqui o corpo vai sem compressão */
    if (!post_uri) return 0;
    http_post *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->uri = strdup(post_uri);
    return p;
}
static int http_post_escreve(void *ctx, const char *buf, int len) {
    http_post *p = ctx;
    if (!p || !buf || len < 0) return -1;
    xml13_buf_put(&p->b, buf, (size_t)len);
    return len;
}
static int http_post_fecha(void *ctx, const char *metodo) {
    http_post *p = ctx;
    if (!p) return -1;
    char *ct = 0;
    void *h = xmlNanoHTTPMethod(p->uri, metodo, p->b.p ? p->b.p : "", &ct,
                                "Content-Type: text/xml\r\n", (int)p->b.n);
    int r = -1;
    if (h) {
        int code = xmlNanoHTTPReturnCode(h);
        r = code >= 200 && code < 300 ? 0 : -1;
        if (r) xml13_erro("xmlIOHTTPCloseWrite: HTTP '%s' of %d bytes to URI %s failed with code %d\n", metodo,
                          (int)p->b.n, p->uri, code);
        xmlNanoHTTPClose(h);
    }
    free(ct);
    free(p->uri);
    free(p->b.p);
    free(p);
    return r;
}
static int http_post_fecha_post(void *ctx) { return http_post_fecha(ctx, "POST"); }
static void *http_post_abre(const char *uri) { return xmlIOHTTPOpenW(uri, 0); }
void xmlRegisterHTTPPostCallbacks(void) {
    typedef int (*reg_t)(int (*)(const char *), void *(*)(const char *), int (*)(void *, const char *, int),
                         int (*)(void *));
    reg_t reg = XF(reg_t, xmlRegisterOutputCallbacks);
    void (*dflt)(void) = XF(void (*)(void), xmlRegisterDefaultOutputCallbacks);
    static int feito;
    if (feito || !reg) return;
    feito = 1;
    /* como na 2.9: garante os callbacks padrão e põe o POST do http:// por cima */
    if (dflt) dflt();
    reg(xmlIOHTTPMatch, http_post_abre, http_post_escreve, http_post_fecha_post);
}

/* ================================================================ FTP */
static char *f_proxy, *f_puser, *f_ppass;
static int f_pporta, f_ptipo, f_init;

typedef struct {
    char *protocol, *hostname, *path, *user, *passwd;
    int port;
    int ctrl, data;
    int passive;
    char resp[1024];
    int rlen;
    int returnValue;
} ftp_ctx;

typedef void (*ftpListCallback)(void *userData, const char *filename, const char *attrib, const char *owner,
                                const char *group, unsigned long size, int links, int year, const char *month,
                                int day, int hour, int minute);
typedef void (*ftpDataCallback)(void *userData, const char *data, int len);

void xmlNanoFTPScanProxy(const char *URL);
void xmlNanoFTPInit(void) {
    if (f_init) return;
    f_pporta = 21;
    const char *e = getenv("no_proxy");
    if (e && e[0] == '*' && !e[1]) { f_init = 1; return; }
    e = getenv("ftp_proxy");
    if (!e) e = getenv("FTP_PROXY");
    if (e) xmlNanoFTPScanProxy(e);
    e = getenv("ftp_proxy_user");
    if (e) { free(f_puser); f_puser = strdup(e); }
    e = getenv("ftp_proxy_password");
    if (e) { free(f_ppass); f_ppass = strdup(e); }
    f_init = 1;
}
void xmlNanoFTPCleanup(void) {
    free(f_proxy); f_proxy = 0;
    free(f_puser); f_puser = 0;
    free(f_ppass); f_ppass = 0;
    f_init = 0;
}
void xmlNanoFTPProxy(const char *host, int port, const char *user, const char *passwd, int type) {
    free(f_proxy); f_proxy = host ? strdup(host) : 0;
    free(f_puser); f_puser = user ? strdup(user) : 0;
    free(f_ppass); f_ppass = passwd ? strdup(passwd) : 0;
    f_pporta = port;
    f_ptipo = type;
    if (f_pporta == 0) f_pporta = 21;
}
void xmlNanoFTPScanProxy(const char *URL) {
    free(f_proxy);
    f_proxy = 0;
    f_pporta = 0;
    if (!URL) return;
    url_t u;
    if (url_le(URL, &u, 21) < 0 || strcmp(u.esquema, "ftp")) {
        xml13_erro("Syntax Error\n");
        if (u.esquema) url_livre(&u);
        return;
    }
    f_proxy = strdup(u.host);
    f_pporta = u.porta;
    url_livre(&u);
}

int xmlNanoFTPUpdateURL(void *ctx, const char *URL) {
    ftp_ctx *c = ctx;
    if (!c || !URL || !c->protocol || !c->hostname) return -1;
    url_t u;
    if (url_le(URL, &u, 21) < 0) return -1;
    int ok = !strcmp(u.esquema, c->protocol) && !strcmp(u.host, c->hostname) && u.porta == c->port;
    if (ok) { free(c->path); c->path = u.caminho; u.caminho = 0; }
    url_livre(&u);
    return ok ? 0 : -1;
}
void *xmlNanoFTPNewCtxt(const char *URL) {
    ftp_ctx *c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->port = 21;
    c->passive = 1;
    c->returnValue = 0;
    c->ctrl = -1;
    c->data = -1;
    if (URL) {
        url_t u;
        if (url_le(URL, &u, 21) == 0 && !strcmp(u.esquema, "ftp")) {
            c->protocol = u.esquema; c->hostname = u.host; c->path = u.caminho; c->port = u.porta;
            c->user = u.user; c->passwd = u.pass;
            u.esquema = u.host = u.caminho = u.user = u.pass = 0;
        }
        url_livre(&u);
    }
    if (!c->hostname) { free(c->protocol); free(c->path); free(c); return 0; }
    return c;
}
void xmlNanoFTPFreeCtxt(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c) return;
    if (c->ctrl >= 0) close(c->ctrl);
    if (c->data >= 0) close(c->data);
    free(c->protocol); free(c->hostname); free(c->path); free(c->user); free(c->passwd);
    free(c);
}

/* resposta multi-linha: "123-..." até "123 ..." */
static int ftp_resposta(ftp_ctx *c, int espera) {
    if (c->ctrl < 0) return -1;
    char l[1024];
    int n = 0, codigo = 0, multi = -1;
    for (;;) {
        char ch;
        if (!espera) {
            xml13_pfd p = {c->ctrl, 1, 0};
            if (poll(&p, 1, 0) <= 0 && n == 0 && multi < 0) return 0;
        }
        long r = recebe(c->ctrl, &ch, 1);
        if (r <= 0) return -1;
        if (ch == '\r') continue;
        if (ch != '\n') { if (n < (int)sizeof l - 1) l[n++] = ch; continue; }
        l[n] = 0;
        snprintf(c->resp, sizeof c->resp, "%s", l);
        c->rlen = n;
        if (n >= 3 && l[0] >= '1' && l[0] <= '5' && l[1] >= '0' && l[1] <= '9' && l[2] >= '0' && l[2] <= '9') {
            int v = (l[0] - '0') * 100 + (l[1] - '0') * 10 + (l[2] - '0');
            if (multi < 0 && n > 3 && l[3] == '-') multi = v;
            else if (multi < 0 || (v == multi && (n == 3 || l[3] == ' '))) { codigo = v; break; }
        }
        n = 0;
        espera = 1;
    }
    return codigo / 100;
}
int xmlNanoFTPGetResponse(void *ctx) { return ctx ? ftp_resposta(ctx, 1) : -1; }
int xmlNanoFTPCheckResponse(void *ctx) { return ctx ? ftp_resposta(ctx, 0) : -1; }

static int ftp_cmd(ftp_ctx *c, const char *fmt, const char *arg) {
    char b[600];
    int n = snprintf(b, sizeof b, fmt, arg ? arg : "");
    if (n < 0 || n >= (int)sizeof b - 2) return -1;
    b[n++] = '\r';
    b[n++] = '\n';
    return envia_tudo(c->ctrl, b, (size_t)n);
}
static int ftp_login(ftp_ctx *c, const char *user, const char *pass) {
    if (ftp_cmd(c, "USER %s", user) < 0) return -1;
    int r = ftp_resposta(c, 1);
    if (r == 2) return 0;
    if (r != 3) return -1;
    if (ftp_cmd(c, "PASS %s", pass) < 0) return -1;
    r = ftp_resposta(c, 1);
    return r == 2 ? 0 : -1;
}

int xmlNanoFTPConnect(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c || !c->hostname) return -1;
    xmlNanoFTPInit();
    int porta = c->port ? c->port : 21;
    c->ctrl = f_proxy ? conecta(f_proxy, f_pporta) : conecta(c->hostname, porta);
    if (c->ctrl < 0) return -1;
    if (ftp_resposta(c, 1) != 2) goto falha;
    const char *user = c->user ? c->user : "anonymous";
    const char *pass = c->passwd ? c->passwd : "anonymous@";
    if (f_proxy) {
        char alvo[400];
        if (f_ptipo == 2 || !f_puser) {
            /* USER user@host direto no proxy */
            if (porta != 21) snprintf(alvo, sizeof alvo, "%s@%s:%d", user, c->hostname, porta);
            else snprintf(alvo, sizeof alvo, "%s@%s", user, c->hostname);
            if (ftp_login(c, alvo, pass) < 0) goto falha;
        } else {
            /* login no proxy e SITE host */
            if (ftp_login(c, f_puser, f_ppass ? f_ppass : "") < 0) goto falha;
            if (ftp_cmd(c, "SITE %s", c->hostname) < 0 || ftp_resposta(c, 1) != 2) goto falha;
            if (ftp_login(c, user, pass) < 0) goto falha;
        }
    } else if (ftp_login(c, user, pass) < 0) goto falha;
    return 0;
falha:
    close(c->ctrl);
    c->ctrl = -1;
    return -1;
}
void *xmlNanoFTPConnectTo(const char *server, int port) {
    if (!server || port <= 0) return 0;
    xmlNanoFTPInit();
    char url[400];
    snprintf(url, sizeof url, "ftp://%s:%d", server, port);
    ftp_ctx *c = xmlNanoFTPNewCtxt(url);
    if (!c) return 0;
    if (xmlNanoFTPConnect(c) < 0) { xmlNanoFTPFreeCtxt(c); return 0; }
    return c;
}
int xmlNanoFTPQuit(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c || c->ctrl < 0) return -1;
    ftp_cmd(c, "QUIT", 0);
    return 0;
}
int xmlNanoFTPCwd(void *ctx, const char *directory) {
    ftp_ctx *c = ctx;
    if (!c || c->ctrl < 0) return -1;
    if (!directory) return 0;
    if (ftp_cmd(c, "CWD %s", directory) < 0) return -1;
    int r = ftp_resposta(c, 1);
    if (r == 4) return -1;
    if (r == 2) return 1;
    if (r == 5) return 0;
    return 0;
}
int xmlNanoFTPDele(void *ctx, const char *file) {
    ftp_ctx *c = ctx;
    if (!c || c->ctrl < 0 || !file) return -1;
    if (ftp_cmd(c, "DELE %s", file) < 0) return -1;
    int r = ftp_resposta(c, 1);
    if (r == 4) return -1;
    if (r == 2) return 1;
    return 0;
}

/* PASV: "227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)" */
int xmlNanoFTPGetConnection(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c || c->ctrl < 0) return -1;
    if (ftp_cmd(c, "PASV", 0) < 0) return -1;
    if (ftp_resposta(c, 1) != 2) { xml13_erro("Invalid answer to PASV\n"); return -1; }
    const char *p = c->resp + 3;
    while (*p && !(*p >= '0' && *p <= '9')) p++;
    int v[6], i = 0;
    while (i < 6 && *p) {
        v[i++] = (int)strtol(p, (char **)&p, 10);
        while (*p && !(*p >= '0' && *p <= '9')) p++;
    }
    if (i < 6) { xml13_erro("Invalid answer to PASV\n"); return -1; }
    char host[32];
    snprintf(host, sizeof host, "%d.%d.%d.%d", v[0], v[1], v[2], v[3]);
    c->data = conecta(host, v[4] * 256 + v[5]);
    return c->data;
}
int xmlNanoFTPCloseConnection(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c || c->ctrl < 0) return -1;
    if (c->data >= 0) { close(c->data); c->data = -1; }
    int r = ftp_resposta(c, 1);
    if (r != 2) { close(c->ctrl); c->ctrl = -1; return -1; }
    return 0;
}

int xmlNanoFTPGetSocket(void *ctx, const char *filename) {
    ftp_ctx *c = ctx;
    if (!c) return -1;
    if (!filename && !c->path) return -1;
    if (xmlNanoFTPGetConnection(c) < 0) return -1;
    if (ftp_cmd(c, "TYPE I", 0) < 0 || ftp_resposta(c, 1) != 2) { close(c->data); c->data = -1; return -1; }
    if (ftp_cmd(c, "RETR %s", filename ? filename : c->path) < 0 || ftp_resposta(c, 1) != 1) {
        close(c->data); c->data = -1;
        return -1;
    }
    return c->data;
}

static int le_dados(ftp_ctx *c, xml13_buf *b) {
    char tmp[4096];
    long r;
    while ((r = recebe(c->data, tmp, sizeof tmp)) > 0) xml13_buf_put(b, tmp, (size_t)r);
    return r < 0 ? -1 : 0;
}

/* linha do LIST no formato do ls -l */
static void lista_linha(const char *l, ftpListCallback cb, void *ud) {
    if (!strncmp(l, "total", 5)) return;
    char campo[9][256];
    int n = 0;
    const char *p = l;
    while (n < 8 && *p) {
        while (*p == ' ') p++;
        int k = 0;
        while (*p && *p != ' ' && k < 255) campo[n][k++] = *p++;
        campo[n][k] = 0;
        if (k) n++;
    }
    while (*p == ' ') p++;
    if (n < 8 || !*p) return;
    snprintf(campo[8], sizeof campo[8], "%s", p);
    char *seta = strstr(campo[8], " -> ");
    if (seta) *seta = 0;
    int ano = 0, hora = 0, min = 0;
    if (strchr(campo[7], ':')) { hora = atoi(campo[7]); min = atoi(strchr(campo[7], ':') + 1); }
    else ano = atoi(campo[7]);
    cb(ud, campo[8], campo[0], campo[2], campo[3], (unsigned long)strtol(campo[4], 0, 10), atoi(campo[1]), ano,
       campo[5], atoi(campo[6]), hora, min);
}
int xmlNanoFTPList(void *ctx, ftpListCallback callback, void *userData, const char *filename) {
    ftp_ctx *c = ctx;
    if (!c) return -1;
    if (!filename) { if (xmlNanoFTPCwd(c, c->path) < 1) return -1; }
    else if (filename[0] != '/' && xmlNanoFTPCwd(c, c->path) < 1) return -1;
    if (xmlNanoFTPGetConnection(c) < 0) return -1;
    if ((filename ? ftp_cmd(c, "LIST -L %s", filename) : ftp_cmd(c, "LIST -L", 0)) < 0 || ftp_resposta(c, 1) != 1) {
        close(c->data); c->data = -1;
        return -1;
    }
    xml13_buf b = {0};
    le_dados(c, &b);
    if (callback && b.p) {
        char *s = b.p;
        while (*s) {
            char *e = s;
            while (*e && *e != '\n') e++;
            char guarda = *e;
            *e = 0;
            size_t n = strlen(s);
            if (n && s[n - 1] == '\r') s[n - 1] = 0;
            lista_linha(s, callback, userData);
            if (!guarda) break;
            s = e + 1;
        }
    }
    free(b.p);
    return xmlNanoFTPCloseConnection(c);
}
int xmlNanoFTPGet(void *ctx, ftpDataCallback callback, void *userData, const char *filename) {
    ftp_ctx *c = ctx;
    if (!c) return -1;
    if (!filename && !c->path) return -1;
    if (!callback) return -1;
    if (xmlNanoFTPGetSocket(c, filename) < 0) return -1;
    char tmp[4096];
    long r;
    while ((r = recebe(c->data, tmp, sizeof tmp)) > 0) callback(userData, tmp, (int)r);
    callback(userData, tmp, 0);
    return xmlNanoFTPCloseConnection(c);
}
int xmlNanoFTPRead(void *ctx, void *dest, int len) {
    ftp_ctx *c = ctx;
    if (!c || c->data < 0 || !dest || len <= 0) return -1;
    long r = recebe(c->data, dest, (size_t)len);
    if (r <= 0) {
        if (r < 0) return -1;
        xmlNanoFTPCloseConnection(c);
        return 0;
    }
    return (int)r;
}
void *xmlNanoFTPOpen(const char *URL) {
    xmlNanoFTPInit();
    if (!URL || strncmp(URL, "ftp://", 6)) return 0;
    ftp_ctx *c = xmlNanoFTPNewCtxt(URL);
    if (!c) return 0;
    if (xmlNanoFTPConnect(c) < 0) { xmlNanoFTPFreeCtxt(c); return 0; }
    if (xmlNanoFTPGetSocket(c, c->path) < 0) { xmlNanoFTPFreeCtxt(c); return 0; }
    return c;
}
int xmlNanoFTPClose(void *ctx) {
    ftp_ctx *c = ctx;
    if (!c) return -1;
    if (c->data >= 0) { close(c->data); c->data = -1; }
    if (c->ctrl >= 0) { xmlNanoFTPQuit(c); close(c->ctrl); c->ctrl = -1; }
    xmlNanoFTPFreeCtxt(c);
    return 0;
}

int xmlIOFTPMatch(const char *filename) { return filename && !strncasecmp(filename, "ftp://", 6); }
void *xmlIOFTPOpen(const char *filename) { return xmlNanoFTPOpen(filename); }
int xmlIOFTPRead(void *context, char *buffer, int len) {
    if (!buffer || len < 0) return -1;
    return xmlNanoFTPRead(context, buffer, len);
}
int xmlIOFTPClose(void *context) { return xmlNanoFTPClose(context); }
