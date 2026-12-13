/*
 * mOS libSystem — /usr/lib/libboringssl.dylib, parte libcrypto: fila de erros (ERR_*), memória e aleatoriedade
 * (OPENSSL_*, CRYPTO_memcmp, RAND_bytes), ex_data (CRYPTO_*_ex_data), BIO (arquivo, socket, memória só leitura e
 * métodos do app), BIGNUM (BN_*), resumos (EVP_Digest*, EVP_sha*), HMAC, EVP_CIPHER_CTX (ctrl/padding),
 * EVP_PKEY/RSA/EC_KEY e assinatura/verificação (EVP_DigestSign* e EVP_DigestVerify*).
 *
 * A semântica é a da API pública do BoringSSL (o macOS empacota um BoringSSL antigo com só ~460 nomes). Sem código
 * do BoringSSL: os resumos são os do CommonCrypto do mOS (commoncrypto.c, commoncrypto2.c) e RSA/ECDSA passam pelo
 * SecKey (seckey.c): o EVP_PKEY guarda uma SecKeyRef.
 *
 * Limites conhecidos:
 *  - ex_data: CRYPTO_free_ex_data não chama callbacks de liberação (o subconjunto exportado pelo macOS não tem como
 *    registrar índices com callback que este arquivo enxergue); só solta a tabela.
 *  - PSS: assinar usa sal do tamanho do resumo (o que o SecKey faz); -1 e -2 (padrão) caem aí, outro valor falha
 *    com EVP_R_INVALID_PSS_SALTLEN. Verificar aceita qualquer sal.
 *  - Ed25519/X25519: EVP_PKEY_set_type aceita o tipo, mas assinar com ele falha (o SecKey do mOS é RSA e EC P-256/384/521).
 */
#include "boringssl_mos.h"

int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int snprintf(char *b, size_t n, const char *fmt, ...);
int *__error(void);
void arc4random_buf(void *buf, size_t n);
int pthread_key_create(unsigned long *k, void (*dtor)(void *));
void *pthread_getspecific(unsigned long k);
int pthread_setspecific(unsigned long k, const void *v);
size_t fread(void *p, size_t s, size_t n, void *f);
size_t fwrite(const void *p, size_t s, size_t n, void *f);
int fflush(void *f);
int fclose(void *f);
char *fgets(char *s, int n, void *f);
int ferror(void *f);

/* ================================================================ refcount, memória, aleatoriedade */
static void ref_inc(unsigned *r) { __atomic_fetch_add(r, 1, __ATOMIC_RELAXED); }
static int ref_dec_zero(unsigned *r) { return __atomic_sub_fetch(r, 1, __ATOMIC_ACQ_REL) == 0; }

void OPENSSL_cleanse(void *p, size_t n) {
    volatile u8 *v = p;
    while (n--) *v++ = 0;
}
/* prefixo de 16 bytes com o tamanho, para o OPENSSL_free limpar a área (como o BoringSSL) */
void *OPENSSL_malloc(size_t n) {
    if (n + 16 < n) return 0;
    u8 *p = malloc(n + 16);
    if (!p) { BSSL_ERR(ERR_LIB_CRYPTO, ERR_R_MALLOC_FAILURE); return 0; }
    *(size_t *)p = n;
    return p + 16;
}
void OPENSSL_free(void *ptr) {
    if (!ptr) return;
    u8 *p = (u8 *)ptr - 16;
    OPENSSL_cleanse(p, *(size_t *)p + 16);
    free(p);
}
int CRYPTO_memcmp(const void *a, const void *b, size_t n) {
    const u8 *x = a, *y = b;
    u8 d = 0;
    for (size_t i = 0; i < n; i++) d |= x[i] ^ y[i];
    return d;
}
int RAND_bytes(u8 *buf, size_t len) {
    if (len) arc4random_buf(buf, len);
    return 1;
}

/* ================================================================ ERR: fila por fio (pthread_key; __thread não vale no mOS) */
#define ERR_NUM_ERRORS 16
typedef struct { u32 e[ERR_NUM_ERRORS]; unsigned top, bottom; } err_state;
static unsigned long err_key;
static int err_key_st;                   /* 0 nada, 1 criando, 2 pronta, 3 falhou */
static err_state err_fallback;

static void err_dtor(void *p) { free(p); }
static err_state *err_get(int create) {
    int st = __atomic_load_n(&err_key_st, __ATOMIC_ACQUIRE);
    if (st == 0) {
        int z = 0;
        if (__atomic_compare_exchange_n(&err_key_st, &z, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            unsigned long k;
            int ok = pthread_key_create(&k, err_dtor) == 0;
            if (ok) err_key = k;
            __atomic_store_n(&err_key_st, ok ? 2 : 3, __ATOMIC_RELEASE);
        }
        while ((st = __atomic_load_n(&err_key_st, __ATOMIC_ACQUIRE)) == 1) {}
    }
    if (st != 2) return &err_fallback;
    err_state *s = pthread_getspecific(err_key);
    if (!s && create) {
        s = calloc(1, sizeof *s);
        if (!s) return &err_fallback;
        if (pthread_setspecific(err_key, s)) { free(s); return &err_fallback; }
    }
    return s;
}
void ERR_put_error(int library, int unused, int reason, const char *file, unsigned line) {
    (void)unused; (void)file; (void)line;
    err_state *s = err_get(1);
    if (library == ERR_LIB_SYS && !reason) reason = *__error();
    s->top = (s->top + 1) % ERR_NUM_ERRORS;
    if (s->top == s->bottom) s->bottom = (s->bottom + 1) % ERR_NUM_ERRORS;
    s->e[s->top] = ((u32)library & 0xff) << 24 | ((u32)reason & 0xfff);
}
u32 ERR_get_error(void) {
    err_state *s = err_get(0);
    if (!s || s->top == s->bottom) return 0;
    unsigned i = (s->bottom + 1) % ERR_NUM_ERRORS;
    s->bottom = i;
    u32 e = s->e[i];
    s->e[i] = 0;
    return e;
}
u32 ERR_peek_error(void) {
    err_state *s = err_get(0);
    if (!s || s->top == s->bottom) return 0;
    return s->e[(s->bottom + 1) % ERR_NUM_ERRORS];
}
void ERR_clear_error(void) {
    err_state *s = err_get(0);
    if (s) memset(s, 0, sizeof *s);
}

static const char *const lib_names[ERR_NUM_LIBS] = {
    "invalid library (0)", "unknown library", "system library", "bignum routines", "RSA routines",
    "Diffie-Hellman routines", "public key routines", "memory buffer routines", "object identifier routines",
    "PEM routines", "DSA routines", "X.509 certificate routines", "ASN.1 encoding routines",
    "configuration file routines", "common libcrypto routines", "elliptic curve routines", "SSL routines",
    "BIO routines", "PKCS7 routines", "PKCS8 routines", "X509 V3 routines", "random number generator",
    "ENGINE routines", "OCSP routines", "UI routines", "COMP routines", "ECDSA routines", "ECDH routines",
    "HMAC routines", "Digest functions", "Cipher functions", "HKDF functions", "User defined functions",
};
/* os motivos que este arquivo e o boringssl_ssl.c emitem (números de bio.h, digest.h, cipher.h, evp.h e ssl.h) */
static const struct { u8 lib; u16 reason; const char *s; } reasons[] = {
    {ERR_LIB_BIO, 104, "INVALID_ARGUMENT"}, {ERR_LIB_BIO, 111, "NULL_PARAMETER"}, {ERR_LIB_BIO, 112, "SYS_LIB"},
    {ERR_LIB_BIO, 114, "UNINITIALIZED"}, {ERR_LIB_BIO, 115, "UNSUPPORTED_METHOD"},
    {ERR_LIB_BIO, 116, "WRITE_TO_READ_ONLY_BIO"},
    {ERR_LIB_DIGEST, 100, "INPUT_NOT_INITIALIZED"},
    {ERR_LIB_CIPHER, 104, "CTRL_NOT_IMPLEMENTED"}, {ERR_LIB_CIPHER, 105, "CTRL_OPERATION_NOT_IMPLEMENTED"},
    {ERR_LIB_CIPHER, 114, "NO_CIPHER_SET"},
    {ERR_LIB_EVP, 100, "BUFFER_TOO_SMALL"}, {ERR_LIB_EVP, 102, "DECODE_ERROR"},
    {ERR_LIB_EVP, 106, "EXPECTING_AN_EC_KEY_KEY"}, {ERR_LIB_EVP, 107, "EXPECTING_AN_RSA_KEY"},
    {ERR_LIB_EVP, 111, "INVALID_DIGEST_TYPE"}, {ERR_LIB_EVP, 115, "INVALID_PADDING_MODE"},
    {ERR_LIB_EVP, 116, "INVALID_PSS_SALTLEN"}, {ERR_LIB_EVP, 119, "NO_DEFAULT_DIGEST"},
    {ERR_LIB_EVP, 120, "NO_KEY_SET"}, {ERR_LIB_EVP, 123, "NO_OPERATION_SET"},
    {ERR_LIB_EVP, 125, "OPERATION_NOT_SUPPORTED_FOR_THIS_KEYTYPE"}, {ERR_LIB_EVP, 128, "UNSUPPORTED_ALGORITHM"},
    {ERR_LIB_EVP, 131, "INVALID_SIGNATURE"},
    {ERR_LIB_SSL, 102, "BAD_ALERT"}, {ERR_LIB_SSL, 125, "CERTIFICATE_VERIFY_FAILED"},
    {ERR_LIB_SSL, 133, "CONNECTION_REJECTED"}, {ERR_LIB_SSL, 137, "DECODE_ERROR"},
    {ERR_LIB_SSL, 174, "NO_CERTIFICATE_SET"}, {ERR_LIB_SSL, 185, "NULL_SSL_CTX"},
    {ERR_LIB_SSL, 186, "NULL_SSL_METHOD_PASSED"}, {ERR_LIB_SSL, 194, "PROTOCOL_IS_SHUTDOWN"},
    {ERR_LIB_SSL, 215, "SSL_HANDSHAKE_FAILURE"}, {ERR_LIB_SSL, 226, "UNINITIALIZED"},
    {ERR_LIB_SSL, 240, "UNSUPPORTED_PROTOCOL"}, {ERR_LIB_SSL, 1040, "SSLV3_ALERT_HANDSHAKE_FAILURE"},
};
const char *ERR_reason_error_string(u32 packed) {
    unsigned lib = packed >> 24 & 0xff, reason = packed & 0xfff;
    if (lib == ERR_LIB_SYS) return reason < 127 ? strerror((int)reason) : 0;
    if (reason < ERR_NUM_LIBS) return lib_names[reason];
    if (reason < 100) {
        switch (reason) {
        case ERR_R_MALLOC_FAILURE: return "malloc failure";
        case ERR_R_SHOULD_NOT_HAVE_BEEN_CALLED: return "function should not have been called";
        case ERR_R_PASSED_NULL_PARAMETER: return "passed a null parameter";
        case ERR_R_INTERNAL_ERROR: return "internal error";
        case ERR_R_OVERFLOW: return "overflow";
        default: return 0;
        }
    }
    for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; i++)
        if (reasons[i].lib == lib && reasons[i].reason == reason) return reasons[i].s;
    return 0;
}
void ERR_error_string_n(u32 packed, char *buf, size_t len) {
    if (!buf || !len) return;
    unsigned lib = packed >> 24 & 0xff;
    const char *r = ERR_reason_error_string(packed);
    char rb[24];
    if (!r) { snprintf(rb, sizeof rb, "reason(%u)", packed & 0xfff); r = rb; }
    snprintf(buf, len, "error:%08x:%s:OPENSSL_internal:%s", packed, lib < ERR_NUM_LIBS ? lib_names[lib] : "unknown library", r);
}

/* ================================================================ ex_data */
typedef struct { int n; void **v; } ex_tab;
void CRYPTO_new_ex_data(CRYPTO_EX_DATA *ad) { ad->sk = 0; }
int CRYPTO_set_ex_data(CRYPTO_EX_DATA *ad, int index, void *val) {
    if (index < 0) { BSSL_ERR(ERR_LIB_CRYPTO, ERR_R_INTERNAL_ERROR); return 0; }
    ex_tab *t = ad->sk;
    if (!t) {
        if (!val) return 1;
        if (!(t = calloc(1, sizeof *t))) { BSSL_ERR(ERR_LIB_CRYPTO, ERR_R_MALLOC_FAILURE); return 0; }
        ad->sk = t;
    }
    if (index >= t->n) {
        if (!val) return 1;
        int n = index + 1 < 8 ? 8 : index + 1;
        void **v = realloc(t->v, (size_t)n * sizeof *v);
        if (!v) { BSSL_ERR(ERR_LIB_CRYPTO, ERR_R_MALLOC_FAILURE); return 0; }
        for (int i = t->n; i < n; i++) v[i] = 0;
        t->v = v; t->n = n;
    }
    t->v[index] = val;
    return 1;
}
void *CRYPTO_get_ex_data(const CRYPTO_EX_DATA *ad, int index) {
    const ex_tab *t = ad ? ad->sk : 0;
    return t && index >= 0 && index < t->n ? t->v[index] : 0;
}
void CRYPTO_free_ex_data(void *ex_data_class, void *obj, CRYPTO_EX_DATA *ad) {
    (void)ex_data_class; (void)obj;
    if (!ad || !ad->sk) return;
    ex_tab *t = ad->sk;
    free(t->v);
    free(t);
    ad->sk = 0;
}

/* ================================================================ BIO */
static void bio_clear_retry(BIO *b) { b->flags &= ~(BIO_FLAGS_RWS | BIO_FLAGS_SHOULD_RETRY); b->retry_reason = 0; }
void BIO_set_flags(BIO *b, int flags) { b->flags |= flags; }
void BIO_set_retry_read(BIO *b) { b->flags |= BIO_FLAGS_READ | BIO_FLAGS_SHOULD_RETRY; }
void BIO_set_retry_write(BIO *b) { b->flags |= BIO_FLAGS_WRITE | BIO_FLAGS_SHOULD_RETRY; }
int BIO_should_read(const BIO *b) { return b->flags & BIO_FLAGS_READ; }
int BIO_should_write(const BIO *b) { return b->flags & BIO_FLAGS_WRITE; }
int BIO_should_io_special(const BIO *b) { return b->flags & BIO_FLAGS_IO_SPECIAL; }
int BIO_get_retry_reason(const BIO *b) { return b->retry_reason; }
int BIO_method_type(const BIO *b) { return b->method->type; }

BIO *BIO_new(const BIO_METHOD *method) {
    BIO *b = calloc(1, sizeof *b);
    if (!b) { BSSL_ERR(ERR_LIB_BIO, ERR_R_MALLOC_FAILURE); return 0; }
    b->method = method;
    b->shutdown = 1;
    b->references = 1;
    if (method && method->create && !method->create(b)) { free(b); return 0; }
    return b;
}
/* BIO_free solta a corrente inteira (next_bio) enquanto as referências chegam a zero, como no BoringSSL */
int BIO_free(BIO *bio) {
    while (bio) {
        if (!ref_dec_zero(&bio->references)) return 0;
        BIO *next = bio->next_bio;
        if (bio->method && bio->method->destroy) bio->method->destroy(bio);
        free(bio);
        bio = next;
    }
    return 1;
}
void BIO_free_all(BIO *bio) { BIO_free(bio); }
int BIO_up_ref(BIO *bio) { ref_inc(&bio->references); return 1; }

int BIO_read(BIO *bio, void *data, int len) {
    if (!bio || !bio->method || !bio->method->bread) { BSSL_ERR(ERR_LIB_BIO, 115); return -2; }
    if (!bio->init) { BSSL_ERR(ERR_LIB_BIO, 114); return -2; }
    if (len <= 0) return 0;
    int r = bio->method->bread(bio, data, len);
    if (r > 0) bio->num_read += (size_t)r;
    return r;
}
int BIO_write(BIO *bio, const void *data, int len) {
    if (!bio || !bio->method || !bio->method->bwrite) { BSSL_ERR(ERR_LIB_BIO, 115); return -2; }
    if (!bio->init) { BSSL_ERR(ERR_LIB_BIO, 114); return -2; }
    if (len <= 0) return 0;
    int r = bio->method->bwrite(bio, data, len);
    if (r > 0) bio->num_write += (size_t)r;
    return r;
}
int BIO_puts(BIO *bio, const char *s) {
    if (bio && bio->method && bio->method->bputs) {
        if (!bio->init) { BSSL_ERR(ERR_LIB_BIO, 114); return -2; }
        int r = bio->method->bputs(bio, s);
        if (r > 0) bio->num_write += (size_t)r;
        return r;
    }
    size_t n = strlen(s);
    return BIO_write(bio, s, n > 0x7fffffff ? 0x7fffffff : (int)n);
}
static long bio_ctrl(BIO *b, int cmd, long larg, void *parg) {
    if (!b) return 0;
    if (!b->method || !b->method->ctrl) { BSSL_ERR(ERR_LIB_BIO, 115); return -2; }
    return b->method->ctrl(b, cmd, larg, parg);
}
int BIO_flush(BIO *bio) { return (int)bio_ctrl(bio, BIO_CTRL_FLUSH, 0, 0); }
int BIO_set_fd(BIO *bio, int fd, int close_flag) { return (int)bio_ctrl(bio, BIO_C_SET_FD, close_flag, &fd); }
int BIO_get_fd(BIO *bio, int *out_fd) { return (int)bio_ctrl(bio, BIO_C_GET_FD, 0, out_fd); }
int BIO_set_fp(BIO *bio, void *fp, int close_flag) { return (int)bio_ctrl(bio, BIO_C_SET_FILE_PTR, close_flag, fp); }

int BIO_printf(BIO *bio, const char *fmt, ...) {
    char stack[256], *buf = stack;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(stack, sizeof stack, fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    if ((size_t)n >= sizeof stack) {
        buf = malloc((size_t)n + 1);
        if (!buf) { BSSL_ERR(ERR_LIB_BIO, ERR_R_MALLOC_FAILURE); return -1; }
        va_start(ap, fmt);
        n = vsnprintf(buf, (size_t)n + 1, fmt, ap);
        va_end(ap);
    }
    int r = BIO_write(bio, buf, n);
    if (buf != stack) free(buf);
    return r;
}
int BIO_indent(BIO *bio, unsigned indent, unsigned max_indent) {
    if (indent > max_indent) indent = max_indent;
    while (indent--) if (BIO_puts(bio, " ") != 1) return 0;
    return 1;
}
BIO *BIO_find_type(BIO *bio, int type) {
    int mask = type & 0xff;
    while (bio) {
        if (bio->method) {
            int t = bio->method->type;
            if (!mask) { if (t & type) return bio; }
            else if (t == type) return bio;
        }
        bio = bio->next_bio;
    }
    return 0;
}

/* ---- arquivo (FILE *) */
static int file_new(BIO *b) { (void)b; return 1; }
static int file_free(BIO *b) {
    if (b->shutdown && b->init && b->ptr) fclose(b->ptr);
    b->ptr = 0; b->init = 0;
    return 1;
}
static int file_read(BIO *b, char *out, int len) {
    if (!b->init) return 0;
    size_t r = fread(out, 1, (size_t)len, b->ptr);
    if (!r && ferror(b->ptr)) { BSSL_ERR(ERR_LIB_SYS, 0); BSSL_ERR(ERR_LIB_BIO, 112); return -1; }
    return (int)r;
}
static int file_write(BIO *b, const char *in, int len) {
    if (!b->init) return 0;
    return (int)fwrite(in, 1, (size_t)len, b->ptr);
}
static int file_gets(BIO *b, char *buf, int size) {
    if (size <= 0) return 0;
    if (!fgets(buf, size, b->ptr)) { buf[0] = 0; return 0; }
    return (int)strlen(buf);
}
static int file_puts(BIO *b, const char *s) { return file_write(b, s, (int)strlen(s)); }
static long file_ctrl(BIO *b, int cmd, long num, void *ptr) {
    switch (cmd) {
    case BIO_C_SET_FILE_PTR:
        file_free(b);
        b->shutdown = (int)num & BIO_CLOSE;
        b->ptr = ptr;
        b->init = 1;
        return 1;
    case BIO_C_GET_FILE_PTR:
        if (ptr) *(void **)ptr = b->ptr;
        return 1;
    case BIO_CTRL_GET_CLOSE: return b->shutdown;
    case BIO_CTRL_SET_CLOSE: b->shutdown = (int)num; return 1;
    case BIO_CTRL_FLUSH: return b->ptr ? fflush(b->ptr) == 0 : 0;
    default: return 0;
    }
}
static const BIO_METHOD file_method = {BIO_TYPE_FILE, "FILE pointer", file_write, file_read, file_puts, file_gets,
                                       file_ctrl, file_new, file_free, 0};
const BIO_METHOD *BIO_s_file(void) { return &file_method; }
BIO *BIO_new_fp(void *stream, int close_flag) {
    BIO *b = BIO_new(&file_method);
    if (b) BIO_set_fp(b, stream, close_flag);
    return b;
}

/* ---- socket (descritor) */
static int fd_should_retry(int r) {
    if (r != -1) return 0;
    int e = *__error();
    return e == 35 /* EAGAIN/EWOULDBLOCK */ || e == 4 /* EINTR */ || e == 36 /* EINPROGRESS */ ||
           e == 37 /* EALREADY */ || e == 57 /* ENOTCONN */ || e == 100 /* EPROTO */;
}
static int sock_new(BIO *b) { b->init = 0; b->num = 0; b->ptr = 0; b->flags = 0; return 1; }
static int sock_free(BIO *b) {
    if (b->shutdown && b->init) close(b->num);
    b->init = 0; b->flags = 0;
    return 1;
}
static int sock_read(BIO *b, char *out, int len) {
    if (!out) return 0;
    *__error() = 0;
    int r = (int)read(b->num, out, (size_t)len);
    bio_clear_retry(b);
    if (r <= 0 && fd_should_retry(r)) BIO_set_retry_read(b);
    return r;
}
static int sock_write(BIO *b, const char *in, int len) {
    *__error() = 0;
    int r = (int)write(b->num, in, (size_t)len);
    bio_clear_retry(b);
    if (r <= 0 && fd_should_retry(r)) BIO_set_retry_write(b);
    return r;
}
static int sock_puts(BIO *b, const char *s) { return sock_write(b, s, (int)strlen(s)); }
static long sock_ctrl(BIO *b, int cmd, long num, void *ptr) {
    switch (cmd) {
    case BIO_C_SET_FD:
        if (b->shutdown) sock_free(b);
        b->num = *(int *)ptr;
        b->shutdown = (int)num;
        b->init = 1;
        return 1;
    case BIO_C_GET_FD:
        if (!b->init) return -1;
        if (ptr) *(int *)ptr = b->num;
        return b->num;
    case BIO_CTRL_GET_CLOSE: return b->shutdown;
    case BIO_CTRL_SET_CLOSE: b->shutdown = (int)num; return 1;
    case BIO_CTRL_FLUSH: return 1;
    default: return 0;
    }
}
static const BIO_METHOD sock_method = {BIO_TYPE_SOCKET, "socket", sock_write, sock_read, sock_puts, 0,
                                       sock_ctrl, sock_new, sock_free, 0};
const BIO_METHOD *BIO_s_socket(void) { return &sock_method; }

/* ---- memória só leitura (BIO_new_mem_buf) */
typedef struct { const u8 *d; size_t len, off; } membuf;
static int mem_free(BIO *b) { free(b->ptr); b->ptr = 0; b->init = 0; return 1; }
static int mem_read(BIO *b, char *out, int len) {
    membuf *m = b->ptr;
    bio_clear_retry(b);
    size_t left = m->len - m->off, n = (size_t)len < left ? (size_t)len : left;
    if (n) { memcpy(out, m->d + m->off, n); m->off += n; return (int)n; }
    if (b->num) BIO_set_retry_read(b);
    return b->num;
}
static int mem_write(BIO *b, const char *in, int len) { (void)b; (void)in; (void)len; BSSL_ERR(ERR_LIB_BIO, 116); return -1; }
static int mem_gets(BIO *b, char *buf, int size) {
    if (size <= 0) return 0;
    membuf *m = b->ptr;
    int i = 0;
    while (i < size - 1 && m->off < m->len) {
        char c = (char)m->d[m->off++];
        buf[i++] = c;
        if (c == '\n') break;
    }
    buf[i] = 0;
    return i;
}
static long mem_ctrl(BIO *b, int cmd, long num, void *ptr) {
    (void)ptr;
    membuf *m = b->ptr;
    switch (cmd) {
    case BIO_CTRL_RESET: m->off = 0; return 1;
    case BIO_CTRL_EOF: return m->off == m->len;
    case BIO_CTRL_PENDING: return (long)(m->len - m->off);
    case BIO_CTRL_WPENDING: return 0;
    case BIO_C_SET_BUF_MEM_EOF_RETURN: b->num = (int)num; return 1;
    case BIO_CTRL_GET_CLOSE: return b->shutdown;
    case BIO_CTRL_SET_CLOSE: b->shutdown = (int)num; return 1;
    case BIO_CTRL_FLUSH: return 1;
    default: return 0;
    }
}
static const BIO_METHOD mem_rdonly_method = {BIO_TYPE_MEM, "memory buffer", mem_write, mem_read, 0, mem_gets,
                                             mem_ctrl, 0, mem_free, 0};
BIO *BIO_new_mem_buf(const void *buf, long len) {
    if (!buf && len) { BSSL_ERR(ERR_LIB_BIO, 111); return 0; }
    membuf *m = calloc(1, sizeof *m);
    if (!m) { BSSL_ERR(ERR_LIB_BIO, ERR_R_MALLOC_FAILURE); return 0; }
    m->d = buf;
    m->len = len < 0 ? strlen(buf) : (size_t)len;
    BIO *b = BIO_new(&mem_rdonly_method);
    if (!b) { free(m); return 0; }
    b->ptr = m;
    b->init = 1;
    b->num = 0;                          /* fim dos dados = 0 (EOF), não "tente de novo" */
    b->shutdown = BIO_NOCLOSE;
    b->flags |= BIO_FLAGS_MEM_RDONLY;
    return b;
}

/* ================================================================ BIGNUM (layout de bignum_st) */
typedef struct bignum_st { u64 *d; int width, dmax, neg, flags; } BIGNUM;
#define BN_FLG_MALLOCED 0x01
#define BN_FLG_STATIC_DATA 0x02

BIGNUM *BN_new(void) {
    BIGNUM *b = calloc(1, sizeof *b);
    if (!b) { BSSL_ERR(ERR_LIB_BN, ERR_R_MALLOC_FAILURE); return 0; }
    b->flags = BN_FLG_MALLOCED;
    return b;
}
void BN_free(BIGNUM *b) {
    if (!b) return;
    if (!(b->flags & BN_FLG_STATIC_DATA)) free(b->d);
    if (b->flags & BN_FLG_MALLOCED) free(b);
    else b->d = 0;
}
void BN_clear_free(BIGNUM *b) {
    if (!b) return;
    if (b->d && b->dmax) OPENSSL_cleanse(b->d, (size_t)b->dmax * sizeof(u64));
    BN_free(b);
}
static int bn_wexpand(BIGNUM *b, int words) {
    if (words <= b->dmax) return 1;
    if (b->flags & BN_FLG_STATIC_DATA) { BSSL_ERR(ERR_LIB_BN, ERR_R_SHOULD_NOT_HAVE_BEEN_CALLED); return 0; }
    u64 *d = calloc((size_t)words, sizeof *d);
    if (!d) { BSSL_ERR(ERR_LIB_BN, ERR_R_MALLOC_FAILURE); return 0; }
    if (b->width) memcpy(d, b->d, (size_t)b->width * sizeof *d);
    if (b->d) { OPENSSL_cleanse(b->d, (size_t)b->dmax * sizeof *d); free(b->d); }
    b->d = d;
    b->dmax = words;
    return 1;
}
static int bn_minimal_width(const BIGNUM *b) {
    int w = b->width;
    while (w > 0 && !b->d[w - 1]) w--;
    return w;
}
BIGNUM *BN_bin2bn(const u8 *in, size_t len, BIGNUM *ret) {
    BIGNUM *fresh = 0;
    if (!ret && !(ret = fresh = BN_new())) return 0;
    if (!len) { ret->width = 0; ret->neg = 0; return ret; }
    size_t words = (len + 7) / 8;
    if (words > 0x7fffffff || !bn_wexpand(ret, (int)words)) { BN_free(fresh); return 0; }
    for (size_t i = 0; i < words; i++) ret->d[i] = 0;
    for (size_t i = 0; i < len; i++) ret->d[i / 8] |= (u64)in[len - 1 - i] << (8 * (i % 8));
    ret->width = (int)words;
    ret->neg = 0;
    ret->width = bn_minimal_width(ret);
    return ret;
}
unsigned BN_num_bits(const BIGNUM *b) {
    int w = bn_minimal_width(b);
    if (!w) return 0;
    u64 top = b->d[w - 1];
    unsigned bits = 0;
    while (top) { bits++; top >>= 1; }
    return (unsigned)(w - 1) * 64 + bits;
}
unsigned BN_num_bytes(const BIGNUM *b) { return (BN_num_bits(b) + 7) / 8; }
size_t BN_bn2bin(const BIGNUM *b, u8 *out) {
    size_t n = BN_num_bytes(b);
    for (size_t i = 0; i < n; i++) out[n - 1 - i] = (u8)(b->d[i / 8] >> (8 * (i % 8)));
    return n;
}
int BN_bn2bin_padded(u8 *out, size_t len, const BIGNUM *b) {
    size_t n = BN_num_bytes(b);
    if (n > len) return 0;
    memset(out, 0, len - n);
    BN_bn2bin(b, out + (len - n));
    return 1;
}
BIGNUM *BN_dup(const BIGNUM *src) {
    if (!src) return 0;
    BIGNUM *b = BN_new();
    if (!b) return 0;
    int w = bn_minimal_width(src);
    if (w && !bn_wexpand(b, w)) { BN_free(b); return 0; }
    if (w) memcpy(b->d, src->d, (size_t)w * sizeof(u64));
    b->width = w;
    b->neg = src->neg;
    return b;
}
int BN_set_word(BIGNUM *b, u64 v) {
    if (!v) { b->width = 0; b->neg = 0; return 1; }
    if (!bn_wexpand(b, 1)) return 0;
    b->d[0] = v;
    b->width = 1;
    b->neg = 0;
    return 1;
}

/* ================================================================ resumos (EVP_MD sobre o CommonCrypto do mOS) */
typedef struct { u32 h0, h1, h2, h3, h4, Nl, Nh; u32 data[16]; int num; } CC_SHA1_CTX;
typedef struct { u32 count[2]; u32 hash[8]; u32 wbuf[16]; } CC_SHA256_CTX;
typedef struct { u32 A, B, C, D, Nl, Nh; u32 data[16]; int num; } CC_MD5_CTX;
typedef struct { u64 count[2]; u64 hash[8]; u64 wbuf[16]; } CC_SHA512_CTX;
int CC_SHA1_Init(CC_SHA1_CTX *c);
int CC_SHA1_Update(CC_SHA1_CTX *c, const void *d, u32 n);
int CC_SHA1_Final(u8 *md, CC_SHA1_CTX *c);
int CC_SHA256_Init(CC_SHA256_CTX *c);
int CC_SHA256_Update(CC_SHA256_CTX *c, const void *d, u32 n);
int CC_SHA256_Final(u8 *md, CC_SHA256_CTX *c);
int CC_MD5_Init(CC_MD5_CTX *c);
int CC_MD5_Update(CC_MD5_CTX *c, const void *d, u32 n);
int CC_MD5_Final(u8 *md, CC_MD5_CTX *c);
int CC_SHA512_Init(CC_SHA512_CTX *c);
int CC_SHA384_Init(CC_SHA512_CTX *c);
int CC_SHA512_Update(CC_SHA512_CTX *c, const void *d, u32 n);
int CC_SHA512_Final(u8 *md, CC_SHA512_CTX *c);
int CC_SHA384_Final(u8 *md, CC_SHA512_CTX *c);
typedef union { CC_SHA1_CTX s1; CC_MD5_CTX m5; CC_SHA256_CTX s256; CC_SHA512_CTX s512; } md_state;

enum { A_MD5, A_SHA1, A_SHA224, A_SHA256, A_SHA384, A_SHA512 };
typedef struct env_md_st { int type; unsigned md_size, block_size; int alg; } EVP_MD;
/* NIDs de nid.h */
static const EVP_MD md_md5 = {4, 16, 64, A_MD5}, md_sha1 = {64, 20, 64, A_SHA1}, md_sha224 = {675, 28, 64, A_SHA224},
                    md_sha256 = {672, 32, 64, A_SHA256}, md_sha384 = {673, 48, 128, A_SHA384},
                    md_sha512 = {674, 64, 128, A_SHA512};
const EVP_MD *EVP_md5(void) { return &md_md5; }
const EVP_MD *EVP_sha1(void) { return &md_sha1; }
const EVP_MD *EVP_sha224(void) { return &md_sha224; }
const EVP_MD *EVP_sha256(void) { return &md_sha256; }
const EVP_MD *EVP_sha384(void) { return &md_sha384; }
const EVP_MD *EVP_sha512(void) { return &md_sha512; }
int EVP_MD_type(const EVP_MD *md) { return md->type; }
size_t EVP_MD_size(const EVP_MD *md) { return md->md_size; }
size_t EVP_MD_block_size(const EVP_MD *md) { return md->block_size; }

static void md_init(int alg, md_state *s) {
    static const u32 iv224[8] = {0xc1059ed8, 0x367cd507, 0x3070dd17, 0xf70e5939, 0xffc00b31, 0x68581511, 0x64f98fa7, 0xbefa4fa4};
    switch (alg) {
    case A_MD5: CC_MD5_Init(&s->m5); break;
    case A_SHA1: CC_SHA1_Init(&s->s1); break;
    case A_SHA224: CC_SHA256_Init(&s->s256); memcpy(s->s256.hash, iv224, sizeof iv224); break;
    case A_SHA384: CC_SHA384_Init(&s->s512); break;
    case A_SHA512: CC_SHA512_Init(&s->s512); break;
    default: CC_SHA256_Init(&s->s256); break;
    }
}
static void md_update(int alg, md_state *s, const void *d, size_t n) {
    const u8 *p = d;
    while (n) {
        u32 k = n > 0x40000000 ? 0x40000000 : (u32)n;
        switch (alg) {
        case A_MD5: CC_MD5_Update(&s->m5, p, k); break;
        case A_SHA1: CC_SHA1_Update(&s->s1, p, k); break;
        case A_SHA384: case A_SHA512: CC_SHA512_Update(&s->s512, p, k); break;
        default: CC_SHA256_Update(&s->s256, p, k); break;
        }
        p += k; n -= k;
    }
}
static void md_final(int alg, md_state *s, u8 *out) {
    switch (alg) {
    case A_MD5: CC_MD5_Final(out, &s->m5); break;
    case A_SHA1: CC_SHA1_Final(out, &s->s1); break;
    case A_SHA224: { u8 t[32]; CC_SHA256_Final(t, &s->s256); memcpy(out, t, 28); break; }
    case A_SHA384: CC_SHA384_Final(out, &s->s512); break;
    case A_SHA512: CC_SHA512_Final(out, &s->s512); break;
    default: CC_SHA256_Final(out, &s->s256); break;
    }
}

/* ================================================================ EVP_PKEY, RSA, EC_KEY (sobre SecKey) */
void *SecKeyCopyAttributes(void *key);
size_t SecKeyGetBlockSize(void *key);
void *SecKeyCreateSignature(void *key, const void *alg, void *data, void **err);
u8 SecKeyVerifySignature(void *key, const void *alg, void *data, void *sig, void **err);
void *CFDictionaryGetValue(void *d, const void *k);
u8 CFEqual(const void *a, const void *b);
void CFRelease(const void *o);
void *cx_data_new(const void *b, u64 n);
long CFDataGetLength(void *d);
const u8 *CFDataGetBytePtr(void *d);
void *cx_seckey_from_spki(const u8 *der, u32 n);                 /* seckey.c */
void *cx_seckey_import(const u8 *der, u32 n, int priv);
extern const void *kSecAttrKeyType, *kSecAttrKeyTypeRSA, *kSecAttrKeyClass, *kSecAttrKeyClassPrivate;
extern const void *kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA1, *kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA224,
    *kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256, *kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA384,
    *kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA512, *kSecKeyAlgorithmRSASignatureDigestPSSSHA1,
    *kSecKeyAlgorithmRSASignatureDigestPSSSHA224, *kSecKeyAlgorithmRSASignatureDigestPSSSHA256,
    *kSecKeyAlgorithmRSASignatureDigestPSSSHA384, *kSecKeyAlgorithmRSASignatureDigestPSSSHA512,
    *kSecKeyAlgorithmECDSASignatureDigestX962SHA1, *kSecKeyAlgorithmECDSASignatureDigestX962SHA224,
    *kSecKeyAlgorithmECDSASignatureDigestX962SHA256, *kSecKeyAlgorithmECDSASignatureDigestX962SHA384,
    *kSecKeyAlgorithmECDSASignatureDigestX962SHA512;

#define EVP_PKEY_NONE 0
#define EVP_PKEY_RSA 6
#define EVP_PKEY_EC 408
#define EVP_PKEY_X25519 948
#define EVP_PKEY_ED25519 949
#define RSA_PKCS1_PADDING 1
#define RSA_NO_PADDING 3
#define RSA_PKCS1_OAEP_PADDING 4
#define RSA_PKCS1_PSS_PADDING 6

typedef struct ec_group_st { int nid; unsigned bytes; } EC_GROUP;
static const EC_GROUP grp_p256 = {415, 32}, grp_p384 = {715, 48}, grp_p521 = {716, 66};
typedef struct rsa_st { unsigned refs; void *key; } RSA;
typedef struct ec_key_st { unsigned refs; void *key; const EC_GROUP *group; } EC_KEY;
typedef struct evp_pkey_st { unsigned refs; int type; void *ptr; } EVP_PKEY;

void RSA_free(RSA *r) {
    if (!r || !ref_dec_zero(&r->refs)) return;
    if (r->key) CFRelease(r->key);
    free(r);
}
void EC_KEY_free(EC_KEY *k) {
    if (!k || !ref_dec_zero(&k->refs)) return;
    if (k->key) CFRelease(k->key);
    free(k);
}
const EC_GROUP *EC_KEY_get0_group(const EC_KEY *k) { return k ? k->group : 0; }
int EC_GROUP_get_curve_name(const EC_GROUP *g) { return g ? g->nid : 0; }

static void pkey_drop(EVP_PKEY *p) {
    if (p->type == EVP_PKEY_RSA) RSA_free(p->ptr);
    else if (p->type == EVP_PKEY_EC) EC_KEY_free(p->ptr);
    p->ptr = 0;
}
static void *pkey_seckey(const EVP_PKEY *p) {
    if (!p || !p->ptr) return 0;
    if (p->type == EVP_PKEY_RSA) return ((RSA *)p->ptr)->key;
    if (p->type == EVP_PKEY_EC) return ((EC_KEY *)p->ptr)->key;
    return 0;
}
EVP_PKEY *EVP_PKEY_new(void) {
    EVP_PKEY *p = calloc(1, sizeof *p);
    if (!p) { BSSL_ERR(ERR_LIB_EVP, ERR_R_MALLOC_FAILURE); return 0; }
    p->refs = 1;
    return p;
}
void EVP_PKEY_free(EVP_PKEY *p) {
    if (!p || !ref_dec_zero(&p->refs)) return;
    pkey_drop(p);
    free(p);
}
int EVP_PKEY_up_ref(EVP_PKEY *p) { ref_inc(&p->refs); return 1; }
int EVP_PKEY_id(const EVP_PKEY *p) { return p->type; }
int EVP_PKEY_set_type(EVP_PKEY *p, int type) {
    if (type != EVP_PKEY_RSA && type != EVP_PKEY_EC && type != EVP_PKEY_ED25519 && type != EVP_PKEY_X25519) {
        BSSL_ERR(ERR_LIB_EVP, 128);
        return 0;
    }
    if (p) { pkey_drop(p); p->type = type; }
    return 1;
}
RSA *EVP_PKEY_get0_RSA(const EVP_PKEY *p) {
    if (!p || p->type != EVP_PKEY_RSA) { BSSL_ERR(ERR_LIB_EVP, 107); return 0; }
    return p->ptr;
}
EC_KEY *EVP_PKEY_get0_EC_KEY(const EVP_PKEY *p) {
    if (!p || p->type != EVP_PKEY_EC) { BSSL_ERR(ERR_LIB_EVP, 106); return 0; }
    return p->ptr;
}
static unsigned der_len_len(unsigned n) { return n < 128 ? 1 : n < 256 ? 2 : 3; }
static unsigned ecdsa_max(unsigned order_bytes) {
    unsigned i = 1 + der_len_len(order_bytes + 1) + order_bytes + 1;   /* INTEGER com o zero de sinal */
    return 1 + der_len_len(2 * i) + 2 * i;
}
int EVP_PKEY_size(const EVP_PKEY *p) {
    void *k = pkey_seckey(p);
    if (!k) return 0;
    if (p->type == EVP_PKEY_RSA) return (int)SecKeyGetBlockSize(k);
    return (int)ecdsa_max(((EC_KEY *)p->ptr)->group->bytes);
}
static int seckey_is_private(void *key) {
    void *a = SecKeyCopyAttributes(key);
    if (!a) return 0;
    void *c = CFDictionaryGetValue(a, kSecAttrKeyClass);
    int r = c && CFEqual(c, kSecAttrKeyClassPrivate);
    CFRelease(a);
    return r;
}
/* SecKeyRef (a referência passa para o EVP_PKEY) -> EVP_PKEY RSA ou EC */
EVP_PKEY *cx_bssl_pkey_from_seckey(void *key) {
    if (!key) return 0;
    void *a = SecKeyCopyAttributes(key);
    void *t = a ? CFDictionaryGetValue(a, kSecAttrKeyType) : 0;
    int rsa = t && CFEqual(t, kSecAttrKeyTypeRSA);
    if (a) CFRelease(a);
    EVP_PKEY *p = EVP_PKEY_new();
    if (!p) { CFRelease(key); return 0; }
    if (rsa) {
        RSA *r = calloc(1, sizeof *r);
        if (!r) goto fail;
        r->refs = 1; r->key = key;
        p->type = EVP_PKEY_RSA; p->ptr = r;
    } else {
        size_t b = SecKeyGetBlockSize(key);
        const EC_GROUP *g = b == 32 ? &grp_p256 : b == 48 ? &grp_p384 : b == 66 ? &grp_p521 : 0;
        if (!g) { BSSL_ERR(ERR_LIB_EVP, 128); goto fail; }
        EC_KEY *e = calloc(1, sizeof *e);
        if (!e) goto fail;
        e->refs = 1; e->key = key; e->group = g;
        p->type = EVP_PKEY_EC; p->ptr = e;
    }
    return p;
fail:
    CFRelease(key);
    EVP_PKEY_free(p);
    return 0;
}
/* CBS (bytestring.h): {data, len}; lê um SEQUENCE DER inteiro e avança */
typedef struct { const u8 *data; size_t len; } CBS;
static size_t der_elem_len(const CBS *c) {
    if (c->len < 2 || c->data[0] != 0x30) return 0;
    size_t l = c->data[1], h = 2;
    if (l & 0x80) {
        unsigned k = l & 0x7f;
        if (!k || k > 4 || c->len < 2 + k) return 0;
        l = 0;
        for (unsigned i = 0; i < k; i++) l = l << 8 | c->data[2 + i];
        h += k;
    }
    return h + l <= c->len ? h + l : 0;
}
static EVP_PKEY *parse_key(CBS *cbs, int priv) {
    size_t n = cbs ? der_elem_len(cbs) : 0;
    void *k = n ? (priv ? cx_seckey_import(cbs->data, (u32)n, 1) : cx_seckey_from_spki(cbs->data, (u32)n)) : 0;
    if (!k) { BSSL_ERR(ERR_LIB_EVP, 102); return 0; }
    EVP_PKEY *p = cx_bssl_pkey_from_seckey(k);
    if (p) { cbs->data += n; cbs->len -= n; }
    return p;
}
EVP_PKEY *EVP_parse_public_key(CBS *cbs) { return parse_key(cbs, 0); }
EVP_PKEY *EVP_parse_private_key(CBS *cbs) { return parse_key(cbs, 1); }

/* ================================================================ EVP_MD_CTX (layout de env_md_ctx_st) */
enum { OP_SIGN = 1, OP_VERIFY = 2 };
typedef struct evp_pkey_ctx_st { EVP_PKEY *pkey; const EVP_MD *md; int op, padding, saltlen; } EVP_PKEY_CTX;
typedef struct env_md_ctx_st { const EVP_MD *digest; void *md_data; EVP_PKEY_CTX *pctx; const void *pctx_ops; } EVP_MD_CTX;
static const int pctx_owned;             /* pctx_ops != 0: o EVP_MD_CTX é dono do pctx */

static void pkey_ctx_free(EVP_PKEY_CTX *pc) {
    if (!pc) return;
    EVP_PKEY_free(pc->pkey);
    free(pc);
}
static EVP_PKEY_CTX *pkey_ctx_dup(const EVP_PKEY_CTX *pc) {
    EVP_PKEY_CTX *n = malloc(sizeof *n);
    if (!n) { BSSL_ERR(ERR_LIB_EVP, ERR_R_MALLOC_FAILURE); return 0; }
    *n = *pc;
    if (n->pkey) EVP_PKEY_up_ref(n->pkey);
    return n;
}
void EVP_MD_CTX_init(EVP_MD_CTX *ctx) { memset(ctx, 0, sizeof *ctx); }
int EVP_MD_CTX_cleanup(EVP_MD_CTX *ctx) {
    if (ctx->md_data) { OPENSSL_cleanse(ctx->md_data, sizeof(md_state)); free(ctx->md_data); }
    if (ctx->pctx && ctx->pctx_ops) pkey_ctx_free(ctx->pctx);
    memset(ctx, 0, sizeof *ctx);
    return 1;
}
EVP_MD_CTX *EVP_MD_CTX_create(void) {
    EVP_MD_CTX *c = calloc(1, sizeof *c);
    if (!c) BSSL_ERR(ERR_LIB_EVP, ERR_R_MALLOC_FAILURE);
    return c;
}
void EVP_MD_CTX_destroy(EVP_MD_CTX *ctx) {
    if (!ctx) return;
    EVP_MD_CTX_cleanup(ctx);
    free(ctx);
}
int EVP_DigestInit_ex(EVP_MD_CTX *ctx, const EVP_MD *type, void *engine) {
    (void)engine;
    if (!type) { BSSL_ERR(ERR_LIB_DIGEST, 100); return 0; }
    if (ctx->digest != type || !ctx->md_data) {
        void *d = malloc(sizeof(md_state));
        if (!d) { BSSL_ERR(ERR_LIB_DIGEST, ERR_R_MALLOC_FAILURE); return 0; }
        if (ctx->md_data) { OPENSSL_cleanse(ctx->md_data, sizeof(md_state)); free(ctx->md_data); }
        ctx->md_data = d;
        ctx->digest = type;
    }
    md_init(type->alg, ctx->md_data);
    return 1;
}
int EVP_DigestUpdate(EVP_MD_CTX *ctx, const void *data, size_t len) {
    if (!ctx->digest || !ctx->md_data) { BSSL_ERR(ERR_LIB_DIGEST, 100); return 0; }
    md_update(ctx->digest->alg, ctx->md_data, data, len);
    return 1;
}
int EVP_DigestFinal_ex(EVP_MD_CTX *ctx, u8 *out, unsigned *out_size) {
    if (!ctx->digest || !ctx->md_data) { BSSL_ERR(ERR_LIB_DIGEST, 100); return 0; }
    md_final(ctx->digest->alg, ctx->md_data, out);
    if (out_size) *out_size = ctx->digest->md_size;
    OPENSSL_cleanse(ctx->md_data, sizeof(md_state));
    return 1;
}
int EVP_MD_CTX_copy_ex(EVP_MD_CTX *out, const EVP_MD_CTX *in) {
    if (!in || !in->digest || !in->md_data) { BSSL_ERR(ERR_LIB_DIGEST, 100); return 0; }
    if (out == in) return 1;
    EVP_PKEY_CTX *pc = 0;
    if (in->pctx) {
        if (!(pc = pkey_ctx_dup(in->pctx))) return 0;
    }
    void *d = malloc(sizeof(md_state));
    if (!d) { pkey_ctx_free(pc); BSSL_ERR(ERR_LIB_DIGEST, ERR_R_MALLOC_FAILURE); return 0; }
    memcpy(d, in->md_data, sizeof(md_state));
    EVP_MD_CTX_cleanup(out);
    out->digest = in->digest;
    out->md_data = d;
    out->pctx = pc;
    out->pctx_ops = pc ? &pctx_owned : 0;
    return 1;
}

/* ---- assinatura e verificação */
int EVP_PKEY_CTX_set_rsa_padding(EVP_PKEY_CTX *pc, int padding) {
    if (!pc || !pc->pkey || pc->pkey->type != EVP_PKEY_RSA) { BSSL_ERR(ERR_LIB_EVP, 125); return 0; }
    if (padding != RSA_PKCS1_PADDING && padding != RSA_PKCS1_PSS_PADDING && padding != RSA_NO_PADDING &&
        padding != RSA_PKCS1_OAEP_PADDING) { BSSL_ERR(ERR_LIB_EVP, 115); return 0; }
    pc->padding = padding;
    return 1;
}
int EVP_PKEY_CTX_set_rsa_pss_saltlen(EVP_PKEY_CTX *pc, int saltlen) {
    if (!pc || !pc->pkey || pc->pkey->type != EVP_PKEY_RSA) { BSSL_ERR(ERR_LIB_EVP, 125); return 0; }
    if (pc->padding != RSA_PKCS1_PSS_PADDING || saltlen < -2) { BSSL_ERR(ERR_LIB_EVP, 116); return 0; }
    pc->saltlen = saltlen;
    return 1;
}
static int sign_init(EVP_MD_CTX *ctx, EVP_PKEY_CTX **out_pctx, const EVP_MD *md, EVP_PKEY *pkey, int op) {
    if (!pkey || pkey->type == EVP_PKEY_NONE) { BSSL_ERR(ERR_LIB_EVP, 128); return 0; }
    if (pkey->type != EVP_PKEY_RSA && pkey->type != EVP_PKEY_EC) { BSSL_ERR(ERR_LIB_EVP, 125); return 0; }
    if (!pkey_seckey(pkey)) { BSSL_ERR(ERR_LIB_EVP, 120); return 0; }
    if (!md) { BSSL_ERR(ERR_LIB_EVP, 119); return 0; }
    EVP_PKEY_CTX *pc = calloc(1, sizeof *pc);
    if (!pc) { BSSL_ERR(ERR_LIB_EVP, ERR_R_MALLOC_FAILURE); return 0; }
    EVP_PKEY_up_ref(pkey);
    pc->pkey = pkey;
    pc->md = md;
    pc->op = op;
    pc->padding = RSA_PKCS1_PADDING;
    pc->saltlen = -2;
    if (!EVP_DigestInit_ex(ctx, md, 0)) { pkey_ctx_free(pc); return 0; }
    if (ctx->pctx && ctx->pctx_ops) pkey_ctx_free(ctx->pctx);
    ctx->pctx = pc;
    ctx->pctx_ops = &pctx_owned;
    if (out_pctx) *out_pctx = pc;
    return 1;
}
int EVP_DigestSignInit(EVP_MD_CTX *ctx, EVP_PKEY_CTX **pctx, const EVP_MD *md, void *engine, EVP_PKEY *pkey) {
    (void)engine;
    return sign_init(ctx, pctx, md, pkey, OP_SIGN);
}
int EVP_DigestVerifyInit(EVP_MD_CTX *ctx, EVP_PKEY_CTX **pctx, const EVP_MD *md, void *engine, EVP_PKEY *pkey) {
    (void)engine;
    return sign_init(ctx, pctx, md, pkey, OP_VERIFY);
}
int EVP_DigestVerifyUpdate(EVP_MD_CTX *ctx, const void *data, size_t len) {
    if (!ctx->pctx || ctx->pctx->op != OP_VERIFY) { BSSL_ERR(ERR_LIB_EVP, 123); return 0; }
    return EVP_DigestUpdate(ctx, data, len);
}
/* resumo do que entrou até agora, sem estragar o ctx (o BoringSSL também finaliza uma cópia) */
static int digest_snapshot(const EVP_MD_CTX *ctx, u8 *out, unsigned *n) {
    if (!ctx->digest || !ctx->md_data) { BSSL_ERR(ERR_LIB_DIGEST, 100); return 0; }
    md_state s;
    memcpy(&s, ctx->md_data, sizeof s);
    md_final(ctx->digest->alg, &s, out);
    OPENSSL_cleanse(&s, sizeof s);
    *n = ctx->digest->md_size;
    return 1;
}
static const void *sig_alg(const EVP_PKEY_CTX *pc, int signing) {
    int alg = pc->md->alg;
    if (alg == A_MD5) { BSSL_ERR(ERR_LIB_EVP, 111); return 0; }
    if (pc->pkey->type == EVP_PKEY_EC) {
        switch (alg) {
        case A_SHA1: return kSecKeyAlgorithmECDSASignatureDigestX962SHA1;
        case A_SHA224: return kSecKeyAlgorithmECDSASignatureDigestX962SHA224;
        case A_SHA256: return kSecKeyAlgorithmECDSASignatureDigestX962SHA256;
        case A_SHA384: return kSecKeyAlgorithmECDSASignatureDigestX962SHA384;
        default: return kSecKeyAlgorithmECDSASignatureDigestX962SHA512;
        }
    }
    if (pc->padding == RSA_PKCS1_PADDING) {
        switch (alg) {
        case A_SHA1: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA1;
        case A_SHA224: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA224;
        case A_SHA256: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256;
        case A_SHA384: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA384;
        default: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA512;
        }
    }
    if (pc->padding == RSA_PKCS1_PSS_PADDING) {
        /* o SecKey assina com sal = tamanho do resumo e verifica com qualquer sal */
        if (signing && pc->saltlen != -1 && pc->saltlen != -2 && pc->saltlen != (int)pc->md->md_size) {
            BSSL_ERR(ERR_LIB_EVP, 116);
            return 0;
        }
        switch (alg) {
        case A_SHA1: return kSecKeyAlgorithmRSASignatureDigestPSSSHA1;
        case A_SHA224: return kSecKeyAlgorithmRSASignatureDigestPSSSHA224;
        case A_SHA256: return kSecKeyAlgorithmRSASignatureDigestPSSSHA256;
        case A_SHA384: return kSecKeyAlgorithmRSASignatureDigestPSSSHA384;
        default: return kSecKeyAlgorithmRSASignatureDigestPSSSHA512;
        }
    }
    BSSL_ERR(ERR_LIB_EVP, 115);
    return 0;
}
int EVP_DigestVerifyFinal(EVP_MD_CTX *ctx, const u8 *sig, size_t sig_len) {
    EVP_PKEY_CTX *pc = ctx->pctx;
    if (!pc || pc->op != OP_VERIFY) { BSSL_ERR(ERR_LIB_EVP, 123); return 0; }
    u8 dg[64];
    unsigned dn;
    if (!digest_snapshot(ctx, dg, &dn)) return 0;
    const void *alg = sig_alg(pc, 0);
    if (!alg) return 0;
    void *d = cx_data_new(dg, dn), *s = cx_data_new(sig, sig_len);
    int ok = d && s && SecKeyVerifySignature(pkey_seckey(pc->pkey), alg, d, s, 0);
    if (d) CFRelease(d);
    if (s) CFRelease(s);
    if (!ok) BSSL_ERR(ERR_LIB_EVP, 131);
    return ok;
}
int EVP_DigestVerify(EVP_MD_CTX *ctx, const u8 *sig, size_t sig_len, const u8 *data, size_t len) {
    return EVP_DigestVerifyUpdate(ctx, data, len) && EVP_DigestVerifyFinal(ctx, sig, sig_len);
}
int EVP_DigestSign(EVP_MD_CTX *ctx, u8 *out_sig, size_t *out_sig_len, const u8 *data, size_t len) {
    EVP_PKEY_CTX *pc = ctx->pctx;
    if (!pc || pc->op != OP_SIGN) { BSSL_ERR(ERR_LIB_EVP, 123); return 0; }
    size_t max = (size_t)EVP_PKEY_size(pc->pkey);
    if (!out_sig) { *out_sig_len = max; return 1; }
    if (*out_sig_len < max) { BSSL_ERR(ERR_LIB_EVP, 100); return 0; }
    void *key = pkey_seckey(pc->pkey);
    if (!seckey_is_private(key)) { BSSL_ERR(ERR_LIB_EVP, 125); return 0; }
    if (!EVP_DigestUpdate(ctx, data, len)) return 0;
    u8 dg[64];
    unsigned dn;
    if (!digest_snapshot(ctx, dg, &dn)) return 0;
    const void *alg = sig_alg(pc, 1);
    if (!alg) return 0;
    void *d = cx_data_new(dg, dn);
    void *s = d ? SecKeyCreateSignature(key, alg, d, 0) : 0;
    if (d) CFRelease(d);
    if (!s) { BSSL_ERR(ERR_LIB_EVP, ERR_R_INTERNAL_ERROR); return 0; }
    size_t n = (size_t)CFDataGetLength(s);
    int ok = n <= *out_sig_len;
    if (ok) { memcpy(out_sig, CFDataGetBytePtr(s), n); *out_sig_len = n; }
    else BSSL_ERR(ERR_LIB_EVP, 100);
    CFRelease(s);
    return ok;
}

/* ================================================================ HMAC (layout de hmac_ctx_st) */
typedef struct hmac_ctx_st { const EVP_MD *md; EVP_MD_CTX md_ctx, i_ctx, o_ctx; } HMAC_CTX;
void HMAC_CTX_init(HMAC_CTX *ctx) { memset(ctx, 0, sizeof *ctx); }
void HMAC_CTX_cleanup(HMAC_CTX *ctx) {
    EVP_MD_CTX_cleanup(&ctx->i_ctx);
    EVP_MD_CTX_cleanup(&ctx->o_ctx);
    EVP_MD_CTX_cleanup(&ctx->md_ctx);
    OPENSSL_cleanse(ctx, sizeof *ctx);
}
int HMAC_Init_ex(HMAC_CTX *ctx, const void *key, size_t key_len, const EVP_MD *md, void *impl) {
    (void)impl;
    if (!md) md = ctx->md;
    if (!md) { BSSL_ERR(ERR_LIB_HMAC, ERR_R_PASSED_NULL_PARAMETER); return 0; }
    if (md != ctx->md || key) {
        u8 kb[128], pad[128];
        unsigned bs = md->block_size, kl = 0;
        memset(kb, 0, sizeof kb);
        if (key_len > bs) {
            if (!EVP_DigestInit_ex(&ctx->md_ctx, md, 0) || !EVP_DigestUpdate(&ctx->md_ctx, key, key_len) ||
                !EVP_DigestFinal_ex(&ctx->md_ctx, kb, &kl)) return 0;
        } else if (key_len) memcpy(kb, key, key_len);
        for (unsigned i = 0; i < bs; i++) pad[i] = kb[i] ^ 0x36;
        if (!EVP_DigestInit_ex(&ctx->i_ctx, md, 0) || !EVP_DigestUpdate(&ctx->i_ctx, pad, bs)) return 0;
        for (unsigned i = 0; i < bs; i++) pad[i] = kb[i] ^ 0x5c;
        if (!EVP_DigestInit_ex(&ctx->o_ctx, md, 0) || !EVP_DigestUpdate(&ctx->o_ctx, pad, bs)) return 0;
        OPENSSL_cleanse(kb, sizeof kb);
        OPENSSL_cleanse(pad, sizeof pad);
        ctx->md = md;
    }
    return EVP_MD_CTX_copy_ex(&ctx->md_ctx, &ctx->i_ctx);
}
int HMAC_Update(HMAC_CTX *ctx, const u8 *data, size_t len) { return EVP_DigestUpdate(&ctx->md_ctx, data, len); }
int HMAC_Final(HMAC_CTX *ctx, u8 *out, unsigned *out_len) {
    u8 buf[64];
    unsigned n;
    if (!EVP_DigestFinal_ex(&ctx->md_ctx, buf, &n) || !EVP_MD_CTX_copy_ex(&ctx->md_ctx, &ctx->o_ctx) ||
        !EVP_DigestUpdate(&ctx->md_ctx, buf, n) || !EVP_DigestFinal_ex(&ctx->md_ctx, out, out_len)) {
        if (out_len) *out_len = 0;
        return 0;
    }
    return 1;
}
int HMAC_CTX_copy_ex(HMAC_CTX *dest, const HMAC_CTX *src) {
    if (!EVP_MD_CTX_copy_ex(&dest->i_ctx, &src->i_ctx) || !EVP_MD_CTX_copy_ex(&dest->o_ctx, &src->o_ctx) ||
        !EVP_MD_CTX_copy_ex(&dest->md_ctx, &src->md_ctx)) return 0;
    dest->md = src->md;
    return 1;
}
u8 *HMAC(const EVP_MD *md, const void *key, size_t key_len, const u8 *data, size_t len, u8 *out, unsigned *out_len) {
    HMAC_CTX c;
    HMAC_CTX_init(&c);
    int ok = HMAC_Init_ex(&c, key, key_len, md, 0) && HMAC_Update(&c, data, len) && HMAC_Final(&c, out, out_len);
    HMAC_CTX_cleanup(&c);
    return ok ? out : 0;
}

/* ================================================================ EVP_CIPHER_CTX (layout de evp_cipher_ctx_st)
 * O subconjunto do macOS não exporta EVP_CipherInit_ex: um ctx só ganha cifra por um EVP_CIPHER do próprio app. */
typedef struct evp_cipher_ctx_st EVP_CIPHER_CTX;
typedef struct evp_cipher_st {
    int nid;
    unsigned block_size, key_len, iv_len, ctx_size;
    u32 flags;
    void *app_data;
    int (*init)(EVP_CIPHER_CTX *, const u8 *, const u8 *, int);
    int (*cipher)(EVP_CIPHER_CTX *, u8 *, const u8 *, size_t);
    void (*cleanup)(EVP_CIPHER_CTX *);
    int (*ctrl)(EVP_CIPHER_CTX *, int, int, void *);
} EVP_CIPHER;
struct evp_cipher_ctx_st {
    const EVP_CIPHER *cipher;
    void *app_data;
    void *cipher_data;
    unsigned key_len;
    int encrypt;
    u32 flags;
    u8 oiv[16], iv[16], buf[32];
    int buf_len;
    unsigned num;
    int final_used, block_mask;
    u8 final[32];
};
#define EVP_CIPH_NO_PADDING 0x800
int EVP_CIPHER_CTX_set_padding(EVP_CIPHER_CTX *ctx, int pad) {
    if (pad) ctx->flags &= ~(u32)EVP_CIPH_NO_PADDING;
    else ctx->flags |= EVP_CIPH_NO_PADDING;
    return 1;
}
int EVP_CIPHER_CTX_ctrl(EVP_CIPHER_CTX *ctx, int command, int arg, void *ptr) {
    if (!ctx->cipher) { BSSL_ERR(ERR_LIB_CIPHER, 114); return 0; }
    if (!ctx->cipher->ctrl) { BSSL_ERR(ERR_LIB_CIPHER, 104); return 0; }
    int r = ctx->cipher->ctrl(ctx, command, arg, ptr);
    if (r == -1) { BSSL_ERR(ERR_LIB_CIPHER, 105); return 0; }
    return r;
}
unsigned EVP_CIPHER_CTX_iv_length(const EVP_CIPHER_CTX *ctx) { return ctx->cipher ? ctx->cipher->iv_len : 0; }
int EVP_CIPHER_CTX_cleanup(EVP_CIPHER_CTX *ctx) {
    if (ctx->cipher && ctx->cipher->cleanup) ctx->cipher->cleanup(ctx);
    /* cipher_data nasce no EVP_CipherInit_ex, que não existe aqui: quem pôs o ponteiro é dono dele. Só limpa. */
    if (ctx->cipher_data && ctx->cipher && ctx->cipher->ctx_size) OPENSSL_cleanse(ctx->cipher_data, ctx->cipher->ctx_size);
    memset(ctx, 0, sizeof *ctx);
    return 1;
}
