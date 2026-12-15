/* mOS — WebSocket do motor web: carrega a implementação em JS (web_net.js, embutida em web_net_js.h) na primeira vez
 * que a página usa WebSocket e dá a ela os nativos: o fluxo TCP/TLS (nstream.h), o quadro mascarado da RFC 6455, a
 * chave e o aceite do handshake (SHA-1 + base64), o pote de cookies do sistema e os bytes de um Blob. Cada fluxo
 * aberto fica registrado com a página dona: o tick dela chama pump() do pacote, e a página que fecha fecha os seus. */
#include "js_int.h"
#include "web.h"
#include "crypto.h"
#include "cookies.h"
#include "nstream.h"
#include "web_net_js.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

static const char *names[] = { "WebSocket" };

/* fluxos abertos e a página dona */
#define WN_MAX 64
static struct { int id; js_page_t *page; } socks[WN_MAX];
static int nsocks;

static void reg_add(int id, js_page_t *p) { if (nsocks < WN_MAX) { socks[nsocks].id = id; socks[nsocks].page = p; nsocks++; } }
static void reg_del(int id) {
    for (int i = 0; i < nsocks; i++) if (socks[i].id == id) { socks[i] = socks[--nsocks]; return; }
}
static bool reg_has(int id) { for (int i = 0; i < nsocks; i++) if (socks[i].id == id) return true; return false; }

bool web_net_pending(js_page_t *p) { for (int i = 0; i < nsocks; i++) if (socks[i].page == p) return true; return false; }
void web_net_drop(js_page_t *p) {
    for (int i = nsocks - 1; i >= 0; i--) if (socks[i].page == p) { nstream_close(socks[i].id); socks[i] = socks[--nsocks]; }
}

static const char b64t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int b64(const u8 *d, int n, char *out) {
    int k = 0;
    for (int i = 0; i < n; i += 3) {
        u32 v = (u32)d[i] << 16 | (i + 1 < n ? (u32)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        out[k++] = b64t[v >> 18 & 63];
        out[k++] = b64t[v >> 12 & 63];
        out[k++] = i + 1 < n ? b64t[v >> 6 & 63] : '=';
        out[k++] = i + 2 < n ? b64t[v & 63] : '=';
    }
    out[k] = 0;
    return k;
}

/* BufferSource: bytes sem cópia (ArrayBuffer, typed array ou DataView) */
static bool buf_src(jsv v, const u8 **d, u32 *n) {
    *d = NULL;
    *n = 0;
    if (jv_iscls(v, CL_ARRAYBUFFER)) { if (!jv_o(v)->u.buf.detached) { *d = jv_o(v)->u.buf.data; *n = jv_o(v)->u.buf.len; } return true; }
    if (jv_iscls(v, CL_TYPED) || jv_iscls(v, CL_DATAVIEW)) {
        jsobj *o = jv_o(v);
        if (o->u.ta.buffer && !o->u.ta.buffer->u.buf.detached) {
            *d = o->u.ta.buffer->u.buf.data + o->u.ta.off;
            *n = o->cls == CL_DATAVIEW ? o->u.ta.len : js_typed_length(o) * (u32)js_typed_elsize(o->u.ta.kind);
        }
        return true;
    }
    return false;
}

static jsv u8_of(const u8 *d, u32 n) {
    jsobj *b = js_abuf_new(n);
    if (!b) return JS_EXC;
    if (n) memcpy(b->u.buf.data, d, n);
    jsobj *t = js_typed_new(TA_UINT8, b, 0, n);
    return t ? jv_obj(t) : JS_EXC;
}

static const char *str_arg(int argc, jsv *argv, int i) {
    if (i >= argc) return "";
    jsstr *s = js_tostr(argv[i]);
    return s ? s->d : NULL;
}

/* magic: 0 open 1 state 2 send 3 recv 4 close 5 error 6 frame 7 key 8 accept 9 cookie 10 setcookie 11 blob 12 origin */
NATIVE(wn_native) {
    UNUSED_ARGS;
    switch (self->u.nat.magic) {
    case 0: {
        const char *host = str_arg(argc, argv, 0);
        if (!host) return JS_EXC;
        double port = js_tonum(ARG(1));
        int id = nstream_open(host, (u16)(port > 0 && port < 65536 ? port : 80), js_truthy(ARG(2)));
        if (id >= 0) reg_add(id, js_cur_page());
        return jv_int(id);
    }
    case 1: {
        int id = (int)js_tonum(ARG(0));
        return jv_int(reg_has(id) ? nstream_state(id) : -1);
    }
    case 2: {
        int id = (int)js_tonum(ARG(0));
        const u8 *d;
        u32 n;
        if (!reg_has(id) || !buf_src(ARG(1), &d, &n)) return jv_int(-1);
        if (!n) return jv_int(0);
        return jv_int(nstream_send(id, d, (int)n));
    }
    case 3: {
        int id = (int)js_tonum(ARG(0));
        if (!reg_has(id)) return JS_NULL;
        static u8 buf[65536];
        int k = nstream_recv(id, buf, sizeof buf);
        if (k < 0) return JS_NULL;
        return u8_of(buf, (u32)k);
    }
    case 4: {
        int id = (int)js_tonum(ARG(0));
        if (reg_has(id)) { nstream_close(id); reg_del(id); }
        return JS_UNDEF;
    }
    case 5: {
        int id = (int)js_tonum(ARG(0));
        return jv_str(js_strz(reg_has(id) ? nstream_error(id) : "conexão encerrada"));
    }
    case 6: {   /* frame(opcode, bytes): FIN, máscara aleatória (RFC 6455 5.3) */
        int op = (int)js_tonum(ARG(0)) & 15;
        const u8 *d;
        u32 n;
        if (!buf_src(ARG(1), &d, &n)) return js_throw_err(E_TYPE, "frame: bytes inválidos");
        u32 hl = 2 + (n < 126 ? 0 : n < 65536 ? 2 : 8) + 4;
        jsobj *b = js_abuf_new(hl + n);
        if (!b) return JS_EXC;
        u8 *o = b->u.buf.data;
        o[0] = (u8)(0x80 | op);
        u32 p = 2;
        if (n < 126) o[1] = (u8)(0x80 | n);
        else if (n < 65536) { o[1] = 0x80 | 126; o[2] = (u8)(n >> 8); o[3] = (u8)n; p = 4; }
        else { o[1] = 0x80 | 127; for (int i = 0; i < 8; i++) o[2 + i] = i < 4 ? 0 : (u8)(n >> (8 * (7 - i))); p = 10; }
        u8 mk[4];
        crypto_random(mk, 4);
        memcpy(o + p, mk, 4);
        p += 4;
        for (u32 i = 0; i < n; i++) o[p + i] = d[i] ^ mk[i & 3];
        jsobj *t = js_typed_new(TA_UINT8, b, 0, hl + n);
        return t ? jv_obj(t) : JS_EXC;
    }
    case 7: {
        u8 k[16];
        char out[32];
        crypto_random(k, sizeof k);
        b64(k, 16, out);
        return jv_str(js_strz(out));
    }
    case 8: {
        const char *key = str_arg(argc, argv, 0);
        if (!key) return JS_EXC;
        char cat[160];
        snprintf(cat, sizeof cat, "%.100s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
        u8 h[20];
        sha1(cat, strlen(cat), h);
        char out[32];
        b64(h, 20, out);
        return jv_str(js_strz(out));
    }
    case 9: {
        const char *url = str_arg(argc, argv, 0);
        if (!url) return JS_EXC;
        char *cb = kmalloc(8192);
        if (!cb) return jv_str(js_strz(""));
        cookie_header(url, true, cookie_now(), cb, 8192);
        jsv r = jv_str(js_strz(cb));
        kfree(cb);
        return r;
    }
    case 10: {
        const char *url = str_arg(argc, argv, 0);
        if (!url) return JS_EXC;
        jsstr *v = js_tostr(ARG(1));
        if (!v) return JS_EXC;
        cookie_store(url, v->d, true, cookie_now());
        return JS_UNDEF;
    }
    case 11: {
        const u8 *d;
        u32 n;
        if (!js_blob_bytes(ARG(0), &d, &n, NULL)) return js_throw_err(E_TYPE, "não é um Blob");
        return u8_of(d, n);
    }
    case 12:
        return jv_str(js_strz(js_page_origin(js_cur_page())));
    }
    return JS_UNDEF;
}

static jsv natives(void) {
    static const char *nn[] = { "open", "state", "send", "recv", "close", "error", "frame", "key", "accept", "cookie", "setcookie", "blob", "origin" };
    jsobj *o = js_newobj(J.realm->p_object);
    for (u32 i = 0; i < ARRAY_LEN(nn); i++) js_defnative(o, nn[i], wn_native, 2, (int)i);
    return jv_obj(o);
}

/* objeto {tags, pump} do reino atual; avalia a fonte na primeira vez */
static jsv bundle(bool create) {
    jsobj *g = J.realm->global;
    jsstr *k = js_intern("\x01" "net", -1);
    jsprop *p = js_ownprop(g, k);
    if (p && jv_isobj(p->v)) return p->v;
    if (!create) return JS_UNDEF;
    jsstr *err = NULL;
    jsscript *sc = js_parse(web_net_src, (int)sizeof web_net_src - 1, "websocket", 1, &err);
    if (!sc) return js_throw_err(E_SYNTAX, "websocket: %s", err ? err->d : "erro de sintaxe");
    jsv fn = js_run_script(sc);
    if (fn == JS_EXC) return JS_EXC;
    jsv a[2] = { jv_obj(g), natives() };
    jsv b = js_call(fn, JS_UNDEF, 2, a);
    if (b == JS_EXC) return JS_EXC;
    js_defprop(g, k, b, PF_NOENUM);
    jsv tags = js_getn(b, "tags");
    for (u32 i = 0; i < ARRAY_LEN(names); i++) {
        jsstr *n = js_intern(names[i], -1);
        js_delprop(g, n);
        js_defprop(g, n, js_getk(tags, n), PF_NOENUM);
    }
    return b;
}

NATIVE(lazy_get) {
    UNUSED_ARGS;
    jsv b = bundle(true);
    if (b == JS_EXC) return JS_EXC;
    return js_getn(jv_obj(J.realm->global), names[self->u.nat.magic]);
}

NATIVE(lazy_set) {
    UNUSED_ARGS;
    jsobj *g = J.realm->global;
    jsstr *n = js_intern(names[self->u.nat.magic], -1);
    js_delprop(g, n);
    js_defprop(g, n, ARG(0), PF_NOENUM);
    return JS_UNDEF;
}

/* tick da página (js_page_tick, com o reino dela ativo): avança as conexões dela */
void web_net_pump(js_page_t *p) {
    if (!web_net_pending(p)) return;
    jsv b = bundle(false);
    if (!jv_isobj(b)) return;
    jsv r = js_call(js_getn(b, "pump"), JS_UNDEF, 0, NULL);
    if (r == JS_EXC) js_report_exception();
}

void js_net_init(jsrealm *r) {
    jsobj *g = r->global;
    for (u32 i = 0; i < ARRAY_LEN(names); i++)
        js_defaccessor(g, js_intern(names[i], -1), jv_obj(js_newnative(lazy_get, names[i], 0, (int)i)),
                       jv_obj(js_newnative(lazy_set, names[i], 1, (int)i)), PF_NOENUM);
}
