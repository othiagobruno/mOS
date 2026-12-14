// mOS — extensões da Apple na libicucore que o ICU4C 74.2 não tem, com os nomes e as assinaturas da API C da
// libicucore do macOS (o Foundation da Apple, o swift-foundation com ICU e alguns apps chamam essas funções).
// O código é do mOS, sobre a API do próprio ICU4C; os dados vêm do CLDR do icudt74l.dat:
//   ualoc_*            uloc_canonicalize e os parentLocales do CLDR (supplementalData), com uloc_getParent de reserva;
//   uatmufmt_*         durationUnits (árvore "unit") e listPattern/unit* (árvore principal);
//   uameasfmt_*        só a temperatura do tempo: Fahrenheit nas regiões que o CLDR lista em unitPreferenceData;
//   uatimezone_*       icu::TimeZone::getDisplayName;
//   udat_patternChar…  a posição na DateFormatSymbols::getPatternUChars();
//   udtitvfmt_setAttribute  só UDTITVFMT_MINIMIZE_NONE, que é o comportamento do ICU4C (os outros valores: erro).
// Escrito do zero pelo mOS sobre a API pública do ICU4C (e dois cabeçalhos internos dele, ustr_imp.h e uresimp.h);
// nada vem do ICU da Apple (apple-oss-distributions/ICU): só os nomes e as assinaturas da API, que são a interface.
// Compilado junto do ICU por tools/build-icu.sh (U_I18N_IMPLEMENTATION).

#include "unicode/ualoc.h"
#include "unicode/uatimeunitformat.h"
#include "unicode/uameasureformat.h"
#include "unicode/uatimezone.h"
#include "unicode/uapple_misc.h"

#include "unicode/uloc.h"
#include "unicode/ures.h"
#include "unicode/ustring.h"
#include "unicode/timezone.h"
#include "unicode/dtfmtsym.h"
#include "unicode/locid.h"
#include "unicode/unistr.h"

// internos do ICU4C (este arquivo é compilado dentro da biblioteca): u_terminate*, ures_*WithFallback, U_ICUDATA_UNIT
#include "ustr_imp.h"
#include "uresimp.h"
#include "ureslocs.h"

#include <string.h>

U_NAMESPACE_USE

// copia uma string UTF-16 para o buffer do chamador, com o terminador quando couber (como u_terminateUChars)
static int32_t mos_copyU(const UChar *s, int32_t len, UChar *dst, int32_t cap, UErrorCode *status) {
    if (U_FAILURE(*status)) return 0;
    if (len > 0 && cap > 0 && dst) u_memcpy(dst, s, len < cap ? len : cap);
    return u_terminateUChars(dst, cap, len, status);
}

static int32_t mos_copyC(const char *s, char *dst, int32_t cap, UErrorCode *status) {
    if (U_FAILURE(*status)) return 0;
    int32_t len = (int32_t)strlen(s);
    if (len > 0 && cap > 0 && dst) memcpy(dst, s, (size_t)(len < cap ? len : cap));
    return u_terminateChars(dst, cap, len, status);
}

// ---- ualoc ----

U_CAPI int32_t U_EXPORT2 ualoc_canonicalForm(const char *localeID, char *canonical, int32_t canonicalCapacity,
                                             UErrorCode *err) {
    if (err == nullptr || U_FAILURE(*err)) return 0;
    return uloc_canonicalize(localeID, canonical, canonicalCapacity, err);
}

// o pai explícito do CLDR (supplementalData/parentLocales: "en_150" -> "en_001"); nullptr quando não há
static bool mos_cldrParent(const char *id, char *out, int32_t cap) {
    UErrorCode st = U_ZERO_ERROR;
    UResourceBundle *sup = ures_openDirect(nullptr, "supplementalData", &st);
    UResourceBundle *pl = ures_getByKey(sup, "parentLocales", nullptr, &st);
    // a partir do ICU 74 há subtabelas por tipo (common, segmentation...); a comum é a primeira
    UResourceBundle *tab = ures_getByKey(pl, "common", nullptr, &st);
    if (U_FAILURE(st)) {           // formato antigo: as chaves são os pais
        st = U_ZERO_ERROR;
        if (tab) ures_close(tab);
        tab = nullptr;
    }
    bool found = false;
    UResourceBundle *src = tab ? tab : pl;
    if (src) {
        int32_t n = ures_getSize(src);
        for (int32_t i = 0; i < n && !found; i++) {
            UErrorCode s2 = U_ZERO_ERROR;
            UResourceBundle *parent = ures_getByIndex(src, i, nullptr, &s2);
            if (U_FAILURE(s2)) { ures_close(parent); continue; }
            const char *pkey = ures_getKey(parent);
            int32_t m = ures_getSize(parent);
            for (int32_t j = 0; j < m; j++) {
                int32_t len = 0;
                UErrorCode s3 = U_ZERO_ERROR;
                const UChar *child = ures_getStringByIndex(parent, j, &len, &s3);
                if (U_FAILURE(s3) || len >= 64) continue;
                char c[64];
                u_UCharsToChars(child, c, len);
                c[len] = 0;
                if (strcmp(c, id) == 0 && pkey && (int32_t)strlen(pkey) < cap) {
                    strcpy(out, pkey);
                    found = true;
                    break;
                }
            }
            ures_close(parent);
        }
    }
    if (tab) ures_close(tab);
    ures_close(pl);
    ures_close(sup);
    return found;
}

U_CAPI int32_t U_EXPORT2 ualoc_getAppleParent(const char *localeID, char *parent, int32_t parentCapacity,
                                              UErrorCode *err) {
    if (err == nullptr || U_FAILURE(*err)) return 0;
    char canon[ULOC_FULLNAME_CAPACITY];
    UErrorCode st = U_ZERO_ERROR;
    uloc_canonicalize(localeID ? localeID : "", canon, (int32_t)sizeof canon, &st);
    if (U_FAILURE(st)) { *err = st; return 0; }
    // sem as palavras-chave ("@calendar=...")
    char *at = strchr(canon, '@');
    if (at) *at = 0;
    char p[ULOC_FULLNAME_CAPACITY];
    if (mos_cldrParent(canon, p, (int32_t)sizeof p)) {
        if (strcmp(p, "root") == 0) p[0] = 0;
        return mos_copyC(p, parent, parentCapacity, err);
    }
    st = U_ZERO_ERROR;
    uloc_getParent(canon, p, (int32_t)sizeof p, &st);
    if (U_FAILURE(st)) { *err = st; return 0; }
    if (strcmp(p, "root") == 0) p[0] = 0;
    return mos_copyC(p, parent, parentCapacity, err);
}

// ---- uatmufmt ----

U_CAPI int32_t U_EXPORT2 uatmufmt_getTimePattern(const char *locale, UATimeUnitTimePattern type, UChar *result,
                                                 int32_t resultCapacity, UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return 0;
    if (resultCapacity < 0 || (result == nullptr && resultCapacity > 0)) { *status = U_ILLEGAL_ARGUMENT_ERROR; return 0; }
    const char *key;
    switch (type) {
    case UATIMEUNITTIMEPAT_HM: key = "hm"; break;
    case UATIMEUNITTIMEPAT_HMS: key = "hms"; break;
    case UATIMEUNITTIMEPAT_MS: key = "ms"; break;
    default: *status = U_ILLEGAL_ARGUMENT_ERROR; return 0;
    }
    UErrorCode st = U_ZERO_ERROR;
    UResourceBundle *rb = ures_open(U_ICUDATA_UNIT, locale, &st);
    UResourceBundle *du = ures_getByKeyWithFallback(rb, "durationUnits", nullptr, &st);
    int32_t len = 0;
    const UChar *s = ures_getStringByKeyWithFallback(du, key, &len, &st);
    int32_t r = 0;
    if (U_SUCCESS(st) && s) {
        // o CLDR escreve as horas com "h"; o padrão da Apple usa o mesmo texto (o formatador troca por H)
        r = mos_copyU(s, len, result, resultCapacity, status);
    } else {
        *status = st == U_ZERO_ERROR ? U_MISSING_RESOURCE_ERROR : st;
    }
    ures_close(du);
    ures_close(rb);
    return r;
}

U_CAPI int32_t U_EXPORT2 uatmufmt_getListPattern(const char *locale, UATimeUnitStyle style, UATimeUnitListPattern type,
                                                 UChar *result, int32_t resultCapacity, UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return 0;
    if (resultCapacity < 0 || (result == nullptr && resultCapacity > 0)) { *status = U_ILLEGAL_ARGUMENT_ERROR; return 0; }
    if (style == UATIMEUNITSTYLE_SHORTER && (unsigned)type <= (unsigned)UATIMEUNITLISTPAT_START_PIECE) {
        // o condensado junta as unidades só com um espaço, em todas as partes da lista (medido no macOS em en_US, pt_BR,
        // de_DE e fr_FR: "2 hr 30 min 7 sec", "2 Std. 30 Min. 7 Sek."); o CLDR não tem esse estilo
        static const UChar sp[] = {'{', '0', '}', ' ', '{', '1', '}'};
        return mos_copyU(sp, 7, result, resultCapacity, status);
    }
    const char *table;
    switch (style) {
    case UATIMEUNITSTYLE_FULL: table = "unit"; break;
    case UATIMEUNITSTYLE_ABBREVIATED: table = "unit-short"; break;
    case UATIMEUNITSTYLE_NARROW: table = "unit-narrow"; break;
    default: *status = U_ILLEGAL_ARGUMENT_ERROR; return 0;
    }
    const char *key;
    switch (type) {
    case UATIMEUNITLISTPAT_TWO_ONLY: key = "2"; break;
    case UATIMEUNITLISTPAT_END_PIECE: key = "end"; break;
    case UATIMEUNITLISTPAT_MIDDLE_PIECE: key = "middle"; break;
    case UATIMEUNITLISTPAT_START_PIECE: key = "start"; break;
    default: *status = U_ILLEGAL_ARGUMENT_ERROR; return 0;
    }
    UErrorCode st = U_ZERO_ERROR;
    UResourceBundle *rb = ures_open(nullptr, locale, &st);
    UResourceBundle *lp = ures_getByKeyWithFallback(rb, "listPattern", nullptr, &st);
    UResourceBundle *tb = ures_getByKeyWithFallback(lp, table, nullptr, &st);
    int32_t len = 0;
    const UChar *s = ures_getStringByKeyWithFallback(tb, key, &len, &st);
    int32_t r = 0;
    if (U_SUCCESS(st) && s) r = mos_copyU(s, len, result, resultCapacity, status);
    else *status = st == U_ZERO_ERROR ? U_MISSING_RESOURCE_ERROR : st;
    ures_close(tb);
    ures_close(lp);
    ures_close(rb);
    return r;
}

// ---- uameasfmt ----

// regiões com Fahrenheit na temperatura do tempo (CLDR unitPreferenceData: temperature/weather)
static bool mos_fahrenheitRegion(const char *r) {
    static const char *const fr[] = {"US", "BS", "BZ", "KY", "PR", "PW", "LR", "FM", "MH", nullptr};
    for (int i = 0; fr[i]; i++) if (strcmp(r, fr[i]) == 0) return true;
    return false;
}

U_CAPI int32_t U_EXPORT2 uameasfmt_getUnitsForUsage(const char *locale, const char *category, const char *usage,
                                                    UAMeasureUnit *units, int32_t unitsCapacity, UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return 0;
    if (category == nullptr || usage == nullptr || unitsCapacity < 0 || (units == nullptr && unitsCapacity > 0)) {
        *status = U_ILLEGAL_ARGUMENT_ERROR;
        return 0;
    }
    if (strcmp(category, "temperature") != 0) { *status = U_UNSUPPORTED_ERROR; return 0; }
    UErrorCode st = U_ZERO_ERROR;
    // a preferência explícita do locale ("en_US@measure=metric" não conta; "-u-mu-celsius" sim)
    char mu[32] = {0};
    uloc_getKeywordValue(locale, "mu", mu, (int32_t)sizeof mu - 1, &st);
    UAMeasureUnit unit;
    if (U_SUCCESS(st) && strcmp(mu, "fahrenhe") == 0) unit = UAMEASUNIT_TEMPERATURE_FAHRENHEIT;
    else if (U_SUCCESS(st) && strcmp(mu, "celsius") == 0) unit = UAMEASUNIT_TEMPERATURE_CELSIUS;
    else if (U_SUCCESS(st) && strcmp(mu, "kelvin") == 0) unit = UAMEASUNIT_TEMPERATURE_KELVIN;
    else {
        st = U_ZERO_ERROR;
        char full[ULOC_FULLNAME_CAPACITY], region[ULOC_COUNTRY_CAPACITY] = {0};
        uloc_addLikelySubtags(locale, full, (int32_t)sizeof full, &st);
        if (U_FAILURE(st)) { st = U_ZERO_ERROR; strncpy(full, locale ? locale : "", sizeof full - 1); full[sizeof full - 1] = 0; }
        uloc_getCountry(full, region, (int32_t)sizeof region, &st);
        unit = U_SUCCESS(st) && mos_fahrenheitRegion(region) ? UAMEASUNIT_TEMPERATURE_FAHRENHEIT
                                                             : UAMEASUNIT_TEMPERATURE_CELSIUS;
    }
    if (unitsCapacity < 1) { *status = U_BUFFER_OVERFLOW_ERROR; return 1; }
    units[0] = unit;
    return 1;
}

// ---- uatimezone ----

U_CAPI UATimeZone *U_EXPORT2 uatimezone_open(const UChar *zoneID, int32_t len, UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return nullptr;
    if (zoneID == nullptr) { *status = U_ILLEGAL_ARGUMENT_ERROR; return nullptr; }
    UnicodeString id(len < 0, ConstChar16Ptr(zoneID), len);
    TimeZone *tz = TimeZone::createTimeZone(id);
    if (tz == nullptr) { *status = U_MEMORY_ALLOCATION_ERROR; return nullptr; }
    if (*tz == TimeZone::getUnknown()) {
        delete tz;
        *status = U_ILLEGAL_ARGUMENT_ERROR;
        return nullptr;
    }
    return (UATimeZone *)tz;
}

U_CAPI void U_EXPORT2 uatimezone_close(UATimeZone *zone) {
    delete (TimeZone *)zone;
}

U_CAPI int32_t U_EXPORT2 uatimezone_getDisplayName(const UATimeZone *zone, UTimeZoneDisplayNameType type,
                                                   const char *locale, UChar *result, int32_t resultCapacity,
                                                   UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return 0;
    if (zone == nullptr || resultCapacity < 0 || (result == nullptr && resultCapacity > 0)) {
        *status = U_ILLEGAL_ARGUMENT_ERROR;
        return 0;
    }
    UBool dst = type == UTIMEZONE_SHORT_DST || type == UTIMEZONE_LONG_DST;
    TimeZone::EDisplayType style = (type == UTIMEZONE_SHORT || type == UTIMEZONE_SHORT_DST) ? TimeZone::SHORT
                                                                                           : TimeZone::LONG;
    UnicodeString name;
    ((const TimeZone *)zone)->getDisplayName(dst, style, Locale(locale ? locale : ""), name);
    return name.extract(result, resultCapacity, *status);
}

// ---- udat / udtitvfmt ----

U_CAPI UDateFormatField U_EXPORT2 udat_patternCharToDateFormatField(UChar ch) {
    // o índice do caractere na lista de padrões do ICU é o UDateFormatField (getPatternCharIndex é privado)
    const char16_t *chars = DateFormatSymbols::getPatternUChars();
    for (int32_t i = 0; chars[i] && i < UDAT_FIELD_COUNT; i++)
        if (chars[i] == ch) return (UDateFormatField)i;
    return UDAT_FIELD_COUNT;
}

U_CAPI void U_EXPORT2 udtitvfmt_setAttribute(UDateIntervalFormat *formatter, UDateIntervalFormatAttribute attr,
                                             UDateIntervalFormatAttributeValue value, UErrorCode *status) {
    if (status == nullptr || U_FAILURE(*status)) return;
    if (formatter == nullptr || attr != UDTITVFMT_MINIMIZE_TYPE) { *status = U_ILLEGAL_ARGUMENT_ERROR; return; }
    // o ICU4C não minimiza intervalos: só o valor que já é o comportamento dele
    if (value != UDTITVFMT_MINIMIZE_NONE) *status = U_UNSUPPORTED_ERROR;
}
