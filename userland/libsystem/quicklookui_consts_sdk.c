/*
 * mOS libSystem — QuickLookUI: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o QuickLookUI do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(QLControlsInteractionDidBeginNotification, "QLControlsInteractionDidBeginNotification")
K(QLControlsInteractionDidEndNotification, "QLControlsInteractionDidEndNotification")
K(QLDisplayBundleDisplayStateCurrentEDRStrengthKey, "CurrentContentsEDRStrength")
K(QLDisplayBundleDisplayStateCurrentPageKey, "CurrentPage")
K(QLDisplayBundleDisplayStateCurrentScrollKey, "CurrentScroll")
K(QLDisplayBundleDisplayStateCurrentTimeKey, "CurrentTime")
K(QLDisplayBundleErrorDomain, "QuickLook")
K(QLDisplayBundleErrorHideOpenButtonKey, "hideOpenButton")
K(QLDisplayBundleHintActivity, "activityMode")
K(QLDisplayBundleHintAnimateHDR, "shouldAnimateHDR")
K(QLDisplayBundleHintAsyncLoadKey, "asyncLoad")
K(QLDisplayBundleHintCanShareKey, "canShare")
K(QLDisplayBundleHintDisableProgressiveLoadKey, "noProgressiveLoad")
K(QLDisplayBundleHintErrorKey, "error")
K(QLDisplayBundleHintGuessOptimalSize, "shouldGuessOptimalSize")
K(QLDisplayBundleHintMarkupPossible, "markupPossible")
K(QLDisplayBundleHintPasswordKey, "password")
K(QLDisplayBundleHintSaveMode, "saveMode")
K(QLDisplayBundleHintURLKey, "url")
K(QLDisplayBundleHintURLRequestKey, "urlRequest")
K(QLDisplayBundleHintUseRemoteKey, "useRemote")
K(QLImageAndTextPropertyLabelKey, "label")
K(QLImageAndTextPropertyValueKey, "value")
K(QLLayoutConstrainsToNaturalSizeKey, "constrainsToNaturalSize")
K(QLLayoutNaturalSizeKey, "naturalSize")
K(QLOpenButtonAppIconKey, "icon")
K(QLOpenButtonAppNameKey, "name")
K(QLOpenButtonAppURLKey, "url")
K(QLOpenButtonInfoApplicationsBlockKey, "applicationsBlock")
K(QLOpenButtonInfoImageKey, "image")
K(QLOpenButtonInfoTightTitleKey, "tight-title")
K(QLOpenButtonInfoTitleKey, "title")
K(QLPreviewOptionWebImageURLKey, "imageURL")
K(QLPreviewOptionWebPageURLKey, "pageURL")
K(QLPreviewPropertyDisplayBundleScreenshotKey, "PropertyDisplayBundleScreenshot")
K(QLSharedPreviewPanelWillOpenNotificationName, "QLSharedPreviewPanelWillOpenNotification")
K(QLSizingContainerProportionKey, "QLSizingContainerProportion")
K(QLSizingDeltaPositionKey, "QLSizingDeltaPosition")
K(QLSizingMinimumSizeKey, "QLSizingMinimumSize")
K(QLSizingNaturalSizeKey, "QLSizingNaturalSize")
K(QLSizingOnlyRatioKey, "QLSizingOnlyRatio")
K(QLSizingRatioKey, "QLSizingRatio")
K(QLSizingUserDefinedSizeKey, "QLSizingUserDefinedSize")
K(QLUIServiceSwipeAvailablePropertyKey, "swipeAvailable")
