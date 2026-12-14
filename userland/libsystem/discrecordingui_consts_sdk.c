/*
 * mOS libSystem — DiscRecordingUI: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o DiscRecordingUI do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(DRBurnIcon, "DRBurnIcon")
K(DRBurnProgressPanelDidFinishNotification, "DRBurnProgressPanelDidFinishNotification")
K(DRBurnProgressPanelWillBeginNotification, "DRBurnProgressPanelWillBeginNotification")
K(DRBurnSetupPanelDefaultButtonDefaultTitle, "DRBurnSetupPanelDefaultButtonDefaultTitle")
K(DREraseIcon, "DREraseIcon")
K(DREraseProgressPanelDidFinishNotification, "DREraseProgressPanelDidFinishNotification")
K(DREraseProgressPanelWillBeginNotification, "DREraseProgressPanelWillBeginNotification")
K(DRSetupPanelDeviceSelectionChangedNotification, "DRSetupPanelDeviceSelectionChangedNotification")
K(DRSetupPanelSelectedDeviceKey, "DRSetupPanelSelectedDeviceKey")

/* exportadas sem header */
K(DRMediaEraseControllerDidFailToEjectNotification, "DRMediaEraseControllerDidFailToEjectNotification")
K(DRSetupPanelPropertiesDidChangeNotification, "DRSetupPanelPropertiesDidChangeNotification")
K(_DRDeviceIsExclusivelyOurs, "DRDeviceIsExclusivelyOurs")
K(_DRHasMediaReservation, "DRHasMediaReservation")
