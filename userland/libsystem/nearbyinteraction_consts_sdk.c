/*
 * mOS libSystem — NearbyInteraction: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o NearbyInteraction do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(NIAlgorithmConvergenceStatusReasonInsufficientHorizontalSweep, "insufficientHorizontalSweep")
K(NIAlgorithmConvergenceStatusReasonInsufficientLighting, "insufficientLighting")
K(NIAlgorithmConvergenceStatusReasonInsufficientMovement, "insufficientMovement")
K(NIAlgorithmConvergenceStatusReasonInsufficientVerticalSweep, "insufficientVerticalSweep")
K(NIErrorDomain, "com.apple.NearbyInteraction")

/* exportadas sem header */
K(NIAlgorithmConvergenceStatusReasonInsufficientSignalStrength, "insufficientSignalStrength")
K(NILocalDeviceStartedInteractingWithTokenNotification, "NILocalDeviceStartedInteractingWithTokenNotification")
K(NILocalDeviceStoppedInteractingWithTokenNotification, "NILocalDeviceStoppedInteractingWithTokenNotification")
K(NISystemDidUpdateStateDarwinNotification, "com.apple.nearbyinteraction.system.didupdatestate")
K(NITruthTagLabelKey, "Label")
K(NITruthTagSourceClientApp, "ClientApp")
K(NITruthTagSourceDirectUserInput, "DirectUserInput")
K(NITruthTagSourceKey, "Source")
