/*
 * mOS libSystem — SystemExtensions: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o SystemExtensions do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(NSSystemExtensionUsageDescriptionKey, "NSSystemExtensionUsageDescription")
K(OSBundleUsageDescriptionKey, "OSBundleUsageDescription")
K(OSRelatedKernelExtensionKey, "OSRelatedKernelExtension")

/* exportadas sem header */
K(OSSystemExtensionCategoryIdentifierCoreMediaIO, "com.apple.system_extension.cmio")
K(OSSystemExtensionCategoryIdentifierDriverExtension, "com.apple.system_extension.driver_extension")
K(OSSystemExtensionCategoryIdentifierEndpointSecurity, "com.apple.system_extension.endpoint_security")
K(OSSystemExtensionCategoryIdentifierNetworkExtension, "com.apple.system_extension.network_extension")
