/*
 * mOS libSystem — /usr/lib/libboringssl.dylib: tipos compartilhados por boringssl_crypto.c e boringssl_ssl.c.
 *
 * As structs públicas do BoringSSL (bio.h, digest.h, hmac.h, cipher.h, ex_data.h e bn.h da época em que o
 * macOS o empacotou) têm o layout do original: o app aloca EVP_MD_CTX, HMAC_CTX e EVP_CIPHER_CTX na pilha e
 * pode declarar o próprio BIO_METHOD estático e mexer em bio->ptr/bio->init. O resto (EVP_PKEY, RSA, EC_KEY,
 * SSL, SSL_CTX) é opaco no BoringSSL e aqui é nosso.
 */
#pragma once
#include "libc.h"

typedef struct bio_st BIO;
typedef struct bio_method_st BIO_METHOD;
typedef void (*bio_info_cb)(BIO *b, int state, int res);
struct bio_method_st {
    int type;
    const char *name;
    int (*bwrite)(BIO *, const char *, int);
    int (*bread)(BIO *, char *, int);
    int (*bputs)(BIO *, const char *);
    int (*bgets)(BIO *, char *, int);
    long (*ctrl)(BIO *, int, long, void *);
    int (*create)(BIO *);
    int (*destroy)(BIO *);
    long (*callback_ctrl)(BIO *, int, bio_info_cb);
};
struct bio_st {
    const BIO_METHOD *method;
    int init;
    int shutdown;
    int flags;
    int retry_reason;
    int num;
    unsigned references;                 /* CRYPTO_refcount_t */
    void *ptr;
    BIO *next_bio;
    size_t num_read, num_write;
};

#define BIO_TYPE_NONE 0
#define BIO_TYPE_MEM (1 | 0x0400)
#define BIO_TYPE_FILE (2 | 0x0400)
#define BIO_TYPE_SOCKET (5 | 0x0400 | 0x0100)
#define BIO_FLAGS_READ 0x01
#define BIO_FLAGS_WRITE 0x02
#define BIO_FLAGS_IO_SPECIAL 0x04
#define BIO_FLAGS_RWS (BIO_FLAGS_READ | BIO_FLAGS_WRITE | BIO_FLAGS_IO_SPECIAL)
#define BIO_FLAGS_SHOULD_RETRY 0x08
#define BIO_FLAGS_MEM_RDONLY 0x200
#define BIO_CTRL_RESET 1
#define BIO_CTRL_EOF 2
#define BIO_CTRL_GET_CLOSE 8
#define BIO_CTRL_SET_CLOSE 9
#define BIO_CTRL_PENDING 10
#define BIO_CTRL_FLUSH 11
#define BIO_CTRL_WPENDING 13
#define BIO_C_SET_FD 104
#define BIO_C_GET_FD 105
#define BIO_C_SET_FILE_PTR 106
#define BIO_C_GET_FILE_PTR 107
#define BIO_C_SET_BUF_MEM_EOF_RETURN 130
#define BIO_NOCLOSE 0
#define BIO_CLOSE 1

/* CRYPTO_EX_DATA: um ponteiro (STACK_OF(void) *sk no original; aqui a nossa tabela) */
typedef struct { void *sk; } CRYPTO_EX_DATA;

/* ERR_PACK(lib, reason) */
enum {
    ERR_LIB_NONE = 1, ERR_LIB_SYS, ERR_LIB_BN, ERR_LIB_RSA, ERR_LIB_DH, ERR_LIB_EVP, ERR_LIB_BUF, ERR_LIB_OBJ,
    ERR_LIB_PEM, ERR_LIB_DSA, ERR_LIB_X509, ERR_LIB_ASN1, ERR_LIB_CONF, ERR_LIB_CRYPTO, ERR_LIB_EC, ERR_LIB_SSL,
    ERR_LIB_BIO, ERR_LIB_PKCS7, ERR_LIB_PKCS8, ERR_LIB_X509V3, ERR_LIB_RAND, ERR_LIB_ENGINE, ERR_LIB_OCSP,
    ERR_LIB_UI, ERR_LIB_COMP, ERR_LIB_ECDSA, ERR_LIB_ECDH, ERR_LIB_HMAC, ERR_LIB_DIGEST, ERR_LIB_CIPHER,
    ERR_LIB_HKDF, ERR_LIB_USER, ERR_NUM_LIBS
};
#define ERR_R_FATAL 64
#define ERR_R_MALLOC_FAILURE (1 | ERR_R_FATAL)
#define ERR_R_SHOULD_NOT_HAVE_BEEN_CALLED (2 | ERR_R_FATAL)
#define ERR_R_PASSED_NULL_PARAMETER (3 | ERR_R_FATAL)
#define ERR_R_INTERNAL_ERROR (4 | ERR_R_FATAL)
#define ERR_R_OVERFLOW (5 | ERR_R_FATAL)

void ERR_put_error(int library, int unused, int reason, const char *file, unsigned line);
#define BSSL_ERR(lib, reason) ERR_put_error((lib), 0, (reason), __FILE__, __LINE__)

void CRYPTO_new_ex_data(CRYPTO_EX_DATA *ad);
int CRYPTO_set_ex_data(CRYPTO_EX_DATA *ad, int index, void *val);
void *CRYPTO_get_ex_data(const CRYPTO_EX_DATA *ad, int index);
void CRYPTO_free_ex_data(void *ex_data_class, void *obj, CRYPTO_EX_DATA *ad);

BIO *BIO_new(const BIO_METHOD *method);
int BIO_free(BIO *bio);
int BIO_read(BIO *bio, void *data, int len);
int BIO_write(BIO *bio, const void *data, int len);
int BIO_flush(BIO *bio);
