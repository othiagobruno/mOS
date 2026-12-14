/*
 * mOS libSystem — InputMethodKit: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o InputMethodKit do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(IMKCandidatesOpacityAttributeName, "IMKCandidatesOpacityAttribute")
K(IMKCandidatesSendServerKeyEventFirst, "IMKCandidatesSendServerKeyEventFirst")
K(IMKControllerClass, "InputMethodServerControllerClass")
K(IMKDelegateClass, "IMKKeyboardServiceDelegate")
K(IMKModeDictionary, "InputMethodServerModeDictionary")
K(kIMKCommandClientName, "IMKCommandClient")
K(kIMKCommandMenuItemName, "IMKCommandMenuItem")

/* exportadas sem header */
K(IMKButtonCallbackKey, "IMKButtonCallbackKey")
K(IMKButtonCallbackObjectKey, "IMKButtonCallbackObjectKey")
K(IMKCandidateDebugInfoDelimiter, "|||")
K(IMKCandidateDefinitionUnitAnnotationKey, "IMKCandidateDefinitionUnitAnnotationKey")
K(IMKCandidateDefinitionUnitTextKey, "IMKCandidateDefinitionUnitTextKey")
K(IMKCandidateUnitViewClicked, "IMKCandidateUnitViewClicked")
K(IMKCandidateUnitViewDoubleClicked, "IMKCandidateUnitViewDoubleClicked")
K(IMKCandidatesButtonDataKey, "IMKCandidatesButtonDataKey")
K(IMKCandidatesEmojiButtonPressedNotification, "IMKCandidatesEmojiButtonPressedNotification")
K(IMKDataKey, "IMKDataKey")
K(IMKDebuggingCandidatesKey, "IMKDebuggingCandidatesKey")
K(IMKDebuggingGroupKey, "IMKDebuggingGroupKey")
K(IMKDebuggingInfoSubpartDelimiter, "~~~")
K(IMKDebuggingPasteboardName, "IMKDebuggingPasteboard")
K(IMKDebuggingTouchBarPasteboardName, "IMKDebuggingTouchBarPasteboardName")
K(IMKDelegateKey, "IMKDelegateKey")
K(IMKDictionaryKeyContextString, "IMKDictionaryKeyContextString")
K(IMKDictionaryKeySelectedString, "IMKDictionaryKeySelectedString")
K(IMKDictionaryKeySelectionRange, "IMKDictionaryKeySelectionRange")
K(IMKDictionaryKeyUsedRange, "IMKDictionaryKeyUsedRange")
K(IMKLogDomainCandidateUI, "candidate UI")
K(IMKLogDomainDefault, "default")
K(IMKSimulatorInputModeSelectorChangeNotification, "IMKSimulatorInputModeSelectorChangeNotification")
K(IMKSimulatorMarkedRangeKey, "IMKSimulatorMarkedRangeKey")
K(IMKSimulatorPasteboardChangedNotification, "IMKSimulatorPasteboardChangedNotification")
K(IMKSimulatorSelectedRangeKey, "IMKSimulatorSelectedRangeKey")
K(IMKSimulatorStringKey, "IMKSimulatorStringKey")
K(IMKUIArrayElementsToAdd, "IMKUIArrayElementsToAdd")
K(IMKUIArrayElementsToDelete, "IMKUIArrayElementsToDelete")
K(IMKUIArrayElementsToRemain, "IMKUIArrayElementsToRemain")
K(IMKUICandidateItemLayoutAnnotationAttributesKey, "IMKUICandidateItemLayoutAnnotationAttributesKey")
K(IMKUICandidateItemLayoutCellDictionaryKey, "IMKUICandidateItemLayoutCellDictionaryKey")
K(IMKUICandidateItemLayoutIdentifierKey, "IMKUICandidateItemLayoutIdentifierKey")
K(IMKUICandidateItemLayoutTitleAttributesKey, "IMKUICandidateItemLayoutTitleAttributesKey")
K(IMKUICandidateItemViewDefinitionHint, "book")
K(IMKUICandidateItemViewNoteHint, "info.circle")
K(IMKUICandidateTouchBarViewItemKey, "IMKUICandidateTouchBarViewItemKey")
K(IMKUIExpandedLayoutName, "IMKUIExpandedLayoutName")
K(InputMethodServerControllerClass, "InputMethodServerControllerClass")
K(InputMethodServerDelegateClass, "IMKKeyboardServiceDelegate")
K(_IMKCandidateGroupCandidatesKey, "_IMKCandidateGroupCandidatesKey")
K(_IMKCandidateGroupLabelKey, "_IMKCandidateGroupLabelKey")
K(kIMKUISpotlightIdentifier, "com.apple.Spotlight")
K(kSpotlightIdentifier, "com.apple.Spotlight")
