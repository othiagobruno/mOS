/*
 * mOS libSystem — /usr/lib/libboringssl.dylib, parte libssl: SSL_CTX, SSL, handshake, leitura/escrita e
 * encerramento sobre o SecureTransport do mOS (securetransport.c), que por sua vez usa o motor TLS do kernel
 * (kernel/net/tls.c: TLS 1.3/1.2). Um motor TLS só no sistema, como o resto da camada.
 *
 * Como funciona: cada SSL tem um SSLContextRef de cliente. As callbacks de E/S do SecureTransport leem do rbio e
 * escrevem no wbio do SSL (BIO de socket, de arquivo ou um BIO_METHOD do próprio app). "Tentar de novo" no BIO vira
 * errSSLWouldBlock no SecureTransport e SSL_ERROR_WANT_READ/WANT_WRITE aqui; o estado do registro parcial fica no
 * SecureTransport, então a chamada pode ser repetida.
 *
 * Semântica do BoringSSL que vale aqui:
 *  - verificação padrão = SSL_VERIFY_NONE (o subconjunto do macOS não exporta SSL_CTX_set_verify): a cadeia não é
 *    conferida, só negociada. SNI e nome entram por SSL_set_tlsext_host_name.
 *  - SSL_write sem SSL_MODE_ENABLE_PARTIAL_WRITE: devolve num inteiro ou -1 com WANT_WRITE; na repetição o app
 *    passa o mesmo buffer e o que já foi aceito não é cifrado de novo.
 *  - SSL_shutdown: 0 depois de mandar o close_notify sem ter recebido o do outro lado, 1 se já recebeu. Uma
 *    segunda chamada devolve 1 sem esperar o close_notify do par (o SecureTransport solta a sessão ao fechar).
 * Limites: só o lado cliente. SSL_accept falha com SSL_R_NO_CERTIFICATE_SET (o subconjunto não exporta como pôr
 * certificado e chave no SSL, e o SecureTransport do mOS não faz servidor).
 */
#include "boringssl_mos.h"

typedef int OSStatus;
enum {
    errSecSuccess = 0, errSecIO = -36, errSSLProtocol = -9800, errSSLNegotiation = -9801, errSSLFatalAlert = -9802,
    errSSLWouldBlock = -9803, errSSLClosedGraceful = -9805, errSSLClosedAbort = -9806, errSSLXCertChainInvalid = -9807,
    errSSLBadCert = -9808, errSSLUnknownRootCert = -9812, errSSLNoRootCert = -9813, errSSLCertExpired = -9814,
    errSSLCertNotYetValid = -9815, errSSLClosedNoNotify = -9816, errSSLPeerAuthCompleted = -9841,
    errSSLBadConfiguration = -9848,
};
enum { kSSLClientSide = 1, kSSLStreamType = 0 };
enum { kTLSProtocol12 = 8, kTLSProtocol13 = 10 };
void *SSLCreateContext(void *alloc, int side, int type);
OSStatus SSLSetIOFuncs(void *ctx, void *rd, void *wr);
OSStatus SSLSetConnection(void *ctx, const void *conn);
OSStatus SSLSetPeerDomainName(void *ctx, const char *name, size_t len);
OSStatus SSLSetEnableCertVerify(void *ctx, unsigned char on);
OSStatus SSLSetProtocolVersionMin(void *ctx, int v);
OSStatus SSLSetProtocolVersionMax(void *ctx, int v);
OSStatus SSLHandshake(void *ctx);
OSStatus SSLRead(void *ctx, void *buf, size_t len, size_t *done);
OSStatus SSLWrite(void *ctx, const void *data, size_t len, size_t *done);
OSStatus SSLClose(void *ctx);
void CFRelease(const void *o);
u32 ERR_peek_error(void);

#define SSL_ERROR_NONE 0
#define SSL_ERROR_SSL 1
#define SSL_ERROR_WANT_READ 2
#define SSL_ERROR_WANT_WRITE 3
#define SSL_ERROR_SYSCALL 5
#define SSL_ERROR_ZERO_RETURN 6
#define SSL_SENT_SHUTDOWN 1
#define SSL_RECEIVED_SHUTDOWN 2
#define SSL_OP_NO_TLSv1_2 0x08000000u
#define SSL_OP_NO_TLSv1_3 0x20000000u
/* motivos de ssl.h */
#define SSL_R_BAD_ALERT 102
#define SSL_R_CERTIFICATE_VERIFY_FAILED 125
#define SSL_R_CONNECTION_REJECTED 133
#define SSL_R_NO_CERTIFICATE_SET 174
#define SSL_R_NULL_SSL_CTX 185
#define SSL_R_PROTOCOL_IS_SHUTDOWN 194
#define SSL_R_SSL_HANDSHAKE_FAILURE 215
#define SSL_R_UNINITIALIZED 226
#define SSL_R_UNSUPPORTED_PROTOCOL 240

typedef struct ssl_method_st { int dummy; } SSL_METHOD;
typedef struct ssl_ctx_st { unsigned refs; u32 options, mode; const SSL_METHOD *method; } SSL_CTX;
typedef struct ssl_st {
    SSL_CTX *ctx;
    void *st;                            /* SSLContextRef */
    BIO *rbio, *wbio;
    u32 options;
    int server;                          /* -1 indefinido, 0 cliente, 1 servidor */
    int hs_done, shutdown, last_err, want;
    int io_eof, io_err;                  /* o rbio deu fim/erro (não "tente de novo") */
    size_t wpend;                        /* SSL_write: bytes do buffer atual já aceitos */
    char *host;
    CRYPTO_EX_DATA ex;
} SSL;

static const SSL_METHOD tls_method = {0};
const SSL_METHOD *TLS_with_buffers_method(void) { return &tls_method; }

/* ================================================================ SSL_CTX */
SSL_CTX *SSL_CTX_new(const SSL_METHOD *method) {
    SSL_CTX *c = calloc(1, sizeof *c);
    if (!c) { BSSL_ERR(ERR_LIB_SSL, ERR_R_MALLOC_FAILURE); return 0; }
    c->refs = 1;
    c->method = method ? method : &tls_method;
    return c;
}
void SSL_CTX_free(SSL_CTX *c) {
    if (!c || __atomic_sub_fetch(&c->refs, 1, __ATOMIC_ACQ_REL)) return;
    free(c);
}
u32 SSL_CTX_set_options(SSL_CTX *c, u32 options) { c->options |= options; return c->options; }

/* ================================================================ SSL */
SSL *SSL_new(SSL_CTX *ctx) {
    if (!ctx) { BSSL_ERR(ERR_LIB_SSL, SSL_R_NULL_SSL_CTX); return 0; }
    SSL *s = calloc(1, sizeof *s);
    if (!s) { BSSL_ERR(ERR_LIB_SSL, ERR_R_MALLOC_FAILURE); return 0; }
    __atomic_fetch_add(&ctx->refs, 1, __ATOMIC_RELAXED);
    s->ctx = ctx;
    s->options = ctx->options;
    s->server = -1;
    CRYPTO_new_ex_data(&s->ex);
    return s;
}
void SSL_free(SSL *s) {
    if (!s) return;
    CRYPTO_free_ex_data(0, s, &s->ex);
    if (s->st) CFRelease(s->st);
    if (s->rbio != s->wbio) BIO_free(s->wbio);
    BIO_free(s->rbio);
    free(s->host);
    SSL_CTX_free(s->ctx);
    free(s);
}
/* o SSL fica dono das duas pontas (uma referência só quando rbio == wbio) */
void SSL_set_bio(SSL *s, BIO *rbio, BIO *wbio) {
    BIO *or_ = s->rbio, *ow = s->wbio;
    if (rbio == or_ && wbio == ow) return;
    if (ow && ow != or_ && ow != rbio && ow != wbio) BIO_free(ow);
    if (or_ && or_ != rbio && or_ != wbio) BIO_free(or_);
    s->rbio = rbio;
    s->wbio = wbio;
}
int SSL_set_ex_data(SSL *s, int idx, void *arg) { return CRYPTO_set_ex_data(&s->ex, idx, arg); }
void *SSL_get_ex_data(const SSL *s, int idx) { return CRYPTO_get_ex_data(&s->ex, idx); }
void SSL_set_connect_state(SSL *s) { s->server = 0; }
void SSL_set_accept_state(SSL *s) { s->server = 1; }
int SSL_set_tlsext_host_name(SSL *s, const char *name) {
    free(s->host);
    s->host = 0;
    if (!name) return 1;
    size_t n = strlen(name);
    if (!n || n > 255) { BSSL_ERR(ERR_LIB_SSL, ERR_R_OVERFLOW); return 0; }
    if (!(s->host = strdup(name))) { BSSL_ERR(ERR_LIB_SSL, ERR_R_MALLOC_FAILURE); return 0; }
    return 1;
}

/* ---- callbacks de E/S do SecureTransport: conn = SSL * */
static OSStatus io_read(const void *conn, void *data, size_t *len) {
    SSL *s = (SSL *)conn;
    size_t want = *len;
    *len = 0;
    if (!s->rbio) { s->io_err = 1; return errSecIO; }
    int r = BIO_read(s->rbio, data, want > 0x7fffffff ? 0x7fffffff : (int)want);
    if (r > 0) { *len = (size_t)r; return errSecSuccess; }
    if (s->rbio->flags & BIO_FLAGS_SHOULD_RETRY) { s->want = SSL_ERROR_WANT_READ; return errSSLWouldBlock; }
    if (r == 0) { s->io_eof = 1; return errSSLClosedNoNotify; }
    s->io_err = 1;
    return errSecIO;
}
static OSStatus io_write(const void *conn, const void *data, size_t *len) {
    SSL *s = (SSL *)conn;
    size_t want = *len;
    *len = 0;
    if (!s->wbio) { s->io_err = 1; return errSecIO; }
    int r = BIO_write(s->wbio, data, want > 0x7fffffff ? 0x7fffffff : (int)want);
    if (r > 0) { *len = (size_t)r; BIO_flush(s->wbio); return errSecSuccess; }
    if (s->wbio->flags & BIO_FLAGS_SHOULD_RETRY) { s->want = SSL_ERROR_WANT_WRITE; return errSSLWouldBlock; }
    s->io_err = 1;
    return errSecIO;
}

static int ssl_setup(SSL *s) {
    if (s->st) return 1;
    if (!s->rbio || !s->wbio) { BSSL_ERR(ERR_LIB_SSL, SSL_R_UNINITIALIZED); return 0; }
    void *st = SSLCreateContext(0, kSSLClientSide, kSSLStreamType);
    if (!st) { BSSL_ERR(ERR_LIB_SSL, ERR_R_MALLOC_FAILURE); return 0; }
    SSLSetIOFuncs(st, (void *)io_read, (void *)io_write);
    SSLSetConnection(st, s);
    SSLSetEnableCertVerify(st, 0);               /* SSL_VERIFY_NONE, o padrão do BoringSSL */
    if (s->host) SSLSetPeerDomainName(st, s->host, strlen(s->host));
    int vmin = kTLSProtocol12, vmax = kTLSProtocol13;
    if (s->options & SSL_OP_NO_TLSv1_3) vmax = kTLSProtocol12;
    if (s->options & SSL_OP_NO_TLSv1_2) vmin = kTLSProtocol13;
    if (vmin > vmax) { CFRelease(st); BSSL_ERR(ERR_LIB_SSL, SSL_R_UNSUPPORTED_PROTOCOL); return 0; }
    SSLSetProtocolVersionMin(st, vmin);
    SSLSetProtocolVersionMax(st, vmax);
    s->st = st;
    return 1;
}
/* status do SecureTransport -> retorno e SSL_get_error; 1 = deu certo */
static int fail(SSL *s, OSStatus st) {
    if (st == errSSLWouldBlock) { s->last_err = s->want ? s->want : SSL_ERROR_WANT_READ; return -1; }
    if (s->io_err || ((st == errSSLClosedNoNotify || st == errSSLClosedAbort) && s->io_eof)) {
        if (s->io_err) BSSL_ERR(ERR_LIB_SYS, 0);
        s->last_err = SSL_ERROR_SYSCALL;
        return s->io_err ? -1 : 0;
    }
    int reason = SSL_R_SSL_HANDSHAKE_FAILURE;
    switch (st) {
    case errSSLXCertChainInvalid: case errSSLBadCert: case errSSLUnknownRootCert: case errSSLNoRootCert:
    case errSSLCertExpired: case errSSLCertNotYetValid: reason = SSL_R_CERTIFICATE_VERIFY_FAILED; break;
    case errSSLFatalAlert: reason = SSL_R_BAD_ALERT; break;
    case errSSLClosedAbort: reason = SSL_R_CONNECTION_REJECTED; break;
    case errSSLBadConfiguration: reason = SSL_R_UNSUPPORTED_PROTOCOL; break;
    default: break;
    }
    BSSL_ERR(ERR_LIB_SSL, reason);
    s->last_err = SSL_ERROR_SSL;
    return -1;
}
static int handshake(SSL *s) {
    s->last_err = SSL_ERROR_NONE;
    s->want = 0;
    if (s->hs_done) return 1;
    if (s->server == 1) { BSSL_ERR(ERR_LIB_SSL, SSL_R_NO_CERTIFICATE_SET); s->last_err = SSL_ERROR_SSL; return -1; }
    if (!ssl_setup(s)) { s->last_err = SSL_ERROR_SSL; return -1; }
    OSStatus st = SSLHandshake(s->st);
    if (st == errSSLPeerAuthCompleted) st = SSLHandshake(s->st);
    if (st) return fail(s, st);
    s->hs_done = 1;
    return 1;
}
int SSL_connect(SSL *s) {
    if (s->server < 0) s->server = 0;
    return handshake(s);
}
int SSL_accept(SSL *s) {
    if (s->server < 0) s->server = 1;
    return handshake(s);
}
int SSL_do_handshake(SSL *s) {
    if (s->server < 0) { BSSL_ERR(ERR_LIB_SSL, ERR_R_SHOULD_NOT_HAVE_BEEN_CALLED); s->last_err = SSL_ERROR_SSL; return -1; }
    return handshake(s);
}

int SSL_read(SSL *s, void *buf, int num) {
    if (s->server < 0) s->server = 0;
    int r = handshake(s);
    if (r <= 0) return r;
    if (s->shutdown & SSL_RECEIVED_SHUTDOWN) { s->last_err = SSL_ERROR_ZERO_RETURN; return 0; }
    if (num <= 0) return 0;
    size_t done = 0;
    OSStatus st = SSLRead(s->st, buf, (size_t)num, &done);
    if (done) return (int)done;
    if (st == errSSLClosedGraceful) {
        s->shutdown |= SSL_RECEIVED_SHUTDOWN;
        s->last_err = SSL_ERROR_ZERO_RETURN;
        return 0;
    }
    if (st == errSSLClosedNoNotify) { s->last_err = SSL_ERROR_SYSCALL; return 0; }
    if (!st) { s->last_err = SSL_ERROR_WANT_READ; return -1; }
    return fail(s, st);
}
int SSL_write(SSL *s, const void *buf, int num) {
    if (s->server < 0) s->server = 0;
    if (s->shutdown & SSL_SENT_SHUTDOWN) {
        BSSL_ERR(ERR_LIB_SSL, SSL_R_PROTOCOL_IS_SHUTDOWN);
        s->last_err = SSL_ERROR_SSL;
        return -1;
    }
    int r = handshake(s);
    if (r <= 0) return r;
    if (num <= 0) return 0;
    if (s->wpend > (size_t)num) s->wpend = 0;     /* buffer diferente do da tentativa anterior */
    while (s->wpend < (size_t)num) {
        size_t done = 0;
        OSStatus st = SSLWrite(s->st, (const u8 *)buf + s->wpend, (size_t)num - s->wpend, &done);
        s->wpend += done;
        if (st == errSSLWouldBlock || (!st && !done)) {
            if (s->wpend == (size_t)num) break;
            s->last_err = s->want ? s->want : SSL_ERROR_WANT_WRITE;
            return -1;
        }
        if (st) { s->wpend = 0; return fail(s, st); }
    }
    s->wpend = 0;
    return num;
}
int SSL_shutdown(SSL *s) {
    s->last_err = SSL_ERROR_NONE;
    if (!s->hs_done) { BSSL_ERR(ERR_LIB_SSL, SSL_R_UNINITIALIZED); s->last_err = SSL_ERROR_SSL; return -1; }
    if (s->shutdown & SSL_SENT_SHUTDOWN) return 1;
    SSLClose(s->st);
    s->shutdown |= SSL_SENT_SHUTDOWN;
    return s->shutdown & SSL_RECEIVED_SHUTDOWN ? 1 : 0;
}
int SSL_get_error(const SSL *s, int ret) {
    if (ret > 0) return SSL_ERROR_NONE;
    /* a ordem do BoringSSL: erro na fila primeiro (é preciso ERR_clear_error antes da operação) */
    u32 e = ERR_peek_error();
    if (e) return (e >> 24 & 0xff) == ERR_LIB_SYS ? SSL_ERROR_SYSCALL : SSL_ERROR_SSL;
    if (ret == 0 && (s->shutdown & SSL_RECEIVED_SHUTDOWN)) return SSL_ERROR_ZERO_RETURN;
    return s->last_err ? s->last_err : SSL_ERROR_SYSCALL;
}
