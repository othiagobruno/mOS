/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): endereços (apr_sockaddr_*), resolução de nomes, apr_parse_addr_port,
 * apr_gethostname, apr_getservbyname e sub-redes (apr_ipsubnet_*). Código original do mOS escrito a partir de
 * apr_network_io.h, sobre o getaddrinfo/getnameinfo do libSystem.
 */
#include "apr_onda12_e.h"

unsigned short mos_apr12e_hs(unsigned short v) { return (unsigned short)((v >> 8) | (v << 8)); }
static unsigned hl(unsigned v) { return __builtin_bswap32(v); }

static int v4mapeado(const struct in6_addr *a) {
    const unsigned char *b = a->s6_addr;
    for (int i = 0; i < 10; i++) if (b[i]) return 0;
    return b[10] == 0xff && b[11] == 0xff;
}

void mos_apr12e_sa_vars(apr_sockaddr_t *sa, int family, apr_port_t port) {
    sa->family = family;
    sa->port = port;
    if (family == AF_INET) {
        sa->sa.sin.sin_family = AF_INET;
        sa->sa.sin.sin_len = sizeof(struct sockaddr_in);
        sa->sa.sin.sin_port = mos_apr12e_hs(port);
        sa->salen = sizeof(struct sockaddr_in);
        sa->addr_str_len = 16;
        sa->ipaddr_ptr = &sa->sa.sin.sin_addr;
        sa->ipaddr_len = sizeof(struct in_addr);
    } else if (family == AF_INET6) {
        sa->sa.sin6.sin6_family = AF_INET6;
        sa->sa.sin6.sin6_len = sizeof(struct sockaddr_in6);
        sa->sa.sin6.sin6_port = mos_apr12e_hs(port);
        sa->salen = sizeof(struct sockaddr_in6);
        sa->addr_str_len = 46;
        sa->ipaddr_ptr = &sa->sa.sin6.sin6_addr;
        sa->ipaddr_len = sizeof(struct in6_addr);
    } else if (family == AF_UNIX) {
        sa->sa.unx.sun_family = AF_UNIX;
        sa->salen = sizeof(struct sockaddr_un);
        sa->addr_str_len = sizeof sa->sa.unx.sun_path;
        sa->ipaddr_ptr = sa->sa.unx.sun_path;
        sa->ipaddr_len = sa->addr_str_len;
    }
}

static apr_status_t erro_gai(int e) {
    if (e == EAI_SYSTEM) return mos_apr12e_erro();
    return APR_OS_START_EAIERR + e;
}

static apr_status_t resolve(apr_sockaddr_t **sa, const char *hostname, int family, apr_port_t port, apr_pool_t *p) {
    struct addrinfo dicas, *res, *ai;
    memset(&dicas, 0, sizeof dicas);
    dicas.ai_family = family;
    dicas.ai_socktype = SOCK_STREAM;                      /* um resultado por endereço */
    if (!hostname) dicas.ai_flags |= AI_PASSIVE;
    else if (family == AF_UNSPEC) dicas.ai_flags |= AI_ADDRCONFIG;
    /* sem nome, o getaddrinfo exige um serviço: "0" dá o endereço curinga; a porta entra depois */
    const char *serv = 0;
    if (!hostname) { serv = "0"; dicas.ai_flags |= AI_NUMERICSERV; }
    int e = getaddrinfo(hostname, serv, &dicas, &res);
    if (e == EAI_BADFLAGS && (dicas.ai_flags & AI_ADDRCONFIG)) {
        dicas.ai_flags &= ~AI_ADDRCONFIG;
        e = getaddrinfo(hostname, serv, &dicas, &res);
    }
    if (e) return erro_gai(e);
    apr_sockaddr_t *prim = 0, *ult = 0;
    for (ai = res; ai; ai = ai->ai_next) {
        if (!ai->ai_addr || (ai->ai_family != AF_INET && ai->ai_family != AF_INET6)) continue;
        apr_sockaddr_t *n = apr_pcalloc(p, sizeof *n);
        n->pool = p;
        memcpy(&n->sa, ai->ai_addr, ai->ai_addrlen);
        mos_apr12e_sa_vars(n, ai->ai_family, port);
        if (hostname) n->hostname = apr_pstrdup(p, hostname);
        if (ult) ult->next = n; else prim = n;
        ult = n;
    }
    freeaddrinfo(res);
    if (!prim) return APR_EGENERAL;
    *sa = prim;
    return APR_SUCCESS;
}

apr_status_t apr_sockaddr_info_get(apr_sockaddr_t **sa, const char *hostname, apr_int32_t family, apr_port_t port,
                                   apr_int32_t flags, apr_pool_t *p) {
    *sa = 0;
    if ((flags & APR_IPV4_ADDR_OK) && (flags & APR_IPV6_ADDR_OK)) return APR_EINVAL;
    if ((flags & (APR_IPV4_ADDR_OK | APR_IPV6_ADDR_OK)) && family != APR_UNSPEC) return APR_EINVAL;
    if (family == APR_UNIX) {
        if (!hostname || strlen(hostname) >= sizeof(((struct sockaddr_un *)0)->sun_path)) return APR_EINVAL;
        apr_sockaddr_t *n = apr_pcalloc(p, sizeof *n);
        n->pool = p;
        mos_apr12e_sa_vars(n, AF_UNIX, 0);
        memcpy(n->sa.unx.sun_path, hostname, strlen(hostname) + 1);
        n->sa.unx.sun_len = (unsigned char)(2 + strlen(hostname) + 1);
        n->hostname = apr_pstrdup(p, hostname);
        *sa = n;
        return APR_SUCCESS;
    }
    if (family != APR_UNSPEC && family != APR_INET && family != APR_INET6) return APR_EAFNOSUPPORT;
    if (family == APR_UNSPEC && (flags & (APR_IPV4_ADDR_OK | APR_IPV6_ADDR_OK))) {
        /* tenta primeiro a família preferida; sem resultado, cai para as duas */
        apr_status_t rv = resolve(sa, hostname, (flags & APR_IPV4_ADDR_OK) ? AF_INET : AF_INET6, port, p);
        if (rv == APR_SUCCESS) return rv;
    }
    return resolve(sa, hostname, family, port, p);
}

apr_status_t apr_sockaddr_info_copy(apr_sockaddr_t **dst, const apr_sockaddr_t *src, apr_pool_t *p) {
    apr_sockaddr_t *prim = 0, *ult = 0;
    for (const apr_sockaddr_t *s = src; s; s = s->next) {
        apr_sockaddr_t *n = apr_pmemdup(p, s, sizeof *n);
        n->pool = p;
        n->next = 0;
        if (s->hostname) n->hostname = apr_pstrdup(p, s->hostname);
        if (s->servname) n->servname = apr_pstrdup(p, s->servname);
        /* o ponteiro do endereço aponta para dentro da própria estrutura */
        mos_apr12e_sa_vars(n, s->family, s->port);
        if (ult) ult->next = n; else prim = n;
        ult = n;
    }
    *dst = prim;
    return APR_SUCCESS;
}

apr_status_t apr_sockaddr_ip_getbuf(char *buf, apr_size_t buflen, apr_sockaddr_t *sa) {
    if (sa->family == AF_UNIX) {
        size_t n = strlen(sa->sa.unx.sun_path);
        if (n + 1 > buflen) return APR_ENOSPC;
        memcpy(buf, sa->sa.unx.sun_path, n + 1);
        return APR_SUCCESS;
    }
    char tmp[64 + 16];
    if (!inet_ntop(sa->family, sa->ipaddr_ptr, tmp, sizeof tmp)) return mos_apr12e_erro();
    char *t = tmp;
    if (sa->family == AF_INET6 && v4mapeado(&sa->sa.sin6.sin6_addr) && !strncmp(t, "::ffff:", 7)) t += 7;
    else if (sa->family == AF_INET6 && sa->sa.sin6.sin6_scope_id) {
        char nome[16 + 1];
        size_t l = strlen(t);
        if (if_indextoname(sa->sa.sin6.sin6_scope_id, nome)) snprintf(t + l, sizeof tmp - l, "%%%s", nome);
        else snprintf(t + l, sizeof tmp - l, "%%%u", sa->sa.sin6.sin6_scope_id);
    }
    size_t n = strlen(t);
    if (n + 1 > buflen) return APR_ENOSPC;
    memcpy(buf, t, n + 1);
    return APR_SUCCESS;
}
apr_status_t apr_sockaddr_ip_get(char **addr, apr_sockaddr_t *sa) {
    char b[128 + 2];
    apr_status_t rv = apr_sockaddr_ip_getbuf(b, sizeof b, sa);
    if (rv != APR_SUCCESS) return rv;
    *addr = apr_pstrdup(sa->pool, b);
    return APR_SUCCESS;
}

/* endereço IPv4 de um sockaddr (direto ou mapeado em IPv6); 0 se não houver */
static int pega_v4(const apr_sockaddr_t *a, unsigned *v4) {
    if (a->family == AF_INET) { *v4 = a->sa.sin.sin_addr.s_addr; return 1; }
    if (a->family == AF_INET6 && v4mapeado(&a->sa.sin6.sin6_addr)) {
        memcpy(v4, a->sa.sin6.sin6_addr.s6_addr + 12, 4);
        return 1;
    }
    return 0;
}
int apr_sockaddr_equal(const apr_sockaddr_t *a, const apr_sockaddr_t *b) {
    if (a->family == b->family && a->ipaddr_len == b->ipaddr_len)
        return !memcmp(a->ipaddr_ptr, b->ipaddr_ptr, (size_t)a->ipaddr_len);
    unsigned x, y;
    if (pega_v4(a, &x) && pega_v4(b, &y)) return x == y;
    return 0;
}
int apr_sockaddr_is_wildcard(const apr_sockaddr_t *a) {
    unsigned v4;
    if (pega_v4(a, &v4)) return v4 == 0;
    if (a->family == AF_INET6) {
        static const unsigned char zero[16];
        return !memcmp(a->sa.sin6.sin6_addr.s6_addr, zero, 16);
    }
    return 0;
}

static int link_local6(const struct in6_addr *a) {
    const unsigned char *b = a->s6_addr;
    if (b[0] == 0xfe && (b[1] & 0xc0) == 0x80) return 1;                 /* fe80::/10 */
    if (b[0] == 0xff && (b[1] & 0x0f) == 0x02) return 1;                 /* ff02::/16, multicast de enlace */
    return 0;
}
apr_status_t apr_sockaddr_zone_set(apr_sockaddr_t *sa, const char *zone_id) {
    if (sa->family != APR_INET6 || !link_local6(&sa->sa.sin6.sin6_addr)) return APR_EBADIP;
    char *fim;
    unsigned long id = strtoul(zone_id, &fim, 10);
    if (*zone_id && !*fim) {
        sa->sa.sin6.sin6_scope_id = (unsigned)id;
        return APR_SUCCESS;
    }
    unsigned i = if_nametoindex(zone_id);
    if (!i) return *__error() ? mos_apr12e_erro() : APR_EGENERAL;
    sa->sa.sin6.sin6_scope_id = i;
    return APR_SUCCESS;
}
apr_status_t apr_sockaddr_zone_get(const apr_sockaddr_t *sa, const char **name, apr_uint32_t *id, apr_pool_t *p) {
    if (sa->family != APR_INET6 || !sa->sa.sin6.sin6_scope_id) return APR_EBADIP;
    if (name) {
        char b[16 + 1];
        if (!if_indextoname(sa->sa.sin6.sin6_scope_id, b)) return *__error() ? mos_apr12e_erro() : APR_EGENERAL;
        *name = apr_pstrdup(p, b);
    }
    if (id) *id = sa->sa.sin6.sin6_scope_id;
    return APR_SUCCESS;
}

apr_status_t apr_getnameinfo(char **hostname, apr_sockaddr_t *sa, apr_int32_t flags) {
    char h[1025];
    int e;
    *hostname = 0;
    if (sa->family == AF_INET6 && v4mapeado(&sa->sa.sin6.sin6_addr)) {
        /* resolve o IPv4 por trás do mapeado, como o APR */
        struct sockaddr_in s4;
        memset(&s4, 0, sizeof s4);
        s4.sin_len = sizeof s4;
        s4.sin_family = AF_INET;
        s4.sin_port = sa->sa.sin6.sin6_port;
        memcpy(&s4.sin_addr, sa->sa.sin6.sin6_addr.s6_addr + 12, 4);
        e = getnameinfo((struct sockaddr *)&s4, sizeof s4, h, sizeof h, 0, 0, flags | NI_NAMEREQD);
    } else {
        e = getnameinfo((struct sockaddr *)&sa->sa, sa->salen, h, sizeof h, 0, 0, flags | NI_NAMEREQD);
    }
    if (e) return erro_gai(e);
    *hostname = sa->hostname = apr_pstrdup(sa->pool, h);
    return APR_SUCCESS;
}

apr_status_t apr_getservbyname(apr_sockaddr_t *sa, const char *servname) {
    if (!servname) return APR_EINVAL;
    struct servent *se = getservbyname(servname, 0);
    if (!se) return APR_ENOENT;
    sa->servname = apr_pstrdup(sa->pool, servname);
    apr_port_t port = mos_apr12e_hs((unsigned short)se->s_port);
    sa->port = port;
    if (sa->family == AF_INET) sa->sa.sin.sin_port = (unsigned short)se->s_port;
    else if (sa->family == AF_INET6) sa->sa.sin6.sin6_port = (unsigned short)se->s_port;
    return APR_SUCCESS;
}

apr_status_t apr_gethostname(char *buf, int len, apr_pool_t *cont) {
    (void)cont;
    if (len <= 0) return APR_EINVAL;
    if (gethostname(buf, (size_t)len) != 0) { buf[0] = 0; return mos_apr12e_erro(); }
    if (!memchr(buf, 0, (size_t)len)) { buf[len - 1] = 0; return APR_ENAMETOOLONG; }
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- apr_parse_addr_port */
static int so_digitos(const char *s, size_t n) {
    if (!n) return 0;
    for (size_t i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}
static apr_status_t le_porta(const char *s, size_t n, apr_port_t *port) {
    if (!so_digitos(s, n) || n > 5) return APR_EINVAL;
    long v = 0;
    for (size_t i = 0; i < n; i++) v = v * 10 + (s[i] - '0');
    if (v < 1 || v > 65535) return APR_EINVAL;
    *port = (apr_port_t)v;
    return APR_SUCCESS;
}
apr_status_t apr_parse_addr_port(char **addr, char **scope_id, apr_port_t *port, const char *str, apr_pool_t *p) {
    *addr = 0;
    *scope_id = 0;
    *port = 0;
    size_t n = strlen(str);
    if (!n) return APR_EINVAL;
    if (so_digitos(str, n)) return le_porta(str, n, port);            /* só a porta */
    size_t addrlen = n;
    if (str[0] == '[') {
        const char *fecha = strchr(str, ']');
        if (!fecha) return APR_EINVAL;
        if (fecha[1]) {
            if (fecha[1] != ':') return APR_EINVAL;
            apr_status_t rv = le_porta(fecha + 2, strlen(fecha + 2), port);
            if (rv != APR_SUCCESS) return rv;
        }
        size_t dentro = (size_t)(fecha - str - 1);
        char *v6 = apr_pstrmemdup(p, str + 1, dentro);
        char *pc = strchr(v6, '%');
        if (pc) {
            if (!pc[1]) { *port = 0; return APR_EINVAL; }
            *scope_id = apr_pstrdup(p, pc + 1);
            *pc = 0;
        }
        struct in6_addr t;
        if (inet_pton(AF_INET6, v6, &t) != 1) { *port = 0; *scope_id = 0; return APR_EINVAL; }
        *addr = v6;
        return APR_SUCCESS;
    }
    const char *dp = strrchr(str, ':');
    if (dp && memchr(str, ':', (size_t)(dp - str))) {
        /* dois ou mais ':' sem colchetes: IPv6 literal, sem porta */
        char *v6 = apr_pstrdup(p, str);
        char *pc = strchr(v6, '%');
        if (pc) { if (!pc[1]) return APR_EINVAL; *scope_id = apr_pstrdup(p, pc + 1); *pc = 0; }
        struct in6_addr t;
        if (inet_pton(AF_INET6, v6, &t) != 1) { *scope_id = 0; return APR_EINVAL; }
        *addr = v6;
        return APR_SUCCESS;
    }
    if (dp) {
        apr_status_t rv = le_porta(dp + 1, strlen(dp + 1), port);
        if (rv != APR_SUCCESS) return rv;
        addrlen = (size_t)(dp - str);
        if (!addrlen) { *port = 0; return APR_EINVAL; }
    }
    *addr = apr_pstrmemdup(p, str, addrlen);
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- sub-redes */
struct apr_ipsubnet_t { int family; unsigned sub[4], mask[4]; };

static int parece_ip(const char *s) {
    if (strchr(s, ':')) return 1;                                     /* IPv6 */
    if (!*s) return 0;
    for (; *s; s++) if (!((*s >= '0' && *s <= '9') || *s == '.')) return 0;
    return 1;
}
static void mascara_bits(apr_ipsubnet_t *ip, long bits) {
    for (int i = 0; i < 4; i++) {
        long b = bits - 32 * i;
        unsigned m = b >= 32 ? 0xffffffffu : b <= 0 ? 0 : (0xffffffffu << (32 - b));
        ip->mask[i] = hl(m);
    }
}
apr_status_t apr_ipsubnet_create(apr_ipsubnet_t **ipsub, const char *ipstr, const char *mask_or_numbits, apr_pool_t *p) {
    if (!parece_ip(ipstr)) return APR_EINVAL;                         /* nome de máquina: quem chama resolve */
    apr_ipsubnet_t *ip = apr_pcalloc(p, sizeof *ip);
    if (strchr(ipstr, ':')) {
        struct in6_addr a;
        if (inet_pton(AF_INET6, ipstr, &a) != 1) return APR_EBADIP;
        ip->family = AF_INET6;
        memcpy(ip->sub, a.s6_addr, 16);
        mascara_bits(ip, 128);
        if (v4mapeado(&a)) {
            /* mapeado: vale como IPv4 */
            ip->family = AF_INET;
            ip->sub[0] = ip->sub[3];
            ip->sub[1] = ip->sub[2] = ip->sub[3] = 0;
            mascara_bits(ip, 32);
        }
    } else {
        /* IPv4 completo ou parcial ("10", "10.1.", "192.168.0") */
        unsigned oct[4] = {0, 0, 0, 0};
        int n = 0;
        const char *s = ipstr;
        while (*s) {
            if (n == 4) return APR_EBADIP;
            if (*s < '0' || *s > '9') return APR_EBADIP;
            unsigned v = 0;
            int d = 0;
            while (*s >= '0' && *s <= '9') { v = v * 10 + (unsigned)(*s - '0'); s++; if (++d > 3) return APR_EBADIP; }
            if (v > 255) return APR_EBADIP;
            oct[n++] = v;
            if (*s == '.') s++;
            else if (*s) return APR_EBADIP;
        }
        if (!n) return APR_EBADIP;
        ip->family = AF_INET;
        ip->sub[0] = hl((oct[0] << 24) | (oct[1] << 16) | (oct[2] << 8) | oct[3]);
        mascara_bits(ip, 8L * n);
    }
    if (mask_or_numbits) {
        char *fim;
        long bits = strtol(mask_or_numbits, &fim, 10);
        long max = ip->family == AF_INET ? 32 : 128;
        if (*mask_or_numbits && !*fim) {
            if (bits < 0 || bits > max) return APR_EBADMASK;
            mascara_bits(ip, bits);
        } else if (ip->family == AF_INET) {
            struct in_addr m;
            if (inet_pton(AF_INET, mask_or_numbits, &m) != 1) return APR_EBADMASK;
            unsigned h = hl(m.s_addr);
            unsigned inv = ~h;
            if (inv & (inv + 1)) return APR_EBADMASK;          /* uns contíguos à esquerda */
            ip->mask[0] = m.s_addr;
        } else {
            return APR_EBADMASK;
        }
    }
    for (int i = 0; i < 4; i++) ip->sub[i] &= ip->mask[i];
    *ipsub = ip;
    return APR_SUCCESS;
}
int apr_ipsubnet_test(apr_ipsubnet_t *ip, apr_sockaddr_t *sa) {
    if (ip->family == AF_INET) {
        unsigned v4;
        if (!pega_v4(sa, &v4)) return 0;
        return (v4 & ip->mask[0]) == ip->sub[0];
    }
    if (sa->family != AF_INET6) return 0;
    unsigned a[4];
    memcpy(a, sa->sa.sin6.sin6_addr.s6_addr, 16);
    for (int i = 0; i < 4; i++) if ((a[i] & ip->mask[i]) != ip->sub[i]) return 0;
    return 1;
}
