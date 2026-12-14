/*
 * mOS libSystem — libapr-1, apr_time.h: apr_time_now, explode/implode em GMT, com deslocamento e no fuso local,
 * apr_rfc822_date, apr_ctime, apr_strftime, apr_sleep e as conversões apr_os_*_time_* de apr_portable.h.
 * Código original do mOS.
 */
#include "apr_onda12_n.h"

/* nomes do calendário que o APR exporta como dados */
const char apr_month_snames[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char apr_day_snames[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

apr_time_t apr_time_now(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (apr_time_t)tv.tv_sec * APR_USEC_PER_SEC + tv.tv_usec;
}

apr_status_t apr_time_ansi_put(apr_time_t *result, time_t input) {
    *result = (apr_time_t)input * APR_USEC_PER_SEC;
    return APR_SUCCESS;
}

static void de_tm(apr_time_exp_t *r, const struct tm *t, apr_int32_t usec) {
    r->tm_usec = usec;
    r->tm_sec = t->tm_sec; r->tm_min = t->tm_min; r->tm_hour = t->tm_hour;
    r->tm_mday = t->tm_mday; r->tm_mon = t->tm_mon; r->tm_year = t->tm_year;
    r->tm_wday = t->tm_wday; r->tm_yday = t->tm_yday; r->tm_isdst = t->tm_isdst;
    r->tm_gmtoff = (apr_int32_t)t->tm_gmtoff;
}
static void para_tm(struct tm *t, const apr_time_exp_t *r) {
    memset(t, 0, sizeof *t);
    t->tm_sec = r->tm_sec; t->tm_min = r->tm_min; t->tm_hour = r->tm_hour;
    t->tm_mday = r->tm_mday; t->tm_mon = r->tm_mon; t->tm_year = r->tm_year;
    t->tm_wday = r->tm_wday; t->tm_yday = r->tm_yday; t->tm_isdst = r->tm_isdst;
    t->tm_gmtoff = r->tm_gmtoff;
}

/* separa segundos e micro com a divisão do C (trunca para zero): antes de 1970 o tm_usec sai negativo,
 * como na libapr do macOS */
static void separa(apr_time_t t, time_t *s, apr_int32_t *u) {
    apr_time_t q = t / APR_USEC_PER_SEC, r = t % APR_USEC_PER_SEC;
    *s = (time_t)q;
    *u = (apr_int32_t)r;
}

apr_status_t apr_time_exp_tz(apr_time_exp_t *result, apr_time_t input, apr_int32_t offs) {
    time_t s;
    apr_int32_t u;
    struct tm t;
    separa(input, &s, &u);
    s += offs;
    if (!gmtime_r(&s, &t)) return APR_EBADDATE;
    de_tm(result, &t, u);
    result->tm_gmtoff = offs;
    result->tm_isdst = 0;
    return APR_SUCCESS;
}
apr_status_t apr_time_exp_gmt(apr_time_exp_t *result, apr_time_t input) { return apr_time_exp_tz(result, input, 0); }

apr_status_t apr_time_exp_lt(apr_time_exp_t *result, apr_time_t input) {
    time_t s;
    apr_int32_t u;
    struct tm t;
    separa(input, &s, &u);
    if (!localtime_r(&s, &t)) return APR_EBADDATE;
    de_tm(result, &t, u);
    return APR_SUCCESS;
}

/* dias desde 1970-01-01 para ano (desde 1900), mês 0..11 e dia; algoritmo de dias civis */
static apr_int64_t dias(apr_int64_t ano1900, int mes, int dia) {
    apr_int64_t a = ano1900 + 1900;
    int m = mes + 1;
    if (m <= 2) a--;
    apr_int64_t era = (a >= 0 ? a : a - 399) / 400;
    apr_int64_t ae = a - era * 400;
    apr_int64_t dda = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + dia - 1;
    apr_int64_t dde = ae * 365 + ae / 4 - ae / 100 + dda;
    return era * 146097 + dde - 719468;
}

/* os campos como estão, sem olhar o tm_gmtoff (como na libapr do macOS) */
apr_status_t apr_time_exp_get(apr_time_t *result, apr_time_exp_t *input) {
    /* anos antes de 1970 são recusados, como na libapr do macOS */
    if (input->tm_year < 70 || input->tm_mon < 0 || input->tm_mon >= 12) return APR_EBADDATE;
    apr_int64_t d = dias(input->tm_year, input->tm_mon, input->tm_mday);
    apr_int64_t s = d * 86400 + (apr_int64_t)input->tm_hour * 3600 + (apr_int64_t)input->tm_min * 60 + input->tm_sec;
    *result = s * APR_USEC_PER_SEC + input->tm_usec;
    return APR_SUCCESS;
}
/* os campos são hora local com o tm_gmtoff dado: tira o deslocamento para chegar no GMT */
apr_status_t apr_time_exp_gmt_get(apr_time_t *result, apr_time_exp_t *input) {
    apr_status_t r = apr_time_exp_get(result, input);
    if (r == APR_SUCCESS) *result -= (apr_time_t)input->tm_gmtoff * APR_USEC_PER_SEC;
    return r;
}

void apr_sleep(apr_interval_time_t t) {
    if (t <= 0) return;
    struct timespec pede = {(long)(t / APR_USEC_PER_SEC), (long)(t % APR_USEC_PER_SEC) * 1000}, resto;
    while (nanosleep(&pede, &resto) == -1 && errno == EINTR) pede = resto;
}

/* "Sat, 08 Jan 2000 18:01:29 GMT" */
apr_status_t apr_rfc822_date(char *date_str, apr_time_t t) {
    apr_time_exp_t x;
    apr_status_t r = apr_time_exp_gmt(&x, t);
    if (r) return r;
    snprintf(date_str, APR_RFC822_DATE_LEN, "%s, %02d %s %d %02d:%02d:%02d GMT", apr_day_snames[x.tm_wday], x.tm_mday,
             apr_month_snames[x.tm_mon], x.tm_year + 1900, x.tm_hour, x.tm_min, x.tm_sec);
    return APR_SUCCESS;
}

/* "Sat Sep 16 01:03:52 1973", no fuso local */
apr_status_t apr_ctime(char *date_str, apr_time_t t) {
    apr_time_exp_t x;
    apr_status_t r = apr_time_exp_lt(&x, t);
    if (r) return r;
    snprintf(date_str, APR_CTIME_LEN, "%s %s %02d %02d:%02d:%02d %d", apr_day_snames[x.tm_wday],
             apr_month_snames[x.tm_mon], x.tm_mday, x.tm_hour, x.tm_min, x.tm_sec, x.tm_year + 1900);
    return APR_SUCCESS;
}

apr_status_t apr_strftime(char *s, apr_size_t *retsize, apr_size_t max, const char *format, apr_time_exp_t *xt) {
    struct tm t;
    para_tm(&t, xt);
    *retsize = strftime(s, max, format, &t);
    return APR_SUCCESS;
}

/* o relógio daqui já é de microssegundos (gettimeofday): fica só a marca no pool, como pedido explícito */
void apr_time_clock_hires(apr_pool_t *p) {
    apr_pool_userdata_setn((void *)1, "apr_time_clock_hires", NULL, p);
}

/* ================================================================ apr_portable.h */
apr_status_t apr_os_imp_time_get(apr_os_imp_time_t **ostime, apr_time_t *aprtime) {
    time_t s;
    apr_int32_t u;
    separa(*aprtime, &s, &u);
    (*ostime)->tv_sec = s;
    (*ostime)->tv_usec = u;
    return APR_SUCCESS;
}
apr_status_t apr_os_exp_time_get(apr_os_exp_time_t **ostime, apr_time_exp_t *aprtime) {
    para_tm(*ostime, aprtime);
    return APR_SUCCESS;
}
apr_status_t apr_os_imp_time_put(apr_time_t *aprtime, apr_os_imp_time_t **ostime, apr_pool_t *cont) {
    (void)cont;
    *aprtime = (apr_time_t)(*ostime)->tv_sec * APR_USEC_PER_SEC + (*ostime)->tv_usec;
    return APR_SUCCESS;
}
apr_status_t apr_os_exp_time_put(apr_time_exp_t *aprtime, apr_os_exp_time_t **ostime, apr_pool_t *cont) {
    (void)cont;
    de_tm(aprtime, *ostime, 0);
    return APR_SUCCESS;
}
