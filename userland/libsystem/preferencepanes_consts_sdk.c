/*
 * mOS libSystem — PreferencePanes: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o PreferencePanes do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(NSPrefPaneHelpMenuAnchorKey, "anchor")
K(NSPrefPaneHelpMenuInfoPListKey, "NSPrefPaneHelpAnchors")
K(NSPrefPaneHelpMenuTitleKey, "title")
K(NSPreferencePaneCancelUnselectNotification, "NSPreferencePaneCancelUnselectNotification")
K(NSPreferencePaneDoUnselectNotification, "NSPreferencePaneDoUnselectNotification")
K(NSPreferencePaneSwitchToPaneNotification, "NSPreferencePaneSwitchToPaneNotification")
K(NSPreferencePaneUpdateHelpMenuNotification, "NSPreferencePaneUpdateHelpMenuNotification")
K(NSPreferencePrefPaneIsAvailableNotification, "NSPreferencePrefPaneIsAvailableNotification")

/* exportadas sem header */
K(NSPrefPaneSupportsAutoLayout, "NSPrefPaneSupportsAutoLayout")
K(NSPreferencePaneDidCrashNotification, "NSPreferencePaneDidCrashNotification")
K(NSPreferencePaneDidFinishBackgroundTaskNotification, "NSPreferencePaneDidFinishBackgroundTaskNotification")
K(NSPreferencePaneDidStartBackgroundTaskNotification, "NSPreferencePaneDidStartBackgroundTaskNotification")
K(NSPreferencePaneExtension, "prefPane")
K(NSPreferencePaneFrameworkIdentifier, "com.apple.frameworks.preferencepanes")
K(NSPreferencePaneSuddenTerminationStateShouldChangeNotification, "NSPreferencePaneSuddenTerminationStateShouldChangeNotification")
K(NSPreferencePaneToggleTouchBarControlStripCustomizationPaletteNotification, "NSPreferencePaneToggleTouchBarControlStripCustomizationPaletteNotification")
K(NSPreferencePrefPaneUnavailableNotification, "NSPreferencePrefPaneUnavailableNotification")
