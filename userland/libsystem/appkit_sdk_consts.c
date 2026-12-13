/*
 * mOS libSystem — o resto da API C do AppKit do SDK que o libSystem ainda não exportava (onda 2 de cobertura):
 *   - constantes NSString públicas: acessibilidade (atributos, papéis, chaves de busca, notificações de arrasto e de
 *     marcação de texto), nomes de binding e opções, tipos de conteúdo de texto (NSTextContentType*), padrões de
 *     detecção do pasteboard, serviços de compartilhamento, chaves do NSSpeechSynthesizer, operações do NSWorkspace,
 *     unidades da régua, tipos de arquivo legados (NSPlainFileType...);
 *   - constantes NSString privadas que o AppKit exporta (nomes de imagem, chaves internas de acessibilidade, nomes de
 *     menu, cores da barra de abas...). Os valores de todas são os do macOS: um app que compara a string ou a usa como
 *     chave de dicionário vê o mesmo texto;
 *   - constantes numéricas (NSSliderAccessoryWidth*, NSSplitViewControllerAutomaticDimension, NSGridViewSizeForContent);
 *   - funções C: os biséis clássicos (NSDrawTiledRects e família), NSDottedFrameRect, NSHighlightRect, NSDrawBitmap,
 *     NSCopyBits/NSReadPixel (em contexto de bitmap), lista de janelas (NSCountWindows/NSWindowList), tipos de
 *     pasteboard por extensão, painéis de alerta relativos a uma janela, NSNumberOfColorComponents...
 * Não precisa de registro: só dados e funções.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"
#include <stdarg.h>

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id objc_msgSend_stret(id self, SEL op, ...);
const char *class_getName(cx_class_t *c);
id cx_str_vfmt(id fmt, va_list ap);
id cx_color(double r, double g, double b, double a);
extern id NSApp;

typedef struct { double x, y; } P;
typedef struct { double w, h; } S;
typedef struct { double x, y, w, h; } R;
void NSRectFill(R r);
void NSRectFillUsingOperation(R r, u64 op);
void NSFrameRect(R r);

/* ================================================================ constantes NSString */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } aks_t;
#define AKS(var, text) static aks_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* ---- públicas (headers do AppKit) */
AKS(NSAccessibilityAnyTypeSearchKey, "AXAnyTypeSearchKey")
AKS(NSAccessibilityArticleSearchKey, "AXArticleSearchKey")
AKS(NSAccessibilityAutoInteractableAttribute, "AXAutoInteractable")
AKS(NSAccessibilityAutocorrectionOccurredNotification, "AXAutocorrectionOccurred")
AKS(NSAccessibilityBlockQuoteLevelAttribute, "AXBlockQuoteLevel")
AKS(NSAccessibilityBlockquoteSameLevelSearchKey, "AXBlockquoteSameLevelSearchKey")
AKS(NSAccessibilityBlockquoteSearchKey, "AXBlockquoteSearchKey")
AKS(NSAccessibilityBoldFontSearchKey, "AXBoldFontSearchKey")
AKS(NSAccessibilityButtonSearchKey, "AXButtonSearchKey")
AKS(NSAccessibilityCancelButtonAttribute, "AXCancelButton")
AKS(NSAccessibilityCheckBoxSearchKey, "AXCheckBoxSearchKey")
AKS(NSAccessibilityControlSearchKey, "AXControlSearchKey")
AKS(NSAccessibilityCriticalValueAttribute, "AXCriticalValue")
AKS(NSAccessibilityDateTimeAreaRole, "AXDateTimeArea")
AKS(NSAccessibilityDateTimeComponentsAttribute, "AXDateTimeComponents")
AKS(NSAccessibilityDifferentTypeSearchKey, "AXDifferentTypeSearchKey")
AKS(NSAccessibilityDraggingDestinationDragAcceptedNotification, "AXDraggingDestinationDragAccepted")
AKS(NSAccessibilityDraggingDestinationDragNotAcceptedNotification, "AXDraggingDestinationDragNotAccepted")
AKS(NSAccessibilityDraggingDestinationDropAllowedNotification, "AXDraggingDestinationDropAllowed")
AKS(NSAccessibilityDraggingDestinationDropNotAllowedNotification, "AXDraggingDestinationDropNotAllowed")
AKS(NSAccessibilityDraggingSourceDragBeganNotification, "AXDraggingSourceDragBegan")
AKS(NSAccessibilityDraggingSourceDragEndedNotification, "AXDraggingSourceDragEnded")
AKS(NSAccessibilityEmbeddedImageDescriptionAttribute, "AXEmbeddedImageDescription")
AKS(NSAccessibilityErrorCodeExceptionInfo, "NSAccessibilityErrorCodeExceptionInfo")
AKS(NSAccessibilityFontBoldAttribute, "AXFontBold")
AKS(NSAccessibilityFontChangeSearchKey, "AXFontChangeSearchKey")
AKS(NSAccessibilityFontColorChangeSearchKey, "AXFontColorChangeSearchKey")
AKS(NSAccessibilityFontItalicAttribute, "AXFontItalic")
AKS(NSAccessibilityFrameSearchKey, "AXFrameSearchKey")
AKS(NSAccessibilityGraphicSearchKey, "AXGraphicSearchKey")
AKS(NSAccessibilityHeadingLevel1SearchKey, "AXHeadingLevel1SearchKey")
AKS(NSAccessibilityHeadingLevel2SearchKey, "AXHeadingLevel2SearchKey")
AKS(NSAccessibilityHeadingLevel3SearchKey, "AXHeadingLevel3SearchKey")
AKS(NSAccessibilityHeadingLevel4SearchKey, "AXHeadingLevel4SearchKey")
AKS(NSAccessibilityHeadingLevel5SearchKey, "AXHeadingLevel5SearchKey")
AKS(NSAccessibilityHeadingLevel6SearchKey, "AXHeadingLevel6SearchKey")
AKS(NSAccessibilityHeadingLevelAttribute, "AXHeadingLevel")
AKS(NSAccessibilityHeadingRole, "AXHeading")
AKS(NSAccessibilityHeadingSameLevelSearchKey, "AXHeadingSameLevelSearchKey")
AKS(NSAccessibilityHeadingSearchKey, "AXHeadingSearchKey")
AKS(NSAccessibilityIndexForChildUIElementAttribute, "AXIndexForChildUIElement")
AKS(NSAccessibilityIndexForChildUIElementInNavigationOrderAttribute, "AXIndexForChildUIElementInNavigationOrder")
AKS(NSAccessibilityItalicFontSearchKey, "AXItalicFontSearchKey")
AKS(NSAccessibilityKeyboardFocusableSearchKey, "AXKeyboardFocusableSearchKey")
AKS(NSAccessibilityLandmarkSearchKey, "AXLandmarkSearchKey")
AKS(NSAccessibilityLanguageAttribute, "AXLanguage")
AKS(NSAccessibilityLinkSearchKey, "AXLinkSearchKey")
AKS(NSAccessibilityListMarkerRole, "AXListMarker")
AKS(NSAccessibilityListSearchKey, "AXListSearchKey")
AKS(NSAccessibilityLiveRegionSearchKey, "AXLiveRegionSearchKey")
AKS(NSAccessibilityMatteContentUIElementAttribute, "AXMatteContentUIElement")
AKS(NSAccessibilityMatteHoleAttribute, "AXMatteHole")
AKS(NSAccessibilityMisspelledWordSearchKey, "AXMisspelledWordSearchKey")
AKS(NSAccessibilityOutlineSearchKey, "AXOutlineSearchKey")
AKS(NSAccessibilityPathAttribute, "AXPath")
AKS(NSAccessibilityPlainTextSearchKey, "AXPlainTextSearchKey")
AKS(NSAccessibilityRadioGroupSearchKey, "AXRadioGroupSearchKey")
AKS(NSAccessibilityResultsForSearchPredicateParameterizedAttribute, "AXResultsForSearchPredicate")
AKS(NSAccessibilitySameTypeSearchKey, "AXSameTypeSearchKey")
AKS(NSAccessibilityScrollToVisibleAction, "AXScrollToVisible")
AKS(NSAccessibilitySearchCurrentRangeKey, "AXStartRange")
AKS(NSAccessibilitySearchResultDescriptionOverrideKey, "AXSearchResultDescriptionOverride")
AKS(NSAccessibilitySearchResultElementKey, "AXSearchResultElement")
AKS(NSAccessibilitySearchResultLoaderKey, "AXSearchResultLoader")
AKS(NSAccessibilitySearchResultRangeKey, "AXSearchResultRange")
AKS(NSAccessibilitySortButtonRole, "AXSortButton")
AKS(NSAccessibilityStaticTextSearchKey, "AXStaticTextSearchKey")
AKS(NSAccessibilityStyleChangeSearchKey, "AXStyleChangeSearchKey")
AKS(NSAccessibilitySuggestionSubrole, "AXSuggestion")
AKS(NSAccessibilityTableSameLevelSearchKey, "AXTableSameLevelSearchKey")
AKS(NSAccessibilityTableSearchKey, "AXTableSearchKey")
AKS(NSAccessibilityTextCompletionAttribute, "AXTextCompletion")
AKS(NSAccessibilityTextFieldSearchKey, "AXTextFieldSearchKey")
AKS(NSAccessibilityTextInputMarkedRangeAttribute, "AXTextInputMarkedRange")
AKS(NSAccessibilityTextInputMarkingSessionBeganNotification, "AXTextInputMarkingSessionBegan")
AKS(NSAccessibilityTextInputMarkingSessionEndedNotification, "AXTextInputMarkingSessionEnded")
AKS(NSAccessibilityTextStateChangeTypeKey, "AXTextStateChangeType")
AKS(NSAccessibilityTextStateSyncKey, "AXTextStateSync")
AKS(NSAccessibilityUIElementsForSearchPredicateParameterizedAttribute, "AXUIElementsForSearchPredicate")
AKS(NSAccessibilityUnderlineSearchKey, "AXUnderlineSearchKey")
AKS(NSAccessibilityUnvisitedLinkSearchKey, "AXUnvisitedLinkSearchKey")
AKS(NSAccessibilityVisitedAttribute, "AXVisited")
AKS(NSAccessibilityVisitedLinkSearchKey, "AXVisitedLinkSearchKey")
AKS(NSAccessibilityWebAreaRole, "AXWebArea")
AKS(NSAlternateImageBinding, "alternateImage")
AKS(NSAlternateTitleBinding, "alternateTitle")
AKS(NSAnimationDelayBinding, "animationDelay")
AKS(NSApplicationFileType, "app")
AKS(NSApplicationLaunchRemoteNotificationKey, "NSApplicationLaunchRemoteNotificationKey")
AKS(NSApplicationShouldBeginSuppressingHighDynamicRangeContentNotification, "NSApplicationShouldBeginSuppressingHighDynamicRangeContentNotification")
AKS(NSApplicationShouldEndSuppressingHighDynamicRangeContentNotification, "NSApplicationShouldEndSuppressingHighDynamicRangeContentNotification")
AKS(NSBrowserColumnConfigurationDidChangeNotification, "NSBrowserColumnConfigurationDidChangeNotification")
AKS(NSConditionallySetsHiddenBindingOption, "NSConditionallySetsHidden")
AKS(NSContentArrayForMultipleSelectionBinding, "contentArrayForMultipleSelection")
AKS(NSContentDictionaryBinding, "contentDictionary")
AKS(NSContentHeightBinding, "contentHeight")
AKS(NSContentPlacementTagBindingOption, "NSContentPlacementTag")
AKS(NSContentWidthBinding, "contentWidth")
AKS(NSContextHelpModeDidActivateNotification, "NSContextHelpModeDidActivateNotification")
AKS(NSContextHelpModeDidDeactivateNotification, "NSContextHelpModeDidDeactivateNotification")
AKS(NSCriticalValueBinding, "criticalValue")
AKS(NSDefinitionPresentationTypeDictionaryApplication, "NSDefinitionPresentationTypeDictionaryApplication")
AKS(NSDefinitionPresentationTypeKey, "NSDefinitionPresentationTypeKey")
AKS(NSDefinitionPresentationTypeOverlay, "NSDefinitionPresentationTypeOverlay")
AKS(NSDirectoryFileType, "NXDirectoryFileType")
AKS(NSDisplayPatternTitleBinding, "displayPatternTitle")
AKS(NSDisplayPatternValueBinding, "displayPatternValue")
AKS(NSDocumentEditedBinding, "documentEdited")
AKS(NSExcludedKeysBinding, "excludedKeys")
AKS(NSFilesystemFileType, "NXFilesystemFileType")
AKS(NSFontBoldBinding, "fontBold")
AKS(NSFontFamilyNameBinding, "fontFamilyName")
AKS(NSFontItalicBinding, "fontItalic")
AKS(NSHeaderTitleBinding, "headerTitle")
AKS(NSIncludedKeysBinding, "includedKeys")
AKS(NSInitialKeyBinding, "initialKey")
AKS(NSInitialValueBinding, "initialValue")
AKS(NSInterfaceStyleDefault, "NSInterfaceStyle")
AKS(NSLabelBinding, "label")
AKS(NSLocalizedKeyDictionaryBinding, "localizedKeyDictionary")
AKS(NSManagedObjectContextBinding, "managedObjectContext")
AKS(NSMaxWidthBinding, "maxWidth")
AKS(NSMaximumRecentsBinding, "maximumRecents")
AKS(NSMinWidthBinding, "minWidth")
AKS(NSMixedStateImageBinding, "mixedStateImage")
AKS(NSNibOwner, "NSOwner")
AKS(NSNibTopLevelObjects, "NSTopLevelObjects")
AKS(NSOffStateImageBinding, "offStateImage")
AKS(NSOnStateImageBinding, "onStateImage")
AKS(NSOutlineViewShowHideButtonKey, "NSOutlineViewShowHideButtonKey")
AKS(NSPasteboardDetectionPatternCalendarEvent, "com.apple.appkit.pasteboard-detection-pattern.dd.event")
AKS(NSPasteboardDetectionPatternEmailAddress, "com.apple.appkit.pasteboard-detection-pattern.dd.email")
AKS(NSPasteboardDetectionPatternFlightNumber, "com.apple.appkit.pasteboard-detection-pattern.dd.flight")
AKS(NSPasteboardDetectionPatternLink, "com.apple.appkit.pasteboard-detection-pattern.dd.link")
AKS(NSPasteboardDetectionPatternMoneyAmount, "com.apple.appkit.pasteboard-detection-pattern.dd.money")
AKS(NSPasteboardDetectionPatternNumber, "com.apple.appkit.pasteboard-detection-pattern.number")
AKS(NSPasteboardDetectionPatternPhoneNumber, "com.apple.appkit.pasteboard-detection-pattern.dd.phone")
AKS(NSPasteboardDetectionPatternPostalAddress, "com.apple.appkit.pasteboard-detection-pattern.dd.address")
AKS(NSPasteboardDetectionPatternProbableWebSearch, "com.apple.appkit.pasteboard-detection-pattern.probable-web-search")
AKS(NSPasteboardDetectionPatternProbableWebURL, "com.apple.appkit.pasteboard-detection-pattern.probable-web-url")
AKS(NSPasteboardDetectionPatternShipmentTrackingNumber, "com.apple.appkit.pasteboard-detection-pattern.dd.shipment")
AKS(NSPasteboardMetadataTypeContentType, "com.apple.appkit.pasteboard-metadata-type.contenttype")
AKS(NSPlainFileType, "")
AKS(NSPositioningRectBinding, "positioningRect")
AKS(NSRecentSearchesBinding, "recentSearches")
AKS(NSRepresentedFilenameBinding, "representedFilename")
AKS(NSRulerViewUnitCentimeters, "Centimeters")
AKS(NSRulerViewUnitInches, "Inches")
AKS(NSRulerViewUnitPicas, "Picas")
AKS(NSRulerViewUnitPoints, "Points")
AKS(NSSelectedIdentifierBinding, "selectedIdentifier")
AKS(NSSelectedLabelBinding, "selectedLabel")
AKS(NSSelectedObjectsBinding, "selectedObjects")
AKS(NSSelectedValuesBinding, "selectedValues")
AKS(NSSelectsAllWhenSettingContentBindingOption, "NSSelectsAllWhenSettingContent")
AKS(NSSharingServiceNameCloudSharing, "com.apple.share.CloudSharing")
AKS(NSSharingServiceNamePostImageOnFlickr, "com.apple.share.Video.upload-image-Flickr")
AKS(NSSharingServiceNamePostOnFacebook, "com.apple.share.Facebook.post")
AKS(NSSharingServiceNamePostOnLinkedIn, "com.apple.share.LinkedIn.post")
AKS(NSSharingServiceNamePostOnSinaWeibo, "com.apple.share.SinaWeibo.post")
AKS(NSSharingServiceNamePostOnTencentWeibo, "com.apple.share.TencentWeibo.post")
AKS(NSSharingServiceNamePostVideoOnTudou, "com.apple.share.Video.upload-Tudou")
AKS(NSSharingServiceNamePostVideoOnVimeo, "com.apple.share.Video.upload-Vimeo")
AKS(NSSharingServiceNamePostVideoOnYouku, "com.apple.share.Video.upload-Youku")
AKS(NSSharingServiceNameUseAsFacebookProfileImage, "com.apple.share.Facebook.set-profile-image")
AKS(NSSharingServiceNameUseAsLinkedInProfileImage, "com.apple.share.LinkedIn.set-profile-image")
AKS(NSSharingServiceNameUseAsTwitterProfileImage, "com.apple.share.Twitter.set-profile-image")
AKS(NSShellCommandFileType, "NXShellCommandFileType")
AKS(NSSoundPboardType, "NSSoundPboardType")
AKS(NSSpeechCommandPrefix, "Prefix")
AKS(NSSpeechCommandSuffix, "Suffix")
AKS(NSSpeechDictionaryAbbreviations, "Abbreviations")
AKS(NSSpeechDictionaryEntryPhonemes, "Phonemes")
AKS(NSSpeechDictionaryEntrySpelling, "Spelling")
AKS(NSSpeechDictionaryLocaleIdentifier, "LocaleIdentifier")
AKS(NSSpeechDictionaryModificationDate, "ModificationDate")
AKS(NSSpeechDictionaryPronunciations, "Pronunciations")
AKS(NSSpeechErrorCount, "Count")
AKS(NSSpeechErrorNewestCharacterOffset, "NewestCharacterOffset")
AKS(NSSpeechErrorNewestCode, "NewestCode")
AKS(NSSpeechErrorOldestCharacterOffset, "OldestCharacterOffset")
AKS(NSSpeechErrorOldestCode, "OldestCode")
AKS(NSSpeechPhonemeInfoExample, "Example")
AKS(NSSpeechPhonemeInfoHiliteEnd, "HiliteEnd")
AKS(NSSpeechPhonemeInfoHiliteStart, "HiliteStart")
AKS(NSSpeechPhonemeInfoOpcode, "Opcode")
AKS(NSSpeechPhonemeInfoSymbol, "Symbol")
AKS(NSSpeechSynthesizerInfoIdentifier, "Identifier")
AKS(NSSpeechSynthesizerInfoVersion, "Version")
AKS(NSTextCheckingAutomaticCapitalizationEnabledKey, "AutomaticCapitalizationEnabled")
AKS(NSTextCheckingWaitForAllGrammarCheckingResultsKey, "WaitForAllGrammarCheckingResults")
AKS(NSTextContentTypeAddressCity, "address-level2")
AKS(NSTextContentTypeAddressCityAndState, "address-level1+2")
AKS(NSTextContentTypeAddressState, "address-level1")
AKS(NSTextContentTypeBirthdate, "bday")
AKS(NSTextContentTypeBirthdateDay, "bday-day")
AKS(NSTextContentTypeBirthdateMonth, "bday-month")
AKS(NSTextContentTypeBirthdateYear, "bday-year")
AKS(NSTextContentTypeCountryName, "country-name")
AKS(NSTextContentTypeCreditCardExpiration, "cc-exp")
AKS(NSTextContentTypeCreditCardExpirationMonth, "cc-exp-month")
AKS(NSTextContentTypeCreditCardExpirationYear, "cc-exp-year")
AKS(NSTextContentTypeCreditCardFamilyName, "cc-family-name")
AKS(NSTextContentTypeCreditCardGivenName, "cc-given-name")
AKS(NSTextContentTypeCreditCardMiddleName, "cc-additional-name")
AKS(NSTextContentTypeCreditCardName, "cc-name")
AKS(NSTextContentTypeCreditCardNumber, "cc-number")
AKS(NSTextContentTypeCreditCardSecurityCode, "cc-csc")
AKS(NSTextContentTypeCreditCardType, "cc-type")
AKS(NSTextContentTypeDateTime, "date-time")
AKS(NSTextContentTypeEmailAddress, "email")
AKS(NSTextContentTypeFamilyName, "family-name")
AKS(NSTextContentTypeFlightNumber, "flight-number")
AKS(NSTextContentTypeFullStreetAddress, "street-address")
AKS(NSTextContentTypeGivenName, "given-name")
AKS(NSTextContentTypeJobTitle, "organization-title")
AKS(NSTextContentTypeLocation, "location")
AKS(NSTextContentTypeMiddleName, "additional-name")
AKS(NSTextContentTypeName, "name")
AKS(NSTextContentTypeNamePrefix, "honorific-prefix")
AKS(NSTextContentTypeNameSuffix, "honorific-suffix")
AKS(NSTextContentTypeNewPassword, "new-password")
AKS(NSTextContentTypeNickname, "nickname")
AKS(NSTextContentTypeOrganizationName, "organization")
AKS(NSTextContentTypePostalCode, "postal-code")
AKS(NSTextContentTypeShipmentTrackingNumber, "shipment-tracking-number")
AKS(NSTextContentTypeStreetAddressLine1, "address-line1")
AKS(NSTextContentTypeStreetAddressLine2, "address-line2")
AKS(NSTextContentTypeSublocality, "address-level3")
AKS(NSTextContentTypeTelephoneNumber, "tel")
AKS(NSToolbarItemKey, "item")
AKS(NSToolbarNewIndexKey, "newIndex")
AKS(NSTransparentBinding, "transparent")
AKS(NSUsesScreenFontsDocumentAttribute, "UsesScreenFonts")
AKS(NSValuePathBinding, "valuePath")
AKS(NSValueURLBinding, "valueURL")
AKS(NSVoiceGenderNeutral, "VoiceGenderNeutral")
AKS(NSWarningValueBinding, "warningValue")
AKS(NSWidthBinding, "width")
AKS(NSWorkspaceCompressOperation, "compress")
AKS(NSWorkspaceCopyOperation, "copy")
AKS(NSWorkspaceDecompressOperation, "decompress")
AKS(NSWorkspaceDecryptOperation, "decrypt")
AKS(NSWorkspaceDesktopImageFillColorKey, "NSWorkspaceDesktopImageFillColorKey")
AKS(NSWorkspaceDestroyOperation, "destroy")
AKS(NSWorkspaceDuplicateOperation, "duplicate")
AKS(NSWorkspaceEncryptOperation, "encrypt")
AKS(NSWorkspaceLaunchConfigurationArchitecture, "NSWorkspaceLaunchConfigurationArchitecture")
AKS(NSWorkspaceLinkOperation, "link")
AKS(NSWorkspaceMoveOperation, "move")

/* ---- privadas que o AppKit exporta (mesmo valor do macOS; alguns frameworks e plug-ins as usam por nome) */
AKS(IBAppleScriptFramework, "IBAppleScriptFramework")
AKS(IBCarbonFramework, "IBCarbonFramework")
AKS(IBCocoaFramework, "IBCocoaFramework")
AKS(IBSwingFramework, "IBSwingFramework")
AKS(NSAccessibilityAllObjectsAreAccessibilityElementsAttribute, "AXAllObjectsAreAccessibilityElements")
AKS(NSAccessibilityAnimationOccurred, "AXAnimationOccurredNotification")
AKS(NSAccessibilityAnimationTypeDownloadCompleted, "AXAnimationTypeDownloadCompleted")
AKS(NSAccessibilityAnimationTypeDownloadStarted, "AXAnimationTypeDownloadStarted")
AKS(NSAccessibilityAnimationTypeKey, "AXAnimationTypeKey")
AKS(NSAccessibilityAnimationTypeShake, "AXAnimationTypeShake")
AKS(NSAccessibilityApplicationAccentColorAttribute, "AXApplicationAccentColor")
AKS(NSAccessibilityAssistiveTechnologyFocusedElementAttribute, "AXAssistiveTechnologyFocusedElement")
AKS(NSAccessibilityAssistiveTechnologyFullKeyboardAccessIdentifier, "NSAccessibilityAssistiveTechnologyFullKeyboardAccessIdentifier")
AKS(NSAccessibilityAssistiveTechnologyKey, "NSAccessibilityAssistiveTechnologyKey")
AKS(NSAccessibilityAssistiveTechnologySwitchControlIdentifier, "NSAccessibilityAssistiveTechnologySwitchControlIdentifier")
AKS(NSAccessibilityAssistiveTechnologyVoiceOverIdentifier, "NSAccessibilityAssistiveTechnologyVoiceOverIdentifier")
AKS(NSAccessibilityAttributedUserInputLabelsAttribute, "AXAttributedUserInputLabels")
AKS(NSAccessibilityAttributedValueForStringAttributeParameterizedAttribute, "AXAttributedValueForStringAttribute")
AKS(NSAccessibilityAuditIssueBackgroundColorKey, "AXAuditIssueBackgroundColor")
AKS(NSAccessibilityAuditIssueElementKey, "AXAuditIssueElementKey")
AKS(NSAccessibilityAuditIssueElementRectKey, "AXAuditIssueElementRectKey")
AKS(NSAccessibilityAuditIssueFontSizeKey, "AXAuditIssueFontSize")
AKS(NSAccessibilityAuditIssueForegroundColorKey, "AXAuditIssueForegroundColor")
AKS(NSAccessibilityAuditIssueIdentifierKey, "AXAuditIssueIdentifier")
AKS(NSAccessibilityAuditIssueTypeKey, "AXAuditIssueTypeKey")
AKS(NSAccessibilityAuditIssuesAttribute, "AXAuditIssues")
AKS(NSAccessibilityAutocorrectionOccurred, "AXAutocorrectionOccurred")
AKS(NSAccessibilityBrailleMapAttribute, "AXBrailleMap")
AKS(NSAccessibilityBrailleRendererElementFrameAttribute, "AXBrailleRendererElementFrame")
AKS(NSAccessibilityCancelDragAction, "AXCancelDragOperation")
AKS(NSAccessibilityChartDescriptorAttribute, "AXAudiograph")
AKS(NSAccessibilityContainerIdentifier, "AXContainer")
AKS(NSAccessibilityContainerTypeAttribute, "AXContainerType")
AKS(NSAccessibilityContentIdentifier, "AXContent")
AKS(NSAccessibilityContentNavigatorIdentifier, "AXContentNavigator")
AKS(NSAccessibilityContentSiblingAboveAttribute, "AXContentSiblingAbove")
AKS(NSAccessibilityContentSiblingBelowAttribute, "AXContentSiblingBelow")
AKS(NSAccessibilityContentSizeAttribute, "AXContentSize")
AKS(NSAccessibilityCustomChoosersAttribute, "AXCustomChoosers")
AKS(NSAccessibilityCustomContentAttribute, "AXCustomContent")
AKS(NSAccessibilityDidEnterVersionBrowser, "AXVersionBrowserEntered")
AKS(NSAccessibilityDidExitVersionBrowser, "AXVersionBrowserExited")
AKS(NSAccessibilityEnhancedUserInterfaceAttribute, "AXEnhancedUserInterface")
AKS(NSAccessibilityEventProcessedNotification, "AXEventProcessed")
AKS(NSAccessibilityEventSourceProcessIDKey, "AXEventSourceProcessIDKey")
AKS(NSAccessibilityEventSourceStateIDKey, "AXEventSourceStateID")
AKS(NSAccessibilityEventSourceUserDataKey, "AXEventSourceUserDataKey")
AKS(NSAccessibilityEventTimestampKey, "AXEventTimestampKey")
AKS(NSAccessibilityFirstContentSiblingAttribute, "AXFirstContentSibling")
AKS(NSAccessibilityFocusRingActionHide, "Hide")
AKS(NSAccessibilityFocusRingActionKey, "Action")
AKS(NSAccessibilityFocusRingActionMove, "Move")
AKS(NSAccessibilityFocusRingElementKey, "Element")
AKS(NSAccessibilityFocusRingManipulationParameterizedAttribute, "AXFocusRingManipulation")
AKS(NSAccessibilityFocusedElementKey, "NSAccessibilityFocusedElementKey")
AKS(NSAccessibilityFocusedTabChangedNotification, "AXFocusedTabChanged")
AKS(NSAccessibilityFullKeyboardAccessCursorChangedNotification, "AXFullKeyboardAccessCursorChanged")
AKS(NSAccessibilityFullScreenAttribute, "AXFullScreen")
AKS(NSAccessibilityFunctionRowColorPickerSliderSubrole, "AXFunctionRowColorPickerSlider")
AKS(NSAccessibilityFunctionRowTopLevelElementRole, "AXFunctionRowTopLevelElement")
AKS(NSAccessibilityFunctionRowTopLevelElementsAttribute, "AXFunctionRowTopLevelElements")
AKS(NSAccessibilityHeaderForColumnIndexParameterizedAttribute, "AXHeaderForColumnIndex")
AKS(NSAccessibilityHeaderForRowIndexParameterizedAttribute, "AXHeaderForRowIndex")
AKS(NSAccessibilityHeaderGroupAttribute, "AXHeaderGroup")
AKS(NSAccessibilityHighlightColorKey, "AXHighlightColor")
AKS(NSAccessibilityHighlightElementKey, "AXHighlightElement")
AKS(NSAccessibilityHighlightParsingTypeKey, "AXHighlightParsingType")
AKS(NSAccessibilityHighlightRangeKey, "AXHighlightRange")
AKS(NSAccessibilityHighlightStyleKey, "AXHighlightStyle")
AKS(NSAccessibilityHighlightTextRangesParameterizedAttribute, "AXHighlightTextRanges")
AKS(NSAccessibilityHorizontialUnitDescriptionAttribute, "AXHorizontalUnitDescription")
AKS(NSAccessibilityHorizontialUnitsAttribute, "AXHorizontalUnits")
AKS(NSAccessibilityImageDataAttribute, "AXImageData")
AKS(NSAccessibilityIndexForChildUIElementInNavigationOrderParameterizedAttribute, "AXIndexForChildUIElementInNavigationOrder")
AKS(NSAccessibilityIndexForChildUIElementParameterizedAttribute, "AXIndexForChildUIElement")
AKS(NSAccessibilityIsAccessibilityElementAttribute, "AXIsElement")
AKS(NSAccessibilityLastContentSiblingAttribute, "AXLastContentSibling")
AKS(NSAccessibilityLoadSearchResultParameterizedAttribute, "AXLoadSearchResult")
AKS(NSAccessibilityMainThreadIdleNotification, "AXMainThreadIdle")
AKS(NSAccessibilityMainThreadIdleUntilKey, "AXMainThreadIdleUntilKey")
AKS(NSAccessibilityMimicNativeViewAttribute, "AXMimicNativeView")
AKS(NSAccessibilityNaturalLanguageTextAttribute, "AXNaturalLanguage")
AKS(NSAccessibilityNextContentSiblingAttribute, "AXNextContentSibling")
AKS(NSAccessibilityOpenAction, "AXOpen")
AKS(NSAccessibilityParagraphStyleTextAttribute, "AXParagraphStyle")
AKS(NSAccessibilityPasscodeBoxSubrole, "AXPasscodeBox")
AKS(NSAccessibilityPreferredLanguageAttribute, "AXPreferredLanguage")
AKS(NSAccessibilityPreviousContentSiblingAttribute, "AXPreviousContentSibling")
AKS(NSAccessibilityRemoteApplicationElementsAddedNotification, "AXRemoteApplicationElementsAdded")
AKS(NSAccessibilityRemoteApplicationElementsKey, "AXRemoteApplicationElementsKey")
AKS(NSAccessibilityRemoteApplicationElementsRemovedNotification, "AXRemoteApplicationElementsRemoved")
AKS(NSAccessibilityReplaceRangeWithTextParameterizedAttribute, "AXReplaceRangeWithText")
AKS(NSAccessibilityReplacementRangeKey, "AXReplacementRange")
AKS(NSAccessibilityReplacementStringTextAttribute, "AXReplacementString")
AKS(NSAccessibilityReplacementTextKey, "AXReplacementText")
AKS(NSAccessibilityScreenChangedKey, "AXScreenChanged")
AKS(NSAccessibilityScrollDownByPageAction, "AXScrollDownByPage")
AKS(NSAccessibilityScrollLeftByPageAction, "AXScrollLeftByPage")
AKS(NSAccessibilityScrollRightByPageAction, "AXScrollRightByPage")
AKS(NSAccessibilityScrollToShowDescendantParameterizedAttributeAction, "AXScrollToShowDescendant")
AKS(NSAccessibilityScrollUpByPageAction, "AXScrollUpByPage")
AKS(NSAccessibilityScrubberItemRole, "AXScrubberItem")
AKS(NSAccessibilityScrubberRole, "AXScrubber")
AKS(NSAccessibilitySearchIdentifier, "AXSearch")
AKS(NSAccessibilitySectionDescriptionKey, "SectionDescription")
AKS(NSAccessibilitySectionObjectKey, "SectionObject")
AKS(NSAccessibilitySectionUniqueIDKey, "SectionUniqueID")
AKS(NSAccessibilitySectionsAttribute, "AXSections")
AKS(NSAccessibilitySegmentSubrole, "AXSegment")
AKS(NSAccessibilitySharedTextElementForIndexParameterizedAttribute, "AXSharedTextElementForIndex")
AKS(NSAccessibilitySupportsEventProcessedNotificationAttribute, "AXSupportsEventProcessedAttribute")
AKS(NSAccessibilitySupportsMainThreadIdleNotificationAttribute, "AXSupportsMainThreadIdleNotification")
AKS(NSAccessibilityTableCellTextAttribute, "AXTextTableCell")
AKS(NSAccessibilityTableCellTextAttributeColKey, "AXCol")
AKS(NSAccessibilityTableCellTextAttributeColSpanSpanKey, "AXColSpan")
AKS(NSAccessibilityTableCellTextAttributeRowKey, "AXRow")
AKS(NSAccessibilityTableCellTextAttributeRowSpanKey, "AXRowSpan")
AKS(NSAccessibilityTableTextAttribute, "AXTextTable")
AKS(NSAccessibilityTextAlignmentKey, "AXTextAlignment")
AKS(NSAccessibilityTextCompletedPrefixAttribute, "AXTextCompletedPrefix")
AKS(NSAccessibilityToolbarConfigSubrole, "AXToolbarConfig")
AKS(NSAccessibilityToolbarIdentifier, "AXToolbar")
AKS(NSAccessibilityTopLevelNavigatorIdentifier, "AXTopLevelNavigator")
AKS(NSAccessibilityUIElementsForRole, "AXUIElementsForRole")
AKS(NSAccessibilityUnignoredChildrenAttribute, "AXUnignoredChildren")
AKS(NSAccessibilityUnignoredParentAttribute, "AXUnignoredParent")
AKS(NSAccessibilityUserInputLabelsAttribute, "AXUserInputLabels")
AKS(NSAccessibilityVisualTextAlignmentKey, "AXVisualTextAlignment")
AKS(NSAppearanceNameAccessibilityAqua, "NSAppearanceNameAccessibilityAqua")
AKS(NSAppearanceNameAccessibilityDarkAqua, "NSAppearanceNameAccessibilityDarkAqua")
AKS(NSAppearanceNameAccessibilityHighContrastMediumLight, "NSAppearanceNameAccessibilityMediumLight")
AKS(NSAppearanceNameAccessibilityHighContrastSystem, "NSAppearanceNameAccessibilitySystem")
AKS(NSAppearanceNameAccessibilityMediumLight, "NSAppearanceNameAccessibilityMediumLight")
AKS(NSAppearanceNameAccessibilitySystem, "NSAppearanceNameAccessibilitySystem")
AKS(NSAppearanceNameAccessibilityVibrantDark, "NSAppearanceNameAccessibilityVibrantDark")
AKS(NSAppearanceNameAccessibilityVibrantLight, "NSAppearanceNameAccessibilityVibrantLight")
AKS(NSAppearanceNameControlStrip, "NSAppearanceNameControlStrip")
AKS(NSAppearanceNameFunctionRow, "NSAppearanceNameFunctionRow")
AKS(NSAppearanceNameMediumLight, "NSAppearanceNameMediumLight")
AKS(NSAppearanceNameSystem, "NSAppearanceNameSystem")
AKS(NSAppearanceNameTouchBar, "NSAppearanceNameFunctionRow")
AKS(NSAppearanceTextEffectsAttributeName, "NSTextEffect")
AKS(NSAppleAquaColorVariantChangedNotification, "AppleAquaColorVariantChanged")
AKS(NSAppleGradientValuesChangedNotification, "AppleGradientValuesChangedNotification")
AKS(NSAppleMenuName, "NSAppleMenu")
AKS(NSAppleMenuSubmenuName, "NSAppleMenuSubmenu")
AKS(NSAppleNoRedisplayAppearancePreferenceChanged, "AppleNoRedisplayAppearancePreferenceChanged")
AKS(NSApplicationDidChangeAccessibilityEnhancedUserInterfaceNotification, "NSApplicationDidChangeAccessibilityEnhancedUserInterfaceNotification")
AKS(NSApplicationDidChangeFocusedUIElementNotification, "NSApplicationDidChangeFocusedUIElementNotification")
AKS(NSApplicationDidChangeSafeVisibleFrameNotification, "NSApplicationDidChangeSafeVisibleFrameNotification")
AKS(NSApplicationDockDidRestartNotification, "NSApplicationDockDidRestartNotification")
AKS(NSApplicationPreferredContentSizeCategoryDidChangeNotification, "NSApplicationPreferredContentSizeCategoryDidChangeNotification")
AKS(NSApplicationPreferredContentSizeCategoryKey, "NSApplicationPreferredContentSizeCategoryKey")
AKS(NSApplicationTestingNotificationTestNameKey, "testName")
AKS(NSApplicationTestingNotificationTestResultsKey, "testResults")
AKS(NSApplicationTestingStartIsStrictKey, "NSApplicationTestStartIsStrict")
AKS(NSApplicationTestingTestFinishedNotification, "NSApplicationTestingTestFinishedNotification")
AKS(NSAutomaticFocusRingChangedNotification, "NSAutomaticFocusRingChanged")
AKS(NSBridgedTextCheckingReplacedStringsKey, "ReplacedStrings")
AKS(NSBridgedTextCheckingTextCorrectionsKey, "TextCorrections")
AKS(NSBridgedTextCheckingUnderlineRangesKey, "UnderlineRanges")
AKS(NSCampoLightweightUIClientIsEditableKey, "NSCampoLightweightUIClientIsEditableKey")
AKS(NSCampoLightweightUIInitialModeKey, "NSCampoLightweightUIInitialModeKey")
AKS(NSCampoLightweightUIOffsetKey, "NSCampoLightweightUIOffsetKey")
AKS(NSCampoLightweightUIPlacementKey, "NSCampoLightweightUIPlacementKey")
AKS(NSCampoLightweightUISelectedTextKey, "NSCampoLightweightUISelectedTextKey")
AKS(NSClickNotification, "NSClickNotification")
AKS(NSCollectionElementKindInterSectionGapIndicator, "NSCollectionElementKindInterSectionGapIndicator")
AKS(NSCollectionElementKindSelectionRectIndicator, "NSCollectionElementKindSelectionRectIndicator")
AKS(NSColorLocalPreferencesChangedNotification, "NSColorLocalPreferencesChangedNotification")
AKS(NSContentSizeCategoryAccessibilityLarge, "UICTContentSizeCategoryAccessibilityL")
AKS(NSContentSizeCategoryAccessibilityMedium, "UICTContentSizeCategoryAccessibilityM")
AKS(NSContentSizeCategoryAccessibilityXLarge, "UICTContentSizeCategoryAccessibilityXL")
AKS(NSContentSizeCategoryAccessibilityXXLarge, "UICTContentSizeCategoryAccessibilityXXL")
AKS(NSContentSizeCategoryAccessibilityXXXLarge, "UICTContentSizeCategoryAccessibilityXXXL")
AKS(NSContentSizeCategoryDefault, "UICTContentSizeCategoryL")
AKS(NSContentSizeCategoryLarge, "UICTContentSizeCategoryL")
AKS(NSContentSizeCategoryMedium, "UICTContentSizeCategoryM")
AKS(NSContentSizeCategorySmall, "UICTContentSizeCategoryS")
AKS(NSContentSizeCategoryXLarge, "UICTContentSizeCategoryXL")
AKS(NSContentSizeCategoryXSmall, "UICTContentSizeCategoryXS")
AKS(NSContentSizeCategoryXXLarge, "UICTContentSizeCategoryXXL")
AKS(NSContentSizeCategoryXXXLarge, "UICTContentSizeCategoryXXXL")
AKS(NSContextHelpFilename, "Help.plist")
AKS(NSControlDidCancelContinuousTrackingNotification, "NSControlDidCancelContinuousTrackingNotification")
AKS(NSControlDidEndContinuousTrackingNotification, "NSControlDidEndContinuousTrackingNotification")
AKS(NSControlWillBeginContinuousTrackingNotification, "NSControlWillBeginContinuousTrackingNotification")
AKS(NSDockTileMiniViewDidHideNotification, "NSDockTileMiniViewDidHideNotification")
AKS(NSDockTileMiniViewDidShowNotification, "NSDockTileMiniViewDidShowNotification")
AKS(NSDragCancelLimitDefault, "NSDragCancelLimit")
AKS(NSEmbossmentEffectKey, "NSEmbossmentEffect")
AKS(NSExtensionAvailableExtensions, "NSExtensionAvailableExtensions")
AKS(NSExtensionAvailableExtensionsChangedNotification, "NSExtensionAvailableExtensionChangedNotification")
AKS(NSFilePromiseItemAlternateFileTypeKey, "com.apple.pastetype")
AKS(NSFlowLayoutCommonRowHorizontalAlignmentKey, "UIFlowLayoutCommonRowHorizontalAlignmentKey")
AKS(NSFlowLayoutLastRowHorizontalAlignmentKey, "UIFlowLayoutLastRowHorizontalAlignmentKey")
AKS(NSFlowLayoutRowVerticalAlignmentKey, "UIFlowLayoutRowVerticalAlignmentKey")
AKS(NSFocusReceivedNotification, "NSFocusReceivedNotification")
AKS(NSFontMenuName, "NSFontMenu")
AKS(NSFullScreenModeAspectRatio, "NSFullScreenModeAspectRatio")
AKS(NSFullScreenModeBackgroundColor, "NSFullScreenModeBackgroundColor")
AKS(NSGlassEffectDiffusionDidChangeNotification, "NSGlassEffectDiffusionDidChangeNotification")
AKS(NSGlowEffectKey, "NSGlowEffect")
AKS(NSGraphicsRunLoopMode, "NSGraphicsRunLoopMode")
AKS(NSHelpManagerSystemBook, "com.apple.machelp")
AKS(NSHelpRTFDKey, "NSHelpRTFDContents")
AKS(NSHelpRTFKey, "NSHelpRTFContents")
AKS(NSHelpVersionKey, "NSHelpVersion")
AKS(NSHelpVersionValue, "4.0")
AKS(NSHilitedNotification, "NSHilitedNotification")
AKS(NSIdleNotification, "NSIdleNotification")
AKS(NSImageAlternateCriterionFont, "NSImageHintSymbolFont")
AKS(NSImageAlternateCriterionSymbolScale, "NSImageHintSymbolScale")
AKS(NSImageHintSymbolFont, "NSImageHintSymbolFont")
AKS(NSImageHintSymbolNamedColorOverrides, "NSImageHintSymbolNamedColorOverrides")
AKS(NSImageHintSymbolScale, "NSImageHintSymbolScale")
AKS(NSImageNameAddBookmarkTemplate, "NSAddBookmarkTemplate")
AKS(NSImageNameAlarmTemplate, "NSAlarmTemplate")
AKS(NSImageNameAscendingSortIndicator, "NSAscendingSortIndicator")
AKS(NSImageNameAudioInputTemplate, "NSAudioInputTemplate")
AKS(NSImageNameAudioOutputMuteTemplate, "NSAudioOutputMuteTemplate")
AKS(NSImageNameAudioOutputVolumeHighTemplate, "NSAudioOutputVolumeHighTemplate")
AKS(NSImageNameAudioOutputVolumeLowTemplate, "NSAudioOutputVolumeLowTemplate")
AKS(NSImageNameAudioOutputVolumeMedTemplate, "NSAudioOutputVolumeMedTemplate")
AKS(NSImageNameAudioOutputVolumeOffTemplate, "NSAudioOutputVolumeOffTemplate")
AKS(NSImageNameDescendingSortIndicator, "NSDescendingSortIndicator")
AKS(NSImageNameDropDownIndicatorTemplate, "NSDropDownIndicatorTemplate")
AKS(NSImageNameFastForwardTemplate, "NSFastForwardTemplate")
AKS(NSImageNameGalleryViewTemplate, "NSGalleryViewTemplate")
AKS(NSImageNameLegacyScrollerCorner, "NSLegacyScrollerCorner")
AKS(NSImageNameLegacyScrollerCornerSmall, "NSLegacyScrollerCornerSmall")
AKS(NSImageNameMarkupTemplate, "NSMarkupTemplate")
AKS(NSImageNameMoveSpliterDownTemplate, "NSMoveSpliterDownTemplate")
AKS(NSImageNameMoveSplitterLeftTemplate, "NSMoveSplitterLeftTemplate")
AKS(NSImageNameMoveSplitterRightTemplate, "NSMoveSplitterRightTemplate")
AKS(NSImageNameMoveSplitterUpTemplate, "NSMoveSplitterUpTemplate")
AKS(NSImageNamePauseTemplate, "NSPauseTemplate")
AKS(NSImageNamePlayTemplate, "NSPlayTemplate")
AKS(NSImageNamePrintTemplate, "NSPrintTemplate")
AKS(NSImageNamePrivateArrowNextTemplate, "NSPrivateArrowNextTemplate")
AKS(NSImageNamePrivateArrowPreviousTemplate, "NSPrivateArrowPreviousTemplate")
AKS(NSImageNamePrivateChaptersTemplate, "NSPrivateChaptersTemplate")
AKS(NSImageNameRecordStartTemplate, "NSRecordStartTemplate")
AKS(NSImageNameRecordStopTemplate, "NSRecordStopTemplate")
AKS(NSImageNameRewindTemplate, "NSRewindTemplate")
AKS(NSImageNameScriptTemplate, "NSScriptTemplate")
AKS(NSImageNameSecurity, "NSSecurity")
AKS(NSImageNameSidebarTemplate, "NSSidebarTemplate")
AKS(NSImageNameSkipAhead15SecondsTemplate, "NSSkipAhead15SecondsTemplate")
AKS(NSImageNameSkipAhead30SecondsTemplate, "NSSkipAhead30SecondsTemplate")
AKS(NSImageNameSkipAheadTemplate, "NSSkipAheadTemplate")
AKS(NSImageNameSkipBack15SecondsTemplate, "NSSkipBack15SecondsTemplate")
AKS(NSImageNameSkipBack30SecondsTemplate, "NSSkipBack30SecondsTemplate")
AKS(NSImageNameSkipBackTemplate, "NSSkipBackTemplate")
AKS(NSImageNameSkipToEndTemplate, "NSSkipToEndTemplate")
AKS(NSImageNameSkipToStartTemplate, "NSSkipToStartTemplate")
AKS(NSImageNameStatusAvailableFlat, "NSStatusAvailableFlat")
AKS(NSImageNameStatusAway, "NSStatusAway")
AKS(NSImageNameStatusIdle, "NSStatusIdle")
AKS(NSImageNameStatusNoneFlat, "NSStatusNoneFlat")
AKS(NSImageNameStatusOffline, "NSStatusOffline")
AKS(NSImageNameStatusPartiallyAvailableFlat, "NSStatusPartiallyAvailableFlat")
AKS(NSImageNameStatusUnavailableFlat, "NSStatusUnavailableFlat")
AKS(NSImageNameStatusUnknown, "NSStatusUnknown")
AKS(NSImageNameSynchronize, "NSSynchronize")
AKS(NSImageNameTextBoldTemplate, "NSTextBoldTemplate")
AKS(NSImageNameTextCenterAlignMiniTemplate, "NSTextCenterAlignMiniTemplate")
AKS(NSImageNameTextCenterAlignSmallTemplate, "NSTextCenterAlignSmallTemplate")
AKS(NSImageNameTextCenterAlignTemplate, "NSTextCenterAlignTemplate")
AKS(NSImageNameTextItalicTemplate, "NSTextItalicTemplate")
AKS(NSImageNameTextJustifiedAlignMiniTemplate, "NSTextJustifiedAlignMiniTemplate")
AKS(NSImageNameTextJustifiedAlignSmallTemplate, "NSTextJustifiedAlignSmallTemplate")
AKS(NSImageNameTextJustifiedAlignTemplate, "NSTextJustifiedAlignTemplate")
AKS(NSImageNameTextLeftAlignMiniTemplate, "NSTextLeftAlignMiniTemplate")
AKS(NSImageNameTextLeftAlignSmallTemplate, "NSTextLeftAlignSmallTemplate")
AKS(NSImageNameTextLeftAlignTemplate, "NSTextLeftAlignTemplate")
AKS(NSImageNameTextListMiniTemplate, "NSTextListMiniTemplate")
AKS(NSImageNameTextListSmallTemplate, "NSTextListSmallTemplate")
AKS(NSImageNameTextListTemplate, "NSTextListTemplate")
AKS(NSImageNameTextRightAlignMiniTemplate, "NSTextRightAlignMiniTemplate")
AKS(NSImageNameTextRightAlignSmallTemplate, "NSTextRightAlignSmallTemplate")
AKS(NSImageNameTextRightAlignTemplate, "NSTextRightAlignTemplate")
AKS(NSImageNameTextUnderlineTemplate, "NSTextUnderlineTemplate")
AKS(NSImageNameToolbarArrangeByTemplate, "NSToolbarArrangeByTemplate")
AKS(NSImageNameToolbarAudioInputTemplate, "NSToolbarAudioInputTemplate")
AKS(NSImageNameToolbarBookmarks, "NSToolbarBookmarks")
AKS(NSImageNameToolbarCameraTemplate, "NSStillCameraTemplate")
AKS(NSImageNameToolbarComposeTemplate, "NSToolbarComposeTemplate")
AKS(NSImageNameToolbarDeleteTemplate, "NSToolbarDeleteTemplate")
AKS(NSImageNameToolbarEmojiPickerTemplate, "NSTextEmojiPickerTemplate")
AKS(NSImageNameToolbarFolderCopyToTemplate, "NSToolbarFolderCopyToTemplate")
AKS(NSImageNameToolbarFolderMoveToTemplate, "NSToolbarFolderMoveToTemplate")
AKS(NSImageNameToolbarFolderTemplate, "NSToolbarFolderTemplate")
AKS(NSImageNameToolbarHistoryTemplate, "NSToolbarHistoryTemplate")
AKS(NSImageNameToolbarMailTemplate, "NSToolbarMailTemplate")
AKS(NSImageNameToolbarMediaBrowserTemplate, "NSMediaBrowserIconTemplate")
AKS(NSImageNameToolbarMoreTemplate, "NSToolbarMoreTemplate")
AKS(NSImageNameToolbarNewFolderTemplate, "NSToolbarNewFolderTemplate")
AKS(NSImageNameToolbarReplyTemplate, "NSToolbarReplyTemplate")
AKS(NSImageNameToolbarRotateLeftTemplate, "NSToolbarRotateLeftTemplate")
AKS(NSImageNameToolbarRotateRightTemplate, "NSToolbarRotateRightTemplate")
AKS(NSImageNameToolbarSafariTemplate, "NSToolbarSafariTemplate")
AKS(NSImageNameToolbarSearchTemplate, "NSSearchMagGlassTemplate")
AKS(NSImageNameToolbarTagIconTemplate, "NSToolbarTagIconTemplate")
AKS(NSImageNameToolbarTextBoxTemplate, "NSToolbarTextBoxTemplate")
AKS(NSImageNameToolbarUserAddTemplate, "NSToolbarUserAddTemplate")
AKS(NSImageNameToolbarUserGroupTemplate, "NSToolbarUserGroupTemplate")
AKS(NSImageNameToolbarUserTemplate, "NSToolbarUserTemplate")
AKS(NSImageNameTouchBarAddTabTemplate, "NSTouchBarAddTabTemplate")
AKS(NSImageNameTouchBarAirDropTemplate, "NSTouchBarAirDropTemplate")
AKS(NSImageNameTouchBarAirPlayTemplate, "NSTouchBarAirPlayTemplate")
AKS(NSImageNameTouchBarAllMyFilesTemplate, "NSTouchBarAllMyFilesTemplate")
AKS(NSImageNameTouchBarApplicationsFolderTemplate, "NSTouchBarApplicationsFolderTemplate")
AKS(NSImageNameTouchBarAudioOutputMuteOffTemplate, "NSTouchBarAudioOutputMuteOffTemplate")
AKS(NSImageNameTouchBarAudioOutputMuteOnTemplate, "NSTouchBarAudioOutputMuteOnTemplate")
AKS(NSImageNameTouchBarAudioOutputVolumeMedTemplate, "NSTouchBarAudioOutputVolumeMedTemplate")
AKS(NSImageNameTouchBarAutoFillTemplate, "NSTouchBarAutoFillTemplate")
AKS(NSImageNameTouchBarCircleAddTemplate, "NSTouchBarCircleAddTemplate")
AKS(NSImageNameTouchBarCloseTemplate, "NSTouchBarCloseTemplate")
AKS(NSImageNameTouchBarColumnViewTemplate, "NSTouchBarColumnViewTemplate")
AKS(NSImageNameTouchBarControlStripDashboardTemplate, "NSTouchBarControlStripDashboardTemplate")
AKS(NSImageNameTouchBarControlStripDictationTemplate, "NSTouchBarControlStripDictationTemplate")
AKS(NSImageNameTouchBarControlStripDisplayBrightnessDownTemplate, "NSTouchBarControlStripDisplayBrightnessDownTemplate")
AKS(NSImageNameTouchBarControlStripDisplayBrightnessUpTemplate, "NSTouchBarControlStripDisplayBrightnessUpTemplate")
AKS(NSImageNameTouchBarControlStripDoNotDisturbTemplate, "NSTouchBarControlStripDoNotDisturbTemplate")
AKS(NSImageNameTouchBarControlStripKeyboardBacklightDownTemplate, "NSTouchBarControlStripKeyboardBacklightDownTemplate")
AKS(NSImageNameTouchBarControlStripKeyboardBacklightUpTemplate, "NSTouchBarControlStripKeyboardBacklightUpTemplate")
AKS(NSImageNameTouchBarControlStripLaunchpadTemplate, "NSTouchBarControlStripLaunchpadTemplate")
AKS(NSImageNameTouchBarControlStripLockScreenTemplate, "NSTouchBarControlStripLockScreenTemplate")
AKS(NSImageNameTouchBarControlStripMissionControlTemplate, "NSTouchBarControlStripMissionControlTemplate")
AKS(NSImageNameTouchBarControlStripNightShiftTemplate, "NSTouchBarControlStripNightShiftTemplate")
AKS(NSImageNameTouchBarControlStripNotificationCenterTemplate, "NSTouchBarControlStripNotificationCenterTemplate")
AKS(NSImageNameTouchBarControlStripQuickActionsTemplate, "NSTouchBarControlStripUserActionsTemplate")
AKS(NSImageNameTouchBarControlStripScreenSaverTemplate, "NSTouchBarControlStripScreenSaverTemplate")
AKS(NSImageNameTouchBarControlStripScreenshotTemplate, "NSTouchBarControlStripScreenshotTemplate")
AKS(NSImageNameTouchBarControlStripShowDesktopTemplate, "NSTouchBarControlStripShowDesktopTemplate")
AKS(NSImageNameTouchBarControlStripSiri, "NSTouchBarControlStripSiri")
AKS(NSImageNameTouchBarControlStripSiriAppleIntelligence, "NSTouchBarControlStripSiriAppleIntelligence")
AKS(NSImageNameTouchBarControlStripSleepTemplate, "NSTouchBarControlStripSleepTemplate")
AKS(NSImageNameTouchBarControlStripSpotlightTemplate, "NSTouchBarControlStripSpotlightTemplate")
AKS(NSImageNameTouchBarControlStripVolumeDownTemplate, "NSTouchBarControlStripVolumeDownTemplate")
AKS(NSImageNameTouchBarControlStripVolumeUpTemplate, "NSTouchBarControlStripVolumeUpTemplate")
AKS(NSImageNameTouchBarCurrentLocationTemplate, "NSTouchBarCurrentLocationTemplate")
AKS(NSImageNameTouchBarDesktopTemplate, "NSTouchBarDesktopTemplate")
AKS(NSImageNameTouchBarDocumentsTemplate, "NSTouchBarDocumentsTemplate")
AKS(NSImageNameTouchBarFavoriteOffTemplate, "NSTouchBarFavoriteOffTemplate")
AKS(NSImageNameTouchBarFavoriteOnTemplate, "NSTouchBarFavoriteOnTemplate")
AKS(NSImageNameTouchBarFlowViewTemplate, "NSTouchBarFlowViewTemplate")
AKS(NSImageNameTouchBarGalleryViewTemplate, "NSTouchBarGalleryViewTemplate")
AKS(NSImageNameTouchBarGetInfoOutlineTemplate, "NSTouchBarGetInfoOutlineTemplate")
AKS(NSImageNameTouchBarGridTemplate, "NSTouchBarGridTemplate")
AKS(NSImageNameTouchBarHomeLocationTemplate, "NSTouchBarHomeLocationTemplate")
AKS(NSImageNameTouchBarHomeTemplate, "NSTouchBarHomeTemplate")
AKS(NSImageNameTouchBarHomepageTemplate, "NSTouchBarHomepageTemplate")
AKS(NSImageNameTouchBarInternationalHandwritingTemplate, "NSTouchBarInternationalHandwritingTemplate")
AKS(NSImageNameTouchBarLinkSafariTemplate, "NSTouchBarLinkSafariTemplate")
AKS(NSImageNameTouchBarLoveOffTemplate, "NSTouchBarLoveOffTemplate")
AKS(NSImageNameTouchBarLoveOnTemplate, "NSTouchBarLoveOnTemplate")
AKS(NSImageNameTouchBarMoreTemplate, "NSTouchBarMoreTemplate")
AKS(NSImageNameTouchBarNewFolderWithSelectionTemplate, "NSTouchBarNewFolderWithSelectionTemplate")
AKS(NSImageNameTouchBarPrintTemplate, "NSTouchBarPrintTemplate")
AKS(NSImageNameTouchBarSearchMagGlassTemplate, "NSTouchBarSearchMagGlassTemplate")
AKS(NSImageNameTouchBarStopTemplate, "NSTouchBarStopTemplate")
AKS(NSImageNameTouchBarTextOptionsTemplate, "NSTouchBarTextOptionsTemplate")
AKS(NSImageNameTouchBarTransferDownloadTemplate, "NSTouchBarTransferDownloadTemplate")
AKS(NSImageNameTouchBarTrashTemplate, "NSTouchBarTrashTemplate")
AKS(NSImageNameTouchBarWorkTemplate, "NSTouchBarWorkTemplate")
AKS(NSImageNameTouchBariCloudTemplate, "NSTouchBariCloudTemplate")
AKS(NSInspectorBarFontFamilyItemIdentifier, "NSInspectorBarFontFamilyItemIdentifier")
AKS(NSInspectorBarFontSizeItemIdentifier, "NSInspectorBarFontSizeItemIdentifier")
AKS(NSInspectorBarFontStyleItemIdentifier, "NSInspectorBarFontStyleItemIdentifier")
AKS(NSInspectorBarFontTypefaceItemIdentifier, "NSInspectorBarFontTypefaceItemIdentifier")
AKS(NSInspectorBarSeparatorItemIdentifier, "NSInspectorBarSeparatorItemIdentifier")
AKS(NSInspectorBarSpaceItemIdentifier, "NSInspectorBarSpaceItemIdentifier")
AKS(NSInspectorBarTextAlignmentItemIdentifier, "NSInspectorBarTextAlignmentItemIdentifier")
AKS(NSInspectorBarTextBackgroundColorItemIdentifier, "NSInspectorBarTextBackgroundColorItemIdentifier")
AKS(NSInspectorBarTextForegroundColorItemIdentifier, "NSInspectorBarTextForegroundColorItemIdentifier")
AKS(NSInspectorBarTextHorizontalAlignmentItemIdentifier, "NSInspectorBarTextHorizontalAlignmentItemIdentifier")
AKS(NSInspectorBarTextLineSpacingItemIdentifier, "NSInspectorBarTextLineSpacingItemIdentifier")
AKS(NSInspectorBarTextListItemIdentifier, "NSInspectorBarTextListItemIdentifier")
AKS(NSInspectorBarTextStyleItemIdentifier, "NSInspectorBarTextStyleItemIdentifier")
AKS(NSKeyDownNotification, "NSKeyDownNotification")
AKS(NSKeyUpNotification, "NSKeyUpNotification")
AKS(NSMainMenuName, "NSMainMenu")
AKS(NSMenuDidCompleteInteractionNotification, "NSMenuDidCompleteInteractionNotification")
AKS(NSMenuItemTabbingItemsIdentifier, "NSMenuItemTabbingItemsIdentifier")
AKS(NSMouseDownNotification, "NSMouseDownNotification")
AKS(NSMouseDraggedNotification, "NSMouseDraggedNotification")
AKS(NSMouseEnteredNotification, "NSMouseEnteredNotification")
AKS(NSMouseExitedNotification, "NSMouseExitedNotification")
AKS(NSMouseMovedNotification, "NSMouseMovedNotification")
AKS(NSMouseUpNotification, "NSMouseUpNotification")
AKS(NSOcclusionDetectionViewDidBecomeOccludedNotification, "NSOcclusionDetectionViewDidBecomeOccluded")
AKS(NSOcclusionDetectionViewDidBecomeUnoccludedNotification, "NSOcclusionDetectionViewDidBecomeUnoccluded")
AKS(NSOcclusionDetectionViewDidChangeOcclusionReasonNotification, "NSOcclusionDetectionViewDidChangeOcclusionReasonNotification")
AKS(NSPNGPboardType, "Apple PNG pasteboard type")
AKS(NSPasteboardMetadataTypeImageProperties, "com.apple.appkit.pasteboard-metadata-type.imageproperties")
AKS(NSPasteboardReadingSkipPromisesKey, "NSPasteboardReadingSkipPromisesKey")
AKS(NSPasteboardURLReadingSecurityScopedFileURLsKey, "NSPasteboardURLReadingSecurityScopedFileURLsKey")
AKS(NSPersistentUIBitmapEncryptionKeyDidChange, "NSPersistentUIBitmapEncryptionKeyDidChange")
AKS(NSPopUpMenuCarbonOptionsToSet, "NSPopUpMenuCarbonOptionsToSet")
AKS(NSPopUpMenuExclusionRect, "NSPopUpMenuExclusionRect")
AKS(NSPopUpMenuPopupButtonBounds, "NSPopUpMenuPopupButtonBounds")
AKS(NSPopUpMenuPopupButtonLabelOffset, "NSPopUpMenuPopupButtonLabelOffset")
AKS(NSPopUpMenuPopupButtonSize, "NSPopUpMenuPopupButtonSize")
AKS(NSPopUpMenuPopupButtonWidget, "NSPopUpMenuPopupButtonWidget")
AKS(NSPopoverCloseReasonUserInfoKey, "NSPopoverCloseReasonUserInfoKey")
AKS(NSPreferencesDidChange, "NSPreferencesDidChange")
AKS(NSRecentDocumentsMenuName, "NSRecentDocumentsMenu")
AKS(NSRecoloringColorEffectKey, "NSRecoloringColorEffect")
AKS(NSRecommendedScrollerStyleDidChangeNotification, "NSPreferredScrollerStyleDidChangeNotification")
AKS(NSReduceDesktopTintingDidChangeNotification, "NSReduceDesktopTintingDidChangeNotification")
AKS(NSRevertDocumentMenuName, "NSRevertDocumentMenuName")
AKS(NSRuleEditorRowCountChangeIndexes, "NSRuleEditorRowCountChangeIndexes")
AKS(NSRuleEditorRowCountChangeType, "NSRuleEditorRowCountChangeType")
AKS(NSRuleEditorRowCountDidChangeNotification, "NSRuleEditorRowCountDidChangeNotification")
AKS(NSRulerDocViewToRulerConversion, "NSRulerDocViewToRulerConversion")
AKS(NSRulerHashSizeCycle, "NSRulerHashSizeCycle")
AKS(NSRulerHashSpacing, "NSRulerHashSpacing")
AKS(NSRulerLabelInterval, "NSRulerLabelInterval")
AKS(NSScrolledNotification, "NSScrolledNotification")
AKS(NSScrollerClickBehaviorDidChange, "NSScrollerClickBehaviorDidChange")
AKS(NSScrollerPagingBehaviorDefault, "AppleScrollerPagingBehavior")
AKS(NSSegmentedCellSegmentShowingRolloverChangedNotification, "NSSegmentedCellSegmentShowingRolloverChangedNotification")
AKS(NSSelectionMadeNotification, "NSSelectionMadeNotification")
AKS(NSServicePresentationModeContextMenu, "ContextMenu")
AKS(NSServicePresentationModeFinderPreview, "FinderPreview")
AKS(NSServicePresentationModeServicesMenu, "ServicesMenu")
AKS(NSServicePresentationModeTouchBar, "TouchBar")
AKS(NSServicesMenuName, "NSServicesMenu")
AKS(NSServicesWebSearchProviderKey, "WebSearchProvider")
AKS(NSShadowEffectKey, "NSShadowEffect")
AKS(NSShareDocumentMenuName, "NSShareDocumentMenu")
AKS(NSSharingServiceMailExportFileKey, "file")
AKS(NSSharingServiceMailExportFileObjectsKey, "fileObjects")
AKS(NSSharingServiceMailExportFilesKey, "files")
AKS(NSSharingServiceMailExportImageObjectsKey, "imageObjects")
AKS(NSSharingServiceMailExportImagesKey, "images")
AKS(NSSharingServiceMailExportTextKey, "text")
AKS(NSSharingServiceMailExportTextObjectKey, "textObject")
AKS(NSSharingServiceMailExportURLObjectKey, "URLObject")
AKS(NSSharingServiceMailExportWebArchiveObjectKey, "webArchiveObject")
AKS(NSSharingServiceNameExportVideoOnFlickr, "com.apple.share.Video.upload-video-Flickr")
AKS(NSSharingServiceNameExportVideoOnYouTube, "com.apple.share.Video.upload-YouTube")
AKS(NSSharingServiceNamePostVideoOnFacebook, "com.apple.share.Video.upload-Facebook")
AKS(NSSharingServiceNameUseAsAccountPicture, "com.apple.share.System.set-account-picture")
AKS(NSSharingServiceNameUseAsBuddyPicture, "com.apple.share.System.set-buddy-picture")
AKS(NSSharingServiceOptionAlternateItemDisplayNameKey, "NSSharingServiceOptionAlternateItemDisplayNameKey")
AKS(NSSharingServiceOptionAlternateItemIdentifierKey, "NSSharingServiceOptionAlternateItemIdentifierKey")
AKS(NSSharingServiceOptionAlternateItemUTIKey, "NSSharingServiceOptionAlternateItemUTIKey")
AKS(NSSharingServiceOptionAlternateItemsKey, "NSSharingServiceOptionAlternateItemsKey")
AKS(NSSharingServiceParametersAccountHintKey, "NSSharingServiceParametersAccountHintKey")
AKS(NSSharingServiceParametersAccountNameKey, "NSSharingServiceParametersAccountNameKey")
AKS(NSSharingServiceParametersAllowUpgradeShareKey, "NSSharingServiceParametersAllowUpgradeShareKey")
AKS(NSSharingServiceParametersAttachmentURLsKey, "NSSharingServiceParametersAttachmentURLsKey")
AKS(NSSharingServiceParametersDefaultRecipientsKey, "NSSharingServiceParametersDefaultRecipientsKey")
AKS(NSSharingServiceParametersDefaultSubjectKey, "NSSharingServiceParametersDefaultSubjectKey")
AKS(NSSharingServiceParametersDisableServiceWindowPresentationKey, "NSSharingServiceParametersDisableServiceWindowPresentationKey")
AKS(NSSharingServiceParametersDisplayStateKey, "NSSharingServiceParametersDisplayStateKey")
AKS(NSSharingServiceParametersDisplayedShareIsOwnRootKey, "NSSharingServiceParametersDisplayedShareIsOwnRootKey")
AKS(NSSharingServiceParametersIsCloudSharingServiceKey, "NSSharingServiceParametersIsCloudSharingServiceKey")
AKS(NSSharingServiceParametersItemURLKey, "NSSharingServiceParametersItemURLKey")
AKS(NSSharingServiceParametersMaskClientWindowKey, "NSSharingServiceParametersMaskClientWindowKey")
AKS(NSSharingServiceParametersMenuItemCustomTitleKey, "NSSharingServiceParametersMenuItemCustomTitleKey")
AKS(NSSharingServiceParametersMenuItemIsAlternateKey, "NSSharingServiceParametersMenuItemIsAlternateKey")
AKS(NSSharingServiceParametersMenuItemKeyEquivalentKey, "NSSharingServiceParametersMenuItemKeyEquivalentKey")
AKS(NSSharingServiceParametersMenuItemKeyEquivalentModifierMaskKey, "NSSharingServiceParametersMenuItemKeyEquivalentModifierMaskKey")
AKS(NSSharingServiceParametersMessageKey, "NSSharingServiceParametersMessageKey")
AKS(NSSharingServiceParametersNarrowServiceWindowKey, "NSSharingServiceParametersNarrowServiceWindowKey")
AKS(NSSharingServiceParametersPermaLinkKey, "NSSharingServiceParametersPermaLinkKey")
AKS(NSSharingServiceParametersQuoteContentKey, "NSSharingServiceParametersQuoteContentKey")
AKS(NSSharingServiceParametersRecipientsKey, "NSSharingServiceParametersRecipientsKey")
AKS(NSSharingServiceParametersSelectContentKey, "NSSharingServiceParametersSelectContentKey")
AKS(NSSharingServiceParametersSubjectKey, "NSSharingServiceParametersSubjectKey")
AKS(NSSharingServiceParametersUpgradeLocalShareKey, "NSSharingServiceParametersUpgradeLocalShareKey")
AKS(NSSharingServiceParametersWebPageURLKey, "NSSharingServiceParametersWebPageURLKey")
AKS(NSSpellCheckerDidChangeAutomaticInlineCompletionNotification, "NSSpellCheckerDidChangeAutomaticInlineCompletionNotification")
AKS(NSSpellCheckerDidChangeAutomaticTextCompletionCollapsedNotification, "NSSpellCheckerDidChangeAutomaticTextCompletionCollapsedNotification")
AKS(NSSpellCheckerDidChangeLanguageNotification, "NSSpellCheckerDidChangeLanguageNotification")
AKS(NSSpellCheckerDidLearnWordNotification, "NSSpellCheckerDidLearnWordNotification")
AKS(NSSpellCheckerDidUnlearnWordNotification, "NSSpellCheckerDidUnlearnWordNotification")
AKS(NSSpellCheckerDismissAuxiliaryWindowsNotification, "NSSpellCheckerDismissAuxiliaryWindowsNotification")
AKS(NSSplitViewDividerIndexKey, "NSSplitViewDividerIndex")
AKS(NSSplitViewUserResizeKey, "NSSplitViewUserResizeKey")
AKS(NSStatusBarLayoutChangedNotificationName, "NSStatusBarLayoutChangedNotificationName")
AKS(NSSupportsAppKitKeyViewLoopInfoPlistKey, "NSSupportsAppKitKeyViewLoop")
AKS(NSSupportsFocusNavigationInfoPlistKey, "NSSupportsFocusNavigation")
AKS(NSSystemColorPreferencesChangedNotification, "NSSystemColorPreferencesChangedNotification")
AKS(NSTableViewCurrentRowSelectionUserInfoKey, "NSTableViewCurrentRowSelectionUserInfoKey")
AKS(NSTableViewCurrentRowSizeStyleDidChange, "_NSTableViewCurrentRowSizeStyleDidChange")
AKS(NSTableViewGroupViewKey, "NSTableViewGroupViewKey")
AKS(NSTableViewPreviousRowSelectionUserInfoKey, "NSTableViewPreviousRowSelectionUserInfoKey")
AKS(NSTableViewTrackingAreaColumnKey, "Col")
AKS(NSTableViewTrackingAreaRowKey, "Row")
AKS(NSTextCheckingAppIdentifierKey, "AppIdentifier")
AKS(NSTextCheckingAppProcessIdentifierKey, "AppProcessIdentifier")
AKS(NSTextCheckingAppendCorrectionLanguageKey, "AppendCorrectionLanguage")
AKS(NSTextCheckingBackgroundLoadKey, "BackgroundLoad")
AKS(NSTextCheckingCompletionRangesKey, "CompletionRanges")
AKS(NSTextCheckingCompletionStringsKey, "CompletionStrings")
AKS(NSTextCheckingControlRepeatedAutocorrectionsKey, "ControlRepeatedAutocorrections")
AKS(NSTextCheckingEditedRangeKey, "EditedRange")
AKS(NSTextCheckingIgnoreTerminationKey, "IgnoreTermination")
AKS(NSTextCheckingInlinePredictionsOnlyKey, "InlinePredictionsOnly")
AKS(NSTextCheckingInputContextHistoryDictionaryKey, "InputContextHistoryDictionary")
AKS(NSTextCheckingInsertionPointKey, "InsertionPoint")
AKS(NSTextCheckingKeyEventArrayKey, "KeyEventArray")
AKS(NSTextCheckingKeyEventDataKey, "KeyEventData")
AKS(NSTextCheckingParameterBundlesKey, "ParameterBundles")
AKS(NSTextCheckingPredictionKey, "Prediction")
AKS(NSTextCheckingPrefixKey, "Prefix")
AKS(NSTextCheckingProofreadingReviewFollowUpKey, "ProofreadingReviewFollowUp")
AKS(NSTextCheckingProofreadingReviewKey, "ProofreadingReview")
AKS(NSTextCheckingRecheckOrthographyKey, "RecheckOrthography")
AKS(NSTextCheckingReplacedStringsKey, "ReplacedStrings")
AKS(NSTextCheckingResponseKey, "Response")
AKS(NSTextCheckingSelectedRangeLengthKey, "SelectedRangeLength")
AKS(NSTextCheckingSelectedRangeLocationKey, "SelectedRangeLocation")
AKS(NSTextCheckingSoftSpaceRangeKey, "SoftSpaceRange")
AKS(NSTextCheckingSupplementalDictionaryNameKey, "SupplementalDictionaryName")
AKS(NSTextCheckingSuppressAdaptationKey, "SuppressAdaptation")
AKS(NSTextCheckingSuppressInitialCapitalizationKey, "SuppressInitialCapitalization")
AKS(NSTextCheckingSuppressKeyEventDataKey, "SuppressKeyEventData")
AKS(NSTextCheckingSuppressPostEditingKey, "SuppressPostEditing")
AKS(NSTextCheckingTextCorrectionsKey, "TextCorrections")
AKS(NSTextCheckingUnderlineRangesKey, "UnderlineRanges")
AKS(NSTextCompletedAttributeName, "NSTextCompleted")
AKS(NSTextCompletionAttributeName, "NSTextCompletion")
AKS(NSTextContentTypeTelephoneAreaCode, "tel-area-code")
AKS(NSTextContentTypeTelephoneCountryCode, "tel-country-code")
AKS(NSTextContentTypeTelephoneExtension, "tel-extension")
AKS(NSTextContentTypeTelephoneLocalNumber, "tel-local")
AKS(NSTextContentTypeTelephoneNationalNumber, "tel-national")
AKS(NSTextEncapsulationAttributeName, "NSTextEncapsulation")
AKS(NSTextInputAdaptiveImageGlyphKey, "NSTextInputAdaptiveImageGlyphKey")
AKS(NSTextInputChromaticMarkedTextAttributeName, "NSTextInputChromaticMarkedText")
AKS(NSTextInputEmojiImageTextAttachmentDataKey, "NSTextInputEmojiImageTextAttachmentDataKey")
AKS(NSTextInputEmojiImageTextAttachmentKey, "NSTextInputEmojiImageTextAttachmentKey")
AKS(NSTextInputEmojiImageTextAttachmentRangeKey, "NSTextInputEmojiImageTextAttachmentRangeKey")
AKS(NSTextInputMarkedCandidatesForSearchAttributeName, "NSTextInputMarkedCandidatesForSearch")
AKS(NSTextInsertionUndoableAttributeName, "NSTextInsertionUndoable")
AKS(NSTextPlaceholderAttributeName, "NSTextPlaceholder")
AKS(NSTextViewDidDowngradeToLayoutManagerNotification, "NSTextViewDidDowngradeToLayoutManagerNotification")
AKS(NSTextViewWillDowngradeToLayoutManagerNotification, "NSTextViewWillDowngradeToLayoutManagerNotification")
AKS(NSThemeSpace, "NSSpace")
AKS(NSTintColorEffectKey, "NSTintColorEffect")
AKS(NSToolTipHelpKey, "NSToolTipHelpKey")
AKS(NSToolbarDidReorderItemNotification, "NSToolbarDidReorderItemNotification")
AKS(NSToolbarOldIndexKey, "oldIndex")
AKS(NSToolbarSidebarSeparatorItemIdentifier, "NSToolbarSidebarSeparatorItem")
AKS(NSTouchBarCustomizationIdentifierRichTextView, "NSTouchBarCustomizationIdentifierRichTextView")
AKS(NSTouchBarCustomizationIdentifierTextFormat, "NSTouchBarCustomizationIdentifierTextFormat")
AKS(NSTouchBarCustomizationIdentifierTextView, "NSTouchBarCustomizationIdentifierTextView")
AKS(NSTouchBarDidEnterCustomization, "NSTouchBarDidEnterCustomization")
AKS(NSTouchBarDidExitCustomization, "NSTouchBarDidExitCustomization")
AKS(NSTouchBarItemIdentifierSystemCloseButton, "NSTouchBarItemIdentifierSystemCloseButton")
AKS(NSTouchBarWillEnterCustomization, "NSTouchBarWillEnterCustomization")
AKS(NSTouchBarWillExitCustomization, "NSTouchBarWillExitCustomization")
AKS(NSTouchDeviceAddedNotification, "NSTouchDeviceAddedNotification")
AKS(NSTouchDeviceRemovedNotification, "NSTouchDeviceRemovedNotification")
AKS(NSTypedFilenamesPboardType, "NSTypedFilenamesPboardType")
AKS(NSViewDetectedAmbiguousLayoutNotification, "NSViewDetectedAmbiguousLayoutNotification")
AKS(NSViewDidChangeBackingScaleNotification, "NSViewDidChangeBackingScaleNotification")
AKS(NSWindowDidLayoutNotification, "NSWindowDidLayoutNotification")
AKS(NSWindowDidOrderOffScreenAndFinishAnimatingNotification, "NSWindowDidOrderOffScreenAndFinishAnimatingNotification")
AKS(NSWindowDidOrderOffScreenNotification, "NSWindowDidOrderOffScreenNotification")
AKS(NSWindowDidOrderOnScreenAndFinishAnimatingNotification, "NSWindowDidOrderOnScreenAndFinishAnimatingNotification")
AKS(NSWindowSheetDidDismissNotification, "NSWindowSheetDidDismissNotification")
AKS(NSWindowSheetDidPresentNotification, "NSWindowSheetDidPresentNotification")
AKS(NSWindowWillOrderOffScreenNotification, "NSWindowWillOrderOffScreenNotification")
AKS(NSWindowWillSnapshotForFullScreenNotification, "NSWindowWillSnapshotForFullScreenNotification")
AKS(NSWindowsMenuName, "NSWindowsMenu")
AKS(NSWorkspaceAccessibilityFocusedElementDidChangeNotification, "NSWorkspaceAccessibilityFocusedElementDidChangeNotification")
AKS(NSWorkspaceDesktopImageAllSpacesKey, "NSWorkspaceDesktopImageAllSpacesKey")
AKS(NSWorkspaceIconAppearanceConfigurationDidChangeNotification, "NSWorkspaceIconAppearanceConfigurationDidChangeNotification")
AKS(NSWorkspaceMenuBarAppearanceDidChangeNotification, "NSWorkspaceMenuBarAppearanceDidChangeNotification")
AKS(_NSAccessibilityCustomActionsAttribute, "AXCustomActions")
AKS(_NSAccessibilityFrameAttribute, "AXFrame")
AKS(_NSAccessibilityFrameInParentSpaceAttribute, "AXRectInParentSpace")
AKS(_NSAccessibilityLabelAttribute, "_Local_AXLabel")
AKS(_NSAppleMenuName, "_NSAppleMenu")
AKS(_NSBrowserDidUserResizeColumns, "_NSBrowserDidUserResizeColumns")
AKS(_NSBrowserWillUserResizeColumns, "_NSBrowserWillUserResizeColumns")
AKS(_NSCloudKitContainerID, "_NSCloudKitContainerID")
AKS(_NSCloudKitContainerIdentifier, "_NSCloudKitContainerIdentifier")
AKS(_NSCloudKitContainerSetupInfo, "_NSCloudKitContainerSetupInfo")
AKS(_NSCloudKitContainerType, "com.apple.cloudkitshare.container")
AKS(_NSCloudKitPostShareType, "com.apple.cloudkitshare.post")
AKS(_NSCloudKitPreShareType, "com.apple.cloudkitshare.pre")
AKS(_NSCloudKitShare, "_NSCloudKitShare")
AKS(_NSCloudKitSourceAppBundleIdentifier, "_NSCloudKitSourceAppBundleIdentifier")
AKS(_NSColorCoreUICatalogMainBundleID, "mainBundleID")
AKS(_NSColorCoreUICatalogNamePrefix, "#$assets-")
AKS(_NSFinderQuickActionMenuName, "NSFinderQuickActionMenu")
AKS(_NSFontMenuName, "_NSFontMenu")
AKS(_NSHelpMenuName, "_NSHelpMenu")
AKS(_NSMainMenuName, "_NSMainMenu")
AKS(_NSMenuDidCloseNotification, "NSMenuDidCloseNotification")
AKS(_NSMenuItemSelectedNotification, "NSMenuItemSelectedNotification")
AKS(_NSMenuLocalUserKEsDidChangeNotification, "NSMenuLocalUserKEsDidChange")
AKS(_NSMenuWillEndTrackingNotification, "NSMenuWillEndTrackingNotification")
AKS(_NSMenuWillOpenNotification, "NSMenuWillOpenNotification")
AKS(_NSOpenAndSavePanelServiceRequestsOrderWindow, "orderWindow:")
AKS(_NSOpenAndSavePanelServiceRequestsUpdateShowsHiddenFiles, "updateShowsHiddenFiles:")
AKS(_NSOpenAndSavePanelServiceRequestsUpdateSidebarTrackingPosition, "updateSidebarTrackingPosition:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeMostRecentCompletion, "most-recent-completion")
AKS(_NSOpenAndSavePanelsServiceBridgeKeMostRecentCompletionKeyIndex, "index")
AKS(_NSOpenAndSavePanelsServiceBridgeKeMostRecentCompletionKeyResult, "result")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyBOOL, "BOOLKey")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyNSError, "NSErrorKey")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyQueryFilenameOK, "queryFilenameOK")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyRemoteDelegateInvocation, "delegateInvocation")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyRemoteIBActionInvocation, "ibActionInvocation")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyRemoteIBActionNewDocument, "newDocument:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyRemoteMethodInvocation, "remoteMethodInvocation")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegateDirectoryChanged, "panel:directory:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegateDirectoryURLChanged, "panel:directoryURL:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegatePanelShouldEnableURL, "panel:shouldEnableURL:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegatePanelUserEnteredFilename, "panel:userEnteredFilename:confirmed:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegatePanelWillExpand, "panel:willExpand:")
AKS(_NSOpenAndSavePanelsServiceBridgeKeySendDelegateSelectionDidChange, "panelSelectionDidChange")
AKS(_NSOpenAndSavePanelsServiceBridgeKeyUniqueID, "uniqueID")
AKS(_NSPrintProtected, "NSPrintProtected")
AKS(_NSQuickActionPresentationModeFinder, "Finder")
AKS(_NSQuickActionPresentationModeTouchBar, "TouchBar")
AKS(_NSRecentDocumentsMenuName, "_NSRecentDocumentsMenu")
AKS(_NSRevertDocumentMenuName, "_NSRevertDocumentMenuName")
AKS(_NSSavePanelInitOptionKeyAuditToken, "auditToken")
AKS(_NSSavePanelInitOptionKeyPID, "pid")
AKS(_NSSavePanelInitOptionKeyService, "service")
AKS(_NSScreenDidChangeSafeApertureNotification, "_NSScreenDidChangeSafeApertureNotification")
AKS(_NSServicesMenuName, "_NSServicesMenu")
AKS(_NSSharingServiceNameCloudSharingCopyLink, "com.apple.share.CopyLink.invite")
AKS(_NSSharingServiceNameCloudSharingInvitation, "com.apple.CloudSharingUI.invite")
AKS(_NSSharingServiceNameLaunchMessages, "com.apple.share.Messages.window")
AKS(_NSSubviewHierarchyDidChangeNotification, "_NSSubviewHierarchyDidChangeNotification")
AKS(_NSTabBarCollapsedFSTabBackgroundColor, "_NSTabBarCollapsedFSTabBackgroundColor")
AKS(_NSTabBarCollapsedFSTabBorderColor, "_NSTabBarCollapsedFSTabBorderColor")
AKS(_NSTabBarCollapsedFSTabOuterBorderColor, "_NSTabBarCollapsedFSTabOuterBorderColor")
AKS(_NSTabBarCollapsedFSTabWindowBackgroundColor, "_NSTabBarCollapsedFSTabWindowBackgroundColor")
AKS(_NSTabBarDraggedTabTitleTextColor, "_NSTabBarDraggedTabTitleTextColor")
AKS(_NSTabBarDraggedTransparentTabFillColor, "_NSTabBarDraggedTransparentTabFillColor")
AKS(_NSTabBarInactiveTabHoverColor, "_NSTabBarInactiveTabHoverColor")
AKS(_NSTabBarInactiveTabMouseDownEndColor, "_NSTabBarInactiveTabMouseDownEndColor")
AKS(_NSTabBarInactiveTabMouseDownStartColor, "_NSTabBarInactiveTabMouseDownStartColor")
AKS(_NSTabBarMainWindowTabBarFillColor, "_NSTabBarMainWindowTabBarFillColor")
AKS(_NSTabBarNativeViewBackgroundColor, "_NSTabBarNativeViewBackgroundColor")
AKS(_NSTabBarNewTabButtonHoverColor, "_NSTabBarNewTabButtonHoverColor")
AKS(_NSTabBarNewTabButtonHoverLeadingBorderColor, "_NSTabBarNewTabButtonHoverLeadingBorderColor")
AKS(_NSTabBarNewTabButtonHoverTopBorderColor, "_NSTabBarNewTabButtonHoverTopBorderColor")
AKS(_NSTabBarNewTabButtonPressedColor, "_NSTabBarNewTabButtonPressedColor")
AKS(_NSTabBarNewTabButtonPressedLeadingBorderColor, "_NSTabBarNewTabButtonPressedLeadingBorderColor")
AKS(_NSTabBarNewTabButtonPressedTopBorderColor, "_NSTabBarNewTabButtonPressedTopBorderColor")
AKS(_NSTabBarNonMainWindowTabBarFillColor, "_NSTabBarNonMainWindowTabBarFillColor")
AKS(_NSTabBarOffscreenMainWindowTabBarFillColor, "_NSTabBarOffscreenMainWindowTabBarFillColor")
AKS(_NSTabBarOffscreenMainWindowUnselectedTabBarFillColor, "_NSTabBarOffscreenMainWindowUnselectedTabBarFillColor")
AKS(_NSTabBarOffscreenNonMainWindowTabBarFillColor, "_NSTabBarOffscreenNonMainWindowTabBarFillColor")
AKS(_NSTabBarOpaqueBorderColor, "_NSTabBarOpaqueBorderColor")
AKS(_NSTabBarSemitransparentBottomBorderColor, "_NSTabBarSemitransparentBottomBorderColor")
AKS(_NSTabBarSemitransparentDividerColor, "_NSTabBarSemitransparentDividerColor")
AKS(_NSTabBarSemitransparentTopBorderColor, "_NSTabBarSemitransparentTopBorderColor")
AKS(_NSTabBarSpecialButtonGlyphColor, "_NSTabBarSpecialButtonGlyphColor")
AKS(_NSTabBarTabCloseButtonColor, "_NSTabBarTabCloseButtonColor")
AKS(_NSTabBarTabCloseButtonPressedHighlightColor, "_NSTabBarTabCloseButtonPressedHighlightColor")
AKS(_NSTabBarTabCloseButtonRolloverHighlightColor, "_NSTabBarTabCloseButtonRolloverHighlightColor")
AKS(_NSTabBarTabFillColorActiveWindow, "_NSTabBarTabFillColorActiveWindow")
AKS(_NSTabBarTabFillColorInactiveWindow, "_NSTabBarTabFillColorInactiveWindow")
AKS(_NSTabBarTabFillColorSelectedActiveWindow, "_NSTabBarTabFillColorSelectedActiveWindow")
AKS(_NSTabBarTabFillColorSelectedInactiveWindow, "_NSTabBarTabFillColorSelectedInactiveWindow")
AKS(_NSTabBarTabPickerThumbnailBackgroundColor, "_NSTabBarTabPickerThumbnailBackgroundColor")
AKS(_NSTabBarTabPickerThumbnailHeaderColor, "_NSTabBarTabPickerThumbnailHeaderColor")
AKS(_NSTabBarTabTextColorForMainWindow, "_NSTabBarTabTextColorForMainWindow")
AKS(_NSTabBarTabTextColorForNonMainWindow, "_NSTabBarTabTextColorForNonMainWindow")
AKS(_NSTextFormattingViewControllerBlockquoteComponentKey, "_NSTextFormattingViewControllerBlockquoteComponent")
AKS(_NSTextFormattingViewControllerDiscDecimalListStylesComponentKey, "_NSTextFormattingViewControllerDiscDecimalListStylesComponent")
AKS(_NSTextFormattingViewControllerFontAttributesBoldComponentKey, "_NSTextFormattingViewControllerFontAttributesBoldComponent")
AKS(_NSTextFormattingViewControllerFontAttributesComponentKey, "_NSTextFormattingViewControllerFontAttributesComponent")
AKS(_NSTextFormattingViewControllerFontAttributesItalicComponentKey, "_NSTextFormattingViewControllerFontAttributesItalicComponent")
AKS(_NSTextFormattingViewControllerFontAttributesStrikethroughComponentKey, "_NSTextFormattingViewControllerFontAttributesStrikethroughComponent")
AKS(_NSTextFormattingViewControllerFontAttributesUnderlineComponentKey, "_NSTextFormattingViewControllerFontAttributesUnderlineComponent")
AKS(_NSTextFormattingViewControllerFontPickerComponentKey, "_NSTextFormattingViewControllerFontPickerComponent")
AKS(_NSTextFormattingViewControllerFontPointSizeComponentKey, "_NSTextFormattingViewControllerFontPointSizeComponent")
AKS(_NSTextFormattingViewControllerFontSizeComponentKey, "_NSTextFormattingViewControllerFontSizeComponent")
AKS(_NSTextFormattingViewControllerFormattingStylesComponentKey, "_NSTextFormattingViewControllerFormattingStylesComponent")
AKS(_NSTextFormattingViewControllerHighlightComponentKey, "_NSTextFormattingViewControllerHighlightComponent")
AKS(_NSTextFormattingViewControllerHighlightPickerComponentKey, "_NSTextFormattingViewControllerHighlightPickerComponent")
AKS(_NSTextFormattingViewControllerLineHeightComponentKey, "_NSTextFormattingViewControllerLineHeightComponent")
AKS(_NSTextFormattingViewControllerListStylesComponentKey, "_NSTextFormattingViewControllerListStylesComponent")
AKS(_NSTextFormattingViewControllerQuoteLevelComponentKey, "_NSTextFormattingViewControllerQuoteLevelComponent")
AKS(_NSTextFormattingViewControllerTextAlignmentAndJustificationComponentKey, "_NSTextFormattingViewControllerTextAlignmentAndJustificationComponent")
AKS(_NSTextFormattingViewControllerTextAlignmentComponentKey, "_NSTextFormattingViewControllerTextAlignmentComponent")
AKS(_NSTextFormattingViewControllerTextBackgroundColorComponentKey, "_NSTextFormattingViewControllerTextBackgroundComponent")
AKS(_NSTextFormattingViewControllerTextColorComponentKey, "_NSTextFormattingViewControllerTextColorComponent")
AKS(_NSTextFormattingViewControllerTextIndentationComponentKey, "_NSTextFormattingViewControllerTextIndentationComponent")
AKS(_NSTextFormattingViewControllerTextListDecimal, "_NSTextFormattingViewControllerTextListDecimal")
AKS(_NSTextFormattingViewControllerTextListDisc, "_NSTextFormattingViewControllerTextListDisc")
AKS(_NSTextFormattingViewControllerTextListHyphen, "_NSTextFormattingViewControllerTextListHyphen")
AKS(_NSTextFormattingViewControllerTextListOther, "_NSTextFormattingViewControllerTextListOther")
AKS(_NSTextInputClientScaleFactorDidChangeNotification, "_NSTextInputClientScaleFactorDidChangeNotification")
AKS(_NSTextInputClientScaleFactorWillChangeNotification, "_NSTextInputClientScaleFactorWillChangeNotification")
AKS(_NSTextInputContextDictationDidEndNotification, "_NSTextInputContextDictationDidEndNotification")
AKS(_NSTextInputContextDictationDidPauseNotification, "_NSTextInputContextDictationDidPauseNotification")
AKS(_NSTextInputContextDictationDidResumeNotification, "_NSTextInputContextDictationDidResumeNotification")
AKS(_NSTextInputContextDictationDidStartNotification, "_NSTextInputContextDictationDidStartNotification")
AKS(_NSTextInputContextKeyboardTypeDidChangeNotification, "_NSTextInputContextKeyboardTypeDidChangeNotification")
AKS(_NSTextInputContextSmartReplyCandidateIsAcceptedNotification, "WTKeyboardSmartReplyCandidateIsAccepted")
AKS(_NSToolTipInfoCellKey, "NSRevealoverCell")
AKS(_NSToolTipInfoExpansionFrameKey, "NSRevealoverCellFrame")
AKS(_NSToolTipInfoTrackingRectKey, "NSRevealoverTrackingRect")
AKS(_NSToolbarItemDragType, "com.apple.toolbar.NSToolbarIndividualItemDragType")
AKS(_NSToolbarItemIdentifierPboardType, "com.apple.toolbar.NSToolbarItemIdentifierPboardType")
AKS(_NSWindowDidBecomeVisible, "_NSWindowDidBecomeVisible")
AKS(_NSWindowDidChangeContentsHostedInLayerSurfaceNotification, "_NSWindowDidChangeContentsHostedInLayerSurfaceNotification")
AKS(_NSWindowDidChangeWindowNumber, "_NSWindowDidChangeWindowNumber")
AKS(_NSWindowsMenuName, "_NSWindowsMenu")
AKS(_NXSmartPaste, "NeXT smart paste pasteboard type")

/* ================================================================ constantes numéricas */
const double NSSliderAccessoryWidthDefault = 36.0;
const double NSSliderAccessoryWidthWide = 72.0;
const double NSSplitViewControllerAutomaticDimension = -3.4028234663852886e+38;   /* -FLT_MAX */
const double NSGridViewSizeForContent = 1.1754943508222875e-38;                  /* FLT_MIN: "ajusta ao conteúdo" */

/* ================================================================ funções */
static cx_class_t *kls(const char *n) { return cx_class_named(n); }
static SEL sl(const char *n) { return sel_registerName(n); }
static BOOL responds(id o, const char *s) { return o && cx_responds(object_getClass(o), sl(s)); }

/* ---- biséis: NSDrawTiledRects corta faixas de 1 pt das bordas na ordem dada (NSRectEdge: MinX 0, MinY 1, MaxX 2,
 * MaxY 3) e pinta cada faixa (recortada por clip) com o cinza dela; devolve o que sobrou dentro. */
static R inter(R a, R b) {
    double x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
    double x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w, y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    if (x1 <= x0 || y1 <= y0) return (R){0, 0, 0, 0};
    return (R){x0, y0, x1 - x0, y1 - y0};
}
static void divide(R in, R *slice, R *rem, double amount, u64 edge) {
    if (amount < 0) amount = 0;
    *slice = in; *rem = in;
    switch (edge) {
    case 0: if (amount > in.w) amount = in.w; slice->w = amount; rem->x += amount; rem->w -= amount; break;
    case 1: if (amount > in.h) amount = in.h; slice->h = amount; rem->y += amount; rem->h -= amount; break;
    case 2: if (amount > in.w) amount = in.w; slice->x = in.x + in.w - amount; slice->w = amount; rem->w -= amount; break;
    default: if (amount > in.h) amount = in.h; slice->y = in.y + in.h - amount; slice->h = amount; rem->h -= amount; break;
    }
}
static void fill_clipped(R r, R clip, id color) {
    R x = (clip.w > 0 && clip.h > 0) ? inter(r, clip) : r;
    if (x.w <= 0 || x.h <= 0) return;
    MSG0(void, color, "setFill");
    NSRectFill(x);
}
static id gray(double g) { return cx_color(g, g, g, 1); }
R NSDrawTiledRects(R bounds, R clip, const u64 *sides, const double *grays, i64 count) {
    R rem = bounds, slice;
    for (i64 i = 0; sides && grays && i < count; i++) {
        divide(rem, &slice, &rem, 1.0, sides[i]);
        fill_clipped(slice, clip, gray(grays[i]));
    }
    return rem;
}
R NSDrawColorTiledRects(R bounds, R clip, const u64 *sides, id *colors, i64 count) {
    R rem = bounds, slice;
    for (i64 i = 0; sides && colors && i < count; i++) {
        divide(rem, &slice, &rem, 1.0, sides[i]);
        if (colors[i]) fill_clipped(slice, clip, colors[i]);
    }
    return rem;
}
enum { E_MINX = 0, E_MINY = 1, E_MAXX = 2, E_MAXY = 3 };
#define BLACK 0.0
#define DARK (1.0 / 3.0)
#define LIGHT (2.0 / 3.0)
#define WHITE 1.0
/* botão saltado: claro em cima e à esquerda, escuro embaixo e à direita (coordenadas não invertidas) */
void NSDrawButton(R r, R clip) {
    static const u64 sides[] = {E_MAXX, E_MINY, E_MINX, E_MAXY, E_MAXX, E_MINY};
    static const double grays[] = {BLACK, BLACK, WHITE, WHITE, DARK, DARK};
    R in = NSDrawTiledRects(r, clip, sides, grays, 6);
    fill_clipped(in, clip, gray(LIGHT));
}
/* bisel afundado: escuro em cima e à esquerda; o miolo é a cor dada */
static void sunken(R r, R clip, double fill) {
    static const u64 sides[] = {E_MAXY, E_MINX, E_MINY, E_MAXX, E_MAXY, E_MINX, E_MINY, E_MAXX};
    static const double grays[] = {DARK, DARK, WHITE, WHITE, BLACK, BLACK, LIGHT, LIGHT};
    R in = NSDrawTiledRects(r, clip, sides, grays, 8);
    fill_clipped(in, clip, gray(fill));
}
void NSDrawGrayBezel(R r, R clip) { sunken(r, clip, LIGHT); }
void NSDrawWhiteBezel(R r, R clip) { sunken(r, clip, WHITE); }
void NSDrawDarkBezel(R r, R clip) {
    static const u64 sides[] = {E_MAXY, E_MINX, E_MINY, E_MAXX, E_MAXY, E_MINX};
    static const double grays[] = {BLACK, BLACK, LIGHT, LIGHT, DARK * 0.5, DARK * 0.5};
    R in = NSDrawTiledRects(r, clip, sides, grays, 6);
    fill_clipped(in, clip, gray(DARK));
}
void NSDrawLightBezel(R r, R clip) {
    static const u64 sides[] = {E_MAXY, E_MINX, E_MINY, E_MAXX};
    static const double grays[] = {WHITE, WHITE, DARK, DARK};
    R in = NSDrawTiledRects(r, clip, sides, grays, 4);
    fill_clipped(in, clip, gray(LIGHT));
}
/* sulco: uma linha escura com uma clara do lado de dentro (e o inverso embaixo e à direita); o miolo não é pintado */
void NSDrawGroove(R r, R clip) {
    static const u64 sides[] = {E_MAXY, E_MINX, E_MINY, E_MAXX, E_MAXY, E_MINX, E_MINY, E_MAXX};
    static const double grays[] = {DARK, DARK, WHITE, WHITE, WHITE, WHITE, DARK, DARK};
    NSDrawTiledRects(r, clip, sides, grays, 8);
}

/* moldura pontilhada de 1 pt (o retângulo de foco antigo) */
void NSDottedFrameRect(R r) {
    if (r.w <= 0 || r.h <= 0) return;
    id p = ((id (*)(id, SEL, R))objc_msgSend)((id)kls("NSBezierPath"), sl("bezierPathWithRect:"), (R){r.x + 0.5, r.y + 0.5, r.w - 1, r.h - 1});
    double dash[2] = {1, 1};
    MSG(void, p, "setLineWidth:", 1.0);
    ((void (*)(id, SEL, const double *, i64, double))objc_msgSend)(p, sl("setLineDash:count:phase:"), dash, (i64)2, 0.0);
    MSG0(void, MSG0(id, (id)kls("NSColor"), "blackColor"), "setStroke");
    MSG0(void, p, "stroke");
}
/* realce: o window server do mOS não inverte pixels; cobre com a cor de seleção translúcida (o efeito visível) */
void NSHighlightRect(R r) {
    MSG0(void, cx_color(0.25, 0.50, 1.0, 0.35), "setFill");
    NSRectFillUsingOperation(r, 2 /* NSCompositingOperationSourceOver */);
}

/* ---- NSDrawBitmap: monta um RGBA a partir dos planos (8 bits por amostra; cinza, RGB ou CMYK, com ou sem alfa,
 * planar ou entrelaçado) e desenha a imagem no retângulo */
void *CGColorSpaceCreateDeviceRGB(void);
void CGColorSpaceRelease(void *s);
void *CGDataProviderCreateWithData(void *info, const void *data, size_t size, void (*release)(void *, const void *, size_t));
void CGDataProviderRelease(void *p);
void *CGImageCreate(size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr, const void *space, u32 info, void *prov, const void *dec, _Bool interp, int intent);
void CGImageRelease(void *i);
static void free_px(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }
i64 NSNumberOfColorComponents(id space);
void NSDrawBitmap(R rect, i64 w, i64 h, i64 bps, i64 spp, i64 bpp, i64 bpr, BOOL planar, BOOL alpha, id space, const unsigned char *const data[5]) {
    if (!data || !data[0] || w <= 0 || h <= 0 || w > 16384 || h > 16384 || spp <= 0 || spp > 5) return;
    if (bps != 8) return;   /* só 8 bits por amostra: o caso de todos os chamadores conhecidos */
    i64 color = spp - (alpha ? 1 : 0);
    if (bpp <= 0) bpp = planar ? 8 : spp * 8;
    if (bpr <= 0) bpr = planar ? w : w * (bpp / 8);
    BOOL cmyk = space && strstr(cx_cstr(space), "CMYK") != 0;
    BOOL black0 = space && strstr(cx_cstr(space), "Black") != 0;   /* "Black" = 1 é preto */
    u8 *px = malloc((size_t)(w * h * 4));
    if (!px) return;
    for (i64 y = 0; y < h; y++) {
        for (i64 x = 0; x < w; x++) {
            u8 s[5] = {0, 0, 0, 0, 255};
            for (i64 k = 0; k < spp; k++) {
                if (planar) s[k] = data[k] ? data[k][y * bpr + x] : 0;
                else s[k] = data[0][y * bpr + x * (bpp / 8) + k];
            }
            u8 r, g, b, a = alpha ? s[color] : 255;
            if (color >= 4 && cmyk) {
                int K = s[3];
                r = (u8)((255 - s[0]) * (255 - K) / 255); g = (u8)((255 - s[1]) * (255 - K) / 255); b = (u8)((255 - s[2]) * (255 - K) / 255);
            } else if (color >= 3) { r = s[0]; g = s[1]; b = s[2]; }
            else { u8 v = black0 ? (u8)(255 - s[0]) : s[0]; r = g = b = v; }
            u8 *o = px + (y * w + x) * 4;
            o[0] = r; o[1] = g; o[2] = b; o[3] = a;
        }
    }
    void *cs = CGColorSpaceCreateDeviceRGB();
    void *prov = CGDataProviderCreateWithData(0, px, (size_t)(w * h * 4), free_px);
    if (!prov) { free(px); CGColorSpaceRelease(cs); return; }
    /* kCGImageAlphaLast (3) com alfa, kCGImageAlphaNoneSkipLast (5) sem: bytes R, G, B, A na memória */
    void *cg = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4, cs, alpha ? 3u : 5u, prov, 0, 1, 0);
    CGDataProviderRelease(prov);
    CGColorSpaceRelease(cs);
    if (!cg) return;
    id img = ((id (*)(id, SEL, void *, S))objc_msgSend)(MSG0(id, (id)kls("NSImage"), "alloc"), sl("initWithCGImage:size:"), cg, (S){(double)w, (double)h});
    CGImageRelease(cg);
    if (!img) return;
    ((void (*)(id, SEL, R, R, u64, double))objc_msgSend)(img, sl("drawInRect:fromRect:operation:fraction:"), rect, (R){0, 0, 0, 0}, (u64)2, 1.0);
    objc_release(img);
}

/* ---- leitura e cópia de pixels. O window server do mOS recebe comandos de desenho e não devolve pixels da janela;
 * num contexto de bitmap (lockFocus num NSImage, NSGraphicsContext de um NSBitmapImageRep ou CGBitmapContext) os
 * pixels estão na memória e as duas funções trabalham de verdade. Na janela, NSReadPixel devolve nil (o valor de
 * falha da API) e NSCopyBits não tem de onde copiar. */
int cx_bm_is(const void *c);
void *CGBitmapContextGetData(void *c);
size_t CGBitmapContextGetWidth(void *c);
size_t CGBitmapContextGetHeight(void *c);
size_t CGBitmapContextGetBytesPerRow(void *c);
typedef struct { double a, b, c, d, tx, ty; } AT;
AT CGContextGetCTM(void *c);
static void *cur_bitmap(void) {
    id gc = MSG0(id, (id)kls("NSGraphicsContext"), "currentContext");
    void *cg = gc && responds(gc, "CGContext") ? MSG0(void *, gc, "CGContext") : 0;   /* também descarrega o que foi gravado */
    return cg && cx_bm_is(cg) && CGBitmapContextGetData(cg) ? cg : 0;
}
static BOOL dev_px(void *cg, P p, i64 *x, i64 *y) {
    AT t = CGContextGetCTM(cg);
    double dx = t.a * p.x + t.c * p.y + t.tx, dy = t.b * p.x + t.d * p.y + t.ty;
    i64 w = (i64)CGBitmapContextGetWidth(cg), h = (i64)CGBitmapContextGetHeight(cg);
    i64 ix = (i64)dx, iy = h - 1 - (i64)dy;   /* a linha 0 da memória é o topo */
    if (ix < 0 || iy < 0 || ix >= w || iy >= h) return NO;
    *x = ix; *y = iy;
    return YES;
}
id NSReadPixel(P p) {
    void *cg = cur_bitmap();
    i64 x, y;
    if (!cg || !dev_px(cg, p, &x, &y)) return 0;
    const u8 *px = (const u8 *)CGBitmapContextGetData(cg) + y * (i64)CGBitmapContextGetBytesPerRow(cg) + x * 4;
    double a = px[3] / 255.0;
    if (a <= 0) return MSG(id, (id)kls("NSColor"), "colorWithDeviceRed:green:blue:alpha:", 0.0, 0.0, 0.0, 0.0);
    /* RGBA pré-multiplicado (o formato dos bitmaps do mOS): volta para a cor reta */
    double r = px[0] / 255.0 / a, g = px[1] / 255.0 / a, b = px[2] / 255.0 / a;
    return MSG(id, (id)kls("NSColor"), "colorWithDeviceRed:green:blue:alpha:", r > 1 ? 1.0 : r, g > 1 ? 1.0 : g, b > 1 ? 1.0 : b, a);
}
void NSCopyBits(i64 gstate, R src, P dst) {
    (void)gstate;   /* 0 = o contexto corrente, o único que o mOS sabe ler */
    void *cg = cur_bitmap();
    if (!cg || src.w <= 0 || src.h <= 0) return;
    i64 sx, sy, dx, dy;
    /* canto inferior esquerdo de cada retângulo em pixels (a linha de memória cresce para baixo) */
    if (!dev_px(cg, (P){src.x, src.y}, &sx, &sy) || !dev_px(cg, dst, &dx, &dy)) return;
    i64 W = (i64)CGBitmapContextGetWidth(cg), H = (i64)CGBitmapContextGetHeight(cg), bpr = (i64)CGBitmapContextGetBytesPerRow(cg);
    i64 w = (i64)src.w, h = (i64)src.h;
    u8 *base = CGBitmapContextGetData(cg);
    u8 *tmp = malloc((size_t)(w * h * 4));
    if (!tmp) return;
    for (i64 r = 0; r < h; r++) {
        i64 ys = sy - r;
        for (i64 c = 0; c < w; c++) {
            i64 xs = sx + c;
            u8 *o = tmp + (r * w + c) * 4;
            if (xs < 0 || ys < 0 || xs >= W || ys >= H) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
            memcpy(o, base + ys * bpr + xs * 4, 4);
        }
    }
    for (i64 r = 0; r < h; r++) {
        i64 yd = dy - r;
        if (yd < 0 || yd >= H) continue;
        for (i64 c = 0; c < w; c++) {
            i64 xd = dx + c;
            if (xd < 0 || xd >= W) continue;
            memcpy(base + yd * bpr + xd * 4, tmp + (r * w + c) * 4, 4);
        }
    }
    free(tmp);
}

/* ---- janelas: a lista vem do NSApp, em ordem de frente para trás, só as visíveis (como o window server conta) */
static id visible_windows(void) {
    id out = MSG0(id, (id)kls("NSMutableArray"), "array");
    id ws = NSApp && responds(NSApp, "orderedWindows") ? MSG0(id, NSApp, "orderedWindows") : NSApp ? MSG0(id, NSApp, "windows") : 0;
    u64 n = ws ? MSG0(u64, ws, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id w = MSG(id, ws, "objectAtIndex:", i);
        if (!responds(w, "isVisible") || MSG0(BOOL, w, "isVisible")) MSG(void, out, "addObject:", w);
    }
    return out;
}
void NSCountWindows(i64 *count) { if (count) *count = (i64)MSG0(u64, visible_windows(), "count"); }
/* contexto = processo: o mOS só conhece as janelas deste app */
void NSCountWindowsForContext(i64 context, i64 *count) { (void)context; NSCountWindows(count); }
void NSWindowList(i64 size, i64 list[]) {
    id ws = visible_windows();
    u64 n = MSG0(u64, ws, "count");
    for (i64 i = 0; list && i < size; i++) list[i] = (u64)i < n ? MSG0(i64, MSG(id, ws, "objectAtIndex:", (u64)i), "windowNumber") : 0;
}
void NSWindowListForContext(i64 context, i64 size, i64 list[]) { (void)context; NSWindowList(size, list); }
/* "não devolve nada útil desde o 10.0" (header): zera as saídas e responde sucesso */
i64 NSGetWindowServerMemory(i64 context, i64 *virt, i64 *backing, id *dump) {
    (void)context;
    if (virt) *virt = 0;
    if (backing) *backing = 0;
    if (dump) *dump = cx_str("");
    return 0;
}

/* ---- tipos de pasteboard por extensão de arquivo (o formato legado do AppKit) */
static const char FN_PREFIX[] = "NSTypedFilenamesPboardType:";
static const char FC_PREFIX[] = "NSTypedFileContentsPboardType:";
static id prefixed(const char *pre, id ext) {
    if (!ext) return 0;
    const char *e = cx_cstr(ext);
    u64 n = strlen(pre) + strlen(e) + 1;
    char *b = malloc(n);
    if (!b) return 0;
    snprintf(b, n, "%s%s", pre, e);
    id s = cx_str(b);
    free(b);
    return s;
}
id NSCreateFilenamePboardType(id fileType) { id s = prefixed(FN_PREFIX, fileType); return s ? objc_retain(s) : 0; }   /* "Create": +1 */
id NSCreateFileContentsPboardType(id fileType) { id s = prefixed(FC_PREFIX, fileType); return s ? objc_retain(s) : 0; }
id NSGetFileType(id pboardType) {
    if (!pboardType) return 0;
    const char *t = cx_cstr(pboardType);
    if (!strncmp(t, FN_PREFIX, sizeof FN_PREFIX - 1)) return cx_str(t + sizeof FN_PREFIX - 1);
    if (!strncmp(t, FC_PREFIX, sizeof FC_PREFIX - 1)) return cx_str(t + sizeof FC_PREFIX - 1);
    return 0;
}
id NSGetFileTypes(id pboardTypes) {
    u64 n = pboardTypes ? MSG0(u64, pboardTypes, "count") : 0;
    id out = MSG0(id, (id)kls("NSMutableArray"), "array");
    for (u64 i = 0; i < n; i++) {
        id t = NSGetFileType(MSG(id, pboardTypes, "objectAtIndex:", i));
        if (t && !MSG(BOOL, out, "containsObject:", t)) MSG(void, out, "addObject:", t);
    }
    return MSG0(u64, out, "count") ? out : 0;
}

/* ---- espaço de cor e profundidade */
i64 NSNumberOfColorComponents(id space) {
    if (!space) return 0;
    const char *s = cx_cstr(space);
    if (strstr(s, "White") || strstr(s, "Black")) return 1;
    if (strstr(s, "RGB")) return 3;
    if (strstr(s, "CMYK")) return 4;
    return 0;   /* NSNamedColorSpace, NSPatternColorSpace, NSCustomColorSpace: sem componentes */
}
BOOL NSPlanarFromDepth(int depth) { (void)depth; return NO; }   /* nenhuma profundidade do mOS é planar */

/* ---- estilo de interface: só existe o do Mac (NSMacintoshInterfaceStyle = 3) */
i64 NSInterfaceStyleForKey(id key, id responder) {
    (void)key;
    if (responder && responds(responder, "interfaceStyle")) { i64 s = MSG0(i64, responder, "interfaceStyle"); if (s) return s; }
    return 3;
}

/* ---- painéis de alerta relativos a uma janela: o alerta modal do app, como o NSRunAlertPanel (a janela só diz
 * de qual documento ele trata) */
static i64 run_rel(id title, id fmt, id def, id alt, id other, id win, int style, va_list ap) {
    id msg = fmt ? cx_str_vfmt(fmt, ap) : 0;
    id al = MSG0(id, MSG0(id, (id)kls("NSAlert"), "alloc"), "init");
    if (!al) return -1;
    if (title) MSG(void, al, "setMessageText:", title);
    if (msg) MSG(void, al, "setInformativeText:", msg);
    MSG(id, al, "addButtonWithTitle:", def ? def : cx_str("OK"));
    if (alt) MSG(id, al, "addButtonWithTitle:", alt);
    if (other) MSG(id, al, "addButtonWithTitle:", other);
    MSG(void, al, "setAlertStyle:", (i64)style);
    if (win && responds(win, "makeKeyAndOrderFront:")) MSG(void, win, "makeKeyAndOrderFront:", (id)0);
    i64 r = MSG0(i64, al, "runModal");
    objc_release(al);
    /* NSAlertDefaultReturn 1, NSAlertAlternateReturn 0, NSAlertOtherReturn -1 */
    return r == 1000 ? 1 : r == 1001 ? (alt ? 0 : -1) : r == 1002 ? -1 : 0;
}
i64 NSRunAlertPanelRelativeToWindow(id title, id fmt, id def, id alt, id other, id win, ...) {
    va_list ap; va_start(ap, win); i64 r = run_rel(title, fmt, def, alt, other, win, 1, ap); va_end(ap); return r;
}
i64 NSRunInformationalAlertPanelRelativeToWindow(id title, id fmt, id def, id alt, id other, id win, ...) {
    va_list ap; va_start(ap, win); i64 r = run_rel(title, fmt, def, alt, other, win, 1, ap); va_end(ap); return r;
}
i64 NSRunCriticalAlertPanelRelativeToWindow(id title, id fmt, id def, id alt, id other, id win, ...) {
    va_list ap; va_start(ap, win); i64 r = run_rel(title, fmt, def, alt, other, win, 2, ap); va_end(ap); return r;
}

/* ---- acessibilidade */
extern const void *NSAccessibilityException;
/* NSAccessibilityException com o código kAXErrorIllegalArgument em NSAccessibilityErrorCodeExceptionInfo */
void NSAccessibilityRaiseBadArgumentException(id element, id attribute, id value) {
    (void)value;
    id info = MSG(id, (id)kls("NSDictionary"), "dictionaryWithObject:forKey:", cx_num_i(-25201), (id)NSAccessibilityErrorCodeExceptionInfo);
    char reason[256];
    snprintf(reason, sizeof reason, "valor inválido para o atributo %s de %s", attribute ? cx_cstr(attribute) : "(nil)",
             element ? class_getName(object_getClass(element)) : "(nil)");
    id e = MSG(id, (id)kls("NSException"), "exceptionWithName:reason:userInfo:", (id)NSAccessibilityException, cx_str(reason), info);
    MSG0(void, e, "raise");
}
/* o mOS não tem leitor de tela externo que capture a tela; o sinal fica guardado e a chamada dá certo */
static BOOL g_ax_protected;
BOOL NSAccessibilitySetMayContainProtectedContent(BOOL flag) { g_ax_protected = flag; return YES; }
BOOL cx_ax_may_contain_protected_content(void) { return g_ax_protected; }
