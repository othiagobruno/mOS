/*
 * mOS libSystem — SharedWithYou: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o SharedWithYou do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(NSPasteboardTypeCollaborationMetadata, "com.apple.SharedWithYou.SWCollaborationMetadata")
K(SWCollaborationMetadataTypeIdentifier, "com.apple.SharedWithYou.SWCollaborationMetadata")

/* exportadas sem header */
K(NSPasteboardTypePendingCollaboration, "com.apple.SharedWithYou.SWPendingCollaboration")
K(SWHighlightErrorDomain, "com.apple.SharedWithYou.SWHighlightErrorDomain")
