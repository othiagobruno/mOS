/*
 * mOS libSystem — ATS: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o ATS do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(kATSAutoActivationConfirmDontShowAgainKey, "DontShow")
K(kATSAutoActivationConfirmResultKey, "Result")
K(kATSValidationActivationInfo, "activationinfo")
K(kATSValidationActivationInfoKeep, "activationinforetain")
K(kATSValidationDontRunHiLevelAPITests, "hilevelapitests")
K(kATSValidationDynamicActivationInfo, "getactivationinto")
K(kATSValidationDynamicGlyphTests, "performglyphtests")
K(kATSValidationFontMD5, "md5")
K(kATSValidationFontSummaryOnly, "fontsummary")
K(kATSValidationGenerateFontChecksum, "generatechecksum")
K(kATSValidationIgnoreDumpFiles, "ignoredumpfiles")
K(kATSValidationIgnoreErrors, "ignoreerrors")
K(kATSValidationOverallResult, "overallresult")
K(kATSValidationPostScriptName, "fontname")
K(kATSValidationResults, "results")
K(kATSValidationRuleAuthor, "author")
K(kATSValidationRuleComponents, "components")
K(kATSValidationRuleCoverage, "coverage")
K(kATSValidationRuleDescription, "kATSFontTestDescriptionKey")
K(kATSValidationRuleFormat, "format")
K(kATSValidationRuleName, "kATSFontTestNameKey")
K(kATSValidationRulePriority, "priority")
K(kATSValidationRuleResult, "result")
K(kATSValidationRuleSeverity, "severity")
K(kATSValidationRuleVersion, "version")
K(kATSValidationRulesList, "ruleslist")
K(kATSValidationRunDynamic, "dynamic")
K(kATSValidationSkipDuplicateFontCheck, "skipduplicates")
K(kATSValidationTestsFailed, "fail")
K(kATSValidationTestsPassed, "pass")
K(kATSValidationTestsRun, "run")
K(kATSValidationTestsWarned, "warn")
