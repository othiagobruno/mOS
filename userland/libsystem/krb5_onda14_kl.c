/*
 * mOS libSystem — Kerberos.framework, onda 14, parte 4: a KerberosLogin (KL*) sobre o krb5. Principais (KLPrincipal
 * guarda um krb5_principal), opções de login (tempo de vida, renovável, encaminhável, proxiable, sem endereços, início,
 * serviço), a lista de reinos (os do [realms] do profile mais o reino padrão, mutável no processo), os tickets da
 * coleção de caches (a mesma do CCAPI) e as mensagens do com_err. O que no macOS abre um diálogo (KLAcquireNewTickets,
 * KLChangePassword...) não tem agente de interface aqui e devolve klCantDisplayUIErr, como a KL documenta para
 * processos sem interface; o que fala com o KDC segue o caminho real do krb5 e devolve o erro dele.
 * Os parâmetros nulos seguem o medido no macOS: klParameterErr nas funções de principal, EINVAL nas de credencial.
 */
#include "krb5_onda14.h"

typedef i32 KLStatus;
typedef u32 KLKerberosVersion, KLDefaultLoginOption, KLDialogIdentifier, KLIndex, KLLifetime, KLTime, KLSize, KLRefCon;
typedef i8 KLBoolean;
typedef void (*KLIdleCallback)(KLRefCon);

enum {
    klNoErr = 0, klParameterErr = 19276, klBadPrincipalErr, klBadPasswordErr, klBadLoginOptionsErr, klInvalidVersionErr,
    klCapsLockErr, klBadV5ContextErr,
    klBufferTooSmallErr = 19376, klBufferTooLargeErr, klInvalidOptionErr, klBadOptionValueErr,
    klUserCanceledErr = 19476, klMemFullErr, klPreferencesReadErr, klPreferencesWriteErr, klV5InitializationFailedErr,
    klPrincipalDoesNotExistErr, klSystemDefaultDoesNotExistErr, klCredentialsExpiredErr, klNoRealmsErr,
    klRealmDoesNotExistErr, klNoCredentialsErr, klCredentialsBadAddressErr, klCacheDoesNotExistErr, klNoHostnameErr,
    klCredentialsNeedValidationErr,
    klPasswordMismatchErr = 19576, klInsecurePasswordErr, klPasswordChangeFailedErr,
    klCantContactServerErr = 19776, klCantDisplayUIErr, klServerInsecureErr
};
#define KL_V4 1u
#define KL_V5 2u
#define TKT_FLG_INVALID 0x01000000
#define KDC_OPT_FORWARDABLE 0x40000000
#define KDC_OPT_PROXIABLE 0x10000000
#define KDC_OPT_RENEWABLE 0x00800000
#define FOURCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))

char *strerror(int);
long write(int fd, const void *b, unsigned long n);
krb5_error_code krb5_set_default_realm(krb5_context, const char *);
krb5_error_code krb5_cc_new_unique(krb5_context, const char *, const char *, krb5_ccache *);
krb5_error_code krb5_cc_set_default_name(krb5_context, const char *);
krb5_error_code krb5_os_localaddr(krb5_context, krb5_address ***);
krb5_error_code krb5_get_renewed_creds(krb5_context, krb5_creds *, krb5_principal, krb5_ccache, char *);
krb5_error_code krb5_get_validated_creds(krb5_context, krb5_creds *, krb5_principal, krb5_ccache, char *);
krb5_error_code krb5_verify_init_creds(krb5_context, krb5_creds *, krb5_principal, krb5_keytab, krb5_ccache *, krb5_verify_init_creds_opt *);
krb5_error_code krb5_change_password(krb5_context, krb5_creds *, char *, int *, krb5_data *, krb5_data *);

struct kim_identity_opaque { u32 magic; krb5_principal p; };
struct kim_options_opaque {
    u32 magic;
    KLLifetime life, rlife;
    int has_life, has_rlife, renewable;
    KLBoolean fwd, prx, addrless;
    KLTime start;
    char *service;
};
typedef struct kim_identity_opaque *KLPrincipal;
typedef struct kim_options_opaque *KLLoginOptions;
#define KLP_MAGIC 0x4b4c5052u
#define KLO_MAGIC 0x4b4c4f50u

/* ===================================================================================================== estado */
static volatile int g_lock;
static krb5_context g_ctx;
static char **g_realms;
static int g_nrealms, g_realms_init;
static KLIdleCallback g_idle;
static KLRefCon g_idle_ref;
static const void *g_appopts;
static void lk(void) { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void ulk(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }
static krb5_context ctx(void) {
    if (g_ctx) return g_ctx;
    krb5_context c = 0;
    if (krb5_init_context(&c)) return 0;
    lk();
    if (!g_ctx) { g_ctx = c; c = 0; }
    ulk();
    if (c) krb5_free_context(c);
    return g_ctx;
}
static KLStatus kl_ret(krb5_error_code rc) { return (KLStatus)rc; }
static char *dupstr(const char *s) { return s ? strdup(s) : 0; }

/* ---- padrões de login (in-process, com os valores iniciais do profile) */
static struct {
    int init;
    char name[256], inst[256];
    KLBoolean remember_princ, remember_extras, renewable, fwd, prx, addrless;
    KLLifetime min_life, max_life, life, min_rlife, max_rlife, rlife;
} g_def;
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
static void defaults_init(void) {
    if (g_def.init) return;
    krb5_context c = ctx();
    g_def.remember_princ = 1;
    g_def.remember_extras = 1;
    g_def.min_life = 5 * 60;
    g_def.max_life = 7 * 86400;
    g_def.life = (KLLifetime)prof_deltat(c, "ticket_lifetime", 10 * 3600);
    g_def.rlife = (KLLifetime)prof_deltat(c, "renew_lifetime", 7 * 86400);
    g_def.renewable = prof_deltat(c, "renew_lifetime", 0) > 0;
    g_def.min_rlife = 10 * 60;
    g_def.max_rlife = 30 * 86400;
    g_def.fwd = (KLBoolean)prof_bool(c, "forwardable", 0);
    g_def.prx = (KLBoolean)prof_bool(c, "proxiable", 0);
    g_def.addrless = (KLBoolean)prof_bool(c, "noaddresses", 1);
    g_def.init = 1;
}

/* ---- lista de reinos */
static void realms_init(void) {
    if (g_realms_init) return;
    g_realms_init = 1;
    krb5_context c = ctx();
    char *def = 0;
    if (c) krb5_get_default_realm(c, &def);
    char **names = 0;
    static const char *const sect[] = {"realms", 0};
    if (c && c->profile) profile_get_subsection_names(c->profile, (const char **)sect, &names);
    int n = 0;
    for (char **x = names; x && *x; x++) n++;
    g_realms = calloc((size_t)n + 2, sizeof *g_realms);
    if (!g_realms) { if (names) profile_free_list(names); if (def) krb5_free_default_realm(c, def); return; }
    if (def) g_realms[g_nrealms++] = strdup(def);
    for (char **x = names; x && *x; x++) {
        int dup = 0;
        for (int i = 0; i < g_nrealms; i++) if (g_realms[i] && !strcmp(g_realms[i], *x)) dup = 1;
        if (!dup) g_realms[g_nrealms++] = strdup(*x);
    }
    if (names) profile_free_list(names);
    if (def) krb5_free_default_realm(c, def);
}
static int realm_find(const char *r) {
    for (int i = 0; i < g_nrealms; i++) if (g_realms[i] && !strcmp(g_realms[i], r)) return i;
    return -1;
}

/* ===================================================================================================== principais */
static KLStatus wrap(krb5_principal p, KLPrincipal *out) {
    KLPrincipal k = calloc(1, sizeof *k);
    if (!k) { krb5_free_principal(ctx(), p); return klMemFullErr; }
    k->magic = KLP_MAGIC;
    k->p = p;
    *out = k;
    return klNoErr;
}
static int okp(KLPrincipal p) { return p && p->magic == KLP_MAGIC && p->p; }
KLStatus KLCreatePrincipalFromTriplet(const char *name, const char *inst, const char *realm, KLPrincipal *out) {
    if (!name || !realm || !out) return klParameterErr;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_principal p = 0;
    krb5_error_code rc = inst ? krb5_build_principal(c, &p, (unsigned)strlen(realm), realm, name, inst, (char *)0)
                              : krb5_build_principal(c, &p, (unsigned)strlen(realm), realm, name, (char *)0);
    if (rc) return klBadPrincipalErr;
    return wrap(p, out);
}
KLStatus KLCreatePrincipalFromString(const char *full, KLKerberosVersion v, KLPrincipal *out) {
    if (!full || !out) return klParameterErr;
    if (v == KL_V4) return klInvalidVersionErr;                         /* o Kerberos 4 não existe mais (medido) */
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_principal p = 0;
    if (krb5_parse_name(c, full, &p)) return klBadPrincipalErr;
    return wrap(p, out);
}
KLStatus KLCreatePrincipalFromKerberos5Principal(krb5_principal in, KLPrincipal *out) {
    if (!in || !out) return klParameterErr;
    krb5_principal p = 0;
    krb5_error_code rc = krb5_copy_principal(ctx(), in, &p);
    if (rc) return kl_ret(rc);
    return wrap(p, out);
}
KLStatus KLCreatePrincipalFromPrincipal(KLPrincipal in, KLPrincipal *out) {
    if (!okp(in) || !out) return klParameterErr;
    return KLCreatePrincipalFromKerberos5Principal(in->p, out);
}
KLStatus KLGetTripletFromPrincipal(KLPrincipal in, char **name, char **inst, char **realm) {
    if (!okp(in) || !name || !inst || !realm) return klParameterErr;
    krb5_principal p = in->p;
    if (p->length < 1 || p->length > 2) return klInvalidOptionErr;      /* três ou mais componentes (medido) */
    char *n = k5o_data_str(&p->data[0]), *i = p->length > 1 ? k5o_data_str(&p->data[1]) : strdup(""), *r = k5o_data_str(&p->realm);
    if (!n || !i || !r) { free(n); free(i); free(r); return klMemFullErr; }
    *name = n; *inst = i; *realm = r;
    return klNoErr;
}
KLStatus KLGetStringFromPrincipal(KLPrincipal in, KLKerberosVersion v, char **out) {
    if (!okp(in) || !out) return klParameterErr;
    if (v == KL_V4) return klInvalidVersionErr;
    char *s = 0;
    krb5_error_code rc = krb5_unparse_name(ctx(), in->p, &s);
    if (rc) return kl_ret(rc);
    *out = s;
    return klNoErr;
}
KLStatus KLGetDisplayStringFromPrincipal(KLPrincipal in, KLKerberosVersion v, char **out) {
    /* no macOS o texto de exibição é o mesmo do texto do principal, com os escapes (medido) */
    return KLGetStringFromPrincipal(in, v, out);
}
KLStatus KLComparePrincipal(KLPrincipal a, KLPrincipal b, KLBoolean *eq) {
    if (!okp(a) || !okp(b) || !eq) return klParameterErr;
    *eq = krb5_principal_compare(ctx(), a->p, b->p) ? 1 : 0;
    return klNoErr;
}
KLStatus KLDisposePrincipal(KLPrincipal p) {
    if (!okp(p)) return klParameterErr;
    krb5_free_principal(ctx(), p->p);
    p->magic = 0;
    free(p);
    return klNoErr;
}
KLStatus KLDisposeString(char *s) {
    if (!s) return klParameterErr;
    free(s);
    return klNoErr;
}

/* ===================================================================================================== opções de login */
static int oko(KLLoginOptions o) { return o && o->magic == KLO_MAGIC; }
KLStatus KLCreateLoginOptions(KLLoginOptions *out) {
    if (!out) return klParameterErr;
    lk();
    defaults_init();
    ulk();
    KLLoginOptions o = calloc(1, sizeof *o);
    if (!o) return klMemFullErr;
    o->magic = KLO_MAGIC;
    o->life = g_def.life;
    o->rlife = g_def.rlife;
    o->renewable = g_def.renewable;
    o->fwd = g_def.fwd;
    o->prx = g_def.prx;
    o->addrless = g_def.addrless;
    *out = o;
    return klNoErr;
}
KLStatus KLLoginOptionsSetTicketLifetime(KLLoginOptions o, KLLifetime v) {
    if (!oko(o)) return klBadLoginOptionsErr;
    o->life = v; o->has_life = 1;
    return klNoErr;
}
KLStatus KLLoginOptionsSetForwardable(KLLoginOptions o, KLBoolean v) { if (!oko(o)) return klBadLoginOptionsErr; o->fwd = v ? 1 : 0; return klNoErr; }
KLStatus KLLoginOptionsSetProxiable(KLLoginOptions o, KLBoolean v) { if (!oko(o)) return klBadLoginOptionsErr; o->prx = v ? 1 : 0; return klNoErr; }
KLStatus KLLoginOptionsSetAddressless(KLLoginOptions o, KLBoolean v) { if (!oko(o)) return klBadLoginOptionsErr; o->addrless = v ? 1 : 0; return klNoErr; }
KLStatus KLLoginOptionsSetRenewableLifetime(KLLoginOptions o, KLLifetime v) {
    if (!oko(o)) return klBadLoginOptionsErr;
    o->rlife = v; o->has_rlife = 1; o->renewable = v > 0;
    return klNoErr;
}
KLStatus KLLoginOptionsSetTicketStartTime(KLLoginOptions o, KLTime t) { if (!oko(o)) return klBadLoginOptionsErr; o->start = t; return klNoErr; }
KLStatus KLLoginOptionsSetServiceName(KLLoginOptions o, const char *svc) {
    if (!oko(o)) return klBadLoginOptionsErr;
    char *s = 0;
    if (svc && !(s = strdup(svc))) return klMemFullErr;
    free(o->service);
    o->service = s;
    return klNoErr;
}
KLStatus KLDisposeLoginOptions(KLLoginOptions o) {
    if (!oko(o)) return klBadLoginOptionsErr;
    free(o->service);
    o->magic = 0;
    free(o);
    return klNoErr;
}

/* KLGetDefaultLoginOption/KLSetDefaultLoginOption: buffer nulo = só o tamanho; booleanos de 1 byte, tempos de 4 */
static int opt_slot(u32 opt, void **p, KLSize *sz, int *is_str) {
    *is_str = 0;
    switch (opt) {
    case FOURCC('n', 'a', 'm', 'e'): *p = g_def.name; *is_str = 1; return 1;
    case FOURCC('i', 'n', 's', 't'): *p = g_def.inst; *is_str = 1; return 1;
    case FOURCC('p', 'r', 'i', 'n'): *p = &g_def.remember_princ; *sz = 1; return 1;
    case FOURCC('e', 'x', 't', 'r'): *p = &g_def.remember_extras; *sz = 1; return 1;
    case FOURCC('-', 'l', 'i', 'f'): *p = &g_def.min_life; *sz = 4; return 1;
    case FOURCC('+', 'l', 'i', 'f'): *p = &g_def.max_life; *sz = 4; return 1;
    case FOURCC('0', 'l', 'i', 'f'): *p = &g_def.life; *sz = 4; return 1;
    case FOURCC('0', 'r', 't', 'x'): *p = &g_def.renewable; *sz = 1; return 1;
    case FOURCC('-', 'r', 'l', 'f'): *p = &g_def.min_rlife; *sz = 4; return 1;
    case FOURCC('+', 'r', 'l', 'f'): *p = &g_def.max_rlife; *sz = 4; return 1;
    case FOURCC('0', 'r', 'l', 'f'): *p = &g_def.rlife; *sz = 4; return 1;
    case FOURCC('0', 'f', 'w', 'd'): *p = &g_def.fwd; *sz = 1; return 1;
    case FOURCC('0', 'p', 'r', 'x'): *p = &g_def.prx; *sz = 1; return 1;
    case FOURCC('0', 'a', 'd', 'r'): *p = &g_def.addrless; *sz = 1; return 1;
    }
    return 0;
}
KLStatus KLGetDefaultLoginOption(const KLDefaultLoginOption opt, void *buf, KLSize *size) {
    if (!size) return klParameterErr;
    lk();
    defaults_init();
    void *p;
    KLSize need = 0;
    int is_str;
    KLStatus st = klNoErr;
    if (!opt_slot(opt, &p, &need, &is_str)) st = klInvalidOptionErr;
    else {
        if (is_str) need = (KLSize)strlen((char *)p);                    /* sem o NUL, como a KL */
        if (!buf) *size = need;
        else if (*size < need) st = klBufferTooSmallErr;
        else { memcpy(buf, p, need); *size = need; }
    }
    ulk();
    return st;
}
KLStatus KLSetDefaultLoginOption(const KLDefaultLoginOption opt, const void *buf, const KLSize size) {
    lk();
    defaults_init();
    void *p;
    KLSize need = 0;
    int is_str;
    KLStatus st = klNoErr;
    if (!opt_slot(opt, &p, &need, &is_str)) st = klInvalidOptionErr;
    else if (!buf && size) st = klParameterErr;
    else if (is_str) {
        if (size >= 256) st = klBufferTooLargeErr;
        else { memcpy(p, buf, size); ((char *)p)[size] = 0; }
    } else if (size != need) st = klBadOptionValueErr;
    else if (need == 1) *(KLBoolean *)p = *(const KLBoolean *)buf ? 1 : 0;
    else memcpy(p, buf, 4);
    ulk();
    return st;
}

/* ===================================================================================================== reinos */
KLSize KLCountKerberosRealms(void) {
    lk(); realms_init(); KLSize n = (KLSize)g_nrealms; ulk();
    return n;
}
KLStatus KLGetKerberosRealm(KLIndex i, char **out) {
    if (!out) return klParameterErr;
    lk();
    realms_init();
    KLStatus st = klNoErr;
    if (i >= (KLIndex)g_nrealms) st = klRealmDoesNotExistErr;
    else if (!(*out = dupstr(g_realms[i]))) st = klMemFullErr;
    ulk();
    return st;
}
KLStatus KLFindKerberosRealmByName(const char *name, KLIndex *out) {
    if (!name || !out) return klParameterErr;
    lk();
    realms_init();
    int i = realm_find(name);
    ulk();
    if (i < 0) return klRealmDoesNotExistErr;
    *out = (KLIndex)i;
    return klNoErr;
}
KLStatus KLSetKerberosRealm(KLIndex i, const char *name) {
    if (!name) return klParameterErr;
    lk();
    realms_init();
    KLStatus st = klNoErr;
    if (i >= (KLIndex)g_nrealms) st = klRealmDoesNotExistErr;
    else {
        char *s = strdup(name);
        if (!s) st = klMemFullErr;
        else { free(g_realms[i]); g_realms[i] = s; }
    }
    ulk();
    return st;
}
KLStatus KLRemoveKerberosRealm(KLIndex i) {
    lk();
    realms_init();
    KLStatus st = klNoErr;
    if (i >= (KLIndex)g_nrealms) st = klRealmDoesNotExistErr;
    else {
        free(g_realms[i]);
        memmove(&g_realms[i], &g_realms[i + 1], (size_t)(g_nrealms - (int)i - 1) * sizeof *g_realms);
        g_nrealms--;
    }
    ulk();
    return st;
}
KLStatus KLInsertKerberosRealm(KLIndex before, const char *name) {
    if (!name) return klParameterErr;
    lk();
    realms_init();
    KLStatus st = klNoErr;
    int at = before == 0xFFFF || before > (KLIndex)g_nrealms ? g_nrealms : (int)before;   /* realmList_End */
    int had = realm_find(name);
    char **nv = had >= 0 ? g_realms : realloc(g_realms, (size_t)(g_nrealms + 2) * sizeof *nv);
    char *s = had >= 0 ? 0 : strdup(name);
    if (had >= 0) st = klNoErr;                                         /* já está na lista */
    else if (!nv || !s) { free(s); st = klMemFullErr; if (nv) g_realms = nv; }
    else {
        g_realms = nv;
        memmove(&g_realms[at + 1], &g_realms[at], (size_t)(g_nrealms - at) * sizeof *g_realms);
        g_realms[at] = s;
        g_nrealms++;
        g_realms[g_nrealms] = 0;
    }
    ulk();
    return st;
}
KLStatus KLRemoveAllKerberosRealms(void) {
    lk();
    realms_init();
    for (int i = 0; i < g_nrealms; i++) free(g_realms[i]);
    g_nrealms = 0;
    ulk();
    return klNoErr;
}
KLStatus KLGetKerberosDefaultRealmByName(char **out) {
    if (!out) return klParameterErr;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    char *r = 0;
    krb5_error_code rc = krb5_get_default_realm(c, &r);
    if (rc) return klNoRealmsErr;
    *out = strdup(r);
    krb5_free_default_realm(c, r);
    return *out ? klNoErr : klMemFullErr;
}
KLStatus KLGetKerberosDefaultRealm(KLIndex *out) {
    if (!out) return klParameterErr;
    char *r = 0;
    KLStatus st = KLGetKerberosDefaultRealmByName(&r);
    if (st) return st;
    lk();
    realms_init();
    int i = realm_find(r);
    ulk();
    free(r);
    if (i < 0) return klRealmDoesNotExistErr;
    *out = (KLIndex)i;
    return klNoErr;
}
KLStatus KLSetKerberosDefaultRealmByName(const char *name) {
    if (!name) return klParameterErr;
    lk();
    realms_init();
    int i = realm_find(name);
    ulk();
    if (i < 0) return klRealmDoesNotExistErr;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    return kl_ret(krb5_set_default_realm(c, name));
}
KLStatus KLSetKerberosDefaultRealm(KLIndex i) {
    char *r = 0;
    KLStatus st = KLGetKerberosRealm(i, &r);
    if (st) return st;
    st = KLSetKerberosDefaultRealmByName(r);
    free(r);
    return st;
}

/* ===================================================================================================== caches */
/* o cache do principal (ou o padrão, sem principal) */
static krb5_error_code find_cache(krb5_context c, KLPrincipal p, krb5_ccache *cc) {
    if (p) {
        if (!okp(p)) return EINVAL_;
        return krb5_cc_cache_match(c, p->p, cc);
    }
    krb5_error_code rc = krb5_cc_default(c, cc);
    if (rc) return rc;
    krb5_principal pr = 0;
    rc = krb5_cc_get_principal(c, *cc, &pr);                            /* cache padrão vazio = sem cache */
    if (rc) { krb5_cc_close(c, *cc); *cc = 0; return KRB5_CC_NOTFOUND; }
    krb5_free_principal(c, pr);
    return 0;
}
static krb5_error_code find_tgt(krb5_context c, krb5_ccache cc, krb5_creds *out) {
    krb5_creds m;
    memset(&m, 0, sizeof m);
    krb5_error_code rc = krb5_cc_get_principal(c, cc, &m.client);
    if (rc) return rc;
    char *r = k5o_data_str(&m.client->realm);
    rc = r ? krb5_build_principal(c, &m.server, m.client->realm.length, r, "krbtgt", r, (char *)0) : ENOMEM_;
    free(r);
    memset(out, 0, sizeof *out);
    if (!rc) rc = krb5_cc_retrieve_cred(c, cc, 0, &m, out);
    krb5_free_cred_contents(c, &m);
    return rc;
}
static KLStatus out_name(krb5_context c, krb5_ccache cc, char **out) {
    if (!out) return klNoErr;
    const char *n = krb5_cc_get_name(c, cc);
    *out = dupstr(n ? n : "");
    return *out ? klNoErr : klMemFullErr;
}
KLStatus KLLastChangedTime(KLTime *out) {
    if (!out) return klParameterErr;
    *out = (KLTime)k5_store_change_time();
    return klNoErr;
}
KLStatus KLCacheHasValidTickets(KLPrincipal p, KLKerberosVersion v, KLBoolean *found, KLPrincipal *outp, char **ccname) {
    if (!found) return klParameterErr;
    *found = 0;
    if (outp) *outp = 0;
    if (ccname) *ccname = 0;
    if (v == KL_V4) return klInvalidVersionErr;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    if (find_cache(c, p, &cc)) return klNoErr;                          /* sem cache: sem tickets válidos (medido) */
    krb5_creds t;
    KLStatus st = klNoErr;
    if (!find_tgt(c, cc, &t)) {
        krb5_timestamp now = 0;
        krb5_timeofday(c, &now);
        if (t.times.endtime > now && !(t.ticket_flags & TKT_FLG_INVALID)) {
            *found = 1;
            if (outp) st = KLCreatePrincipalFromKerberos5Principal(t.client, outp);
            if (!st) st = out_name(c, cc, ccname);
        }
        krb5_free_cred_contents(c, &t);
    }
    krb5_cc_close(c, cc);
    return st;
}
static KLStatus tgt_time(KLPrincipal p, KLKerberosVersion v, KLTime *out, int end) {
    if (!out) return klParameterErr;
    if (v == KL_V4) return klInvalidVersionErr;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    krb5_error_code rc = find_cache(c, p, &cc);
    if (rc) return kl_ret(rc);
    krb5_creds t;
    rc = find_tgt(c, cc, &t);
    krb5_cc_close(c, cc);
    if (rc) return kl_ret(rc);
    *out = (KLTime)(end ? t.times.endtime : (t.times.starttime ? t.times.starttime : t.times.authtime));
    krb5_free_cred_contents(c, &t);
    return klNoErr;
}
KLStatus KLTicketStartTime(KLPrincipal p, KLKerberosVersion v, KLTime *out) { return tgt_time(p, v, out, 0); }
KLStatus KLTicketExpirationTime(KLPrincipal p, KLKerberosVersion v, KLTime *out) { return tgt_time(p, v, out, 1); }
KLStatus KLDestroyTickets(KLPrincipal p) {
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    krb5_error_code rc = find_cache(c, p, &cc);
    if (rc) return kl_ret(rc);
    return kl_ret(krb5_cc_destroy(c, cc));
}
KLStatus KLSetSystemDefaultCache(KLPrincipal p) {
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    krb5_error_code rc = find_cache(c, p, &cc);
    if (rc) return kl_ret(rc);
    const char *t = krb5_cc_get_type(c, cc), *n = krb5_cc_get_name(c, cc);
    if (t && !strcmp(t, "API")) k5_store_set_default_api(n);
    else {
        char full[512];
        snprintf(full, sizeof full, "%s:%s", t ? t : "", n ? n : "");
        rc = krb5_cc_set_default_name(c, full);
    }
    krb5_cc_close(c, cc);
    return kl_ret(rc);
}
/* guarda os creds novos no cache do principal (ou num cache novo da coleção), que vira o padrão */
static KLStatus store_new(krb5_context c, krb5_creds *cr, char **ccname) {
    krb5_ccache cc = 0;
    krb5_error_code rc = krb5_cc_cache_match(c, cr->client, &cc);
    if (rc) rc = krb5_cc_new_unique(c, "API", 0, &cc);
    if (rc) return kl_ret(rc);
    rc = krb5_cc_initialize(c, cc, cr->client);
    if (!rc) rc = krb5_cc_store_cred(c, cc, cr);
    if (!rc) {
        const char *t = krb5_cc_get_type(c, cc);
        if (t && !strcmp(t, "API")) k5_store_set_default_api(krb5_cc_get_name(c, cc));
        rc = out_name(c, cc, ccname);
    }
    krb5_cc_close(c, cc);
    return kl_ret(rc);
}

/* ===================================================================================================== aquisição */
static krb5_error_code acquire(krb5_context c, KLPrincipal p, KLLoginOptions o, const char *pw, krb5_keytab kt, krb5_creds *out) {
    struct kim_options_opaque def;
    if (!o) {
        lk(); defaults_init(); ulk();
        memset(&def, 0, sizeof def);
        def.magic = KLO_MAGIC; def.life = g_def.life; def.rlife = g_def.rlife; def.renewable = g_def.renewable;
        def.fwd = g_def.fwd; def.prx = g_def.prx; def.addrless = g_def.addrless;
        o = &def;
    } else if (!oko(o)) return klBadLoginOptionsErr;
    krb5_flags opts = (o->fwd ? KDC_OPT_FORWARDABLE : 0) | (o->prx ? KDC_OPT_PROXIABLE : 0) | (o->renewable ? KDC_OPT_RENEWABLE : 0);
    krb5_principal svc = 0;
    krb5_error_code rc = 0;
    if (o->service) {
        if ((rc = krb5_parse_name(c, o->service, &svc))) return rc;
        free(svc->realm.data);
        if ((rc = k5o_data_dup(&svc->realm, p->p->realm.data, p->p->realm.length))) { krb5_free_principal(c, svc); return rc; }
    }
    krb5_address **addrs = 0;
    if (!o->addrless) krb5_os_localaddr(c, &addrs);
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    krb5_timestamp start = o->start > (KLTime)now ? (krb5_timestamp)(o->start - (KLTime)now) : 0;
    memset(out, 0, sizeof *out);
    rc = k5o_as_exchange(c, p->p, svc, pw, 0, kt, opts, (krb5_deltat)o->life, o->renewable ? (krb5_deltat)o->rlife : 0, start, 0, addrs, out, 0);
    krb5_free_addresses(c, addrs);
    krb5_free_principal(c, svc);
    return rc;
}
static KLStatus new_with_password(KLPrincipal p, KLLoginOptions o, const char *pw, char **ccname) {
    if (ccname) *ccname = 0;
    if (!okp(p) || !pw) return EINVAL_;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_creds cr;
    krb5_error_code rc = acquire(c, p, o, pw, 0, &cr);
    if (rc) return kl_ret(rc);
    KLStatus st = store_new(c, &cr, ccname);
    krb5_free_cred_contents(c, &cr);
    return st;
}
KLStatus KLAcquireNewInitialTicketsWithPassword(KLPrincipal p, KLLoginOptions o, const char *pw, char **ccname) {
    return new_with_password(p, o, pw, ccname);
}
KLStatus KLAcquireNewTicketsWithPassword(KLPrincipal p, KLLoginOptions o, const char *pw, char **ccname) {
    return new_with_password(p, o, pw, ccname);
}
/* "Acquire" (sem New): os tickets válidos que já existem servem */
static int have_valid(KLPrincipal p, KLPrincipal *outp, char **ccname) {
    KLBoolean f = 0;
    if (KLCacheHasValidTickets(p, KL_V5, &f, outp, ccname)) return 0;
    return f;
}
KLStatus KLAcquireInitialTicketsWithPassword(KLPrincipal p, KLLoginOptions o, const char *pw, char **ccname) {
    if (ccname) *ccname = 0;
    if (okp(p) && have_valid(p, 0, ccname)) return klNoErr;
    return new_with_password(p, o, pw, ccname);
}
KLStatus KLAcquireTicketsWithPassword(KLPrincipal p, KLLoginOptions o, const char *pw, char **ccname) {
    return KLAcquireInitialTicketsWithPassword(p, o, pw, ccname);
}
/* as que pedem a senha num diálogo: sem agente de interface, klCantDisplayUIErr */
KLStatus KLAcquireInitialTickets(KLPrincipal p, KLLoginOptions o, KLPrincipal *outp, char **ccname) {
    (void)o;
    if (outp) *outp = 0;
    if (ccname) *ccname = 0;
    if (have_valid(p, outp, ccname)) return klNoErr;
    return klCantDisplayUIErr;
}
KLStatus KLAcquireTickets(KLPrincipal p, KLPrincipal *outp, char **ccname) { return KLAcquireInitialTickets(p, 0, outp, ccname); }
KLStatus KLAcquireNewInitialTickets(KLPrincipal p, KLLoginOptions o, KLPrincipal *outp, char **ccname) {
    (void)p; (void)o;
    if (outp) *outp = 0;
    if (ccname) *ccname = 0;
    return klCantDisplayUIErr;
}
KLStatus KLAcquireNewTickets(KLPrincipal p, KLPrincipal *outp, char **ccname) { return KLAcquireNewInitialTickets(p, 0, outp, ccname); }
KLStatus KLChangePassword(KLPrincipal p) {
    if (!okp(p)) return EINVAL_;
    return klCantDisplayUIErr;
}
KLStatus KLAcquireNewInitialTicketsWithKeytab(KLPrincipal p, KLLoginOptions o, const char *ktname, char **ccname) {
    if (ccname) *ccname = 0;
    if (!okp(p)) return EINVAL_;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_keytab kt = 0;
    krb5_error_code rc = ktname ? krb5_kt_resolve(c, ktname, &kt) : krb5_kt_default(c, &kt);
    if (rc) return kl_ret(rc);
    krb5_creds cr;
    rc = acquire(c, p, o, 0, kt, &cr);
    krb5_kt_close(c, kt);
    if (rc) return kl_ret(rc);
    KLStatus st = store_new(c, &cr, ccname);
    krb5_free_cred_contents(c, &cr);
    return st;
}
KLStatus KLAcquireNewInitialTicketCredentialsWithPassword(KLPrincipal p, KLLoginOptions o, const char *pw, krb5_context v5ctx,
                                                          KLBoolean *got4, KLBoolean *got5, void *v4, krb5_creds *v5) {
    (void)v4;
    if (got4) *got4 = 0;
    if (got5) *got5 = 0;
    if (!okp(p) || !pw || !v5ctx || !v5) return EINVAL_;
    krb5_error_code rc = acquire(v5ctx, p, o, pw, 0, v5);
    if (rc) return kl_ret(rc);
    if (got5) *got5 = 1;                                                /* nunca há creds v4 */
    return klNoErr;
}
KLStatus KLStoreNewInitialTicketCredentials(KLPrincipal p, krb5_context v5ctx, void *v4, krb5_creds *v5, char **ccname) {
    (void)v4;
    if (ccname) *ccname = 0;
    if (!v5ctx || !v5 || !v5->client) return EINVAL_;
    if (p && okp(p) && !krb5_principal_compare(v5ctx, p->p, v5->client)) return klBadPrincipalErr;
    return store_new(v5ctx, v5, ccname);
}

/* ===================================================================================================== verificar / renovar */
static int host_key(krb5_context c) {
    krb5_principal h = 0;
    krb5_keytab kt = 0;
    int ok = 0;
    if (!krb5_sname_to_principal(c, 0, "host", 3, &h) && !krb5_kt_default(c, &kt)) {
        krb5_keytab_entry e;
        memset(&e, 0, sizeof e);
        if (!krb5_kt_get_entry(c, kt, h, 0, 0, &e)) { ok = 1; krb5_kt_free_entry(c, &e); }
    }
    if (kt) krb5_kt_close(c, kt);
    krb5_free_principal(c, h);
    return ok;
}
static KLStatus verify(krb5_context c, krb5_creds *cr, KLBoolean fail) {
    krb5_verify_init_creds_opt vo = {1, fail ? 1 : 0};
    return kl_ret(krb5_verify_init_creds(c, cr, 0, 0, 0, &vo));
}
KLStatus KLVerifyInitialTicketCredentials(void *v4, krb5_creds *v5, KLBoolean fail) {
    (void)v4;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    /* sem a chave host/ no keytab não há o que verificar: só falha se pedirem (como o macOS sem keytab, medido) */
    if (!host_key(c)) return fail ? kl_ret(KRB5_KT_NOTFOUND) : klNoErr;
    if (!v5) return EINVAL_;
    return verify(c, v5, fail);
}
KLStatus KLVerifyInitialTickets(KLPrincipal p, KLBoolean fail, char **ccname) {
    if (ccname) *ccname = 0;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    if (!host_key(c)) return fail ? kl_ret(KRB5_KT_NOTFOUND) : klNoErr;
    krb5_ccache cc = 0;
    krb5_error_code rc = find_cache(c, p, &cc);
    if (rc) return kl_ret(rc);
    krb5_creds t;
    rc = find_tgt(c, cc, &t);
    KLStatus st = rc ? kl_ret(rc) : verify(c, &t, fail);
    if (!rc) krb5_free_cred_contents(c, &t);
    if (!st) st = out_name(c, cc, ccname);
    krb5_cc_close(c, cc);
    return st;
}
KLStatus KLRenewInitialTickets(KLPrincipal p, KLLoginOptions o, KLPrincipal *outp, char **ccname) {
    (void)o;
    if (outp) *outp = 0;
    if (ccname) *ccname = 0;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    krb5_error_code rc = find_cache(c, p, &cc);
    if (rc) return kl_ret(rc);
    krb5_principal cl = 0;
    krb5_creds n;
    memset(&n, 0, sizeof n);
    rc = krb5_cc_get_principal(c, cc, &cl);
    if (!rc) rc = krb5_get_renewed_creds(c, &n, cl, cc, 0);
    if (!rc) rc = krb5_cc_initialize(c, cc, cl);
    if (!rc) rc = krb5_cc_store_cred(c, cc, &n);
    KLStatus st = kl_ret(rc);
    if (!st && outp) st = KLCreatePrincipalFromKerberos5Principal(cl, outp);
    if (!st) st = out_name(c, cc, ccname);
    krb5_free_cred_contents(c, &n);
    krb5_free_principal(c, cl);
    krb5_cc_close(c, cc);
    return st;
}
KLStatus KLValidateInitialTickets(KLPrincipal p, KLLoginOptions o, char **ccname) {
    (void)o;
    if (ccname) *ccname = 0;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    krb5_ccache cc = 0;
    /* só tickets marcados INVALID (pós-datados) pedem validação; sem eles não há o que fazer (macOS devolve 0, medido) */
    if (find_cache(c, p, &cc)) return klNoErr;
    krb5_creds t;
    KLStatus st = klNoErr;
    if (!find_tgt(c, cc, &t)) {
        if (t.ticket_flags & TKT_FLG_INVALID) {
            krb5_creds n;
            memset(&n, 0, sizeof n);
            krb5_error_code rc = krb5_get_validated_creds(c, &n, t.client, cc, 0);
            if (!rc) rc = krb5_cc_initialize(c, cc, n.client);
            if (!rc) rc = krb5_cc_store_cred(c, cc, &n);
            st = kl_ret(rc);
            krb5_free_cred_contents(c, &n);
        }
        krb5_free_cred_contents(c, &t);
        if (!st) st = out_name(c, cc, ccname);
    }
    krb5_cc_close(c, cc);
    return st;
}
KLStatus KLChangePasswordWithPasswords(KLPrincipal p, const char *oldpw, const char *newpw, KLBoolean *rejected, char **rerr, char **rdesc) {
    if (rejected) *rejected = 0;
    if (rerr) *rerr = 0;
    if (rdesc) *rdesc = 0;
    if (!okp(p) || !oldpw || !newpw) return EINVAL_;
    krb5_context c = ctx();
    if (!c) return klV5InitializationFailedErr;
    /* um ticket inicial para kadmin/changepw com a senha antiga (5 minutos), depois o kpasswd */
    krb5_principal svc = 0;
    char *r = k5o_data_str(&p->p->realm);
    krb5_error_code rc = r ? krb5_build_principal(c, &svc, p->p->realm.length, r, "kadmin", "changepw", (char *)0) : ENOMEM_;
    free(r);
    if (rc) return kl_ret(rc);
    krb5_creds cr;
    memset(&cr, 0, sizeof cr);
    rc = k5o_as_exchange(c, p->p, svc, oldpw, 0, 0, 0, 300, 0, 0, 0, 0, &cr, 0);
    krb5_free_principal(c, svc);
    if (rc == KRB5KRB_AP_ERR_BAD_INTEGRITY || rc == KRB5KDC_ERR_PREAUTH_FAILED) return klBadPasswordErr;
    if (rc) return kl_ret(rc);
    int code = 0;
    krb5_data cs = {0}, rs = {0};
    char *np = strdup(newpw);
    rc = np ? krb5_change_password(c, &cr, np, &code, &cs, &rs) : ENOMEM_;
    free(np);
    krb5_free_cred_contents(c, &cr);
    if (rc) return kl_ret(rc);
    if (code) {
        if (rejected) *rejected = 1;
        if (rerr) *rerr = k5o_data_str(&cs);
        if (rdesc) *rdesc = k5o_data_str(&rs);
    }
    free(cs.data);
    free(rs.data);
    return klNoErr;
}

/* ===================================================================================================== diversos */
KLStatus KLGetErrorString(KLStatus err, char **out) {
    if (!out) return klParameterErr;
    const char *m = error_message(err);
    char buf[64];
    if (!strncmp(m, "Unknown error ", 14)) {                            /* fora das tabelas do com_err: como o macOS */
        snprintf(buf, sizeof buf, "Unknown error: %d", (int)err);
        m = buf;
    }
    *out = strdup(m);
    return *out ? klNoErr : klMemFullErr;
}
KLStatus KLHandleError(KLStatus err, KLDialogIdentifier dlg, KLBoolean show) {
    (void)dlg;
    /* sem agente de interface o alerta vai para o stderr do processo; cancelado pelo usuário não é mostrado */
    if (show && err && err != klUserCanceledErr) {
        char *m = 0;
        if (!KLGetErrorString(err, &m)) {
            char b[600];
            int n = snprintf(b, sizeof b, "Kerberos Login: %s\n", m);
            if (n > 0) (void)write(2, b, (unsigned long)n);
            free(m);
        }
    }
    return klNoErr;
}
KLStatus KLCancelAllDialogs(void) {
    /* nenhum diálogo da KL chega a abrir neste processo (sem agente de interface): não há o que cancelar */
    return klNoErr;
}
KLStatus KLSetIdleCallback(const KLIdleCallback cb, const KLRefCon ref) {
    lk(); g_idle = cb; g_idle_ref = ref; ulk();
    return klNoErr;
}
KLStatus KLGetIdleCallback(KLIdleCallback *cb, KLRefCon *ref) {
    if (!cb || !ref) return klParameterErr;
    lk(); *cb = g_idle; *ref = g_idle_ref; ulk();
    return klNoErr;
}
/* KLApplicationOptions eram as posições dos diálogos do KfM antigo: o macOS aceita e ignora no Set e o Get devolve
 * 19676 (medidos); aqui o mesmo, guardando só o ponteiro recebido */
KLStatus KLSetApplicationOptions(const void *opts) {
    lk(); g_appopts = opts; ulk();
    return klNoErr;
}
KLStatus KLGetApplicationOptions(void *out) {
    (void)out;
    return 19676;
}
