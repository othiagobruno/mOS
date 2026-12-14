/*
 * mOS libSystem — Accessibility: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o Accessibility do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(AXAnimatedImagesEnabledDidChangeNotification, "com.apple.accessibility.reduce.motion.autoplay.animated.images.status")
K(AXApplicationAccessibilityEnabledDidChangeNotification, "com.apple.accessibility.application.status")
K(AXPrefersActionSliderAlternativeDidChangeNotification, "com.apple.accessibility.prefer.action.slider.alternative.status")
K(AXPrefersHorizontalTextLayoutDidChangeNotification, "com.apple.accessibility.prefers.horizontal.text")
K(AXReduceHighlightingEffectsEnabledDidChangeNotification, "com.apple.accessibility.reduce.highlighting.effects.status")
K(AXShowBordersEnabledStatusDidChangeNotification, "NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification")
K(AXSpeechAttributeSSML, "AXSpeechAttributeSSML")
K(AXTechnologyAutomation, "Automation")
K(AXTechnologyFullKeyboardAccess, "FullKeyboardAccess")
K(AXTechnologyHoverText, "HoverText")
K(AXTechnologySpeakScreen, "SpeakScreen")
K(AXTechnologySwitchControl, "SwitchControl")
K(AXTechnologyVoiceControl, "VoiceControl")
K(AXTechnologyVoiceOver, "VoiceOver")
K(AXTechnologyZoom, "Zoom")

/* exportadas sem header */
K(AXApplicationFocusItemFrame, "FocusItemFrame")
K(AXApplicationFocusItemLabel, "FocusItemLabel")
K(AXTextContentSizeCategoryDidChangeNotification, "UIContentSizeCategoryDidChangeNotification")
