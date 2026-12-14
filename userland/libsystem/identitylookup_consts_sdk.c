/*
 * mOS libSystem — IdentityLookup: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o IdentityLookup do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(ILMessageFilterErrorDomain, "com.apple.IdentityLookup.error.messagefilter")

/* exportadas sem header */
K(ILClassificationUIExtensionPointIdentifier, "com.apple.identitylookup.classification-ui")
K(ILMessageFilterExtensionPointIdentifier, "com.apple.identitylookup.message-filter")
K(ILMessageFilterPrivateErrorDomain, "com.apple.IdentityLookup.error.messagefilter.private")
