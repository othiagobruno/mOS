/*
 * mOS libSystem — Matter.framework (onda 8): as classes com comportamento próprio. A base (tabelas, propriedades
 * genéricas, clusters) está em matter_onda8.c; aqui ficam:
 *  - MTRSetupPayload e os leitores (QR "MT:" em base38 com o TLV opcional, código manual de 11/21 dígitos com o dígito
 *    de Verhoeff), MTROptionalQRCodeInfo — o formato é o da especificação Matter (Core, 5.1);
 *  - MTRThreadOperationalDataset (TLV do dataset ativo do Thread), MTROTAHeaderParser (cabeçalho de imagem OTA),
 *    MTRCertificateInfo e MTROperationalCSRInfo (TLV do Matter), MTRCertificates (comparação, chave pública de CSR e
 *    de certificado X.509);
 *  - os caminhos (MTRClusterPath, MTRAttributePath...), os parâmetros de leitura/assinatura, MTRAccessGrant,
 *    MTRDeviceType/MTRDeviceTypeRevision (a tabela de tipos de dispositivo é a do framework), os endpoints/clusters/
 *    atributos de servidor, MTRAsyncCallbackWorkQueue;
 *  - a fábrica, o controlador e os dispositivos, no estado de um Mac sem controlador Matter configurado: a fábrica
 *    liga (guarda os parâmetros), mas criar um controlador falha (o mOS não tem a pilha Matter); um controlador não
 *    roda, e um dispositivo dele responde às operações com MTRErrorCodeInvalidState.
 * Código original do mOS (MIT).
 */
#include "matter_onda8.h"

void arc4random_buf(void *b, size_t n);
u64 dispatch_time(u64 when, long delta);
void dispatch_after_f(u64 when, void *q, void *ctx, void (*fn)(void *));
id SecKeyCopyExternalRepresentation(id key, id *err);

#define A(cls, sel, f) cx_add_method(cx_class_named(cls), sel, (void *)(f))
#define AC(cls, sel, f) cx_add_cmethod(cx_class_named(cls), sel, (void *)(f))

static BOOL eh(id o, const char *cls) { return o && MSG(BOOL, o, "isKindOfClass:", mt8_cls(cls)); }
static const u8 *bytes_de(id d, u64 *n) {
    *n = d ? MSG0(u64, d, "length") : 0;
    return d ? MSG0(const u8 *, d, "bytes") : 0;
}
static BOOL igual(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static u64 hash_de(id o) { return o ? MSG0(u64, o, "hash") : 0; }
static id arr_vazio(void) { return MSG0(id, mt8_cls("NSArray"), "array"); }
static id marr(void) { return MSG0(id, mt8_cls("NSMutableArray"), "array"); }
static void add(id arr, id o) { if (o) MSG(void, arr, "addObject:", o); }
static u64 cnt(id arr) { return arr ? MSG0(u64, arr, "count") : 0; }
static id em(id arr, u64 i) { return MSG(id, arr, "objectAtIndex:", (unsigned long)i); }
static id fmt(const char *f, ...) __attribute__((format(printf, 1, 2)));
static id fmt(const char *f, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, f);
    extern int vsnprintf(char *, size_t, const char *, va_list);
    vsnprintf(b, sizeof b, f, ap);
    va_end(ap);
    return cx_str(b);
}
static const char *cs(id s) { const char *c = s ? cx_cstr(s) : 0; return c ? c : "(null)"; }
static id nova(id s) { return mt8_super_init(s); }

/* ================================================================ TLV do Matter (leitura e escrita mínimas) */
typedef struct { const u8 *p; u64 n, i; } tlv_r_t;
typedef struct { int tipo; int ctx; u64 tag; u64 u; i64 s; const u8 *dado; u64 len; } tlv_el_t;
/* tipos: 0 int, 1 uint, 2 bool, 3 float/double, 4 utf8, 5 octetos, 6 null, 7 struct, 8 array, 9 lista, 10 fim */
static u64 le(const u8 *p, int n) { u64 v = 0; for (int i = n - 1; i >= 0; i--) v = v << 8 | p[i]; return v; }
static int tlv_le(tlv_r_t *r, tlv_el_t *e) {
    if (r->i >= r->n) return 0;
    u8 c = r->p[r->i++];
    int tc = c >> 5, et = c & 0x1f;
    static const int tamtag[8] = {0, 1, 2, 4, 2, 4, 6, 8};
    e->ctx = tc == 1;
    if (r->i + (u64)tamtag[tc] > r->n) return 0;
    e->tag = le(r->p + r->i, tamtag[tc]);
    r->i += (u64)tamtag[tc];
    e->dado = 0; e->len = 0; e->u = 0; e->s = 0;
    if (et <= 0x07) {
        int w = 1 << (et & 3);
        if (r->i + (u64)w > r->n) return 0;
        e->u = le(r->p + r->i, w);
        if (et <= 0x03) { e->tipo = 0; u64 sh = 64 - 8 * (u64)w; e->s = (i64)(e->u << sh) >> sh; } else e->tipo = 1;
        r->i += (u64)w;
    } else if (et == 0x08 || et == 0x09) { e->tipo = 2; e->u = et == 0x09; }
    else if (et == 0x0a || et == 0x0b) { e->tipo = 3; int w = et == 0x0a ? 4 : 8; if (r->i + (u64)w > r->n) return 0; e->dado = r->p + r->i; e->len = (u64)w; r->i += (u64)w; }
    else if (et >= 0x0c && et <= 0x13) {
        int w = 1 << ((et - 0x0c) & 3);
        if (r->i + (u64)w > r->n) return 0;
        e->len = le(r->p + r->i, w);
        r->i += (u64)w;
        if (e->len > r->n - r->i) return 0;
        e->dado = r->p + r->i;
        r->i += e->len;
        e->tipo = et < 0x10 ? 4 : 5;
    } else if (et == 0x14) e->tipo = 6;
    else if (et >= 0x15 && et <= 0x17) e->tipo = 7 + (et - 0x15);
    else if (et == 0x18) e->tipo = 10;
    else return 0;
    return 1;
}
/* pula o conteúdo de um contêiner já aberto */
static int tlv_pula(tlv_r_t *r) {
    tlv_el_t e;
    int prof = 1;
    while (prof > 0) {
        if (!tlv_le(r, &e)) return 0;
        if (e.tipo >= 7 && e.tipo <= 9) prof++;
        else if (e.tipo == 10) prof--;
    }
    return 1;
}
typedef struct { u8 *p; u64 n, cap; } tlv_w_t;
static void w_byte(tlv_w_t *w, u8 b) {
    if (w->n == w->cap) { u64 c = w->cap ? w->cap * 2 : 64; u8 *q = calloc(1, c); if (!q) return; if (w->p) { memcpy(q, w->p, w->n); free(w->p); } w->p = q; w->cap = c; }
    w->p[w->n++] = b;
}
static void w_bytes(tlv_w_t *w, const void *p, u64 n) { for (u64 i = 0; i < n; i++) w_byte(w, ((const u8 *)p)[i]); }
static void w_ctl(tlv_w_t *w, int et, int ctx, u8 tag) { w_byte(w, (u8)((ctx ? 0x20 : 0) | et)); if (ctx) w_byte(w, tag); }
static void w_int(tlv_w_t *w, u8 tag, i64 v) {
    int t = v >= -128 && v <= 127 ? 0 : v >= -32768 && v <= 32767 ? 1 : v >= -2147483648LL && v <= 2147483647LL ? 2 : 3;
    w_ctl(w, t, 1, tag);
    for (int i = 0; i < (1 << t); i++) w_byte(w, (u8)((u64)v >> (8 * i)));
}
static void w_str(tlv_w_t *w, u8 tag, const char *s) {
    u64 n = strlen(s);
    w_ctl(w, n < 256 ? 0x0c : 0x0d, 1, tag);
    w_byte(w, (u8)n);
    if (n >= 256) w_byte(w, (u8)(n >> 8));
    w_bytes(w, s, n);
}

/* ================================================================ MTRSetupPayload */
static const char B38[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.";
static int b38_val(char c) { for (int i = 0; i < 38; i++) if (B38[i] == c) return i; return -1; }
static u64 b38_dec(const char *s, u64 n, u8 *out, u64 cap) {
    u64 o = 0;
    for (u64 i = 0; i < n;) {
        u64 k = n - i >= 5 ? 5 : n - i;
        if (k == 1 || k == 3) return (u64)-1;
        u64 v = 0;
        for (u64 j = k; j-- > 0;) { int d = b38_val(s[i + j]); if (d < 0) return (u64)-1; v = v * 38 + (u64)d; }
        int nb = k == 5 ? 3 : k == 4 ? 2 : 1;
        if (v >> (8 * nb)) return (u64)-1;
        for (int b = 0; b < nb; b++) { if (o >= cap) return (u64)-1; out[o++] = (u8)(v >> (8 * b)); }
        i += k;
    }
    return o;
}
static void b38_enc(const u8 *p, u64 n, char *out) {
    u64 o = 0;
    for (u64 i = 0; i < n; i += 3) {
        u64 k = n - i >= 3 ? 3 : n - i, v = 0;
        for (u64 j = 0; j < k; j++) v |= (u64)p[i + j] << (8 * j);
        int nc = k == 3 ? 5 : k == 2 ? 4 : 2;
        for (int c = 0; c < nc; c++) { out[o++] = B38[v % 38]; v /= 38; }
    }
    out[o] = 0;
}
static u64 bits_le(const u8 *p, int *off, int w) {
    u64 v = 0;
    for (int i = 0; i < w; i++, (*off)++) v |= (u64)((p[*off / 8] >> (*off % 8)) & 1) << i;
    return v;
}
static void bits_poe(u8 *p, int *off, u64 v, int w) {
    for (int i = 0; i < w; i++, (*off)++) if (v >> i & 1) p[*off / 8] |= (u8)(1 << (*off % 8));
}
/* Verhoeff (dígito de verificação do código manual) */
static const u8 VD[10][10] = {{0,1,2,3,4,5,6,7,8,9},{1,2,3,4,0,6,7,8,9,5},{2,3,4,0,1,7,8,9,5,6},{3,4,0,1,2,8,9,5,6,7},
    {4,0,1,2,3,9,5,6,7,8},{5,9,8,7,6,0,4,3,2,1},{6,5,9,8,7,1,0,4,3,2},{7,6,5,9,8,2,1,0,4,3},{8,7,6,5,9,3,2,1,0,4},{9,8,7,6,5,4,3,2,1,0}};
static const u8 VP[8][10] = {{0,1,2,3,4,5,6,7,8,9},{1,5,7,6,2,8,3,0,9,4},{5,8,0,3,7,9,6,1,4,2},{8,9,1,6,0,4,3,5,2,7},
    {9,4,5,3,1,2,6,8,7,0},{4,2,8,6,5,7,3,9,0,1},{2,7,9,3,8,0,6,4,1,5},{7,0,4,6,9,1,3,2,5,8}};
static const u8 VI[10] = {0,4,3,2,1,5,6,7,8,9};
static int verhoeff(const char *d, u64 n) {
    int c = 0;
    for (u64 i = 0; i < n; i++) c = VD[c][VP[(i + 1) % 8][d[n - 1 - i] - '0']];
    return VI[c];
}
static int verhoeff_ok(const char *d, u64 n) {
    int c = 0;
    for (u64 i = 0; i < n; i++) c = VD[c][VP[i % 8][d[n - 1 - i] - '0']];
    return c == 0;
}
static BOOL passcode_ok(u64 p) {
    static const u32 ruins[] = {0, 11111111, 22222222, 33333333, 44444444, 55555555, 66666666, 77777777, 88888888,
                                99999999, 12345678, 87654321};
    if (p == 0 || p > 99999998) return NO;
    for (u32 i = 0; i < sizeof ruins / sizeof ruins[0]; i++) if (p == ruins[i]) return NO;
    return YES;
}
static BOOL sp_valid(id k, SEL c, id n) { (void)k; (void)c; return n && passcode_ok(mt8_u(n)); }
static u64 passcode_aleatorio(void) {
    for (;;) { u32 r; arc4random_buf(&r, sizeof r); u64 p = r % 99999998u + 1; if (passcode_ok(p)) return p; }
}
static id sp_rand(id k, SEL c) { (void)k; (void)c; return mt8_num_u(passcode_aleatorio()); }
static u64 sp_rand_pin(id k, SEL c) { (void)k; (void)c; return passcode_aleatorio(); }

static void sp_padrao(id s) {
    mt8_put(s, "version", mt8_num_u(0)); mt8_put(s, "vendorID", mt8_num_u(0)); mt8_put(s, "productID", mt8_num_u(0));
    mt8_put(s, "commissioningFlow", mt8_num_u(0)); mt8_put(s, "discoveryCapabilities", mt8_num_u(0));
    mt8_put(s, "discriminator", mt8_num_u(0)); mt8_put(s, "hasShortDiscriminator", mt8_num_b(NO));
    mt8_put(s, "setupPasscode", mt8_num_u(0)); mt8_put(s, "concatenated", mt8_num_b(NO));
    mt8_put(s, "vendorElements", arr_vazio()); mt8_put(s, "subPayloads", arr_vazio());
}
static id sp_init(id s, SEL c) { (void)c; s = nova(s); if (s) sp_padrao(s); return s; }
static id sp_init_pd(id s, SEL c, id pin, id disc) {
    (void)c;
    s = sp_init(s, 0);
    if (!s) return nil;
    mt8_put_copy(s, "setupPasscode", pin);
    mt8_put_copy(s, "discriminator", disc);
    mt8_put(s, "discoveryCapabilities", mt8_num_u(7));   /* MTRDiscoveryCapabilitiesAllMask */
    return s;
}
static id qr_info(u64 tag, id texto, int tem_int, i64 v);
/* um payload QR (sem o "MT:") num objeto já iniciado; 0 = inválido */
static int qr_parse(id s, const char *t, u64 n) {
    u8 b[1024];
    u64 nb = b38_dec(t, n, b, sizeof b);
    if (nb == (u64)-1 || nb < 11) return 0;
    int off = 0;
    u64 ver = bits_le(b, &off, 3), vid = bits_le(b, &off, 16), pid = bits_le(b, &off, 16), flow = bits_le(b, &off, 2);
    u64 caps = bits_le(b, &off, 8), disc = bits_le(b, &off, 12), pin = bits_le(b, &off, 27), pad = bits_le(b, &off, 4);
    if (ver != 0 || pad != 0 || flow == 3) return 0;
    mt8_put(s, "version", mt8_num_u(ver)); mt8_put(s, "vendorID", mt8_num_u(vid)); mt8_put(s, "productID", mt8_num_u(pid));
    mt8_put(s, "commissioningFlow", mt8_num_u(flow)); mt8_put(s, "discoveryCapabilities", mt8_num_u(caps));
    mt8_put(s, "discriminator", mt8_num_u(disc)); mt8_put(s, "setupPasscode", mt8_num_u(pin));
    mt8_put(s, "hasShortDiscriminator", mt8_num_b(NO));
    if (nb > 11) {
        tlv_r_t r = {b + 11, nb - 11, 0};
        tlv_el_t e;
        if (!tlv_le(&r, &e) || e.tipo != 7) return 0;
        id vend = marr();
        for (;;) {
            if (!tlv_le(&r, &e)) return 0;
            if (e.tipo == 10) break;
            if (e.tipo >= 7 && e.tipo <= 9) { if (!tlv_pula(&r)) return 0; continue; }
            if (e.tag == 0 && e.tipo == 4) mt8_put(s, "serialNumber", cx_str_n((const char *)e.dado, e.len));
            else if (e.tag == 0 && e.tipo == 1) mt8_put(s, "serialNumber", fmt("%llu", (unsigned long long)e.u));
            else if (e.tag >= 0x80 && e.tipo == 4) add(vend, qr_info(e.tag, cx_str_n((const char *)e.dado, e.len), 0, 0));
            else if (e.tag >= 0x80 && (e.tipo == 0 || e.tipo == 1)) add(vend, qr_info(e.tag, nil, 1, e.tipo == 0 ? e.s : (i64)e.u));
        }
        mt8_put(s, "vendorElements", MSG0(id, vend, "copy"));
    }
    return 1;
}
static int manual_parse(id s, const char *t, u64 n) {
    char d[32];
    u64 k = 0;
    for (u64 i = 0; i < n; i++) {
        if (t[i] == '-' || t[i] == ' ') continue;
        if (t[i] < '0' || t[i] > '9' || k >= sizeof d - 1) return 0;
        d[k++] = t[i];
    }
    d[k] = 0;
    if ((k != 11 && k != 21) || !verhoeff_ok(d, k)) return 0;
    u64 c1 = (u64)(d[0] - '0');
    int vidpid = (c1 >> 2) & 1;
    if ((k == 21) != vidpid || (c1 >> 3)) return 0;
    u64 c2 = 0, c3 = 0, vid = 0, pid = 0;
    for (int i = 1; i < 6; i++) c2 = c2 * 10 + (u64)(d[i] - '0');
    for (int i = 6; i < 10; i++) c3 = c3 * 10 + (u64)(d[i] - '0');
    if (vidpid) { for (int i = 10; i < 15; i++) vid = vid * 10 + (u64)(d[i] - '0'); for (int i = 15; i < 20; i++) pid = pid * 10 + (u64)(d[i] - '0'); }
    u64 disc = ((c1 & 3) << 2) | (c2 >> 14), pin = (c2 & 0x3fff) | (c3 << 14);
    if (c2 >> 16 || c3 >> 13 || !pin) return 0;
    mt8_put(s, "discriminator", mt8_num_u(disc)); mt8_put(s, "hasShortDiscriminator", mt8_num_b(YES));
    mt8_put(s, "setupPasscode", mt8_num_u(pin)); mt8_put(s, "commissioningFlow", mt8_num_u(vidpid ? 2 : 0));
    mt8_put(s, "vendorID", mt8_num_u(vid)); mt8_put(s, "productID", mt8_num_u(pid));
    return 1;
}
static id sp_init_payload(id s, SEL c, id payload) {
    (void)c;
    s = sp_init(s, 0);
    if (!s) return nil;
    const char *t = payload ? cx_cstr(payload) : 0;
    u64 n = t ? strlen(t) : 0;
    while (n && (t[0] == ' ' || t[0] == '\t' || t[0] == '\n')) { t++; n--; }
    while (n && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\n')) n--;
    int ok = 0;
    if (n > 3 && (!strncmp(t, "MT:", 3) || !strncmp(t, "mt:", 3))) {
        t += 3; n -= 3;
        const char *star = 0;
        for (u64 i = 0; i < n; i++) if (t[i] == '*') { star = t + i; break; }
        if (!star) ok = qr_parse(s, t, n);
        else {   /* vários payloads concatenados: o objeto descreve o primeiro, subPayloads tem todos */
            id subs = marr();
            ok = 1;
            for (const char *p = t; ok && p < t + n;) {
                const char *f = p;
                while (f < t + n && *f != '*') f++;
                id sub = sp_init(MSG0(id, (id)object_getClass(s), "alloc"), 0);
                ok = sub && f > p && qr_parse(sub, p, (u64)(f - p));
                if (ok) { add(subs, sub); objc_release(sub); }
                p = f + 1;
            }
            if (ok && cnt(subs) > 1) {
                ok = qr_parse(s, t, (u64)(star - t));
                mt8_put(s, "concatenated", mt8_num_b(YES));
                mt8_put(s, "subPayloads", MSG0(id, subs, "copy"));
            } else ok = 0;
        }
    } else if (n) ok = manual_parse(s, t, n);
    if (!ok) { objc_release(s); return nil; }
    return s;
}
static id sp_from_onboarding(id k, SEL c, id payload, id *err) {
    (void)c;
    id s = sp_init_payload(MSG0(id, k, "alloc"), 0, payload);
    if (!s) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); return nil; }
    return objc_autorelease(s);
}
static id sp_qr(id s, SEL c) {
    (void)c;
    if (mt8_b(mt8_get(s, "hasShortDiscriminator"))) return nil;
    u64 ver = mt8_u(mt8_get(s, "version")), vid = mt8_u(mt8_get(s, "vendorID")), pid = mt8_u(mt8_get(s, "productID"));
    u64 flow = mt8_u(mt8_get(s, "commissioningFlow")), caps = mt8_u(mt8_get(s, "discoveryCapabilities"));
    u64 disc = mt8_u(mt8_get(s, "discriminator")), pin = mt8_u(mt8_get(s, "setupPasscode"));
    if (ver > 7 || vid > 0xffff || pid > 0xffff || flow > 2 || caps > 0xff || disc > 0xfff || !passcode_ok(pin)) return nil;
    u8 b[11] = {0};
    int off = 0;
    bits_poe(b, &off, ver, 3); bits_poe(b, &off, vid, 16); bits_poe(b, &off, pid, 16); bits_poe(b, &off, flow, 2);
    bits_poe(b, &off, caps, 8); bits_poe(b, &off, disc, 12); bits_poe(b, &off, pin, 27);
    tlv_w_t w = {0, 0, 0};
    w_bytes(&w, b, 11);
    id vend = mt8_get(s, "vendorElements");
    id sn = mt8_get(s, "serialNumber");
    if (cnt(vend) || sn) {
        w_ctl(&w, 0x15, 0, 0);
        for (u64 i = 0; i < cnt(vend); i++) {
            id e = em(vend, i);
            u64 tag = mt8_u(mt8_get(e, "tag"));
            if (mt8_u(mt8_get(e, "type")) == 1) w_str(&w, (u8)tag, cs(mt8_get(e, "stringValue")));
            else w_int(&w, (u8)tag, mt8_i(mt8_get(e, "integerValue")));
        }
        if (sn) w_str(&w, 0, cs(sn));
        w_ctl(&w, 0x18, 0, 0);
    }
    char *out = calloc(1, w.n * 2 + 8);
    if (!out) { free(w.p); return nil; }
    memcpy(out, "MT:", 3);
    b38_enc(w.p, w.n, out + 3);
    id r = cx_str(out);
    free(out); free(w.p);
    return r;
}
static id sp_qr_err(id s, SEL c, id *err) {
    id r = sp_qr(s, c);
    if (!r) mt8_set_err(err, mt8_erro(MT_E_ARG, 0));
    return r;
}
static id sp_manual(id s, SEL c) {
    (void)c;
    u64 disc = mt8_u(mt8_get(s, "discriminator")), pin = mt8_u(mt8_get(s, "setupPasscode"));
    u64 flow = mt8_u(mt8_get(s, "commissioningFlow"));
    if (!passcode_ok(pin) || flow > 2) return nil;
    u64 sd = mt8_b(mt8_get(s, "hasShortDiscriminator")) ? disc : disc >> 8;
    if (sd > 0xf) return nil;
    int vidpid = flow != 0;
    char d[24];
    snprintf(d, sizeof d, "%llu%05llu%04llu", (unsigned long long)((u64)vidpid << 2 | sd >> 2),
             (unsigned long long)((sd & 3) << 14 | (pin & 0x3fff)), (unsigned long long)(pin >> 14));
    if (vidpid) {
        u64 n = strlen(d);
        snprintf(d + n, sizeof d - n, "%05llu%05llu", (unsigned long long)mt8_u(mt8_get(s, "vendorID")), (unsigned long long)mt8_u(mt8_get(s, "productID")));
    }
    u64 n = strlen(d);
    d[n] = (char)('0' + verhoeff(d, n));
    d[n + 1] = 0;
    return cx_str(d);
}
static id sp_desc(id s, SEL c) {
    (void)c;
    char b[256];
    u64 caps = mt8_u(mt8_get(s, "discoveryCapabilities")), flow = mt8_u(mt8_get(s, "commissioningFlow"));
    snprintf(b, sizeof b, "<MTRSetupPayload: discriminator=0x%llx", (unsigned long long)mt8_u(mt8_get(s, "discriminator")));
    if (caps) {
        static const char *const nomes[] = {"SoftAP", "BLE", "OnNetwork", "WiFiPAF", "NFC"};
        strcat(b, " discoveryCapabilities=");
        int primeiro = 1;
        for (int i = 0; i < 5; i++) if (caps >> i & 1) { if (!primeiro) strcat(b, "|"); strcat(b, nomes[i]); primeiro = 0; }
    }
    if (flow) { u64 n = strlen(b); snprintf(b + n, sizeof b - n, " commissioningFlow=0x%llx", (unsigned long long)flow); }
    strcat(b, mt8_b(mt8_get(s, "concatenated")) ? ", concatenated: YES>" : ", concatenated: NO>");
    return cx_str(b);
}
static id sp_vend_tag(id s, SEL c, id tag) {
    (void)c;
    id v = mt8_get(s, "vendorElements");
    for (u64 i = 0; i < cnt(v); i++) if (igual(mt8_get(em(v, i), "tag"), tag)) return em(v, i);
    return nil;
}
static void sp_vend_rm(id s, SEL c, id tag) {
    (void)c;
    id v = mt8_get(s, "vendorElements"), r = marr();
    for (u64 i = 0; i < cnt(v); i++) if (!igual(mt8_get(em(v, i), "tag"), tag)) add(r, em(v, i));
    mt8_put(s, "vendorElements", MSG0(id, r, "copy"));
}
static void sp_vend_add(id s, SEL c, id e) {
    if (!e) return;
    sp_vend_rm(s, c, mt8_get(e, "tag"));
    id r = MSG0(id, mt8_get(s, "vendorElements"), "mutableCopy");
    add(r, e);
    mt8_put(s, "vendorElements", MSG0(id, r, "copy"));
    objc_release(r);
}
static id sp_all_vendor(id s, SEL c, id *err) { (void)c; (void)err; return mt8_get(s, "vendorElements"); }
static BOOL sp_igual(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!eh(o, "MTRSetupPayload")) return NO;
    static const char *const ks[] = {"version", "vendorID", "productID", "commissioningFlow", "discoveryCapabilities",
                                     "discriminator", "hasShortDiscriminator", "setupPasscode", "serialNumber", 0};
    for (int i = 0; ks[i]; i++) if (!igual(mt8_get(s, ks[i]), mt8_get(o, ks[i]))) return NO;
    return YES;
}
static u64 sp_hash(id s, SEL c) { (void)c; return hash_de(mt8_get(s, "setupPasscode")) ^ hash_de(mt8_get(s, "discriminator")) << 7; }
/* o parser recebe o texto no init e devolve o payload em populatePayload: */
static id parser_init(id s, SEL c, id texto) { (void)c; s = nova(s); if (s) mt8_put_copy(s, "_texto", texto); return s; }
static id parser_qr(id s, SEL c, id *err) {
    (void)c;
    const char *t = cs(mt8_get(s, "_texto"));
    id r = !strncmp(t, "MT:", 3) ? sp_init_payload(MSG0(id, mt8_cls("MTRSetupPayload"), "alloc"), 0, mt8_get(s, "_texto")) : nil;
    if (r && mt8_b(mt8_get(r, "concatenated"))) { objc_release(r); r = nil; }
    if (!r) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); return nil; }
    return objc_autorelease(r);
}
static id parser_manual(id s, SEL c, id *err) {
    (void)c;
    const char *t = cs(mt8_get(s, "_texto"));
    id r = strncmp(t, "MT:", 3) ? sp_init_payload(MSG0(id, mt8_cls("MTRSetupPayload"), "alloc"), 0, mt8_get(s, "_texto")) : nil;
    if (!r) { mt8_set_err(err, mt8_erro(MT_E_ARG, 0)); return nil; }
    return objc_autorelease(r);
}
static id onboarding_parse(id k, SEL c, id texto, id *err) { (void)k; return sp_from_onboarding(mt8_cls("MTRSetupPayload"), c, texto, err); }

/* MTROptionalQRCodeInfo: type 1 = texto, 2 = int32 */
static id qr_info(u64 tag, id texto, int tem_int, i64 v) {
    id o = mt8_super_init(MSG0(id, mt8_cls("MTROptionalQRCodeInfo"), "alloc"));
    if (!o) return nil;
    mt8_put(o, "tag", mt8_num_u(tag));
    if (tem_int) { mt8_put(o, "type", mt8_num_u(2)); mt8_put(o, "integerValue", mt8_num_i((int)v)); }
    else { mt8_put(o, "type", mt8_num_u(1)); mt8_put_copy(o, "stringValue", texto); }
    return objc_autorelease(o);
}
static id qi_init_s(id s, SEL c, id tag, id v) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put_copy(s, "tag", tag); mt8_put(s, "type", mt8_num_u(1)); mt8_put_copy(s, "stringValue", v);
    return s;
}
static id qi_init_i(id s, SEL c, id tag, int v) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put_copy(s, "tag", tag); mt8_put(s, "type", mt8_num_u(2)); mt8_put(s, "integerValue", mt8_num_i(v));
    return s;
}
static id qi_init(id s, SEL c) { (void)c; s = nova(s); if (s) { mt8_put(s, "type", mt8_num_u(0)); mt8_put(s, "tag", mt8_num_u(0)); } return s; }
static void qi_set_type(id s, SEL c, u64 t) { (void)c; mt8_put(s, "type", mt8_num_u(t)); }
static void qi_set_tag(id s, SEL c, id t) { (void)c; mt8_put_copy(s, "tag", t); }
static void qi_set_int(id s, SEL c, id t) { (void)c; mt8_put_copy(s, "integerValue", t); }
static void qi_set_str(id s, SEL c, id t) { (void)c; mt8_put_copy(s, "stringValue", t); }
static id qi_desc(id s, SEL c) {
    (void)c;
    u64 t = mt8_u(mt8_get(s, "tag"));
    if (mt8_u(mt8_get(s, "type")) == 2) return fmt("0x%02llx=%lld", (unsigned long long)t, (long long)mt8_i(mt8_get(s, "integerValue")));
    return fmt("0x%02llx=%s", (unsigned long long)t, cs(mt8_get(s, "stringValue")));
}
static BOOL qi_igual(id s, SEL c, id o) {
    (void)c;
    return s == o || (eh(o, "MTROptionalQRCodeInfo") && igual(mt8_get(s, "tag"), mt8_get(o, "tag")) && igual(mt8_get(s, "type"), mt8_get(o, "type"))
                      && igual(mt8_get(s, "integerValue"), mt8_get(o, "integerValue")) && igual(mt8_get(s, "stringValue"), mt8_get(o, "stringValue")));
}
static u64 qi_hash(id s, SEL c) { (void)c; return hash_de(mt8_get(s, "tag")); }

/* ================================================================ MTRThreadOperationalDataset */
static int td_valido(id nome, id xpan, id chave, id pskc, id canal, id pan) {
    u64 n;
    if (!nome || !xpan || !chave || !pskc || !canal || !pan) return 0;
    const char *t = cx_cstr(nome);
    if (!t || !*t || strlen(t) > 16) return 0;
    bytes_de(xpan, &n); if (n != 8) return 0;
    bytes_de(chave, &n); if (n != 16) return 0;
    bytes_de(pskc, &n); if (n != 16) return 0;
    bytes_de(pan, &n); if (n != 2) return 0;
    return mt8_u(canal) <= 0xffff;
}
static id td_init6(id s, SEL c, id nome, id xpan, id chave, id pskc, id canal, id pan) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    if (!td_valido(nome, xpan, chave, pskc, canal, pan)) { objc_release(s); return nil; }
    mt8_put_copy(s, "networkName", nome); mt8_put_copy(s, "extendedPANID", xpan); mt8_put_copy(s, "masterKey", chave);
    mt8_put_copy(s, "PSKc", pskc); mt8_put_copy(s, "channelNumber", canal); mt8_put_copy(s, "panID", pan);
    return s;
}
static id td_init6_u16(id s, SEL c, id nome, id xpan, id chave, id pskc, unsigned short canal, id pan) {
    return td_init6(s, c, nome, xpan, chave, pskc, mt8_num_u(canal), pan);
}
/* TLVs do dataset ativo (Thread 1.1, 8.10.1): 0 canal (página + u16), 1 PAN ID, 2 PAN ID estendido, 3 nome da rede,
 * 4 PSKc, 5 chave de rede; o resto (prefixo mesh-local, política de segurança, timestamp...) é preservado na leitura */
static id td_data(id s, SEL c) {
    (void)c;
    tlv_w_t w = {0, 0, 0};
    u64 n;
    const u8 *p;
    const char *nome = cs(mt8_get(s, "networkName"));
    w_byte(&w, 3); w_byte(&w, (u8)strlen(nome)); w_bytes(&w, nome, strlen(nome));
    p = bytes_de(mt8_get(s, "extendedPANID"), &n); w_byte(&w, 2); w_byte(&w, (u8)n); w_bytes(&w, p, n);
    p = bytes_de(mt8_get(s, "masterKey"), &n); w_byte(&w, 5); w_byte(&w, (u8)n); w_bytes(&w, p, n);
    p = bytes_de(mt8_get(s, "PSKc"), &n); w_byte(&w, 4); w_byte(&w, (u8)n); w_bytes(&w, p, n);
    u64 ch = mt8_u(mt8_get(s, "channelNumber"));
    w_byte(&w, 0); w_byte(&w, 3); w_byte(&w, 0); w_byte(&w, (u8)(ch >> 8)); w_byte(&w, (u8)ch);
    p = bytes_de(mt8_get(s, "panID"), &n);
    u16 pan = n == 2 ? (u16)(p[0] | p[1] << 8) : 0;   /* o NSData guarda o PAN ID em little-endian; o TLV é big-endian */
    w_byte(&w, 1); w_byte(&w, 2); w_byte(&w, (u8)(pan >> 8)); w_byte(&w, (u8)pan);
    id r = mt8_data(w.p, w.n);
    free(w.p);
    return r;
}
static id td_init_data(id s, SEL c, id data) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    u64 n;
    const u8 *p = bytes_de(data, &n);
    id nome = nil, xpan = nil, chave = nil, pskc = nil, canal = nil, pan = nil;
    for (u64 i = 0; i + 2 <= n;) {
        u8 t = p[i], l = p[i + 1];
        if (i + 2 + l > n) { nome = nil; break; }
        const u8 *v = p + i + 2;
        if (t == 3) nome = cx_str_n((const char *)v, l);
        else if (t == 2) xpan = mt8_data(v, l);
        else if (t == 5) chave = mt8_data(v, l);
        else if (t == 4) pskc = mt8_data(v, l);
        else if (t == 0 && l == 3) canal = mt8_num_u((u64)v[1] << 8 | v[2]);
        else if (t == 1 && l == 2) { u8 le2[2] = {v[1], v[0]}; pan = mt8_data(le2, 2); }
        i += 2 + (u64)l;
    }
    if (!td_valido(nome, xpan, chave, pskc, canal, pan)) { objc_release(s); return nil; }
    mt8_put(s, "networkName", nome); mt8_put(s, "extendedPANID", xpan); mt8_put(s, "masterKey", chave);
    mt8_put(s, "PSKc", pskc); mt8_put(s, "channelNumber", canal); mt8_put(s, "panID", pan);
    return s;
}
static unsigned short td_channel(id s, SEL c) { (void)c; return (unsigned short)mt8_u(mt8_get(s, "channelNumber")); }
static void td_set_channel(id s, SEL c, unsigned short v) { (void)c; mt8_put(s, "channelNumber", mt8_num_u(v)); }

/* ================================================================ caminhos */
static id path_new(id k, const char *a, id va, const char *b, id vb, const char *cc, id vc) {
    id o = mt8_super_init(MSG0(id, k, "alloc"));
    if (!o) return nil;
    if (a) mt8_put_copy(o, a, va);
    if (b) mt8_put_copy(o, b, vb);
    if (cc) mt8_put_copy(o, cc, vc);
    return objc_autorelease(o);
}
static id p_cluster(id k, SEL c, id e, id cl) { (void)c; return path_new(k, "endpoint", e, "cluster", cl, 0, nil); }
static id p_attr(id k, SEL c, id e, id cl, id a) { (void)c; return path_new(k, "endpoint", e, "cluster", cl, "attribute", a); }
static id p_event(id k, SEL c, id e, id cl, id a) { (void)c; return path_new(k, "endpoint", e, "cluster", cl, "event", a); }
static id p_cmd(id k, SEL c, id e, id cl, id a) { (void)c; return path_new(k, "endpoint", e, "cluster", cl, "command", a); }
static const char *ultimo(id s) {
    if (eh(s, "MTRAttributePath") || eh(s, "MTRAttributeRequestPath")) return "attribute";
    if (eh(s, "MTREventPath") || eh(s, "MTREventRequestPath")) return "event";
    if (eh(s, "MTRCommandPath")) return "command";
    return 0;
}
static BOOL p_igual(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || object_getClass(o) != object_getClass(s)) return NO;
    const char *u = ultimo(s);
    return igual(mt8_get(s, "endpoint"), mt8_get(o, "endpoint")) && igual(mt8_get(s, "cluster"), mt8_get(o, "cluster"))
        && (!u || igual(mt8_get(s, u), mt8_get(o, u)));
}
static u64 p_hash(id s, SEL c) {
    (void)c;
    const char *u = ultimo(s);
    return hash_de(mt8_get(s, "endpoint")) ^ hash_de(mt8_get(s, "cluster")) << 8 ^ (u ? hash_de(mt8_get(s, u)) << 20 : 0);
}
static id p_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }   /* imutáveis */
/* "<MTRAttributePath endpoint 1 cluster 0x6 (6, OnOff) attribute 0x0 (0, OnOff)>" */
static void p_parte(char *b, size_t cap, const char *rot, id v, const char *nome) {
    u64 n = strlen(b);
    if (!v) { snprintf(b + n, cap - n, " %s wildcard", rot); return; }
    u64 x = mt8_u(v);
    if (nome) snprintf(b + n, cap - n, " %s 0x%llx (%llu, %s)", rot, (unsigned long long)x, (unsigned long long)x, nome);
    else snprintf(b + n, cap - n, " %s 0x%llx (%llu)", rot, (unsigned long long)x, (unsigned long long)x);
}
static id p_desc(id s, SEL c) {
    (void)c;
    char b[512];
    const char *nome_cls = cx_class_name(object_getClass(s));
    id e = mt8_get(s, "endpoint"), cl = mt8_get(s, "cluster");
    int cmd = eh(s, "MTRCommandPath");
    snprintf(b, sizeof b, "<%s", nome_cls);
    u64 n = strlen(b);
    if (e) snprintf(b + n, sizeof b - n, " endpoint %llu", (unsigned long long)mt8_u(e)); else snprintf(b + n, sizeof b - n, " endpoint wildcard");
    const char *cn = cl ? mt8_cluster_nome((u32)mt8_u(cl)) : 0;
    p_parte(b, sizeof b, "cluster", cl, cmd ? 0 : (cn ? cn : cs(MTRClusterNameForID((u32)mt8_u(cl)))));
    const char *u = ultimo(s);
    if (u) {
        id v = mt8_get(s, u);
        const char *nm = 0;
        if (v && cl && !cmd) {
            id x = !strcmp(u, "attribute") ? MTRAttributeNameForID((u32)mt8_u(cl), (u32)mt8_u(v)) : MTREventNameForID((u32)mt8_u(cl), (u32)mt8_u(v));
            nm = cs(x);
        }
        p_parte(b, sizeof b, u, v, nm);
    }
    strcat(b, ">");
    return cx_str(b);
}

/* ================================================================ parâmetros */
static id rp_init(id s, SEL c) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    mt8_put(s, "filterByFabric", mt8_num_b(YES));
    mt8_put(s, "assumeUnknownAttributesReportable", mt8_num_b(YES));
    if (eh(s, "MTRSubscribeParams")) {
        mt8_put(s, "replaceExistingSubscriptions", mt8_num_b(YES));
        mt8_put(s, "resubscribeAutomatically", mt8_num_b(YES));
        mt8_put(s, "minInterval", mt8_num_u(1));
        mt8_put(s, "maxInterval", mt8_num_u(0));
        mt8_put(s, "reportEventsUrgently", mt8_num_b(NO));
    }
    return s;
}
static id sub_init_mm(id s, SEL c, id mn, id mx) {
    (void)c;
    s = rp_init(s, 0);
    if (s) { mt8_put_copy(s, "minInterval", mn); mt8_put_copy(s, "maxInterval", mx); }
    return s;
}
/* keepPreviousSubscriptions (deprecated) é o contrário de replaceExistingSubscriptions */
static id sub_keep(id s, SEL c) { (void)c; return mt8_num_b(!mt8_b(mt8_get(s, "replaceExistingSubscriptions"))); }
static void sub_set_keep(id s, SEL c, id v) { (void)c; mt8_put(s, "replaceExistingSubscriptions", mt8_num_b(v ? !mt8_b(v) : YES)); }
static void sub_set_auto(id s, SEL c, id v) { (void)c; mt8_put(s, "resubscribeAutomatically", mt8_num_b(v ? mt8_b(v) : YES)); }
static void rp_set_ff(id s, SEL c, id v) { (void)c; mt8_put(s, "filterByFabric", mt8_num_b(v ? mt8_b(v) : YES)); }
static id obj_desc_ptr(id s, SEL c) { (void)c; return fmt("<%s: %p>", cx_class_name(object_getClass(s)), (void *)s); }

static id sb_conf(BOOL off, double d, double dmax, u64 n, double curto, double curto_min, double mult, double exc) {
    id o = mt8_super_init(MSG0(id, mt8_cls("MTRDeviceStorageBehaviorConfiguration"), "alloc"));
    if (!o) return nil;
    mt8_put(o, "disableStorageBehaviorOptimization", mt8_num_b(off));
    mt8_put(o, "reportToPersistenceDelayTime", cx_num_d(d));
    mt8_put(o, "reportToPersistenceDelayTimeMax", cx_num_d(dmax));
    mt8_put(o, "recentReportTimesMaxCount", mt8_num_u(n));
    mt8_put(o, "timeBetweenReportsTooShortThreshold", cx_num_d(curto));
    mt8_put(o, "timeBetweenReportsTooShortMinThreshold", cx_num_d(curto_min));
    mt8_put(o, "reportToPersistenceDelayMaxMultiplier", cx_num_d(mult));
    mt8_put(o, "deviceReportingExcessivelyIntervalThreshold", cx_num_d(exc));
    return objc_autorelease(o);
}
/* os padrões medidos no framework do macOS */
static id sb_padrao(id k, SEL c) { (void)k; (void)c; return sb_conf(NO, 15, 300, 12, 15, 5, 10, 300); }
static id sb_desligado(id k, SEL c) { (void)k; (void)c; return sb_conf(YES, 0, 0, 0, 0, 0, 0, 0); }
static id sb_com(id k, SEL c, double d, double dmax, u64 n, double curto, double curto_min, double mult, double exc) {
    (void)k; (void)c;
    return sb_conf(NO, d, dmax, n, curto, curto_min, mult, exc);
}
static id sb_init(id s, SEL c) {
    (void)c;
    id p = sb_conf(NO, 15, 300, 12, 15, 5, 10, 300);
    s = nova(s);
    if (s && p) MSG(void, mt8_bag(s), "addEntriesFromDictionary:", mt8_bag(p));
    return s;
}
static id sb_desc(id s, SEL c) {
    (void)c;
    return fmt("<MTRDeviceStorageBehaviorConfiguration(%p): disabled %s reportToPersistenceDelayTime %f reportToPersistenceDelayTimeMax %f "
               "recentReportTimesMaxCount %llu timeBetweenReportsTooShortThreshold %f timeBetweenReportsTooShortMinThreshold %f "
               "reportToPersistenceDelayMaxMultiplier %f deviceReportingExcessivelyIntervalThreshold %f",
               (void *)s, mt8_b(mt8_get(s, "disableStorageBehaviorOptimization")) ? "YES" : "NO",
               mt8_d(mt8_get(s, "reportToPersistenceDelayTime")), mt8_d(mt8_get(s, "reportToPersistenceDelayTimeMax")),
               (unsigned long long)mt8_u(mt8_get(s, "recentReportTimesMaxCount")), mt8_d(mt8_get(s, "timeBetweenReportsTooShortThreshold")),
               mt8_d(mt8_get(s, "timeBetweenReportsTooShortMinThreshold")), mt8_d(mt8_get(s, "reportToPersistenceDelayMaxMultiplier")),
               mt8_d(mt8_get(s, "deviceReportingExcessivelyIntervalThreshold")));
}

/* ================================================================ MTRAccessGrant */
static const char *priv_nome(u64 p) {
    static const char *const n[] = {"Unknown", "View", "ProxyView", "Operate", "Manage", "Administer"};
    return p < 6 ? n[p] : "Unknown";
}
static id ag_new(id sujeito, u64 priv, u64 modo) {
    if (priv < 1 || priv > 5) return nil;
    id o = mt8_super_init(MSG0(id, mt8_cls("MTRAccessGrant"), "alloc"));
    if (!o) return nil;
    mt8_put(o, "subjectID", sujeito);
    mt8_put(o, "grantedPrivilege", mt8_num_u(priv));
    mt8_put(o, "authenticationMode", mt8_num_u(modo));
    return objc_autorelease(o);
}
static id ag_node(id k, SEL c, id node, u8 priv) {
    (void)k; (void)c;
    u64 v = mt8_u(node);
    if (!node || v == 0 || v > 0xFFFFFFEFFFFFFFFFull) return nil;   /* só node ID operacional */
    return ag_new(mt8_num_u(v), priv, 2);
}
static id ag_cat(id k, SEL c, id cat, u8 priv) {
    (void)k; (void)c;
    u64 v = mt8_u(cat);
    if (!cat || v > 0xffffffffu || !(v & 0xffff)) return nil;      /* a versão da CAT não pode ser 0 */
    return ag_new(mt8_num_u(0xFFFFFFFD00000000ull | v), priv, 2);
}
static id ag_group(id k, SEL c, id g, u8 priv) {
    (void)k; (void)c;
    u64 v = mt8_u(g);
    if (!g || v == 0 || v > 0xffff) return nil;
    return ag_new(mt8_num_u(0xFFFFFFFFFFFF0000ull | v), priv, 3);
}
static id ag_all(id k, SEL c, u8 priv) { (void)k; (void)c; return ag_new(nil, priv, 2); }
static id ag_desc(id s, SEL c) {
    (void)c;
    id suj = mt8_get(s, "subjectID");
    const char *p = priv_nome(mt8_u(mt8_get(s, "grantedPrivilege")));
    u64 v = mt8_u(suj);
    if (!suj) return fmt("<MTRAccessGrant all nodes can %s>", p);
    if (mt8_u(mt8_get(s, "authenticationMode")) == 3) return fmt("<MTRAccessGrant group 0x%llx can %s>", (unsigned long long)(v & 0xffff), p);
    if ((v >> 32) == 0xFFFFFFFDull) return fmt("<MTRAccessGrant nodes with CASE Authenticated Tag 0x%08llX can %s>", (unsigned long long)(v & 0xffffffffu), p);
    return fmt("<MTRAccessGrant node 0x%016llX can %s>", (unsigned long long)v, p);
}
static BOOL ag_igual(id s, SEL c, id o) {
    (void)c;
    return s == o || (eh(o, "MTRAccessGrant") && igual(mt8_get(s, "subjectID"), mt8_get(o, "subjectID"))
                      && igual(mt8_get(s, "grantedPrivilege"), mt8_get(o, "grantedPrivilege"))
                      && igual(mt8_get(s, "authenticationMode"), mt8_get(o, "authenticationMode")));
}
static u64 ag_hash(id s, SEL c) { (void)c; return hash_de(mt8_get(s, "subjectID")) ^ mt8_u(mt8_get(s, "grantedPrivilege")) << 3; }

/* ================================================================ tipos de dispositivo */
static const mt_dt_t *dt_acha(u64 v) {
    for (u64 i = 0; i < mt8_ndevtypes; i++) if (mt8_devtypes[i].id == v) return &mt8_devtypes[i];
    return 0;
}
static id dt_for(id k, SEL c, id n) {
    (void)k; (void)c;
    const mt_dt_t *t = n ? dt_acha(mt8_u(n)) : 0;
    if (!t) return nil;
    id o = mt8_super_init(MSG0(id, mt8_cls("MTRDeviceType"), "alloc"));
    if (!o) return nil;
    mt8_put(o, "id", mt8_num_u(t->id)); mt8_put(o, "name", cx_str(t->nome)); mt8_put(o, "isUtility", mt8_num_b(t->util));
    return objc_autorelease(o);
}
static id dt_desc(id s, SEL c) { (void)c; return fmt("<MTRDeviceType 0x%llx (%s)>", (unsigned long long)mt8_u(mt8_get(s, "id")), cs(mt8_get(s, "name"))); }
static BOOL dt_igual(id s, SEL c, id o) { (void)c; return s == o || (eh(o, "MTRDeviceType") && igual(mt8_get(s, "id"), mt8_get(o, "id"))); }
static u64 dt_hash(id s, SEL c) { (void)c; return mt8_u(mt8_get(s, "id")); }
static id dtr_init(id s, SEL c, id tid, id rev) {
    (void)c;
    s = nova(s);
    if (!s) return nil;
    u64 t = mt8_u(tid), r = mt8_u(rev);
    if (!tid || !rev || t > 0xffffffffu || r < 1 || r > 0xffff) { objc_release(s); return nil; }
    mt8_put_copy(s, "deviceTypeID", tid); mt8_put_copy(s, "deviceTypeRevision", rev);
    mt8_put(s, "typeInformation", dt_for(nil, 0, tid));
    return s;
}
static id dtr_init_struct(id s, SEL c, id st) {
    return dtr_init(s, c, st ? MSG0(id, st, "deviceType") : nil, st ? MSG0(id, st, "revision") : nil);
}
static id dtr_desc(id s, SEL c) {
    (void)c;
    id ti = mt8_get(s, "typeInformation");
    return fmt("<MTRDeviceTypeRevision 0x%llx (%s) rev %llu>", (unsigned long long)mt8_u(mt8_get(s, "deviceTypeID")),
               ti ? cs(mt8_get(ti, "name")) : "Unknown", (unsigned long long)mt8_u(mt8_get(s, "deviceTypeRevision")));
}
static BOOL dtr_igual(id s, SEL c, id o) {
    (void)c;
    return s == o || (eh(o, "MTRDeviceTypeRevision") && igual(mt8_get(s, "deviceTypeID"), mt8_get(o, "deviceTypeID"))
                      && igual(mt8_get(s, "deviceTypeRevision"), mt8_get(o, "deviceTypeRevision")));
}
static u64 dtr_hash(id s, SEL c) { (void)c; return mt8_u(mt8_get(s, "deviceTypeID")) ^ mt8_u(mt8_get(s, "deviceTypeRevision")) << 32; }
static id pi_desc(id s, SEL c) {
    (void)c;
    return fmt("<MTRProductIdentity: vid 0x%llx pid 0x%llx>", (unsigned long long)mt8_u(mt8_get(s, "vendorID")), (unsigned long long)mt8_u(mt8_get(s, "productID")));
}
static BOOL pi_igual(id s, SEL c, id o) {
    (void)c;
    return s == o || (eh(o, "MTRProductIdentity") && igual(mt8_get(s, "vendorID"), mt8_get(o, "vendorID")) && igual(mt8_get(s, "productID"), mt8_get(o, "productID")));
}
static u64 pi_hash(id s, SEL c) { (void)c; return mt8_u(mt8_get(s, "vendorID")) << 16 ^ mt8_u(mt8_get(s, "productID")); }

#include "matter_onda8_classes2.inc"
