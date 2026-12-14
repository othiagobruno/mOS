/*
 * mOS libSystem — APR-util: URIs (apr_uri.h: parse/unparse com a mesma divisão em esquema, usuário, senha, host,
 * porta, caminho, query e fragmento, IPv6 entre colchetes e a tabela de portas por esquema) e LDAP (apr_ldap*.h): o
 * parser de URL LDAP (ldap://, ldaps://, ldapi://, com "<URL:...>", escapes %XX, atributos, escopo, filtro e
 * extensões), init/opções/SSL/rebind por cima do LDAP do libSystem (posixmore.c), que não tem servidor: a conexão
 * falha como no APR quando o ldap_init falha. Código original do mOS escrito a partir dos headers públicos.
 */
#include "apu_onda13_int.h"

/* ================================================================ portas por esquema */
static const struct { const char *nome; apr_port_t porta; } esquemas[] = {
    {"http", APR_URI_HTTP_DEFAULT_PORT}, {"ftp", APR_URI_FTP_DEFAULT_PORT}, {"https", APR_URI_HTTPS_DEFAULT_PORT},
    {"gopher", APR_URI_GOPHER_DEFAULT_PORT}, {"ldap", APR_URI_LDAP_DEFAULT_PORT}, {"nntp", APR_URI_NNTP_DEFAULT_PORT},
    {"snews", APR_URI_SNEWS_DEFAULT_PORT}, {"imap", APR_URI_IMAP_DEFAULT_PORT}, {"pop", APR_URI_POP_DEFAULT_PORT},
    {"sip", APR_URI_SIP_DEFAULT_PORT}, {"rtsp", APR_URI_RTSP_DEFAULT_PORT}, {"wais", APR_URI_WAIS_DEFAULT_PORT},
    {"z39.50r", APR_URI_WAIS_DEFAULT_PORT}, {"z39.50s", APR_URI_WAIS_DEFAULT_PORT}, {"prospero", APR_URI_PROSPERO_DEFAULT_PORT},
    {"nfs", APR_URI_NFS_DEFAULT_PORT}, {"tip", APR_URI_TIP_DEFAULT_PORT}, {"acap", APR_URI_ACAP_DEFAULT_PORT},
    {"telnet", APR_URI_TELNET_DEFAULT_PORT}, {"ssh", APR_URI_SSH_DEFAULT_PORT},
};
apr_port_t apr_uri_port_of_scheme(const char *scheme_str) {
    if (scheme_str)
        for (unsigned i = 0; i < sizeof esquemas / sizeof *esquemas; i++)
            if (!strcasecmp(scheme_str, esquemas[i].nome)) return esquemas[i].porta;
    return 0;
}

/* ================================================================ unparse */
char *apr_uri_unparse(apr_pool_t *p, const apr_uri_t *u, unsigned flags) {
    char *r = "";
    if (!(flags & APR_URI_UNP_OMITSITEPART)) {
        if (u->user || u->password) {
            int usr = u->user && !(flags & APR_URI_UNP_OMITUSER), sen = u->password && !(flags & APR_URI_UNP_OMITPASSWORD);
            r = apr_pstrcat(p, usr ? u->user : "", sen ? ":" : "",
                            sen ? ((flags & APR_URI_UNP_REVEALPASSWORD) ? u->password : "XXXXXXXX") : "",
                            (usr || sen) ? "@" : "", NULL);
        }
        if (u->hostname) {
            const char *ab = "", *fe = "";
            if (strchr(u->hostname, ':')) { ab = "["; fe = "]"; }      /* IPv6 literal */
            int padrao = u->port_str == NULL || u->port == 0 || u->port == apr_uri_port_of_scheme(u->scheme);
            r = apr_pstrcat(p, "//", r, ab, u->hostname, fe, padrao ? "" : ":", padrao ? "" : u->port_str, NULL);
        }
        if (u->scheme) r = apr_pstrcat(p, u->scheme, ":", r, NULL);
    }
    if (!(flags & APR_URI_UNP_OMITPATHINFO)) {
        int q = u->query && !(flags & APR_URI_UNP_OMITQUERY), f = u->fragment && !(flags & APR_URI_UNP_OMITQUERY);
        r = apr_pstrcat(p, r, u->path ? u->path : "", q ? "?" : "", q ? u->query : "", f ? "#" : NULL, f ? u->fragment : NULL, NULL);
    }
    return r;
}

/* ================================================================ parse */
static int fim_caminho(char c) { return c == '?' || c == '#' || c == 0; }
static int fim_hostinfo(char c) { return c == '/' || c == '?' || c == '#' || c == 0; }
static int letra(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static int car_esquema(char c) { return letra(c) || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'; }

static apr_status_t caminho(apr_pool_t *p, const char *uri, apr_uri_t *u) {
    const char *s = uri;
    while (!fim_caminho(*s)) s++;
    if (s != uri) u->path = apr_pstrmemdup(p, uri, (apr_size_t)(s - uri));
    if (!*s) return APR_SUCCESS;
    if (*s == '?') {
        s++;
        const char *h = strchr(s, '#');
        if (h) {
            u->fragment = apr_pstrdup(p, h + 1);
            u->query = apr_pstrmemdup(p, s, (apr_size_t)(h - s));
        } else {
            u->query = apr_pstrdup(p, s);
        }
        return APR_SUCCESS;
    }
    u->fragment = apr_pstrdup(p, s + 1);
    return APR_SUCCESS;
}
/* hostinfo vai de hi até fim (exclusive); o resto da URI começa em fim */
static apr_status_t host_e_porta(apr_pool_t *p, const char *hi, const char *fim, apr_uri_t *u) {
    const char *s;
    int v1 = 0, v2 = 0;
    if (*hi == '[') {
        v1 = 1;
        v2 = 2;
        s = memchr(hi, ']', (apr_size_t)(fim - hi));
        if (!s) return APR_EGENERAL;
        if (*++s != ':') s = NULL;                    /* sem porta */
    } else {
        s = memchr(hi, ':', (apr_size_t)(fim - hi));
    }
    if (!s) {
        u->hostname = apr_pstrmemdup(p, hi + v1, (apr_size_t)(fim - hi - v2));
        return caminho(p, fim, u);
    }
    u->hostname = apr_pstrmemdup(p, hi + v1, (apr_size_t)(s - hi - v2));
    s++;
    u->port_str = apr_pstrmemdup(p, s, (apr_size_t)(fim - s));
    if (fim != s) {
        char *e;
        long porta = strtol(u->port_str, &e, 10);
        u->port = (apr_port_t)porta;
        if (*e == 0) return caminho(p, fim, u);
        return APR_EGENERAL;                          /* lixo depois do ':' */
    }
    u->port = apr_uri_port_of_scheme(u->scheme);
    return caminho(p, fim, u);
}
static apr_status_t autoridade(apr_pool_t *p, const char *s, apr_uri_t *u) {
    const char *hi = s;
    while (!fim_hostinfo(*s)) s++;
    const char *fim = s;
    u->hostinfo = apr_pstrmemdup(p, hi, (apr_size_t)(fim - hi));
    /* user:senha@host:porta — vale o último '@' */
    const char *at = fim;
    do at--; while (at >= hi && *at != '@');
    if (at < hi) return host_e_porta(p, hi, fim, u);
    const char *c = memchr(hi, ':', (apr_size_t)(at - hi));
    if (c) {
        u->user = apr_pstrmemdup(p, hi, (apr_size_t)(c - hi));
        c++;
        u->password = apr_pstrmemdup(p, c, (apr_size_t)(at - c));
    } else {
        u->user = apr_pstrmemdup(p, hi, (apr_size_t)(at - hi));
    }
    return host_e_porta(p, at + 1, fim, u);
}
apr_status_t apr_uri_parse(apr_pool_t *p, const char *uri, apr_uri_t *u) {
    memset(u, 0, sizeof *u);
    u->is_initialized = 1;
    if (uri[0] == '/') {
        /* "//host" é autoridade; três barras ou mais é caminho */
        if (uri[1] == '/' && uri[2] != '/') return autoridade(p, uri + 2, u);
        return caminho(p, uri, u);
    }
    const char *s = uri;
    if (letra(*s)) {
        s++;
        while (car_esquema(*s)) s++;
    }
    if (s == uri || *s != ':') {
        /* RFC 3986 3.3: sem esquema nem autoridade, o primeiro segmento do caminho não pode ter ':' */
        const char *barra = strchr(uri, '/'), *c = strchr(uri, ':');
        if (c && (!barra || c < barra)) return APR_EGENERAL;
        return caminho(p, uri, u);
    }
    u->scheme = apr_pstrmemdup(p, uri, (apr_size_t)(s - uri));
    if (s[1] != '/' || s[2] != '/') return caminho(p, s + 1, u);
    return autoridade(p, s + 3, u);
}
apr_status_t apr_uri_parse_hostinfo(apr_pool_t *p, const char *hostinfo, apr_uri_t *u) {
    const char *s;
    int v1 = 0;
    memset(u, 0, sizeof *u);
    u->is_initialized = 1;
    u->hostinfo = apr_pstrdup(p, hostinfo);
    if (*hostinfo == '[') {
        const char *fe = strchr(hostinfo, ']');
        if (!fe || fe[1] != ':') return APR_EGENERAL;
        s = fe + 1;
        hostinfo++;
        v1 = 1;
    } else {
        s = strchr(hostinfo, ':');
    }
    if (!s) return APR_EGENERAL;
    u->hostname = apr_pstrndup(p, hostinfo, (apr_size_t)(s - hostinfo - v1));
    s++;
    u->port_str = apr_pstrdup(p, s);
    if (*s) {
        char *e;
        u->port = (apr_port_t)strtol(u->port_str, &e, 10);
        if (*e == 0) return APR_SUCCESS;
    }
    return APR_EGENERAL;
}

/* ================================================================ URL LDAP */
#define LDAP_PORTA 389
#define LDAPS_PORTA 636
static const char *pula_prefixo(const char *url, int *fechado, const char **esquema) {
    const char *p = url;
    if (*p == '<') { *fechado = 1; p++; } else *fechado = 0;
    if (!strncasecmp(p, "URL:", 4)) p += 4;
    if (!strncasecmp(p, "ldap://", 7)) { *esquema = "ldap"; return p + 7; }
    if (!strncasecmp(p, "ldaps://", 8)) { *esquema = "ldaps"; return p + 8; }
    if (!strncasecmp(p, "ldapi://", 8)) { *esquema = "ldapi"; return p + 8; }
    return NULL;
}
int apr_ldap_is_ldap_url(const char *url) {
    int f;
    const char *e;
    return url && pula_prefixo(url, &f, &e) != NULL;
}
int apr_ldap_is_ldaps_url(const char *url) {
    int f;
    const char *e = NULL;
    if (!url || !pula_prefixo(url, &f, &e)) return 0;
    return !strcasecmp(e, "ldaps");
}
int apr_ldap_is_ldapi_url(const char *url) {
    int f;
    const char *e = NULL;
    if (!url || !pula_prefixo(url, &f, &e)) return 0;
    return !strcasecmp(e, "ldapi");
}
static int hexd(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static void desescapa(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && s[1] && s[2]) {
            int a = hexd(s[1]), b = hexd(s[2]);
            if (a >= 0 && b >= 0) { *o++ = (char)(a << 4 | b); s += 2; continue; }
            s++;
            if (*s == 0) break;
            *o++ = *s;            /* escape torto: copia o que vier, como o parser do OpenLDAP */
            continue;
        }
        *o++ = *s;
    }
    *o = 0;
}
static char **para_lista(apr_pool_t *pool, const char *str, const char *sep) {
    int n = 1;
    for (const char *s = str; *s; s++) if (strchr(sep, *s)) n++;
    char **r = apr_palloc(pool, (apr_size_t)(n + 1) * sizeof *r);
    char *copia = apr_pstrdup(pool, str), *ult;
    int i = 0;
    for (char *t = apr_strtok(copia, sep, &ult); t; t = apr_strtok(NULL, sep, &ult)) r[i++] = t;
    r[i] = NULL;
    return r;
}
static int escopo(const char *p) {
    if (!strcasecmp(p, "one") || !strcasecmp(p, "onelevel")) return 1;
    if (!strcasecmp(p, "base")) return 0;
    if (!strcasecmp(p, "sub") || !strcasecmp(p, "subtree")) return 2;
    return -1;
}
static int erro_url(apr_ldap_err_t *r, int rc, const char *motivo) {
    r->reason = motivo;
    r->rc = rc;
    return APR_EGENERAL;
}
int apr_ldap_url_parse_ext(apr_pool_t *pool, const char *url_in, apr_ldap_url_desc_t **ludpp, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    if (!url_in || !ludpp) return erro_url(r, APR_LDAP_URL_ERR_PARAM, "Either the LDAP URL, or the URL structure was NULL. Oops.");
    *ludpp = NULL;
    int fechado;
    const char *esq = NULL, *t = pula_prefixo(url_in, &fechado, &esq);
    if (!t) return erro_url(r, APR_LDAP_URL_ERR_BADSCHEME, "The scheme was not recognised as a valid LDAP URL scheme.");
    char *url = apr_pstrdup(pool, t), *p, *q;
    if (fechado) {
        p = url + strlen(url) - 1;
        if (*p != '>') return erro_url(r, APR_LDAP_URL_ERR_BADENCLOSURE, "Bad enclosure error while parsing LDAP URL.");
        *p = 0;
    }
    apr_ldap_url_desc_t *l = apr_pcalloc(pool, sizeof *l);
    l->lud_port = LDAP_PORTA;
    l->lud_scope = -1;
    l->lud_scheme = apr_pstrdup(pool, esq);
    if (!strcasecmp(l->lud_scheme, "ldaps")) l->lud_port = LDAPS_PORTA;
    p = strchr(url, '/');
    if (p) *p++ = 0;
    if (*url == '[') {
        char *fe = strchr(url, ']');
        if (!fe) return erro_url(r, APR_LDAP_URL_ERR_BADURL, "Bad LDAP URL while parsing IPV6 syntax.");
        *fe++ = 0;
        q = strrchr(fe, ':');
    } else {
        q = strrchr(url, ':');
    }
    if (q) {
        /* o APR lê a porta mas não corta o host nela: lud_host fica com ":porta" (e o resto, sem '/') */
        q++;
        desescapa(q);
        if (!*q) return erro_url(r, APR_LDAP_URL_ERR_BADURL, "Bad LDAP URL while parsing.");
        l->lud_port = atoi(q);
    }
    desescapa(url);
    l->lud_host = apr_pstrdup(pool, url + (*url == '['));
    /* URL torta de referral antigo: "host:porta??dn", sem a barra */
    if (!p && q && (q = strchr(q, '?'))) {
        q++;
        if (*q == '?') {
            q++;
            if (*q) { desescapa(q); l->lud_dn = apr_pstrdup(pool, q); }
            else l->lud_dn = apr_pstrdup(pool, "");
        }
    }
    if (!p) { *ludpp = l; return APR_SUCCESS; }
    /* dn */
    q = strchr(p, '?');
    if (q) *q++ = 0;
    if (*p) { desescapa(p); l->lud_dn = apr_pstrdup(pool, p); }
    else l->lud_dn = apr_pstrdup(pool, "");
    if (!q) { *ludpp = l; return APR_SUCCESS; }
    /* atributos */
    p = q;
    q = strchr(p, '?');
    if (q) *q++ = 0;
    if (*p) {
        desescapa(p);
        l->lud_attrs = para_lista(pool, p, ",");
    }
    if (!q) { *ludpp = l; return APR_SUCCESS; }
    /* escopo */
    p = q;
    q = strchr(p, '?');
    if (q) *q++ = 0;
    if (*p) {
        desescapa(p);
        l->lud_scope = escopo(p);
        if (l->lud_scope == -1) return erro_url(r, APR_LDAP_URL_ERR_BADSCOPE, "Bad scope encountered while parsing LDAP URL.");
    }
    if (!q) { *ludpp = l; return APR_SUCCESS; }
    /* filtro */
    p = q;
    q = strchr(p, '?');
    if (q) *q++ = 0;
    if (*p) {
        desescapa(p);
        if (!*p) return erro_url(r, APR_LDAP_URL_ERR_BADFILTER, "Bad filter encountered while parsing LDAP URL.");
        l->lud_filter = apr_pstrdup(pool, p);
    }
    if (!q) { *ludpp = l; return APR_SUCCESS; }
    /* extensões */
    p = q;
    if (strchr(p, '?')) return erro_url(r, APR_LDAP_URL_ERR_BADURL, "Bad URL encountered while parsing LDAP URL.");
    l->lud_exts = para_lista(pool, p, ",");
    int i;
    for (i = 0; l->lud_exts[i]; i++) {
        desescapa(l->lud_exts[i]);
        if (*l->lud_exts[i] == '!') l->lud_crit_exts++;
    }
    if (!i) return erro_url(r, APR_LDAP_URL_ERR_BADEXTS, "Bad extensions encountered while parsing LDAP URL.");
    *ludpp = l;
    return APR_SUCCESS;
}
int apr_ldap_url_parse(apr_pool_t *pool, const char *url_in, apr_ldap_url_desc_t **ludpp, apr_ldap_err_t **result_err) {
    int rc = apr_ldap_url_parse_ext(pool, url_in, ludpp, result_err);
    if (rc != APR_SUCCESS) return rc;
    if ((*ludpp)->lud_scope == -1) (*ludpp)->lud_scope = 0;          /* LDAP_SCOPE_BASE */
    if ((*ludpp)->lud_host && !*(*ludpp)->lud_host) (*ludpp)->lud_host = NULL;
    return rc;
}

/* ================================================================ conexão e opções: o LDAP do libSystem */
LDAP *ldap_init(const char *host, int port);
int ldap_set_option(LDAP *ld, int option, const void *invalue);
int ldap_get_option(LDAP *ld, int option, void *outvalue);
int ldap_simple_bind_s(LDAP *ld, const char *who, const char *passwd);
char *ldap_err2string(int err);
void *dlsym(void *h, const char *nome);
#define LDAP_SUCESSO 0
#define LDAP_NAO_SUPORTADO (-12)
#define OPT_REFERRALS 0x0008
#define OPT_REFHOPLIMIT 0x0010
#define OPT_X_TLS 0x6000
#define OPT_X_TLS_CACERTFILE 0x6002
#define OPT_X_TLS_CACERTDIR 0x6003
#define OPT_X_TLS_CERTFILE 0x6004
#define OPT_X_TLS_KEYFILE 0x6005
#define OPT_X_TLS_REQUIRE_CERT 0x6006
#define OPT_X_TLS_HARD 1
#define OPT_X_TLS_NEVER 0
#define OPT_X_TLS_DEMAND 2

int apr_ldap_info(apr_pool_t *pool, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    r->reason = "APR LDAP: Built with OpenLDAP LDAP SDK";
    return APR_SUCCESS;
}
static void com_msg(apr_ldap_err_t *r) { if (r->rc != -1) r->msg = ldap_err2string(r->rc); }

/* certificados: o OpenLDAP só aceita CA e certificado/chave em base64 (PEM) */
static void opcao_cert(apr_pool_t *pool, LDAP *ld, const void *inv, apr_ldap_err_t *r) {
    apr_array_header_t *certs = (apr_array_header_t *)inv;
    apr_ldap_opt_tls_cert_t *ent = (apr_ldap_opt_tls_cert_t *)certs->elts;
    (void)pool;
    for (int i = 0; i < certs->nelts; i++) {
        switch (ent[i].type) {
        case APR_LDAP_CA_TYPE_BASE64: r->rc = ldap_set_option(ld, OPT_X_TLS_CACERTFILE, ent[i].path); break;
        case APR_LDAP_CA_TYPE_CACERTDIR_BASE64: r->rc = ldap_set_option(ld, OPT_X_TLS_CACERTDIR, ent[i].path); break;
        case APR_LDAP_CERT_TYPE_BASE64: r->rc = ldap_set_option(ld, OPT_X_TLS_CERTFILE, ent[i].path); break;
        case APR_LDAP_KEY_TYPE_BASE64: r->rc = ldap_set_option(ld, OPT_X_TLS_KEYFILE, ent[i].path); break;
        default:
            r->rc = -1;
            r->reason = "LDAP: The OpenLDAP SDK only understands the PEM (BASE64) file type.";
            break;
        }
        if (r->rc != LDAP_SUCESSO) break;
    }
}
int apr_ldap_set_option(apr_pool_t *pool, LDAP *ldap, int option, const void *invalue, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    switch (option) {
    case APR_LDAP_OPT_TLS_CERT:
        opcao_cert(pool, ldap, invalue, r);
        break;
    case APR_LDAP_OPT_TLS: {
        int tls = *(const int *)invalue;
        if (tls == APR_LDAP_SSL) {
            int modo = OPT_X_TLS_HARD;
            r->rc = ldap_set_option(ldap, OPT_X_TLS, &modo);
            if (r->rc != LDAP_SUCESSO) r->reason = "LDAP: ldap_set_option failed. Could not set LDAP_OPT_X_TLS to LDAP_OPT_X_TLS_HARD";
        } else if (tls == APR_LDAP_STARTTLS) {
            /* o LDAP do libSystem não tem ldap_start_tls_s */
            r->rc = LDAP_NAO_SUPORTADO;
            r->reason = "LDAP: ldap_start_tls_s() failed";
        } else if (tls == APR_LDAP_STOPTLS) {
            r->reason = "LDAP: STOPTLS is not supported by the OpenLDAP SDK";
            r->rc = -1;
        }
        break;
    }
    case APR_LDAP_OPT_VERIFY_CERT: {
        int v = *(const int *)invalue ? OPT_X_TLS_DEMAND : OPT_X_TLS_NEVER;
        r->rc = ldap_set_option(NULL, OPT_X_TLS_REQUIRE_CERT, &v);
        if (r->rc != LDAP_SUCESSO) r->reason = "LDAP: Could not set verify mode";
        break;
    }
    case APR_LDAP_OPT_REFERRALS:
        r->rc = ldap_set_option(ldap, OPT_REFERRALS, invalue);
        if (r->rc != LDAP_SUCESSO) r->reason = "Unable to set LDAP_OPT_REFERRALS.";
        break;
    case APR_LDAP_OPT_REFHOPLIMIT:
        r->rc = ldap_set_option(ldap, OPT_REFHOPLIMIT, invalue);
        if (r->rc != LDAP_SUCESSO) r->reason = "Unable to set LDAP_OPT_REFHOPLIMIT.";
        break;
    default:
        r->rc = ldap_set_option(ldap, option, invalue);
        if (r->rc != LDAP_SUCESSO) r->reason = "LDAP: Could not set an option";
        break;
    }
    if (r->rc != LDAP_SUCESSO) {
        com_msg(r);
        return APR_EGENERAL;
    }
    return APR_SUCCESS;
}
int apr_ldap_get_option(apr_pool_t *pool, LDAP *ldap, int option, void *outvalue, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    r->rc = ldap_get_option(ldap, option, outvalue);
    if (r->rc != LDAP_SUCESSO) {
        r->msg = ldap_err2string(r->rc);
        r->reason = apr_pstrdup(pool, "LDAP: Could not get an option");
        return APR_EGENERAL;
    }
    return APR_SUCCESS;
}
int apr_ldap_ssl_init(apr_pool_t *pool, const char *cert_auth_file, int cert_file_type, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    if (cert_auth_file) {
        apr_array_header_t *certs = apr_array_make(pool, 1, sizeof(apr_ldap_opt_tls_cert_t));
        apr_ldap_opt_tls_cert_t *c = apr_array_push(certs);
        c->type = cert_file_type;
        c->path = cert_auth_file;
        c->password = NULL;
        return apr_ldap_set_option(pool, NULL, APR_LDAP_OPT_TLS_CERT, certs, result_err);
    }
    return APR_SUCCESS;
}
int apr_ldap_ssl_deinit(void) {
    /* com o OpenLDAP o APR não guarda estado global de SSL: não há o que desfazer */
    return APR_SUCCESS;
}
int apr_ldap_init(apr_pool_t *pool, LDAP **ldap, const char *hostname, int portno, int secure, apr_ldap_err_t **result_err) {
    apr_ldap_err_t *r = apr_pcalloc(pool, sizeof *r);
    *result_err = r;
    *ldap = ldap_init(hostname, portno);
    if (*ldap) return apr_ldap_set_option(pool, *ldap, APR_LDAP_OPT_TLS, &secure, result_err);
    r->reason = "APR LDAP: Unable to initialize the LDAP connection";
    r->rc = -1;
    return APR_EGENERAL;
}

/* ================================================================ rebind: guarda o DN e a senha de cada conexão e
 * religa com eles quando o servidor manda seguir um referral */
typedef struct religa {
    apr_pool_t *pool;
    LDAP *ld;
    const char *dn, *senha;
    struct religa *prox;
} religa_t;
static religa_t *religa_lista;
static apr_thread_mutex_t *religa_trava;
static apr_status_t religa_tira(void *d) { return apr_ldap_rebind_remove(((religa_t *)d)->ld); }
static int religa_proc(LDAP *ld, const char *url, int req, int msgid, void *params) {
    (void)url; (void)req; (void)msgid; (void)params;
    const char *dn = NULL, *senha = NULL;
    if (religa_trava) apr_thread_mutex_lock(religa_trava);
    for (religa_t *e = religa_lista; e; e = e->prox)
        if (e->ld == ld) { dn = e->dn; senha = e->senha; break; }
    if (religa_trava) apr_thread_mutex_unlock(religa_trava);
    return ldap_simple_bind_s(ld, dn, senha);
}
apr_status_t apr_ldap_rebind_init(apr_pool_t *pool) {
    if (religa_trava) return APR_SUCCESS;
    return apr_thread_mutex_create(&religa_trava, APR_THREAD_MUTEX_DEFAULT, pool);
}
apr_status_t apr_ldap_rebind_add(apr_pool_t *pool, LDAP *ld, const char *bindDN, const char *bindPW) {
    if (!ld) return APR_EINVAL;
    apr_pool_t *sub;
    apr_status_t st = apr_pool_create_ex(&sub, pool, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    religa_t *e = apr_pcalloc(sub, sizeof *e);
    e->pool = sub;
    e->ld = ld;
    e->dn = bindDN ? apr_pstrdup(sub, bindDN) : NULL;
    e->senha = bindPW ? apr_pstrdup(sub, bindPW) : NULL;
    if (religa_trava) apr_thread_mutex_lock(religa_trava);
    e->prox = religa_lista;
    religa_lista = e;
    if (religa_trava) apr_thread_mutex_unlock(religa_trava);
    apr_pool_cleanup_register(sub, e, religa_tira, apr_pool_cleanup_null);
    /* o callback vai para a biblioteca LDAP que exportar ldap_set_rebind_proc */
    int (*setproc)(LDAP *, int (*)(LDAP *, const char *, int, int, void *), void *) =
        (int (*)(LDAP *, int (*)(LDAP *, const char *, int, int, void *), void *))dlsym((void *)-2, "ldap_set_rebind_proc");
    if (setproc) setproc(ld, religa_proc, NULL);
    return APR_SUCCESS;
}
apr_status_t apr_ldap_rebind_remove(LDAP *ld) {
    religa_t *achado = NULL;
    if (religa_trava) apr_thread_mutex_lock(religa_trava);
    for (religa_t **pp = &religa_lista; *pp; pp = &(*pp)->prox)
        if ((*pp)->ld == ld) { achado = *pp; *pp = achado->prox; break; }
    if (religa_trava) apr_thread_mutex_unlock(religa_trava);
    if (achado) {
        apr_pool_cleanup_kill(achado->pool, achado, religa_tira);
        apr_pool_destroy(achado->pool);
    }
    return APR_SUCCESS;
}
