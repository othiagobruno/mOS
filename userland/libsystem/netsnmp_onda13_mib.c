/*
 * mOS libSystem — libnetsnmp.25: árvore da MIB (parse.h, mib.h, mib_api.h). Uma MIB mínima embutida
 * (SNMPv2-SMI, SNMPv2-MIB, IF-MIB, SNMP-FRAMEWORK-MIB, NET-SNMP-MIB) e um leitor de módulos SMI para os
 * arquivos de MIBDIRS; nomes para OID (read_objid, get_node, snmp_parse_oid), índices de tabela
 * (build_oid, parse_oid_indexes), opções -O/-I/-m e as comparações de OID de snmp_api.h.
 * Escrito a partir das assinaturas do SDK (/usr/include/net-snmp).
 */
#include "netsnmp_onda13.h"

/* ------------------------------------------------------------------ comparações de OID (snmp_api.h) */
int snmp_oid_compare(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    size_t i, n = len1 < len2 ? len1 : len2;
    for (i = 0; i < n; i++) {
        if (in1[i] < in2[i]) return -1;
        if (in1[i] > in2[i]) return 1;
    }
    if (len1 < len2) return -1;
    if (len1 > len2) return 1;
    return 0;
}

int snmp_oid_ncompare(const oid *in1, size_t len1, const oid *in2, size_t len2, size_t max_len)
{
    size_t l1 = len1 < max_len ? len1 : max_len, l2 = len2 < max_len ? len2 : max_len;
    return snmp_oid_compare(in1, l1, in2, l2);
}

int netsnmp_oid_compare_ll(const oid *in1, size_t len1, const oid *in2, size_t len2, size_t *offpt)
{
    size_t i, n = len1 < len2 ? len1 : len2;
    for (i = 0; i < n; i++) {
        if (in1[i] != in2[i]) {
            if (offpt) *offpt = i;
            return in1[i] < in2[i] ? -1 : 1;
        }
    }
    if (offpt) *offpt = n;
    if (len1 < len2) return -1;
    if (len1 > len2) return 1;
    return 0;
}

int snmp_oidtree_compare(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    size_t len = len1 < len2 ? len1 : len2;
    return snmp_oid_compare(in1, len, in2, len);
}

int snmp_oidsubtree_compare(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    size_t len = len1 < len2 ? len1 : len2;
    return snmp_oid_compare(in1, len1, in2, len);
}

int netsnmp_oid_equals(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    size_t i;
    if (len1 != len2) return 1;
    if (len1 && (!in1 || !in2)) return 1;
    for (i = 0; i < len1; i++)
        if (in1[i] != in2[i]) return 1;
    return 0;
}

int netsnmp_oid_is_subtree(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    if (len1 > len2) return 1;
    return netsnmp_oid_equals(in1, len1, in2, len1);
}

int netsnmp_oid_find_prefix(const oid *in1, size_t len1, const oid *in2, size_t len2)
{
    size_t i, n;
    if (!in1 || !in2 || !len1 || !len2) return -1;
    if (in1[0] != in2[0]) return 0;
    n = len1 < len2 ? len1 : len2;
    for (i = 0; i < n; i++)
        if (in1[i] != in2[i]) return (int)i;
    return (int)n;
}

oid *snmp_duplicate_objid(const oid *objToCopy, size_t objToCopyLen)
{
    oid *r;
    if (!objToCopy || !objToCopyLen) return NULL;
    r = (oid *)malloc(objToCopyLen * sizeof(oid));
    if (r) memcpy(r, objToCopy, objToCopyLen * sizeof(oid));
    return r;
}

/* ------------------------------------------------------------------ módulos e nós */
#define NS_HASH 256
static struct tree *ns_tree_head;
static struct tree *ns_hash[NS_HASH];
static struct module *ns_modules;
static int ns_max_module;
static int ns_mib_errors;
static int ns_mib_inited;
static struct tree *ns_orphans;

typedef struct ns_tc {
    char *descriptor;
    int modid;
    int type;
    char *hint;
    char *description;
    struct enum_list *enums;
    struct range_list *ranges;
    struct ns_tc *next;
    int idx;
} ns_tc;
static ns_tc *ns_tcs;
static int ns_ntc;

typedef struct ns_repl {
    char *old_module, *new_module, *tag;
    int len;
    struct ns_repl *next;
} ns_repl;
static ns_repl *ns_repls;

static char *ns_mibdirs;

struct tree *mos_ns13_tree_head(void) { return ns_tree_head; }
struct tree *get_tree_head(void) { return ns_tree_head; }

static unsigned ns_hash_of(const char *s)
{
    unsigned h = 5381;
    while (*s) h = h * 33 + (unsigned char)ns_tolower((unsigned char)*s++);
    return h % NS_HASH;
}

static void ns_hash_add(struct tree *tp)
{
    unsigned h;
    if (!tp->label) return;
    h = ns_hash_of(tp->label);
    tp->next = ns_hash[h];
    ns_hash[h] = tp;
}

static void ns_hash_del(struct tree *tp)
{
    struct tree **pp;
    unsigned h;
    if (!tp->label) return;
    h = ns_hash_of(tp->label);
    for (pp = &ns_hash[h]; *pp; pp = &(*pp)->next)
        if (*pp == tp) {
            *pp = tp->next;
            return;
        }
}

struct module *find_module(int modid)
{
    struct module *m;
    for (m = ns_modules; m; m = m->next)
        if (m->modid == modid) return m;
    return NULL;
}

static struct module *ns_module_by_name(const char *name)
{
    struct module *m;
    if (!name) return NULL;
    for (m = ns_modules; m; m = m->next)
        if (strcmp(m->name, name) == 0) return m;
    return NULL;
}

static int ns_module_id(const char *name, const char *file)
{
    struct module *m = ns_module_by_name(name);
    if (m) return m->modid;
    m = (struct module *)calloc(1, sizeof(*m));
    if (!m) return -1;
    m->name = mos_ns13_strdup(name);
    m->file = file ? mos_ns13_strdup(file) : NULL;
    m->modid = ns_max_module++;
    m->next = ns_modules;
    ns_modules = m;
    return m->modid;
}

int which_module(const char *name)
{
    struct module *m = ns_module_by_name(name);
    return m ? m->modid : -1;
}

char *module_name(int modid, char *cp)
{
    struct module *m = find_module(modid);
    if (!cp) return NULL;
    if (m) {
        snprintf(cp, 256, "%s", m->name);
        return cp;
    }
    if (modid == -1) snprintf(cp, 256, "UNKNOWN");
    else snprintf(cp, 256, "#%d", modid);
    return cp;
}

static void ns_add_module_to_node(struct tree *tp, int modid)
{
    int i, *nl;
    for (i = 0; i < tp->number_modules; i++)
        if (tp->module_list[i] == modid) return;
    nl = (int *)realloc(tp->number_modules ? tp->module_list : NULL, sizeof(int) * (size_t)(tp->number_modules + 1));
    if (!nl) return;
    if (tp->number_modules == 0) nl[0] = tp->modid;
    tp->module_list = nl;
    tp->module_list[tp->number_modules++] = modid;
    if (tp->number_modules == 1) tp->number_modules = 1;
}

static struct tree *ns_child(struct tree *parent, u_long subid)
{
    struct tree *c = parent ? parent->child_list : ns_tree_head;
    for (; c; c = c->next_peer)
        if (c->subid == subid) return c;
    return NULL;
}

static void ns_link_child(struct tree *parent, struct tree *n)
{
    struct tree **pp = parent ? &parent->child_list : &ns_tree_head;
    while (*pp && (*pp)->subid < n->subid) pp = &(*pp)->next_peer;
    n->next_peer = *pp;
    *pp = n;
    n->parent = parent;
}

static struct tree *ns_new_node(const char *label, u_long subid, int modid)
{
    struct tree *n = (struct tree *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->label = mos_ns13_strdup(label);
    n->subid = subid;
    n->modid = modid;
    n->number_modules = 1;
    n->module_list = &n->modid;
    n->tc_index = -1;
    n->type = TYPE_OTHER;
    n->access = 0;
    n->status = 0;
    return n;
}

/* coloca (ou acha) o nó label = parent.subid; devolve o nó */
static struct tree *ns_put(struct tree *parent, const char *label, u_long subid, int modid)
{
    struct tree *n = ns_child(parent, subid);
    if (n) {
        if (label && (!n->label || strcmp(n->label, label) != 0)) {
            if (!n->label || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE)) {
                ns_hash_del(n);
                free(n->label);
                n->label = mos_ns13_strdup(label);
                ns_hash_add(n);
            }
        }
        if (n->modid != modid) ns_add_module_to_node(n, modid);
        return n;
    }
    n = ns_new_node(label, subid, modid);
    if (!n) return NULL;
    ns_link_child(parent, n);
    ns_hash_add(n);
    return n;
}

static struct tree *ns_find_label(const char *label, int modid)
{
    struct tree *tp, *any = NULL;
    if (!label) return NULL;
    for (tp = ns_hash[ns_hash_of(label)]; tp; tp = tp->next)
        if (tp->label && strcmp(tp->label, label) == 0) {
            int i;
            if (modid < 0) return tp;
            for (i = 0; i < tp->number_modules; i++)
                if (tp->module_list[i] == modid) return tp;
            if (!any) any = tp;
        }
    return modid < 0 ? NULL : any;
}

static struct tree *ns_find_label_ci(const char *label)
{
    struct tree *tp;
    for (tp = ns_hash[ns_hash_of(label)]; tp; tp = tp->next)
        if (tp->label && strcasecmp(tp->label, label) == 0) return tp;
    return NULL;
}

struct tree *find_node(const char *name, struct tree *subtree)
{
    struct tree *tp;
    (void)subtree;
    if (!name) return NULL;
    tp = ns_find_label(name, -1);
    if (!tp && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL)) tp = ns_find_label_ci(name);
    return tp;
}

struct tree *find_node2(const char *name, const char *module)
{
    int modid = -1;
    if (module) {
        modid = which_module(module);
        if (modid == -1) return NULL;
    }
    if (modid == -1) return find_node(name, ns_tree_head);
    {
        struct tree *tp;
        for (tp = ns_hash[ns_hash_of(name)]; tp; tp = tp->next)
            if (tp->label && strcmp(tp->label, name) == 0) {
                int i;
                for (i = 0; i < tp->number_modules; i++)
                    if (tp->module_list[i] == modid) return tp;
            }
    }
    return NULL;
}

struct tree *find_tree_node(const char *name, int modid)
{
    struct tree *tp;
    if (!name || !*name) return NULL;
    if (modid < 0) return find_node(name, ns_tree_head);
    for (tp = ns_hash[ns_hash_of(name)]; tp; tp = tp->next)
        if (tp->label && strcmp(tp->label, name) == 0) {
            int i;
            for (i = 0; i < tp->number_modules; i++)
                if (tp->module_list[i] == modid) return tp;
        }
    return NULL;
}

/* distância de edição simples, para find_best_tree_node */
static int ns_match_score(const char *pattern, const char *label)
{
    /* nome igual vale 0; o padrão contido no rótulo vale a diferença de tamanho */
    const char *p;
    if (strcasecmp(pattern, label) == 0) return 0;
    p = strcasestr(label, pattern);
    if (!p) return -1;
    return (int)(strlen(label) - strlen(pattern));
}

struct tree *find_best_tree_node(const char *pattrn, struct tree *tree_top, u_int *match)
{
    struct tree *tp, *best = NULL;
    u_int best_score = (u_int)-1;
    int h;
    (void)tree_top;
    if (!pattrn) return NULL;
    for (h = 0; h < NS_HASH; h++)
        for (tp = ns_hash[h]; tp; tp = tp->next) {
            int s;
            if (!tp->label) continue;
            s = ns_match_score(pattrn, tp->label);
            if (s >= 0 && (u_int)s < best_score) {
                best_score = (u_int)s;
                best = tp;
            }
        }
    if (match) *match = best ? best_score : 0;
    return best;
}

static void ns_free_enums(struct enum_list *e)
{
    while (e) {
        struct enum_list *n = e->next;
        free(e->label);
        free(e);
        e = n;
    }
}

static void ns_free_ranges(struct range_list *r)
{
    while (r) {
        struct range_list *n = r->next;
        free(r);
        r = n;
    }
}

static void ns_free_indexes(struct index_list *ix)
{
    while (ix) {
        struct index_list *n = ix->next;
        free(ix->ilabel);
        free(ix);
        ix = n;
    }
}

static void ns_free_varbinds(struct varbind_list *v)
{
    while (v) {
        struct varbind_list *n = v->next;
        free(v->vblabel);
        free(v);
        v = n;
    }
}

static void ns_free_node(struct tree *tp)
{
    if (!tp) return;
    ns_hash_del(tp);
    free(tp->label);
    if (tp->module_list != &tp->modid) free(tp->module_list);
    ns_free_enums(tp->enums);
    ns_free_ranges(tp->ranges);
    ns_free_indexes(tp->indexes);
    ns_free_varbinds(tp->varbinds);
    free(tp->augments);
    free(tp->hint);
    free(tp->units);
    free(tp->description);
    free(tp->reference);
    free(tp->defaultValue);
    free(tp);
}

static void ns_free_subtree(struct tree *tp)
{
    while (tp) {
        struct tree *n = tp->next_peer;
        ns_free_subtree(tp->child_list);
        ns_free_node(tp);
        tp = n;
    }
}

static struct enum_list *ns_parse_enum_text(const char *txt)
{
    /* "up(1) down(2)" */
    struct enum_list *head = NULL, **tail = &head;
    const char *p = txt;
    while (p && *p) {
        char lab[MAXLABEL];
        size_t n = 0;
        while (*p == ' ') p++;
        while (*p && *p != '(' && n < sizeof(lab) - 1) lab[n++] = *p++;
        lab[n] = 0;
        if (*p != '(') break;
        p++;
        {
            struct enum_list *e = (struct enum_list *)calloc(1, sizeof(*e));
            if (!e) break;
            e->value = (int)strtol(p, NULL, 10);
            e->label = mos_ns13_strdup(lab);
            *tail = e;
            tail = &e->next;
        }
        while (*p && *p != ')') p++;
        if (*p) p++;
    }
    return head;
}

/* ------------------------------------------------------------------ MIB embutida */
typedef struct {
    const char *mod, *label, *parent;
    unsigned subid;
    unsigned char type, access;
    const char *hint, *enums, *index;
} ns_builtin;

#define RO MIB_ACCESS_READONLY
#define RW MIB_ACCESS_READWRITE
#define NA MIB_ACCESS_NOACCESS
#define NT MIB_ACCESS_NOTIFY
#define CR MIB_ACCESS_CREATE

static const ns_builtin ns_mos13_builtins[] = {
    {"SNMPv2-SMI", "zeroDotZero", "ccitt", 0, TYPE_OBJIDENTITY, 0, 0, 0, 0},
    {"SNMPv2-SMI", "org", "iso", 3, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "dod", "org", 6, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "internet", "dod", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "directory", "internet", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "mgmt", "internet", 2, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "mib-2", "mgmt", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "transmission", "mib-2", 10, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "experimental", "internet", 3, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "private", "internet", 4, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "enterprises", "private", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "security", "internet", 5, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "snmpV2", "internet", 6, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "snmpDomains", "snmpV2", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "snmpProxys", "snmpV2", 2, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-SMI", "snmpModules", "snmpV2", 3, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "system", "mib-2", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "sysDescr", "system", 1, TYPE_OCTETSTR, RO, "255a", 0, 0},
    {"SNMPv2-MIB", "sysObjectID", "system", 2, TYPE_OBJID, RO, 0, 0, 0},
    {"SNMPv2-MIB", "sysUpTime", "system", 3, TYPE_TIMETICKS, RO, 0, 0, 0},
    {"SNMPv2-MIB", "sysContact", "system", 4, TYPE_OCTETSTR, RW, "255a", 0, 0},
    {"SNMPv2-MIB", "sysName", "system", 5, TYPE_OCTETSTR, RW, "255a", 0, 0},
    {"SNMPv2-MIB", "sysLocation", "system", 6, TYPE_OCTETSTR, RW, "255a", 0, 0},
    {"SNMPv2-MIB", "sysServices", "system", 7, TYPE_INTEGER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "sysORLastChange", "system", 8, TYPE_TIMETICKS, RO, 0, 0, 0},
    {"SNMPv2-MIB", "sysORTable", "system", 9, TYPE_OTHER, NA, 0, 0, 0},
    {"SNMPv2-MIB", "sysOREntry", "sysORTable", 1, TYPE_OTHER, NA, 0, 0, "sysORIndex"},
    {"SNMPv2-MIB", "sysORIndex", "sysOREntry", 1, TYPE_INTEGER, NA, 0, 0, 0},
    {"SNMPv2-MIB", "sysORID", "sysOREntry", 2, TYPE_OBJID, RO, 0, 0, 0},
    {"SNMPv2-MIB", "sysORDescr", "sysOREntry", 3, TYPE_OCTETSTR, RO, "255a", 0, 0},
    {"SNMPv2-MIB", "sysORUpTime", "sysOREntry", 4, TYPE_TIMETICKS, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmp", "mib-2", 11, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpInPkts", "snmp", 1, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpOutPkts", "snmp", 2, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpInBadVersions", "snmp", 3, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpInBadCommunityNames", "snmp", 4, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpInBadCommunityUses", "snmp", 5, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpInASNParseErrs", "snmp", 6, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpEnableAuthenTraps", "snmp", 30, TYPE_INTEGER, RW, 0, "enabled(1) disabled(2)", 0},
    {"SNMPv2-MIB", "snmpSilentDrops", "snmp", 31, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpProxyDrops", "snmp", 32, TYPE_COUNTER, RO, 0, 0, 0},
    {"SNMPv2-MIB", "snmpMIB", "snmpModules", 1, TYPE_MODID, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpMIBObjects", "snmpMIB", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpTrap", "snmpMIBObjects", 4, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpTrapOID", "snmpTrap", 1, TYPE_OBJID, NT, 0, 0, 0},
    {"SNMPv2-MIB", "snmpTrapEnterprise", "snmpTrap", 3, TYPE_OBJID, NT, 0, 0, 0},
    {"SNMPv2-MIB", "snmpTraps", "snmpMIBObjects", 5, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "coldStart", "snmpTraps", 1, TYPE_NOTIFTYPE, 0, 0, 0, 0},
    {"SNMPv2-MIB", "warmStart", "snmpTraps", 2, TYPE_NOTIFTYPE, 0, 0, 0, 0},
    {"SNMPv2-MIB", "authenticationFailure", "snmpTraps", 5, TYPE_NOTIFTYPE, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpSet", "snmpMIBObjects", 6, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMPv2-MIB", "snmpSetSerialNo", "snmpSet", 1, TYPE_INTEGER, RW, 0, 0, 0},
    {"IF-MIB", "interfaces", "mib-2", 2, TYPE_OTHER, 0, 0, 0, 0},
    {"IF-MIB", "ifNumber", "interfaces", 1, TYPE_INTEGER, RO, 0, 0, 0},
    {"IF-MIB", "ifTable", "interfaces", 2, TYPE_OTHER, NA, 0, 0, 0},
    {"IF-MIB", "ifEntry", "ifTable", 1, TYPE_OTHER, NA, 0, 0, "ifIndex"},
    {"IF-MIB", "ifIndex", "ifEntry", 1, TYPE_INTEGER, RO, "d", 0, 0},
    {"IF-MIB", "ifDescr", "ifEntry", 2, TYPE_OCTETSTR, RO, "255a", 0, 0},
    {"IF-MIB", "ifType", "ifEntry", 3, TYPE_INTEGER, RO, 0,
     "other(1) regular1822(2) hdh1822(3) ddnX25(4) rfc877x25(5) ethernetCsmacd(6) iso88023Csmacd(7) iso88024TokenBus(8) "
     "iso88025TokenRing(9) iso88026Man(10) starLan(11) proteon10Mbit(12) proteon80Mbit(13) hyperchannel(14) fddi(15) "
     "lapb(16) sdlc(17) ds1(18) e1(19) basicISDN(20) primaryISDN(21) propPointToPointSerial(22) ppp(23) "
     "softwareLoopback(24) eon(25) ethernet3Mbit(26) nsip(27) slip(28) ultra(29) ds3(30) sip(31) frameRelay(32) "
     "rs232(33) para(34) arcnet(35) arcnetPlus(36) atm(37) miox25(38) sonet(39) x25ple(40) iso88022llc(41) "
     "localTalk(42) smdsDxi(43) frameRelayService(44) v35(45) hssi(46) hippi(47) modem(48) aal5(49) sonetPath(50) "
     "sonetVT(51) smdsIcip(52) propVirtual(53) propMultiplexor(54) ieee80212(55) fibreChannel(56) hippiInterface(57) "
     "frameRelayInterconnect(58) aflane8023(59) aflane8025(60) cctEmul(61) fastEther(62) isdn(63) v11(64) v36(65) "
     "g703at64k(66) g703at2mb(67) qllc(68) fastEtherFX(69) channel(70) ieee80211(71) gif(55) stf(57) bridge(209) "
     "l2vlan(135) l3ipvlan(136) tunnel(131) ieee8023adLag(161) ieee1394(144)",
     0},
    {"IF-MIB", "ifMtu", "ifEntry", 4, TYPE_INTEGER, RO, 0, 0, 0},
    {"IF-MIB", "ifSpeed", "ifEntry", 5, TYPE_GAUGE, RO, 0, 0, 0},
    {"IF-MIB", "ifPhysAddress", "ifEntry", 6, TYPE_OCTETSTR, RO, "1x:", 0, 0},
    {"IF-MIB", "ifAdminStatus", "ifEntry", 7, TYPE_INTEGER, RW, 0, "up(1) down(2) testing(3)", 0},
    {"IF-MIB", "ifOperStatus", "ifEntry", 8, TYPE_INTEGER, RO, 0,
     "up(1) down(2) testing(3) unknown(4) dormant(5) notPresent(6) lowerLayerDown(7)", 0},
    {"IF-MIB", "ifLastChange", "ifEntry", 9, TYPE_TIMETICKS, RO, 0, 0, 0},
    {"IF-MIB", "ifInOctets", "ifEntry", 10, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInUcastPkts", "ifEntry", 11, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInNUcastPkts", "ifEntry", 12, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInDiscards", "ifEntry", 13, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInErrors", "ifEntry", 14, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInUnknownProtos", "ifEntry", 15, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutOctets", "ifEntry", 16, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutUcastPkts", "ifEntry", 17, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutNUcastPkts", "ifEntry", 18, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutDiscards", "ifEntry", 19, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutErrors", "ifEntry", 20, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutQLen", "ifEntry", 21, TYPE_GAUGE, RO, 0, 0, 0},
    {"IF-MIB", "ifSpecific", "ifEntry", 22, TYPE_OBJID, RO, 0, 0, 0},
    {"IF-MIB", "ifMIB", "mib-2", 31, TYPE_MODID, 0, 0, 0, 0},
    {"IF-MIB", "ifMIBObjects", "ifMIB", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"IF-MIB", "ifXTable", "ifMIBObjects", 1, TYPE_OTHER, NA, 0, 0, 0},
    {"IF-MIB", "ifXEntry", "ifXTable", 1, TYPE_OTHER, NA, 0, 0, "ifIndex"},
    {"IF-MIB", "ifName", "ifXEntry", 1, TYPE_OCTETSTR, RO, "255a", 0, 0},
    {"IF-MIB", "ifInMulticastPkts", "ifXEntry", 2, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifInBroadcastPkts", "ifXEntry", 3, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutMulticastPkts", "ifXEntry", 4, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifOutBroadcastPkts", "ifXEntry", 5, TYPE_COUNTER, RO, 0, 0, 0},
    {"IF-MIB", "ifHCInOctets", "ifXEntry", 6, TYPE_COUNTER64, RO, 0, 0, 0},
    {"IF-MIB", "ifHCInUcastPkts", "ifXEntry", 7, TYPE_COUNTER64, RO, 0, 0, 0},
    {"IF-MIB", "ifHCOutOctets", "ifXEntry", 10, TYPE_COUNTER64, RO, 0, 0, 0},
    {"IF-MIB", "ifHCOutUcastPkts", "ifXEntry", 11, TYPE_COUNTER64, RO, 0, 0, 0},
    {"IF-MIB", "ifHighSpeed", "ifXEntry", 15, TYPE_GAUGE, RO, 0, 0, 0},
    {"IF-MIB", "ifAlias", "ifXEntry", 18, TYPE_OCTETSTR, RW, "255a", 0, 0},
    {"IF-MIB", "linkDown", "snmpTraps", 3, TYPE_NOTIFTYPE, 0, 0, 0, 0},
    {"IF-MIB", "linkUp", "snmpTraps", 4, TYPE_NOTIFTYPE, 0, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpFrameworkMIB", "snmpModules", 10, TYPE_MODID, 0, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpFrameworkMIBObjects", "snmpFrameworkMIB", 2, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpEngine", "snmpFrameworkMIBObjects", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpEngineID", "snmpEngine", 1, TYPE_OCTETSTR, RO, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpEngineBoots", "snmpEngine", 2, TYPE_INTEGER, RO, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpEngineTime", "snmpEngine", 3, TYPE_INTEGER, RO, 0, 0, 0},
    {"SNMP-FRAMEWORK-MIB", "snmpEngineMaxMessageSize", "snmpEngine", 4, TYPE_INTEGER, RO, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmp", "enterprises", 8072, TYPE_MODID, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpObjects", "netSnmp", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpEnumerations", "netSnmp", 3, TYPE_OTHER, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpModuleIDs", "netSnmpEnumerations", 1, TYPE_OTHER, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpAgentOIDs", "netSnmpEnumerations", 2, TYPE_OTHER, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpDomains", "netSnmpEnumerations", 3, TYPE_OTHER, 0, 0, 0, 0},
    {"NET-SNMP-MIB", "netSnmpExperimental", "netSnmp", 9999, TYPE_OTHER, 0, 0, 0, 0},
};

static void ns_builtin_load(void)
{
    struct tree *roots[3];
    int smi = ns_module_id("SNMPv2-SMI", NULL);
    unsigned i;
    roots[0] = ns_put(NULL, "ccitt", 0, smi);
    roots[1] = ns_put(NULL, "iso", 1, smi);
    roots[2] = ns_put(NULL, "joint-iso-ccitt", 2, smi);
    (void)roots;
    for (i = 0; i < sizeof(ns_mos13_builtins) / sizeof(ns_mos13_builtins[0]); i++) {
        const ns_builtin *b = &ns_mos13_builtins[i];
        int modid = ns_module_id(b->mod, NULL);
        struct tree *par = ns_find_label(b->parent, -1), *n;
        if (!par) continue;
        n = ns_put(par, b->label, b->subid, modid);
        if (!n) continue;
        if (n->type == TYPE_OTHER) n->type = b->type;
        if (!n->access) n->access = b->access;
        if (!n->status) n->status = MIB_STATUS_CURRENT;
        if (b->hint && !n->hint) n->hint = mos_ns13_strdup(b->hint);
        if (b->enums && !n->enums) n->enums = ns_parse_enum_text(b->enums);
        if (b->index && !n->indexes) {
            n->indexes = (struct index_list *)calloc(1, sizeof(struct index_list));
            if (n->indexes) n->indexes->ilabel = mos_ns13_strdup(b->index);
        }
        set_function(n);
    }
}

/* ------------------------------------------------------------------ leitor de módulos SMI */
enum {
    NS_T_EOF = 0, NS_T_LABEL = 1, NS_T_NUMBER, NS_T_QUOTE, NS_T_EQUALS, NS_T_LBRACE, NS_T_RBRACE, NS_T_LPAREN,
    NS_T_RPAREN, NS_T_COMMA, NS_T_SEMI, NS_T_DOTDOT, NS_T_BAR, NS_T_LBRACKET, NS_T_RBRACKET, NS_T_OTHER
};

static int ns_mib_line;

static int ns_getc(FILE *fp)
{
    int c = getc(fp);
    if (c == '\n') ns_mib_line++;
    return c;
}

static int ns_token(FILE *fp, char *tok, int max, char **qstr)
{
    int c, n = 0;
    if (qstr) *qstr = NULL;
again:
    do c = ns_getc(fp); while (c != -1 && ns_isspace(c));
    if (c == -1) { tok[0] = 0; return NS_T_EOF; }
    if (c == '-') {
        int d = getc(fp);
        if (d == '-') {
            /* comentário até o fim da linha ou até o próximo "--" */
            int prev = 0;
            for (;;) {
                c = ns_getc(fp);
                if (c == -1 || c == '\n') break;
                if (c == '-' && prev == '-' && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM)) break;
                prev = c;
                if (prev == '-') {
                    int e = getc(fp);
                    if (e == '-' && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM)) break;
                    if (e == '\n') { ns_mib_line++; break; }
                    if (e == -1) break;
                    ungetc(e, fp);
                    prev = 0;
                }
            }
            goto again;
        }
        if (d != -1) ungetc(d, fp);
        if (d >= '0' && d <= '9') {
            tok[n++] = '-';
            c = ns_getc(fp);
            goto number;
        }
        tok[0] = '-'; tok[1] = 0;
        return NS_T_OTHER;
    }
    if (c == '"') {
        size_t cap = 256, len = 0;
        char *s = (char *)malloc(cap);
        while ((c = ns_getc(fp)) != -1 && c != '"') {
            if (len + 2 >= cap) {
                char *ns = (char *)realloc(s, cap * 2);
                if (!ns) break;
                s = ns;
                cap *= 2;
            }
            if (s) s[len++] = (char)c;
        }
        if (s) s[len] = 0;
        if (qstr) *qstr = s;
        else free(s);
        snprintf(tok, (size_t)max, "%.*s", max > 1 ? max - 1 : 0, s ? s : "");
        return NS_T_QUOTE;
    }
    if (c == '\'') {
        /* 'xxxx'H ou 'xxxx'B: vale como número */
        while ((c = ns_getc(fp)) != -1 && c != '\'')
            if (n < max - 1) tok[n++] = (char)c;
        c = getc(fp);
        if (c != 'H' && c != 'h' && c != 'B' && c != 'b' && c != -1) ungetc(c, fp);
        tok[n] = 0;
        return NS_T_NUMBER;
    }
    switch (c) {
    case '{': strcpy(tok, "{"); return NS_T_LBRACE;
    case '}': strcpy(tok, "}"); return NS_T_RBRACE;
    case '(': strcpy(tok, "("); return NS_T_LPAREN;
    case ')': strcpy(tok, ")"); return NS_T_RPAREN;
    case ',': strcpy(tok, ","); return NS_T_COMMA;
    case ';': strcpy(tok, ";"); return NS_T_SEMI;
    case '|': strcpy(tok, "|"); return NS_T_BAR;
    case '[': strcpy(tok, "["); return NS_T_LBRACKET;
    case ']': strcpy(tok, "]"); return NS_T_RBRACKET;
    case '.': {
        int d = getc(fp);
        if (d == '.') { strcpy(tok, ".."); return NS_T_DOTDOT; }
        if (d != -1) ungetc(d, fp);
        strcpy(tok, ".");
        return NS_T_OTHER;
    }
    case ':': {
        int d = getc(fp), e;
        if (d == ':') {
            e = getc(fp);
            if (e == '=') { strcpy(tok, "::="); return NS_T_EQUALS; }
            if (e != -1) ungetc(e, fp);
        } else if (d != -1) ungetc(d, fp);
        strcpy(tok, ":");
        return NS_T_OTHER;
    }
    default: break;
    }
    if (c >= '0' && c <= '9') {
    number:
        while (c != -1 && ns_isdigit(c)) {
            if (n < max - 1) tok[n++] = (char)c;
            c = ns_getc(fp);
        }
        if (c != -1) {
            if (c == '\n') ns_mib_line--;
            ungetc(c, fp);
        }
        tok[n] = 0;
        return NS_T_NUMBER;
    }
    if (ns_isalpha(c) || c == '_') {
        while (c != -1 && (ns_isalnum(c) || c == '-' || c == '_')) {
            if (c == '-') {
                int d = getc(fp);
                if (d == '-') {
                    /* começo de comentário colado no rótulo */
                    ungetc(d, fp);
                    ungetc(c, fp);
                    c = -2;
                    break;
                }
                if (d != -1) ungetc(d, fp);
            }
            if (n < max - 1) tok[n++] = (char)c;
            c = ns_getc(fp);
        }
        if (c >= 0) {
            if (c == '\n') ns_mib_line--;
            ungetc(c, fp);
        }
        tok[n] = 0;
        return NS_T_LABEL;
    }
    tok[0] = (char)c;
    tok[1] = 0;
    return NS_T_OTHER;
}

int snmp_get_token(FILE *fp, char *token, int maxtlen)
{
    if (!fp || !token || maxtlen <= 0) return NS_T_EOF;
    return ns_token(fp, token, maxtlen, NULL);
}

static int ns_type_from_syntax(const char *t1, const char *t2, int *tcidx, int modid)
{
    ns_tc *tc;
    *tcidx = -1;
    if (!strcmp(t1, "INTEGER") || !strcmp(t1, "Integer32")) return !strcmp(t1, "Integer32") ? TYPE_INTEGER32 : TYPE_INTEGER;
    if (!strcmp(t1, "OCTET") && t2 && !strcmp(t2, "STRING")) return TYPE_OCTETSTR;
    if (!strcmp(t1, "OBJECT") && t2 && !strcmp(t2, "IDENTIFIER")) return TYPE_OBJID;
    if (!strcmp(t1, "IpAddress")) return TYPE_IPADDR;
    if (!strcmp(t1, "NetworkAddress")) return TYPE_NETADDR;
    if (!strcmp(t1, "Counter32") || !strcmp(t1, "Counter")) return TYPE_COUNTER;
    if (!strcmp(t1, "Gauge32") || !strcmp(t1, "Gauge")) return TYPE_GAUGE;
    if (!strcmp(t1, "Unsigned32")) return TYPE_UNSIGNED32;
    if (!strcmp(t1, "UInteger32")) return TYPE_UINTEGER;
    if (!strcmp(t1, "TimeTicks")) return TYPE_TIMETICKS;
    if (!strcmp(t1, "Opaque")) return TYPE_OPAQUE;
    if (!strcmp(t1, "Counter64")) return TYPE_COUNTER64;
    if (!strcmp(t1, "BITS")) return TYPE_BITSTRING;
    if (!strcmp(t1, "NsapAddress")) return TYPE_NSAPADDRESS;
    if (!strcmp(t1, "NULL")) return TYPE_NULL;
    if (!strcmp(t1, "SEQUENCE")) return TYPE_OTHER;
    for (tc = ns_tcs; tc; tc = tc->next)
        if (!strcmp(tc->descriptor, t1) && (tc->modid == modid || 1)) {
            *tcidx = tc->idx;
            return tc->type;
        }
    if (!strcmp(t1, "DisplayString") || !strcmp(t1, "SnmpAdminString") || !strcmp(t1, "PhysAddress") ||
        !strcmp(t1, "MacAddress") || !strcmp(t1, "DateAndTime") || !strcmp(t1, "OwnerString"))
        return TYPE_OCTETSTR;
    if (!strcmp(t1, "TruthValue") || !strcmp(t1, "RowStatus") || !strcmp(t1, "StorageType") ||
        !strcmp(t1, "InterfaceIndex") || !strcmp(t1, "TestAndIncr"))
        return TYPE_INTEGER;
    if (!strcmp(t1, "AutonomousType") || !strcmp(t1, "RowPointer") || !strcmp(t1, "VariablePointer")) return TYPE_OBJID;
    if (!strcmp(t1, "TimeStamp") || !strcmp(t1, "TimeInterval")) return TYPE_TIMETICKS;
    return TYPE_OTHER;
}

static ns_tc *ns_tc_by_index(int idx)
{
    ns_tc *tc;
    for (tc = ns_tcs; tc; tc = tc->next)
        if (tc->idx == idx) return tc;
    return NULL;
}

const char *get_tc_descriptor(int tc_index)
{
    ns_tc *tc = ns_tc_by_index(tc_index);
    return tc ? tc->descriptor : NULL;
}

const char *get_tc_description(int tc_index)
{
    ns_tc *tc = ns_tc_by_index(tc_index);
    return tc ? tc->description : NULL;
}

typedef struct {
    FILE *fp;
    const char *file;
    int modid;
    char tok[MAXTOKEN];
    int ttype;
    char *qstr;
    int pushed;
} ns_lex;

static int ns_next(ns_lex *lx)
{
    if (lx->pushed) {
        lx->pushed = 0;
        return lx->ttype;
    }
    free(lx->qstr);
    lx->qstr = NULL;
    lx->ttype = ns_token(lx->fp, lx->tok, sizeof(lx->tok), &lx->qstr);
    return lx->ttype;
}

static void ns_push(ns_lex *lx) { lx->pushed = 1; }

static void ns_mib_err(ns_lex *lx, const char *msg)
{
    ns_mib_errors++;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_ERRORS))
        snmp_log(LOG_ERR, "%s: At line %d in %s\n", msg, ns_mib_line, lx->file ? lx->file : "(none)");
}

/* pula um bloco equilibrado a partir de "{" ou "(" já lido */
static void ns_skip_group(ns_lex *lx, int open)
{
    int depth = 1, close = open == NS_T_LBRACE ? NS_T_RBRACE : NS_T_RPAREN;
    while (depth > 0) {
        int t = ns_next(lx);
        if (t == NS_T_EOF) return;
        if (t == open) depth++;
        else if (t == close) depth--;
    }
}

/* lê "{ a(1), b(2) }" (enum) */
static struct enum_list *ns_read_enums(ns_lex *lx)
{
    struct enum_list *head = NULL, **tail = &head;
    for (;;) {
        int t = ns_next(lx);
        if (t == NS_T_RBRACE || t == NS_T_EOF) break;
        if (t == NS_T_LABEL) {
            char lab[MAXTOKEN];
            snprintf(lab, sizeof(lab), "%s", lx->tok);
            if (ns_next(lx) == NS_T_LPAREN && ns_next(lx) == NS_T_NUMBER) {
                struct enum_list *e = (struct enum_list *)calloc(1, sizeof(*e));
                if (e) {
                    e->label = mos_ns13_strdup(lab);
                    e->value = atoi(lx->tok);
                    *tail = e;
                    tail = &e->next;
                }
                ns_next(lx);
            }
        }
    }
    return head;
}

/* lê "(1..10 | 20)" ou "(SIZE (0..255))" */
static struct range_list *ns_read_ranges(ns_lex *lx)
{
    struct range_list *head = NULL, **tail = &head;
    int depth = 1;
    while (depth > 0) {
        int t = ns_next(lx);
        if (t == NS_T_EOF) break;
        if (t == NS_T_LPAREN) { depth++; continue; }
        if (t == NS_T_RPAREN) { depth--; continue; }
        if (t == NS_T_NUMBER) {
            struct range_list *r = (struct range_list *)calloc(1, sizeof(*r));
            if (!r) break;
            r->low = r->high = (int)strtol(lx->tok, NULL, 10);
            if (ns_next(lx) == NS_T_DOTDOT) {
                if (ns_next(lx) == NS_T_NUMBER) r->high = (int)strtol(lx->tok, NULL, 10);
            } else {
                ns_push(lx);
            }
            *tail = r;
            tail = &r->next;
        }
    }
    return head;
}

typedef struct {
    int type, tcidx;
    struct enum_list *enums;
    struct range_list *ranges;
} ns_syntax;

static void ns_read_syntax(ns_lex *lx, ns_syntax *sx)
{
    char t1[MAXTOKEN];
    int t = ns_next(lx);
    memset(sx, 0, sizeof(*sx));
    sx->tcidx = -1;
    if (t != NS_T_LABEL) return;
    snprintf(t1, sizeof(t1), "%s", lx->tok);
    if (!strcmp(t1, "OCTET") || !strcmp(t1, "OBJECT") || !strcmp(t1, "SEQUENCE")) {
        char t2[MAXTOKEN];
        ns_next(lx);
        snprintf(t2, sizeof(t2), "%s", lx->tok);
        sx->type = ns_type_from_syntax(t1, t2, &sx->tcidx, lx->modid);
        if (!strcmp(t1, "SEQUENCE")) {
            if (!strcmp(t2, "OF")) ns_next(lx);
            else if (lx->ttype == NS_T_LBRACE) ns_skip_group(lx, NS_T_LBRACE);
            return;
        }
    } else {
        sx->type = ns_type_from_syntax(t1, NULL, &sx->tcidx, lx->modid);
    }
    t = ns_next(lx);
    if (t == NS_T_LBRACE) sx->enums = ns_read_enums(lx);
    else if (t == NS_T_LPAREN) sx->ranges = ns_read_ranges(lx);
    else ns_push(lx);
}

/* lê "{ parent n }" ou "{ iso org(3) dod(6) 1 }"; cria os nós e devolve o último */
static struct tree *ns_read_oid_value(ns_lex *lx, const char *label)
{
    struct tree *cur = NULL;
    char pend[MAXTOKEN];
    int have_pend = 0, first = 1;
    for (;;) {
        int t = ns_next(lx);
        if (t == NS_T_RBRACE || t == NS_T_EOF) break;
        if (t == NS_T_LABEL) {
            char lab[MAXTOKEN];
            snprintf(lab, sizeof(lab), "%s", lx->tok);
            t = ns_next(lx);
            if (t == NS_T_LPAREN) {
                ns_next(lx);
                {
                    u_long n = strtoul(lx->tok, NULL, 10);
                    cur = ns_put(cur, lab, n, lx->modid);
                }
                ns_next(lx);
            } else {
                ns_push(lx);
                if (first) {
                    cur = ns_find_label(lab, lx->modid);
                    if (!cur) {
                        snprintf(pend, sizeof(pend), "%s", lab);
                        have_pend = 1;
                    }
                } else {
                    cur = ns_find_label(lab, lx->modid);
                }
            }
        } else if (t == NS_T_NUMBER) {
            u_long n = strtoul(lx->tok, NULL, 10);
            if (have_pend) {
                /* pai ainda desconhecido: fica órfão até ele aparecer */
                struct tree *o = ns_new_node(label, n, lx->modid);
                if (o) {
                    o->augments = mos_ns13_strdup(pend);
                    o->next_peer = ns_orphans;
                    ns_orphans = o;
                }
                ns_skip_group(lx, NS_T_LBRACE);
                return o ? (struct tree *)(void *)o : NULL;
            }
            /* o último número leva o rótulo da definição */
            t = ns_next(lx);
            ns_push(lx);
            cur = ns_put(cur, t == NS_T_RBRACE ? label : NULL, n, lx->modid);
        }
        first = 0;
    }
    return have_pend ? NULL : cur;
}

static int ns_is_orphan(struct tree *tp)
{
    struct tree *o;
    for (o = ns_orphans; o; o = o->next_peer)
        if (o == tp) return 1;
    return 0;
}

void adopt_orphans(void)
{
    int changed = 1;
    while (changed) {
        struct tree **pp = &ns_orphans, *o;
        changed = 0;
        while ((o = *pp)) {
            struct tree *par = ns_find_label(o->augments, -1);
            if (par) {
                struct tree *existing;
                *pp = o->next_peer;
                o->next_peer = NULL;
                free(o->augments);
                o->augments = NULL;
                existing = ns_child(par, o->subid);
                if (existing) {
                    /* um nó igual já existe: copia os atributos e descarta o órfão */
                    if (!existing->label || strcmp(existing->label, o->label)) {
                        ns_hash_del(existing);
                        free(existing->label);
                        existing->label = o->label;
                        o->label = NULL;
                        ns_hash_add(existing);
                    }
                    if (existing->type == TYPE_OTHER) existing->type = o->type;
                    if (!existing->hint) { existing->hint = o->hint; o->hint = NULL; }
                    if (!existing->enums) { existing->enums = o->enums; o->enums = NULL; }
                    if (!existing->indexes) { existing->indexes = o->indexes; o->indexes = NULL; }
                    if (!existing->description) { existing->description = o->description; o->description = NULL; }
                    if (!existing->access) existing->access = o->access;
                    if (!existing->status) existing->status = o->status;
                    ns_add_module_to_node(existing, o->modid);
                    set_function(existing);
                    if (o->module_list != &o->modid) free(o->module_list);
                    ns_free_enums(o->enums);
                    ns_free_ranges(o->ranges);
                    ns_free_indexes(o->indexes);
                    free(o->label); free(o->hint); free(o->units); free(o->description);
                    free(o->reference); free(o->defaultValue);
                    free(o);
                } else {
                    ns_link_child(par, o);
                    ns_hash_add(o);
                }
                changed = 1;
            } else {
                pp = &o->next_peer;
            }
        }
    }
}

static int ns_macro_type(const char *m)
{
    if (!strcmp(m, "OBJECT-TYPE")) return TYPE_OTHER;
    if (!strcmp(m, "NOTIFICATION-TYPE")) return TYPE_NOTIFTYPE;
    if (!strcmp(m, "TRAP-TYPE")) return TYPE_TRAPTYPE;
    if (!strcmp(m, "OBJECT-GROUP")) return TYPE_OBJGROUP;
    if (!strcmp(m, "NOTIFICATION-GROUP")) return TYPE_NOTIFGROUP;
    if (!strcmp(m, "MODULE-IDENTITY")) return TYPE_MODID;
    if (!strcmp(m, "AGENT-CAPABILITIES")) return TYPE_AGENTCAP;
    if (!strcmp(m, "MODULE-COMPLIANCE")) return TYPE_MODCOMP;
    if (!strcmp(m, "OBJECT-IDENTITY")) return TYPE_OBJIDENTITY;
    return -1;
}

static int ns_access_of(const char *s)
{
    if (!strcmp(s, "read-only")) return MIB_ACCESS_READONLY;
    if (!strcmp(s, "read-write")) return MIB_ACCESS_READWRITE;
    if (!strcmp(s, "write-only")) return MIB_ACCESS_WRITEONLY;
    if (!strcmp(s, "not-accessible")) return MIB_ACCESS_NOACCESS;
    if (!strcmp(s, "accessible-for-notify")) return MIB_ACCESS_NOTIFY;
    if (!strcmp(s, "read-create")) return MIB_ACCESS_CREATE;
    return 0;
}

static int ns_status_of(const char *s)
{
    if (!strcmp(s, "mandatory")) return MIB_STATUS_MANDATORY;
    if (!strcmp(s, "optional")) return MIB_STATUS_OPTIONAL;
    if (!strcmp(s, "obsolete")) return MIB_STATUS_OBSOLETE;
    if (!strcmp(s, "deprecated")) return MIB_STATUS_DEPRECATED;
    if (!strcmp(s, "current")) return MIB_STATUS_CURRENT;
    return 0;
}

static void ns_apply(struct tree *n, int mtype, ns_syntax *sx, int access, int status, char *hint, char *units,
                     char *descr, char *ref, struct index_list *ix, char *augments, struct varbind_list *vb, char *defval)
{
    if (!n) {
        ns_free_enums(sx->enums);
        ns_free_ranges(sx->ranges);
        ns_free_indexes(ix);
        ns_free_varbinds(vb);
        free(hint); free(units); free(descr); free(ref); free(augments); free(defval);
        return;
    }
    if (mtype == TYPE_OTHER) {
        n->type = sx->type;
        n->tc_index = sx->tcidx;
    } else if (mtype > 0) {
        n->type = mtype;
    }
    if (sx->enums) { ns_free_enums(n->enums); n->enums = sx->enums; }
    else if (sx->tcidx >= 0 && !n->enums) {
        ns_tc *tc = ns_tc_by_index(sx->tcidx);
        if (tc && tc->enums) {
            struct enum_list *s, *h = NULL, **t = &h;
            for (s = tc->enums; s; s = s->next) {
                struct enum_list *e = (struct enum_list *)calloc(1, sizeof(*e));
                if (!e) break;
                e->value = s->value;
                e->label = mos_ns13_strdup(s->label);
                *t = e;
                t = &e->next;
            }
            n->enums = h;
        }
    }
    if (sx->ranges) { ns_free_ranges(n->ranges); n->ranges = sx->ranges; }
    if (access) n->access = access;
    if (status) n->status = status;
    if (!hint && sx->tcidx >= 0) {
        ns_tc *tc = ns_tc_by_index(sx->tcidx);
        if (tc && tc->hint) hint = mos_ns13_strdup(tc->hint);
    }
    if (hint) { free(n->hint); n->hint = hint; }
    if (units) { free(n->units); n->units = units; }
    if (descr) {
        if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS)) { free(n->description); n->description = descr; }
        else free(descr);
    }
    if (ref) { free(n->reference); n->reference = ref; }
    if (ix) { ns_free_indexes(n->indexes); n->indexes = ix; }
    if (augments) {
        if (ns_is_orphan(n)) free(augments);
        else { free(n->augments); n->augments = augments; }
    }
    if (vb) { ns_free_varbinds(n->varbinds); n->varbinds = vb; }
    if (defval) { free(n->defaultValue); n->defaultValue = defval; }
    if (!ns_is_orphan(n)) set_function(n);
}

static char *ns_take_q(ns_lex *lx)
{
    char *s = lx->qstr;
    lx->qstr = NULL;
    return s;
}

/* uma definição de macro: lê as cláusulas até "::=" e o valor */
static void ns_parse_macro(ns_lex *lx, const char *label, int mtype)
{
    ns_syntax sx;
    int access = 0, status = 0, got_syntax = 0;
    char *hint = NULL, *units = NULL, *descr = NULL, *ref = NULL, *augments = NULL, *defval = NULL;
    struct index_list *ix = NULL, **ixt = &ix;
    struct varbind_list *vb = NULL, **vbt = &vb;
    memset(&sx, 0, sizeof(sx));
    sx.tcidx = -1;
    for (;;) {
        int t = ns_next(lx);
        if (t == NS_T_EOF) break;
        if (t == NS_T_EQUALS) break;
        if (t != NS_T_LABEL) continue;
        if (!strcmp(lx->tok, "SYNTAX") && !got_syntax) {
            ns_read_syntax(lx, &sx);
            got_syntax = 1;
        } else if (!strcmp(lx->tok, "MAX-ACCESS") || !strcmp(lx->tok, "ACCESS") || !strcmp(lx->tok, "MIN-ACCESS")) {
            if (ns_next(lx) == NS_T_LABEL && !access) access = ns_access_of(lx->tok);
        } else if (!strcmp(lx->tok, "STATUS")) {
            if (ns_next(lx) == NS_T_LABEL && !status) status = ns_status_of(lx->tok);
        } else if (!strcmp(lx->tok, "UNITS")) {
            if (ns_next(lx) == NS_T_QUOTE && !units) units = ns_take_q(lx);
        } else if (!strcmp(lx->tok, "DISPLAY-HINT")) {
            if (ns_next(lx) == NS_T_QUOTE && !hint) hint = ns_take_q(lx);
        } else if (!strcmp(lx->tok, "DESCRIPTION")) {
            if (ns_next(lx) == NS_T_QUOTE && !descr) descr = ns_take_q(lx);
        } else if (!strcmp(lx->tok, "REFERENCE")) {
            if (ns_next(lx) == NS_T_QUOTE && !ref) ref = ns_take_q(lx);
        } else if (!strcmp(lx->tok, "INDEX")) {
            if (ns_next(lx) == NS_T_LBRACE) {
                int implied = 0;
                for (;;) {
                    t = ns_next(lx);
                    if (t == NS_T_RBRACE || t == NS_T_EOF) break;
                    if (t == NS_T_LABEL) {
                        if (!strcmp(lx->tok, "IMPLIED")) { implied = 1; continue; }
                        {
                            struct index_list *i = (struct index_list *)calloc(1, sizeof(*i));
                            if (i) {
                                i->ilabel = mos_ns13_strdup(lx->tok);
                                i->isimplied = (char)implied;
                                *ixt = i;
                                ixt = &i->next;
                            }
                        }
                        implied = 0;
                    }
                }
            }
        } else if (!strcmp(lx->tok, "AUGMENTS")) {
            if (ns_next(lx) == NS_T_LBRACE) {
                if (ns_next(lx) == NS_T_LABEL && !augments) augments = mos_ns13_strdup(lx->tok);
                ns_skip_group(lx, NS_T_LBRACE);
            }
        } else if (!strcmp(lx->tok, "OBJECTS") || !strcmp(lx->tok, "VARIABLES") || !strcmp(lx->tok, "NOTIFICATIONS")) {
            if (ns_next(lx) == NS_T_LBRACE) {
                for (;;) {
                    t = ns_next(lx);
                    if (t == NS_T_RBRACE || t == NS_T_EOF) break;
                    if (t == NS_T_LABEL) {
                        struct varbind_list *v = (struct varbind_list *)calloc(1, sizeof(*v));
                        if (v) {
                            v->vblabel = mos_ns13_strdup(lx->tok);
                            *vbt = v;
                            vbt = &v->next;
                        }
                    }
                }
            }
        } else if (!strcmp(lx->tok, "DEFVAL")) {
            if (ns_next(lx) == NS_T_LBRACE) {
                char buf[256];
                size_t o = 0;
                int depth = 1;
                buf[0] = 0;
                while (depth > 0) {
                    t = ns_next(lx);
                    if (t == NS_T_EOF) break;
                    if (t == NS_T_LBRACE) depth++;
                    if (t == NS_T_RBRACE && --depth == 0) break;
                    if (o < sizeof(buf) - 2)
                        o += (size_t)snprintf(buf + o, sizeof(buf) - o, t == NS_T_QUOTE ? "%s\"%s\"" : "%s%s", o ? " " : "", lx->tok);
                }
                if (!defval) defval = mos_ns13_strdup(buf);
            }
        } else if (!strcmp(lx->tok, "MODULE") && mtype == TYPE_MODCOMP) {
            /* MODULE-COMPLIANCE tem SYNTAX dentro de OBJECT: não vale para o nó */
            got_syntax = 1;
        }
    }
    if (lx->ttype != NS_T_EQUALS) {
        ns_apply(NULL, mtype, &sx, access, status, hint, units, descr, ref, ix, augments, vb, defval);
        return;
    }
    if (mtype == TYPE_TRAPTYPE) {
        /* TRAP-TYPE ::= número; o nó fica em enterprise.0.número */
        ns_next(lx);
        ns_apply(NULL, mtype, &sx, access, status, hint, units, descr, ref, ix, augments, vb, defval);
        return;
    }
    if (ns_next(lx) != NS_T_LBRACE) {
        ns_mib_err(lx, "Expected \"{\"");
        ns_apply(NULL, mtype, &sx, access, status, hint, units, descr, ref, ix, augments, vb, defval);
        return;
    }
    {
        struct tree *n = ns_read_oid_value(lx, label);
        if (!n) {
            struct tree *o;
            for (o = ns_orphans; o; o = o->next_peer)
                if (o->label && !strcmp(o->label, label)) { n = o; break; }
        }
        ns_apply(n, mtype, &sx, access, status, hint, units, descr, ref, ix, augments, vb, defval);
    }
}

static void ns_parse_tc(ns_lex *lx, const char *name)
{
    /* Nome ::= TEXTUAL-CONVENTION ... SYNTAX tipo   ou   Nome ::= tipo */
    ns_tc *tc = (ns_tc *)calloc(1, sizeof(*tc));
    int t = ns_next(lx);
    if (!tc) return;
    tc->descriptor = mos_ns13_strdup(name);
    tc->modid = lx->modid;
    tc->idx = ns_ntc++;
    if (t == NS_T_LABEL && !strcmp(lx->tok, "TEXTUAL-CONVENTION")) {
        for (;;) {
            t = ns_next(lx);
            if (t == NS_T_EOF) break;
            if (t != NS_T_LABEL) continue;
            if (!strcmp(lx->tok, "DISPLAY-HINT")) {
                if (ns_next(lx) == NS_T_QUOTE) tc->hint = ns_take_q(lx);
            } else if (!strcmp(lx->tok, "DESCRIPTION")) {
                if (ns_next(lx) == NS_T_QUOTE) tc->description = ns_take_q(lx);
            } else if (!strcmp(lx->tok, "SYNTAX")) {
                ns_syntax sx;
                ns_read_syntax(lx, &sx);
                tc->type = sx.type;
                tc->enums = sx.enums;
                tc->ranges = sx.ranges;
                break;
            }
        }
    } else if (t == NS_T_LABEL && !strcmp(lx->tok, "SEQUENCE")) {
        ns_next(lx);
        if (lx->ttype == NS_T_LBRACE) ns_skip_group(lx, NS_T_LBRACE);
        free(tc->descriptor);
        free(tc);
        ns_ntc--;
        return;
    } else if (t == NS_T_LBRACKET) {
        /* [APPLICATION n] IMPLICIT tipo: tipo do SMI, já embutido */
        while ((t = ns_next(lx)) != NS_T_RBRACKET && t != NS_T_EOF)
            ;
        ns_next(lx);
        if (!strcmp(lx->tok, "IMPLICIT")) ns_next(lx);
        ns_push(lx);
        {
            ns_syntax sx;
            ns_read_syntax(lx, &sx);
            tc->type = sx.type;
            tc->enums = sx.enums;
            tc->ranges = sx.ranges;
        }
    } else {
        ns_push(lx);
        {
            ns_syntax sx;
            ns_read_syntax(lx, &sx);
            tc->type = sx.type;
            tc->enums = sx.enums;
            tc->ranges = sx.ranges;
        }
    }
    tc->next = ns_tcs;
    ns_tcs = tc;
}

static int ns_parse_module_fp(FILE *fp, const char *file, const char *expect)
{
    ns_lex lx;
    char modname[MAXTOKEN];
    int t;
    memset(&lx, 0, sizeof(lx));
    lx.fp = fp;
    lx.file = file;
    ns_mib_line = 1;
    t = ns_next(&lx);
    if (t != NS_T_LABEL) return -1;
    snprintf(modname, sizeof(modname), "%s", lx.tok);
    if (expect && strcmp(expect, modname) != 0) return -1;
    if (ns_next(&lx) != NS_T_LABEL || strcmp(lx.tok, "DEFINITIONS")) return -1;
    if (ns_next(&lx) != NS_T_EQUALS) return -1;
    if (ns_next(&lx) != NS_T_LABEL || strcmp(lx.tok, "BEGIN")) return -1;
    lx.modid = ns_module_id(modname, file);
    for (;;) {
        char label[MAXTOKEN];
        t = ns_next(&lx);
        if (t == NS_T_EOF) break;
        if (t != NS_T_LABEL) continue;
        if (!strcmp(lx.tok, "END")) break;
        if (!strcmp(lx.tok, "IMPORTS")) {
            /* importa: os módulos citados em FROM são carregados se existirem */
            char from[MAXTOKEN];
            while ((t = ns_next(&lx)) != NS_T_SEMI && t != NS_T_EOF) {
                if (t == NS_T_LABEL && !strcmp(lx.tok, "FROM")) {
                    if (ns_next(&lx) == NS_T_LABEL) {
                        snprintf(from, sizeof(from), "%s", lx.tok);
                        if (which_module(from) < 0 || !find_module(which_module(from))->file) {
                            long pos = ftell(fp);
                            int line = ns_mib_line;
                            read_module(from);
                            fseek(fp, pos, 0);
                            ns_mib_line = line;
                        }
                    }
                }
            }
            continue;
        }
        if (!strcmp(lx.tok, "EXPORTS")) {
            while ((t = ns_next(&lx)) != NS_T_SEMI && t != NS_T_EOF)
                ;
            continue;
        }
        snprintf(label, sizeof(label), "%s", lx.tok);
        t = ns_next(&lx);
        if (t == NS_T_EQUALS) {
            ns_parse_tc(&lx, label);
            continue;
        }
        if (t == NS_T_LABEL && !strcmp(lx.tok, "MACRO")) {
            /* definição de macro do SMI: pula até END */
            while ((t = ns_next(&lx)) != NS_T_EOF)
                if (t == NS_T_LABEL && !strcmp(lx.tok, "END")) break;
            continue;
        }
        if (t == NS_T_LABEL && !strcmp(lx.tok, "OBJECT")) {
            if (ns_next(&lx) == NS_T_LABEL && !strcmp(lx.tok, "IDENTIFIER")) {
                if (ns_next(&lx) == NS_T_EQUALS && ns_next(&lx) == NS_T_LBRACE) {
                    struct tree *n = ns_read_oid_value(&lx, label);
                    if (n && !ns_is_orphan(n) && n->type == TYPE_OTHER) set_function(n);
                }
            }
            continue;
        }
        if (t == NS_T_LABEL) {
            int mt = ns_macro_type(lx.tok);
            if (mt >= 0) {
                ns_parse_macro(&lx, label, mt);
                continue;
            }
        }
        if (t == NS_T_LBRACE) ns_skip_group(&lx, NS_T_LBRACE);
    }
    free(lx.qstr);
    adopt_orphans();
    return lx.modid;
}

int get_mib_parse_error_count(void) { return ns_mib_errors; }

/* ------------------------------------------------------------------ índice de arquivos por módulo */
typedef struct ns_mfile {
    char *module, *file;
    struct ns_mfile *next;
} ns_mfile;
static ns_mfile *ns_mfiles;

int add_mibfile(const char *tmpstr, const char *d_name, FILE *ip)
{
    FILE *fp;
    char tok[MAXTOKEN], tok2[MAXTOKEN];
    if (!tmpstr) return 1;
    fp = fopen(tmpstr, "r");
    if (!fp) return 1;
    ns_mib_line = 1;
    if (ns_token(fp, tok, sizeof(tok), NULL) == NS_T_LABEL && ns_token(fp, tok2, sizeof(tok2), NULL) == NS_T_LABEL &&
        !strcmp(tok2, "DEFINITIONS")) {
        ns_mfile *m = (ns_mfile *)calloc(1, sizeof(*m));
        if (m) {
            m->module = mos_ns13_strdup(tok);
            m->file = mos_ns13_strdup(tmpstr);
            m->next = ns_mfiles;
            ns_mfiles = m;
        }
        if (ip) fprintf(ip, "%s %s\n", tok, d_name ? d_name : tmpstr);
        fclose(fp);
        return 0;
    }
    fclose(fp);
    return 1;
}

int add_mibdir(const char *dirname)
{
    void *dir;
    struct dirent *e;
    int count = 0;
    char path[SNMP_MAXPATH];
    if (!dirname) return -1;
    dir = opendir(dirname);
    if (!dir) return -1;
    while ((e = readdir(dir))) {
        struct stat st;
        if (e->d_name[0] == '.') continue;
        if (strchr(e->d_name, '~')) continue;
        snprintf(path, sizeof(path), "%s/%s", dirname, e->d_name);
        if (stat(path, &st) != 0 || S_ISDIR(st.st_mode)) continue;
        if (add_mibfile(path, e->d_name, NULL) == 0) count++;
    }
    closedir(dir);
    return count;
}

static const char *ns_mibfile_for(const char *module)
{
    ns_mfile *m;
    for (m = ns_mfiles; m; m = m->next)
        if (!strcmp(m->module, module)) return m->file;
    return NULL;
}

FILE *netsnmp_mibindex_new(const char *dirname)
{
    char path[SNMP_MAXPATH];
    const char *pd = get_persistent_directory();
    if (!dirname) return NULL;
    snprintf(path, sizeof(path), "%s/mib_indexes", pd);
    mkdirhier(path, 0700, 0);
    snprintf(path, sizeof(path), "%s/mib_indexes/0", pd);
    {
        FILE *f = fopen(path, "w");
        if (f) fprintf(f, "DIR %s\n", dirname);
        return f;
    }
}

void netsnmp_mibindex_load(void)
{
    char path[SNMP_MAXPATH], line[SNMP_MAXPATH + 64];
    FILE *f;
    snprintf(path, sizeof(path), "%s/mib_indexes/0", get_persistent_directory());
    f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        char mod[MAXTOKEN], file[SNMP_MAXPATH];
        char *p = copy_nword(line, mod, sizeof(mod));
        if (!strcmp(mod, "DIR") || !p) continue;
        copy_nword(p, file, sizeof(file));
        if (!ns_mibfile_for(mod)) {
            ns_mfile *m = (ns_mfile *)calloc(1, sizeof(*m));
            if (!m) break;
            m->module = mos_ns13_strdup(mod);
            m->file = mos_ns13_strdup(file);
            m->next = ns_mfiles;
            ns_mfiles = m;
        }
    }
    fclose(f);
}

char *netsnmp_mibindex_lookup(const char *dirname)
{
    static char r[SNMP_MAXPATH];
    char path[SNMP_MAXPATH], line[SNMP_MAXPATH + 8];
    FILE *f;
    if (!dirname) return NULL;
    snprintf(path, sizeof(path), "%s/mib_indexes/0", get_persistent_directory());
    f = fopen(path, "r");
    if (!f) return NULL;
    if (fgets(line, sizeof(line), f) && !strncmp(line, "DIR ", 4)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!strcmp(line + 4, dirname)) {
            fclose(f);
            snprintf(r, sizeof(r), "%s", path);
            return r;
        }
    }
    fclose(f);
    return NULL;
}

static void ns_expand_home(const char *in, char *out, size_t outlen)
{
    const char *home = netsnmp_getenv("HOME");
    if (!strncmp(in, "$HOME", 5)) snprintf(out, outlen, "%s%s", home ? home : "", in + 5);
    else snprintf(out, outlen, "%s", in);
}

static void ns_index_mibdirs(void)
{
    char *dup, *dir, *st;
    const char *dirs = netsnmp_get_mib_directory();
    if (!dirs) return;
    dup = mos_ns13_strdup(*dirs == '+' ? dirs + 1 : dirs);
    if (!dup) return;
    for (dir = strtok_r(dup, ":", &st); dir; dir = strtok_r(NULL, ":", &st)) {
        char d[SNMP_MAXPATH];
        ns_expand_home(dir, d, sizeof(d));
        add_mibdir(d);
    }
    free(dup);
}

char *netsnmp_get_mib_directory(void)
{
    const char *e;
    if (ns_mibdirs) return ns_mibdirs;
    e = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIBDIRS);
    if (!e) e = netsnmp_getenv("MIBDIRS");
    if (!e) e = NETSNMP_DEFAULT_MIBDIRS;
    if (*e == '+') {
        size_t n = strlen(e) + strlen(NETSNMP_DEFAULT_MIBDIRS) + 2;
        ns_mibdirs = (char *)malloc(n);
        if (ns_mibdirs) snprintf(ns_mibdirs, n, "%s:%s", NETSNMP_DEFAULT_MIBDIRS, e + 1);
    } else {
        ns_mibdirs = mos_ns13_strdup(e);
    }
    return ns_mibdirs;
}

void netsnmp_set_mib_directory(const char *dir)
{
    char *n;
    if (!dir || !*dir) return;
    if (*dir == '+' && ns_mibdirs) {
        size_t len = strlen(ns_mibdirs) + strlen(dir) + 1;
        n = (char *)malloc(len);
        if (!n) return;
        snprintf(n, len, "%s:%s", ns_mibdirs, dir + 1);
    } else if (*dir == '-' && ns_mibdirs) {
        size_t len = strlen(ns_mibdirs) + strlen(dir) + 1;
        n = (char *)malloc(len);
        if (!n) return;
        snprintf(n, len, "%s:%s", dir + 1, ns_mibdirs);
    } else {
        n = mos_ns13_strdup(dir);
    }
    free(ns_mibdirs);
    ns_mibdirs = n;
    netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIBDIRS, n);
}

void netsnmp_fixup_mib_directory(void)
{
    /* troca "$HOME" pelo diretório do usuário e tira os "+" do começo */
    char *d = netsnmp_get_mib_directory(), out[2048];
    if (!d) return;
    if (*d == '+') d++;
    if (strstr(d, "$HOME")) {
        const char *home = netsnmp_getenv("HOME");
        size_t o = 0;
        const char *p = d;
        while (*p && o < sizeof(out) - 1) {
            if (!strncmp(p, "$HOME", 5)) {
                o += (size_t)snprintf(out + o, sizeof(out) - o, "%s", home ? home : "");
                p += 5;
            } else {
                out[o++] = *p++;
            }
        }
        out[o < sizeof(out) ? o : sizeof(out) - 1] = 0;
        free(ns_mibdirs);
        ns_mibdirs = mos_ns13_strdup(out);
    } else if (d != ns_mibdirs) {
        char *n = mos_ns13_strdup(d);
        free(ns_mibdirs);
        ns_mibdirs = n;
    }
}

/* ------------------------------------------------------------------ carga de módulos */
static void ns_ensure_tree(void)
{
    if (!ns_tree_head) ns_builtin_load();
}

void netsnmp_init_mib_internals(void)
{
    ns_ensure_tree();
}

void init_mib_internals(void) { netsnmp_init_mib_internals(); }

struct tree *netsnmp_read_module(const char *name)
{
    const char *file;
    FILE *fp;
    int modid;
    ns_ensure_tree();
    if (!name) return ns_tree_head;
    modid = which_module(name);
    if (modid >= 0) {
        struct module *m = find_module(modid);
        if (m && m->file) return ns_tree_head;
    }
    if (!ns_mfiles) ns_index_mibdirs();
    file = ns_mibfile_for(name);
    if (!file) {
        /* módulo da MIB embutida: já está na árvore */
        if (modid >= 0) return ns_tree_head;
        if (netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS))
            snmp_log(LOG_WARNING, "Cannot find module (%s): At line %d in %s\n", name, 0, "(none)");
        return NULL;
    }
    fp = fopen(file, "r");
    if (!fp) return NULL;
    {
        /* marca o arquivo antes de ler, para os IMPORTS circulares pararem aqui */
        int id = ns_module_id(name, file);
        struct module *m = find_module(id);
        if (m && !m->file) m->file = mos_ns13_strdup(file);
    }
    ns_parse_module_fp(fp, file, name);
    fclose(fp);
    return ns_tree_head;
}

struct tree *read_module(const char *name) { return netsnmp_read_module(name); }

struct tree *read_mib(const char *filename)
{
    FILE *fp;
    ns_ensure_tree();
    if (!filename) return NULL;
    fp = fopen(filename, "r");
    if (!fp) return NULL;
    ns_parse_module_fp(fp, filename, NULL);
    fclose(fp);
    return ns_tree_head;
}

struct tree *read_all_mibs(void)
{
    ns_mfile *m;
    ns_ensure_tree();
    if (!ns_mfiles) ns_index_mibdirs();
    for (m = ns_mfiles; m; m = m->next) read_module(m->module);
    adopt_orphans();
    return ns_tree_head;
}

int netsnmp_unload_module(const char *name)
{
    struct module *m = ns_module_by_name(name);
    if (!m) return MODULE_NOT_FOUND;
    /* os nós ficam na árvore (podem ser de outros módulos); o módulo volta a não ter arquivo */
    free(m->file);
    m->file = NULL;
    return MODULE_LOADED_OK;
}

int unload_module(const char *name) { return netsnmp_unload_module(name); }

void unload_all_mibs(void)
{
    struct module *m, *n;
    ns_tc *tc, *tn;
    ns_mfile *f, *fn;
    ns_repl *r, *rn;
    int i;
    ns_free_subtree(ns_tree_head);
    ns_tree_head = NULL;
    while (ns_orphans) {
        struct tree *o = ns_orphans;
        ns_orphans = o->next_peer;
        o->next_peer = NULL;
        o->child_list = NULL;
        free(o->augments);
        o->augments = NULL;
        free(o->label);
        o->label = NULL;
        ns_free_node(o);
    }
    for (i = 0; i < NS_HASH; i++) ns_hash[i] = NULL;
    for (m = ns_modules; m; m = n) {
        n = m->next;
        free(m->name);
        free(m->file);
        free(m->imports);
        free(m);
    }
    ns_modules = NULL;
    ns_max_module = 0;
    for (tc = ns_tcs; tc; tc = tn) {
        tn = tc->next;
        free(tc->descriptor); free(tc->hint); free(tc->description);
        ns_free_enums(tc->enums);
        ns_free_ranges(tc->ranges);
        free(tc);
    }
    ns_tcs = NULL;
    ns_ntc = 0;
    for (f = ns_mfiles; f; f = fn) {
        fn = f->next;
        free(f->module); free(f->file); free(f);
    }
    ns_mfiles = NULL;
    for (r = ns_repls; r; r = rn) {
        rn = r->next;
        free(r->old_module); free(r->new_module); free(r->tag); free(r);
    }
    ns_repls = NULL;
}

void add_module_replacement(const char *old_module, const char *new_module_name, const char *tag, int len)
{
    ns_repl *r = (ns_repl *)calloc(1, sizeof(*r));
    if (!r) return;
    r->old_module = mos_ns13_strdup(old_module);
    r->new_module = mos_ns13_strdup(new_module_name);
    r->tag = tag ? mos_ns13_strdup(tag) : NULL;
    r->len = len;
    r->next = ns_repls;
    ns_repls = r;
}

static void ns_load_mib_list(const char *list)
{
    char *dup, *m, *st;
    if (!list) return;
    if (!strcmp(list, "ALL")) {
        read_all_mibs();
        return;
    }
    dup = mos_ns13_strdup(*list == '+' || *list == '-' ? list + 1 : list);
    if (!dup) return;
    for (m = strtok_r(dup, ":", &st); m; m = strtok_r(NULL, ":", &st)) {
        if (!strcmp(m, "ALL")) read_all_mibs();
        else if (strchr(m, '/')) read_mib(m);
        else read_module(m);
    }
    free(dup);
}

void netsnmp_init_mib(void)
{
    const char *env;
    if (ns_mib_inited) return;
    ns_mib_inited = 1;
    netsnmp_init_mib_internals();
    netsnmp_fixup_mib_directory();
    netsnmp_mibindex_load();
    ns_index_mibdirs();
    env = netsnmp_getenv("MIBS");
    if (env && *env != '+' && *env != '-') {
        ns_load_mib_list(env);
    } else {
        /* lista padrão; os módulos sem arquivo ficam só com a parte embutida */
        int warn = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS);
        netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS, 0);
        ns_load_mib_list(NETSNMP_DEFAULT_MIBS);
        netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS, warn);
        if (env) ns_load_mib_list(env);
    }
    env = netsnmp_getenv("MIBFILES");
    if (env) {
        char *dup = mos_ns13_strdup(*env == '+' ? env + 1 : env), *f, *st;
        for (f = dup ? strtok_r(dup, ":", &st) : NULL; f; f = strtok_r(NULL, ":", &st)) read_mib(f);
        free(dup);
    }
    adopt_orphans();
}

void init_mib(void) { netsnmp_init_mib(); }

void shutdown_mib(void)
{
    unload_all_mibs();
    free(ns_mibdirs);
    ns_mibdirs = NULL;
    ns_mib_inited = 0;
}

void snmp_set_mib_errors(int err) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_ERRORS, err); }
void snmp_set_mib_warnings(int warn) { netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS, warn); }
void snmp_set_save_descriptions(int save) { netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS, save); }

void clear_tree_flags(struct tree *tp)
{
    for (; tp; tp = tp->next_peer) {
        tp->reported = 0;
        if (tp->child_list) clear_tree_flags(tp->child_list);
    }
}

/* ------------------------------------------------------------------ busca por OID */
struct tree *get_tree(const oid *objid, size_t objidlen, struct tree *subtree)
{
    struct tree *return_tree = NULL;
    for (; subtree; subtree = subtree->next_peer)
        if (objidlen && *objid == subtree->subid) break;
    if (!subtree) return NULL;
    return_tree = subtree;
    if (objidlen > 1) {
        struct tree *t = get_tree(objid + 1, objidlen - 1, subtree->child_list);
        if (t) return_tree = t;
    }
    return return_tree;
}

u_char mib_to_asn_type(int mib_type)
{
    switch (mib_type) {
    case TYPE_OBJID: return ASN_OBJECT_ID;
    case TYPE_OCTETSTR: return ASN_OCTET_STR;
    case TYPE_NETADDR: case TYPE_IPADDR: return ASN_IPADDRESS;
    case TYPE_INTEGER32: case TYPE_INTEGER: return ASN_INTEGER;
    case TYPE_COUNTER: return ASN_COUNTER;
    case TYPE_GAUGE: return ASN_GAUGE;
    case TYPE_TIMETICKS: return ASN_TIMETICKS;
    case TYPE_OPAQUE: return ASN_OPAQUE;
    case TYPE_NULL: return ASN_NULL;
    case TYPE_COUNTER64: return ASN_COUNTER64;
    case TYPE_BITSTRING: return ASN_BIT_STR;
    case TYPE_UINTEGER: case TYPE_UNSIGNED32: return ASN_UNSIGNED;
    case TYPE_NSAPADDRESS: return ASN_NSAP;
    }
    return (u_char)-1;
}

/* ------------------------------------------------------------------ nomes para OID */
static int ns_add_strindex(const char *s, size_t n, int implied, oid *out, size_t *len, size_t max)
{
    size_t i;
    if (!implied) {
        if (*len >= max) return 0;
        out[(*len)++] = n;
    }
    for (i = 0; i < n; i++) {
        if (*len >= max) return 0;
        out[(*len)++] = (u_char)s[i];
    }
    return 1;
}

/* lê o resto ".1.2"/"."abc""/".'abc'" a partir de cp, acrescentando em out */
static int ns_parse_suffix(const char *cp, oid *out, size_t *len, size_t max)
{
    while (*cp) {
        if (*cp == '.') { cp++; continue; }
        if (*cp == '"' || *cp == '\'') {
            char q = *cp++;
            const char *e = strchr(cp, q);
            if (!e) return 0;
            if (!ns_add_strindex(cp, (size_t)(e - cp), q == '\'', out, len, max)) return 0;
            cp = e + 1;
            continue;
        }
        if (ns_isdigit((unsigned char)*cp)) {
            char *e;
            unsigned long v = strtoul(cp, &e, 10);
            if (*len >= max) return 0;
            out[(*len)++] = v;
            cp = e;
            if (*cp && *cp != '.') return 0;
            continue;
        }
        if (*cp == '[') {
            /* índice estendido: [valor] ou ["texto"] */
            const char *e = strchr(cp, ']');
            if (!e) return 0;
            cp++;
            if (*cp == '"' || *cp == '\'') {
                char q = *cp++;
                const char *qe = memchr(cp, q, (size_t)(e - cp));
                if (!qe) return 0;
                if (!ns_add_strindex(cp, (size_t)(qe - cp), q == '\'', out, len, max)) return 0;
            } else {
                if (*len >= max) return 0;
                out[(*len)++] = strtoul(cp, NULL, 10);
            }
            cp = e + 1;
            continue;
        }
        return 0;
    }
    return 1;
}

static int ns_path_to(struct tree *tp, oid *out, size_t *len, size_t max)
{
    oid tmp[MAX_OID_LEN];
    size_t n = 0, i;
    for (; tp; tp = tp->parent) {
        if (n >= MAX_OID_LEN) return 0;
        tmp[n++] = tp->subid;
    }
    if (n > max) return 0;
    for (i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    *len = n;
    return 1;
}

/* caminho a partir da raiz: ".iso.org.dod.1.2" ou ".1.3.6" */
static int ns_parse_absolute(const char *s, oid *out, size_t *len, size_t max)
{
    struct tree *level = ns_tree_head, *tp = NULL;
    char lab[MAXLABEL * 2];
    size_t n = 0;
    *len = 0;
    while (*s) {
        if (*s == '.') { s++; continue; }
        if (*s == '"' || *s == '\'' || *s == '[') return ns_parse_suffix(s, out, len, max);
        if (ns_isdigit((unsigned char)*s)) {
            char *e;
            unsigned long v = strtoul(s, &e, 10);
            if (*e && *e != '.') return 0;
            if (*len >= max) return 0;
            out[(*len)++] = v;
            tp = NULL;
            for (; level; level = level->next_peer)
                if (level->subid == v) { tp = level; break; }
            level = tp ? tp->child_list : NULL;
            s = e;
            continue;
        }
        n = 0;
        while (*s && *s != '.' && n < sizeof(lab) - 1) lab[n++] = *s++;
        lab[n] = 0;
        {
            char *paren = strchr(lab, '(');
            struct tree *f = NULL;
            if (paren) {
                /* rótulo(número) */
                unsigned long v = strtoul(paren + 1, NULL, 10);
                if (*len >= max) return 0;
                out[(*len)++] = v;
                for (f = level; f && f->subid != v; f = f->next_peer)
                    ;
                level = f ? f->child_list : NULL;
                continue;
            }
            for (f = level; f; f = f->next_peer)
                if (f->label && (!strcmp(f->label, lab) ||
                                 (!netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL) && !strcasecmp(f->label, lab))))
                    break;
            if (!f) {
                snmp_set_detail(lab);
                return 0;
            }
            if (*len >= max) return 0;
            out[(*len)++] = f->subid;
            level = f->child_list;
        }
    }
    return 1;
}

int get_node(const char *name, oid *objid, size_t *objidlen)
{
    const char *cp;
    char *mod = NULL;
    struct tree *tp;
    char lab[MAXLABEL * 4];
    size_t n = 0, max;
    if (!name || !objid || !objidlen) return 0;
    ns_ensure_tree();
    max = *objidlen;
    cp = strstr(name, "::");
    if (cp) {
        mod = (char *)malloc((size_t)(cp - name) + 1);
        if (!mod) return 0;
        memcpy(mod, name, (size_t)(cp - name));
        mod[cp - name] = 0;
        name = cp + 2;
    }
    while (name[n] && name[n] != '.' && n < sizeof(lab) - 1) {
        lab[n] = name[n];
        n++;
    }
    lab[n] = 0;
    tp = mod ? find_node2(lab, mod) : find_node(lab, ns_tree_head);
    if (!tp && mod && which_module(mod) < 0) {
        read_module(mod);
        tp = find_node2(lab, mod);
    }
    if (!tp && mod) tp = find_node(lab, ns_tree_head);
    free(mod);
    if (!tp) {
        snmp_set_detail(lab);
        snmp_errno = SNMPERR_UNKNOWN_OBJID;
        return 0;
    }
    if (!ns_path_to(tp, objid, objidlen, max)) {
        snmp_errno = SNMPERR_LONG_OID;
        return 0;
    }
    /* "label.sublabel.n": os rótulos seguintes podem ser filhos */
    cp = name + n;
    while (*cp == '.' && (ns_isalpha((unsigned char)cp[1]) || cp[1] == '_')) {
        struct tree *c;
        const char *e = cp + 1;
        char sub[MAXLABEL * 2];
        size_t k = 0;
        while (*e && *e != '.' && k < sizeof(sub) - 1) sub[k++] = *e++;
        sub[k] = 0;
        for (c = tp->child_list; c; c = c->next_peer)
            if (c->label && !strcmp(c->label, sub)) break;
        if (!c) break;
        if (*objidlen >= max) return 0;
        objid[(*objidlen)++] = c->subid;
        tp = c;
        cp = e;
    }
    if (!ns_parse_suffix(cp, objid, objidlen, max)) {
        snmp_errno = SNMPERR_BAD_SUBID;
        return 0;
    }
    return 1;
}

int get_wild_node(const char *name, oid *objid, size_t *objidlen)
{
    struct tree *tp;
    u_int score;
    if (get_node(name, objid, objidlen)) return 1;
    /* sem acerto exato: o rótulo mais parecido */
    tp = find_best_tree_node(name, ns_tree_head, &score);
    if (!tp) return 0;
    return ns_path_to(tp, objid, objidlen, *objidlen);
}

int get_module_node(const char *fname, const char *module, oid *objid, size_t *objidlen)
{
    char buf[SPRINT_MAX_LEN];
    if (!fname) return 0;
    if (module && strcmp(module, "ANY") != 0) snprintf(buf, sizeof(buf), "%s::%s", module, fname);
    else snprintf(buf, sizeof(buf), "%s", fname);
    return get_node(buf, objid, objidlen);
}

int read_objid(const char *input, oid *output, size_t *out_len)
{
    size_t max;
    int ok;
    if (!input || !output || !out_len) return 0;
    ns_ensure_tree();
    max = *out_len;
    if (*input == '.') {
        ok = ns_parse_absolute(input + 1, output, out_len, max);
    } else if (ns_isdigit((unsigned char)*input)) {
        /* número no começo: OID absoluto */
        ok = ns_parse_absolute(input, output, out_len, max);
    } else if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID) && !strstr(input, "::")) {
        /* estilo UCD: relativo a .iso.org.dod.internet.mgmt.mib-2 */
        static const oid mib2[] = {1, 3, 6, 1, 2, 1};
        char buf[SPRINT_MAX_LEN];
        size_t i;
        (void)i;
        snprintf(buf, sizeof(buf), ".1.3.6.1.2.1.%s", input);
        ok = ns_parse_absolute(buf + 1, output, out_len, max);
        (void)mib2;
    } else {
        *out_len = max;
        ok = get_node(input, output, out_len);
    }
    if (!ok) {
        if (snmp_errno == 0 || snmp_errno == SNMPERR_SUCCESS) snmp_errno = SNMPERR_UNKNOWN_OBJID;
        if (!mos_ns13_detail_set) snmp_set_detail(input);
        *out_len = 0;
        return 0;
    }
    return (int)*out_len;
}

oid *snmp_parse_oid(const char *argv, oid *root, size_t *rootlen)
{
    size_t savlen;
    char buf[SPRINT_MAX_LEN];
    const char *suffix, *prefix;
    if (!argv || !root || !rootlen) return NULL;
    savlen = *rootlen;
    suffix = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDSUFFIX);
    prefix = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OIDPREFIX);
    if ((suffix && *suffix) || (prefix && *prefix)) {
        snprintf(buf, sizeof(buf), "%s%s%s%s%s", prefix ? prefix : "", prefix && *prefix && argv[0] != '.' ? "." : "",
                 argv, suffix && *suffix && suffix[0] != '.' ? "." : "", suffix ? suffix : "");
        argv = buf;
    }
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS) || strstr(argv, "::")) {
        if (get_node(argv, root, rootlen)) return root;
    } else if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS)) {
        clear_tree_flags(ns_tree_head);
        if (get_wild_node(argv, root, rootlen)) return root;
    } else {
        if (read_objid(argv, root, rootlen)) return root;
        *rootlen = savlen;
        if (get_node(argv, root, rootlen)) return root;
    }
    *rootlen = 0;
    return NULL;
}

int netsnmp_str2oid(const char *S, oid *O, int L)
{
    /* cada caractere vira um sub-id, com o tamanho na frente */
    int i, n;
    if (!S || !O || L < 1) return 1;
    n = (int)strlen(S);
    if (n + 1 > L) return 1;
    O[0] = (oid)n;
    for (i = 0; i < n; i++) O[i + 1] = (u_char)S[i];
    return 0;
}

/* ------------------------------------------------------------------ índices de tabela */
int build_oid_segment(netsnmp_variable_list *var)
{
    size_t i;
    u_int ipaddr;
    if (!var) return SNMPERR_GENERR;
    if (var->name && var->name != var->name_loc) free(var->name);
    var->name = var->name_loc;
    var->name_length = 0;
    switch (var->type) {
    case ASN_INTEGER: case ASN_COUNTER: case ASN_GAUGE: case ASN_TIMETICKS: case ASN_UINTEGER:
        var->name_length = 1;
        var->name[0] = var->val.integer ? (oid)(u_long)*var->val.integer : 0;
        break;
    case ASN_IPADDRESS:
        if (!var->val.integer) return SNMPERR_GENERR;
        memcpy(&ipaddr, var->val.string, 4);
        ipaddr = ns_ntohl(ipaddr);
        var->name_length = 4;
        var->name[0] = (ipaddr >> 24) & 0xff;
        var->name[1] = (ipaddr >> 16) & 0xff;
        var->name[2] = (ipaddr >> 8) & 0xff;
        var->name[3] = ipaddr & 0xff;
        break;
    case ASN_PRIV_IMPLIED_OBJECT_ID:
        if (var->val_len / sizeof(oid) > MAX_OID_LEN) return SNMPERR_GENERR;
        var->name_length = var->val_len / sizeof(oid);
        for (i = 0; i < var->name_length; i++) var->name[i] = var->val.objid[i];
        break;
    case ASN_OBJECT_ID:
        if (var->val_len / sizeof(oid) + 1 > MAX_OID_LEN) return SNMPERR_GENERR;
        var->name_length = var->val_len / sizeof(oid) + 1;
        var->name[0] = var->val_len / sizeof(oid);
        for (i = 0; i < var->name_length - 1; i++) var->name[i + 1] = var->val.objid[i];
        break;
    case ASN_PRIV_IMPLIED_OCTET_STR:
        if (var->val_len > MAX_OID_LEN) return SNMPERR_GENERR;
        var->name_length = var->val_len;
        for (i = 0; i < var->val_len; i++) var->name[i] = var->val.string[i];
        break;
    case ASN_OPAQUE: case ASN_OCTET_STR:
        if (var->val_len + 1 > MAX_OID_LEN) return SNMPERR_GENERR;
        var->name_length = var->val_len + 1;
        var->name[0] = var->val_len;
        for (i = 0; i < var->val_len; i++) var->name[i + 1] = var->val.string[i];
        break;
    default:
        return SNMPERR_GENERR;
    }
    return SNMPERR_SUCCESS;
}

int build_oid_noalloc(oid *in, size_t in_len, size_t *out_len, oid *prefix, size_t prefix_len, netsnmp_variable_list *indexes)
{
    netsnmp_variable_list *var;
    if (!in || !out_len) return SNMPERR_GENERR;
    if (prefix) {
        if (in_len < prefix_len) return SNMPERR_GENERR;
        memcpy(in, prefix, prefix_len * sizeof(oid));
        *out_len = prefix_len;
    } else {
        *out_len = 0;
    }
    for (var = indexes; var; var = var->next_variable) {
        if (build_oid_segment(var) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
        if (var->name_length + *out_len > in_len) return SNMPERR_GENERR;
        memcpy(&in[*out_len], var->name, var->name_length * sizeof(oid));
        *out_len += var->name_length;
    }
    return SNMPERR_SUCCESS;
}

int build_oid(oid **out, size_t *out_len, oid *prefix, size_t prefix_len, netsnmp_variable_list *indexes)
{
    oid tmp[MAX_OID_LEN];
    size_t tmp_len = 0;
    int rc;
    if (!out) return SNMPERR_GENERR;
    rc = build_oid_noalloc(tmp, MAX_OID_LEN, &tmp_len, prefix, prefix_len, indexes);
    if (rc != SNMPERR_SUCCESS) return rc;
    *out = snmp_duplicate_objid(tmp, tmp_len);
    if (!*out && tmp_len) return SNMPERR_GENERR;
    *out_len = tmp_len;
    return SNMPERR_SUCCESS;
}

int parse_one_oid_index(oid **oidStart, size_t *oidLen, netsnmp_variable_list *data, int complete)
{
    netsnmp_variable_list *var = data;
    oid tmpout[MAX_OID_LEN];
    unsigned int i;
    unsigned int uitmp = 0;
    oid *oidIndex;
    if (!data || !oidStart || !oidLen || !*oidStart) return SNMPERR_GENERR;
    oidIndex = *oidStart;
    switch (var->type) {
    case ASN_INTEGER: case ASN_COUNTER: case ASN_GAUGE: case ASN_TIMETICKS:
        if (*oidLen) {
            snmp_set_var_value(var, (u_char *)oidIndex++, sizeof(oid));
            --(*oidLen);
        } else {
            snmp_set_var_value(var, (u_char *)oidLen, sizeof(long));
        }
        if (var->val.integer) {
            /* o valor guardado é long: um oid de 64 bits cabe nele */
            long v = (long)*(oid *)var->val.integer;
            if (var->type == ASN_INTEGER) v = (long)(int)v;
            *var->val.integer = v;
        }
        break;
    case ASN_IPADDRESS:
        if ((4 > *oidLen) && (complete == 0)) return SNMPERR_GENERR;
        for (i = 0; i < 4 && i < *oidLen; ++i) {
            if (oidIndex[i] > 255) return SNMPERR_GENERR;
            uitmp = uitmp + (unsigned)(oidIndex[i] << (8 * (3 - i)));
        }
        if (4 > (int)(*oidLen)) {
            oidIndex += *oidLen;
            (*oidLen) = 0;
        } else {
            oidIndex += 4;
            (*oidLen) -= 4;
        }
        uitmp = ns_htonl(uitmp);
        snmp_set_var_value(var, (u_char *)&uitmp, 4);
        break;
    case ASN_OBJECT_ID: case ASN_PRIV_IMPLIED_OBJECT_ID:
        if (var->type == ASN_PRIV_IMPLIED_OBJECT_ID) {
            uitmp = (unsigned)*oidLen;
        } else {
            if (*oidLen) {
                uitmp = (unsigned)*oidIndex++;
                --(*oidLen);
            } else {
                uitmp = 0;
            }
            if ((uitmp > *oidLen) && (complete == 0)) return SNMPERR_GENERR;
        }
        if (uitmp > MAX_OID_LEN) return SNMPERR_GENERR;
        if (uitmp > *oidLen) {
            memcpy(tmpout, oidIndex, sizeof(oid) * (*oidLen));
            memset(&tmpout[*oidLen], 0, sizeof(oid) * (uitmp - *oidLen));
            snmp_set_var_value(var, (u_char *)tmpout, sizeof(oid) * uitmp);
            oidIndex += *oidLen;
            (*oidLen) = 0;
        } else {
            snmp_set_var_value(var, (u_char *)oidIndex, sizeof(oid) * uitmp);
            oidIndex += uitmp;
            (*oidLen) -= uitmp;
        }
        break;
    case ASN_OPAQUE: case ASN_OCTET_STR: case ASN_PRIV_IMPLIED_OCTET_STR: {
        u_char *cp;
        if (var->type == ASN_PRIV_IMPLIED_OCTET_STR) {
            uitmp = (unsigned)*oidLen;
        } else {
            if (*oidLen) {
                uitmp = (unsigned)*oidIndex++;
                --(*oidLen);
            } else {
                uitmp = 0;
            }
            if ((uitmp > *oidLen) && (complete == 0)) return SNMPERR_GENERR;
        }
        if (uitmp > 65535) return SNMPERR_GENERR;
        cp = (u_char *)malloc(uitmp ? uitmp : 1);
        if (!cp) return SNMPERR_MALLOC;
        for (i = 0; i < uitmp; i++) {
            if (i < *oidLen) {
                if (oidIndex[i] > 255) {
                    free(cp);
                    return SNMPERR_GENERR;
                }
                cp[i] = (u_char)oidIndex[i];
            } else {
                cp[i] = 0;
            }
        }
        snmp_set_var_value(var, cp, uitmp);
        free(cp);
        if (uitmp > *oidLen) {
            oidIndex += *oidLen;
            (*oidLen) = 0;
        } else {
            oidIndex += uitmp;
            (*oidLen) -= uitmp;
        }
        break;
    }
    default:
        return SNMPERR_GENERR;
    }
    (*oidStart) = oidIndex;
    return SNMPERR_SUCCESS;
}

int parse_oid_indexes(oid *oidIndex, size_t oidLen, netsnmp_variable_list *data)
{
    netsnmp_variable_list *var = data;
    int rc = SNMPERR_SUCCESS;
    while (var && oidLen > 0) {
        rc = parse_one_oid_index(&oidIndex, &oidLen, var, 0);
        if (rc != SNMPERR_SUCCESS) break;
        var = var->next_variable;
    }
    if (var != NULL || oidLen != 0) return SNMPERR_GENERR;
    return rc;
}

/* ------------------------------------------------------------------ opções -O -I -m */
char *snmp_out_toggle_options(char *options)
{
    while (options && *options) {
        switch (*options++) {
        case '0': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_2DIGIT_HEX_OUTPUT); break;
        case 'a': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT, NETSNMP_STRING_OUTPUT_ASCII); break;
        case 'b': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_BREAKDOWN_OIDS); break;
        case 'e': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_NUMERIC_ENUM); break;
        case 'E': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_ESCAPE_QUOTES); break;
        case 'f': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_FULL); break;
        case 'n': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_NUMERIC); break;
        case 'q': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT); break;
        case 'Q':
            netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICKE_PRINT);
            netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_QUICK_PRINT, 1);
            break;
        case 's': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_SUFFIX); break;
        case 'S': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_MODULE); break;
        case 't': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NUMERIC_TIMETICKS); break;
        case 'T': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_HEX_TEXT); break;
        case 'u': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_OID_OUTPUT_FORMAT, NETSNMP_OID_OUTPUT_UCD); break;
        case 'U': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_PRINT_UNITS); break;
        case 'v': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRINT_BARE_VALUE); break;
        case 'x': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_STRING_OUTPUT_FORMAT, NETSNMP_STRING_OUTPUT_HEX); break;
        case 'X': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_EXTENDED_INDEX); break;
        default: return options - 1;
        }
    }
    return NULL;
}

void snmp_out_toggle_options_usage(const char *lead, FILE *outf)
{
    if (!lead) lead = "";
    fprintf(outf, "%s0:  print leading 0 for single-digit hex characters\n", lead);
    fprintf(outf, "%sa:  print all strings in ascii format\n", lead);
    fprintf(outf, "%sb:  do not break OID indexes down\n", lead);
    fprintf(outf, "%se:  print enums numerically\n", lead);
    fprintf(outf, "%sE:  escape quotes in string indices\n", lead);
    fprintf(outf, "%sf:  print full OIDs on output\n", lead);
    fprintf(outf, "%sn:  print OIDs numerically\n", lead);
    fprintf(outf, "%sq:  quick print for easier parsing\n", lead);
    fprintf(outf, "%sQ:  quick print with equal-signs\n", lead);
    fprintf(outf, "%ss:  print only last symbolic element of OID\n", lead);
    fprintf(outf, "%sS:  print MIB module-id plus last element\n", lead);
    fprintf(outf, "%st:  print timeticks unparsed as numeric integers\n", lead);
    fprintf(outf, "%sT:  print human-readable text along with hex strings\n", lead);
    fprintf(outf, "%su:  print OIDs using UCD-style prefix suppression\n", lead);
    fprintf(outf, "%sU:  don't print units\n", lead);
    fprintf(outf, "%sv:  print values only (not OID = value)\n", lead);
    fprintf(outf, "%sx:  print all strings in hex format\n", lead);
    fprintf(outf, "%sX:  extended index format\n", lead);
}

char *snmp_in_toggle_options(char *options)
{
    return snmp_in_options(options, 0, NULL);
}

char *snmp_in_options(char *optarg_, int argc, char *const *argv)
{
    char *cp;
    for (cp = optarg_; cp && *cp; cp++) {
        switch (*cp) {
        case 'b': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_REGEX_ACCESS); break;
        case 'R': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_RANDOM_ACCESS); break;
        case 'r': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE); break;
        case 'h': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT); break;
        case 'u': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_READ_UCD_STYLE_OID); break;
        case 's': case 'S': {
            int which = *cp == 's' ? NETSNMP_DS_LIB_OIDSUFFIX : NETSNMP_DS_LIB_OIDPREFIX;
            if (cp[1]) {
                netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, which, cp + 1);
            } else if (argv && optind < argc) {
                netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, which, argv[optind]);
                optind++;
            } else {
                return cp;
            }
            return NULL;
        }
        default:
            return cp;
        }
    }
    return NULL;
}

void snmp_in_toggle_options_usage(const char *lead, FILE *outf)
{
    if (!lead) lead = "";
    fprintf(outf, "%sb:  do best/regex matching to find a MIB node\n", lead);
    fprintf(outf, "%sh:  don't apply DISPLAY-HINTs\n", lead);
    fprintf(outf, "%sr:  do not check values for range/type legality\n", lead);
    fprintf(outf, "%sR:  do random access to OID labels\n", lead);
    fprintf(outf, "%su:  top-level OIDs must have '.' prefix (UCD-style)\n", lead);
    fprintf(outf, "%ss SUFFIX:  Append all textual OIDs with SUFFIX before parsing\n", lead);
    fprintf(outf, "%sS PREFIX:  Prepend all textual OIDs with PREFIX before parsing\n", lead);
}

char *snmp_mib_toggle_options(char *options)
{
    while (options && *options) {
        switch (*options++) {
        case 'u': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL); break;
        case 'c': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM); break;
        case 'e': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_ERRORS); break;
        case 'w': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS, 1); break;
        case 'W': netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_WARNINGS, 2); break;
        case 'd': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS); break;
        case 'R': netsnmp_ds_toggle_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_REPLACE); break;
        default: return options - 1;
        }
    }
    return NULL;
}

void snmp_mib_toggle_options_usage(const char *lead, FILE *outf)
{
    if (!lead) lead = "";
    fprintf(outf, "%su:  %sallow the use of underlines in MIB symbols\n", lead,
            netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_PARSE_LABEL) ? "dis" : "");
    fprintf(outf, "%sc:  %sallow the use of \"--\" to terminate comments\n", lead,
            netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_MIB_COMMENT_TERM) ? "" : "dis");
    fprintf(outf, "%sd:  %ssave the DESCRIPTIONs of the MIB objects\n", lead,
            netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SAVE_MIB_DESCRS) ? "do not " : "");
    fprintf(outf, "%se:  disable errors when MIB symbols conflict\n", lead);
    fprintf(outf, "%sw:  enable warnings when MIB symbols conflict\n", lead);
    fprintf(outf, "%sW:  enable detailed warnings when MIB symbols conflict\n", lead);
    fprintf(outf, "%sR:  replace MIB symbols from latest module\n", lead);
}

/* ------------------------------------------------------------------ relatórios da árvore */
static void ns_print_tree_rec(FILE *f, struct tree *tp, int count, int depth)
{
    for (; tp; tp = tp->next_peer) {
        int i;
        for (i = 0; i < depth; i++) fputs("  ", f);
        fprintf(f, "%s(%lu) type=%d", tp->label ? tp->label : "", tp->subid, tp->type);
        if (tp->tc_index != -1) fprintf(f, " tc=%d", tp->tc_index);
        if (tp->hint) fprintf(f, " hint=%s", tp->hint);
        if (tp->units) fprintf(f, " units=%s", tp->units);
        if (tp->number_modules > 1) {
            fprintf(f, " modules:");
            for (i = 0; i < tp->number_modules; i++) fprintf(f, " %d", tp->module_list[i]);
        }
        fputs("\n", f);
        if (count > 0 && tp->child_list) ns_print_tree_rec(f, tp->child_list, count - 1, depth + 1);
    }
}

void print_mib_tree(FILE *f, struct tree *tp, int width)
{
    (void)width;
    if (!f) return;
    ns_print_tree_rec(f, tp ? tp : ns_tree_head, 1000, 0);
}

void print_subtree(FILE *f, struct tree *tp, int count)
{
    if (!f || !tp) return;
    ns_print_tree_rec(f, tp->child_list, count, 1);
}

static void ns_ascii_rec(FILE *f, struct tree *tp, int count)
{
    for (; tp; tp = tp->next_peer) {
        if (tp->parent && tp->parent->label && tp->label)
            fprintf(f, "%s OBJECT IDENTIFIER ::= { %s %lu }\n", tp->label, tp->parent->label, tp->subid);
        if (tp->child_list && count > 0) ns_ascii_rec(f, tp->child_list, count - 1);
    }
}

void print_ascii_dump_tree(FILE *f, struct tree *tree, int count)
{
    if (!f) return;
    ns_ascii_rec(f, tree ? tree : ns_tree_head, count);
}

void print_ascii_dump(FILE *fh)
{
    if (!fh) return;
    fprintf(fh, "dump DEFINITIONS ::= BEGIN\n");
    print_ascii_dump_tree(fh, ns_tree_head, 1000);
    fprintf(fh, "END\n");
}

static int ns_rep_symbolic, ns_rep_suffix, ns_rep_oid, ns_rep_labeledoid, ns_rep_mibchildoid;

void print_oid_report_enable_labeledoid(void) { ns_rep_labeledoid = 1; }
void print_oid_report_enable_oid(void) { ns_rep_oid = 1; }
void print_oid_report_enable_suffix(void) { ns_rep_suffix = 1; }
void print_oid_report_enable_symbolic(void) { ns_rep_symbolic = 1; }
void print_oid_report_enable_mibchildoid(void) { ns_rep_mibchildoid = 1; }

static void ns_report_rec(FILE *fp, struct tree *tp, oid *path, size_t len, char *sym, size_t symlen, char *lab, size_t lablen)
{
    for (; tp; tp = tp->next_peer) {
        size_t i, sl = symlen, ll = lablen;
        char mod[256];
        path[len] = tp->subid;
        sl += (size_t)snprintf(sym + symlen, 4096 - symlen, ".%s", tp->label ? tp->label : "");
        ll += (size_t)snprintf(lab + lablen, 8192 - lablen, ".%s(%lu)", tp->label ? tp->label : "", tp->subid);
        if (ns_rep_symbolic) fprintf(fp, "%s\n", sym);
        if (ns_rep_labeledoid) fprintf(fp, "%s\n", lab);
        if (ns_rep_oid) {
            for (i = 0; i <= len; i++) fprintf(fp, ".%lu", path[i]);
            fprintf(fp, "\n");
        }
        if (ns_rep_suffix) fprintf(fp, "%s::%s\n", module_name(tp->modid, mod), tp->label ? tp->label : "");
        if (ns_rep_mibchildoid) {
            struct tree *c;
            fprintf(fp, "\"%s\"\t", tp->label ? tp->label : "");
            for (i = 0; i <= len; i++) fprintf(fp, ".%lu", path[i]);
            fprintf(fp, "\t");
            for (c = tp->child_list; c; c = c->next_peer) fprintf(fp, "%s%lu", c == tp->child_list ? "" : " ", c->subid);
            fprintf(fp, "\n");
        }
        if (tp->child_list && len + 1 < MAX_OID_LEN && sl < 3900 && ll < 7900)
            ns_report_rec(fp, tp->child_list, path, len + 1, sym, sl, lab, ll);
        sym[symlen] = 0;
        lab[lablen] = 0;
    }
}

void print_oid_report(FILE *fp)
{
    oid path[MAX_OID_LEN];
    char *sym, *lab;
    if (!fp) return;
    ns_ensure_tree();
    sym = (char *)calloc(1, 4096);
    lab = (char *)calloc(1, 8192);
    if (sym && lab) ns_report_rec(fp, ns_tree_head, path, 0, sym, 0, lab, 0);
    free(sym);
    free(lab);
}
