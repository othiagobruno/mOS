/*
 * mOS libSystem — libnetsnmp.25: sessões (session_api.h, parte de snmp_api.h e snmp_client.h).
 * Abre a sessão sobre um transporte do tdomain, monta o pacote v1/v2c (comunidade) ou v3 (modelo de
 * segurança registrado), guarda os pedidos pendentes, retransmite e entrega as respostas pelo callback.
 * A espera síncrona usa select() sobre os sockets do libSystem. Escrito a partir das assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

#define NS_DEF_RETRIES 5
#define NS_DEF_TIMEOUT 1000000L
#define NS_DEF_COMMUNITY "public"
#define NS_DS_SNMP_VERSION_1 128 /* como o -v 1 guarda a versão no default store */
#define NS_RXBUF 65536

struct mos_ns13_isess {
    netsnmp_request_list *requests, *requestsEnd;
    int (*hook_pre)(netsnmp_session *, netsnmp_transport *, void *, int);
    int (*hook_parse)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t);
    int (*hook_post)(netsnmp_session *, netsnmp_pdu *, int);
    int (*hook_build)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t *);
    int (*hook_realloc_build)(netsnmp_session *, netsnmp_pdu *, u_char **, size_t *, size_t *);
    int (*check_packet)(u_char *, size_t);
    netsnmp_pdu *(*hook_create_pdu)(netsnmp_transport *, void *, size_t);
    u_char *packet;
    size_t packet_len, packet_size;
};

struct mos_ns13_slist {
    struct mos_ns13_slist *next;
    netsnmp_session *session;
    netsnmp_transport *transport;
    struct mos_ns13_isess *internal;
};

static struct mos_ns13_slist *ns_Sessions;
static int ns_init_done, ns_store_needed;

/* ------------------------------------------------------------------ versão e inicialização */
const char *netsnmp_get_version(void) { return "5.6.2.1"; }

void init_snmp(const char *type)
{
    if (ns_init_done) return;
    ns_init_done = 1;
    if (type && !netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE))
        netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE, type);
    init_callbacks();
    init_snmp_logging();
    snmp_debug_init();
    snmp_init_statistics();
    register_mib_handlers();
    init_snmpv3(type);
    init_snmp_alarm();
    init_snmp_enum(type);
    init_snmp_transport();
    read_premib_configs();
    netsnmp_init_mib();
    read_configs();
}

void snmp_shutdown(const char *type)
{
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_SHUTDOWN, NULL);
    snmp_alarm_unregister_all();
    snmp_close_sessions();
    shutdown_mib();
    unregister_all_config_handlers();
    netsnmp_container_free_list();
    clear_sec_mod();
    clear_snmp_enum();
    netsnmp_clear_tdomain_list();
    clear_callback();
    clear_user_list();
    shutdown_snmp_logging();
    netsnmp_ds_shutdown();
    ns_init_done = 0;
    (void)type;
}

void snmp_store(const char *type)
{
    snmp_save_persistent(type);
    snmp_call_callbacks(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_STORE_DATA, NULL);
    snmp_clean_persistent(type);
}

void snmp_store_needed(const char *type)
{
    (void)type;
    ns_store_needed = 1;
}

void snmp_store_if_needed(void)
{
    if (!ns_store_needed) return;
    snmp_store(netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE));
    ns_store_needed = 0;
}

/* ------------------------------------------------------------------ cópia da sessão */
void snmp_sess_init(netsnmp_session *session)
{
    if (!session) return;
    memset(session, 0, sizeof(*session));
    session->remote_port = SNMP_DEFAULT_REMPORT;
    session->timeout = SNMP_DEFAULT_TIMEOUT;
    session->retries = SNMP_DEFAULT_RETRIES;
    session->version = SNMP_DEFAULT_VERSION;
    session->securityModel = SNMP_DEFAULT_SECMODEL;
    session->rcvMsgMaxSize = SNMP_MAX_MSG_SIZE;
    session->flags |= SNMP_FLAGS_DONT_PROBE;
}

static void ns_free_session(netsnmp_session *s)
{
    if (!s) return;
    free(s->peername);
    free(s->localname);
    free(s->community);
    free(s->contextEngineID);
    free(s->contextName);
    free(s->securityEngineID);
    free(s->securityName);
    free(s->securityAuthProto);
    free(s->securityPrivProto);
    free(s->securityAuthLocalKey);
    free(s->securityPrivLocalKey);
    free(s->paramName);
    free(s);
}

static int ns_hexkey(const char *hex, u_char *out, size_t *len)
{
    size_t n = 0;
    if (hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) hex += 2;
    while (hex[0] && hex[1] && n < *len) {
        if (!ns_isxdigit((unsigned char)hex[0]) || !ns_isxdigit((unsigned char)hex[1])) return 0;
        out[n++] = (u_char)((ns_hexval(hex[0]) << 4) | ns_hexval(hex[1]));
        hex += 2;
    }
    *len = n;
    return n > 0;
}

static struct mos_ns13_slist *ns_sess_copy(netsnmp_session *in)
{
    struct mos_ns13_slist *slp;
    netsnmp_session *s;
    const char *cp;
    in->s_snmp_errno = 0;
    in->s_errno = 0;
    slp = (struct mos_ns13_slist *)calloc(1, sizeof(*slp));
    if (!slp) {
        in->s_snmp_errno = SNMPERR_MALLOC;
        return NULL;
    }
    slp->internal = (struct mos_ns13_isess *)calloc(1, sizeof(struct mos_ns13_isess));
    s = (netsnmp_session *)malloc(sizeof(*s));
    if (!slp->internal || !s) {
        free(slp->internal);
        free(s);
        free(slp);
        in->s_snmp_errno = SNMPERR_MALLOC;
        return NULL;
    }
    memmove(s, in, sizeof(*s));
    slp->session = s;
    s->next = NULL;
    s->subsession = NULL;
    s->peername = mos_ns13_strdup(in->peername);
    s->localname = mos_ns13_strdup(in->localname);
    s->paramName = mos_ns13_strdup(in->paramName);
    s->community = NULL;
    s->contextEngineID = NULL;
    s->contextName = NULL;
    s->securityEngineID = NULL;
    s->securityName = NULL;
    s->securityAuthProto = NULL;
    s->securityPrivProto = NULL;
    s->securityAuthLocalKey = NULL;
    s->securityPrivLocalKey = NULL;
    s->transport_configuration = NULL;
    s->sessid = snmp_get_next_sessid();

    if (s->version == SNMP_DEFAULT_VERSION) {
        int v = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SNMPVERSION);
        /* sem -v, a biblioteca do macOS foi configurada com a versão 3 por padrão */
        if (v == NS_DS_SNMP_VERSION_1) s->version = SNMP_VERSION_1;
        else if (v) s->version = v;
        else s->version = SNMP_VERSION_3;
    }
    if (s->retries == SNMP_DEFAULT_RETRIES) s->retries = NS_DEF_RETRIES;
    if (s->timeout == SNMP_DEFAULT_TIMEOUT) s->timeout = NS_DEF_TIMEOUT;
    if (!s->rcvMsgMaxSize) s->rcvMsgMaxSize = SNMP_MAX_MSG_SIZE;
    if (!s->sndMsgMaxSize) s->sndMsgMaxSize = SNMP_MAX_MSG_SIZE;

    if (in->community && in->community_len) {
        s->community = (u_char *)mos_ns13_memdup(in->community, in->community_len);
        s->community_len = in->community_len;
    } else if ((cp = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_COMMUNITY)) != NULL) {
        s->community = (u_char *)mos_ns13_strdup(cp);
        s->community_len = strlen(cp);
    } else if (!netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_IGNORE_NO_COMMUNITY)) {
        s->community = (u_char *)mos_ns13_strdup(NS_DEF_COMMUNITY);
        s->community_len = strlen(NS_DEF_COMMUNITY);
    } else {
        s->community_len = 0;
    }

    if (in->contextEngineIDLen) s->contextEngineID = (u_char *)mos_ns13_memdup(in->contextEngineID, in->contextEngineIDLen);
    if (in->securityEngineIDLen) s->securityEngineID = (u_char *)mos_ns13_memdup(in->securityEngineID, in->securityEngineIDLen);
    else s->securityEngineIDLen = 0;
    if (!in->contextEngineIDLen && in->securityEngineIDLen) {
        s->contextEngineID = (u_char *)mos_ns13_memdup(in->securityEngineID, in->securityEngineIDLen);
        s->contextEngineIDLen = in->securityEngineIDLen;
    }
    if (in->contextName) {
        s->contextName = (char *)mos_ns13_memdup(in->contextName, in->contextNameLen + 1);
        if (s->contextName) s->contextName[in->contextNameLen] = 0;
    } else {
        cp = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_CONTEXT);
        s->contextName = mos_ns13_strdup(cp ? cp : SNMP_DEFAULT_CONTEXT);
        s->contextNameLen = strlen(s->contextName ? s->contextName : "");
    }
    if (in->securityName) {
        s->securityName = (char *)mos_ns13_memdup(in->securityName, in->securityNameLen + 1);
        if (s->securityName) s->securityName[in->securityNameLen] = 0;
    } else if ((cp = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECNAME)) != NULL) {
        s->securityName = mos_ns13_strdup(cp);
        s->securityNameLen = strlen(cp);
    } else {
        s->securityNameLen = 0;
    }
    if (in->securityAuthProto && in->securityAuthProtoLen) {
        s->securityAuthProto = (oid *)mos_ns13_memdup(in->securityAuthProto, in->securityAuthProtoLen * sizeof(oid));
    } else {
        const oid *d = get_default_authtype(&s->securityAuthProtoLen);
        s->securityAuthProto = (oid *)mos_ns13_memdup(d, s->securityAuthProtoLen * sizeof(oid));
    }
    if (in->securityPrivProto && in->securityPrivProtoLen) {
        s->securityPrivProto = (oid *)mos_ns13_memdup(in->securityPrivProto, in->securityPrivProtoLen * sizeof(oid));
    } else {
        const oid *d = get_default_privtype(&s->securityPrivProtoLen);
        s->securityPrivProto = (oid *)mos_ns13_memdup(d, s->securityPrivProtoLen * sizeof(oid));
    }
    if (in->securityAuthLocalKey && in->securityAuthLocalKeyLen)
        s->securityAuthLocalKey = (u_char *)mos_ns13_memdup(in->securityAuthLocalKey, in->securityAuthLocalKeyLen);
    if (in->securityPrivLocalKey && in->securityPrivLocalKeyLen)
        s->securityPrivLocalKey = (u_char *)mos_ns13_memdup(in->securityPrivLocalKey, in->securityPrivLocalKeyLen);

    if (s->version == SNMP_VERSION_3) {
        if (s->securityModel == SNMP_DEFAULT_SECMODEL) {
            int m = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECMODEL);
            s->securityModel = m ? m : SNMP_SEC_MODEL_USM;
        }
        if (!s->securityLevel) {
            int l = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECLEVEL);
            s->securityLevel = l ? l : SNMP_SEC_LEVEL_NOAUTH;
        }
        /* chaves: mestra em hexadecimal ou derivada da senha (RFC 3414 A.2) */
        if (s->securityAuthKeyLen == 0) {
            const char *hex = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_AUTHMASTERKEY);
            const char *pw = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_AUTHPASSPHRASE);
            if (!pw) pw = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PASSPHRASE);
            s->securityAuthKeyLen = USM_AUTH_KU_LEN;
            if (hex) {
                if (!ns_hexkey(hex, s->securityAuthKey, &s->securityAuthKeyLen)) s->securityAuthKeyLen = 0;
            } else if (pw) {
                if (generate_Ku(s->securityAuthProto, (u_int)s->securityAuthProtoLen, (const u_char *)pw, strlen(pw), s->securityAuthKey,
                                &s->securityAuthKeyLen) != SNMPERR_SUCCESS)
                    s->securityAuthKeyLen = 0;
            } else {
                s->securityAuthKeyLen = 0;
            }
        }
        if (s->securityPrivKeyLen == 0) {
            const char *hex = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRIVMASTERKEY);
            const char *pw = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRIVPASSPHRASE);
            if (!pw) pw = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PASSPHRASE);
            s->securityPrivKeyLen = USM_PRIV_KU_LEN;
            if (hex) {
                if (!ns_hexkey(hex, s->securityPrivKey, &s->securityPrivKeyLen)) s->securityPrivKeyLen = 0;
            } else if (pw) {
                if (generate_Ku(s->securityAuthProto, (u_int)s->securityAuthProtoLen, (const u_char *)pw, strlen(pw), s->securityPrivKey,
                                &s->securityPrivKeyLen) != SNMPERR_SUCCESS)
                    s->securityPrivKeyLen = 0;
            } else {
                s->securityPrivKeyLen = 0;
            }
        }
    }
    return slp;
}

static void ns_free_requests(struct mos_ns13_isess *isp)
{
    netsnmp_request_list *rp, *n;
    if (!isp) return;
    for (rp = isp->requests; rp; rp = n) {
        n = rp->next_request;
        snmp_free_pdu(rp->pdu);
        free(rp);
    }
    isp->requests = isp->requestsEnd = NULL;
}

/* ------------------------------------------------------------------ abrir e fechar */
int netsnmp_sess_config_transport(struct netsnmp_container_s *transport_configuration, struct netsnmp_transport_s *transport)
{
    netsnmp_iterator *it;
    netsnmp_transport_config *cfg;
    int rc = SNMPERR_SUCCESS;
    if (!transport_configuration || !transport) return SNMPERR_SUCCESS;
    if (!transport->f_config) return SNMPERR_TRANSPORT_NO_CONFIG;
    it = CONTAINER_ITERATOR(transport_configuration);
    if (!it) return SNMPERR_GENERR;
    for (cfg = (netsnmp_transport_config *)ITERATOR_FIRST(it); cfg; cfg = (netsnmp_transport_config *)ITERATOR_NEXT(it)) {
        if (transport->f_config(transport, cfg->key, cfg->value) != SNMPERR_SUCCESS) {
            rc = SNMPERR_TRANSPORT_CONFIG_ERROR;
            break;
        }
    }
    ITERATOR_RELEASE(it);
    return rc;
}

int netsnmp_sess_config_and_open_transport(netsnmp_session *in_session, struct netsnmp_transport_s *transport)
{
    int rc;
    if (!transport) return SNMPERR_GENERR;
    if (transport->flags & NETSNMP_TRANSPORT_FLAG_OPENED) return SNMPERR_SUCCESS;
    if (in_session && in_session->transport_configuration) {
        rc = netsnmp_sess_config_transport(in_session->transport_configuration, transport);
        if (rc != SNMPERR_SUCCESS) {
            in_session->s_snmp_errno = rc;
            in_session->s_errno = 0;
            return rc;
        }
    }
    if (transport->f_open) transport = transport->f_open(transport);
    if (!transport) {
        if (in_session) {
            in_session->s_snmp_errno = SNMPERR_TRANSPORT_NO_CONFIG;
            in_session->s_errno = 0;
        }
        return SNMPERR_TRANSPORT_NO_CONFIG;
    }
    transport->flags |= NETSNMP_TRANSPORT_FLAG_OPENED;
    return SNMPERR_SUCCESS;
}

int snmp_sess_close(void *sessp);

/* descobre o engineID do agente antes do primeiro pedido v3 */
static int ns_engineid_probe(struct mos_ns13_slist *slp, netsnmp_session *in_session)
{
    netsnmp_session *s = slp->session;
    struct snmp_secmod_def *sptr;
    if (s->version != SNMP_VERSION_3) return 1;
    if (s->securityEngineIDLen == 0 && !(s->flags & SNMP_FLAGS_DONT_PROBE) && s->isAuthoritative != SNMP_SESS_AUTHORITATIVE) {
        sptr = find_sec_mod(s->securityModel);
        if (!sptr) {
            in_session->s_snmp_errno = SNMPERR_UNKNOWN_SEC_MODEL;
            snmp_errno = SNMPERR_UNKNOWN_SEC_MODEL;
            return 0;
        }
        if (sptr->probe_engineid) {
            int rc = sptr->probe_engineid(slp, in_session);
            if (rc) return 0;
        }
    }
    if (s->securityEngineIDLen && !s->contextEngineIDLen) {
        s->contextEngineID = (u_char *)mos_ns13_memdup(s->securityEngineID, s->securityEngineIDLen);
        if (s->contextEngineID) s->contextEngineIDLen = s->securityEngineIDLen;
    }
    if (s->securityModel == SNMP_SEC_MODEL_USM && s->securityEngineIDLen && create_user_from_session(s) != SNMPERR_SUCCESS) {
        in_session->s_snmp_errno = SNMPERR_UNKNOWN_USER_NAME;
        snmp_errno = SNMPERR_UNKNOWN_USER_NAME;
        return 0;
    }
    return 1;
}

void *snmp_sess_add_ex(netsnmp_session *in_session, struct netsnmp_transport_s *transport,
                       int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                       int (*fparse)(netsnmp_session *, struct snmp_pdu *, u_char *, size_t),
                       int (*fpost_parse)(netsnmp_session *, struct snmp_pdu *, int),
                       int (*fbuild)(netsnmp_session *, struct snmp_pdu *, u_char *, size_t *),
                       int (*frbuild)(netsnmp_session *, struct snmp_pdu *, u_char **, size_t *, size_t *),
                       int (*fcheck)(u_char *, size_t), netsnmp_pdu *(*fcreate_pdu)(struct netsnmp_transport_s *, void *, size_t))
{
    struct mos_ns13_slist *slp;
    if (!transport) return NULL;
    if (!in_session) {
        if (transport->f_close) transport->f_close(transport);
        netsnmp_transport_free(transport);
        return NULL;
    }
    if (!(transport->flags & NETSNMP_TRANSPORT_FLAG_OPENED) &&
        netsnmp_sess_config_and_open_transport(in_session, transport) != SNMPERR_SUCCESS) {
        snmp_errno = in_session->s_snmp_errno;
        netsnmp_transport_free(transport);
        return NULL;
    }
    if (transport->f_setup_session && transport->f_setup_session(transport, in_session) != SNMPERR_SUCCESS) {
        if (transport->f_close) transport->f_close(transport);
        netsnmp_transport_free(transport);
        return NULL;
    }
    slp = ns_sess_copy(in_session);
    if (!slp) {
        if (transport->f_close) transport->f_close(transport);
        netsnmp_transport_free(transport);
        return NULL;
    }
    slp->transport = transport;
    slp->internal->hook_pre = fpre_parse;
    slp->internal->hook_parse = fparse;
    slp->internal->hook_post = fpost_parse;
    slp->internal->hook_build = fbuild;
    slp->internal->hook_realloc_build = frbuild;
    slp->internal->check_packet = fcheck;
    slp->internal->hook_create_pdu = fcreate_pdu;
    if (transport->msgMaxSize && slp->session->rcvMsgMaxSize > transport->msgMaxSize) slp->session->rcvMsgMaxSize = transport->msgMaxSize;
    if (transport->msgMaxSize && slp->session->sndMsgMaxSize > transport->msgMaxSize) slp->session->sndMsgMaxSize = transport->msgMaxSize;
    if (transport->flags & NETSNMP_TRANSPORT_FLAG_STREAM) slp->session->flags |= SNMP_FLAGS_STREAM_SOCKET;
    if (transport->flags & NETSNMP_TRANSPORT_FLAG_LISTEN) slp->session->flags |= SNMP_FLAGS_LISTENING;
    if (!ns_engineid_probe(slp, in_session)) {
        snmp_sess_close(slp);
        return NULL;
    }
    slp->session->flags &= ~SNMP_FLAGS_DONT_PROBE;
    return slp;
}

void *snmp_sess_add(netsnmp_session *in_session, struct netsnmp_transport_s *transport,
                    int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                    int (*fpost_parse)(netsnmp_session *, netsnmp_pdu *, int))
{
    return snmp_sess_add_ex(in_session, transport, fpre_parse, NULL, fpost_parse, NULL, NULL, NULL, NULL);
}

static void ns_link(struct mos_ns13_slist *slp)
{
    slp->next = ns_Sessions;
    ns_Sessions = slp;
}

netsnmp_session *snmp_add_full(netsnmp_session *in_session, struct netsnmp_transport_s *transport,
                               int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                               int (*fparse)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t),
                               int (*fpost_parse)(netsnmp_session *, netsnmp_pdu *, int),
                               int (*fbuild)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t *),
                               int (*frbuild)(netsnmp_session *, netsnmp_pdu *, u_char **, size_t *, size_t *),
                               int (*fcheck)(u_char *, size_t), netsnmp_pdu *(*fcreate_pdu)(struct netsnmp_transport_s *, void *, size_t))
{
    struct mos_ns13_slist *slp =
        (struct mos_ns13_slist *)snmp_sess_add_ex(in_session, transport, fpre_parse, fparse, fpost_parse, fbuild, frbuild, fcheck, fcreate_pdu);
    if (!slp) return NULL;
    ns_link(slp);
    return slp->session;
}

netsnmp_session *snmp_add(netsnmp_session *in_session, struct netsnmp_transport_s *transport,
                          int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                          int (*fpost_parse)(netsnmp_session *, netsnmp_pdu *, int))
{
    return snmp_add_full(in_session, transport, fpre_parse, NULL, fpost_parse, NULL, NULL, NULL, NULL);
}

static netsnmp_transport *ns_open_transport(netsnmp_session *in)
{
    char buf[SPRINT_MAX_LEN];
    const char *peer = in->peername;
    if (in->local_port != 0 || (in->isAuthoritative == SNMP_SESS_AUTHORITATIVE && !peer)) {
        snprintf(buf, sizeof(buf), "%u", (unsigned)in->local_port);
        return netsnmp_tdomain_transport(peer ? peer : buf, 1, "udp");
    }
    if (peer && in->remote_port != SNMP_DEFAULT_REMPORT && !strchr(peer, ':')) {
        snprintf(buf, sizeof(buf), "%s:%u", peer, (unsigned)in->remote_port);
        peer = buf;
    }
    return netsnmp_tdomain_transport_full("snmp", peer ? peer : "localhost", 0, "udp", NULL);
}

void *snmp_sess_open(netsnmp_session *in_session)
{
    netsnmp_transport *t;
    if (!in_session) return NULL;
    in_session->s_snmp_errno = 0;
    in_session->s_errno = 0;
    t = ns_open_transport(in_session);
    if (!t) {
        in_session->s_snmp_errno = SNMPERR_BAD_ADDRESS;
        in_session->s_errno = errno;
        snmp_errno = SNMPERR_BAD_ADDRESS;
        snmp_set_detail(in_session->peername);
        return NULL;
    }
    return snmp_sess_add(in_session, t, NULL, NULL);
}

netsnmp_session *snmp_open(netsnmp_session *session)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)snmp_sess_open(session);
    if (!slp) return NULL;
    ns_link(slp);
    return slp->session;
}

netsnmp_session *snmp_open_ex(netsnmp_session *session, int (*fpre_parse)(netsnmp_session *, struct netsnmp_transport_s *, void *, int),
                              int (*fparse)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t),
                              int (*fpost_parse)(netsnmp_session *, netsnmp_pdu *, int),
                              int (*fbuild)(netsnmp_session *, netsnmp_pdu *, u_char *, size_t *),
                              int (*frbuild)(netsnmp_session *, netsnmp_pdu *, u_char **, size_t *, size_t *),
                              int (*fcheck)(u_char *, size_t))
{
    struct mos_ns13_slist *slp;
    netsnmp_transport *t;
    if (!session) return NULL;
    t = ns_open_transport(session);
    if (!t) {
        session->s_snmp_errno = SNMPERR_BAD_ADDRESS;
        session->s_errno = errno;
        snmp_errno = SNMPERR_BAD_ADDRESS;
        snmp_set_detail(session->peername);
        return NULL;
    }
    slp = (struct mos_ns13_slist *)snmp_sess_add_ex(session, t, fpre_parse, fparse, fpost_parse, fbuild, frbuild, fcheck, NULL);
    if (!slp) return NULL;
    ns_link(slp);
    return slp->session;
}

int snmp_sess_close(void *sessp)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    netsnmp_session *sub, *n;
    if (!slp) return 0;
    if (slp->session) {
        struct snmp_secmod_def *sptr = find_sec_mod(slp->session->securityModel);
        if (sptr && sptr->session_close) sptr->session_close(slp->session);
    }
    if (slp->internal) {
        ns_free_requests(slp->internal);
        free(slp->internal->packet);
        free(slp->internal);
        slp->internal = NULL;
    }
    if (slp->transport) {
        if (slp->transport->f_close) slp->transport->f_close(slp->transport);
        netsnmp_transport_free(slp->transport);
        slp->transport = NULL;
    }
    if (slp->session) {
        /* as subsessões (conexões aceitas num socket de escuta) vão junto */
        for (sub = slp->session->subsession; sub; sub = n) {
            void *ss = snmp_sess_pointer(sub);
            n = sub->next;
            if (ss) snmp_sess_close(ss);
        }
        ns_free_session(slp->session);
        slp->session = NULL;
    }
    free(slp);
    return 1;
}

int snmp_close(netsnmp_session *session)
{
    struct mos_ns13_slist *slp = NULL, *prev = NULL;
    if (!session) return 0;
    for (slp = ns_Sessions; slp; prev = slp, slp = slp->next)
        if (slp->session == session) break;
    if (!slp) return 0;
    if (prev) prev->next = slp->next;
    else ns_Sessions = slp->next;
    return snmp_sess_close(slp);
}

int snmp_close_sessions(void)
{
    while (ns_Sessions) {
        struct mos_ns13_slist *slp = ns_Sessions;
        ns_Sessions = slp->next;
        snmp_sess_close(slp);
    }
    return 1;
}

/* ------------------------------------------------------------------ acesso ao ponteiro opaco */
void *snmp_sess_pointer(netsnmp_session *session)
{
    struct mos_ns13_slist *slp;
    for (slp = ns_Sessions; slp; slp = slp->next)
        if (slp->session == session) return slp;
    snmp_errno = SNMPERR_BAD_SESSION;
    return NULL;
}

netsnmp_session *snmp_sess_session(void *sessp)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    return slp ? slp->session : NULL;
}

netsnmp_session *snmp_sess_session_lookup(void *sessp)
{
    struct mos_ns13_slist *slp;
    for (slp = ns_Sessions; slp; slp = slp->next)
        if (slp == sessp) return slp->session;
    return NULL;
}

struct netsnmp_transport_s *snmp_sess_transport(void *sessp)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    return slp ? slp->transport : NULL;
}

void snmp_sess_transport_set(void *sp, struct netsnmp_transport_s *t)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sp;
    if (slp) slp->transport = t;
}

void snmp_sess_error(void *sessp, int *clib_errorno, int *snmp_errorno, char **errstring)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    if (!slp) {
        if (clib_errorno) *clib_errorno = 0;
        if (snmp_errorno) *snmp_errorno = SNMPERR_BAD_SESSION;
        if (errstring) *errstring = mos_ns13_strdup(snmp_api_errstring(SNMPERR_BAD_SESSION));
        return;
    }
    snmp_error(slp->session, clib_errorno, snmp_errorno, errstring);
}

/* ------------------------------------------------------------------ montagem do pacote */
static const oid ns_default_enterprise[] = {1, 3, 6, 1, 4, 1, 3, 1, 1};

static int ns_prepare_pdu(netsnmp_session *session, netsnmp_pdu *pdu)
{
    if (pdu->version == SNMP_DEFAULT_VERSION) pdu->version = session->version;
    if (pdu->version == SNMP_DEFAULT_VERSION) {
        session->s_snmp_errno = SNMPERR_BAD_VERSION;
        return -1;
    }
    switch (pdu->command) {
    case SNMP_MSG_RESPONSE:
    case SNMP_MSG_REPORT:
        pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
        if (pdu->command == SNMP_MSG_REPORT && pdu->version == SNMP_VERSION_1) {
            session->s_snmp_errno = SNMPERR_V2_IN_V1;
            return -1;
        }
        break;
    case SNMP_MSG_TRAP2:
        pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
        /* passa para a checagem de versão */
    case SNMP_MSG_INFORM:
    case SNMP_MSG_GETBULK:
        if (pdu->version == SNMP_VERSION_1) {
            session->s_snmp_errno = SNMPERR_V2_IN_V1;
            return -1;
        }
        if (pdu->command == SNMP_MSG_GETBULK) {
            if (pdu->max_repetitions < 0) {
                session->s_snmp_errno = SNMPERR_BAD_REPETITIONS;
                return -1;
            }
            if (pdu->non_repeaters < 0) {
                session->s_snmp_errno = SNMPERR_BAD_REPEATERS;
                return -1;
            }
        }
        if (pdu->command != SNMP_MSG_TRAP2) pdu->flags |= UCD_MSG_FLAG_EXPECT_RESPONSE;
        break;
    case SNMP_MSG_TRAP:
        if (pdu->version != SNMP_VERSION_1) {
            session->s_snmp_errno = SNMPERR_V1_IN_V2;
            return -1;
        }
        pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
        if (!pdu->enterprise_length) {
            pdu->enterprise = (oid *)mos_ns13_memdup(ns_default_enterprise, sizeof(ns_default_enterprise));
            if (!pdu->enterprise) {
                session->s_snmp_errno = SNMPERR_MALLOC;
                return -1;
            }
            pdu->enterprise_length = sizeof(ns_default_enterprise) / sizeof(oid);
        }
        if (!pdu->agent_addr[0] && !pdu->agent_addr[1] && !pdu->agent_addr[2] && !pdu->agent_addr[3]) {
            in_addr_t a = get_myaddr();
            memcpy(pdu->agent_addr, &a, 4);
        }
        if (!pdu->time) pdu->time = (u_long)get_uptime();
        break;
    case SNMP_MSG_GET:
    case SNMP_MSG_GETNEXT:
    case SNMP_MSG_SET:
        pdu->flags |= UCD_MSG_FLAG_EXPECT_RESPONSE;
        break;
    default:
        session->s_snmp_errno = SNMPERR_UNKNOWN_PDU;
        return -1;
    }
    if (pdu->command != SNMP_MSG_TRAP && pdu->command != SNMP_MSG_GETBULK) {
        if (pdu->errstat == SNMP_DEFAULT_ERRSTAT) pdu->errstat = 0;
        if (pdu->errindex == SNMP_DEFAULT_ERRINDEX) pdu->errindex = 0;
    } else if (pdu->command == SNMP_MSG_GETBULK) {
        if (pdu->errstat == SNMP_DEFAULT_ERRSTAT) pdu->errstat = 0;
        if (pdu->errindex == SNMP_DEFAULT_ERRINDEX) pdu->errindex = 0;
    }
    if (pdu->version == SNMP_VERSION_1 || pdu->version == SNMP_VERSION_2c) {
        if (!pdu->community_len) {
            if (!session->community_len && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_IGNORE_NO_COMMUNITY) &&
                pdu->command != SNMP_MSG_RESPONSE) {
                session->s_snmp_errno = SNMPERR_BAD_COMMUNITY;
                return -1;
            }
            free(pdu->community);
            pdu->community = (u_char *)mos_ns13_memdup(session->community, session->community_len);
            pdu->community_len = pdu->community ? session->community_len : 0;
        }
        pdu->securityModel = pdu->version == SNMP_VERSION_1 ? SNMP_SEC_MODEL_SNMPv1 : SNMP_SEC_MODEL_SNMPv2c;
        pdu->securityLevel = SNMP_SEC_LEVEL_NOAUTH;
    } else if (pdu->version == SNMP_VERSION_3) {
        if (pdu->securityModel == SNMP_DEFAULT_SECMODEL || pdu->securityModel == 0) pdu->securityModel = session->securityModel;
        if (!pdu->securityLevel) pdu->securityLevel = session->securityLevel;
        if (!pdu->securityNameLen && session->securityNameLen) {
            pdu->securityName = (char *)mos_ns13_memdup(session->securityName, session->securityNameLen + 1);
            if (pdu->securityName) {
                pdu->securityName[session->securityNameLen] = 0;
                pdu->securityNameLen = session->securityNameLen;
            }
        }
        if (!pdu->securityEngineIDLen && session->securityEngineIDLen) {
            pdu->securityEngineID = (u_char *)mos_ns13_memdup(session->securityEngineID, session->securityEngineIDLen);
            if (pdu->securityEngineID) pdu->securityEngineIDLen = session->securityEngineIDLen;
        }
        if (!pdu->contextEngineIDLen) {
            const u_char *src = session->contextEngineIDLen ? session->contextEngineID : pdu->securityEngineID;
            size_t l = session->contextEngineIDLen ? session->contextEngineIDLen : pdu->securityEngineIDLen;
            if (l) {
                pdu->contextEngineID = (u_char *)mos_ns13_memdup(src, l);
                if (pdu->contextEngineID) pdu->contextEngineIDLen = l;
            }
        }
        if (!pdu->contextName) {
            pdu->contextName = mos_ns13_strdup(session->contextName ? session->contextName : "");
            pdu->contextNameLen = pdu->contextName ? strlen(pdu->contextName) : 0;
        }
        if (pdu->command != SNMP_MSG_RESPONSE && pdu->command != SNMP_MSG_REPORT && !pdu->securityNameLen &&
            pdu->securityModel == SNMP_SEC_MODEL_USM && !(session->flags & SNMP_FLAGS_DONT_PROBE) && session->securityEngineIDLen) {
            session->s_snmp_errno = SNMPERR_BAD_SEC_NAME;
            return -1;
        }
    } else {
        session->s_snmp_errno = SNMPERR_BAD_VERSION;
        return -1;
    }
    return 0;
}

/* monta de trás para frente; o pacote fica em *pkt + *pkt_len - *offset */
static int ns_build(netsnmp_session *session, netsnmp_pdu *pdu, u_char **pkt, size_t *pkt_len, size_t *offset)
{
    size_t start = *offset;
    long ver;
    if (ns_prepare_pdu(session, pdu) < 0) return -1;
    if (pdu->version == SNMP_VERSION_3) {
        int rc = snmpv3_packet_realloc_rbuild(pkt, pkt_len, offset, session, pdu, NULL, 0);
        if (rc != SNMPERR_SUCCESS && rc != 1) {
            if (!session->s_snmp_errno) session->s_snmp_errno = rc < 0 ? rc : SNMPERR_BAD_ASN1_BUILD;
            return -1;
        }
        return 0;
    }
    if (!snmp_pdu_realloc_rbuild(pkt, pkt_len, offset, pdu) ||
        !asn_realloc_rbuild_string(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), pdu->community,
                                   pdu->community_len)) {
        session->s_snmp_errno = SNMPERR_BAD_ASN1_BUILD;
        return -1;
    }
    ver = pdu->version;
    if (!asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &ver, sizeof(ver)) ||
        !asn_realloc_rbuild_sequence(pkt, pkt_len, offset, 1, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - start)) {
        session->s_snmp_errno = SNMPERR_BAD_ASN1_BUILD;
        return -1;
    }
    return 0;
}

/* devolve um buffer com o pacote pronto no início */
static u_char *ns_build_packet(struct mos_ns13_slist *slp, netsnmp_pdu *pdu, size_t *len)
{
    netsnmp_session *session = slp->session;
    struct mos_ns13_isess *isp = slp->internal;
    size_t pkt_len = SNMP_MAX_MSG_SIZE, offset = 0;
    u_char *pkt = (u_char *)malloc(pkt_len);
    if (!pkt) {
        session->s_snmp_errno = SNMPERR_MALLOC;
        return NULL;
    }
    if (isp->hook_realloc_build) {
        if (isp->hook_realloc_build(session, pdu, &pkt, &pkt_len, &offset) < 0) {
            free(pkt);
            if (!session->s_snmp_errno) session->s_snmp_errno = SNMPERR_BAD_ASN1_BUILD;
            return NULL;
        }
    } else if (isp->hook_build) {
        size_t l = pkt_len;
        if (isp->hook_build(session, pdu, pkt, &l) < 0) {
            free(pkt);
            if (!session->s_snmp_errno) session->s_snmp_errno = SNMPERR_BAD_ASN1_BUILD;
            return NULL;
        }
        /* o gancho devolve em l o tamanho do pacote que montou no início do buffer */
        *len = l;
        return pkt;
    } else if (ns_build(session, pdu, &pkt, &pkt_len, &offset) < 0) {
        free(pkt);
        return NULL;
    }
    memmove(pkt, pkt + pkt_len - offset, offset);
    *len = offset;
    return pkt;
}

static int ns_transmit(struct mos_ns13_slist *slp, netsnmp_pdu *pdu)
{
    netsnmp_session *session = slp->session;
    netsnmp_transport *t = slp->transport;
    size_t len = 0;
    int rc;
    u_char *pkt = ns_build_packet(slp, pdu, &len);
    if (!pkt) return -1;
    if (len > session->sndMsgMaxSize && session->sndMsgMaxSize) {
        free(pkt);
        session->s_snmp_errno = SNMPERR_TOO_LONG;
        return -1;
    }
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET)) {
        char *s = t->f_fmtaddr ? t->f_fmtaddr(t, pdu->transport_data, pdu->transport_data_length) : NULL;
        snmp_log(LOG_DEBUG, "\nSending %u bytes to %s\n", (unsigned)len, s ? s : "UNKNOWN");
        xdump(pkt, len, "");
        free(s);
    }
    rc = t->f_send(t, pkt, (int)len, &pdu->transport_data, &pdu->transport_data_length);
    free(pkt);
    if (rc < 0) {
        session->s_snmp_errno = SNMPERR_BAD_SENDTO;
        session->s_errno = errno;
        return -1;
    }
    snmp_increment_statistic(STAT_SNMPOUTPKTS);
    return 0;
}

int snmp_sess_async_send(void *sessp, netsnmp_pdu *pdu, netsnmp_callback callback, void *cb_data)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    netsnmp_session *session;
    struct mos_ns13_isess *isp;
    netsnmp_request_list *rp;
    long reqid;
    int expect;
    if (!slp || !slp->session || !slp->internal || !slp->transport) {
        snmp_errno = SNMPERR_BAD_SESSION;
        return 0;
    }
    session = slp->session;
    isp = slp->internal;
    session->s_snmp_errno = 0;
    session->s_errno = 0;
    if (!pdu) {
        session->s_snmp_errno = SNMPERR_NULL_PDU;
        return 0;
    }
    if (slp->transport->sock < 0) {
        session->s_snmp_errno = SNMPERR_BAD_SESSION;
        return 0;
    }
    if (ns_transmit(slp, pdu) < 0) {
        snmp_errno = session->s_snmp_errno;
        return 0;
    }
    reqid = pdu->reqid;
    expect = (pdu->flags & UCD_MSG_FLAG_EXPECT_RESPONSE) != 0;
    if (!expect) {
        snmp_free_pdu(pdu);
        return reqid ? (int)reqid : 1;
    }
    rp = (netsnmp_request_list *)calloc(1, sizeof(*rp));
    if (!rp) {
        session->s_snmp_errno = SNMPERR_MALLOC;
        return 0;
    }
    rp->pdu = pdu;
    rp->request_id = pdu->reqid;
    rp->message_id = pdu->msgid;
    rp->callback = callback ? callback : session->callback;
    rp->cb_data = callback ? cb_data : session->callback_magic;
    rp->retries = 0;
    rp->timeout = (u_long)session->timeout;
    rp->session = session;
    mos_ns13_now(&rp->time);
    rp->expire = rp->time;
    rp->expire.tv_sec += (long)(rp->timeout / 1000000UL);
    rp->expire.tv_usec += (long)(rp->timeout % 1000000UL);
    if (rp->expire.tv_usec >= 1000000) {
        rp->expire.tv_sec++;
        rp->expire.tv_usec -= 1000000;
    }
    if (isp->requestsEnd) isp->requestsEnd->next_request = rp;
    else isp->requests = rp;
    isp->requestsEnd = rp;
    return (int)reqid;
}

int snmp_sess_send(void *sessp, netsnmp_pdu *pdu) { return snmp_sess_async_send(sessp, pdu, NULL, NULL); }

int snmp_async_send(netsnmp_session *session, netsnmp_pdu *pdu, netsnmp_callback callback, void *cb_data)
{
    void *sessp = snmp_sess_pointer(session);
    if (!sessp) {
        if (session) session->s_snmp_errno = SNMPERR_BAD_SESSION;
        return 0;
    }
    return snmp_sess_async_send(sessp, pdu, callback, cb_data);
}

int snmp_send(netsnmp_session *session, netsnmp_pdu *pdu) { return snmp_async_send(session, pdu, NULL, NULL); }

/* ------------------------------------------------------------------ recepção */
static void ns_remove_request(struct mos_ns13_isess *isp, netsnmp_request_list *rp, netsnmp_request_list *prev)
{
    if (prev) prev->next_request = rp->next_request;
    else isp->requests = rp->next_request;
    if (isp->requestsEnd == rp) isp->requestsEnd = prev;
    snmp_free_pdu(rp->pdu);
    free(rp);
}

static int ns_parse(struct mos_ns13_slist *slp, netsnmp_session *session, netsnmp_pdu *pdu, u_char *data, size_t length)
{
    u_char type;
    long ver = 0;
    size_t l = length;
    u_char *p;
    int rc;
    snmp_increment_statistic(STAT_SNMPINPKTS);
    p = asn_parse_sequence(data, &l, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "version");
    if (p) p = asn_parse_int(p, &l, &type, &ver, sizeof(ver));
    if (!p) {
        snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
        return SNMPERR_BAD_VERSION;
    }
    if (ver == SNMP_VERSION_1 || ver == SNMP_VERSION_2c) {
        u_char community[COMMUNITY_MAX_LEN];
        size_t clen = sizeof(community);
        l = length;
        p = snmp_comstr_parse(data, &l, community, &clen, &ver);
        if (!p) {
            snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
            return SNMPERR_BAD_PARSE;
        }
        pdu->version = ver;
        pdu->community = (u_char *)mos_ns13_memdup(community, clen ? clen : 1);
        pdu->community_len = clen;
        pdu->securityModel = ver == SNMP_VERSION_1 ? SNMP_SEC_MODEL_SNMPv1 : SNMP_SEC_MODEL_SNMPv2c;
        pdu->securityLevel = SNMP_SEC_LEVEL_NOAUTH;
        if (snmp_pdu_parse(pdu, p, &l) != 0) {
            snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
            return SNMPERR_BAD_PARSE;
        }
        if (session->version != SNMP_DEFAULT_VERSION && session->version != ver && session->isAuthoritative != SNMP_SESS_AUTHORITATIVE) {
            snmp_increment_statistic(STAT_SNMPINBADVERSIONS);
            return SNMPERR_BAD_VERSION;
        }
        return SNMPERR_SUCCESS;
    }
    if (ver == SNMP_VERSION_3) {
        l = length;
        rc = snmpv3_parse(pdu, data, &l, NULL, session);
        if (rc != SNMPERR_SUCCESS && session->isAuthoritative == SNMP_SESS_AUTHORITATIVE && (pdu->flags & SNMP_MSG_FLAG_RPRT_BIT) &&
            rc != SNMPERR_ASN_PARSE_ERR && rc != SNMPERR_BAD_PARSE) {
            /* o agente responde com Report quando a mensagem pede (RFC 3412 7.2) */
            netsnmp_pdu *rpt = snmp_clone_pdu(pdu);
            if (rpt && snmpv3_make_report(rpt, rc) == SNMPERR_SUCCESS) {
                if (!snmp_sess_send(slp, rpt)) snmp_free_pdu(rpt);
            } else if (rpt) {
                snmp_free_pdu(rpt);
            }
        }
        return rc;
    }
    snmp_increment_statistic(STAT_SNMPINBADVERSIONS);
    return SNMPERR_BAD_VERSION;
}

static void ns_resend(struct mos_ns13_slist *slp, netsnmp_request_list *rp)
{
    struct timeval now;
    rp->retries++;
    if (ns_transmit(slp, rp->pdu) < 0) return;
    mos_ns13_now(&now);
    rp->time = now;
    rp->expire = now;
    rp->expire.tv_sec += (long)(rp->timeout / 1000000UL);
    rp->expire.tv_usec += (long)(rp->timeout % 1000000UL);
    if (rp->expire.tv_usec >= 1000000) {
        rp->expire.tv_sec++;
        rp->expire.tv_usec -= 1000000;
    }
}

static int ns_process_packet(struct mos_ns13_slist *slp, void *opaque, int olength, u_char *packet, size_t length)
{
    netsnmp_session *sp = slp->session;
    struct mos_ns13_isess *isp = slp->internal;
    netsnmp_transport *t = slp->transport;
    netsnmp_pdu *pdu;
    netsnmp_request_list *rp, *prev = NULL;
    int ret, handled = 0;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET)) {
        char *s = t->f_fmtaddr ? t->f_fmtaddr(t, opaque, olength) : NULL;
        snmp_log(LOG_DEBUG, "\nReceived %u byte packet from %s\n", (unsigned)length, s ? s : "UNKNOWN");
        xdump(packet, length, "");
        free(s);
    }
    if (isp->hook_pre && !isp->hook_pre(sp, t, opaque, olength)) {
        free(opaque);
        return -1;
    }
    if (isp->hook_create_pdu) {
        pdu = isp->hook_create_pdu(t, opaque, (size_t)olength);
    } else {
        pdu = (netsnmp_pdu *)calloc(1, sizeof(*pdu));
        if (pdu) {
            pdu->transport_data = opaque;
            pdu->transport_data_length = olength;
            pdu->tDomain = t->domain;
            pdu->tDomainLen = (size_t)t->domain_length;
        }
    }
    if (!pdu) {
        free(opaque);
        sp->s_snmp_errno = SNMPERR_MALLOC;
        return -1;
    }
    if (isp->hook_parse) ret = isp->hook_parse(sp, pdu, packet, length);
    else ret = ns_parse(slp, sp, pdu, packet, length);
    if (isp->hook_post && !isp->hook_post(sp, pdu, ret)) ret = SNMPERR_ASN_PARSE_ERR;
    if (ret != SNMPERR_SUCCESS) {
        sp->s_snmp_errno = ret;
        snmp_free_pdu(pdu);
        return -1;
    }
    if (pdu->flags & UCD_MSG_FLAG_RESPONSE_PDU) {
        for (rp = isp->requests; rp; prev = rp, rp = rp->next_request) {
            int match = pdu->version == SNMP_VERSION_3 ? rp->message_id == pdu->msgid : rp->request_id == pdu->reqid;
            if (!match) continue;
            if (pdu->command == SNMP_MSG_REPORT) {
                int rt = snmpv3_get_report_type(pdu);
                if ((rt == SNMPERR_NOT_IN_TIME_WINDOW || rt == SNMPERR_UNKNOWN_ENG_ID) && rp->retries <= sp->retries) {
                    /* o parse já guardou o tempo e o engineID novos: manda de novo */
                    if (rt == SNMPERR_UNKNOWN_ENG_ID && pdu->securityEngineIDLen && !sp->securityEngineIDLen) {
                        sp->securityEngineID = (u_char *)mos_ns13_memdup(pdu->securityEngineID, pdu->securityEngineIDLen);
                        sp->securityEngineIDLen = sp->securityEngineID ? pdu->securityEngineIDLen : 0;
                        free(rp->pdu->securityEngineID);
                        rp->pdu->securityEngineID = (u_char *)mos_ns13_memdup(pdu->securityEngineID, pdu->securityEngineIDLen);
                        rp->pdu->securityEngineIDLen = rp->pdu->securityEngineID ? pdu->securityEngineIDLen : 0;
                        if (!rp->pdu->contextEngineIDLen) {
                            rp->pdu->contextEngineID = (u_char *)mos_ns13_memdup(pdu->securityEngineID, pdu->securityEngineIDLen);
                            rp->pdu->contextEngineIDLen = rp->pdu->contextEngineID ? pdu->securityEngineIDLen : 0;
                        }
                        if (rt == SNMPERR_UNKNOWN_ENG_ID && sp->securityModel == SNMP_SEC_MODEL_USM) create_user_from_session(sp);
                    }
                    ns_resend(slp, rp);
                    handled = 1;
                    break;
                }
            }
            if (rp->callback) {
                handled = rp->callback(NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE, sp, (int)pdu->reqid, pdu, rp->cb_data);
            } else {
                handled = 1;
            }
            if (handled) ns_remove_request(isp, rp, prev);
            break;
        }
    } else if (sp->callback) {
        handled = sp->callback(NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE, sp, (int)pdu->reqid, pdu, sp->callback_magic);
    }
    if (!handled) snmp_increment_statistic(STAT_SNMPUNKNOWNPDUHANDLERS);
    snmp_free_pdu(pdu);
    return 0;
}

static int ns_sess_read(struct mos_ns13_slist *slp, netsnmp_large_fd_set *fdset)
{
    netsnmp_session *sp = slp ? slp->session : NULL;
    struct mos_ns13_isess *isp = slp ? slp->internal : NULL;
    netsnmp_transport *t = slp ? slp->transport : NULL;
    void *opaque = NULL;
    int olength = 0, length;
    u_char *rxbuf;
    if (!sp || !isp || !t || t->sock < 0) return 0;
    if (fdset && !netsnmp_large_fd_is_set(t->sock, fdset)) return 0;
    sp->s_snmp_errno = 0;
    sp->s_errno = 0;
    if ((t->flags & NETSNMP_TRANSPORT_FLAG_LISTEN) && (t->flags & NETSNMP_TRANSPORT_FLAG_STREAM)) {
        /* conexão nova: vira subsessão com os mesmos ganchos */
        int nfd = t->f_accept ? t->f_accept(t) : -1;
        netsnmp_transport *nt;
        struct mos_ns13_slist *nslp;
        if (nfd < 0) {
            sp->s_snmp_errno = SNMPERR_BAD_RECVFROM;
            sp->s_errno = errno;
            return -1;
        }
        nt = netsnmp_transport_copy(t);
        if (!nt) {
            close(nfd);
            return -1;
        }
        nt->sock = nfd;
        nt->flags &= ~NETSNMP_TRANSPORT_FLAG_LISTEN;
        nslp = (struct mos_ns13_slist *)snmp_sess_add_ex(sp, nt, isp->hook_pre, isp->hook_parse, isp->hook_post, isp->hook_build,
                                                         isp->hook_realloc_build, isp->check_packet, isp->hook_create_pdu);
        if (nslp) {
            nslp->session->flags &= ~SNMP_FLAGS_LISTENING;
            nslp->session->flags |= SNMP_FLAGS_SUBSESSION;
            nslp->session->next = sp->subsession;
            sp->subsession = nslp->session;
            ns_link(nslp);
            if (sp->callback) sp->callback(NETSNMP_CALLBACK_OP_CONNECT, nslp->session, 0, NULL, sp->callback_magic);
        }
        return 0;
    }
    rxbuf = (u_char *)malloc(NS_RXBUF);
    if (!rxbuf) {
        sp->s_snmp_errno = SNMPERR_MALLOC;
        return -1;
    }
    length = t->f_recv(t, rxbuf, NS_RXBUF, &opaque, &olength);
    if (length <= 0) {
        free(rxbuf);
        free(opaque);
        if (t->flags & NETSNMP_TRANSPORT_FLAG_STREAM) {
            /* a outra ponta fechou */
            if (sp->callback) sp->callback(NETSNMP_CALLBACK_OP_DISCONNECT, sp, 0, NULL, sp->callback_magic);
            if (t->f_close) t->f_close(t);
            return -1;
        }
        if (length < 0) {
            sp->s_snmp_errno = SNMPERR_BAD_RECVFROM;
            sp->s_errno = errno;
        }
        return length < 0 ? -1 : 0;
    }
    if (t->flags & NETSNMP_TRANSPORT_FLAG_STREAM) {
        /* junta os pedaços e separa as mensagens BER inteiras */
        int rc = 0;
        if (isp->packet_len + (size_t)length > isp->packet_size) {
            size_t ns = isp->packet_len + (size_t)length + 1024;
            u_char *np = (u_char *)realloc(isp->packet, ns);
            if (!np) {
                free(rxbuf);
                free(opaque);
                return -1;
            }
            isp->packet = np;
            isp->packet_size = ns;
        }
        memcpy(isp->packet + isp->packet_len, rxbuf, (size_t)length);
        isp->packet_len += (size_t)length;
        free(rxbuf);
        while (isp->packet_len > 0) {
            int need = isp->check_packet ? isp->check_packet(isp->packet, isp->packet_len) : asn_check_packet(isp->packet, isp->packet_len);
            void *op2;
            if (need < 0) {
                isp->packet_len = 0;
                rc = -1;
                break;
            }
            if (need == 0 || (size_t)need > isp->packet_len) break;
            op2 = opaque ? mos_ns13_memdup(opaque, (size_t)olength) : NULL;
            ns_process_packet(slp, op2, op2 ? olength : 0, isp->packet, (size_t)need);
            /* o callback pode ter fechado a sessão */
            if (!slp->internal) break;
            memmove(isp->packet, isp->packet + need, isp->packet_len - (size_t)need);
            isp->packet_len -= (size_t)need;
        }
        free(opaque);
        return rc;
    }
    length = ns_process_packet(slp, opaque, olength, rxbuf, (size_t)length);
    free(rxbuf);
    return length;
}

int snmp_sess_read2(void *sessp, netsnmp_large_fd_set *fdset)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    int rc;
    if (!slp) return 0;
    rc = ns_sess_read(slp, fdset);
    if (slp->session && slp->session->s_snmp_errno) snmp_errno = slp->session->s_snmp_errno;
    return rc;
}

int snmp_sess_read(void *sessp, fd_set *fdset)
{
    netsnmp_large_fd_set lfs;
    int rc;
    netsnmp_large_fd_set_init(&lfs, FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&lfs, fdset);
    rc = snmp_sess_read2(sessp, &lfs);
    netsnmp_large_fd_set_cleanup(&lfs);
    return rc;
}

void snmp_read2(netsnmp_large_fd_set *fdset)
{
    struct mos_ns13_slist *slp, *next;
    for (slp = ns_Sessions; slp; slp = next) {
        next = slp->next;
        snmp_sess_read2(slp, fdset);
    }
}

void snmp_read(fd_set *fdset)
{
    netsnmp_large_fd_set lfs;
    netsnmp_large_fd_set_init(&lfs, FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&lfs, fdset);
    snmp_read2(&lfs);
    netsnmp_large_fd_set_cleanup(&lfs);
}

/* ------------------------------------------------------------------ select e tempo de espera */
static int ns_tv_lt(const struct timeval *a, const struct timeval *b)
{
    return a->tv_sec < b->tv_sec || (a->tv_sec == b->tv_sec && a->tv_usec < b->tv_usec);
}

static int ns_select_one(struct mos_ns13_slist *slp, int *numfds, netsnmp_large_fd_set *fdset, struct timeval *earliest, int *have)
{
    netsnmp_request_list *rp;
    if (!slp->transport || slp->transport->sock < 0 || !slp->internal) return 0;
    netsnmp_large_fd_setfd(slp->transport->sock, fdset);
    if (slp->transport->sock + 1 > *numfds) *numfds = slp->transport->sock + 1;
    for (rp = slp->internal->requests; rp; rp = rp->next_request)
        if (!*have || ns_tv_lt(&rp->expire, earliest)) {
            *earliest = rp->expire;
            *have = 1;
        }
    return 1;
}

static int ns_select_info(struct mos_ns13_slist *only, int *numfds, netsnmp_large_fd_set *fdset, struct timeval *timeout, int *block, int flags)
{
    struct mos_ns13_slist *slp;
    struct timeval earliest = {0, 0}, now, delta;
    int have = 0, active = 0;
    if (only) {
        active += ns_select_one(only, numfds, fdset, &earliest, &have);
    } else {
        for (slp = ns_Sessions; slp; slp = slp->next) active += ns_select_one(slp, numfds, fdset, &earliest, &have);
    }
    mos_ns13_now(&now);
    if (have) {
        delta.tv_sec = earliest.tv_sec - now.tv_sec;
        delta.tv_usec = earliest.tv_usec - now.tv_usec;
        if (delta.tv_usec < 0) {
            delta.tv_sec--;
            delta.tv_usec += 1000000;
        }
        if (delta.tv_sec < 0) {
            delta.tv_sec = 0;
            delta.tv_usec = 0;
        }
    }
    if (!(flags & NETSNMP_SELECT_NOALARMS)) {
        struct timeval ad;
        if (get_next_alarm_delay_time(&ad) && (!have || ns_tv_lt(&ad, &delta))) {
            delta = ad;
            have = 1;
        }
    }
    if (!have) {
        *block = 1;
        return active;
    }
    if (*block || ns_tv_lt(&delta, timeout)) *timeout = delta;
    *block = 0;
    return active;
}

int snmp_sess_select_info2_flags(void *sessp, int *numfds, netsnmp_large_fd_set *fdset, struct timeval *timeout, int *block, int flags)
{
    if (!sessp) return 0;
    return ns_select_info((struct mos_ns13_slist *)sessp, numfds, fdset, timeout, block, flags);
}

int snmp_sess_select_info2(void *sessp, int *numfds, netsnmp_large_fd_set *fdset, struct timeval *timeout, int *block)
{
    return snmp_sess_select_info2_flags(sessp, numfds, fdset, timeout, block, NETSNMP_SELECT_NOFLAGS);
}

int snmp_sess_select_info_flags(void *sessp, int *numfds, fd_set *fdset, struct timeval *timeout, int *block, int flags)
{
    netsnmp_large_fd_set lfs;
    int rc;
    netsnmp_large_fd_set_init(&lfs, FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&lfs, fdset);
    rc = snmp_sess_select_info2_flags(sessp, numfds, &lfs, timeout, block, flags);
    if (netsnmp_copy_large_fd_set_to_fd_set(fdset, &lfs) < 0) snmp_log(LOG_ERR, "Use snmp_sess_select_info2() for processing large file descriptors\n");
    netsnmp_large_fd_set_cleanup(&lfs);
    return rc;
}

int snmp_sess_select_info(void *sessp, int *numfds, fd_set *fdset, struct timeval *timeout, int *block)
{
    return snmp_sess_select_info_flags(sessp, numfds, fdset, timeout, block, NETSNMP_SELECT_NOFLAGS);
}

int snmp_select_info2(int *numfds, netsnmp_large_fd_set *fdset, struct timeval *timeout, int *block)
{
    return ns_select_info(NULL, numfds, fdset, timeout, block, NETSNMP_SELECT_NOFLAGS);
}

int snmp_select_info(int *numfds, fd_set *fdset, struct timeval *timeout, int *block)
{
    netsnmp_large_fd_set lfs;
    int rc;
    netsnmp_large_fd_set_init(&lfs, FD_SETSIZE);
    netsnmp_copy_fd_set_to_large_fd_set(&lfs, fdset);
    rc = snmp_select_info2(numfds, &lfs, timeout, block);
    if (netsnmp_copy_large_fd_set_to_fd_set(fdset, &lfs) < 0) snmp_log(LOG_ERR, "Use snmp_select_info2() for processing large file descriptors\n");
    netsnmp_large_fd_set_cleanup(&lfs);
    return rc;
}

void snmp_sess_timeout(void *sessp)
{
    struct mos_ns13_slist *slp = (struct mos_ns13_slist *)sessp;
    netsnmp_request_list *rp, *prev = NULL, *next;
    struct timeval now;
    if (!slp || !slp->internal || !slp->session) return;
    mos_ns13_now(&now);
    for (rp = slp->internal->requests; rp; rp = next) {
        next = rp->next_request;
        if (ns_tv_lt(&now, &rp->expire)) {
            prev = rp;
            continue;
        }
        if (rp->retries >= slp->session->retries) {
            /* esgotou: avisa pelo callback e tira da lista */
            if (rp->callback)
                rp->callback(NETSNMP_CALLBACK_OP_TIMED_OUT, slp->session, (int)rp->pdu->reqid, rp->pdu, rp->cb_data);
            if (!slp->internal) return;
            ns_remove_request(slp->internal, rp, prev);
        } else {
            ns_resend(slp, rp);
            prev = rp;
        }
    }
}

void snmp_timeout(void)
{
    struct mos_ns13_slist *slp, *next;
    for (slp = ns_Sessions; slp; slp = next) {
        next = slp->next;
        snmp_sess_timeout(slp);
    }
}

/* ------------------------------------------------------------------ resposta síncrona */
struct ns_synch_state {
    int waiting;
    int status;
    int reqid;
    netsnmp_pdu *pdu;
};

static int ns_synch_input(int op, netsnmp_session *session, int reqid, netsnmp_pdu *pdu, void *magic)
{
    struct ns_synch_state *st = (struct ns_synch_state *)magic;
    if (!st || reqid != st->reqid) {
        if (!(pdu && pdu->command == SNMP_MSG_REPORT && st)) return 0;
    }
    st->waiting = 0;
    if (op == NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE && pdu) {
        if (pdu->command == SNMP_MSG_REPORT) {
            int rt = snmpv3_get_report_type(pdu);
            st->pdu = NULL;
            st->status = STAT_ERROR;
            session->s_snmp_errno = rt;
            snmp_errno = rt;
        } else if (pdu->command == SNMP_MSG_RESPONSE) {
            st->pdu = snmp_clone_pdu(pdu);
            st->status = STAT_SUCCESS;
            session->s_snmp_errno = SNMPERR_SUCCESS;
        } else {
            st->status = STAT_ERROR;
            session->s_snmp_errno = SNMPERR_PROTOCOL;
        }
    } else if (op == NETSNMP_CALLBACK_OP_TIMED_OUT) {
        st->pdu = NULL;
        st->status = STAT_TIMEOUT;
        session->s_snmp_errno = SNMPERR_TIMEOUT;
        snmp_errno = SNMPERR_TIMEOUT;
    } else if (op == NETSNMP_CALLBACK_OP_DISCONNECT) {
        st->pdu = NULL;
        st->status = STAT_ERROR;
        session->s_snmp_errno = SNMPERR_ABORT;
        snmp_errno = SNMPERR_ABORT;
    }
    return 1;
}

static int ns_synch_wait(void *sessp, netsnmp_session *ss, netsnmp_pdu *pdu, netsnmp_pdu **response, snmp_callback cb)
{
    struct ns_synch_state st;
    netsnmp_callback cbsav = ss->callback;
    void *cbmagsav = ss->callback_magic;
    memset(&st, 0, sizeof(st));
    if (response) *response = NULL;
    ss->callback = cb;
    ss->callback_magic = &st;
    st.reqid = sessp ? snmp_sess_send(sessp, pdu) : snmp_send(ss, pdu);
    if (st.reqid == 0) {
        snmp_free_pdu(pdu);
        ss->callback = cbsav;
        ss->callback_magic = cbmagsav;
        return STAT_ERROR;
    }
    st.waiting = 1;
    st.status = STAT_ERROR;
    while (st.waiting) {
        netsnmp_large_fd_set fdset;
        struct timeval tv = {0, 0};
        int numfds = 0, block = 1, count;
        netsnmp_large_fd_set_init(&fdset, FD_SETSIZE);
        if (sessp) snmp_sess_select_info2_flags(sessp, &numfds, &fdset, &tv, &block, NETSNMP_SELECT_NOALARMS);
        else snmp_select_info2(&numfds, &fdset, &tv, &block);
        if (block == 1) {
            /* nada pendente: não há o que esperar */
            netsnmp_large_fd_set_cleanup(&fdset);
            st.status = STAT_ERROR;
            ss->s_snmp_errno = SNMPERR_GENERR;
            break;
        }
        count = net_snmp_large_fd_set_select(numfds, &fdset, NULL, NULL, &tv);
        if (count > 0) {
            if (sessp) snmp_sess_read2(sessp, &fdset);
            else snmp_read2(&fdset);
        } else if (count == 0) {
            if (sessp) snmp_sess_timeout(sessp);
            else {
                snmp_timeout();
                if (!sessp) run_alarms();
            }
        } else if (errno != EINTR) {
            st.status = STAT_ERROR;
            ss->s_snmp_errno = SNMPERR_GENERR;
            ss->s_errno = errno;
            st.waiting = 0;
        }
        netsnmp_large_fd_set_cleanup(&fdset);
    }
    ss->callback = cbsav;
    ss->callback_magic = cbmagsav;
    if (response) *response = st.pdu;
    else snmp_free_pdu(st.pdu);
    return st.status;
}

int snmp_sess_synch_response(void *sessp, netsnmp_pdu *pdu, netsnmp_pdu **response)
{
    netsnmp_session *ss = snmp_sess_session(sessp);
    if (!ss) {
        snmp_free_pdu(pdu);
        if (response) *response = NULL;
        return STAT_ERROR;
    }
    return ns_synch_wait(sessp, ss, pdu, response, ns_synch_input);
}

int snmp_synch_response_cb(netsnmp_session *ss, netsnmp_pdu *pdu, netsnmp_pdu **response, snmp_callback pcb)
{
    if (!ss) {
        snmp_free_pdu(pdu);
        if (response) *response = NULL;
        return STAT_ERROR;
    }
    return ns_synch_wait(NULL, ss, pdu, response, pcb ? pcb : ns_synch_input);
}

int snmp_synch_response(netsnmp_session *ss, netsnmp_pdu *pdu, netsnmp_pdu **response)
{
    return snmp_synch_response_cb(ss, pdu, response, ns_synch_input);
}

/* ------------------------------------------------------------------ snmp_client.h: consultas simples */
static netsnmp_session *ns_def_query_session;

void netsnmp_query_set_default_session(netsnmp_session *sess) { ns_def_query_session = sess; }

netsnmp_session *netsnmp_query_get_default_session_unchecked(void) { return ns_def_query_session; }

netsnmp_session *netsnmp_query_get_default_session(void)
{
    static int warned;
    if (!ns_def_query_session && !warned) {
        snmp_log(LOG_WARNING, "No default session for local queries\n");
        warned = 1;
    }
    return ns_def_query_session;
}

static int ns_query(netsnmp_variable_list *list, int request, netsnmp_session *session)
{
    netsnmp_pdu *pdu, *response = NULL;
    netsnmp_variable_list *vb1, *vb2;
    int ret;
    if (!session) session = netsnmp_query_get_default_session();
    if (!session) return SNMP_ERR_GENERR;
    pdu = snmp_pdu_create(request);
    if (!pdu) return SNMP_ERR_GENERR;
    for (vb1 = list; vb1; vb1 = vb1->next_variable) {
        if (request == SNMP_MSG_SET) snmp_pdu_add_variable(pdu, vb1->name, vb1->name_length, vb1->type, vb1->val.string, vb1->val_len);
        else snmp_add_null_var(pdu, vb1->name, vb1->name_length);
    }
    ret = snmp_synch_response(session, pdu, &response);
    if (ret == STAT_SUCCESS && response) {
        if (response->errstat != SNMP_ERR_NOERROR) {
            ret = (int)response->errstat;
        } else {
            ret = SNMP_ERR_NOERROR;
            for (vb1 = response->variables, vb2 = list; vb1 && vb2; vb1 = vb1->next_variable, vb2 = vb2->next_variable) {
                snmp_set_var_objid(vb2, vb1->name, vb1->name_length);
                snmp_set_var_typed_value(vb2, vb1->type, vb1->val.string, vb1->val_len);
            }
        }
    } else {
        ret = SNMP_ERR_GENERR;
    }
    snmp_free_pdu(response);
    return ret;
}

int netsnmp_query_get(netsnmp_variable_list *list, netsnmp_session *session) { return ns_query(list, SNMP_MSG_GET, session); }
int netsnmp_query_getnext(netsnmp_variable_list *list, netsnmp_session *session) { return ns_query(list, SNMP_MSG_GETNEXT, session); }
int netsnmp_query_set(netsnmp_variable_list *list, netsnmp_session *session) { return ns_query(list, SNMP_MSG_SET, session); }

int netsnmp_query_walk(netsnmp_variable_list *list, netsnmp_session *session)
{
    netsnmp_variable_list *vb, *res = NULL, *last = NULL;
    int ret;
    if (!list) return SNMP_ERR_GENERR;
    vb = snmp_clone_varbind(list);
    if (!vb) return SNMP_ERR_GENERR;
    snmp_free_varbind(vb->next_variable);
    vb->next_variable = NULL;
    for (;;) {
        netsnmp_variable_list *c;
        ret = ns_query(vb, SNMP_MSG_GETNEXT, session);
        if (ret != SNMP_ERR_NOERROR) break;
        if (vb->type == SNMP_ENDOFMIBVIEW || vb->type == SNMP_NOSUCHOBJECT || vb->type == SNMP_NOSUCHINSTANCE) break;
        if (snmp_oidtree_compare(list->name, list->name_length, vb->name, vb->name_length) != 0) break;
        c = snmp_clone_varbind(vb);
        if (!c) break;
        if (last) last->next_variable = c;
        else res = c;
        last = c;
    }
    snmp_free_varbind(vb);
    if (ret == SNMP_ERR_NOERROR || res) ret = SNMP_ERR_NOERROR;
    if (res) {
        /* a lista do chamador passa a ter os resultados da caminhada */
        snmp_free_varbind(list->next_variable);
        snmp_free_var_internals(list);
        memset(list, 0, sizeof(*list));
        if (snmp_clone_var(res, list) == 0) list->next_variable = res->next_variable;
        res->next_variable = NULL;
        snmp_free_varbind(res);
    }
    return ret;
}

static int ns_row_set(netsnmp_session *sess, netsnmp_variable_list *vars, int only_idx, int skip_idx, long *rs_value, int rs_idx)
{
    netsnmp_pdu *pdu = snmp_pdu_create(SNMP_MSG_SET), *resp = NULL;
    netsnmp_variable_list *v;
    int i, st, rc;
    if (!pdu) return SNMPERR_MALLOC;
    for (v = vars, i = 0; v; v = v->next_variable, i++) {
        if (only_idx >= 0 && i != only_idx) continue;
        if (skip_idx >= 0 && i == skip_idx) continue;
        if (i == rs_idx && rs_value) snmp_pdu_add_variable(pdu, v->name, v->name_length, ASN_INTEGER, rs_value, sizeof(long));
        else snmp_pdu_add_variable(pdu, v->name, v->name_length, v->type, v->val.string, v->val_len);
    }
    if (!pdu->variables) {
        snmp_free_pdu(pdu);
        return SNMPERR_SUCCESS;
    }
    st = snmp_synch_response(sess, pdu, &resp);
    rc = (st == STAT_SUCCESS && resp && resp->errstat == SNMP_ERR_NOERROR) ? SNMPERR_SUCCESS : SNMPERR_GENERR;
    snmp_free_pdu(resp);
    return rc;
}

int netsnmp_row_create(netsnmp_session *sess, netsnmp_variable_list *vars, int row_status_index)
{
    long rs;
    if (!sess || !vars) return SNMPERR_GENERR;
    /* createAndGo com tudo; se o agente recusar, createAndWait, as colunas e active (RFC 2579) */
    rs = SNMP_ROW_CREATEANDGO;
    if (ns_row_set(sess, vars, -1, -1, &rs, row_status_index) == SNMPERR_SUCCESS) return SNMPERR_SUCCESS;
    rs = SNMP_ROW_CREATEANDWAIT;
    if (ns_row_set(sess, vars, row_status_index, -1, &rs, row_status_index) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    if (ns_row_set(sess, vars, -1, row_status_index, NULL, row_status_index) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    rs = SNMP_ROW_ACTIVE;
    return ns_row_set(sess, vars, row_status_index, -1, &rs, row_status_index);
}

int netsnmp_state_machine_run(netsnmp_state_machine_input *input)
{
    netsnmp_state_machine_step *current;
    if (!input || !input->steps) return SNMPERR_GENERR;
    current = input->steps;
    input->last_run = NULL;
    while (current) {
        input->steps_so_far++;
        current->result = current->run ? current->run(input, current) : SNMPERR_GENERR;
        input->last_run = current;
        current = current->result == SNMPERR_SUCCESS ? current->on_success : current->on_error;
    }
    if (input->cleanup && input->cleanup->run) input->cleanup->run(input, input->last_run);
    return input->last_run ? input->last_run->result : SNMPERR_GENERR;
}

/* estado de segurança guardado no PDU: quem o liberou é o modelo que o criou */
void mos_ns13_free_state_ref(netsnmp_pdu *pdu)
{
    struct snmp_secmod_def *sptr;
    if (!pdu || !pdu->securityStateRef) return;
    sptr = find_sec_mod(pdu->securityModel);
    if (sptr && sptr->pdu_free_state_ref) sptr->pdu_free_state_ref(pdu->securityStateRef);
    pdu->securityStateRef = NULL;
}
