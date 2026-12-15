/* mOS — teste de host do WebSocket (kernel/web/web_net.c + web_net.js). O fluxo TCP/TLS (nstream.h) é um servidor
 * falso da RFC 6455 aqui mesmo: confere o handshake (chave, versão, Origin, subprotocolos, Cookie), exige quadros do
 * cliente mascarados, ecoa texto e binário, responde ping e close, e por caminho simula as falhas (404, aceite errado,
 * extensão e subprotocolo não pedidos, quadro mascarado do servidor, UTF-8 inválido, queda sem close), mensagens
 * fragmentadas, ping do servidor e entrega picada em pedaços de 3 bytes. */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "js.h"
#include "crypto.h"
#include "cookies.h"
#include "nstream.h"
#include "tools/web_host.h"

/* ------------------------------------------------------------ servidor falso */
#define FS_MAX 32
typedef struct {
    bool used, shaken, close_after, dead, refused;
    int polls, seq;
    char host[64], path[128];
    int port;
    bool tls;
    u8 *cin; int cinlen, cincap;
    u8 *out; int outlen, outcap, outoff;
    char log[4096];
    char req[2048];
} fsrv_t;
static fsrv_t fs[FS_MAX];
static int fs_closed, fs_seq;

static void out_put(fsrv_t *s, const void *d, int n) {
    if (s->outlen + n > s->outcap) { s->outcap = (s->outlen + n) * 2 + 256; s->out = krealloc(s->out, (usize)s->outcap); }
    memcpy(s->out + s->outlen, d, (usize)n);
    s->outlen += n;
}
static void out_frame(fsrv_t *s, int b0, const u8 *d, int n, bool mask) {
    u8 h[14];
    int k = 0;
    h[k++] = (u8)b0;
    if (n < 126) h[k++] = (u8)((mask ? 0x80 : 0) | n);
    else if (n < 65536) { h[k++] = (u8)((mask ? 0x80 : 0) | 126); h[k++] = (u8)(n >> 8); h[k++] = (u8)n; }
    else { h[k++] = (u8)((mask ? 0x80 : 0) | 127); for (int i = 0; i < 8; i++) h[k++] = i < 4 ? 0 : (u8)(n >> (8 * (7 - i))); }
    if (mask) { h[k++] = 1; h[k++] = 2; h[k++] = 3; h[k++] = 4; }
    out_put(s, h, k);
    if (mask) { for (int i = 0; i < n; i++) { u8 c = d[i] ^ (u8)(1 + (i & 3)); out_put(s, &c, 1); } }
    else if (n) out_put(s, d, n);
}
static void logf_(fsrv_t *s, const char *t) {
    int l = (int)strlen(s->log);
    if (l + (int)strlen(t) + 2 < (int)sizeof s->log) { if (l) strcat(s->log, "|"); strcat(s->log, t); }
}
static const char b64t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void b64(const u8 *d, int n, char *out) {
    int k = 0;
    for (int i = 0; i < n; i += 3) {
        u32 v = (u32)d[i] << 16 | (i + 1 < n ? (u32)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        out[k++] = b64t[v >> 18 & 63]; out[k++] = b64t[v >> 12 & 63];
        out[k++] = i + 1 < n ? b64t[v >> 6 & 63] : '='; out[k++] = i + 2 < n ? b64t[v & 63] : '=';
    }
    out[k] = 0;
}
static bool hdr(const char *req, const char *name, char *out, int cap) {
    int nl = (int)strlen(name);
    for (const char *l = strstr(req, "\r\n"); l && l[2]; l = strstr(l + 2, "\r\n")) {
        const char *a = l + 2;
        if (!strncasecmp(a, name, (usize)nl) && a[nl] == ':') {
            a += nl + 1;
            while (*a == ' ') a++;
            const char *e = strstr(a, "\r\n");
            int n = e ? (int)(e - a) : (int)strlen(a);
            if (n >= cap) n = cap - 1;
            memcpy(out, a, (usize)n);
            out[n] = 0;
            return true;
        }
    }
    return false;
}

static void srv_handshake(fsrv_t *s, int end) {
    int rl = end < (int)sizeof s->req - 1 ? end : (int)sizeof s->req - 1;
    memcpy(s->req, s->cin, (usize)rl);
    s->req[rl] = 0;
    const char *sp = strchr(s->req, ' ');
    if (sp) { const char *e = strchr(sp + 1, ' '); int n = e ? (int)(e - sp - 1) : 0; if (n > 127) n = 127; memcpy(s->path, sp + 1, (usize)n); s->path[n] = 0; }
    char key[64] = "", ver[8] = "", cat[128], acc[40];
    hdr(s->req, "Sec-WebSocket-Key", key, sizeof key);
    hdr(s->req, "Sec-WebSocket-Version", ver, sizeof ver);
    snprintf(cat, sizeof cat, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
    u8 h[20];
    sha1(cat, strlen(cat), h);
    b64(h, 20, acc);
    if (strcmp(ver, "13")) logf_(s, "VERSAO-ERRADA");
    char r[1024];
    const char *p = s->path;
    if (!strcmp(p, "/404")) { snprintf(r, sizeof r, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n"); out_put(s, r, (int)strlen(r)); return; }
    int k = snprintf(r, sizeof r, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: WebSocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Accept: %s\r\n",
                     !strcmp(p, "/aceite-ruim") ? "AAAAAAAAAAAAAAAAAAAAAAAAAAA=" : acc);
    if (!strcmp(p, "/ext")) k += snprintf(r + k, sizeof r - k, "Sec-WebSocket-Extensions: permessage-deflate\r\n");
    if (!strcmp(p, "/proto")) k += snprintf(r + k, sizeof r - k, "Sec-WebSocket-Protocol: chat\r\n");
    if (!strcmp(p, "/proto-errado")) k += snprintf(r + k, sizeof r - k, "Sec-WebSocket-Protocol: outro\r\n");
    if (!strcmp(p, "/cookie")) k += snprintf(r + k, sizeof r - k, "Set-Cookie: ws=1; Path=/\r\n");
    k += snprintf(r + k, sizeof r - k, "\r\n");
    out_put(s, r, k);
    s->shaken = true;
    if (!strcmp(p, "/cookie")) {
        char ck[512] = "", m[600];
        hdr(s->req, "Cookie", ck, sizeof ck);
        snprintf(m, sizeof m, "cookie:%s", ck);
        out_frame(s, 0x81, (const u8 *)m, (int)strlen(m), false);
    } else if (!strcmp(p, "/boas-vindas") || !strcmp(p, "/picado")) {
        out_frame(s, 0x01, (const u8 *)"o", 1, false);             /* texto em 3 pedaços, ping no meio */
        out_frame(s, 0x00, (const u8 *)"l", 1, false);
        out_frame(s, 0x89, (const u8 *)"p1", 2, false);
        out_frame(s, 0x80, (const u8 *)"\xc3\xa1", 2, false);
        static const u8 bin[] = { 1, 2, 3 };
        out_frame(s, 0x82, bin, 3, false);
    } else if (!strcmp(p, "/fecha")) {
        out_frame(s, 0x88, (const u8 *)"\x03\xe9tchau", 7, false);   /* 1001 "tchau" */
    } else if (!strcmp(p, "/mascarado")) {
        out_frame(s, 0x81, (const u8 *)"x", 1, true);
    } else if (!strcmp(p, "/utf8-ruim")) {
        out_frame(s, 0x81, (const u8 *)"\xff\xfe", 2, false);
    } else if (!strcmp(p, "/cai")) {
        s->close_after = true;
    }
}

static void srv_frames(fsrv_t *s) {
    for (;;) {
        u8 *b = s->cin;
        int n = s->cinlen;
        if (n < 2) return;
        int op = b[0] & 15, masked = b[1] & 0x80, p = 2;
        u64 len = b[1] & 127;
        if (len == 126) { if (n < 4) return; len = (u64)b[2] << 8 | b[3]; p = 4; }
        else if (len == 127) { if (n < 10) return; len = 0; for (int i = 0; i < 8; i++) len = len << 8 | b[2 + i]; p = 10; }
        if (masked) p += 4;
        if ((u64)n < p + len) return;
        u8 *d = b + p;
        if (masked) for (u64 i = 0; i < len; i++) d[i] ^= b[p - 4 + (i & 3)];
        else logf_(s, "SEM-MASCARA");
        char t[160];
        if (op == 1) {
            if (len < 100) { snprintf(t, sizeof t, "T:%.*s", (int)len, d); logf_(s, t); }
            else { snprintf(t, sizeof t, "T#%u", (unsigned)len); logf_(s, t); }
            out_frame(s, 0x81, d, (int)len, false);
        } else if (op == 2) {
            snprintf(t, sizeof t, "B:%u", (unsigned)len); logf_(s, t);
            out_frame(s, 0x82, d, (int)len, false);
        } else if (op == 9) { logf_(s, "PING"); out_frame(s, 0x8A, d, (int)len, false); }
        else if (op == 10) { snprintf(t, sizeof t, "PONG:%.*s", (int)len, d); logf_(s, t); }
        else if (op == 8) {
            int code = len >= 2 ? d[0] << 8 | d[1] : 0;
            snprintf(t, sizeof t, "C:%d:%.*s", code, len > 2 ? (int)len - 2 : 0, d + 2); logf_(s, t);
            if (!s->close_after) out_frame(s, 0x88, d, len >= 2 ? 2 : 0, false);
            s->close_after = true;
        }
        memmove(b, b + p + len, (usize)(n - p - (int)len));
        s->cinlen = n - p - (int)len;
    }
}

int nstream_open(const char *host, u16 port, bool tls) {
    static int next;
    for (int j = 0; j < FS_MAX; j++) {   /* rodízio: o log de um fluxo fechado fica até a volta */
        int i = (next + j) % FS_MAX;
        if (fs[i].used) continue;
        next = i + 1;
        memset(&fs[i], 0, sizeof fs[i]);
        fs[i].used = true;
        fs[i].seq = ++fs_seq;
        snprintf(fs[i].host, sizeof fs[i].host, "%s", host);
        fs[i].port = port;
        fs[i].tls = tls;
        fs[i].refused = !strcmp(host, "recusa");
        return i;
    }
    return -1;
}
int nstream_state(int id) {
    fsrv_t *s = &fs[id];
    if (!s->used || s->refused || s->dead) return -1;
    if (s->polls++ < 1) return 0;   /* um tick conectando */
    if (s->close_after && s->outoff >= s->outlen) return -1;
    return 1;
}
int nstream_send(int id, const void *d, int n) {
    fsrv_t *s = &fs[id];
    if (!s->used || s->dead || s->refused) return -1;
    if (s->cinlen + n > s->cincap) { s->cincap = (s->cinlen + n) * 2 + 256; s->cin = krealloc(s->cin, (usize)s->cincap); }
    memcpy(s->cin + s->cinlen, d, (usize)n);
    s->cinlen += n;
    if (!s->shaken && !s->outlen) {
        for (int i = 3; i < s->cinlen; i++)
            if (s->cin[i] == '\n' && s->cin[i - 1] == '\r' && s->cin[i - 2] == '\n' && s->cin[i - 3] == '\r') {
                srv_handshake(s, i + 1);
                memmove(s->cin, s->cin + i + 1, (usize)(s->cinlen - i - 1));
                s->cinlen -= i + 1;
                break;
            }
    }
    if (s->shaken) srv_frames(s);
    return n;
}
int nstream_recv(int id, void *buf, int max) {
    fsrv_t *s = &fs[id];
    if (!s->used || s->refused) return -1;
    if (s->outoff >= s->outlen) return s->close_after || !strcmp(s->path, "/404") ? -1 : 0;
    int lim = !strcmp(s->path, "/picado") ? 3 : 777;
    int k = s->outlen - s->outoff;
    if (k > max) k = max;
    if (k > lim) k = lim;
    memcpy(buf, s->out + s->outoff, (usize)k);
    s->outoff += k;
    return k;
}
void nstream_close(int id) { if (fs[id].used) { fs[id].used = false; fs_closed++; } }
const char *nstream_error(int id) { return fs[id].refused ? "conexão recusada por recusa" : "conexão encerrada"; }
static fsrv_t *srv_path(const char *path) {   /* o fluxo mais recente com esse caminho */
    fsrv_t *best = NULL;
    for (int i = 0; i < FS_MAX; i++) if (!strcmp(fs[i].path, path) && (!best || fs[i].seq > best->seq)) best = &fs[i];
    return best;
}

/* ------------------------------------------------------------ página */
typedef struct { doc_t *d; js_page_t *js; } wg_t;
static void tick(wg_t *g, int n) { for (int i = 0; i < n; i++) js_page_tick(g->js); }
static wg_t wg_open(const char *url) {
    static const char *html = "<html><body><script>var r=[]; function ev(w){ w.onopen=function(){r.push('open')};"
                              " w.onmessage=function(e){ r.push('msg:'+(typeof e.data==='string'? (e.data.length>40? '#'+e.data.length : e.data) : (e.data instanceof Blob? 'blob'+e.data.size : 'ab'+e.data.byteLength))+':'+e.origin) };"
                              " w.onerror=function(){r.push('error')}; w.onclose=function(e){ r.push('close:'+e.wasClean+':'+e.code+':'+e.reason) }; return w }</script></body></html>";
    wg_t g;
    g.d = doc_parse(html, strlen(html), url);
    g.js = js_page_new2(g.d, url, 300, 200, NULL, NULL);
    tick(&g, 3);
    return g;
}
static void wg_close(wg_t *g) { js_page_free(g->js); doc_free(g->d); }
static const char *run(wg_t *g, const char *code) {
    static sbuf_t o;
    if (o.p) sb_free(&o);
    memset(&o, 0, sizeof o);
    int t = js_page_eval_value(g->js, code, (int)strlen(code), &o);
    if (t == JS_WK_EXCEPTION) { static char b[700]; snprintf(b, sizeof b, "EXC:%s", o.p ? o.p : ""); return b; }
    return o.p ? o.p : "";
}
#define EQ(code, want) do { const char *r_ = run(&g, code); CHECK(!strcmp(r_, want), "%s -> [%s], esperado [%s]", code, r_, want); } while (0)

WEB_HOST_CASE(websocket_eco) {
    wg_t g = wg_open("http://teste/w.html");
    EQ("var w=ev(new WebSocket('ws://srv:8080/eco?x=1')); [w.readyState,w.url,w.protocol,w.extensions,w.binaryType,w.bufferedAmount,WebSocket.OPEN,w.CLOSED,String(w)].join('|')",
       "0|ws://srv:8080/eco?x=1|||blob|0|1|3|[object WebSocket]");
    EQ("try{w.send('cedo')}catch(e){e.name}", "InvalidStateError");
    tick(&g, 3);
    EQ("r.join()+' '+w.readyState", "open 1");
    fsrv_t *s = srv_path("/eco?x=1");
    CHECK(s && s->port == 8080 && !s->tls, "fluxo para srv:8080 sem TLS");
    char v[256] = "";
    CHECK(s && hdr(s->req, "Host", v, sizeof v) && !strcmp(v, "srv:8080"), "Host [%s]", v);
    CHECK(s && hdr(s->req, "Origin", v, sizeof v) && !strcmp(v, "http://teste"), "Origin [%s]", v);
    CHECK(s && hdr(s->req, "Upgrade", v, sizeof v) && !strcmp(v, "websocket"), "Upgrade [%s]", v);
    CHECK(s && !hdr(s->req, "Sec-WebSocket-Protocol", v, sizeof v), "sem subprotocolo pedido");
    run(&g, "r=[]; w.send('oi'); w.binaryType='arraybuffer'; w.send(new Uint8Array([1,2,3]).buffer); w.send(new Uint16Array([1,2]));"
            "w.send(new Blob(['abcd'])); w.send('olá ✓'); var big='x'.repeat(70000); w.send(big);");
    EQ("w.bufferedAmount", "0");
    tick(&g, 3);
    EQ("r.join()", "msg:oi:ws://srv:8080,msg:ab3:ws://srv:8080,msg:ab4:ws://srv:8080,msg:ab4:ws://srv:8080,msg:olá ✓:ws://srv:8080,msg:#70000:ws://srv:8080");
    CHECK(s && strstr(s->log, "T:oi|B:3|B:4|B:4|T:olá ✓|T#70000") && !strstr(s->log, "SEM-MASCARA"), "o servidor recebeu tudo mascarado [%s]", s ? s->log : "");
    EQ("try{w.close(1001)}catch(e){e.name}", "InvalidAccessError");
    EQ("try{w.close(1000,'x'.repeat(124))}catch(e){e.name}", "SyntaxError");
    run(&g, "r=[]; w.close(1000,'fim'); r.push('estado'+w.readyState); w.send('depois')");
    EQ("w.bufferedAmount", "6");
    tick(&g, 3);
    EQ("r.join()+' '+w.readyState", "estado2,close:true:1000: 3");   /* o motivo é o do servidor, que só devolve o código */
    CHECK(s && strstr(s->log, "C:1000:fim") && !strstr(s->log, "depois"), "close 1000 fim chegou e o send depois não [%s]", s ? s->log : "");
    wg_close(&g);
}

WEB_HOST_CASE(websocket_construtor) {
    wg_t g = wg_open("http://teste/w.html");
    EQ("new WebSocket('http://srv/a').url+' '+new WebSocket('/rel').url+' '+new WebSocket('https://srv/b').url", "ws://srv/a ws://teste/rel wss://srv/b");
    EQ("try{new WebSocket('ftp://x/')}catch(e){e.name}", "SyntaxError");
    EQ("try{new WebSocket('ws://x/#frag')}catch(e){e.name}", "SyntaxError");
    EQ("try{new WebSocket('ws://x/',['a','A'])}catch(e){e.name}", "SyntaxError");
    EQ("try{new WebSocket('ws://x/','com espaço')}catch(e){e.name}", "SyntaxError");
    EQ("try{WebSocket('ws://x/')}catch(e){e instanceof TypeError}", "true");
    EQ("var p=ev(new WebSocket('ws://srv/proto',['chat','super'])); p.protocol", "");
    tick(&g, 3);
    EQ("p.protocol+' '+r.join()", "chat open");
    fsrv_t *s = srv_path("/proto");
    char v[128] = "";
    CHECK(s && hdr(s->req, "Sec-WebSocket-Protocol", v, sizeof v) && !strcmp(v, "chat, super"), "subprotocolos pedidos [%s]", v);
    wg_close(&g);
    g = wg_open("https://seguro/w.html");
    EQ("try{new WebSocket('ws://srv/eco')}catch(e){e.name}", "SecurityError");
    EQ("var t=new WebSocket('wss://srv/eco'); t.url", "wss://srv/eco");
    tick(&g, 3);
    s = srv_path("/eco");
    CHECK(s && s->tls && s->port == 443, "wss usa TLS na 443");
    wg_close(&g);
}

WEB_HOST_CASE(websocket_falhas) {
    static const char *paths[] = { "/404", "/aceite-ruim", "/ext", "/proto-errado", "/mascarado", "/utf8-ruim", "/cai" };
    static const char *want[] = { "error,close:false:1006:", "error,close:false:1006:", "error,close:false:1006:", "error,close:false:1006:",
                                  "open,error,close:false:1006:", "open,error,close:false:1006:", "open,error,close:false:1006:" };
    for (unsigned i = 0; i < ARRAY_LEN(paths); i++) {
        wg_t g = wg_open("http://teste/w.html");
        char code[200];
        snprintf(code, sizeof code, "var w=ev(new WebSocket('ws://srv%s','chat')); 1", paths[i]);
        run(&g, code);
        tick(&g, 4);
        EQ("r.join()", want[i]);
        EQ("w.readyState", "3");
        wg_close(&g);
    }
    fsrv_t *s = srv_path("/utf8-ruim");
    CHECK(s && strstr(s->log, "C:1007"), "UTF-8 inválido manda close 1007 [%s]", s ? s->log : "");
    s = srv_path("/mascarado");
    CHECK(s && strstr(s->log, "C:1002"), "quadro mascarado do servidor manda close 1002 [%s]", s ? s->log : "");
    wg_t g = wg_open("http://teste/w.html");
    run(&g, "var w=ev(new WebSocket('ws://recusa/x'))");
    tick(&g, 3);
    EQ("r.join()", "error,close:false:1006:");
    run(&g, "r=[]; var c=ev(new WebSocket('ws://srv/eco')); c.close(); r.push('s'+c.readyState)");
    tick(&g, 3);
    EQ("r.join()", "s2,error,close:false:1006:");
    wg_close(&g);
}

WEB_HOST_CASE(websocket_servidor) {
    wg_t g = wg_open("http://teste/w.html");
    run(&g, "var a=ev(new WebSocket('ws://srv/boas-vindas'));");
    tick(&g, 4);
    EQ("r.join()", "open,msg:olá:ws://srv,msg:blob3:ws://srv");
    fsrv_t *s = srv_path("/boas-vindas");
    CHECK(s && strstr(s->log, "PONG:p1"), "respondeu o ping do servidor [%s]", s ? s->log : "");
    run(&g, "r=[]; var b=ev(new WebSocket('ws://srv/picado')); b.binaryType='arraybuffer'");
    tick(&g, 40);
    EQ("r.join()", "open,msg:olá:ws://srv,msg:ab3:ws://srv");
    run(&g, "r=[]; var f=ev(new WebSocket('ws://srv/fecha'));");
    tick(&g, 4);
    EQ("r.join()+' '+f.readyState", "open,close:true:1001:tchau 3");
    s = srv_path("/fecha");
    CHECK(s && strstr(s->log, "C:1001:"), "devolveu o close 1001 [%s]", s ? s->log : "");
    run(&g, "r=[]; var z=ev(new WebSocket('ws://srv/eco'));");
    tick(&g, 3);
    s = srv_path("/eco");
    bool was = s && s->used;
    wg_close(&g);
    CHECK(was && !s->used, "a página fechada fecha o fluxo aberto");
}

WEB_HOST_CASE(websocket_cookies) {
    cookie_clear_all();
    wg_t g = wg_open("http://teste/w.html");
    run(&g, "document.cookie='x=1; path=/'; var w=ev(new WebSocket('ws://teste/cookie'));");
    tick(&g, 4);
    EQ("r.join()", "open,msg:cookie:x=1:ws://teste");
    EQ("document.cookie", "x=1; ws=1");
    wg_close(&g);
    cookie_clear_all();
}
