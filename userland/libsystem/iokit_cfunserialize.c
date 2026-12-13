/*
 * mOS libSystem — IOCFUnserialize, IOCFUnserializeWithSize e IOCFUnserializeBinary (IOKit/IOCFUnserialize.h).
 *
 * Os dois formatos que o IOKit troca com o kernel:
 *   - binário OSSerialize (o que IOCFSerialize, em iocfserialize.c, escreve): assinatura 0xd3 0 0 0 e itens de
 *     32 bits (tipo nos bits 24-30, tamanho nos 0-23, fim de coleção no 31) com o conteúdo alinhado a 4 bytes;
 *     um item kOSSerializeObject aponta para um objeto já lido, pela ordem em que apareceram;
 *   - XML do OSSerialize: <dict>, <key>, <array>, <set>, <string>, <integer size=...>, <data> (base64), <true/>,
 *     <false/>, com ID="n" num elemento e IDREF="n" para reaproveitá-lo.
 * Os dicionários e os arrays saem mutáveis (kCFPropertyListMutableContainers não muda nada aqui).
 */
#include "iokit_priv.h"

enum {
    kOSSerializeDictionary = 0x01000000u,
    kOSSerializeArray = 0x02000000u,
    kOSSerializeSet = 0x03000000u,
    kOSSerializeNumber = 0x04000000u,
    kOSSerializeSymbol = 0x08000000u,
    kOSSerializeString = 0x09000000u,
    kOSSerializeData = 0x0a000000u,
    kOSSerializeBoolean = 0x0b000000u,
    kOSSerializeObject = 0x0c000000u,
    kOSSerializeTypeMask = 0x7f000000u,
    kOSSerializeDataMask = 0x00ffffffu,
};
#define MAX_DEPTH 64
#define MAX_OBJS 4096

static id new_of(const char *cls) { return MSG0(id, (id)cx_class_named(cls), "new"); }
static id str_n(const char *p, long n) {
    char *b = malloc((size_t)n + 1);
    if (!b) return 0;
    memcpy(b, p, (size_t)n);
    b[n] = 0;
    id s = iok_str(b);
    free(b);
    return s;
}
static void set_error(id *err, const char *msg) { if (err) *err = iok_str(msg); }

/* ================================================================ binário */
typedef struct {
    const u8 *b;
    size_t n, pos;
    id objs[MAX_OBJS];
    int nobjs;
    const char *err;
} bin_t;

static int rd32(bin_t *s, u32 *out) {
    if (s->pos + 4 > s->n) { s->err = "fim inesperado do buffer"; return 0; }
    memcpy(out, s->b + s->pos, 4);
    s->pos += 4;
    return 1;
}
static id bin_obj(bin_t *s, int depth);
static int remember(bin_t *s, id o) {
    if (s->nobjs >= MAX_OBJS) { s->err = "objetos demais"; return 0; }
    s->objs[s->nobjs++] = o;
    return 1;
}
/* um item; devolve +1 */
static id bin_obj(bin_t *s, int depth) {
    if (depth > MAX_DEPTH) { s->err = "aninhamento fundo demais"; return 0; }
    u32 key;
    if (!rd32(s, &key)) return 0;
    u32 type = key & kOSSerializeTypeMask, len = key & kOSSerializeDataMask;
    size_t padded = ((size_t)len + 3u) & ~(size_t)3u;
    id o = 0;
    switch (type) {
    case kOSSerializeDictionary: {
        o = new_of("NSMutableDictionary");
        if (!o || !remember(s, o)) break;
        for (u32 i = 0; i < len; i++) {
            id k = bin_obj(s, depth + 1);
            if (!k) { objc_release(o); return 0; }
            if (!cx_is_str(k)) { s->err = "chave de dicionário não é string"; objc_release(k); objc_release(o); return 0; }
            id v = bin_obj(s, depth + 1);
            if (!v) { objc_release(k); objc_release(o); return 0; }
            MSG(void, o, "setObject:forKey:", v, k);
            objc_release(k);
            objc_release(v);
        }
        return o;
    }
    case kOSSerializeArray:
    case kOSSerializeSet: {
        o = new_of(type == kOSSerializeArray ? "NSMutableArray" : "NSMutableSet");
        if (!o || !remember(s, o)) break;
        for (u32 i = 0; i < len; i++) {
            id v = bin_obj(s, depth + 1);
            if (!v) { objc_release(o); return 0; }
            MSG(void, o, "addObject:", v);
            objc_release(v);
        }
        return o;
    }
    case kOSSerializeNumber: {
        if (s->pos + 8 > s->n) { s->err = "número truncado"; return 0; }
        u64 v;
        memcpy(&v, s->b + s->pos, 8);
        s->pos += 8;
        if (len < 64 && len) v &= (1ULL << len) - 1;
        o = iok_num((i64)v);
        break;
    }
    case kOSSerializeSymbol:
    case kOSSerializeString: {
        if (s->pos + padded > s->n) { s->err = "string truncada"; return 0; }
        long n = (long)len;
        if (type == kOSSerializeSymbol && n > 0 && s->b[s->pos + n - 1] == 0) n--;   /* o símbolo inclui o NUL */
        o = str_n((const char *)s->b + s->pos, n);
        s->pos += padded;
        break;
    }
    case kOSSerializeData: {
        if (s->pos + padded > s->n) { s->err = "dado truncado"; return 0; }
        o = iok_data(s->b + s->pos, (long)len);
        s->pos += padded;
        break;
    }
    case kOSSerializeBoolean:
        o = iok_bool(len != 0);
        if (o) objc_retain(o);
        break;
    case kOSSerializeObject:
        if ((int)len >= s->nobjs) { s->err = "referência a objeto inexistente"; return 0; }
        return objc_retain(s->objs[len]);
    default:
        s->err = "tipo desconhecido";
        return 0;
    }
    if (!o) { if (!s->err) s->err = "sem memória"; return 0; }
    if (!remember(s, o)) { objc_release(o); return 0; }
    return o;
}
id IOCFUnserializeBinary(const char *buffer, size_t size, void *alloc, u64 options, id *err) {
    (void)alloc; (void)options;
    if (err) *err = 0;
    if (!buffer || size < 8 || (u8)buffer[0] != 0xd3 || buffer[1] || buffer[2] || buffer[3]) {
        set_error(err, "buffer sem a assinatura do OSSerialize binário");
        return 0;
    }
    bin_t *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->b = (const u8 *)buffer;
    s->n = size;
    s->pos = 4;
    id o = bin_obj(s, 0);
    if (!o) set_error(err, s->err ? s->err : "erro");
    free(s);
    return o;
}

/* ================================================================ XML */
typedef struct {
    const char *p, *end;
    id ids[MAX_OBJS];              /* ID="n" -> objeto (fraco: o pai segura) */
    const char *err;
} xml_t;

static void skip_ws(xml_t *x) {
    for (;;) {
        while (x->p < x->end && (*x->p == ' ' || *x->p == '\t' || *x->p == '\n' || *x->p == '\r')) x->p++;
        /* comentários e declarações (<!-- -->, <?xml ?>, <!DOCTYPE>) */
        if (x->p + 4 <= x->end && !memcmp(x->p, "<!--", 4)) {
            const char *q = x->p + 4;
            while (q + 3 <= x->end && memcmp(q, "-->", 3)) q++;
            x->p = q + 3 <= x->end ? q + 3 : x->end;
            continue;
        }
        if (x->p + 2 <= x->end && (x->p[1] == '?' || x->p[1] == '!') && x->p[0] == '<') {
            while (x->p < x->end && *x->p != '>') x->p++;
            if (x->p < x->end) x->p++;
            continue;
        }
        return;
    }
}
typedef struct { char name[16]; int closing, empty; long id, idref; long size; } tag_t;
/* lê <nome atributos...> ou </nome> ou <nome/> */
static int read_tag(xml_t *x, tag_t *t) {
    memset(t, 0, sizeof *t);
    t->id = t->idref = -1;
    skip_ws(x);
    if (x->p >= x->end || *x->p != '<') { x->err = "esperava '<'"; return 0; }
    x->p++;
    if (x->p < x->end && *x->p == '/') { t->closing = 1; x->p++; }
    int n = 0;
    while (x->p < x->end && ((*x->p >= 'a' && *x->p <= 'z') || (*x->p >= 'A' && *x->p <= 'Z'))) {
        if (n < 15) t->name[n++] = *x->p;
        x->p++;
    }
    t->name[n] = 0;
    while (x->p < x->end && *x->p != '>') {
        if (*x->p == '/') { t->empty = 1; x->p++; continue; }
        if (*x->p == ' ' || *x->p == '\t' || *x->p == '\n' || *x->p == '\r') { x->p++; continue; }
        const char *a = x->p;
        while (x->p < x->end && *x->p != '=' && *x->p != '>' && *x->p != ' ') x->p++;
        long alen = x->p - a;
        if (x->p >= x->end || *x->p != '=') continue;
        x->p++;
        char q = x->p < x->end ? *x->p : 0;
        if (q != '"' && q != '\'') { x->err = "atributo sem aspas"; return 0; }
        const char *v = ++x->p;
        while (x->p < x->end && *x->p != q) x->p++;
        long vlen = x->p - v;
        if (x->p < x->end) x->p++;
        char vb[32];
        if (vlen > 31) vlen = 31;
        memcpy(vb, v, (size_t)vlen);
        vb[vlen] = 0;
        long num = strtol(vb, 0, 0);
        if (alen == 2 && !memcmp(a, "ID", 2)) t->id = num;
        else if (alen == 5 && !memcmp(a, "IDREF", 5)) t->idref = num;
        else if (alen == 4 && !memcmp(a, "size", 4)) t->size = num;
    }
    if (x->p >= x->end) { x->err = "tag sem '>'"; return 0; }
    x->p++;
    return 1;
}
/* texto até '<', com as entidades do XML */
static id read_text(xml_t *x) {
    const char *s = x->p;
    while (x->p < x->end && *x->p != '<') x->p++;
    long n = x->p - s;
    char *b = malloc((size_t)n + 1);
    if (!b) return 0;
    long o = 0;
    for (long i = 0; i < n; i++) {
        if (s[i] == '&') {
            static const struct { const char *e; char c; } ents[] = {{"&lt;", '<'}, {"&gt;", '>'}, {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}};
            int hit = 0;
            for (unsigned k = 0; k < sizeof ents / sizeof ents[0]; k++) {
                size_t el = strlen(ents[k].e);
                if (i + (long)el <= n && !memcmp(s + i, ents[k].e, el)) { b[o++] = ents[k].c; i += (long)el - 1; hit = 1; break; }
            }
            if (hit) continue;
        }
        b[o++] = s[i];
    }
    b[o] = 0;
    id r = iok_str(b);
    free(b);
    return r;
}
static int b64v(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}
static id read_data(xml_t *x) {
    const char *s = x->p;
    while (x->p < x->end && *x->p != '<') x->p++;
    long n = x->p - s;
    u8 *out = malloc((size_t)(n / 4 * 3 + 3));
    if (!out) return 0;
    long o = 0;
    u32 acc = 0;
    int bits = 0;
    for (long i = 0; i < n; i++) {
        int v = b64v(s[i]);
        if (v < 0) continue;              /* espaço, quebra de linha e '=' */
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; out[o++] = (u8)(acc >> bits); }
    }
    id d = iok_data(out, o);
    free(out);
    return d;
}
static int expect_close(xml_t *x, const char *name) {
    tag_t t;
    if (!read_tag(x, &t)) return 0;
    if (!t.closing || strcmp(t.name, name)) { x->err = "tag de fechamento errada"; return 0; }
    return 1;
}
static int peek_close(xml_t *x) {
    skip_ws(x);
    return x->p + 1 < x->end && x->p[0] == '<' && x->p[1] == '/';
}
static id xml_obj(xml_t *x, int depth);
static void keep_id(xml_t *x, long n, id o) { if (n >= 0 && n < MAX_OBJS) x->ids[n] = o; }
/* +1 */
static id xml_obj(xml_t *x, int depth) {
    if (depth > MAX_DEPTH) { x->err = "aninhamento fundo demais"; return 0; }
    tag_t t;
    if (!read_tag(x, &t)) return 0;
    if (t.closing) { x->err = "fechamento inesperado"; return 0; }
    if (t.idref >= 0) {
        if (t.idref >= MAX_OBJS || !x->ids[t.idref]) { x->err = "IDREF sem ID"; return 0; }
        if (!t.empty && !expect_close(x, t.name)) return 0;
        return objc_retain(x->ids[t.idref]);
    }
    id o = 0;
    const char *nm = t.name;
    if (!strcmp(nm, "dict")) {
        o = new_of("NSMutableDictionary");
        keep_id(x, t.id, o);
        if (!t.empty) {
            while (!peek_close(x)) {
                tag_t k;
                if (!read_tag(x, &k) || strcmp(k.name, "key") || k.closing) { if (!x->err) x->err = "esperava <key>"; objc_release(o); return 0; }
                id key = k.empty ? iok_str("") : read_text(x);
                if (!k.empty && !expect_close(x, "key")) { objc_release(o); return 0; }
                id v = xml_obj(x, depth + 1);
                if (!v) { objc_release(o); return 0; }
                MSG(void, o, "setObject:forKey:", v, key);
                objc_release(key);
                objc_release(v);
            }
            if (!expect_close(x, "dict")) { objc_release(o); return 0; }
        }
        return o;
    }
    if (!strcmp(nm, "array") || !strcmp(nm, "set")) {
        o = new_of(nm[0] == 'a' ? "NSMutableArray" : "NSMutableSet");
        keep_id(x, t.id, o);
        if (!t.empty) {
            while (!peek_close(x)) {
                id v = xml_obj(x, depth + 1);
                if (!v) { objc_release(o); return 0; }
                MSG(void, o, "addObject:", v);
                objc_release(v);
            }
            if (!expect_close(x, nm)) { objc_release(o); return 0; }
        }
        return o;
    }
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        o = iok_bool(nm[0] == 't');
        if (!t.empty && !expect_close(x, nm)) return 0;
    } else if (!strcmp(nm, "string") || !strcmp(nm, "symbol")) {
        o = t.empty ? iok_str("") : read_text(x);
        if (!t.empty && !expect_close(x, nm)) return 0;
    } else if (!strcmp(nm, "integer")) {
        id txt = t.empty ? 0 : read_text(x);
        const char *c = txt ? cx_cstr(txt) : "0";
        while (*c == ' ' || *c == '\n' || *c == '\t') c++;
        int neg = *c == '-';
        if (neg) c++;
        u64 v = 0;
        if (c[0] == '0' && (c[1] == 'x' || c[1] == 'X')) {
            for (c += 2; *c; c++) {
                int d = *c >= '0' && *c <= '9' ? *c - '0' : *c >= 'a' && *c <= 'f' ? *c - 'a' + 10 : *c >= 'A' && *c <= 'F' ? *c - 'A' + 10 : -1;
                if (d < 0) break;
                v = v << 4 | (u64)d;
            }
        } else {
            for (; *c >= '0' && *c <= '9'; c++) v = v * 10 + (u64)(*c - '0');
        }
        if (t.size > 0 && t.size < 64) v &= (1ULL << t.size) - 1;
        o = iok_num(neg ? -(i64)v : (i64)v);
        if (!t.empty && !expect_close(x, nm)) return 0;
    } else if (!strcmp(nm, "data")) {
        o = t.empty ? iok_data("", 0) : read_data(x);
        if (!t.empty && !expect_close(x, nm)) return 0;
    } else {
        x->err = "elemento desconhecido";
        return 0;
    }
    if (!o) { if (!x->err) x->err = "sem memória"; return 0; }
    keep_id(x, t.id, o);
    /* iok_str, iok_num e iok_data já devolvem +1; os booleanos são constantes */
    return nm[0] == 't' || nm[0] == 'f' ? objc_retain(o) : o;
}
static id unserialize_xml(const char *buffer, size_t size, id *err) {
    xml_t *x = calloc(1, sizeof *x);
    if (!x) return 0;
    x->p = buffer;
    x->end = buffer + size;
    skip_ws(x);
    /* um documento plist inteiro também vale: pula o <plist> de fora */
    int plist = 0;
    if (x->end - x->p >= 6 && !memcmp(x->p, "<plist", 6)) {
        tag_t t;
        if (read_tag(x, &t)) plist = 1;
    }
    id o = xml_obj(x, 0);
    if (o && plist && !expect_close(x, "plist")) { objc_release(o); o = 0; }
    if (!o) set_error(err, x->err ? x->err : "erro");
    free(x);
    return o;
}

id IOCFUnserializeWithSize(const char *buffer, size_t size, void *alloc, u64 options, id *err) {
    if (err) *err = 0;
    if (!buffer || !size) { set_error(err, "buffer vazio"); return 0; }
    if (size >= 4 && (u8)buffer[0] == 0xd3 && !buffer[1] && !buffer[2] && !buffer[3])
        return IOCFUnserializeBinary(buffer, size, alloc, options, err);
    return unserialize_xml(buffer, size, err);
}
/* buffer terminado em NUL (o XML); o binário tem NULs dentro e vai por IOCFUnserializeWithSize ou Binary */
id IOCFUnserialize(const char *buffer, void *alloc, u64 options, id *err) {
    if (err) *err = 0;
    if (!buffer) { set_error(err, "buffer vazio"); return 0; }
    return IOCFUnserializeWithSize(buffer, strlen(buffer), alloc, options, err);
}
