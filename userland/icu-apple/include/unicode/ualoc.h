// mOS — extensões da Apple na libicucore (ualoc_*): os nomes e as assinaturas da API C que a libicucore do macOS
// exporta e o ICU4C não tem. Implementação do mOS em mos_apple_ext.cpp, sobre o ICU4C.
#ifndef MOS_UALOC_H
#define MOS_UALOC_H
#include "unicode/utypes.h"
/// identificador canônico do locale, no formato da ICU ("en_US", "zh_Hant_TW")
U_CAPI int32_t U_EXPORT2 ualoc_canonicalForm(const char *localeID, char *canonical, int32_t canonicalCapacity,
                                             UErrorCode *err);
/// o locale "pai" (en_GB -> en_001 -> en); vazio para a raiz
U_CAPI int32_t U_EXPORT2 ualoc_getAppleParent(const char *localeID, char *parent, int32_t parentCapacity,
                                              UErrorCode *err);
#endif
