/*
 * mOS libSystem — Kerberos.framework, onda 14, parte 5: a API v2 do CCAPI (CredentialsCache2.h: cc_open, cc_create,
 * cc_store, cc_seq_fetch_*...). Como no MIT, a v2 é uma camada sobre os caches "API:" do krb5: aqui eles são a
 * coleção em memória de krb5_onda5_cc.c, a mesma que o krb5 e a KerberosLogin enxergam. Os creds v4 não existem mais
 * (CC_ERR_CRED_VERSION). O cred_union vai por valor: no x86_64 o header usa #pragma pack(2), no arm64 não.
 */
#include "krb5_onda14.h"

typedef i32 cc_int32;
typedef u32 cc_uint32, cc_time_t;
#if defined(__x86_64__)
#pragma pack(push, 2)
#endif
typedef struct { cc_uint32 type, length; void *data; } k5o_cc_data;
typedef struct {
    char *client, *server;
    k5o_cc_data keyblock;
    cc_time_t authtime, starttime, endtime, renew_till;
    cc_uint32 is_skey, ticket_flags;
    k5o_cc_data **addresses;
    k5o_cc_data ticket, second_ticket;
    k5o_cc_data **authdata;
} k5o_cc_v5;
typedef struct { cc_int32 cred_type; union { void *pV4Cred; k5o_cc_v5 *pV5Cred; } cred; } k5o_cred_union;
typedef struct { char *name, *principal; cc_int32 vers; } k5o_infoNC;
/* cc_context_d / cc_ccache_d: tabela de funções (v3) e a vetorial; os objetos v2 deste arquivo não têm tabela */
typedef struct { const void *functions, *vector_functions; } k5o_cc_ctx;
#if defined(__x86_64__)
#pragma pack(pop)
#endif
typedef struct { const void *functions, *vector_functions; u32 magic; char *name; } k5o_cc2;
typedef struct { u32 magic; int kind; char **names; int n, i; krb5_ccache cc; krb5_cc_cursor cur; } k5o_cit;
#define CC2_MAGIC 0x43433276u
#define CIT_MAGIC 0x43434954u

enum { CC_NOERROR, CC_BADNAME, CC_NOTFOUND, CC_END, CC_IO, CC_WRITE, CC_NOMEM, CC_FORMAT, CC_LOCKED, CC_BAD_API_VERSION,
       CC_NO_EXIST, CC_NOT_SUPP, CC_BAD_PARM, CC_ERR_CACHE_ATTACH, CC_ERR_CACHE_RELEASE, CC_ERR_CACHE_FULL, CC_ERR_CRED_VERSION };
#define CC_CRED_V4 1
#define CC_CRED_V5 2

krb5_error_code krb5_cc_remove_cred(krb5_context, krb5_ccache, krb5_flags, krb5_creds *);

static volatile int g_lock;
static krb5_context g_c;
static krb5_context cctx(void) {
    if (g_c) return g_c;
    krb5_context c = 0;
    if (krb5_init_context(&c)) return 0;
    while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) {}
    if (!g_c) { g_c = c; c = 0; }
    __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE);
    if (c) krb5_free_context(c);
    return g_c;
}
static cc_int32 map(krb5_error_code rc) {
    if (!rc) return CC_NOERROR;
    if (rc == ENOMEM_ || rc == KRB5_CC_NOMEM) return CC_NOMEM;
    if (rc == KRB5_CC_NOTFOUND || rc == KRB5_CC_END) return CC_NOTFOUND;
    if (rc == KRB5_CC_BADNAME || rc == KRB5_PARSE_MALFORMED || rc == KRB5_PARSE_ILLCHAR) return CC_BADNAME;
    if (rc == KRB5_CC_FORMAT) return CC_FORMAT;
    return CC_IO;
}
static int exists(const char *name) {
    k5_store_lock();
    k5_mcache *m = k5_store_find(name, 1);
    int ok = m && !m->destroyed && m->princ;                           /* só resolvido, sem initialize, não existe no CCAPI */
    k5_store_unlock();
    return ok;
}
static krb5_error_code open_api(krb5_context c, const char *name, krb5_ccache *cc) {
    size_t n = strlen(name) + 5;
    char *full = malloc(n);
    if (!full) return ENOMEM_;
    snprintf(full, n, "API:%s", name);
    krb5_error_code rc = krb5_cc_resolve(c, full, cc);
    free(full);
    return rc;
}
static int okcc(const k5o_cc2 *h) { return h && h->magic == CC2_MAGIC && h->name; }
static k5o_cc2 *new_handle(const char *name) {
    k5o_cc2 *h = calloc(1, sizeof *h);
    if (!h) return 0;
    h->magic = CC2_MAGIC;
    if (!(h->name = strdup(name))) { free(h); return 0; }
    return h;
}
static void free_handle(k5o_cc2 *h) { if (h) { h->magic = 0; free(h->name); free(h); } }

/* ===================================================================================================== contexto */
cc_int32 cc_shutdown(k5o_cc_ctx **ctx) {
    if (!ctx || !*ctx) return CC_BAD_PARM;
    /* o contexto é o do cc_initialize: a v2 libera pela função release da tabela v3, quando ela existe */
    typedef cc_int32 (*release_fn)(k5o_cc_ctx *);
    const release_fn *f = (*ctx)->functions;
    if (f && f[0]) f[0](*ctx);
    *ctx = 0;
    return CC_NOERROR;
}
cc_int32 cc_get_change_time(k5o_cc_ctx *ctx, cc_time_t *out) {
    if (!ctx || !out) return CC_BAD_PARM;
    *out = (cc_time_t)k5_store_change_time();
    return CC_NOERROR;
}
/* os nomes dos caches da coleção API, na ordem dela */
static char **snapshot(int *n) {
    *n = 0;
    k5_store_lock();
    int k = 0;
    for (k5_mcache *m = k5_store_list(); m; m = m->next) if (m->api && !m->destroyed && m->princ) k++;
    char **v = calloc((size_t)k + 1, sizeof *v);
    if (v)
        for (k5_mcache *m = k5_store_list(); m; m = m->next)
            if (m->api && !m->destroyed && m->princ && m->name) { if (!(v[*n] = strdup(m->name))) break; (*n)++; }
    k5_store_unlock();
    return v;
}
static void free_names(char **v) { for (char **p = v; p && *p; p++) free(*p); free(v); }
cc_int32 cc_get_NC_info(k5o_cc_ctx *ctx, k5o_infoNC ***out) {
    if (!ctx || !out) return CC_BAD_PARM;
    *out = 0;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    int n = 0;
    char **names = snapshot(&n);
    if (!names) return CC_NOMEM;
    k5o_infoNC **v = calloc((size_t)n + 1, sizeof *v);
    if (!v) { free_names(names); return CC_NOMEM; }
    int k = 0;
    for (int i = 0; i < n; i++) {
        krb5_ccache cc = 0;
        krb5_principal p = 0;
        char *ps = 0;
        if (open_api(c, names[i], &cc)) continue;
        if (!krb5_cc_get_principal(c, cc, &p)) { krb5_unparse_name(c, p, &ps); krb5_free_principal(c, p); }
        krb5_cc_close(c, cc);
        k5o_infoNC *e = calloc(1, sizeof *e);
        if (!e) { free(ps); continue; }
        e->name = names[i];
        names[i] = 0;
        e->principal = ps ? ps : strdup("");
        e->vers = CC_CRED_V5;
        v[k++] = e;
    }
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
    *out = v;
    return CC_NOERROR;
}
cc_int32 cc_free_NC_info(k5o_cc_ctx *ctx, k5o_infoNC ***io) {
    if (!ctx || !io) return CC_BAD_PARM;
    for (k5o_infoNC **p = *io; p && *p; p++) { free((*p)->name); free((*p)->principal); free(*p); }
    free(*io);
    *io = 0;
    return CC_NOERROR;
}

/* ===================================================================================================== caches */
cc_int32 cc_open(k5o_cc_ctx *ctx, const char *name, cc_int32 vers, cc_uint32 flags, k5o_cc2 **out) {
    (void)flags;
    if (!ctx || !name || !out) return CC_BAD_PARM;
    *out = 0;
    if (vers == CC_CRED_V4) return CC_ERR_CRED_VERSION;
    if (vers != CC_CRED_V5) return CC_BAD_PARM;
    if (!exists(name)) return CC_NO_EXIST;
    return (*out = new_handle(name)) ? CC_NOERROR : CC_NOMEM;
}
cc_int32 cc_create(k5o_cc_ctx *ctx, const char *name, const char *principal, cc_int32 vers, cc_uint32 flags, k5o_cc2 **out) {
    (void)flags;
    if (!ctx || !name || !principal || !out) return CC_BAD_PARM;
    *out = 0;
    if (vers == CC_CRED_V4) return CC_ERR_CRED_VERSION;
    if (vers != CC_CRED_V5) return CC_BAD_PARM;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_principal p = 0;
    if (krb5_parse_name(c, principal, &p)) return CC_BADNAME;
    krb5_ccache cc = 0;
    krb5_error_code rc = open_api(c, name, &cc);
    if (!rc) { rc = krb5_cc_initialize(c, cc, p); krb5_cc_close(c, cc); }   /* cria ou reinicia, como a v2 */
    krb5_free_principal(c, p);
    if (rc) return map(rc);
    return (*out = new_handle(name)) ? CC_NOERROR : CC_NOMEM;
}
cc_int32 cc_close(k5o_cc_ctx *ctx, k5o_cc2 **io) {
    if (!ctx || !io || !okcc(*io)) return CC_BAD_PARM;
    free_handle(*io);
    *io = 0;
    return CC_NOERROR;
}
cc_int32 cc_destroy(k5o_cc_ctx *ctx, k5o_cc2 **io) {
    if (!ctx || !io || !okcc(*io)) return CC_BAD_PARM;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    cc_int32 st = CC_NOERROR;
    if (!exists((*io)->name)) st = CC_NO_EXIST;
    else {
        krb5_ccache cc = 0;
        krb5_error_code rc = open_api(c, (*io)->name, &cc);
        if (!rc) rc = krb5_cc_destroy(c, cc);
        st = map(rc);
    }
    free_handle(*io);
    *io = 0;
    return st;
}
cc_int32 cc_get_name(k5o_cc_ctx *ctx, k5o_cc2 *h, char **out) {
    if (!ctx || !okcc(h) || !out) return CC_BAD_PARM;
    if (!exists(h->name)) return CC_NO_EXIST;
    return (*out = strdup(h->name)) ? CC_NOERROR : CC_NOMEM;
}
cc_int32 cc_get_cred_version(k5o_cc_ctx *ctx, k5o_cc2 *h, cc_int32 *out) {
    if (!ctx || !okcc(h) || !out) return CC_BAD_PARM;
    if (!exists(h->name)) return CC_NO_EXIST;
    *out = CC_CRED_V5;                                                  /* os caches só guardam creds v5 */
    return CC_NOERROR;
}
cc_int32 cc_set_principal(k5o_cc_ctx *ctx, k5o_cc2 *h, cc_int32 vers, char *principal) {
    if (!ctx || !okcc(h) || !principal) return CC_BAD_PARM;
    if (vers == CC_CRED_V4) return CC_ERR_CRED_VERSION;
    if (vers != CC_CRED_V5) return CC_BAD_PARM;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_principal p = 0;
    if (krb5_parse_name(c, principal, &p)) return CC_BADNAME;
    /* troca só o principal: os creds ficam (o set_principal da v3) */
    k5_store_lock();
    k5_mcache *m = k5_store_find(h->name, 1);
    cc_int32 st = CC_NOERROR;
    if (!m || m->destroyed || !m->princ) st = CC_NO_EXIST;
    else { krb5_free_principal(c, m->princ); m->princ = p; p = 0; k5_store_touch(m); }
    k5_store_unlock();
    krb5_free_principal(c, p);
    return st;
}
cc_int32 cc_get_principal(k5o_cc_ctx *ctx, k5o_cc2 *h, char **out) {
    if (!ctx || !okcc(h) || !out) return CC_BAD_PARM;
    *out = 0;
    if (!exists(h->name)) return CC_NO_EXIST;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_ccache cc = 0;
    krb5_principal p = 0;
    krb5_error_code rc = open_api(c, h->name, &cc);
    if (!rc) { rc = krb5_cc_get_principal(c, cc, &p); krb5_cc_close(c, cc); }
    if (!rc) { rc = krb5_unparse_name(c, p, out); krb5_free_principal(c, p); }
    return map(rc);
}

/* ===================================================================================================== creds */
static krb5_error_code from_cc_data(const k5o_cc_data *d, krb5_data *out) { return k5o_data_dup(out, d->data ? d->data : "", d->length); }
static void free_cc_data_v(k5o_cc_data **v) {
    for (k5o_cc_data **p = v; p && *p; p++) { free((*p)->data); free(*p); }
    free(v);
}
static krb5_error_code v5_to_creds(krb5_context c, const k5o_cc_v5 *v, krb5_creds *cr) {
    memset(cr, 0, sizeof *cr);
    cr->magic = KV5M_(16);
    krb5_error_code rc = 0;
    if (!v->client || !v->server) return EINVAL_;
    if ((rc = krb5_parse_name(c, v->client, &cr->client)) || (rc = krb5_parse_name(c, v->server, &cr->server))) goto fail;
    cr->keyblock.magic = KV5M_(3);
    cr->keyblock.enctype = (krb5_enctype)v->keyblock.type;
    cr->keyblock.length = v->keyblock.length;
    if (v->keyblock.length) {
        if (!(cr->keyblock.contents = malloc(v->keyblock.length))) { rc = ENOMEM_; goto fail; }
        memcpy(cr->keyblock.contents, v->keyblock.data, v->keyblock.length);
    }
    cr->times.authtime = (krb5_timestamp)v->authtime;
    cr->times.starttime = (krb5_timestamp)v->starttime;
    cr->times.endtime = (krb5_timestamp)v->endtime;
    cr->times.renew_till = (krb5_timestamp)v->renew_till;
    cr->is_skey = v->is_skey ? 1 : 0;
    cr->ticket_flags = (krb5_flags)v->ticket_flags;
    if ((rc = from_cc_data(&v->ticket, &cr->ticket)) || (rc = from_cc_data(&v->second_ticket, &cr->second_ticket))) goto fail;
    if (v->addresses && v->addresses[0]) {
        int n = 0;
        while (v->addresses[n]) n++;
        if (!(cr->addresses = calloc((size_t)n + 1, sizeof *cr->addresses))) { rc = ENOMEM_; goto fail; }
        for (int i = 0; i < n; i++) {
            krb5_address *a = calloc(1, sizeof *a);
            if (!a || !(a->contents = malloc(v->addresses[i]->length ? v->addresses[i]->length : 1))) { free(a); rc = ENOMEM_; goto fail; }
            a->magic = KV5M_(34);
            a->addrtype = (krb5_addrtype)v->addresses[i]->type;
            a->length = v->addresses[i]->length;
            memcpy(a->contents, v->addresses[i]->data, a->length);
            cr->addresses[i] = a;
        }
    }
    if (v->authdata && v->authdata[0]) {
        int n = 0;
        while (v->authdata[n]) n++;
        if (!(cr->authdata = calloc((size_t)n + 1, sizeof *cr->authdata))) { rc = ENOMEM_; goto fail; }
        for (int i = 0; i < n; i++) {
            krb5_authdata *a = calloc(1, sizeof *a);
            if (!a || !(a->contents = malloc(v->authdata[i]->length ? v->authdata[i]->length : 1))) { free(a); rc = ENOMEM_; goto fail; }
            a->magic = KV5M_(10);
            a->ad_type = (krb5_authdatatype)v->authdata[i]->type;
            a->length = v->authdata[i]->length;
            memcpy(a->contents, v->authdata[i]->data, a->length);
            cr->authdata[i] = a;
        }
    }
    return 0;
fail:
    krb5_free_cred_contents(c, cr);
    return rc;
}
static int to_cc_data(k5o_cc_data *d, cc_uint32 type, const void *p, unsigned n) {
    d->type = type;
    d->length = n;
    d->data = malloc(n ? n : 1);
    if (!d->data) return -1;
    if (n) memcpy(d->data, p, n);
    return 0;
}
static void free_v5(k5o_cc_v5 *v) {
    if (!v) return;
    free(v->client);
    free(v->server);
    if (v->keyblock.data) { memset(v->keyblock.data, 0, v->keyblock.length); free(v->keyblock.data); }
    free_cc_data_v(v->addresses);
    free(v->ticket.data);
    free(v->second_ticket.data);
    free_cc_data_v(v->authdata);
    free(v);
}
static k5o_cc_v5 *creds_to_v5(krb5_context c, const krb5_creds *cr) {
    k5o_cc_v5 *v = calloc(1, sizeof *v);
    if (!v) return 0;
    if (krb5_unparse_name(c, cr->client, &v->client) || krb5_unparse_name(c, cr->server, &v->server)) goto fail;
    if (to_cc_data(&v->keyblock, (cc_uint32)cr->keyblock.enctype, cr->keyblock.contents, cr->keyblock.length)) goto fail;
    v->authtime = (cc_time_t)cr->times.authtime;
    v->starttime = (cc_time_t)cr->times.starttime;
    v->endtime = (cc_time_t)cr->times.endtime;
    v->renew_till = (cc_time_t)cr->times.renew_till;
    v->is_skey = cr->is_skey ? 1 : 0;
    v->ticket_flags = (cc_uint32)cr->ticket_flags;
    if (to_cc_data(&v->ticket, 0, cr->ticket.data, cr->ticket.length)) goto fail;
    if (to_cc_data(&v->second_ticket, 0, cr->second_ticket.data, cr->second_ticket.length)) goto fail;
    int n = 0;
    while (cr->addresses && cr->addresses[n]) n++;
    if (!(v->addresses = calloc((size_t)n + 1, sizeof *v->addresses))) goto fail;
    for (int i = 0; i < n; i++) {
        if (!(v->addresses[i] = calloc(1, sizeof **v->addresses))) goto fail;
        if (to_cc_data(v->addresses[i], (cc_uint32)cr->addresses[i]->addrtype, cr->addresses[i]->contents, cr->addresses[i]->length)) goto fail;
    }
    n = 0;
    while (cr->authdata && cr->authdata[n]) n++;
    if (!(v->authdata = calloc((size_t)n + 1, sizeof *v->authdata))) goto fail;
    for (int i = 0; i < n; i++) {
        if (!(v->authdata[i] = calloc(1, sizeof **v->authdata))) goto fail;
        if (to_cc_data(v->authdata[i], (cc_uint32)cr->authdata[i]->ad_type, cr->authdata[i]->contents, cr->authdata[i]->length)) goto fail;
    }
    return v;
fail:
    free_v5(v);
    return 0;
}
cc_int32 cc_store(k5o_cc_ctx *ctx, k5o_cc2 *h, k5o_cred_union in) {
    if (!ctx || !okcc(h)) return CC_BAD_PARM;
    if (in.cred_type == CC_CRED_V4) return CC_ERR_CRED_VERSION;
    if (in.cred_type != CC_CRED_V5 || !in.cred.pV5Cred) return CC_BAD_PARM;
    if (!exists(h->name)) return CC_NO_EXIST;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_creds cr;
    krb5_error_code rc = v5_to_creds(c, in.cred.pV5Cred, &cr);
    if (rc) return rc == EINVAL_ ? CC_BAD_PARM : map(rc);
    krb5_ccache cc = 0;
    rc = open_api(c, h->name, &cc);
    if (!rc) { rc = krb5_cc_store_cred(c, cc, &cr); krb5_cc_close(c, cc); }
    krb5_free_cred_contents(c, &cr);
    return map(rc);
}
cc_int32 cc_remove_cred(k5o_cc_ctx *ctx, k5o_cc2 *h, k5o_cred_union in) {
    if (!ctx || !okcc(h)) return CC_BAD_PARM;
    if (in.cred_type == CC_CRED_V4) return CC_ERR_CRED_VERSION;
    if (in.cred_type != CC_CRED_V5 || !in.cred.pV5Cred) return CC_BAD_PARM;
    if (!exists(h->name)) return CC_NO_EXIST;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_creds cr;
    krb5_error_code rc = v5_to_creds(c, in.cred.pV5Cred, &cr);
    if (rc) return rc == EINVAL_ ? CC_BAD_PARM : map(rc);
    krb5_ccache cc = 0;
    rc = open_api(c, h->name, &cc);
    /* o v2 remove pelo par cliente/servidor e pelos tempos exatos (como o MIT) */
    if (!rc) { rc = krb5_cc_remove_cred(c, cc, 0x8 /* MATCH_TIMES_EXACT */, &cr); krb5_cc_close(c, cc); }
    krb5_free_cred_contents(c, &cr);
    return rc == KRB5_CC_NOTFOUND ? CC_NOTFOUND : map(rc);
}
cc_int32 cc_free_creds(k5o_cc_ctx *ctx, k5o_cred_union **io) {
    if (!ctx || !io || !*io) return CC_BAD_PARM;
    if ((*io)->cred_type == CC_CRED_V5) free_v5((*io)->cred.pV5Cred);
    else if ((*io)->cred_type == CC_CRED_V4) free((*io)->cred.pV4Cred);
    else return CC_ERR_CRED_VERSION;
    free(*io);
    *io = 0;
    return CC_NOERROR;
}
cc_int32 cc_free_principal(k5o_cc_ctx *ctx, char **io) {
    if (!ctx || !io || !*io) return CC_BAD_PARM;
    free(*io);
    *io = 0;
    return CC_NOERROR;
}
cc_int32 cc_free_name(k5o_cc_ctx *ctx, char **io) { return cc_free_principal(ctx, io); }

/* ===================================================================================================== iteradores */
cc_int32 cc_seq_fetch_NCs_begin(k5o_cc_ctx *ctx, k5o_cit **out) {
    if (!ctx || !out) return CC_BAD_PARM;
    k5o_cit *it = calloc(1, sizeof *it);
    if (!it) return CC_NOMEM;
    it->magic = CIT_MAGIC;
    it->kind = 0;
    if (!(it->names = snapshot(&it->n))) { free(it); return CC_NOMEM; }
    *out = it;
    return CC_NOERROR;
}
cc_int32 cc_seq_fetch_NCs_next(k5o_cc_ctx *ctx, k5o_cc2 **out, k5o_cit *it) {
    if (!ctx || !out || !it || it->magic != CIT_MAGIC || it->kind != 0) return CC_BAD_PARM;
    *out = 0;
    while (it->i < it->n) {
        const char *nm = it->names[it->i++];
        if (!exists(nm)) continue;                                      /* destruído depois do begin */
        return (*out = new_handle(nm)) ? CC_NOERROR : CC_NOMEM;
    }
    return CC_END;
}
cc_int32 cc_seq_fetch_NCs_end(k5o_cc_ctx *ctx, k5o_cit **io) {
    if (!ctx || !io || !*io || (*io)->magic != CIT_MAGIC || (*io)->kind != 0) return CC_BAD_PARM;
    free_names((*io)->names);
    (*io)->magic = 0;
    free(*io);
    *io = 0;
    return CC_NOERROR;
}
cc_int32 cc_seq_fetch_creds_begin(k5o_cc_ctx *ctx, const k5o_cc2 *h, k5o_cit **out) {
    if (!ctx || !okcc(h) || !out) return CC_BAD_PARM;
    *out = 0;
    if (!exists(h->name)) return CC_NO_EXIST;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    k5o_cit *it = calloc(1, sizeof *it);
    if (!it) return CC_NOMEM;
    it->magic = CIT_MAGIC;
    it->kind = 1;
    krb5_error_code rc = open_api(c, h->name, &it->cc);
    if (!rc) rc = krb5_cc_start_seq_get(c, it->cc, &it->cur);
    if (rc) {
        if (it->cc) krb5_cc_close(c, it->cc);
        free(it);
        return map(rc);
    }
    *out = it;
    return CC_NOERROR;
}
cc_int32 cc_seq_fetch_creds_next(k5o_cc_ctx *ctx, k5o_cred_union **out, k5o_cit *it) {
    if (!ctx || !out || !it || it->magic != CIT_MAGIC || it->kind != 1) return CC_BAD_PARM;
    *out = 0;
    krb5_context c = cctx();
    if (!c) return CC_NOMEM;
    krb5_creds cr;
    memset(&cr, 0, sizeof cr);
    krb5_error_code rc = krb5_cc_next_cred(c, it->cc, &it->cur, &cr);
    if (rc == KRB5_CC_END) return CC_END;
    if (rc) return map(rc);
    k5o_cred_union *u = calloc(1, sizeof *u);
    k5o_cc_v5 *v = u ? creds_to_v5(c, &cr) : 0;
    krb5_free_cred_contents(c, &cr);
    if (!v) { free(u); return CC_NOMEM; }
    u->cred_type = CC_CRED_V5;
    u->cred.pV5Cred = v;
    *out = u;
    return CC_NOERROR;
}
cc_int32 cc_seq_fetch_creds_end(k5o_cc_ctx *ctx, k5o_cit **io) {
    if (!ctx || !io || !*io || (*io)->magic != CIT_MAGIC || (*io)->kind != 1) return CC_BAD_PARM;
    krb5_context c = cctx();
    if (c) {
        krb5_cc_end_seq_get(c, (*io)->cc, &(*io)->cur);
        krb5_cc_close(c, (*io)->cc);
    }
    (*io)->magic = 0;
    free(*io);
    *io = 0;
    return CC_NOERROR;
}
