/*
 * mOS libSystem — Kerberos.framework, parte 2: criptografia (RFC 3961/3962/4757) sobre o CommonCrypto do libSystem.
 * Tipos de cifra: aes128-cts-hmac-sha1-96 (17), aes256-cts-hmac-sha1-96 (18), arcfour-hmac (23) e arcfour-hmac-exp
 * (24). Somas: crc32 (1), rsa-md4 (2), rsa-md5 (7), sha1 (9), hmac-sha1-96-aes128/256 (15/16), hmac-md5-rc4 (-138).
 * DES e 3DES ficam de fora: o Kerberos do macOS também não os aceita mais (KRB5_PROG_ETYPE_NOSUPP).
 * Inclui a API antiga (krb5_encrypt_block: use_enctype, process_key, encrypt/decrypt, calculate/verify_checksum).
 */
#include "krb5_onda5.h"

void arc4random_buf(void *buf, size_t n);
int CCCrypt(u32 op, u32 alg, u32 options, const void *key, size_t klen, const void *iv, const void *in, size_t inlen,
            void *out, size_t avail, size_t *moved);
void CCHmac(u32 alg, const void *key, size_t klen, const void *d, size_t n, void *mac);
int CCKeyDerivationPBKDF(u32 alg, const char *pw, size_t pwlen, const u8 *salt, size_t saltlen, u32 prf, u32 rounds, u8 *dk, size_t dklen);
u8 *CC_MD4(const void *d, u32 n, u8 *md);
u8 *CC_MD5(const void *d, u32 n, u8 *md);
u8 *CC_SHA1(const void *d, u32 n, u8 *md);
enum { kCCEncrypt = 0, kCCDecrypt = 1, kCCAlgorithmAES = 0, kCCAlgorithmRC4 = 4, kCCOptionECBMode = 2,
       kCCHmacAlgSHA1 = 0, kCCHmacAlgMD5 = 1, kCCPBKDF2 = 2, kCCPRFHmacAlgSHA1 = 1 };
#define EINVAL_ 22
#define ENOMEM_ 12
#define KV5M_KEYBLOCK (-1760647421)
#define KV5M_CHECKSUM (-1760647420)
#define KV5M_ENC_DATA (-1760647418)

typedef struct { i32 et; u32 keylen, blocksize, ivlen; i32 cksum; } etinfo;
static const etinfo g_ets[] = {{17, 16, 16, 16, 15}, {18, 32, 16, 16, 16}, {23, 16, 1, 0, -138}, {24, 16, 1, 0, -138}};
static const etinfo *et_of(krb5_enctype e) {
    for (unsigned i = 0; i < sizeof g_ets / sizeof *g_ets; i++) if (g_ets[i].et == e) return &g_ets[i];
    return 0;
}
static int is_aes(krb5_enctype e) { return e == 17 || e == 18; }

/* ---- primitivas */
static void aes_ecb(const u8 *key, u32 kl, int dec, const u8 *in, u8 *out) {
    size_t moved = 0;
    CCCrypt(dec ? kCCDecrypt : kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, key, kl, 0, in, 16, out, 16, &moved);
}
static void rc4(const u8 *key, size_t kl, const u8 *in, size_t n, u8 *out) {
    size_t moved = 0;
    CCCrypt(kCCEncrypt, kCCAlgorithmRC4, 0, key, kl, 0, in, n, out, n, &moved);
}
static void hmac_sha1(const u8 *k, size_t kl, const u8 *d, size_t n, u8 *out20) { CCHmac(kCCHmacAlgSHA1, k, kl, d, n, out20); }
static void hmac_md5(const u8 *k, size_t kl, const u8 *d, size_t n, u8 *out16) { CCHmac(kCCHmacAlgMD5, k, kl, d, n, out16); }

/* n-fold da RFC 3961 (seção 5.1): rotações de 13 bits somadas em complemento de um */
static void nfold(const u8 *in, u32 inlen, u8 *out, u32 outlen) {
    u32 a = outlen, b = inlen;
    while (b) { u32 t = a % b; a = b; b = t; }
    u32 lcm = outlen / a * inlen;
    memset(out, 0, outlen);
    u32 byte = 0;
    for (long i = (long)lcm - 1; i >= 0; i--) {
        u32 msbit = (((inlen << 3) - 1) + (((inlen << 3) + 13) * ((u32)i / inlen)) + ((inlen - ((u32)i % inlen)) << 3)) % (inlen << 3);
        byte += (((u32)(in[((inlen - 1) - (msbit >> 3)) % inlen] << 8) | in[(inlen - (msbit >> 3)) % inlen]) >> ((msbit & 7) + 1)) & 0xff;
        byte += out[(u32)i % outlen];
        out[(u32)i % outlen] = (u8)(byte & 0xff);
        byte >>= 8;
    }
    if (byte)
        for (long i = (long)outlen - 1; i >= 0; i--) { byte += out[i]; out[i] = (u8)(byte & 0xff); byte >>= 8; }
}
/* DK(chave, constante) para AES: random-to-key é a identidade */
static void dk(const u8 *key, u32 kl, const u8 *cst, u32 cl, u8 *out) {
    u8 blk[16];
    nfold(cst, cl, blk, 16);
    for (u32 n = 0; n < kl; n += 16) {
        aes_ecb(key, kl, 0, blk, blk);
        memcpy(out + n, blk, kl - n < 16 ? kl - n : 16);
    }
}
static void derive(const krb5_keyblock *k, u32 usage, u8 tag, u8 *out) {
    u8 c[5] = {(u8)(usage >> 24), (u8)(usage >> 16), (u8)(usage >> 8), (u8)usage, tag};
    dk(k->contents, k->length, c, 5, out);
}
/* CBC com roubo de texto cifrado (RFC 3962, "CS3"): os dois últimos blocos trocados, o penúltimo truncado */
static void cts_enc(const u8 *key, u32 kl, u8 *iv, const u8 *in, size_t n, u8 *out) {
    size_t m = (n + 15) / 16;
    u8 prev[16], *c = malloc(m * 16);
    if (!c) return;
    memcpy(prev, iv, 16);
    for (size_t i = 0; i < m; i++) {
        u8 blk[16] = {0};
        size_t k = n - i * 16 < 16 ? n - i * 16 : 16;
        memcpy(blk, in + i * 16, k);
        for (int j = 0; j < 16; j++) blk[j] ^= prev[j];
        aes_ecb(key, kl, 0, blk, c + i * 16);
        memcpy(prev, c + i * 16, 16);
    }
    if (m == 1) { memcpy(out, c, 16); memcpy(iv, c, 16); free(c); return; }
    size_t r = n - 16 * (m - 1);
    memcpy(out, c, (m - 2) * 16);
    memcpy(out + (m - 2) * 16, c + (m - 1) * 16, 16);
    memcpy(out + (m - 1) * 16, c + (m - 2) * 16, r);
    memcpy(iv, c + (m - 1) * 16, 16);
    free(c);
}
static int cts_dec(const u8 *key, u32 kl, u8 *iv, const u8 *in, size_t n, u8 *out) {
    if (n < 16) return -1;
    u8 prev[16], d[16];
    memcpy(prev, iv, 16);
    size_t m = (n + 15) / 16;
    if (m == 1) {
        aes_ecb(key, kl, 1, in, d);
        for (int j = 0; j < 16; j++) out[j] = d[j] ^ prev[j];
        memcpy(iv, in, 16);
        return 0;
    }
    for (size_t i = 0; i + 2 < m; i++) {
        aes_ecb(key, kl, 1, in + i * 16, d);
        for (int j = 0; j < 16; j++) out[i * 16 + j] = d[j] ^ prev[j];
        memcpy(prev, in + i * 16, 16);
    }
    size_t r = n - 16 * (m - 1);
    const u8 *cn = in + (m - 2) * 16, *tail = in + (m - 1) * 16;
    u8 full[16], last[16];
    aes_ecb(key, kl, 1, cn, d);
    memcpy(full, tail, r);
    memcpy(full + r, d + r, 16 - r);
    for (size_t j = 0; j < r; j++) last[j] = d[j] ^ tail[j];
    aes_ecb(key, kl, 1, full, d);
    for (int j = 0; j < 16; j++) out[(m - 2) * 16 + j] = d[j] ^ prev[j];
    memcpy(out + (m - 1) * 16, last, r);
    memcpy(iv, cn, 16);
    return 0;
}

/* ---- tamanhos */
krb5_error_code krb5_c_block_size(krb5_context c, krb5_enctype e, size_t *bs) {
    (void)c;
    const etinfo *t = et_of(e);
    if (!t) return KRB5_BAD_ENCTYPE;
    if (bs) *bs = t->blocksize;
    return 0;
}
krb5_error_code krb5_c_encrypt_length(krb5_context c, krb5_enctype e, size_t in, size_t *len) {
    (void)c;
    const etinfo *t = et_of(e);
    if (!t) return KRB5_BAD_ENCTYPE;
    if (len) *len = is_aes(e) ? 16 + in + 12 : 16 + 8 + in;
    return 0;
}
krb5_boolean krb5_c_valid_enctype(krb5_enctype e) { return et_of(e) != 0; }
krb5_error_code krb5_c_enctype_compare(krb5_context c, krb5_enctype a, krb5_enctype b, krb5_boolean *similar) {
    (void)c;
    if (!et_of(a) || !et_of(b)) return KRB5_BAD_ENCTYPE;
    if (similar) *similar = a == b || (!is_aes(a) && !is_aes(b));          /* as duas arcfour usam a mesma chave */
    return 0;
}

/* ---- usos de chave do arcfour (RFC 4757: 3 e 9 viram 8, 23 vira 13) */
static u32 ms_usage(u32 u) { return u == 3 || u == 9 ? 8 : u == 23 ? 13 : u; }
static void rc4_k1(const krb5_keyblock *k, u32 usage, u8 *k1, u8 *k2) {
    u32 t = ms_usage(usage);
    u8 le[4] = {(u8)t, (u8)(t >> 8), (u8)(t >> 16), (u8)(t >> 24)};
    if (k->enctype == 24) {
        u8 l40[14] = {'f', 'o', 'r', 't', 'y', 'b', 'i', 't', 's', 0, le[0], le[1], le[2], le[3]};
        hmac_md5(k->contents, k->length, l40, 14, k1);
    } else hmac_md5(k->contents, k->length, le, 4, k1);
    memcpy(k2, k1, 16);
    if (k->enctype == 24) memset(k1 + 7, 0xab, 9);
}

krb5_error_code krb5_c_encrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage usage, const krb5_data *state,
                               const krb5_data *in, krb5_enc_data *out) {
    (void)c;
    if (!key || !in || !out) return EINVAL_;
    const etinfo *t = et_of(key->enctype);
    if (!t) return KRB5_BAD_ENCTYPE;
    if (key->length != t->keylen) return KRB5_BAD_KEYSIZE;
    size_t need;
    krb5_c_encrypt_length(c, key->enctype, in->length, &need);
    if (out->ciphertext.length < need) return KRB5_BAD_MSIZE;
    u8 *p = malloc(in->length + 16);
    if (!p) return ENOMEM_;
    if (is_aes(key->enctype)) {
        u8 ke[32], ki[32], iv[16] = {0}, h[20];
        if (state && state->data && state->length == 16) memcpy(iv, state->data, 16);
        derive(key, (u32)usage, 0xAA, ke);
        derive(key, (u32)usage, 0x55, ki);
        arc4random_buf(p, 16);
        memcpy(p + 16, in->data, in->length);
        size_t n = in->length + 16;
        cts_enc(ke, key->length, iv, p, n, (u8 *)out->ciphertext.data);
        hmac_sha1(ki, key->length, p, n, h);
        memcpy(out->ciphertext.data + n, h, 12);
        if (state && state->data && state->length == 16) memcpy(state->data, iv, 16);
        memset(ke, 0, sizeof ke); memset(ki, 0, sizeof ki);
    } else {
        u8 k1[16], k2[16], k3[16], ck[16];
        rc4_k1(key, (u32)usage, k1, k2);
        arc4random_buf(p, 8);
        memcpy(p + 8, in->data, in->length);
        size_t n = in->length + 8;
        hmac_md5(k2, 16, p, n, ck);
        hmac_md5(k1, 16, ck, 16, k3);
        memcpy(out->ciphertext.data, ck, 16);
        rc4(k3, 16, p, n, (u8 *)out->ciphertext.data + 16);
        memset(k1, 0, 16); memset(k3, 0, 16);
    }
    memset(p, 0, in->length + 16);
    free(p);
    out->magic = KV5M_ENC_DATA;
    out->enctype = key->enctype;
    out->ciphertext.length = (unsigned)need;
    return 0;
}
krb5_error_code krb5_c_decrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage usage, const krb5_data *state,
                               const krb5_enc_data *in, krb5_data *out) {
    (void)c;
    if (!key || !in || !out) return EINVAL_;
    const etinfo *t = et_of(key->enctype);
    if (!t) return KRB5_BAD_ENCTYPE;
    if (in->enctype && in->enctype != key->enctype) return KRB5_BAD_ENCTYPE;
    if (key->length != t->keylen) return KRB5_BAD_KEYSIZE;
    size_t n = in->ciphertext.length;
    const u8 *cin = (const u8 *)in->ciphertext.data;
    if (is_aes(key->enctype)) {
        if (n < 16 + 12) return KRB5_BAD_MSIZE;
        size_t cl = n - 12;
        if (out->length < cl - 16) return KRB5_BAD_MSIZE;
        u8 ke[32], ki[32], iv[16] = {0}, h[20];
        if (state && state->data && state->length == 16) memcpy(iv, state->data, 16);
        derive(key, (u32)usage, 0xAA, ke);
        derive(key, (u32)usage, 0x55, ki);
        u8 *p = malloc(cl);
        if (!p) return ENOMEM_;
        cts_dec(ke, key->length, iv, cin, cl, p);
        hmac_sha1(ki, key->length, p, cl, h);
        int bad = 0;
        for (int j = 0; j < 12; j++) bad |= h[j] ^ cin[cl + j];
        if (bad) { free(p); return KRB5KRB_AP_ERR_BAD_INTEGRITY; }
        memcpy(out->data, p + 16, cl - 16);
        out->length = (unsigned)(cl - 16);
        if (state && state->data && state->length == 16) memcpy(state->data, iv, 16);
        memset(p, 0, cl); free(p);
    } else {
        if (n < 16 + 8) return KRB5_BAD_MSIZE;
        if (out->length < n - 24) return KRB5_BAD_MSIZE;
        u8 k1[16], k2[16], k3[16], ck[16];
        rc4_k1(key, (u32)usage, k1, k2);
        hmac_md5(k1, 16, cin, 16, k3);
        u8 *p = malloc(n - 16);
        if (!p) return ENOMEM_;
        rc4(k3, 16, cin + 16, n - 16, p);
        hmac_md5(k2, 16, p, n - 16, ck);
        int bad = 0;
        for (int j = 0; j < 16; j++) bad |= ck[j] ^ cin[j];
        if (bad) { free(p); return KRB5KRB_AP_ERR_BAD_INTEGRITY; }
        memcpy(out->data, p + 8, n - 24);
        out->length = (unsigned)(n - 24);
        memset(p, 0, n - 16); free(p);
    }
    return 0;
}
krb5_error_code krb5_c_init_state(krb5_context c, const krb5_keyblock *key, krb5_keyusage usage, krb5_data *st) {
    (void)c; (void)usage;
    if (!key || !st) return EINVAL_;
    const etinfo *t = et_of(key->enctype);
    if (!t) return KRB5_BAD_ENCTYPE;
    st->length = is_aes(key->enctype) ? 16 : 0;
    st->data = calloc(1, st->length ? st->length : 1);
    return st->data ? 0 : ENOMEM_;
}
krb5_error_code krb5_c_free_state(krb5_context c, const krb5_keyblock *key, krb5_data *st) {
    (void)c; (void)key;
    if (!st) return EINVAL_;
    free(st->data);
    st->data = 0; st->length = 0;
    return 0;
}

/* ---- chaves */
static void utf8_to_utf16le(const u8 *s, size_t n, u8 **out, size_t *on) {
    u8 *o = malloc(n * 4 + 2);
    size_t k = 0;
    if (!o) { *out = 0; *on = 0; return; }
    for (size_t i = 0; i < n;) {
        u32 cp = s[i];
        int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
        if (extra && i + (size_t)extra < n + 0) {
            cp &= 0x3F >> extra;
            for (int j = 1; j <= extra && i + (size_t)j < n; j++) cp = cp << 6 | (s[i + (size_t)j] & 0x3F);
        }
        i += (size_t)extra + 1;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            u32 hi = 0xD800 | (cp >> 10), lo = 0xDC00 | (cp & 0x3FF);
            o[k++] = (u8)hi; o[k++] = (u8)(hi >> 8); o[k++] = (u8)lo; o[k++] = (u8)(lo >> 8);
        } else { o[k++] = (u8)cp; o[k++] = (u8)(cp >> 8); }
    }
    *out = o; *on = k;
}
krb5_error_code krb5_c_string_to_key_with_params(krb5_context c, krb5_enctype e, const krb5_data *str, const krb5_data *salt,
                                                 const krb5_data *params, krb5_keyblock *key) {
    (void)c;
    if (!str || !key) return EINVAL_;
    const etinfo *t = et_of(e);
    if (!t) return KRB5_BAD_ENCTYPE;
    u8 *buf = malloc(t->keylen);
    if (!buf) return ENOMEM_;
    if (is_aes(e)) {
        u32 iter = 4096;
        if (params && params->length) {
            if (params->length != 4) { free(buf); return -1765328143; }   /* KRB5_ERR_BAD_S2K_PARAMS */
            const u8 *pp = (const u8 *)params->data;
            iter = (u32)pp[0] << 24 | (u32)pp[1] << 16 | (u32)pp[2] << 8 | pp[3];
            if (!iter) { free(buf); return -1765328143; }
        }
        u8 tkey[32];
        CCKeyDerivationPBKDF(kCCPBKDF2, str->data, str->length, salt ? (const u8 *)salt->data : (const u8 *)"",
                             salt ? salt->length : 0, kCCPRFHmacAlgSHA1, iter, tkey, t->keylen);
        dk(tkey, t->keylen, (const u8 *)"kerberos", 8, buf);
        memset(tkey, 0, sizeof tkey);
    } else {
        u8 *u = 0; size_t un = 0;
        utf8_to_utf16le((const u8 *)str->data, str->length, &u, &un);
        if (!u) { free(buf); return ENOMEM_; }
        CC_MD4(u, (u32)un, buf);
        memset(u, 0, un); free(u);
    }
    key->magic = KV5M_KEYBLOCK;
    key->enctype = e;
    key->length = t->keylen;
    key->contents = buf;
    return 0;
}
krb5_error_code krb5_c_string_to_key(krb5_context c, krb5_enctype e, const krb5_data *str, const krb5_data *salt, krb5_keyblock *key) {
    return krb5_c_string_to_key_with_params(c, e, str, salt, 0, key);
}
krb5_error_code krb5_c_make_random_key(krb5_context c, krb5_enctype e, krb5_keyblock *key) {
    (void)c;
    if (!key) return EINVAL_;
    const etinfo *t = et_of(e);
    if (!t) return KRB5_BAD_ENCTYPE;
    key->contents = malloc(t->keylen);
    if (!key->contents) return ENOMEM_;
    arc4random_buf(key->contents, t->keylen);
    key->magic = KV5M_KEYBLOCK;
    key->enctype = e;
    key->length = t->keylen;
    return 0;
}
/* números aleatórios: o gerador do sistema (arc4random, semeado pelo kernel) atende; entropia de fora não é misturada
 * nele, então add_entropy/seed só conferem os argumentos, como o Kerberos do macOS com o gerador do sistema */
krb5_error_code krb5_c_random_make_octets(krb5_context c, krb5_data *d) {
    (void)c;
    if (!d || (d->length && !d->data)) return EINVAL_;
    arc4random_buf(d->data, d->length);
    return 0;
}
krb5_error_code krb5_c_random_add_entropy(krb5_context c, unsigned int src, const krb5_data *d) {
    (void)c;
    if (!d || src > 16) return EINVAL_;
    return 0;
}
krb5_error_code krb5_c_random_seed(krb5_context c, krb5_data *d) { return krb5_c_random_add_entropy(c, 0, d); }
krb5_error_code krb5_c_random_os_entropy(krb5_context c, int strong, int *ok) {
    (void)c; (void)strong;
    if (ok) *ok = 1;
    return 0;
}

/* ---- somas de verificação */
static u32 crc_table[256];
static void crc_init(void) {
    if (crc_table[1]) return;
    for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_table[i] = c; }
}
static u32 mit_crc32(const u8 *d, size_t n) {          /* a do MIT: valor inicial 0 e sem o xor final */
    crc_init();
    u32 c = 0;
    for (size_t i = 0; i < n; i++) c = crc_table[(c ^ d[i]) & 0xff] ^ (c >> 8);
    return c;
}
typedef struct { i32 type; u32 len; int keyed, coll, enc; } ckinfo;
static const ckinfo g_cks[] = {{1, 4, 0, 0, 0}, {2, 16, 0, 1, 0}, {7, 16, 0, 1, 0}, {9, 20, 0, 1, 0},
                               {15, 12, 1, 1, 17}, {16, 12, 1, 1, 18}, {-138, 16, 1, 1, 23}};
static const ckinfo *ck_of(krb5_cksumtype t) {
    for (unsigned i = 0; i < sizeof g_cks / sizeof *g_cks; i++) if (g_cks[i].type == t) return &g_cks[i];
    return 0;
}
krb5_boolean krb5_c_valid_cksumtype(krb5_cksumtype t) { return ck_of(t) != 0; }
krb5_boolean krb5_c_is_keyed_cksum(krb5_cksumtype t) { const ckinfo *k = ck_of(t); return k && k->keyed; }
krb5_boolean krb5_c_is_coll_proof_cksum(krb5_cksumtype t) { const ckinfo *k = ck_of(t); return k && k->coll; }
krb5_error_code krb5_c_checksum_length(krb5_context c, krb5_cksumtype t, size_t *len) {
    (void)c;
    const ckinfo *k = ck_of(t);
    if (!k) return KRB5_BAD_ENCTYPE;
    if (len) *len = k->len;
    return 0;
}
size_t krb5_checksum_size(krb5_context c, krb5_cksumtype t) { size_t n = 0; krb5_c_checksum_length(c, t, &n); return n; }
krb5_error_code krb5_c_keyed_checksum_types(krb5_context c, krb5_enctype e, unsigned int *count, krb5_cksumtype **out) {
    (void)c;
    if (!count || !out) return EINVAL_;
    const etinfo *t = et_of(e);
    *count = 0; *out = 0;
    if (!t) return KRB5_BAD_ENCTYPE;
    *out = malloc(sizeof(krb5_cksumtype));
    if (!*out) return ENOMEM_;
    (*out)[0] = t->cksum;
    *count = 1;
    return 0;
}
static krb5_error_code checksum_raw(krb5_cksumtype t, const krb5_keyblock *key, krb5_keyusage usage, const u8 *d, size_t n, u8 *out) {
    switch (t) {
    case 1: { u32 v = mit_crc32(d, n); out[0] = (u8)v; out[1] = (u8)(v >> 8); out[2] = (u8)(v >> 16); out[3] = (u8)(v >> 24); return 0; }
    case 2: CC_MD4(d, (u32)n, out); return 0;
    case 7: CC_MD5(d, (u32)n, out); return 0;
    case 9: CC_SHA1(d, (u32)n, out); return 0;
    case 15: case 16: {
        if (!key || !is_aes(key->enctype) || key->length != (t == 15 ? 16u : 32u)) return KRB5_BAD_ENCTYPE;
        u8 kc[32], h[20];
        derive(key, (u32)usage, 0x99, kc);
        hmac_sha1(kc, key->length, d, n, h);
        memcpy(out, h, 12);
        memset(kc, 0, sizeof kc);
        return 0;
    }
    case -138: {
        if (!key || key->length != 16 || (key->enctype != 23 && key->enctype != 24)) return KRB5_BAD_ENCTYPE;
        u8 ks[16], md[16];
        hmac_md5(key->contents, 16, (const u8 *)"signaturekey", 13, ks);
        u32 u = ms_usage((u32)usage);
        u8 *b = malloc(n + 4);
        if (!b) return ENOMEM_;
        b[0] = (u8)u; b[1] = (u8)(u >> 8); b[2] = (u8)(u >> 16); b[3] = (u8)(u >> 24);
        memcpy(b + 4, d, n);
        CC_MD5(b, (u32)(n + 4), md);
        free(b);
        hmac_md5(ks, 16, md, 16, out);
        return 0;
    }
    }
    return KRB5_PROG_SUMTYPE_NOSUPP;
}
krb5_error_code krb5_c_make_checksum(krb5_context c, krb5_cksumtype t, const krb5_keyblock *key, krb5_keyusage usage,
                                    const krb5_data *in, krb5_checksum *ck) {
    (void)c;
    if (!in || !ck) return EINVAL_;
    if (t == 0) {                                                  /* 0 = a soma obrigatória do tipo da chave */
        const etinfo *e = key ? et_of(key->enctype) : 0;
        if (!e) return KRB5_BAD_ENCTYPE;
        t = e->cksum;
    }
    const ckinfo *k = ck_of(t);
    if (!k) return KRB5_BAD_ENCTYPE;
    if (k->keyed && !key) return EINVAL_;
    u8 *out = malloc(k->len);
    if (!out) return ENOMEM_;
    krb5_error_code rc = checksum_raw(t, key, usage, (const u8 *)in->data, in->length, out);
    if (rc) { free(out); return rc; }
    ck->magic = KV5M_CHECKSUM;
    ck->checksum_type = t;
    ck->length = k->len;
    ck->contents = out;
    return 0;
}
krb5_error_code krb5_c_verify_checksum(krb5_context c, const krb5_keyblock *key, krb5_keyusage usage, const krb5_data *d,
                                      const krb5_checksum *ck, krb5_boolean *valid) {
    if (!d || !ck || !valid) return EINVAL_;
    *valid = 0;
    krb5_checksum mine;
    krb5_error_code rc = krb5_c_make_checksum(c, ck->checksum_type, key, usage, d, &mine);
    if (rc) return rc;
    *valid = mine.length == ck->length && !memcmp(mine.contents, ck->contents, ck->length);
    free(mine.contents);
    return 0;
}

/* ===================================================================================================== API antiga */
krb5_error_code krb5_use_enctype(krb5_context c, krb5_encrypt_block *eb, krb5_enctype e) {
    (void)c;
    if (!eb) return EINVAL_;
    if (!et_of(e)) return KRB5_PROG_ETYPE_NOSUPP;
    eb->crypto_entry = e;
    return 0;
}
krb5_enctype krb5_eblock_enctype(krb5_context c, const krb5_encrypt_block *eb) { (void)c; return eb ? eb->crypto_entry : 0; }
size_t krb5_encrypt_size(size_t length, krb5_enctype e) { size_t n = 0; return krb5_c_encrypt_length(0, e, length, &n) ? (size_t)-1 : n; }
krb5_error_code krb5_process_key(krb5_context c, krb5_encrypt_block *eb, const krb5_keyblock *key) {
    if (!eb || !key) return EINVAL_;
    eb->key = (krb5_keyblock *)key;
    (void)c;
    return 0;
}
krb5_error_code krb5_finish_key(krb5_context c, krb5_encrypt_block *eb) { (void)c; if (eb) eb->key = 0; return 0; }
krb5_error_code krb5_string_to_key(krb5_context c, const krb5_encrypt_block *eb, krb5_keyblock *key, const krb5_data *d, const krb5_data *salt) {
    if (!eb) return EINVAL_;
    return krb5_c_string_to_key(c, eb->crypto_entry, d, salt, key);
}
/* o "estado" do gerador da API antiga é só o tipo de cifra a usar */
krb5_error_code krb5_init_random_key(krb5_context c, const krb5_encrypt_block *eb, const krb5_keyblock *seed, krb5_pointer *ptr) {
    (void)c; (void)seed;
    if (!eb || !ptr) return EINVAL_;
    krb5_enctype *e = malloc(sizeof *e);
    if (!e) return ENOMEM_;
    *e = eb->crypto_entry;
    *ptr = e;
    return 0;
}
krb5_error_code krb5_random_key(krb5_context c, const krb5_encrypt_block *eb, krb5_pointer ptr, krb5_keyblock **out) {
    if (!eb || !out) return EINVAL_;
    krb5_keyblock *k = calloc(1, sizeof *k);
    if (!k) return ENOMEM_;
    krb5_error_code rc = krb5_c_make_random_key(c, ptr ? *(krb5_enctype *)ptr : eb->crypto_entry, k);
    if (rc) { free(k); return rc; }
    *out = k;
    return 0;
}
krb5_error_code krb5_finish_random_key(krb5_context c, const krb5_encrypt_block *eb, krb5_pointer *ptr) {
    (void)c; (void)eb;
    if (ptr) { free(*ptr); *ptr = 0; }
    return 0;
}
/* encrypt/decrypt antigos: krb5_c_encrypt com uso 0; o buffer de saída é do tamanho de krb5_encrypt_size */
krb5_error_code krb5_encrypt(krb5_context c, krb5_const_pointer in, krb5_pointer out, size_t size, krb5_encrypt_block *eb, krb5_pointer ivec) {
    if (!eb || !eb->key) return EINVAL_;
    size_t bs = 0, olen = 0;
    krb5_error_code rc = krb5_c_block_size(c, eb->key->enctype, &bs);
    if (rc) return rc;
    krb5_c_encrypt_length(c, eb->key->enctype, size, &olen);
    krb5_data ind = {0, (unsigned)size, (char *)in}, iv = {0, (unsigned)bs, ivec};
    krb5_enc_data od; memset(&od, 0, sizeof od);
    od.ciphertext.length = (unsigned)olen;
    od.ciphertext.data = out;
    return krb5_c_encrypt(c, eb->key, 0, ivec ? &iv : 0, &ind, &od);
}
krb5_error_code krb5_decrypt(krb5_context c, krb5_const_pointer in, krb5_pointer out, size_t size, krb5_encrypt_block *eb, krb5_pointer ivec) {
    if (!eb || !eb->key) return EINVAL_;
    size_t bs = 0;
    krb5_error_code rc = krb5_c_block_size(c, eb->key->enctype, &bs);
    if (rc) return rc;
    krb5_enc_data id; memset(&id, 0, sizeof id);
    id.enctype = eb->key->enctype;
    id.ciphertext.length = (unsigned)size;
    id.ciphertext.data = (char *)in;
    krb5_data od = {0, (unsigned)size, out}, iv = {0, (unsigned)bs, ivec};
    return krb5_c_decrypt(c, eb->key, 0, ivec ? &iv : 0, &id, &od);
}
static krb5_enctype enctype_for_cksum(krb5_cksumtype t) { const ckinfo *k = ck_of(t); return k ? k->enc : 0; }
krb5_error_code krb5_calculate_checksum(krb5_context c, krb5_cksumtype t, krb5_const_pointer in, size_t inlen, krb5_const_pointer seed,
                                        size_t seedlen, krb5_checksum *out) {
    if (!out || !out->contents) return EINVAL_;
    krb5_keyblock k = {KV5M_KEYBLOCK, enctype_for_cksum(t), (unsigned)seedlen, (krb5_octet *)seed};
    krb5_data d = {0, (unsigned)inlen, (char *)in};
    krb5_checksum ck;
    krb5_error_code rc = krb5_c_make_checksum(c, t, seed ? &k : 0, 0, &d, &ck);
    if (rc) return rc;
    if (out->length && out->length < ck.length) { free(ck.contents); return KRB5_BAD_MSIZE; }
    memcpy(out->contents, ck.contents, ck.length);
    out->length = ck.length;
    out->checksum_type = t;
    free(ck.contents);
    return 0;
}
krb5_error_code krb5_verify_checksum(krb5_context c, krb5_cksumtype t, const krb5_checksum *ck, krb5_const_pointer in, size_t inlen,
                                     krb5_const_pointer seed, size_t seedlen) {
    if (!ck) return EINVAL_;
    krb5_keyblock k = {KV5M_KEYBLOCK, enctype_for_cksum(t), (unsigned)seedlen, (krb5_octet *)seed};
    krb5_data d = {0, (unsigned)inlen, (char *)in};
    krb5_boolean ok = 0;
    krb5_checksum want = *ck;
    want.checksum_type = t;
    krb5_error_code rc = krb5_c_verify_checksum(c, seed ? &k : 0, 0, &d, &want, &ok);
    if (rc) return rc;
    return ok ? 0 : KRB5KRB_AP_ERR_BAD_INTEGRITY;
}
