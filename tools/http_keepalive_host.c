/* mOS — teste de host do keep-alive do cliente HTTP do kernel (kernel/net/http.c).
 *
 * O http.c real roda contra um servidor falso que atende várias requisições na mesma conexão (TCP e TLS de
 * mentira). Cobre:
 *   1. GET seguido de GET ao mesmo host: uma conexão só, sem "Connection: close" na requisição;
 *   2. corpo chunked e 304 sem corpo também devolvem a conexão;
 *   3. "Connection: close", HTTP/1.0, corpo até o fechamento e bytes a mais depois do corpo não voltam ao pool;
 *   4. outro host, outra porta ou outro esquema abrem conexão nova;
 *   5. POST pede "Connection: close" e não pega conexão do pool;
 *   6. conexão ociosa que o servidor fechou (FIN) é descartada; a que cai sem resposta é refeita uma vez;
 *   7. ociosa há mais de 20 s é fechada; com mais de 8 ociosas sai a mais antiga.
 *
 *   gcc -std=gnu11 -w -DMOS_HOST_TEST -Ikernel/include -Itools tools/http_keepalive_host.c kernel/net/http.c \
 *       -o /tmp/http-keepalive && /tmp/http-keepalive
 */
#include "net.h"
#include "cookies.h"
int printf(const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
void *malloc(usize n);
void *calloc(usize a, usize b);
void *realloc(void *p, usize n);
void free(void *p);
char *strstr(const char *h, const char *n);

/* ------------------------------------------------------------------ kernel falso */
void *kmalloc(usize n) { return malloc(n ? n : 1); }
void *kcalloc(usize a, usize b) { return calloc(a ? a : 1, b ? b : 1); }
void *krealloc(void *p, usize n) { return realloc(p, n ? n : 1); }
void kfree(void *p) { free(p); }
void kprintf(const char *fmt, ...) { (void)fmt; }
static u64 now_ms = 1000;
u64 timer_ticks(void) { return now_ms; }
bool net_configured(void) { return true; }
static int dns_calls;
int dns_resolve(const char *h, u32 *ip) { (void)h; dns_calls++; *ip = 0x01020304; return 1; }
const char *dns_error(const char *h) { (void)h; return "teste"; }

/* ------------------------------------------------------------------ servidor falso: várias respostas por conexão */
#define MAXC 32
#define MAXR 4
static struct {
    u16 port;
    char *sent; usize sent_n;
    const char *resp[MAXR];
    usize resp_len[MAXR];
    int served;              /* respostas já entregues por inteiro */
    usize off;               /* posição na resposta atual */
    bool fin;                /* o servidor fechou (tcp_state = TCP_PEER_CLOSED) */
    bool eof_after;          /* o servidor fecha logo depois de mandar a última resposta */
    bool closed_by_client;
} conn[MAXC];
static int nconn;
static const char *script[MAXC][MAXR];   /* respostas da i-ésima conexão a abrir */
static bool script_eof[MAXC];
static usize script_len[MAXC][MAXR];     /* 0: strlen (respostas com bytes zero dão o tamanho) */

static int requests_seen(int s) {        /* requisições completas recebidas (sem corpo: termina em \r\n\r\n) */
    int n = 0;
    for (const char *q = conn[s].sent; q && (q = strstr(q, "\r\n\r\n")); q += 4) n++;
    return n;
}

int tcp_connect(u32 ip, u16 port) {
    (void)ip;
    if (nconn >= MAXC) return -1;
    conn[nconn].sent = calloc(1, 1);
    conn[nconn].port = port;
    for (int k = 0; k < MAXR; k++) { conn[nconn].resp[k] = script[nconn][k]; conn[nconn].resp_len[k] = script_len[nconn][k]; }
    conn[nconn].eof_after = script_eof[nconn];
    return nconn++;
}
int tcp_state(int s) { return conn[s].fin ? TCP_PEER_CLOSED : TCP_OPEN; }
const char *tcp_error_reason(int s) { (void)s; return "?"; }
int tcp_send(int s, const void *d, int n) {
    if (conn[s].fin) return -1;
    conn[s].sent = realloc(conn[s].sent, conn[s].sent_n + (usize)n + 1);
    memcpy(conn[s].sent + conn[s].sent_n, d, (usize)n);
    conn[s].sent_n += (usize)n;
    conn[s].sent[conn[s].sent_n] = 0;
    return n;
}
int tcp_recv(int s, void *b, int max) {
    if (conn[s].served >= requests_seen(s)) return conn[s].fin || (conn[s].eof_after && conn[s].served) ? -1 : 0;
    const char *r = conn[s].served < MAXR ? conn[s].resp[conn[s].served] : NULL;
    if (!r) return -1;                                                       /* o servidor fecha sem responder */
    usize rl = conn[s].resp_len[conn[s].served] ? conn[s].resp_len[conn[s].served] : strlen(r);
    usize left = rl - conn[s].off;
    usize k = left < (usize)max ? left : (usize)max;
    memcpy(b, r + conn[s].off, k);
    conn[s].off += k;
    if (conn[s].off == rl) { conn[s].served++; conn[s].off = 0; }
    return (int)k;
}
void tcp_close(int s) { conn[s].closed_by_client = true; }
typedef struct { int s; } fake_tls;
static int tls_handshakes;
tls_conn_t *tls_new(int s, const char *host) { (void)host; fake_tls *t = malloc(sizeof *t); t->s = s; tls_handshakes++; return (tls_conn_t *)t; }
int tls_handshake(tls_conn_t *c) { (void)c; return 1; }
int tls_send(tls_conn_t *c, const void *d, int n) { return tcp_send(((fake_tls *)c)->s, d, n); }
int tls_recv(tls_conn_t *c, void *b, int max) { return tcp_recv(((fake_tls *)c)->s, b, max); }
void tls_free(tls_conn_t *c) { free(c); }
const char *tls_error(tls_conn_t *c) { (void)c; return ""; }

/* ------------------------------------------------------------------ apoio */
extern u32 http_pool_stats[2];
static int ok, total;
static void check(int cond, const char *what) {
    total++;
    if (cond) ok++;
    printf("%s %s\n", cond ? "  ok  " : "  FALHA", what);
}
static void reset(void) {
    http_pool_flush();
    for (int i = 0; i < nconn; i++) free(conn[i].sent);
    memset(conn, 0, sizeof conn);
    memset(script, 0, sizeof script);
    memset(script_eof, 0, sizeof script_eof);
    memset(script_len, 0, sizeof script_len);
    nconn = 0;
    dns_calls = 0;
    tls_handshakes = 0;
}
/* faz a requisição até o fim; devolve o http_req_t (o chamador libera) */
static http_req_t *fetch(const char *method, const char *url) {
    http_req_t *r = !strcmp(method, "POST") ? http_post(url, "text/plain", "x", 1) : http_request(url, method, NULL, NULL, 0, 0);
    for (int i = 0; i < 2000 && !http_poll(r); i++) now_ms += 1;
    return r;
}
static bool get_ok(const char *url, const char *body) {
    http_req_t *r = fetch("GET", url);
    bool good = r->state == 1 && r->status / 100 == 2 && (!body || (r->body && !strcmp((char *)r->body, body)));
    if (!good) printf("        (estado %d, status %d, erro \"%s\")\n", r->state, r->status, r->error);
    http_free(r);
    return good;
}


/* ------------------------------------------------------------------ gzip (gerado com o gzip do Python, mtime=0) */
static const char GZ_TXT[] = "<html>mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime mOS comprime e descomprime </html>";
static const unsigned char GZ[] = {31,139,8,0,0,0,0,0,0,255,179,201,40,201,205,177,203,245,15,86,72,206,207,45,40,202,204,77,85,72,85,72,73,45,134,243,70,165,70,165,70,165,70,165,176,74,217,232,131,139,15,0,8,75,245,91,69,4,0,0};

#define OK5(b) "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n" b

int main(void) {
    /* 1. dois GETs, uma conexão */
    reset();
    script[0][0] = "HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\num..";
    script[0][1] = "HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\ndois";
    u32 reused0 = http_pool_stats[0];
    check(get_ok("http://a.example/1", "um.."), "1º GET");
    check(get_ok("http://a.example/2", "dois"), "2º GET ao mesmo host");
    check(nconn == 1, "uma conexão só para os dois GETs");
    check(dns_calls == 1, "o 2º GET não consulta o DNS");
    check(http_pool_stats[0] == reused0 + 1, "contador: uma conexão reaproveitada");
    check(!strstr(conn[0].sent, "Connection: close"), "GET não pede Connection: close");
    check(!conn[0].closed_by_client, "a conexão continua aberta no pool");

    /* 2. chunked e 304 devolvem a conexão */
    reset();
    script[0][0] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n0\r\n\r\n";
    script[0][1] = "HTTP/1.1 304 Not Modified\r\nETag: x\r\n\r\n";
    script[0][2] = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok";
    check(get_ok("http://b.example/c", "abc"), "corpo chunked");
    http_req_t *r = fetch("GET", "http://b.example/c");
    check(r->state == 1 && r->status == 304, "304 na mesma conexão");
    http_free(r);
    check(get_ok("http://b.example/d", "ok"), "depois do 304, a mesma conexão segue");
    check(nconn == 1, "chunked + 304 + 200: uma conexão");

    /* 3. o que não volta ao pool */
    reset();
    script[0][0] = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nc1";
    script[1][0] = "HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\nc2";
    script[2][0] = "HTTP/1.1 200 OK\r\n\r\nate-fechar";              /* sem tamanho: lê até o servidor fechar */
    script_eof[2] = true;
    script[3][0] = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nc4LIXO";  /* bytes a mais depois do corpo */
    script[4][0] = OK5("final");
    check(get_ok("http://c.example/", "c1"), "resposta com Connection: close");
    check(get_ok("http://c.example/", "c2"), "HTTP/1.0 abre outra conexão");
    check(get_ok("http://c.example/", "ate-fechar"), "HTTP/1.0 não voltou ao pool; corpo até o fechamento");
    check(get_ok("http://c.example/", "c4"), "corpo até o fechamento não voltou ao pool");
    check(get_ok("http://c.example/", "final"), "bytes a mais depois do corpo: a conexão não volta");
    check(nconn == 5 && conn[0].closed_by_client && conn[1].closed_by_client && conn[3].closed_by_client,
          "cinco conexões, as que não podiam voltar foram fechadas");

    /* 4. outra origem */
    reset();
    for (int i = 0; i < 4; i++) { script[i][0] = OK5("abcde"); script[i][1] = OK5("fghij"); }
    check(get_ok("http://d.example/", "abcde"), "http://d.example");
    check(get_ok("http://e.example/", "abcde"), "outro host: conexão nova");
    check(get_ok("http://d.example:8080/", "abcde"), "outra porta: conexão nova");
    check(get_ok("https://d.example/", "abcde"), "https: conexão nova");
    check(nconn == 4, "quatro origens, quatro conexões");
    check(get_ok("https://d.example/x", "fghij") && nconn == 4 && tls_handshakes == 1,
          "https de novo: a sessão TLS do pool, sem novo handshake");
    check(get_ok("http://D.EXAMPLE/y", "fghij") && nconn == 4, "host sem diferença de maiúsculas");

    /* 5. POST */
    reset();
    script[0][0] = OK5("post1");
    script[1][0] = OK5("get..");
    script[1][1] = OK5("get2.");
    r = fetch("POST", "http://f.example/p");
    check(r->state == 1 && strstr(conn[0].sent, "Connection: close"), "POST pede Connection: close");
    http_free(r);
    check(get_ok("http://f.example/g", "get..") && nconn == 2, "a conexão do POST não volta ao pool");
    r = fetch("POST", "http://f.example/p");
    check(nconn == 3, "POST não pega a conexão ociosa do GET");
    http_free(r);
    check(get_ok("http://f.example/g", "get2.") && nconn == 3, "o GET seguinte ainda acha a ociosa");

    /* 6. conexão ociosa que o servidor fechou */
    reset();
    script[0][0] = OK5("prim.");
    script[1][0] = OK5("segu.");
    script[1][1] = NULL;                    /* depois desta, a conexão 1 cai sem responder */
    script[2][0] = OK5("terc.");
    check(get_ok("http://g.example/", "prim."), "1ª requisição");
    conn[0].fin = true;                     /* FIN chegou enquanto estava ociosa */
    check(get_ok("http://g.example/", "segu.") && nconn == 2, "FIN na ociosa: descartada, conexão nova");
    check(conn[0].closed_by_client, "a ociosa fechada pelo servidor é liberada");
    check(get_ok("http://g.example/", "terc."), "servidor derruba a reaproveitada sem responder: refeita");
    check(nconn == 3 && requests_seen(1) == 2 && requests_seen(2) == 1, "a requisição saiu de novo numa conexão nova");

    /* 7. tempo ocioso e limite do pool */
    reset();
    script[0][0] = OK5("velha");
    script[1][0] = OK5("nova.");
    check(get_ok("http://h.example/", "velha"), "requisição");
    now_ms += 21000;
    check(get_ok("http://h.example/", "nova.") && nconn == 2 && conn[0].closed_by_client,
          "ociosa há mais de 20 s: fechada, conexão nova");
    reset();
    char url[64];
    for (int i = 0; i < 9; i++) { script[i][0] = OK5("abcde"); script[i][1] = OK5("fghij"); }
    for (int i = 0; i < 9; i++) { snprintf(url, sizeof url, "http://h%d.example/", i); get_ok(url, "abcde"); now_ms += 10; }
    check(nconn == 9 && conn[0].closed_by_client && !conn[1].closed_by_client, "nove ociosas: sai a mais antiga");
    check(get_ok("http://h8.example/z", "fghij") && nconn == 9, "a mais nova continua no pool");

    /* 8. gzip */
    reset();
    static char g1[4096], g2[4096], g3[4096];
    int h1 = snprintf(g1, sizeof g1, "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: %u\r\n\r\n", (unsigned)sizeof GZ);
    memcpy(g1 + h1, GZ, sizeof GZ);
    script[0][0] = g1; script_len[0][0] = (usize)h1 + sizeof GZ;
    /* chunked: o gzip em dois pedaços */
    usize half = sizeof GZ / 2;
    int h2 = snprintf(g2, sizeof g2, "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nTransfer-Encoding: chunked\r\n\r\n%x\r\n", (unsigned)half);
    memcpy(g2 + h2, GZ, half); h2 += (int)half;
    h2 += snprintf(g2 + h2, sizeof g2 - h2, "\r\n%x\r\n", (unsigned)(sizeof GZ - half));
    memcpy(g2 + h2, GZ + half, sizeof GZ - half); h2 += (int)(sizeof GZ - half);
    h2 += snprintf(g2 + h2, sizeof g2 - h2, "\r\n0\r\n\r\n");
    script[0][1] = g2; script_len[0][1] = (usize)h2;
    check(get_ok("http://z.example/a", GZ_TXT), "gzip com Content-Length: corpo descomprimido");
    check(strstr(conn[0].sent, "Accept-Encoding: gzip") != NULL, "a requisição pede gzip");
    check(get_ok("http://z.example/b", GZ_TXT), "gzip chunked em dois pedaços");
    check(nconn == 1, "respostas gzip devolvem a conexão ao pool");
    /* gzip corrompido: falha com mensagem */
    int h3 = snprintf(g3, sizeof g3, "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: %u\r\n\r\n", (unsigned)sizeof GZ);
    memcpy(g3 + h3, GZ, sizeof GZ);
    g3[h3 + 12] ^= 0x55;
    script[1][0] = g3; script_len[1][0] = (usize)h3 + sizeof GZ;
    http_req_t *rz = fetch("GET", "http://y.example/");
    check(rz->state == -1 && strstr(rz->error, "gzip"), "gzip corrompido falha com \"resposta gzip inválida\"");
    http_free(rz);
    /* Range pede identity; resposta sem Content-Encoding passa intacta */
    script[2][0] = OK5("parte");
    rz = http_request("http://x.example/", "GET", "Range: bytes=0-4\r\n", NULL, 0, 0);
    for (int i = 0; i < 2000 && !http_poll(rz); i++) now_ms += 1;
    check(rz->state == 1 && strstr(conn[2].sent, "Accept-Encoding: identity") && !strcmp((char *)rz->body, "parte"),
          "pedido com Range pede identity");
    http_free(rz);

    /* 9. cookies: Set-Cookie guardado (também no salto de redirecionamento), Cookie mandado no próximo pedido,
     *    HTTP_REQ_NO_COOKIES e o Cookie do chamador */
    reset();
    script[0][0] = "HTTP/1.1 302 Found\r\nSet-Cookie: sid=abc; Path=/; HttpOnly\r\nLocation: /dentro\r\nContent-Length: 0\r\n\r\n";
    script[1][0] = "HTTP/1.1 200 OK\r\nSet-Cookie: tema=escuro; Max-Age=3600\r\nSet-Cookie: lixo=1; Domain=outro.example\r\nContent-Length: 2\r\n\r\nok";
    script[1][1] = OK5("depoi");
    script[1][2] = OK5("sem-c");
    check(get_ok("http://ck.example/entrar", "ok"), "login com redirecionamento");
    const char *seg = strstr(conn[1].sent, "GET /dentro");
    check(seg && strstr(seg, "Cookie: sid=abc\r\n"), "o salto do redirecionamento manda o cookie que o 302 gravou");
    check(get_ok("http://ck.example/conta", "depoi"), "pedido seguinte");
    seg = strstr(conn[1].sent, "GET /conta");
    check(seg && strstr(seg, "Cookie: sid=abc; tema=escuro\r\n"), "o pedido seguinte manda os dois (o de outro domínio foi recusado)");
    http_req_t *rc = http_request("http://ck.example/x", "GET", NULL, NULL, 0, HTTP_REQ_NO_COOKIES);
    for (int i = 0; i < 2000 && !http_poll(rc); i++) now_ms += 1;
    seg = strstr(conn[1].sent, "GET /x");
    check(rc->state == 1 && seg && !strstr(seg, "Cookie:"), "HTTP_REQ_NO_COOKIES não manda cookie");
    http_free(rc);
    script[2][0] = OK5("cham1");
    rc = http_request("http://ck.example/y", "GET", "Cookie: meu=1\r\n", NULL, 0, 0);
    for (int i = 0; i < 2000 && !http_poll(rc); i++) now_ms += 1;
    int ci = nconn - 1;
    seg = strstr(conn[ci].sent, "GET /y");
    check(rc->state == 1 && seg && strstr(seg, "Cookie: meu=1\r\n") && !strstr(seg, "sid=abc"), "o Cookie do chamador fica sozinho");
    http_free(rc);
    cookie_clear_all();

    reset();
    printf("http-keepalive: %d/%d\n", ok, total);
    return ok == total ? 0 : 1;
}
