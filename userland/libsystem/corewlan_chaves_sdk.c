/*
 * mOS libSystem — CoreWLAN: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o CoreWLAN do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(CWBSSIDDidChangeNotification, "com.apple.coreWLAN.notification.bssid")
K(CWCountryCodeDidChangeNotification, "com.apple.coreWLAN.notification.countryCode")
K(CWErrorDomain, "com.apple.coreWLAN.error")
K(CWLinkDidChangeNotification, "com.apple.coreWLAN.notification.link")
K(CWLinkQualityDidChangeNotification, "com.apple.coreWLAN.notification.linkQuality")
K(CWLinkQualityNotificationRSSIKey, "LinkQualityNotificationRSSIKey")
K(CWLinkQualityNotificationTransmitRateKey, "LinkQualityNotificationTransmitRateKey")
K(CWModeDidChangeNotification, "com.apple.coreWLAN.notification.mode")
K(CWPowerDidChangeNotification, "com.apple.coreWLAN.notification.power")
K(CWSSIDDidChangeNotification, "com.apple.coreWLAN.notification.ssid")
K(CWScanCacheDidUpdateNotification, "com.apple.coreWLAN.notification.scanCache")
