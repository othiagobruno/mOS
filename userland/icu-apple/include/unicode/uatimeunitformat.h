// mOS — extensões da Apple na libicucore (uatmufmt_*): padrões de duração ("h:mm:ss") e de lista de unidades
// ("{0}, {1}") do CLDR. Nomes e assinaturas da Apple; implementação do mOS em mos_apple_ext.cpp.
#ifndef MOS_UATIMEUNITFORMAT_H
#define MOS_UATIMEUNITFORMAT_H
#include "unicode/utypes.h"
typedef enum UATimeUnitStyle {
    UATIMEUNITSTYLE_FULL, UATIMEUNITSTYLE_ABBREVIATED, UATIMEUNITSTYLE_NARROW, UATIMEUNITSTYLE_SHORTER,
    UATIMEUNITSTYLE_COUNT
} UATimeUnitStyle;
typedef enum UATimeUnitTimePattern {
    UATIMEUNITTIMEPAT_HM, UATIMEUNITTIMEPAT_HMS, UATIMEUNITTIMEPAT_MS, UATIMEUNITTIMEPAT_COUNT
} UATimeUnitTimePattern;
typedef enum UATimeUnitListPattern {
    UATIMEUNITLISTPAT_TWO_ONLY, UATIMEUNITLISTPAT_END_PIECE, UATIMEUNITLISTPAT_MIDDLE_PIECE,
    UATIMEUNITLISTPAT_START_PIECE, UATIMEUNITLISTPAT_COUNT
} UATimeUnitListPattern;
U_CAPI int32_t U_EXPORT2 uatmufmt_getTimePattern(const char *locale, UATimeUnitTimePattern type, UChar *result,
                                                 int32_t resultCapacity, UErrorCode *status);
U_CAPI int32_t U_EXPORT2 uatmufmt_getListPattern(const char *locale, UATimeUnitStyle style, UATimeUnitListPattern type,
                                                 UChar *result, int32_t resultCapacity, UErrorCode *status);
#endif
