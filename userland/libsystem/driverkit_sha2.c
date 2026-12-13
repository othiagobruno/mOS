/*
 * mOS libSystem — SHA-2 do DriverKit (SHA256_*, SHA384_*, SHA512_*), a API do libkern/crypto/sha2.h que o
 * DriverKit.framework exporta para os drivers em espaço de usuário.
 *
 * Assinaturas do libkern: Init(ctx), Update(ctx, dados, tamanho em size_t) e Final(digest, ctx), todas void.
 * O cálculo é o do CommonCrypto do libSystem (CC_SHA256_* em commoncrypto.c, CC_SHA384_* e CC_SHA512_* em
 * commoncrypto2.c). O contexto do app (SHA256_CTX/SHA512_CTX, um ccdigest_ctx do corecrypto) tem 112 e 208 bytes;
 * o CC_SHA256_CTX (104) e o CC_SHA512_CTX (208) cabem nele, então o estado mora direto na memória do chamador.
 * O Update do CC recebe CC_LONG (32 bits): blocos maiores entram em pedaços.
 */
#include "sys.h"

typedef unsigned char u8_;
typedef unsigned int u32_;
typedef unsigned long long u64_;
typedef struct { u32_ count[2]; u32_ hash[8]; u32_ wbuf[16]; } CC_SHA256_CTX;
typedef struct { u64_ count[2]; u64_ hash[8]; u64_ wbuf[16]; } CC_SHA512_CTX;

int CC_SHA256_Init(CC_SHA256_CTX *c);
int CC_SHA256_Update(CC_SHA256_CTX *c, const void *data, u32_ len);
int CC_SHA256_Final(u8_ *md, CC_SHA256_CTX *c);
int CC_SHA384_Init(CC_SHA512_CTX *c);
int CC_SHA384_Update(CC_SHA512_CTX *c, const void *data, u32_ len);
int CC_SHA384_Final(u8_ *md, CC_SHA512_CTX *c);
int CC_SHA512_Init(CC_SHA512_CTX *c);
int CC_SHA512_Update(CC_SHA512_CTX *c, const void *data, u32_ len);
int CC_SHA512_Final(u8_ *md, CC_SHA512_CTX *c);

_Static_assert(sizeof(CC_SHA256_CTX) <= 112, "CC_SHA256_CTX maior que o SHA256_CTX do libkern");
_Static_assert(sizeof(CC_SHA512_CTX) <= 208, "CC_SHA512_CTX maior que o SHA512_CTX do libkern");

#define SHA2_CHUNK 0x40000000ul   /* 1 GiB por chamada ao CC_*_Update */

void SHA256_Init(void *ctx) { if (ctx) CC_SHA256_Init((CC_SHA256_CTX *)ctx); }
void SHA256_Update(void *ctx, const void *data, size_t len) {
    const u8_ *p = data;
    if (!ctx || (!p && len)) return;
    while (len) {
        size_t n = len > SHA2_CHUNK ? SHA2_CHUNK : len;
        CC_SHA256_Update((CC_SHA256_CTX *)ctx, p, (u32_)n);
        p += n;
        len -= n;
    }
}
void SHA256_Final(void *digest, void *ctx) { if (digest && ctx) CC_SHA256_Final((u8_ *)digest, (CC_SHA256_CTX *)ctx); }

void SHA384_Init(void *ctx) { if (ctx) CC_SHA384_Init((CC_SHA512_CTX *)ctx); }
void SHA384_Update(void *ctx, const void *data, size_t len) {
    const u8_ *p = data;
    if (!ctx || (!p && len)) return;
    while (len) {
        size_t n = len > SHA2_CHUNK ? SHA2_CHUNK : len;
        CC_SHA384_Update((CC_SHA512_CTX *)ctx, p, (u32_)n);
        p += n;
        len -= n;
    }
}
void SHA384_Final(void *digest, void *ctx) { if (digest && ctx) CC_SHA384_Final((u8_ *)digest, (CC_SHA512_CTX *)ctx); }

void SHA512_Init(void *ctx) { if (ctx) CC_SHA512_Init((CC_SHA512_CTX *)ctx); }
void SHA512_Update(void *ctx, const void *data, size_t len) {
    const u8_ *p = data;
    if (!ctx || (!p && len)) return;
    while (len) {
        size_t n = len > SHA2_CHUNK ? SHA2_CHUNK : len;
        CC_SHA512_Update((CC_SHA512_CTX *)ctx, p, (u32_)n);
        p += n;
        len -= n;
    }
}
void SHA512_Final(void *digest, void *ctx) { if (digest && ctx) CC_SHA512_Final((u8_ *)digest, (CC_SHA512_CTX *)ctx); }
