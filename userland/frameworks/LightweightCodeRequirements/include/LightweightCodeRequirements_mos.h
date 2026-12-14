/* mOS — módulo clang subjacente do LightweightCodeRequirements. O framework da Apple é só Swift; a ABI dele cita os
 * tipos C do Security (os nomes mangled são __C.SecCodeRef, __C.SecStaticCodeRef, __C.SecTaskRef e __C.SecCSFlags,
 * sem módulo) e a classe Objective-C NSTask, que o Swift chama de Process. Os valores de SecCSFlags são os de
 * Security/CSCommon.h e Security/SecStaticCode.h do SDK. A classe NSTask é a do Foundation do libSystem
 * (foundation_more.c); aqui ela só é declarada para a extensão launchRequirement. */
#pragma once
typedef struct __attribute__((objc_bridge(id))) __SecCode *SecCodeRef;
typedef const struct __attribute__((objc_bridge(id))) __SecCode *SecStaticCodeRef;
typedef struct __attribute__((objc_bridge(id))) __SecTask *SecTaskRef;

typedef enum __attribute__((flag_enum, enum_extensibility(open))) SecCSFlags : unsigned int SecCSFlags;
enum SecCSFlags : unsigned int {
    kSecCSDefaultFlags = 0,
    kSecCSConsiderExpiration = 1U << 31,
    kSecCSEnforceRevocationChecks = 1 << 30,
    kSecCSNoNetworkAccess = 1 << 29,
    kSecCSReportProgress = 1 << 28,
    kSecCSCheckTrustedAnchors = 1 << 27,
    kSecCSQuickCheck = 1 << 26,
    kSecCSApplyEmbeddedPolicy = 1 << 25,
    kSecCSStripDisallowedXattrs = 1 << 24,
    kSecCSMatchGuestRequirementInKernel = 1 << 23,
    kSecCSCheckAllArchitectures = 1 << 0,
    kSecCSDoNotValidateExecutable = 1 << 1,
    kSecCSDoNotValidateResources = 1 << 2,
    kSecCSBasicValidateOnly = kSecCSDoNotValidateExecutable | kSecCSDoNotValidateResources,
    kSecCSCheckNestedCode = 1 << 3,
    kSecCSStrictValidate = 1 << 4,
    kSecCSFullReport = 1 << 5,
    kSecCSCheckGatekeeperArchitectures = (1 << 6) | kSecCSCheckAllArchitectures,
    kSecCSRestrictSymlinks = 1 << 7,
    kSecCSRestrictToAppLike = 1 << 8,
    kSecCSRestrictSidebandData = 1 << 9,
    kSecCSUseSoftwareSigningCert = 1 << 10,
    kSecCSValidatePEH = 1 << 11,
    kSecCSSingleThreaded = 1 << 12,
    kSecCSAllowNetworkAccess = 1 << 16,
    kSecCSFastExecutableValidation = 1 << 17,
};

__attribute__((objc_root_class)) __attribute__((swift_name("Process")))
@interface NSTask
@end
