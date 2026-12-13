# Lacunas de Natalia (serviços e segurança)

Símbolos que os apps do corpus importam e o mOS não exporta, na frente de Natalia (serviços e segurança) (`TIME.md`).
Ordenados pelo número de apps que pedem o símbolo. Gerado por `tools/corpus/harness.py donos`.

**1085** símbolos distintos.

> Situação em 13 dez. (sem nova medição do corpus): os itens de C desta lista estão no libSystem, o ExtensionKit e boa
> parte do AppIntents e do CloudKit em Swift entraram. O que foi feito, onde foi verificado e o que falta está em
> [servicos-seguranca-plano.md](../servicos-seguranca-plano.md#lacunas-do-corpus-13-dez). A tabela abaixo continua a
> de 17 nov. até o `harness.py donos` rodar de novo.

| biblioteca | símbolo | apps | exemplos |
|---|---|---:|---|
| AppIntents.framework | `_$s10AppIntents09_SupportsA12DependenciesMp` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentMp` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP04openA7WhenRunSbvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP11descriptionAA0C11DescriptionVSgvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP13PerformResultAC_AA0cE0Tn` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP14SummaryContentAC_AA09ParameterD0Tn` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP16parameterSummary0E7ContentQzvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP20authenticationPolicyAA0c14AuthenticationE0OvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP5title10Foundation23LocalizedStringResourceVvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP7perform13PerformResultQzyYaKFTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAA09_SupportsA12DependenciesTb` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAA24PersistentlyIdentifiableTb` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE20authenticationPolicyAA0c14AuthenticationE0OvgZ` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPxycfCTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12IntentDialogVMa` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12IntentDialogVMn` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents21IntentResultContainerVMn` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents24PersistentlyIdentifiableMp` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents24PersistentlyIdentifiableP20persistentIdentifierSSvgZTq` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s13PerformResult10AppIntents0C6IntentPTl` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s14SummaryContent10AppIntents0C6IntentPTl` | 22 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE20persistentIdentifierSSvgZ` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12IntentResultMp` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC12wrappedValuexvg` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCMn` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents23InputConnectionBehaviorO7defaultyA2CmFWC` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents23InputConnectionBehaviorOMa` | 21 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE11descriptionAA0C11DescriptionVSgvgZ` | 20 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A5ValueMp` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A5ValuePAA07_IntentC0Tb` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A5ValuePAA24PersistentlyIdentifiableTb` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A5ValuePAA24TypeDisplayRepresentableTb` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12_IntentValueMp` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12_IntentValueP0D4TypeAC_AaBTn` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12_IntentValueP13SpecificationAC_AA08ResolverE0Tn` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12_IntentValueP13UnwrappedTypeAC_AaBTn` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents12_IntentValueP28defaultResolverSpecification0G0QzvgZTq` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents24PersistentlyIdentifiablePAAE20persistentIdentifierSSvgZ` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents24TypeDisplayRepresentableMp` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents24TypeDisplayRepresentableP04typeD14RepresentationAA0cdG0VvgZTq` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s13Specification10AppIntents12_IntentValuePTl` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s13UnwrappedType10AppIntents12_IntentValuePTl` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s9ValueType10AppIntents07_IntentA0PTl` | 19 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentP14isDiscoverableSbvgZTq` | 18 | bartender, bbedit, codexbar, coteditor |
| AppIntents.framework | `_$s10AppIntents21IntentResultContainerVyxq_q0_q1_GAA0cD0AAMc` | 18 | bartender, bbedit, codexbar, coteditor |
| AppIntents.framework | `_$s10AppIntents12IntentResultPAAE6resultAA0cD9ContainerVys5NeverOA3HGyAIRszrlFZ` | 17 | bartender, bbedit, codexbar, coteditor |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC14projectedValueACyxGvg` | 17 | bartender, bbedit, betterdisplay, codexbar |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE14isDiscoverableSbvgZ` | 16 | bartender, bbedit, codexbar, coteditor |
| AppIntents.framework | `_$s10AppIntents16ParameterSummaryMp` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5ImageVMa` | 16 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5ImageVMn` | 16 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5title8subtitle5imageAC10Foundation23LocalizedStringResourceV_AISgAC5ImageVSgtcfC` | 16 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryVMn` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryVyxGAA0dE0AAMc` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV0E13InterpolationV06appendF0yyqd_0_AA12_IntentValueRd__s8SendableRd__s7KeyPathCyxAA0hC0Cyqd__GGRbd_0_r0_lF` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV0E13InterpolationV13appendLiteralyySSF` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV0E13InterpolationV15literalCapacity18interpolationCountAEyx_GSi_SitcfC` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV0E13InterpolationVMn` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV19stringInterpolationACyxGAC0eG0Vyx_G_tcfC` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringVMn` | 16 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents25TypeDisplayRepresentationV4name13numericFormatAC10Foundation23LocalizedStringResourceV_AHSgtcfC` | 16 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents25TypeDisplayRepresentationVMa` | 16 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityMp` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityP12DefaultQueryAC_AA0cE0Tn` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityP12defaultQuery07DefaultE0QzvgZTq` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityP2IDs12IdentifiableP_AA0C21IdentifierConvertibleTn` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityPAA0A5ValueTb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityPAA20DisplayRepresentableTb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityPAAE28defaultResolverSpecificationAA05EmptyeF0VyxGvgZ` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6EntityPs12IdentifiableTb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents20DisplayRepresentableMp` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents20DisplayRepresentablePAA04TypecD0Tb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents20DisplayRepresentablePAA08InstancecD0Tb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents26EmptyResolverSpecificationVMn` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents26EmptyResolverSpecificationVyxGAA0dE0AAMc` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents28InstanceDisplayRepresentableMp` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents28InstanceDisplayRepresentableP10Foundation40CustomLocalizedStringResourceConvertibleTb` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents28InstanceDisplayRepresentableP21displayRepresentationAA0dG0VvgTq` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents28InstanceDisplayRepresentablePAAE23localizedStringResource10Foundation09LocalizedgH0Vvg` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s12DefaultQuery10AppIntents0C6EntityPTl` | 14 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryMp` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryP0C0AC_AA0aC0Tn` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryP17suggestedEntities6ResultQzyYaKFTq` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryP8entities3forSay0C0QzGSayAF_2IDQZG_tYaKFTq` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAA22DynamicOptionsProviderTb` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAA24PersistentlyIdentifiableTb` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAAE7results6ResultQzyYaKF` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAAE7results6ResultQzyYaKFTu` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPxycfCTq` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderMp` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderP12DefaultValueAC_AA07_IntentG0Tn` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderP13defaultResult12DefaultValueQzSgyYaFTq` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderP6ResultAC_AA17ResultsCollectionTn` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderP7results6ResultQzyYaKFTq` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderPAA09_SupportsA12DependenciesTb` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderPAAE13defaultResult12DefaultValueQzSgyYaF` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22DynamicOptionsProviderPAAE13defaultResult12DefaultValueQzSgyYaFTu` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryV_5tableACyxGAA0dE6StringVyxG_SSSgtcfC` | 13 | bartender, bbedit, ghostty, maccy |
| AppIntents.framework | `_$s12DefaultValue10AppIntents22DynamicOptionsProviderPTl` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s6Entity10AppIntents0A5QueryPTl` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s6Result10AppIntents22DynamicOptionsProviderPTl` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$sSayxG10AppIntents17ResultsCollectionA2B12_IntentValueRzlMc` | 13 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE04openA7WhenRunSbvgZ` | 12 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE16parameterSummaryQrvgZ` | 12 | bartender, codexbar, coteditor, displaylink |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE16parameterSummaryQrvpZQOMQ` | 12 | bartender, codexbar, coteditor, displaylink |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC12wrappedValuexvs` | 12 | bbedit, betterdisplay, codexbar, displaylink |
| StoreKit.framework | `_$s8StoreKit11TransactionVMa` | 12 | bartender, caskhub, coteditor, duckduckgo |
| StoreKit.framework | `_$s8StoreKit11TransactionVMn` | 12 | bartender, caskhub, coteditor, duckduckgo |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOMn` | 12 | bartender, caskhub, coteditor, duckduckgo |
| AppIntents.framework | `_$s10AppIntents0A4EnumMp` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumP8RawValueSY_s25LosslessStringConvertibleTn` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumPAA0A5ValueTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumPAA26StaticDisplayRepresentableTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumPAAE28defaultResolverSpecificationQrvgZ` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumPAAE28defaultResolverSpecificationQrvpZQOMQ` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents0A4EnumPSYTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents12IntentResultPAAE6result5valueAA0cD9ContainerVyqd__s5NeverOA2IGqd___tAJRszAA01_C5ValueRd__lFZ` | 11 | bartender, bbedit, betterdisplay, displaylink |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A4Enum9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehavior15supportedValuesACyxG10Foundation23LocalizedStringResourceV_AQSg09UnwrappedG0QzSgYtAA0cL0VSgAxA05InputoP0OYtSayAFGtcfC` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationVMa` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationVMn` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentableMp` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentableP04caseD15RepresentationsSDyxAA0D14RepresentationVGvgZTq` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentableP10Foundation40CustomLocalizedStringResourceConvertibleTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentablePAAE23localizedStringResource10Foundation09LocalizedgH0Vvg` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentablePSHTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents24CaseDisplayRepresentablePs0C8IterableTb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents26StaticDisplayRepresentableMp` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents26StaticDisplayRepresentablePAA04CasedE0Tb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents26StaticDisplayRepresentablePAA04TypedE0Tb` | 11 | bbedit, betterdisplay, codexbar, ghostty |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11countryCodeSSvg` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit10StorefrontVMa` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV13AsyncIteratorV4nextAA18VerificationResultOyACGSgyYaF` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV13AsyncIteratorV4nextAA18VerificationResultOyACGSgyYaFTu` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV13AsyncIteratorVMa` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV17makeAsyncIteratorAE0fG0VyF` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsVMa` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV6finishyyYaF` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV6finishyyYaFTu` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV7updatesAC12TransactionsVvgZ` | 11 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO0C5ErrorOMn` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseResultO13userCancelledyA2EmFWC` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseResultO7pendingyA2EmFWC` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseResultO7successyAeA012VerificationE0OyAA11TransactionVGcAEmFWC` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseResultOMa` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductVMa` | 11 | bartender, coteditor, duckduckgo, macwhisper |
| AppIntents.framework | `_$s10AppIntents12ReturnsValueMp` | 10 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV13stringLiteralACSS_tcfC` | 10 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents21IntentResultContainerVyxq_q0_q1_GAA12ReturnsValueAAMc` | 10 | bartender, bbedit, betterdisplay, ghostty |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO13userCancelledyA2CmFWC` | 10 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorOMa` | 10 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV14revocationDate10Foundation0E0VSgvg` | 10 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV9productIDSSvg` | 10 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV12subscriptionAC16SubscriptionInfoVSgvg` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV17introductoryOfferAC0dG0VSgvg` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoVMa` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoVMn` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferVMa` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferVMn` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV2idSSvg` | 10 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV5priceSo9NSDecimalavg` | 10 | bartender, coteditor, duckduckgo, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductVMn` | 10 | bartender, coteditor, duckduckgo, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseV19StringInterpolationV06appendF0yyAA0acD5TokenOF` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseV19StringInterpolationV13appendLiteralyySSF` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseV19StringInterpolationV15literalCapacity18interpolationCountAEyx_GSi_SitcfC` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseV19StringInterpolationVMn` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseV19stringInterpolationACyxGAC06StringF0Vyx_G_tcfC` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A14ShortcutPhraseVMn` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A17ShortcutsProviderMp` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A17ShortcutsProviderP03appC0SayAA0A8ShortcutVGvgZTq` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A17ShortcutsProviderP17shortcutTileColorAA08ShortcutfG0OvgZTq` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A19ShortcutPhraseTokenO15applicationNameyA2CmFWC` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A19ShortcutPhraseTokenOMa` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A8ShortcutVMa` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents0A8ShortcutVMn` | 9 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyC12wrappedValuexvs` | 9 | bartender, ghostty, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAASS9ValueTypeRtzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC` | 9 | bartender, ghostty, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCMn` | 9 | bartender, ghostty, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCAASb9ValueTypeRtzrlE5title11description7default11displayName07requestE6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_AOSg09UnwrappedF0QzSgYtSbAAE0c7DisplayK0VSgAA0cM0VSgAA05InputoP0OYttcfC` | 9 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$s10AppIntents17EntityStringQueryMp` | 9 | bartender, ghostty, macwhisper, microsoft-excel |
| AppIntents.framework | `_$s10AppIntents17EntityStringQueryP8entities8matching6ResultQzSS_tYaKFTq` | 9 | bartender, ghostty, macwhisper, microsoft-excel |
| AppIntents.framework | `_$s10AppIntents17EntityStringQueryPAA0cE0Tb` | 9 | bartender, ghostty, macwhisper, microsoft-excel |
| AppIntents.framework | `_$sSb10AppIntentsE17IntentDisplayNameVMa` | 9 | bartender, bbedit, betterdisplay, ghostty |
| AppIntents.framework | `_$sSb10AppIntentsE17IntentDisplayNameVMn` | 9 | bartender, bbedit, betterdisplay, ghostty |
| StoreKit.framework | `_$s8StoreKit10StorefrontV7currentACSgvgZ` | 9 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit10StorefrontV7currentACSgvgZTu` | 9 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit10StorefrontVMn` | 9 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV10originalIDs6UInt64Vvg` | 9 | caskhub, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV14expirationDate10Foundation0E0VSgvg` | 9 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV19subscriptionGroupIDSSSgvg` | 9 | bartender, caskhub, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionVMa` | 9 | bartender, coteditor, duckduckgo, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionVMn` | 9 | bartender, coteditor, duckduckgo, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionVSHAAMc` | 9 | bartender, coteditor, duckduckgo, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV19subscriptionGroupIDSSvg` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusVMa` | 9 | bartender, coteditor, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusVMn` | 9 | bartender, coteditor, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV6periodAC0D6PeriodVvg` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO3dayyA2GmFWC` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitOMa` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4unitAE4UnitOvg` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV5valueSivg` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodVMa` | 9 | bartender, duckduckgo, macwhisper, microsoft-excel |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyC12wrappedValuexvg` | 8 | bartender, ghostty, macwhisper, microsoft-excel |
| AppIntents.framework | `_$sSS10AppIntents27EntityIdentifierConvertibleAAWP` | 8 | bartender, betterdisplay, codexbar, displaylink |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsVMa` | 8 | bbedit, betterdisplay, coteditor, displaylink |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsVMn` | 8 | bbedit, betterdisplay, coteditor, displaylink |
| FinderSync.framework | `_OBJC_CLASS_$_FIFinderSyncController` | 8 | bettertouchtool, dropbox, google-drive, keka |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO07networkC0yAC10Foundation8URLErrorVcACmFWC` | 8 | bartender, coteditor, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorOMn` | 8 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorOs0C0AAMc` | 8 | bartender, coteditor, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV10unfinishedAC12TransactionsVvgZ` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV19currentEntitlementsAC12TransactionsVvgZ` | 8 | bartender, duckduckgo, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit11TransactionV2ids6UInt64Vvg` | 8 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeVMa` | 8 | bartender, caskhub, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeVMn` | 8 | bartender, caskhub, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeVSQAAMc` | 8 | bartender, caskhub, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit11TransactionV9offerTypeAC05OfferE0VSgvg` | 8 | bartender, caskhub, macwhisper, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV15appAccountTokenyAE10Foundation4UUIDVFZ` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionVSQAAMc` | 8 | bartender, coteditor, duckduckgo, microsoft-excel |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11periodCountSivg` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV2idSSSgvg` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV5priceSo9NSDecimalavg` | 8 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO4weekyA2GmFWC` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO4yearyA2GmFWC` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO5monthyA2GmFWC` | 8 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCAASS9ValueTypeRtzrlE5title11description7default12inputOptions07requestE6Dialog0J18ConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_AOSg09UnwrappedF0QzSgYtSSAAE0c5InputK0VSgAA0cM0VSgAA0unO0OYttcfC` | 7 | bbedit, betterdisplay, coteditor, displaylink |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5ImageV4data10isTemplateAE10Foundation4DataV_SbSgtcfC` | 7 | bartender, ghostty, microsoft-excel, microsoft-office |
| AppIntents.framework | `_$sSS10AppIntents12_IntentValueAAMc` | 7 | bbedit, ghostty, maccy, macwhisper |
| FinderSync.framework | `_OBJC_CLASS_$_FIFinderSync` | 7 | bettertouchtool, dropbox, google-drive, keka |
| FinderSync.framework | `_OBJC_METACLASS_$_FIFinderSync` | 7 | bettertouchtool, dropbox, google-drive, keka |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO06systemC0yACs0C0_pcACmFWC` | 7 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO24notAvailableInStorefrontyA2CmFWC` | 7 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO7unknownyA2CmFWC` | 7 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV12purchaseDate10Foundation0E0Vvg` | 7 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit11TransactionV3allAC12TransactionsVvgZ` | 7 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV11displayNameSSvg` | 7 | bartender, coteditor, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0VMn` | 7 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV23isEligibleForIntroOffer3forSbSS_tYaFZ` | 7 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV23isEligibleForIntroOffer3forSbSS_tYaFZTu` | 7 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusV07renewalE0AA18VerificationResultOyAE07RenewalE0VGvg` | 7 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV16priceFormatStyleSo9NSDecimala10FoundationE0eF0V8CurrencyVvg` | 7 | coteditor, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeVMa` | 7 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11paymentModeAE07PaymentG0Vvg` | 7 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| AppIntents.framework | `_$s10AppIntents0A8ShortcutV6intent7phrases10shortTitle15systemImageNameACx_SayAA0aC6PhraseVyxGG10Foundation23LocalizedStringResourceVSSYttcAA0A6IntentRzlufC` | 6 | bartender, bbedit, coteditor, macwhisper |
| AppIntents.framework | `_$s10AppIntents10IntentFileVMa` | 6 | ghostty, macwhisper, markedit, qlmarkdown |
| AppIntents.framework | `_$s10AppIntents10IntentFileVMn` | 6 | ghostty, macwhisper, markedit, qlmarkdown |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A6Entity9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_APSg09UnwrappedG0QzSgYtAA0cL0VSgAwA05InputoP0OYttcfC` | 6 | bartender, betterdisplay, codexbar, ghostty |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5ImageV10systemName10isTemplateAESS_SbSgtcfC` | 6 | bartender, macwhisper, microsoft-excel, microsoft-office |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryV0D15KeyPathsBuilderO10buildBlockySays07PartialF4PathCyxGGAId_tFZ` | 6 | betterdisplay, maccy, macwhisper, markedit |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryV0D15KeyPathsBuilderO15buildExpressionys07PartialF4PathCyxGs0fL0CyxAA0cD0Cyqd__GGAA01_C5ValueRd__s8SendableRd__lFZ` | 6 | betterdisplay, maccy, macwhisper, markedit |
| AppIntents.framework | `_$s10AppIntents25TypeDisplayRepresentationV13stringLiteralACSS_tcfC` | 6 | bartender, bbedit, microsoft-teams, raycast |
| CloudKit.framework | `_OBJC_CLASS_$_CKContainer` | 6 | bettertouchtool, clipy, codexbar, flycut |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecord` | 6 | bettertouchtool, clipy, codexbar, flycut |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecordID` | 6 | bettertouchtool, clipy, codexbar, flycut |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecordZone` | 6 | bettertouchtool, clipy, codexbar, flycut |
| CoreServices.framework | `_kUTTypeICO` | 6 | capcut, feishu, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit11TransactionV7backingAA12BackingValueOvg` | 6 | bartender, caskhub, macwhisper, nordvpn |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeV11promotionalAEvgZ` | 6 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit12BackingValueOMa` | 6 | bartender, caskhub, macwhisper, nordvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV11descriptionSSvg` | 6 | bartender, coteditor, duckduckgo, nordvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0VMa` | 6 | bartender, macwhisper, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV17promotionalOffersSayAC0D5OfferVGvg` | 6 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeV9freeTrialAGvgZ` | 6 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeVSQAAMc` | 6 | bartender, duckduckgo, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_$sSS8StoreKitEySSSgAA12BackingValueOcfC` | 6 | bartender, caskhub, macwhisper, nordvpn |
| StoreKit.framework | `_$sSo9NSDecimala8StoreKitEyABSgAC12BackingValueOcfC` | 6 | bartender, caskhub, macwhisper, nordvpn |
| StoreKit.framework | `_OBJC_CLASS_$_SKPaymentDiscount` | 6 | bartender, localsend, microsoft-excel, microsoft-outlook |
| StoreKit.framework | `_OBJC_CLASS_$_SKStoreReviewController` | 6 | affinity, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents0A17ShortcutsProviderPAAE17shortcutTileColorAA08ShortcutfG0OvgZ` | 5 | bbedit, markedit, microsoft-teams, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0A6IntentP14supportedModesAA0cE0VvgZTq` | 5 | coteditor, markedit, microsoft-teams, tailscale-app |
| AppIntents.framework | `_$s10AppIntents10IntentFileV7fileURL10Foundation0F0VSgvg` | 5 | ghostty, macwhisper, qlmarkdown, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents10OpenIntentMp` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentP5ValueAC_AA0aE0Tn` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentP6target5ValueQzvMTq` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentP6target5ValueQzvgTq` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentP6target5ValueQzvsTq` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentPAA06SystemD0Tb` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents10OpenIntentPAAE04openA7WhenRunSbvgZ` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents12SystemIntentMp` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents12SystemIntentPAA0aD0Tb` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC12wrappedValuexvM` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC15IntControlStyleO7stepperyAEyx_GAGmAA01_C5ValueRzs8SendableRzlFWC` | 5 | bbedit, betterdisplay, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC15IntControlStyleOMn` | 5 | bbedit, betterdisplay, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCAASi9ValueTypeRtzrlE5title11description7default12controlStyle14inclusiveRange07requestE6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_APSg09UnwrappedF0QzSgYtAC010IntControlK0Oyx_GYtSi10lowerBound_Si10upperBoundtSgYtAA0cO0VSgAA05InputqR0OYttcfC` | 5 | bbedit, betterdisplay, maccy, macwhisper |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryV_5table_ACyxGAA0dE6StringVyxG_SSSgSays14PartialKeyPathCyxGGyXEtcfC` | 5 | betterdisplay, macwhisper, markedit, qlmarkdown |
| AppIntents.framework | `_$s10AppIntents27EntityIdentifierConvertibleMp` | 5 | ghostty, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents27EntityIdentifierConvertibleP06entityD03forxSgSS_tFZTq` | 5 | ghostty, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s10AppIntents27EntityIdentifierConvertibleP06entityD6StringSSvgTq` | 5 | ghostty, microsoft-excel, microsoft-office, microsoft-powerpoint |
| AppIntents.framework | `_$s5Value10AppIntents10OpenIntentPTl` | 5 | macwhisper, microsoft-excel, microsoft-office, microsoft-powerpoint |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecordZoneID` | 5 | bettertouchtool, clipy, codexbar, flycut |
| CoreServices.framework | `_FSMoveObjectToTrashSync` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_TECGetTextEncodingFromInternetName` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_kUTExportedTypeDeclarationsKey` | 5 | microsoft-excel, microsoft-office, microsoft-outlook, microsoft-powerpoint |
| CoreServices.framework | `_kUTImportedTypeDeclarationsKey` | 5 | crossover, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentV10productionAEvgZ` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentV5xcodeAEvgZ` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentV7sandboxAEvgZ` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentVMa` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentVSQAAMc` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit0aB5ErrorO11notEntitledyA2CmFWC` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit11TransactionV11appBundleIDSSvg` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV11environmentAA03AppA0O11EnvironmentVvg` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV11productTypeAA7ProductV0fE0Vvg` | 5 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV18subscriptionStatusAA7ProductV16SubscriptionInfoV0E0VSgvg` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit11TransactionV18subscriptionStatusAA7ProductV16SubscriptionInfoV0E0VSgvgTu` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit11TransactionV19RefundRequestStatusO13userCancelledyA2EmFWC` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV19RefundRequestStatusO7successyA2EmFWC` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV19RefundRequestStatusOMa` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionVSQAAMc` | 5 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV6sharedAA18VerificationResultOyACGvgZ` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV6sharedAA18VerificationResultOyACGvgZTu` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit14AppTransactionVMa` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit14AppTransactionVMn` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeV13autoRenewableAEvgZ` | 5 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeVMa` | 5 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeVSQAAMc` | 5 | bartender, caskhub, duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV12displayPriceSSvg` | 5 | bartender, duckduckgo, macwhisper, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV16promotionalOffer7offerID03keyI05nonce9signature9timestampAESS_SS10Foundation4UUIDVAL4DataVSitFZ` | 5 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0V11renewalDate10Foundation0H0VSgvg` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0V13willAutoRenewSbvg` | 5 | macwhisper, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeV10payAsYouGoAGvgZ` | 5 | bartender, microsoft-excel, microsoft-outlook, microsoft-powerpoint |
| UniformTypeIdentifiers.framework | `_UTTypeWebArchive` | 5 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABCopyRecordForUniqueId` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABCreateFormattedAddressFromDictionary` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABGetMe` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABGroupCopyArrayOfAllSubgroups` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABMultiValueCopyPrimaryIdentifier` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_ABMultiValueIndexForIdentifier` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABEmailHomeLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABEmailWorkLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABHomePageLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABMaidenNameProperty` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABPhoneHomeFAXLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABPhoneMainLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABRelatedNamesProperty` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AddressBook.framework | `_kABSpouseLabel` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppIntents.framework | `_$s10AppIntents0A16ShortcutsBuilderO10buildBlockySayAA0A8ShortcutVGAGd_tFZ` | 4 | bbedit, coteditor, macwhisper, voiceink |
| AppIntents.framework | `_$s10AppIntents0A16ShortcutsBuilderO15buildExpressionySayAA0A8ShortcutVGAFFZ` | 4 | bbedit, coteditor, macwhisper, voiceink |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE14supportedModesAA0cE0VvgZ` | 4 | coteditor, markedit, tailscale-app, thaw |
| AppIntents.framework | `_$s10AppIntents12IntentDialogV13stringLiteralACSS_tcfC` | 4 | maccy, raycast, tailscale-app, voiceink |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAA10Foundation4DateV9ValueTypeRtzrlE5titleACyxGAD23LocalizedStringResourceV_tcfC` | 4 | microsoft-excel, microsoft-office, microsoft-powerpoint, microsoft-word |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC18DoubleControlStyleO7stepperyAEyx_GAGmAA01_C5ValueRzs8SendableRzlFWC` | 4 | betterdisplay, displaylink, ghostty, raycast |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC18DoubleControlStyleOMn` | 4 | betterdisplay, displaylink, ghostty, raycast |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCAASd9ValueTypeRtzrlE5title11description7default12controlStyle14inclusiveRange07requestE6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_APSg09UnwrappedF0QzSgYtAC013DoubleControlK0Oyx_GYtSd10lowerBound_Sd10upperBoundtSgYtAA0cO0VSgAA05InputqR0OYttcfC` | 4 | betterdisplay, displaylink, ghostty, raycast |
| AppIntents.framework | `_$s10AppIntents17IntentDescriptionVMa` | 4 | macwhisper, raycast, tailscale-app, thaw |
| AppIntents.framework | `_$s10AppIntents17ShortcutTileColorOMa` | 4 | bartender, coteditor, macwhisper, raycast |
| AppIntents.framework | `_$s10Foundation4UUIDV10AppIntents27EntityIdentifierConvertibleADWP` | 4 | ghostty, maccy, macwhisper, tailscale-app |
| AppIntents.framework | `_$sSb10AppIntents12_IntentValueAAMc` | 4 | bartender, betterdisplay, ghostty, tailscale-app |
| CloudKit.framework | `_OBJC_CLASS_$_CKNotificationInfo` | 4 | bettertouchtool, flycut, orion, whatsapp |
| CoreServices.framework | `_CSIdentityGetUUID` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_UCConvertUTCDateTimeToCFAbsoluteTime` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_kUTTypeFlatRTFD` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_kUTTypeIconFileKey` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| CoreServices.framework | `_kUTTypeRTFD` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_CommonName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_CountryName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_EmailAddress` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_LocalityName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_OrganizationName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_OrganizationalUnitName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_SHA224` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_SHA256` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_SHA384` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_SHA512` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSMOID_StateProvinceName` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_CSP_CreateDigestContext` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_CSP_CreateKeyGenContext` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_DigestDataFinal` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_DigestDataInit` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_DigestDataUpdate` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_GenerateKey` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_GetAPIMemoryFunctions` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_ModuleAttach` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_ModuleDetach` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_ModuleLoad` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_CSSM_ModuleUnload` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_SSLGetClientCertificateState` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_SecKeychainGetTypeID` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_cssmAlgToOid` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_cssmOidToAlg` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_gGuidAppleCSP` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_gGuidAppleCSPDL` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_gGuidAppleFileDL` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_gGuidAppleX509CL` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_kSecMatchEmailAddressIfPresent` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| Security.framework | `_kSecPolicyAppleSMIME` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O11EnvironmentVMn` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV18RefundRequestErrorO09duplicateE0yA2EmFWC` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV18RefundRequestErrorO6failedyA2EmFWC` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV18RefundRequestErrorOMa` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV18RefundRequestErrorOMn` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV19RefundRequestStatusOMn` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeV12introductoryAEvgZ` | 4 | bartender, caskhub, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit12BackingValueO3nilyA2CmFWC` | 4 | bartender, caskhub, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit12BackingValueOyACSScig` | 4 | bartender, caskhub, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV11environmentAA0cA0O11EnvironmentVvg` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO0C5ErrorO16errorDescriptionSSSgvg` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO0C5ErrorOyx_GSQAAMc` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO0C5ErrorOyx_Gs0E0AAMc` | 4 | bartender, coteditor, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOA2A11TransactionVRszlE17jwsRepresentationSSvg` | 4 | bartender, duckduckgo, protonvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0V9offerTypeAA11TransactionV05OfferH0VSgvg` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV18subscriptionPeriodAC0dG0Vvg` | 4 | bartender, duckduckgo, macwhisper, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6status3forSayAE6StatusVGSS_tYaKFZ` | 4 | bartender, macwhisper, protonvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6status3forSayAE6StatusVGSS_tYaKFZTu` | 4 | bartender, macwhisper, protonvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV12displayPriceSSvg` | 4 | bartender, duckduckgo, protonvpn, whatsapp |
| StoreKit.framework | `_OBJC_CLASS_$_SKPayment` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| StoreKit.framework | `_OBJC_CLASS_$_SKReceiptRefreshRequest` | 4 | bartender, capcut, localsend, protonvpn |
| UniformTypeIdentifiers.framework | `_UTTypeFlatRTFD` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| UniformTypeIdentifiers.framework | `_UTTypeRTFD` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| UniformTypeIdentifiers.framework | `_UTTypeUTF16ExternalPlainText` | 4 | microsoft-excel, microsoft-outlook, microsoft-powerpoint, microsoft-word |
| AppIntents.framework | `_$s10AppIntents0A16ShortcutsBuilderO10buildBlockySayAA0A8ShortcutVGAFd_tFZ` | 3 | bartender, raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0A16ShortcutsBuilderO15buildExpressionyAA0A8ShortcutVAFFZ` | 3 | bartender, raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0A17ShortcutsProviderPAAE06updateA18ShortcutParametersyyFZ` | 3 | bbedit, microsoft-teams, voiceink |
| AppIntents.framework | `_$s10AppIntents0A8ShortcutV6intent7phrases10shortTitle15systemImageNameACx_SayAA0aC6PhraseVyxGG10Foundation23LocalizedStringResourceVSgSSSgYttcAA0A6IntentRzlufC` | 3 | microsoft-teams, raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0aB9ExtensionMp` | 3 | qlmarkdown, raycast, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents0aB9ExtensionP0C10Foundation0aC0Tb` | 3 | qlmarkdown, raycast, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents0aB9ExtensionPAAE13configurationQrvg` | 3 | qlmarkdown, raycast, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents0aB9ExtensionPAAE13configurationQrvpQOMQ` | 3 | qlmarkdown, raycast, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents10IntentFileV4data10Foundation4DataVvg` | 3 | macwhisper, qlmarkdown, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents10IntentFileVAA01_C5ValueAAMc` | 3 | markedit, qlmarkdown, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A6Entity9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_APSg09UnwrappedG0QzSgAA0cL0VSgAwA05InputoP0OYttcfC` | 3 | macwhisper, microsoft-office, thaw |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0C4FileV9ValueTypeRtzrlE5title11description7default21supportedContentTypes07requestF6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_AQSg09UnwrappedG0QzSgSay07UniformG11Identifiers6UTTypeVGAA0cO0VSgAA05InputqR0OYttcfC` | 3 | macwhisper, qlmarkdown, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentMp` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentP09suggestedD7Filters3forSayxGAA0dE17SuggestionContextV_tYaFZTq` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentP10appContextAA0deaH0VvgTq` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAA0aF0Tb` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAA28InstanceDisplayRepresentableTb` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAAE09suggestedD7Filters3forSayxGAA0dE17SuggestionContextV_tYaFZ` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAAE09suggestedD7Filters3forSayxGAA0dE17SuggestionContextV_tYaFZTu` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAAE10appContextAA0deaH0Vvg` | 3 | bartender, raycast, thaw |
| AppIntents.framework | `_$s10AppIntents22ParameterSummaryStringV13stringLiteralACyxGSS_tcfC` | 3 | betterdisplay, maccy, tailscale-app |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV12KeyboardTypeO12asciiCapableyA2EmFWC` | 3 | coteditor, ghostty, markedit |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV12KeyboardTypeOMa` | 3 | coteditor, ghostty, markedit |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV12keyboardType014capitalizationG09multiline11autocorrect11smartQuotes0K6DashesA2C08KeyboardG0OYt_AC014CapitalizationG0OYtSbYtSbYtSbYtSbYttcfC` | 3 | coteditor, ghostty, markedit |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV18CapitalizationTypeOMa` | 3 | coteditor, ghostty, markedit |
| AppIntents.framework | `_$sSayxG10AppIntents12_IntentValueA2bCRzlMc` | 3 | bartender, displaylink, ghostty |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO12ModificationV6recordSo8CKRecordCvg` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO12ModificationVMa` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO8DeletionV8recordIDSo08CKRecordI0Cvg` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO8DeletionVMa` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo10CKRecordIDC8CloudKitE10recordName04zoneB0ABSS_So0a4ZoneB0CtcfC` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitE10recordType0D2IDABSS_So0aF0CtcfC` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitE10recordTypeSSvg` | 3 | clipy, codexbar, orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKAsset` | 3 | bettertouchtool, clipy, whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKModifyRecordZonesOperation` | 3 | bettertouchtool, flycut, whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKModifyRecordsOperation` | 3 | bettertouchtool, orion, whatsapp |
| CoreServices.framework | `_UCConvertLongDateTimeToCFAbsoluteTime` | 3 | microsoft-excel, microsoft-outlook, microsoft-word |
| StoreKit.framework | `_$s8StoreKit03AppA0O15canMakePaymentsSbvgZ` | 3 | bartender, nordvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsVMa` | 3 | bartender, duckduckgo, whatsapp |
| StoreKit.framework | `_$s8StoreKit10StorefrontV7updatesAC11StorefrontsVvgZ` | 3 | bartender, duckduckgo, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV10isUpgradedSbvg` | 3 | caskhub, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16RevocationReasonVMa` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16RevocationReasonVMn` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16RevocationReasonVSQAAMc` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16revocationReasonAC010RevocationE0VSgvg` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV20originalPurchaseDate10Foundation0F0Vvg` | 3 | macwhisper, protonvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV6latest3forAA18VerificationResultOyACGSgSS_tYaFZ` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV6latest3forAA18VerificationResultOyACGSgSS_tYaFZTu` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit12BackingValueO5value9atKeyPath8sentinel9transformxSSd_xyXKxSgACXEtlF` | 3 | macwhisper, nordvpn, protonvpn |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO18unsafePayloadValuexvg` | 3 | bartender, macwhisper, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeV10consumableAEvgZ` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeV12nonRenewableAEvgZ` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeV13nonConsumableAEvgZ` | 3 | bartender, macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV8quantityyAESiFZ` | 3 | bartender, coteditor, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV10subscribedAGvgZ` | 3 | bartender, coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV13inGracePeriodAGvgZ` | 3 | bartender, coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateVMa` | 3 | bartender, coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateVSQAAMc` | 3 | bartender, coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusV11transactionAA18VerificationResultOyAA11TransactionVGvg` | 3 | bartender, macwhisper, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusV5stateAE12RenewalStateVvg` | 3 | bartender, coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferVSQAAMc` | 3 | bartender, macwhisper, nordvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV4typeAC0C4TypeVvg` | 3 | bartender, macwhisper, whatsapp |
| AppIntents.framework | `_$s10AppIntents010_TransientA11EntityQueryVMn` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents010_TransientA11EntityQueryVyxGAA0dE0AAMc` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents020CustomIntentMigratedaD0Mp` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents020CustomIntentMigratedaD0P15intentClassNameSSvgZTq` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents020CustomIntentMigratedaD0PAA0aD0Tb` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents020CustomIntentMigratedaD0PAAE20persistentIdentifierSSvgZ` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents09TransientA6EntityMp` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents09TransientA6EntityPAA0aD0Tb` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents09TransientA6EntityPAAE12defaultQueryAA01_cadF0VyxGvgZ` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents09TransientA6EntityPAAE2id10Foundation4UUIDVvg` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents09TransientA6EntityPxycfCTq` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0A11IntentErrorVMa` | 2 | raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents0A11IntentErrorVs0D0AAMc` | 2 | raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents10IntentFileV4data8filename4typeAC10Foundation4DataV_SS22UniformTypeIdentifiers6UTTypeVSgtcfC` | 2 | qlmarkdown, syntax-highlight |
| AppIntents.framework | `_$s10AppIntents10IntentFileV8filenameSSvg` | 2 | macwhisper, tailscale-app |
| AppIntents.framework | `_$s10AppIntents12IntentResultP5value5ValueQzSgvgTj` | 2 | displaylink, tailscale-app |
| AppIntents.framework | `_$s10AppIntents12IntentResultPAAE6result6dialogAA0cD9ContainerVys5NeverOA2iA0C6DialogVGAK_tALRszrlFZ` | 2 | tailscale-app, voiceink |
| AppIntents.framework | `_$s10AppIntents13IndexedEntityMp` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents13IndexedEntityP12attributeSetSo025CSSearchableItemAttributeF0CvgTq` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents13IndexedEntityPAA0aD0Tb` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents13IndexedEntityPAAE12attributeSetSo025CSSearchableItemAttributeF0Cvg` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyC14projectedValueACyxGvg` | 2 | macwhisper, tailscale-app |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAA10Foundation3URLV9ValueTypeRtzrlE5titleACyxGAD23LocalizedStringResourceV_tcfC` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents14ProvidesDialogMp` | 2 | tailscale-app, voiceink |
| AppIntents.framework | `_$s10AppIntents15AssistantEntityMp` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents15AssistantEntityPAA0aD0Tb` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents15AssistantIntentMp` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents15AssistantIntentPAA0aD0Tb` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC15needsValueErroryAA0acG0VAA0C6DialogVSgF` | 2 | raycast, tailscale-app |
| AppIntents.framework | `_$s10AppIntents17IntentDescriptionV13stringLiteralACSS_tcfC` | 2 | macwhisper, raycast |
| AppIntents.framework | `_$s10AppIntents17IntentDescriptionVMn` | 2 | raycast, thaw |
| AppIntents.framework | `_$s10AppIntents17IntentDescriptionV_12categoryName14searchKeywordsAC10Foundation23LocalizedStringResourceV_AHSgSayAHGtcfC` | 2 | tailscale-app, thaw |
| AppIntents.framework | `_$s10AppIntents17ShortcutTileColorO6purpleyA2CmFWC` | 2 | bartender, macwhisper |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaEntityMp` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaEntityP02isC4OnlySbvgZTq` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaEntityPAA0cE0Tb` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaEntityPAAE02isC4OnlySbvgZ` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaIntentMp` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaIntentP02isC4OnlySbvgZTq` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaIntentPAA0cE0Tb` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaIntentPAAE02isC4OnlySbvgZ` | 2 | macwhisper, microsoft-office |
| AppIntents.framework | `_$s10AppIntents21IntentResultContainerVyxq_q0_q1_GAA14ProvidesDialogA2A0cG0VRs1_rlMc` | 2 | tailscale-app, voiceink |
| AppIntents.framework | `_$s10AppIntents23ParameterSummaryBuilderO10buildBlockyqd__qd__6IntentQyd__RszAA0cD0Rd__lFZ` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents23ParameterSummaryBuilderO15buildExpressionyqd__qd__6IntentQyd__RszAA0cD0Rd__lFZ` | 2 | maccy, tailscale-app |
| AppIntents.framework | `_$s10AppIntents25WidgetConfigurationIntentMp` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$s10AppIntents25WidgetConfigurationIntentPAA0aE0Tb` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$s10AppIntents25WidgetConfigurationIntentPAAE7performs5NeverOyYaKF` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$s10AppIntents25WidgetConfigurationIntentPAAE7performs5NeverOyYaKFTu` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$s11NeverResult10AppIntents25WidgetConfigurationIntentPTl` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV18CapitalizationTypeO4noneyA2EmFWC` | 2 | ghostty, markedit |
| AppIntents.framework | `_$sSd10AppIntents12_IntentValueAAMc` | 2 | betterdisplay, tailscale-app |
| AppIntents.framework | `_$sSi10AppIntents12_IntentValueAAMc` | 2 | betterdisplay, displaylink |
| AppIntents.framework | `_$ss5NeverO10AppIntents12IntentResultACMc` | 2 | codexbar, tailscale-app |
| AppIntents.framework | `_$sxSg10AppIntents12_IntentValueA2bCRzlMc` | 2 | betterdisplay, ghostty |
| AuthenticationServices.framework | `_$sSo26ASPasskeyCredentialRequestC22AuthenticationServicesE19supportedAlgorithmsSaySo25ASCOSEAlgorithmIdentifieraGvg` | 2 | 1password, bitwarden |
| CloudKit.framework | `_$sSC11CKErrorCodeLeV8CloudKitE12serverRecordSo8CKRecordCSgvg` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSC11CKErrorCodeLeV8CloudKitE17retryAfterSecondsSdSgvg` | 2 | codexbar, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE13modifyRecords6saving8deleting10savePolicy10atomicallySDySo10CKRecordIDCs6ResultOySo0K0Cs5Error_pGG0H7Results_SDyAjLyytsAO_pGG06deleteO0tSayANG_SayAJGSo0k4SaveI0VSbtYaKF` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE13modifyRecords6saving8deleting10savePolicy10atomicallySDySo10CKRecordIDCs6ResultOySo0K0Cs5Error_pGG0H7Results_SDyAjLyytsAO_pGG06deleteO0tSayANG_SayAJGSo0k4SaveI0VSbtYaKFTu` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE14DatabaseChangeO8DeletionV6zoneIDSo012CKRecordZoneH0Cvg` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE14DatabaseChangeO8DeletionVMa` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO8DeletionV10recordTypeSSvg` | 2 | clipy, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE17modifyRecordZones6saving8deletingSDySo14CKRecordZoneIDCs6ResultOySo0iJ0Cs5Error_pGG11saveResults_SDyAhJyytsAM_pGG06deleteO0tSayALG_SayAHGtYaKF` | 2 | clipy, orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE17modifyRecordZones6saving8deletingSDySo14CKRecordZoneIDCs6ResultOySo0iJ0Cs5Error_pGG11saveResults_SDyAhJyytsAM_pGG06deleteO0tSayALG_SayAHGtYaKFTu` | 2 | clipy, orion |
| CloudKit.framework | `_$sSo14CKRecordZoneIDC8CloudKitE8zoneName05ownerG0ABSS_SStcfC` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitE7allKeysSaySSGyF` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitEySo0A5Value_pSgSScig` | 2 | clipy, codexbar |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitEySo0A5Value_pSgSScis` | 2 | clipy, codexbar |
| CloudKit.framework | `_CKPartialErrorsByItemIDKey` | 2 | bettertouchtool, whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchRecordZoneChangesConfiguration` | 2 | bettertouchtool, whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchRecordZoneChangesOperation` | 2 | bettertouchtool, whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKNotification` | 2 | bettertouchtool, orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKQuery` | 2 | bettertouchtool, orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKQueryOperation` | 2 | bettertouchtool, orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecordZoneSubscription` | 2 | bettertouchtool, orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKServerChangeToken` | 2 | orion, whatsapp |
| Collaboration.framework | `_OBJC_CLASS_$_CBIdentity` | 2 | anydesk, sourcetree |
| Collaboration.framework | `_OBJC_CLASS_$_CBIdentityAuthority` | 2 | anydesk, sourcetree |
| CoreServices.framework | `_GetIconRefFromFileInfo` | 2 | mactex, mactex-no-gui |
| CoreServices.framework | `_TECCountAvailableSniffers` | 2 | microsoft-outlook, microsoft-word |
| CoreServices.framework | `_TECGetAvailableSniffers` | 2 | microsoft-outlook, microsoft-word |
| CoreServices.framework | `___MDItemCopyAttributesEllipsis1` | 2 | mactex, mactex-no-gui |
| CoreServices.framework | `_kLSItemContentType` | 2 | mactex, mactex-no-gui |
| CoreServices.framework | `_kUTTypeResolvable` | 2 | mactex, mactex-no-gui |
| Security.framework | `_SecKeychainAttributeInfoForItemID` | 2 | mactex, mactex-no-gui |
| Security.framework | `_SecKeychainFreeAttributeInfo` | 2 | mactex, mactex-no-gui |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsVMn` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsVSciAAMc` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit10StorefrontV2idSSvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV13AsyncIteratorVScIAAMc` | 2 | bartender, macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV13OwnershipTypeV12familySharedAEvgZ` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV13OwnershipTypeV9purchasedAEvgZ` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV13OwnershipTypeVMa` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV13OwnershipTypeVSQAAMc` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV13ownershipTypeAC09OwnershipE0Vvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV15appAccountToken10Foundation4UUIDVSgvg` | 2 | protonvpn, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16RevocationReasonV14developerIssueAEvgZ` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV16RevocationReasonV5otherAEvgZ` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV17purchasedQuantitySivg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV18jsonRepresentation10Foundation4DataVvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeV4codeAEvgZ` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO12payloadValuexvg` | 2 | macwhisper, protonvpn |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOA2A7ProductV16SubscriptionInfoV07RenewalG0VRszlE17jwsRepresentationSSvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO15invalidQuantityyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO17invalidOfferPriceyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO18ineligibleForOfferyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO18productUnavailableyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO18purchaseNotAllowedyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO21invalidOfferSignatureyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO22invalidOfferIdentifieryA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorO22missingOfferParametersyA2EmFWC` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorOMa` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseResultOMn` | 2 | macwhisper, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV20inBillingRetryPeriodAGvgZ` | 2 | bartender, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateVMn` | 2 | coteditor, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV0E4TypeV8rawValueSSvg` | 2 | bartender, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV0E4TypeVMa` | 2 | bartender, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeV8rawValueSSvg` | 2 | bartender, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV4typeAE0E4TypeVvg` | 2 | bartender, protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO2eeoiySbAG_AGtFZ` | 2 | duckduckgo, macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV18jsonRepresentation10Foundation4DataVvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV7backingAA12BackingValueOvg` | 2 | bartender, whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductVSHAAMc` | 2 | bartender, protonvpn |
| libswiftIntents.dylib | `_$sSo13INFocusStatusC7IntentsE9isFocusedSbSgvg` | 2 | microsoft-outlook, thaw |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentMp` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentP12searchScopes8Criteria_0eI0QZvgZTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentP8CriteriaAC_AA0eH0Tn` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentP8criteria8CriteriaQzvMTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentP8criteria8CriteriaQzvgTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentP8criteria8CriteriaQzvsTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentPAA06SystemG0Tb` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents06ShowInA19SearchResultsIntentPAAE04openA7WhenRunSbvgZ` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents0A10DependencyC12wrappedValuexvg` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A10DependencyC12wrappedValuexvs` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A10DependencyC3key7managerACyxGs11AnyHashableVSg_AA0aC7ManagerCtcfC` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A10DependencyCMn` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A17DependencyManagerC6sharedACvgZ` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A17DependencyManagerCMa` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE19requestConfirmationyyYaKF` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents0A6IntentPAAE19requestConfirmationyyYaKFTu` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents10IntentFileV4type22UniformTypeIdentifiers6UTTypeVSgvg` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents10IntentFileV7fileURL8filename4typeAC10Foundation0F0V_SSSg22UniformTypeIdentifiers6UTTypeVSgtcfC` | 1 | markedit |
| AppIntents.framework | `_$s10AppIntents10IntentItemVMn` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents10IntentItemV_5title8subtitle5imageACyxGx_10Foundation23LocalizedStringResourceVAJSgAA21DisplayRepresentationV5ImageVSgtcfC` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAAE17suggestedEntities6ResultQzyYaKF` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents11EntityQueryPAAE17suggestedEntities6ResultQzyYaKFTu` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents11IntentModesV10foregroundyA2C14ForegroundModeVFZ` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents11IntentModesV14ForegroundModeV9immediateAEvgZ` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents11IntentModesV14ForegroundModeVMa` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents11IntentModesVMa` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents11IntentModesVMn` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents11IntentModesVs10SetAlgebraAAMc` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents12IntentDialogV19stringInterpolationACSS10FoundationE17LocalizationValueV06StringF0V_tcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents12IntentResultP05OpensaC0AC_AA0aC0Tn` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents12IntentResultP5ValueAC_AA01_cE0Tn` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents12IntentResultP5value5ValueQzSgvgTq` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents12IntentResultPAAE6result5value6dialogAA0cD9ContainerVyqd__s5NeverOAjA0C6DialogVGqd___ALtAMRszAA01_C5ValueRd__lFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyC12wrappedValuexvM` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCA2A0A4Enum9ValueTypeRpzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC` | 1 | ghostty |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCA2A0aC09ValueTypeRpzrlEACyxGycfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCA2A10IntentFileV9ValueTypeRtzrlEACyxGycfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAASS9ValueTypeRtzrlEACyxGycfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAASb9ValueTypeRtzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAASb9ValueTypeRtzrlEACyxGycfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCAASi9ValueTypeRtzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC` | 1 | ghostty |
| AppIntents.framework | `_$s10AppIntents14EntityPropertyCyxGAA14AnyIntentValueAAMc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15EntityQuerySortV2bys14PartialKeyPathCyxGvg` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15EntityQuerySortV5orderAC8OrderingOyx_Gvg` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15EntityQuerySortV8OrderingO2eeoiySbAEyx_G_AGtFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15EntityQuerySortVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15IntentParameterC18DoubleControlStyleO6slideryAEyx_GAGmAA01_C5ValueRzs8SendableRzlFWC` | 1 | betterdisplay |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A4Enum9ValueTypeRpzrlE5title11description7default07requestF6Dialog0k14DisambiguationL023inputConnectionBehavior15supportedValues15optionsProviderACyxG10Foundation23LocalizedStringResourceV_ARSg09UnwrappedG0QzSgYtAA0cL0VSgAyA05InputoP0OYtSayAFGqd__tcAA014DynamicOptionsT0Rd__07DefaultF0_AEQYd__AFRSlufC` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A6Entity9ValueTypeRpzrlE11description7default07requestF6Dialog0j14DisambiguationK023inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceVSg_09UnwrappedG0QzSgAA0cK0VSgAvA05InputnO0OYttcfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0A6Entity9ValueTypeRpzrlE5title11description07requestF6Dialog0j14DisambiguationK023inputConnectionBehavior15optionsProviderACyxG10Foundation23LocalizedStringResourceV_APSgAA0cK0VSgAtA05InputnO0OYtqd__tcAA014DynamicOptionsQ0Rd__07DefaultF0_AEQYd__AFRSlufC` | 1 | ghostty |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A0C4FileV9ValueTypeRtzrlE5title11description7default09supportedG11Identifiers07requestF6Dialog23inputConnectionBehaviorACyxG10Foundation23LocalizedStringResourceV_AQSg09UnwrappedG0QzSgYtSaySSGYtAA0cN0VSgAA05InputpQ0OYttcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCA2A20StringSearchCriteriaV9ValueTypeRtzrlE11description07requestH6Dialog23inputConnectionBehaviorACyxG10Foundation09LocalizedE8ResourceVSg_AA0cL0VSgAA05InputnO0OYttcfC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCAASS9ValueTypeRtzrlE5title11description12inputOptions07requestE6Dialog0I18ConnectionBehavior15optionsProviderACyxG10Foundation23LocalizedStringResourceV_AOSgSSAAE0c5InputJ0VSgAA0cL0VSgAA0umN0OYtqd__tcAA07DynamicjP0Rd__SS07DefaultE0_ADRTd__lufC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents15IntentParameterCyxGAA03AnyC5ValueAAMc` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents16EntityIdentifierV3for10identifierACxm_2IDQztcAA0aC0RzlufC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents16EntityIdentifierVMa` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents16EntityIdentifierVMn` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents16IntentProjectionC13dynamicMember13UnwrappedTypeQyd__s7KeyPathCyxqd__G_tcAA01_C5ValueRd__luig` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents17EqualToComparatorC16mappingTransformACyxq_q0_Gq0_q_c_tcfc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents17EqualToComparatorCMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents17IntentItemSectionV5itemsACyxGSayAA0cD0VyxGG_tcfC` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents17IntentItemSectionVMn` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents17ShortcutTileColorO3redyA2CmFWC` | 1 | raycast |
| AppIntents.framework | `_$s10AppIntents17ShortcutTileColorO4limeyA2CmFWC` | 1 | coteditor |
| AppIntents.framework | `_$s10AppIntents17StringSearchScopeO7generalyA2CmFWC` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents17StringSearchScopeOMa` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents17StringSearchScopeOMn` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents18ContainsComparatorC16mappingTransformACyxS2Sq1_Gq1_SSc_tcAA14EntityPropertyCySSGRbzSSRs_SSRs0_rlufc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents18ContainsComparatorCMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityPropertyQueryMp` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityPropertyQueryP10propertiesAA0cE10PropertiesVy0C0Qz21ComparatorMappingTypeQzGvgZTq` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityPropertyQueryP14sortingOptionsAA0ce7SortingG0Vy0C0QzGvgZTq` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityPropertyQueryP8entities8matching4mode8sortedBy5limit6ResultQzSay21ComparatorMappingTypeQzG_AA0ceM4ModeOSayAA0cE4SortVy0C0QzGGSiSgtYaKFTq` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityPropertyQueryPAA0cE0Tb` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityQueryPropertyCMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents19EntityQueryPropertyC_11comparatorsACyxxq0_q1_q2_Gs7KeyPathCyxq0_G_SayAA03AnycD10ComparatorVyxxq0_q1_q2_GGyXEtcq_RszrlufC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents20IntentItemCollectionV11promptLabel20usesIndexedCollation8sectionsACyxG10Foundation23LocalizedStringResourceVSg_SbSayAA0cD7SectionVyxGGtcfC` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents20IntentItemCollectionV5emptyACyxGvgZ` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents20IntentItemCollectionVMn` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents20IntentItemCollectionVyxGAA07ResultsE0AAMc` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAAE7currentxvgZ` | 1 | thaw |
| AppIntents.framework | `_$s10AppIntents20SetFocusFilterIntentPAAE7currentxvgZTu` | 1 | thaw |
| AppIntents.framework | `_$s10AppIntents20StringSearchCriteriaV4termSSvg` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents20StringSearchCriteriaVAA0dE0AAMc` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents20StringSearchCriteriaVMa` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents20StringSearchCriteriaVMn` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21AssistantSchemaEntityPAAE25typeDisplayRepresentationAA04TypegH0VvgZ` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21DisplayRepresentationV5imageAC5ImageVSgvs` | 1 | ghostty |
| AppIntents.framework | `_$s10AppIntents21EntityQueryPropertiesV10propertiesACyxq_GSayAA0cD19PropertyDeclarationCyxq_GGyXE_tcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21EntityQueryPropertiesVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21EnumerableEntityQueryMp` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21EnumerableEntityQueryP11allEntities6ResultQzyYaKFTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21EnumerableEntityQueryP21findIntentDescriptionAA0gH0VSgvgZTq` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21EnumerableEntityQueryPAA0dE0Tb` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21EnumerableEntityQueryPAAE21findIntentDescriptionAA0gH0VSgvgZ` | 1 | macwhisper |
| AppIntents.framework | `_$s10AppIntents21IntentDonationManagerV6donate6intentAA0cD10IdentifierVx_tYaKAA0aC0RzlF` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21IntentDonationManagerV6donate6intentAA0cD10IdentifierVx_tYaKAA0aC0RzlFTu` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21IntentDonationManagerV6sharedACvgZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21IntentDonationManagerVMa` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents21IntentResultContainerV5valuexSgvg` | 1 | displaylink |
| AppIntents.framework | `_$s10AppIntents22IntentParameterSummaryVyACyxGSays14PartialKeyPathCyxGGyXEcfC` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents24AnyEntityQueryComparatorVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents24IntentDonationIdentifierVMa` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents25EntityQuerySortingOptionsV7contentACyxGSayAA0cD18SortableByPropertyVyxGGyXE_tcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents25EntityQuerySortingOptionsVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents25IntentParameterDependencyC12wrappedValueAA0C10ProjectionCyxGSgvg` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents25IntentParameterDependencyCMn` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents25IntentParameterDependencyCyACyxGs7KeyPathCyxqd_0_GcAA01_C5ValueRd__s8SendableRd__AA0cD0Cyqd__GRbd_0_r0_lufC` | 1 | codexbar |
| AppIntents.framework | `_$s10AppIntents25TypeDisplayRepresentationV4name13numericFormat8synonymsAC10Foundation23LocalizedStringResourceV_AISgSayAIGtcfC` | 1 | bartender |
| AppIntents.framework | `_$s10AppIntents26IntentAuthenticationPolicyO13alwaysAllowedyA2CmFWC` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents26IntentAuthenticationPolicyOMa` | 1 | microsoft-teams |
| AppIntents.framework | `_$s10AppIntents27EquatableComparisonOperatorO7equalToyA2CmFWC` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents27EquatableComparisonOperatorOMa` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents27ParameterSummaryCaseBuilderO10buildBlockyAA0cd5TupleE9ConditionVyxq_qd___AA0cd7DefaulteJ0Vyxq_qd_0_GtGqd___AIt6IntentQyd__RszAA01_cd6SwitchE0Rd__AA0cD0Rd_0_r0_lFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents27ParameterSummaryCaseBuilderO15buildExpressionyqd__qd__6IntentQyd__Rsz5ValueQyd__Rs_AA01_cd6SwitchE0Rd__lFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents28EntityQueryPropertiesBuilderO10buildBlockySayAA0cD19PropertyDeclarationCyxq_GGAGd_tFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents28EntityQueryPropertiesBuilderO15buildExpressionyAA0cD19PropertyDeclarationCyxq_GAGFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29EntityQueryComparatorsBuilderO10buildBlockySayAA03AnycD10ComparatorVyxq_q0_q1_q2_GGAGd_tFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29EntityQueryComparatorsBuilderO15buildExpressionyAA03AnycD10ComparatorVyxq_q0_q1_q2_GAA0cdJ0Cyq0_q1_q1_q2_GFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29EntityQuerySortableByPropertyVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29EntityQuerySortableByPropertyVyACyxGs7KeyPathCyxqd__GcAA14AnyIntentValueRd__lufC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryCaseConditionVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryCaseConditionVyACyxq_q0_Gq__q0_yXEtcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryCaseConditionVyxq_q0_GAA01_cd6SwitchE0AAMc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryWhenConditionVMn` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryWhenConditionV____9otherwiseACyxq_q0_Gs7KeyPathCyxqd_0_G_AA27EquatableComparisonOperatorOqd__q_yXEq0_yXEtcSQRd__5ValueQyd_0_Rsd__AA09AnyIntentM0Rd_0_r0_lufC` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents29ParameterSummaryWhenConditionVyxq_q0_GAA0cD0AAMc` | 1 | maccy |
| AppIntents.framework | `_$s10AppIntents31ParameterSummarySwitchConditionVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents31ParameterSummarySwitchConditionVyACyxq_q0_Gs7KeyPathCyxAA06IntentC0Cyq_GG_q0_yXEtcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents31ParameterSummarySwitchConditionVyxq_q0_GAA0cD0AAMc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents32EntityQuerySortingOptionsBuilderO10buildBlockySayAA0cD18SortableByPropertyVyxGGAGd_tFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents32EntityQuerySortingOptionsBuilderO15buildExpressionyAA0cD18SortableByPropertyVyxGAGFZ` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents34ParameterSummaryTupleCaseConditionVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents34ParameterSummaryTupleCaseConditionVyxq_q0_GAA01_cd6SwitchF0AAMc` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents36ParameterSummaryDefaultCaseConditionVMn` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents36ParameterSummaryDefaultCaseConditionVyACyxq_q0_Gq0_yXEcfC` | 1 | tailscale-app |
| AppIntents.framework | `_$s10AppIntents36ParameterSummaryDefaultCaseConditionVyxq_q0_GAA01_cd6SwitchF0AAMc` | 1 | tailscale-app |
| AppIntents.framework | `_$s14OpensAppIntent0B7Intents0C6ResultPTl` | 1 | displaylink |
| AppIntents.framework | `_$s21ComparatorMappingType10AppIntents19EntityPropertyQueryPTl` | 1 | tailscale-app |
| AppIntents.framework | `_$s5Value10AppIntents12IntentResultPTl` | 1 | displaylink |
| AppIntents.framework | `_$s6Dialog10AppIntents12IntentResultPTl` | 1 | displaylink |
| AppIntents.framework | `_$s7Snippet10AppIntents12IntentResultPTl` | 1 | displaylink |
| AppIntents.framework | `_$s8Criteria10AppIntents06ShowInB19SearchResultsIntentPTl` | 1 | macwhisper |
| AppIntents.framework | `_$sSS10AppIntentsE18IntentInputOptionsV18CapitalizationTypeO9sentencesyA2EmFWC` | 1 | coteditor |
| AppIntents.framework | `_$sSi10AppIntents27EntityIdentifierConvertibleAAWP` | 1 | betterdisplay |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE05indexC8Entities_8priorityySayxG_SitYaKAC13IndexedEntityRzlF` | 1 | macwhisper |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE05indexC8Entities_8priorityySayxG_SitYaKAC13IndexedEntityRzlFTu` | 1 | macwhisper |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE06deleteC8Entities12identifiedBy6ofTypeySay2IDQzG_xmtYaKAC13IndexedEntityRzlF` | 1 | macwhisper |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE06deleteC8Entities12identifiedBy6ofTypeySay2IDQzG_xmtYaKAC13IndexedEntityRzlFTu` | 1 | macwhisper |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE06deleteC8Entities6ofTypeyxm_tYaKAC13IndexedEntityRzlF` | 1 | macwhisper |
| AppIntents.framework | `_$sSo17CSSearchableIndexC10AppIntentsE06deleteC8Entities6ofTypeyxm_tYaKAC13IndexedEntityRzlFTu` | 1 | macwhisper |
| AppIntents.framework | `_$ss5NeverO10AppIntents0B6IntentACMc` | 1 | displaylink |
| AppIntents.framework | `_$ss5NeverO10AppIntents12_IntentValueACMc` | 1 | displaylink |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV16CrossOriginValueO04sameI13WithAncestorsyA2EmFWC` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV16CrossOriginValueO05crossI0yA2EmFWC` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV16CrossOriginValueOMa` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV16CrossOriginValueOMn` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV16CrossOriginValueOSQAAMc` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataV9challenge6origin9topOrigin05crossK0AC10Foundation0G0V_S2SSgAC05CrossK5ValueOSgtcfC` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices31ASPublicKeyCredentialClientDataVMa` | 1 | cmux |
| AuthenticationServices.framework | `_$s22AuthenticationServices52ASAuthorizationWebBrowserPlatformPublicKeyCredentialV12credentialID10Foundation4DataVvg` | 1 | orion |
| AuthenticationServices.framework | `_$s22AuthenticationServices52ASAuthorizationWebBrowserPlatformPublicKeyCredentialV4nameSSvg` | 1 | orion |
| AuthenticationServices.framework | `_$s22AuthenticationServices52ASAuthorizationWebBrowserPlatformPublicKeyCredentialVMa` | 1 | orion |
| AuthenticationServices.framework | `_$s22AuthenticationServices52ASAuthorizationWebBrowserPlatformPublicKeyCredentialVMn` | 1 | orion |
| AuthenticationServices.framework | `_$s22AuthenticationServices58ASAuthorizationPublicKeyCredentialLargeBlobAssertionOutputVMa` | 1 | 1password |
| AuthenticationServices.framework | `_$s22AuthenticationServices58ASAuthorizationPublicKeyCredentialLargeBlobAssertionOutputVMn` | 1 | 1password |
| AuthenticationServices.framework | `_$s22AuthenticationServices61ASAuthorizationPublicKeyCredentialLargeBlobRegistrationOutputVMa` | 1 | 1password |
| AuthenticationServices.framework | `_$s22AuthenticationServices61ASAuthorizationPublicKeyCredentialLargeBlobRegistrationOutputVMn` | 1 | 1password |
| AuthenticationServices.framework | `_$sSo50ASAuthorizationPlatformPublicKeyCredentialProviderC22AuthenticationServicesE06createE16AssertionRequest10clientDataSo0abcdejK0CAC08ASPublicde6ClientM0V_tF` | 1 | cmux |
| AuthenticationServices.framework | `_$sSo50ASAuthorizationPlatformPublicKeyCredentialProviderC22AuthenticationServicesE06createE19RegistrationRequest10clientData4name6userIDSo0abcdejK0CAC08ASPublicde6ClientM0V_SS10Foundation0M0VtF` | 1 | cmux |
| AuthenticationServices.framework | `_$sSo51ASAuthorizationWebBrowserPublicKeyCredentialManagerC22AuthenticationServicesE19platformCredentials15forRelyingPartySayAC0abc8PlatformdeF0VGSS_tYaF` | 1 | orion |
| AuthenticationServices.framework | `_$sSo51ASAuthorizationWebBrowserPublicKeyCredentialManagerC22AuthenticationServicesE19platformCredentials15forRelyingPartySayAC0abc8PlatformdeF0VGSS_tYaFTu` | 1 | orion |
| AuthenticationServices.framework | `_OBJC_CLASS_$_ASAuthorizationPlatformPublicKeyCredentialAssertionRequest` | 1 | orion |
| CloudKit.framework | `_$s10Foundation4DataV8CloudKit21CKRecordValueProtocolADWP` | 1 | clipy |
| CloudKit.framework | `_$s10Foundation4DateV8CloudKit21CKRecordValueProtocolADWP` | 1 | clipy |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC11sendChangesyyAC04SendF7OptionsVYaKF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC11sendChangesyyAC04SendF7OptionsVYaKFTu` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC12fetchChangesyyAC05FetchF7OptionsVYaKF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC12fetchChangesyyAC05FetchF7OptionsVYaKFTu` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC13ConfigurationV8database18stateSerialization8delegateAESo10CKDatabaseC_AC5StateC0H0VSgAA0cD8Delegate_ptcfC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC13ConfigurationVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC16cancelOperationsyyYaF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC16cancelOperationsyyYaFTu` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesContextV7optionsAC0eF7OptionsVvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsV5ScopeO8containsySbAC23PendingRecordZoneChangeOF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsV5ScopeO9recordIDsyAGSaySo10CKRecordIDCGcAGmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsV5ScopeOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsV5scope14operationGroupA2E5ScopeO_So011CKOperationJ0CSgtcfC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsV5scopeAE5ScopeOvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC18SendChangesOptionsVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC19FetchChangesOptionsV5ScopeO3allyA2GmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC19FetchChangesOptionsV5ScopeO7zoneIDsyAGSaySo14CKRecordZoneIDCGcAGmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC19FetchChangesOptionsV5ScopeOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC19FetchChangesOptionsV5scope14operationGroupA2E5ScopeO_So011CKOperationJ0CSgtcfC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC19FetchChangesOptionsVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21PendingDatabaseChangeO8saveZoneyAESo08CKRecordI0CcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21PendingDatabaseChangeOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21PendingDatabaseChangeOMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21RecordZoneChangeBatchV14pendingChanges14recordProviderAESgSayAC07PendingefG0OG_So8CKRecordCSgSo0N2IDCYaYbXEtYacfC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21RecordZoneChangeBatchV14pendingChanges14recordProviderAESgSayAC07PendingefG0OG_So8CKRecordCSgSo0N2IDCYaYbXEtYacfCTu` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21RecordZoneChangeBatchVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC21RecordZoneChangeBatchVMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC23PendingRecordZoneChangeO04saveF0yAESo10CKRecordIDCcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC23PendingRecordZoneChangeO06deleteF0yAESo10CKRecordIDCcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC23PendingRecordZoneChangeOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC23PendingRecordZoneChangeOMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC23PendingRecordZoneChangeOSQAAMc` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO11StateUpdateV18stateSerializationAC0F0C0I0Vvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO11StateUpdateVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO11stateUpdateyA2E05StateG0VcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeV0G4TypeO14switchAccountsyAISo10CKRecordIDC_ALtcAImFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeV0G4TypeO6signInyAISo10CKRecordIDC_tcAImFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeV0G4TypeO7signOutyAISo10CKRecordIDC_tcAImFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeV0G4TypeOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeV10changeTypeAG0gI0Ovg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13AccountChangeVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO13accountChangeyA2E07AccountG0VcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV06FailedG4SaveV5errorSC11CKErrorCodeLeVvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV06FailedG4SaveV6recordSo8CKRecordCvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV06FailedG4SaveVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV06failedG5SavesSayAG06FailedG4SaveVGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV06failedG7DeletesSDySo10CKRecordIDCSC11CKErrorCodeLeVGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV07deletedG3IDsSaySo10CKRecordIDCGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesV12savedRecordsSaySo8CKRecordCGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21SentRecordZoneChangesVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO21sentRecordZoneChangesyA2E04SentghI0VcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO22FetchedDatabaseChangesV9deletionsSaySo10CKDatabaseCAAE0G6ChangeO8DeletionVGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO22FetchedDatabaseChangesVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO22fetchedDatabaseChangesyA2E07FetchedgH0VcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO24FetchedRecordZoneChangesV13modificationsSaySo10CKDatabaseCAAE0gH6ChangeO12ModificationVGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO24FetchedRecordZoneChangesV9deletionsSaySo10CKDatabaseCAAE0gH6ChangeO8DeletionVGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO24FetchedRecordZoneChangesVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventO24fetchedRecordZoneChangesyA2E07FetchedghI0VcAEmFWC` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventOMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5EventOMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC13SerializationVMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC13SerializationVMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC13SerializationVSEAAMc` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC13SerializationVSeAAMc` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC24pendingRecordZoneChangesSayAC07PendinggH6ChangeOGvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC3add22pendingDatabaseChangesySayAC07PendingH6ChangeOG_tF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC3add24pendingRecordZoneChangesySayAC07PendinghI6ChangeOG_tF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5StateC6remove24pendingRecordZoneChangesySayAC07PendinghI6ChangeOG_tF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC5stateAC5StateCvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineC8databaseSo10CKDatabaseCvg` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineCMa` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineCMn` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit12CKSyncEngineCyA2C13ConfigurationVcfc` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegateMp` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegateP11handleEvent_04syncD0yAA0cD0C0G0O_AGtYaFTq` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegateP23nextFetchChangesOptions_04syncD0AA0cD0C0ghI0VAG0gH7ContextV_AGtYaFTq` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegateP25nextRecordZoneChangeBatch_04syncD0AA0cD0C0ghiJ0VSgAG18SendChangesContextV_AGtYaFTq` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegatePAAE23nextFetchChangesOptions_04syncD0AA0cD0C0ghI0VAG0gH7ContextV_AGtYaF` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit20CKSyncEngineDelegatePAAE23nextFetchChangesOptions_04syncD0AA0cD0C0ghI0VAG0gH7ContextV_AGtYaFTu` | 1 | codexbar |
| CloudKit.framework | `_$s8CloudKit21CKRecordValueProtocolMp` | 1 | clipy |
| CloudKit.framework | `_$sSC11CKErrorCodeLeV8CloudKitE21partialErrorsByItemIDSDys11AnyHashableVs5Error_pGSgvg` | 1 | orion |
| CloudKit.framework | `_$sSS8CloudKit21CKRecordValueProtocolAAWP` | 1 | clipy |
| CloudKit.framework | `_$sSb8CloudKit21CKRecordValueProtocolAAWP` | 1 | clipy |
| CloudKit.framework | `_$sSd8CloudKit21CKRecordValueProtocolAAWP` | 1 | clipy |
| CloudKit.framework | `_$sSi8CloudKit21CKRecordValueProtocolAAWP` | 1 | clipy |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE12subscription3forSo14CKSubscriptionCSS_tYaKF` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE12subscription3forSo14CKSubscriptionCSS_tYaKFTu` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE14DatabaseChangeO12ModificationV6zoneIDSo012CKRecordZoneH0Cvg` | 1 | clipy |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE14DatabaseChangeO12ModificationVMa` | 1 | clipy |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE16RecordZoneChangeO12ModificationVMn` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE17recordZoneChanges02inE4With5since11desiredKeys12resultsLimitSDySo10CKRecordIDCs6ResultOyAbCE06RecordE6ChangeO12ModificationVs5Error_pGG021modificationResultsByO0_SayAN8DeletionVG9deletionsSo08CKServerR5TokenC11changeTokenSb10moreComingtSo0neO0C_AZSgSaySSGSgSiSgtYaKF` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE17recordZoneChanges02inE4With5since11desiredKeys12resultsLimitSDySo10CKRecordIDCs6ResultOyAbCE06RecordE6ChangeO12ModificationVs5Error_pGG021modificationResultsByO0_SayAN8DeletionVG9deletionsSo08CKServerR5TokenC11changeTokenSb10moreComingtSo0neO0C_AZSgSaySSGSgSiSgtYaKFTu` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE19modifySubscriptions6saving8deletingSDySSs6ResultOySo14CKSubscriptionCs5Error_pGG11saveResults_SDySSAHyytsAK_pGG06deleteL0tSayAJG_SaySSGtYaKF` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE19modifySubscriptions6saving8deletingSDySSs6ResultOySo14CKSubscriptionCs5Error_pGG11saveResults_SDySSAHyytsAK_pGG06deleteL0tSayAJG_SaySSGtYaKFTu` | 1 | orion |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE7records3for11desiredKeysSDySo10CKRecordIDCs6ResultOySo0H0Cs5Error_pGGSayAHG_SaySSGSgtYaKF` | 1 | clipy |
| CloudKit.framework | `_$sSo10CKDatabaseC8CloudKitE7records3for11desiredKeysSDySo10CKRecordIDCs6ResultOySo0H0Cs5Error_pGGSayAHG_SaySSGSgtYaKFTu` | 1 | clipy |
| CloudKit.framework | `_$sSo16CKQueryOperationC8CloudKitE16queryResultBlockys0F0OySo0A6CursorCSgs5Error_pGcSgvs` | 1 | orion |
| CloudKit.framework | `_$sSo16CKQueryOperationC8CloudKitE18recordMatchedBlockySo10CKRecordIDC_s6ResultOySo0H0Cs5Error_pGtcSgvs` | 1 | orion |
| CloudKit.framework | `_$sSo23CKRecordKeyValueSettingP8CloudKitEyAC0aC8Protocol_pSgSScis` | 1 | clipy |
| CloudKit.framework | `_$sSo23CKRecordKeyValueSettingP8CloudKitEyqd__SgSScAC0aC8ProtocolRd__luig` | 1 | clipy |
| CloudKit.framework | `_$sSo24CKModifyRecordsOperationC8CloudKitE06modifyB11ResultBlockys0G0Oyyts5Error_pGcSgvs` | 1 | orion |
| CloudKit.framework | `_$sSo24CKModifyRecordsOperationC8CloudKitE13recordsToSave09recordIDsG6DeleteABSaySo8CKRecordCGSg_SaySo0L2IDCGSgtcfC` | 1 | orion |
| CloudKit.framework | `_$sSo24CKModifyRecordsOperationC8CloudKitE18perRecordSaveBlockySo10CKRecordIDC_s6ResultOySo0J0Cs5Error_pGtcSgvs` | 1 | orion |
| CloudKit.framework | `_$sSo24CKModifyRecordsOperationC8CloudKitE20perRecordDeleteBlockySo10CKRecordIDC_s6ResultOyyts5Error_pGtcSgvs` | 1 | orion |
| CloudKit.framework | `_$sSo24CKRecordZoneSubscriptionC8CloudKitE6zoneID012subscriptionG0ABSo0abG0C_SStcfC` | 1 | orion |
| CloudKit.framework | `_$sSo29CKFetchShareMetadataOperationC8CloudKitE03perbC11ResultBlocky10Foundation3URLV_s0H0OySo07CKShareC0Cs5Error_pGtcSgvs` | 1 | clipy |
| CloudKit.framework | `_$sSo7CKQueryC8CloudKitE10recordType9predicateABSS_So11NSPredicateCtcfC` | 1 | orion |
| CloudKit.framework | `_$sSo8CKRecordC8CloudKitE10SystemTypeO5shareSSvgZ` | 1 | clipy |
| CloudKit.framework | `_$ss5Int64V8CloudKit21CKRecordValueProtocolACWP` | 1 | clipy |
| CloudKit.framework | `_$ss6UInt64V8CloudKit21CKRecordValueProtocolACWP` | 1 | clipy |
| CloudKit.framework | `_CKErrorUserDidResetEncryptedDataKey` | 1 | codexbar |
| CloudKit.framework | `_CKOwnerDefaultName` | 1 | flycut |
| CloudKit.framework | `_CKQueryOperationMaximumResults` | 1 | bettertouchtool |
| CloudKit.framework | `_CKRecordChangedErrorClientRecordKey` | 1 | clipy |
| CloudKit.framework | `_CKRecordChangedErrorServerRecordKey` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKDatabase` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKDatabaseSubscription` | 1 | whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchDatabaseChangesOperation` | 1 | whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchRecordChangesOperation` | 1 | flycut |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchRecordsOperation` | 1 | whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchShareMetadataOperation` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKFetchWebAuthTokenOperation` | 1 | whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKModifySubscriptionsOperation` | 1 | bettertouchtool |
| CloudKit.framework | `_OBJC_CLASS_$_CKOperationGroup` | 1 | whatsapp |
| CloudKit.framework | `_OBJC_CLASS_$_CKQuerySubscription` | 1 | flycut |
| CloudKit.framework | `_OBJC_CLASS_$_CKRecordZoneNotification` | 1 | orion |
| CloudKit.framework | `_OBJC_CLASS_$_CKReference` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKShare` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKShareMetadata` | 1 | clipy |
| CloudKit.framework | `_OBJC_CLASS_$_CKSubscription` | 1 | whatsapp |
| CoreLocation.framework | `_kCLDistanceFilterNone` | 1 | wechat |
| CoreServices.framework | `_FSPathCopyObjectSync` | 1 | crossover |
| CoreServices.framework | `_FSPathMoveObjectToTrashSync` | 1 | onedrive |
| CoreServices.framework | `_LSSetHandlerOptionsForContentType` | 1 | microsoft-outlook |
| CoreServices.framework | `_MDQueryCopySortingAttributes` | 1 | microsoft-outlook |
| CoreServices.framework | `_MDQuerySetSortComparatorBlock` | 1 | microsoft-outlook |
| CoreServices.framework | `_OBJC_CLASS_$_LSAppLink` | 1 | orion |
| CoreServices.framework | `_OBJC_CLASS_$_LSBundleProxy` | 1 | orion |
| CoreServices.framework | `_OBJC_CLASS_$_LSDatabaseContext` | 1 | orion |
| CoreServices.framework | `_OBJC_CLASS_$__LSOpenConfiguration` | 1 | orion |
| CoreServices.framework | `_TECClearConverterContextInfo` | 1 | qgis |
| CoreServices.framework | `_TECGetWebTextEncodings` | 1 | orion |
| CoreServices.framework | `__LSApplicationCheckIn` | 1 | orion |
| CoreServices.framework | `__LSCopyApplicationInformationItem` | 1 | orion |
| CoreServices.framework | `__LSCopyLibraryItemURLs` | 1 | dropbox |
| CoreServices.framework | `__LSGetCurrentApplicationASN` | 1 | orion |
| CoreServices.framework | `__LSOpenURLsUsingBundleIdentifierWithCompletionHandler` | 1 | orion |
| CoreServices.framework | `__LSSetApplicationInformationItem` | 1 | orion |
| CoreServices.framework | `__kLSDisplayNameKey` | 1 | orion |
| CoreServices.framework | `__kLSOpenOptionActivateKey` | 1 | orion |
| CoreServices.framework | `__kLSOpenOptionAddToRecentsKey` | 1 | orion |
| CoreServices.framework | `__kLSOpenOptionHideKey` | 1 | orion |
| CoreServices.framework | `__kLSOpenOptionPreferRunningInstanceKey` | 1 | orion |
| CoreServices.framework | `__kLSPersistenceSuppressRelaunchAtLoginKey` | 1 | orion |
| CoreServices.framework | `_kMDItemDownloadedDate` | 1 | orion |
| CoreServices.framework | `_kMDItemDueDate` | 1 | microsoft-outlook |
| CoreServices.framework | `_kMDItemPhoneNumbers` | 1 | microsoft-outlook |
| CoreServices.framework | `_kMDItemURL` | 1 | alfred |
| CryptoKit.framework | `_$s9CryptoKit6DigestPAAE11descriptionSSvg` | 1 | tailscale-app |
| ExtensionKit.framework | `_$s12ExtensionKit012PrimitiveAppA5SceneV2id7content12onConnectionACSS_xycSbSo15NSXPCConnectionCctc7SwiftUI4ViewRzlufC` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit012PrimitiveAppA5SceneVAA0daE0AAWP` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit012PrimitiveAppA5SceneVMn` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA18SceneConfigurationVMn` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA18SceneConfigurationVyACxyXAcAA0caD0RzlufC` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA5SceneMp` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA5SceneP05_makeD04withAA09PrimitivecaD0VSgSS_tFTq` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA5SceneP4BodyAC_AaBTn` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA5SceneP4body4BodyQzvgTq` | 1 | cmux |
| ExtensionKit.framework | `_$s12ExtensionKit03AppA5ScenePAAE05_makeD04withAA09PrimitivecaD0VSgSS_tF` | 1 | cmux |
| ExtensionKit.framework | `_$s4Body12ExtensionKit03AppB5ScenePTl` | 1 | cmux |
| ExtensionKit.framework | `_$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationV03appD07sceneIDAE0D10Foundation03AppD8IdentityV_SStcfC` | 1 | cmux |
| ExtensionKit.framework | `_$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationVMa` | 1 | cmux |
| ExtensionKit.framework | `_$sSo20EXHostViewControllerC12ExtensionKitE13ConfigurationVMn` | 1 | cmux |
| ExtensionKit.framework | `_$sSo20EXHostViewControllerC12ExtensionKitE13configurationAbCE13ConfigurationVSgvs` | 1 | cmux |
| Intents.framework | `_OBJC_CLASS_$_INSearchForMessagesIntent` | 1 | whatsapp |
| Intents.framework | `_OBJC_CLASS_$_INStartCallIntent` | 1 | whatsapp |
| Security.framework | `_OBJC_CLASS_$_SecKeyProxy` | 1 | orion |
| Security.framework | `_SecAccessControlCopyData` | 1 | orion |
| Security.framework | `_SecAccessControlCreateFromData` | 1 | orion |
| Security.framework | `_SecCertificateGetSignatureHashAlgorithm` | 1 | orion |
| Security.framework | `_SecCodeValidateFileResource` | 1 | orion |
| Security.framework | `_SecCreateSharedWebCredentialPassword` | 1 | orion |
| Security.framework | `_SecKeychainItemCopyFromPersistentReference` | 1 | orion |
| Security.framework | `_SecKeychainItemCreatePersistentReference` | 1 | orion |
| Security.framework | `_SecTrustDeserialize` | 1 | orion |
| Security.framework | `_SecTrustSerialize` | 1 | orion |
| Security.framework | `_SecTrustSetClientAuditToken` | 1 | orion |
| Security.framework | `_kSecACLAuthorizationExportClear` | 1 | orion |
| Security.framework | `_kSecAttrAlias` | 1 | orion |
| Security.framework | `_kSecAttrNoLegacy` | 1 | orion |
| Security.framework | `_kSecTrustExtendedValidation` | 1 | orion |
| Security.framework | `_sec_protocol_options_set_tls_ocsp_enabled` | 1 | orion |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsV13AsyncIteratorV4nextACSgyYaF` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsV13AsyncIteratorV4nextACSgyYaFTu` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsV13AsyncIteratorVMa` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit10StorefrontV11StorefrontsV17makeAsyncIteratorAE0fG0VyF` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit11TransactionV10signedDate10Foundation0E0Vvg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsV13AsyncIteratorVMn` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsVMn` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit11TransactionV12TransactionsVSciAAMc` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit11TransactionV18beginRefundRequest3for2inAC0eF6StatusOs6UInt64V_So13UIWindowSceneCtYaKFZ` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV18beginRefundRequest3for2inAC0eF6StatusOs6UInt64V_So13UIWindowSceneCtYaKFZTu` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV18webOrderLineItemIDSSSgvg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV2eeoiySbAC_ACtFZ` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferV11PaymentModeV9freeTrialAGvgZ` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferV11PaymentModeVMa` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferV11PaymentModeVMn` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferV11PaymentModeVSQAAMc` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferV11paymentModeAE07PaymentF0VSgvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferVMa` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5OfferVMn` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV5offerAC5OfferVSgvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit11TransactionV6ReasonV7renewalAEvgZ` | 1 | nordvpn |
| StoreKit.framework | `_$s8StoreKit11TransactionV6ReasonVMa` | 1 | nordvpn |
| StoreKit.framework | `_$s8StoreKit11TransactionV6ReasonVSQAAMc` | 1 | nordvpn |
| StoreKit.framework | `_$s8StoreKit11TransactionV6reasonAC6ReasonVvg` | 1 | nordvpn |
| StoreKit.framework | `_$s8StoreKit11TransactionV7offerIDSSSgvg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionV9OfferTypeV8rawValueAESi_tcfC` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionVSHAAMc` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit11TransactionVs28CustomDebugStringConvertibleAAMc` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit12BackingValueO2eeoiySbAC_ACtFZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV7backingAA12BackingValueOvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV7refreshAA18VerificationResultOyACGyYaKFZ` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14AppTransactionV7refreshAA18VerificationResultOyACGyYaKFZTu` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV0C7IntentsV13AsyncIteratorVMa` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV0C7IntentsV13AsyncIteratorVScIAAMc` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV0C7IntentsV17makeAsyncIteratorAE0gH0VyF` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV0C7IntentsVMa` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV7intentsAC0C7IntentsVvgZ` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentV7productAA7ProductVvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentVMa` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit14PurchaseIntentVMn` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit18VerificationResultO0C5ErrorOMa` | 1 | nordvpn |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOA2A11TransactionVRszlE11payloadData10Foundation0G0Vvg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOAASHRzlE9hashValueSivg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit18VerificationResultOAAs28CustomDebugStringConvertibleRzlE16debugDescriptionSSvg` | 1 | duckduckgo |
| StoreKit.framework | `_$s8StoreKit7ProductV0C4TypeVMn` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorOMn` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV13PurchaseErrorOs0E0AAMc` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV26simulatesAskToBuyInSandboxyAESbFZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV6custom3key5valueAESS_10Foundation4DataVtFZ` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV14PurchaseOptionV6custom3key5valueAESS_SStFZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0V06recentD9StartDate10Foundation0I0Vvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV07RenewalE0V07currentC2IDSSvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV7expiredAGvgZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV7revokedAGvgZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV12RenewalStateV8rawValueSivg` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV16SubscriptionInfoV6StatusVSQAAMc` | 1 | protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV0E4TypeV11promotionalAGvgZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV0E4TypeV12introductoryAGvgZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV0E4TypeVSQAAMc` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV17SubscriptionOfferV11PaymentModeV10payUpFrontAGvgZ` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV17isFamilyShareableSbvg` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO16debugDescriptionSSvg` | 1 | whatsapp |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV4UnitO20localizedDescriptionSSvg` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodV9formatted_13referenceDate12FormatOutputQzx_10Foundation0H0VtAJ0I5StyleRzSnyALG0I5InputRtzlF` | 1 | protonvpn |
| StoreKit.framework | `_$s8StoreKit7ProductV18SubscriptionPeriodVSQAAMc` | 1 | bartender |
| StoreKit.framework | `_$s8StoreKit7ProductV2idSSvpMV` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductVSQAAMc` | 1 | macwhisper |
| StoreKit.framework | `_$s8StoreKit7ProductVs12IdentifiableAAMc` | 1 | macwhisper |
| StoreKit.framework | `_OBJC_CLASS_$_SKAdImpression` | 1 | whatsapp |
| StoreKit.framework | `_OBJC_CLASS_$_SKAdNetwork` | 1 | whatsapp |
| StoreKit.framework | `_OBJC_CLASS_$_SKCloudServiceController` | 1 | cherry-studio |
| StoreKit.framework | `_OBJC_CLASS_$_SKDownload` | 1 | localsend |
| StoreKit.framework | `_OBJC_CLASS_$_SKOverlay` | 1 | whatsapp |
| StoreKit.framework | `_OBJC_CLASS_$_SKOverlayAppConfiguration` | 1 | whatsapp |
| StoreKit.framework | `_OBJC_CLASS_$_SKProductDiscount` | 1 | bartender |
| StoreKit.framework | `_OBJC_CLASS_$_SKRequest` | 1 | bartender |
| StoreKit.framework | `_OBJC_CLASS_$_SKStoreProductViewController` | 1 | whatsapp |
| StoreKit.framework | `_OBJC_METACLASS_$_SKReceiptRefreshRequest` | 1 | protonvpn |
| libswiftCloudKit.dylib | `_$s10Foundation4DateV8CloudKit21CKRecordValueProtocolADWP` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSC11CKErrorCodeLeV8CloudKitE12clientRecordSo8CKRecordCSgvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSC11CKErrorCodeLeV8CloudKitE12serverRecordSo8CKRecordCSgvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSC11CKErrorCodeLeV8CloudKitE17retryAfterSecondsSdSgvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSC11CKErrorCodeLeV8CloudKitE21partialErrorsByItemIDSDys11AnyHashableVs5Error_pGSgvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSS8CloudKit21CKRecordValueProtocolAAWP` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSayxG8CloudKit21CKRecordValueProtocolA2bCRzlMc` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSi8CloudKit21CKRecordValueProtocolAAWP` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo10CKDatabaseC8CloudKitE17modifyRecordZones6saving8deletingSDySo14CKRecordZoneIDCs6ResultOySo0iJ0Cs5Error_pGG11saveResults_SDyAhJyytsAM_pGG06deleteO0tSayALG_SayAHGtYaKF` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo10CKDatabaseC8CloudKitE17modifyRecordZones6saving8deletingSDySo14CKRecordZoneIDCs6ResultOySo0iJ0Cs5Error_pGG11saveResults_SDyAhJyytsAM_pGG06deleteO0tSayALG_SayAHGtYaKFTu` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo10CKRecordIDC8CloudKitE10recordName04zoneB0ABSS_So0a4ZoneB0CtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo11CKContainerC8CloudKitE14configuredWith13configuration5group4bodyxSo24CKOperationConfigurationCSg_So0I5GroupCSgxABYaKXEtYaKlF` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo11CKContainerC8CloudKitE14configuredWith13configuration5group4bodyxSo24CKOperationConfigurationCSg_So0I5GroupCSgxABYaKXEtYaKlFTu` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo14CKNotificationC8CloudKitE14subscriptionIDSSSgvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo14CKRecordZoneIDC8CloudKitE8zoneName05ownerG0ABSS_SStcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo22CKDatabaseSubscriptionC8CloudKitE10recordTypeSSSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo22CKDatabaseSubscriptionC8CloudKitE14subscriptionIDABSS_tcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo23CKFetchRecordsOperationC8CloudKitE05fetchB11ResultBlockys0G0Oyyts5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo23CKFetchRecordsOperationC8CloudKitE11desiredKeysSaySSGSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo23CKFetchRecordsOperationC8CloudKitE20perRecordResultBlockySo10CKRecordIDC_s0H0OySo0J0Cs5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo23CKRecordKeyValueSettingP8CloudKitEyAC0aC8Protocol_pSgSScis` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo23CKRecordKeyValueSettingP8CloudKitEyqd__SgSScAC0aC8ProtocolRd__luig` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo24CKModifyRecordsOperationC8CloudKitE06modifyB11ResultBlockys0G0Oyyts5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo24CKModifyRecordsOperationC8CloudKitE13recordsToSave09recordIDsG6DeleteABSaySo8CKRecordCGSg_SaySo0L2IDCGSgtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo24CKModifyRecordsOperationC8CloudKitE18perRecordSaveBlockySo10CKRecordIDC_s6ResultOySo0J0Cs5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo24CKModifyRecordsOperationC8CloudKitE20perRecordDeleteBlockySo10CKRecordIDC_s6ResultOyyts5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo28CKFetchWebAuthTokenOperationC8CloudKitE05fetchbcD11ResultBlockys0I0OySSs5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo28CKModifyRecordZonesOperationC8CloudKitE03perB13ZoneSaveBlockySo08CKRecordH2IDC_s6ResultOySo0kH0Cs5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo28CKModifyRecordZonesOperationC8CloudKitE03perB15ZoneDeleteBlockySo08CKRecordH2IDC_s6ResultOyyts5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo28CKModifyRecordZonesOperationC8CloudKitE06modifybC11ResultBlockys0H0Oyyts5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo28CKModifyRecordZonesOperationC8CloudKitE06recordC6ToSave0g7ZoneIDsH6DeleteABSaySo08CKRecordJ0CGSg_SaySo0mJ2IDCGSgtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo31CKFetchDatabaseChangesOperationC8CloudKitE05fetchbC11ResultBlockys0H0OySo19CKServerChangeTokenC06serverkL0_Sb10moreComingts5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo33CKFetchRecordZoneChangesOperationC8CloudKitE05fetchbcD11ResultBlockys0I0Oyyts5Error_pGcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo33CKFetchRecordZoneChangesOperationC8CloudKitE06recordC16FetchResultBlockySo08CKRecordC2IDC_s0J0OySo19CKServerChangeTokenC06serveroP0_10Foundation4DataVSg06clientopS0Sb10moreComingts5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo33CKFetchRecordZoneChangesOperationC8CloudKitE06recordC3IDs016configurationsBybC2IDABSaySo08CKRecordcL0CGSg_SDyAGSo0abcD13ConfigurationCGSgtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo33CKFetchRecordZoneChangesOperationC8CloudKitE21recordWasChangedBlockySo10CKRecordIDC_s6ResultOySo0L0Cs5Error_pGtcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo33CKFetchRecordZoneChangesOperationC8CloudKitE27recordWithIDWasDeletedBlockySo10CKRecordIDC_SStcSgvs` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo37CKFetchRecordZoneChangesConfigurationC8CloudKitE25previousServerChangeToken12resultsLimit11desiredKeysABSo08CKServerjK0CSg_SiSgSaySSGSgtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo8CKRecordC8CloudKitE10recordType0D2IDABSS_So0aF0CtcfC` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo8CKRecordC8CloudKitE10recordTypeSSvg` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo8CKRecordC8CloudKitE7allKeysSaySSGyF` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo8CKRecordC8CloudKitEySo0A5Value_pSgSScig` | 1 | whatsapp |
| libswiftCloudKit.dylib | `_$sSo8CKRecordC8CloudKitEySo0A5Value_pSgSScis` | 1 | whatsapp |
| libswiftUniformTypeIdentifiers.dylib | `_$s22UniformTypeIdentifiers6UTTypeV13calendarEventACvgZ` | 1 | microsoft-outlook |
| libswiftUniformTypeIdentifiers.dylib | `_$s22UniformTypeIdentifiers6UTTypeV3logACvgZ` | 1 | microsoft-outlook |
