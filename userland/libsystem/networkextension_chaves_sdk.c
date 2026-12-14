/*
 * mOS libSystem — NetworkExtension: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o NetworkExtension do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(NEAppPushErrorDomain, "NEAppPushErrorDomain")
K(NEDNSProxyConfigurationDidChangeNotification, "com.apple.networkextension.dns-proxy-configuration-changed")
K(NEDNSProxyErrorDomain, "NEDNSProxyErrorDomain")
K(NEDNSSettingsConfigurationDidChangeNotification, "com.apple.networkextension.dns-settings-configuration-changed")
K(NEDNSSettingsErrorDomain, "NEDNSSettingsErrorDomain")
K(NEFilterConfigurationDidChangeNotification, "com.apple.networkextension.filter-configuration-changed")
K(NEFilterProviderRemediationMapRemediationButtonTexts, "RemediationMapRemediationButtonText")
K(NEFilterProviderRemediationMapRemediationURLs, "RemediationMapRemediationURL")
K(NERelayClientErrorDomain, "NERelayClientErrorDomain")
K(NERelayConfigurationDidChangeNotification, "com.apple.networkextension.relay-configuration-changed")
K(NERelayErrorDomain, "NERelayErrorDomain")
K(kNEHotspotHelperOptionDisplayName, "DisplayName")
