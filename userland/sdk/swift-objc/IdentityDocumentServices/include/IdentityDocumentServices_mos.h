/*
 * mOS — a parte C que o overlay Swift do IdentityDocumentServices (../*.swift) usa. A API Swift do SDK cita o
 * SecCertificate do Security (RequestAuthentication.authenticationCertificateChain), que o mOS ainda não tem como
 * módulo Swift: o tipo CF fica aqui com o nome C do MacOSX.sdk (SecCertificateRef, objc_bridge), para o nome mangled
 * sair igual (So17SecCertificateRefa). Se um módulo Security passar a declará-lo, sai daqui.
 *
 * As funções são as do libSystem do mOS (security.c, seckey.c, commoncrypto.c). No mOS o CFData é o NSData e o
 * SecCertificate é o próprio DER num CFData, por isso os parâmetros de dados vão como NSData. Só o overlay lê este
 * cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef struct __attribute__((objc_bridge(id))) __SecCertificate *SecCertificateRef;

/* Security/SecCertificate.h, SecKey.h */
SecCertificateRef _Nullable SecCertificateCreateWithData(void *_Nullable allocator, NSData *data)
    __attribute__((cf_returns_retained));
NSData *_Nullable SecCertificateCopyData(SecCertificateRef certificate) __attribute__((ns_returns_retained));
id _Nullable SecCertificateCopyKey(SecCertificateRef certificate) __attribute__((ns_returns_retained));
unsigned char SecKeyVerifySignature(id key, NSString *algorithm, NSData *signedData, NSData *signature,
                                    void *_Nullable error);
extern NSString *const kSecKeyAlgorithmECDSASignatureMessageRFC4754SHA256;

/* CommonCrypto/CommonDigest.h */
unsigned char *CC_SHA256(const void *data, unsigned int len, unsigned char *md);

NS_ASSUME_NONNULL_END
