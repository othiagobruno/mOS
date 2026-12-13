/*
 * mOS — HIToolbox (Carbon): as chaves CFString de Text Input Sources (kTISProperty*, kTISType*, kTISCategory*,
 * kTISNotify*), do HIObject e do InputMethodKit (IMK*, que valem o próprio nome), mais a versão do HIToolbox e os HIViewID padrão.
 * As chaves de TIS valem o nome sem o k (como as que o appkit_carbon.c já tinha: kTISPropertyBundleID ->
 * "TISPropertyBundleID"); os IDs de fonte de entrada da Apple são os bundle IDs dos métodos.
 */
#include "foundation.h"

/* constantes CFString (mesmo formato de darwin.c/scnetwork.c: {isa, flags, ptr, len}); o símbolo exportado é o
 * ponteiro const, como o CFStringRef do SDK */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } hics_t;
#define K(var, text) \
    static hics_t var##_cs = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_cs;
K(IMKBaselineKey, "IMKBaselineKey")
K(IMKChromaticMarkedTextAttributeName, "IMKChromaticMarkedTextAttributeName")
K(IMKDictationHilightAttributeName, "IMKDictationHilightAttributeName")
K(IMKDictationHilightHypothesisDeltaAttributeName, "IMKDictationHilightHypothesisDeltaAttributeName")
K(IMKDictationInsertionUndoableAttributeName, "IMKDictationInsertionUndoableAttributeName")
K(IMKIronwoodTextAlternativeCorrectedKey, "IMKIronwoodTextAlternativeCorrectedKey")
K(IMKIronwoodTextAlternativeCorrectionIDKey, "IMKIronwoodTextAlternativeCorrectionIDKey")
K(IMKIronwoodTextAlternativeOriginalKey, "IMKIronwoodTextAlternativeOriginalKey")
K(IMKIronwoodTextAlternativesAttributeName, "IMKIronwoodTextAlternativesAttributeName")
K(IMKIronwoodTextAlternativesKey, "IMKIronwoodTextAlternativesKey")
K(IMKLineAscentKey, "IMKLineAscentKey")
K(IMKLineHeightKey, "IMKLineHeightKey")
K(IMKTextOrientationName, "IMKTextOrientationName")
K(kHIDelegateAfterKey, "HIDelegateAfterKey")
K(kHIDelegateBeforeKey, "HIDelegateBeforeKey")
K(kHIObjectCustomDataClassIDKey, "HIObjectCustomDataClassIDKey")
K(kHIObjectCustomDataDelegateGroupParametersKey, "HIObjectCustomDataDelegateGroupParametersKey")
K(kHIObjectCustomDataParameterNamesKey, "HIObjectCustomDataParameterNamesKey")
K(kHIObjectCustomDataParameterTypesKey, "HIObjectCustomDataParameterTypesKey")
K(kHIObjectCustomDataParameterValuesKey, "HIObjectCustomDataParameterValuesKey")
K(kHIObjectCustomDataSuperClassIDKey, "HIObjectCustomDataSuperClassIDKey")
K(kHIObjectInitParamDescription, "HIObjectInitParamDescription")
K(kHIObjectInitParamEventName, "HIObjectInitParamEventName")
K(kHIObjectInitParamEventType, "HIObjectInitParamEventType")
K(kHIObjectInitParamUserName, "HIObjectInitParamUserName")
K(kTISAppleCharacterPaletteInputSourceID, "com.apple.CharacterPaletteIM")
K(kTISAppleChineseHandwritingInputSourceID, "com.apple.inputmethod.ChineseHandwriting")
K(kTISAppleEmojiDFRPaletteInputSourceID, "com.apple.inputmethod.EmojiFunctionRowItem")
K(kTISAppleJapaneseKanaPaletteInputSourceID, "com.apple.50onPaletteIM")
K(kTISAppleKeyboardViewerPaletteInputSourceID, "com.apple.KeyboardViewer")
K(kTISApplePressAndHoldInputSourceID, "com.apple.PressAndHold")
K(kTISAppleSyntheticRomanModeInputSourceID, "com.apple.inputmethod.SyntheticRomanMode")
K(kTISCategoryInkInputSource, "TISCategoryInkInputSource")
K(kTISCategoryPaletteInputSource, "TISCategoryPaletteInputSource")
K(kTISIterationPropertyPreferredInputSourceLocalePart, "TISIterationPropertyPreferredInputSourceLocalePart")
K(kTISNotifyEnabledNonKeyboardInputSourcesChanged, "AppleEnabledNonKeyboardInputSourcesChangedNotification")
K(kTISNotifyHandwritingInputSourceChanged, "AppleHandwritingInputSourceChangedNotification")
K(kTISNotifyInstalledInputSourcesChanged, "AppleInstalledInputSourcesChangedNotification")
K(kTISNotifyIronwoodAutoEnableChanged, "AppleIronwoodAutoEnableChangedNotification")
K(kTISPlistKeyCapsLockIsSwitch, "TISPlistKeyCapsLockIsSwitch")
K(kTISPlistKeyCapsLockIsSwitchToIMRomanMode, "TISPlistKeyCapsLockIsSwitchToIMRomanMode")
K(kTISPlistKeyDoubleSpaceSubstitution, "TISPlistKeyDoubleSpaceSubstitution")
K(kTISPlistKeyHandwritingLanguages, "TISPlistKeyHandwritingLanguages")
K(kTISPlistKeyIconLabels, "TISPlistKeyIconLabels")
K(kTISPlistKeyIconShouldBeTemplate, "TISPlistKeyIconShouldBeTemplate")
K(kTISPlistKeyInputSourceID, "TISPlistKeyInputSourceID")
K(kTISPlistKeyIntendedLanguage, "TISPlistKeyIntendedLanguage")
K(kTISPlistKeyParticipatesInTouchBar, "TISPlistKeyParticipatesInTouchBar")
K(kTISPropertyAlternateIconImage, "TISPropertyAlternateIconImage")
K(kTISPropertyDataFileProperties, "TISPropertyDataFileProperties")
K(kTISPropertyDataFileWordList, "TISPropertyDataFileWordList")
K(kTISPropertyHandwritingLanguages, "TISPropertyHandwritingLanguages")
K(kTISPropertyHandwritingLocalizedNames, "TISPropertyHandwritingLocalizedNames")
K(kTISPropertyIconFamilyOrURL, "TISPropertyIconFamilyOrURL")
K(kTISPropertyIconImage, "TISPropertyIconImage")
K(kTISPropertyIconImageURL, "TISPropertyIconImageURL")
K(kTISPropertyIconShouldBeTemplate, "TISPropertyIconShouldBeTemplate")
K(kTISPropertyInputSourceDoesCapsLockSwitch, "TISPropertyInputSourceDoesCapsLockSwitch")
K(kTISPropertyInputSourceDoesCapsLockSwitchToRomanMode, "TISPropertyInputSourceDoesCapsLockSwitchToRomanMode")
K(kTISPropertyInputSourceDoubleSpaceSubstitution, "TISPropertyInputSourceDoubleSpaceSubstitution")
K(kTISPropertyInputSourceIconLabels, "TISPropertyInputSourceIconLabels")
K(kTISPropertyInputSourceIsFromSystem, "TISPropertyInputSourceIsFromSystem")
K(kTISPropertyInputSourceIsInvisible, "TISPropertyInputSourceIsInvisible")
K(kTISPropertyInputSourceLocalePartsForPreferred, "TISPropertyInputSourceLocalePartsForPreferred")
K(kTISPropertyInputSourceOverrideCapsLockDelay, "TISPropertyInputSourceOverrideCapsLockDelay")
K(kTISPropertyInputSourceParticipatesInTouchBar, "TISPropertyInputSourceParticipatesInTouchBar")
K(kTISPropertyIntendedLanguage, "TISPropertyIntendedLanguage")
K(kTISPropertyKeyLayoutNumber, "TISPropertyKeyLayoutNumber")
K(kTISPropertyLocale, "TISPropertyLocale")
K(kTISPropertyRepertoireSetPattern, "TISPropertyRepertoireSetPattern")
K(kTISPropertyScriptCode, "TISPropertyScriptCode")
K(kTISPropertyUSBCountry, "TISPropertyUSBCountry")
K(kTISTypeCharacterPalette, "TISTypeCharacterPalette")
K(kTISTypeInk, "TISTypeInk")
K(kTISTypeKeyboardSyntheticRomanMode, "TISTypeKeyboardSyntheticRomanMode")
K(kTISTypeKeyboardViewer, "TISTypeKeyboardViewer")

/* versão do HIToolbox: a do macOS 10.6 (kHIToolboxVersionNumber10_6 = 433), a última da API Carbon completa */
const float kHIToolboxVersionNumber = 433.0f;
/* HIViewID {assinatura, id} dos subviews padrão de janela e de menu (HIWindowViews.h / HIMenuView.h) */
typedef struct { unsigned signature; int id; } mos_hiviewid_t;
const mos_hiviewid_t kHIViewWindowContentID = {0x77696E64u /* 'wind' */, 1};
const mos_hiviewid_t kHIViewWindowGrowBoxID = {0x67726F77u /* 'grow' */, 1};
const mos_hiviewid_t kHIViewMenuContentID = {0x6D656E75u /* 'menu' */, 1};
