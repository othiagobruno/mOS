/*
 * mOS libSystem — libnetsnmp.25: arquivos de configuração (read_config.h, config_api.h), enumerações
 * (snmp_enum.h), domínios e alvos padrão (snmp_service.h), compatibilidade UCD (ucd_compat.h), convenções
 * textuais (snmp-tc.h), conferência de varbinds (check_varbind.h) e os utilitários de texto de snmp.h
 * (uptime_string, xdump). Escrito a partir das assinaturas do SDK (/usr/include/net-snmp).
 */
#include "netsnmp_onda13.h"

static int sprintf_ns_u(char *b, u_long v) { return snprintf(b, 24, ".%lu", v); }

static int sprintf_ns_pi(char *b, char prefix, long v)
{
    if (prefix) return snprintf(b, 32, "%c%ld", prefix, v);
    return snprintf(b, 32, "%ld", v);
}

static int sprintf_ns_pu(char *b, char prefix, u_long v)
{
    if (prefix) return snprintf(b, 32, "%c%lu", prefix, v);
    return snprintf(b, 32, "%lu", v);
}

/* "maior:menor" com dois números */
static int sscanf_ns_pair(const char *s, unsigned *a, unsigned *b)
{
    char *e;
    unsigned long x, y;
    if (!ns_isdigit((unsigned char)*s)) return 0;
    x = strtoul(s, &e, 10);
    if (*e != ':' || !ns_isdigit((unsigned char)e[1])) return 0;
    y = strtoul(e + 1, &e, 10);
    if (*e) return 0;
    *a = (unsigned)x;
    *b = (unsigned)y;
    return 1;
}

/* ------------------------------------------------------------------ registro dos tokens */
static struct config_files *ns_cfg_files;
static struct read_config_memory *ns_cfg_mem;
static const char *ns_curfile = "none";
static int ns_linecount;

static const char *ns_app_type(void)
{
    const char *t = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    return t ? t : "snmpapp";
}

static struct config_files *ns_cfg_type(const char *type, int create)
{
    struct config_files *f, **pp;
    if (!type) type = ns_app_type();
    for (pp = &ns_cfg_files; (f = *pp); pp = &f->next)
        if (strcmp(f->fileHeader, type) == 0) return f;
    if (!create) return NULL;
    f = (struct config_files *)calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->fileHeader = mos_ns13_strdup(type);
    *pp = f;
    return f;
}

static struct config_line *ns_register(const char *type, const char *token, void (*parser)(const char *, char *),
                                       void (*releaser)(void), const char *help, int when)
{
    struct config_files *f;
    struct config_line *l, **pp;
    char *dup, *tok, *st;
    struct config_line *first = NULL;
    if (!token || !*token) return NULL;
    /* o tipo pode ser uma lista separada por ':' */
    if (type && strchr(type, ':')) {
        dup = mos_ns13_strdup(type);
        for (tok = strtok_r(dup, ":", &st); tok; tok = strtok_r(NULL, ":", &st)) {
            l = ns_register(tok, token, parser, releaser, help, when);
            if (!first) first = l;
        }
        free(dup);
        return first;
    }
    f = ns_cfg_type(type, 1);
    if (!f) return NULL;
    for (pp = &f->start; (l = *pp); pp = &l->next)
        if (strcmp(l->config_token, token) == 0) break;
    if (!l) {
        l = (struct config_line *)calloc(1, sizeof(*l));
        if (!l) return NULL;
        l->config_token = mos_ns13_strdup(token);
        *pp = l;
    }
    l->parse_line = parser;
    l->free_func = releaser;
    l->config_time = (char)when;
    if (l->help) free(l->help);
    l->help = help ? mos_ns13_strdup(help) : NULL;
    return l;
}

struct config_line *register_config_handler(const char *type, const char *token, void (*parser)(const char *, char *), void (*releaser)(void), const char *usage)
{
    return ns_register(type, token, parser, releaser, usage, NORMAL_CONFIG);
}

struct config_line *register_const_config_handler(const char *type, const char *token, void (*parser)(const char *, const char *), void (*releaser)(void), const char *usage)
{
    return ns_register(type, token, (void (*)(const char *, char *))parser, releaser, usage, NORMAL_CONFIG);
}

struct config_line *register_prenetsnmp_mib_handler(const char *type, const char *token, void (*parser)(const char *, char *), void (*releaser)(void), const char *usage)
{
    return ns_register(type, token, parser, releaser, usage, PREMIB_CONFIG);
}

struct config_line *register_app_config_handler(const char *token, void (*parser)(const char *, char *), void (*releaser)(void), const char *usage)
{
    return ns_register(NULL, token, parser, releaser, usage, NORMAL_CONFIG);
}

struct config_line *register_app_prenetsnmp_mib_handler(const char *token, void (*parser)(const char *, char *), void (*releaser)(void), const char *usage)
{
    return ns_register(NULL, token, parser, releaser, usage, PREMIB_CONFIG);
}

void unregister_config_handler(const char *type, const char *token)
{
    struct config_files *f;
    struct config_line *l, **pp;
    if (type && strchr(type, ':')) {
        char *dup = mos_ns13_strdup(type), *tok, *st;
        for (tok = strtok_r(dup, ":", &st); tok; tok = strtok_r(NULL, ":", &st)) unregister_config_handler(tok, token);
        free(dup);
        return;
    }
    f = ns_cfg_type(type, 0);
    if (!f || !token) return;
    for (pp = &f->start; (l = *pp); pp = &l->next)
        if (strcmp(l->config_token, token) == 0) {
            *pp = l->next;
            if (l->free_func) l->free_func();
            free(l->config_token);
            if (l->help) free(l->help);
            free(l);
            return;
        }
}

void unregister_app_config_handler(const char *token) { unregister_config_handler(NULL, token); }

void unregister_all_config_handlers(void)
{
    struct config_files *f, *nf;
    struct config_line *l, *nl;
    for (f = ns_cfg_files; f; f = nf) {
        nf = f->next;
        for (l = f->start; l; l = nl) {
            nl = l->next;
            if (l->free_func) l->free_func();
            free(l->config_token);
            if (l->help) free(l->help);
            free(l);
        }
        free(f->fileHeader);
        free(f);
    }
    ns_cfg_files = NULL;
    while (ns_cfg_mem) {
        struct read_config_memory *m = ns_cfg_mem;
        ns_cfg_mem = m->next;
        free(m->line);
        free(m);
    }
}

struct config_line *read_config_get_handlers(const char *type)
{
    struct config_files *f = ns_cfg_type(type, 0);
    return f ? f->start : NULL;
}

void free_config(void)
{
    struct config_files *f;
    struct config_line *l;
    for (f = ns_cfg_files; f; f = f->next)
        for (l = f->start; l; l = l->next)
            if (l->free_func) l->free_func();
}

void register_mib_handlers(void)
{
    /* os tokens de MIB (mibdirs, mibs, mibfile...) ficam com o código da MIB */
    register_prenetsnmp_mib_handler("snmp", "mibwarninglevel", NULL, NULL, "(0|1|2)");
    netsnmp_ds_register_premib(ASN_INTEGER, "snmp", "mibWarningLevel", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "showMibErrors", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_ERRORS);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "strictCommentTerm", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "mibAllowUnderline", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "mibReplaceWithLatest", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "printNumericEnums", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "printNumericOids", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_OIDS);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "escapeQuotes", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_ESCAPE_QUOTES);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "dontBreakdownOids", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_BREAKDOWN_OIDS);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "quickPrinting", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "numericTimeticks", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS);
    netsnmp_ds_register_premib(ASN_INTEGER, "snmp", "oidOutputFormat", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT);
    netsnmp_ds_register_premib(ASN_INTEGER, "snmp", "suffixPrinting", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "extendedIndex", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_EXTENDED_INDEX);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "printHexText", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_HEX_TEXT);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "printValueOnly", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_BARE_VALUE);
    netsnmp_ds_register_premib(ASN_BOOLEAN, "snmp", "dontPrintUnits", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_PRINT_UNITS);
    netsnmp_ds_register_premib(ASN_INTEGER, "snmp", "hexOutputLength", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_HEX_OUTPUT_LENGTH);
}

/* ------------------------------------------------------------------ palavras */
char *skip_white(char *ptr)
{
    if (!ptr) return NULL;
    while (*ptr && ns_isspace((unsigned char)*ptr)) ptr++;
    if (*ptr == 0 || *ptr == '#') return NULL;
    return ptr;
}

const char *skip_white_const(const char *ptr) { return skip_white((char *)ptr); }

char *skip_not_white(char *ptr)
{
    if (!ptr) return NULL;
    while (*ptr && !ns_isspace((unsigned char)*ptr)) ptr++;
    if (*ptr == 0 || *ptr == '#') return NULL;
    return ptr;
}

const char *skip_not_white_const(const char *ptr) { return skip_not_white((char *)ptr); }

char *skip_token(char *ptr)
{
    ptr = skip_white(ptr);
    ptr = skip_not_white(ptr);
    return skip_white(ptr);
}

const char *skip_token_const(const char *ptr) { return skip_token((char *)ptr); }

const char *copy_nword_const(const char *from, char *to, int len)
{
    char quote;
    if (!from || !to) return NULL;
    if (len > 0) len--;
    if (*from == '"' || *from == '\'') {
        quote = *from++;
        while (*from && *from != quote) {
            if (*from == '\\' && from[1]) from++;
            if (len > 0) { *to++ = *from; len--; }
            from++;
        }
        if (*from == quote) from++;
    } else {
        while (*from && !ns_isspace((unsigned char)*from)) {
            if (*from == '\\' && from[1]) from++;
            if (len > 0) { *to++ = *from; len--; }
            from++;
        }
    }
    *to = 0;
    return skip_white_const(from);
}

char *copy_nword(char *from, char *to, int len) { return (char *)copy_nword_const(from, to, len); }
char *copy_word(char *from, char *to) { return copy_nword(from, to, SPRINT_MAX_LEN); }

/* ------------------------------------------------------------------ erros */
static void ns_cfg_vmsg(int pri, const char *what, const char *fmt, va_list ap)
{
    char buf[SNMP_MAXBUF_NS];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    snmp_log(pri, "%s: line %d: %s: %s\n", ns_curfile, ns_linecount, what, buf);
}

void config_perror(const char *str) { snmp_log(LOG_ERR, "%s: line %d: Error: %s\n", ns_curfile, ns_linecount, str ? str : ""); }
void config_pwarn(const char *str) { snmp_log(LOG_WARNING, "%s: line %d: Warning: %s\n", ns_curfile, ns_linecount, str ? str : ""); }

void netsnmp_config_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    ns_cfg_vmsg(LOG_ERR, "Error", fmt, ap);
    va_end(ap);
}

void netsnmp_config_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    ns_cfg_vmsg(LOG_WARNING, "Warning", fmt, ap);
    va_end(ap);
}

/* ------------------------------------------------------------------ leitura dos arquivos */
static int ns_run_line(struct config_line *lines, char *line, int when, int warn_unknown)
{
    char token[STRINGMAX], *rest;
    struct config_line *l;
    rest = copy_nword(line, token, sizeof(token));
    for (l = lines; l; l = l->next)
        if (strcasecmp(token, l->config_token) == 0) break;
    if (!l) {
        if (warn_unknown && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_TOKEN_WARNINGS)) {
            char msg[STRINGMAX + 32];
            snprintf(msg, sizeof(msg), "Unknown token: %s.", token);
            config_pwarn(msg);
        }
        return SNMPERR_GENERR;
    }
    if (when == EITHER_CONFIG || l->config_time == when) {
        if (l->parse_line) (*l->parse_line)(token, rest ? rest : (char *)"");
    }
    return SNMPERR_SUCCESS;
}

int read_config(const char *filename, struct config_line *line_handler, int when)
{
    FILE *f;
    char line[STRINGMAX], *cp;
    const char *prevfile = ns_curfile;
    int prevcount = ns_linecount;
    struct config_line *lines = line_handler;
    if (!filename) return SNMPERR_GENERR;
    f = fopen(filename, "r");
    if (!f) return SNMPERR_GENERR;
    ns_curfile = filename;
    ns_linecount = 0;
    while (fgets(line, sizeof(line), f)) {
        size_t n;
        ns_linecount++;
        n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        cp = skip_white(line);
        if (!cp) continue;
        if (*cp == '[') {
            /* "[tipo]" troca os tokens do resto do arquivo; "[tipo] token valor" vale só para a linha */
            char *e = strchr(cp, ']');
            if (!e) { config_perror("no matching ']'"); continue; }
            *e = 0;
            {
                struct config_line *sec = read_config_get_handlers(cp + 1);
                char *rest = skip_white(e + 1);
                if (!sec) { config_perror("Unknown configuration context"); continue; }
                if (rest) ns_run_line(sec, rest, when, 1);
                else lines = sec;
            }
            continue;
        }
        if (strncasecmp(cp, "includeFile", 11) == 0 && ns_isspace((unsigned char)cp[11])) {
            char fname[SNMP_MAXPATH];
            copy_nword(skip_token(cp) ? skip_token(cp) : (char *)"", fname, sizeof(fname));
            if (fname[0]) read_config(fname, lines, when);
            continue;
        }
        ns_run_line(lines, cp, when, 1);
    }
    fclose(f);
    ns_curfile = prevfile;
    ns_linecount = prevcount;
    return SNMPERR_SUCCESS;
}

int read_config_with_type(const char *filename, const char *type)
{
    struct config_line *l = read_config_get_handlers(type);
    return read_config(filename, l, EITHER_CONFIG);
}

static const char *ns_cfg_dir;
static const char *ns_persist_dir;
static const char *ns_tmp_pattern;

const char *get_configuration_directory(void)
{
    static char def[SNMP_MAXPATH];
    const char *e;
    if (ns_cfg_dir) return ns_cfg_dir;
    e = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_CONFIGURATION_DIR);
    if (e) return e;
    e = netsnmp_getenv("SNMPCONFPATH");
    if (e) return e;
    {
        const char *home = netsnmp_getenv("HOME");
        snprintf(def, sizeof(def), "%s:%s:%s%s%s", SNMPCONFPATH, SNMPSHAREPATH, SNMPLIBPATH, home ? ":" : "",
                 home ? home : "");
        if (home) {
            size_t n = strlen(def);
            snprintf(def + n, sizeof(def) - n, "/.snmp");
        }
    }
    return def;
}

void set_configuration_directory(const char *dir)
{
    if (ns_cfg_dir) free((char *)ns_cfg_dir);
    ns_cfg_dir = dir ? mos_ns13_strdup(dir) : NULL;
    netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_CONFIGURATION_DIR, dir);
}

const char *get_persistent_directory(void)
{
    const char *e;
    if (ns_persist_dir) return ns_persist_dir;
    e = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PERSISTENT_DIR);
    if (e) return e;
    e = netsnmp_getenv("SNMP_PERSISTENT_DIR");
    if (e) return e;
    return NETSNMP_PERSISTENT_DIRECTORY;
}

void set_persistent_directory(const char *dir)
{
    if (ns_persist_dir) free((char *)ns_persist_dir);
    ns_persist_dir = dir ? mos_ns13_strdup(dir) : NULL;
    netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PERSISTENT_DIR, dir);
}

const char *get_temp_file_pattern(void)
{
    const char *e;
    if (ns_tmp_pattern) return ns_tmp_pattern;
    e = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_TEMP_FILE_PATTERN);
    return e ? e : NETSNMP_TEMP_FILE_PATTERN;
}

void set_temp_file_pattern(const char *pattern)
{
    if (ns_tmp_pattern) free((char *)ns_tmp_pattern);
    ns_tmp_pattern = pattern ? mos_ns13_strdup(pattern) : NULL;
    netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_TEMP_FILE_PATTERN, pattern);
}

int read_config_files_of_type(int when, struct config_files *ctmp)
{
    char *path, *dir, *st, fn[SNMP_MAXPATH];
    int found = 0;
    const char *pd;
    if (!ctmp || !ctmp->fileHeader) return SNMPERR_GENERR;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_READ_CONFIGS)) return SNMPERR_GENERR;
    path = mos_ns13_strdup(get_configuration_directory());
    if (!path) return SNMPERR_GENERR;
    for (dir = strtok_r(path, ":", &st); dir; dir = strtok_r(NULL, ":", &st)) {
        snprintf(fn, sizeof(fn), "%s/%s.conf", dir, ctmp->fileHeader);
        if (read_config(fn, ctmp->start, when) == SNMPERR_SUCCESS) found = 1;
        snprintf(fn, sizeof(fn), "%s/%s.local.conf", dir, ctmp->fileHeader);
        if (read_config(fn, ctmp->start, when) == SNMPERR_SUCCESS) found = 1;
    }
    free(path);
    pd = get_persistent_directory();
    if (pd && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DISABLE_PERSISTENT_LOAD)) {
        snprintf(fn, sizeof(fn), "%s/%s.conf", pd, ctmp->fileHeader);
        if (read_config(fn, ctmp->start, when) == SNMPERR_SUCCESS) found = 1;
    }
    return found ? SNMPERR_SUCCESS : SNMPERR_GENERR;
}

int read_config_files(int when)
{
    struct config_files *f;
    int ret = SNMPERR_GENERR;
    for (f = ns_cfg_files; f; f = f->next)
        if (read_config_files_of_type(when, f) == SNMPERR_SUCCESS) ret = SNMPERR_SUCCESS;
    return ret;
}

static void ns_read_optional(int when)
{
    const char *opt = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OPTIONALCONFIG);
    struct config_files *f;
    if (!opt) return;
    if (*opt == '-') opt++;
    for (f = ns_cfg_files; f; f = f->next) read_config(opt, f->start, when);
}

void read_premib_configs(void)
{
    const char *opt = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OPTIONALCONFIG);
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_PRE_PREMIB_READ_CONFIG, NULL);
    if (!netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_READ_CONFIGS) || (opt && *opt == '-'))
        read_config_files(PREMIB_CONFIG);
    ns_read_optional(PREMIB_CONFIG);
    netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_HAVE_READ_PREMIB_CONFIG, 1);
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_PREMIB_READ_CONFIG, NULL);
}

void read_configs(void)
{
    const char *opt = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OPTIONALCONFIG);
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_PRE_READ_CONFIG, NULL);
    if (!netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_READ_CONFIGS) || (opt && *opt == '-'))
        read_config_files(NORMAL_CONFIG);
    ns_read_optional(NORMAL_CONFIG);
    netsnmp_config_process_memories();
    netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_HAVE_READ_CONFIG, 1);
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_READ_CONFIG, NULL);
}

int netsnmp_config(char *line)
{
    char *cp = skip_white(line);
    struct config_files *f;
    int ret = SNMPERR_GENERR;
    if (!cp) return SNMPERR_GENERR;
    if (*cp == '[') {
        char *e = strchr(cp, ']');
        struct config_line *l;
        if (!e) return SNMPERR_GENERR;
        *e = 0;
        l = read_config_get_handlers(cp + 1);
        cp = skip_white(e + 1);
        if (!l || !cp) return SNMPERR_GENERR;
        return ns_run_line(l, cp, EITHER_CONFIG, 1);
    }
    for (f = ns_cfg_files; f && ret != SNMPERR_SUCCESS; f = f->next) {
        char *dup = mos_ns13_strdup(cp);
        if (!dup) return SNMPERR_GENERR;
        ret = ns_run_line(f->start, dup, EITHER_CONFIG, 0);
        free(dup);
    }
    if (ret != SNMPERR_SUCCESS) {
        char token[STRINGMAX];
        copy_nword(cp, token, sizeof(token));
        snmp_log(LOG_WARNING, "unknown token: %s\n", token);
    }
    return ret;
}

void netsnmp_config_remember(char *line)
{
    struct read_config_memory *m, **pp;
    if (!line) return;
    m = (struct read_config_memory *)calloc(1, sizeof(*m));
    if (!m) return;
    m->line = mos_ns13_strdup(line);
    for (pp = &ns_cfg_mem; *pp; pp = &(*pp)->next)
        ;
    *pp = m;
}

void netsnmp_config_process_memories(void)
{
    struct read_config_memory *m = ns_cfg_mem;
    ns_cfg_mem = NULL;
    while (m) {
        struct read_config_memory *n = m->next;
        netsnmp_config(m->line);
        free(m->line);
        free(m);
        m = n;
    }
}

void handle_long_opt(const char *myoptarg)
{
    char *buf, *cp;
    if (!myoptarg) return;
    buf = mos_ns13_strdup(myoptarg);
    if (!buf) return;
    cp = strchr(buf, '=');
    if (cp) *cp = ' ';
    else {
        /* "--token" sozinho vale "token 1" */
        size_t n = strlen(buf);
        char *b2 = (char *)malloc(n + 3);
        if (b2) {
            memcpy(b2, buf, n);
            memcpy(b2 + n, " 1", 3);
            free(buf);
            buf = b2;
        }
    }
    netsnmp_config_remember(buf);
    free(buf);
}

void read_config_print_usage(const char *lead)
{
    struct config_files *f;
    struct config_line *l;
    if (!lead) lead = "";
    for (f = ns_cfg_files; f; f = f->next) {
        snmp_log(LOG_INFO, "%sIn %s.conf and %s.local.conf:\n", lead, f->fileHeader, f->fileHeader);
        for (l = f->start; l; l = l->next)
            if (l->help) snmp_log(LOG_INFO, "%s%s%-24s %s\n", lead, lead, l->config_token, l->help);
    }
}

/* ------------------------------------------------------------------ persistência */
void read_config_store(const char *type, const char *line)
{
    char file[SNMP_MAXPATH];
    const char *pd = get_persistent_directory();
    FILE *f;
    int old;
    if (!type || !line || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_PERSIST_STATE) ||
        netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DISABLE_PERSISTENT_SAVE))
        return;
    snprintf(file, sizeof(file), "%s/%s.conf", pd, type);
    mkdirhier(file, 0700, 1);
    old = umask(077);
    f = fopen(file, "a");
    umask(old);
    if (!f) {
        snmp_log(LOG_ERR, "read_config_store open failure on %s\n", file);
        return;
    }
    fputs(line, f);
    if (!*line || line[strlen(line) - 1] != '\n') fputs("\n", f);
    fclose(f);
}

void read_app_config_store(const char *line) { read_config_store(ns_app_type(), line); }

#define NS_MAX_BACKUPS 10

void snmp_save_persistent(const char *type)
{
    char file[SNMP_MAXPATH], old[SNMP_MAXPATH], hdr[512];
    struct stat st;
    int j;
    const char *pd = get_persistent_directory();
    if (!type || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DISABLE_PERSISTENT_SAVE)) return;
    snprintf(file, sizeof(file), "%s/%s.conf", pd, type);
    if (stat(file, &st) == 0) {
        for (j = 0; j <= NS_MAX_BACKUPS; j++) {
            snprintf(old, sizeof(old), "%s/%s.%d.conf", pd, type, j);
            if (stat(old, &st) != 0) {
                if (rename(file, old) != 0) unlink(file);
                break;
            }
        }
    }
    snprintf(hdr, sizeof(hdr),
             "#\n# Arquivo de estado persistente do net-snmp (%s), regravado pela biblioteca.\n"
             "# Não edite: a configuração normal de %s fica em SNMPCONFPATH/%s.conf.\n#\n",
             type, type, type);
    read_config_store(type, hdr);
}

void snmp_clean_persistent(const char *type)
{
    char old[SNMP_MAXPATH];
    struct stat st;
    int j;
    const char *pd = get_persistent_directory();
    if (!type) return;
    for (j = 0; j <= NS_MAX_BACKUPS; j++) {
        snprintf(old, sizeof(old), "%s/%s.%d.conf", pd, type, j);
        if (stat(old, &st) == 0) unlink(old);
    }
}

/* ------------------------------------------------------------------ dados nos arquivos */
static int ns_plain_ok(int c) { return ns_isalnum(c) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '/' || c == ':' || c == '@'; }

char *read_config_save_octet_string(char *saveto, u_char *str, size_t len)
{
    size_t i;
    if (!saveto) return NULL;
    for (i = 0; i < len && str && ns_plain_ok(str[i]); i++)
        ;
    if (len && str && i == len) {
        *saveto++ = '"';
        memcpy(saveto, str, len);
        saveto += len;
        *saveto++ = '"';
        *saveto = 0;
    } else if (str && len) {
        static const char hx[] = "0123456789ABCDEF";
        *saveto++ = '0';
        *saveto++ = 'x';
        for (i = 0; i < len; i++) {
            *saveto++ = hx[str[i] >> 4];
            *saveto++ = hx[str[i] & 0xf];
        }
        *saveto = 0;
    } else {
        *saveto++ = '"';
        *saveto++ = '"';
        *saveto = 0;
    }
    return saveto;
}

const char *read_config_read_octet_string_const(const char *readfrom, u_char **str, size_t *len)
{
    u_char *cptr;
    const char *cp;
    size_t i, ilen;
    if (!readfrom || !str || !len) return NULL;
    if (readfrom[0] == '0' && (readfrom[1] == 'x' || readfrom[1] == 'X')) {
        readfrom += 2;
        for (ilen = 0; readfrom[ilen] && !ns_isspace((unsigned char)readfrom[ilen]); ilen++)
            ;
        ilen /= 2;
        if (!*str) {
            *str = (u_char *)malloc(ilen + 1);
            if (!*str) return NULL;
        } else if (*len < ilen) {
            ilen = *len;
        }
        cptr = *str;
        for (i = 0; i < ilen; i++) {
            if (!ns_isxdigit((unsigned char)readfrom[0]) || !ns_isxdigit((unsigned char)readfrom[1])) return NULL;
            *cptr++ = (u_char)((ns_hexval(readfrom[0]) << 4) | ns_hexval(readfrom[1]));
            readfrom += 2;
        }
        *cptr = 0;
        *len = ilen;
        while (*readfrom && !ns_isspace((unsigned char)*readfrom)) readfrom++;
        return skip_white_const(readfrom);
    } else {
        char buf[SNMP_MAXBUF_NS];
        cp = copy_nword_const(readfrom, buf, sizeof(buf));
        ilen = strlen(buf);
        if (!*str) {
            *str = (u_char *)malloc(ilen + 1);
            if (!*str) return NULL;
        } else {
            if (*len && ilen >= *len) ilen = *len - 1;
        }
        memcpy(*str, buf, ilen);
        (*str)[ilen] = 0;
        *len = ilen;
        return cp;
    }
}

char *read_config_read_octet_string(const char *readfrom, u_char **str, size_t *len)
{
    return (char *)read_config_read_octet_string_const(readfrom, str, len);
}

char *read_config_save_objid(char *saveto, oid *objid, size_t len)
{
    size_t i;
    if (!saveto) return NULL;
    if (len == 0 || !objid) {
        memcpy(saveto, "NULL", 5);
        return saveto + 4;
    }
    for (i = 0; i < len; i++) saveto += sprintf_ns_u(saveto, objid[i]);
    *saveto = 0;
    return saveto;
}

const char *read_config_read_objid_const(const char *readfrom, oid **objid, size_t *len)
{
    char buf[SPRINT_MAX_LEN];
    const char *next;
    if (!readfrom || !objid || !len) return NULL;
    if (!*objid) {
        *len = MAX_OID_LEN;
        *objid = (oid *)malloc(MAX_OID_LEN * sizeof(oid));
        if (!*objid) return NULL;
    }
    if (strncmp(readfrom, "NULL", 4) == 0) {
        *len = 0;
        free(*objid);
        *objid = NULL;
        return skip_token_const(readfrom);
    }
    next = copy_nword_const(readfrom, buf, sizeof(buf));
    if (!read_objid(buf, *objid, len)) {
        *len = 0;
        return NULL;
    }
    return next;
}

char *read_config_read_objid(char *readfrom, oid **objid, size_t *len)
{
    return (char *)read_config_read_objid_const(readfrom, objid, len);
}

char *read_config_read_data(int type, char *readfrom, void *dataptr, size_t *len)
{
    char buf[SPRINT_MAX_LEN];
    if (!dataptr || !readfrom) return NULL;
    switch (type) {
    case ASN_INTEGER:
        *(int *)dataptr = (int)strtol(readfrom, NULL, 0);
        return skip_token(readfrom);
    case ASN_TIMETICKS: case ASN_UNSIGNED:
        *(unsigned *)dataptr = (unsigned)strtoul(readfrom, NULL, 0);
        return skip_token(readfrom);
    case ASN_IPADDRESS: {
        struct in_addr a;
        char *next = copy_nword(readfrom, buf, sizeof(buf));
        if (inet_pton(AF_INET, buf, &a) != 1) return NULL;
        *(in_addr_t *)dataptr = a.s_addr;
        return next;
    }
    case ASN_OCTET_STR: case ASN_BIT_STR:
        *(u_char **)dataptr = NULL;
        return read_config_read_octet_string(readfrom, (u_char **)dataptr, len);
    case ASN_OBJECT_ID:
        *(oid **)dataptr = NULL;
        return read_config_read_objid(readfrom, (oid **)dataptr, len);
    case ASN_COUNTER64: {
        char *next = copy_nword(readfrom, buf, sizeof(buf));
        read64((NS_U64 *)dataptr, buf);
        return next;
    }
    default:
        snmp_log(LOG_ERR, "read_config_read_data: unknown type %d\n", type);
        return NULL;
    }
}

char *read_config_read_memory(int type, char *readfrom, char *dataptr, size_t *len)
{
    if (!dataptr || !readfrom || !len) return NULL;
    switch (type) {
    case ASN_INTEGER:
        if (*len < sizeof(int)) return NULL;
        *(int *)dataptr = (int)strtol(readfrom, NULL, 0);
        *len = sizeof(int);
        return skip_token(readfrom);
    case ASN_COUNTER: case ASN_TIMETICKS: case ASN_UNSIGNED:
        if (*len < sizeof(unsigned)) return NULL;
        *(unsigned *)dataptr = (unsigned)strtoul(readfrom, NULL, 0);
        *len = sizeof(unsigned);
        return skip_token(readfrom);
    case ASN_OCTET_STR: case ASN_BIT_STR: {
        u_char *p = (u_char *)dataptr;
        return read_config_read_octet_string(readfrom, &p, len);
    }
    case ASN_OBJECT_ID: {
        oid *p = (oid *)dataptr;
        char *r;
        *len /= sizeof(oid);
        r = read_config_read_objid(readfrom, &p, len);
        *len *= sizeof(oid);
        return r;
    }
    case ASN_COUNTER64: {
        char buf[64];
        char *next;
        if (*len < sizeof(NS_U64)) return NULL;
        next = copy_nword(readfrom, buf, sizeof(buf));
        read64((NS_U64 *)dataptr, buf);
        *len = sizeof(NS_U64);
        return next;
    }
    default:
        return NULL;
    }
}

char *read_config_store_data_prefix(char prefix, int type, char *storeto, void *dataptr, size_t len)
{
    int n;
    if (!dataptr || !storeto) return NULL;
    switch (type) {
    case ASN_INTEGER:
        n = sprintf_ns_pi(storeto, prefix, (long)*(int *)dataptr);
        return storeto + n;
    case ASN_TIMETICKS: case ASN_UNSIGNED:
        n = sprintf_ns_pu(storeto, prefix, (u_long)*(unsigned *)dataptr);
        return storeto + n;
    case ASN_IPADDRESS: {
        char b[20];
        inet_ntop(AF_INET, dataptr, b, sizeof(b));
        if (prefix) *storeto++ = prefix;
        memcpy(storeto, b, strlen(b) + 1);
        return storeto + strlen(b);
    }
    case ASN_OCTET_STR: case ASN_BIT_STR:
        if (prefix) *storeto++ = prefix;
        return read_config_save_octet_string(storeto, *(u_char **)dataptr, len);
    case ASN_OBJECT_ID:
        if (prefix) *storeto++ = prefix;
        return read_config_save_objid(storeto, *(oid **)dataptr, len);
    case ASN_COUNTER64: {
        char b[24];
        printU64(b, (NS_U64 *)dataptr);
        if (prefix) *storeto++ = prefix;
        memcpy(storeto, b, strlen(b) + 1);
        return storeto + strlen(b);
    }
    default:
        return NULL;
    }
}

char *read_config_store_data(int type, char *storeto, void *dataptr, size_t *len)
{
    return read_config_store_data_prefix(' ', type, storeto, dataptr, len ? *len : 0);
}

/* ------------------------------------------------------------------ snmp_enum.h */
static struct snmp_enum_list ***ns_se_lists;
typedef struct ns_se_slist {
    char *name;
    struct snmp_enum_list *list;
    struct ns_se_slist *next;
} ns_se_slist;
static ns_se_slist *ns_se_slists;

int init_snmp_enum(const char *type)
{
    int i;
    if (!ns_se_lists) {
        ns_se_lists = (struct snmp_enum_list ***)calloc(SE_MAX_IDS, sizeof(*ns_se_lists));
        if (!ns_se_lists) return SE_NOMEM;
    }
    for (i = 0; i < SE_MAX_IDS; i++)
        if (!ns_se_lists[i]) {
            ns_se_lists[i] = (struct snmp_enum_list **)calloc(SE_MAX_SUBIDS, sizeof(struct snmp_enum_list *));
            if (!ns_se_lists[i]) return SE_NOMEM;
        }
    if (type) register_config_handler(type, "enum", se_read_conf, NULL, NULL);
    return SE_OK;
}

struct snmp_enum_list *se_find_list(unsigned int major, unsigned int minor)
{
    if (!ns_se_lists || major >= SE_MAX_IDS || minor >= SE_MAX_SUBIDS || !ns_se_lists[major]) return NULL;
    return ns_se_lists[major][minor];
}

int se_store_in_list(struct snmp_enum_list *n, unsigned int major, unsigned int minor)
{
    if (major >= SE_MAX_IDS || minor >= SE_MAX_SUBIDS) return SE_NOMEM;
    if (!ns_se_lists && init_snmp_enum(NULL) != SE_OK) return SE_NOMEM;
    if (ns_se_lists[major][minor]) return SE_ALREADY_THERE;
    ns_se_lists[major][minor] = n;
    return SE_OK;
}

int se_find_value_in_list(struct snmp_enum_list *list, const char *label)
{
    if (!label) return SE_DNE;
    for (; list; list = list->next)
        if (list->label && strcmp(list->label, label) == 0) return list->value;
    return SE_DNE;
}

int se_find_free_value_in_list(struct snmp_enum_list *list)
{
    int maxv = 0;
    if (!list) return SE_DNE;
    for (; list; list = list->next)
        if (list->value > maxv) maxv = list->value;
    return maxv + 1;
}

char *se_find_label_in_list(struct snmp_enum_list *list, int value)
{
    for (; list; list = list->next)
        if (list->value == value) return list->label;
    return NULL;
}

int se_add_pair_to_list(struct snmp_enum_list **list, char *label, int value)
{
    struct snmp_enum_list *l, *last = NULL;
    if (!list) return SE_DNE;
    for (l = *list; l; l = l->next) {
        if (l->value == value) {
            free(label);
            return SE_ALREADY_THERE;
        }
        last = l;
    }
    l = (struct snmp_enum_list *)calloc(1, sizeof(*l));
    if (!l) { free(label); return SE_NOMEM; }
    l->label = label;
    l->value = value;
    if (last) last->next = l;
    else *list = l;
    return SE_OK;
}

int se_find_value(unsigned int major, unsigned int minor, const char *label)
{
    return se_find_value_in_list(se_find_list(major, minor), label);
}

int se_find_free_value(unsigned int major, unsigned int minor) { return se_find_free_value_in_list(se_find_list(major, minor)); }

char *se_find_label(unsigned int major, unsigned int minor, int value)
{
    return se_find_label_in_list(se_find_list(major, minor), value);
}

int se_add_pair(unsigned int major, unsigned int minor, char *label, int value)
{
    struct snmp_enum_list *l = se_find_list(major, minor);
    int created = !l, r;
    if (major >= SE_MAX_IDS || minor >= SE_MAX_SUBIDS) { free(label); return SE_NOMEM; }
    if (!ns_se_lists && init_snmp_enum(NULL) != SE_OK) { free(label); return SE_NOMEM; }
    r = se_add_pair_to_list(&l, label, value);
    if (created) ns_se_lists[major][minor] = l;
    return r;
}

static ns_se_slist *ns_se_slist_get(const char *name, int create)
{
    ns_se_slist *s;
    if (!name) return NULL;
    for (s = ns_se_slists; s; s = s->next)
        if (strcmp(s->name, name) == 0) return s;
    if (!create) return NULL;
    s = (ns_se_slist *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->name = mos_ns13_strdup(name);
    s->next = ns_se_slists;
    ns_se_slists = s;
    return s;
}

struct snmp_enum_list *se_find_slist(const char *listname)
{
    ns_se_slist *s = ns_se_slist_get(listname, 0);
    return s ? s->list : NULL;
}

char *se_find_label_in_slist(const char *listname, int value) { return se_find_label_in_list(se_find_slist(listname), value); }
int se_find_value_in_slist(const char *listname, const char *label) { return se_find_value_in_list(se_find_slist(listname), label); }
int se_find_free_value_in_slist(const char *listname) { return se_find_free_value_in_list(se_find_slist(listname)); }

int se_add_pair_to_slist(const char *listname, char *label, int value)
{
    ns_se_slist *s = ns_se_slist_get(listname, 1);
    if (!s) { free(label); return SE_NOMEM; }
    return se_add_pair_to_list(&s->list, label, value);
}

static void ns_se_free_list(struct snmp_enum_list *l)
{
    while (l) {
        struct snmp_enum_list *n = l->next;
        free(l->label);
        free(l);
        l = n;
    }
}

void se_clear_slist(const char *listname)
{
    ns_se_slist *s = ns_se_slist_get(listname, 0);
    if (!s) return;
    ns_se_free_list(s->list);
    s->list = NULL;
}

void clear_snmp_enum(void)
{
    int i, j;
    ns_se_slist *s, *n;
    for (s = ns_se_slists; s; s = n) {
        n = s->next;
        ns_se_free_list(s->list);
        free(s->name);
        free(s);
    }
    ns_se_slists = NULL;
    if (ns_se_lists) {
        for (i = 0; i < SE_MAX_IDS; i++) {
            if (!ns_se_lists[i]) continue;
            for (j = 0; j < SE_MAX_SUBIDS; j++) ns_se_free_list(ns_se_lists[i][j]);
            free(ns_se_lists[i]);
        }
        free(ns_se_lists);
        ns_se_lists = NULL;
    }
}

void se_store_enum_list(struct snmp_enum_list *new_list, const char *token, const char *type)
{
    char line[2048];
    size_t o;
    struct snmp_enum_list *l;
    int len;
    if (!token || !type) return;
    o = (size_t)snprintf(line, sizeof(line), "enum %s", token);
    for (l = new_list; l; l = l->next) {
        len = snprintf(line + o, sizeof(line) - o, " %d:%s", l->value, l->label ? l->label : "");
        if (len < 0 || o + (size_t)len >= sizeof(line) - 1) {
            /* linha cheia: grava e continua numa nova */
            read_config_store(type, line);
            o = (size_t)snprintf(line, sizeof(line), "enum %s", token);
            len = snprintf(line + o, sizeof(line) - o, " %d:%s", l->value, l->label ? l->label : "");
        }
        o += (size_t)len;
    }
    read_config_store(type, line);
}

void se_store_list(unsigned int major, unsigned int minor, const char *type)
{
    char token[32];
    snprintf(token, sizeof(token), "%u:%u", major, minor);
    se_store_enum_list(se_find_list(major, minor), token, type);
}

void se_store_slist(const char *listname, const char *type) { se_store_enum_list(se_find_slist(listname), listname, type); }

int se_store_slist_callback(int majorID, int minorID, void *serverargs, void *clientargs)
{
    ns_se_slist *s;
    const char *type = clientargs ? (const char *)clientargs : ns_app_type();
    for (s = ns_se_slists; s; s = s->next) se_store_enum_list(s->list, s->name, type);
    return SNMPERR_SUCCESS;
}

void se_read_conf(const char *word, char *cptr)
{
    char e[SPRINT_MAX_LEN], *cp;
    unsigned major = 0, minor = 0;
    int is_ids;
    if (!cptr) return;
    cptr = copy_nword(cptr, e, sizeof(e));
    is_ids = sscanf_ns_pair(e, &major, &minor);
    while (cptr) {
        char pair[SPRINT_MAX_LEN];
        int value;
        cptr = copy_nword(cptr, pair, sizeof(pair));
        cp = strchr(pair, ':');
        if (!cp) {
            config_perror("Bad enum format: value:label expected");
            return;
        }
        *cp++ = 0;
        value = atoi(pair);
        if (is_ids) se_add_pair(major, minor, mos_ns13_strdup(cp), value);
        else se_add_pair_to_slist(e, mos_ns13_strdup(cp), value);
    }
}

/* ------------------------------------------------------------------ snmp_service.h */
typedef struct ns_defdom {
    char *app;
    char **domains;
    struct ns_defdom *next;
} ns_defdom;
typedef struct ns_deftgt {
    char *app, *domain, *target;
    struct ns_deftgt *next;
} ns_deftgt;
static ns_defdom *ns_defdoms;
static ns_deftgt *ns_deftgts;

static void ns_free_strv(char **v)
{
    char **p;
    if (!v) return;
    for (p = v; *p; p++) free(*p);
    free(v);
}

int netsnmp_register_default_domain(const char *application, const char *domain)
{
    ns_defdom *d, **pp;
    char *dup, *t, *st, **v;
    int n = 0;
    if (!application) return 1;
    for (pp = &ns_defdoms; (d = *pp); pp = &d->next)
        if (strcmp(d->app, application) == 0) break;
    if (!domain) {
        if (d) {
            *pp = d->next;
            free(d->app);
            ns_free_strv(d->domains);
            free(d);
        }
        return 0;
    }
    v = (char **)calloc(17, sizeof(char *));
    if (!v) return 1;
    dup = mos_ns13_strdup(domain);
    for (t = strtok_r(dup, " \t,", &st); t && n < 16; t = strtok_r(NULL, " \t,", &st)) v[n++] = mos_ns13_strdup(t);
    free(dup);
    if (!d) {
        d = (ns_defdom *)calloc(1, sizeof(*d));
        if (!d) { ns_free_strv(v); return 1; }
        d->app = mos_ns13_strdup(application);
        d->next = ns_defdoms;
        ns_defdoms = d;
    } else {
        ns_free_strv(d->domains);
    }
    d->domains = v;
    return 0;
}

const char *const *netsnmp_lookup_default_domains(const char *application)
{
    ns_defdom *d;
    if (!application) return NULL;
    for (d = ns_defdoms; d; d = d->next)
        if (strcmp(d->app, application) == 0) return (const char *const *)d->domains;
    return NULL;
}

const char *netsnmp_lookup_default_domain(const char *application)
{
    const char *const *v = netsnmp_lookup_default_domains(application);
    return v ? v[0] : NULL;
}

void netsnmp_clear_default_domain(void)
{
    while (ns_defdoms) {
        ns_defdom *d = ns_defdoms;
        ns_defdoms = d->next;
        free(d->app);
        ns_free_strv(d->domains);
        free(d);
    }
}

int netsnmp_register_default_target(const char *application, const char *domain, const char *target)
{
    ns_deftgt *t, **pp;
    if (!application || !domain) return 1;
    for (pp = &ns_deftgts; (t = *pp); pp = &t->next)
        if (strcmp(t->app, application) == 0 && strcmp(t->domain, domain) == 0) break;
    if (!target) {
        if (t) {
            *pp = t->next;
            free(t->app); free(t->domain); free(t->target); free(t);
        }
        return 0;
    }
    if (!t) {
        t = (ns_deftgt *)calloc(1, sizeof(*t));
        if (!t) return 1;
        t->app = mos_ns13_strdup(application);
        t->domain = mos_ns13_strdup(domain);
        t->next = ns_deftgts;
        ns_deftgts = t;
    } else {
        free(t->target);
    }
    t->target = mos_ns13_strdup(target);
    return 0;
}

const char *netsnmp_lookup_default_target(const char *application, const char *domain)
{
    ns_deftgt *t;
    if (!application || !domain) return NULL;
    for (t = ns_deftgts; t; t = t->next)
        if (strcmp(t->app, application) == 0 && strcmp(t->domain, domain) == 0) return t->target;
    return NULL;
}

void netsnmp_clear_default_target(void)
{
    while (ns_deftgts) {
        ns_deftgt *t = ns_deftgts;
        ns_deftgts = t->next;
        free(t->app); free(t->domain); free(t->target); free(t);
    }
}

static void ns_parse_defdomain(const char *token, char *line)
{
    char app[256];
    char *rest = copy_nword(line, app, sizeof(app));
    if (!rest) { config_perror("defDomain: application domain expected"); return; }
    netsnmp_register_default_domain(app, rest);
}

static void ns_parse_deftarget(const char *token, char *line)
{
    char app[256], dom[256], tgt[1024];
    char *rest = copy_nword(line, app, sizeof(app));
    if (!rest) { config_perror("defTarget: application domain target expected"); return; }
    rest = copy_nword(rest, dom, sizeof(dom));
    if (!rest) { config_perror("defTarget: target expected"); return; }
    copy_nword(rest, tgt, sizeof(tgt));
    netsnmp_register_default_target(app, dom, tgt);
}

void netsnmp_register_service_handlers(void)
{
    register_prenetsnmp_mib_handler("snmp:snmpd", "defDomain", ns_parse_defdomain, netsnmp_clear_default_domain, "application domain");
    register_prenetsnmp_mib_handler("snmp:snmpd", "defTarget", ns_parse_deftarget, netsnmp_clear_default_target, "application domain target");
}

/* ------------------------------------------------------------------ ucd_compat.h */
void snmp_set_quick_print(int val) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT, val); }
int snmp_get_quick_print(void) { return netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT); }
void snmp_set_dump_packet(int val) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET, val); }
int snmp_get_dump_packet(void) { return netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET); }
void snmp_set_random_access(int val) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS, val); }
int snmp_get_random_access(void) { return netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS); }
void snmp_set_mib_comment_term(int val) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM, val); }
void snmp_set_mib_parse_label(int val) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL, val); }

void snmp_set_full_objid(int val)
{
    if (val) netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_FULL);
}

int snmp_get_full_objid(void)
{
    return netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT) == NETSNMP_OID_OUTPUT_FULL;
}

void snmp_set_suffix_only(int val)
{
    if (val == 1) netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_SUFFIX);
    else if (val == 2) netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_MODULE);
    else netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, 0);
}

int snmp_get_suffix_only(void)
{
    return netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT) == NETSNMP_OID_OUTPUT_SUFFIX;
}

/* ------------------------------------------------------------------ snmp-tc.h */
char check_rowstatus_transition(int old_value, int new_value)
{
    switch (new_value) {
    case SNMP_ROW_ACTIVE: case SNMP_ROW_NOTINSERVICE:
        if (old_value != SNMP_ROW_NOTINSERVICE && old_value != SNMP_ROW_ACTIVE && old_value != SNMP_ROW_NOTREADY)
            return SNMP_ERR_INCONSISTENTVALUE;
        break;
    case SNMP_ROW_NOTREADY:
        return SNMP_ERR_WRONGVALUE;
    case SNMP_ROW_CREATEANDGO: case SNMP_ROW_CREATEANDWAIT:
        if (old_value != SNMP_ROW_NONEXISTENT) return SNMP_ERR_INCONSISTENTVALUE;
        break;
    case SNMP_ROW_DESTROY:
        break;
    default:
        return SNMP_ERR_WRONGVALUE;
    }
    return SNMP_ERR_NOERROR;
}

char check_storage_transition(int old_value, int new_value)
{
    if (old_value == SNMP_STORAGE_PERMANENT || old_value == SNMP_STORAGE_READONLY) {
        if (old_value == new_value) return SNMP_ERR_NOERROR;
        return SNMP_ERR_INCONSISTENTVALUE;
    }
    switch (new_value) {
    case SNMP_STORAGE_OTHER: case SNMP_STORAGE_VOLATILE: case SNMP_STORAGE_NONVOLATILE:
        return SNMP_ERR_NOERROR;
    case SNMP_STORAGE_PERMANENT: case SNMP_STORAGE_READONLY:
        return SNMP_ERR_INCONSISTENTVALUE;
    default:
        return SNMP_ERR_WRONGVALUE;
    }
}

char check_rowstatus_with_storagetype_transition(int old_value, int new_value, int old_storage)
{
    if (new_value == SNMP_ROW_DESTROY && (old_storage == SNMP_STORAGE_PERMANENT || old_storage == SNMP_STORAGE_READONLY))
        return SNMP_ERR_WRONGVALUE;
    return check_rowstatus_transition(old_value, new_value);
}

int netsnmp_dateandtime_set_buf_from_vars(u_char *buf, size_t *bufsize, u_short y, u_char mon, u_char d, u_char h, u_char min,
                                          u_char s, u_char deci_seconds, int utc_offset_direction, u_char utc_offset_hours,
                                          u_char utc_offset_minutes)
{
    if (!buf || !bufsize || *bufsize < 8) return SNMPERR_GENERR;
    buf[0] = (u_char)(y >> 8);
    buf[1] = (u_char)y;
    buf[2] = mon;
    buf[3] = d;
    buf[4] = h;
    buf[5] = min;
    buf[6] = s;
    buf[7] = deci_seconds;
    if (*bufsize >= 11 && utc_offset_direction) {
        buf[8] = (u_char)(utc_offset_direction < 0 ? '-' : '+');
        buf[9] = utc_offset_hours;
        buf[10] = utc_offset_minutes;
        *bufsize = 11;
    } else {
        *bufsize = 8;
    }
    return SNMPERR_SUCCESS;
}

u_char *date_n_time(const time_t *when, size_t *length)
{
    static u_char string[11];
    struct tm tm;
    time_t t;
    if (!when || *when == 0) {
        memset(string, 0, 8);
        string[0] = 0;
        string[1] = 0;
        string[2] = 1;
        string[3] = 1;
        if (length) *length = 8;
        return string;
    }
    t = *when;
    localtime_r(&t, &tm);
    string[0] = (u_char)((tm.tm_year + 1900) >> 8);
    string[1] = (u_char)(tm.tm_year + 1900);
    string[2] = (u_char)(tm.tm_mon + 1);
    string[3] = (u_char)tm.tm_mday;
    string[4] = (u_char)tm.tm_hour;
    string[5] = (u_char)tm.tm_min;
    string[6] = (u_char)(tm.tm_sec > 59 ? 59 : tm.tm_sec);
    string[7] = 0;
    {
        long off = tm.tm_gmtoff;
        string[8] = (u_char)(off < 0 ? '-' : '+');
        if (off < 0) off = -off;
        string[9] = (u_char)(off / 3600);
        string[10] = (u_char)((off % 3600) / 60);
    }
    if (length) *length = 11;
    return string;
}

time_t ctime_to_timet(const char *str)
{
    static const char *meses[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    struct tm tm;
    int i;
    const char *p;
    if (!str || strlen(str) < 24) return 0;
    memset(&tm, 0, sizeof(tm));
    /* formato do ctime(): "Www Mmm dd hh:mm:ss yyyy" */
    tm.tm_mon = -1;
    for (i = 0; i < 12; i++)
        if (strncmp(str + 4, meses[i], 3) == 0) tm.tm_mon = i;
    if (tm.tm_mon < 0) return 0;
    p = str + 8;
    tm.tm_mday = atoi(p);
    tm.tm_hour = atoi(str + 11);
    tm.tm_min = atoi(str + 14);
    tm.tm_sec = atoi(str + 17);
    tm.tm_year = atoi(str + 20) - 1900;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

/* ------------------------------------------------------------------ check_varbind.h */
int netsnmp_check_vb_type(const netsnmp_variable_list *var, int type)
{
    if (!var) return SNMP_ERR_GENERR;
    return var->type != type ? SNMP_ERR_WRONGTYPE : SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_size(const netsnmp_variable_list *var, size_t size)
{
    if (!var) return SNMP_ERR_GENERR;
    return var->val_len != size ? SNMP_ERR_WRONGLENGTH : SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_max_size(const netsnmp_variable_list *var, size_t size)
{
    if (!var) return SNMP_ERR_GENERR;
    return var->val_len > size ? SNMP_ERR_WRONGLENGTH : SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_range(const netsnmp_variable_list *var, size_t low, size_t high)
{
    if (!var || !var->val.integer) return SNMP_ERR_GENERR;
    if (*var->val.integer < (long)low || *var->val.integer > (long)high) return SNMP_ERR_WRONGVALUE;
    return SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_size_range(const netsnmp_variable_list *var, size_t low, size_t high)
{
    if (!var) return SNMP_ERR_GENERR;
    return (var->val_len < low || var->val_len > high) ? SNMP_ERR_WRONGLENGTH : SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_type_and_size(const netsnmp_variable_list *var, int type, size_t size)
{
    int rc = netsnmp_check_vb_type(var, type);
    return rc ? rc : netsnmp_check_vb_size(var, size);
}

int netsnmp_check_vb_type_and_max_size(const netsnmp_variable_list *var, int type, size_t size)
{
    int rc = netsnmp_check_vb_type(var, type);
    return rc ? rc : netsnmp_check_vb_max_size(var, size);
}

int netsnmp_check_vb_oid(const netsnmp_variable_list *var)
{
    return netsnmp_check_vb_type_and_max_size(var, ASN_OBJECT_ID, MAX_OID_LEN * sizeof(oid));
}

int netsnmp_check_vb_int(const netsnmp_variable_list *var) { return netsnmp_check_vb_type_and_size(var, ASN_INTEGER, sizeof(long)); }
int netsnmp_check_vb_uint(const netsnmp_variable_list *var) { return netsnmp_check_vb_type_and_size(var, ASN_UNSIGNED, sizeof(long)); }

int netsnmp_check_vb_int_range(const netsnmp_variable_list *var, int low, int high)
{
    int rc = netsnmp_check_vb_int(var);
    if (rc) return rc;
    if (*var->val.integer < low || *var->val.integer > high) return SNMP_ERR_WRONGVALUE;
    return SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_truthvalue(const netsnmp_variable_list *var) { return netsnmp_check_vb_int_range(var, 1, 2); }

int netsnmp_check_vb_rowstatus_value(const netsnmp_variable_list *var)
{
    int rc = netsnmp_check_vb_int_range(var, SNMP_ROW_NONEXISTENT, SNMP_ROW_DESTROY);
    if (rc) return rc;
    if (*var->val.integer == SNMP_ROW_NOTREADY || *var->val.integer == SNMP_ROW_NONEXISTENT) return SNMP_ERR_WRONGVALUE;
    return SNMP_ERR_NOERROR;
}

int netsnmp_check_vb_rowstatus(const netsnmp_variable_list *var, int old_value)
{
    int rc = netsnmp_check_vb_rowstatus_value(var);
    if (rc) return rc;
    return check_rowstatus_transition(old_value, (int)*var->val.integer);
}

int netsnmp_check_vb_rowstatus_with_storagetype(const netsnmp_variable_list *var, int old_value, int old_storage)
{
    int rc = netsnmp_check_vb_rowstatus_value(var);
    if (rc) return rc;
    return check_rowstatus_with_storagetype_transition(old_value, (int)*var->val.integer, old_storage);
}

int netsnmp_check_vb_storagetype(const netsnmp_variable_list *var, int old_value)
{
    int rc = netsnmp_check_vb_int_range(var, SNMP_STORAGE_NONE, SNMP_STORAGE_READONLY);
    if (rc) return rc;
    return check_storage_transition(old_value, (int)*var->val.integer);
}

/* ------------------------------------------------------------------ snmp.h: uptime_string, xdump */
char *uptime_string_n(u_long timeticks, char *buf, size_t buflen)
{
    int centisecs, seconds, minutes, hours, days;
    if (!buf || !buflen) return buf;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS)) {
        snprintf(buf, buflen, "%lu", timeticks);
        return buf;
    }
    centisecs = (int)(timeticks % 100);
    timeticks /= 100;
    days = (int)(timeticks / (60 * 60 * 24));
    timeticks %= (60 * 60 * 24);
    hours = (int)(timeticks / (60 * 60));
    timeticks %= (60 * 60);
    minutes = (int)(timeticks / 60);
    seconds = (int)(timeticks % 60);
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT))
        snprintf(buf, buflen, "%d:%d:%02d:%02d.%02d", days, hours, minutes, seconds, centisecs);
    else if (days == 0)
        snprintf(buf, buflen, "%d:%02d:%02d.%02d", hours, minutes, seconds, centisecs);
    else if (days == 1)
        snprintf(buf, buflen, "%d day, %d:%02d:%02d.%02d", days, hours, minutes, seconds, centisecs);
    else
        snprintf(buf, buflen, "%d days, %d:%02d:%02d.%02d", days, hours, minutes, seconds, centisecs);
    return buf;
}

char *uptime_string(u_long timeticks, char *buf) { return uptime_string_n(timeticks, buf, 40); }

void xdump(const void *data, size_t length, const char *prefix)
{
    const u_char *cp = (const u_char *)data;
    size_t col, count;
    char line[160];
    if (!prefix) prefix = "";
    for (count = 0; count < length; count += 16) {
        size_t o = (size_t)snprintf(line, sizeof(line), "%s%.4d: ", prefix, (int)count);
        for (col = 0; col < 16 && count + col < length; col++) {
            o += (size_t)snprintf(line + o, sizeof(line) - o, "%02X ", cp[count + col]);
            if (col % 4 == 3) o += (size_t)snprintf(line + o, sizeof(line) - o, " ");
        }
        for (; col < 16; col++) {
            o += (size_t)snprintf(line + o, sizeof(line) - o, "   ");
            if (col % 4 == 3) o += (size_t)snprintf(line + o, sizeof(line) - o, " ");
        }
        o += (size_t)snprintf(line + o, sizeof(line) - o, "  ");
        for (col = 0; col < 16 && count + col < length && o < sizeof(line) - 2; col++)
            line[o++] = ns_isprint(cp[count + col]) ? (char)cp[count + col] : '.';
        line[o] = 0;
        snmp_log(LOG_DEBUG, "%s\n", line);
    }
}
