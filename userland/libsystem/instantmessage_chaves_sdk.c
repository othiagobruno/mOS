/*
 * mOS libSystem — InstantMessage: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o InstantMessage do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(IMAVManagerStateChangedNotification, "IMAVManagerStateChanged")
K(IMAVManagerURLToShareChangedNotification, "IMAVManagerURLToShareChanged")
K(IMCapabilityAudioConference, "__kIMCapabilityAudioConference")
K(IMCapabilityDirectIM, "__kIMCapabilityDirectIM")
K(IMCapabilityFileSharing, "__kIMCapabilityFileSharing")
K(IMCapabilityFileTransfer, "__kIMCapabilityFileTransfer")
K(IMCapabilityText, "__kIMCapabilityText")
K(IMCapabilityVideoConference, "__kIMCapabilityVideoConference")
K(IMMyStatusChangedNotification, "__kIMMyStatusChangedNotification")
K(IMPersonAVBusyKey, "__kIMPersonAVBusyKey")
K(IMPersonCapabilitiesKey, "__kIMPersonCapabilitiesKey")
K(IMPersonEmailKey, "__kIMPersonEmailKey")
K(IMPersonFirstNameKey, "__kIMPersonFirstNameKey")
K(IMPersonIdleSinceKey, "__kIMPersonIdleSinceKey")
K(IMPersonInfoChangedNotification, "__kIMPersonInfoChangedNotification")
K(IMPersonLastNameKey, "__kIMPersonLastNameKey")
K(IMPersonPictureDataKey, "__kIMPersonPictureDataKey")
K(IMPersonScreenNameKey, "__kIMPersonScreenNameKey")
K(IMPersonServiceNameKey, "__kIMPersonServiceNameKey")
K(IMPersonStatusChangedNotification, "__kIMPersonStatusChangedNotification")
K(IMPersonStatusKey, "__kIMPersonStatusKey")
K(IMPersonStatusMessageKey, "__kIMPersonStatusMessageKey")
K(IMServiceStatusChangedNotification, "__kIMServiceStatusChangedNotification")
K(IMStatusImagesChangedAppearanceNotification, "__kIMStatusImagesChangedAppearanceNotification")
