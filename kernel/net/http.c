/* mOS — cliente HTTP/1.1 assíncrono (http:// e https://)
 * DNS → TCP → (TLS) → requisição; Content-Length, chunked ou leitura até o fechamento;
 * até 5 redirecionamentos (absolutos e relativos); tempo limite de inatividade de 15 s.
 * Keep-alive: GET/HEAD/OPTIONS não pedem "Connection: close". Uma resposta HTTP/1.1 lida até o fim (Content-Length,
 * chunked ou sem corpo) e sem "Connection: close" devolve a conexão (TCP e, no https, a sessão TLS já negociada) a um
 * pool de HTTP_POOL conexões ociosas, por até HTTP_POOL_IDLE_MS. A próxima requisição idempotente ao mesmo
 * (esquema, host, porta) a reaproveita e pula DNS, TCP e TLS. Se o servidor tiver fechado a conexão ociosa antes de
 * qualquer byte da resposta, a requisição sai de novo, uma vez, numa conexão nova.
 * Compressão: pede "Accept-Encoding: gzip" (menos em pedidos com Range); um corpo com "Content-Encoding: gzip" é
 * descomprimido no fim (kernel/fs/inflate.c), com o tamanho do trailer ISIZE conferido. Quem chamou recebe o corpo já
 * descomprimido; os cabeçalhos (Content-Encoding, Content-Length) ficam como o servidor mandou.
 * Cookies: cada salto (inclusive os redirecionamentos) manda o Cookie do pote do sistema e guarda os Set-Cookie
 * (kernel/net/cookies.c), salvo HTTP_REQ_NO_COOKIES ou um Cookie dado pelo chamador. */
#include "netpriv.h"
#include "cookies.h"

#define HTTP_TIMEOUT_MS   15000
#define HTTP_MAX_REDIR    5
#define HTTP_HDR_MAX      (32 * 1024)
#define HTTP_BODY_MAX     (128u * 1024 * 1024)
#define HTTP_READ_PER_POLL (256 * 1024)
#define HTTP_USER_AGENT   "mOS/0.1 Horizonte"
#define HTTP_POOL         8         /* conexões ociosas guardadas (todas as origens) */
#define HTTP_POOL_IDLE_MS 20000     /* ociosa por mais que isso: fechada */

i64 zlib_decompress(const u8 *src, u64 slen, u8 *dst, u64 dlen);   /* kernel/fs/inflate.c */

enum { P_RESOLVE, P_CONNECT, P_TLS, P_SEND, P_HEAD, P_BODY, P_DONE };
enum { CH_SIZE, CH_DATA, CH_DATA_END, CH_TRAILER, CH_DONE };

typedef struct {
    /* requisição */
    char method[16];
    char req_ct[96];
    char *req_hdrs;         /* cabeçalhos extras da requisição ("Nome: valor\r\n"...) */
    bool manual_redirect;
    bool no_cookies;        /* HTTP_REQ_NO_COOKIES: nem manda nem guarda */
    char *resp_hdrs; u32 resp_len;
    u8  *req_body;
    u32  req_len;
    /* URL atual */
    char cur[MOS_URL_MAX];
    bool https;
    char host[256];
    u16  port;
    char path[MOS_URL_MAX];
    char scratch[MOS_URL_MAX];   /* Location recebido e o próximo endereço (fora da pilha de 32 KiB) */
    char next[MOS_URL_MAX];
    /* conexão */
    int  phase;
    u32  ip;
    int  sock;
    tls_conn_t *tls;
    u64  deadline;
    int  redirects;
    u8  *out; u32 out_len, out_off;
    char *hdr; u32 hdr_len;
    /* resposta */
    i64  content_length;    /* -1 desconhecido */
    bool chunked;
    u32  cap;
    int  ch_state;
    u32  ch_left;
    char ch_line[80];
    u32  ch_line_len;
    /* keep-alive */
    bool reused;            /* a conexão veio do pool */
    bool fresh_only;        /* a conexão reaproveitada caiu: a nova tentativa abre uma conexão nova */
    bool reusable;          /* a resposta permite devolver a conexão ao pool (HTTP/1.1, sem Connection: close) */
    bool extra;             /* sobraram bytes depois do fim do corpo: a conexão não volta ao pool */
    bool gzip;              /* Content-Encoding: gzip; o corpo é descomprimido no fim */
} hp_t;

/* =================================================================== URL */
static bool url_parse(const char *url, bool *https, char *host, u16 *port, char *path, char *err, usize errn) {
    while (*url == ' ' || *url == '\t') url++;
    const char *p = url;
    *https = false;
    if (!strncasecmp(p, "http://", 7)) p += 7;
    else if (!strncasecmp(p, "https://", 8)) { p += 8; *https = true; }
    else if (strstr(p, "://")) { snprintf(err, errn, "esquema de URL não suportado"); return false; }
    *port = *https ? 443 : 80;

    const char *a = p;
    while (*p && *p != '/' && *p != '?' && *p != '#') p++;
    const char *ae = p;
    for (const char *q = a; q < ae; q++) if (*q == '@') a = q + 1;   /* descarta credenciais */
    if (a < ae && *a == '[') { snprintf(err, errn, "endereços IPv6 não são suportados"); return false; }
    const char *colon = NULL;
    for (const char *q = a; q < ae; q++) if (*q == ':') colon = q;
    const char *he = colon ? colon : ae;
    usize hl = (usize)(he - a);
    if (hl == 0 || hl > 253) { snprintf(err, errn, "URL inválida"); return false; }
    for (usize i = 0; i < hl; i++) host[i] = (char)tolower(a[i]);
    host[hl] = 0;
    if (colon) {
        u32 pv = 0;
        const char *q = colon + 1;
        if (q == ae) pv = *port;
        for (; q < ae; q++) {
            if (!isdigit(*q)) { snprintf(err, errn, "porta inválida na URL"); return false; }
            pv = pv * 10 + (u32)(*q - '0');
            if (pv > 65535) { snprintf(err, errn, "porta inválida na URL"); return false; }
        }
        if (!pv) { snprintf(err, errn, "porta inválida na URL"); return false; }
        *port = (u16)pv;
    }
    /* caminho + consulta (sem fragmento), com escape de caracteres não permitidos */
    usize o = 0;
    if (*p != '/') path[o++] = '/';
    static const char hex[] = "0123456789ABCDEF";
    for (; *p && *p != '#'; p++) {
        u8 c = (u8)*p;
        if (o + 4 >= MOS_URL_MAX) { snprintf(err, errn, "URL longa demais"); return false; }
        if (c <= 0x20 || c >= 0x7F || c == '"' || c == '<' || c == '>') {
            path[o++] = '%'; path[o++] = hex[c >> 4]; path[o++] = hex[c & 15];
        } else path[o++] = (char)c;
    }
    path[o] = 0;
    return true;
}

static void host_port(hp_t *p, char *out, usize n) {
    bool def = (p->https && p->port == 443) || (!p->https && p->port == 80);
    if (def) snprintf(out, n, "%s", p->host);
    else snprintf(out, n, "%s:%u", p->host, p->port);
}

/* resolve um Location relativo à URL atual; false se o resultado não cabe em n (nada é cortado) */
static bool resolve_location(hp_t *p, const char *loc, char *out, usize n) {
    while (*loc == ' ') loc++;
    const char *scheme = p->https ? "https" : "http";
    char hp[280];
    host_port(p, hp, sizeof hp);
    const char *sch = strstr(loc, "://");
    const char *slash = strchr(loc, '/');
    int w;
    if (sch && slash && sch < slash) {
        w = snprintf(out, n, "%s", loc);    /* absoluto (esquema://...) */
    } else if (!strncasecmp(loc, "http://", 7) || !strncasecmp(loc, "https://", 8)) {
        w = snprintf(out, n, "%s", loc);
    } else if (loc[0] == '/' && loc[1] == '/') {
        w = snprintf(out, n, "%s:%s", scheme, loc);
    } else if (loc[0] == '/') {
        w = snprintf(out, n, "%s://%s%s", scheme, hp, loc);
    } else {
        /* relativo: o diretório (ou o caminho sem a consulta, para "?...") do caminho atual */
        const char *path = p->path, *q = strchr(path, '?');
        usize bl = q ? (usize)(q - path) : strlen(path);
        if (loc[0] != '?') {
            while (bl && path[bl - 1] != '/') bl--;
            if (!bl) { path = "/"; bl = 1; }
        }
        w = snprintf(out, n, "%s://%s%.*s%s", scheme, hp, (int)bl, path, loc);
    }
    return w >= 0 && (usize)w < n;
}

/* =================================================================== transporte (TCP ou TLS) */
static int xp_send(hp_t *p, const void *d, int n) { return p->tls ? tls_send(p->tls, d, n) : tcp_send(p->sock, d, n); }
static int xp_recv(hp_t *p, void *b, int n) { return p->tls ? tls_recv(p->tls, b, n) : tcp_recv(p->sock, b, n); }
static void xp_close(hp_t *p) {
    if (p->tls) { tls_free(p->tls); p->tls = NULL; }
    if (p->sock >= 0) { tcp_close(p->sock); p->sock = -1; }
}

/* =================================================================== pool de conexões (keep-alive) */
typedef struct {
    bool used, https;
    u16  port;
    char host[256];
    int  sock;
    tls_conn_t *tls;
    u64  since;
} pooled_t;
static pooled_t pool[HTTP_POOL];
u32 http_pool_stats[2];                     /* conexões reaproveitadas, guardadas (testes e diagnóstico) */
#ifdef MOS_HOST_TEST
static u64 pool_lock(void) { return 0; }
static void pool_unlock(u64 f) { (void)f; }
#else
static spinlock_t pool_spin;
static u64 pool_lock(void) { return spin_lock_irqsave(&pool_spin); }
static void pool_unlock(u64 f) { spin_unlock_irqrestore(&pool_spin, f); }
#endif

static void pooled_close(pooled_t *c) {
    if (c->tls) tls_free(c->tls);
    if (c->sock >= 0) tcp_close(c->sock);
    c->used = false; c->tls = NULL; c->sock = -1;
}

/* idempotentes: podem ir de novo se a conexão reaproveitada cair sem resposta */
static bool method_reusable(const char *m) { return !strcmp(m, "GET") || !strcmp(m, "HEAD") || !strcmp(m, "OPTIONS"); }

/* tira do pool uma conexão aberta para (https, host, port); fecha as vencidas ou que o servidor já fechou */
static bool pool_take(hp_t *p) {
    u64 now = timer_ticks(), f = pool_lock();
    pooled_t got = {0};
    pooled_t dead[HTTP_POOL];
    int ndead = 0;
    for (int i = 0; i < HTTP_POOL; i++) {
        pooled_t *c = &pool[i];
        if (!c->used) continue;
        if (now - c->since > HTTP_POOL_IDLE_MS || tcp_state(c->sock) != TCP_OPEN) {
            dead[ndead++] = *c;
            c->used = false;
            continue;
        }
        if (!got.used && c->https == p->https && c->port == p->port && !strcasecmp(c->host, p->host)) {
            got = *c;
            c->used = false;
        }
    }
    pool_unlock(f);
    for (int i = 0; i < ndead; i++) pooled_close(&dead[i]);   /* fora do lock: tls_free/tcp_close podem enviar */
    if (!got.used) return false;
    p->sock = got.sock;
    p->tls = got.tls;
    http_pool_stats[0]++;
    return true;
}

/* devolve a conexão de p ao pool, se a resposta permitir; senão fecha */
static void conn_release(hp_t *p) {
    bool ok = p->reusable && !p->extra && p->sock >= 0 && tcp_state(p->sock) == TCP_OPEN;
    if (!ok) { xp_close(p); return; }
    pooled_t c = {.used = true, .https = p->https, .port = p->port, .sock = p->sock, .tls = p->tls, .since = timer_ticks()};
    snprintf(c.host, sizeof c.host, "%s", p->host);
    pooled_t old = {0};
    u64 f = pool_lock();
    int slot = -1;
    for (int i = 0; i < HTTP_POOL; i++) if (!pool[i].used) { slot = i; break; }
    if (slot < 0) {                          /* cheio: sai a mais antiga */
        slot = 0;
        for (int i = 1; i < HTTP_POOL; i++) if (pool[i].since < pool[slot].since) slot = i;
        old = pool[slot];
    }
    pool[slot] = c;
    pool_unlock(f);
    if (old.used) pooled_close(&old);
    http_pool_stats[1]++;
    p->sock = -1;
    p->tls = NULL;
}

/* fecha todas as conexões ociosas (rede mudou, testes) */
void http_pool_flush(void) {
    pooled_t all[HTTP_POOL];
    int n = 0;
    u64 f = pool_lock();
    for (int i = 0; i < HTTP_POOL; i++) if (pool[i].used) { all[n++] = pool[i]; pool[i].used = false; }
    pool_unlock(f);
    for (int i = 0; i < n; i++) pooled_close(&all[i]);
}

/* =================================================================== estado */
static int fail(http_req_t *r, const char *fmt, ...) {
    hp_t *p = r->priv;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->error, sizeof r->error, fmt, ap);
    va_end(ap);
    if (p) xp_close(p);
    r->state = -1;
    kprintf("http: %s: %s\n", r->url, r->error);
    return -1;
}

static void touch(hp_t *p) { p->deadline = timer_ticks() + HTTP_TIMEOUT_MS; }

static bool start_url(http_req_t *r, const char *url) {
    hp_t *p = r->priv;
    if (strlen(url) >= sizeof p->cur) { snprintf(r->error, sizeof r->error, "URL longa demais"); r->state = -1; return false; }
    if (p->cur != url) memmove(p->cur, url, strlen(url) + 1);
    if (!url_parse(url, &p->https, p->host, &p->port, p->path, r->error, sizeof r->error)) { r->state = -1; return false; }
    xp_close(p);
    kfree(p->out); p->out = NULL;
    kfree(p->hdr); p->hdr = NULL;
    p->hdr_len = 0;
    kfree(r->body); r->body = NULL;
    r->body_len = 0;
    r->status = 0;
    r->content_type[0] = 0;
    p->cap = 0;
    p->content_length = -1;
    p->chunked = false;
    p->ch_state = CH_SIZE;
    p->ch_line_len = 0;
    p->reused = p->fresh_only = p->reusable = p->extra = p->gzip = false;
    p->phase = P_RESOLVE;
    touch(p);

    /* monta a requisição */
    char hp[280];
    host_port(p, hp, sizeof hp);
    usize hcap = strlen(p->path) + strlen(hp) + strlen(p->req_ct) + (p->req_hdrs ? strlen(p->req_hdrs) : 0) + 512;
    char *head = kmalloc(hcap);
    if (!head) { snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return false; }
    int hl;
    bool has_body = p->req_len || !strcmp(p->method, "POST") || !strcmp(p->method, "PUT") || !strcmp(p->method, "PATCH");
    /* cabeçalhos do chamador, menos os que o cliente controla; User-Agent e Accept só se ele não deu */
    const char *xh = p->req_hdrs ? p->req_hdrs : "";
    bool has_ua = false, has_accept = false, has_ct = false, has_range = false, has_cookie = false;
    for (const char *l = xh; *l;) {
        const char *e = strstr(l, "\r\n");
        usize ln = e ? (usize)(e - l) : strlen(l);
        if (!strncasecmp(l, "Cookie:", 7)) has_cookie = true;
        if (!strncasecmp(l, "User-Agent:", 11)) has_ua = true;
        if (!strncasecmp(l, "Accept:", 7)) has_accept = true;
        if (!strncasecmp(l, "Content-Type:", 13)) has_ct = true;
        if (!strncasecmp(l, "Range:", 6)) has_range = true;
        l += ln + (e ? 2 : 0);
    }
    /* Cookie do pote (o chamador que deu o seu fica com ele) */
    char *ck = NULL;
    int ckl = 0;
    if (!p->no_cookies && !has_cookie && (ck = kmalloc(8192 + 12))) {
        memcpy(ck, "Cookie: ", 8);
        ckl = cookie_header(p->cur, true, cookie_now(), ck + 8, 8192);
        if (ckl) { memcpy(ck + 8 + ckl, "\r\n", 3); ckl += 10; }
        else ck[0] = 0;
    }
    hcap += strlen(xh) + (usize)ckl;
    char *hb = kmalloc(hcap);
    if (!hb) { kfree(ck); kfree(head); snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return false; }
    usize k = 0;
    for (const char *l = xh; *l;) {
        const char *e = strstr(l, "\r\n");
        usize ln = e ? (usize)(e - l) : strlen(l);
        bool skip = !strncasecmp(l, "Host:", 5) || !strncasecmp(l, "Content-Length:", 15) || !strncasecmp(l, "Connection:", 11) ||
                    !strncasecmp(l, "Transfer-Encoding:", 18) || !strncasecmp(l, "Accept-Encoding:", 16) || ln == 0;
        if (!skip && k + ln + 3 < hcap) { memcpy(hb + k, l, ln); k += ln; hb[k++] = '\r'; hb[k++] = '\n'; }
        l += ln + (e ? 2 : 0);
    }
    if (ckl && k + (usize)ckl < hcap) { memcpy(hb + k, ck, (usize)ckl); k += (usize)ckl; }
    kfree(ck);
    hb[k] = 0;
    char ctl[128] = "";
    if (has_body && !has_ct && (p->req_len || p->req_ct[0])) snprintf(ctl, sizeof ctl, "Content-Type: %s\r\n", p->req_ct[0] ? p->req_ct : "application/octet-stream");
    char cll[48] = "";
    if (has_body) snprintf(cll, sizeof cll, "Content-Length: %u\r\n", p->req_len);
    hl = snprintf(head, hcap, "%s %s HTTP/1.1\r\nHost: %s\r\n%s%sAccept-Encoding: %s\r\n%s%s%s%s\r\n",
                  p->method, p->path, hp, has_ua ? "" : "User-Agent: " HTTP_USER_AGENT "\r\n", has_accept ? "" : "Accept: */*\r\n",
                  has_range ? "identity" : "gzip",
                  method_reusable(p->method) ? "" : "Connection: close\r\n", hb, ctl, cll);
    kfree(hb);
    if (hl < 0 || (usize)hl >= hcap) { kfree(head); snprintf(r->error, sizeof r->error, "URL longa demais"); r->state = -1; return false; }
    u32 bl = has_body ? p->req_len : 0;
    p->out = kmalloc((usize)hl + bl);
    if (!p->out) { kfree(head); snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return false; }
    memcpy(p->out, head, hl);
    kfree(head);
    if (bl) memcpy(p->out + hl, p->req_body, bl);
    p->out_len = (u32)hl + bl;
    p->out_off = 0;
    return true;
}

static http_req_t *req_new(const char *url, const char *method) {
    http_req_t *r = kcalloc(1, sizeof(http_req_t));
    if (!r) return NULL;
    hp_t *p = kcalloc(1, sizeof(hp_t));
    if (!p) { kfree(r); return NULL; }
    r->priv = p;
    p->sock = -1;
    snprintf(p->method, sizeof p->method, "%s", method);
    if (url && strlen(url) >= sizeof r->url) {          /* recusa em vez de cortar: o servidor veria outra URL */
        snprintf(r->url, sizeof r->url, "%.200s…", url);
        snprintf(r->error, sizeof r->error, "URL longa demais (%u bytes, máximo %u)", (unsigned)strlen(url), (unsigned)MOS_URL_MAX - 1);
        r->state = -1;
        return r;
    }
    snprintf(r->url, sizeof r->url, "%s", url ? url : "");
    return r;
}

http_req_t *http_get(const char *url) {
    http_req_t *r = req_new(url, "GET");
    if (r && !r->state) start_url(r, r->url);
    return r;
}

http_req_t *http_post(const char *url, const char *content_type, const void *body, u32 len) {
    http_req_t *r = req_new(url, "POST");
    if (!r || r->state) return r;
    hp_t *p = r->priv;
    if (content_type) strncpy(p->req_ct, content_type, sizeof p->req_ct - 1);
    if (len) {
        p->req_body = kmalloc(len);
        if (!p->req_body) { snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return r; }
        memcpy(p->req_body, body, len);
        p->req_len = len;
    }
    start_url(r, r->url);
    return r;
}

http_req_t *http_request(const char *url, const char *method, const char *headers, const void *body, u32 len, int redirect) {
    http_req_t *r = req_new(url, method && *method ? method : "GET");
    if (!r || r->state) return r;
    hp_t *p = r->priv;
    p->manual_redirect = (redirect & HTTP_REQ_MANUAL) != 0;
    p->no_cookies = (redirect & HTTP_REQ_NO_COOKIES) != 0;
    if (headers && *headers) {
        usize hl = strlen(headers);
        p->req_hdrs = kmalloc(hl + 1);
        if (!p->req_hdrs) { snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return r; }
        memcpy(p->req_hdrs, headers, hl + 1);
    }
    if (len) {
        p->req_body = kmalloc(len);
        if (!p->req_body) { snprintf(r->error, sizeof r->error, "sem memória"); r->state = -1; return r; }
        memcpy(p->req_body, body, len);
        p->req_len = len;
    }
    start_url(r, r->url);
    return r;
}

void http_free(http_req_t *r) {
    if (!r) return;
    hp_t *p = r->priv;
    if (p) {
        xp_close(p);
        kfree(p->out);
        kfree(p->hdr);
        kfree(p->req_body);
        kfree(p->req_hdrs);
        kfree(p->resp_hdrs);
        kfree(p);
    }
    kfree(r->body);
    kfree(r->headers);
    kfree(r);
}

float http_progress(http_req_t *r) {
    if (!r) return 0;
    if (r->state == 1) return 1.0f;
    hp_t *p = r->priv;
    if (!p || r->state < 0) return 0;
    switch (p->phase) {
    case P_RESOLVE: return 0.02f;
    case P_CONNECT: return 0.05f;
    case P_TLS:     return 0.08f;
    case P_SEND:    return 0.10f;
    case P_HEAD:    return 0.12f;
    case P_BODY:
        if (p->content_length > 0) return 0.15f + 0.85f * (float)r->body_len / (float)p->content_length;
        return 0.15f + 0.8f * (1.0f - 1.0f / (1.0f + (float)r->body_len / 131072.0f));
    default: return 1.0f;
    }
}

/* =================================================================== corpo */
static bool body_append(http_req_t *r, const u8 *d, u32 n) {
    hp_t *p = r->priv;
    if (!n) return true;
    u64 lim = r->max_body ? r->max_body : HTTP_BODY_MAX;
    if ((u64)r->body_len + n + 1 > lim) { fail(r, "resposta grande demais"); return false; }
    if (r->body_len + n + 1 > p->cap) {
        u32 nc = p->cap ? p->cap : 16384;
        /* tamanho conhecido (Content-Length): uma alocação só, sem dobrar até o dobro do necessário */
        if (!p->cap && p->content_length > 0 && (u64)p->content_length + 1 <= lim) nc = (u32)p->content_length + 1;
        while (nc < r->body_len + n + 1) nc *= 2;
        u8 *nb = krealloc(r->body, nc);
        if (!nb) { fail(r, "sem memória para a resposta (%u bytes)", nc); return false; }
        r->body = nb;
        p->cap = nc;
    }
    memcpy(r->body + r->body_len, d, n);
    r->body_len += n;
    r->body[r->body_len] = 0;
    return true;
}

/* corpo gzip (RFC 1952) → corpo descomprimido; false se inválido */
static bool gunzip_body(http_req_t *r) {
    const u8 *g = r->body;
    u32 n = r->body_len;
    if (n < 18 || g[0] != 0x1f || g[1] != 0x8b || g[2] != 8) return false;
    u8 flg = g[3];
    u32 off = 10;
    if (flg & 4) { if (off + 2 > n) return false; off += 2 + (g[off] | (u32)g[off + 1] << 8); }   /* FEXTRA */
    if (flg & 8) { while (off < n && g[off]) off++; off++; }                                       /* FNAME */
    if (flg & 16) { while (off < n && g[off]) off++; off++; }                                      /* FCOMMENT */
    if (flg & 2) off += 2;                                                                         /* FHCRC */
    if (off + 8 > n) return false;
    u32 isize = g[n - 4] | (u32)g[n - 3] << 8 | (u32)g[n - 2] << 16 | (u32)g[n - 1] << 24;
    u64 lim = r->max_body ? r->max_body : HTTP_BODY_MAX;
    if ((u64)isize + 1 > lim) { fail(r, "resposta grande demais (%u bytes depois do gzip)", isize); return true; }
    u8 *out = kmalloc((usize)isize + 1);
    if (!out) { fail(r, "sem memória para a resposta (%u bytes)", isize); return true; }
    i64 got = zlib_decompress(g + off, n - 8 - off, out, isize);
    if (got != (i64)isize) { kfree(out); return false; }
    out[isize] = 0;
    kfree(r->body);
    r->body = out;
    r->body_len = isize;
    return true;
}

static void finish(http_req_t *r) {
    hp_t *p = r->priv;
    conn_release(p);
    if (p->gzip && r->body_len) {
        if (!gunzip_body(r)) { fail(r, "resposta gzip inválida"); return; }
        if (r->state < 0) return;
    }
    if (!r->body) { r->body = kmalloc(1); if (r->body) r->body[0] = 0; }
    snprintf(r->location, sizeof r->location, "%s", p->cur);
    if (p->resp_hdrs) { kfree(r->headers); r->headers = p->resp_hdrs; p->resp_hdrs = NULL; p->resp_len = 0; }
    p->phase = P_DONE;
    r->state = 1;
}

/* consome bytes do corpo; devolve false em erro */
static bool body_feed(http_req_t *r, const u8 *d, u32 n) {
    hp_t *p = r->priv;
    if (!p->chunked) {
        if (p->content_length >= 0) {
            u64 left = (u64)p->content_length - r->body_len;
            if (n > left) { n = (u32)left; p->extra = true; }
        }
        if (!body_append(r, d, n)) return false;
        if (p->content_length >= 0 && r->body_len >= (u64)p->content_length) finish(r);
        return true;
    }
    u32 i = 0;
    while (i < n && p->ch_state != CH_DONE) {
        switch (p->ch_state) {
        case CH_SIZE:
        case CH_TRAILER: {
            char c = (char)d[i++];
            if (c != '\n') {
                if (p->ch_line_len < sizeof p->ch_line - 1) p->ch_line[p->ch_line_len++] = c;
                break;
            }
            p->ch_line[p->ch_line_len] = 0;
            if (p->ch_line_len && p->ch_line[p->ch_line_len - 1] == '\r') p->ch_line[--p->ch_line_len] = 0;
            if (p->ch_state == CH_TRAILER) {
                if (p->ch_line_len == 0) p->ch_state = CH_DONE;
                p->ch_line_len = 0;
                break;
            }
            u32 sz = 0;
            int digits = 0;
            for (char *q = p->ch_line; *q; q++) {
                int v = isdigit(*q) ? *q - '0' : (tolower(*q) >= 'a' && tolower(*q) <= 'f') ? tolower(*q) - 'a' + 10 : -1;
                if (v < 0) break;
                if (sz > 0x0FFFFFFF) { fail(r, "codificação chunked inválida"); return false; }
                sz = sz * 16 + (u32)v;
                digits++;
            }
            p->ch_line_len = 0;
            if (!digits) {
                if (p->ch_line[0] == 0) break;   /* linha vazia extra: tolera */
                fail(r, "codificação chunked inválida");
                return false;
            }
            if (sz == 0) p->ch_state = CH_TRAILER;
            else { p->ch_left = sz; p->ch_state = CH_DATA; }
            break;
        }
        case CH_DATA: {
            u32 k = MIN(n - i, p->ch_left);
            if (!body_append(r, d + i, k)) return false;
            i += k;
            p->ch_left -= k;
            if (!p->ch_left) p->ch_state = CH_DATA_END;
            break;
        }
        case CH_DATA_END:
            if (d[i++] == '\n') p->ch_state = CH_SIZE;
            break;
        }
    }
    if (p->ch_state == CH_DONE) { if (i < n) p->extra = true; finish(r); }
    return true;
}

/* =================================================================== cabeçalho */
static void trim(char **s, char *e) {
    while (**s == ' ' || **s == '\t') (*s)++;
    while (e > *s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) *--e = 0;
}

/* processa o cabeçalho completo (hdr[0..end)) e o restante já recebido */
static int on_header(http_req_t *r, u32 end) {
    hp_t *p = r->priv;
    p->hdr[end - 1] = 0;
    char *h = p->hdr;
    if (strncmp(h, "HTTP/", 5)) return fail(r, "resposta HTTP inválida");
    char *sp = strchr(h, ' ');
    if (!sp || !isdigit(sp[1]) || !isdigit(sp[2]) || !isdigit(sp[3])) return fail(r, "resposta HTTP inválida");
    int status = (sp[1] - '0') * 100 + (sp[2] - '0') * 10 + (sp[3] - '0');
    u32 rest_off = end, rest_len = p->hdr_len - end;

    if (status >= 100 && status < 200) {
        /* resposta provisória (100 Continue): descarta e espera a definitiva */
        memmove(p->hdr, p->hdr + rest_off, rest_len);
        p->hdr_len = rest_len;
        return 0;
    }
    r->status = status;
    kfree(p->resp_hdrs); p->resp_hdrs = NULL; p->resp_len = 0;
    char *location = p->scratch;
    location[0] = 0;
    bool loc_long = false;
    p->content_length = -1;
    p->chunked = false;
    p->gzip = false;
    bool conn_close = false;
    char *line = strchr(h, '\n');
    while (line) {
        line++;
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        char *colon = strchr(line, ':');
        if (colon) {
            *colon = 0;
            char *name = line, *val = colon + 1;
            trim(&name, colon);
            trim(&val, val + strlen(val));
            {
                /* guarda o cabeçalho para quem chamou (Headers do fetch/XHR) */
                usize nl2 = strlen(name), vl2 = strlen(val);
                char *nb = krealloc(p->resp_hdrs, p->resp_len + nl2 + vl2 + 5);
                if (nb) {
                    p->resp_hdrs = nb;
                    memcpy(nb + p->resp_len, name, nl2); p->resp_len += (u32)nl2;
                    nb[p->resp_len++] = ':'; nb[p->resp_len++] = ' ';
                    memcpy(nb + p->resp_len, val, vl2); p->resp_len += (u32)vl2;
                    nb[p->resp_len++] = '\r'; nb[p->resp_len++] = '\n';
                    nb[p->resp_len] = 0;
                }
            }
            if (!strcasecmp(name, "Set-Cookie")) {
                if (!p->no_cookies) cookie_store(p->cur, val, true, cookie_now());
            } else if (!strcasecmp(name, "Content-Length")) {
                i64 v = 0;
                bool ok = isdigit(*val);
                for (char *q = val; isdigit(*q); q++) v = v * 10 + (*q - '0');
                if (ok) p->content_length = v;
            } else if (!strcasecmp(name, "Transfer-Encoding")) {
                for (char *q = val; *q; q++) if (!strncasecmp(q, "chunked", 7)) p->chunked = true;
            } else if (!strcasecmp(name, "Content-Type")) {
                strncpy(r->content_type, val, sizeof r->content_type - 1);
                r->content_type[sizeof r->content_type - 1] = 0;
            } else if (!strcasecmp(name, "Content-Encoding")) {
                p->gzip = !strcasecmp(val, "gzip") || !strcasecmp(val, "x-gzip");
            } else if (!strcasecmp(name, "Connection")) {
                for (char *q = val; *q; q++) if (!strncasecmp(q, "close", 5)) conn_close = true;
            } else if (!strcasecmp(name, "Location")) {
                usize vl = strlen(val);
                if (vl >= sizeof p->scratch) loc_long = true;
                else memcpy(location, val, vl + 1);
            }
        }
        line = nl;
    }
    if (p->chunked) p->content_length = -1;
    /* volta ao pool só se o fim do corpo for conhecido (sem "ler até fechar") e o servidor não pediu para fechar */
    p->reusable = !strncmp(h, "HTTP/1.1", 8) && !conn_close && method_reusable(p->method) &&
                  (p->chunked || p->content_length >= 0 || status == 204 || status == 304 || !strcmp(p->method, "HEAD"));

    bool is_redir = status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
    if (is_redir && loc_long) return fail(r, "redirecionamento %d com URL longa demais", status);
    bool redirect = is_redir && location[0] && !p->manual_redirect;
    if (redirect) {
        if (p->redirects >= HTTP_MAX_REDIR) return fail(r, "redirecionamentos em excesso");
        p->redirects++;
        r->redirects = p->redirects;
        char *next = p->next;
        if (!resolve_location(p, location, next, sizeof p->next)) return fail(r, "redirecionamento %d com URL longa demais", status);
        kprintf("http: %d → %.160s%s (%u bytes)\n", status, next, strlen(next) > 160 ? "…" : "", (unsigned)strlen(next));
        if ((status == 303 && strcmp(p->method, "HEAD")) || ((status == 301 || status == 302) && !strcmp(p->method, "POST"))) {
            strcpy(p->method, "GET");
            kfree(p->req_body); p->req_body = NULL; p->req_len = 0;
        }
        if (!start_url(r, next)) { kprintf("http: %s\n", r->error); xp_close(p); return -1; }
        return 0;
    }

    bool no_body = status == 204 || status == 304 || !strcmp(p->method, "HEAD");
    p->phase = P_BODY;
    if (no_body || p->content_length == 0) { finish(r); return 1; }
    if (p->content_length > 0) {
        if ((u64)p->content_length + 1 > HTTP_BODY_MAX) return fail(r, "resposta grande demais (%llu bytes)", (u64)p->content_length);
        p->cap = (u32)p->content_length + 1;
        r->body = kmalloc(p->cap);
        if (!r->body) return fail(r, "sem memória para a resposta (%llu bytes)", (u64)p->content_length);
    }
    if (rest_len && !body_feed(r, (u8 *)p->hdr + rest_off, rest_len)) return -1;
    kfree(p->hdr); p->hdr = NULL; p->hdr_len = 0;
    return r->state == 1 ? 1 : 0;
}

/* a conexão reaproveitada caiu antes de qualquer byte da resposta: manda de novo numa conexão nova */
static void retry_fresh(hp_t *p) {
    kprintf("http: %s: conexão reaproveitada fechada pelo servidor; abrindo outra\n", p->host);
    xp_close(p);
    p->reused = false;
    p->fresh_only = true;
    p->out_off = 0;
    kfree(p->hdr); p->hdr = NULL; p->hdr_len = 0;
    p->phase = P_RESOLVE;
    touch(p);
}

/* =================================================================== máquina de estados */
int http_poll(http_req_t *r) {
    if (!r) return -1;
    if (r->state) return r->state;
    hp_t *p = r->priv;
    u64 now = timer_ticks();
    static u8 buf[16384];

    for (int iter = 0; iter < 8 && r->state == 0; iter++) {
        switch (p->phase) {
        case P_RESOLVE: {
            if (!p->fresh_only && method_reusable(p->method) && pool_take(p)) {
                p->reused = true;            /* DNS, TCP e TLS já feitos */
                p->phase = P_SEND;
                touch(p);
                break;
            }
            int d = dns_resolve(p->host, &p->ip);
            if (d < 0) return fail(r, "não foi possível resolver %s: %s", p->host, dns_error(p->host));
            if (d == 0) {
                if (now > p->deadline) return fail(r, net_configured() ? "tempo esgotado ao resolver %s" : "sem conexão de rede (%s)", p->host);
                return 0;
            }
            if (!net_configured()) return fail(r, "sem conexão de rede");
            p->sock = tcp_connect(p->ip, p->port);
            if (p->sock < 0) return fail(r, "não foi possível abrir conexão com %s", p->host);
            p->phase = P_CONNECT;
            touch(p);
            break;
        }
        case P_CONNECT: {
            int st = tcp_state(p->sock);
            if (st == TCP_CONNECTING) {
                if (now > p->deadline) return fail(r, "tempo esgotado ao conectar a %s", p->host);
                return 0;
            }
            if (st == TCP_ERROR) return fail(r, "%s:%u: %s", p->host, p->port, tcp_error_reason(p->sock));
            if (st != TCP_OPEN) return fail(r, "conexão encerrada por %s", p->host);
            if (p->https) {
                p->tls = tls_new(p->sock, p->host);
                if (!p->tls) return fail(r, "não foi possível iniciar a sessão TLS com %s", p->host);
                p->phase = P_TLS;
            } else p->phase = P_SEND;
            touch(p);
            break;
        }
        case P_TLS: {
            int h = tls_handshake(p->tls);
            if (h < 0) {
                const char *e = tls_error(p->tls);
                return fail(r, "TLS: %s", e && *e ? e : "falha na negociação");
            }
            if (h == 0) {
                if (now > p->deadline) return fail(r, "tempo esgotado na negociação TLS com %s", p->host);
                return 0;
            }
            p->phase = P_SEND;
            touch(p);
            break;
        }
        case P_SEND: {
            if (p->out_off < p->out_len) {
                int n = xp_send(p, p->out + p->out_off, (int)(p->out_len - p->out_off));
                if (n < 0 && p->reused) { retry_fresh(p); break; }
                if (n < 0) return fail(r, "falha ao enviar a requisição");
                if (n > 0) { p->out_off += (u32)n; touch(p); }
                else if (now > p->deadline) return fail(r, "tempo esgotado ao enviar a requisição");
            }
            if (p->out_off < p->out_len) return 0;
            /* p->out fica até a resposta: se a conexão reaproveitada tiver caído, a requisição sai de novo */
            if (!p->reused) { kfree(p->out); p->out = NULL; }
            p->phase = P_HEAD;
            p->hdr = kmalloc(HTTP_HDR_MAX + 1);
            if (!p->hdr) return fail(r, "sem memória");
            p->hdr_len = 0;
            touch(p);
            break;
        }
        case P_HEAD: {
            /* procura o fim do cabeçalho no que já foi recebido (inclusive após 100 Continue) */
            for (;;) {
                u32 end = 0;
                for (u32 i = 3; i < p->hdr_len; i++)
                    if (p->hdr[i] == '\n' && p->hdr[i - 1] == '\r' && p->hdr[i - 2] == '\n' && p->hdr[i - 3] == '\r') { end = i + 1; break; }
                if (!end)
                    for (u32 i = 1; i < p->hdr_len; i++) if (p->hdr[i] == '\n' && p->hdr[i - 1] == '\n') { end = i + 1; break; }
                if (!end) break;
                int rr = on_header(r, end);
                if (rr < 0) return -1;
                if (rr > 0 || p->phase != P_HEAD) break;
            }
            if (r->state || p->phase != P_HEAD) break;
            if (p->hdr_len >= HTTP_HDR_MAX) return fail(r, "cabeçalho HTTP grande demais");
            int n = xp_recv(p, p->hdr + p->hdr_len, (int)(HTTP_HDR_MAX - p->hdr_len));
            if (n < 0 && p->reused && !p->hdr_len) { retry_fresh(p); break; }   /* o servidor fechou a ociosa */
            if (n < 0) return fail(r, p->hdr_len ? "resposta HTTP incompleta" : "conexão encerrada antes da resposta");
            if (n == 0) {
                if (now > p->deadline) return fail(r, "tempo esgotado aguardando resposta de %s", p->host);
                return 0;
            }
            p->hdr_len += (u32)n;
            touch(p);
            break;
        }
        case P_BODY: {
            u32 got = 0;
            while (r->state == 0 && got < HTTP_READ_PER_POLL) {
                int n = xp_recv(p, buf, sizeof buf);
                if (n < 0) {
                    if (p->chunked) return fail(r, "conexão encerrada prematuramente (%u bytes recebidos)", r->body_len);
                    if (p->content_length >= 0 && (i64)r->body_len < p->content_length)
                        return fail(r, "conexão encerrada prematuramente (%u de %llu bytes)", r->body_len, (u64)p->content_length);
                    finish(r);
                    break;
                }
                if (n == 0) {
                    if (now > p->deadline) return fail(r, "tempo esgotado recebendo dados de %s", p->host);
                    return 0;
                }
                got += (u32)n;
                touch(p);
                if (!body_feed(r, buf, (u32)n)) return -1;
            }
            if (r->state == 0) return 0;
            break;
        }
        default:
            break;
        }
    }
    return r->state;
}
