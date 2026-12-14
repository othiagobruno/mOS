/*
 * mOS libSystem — AutomaticAssessmentConfiguration: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o AutomaticAssessmentConfiguration do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(AEAppleMenuItemAboutThisMac, "aboutThisMac")
K(AEAppleMenuItemAppStore, "appStore")
K(AEAppleMenuItemForceQuit, "forceQuit")
K(AEAppleMenuItemLocation, "location")
K(AEAppleMenuItemLockScreen, "lockScreen")
K(AEAppleMenuItemLogout, "logout")
K(AEAppleMenuItemRecent, "recent")
K(AEAppleMenuItemRestart, "restart")
K(AEAppleMenuItemShutDown, "shutDown")
K(AEAppleMenuItemSleep, "sleep")
K(AEAppleMenuItemSystemInformation, "systemInformation")
K(AEAppleMenuItemSystemSettings, "systemSettings")
K(AEAssessmentErrorDomain, "AEAssessmentErrorDomain")
K(AEMenuBarItemBattery, "battery")
K(AEMenuBarItemBluetooth, "bluetooth")
K(AEMenuBarItemClock, "clock")
K(AEMenuBarItemDisplays, "displays")
K(AEMenuBarItemKeyboard, "keyboard")
K(AEMenuBarItemVolume, "volume")
K(AEMenuBarItemWifi, "wifi")
K(AENotInstalledParticipantsKey, "AENotInstalledParticipants")
K(AERestrictedSystemParticipantsKey, "AERestrictedSystemParticipantsKey")
