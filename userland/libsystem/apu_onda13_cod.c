/*
 * mOS libSystem — APR-util: codificações e resumos. base64 (as seis funções do apr_base64.h, com a mesma conta de
 * tamanho e a parada no primeiro caractere fora do alfabeto), MD4, MD5 (com tradução opcional por apr_xlate), o
 * MD5-crypt "$apr1$" do htpasswd, bcrypt "$2y$" (Blowfish com o custo exponencial), SHA-1 e "{SHA}", a validação de
 * senha que reconhece os quatro formatos, SipHash-c-d, UUID, a busca precompilada (Boyer-Moore-Horspool), datas do
 * HTTP/RFC 822, apr_xlate sobre o iconv do libSystem e a versão. Código original do mOS escrito a partir dos headers
 * públicos; as constantes do Blowfish são os dígitos hexadecimais de pi, calculados para este arquivo.
 */
#include "apu_onda13_int.h"

/* ================================================================ versão */
void apu_version(apr_version_t *pvsn) {
    if (!pvsn) return;
    pvsn->major = APU_MAJOR_VERSION;
    pvsn->minor = APU_MINOR_VERSION;
    pvsn->patch = APU_PATCH_VERSION;
    pvsn->is_dev = 0;
}
const char *apu_version_string(void) { return APU_VERSION_STRING; }

/* ================================================================ base64 */
static const char b64_alfa[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int b64_val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return 64;
}
int apr_base64_encode_len(int len) { return ((len + 2) / 3 * 4) + 1; }
int mos_apu13_b64(char *dst, const unsigned char *src, int n) {
    char *p = dst;
    int i;
    for (i = 0; i < n - 2; i += 3) {
        *p++ = b64_alfa[(src[i] >> 2) & 0x3f];
        *p++ = b64_alfa[((src[i] & 3) << 4) | (src[i + 1] >> 4)];
        *p++ = b64_alfa[((src[i + 1] & 0xf) << 2) | (src[i + 2] >> 6)];
        *p++ = b64_alfa[src[i + 2] & 0x3f];
    }
    if (i < n) {
        *p++ = b64_alfa[(src[i] >> 2) & 0x3f];
        if (i == n - 1) {
            *p++ = b64_alfa[(src[i] & 3) << 4];
            *p++ = '=';
        } else {
            *p++ = b64_alfa[((src[i] & 3) << 4) | (src[i + 1] >> 4)];
            *p++ = b64_alfa[(src[i + 1] & 0xf) << 2];
        }
        *p++ = '=';
    }
    *p++ = 0;
    return (int)(p - dst);        /* como no APR: conta o NUL */
}
int apr_base64_encode(char *coded_dst, const char *plain_src, int len_plain_src) {
    return mos_apu13_b64(coded_dst, (const unsigned char *)plain_src, len_plain_src);
}
int apr_base64_encode_binary(char *coded_dst, const unsigned char *plain_src, int len_plain_src) {
    return mos_apu13_b64(coded_dst, plain_src, len_plain_src);
}
int apr_base64_decode_len(const char *coded_src) {
    const unsigned char *p = (const unsigned char *)coded_src;
    while (b64_val(*p) <= 63) p++;
    int n = (int)(p - (const unsigned char *)coded_src);
    return ((n + 3) / 4) * 3 + 1;
}
int apr_base64_decode_binary(unsigned char *plain_dst, const char *coded_src) {
    const unsigned char *in = (const unsigned char *)coded_src, *p = in;
    while (b64_val(*p) <= 63) p++;
    int n = (int)(p - in);
    int total = ((n + 3) / 4) * 3;
    unsigned char *o = plain_dst;
    while (n > 4) {
        *o++ = (unsigned char)(b64_val(in[0]) << 2 | b64_val(in[1]) >> 4);
        *o++ = (unsigned char)(b64_val(in[1]) << 4 | b64_val(in[2]) >> 2);
        *o++ = (unsigned char)(b64_val(in[2]) << 6 | b64_val(in[3]));
        in += 4;
        n -= 4;
    }
    /* n == 1 seria erro: fica ignorado, como no APR */
    if (n > 1) *o++ = (unsigned char)(b64_val(in[0]) << 2 | b64_val(in[1]) >> 4);
    if (n > 2) *o++ = (unsigned char)(b64_val(in[1]) << 4 | b64_val(in[2]) >> 2);
    if (n > 3) *o++ = (unsigned char)(b64_val(in[2]) << 6 | b64_val(in[3]));
    total -= (4 - n) & 3;
    return total;
}
int apr_base64_decode(char *plain_dst, const char *coded_src) {
    int n = apr_base64_decode_binary((unsigned char *)plain_dst, coded_src);
    plain_dst[n] = 0;
    return n;
}

/* ================================================================ tradução por apr_xlate antes de resumir */
typedef void (*resumo_fn)(void *ctx, const unsigned char *d, apr_size_t n);
static apr_status_t resumir_traduzido(apr_xlate_t *x, void *ctx, resumo_fn f, const unsigned char *in, apr_size_t n) {
    if (!x) { f(ctx, in, n); return APR_SUCCESS; }
    unsigned char buf[256];
    while (n) {
        apr_size_t entra = n, sai = sizeof buf;
        apr_status_t st = apr_xlate_conv_buffer(x, (const char *)in, &entra, (char *)buf, &sai);
        if (st != APR_SUCCESS) return st;
        f(ctx, buf, sizeof buf - sai);
        if (entra == n) return APR_EGENERAL;     /* não andou: entrada que o conversor não aceita */
        in += n - entra;
        n = entra;
    }
    return APR_SUCCESS;
}

/* ================================================================ MD4 e MD5 (RFC 1320 e 1321) */
#define ROTL(x, c) (((x) << (c)) | ((x) >> (32 - (c))))
static void le32_dec(apr_uint32_t *w, const unsigned char *b) {
    for (int i = 0; i < 16; i++) w[i] = (apr_uint32_t)b[i * 4] | (apr_uint32_t)b[i * 4 + 1] << 8 | (apr_uint32_t)b[i * 4 + 2] << 16 | (apr_uint32_t)b[i * 4 + 3] << 24;
}
static void le32_enc(unsigned char *b, const apr_uint32_t *w, int n) {
    for (int i = 0; i < n; i++) { b[i * 4] = (unsigned char)w[i]; b[i * 4 + 1] = (unsigned char)(w[i] >> 8); b[i * 4 + 2] = (unsigned char)(w[i] >> 16); b[i * 4 + 3] = (unsigned char)(w[i] >> 24); }
}
static void md4_bloco(apr_uint32_t st[4], const unsigned char *blk) {
    apr_uint32_t x[16], a = st[0], b = st[1], c = st[2], d = st[3];
    le32_dec(x, blk);
#define F4(x, y, z) (((x) & (y)) | (~(x) & (z)))
#define G4(x, y, z) (((x) & (y)) | ((x) & (z)) | ((y) & (z)))
#define H4(x, y, z) ((x) ^ (y) ^ (z))
    static const int r1[4] = {3, 7, 11, 19}, r2[4] = {3, 5, 9, 13}, r3[4] = {3, 9, 11, 15};
    for (int i = 0; i < 16; i++) {
        apr_uint32_t t = a + F4(b, c, d) + x[i];
        t = ROTL(t, r1[i & 3]);
        a = d; d = c; c = b; b = t;
    }
    for (int i = 0; i < 16; i++) {
        int k = (i & 3) * 4 + (i >> 2);
        apr_uint32_t t = a + G4(b, c, d) + x[k] + 0x5a827999u;
        t = ROTL(t, r2[i & 3]);
        a = d; d = c; c = b; b = t;
    }
    static const int o3[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};
    for (int i = 0; i < 16; i++) {
        apr_uint32_t t = a + H4(b, c, d) + x[o3[i]] + 0x6ed9eba1u;
        t = ROTL(t, r3[i & 3]);
        a = d; d = c; c = b; b = t;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
}
static const apr_uint32_t md5_k[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
static const unsigned char md5_r[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                                        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
static void md5_bloco(apr_uint32_t st[4], const unsigned char *blk) {
    apr_uint32_t x[16], a = st[0], b = st[1], c = st[2], d = st[3];
    le32_dec(x, blk);
    for (int i = 0; i < 64; i++) {
        apr_uint32_t f;
        int g;
        if (i < 16) { f = (b & c) | (~b & d); g = i; }
        else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) & 15; }
        else { f = c ^ (b | ~d); g = (7 * i) & 15; }
        apr_uint32_t t = d;
        d = c;
        c = b;
        b = b + ROTL(a + f + md5_k[i] + x[g], md5_r[i]);
        a = t;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
}
/* MD4 e MD5 têm o mesmo contexto: state[4], count[2] em bits, buffer[64] */
typedef struct { apr_uint32_t state[4]; apr_uint32_t count[2]; unsigned char buffer[64]; apr_xlate_t *xlate; } ctx_md_t;
static void md_atualiza(ctx_md_t *c, const unsigned char *in, apr_size_t n, void (*bloco)(apr_uint32_t *, const unsigned char *)) {
    apr_size_t idx = (c->count[0] >> 3) & 63;
    apr_uint64_t bits = ((apr_uint64_t)c->count[1] << 32 | c->count[0]) + ((apr_uint64_t)n << 3);
    c->count[0] = (apr_uint32_t)bits;
    c->count[1] = (apr_uint32_t)(bits >> 32);
    apr_size_t falta = 64 - idx, i = 0;
    if (n >= falta) {
        memcpy(c->buffer + idx, in, falta);
        bloco(c->state, c->buffer);
        for (i = falta; i + 63 < n; i += 64) bloco(c->state, in + i);
        idx = 0;
    }
    memcpy(c->buffer + idx, in + i, n - i);
}
static void md_final(ctx_md_t *c, unsigned char digest[16], void (*bloco)(apr_uint32_t *, const unsigned char *)) {
    unsigned char bits[8];
    le32_enc(bits, c->count, 2);
    apr_size_t idx = (c->count[0] >> 3) & 63, pad = idx < 56 ? 56 - idx : 120 - idx;
    static const unsigned char enchimento[64] = {0x80};
    md_atualiza(c, enchimento, pad, bloco);
    md_atualiza(c, bits, 8, bloco);
    le32_enc(digest, c->state, 4);
    memset(c, 0, sizeof *c - sizeof(apr_xlate_t *));
}
static void md_inicia(ctx_md_t *c) {
    c->count[0] = c->count[1] = 0;
    c->state[0] = 0x67452301; c->state[1] = 0xefcdab89; c->state[2] = 0x98badcfe; c->state[3] = 0x10325476;
    c->xlate = 0;
}
static void md4_cb(void *c, const unsigned char *d, apr_size_t n) { md_atualiza(c, d, n, md4_bloco); }
static void md5_cb(void *c, const unsigned char *d, apr_size_t n) { md_atualiza(c, d, n, md5_bloco); }

apr_status_t apr_md4_init(apr_md4_ctx_t *context) { md_inicia((ctx_md_t *)context); return APR_SUCCESS; }
apr_status_t apr_md4_set_xlate(apr_md4_ctx_t *context, apr_xlate_t *xlate) {
    if (xlate) {
        int sb;
        apr_status_t st = apr_xlate_sb_get(xlate, &sb);
        if (st) return st;
        if (!sb) return APR_EINVAL;               /* o APR só aceita conversão de um byte para um byte */
    }
    context->xlate = xlate;
    return APR_SUCCESS;
}
apr_status_t apr_md4_update(apr_md4_ctx_t *context, const unsigned char *input, apr_size_t inputLen) {
    return resumir_traduzido(context->xlate, context, md4_cb, input, inputLen);
}
apr_status_t apr_md4_final(unsigned char digest[16], apr_md4_ctx_t *context) {
    md_final((ctx_md_t *)context, digest, md4_bloco);
    return APR_SUCCESS;
}
apr_status_t apr_md4(unsigned char digest[16], const unsigned char *input, apr_size_t inputLen) {
    apr_md4_ctx_t c;
    apr_md4_init(&c);
    apr_md4_update(&c, input, inputLen);
    return apr_md4_final(digest, &c);
}
apr_status_t apr_md5_init(apr_md5_ctx_t *context) { md_inicia((ctx_md_t *)context); return APR_SUCCESS; }
apr_status_t apr_md5_set_xlate(apr_md5_ctx_t *context, apr_xlate_t *xlate) {
    if (xlate) {
        int sb;
        apr_status_t st = apr_xlate_sb_get(xlate, &sb);
        if (st) return st;
        if (!sb) return APR_EINVAL;
    }
    context->xlate = xlate;
    return APR_SUCCESS;
}
apr_status_t apr_md5_update(apr_md5_ctx_t *context, const void *input, apr_size_t inputLen) {
    return resumir_traduzido(context->xlate, context, md5_cb, input, inputLen);
}
apr_status_t apr_md5_final(unsigned char digest[16], apr_md5_ctx_t *context) {
    md_final((ctx_md_t *)context, digest, md5_bloco);
    return APR_SUCCESS;
}
apr_status_t apr_md5(unsigned char digest[16], const void *input, apr_size_t inputLen) {
    apr_md5_ctx_t c;
    apr_md5_init(&c);
    md_atualiza((ctx_md_t *)&c, input, inputLen, md5_bloco);
    return apr_md5_final(digest, &c);
}

/* ================================================================ MD5-crypt "$apr1$" (htpasswd -m) */
static const char itoa64[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
static char *para64(char *s, apr_uint32_t v, int n) {
    while (--n >= 0) { *s++ = itoa64[v & 0x3f]; v >>= 6; }
    return s;
}
static void md5_raw(apr_md5_ctx_t *c, const void *d, apr_size_t n) { md_atualiza((ctx_md_t *)c, d, n, md5_bloco); }
apr_status_t apr_md5_encode(const char *pw, const char *salt, char *result, apr_size_t nbytes) {
    static const char magia[] = "$apr1$";
    const char *sp = salt, *ep;
    if (!strncmp(sp, magia, 6)) sp += 6;
    for (ep = sp; *ep && *ep != '$' && ep < sp + 8; ep++) ;
    apr_size_t sl = (apr_size_t)(ep - sp), pl = strlen(pw);
    apr_md5_ctx_t c, c1;
    unsigned char fin[16];
    apr_md5_init(&c);
    md5_raw(&c, pw, pl);
    md5_raw(&c, magia, 6);
    md5_raw(&c, sp, sl);
    apr_md5_init(&c1);
    md5_raw(&c1, pw, pl);
    md5_raw(&c1, sp, sl);
    md5_raw(&c1, pw, pl);
    apr_md5_final(fin, &c1);
    for (long l = (long)pl; l > 0; l -= 16) md5_raw(&c, fin, l > 16 ? 16 : (apr_size_t)l);
    memset(fin, 0, sizeof fin);
    for (apr_size_t i = pl; i; i >>= 1) md5_raw(&c, (i & 1) ? (const void *)fin : (const void *)pw, 1);
    apr_md5_final(fin, &c);
    for (int i = 0; i < 1000; i++) {
        apr_md5_init(&c1);
        if (i & 1) md5_raw(&c1, pw, pl); else md5_raw(&c1, fin, 16);
        if (i % 3) md5_raw(&c1, sp, sl);
        if (i % 7) md5_raw(&c1, pw, pl);
        if (i & 1) md5_raw(&c1, fin, 16); else md5_raw(&c1, pw, pl);
        apr_md5_final(fin, &c1);
    }
    char out[120], *p;
    memcpy(out, magia, 6);
    memcpy(out + 6, sp, sl);
    p = out + 6 + sl;
    *p++ = '$';
    p = para64(p, (apr_uint32_t)fin[0] << 16 | (apr_uint32_t)fin[6] << 8 | fin[12], 4);
    p = para64(p, (apr_uint32_t)fin[1] << 16 | (apr_uint32_t)fin[7] << 8 | fin[13], 4);
    p = para64(p, (apr_uint32_t)fin[2] << 16 | (apr_uint32_t)fin[8] << 8 | fin[14], 4);
    p = para64(p, (apr_uint32_t)fin[3] << 16 | (apr_uint32_t)fin[9] << 8 | fin[15], 4);
    p = para64(p, (apr_uint32_t)fin[4] << 16 | (apr_uint32_t)fin[10] << 8 | fin[5], 4);
    p = para64(p, fin[11], 2);
    *p = 0;
    if (nbytes) apr_cpystrn(result, out, nbytes - 1);
    memset(fin, 0, sizeof fin);
    return APR_SUCCESS;
}

/* ================================================================ SHA-1 (FIPS 180-1) */
static void sha1_bloco(apr_uint32_t h[5], const unsigned char *b) {
    apr_uint32_t w[80];
    for (int i = 0; i < 16; i++) w[i] = (apr_uint32_t)b[i * 4] << 24 | (apr_uint32_t)b[i * 4 + 1] << 16 | (apr_uint32_t)b[i * 4 + 2] << 8 | b[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = ROTL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    apr_uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        apr_uint32_t f, k;
        if (i < 20) { f = (bb & c) | (~bb & d); k = 0x5a827999; }
        else if (i < 40) { f = bb ^ c ^ d; k = 0x6ed9eba1; }
        else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8f1bbcdc; }
        else { f = bb ^ c ^ d; k = 0xca62c1d6; }
        apr_uint32_t t = ROTL(a, 5) + f + e + k + w[i];
        e = d; d = c; c = ROTL(bb, 30); bb = a; a = t;
    }
    h[0] += a; h[1] += bb; h[2] += c; h[3] += d; h[4] += e;
}
void apr_sha1_init(apr_sha1_ctx_t *c) {
    c->digest[0] = 0x67452301; c->digest[1] = 0xefcdab89; c->digest[2] = 0x98badcfe; c->digest[3] = 0x10325476; c->digest[4] = 0xc3d2e1f0;
    c->count_lo = c->count_hi = 0;
    c->local = 0;
}
void apr_sha1_update_binary(apr_sha1_ctx_t *c, const unsigned char *in, unsigned int n) {
    unsigned char *buf = (unsigned char *)c->data;
    apr_uint32_t lo = c->count_lo + (n << 3);
    if (lo < c->count_lo) c->count_hi++;
    c->count_lo = lo;
    c->count_hi += n >> 29;
    while (n) {
        unsigned int k = 64 - (unsigned)c->local;
        if (k > n) k = n;
        memcpy(buf + c->local, in, k);
        c->local += (int)k;
        in += k;
        n -= k;
        if (c->local == 64) { sha1_bloco(c->digest, buf); c->local = 0; }
    }
}
void apr_sha1_update(apr_sha1_ctx_t *c, const char *input, unsigned int n) {
    apr_sha1_update_binary(c, (const unsigned char *)input, n);    /* ASCII: sem tradução (só EBCDIC traduz) */
}
void apr_sha1_final(unsigned char digest[20], apr_sha1_ctx_t *c) {
    unsigned char *buf = (unsigned char *)c->data;
    apr_uint32_t lo = c->count_lo, hi = c->count_hi;
    buf[c->local++] = 0x80;
    if (c->local > 56) {
        memset(buf + c->local, 0, (apr_size_t)(64 - c->local));
        sha1_bloco(c->digest, buf);
        c->local = 0;
    }
    memset(buf + c->local, 0, (apr_size_t)(56 - c->local));
    for (int i = 0; i < 4; i++) { buf[56 + i] = (unsigned char)(hi >> (24 - 8 * i)); buf[60 + i] = (unsigned char)(lo >> (24 - 8 * i)); }
    sha1_bloco(c->digest, buf);
    for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) digest[i * 4 + j] = (unsigned char)(c->digest[i] >> (24 - 8 * j));
    memset(c, 0, sizeof *c);
}
void apr_sha1_base64(const char *clear, int len, char *out) {
    apr_sha1_ctx_t c;
    unsigned char d[20];
    apr_sha1_init(&c);
    apr_sha1_update(&c, clear, (unsigned)len);
    apr_sha1_final(d, &c);
    memcpy(out, APR_SHA1PW_ID, APR_SHA1PW_IDLEN);
    mos_apu13_b64(out + APR_SHA1PW_IDLEN, d, 20);
}

/* ================================================================ bcrypt (Blowfish com custo exponencial) */
static const apr_uint32_t pi_bf[1042] = {
#include "apu_onda13_pi.inc"
};
typedef struct { apr_uint32_t p[18]; apr_uint32_t s[4][256]; } bf_t;
static apr_uint32_t bf_f(const bf_t *b, apr_uint32_t x) {
    return ((b->s[0][x >> 24] + b->s[1][(x >> 16) & 0xff]) ^ b->s[2][(x >> 8) & 0xff]) + b->s[3][x & 0xff];
}
static void bf_cifra(const bf_t *b, apr_uint32_t *l, apr_uint32_t *r) {
    apr_uint32_t L = *l, R = *r;
    for (int i = 0; i < 16; i += 2) {
        L ^= b->p[i];
        R ^= bf_f(b, L);
        R ^= b->p[i + 1];
        L ^= bf_f(b, R);
    }
    L ^= b->p[16];
    R ^= b->p[17];
    *l = R;
    *r = L;
}
static apr_uint32_t bf_palavra(const unsigned char *d, apr_size_t n, apr_size_t *pos) {
    apr_uint32_t w = 0;
    for (int i = 0; i < 4; i++) { w = w << 8 | d[*pos]; *pos = (*pos + 1) % n; }
    return w;
}
/* expande a chave; com sal, o sal entra em cada par cifrado (EksBlowfish) */
static void bf_expande(bf_t *b, const unsigned char *sal, const unsigned char *chave, apr_size_t nchave) {
    apr_size_t pos = 0;
    for (int i = 0; i < 18; i++) b->p[i] ^= bf_palavra(chave, nchave, &pos);
    apr_uint32_t l = 0, r = 0;
    apr_size_t sp = 0;
    for (int i = 0; i < 18; i += 2) {
        if (sal) { l ^= bf_palavra(sal, 16, &sp); r ^= bf_palavra(sal, 16, &sp); }
        bf_cifra(b, &l, &r);
        b->p[i] = l;
        b->p[i + 1] = r;
    }
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 256; i += 2) {
            if (sal) { l ^= bf_palavra(sal, 16, &sp); r ^= bf_palavra(sal, 16, &sp); }
            bf_cifra(b, &l, &r);
            b->s[k][i] = l;
            b->s[k][i + 1] = r;
        }
}
static const char bf_alfa[] = "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
static void bf_cod64(char *o, const unsigned char *d, int n) {
    int i = 0;
    while (i < n) {
        unsigned c1 = d[i++];
        *o++ = bf_alfa[c1 >> 2];
        c1 = (c1 & 3) << 4;
        if (i >= n) { *o++ = bf_alfa[c1]; break; }
        unsigned c2 = d[i++];
        c1 |= c2 >> 4;
        *o++ = bf_alfa[c1];
        c1 = (c2 & 0x0f) << 2;
        if (i >= n) { *o++ = bf_alfa[c1]; break; }
        c2 = d[i++];
        c1 |= c2 >> 6;
        *o++ = bf_alfa[c1];
        *o++ = bf_alfa[c2 & 0x3f];
    }
    *o = 0;
}
static int bf_val(char c) {
    for (int i = 0; i < 64; i++) if (bf_alfa[i] == c) return i;
    return -1;
}
static int bf_dec64(unsigned char *d, int n, const char *s) {
    int i = 0;
    while (i < n) {
        int c1 = bf_val(*s++), c2 = bf_val(*s++);
        if (c1 < 0 || c2 < 0) return -1;
        d[i++] = (unsigned char)(c1 << 2 | (c2 & 0x30) >> 4);
        if (i >= n) break;
        int c3 = bf_val(*s++);
        if (c3 < 0) return -1;
        d[i++] = (unsigned char)((c2 & 0x0f) << 4 | (c3 & 0x3c) >> 2);
        if (i >= n) break;
        int c4 = bf_val(*s++);
        if (c4 < 0) return -1;
        d[i++] = (unsigned char)((c3 & 3) << 6 | c4);
    }
    return 0;
}
/* setting = "$2y$NN$" + 22 caracteres de sal; devolve 0 ou errno */
static int bf_crypt(const char *pw, const char *setting, char *out, apr_size_t out_len) {
    if (out_len < 7 + 22 + 31 + 1) return ERANGE;
    if (setting[0] != '$' || setting[1] != '2' || (setting[2] != 'a' && setting[2] != 'b' && setting[2] != 'y') || setting[3] != '$' ||
        setting[4] < '0' || setting[4] > '3' || setting[5] < '0' || setting[5] > '9' || setting[6] != '$')
        return EINVAL;
    int custo = (setting[4] - '0') * 10 + (setting[5] - '0');
    if (custo < 4 || custo > 31) return EINVAL;
    unsigned char sal[16];
    if (strlen(setting) < 29 || bf_dec64(sal, 16, setting + 7)) return EINVAL;
    unsigned char chave[72];
    apr_size_t nk = strlen(pw) + 1;               /* o NUL final entra na chave */
    if (nk > 72) nk = 72;
    memcpy(chave, pw, nk);
    bf_t *b = malloc(sizeof *b);
    if (!b) return ENOMEM;
    memcpy(b->p, pi_bf, sizeof b->p);
    memcpy(b->s, pi_bf + 18, sizeof b->s);
    bf_expande(b, sal, chave, nk);
    apr_uint64_t voltas = (apr_uint64_t)1 << custo;
    for (apr_uint64_t i = 0; i < voltas; i++) {
        bf_expande(b, 0, chave, nk);
        bf_expande(b, 0, sal, 16);
    }
    static const char texto[] = "OrpheanBeholderScryDoubt";
    apr_uint32_t cd[6];
    for (int i = 0; i < 6; i++) cd[i] = (apr_uint32_t)texto[i * 4] << 24 | (apr_uint32_t)texto[i * 4 + 1] << 16 | (apr_uint32_t)texto[i * 4 + 2] << 8 | (apr_uint32_t)texto[i * 4 + 3];
    for (int i = 0; i < 64; i++)
        for (int j = 0; j < 6; j += 2) bf_cifra(b, &cd[j], &cd[j + 1]);
    unsigned char h[24];
    for (int i = 0; i < 6; i++) { h[i * 4] = (unsigned char)(cd[i] >> 24); h[i * 4 + 1] = (unsigned char)(cd[i] >> 16); h[i * 4 + 2] = (unsigned char)(cd[i] >> 8); h[i * 4 + 3] = (unsigned char)cd[i]; }
    memset(b, 0, sizeof *b);
    free(b);
    memcpy(out, setting, 7);
    bf_cod64(out + 7, sal, 16);                   /* sal normalizado: 22 caracteres */
    bf_cod64(out + 29, h, 23);
    memset(chave, 0, sizeof chave);
    return 0;
}
apr_status_t apr_bcrypt_encode(const char *pw, unsigned int count, const unsigned char *salt, apr_size_t salt_len, char *out, apr_size_t out_len) {
    if (salt_len < 16 || (count && (count < 4 || count > 31))) return EINVAL;
    if (!count) count = 5;
    char setting[7 + 22 + 1];
    setting[0] = '$'; setting[1] = '2'; setting[2] = 'y'; setting[3] = '$';
    setting[4] = (char)('0' + count / 10); setting[5] = (char)('0' + count % 10); setting[6] = '$';
    bf_cod64(setting + 7, salt, 16);
    return bf_crypt(pw, setting, out, out_len);
}

apr_status_t apr_password_validate(const char *passwd, const char *hash) {
    char amostra[200];
    if (!strncmp(hash, "$apr1$", 6)) apr_md5_encode(passwd, hash, amostra, sizeof amostra);
    else if (!strncmp(hash, APR_SHA1PW_ID, APR_SHA1PW_IDLEN)) apr_sha1_base64(passwd, (int)strlen(passwd), amostra);
    else if (hash[0] == '$' && hash[1] == '2' && (hash[2] == 'a' || hash[2] == 'y') && hash[3] == '$') {
        int e = bf_crypt(passwd, hash, amostra, sizeof amostra);
        if (e) return e;
    } else {
        /* os outros formatos vão para o crypt(3) do sistema */
        const char *c = crypt(passwd, hash);
        if (!c) return APR_EMISMATCH;
        apr_cpystrn(amostra, c, sizeof amostra);
    }
    return strcmp(amostra, hash) ? APR_EMISMATCH : APR_SUCCESS;
}

/* ================================================================ SipHash-c-d */
static apr_uint64_t le64(const unsigned char *p) {
    apr_uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = v << 8 | p[i];
    return v;
}
#define ROTL64(x, b) (((x) << (b)) | ((x) >> (64 - (b))))
#define SIPROUND do { v0 += v1; v1 = ROTL64(v1, 13); v1 ^= v0; v0 = ROTL64(v0, 32); v2 += v3; v3 = ROTL64(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = ROTL64(v3, 21); v3 ^= v0; v2 += v1; v1 = ROTL64(v1, 17); v1 ^= v2; v2 = ROTL64(v2, 32); } while (0)
apr_uint64_t apr_siphash(const void *src, apr_size_t len, const unsigned char key[16], unsigned int c, unsigned int d) {
    const unsigned char *p = src;
    apr_uint64_t k0 = le64(key), k1 = le64(key + 8);
    apr_uint64_t v0 = k0 ^ 0x736f6d6570736575ULL, v1 = k1 ^ 0x646f72616e646f6dULL, v2 = k0 ^ 0x6c7967656e657261ULL, v3 = k1 ^ 0x7465646279746573ULL;
    apr_size_t i;
    for (i = 0; i + 8 <= len; i += 8) {
        apr_uint64_t m = le64(p + i);
        v3 ^= m;
        for (unsigned r = 0; r < c; r++) SIPROUND;
        v0 ^= m;
    }
    apr_uint64_t b = (apr_uint64_t)len << 56;
    for (apr_size_t j = 0; i + j < len; j++) b |= (apr_uint64_t)p[i + j] << (8 * j);
    v3 ^= b;
    for (unsigned r = 0; r < c; r++) SIPROUND;
    v0 ^= b;
    v2 ^= 0xff;
    for (unsigned r = 0; r < d; r++) SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}
static void para_le64(unsigned char out[8], apr_uint64_t v) { for (int i = 0; i < 8; i++) { out[i] = (unsigned char)v; v >>= 8; } }
void apr_siphash_auth(unsigned char out[8], const void *src, apr_size_t len, const unsigned char key[16], unsigned int c, unsigned int d) {
    para_le64(out, apr_siphash(src, len, key, c, d));
}
apr_uint64_t apr_siphash24(const void *src, apr_size_t len, const unsigned char key[16]) { return apr_siphash(src, len, key, 2, 4); }
void apr_siphash24_auth(unsigned char out[8], const void *src, apr_size_t len, const unsigned char key[16]) { para_le64(out, apr_siphash(src, len, key, 2, 4)); }
apr_uint64_t apr_siphash48(const void *src, apr_size_t len, const unsigned char key[16]) { return apr_siphash(src, len, key, 4, 8); }
void apr_siphash48_auth(unsigned char out[8], const void *src, apr_size_t len, const unsigned char key[16]) { para_le64(out, apr_siphash(src, len, key, 4, 8)); }

/* ================================================================ UUID */
void apr_uuid_get(apr_uuid_t *uuid) {
    if (apr_os_uuid_get(uuid->data) == APR_SUCCESS) return;
    /* sem o UUID do sistema: versão 4 a partir do gerador do APR */
    apr_generate_random_bytes(uuid->data, 16);
    uuid->data[6] = (unsigned char)((uuid->data[6] & 0x0f) | 0x40);
    uuid->data[8] = (unsigned char)((uuid->data[8] & 0x3f) | 0x80);
}
void apr_uuid_format(char *buffer, const apr_uuid_t *uuid) {
    static const char hx[] = "0123456789abcdef";
    char *p = buffer;
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-';
        *p++ = hx[uuid->data[i] >> 4];
        *p++ = hx[uuid->data[i] & 15];
    }
    *p = 0;
}
static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
apr_status_t apr_uuid_parse(apr_uuid_t *uuid, const char *s) {
    for (int i = 0; i < 36; i++) {
        char c = s[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != '-') return APR_BADARG; }
        else if (hexval(c) < 0) return APR_BADARG;
    }
    const char *p = s;
    for (int i = 0; i < 16; i++) {
        if (*p == '-') p++;
        uuid->data[i] = (unsigned char)(hexval(p[0]) << 4 | hexval(p[1]));
        p += 2;
    }
    return APR_SUCCESS;
}

/* ================================================================ busca precompilada (Boyer-Moore-Horspool) */
static const char *casa_vazio(const apr_strmatch_pattern *pt, const char *s, apr_size_t n) { (void)pt; (void)n; return s; }
static const char *casa_bmh(const apr_strmatch_pattern *pt, const char *s, apr_size_t n) {
    const apr_size_t *salto = pt->context;
    const char *fim = s + n, *pat = pt->pattern;
    apr_size_t m = pt->length;
    const char *q = s + m - 1;
    while (q < fim) {
        const char *ps = q, *pp = pat + m - 1;
        while (*ps == *pp) {
            if (pp == pat) return ps;
            ps--; pp--;
        }
        q += salto[(unsigned char)*q];
    }
    return 0;
}
static const char *casa_bmh_nocase(const apr_strmatch_pattern *pt, const char *s, apr_size_t n) {
    const apr_size_t *salto = pt->context;
    const char *fim = s + n, *pat = pt->pattern;
    apr_size_t m = pt->length;
    const char *q = s + m - 1;
    while (q < fim) {
        const char *ps = q, *pp = pat + m - 1;
        while (tolower((unsigned char)*ps) == tolower((unsigned char)*pp)) {
            if (pp == pat) return ps;
            ps--; pp--;
        }
        q += salto[tolower((unsigned char)*q)];
    }
    return 0;
}
const apr_strmatch_pattern *apr_strmatch_precompile(apr_pool_t *p, const char *s, int case_sensitive) {
    apr_strmatch_pattern *pt = apr_palloc(p, sizeof *pt);
    pt->pattern = s;
    pt->length = strlen(s);
    if (!pt->length) { pt->compare = casa_vazio; pt->context = 0; return pt; }
    apr_size_t *salto = apr_palloc(p, 256 * sizeof *salto);
    for (int i = 0; i < 256; i++) salto[i] = pt->length;
    for (apr_size_t i = 0; i + 1 < pt->length; i++) {
        unsigned char c = (unsigned char)s[i];
        if (case_sensitive) salto[c] = pt->length - i - 1;
        else salto[tolower(c)] = pt->length - i - 1;
    }
    pt->compare = case_sensitive ? casa_bmh : casa_bmh_nocase;
    pt->context = salto;
    return pt;
}

/* ================================================================ datas (apr_date.h) */
int apr_date_checkmask(const char *data, const char *mask) {
    for (int i = 0; i < 256; i++) {
        unsigned char d = (unsigned char)data[i];
        switch (mask[i]) {
        case '\0': return d == 0;
        case '*': return 1;
        case '@': if (!isupper(d)) return 0; break;
        case '$': if (!islower(d)) return 0; break;
        case '#': if (!isdigit(d)) return 0; break;
        case '&': if (!isxdigit(d)) return 0; break;
        case '~': if (d != ' ' && !isdigit(d)) return 0; break;
        default: if ((unsigned char)mask[i] != d) return 0; break;
        }
    }
    return 0;
}
#define D2(p) (((p)[0] - '0') * 10 + ((p)[1] - '0'))
static int mes_de(const char *m) {
    static const char meses[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    for (int i = 0; i < 12; i++) if (m[0] == meses[i * 3] && m[1] == meses[i * 3 + 1] && m[2] == meses[i * 3 + 2]) return i;
    return -1;
}
/* confere dia do mês e ano bissexto como o APR (tm_year conta desde 1900) */
static int dia_valido(int mday, int mon, int year) {
    if (mday <= 0 || mday > 31) return 0;
    if (mday == 31 && (mon == 3 || mon == 5 || mon == 8 || mon == 10)) return 0;
    if (mon == 1 && (mday > 29 || (mday == 29 && ((year & 3) || ((year % 100) == 0 && (year % 400) != 100))))) return 0;
    return 1;
}
apr_time_t apr_date_parse_http(const char *date) {
    apr_time_exp_t ds;
    const char *mon, *tim;
    if (!date) return APR_DATE_BAD;
    while (*date && isspace((unsigned char)*date)) date++;
    if (!*date) return APR_DATE_BAD;
    if (!(date = strchr(date, ' '))) return APR_DATE_BAD;
    date++;
    memset(&ds, 0, sizeof ds);
    if (apr_date_checkmask(date, "## @$$ #### ##:##:## *")) {          /* RFC 1123 */
        ds.tm_year = (D2(date + 7) - 19) * 100;
        if (ds.tm_year < 0) return APR_DATE_BAD;
        ds.tm_year += D2(date + 9);
        ds.tm_mday = D2(date);
        mon = date + 3; tim = date + 12;
    } else if (apr_date_checkmask(date, "##-@$$-## ##:##:## *")) {     /* RFC 850 */
        ds.tm_year = D2(date + 7);
        if (ds.tm_year < 70) ds.tm_year += 100;
        ds.tm_mday = D2(date);
        mon = date + 3; tim = date + 10;
    } else if (apr_date_checkmask(date, "@$$ ~# ##:##:## ####*")) {    /* asctime */
        ds.tm_year = (D2(date + 16) - 19) * 100;
        if (ds.tm_year < 0) return APR_DATE_BAD;
        ds.tm_year += D2(date + 18);
        ds.tm_mday = (date[4] == ' ' ? 0 : (date[4] - '0') * 10) + (date[5] - '0');
        mon = date; tim = date + 7;
    } else if (apr_date_checkmask(date, "# @$$ #### ##:##:## *")) {     /* RFC 1123 com dia de um dígito */
        ds.tm_year = (D2(date + 6) - 19) * 100;
        if (ds.tm_year < 0) return APR_DATE_BAD;
        ds.tm_year += D2(date + 8);
        ds.tm_mday = date[0] - '0';
        mon = date + 2; tim = date + 11;
    } else return APR_DATE_BAD;
    if (ds.tm_mday <= 0 || ds.tm_mday > 31) return APR_DATE_BAD;
    ds.tm_hour = D2(tim);
    ds.tm_min = D2(tim + 3);
    ds.tm_sec = D2(tim + 6);
    if (ds.tm_hour > 23 || ds.tm_min > 59 || ds.tm_sec > 61) return APR_DATE_BAD;
    int m = mes_de(mon);
    if (m < 0 || !dia_valido(ds.tm_mday, m, ds.tm_year)) return APR_DATE_BAD;
    ds.tm_mon = m;
    apr_time_t r;
    if (apr_time_exp_get(&r, &ds) != APR_SUCCESS) return APR_DATE_BAD;
    return r;
}
/* formatos do apr_date_parse_rfc: máscara, posição do dia, do mês e da hora, ano com 4 dígitos?, hora: 0 = HH:MM:SS,
 * 1 = HH:MM (segundos 0), 2 = " H:MM:SS" (hora de um dígito, a posição aponta o espaço antes dela) */
static const struct { const char *masc; signed char dia, mes, hora, ano4, ano, tipo; } fmt_rfc[] = {
    {"## @$$ #### ##:##:## *", 0, 3, 12, 1, 7, 0},      /* RFC 822 atualizado pelo 1123 */
    {"##-@$$-## ##:##:## *", 0, 3, 10, 0, 7, 0},        /* RFC 850 */
    {"@$$ ~# ##:##:## ####*", 4, 0, 7, 1, 16, 0},       /* asctime */
    {"# @$$ #### ##:##:## *", -1, 2, 11, 1, 6, 0},
    {"## @$$ ## ##:##:## *", 0, 3, 10, 0, 7, 0},        /* RFC 822 */
    {"# @$$ ## ##:##:## *", -1, 2, 9, 0, 6, 0},
    {"## @$$ ## ##:## *", 0, 3, 10, 0, 7, 1},           /* sem segundos */
    {"# @$$ ## ##:## *", -1, 2, 9, 0, 6, 1},
    {"## @$$ ## #:##:## *", 0, 3, 9, 0, 7, 2},          /* hora de um dígito */
    {"# @$$ ## #:##:## *", -1, 2, 8, 0, 6, 2},
    {"##-@$$-#### ##:##:## *", 0, 3, 12, 1, 7, 0},      /* RFC 850 com ano de quatro dígitos */
};
apr_time_t apr_date_parse_rfc(const char *date) {
    apr_time_exp_t ds;
    if (!date) return APR_DATE_BAD;
    while (*date && isspace((unsigned char)*date)) date++;
    if (!*date) return APR_DATE_BAD;
    if (!isdigit((unsigned char)*date)) {        /* o dia da semana é opcional */
        while (*date && !isspace((unsigned char)*date)) date++;
        if (!*date) return APR_DATE_BAD;
        date++;
    }
    unsigned f;
    for (f = 0; f < sizeof fmt_rfc / sizeof *fmt_rfc; f++) if (apr_date_checkmask(date, fmt_rfc[f].masc)) break;
    if (f == sizeof fmt_rfc / sizeof *fmt_rfc) return APR_DATE_BAD;
    memset(&ds, 0, sizeof ds);
    const char *y = date + fmt_rfc[f].ano, *tim = date + fmt_rfc[f].hora, *mon = date + fmt_rfc[f].mes;
    if (fmt_rfc[f].ano4) {
        ds.tm_year = (D2(y) - 19) * 100;
        if (ds.tm_year < 0) return APR_DATE_BAD;
        ds.tm_year += D2(y + 2);
    } else {
        ds.tm_year = D2(y);
        if (ds.tm_year < 70) ds.tm_year += 100;
    }
    if (fmt_rfc[f].dia < 0) ds.tm_mday = date[0] - '0';
    else if (f == 2) ds.tm_mday = (date[4] == ' ' ? 0 : (date[4] - '0') * 10) + (date[5] - '0');
    else ds.tm_mday = D2(date);
    if (ds.tm_mday <= 0 || ds.tm_mday > 31) return APR_DATE_BAD;
    ds.tm_hour = fmt_rfc[f].tipo == 2 ? tim[1] - '0' : D2(tim);
    ds.tm_min = D2(tim + 3);
    ds.tm_sec = fmt_rfc[f].tipo == 1 ? 0 : D2(tim + 6);
    if (ds.tm_hour > 23 || ds.tm_min > 59 || ds.tm_sec > 61) return APR_DATE_BAD;
    int m = mes_de(mon);
    if (m < 0 || !dia_valido(ds.tm_mday, m, ds.tm_year)) return APR_DATE_BAD;
    ds.tm_mon = m;
    /* fuso 9 caracteres depois da hora: "+hhmm"/"-hhmm" lido como número (hh = n/100, mm = n%100); o resto vale
     * como GMT. O asctime não tem fuso. */
    if (f != 2 && strlen(tim) >= 9) {
        const char *gmt = tim + 9;
        if (*gmt == '+' || *gmt == '-') {
            int n = 0;
            for (const char *q = gmt + 1; *q >= '0' && *q <= '9'; q++) n = n * 10 + (*q - '0');
            int off = (n / 100) * 3600 + (n % 100) * 60;
            ds.tm_gmtoff = *gmt == '-' ? -off : off;
        }
    }
    apr_time_t r;
    if (apr_time_exp_gmt_get(&r, &ds) != APR_SUCCESS) return APR_DATE_BAD;
    return r;
}

/* ================================================================ apr_xlate sobre o iconv */
typedef void *iconv_t_;
iconv_t_ iconv_open(const char *to, const char *from);
size_t iconv(iconv_t_ cd, char **in, size_t *inl, char **out, size_t *outl);
int iconv_close(iconv_t_ cd);
struct apr_xlate_t {
    apr_pool_t *pool;
    char *de, *para;
    iconv_t_ ic;
    unsigned char *tabela;        /* conversão de um byte para um byte: o iconv fica fechado */
};
static apr_status_t xlate_limpa(void *d) {
    apr_xlate_t *x = d;
    if (x->ic && x->ic != (iconv_t_)-1) { iconv_close(x->ic); x->ic = 0; }
    return APR_SUCCESS;
}
static const char *nome_pagina(const char *pg, apr_pool_t *p) {
    if (pg == APR_DEFAULT_CHARSET) return apr_os_default_encoding(p);
    if (pg == APR_LOCALE_CHARSET) return apr_os_locale_encoding(p);
    return pg;
}
/* se cada um dos 256 bytes vira exatamente um byte, guarda a tabela e fecha o iconv */
static void testa_um_byte(apr_xlate_t *x) {
    unsigned char t[256];
    for (int i = 0; i < 256; i++) {
        char in = (char)i, out[4], *pi = &in, *po = out;
        size_t ni = 1, no = sizeof out;
        size_t r = iconv(x->ic, &pi, &ni, &po, &no);
        if (r == (size_t)-1 || ni || sizeof out - no != 1) { iconv(x->ic, 0, 0, 0, 0); return; }
        t[i] = (unsigned char)out[0];
    }
    x->tabela = apr_palloc(x->pool, 256);
    memcpy(x->tabela, t, 256);
    iconv_close(x->ic);
    x->ic = 0;
}
apr_status_t apr_xlate_open(apr_xlate_t **convset, const char *topage, const char *frompage, apr_pool_t *pool) {
    *convset = 0;
    topage = nome_pagina(topage, pool);
    frompage = nome_pagina(frompage, pool);
    apr_xlate_t *x = apr_pcalloc(pool, sizeof *x);
    x->pool = pool;
    x->de = apr_pstrdup(pool, frompage);
    x->para = apr_pstrdup(pool, topage);
    if (!strcmp(topage, frompage)) {
        x->tabela = apr_palloc(pool, 256);
        for (int i = 0; i < 256; i++) x->tabela[i] = (unsigned char)i;
    } else {
        x->ic = iconv_open(topage, frompage);
        if (x->ic == (iconv_t_)-1) {
            x->ic = 0;
            return errno ? errno : EINVAL;
        }
        testa_um_byte(x);
    }
    if (x->ic) apr_pool_cleanup_register(pool, x, xlate_limpa, apr_pool_cleanup_null);
    *convset = x;
    return APR_SUCCESS;
}
apr_status_t apr_xlate_sb_get(apr_xlate_t *convset, int *onoff) {
    *onoff = convset->tabela != 0;
    return APR_SUCCESS;
}
apr_status_t apr_xlate_conv_buffer(apr_xlate_t *x, const char *inbuf, apr_size_t *inbytes_left, char *outbuf, apr_size_t *outbytes_left) {
    if (x->tabela) {
        if (!inbuf) return APR_SUCCESS;
        apr_size_t n = *inbytes_left < *outbytes_left ? *inbytes_left : *outbytes_left;
        for (apr_size_t i = 0; i < n; i++) outbuf[i] = (char)x->tabela[(unsigned char)inbuf[i]];
        *inbytes_left -= n;
        *outbytes_left -= n;
        return APR_SUCCESS;
    }
    if (!x->ic) return APR_EINVAL;
    char *pi = (char *)inbuf, *po = outbuf;
    size_t ni = inbuf ? *inbytes_left : 0, no = *outbytes_left;
    size_t r = iconv(x->ic, inbuf ? &pi : 0, inbuf ? &ni : 0, outbuf ? &po : 0, &no);
    if (inbuf) *inbytes_left = ni;
    *outbytes_left = no;
    if (r == (size_t)-1) {
        switch (errno) {
        case E2BIG: return APR_SUCCESS;          /* a saída encheu: o resto fica em inbytes_left */
        case EINVAL: return APR_INCOMPLETE;      /* sequência cortada no fim da entrada */
        case EILSEQ: return APR_EINVAL;
        default: return errno;
        }
    }
    return APR_SUCCESS;
}
apr_int32_t apr_xlate_conv_byte(apr_xlate_t *x, unsigned char inchar) {
    return x && x->tabela ? (apr_int32_t)x->tabela[inchar] : -1;
}
apr_status_t apr_xlate_close(apr_xlate_t *x) {
    if (x->ic) apr_pool_cleanup_run(x->pool, x, xlate_limpa);
    return APR_SUCCESS;
}
