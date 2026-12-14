/*
 * mOS libSystem — SecPolicy: os construtores de política privados (SecPolicyPriv.h) e os acessores que faltavam.
 *
 * A SecPolicyRef do mOS é o CFString "mOS-policy:<tipo>:<nome>" de security.c. As políticas aqui são de dois grupos:
 *  - as que o avaliador do mOS sabe conferir viram os tipos que security.c já avalia: SSL (servidor/cliente, com o
 *    nome do host) para IPSec, EAP do lado servidor e SSL com uso de chave; X.509 básica para EAP do lado cliente;
 *  - as demais (kSecPolicyApple*: serviços da Apple, assinatura de software, perfis, S/MIME, carimbo de tempo...)
 *    viram o tipo "oid" com o OID da política (security_kconsts.inc) e o nome do serviço. No macOS elas exigem uma
 *    cadeia até as raízes da Apple e os marcadores de folha dela, ou regras de uso que o avaliador do mOS não
 *    implementa. O mOS não embute as raízes da Apple, então SecTrustEvaluate* com uma dessas políticas devolve
 *    kSecTrustResultRecoverableTrustFailure (errSecNotTrusted): recusar é o lado seguro. A política em si funciona
 *    (SecPolicyCopyProperties dá o OID e o nome, SecPolicyGetOidString, SecPolicyUsesAppleAnchors...).
 * Os argumentos que só ajustam as regras da Apple (contexto, hash da raiz de teste, conferência de validade) não
 * mudam o resultado no mOS e são ignorados; o nome do host fica guardado na política.
 */
#include "foundation.h"

typedef int OSStatus;
id CFRetain(id o);
void CFRelease(id o);
u64 CFGetTypeID(id o);
u64 CFStringGetTypeID(void);
u64 CFArrayGetTypeID(void);
u8 CFEqual(id a, id b);
u8 CFBooleanGetValue(id b);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
id CFDictionaryGetValue(id d, id key);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id d, id key, id val);
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
id CFErrorCreate(void *alloc, id domain, long code, id info);
extern const void *kCFErrorDomainOSStatus;
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
int cx_snprintf(char *buf, size_t n, const char *fmt, ...);

/* security.c */
id cx_secpolicy_new_oid(id oid, id name);
int cx_secpolicy_kind(id p, char *host, size_t hn);
id cx_secpolicy_copy_oid(id p);
id SecPolicyCreateSSL(u8 server, id host);
id SecPolicyCreateBasicX509(void);
id SecPolicyCreateRevocation(u64 flags);
id SecPolicyCreateWithProperties(id type, id props);
OSStatus SecPolicySetProperties(id policy, id props);
extern const void *kSecPolicyAppleSSL, *kSecPolicyAppleX509Basic, *kSecPolicyAppleRevocation, *kSecPolicyName,
    *kSecPolicyAppleGenericApplePinned, *kSecPolicyAppleGenericAppleSSLPinned;
#define K_(v) ((id)(v))
#define errSecPolicyNotFound (-25241)

static id oid_policy(const void *oid, id hostname) {
    if (hostname && CFGetTypeID(hostname) != CFStringGetTypeID()) hostname = 0;
    return cx_secpolicy_new_oid(K_(oid), hostname);
}
static id cfstr(const char *s) { return MSG(id, (id)cx_class_named("NSString"), "stringWithUTF8String:", s); }
/* "Get" sem +1: o valor fica associado ao objeto da política e é solto junto com ela */
static id keep(id p, const void *k, id v) {
    if (!v) return 0;
    objc_setAssociatedObject(p, k, v, 1 /* RETAIN_NONATOMIC */);
    CFRelease(v);
    return v;
}

/* ================================================================ construtores com OID Apple */
extern const void *kSecPolicyApple3PMobileAsset, *kSecPolicyAppleAST2DiagnosticsServerAuth,
    *kSecPolicyAppleATVVPNProfileSigning, *kSecPolicyAppleAccessoryUpdateSigning,
    *kSecPolicyAppleAggregateMetricEncryption, *kSecPolicyAppleAggregateMetricTransparency, *kSecPolicyAppleAlisha,
    *kSecPolicyAppleAppTransportSecurity, *kSecPolicyAppleAssetReceipt, *kSecPolicyAppleBasicAttestationSystem,
    *kSecPolicyAppleBasicAttestationUser, *kSecPolicyAppleCHIPUpdateSigning, *kSecPolicyAppleCodeSigning,
    *kSecPolicyAppleComponentCertificate, *kSecPolicyAppleDCAttestation, *kSecPolicyAppleDemoDigitalCatalog,
    *kSecPolicyAppleDeveloperIDInstaller, *kSecPolicyAppleDeveloperIDPlusTicket, *kSecPolicyAppleEDPSigning,
    *kSecPolicyAppleEscrowProxyCompatibilityServerAuth, *kSecPolicyAppleEscrowProxyServerAuth,
    *kSecPolicyAppleEscrowService, *kSecPolicyAppleEscrowServiceIdKeySigning, *kSecPolicyAppleExternalDeveloper,
    *kSecPolicyAppleFDRProvisioning, *kSecPolicyAppleFMiPServerAuth, *kSecPolicyAppleFactoryDeviceCertificate,
    *kSecPolicyAppleGSService, *kSecPolicyAppleHomeKitServerAuth, *kSecPolicyAppleIDAuthority,
    *kSecPolicyAppleIDSService, *kSecPolicyAppleIDSServiceContext, *kSecPolicyAppleIDValidationRecordSigning,
    *kSecPolicyAppleIDValidationShortcutSigning, *kSecPolicyAppleIdentityWebPresentment, *kSecPolicyAppleJibeTLS,
    *kSecPolicyAppleKeyTransparency, *kSecPolicyAppleLegacyPushService, *kSecPolicyAppleLockdownPairing,
    *kSecPolicyAppleMDLTerminalAuth, *kSecPolicyAppleMMCSCompatibilityServerAuth, *kSecPolicyAppleMMCService,
    *kSecPolicyAppleMacAppStoreInstaller, *kSecPolicyAppleMacAppStoreReceipt,
    *kSecPolicyAppleMacDistributionInstaller, *kSecPolicyAppleMacOSProfileApplicationSigning,
    *kSecPolicyAppleMeasuredBootPolicySigning, *kSecPolicyAppleMobileAsset, *kSecPolicyAppleMobileAssetDevelopment,
    *kSecPolicyAppleMobileSoftwareUpdate, *kSecPolicyAppleMobileStore, *kSecPolicyAppleOCSPSigner,
    *kSecPolicyAppleOSXProvisioningProfileSigning, *kSecPolicyAppleOTATasking, *kSecPolicyAppleOrderBundleSigner,
    *kSecPolicyApplePCSEscrowService, *kSecPolicyApplePCSEscrowServiceIdKeySigning,
    *kSecPolicyApplePPMAggregatorConfigSigning, *kSecPolicyApplePPQService, *kSecPolicyApplePPQSigning,
    *kSecPolicyApplePackageSigning, *kSecPolicyAppleParakeetService, *kSecPolicyAppleParakeetSigning,
    *kSecPolicyApplePassbookSigning, *kSecPolicyApplePayIssuerEncryption, *kSecPolicyApplePayModelSigning,
    *kSecPolicyApplePayQRCodeEncryption, *kSecPolicyApplePayQRCodeSigning, *kSecPolicyAppleProfileSigner,
    *kSecPolicyAppleProvoloneFDRSigning, *kSecPolicyAppleProvoloneProcessedSigning,
    *kSecPolicyAppleProvoloneProcessedSigningQA, *kSecPolicyApplePushService, *kSecPolicyAppleQAProfileSigner,
    *kSecPolicyAppleQWAC, *kSecPolicyAppleQiSigning, *kSecPolicyAppleQuartzTimeStamping,
    *kSecPolicyAppleRCSEncryption, *kSecPolicyAppleSMIME, *kSecPolicyAppleSMPEncryption,
    *kSecPolicyAppleSWUpdateSigning, *kSecPolicyAppleSecureIOStaticAsset, *kSecPolicyAppleServerAuthentication,
    *kSecPolicyAppleSoftwareSigning, *kSecPolicyAppleSoftwareSigningHybridCompositePQC,
    *kSecPolicyAppleTVOSApplicationSigning, *kSecPolicyAppleTestMobileStore, *kSecPolicyAppleTestPPQSigning,
    *kSecPolicyAppleTestSMPEncryption, *kSecPolicyAppleTimeStamping, *kSecPolicyAppleURLBag,
    *kSecPolicyAppleUniqueDeviceIdentifierCertificate, *kSecPolicyAppleValidCMS, *kSecPolicyAppleValidHTTPS,
    *kSecPolicyAppleVerifiedMark, *kSecPolicyAppleWarsaw, *kSecPolicyAppleXROSApplicationSigning,
    *kSecPolicyAppleXcodeAEASigning, *kSecPolicyAppleiAP, *kSecPolicyAppleiAPAuthV4, *kSecPolicyAppleiAPSWAuth,
    *kSecPolicyAppleiCloudSetupCompatibilityServerAuth, *kSecPolicyAppleiCloudSetupServerAuth,
    *kSecPolicyAppleiPhoneActivation, *kSecPolicyAppleiPhoneApplicationSigning,
    *kSecPolicyAppleiPhoneDeviceCertificate, *kSecPolicyAppleiPhoneProfileApplicationSigning,
    *kSecPolicyAppleiPhoneProvisioningProfileSigning, *kSecPolicyAppleiPhoneVPNApplicationSigning,
    *kSecPolicyAppleiTunesStoreURLBag;
id SecPolicyCreate3PMobileAsset(void) { return oid_policy(kSecPolicyApple3PMobileAsset, 0); }
id SecPolicyCreateAggregateMetricEncryption(void) { return oid_policy(kSecPolicyAppleAggregateMetricEncryption, 0); }
id SecPolicyCreateAggregateMetricTransparency(void) { return oid_policy(kSecPolicyAppleAggregateMetricTransparency, 0); }
id SecPolicyCreateAlisha(void) { return oid_policy(kSecPolicyAppleAlisha, 0); }
id SecPolicyCreateAppleAST2Service(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleAST2DiagnosticsServerAuth, hostname); }
id SecPolicyCreateAppleATVVPNProfileSigning(void) { return oid_policy(kSecPolicyAppleATVVPNProfileSigning, 0); }
id SecPolicyCreateAppleAccessoryUpdateSigning(void) { return oid_policy(kSecPolicyAppleAccessoryUpdateSigning, 0); }
id SecPolicyCreateAppleAppTransportSecurity(void) { return oid_policy(kSecPolicyAppleAppTransportSecurity, 0); }
id SecPolicyCreateAppleAssetReceipt(void) { return oid_policy(kSecPolicyAppleAssetReceipt, 0); }
id SecPolicyCreateAppleBasicAttestationSystem(void) { return oid_policy(kSecPolicyAppleBasicAttestationSystem, 0); }
id SecPolicyCreateAppleBasicAttestationUser(void) { return oid_policy(kSecPolicyAppleBasicAttestationUser, 0); }
id SecPolicyCreateAppleBasicAttestationUserNoExpiration(void) { return oid_policy(kSecPolicyAppleBasicAttestationUser, 0); }
id SecPolicyCreateAppleCHIPUpdateSigning(void) { return oid_policy(kSecPolicyAppleCHIPUpdateSigning, 0); }
id SecPolicyCreateAppleCompatibilityEscrowProxyService(id hostname) { return oid_policy(kSecPolicyAppleEscrowProxyCompatibilityServerAuth, hostname); }
id SecPolicyCreateAppleCompatibilityMMCSService(id hostname) { return oid_policy(kSecPolicyAppleMMCSCompatibilityServerAuth, hostname); }
id SecPolicyCreateAppleCompatibilityiCloudSetupService(id hostname) { return oid_policy(kSecPolicyAppleiCloudSetupCompatibilityServerAuth, hostname); }
id SecPolicyCreateAppleComponentCertificate(void) { return oid_policy(kSecPolicyAppleComponentCertificate, 0); }
id SecPolicyCreateAppleDeveloperIDPlusTicket(void) { return oid_policy(kSecPolicyAppleDeveloperIDPlusTicket, 0); }
id SecPolicyCreateAppleEscrowProxyService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleEscrowProxyServerAuth, hostname); }
id SecPolicyCreateAppleExternalDeveloper(void) { return oid_policy(kSecPolicyAppleExternalDeveloper, 0); }
id SecPolicyCreateAppleExternalDeveloperOptionalExpiry(void) { return oid_policy(kSecPolicyAppleExternalDeveloper, 0); }
id SecPolicyCreateAppleFDRProvisioning(void) { return oid_policy(kSecPolicyAppleFDRProvisioning, 0); }
id SecPolicyCreateAppleFMiPService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleFMiPServerAuth, hostname); }
id SecPolicyCreateAppleGSService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleGSService, hostname); }
id SecPolicyCreateAppleHomeKitServerAuth(id hostname) { return oid_policy(kSecPolicyAppleHomeKitServerAuth, hostname); }
id SecPolicyCreateAppleIDAuthorityPolicy(void) { return oid_policy(kSecPolicyAppleIDAuthority, 0); }
id SecPolicyCreateAppleIDSService(id hostname) { return oid_policy(kSecPolicyAppleIDSService, hostname); }
id SecPolicyCreateAppleIDSServiceContext(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleIDSServiceContext, hostname); }
id SecPolicyCreateAppleIDValidationRecordSigningPolicy(void) { return oid_policy(kSecPolicyAppleIDValidationRecordSigning, 0); }
id SecPolicyCreateAppleIDValidationShortcutSigningPolicy(void) { return oid_policy(kSecPolicyAppleIDValidationShortcutSigning, 0); }
id SecPolicyCreateAppleKeyTransparency(void) { return oid_policy(kSecPolicyAppleKeyTransparency, 0); }
id SecPolicyCreateAppleMMCSService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleMMCService, hostname); }
id SecPolicyCreateApplePPQService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyApplePPQService, hostname); }
id SecPolicyCreateApplePPQSigning(void) { return oid_policy(kSecPolicyApplePPQSigning, 0); }
id SecPolicyCreateApplePackageSigning(void) { return oid_policy(kSecPolicyApplePackageSigning, 0); }
id SecPolicyCreateApplePayIssuerEncryption(void) { return oid_policy(kSecPolicyApplePayIssuerEncryption, 0); }
id SecPolicyCreateApplePayModelSigning(void) { return oid_policy(kSecPolicyApplePayModelSigning, 0); }
id SecPolicyCreateApplePayQRCodeEncryption(void) { return oid_policy(kSecPolicyApplePayQRCodeEncryption, 0); }
id SecPolicyCreateApplePayQRCodeSigning(void) { return oid_policy(kSecPolicyApplePayQRCodeSigning, 0); }
id SecPolicyCreateApplePushService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyApplePushService, hostname); }
id SecPolicyCreateApplePushServiceLegacy(id hostname) { return oid_policy(kSecPolicyAppleLegacyPushService, hostname); }
id SecPolicyCreateAppleQuartzTimeStamping(void) { return oid_policy(kSecPolicyAppleQuartzTimeStamping, 0); }
id SecPolicyCreateAppleSMPEncryption(void) { return oid_policy(kSecPolicyAppleSMPEncryption, 0); }
id SecPolicyCreateAppleSSLService(id hostname) { return oid_policy(kSecPolicyAppleServerAuthentication, hostname); }
id SecPolicyCreateAppleSWUpdateSigning(void) { return oid_policy(kSecPolicyAppleSWUpdateSigning, 0); }
id SecPolicyCreateAppleSecureIOStaticAsset(void) { return oid_policy(kSecPolicyAppleSecureIOStaticAsset, 0); }
id SecPolicyCreateAppleSoftwareSigning(void) { return oid_policy(kSecPolicyAppleSoftwareSigning, 0); }
id SecPolicyCreateAppleSoftwareSigningHybridCompositePQC(void) { return oid_policy(kSecPolicyAppleSoftwareSigningHybridCompositePQC, 0); }
id SecPolicyCreateAppleTVOSApplicationSigning(void) { return oid_policy(kSecPolicyAppleTVOSApplicationSigning, 0); }
id SecPolicyCreateAppleTimeStamping(void) { return oid_policy(kSecPolicyAppleTimeStamping, 0); }
id SecPolicyCreateAppleUniqueDeviceCertificate(void) { return oid_policy(kSecPolicyAppleUniqueDeviceIdentifierCertificate, 0); }
id SecPolicyCreateAppleValidCMS(void) { return oid_policy(kSecPolicyAppleValidCMS, 0); }
id SecPolicyCreateAppleValidHTTPS(void) { return oid_policy(kSecPolicyAppleValidHTTPS, 0); }
id SecPolicyCreateAppleWarsaw(void) { return oid_policy(kSecPolicyAppleWarsaw, 0); }
id SecPolicyCreateAppleXROSApplicationSigning(void) { return oid_policy(kSecPolicyAppleXROSApplicationSigning, 0); }
id SecPolicyCreateAppleiCloudSetupService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleiCloudSetupServerAuth, hostname); }
id SecPolicyCreateCodeSigning(void) { return oid_policy(kSecPolicyAppleCodeSigning, 0); }
id SecPolicyCreateConfigurationProfileSigner(void) { return oid_policy(kSecPolicyAppleProfileSigner, 0); }
id SecPolicyCreateDCAttestation(void) { return oid_policy(kSecPolicyAppleDCAttestation, 0); }
id SecPolicyCreateDemoDigitalCatalogSigning(void) { return oid_policy(kSecPolicyAppleDemoDigitalCatalog, 0); }
id SecPolicyCreateDeveloperIDInstaller(void) { return oid_policy(kSecPolicyAppleDeveloperIDInstaller, 0); }
id SecPolicyCreateEDPSigning(void) { return oid_policy(kSecPolicyAppleEDPSigning, 0); }
id SecPolicyCreateEscrowServiceIdKeySigning(void) { return oid_policy(kSecPolicyAppleEscrowServiceIdKeySigning, 0); }
id SecPolicyCreateEscrowServiceSigner(void) { return oid_policy(kSecPolicyAppleEscrowService, 0); }
id SecPolicyCreateFactoryDeviceCertificate(void) { return oid_policy(kSecPolicyAppleFactoryDeviceCertificate, 0); }
id SecPolicyCreateIdentityWebPresentment(void) { return oid_policy(kSecPolicyAppleIdentityWebPresentment, 0); }
id SecPolicyCreateJibeTLS(void) { return oid_policy(kSecPolicyAppleJibeTLS, 0); }
id SecPolicyCreateLockdownPairing(void) { return oid_policy(kSecPolicyAppleLockdownPairing, 0); }
id SecPolicyCreateMDLTerminalAuth(void) { return oid_policy(kSecPolicyAppleMDLTerminalAuth, 0); }
id SecPolicyCreateMacAppStoreInstaller(void) { return oid_policy(kSecPolicyAppleMacAppStoreInstaller, 0); }
id SecPolicyCreateMacAppStoreReceipt(void) { return oid_policy(kSecPolicyAppleMacAppStoreReceipt, 0); }
id SecPolicyCreateMacDistributionInstaller(void) { return oid_policy(kSecPolicyAppleMacDistributionInstaller, 0); }
id SecPolicyCreateMacOSProfileApplicationSigning(void) { return oid_policy(kSecPolicyAppleMacOSProfileApplicationSigning, 0); }
id SecPolicyCreateMeasuredBootPolicySigning(void) { return oid_policy(kSecPolicyAppleMeasuredBootPolicySigning, 0); }
id SecPolicyCreateMobileAsset(void) { return oid_policy(kSecPolicyAppleMobileAsset, 0); }
id SecPolicyCreateMobileAssetDevelopment(void) { return oid_policy(kSecPolicyAppleMobileAssetDevelopment, 0); }
id SecPolicyCreateMobileSoftwareUpdate(void) { return oid_policy(kSecPolicyAppleMobileSoftwareUpdate, 0); }
id SecPolicyCreateMobileStoreSigner(void) { return oid_policy(kSecPolicyAppleMobileStore, 0); }
id SecPolicyCreateOCSPSigner(void) { return oid_policy(kSecPolicyAppleOCSPSigner, 0); }
id SecPolicyCreateOSXProvisioningProfileSigning(void) { return oid_policy(kSecPolicyAppleOSXProvisioningProfileSigning, 0); }
id SecPolicyCreateOTATasking(void) { return oid_policy(kSecPolicyAppleOTATasking, 0); }
id SecPolicyCreateOrderBundleSigner(void) { return oid_policy(kSecPolicyAppleOrderBundleSigner, 0); }
id SecPolicyCreatePCSEscrowServiceIdKeySigning(void) { return oid_policy(kSecPolicyApplePCSEscrowServiceIdKeySigning, 0); }
id SecPolicyCreatePCSEscrowServiceSigner(void) { return oid_policy(kSecPolicyApplePCSEscrowService, 0); }
id SecPolicyCreatePPMAggregatorConfigSigning(void) { return oid_policy(kSecPolicyApplePPMAggregatorConfigSigning, 0); }
id SecPolicyCreateParakeetService(id hostname, id context) { (void)context; return oid_policy(kSecPolicyAppleParakeetService, hostname); }
id SecPolicyCreateParakeetSigning(void) { return oid_policy(kSecPolicyAppleParakeetSigning, 0); }
id SecPolicyCreatePassbookCardSigner(void) { return oid_policy(kSecPolicyApplePassbookSigning, 0); }
id SecPolicyCreateProvoloneFDRSigning(void) { return oid_policy(kSecPolicyAppleProvoloneFDRSigning, 0); }
id SecPolicyCreateProvoloneProcessedSigning(void) { return oid_policy(kSecPolicyAppleProvoloneProcessedSigning, 0); }
id SecPolicyCreateProvoloneProcessedSigningQA(void) { return oid_policy(kSecPolicyAppleProvoloneProcessedSigningQA, 0); }
id SecPolicyCreateQAConfigurationProfileSigner(void) { return oid_policy(kSecPolicyAppleQAProfileSigner, 0); }
id SecPolicyCreateQWAC(void) { return oid_policy(kSecPolicyAppleQWAC, 0); }
id SecPolicyCreateQiSigning(void) { return oid_policy(kSecPolicyAppleQiSigning, 0); }
id SecPolicyCreateRCSEncryption(void) { return oid_policy(kSecPolicyAppleRCSEncryption, 0); }
id SecPolicyCreateSMIME(void) { return oid_policy(kSecPolicyAppleSMIME, 0); }
id SecPolicyCreateTestApplePPQSigning(void) { return oid_policy(kSecPolicyAppleTestPPQSigning, 0); }
id SecPolicyCreateTestAppleSMPEncryption(void) { return oid_policy(kSecPolicyAppleTestSMPEncryption, 0); }
id SecPolicyCreateTestMobileStoreSigner(void) { return oid_policy(kSecPolicyAppleTestMobileStore, 0); }
id SecPolicyCreateURLBag(void) { return oid_policy(kSecPolicyAppleURLBag, 0); }
id SecPolicyCreateVerifiedMark(void) { return oid_policy(kSecPolicyAppleVerifiedMark, 0); }
id SecPolicyCreateXcodeAEASigning(void) { return oid_policy(kSecPolicyAppleXcodeAEASigning, 0); }
id SecPolicyCreateiAP(void) { return oid_policy(kSecPolicyAppleiAP, 0); }
id SecPolicyCreateiAPAuthV4(void) { return oid_policy(kSecPolicyAppleiAPAuthV4, 0); }
id SecPolicyCreateiAPSWAuth(void) { return oid_policy(kSecPolicyAppleiAPSWAuth, 0); }
id SecPolicyCreateiAPSWAuthWithExpiration(void) { return oid_policy(kSecPolicyAppleiAPSWAuth, 0); }
id SecPolicyCreateiPhoneActivation(void) { return oid_policy(kSecPolicyAppleiPhoneActivation, 0); }
id SecPolicyCreateiPhoneApplicationSigning(void) { return oid_policy(kSecPolicyAppleiPhoneApplicationSigning, 0); }
id SecPolicyCreateiPhoneDeviceCertificate(void) { return oid_policy(kSecPolicyAppleiPhoneDeviceCertificate, 0); }
id SecPolicyCreateiPhoneProfileApplicationSigning(void) { return oid_policy(kSecPolicyAppleiPhoneProfileApplicationSigning, 0); }
id SecPolicyCreateiPhoneProvisioningProfileSigning(void) { return oid_policy(kSecPolicyAppleiPhoneProvisioningProfileSigning, 0); }
id SecPolicyCreateiPhoneVPNApplicationSigning(void) { return oid_policy(kSecPolicyAppleiPhoneVPNApplicationSigning, 0); }
id SecPolicyCreateiTunesStoreURLBag(void) { return oid_policy(kSecPolicyAppleiTunesStoreURLBag, 0); }

/* políticas presas às raízes da Apple com nome e marcadores próprios: o nome da política fica como nome do serviço */
static const char k_name, k_oidstr, k_opts;
static id named(id p, id policy_name) {
    if (p && policy_name && CFGetTypeID(policy_name) == CFStringGetTypeID())
        objc_setAssociatedObject(p, &k_name, policy_name, 1);
    return p;
}
id SecPolicyCreateApplePinned(id policy_name, id intermediate_marker, id leaf_marker) {
    (void)intermediate_marker; (void)leaf_marker;
    return named(oid_policy(kSecPolicyAppleGenericApplePinned, 0), policy_name);
}
id SecPolicyCreateAppleSSLPinned(id policy_name, id hostname, id leaf_marker, id client_marker) {
    (void)leaf_marker; (void)client_marker;
    return named(oid_policy(kSecPolicyAppleGenericAppleSSLPinned, hostname), policy_name);
}

/* ================================================================ construtores avaliados pelo mOS */
/* IPSec (IKE): o certificado do par com o nome do host, conferido como no SSL */
id SecPolicyCreateIPSec(u8 server, id hostname) { return SecPolicyCreateSSL(server, hostname); }
/* EAP: o servidor de autenticação apresenta um certificado TLS de servidor; os nomes confiáveis, se houver, são
 * conferidos à parte por SecPolicyCheckCertEAPTrustedServerNames (seccert_spi.c) */
id SecPolicyCreateEAP(u8 server, id trusted_server_names) {
    (void)trusted_server_names;
    return server ? SecPolicyCreateSSL(1, 0) : SecPolicyCreateBasicX509();
}
id SecPolicyCreateEAPWithCompliancePolicy(u8 server, id trusted_server_names, u32 compliance) {
    (void)compliance;
    return SecPolicyCreateEAP(server, trusted_server_names);
}
/* SSL com uso de chave extra: o avaliador do mOS já exige digitalSignature e serverAuth do servidor */
id SecPolicyCreateSSLWithKeyUsage(u8 server, id hostname, u32 key_usage) {
    (void)key_usage;
    return SecPolicyCreateSSL(server, hostname);
}
/* genérico pelo OID: SSL, X.509 básica e revogação são as do mOS; outro OID vira política presa às raízes Apple */
id SecPolicyCreate(id oid, id name, id options) {
    (void)options;
    if (!oid || CFGetTypeID(oid) != CFStringGetTypeID()) return 0;
    if (CFEqual(oid, K_(kSecPolicyAppleSSL))) {
        id host = options ? CFDictionaryGetValue(options, K_(kSecPolicyName)) : 0;
        return named(SecPolicyCreateSSL(1, host), name);
    }
    if (CFEqual(oid, K_(kSecPolicyAppleX509Basic))) return named(SecPolicyCreateBasicX509(), name);
    if (CFEqual(oid, K_(kSecPolicyAppleRevocation))) return named(SecPolicyCreateRevocation(0), name);
    return named(cx_secpolicy_new_oid(oid, 0), name);
}
id SecPolicyCreateWithPropertiesWithError(id type, id props, id *err) {
    if (err) *err = 0;
    id p = type ? SecPolicyCreateWithProperties(type, props) : 0;
    if (!p && err) *err = CFErrorCreate(0, K_(kCFErrorDomainOSStatus), errSecPolicyNotFound, 0);
    return p;
}

/* ================================================================ acessores */
id SecPolicyGetOidString(id policy) {
    id o = cx_secpolicy_copy_oid(policy);
    return o ? keep(policy, &k_oidstr, o) : 0;
}
/* nome da política: o dado na criação (SecPolicyCreate, *Pinned) ou por SecPolicySetName; SSL sem nome dado =
 * "sslServer"/"sslClient", como kSecPolicyNameSSLServer/Client */
id SecPolicyGetName(id policy) {
    int k = cx_secpolicy_kind(policy, 0, 0);
    if (k < 0) return 0;
    id n = objc_getAssociatedObject(policy, &k_name);
    if (n) return n;
    if (k == 1 || k == 2) return keep(policy, &k_name, CFRetain(cfstr(k == 1 ? "sslServer" : "sslClient")));
    return 0;
}
void SecPolicySetName(id policy, id name) {
    if (cx_secpolicy_kind(policy, 0, 0) < 0) return;
    objc_setAssociatedObject(policy, &k_name, name && CFGetTypeID(name) == CFStringGetTypeID() ? name : 0, 1);
}
/* o nome do servidor de uma política SSL (o mesmo caminho de SecPolicySetProperties com kSecPolicyName) */
void SecPolicySetSSLHostname(id policy, id hostname) {
    if (!hostname || CFGetTypeID(hostname) != CFStringGetTypeID()) return;
    id d = CFDictionaryCreateMutable(0, 1, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return;
    CFDictionarySetValue(d, K_(kSecPolicyName), hostname);
    SecPolicySetProperties(policy, d);
    CFRelease(d);
}
u8 SecPolicyUsesAppleAnchors(id policy) { return cx_secpolicy_kind(policy, 0, 0) == 4; }
/* as opções da política (dicionário mutável que pertence a ela); SecPolicySetOptionsValue grava uma chave */
id SecPolicyGetOptions(id policy) {
    if (cx_secpolicy_kind(policy, 0, 0) < 0) return 0;
    id d = objc_getAssociatedObject(policy, &k_opts);
    if (d) return d;
    return keep(policy, &k_opts, CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks));
}
void SecPolicySetOptionsValue(id policy, id key, id value) {
    id d = key ? SecPolicyGetOptions(policy) : 0;
    if (!d) return;
    if (value) CFDictionarySetValue(d, key, value);
    else MSG(void, d, "removeObjectForKey:", key);
}
