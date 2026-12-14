/*
 * mOS libSystem — MediaAccessibility: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o MediaAccessibility do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(MAMediaCharacteristicDescribesMusicAndSoundForAccessibility, "public.accessibility.describes-music-and-sound")
K(MAMediaCharacteristicDescribesVideoForAccessibility, "public.accessibility.describes-video")
K(MAMediaCharacteristicTranscribesSpokenDialogForAccessibility, "public.accessibility.transcribes-spoken-dialog")
K(MAMusicHapticsManagerActiveStatusDidChangeNotification, "com.apple.accessibility.haptic.music.status.changed")
K(kMAAudibleMediaSettingsChangedNotification, "com.apple.mediaaccessibility.audibleMediaSettingsChanged")
K(kMADimFlashingLightsChangedNotification, "com.apple.accessibility.dim.flashing.lights.mitigation")
