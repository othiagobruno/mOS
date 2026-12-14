/* mOS — módulo clang subjacente do ManagedApp. O framework da Apple é só Swift; a ABI dele cita os tipos CF do
 * Security SecCertificateRef e SecIdentityRef (os nomes mangled são __C.SecCertificateRef e __C.SecIdentityRef, sem
 * módulo), que no Swift se chamam SecCertificate e SecIdentity. O módulo Security do mOS não existe no Swift: os tipos
 * são declarados aqui como no Security/SecBase.h do SDK (o mesmo typedef que outro módulo declare é compatível). */
#pragma once
typedef struct __attribute__((objc_bridge(id))) __SecCertificate *SecCertificateRef;
typedef struct __attribute__((objc_bridge(id))) __SecIdentity *SecIdentityRef;
