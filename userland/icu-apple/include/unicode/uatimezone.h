// mOS — extensão da Apple na libicucore (uatimezone_*): fuso horário opaco com o nome localizado. Nomes da Apple;
// os valores do enum são do mOS. Implementação em mos_apple_ext.cpp, sobre icu::TimeZone.
#ifndef MOS_UATIMEZONE_H
#define MOS_UATIMEZONE_H
#include "unicode/utypes.h"
typedef void UATimeZone;
typedef enum UTimeZoneDisplayNameType {
    UTIMEZONE_SHORT = 1, UTIMEZONE_LONG, UTIMEZONE_SHORT_DST, UTIMEZONE_LONG_DST
} UTimeZoneDisplayNameType;
U_CAPI UATimeZone *U_EXPORT2 uatimezone_open(const UChar *zoneID, int32_t len, UErrorCode *status);
U_CAPI void U_EXPORT2 uatimezone_close(UATimeZone *zone);
U_CAPI int32_t U_EXPORT2 uatimezone_getDisplayName(const UATimeZone *zone, UTimeZoneDisplayNameType type,
                                                   const char *locale, UChar *result, int32_t resultCapacity,
                                                   UErrorCode *status);
#endif
