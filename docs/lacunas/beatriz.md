# Lacunas de Beatriz (AppKit)

Símbolos que os apps do corpus importam e o mOS não exporta, na frente de Beatriz (AppKit) (`TIME.md`).
Ordenados pelo número de apps que pedem o símbolo. Gerado por `tools/corpus/harness.py donos`.

**187** símbolos distintos.

## Situação em 13 dez. 2026 (branch `claude/pend-beatriz`)

A tabela abaixo é a medição de 17 nov. 2026 e não foi regerada. Conferido símbolo a símbolo contra o
`build/libSystem.mos` de referência (leitor ELF próprio) e contra o fonte:

| Grupo | Símbolos | Situação |
|---|---:|---|
| Já exportados pelo libSystem de referência | 28 | nada a fazer (a lista é anterior a eles) |
| C/ObjC já no fonte, mais novo que a referência (`appkit_sdk_consts.c`, `classes_corpus.c`) | 17 | nada a fazer |
| C/ObjC que não existiam em lugar nenhum | 88 | implementados nesta branch (abaixo) |
| Swift (`libswiftAppKit.dylib` e `Accessibility.framework`) | 54 | implementados ou já presentes no fonte Swift (abaixo) |

Onde foi cada um dos 88 de C/ObjC:

| Arquivo | O que entrou | Comportamento |
|---|---|---|
| `cui.c` | 34 `kCUI*` (chaves e valores do `CUIDraw`) | real: o `CUIDraw` desenha switch (trilho, botão, rótulo), stepper (`littlearrows`), canto da rolagem, `maskOnly`, estado de apresentação inativo. Os **valores** das strings são do mOS, não conferidos num Mac |
| `appkit_scroll_core.c` + `appkit_privado.c` | `_NSScrollingMomentumCalculator`, `_NSScrollingPredominantAxisFilter`, `_NSElasticDeltaForTimeDelta`, `_NSElasticDeltaForReboundDelta`, `_NSReboundDeltaForElasticDelta`, `NSScrollerImp`, `NSScrollerImpPair` | real: inércia com decaimento exponencial e destino ajustável, trava de eixo, borracha (mola amortecida e curva de resistência), geometria e desenho da barra de rolagem. O par de barras guarda estado; as animações das barras sobrepostas não existem (o mOS usa o estilo clássico). Os números da física são do mOS |
| `appkit_privado.c` | `_NSRecommendedScrollerStyle` (= `+[NSScroller preferredScrollerStyle]`), `_NSPathForSystemFramework`, `NSDrawMenuBackground`, `NSInitializeCGFocusRingStyleForTime` (só a ordem do anel), `-[NSWindow windowRef]`/`initWithWindowRef:` | real; `_NSResetKillRingOperationFlag` é stub (o mOS não tem kill ring) |
| `appkit_privado.c` | `NSColorPopoverController`, `NSPopoverColorWell`, `NSServicesRolloverButtonCell`, `NSTextTouchBarItemController`, `NSToolbarItemViewer`, `NSToolbarView` | stub: subclasses sem comportamento próprio além da superclasse |
| `appkit_ax.c` | `NSAccessibilityCreateAXUIElementRef`, `NSAccessibilityHandleFocusChanged`, `NSAccessibilityUnregisterUniqueIdForUIElement`, `kAXInterface{ReduceMotion,IncreaseContrast,DifferentiateWithoutColor}Key` | real (elemento AX do objeto, aviso de foco, tabela de ids) |
| `appkit_ax.c` | `_AXGetClientForCurrentRequestUntrusted`, `_AXUIElementUseSecondaryAXThread`, `_AXUIElementNotifyProcessSuspendStatus` | stub honesto: o transporte AX do mOS não identifica o cliente nem tem thread AX à parte |
| `ax_chart.c` | `AXChartDescriptor`, `AXDataSeriesDescriptor`, `AXDataPoint`, `AXDataPointValue`, `AXNumericDataAxisDescriptor`, `AXCategoricalDataAxisDescriptor`, `-[NSObject accessibilityChartDescriptor]` | real como objetos de valor; o servidor AX **não** publica o descritor para os clientes |
| `appkit_consts.c` | 7 `NSTextListMarker*`, `NSConvertedDocumentAttribute`, `NSUnderlineStrikethroughMask` (e `NSUnderlineByWordMask` corrigido: era NSString, é NSUInteger `0x8000`) | valores do SDK |
| `appkit_print.c` | `PMPrintSettingsGetValue`, `PMGetPageFormatExtendedData`, `PMCopyPPDData`; e os stubs que só falhavam (`PMSetOrientation`, `PMGetOrientation`, `PMSet{First,Last}Page`, `PMSetCollate`, `PMSetDuplex`, `PMCopy{PageFormat,PrintSettings}`, `PMSessionValidate{PageFormat,PrintSettings}`, `PMPrintSettingsSetValue`, `PMSetPageFormatExtendedData`) saíram de `vscode_frameworks.c`/`corpus2.c` | real, sobre o dicionário do `NSPrintInfo`; o duplex fica gravado, mas a impressora PDF não imprime frente e verso |
| `ats.c` (novo) | `ATSFontFindFromName`, `ATSFontFindFromPostScriptName`, `ATSFontGetTable`, `ATSFontGetTableDirectory` | real: `ATSFontRef` = `0x41000000 \| face`, tabelas do kernel (`GUI_FONT`/`GF_TABLE`), diretório sfnt com checksums |
| `ats.c` | `ATSFontGetFileReference`, `ATSFontGetFontFamilyResource` | stub honesto: as fontes do mOS não têm FSRef nem recurso `FOND` (`fnfErr`, `resNotFound`) |
| `appkit_carbon2.c` | `IsWindowVisible` (o WindowRef do mOS é o NSWindow), `CoreDragGetCurrentDrag` (sessão/info do arrasto em curso, `appkit_input.c`) | real |
| `appkit_carbon2.c` | `CoreDragSetImage` | stub: aceita e ignora (a imagem é a do início do arrasto); a ordem dos argumentos depois do DragRef não foi conferida |
| `appkit_carbon.c` | `_RegisterApplication` | devolve o psn do processo atual |

Swift (54 símbolos): o `Accessibility.swift` já tinha `post()`, `Announcement(String)`, `LayoutChanged` e
`ScreenChanged` com os nomes certos; o framework x86_64 não aparecia no build de referência (só o arm64). Entraram o
escopo `AttributeScopes.AccessibilityAttributes` (`HeadingLevel`, `IncludesPunctuation`, `AnnouncementPriority` e mais
quatro), `Announcement`/`PageScrolled` com `AttributedString` e os inits Swift dos descritores de gráfico. No
`libswiftAppKit`: `font`, `cursor`, `underlineColor`, `underlineStyle` em `AppKitAttributes`,
`NSStackView.VisibilityPriority: _AppKitKitNumericRawRepresentable` e `NSStoryboard.instantiateController(identifier:creator:)`.
Os nomes dos atributos de acessibilidade (`"AXHeadingLevel"` etc.) são do mOS, não conferidos num Mac, e o AppKit não
os lê ao montar a árvore AX.

**Verificação:** cada `.c` mudado compilou sem aviso novo com o `zig cc` do libSystem em x86_64 e em arm64
(`-target x86_64-freestanding-none` e `arm64-apple-macos11-elf`); os 88 símbolos de C/ObjC aparecem nos objetos.
`userland/tests-appkit/scroll_host.c` (física da rolagem): 27/27 no host. Os overlays Swift compilaram com o
`swift-frontend` 6.4.2 do Xcode (x86_64 e arm64) contra o runtime Swift do build de referência, e os 54 símbolos Swift
saem nos `.o` (`nm`). **Não executado:** o build completo (`tools/build-mac.sh`), a ligação do libSystem inteiro, o
`machocheck` contra um libSystem novo e qualquer teste na VM.

| biblioteca | símbolo | apps | exemplos |
|---|---|---:|---|
| Accessibility.framework | `_$s13Accessibility01_A13NotificationsPAAE4postyyF` | 9 | coteditor, fluidvoice, macwhisper, microsoft-excel |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO12AnnouncementVAA01_A13NotificationsAAWP` | 9 | coteditor, fluidvoice, macwhisper, microsoft-excel |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO12AnnouncementVMa` | 9 | coteditor, fluidvoice, macwhisper, microsoft-excel |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO12AnnouncementVyAESScfC` | 9 | coteditor, fluidvoice, macwhisper, microsoft-excel |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h1yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h2yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h3yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h4yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h5yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0O2h6yA2JmFWC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0OMa` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0O0fG0OMn` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0OAA19AttributedStringKeyADMc` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV012HeadingLevelB0ON` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13ScreenChangedVAA01_A13NotificationsAAWP` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13ScreenChangedVMa` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13ScreenChangedVyAEypSgcfC` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineColorB0OAA19AttributedStringKeyADMc` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineColorB0OMn` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineColorB0ON` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineStyleB0OAA19AttributedStringKeyADMc` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineStyleB0OMn` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV014UnderlineStyleB0ON` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV04FontB0OAA19AttributedStringKeyADMc` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV04FontB0OMn` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV04FontB0ON` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV06CursorB0OAA19AttributedStringKeyADMc` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV06CursorB0OMn` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV06CursorB0ON` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV14underlineColorAF09UnderlinehB0Ovg` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV14underlineColorAF09UnderlinehB0OvpMV` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV14underlineStyleAF09UnderlinehB0Ovg` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV14underlineStyleAF09UnderlinehB0OvpMV` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV4fontAF04FontB0Ovg` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV4fontAF04FontB0OvpMV` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV6cursorAF06CursorB0Ovg` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_$s10Foundation15AttributeScopesO6AppKitE0dE10AttributesV6cursorAF06CursorB0OvpMV` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_NSFontDescriptorSystemDesignDefault` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_NSFontDescriptorSystemDesignMonospaced` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_OBJC_CLASS_$_NSAccessibilityCustomRotor` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_OBJC_CLASS_$_NSMediaLibraryBrowserController` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| AppKit.framework | `_NSAccessibilityAnnotationElement` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_NSAccessibilityAnnotationLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_NSAccessibilityAnnotationLocation` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_NSAccessibilityAutocorrectedTextAttribute` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_NSSpeechModeLiteral` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_NSSpeechModeNormal` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_OBJC_CLASS_$_NSAccessibilityCustomRotorItemResult` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_OBJC_CLASS_$_NSBrowserCell` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_OBJC_METACLASS_$_NSAccessibilityCustomRotor` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_OBJC_METACLASS_$_NSBrowserCell` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppKit.framework | `_$sSo29NSStackViewVisibilityPrioritya6AppKit01_efF23NumericRawRepresentableACMc` | 2 | microsoft-office, microsoft-powerpoint |
| AppKit.framework | `_NSAccessibilityPointInView` | 2 | microsoft-office, microsoft-powerpoint |
| AppKit.framework | `_NSConvertGlyphsToPackedGlyphs` | 2 | crossover, dropbox |
| AppKit.framework | `_OBJC_CLASS_$_NSScrubberSelectionView` | 2 | microsoft-office, microsoft-powerpoint |
| ApplicationServices.framework | `_CGPSConverterConvert` | 2 | mactex, mactex-no-gui |
| ApplicationServices.framework | `_CGPSConverterCreate` | 2 | mactex, mactex-no-gui |
| ApplicationServices.framework | `_PMPaperGetPrinterID` | 2 | microsoft-outlook, microsoft-word |
| ApplicationServices.framework | `_PMSetPageFormatExtendedData` | 2 | microsoft-outlook, microsoft-word |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV019IncludesPunctuationB0OAA19AttributedStringKeyADMc` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV019IncludesPunctuationB0ON` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV020AnnouncementPriorityB0O0fG0O4highyA2JmFWC` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV020AnnouncementPriorityB0O0fG0OMa` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV020AnnouncementPriorityB0O0fG0OMn` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV020AnnouncementPriorityB0OAA19AttributedStringKeyADMc` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV020AnnouncementPriorityB0ON` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO12AnnouncementVyAE10Foundation16AttributedStringVcfC` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13LayoutChangedVAA01_A13NotificationsAAWP` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13LayoutChangedVMa` | 1 | microsoft-outlook |
| Accessibility.framework | `_$s13Accessibility0A12NotificationO13LayoutChangedVyAEypSgcfC` | 1 | microsoft-outlook |
| Accessibility.framework | `_$sSo11AXDataPointC13AccessibilityE1x1y16additionalValues5labelABSS_SdSgSayAbCE5ValueOGSSSgtcfC` | 1 | microsoft-outlook |
| Accessibility.framework | `_$sSo17AXChartDescriptorC13AccessibilityE5title7summary5xAxis01yF014additionalAxes6seriesABSSSg_AJSo06AXDatafB0_pSo013AXNumericDatafB0CSgSaySoAK_pGSaySo0j6SeriesB0CGtcfC` | 1 | microsoft-outlook |
| Accessibility.framework | `_$sSo27AXNumericDataAxisDescriptorC13AccessibilityE5title5range17gridlinePositions24valueDescriptionProviderABSS_SNySdGSaySdGSSSdctcfC` | 1 | microsoft-outlook |
| Accessibility.framework | `_OBJC_CLASS_$_AXCategoricalDataAxisDescriptor` | 1 | microsoft-outlook |
| Accessibility.framework | `_OBJC_CLASS_$_AXChartDescriptor` | 1 | microsoft-outlook |
| Accessibility.framework | `_OBJC_CLASS_$_AXDataPoint` | 1 | microsoft-outlook |
| Accessibility.framework | `_OBJC_CLASS_$_AXDataSeriesDescriptor` | 1 | microsoft-outlook |
| Accessibility.framework | `_OBJC_CLASS_$_AXNumericDataAxisDescriptor` | 1 | microsoft-outlook |
| AppKit.framework | `_$sSo12NSStoryboardC6AppKitE21instantiateController10identifier7creatorxSS_xSgSo7NSCoderCcSgtSo06NSViewE0CRbzlF` | 1 | orion |
| AppKit.framework | `_$sSo12NSStoryboardC6AppKitE21instantiateController10identifier7creatorxSS_xSgSo7NSCoderCcSgtSo08NSWindowE0CRbzlF` | 1 | orion |
| AppKit.framework | `_NSAccessibilityCreateAXUIElementRef` | 1 | orion |
| AppKit.framework | `_NSAccessibilityHandleFocusChanged` | 1 | orion |
| AppKit.framework | `_NSAccessibilityUnregisterUniqueIdForUIElement` | 1 | orion |
| AppKit.framework | `_NSConvertedDocumentAttribute` | 1 | orion |
| AppKit.framework | `_NSDirectionalEdgeInsetsZero` | 1 | orion |
| AppKit.framework | `_NSDrawMenuBackground` | 1 | orion |
| AppKit.framework | `_NSInitializeCGFocusRingStyleForTime` | 1 | orion |
| AppKit.framework | `_NSPopUpMenuPopupButtonBounds` | 1 | orion |
| AppKit.framework | `_NSPopUpMenuPopupButtonLabelOffset` | 1 | orion |
| AppKit.framework | `_NSPopUpMenuPopupButtonSize` | 1 | orion |
| AppKit.framework | `_NSPopUpMenuPopupButtonWidget` | 1 | orion |
| AppKit.framework | `_NSTextCheckingInsertionPointKey` | 1 | orion |
| AppKit.framework | `_NSTextCheckingSuppressInitialCapitalizationKey` | 1 | orion |
| AppKit.framework | `_NSTextCompletionAttributeName` | 1 | orion |
| AppKit.framework | `_NSTextInsertionUndoableAttributeName` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerLowercaseHexadecimal` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerLowercaseLatin` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerOctal` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerUppercaseAlpha` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerUppercaseHexadecimal` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerUppercaseLatin` | 1 | orion |
| AppKit.framework | `_NSTextListMarkerUppercaseRoman` | 1 | orion |
| AppKit.framework | `_NSTouchBarDidExitCustomization` | 1 | orion |
| AppKit.framework | `_NSTouchBarWillEnterCustomization` | 1 | orion |
| AppKit.framework | `_NSUnderlineStrikethroughMask` | 1 | microsoft-outlook |
| AppKit.framework | `_NSWindowDidOrderOffScreenNotification` | 1 | orion |
| AppKit.framework | `_NSWindowWillOrderOffScreenNotification` | 1 | orion |
| AppKit.framework | `_NSWorkspaceLaunchConfigurationArchitecture` | 1 | microsoft-excel |
| AppKit.framework | `_OBJC_CLASS_$_NSColorPopoverController` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSComboButton` | 1 | github-copilot-for-xcode |
| AppKit.framework | `_OBJC_CLASS_$_NSDictionaryController` | 1 | microsoft-outlook |
| AppKit.framework | `_OBJC_CLASS_$_NSKeyboardShortcut` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSPopoverColorWell` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSScrollerImp` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSScrollerImpPair` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSServicesRolloverButtonCell` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSTextAlternatives` | 1 | affinity |
| AppKit.framework | `_OBJC_CLASS_$_NSTextPlaceholder` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSTextTouchBarItemController` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSToolbarItemViewer` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$_NSToolbarView` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$__NSScrollingMomentumCalculator` | 1 | orion |
| AppKit.framework | `_OBJC_CLASS_$__NSScrollingPredominantAxisFilter` | 1 | orion |
| AppKit.framework | `_OBJC_METACLASS_$_NSDictionaryController` | 1 | microsoft-outlook |
| AppKit.framework | `_OBJC_METACLASS_$_NSPopoverColorWell` | 1 | orion |
| AppKit.framework | `_OBJC_METACLASS_$_NSTextPlaceholder` | 1 | orion |
| AppKit.framework | `_OBJC_METACLASS_$_NSTextTouchBarItemController` | 1 | orion |
| AppKit.framework | `__NSElasticDeltaForReboundDelta` | 1 | orion |
| AppKit.framework | `__NSElasticDeltaForTimeDelta` | 1 | orion |
| AppKit.framework | `__NSPathForSystemFramework` | 1 | orion |
| AppKit.framework | `__NSReboundDeltaForElasticDelta` | 1 | orion |
| AppKit.framework | `__NSRecommendedScrollerStyle` | 1 | orion |
| AppKit.framework | `__NSResetKillRingOperationFlag` | 1 | orion |
| AppKit.framework | `__NSWindowDidChangeContentsHostedInLayerSurfaceNotification` | 1 | orion |
| AppKit.framework | `__NXSmartPaste` | 1 | orion |
| ApplicationServices.framework | `_ATSFontFindFromName` | 1 | affinity |
| ApplicationServices.framework | `_ATSFontFindFromPostScriptName` | 1 | affinity |
| ApplicationServices.framework | `_ATSFontGetFileReference` | 1 | affinity |
| ApplicationServices.framework | `_ATSFontGetFontFamilyResource` | 1 | affinity |
| ApplicationServices.framework | `_ATSFontGetTable` | 1 | affinity |
| ApplicationServices.framework | `_ATSFontGetTableDirectory` | 1 | affinity |
| ApplicationServices.framework | `_CoreDragGetCurrentDrag` | 1 | orion |
| ApplicationServices.framework | `_CoreDragSetImage` | 1 | orion |
| ApplicationServices.framework | `_PMCopyPPDData` | 1 | microsoft-word |
| ApplicationServices.framework | `_PMGetPageFormatExtendedData` | 1 | microsoft-word |
| ApplicationServices.framework | `_PMPrintSettingsGetValue` | 1 | microsoft-word |
| ApplicationServices.framework | `__AXGetClientForCurrentRequestUntrusted` | 1 | orion |
| ApplicationServices.framework | `__AXUIElementNotifyProcessSuspendStatus` | 1 | orion |
| ApplicationServices.framework | `__AXUIElementUseSecondaryAXThread` | 1 | orion |
| ApplicationServices.framework | `__RegisterApplication` | 1 | orion |
| ApplicationServices.framework | `_kAXInterfaceDifferentiateWithoutColorKey` | 1 | orion |
| ApplicationServices.framework | `_kAXInterfaceIncreaseContrastKey` | 1 | orion |
| ApplicationServices.framework | `_kAXInterfaceReduceMotionKey` | 1 | orion |
| Carbon.framework | `_IsWindowVisible` | 1 | crossover |
| CoreUI.framework | `_kCUIAnimationStartTimeKey` | 1 | orion |
| CoreUI.framework | `_kCUIAnimationTimeKey` | 1 | orion |
| CoreUI.framework | `_kCUIIsFlippedKey` | 1 | orion |
| CoreUI.framework | `_kCUIMaskOnlyKey` | 1 | orion |
| CoreUI.framework | `_kCUIOrientHorizontal` | 1 | orion |
| CoreUI.framework | `_kCUIOrientationKey` | 1 | orion |
| CoreUI.framework | `_kCUIPresentationStateActiveKey` | 1 | orion |
| CoreUI.framework | `_kCUIPresentationStateInactive` | 1 | orion |
| CoreUI.framework | `_kCUIPresentationStateKey` | 1 | orion |
| CoreUI.framework | `_kCUIScaleKey` | 1 | orion |
| CoreUI.framework | `_kCUISizeKey` | 1 | orion |
| CoreUI.framework | `_kCUISizeMini` | 1 | orion |
| CoreUI.framework | `_kCUISizeRegular` | 1 | orion |
| CoreUI.framework | `_kCUISizeSmall` | 1 | orion |
| CoreUI.framework | `_kCUIStateActive` | 1 | orion |
| CoreUI.framework | `_kCUIStateDisabled` | 1 | orion |
| CoreUI.framework | `_kCUIStateKey` | 1 | orion |
| CoreUI.framework | `_kCUIStatePressed` | 1 | orion |
| CoreUI.framework | `_kCUIUserInterfaceLayoutDirectionKey` | 1 | orion |
| CoreUI.framework | `_kCUIUserInterfaceLayoutDirectionLeftToRight` | 1 | orion |
| CoreUI.framework | `_kCUIUserInterfaceLayoutDirectionRightToLeft` | 1 | orion |
| CoreUI.framework | `_kCUIValueKey` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetButtonComboBox` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetButtonLittleArrows` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetKey` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetProgressBar` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetProgressIndeterminateBar` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetScrollBarTrackCorner` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetSwitchBorder` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetSwitchFill` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetSwitchFillMask` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetSwitchKnob` | 1 | orion |
| CoreUI.framework | `_kCUIWidgetSwitchOnOffLabel` | 1 | orion |
