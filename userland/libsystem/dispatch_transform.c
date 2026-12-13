/*
 * mOS libSystem — dispatch_data_create_with_transform e os tipos de formato (data_private.h do libdispatch,
 * Apache 2.0: só nomes e o contrato). Implementação própria.
 *
 * DISPATCH_DATA_FORMAT_TYPE_X = &_dispatch_data_format_type_x. Conversões aceitas:
 *   - NONE <-> BASE64 / BASE32 / BASE32HEX (RFC 4648; a decodificação ignora espaço e quebra de linha, aceita
 *     minúsculas no base32 e o '=' final opcional);
 *   - entre UTF8, UTF16LE, UTF16BE (UTF_ANY só na entrada: detecta pelo BOM, sem BOM é UTF-8; NONE na entrada também
 *     é lido assim). A saída UTF-16 começa com o BOM da ordem pedida; o BOM da entrada é tirado;
 *   - mesmo tipo dos dois lados, ou saída NONE: os dados voltam sem mudança (com uma referência nova).
 * Qualquer outra combinação, ou entrada malformada (sequência UTF inválida, caractere fora do alfabeto), devolve NULL.
 * Não compilado nem rodado nesta onda; só conferido por leitura.
 */
#include "dispatch_plat.h"

void *dispatch_data_create(const void *buf, size_t n, void *queue, void *destructor);
void *dispatch_data_create_map(void *d, const void **buf, size_t *n);
size_t dispatch_data_get_size(void *d);
void dispatch_release(void *o);

enum { FT_NONE = 1, FT_UTF8 = 2, FT_UTF16LE = 4, FT_UTF16BE = 8, FT_UTF_ANY = 16, FT_BASE32 = 32, FT_BASE64 = 64, FT_BASE32HEX = 128 };
#define FT_UTF (FT_UTF8 | FT_UTF16LE | FT_UTF16BE | FT_UTF_ANY)
#define FT_BASE (FT_BASE32 | FT_BASE64 | FT_BASE32HEX)
/* struct dispatch_data_format_type_s: tipo e as máscaras do que ele aceita como entrada e como saída */
typedef struct { u64 type, input_mask, output_mask; void *decode, *encode; } dd_format_t;
const dd_format_t _dispatch_data_format_type_none = {FT_NONE, ~0ull, ~0ull, 0, 0};
const dd_format_t _dispatch_data_format_type_utf8 = {FT_UTF8, FT_NONE | FT_UTF, FT_NONE | FT_UTF8 | FT_UTF16LE | FT_UTF16BE, 0, 0};
const dd_format_t _dispatch_data_format_type_utf16le = {FT_UTF16LE, FT_NONE | FT_UTF, FT_NONE | FT_UTF8 | FT_UTF16LE | FT_UTF16BE, 0, 0};
const dd_format_t _dispatch_data_format_type_utf16be = {FT_UTF16BE, FT_NONE | FT_UTF, FT_NONE | FT_UTF8 | FT_UTF16LE | FT_UTF16BE, 0, 0};
const dd_format_t _dispatch_data_format_type_utf_any = {FT_UTF_ANY, FT_NONE | FT_UTF, 0, 0, 0};
const dd_format_t _dispatch_data_format_type_base32 = {FT_BASE32, FT_NONE, FT_NONE, 0, 0};
const dd_format_t _dispatch_data_format_type_base32hex = {FT_BASE32HEX, FT_NONE, FT_NONE, 0, 0};
const dd_format_t _dispatch_data_format_type_base64 = {FT_BASE64, FT_NONE, FT_NONE, 0, 0};

/* ------------------------------------------------------------------ buffer de saída */
typedef struct { u8 *p; size_t n, cap; int bad; } ob_t;
static void ob_put(ob_t *o, u8 c) {
    if (o->bad) return;
    if (o->n == o->cap) {
        size_t nc = o->cap ? o->cap * 2 : 64;
        u8 *np = realloc(o->p, nc);
        if (!np) { o->bad = 1; return; }
        o->p = np; o->cap = nc;
    }
    o->p[o->n++] = c;
}
static void *ob_finish(ob_t *o) {
    if (o->bad) { free(o->p); return 0; }
    if (!o->n) { free(o->p); return dispatch_data_create(0, 0, 0, 0); }
    return dispatch_data_create(o->p, o->n, 0, (void *)1 /* DISPATCH_DATA_DESTRUCTOR_FREE */);
}

/* ------------------------------------------------------------------ base64 / base32 */
static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char b32[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
static const char b32h[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
static int is_space(u8 c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static void enc64(ob_t *o, const u8 *s, size_t n) {
    for (size_t i = 0; i < n; i += 3) {
        u32 v = (u32)s[i] << 16 | (i + 1 < n ? (u32)s[i + 1] << 8 : 0) | (i + 2 < n ? s[i + 2] : 0);
        ob_put(o, (u8)b64[v >> 18 & 63]);
        ob_put(o, (u8)b64[v >> 12 & 63]);
        ob_put(o, i + 1 < n ? (u8)b64[v >> 6 & 63] : '=');
        ob_put(o, i + 2 < n ? (u8)b64[v & 63] : '=');
    }
}
static int val64(u8 c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}
static void dec64(ob_t *o, const u8 *s, size_t n) {
    u32 acc = 0;
    int bits = 0, pad = 0;
    for (size_t i = 0; i < n; i++) {
        u8 c = s[i];
        if (is_space(c)) continue;
        if (c == '=') { pad++; continue; }
        int v = val64(c);
        if (v < 0 || pad) { o->bad = 1; return; }  /* fora do alfabeto, ou dado depois do '=' */
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; ob_put(o, (u8)(acc >> bits)); }
    }
    if (pad > 2) o->bad = 1;
}
static void enc32(ob_t *o, const u8 *s, size_t n, const char *alpha) {
    for (size_t i = 0; i < n; i += 5) {
        u8 blk[5] = {0, 0, 0, 0, 0};
        size_t k = n - i < 5 ? n - i : 5;
        memcpy(blk, s + i, k);
        u64 v = 0;
        for (int j = 0; j < 5; j++) v = v << 8 | blk[j];
        static const int outc[6] = {0, 2, 4, 5, 7, 8};   /* caracteres úteis para 0..5 bytes */
        for (int j = 0; j < 8; j++) ob_put(o, j < outc[k] ? (u8)alpha[(v >> (35 - 5 * j)) & 31] : '=');
    }
}
static int val32(u8 c, const char *alpha) {
    if (c >= 'a' && c <= 'z') c = (u8)(c - 'a' + 'A');
    for (int i = 0; i < 32; i++) if ((u8)alpha[i] == c) return i;
    return -1;
}
static void dec32(ob_t *o, const u8 *s, size_t n, const char *alpha) {
    u64 acc = 0;
    int bits = 0, pad = 0;
    for (size_t i = 0; i < n; i++) {
        u8 c = s[i];
        if (is_space(c)) continue;
        if (c == '=') { pad++; continue; }
        int v = val32(c, alpha);
        if (v < 0 || pad) { o->bad = 1; return; }
        acc = acc << 5 | (u64)v;
        bits += 5;
        if (bits >= 8) { bits -= 8; ob_put(o, (u8)(acc >> bits)); }
    }
    if (pad > 6) o->bad = 1;
}

/* ------------------------------------------------------------------ UTF */
/* lê um código de `s` no formato `t`; devolve quantos bytes usou (0 = fim ou erro, com *bad) */
static size_t utf_next(int t, const u8 *s, size_t n, u32 *cp, int *bad) {
    if (!n) return 0;
    if (t == FT_UTF8) {
        u8 c = s[0];
        if (c < 0x80) { *cp = c; return 1; }
        int len = (c & 0xe0) == 0xc0 ? 2 : (c & 0xf0) == 0xe0 ? 3 : (c & 0xf8) == 0xf0 ? 4 : 0;
        if (!len || (size_t)len > n) { *bad = 1; return 0; }
        u32 v = c & (0x7f >> len);
        for (int i = 1; i < len; i++) {
            if ((s[i] & 0xc0) != 0x80) { *bad = 1; return 0; }
            v = v << 6 | (s[i] & 0x3f);
        }
        static const u32 minv[5] = {0, 0, 0x80, 0x800, 0x10000};
        if (v < minv[len] || v > 0x10ffff || (v >= 0xd800 && v <= 0xdfff)) { *bad = 1; return 0; }
        *cp = v;
        return (size_t)len;
    }
    int be = t == FT_UTF16BE;
    if (n < 2) { *bad = 1; return 0; }
    u32 u = be ? (u32)s[0] << 8 | s[1] : (u32)s[1] << 8 | s[0];
    if (u >= 0xd800 && u <= 0xdbff) {
        if (n < 4) { *bad = 1; return 0; }
        u32 l = be ? (u32)s[2] << 8 | s[3] : (u32)s[3] << 8 | s[2];
        if (l < 0xdc00 || l > 0xdfff) { *bad = 1; return 0; }
        *cp = 0x10000 + ((u - 0xd800) << 10) + (l - 0xdc00);
        return 4;
    }
    if (u >= 0xdc00 && u <= 0xdfff) { *bad = 1; return 0; }
    *cp = u;
    return 2;
}
static void put16(ob_t *o, u32 u, int be) {
    if (be) { ob_put(o, (u8)(u >> 8)); ob_put(o, (u8)u); }
    else { ob_put(o, (u8)u); ob_put(o, (u8)(u >> 8)); }
}
static void utf_put(ob_t *o, int t, u32 cp) {
    if (t == FT_UTF8) {
        if (cp < 0x80) ob_put(o, (u8)cp);
        else if (cp < 0x800) { ob_put(o, (u8)(0xc0 | cp >> 6)); ob_put(o, (u8)(0x80 | (cp & 0x3f))); }
        else if (cp < 0x10000) { ob_put(o, (u8)(0xe0 | cp >> 12)); ob_put(o, (u8)(0x80 | (cp >> 6 & 0x3f))); ob_put(o, (u8)(0x80 | (cp & 0x3f))); }
        else {
            ob_put(o, (u8)(0xf0 | cp >> 18)); ob_put(o, (u8)(0x80 | (cp >> 12 & 0x3f)));
            ob_put(o, (u8)(0x80 | (cp >> 6 & 0x3f))); ob_put(o, (u8)(0x80 | (cp & 0x3f)));
        }
        return;
    }
    int be = t == FT_UTF16BE;
    if (cp < 0x10000) put16(o, cp, be);
    else { cp -= 0x10000; put16(o, 0xd800 + (cp >> 10), be); put16(o, 0xdc00 + (cp & 0x3ff), be); }
}
static void utf_convert(ob_t *o, int in, int out, const u8 *s, size_t n) {
    /* entrada: o BOM decide (UTF_ANY/NONE) ou é tirado */
    if (n >= 3 && s[0] == 0xef && s[1] == 0xbb && s[2] == 0xbf && (in == FT_UTF8 || in == FT_UTF_ANY || in == FT_NONE)) { in = FT_UTF8; s += 3; n -= 3; }
    else if (n >= 2 && s[0] == 0xff && s[1] == 0xfe && in != FT_UTF8 && in != FT_UTF16BE) { in = FT_UTF16LE; s += 2; n -= 2; }
    else if (n >= 2 && s[0] == 0xfe && s[1] == 0xff && in != FT_UTF8 && in != FT_UTF16LE) { in = FT_UTF16BE; s += 2; n -= 2; }
    else if (in == FT_UTF_ANY || in == FT_NONE) in = FT_UTF8;
    if (out != FT_UTF8) put16(o, 0xfeff, out == FT_UTF16BE);
    while (n && !o->bad) {
        u32 cp;
        int bad = 0;
        size_t k = utf_next(in, s, n, &cp, &bad);
        if (!k) { o->bad = 1; break; }
        utf_put(o, out, cp);
        s += k; n -= k;
    }
}

/* ------------------------------------------------------------------ entrada */
void *dispatch_data_create_with_transform(void *data, const void *input_type, const void *output_type) {
    if (!data || !input_type || !output_type) return 0;
    int in = (int)((const dd_format_t *)input_type)->type, out = (int)((const dd_format_t *)output_type)->type;
    if (out == FT_UTF_ANY) return 0;
    if ((in == out && in != FT_UTF_ANY) || (out == FT_NONE && !(in & FT_BASE))) {
        const void *b; size_t n;
        return dispatch_data_create_map(data, &b, &n);      /* os mesmos bytes, referência nova */
    }
    int ok = ((in & FT_BASE) && out == FT_NONE) || (in == FT_NONE && (out & FT_BASE)) ||
             ((in & (FT_UTF | FT_NONE)) && (out & (FT_UTF8 | FT_UTF16LE | FT_UTF16BE)));
    if (!ok) return 0;
    const void *b = 0;
    size_t n = 0;
    void *map = dispatch_data_create_map(data, &b, &n);
    ob_t o = {0, 0, 0, 0};
    const u8 *s = b;
    switch (in == FT_NONE && (out & FT_BASE) ? out | 0x1000 : in & FT_BASE ? in : 0) {
    case FT_BASE64 | 0x1000: enc64(&o, s, n); break;
    case FT_BASE32 | 0x1000: enc32(&o, s, n, b32); break;
    case FT_BASE32HEX | 0x1000: enc32(&o, s, n, b32h); break;
    case FT_BASE64: dec64(&o, s, n); break;
    case FT_BASE32: dec32(&o, s, n, b32); break;
    case FT_BASE32HEX: dec32(&o, s, n, b32h); break;
    default: utf_convert(&o, in, out, s, n); break;
    }
    if (map) dispatch_release(map);
    return ob_finish(&o);
}
