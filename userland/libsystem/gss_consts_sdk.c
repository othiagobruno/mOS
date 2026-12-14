/*
 * mOS libSystem — GSS: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o GSS do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(kGSSAttrClass, "kGSSAttrClass")
K(kGSSAttrClassIAKerb, "kGSSAttrClassIAKerb")
K(kGSSAttrClassKerberos, "kGSSAttrClassKerberos")
K(kGSSAttrClassNTLM, "kGSSAttrClassNTLM")
K(kGSSAttrCredentialExists, "kGSSAttrCredentialExists")
K(kGSSAttrCredentialPassword, "kGSSAttrCredentialPassword")
K(kGSSAttrCredentialSecIdentity, "kGSSAttrCredentialSecIdentity")
K(kGSSAttrCredentialStore, "kGSSAttrCredentialStore")
K(kGSSAttrName, "kGSSAttrName")
K(kGSSAttrNameDisplay, "kGSSAttrNameDisplay")
K(kGSSAttrNameType, "kGSSAttrNameType")
K(kGSSAttrNameTypeGSSExportedName, "kGSSAttrNameTypeGSSExportedName")
K(kGSSAttrNameTypeGSSHostBasedService, "kGSSAttrNameTypeGSSHostBasedService")
K(kGSSAttrNameTypeGSSUsername, "kGSSAttrNameTypeGSSUsername")
K(kGSSAttrStatusAutoAcquire, "kGSSAttrStatusAutoAcquire")
K(kGSSAttrStatusAutoAcquireStatus, "kGSSAttrStatusAutoAcquireStatus")
K(kGSSAttrStatusPersistant, "kGSSAttrStatusPersistant")
K(kGSSAttrStatusTransient, "kGSSAttrStatusTransient")
K(kGSSAttrSupportGSSCredential, "kGSSAttrSupportGSSCredential")
K(kGSSAttrTransientDefaultInClass, "kGSSAttrTransientDefaultInClass")
K(kGSSAttrTransientExpire, "kGSSAttrTransientExpire")
K(kGSSAttrUUID, "kGSSAttrUUID")
K(kGSSOperationChangePasswordNewPassword, "kGSSOperationChangePasswordNewPassword")
K(kGSSOperationChangePasswordOldPassword, "kGSSOperationChangePasswordOldPassword")
