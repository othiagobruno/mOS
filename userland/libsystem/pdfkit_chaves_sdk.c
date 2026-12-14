/*
 * mOS libSystem — PDFKit: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o PDFKit do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(PDFAppearanceCharacteristicsKeyBackgroundColor, "BG")
K(PDFAppearanceCharacteristicsKeyBorderColor, "BC")
K(PDFAppearanceCharacteristicsKeyCaption, "CA")
K(PDFAppearanceCharacteristicsKeyDownCaption, "AC")
K(PDFAppearanceCharacteristicsKeyRolloverCaption, "RC")
K(PDFAppearanceCharacteristicsKeyRotation, "R")
K(PDFBorderKeyDashPattern, "D")
K(PDFBorderKeyLineWidth, "W")
K(PDFBorderKeyStyle, "S")
K(kPDFAnnotationKey_Inklist, "/Inklist")
