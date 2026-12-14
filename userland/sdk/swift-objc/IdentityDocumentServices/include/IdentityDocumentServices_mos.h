/*
 * mOS — a parte C que o overlay Swift do IdentityDocumentServices (../*.swift) usa. A API Swift do SDK cita o
 * SecCertificate do Security (RequestAuthentication.authenticationCertificateChain), que o mOS ainda não tem como
 * módulo Swift: o tipo CF fica aqui com o nome C do MacOSX.sdk (SecCertificateRef, objc_bridge), para o nome mangled
 * sair igual (So17SecCertificateRefa). Se um módulo Security passar a declará-lo, sai daqui.
 *
 * As funções são as do libSystem do mOS (security.c, seckey.c, commoncrypto.c), com as assinaturas do SDK (CFDataRef,
 * CFStringRef). A chave (SecKeyRef) vai como CFTypeRef: o overlay só a passa adiante. Só o overlay lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef struct __attribute__((objc_bridge(id))) __SecCertificate *SecCertificateRef;

/* Security/SecCertificate.h, SecKey.h */
SecCertificateRef _Nullable SecCertificateCreateWithData(CFAllocatorRef _Nullable allocator, CFDataRef data)
    CF_RETURNS_RETAINED;
CFDataRef SecCertificateCopyData(SecCertificateRef certificate) CF_RETURNS_RETAINED;
CFTypeRef _Nullable SecCertificateCopyKey(SecCertificateRef certificate) CF_RETURNS_RETAINED;
Boolean SecKeyVerifySignature(CFTypeRef key, CFStringRef algorithm, CFDataRef signedData, CFDataRef signature,
                              void *_Nullable error);
extern const CFStringRef kSecKeyAlgorithmECDSASignatureMessageRFC4754SHA256;

/* CommonCrypto/CommonDigest.h */
unsigned char *CC_SHA256(const void *data, unsigned int len, unsigned char *md);

NS_ASSUME_NONNULL_END
