// mOS — outras extensões da Apple na libicucore que o ICU4C não tem: o campo de um caractere de padrão de data e o
// atributo de minimização do intervalo de datas. Nomes e assinaturas da Apple; implementação em mos_apple_ext.cpp.
#ifndef MOS_UAPPLE_MISC_H
#define MOS_UAPPLE_MISC_H
#include "unicode/udat.h"
#include "unicode/udateintervalformat.h"
U_CAPI UDateFormatField U_EXPORT2 udat_patternCharToDateFormatField(UChar ch);
typedef enum UDateIntervalFormatAttribute { UDTITVFMT_MINIMIZE_TYPE } UDateIntervalFormatAttribute;
typedef enum UDateIntervalFormatAttributeValue {
    UDTITVFMT_MINIMIZE_NONE, UDTITVFMT_MINIMIZE_ADJACENT_MONTHS, UDTITVFMT_MINIMIZE_ADJACENT_DAYS
} UDateIntervalFormatAttributeValue;
U_CAPI void U_EXPORT2 udtitvfmt_setAttribute(UDateIntervalFormat *formatter, UDateIntervalFormatAttribute attr,
                                             UDateIntervalFormatAttributeValue value, UErrorCode *status);
#endif
