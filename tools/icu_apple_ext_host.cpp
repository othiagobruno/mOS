// mOS — teste de host das extensões da Apple na libicucore (userland/icu-apple/mos_apple_ext.cpp), contra o ICU4C
// 74.2 de build/icu e o icudt74l.dat (o tools/build-icu.sh já compila o mos_apple_ext.o em build/icu/obj). Comando:
//   zig c++ -target x86_64-macos.12.0 -include build/icu/icu_mos_config.h -I.tools/icu-dl/icu/source/common -I.tools/icu-dl/icu/source/i18n \
//     -Iuserland/icu-apple/include tools/icu_apple_ext_host.cpp build/icu/obj/*.o -o icu_ext_test && ./icu_ext_test build/icu
#include "unicode/ualoc.h"
#include "unicode/uatimeunitformat.h"
#include "unicode/uameasureformat.h"
#include "unicode/uatimezone.h"
#include "unicode/uapple_misc.h"
#include "unicode/putil.h"
#include "unicode/ustring.h"
#include "unicode/udat.h"
#include <stdio.h>
#include <string.h>

static int falhas = 0, total = 0;
static void ok(bool c, const char *nome) { total++; if (!c) { falhas++; printf("FALHA: %s\n", nome); } }
static const char *u8(const UChar *s, int32_t n) {
    static char b[256];
    UErrorCode st = U_ZERO_ERROR;
    u_strToUTF8(b, sizeof b, nullptr, s, n, &st);
    return U_SUCCESS(st) ? b : "?";
}

int main(int argc, char **argv) {
    u_setDataDirectory(argc > 1 ? argv[1] : "build/icu");
    char c[64];
    UChar u[128];
    UErrorCode st = U_ZERO_ERROR;
    ualoc_canonicalForm("en-us", c, sizeof c, &st);
    ok(U_SUCCESS(st) && strcmp(c, "en_US") == 0, "ualoc_canonicalForm en-us");
    st = U_ZERO_ERROR; ualoc_getAppleParent("en_GB", c, sizeof c, &st);
    printf("pai de en_GB: %s\n", c);
    ok(U_SUCCESS(st) && strcmp(c, "en_001") == 0, "ualoc_getAppleParent en_GB -> en_001");
    st = U_ZERO_ERROR; ualoc_getAppleParent("pt_BR", c, sizeof c, &st);
    ok(U_SUCCESS(st) && strcmp(c, "pt") == 0, "ualoc_getAppleParent pt_BR -> pt");
    st = U_ZERO_ERROR; ualoc_getAppleParent("pt", c, sizeof c, &st);
    ok(U_SUCCESS(st) && c[0] == 0, "ualoc_getAppleParent pt -> raiz");

    st = U_ZERO_ERROR; int32_t n = uatmufmt_getTimePattern("en_US", UATIMEUNITTIMEPAT_HMS, u, 128, &st);
    printf("hms en_US: %s\n", u8(u, n));
    ok(U_SUCCESS(st) && strcmp(u8(u, n), "h:mm:ss") == 0, "uatmufmt_getTimePattern hms en_US");
    st = U_ZERO_ERROR; n = uatmufmt_getTimePattern("pt_BR", UATIMEUNITTIMEPAT_MS, u, 128, &st);
    ok(U_SUCCESS(st) && strcmp(u8(u, n), "m:ss") == 0, "uatmufmt_getTimePattern ms pt_BR");
    st = U_ZERO_ERROR; n = uatmufmt_getListPattern("en_US", UATIMEUNITSTYLE_FULL, UATIMEUNITLISTPAT_TWO_ONLY, u, 128, &st);
    printf("lista 2 en_US: %s\n", u8(u, n));
    ok(U_SUCCESS(st) && strcmp(u8(u, n), "{0}, {1}") == 0, "uatmufmt_getListPattern unit 2 en_US");
    st = U_ZERO_ERROR; n = uatmufmt_getListPattern("pt_BR", UATIMEUNITSTYLE_FULL, UATIMEUNITLISTPAT_END_PIECE, u, 128, &st);
    printf("lista fim pt_BR: %s\n", u8(u, n));
    ok(U_SUCCESS(st) && strcmp(u8(u, n), "{0} e {1}") == 0, "uatmufmt_getListPattern unit end pt_BR");
    st = U_ZERO_ERROR; n = uatmufmt_getListPattern("de_DE", UATIMEUNITSTYLE_SHORTER, UATIMEUNITLISTPAT_END_PIECE, u, 128, &st);
    ok(U_SUCCESS(st) && strcmp(u8(u, n), "{0} {1}") == 0, "uatmufmt_getListPattern condensado de_DE (só espaço, como no macOS)");

    UAMeasureUnit mu;
    st = U_ZERO_ERROR; n = uameasfmt_getUnitsForUsage("en_US", "temperature", "weather", &mu, 1, &st);
    ok(U_SUCCESS(st) && n == 1 && mu == UAMEASUNIT_TEMPERATURE_FAHRENHEIT, "uameasfmt en_US Fahrenheit");
    st = U_ZERO_ERROR; n = uameasfmt_getUnitsForUsage("pt_BR", "temperature", "weather", &mu, 1, &st);
    ok(U_SUCCESS(st) && n == 1 && mu == UAMEASUNIT_TEMPERATURE_CELSIUS, "uameasfmt pt_BR Celsius");
    st = U_ZERO_ERROR; n = uameasfmt_getUnitsForUsage("en", "temperature", "weather", &mu, 1, &st);
    ok(U_SUCCESS(st) && mu == UAMEASUNIT_TEMPERATURE_FAHRENHEIT, "uameasfmt en (subtag provável US)");

    const UChar sp[] = {'A','m','e','r','i','c','a','/','S','a','o','_','P','a','u','l','o'};
    st = U_ZERO_ERROR; UATimeZone *tz = uatimezone_open(sp, 17, &st);
    ok(U_SUCCESS(st) && tz, "uatimezone_open America/Sao_Paulo");
    st = U_ZERO_ERROR; n = uatimezone_getDisplayName(tz, UTIMEZONE_LONG, "pt_BR", u, 128, &st);
    printf("fuso longo pt_BR: %s\n", u8(u, n));
    ok(U_SUCCESS(st) && n > 0 && strstr(u8(u, n), "Bras") != nullptr, "uatimezone_getDisplayName longo pt_BR");
    uatimezone_close(tz);
    const UChar bad[] = {'N','a','d','a'};
    st = U_ZERO_ERROR; tz = uatimezone_open(bad, 4, &st);
    ok(U_FAILURE(st) && tz == nullptr, "uatimezone_open de fuso inexistente falha");
    uatimezone_close(nullptr);

    ok(udat_patternCharToDateFormatField('y') == UDAT_YEAR_FIELD, "udat_patternCharToDateFormatField y");
    ok(udat_patternCharToDateFormatField('H') == UDAT_HOUR_OF_DAY0_FIELD, "udat_patternCharToDateFormatField H");
    ok(udat_patternCharToDateFormatField('#') == UDAT_FIELD_COUNT, "udat_patternCharToDateFormatField inválido");

    printf("icu_apple_ext: %d/%d ok\n", total - falhas, total);
    return falhas ? 1 : 0;
}
