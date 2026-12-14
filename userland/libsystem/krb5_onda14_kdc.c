/*
 * mOS libSystem — Kerberos.framework, onda 14, parte 3: a conversa com o KDC. Localiza os KDCs do reino ([realms]
 * kdc do profile, senão o SRV _kerberos._udp/_tcp do DNS), manda AS-REQ/TGS-REQ por UDP (TCP quando a mensagem é
 * grande ou o KDC responde RESPONSE_TOO_BIG), faz a pré-autenticação PA-ENC-TIMESTAMP com o sal do ETYPE-INFO2 e
 * confere a resposta (nonce, principais, folga do relógio). Em cima disso: get_in_tkt*, get_init_creds_keytab,
 * get_credentials (o cache primeiro), renew/validate, verify_init_creds, fwd_tgt_creds e o kpasswd (RFC 3244).
 * Reino vazio dá KRB5_REALM_CANT_RESOLVE; reino sem KDC conhecido ou com KDCs que não respondem, KRB5_KDC_UNREACH
 * (medido no macOS); se nem o socket abre, o errno.
 */
#include "krb5_onda14.h"

#define KDC_OPT_FORWARDABLE 0x40000000u
#define KDC_OPT_FORWARDED 0x20000000u
#define KDC_OPT_PROXIABLE 0x10000000u
#define KDC_OPT_ALLOW_POSTDATE 0x04000000u
#define KDC_OPT_POSTDATED 0x02000000u
#define KDC_OPT_RENEWABLE 0x00800000u
#define KDC_OPT_CANONICALIZE 0x00010000u
#define KDC_OPT_RENEWABLE_OK 0x00000010u
#define KDC_OPT_ENC_TKT_IN_SKEY 0x00000008u
#define KDC_OPT_RENEW 0x00000002u
#define KDC_OPT_VALIDATE 0x00000001u
#define TKT_FLG_FORWARDABLE 0x40000000u
#define TKT_FLG_PROXIABLE 0x10000000u
#define TKT_FLG_MAY_POSTDATE 0x04000000u
#define TKT_FLG_RENEWABLE 0x00800000u
#define TKT_FLG_INVALID 0x01000000u
#define KRB5_GC_USER_USER 1
#define KRB5_GC_CACHED 2
#define KRB5_GC_NO_STORE 8
#define KRB5_TC_MATCH_TIMES 0x1
#define KRB5_TC_MATCH_IS_SKEY 0x2
#define KRB5_TC_MATCH_2ND_TKT 0x80
#define KRB5_TC_MATCH_KTYPE 0x100
#define KRB5_TC_SUPPORTED_KTYPES 0x200
#define KRB5_TC_MATCH_SRV_NAMEONLY 0x40
#define KRB5_CHPW_FAIL_ (-1765328150)
#define KRB5_CHPW_PWDNULL_ (-1765328151)
#define KRB5_TKT_NOT_FORWARDABLE_ (-1765328163)
#define KRB5_FWD_BAD_PRINCIPAL_ (-1765328162)
#define KRB5_NO_TKT_SUPPLIED_ (-1765328241)
#define KRB5_KPASSWD_MALFORMED 1
#define KRB5KDC_ERR_BADOPTION_ K5E(13)
#define ERRNO (*__error())

/* rede: as structs do macOS */
typedef struct k5o_ai { int flags, family, socktype, protocol; u32 addrlen; char *canonname; void *addr; struct k5o_ai *next; } k5o_ai;
typedef struct { int fd; short events, revents; } k5o_pollfd;
int getaddrinfo(const char *, const char *, const k5o_ai *, k5o_ai **);
void freeaddrinfo(k5o_ai *);
int socket(int, int, int);
int connect(int, const void *, u32);
ssize_t send(int, const void *, size_t, int);
ssize_t recv(int, void *, size_t, int);
int poll(k5o_pollfd *, unsigned, int);
int fcntl(int, int, ...);
int getsockopt(int, int, int, void *, u32 *);
int getsockname(int, void *, u32 *);
int close(int);
int gethostname(char *, size_t);
int res_query(const char *, int, int, u8 *, int);
char *strrchr(const char *, int);
int atoi(const char *);
int dn_expand(const u8 *, const u8 *, const u8 *, char *, int);
krb5_error_code krb5_get_permitted_enctypes(krb5_context, krb5_enctype **);
void krb5_set_error_message(krb5_context, krb5_error_code, const char *, ...);
krb5_error_code krb5_cc_new_unique(krb5_context, const char *, const char *, krb5_ccache *);
krb5_error_code krb5_mk_req_extended(krb5_context, krb5_auth_context *, krb5_flags, krb5_data *, krb5_creds *, krb5_data *);
krb5_error_code krb5_rd_req(krb5_context, krb5_auth_context *, const krb5_data *, krb5_const_principal, krb5_keytab, krb5_flags *, krb5_ticket **);
krb5_error_code krb5_rd_rep(krb5_context, krb5_auth_context, const krb5_data *, krb5_ap_rep_enc_part **);
krb5_error_code krb5_mk_priv(krb5_context, krb5_auth_context, const krb5_data *, krb5_data *, krb5_replay_data *);
krb5_error_code krb5_rd_priv(krb5_context, krb5_auth_context, const krb5_data *, krb5_data *, krb5_replay_data *);
krb5_error_code krb5_rd_error(krb5_context, const krb5_data *, krb5_error **);
krb5_error_code krb5_mk_1cred(krb5_context, krb5_auth_context, krb5_creds *, krb5_data **, krb5_replay_data *);
krb5_error_code krb5_auth_con_setaddrs(krb5_context, krb5_auth_context, krb5_address *, krb5_address *);
krb5_error_code krb5_auth_con_setflags(krb5_context, krb5_auth_context, krb5_int32);
krb5_error_code krb5_read_password(krb5_context, const char *, const char *, char *, unsigned int *);

/* ===================================================================================================== prompt types */
/* o krb5_get_prompt_types só vale dentro de um prompter chamado pelo próprio krb5: fora dele, NULL (medido no macOS) */
static struct { krb5_context c; krb5_int32 *t; } g_pt[16];
static volatile int g_pt_lock;
void k5o_set_prompt_types(krb5_context c, krb5_int32 *types) {
    while (__atomic_exchange_n(&g_pt_lock, 1, __ATOMIC_ACQUIRE)) {}
    int free_i = -1, done = 0;
    for (int i = 0; i < 16; i++) {
        if (g_pt[i].c == c) { g_pt[i].t = types; if (!types) g_pt[i].c = 0; done = 1; break; }
        if (!g_pt[i].c && free_i < 0) free_i = i;
    }
    if (!done && types && free_i >= 0) { g_pt[free_i].c = c; g_pt[free_i].t = types; }
    __atomic_store_n(&g_pt_lock, 0, __ATOMIC_RELEASE);
}
krb5_int32 *krb5_get_prompt_types(krb5_context c) {
    krb5_int32 *r = 0;
    while (__atomic_exchange_n(&g_pt_lock, 1, __ATOMIC_ACQUIRE)) {}
    for (int i = 0; i < 16; i++) if (c && g_pt[i].c == c) { r = g_pt[i].t; break; }
    __atomic_store_n(&g_pt_lock, 0, __ATOMIC_RELEASE);
    return r;
}

/* ===================================================================================================== profile */
static krb5_deltat prof_deltat(krb5_context c, const char *name, krb5_deltat dflt) {
    char *v = 0;
    krb5_deltat d = dflt;
    if (c && c->profile) profile_get_string(c->profile, "libdefaults", name, 0, 0, &v);
    if (v) { krb5_deltat x; if (!krb5_string_to_deltat(v, &x)) d = x; profile_release_string(v); }
    return d;
}
static int prof_bool(krb5_context c, const char *name, int dflt) {
    int v = dflt;
    if (c && c->profile) profile_get_boolean(c->profile, "libdefaults", name, 0, dflt, &v);
    return v;
}
static krb5_deltat clockskew(krb5_context c) { return prof_deltat(c, "clockskew", 300); }

/* ===================================================================================================== localizar KDCs */
typedef struct { char host[256]; char port[8]; int tcp_only; } k5o_srv;
static int add_hostport(k5o_srv *v, int n, int max, const char *s, const char *dport) {
    if (n >= max) return n;
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) return n;
    k5o_srv *e = &v[n];
    memset(e, 0, sizeof *e);
    const char *pe = 0, *he;
    if (*s == '[') {                                                    /* [v6]:porta */
        const char *r = strchr(s, ']');
        if (!r) return n;
        size_t l = (size_t)(r - s - 1);
        if (l >= sizeof e->host) return n;
        memcpy(e->host, s + 1, l);
        if (r[1] == ':') pe = r + 2;
    } else {
        const char *colon = strchr(s, ':');
        if (colon && strchr(colon + 1, ':')) colon = 0;                 /* v6 sem colchetes */
        he = colon ? colon : s + strlen(s);
        while (he > s && (he[-1] == ' ' || he[-1] == '\t')) he--;
        size_t l = (size_t)(he - s);
        if (!l || l >= sizeof e->host) return n;
        memcpy(e->host, s, l);
        if (colon) pe = colon + 1;
    }
    snprintf(e->port, sizeof e->port, "%s", pe && *pe ? pe : dport);
    return n + 1;
}
/* SRV do DNS: prioridade crescente */
static int dns_srv(const char *svc, const char *realm, k5o_srv *v, int n, int max, int tcp) {
    char q[512];
    snprintf(q, sizeof q, "%s.%s.%s", svc, tcp ? "_tcp" : "_udp", realm);
    u8 ans[4096];
    int len = res_query(q, 1, 33, ans, sizeof ans);
    if (len < 12) return n;
    const u8 *eom = ans + len, *p = ans + 12;
    int qd = (ans[4] << 8) | ans[5], an = (ans[6] << 8) | ans[7];
    char name[256];
    for (int i = 0; i < qd; i++) {
        int k = dn_expand(ans, eom, p, name, sizeof name);
        if (k < 0) return n;
        p += k + 4;
    }
    int first = n;
    int prio[64];
    for (int i = 0; i < an && p < eom; i++) {
        int k = dn_expand(ans, eom, p, name, sizeof name);
        if (k < 0 || p + k + 10 > eom) break;
        p += k;
        int type = (p[0] << 8) | p[1], rdlen = (p[8] << 8) | p[9];
        p += 10;
        if (p + rdlen > eom) break;
        if (type == 33 && rdlen > 6 && n < max && n - first < 64) {
            int pr = (p[0] << 8) | p[1], port = (p[4] << 8) | p[5];
            if (dn_expand(ans, eom, p + 6, name, sizeof name) >= 0 && strcmp(name, ".") && name[0]) {
                k5o_srv *e = &v[n];
                memset(e, 0, sizeof *e);
                snprintf(e->host, sizeof e->host, "%s", name);
                snprintf(e->port, sizeof e->port, "%d", port);
                e->tcp_only = tcp;
                prio[n - first] = pr;
                n++;
            }
        }
        p += rdlen;
    }
    for (int i = first + 1; i < n; i++)                                 /* ordena por prioridade (inserção) */
        for (int j = i; j > first && prio[j - first] < prio[j - first - 1]; j--) {
            k5o_srv t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
            int x = prio[j - first]; prio[j - first] = prio[j - first - 1]; prio[j - first - 1] = x;
        }
    return n;
}
/* admin = 0: kdc; 1: kpasswd (kpasswd_server, senão admin_server ou os kdc, na porta 464) */
static krb5_error_code locate(krb5_context c, const krb5_data *realm, int admin, k5o_srv *v, int max, int *count) {
    *count = 0;
    if (!realm || !realm->length) return KRB5_REALM_CANT_RESOLVE;
    char *r = k5o_data_str(realm);
    if (!r) return ENOMEM_;
    int n = 0;
    const char *dport = admin ? "464" : "88";
    static const char *const keys_kdc[] = {"kdc", 0};
    static const char *const keys_adm[] = {"kpasswd_server", "admin_server", "kdc", 0};
    const char *const *keys = admin ? keys_adm : keys_kdc;
    for (int k = 0; keys[k] && !n && c && c->profile; k++) {
        const char *names[] = {"realms", r, keys[k], 0};
        char **vals = 0;
        if (!profile_get_values(c->profile, names, &vals) && vals) {
            for (char **x = vals; *x; x++) {
                if (admin && !strcmp(keys[k], "admin_server")) {        /* admin_server = host[:porta do kadmind] */
                    char h[300];
                    snprintf(h, sizeof h, "%s", *x);
                    char *cl = strrchr(h, ':');
                    if (cl && !strchr(h, ']') && strchr(h, ':') == cl) *cl = 0;
                    n = add_hostport(v, n, max, h, dport);
                } else n = add_hostport(v, n, max, *x, dport);
            }
            profile_free_list(vals);
        }
    }
    if (!n && prof_bool(c, "dns_lookup_kdc", 1)) {
        n = dns_srv(admin ? "_kpasswd" : "_kerberos", r, v, n, max, 0);
        n = dns_srv(admin ? "_kpasswd" : "_kerberos", r, v, n, max, 1);
    }
    free(r);
    *count = n;
    /* reino sem KDC no profile nem no DNS: o macOS devolve KRB5_KDC_UNREACH (medido com um reino inexistente) */
    return n ? 0 : KRB5_KDC_UNREACH;
}

/* ===================================================================================================== transporte */
static int wait_fd(int fd, short ev, int ms) {
    k5o_pollfd p = {fd, ev, 0};
    int r = poll(&p, 1, ms);
    return r > 0 && (p.revents & (ev | 0x8 | 0x10)) ? 1 : 0;           /* POLLERR/POLLHUP também acordam */
}
static int read_full(int fd, u8 *b, size_t n, int ms) {
    while (n) {
        if (!wait_fd(fd, 1, ms)) return -1;
        ssize_t k = recv(fd, b, n, 0);
        if (k <= 0) return -1;
        b += k;
        n -= (size_t)k;
    }
    return 0;
}
/* conecta com prazo: não bloqueia o processo inteiro num KDC morto */
static int connect_to(const k5o_ai *ai, int *err) {
    int fd = socket(ai->family, ai->socktype, 0);
    if (fd < 0) { *err = ERRNO; return -1; }
    int fl = fcntl(fd, 3);                                              /* F_GETFL */
    if (ai->socktype == 1 && fl >= 0) fcntl(fd, 4, fl | 4);             /* F_SETFL O_NONBLOCK */
    if (connect(fd, ai->addr, ai->addrlen) < 0) {
        int e = ERRNO;
        if (ai->socktype != 1 || e != 36 || !wait_fd(fd, 4, 3000)) {   /* EINPROGRESS; POLLOUT */
            *err = e == 36 ? 60 : e;                                    /* ETIMEDOUT */
            close(fd);
            return -1;
        }
        int so = 0;
        u32 sl = sizeof so;
        if (getsockopt(fd, 0xffff, 0x1007, &so, &sl) < 0 || so) { *err = so ? so : ERRNO; close(fd); return -1; }
    }
    if (ai->socktype == 1 && fl >= 0) fcntl(fd, 4, fl);
    return fd;
}
static krb5_error_code xchg_udp(const k5o_ai *ai, const krb5_data *msg, krb5_data *reply, int ms, int *err) {
    int fd = connect_to(ai, err);
    if (fd < 0) return -1;
    if (send(fd, msg->data, msg->length, 0) < 0) { *err = ERRNO; close(fd); return -1; }
    if (!wait_fd(fd, 1, ms)) { close(fd); return -1; }
    u8 *b = malloc(65536);
    if (!b) { close(fd); return ENOMEM_; }
    ssize_t k = recv(fd, b, 65536, 0);
    close(fd);
    if (k <= 0) { free(b); return -1; }
    reply->magic = KV5M_(2);
    reply->data = (char *)b;
    reply->length = (unsigned)k;
    return 0;
}
static krb5_error_code xchg_tcp(const k5o_ai *ai, const krb5_data *msg, krb5_data *reply, int ms, int *err) {
    int fd = connect_to(ai, err);
    if (fd < 0) return -1;
    u8 h[4] = {(u8)(msg->length >> 24), (u8)(msg->length >> 16), (u8)(msg->length >> 8), (u8)msg->length};
    if (send(fd, h, 4, 0) != 4 || send(fd, msg->data, msg->length, 0) != (ssize_t)msg->length) { *err = ERRNO; close(fd); return -1; }
    if (read_full(fd, h, 4, ms)) { close(fd); return -1; }
    u32 n = ((u32)h[0] << 24) | ((u32)h[1] << 16) | ((u32)h[2] << 8) | h[3];
    if (n > (1u << 24)) { close(fd); return -1; }
    u8 *b = malloc(n ? n : 1);
    if (!b) { close(fd); return ENOMEM_; }
    if (read_full(fd, b, n, ms)) { free(b); close(fd); return -1; }
    close(fd);
    reply->magic = KV5M_(2);
    reply->data = (char *)b;
    reply->length = n;
    return 0;
}
static int too_big(const krb5_data *r) {
    if (k5o_msg_type(r) != 30) return 0;
    krb5_error *e = 0;
    int big = 0;
    if (!krb5_rd_error(0, r, &e)) { big = e->error == 52; krb5_free_error(0, e); }
    return big;
}
krb5_error_code k5o_send_to_kdc(krb5_context c, const krb5_data *msg, const krb5_data *realm, krb5_data *reply, int admin_port) {
    memset(reply, 0, sizeof *reply);
    k5o_srv srv[32];
    int n = 0;
    krb5_error_code rc = locate(c, realm, admin_port, srv, 32, &n);
    if (rc) {
        char *r = k5o_data_str(realm);
        krb5_set_error_message(c, rc, "Cannot contact any KDC for realm '%s'", r ? r : "");
        free(r);
        return rc;
    }
    int limit = 1465, opened = 0, err = 0;
    char *v = 0;
    if (c && c->profile) profile_get_string(c->profile, "libdefaults", "udp_preference_limit", 0, 0, &v);
    if (v) { limit = atoi(v); profile_release_string(v); }
    int prefer_tcp = (int)msg->length > limit;
    for (int pass = 0; pass < 2; pass++) {
        int ms = pass ? 3000 : 1000;
        for (int i = 0; i < n; i++) {
            for (int t = 0; t < 2; t++) {
                int tcp = srv[i].tcp_only || (prefer_tcp ? t == 0 : t == 1);
                if (srv[i].tcp_only && t) break;
                k5o_ai hints, *res = 0;
                memset(&hints, 0, sizeof hints);
                hints.socktype = tcp ? 1 : 2;                           /* SOCK_STREAM / SOCK_DGRAM */
                if (getaddrinfo(srv[i].host, srv[i].port, &hints, &res) || !res) continue;
                for (k5o_ai *ai = res; ai; ai = ai->next) {
                    int e = 0;
                    rc = tcp ? xchg_tcp(ai, msg, reply, ms, &e) : xchg_udp(ai, msg, reply, ms, &e);
                    if (e != 47 && e != 97) opened = 1;                 /* EAFNOSUPPORT: nem o socket abre */
                    if (e) err = e;
                    if (rc == ENOMEM_) { freeaddrinfo(res); return rc; }
                    if (!rc) {
                        if (!tcp && too_big(reply)) { free(reply->data); memset(reply, 0, sizeof *reply); prefer_tcp = 1; continue; }
                        freeaddrinfo(res);
                        return 0;
                    }
                }
                freeaddrinfo(res);
            }
        }
    }
    if (!opened && err) return err;
    char *r = k5o_data_str(realm);
    krb5_set_error_message(c, KRB5_KDC_UNREACH, "Cannot contact any KDC for realm '%s'", r ? r : "");
    free(r);
    return KRB5_KDC_UNREACH;
}

/* ===================================================================================================== utilitários */
static krb5_error_code ticket_der(const krb5_ticket *t, krb5_data *out) {
    k5w w = {0};
    k5o_e_ticket(&w, t);
    return k5w_done(&w, out);
}
static krb5_error_code kdc_error(krb5_context c, const krb5_data *reply, krb5_error **keep) {
    krb5_error *e = 0;
    krb5_error_code rc = krb5_rd_error(c, reply, &e);
    if (rc) return rc;
    rc = e->error > 127 ? KRB5KRB_ERR_GENERIC : K5E((int)e->error);
    if (e->text.length) {
        char *t = k5o_data_str(&e->text);
        if (t) { krb5_set_error_message(c, rc, "%s", t); free(t); }
    }
    if (keep) *keep = e; else krb5_free_error(c, e);
    return rc;
}
static krb5_error_code default_etypes(krb5_context c, const krb5_enctype *given, krb5_enctype **out, int *n) {
    *out = 0; *n = 0;
    if (given && given[0]) {
        int k = 0;
        while (given[k]) k++;
        krb5_enctype *v = malloc((size_t)k * sizeof *v);
        if (!v) return ENOMEM_;
        int m = 0;
        for (int i = 0; i < k; i++) if (krb5_c_valid_enctype(given[i])) v[m++] = given[i];
        if (!m) { free(v); return KRB5_PROG_ETYPE_NOSUPP; }
        *out = v; *n = m;
        return 0;
    }
    krb5_enctype *p = 0;
    krb5_error_code rc = krb5_get_permitted_enctypes(c, &p);
    if (rc) return rc;
    int k = 0;
    while (p[k]) k++;
    *out = p; *n = k;
    return 0;
}
/* conferências comuns de AS-REP/TGS-REP (MIT verify_as_reply) */
static krb5_error_code check_rep(krb5_context c, const k5o_kdc_req *q, const krb5_kdc_rep *r, int as) {
    krb5_enc_kdc_rep_part *p = r->enc_part2;
    if (p->nonce != q->nonce) return KRB5_KDCREP_MODIFIED;
    int canon = (q->kdc_options & KDC_OPT_CANONICALIZE) != 0;
    if (!canon && !krb5_principal_compare(c, q->server, p->server)) return KRB5_KDCREP_MODIFIED;
    if (!canon && as && q->client && !krb5_principal_compare(c, q->client, r->client)) return KRB5_KDCREP_MODIFIED;
    if (!krb5_principal_compare(c, r->ticket->server, p->server)) return KRB5_KDCREP_MODIFIED;
    if (q->from && p->times.starttime != q->from && !(q->kdc_options & KDC_OPT_POSTDATED)) return KRB5_KDCREP_MODIFIED;
    if (q->till && p->times.endtime > q->till) return KRB5_KDCREP_MODIFIED;
    if ((q->kdc_options & KDC_OPT_RENEWABLE) && q->rtime && p->times.renew_till > q->rtime) return KRB5_KDCREP_MODIFIED;
    if (!q->from && !prof_bool(c, "kdc_timesync", 1)) {
        krb5_timestamp now = 0;
        krb5_timeofday(c, &now);
        krb5_timestamp st = p->times.starttime ? p->times.starttime : p->times.authtime;
        i64 d = (i64)st - (i64)now;
        if (d < 0) d = -d;
        if (d > clockskew(c)) return KRB5_KDCREP_SKEW;
    }
    return 0;
}
static krb5_error_code fill_creds(krb5_context c, const krb5_kdc_rep *r, krb5_creds *out) {
    krb5_enc_kdc_rep_part *p = r->enc_part2;
    krb5_creds n;
    memset(&n, 0, sizeof n);
    n.magic = KV5M_(16);
    krb5_error_code rc = krb5_copy_principal(c, r->client, &n.client);
    if (!rc) rc = krb5_copy_principal(c, p->server, &n.server);
    if (!rc) rc = krb5_copy_keyblock_contents(c, p->session, &n.keyblock);
    if (!rc && p->caddrs) rc = krb5_copy_addresses(c, p->caddrs, &n.addresses);
    if (!rc) rc = ticket_der(r->ticket, &n.ticket);
    if (rc) { krb5_free_cred_contents(c, &n); return rc; }
    n.times = p->times;
    if (!n.times.starttime) n.times.starttime = n.times.authtime;
    n.ticket_flags = p->flags;
    krb5_free_cred_contents(c, out);
    *out = n;
    return 0;
}
/* ajusta o relógio do contexto pelo do KDC (kdc_timesync, ligado por padrão como no MIT) */
static void sync_time(krb5_context c, const krb5_kdc_rep *r) {
    if (!prof_bool(c, "kdc_timesync", 1) || !c) return;
    krb5_timestamp now = 0;
    krb5_int32 us = 0;
    c->time_offset = 0; c->usec_offset = 0; c->os_flags &= ~1;
    krb5_us_timeofday(c, &now, &us);
    c->time_offset = (krb5_int32)((i64)r->enc_part2->times.authtime - (i64)now);
    c->usec_offset = 0;
    c->os_flags |= 1;
}

/* ===================================================================================================== AS */
typedef krb5_error_code (*k5o_keyfn)(krb5_context, krb5_enctype, const krb5_data *salt, krb5_principal client, void *arg, krb5_keyblock *out);
typedef krb5_error_code (*k5o_decfn)(krb5_context, const krb5_keyblock *, krb5_kdc_rep *, void *arg);

static krb5_error_code dec_as_part(krb5_context c, const krb5_keyblock *k, krb5_kdc_rep *r, void *arg) {
    (void)arg;
    krb5_data plain;
    krb5_error_code rc = k5o_decrypt(c, k, 3, &r->enc_part, &plain);
    if (rc) return rc;
    rc = k5o_dec_enc_kdc_rep_part(&plain, &r->enc_part2);
    memset(plain.data, 0, plain.length);
    free(plain.data);
    return rc;
}
static krb5_error_code as_core(krb5_context c, krb5_principal client, krb5_principal server, k5o_keyfn kf, void *karg,
                               k5o_decfn df, void *darg, krb5_flags kdc_opts, krb5_deltat life, krb5_deltat rlife,
                               krb5_timestamp start, const krb5_enctype *etypes_in, krb5_preauthtype *preauth,
                               krb5_address *const *addrs, krb5_creds *out, krb5_kdc_rep **rep_out) {
    (void)preauth;
    if (rep_out) *rep_out = 0;
    krb5_principal tgs = 0;
    krb5_error_code rc = 0;
    if (!server) {
        char *cr = k5o_data_str(&client->realm);
        rc = cr ? krb5_build_principal(c, &tgs, client->realm.length, cr, "krbtgt", cr, (char *)0) : ENOMEM_;
        free(cr);
        if (rc) return rc;
        server = tgs;
    }
    k5o_kdc_req q;
    memset(&q, 0, sizeof q);
    q.msg_type = 10;
    q.kdc_options = (u32)kdc_opts;
    q.client = client;
    q.server = server;
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    q.from = start ? now + start : 0;
    if (q.from) q.kdc_options |= KDC_OPT_ALLOW_POSTDATE | KDC_OPT_POSTDATED;
    q.till = (q.from ? q.from : now) + (life ? life : prof_deltat(c, "ticket_lifetime", 86400));
    if (rlife) { q.kdc_options |= KDC_OPT_RENEWABLE; q.rtime = (q.from ? q.from : now) + rlife; }
    else if (q.kdc_options & KDC_OPT_RENEWABLE) q.rtime = q.till;
    q.nonce = k5o_nonce();
    q.addresses = (krb5_address **)addrs;
    if ((rc = default_etypes(c, etypes_in, &q.ktype, &q.nktype))) goto out;
    krb5_keyblock key;
    memset(&key, 0, sizeof key);
    int have_key = 0;
    krb5_kdc_rep *r = 0;
    krb5_pa_data pa_ts, *pa_v[2] = {0, 0};
    memset(&pa_ts, 0, sizeof pa_ts);
    for (int loop = 0;; loop++) {
        if (loop >= 10) { rc = KRB5_GET_IN_TKT_LOOP; break; }
        krb5_data body = {0}, req = {0}, reply = {0};
        rc = k5o_enc_kdc_req_body(&q, &body);
        if (!rc) rc = k5o_enc_kdc_req(&q, &body, &req);
        free(body.data);
        if (!rc) rc = k5o_send_to_kdc(c, &req, &client->realm, &reply, 0);
        free(req.data);
        if (rc) break;
        int mt = k5o_msg_type(&reply);
        if (mt == 30) {
            krb5_error *e = 0;
            rc = kdc_error(c, &reply, &e);
            free(reply.data);
            if (rc != KRB5KDC_ERR_PREAUTH_REQUIRED || pa_v[0]) { if (e) krb5_free_error(c, e); break; }
            /* PREAUTH_REQUIRED: o e-data é o METHOD-DATA com o ETYPE-INFO2 (o sal e o etype) */
            krb5_pa_data **md = 0;
            krb5_enctype et = q.ktype[0];
            krb5_data salt = {0, (unsigned)-1, 0};
            if (e->e_data.length && !k5o_dec_padata_seq(&e->e_data, &md) && md) {
                for (krb5_pa_data **p = md; *p; p++)
                    if ((*p)->pa_type == 19 || (*p)->pa_type == 11) {
                        krb5_data d = {KV5M_(2), (*p)->length, (char *)(*p)->contents};
                        krb5_data s2;
                        if (!k5o_dec_etype_info(&d, (*p)->pa_type == 19, q.ktype, q.nktype, &et, &s2)) {
                            free(salt.length != (unsigned)-1 ? salt.data : 0);
                            salt = s2;
                            if ((*p)->pa_type == 19) break;
                        }
                    }
                k5o_free_padata(md);
            }
            krb5_free_error(c, e);
            rc = kf(c, et, salt.length == (unsigned)-1 ? 0 : &salt, client, karg, &key);
            if (salt.length != (unsigned)-1) free(salt.data);
            if (rc) break;
            have_key = 1;
            krb5_timestamp t;
            krb5_int32 us;
            krb5_us_timeofday(c, &t, &us);
            krb5_data ts = {0};
            krb5_enc_data ed = {0};
            rc = k5o_enc_pa_enc_ts(t, us, &ts);
            if (!rc) rc = k5o_encrypt(c, &key, 1, &ts, &ed);
            free(ts.data);
            if (rc) break;
            k5w w = {0}, s = {0};
            k5o_e_ctx_int(&s, 0, ed.enctype);
            k5o_e_ctx_oct(&s, 2, ed.ciphertext.data, ed.ciphertext.length);
            free(ed.ciphertext.data);
            k5w_wrap(&w, 0x30, &s);
            krb5_data pd;
            if ((rc = k5w_done(&w, &pd))) break;
            pa_ts.magic = KV5M_(18);
            pa_ts.pa_type = 2;
            pa_ts.length = pd.length;
            pa_ts.contents = (krb5_octet *)pd.data;
            pa_v[0] = &pa_ts;
            q.padata = pa_v;
            continue;
        }
        rc = k5o_dec_kdc_rep(&reply, &r);
        free(reply.data);
        if (rc) break;
        if (r->msg_type != 11) { rc = KRB5KRB_AP_ERR_MSG_TYPE; break; }
        if (!have_key) {
            /* sem pré-autenticação: o sal pode vir no padata do AS-REP */
            krb5_data salt = {0, (unsigned)-1, 0};
            krb5_enctype et = r->enc_part.enctype;
            for (krb5_pa_data **p = r->padata; p && *p; p++)
                if ((*p)->pa_type == 19 || (*p)->pa_type == 11 || (*p)->pa_type == 3) {
                    krb5_data d = {KV5M_(2), (*p)->length, (char *)(*p)->contents};
                    if ((*p)->pa_type == 3) { k5o_data_dup(&salt, d.data, d.length); break; }   /* PA-PW-SALT */
                    krb5_enctype e2;
                    if (!k5o_dec_etype_info(&d, (*p)->pa_type == 19, &et, 1, &e2, &salt)) break;
                }
            rc = kf(c, et, salt.length == (unsigned)-1 ? 0 : &salt, client, karg, &key);
            if (salt.length != (unsigned)-1) free(salt.data);
            if (rc) break;
            have_key = 1;
        }
        rc = df ? df(c, &key, r, darg) : dec_as_part(c, &key, r, 0);
        if (!rc && !r->enc_part2) rc = KRB5_KDCREP_MODIFIED;
        if (rc == KRB5KRB_AP_ERR_BAD_INTEGRITY) rc = KRB5KRB_AP_ERR_BAD_INTEGRITY;          /* senha errada */
        if (!rc) rc = check_rep(c, &q, r, 1);
        if (!rc) sync_time(c, r);
        if (!rc) rc = fill_creds(c, r, out);
        break;
    }
    if (have_key) krb5_free_keyblock_contents(c, &key);
    free(pa_ts.contents);
    if (!rc && rep_out) { *rep_out = r; r = 0; }
    k5o_free_kdc_rep(r);
out:
    free(q.ktype);
    krb5_free_principal(c, tgs);
    return rc;
}

/* fontes de chave */
typedef struct { const char *pw; int prompted; char buf[1024]; } k5o_pwarg;
static krb5_error_code key_from_pw(krb5_context c, krb5_enctype et, const krb5_data *salt, krb5_principal client, void *arg, krb5_keyblock *out) {
    k5o_pwarg *a = arg;
    if (!a->pw) {
        /* sem senha: pergunta no terminal, com o prompt do MIT e os prompt types valendo durante a pergunta */
        char *nm = 0, prompt[600];
        krb5_unparse_name(c, client, &nm);
        snprintf(prompt, sizeof prompt, "Password for %s", nm ? nm : "");
        free(nm);
        static krb5_int32 types[2] = {1, 0};
        unsigned sz = sizeof a->buf;
        k5o_set_prompt_types(c, types);
        krb5_error_code rc = krb5_read_password(c, prompt, 0, a->buf, &sz);
        k5o_set_prompt_types(c, 0);
        if (rc) return rc;
        a->pw = a->buf;
        a->prompted = 1;
    }
    krb5_data pw = {KV5M_(2), (unsigned)strlen(a->pw), (char *)a->pw}, s = {0};
    krb5_error_code rc = 0;
    if (!salt) { if ((rc = krb5_principal2salt(c, client, &s))) return rc; salt = &s; }
    rc = krb5_c_string_to_key(c, et, &pw, salt, out);
    free(s.data);
    return rc;
}
static krb5_error_code key_fixed(krb5_context c, krb5_enctype et, const krb5_data *salt, krb5_principal client, void *arg, krb5_keyblock *out) {
    (void)salt; (void)client;
    const krb5_keyblock *k = arg;
    if (k->enctype != et) return KRB5_PROG_ETYPE_NOSUPP;
    return krb5_copy_keyblock_contents(c, k, out);
}
static krb5_error_code key_kt(krb5_context c, krb5_enctype et, const krb5_data *salt, krb5_principal client, void *arg, krb5_keyblock *out) {
    (void)salt;
    krb5_keytab_entry ent;
    memset(&ent, 0, sizeof ent);
    krb5_error_code rc = krb5_kt_get_entry(c, (krb5_keytab)arg, client, 0, et, &ent);
    if (rc) return rc;
    rc = krb5_copy_keyblock_contents(c, &ent.key, out);
    krb5_kt_free_entry(c, &ent);
    return rc;
}
krb5_error_code k5o_as_exchange(krb5_context c, krb5_principal client, krb5_principal server, const char *password,
                                const krb5_keyblock *fixed_key, krb5_keytab kt, krb5_flags kdc_opts, krb5_deltat tkt_life,
                                krb5_deltat renew_life, krb5_timestamp start, const krb5_enctype *etypes,
                                krb5_address *const *addrs, krb5_creds *out, krb5_kdc_rep **rep_out) {
    if (!client) return EINVAL_;
    if (fixed_key) return as_core(c, client, server, key_fixed, (void *)fixed_key, 0, 0, kdc_opts, tkt_life, renew_life, start, etypes, 0, addrs, out, rep_out);
    if (kt) return as_core(c, client, server, key_kt, kt, 0, 0, kdc_opts, tkt_life, renew_life, start, etypes, 0, addrs, out, rep_out);
    k5o_pwarg *a = calloc(1, sizeof *a);
    if (!a) return ENOMEM_;
    a->pw = password;
    krb5_error_code rc = as_core(c, client, server, key_from_pw, a, 0, 0, kdc_opts, tkt_life, renew_life, start, etypes, 0, addrs, out, rep_out);
    memset(a, 0, sizeof *a);
    free(a);
    return rc;
}

/* opções de KDC das flags do get_in_tkt (são as mesmas posições de bit) e o servidor dos creds */
static krb5_error_code in_tkt_common(krb5_context c, krb5_flags opts, krb5_address *const *addrs, krb5_enctype *ktypes,
                                     krb5_preauthtype *pre, k5o_keyfn kf, void *karg, k5o_decfn df, void *darg,
                                     krb5_ccache cc, krb5_creds *creds, krb5_kdc_rep **ret) {
    if (!creds || !creds->client) return EINVAL_;
    krb5_deltat life = 0, rlife = 0;
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    if (creds->times.endtime && creds->times.endtime > now) life = creds->times.endtime - now;
    if (creds->times.renew_till && creds->times.renew_till > now) rlife = creds->times.renew_till - now;
    krb5_timestamp start = creds->times.starttime > now ? creds->times.starttime - now : 0;
    krb5_enctype et[2] = {creds->keyblock.enctype, 0};
    krb5_creds out;
    memset(&out, 0, sizeof out);
    krb5_error_code rc = as_core(c, creds->client, creds->server, kf, karg, df, darg, opts, life, rlife, start,
                                 ktypes ? ktypes : (creds->keyblock.enctype ? et : 0), pre, addrs, &out, ret);
    if (rc) return rc;
    if (cc && (rc = krb5_cc_store_cred(c, cc, &out))) { krb5_free_cred_contents(c, &out); return rc; }
    krb5_free_cred_contents(c, creds);
    *creds = out;
    return 0;
}
krb5_error_code krb5_get_in_tkt_with_password(krb5_context c, krb5_flags opts, krb5_address *const *addrs, krb5_enctype *ktypes,
                                              krb5_preauthtype *pre, const char *password, krb5_ccache cc, krb5_creds *creds,
                                              krb5_kdc_rep **ret) {
    k5o_pwarg *a = calloc(1, sizeof *a);
    if (!a) return ENOMEM_;
    a->pw = password;
    krb5_error_code rc = in_tkt_common(c, opts, addrs, ktypes, pre, key_from_pw, a, 0, 0, cc, creds, ret);
    memset(a, 0, sizeof *a);
    free(a);
    return rc;
}
krb5_error_code krb5_get_in_tkt_with_skey(krb5_context c, krb5_flags opts, krb5_address *const *addrs, krb5_enctype *ktypes,
                                          krb5_preauthtype *pre, const krb5_keyblock *key, krb5_ccache cc, krb5_creds *creds,
                                          krb5_kdc_rep **ret) {
    if (key) return in_tkt_common(c, opts, addrs, ktypes, pre, key_fixed, (void *)key, 0, 0, cc, creds, ret);
    krb5_keytab kt = 0;                                                 /* sem chave: a do keytab padrão (MIT) */
    krb5_error_code rc = krb5_kt_default(c, &kt);
    if (rc) return rc;
    rc = in_tkt_common(c, opts, addrs, ktypes, pre, key_kt, kt, 0, 0, cc, creds, ret);
    krb5_kt_close(c, kt);
    return rc;
}
krb5_error_code krb5_get_in_tkt_with_keytab(krb5_context c, krb5_flags opts, krb5_address *const *addrs, krb5_enctype *ktypes,
                                            krb5_preauthtype *pre, krb5_keytab kt, krb5_ccache cc, krb5_creds *creds,
                                            krb5_kdc_rep **ret) {
    krb5_keytab own = 0;
    krb5_error_code rc;
    if (!kt) { if ((rc = krb5_kt_default(c, &own))) return rc; kt = own; }
    rc = in_tkt_common(c, opts, addrs, ktypes, pre, key_kt, kt, 0, 0, cc, creds, ret);
    if (own) krb5_kt_close(c, own);
    return rc;
}
/* krb5_get_in_tkt: a chave e a decifração vêm das funções de quem chama */
typedef krb5_error_code (*k5o_app_keyproc)(krb5_context, krb5_enctype, krb5_data *, krb5_const_pointer, krb5_keyblock **);
typedef krb5_error_code (*k5o_app_decproc)(krb5_context, const krb5_keyblock *, krb5_const_pointer, krb5_kdc_rep *);
typedef struct { k5o_app_keyproc kp; krb5_const_pointer seed; k5o_app_decproc dp; krb5_const_pointer darg; } k5o_appargs;
static krb5_error_code key_app(krb5_context c, krb5_enctype et, const krb5_data *salt, krb5_principal client, void *arg, krb5_keyblock *out) {
    k5o_appargs *a = arg;
    krb5_data s = {0};
    krb5_error_code rc = 0;
    if (!salt) { if ((rc = krb5_principal2salt(c, client, &s))) return rc; }
    else if ((rc = k5o_data_dup(&s, salt->data, salt->length))) return rc;
    krb5_keyblock *k = 0;
    rc = a->kp(c, et, &s, a->seed, &k);
    free(s.data);
    if (rc) return rc;
    if (!k) return KRB5_PROG_ETYPE_NOSUPP;
    *out = *k;
    free(k);
    return 0;
}
static krb5_error_code dec_app(krb5_context c, const krb5_keyblock *k, krb5_kdc_rep *r, void *arg) {
    k5o_appargs *a = arg;
    return a->dp(c, k, a->darg, r);
}
krb5_error_code krb5_get_in_tkt(krb5_context c, krb5_flags opts, krb5_address *const *addrs, krb5_enctype *ktypes,
                                krb5_preauthtype *pre, k5o_app_keyproc key_proc, krb5_const_pointer keyseed,
                                k5o_app_decproc decrypt_proc, krb5_const_pointer decryptarg, krb5_creds *creds,
                                krb5_ccache cc, krb5_kdc_rep **ret) {
    if (!key_proc) return EINVAL_;
    k5o_appargs a = {key_proc, keyseed, decrypt_proc, decryptarg};
    return in_tkt_common(c, opts, addrs, ktypes, pre, key_app, &a, decrypt_proc ? dec_app : 0, &a, cc, creds, ret);
}

/* krb5_get_init_creds_*: opções do krb5_get_init_creds_opt (bits do MIT) */
static void gic_opts(krb5_context c, const krb5_get_init_creds_opt *o, krb5_flags *kdc, krb5_deltat *life, krb5_deltat *rlife,
                     krb5_enctype **et, krb5_address ***addrs) {
    *kdc = 0; *life = 0; *rlife = prof_deltat(c, "renew_lifetime", 0); *et = 0; *addrs = 0;
    int fwd = prof_bool(c, "forwardable", 0), prx = prof_bool(c, "proxiable", 0);
    if (o) {
        if (o->flags & 0x1) *life = o->tkt_life;
        if (o->flags & 0x2) *rlife = o->renew_life;
        if (o->flags & 0x4) fwd = o->forwardable;
        if (o->flags & 0x8) prx = o->proxiable;
        if ((o->flags & 0x10) && o->etype_list_length > 0) {
            *et = calloc((size_t)o->etype_list_length + 1, sizeof **et);
            if (*et) memcpy(*et, o->etype_list, (size_t)o->etype_list_length * sizeof **et);
        }
        if (o->flags & 0x20) *addrs = o->address_list;
    }
    if (fwd) *kdc |= KDC_OPT_FORWARDABLE;
    if (prx) *kdc |= KDC_OPT_PROXIABLE;
    if (*rlife) *kdc |= KDC_OPT_RENEWABLE;
}
krb5_error_code krb5_get_init_creds_keytab(krb5_context c, krb5_creds *creds, krb5_principal client, krb5_keytab kt,
                                           krb5_deltat start, char *in_tkt_service, krb5_get_init_creds_opt *o) {
    if (!creds || !client) return EINVAL_;
    krb5_error_code rc;
    krb5_keytab own = 0;
    if (!kt) { if ((rc = krb5_kt_default(c, &own))) return rc; kt = own; }
    krb5_principal server = 0;
    if (in_tkt_service && (rc = krb5_parse_name(c, in_tkt_service, &server))) goto out;
    if (server) {                                                       /* o serviço vem no reino do cliente */
        free(server->realm.data);
        if ((rc = k5o_data_dup(&server->realm, client->realm.data, client->realm.length))) goto out;
    }
    krb5_flags kdc;
    krb5_deltat life, rlife;
    krb5_enctype *et;
    krb5_address **addrs;
    gic_opts(c, o, &kdc, &life, &rlife, &et, &addrs);
    memset(creds, 0, sizeof *creds);
    rc = as_core(c, client, server, key_kt, kt, 0, 0, kdc, life, rlife, start, et, 0, addrs, creds, 0);
    free(et);
out:
    krb5_free_principal(c, server);
    if (own) krb5_kt_close(c, own);
    return rc;
}

/* ===================================================================================================== TGS */
static krb5_error_code dec_tgs_part(krb5_context c, const krb5_keyblock *k, krb5_kdc_rep *r) {
    krb5_data plain;
    krb5_error_code rc = k5o_decrypt(c, k, 8, &r->enc_part, &plain);
    if (rc) rc = k5o_decrypt(c, k, 9, &r->enc_part, &plain);           /* alguns KDCs usam o uso da subchave */
    if (rc) return rc;
    rc = k5o_dec_enc_kdc_rep_part(&plain, &r->enc_part2);
    memset(plain.data, 0, plain.length);
    free(plain.data);
    return rc;
}
/* manda um TGS-REQ com o tgt (ou o próprio ticket, em RENEW/VALIDATE) para o servidor pedido */
static krb5_error_code tgs_req(krb5_context c, const krb5_creds *tgt, krb5_principal server, u32 kdcopt, krb5_address *const *addrs,
                               const krb5_data *second, krb5_ticket_times *want, krb5_creds *out) {
    k5o_kdc_req q;
    memset(&q, 0, sizeof q);
    q.msg_type = 12;
    q.kdc_options = kdcopt;
    q.server = server;
    q.client = tgt->client;
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    q.till = want && want->endtime ? want->endtime : tgt->times.endtime;
    if (q.till <= now && !(kdcopt & (KDC_OPT_RENEW | KDC_OPT_VALIDATE))) q.till = now + prof_deltat(c, "ticket_lifetime", 86400);
    if (kdcopt & KDC_OPT_RENEWABLE) q.rtime = want && want->renew_till ? want->renew_till : tgt->times.renew_till;
    q.nonce = k5o_nonce();
    q.addresses = (krb5_address **)addrs;
    krb5_ticket *st = 0, *stv[2] = {0, 0};
    krb5_error_code rc = 0;
    if (second && second->length) {
        k5r r = {(const u8 *)second->data, second->length};
        if ((rc = k5o_d_ticket(&r, &st))) return rc;
        stv[0] = st;
        q.second_ticket = stv;
    }
    if ((rc = default_etypes(c, 0, &q.ktype, &q.nktype))) goto out;
    krb5_data body = {0}, apreq = {0}, req = {0}, reply = {0};
    krb5_checksum ck = {0};
    krb5_auth_context ac = 0;
    if ((rc = k5o_enc_kdc_req_body(&q, &body))) goto out;
    rc = krb5_c_make_checksum(c, 0, &tgt->keyblock, 6, &body, &ck);
    if (!rc) rc = krb5_auth_con_init(c, &ac);
    if (!rc) { ac->flags = 0; rc = k5o_mk_ap_req(c, ac, 0, tgt, &ck, 7, &apreq); }
    krb5_pa_data pa = {KV5M_(18), 1, apreq.length, (krb5_octet *)apreq.data}, *pav[2] = {&pa, 0};
    q.padata = pav;
    if (!rc) rc = k5o_enc_kdc_req(&q, &body, &req);
    krb5_free_checksum_contents(c, &ck);
    if (ac) krb5_auth_con_free(c, ac);
    free(body.data);
    free(apreq.data);
    /* o KDC do reino do servidor do tgt (krbtgt/<reino>@...) */
    int is_tgt = tgt->server->length == 2 && tgt->server->data[0].length == 6 && !memcmp(tgt->server->data[0].data, "krbtgt", 6);
    krb5_data realm = is_tgt ? tgt->server->data[1] : tgt->server->realm;
    if (!rc) rc = k5o_send_to_kdc(c, &req, &realm, &reply, 0);
    free(req.data);
    if (rc) goto out;
    krb5_kdc_rep *r = 0;
    if (k5o_msg_type(&reply) == 30) rc = kdc_error(c, &reply, 0);
    else {
        rc = k5o_dec_kdc_rep(&reply, &r);
        if (!rc && r->msg_type != 13) rc = KRB5KRB_AP_ERR_MSG_TYPE;
        if (!rc) rc = dec_tgs_part(c, &tgt->keyblock, r);
        if (!rc) rc = check_rep(c, &q, r, 0);
        if (!rc && !krb5_principal_compare(c, r->client, tgt->client)) rc = KRB5_KDCREP_MODIFIED;
        if (!rc) rc = fill_creds(c, r, out);
        if (!rc && second && second->length) {
            out->is_skey = 1;
            rc = k5o_data_dup(&out->second_ticket, second->data, second->length);
        }
        k5o_free_kdc_rep(r);
    }
    free(reply.data);
out:
    free(q.ktype);
    krb5_free_ticket(c, st);
    return rc;
}
static u32 opts_from_flags(krb5_flags f) {
    return (u32)f & (TKT_FLG_FORWARDABLE | TKT_FLG_PROXIABLE | TKT_FLG_MAY_POSTDATE | TKT_FLG_RENEWABLE);
}
/* o tgt para um reino, do cache; com referral de um salto pelo reino do cliente */
static krb5_error_code find_tgt(krb5_context c, krb5_ccache cc, krb5_principal client, const krb5_data *srealm, krb5_creds *tgt) {
    krb5_creds m;
    memset(&m, 0, sizeof m);
    m.client = client;
    char *sr = k5o_data_str(srealm), *cr = k5o_data_str(&client->realm);
    krb5_error_code rc = (sr && cr) ? krb5_build_principal(c, &m.server, client->realm.length, cr, "krbtgt", sr, (char *)0) : ENOMEM_;
    free(sr);
    free(cr);
    if (rc) return rc;
    memset(tgt, 0, sizeof *tgt);
    rc = krb5_cc_retrieve_cred(c, cc, 0x200 /* KRB5_TC_SUPPORTED_KTYPES */, &m, tgt);
    krb5_free_principal(c, m.server);
    return rc;
}
static krb5_error_code tgs_via_cache(krb5_context c, krb5_flags options, krb5_ccache cc, krb5_creds *in, krb5_creds *out) {
    krb5_creds tgt;
    krb5_error_code rc = find_tgt(c, cc, in->client, &in->server->realm, &tgt);
    if (rc && !krb5_realm_compare(c, in->client, in->server)) {
        /* sem tgt cross-realm no cache: pede krbtgt/<reino do servidor>@<reino do cliente> ao KDC local */
        krb5_creds local, cross;
        if ((rc = find_tgt(c, cc, in->client, &in->client->realm, &local))) return rc;
        memset(&cross, 0, sizeof cross);
        krb5_principal xs = 0;
        char *sr = k5o_data_str(&in->server->realm), *cr = k5o_data_str(&in->client->realm);
        rc = (sr && cr) ? krb5_build_principal(c, &xs, in->client->realm.length, cr, "krbtgt", sr, (char *)0) : ENOMEM_;
        free(sr); free(cr);
        if (!rc) rc = tgs_req(c, &local, xs, opts_from_flags(local.ticket_flags) | KDC_OPT_CANONICALIZE, 0, 0, 0, &cross);
        krb5_free_principal(c, xs);
        krb5_free_cred_contents(c, &local);
        if (rc) return rc;
        if (!(options & KRB5_GC_NO_STORE)) krb5_cc_store_cred(c, cc, &cross);
        tgt = cross;
    } else if (rc) return rc;
    u32 kopt = opts_from_flags(tgt.ticket_flags) | KDC_OPT_CANONICALIZE;
    const krb5_data *second = 0;
    if (options & KRB5_GC_USER_USER) {
        if (!in->second_ticket.length) { krb5_free_cred_contents(c, &tgt); return KRB5_NO_2ND_TKT; }
        kopt |= KDC_OPT_ENC_TKT_IN_SKEY;
        second = &in->second_ticket;
    }
    rc = tgs_req(c, &tgt, in->server, kopt, tgt.addresses, second, &in->times, out);
    krb5_free_cred_contents(c, &tgt);
    return rc;
}
krb5_error_code krb5_get_credentials(krb5_context c, krb5_flags options, krb5_ccache cc, krb5_creds *in, krb5_creds **out) {
    if (!cc || !in || !in->client || !in->server || !out) return EINVAL_;
    *out = 0;
    krb5_flags fields = KRB5_TC_SUPPORTED_KTYPES;
    if (in->times.endtime) fields |= KRB5_TC_MATCH_TIMES;
    if (in->keyblock.enctype) fields |= KRB5_TC_MATCH_KTYPE;
    if (options & KRB5_GC_USER_USER) fields |= KRB5_TC_MATCH_IS_SKEY | KRB5_TC_MATCH_2ND_TKT;
    krb5_creds *r = calloc(1, sizeof *r);
    if (!r) return ENOMEM_;
    krb5_creds m = *in;
    if (options & KRB5_GC_USER_USER) m.is_skey = 1;
    krb5_error_code rc = krb5_cc_retrieve_cred(c, cc, fields, &m, r);
    if (!rc) { *out = r; return 0; }
    if (rc != KRB5_CC_NOTFOUND && rc != KRB5_CC_NOT_KTYPE) { free(r); return rc; }
    if (options & KRB5_GC_CACHED) { free(r); return KRB5_CC_NOTFOUND; }
    rc = tgs_via_cache(c, options, cc, in, r);
    if (rc) { free(r); return rc; }
    if (!(options & KRB5_GC_NO_STORE)) krb5_cc_store_cred(c, cc, r);
    *out = r;
    return 0;
}
/* renew/validate: o próprio ticket vai no PA-TGS-REQ; o cache é reiniciado com o novo ticket (MIT) */
static krb5_error_code renew_validate(krb5_context c, u32 kopt, krb5_ccache cc, const krb5_creds *in, krb5_creds *out, int reinit) {
    krb5_creds old;
    memset(&old, 0, sizeof old);
    krb5_creds m = *in;
    krb5_error_code rc = krb5_cc_retrieve_cred(c, cc, KRB5_TC_SUPPORTED_KTYPES, &m, &old);
    if (rc) return rc;
    if ((kopt & KDC_OPT_RENEW) && !(old.ticket_flags & TKT_FLG_RENEWABLE)) { krb5_free_cred_contents(c, &old); return KRB5KDC_ERR_BADOPTION_; }
    if ((kopt & KDC_OPT_VALIDATE) && !(old.ticket_flags & TKT_FLG_INVALID)) { krb5_free_cred_contents(c, &old); return KRB5KDC_ERR_BADOPTION_; }
    kopt |= opts_from_flags(old.ticket_flags);
    rc = tgs_req(c, &old, old.server, kopt, old.addresses, 0, 0, out);
    krb5_free_cred_contents(c, &old);
    if (rc) return rc;
    if (reinit) {
        rc = krb5_cc_initialize(c, cc, out->client);
        if (!rc) rc = krb5_cc_store_cred(c, cc, out);
    }
    return rc;
}
krb5_error_code krb5_get_credentials_renew(krb5_context c, krb5_flags options, krb5_ccache cc, krb5_creds *in, krb5_creds **out) {
    (void)options;
    if (!cc || !in || !out) return EINVAL_;
    *out = 0;
    krb5_creds *r = calloc(1, sizeof *r);
    if (!r) return ENOMEM_;
    krb5_error_code rc = renew_validate(c, KDC_OPT_RENEW, cc, in, r, 1);
    if (rc) { free(r); return rc; }
    *out = r;
    return 0;
}
krb5_error_code krb5_get_credentials_validate(krb5_context c, krb5_flags options, krb5_ccache cc, krb5_creds *in, krb5_creds **out) {
    (void)options;
    if (!cc || !in || !out) return EINVAL_;
    *out = 0;
    krb5_creds *r = calloc(1, sizeof *r);
    if (!r) return ENOMEM_;
    krb5_error_code rc = renew_validate(c, KDC_OPT_VALIDATE, cc, in, r, 1);
    if (rc) { free(r); return rc; }
    *out = r;
    return 0;
}
static krb5_error_code renewed_validated(krb5_context c, krb5_creds *creds, krb5_principal client, krb5_ccache cc, char *svc, u32 kopt) {
    if (!creds || !client || !cc) return EINVAL_;
    krb5_creds in;
    memset(&in, 0, sizeof in);
    in.client = client;
    krb5_error_code rc;
    if (svc) rc = krb5_parse_name(c, svc, &in.server);
    else {
        char *r = k5o_data_str(&client->realm);
        rc = r ? krb5_build_principal(c, &in.server, client->realm.length, r, "krbtgt", r, (char *)0) : ENOMEM_;
        free(r);
    }
    if (rc) return rc;
    memset(creds, 0, sizeof *creds);
    rc = renew_validate(c, kopt, cc, &in, creds, 0);
    krb5_free_principal(c, in.server);
    return rc;
}
krb5_error_code krb5_get_renewed_creds(krb5_context c, krb5_creds *creds, krb5_principal client, krb5_ccache cc, char *svc) {
    return renewed_validated(c, creds, client, cc, svc, KDC_OPT_RENEW);
}
krb5_error_code krb5_get_validated_creds(krb5_context c, krb5_creds *creds, krb5_principal client, krb5_ccache cc, char *svc) {
    return renewed_validated(c, creds, client, cc, svc, KDC_OPT_VALIDATE);
}

/* ===================================================================================================== verify / fwd / 524 */
krb5_error_code krb5_verify_init_creds(krb5_context c, krb5_creds *creds, krb5_principal server, krb5_keytab kt,
                                       krb5_ccache *ccache_out, krb5_verify_init_creds_opt *o) {
    if (!creds) return EINVAL_;
    if (ccache_out) *ccache_out = 0;
    krb5_error_code rc;
    krb5_principal own_srv = 0;
    krb5_keytab own_kt = 0;
    if (!server) {
        if ((rc = krb5_sname_to_principal(c, 0, "host", 3, &own_srv))) return rc;
        server = own_srv;
    }
    if (!kt) {
        if ((rc = krb5_kt_default(c, &own_kt))) { krb5_free_principal(c, own_srv); return rc; }
        kt = own_kt;
    }
    int nofail = (o && (o->flags & 1)) ? o->ap_req_nofail : prof_bool(c, "verify_ap_req_nofail", 0);
    krb5_keytab_entry ent;
    memset(&ent, 0, sizeof ent);
    rc = krb5_kt_get_entry(c, kt, server, 0, 0, &ent);
    if (rc) {
        /* sem chave do servidor no keytab: sem como verificar; o MIT só falha com nofail */
        if (!nofail) rc = 0;
        goto out;
    }
    krb5_kt_free_entry(c, &ent);
    krb5_ccache mc = 0;
    krb5_creds *svc = 0, in;
    memset(&in, 0, sizeof in);
    if (krb5_principal_compare(c, creds->server, server)) {
        rc = krb5_copy_creds(c, creds, &svc);
    } else {
        rc = krb5_cc_new_unique(c, "MEMORY", 0, &mc);
        if (!rc) rc = krb5_cc_initialize(c, mc, creds->client);
        if (!rc) rc = krb5_cc_store_cred(c, mc, creds);
        if (!rc) rc = krb5_copy_principal(c, creds->client, &in.client);
        if (!rc) rc = krb5_copy_principal(c, server, &in.server);
        if (!rc) rc = krb5_get_credentials(c, 0, mc, &in, &svc);
        krb5_free_cred_contents(c, &in);
    }
    if (!rc) {
        krb5_auth_context a1 = 0, a2 = 0;
        krb5_data req = {0};
        rc = krb5_mk_req_extended(c, &a1, 0, 0, svc, &req);
        if (!rc) rc = krb5_auth_con_init(c, &a2);
        if (!rc) { a2->flags = 0; rc = krb5_rd_req(c, &a2, &req, server, kt, 0, 0); }
        free(req.data);
        if (a1) krb5_auth_con_free(c, a1);
        if (a2) krb5_auth_con_free(c, a2);
    }
    if (svc) krb5_free_creds(c, svc);
    if (!rc && ccache_out && mc) { *ccache_out = mc; mc = 0; }
    if (mc) krb5_cc_destroy(c, mc);
out:
    krb5_free_principal(c, own_srv);
    if (own_kt) krb5_kt_close(c, own_kt);
    return rc;
}
krb5_error_code krb5_fwd_tgt_creds(krb5_context c, krb5_auth_context ac, char *rhost, krb5_principal client, krb5_principal server,
                                   krb5_ccache cc, int forwardable, krb5_data *outbuf) {
    if (!ac || !outbuf) return EINVAL_;
    memset(outbuf, 0, sizeof *outbuf);
    krb5_error_code rc;
    krb5_ccache own = 0;
    if (!cc) { if ((rc = krb5_cc_default(c, &own))) return rc; cc = own; }
    krb5_principal cl = 0;
    if (!client) { if ((rc = krb5_cc_get_principal(c, cc, &cl))) goto out; client = cl; }
    if (!rhost && server && server->length >= 2) rhost = k5o_data_str(&server->data[1]);
    else if (rhost) rhost = strdup(rhost);
    if (!rhost) { rc = KRB5_FWD_BAD_PRINCIPAL_; goto out; }
    krb5_creds tgt, fw;
    memset(&fw, 0, sizeof fw);
    if ((rc = find_tgt(c, cc, client, &client->realm, &tgt))) goto out2;
    if (!(tgt.ticket_flags & TKT_FLG_FORWARDABLE)) { rc = KRB5_TKT_NOT_FORWARDABLE_; krb5_free_cred_contents(c, &tgt); goto out2; }
    /* sem endereços (o padrão noaddresses do macOS) */
    u32 kopt = KDC_OPT_FORWARDED | (forwardable ? KDC_OPT_FORWARDABLE : 0);
    rc = tgs_req(c, &tgt, tgt.server, kopt, 0, 0, 0, &fw);
    krb5_free_cred_contents(c, &tgt);
    if (!rc) {
        krb5_data *d = 0;
        krb5_int32 save = ac->flags;
        ac->flags &= ~(AC_DO_TIME | AC_RET_TIME);                      /* o MIT tira o tempo para não pedir rcache */
        rc = krb5_mk_1cred(c, ac, &fw, &d, 0);
        ac->flags = save;
        if (!rc) { *outbuf = *d; free(d); }
    }
    krb5_free_cred_contents(c, &fw);
out2:
    free(rhost);
out:
    krb5_free_principal(c, cl);
    if (own) krb5_cc_close(c, own);
    return rc;
}
struct credentials;
int krb5_524_convert_creds(krb5_context c, krb5_creds *v5, struct credentials *v4) {
    (void)c; (void)v5; (void)v4;
    /* o Kerberos 4 saiu do macOS: a conversão não existe e a função devolve 12 (valor medido no macOS) */
    return 12;
}

/* ===================================================================================================== kpasswd (RFC 3244) */
static krb5_error_code sock_addr(const u8 *sa, krb5_address *a, krb5_address *p, u8 *abuf, u8 *pbuf) {
    a->magic = p->magic = KV5M_(34);
    if (sa[1] == 2) {                                                   /* AF_INET */
        memcpy(abuf, sa + 4, 4);
        memcpy(pbuf, sa + 2, 2);
        a->addrtype = 2; a->length = 4;
    } else if (sa[1] == 30) {                                           /* AF_INET6 */
        memcpy(abuf, sa + 8, 16);
        memcpy(pbuf, sa + 2, 2);
        a->addrtype = 24; a->length = 16;
    } else return KRB5_PROG_ETYPE_NOSUPP;
    a->contents = abuf;
    p->addrtype = 0x101; p->length = 2; p->contents = pbuf;
    return 0;
}
static krb5_error_code chpw(krb5_context c, krb5_creds *cr, const char *newpw, krb5_principal target, int *result_code,
                            krb5_data *rcs, krb5_data *rs) {
    if (!cr || !newpw) return newpw ? EINVAL_ : KRB5_CHPW_PWDNULL_;
    if (result_code) *result_code = 0;
    if (rcs) memset(rcs, 0, sizeof *rcs);
    if (rs) memset(rs, 0, sizeof *rs);
    krb5_data realm = target ? target->realm : cr->client->realm;
    k5o_srv srv[16];
    int n = 0;
    krb5_error_code rc = locate(c, &realm, 1, srv, 16, &n);
    if (rc) return rc;
    /* os dados: versão 1 (só a senha) ou 0xff80 (ChangePasswdData com o alvo) */
    krb5_data body = {0};
    int vers = target ? 0xff80 : 1;
    if (target) {
        k5w s = {0}, o = {0};
        k5o_e_ctx_oct(&s, 0, newpw, strlen(newpw));
        k5o_e_ctx_princ(&s, 1, target);
        k5o_e_ctx_str(&s, 2, target->realm.data, target->realm.length);
        k5w_wrap(&o, 0x30, &s);
        if ((rc = k5w_done(&o, &body))) return rc;
    } else if ((rc = k5o_data_dup(&body, newpw, strlen(newpw)))) return rc;
    rc = KRB5_KDC_UNREACH;
    int err = 0, opened = 0;
    for (int i = 0; i < n && rc == KRB5_KDC_UNREACH; i++) {
        k5o_ai hints, *res = 0;
        memset(&hints, 0, sizeof hints);
        hints.socktype = 2;
        if (getaddrinfo(srv[i].host, srv[i].port, &hints, &res) || !res) continue;
        for (k5o_ai *ai = res; ai && rc == KRB5_KDC_UNREACH; ai = ai->next) {
            int e = 0;
            int fd = connect_to(ai, &e);
            if (fd < 0) { if (e) err = e; if (e != 47 && e != 97) opened = 1; continue; }
            opened = 1;
            u8 sa[128];
            u32 sl = sizeof sa;
            krb5_address la, lp;
            u8 abuf[16], pbuf[2];
            krb5_auth_context ac = 0;
            krb5_data apreq = {0}, priv = {0};
            krb5_error_code r2 = getsockname(fd, sa, &sl) < 0 ? ERRNO : sock_addr(sa, &la, &lp, abuf, pbuf);
            if (!r2) r2 = krb5_auth_con_init(c, &ac);
            if (!r2) { ac->flags = AC_DO_SEQUENCE; r2 = krb5_mk_req_extended(c, &ac, 0x1 /* USE_SUBKEY */, 0, cr, &apreq); }
            if (!r2) r2 = krb5_auth_con_setaddrs(c, ac, &la, 0);
            if (!r2) r2 = krb5_mk_priv(c, ac, &body, &priv, 0);
            u8 *msg = 0;
            size_t ml = 6 + apreq.length + priv.length;
            if (!r2 && !(msg = malloc(ml))) r2 = ENOMEM_;
            if (!r2) {
                msg[0] = (u8)(ml >> 8); msg[1] = (u8)ml; msg[2] = (u8)(vers >> 8); msg[3] = (u8)vers;
                msg[4] = (u8)(apreq.length >> 8); msg[5] = (u8)apreq.length;
                memcpy(msg + 6, apreq.data, apreq.length);
                memcpy(msg + 6 + apreq.length, priv.data, priv.length);
                if (send(fd, msg, ml, 0) < 0) { err = ERRNO; r2 = KRB5_KDC_UNREACH; }
            }
            free(msg);
            free(apreq.data);
            free(priv.data);
            u8 *rb = 0;
            ssize_t k = -1;
            if (!r2 && wait_fd(fd, 1, 3000) && (rb = malloc(65536))) k = recv(fd, rb, 65536, 0);
            else if (!r2) r2 = KRB5_KDC_UNREACH;
            close(fd);
            if (!r2 && k < 6) r2 = k < 0 ? KRB5_KDC_UNREACH : KRB5KRB_AP_ERR_MODIFIED;
            if (!r2) {
                /* resposta: comprimento, versão (1), comprimento do AP-REP e o KRB-PRIV, ou um KRB-ERROR solto */
                krb5_data whole = {KV5M_(2), (unsigned)k, (char *)rb};
                if (k5o_msg_type(&whole) == 30) r2 = kdc_error(c, &whole, 0);
                else {
                    size_t al = ((size_t)rb[4] << 8) | rb[5];
                    if ((size_t)k < 6 + al || (((size_t)rb[0] << 8) | rb[1]) != (size_t)k) r2 = KRB5KRB_AP_ERR_MODIFIED;
                    else {
                        krb5_data ap = {KV5M_(2), (unsigned)al, (char *)rb + 6}, pv = {KV5M_(2), (unsigned)(k - 6 - (ssize_t)al), (char *)rb + 6 + al}, res2 = {0};
                        if (!al) r2 = k5o_msg_type(&pv) == 30 ? kdc_error(c, &pv, 0) : KRB5KRB_AP_ERR_MODIFIED;
                        else {
                            krb5_ap_rep_enc_part *rp = 0;
                            r2 = krb5_rd_rep(c, ac, &ap, &rp);
                            if (rp) krb5_free_ap_rep_enc_part(c, rp);
                            if (!r2) r2 = krb5_auth_con_setaddrs(c, ac, 0, 0);
                            if (!r2) r2 = krb5_rd_priv(c, ac, &pv, &res2, 0);
                            if (!r2 && res2.length < 2) r2 = KRB5KRB_AP_ERR_MODIFIED;
                            if (!r2) {
                                int code = ((u8)res2.data[0] << 8) | (u8)res2.data[1];
                                if (result_code) *result_code = code;
                                static const char *const msgs[] = {"Success", "Malformed request error", "Server error",
                                                                   "Authentication error", "Password change rejected",
                                                                   "Access denied", "Wrong protocol version", "Initial password required"};
                                const char *m = code >= 0 && code < 8 ? msgs[code] : "Password change failed";
                                if (rcs) k5o_data_dup(rcs, m, strlen(m));
                                if (rs) k5o_data_dup(rs, res2.data + 2, res2.length - 2);
                            }
                            free(res2.data);
                        }
                    }
                }
            }
            free(rb);
            if (ac) krb5_auth_con_free(c, ac);
            rc = r2;
        }
        freeaddrinfo(res);
    }
    if (rc == KRB5_KDC_UNREACH && !opened && err) rc = err;
    memset(body.data, 0, body.length);
    free(body.data);
    return rc;
}
krb5_error_code krb5_change_password(krb5_context c, krb5_creds *creds, char *newpw, int *result_code, krb5_data *rcs, krb5_data *rs) {
    return chpw(c, creds, newpw, 0, result_code, rcs, rs);
}
krb5_error_code krb5_set_password(krb5_context c, krb5_creds *creds, char *newpw, krb5_principal target, int *result_code,
                                  krb5_data *rcs, krb5_data *rs) {
    return chpw(c, creds, newpw, target, result_code, rcs, rs);
}
krb5_error_code krb5_set_password_using_ccache(krb5_context c, krb5_ccache cc, char *newpw, krb5_principal target, int *result_code,
                                               krb5_data *rcs, krb5_data *rs) {
    if (!cc) return EINVAL_;
    krb5_creds in, *cr = 0;
    memset(&in, 0, sizeof in);
    krb5_error_code rc = krb5_cc_get_principal(c, cc, &in.client);
    if (rc) return rc;
    const krb5_data *realm = target ? &target->realm : &in.client->realm;
    char *r = k5o_data_str(realm);
    rc = r ? krb5_build_principal(c, &in.server, realm->length, r, "kadmin", "changepw", (char *)0) : ENOMEM_;
    free(r);
    if (!rc) rc = krb5_get_credentials(c, 0, cc, &in, &cr);
    if (!rc) rc = chpw(c, cr, newpw, target, result_code, rcs, rs);
    if (cr) krb5_free_creds(c, cr);
    krb5_free_cred_contents(c, &in);
    return rc;
}
