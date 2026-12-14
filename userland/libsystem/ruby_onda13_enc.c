/*
 * mOS libSystem — Ruby.framework (onda 13): codificações e transcodificação. As codificações que o runtime conhece
 * por dentro (ASCII-8BIT, UTF-8, US-ASCII, UTF-16/32 BE/LE, UTF8-MAC, ISO-8859-1, Windows-1252, e EUC-JP e
 * Windows-31J para o comprimento dos caracteres), a classe Encoding, as funções rb_enc_* e onigenc_*, e o
 * conversor rb_econv_* (por código Unicode entre as codificações acima, com os decoradores de quebra de linha e
 * de XML). Par sem tabela (EUC-JP/Windows-31J para Unicode) dá Encoding::ConverterNotFoundError, como no Ruby
 * do macOS quando falta o conversor.
 */
#include "ruby_onda13.h"

VALUE rb_cEncoding;
static VALUE eUndefConv, eInvalidSeq, eConvNotFound;
rb_encoding *rb13_encs[RB13_MAX_ENC];
int rb13_nencs;
static VALUE enc_objs[RB13_MAX_ENC];
static int enc_dummy[RB13_MAX_ENC];
static int enc_based[RB13_MAX_ENC];       /* replicate/dummy: índice da base */
static int default_ext = ENCI_UTF8, default_int = -1;
struct enc_alias { char *name; int idx; };
static struct enc_alias *aliases;
static int naliases, capaliases;

/* ------------------------------------------------------------------ métodos de cada codificação */
static int sb_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return p < e ? 1 : -2; }
static int is_nl(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return p < e && *p == 0x0a; }
static OnigCodePoint sb_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)e; (void)enc; return *p; }
static int sb_codelen(OnigCodePoint c, const OnigEncodingType *enc) { (void)enc; return c < 0x100 ? 1 : -400; }
static int sb_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; *b = (OnigUChar)c; return 1; }
static OnigUChar *sb_left(const OnigUChar *s, const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)s; (void)e; (void)enc; return (OnigUChar *)p; }
static int allow_rev(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)p; (void)e; (void)enc; return 1; }

static int ascii_lower(unsigned c) { return c >= 'A' && c <= 'Z' ? (int)c + 32 : (int)c; }
static int ascii_upper(unsigned c) { return c >= 'a' && c <= 'z' ? (int)c - 32 : (int)c; }
/* caixa Unicode: ASCII, Latin-1, Latin Extended-A (pares), grego, cirílico e letras de largura total */
static unsigned uni_lower(unsigned c) {
    if (c < 0x80) return (unsigned)ascii_lower(c);
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 0x20;
    if (c >= 0x100 && c <= 0x17F && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x17F) {
        if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c + 1 : c;
        if (c == 0x178) return 0xFF;
        return (c & 1) ? c : c + 1;
    }
    if (c >= 0x391 && c <= 0x3AB && c != 0x3A2) return c + 0x20;
    if (c >= 0x410 && c <= 0x42F) return c + 0x20;
    if (c >= 0x400 && c <= 0x40F) return c + 0x50;
    if (c >= 0xFF21 && c <= 0xFF3A) return c + 0x20;
    return c;
}
static unsigned uni_upper(unsigned c) {
    if (c < 0x80) return (unsigned)ascii_upper(c);
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 0x20;
    if (c == 0xFF) return 0x178;
    if (c == 0xB5) return 0x39C;
    if (c >= 0x100 && c <= 0x17F && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x17F) {
        if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c : c - 1;
        return (c & 1) ? c - 1 : c;
    }
    if (c == 0x131) return 'I';
    if (c == 0x17F) return 'S';
    if (c >= 0x3B1 && c <= 0x3CB && c != 0x3C2) return c - 0x20;
    if (c == 0x3C2) return 0x3A3;
    if (c >= 0x430 && c <= 0x44F) return c - 0x20;
    if (c >= 0x450 && c <= 0x45F) return c - 0x50;
    if (c >= 0xFF41 && c <= 0xFF5A) return c - 0x20;
    return c;
}
static int uni_space(unsigned c) {
    return c == 0x20 || (c >= 9 && c <= 13) || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) ||
           c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}
static int uni_punct(unsigned c) {
    if (c < 0x80) return (c >= 0x21 && c <= 0x2f) || (c >= 0x3a && c <= 0x40) || (c >= 0x5b && c <= 0x60) || (c >= 0x7b && c <= 0x7e);
    return (c >= 0xA1 && c <= 0xBF && c != 0xAA && c != 0xB5 && c != 0xBA && c != 0xB2 && c != 0xB3 && c != 0xB9 && c != 0xBC && c != 0xBD && c != 0xBE) ||
           c == 0xD7 || c == 0xF7 || (c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x205E) ||
           (c >= 0x3001 && c <= 0x3003) || (c >= 0x3008 && c <= 0x3011) || (c >= 0xFF01 && c <= 0xFF0F);
}
static int uni_alpha(unsigned c) {
    if (c < 0x80) return (c | 32) >= 'a' && (c | 32) <= 'z';
    if (uni_space(c) || uni_punct(c) || c < 0xA0) return 0;
    if (c >= 0x300 && c <= 0x36F) return 0;     /* marcas combinantes */
    if (c >= 0xFF10 && c <= 0xFF19) return 0;
    return c == 0xAA || c == 0xB5 || c == 0xBA || c >= 0xC0;
}
static int uni_digit(unsigned c) { return (c >= '0' && c <= '9') || (c >= 0xFF10 && c <= 0xFF19) || (c >= 0x660 && c <= 0x669); }
static int ctype_of(unsigned c, unsigned ctype, int unicode) {
    if (!unicode && c >= 0x80) return 0;
    switch (ctype) {
    case ONIGENC_CTYPE_NEWLINE: return c == 0x0a;
    case ONIGENC_CTYPE_ALPHA: return uni_alpha(c);
    case ONIGENC_CTYPE_BLANK: return c == ' ' || c == '\t' || (c >= 0x80 && uni_space(c) && c != 0x85 && c != 0x2028 && c != 0x2029);
    case ONIGENC_CTYPE_CNTRL: return c < 0x20 || c == 0x7f || (c >= 0x80 && c < 0xA0);
    case ONIGENC_CTYPE_DIGIT: return uni_digit(c);
    case ONIGENC_CTYPE_GRAPH: return c > 0x20 && c != 0x7f && !(c >= 0x80 && c < 0xA0) && !uni_space(c);
    case ONIGENC_CTYPE_LOWER: return uni_alpha(c) && uni_upper(c) != c;
    case ONIGENC_CTYPE_PRINT: return (c >= 0x20 && c != 0x7f && !(c >= 0x80 && c < 0xA0));
    case ONIGENC_CTYPE_PUNCT: return uni_punct(c);
    case ONIGENC_CTYPE_SPACE: return uni_space(c);
    case ONIGENC_CTYPE_UPPER: return uni_alpha(c) && uni_lower(c) != c;
    case ONIGENC_CTYPE_XDIGIT: return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'f');
    case ONIGENC_CTYPE_WORD: return uni_alpha(c) || uni_digit(c) || c == '_' || (c >= 0x300 && c <= 0x36F);
    case ONIGENC_CTYPE_ALNUM: return uni_alpha(c) || uni_digit(c);
    case ONIGENC_CTYPE_ASCII: return c < 0x80;
    }
    return 0;
}
static int ascii_ctype(OnigCodePoint c, OnigCtype t, const OnigEncodingType *enc) { (void)enc; return ctype_of(c, t, 0); }
static int latin_ctype(OnigCodePoint c, OnigCtype t, const OnigEncodingType *enc) { (void)enc; return c < 0x100 && ctype_of(c, t, 1); }
static int uni_ctype(OnigCodePoint c, OnigCtype t, const OnigEncodingType *enc) { (void)enc; return ctype_of(c, t, 1); }
static int no_ranges(OnigCtype t, OnigCodePoint *sb, const OnigCodePoint *r[], const OnigEncodingType *enc) { (void)t; (void)sb; (void)r; (void)enc; return -2; /* ONIG_NO_SUPPORT_CONFIG */ }
static int prop_ctype(const OnigEncodingType *enc, const OnigUChar *p, const OnigUChar *e) {
    (void)enc;
    static const char *const names[] = {"newline", "alpha", "blank", "cntrl", "digit", "graph", "lower", "print", "punct",
                                        "space", "upper", "xdigit", "word", "alnum", "ascii"};
    long n = e - p;
    for (int i = 0; i < 15; i++) {
        long l = (long)strlen(names[i]);
        if (l != n) continue;
        int ok = 1;
        for (long k = 0; k < l; k++) if (ascii_lower(p[k]) != names[i][k]) { ok = 0; break; }
        if (ok) return i;
    }
    return -223;   /* ONIGERR_INVALID_CHAR_PROPERTY_NAME */
}
static int fold_ascii(OnigCaseFoldType f, const OnigUChar **pp, const OnigUChar *e, OnigUChar *to, const OnigEncodingType *enc) {
    (void)f; (void)e; (void)enc;
    *to = (OnigUChar)ascii_lower(**pp);
    (*pp)++;
    return 1;
}
static int fold_latin(OnigCaseFoldType f, const OnigUChar **pp, const OnigUChar *e, OnigUChar *to, const OnigEncodingType *enc) {
    (void)f; (void)e; (void)enc;
    unsigned c = **pp;
    (*pp)++;
    if (c == 0xDF) { to[0] = 's'; to[1] = 's'; return 2; }
    *to = (OnigUChar)uni_lower(c);
    return 1;
}
static int all_fold_none(OnigCaseFoldType f, OnigApplyAllCaseFoldFunc fn, void *arg, const OnigEncodingType *enc) {
    (void)enc; (void)f;
    for (OnigCodePoint c = 'A'; c <= 'Z'; c++) {
        OnigCodePoint l = c + 32;
        int r = fn(c, &l, 1, arg);
        if (r) return r;
        r = fn(l, &c, 1, arg);
        if (r) return r;
    }
    return 0;
}
static int fold_codes_ascii(OnigCaseFoldType f, const OnigUChar *p, const OnigUChar *e, OnigCaseFoldCodeItem it[], const OnigEncodingType *enc) {
    (void)f; (void)e; (void)enc;
    unsigned c = *p;
    if ((c | 32) >= 'a' && (c | 32) <= 'z') {
        it[0].byte_len = 1;
        it[0].code_len = 1;
        it[0].code[0] = c ^ 32;
        return 1;
    }
    return 0;
}
static int casemap_generic(OnigCaseFoldType *flagp, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, OnigUChar *to_end, const OnigEncodingType *enc);

/* UTF-8 */
static int u8_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    if (p >= e) return -2;
    int n;
    rb13_utf8_decode(p, e, &n);
    if (n > 0) return n;
    if (n == 0) {
        /* sequência começada mas incompleta: diz quantos bytes faltam (negativo, como o ONIGENC_CONSTRUCT_MBCLEN_NEEDMORE) */
        unsigned c = *p;
        int want = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        return -1 - (want - (int)(e - p));
    }
    return -1;
}
unsigned rb13_utf8_decode(const unsigned char *p, const unsigned char *e, int *len) {
    unsigned c = p[0];
    if (c < 0x80) { *len = 1; return c; }
    int n;
    unsigned cp, min;
    if (c >= 0xC2 && c <= 0xDF) { n = 2; cp = c & 0x1f; min = 0x80; }
    else if (c >= 0xE0 && c <= 0xEF) { n = 3; cp = c & 0x0f; min = 0x800; }
    else if (c >= 0xF0 && c <= 0xF4) { n = 4; cp = c & 0x07; min = 0x10000; }
    else { *len = -1; return 0xFFFD; }
    for (int i = 1; i < n; i++) {
        if (p + i >= e) { *len = 0; return 0xFFFD; }
        if ((p[i] & 0xc0) != 0x80) { *len = -1; return 0xFFFD; }
        cp = (cp << 6) | (p[i] & 0x3f);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) { *len = -1; return 0xFFFD; }
    *len = n;
    return cp;
}
int rb13_utf8_encode(unsigned c, char *b) {
    if (c < 0x80) { b[0] = (char)c; return 1; }
    if (c < 0x800) { b[0] = (char)(0xC0 | (c >> 6)); b[1] = (char)(0x80 | (c & 0x3f)); return 2; }
    if (c < 0x10000) { b[0] = (char)(0xE0 | (c >> 12)); b[1] = (char)(0x80 | ((c >> 6) & 0x3f)); b[2] = (char)(0x80 | (c & 0x3f)); return 3; }
    b[0] = (char)(0xF0 | (c >> 18)); b[1] = (char)(0x80 | ((c >> 12) & 0x3f)); b[2] = (char)(0x80 | ((c >> 6) & 0x3f)); b[3] = (char)(0x80 | (c & 0x3f));
    return 4;
}
static OnigCodePoint u8_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    int n;
    unsigned c = rb13_utf8_decode(p, e, &n);
    return n > 0 ? c : *p;
}
static int u8_codelen(OnigCodePoint c, const OnigEncodingType *enc) {
    (void)enc;
    if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return -400;   /* ONIGERR_INVALID_CODE_POINT_VALUE */
    return c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
}
static int u8_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; return rb13_utf8_encode(c, (char *)b); }
static OnigUChar *u8_left(const OnigUChar *s, const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)e; (void)enc;
    while (p > s && (*p & 0xc0) == 0x80 && p - s > 0) {
        const OnigUChar *q = p;
        int k = 0;
        while (q > s && (*q & 0xc0) == 0x80 && k < 3) { q--; k++; }
        int n;
        rb13_utf8_decode(q, e, &n);
        if (n > k) return (OnigUChar *)q;
        break;
    }
    return (OnigUChar *)p;
}
static int fold_utf8(OnigCaseFoldType f, const OnigUChar **pp, const OnigUChar *e, OnigUChar *to, const OnigEncodingType *enc) {
    (void)f; (void)enc;
    int n;
    unsigned c = rb13_utf8_decode(*pp, e, &n);
    if (n <= 0) { *to = **pp; (*pp)++; return 1; }
    *pp += n;
    if (c == 0xDF) { to[0] = 's'; to[1] = 's'; return 2; }
    return rb13_utf8_encode(uni_lower(c), (char *)to);
}
static int fold_codes_utf8(OnigCaseFoldType f, const OnigUChar *p, const OnigUChar *e, OnigCaseFoldCodeItem it[], const OnigEncodingType *enc) {
    (void)f; (void)enc;
    int n;
    unsigned c = rb13_utf8_decode(p, e, &n);
    if (n <= 0) return 0;
    unsigned o = uni_lower(c) != c ? uni_lower(c) : uni_upper(c);
    if (o == c) return 0;
    it[0].byte_len = n;
    it[0].code_len = 1;
    it[0].code[0] = o;
    return 1;
}
/* UTF-16 / UTF-32 */
static int be16(const OnigUChar *p) { return (p[0] << 8) | p[1]; }
static int le16(const OnigUChar *p) { return (p[1] << 8) | p[0]; }
static int u16_len_g(const OnigUChar *p, const OnigUChar *e, int be) {
    if (e - p < 2) return -1 - (2 - (int)(e - p));
    int w = be ? be16(p) : le16(p);
    if (w >= 0xD800 && w <= 0xDBFF) {
        if (e - p < 4) return -1 - (4 - (int)(e - p));
        int w2 = be ? be16(p + 2) : le16(p + 2);
        return (w2 >= 0xDC00 && w2 <= 0xDFFF) ? 4 : -1;
    }
    if (w >= 0xDC00 && w <= 0xDFFF) return -1;
    return 2;
}
static int u16be_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return u16_len_g(p, e, 1); }
static int u16le_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return u16_len_g(p, e, 0); }
static OnigCodePoint u16_code_g(const OnigUChar *p, const OnigUChar *e, int be) {
    int w = be ? be16(p) : le16(p);
    if (w >= 0xD800 && w <= 0xDBFF && e - p >= 4) {
        int w2 = be ? be16(p + 2) : le16(p + 2);
        return (OnigCodePoint)(0x10000 + ((w - 0xD800) << 10) + (w2 - 0xDC00));
    }
    return (OnigCodePoint)w;
}
static OnigCodePoint u16be_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return u16_code_g(p, e, 1); }
static OnigCodePoint u16le_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return u16_code_g(p, e, 0); }
static int u16_codelen(OnigCodePoint c, const OnigEncodingType *enc) { (void)enc; return c > 0x10FFFF ? -400 : c >= 0x10000 ? 4 : 2; }
static int u16_tombc_g(OnigCodePoint c, OnigUChar *b, int be) {
    if (c >= 0x10000) {
        unsigned hi = 0xD800 + ((c - 0x10000) >> 10), lo = 0xDC00 + ((c - 0x10000) & 0x3ff);
        if (be) { b[0] = (OnigUChar)(hi >> 8); b[1] = (OnigUChar)hi; b[2] = (OnigUChar)(lo >> 8); b[3] = (OnigUChar)lo; }
        else { b[1] = (OnigUChar)(hi >> 8); b[0] = (OnigUChar)hi; b[3] = (OnigUChar)(lo >> 8); b[2] = (OnigUChar)lo; }
        return 4;
    }
    if (be) { b[0] = (OnigUChar)(c >> 8); b[1] = (OnigUChar)c; }
    else { b[1] = (OnigUChar)(c >> 8); b[0] = (OnigUChar)c; }
    return 2;
}
static int u16be_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; return u16_tombc_g(c, b, 1); }
static int u16le_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; return u16_tombc_g(c, b, 0); }
static int u16be_nl(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return e - p >= 2 && p[0] == 0 && p[1] == 0x0a; }
static int u16le_nl(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return e - p >= 2 && p[1] == 0 && p[0] == 0x0a; }
static OnigUChar *u16_left(const OnigUChar *s, const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)e;
    int be = enc->ruby_encoding_index == ENCI_UTF16BE;
    if ((p - s) & 1) p--;
    if (p - s >= 2) {
        int w = be ? be16(p) : le16(p);
        if (w >= 0xDC00 && w <= 0xDFFF) {
            int w0 = be ? be16(p - 2) : le16(p - 2);
            if (w0 >= 0xD800 && w0 <= 0xDBFF) p -= 2;
        }
    }
    return (OnigUChar *)p;
}
static int u32_len_g(const OnigUChar *p, const OnigUChar *e) { return e - p >= 4 ? 4 : -1 - (4 - (int)(e - p)); }
static int u32be_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    int n = u32_len_g(p, e);
    if (n == 4) { unsigned c = ((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return -1; }
    return n;
}
static int u32le_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    int n = u32_len_g(p, e);
    if (n == 4) { unsigned c = ((unsigned)p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0]; if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return -1; }
    return n;
}
static OnigCodePoint u32be_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)e; (void)enc; return ((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static OnigCodePoint u32le_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)e; (void)enc; return ((unsigned)p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0]; }
static int u32_codelen(OnigCodePoint c, const OnigEncodingType *enc) { (void)enc; (void)c; return 4; }
static int u32be_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; b[0] = (OnigUChar)(c >> 24); b[1] = (OnigUChar)(c >> 16); b[2] = (OnigUChar)(c >> 8); b[3] = (OnigUChar)c; return 4; }
static int u32le_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) { (void)enc; b[3] = (OnigUChar)(c >> 24); b[2] = (OnigUChar)(c >> 16); b[1] = (OnigUChar)(c >> 8); b[0] = (OnigUChar)c; return 4; }
static int u32be_nl(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return e - p >= 4 && !p[0] && !p[1] && !p[2] && p[3] == 0x0a; }
static int u32le_nl(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)enc; return e - p >= 4 && p[0] == 0x0a && !p[1] && !p[2] && !p[3]; }
static OnigUChar *u32_left(const OnigUChar *s, const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) { (void)e; (void)enc; return (OnigUChar *)(p - ((p - s) & 3)); }
static int fold_wide(OnigCaseFoldType f, const OnigUChar **pp, const OnigUChar *e, OnigUChar *to, const OnigEncodingType *enc) {
    (void)f;
    int n = enc->precise_mbc_enc_len(*pp, e, enc);
    if (n <= 0) n = 1;
    OnigCodePoint c = enc->mbc_to_code(*pp, e, enc);
    *pp += n;
    return enc->code_to_mbc(uni_lower(c), to, enc);
}
/* EUC-JP e Windows-31J: só o comprimento dos caracteres e o código como os bytes juntos (não há tabela para Unicode) */
static int eucjp_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    if (p >= e) return -2;
    unsigned c = *p;
    int n = c < 0x80 ? 1 : c == 0x8F ? 3 : (c >= 0xA1 && c <= 0xFE) || c == 0x8E ? 2 : -1;
    if (n < 0) return -1;
    if (e - p < n) return -1 - (n - (int)(e - p));
    for (int i = 1; i < n; i++) if (p[i] < 0xA1 || p[i] > 0xFE) { if (!(c == 0x8E && p[1] >= 0xA1 && p[1] <= 0xDF)) return -1; }
    return n;
}
static int sjis_len(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    (void)enc;
    if (p >= e) return -2;
    unsigned c = *p;
    if (c < 0x80 || (c >= 0xA1 && c <= 0xDF)) return 1;
    if ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC)) {
        if (e - p < 2) return -2;
        unsigned d = p[1];
        return (d >= 0x40 && d <= 0xFC && d != 0x7F) ? 2 : -1;
    }
    return -1;
}
static OnigCodePoint mb_code(const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    int n = enc->precise_mbc_enc_len(p, e, enc);
    if (n <= 0) n = 1;
    OnigCodePoint c = 0;
    for (int i = 0; i < n; i++) c = (c << 8) | p[i];
    return c;
}
static int mb_codelen(OnigCodePoint c, const OnigEncodingType *enc) { (void)enc; return c < 0x100 ? 1 : c < 0x10000 ? 2 : 3; }
static int mb_tombc(OnigCodePoint c, OnigUChar *b, const OnigEncodingType *enc) {
    int n = mb_codelen(c, enc);
    for (int i = n - 1; i >= 0; i--) { b[i] = (OnigUChar)c; c >>= 8; }
    return n;
}
static OnigUChar *mb_left(const OnigUChar *s, const OnigUChar *p, const OnigUChar *e, const OnigEncodingType *enc) {
    const OnigUChar *q = s;
    while (q < p) {
        int n = enc->precise_mbc_enc_len(q, e, enc);
        if (n <= 0) n = 1;
        if (q + n > p) return (OnigUChar *)q;
        q += n;
    }
    return (OnigUChar *)q;
}

#define ENC_ROW(nm, lenf, mx, mn, nl, code, clen, tombc, fold, ctype, left, flags) \
    {lenf, nm, mx, mn, nl, code, clen, tombc, fold, all_fold_none, fold_codes_ascii, prop_ctype, ctype, no_ranges, left, allow_rev, casemap_generic, 0, flags}
OnigEncodingType OnigEncodingASCII = ENC_ROW("ASCII-8BIT", sb_len, 1, 1, is_nl, sb_code, sb_codelen, sb_tombc, fold_ascii, ascii_ctype, sb_left, 0);
OnigEncodingType OnigEncodingUTF_8 = {u8_len, "UTF-8", 4, 1, is_nl, u8_code, u8_codelen, u8_tombc, fold_utf8, all_fold_none, fold_codes_utf8, prop_ctype, uni_ctype, no_ranges, u8_left, allow_rev, casemap_generic, 1, ONIGENC_FLAG_UNICODE};
OnigEncoding OnigEncDefaultCharEncoding = &OnigEncodingASCII;
static OnigEncodingType enc_usascii = ENC_ROW("US-ASCII", sb_len, 1, 1, is_nl, sb_code, sb_codelen, sb_tombc, fold_ascii, ascii_ctype, sb_left, 0);
static OnigEncodingType enc_u16be = ENC_ROW("UTF-16BE", u16be_len, 4, 2, u16be_nl, u16be_code, u16_codelen, u16be_tombc, fold_wide, uni_ctype, u16_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u16le = ENC_ROW("UTF-16LE", u16le_len, 4, 2, u16le_nl, u16le_code, u16_codelen, u16le_tombc, fold_wide, uni_ctype, u16_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u32be = ENC_ROW("UTF-32BE", u32be_len, 4, 4, u32be_nl, u32be_code, u32_codelen, u32be_tombc, fold_wide, uni_ctype, u32_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u32le = ENC_ROW("UTF-32LE", u32le_len, 4, 4, u32le_nl, u32le_code, u32_codelen, u32le_tombc, fold_wide, uni_ctype, u32_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u16 = ENC_ROW("UTF-16", u16be_len, 4, 2, u16be_nl, u16be_code, u16_codelen, u16be_tombc, fold_wide, uni_ctype, u16_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u32 = ENC_ROW("UTF-32", u32be_len, 4, 4, u32be_nl, u32be_code, u32_codelen, u32be_tombc, fold_wide, uni_ctype, u32_left, ONIGENC_FLAG_UNICODE);
static OnigEncodingType enc_u8mac = {u8_len, "UTF8-MAC", 4, 1, is_nl, u8_code, u8_codelen, u8_tombc, fold_utf8, all_fold_none, fold_codes_utf8, prop_ctype, uni_ctype, no_ranges, u8_left, allow_rev, casemap_generic, 9, ONIGENC_FLAG_UNICODE};
static OnigEncodingType enc_eucjp = ENC_ROW("EUC-JP", eucjp_len, 3, 1, is_nl, mb_code, mb_codelen, mb_tombc, fold_ascii, ascii_ctype, mb_left, 0);
static OnigEncodingType enc_sjis = ENC_ROW("Windows-31J", sjis_len, 2, 1, is_nl, mb_code, mb_codelen, mb_tombc, fold_ascii, ascii_ctype, mb_left, 0);
static OnigEncodingType enc_latin1 = ENC_ROW("ISO-8859-1", sb_len, 1, 1, is_nl, sb_code, sb_codelen, sb_tombc, fold_latin, latin_ctype, sb_left, 0);
static OnigEncodingType enc_cp1252 = ENC_ROW("Windows-1252", sb_len, 1, 1, is_nl, sb_code, sb_codelen, sb_tombc, fold_latin, latin_ctype, sb_left, 0);

/* case_map: cabe o resultado em to..to_end; flags ONIGENC_CASE_UPCASE 0x2000, DOWNCASE 0x4000, TITLECASE 0x8000,
 * FOLD 0x80000, ASCII_ONLY 0x400000 (valores do Onigmo) */
#define CM_UP 0x2000
#define CM_DOWN 0x4000
#define CM_TITLE 0x8000
#define CM_FOLD 0x80000
#define CM_ASCII 0x400000
#define CM_MODIFIED 0x40000
static int casemap_generic(OnigCaseFoldType *flagp, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, OnigUChar *to_end, const OnigEncodingType *enc) {
    OnigUChar *t0 = to;
    OnigCaseFoldType fl = *flagp;
    int unicode = (enc->flags & ONIGENC_FLAG_UNICODE) && !(fl & CM_ASCII);
    int latin = (enc == &enc_latin1 || enc == &enc_cp1252) && !(fl & CM_ASCII);
    while (*pp < end && to < to_end) {
        int n = enc->precise_mbc_enc_len(*pp, end, enc);
        if (n <= 0) n = 1;
        if (to + n + 4 > to_end && to + n > to_end) break;
        OnigCodePoint c = enc->mbc_to_code(*pp, end, enc), r = c;
        int ok = unicode || c < 0x80 || (latin && c < 0x100);
        if (ok) {
            if (fl & CM_TITLE) r = uni_upper(c);
            else if ((fl & CM_UP) && (fl & CM_DOWN)) r = uni_lower(c) != c ? uni_lower(c) : uni_upper(c);
            else if (fl & CM_UP) r = uni_upper(c);
            else if (fl & (CM_DOWN | CM_FOLD)) r = uni_lower(c);
            if (!unicode && (latin ? r >= 0x100 : r >= 0x80)) r = c;
        }
        *pp += n;
        if (r != c) fl |= CM_MODIFIED;
        to += enc->code_to_mbc(r, to, enc);
        if (fl & CM_TITLE) { fl &= ~(OnigCaseFoldType)CM_TITLE; fl |= CM_DOWN; }
    }
    *flagp = fl;
    return (int)(to - t0);
}
int onigenc_ascii_only_case_map(OnigCaseFoldType *flagP, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, OnigUChar *to_end, const OnigEncodingType *enc) {
    OnigCaseFoldType fl = *flagP | CM_ASCII;
    int r = casemap_generic(&fl, pp, end, to, to_end, enc);
    *flagP = fl & ~(OnigCaseFoldType)CM_ASCII;
    return r;
}

/* ------------------------------------------------------------------ tabela e nomes */
static void add_alias(const char *name, int idx) {
    if (naliases == capaliases) {
        capaliases = capaliases ? capaliases * 2 : 32;
        aliases = realloc(aliases, sizeof *aliases * (size_t)capaliases);
    }
    aliases[naliases].name = rb13_strdup(name);
    aliases[naliases].idx = idx;
    naliases++;
}
static int ci_eq(const char *a, const char *b) {
    while (*a && *b) { if (ascii_lower((unsigned char)*a) != ascii_lower((unsigned char)*b)) return 0; a++; b++; }
    return *a == *b;
}
int rb_enc_find_index(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < rb13_nencs; i++) if (ci_eq(rb13_encs[i]->name, name)) return i;
    for (int i = 0; i < naliases; i++) if (ci_eq(aliases[i].name, name)) return aliases[i].idx;
    if (ci_eq(name, "locale") || ci_eq(name, "external") || ci_eq(name, "filesystem")) return default_ext;
    if (ci_eq(name, "internal")) return default_int;
    return -1;
}
static void enc_boot(void) {
    if (rb13_nencs) return;
    rb_encoding *base[] = {&OnigEncodingASCII, &OnigEncodingUTF_8, &enc_usascii, &enc_u16be, &enc_u16le, &enc_u32be, &enc_u32le,
                           &enc_u16, &enc_u32, &enc_u8mac, &enc_eucjp, &enc_sjis, &enc_latin1, &enc_cp1252};
    for (int i = 0; i < ENCI_NFIXO; i++) {
        rb13_encs[i] = base[i];
        base[i]->ruby_encoding_index = i;
        enc_based[i] = -1;
    }
    rb13_nencs = ENCI_NFIXO;
    enc_dummy[ENCI_UTF16] = enc_dummy[ENCI_UTF32] = 1;
    add_alias("BINARY", ENCI_ASCII8BIT);
    add_alias("CP65001", ENCI_UTF8);
    add_alias("ASCII", ENCI_USASCII);
    add_alias("ANSI_X3.4-1968", ENCI_USASCII);
    add_alias("646", ENCI_USASCII);
    add_alias("UCS-2BE", ENCI_UTF16BE);
    add_alias("UCS-4BE", ENCI_UTF32BE);
    add_alias("UCS-4LE", ENCI_UTF32LE);
    add_alias("UTF-8-MAC", ENCI_UTF8MAC);
    add_alias("UTF-8-HFS", ENCI_UTF8MAC);
    add_alias("eucJP", ENCI_EUCJP);
    add_alias("CP932", ENCI_WIN31J);
    add_alias("csWindows31J", ENCI_WIN31J);
    add_alias("SJIS", ENCI_WIN31J);
    add_alias("PCK", ENCI_WIN31J);
    add_alias("ISO8859-1", ENCI_ISO8859_1);
    add_alias("CP1252", ENCI_WIN1252);
}
rb_encoding *rb_enc_from_index(int idx) {
    enc_boot();
    return idx >= 0 && idx < rb13_nencs ? rb13_encs[idx] : NULL;
}
int rb_enc_to_index(rb_encoding *enc) { return enc ? enc->ruby_encoding_index : 0; }
rb_encoding *rb_enc_find(const char *name) { return rb_enc_from_index(rb_enc_find_index(name)); }
rb_encoding *rb_utf8_encoding(void) { enc_boot(); return &OnigEncodingUTF_8; }
rb_encoding *rb_usascii_encoding(void) { enc_boot(); return &enc_usascii; }
rb_encoding *rb_ascii8bit_encoding(void) { enc_boot(); return &OnigEncodingASCII; }
int rb_utf8_encindex(void) { return ENCI_UTF8; }
int rb_usascii_encindex(void) { return ENCI_USASCII; }
int rb_ascii8bit_encindex(void) { return ENCI_ASCII8BIT; }
/* o locale e o sistema de arquivos do mOS são UTF-8, como no macOS com LANG=*.UTF-8 */
int rb_locale_encindex(void) { return ENCI_UTF8; }
rb_encoding *rb_locale_encoding(void) { return rb_utf8_encoding(); }
int rb_filesystem_encindex(void) { return ENCI_UTF8; }
rb_encoding *rb_filesystem_encoding(void) { return rb_utf8_encoding(); }
VALUE rb_locale_charmap(VALUE klass) { (void)klass; return RB13_STR("UTF-8"); }
rb_encoding *rb_default_external_encoding(void) { return rb_enc_from_index(default_ext); }
rb_encoding *rb_default_internal_encoding(void) { return default_int < 0 ? NULL : rb_enc_from_index(default_int); }
VALUE rb_enc_default_external(void) { return rb_enc_from_encoding(rb_default_external_encoding()); }
VALUE rb_enc_default_internal(void) { return default_int < 0 ? Qnil : rb_enc_from_encoding(rb_default_internal_encoding()); }
void rb_enc_set_default_external(VALUE e) {
    if (NIL_P(e)) rb_raise(rb_eArgError, "default external can not be nil");
    default_ext = rb_enc_to_index(rb_to_encoding(e));
}
void rb_enc_set_default_internal(VALUE e) { default_int = NIL_P(e) ? -1 : rb_enc_to_index(rb_to_encoding(e)); }
int rb13_enc_ascii_compat(int idx) {
    rb_encoding *e = rb_enc_from_index(idx);
    return e && e->min_enc_len == 1 && !enc_dummy[idx];
}
int rb_enc_dummy_p(rb_encoding *enc) { return enc && enc_dummy[enc->ruby_encoding_index]; }
int rb_enc_unicode_p(rb_encoding *enc) { return enc && (enc->flags & ONIGENC_FLAG_UNICODE); }
int rb_enc_alias(const char *alias, const char *orig) {
    int i = rb_enc_find_index(orig);
    if (i < 0) return -1;
    if (rb_enc_find_index(alias) >= 0) return -1;
    add_alias(alias, i);
    return i;
}
static int enc_new_from(const char *name, rb_encoding *base, int dummy) {
    enc_boot();
    if (rb_enc_find_index(name) >= 0) rb_raise(rb_eArgError, "encoding %s is already registered", name);
    if (rb13_nencs >= RB13_MAX_ENC) rb_raise(rb_eEncodingError, "too many encoding (> %d)", RB13_MAX_ENC);
    rb_encoding *e = malloc(sizeof *e);
    *e = *base;
    e->name = rb13_strdup(name);
    int idx = rb13_nencs++;
    e->ruby_encoding_index = idx;
    rb13_encs[idx] = e;
    enc_dummy[idx] = dummy;
    enc_based[idx] = base->ruby_encoding_index;
    return idx;
}
int rb_enc_replicate(const char *name, rb_encoding *enc) { return enc_new_from(name, enc, enc_dummy[enc->ruby_encoding_index]); }
int rb_define_dummy_encoding(const char *name) { return enc_new_from(name, &OnigEncodingASCII, 1); }

/* encoding de objetos */
static int enc_capable(VALUE o) {
    if (SPECIAL_CONST_P(o)) return SYMBOL_P(o);
    int t = BUILTIN_TYPE(o);
    return t == T_STRING || t == T_REGEXP || t == T_SYMBOL || (t == T_DATA && rb13_class_of(o) == rb_cEncoding) ||
           t == T_FILE;
}
int rb_enc_capable(VALUE o) { return enc_capable(o); }
int rb13_enc_idx_of(VALUE o) {
    if (SYMBOL_P(o)) return rb13_enc_idx_of(rb_sym2str(o));
    if (SPECIAL_CONST_P(o)) return -1;
    int t = BUILTIN_TYPE(o);
    if (t == T_STRING || t == T_REGEXP) return (int)((RBASIC(o)->flags & ENC_MASK) >> ENC_SHIFT);
    if (t == T_DATA && rb13_class_of(o) == rb_cEncoding) return (int)(intptr_t)DATA_PTR(o);
    if (t == T_FILE && RFILE(o)->fptr && RFILE(o)->fptr->encs.enc) return RFILE(o)->fptr->encs.enc->ruby_encoding_index;
    if (t == T_FILE) return default_ext;
    return -1;
}
int rb_enc_get_index(VALUE o) { return rb13_enc_idx_of(o); }
void rb13_enc_set_idx(VALUE o, int idx) {
    RBASIC(o)->flags = (RBASIC(o)->flags & ~ENC_MASK) | ((VALUE)idx << ENC_SHIFT);
    if (BUILTIN_TYPE(o) == T_STRING) RBASIC(o)->flags &= ~CR_MASK;
}
void rb_enc_set_index(VALUE o, int idx) {
    if (!enc_capable(o) || SPECIAL_CONST_P(o)) rb_raise(rb_eArgError, "cannot set encoding on non-encoding capable object");
    if (idx < 0 || idx >= rb13_nencs) rb_raise(rb_eArgError, "invalid encoding index %d", idx);
    rb13_enc_set_idx(o, idx);
}
VALUE rb_enc_associate_index(VALUE o, int idx) {
    rb_check_frozen(o);
    if (rb13_enc_idx_of(o) == idx) return o;
    rb_enc_set_index(o, idx);
    return o;
}
VALUE rb_enc_associate(VALUE o, rb_encoding *enc) { return rb_enc_associate_index(o, rb_enc_to_index(enc)); }
rb_encoding *rb_enc_get(VALUE o) {
    int i = rb13_enc_idx_of(o);
    return i < 0 ? NULL : rb_enc_from_index(i);
}
void rb_enc_copy(VALUE dst, VALUE src) { rb_enc_associate_index(dst, rb13_enc_idx_of(src)); }
VALUE rb_obj_encoding(VALUE o) {
    rb_encoding *e = rb_enc_get(o);
    if (!e) rb_raise(rb_eTypeError, "unknown encoding");
    return rb_enc_from_encoding(e);
}

/* ------------------------------------------------------------------ medidas */
int rb13_mbclen(const char *p, const char *e, rb_encoding *enc) {
    if (p >= e) return 1;
    int n = enc->precise_mbc_enc_len((const OnigUChar *)p, (const OnigUChar *)e, enc);
    if (n > 0 && n <= e - p) return n;
    int m = enc->min_enc_len;
    return m <= e - p ? m : (int)(e - p);
}
int rb_enc_mbclen(const char *p, const char *e, rb_encoding *enc) { return rb13_mbclen(p, e, enc); }
int rb_enc_fast_mbclen(const char *p, const char *e, rb_encoding *enc) { return rb13_mbclen(p, e, enc); }
int rb_enc_precise_mbclen(const char *p, const char *e, rb_encoding *enc) {
    if (p >= e) return -1 - 1;   /* ONIGENC_CONSTRUCT_MBCLEN_NEEDMORE(1) */
    return enc->precise_mbc_enc_len((const OnigUChar *)p, (const OnigUChar *)e, enc);
}
int rb_enc_ascget(const char *p, const char *e, int *len, rb_encoding *enc) {
    if (p >= e) return -1;
    if (rb13_enc_ascii_compat(enc->ruby_encoding_index)) {
        unsigned c = (unsigned char)*p;
        if (c >= 0x80) return -1;
        if (len) *len = 1;
        return (int)c;
    }
    int n = rb_enc_precise_mbclen(p, e, enc);
    if (n <= 0) return -1;
    unsigned c = enc->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)e, enc);
    if (c >= 0x80) return -1;
    if (len) *len = n;
    return (int)c;
}
unsigned int rb_enc_codepoint_len(const char *p, const char *e, int *len_p, rb_encoding *enc) {
    if (e <= p) rb_raise(rb_eArgError, "empty string");
    int n = rb_enc_precise_mbclen(p, e, enc);
    if (n <= 0) rb_raise(rb_eArgError, "invalid byte sequence in %s", enc->name);
    if (len_p) *len_p = n;
    return enc->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)e, enc);
}
unsigned int rb_enc_codepoint(const char *p, const char *e, rb_encoding *enc) { return rb_enc_codepoint_len(p, e, NULL, enc); }
int rb_enc_codelen(int c, rb_encoding *enc) {
    int n = enc->code_to_mbclen((OnigCodePoint)c, enc);
    if (n <= 0) rb_raise(rb_eArgError, "invalid codepoint 0x%x in %s", (unsigned)c, enc->name);
    return n;
}
int rb_enc_code_to_mbclen(int c, rb_encoding *enc) {
    int n = enc->code_to_mbclen((OnigCodePoint)c, enc);
    return n > 0 ? n : 0;
}
int rb_enc_toupper(int c, rb_encoding *enc) { (void)enc; return c < 0x80 ? ascii_upper((unsigned)c) : c; }
int rb_enc_tolower(int c, rb_encoding *enc) { (void)enc; return c < 0x80 ? ascii_lower((unsigned)c) : c; }
long rb13_strlen_chars(const char *p, const char *e, rb_encoding *enc) {
    if (enc->max_enc_len == 1) return e - p;
    long n = 0;
    if (enc == &OnigEncodingUTF_8 || enc == &enc_u8mac) {
        while (p < e) {
            unsigned char c = (unsigned char)*p;
            if (c < 0x80) { p++; n++; continue; }
            p += rb13_mbclen(p, e, enc);
            n++;
        }
        return n;
    }
    while (p < e) { p += rb13_mbclen(p, e, enc); n++; }
    return n;
}
long rb_enc_strlen(const char *p, const char *e, rb_encoding *enc) { return rb13_strlen_chars(p, e, enc); }
char *rb_enc_nth(const char *p, const char *e, long nth, rb_encoding *enc) {
    if (enc->max_enc_len == 1) p += nth;
    else if (enc->max_enc_len == enc->min_enc_len) p += nth * enc->max_enc_len;
    else for (; p < e && nth > 0; nth--) p += rb13_mbclen(p, e, enc);
    return (char *)(p > e ? e : p);
}
VALUE rb_enc_uint_chr(unsigned int code, rb_encoding *enc) {
    int n = enc->code_to_mbclen(code, enc);
    if (n <= 0) rb_raise(rb_eRangeError, "%u out of char range", code);
    if (enc->max_enc_len == 1 && code > 0xff) rb_raise(rb_eRangeError, "%u out of char range", code);
    if (enc == &enc_usascii && code > 0x7f) rb_raise(rb_eRangeError, "%u out of char range", code);
    char buf[8];
    int m = enc->code_to_mbc(code, (OnigUChar *)buf, enc);
    if (rb_enc_precise_mbclen(buf, buf + m, enc) != m) rb_raise(rb_eRangeError, "invalid codepoint 0x%X in %s", code, enc->name);
    return rb_enc_str_new(buf, m, enc);
}
int rb_enc_str_coderange(VALUE s);
int rb_enc_str_asciionly_p(VALUE s) { return rb13_str_asciionly(s); }
/* coderange: 0 desconhecido, CR_7BIT, CR_VALID, CR_7BIT|CR_VALID quebrado (valores do ruby/encoding.h) */
static int scan_cr(const char *p, const char *e, rb_encoding *enc) {
    int ascii = 1;
    if (rb13_enc_ascii_compat(enc->ruby_encoding_index)) {
        const char *q = p;
        while (q < e && !((unsigned char)*q & 0x80)) q++;
        if (q == e) return ENC_CODERANGE_7BIT;
        if (enc == &OnigEncodingASCII) return ENC_CODERANGE_VALID;
        p = q;
        ascii = 0;
    }
    while (p < e) {
        int n = rb_enc_precise_mbclen(p, e, enc);
        if (n <= 0) return ENC_CODERANGE_BROKEN;
        if (ascii && enc->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)e, enc) >= 0x80) ascii = 0;
        p += n;
    }
    if (ascii && rb13_enc_ascii_compat(enc->ruby_encoding_index)) return ENC_CODERANGE_7BIT;
    return ENC_CODERANGE_VALID;
}
int rb_enc_str_coderange(VALUE s) {
    int cr = (int)(RBASIC(s)->flags & CR_MASK);
    if (cr) return cr;
    rb_encoding *enc = rb_enc_get(s);
    cr = scan_cr(RSTRING_PTR(s), RSTRING_END(s), enc);
    RBASIC(s)->flags |= (VALUE)cr;
    return cr;
}
long rb_str_coderange_scan_restartable(const char *s, const char *e, rb_encoding *enc, int *cr) {
    const char *p = s;
    int c = ENC_CODERANGE_7BIT;
    while (p < e) {
        int n = rb_enc_precise_mbclen(p, e, enc);
        if (n < -1) { *cr = c; return p - s; }   /* incompleto: pára antes */
        if (n <= 0) { *cr = ENC_CODERANGE_BROKEN; return e - s; }
        if (enc->mbc_to_code((const OnigUChar *)p, (const OnigUChar *)e, enc) >= 0x80 || !rb13_enc_ascii_compat(enc->ruby_encoding_index))
            c = ENC_CODERANGE_VALID;
        p += n;
    }
    *cr = c;
    return e - s;
}
int rb13_str_asciionly(VALUE s) { return rb_enc_str_coderange(s) == ENC_CODERANGE_7BIT; }

/* compatibilidade */
static rb_encoding *enc_compat(VALUE a, VALUE b) {
    int ia = rb13_enc_idx_of(a), ib = rb13_enc_idx_of(b);
    if (ia < 0 || ib < 0) return NULL;
    if (ia == ib) return rb_enc_from_index(ia);
    rb_encoding *ea = rb_enc_from_index(ia), *eb = rb_enc_from_index(ib);
    int sa = STRING_P(a), sb = STRING_P(b);
    if (sb && RSTRING_LEN(b) == 0) return ea;
    if (sa && RSTRING_LEN(a) == 0) return rb13_enc_ascii_compat(ia) && sb && rb13_str_asciionly(b) ? ea : eb;
    if (!rb13_enc_ascii_compat(ia) || !rb13_enc_ascii_compat(ib)) return NULL;
    if (!sb && rb13_enc_idx_of(b) == ENCI_USASCII) return ea;
    if (!sa && rb13_enc_idx_of(a) == ENCI_USASCII) return eb;
    if (!sa) { VALUE t = a; a = b; b = t; rb_encoding *te = ea; ea = eb; eb = te; sa = sb; sb = 0; }
    if (sa) {
        int cra = rb13_str_asciionly(a);
        if (sb) {
            int crb = rb13_str_asciionly(b);
            if (crb) return ea;
            if (cra) return eb;
            return NULL;
        }
        if (cra) return eb;
    }
    return NULL;
}
rb_encoding *rb_enc_compatible(VALUE a, VALUE b) { return enc_compat(a, b); }
rb_encoding *rb_enc_check(VALUE a, VALUE b) {
    rb_encoding *e = enc_compat(a, b);
    if (!e) rb_raise(rb_eEncCompatError, "incompatible character encodings: %s and %s", rb_enc_get(a)->name, rb_enc_get(b)->name);
    return e;
}
void rb_must_asciicompat(VALUE s) {
    rb_encoding *e = rb_enc_get(s);
    if (!e) rb_raise(rb_eTypeError, "no encoding given");
    if (!rb13_enc_ascii_compat(e->ruby_encoding_index)) rb_raise(rb_eEncCompatError, "ASCII incompatible encoding: %s", e->name);
}

/* ------------------------------------------------------------------ objetos Encoding */
static void enc_mark(void *p) { (void)p; }
VALUE rb_enc_from_encoding(rb_encoding *enc) {
    if (!enc) return Qnil;
    int i = enc->ruby_encoding_index;
    if (!enc_objs[i]) {
        VALUE o = rb13_newobj(rb_cEncoding, T_DATA);
        RDATA(o)->dmark = enc_mark;
        RDATA(o)->dfree = NULL;
        RDATA(o)->data = (void *)(intptr_t)i;
        RBASIC(o)->flags |= FL_FREEZE;
        enc_objs[i] = o;
        rb_gc_register_address(&enc_objs[i]);
    }
    return enc_objs[i];
}
static int enc_check_obj(VALUE v) {
    if (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_DATA && rb13_class_of(v) == rb_cEncoding) return (int)(intptr_t)DATA_PTR(v);
    return -1;
}
int rb_to_encoding_index(VALUE v) {
    int i = enc_check_obj(v);
    if (i >= 0) return i;
    VALUE s = rb_check_string_type(v);
    if (NIL_P(s)) return -1;
    return rb_enc_find_index(RSTRING_PTR(rb13_str_cstr(s)));
}
rb_encoding *rb_find_encoding(VALUE v) {
    int i = rb_to_encoding_index(v);
    return i < 0 ? NULL : rb_enc_from_index(i);
}
rb_encoding *rb_to_encoding(VALUE v) {
    int i = enc_check_obj(v);
    if (i >= 0) return rb_enc_from_index(i);
    VALUE s = rb_str_to_str(v);
    i = rb_enc_find_index(RSTRING_PTR(rb13_str_cstr(s)));
    if (i < 0) rb_raise(rb_eArgError, "unknown encoding name - %s", RSTRING_PTR(s));
    return rb_enc_from_index(i);
}
void rb_enc_raise(rb_encoding *enc, VALUE klass, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    rb_enc_associate(m, enc);
    rb_exc_raise(rb_exc_new_str(klass, m));
}
static VALUE enc_name(VALUE e) { return rb_usascii_str_new_cstr(rb_enc_from_index(enc_check_obj(e))->name); }
static VALUE enc_inspect(VALUE e) {
    int i = enc_check_obj(e);
    rb_encoding *enc = rb_enc_from_index(i);
    VALUE s = rb_sprintf("#<Encoding:%s%s%s>", enc->name, i == ENCI_ASCII8BIT ? " (BINARY)" : "", enc_dummy[i] ? " (dummy)" : "");
    if (i == ENCI_ASCII8BIT) { s = RB13_STR("#<Encoding:BINARY (ASCII-8BIT)>"); }
    return s;
}
static VALUE enc_names(VALUE e) {
    int i = enc_check_obj(e);
    VALUE a = rb_ary_new();
    rb_ary_push(a, enc_name(e));
    for (int k = 0; k < naliases; k++) if (aliases[k].idx == i) rb_ary_push(a, rb_usascii_str_new_cstr(aliases[k].name));
    if (i == default_ext) { rb_ary_push(a, RB13_STR("locale")); rb_ary_push(a, RB13_STR("external")); rb_ary_push(a, RB13_STR("filesystem")); }
    return a;
}
static VALUE enc_dummy_m(VALUE e) { return RB_BOOL(enc_dummy[enc_check_obj(e)]); }
static VALUE enc_ascii_compat_m(VALUE e) { return RB_BOOL(rb13_enc_ascii_compat(enc_check_obj(e))); }
static VALUE enc_s_list(VALUE k) {
    (void)k;
    VALUE a = rb_ary_new();
    for (int i = 0; i < rb13_nencs; i++) rb_ary_push(a, rb_enc_from_encoding(rb13_encs[i]));
    return a;
}
static VALUE enc_s_name_list(VALUE k) {
    (void)k;
    VALUE a = rb_ary_new();
    for (int i = 0; i < rb13_nencs; i++) rb_ary_push(a, rb_usascii_str_new_cstr(rb13_encs[i]->name));
    for (int i = 0; i < naliases; i++) rb_ary_push(a, rb_usascii_str_new_cstr(aliases[i].name));
    rb_ary_push(a, RB13_STR("locale"));
    rb_ary_push(a, RB13_STR("external"));
    rb_ary_push(a, RB13_STR("filesystem"));
    return a;
}
static VALUE enc_s_aliases(VALUE k) {
    (void)k;
    VALUE h = rb_hash_new();
    for (int i = 0; i < naliases; i++) rb_hash_aset(h, rb_usascii_str_new_cstr(aliases[i].name), rb_usascii_str_new_cstr(rb13_encs[aliases[i].idx]->name));
    rb_hash_aset(h, RB13_STR("locale"), rb_usascii_str_new_cstr(rb13_encs[default_ext]->name));
    rb_hash_aset(h, RB13_STR("external"), rb_usascii_str_new_cstr(rb13_encs[default_ext]->name));
    rb_hash_aset(h, RB13_STR("filesystem"), rb_usascii_str_new_cstr(rb13_encs[default_ext]->name));
    return h;
}
static VALUE enc_s_find(VALUE k, VALUE name) {
    (void)k;
    if (enc_check_obj(name) >= 0) return name;
    VALUE s = rb_str_to_str(name);
    const char *n = RSTRING_PTR(rb13_str_cstr(s));
    if (ci_eq(n, "internal") && default_int < 0) return Qnil;
    int i = rb_enc_find_index(n);
    if (i < 0) rb_raise(rb_eArgError, "unknown encoding name - %s", n);
    return rb_enc_from_encoding(rb_enc_from_index(i));
}
static VALUE enc_s_compatible(VALUE k, VALUE a, VALUE b) {
    (void)k;
    rb_encoding *e = enc_compat(a, b);
    return e ? rb_enc_from_encoding(e) : Qnil;
}
static VALUE enc_s_get_ext(VALUE k) { (void)k; return rb_enc_default_external(); }
static VALUE enc_s_get_int(VALUE k) { (void)k; return rb_enc_default_internal(); }
static VALUE enc_s_set_ext(VALUE k, VALUE e) { (void)k; rb_warning("setting Encoding.default_external"); rb_enc_set_default_external(e); return e; }
static VALUE enc_s_set_int(VALUE k, VALUE e) { (void)k; rb_warning("setting Encoding.default_internal"); rb_enc_set_default_internal(e); return e; }
static VALUE enc_s_locale_charmap(VALUE k) { return rb_locale_charmap(k); }
static VALUE enc_replicate_m(VALUE e, VALUE name) {
    VALUE s = rb_str_to_str(name);
    int i = rb_enc_replicate(RSTRING_PTR(rb13_str_cstr(s)), rb_enc_from_index(enc_check_obj(e)));
    return rb_enc_from_encoding(rb_enc_from_index(i));
}

/* ------------------------------------------------------------------ onigenc_* */
OnigEncoding onigenc_get_default_encoding(void) { return OnigEncDefaultCharEncoding; }
int onigenc_set_default_encoding(OnigEncoding enc) { OnigEncDefaultCharEncoding = enc; return 0; }
int onigenc_init(void) { enc_boot(); return 0; }
OnigUChar *onigenc_get_left_adjust_char_head(OnigEncoding enc, const OnigUChar *start, const OnigUChar *s, const OnigUChar *end) {
    return enc->left_adjust_char_head(start, s, end, enc);
}
OnigUChar *onigenc_get_right_adjust_char_head(OnigEncoding enc, const OnigUChar *start, const OnigUChar *s, const OnigUChar *end) {
    OnigUChar *p = enc->left_adjust_char_head(start, s, end, enc);
    if (p < s) {
        int n = enc->precise_mbc_enc_len(p, end, enc);
        p += n > 0 ? n : 1;
    }
    return p;
}
OnigUChar *onigenc_get_right_adjust_char_head_with_prev(OnigEncoding enc, const OnigUChar *start, const OnigUChar *s, const OnigUChar *end, const OnigUChar **prev) {
    OnigUChar *p = enc->left_adjust_char_head(start, s, end, enc);
    if (p < s) {
        if (prev) *prev = p;
        int n = enc->precise_mbc_enc_len(p, end, enc);
        p += n > 0 ? n : 1;
    } else if (prev) {
        *prev = NULL;
    }
    return p;
}
OnigUChar *onigenc_get_prev_char_head(OnigEncoding enc, const OnigUChar *start, const OnigUChar *s, const OnigUChar *end) {
    if (s <= start) return NULL;
    return enc->left_adjust_char_head(start, s - 1, end, enc);
}
OnigUChar *onigenc_step_back(OnigEncoding enc, const OnigUChar *start, const OnigUChar *s, const OnigUChar *end, int n) {
    while (s && n-- > 0) {
        if (s <= start) return NULL;
        s = enc->left_adjust_char_head(start, s - 1, end, enc);
    }
    return (OnigUChar *)s;
}
int onigenc_mbclen_approximate(const OnigUChar *p, const OnigUChar *e, OnigEncoding enc) {
    int n = enc->precise_mbc_enc_len(p, e, enc);
    if (n > 0) return n;
    if (n < -1) return (int)(e - p) + (-1 - n);
    return 1;
}
int onigenc_strlen(OnigEncoding enc, const OnigUChar *p, const OnigUChar *end) {
    return (int)rb13_strlen_chars((const char *)p, (const char *)end, (rb_encoding *)enc);
}
int onigenc_strlen_null(OnigEncoding enc, const OnigUChar *s) {
    int n = 0;
    for (;;) {
        int z = 1;
        for (int i = 0; i < enc->min_enc_len; i++) if (s[i]) { z = 0; break; }
        if (z) return n;
        int l = enc->precise_mbc_enc_len(s, s + enc->max_enc_len, enc);
        s += l > 0 ? l : 1;
        n++;
    }
}
int onigenc_str_bytelen_null(OnigEncoding enc, const OnigUChar *s) {
    const OnigUChar *p = s;
    for (;;) {
        int z = 1;
        for (int i = 0; i < enc->min_enc_len; i++) if (p[i]) { z = 0; break; }
        if (z) return (int)(p - s);
        int l = enc->precise_mbc_enc_len(p, p + enc->max_enc_len, enc);
        p += l > 0 ? l : 1;
    }
}

/* caminhos (rb_enc_path_*): separador '/' */
char *rb_enc_path_next(const char *s, const char *e, rb_encoding *enc) {
    while (s < e && *s != '/') s += rb13_mbclen(s, e, enc);
    return (char *)s;
}
char *rb_enc_path_skip_prefix(const char *p, const char *e, rb_encoding *enc) { (void)e; (void)enc; return (char *)p; }
char *rb_enc_path_last_separator(const char *p, const char *e, rb_encoding *enc) {
    char *last = NULL;
    while (p < e) {
        if (*p == '/') {
            const char *t = p;
            while (p < e && *p == '/') p++;
            if (p >= e) break;
            last = (char *)t;
        } else {
            p += rb13_mbclen(p, e, enc);
        }
    }
    return last;
}
char *rb_enc_path_end(const char *p, const char *e, rb_encoding *enc) {
    (void)enc;
    while (e > p && e[-1] == '/') e--;
    return (char *)e;
}

/* ------------------------------------------------------------------ transcodificação */
/* lê um código da fonte; devolve bytes consumidos, 0 se incompleto, -1 se inválido */
static const unsigned short cp1252_hi[32] = {0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                             0x2039, 0x0152, 0, 0x017D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013,
                                             0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};
static int conv_unicode_capable(int idx) {
    return idx == ENCI_UTF8 || idx == ENCI_UTF8MAC || idx == ENCI_USASCII || idx == ENCI_UTF16BE || idx == ENCI_UTF16LE ||
           idx == ENCI_UTF32BE || idx == ENCI_UTF32LE || idx == ENCI_UTF16 || idx == ENCI_UTF32 || idx == ENCI_ISO8859_1 ||
           idx == ENCI_WIN1252;
}
static int read_cp(int idx, const unsigned char *p, const unsigned char *e, unsigned *cp, int *bom_state) {
    if (p >= e) return 0;
    switch (idx) {
    case ENCI_USASCII: if (*p >= 0x80) return -1; *cp = *p; return 1;
    case ENCI_ISO8859_1: *cp = *p; return 1;
    case ENCI_WIN1252:
        if (*p >= 0x80 && *p < 0xA0) { unsigned v = cp1252_hi[*p - 0x80]; if (!v) return -2; *cp = v; return 1; }
        *cp = *p; return 1;
    case ENCI_UTF8: case ENCI_UTF8MAC: {
        int n;
        unsigned c = rb13_utf8_decode(p, e, &n);
        if (n == 0) return 0;
        if (n < 0) {
            /* tamanho da sequência inválida: o byte inicial e os de continuação que o seguem */
            int k = 1;
            unsigned b = *p;
            int want = b >= 0xF0 && b <= 0xF4 ? 4 : b >= 0xE0 ? 3 : b >= 0xC2 && b <= 0xDF ? 2 : 1;
            while (k < want && p + k < e && (p[k] & 0xc0) == 0x80) k++;
            return -k;
        }
        *cp = c;
        return n;
    }
    case ENCI_UTF16: case ENCI_UTF16BE: case ENCI_UTF16LE: {
        int be = idx != ENCI_UTF16LE;
        if (idx == ENCI_UTF16) {
            if (*bom_state == 0) {
                if (e - p < 2) return 0;
                if (p[0] == 0xFE && p[1] == 0xFF) { *bom_state = 1; *cp = 0xFEFF; return -1000 - 2; }
                if (p[0] == 0xFF && p[1] == 0xFE) { *bom_state = 2; *cp = 0xFEFF; return -1000 - 2; }
                return -2;
            }
            be = *bom_state == 1;
        }
        int n = u16_len_g(p, e, be);
        if (n < -1) return 0;
        if (n < 0) return -2;
        *cp = u16_code_g(p, e, be);
        return n;
    }
    case ENCI_UTF32: case ENCI_UTF32BE: case ENCI_UTF32LE: {
        int be = idx != ENCI_UTF32LE;
        if (e - p < 4) return 0;
        if (idx == ENCI_UTF32) {
            if (*bom_state == 0) {
                if (!p[0] && !p[1] && p[2] == 0xFE && p[3] == 0xFF) { *bom_state = 1; return -1000 - 4; }
                if (p[0] == 0xFF && p[1] == 0xFE && !p[2] && !p[3]) { *bom_state = 2; return -1000 - 4; }
                return -4;
            }
            be = *bom_state == 1;
        }
        unsigned c = be ? (((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]) : (((unsigned)p[3] << 24) | (p[2] << 16) | (p[1] << 8) | p[0]);
        if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return -4;
        *cp = c;
        return 4;
    }
    }
    return -1;
}
/* escreve um código no destino; devolve bytes escritos, -1 se indefinido */
static int write_cp(int idx, unsigned cp, unsigned char *out, int *bom_written) {
    switch (idx) {
    case ENCI_USASCII: if (cp >= 0x80) return -1; out[0] = (unsigned char)cp; return 1;
    case ENCI_ISO8859_1: if (cp >= 0x100) return -1; out[0] = (unsigned char)cp; return 1;
    case ENCI_WIN1252:
        if (cp < 0x80 || (cp >= 0xA0 && cp < 0x100)) { out[0] = (unsigned char)cp; return 1; }
        for (int i = 0; i < 32; i++) if (cp1252_hi[i] == cp && cp) { out[0] = (unsigned char)(0x80 + i); return 1; }
        return -1;
    case ENCI_UTF8: case ENCI_UTF8MAC: return rb13_utf8_encode(cp, (char *)out);
    case ENCI_UTF16BE: return u16_tombc_g(cp, out, 1);
    case ENCI_UTF16LE: return u16_tombc_g(cp, out, 0);
    case ENCI_UTF16: {
        int n = 0;
        if (!*bom_written) { out[0] = 0xFE; out[1] = 0xFF; n = 2; *bom_written = 1; }
        return n + u16_tombc_g(cp, out + n, 1);
    }
    case ENCI_UTF32BE: out[0] = (unsigned char)(cp >> 24); out[1] = (unsigned char)(cp >> 16); out[2] = (unsigned char)(cp >> 8); out[3] = (unsigned char)cp; return 4;
    case ENCI_UTF32LE: out[3] = (unsigned char)(cp >> 24); out[2] = (unsigned char)(cp >> 16); out[1] = (unsigned char)(cp >> 8); out[0] = (unsigned char)cp; return 4;
    case ENCI_UTF32: {
        int n = 0;
        if (!*bom_written) { out[0] = 0; out[1] = 0; out[2] = 0xFE; out[3] = 0xFF; n = 4; *bom_written = 1; }
        out[n] = (unsigned char)(cp >> 24); out[n + 1] = (unsigned char)(cp >> 16); out[n + 2] = (unsigned char)(cp >> 8); out[n + 3] = (unsigned char)cp;
        return n + 4;
    }
    }
    return -1;
}

typedef enum {
    econv_invalid_byte_sequence, econv_undefined_conversion, econv_destination_buffer_full, econv_source_buffer_empty,
    econv_finished, econv_after_output, econv_incomplete_input
} rb_econv_result_t;
#define ECONV_INVALID_MASK 0x0f
#define ECONV_INVALID_REPLACE 0x02
#define ECONV_UNDEF_MASK 0xf0
#define ECONV_UNDEF_REPLACE 0x20
#define ECONV_UNDEF_HEX_CHARREF 0x30
#define ECONV_DECORATOR_MASK 0xff00
#define ECONV_NEWLINE_DECORATOR_MASK 0x3f00
#define ECONV_UNIVERSAL_NEWLINE_DECORATOR 0x100
#define ECONV_CRLF_NEWLINE_DECORATOR 0x1000
#define ECONV_CR_NEWLINE_DECORATOR 0x2000
#define ECONV_XML_TEXT_DECORATOR 0x4000
#define ECONV_XML_ATTR_CONTENT_DECORATOR 0x8000
#define ECONV_STATEFUL_DECORATOR_MASK 0xf00000
#define ECONV_XML_ATTR_QUOTE_DECORATOR 0x100000
#define ECONV_PARTIAL_INPUT 0x10000
#define ECONV_AFTER_OUTPUT 0x20000

struct rb_econv_t {
    int from, to;               /* índices; -1 quando só decoradores (sem troca de codificação) */
    int flags;
    char *sname, *dname;
    unsigned char *repl;
    size_t repl_len;
    char *repl_enc;
    unsigned char pend[64];     /* saída pendente (não coube no destino) */
    int pend_len, pend_off;
    unsigned char putback[8];   /* bytes inválidos que podem voltar à fonte */
    int putback_len;
    int bom_in, bom_out, cr_pending, quote_opened, finished;
    /* último erro */
    rb_econv_result_t last;
    const char *err_src, *err_dst;
    unsigned char err_bytes[8];
    int err_len, err_readagain;
    unsigned err_cp;
    int ndecor;
    char *decor[8];
};
static int econv_idx(const char *name) {
    if (!name || !*name) return -1;
    int i = rb_enc_find_index(name);
    return i;
}
int rb_econv_has_convpath_p(const char *from, const char *to) {
    int a = econv_idx(from), b = econv_idx(to);
    if (a < 0 || b < 0) return 0;
    if (a == b) return 1;
    if (a == ENCI_ASCII8BIT || b == ENCI_ASCII8BIT) return 0;
    return conv_unicode_capable(a) && conv_unicode_capable(b);
}
static int decorator_flag(const char *n) {
    if (!strcmp(n, "universal_newline")) return ECONV_UNIVERSAL_NEWLINE_DECORATOR;
    if (!strcmp(n, "crlf_newline")) return ECONV_CRLF_NEWLINE_DECORATOR;
    if (!strcmp(n, "cr_newline")) return ECONV_CR_NEWLINE_DECORATOR;
    if (!strcmp(n, "xml_text_escape")) return ECONV_XML_TEXT_DECORATOR;
    if (!strcmp(n, "xml_attr_content_escape")) return ECONV_XML_ATTR_CONTENT_DECORATOR;
    if (!strcmp(n, "xml_attr_quote")) return ECONV_XML_ATTR_QUOTE_DECORATOR;
    return 0;
}
rb_econv_t *rb_econv_open(const char *sname, const char *dname, int ecflags) {
    enc_boot();
    int a = -1, b = -1;
    int has = sname && *sname && dname && *dname;
    if (has) {
        a = econv_idx(sname);
        b = econv_idx(dname);
        if (a < 0 || b < 0) return NULL;
        if (a != b && !rb_econv_has_convpath_p(sname, dname)) return NULL;
    } else if ((sname && *sname) || (dname && *dname)) {
        return NULL;
    }
    rb_econv_t *ec = calloc(1, sizeof *ec);
    ec->from = a;
    ec->to = b;
    ec->flags = ecflags;
    ec->sname = rb13_strdup(sname ? sname : "");
    ec->dname = rb13_strdup(dname ? dname : "");
    ec->last = econv_source_buffer_empty;
    return ec;
}
void rb_econv_close(rb_econv_t *ec) {
    if (!ec) return;
    free(ec->sname);
    free(ec->dname);
    free(ec->repl);
    free(ec->repl_enc);
    for (int i = 0; i < ec->ndecor; i++) free(ec->decor[i]);
    free(ec);
}
int rb_econv_decorate_at_first(rb_econv_t *ec, const char *name) {
    int f = decorator_flag(name);
    if (!f || ec->ndecor >= 8) return -1;
    ec->flags |= f;
    memmove(ec->decor + 1, ec->decor, sizeof(char *) * (size_t)ec->ndecor);
    ec->decor[0] = rb13_strdup(name);
    ec->ndecor++;
    return 0;
}
int rb_econv_decorate_at_last(rb_econv_t *ec, const char *name) {
    int f = decorator_flag(name);
    if (!f || ec->ndecor >= 8) return -1;
    ec->flags |= f;
    ec->decor[ec->ndecor++] = rb13_strdup(name);
    return 0;
}
void rb_econv_binmode(rb_econv_t *ec) { ec->flags &= ~ECONV_NEWLINE_DECORATOR_MASK; }
int rb_econv_set_replacement(rb_econv_t *ec, const unsigned char *str, size_t len, const char *encname) {
    /* a troca vai no encoding de destino: converte se vier em outro */
    unsigned char *buf = malloc(len * 4 + 8);
    size_t n = 0;
    int src = econv_idx(encname), dst = ec->to;
    if (dst < 0 || src == dst || src < 0) { memcpy(buf, str, len); n = len; }
    else {
        int bi = 0, bo = 1;
        const unsigned char *p = str, *e = str + len;
        while (p < e) {
            unsigned cp;
            int r = read_cp(src, p, e, &cp, &bi);
            if (r <= 0) { free(buf); return -1; }
            int w = write_cp(dst, cp, buf + n, &bo);
            if (w < 0) { free(buf); return -1; }
            n += (size_t)w;
            p += r;
        }
    }
    free(ec->repl);
    ec->repl = buf;
    ec->repl_len = n;
    free(ec->repl_enc);
    ec->repl_enc = rb13_strdup(dst >= 0 ? rb13_encs[dst]->name : encname);
    return 0;
}
static void default_repl(rb_econv_t *ec, unsigned char *out, int *n) {
    if (ec->repl) { memcpy(out, ec->repl, ec->repl_len); *n = (int)ec->repl_len; return; }
    int bo = 1;
    if (ec->to >= 0 && rb13_encs[ec->to]->flags & ONIGENC_FLAG_UNICODE) *n = write_cp(ec->to, 0xFFFD, out, &bo);
    else { out[0] = '?'; *n = 1; }
}
static void pend_push(rb_econv_t *ec, const unsigned char *p, int n) {
    if (ec->pend_off) { memmove(ec->pend, ec->pend + ec->pend_off, (size_t)(ec->pend_len - ec->pend_off)); ec->pend_len -= ec->pend_off; ec->pend_off = 0; }
    memcpy(ec->pend + ec->pend_len, p, (size_t)n);
    ec->pend_len += n;
}
/* aplica os decoradores a um código e põe a saída (no encoding de destino) em pend */
static int emit_cp(rb_econv_t *ec, unsigned cp) {
    unsigned char buf[48];
    int n = 0;
    int dst = ec->to;
    unsigned seq[8];
    int ns = 0;
    int f = ec->flags;
    if ((f & ECONV_UNIVERSAL_NEWLINE_DECORATOR)) {
        if (ec->cr_pending) {
            ec->cr_pending = 0;
            seq[ns++] = '\n';
            if (cp == '\n') goto out;
        }
        if (cp == '\r') { ec->cr_pending = 1; goto out; }
    }
    if ((f & ECONV_CRLF_NEWLINE_DECORATOR) && cp == '\n') { seq[ns++] = '\r'; seq[ns++] = '\n'; goto out; }
    if ((f & ECONV_CR_NEWLINE_DECORATOR) && cp == '\n') { seq[ns++] = '\r'; goto out; }
    if (f & (ECONV_XML_TEXT_DECORATOR | ECONV_XML_ATTR_CONTENT_DECORATOR)) {
        const char *rep = NULL;
        if (cp == '&') rep = "&amp;";
        else if (cp == '<') rep = "&lt;";
        else if (cp == '>') rep = "&gt;";
        else if (cp == '"' && (f & ECONV_XML_ATTR_CONTENT_DECORATOR)) rep = "&quot;";
        if (rep) { for (; *rep; rep++) seq[ns++] = (unsigned char)*rep; goto out; }
    }
    seq[ns++] = cp;
out:
    for (int i = 0; i < ns; i++) {
        int w;
        if (dst < 0 || dst == ec->from) {
            /* sem troca: o código já está nos bytes da fonte; só os decoradores geram ASCII */
            if (seq[i] < 0x80 || ec->from < 0) { buf[n++] = (unsigned char)seq[i]; continue; }
            int bo = 1;
            w = write_cp(ec->from >= 0 ? ec->from : ENCI_UTF8, seq[i], buf + n, &bo);
        } else {
            w = write_cp(dst, seq[i], buf + n, &ec->bom_out);
        }
        if (w < 0) return -1;
        n += w;
    }
    pend_push(ec, buf, n);
    return 0;
}
static int flush_pend(rb_econv_t *ec, unsigned char **dp, unsigned char *de) {
    while (ec->pend_off < ec->pend_len) {
        if (*dp >= de) return 0;
        *(*dp)++ = ec->pend[ec->pend_off++];
    }
    ec->pend_off = ec->pend_len = 0;
    return 1;
}
rb_econv_result_t rb_econv_convert(rb_econv_t *ec, const unsigned char **sp, const unsigned char *se, unsigned char **dp,
                                   unsigned char *de, int flags) {
    const unsigned char *dummy_s = NULL;
    unsigned char *dummy_d = NULL;
    if (!sp) { sp = &dummy_s; se = NULL; }
    if (!dp) { dp = &dummy_d; de = NULL; }
    flags |= 0;
    int partial = flags & ECONV_PARTIAL_INPUT, after = flags & ECONV_AFTER_OUTPUT;
    for (;;) {
        if (!flush_pend(ec, dp, de)) return ec->last = econv_destination_buffer_full;
        if (!*sp || *sp >= se) {
            if (partial) return ec->last = econv_source_buffer_empty;
            if (ec->cr_pending) { ec->cr_pending = 0; unsigned char nl = '\n'; pend_push(ec, &nl, 1); continue; }
            if ((ec->flags & ECONV_XML_ATTR_QUOTE_DECORATOR) && ec->quote_opened == 1) { ec->quote_opened = 2; unsigned char q = '"'; pend_push(ec, &q, 1); continue; }
            ec->finished = 1;
            return ec->last = econv_finished;
        }
        if ((ec->flags & ECONV_XML_ATTR_QUOTE_DECORATOR) && !ec->quote_opened) { ec->quote_opened = 1; unsigned char q = '"'; pend_push(ec, &q, 1); continue; }
        int src = ec->from;
        unsigned cp;
        int r;
        if (src < 0 || src == ec->to) {
            /* só decoradores: por caractere do encoding da fonte (ou byte) */
            if (src < 0 || src == ENCI_ASCII8BIT || !conv_unicode_capable(src)) {
                unsigned char b = **sp;
                if (b < 0x80 && (ec->flags & ECONV_DECORATOR_MASK)) { (*sp)++; emit_cp(ec, b); }
                else { (*sp)++; pend_push(ec, &b, 1); }
                goto after_char;
            }
            r = read_cp(src, *sp, se, &cp, &ec->bom_in);
            if (r > 0 && cp >= 0x80) { pend_push(ec, *sp, r); *sp += r; goto after_char; }
        } else {
            r = read_cp(src, *sp, se, &cp, &ec->bom_in);
        }
        if (r <= -1000) { *sp += -1000 - r; continue; }   /* BOM */
        if (r == 0) {
            if (partial) return ec->last = econv_source_buffer_empty;
            ec->err_len = (int)(se - *sp);
            memcpy(ec->err_bytes, *sp, (size_t)(ec->err_len > 8 ? 8 : ec->err_len));
            ec->err_readagain = 0;
            *sp = se;
            if ((ec->flags & ECONV_INVALID_MASK) == ECONV_INVALID_REPLACE) {
                unsigned char rb[16];
                int n;
                default_repl(ec, rb, &n);
                pend_push(ec, rb, n);
                continue;
            }
            return ec->last = econv_incomplete_input;
        }
        if (r < 0) {
            int k = -r;
            ec->err_len = k;
            memcpy(ec->err_bytes, *sp, (size_t)(k > 8 ? 8 : k));
            ec->err_readagain = 0;
            *sp += k;
            if ((ec->flags & ECONV_INVALID_MASK) == ECONV_INVALID_REPLACE) {
                unsigned char rb[16];
                int n;
                default_repl(ec, rb, &n);
                pend_push(ec, rb, n);
                continue;
            }
            ec->putback_len = 0;
            return ec->last = econv_invalid_byte_sequence;
        }
        if (emit_cp(ec, cp) < 0) {
            ec->err_len = r;
            memcpy(ec->err_bytes, *sp, (size_t)(r > 8 ? 8 : r));
            ec->err_cp = cp;
            *sp += r;
            int um = ec->flags & ECONV_UNDEF_MASK;
            if (um == ECONV_UNDEF_REPLACE) {
                unsigned char rb[16];
                int n;
                default_repl(ec, rb, &n);
                pend_push(ec, rb, n);
                continue;
            }
            if (um == ECONV_UNDEF_HEX_CHARREF) {
                char h[16];
                int n = snprintf(h, sizeof h, "&#x%X;", cp);
                for (int i = 0; i < n; i++) emit_cp(ec, (unsigned char)h[i]);
                continue;
            }
            return ec->last = econv_undefined_conversion;
        }
        *sp += r;
    after_char:
        if (after && ec->pend_len) {
            if (!flush_pend(ec, dp, de)) return ec->last = econv_destination_buffer_full;
            return ec->last = econv_after_output;
        }
    }
}
int rb_econv_putbackable(rb_econv_t *ec) { return ec->putback_len; }
void rb_econv_putback(rb_econv_t *ec, unsigned char *p, int n) {
    if (n > ec->putback_len) n = ec->putback_len;
    memcpy(p, ec->putback + ec->putback_len - n, (size_t)n);
    ec->putback_len -= n;
}
const char *rb_econv_encoding_to_insert_output(rb_econv_t *ec) {
    if (ec->to >= 0) return rb13_encs[ec->to]->name;
    return "";
}
int rb_econv_insert_output(rb_econv_t *ec, const unsigned char *str, size_t len, const char *enc) {
    int src = econv_idx(enc);
    if (ec->to >= 0 && src >= 0 && src != ec->to) {
        int bi = 0;
        const unsigned char *p = str, *e = str + len;
        while (p < e) {
            unsigned cp;
            int r = read_cp(src, p, e, &cp, &bi);
            if (r <= 0) return -1;
            unsigned char b[8];
            int w = write_cp(ec->to, cp, b, &ec->bom_out);
            if (w < 0) return -1;
            pend_push(ec, b, w);
            p += r;
        }
        return 0;
    }
    if (ec->pend_len + (int)len > (int)sizeof ec->pend) return -1;
    pend_push(ec, str, (int)len);
    return 0;
}
const char *rb_econv_asciicompat_encoding(const char *encname) {
    int i = econv_idx(encname);
    if (i < 0 || rb13_enc_ascii_compat(i)) return NULL;
    if (i == ENCI_UTF16BE || i == ENCI_UTF16LE || i == ENCI_UTF32BE || i == ENCI_UTF32LE || i == ENCI_UTF16 || i == ENCI_UTF32) return "UTF-8";
    return NULL;
}
static VALUE econv_err_str(rb_econv_t *ec) {
    VALUE s = rb_str_new(NULL, 0);
    for (int i = 0; i < ec->err_len && i < 8; i++) rb_str_catf(s, "\\x%02X", ec->err_bytes[i]);
    return s;
}
VALUE rb_econv_make_exception(rb_econv_t *ec) {
    const char *sn = ec->from >= 0 ? rb13_encs[ec->from]->name : ec->sname;
    const char *dn = ec->to >= 0 ? rb13_encs[ec->to]->name : ec->dname;
    VALUE exc, mesg;
    switch (ec->last) {
    case econv_invalid_byte_sequence:
        mesg = rb_sprintf("\"%s\" on %s", RSTRING_PTR(rb13_str_cstr(econv_err_str(ec))), sn);
        exc = rb_exc_new_str(eInvalidSeq, mesg);
        break;
    case econv_incomplete_input:
        mesg = rb_sprintf("incomplete \"%s\" on %s", RSTRING_PTR(rb13_str_cstr(econv_err_str(ec))), sn);
        exc = rb_exc_new_str(eInvalidSeq, mesg);
        break;
    case econv_undefined_conversion: {
        VALUE ch;
        if (ec->from == ENCI_UTF8 || ec->from == ENCI_UTF8MAC) {
            ch = rb_str_new((const char *)ec->err_bytes, ec->err_len);
            rb13_enc_set_idx(ch, ENCI_UTF8);
            mesg = rb_sprintf("U+%04X from UTF-8 to %s", ec->err_cp, dn);
        } else {
            mesg = rb_sprintf("\"%s\" to UTF-8 in conversion from %s to UTF-8 to %s", RSTRING_PTR(rb13_str_cstr(econv_err_str(ec))), sn, dn);
            if (ec->from >= 0 && (rb13_encs[ec->from]->flags & ONIGENC_FLAG_UNICODE)) mesg = rb_sprintf("U+%04X to %s in conversion from %s", ec->err_cp, dn, sn);
        }
        exc = rb_exc_new_str(eUndefConv, mesg);
        break;
    }
    default:
        return Qnil;
    }
    rb_ivar_set(exc, rb_intern("source_encoding_name"), rb_usascii_str_new_cstr(sn));
    rb_ivar_set(exc, rb_intern("destination_encoding_name"), rb_usascii_str_new_cstr(dn));
    rb_ivar_set(exc, rb_intern("error_bytes"), rb_str_new((const char *)ec->err_bytes, ec->err_len));
    return exc;
}
void rb_econv_check_error(rb_econv_t *ec) {
    VALUE e = rb_econv_make_exception(ec);
    if (!NIL_P(e)) rb_exc_raise(e);
}
VALUE rb_econv_open_exc(const char *s, const char *d, int ecflags) {
    (void)ecflags;
    VALUE m = rb_sprintf("code converter not found (%s to %s)", s, d);
    return rb_exc_new_str(eConvNotFound, m);
}
/* opções (hash com :invalid, :undef, :replace, :newline, :universal_newline, :crlf_newline, :cr_newline, :xml) */
int rb_econv_prepare_options(VALUE opthash, VALUE *ecopts, int ecflags) {
    VALUE repl = Qnil;
    if (!NIL_P(opthash)) {
        VALUE v = rb_hash_aref(opthash, ID2SYM(rb_intern("invalid")));
        if (!NIL_P(v)) {
            if (v == ID2SYM(rb_intern("replace"))) ecflags |= ECONV_INVALID_REPLACE;
            else rb_raise(rb_eArgError, "unknown value for invalid character option");
        }
        v = rb_hash_aref(opthash, ID2SYM(rb_intern("undef")));
        if (!NIL_P(v)) {
            if (v == ID2SYM(rb_intern("replace"))) ecflags |= ECONV_UNDEF_REPLACE;
            else rb_raise(rb_eArgError, "unknown value for undefined character option");
        }
        v = rb_hash_aref(opthash, ID2SYM(rb_intern("replace")));
        if (!NIL_P(v)) repl = rb_str_to_str(v);
        v = rb_hash_aref(opthash, ID2SYM(rb_intern("xml")));
        if (!NIL_P(v)) {
            if (v == ID2SYM(rb_intern("text"))) ecflags |= ECONV_XML_TEXT_DECORATOR | ECONV_UNDEF_HEX_CHARREF;
            else if (v == ID2SYM(rb_intern("attr"))) ecflags |= ECONV_XML_ATTR_CONTENT_DECORATOR | ECONV_XML_ATTR_QUOTE_DECORATOR | ECONV_UNDEF_HEX_CHARREF;
            else rb_raise(rb_eArgError, "unexpected value for xml option: %s", RSTRING_PTR(rb13_str_cstr(rb_inspect(v))));
        }
        v = rb_hash_aref(opthash, ID2SYM(rb_intern("newline")));
        if (!NIL_P(v)) {
            ecflags &= ~ECONV_NEWLINE_DECORATOR_MASK;
            if (v == ID2SYM(rb_intern("universal"))) ecflags |= ECONV_UNIVERSAL_NEWLINE_DECORATOR;
            else if (v == ID2SYM(rb_intern("crlf"))) ecflags |= ECONV_CRLF_NEWLINE_DECORATOR;
            else if (v == ID2SYM(rb_intern("cr"))) ecflags |= ECONV_CR_NEWLINE_DECORATOR;
            else if (v != ID2SYM(rb_intern("lf"))) rb_raise(rb_eArgError, "unexpected value for newline option");
        }
        if (RTEST(rb_hash_aref(opthash, ID2SYM(rb_intern("universal_newline"))))) ecflags |= ECONV_UNIVERSAL_NEWLINE_DECORATOR;
        if (RTEST(rb_hash_aref(opthash, ID2SYM(rb_intern("crlf_newline"))))) ecflags |= ECONV_CRLF_NEWLINE_DECORATOR;
        if (RTEST(rb_hash_aref(opthash, ID2SYM(rb_intern("cr_newline"))))) ecflags |= ECONV_CR_NEWLINE_DECORATOR;
    }
    if (ecopts) {
        if (NIL_P(repl)) *ecopts = Qnil;
        else { VALUE h = rb_hash_new(); rb_hash_aset(h, ID2SYM(rb_intern("replace")), repl); *ecopts = h; }
    }
    return ecflags;
}
int rb_econv_prepare_opts(VALUE opthash, VALUE *ecopts) { return rb_econv_prepare_options(opthash, ecopts, 0); }
rb_econv_t *rb_econv_open_opts(const char *s, const char *d, int ecflags, VALUE ecopts) {
    rb_econv_t *ec = rb_econv_open(s, d, ecflags);
    if (!ec) return NULL;
    if (!NIL_P(ecopts) && HASH_P(ecopts)) {
        VALUE r = rb_hash_aref(ecopts, ID2SYM(rb_intern("replace")));
        if (!NIL_P(r)) {
            rb_encoding *re = rb_enc_get(r);
            if (rb_econv_set_replacement(ec, (const unsigned char *)RSTRING_PTR(r), (size_t)RSTRING_LEN(r), re ? re->name : "UTF-8") < 0) {
                rb_econv_close(ec);
                return NULL;
            }
        }
    }
    return ec;
}
VALUE rb_econv_substr_append(rb_econv_t *ec, VALUE src, long off, long len, VALUE dst, int flags) {
    if (NIL_P(dst)) dst = rb_str_buf_new(len);
    const unsigned char *sp = (const unsigned char *)RSTRING_PTR(src) + off, *se = sp + len;
    for (;;) {
        long dl = RSTRING_LEN(dst);
        long room = len * 4 + 64;
        rb_str_resize(dst, dl + room);
        unsigned char *ds = (unsigned char *)RSTRING_PTR(dst) + dl, *dp = ds;
        rb_econv_result_t r = rb_econv_convert(ec, &sp, se, &dp, ds + room, flags);
        rb_str_set_len(dst, dl + (dp - ds));
        if (r == econv_destination_buffer_full) continue;
        if (r == econv_after_output) continue;
        break;
    }
    if (ec->to >= 0) rb13_enc_set_idx(dst, ec->to);
    return dst;
}
VALUE rb_econv_str_append(rb_econv_t *ec, VALUE src, VALUE dst, int flags) { return rb_econv_substr_append(ec, src, 0, RSTRING_LEN(src), dst, flags); }
VALUE rb_econv_substr_convert(rb_econv_t *ec, VALUE src, long off, long len, int flags) { return rb_econv_substr_append(ec, src, off, len, Qnil, flags); }
VALUE rb_econv_str_convert(rb_econv_t *ec, VALUE src, int flags) { return rb_econv_substr_append(ec, src, 0, RSTRING_LEN(src), Qnil, flags); }
VALUE rb_econv_append(rb_econv_t *ec, const char *ss, long len, VALUE dst, int flags) {
    VALUE src = rb_str_new(ss, len);
    return rb_econv_substr_append(ec, src, 0, len, dst, flags);
}

/* conversão de uma string inteira (String#encode e afins) */
VALUE rb13_str_conv(VALUE str, int from, int to, int flags, VALUE repl, int *err) {
    if (err) *err = 0;
    const char *fn = rb13_encs[from]->name, *tn = rb13_encs[to]->name;
    int same = from == to || (from == ENCI_USASCII && rb13_enc_ascii_compat(to) && rb13_str_asciionly(str)) ||
               (rb13_enc_ascii_compat(from) && rb13_enc_ascii_compat(to) && rb13_str_asciionly(str) && !(flags & ECONV_DECORATOR_MASK));
    rb_econv_t *ec;
    if (same) {
        if (!(flags & ECONV_DECORATOR_MASK) && !((flags & ECONV_INVALID_MASK) && from == to && from != ENCI_ASCII8BIT)) {
            VALUE r = rb_str_dup(str);
            rb13_enc_set_idx(r, to);
            return r;
        }
        ec = rb_econv_open("", "", flags);
        if (ec) { ec->from = from; ec->to = to; }
    } else {
        if (from == ENCI_ASCII8BIT && !rb13_str_asciionly(str)) {
            /* binário para texto: cada byte alto é indefinido (comportamento do Ruby) */
            ec = rb_econv_open("ISO-8859-1", tn, flags);
            if (ec) {
                const unsigned char *p = (const unsigned char *)RSTRING_PTR(str), *e = p + RSTRING_LEN(str);
                VALUE out = rb_str_buf_new(RSTRING_LEN(str));
                for (; p < e; p++) {
                    if (*p < 0x80) { rb_str_cat(out, (const char *)p, 1); continue; }
                    int um = flags & ECONV_UNDEF_MASK;
                    if (um == ECONV_UNDEF_REPLACE) {
                        if (!NIL_P(repl)) rb_str_append(out, repl);
                        else { unsigned char rb[16]; int n; ec->repl = NULL; default_repl(ec, rb, &n); rb_str_cat(out, (const char *)rb, n); }
                        continue;
                    }
                    rb_econv_close(ec);
                    VALUE m = rb_sprintf("\"\\x%02X\" from ASCII-8BIT to %s", *p, tn);
                    VALUE x = rb_exc_new_str(eUndefConv, m);
                    rb_ivar_set(x, rb_intern("source_encoding_name"), RB13_STR("ASCII-8BIT"));
                    rb_ivar_set(x, rb_intern("destination_encoding_name"), rb_usascii_str_new_cstr(tn));
                    rb_ivar_set(x, rb_intern("error_bytes"), rb_str_new((const char *)p, 1));
                    rb_exc_raise(x);
                }
                rb_econv_close(ec);
                rb13_enc_set_idx(out, to);
                return out;
            }
        }
        ec = rb_econv_open(fn, tn, flags);
    }
    if (!ec) rb_exc_raise(rb_econv_open_exc(fn, tn, flags));
    if (!NIL_P(repl)) {
        rb_encoding *re = rb_enc_get(repl);
        rb_econv_set_replacement(ec, (const unsigned char *)RSTRING_PTR(repl), (size_t)RSTRING_LEN(repl), re ? re->name : "UTF-8");
    }
    VALUE out = rb_str_buf_new(RSTRING_LEN(str));
    const unsigned char *sp = (const unsigned char *)RSTRING_PTR(str), *se = sp + RSTRING_LEN(str);
    for (;;) {
        long dl = RSTRING_LEN(out), room = RSTRING_LEN(str) * 4 + 64;
        rb_str_resize(out, dl + room);
        unsigned char *ds = (unsigned char *)RSTRING_PTR(out) + dl, *dp = ds;
        rb_econv_result_t r = rb_econv_convert(ec, &sp, se, &dp, ds + room, 0);
        rb_str_set_len(out, dl + (dp - ds));
        if (r == econv_destination_buffer_full) continue;
        if (r == econv_finished) break;
        if (err) { *err = 1; rb_econv_close(ec); return Qnil; }
        VALUE x = rb_econv_make_exception(ec);
        rb_econv_close(ec);
        rb_exc_raise(x);
    }
    rb_econv_close(ec);
    rb13_enc_set_idx(out, to);
    return out;
}
VALUE rb_str_conv_enc_opts(VALUE str, rb_encoding *from, rb_encoding *to, int ecflags, VALUE ecopts) {
    if (!to) return str;
    if (!from) from = rb_enc_get(str);
    if (from == to) return str;
    int fi = rb_enc_to_index(from), ti = rb_enc_to_index(to);
    if ((rb13_enc_ascii_compat(fi) && rb13_enc_ascii_compat(ti) && rb13_str_asciionly(str)) || ti == ENCI_ASCII8BIT) {
        if (rb13_enc_idx_of(str) != ti) { str = rb_str_dup(str); rb13_enc_set_idx(str, ti); }
        return str;
    }
    VALUE repl = Qnil;
    if (!NIL_P(ecopts) && HASH_P(ecopts)) repl = rb_hash_aref(ecopts, ID2SYM(rb_intern("replace")));
    int err;
    VALUE r = rb13_str_conv(str, fi, ti, ecflags, repl, &err);
    return err ? str : r;   /* como no Ruby: falhou, devolve a original */
}
VALUE rb_str_conv_enc(VALUE str, rb_encoding *from, rb_encoding *to) { return rb_str_conv_enc_opts(str, from, to, 0, Qnil); }
VALUE rb_str_encode(VALUE str, VALUE to, int ecflags, VALUE ecopts) {
    int ti = NIL_P(to) ? (default_int >= 0 ? default_int : rb13_enc_idx_of(str)) : rb_enc_to_index(rb_to_encoding(to));
    VALUE repl = Qnil;
    if (!NIL_P(ecopts) && HASH_P(ecopts)) repl = rb_hash_aref(ecopts, ID2SYM(rb_intern("replace")));
    return rb13_str_conv(str, rb13_enc_idx_of(str), ti, ecflags, repl, NULL);
}
VALUE rb_str_export_to_enc(VALUE str, rb_encoding *enc) { return rb_str_conv_enc(str, rb_enc_get(str), enc); }
VALUE rb_str_export(VALUE str) { return rb_str_conv_enc(str, rb_enc_get(str), rb_default_external_encoding()); }
VALUE rb_str_export_locale(VALUE str) { return rb_str_conv_enc(str, rb_enc_get(str), rb_locale_encoding()); }
VALUE rb_str_encode_ospath(VALUE path) {
    int i = rb13_enc_idx_of(path);
    if (i == ENCI_UTF8 || i == ENCI_ASCII8BIT || i == ENCI_USASCII || i == ENCI_UTF8MAC) return path;
    return rb_str_conv_enc(path, rb_enc_get(path), rb_utf8_encoding());
}

/* String#encode, #encode!, #force_encoding etc. ficam no str.c; aqui o Encoding::Converter */
typedef struct { rb_econv_t *ec; VALUE src_enc, dst_enc; } conv_t;
static void conv_mark(void *p) { conv_t *c = p; rb_gc_mark(c->src_enc); rb_gc_mark(c->dst_enc); }
static void conv_free(void *p) { conv_t *c = p; rb_econv_close(c->ec); ruby_xfree(c); }
static size_t conv_size(const void *p) { (void)p; return sizeof(conv_t); }
static const rb_data_type_t conv_type = {"econv", {conv_mark, conv_free, conv_size, {0, 0}}, NULL, NULL, 0};
static VALUE conv_alloc(VALUE k) { conv_t *c = ruby_xcalloc(1, sizeof *c); c->src_enc = c->dst_enc = Qnil; return rb_data_typed_object_wrap(k, c, &conv_type); }
static conv_t *conv_get(VALUE o) {
    conv_t *c = rb_check_typeddata(o, &conv_type);
    if (!c->ec) rb_raise(rb_eTypeError, "uninitialized encoding converter");
    return c;
}
static VALUE conv_init(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 2, 3);
    conv_t *c = rb_check_typeddata(self, &conv_type);
    rb_encoding *s = rb_to_encoding(argv[0]), *d = rb_to_encoding(argv[1]);
    int flags = 0;
    VALUE ecopts = Qnil;
    if (argc == 3) {
        if (HASH_P(argv[2])) flags = rb_econv_prepare_options(argv[2], &ecopts, 0);
        else if (!NIL_P(argv[2])) flags = NUM2INT(argv[2]);
    }
    rb_econv_t *ec = rb_econv_open_opts(s->name, d->name, flags, ecopts);
    if (!ec) rb_exc_raise(rb_econv_open_exc(s->name, d->name, flags));
    if (c->ec) rb_econv_close(c->ec);
    c->ec = ec;
    c->src_enc = rb_enc_from_encoding(s);
    c->dst_enc = rb_enc_from_encoding(d);
    return self;
}
static VALUE conv_convert(VALUE self, VALUE str) {
    conv_t *c = conv_get(self);
    str = rb_str_to_str(str);
    VALUE out = rb_str_buf_new(RSTRING_LEN(str));
    const unsigned char *sp = (const unsigned char *)RSTRING_PTR(str), *se = sp + RSTRING_LEN(str);
    for (;;) {
        long dl = RSTRING_LEN(out), room = RSTRING_LEN(str) * 4 + 64;
        rb_str_resize(out, dl + room);
        unsigned char *ds = (unsigned char *)RSTRING_PTR(out) + dl, *dp = ds;
        rb_econv_result_t r = rb_econv_convert(c->ec, &sp, se, &dp, ds + room, ECONV_PARTIAL_INPUT);
        rb_str_set_len(out, dl + (dp - ds));
        if (r == econv_destination_buffer_full) continue;
        if (r == econv_source_buffer_empty) break;
        rb_econv_check_error(c->ec);
        break;
    }
    if (c->ec->to >= 0) rb13_enc_set_idx(out, c->ec->to);
    return out;
}
static VALUE conv_finish(VALUE self) {
    conv_t *c = conv_get(self);
    VALUE out = rb_str_buf_new(16);
    for (;;) {
        long dl = RSTRING_LEN(out), room = 64;
        rb_str_resize(out, dl + room);
        unsigned char *ds = (unsigned char *)RSTRING_PTR(out) + dl, *dp = ds;
        rb_econv_result_t r = rb_econv_convert(c->ec, NULL, NULL, &dp, ds + room, 0);
        rb_str_set_len(out, dl + (dp - ds));
        if (r == econv_destination_buffer_full) continue;
        if (r != econv_finished) rb_econv_check_error(c->ec);
        break;
    }
    if (c->ec->to >= 0) rb13_enc_set_idx(out, c->ec->to);
    return out;
}
static VALUE conv_primitive_convert(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 2, 5);
    conv_t *c = conv_get(self);
    VALUE src = argv[0], dst = argv[1];
    long off = argc > 2 && !NIL_P(argv[2]) ? NUM2LONG(argv[2]) : RSTRING_LEN(dst);
    long size = argc > 3 && !NIL_P(argv[3]) ? NUM2LONG(argv[3]) : (NIL_P(src) ? 64 : RSTRING_LEN(src) * 4 + 64);
    int flags = 0;
    if (argc > 4) {
        if (HASH_P(argv[4])) {
            if (RTEST(rb_hash_aref(argv[4], ID2SYM(rb_intern("partial_input"))))) flags |= ECONV_PARTIAL_INPUT;
            if (RTEST(rb_hash_aref(argv[4], ID2SYM(rb_intern("after_output"))))) flags |= ECONV_AFTER_OUTPUT;
        } else if (!NIL_P(argv[4])) flags = NUM2INT(argv[4]);
    }
    rb_str_modify(dst);
    if (RSTRING_LEN(dst) < off) rb_str_resize(dst, off);
    rb_str_resize(dst, off + size);
    const unsigned char *sp = NIL_P(src) ? NULL : (const unsigned char *)RSTRING_PTR(src), *s0 = sp;
    const unsigned char *se = NIL_P(src) ? NULL : sp + RSTRING_LEN(src);
    unsigned char *ds = (unsigned char *)RSTRING_PTR(dst) + off, *dp = ds;
    rb_econv_result_t r = rb_econv_convert(c->ec, NIL_P(src) ? NULL : &sp, se, &dp, ds + size, flags);
    rb_str_set_len(dst, off + (dp - ds));
    if (c->ec->to >= 0) rb13_enc_set_idx(dst, c->ec->to);
    if (!NIL_P(src)) {
        /* a parte consumida sai da fonte */
        long used = sp - s0;
        VALUE rest = rb_str_new(RSTRING_PTR(src) + used, RSTRING_LEN(src) - used);
        rb_str_replace(src, rest);
    }
    static const char *const names[] = {"invalid_byte_sequence", "undefined_conversion", "destination_buffer_full",
                                        "source_buffer_empty", "finished", "after_output", "incomplete_input"};
    return ID2SYM(rb_intern(names[r]));
}
static VALUE conv_last_error(VALUE self) { return rb_econv_make_exception(conv_get(self)->ec); }
static VALUE conv_source_encoding(VALUE self) { return conv_get(self)->src_enc; }
static VALUE conv_destination_encoding(VALUE self) { return conv_get(self)->dst_enc; }
static VALUE conv_replacement(VALUE self) {
    rb_econv_t *ec = conv_get(self)->ec;
    if (!ec->repl) {
        unsigned char rb[16];
        int n;
        default_repl(ec, rb, &n);
        VALUE s = rb_str_new((const char *)rb, n);
        if (ec->to >= 0) rb13_enc_set_idx(s, ec->to);
        return s;
    }
    VALUE s = rb_str_new((const char *)ec->repl, (long)ec->repl_len);
    rb13_enc_set_idx(s, rb_enc_find_index(ec->repl_enc));
    return s;
}
static VALUE conv_set_replacement(VALUE self, VALUE r) {
    rb_econv_t *ec = conv_get(self)->ec;
    r = rb_str_to_str(r);
    if (rb_econv_set_replacement(ec, (const unsigned char *)RSTRING_PTR(r), (size_t)RSTRING_LEN(r), rb_enc_get(r)->name) < 0)
        rb_raise(eUndefConv, "replacement string can not be converted to %s", ec->dname);
    return r;
}
static VALUE conv_insert_output(VALUE self, VALUE s) {
    rb_econv_t *ec = conv_get(self)->ec;
    s = rb_str_to_str(s);
    if (rb_econv_insert_output(ec, (const unsigned char *)RSTRING_PTR(s), (size_t)RSTRING_LEN(s), rb_enc_get(s)->name) < 0)
        rb_raise(eUndefConv, "failed to insert output");
    return Qnil;
}
static VALUE conv_putback(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    rb_econv_t *ec = conv_get(self)->ec;
    int n = argc ? NUM2INT(argv[0]) : rb_econv_putbackable(ec);
    unsigned char b[8];
    if (n > 8) n = 8;
    rb_econv_putback(ec, b, n);
    return rb_str_new((const char *)b, n);
}
static VALUE conv_s_asciicompat(VALUE k, VALUE e) {
    (void)k;
    const char *r = rb_econv_asciicompat_encoding(rb_to_encoding(e)->name);
    return r ? rb_enc_from_encoding(rb_enc_find(r)) : Qnil;
}
static VALUE conv_s_search_convpath(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 2, 3);
    rb_encoding *s = rb_to_encoding(argv[0]), *d = rb_to_encoding(argv[1]);
    if (!rb_econv_has_convpath_p(s->name, d->name)) rb_exc_raise(rb_econv_open_exc(s->name, d->name, 0));
    VALUE a = rb_ary_new();
    if (s->ruby_encoding_index == ENCI_UTF8 || d->ruby_encoding_index == ENCI_UTF8)
        rb_ary_push(a, rb_assoc_new(rb_enc_from_encoding(s), rb_enc_from_encoding(d)));
    else {
        rb_ary_push(a, rb_assoc_new(rb_enc_from_encoding(s), rb_enc_from_encoding(rb_utf8_encoding())));
        rb_ary_push(a, rb_assoc_new(rb_enc_from_encoding(rb_utf8_encoding()), rb_enc_from_encoding(d)));
    }
    return a;
}
static VALUE errconv_attr(VALUE self, const char *n) { return rb_attr_get(self, rb_intern(n)); }
static VALUE errconv_src(VALUE self) { return errconv_attr(self, "source_encoding_name"); }
static VALUE errconv_dst(VALUE self) { return errconv_attr(self, "destination_encoding_name"); }
static VALUE errconv_src_enc(VALUE self) { VALUE n = errconv_src(self); return NIL_P(n) ? Qnil : rb_enc_from_encoding(rb_to_encoding(n)); }
static VALUE errconv_dst_enc(VALUE self) { VALUE n = errconv_dst(self); return NIL_P(n) ? Qnil : rb_enc_from_encoding(rb_to_encoding(n)); }
static VALUE errconv_bytes(VALUE self) { return errconv_attr(self, "error_bytes"); }
static VALUE errconv_char(VALUE self) {
    VALUE b = errconv_attr(self, "error_bytes"), s = errconv_src(self);
    if (NIL_P(b)) return Qnil;
    VALUE r = rb_str_dup(b);
    if (!NIL_P(s)) rb13_enc_set_idx(r, rb_enc_to_index(rb_to_encoding(s)));
    return r;
}

void rb13_init_encoding(void) {
    enc_boot();
    rb_cEncoding = rb_define_class("Encoding", rb_cObject);
    rb_undef_alloc_func(rb_cEncoding);
    rb_undef_method(RBASIC(rb_cEncoding)->klass, "new");
    rb_define_method(rb_cEncoding, "to_s", (VALUE(*)())enc_name, 0);
    rb_define_method(rb_cEncoding, "name", (VALUE(*)())enc_name, 0);
    rb_define_method(rb_cEncoding, "inspect", (VALUE(*)())enc_inspect, 0);
    rb_define_method(rb_cEncoding, "names", (VALUE(*)())enc_names, 0);
    rb_define_method(rb_cEncoding, "dummy?", (VALUE(*)())enc_dummy_m, 0);
    rb_define_method(rb_cEncoding, "ascii_compatible?", (VALUE(*)())enc_ascii_compat_m, 0);
    rb_define_method(rb_cEncoding, "replicate", (VALUE(*)())enc_replicate_m, 1);
    rb_define_singleton_method(rb_cEncoding, "list", (VALUE(*)())enc_s_list, 0);
    rb_define_singleton_method(rb_cEncoding, "name_list", (VALUE(*)())enc_s_name_list, 0);
    rb_define_singleton_method(rb_cEncoding, "aliases", (VALUE(*)())enc_s_aliases, 0);
    rb_define_singleton_method(rb_cEncoding, "find", (VALUE(*)())enc_s_find, 1);
    rb_define_singleton_method(rb_cEncoding, "compatible?", (VALUE(*)())enc_s_compatible, 2);
    rb_define_singleton_method(rb_cEncoding, "default_external", (VALUE(*)())enc_s_get_ext, 0);
    rb_define_singleton_method(rb_cEncoding, "default_external=", (VALUE(*)())enc_s_set_ext, 1);
    rb_define_singleton_method(rb_cEncoding, "default_internal", (VALUE(*)())enc_s_get_int, 0);
    rb_define_singleton_method(rb_cEncoding, "default_internal=", (VALUE(*)())enc_s_set_int, 1);
    rb_define_singleton_method(rb_cEncoding, "locale_charmap", (VALUE(*)())enc_s_locale_charmap, 0);
    /* constantes: o nome com '-' vira '_' e há a versão em maiúsculas */
    for (int i = 0; i < rb13_nencs; i++) {
        char buf[64];
        const char *n = rb13_encs[i]->name;
        size_t k = 0;
        for (; n[k] && k < sizeof buf - 1; k++) buf[k] = n[k] == '-' ? '_' : n[k];
        buf[k] = 0;
        VALUE e = rb_enc_from_encoding(rb13_encs[i]);
        if (buf[0] >= 'A' && buf[0] <= 'Z') rb_define_const(rb_cEncoding, buf, e);
        for (size_t j = 0; j < k; j++) buf[j] = (char)ascii_upper((unsigned char)buf[j]);
        if (!rb_const_defined_at(rb_cEncoding, rb_intern(buf))) rb_define_const(rb_cEncoding, buf, e);
    }
    for (int i = 0; i < naliases; i++) {
        char buf[64];
        const char *n = aliases[i].name;
        size_t k = 0;
        for (; n[k] && k < sizeof buf - 1; k++) buf[k] = (n[k] == '-' || n[k] == '.') ? '_' : (char)ascii_upper((unsigned char)n[k]);
        buf[k] = 0;
        if (buf[0] >= 'A' && buf[0] <= 'Z' && !rb_const_defined_at(rb_cEncoding, rb_intern(buf)))
            rb_define_const(rb_cEncoding, buf, rb_enc_from_encoding(rb13_encs[aliases[i].idx]));
    }
    rb_const_set(rb_cEncoding, rb_intern("CompatibilityError"), rb_eEncCompatError);
    rb_set_class_path_string(rb_eEncCompatError, rb_cEncoding, RB13_STR("CompatibilityError"));
    eUndefConv = rb_define_class_under(rb_cEncoding, "UndefinedConversionError", rb_eEncodingError);
    eInvalidSeq = rb_define_class_under(rb_cEncoding, "InvalidByteSequenceError", rb_eEncodingError);
    eConvNotFound = rb_define_class_under(rb_cEncoding, "ConverterNotFoundError", rb_eEncodingError);
    VALUE errs[2] = {eUndefConv, eInvalidSeq};
    for (int i = 0; i < 2; i++) {
        rb_define_method(errs[i], "source_encoding_name", (VALUE(*)())errconv_src, 0);
        rb_define_method(errs[i], "destination_encoding_name", (VALUE(*)())errconv_dst, 0);
        rb_define_method(errs[i], "source_encoding", (VALUE(*)())errconv_src_enc, 0);
        rb_define_method(errs[i], "destination_encoding", (VALUE(*)())errconv_dst_enc, 0);
    }
    rb_define_method(eUndefConv, "error_char", (VALUE(*)())errconv_char, 0);
    rb_define_method(eInvalidSeq, "error_bytes", (VALUE(*)())errconv_bytes, 0);
    VALUE C = rb_define_class_under(rb_cEncoding, "Converter", rb_cObject);
    rb_define_alloc_func(C, conv_alloc);
    rb_define_private_method(C, "initialize", (VALUE(*)())conv_init, -1);
    rb_define_method(C, "convert", (VALUE(*)())conv_convert, 1);
    rb_define_method(C, "finish", (VALUE(*)())conv_finish, 0);
    rb_define_method(C, "primitive_convert", (VALUE(*)())conv_primitive_convert, -1);
    rb_define_method(C, "last_error", (VALUE(*)())conv_last_error, 0);
    rb_define_method(C, "source_encoding", (VALUE(*)())conv_source_encoding, 0);
    rb_define_method(C, "destination_encoding", (VALUE(*)())conv_destination_encoding, 0);
    rb_define_method(C, "replacement", (VALUE(*)())conv_replacement, 0);
    rb_define_method(C, "replacement=", (VALUE(*)())conv_set_replacement, 1);
    rb_define_method(C, "insert_output", (VALUE(*)())conv_insert_output, 1);
    rb_define_method(C, "putback", (VALUE(*)())conv_putback, -1);
    rb_define_singleton_method(C, "asciicompat_encoding", (VALUE(*)())conv_s_asciicompat, 1);
    rb_define_singleton_method(C, "search_convpath", (VALUE(*)())conv_s_search_convpath, -1);
    static const struct { const char *n; int v; } cs[] = {
        {"INVALID_MASK", ECONV_INVALID_MASK}, {"INVALID_REPLACE", ECONV_INVALID_REPLACE}, {"UNDEF_MASK", ECONV_UNDEF_MASK},
        {"UNDEF_REPLACE", ECONV_UNDEF_REPLACE}, {"UNDEF_HEX_CHARREF", ECONV_UNDEF_HEX_CHARREF},
        {"PARTIAL_INPUT", ECONV_PARTIAL_INPUT}, {"AFTER_OUTPUT", ECONV_AFTER_OUTPUT},
        {"UNIVERSAL_NEWLINE_DECORATOR", ECONV_UNIVERSAL_NEWLINE_DECORATOR}, {"CRLF_NEWLINE_DECORATOR", ECONV_CRLF_NEWLINE_DECORATOR},
        {"CR_NEWLINE_DECORATOR", ECONV_CR_NEWLINE_DECORATOR}, {"XML_TEXT_DECORATOR", ECONV_XML_TEXT_DECORATOR},
        {"XML_ATTR_CONTENT_DECORATOR", ECONV_XML_ATTR_CONTENT_DECORATOR}, {"XML_ATTR_QUOTE_DECORATOR", ECONV_XML_ATTR_QUOTE_DECORATOR}};
    for (size_t i = 0; i < sizeof cs / sizeof cs[0]; i++) rb_define_const(C, cs[i].n, INT2FIX(cs[i].v));
}
