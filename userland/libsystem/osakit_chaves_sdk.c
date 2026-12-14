/*
 * mOS libSystem — OSAKit: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o OSAKit do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(OSAScriptErrorAppAddressKey, "OSAScriptErrorAppAddressKey")
K(OSAScriptErrorAppName, "OSAScriptErrorAppNameKey")
K(OSAScriptErrorBriefMessage, "OSAScriptErrorBriefMessageKey")
K(OSAScriptErrorExpectedTypeKey, "OSAScriptErrorExpectedTypeKey")
K(OSAScriptErrorMessage, "OSAScriptErrorMessageKey")
K(OSAScriptErrorNumber, "OSAScriptErrorNumberKey")
K(OSAScriptErrorOffendingObjectKey, "OSAScriptErrorOffendingObjectKey")
K(OSAScriptErrorPartialResultKey, "OSAScriptErrorPartialResultKey")
K(OSAScriptErrorRange, "OSAScriptErrorRangeKey")
K(OSAStorageApplicationBundleType, "application bundle")
K(OSAStorageApplicationType, "application")
K(OSAStorageScriptBundleType, "script bundle")
K(OSAStorageScriptType, "script")
K(OSAStorageTextType, "text")
