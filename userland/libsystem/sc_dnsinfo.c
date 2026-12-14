/*
 * mOS libSystem — libsystem_configuration: dnsinfo (dns_configuration_copy) e network_information (nwi_state_*).
 *
 * No macOS o configd publica estas duas fotos em memória compartilhada. O mOS não tem configd: a foto é montada na
 * hora a partir do que o libSystem já sabe —
 *   - DNS: os servidores do resolvedor (res_9_getservers, de resolv.c: /etc/resolv.conf ou o DNS do DHCP) e as
 *     linhas search/domain do /etc/resolv.conf. Sai um único resolvedor padrão, como num Mac com uma interface só.
 *   - nwi: as interfaces de cx_netif_list (netif.c) que estão ativas e têm endereço, na ordem que o kernel lista
 *     (a primeira não-loopback é a "primária").
 * Os agentes de rede (config_agent_*) dependem do netagent do kernel do macOS, que o mOS não tem.
 * As structs seguem o pack(4) do dnsinfo.h (sem ele, o c-ares do Electron caía lendo o vetor de resolvedores).
 */
#include "sys.h"

void *calloc(size_t, size_t);
void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
int open(const char *, int, ...);
int close(int);
long read(int fd, void *b, size_t n);
unsigned notify_post(const char *name);
void xpc_release(void *);
int res_9_getservers(void *state, void *set, int cnt);

/* ======================================================================== dnsinfo.h */
/* o dnsinfo.h da Apple declara as três structs em #pragma pack(4): o ponteiro que segue um int32 fica no offset
 * 4, não no 8. Quem lê a foto (o c-ares do Node/Electron, o mDNSResponder) usa esse leiaute. */
#pragma pack(push, 4)
typedef struct { u32 address, mask; } dns_sortaddr_t;
typedef struct {
    char *domain;
    int n_nameserver;
    void **nameserver;           /* struct sockaddr * */
    u16 port;
    int n_search;
    char **search;
    int n_sortaddr;
    dns_sortaddr_t **sortaddr;
    char *options;
    u32 timeout;
    u32 search_order;
    u32 if_index;
    u32 flags;
    u32 reach_flags;
    u32 service_identifier;
    char *cid;
    char *if_name;
} dns_resolver_t;
typedef struct {
    int n_resolver;
    dns_resolver_t **resolver;
    int n_scoped_resolver;
    dns_resolver_t **scoped_resolver;
    u64 generation;
    u32 n_service_specific_resolver;
    dns_resolver_t **service_specific_resolver;
    u32 version;
} dns_config_t;
#pragma pack(pop)
_Static_assert(__builtin_offsetof(dns_config_t, resolver) == 4, "dns_config_t no leiaute do dnsinfo.h");
_Static_assert(__builtin_offsetof(dns_resolver_t, n_search) == 24, "dns_resolver_t no leiaute do dnsinfo.h");
#define DNSINFO_VERSION 20170629
#define DNS_RESOLVER_FLAGS_REQUEST_A_RECORDS 0x0002
#define DNS_RESOLVER_FLAGS_REQUEST_AAAA_RECORDS 0x0004
#define kSCNetworkReachabilityFlagsReachable (1u << 1)

static volatile u64 sc_generation = 1;

/* lê as linhas search/domain do resolv.conf (até 6 nomes de até 255 bytes) */
static int read_search(char out[6][256]) {
    char buf[4096];
    int fd = open("/etc/resolv.conf", 0);
    if (fd < 0) return 0;
    long n = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (n <= 0) return 0;
    buf[n] = 0;
    int k = 0;
    for (char *l = buf; *l && k < 6;) {
        char *e = l;
        while (*e && *e != '\n') e++;
        char save = *e; *e = 0;
        char *p = l;
        while (*p == ' ' || *p == '\t') p++;
        int is_dom = !strncmp(p, "domain", 6) && (p[6] == ' ' || p[6] == '\t');
        int is_srch = !strncmp(p, "search", 6) && (p[6] == ' ' || p[6] == '\t');
        if (is_dom || is_srch) {
            if (is_dom) k = 0;                        /* domain substitui a lista, como no resolv.c */
            p += 6;
            while (*p && k < 6) {
                while (*p == ' ' || *p == '\t') p++;
                if (!*p || *p == '#' || *p == ';') break;
                int i = 0;
                while (p[i] && p[i] != ' ' && p[i] != '\t' && i < 255) { out[k][i] = p[i]; i++; }
                out[k][i] = 0;
                k++;
                p += i;
                while (*p && *p != ' ' && *p != '\t') p++;
            }
        }
        if (!save) break;
        l = e + 1;
    }
    return k;
}

dns_config_t *dns_configuration_copy(void) {
    u8 ns[3][128];
    memset(ns, 0, sizeof ns);
    int nns = res_9_getservers(0, ns, 3);
    if (nns < 0) nns = 0;
    char srch[6][256];
    int nsr = read_search(srch);
    /* um bloco só: config + vetor + resolvedor + vetores + sockaddrs + nomes */
    size_t sz = sizeof(dns_config_t) + sizeof(dns_resolver_t *) + sizeof(dns_resolver_t)
              + (size_t)nns * (sizeof(void *) + 16) + (size_t)nsr * sizeof(char *);
    for (int i = 0; i < nsr; i++) sz += strlen(srch[i]) + 1;
    u8 *blk = calloc(1, sz + 16);
    if (!blk) return 0;
    dns_config_t *c = (dns_config_t *)blk;
    u8 *p = blk + sizeof *c;
    c->resolver = (dns_resolver_t **)p; p += sizeof(dns_resolver_t *);
    dns_resolver_t *r = (dns_resolver_t *)p; p += sizeof *r;
    c->resolver[0] = r;
    c->n_resolver = 1;
    c->generation = sc_generation;
    c->version = DNSINFO_VERSION;
    r->nameserver = (void **)p; p += (size_t)nns * sizeof(void *);
    for (int i = 0; i < nns; i++) { memcpy(p, ns[i], 16); r->nameserver[i] = p; p += 16; }
    r->n_nameserver = nns;
    r->search = (char **)p; p += (size_t)nsr * sizeof(char *);
    for (int i = 0; i < nsr; i++) {
        size_t l = strlen(srch[i]) + 1;
        memcpy(p, srch[i], l);
        r->search[i] = (char *)p;
        p += l;
    }
    r->n_search = nsr;
    if (nsr) r->domain = 0;                           /* o resolvedor padrão não tem domínio */
    r->port = 53;
    r->timeout = 5;
    r->flags = DNS_RESOLVER_FLAGS_REQUEST_A_RECORDS;
    r->reach_flags = nns ? kSCNetworkReachabilityFlagsReachable : 0;
    return c;
}
void dns_configuration_free(dns_config_t *c) { free(c); }
const char *dns_configuration_notify_key(void) { return "com.apple.system.SystemConfiguration.dns_configuration"; }
/* o configd usa o ack para saber que o cliente leu a geração; sem configd não há a quem avisar */
void _dns_configuration_ack(dns_config_t *c, const char *bundle_id) { (void)c; (void)bundle_id; }

/* ======================================================================== network_information.h */
typedef struct {
    char bsd[16];
    char driver[48];
    unsigned index, flags;
    int loopback, wifi, link, active;
    unsigned char mac[6];
    unsigned ip, mask;
    unsigned char ll6[16], global6[16]; int has_ll6, has_g6, prefix6;
    unsigned long long rx_bytes, tx_bytes, rx_packets, tx_packets;
} cx_netif_t;                                        /* = netif.c */
int cx_netif_list(cx_netif_t *out, int max);

#define AF_INET 2
#define AF_INET6 30
#define NWI_IFSTATE_FLAGS_HAS_IPV4 0x1ull
#define NWI_IFSTATE_FLAGS_HAS_IPV6 0x2ull
#define NWI_IFSTATE_FLAGS_HAS_DNS 0x4ull
#define NWI_IFSTATE_FLAGS_HAS_SIGNATURE 0x10ull

struct nwi_state;
typedef struct nwi_ifstate {
    struct nwi_state *owner;
    char ifname[16];
    u64 flags;
    u64 generation;
    int rank;
    int af;                          /* lista a que este estado pertence (AF_INET / AF_INET6) */
    struct nwi_ifstate *next;        /* próximo da mesma família */
    u8 sig[20];                      /* assinatura: nome + endereço */
} nwi_ifstate_t;
typedef struct nwi_state {
    u32 magic;
    volatile int refs;
    u64 generation;
    int n4, n6;
    nwi_ifstate_t v4[9], v6[9];
} nwi_state_t;
#define NWI_MAGIC 0x4e574953u

static void nwi_sig(nwi_ifstate_t *s, const void *addr, int alen) {
    /* FNV-1a de 160 bits "esticado": estável para o mesmo nome+endereço, muda quando o endereço muda */
    u64 h = 1469598103934665603ull;
    for (const char *c = s->ifname; *c; c++) h = (h ^ (u8)*c) * 1099511628211ull;
    for (int i = 0; i < alen; i++) h = (h ^ ((const u8 *)addr)[i]) * 1099511628211ull;
    for (int i = 0; i < 20; i++) { s->sig[i] = (u8)(h >> ((i % 8) * 8)); if (i % 8 == 7) h = h * 1099511628211ull + 0x9e37; }
}

nwi_state_t *nwi_state_copy(void) {
    cx_netif_t f[9];
    int n = cx_netif_list(f, 9);
    nwi_state_t *st = calloc(1, sizeof *st);
    if (!st) return 0;
    st->magic = NWI_MAGIC; st->refs = 1; st->generation = sc_generation;
    u8 ns[1][128];
    int has_dns = res_9_getservers(0, ns, 1) > 0;
    int rank = 0;
    for (int i = 0; i < n && i < 9; i++) {
        if (f[i].loopback || !f[i].active) continue;   /* o nwi lista só interfaces de saída */
        if (f[i].ip) {
            nwi_ifstate_t *s = &st->v4[st->n4++];
            s->owner = st; s->af = AF_INET; s->rank = rank; s->generation = st->generation;
            for (int k = 0; k < 15 && f[i].bsd[k]; k++) s->ifname[k] = f[i].bsd[k];
            s->flags = NWI_IFSTATE_FLAGS_HAS_IPV4 | NWI_IFSTATE_FLAGS_HAS_SIGNATURE | (has_dns ? NWI_IFSTATE_FLAGS_HAS_DNS : 0);
            if (f[i].has_g6) s->flags |= NWI_IFSTATE_FLAGS_HAS_IPV6;
            nwi_sig(s, &f[i].ip, 4);
        }
        if (f[i].has_g6) {
            nwi_ifstate_t *s = &st->v6[st->n6++];
            s->owner = st; s->af = AF_INET6; s->rank = rank; s->generation = st->generation;
            for (int k = 0; k < 15 && f[i].bsd[k]; k++) s->ifname[k] = f[i].bsd[k];
            s->flags = NWI_IFSTATE_FLAGS_HAS_IPV6 | NWI_IFSTATE_FLAGS_HAS_SIGNATURE | (has_dns ? NWI_IFSTATE_FLAGS_HAS_DNS : 0);
            if (f[i].ip) s->flags |= NWI_IFSTATE_FLAGS_HAS_IPV4;
            nwi_sig(s, f[i].global6, 16);
        }
        if (f[i].ip || f[i].has_g6) rank++;
    }
    for (int i = 0; i + 1 < st->n4; i++) st->v4[i].next = &st->v4[i + 1];
    for (int i = 0; i + 1 < st->n6; i++) st->v6[i].next = &st->v6[i + 1];
    return st;
}
static int nwi_ok(const nwi_state_t *s) { return s && s->magic == NWI_MAGIC; }
void nwi_state_release(nwi_state_t *s) {
    if (!nwi_ok(s)) return;
    if (__sync_sub_and_fetch(&s->refs, 1) == 0) { s->magic = 0; free(s); }
}
u64 nwi_state_get_generation(nwi_state_t *s) { return nwi_ok(s) ? s->generation : 0; }
nwi_ifstate_t *nwi_state_get_first_ifstate(nwi_state_t *s, int af) {
    if (!nwi_ok(s)) return 0;
    if (af == AF_INET) return s->n4 ? &s->v4[0] : 0;
    if (af == AF_INET6) return s->n6 ? &s->v6[0] : 0;
    return 0;
}
nwi_ifstate_t *nwi_state_get_ifstate(nwi_state_t *s, const char *ifname) {
    if (!nwi_ok(s) || !ifname) return 0;
    for (int i = 0; i < s->n4; i++) if (!strcmp(s->v4[i].ifname, ifname)) return &s->v4[i];
    for (int i = 0; i < s->n6; i++) if (!strcmp(s->v6[i].ifname, ifname)) return &s->v6[i];
    return 0;
}
u32 nwi_state_get_reachability_flags(nwi_state_t *s, int af) {
    if (!nwi_ok(s)) return 0;
    if (af == AF_INET) return s->n4 ? kSCNetworkReachabilityFlagsReachable : 0;
    if (af == AF_INET6) return s->n6 ? kSCNetworkReachabilityFlagsReachable : 0;
    return s->n4 || s->n6 ? kSCNetworkReachabilityFlagsReachable : 0;
}
/* nomes de todas as interfaces da foto (sem repetir), na ordem de rank */
unsigned nwi_state_get_interface_names(nwi_state_t *s, const char **names, unsigned cap) {
    if (!nwi_ok(s)) return 0;
    const char *seen[18];
    unsigned k = 0;
    for (int fam = 0; fam < 2; fam++) {
        nwi_ifstate_t *v = fam ? s->v6 : s->v4;
        int n = fam ? s->n6 : s->n4;
        for (int i = 0; i < n; i++) {
            int dup = 0;
            for (unsigned j = 0; j < k; j++) if (!strcmp(seen[j], v[i].ifname)) dup = 1;
            if (dup) continue;
            seen[k] = v[i].ifname;
            if (names && k < cap) names[k] = v[i].ifname;
            k++;
        }
    }
    return k;                                         /* total, mesmo se cap for menor (como o configd) */
}
const char *nwi_state_get_notify_key(void) { return "com.apple.system.SystemConfiguration.nwi"; }
void _nwi_state_ack(nwi_state_t *s, const char *bundle_id) { (void)s; (void)bundle_id; }
/* pede uma foto nova: avança a geração e avisa quem escuta a chave */
int _nwi_state_force_refresh(void) {
    __sync_fetch_and_add(&sc_generation, 1);
    notify_post(nwi_state_get_notify_key());
    return 1;
}

nwi_ifstate_t *nwi_ifstate_get_next(nwi_ifstate_t *i, int af) {
    if (!i) return 0;
    if (af == i->af || af == 0) return i->next;
    /* outra família: procura na lista dela a interface seguinte em rank */
    nwi_state_t *s = i->owner;
    nwi_ifstate_t *v = af == AF_INET ? s->v4 : s->v6;
    int n = af == AF_INET ? s->n4 : s->n6;
    for (int k = 0; k < n; k++) if (v[k].rank > i->rank) return &v[k];
    return 0;
}
u64 nwi_ifstate_get_flags(nwi_ifstate_t *i) { return i ? i->flags : 0; }
const char *nwi_ifstate_get_ifname(nwi_ifstate_t *i) { return i ? i->ifname : 0; }
u64 nwi_ifstate_get_generation(nwi_ifstate_t *i) { return i ? i->generation : 0; }
/* VPN: o mOS não tem túnel, então não há servidor */
const void *nwi_ifstate_get_vpn_server(nwi_ifstate_t *i) { (void)i; return 0; }
u32 nwi_ifstate_get_reachability_flags(nwi_ifstate_t *i) { return i ? kSCNetworkReachabilityFlagsReachable : 0; }
const u8 *nwi_ifstate_get_signature(nwi_ifstate_t *i, int af, int *len) {
    if (len) *len = 0;
    if (!i) return 0;
    nwi_ifstate_t *t = i;
    if (af && af != i->af) {
        t = 0;
        nwi_state_t *s = i->owner;
        nwi_ifstate_t *v = af == AF_INET ? s->v4 : s->v6;
        int n = af == AF_INET ? s->n4 : s->n6;
        for (int k = 0; k < n; k++) if (!strcmp(v[k].ifname, i->ifname)) t = &v[k];
        if (!t) return 0;
    }
    if (len) *len = (int)sizeof t->sig;
    return t->sig;
}
const u8 *nwi_ifstate_get_dns_signature(nwi_ifstate_t *i, int *len) {
    if (len) *len = 0;
    if (!i || !(i->flags & NWI_IFSTATE_FLAGS_HAS_DNS)) return 0;
    return nwi_ifstate_get_signature(i, 0, len);
}
/* -1: a vem antes; 1: b vem antes; 0: mesmo rank */
int nwi_ifstate_compare_rank(nwi_ifstate_t *a, nwi_ifstate_t *b) {
    if (!a || !b) return a ? -1 : b ? 1 : 0;
    return a->rank < b->rank ? -1 : a->rank > b->rank ? 1 : 0;
}

/* ======================================================================== fork e agentes */
/* a foto é montada a cada cópia; no fork só a geração recomeça a contar do pai */
void _libSC_info_fork_prepare(void) {}
void _libSC_info_fork_parent(void) {}
void _libSC_info_fork_child(void) { __sync_fetch_and_add(&sc_generation, 1); }

/* struct netagent: uuid[16], domain[32], type[32], desc[128], flags, data_size, data[] */
typedef struct { u8 uuid[16]; char domain[32]; char type[32]; char desc[128]; u32 flags, data_size; u8 data[]; } netagent_t;
int is_config_agent_type_dns(const netagent_t *a) {
    return a && !strncmp(a->domain, "SystemConfig", 32) && !strncmp(a->type, "DNSAgent", 32);
}
int is_config_agent_type_proxy(const netagent_t *a) {
    return a && !strncmp(a->domain, "SystemConfig", 32) && !strncmp(a->type, "ProxyAgent", 32);
}
void config_agent_free_dns_information(void *info) { if (info) xpc_release(info); }
void config_agent_free_proxy_information(void *info) { if (info) xpc_release(info); }
