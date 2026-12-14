/*
 * mOS libSystem — libnetsnmp.25: transportes (snmp_transport.h e os domínios UDP, UDP/IPv6, TCP, TCP/IPv6,
 * Unix, alias e callback). O registro de domínios (tdomain) escolhe o transporte pelo prefixo "udp:",
 * "tcp6:", "unix:"..., e cada transporte usa os sockets BSD do libSystem. O domínio callback liga sessões do
 * mesmo processo (agente e subagente) por um pipe. Escrito a partir das assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

oid netsnmpUDPDomain[] = {1, 3, 6, 1, 6, 1, 1};
oid netsnmpCLNSDomain[] = {1, 3, 6, 1, 6, 1, 2};
oid netsnmpCONSDomain[] = {1, 3, 6, 1, 6, 1, 3};
oid netsnmpDDPDomain[] = {1, 3, 6, 1, 6, 1, 4};
oid netsnmpIPXDomain[] = {1, 3, 6, 1, 6, 1, 5};
size_t netsnmpUDPDomain_len = 7;
size_t netsnmpCLNSDomain_len = 7;
size_t netsnmpCONSDomain_len = 7;
size_t netsnmpDDPDomain_len = 7;
size_t netsnmpIPXDomain_len = 7;
oid netsnmp_UDPIPv6Domain[] = {1, 3, 6, 1, 2, 1, 100, 1, 2};
oid netsnmp_snmpTCPDomain[] = {1, 3, 6, 1, 2, 1, 100, 1, 5};
oid netsnmp_TCPIPv6Domain[] = {1, 3, 6, 1, 2, 1, 100, 1, 6};
oid netsnmp_UnixDomain[] = {1, 3, 6, 1, 2, 1, 100, 1, 13};
oid netsnmp_snmpALIASDomain[] = {1, 3, 6, 1, 2, 1, 100, 1, 5};
static const oid ns_callback_domain[] = {1, 3, 6, 1, 4, 1, 2021, 251, 1};

netsnmp_transport *netsnmp_udp6_transport(struct sockaddr_in6 *addr, int local);

/* ------------------------------------------------------------------ objetos de transporte */
void netsnmp_transport_free(netsnmp_transport *t)
{
    if (!t) return;
    free(t->local);
    free(t->remote);
    free(t->data);
    free(t->tmStateRef);
    free(t->identifier);
    free(t);
}

netsnmp_transport *netsnmp_transport_copy(netsnmp_transport *t)
{
    netsnmp_transport *n;
    if (!t) return NULL;
    n = (netsnmp_transport *)malloc(sizeof(*n));
    if (!n) return NULL;
    memcpy(n, t, sizeof(*n));
    n->local = n->remote = NULL;
    n->data = NULL;
    n->tmStateRef = NULL;
    n->identifier = NULL;
    if (t->local && t->local_length > 0 && !(n->local = (unsigned char *)mos_ns13_memdup(t->local, (size_t)t->local_length))) goto falha;
    if (t->remote && t->remote_length > 0 && !(n->remote = (unsigned char *)mos_ns13_memdup(t->remote, (size_t)t->remote_length))) goto falha;
    if (t->data && t->data_length > 0 && !(n->data = mos_ns13_memdup(t->data, (size_t)t->data_length))) goto falha;
    if (t->f_copy && t->f_copy(t, n) != 0) goto falha;
    return n;
falha:
    netsnmp_transport_free(n);
    return NULL;
}

char *netsnmp_transport_peer_string(netsnmp_transport *t, void *data, int len)
{
    if (!t) return NULL;
    if (t->f_fmtaddr) return t->f_fmtaddr(t, data, len);
    return mos_ns13_strdup("<UNKNOWN>");
}

int netsnmp_transport_send(netsnmp_transport *t, void *data, int len, void **opaque, int *olength)
{
    if (!t || !t->f_send) return SNMPERR_GENERR;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET)) {
        char *s = netsnmp_transport_peer_string(t, opaque ? *opaque : NULL, olength ? *olength : 0);
        snmp_log(LOG_DEBUG, "\nSending %d bytes to %s\n", len, s ? s : "UNKNOWN");
        xdump(data, (size_t)len, "");
        free(s);
    }
    return t->f_send(t, data, len, opaque, olength);
}

int netsnmp_transport_recv(netsnmp_transport *t, void *data, int len, void **opaque, int *olength)
{
    int rc;
    if (!t || !t->f_recv) return SNMPERR_GENERR;
    rc = t->f_recv(t, data, len, opaque, olength);
    if (rc > 0 && netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET)) {
        char *s = netsnmp_transport_peer_string(t, opaque ? *opaque : NULL, olength ? *olength : 0);
        snmp_log(LOG_DEBUG, "\nReceived %d byte packet from %s\n", rc, s ? s : "UNKNOWN");
        xdump(data, (size_t)rc, "");
        free(s);
    }
    return rc;
}

int netsnmp_transport_add_to_list(netsnmp_transport_list **transport_list, netsnmp_transport *transport)
{
    netsnmp_transport_list *n;
    if (!transport_list) return 1;
    n = (netsnmp_transport_list *)malloc(sizeof(*n));
    if (!n) return 1;
    n->transport = transport;
    n->next = *transport_list;
    *transport_list = n;
    return 0;
}

int netsnmp_transport_remove_from_list(netsnmp_transport_list **transport_list, netsnmp_transport *transport)
{
    netsnmp_transport_list *p, *prev = NULL;
    if (!transport_list) return 1;
    for (p = *transport_list; p; prev = p, p = p->next)
        if (p->transport == transport) {
            if (prev) prev->next = p->next;
            else *transport_list = p->next;
            free(p);
            return 0;
        }
    return 1;
}

int netsnmp_transport_config_compare(netsnmp_transport_config *left, netsnmp_transport_config *right)
{
    return strcmp(left->key, right->key);
}

netsnmp_transport_config *netsnmp_transport_create_config(char *key, char *value)
{
    netsnmp_transport_config *c = (netsnmp_transport_config *)malloc(sizeof(*c));
    if (!c) return NULL;
    c->key = mos_ns13_strdup(key);
    c->value = mos_ns13_strdup(value);
    if ((key && !c->key) || (value && !c->value)) {
        free(c->key);
        free(c->value);
        free(c);
        return NULL;
    }
    return c;
}

/* ------------------------------------------------------------------ registro de domínios */
static netsnmp_tdomain *ns_domain_list;
static int ns_tdomain_inited;

int netsnmp_tdomain_register(netsnmp_tdomain *n)
{
    netsnmp_tdomain **prevNext = &ns_domain_list, *d;
    if (!n) return -1;
    for (d = ns_domain_list; d; d = d->next) {
        const char **p, **q;
        if (d == n) return -1;
        for (p = n->prefix; p && *p; p++)
            for (q = d->prefix; q && *q; q++)
                if (!strcasecmp(*p, *q)) return -1;
        prevNext = &d->next;
    }
    n->next = NULL;
    *prevNext = n;
    return 0;
}

int netsnmp_tdomain_unregister(netsnmp_tdomain *n)
{
    netsnmp_tdomain **prevNext = &ns_domain_list, *d;
    for (d = ns_domain_list; d; prevNext = &d->next, d = d->next)
        if (d == n) {
            *prevNext = d->next;
            return 1;
        }
    return 0;
}

void netsnmp_clear_tdomain_list(void)
{
    netsnmp_tdomain *d = ns_domain_list, *n;
    for (; d; d = n) {
        n = d->next;
        d->next = NULL;
    }
    ns_domain_list = NULL;
    ns_tdomain_inited = 0;
}

void netsnmp_tdomain_init(void)
{
    if (ns_tdomain_inited) return;
    ns_tdomain_inited = 1;
    netsnmp_udp_ctor();
    netsnmp_tcp_ctor();
    netsnmp_alias_ctor();
    netsnmp_unix_ctor();
    netsnmp_udpipv6_ctor();
    netsnmp_tcpipv6_ctor();
}

void init_snmp_transport(void)
{
    netsnmp_ds_register_config(ASN_BOOLEAN, "snmp", "dontLoadHostConfig", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_LOAD_HOST_FILES);
    netsnmp_tdomain_init();
}

int netsnmp_tdomain_support(const oid *in_oid, size_t in_len, const oid **out_oid, size_t *out_len)
{
    netsnmp_tdomain *d;
    for (d = ns_domain_list; d; d = d->next)
        if (netsnmp_oid_equals(in_oid, in_len, d->name, d->name_length) == 0) {
            if (out_oid) *out_oid = d->name;
            if (out_len) *out_len = d->name_length;
            return 1;
        }
    return 0;
}

static netsnmp_tdomain *ns_find_tdomain(const char *spec, size_t len)
{
    netsnmp_tdomain *d;
    for (d = ns_domain_list; d; d = d->next) {
        const char **p;
        for (p = d->prefix; p && *p; p++)
            if (strlen(*p) == len && !strncasecmp(*p, spec, len)) return d;
    }
    return NULL;
}

static netsnmp_transport *ns_create(netsnmp_tdomain *d, const char *addr, int local, const char *target)
{
    netsnmp_transport *t = NULL;
    if (d->f_create_from_tstring_new) t = d->f_create_from_tstring_new(addr, local, target);
    else if (d->f_create_from_tstring) t = d->f_create_from_tstring(addr, local);
    return t;
}

netsnmp_transport *netsnmp_tdomain_transport_full(const char *application, const char *str, int local, const char *default_domain,
                                                  const char *default_target)
{
    const char *const *dlist = NULL;
    const char *colon, *addr = str;
    netsnmp_tdomain *d = NULL;
    netsnmp_transport *t = NULL;
    if (!ns_tdomain_inited) netsnmp_tdomain_init();
    if (str && *str) {
        colon = strchr(str, ':');
        if (colon && colon != str) {
            d = ns_find_tdomain(str, (size_t)(colon - str));
            if (d) addr = colon + 1;
        }
    }
    if (d) {
        const char *tgt = default_target;
        if (!tgt) tgt = netsnmp_lookup_default_target(application, d->prefix[0]);
        if (!addr || !*addr) addr = tgt ? tgt : "";
        t = ns_create(d, addr, local, tgt);
        return t;
    }
    /* sem prefixo: tenta os domínios padrão da aplicação, depois o default_domain */
    dlist = netsnmp_lookup_default_domains(application);
    if (dlist) {
        for (; *dlist && !t; dlist++) {
            const char *tgt;
            d = ns_find_tdomain(*dlist, strlen(*dlist));
            if (!d) continue;
            tgt = default_target ? default_target : netsnmp_lookup_default_target(application, *dlist);
            t = ns_create(d, (str && *str) ? str : (tgt ? tgt : ""), local, tgt);
        }
        if (t) return t;
    }
    d = ns_find_tdomain(default_domain ? default_domain : "udp", strlen(default_domain ? default_domain : "udp"));
    if (!d) {
        snmp_log(LOG_ERR, "No support for any checked transport domain\n");
        return NULL;
    }
    {
        const char *tgt = default_target ? default_target : netsnmp_lookup_default_target(application, d->prefix[0]);
        t = ns_create(d, (str && *str) ? str : (tgt ? tgt : ""), local, tgt);
    }
    return t;
}

netsnmp_transport *netsnmp_tdomain_transport(const char *str, int local, const char *default_domain)
{
    return netsnmp_tdomain_transport_full("snmp", str, local, default_domain, NULL);
}

netsnmp_transport *netsnmp_tdomain_transport_oid(const oid *dom, size_t dom_len, const u_char *o, size_t o_len, int local)
{
    netsnmp_tdomain *d;
    if (!ns_tdomain_inited) netsnmp_tdomain_init();
    for (d = ns_domain_list; d; d = d->next)
        if (netsnmp_oid_equals(dom, dom_len, d->name, d->name_length) == 0)
            return d->f_create_from_ostring ? d->f_create_from_ostring(o, o_len, local) : NULL;
    snmp_log(LOG_ERR, "No support for requested transport domain\n");
    return NULL;
}

netsnmp_transport *netsnmp_transport_open(const char *application, const char *str, int local)
{
    return netsnmp_tdomain_transport_full(application, str, local, NULL, NULL);
}

netsnmp_transport *netsnmp_transport_open_client(const char *application, const char *str)
{
    return netsnmp_transport_open(application, str, 0);
}

netsnmp_transport *netsnmp_transport_open_server(const char *application, const char *str)
{
    return netsnmp_transport_open(application, str, 1);
}

/* ------------------------------------------------------------------ socket genérico */
int netsnmp_socketbase_close(netsnmp_transport *t)
{
    int rc = -1;
    if (t && t->sock >= 0) {
        rc = close(t->sock);
        t->sock = -1;
    }
    return rc;
}

int netsnmp_set_non_blocking_mode(int sock, int non_blocking_mode)
{
    int fl = fcntl(sock, F_GETFL, 0);
    if (fl < 0) return fl;
    if (non_blocking_mode) fl |= O_NONBLOCK;
    else fl &= ~O_NONBLOCK;
    return fcntl(sock, F_SETFL, fl);
}

int netsnmp_sock_buffer_set(int s, int optname, int local, int size)
{
    int cur = 0;
    socklen_t l = sizeof(cur);
    if (size == 0) {
        int which;
        if (optname == SO_SNDBUF) which = local ? NETSNMP_DS_LIB_SERVERSENDBUF : NETSNMP_DS_LIB_CLIENTSENDBUF;
        else if (optname == SO_RCVBUF) which = local ? NETSNMP_DS_LIB_SERVERRECVBUF : NETSNMP_DS_LIB_CLIENTRECVBUF;
        else return -1;
        size = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, which);
    }
    if (size > 0) setsockopt(s, SOL_SOCKET, optname, &size, sizeof(size));
    if (getsockopt(s, SOL_SOCKET, optname, &cur, &l) != 0) return -1;
    return cur;
}

/* ------------------------------------------------------------------ IPv4: endereços */
static int ns_default_port(void)
{
    int p = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DEFAULT_PORT);
    return p > 0 ? p : SNMP_PORT;
}

static int ns_all_digits(const char *s)
{
    if (!*s) return 0;
    for (; *s; s++)
        if (!ns_isdigit((unsigned char)*s)) return 0;
    return 1;
}

static int ns_resolve4(const char *host, struct in_addr *out)
{
    struct addrinfo hints, *res = NULL, *r;
    if (!strcmp(host, "255.255.255.255")) {
        out->s_addr = 0xffffffffU;
        return 1;
    }
    if (inet_pton(AF_INET, host, out) == 1) return 1;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &res) != 0 || !res) return 0;
    for (r = res; r; r = r->ai_next)
        if (r->ai_family == AF_INET && r->ai_addr) {
            *out = ((struct sockaddr_in *)r->ai_addr)->sin_addr;
            freeaddrinfo(res);
            return 1;
        }
    freeaddrinfo(res);
    return 0;
}

/* "host", "host:porta", "porta", "" sobre os valores de default_target */
static int ns_apply4(struct sockaddr_in *addr, const char *spec)
{
    char *dup, *cp;
    if (!spec || !*spec) return 1;
    dup = mos_ns13_strdup(spec);
    if (!dup) return 0;
    if (ns_all_digits(dup)) {
        addr->sin_port = ns_htons((u_short)atoi(dup));
        free(dup);
        return 1;
    }
    cp = strrchr(dup, ':');
    if (cp) {
        *cp++ = 0;
        if (*cp) {
            char *e;
            long p = strtol(cp, &e, 10);
            if (*e || p < 0 || p > 65535) {
                /* nome de serviço */
                free(dup);
                return 0;
            }
            addr->sin_port = ns_htons((u_short)p);
        }
    }
    if (*dup) {
        if (!ns_resolve4(dup, &addr->sin_addr)) {
            free(dup);
            return 0;
        }
    }
    free(dup);
    return 1;
}

int netsnmp_sockaddr_in2(struct sockaddr_in *addr, const char *inpeername, const char *default_target)
{
    if (!addr) return 0;
    memset(addr, 0, sizeof(*addr));
    addr->sin_len = sizeof(*addr);
    addr->sin_family = AF_INET;
    addr->sin_addr.s_addr = INADDR_ANY;
    addr->sin_port = ns_htons((u_short)ns_default_port());
    if (default_target && !ns_apply4(addr, default_target)) return 0;
    return ns_apply4(addr, inpeername);
}

int netsnmp_sockaddr_in(struct sockaddr_in *addr, const char *peername, int remote_port)
{
    char buf[16];
    if (remote_port > 0) {
        snprintf(buf, sizeof(buf), "%d", remote_port);
        return netsnmp_sockaddr_in2(addr, peername, buf);
    }
    return netsnmp_sockaddr_in2(addr, peername, NULL);
}

char *netsnmp_ipv4_fmtaddr(const char *prefix, netsnmp_transport *t, void *data, int len)
{
    netsnmp_indexed_addr_pair *pair = NULL;
    char tmp[128], a[INET_ADDRSTRLEN], b[INET_ADDRSTRLEN];
    if (data && len == (int)sizeof(netsnmp_indexed_addr_pair)) pair = (netsnmp_indexed_addr_pair *)data;
    else if (t && t->data && t->data_length == (int)sizeof(netsnmp_indexed_addr_pair)) pair = (netsnmp_indexed_addr_pair *)t->data;
    if (!pair && data && len == (int)sizeof(struct sockaddr_in)) {
        struct sockaddr_in *to = (struct sockaddr_in *)data;
        inet_ntop(AF_INET, &to->sin_addr, a, sizeof(a));
        snprintf(tmp, sizeof(tmp), "%s: [%s]:%hu", prefix, a, ns_ntohs(to->sin_port));
        return mos_ns13_strdup(tmp);
    }
    if (!pair) {
        snprintf(tmp, sizeof(tmp), "%s: unknown", prefix);
        return mos_ns13_strdup(tmp);
    }
    inet_ntop(AF_INET, &pair->remote_addr.sin_addr, a, sizeof(a));
    inet_ntop(AF_INET, &pair->local_addr.sin_addr, b, sizeof(b));
    snprintf(tmp, sizeof(tmp), "%s: [%s]:%hu->[%s]:%hu", prefix, a, ns_ntohs(pair->remote_addr.sin_port), b, ns_ntohs(pair->local_addr.sin_port));
    return mos_ns13_strdup(tmp);
}

/* ------------------------------------------------------------------ UDP sobre IPv4 */
void _netsnmp_udp_sockopt_set(int fd, int local)
{
    int one = 1;
    /* permite mandar para endereços de broadcast, como o macOS faz nos sockets UDP do SNMP */
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
    netsnmp_sock_buffer_set(fd, SO_SNDBUF, local, 0);
    netsnmp_sock_buffer_set(fd, SO_RCVBUF, local, 0);
}

int netsnmp_udpbase_recv(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    netsnmp_indexed_addr_pair *pair;
    socklen_t fl = sizeof(struct sockaddr_in), ll = sizeof(struct sockaddr_in);
    int rc;
    if (!t || t->sock < 0) return -1;
    pair = (netsnmp_indexed_addr_pair *)calloc(1, sizeof(*pair));
    if (!pair) {
        if (opaque) *opaque = NULL;
        if (olength) *olength = 0;
        return -1;
    }
    do {
        rc = (int)recvfrom(t->sock, buf, (size_t)size, 0, (struct sockaddr *)&pair->remote_addr, &fl);
    } while (rc < 0 && errno == EINTR);
    if (rc < 0) {
        free(pair);
        if (opaque) *opaque = NULL;
        if (olength) *olength = 0;
        return -1;
    }
    getsockname(t->sock, (struct sockaddr *)&pair->local_addr, &ll);
    if (opaque) *opaque = pair;
    else free(pair);
    if (olength) *olength = sizeof(*pair);
    return rc;
}

int netsnmp_udpbase_send(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    netsnmp_indexed_addr_pair *pair = NULL;
    struct sockaddr *to = NULL;
    int rc;
    if (opaque && *opaque && olength && *olength == (int)sizeof(netsnmp_indexed_addr_pair)) pair = (netsnmp_indexed_addr_pair *)*opaque;
    else if (t->data && t->data_length == (int)sizeof(netsnmp_indexed_addr_pair)) pair = (netsnmp_indexed_addr_pair *)t->data;
    if (pair) to = (struct sockaddr *)&pair->remote_addr;
    else if (opaque && *opaque && olength && *olength == (int)sizeof(struct sockaddr_in)) to = (struct sockaddr *)*opaque;
    if (!to || t->sock < 0) return -1;
    do {
        rc = (int)sendto(t->sock, buf, (size_t)size, 0, to, sizeof(struct sockaddr_in));
    } while (rc < 0 && errno == EINTR);
    return rc;
}

char *netsnmp_udp_fmtaddr(netsnmp_transport *t, void *data, int len) { return netsnmp_ipv4_fmtaddr("UDP", t, data, len); }

netsnmp_transport *netsnmp_udpipv4base_transport(struct sockaddr_in *addr, int local)
{
    netsnmp_transport *t;
    const char *client;
    if (!addr || addr->sin_family != AF_INET) return NULL;
    t = (netsnmp_transport *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->domain = netsnmpUDPDomain;
    t->domain_length = (int)netsnmpUDPDomain_len;
    t->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (t->sock < 0) {
        netsnmp_transport_free(t);
        return NULL;
    }
    _netsnmp_udp_sockopt_set(t->sock, local);
    if (local) {
        if (bind(t->sock, (struct sockaddr *)addr, sizeof(*addr)) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->local = (unsigned char *)malloc(6);
        if (t->local) {
            memcpy(t->local, &addr->sin_addr.s_addr, 4);
            memcpy(t->local + 4, &addr->sin_port, 2);
            t->local_length = 6;
        }
    } else {
        netsnmp_indexed_addr_pair *pair = (netsnmp_indexed_addr_pair *)calloc(1, sizeof(*pair));
        client = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_CLIENT_ADDR);
        if (client) {
            struct sockaddr_in ca;
            if (netsnmp_sockaddr_in2(&ca, client, "0") && bind(t->sock, (struct sockaddr *)&ca, sizeof(ca)) != 0) {
                free(pair);
                netsnmp_socketbase_close(t);
                netsnmp_transport_free(t);
                return NULL;
            }
        }
        if (!pair) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        pair->remote_addr = *addr;
        t->data = pair;
        t->data_length = sizeof(*pair);
        t->remote = (unsigned char *)malloc(6);
        if (t->remote) {
            memcpy(t->remote, &addr->sin_addr.s_addr, 4);
            memcpy(t->remote + 4, &addr->sin_port, 2);
            t->remote_length = 6;
        }
    }
    t->msgMaxSize = 0xffff - 8 - 20;
    t->f_recv = netsnmp_udpbase_recv;
    t->f_send = netsnmp_udpbase_send;
    t->f_close = netsnmp_socketbase_close;
    t->f_accept = NULL;
    t->f_fmtaddr = netsnmp_udp_fmtaddr;
    return t;
}

netsnmp_transport *netsnmp_udp_transport(struct sockaddr_in *addr, int local)
{
    netsnmp_transport *t = netsnmp_udpipv4base_transport(addr, local);
    if (t) t->f_fmtaddr = netsnmp_udp_fmtaddr;
    return t;
}

static netsnmp_transport *ns_udp_tstring(const char *str, int local, const char *default_target)
{
    struct sockaddr_in addr;
    if (!netsnmp_sockaddr_in2(&addr, str, default_target)) return NULL;
    return netsnmp_udp_transport(&addr, local);
}

static netsnmp_transport *ns_udp_ostring(const u_char *o, size_t o_len, int local)
{
    struct sockaddr_in addr;
    if (o_len != 6) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sin_len = sizeof(addr);
    addr.sin_family = AF_INET;
    memcpy(&addr.sin_addr, o, 4);
    memcpy(&addr.sin_port, o + 4, 2);
    return netsnmp_udp_transport(&addr, local);
}

static const char *ns_udp_prefix[] = {"udp", NULL};
static netsnmp_tdomain ns_udp_domain;

void netsnmp_udp_ctor(void)
{
    ns_udp_domain.name = netsnmpUDPDomain;
    ns_udp_domain.name_length = netsnmpUDPDomain_len;
    ns_udp_domain.prefix = ns_udp_prefix;
    ns_udp_domain.f_create_from_tstring = NULL;
    ns_udp_domain.f_create_from_tstring_new = ns_udp_tstring;
    ns_udp_domain.f_create_from_ostring = ns_udp_ostring;
    netsnmp_tdomain_register(&ns_udp_domain);
}

/* com2sec: nome de segurança por comunidade e rede de origem (snmpd.conf) */
struct ns_com2sec {
    char secName[VACMSTRINGLEN];
    char contextName[VACMSTRINGLEN];
    char community[COMMUNITY_MAX_LEN];
    int family;
    u_char net[16], mask[16];
    char path[104];
    struct ns_com2sec *next;
};
static struct ns_com2sec *ns_c2s4, *ns_c2s6, *ns_c2sunix;

static void ns_c2s_free(struct ns_com2sec **l)
{
    while (*l) {
        struct ns_com2sec *n = (*l)->next;
        free(*l);
        *l = n;
    }
}

static void ns_c2s4_free(void) { ns_c2s_free(&ns_c2s4); }
static void ns_c2s6_free(void) { ns_c2s_free(&ns_c2s6); }
static void ns_c2sunix_free(void) { ns_c2s_free(&ns_c2sunix); }

/* separa "[-Cn contexto] nome origem comunidade" */
static int ns_c2s_split(const char *token, char *param, struct ns_com2sec *e, char *source, size_t srclen)
{
    char *cp = param, *w;
    char *st = NULL;
    memset(e, 0, sizeof(*e));
    w = strtok_r(cp, " \t", &st);
    if (w && !strcmp(w, "-Cn")) {
        w = strtok_r(NULL, " \t", &st);
        if (!w) {
            config_perror("missing CONTEXT_NAME parameter");
            return 0;
        }
        snprintf(e->contextName, sizeof(e->contextName), "%s", w);
        w = strtok_r(NULL, " \t", &st);
    }
    if (!w) {
        config_perror("missing NAME parameter");
        return 0;
    }
    if (strlen(w) >= VACM_MAX_STRING) {
        config_perror("security name too long");
        return 0;
    }
    snprintf(e->secName, sizeof(e->secName), "%s", w);
    w = strtok_r(NULL, " \t", &st);
    if (!w) {
        config_perror("missing SOURCE parameter");
        return 0;
    }
    snprintf(source, srclen, "%s", w);
    w = strtok_r(NULL, " \t", &st);
    if (!w) {
        config_perror("missing COMMUNITY parameter");
        return 0;
    }
    if (strlen(w) >= COMMUNITY_MAX_LEN) {
        config_perror("community name too long");
        return 0;
    }
    snprintf(e->community, sizeof(e->community), "%s", w);
    (void)token;
    return 1;
}

static void ns_c2s_append(struct ns_com2sec **l, struct ns_com2sec *e)
{
    struct ns_com2sec *n = (struct ns_com2sec *)malloc(sizeof(*n)), **pp = l;
    if (!n) return;
    *n = *e;
    n->next = NULL;
    while (*pp) pp = &(*pp)->next;
    *pp = n;
}

void netsnmp_udp_parse_security(const char *token, char *param)
{
    struct ns_com2sec e;
    char source[256], *slash;
    struct in_addr net, mask;
    if (!param) return;
    if (!ns_c2s_split(token, param, &e, source, sizeof(source))) return;
    net.s_addr = 0;
    mask.s_addr = 0;
    if (strcmp(source, "default") != 0) {
        slash = strchr(source, '/');
        if (slash) *slash++ = 0;
        if (!ns_resolve4(source, &net)) {
            config_perror("cannot resolve source hostname");
            return;
        }
        if (slash) {
            if (ns_all_digits(slash)) {
                int bits = atoi(slash);
                if (bits < 0 || bits > 32) {
                    config_perror("bad mask length");
                    return;
                }
                mask.s_addr = bits ? ns_htonl(0xffffffffU << (32 - bits)) : 0;
            } else if (inet_pton(AF_INET, slash, &mask) != 1) {
                config_perror("bad mask");
                return;
            }
        } else {
            mask.s_addr = 0xffffffffU;
        }
        if ((net.s_addr & ~mask.s_addr) != 0) {
            config_perror("source/mask mismatch");
            return;
        }
    }
    e.family = AF_INET;
    memcpy(e.net, &net, 4);
    memcpy(e.mask, &mask, 4);
    ns_c2s_append(&ns_c2s4, &e);
}

int netsnmp_udp_getSecName(void *opaque, int olength, const char *community, size_t community_len, const char **secname,
                           const char **contextName)
{
    struct ns_com2sec *c;
    netsnmp_indexed_addr_pair *pair = (netsnmp_indexed_addr_pair *)opaque;
    in_addr_t from;
    if (secname) *secname = NULL;
    if (!ns_c2s4) return 1;
    if (!pair || olength != (int)sizeof(*pair)) return 1;
    from = pair->remote_addr.sin_addr.s_addr;
    for (c = ns_c2s4; c; c = c->next) {
        in_addr_t n, m;
        memcpy(&n, c->net, 4);
        memcpy(&m, c->mask, 4);
        if (community_len == strlen(c->community) && !memcmp(community, c->community, community_len) && (from & m) == n) {
            if (secname) *secname = c->secName;
            if (contextName) *contextName = c->contextName;
            break;
        }
    }
    return 1;
}

void netsnmp_udp_agent_config_tokens_register(void)
{
    register_app_config_handler("com2sec", netsnmp_udp_parse_security, ns_c2s4_free, "[-Cn CONTEXT] secName IPv4-network-address[/netmask] community");
}

/* ------------------------------------------------------------------ IPv6: endereços */
static int ns_resolve6(const char *host, struct in6_addr *out)
{
    struct addrinfo hints, *res = NULL, *r;
    if (inet_pton(AF_INET6, host, out) == 1) return 1;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET6;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &res) != 0 || !res) return 0;
    for (r = res; r; r = r->ai_next)
        if (r->ai_family == AF_INET6 && r->ai_addr) {
            *out = ((struct sockaddr_in6 *)r->ai_addr)->sin6_addr;
            freeaddrinfo(res);
            return 1;
        }
    freeaddrinfo(res);
    return 0;
}

/* "[addr]:porta", "[addr]", "addr" (com dois-pontos), "host:porta", "porta" */
static int ns_apply6(struct sockaddr_in6 *addr, const char *spec)
{
    char *dup, *host, *port = NULL;
    if (!spec || !*spec) return 1;
    dup = mos_ns13_strdup(spec);
    if (!dup) return 0;
    host = dup;
    if (ns_all_digits(dup)) {
        addr->sin6_port = ns_htons((u_short)atoi(dup));
        free(dup);
        return 1;
    }
    if (*dup == '[') {
        char *e = strchr(dup, ']');
        if (!e) {
            free(dup);
            return 0;
        }
        *e = 0;
        host = dup + 1;
        if (e[1] == ':') port = e + 2;
    } else {
        char *c1 = strchr(dup, ':'), *c2 = strrchr(dup, ':');
        if (c1 && c1 == c2) {
            /* um só dois-pontos: host:porta */
            *c1 = 0;
            port = c1 + 1;
        }
    }
    if (port && *port) {
        char *e;
        long p = strtol(port, &e, 10);
        if (*e || p < 0 || p > 65535) {
            free(dup);
            return 0;
        }
        addr->sin6_port = ns_htons((u_short)p);
    }
    if (*host) {
        /* %escopo depois do endereço */
        char *pct = strchr(host, '%');
        if (pct) {
            *pct++ = 0;
            addr->sin6_scope_id = (uint32_t)atoi(pct);
        }
        if (!ns_resolve6(host, &addr->sin6_addr)) {
            free(dup);
            return 0;
        }
    }
    free(dup);
    return 1;
}

int netsnmp_sockaddr_in6_2(struct sockaddr_in6 *addr, const char *inpeername, const char *default_target)
{
    if (!addr) return 0;
    memset(addr, 0, sizeof(*addr));
    addr->sin6_len = sizeof(*addr);
    addr->sin6_family = AF_INET6;
    addr->sin6_port = ns_htons((u_short)ns_default_port());
    if (default_target && !ns_apply6(addr, default_target)) return 0;
    return ns_apply6(addr, inpeername);
}

int netsnmp_sockaddr_in6(struct sockaddr_in6 *addr, const char *inpeername, int remote_port)
{
    char buf[16];
    if (remote_port > 0) {
        snprintf(buf, sizeof(buf), "%d", remote_port);
        return netsnmp_sockaddr_in6_2(addr, inpeername, buf);
    }
    return netsnmp_sockaddr_in6_2(addr, inpeername, NULL);
}

char *netsnmp_ipv6_fmtaddr(const char *prefix, netsnmp_transport *t, void *data, int len)
{
    struct sockaddr_in6 *to = NULL;
    char tmp[INET6_ADDRSTRLEN + 64], a[INET6_ADDRSTRLEN];
    if (data && len == (int)sizeof(struct sockaddr_in6)) to = (struct sockaddr_in6 *)data;
    else if (t && t->data && t->data_length == (int)sizeof(struct sockaddr_in6)) to = (struct sockaddr_in6 *)t->data;
    if (!to) {
        snprintf(tmp, sizeof(tmp), "%s: unknown", prefix);
        return mos_ns13_strdup(tmp);
    }
    inet_ntop(AF_INET6, &to->sin6_addr, a, sizeof(a));
    snprintf(tmp, sizeof(tmp), "%s: [%s]:%hu", prefix, a, ns_ntohs(to->sin6_port));
    return mos_ns13_strdup(tmp);
}

static char *ns_udp6_fmtaddr(netsnmp_transport *t, void *data, int len) { return netsnmp_ipv6_fmtaddr("UDP/IPv6", t, data, len); }

static int ns_udp6_recv(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    struct sockaddr_in6 *from = (struct sockaddr_in6 *)calloc(1, sizeof(*from));
    socklen_t fl = sizeof(*from);
    int rc;
    if (!from) return -1;
    do {
        rc = (int)recvfrom(t->sock, buf, (size_t)size, 0, (struct sockaddr *)from, &fl);
    } while (rc < 0 && errno == EINTR);
    if (rc < 0 || !opaque) {
        free(from);
        if (opaque) *opaque = NULL;
        if (olength) *olength = 0;
        return rc;
    }
    *opaque = from;
    if (olength) *olength = sizeof(*from);
    return rc;
}

static int ns_udp6_send(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    struct sockaddr *to = NULL;
    int rc;
    if (opaque && *opaque && olength && *olength == (int)sizeof(struct sockaddr_in6)) to = (struct sockaddr *)*opaque;
    else if (t->data && t->data_length == (int)sizeof(struct sockaddr_in6)) to = (struct sockaddr *)t->data;
    if (!to || t->sock < 0) return -1;
    do {
        rc = (int)sendto(t->sock, buf, (size_t)size, 0, to, sizeof(struct sockaddr_in6));
    } while (rc < 0 && errno == EINTR);
    return rc;
}

netsnmp_transport *netsnmp_udp6_transport(struct sockaddr_in6 *addr, int local)
{
    netsnmp_transport *t;
    int one = 1;
    if (!addr || addr->sin6_family != AF_INET6) return NULL;
    t = (netsnmp_transport *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->domain = netsnmp_UDPIPv6Domain;
    t->domain_length = sizeof(netsnmp_UDPIPv6Domain) / sizeof(oid);
    t->sock = socket(AF_INET6, SOCK_DGRAM, 0);
    if (t->sock < 0) {
        netsnmp_transport_free(t);
        return NULL;
    }
    _netsnmp_udp_sockopt_set(t->sock, local);
    if (local) {
        setsockopt(t->sock, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one));
        if (bind(t->sock, (struct sockaddr *)addr, sizeof(*addr)) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->local = (unsigned char *)malloc(18);
        if (t->local) {
            memcpy(t->local, &addr->sin6_addr, 16);
            memcpy(t->local + 16, &addr->sin6_port, 2);
            t->local_length = 18;
        }
    } else {
        t->data = mos_ns13_memdup(addr, sizeof(*addr));
        if (!t->data) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->data_length = sizeof(*addr);
        t->remote = (unsigned char *)malloc(18);
        if (t->remote) {
            memcpy(t->remote, &addr->sin6_addr, 16);
            memcpy(t->remote + 16, &addr->sin6_port, 2);
            t->remote_length = 18;
        }
    }
    t->msgMaxSize = 0xffff - 8 - 40;
    t->f_recv = ns_udp6_recv;
    t->f_send = ns_udp6_send;
    t->f_close = netsnmp_socketbase_close;
    t->f_fmtaddr = ns_udp6_fmtaddr;
    return t;
}

static netsnmp_transport *ns_udp6_tstring(const char *str, int local, const char *default_target)
{
    struct sockaddr_in6 addr;
    if (!netsnmp_sockaddr_in6_2(&addr, str, default_target)) return NULL;
    return netsnmp_udp6_transport(&addr, local);
}

static netsnmp_transport *ns_udp6_ostring(const u_char *o, size_t o_len, int local)
{
    struct sockaddr_in6 addr;
    if (o_len != 18) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sin6_len = sizeof(addr);
    addr.sin6_family = AF_INET6;
    memcpy(&addr.sin6_addr, o, 16);
    memcpy(&addr.sin6_port, o + 16, 2);
    return netsnmp_udp6_transport(&addr, local);
}

static const char *ns_udp6_prefix[] = {"udp6", "ipv6", "udpv6", "udpipv6", NULL};
static netsnmp_tdomain ns_udp6_domain;

void netsnmp_udpipv6_ctor(void)
{
    ns_udp6_domain.name = netsnmp_UDPIPv6Domain;
    ns_udp6_domain.name_length = sizeof(netsnmp_UDPIPv6Domain) / sizeof(oid);
    ns_udp6_domain.prefix = ns_udp6_prefix;
    ns_udp6_domain.f_create_from_tstring_new = ns_udp6_tstring;
    ns_udp6_domain.f_create_from_ostring = ns_udp6_ostring;
    netsnmp_tdomain_register(&ns_udp6_domain);
}

void netsnmp_udp6_parse_security(const char *token, char *param)
{
    struct ns_com2sec e;
    char source[256], *slash;
    struct in6_addr net, mask;
    int i;
    if (!param) return;
    if (!ns_c2s_split(token, param, &e, source, sizeof(source))) return;
    memset(&net, 0, sizeof(net));
    memset(&mask, 0, sizeof(mask));
    if (strcmp(source, "default") != 0) {
        int bits = 128;
        slash = strchr(source, '/');
        if (slash) {
            *slash++ = 0;
            bits = atoi(slash);
            if (bits < 0 || bits > 128) {
                config_perror("bad mask length");
                return;
            }
        }
        if (!ns_resolve6(source, &net)) {
            config_perror("cannot resolve IPv6 source hostname");
            return;
        }
        for (i = 0; i < 16; i++) {
            int b = bits - i * 8;
            ((u_char *)&mask)[i] = b >= 8 ? 0xff : b > 0 ? (u_char)(0xff << (8 - b)) : 0;
            ((u_char *)&net)[i] &= ((u_char *)&mask)[i];
        }
    }
    e.family = AF_INET6;
    memcpy(e.net, &net, 16);
    memcpy(e.mask, &mask, 16);
    ns_c2s_append(&ns_c2s6, &e);
}

int netsnmp_udp6_getSecName(void *opaque, int olength, const char *community, int community_len, const char **secname,
                            const char **contextName)
{
    struct ns_com2sec *c;
    struct sockaddr_in6 *from = (struct sockaddr_in6 *)opaque;
    if (secname) *secname = NULL;
    if (!ns_c2s6) return 1;
    if (!from || olength != (int)sizeof(*from)) return 1;
    for (c = ns_c2s6; c; c = c->next) {
        int i, ok = 1;
        if ((size_t)community_len != strlen(c->community) || memcmp(community, c->community, (size_t)community_len)) continue;
        for (i = 0; i < 16 && ok; i++)
            if ((((const u_char *)&from->sin6_addr)[i] & c->mask[i]) != c->net[i]) ok = 0;
        if (ok) {
            if (secname) *secname = c->secName;
            if (contextName) *contextName = c->contextName;
            break;
        }
    }
    return 1;
}

void netsnmp_udp6_agent_config_tokens_register(void)
{
    register_app_config_handler("com2sec6", netsnmp_udp6_parse_security, ns_c2s6_free, "[-Cn CONTEXT] secName IPv6-network-address[/netmask] community");
}

/* ------------------------------------------------------------------ TCP */
int netsnmp_tcpbase_recv(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    int rc;
    if (!t || t->sock < 0) return -1;
    do {
        rc = (int)recv(t->sock, buf, (size_t)size, 0);
    } while (rc < 0 && (errno == EINTR || errno == EAGAIN));
    if (opaque) *opaque = NULL;
    if (olength) *olength = 0;
    if (rc > 0 && opaque && t->data && t->data_length > 0) {
        *opaque = mos_ns13_memdup(t->data, (size_t)t->data_length);
        if (*opaque && olength) *olength = t->data_length;
    }
    return rc;
}

int netsnmp_tcpbase_send(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    int sent = 0;
    (void)opaque;
    (void)olength;
    if (!t || t->sock < 0) return -1;
    while (sent < size) {
        int rc = (int)send(t->sock, (const char *)buf + sent, (size_t)(size - sent), 0);
        if (rc < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        sent += rc;
    }
    return sent;
}

static char *ns_tcp_fmtaddr(netsnmp_transport *t, void *data, int len) { return netsnmp_ipv4_fmtaddr("TCP", t, data, len); }

static int ns_tcp_accept(netsnmp_transport *t)
{
    netsnmp_indexed_addr_pair *pair;
    socklen_t fl = sizeof(struct sockaddr_in);
    int ns;
    if (!t || t->sock < 0) return -1;
    pair = (netsnmp_indexed_addr_pair *)calloc(1, sizeof(*pair));
    if (!pair) return -1;
    ns = accept(t->sock, (struct sockaddr *)&pair->remote_addr, &fl);
    if (ns < 0) {
        free(pair);
        return -1;
    }
    free(t->data);
    t->data = pair;
    t->data_length = sizeof(*pair);
    netsnmp_set_non_blocking_mode(ns, 0);
    netsnmp_sock_buffer_set(ns, SO_SNDBUF, 1, 0);
    netsnmp_sock_buffer_set(ns, SO_RCVBUF, 1, 0);
    return ns;
}

static netsnmp_transport *ns_stream_transport(int af, const oid *dom, int domlen, const struct sockaddr *addr, socklen_t alen, int local,
                                              char *(*fmt)(netsnmp_transport *, void *, int), int (*acc)(netsnmp_transport *))
{
    netsnmp_transport *t = (netsnmp_transport *)calloc(1, sizeof(*t));
    int one = 1;
    if (!t) return NULL;
    t->domain = dom;
    t->domain_length = domlen;
    t->flags = NETSNMP_TRANSPORT_FLAG_STREAM;
    t->sock = socket(af, SOCK_STREAM, 0);
    if (t->sock < 0) {
        netsnmp_transport_free(t);
        return NULL;
    }
    if (local) {
        setsockopt(t->sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (af == AF_INET6) setsockopt(t->sock, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one));
        if (bind(t->sock, addr, alen) != 0 || listen(t->sock, 128) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        netsnmp_set_non_blocking_mode(t->sock, 1);
        t->flags |= NETSNMP_TRANSPORT_FLAG_LISTEN;
        t->local = (unsigned char *)mos_ns13_memdup(addr, alen);
        t->local_length = t->local ? (int)alen : 0;
    } else {
        if (connect(t->sock, addr, alen) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->remote = (unsigned char *)mos_ns13_memdup(addr, alen);
        t->remote_length = t->remote ? (int)alen : 0;
        netsnmp_sock_buffer_set(t->sock, SO_SNDBUF, 0, 0);
        netsnmp_sock_buffer_set(t->sock, SO_RCVBUF, 0, 0);
    }
    t->msgMaxSize = 0x7fffffff;
    t->f_recv = netsnmp_tcpbase_recv;
    t->f_send = netsnmp_tcpbase_send;
    t->f_close = netsnmp_socketbase_close;
    t->f_accept = acc;
    t->f_fmtaddr = fmt;
    return t;
}

netsnmp_transport *netsnmp_tcp_transport(struct sockaddr_in *addr, int local)
{
    netsnmp_transport *t;
    if (!addr || addr->sin_family != AF_INET) return NULL;
    t = ns_stream_transport(AF_INET, netsnmp_snmpTCPDomain, sizeof(netsnmp_snmpTCPDomain) / sizeof(oid), (struct sockaddr *)addr,
                            sizeof(*addr), local, ns_tcp_fmtaddr, ns_tcp_accept);
    if (t && !local) {
        netsnmp_indexed_addr_pair *pair = (netsnmp_indexed_addr_pair *)calloc(1, sizeof(*pair));
        if (pair) {
            pair->remote_addr = *addr;
            t->data = pair;
            t->data_length = sizeof(*pair);
        }
    }
    return t;
}

static netsnmp_transport *ns_tcp_tstring(const char *str, int local, const char *default_target)
{
    struct sockaddr_in addr;
    if (!netsnmp_sockaddr_in2(&addr, str, default_target)) return NULL;
    return netsnmp_tcp_transport(&addr, local);
}

static netsnmp_transport *ns_tcp_ostring(const u_char *o, size_t o_len, int local)
{
    struct sockaddr_in addr;
    if (o_len != 6) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sin_len = sizeof(addr);
    addr.sin_family = AF_INET;
    memcpy(&addr.sin_addr, o, 4);
    memcpy(&addr.sin_port, o + 4, 2);
    return netsnmp_tcp_transport(&addr, local);
}

static const char *ns_tcp_prefix[] = {"tcp", NULL};
static netsnmp_tdomain ns_tcp_domain;

void netsnmp_tcp_ctor(void)
{
    ns_tcp_domain.name = netsnmp_snmpTCPDomain;
    ns_tcp_domain.name_length = sizeof(netsnmp_snmpTCPDomain) / sizeof(oid);
    ns_tcp_domain.prefix = ns_tcp_prefix;
    ns_tcp_domain.f_create_from_tstring_new = ns_tcp_tstring;
    ns_tcp_domain.f_create_from_ostring = ns_tcp_ostring;
    netsnmp_tdomain_register(&ns_tcp_domain);
}

static char *ns_tcp6_fmtaddr(netsnmp_transport *t, void *data, int len) { return netsnmp_ipv6_fmtaddr("TCP/IPv6", t, data, len); }

static int ns_tcp6_accept(netsnmp_transport *t)
{
    struct sockaddr_in6 *from;
    socklen_t fl = sizeof(*from);
    int ns;
    if (!t || t->sock < 0) return -1;
    from = (struct sockaddr_in6 *)calloc(1, sizeof(*from));
    if (!from) return -1;
    ns = accept(t->sock, (struct sockaddr *)from, &fl);
    if (ns < 0) {
        free(from);
        return -1;
    }
    free(t->data);
    t->data = from;
    t->data_length = sizeof(*from);
    netsnmp_set_non_blocking_mode(ns, 0);
    return ns;
}

netsnmp_transport *netsnmp_tcp6_transport(struct sockaddr_in6 *addr, int local)
{
    netsnmp_transport *t;
    if (!addr || addr->sin6_family != AF_INET6) return NULL;
    t = ns_stream_transport(AF_INET6, netsnmp_TCPIPv6Domain, sizeof(netsnmp_TCPIPv6Domain) / sizeof(oid), (struct sockaddr *)addr,
                            sizeof(*addr), local, ns_tcp6_fmtaddr, ns_tcp6_accept);
    if (t && !local) {
        t->data = mos_ns13_memdup(addr, sizeof(*addr));
        t->data_length = t->data ? (int)sizeof(*addr) : 0;
    }
    return t;
}

static netsnmp_transport *ns_tcp6_tstring(const char *str, int local, const char *default_target)
{
    struct sockaddr_in6 addr;
    if (!netsnmp_sockaddr_in6_2(&addr, str, default_target)) return NULL;
    return netsnmp_tcp6_transport(&addr, local);
}

static netsnmp_transport *ns_tcp6_ostring(const u_char *o, size_t o_len, int local)
{
    struct sockaddr_in6 addr;
    if (o_len != 18) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sin6_len = sizeof(addr);
    addr.sin6_family = AF_INET6;
    memcpy(&addr.sin6_addr, o, 16);
    memcpy(&addr.sin6_port, o + 16, 2);
    return netsnmp_tcp6_transport(&addr, local);
}

static const char *ns_tcp6_prefix[] = {"tcp6", "tcpv6", "tcpipv6", NULL};
static netsnmp_tdomain ns_tcp6_domain;

void netsnmp_tcpipv6_ctor(void)
{
    ns_tcp6_domain.name = netsnmp_TCPIPv6Domain;
    ns_tcp6_domain.name_length = sizeof(netsnmp_TCPIPv6Domain) / sizeof(oid);
    ns_tcp6_domain.prefix = ns_tcp6_prefix;
    ns_tcp6_domain.f_create_from_tstring_new = ns_tcp6_tstring;
    ns_tcp6_domain.f_create_from_ostring = ns_tcp6_ostring;
    netsnmp_tdomain_register(&ns_tcp6_domain);
}

/* ------------------------------------------------------------------ socket Unix */
static int ns_unix_create_path = 0, ns_unix_mode = 0;

void netsnmp_unix_create_path_with_mode(int mode)
{
    ns_unix_create_path = 1;
    ns_unix_mode = mode;
}

void netsnmp_unix_dont_create_path(void) { ns_unix_create_path = 0; }

static char *ns_unix_fmtaddr(netsnmp_transport *t, void *data, int len)
{
    struct sockaddr_un *to = NULL;
    char tmp[160];
    if (data && len == (int)sizeof(struct sockaddr_un)) to = (struct sockaddr_un *)data;
    else if (t && t->data && t->data_length == (int)sizeof(struct sockaddr_un)) to = (struct sockaddr_un *)t->data;
    if (!to) return mos_ns13_strdup("Local IPC: unknown");
    if (!to->sun_path[0]) return mos_ns13_strdup("Local IPC: abstract");
    snprintf(tmp, sizeof(tmp), "Local IPC: %s", to->sun_path);
    return mos_ns13_strdup(tmp);
}

static int ns_unix_accept(netsnmp_transport *t)
{
    struct sockaddr_un *from;
    socklen_t fl = sizeof(*from);
    int ns;
    if (!t || t->sock < 0) return -1;
    from = (struct sockaddr_un *)calloc(1, sizeof(*from));
    if (!from) return -1;
    ns = accept(t->sock, (struct sockaddr *)from, &fl);
    if (ns < 0) {
        free(from);
        return -1;
    }
    /* o cliente não tem nome: usa o do socket de escuta para o com2secunix */
    if (t->local && t->local_length > 0) snprintf(from->sun_path, sizeof(from->sun_path), "%.*s", t->local_length, (const char *)t->local);
    free(t->data);
    t->data = from;
    t->data_length = sizeof(*from);
    return ns;
}

static int ns_unix_close(netsnmp_transport *t)
{
    int rc = netsnmp_socketbase_close(t);
    /* quem criou o socket de escuta apaga o arquivo ao fechar */
    if ((t->flags & NETSNMP_TRANSPORT_FLAG_LISTEN) && t->local && t->local_length > 0) {
        char path[105];
        snprintf(path, sizeof(path), "%.*s", t->local_length, (const char *)t->local);
        unlink(path);
    }
    return rc;
}

static void ns_mkdirs_for(const char *path)
{
    char dir[105], *slash;
    snprintf(dir, sizeof(dir), "%s", path);
    slash = strrchr(dir, '/');
    if (slash && slash != dir) {
        *slash = 0;
        mkdirhier(dir, (mode_t)0755, 0);
    }
}

netsnmp_transport *netsnmp_unix_transport(struct sockaddr_un *addr, int local)
{
    netsnmp_transport *t;
    size_t plen;
    if (!addr || addr->sun_family != AF_UNIX) return NULL;
    plen = strnlen(addr->sun_path, sizeof(addr->sun_path));
    t = (netsnmp_transport *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->domain = netsnmp_UnixDomain;
    t->domain_length = sizeof(netsnmp_UnixDomain) / sizeof(oid);
    t->flags = NETSNMP_TRANSPORT_FLAG_STREAM;
    t->sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (t->sock < 0) {
        netsnmp_transport_free(t);
        return NULL;
    }
    if (local) {
        t->local = (unsigned char *)mos_ns13_memdup(addr->sun_path, plen);
        t->local_length = t->local ? (int)plen : 0;
        unlink(addr->sun_path);
        if (ns_unix_create_path) ns_mkdirs_for(addr->sun_path);
        if (bind(t->sock, (struct sockaddr *)addr, (socklen_t)sizeof(*addr)) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        if (ns_unix_create_path && ns_unix_mode) chmod(addr->sun_path, (mode_t)ns_unix_mode);
        if (listen(t->sock, 128) != 0) {
            netsnmp_socketbase_close(t);
            unlink(addr->sun_path);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->flags |= NETSNMP_TRANSPORT_FLAG_LISTEN;
    } else {
        t->remote = (unsigned char *)mos_ns13_memdup(addr->sun_path, plen);
        t->remote_length = t->remote ? (int)plen : 0;
        if (connect(t->sock, (struct sockaddr *)addr, (socklen_t)sizeof(*addr)) != 0) {
            netsnmp_socketbase_close(t);
            netsnmp_transport_free(t);
            return NULL;
        }
        t->data = mos_ns13_memdup(addr, sizeof(*addr));
        t->data_length = t->data ? (int)sizeof(*addr) : 0;
    }
    t->msgMaxSize = 0x7fffffff;
    t->f_recv = netsnmp_tcpbase_recv;
    t->f_send = netsnmp_tcpbase_send;
    t->f_close = ns_unix_close;
    t->f_accept = ns_unix_accept;
    t->f_fmtaddr = ns_unix_fmtaddr;
    return t;
}

static netsnmp_transport *ns_unix_tstring(const char *str, int local, const char *default_target)
{
    struct sockaddr_un addr;
    const char *p = (str && *str) ? str : default_target;
    if (!p || !*p || strlen(p) >= sizeof(addr.sun_path)) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sun_len = sizeof(addr);
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", p);
    return netsnmp_unix_transport(&addr, local);
}

static netsnmp_transport *ns_unix_ostring(const u_char *o, size_t o_len, int local)
{
    struct sockaddr_un addr;
    if (o_len == 0 || o_len >= sizeof(addr.sun_path)) return NULL;
    memset(&addr, 0, sizeof(addr));
    addr.sun_len = sizeof(addr);
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, o, o_len);
    return netsnmp_unix_transport(&addr, local);
}

static const char *ns_unix_prefix[] = {"unix", NULL};
static netsnmp_tdomain ns_unix_domain;

void netsnmp_unix_ctor(void)
{
    ns_unix_domain.name = netsnmp_UnixDomain;
    ns_unix_domain.name_length = sizeof(netsnmp_UnixDomain) / sizeof(oid);
    ns_unix_domain.prefix = ns_unix_prefix;
    ns_unix_domain.f_create_from_tstring_new = ns_unix_tstring;
    ns_unix_domain.f_create_from_ostring = ns_unix_ostring;
    netsnmp_tdomain_register(&ns_unix_domain);
}

void netsnmp_unix_parse_security(const char *token, char *param)
{
    struct ns_com2sec e;
    char source[256];
    if (!param) return;
    if (!ns_c2s_split(token, param, &e, source, sizeof(source))) return;
    e.family = AF_UNIX;
    if (strcmp(source, "default") != 0) snprintf(e.path, sizeof(e.path), "%s", source);
    ns_c2s_append(&ns_c2sunix, &e);
}

int netsnmp_unix_getSecName(void *opaque, int olength, const char *community, size_t community_len, const char **secName,
                            const char **contextName)
{
    struct ns_com2sec *c;
    struct sockaddr_un *to = (struct sockaddr_un *)opaque;
    if (secName) *secName = NULL;
    if (!ns_c2sunix) {
        /* sem com2secunix: o socket local vale como o nome de segurança padrão */
        if (secName) *secName = "default";
        return 1;
    }
    if (!to || olength != (int)sizeof(*to)) return 1;
    for (c = ns_c2sunix; c; c = c->next) {
        if (community_len != strlen(c->community) || memcmp(community, c->community, community_len)) continue;
        if (!c->path[0] || !strncmp(to->sun_path, c->path, strlen(c->path))) {
            if (secName) *secName = c->secName;
            if (contextName) *contextName = c->contextName;
            break;
        }
    }
    return 1;
}

void netsnmp_unix_agent_config_tokens_register(void)
{
    register_app_config_handler("com2secunix", netsnmp_unix_parse_security, ns_c2sunix_free, "[-Cn CONTEXT] secName sockpath community");
}

/* ------------------------------------------------------------------ alias: nome curto para outro transporte */
struct ns_alias {
    char *name, *def;
    struct ns_alias *next;
};
static struct ns_alias *ns_aliases;

static void ns_alias_parse(const char *token, char *line)
{
    char *st = NULL, *name = strtok_r(line, " \t", &st), *def = name ? strtok_r(NULL, " \t", &st) : NULL;
    struct ns_alias *a;
    (void)token;
    if (!name || !def) {
        config_perror("alias requires a NAME and a TRANSPORT_DEFINITION");
        return;
    }
    a = (struct ns_alias *)calloc(1, sizeof(*a));
    if (!a) return;
    a->name = mos_ns13_strdup(name);
    a->def = mos_ns13_strdup(def);
    a->next = ns_aliases;
    ns_aliases = a;
}

static void ns_alias_free(void)
{
    while (ns_aliases) {
        struct ns_alias *n = ns_aliases->next;
        free(ns_aliases->name);
        free(ns_aliases->def);
        free(ns_aliases);
        ns_aliases = n;
    }
}

static netsnmp_transport *ns_alias_tstring(const char *str, int local, const char *default_target)
{
    struct ns_alias *a;
    (void)default_target;
    for (a = ns_aliases; a; a = a->next)
        if (str && !strcmp(a->name, str)) return netsnmp_tdomain_transport(a->def, local, "udp");
    snmp_log(LOG_ERR, "No alias found for %s\n", str ? str : "");
    return NULL;
}

static netsnmp_transport *ns_alias_ostring(const u_char *o, size_t o_len, int local)
{
    (void)o;
    (void)o_len;
    (void)local;
    /* como no macOS: um alias só existe na forma de texto */
    return NULL;
}

static const char *ns_alias_prefix[] = {"alias", NULL};
static netsnmp_tdomain ns_alias_domain;

void netsnmp_alias_ctor(void)
{
    ns_alias_domain.name = netsnmp_snmpALIASDomain;
    ns_alias_domain.name_length = sizeof(netsnmp_snmpALIASDomain) / sizeof(oid);
    ns_alias_domain.prefix = ns_alias_prefix;
    ns_alias_domain.f_create_from_tstring_new = ns_alias_tstring;
    ns_alias_domain.f_create_from_ostring = ns_alias_ostring;
    register_config_handler("snmp", "alias", ns_alias_parse, ns_alias_free, "NAME TRANSPORT_DEFINITION");
    netsnmp_tdomain_register(&ns_alias_domain);
}

/* ------------------------------------------------------------------ callback: sessões do mesmo processo */
struct ns_cb_queue {
    int callback_num;
    netsnmp_callback_pass *item;
    struct ns_cb_queue *next;
};
static struct ns_cb_queue *ns_cb_queue_head;
static netsnmp_transport_list *ns_cb_trlist;
static int ns_cb_count;

static void ns_cb_push(int num, netsnmp_callback_pass *item)
{
    struct ns_cb_queue *q = (struct ns_cb_queue *)calloc(1, sizeof(*q)), **pp = &ns_cb_queue_head;
    if (!q) {
        snmp_free_pdu(item->pdu);
        free(item);
        return;
    }
    q->callback_num = num;
    q->item = item;
    while (*pp) pp = &(*pp)->next;
    *pp = q;
}

static netsnmp_callback_pass *ns_cb_pop(int num)
{
    struct ns_cb_queue **pp, *q;
    for (pp = &ns_cb_queue_head; *pp; pp = &(*pp)->next)
        if ((*pp)->callback_num == num) {
            netsnmp_callback_pass *it;
            q = *pp;
            *pp = q->next;
            it = q->item;
            free(q);
            return it;
        }
    return NULL;
}

static netsnmp_transport *ns_cb_find(int num)
{
    netsnmp_transport_list *l;
    for (l = ns_cb_trlist; l; l = l->next) {
        netsnmp_callback_info *i = (netsnmp_callback_info *)l->transport->data;
        if (i && i->callback_num == num) return l->transport;
    }
    return NULL;
}

static char *ns_cb_fmtaddr(netsnmp_transport *t, void *data, int len)
{
    char buf[64];
    netsnmp_callback_info *i = t ? (netsnmp_callback_info *)t->data : NULL;
    (void)data;
    (void)len;
    if (!i) return mos_ns13_strdup("callback: unknown");
    snprintf(buf, sizeof(buf), "callback: %d on fd %d", i->callback_num, i->pipefds[0]);
    return mos_ns13_strdup(buf);
}

static int ns_cb_recv(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    netsnmp_callback_info *mine = (netsnmp_callback_info *)t->data;
    netsnmp_callback_pass *cp;
    char c;
    int rc;
    (void)buf;
    (void)size;
    do {
        rc = (int)read(mine->pipefds[0], &c, 1);
    } while (rc < 0 && errno == EINTR);
    if (rc <= 0) return -1;
    cp = ns_cb_pop(mine->callback_num);
    if (!cp) return 0;
    /* o PDU chega pronto: o gancho create_pdu o devolve sem parse */
    if (cp->pdu) {
        int *ret = (int *)malloc(sizeof(int));
        free(cp->pdu->transport_data);
        cp->pdu->transport_data = ret;
        cp->pdu->transport_data_length = ret ? (int)sizeof(int) : 0;
        if (ret) *ret = cp->return_transport_num;
    }
    if (opaque) *opaque = cp->pdu;
    else snmp_free_pdu(cp->pdu);
    if (olength) *olength = 0;
    free(cp);
    return 1;
}

static int ns_cb_send(netsnmp_transport *t, void *buf, int size, void **opaque, int *olength)
{
    netsnmp_callback_info *mine = (netsnmp_callback_info *)t->data, *other_info;
    netsnmp_callback_pass *cp;
    netsnmp_transport *other;
    netsnmp_pdu *pdu;
    int target;
    if ((size_t)size != sizeof(netsnmp_pdu *)) return -1;
    memcpy(&pdu, buf, sizeof(pdu));
    if (!pdu) return -1;
    if (mine->linkedto) {
        target = mine->linkedto;
    } else {
        /* o servidor responde para o transporte que mandou o pedido */
        if (!opaque || !*opaque || !olength || *olength != (int)sizeof(int)) return -1;
        target = *(int *)*opaque;
    }
    other = ns_cb_find(target);
    if (!other) return -1;
    other_info = (netsnmp_callback_info *)other->data;
    cp = (netsnmp_callback_pass *)calloc(1, sizeof(*cp));
    if (!cp) return -1;
    cp->pdu = snmp_clone_pdu(pdu);
    if (!cp->pdu) {
        free(cp);
        return -1;
    }
    free(cp->pdu->transport_data);
    cp->pdu->transport_data = NULL;
    cp->pdu->transport_data_length = 0;
    cp->pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
    cp->return_transport_num = mine->callback_num;
    ns_cb_push(other_info->callback_num, cp);
    while (write(other_info->pipefds[1], " ", 1) < 0 && errno == EINTR)
        ;
    return size;
}

static int ns_cb_close(netsnmp_transport *t)
{
    netsnmp_callback_info *mine = (netsnmp_callback_info *)t->data;
    netsnmp_callback_pass *cp;
    if (!mine) return 0;
    while ((cp = ns_cb_pop(mine->callback_num)) != NULL) {
        snmp_free_pdu(cp->pdu);
        free(cp);
    }
    if (mine->pipefds[0] >= 0) close(mine->pipefds[0]);
    if (mine->pipefds[1] >= 0) close(mine->pipefds[1]);
    mine->pipefds[0] = mine->pipefds[1] = -1;
    t->sock = -1;
    netsnmp_transport_remove_from_list(&ns_cb_trlist, t);
    return 0;
}

static int ns_cb_accept(netsnmp_transport *t)
{
    (void)t;
    return 0;
}

netsnmp_transport *netsnmp_callback_transport(int to)
{
    netsnmp_transport *t = (netsnmp_transport *)calloc(1, sizeof(*t));
    netsnmp_callback_info *mine;
    if (!t) return NULL;
    mine = (netsnmp_callback_info *)calloc(1, sizeof(*mine));
    if (!mine) {
        free(t);
        return NULL;
    }
    t->domain = ns_callback_domain;
    t->domain_length = sizeof(ns_callback_domain) / sizeof(oid);
    mine->linkedto = to;
    mine->callback_num = ++ns_cb_count;
    if (pipe(mine->pipefds) != 0) {
        free(mine);
        free(t);
        return NULL;
    }
    t->data = mine;
    t->data_length = sizeof(*mine);
    t->sock = mine->pipefds[0];
    t->msgMaxSize = 0x7fffffff;
    t->f_recv = ns_cb_recv;
    t->f_send = ns_cb_send;
    t->f_close = ns_cb_close;
    t->f_accept = ns_cb_accept;
    t->f_fmtaddr = ns_cb_fmtaddr;
    netsnmp_transport_add_to_list(&ns_cb_trlist, t);
    return t;
}

int netsnmp_callback_hook_parse(netsnmp_session *sp, netsnmp_pdu *pdu, u_char *packetptr, size_t len)
{
    (void)sp;
    (void)packetptr;
    (void)len;
    if (pdu->command == SNMP_MSG_RESPONSE || pdu->command == SNMP_MSG_REPORT) pdu->flags |= UCD_MSG_FLAG_RESPONSE_PDU;
    else pdu->flags &= ~UCD_MSG_FLAG_RESPONSE_PDU;
    return SNMP_ERR_NOERROR;
}

int netsnmp_callback_hook_build(netsnmp_session *sp, netsnmp_pdu *pdu, u_char *ptk, size_t *len)
{
    (void)sp;
    /* o "pacote" é o próprio ponteiro do PDU: o send o copia para a fila do outro lado */
    if (!len || *len < sizeof(netsnmp_pdu *)) return -1;
    memcpy(ptk, &pdu, sizeof(pdu));
    *len = sizeof(netsnmp_pdu *);
    if (pdu->command == SNMP_MSG_GET || pdu->command == SNMP_MSG_GETNEXT || pdu->command == SNMP_MSG_GETBULK || pdu->command == SNMP_MSG_SET ||
        pdu->command == SNMP_MSG_INFORM)
        pdu->flags |= UCD_MSG_FLAG_EXPECT_RESPONSE;
    else
        pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
    return 1;
}

int netsnmp_callback_check_packet(u_char *pkt, size_t len)
{
    (void)pkt;
    return (int)len;
}

netsnmp_pdu *netsnmp_callback_create_pdu(netsnmp_transport *transport, void *opaque, size_t olength)
{
    netsnmp_pdu *pdu = (netsnmp_pdu *)opaque;
    (void)olength;
    if (pdu && transport) {
        pdu->tDomain = transport->domain;
        pdu->tDomainLen = (size_t)transport->domain_length;
    }
    return pdu;
}

netsnmp_session *netsnmp_callback_open(int attach_to, int (*return_func)(int op, netsnmp_session *session, int reqid, netsnmp_pdu *pdu, void *magic),
                                       int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                                       int (*fpost_parse)(netsnmp_session *, netsnmp_pdu *, int))
{
    netsnmp_session sess, *ss;
    netsnmp_transport *t = netsnmp_callback_transport(attach_to);
    if (!t) return NULL;
    snmp_sess_init(&sess);
    sess.callback = return_func;
    sess.isAuthoritative = attach_to ? SNMP_SESS_NONAUTHORITATIVE : SNMP_SESS_AUTHORITATIVE;
    sess.remote_port = 0;
    sess.retries = 0;
    sess.timeout = 30000000;
    sess.version = SNMP_VERSION_2c;
    t->flags |= NETSNMP_TRANSPORT_FLAG_OPENED;
    ss = snmp_add_full(&sess, t, fpre_parse, netsnmp_callback_hook_parse, fpost_parse, netsnmp_callback_hook_build, NULL,
                       netsnmp_callback_check_packet, netsnmp_callback_create_pdu);
    if (ss) ss->local_port = (u_short)((netsnmp_callback_info *)t->data)->callback_num;
    return ss;
}

void netsnmp_clear_callback_list(void)
{
    while (ns_cb_trlist) {
        netsnmp_transport *t = ns_cb_trlist->transport;
        netsnmp_transport_list *n = ns_cb_trlist->next;
        free(ns_cb_trlist);
        ns_cb_trlist = n;
        if (t) {
            netsnmp_callback_info *mine = (netsnmp_callback_info *)t->data;
            if (mine) {
                if (mine->pipefds[0] >= 0) close(mine->pipefds[0]);
                if (mine->pipefds[1] >= 0) close(mine->pipefds[1]);
            }
            netsnmp_transport_free(t);
        }
    }
    while (ns_cb_queue_head) {
        struct ns_cb_queue *q = ns_cb_queue_head;
        ns_cb_queue_head = q->next;
        snmp_free_pdu(q->item->pdu);
        free(q->item);
        free(q);
    }
}
