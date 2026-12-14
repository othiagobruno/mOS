// mOS — extensão da Apple na libicucore (uameasfmt_getUnitsForUsage): a unidade preferida de um locale para um uso
// (temperatura do tempo: Celsius ou Fahrenheit). Nomes da Apple; só a categoria de temperatura, e os valores do enum
// são do mOS. Implementação em mos_apple_ext.cpp.
#ifndef MOS_UAMEASUREFORMAT_H
#define MOS_UAMEASUREFORMAT_H
#include "unicode/utypes.h"
typedef enum UAMeasureUnit {
    UAMEASUNIT_TEMPERATURE_CELSIUS = (19 << 8) + 0,
    UAMEASUNIT_TEMPERATURE_FAHRENHEIT = (19 << 8) + 1,
    UAMEASUNIT_TEMPERATURE_GENERIC = (19 << 8) + 2,
    UAMEASUNIT_TEMPERATURE_KELVIN = (19 << 8) + 3
} UAMeasureUnit;
U_CAPI int32_t U_EXPORT2 uameasfmt_getUnitsForUsage(const char *locale, const char *category, const char *usage,
                                                    UAMeasureUnit *units, int32_t unitsCapacity, UErrorCode *status);
#endif
