/*
 * mOS libSystem — libnetsnmp.25: saída de OIDs e valores (mib.h, mib_api.h, varbind_api.h):
 * sprint_realloc_*, snprint_*, print_* e fprint_*, com os formatos -O (módulo, sufixo, completo, numérico,
 * UCD), DISPLAY-HINT de RFC 2579 e as enumerações da MIB. Escrito a partir das assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

#define NS_DS(b) netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_##b)
#define NS_CAT(s) do { if (!snmp_strcat(buf, buf_len, out_len, allow_realloc, (const u_char *)(s))) return 0; } while (0)
#define NS_CATF(...) do { if (!mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, __VA_ARGS__)) return 0; } while (0)

/* ------------------------------------------------------------------ OIDs */
static int ns_oid_format(void)
{
    int f = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT);
    if (!f) f = NETSNMP_OID_OUTPUT_MODULE;
    return f;
}

static int ns_printable(const u_char *s, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++)
        if (!ns_isprint(s[i])) return 0;
    return 1;
}

/* índices das colunas de tabela, a partir do INDEX da linha */
static int ns_print_index(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, struct tree *tp,
                          const oid *rest, size_t restlen)
{
    struct index_list *ix;
    struct tree *entry = tp->parent;
    int extended = NS_DS(EXTENDED_INDEX);
    if (!entry || !entry->indexes) return -1;
    if (entry->augments && !entry->indexes) return -1;
    for (ix = entry->indexes; ix; ix = ix->next) {
        struct tree *it = find_node(ix->ilabel, NULL);
        int last = ix->next == NULL;
        size_t n, i;
        if (!it || !restlen) return -1;
        switch (it->type) {
        case TYPE_OCTETSTR:
            if (ix->isimplied && last) n = restlen;
            else {
                n = rest[0];
                rest++;
                restlen--;
            }
            if (n > restlen) return -1;
            {
                u_char tmp[MAX_OID_LEN];
                for (i = 0; i < n; i++) {
                    if (rest[i] > 255) return -1;
                    tmp[i] = (u_char)rest[i];
                }
                if (!ns_printable(tmp, n)) return -1;
                if (extended) NS_CAT("[");
                else NS_CAT(".");
                NS_CAT(ix->isimplied ? "'" : "\"");
                for (i = 0; i < n; i++) {
                    char c[3] = {0, 0, 0};
                    if ((tmp[i] == '"' || tmp[i] == '\\') && NS_DS(ESCAPE_QUOTES)) {
                        c[0] = '\\';
                        c[1] = (char)tmp[i];
                    } else {
                        c[0] = (char)tmp[i];
                    }
                    NS_CAT(c);
                }
                NS_CAT(ix->isimplied ? "'" : "\"");
                if (extended) NS_CAT("]");
            }
            rest += n;
            restlen -= n;
            break;
        case TYPE_IPADDR:
            if (restlen < 4) return -1;
            NS_CATF(extended ? "[%lu.%lu.%lu.%lu]" : ".%lu.%lu.%lu.%lu", rest[0], rest[1], rest[2], rest[3]);
            rest += 4;
            restlen -= 4;
            break;
        case TYPE_OBJID:
            return -1;
        default:
            if (extended) NS_CATF("[%lu]", rest[0]);
            else NS_CATF(".%lu", rest[0]);
            rest++;
            restlen--;
            break;
        }
    }
    for (; restlen; rest++, restlen--) NS_CATF(".%lu", *rest);
    return 1;
}

struct tree *netsnmp_sprint_realloc_objid_tree(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc,
                                               int *buf_overflow, const oid *objid, size_t objidlen)
{
    struct tree *head = mos_ns13_tree_head(), *tp = NULL, *level = head, *path[MAX_OID_LEN];
    size_t depth = 0, i;
    int fmt = ns_oid_format(), ok = 1;
    if (buf_overflow) *buf_overflow = 0;
    if (!head) {
        netsnmp_init_mib_internals();
        head = level = mos_ns13_tree_head();
    }
    /* desce enquanto os sub-ids casam com nós */
    for (i = 0; i < objidlen && i < MAX_OID_LEN; i++) {
        struct tree *c;
        for (c = level; c && c->subid != objid[i]; c = c->next_peer)
            ;
        if (!c) break;
        path[depth++] = c;
        tp = c;
        level = c->child_list;
    }
    if (!*buf && allow_realloc) {
        if (!snmp_realloc(buf, buf_len)) {
            if (buf_overflow) *buf_overflow = 1;
            return tp;
        }
        (*buf)[0] = 0;
    }
    if (fmt == NETSNMP_OID_OUTPUT_NONE) return tp;
    if (fmt == NETSNMP_OID_OUTPUT_NUMERIC || NS_DS(PRINT_NUMERIC_OIDS) || !tp) {
        for (i = 0; i < objidlen && ok; i++) ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, ".%lu", objid[i]);
        if (!ok && buf_overflow) *buf_overflow = 1;
        return tp;
    }
    switch (fmt) {
    case NETSNMP_OID_OUTPUT_FULL:
        for (i = 0; i < depth && ok; i++) ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, ".%s", path[i]->label);
        break;
    case NETSNMP_OID_OUTPUT_UCD: {
        /* abaixo de mib-2 tira o prefixo .iso.org.dod.internet.mgmt.mib-2 */
        static const oid mib2[] = {1, 3, 6, 1, 2, 1};
        size_t start = 0;
        if (depth > 6 && objidlen > 6 && !snmp_oid_compare(objid, 6, mib2, 6)) start = 6;
        for (i = start; i < depth && ok; i++)
            ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, "%s%s", (i == start && start) ? "" : ".", path[i]->label);
        break;
    }
    case NETSNMP_OID_OUTPUT_SUFFIX:
        ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, "%s", tp->label);
        break;
    default: {
        char mod[256];
        struct module *m = find_module(tp->modid);
        if (m) snprintf(mod, sizeof(mod), "%s", m->name);
        else module_name(tp->modid, mod);
        ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, "%s::%s", mod, tp->label);
        break;
    }
    }
    if (ok && depth < objidlen) {
        int r = -1;
        if (!NS_DS(DONT_BREAKDOWN_OIDS) && tp->parent && tp->parent->indexes && fmt != NETSNMP_OID_OUTPUT_FULL) {
            size_t save = *out_len;
            r = ns_print_index(buf, buf_len, out_len, allow_realloc, tp, objid + depth, objidlen - depth);
            if (r <= 0) {
                *out_len = save;
                if (*buf) (*buf)[save] = 0;
                if (r == 0) ok = 0;
            }
        }
        if (r < 0)
            for (i = depth; i < objidlen && ok; i++) ok = mos_ns13_appendf(buf, buf_len, out_len, allow_realloc, ".%lu", objid[i]);
    }
    if (!ok && buf_overflow) *buf_overflow = 1;
    return tp;
}

void netsnmp_sprint_realloc_objid(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, int *buf_overflow,
                                  const oid *objid, size_t objidlen)
{
    netsnmp_sprint_realloc_objid_tree(buf, buf_len, out_len, allow_realloc, buf_overflow, objid, objidlen);
}

int sprint_realloc_objid(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const oid *objid, size_t objidlen)
{
    int ovf = 0;
    netsnmp_sprint_realloc_objid_tree(buf, buf_len, out_len, allow_realloc, &ovf, objid, objidlen);
    return !ovf;
}

int snprint_objid(char *buf, size_t buf_len, const oid *objid, size_t objidlen)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_objid((u_char **)&buf, &buf_len, &out_len, 0, objid, objidlen)) return (int)out_len;
    return -1;
}

void fprint_objid(FILE *f, const oid *objid, size_t objidlen)
{
    u_char *buf = NULL;
    size_t buf_len = 256, out_len = 0;
    int ovf = 0;
    buf = (u_char *)calloc(buf_len, 1);
    if (!buf) {
        fprintf(f, "[TRUNCATED]\n");
        return;
    }
    netsnmp_sprint_realloc_objid_tree(&buf, &buf_len, &out_len, 1, &ovf, objid, objidlen);
    if (ovf) fprintf(f, "%s [TRUNCATED]\n", buf);
    else fprintf(f, "%s\n", buf);
    free(buf);
}

void print_objid(const oid *objid, size_t objidlen) { fprint_objid(NS_STDOUT, objid, objidlen); }

/* ------------------------------------------------------------------ cadeias */
int sprint_realloc_hexstring(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const u_char *cp, size_t len)
{
    const u_char *tp;
    size_t lenleft;
    for (; len >= 16; len -= 16) {
        int i;
        for (i = 0; i < 16; i++) NS_CATF("%02X ", cp[i]);
        if (NS_DS(PRINT_HEX_TEXT)) {
            NS_CAT("  [");
            for (tp = cp; tp < cp + 16; tp++) {
                char c[2] = {ns_isprint(*tp) ? (char)*tp : '.', 0};
                NS_CAT(c);
            }
            NS_CAT("]");
        }
        cp += 16;
        if (len > 16) NS_CAT("\n");
    }
    if (len > 0) {
        for (lenleft = len, tp = cp; lenleft; lenleft--, tp++) NS_CATF("%02X ", *tp);
        if (NS_DS(PRINT_HEX_TEXT)) {
            NS_CAT("  [");
            for (tp = cp; tp < cp + len; tp++) {
                char c[2] = {ns_isprint(*tp) ? (char)*tp : '.', 0};
                NS_CAT(c);
            }
            NS_CAT("]");
        }
    }
    return 1;
}

int snprint_hexstring(char *buf, size_t buf_len, const u_char *cp, size_t len)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_hexstring((u_char **)&buf, &buf_len, &out_len, 0, cp, len)) return (int)out_len;
    return -1;
}

int sprint_realloc_asciistring(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const u_char *cp, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++) {
        char c[3] = {0, 0, 0};
        if (ns_isprint(cp[i]) || ns_isspace(cp[i])) {
            if (cp[i] == '\\' || cp[i] == '"') {
                c[0] = '\\';
                c[1] = (char)cp[i];
            } else {
                c[0] = (char)cp[i];
            }
        } else {
            c[0] = '.';
        }
        NS_CAT(c);
    }
    return 1;
}

int snprint_asciistring(char *buf, size_t buf_len, const u_char *cp, size_t len)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_asciistring((u_char **)&buf, &buf_len, &out_len, 0, cp, len)) return (int)out_len;
    return -1;
}

static int ns_units(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *units)
{
    if (units && !NS_DS(DONT_PRINT_UNITS)) {
        NS_CAT(" ");
        NS_CAT(units);
    }
    return 1;
}

static int ns_wrong_type(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *should,
                         const netsnmp_variable_list *var)
{
    if (!NS_DS(QUICKE_PRINT)) NS_CATF("Wrong Type (should be %s): ", should);
    return sprint_realloc_by_type(buf, buf_len, out_len, allow_realloc, var, NULL, NULL, NULL);
}

/* DISPLAY-HINT de cadeia (RFC 2579 3.1) */
static int ns_octet_hint(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const char *hint,
                         const u_char *cp, size_t len)
{
    const u_char *ecp = cp + len;
    const char *h = hint;
    while (cp < ecp) {
        int repeat = 1, width = 0;
        char code, separ = 0, term = 0;
        if (!*h) h = hint;
        if (*h == '*') {
            repeat = *cp++;
            h++;
        }
        while (ns_isdigit((unsigned char)*h)) width = width * 10 + (*h++ - '0');
        code = *h++;
        if (*h && *h != '*' && !ns_isdigit((unsigned char)*h)) separ = *h++;
        if (*h && *h != '*' && !ns_isdigit((unsigned char)*h)) term = *h++;
        if (!code) return 0;
        while (repeat-- > 0 && cp < ecp) {
            if (code == 'a' || code == 't') {
                /* t (UTF-8) sai como texto também */
                int k;
                for (k = 0; k < width && cp < ecp; k++, cp++) {
                    char c[2] = {(char)*cp, 0};
                    NS_CAT(c);
                }
            } else {
                unsigned long long v = 0;
                int k;
                for (k = 0; k < width && cp < ecp; k++) v = (v << 8) | *cp++;
                switch (code) {
                case 'x':
                    if (NS_DS(2DIGIT_HEX_OUTPUT)) NS_CATF("%02llx", v);
                    else NS_CATF("%llx", v);
                    break;
                case 'd': NS_CATF("%llu", v); break;
                case 'o': NS_CATF("%llo", v); break;
                default: return 0;
                }
            }
            if (cp < ecp && separ && !(repeat == 0 && term)) {
                char s[2] = {separ, 0};
                NS_CAT(s);
            }
        }
        if (term && cp < ecp) {
            char s[2] = {term, 0};
            NS_CAT(s);
        }
        if (!*h) h = hint;
    }
    return 1;
}

int sprint_realloc_octet_string(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                                const struct enum_list *enums, const char *hint, const char *units)
{
    size_t saved = *out_len;
    const u_char *cp = var->val.string;
    int fmt;
    if (var->type != ASN_OCTET_STR) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "OCTET STRING", var);
    if (hint && !NS_DS(NO_DISPLAY_HINT)) {
        if (!NS_DS(QUICK_PRINT)) NS_CAT("STRING: ");
        if (ns_octet_hint(buf, buf_len, out_len, allow_realloc, hint, cp, var->val_len)) return ns_units(buf, buf_len, out_len, allow_realloc, units);
        /* dica inválida: volta e imprime sem ela */
        *out_len = saved;
        if (*buf) (*buf)[saved] = 0;
    }
    fmt = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT);
    if (fmt == 0 || fmt == NETSNMP_STRING_OUTPUT_GUESS) {
        size_t i;
        fmt = NETSNMP_STRING_OUTPUT_ASCII;
        for (i = 0; i < var->val_len; i++)
            if (!ns_isprint(cp[i]) && !ns_isspace(cp[i])) {
                /* um NUL só no fim ainda vale como texto */
                if (cp[i] == 0 && i == var->val_len - 1) continue;
                fmt = NETSNMP_STRING_OUTPUT_HEX;
                break;
            }
    }
    if (fmt == NETSNMP_STRING_OUTPUT_HEX) {
        if (!NS_DS(QUICK_PRINT)) NS_CAT("Hex-STRING: ");
        if (!sprint_realloc_hexstring(buf, buf_len, out_len, allow_realloc, cp, var->val_len)) return 0;
    } else {
        if (!NS_DS(QUICK_PRINT)) NS_CAT("STRING: ");
        NS_CAT("\"");
        if (!sprint_realloc_asciistring(buf, buf_len, out_len, allow_realloc, cp, var->val_len)) return 0;
        NS_CAT("\"");
    }
    (void)enums;
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

/* ------------------------------------------------------------------ números */
int sprint_realloc_hinted_integer(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, long val, const char decimaltype,
                                  const char *hint, const char *units)
{
    char fmt[16] = "%l@", tmp[256];
    int shift = 0, len, negative = 0;
    (void)units;
    if (!hint) return 0;
    if (hint[0] == 'd') {
        if (hint[1] == '-') shift = atoi(hint + 2);
        fmt[2] = decimaltype;
        if (val < 0 && decimaltype == 'd') {
            negative = 1;
            val = -val;
        }
    } else {
        switch (hint[0]) {
        case 'o': case 'x':
            fmt[2] = hint[0];
            break;
        case 'b': {
            unsigned long bit = 0x80000000UL;
            char *bp = tmp;
            while (bit) {
                *bp++ = (val & (long)bit) ? '1' : '0';
                bit >>= 1;
            }
            *bp = 0;
            NS_CAT(tmp);
            return 1;
        }
        default:
            return 0;
        }
    }
    if (decimaltype == 'u' || fmt[2] == 'x' || fmt[2] == 'o') snprintf(tmp, sizeof(tmp), fmt, (unsigned long)val);
    else snprintf(tmp, sizeof(tmp), fmt, val);
    if (shift != 0) {
        len = (int)strlen(tmp);
        if (shift <= len) {
            memmove(tmp + len - shift + 1, tmp + len - shift, (size_t)shift + 1);
            tmp[len - shift] = '.';
        } else {
            char tmp2[300];
            int z = shift - len;
            int i;
            tmp2[0] = '0';
            tmp2[1] = '.';
            for (i = 0; i < z; i++) tmp2[2 + i] = '0';
            snprintf(tmp2 + 2 + z, sizeof(tmp2) - 2 - (size_t)z, "%s", tmp);
            snprintf(tmp, sizeof(tmp), "%s", tmp2);
        }
    }
    if (negative) NS_CAT("-");
    NS_CAT(tmp);
    return 1;
}

int snprint_hinted_integer(char *buf, size_t buf_len, long val, const char *hint, const char *units)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_hinted_integer((u_char **)&buf, &buf_len, &out_len, 0, val, 'd', hint, units)) return (int)out_len;
    return -1;
}

int sprint_realloc_integer(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                           const struct enum_list *enums, const char *hint, const char *units)
{
    const char *enum_string = NULL;
    if (var->type != ASN_INTEGER) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "INTEGER", var);
    for (; enums; enums = enums->next)
        if (enums->value == *var->val.integer) {
            enum_string = enums->label;
            break;
        }
    if (!NS_DS(QUICK_PRINT)) NS_CAT("INTEGER: ");
    if (!enum_string || NS_DS(PRINT_NUMERIC_ENUM)) {
        if (hint) {
            if (!sprint_realloc_hinted_integer(buf, buf_len, out_len, allow_realloc, *var->val.integer, 'd', hint, units)) return 0;
        } else {
            NS_CATF("%ld", *var->val.integer);
        }
    } else if (NS_DS(QUICK_PRINT)) {
        NS_CAT(enum_string);
    } else {
        NS_CATF("%s(%ld)", enum_string, *var->val.integer);
    }
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_uinteger(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                            const struct enum_list *enums, const char *hint, const char *units)
{
    const char *enum_string = NULL;
    if (var->type != ASN_UINTEGER) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "UInteger32", var);
    for (; enums; enums = enums->next)
        if ((u_long)(long)enums->value == (u_long)*var->val.integer) {
            enum_string = enums->label;
            break;
        }
    if (!enum_string || NS_DS(PRINT_NUMERIC_ENUM)) {
        if (hint) {
            if (!sprint_realloc_hinted_integer(buf, buf_len, out_len, allow_realloc, *var->val.integer, 'u', hint, units)) return 0;
        } else {
            NS_CATF("%lu", (u_long)*var->val.integer);
        }
    } else if (NS_DS(QUICK_PRINT)) {
        NS_CAT(enum_string);
    } else {
        NS_CATF("%s(%lu)", enum_string, (u_long)*var->val.integer);
    }
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_gauge(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                         const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums;
    if (var->type != ASN_GAUGE) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Gauge32 or Unsigned32", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("Gauge32: ");
    if (hint) {
        if (!sprint_realloc_hinted_integer(buf, buf_len, out_len, allow_realloc, (long)(*var->val.integer & 0xffffffff), 'u', hint, units)) return 0;
    } else {
        NS_CATF("%u", (unsigned int)(*var->val.integer & 0xffffffff));
    }
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_counter(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                           const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums; (void)hint;
    if (var->type != ASN_COUNTER) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Counter32", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("Counter32: ");
    NS_CATF("%u", (unsigned int)(*var->val.integer & 0xffffffff));
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_timeticks(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                             const struct enum_list *enums, const char *hint, const char *units)
{
    char timebuf[40];
    (void)enums;
    if (var->type != ASN_TIMETICKS) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Timeticks", var);
    if (NS_DS(NUMERIC_TIMETICKS)) {
        NS_CATF("%lu", (u_long)*var->val.integer);
        return 1;
    }
    if (!NS_DS(QUICK_PRINT)) NS_CATF("Timeticks: (%lu) ", (u_long)*var->val.integer);
    uptime_string_n((u_long)*var->val.integer, timebuf, sizeof(timebuf));
    NS_CAT(timebuf);
    (void)hint;
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_ipaddress(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                             const struct enum_list *enums, const char *hint, const char *units)
{
    const u_char *ip = var->val.string;
    (void)enums; (void)hint; (void)units;
    if (var->type != ASN_IPADDRESS) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "IpAddress", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("IpAddress: ");
    if (ip && var->val_len >= 4) NS_CATF("%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
    return 1;
}

int sprint_realloc_null(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                        const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums; (void)hint; (void)units;
    if (var->type != ASN_NULL) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Null", var);
    NS_CAT("NULL");
    return 1;
}

int sprint_realloc_object_identifier(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                                     const struct enum_list *enums, const char *hint, const char *units)
{
    int ovf = 0;
    (void)enums; (void)hint;
    if (var->type != ASN_OBJECT_ID) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "OBJECT IDENTIFIER", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("OID: ");
    netsnmp_sprint_realloc_objid_tree(buf, buf_len, out_len, allow_realloc, &ovf, var->val.objid, var->val_len / sizeof(oid));
    if (ovf) return 0;
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_counter64(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                             const struct enum_list *enums, const char *hint, const char *units)
{
    char a64buf[30];
    (void)enums; (void)hint;
    if (var->type != ASN_COUNTER64 && var->type != ASN_OPAQUE_COUNTER64 && var->type != ASN_OPAQUE_I64 && var->type != ASN_OPAQUE_U64)
        return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Counter64", var);
    if (!NS_DS(QUICK_PRINT)) {
        if (var->type != ASN_COUNTER64) NS_CAT("Opaque: ");
        switch (var->type) {
        case ASN_OPAQUE_U64: NS_CAT("UInt64: "); break;
        case ASN_OPAQUE_I64: NS_CAT("Int64: "); break;
        default: NS_CAT("Counter64: "); break;
        }
    }
    if (var->type == ASN_OPAQUE_I64) printI64(a64buf, var->val.counter64);
    else printU64(a64buf, var->val.counter64);
    NS_CAT(a64buf);
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_float(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                         const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums; (void)hint;
    if (var->type != ASN_OPAQUE_FLOAT) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Float", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("Opaque: Float: ");
    NS_CATF("%f", (double)*var->val.floatVal);
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_double(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                          const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums; (void)hint;
    if (var->type != ASN_OPAQUE_DOUBLE) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Double", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("Opaque: Float: ");
    NS_CATF("%f", *var->val.doubleVal);
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_opaque(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                          const struct enum_list *enums, const char *hint, const char *units)
{
    if (var->type != ASN_OPAQUE && var->type != ASN_OPAQUE_COUNTER64 && var->type != ASN_OPAQUE_U64 && var->type != ASN_OPAQUE_I64 &&
        var->type != ASN_OPAQUE_FLOAT && var->type != ASN_OPAQUE_DOUBLE)
        return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "Opaque", var);
    switch (var->type) {
    case ASN_OPAQUE_COUNTER64: case ASN_OPAQUE_U64: case ASN_OPAQUE_I64:
        return sprint_realloc_counter64(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OPAQUE_FLOAT:
        return sprint_realloc_float(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OPAQUE_DOUBLE:
        return sprint_realloc_double(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    default:
        break;
    }
    if (!NS_DS(QUICK_PRINT)) NS_CAT("OPAQUE: ");
    if (!sprint_realloc_hexstring(buf, buf_len, out_len, allow_realloc, var->val.string, var->val_len)) return 0;
    return ns_units(buf, buf_len, out_len, allow_realloc, units);
}

int sprint_realloc_bitstring(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                             const struct enum_list *enums, const char *hint, const char *units)
{
    size_t len, bit;
    const u_char *cp;
    (void)hint; (void)units;
    if (var->type != ASN_BIT_STR && var->type != ASN_OCTET_STR) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "BITS", var);
    if (NS_DS(QUICK_PRINT)) NS_CAT("\"");
    else NS_CAT("BITS: ");
    if (!sprint_realloc_hexstring(buf, buf_len, out_len, allow_realloc, var->val.bitstring, var->val_len)) return 0;
    if (NS_DS(QUICK_PRINT)) {
        NS_CAT("\"");
        return 1;
    }
    cp = var->val.bitstring;
    for (len = 0; len < var->val_len; len++) {
        for (bit = 0; bit < 8; bit++) {
            if (cp[len] & (0x80 >> bit)) {
                const struct enum_list *e;
                const char *lab = NULL;
                int v = (int)(len * 8 + bit);
                for (e = enums; e; e = e->next)
                    if (e->value == v) { lab = e->label; break; }
                if (!lab || NS_DS(PRINT_NUMERIC_ENUM)) NS_CATF("%d ", v);
                else NS_CATF("%s(%d) ", lab, v);
            }
        }
    }
    return 1;
}

int sprint_realloc_networkaddress(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                                  const struct enum_list *enums, const char *hint, const char *units)
{
    size_t i;
    (void)enums; (void)hint; (void)units;
    if (var->type != ASN_IPADDRESS) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "NetworkAddress", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("Network Address: ");
    for (i = 0; i < var->val_len; i++) NS_CATF(i ? ":%02X" : "%02X", var->val.string[i]);
    return 1;
}

int sprint_realloc_nsapaddress(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                               const struct enum_list *enums, const char *hint, const char *units)
{
    (void)enums; (void)hint; (void)units;
    if (var->type != ASN_NSAP) return ns_wrong_type(buf, buf_len, out_len, allow_realloc, "NsapAddress", var);
    if (!NS_DS(QUICK_PRINT)) NS_CAT("NsapAddress: ");
    return sprint_realloc_hexstring(buf, buf_len, out_len, allow_realloc, var->val.string, var->val_len);
}

int sprint_realloc_badtype(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                           const struct enum_list *enums, const char *hint, const char *units)
{
    (void)var; (void)enums; (void)hint; (void)units;
    NS_CAT("Variable has bad type");
    return 1;
}

int sprint_realloc_by_type(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const netsnmp_variable_list *var,
                           const struct enum_list *enums, const char *hint, const char *units)
{
    if (!var) return 0;
    switch (var->type) {
    case ASN_INTEGER: return sprint_realloc_integer(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OCTET_STR: return sprint_realloc_octet_string(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_BIT_STR: return sprint_realloc_bitstring(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OPAQUE: return sprint_realloc_opaque(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OBJECT_ID: return sprint_realloc_object_identifier(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_TIMETICKS: return sprint_realloc_timeticks(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_GAUGE: return sprint_realloc_gauge(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_COUNTER: return sprint_realloc_counter(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_IPADDRESS: return sprint_realloc_ipaddress(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_NULL: return sprint_realloc_null(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_UINTEGER: return sprint_realloc_uinteger(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_COUNTER64: case ASN_OPAQUE_U64: case ASN_OPAQUE_I64: case ASN_OPAQUE_COUNTER64:
        return sprint_realloc_counter64(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OPAQUE_FLOAT: return sprint_realloc_float(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    case ASN_OPAQUE_DOUBLE: return sprint_realloc_double(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    default: return sprint_realloc_badtype(buf, buf_len, out_len, allow_realloc, var, enums, hint, units);
    }
}

void set_function(struct tree *subtree)
{
    if (!subtree) return;
    subtree->printer = NULL;
    switch (subtree->type) {
    case TYPE_OBJID: subtree->printomat = sprint_realloc_object_identifier; break;
    case TYPE_OCTETSTR: subtree->printomat = sprint_realloc_octet_string; break;
    case TYPE_INTEGER: case TYPE_INTEGER32: subtree->printomat = sprint_realloc_integer; break;
    case TYPE_NETADDR: subtree->printomat = sprint_realloc_networkaddress; break;
    case TYPE_IPADDR: subtree->printomat = sprint_realloc_ipaddress; break;
    case TYPE_COUNTER: subtree->printomat = sprint_realloc_counter; break;
    case TYPE_GAUGE: case TYPE_UNSIGNED32: subtree->printomat = sprint_realloc_gauge; break;
    case TYPE_TIMETICKS: subtree->printomat = sprint_realloc_timeticks; break;
    case TYPE_OPAQUE: subtree->printomat = sprint_realloc_opaque; break;
    case TYPE_NULL: subtree->printomat = sprint_realloc_null; break;
    case TYPE_BITSTRING: subtree->printomat = sprint_realloc_bitstring; break;
    case TYPE_NSAPADDRESS: subtree->printomat = sprint_realloc_nsapaddress; break;
    case TYPE_COUNTER64: subtree->printomat = sprint_realloc_counter64; break;
    case TYPE_UINTEGER: subtree->printomat = sprint_realloc_uinteger; break;
    default: subtree->printomat = sprint_realloc_by_type; break;
    }
}

int sprint_realloc_value(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const oid *objid, size_t objidlen,
                         const netsnmp_variable_list *variable)
{
    struct tree *subtree;
    if (!variable) return 0;
    if (variable->type == SNMP_NOSUCHOBJECT) {
        NS_CAT("No Such Object available on this agent at this OID");
        return 1;
    }
    if (variable->type == SNMP_NOSUCHINSTANCE) {
        NS_CAT("No Such Instance currently exists at this OID");
        return 1;
    }
    if (variable->type == SNMP_ENDOFMIBVIEW) {
        NS_CAT("No more variables left in this MIB View (It is past the end of the MIB tree)");
        return 1;
    }
    if (!mos_ns13_tree_head()) netsnmp_init_mib_internals();
    subtree = get_tree(objid, objidlen, mos_ns13_tree_head());
    if (subtree && subtree->printomat)
        return (*subtree->printomat)(buf, buf_len, out_len, allow_realloc, variable, subtree->enums, subtree->hint, subtree->units);
    return sprint_realloc_by_type(buf, buf_len, out_len, allow_realloc, variable, subtree ? subtree->enums : NULL,
                                  subtree ? subtree->hint : NULL, subtree ? subtree->units : NULL);
}

int sprint_realloc_variable(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, const oid *objid, size_t objidlen,
                            const netsnmp_variable_list *variable)
{
    int ovf = 0;
    if (!NS_DS(PRINT_BARE_VALUE)) {
        netsnmp_sprint_realloc_objid_tree(buf, buf_len, out_len, allow_realloc, &ovf, objid, objidlen);
        if (ovf) return 0;
        if (NS_DS(QUICK_PRINT) && !NS_DS(QUICKE_PRINT)) NS_CAT(" ");
        else NS_CAT(" = ");
    } else if (!*buf && allow_realloc) {
        if (!snmp_realloc(buf, buf_len)) return 0;
        (*buf)[0] = 0;
    }
    return sprint_realloc_value(buf, buf_len, out_len, allow_realloc, objid, objidlen, variable);
}

/* ------------------------------------------------------------------ snprint_* */
#define NS_SNPRINT_VAR(fn)                                                                                                       \
    int snprint_##fn(char *buf, size_t buf_len, const netsnmp_variable_list *var, const struct enum_list *enums, const char *hint, \
                     const char *units)                                                                                          \
    {                                                                                                                            \
        size_t out_len = 0;                                                                                                      \
        if (!buf || !buf_len) return -1;                                                                                         \
        buf[0] = 0;                                                                                                              \
        if (sprint_realloc_##fn((u_char **)&buf, &buf_len, &out_len, 0, var, enums, hint, units)) return (int)out_len;           \
        return -1;                                                                                                               \
    }

NS_SNPRINT_VAR(octet_string)
NS_SNPRINT_VAR(opaque)
NS_SNPRINT_VAR(object_identifier)
NS_SNPRINT_VAR(timeticks)
NS_SNPRINT_VAR(integer)
NS_SNPRINT_VAR(uinteger)
NS_SNPRINT_VAR(gauge)
NS_SNPRINT_VAR(counter)
NS_SNPRINT_VAR(networkaddress)
NS_SNPRINT_VAR(ipaddress)
NS_SNPRINT_VAR(null)
NS_SNPRINT_VAR(bitstring)
NS_SNPRINT_VAR(nsapaddress)
NS_SNPRINT_VAR(counter64)
NS_SNPRINT_VAR(badtype)
NS_SNPRINT_VAR(float)
NS_SNPRINT_VAR(double)

int snprint_by_type(char *buf, size_t buf_len, netsnmp_variable_list *var, const struct enum_list *enums, const char *hint, const char *units)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_by_type((u_char **)&buf, &buf_len, &out_len, 0, var, enums, hint, units)) return (int)out_len;
    return -1;
}

int snprint_variable(char *buf, size_t buf_len, const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_variable((u_char **)&buf, &buf_len, &out_len, 0, objid, objidlen, variable)) return (int)out_len;
    return -1;
}

int snprint_value(char *buf, size_t buf_len, const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_value((u_char **)&buf, &buf_len, &out_len, 0, objid, objidlen, variable)) return (int)out_len;
    return -1;
}

static void ns_fprint_with(FILE *f, int value_only, const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    u_char *buf = NULL;
    size_t buf_len = 256, out_len = 0;
    int ok;
    buf = (u_char *)calloc(buf_len, 1);
    if (!buf) {
        fprintf(f, "[TRUNCATED]\n");
        return;
    }
    if (value_only) ok = sprint_realloc_value(&buf, &buf_len, &out_len, 1, objid, objidlen, variable);
    else ok = sprint_realloc_variable(&buf, &buf_len, &out_len, 1, objid, objidlen, variable);
    if (ok) fprintf(f, "%s\n", buf);
    else fprintf(f, "%s [TRUNCATED]\n", buf);
    free(buf);
}

void fprint_variable(FILE *f, const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    ns_fprint_with(f, 0, objid, objidlen, variable);
}

void print_variable(const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    fprint_variable(NS_STDOUT, objid, objidlen, variable);
}

void fprint_value(FILE *f, const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    ns_fprint_with(f, 1, objid, objidlen, variable);
}

void print_value(const oid *objid, size_t objidlen, const netsnmp_variable_list *variable)
{
    fprint_value(NS_STDOUT, objid, objidlen, variable);
}

/* ------------------------------------------------------------------ descrição de um objeto */
static const char *ns_type_name(int t)
{
    switch (t) {
    case TYPE_OBJID: return "OBJECT IDENTIFIER";
    case TYPE_OCTETSTR: return "OCTET STRING";
    case TYPE_INTEGER: return "INTEGER";
    case TYPE_NETADDR: return "NetworkAddress";
    case TYPE_IPADDR: return "IpAddress";
    case TYPE_COUNTER: return "Counter32";
    case TYPE_GAUGE: return "Gauge32";
    case TYPE_TIMETICKS: return "TimeTicks";
    case TYPE_OPAQUE: return "Opaque";
    case TYPE_NULL: return "NULL";
    case TYPE_COUNTER64: return "Counter64";
    case TYPE_BITSTRING: return "BITS";
    case TYPE_NSAPADDRESS: return "NsapAddress";
    case TYPE_UINTEGER: return "UInteger32";
    case TYPE_UNSIGNED32: return "Unsigned32";
    case TYPE_INTEGER32: return "Integer32";
    }
    return NULL;
}

static const char *ns_access_name(int a)
{
    switch (a) {
    case MIB_ACCESS_READONLY: return "read-only";
    case MIB_ACCESS_READWRITE: return "read-write";
    case MIB_ACCESS_WRITEONLY: return "write-only";
    case MIB_ACCESS_NOACCESS: return "not-accessible";
    case MIB_ACCESS_NOTIFY: return "accessible-for-notify";
    case MIB_ACCESS_CREATE: return "read-create";
    }
    return NULL;
}

static const char *ns_status_name(int s)
{
    switch (s) {
    case MIB_STATUS_MANDATORY: return "mandatory";
    case MIB_STATUS_OPTIONAL: return "optional";
    case MIB_STATUS_OBSOLETE: return "obsolete";
    case MIB_STATUS_DEPRECATED: return "deprecated";
    case MIB_STATUS_CURRENT: return "current";
    }
    return NULL;
}

static int ns_print_oid_path(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, struct tree *tp)
{
    struct tree *chain[MAX_OID_LEN];
    int n = 0, i;
    for (; tp && n < MAX_OID_LEN; tp = tp->parent) chain[n++] = tp;
    NS_CAT("::= {");
    for (i = n - 1; i >= 0; i--) NS_CATF(" %s(%lu)", chain[i]->label ? chain[i]->label : "", chain[i]->subid);
    NS_CAT(" }");
    return 1;
}

int sprint_realloc_description(u_char **buf, size_t *buf_len, size_t *out_len, int allow_realloc, oid *objid, size_t objidlen, int width)
{
    struct tree *subtree;
    int ovf = 0;
    const char *s;
    char mod[256];
    (void)width;
    if (!mos_ns13_tree_head()) netsnmp_init_mib_internals();
    subtree = netsnmp_sprint_realloc_objid_tree(buf, buf_len, out_len, allow_realloc, &ovf, objid, objidlen);
    if (ovf) return 0;
    NS_CAT("\n");
    if (!subtree) return 1;
    switch (subtree->type) {
    case TYPE_TRAPTYPE: NS_CAT(subtree->label); NS_CAT(" TRAP-TYPE\n"); break;
    case TYPE_NOTIFTYPE: NS_CAT(subtree->label); NS_CAT(" NOTIFICATION-TYPE\n"); break;
    case TYPE_OBJGROUP: NS_CAT(subtree->label); NS_CAT(" OBJECT-GROUP\n"); break;
    case TYPE_MODID: NS_CAT(subtree->label); NS_CAT(" MODULE-IDENTITY\n"); break;
    case TYPE_OBJIDENTITY: NS_CAT(subtree->label); NS_CAT(" OBJECT-IDENTITY\n"); break;
    default:
        NS_CAT(subtree->label);
        NS_CAT(subtree->type == TYPE_OTHER && !subtree->access ? " OBJECT IDENTIFIER\n" : " OBJECT-TYPE\n");
        break;
    }
    NS_CATF("  -- FROM\t%s\n", module_name(subtree->modid, mod));
    if (subtree->tc_index >= 0 && get_tc_descriptor(subtree->tc_index)) NS_CATF("  -- TEXTUAL CONVENTION %s\n", get_tc_descriptor(subtree->tc_index));
    s = ns_type_name(subtree->type);
    if (s) {
        NS_CATF("  SYNTAX\t%s", s);
        if (subtree->enums) {
            struct enum_list *e;
            NS_CAT(" {");
            for (e = subtree->enums; e; e = e->next) NS_CATF("%s%s(%d)", e == subtree->enums ? "" : ", ", e->label, e->value);
            NS_CAT("} ");
        }
        NS_CAT("\n");
    }
    if (subtree->hint) NS_CATF("  DISPLAY-HINT\t\"%s\"\n", subtree->hint);
    if (subtree->units) NS_CATF("  UNITS\t\t\"%s\"\n", subtree->units);
    s = ns_access_name(subtree->access);
    if (s) NS_CATF("  MAX-ACCESS\t%s\n", s);
    s = ns_status_name(subtree->status);
    if (s) NS_CATF("  STATUS\t%s\n", s);
    if (subtree->augments) NS_CATF("  AUGMENTS\t{ %s }\n", subtree->augments);
    if (subtree->indexes) {
        struct index_list *ix;
        NS_CAT("  INDEX\t\t{ ");
        for (ix = subtree->indexes; ix; ix = ix->next) NS_CATF("%s%s%s", ix == subtree->indexes ? "" : ", ", ix->isimplied ? "IMPLIED " : "", ix->ilabel);
        NS_CAT(" }\n");
    }
    if (subtree->defaultValue) NS_CATF("  DEFVAL\t{ %s }\n", subtree->defaultValue);
    if (subtree->description) NS_CATF("  DESCRIPTION\t\"%s\"\n", subtree->description);
    else NS_CAT("  DESCRIPTION\t\"\"\n");
    return ns_print_oid_path(buf, buf_len, out_len, allow_realloc, subtree);
}

int snprint_description(char *buf, size_t buf_len, oid *objid, size_t objidlen, int width)
{
    size_t out_len = 0;
    if (!buf || !buf_len) return -1;
    buf[0] = 0;
    if (sprint_realloc_description((u_char **)&buf, &buf_len, &out_len, 0, objid, objidlen, width)) return (int)out_len;
    return -1;
}

void fprint_description(FILE *f, oid *objid, size_t objidlen, int width)
{
    u_char *buf = NULL;
    size_t buf_len = 256, out_len = 0;
    buf = (u_char *)calloc(buf_len, 1);
    if (!buf) {
        fprintf(f, "[TRUNCATED]\n");
        return;
    }
    if (sprint_realloc_description(&buf, &buf_len, &out_len, 1, objid, objidlen, width)) fprintf(f, "%s\n", buf);
    else fprintf(f, "%s [TRUNCATED]\n", buf);
    free(buf);
}

void print_description(oid *objid, size_t objidlen, int width) { fprint_description(NS_STDOUT, objid, objidlen, width); }

void print_mib(FILE *fp) { print_mib_tree(fp, mos_ns13_tree_head(), 80); }

/* ------------------------------------------------------------------ dica de cadeia na entrada */
const char *parse_octet_hint(const char *hint, const char *value, unsigned char **new_val, int *new_val_len)
{
    /* converte o texto de volta para bytes segundo a DISPLAY-HINT; erro devolve o ponto do problema */
    u_char *out;
    size_t cap, n = 0;
    const char *h = hint, *v = value;
    if (!hint || !value || !new_val || !new_val_len) return value;
    cap = strlen(value) + 16;
    out = (u_char *)malloc(cap);
    if (!out) return value;
    while (*v) {
        int width = 0;
        char code, sep = 0;
        if (!*h) h = hint;
        if (*h == '*') {
            /* repetição explícita: não há como reconstruir o contador a partir do texto */
            free(out);
            return h;
        }
        while (ns_isdigit((unsigned char)*h)) width = width * 10 + (*h++ - '0');
        code = *h++;
        if (*h && !ns_isdigit((unsigned char)*h) && *h != '*') sep = *h++;
        if (!code || !width) {
            free(out);
            return h;
        }
        if (code == 'a' || code == 't') {
            int k;
            for (k = 0; k < width && *v && *v != sep; k++) {
                if (n >= cap) break;
                out[n++] = (u_char)*v++;
            }
        } else {
            unsigned long long x;
            char *e;
            int base = code == 'x' ? 16 : code == 'o' ? 8 : 10, k;
            x = strtoull(v, &e, base);
            if (e == v) {
                free(out);
                return v;
            }
            v = e;
            for (k = width - 1; k >= 0; k--) {
                if (n >= cap) break;
                out[n++] = (u_char)(x >> (8 * k));
            }
        }
        if (sep && *v == sep) v++;
        if (!*h) h = hint;
    }
    *new_val = out;
    *new_val_len = (int)n;
    return NULL;
}
