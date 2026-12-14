/*
 * mOS libSystem — CallKit: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o CallKit do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(CXErrorDomain, "com.apple.CallKit.error")
K(CXErrorDomainCallDirectoryManager, "com.apple.CallKit.error.calldirectorymanager")
K(CXErrorDomainNotificationServiceExtension, "com.apple.CallKit.error.notificationserviceextension")
K(CXErrorDomainRequestTransaction, "com.apple.CallKit.error.requesttransaction")

/* exportadas sem header */
K(CXCallDirectoryDefaultHostBundleIdentifier, "com.apple.CallKit.CallDirectory")
K(CXCallDirectoryDefaultHostServiceName, "com.apple.CallKit.CallDirectory")
K(CXCallDirectoryExtensionPointIdentifier, "com.apple.callkit.call-directory")
K(CXCallDirectoryMaintenanceHostBundleIdentifier, "com.apple.CallKit.CallDirectoryMaintenance")
K(CXCallDirectoryMaintenanceHostServiceName, "com.apple.CallKit.CallDirectoryMaintenance")
K(CXChannelErrorDomain, "com.apple.CallKit.error.channel")
K(CXErrorDomainCallDirectoryStore, "com.apple.CallKit.error.calldirectorystore")
K(CXLiveLookupExtensionPointIdentifier, "com.apple.live-lookup")
