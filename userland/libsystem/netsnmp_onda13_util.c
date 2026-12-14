/*
 * mOS libSystem — libnetsnmp.25: utilitários da biblioteca. default_store.h, snmp_logging.h, snmp_debug.h,
 * callback.h, snmp_alarm.h, data_list.h, oid_stash.h, tools.h, system.h, large_fd_set.h, fd_event_manager.h e as
 * rotinas de memória/erro de snmp_api.h. Escrito a partir das assinaturas do SDK (/usr/include/net-snmp).
 */
#include "netsnmp_onda13.h"

/* ------------------------------------------------------------------ internos compartilhados */
char *mos_ns13_strdup(const char *s)
{
    size_t n;
    char *d;
    if (!s) return NULL;
    n = strlen(s);
    d = (char *)malloc(n + 1);
    if (d) memcpy(d, s, n + 1);
    return d;
}

void *mos_ns13_memdup(const void *p, size_t n)
{
    void *d;
    if (!p) return NULL;
    d = malloc(n ? n : 1);
    if (d && n) memcpy(d, p, n);
    return d;
}

void mos_ns13_now(struct timeval *tv) { gettimeofday(tv, NULL); }

int mos_ns13_append(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *s, size_t n)
{
    if (!buf || !buf_len || !out_len) return 0;
    while (*out_len + n + 1 > *buf_len) {
        if (!allow_realloc || !snmp_realloc(buf, buf_len)) {
            /* copia o que couber, como o snmp_strcat */
            if (*buf && *buf_len > *out_len + 1) {
                size_t k = *buf_len - *out_len - 1;
                memcpy(*buf + *out_len, s, k);
                *out_len += k;
                (*buf)[*out_len] = 0;
            }
            return 0;
        }
    }
    if (n) memcpy(*buf + *out_len, s, n);
    *out_len += n;
    (*buf)[*out_len] = 0;
    return 1;
}

int mos_ns13_appendf(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *fmt, ...)
{
    char tmp[512];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return 0;
    if ((size_t)n >= sizeof(tmp)) {
        char *big = (char *)malloc((size_t)n + 1);
        int r;
        if (!big) return 0;
        va_start(ap, fmt);
        vsnprintf(big, (size_t)n + 1, fmt, ap);
        va_end(ap);
        r = mos_ns13_append(buf, buf_len, out_len, allow_realloc, big, (size_t)n);
        free(big);
        return r;
    }
    return mos_ns13_append(buf, buf_len, out_len, allow_realloc, tmp, (size_t)n);
}

/* ------------------------------------------------------------------ memória (snmp_api.h) */
void *netsnmp_malloc(size_t size) { return malloc(size); }
void *netsnmp_calloc(size_t nelem, size_t elsize) { return calloc(nelem, elsize); }
void *netsnmp_realloc(void *ptr, size_t size) { return realloc(ptr, size); }
void netsnmp_free(void *ptr) { if (ptr) free(ptr); }
char *netsnmp_strdup(const char *s1) { return mos_ns13_strdup(s1); }

/* ------------------------------------------------------------------ default_store.h */
static const char *ns_ds_type[NETSNMP_DS_MAX_IDS] = {"LIB", "APP", "TOK"};
static int ns_ds_ints[NETSNMP_DS_MAX_IDS][NETSNMP_DS_MAX_SUBIDS];
static unsigned char ns_ds_bools[NETSNMP_DS_MAX_IDS][NETSNMP_DS_MAX_SUBIDS / 8];
static char *ns_ds_strings[NETSNMP_DS_MAX_IDS][NETSNMP_DS_MAX_SUBIDS];
static void *ns_ds_voids[NETSNMP_DS_MAX_IDS][NETSNMP_DS_MAX_SUBIDS];

typedef struct ns_ds_cfg {
    u_char type;
    char *token, *ftype;
    int storeid, which;
    struct ns_ds_cfg *next;
} ns_ds_cfg;
static ns_ds_cfg *ns_ds_configs;

#define NS_DS_OK(s, w) ((s) >= 0 && (s) < NETSNMP_DS_MAX_IDS && (w) >= 0 && (w) < NETSNMP_DS_MAX_SUBIDS)

int netsnmp_ds_set_boolean(int storeid, int which, int value)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    if (value) ns_ds_bools[storeid][which / 8] |= (unsigned char)(1 << (which % 8));
    else ns_ds_bools[storeid][which / 8] &= (unsigned char)~(1 << (which % 8));
    return SNMPERR_SUCCESS;
}

int netsnmp_ds_toggle_boolean(int storeid, int which)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    ns_ds_bools[storeid][which / 8] ^= (unsigned char)(1 << (which % 8));
    return SNMPERR_SUCCESS;
}

int netsnmp_ds_get_boolean(int storeid, int which)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    return (ns_ds_bools[storeid][which / 8] & (1 << (which % 8))) ? 1 : 0;
}

int netsnmp_ds_set_int(int storeid, int which, int value)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    ns_ds_ints[storeid][which] = value;
    return SNMPERR_SUCCESS;
}

int netsnmp_ds_get_int(int storeid, int which)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    return ns_ds_ints[storeid][which];
}

int netsnmp_ds_set_string(int storeid, int which, const char *value)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    if (ns_ds_strings[storeid][which] == value) return SNMPERR_SUCCESS;
    if (ns_ds_strings[storeid][which]) free(ns_ds_strings[storeid][which]);
    ns_ds_strings[storeid][which] = value ? mos_ns13_strdup(value) : NULL;
    return SNMPERR_SUCCESS;
}

char *netsnmp_ds_get_string(int storeid, int which)
{
    if (!NS_DS_OK(storeid, which)) return NULL;
    return ns_ds_strings[storeid][which];
}

int netsnmp_ds_set_void(int storeid, int which, void *value)
{
    if (!NS_DS_OK(storeid, which)) return SNMPERR_GENERR;
    ns_ds_voids[storeid][which] = value;
    return SNMPERR_SUCCESS;
}

void *netsnmp_ds_get_void(int storeid, int which)
{
    if (!NS_DS_OK(storeid, which)) return NULL;
    return ns_ds_voids[storeid][which];
}

int netsnmp_ds_parse_boolean(char *line)
{
    char *value, *st;
    int itmp;
    value = strtok_r(line, " \t\n", &st);
    if (!value) return -1;
    if (strcasecmp(value, "yes") == 0 || strcasecmp(value, "true") == 0) return 1;
    if (strcasecmp(value, "no") == 0 || strcasecmp(value, "false") == 0) return 0;
    itmp = atoi(value);
    if (itmp == 0 && !(value[0] == '0' && value[1] == 0)) return -1;
    return itmp ? 1 : 0;
}

static void ns_ds_handle_config(const char *token, char *line)
{
    ns_ds_cfg *c;
    char *value, *st;
    int itmp;
    for (c = ns_ds_configs; c; c = c->next)
        if (strcasecmp(token, c->token) == 0) break;
    if (!c) return;
    switch (c->type) {
    case ASN_BOOLEAN:
        itmp = netsnmp_ds_parse_boolean(line);
        if (itmp != -1) netsnmp_ds_set_boolean(c->storeid, c->which, itmp);
        else config_perror("Should be yes|no|true|false|0|1");
        break;
    case ASN_INTEGER:
        value = strtok_r(line, " \t\n", &st);
        if (value) netsnmp_ds_set_int(c->storeid, c->which, atoi(value));
        break;
    case ASN_OCTET_STR:
        if (*line == '"') {
            char buf[STRINGMAX];
            copy_nword(line, buf, sizeof(buf));
            netsnmp_ds_set_string(c->storeid, c->which, buf);
        } else {
            netsnmp_ds_set_string(c->storeid, c->which, line);
        }
        break;
    default:
        break;
    }
}

static int ns_ds_register(int premib, u_char type, const char *ftype, const char *token, int storeid, int which)
{
    ns_ds_cfg *c;
    if (!NS_DS_OK(storeid, which) || !token || !ftype) return SNMPERR_GENERR;
    c = (ns_ds_cfg *)calloc(1, sizeof(*c));
    if (!c) return SNMPERR_GENERR;
    c->type = type;
    c->token = mos_ns13_strdup(token);
    c->ftype = mos_ns13_strdup(ftype);
    c->storeid = storeid;
    c->which = which;
    c->next = ns_ds_configs;
    ns_ds_configs = c;
    {
        const char *help = type == ASN_BOOLEAN ? "(1|yes|true|0|no|false)" : type == ASN_INTEGER ? "integerValue" : "string";
        if (premib) register_prenetsnmp_mib_handler(ftype, token, ns_ds_handle_config, NULL, help);
        else register_config_handler(ftype, token, ns_ds_handle_config, NULL, help);
    }
    return SNMPERR_SUCCESS;
}

int netsnmp_ds_register_config(u_char type, const char *ftype, const char *token, int storeid, int which)
{
    return ns_ds_register(0, type, ftype, token, storeid, which);
}

int netsnmp_ds_register_premib(u_char type, const char *ftype, const char *token, int storeid, int which)
{
    return ns_ds_register(1, type, ftype, token, storeid, which);
}

void netsnmp_ds_shutdown(void)
{
    ns_ds_cfg *c, *n;
    int i, j;
    for (c = ns_ds_configs; c; c = n) {
        n = c->next;
        unregister_config_handler(c->ftype, c->token);
        free(c->token);
        free(c->ftype);
        free(c);
    }
    ns_ds_configs = NULL;
    for (i = 0; i < NETSNMP_DS_MAX_IDS; i++)
        for (j = 0; j < NETSNMP_DS_MAX_SUBIDS; j++)
            if (ns_ds_strings[i][j]) { free(ns_ds_strings[i][j]); ns_ds_strings[i][j] = NULL; }
    memset(ns_ds_ints, 0, sizeof(ns_ds_ints));
    memset(ns_ds_bools, 0, sizeof(ns_ds_bools));
    memset(ns_ds_voids, 0, sizeof(ns_ds_voids));
    (void)ns_ds_type;
}

/* ------------------------------------------------------------------ snmp_logging.h */
int log_addresses = 0;
static netsnmp_log_handler *ns_logh_head;
static int ns_logh_enabled;
static int ns_newline = 1;
static char *ns_syslogname;

netsnmp_log_handler *get_logh_head(void) { return ns_logh_head; }

static int ns_log_stdouterr(netsnmp_log_handler *logh, int pri, const char *str)
{
    FILE *f = (logh->imagic == 1) ? NS_STDOUT : NS_STDERR;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_LOG_TIMESTAMP) && ns_newline) {
        char tb[40];
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M:%S ", &tm);
        fputs(tb, f);
    }
    ns_newline = str[0] ? (str[strlen(str) - 1] == '\n') : ns_newline;
    fputs(str, f);
    return 1;
}

static int ns_log_file(netsnmp_log_handler *logh, int pri, const char *str)
{
    FILE *f = (FILE *)logh->magic;
    if (!f) return 0;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_LOG_TIMESTAMP) && logh->imagic) {
        char tb[40];
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M:%S ", &tm);
        fputs(tb, f);
    }
    logh->imagic = str[0] ? (str[strlen(str) - 1] == '\n') : logh->imagic;
    fputs(str, f);
    fflush(f);
    return 1;
}

static int ns_log_syslog(netsnmp_log_handler *logh, int pri, const char *str)
{
    syslog(pri | (logh->magic ? (int)(long)logh->magic : 0), "%s", str);
    return 1;
}

static int ns_log_callback(netsnmp_log_handler *logh, int pri, const char *str)
{
    struct snmp_log_message slm;
    slm.priority = pri;
    slm.msg = str;
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_LOGGING, &slm);
    return 1;
}

static int ns_log_null(netsnmp_log_handler *logh, int pri, const char *str) { return 1; }

static void ns_logh_recount(void)
{
    netsnmp_log_handler *l;
    ns_logh_enabled = 0;
    for (l = ns_logh_head; l; l = l->next)
        if (l->enabled) ns_logh_enabled++;
}

int netsnmp_add_loghandler(netsnmp_log_handler *logh)
{
    netsnmp_log_handler *l, *prev = NULL;
    if (!logh) return 0;
    for (l = ns_logh_head; l && l->priority < logh->priority; l = l->next) prev = l;
    logh->prev = prev;
    logh->next = l;
    if (prev) prev->next = logh;
    else ns_logh_head = logh;
    if (l) l->prev = logh;
    ns_logh_recount();
    return 1;
}

netsnmp_log_handler *netsnmp_register_loghandler(int type, int pri)
{
    netsnmp_log_handler *logh = (netsnmp_log_handler *)calloc(1, sizeof(*logh));
    if (!logh) return NULL;
    logh->type = type;
    switch (type) {
    case NETSNMP_LOGHANDLER_STDOUT: logh->imagic = 1; logh->handler = ns_log_stdouterr; break;
    case NETSNMP_LOGHANDLER_STDERR: logh->handler = ns_log_stdouterr; break;
    case NETSNMP_LOGHANDLER_FILE: logh->handler = ns_log_file; logh->imagic = 1; break;
    case NETSNMP_LOGHANDLER_SYSLOG: logh->handler = ns_log_syslog; break;
    case NETSNMP_LOGHANDLER_CALLBACK: logh->handler = ns_log_callback; break;
    case NETSNMP_LOGHANDLER_NONE: logh->handler = ns_log_null; break;
    default: free(logh); return NULL;
    }
    logh->priority = pri;
    logh->pri_max = LOG_EMERG;
    logh->enabled = 1;
    netsnmp_add_loghandler(logh);
    return logh;
}

int netsnmp_remove_loghandler(netsnmp_log_handler *logh)
{
    if (!logh) return 0;
    if (logh->prev) logh->prev->next = logh->next;
    else ns_logh_head = logh->next;
    if (logh->next) logh->next->prev = logh->prev;
    if (logh->type == NETSNMP_LOGHANDLER_FILE && logh->magic) fclose((FILE *)logh->magic);
    if (logh->token) free((char *)logh->token);
    free(logh);
    ns_logh_recount();
    return 1;
}

netsnmp_log_handler *netsnmp_find_loghandler(const char *token)
{
    netsnmp_log_handler *l;
    if (!token) return NULL;
    for (l = ns_logh_head; l; l = l->next)
        if (l->token && strcmp(token, l->token) == 0) return l;
    return NULL;
}

void netsnmp_enable_this_loghandler(netsnmp_log_handler *logh)
{
    if (!logh || logh->enabled) return;
    logh->enabled = 1;
    ns_logh_recount();
}

void netsnmp_disable_this_loghandler(netsnmp_log_handler *logh)
{
    if (!logh || !logh->enabled) return;
    logh->enabled = 0;
    ns_logh_recount();
}

int netsnmp_enable_loghandler(const char *token)
{
    netsnmp_log_handler *l = netsnmp_find_loghandler(token);
    if (!l) return 0;
    netsnmp_enable_this_loghandler(l);
    return 1;
}

int netsnmp_disable_loghandler(const char *token)
{
    netsnmp_log_handler *l = netsnmp_find_loghandler(token);
    if (!l) return 0;
    netsnmp_disable_this_loghandler(l);
    return 1;
}

static netsnmp_log_handler *ns_logh_by_token(const char *token, int type)
{
    netsnmp_log_handler *l = netsnmp_find_loghandler(token);
    if (!l) {
        l = netsnmp_register_loghandler(type, LOG_DEBUG);
        if (l) l->token = mos_ns13_strdup(token);
    }
    return l;
}

void snmp_enable_stderrlog(void) { netsnmp_enable_this_loghandler(ns_logh_by_token("stderr", NETSNMP_LOGHANDLER_STDERR)); }
void snmp_disable_stderrlog(void) { netsnmp_disable_loghandler("stderr"); }

int snmp_stderrlog_status(void)
{
    netsnmp_log_handler *l;
    for (l = ns_logh_head; l; l = l->next)
        if (l->enabled && (l->type == NETSNMP_LOGHANDLER_STDOUT || l->type == NETSNMP_LOGHANDLER_STDERR)) return 1;
    return 0;
}

void snmp_enable_calllog(void) { netsnmp_enable_this_loghandler(ns_logh_by_token("callback", NETSNMP_LOGHANDLER_CALLBACK)); }
void snmp_disable_calllog(void) { netsnmp_disable_loghandler("callback"); }

void snmp_enable_syslog_ident(const char *ident, const int facility)
{
    netsnmp_log_handler *l = ns_logh_by_token("syslog", NETSNMP_LOGHANDLER_SYSLOG);
    openlog(snmp_log_syslogname(ident), 0x01 | 0x20, facility); /* LOG_PID | LOG_NDELAY */
    if (l) {
        l->magic = (void *)(long)facility;
        netsnmp_enable_this_loghandler(l);
    }
}

void snmp_enable_syslog(void) { snmp_enable_syslog_ident(snmp_log_syslogname(NULL), LOG_DAEMON); }

void snmp_disable_syslog(void)
{
    if (netsnmp_disable_loghandler("syslog")) closelog();
}

char *snmp_log_syslogname(const char *syslogname)
{
    if (syslogname) {
        if (ns_syslogname) free(ns_syslogname);
        ns_syslogname = mos_ns13_strdup(syslogname);
    }
    return ns_syslogname ? ns_syslogname : (char *)"net-snmp";
}

void snmp_enable_filelog(const char *logfilename, int dont_zero_log)
{
    netsnmp_log_handler *l;
    FILE *f;
    if (!logfilename) return;
    l = ns_logh_by_token(logfilename, NETSNMP_LOGHANDLER_FILE);
    if (!l) return;
    f = fopen(logfilename, dont_zero_log ? "a" : "w");
    if (!f) {
        netsnmp_disable_this_loghandler(l);
        snmp_log_perror(logfilename);
        return;
    }
    if (l->magic) fclose((FILE *)l->magic);
    l->magic = f;
    l->imagic = 1;
    netsnmp_set_line_buffering(f);
    netsnmp_enable_this_loghandler(l);
}

void snmp_disable_filelog(void)
{
    netsnmp_log_handler *l;
    for (l = ns_logh_head; l; l = l->next)
        if (l->type == NETSNMP_LOGHANDLER_FILE && l->enabled) {
            if (l->magic) {
                fputs("\n", (FILE *)l->magic);
                fclose((FILE *)l->magic);
                l->magic = NULL;
            }
            netsnmp_disable_this_loghandler(l);
        }
}

void snmp_disable_log(void)
{
    netsnmp_log_handler *l;
    for (l = ns_logh_head; l; l = l->next) {
        if (l->type == NETSNMP_LOGHANDLER_FILE && l->magic) {
            fclose((FILE *)l->magic);
            l->magic = NULL;
        }
        l->enabled = 0;
    }
    ns_logh_recount();
}

int snmp_get_do_logging(void) { return ns_logh_enabled ? 1 : 0; }

void shutdown_snmp_logging(void)
{
    while (ns_logh_head) netsnmp_remove_loghandler(ns_logh_head);
    ns_logh_enabled = 0;
}

void netsnmp_logging_restart(void)
{
    netsnmp_log_handler *l;
    for (l = ns_logh_head; l; l = l->next)
        if (l->type == NETSNMP_LOGHANDLER_FILE && l->enabled && l->token) {
            if (l->magic) fclose((FILE *)l->magic);
            l->magic = fopen(l->token, "a");
            if (l->magic) netsnmp_set_line_buffering((FILE *)l->magic);
        }
}

void netsnmp_set_line_buffering(FILE *stream)
{
    if (stream) setvbuf(stream, NULL, 1 /* _IOLBF */, 1024);
}

void init_snmp_logging(void)
{
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "logTimestamp", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_LOG_TIMESTAMP);
}

static int ns_parse_pri(const char *s, const char **end)
{
    static const char *nomes[] = {"emerg", "alert", "crit", "err", "warning", "notice", "info", "debug"};
    int i;
    if (ns_isdigit((unsigned char)*s)) {
        i = *s - '0';
        *end = s + 1;
        return (i >= 0 && i <= 7) ? i : -1;
    }
    for (i = 0; i < 8; i++) {
        size_t n = strlen(nomes[i]);
        if (strncasecmp(s, nomes[i], n) == 0) { *end = s + n; return i; }
    }
    for (i = 0; i < 8; i++)
        if (ns_tolower(*s) == nomes[i][0]) { *end = s + 1; return i; }
    return -1;
}

static int ns_decode_facility(const char *s)
{
    static const struct { const char *n; int v; } fac[] = {{"daemon", 3 << 3}, {"user", 1 << 3}, {"auth", 4 << 3},
        {"syslog", 5 << 3}, {"local0", 16 << 3}, {"local1", 17 << 3}, {"local2", 18 << 3}, {"local3", 19 << 3},
        {"local4", 20 << 3}, {"local5", 21 << 3}, {"local6", 22 << 3}, {"local7", 23 << 3}};
    unsigned i;
    if (!s || !*s) return LOG_DAEMON;
    if (ns_isdigit((unsigned char)*s)) return (16 + (*s - '0')) << 3;
    for (i = 0; i < sizeof(fac) / sizeof(fac[0]); i++)
        if (strcasecmp(s, fac[i].n) == 0) return fac[i].v;
    if (s[1] == 0) {
        if (*s == 'd') return LOG_DAEMON;
        if (*s == 'u') return LOG_USER;
    }
    return -1;
}

int snmp_log_options(char *opt, int argc, char *const *argv)
{
    char *cp = opt, *arg;
    int pri_max = LOG_DEBUG, pri_min = LOG_EMERG, upper = 0, inc_optind = 0;
    netsnmp_log_handler *logh;
    if (!cp || !*cp) return -1;
    upper = (*cp >= 'A' && *cp <= 'Z');
    cp++;
    while (*cp == ' ' || *cp == '\t') cp++;
    if (upper) {
        const char *e;
        int p = ns_parse_pri(cp, &e);
        if (p < 0) return -1;
        pri_max = p;
        cp = (char *)e;
        if (*cp == '-') {
            int q = ns_parse_pri(cp + 1, &e);
            if (q < 0) return -1;
            pri_min = p;
            pri_max = q;
            if (pri_min > pri_max) { int t = pri_min; pri_min = pri_max; pri_max = t; }
            cp = (char *)e;
        }
        while (*cp == ' ' || *cp == '\t') cp++;
    }
    arg = cp;
    if (!*arg && argv && optind < argc && argv[optind] && argv[optind][0] != '-') {
        arg = argv[optind];
        inc_optind = 1;
    }
    switch (*opt) {
    case 'e': case 'E':
        logh = netsnmp_register_loghandler(NETSNMP_LOGHANDLER_STDERR, pri_max);
        if (logh) { logh->pri_max = pri_min; logh->token = mos_ns13_strdup("stderr"); }
        break;
    case 'o': case 'O':
        logh = netsnmp_register_loghandler(NETSNMP_LOGHANDLER_STDOUT, pri_max);
        if (logh) { logh->pri_max = pri_min; logh->token = mos_ns13_strdup("stdout"); }
        break;
    case 'n': case 'N':
        logh = netsnmp_register_loghandler(NETSNMP_LOGHANDLER_NONE, pri_max);
        if (logh) logh->pri_max = pri_min;
        break;
    case 'f': case 'F':
        if (!*arg) return -1;
        logh = netsnmp_register_loghandler(NETSNMP_LOGHANDLER_FILE, pri_max);
        if (logh) {
            logh->pri_max = pri_min;
            logh->token = mos_ns13_strdup(arg);
            logh->magic = fopen(arg, netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPEND_LOGFILES) ? "a" : "w");
            if (!logh->magic) { netsnmp_remove_loghandler(logh); return -1; }
            netsnmp_set_line_buffering((FILE *)logh->magic);
        }
        if (inc_optind) optind++;
        break;
    case 's': case 'S': {
        int fac = ns_decode_facility(*arg ? arg : NULL);
        if (fac < 0) return -1;
        logh = netsnmp_register_loghandler(NETSNMP_LOGHANDLER_SYSLOG, pri_max);
        if (logh) {
            logh->pri_max = pri_min;
            logh->token = mos_ns13_strdup("syslog");
            logh->magic = (void *)(long)fac;
            openlog(snmp_log_syslogname(NULL), 0x01 | 0x20, fac);
        }
        if (inc_optind) optind++;
        break;
    }
    default:
        return -1;
    }
    return 0;
}

void snmp_log_options_usage(const char *lead, FILE *outf)
{
    const char *pri = "LEVEL";
    if (!lead) lead = "";
    fprintf(outf, "%se:           log to standard error\n", lead);
    fprintf(outf, "%so:           log to standard output\n", lead);
    fprintf(outf, "%sn:           don't log at all\n", lead);
    fprintf(outf, "%sf file:      log to the specified file\n", lead);
    fprintf(outf, "%ss facility:  log to syslog (via the specified facility)\n", lead);
    fprintf(outf, "\n%s(variants)\n", lead);
    fprintf(outf, "%s[EON] %s:     log to standard error, output or /dev/null for level '%s' and above\n", lead, pri, pri);
    fprintf(outf, "%s[EON] %s:     log to standard error, output or /dev/null for levels '%s' and above\n", lead, "LOW-HIGH", "LOW");
    fprintf(outf, "%sF %s file:    log to file for level '%s' and above\n", lead, pri, pri);
    fprintf(outf, "%sS %s facility: log to syslog for level '%s' and above\n", lead, pri, pri);
}

int snmp_vlog(int priority, const char *format, va_list ap)
{
    char sbuf[1024], *buf = sbuf;
    int n;
    va_list aq;
    netsnmp_log_handler *l;
    va_copy(aq, ap);
    n = vsnprintf(sbuf, sizeof(sbuf), format, ap);
    if (n < 0) { va_end(aq); return -1; }
    if ((size_t)n >= sizeof(sbuf)) {
        buf = (char *)malloc((size_t)n + 1);
        if (!buf) { va_end(aq); return -1; }
        vsnprintf(buf, (size_t)n + 1, format, aq);
    }
    va_end(aq);
    if (priority < LOG_EMERG) priority = LOG_EMERG;
    if (priority > LOG_DEBUG) priority = LOG_DEBUG;
    if (!ns_logh_head) {
        /* nenhum destino configurado: o padrão da biblioteca é o stderr */
        snmp_enable_stderrlog();
    }
    for (l = ns_logh_head; l; l = l->next)
        if (l->enabled && priority <= l->priority && priority >= l->pri_max && l->handler) l->handler(l, priority, buf);
    if (buf != sbuf) free(buf);
    return 0;
}

int snmp_log(int priority, const char *format, ...)
{
    va_list ap;
    int r;
    va_start(ap, format);
    r = snmp_vlog(priority, format, ap);
    va_end(ap);
    return r;
}

void snmp_log_perror(const char *msg)
{
    int e = NS_ERRNO;
    const char *s = strerror(e);
    if (msg) snmp_log(LOG_ERR, "%s: %s\n", msg, s);
    else snmp_log(LOG_ERR, "%s\n", s);
}

/* ------------------------------------------------------------------ snmp_debug.h */
#define NS_MAX_DEBUG_TOKENS 256
static int ns_dodebug;
static int ns_debug_ntok;
static char *ns_debug_tok[NS_MAX_DEBUG_TOKENS];
static char ns_debug_excl[NS_MAX_DEBUG_TOKENS];
static int ns_debug_indent;
static char ns_debug_spaces[] = "                                                                                ";

void snmp_set_do_debugging(int val) { ns_dodebug = val; }
int snmp_get_do_debugging(void) { return ns_dodebug; }

void debug_register_tokens(const char *tokens)
{
    char *dup, *t, *st;
    if (!tokens || !*tokens) return;
    dup = mos_ns13_strdup(tokens);
    if (!dup) return;
    for (t = strtok_r(dup, ", ", &st); t; t = strtok_r(NULL, ", ", &st)) {
        int excl = 0;
        if (*t == '-' || *t == '#') { excl = 1; t++; }
        if (strcasecmp(t, "all") == 0 && !excl) {
            ns_dodebug = 2;
            continue;
        }
        if (ns_debug_ntok < NS_MAX_DEBUG_TOKENS) {
            ns_debug_excl[ns_debug_ntok] = (char)excl;
            ns_debug_tok[ns_debug_ntok++] = mos_ns13_strdup(t);
        }
    }
    free(dup);
}

int debug_is_token_registered(const char *token)
{
    int i, found = 0;
    if (!ns_dodebug) return SNMPERR_GENERR;
    if (!token) return SNMPERR_GENERR;
    for (i = 0; i < ns_debug_ntok; i++) {
        size_t n = strlen(ns_debug_tok[i]);
        if (strncmp(ns_debug_tok[i], token, n) == 0) {
            if (ns_debug_excl[i]) return SNMPERR_GENERR;
            found = 1;
        }
    }
    if (found) return SNMPERR_SUCCESS;
    /* sem tokens registrados (ou com "ALL") tudo é depurado */
    for (i = 0; i < ns_debug_ntok; i++)
        if (!ns_debug_excl[i]) return ns_dodebug == 2 ? SNMPERR_SUCCESS : SNMPERR_GENERR;
    return SNMPERR_SUCCESS;
}

const char *debug_indent(void)
{
    int n = ns_debug_indent;
    if (n < 0) n = 0;
    if (n > (int)sizeof(ns_debug_spaces) - 1) n = (int)sizeof(ns_debug_spaces) - 1;
    return ns_debug_spaces + (sizeof(ns_debug_spaces) - 1 - (size_t)n);
}

void debug_indent_add(int amount)
{
    ns_debug_indent += amount;
    if (ns_debug_indent < 0) ns_debug_indent = 0;
}

int debug_indent_get(void) { return ns_debug_indent; }

void debugmsg(const char *token, const char *format, ...)
{
    va_list ap;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    va_start(ap, format);
    snmp_vlog(LOG_DEBUG, format, ap);
    va_end(ap);
}

void debugmsgtoken(const char *token, const char *format, ...)
{
    va_list ap;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    snmp_log(LOG_DEBUG, "%s: ", token);
    va_start(ap, format);
    snmp_vlog(LOG_DEBUG, format, ap);
    va_end(ap);
}

void debug_combo_nc(const char *token, const char *format, ...)
{
    va_list ap;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    snmp_log(LOG_DEBUG, "%s: ", token);
    va_start(ap, format);
    snmp_vlog(LOG_DEBUG, format, ap);
    va_end(ap);
}

void debugmsg_oid(const char *token, const oid *theoid, size_t len)
{
    u_char *buf = NULL;
    size_t blen = 0, olen = 0;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    if (sprint_realloc_objid(&buf, &blen, &olen, 1, theoid, len)) debugmsg(token, "%s", buf);
    else if (buf) debugmsg(token, "%s [TRUNCATED]", buf);
    free(buf);
}

void debugmsg_suboid(const char *token, const oid *theoid, size_t len)
{
    char buf[MAX_OID_LEN * 12];
    size_t i, o = 0;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    buf[0] = 0;
    for (i = 0; i < len && o < sizeof(buf) - 12; i++) o += (size_t)snprintf(buf + o, sizeof(buf) - o, ".%lu", theoid[i]);
    debugmsg(token, "%s", buf);
}

void debugmsg_oidrange(const char *token, const oid *theoid, size_t len, size_t var_subid, oid range_ubound)
{
    char buf[MAX_OID_LEN * 24];
    size_t i, o = 0;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    buf[0] = 0;
    if (var_subid == 0) {
        u_char *b = NULL;
        size_t bl = 0, ol = 0;
        sprint_realloc_objid(&b, &bl, &ol, 1, theoid, len);
        if (b) debugmsg(token, "%s", b);
        free(b);
        return;
    }
    for (i = 0; i < len && o < sizeof(buf) - 30; i++) {
        if (i == var_subid - 1)
            o += (size_t)snprintf(buf + o, sizeof(buf) - o, "%s[%lu-%lu]", i ? "." : "", theoid[i], range_ubound);
        else
            o += (size_t)snprintf(buf + o, sizeof(buf) - o, "%s%lu", i ? "." : "", theoid[i]);
    }
    debugmsg(token, "%s", buf);
}

void debugmsg_var(const char *token, netsnmp_variable_list *var)
{
    u_char *buf = NULL;
    size_t blen = 0, olen = 0;
    if (!var || !token || debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    sprint_realloc_variable(&buf, &blen, &olen, 1, var->name, var->name_length, var);
    if (buf) debugmsg(token, "%s", buf);
    free(buf);
}

void debugmsg_hex(const char *token, const u_char *thedata, size_t len)
{
    u_char *buf = NULL;
    size_t blen = 0, olen = 0;
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    sprint_realloc_hexstring(&buf, &blen, &olen, 1, thedata, len);
    if (buf) debugmsg(token, "%s", buf);
    free(buf);
}

void debugmsg_hextli(const char *token, const u_char *thedata, size_t len)
{
    size_t i;
    char line[100];
    if (debug_is_token_registered(token) != SNMPERR_SUCCESS) return;
    for (i = 0; i < len; i += 16) {
        size_t j, o;
        o = (size_t)snprintf(line, sizeof(line), "%s: %s%04lx: ", token, debug_indent(), (unsigned long)i);
        for (j = i; j < i + 16 && j < len && o < sizeof(line) - 4; j++) o += (size_t)snprintf(line + o, sizeof(line) - o, "%02X ", thedata[j]);
        snmp_log(LOG_DEBUG, "%s\n", line);
    }
}

static void ns_debug_cfg_do(const char *token, char *cptr)
{
    if (atoi(cptr) > 0) ns_dodebug = 1;
}

static void ns_debug_cfg_tokens(const char *token, char *cptr) { debug_register_tokens(cptr); }

void snmp_debug_init(void)
{
    register_prenetsnmp_mib_handler("snmp", "doDebugging", ns_debug_cfg_do, NULL, "(1|0)");
    register_prenetsnmp_mib_handler("snmp", "debugTokens", ns_debug_cfg_tokens, NULL, "token[,token...]");
}

/* ------------------------------------------------------------------ callback.h */
static struct snmp_gen_callback *ns_cbs[MAX_CALLBACK_IDS][MAX_CALLBACK_SUBIDS];
static int ns_cb_inited;

void init_callbacks(void)
{
    /* primeira inicialização: a tabela começa vazia; chamadas seguintes não apagam o que já foi registrado */
    if (ns_cb_inited) return;
    memset(ns_cbs, 0, sizeof(ns_cbs));
    ns_cb_inited = 1;
}

int netsnmp_register_callback(int major, int minor, SNMPCallback *new_callback, void *arg, int priority)
{
    struct snmp_gen_callback *n, **pp;
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return SNMPERR_GENERR;
    ns_cb_inited = 1;
    n = (struct snmp_gen_callback *)calloc(1, sizeof(*n));
    if (!n) return SNMPERR_GENERR;
    n->sc_callback = new_callback;
    n->sc_client_arg = arg;
    n->priority = priority;
    for (pp = &ns_cbs[major][minor]; *pp && (*pp)->priority <= priority; pp = &(*pp)->next)
        ;
    n->next = *pp;
    *pp = n;
    return SNMPERR_SUCCESS;
}

int snmp_register_callback(int major, int minor, SNMPCallback *new_callback, void *arg)
{
    return netsnmp_register_callback(major, minor, new_callback, arg, NETSNMP_CALLBACK_DEFAULT_PRIORITY);
}

int snmp_call_callbacks(int major, int minor, void *caller_arg)
{
    struct snmp_gen_callback *c, *next;
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return SNMPERR_GENERR;
    for (c = ns_cbs[major][minor]; c; c = next) {
        next = c->next;
        if (c->sc_callback) (*c->sc_callback)(major, minor, caller_arg, c->sc_client_arg);
    }
    return SNMPERR_SUCCESS;
}

int snmp_count_callbacks(int major, int minor)
{
    struct snmp_gen_callback *c;
    int n = 0;
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return SNMPERR_GENERR;
    for (c = ns_cbs[major][minor]; c; c = c->next) n++;
    return n;
}

int snmp_callback_available(int major, int minor)
{
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return SNMPERR_GENERR;
    return ns_cbs[major][minor] ? SNMPERR_SUCCESS : SNMPERR_GENERR;
}

struct snmp_gen_callback *snmp_callback_list(int major, int minor)
{
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return NULL;
    return ns_cbs[major][minor];
}

int snmp_unregister_callback(int major, int minor, SNMPCallback *target, void *arg, int matchargs)
{
    struct snmp_gen_callback **pp, *c;
    int count = 0;
    if (major < 0 || major >= MAX_CALLBACK_IDS || minor < 0 || minor >= MAX_CALLBACK_SUBIDS) return SNMPERR_GENERR;
    pp = &ns_cbs[major][minor];
    while ((c = *pp)) {
        if (c->sc_callback == target && (!matchargs || c->sc_client_arg == arg)) {
            *pp = c->next;
            free(c);
            count++;
        } else {
            pp = &c->next;
        }
    }
    return count;
}

int netsnmp_callback_clear_client_arg(void *ptr, int i, int j)
{
    struct snmp_gen_callback *c;
    int rc = 0;
    if (i < 0) i = 0;
    if (j < 0) j = 0;
    for (; i < MAX_CALLBACK_IDS; i++, j = 0)
        for (; j < MAX_CALLBACK_SUBIDS; j++)
            for (c = ns_cbs[i][j]; c; c = c->next)
                if (c->sc_client_arg == ptr) {
                    c->sc_client_arg = NULL;
                    rc++;
                }
    return rc;
}

void clear_callback(void)
{
    int i, j;
    struct snmp_gen_callback *c, *n;
    for (i = 0; i < MAX_CALLBACK_IDS; i++)
        for (j = 0; j < MAX_CALLBACK_SUBIDS; j++) {
            for (c = ns_cbs[i][j]; c; c = n) {
                n = c->next;
                free(c);
            }
            ns_cbs[i][j] = NULL;
        }
}

/* ------------------------------------------------------------------ snmp_alarm.h */
static struct snmp_alarm *ns_alarms;
static unsigned int ns_alarm_reg = 1;
static int ns_alarm_started;

static void ns_tv_add(struct timeval *r, const struct timeval *a, const struct timeval *b)
{
    r->tv_sec = a->tv_sec + b->tv_sec;
    r->tv_usec = a->tv_usec + b->tv_usec;
    if (r->tv_usec >= 1000000) { r->tv_sec++; r->tv_usec -= 1000000; }
}

static int ns_tv_cmp(const struct timeval *a, const struct timeval *b)
{
    if (a->tv_sec != b->tv_sec) return a->tv_sec < b->tv_sec ? -1 : 1;
    if (a->tv_usec != b->tv_usec) return a->tv_usec < b->tv_usec ? -1 : 1;
    return 0;
}

void sa_update_entry(struct snmp_alarm *a)
{
    if (!a) return;
    if (a->t_last.tv_sec == 0 && a->t_last.tv_usec == 0) {
        struct timeval now;
        mos_ns13_now(&now);
        a->t_last = now;
        ns_tv_add(&a->t_next, &now, &a->t);
    } else if (a->t_next.tv_sec == 0 && a->t_next.tv_usec == 0) {
        if (a->flags & SA_REPEAT) {
            if (a->t.tv_sec == 0 && a->t.tv_usec == 0) {
                /* repetição com intervalo zero não faz sentido: o alarme sai da fila */
                snmp_alarm_unregister(a->clientreg);
                return;
            }
            ns_tv_add(&a->t_next, &a->t_last, &a->t);
        } else {
            snmp_alarm_unregister(a->clientreg);
        }
    }
}

struct snmp_alarm *sa_find_next(void)
{
    struct snmp_alarm *a, *best = NULL;
    for (a = ns_alarms; a; a = a->next)
        if (!(a->flags & SA_FIRED) && (!best || ns_tv_cmp(&a->t_next, &best->t_next) < 0)) best = a;
    return best;
}

static struct snmp_alarm *ns_alarm_find(unsigned int reg)
{
    struct snmp_alarm *a;
    for (a = ns_alarms; a; a = a->next)
        if (a->clientreg == reg) return a;
    return NULL;
}

void snmp_alarm_unregister(unsigned int clientreg)
{
    struct snmp_alarm **pp, *a;
    for (pp = &ns_alarms; (a = *pp); pp = &a->next)
        if (a->clientreg == clientreg) {
            *pp = a->next;
            free(a);
            return;
        }
}

void snmp_alarm_unregister_all(void)
{
    struct snmp_alarm *a, *n;
    for (a = ns_alarms; a; a = n) {
        n = a->next;
        free(a);
    }
    ns_alarms = NULL;
}

void run_alarms(void)
{
    struct snmp_alarm *a;
    struct timeval now;
    for (;;) {
        unsigned int reg;
        mos_ns13_now(&now);
        a = sa_find_next();
        if (!a || ns_tv_cmp(&a->t_next, &now) > 0) break;
        reg = a->clientreg;
        a->flags |= SA_FIRED;
        (*a->thecallback)(reg, a->clientarg);
        a = ns_alarm_find(reg);
        if (a) {
            mos_ns13_now(&a->t_last);
            a->t_next.tv_sec = 0;
            a->t_next.tv_usec = 0;
            a->flags &= ~SA_FIRED;
            sa_update_entry(a);
        }
    }
}

RETSIGTYPE alarm_handler(int a)
{
    run_alarms();
    set_an_alarm();
}

int netsnmp_get_next_alarm_time(struct timeval *alarm_tm, const struct timeval *now)
{
    struct snmp_alarm *a = sa_find_next();
    if (!a) return 0;
    if (alarm_tm) {
        if (now && ns_tv_cmp(&a->t_next, now) < 0) *alarm_tm = *now;
        else *alarm_tm = a->t_next;
    }
    return (int)a->clientreg;
}

int get_next_alarm_delay_time(struct timeval *delta)
{
    struct timeval now, at;
    int reg;
    mos_ns13_now(&now);
    reg = netsnmp_get_next_alarm_time(&at, &now);
    if (!reg) return 0;
    if (delta) {
        delta->tv_sec = at.tv_sec - now.tv_sec;
        delta->tv_usec = at.tv_usec - now.tv_usec;
        if (delta->tv_usec < 0) { delta->tv_sec--; delta->tv_usec += 1000000; }
        if (delta->tv_sec < 0) { delta->tv_sec = 0; delta->tv_usec = 0; }
        if (delta->tv_sec == 0 && delta->tv_usec == 0) delta->tv_usec = 1;
    }
    return reg;
}

void set_an_alarm(void)
{
    struct timeval delta;
    struct mos_ns13_itimerval it;
    int reg = get_next_alarm_delay_time(&delta);
    if (!reg || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_ALARM_DONT_USE_SIG) || !ns_alarm_started)
        return;
    /* modo de sinais da biblioteca: SIGALRM (14) chama alarm_handler no próximo vencimento */
    signal(14, alarm_handler);
    memset(&it, 0, sizeof(it));
    it.it_value = delta;
    setitimer(0 /* ITIMER_REAL */, &it, NULL);
}

int init_alarm_post_config(int majorid, int minorid, void *serverarg, void *clientarg)
{
    ns_alarm_started = 1;
    set_an_alarm();
    return SNMPERR_SUCCESS;
}

void init_snmp_alarm(void)
{
    ns_alarm_started = 0;
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_READ_CONFIG, init_alarm_post_config, NULL);
}

unsigned int snmp_alarm_register_hr(struct timeval t, unsigned int flags, SNMPAlarmCallback *cb, void *cd)
{
    struct snmp_alarm *a;
    if (!cb) return 0;
    a = (struct snmp_alarm *)calloc(1, sizeof(*a));
    if (!a) return 0;
    a->t = t;
    a->flags = flags;
    a->clientarg = cd;
    a->thecallback = cb;
    a->clientreg = ns_alarm_reg++;
    if (ns_alarm_reg == 0) ns_alarm_reg = 1;
    a->next = ns_alarms;
    ns_alarms = a;
    sa_update_entry(a);
    set_an_alarm();
    return a->clientreg;
}

unsigned int snmp_alarm_register(unsigned int when, unsigned int flags, SNMPAlarmCallback *thecallback, void *clientarg)
{
    struct timeval t;
    if (when == 0) {
        t.tv_sec = 0;
        t.tv_usec = 1;
    } else {
        t.tv_sec = when;
        t.tv_usec = 0;
    }
    return snmp_alarm_register_hr(t, flags, thecallback, clientarg);
}

/* ------------------------------------------------------------------ data_list.h */
netsnmp_data_list *netsnmp_create_data_list(const char *name, void *data, Netsnmp_Free_List_Data *beer)
{
    netsnmp_data_list *n;
    if (!name) return NULL;
    n = (netsnmp_data_list *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->name = mos_ns13_strdup(name);
    n->data = data;
    n->free_func = beer;
    return n;
}

void netsnmp_data_list_add_node(netsnmp_data_list **head, netsnmp_data_list *node)
{
    netsnmp_data_list *p;
    if (!head || !node) return;
    if (!*head) { *head = node; return; }
    for (p = *head; p; p = p->next) {
        if (strcmp(p->name, node->name) == 0) {
            /* nome repetido: o novo não entra */
            return;
        }
        if (!p->next) { p->next = node; return; }
    }
}

void netsnmp_add_list_data(netsnmp_data_list **head, netsnmp_data_list *node) { netsnmp_data_list_add_node(head, node); }

netsnmp_data_list *netsnmp_data_list_add_data(netsnmp_data_list **head, const char *name, void *data, Netsnmp_Free_List_Data *beer)
{
    netsnmp_data_list *n;
    if (!head || !name) return NULL;
    n = netsnmp_create_data_list(name, data, beer);
    if (!n) return NULL;
    netsnmp_data_list_add_node(head, n);
    return n;
}

void *netsnmp_get_list_data(netsnmp_data_list *head, const char *name)
{
    if (!name) return NULL;
    for (; head; head = head->next)
        if (head->name && strcmp(head->name, name) == 0) return head->data;
    return NULL;
}

netsnmp_data_list *netsnmp_get_list_node(netsnmp_data_list *head, const char *name)
{
    if (!name) return NULL;
    for (; head; head = head->next)
        if (head->name && strcmp(head->name, name) == 0) return head;
    return NULL;
}

void netsnmp_free_list_data(netsnmp_data_list *node)
{
    if (!node) return;
    if (node->free_func) node->free_func(node->data);
    if (node->name) free(node->name);
}

void netsnmp_free_all_list_data(netsnmp_data_list *head)
{
    netsnmp_data_list *n;
    for (; head; head = n) {
        n = head->next;
        netsnmp_free_list_data(head);
        free(head);
    }
}

int netsnmp_remove_list_node(netsnmp_data_list **realhead, const char *name)
{
    netsnmp_data_list *h, *prev = NULL;
    if (!realhead || !name) return 1;
    for (h = *realhead; h; prev = h, h = h->next)
        if (h->name && strcmp(h->name, name) == 0) {
            if (prev) prev->next = h->next;
            else *realhead = h->next;
            netsnmp_free_list_data(h);
            free(h);
            return 0;
        }
    return 1;
}

static netsnmp_data_list *ns_saveinfo_list;

int netsnmp_save_all_data(netsnmp_data_list *head, const char *type, const char *token, Netsnmp_Save_List_Data *save)
{
    char buf[SNMP_MAXBUF_NS];
    for (; head; head = head->next) {
        if (!head->name) continue;
        snprintf(buf, sizeof(buf), "%s ", token);
        {
            size_t l = strlen(buf);
            char *p = read_config_save_octet_string(buf + l, (u_char *)head->name, strlen(head->name));
            *p++ = ' ';
            *p = 0;
            l = strlen(buf);
            if (save) save(buf + l, sizeof(buf) - l, head->data);
        }
        read_config_store(type, buf);
    }
    return SNMPERR_SUCCESS;
}

static int ns_save_all_data_cb(int major, int minor, void *serverarg, void *clientarg)
{
    netsnmp_data_list_saveinfo *info = (netsnmp_data_list_saveinfo *)clientarg;
    if (info && info->datalist && info->data_list_save_ptr)
        netsnmp_save_all_data(*(info->datalist), info->type, info->token, info->data_list_save_ptr);
    return SNMPERR_SUCCESS;
}

void netsnmp_read_data_callback(const char *token, char *line)
{
    netsnmp_data_list_saveinfo *info = (netsnmp_data_list_saveinfo *)netsnmp_get_list_data(ns_saveinfo_list, token);
    char *name = NULL;
    size_t nlen = 0;
    void *data;
    if (!info || !info->datalist || !info->data_list_read_ptr) return;
    line = read_config_read_octet_string(line, (u_char **)&name, &nlen);
    if (!line || !name) { free(name); return; }
    data = info->data_list_read_ptr(line, strlen(line));
    if (data) netsnmp_data_list_add_data(info->datalist, name, data, info->data_list_free_ptr);
    free(name);
}

void netsnmp_register_save_list(netsnmp_data_list **datalist, const char *type, const char *token, Netsnmp_Save_List_Data *save,
                                Netsnmp_Read_List_Data *rd, Netsnmp_Free_List_Data *fr)
{
    netsnmp_data_list_saveinfo *info = (netsnmp_data_list_saveinfo *)calloc(1, sizeof(*info));
    if (!info) return;
    info->datalist = datalist;
    info->type = type;
    info->token = token;
    info->data_list_save_ptr = save;
    info->data_list_read_ptr = rd;
    info->data_list_free_ptr = fr;
    netsnmp_data_list_add_data(&ns_saveinfo_list, token, info, free);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_STORE_DATA, ns_save_all_data_cb, info);
    if (rd) register_config_handler(type, token, netsnmp_read_data_callback, NULL, NULL);
}

/* ------------------------------------------------------------------ oid_stash.h */
netsnmp_oid_stash_node *netsnmp_oid_stash_create_sized_node(size_t mysize)
{
    netsnmp_oid_stash_node *n = (netsnmp_oid_stash_node *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->children = (netsnmp_oid_stash_node **)calloc(mysize, sizeof(*n->children));
    if (!n->children) { free(n); return NULL; }
    n->children_size = mysize;
    return n;
}

netsnmp_oid_stash_node *netsnmp_oid_stash_create_node(void) { return netsnmp_oid_stash_create_sized_node(OID_STASH_CHILDREN_SIZE); }

int netsnmp_oid_stash_add_data(netsnmp_oid_stash_node **root, const oid *lookup, size_t lookup_len, void *mydata)
{
    netsnmp_oid_stash_node *cur, *tmp, *loop;
    size_t i;
    if (!root || !lookup || lookup_len == 0) return SNMPERR_GENERR;
    if (!*root) {
        *root = netsnmp_oid_stash_create_node();
        if (!*root) return SNMPERR_MALLOC;
    }
    tmp = *root;
    for (i = 0; i < lookup_len; i++) {
        size_t slot = lookup[i] % tmp->children_size;
        cur = tmp->children[slot];
        for (loop = cur; loop && loop->value != lookup[i]; loop = loop->next_sibling)
            ;
        if (!loop) {
            /* cria o resto do caminho */
            for (; i < lookup_len; i++) {
                netsnmp_oid_stash_node *n = netsnmp_oid_stash_create_node();
                if (!n) return SNMPERR_MALLOC;
                n->value = lookup[i];
                n->parent = tmp;
                slot = lookup[i] % tmp->children_size;
                n->next_sibling = tmp->children[slot];
                if (n->next_sibling) n->next_sibling->prev_sibling = n;
                tmp->children[slot] = n;
                tmp = n;
            }
            tmp->thedata = mydata;
            return SNMPERR_SUCCESS;
        }
        tmp = loop;
    }
    if (tmp->thedata) return SNMPERR_GENERR;
    tmp->thedata = mydata;
    return SNMPERR_SUCCESS;
}

netsnmp_oid_stash_node *netsnmp_oid_stash_get_node(netsnmp_oid_stash_node *root, const oid *lookup, size_t lookup_len)
{
    size_t i;
    if (!root) return NULL;
    for (i = 0; i < lookup_len; i++) {
        netsnmp_oid_stash_node *l = root->children[lookup[i] % root->children_size];
        while (l && l->value != lookup[i]) l = l->next_sibling;
        if (!l) return NULL;
        root = l;
    }
    return root;
}

void *netsnmp_oid_stash_get_data(netsnmp_oid_stash_node *root, const oid *lookup, size_t lookup_len)
{
    netsnmp_oid_stash_node *n = netsnmp_oid_stash_get_node(root, lookup, lookup_len);
    return n ? n->thedata : NULL;
}

/* menor filho com valor > v (v = -1 pega o menor) */
static netsnmp_oid_stash_node *ns_stash_child_after(netsnmp_oid_stash_node *n, oid v, int any)
{
    netsnmp_oid_stash_node *best = NULL, *l;
    size_t i;
    for (i = 0; i < n->children_size; i++)
        for (l = n->children[i]; l; l = l->next_sibling)
            if ((any || l->value > v) && (!best || l->value < best->value)) best = l;
    return best;
}

static netsnmp_oid_stash_node *ns_stash_first_data(netsnmp_oid_stash_node *n)
{
    netsnmp_oid_stash_node *c;
    if (n->thedata) return n;
    for (c = ns_stash_child_after(n, 0, 1); c; c = ns_stash_child_after(n, c->value, 0)) {
        netsnmp_oid_stash_node *r = ns_stash_first_data(c);
        if (r) return r;
    }
    return NULL;
}

netsnmp_oid_stash_node *netsnmp_oid_stash_getnext_node(netsnmp_oid_stash_node *root, oid *lookup, size_t lookup_len)
{
    netsnmp_oid_stash_node *path[MAX_OID_LEN + 1], *cur;
    size_t depth = 0, i;
    if (!root) return NULL;
    path[0] = root;
    cur = root;
    /* desce enquanto o caminho existe */
    for (i = 0; i < lookup_len && i < MAX_OID_LEN; i++) {
        netsnmp_oid_stash_node *l = cur->children[lookup[i] % cur->children_size];
        while (l && l->value != lookup[i]) l = l->next_sibling;
        if (!l) break;
        cur = l;
        path[++depth] = cur;
    }
    if (i == lookup_len) {
        /* nó exato: o próximo é o primeiro dado embaixo dele (sem ele mesmo) */
        netsnmp_oid_stash_node *c;
        for (c = ns_stash_child_after(cur, 0, 1); c; c = ns_stash_child_after(cur, c->value, 0)) {
            netsnmp_oid_stash_node *r = ns_stash_first_data(c);
            if (r) return r;
        }
    } else {
        /* o caminho acaba no nível i: procura irmãos maiores que lookup[i] */
        netsnmp_oid_stash_node *c;
        for (c = ns_stash_child_after(cur, lookup[i], 0); c; c = ns_stash_child_after(cur, c->value, 0)) {
            netsnmp_oid_stash_node *r = ns_stash_first_data(c);
            if (r) return r;
        }
    }
    /* sobe pelos ancestrais procurando irmãos seguintes */
    while (depth > 0) {
        netsnmp_oid_stash_node *me = path[depth], *par = path[depth - 1], *c;
        for (c = ns_stash_child_after(par, me->value, 0); c; c = ns_stash_child_after(par, c->value, 0)) {
            netsnmp_oid_stash_node *r = ns_stash_first_data(c);
            if (r) return r;
        }
        depth--;
    }
    return NULL;
}

void netsnmp_oid_stash_free(netsnmp_oid_stash_node **root, NetSNMPStashFreeNode *freefn)
{
    netsnmp_oid_stash_node *n, *l, *nx;
    size_t i;
    if (!root || !*root) return;
    n = *root;
    for (i = 0; i < n->children_size; i++)
        for (l = n->children[i]; l; l = nx) {
            nx = l->next_sibling;
            netsnmp_oid_stash_free(&l, freefn);
        }
    if (n->thedata) {
        if (freefn) freefn(n->thedata);
        else free(n->thedata);
    }
    free(n->children);
    free(n);
    *root = NULL;
}

void netsnmp_oid_stash_store(netsnmp_oid_stash_node *root, const char *tokenname, NetSNMPStashDump *dumpfn, oid *curoid, size_t curoid_len)
{
    char buf[SNMP_MAXBUF_NS];
    netsnmp_oid_stash_node *l;
    size_t i;
    if (!tokenname || !root || !curoid || !dumpfn) return;
    for (i = 0; i < root->children_size; i++)
        for (l = root->children[i]; l; l = l->next_sibling) {
            if (curoid_len >= MAX_OID_LEN) continue;
            curoid[curoid_len] = l->value;
            if (l->thedata) {
                char *p;
                snprintf(buf, sizeof(buf), "%s ", tokenname);
                p = read_config_save_objid(buf + strlen(buf), curoid, curoid_len + 1);
                *p++ = ' ';
                *p = 0;
                if (dumpfn(p, sizeof(buf) - (size_t)(p - buf), l->thedata, l)) read_config_store(tokenname, buf);
            }
            netsnmp_oid_stash_store(l, tokenname, dumpfn, curoid, curoid_len + 1);
        }
}

/* ------------------------------------------------------------------ tools.h */
int snmp_realloc(u_char **buf, size_t *buf_len)
{
    u_char *n;
    size_t nl;
    if (!buf || !buf_len) return 0;
    nl = *buf_len == 0 ? 256 : (*buf_len < 8192 ? *buf_len * 2 : *buf_len + 8192);
    n = (u_char *)realloc(*buf, nl);
    if (!n) return 0;
    *buf = n;
    *buf_len = nl;
    return 1;
}

int snmp_strcat(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const u_char *s)
{
    if (!buf || !buf_len || !out_len) return 0;
    if (!s) return 1;
    return mos_ns13_append(buf, buf_len, out_len, allow_realloc, (const char *)s, strlen((const char *)s));
}

void free_zero(void *buf, size_t size)
{
    if (!buf) return;
    memset(buf, 0, size);
    free(buf);
}

u_char *malloc_random(size_t *size)
{
    u_char *b;
    if (!size || *size == 0) return NULL;
    b = (u_char *)calloc(1, *size);
    if (b) arc4random_buf(b, *size);
    return b;
}

int memdup(u_char **to, const void *from, size_t size)
{
    if (!to) return SNMPERR_GENERR;
    if (!from) { *to = NULL; return SNMPERR_SUCCESS; }
    *to = (u_char *)malloc(size);
    if (!*to) return SNMPERR_GENERR;
    memcpy(*to, from, size);
    return SNMPERR_SUCCESS;
}

char *netsnmp_strdup_and_null(const u_char *from, size_t from_len)
{
    char *r;
    if (from_len == 0) {
        if (from && from[0]) from_len = strlen((const char *)from);
        else from_len = 0;
    }
    r = (char *)malloc(from_len + 1);
    if (!r) return NULL;
    if (from_len) memcpy(r, from, from_len);
    r[from_len] = 0;
    return r;
}

u_int netsnmp_binary_to_hex(u_char **dest, size_t *dest_len, int allow_realloc, const u_char *input, size_t len)
{
    static const char hx[] = "0123456789ABCDEF";
    size_t olen = len * 2 + 1, i;
    u_char *s;
    if (!dest || !dest_len || !input) return 0;
    if (!*dest || *dest_len < olen) {
        if (!allow_realloc) return 0;
        s = (u_char *)realloc(*dest, olen);
        if (!s) return 0;
        *dest = s;
        *dest_len = olen;
    }
    s = *dest;
    for (i = 0; i < len; i++) {
        *s++ = (u_char)hx[input[i] >> 4];
        *s++ = (u_char)hx[input[i] & 0xf];
    }
    *s = 0;
    return (u_int)(len * 2);
}

u_int binary_to_hex(const u_char *input, size_t len, char **output)
{
    size_t olen = 0;
    if (!output) return 0;
    *output = NULL;
    return netsnmp_binary_to_hex((u_char **)output, &olen, 1, input, len);
}

int hex_to_binary2(const u_char *input, size_t len, char **output)
{
    u_int olen = (u_int)((len / 2) + (len % 2));
    char *s = (char *)calloc(1, olen ? olen : 1), *op = s;
    const u_char *ip = input;
    if (!s || !output) { free(s); return -1; }
    *output = NULL;
    if (len % 2) {
        if (!ns_isxdigit(*ip)) goto bad;
        *op++ = (char)ns_hexval(*ip++);
    }
    while (ip < input + len) {
        if (!ns_isxdigit(ip[0]) || !ns_isxdigit(ip[1])) goto bad;
        *op++ = (char)((ns_hexval(ip[0]) << 4) | ns_hexval(ip[1]));
        ip += 2;
    }
    *output = s;
    return (int)olen;
bad:
    free(s);
    return -1;
}

int netsnmp_hex_to_binary(u_char **buf, size_t *buf_len, size_t *offset, int allow_realloc, const char *hex, const char *delim)
{
    unsigned sub;
    const char *cp = hex;
    if (!buf || !buf_len || !offset || !hex) return 0;
    if (cp[0] == '0' && (cp[1] == 'x' || cp[1] == 'X')) cp += 2;
    while (*cp) {
        if (ns_isspace((unsigned char)*cp) || (delim && strchr(delim, *cp))) { cp++; continue; }
        if (!ns_isxdigit((unsigned char)cp[0]) || !ns_isxdigit((unsigned char)cp[1])) return 0;
        sub = (unsigned)((ns_hexval(cp[0]) << 4) | ns_hexval(cp[1]));
        if (*offset >= *buf_len) {
            if (!allow_realloc || !snmp_realloc(buf, buf_len)) return 0;
        }
        (*buf)[(*offset)++] = (u_char)sub;
        cp += 2;
    }
    return 1;
}

int snmp_hex_to_binary(u_char **buf, size_t *buf_len, size_t *offset, int allow_realloc, const char *hex)
{
    return netsnmp_hex_to_binary(buf, buf_len, offset, allow_realloc, hex, " ");
}

int snmp_decimal_to_binary(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *decimal)
{
    int subid;
    const char *cp = decimal;
    if (!buf || !buf_len || !out_len || !decimal) return 0;
    while (*cp) {
        if (ns_isspace((unsigned char)*cp) || *cp == '.') { cp++; continue; }
        if (!ns_isdigit((unsigned char)*cp)) return 0;
        subid = atoi(cp);
        if (subid > 255) return 0;
        if (*out_len >= *buf_len) {
            if (!allow_realloc || !snmp_realloc(buf, buf_len)) return 0;
        }
        (*buf)[(*out_len)++] = (u_char)subid;
        while (ns_isdigit((unsigned char)*cp)) cp++;
    }
    return 1;
}

int netsnmp_addrstr_hton(char *ptr, size_t len)
{
    char tmp[8];
    size_t g;
    /* endereços em hexadecimal na ordem do host (little-endian) viram ordem de rede: troca os bytes de cada palavra de 32 bits */
    if (len != 8 && len != 32) return -1;
    for (g = 0; g < len; g += 8) {
        memcpy(tmp, ptr + g, 8);
        ptr[g + 0] = tmp[6]; ptr[g + 1] = tmp[7];
        ptr[g + 2] = tmp[4]; ptr[g + 3] = tmp[5];
        ptr[g + 4] = tmp[2]; ptr[g + 5] = tmp[3];
        ptr[g + 6] = tmp[0]; ptr[g + 7] = tmp[1];
    }
    return 0;
}

char *netsnmp_getenv(const char *name) { return name ? getenv(name) : NULL; }
int netsnmp_setenv(const char *envname, const char *envval, int overwrite) { return setenv(envname, envval, overwrite); }

void dump_chunk(const char *debugtoken, const char *title, const u_char *buf, int size)
{
    int i, j;
    char line[100];
    if (debug_is_token_registered(debugtoken) != SNMPERR_SUCCESS) return;
    if (title && *title) debugmsg(debugtoken, "%s\n", title);
    for (i = 0; i < size; i += 16) {
        size_t o = 0;
        for (j = i; j < i + 16 && j < size; j++) o += (size_t)snprintf(line + o, sizeof(line) - o, "%02x%s", buf[j], (j % 4 == 3) ? "  " : " ");
        debugmsg(debugtoken, "%s\n", line);
    }
}

marker_t atime_newMarker(void)
{
    struct timeval *tv = (struct timeval *)calloc(1, sizeof(*tv));
    if (tv) gettimeofday(tv, NULL);
    return (marker_t)tv;
}

void atime_setMarker(marker_t pm)
{
    if (pm) gettimeofday((struct timeval *)pm, NULL);
}

static long long ns_tv_us(const struct timeval *t) { return (long long)t->tv_sec * 1000000LL + t->tv_usec; }

long atime_diff(const_marker_t first, const_marker_t second)
{
    if (!first || !second) return 0;
    return (long)((ns_tv_us((const struct timeval *)second) - ns_tv_us((const struct timeval *)first)) / 1000);
}

u_long uatime_diff(const_marker_t first, const_marker_t second)
{
    if (!first || !second) return 0;
    return (u_long)((ns_tv_us((const struct timeval *)second) - ns_tv_us((const struct timeval *)first)) / 1000);
}

u_long uatime_hdiff(const_marker_t first, const_marker_t second)
{
    if (!first || !second) return 0;
    return (u_long)((ns_tv_us((const struct timeval *)second) - ns_tv_us((const struct timeval *)first)) / 10000);
}

int atime_ready(const_marker_t pm, int delta_ms)
{
    struct timeval now;
    if (!pm) return 0;
    gettimeofday(&now, NULL);
    return atime_diff(pm, &now) >= delta_ms;
}

int uatime_ready(const_marker_t pm, unsigned int delta_ms)
{
    struct timeval now;
    if (!pm) return 0;
    gettimeofday(&now, NULL);
    return uatime_diff(pm, &now) >= delta_ms;
}

int marker_tticks(const_marker_t pm)
{
    struct timeval now;
    if (!pm) return 0;
    gettimeofday(&now, NULL);
    return (int)(atime_diff(pm, &now) / 10);
}

int timeval_tticks(const struct timeval *tv) { return marker_tticks((const_marker_t)tv); }

/* ------------------------------------------------------------------ system.h */
int calculate_time_diff(const struct timeval *now, const struct timeval *then)
{
    long long d;
    if (!now || !then) return 0;
    d = ns_tv_us(now) - ns_tv_us(then);
    return (int)(d / 10000);
}

u_int calculate_sectime_diff(const struct timeval *now, const struct timeval *then)
{
    long long d;
    if (!now || !then) return 0;
    d = ns_tv_us(now) - ns_tv_us(then);
    if (d < 0) return 0;
    return (u_int)((d + 500000) / 1000000);
}

struct ns_ifaddrs {
    struct ns_ifaddrs *ifa_next;
    char *ifa_name;
    unsigned int ifa_flags;
    struct sockaddr *ifa_addr, *ifa_netmask, *ifa_dstaddr;
    void *ifa_data;
};

in_addr_t get_myaddr(void)
{
    struct ns_ifaddrs *list = NULL, *i;
    in_addr_t r = 0;
    if (getifaddrs((void **)&list) != 0) return 0;
    for (i = list; i; i = i->ifa_next) {
        struct sockaddr_in *sin = (struct sockaddr_in *)i->ifa_addr;
        if (!sin || sin->sin_family != AF_INET) continue;
        if ((i->ifa_flags & 0x8) /* IFF_LOOPBACK */) continue;
        if (!(i->ifa_flags & 0x1) /* IFF_UP */) continue;
        r = sin->sin_addr.s_addr;
        break;
    }
    if (list) freeifaddrs(list);
    return r;
}

long get_uptime(void)
{
    struct timeval boot, now;
    size_t len = sizeof(boot);
    memset(&boot, 0, sizeof(boot));
    if (sysctlbyname("kern.boottime", &boot, &len, NULL, 0) != 0 || boot.tv_sec == 0) return 0;
    gettimeofday(&now, NULL);
    return (long)((ns_tv_us(&now) - ns_tv_us(&boot)) / 10000);
}

int mkdirhier(const char *pathname, mode_t mode, int skiplast)
{
    char *buf, *p;
    struct stat st;
    size_t n;
    if (!pathname || !*pathname) return SNMPERR_GENERR;
    buf = mos_ns13_strdup(pathname);
    if (!buf) return SNMPERR_GENERR;
    n = strlen(buf);
    if (skiplast) {
        p = strrchr(buf, '/');
        if (p) *p = 0;
        else { free(buf); return SNMPERR_SUCCESS; }
        n = strlen(buf);
    }
    for (p = buf + 1; p <= buf + n; p++) {
        if (*p == '/' || *p == 0) {
            char save = *p;
            *p = 0;
            if (stat(buf, &st) != 0) {
                if (mkdir(buf, mode) != 0) {
                    snmp_log(LOG_ERR, "Failed to create the %s directory\n", buf);
                    free(buf);
                    return SNMPERR_GENERR;
                }
            } else if (!S_ISDIR(st.st_mode)) {
                snmp_log(LOG_ERR, "Previously existing path %s is not a directory\n", buf);
                free(buf);
                return SNMPERR_GENERR;
            }
            *p = save;
            if (!save) break;
        }
    }
    free(buf);
    return SNMPERR_SUCCESS;
}

int netsnmp_daemonize(int quit_immediately, int stderr_log)
{
    pid_t pid = fork();
    if (pid < 0) {
        snmp_log_perror("daemonize: fork");
        return -1;
    }
    if (pid != 0) {
        /* processo pai */
        if (quit_immediately) exit(0);
        return pid;
    }
    setsid();
    chdir("/");
    if (!stderr_log) {
        int fd = open("/dev/null", 2 /* O_RDWR */);
        if (fd >= 0) {
            dup2(fd, 0);
            dup2(fd, 1);
            dup2(fd, 2);
            if (fd > 2) close(fd);
        }
    }
    return 0;
}

int netsnmp_gethostbyname_v4(const char *name, in_addr_t *addr_out)
{
    struct addrinfo hints, *res = NULL, *a;
    if (!name || !addr_out) return -1;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name, NULL, &hints, &res) != 0 || !res) return -1;
    for (a = res; a; a = a->ai_next)
        if (a->ai_family == AF_INET) {
            *addr_out = ((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr;
            freeaddrinfo(res);
            return 0;
        }
    freeaddrinfo(res);
    return -1;
}

const char *netsnmp_mktemp(void)
{
    static char name[1024];
    const char *pat = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_TEMP_FILE_PATTERN);
    int fd;
    if (!pat) pat = NETSNMP_TEMP_FILE_PATTERN;
    snprintf(name, sizeof(name), "%s", pat);
    fd = mkstemp(name);
    if (fd < 0) {
        snmp_log(LOG_ERR, "netsnmp_mktemp: error creating file %s\n", name);
        return NULL;
    }
    close(fd);
    return name;
}

int netsnmp_os_kernel_width(void)
{
    /* o macOS só roda com núcleo de 64 bits */
    return 64;
}

int netsnmp_os_prematch(const char *ospmname, const char *ospmrelprefix)
{
    struct mos_ns13_utsname u;
    if (!ospmname || !ospmrelprefix) return -1;
    if (uname(&u) < 0) return -1;
    return strcasecmp(u.sysname, ospmname) != 0 || strncasecmp(u.release, ospmrelprefix, strlen(ospmrelprefix)) != 0;
}

int netsnmp_str_to_uid(const char *s)
{
    char *e;
    long v;
    struct passwd *pw;
    if (!s) return 0;
    v = strtol(s, &e, 10);
    if (e != s && *e == 0) return (int)v;
    pw = getpwnam(s);
    if (pw) return (int)pw->pw_uid;
    snmp_log(LOG_WARNING, "Can't identify user (%s).\n", s);
    return 0;
}

int netsnmp_str_to_gid(const char *s)
{
    char *e;
    long v;
    struct group *gr;
    if (!s) return 0;
    v = strtol(s, &e, 10);
    if (e != s && *e == 0) return (int)v;
    gr = getgrnam(s);
    if (gr) return (int)gr->gr_gid;
    snmp_log(LOG_WARNING, "Can't identify group (%s).\n", s);
    return 0;
}

/* ------------------------------------------------------------------ large_fd_set.h */
void netsnmp_large_fd_set_init(netsnmp_large_fd_set *fdset, int setsize)
{
    if (!fdset) return;
    fdset->lfs_setsize = 0;
    fdset->lfs_setptr = NULL;
    netsnmp_large_fd_set_resize(fdset, setsize);
}

int netsnmp_large_fd_set_resize(netsnmp_large_fd_set *fdset, int setsize)
{
    size_t fd_set_bytes;
    unsigned i;
    if (!fdset || setsize < 0) return 0;
    if (setsize < NS_FD_SETSIZE) setsize = NS_FD_SETSIZE;
    fd_set_bytes = ((size_t)setsize + 31) / 32 * 4;
    if (fdset->lfs_setsize == 0 && (size_t)setsize <= NS_FD_SETSIZE) {
        fdset->lfs_setptr = &fdset->lfs_set;
        memset(&fdset->lfs_set, 0, sizeof(fdset->lfs_set));
    } else if ((size_t)setsize > NS_FD_SETSIZE && (fdset->lfs_setptr == &fdset->lfs_set || !fdset->lfs_setptr)) {
        fd_set *n = (fd_set *)calloc(1, fd_set_bytes);
        if (!n) return 0;
        if (fdset->lfs_setptr) memcpy(n, fdset->lfs_setptr, sizeof(fd_set));
        fdset->lfs_setptr = n;
    } else if ((size_t)setsize > NS_FD_SETSIZE) {
        fd_set *n = (fd_set *)realloc(fdset->lfs_setptr, fd_set_bytes);
        if (!n) return 0;
        fdset->lfs_setptr = n;
        for (i = fdset->lfs_setsize; i < (unsigned)setsize; i++) NS_FD_CLR(i, fdset->lfs_setptr);
    }
    fdset->lfs_setsize = (unsigned)setsize;
    return 1;
}

void netsnmp_large_fd_set_cleanup(netsnmp_large_fd_set *fdset)
{
    if (!fdset) return;
    if (fdset->lfs_setptr && fdset->lfs_setptr != &fdset->lfs_set) free(fdset->lfs_setptr);
    fdset->lfs_setptr = NULL;
    fdset->lfs_setsize = 0;
}

void netsnmp_large_fd_setfd(int fd, netsnmp_large_fd_set *fdset)
{
    if (!fdset || fd < 0) return;
    if ((unsigned)fd >= fdset->lfs_setsize) netsnmp_large_fd_set_resize(fdset, 2 * (fd + 1));
    NS_FD_SET(fd, fdset->lfs_setptr);
}

void netsnmp_large_fd_clr(int fd, netsnmp_large_fd_set *fdset)
{
    if (!fdset || fd < 0 || (unsigned)fd >= fdset->lfs_setsize) return;
    NS_FD_CLR(fd, fdset->lfs_setptr);
}

int netsnmp_large_fd_is_set(int fd, netsnmp_large_fd_set *fdset)
{
    if (!fdset || fd < 0 || (unsigned)fd >= fdset->lfs_setsize) return 0;
    return NS_FD_ISSET(fd, fdset->lfs_setptr) ? 1 : 0;
}

void netsnmp_copy_fd_set_to_large_fd_set(netsnmp_large_fd_set *dst, const fd_set *src)
{
    if (!dst || !src) return;
    netsnmp_large_fd_set_resize(dst, NS_FD_SETSIZE);
    memcpy(dst->lfs_setptr, src, sizeof(fd_set));
}

int netsnmp_copy_large_fd_set_to_fd_set(fd_set *dst, const netsnmp_large_fd_set *src)
{
    unsigned i;
    if (!dst || !src) return -1;
    for (i = NS_FD_SETSIZE; i < src->lfs_setsize; i++)
        if (NS_FD_ISSET(i, src->lfs_setptr)) return -1;
    memset(dst, 0, sizeof(*dst));
    memcpy(dst, src->lfs_setptr, sizeof(fd_set));
    return 0;
}

int net_snmp_large_fd_set_select(int numfds, netsnmp_large_fd_set *readfds, netsnmp_large_fd_set *writefds,
                                 netsnmp_large_fd_set *exceptfds, struct timeval *timeout)
{
    if (readfds) netsnmp_large_fd_set_resize(readfds, numfds);
    if (writefds) netsnmp_large_fd_set_resize(writefds, numfds);
    if (exceptfds) netsnmp_large_fd_set_resize(exceptfds, numfds);
    return select(numfds, readfds ? readfds->lfs_setptr : NULL, writefds ? writefds->lfs_setptr : NULL,
                  exceptfds ? exceptfds->lfs_setptr : NULL, timeout);
}

/* ------------------------------------------------------------------ fd_event_manager.h */
int external_readfd[NUM_EXTERNAL_FDS], external_readfdlen = 0;
int external_writefd[NUM_EXTERNAL_FDS], external_writefdlen = 0;
int external_exceptfd[NUM_EXTERNAL_FDS], external_exceptfdlen = 0;
void (*external_readfdfunc[NUM_EXTERNAL_FDS])(int, void *);
void (*external_writefdfunc[NUM_EXTERNAL_FDS])(int, void *);
void (*external_exceptfdfunc[NUM_EXTERNAL_FDS])(int, void *);
void *external_readfd_data[NUM_EXTERNAL_FDS];
void *external_writefd_data[NUM_EXTERNAL_FDS];
void *external_exceptfd_data[NUM_EXTERNAL_FDS];
static int ns_fd_changed;

static int ns_reg_fd(int *fds, int *len, void (**funcs)(int, void *), void **datas, int fd, void (*func)(int, void *), void *data)
{
    if (*len >= NUM_EXTERNAL_FDS) {
        snmp_log(LOG_CRIT, "register_*fd: too many file descriptors\n");
        return FD_REGISTRATION_FAILED;
    }
    fds[*len] = fd;
    funcs[*len] = func;
    datas[*len] = data;
    (*len)++;
    ns_fd_changed = 1;
    return FD_REGISTERED_OK;
}

static int ns_unreg_fd(int *fds, int *len, void (**funcs)(int, void *), void **datas, int fd)
{
    int i, j;
    for (i = 0; i < *len; i++)
        if (fds[i] == fd) {
            (*len)--;
            for (j = i; j < *len; j++) {
                fds[j] = fds[j + 1];
                funcs[j] = funcs[j + 1];
                datas[j] = datas[j + 1];
            }
            ns_fd_changed = 1;
            return FD_UNREGISTERED_OK;
        }
    return FD_NO_SUCH_REGISTRATION;
}

int register_readfd(int fd, void (*func)(int, void *), void *data)
{
    return ns_reg_fd(external_readfd, &external_readfdlen, external_readfdfunc, external_readfd_data, fd, func, data);
}
int register_writefd(int fd, void (*func)(int, void *), void *data)
{
    return ns_reg_fd(external_writefd, &external_writefdlen, external_writefdfunc, external_writefd_data, fd, func, data);
}
int register_exceptfd(int fd, void (*func)(int, void *), void *data)
{
    return ns_reg_fd(external_exceptfd, &external_exceptfdlen, external_exceptfdfunc, external_exceptfd_data, fd, func, data);
}
int unregister_readfd(int fd) { return ns_unreg_fd(external_readfd, &external_readfdlen, external_readfdfunc, external_readfd_data, fd); }
int unregister_writefd(int fd) { return ns_unreg_fd(external_writefd, &external_writefdlen, external_writefdfunc, external_writefd_data, fd); }
int unregister_exceptfd(int fd) { return ns_unreg_fd(external_exceptfd, &external_exceptfdlen, external_exceptfdfunc, external_exceptfd_data, fd); }

void netsnmp_external_event_info2(int *numfds, netsnmp_large_fd_set *readfds, netsnmp_large_fd_set *writefds, netsnmp_large_fd_set *exceptfds)
{
    int i;
    ns_fd_changed = 0;
    for (i = 0; i < external_readfdlen; i++) {
        netsnmp_large_fd_setfd(external_readfd[i], readfds);
        if (external_readfd[i] >= *numfds) *numfds = external_readfd[i] + 1;
    }
    for (i = 0; i < external_writefdlen; i++) {
        netsnmp_large_fd_setfd(external_writefd[i], writefds);
        if (external_writefd[i] >= *numfds) *numfds = external_writefd[i] + 1;
    }
    for (i = 0; i < external_exceptfdlen; i++) {
        netsnmp_large_fd_setfd(external_exceptfd[i], exceptfds);
        if (external_exceptfd[i] >= *numfds) *numfds = external_exceptfd[i] + 1;
    }
}

void netsnmp_external_event_info(int *numfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds)
{
    netsnmp_large_fd_set r, w, e;
    netsnmp_large_fd_set_init(&r, NS_FD_SETSIZE);
    netsnmp_large_fd_set_init(&w, NS_FD_SETSIZE);
    netsnmp_large_fd_set_init(&e, NS_FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&r, readfds);
    netsnmp_copy_fd_set_to_large_fd_set(&w, writefds);
    netsnmp_copy_fd_set_to_large_fd_set(&e, exceptfds);
    netsnmp_external_event_info2(numfds, &r, &w, &e);
    if (netsnmp_copy_large_fd_set_to_fd_set(readfds, &r) < 0 || netsnmp_copy_large_fd_set_to_fd_set(writefds, &w) < 0 ||
        netsnmp_copy_large_fd_set_to_fd_set(exceptfds, &e) < 0)
        snmp_log(LOG_ERR, "Use netsnmp_external_event_info2() for processing large file descriptors\n");
    netsnmp_large_fd_set_cleanup(&r);
    netsnmp_large_fd_set_cleanup(&w);
    netsnmp_large_fd_set_cleanup(&e);
}

static void ns_dispatch(int *count, netsnmp_large_fd_set *set, int *fds, int *len, void (**funcs)(int, void *), void **datas)
{
    int i;
    for (i = 0; *count && i < *len; i++) {
        if (netsnmp_large_fd_is_set(fds[i], set)) {
            int fd = fds[i];
            funcs[i](fd, datas[i]);
            netsnmp_large_fd_clr(fd, set);
            (*count)--;
        }
        if (ns_fd_changed) {
            ns_fd_changed = 0;
            return;
        }
    }
}

void netsnmp_dispatch_external_events2(int *count, netsnmp_large_fd_set *readfds, netsnmp_large_fd_set *writefds, netsnmp_large_fd_set *exceptfds)
{
    ns_dispatch(count, readfds, external_readfd, &external_readfdlen, external_readfdfunc, external_readfd_data);
    ns_dispatch(count, writefds, external_writefd, &external_writefdlen, external_writefdfunc, external_writefd_data);
    ns_dispatch(count, exceptfds, external_exceptfd, &external_exceptfdlen, external_exceptfdfunc, external_exceptfd_data);
}

void netsnmp_dispatch_external_events(int *count, fd_set *readfds, fd_set *writefds, fd_set *exceptfds)
{
    netsnmp_large_fd_set r, w, e;
    netsnmp_large_fd_set_init(&r, NS_FD_SETSIZE);
    netsnmp_large_fd_set_init(&w, NS_FD_SETSIZE);
    netsnmp_large_fd_set_init(&e, NS_FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&r, readfds);
    netsnmp_copy_fd_set_to_large_fd_set(&w, writefds);
    netsnmp_copy_fd_set_to_large_fd_set(&e, exceptfds);
    netsnmp_dispatch_external_events2(count, &r, &w, &e);
    netsnmp_copy_large_fd_set_to_fd_set(readfds, &r);
    netsnmp_copy_large_fd_set_to_fd_set(writefds, &w);
    netsnmp_copy_large_fd_set_to_fd_set(exceptfds, &e);
    netsnmp_large_fd_set_cleanup(&r);
    netsnmp_large_fd_set_cleanup(&w);
    netsnmp_large_fd_set_cleanup(&e);
}
