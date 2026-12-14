/*
 * mOS libSystem — Kerberos.framework, parte 3: caches de credenciais (krb5_cc_*, krb5_cccol_*), keytabs (krb5_kt_*),
 * auth_context, opções de get_init_creds/verify_init_creds, endereços locais e leitura de senha.
 * Tipos de cache: "API" (a coleção que o CCAPI também enxerga), "MEMORY" e "FILE" (formato de arquivo do MIT, versões
 * 0x0503/0x0504, gravado na 0x0504). Tipos de keytab: "FILE" (formato 0x0502 do MIT) e "MEMORY".
 */
#include "krb5_onda5.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
long write(int fd, const void *b, unsigned long n);
int unlink(const char *p);
int getpid(void);
unsigned getuid(void);
long time(long *t);
void arc4random_buf(void *buf, size_t n);
char *readpassphrase(const char *prompt, char *buf, size_t n, int flags);
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
long profile_get_string(profile_t pr, const char *a, const char *b, const char *c, const char *def, char **ret);
#define O_RDONLY_ 0
#define O_WRONLY_ 1
#define O_RDWR_ 2
#define O_APPEND_ 0x8
#define O_CREAT_ 0x200
#define O_TRUNC_ 0x400
#define O_EXCL_ 0x800
#define EINVAL_ 22
#define ENOMEM_ 12
#define ENOENT_ 2
#define KRB5_FCC_NOFILE (-1765328189)                       /* "No credentials cache found" */
#define KRB5_KT_NAME_TOOLONG (-1765328155)
#define KRB5_KEYTAB_BADVNO (-1765328171)
#define KV5M_CCACHE (-1760647380)
#define KV5M_KEYTAB (-1760647382)
#define KV5M_AUTH_CONTEXT (-1760647383)
#define KV5M_RCACHE (-1760647381)

/* ===================================================================================================== coleção */
static volatile int g_lock;
static k5_mcache *g_caches;
static u32 g_change;
static char *g_api_default;
void k5_store_lock(void) { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) { } }
void k5_store_unlock(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }
k5_mcache *k5_store_list(void) { return g_caches; }
static u32 now32(void) { return (u32)time(0); }
void k5_store_touch(k5_mcache *m) {
    u32 t = now32();
    if (t <= g_change) t = g_change + 1;                     /* a hora de mudança sempre avança */
    g_change = t;
    if (m) m->change = t;
}
u32 k5_store_change_time(void) { return g_change; }
k5_mcache *k5_store_find(const char *name, int api) {
    for (k5_mcache *m = g_caches; m; m = m->next) if (!m->destroyed && m->api == api && !strcmp(m->name, name)) return m;
    return 0;
}
k5_mcache *k5_store_create(const char *name, int api) {
    k5_mcache *m = calloc(1, sizeof *m);
    if (!m) return 0;
    m->name = strdup(name);
    m->api = api;
    m->next = g_caches;
    g_caches = m;
    k5_store_touch(m);
    return m;
}
void k5_store_clear(k5_mcache *m) {
    for (k5_mcred *c = m->creds, *n; c; c = n) { n = c->next; krb5_free_cred_contents(0, &c->c); free(c); }
    m->creds = 0;
    krb5_free_principal(0, m->princ);
    m->princ = 0;
}
void k5_store_destroy(k5_mcache *m) {
    k5_store_clear(m);
    m->destroyed = 1;
    for (k5_mcache **pp = &g_caches; *pp; pp = &(*pp)->next) if (*pp == m) { *pp = m->next; break; }
    if (g_api_default && m->api && !strcmp(g_api_default, m->name)) { free(g_api_default); g_api_default = 0; }
    k5_store_touch(0);
    if (m->refs <= 0) { free(m->name); free(m); }                 /* senão quem tem o handle solta depois */
}
const char *k5_store_default_api(void) {
    if (g_api_default) return g_api_default;
    for (k5_mcache *m = g_caches; m; m = m->next) if (m->api) return m->name;   /* o mais novo, se nenhum foi escolhido */
    return "Initial default ccache";
}
void k5_store_set_default_api(const char *name) {
    free(g_api_default);
    g_api_default = name ? strdup(name) : 0;
    k5_mcache *m = name ? k5_store_find(name, 1) : 0;
    if (m) m->last_default = now32();
    k5_store_touch(0);
}

/* ===================================================================================================== I/O do FILE */
typedef struct { u8 *b; size_t n, cap; } wbuf;
static void wb_put(wbuf *w, const void *d, size_t n) {
    if (w->n + n > w->cap) { w->cap = (w->n + n) * 2 + 64; w->b = realloc(w->b, w->cap); }
    if (w->b) { memcpy(w->b + w->n, d, n); w->n += n; }
}
static void wb_u8(wbuf *w, u32 v) { u8 b = (u8)v; wb_put(w, &b, 1); }
static void wb_u16(wbuf *w, u32 v) { u8 b[2] = {(u8)(v >> 8), (u8)v}; wb_put(w, b, 2); }
static void wb_u32(wbuf *w, u32 v) { u8 b[4] = {(u8)(v >> 24), (u8)(v >> 16), (u8)(v >> 8), (u8)v}; wb_put(w, b, 4); }
static void wb_data32(wbuf *w, const void *d, u32 n) { wb_u32(w, n); if (n) wb_put(w, d, n); }
typedef struct { const u8 *b; size_t n, at; int err; } rbuf;
static int rb_need(rbuf *r, size_t k) { if (r->err || r->at + k > r->n) { r->err = 1; return 0; } return 1; }
static u32 rb_u8(rbuf *r) { return rb_need(r, 1) ? r->b[r->at++] : 0; }
static u32 rb_u16(rbuf *r) { if (!rb_need(r, 2)) return 0; u32 v = (u32)r->b[r->at] << 8 | r->b[r->at + 1]; r->at += 2; return v; }
static u32 rb_u32(rbuf *r) {
    if (!rb_need(r, 4)) return 0;
    const u8 *p = r->b + r->at;
    r->at += 4;
    return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
}
static int rb_data(rbuf *r, size_t n, krb5_data *d) {
    if (n > 0x1000000 || !rb_need(r, n)) return -1;
    d->magic = -1760647422;
    d->length = (unsigned)n;
    d->data = malloc(n + 1);
    if (!d->data) { r->err = 1; return -1; }
    memcpy(d->data, r->b + r->at, n);
    d->data[n] = 0;
    r->at += n;
    return 0;
}
static u8 *slurp(const char *path, size_t *len) {
    int fd = open(path, O_RDONLY_);
    if (fd < 0) return 0;
    size_t cap = 4096, n = 0;
    u8 *b = malloc(cap);
    for (;;) {
        if (!b) break;
        long r = read(fd, b + n, cap - n);
        if (r <= 0) break;
        n += (size_t)r;
        if (n == cap) { cap *= 2; b = realloc(b, cap); }
    }
    close(fd);
    *len = n;
    return b;
}
static int spit(const char *path, const wbuf *w, int append) {
    int fd = open(path, append ? (O_WRONLY_ | O_APPEND_) : (O_WRONLY_ | O_CREAT_ | O_TRUNC_), 0600);
    if (fd < 0) return KRB5_CC_IO;
    long k = write(fd, w->b, w->n);
    close(fd);
    return k == (long)w->n ? 0 : KRB5_CC_IO;
}
static void w_princ(wbuf *w, krb5_const_principal p) {
    wb_u32(w, (u32)p->type);
    wb_u32(w, (u32)p->length);
    wb_data32(w, p->realm.data, p->realm.length);
    for (int i = 0; i < p->length; i++) wb_data32(w, p->data[i].data, p->data[i].length);
}
static krb5_principal r_princ(rbuf *r) {
    krb5_principal p = calloc(1, sizeof *p);
    if (!p) { r->err = 1; return 0; }
    p->magic = -1760647423;
    p->type = (krb5_int32)rb_u32(r);
    u32 n = rb_u32(r);
    if (n > 64) r->err = 1;
    p->data = calloc(n ? n : 1, sizeof(krb5_data));
    if (r->err || !p->data || rb_data(r, rb_u32(r), &p->realm)) { krb5_free_principal(0, p); r->err = 1; return 0; }
    for (u32 i = 0; i < n; i++) {
        if (rb_data(r, rb_u32(r), &p->data[i])) { p->length = (krb5_int32)i; krb5_free_principal(0, p); r->err = 1; return 0; }
        p->length = (krb5_int32)i + 1;
    }
    return p;
}
static void w_cred(wbuf *w, const krb5_creds *c) {
    w_princ(w, c->client);
    w_princ(w, c->server);
    wb_u16(w, (u32)c->keyblock.enctype);
    wb_data32(w, c->keyblock.contents, c->keyblock.length);
    wb_u32(w, (u32)c->times.authtime); wb_u32(w, (u32)c->times.starttime);
    wb_u32(w, (u32)c->times.endtime); wb_u32(w, (u32)c->times.renew_till);
    wb_u8(w, c->is_skey ? 1 : 0);
    wb_u32(w, (u32)c->ticket_flags);
    u32 na = 0; while (c->addresses && c->addresses[na]) na++;
    wb_u32(w, na);
    for (u32 i = 0; i < na; i++) { wb_u16(w, (u32)c->addresses[i]->addrtype); wb_data32(w, c->addresses[i]->contents, c->addresses[i]->length); }
    u32 nd = 0; while (c->authdata && c->authdata[nd]) nd++;
    wb_u32(w, nd);
    for (u32 i = 0; i < nd; i++) { wb_u16(w, (u32)c->authdata[i]->ad_type); wb_data32(w, c->authdata[i]->contents, c->authdata[i]->length); }
    wb_data32(w, c->ticket.data, c->ticket.length);
    wb_data32(w, c->second_ticket.data, c->second_ticket.length);
}
static int r_cred(rbuf *r, krb5_creds *c) {
    memset(c, 0, sizeof *c);
    c->magic = -1760647408;
    c->client = r_princ(r);
    c->server = r_princ(r);
    c->keyblock.magic = -1760647421;
    c->keyblock.enctype = (krb5_enctype)(i16)rb_u16(r);
    krb5_data kd = {0};
    if (r->err || rb_data(r, rb_u32(r), &kd)) { krb5_free_cred_contents(0, c); return -1; }
    c->keyblock.contents = (krb5_octet *)kd.data; c->keyblock.length = kd.length;
    c->times.authtime = (krb5_timestamp)rb_u32(r); c->times.starttime = (krb5_timestamp)rb_u32(r);
    c->times.endtime = (krb5_timestamp)rb_u32(r); c->times.renew_till = (krb5_timestamp)rb_u32(r);
    c->is_skey = rb_u8(r);
    c->ticket_flags = (krb5_flags)rb_u32(r);
    u32 na = rb_u32(r);
    if (na > 256) r->err = 1;
    if (!r->err && na) {
        c->addresses = calloc(na + 1, sizeof *c->addresses);
        for (u32 i = 0; i < na && c->addresses && !r->err; i++) {
            krb5_address *a = calloc(1, sizeof *a);
            if (!a) { r->err = 1; break; }
            a->magic = -1760647390;
            a->addrtype = (krb5_addrtype)rb_u16(r);
            krb5_data d = {0};
            if (rb_data(r, rb_u32(r), &d)) { free(a); break; }
            a->contents = (krb5_octet *)d.data; a->length = d.length;
            c->addresses[i] = a;
        }
    }
    u32 nd = rb_u32(r);
    if (nd > 256) r->err = 1;
    if (!r->err && nd) {
        c->authdata = calloc(nd + 1, sizeof *c->authdata);
        for (u32 i = 0; i < nd && c->authdata && !r->err; i++) {
            krb5_authdata *a = calloc(1, sizeof *a);
            if (!a) { r->err = 1; break; }
            a->magic = -1760647414;
            a->ad_type = (krb5_authdatatype)rb_u16(r);
            krb5_data d = {0};
            if (rb_data(r, rb_u32(r), &d)) { free(a); break; }
            a->contents = (krb5_octet *)d.data; a->length = d.length;
            c->authdata[i] = a;
        }
    }
    if (!r->err) rb_data(r, rb_u32(r), &c->ticket);
    if (!r->err) rb_data(r, rb_u32(r), &c->second_ticket);
    if (r->err) { krb5_free_cred_contents(0, c); return -1; }
    return 0;
}
/* lê um arquivo de cache inteiro: principal, deslocamento do KDC e credenciais */
typedef struct { krb5_principal princ; krb5_creds *v; int n; i32 kdc_off; int kdc_set; } fcc_img;
static void fcc_free(fcc_img *im) {
    krb5_free_principal(0, im->princ);
    for (int i = 0; i < im->n; i++) krb5_free_cred_contents(0, &im->v[i]);
    free(im->v);
    memset(im, 0, sizeof *im);
}
static krb5_error_code fcc_read(const char *path, fcc_img *im) {
    memset(im, 0, sizeof *im);
    size_t len = 0;
    u8 *b = slurp(path, &len);
    if (!b) return KRB5_FCC_NOFILE;
    rbuf r = {b, len, 0, 0};
    u32 ver = rb_u16(&r);
    if (ver != 0x0503 && ver != 0x0504) { free(b); return KRB5_CC_FORMAT; }
    if (ver == 0x0504) {
        u32 hl = rb_u16(&r);
        size_t end = r.at + hl;
        while (!r.err && r.at + 4 <= end) {
            u32 tag = rb_u16(&r), tl = rb_u16(&r);
            if (tag == 1 && tl == 8) { im->kdc_off = (i32)rb_u32(&r); rb_u32(&r); im->kdc_set = 1; }
            else if (rb_need(&r, tl)) r.at += tl;
        }
        r.at = end;
    }
    im->princ = r_princ(&r);
    if (r.err) { free(b); fcc_free(im); return KRB5_CC_FORMAT; }
    while (r.at < r.n) {
        krb5_creds c;
        if (r_cred(&r, &c)) break;
        krb5_creds *nv = realloc(im->v, (size_t)(im->n + 1) * sizeof *nv);
        if (!nv) { krb5_free_cred_contents(0, &c); break; }
        im->v = nv;
        im->v[im->n++] = c;
    }
    free(b);
    return 0;
}
static void fcc_header(wbuf *w, krb5_const_principal p, i32 off, int set) {
    wb_u16(w, 0x0504);
    if (set) { wb_u16(w, 12); wb_u16(w, 1); wb_u16(w, 8); wb_u32(w, (u32)off); wb_u32(w, 0); }
    else wb_u16(w, 0);
    w_princ(w, p);
}

/* ===================================================================================================== krb5_ccache */
enum { CC_API = 1, CC_MEMORY, CC_FILE };
struct _krb5_ccache { krb5_magic magic; int type; char *residual; k5_mcache *mem; krb5_flags flags; };
typedef struct _krb5_ccache *krb5_ccache;
typedef krb5_pointer krb5_cc_cursor;
static const char *type_name(int t) { return t == CC_API ? "API" : t == CC_MEMORY ? "MEMORY" : "FILE"; }

krb5_error_code k5_cc_default_name(krb5_context c, char *out, size_t n) {
    const char *v = c && c->ccname ? c->ccname : 0;
    if (!v && !(c && c->secure)) v = getenv("KRB5CCNAME");
    if (v) { snprintf(out, n, "%s", v); return 0; }
    k5_store_lock();
    snprintf(out, n, "API:%s", k5_store_default_api());
    k5_store_unlock();
    return 0;
}
const char *krb5_cc_default_name(krb5_context c) {
    static char buf[1024];
    k5_cc_default_name(c, buf, sizeof buf);
    return buf;
}
krb5_error_code krb5_cc_set_default_name(krb5_context c, const char *name) {
    if (!c) return EINVAL_;
    free(c->ccname);
    c->ccname = name ? strdup(name) : 0;
    return 0;
}
static krb5_error_code cc_new(int type, const char *res, krb5_ccache *out) {
    krb5_ccache cc = calloc(1, sizeof *cc);
    if (!cc) return KRB5_CC_NOMEM;
    cc->magic = KV5M_CCACHE;
    cc->type = type;
    cc->residual = strdup(res);
    if (type != CC_FILE) {
        k5_store_lock();
        k5_mcache *m = k5_store_find(res, type == CC_API);
        if (!m) m = k5_store_create(res, type == CC_API);       /* MEMORY/API: o nome passa a existir ao resolver */
        if (m) m->refs++;
        k5_store_unlock();
        cc->mem = m;
        if (!m) { free(cc->residual); free(cc); return KRB5_CC_NOMEM; }
    }
    *out = cc;
    return 0;
}
krb5_error_code krb5_cc_resolve(krb5_context c, const char *name, krb5_ccache *out) {
    (void)c;
    if (!name || !out) return KRB5_CC_BADNAME;
    const char *colon = strchr(name, ':');
    int type = CC_FILE;
    const char *res = name;
    if (colon && colon != name) {
        size_t tl = (size_t)(colon - name);
        char t[16];
        if (tl >= sizeof t) return KRB5_CC_UNKNOWN_TYPE;
        memcpy(t, name, tl); t[tl] = 0;
        if (!strcasecmp(t, "API")) type = CC_API;
        else if (!strcasecmp(t, "MEMORY")) type = CC_MEMORY;
        else if (!strcasecmp(t, "FILE")) type = CC_FILE;
        else if (tl == 1) type = CC_FILE;                           /* letra de unidade: caminho */
        else return KRB5_CC_UNKNOWN_TYPE;
        if (!(tl == 1 && type == CC_FILE && strcasecmp(t, "F"))) res = colon + 1;
    }
    if (!*res && type == CC_FILE) return KRB5_CC_BADNAME;
    return cc_new(type, res, out);
}
krb5_error_code krb5_cc_default(krb5_context c, krb5_ccache *out) {
    char n[1024];
    k5_cc_default_name(c, n, sizeof n);
    return krb5_cc_resolve(c, n, out);
}
static void cc_release(krb5_ccache cc) {
    if (cc->mem) {
        k5_store_lock();
        cc->mem->refs--;
        if (cc->mem->destroyed && cc->mem->refs <= 0) { free(cc->mem->name); free(cc->mem); }
        k5_store_unlock();
    }
    free(cc->residual);
    cc->magic = 0;
    free(cc);
}
krb5_error_code krb5_cc_close(krb5_context c, krb5_ccache cc) { (void)c; if (!cc) return EINVAL_; cc_release(cc); return 0; }
const char *krb5_cc_get_name(krb5_context c, krb5_ccache cc) { (void)c; return cc ? cc->residual : 0; }
const char *krb5_cc_get_type(krb5_context c, krb5_ccache cc) { (void)c; return cc ? type_name(cc->type) : 0; }
krb5_error_code krb5_cc_set_flags(krb5_context c, krb5_ccache cc, krb5_flags f) { (void)c; if (!cc) return EINVAL_; cc->flags = f; return 0; }
krb5_error_code krb5_cc_initialize(krb5_context c, krb5_ccache cc, krb5_principal p) {
    if (!cc || !p) return EINVAL_;
    if (cc->type == CC_FILE) {
        wbuf w = {0};
        fcc_header(&w, p, 0, 0);
        krb5_error_code rc = w.b ? spit(cc->residual, &w, 0) : KRB5_CC_NOMEM;
        free(w.b);
        return rc;
    }
    k5_store_lock();
    k5_mcache *m = cc->mem;
    if (m->destroyed) {                                             /* destruído por outro handle: recria com o nome */
        k5_mcache *n = k5_store_find(cc->residual, cc->type == CC_API);
        if (!n) n = k5_store_create(cc->residual, cc->type == CC_API);
        if (n) { n->refs++; m->refs--; if (m->refs <= 0) { free(m->name); free(m); } cc->mem = m = n; }
    }
    k5_store_clear(m);
    krb5_error_code rc = krb5_copy_principal(c, p, &m->princ);
    m->kdc_off_set = 0;
    k5_store_touch(m);
    k5_store_unlock();
    return rc;
}
krb5_error_code krb5_cc_destroy(krb5_context c, krb5_ccache cc) {
    (void)c;
    if (!cc) return EINVAL_;
    krb5_error_code rc = 0;
    if (cc->type == CC_FILE) {
        /* como o MIT: zera o conteúdo antes de apagar */
        size_t len = 0;
        u8 *b = slurp(cc->residual, &len);
        if (!b) rc = KRB5_FCC_NOFILE;
        else {
            memset(b, 0, len);
            wbuf w = {b, len, len};
            spit(cc->residual, &w, 0);
            free(b);
            if (unlink(cc->residual)) rc = KRB5_CC_IO;
        }
    } else {
        k5_store_lock();
        if (!cc->mem->destroyed) k5_store_destroy(cc->mem);
        k5_store_unlock();
    }
    cc_release(cc);
    return rc;
}
krb5_error_code krb5_cc_get_principal(krb5_context c, krb5_ccache cc, krb5_principal *out) {
    if (!cc || !out) return EINVAL_;
    *out = 0;
    if (cc->type == CC_FILE) {
        fcc_img im;
        krb5_error_code rc = fcc_read(cc->residual, &im);
        if (rc) return rc;
        *out = im.princ;
        im.princ = 0;
        fcc_free(&im);
        return 0;
    }
    k5_store_lock();
    krb5_error_code rc = cc->mem->destroyed || !cc->mem->princ ? KRB5_FCC_NOFILE : krb5_copy_principal(c, cc->mem->princ, out);
    k5_store_unlock();
    return rc;
}
krb5_error_code krb5_cc_store_cred(krb5_context c, krb5_ccache cc, krb5_creds *cr) {
    if (!cc || !cr || !cr->client || !cr->server) return EINVAL_;
    if (cc->type == CC_FILE) {
        size_t len = 0;
        u8 *b = slurp(cc->residual, &len);
        if (!b) return KRB5_FCC_NOFILE;
        free(b);
        wbuf w = {0};
        w_cred(&w, cr);
        krb5_error_code rc = w.b ? spit(cc->residual, &w, 1) : KRB5_CC_NOMEM;
        free(w.b);
        return rc;
    }
    k5_mcred *n = calloc(1, sizeof *n);
    if (!n) return KRB5_CC_NOMEM;
    krb5_error_code rc = k5_copy_creds_contents(c, cr, &n->c);
    if (rc) { free(n); return rc; }
    k5_store_lock();
    k5_mcache *m = cc->mem;
    if (m->destroyed || !m->princ) { k5_store_unlock(); krb5_free_cred_contents(c, &n->c); free(n); return KRB5_FCC_NOFILE; }
    k5_mcred **pp = &m->creds;
    while (*pp) pp = &(*pp)->next;                                      /* na ordem de chegada */
    *pp = n;
    k5_store_touch(m);
    k5_store_unlock();
    return 0;
}

/* cursor: uma cópia das credenciais no momento do start_seq_get */
typedef struct { krb5_creds *v; int n, at; } cc_cursor;
krb5_error_code krb5_cc_start_seq_get(krb5_context c, krb5_ccache cc, krb5_cc_cursor *cur) {
    if (!cc || !cur) return EINVAL_;
    cc_cursor *k = calloc(1, sizeof *k);
    if (!k) return KRB5_CC_NOMEM;
    if (cc->type == CC_FILE) {
        fcc_img im;
        krb5_error_code rc = fcc_read(cc->residual, &im);
        if (rc) { free(k); return rc; }
        k->v = im.v; k->n = im.n;
        im.v = 0; im.n = 0;
        fcc_free(&im);
    } else {
        k5_store_lock();
        k5_mcache *m = cc->mem;
        if (m->destroyed || !m->princ) { k5_store_unlock(); free(k); return KRB5_FCC_NOFILE; }
        int n = 0;
        for (k5_mcred *x = m->creds; x; x = x->next) n++;
        k->v = calloc(n ? (size_t)n : 1, sizeof *k->v);
        for (k5_mcred *x = m->creds; x && k->v; x = x->next) if (!k5_copy_creds_contents(c, &x->c, &k->v[k->n])) k->n++;
        k5_store_unlock();
    }
    *cur = k;
    return 0;
}
krb5_error_code krb5_cc_next_cred(krb5_context c, krb5_ccache cc, krb5_cc_cursor *cur, krb5_creds *out) {
    (void)cc;
    if (!cur || !*cur || !out) return EINVAL_;
    cc_cursor *k = *cur;
    if (k->at >= k->n) return KRB5_CC_END;
    return k5_copy_creds_contents(c, &k->v[k->at++], out);
}
krb5_error_code krb5_cc_end_seq_get(krb5_context c, krb5_ccache cc, krb5_cc_cursor *cur) {
    (void)cc;
    if (!cur || !*cur) return EINVAL_;
    cc_cursor *k = *cur;
    for (int i = 0; i < k->n; i++) krb5_free_cred_contents(c, &k->v[i]);
    free(k->v);
    free(k);
    *cur = 0;
    return 0;
}

static int data_eq(const krb5_data *a, const krb5_data *b) { return a->length == b->length && (!a->length || !memcmp(a->data, b->data, a->length)); }
static int srv_name_eq(krb5_const_principal a, krb5_const_principal b) {
    if (a->length != b->length) return 0;
    for (int i = 0; i < a->length; i++) if (!data_eq(&a->data[i], &b->data[i])) return 0;
    return 1;
}
static int authdata_eq(krb5_authdata *const *a, krb5_authdata *const *b) {
    if (!a || !*a) return !b || !*b;
    if (!b) return 0;
    for (; *a && *b; a++, b++)
        if ((*a)->ad_type != (*b)->ad_type || (*a)->length != (*b)->length || memcmp((*a)->contents, (*b)->contents, (*a)->length)) return 0;
    return !*a && !*b;
}
/* as regras de casamento de krb5_cc_retrieve_cred do MIT (cc_retrv.c) */
static int cred_match(krb5_context c, krb5_flags f, const krb5_creds *m, const krb5_creds *x) {
    if (m->client && !krb5_principal_compare(c, m->client, x->client)) return 0;
    if (m->server) {
        if (f & 0x40) { if (!srv_name_eq(m->server, x->server)) return 0; }
        else if (!krb5_principal_compare(c, m->server, x->server)) return 0;
    }
    if ((f & 0x2) && (m->is_skey != 0) != (x->is_skey != 0)) return 0;
    if ((f & 0x10) && m->ticket_flags != x->ticket_flags) return 0;
    if ((f & 0x4) && (m->ticket_flags & x->ticket_flags) != m->ticket_flags) return 0;
    if (f & 0x8) {
        if (m->times.authtime != x->times.authtime || m->times.starttime != x->times.starttime
            || m->times.endtime != x->times.endtime || m->times.renew_till != x->times.renew_till) return 0;
    }
    if (f & 0x1) {
        if (m->times.renew_till && x->times.renew_till < m->times.renew_till) return 0;
        if (m->times.endtime && x->times.endtime < m->times.endtime) return 0;
    }
    if ((f & 0x20) && !authdata_eq(m->authdata, x->authdata)) return 0;
    if ((f & 0x80) && !data_eq(&m->second_ticket, &x->second_ticket)) return 0;
    if ((f & 0x100) && m->keyblock.enctype != x->keyblock.enctype) return 0;
    return 1;
}
krb5_error_code krb5_cc_retrieve_cred(krb5_context c, krb5_ccache cc, krb5_flags f, krb5_creds *mcreds, krb5_creds *out) {
    if (!cc || !mcreds || !out) return EINVAL_;
    krb5_cc_cursor cur;
    krb5_error_code rc = krb5_cc_start_seq_get(c, cc, &cur);
    if (rc) return rc;
    cc_cursor *k = cur;
    krb5_timestamp now = 0;
    krb5_timeofday(c, &now);
    int hit = -1;
    for (int i = 0; i < k->n && hit < 0; i++) {
        if (!cred_match(c, f, mcreds, &k->v[i])) continue;
        if ((f & 0x200) && k->v[i].times.endtime && k->v[i].times.endtime < now) continue;
        hit = i;
    }
    rc = hit >= 0 ? k5_copy_creds_contents(c, &k->v[hit], out) : KRB5_CC_NOTFOUND;
    krb5_cc_end_seq_get(c, cc, &cur);
    return rc;
}
krb5_error_code krb5_cc_remove_cred(krb5_context c, krb5_ccache cc, krb5_flags f, krb5_creds *m) {
    if (!cc || !m) return EINVAL_;
    if (cc->type == CC_FILE) return KRB5_CC_NOSUPP;                   /* como o FILE do MIT 1.x */
    k5_store_lock();
    k5_mcache *mc = cc->mem;
    krb5_error_code rc = KRB5_CC_NOTFOUND;
    for (k5_mcred **pp = &mc->creds; *pp; ) {
        if (cred_match(c, f, m, &(*pp)->c)) {
            k5_mcred *x = *pp;
            *pp = x->next;
            krb5_free_cred_contents(c, &x->c);
            free(x);
            rc = 0;
            break;
        }
        pp = &(*pp)->next;
    }
    if (!rc) k5_store_touch(mc);
    k5_store_unlock();
    return rc;
}
krb5_error_code krb5_cc_copy_creds(krb5_context c, krb5_ccache in, krb5_ccache out) {
    krb5_cc_cursor cur;
    krb5_error_code rc = krb5_cc_start_seq_get(c, in, &cur);
    if (rc) return rc;
    krb5_creds cr;
    while (!(rc = krb5_cc_next_cred(c, in, &cur, &cr))) {
        rc = krb5_cc_store_cred(c, out, &cr);
        krb5_free_cred_contents(c, &cr);
        if (rc) break;
    }
    krb5_cc_end_seq_get(c, in, &cur);
    return rc == KRB5_CC_END ? 0 : rc;
}
krb5_error_code krb5_cc_move(krb5_context c, krb5_ccache src, krb5_ccache dst) {
    krb5_principal p = 0;
    krb5_error_code rc = krb5_cc_get_principal(c, src, &p);
    if (rc) return rc;
    rc = krb5_cc_initialize(c, dst, p);
    krb5_free_principal(c, p);
    if (!rc) rc = krb5_cc_copy_creds(c, src, dst);
    if (!rc) rc = krb5_cc_destroy(c, src);                             /* o src é liberado, como no MIT */
    return rc;
}
static void unique_name(char *out, size_t n, const char *hint) {
    u8 r[8];
    arc4random_buf(r, sizeof r);
    snprintf(out, n, "%s%02x%02x%02x%02x%02x%02x", hint ? hint : "", r[0], r[1], r[2], r[3], r[4], r[5]);
}
krb5_error_code krb5_cc_new_unique(krb5_context c, const char *type, const char *hint, krb5_ccache *out) {
    if (!out) return EINVAL_;
    int t = !type || !strcasecmp(type, "API") ? CC_API : !strcasecmp(type, "MEMORY") ? CC_MEMORY : !strcasecmp(type, "FILE") ? CC_FILE : 0;
    if (!t) return KRB5_CC_UNKNOWN_TYPE;
    char name[256];
    for (int tries = 0; tries < 16; tries++) {
        if (t == CC_FILE) {
            char base[64];
            unique_name(base, sizeof base, 0);
            snprintf(name, sizeof name, "/tmp/krb5cc_%u_%s", getuid(), base);
            int fd = open(name, O_WRONLY_ | O_CREAT_ | O_EXCL_, 0600);
            if (fd < 0) continue;
            close(fd);
            return cc_new(t, name, out);
        }
        unique_name(name, sizeof name, hint);
        k5_store_lock();
        int taken = k5_store_find(name, t == CC_API) != 0;
        k5_store_unlock();
        if (!taken) return cc_new(t, name, out);
    }
    (void)c;
    return KRB5_CC_IO;
}
krb5_error_code krb5_cc_gen_new(krb5_context c, krb5_ccache *cc) {
    if (!cc || !*cc) return EINVAL_;
    krb5_ccache n = 0;
    krb5_error_code rc = krb5_cc_new_unique(c, type_name((*cc)->type), 0, &n);
    if (rc) return rc;
    cc_release(*cc);
    *cc = n;
    return 0;
}
krb5_error_code krb5_cc_last_change_time(krb5_context c, krb5_ccache cc, krb5_timestamp *t) {
    (void)c;
    if (!cc || !t) return EINVAL_;
    if (cc->type == CC_FILE) {
        long st[18];                                    /* struct stat do Darwin (144 bytes); st_mtimespec.tv_sec no byte 48 */
        int stat(const char *p, void *st);
        if (stat(cc->residual, st)) return KRB5_FCC_NOFILE;
        *t = (krb5_timestamp)st[6];
        return 0;
    }
    *t = (krb5_timestamp)cc->mem->change;
    return 0;
}
krb5_error_code krb5_cc_lock(krb5_context c, krb5_ccache cc) {
    (void)c;
    if (!cc) return EINVAL_;
    if (cc->type == CC_FILE) return 0;           /* o FILE é regravado por inteiro ou por append; não há trava de arquivo no mOS */
    while (__atomic_exchange_n(&cc->mem->lock, 1, __ATOMIC_ACQUIRE)) { }
    return 0;
}
krb5_error_code krb5_cc_unlock(krb5_context c, krb5_ccache cc) {
    (void)c;
    if (!cc) return EINVAL_;
    if (cc->type != CC_FILE) __atomic_store_n(&cc->mem->lock, 0, __ATOMIC_RELEASE);
    return 0;
}
/* configuração no cache: credencial com servidor krb5_ccache_conf_data/<chave>[/<principal>]@X-CACHECONF: */
static krb5_error_code conf_princ(krb5_context c, krb5_const_principal p, const char *key, krb5_principal *out) {
    krb5_principal_data *n = calloc(1, sizeof *n);
    if (!n) return ENOMEM_;
    char *ps = 0;
    if (p && krb5_unparse_name(c, p, &ps)) { free(n); return ENOMEM_; }
    static const char realm[] = "X-CACHECONF:";
    const char *comp[3] = {"krb5_ccache_conf_data", key, ps};
    int k = ps ? 3 : 2;
    n->magic = -1760647423;
    n->type = 1;
    n->data = calloc((size_t)k, sizeof(krb5_data));
    n->realm.data = strdup(realm); n->realm.length = sizeof realm - 1;
    for (int i = 0; i < k && n->data; i++) { n->data[i].data = strdup(comp[i]); n->data[i].length = (unsigned)strlen(comp[i]); }
    n->length = k;
    free(ps);
    *out = n;
    return 0;
}
krb5_error_code krb5_cc_set_config(krb5_context c, krb5_ccache cc, krb5_const_principal p, const char *key, krb5_data *data) {
    if (!cc || !key) return EINVAL_;
    krb5_creds cr; memset(&cr, 0, sizeof cr);
    krb5_error_code rc = krb5_cc_get_principal(c, cc, &cr.client);
    if (rc) return rc;
    rc = conf_princ(c, p, key, &cr.server);
    if (!rc) {
        krb5_creds m = cr;
        krb5_cc_remove_cred(c, cc, 0, &m);                               /* um valor por chave */
        if (data) {
            cr.ticket.length = data->length;
            cr.ticket.data = data->length ? malloc(data->length) : 0;
            if (cr.ticket.data) memcpy(cr.ticket.data, data->data, data->length);
            rc = krb5_cc_store_cred(c, cc, &cr);
        }
    }
    krb5_free_cred_contents(c, &cr);
    return rc;
}
krb5_error_code krb5_cc_get_config(krb5_context c, krb5_ccache cc, krb5_const_principal p, const char *key, krb5_data *out) {
    if (!cc || !key || !out) return EINVAL_;
    krb5_creds m, cr;
    memset(&m, 0, sizeof m);
    krb5_error_code rc = krb5_cc_get_principal(c, cc, &m.client);
    if (rc) return rc;
    rc = conf_princ(c, p, key, &m.server);
    if (!rc) rc = krb5_cc_retrieve_cred(c, cc, 0, &m, &cr);
    if (!rc) {
        *out = cr.ticket;
        cr.ticket.data = 0; cr.ticket.length = 0;
        krb5_free_cred_contents(c, &cr);
    }
    krb5_free_cred_contents(c, &m);
    return rc;
}

/* ---- coleção: API, depois MEMORY, depois o cache padrão se for FILE */
typedef struct { char **names; int n, at; } cccol;
typedef cccol *krb5_cccol_cursor;
krb5_error_code krb5_cccol_cursor_new(krb5_context c, krb5_cccol_cursor *out) {
    if (!out) return EINVAL_;
    cccol *k = calloc(1, sizeof *k);
    if (!k) return ENOMEM_;
    k5_store_lock();
    int n = 0;
    for (k5_mcache *m = g_caches; m; m = m->next) n++;
    k->names = calloc((size_t)n + 2, sizeof(char *));
    for (int pass = 1; pass >= 0 && k->names; pass--)
        for (k5_mcache *m = g_caches; m; m = m->next) {
            if (m->destroyed || m->api != pass || !m->princ) continue;
            size_t l = strlen(m->name) + 8;
            char *s = malloc(l);
            if (s) { snprintf(s, l, "%s:%s", pass ? "API" : "MEMORY", m->name); k->names[k->n++] = s; }
        }
    k5_store_unlock();
    char def[1024];
    k5_cc_default_name(c, def, sizeof def);
    if (k->names && strncasecmp(def, "API:", 4) && strncasecmp(def, "MEMORY:", 7)) k->names[k->n++] = strdup(def);
    *out = k;
    return 0;
}
krb5_error_code krb5_cccol_cursor_next(krb5_context c, krb5_cccol_cursor k, krb5_ccache *out) {
    if (!k || !out) return EINVAL_;
    *out = 0;
    while (k->at < k->n) {
        const char *nm = k->names[k->at++];
        krb5_ccache cc;
        if (krb5_cc_resolve(c, nm, &cc)) continue;
        krb5_principal p = 0;
        if (krb5_cc_get_principal(c, cc, &p)) { cc_release(cc); continue; }   /* FILE inexistente fica de fora */
        krb5_free_principal(c, p);
        *out = cc;
        return 0;
    }
    return 0;                                                       /* fim: *out = NULL, como o MIT */
}
krb5_error_code krb5_cccol_cursor_free(krb5_context c, krb5_cccol_cursor *k) {
    (void)c;
    if (!k || !*k) return EINVAL_;
    for (int i = 0; i < (*k)->n; i++) free((*k)->names[i]);
    free((*k)->names);
    free(*k);
    *k = 0;
    return 0;
}
krb5_error_code krb5_cccol_last_change_time(krb5_context c, krb5_timestamp *t) {
    (void)c;
    if (!t) return EINVAL_;
    k5_store_lock();
    *t = (krb5_timestamp)g_change;
    k5_store_unlock();
    return 0;
}
static volatile int g_col_lock;
krb5_error_code krb5_cccol_lock(krb5_context c) { (void)c; while (__atomic_exchange_n(&g_col_lock, 1, __ATOMIC_ACQUIRE)) { } return 0; }
krb5_error_code krb5_cccol_unlock(krb5_context c) { (void)c; __atomic_store_n(&g_col_lock, 0, __ATOMIC_RELEASE); return 0; }
krb5_error_code krb5_cc_cache_match(krb5_context c, krb5_principal client, krb5_ccache *out) {
    if (!client || !out) return EINVAL_;
    krb5_cccol_cursor k;
    krb5_error_code rc = krb5_cccol_cursor_new(c, &k);
    if (rc) return rc;
    krb5_ccache cc = 0;
    rc = KRB5_CC_NOTFOUND;
    while (!krb5_cccol_cursor_next(c, k, &cc) && cc) {
        krb5_principal p = 0;
        int eq = !krb5_cc_get_principal(c, cc, &p) && krb5_principal_compare(c, p, client);
        krb5_free_principal(c, p);
        if (eq) { *out = cc; rc = 0; break; }
        cc_release(cc);
    }
    krb5_cccol_cursor_free(c, &k);
    return rc;
}

/* ===================================================================================================== keytab */
typedef struct k5_mkt { char *name; krb5_keytab_entry *v; int n; struct k5_mkt *next; } k5_mkt;
static k5_mkt *g_mkts;
struct _krb5_kt { krb5_magic magic; int mem; char *name; k5_mkt *m; };
typedef struct _krb5_kt *krb5_keytab;
typedef krb5_pointer krb5_kt_cursor;
krb5_error_code krb5_kt_default_name(krb5_context c, char *name, int n) {
    if (!name || n <= 0) return EINVAL_;
    const char *v = c && c->secure ? 0 : getenv("KRB5_KTNAME");
    char *pv = 0;
    if (!v && c) { profile_get_string(c->profile, "libdefaults", "default_keytab_name", 0, 0, &pv); v = pv; }
    if (!v) v = "FILE:/etc/krb5.keytab";
    int k = snprintf(name, (size_t)n, "%s", v);
    free(pv);
    return k >= n ? KRB5_CONFIG_NOTENUFSPACE : 0;
}
krb5_error_code krb5_kt_resolve(krb5_context c, const char *name, krb5_keytab *out) {
    (void)c;
    if (!name || !out) return KRB5_KT_BADNAME;
    const char *colon = strchr(name, ':'), *res = name;
    int mem = 0;
    if (colon && colon - name > 1) {
        size_t tl = (size_t)(colon - name);
        if (tl == 4 && !strncasecmp(name, "FILE", 4)) mem = 0;
        else if (tl == 6 && !strncasecmp(name, "MEMORY", 6)) mem = 1;
        else if (tl == 6 && !strncasecmp(name, "WRFILE", 6)) mem = 0;
        else return KRB5_KT_UNKNOWN_TYPE;
        res = colon + 1;
    }
    if (!*res) return KRB5_KT_BADNAME;
    krb5_keytab kt = calloc(1, sizeof *kt);
    if (!kt) return ENOMEM_;
    kt->magic = KV5M_KEYTAB;
    kt->mem = mem;
    kt->name = strdup(res);
    if (mem) {
        k5_store_lock();
        k5_mkt *m = g_mkts;
        while (m && strcmp(m->name, res)) m = m->next;
        if (!m && (m = calloc(1, sizeof *m))) { m->name = strdup(res); m->next = g_mkts; g_mkts = m; }
        k5_store_unlock();
        kt->m = m;
    }
    *out = kt;
    return 0;
}
krb5_error_code krb5_kt_default(krb5_context c, krb5_keytab *out) {
    char n[1024];
    krb5_error_code rc = krb5_kt_default_name(c, n, sizeof n);
    return rc ? rc : krb5_kt_resolve(c, n, out);
}
krb5_error_code krb5_kt_close(krb5_context c, krb5_keytab kt) { (void)c; if (!kt) return EINVAL_; free(kt->name); kt->magic = 0; free(kt); return 0; }
const char *krb5_kt_get_type(krb5_context c, krb5_keytab kt) { (void)c; return kt ? (kt->mem ? "MEMORY" : "FILE") : 0; }
krb5_error_code krb5_kt_get_name(krb5_context c, krb5_keytab kt, char *name, unsigned int n) {
    (void)c;
    if (!kt || !name) return EINVAL_;
    int k = snprintf(name, n, "%s:%s", kt->mem ? "MEMORY" : "FILE", kt->name);
    return k < 0 || (unsigned)k >= n ? KRB5_KT_NAME_TOOLONG : 0;
}
krb5_error_code krb5_free_keytab_entry_contents(krb5_context c, krb5_keytab_entry *e) {
    if (!e) return 0;
    krb5_free_principal(c, e->principal);
    e->principal = 0;
    if (e->key.contents) { memset(e->key.contents, 0, e->key.length); free(e->key.contents); }
    e->key.contents = 0; e->key.length = 0;
    return 0;
}
krb5_error_code krb5_kt_free_entry(krb5_context c, krb5_keytab_entry *e) { return krb5_free_keytab_entry_contents(c, e); }
static int copy_entry(krb5_context c, const krb5_keytab_entry *in, krb5_keytab_entry *out) {
    *out = *in;
    out->principal = 0;
    out->key.contents = 0;
    if (krb5_copy_principal(c, in->principal, &out->principal)) return ENOMEM_;
    if (krb5_copy_keyblock_contents(c, &in->key, &out->key)) { krb5_free_principal(c, out->principal); return ENOMEM_; }
    return 0;
}
/* arquivo de keytab: lê todas as entradas válidas (os "buracos" de tamanho negativo ficam de fora) */
typedef struct { krb5_keytab_entry *v; int n; } kt_img;
static void kt_img_free(krb5_context c, kt_img *im) { for (int i = 0; i < im->n; i++) krb5_free_keytab_entry_contents(c, &im->v[i]); free(im->v); im->v = 0; im->n = 0; }
static krb5_error_code ktf_read(const char *path, kt_img *im) {
    memset(im, 0, sizeof *im);
    size_t len = 0;
    u8 *b = slurp(path, &len);
    if (!b) return ENOENT_;
    rbuf r = {b, len, 0, 0};
    u32 ver = rb_u16(&r);
    if (ver != 0x0502 && ver != 0x0501) { free(b); return KRB5_KEYTAB_BADVNO; }
    while (!r.err && r.at + 4 <= r.n) {
        i32 sz = (i32)rb_u32(&r);
        if (sz == 0) break;
        if (sz < 0) { if (rb_need(&r, (size_t)-sz)) r.at += (size_t)-sz; continue; }
        if (!rb_need(&r, (size_t)sz)) break;
        rbuf e = {b + r.at, (size_t)sz, 0, 0};
        r.at += (size_t)sz;
        krb5_keytab_entry ent; memset(&ent, 0, sizeof ent);
        ent.magic = -1760647389;
        u32 ncomp = rb_u16(&e);
        if (ver == 0x0501) ncomp--;
        krb5_principal p = calloc(1, sizeof *p);
        if (!p) break;
        p->magic = -1760647423;
        p->data = calloc(ncomp ? ncomp : 1, sizeof(krb5_data));
        if (!p->data || ncomp > 64 || rb_data(&e, rb_u16(&e), &p->realm)) { krb5_free_principal(0, p); continue; }
        int bad = 0;
        for (u32 i = 0; i < ncomp && !bad; i++) { if (rb_data(&e, rb_u16(&e), &p->data[i])) bad = 1; else p->length = (krb5_int32)i + 1; }
        p->type = ver == 0x0502 ? (krb5_int32)rb_u32(&e) : 1;
        ent.principal = p;
        ent.timestamp = (krb5_timestamp)rb_u32(&e);
        ent.vno = rb_u8(&e);
        ent.key.magic = -1760647421;
        ent.key.enctype = (krb5_enctype)rb_u16(&e);
        krb5_data kd = {0};
        if (bad || e.err || rb_data(&e, rb_u16(&e), &kd)) { krb5_free_principal(0, p); continue; }
        ent.key.contents = (krb5_octet *)kd.data; ent.key.length = kd.length;
        if (e.at + 4 <= e.n) { u32 v32 = rb_u32(&e); if (v32) ent.vno = v32; }   /* kvno de 32 bits, quando existe */
        krb5_keytab_entry *nv = realloc(im->v, (size_t)(im->n + 1) * sizeof *nv);
        if (!nv) { krb5_free_keytab_entry_contents(0, &ent); break; }
        im->v = nv;
        im->v[im->n++] = ent;
    }
    free(b);
    return 0;
}
static krb5_error_code kt_snapshot(krb5_context c, krb5_keytab kt, kt_img *im) {
    if (!kt->mem) return ktf_read(kt->name, im);
    memset(im, 0, sizeof *im);
    k5_store_lock();
    k5_mkt *m = kt->m;
    im->v = calloc(m && m->n ? (size_t)m->n : 1, sizeof *im->v);
    for (int i = 0; m && im->v && i < m->n; i++) if (!copy_entry(c, &m->v[i], &im->v[im->n])) im->n++;
    k5_store_unlock();
    return im->v ? 0 : ENOMEM_;
}
typedef struct { kt_img im; int at; } kt_cursor;
krb5_error_code krb5_kt_start_seq_get(krb5_context c, krb5_keytab kt, krb5_kt_cursor *cur) {
    if (!kt || !cur) return EINVAL_;
    kt_cursor *k = calloc(1, sizeof *k);
    if (!k) return ENOMEM_;
    krb5_error_code rc = kt_snapshot(c, kt, &k->im);
    if (rc) { free(k); return rc; }
    *cur = k;
    return 0;
}
krb5_error_code krb5_kt_next_entry(krb5_context c, krb5_keytab kt, krb5_keytab_entry *e, krb5_kt_cursor *cur) {
    (void)kt;
    if (!cur || !*cur || !e) return EINVAL_;
    kt_cursor *k = *cur;
    if (k->at >= k->im.n) return KRB5_KT_END;
    return copy_entry(c, &k->im.v[k->at++], e);
}
krb5_error_code krb5_kt_end_seq_get(krb5_context c, krb5_keytab kt, krb5_kt_cursor *cur) {
    (void)kt;
    if (!cur || !*cur) return EINVAL_;
    kt_cursor *k = *cur;
    kt_img_free(c, &k->im);
    free(k);
    *cur = 0;
    return 0;
}
/* vno 0 = a mais alta; enctype 0 = qualquer */
krb5_error_code krb5_kt_get_entry(krb5_context c, krb5_keytab kt, krb5_const_principal p, krb5_kvno vno, krb5_enctype et, krb5_keytab_entry *out) {
    if (!kt || !p || !out) return EINVAL_;
    kt_img im;
    krb5_error_code rc = kt_snapshot(c, kt, &im);
    if (rc) return rc;
    int best = -1, princ_seen = 0;
    for (int i = 0; i < im.n; i++) {
        krb5_keytab_entry *e = &im.v[i];
        if (!krb5_principal_compare(c, p, e->principal)) continue;
        if (et && e->key.enctype != et) continue;
        princ_seen = 1;
        if (vno) { if ((e->vno & 0xff) == (vno & 0xff) || e->vno == vno) { best = i; break; } continue; }
        if (best < 0 || e->vno > im.v[best].vno) best = i;
    }
    rc = best >= 0 ? copy_entry(c, &im.v[best], out) : princ_seen ? KRB5_KT_KVNONOTFOUND : KRB5_KT_NOTFOUND;
    kt_img_free(c, &im);
    return rc;
}
static void w_kt_entry(wbuf *w, const krb5_keytab_entry *e) {
    wbuf b = {0};
    krb5_const_principal p = e->principal;
    wb_u16(&b, (u32)p->length);
    wb_u16(&b, p->realm.length); wb_put(&b, p->realm.data, p->realm.length);
    for (int i = 0; i < p->length; i++) { wb_u16(&b, p->data[i].length); wb_put(&b, p->data[i].data, p->data[i].length); }
    wb_u32(&b, (u32)p->type);
    wb_u32(&b, (u32)e->timestamp);
    wb_u8(&b, e->vno & 0xff);
    wb_u16(&b, (u32)e->key.enctype);
    wb_u16(&b, e->key.length); wb_put(&b, e->key.contents, e->key.length);
    wb_u32(&b, e->vno);
    wb_u32(w, (u32)b.n);
    wb_put(w, b.b, b.n);
    free(b.b);
}
static krb5_error_code ktf_write(const char *path, const kt_img *im) {
    wbuf w = {0};
    wb_u16(&w, 0x0502);
    for (int i = 0; i < im->n; i++) w_kt_entry(&w, &im->v[i]);
    int fd = open(path, O_WRONLY_ | O_CREAT_ | O_TRUNC_, 0600);
    if (fd < 0) { free(w.b); return KRB5_KT_IOERR; }
    long k = write(fd, w.b, w.n);
    close(fd);
    free(w.b);
    return k == (long)w.n ? 0 : KRB5_KT_IOERR;
}
krb5_error_code krb5_kt_add_entry(krb5_context c, krb5_keytab kt, krb5_keytab_entry *e) {
    if (!kt || !e || !e->principal) return EINVAL_;
    if (kt->mem) {
        k5_store_lock();
        k5_mkt *m = kt->m;
        krb5_keytab_entry *nv = m ? realloc(m->v, (size_t)(m->n + 1) * sizeof *nv) : 0;
        krb5_error_code rc = nv ? 0 : ENOMEM_;
        if (nv) { m->v = nv; rc = copy_entry(c, e, &m->v[m->n]); if (!rc) m->n++; }
        k5_store_unlock();
        return rc;
    }
    kt_img im;
    krb5_error_code rc = ktf_read(kt->name, &im);
    if (rc == ENOENT_) { memset(&im, 0, sizeof im); rc = 0; }          /* arquivo novo */
    if (rc) return rc;
    krb5_keytab_entry *nv = realloc(im.v, (size_t)(im.n + 1) * sizeof *nv);
    if (!nv) { kt_img_free(c, &im); return ENOMEM_; }
    im.v = nv;
    rc = copy_entry(c, e, &im.v[im.n]);
    if (!rc) { im.n++; rc = ktf_write(kt->name, &im); }
    kt_img_free(c, &im);
    return rc;
}
static int entry_eq(krb5_context c, const krb5_keytab_entry *a, const krb5_keytab_entry *b) {
    return krb5_principal_compare(c, a->principal, b->principal) && a->vno == b->vno && a->key.enctype == b->key.enctype;
}
krb5_error_code krb5_kt_remove_entry(krb5_context c, krb5_keytab kt, krb5_keytab_entry *e) {
    if (!kt || !e) return EINVAL_;
    if (kt->mem) {
        k5_store_lock();
        k5_mkt *m = kt->m;
        krb5_error_code rc = KRB5_KT_NOTFOUND;
        for (int i = 0; m && i < m->n; i++)
            if (entry_eq(c, &m->v[i], e)) {
                krb5_free_keytab_entry_contents(c, &m->v[i]);
                memmove(&m->v[i], &m->v[i + 1], (size_t)(m->n - i - 1) * sizeof *m->v);
                m->n--;
                rc = 0;
                break;
            }
        k5_store_unlock();
        return rc;
    }
    kt_img im;
    krb5_error_code rc = ktf_read(kt->name, &im);
    if (rc) return rc;
    int hit = -1;
    for (int i = 0; i < im.n && hit < 0; i++) if (entry_eq(c, &im.v[i], e)) hit = i;
    if (hit < 0) { kt_img_free(c, &im); return KRB5_KT_NOTFOUND; }
    krb5_free_keytab_entry_contents(c, &im.v[hit]);
    memmove(&im.v[hit], &im.v[hit + 1], (size_t)(im.n - hit - 1) * sizeof *im.v);
    im.n--;
    rc = ktf_write(kt->name, &im);
    kt_img_free(c, &im);
    return rc;
}
krb5_error_code krb5_kt_read_service_key(krb5_context c, krb5_pointer keyprocarg, krb5_principal p, krb5_kvno vno, krb5_enctype et, krb5_keyblock **key) {
    if (!key) return EINVAL_;
    krb5_keytab kt = 0;
    krb5_error_code rc = keyprocarg ? krb5_kt_resolve(c, (const char *)keyprocarg, &kt) : krb5_kt_default(c, &kt);
    if (rc) return rc;
    krb5_keytab_entry e;
    rc = krb5_kt_get_entry(c, kt, p, vno, et, &e);
    krb5_kt_close(c, kt);
    if (rc) return rc;
    krb5_keyblock *k = calloc(1, sizeof *k);
    if (!k) { krb5_free_keytab_entry_contents(c, &e); return ENOMEM_; }
    *k = e.key;
    e.key.contents = 0;
    krb5_free_keytab_entry_contents(c, &e);
    *key = k;
    return 0;
}

/* ===================================================================================================== auth_context */
typedef struct { krb5_magic magic; char *name; } *krb5_rcache;
typedef krb5_error_code (*krb5_mk_req_checksum_func)(krb5_context, void *, void *, krb5_data **);
struct _krb5_auth_context {
    krb5_magic magic;
    krb5_address *local_addr, *remote_addr, *local_port, *remote_port;
    krb5_keyblock *key, *send_subkey, *recv_subkey;
    krb5_int32 flags, local_seq, remote_seq;
    krb5_authenticator *authent;
    krb5_rcache rcache;
    krb5_mk_req_checksum_func cksum_func;
    void *cksum_data;
    krb5_pointer i_vector;
};
typedef struct _krb5_auth_context *krb5_auth_context;
krb5_error_code krb5_copy_keyblock(krb5_context, const krb5_keyblock *, krb5_keyblock **);
void krb5_free_keyblock(krb5_context, krb5_keyblock *);
krb5_error_code krb5_copy_authenticator(krb5_context, const krb5_authenticator *, krb5_authenticator **);
void krb5_free_authenticator(krb5_context, krb5_authenticator *);
krb5_error_code krb5_c_block_size(krb5_context, krb5_enctype, size_t *);
static void free_addr(krb5_address *a) { if (a) { free(a->contents); free(a); } }
static krb5_error_code dup_addr(const krb5_address *in, krb5_address **out) {
    *out = 0;
    if (!in) return 0;
    krb5_address *a = malloc(sizeof *a);
    if (!a) return ENOMEM_;
    *a = *in;
    a->contents = malloc(in->length ? in->length : 1);
    if (!a->contents) { free(a); return ENOMEM_; }
    memcpy(a->contents, in->contents, in->length);
    *out = a;
    return 0;
}
krb5_error_code krb5_auth_con_init(krb5_context c, krb5_auth_context *out) {
    (void)c;
    if (!out) return EINVAL_;
    krb5_auth_context a = calloc(1, sizeof *a);
    if (!a) return ENOMEM_;
    a->magic = KV5M_AUTH_CONTEXT;
    a->flags = 0x1;                                                     /* KRB5_AUTH_CONTEXT_DO_TIME */
    *out = a;
    return 0;
}
krb5_error_code krb5_auth_con_free(krb5_context c, krb5_auth_context a) {
    if (!a) return 0;
    free_addr(a->local_addr); free_addr(a->remote_addr); free_addr(a->local_port); free_addr(a->remote_port);
    krb5_free_keyblock(c, a->key); krb5_free_keyblock(c, a->send_subkey); krb5_free_keyblock(c, a->recv_subkey);
    krb5_free_authenticator(c, a->authent);
    free(a->i_vector);
    a->magic = 0;
    free(a);
    return 0;
}
krb5_error_code krb5_auth_con_setflags(krb5_context c, krb5_auth_context a, krb5_int32 f) { (void)c; if (!a) return EINVAL_; a->flags = f; return 0; }
krb5_error_code krb5_auth_con_getflags(krb5_context c, krb5_auth_context a, krb5_int32 *f) { (void)c; if (!a || !f) return EINVAL_; *f = a->flags; return 0; }
static krb5_error_code set_pair(krb5_address **l, krb5_address **r, krb5_address *nl, krb5_address *nr) {
    krb5_address *a = 0, *b = 0;
    if (dup_addr(nl, &a) || dup_addr(nr, &b)) { free_addr(a); free_addr(b); return ENOMEM_; }
    if (nl) { free_addr(*l); *l = a; }
    if (nr) { free_addr(*r); *r = b; }
    return 0;
}
krb5_error_code krb5_auth_con_setaddrs(krb5_context c, krb5_auth_context a, krb5_address *l, krb5_address *r) { (void)c; return a ? set_pair(&a->local_addr, &a->remote_addr, l, r) : EINVAL_; }
krb5_error_code krb5_auth_con_setports(krb5_context c, krb5_auth_context a, krb5_address *l, krb5_address *r) { (void)c; return a ? set_pair(&a->local_port, &a->remote_port, l, r) : EINVAL_; }
krb5_error_code krb5_auth_con_getaddrs(krb5_context c, krb5_auth_context a, krb5_address **l, krb5_address **r) {
    (void)c;
    if (!a) return EINVAL_;
    if (l && dup_addr(a->local_addr, l)) return ENOMEM_;
    if (r && dup_addr(a->remote_addr, r)) return ENOMEM_;
    return 0;
}
static krb5_error_code set_key(krb5_context c, krb5_keyblock **slot, const krb5_keyblock *k) {
    krb5_keyblock *n = 0;
    if (k && krb5_copy_keyblock(c, k, &n)) return ENOMEM_;
    krb5_free_keyblock(c, *slot);
    *slot = n;
    return 0;
}
static krb5_error_code get_key(krb5_context c, krb5_keyblock *slot, krb5_keyblock **out) {
    if (!out) return EINVAL_;
    *out = 0;
    return slot ? krb5_copy_keyblock(c, slot, out) : 0;
}
krb5_error_code krb5_auth_con_setuseruserkey(krb5_context c, krb5_auth_context a, krb5_keyblock *k) { return a ? set_key(c, &a->key, k) : EINVAL_; }
krb5_error_code krb5_auth_con_setsendsubkey(krb5_context c, krb5_auth_context a, krb5_keyblock *k) { return a ? set_key(c, &a->send_subkey, k) : EINVAL_; }
krb5_error_code krb5_auth_con_setrecvsubkey(krb5_context c, krb5_auth_context a, krb5_keyblock *k) { return a ? set_key(c, &a->recv_subkey, k) : EINVAL_; }
krb5_error_code krb5_auth_con_getkey(krb5_context c, krb5_auth_context a, krb5_keyblock **k) { return a ? get_key(c, a->key, k) : EINVAL_; }
krb5_error_code krb5_auth_con_getsendsubkey(krb5_context c, krb5_auth_context a, krb5_keyblock **k) { return a ? get_key(c, a->send_subkey, k) : EINVAL_; }
krb5_error_code krb5_auth_con_getrecvsubkey(krb5_context c, krb5_auth_context a, krb5_keyblock **k) { return a ? get_key(c, a->recv_subkey, k) : EINVAL_; }
krb5_error_code krb5_auth_con_getlocalsubkey(krb5_context c, krb5_auth_context a, krb5_keyblock **k) { return krb5_auth_con_getsendsubkey(c, a, k); }
krb5_error_code krb5_auth_con_getremotesubkey(krb5_context c, krb5_auth_context a, krb5_keyblock **k) { return krb5_auth_con_getrecvsubkey(c, a, k); }
krb5_error_code krb5_auth_con_getlocalseqnumber(krb5_context c, krb5_auth_context a, krb5_int32 *s) { (void)c; if (!a || !s) return EINVAL_; *s = a->local_seq; return 0; }
krb5_error_code krb5_auth_con_getremoteseqnumber(krb5_context c, krb5_auth_context a, krb5_int32 *s) { (void)c; if (!a || !s) return EINVAL_; *s = a->remote_seq; return 0; }
krb5_error_code krb5_auth_con_getauthenticator(krb5_context c, krb5_auth_context a, krb5_authenticator **out) {
    if (!a || !out) return EINVAL_;
    *out = 0;
    return a->authent ? krb5_copy_authenticator(c, a->authent, out) : 0;
}
krb5_error_code krb5_auth_con_setrcache(krb5_context c, krb5_auth_context a, krb5_rcache rc) { (void)c; if (!a) return EINVAL_; a->rcache = rc; return 0; }
krb5_error_code krb5_auth_con_getrcache(krb5_context c, krb5_auth_context a, krb5_rcache *rc) { (void)c; if (!a || !rc) return EINVAL_; *rc = a->rcache; return 0; }
krb5_error_code krb5_auth_con_set_checksum_func(krb5_context c, krb5_auth_context a, krb5_mk_req_checksum_func f, void *d) {
    (void)c;
    if (!a) return EINVAL_;
    a->cksum_func = f; a->cksum_data = d;
    return 0;
}
krb5_error_code krb5_auth_con_get_checksum_func(krb5_context c, krb5_auth_context a, krb5_mk_req_checksum_func *f, void **d) {
    (void)c;
    if (!a) return EINVAL_;
    if (f) *f = a->cksum_func;
    if (d) *d = a->cksum_data;
    return 0;
}
/* vetor inicial zerado, do tamanho do bloco da cifra da chave da sessão */
krb5_error_code krb5_auth_con_initivector(krb5_context c, krb5_auth_context a) {
    if (!a) return EINVAL_;
    if (!a->key) return EINVAL_;
    size_t bs = 0;
    krb5_error_code rc = krb5_c_block_size(c, a->key->enctype, &bs);
    if (rc) return rc;
    free(a->i_vector);
    a->i_vector = calloc(1, bs ? bs : 1);
    return a->i_vector ? 0 : ENOMEM_;
}
/* endereços do socket: getsockname / getpeername, em ADDRTYPE_INET(6) e, com FULL, a porta em ADDRTYPE_IPPORT */
typedef struct { u8 len, family; u16 port; u8 addr[24]; } k5_sa;
int getsockname(int fd, void *sa, u32 *len);
int getpeername(int fd, void *sa, u32 *len);
static krb5_error_code sa_to_addr(const k5_sa *sa, krb5_address **addr, krb5_address **port) {
    *addr = 0;
    if (port) *port = 0;
    krb5_address a = {-1760647390, 0, 0, 0};
    u8 buf[16];
    if (sa->family == 2) { a.addrtype = 2; a.length = 4; memcpy(buf, sa->addr, 4); }               /* AF_INET */
    else if (sa->family == 30) { a.addrtype = 0x18; a.length = 16; memcpy(buf, sa->addr + 4, 16); } /* AF_INET6: após o flowinfo */
    else return -1765328170;                                                 /* KRB5_PROG_ATYPE_NOSUPP */
    a.contents = buf;
    if (dup_addr(&a, addr)) return ENOMEM_;
    if (port) {
        krb5_address p = {-1760647390, 0x101, 2, (krb5_octet *)&sa->port};
        if (dup_addr(&p, port)) { free_addr(*addr); *addr = 0; return ENOMEM_; }
    }
    return 0;
}
krb5_error_code krb5_auth_con_genaddrs(krb5_context c, krb5_auth_context a, int fd, int flags) {
    (void)c;
    if (!a) return EINVAL_;
    k5_sa sa;
    u32 len;
    krb5_address *addr, *port;
    if (flags & 0x5) {
        len = sizeof sa; memset(&sa, 0, sizeof sa);
        if (getsockname(fd, &sa, &len)) return EINVAL_;
        krb5_error_code rc = sa_to_addr(&sa, &addr, (flags & 0x4) ? &port : 0);
        if (rc) return rc;
        free_addr(a->local_addr); a->local_addr = addr;
        if (flags & 0x4) { free_addr(a->local_port); a->local_port = port; }
    }
    if (flags & 0xA) {
        len = sizeof sa; memset(&sa, 0, sizeof sa);
        if (getpeername(fd, &sa, &len)) return EINVAL_;
        krb5_error_code rc = sa_to_addr(&sa, &addr, (flags & 0x8) ? &port : 0);
        if (rc) return rc;
        free_addr(a->remote_addr); a->remote_addr = addr;
        if (flags & 0x8) { free_addr(a->remote_port); a->remote_port = port; }
    }
    return 0;
}
/* cache de repetição do servidor: o nome "dfl:<serviço>_<uid>" do MIT */
krb5_error_code krb5_get_server_rcache(krb5_context c, const krb5_data *piece, krb5_rcache *out) {
    (void)c;
    if (!piece || !out) return EINVAL_;
    char *nm = malloc(piece->length * 4 + 32);
    if (!nm) return ENOMEM_;
    size_t k = (size_t)snprintf(nm, 5, "dfl:");
    for (unsigned i = 0; i < piece->length; i++) {
        u8 ch = (u8)piece->data[i];
        if (ch == '/' || ch == '\\' || ch < 0x20 || ch > 0x7e) k += (size_t)snprintf(nm + k, 5, "%c%03o", '-', ch);
        else nm[k++] = (char)ch;
    }
    snprintf(nm + k, 24, "_%u", getuid());
    krb5_rcache r = calloc(1, sizeof *r);
    if (!r) { free(nm); return ENOMEM_; }
    r->magic = KV5M_RCACHE;
    r->name = nm;
    *out = r;
    return 0;
}

/* ===================================================================================================== opções */
#define GIC_EXTENDED 0x80000000
typedef krb5_error_code (*krb5_gic_process_last_req)(krb5_context, void *, void *);
typedef struct { krb5_get_init_creds_opt pub; int npa; char **pa_attr, **pa_val; krb5_gic_process_last_req lr; void *lr_data; } gic_ext;
void krb5_get_init_creds_opt_init(krb5_get_init_creds_opt *o) { if (o) memset(o, 0, sizeof *o); }
krb5_error_code krb5_get_init_creds_opt_alloc(krb5_context c, krb5_get_init_creds_opt **out) {
    (void)c;
    if (!out) return EINVAL_;
    gic_ext *e = calloc(1, sizeof *e);
    if (!e) return ENOMEM_;
    e->pub.flags = (krb5_flags)GIC_EXTENDED;
    *out = &e->pub;
    return 0;
}
void krb5_get_init_creds_opt_free(krb5_context c, krb5_get_init_creds_opt *o) {
    (void)c;
    if (!o || !((u32)o->flags & GIC_EXTENDED)) return;
    gic_ext *e = (gic_ext *)o;
    for (int i = 0; i < e->npa; i++) { free(e->pa_attr[i]); free(e->pa_val[i]); }
    free(e->pa_attr); free(e->pa_val);
    free(e);
}
void krb5_get_init_creds_opt_set_tkt_life(krb5_get_init_creds_opt *o, krb5_deltat t) { if (o) { o->flags |= 0x1; o->tkt_life = t; } }
void krb5_get_init_creds_opt_set_renew_life(krb5_get_init_creds_opt *o, krb5_deltat t) { if (o) { o->flags |= 0x2; o->renew_life = t; } }
void krb5_get_init_creds_opt_set_forwardable(krb5_get_init_creds_opt *o, int v) { if (o) { o->flags |= 0x4; o->forwardable = v; } }
void krb5_get_init_creds_opt_set_proxiable(krb5_get_init_creds_opt *o, int v) { if (o) { o->flags |= 0x8; o->proxiable = v; } }
void krb5_get_init_creds_opt_set_etype_list(krb5_get_init_creds_opt *o, krb5_enctype *l, int n) { if (o) { o->flags |= 0x10; o->etype_list = l; o->etype_list_length = n; } }
void krb5_get_init_creds_opt_set_address_list(krb5_get_init_creds_opt *o, krb5_address **l) { if (o) { o->flags |= 0x20; o->address_list = l; } }
void krb5_get_init_creds_opt_set_preauth_list(krb5_get_init_creds_opt *o, krb5_preauthtype *l, int n) { if (o) { o->flags |= 0x40; o->preauth_list = l; o->preauth_list_length = n; } }
void krb5_get_init_creds_opt_set_salt(krb5_get_init_creds_opt *o, krb5_data *s) { if (o) { o->flags |= 0x80; o->salt = s; } }
void krb5_get_init_creds_opt_set_change_password_prompt(krb5_get_init_creds_opt *o, int p) { if (o) { if (p) o->flags |= 0x100; else o->flags &= ~0x100; } }
void krb5_get_init_creds_opt_set_canonicalize(krb5_get_init_creds_opt *o, int v) { if (o) { if (v) o->flags |= 0x200; else o->flags &= ~0x200; } }
/* atributos de pré-autenticação e o callback de last-req só cabem nas opções alocadas por _alloc */
krb5_error_code krb5_get_init_creds_opt_set_pa(krb5_context c, krb5_get_init_creds_opt *o, const char *attr, const char *value) {
    (void)c;
    if (!o || !attr || !((u32)o->flags & GIC_EXTENDED)) return EINVAL_;
    gic_ext *e = (gic_ext *)o;
    char **na = realloc(e->pa_attr, (size_t)(e->npa + 1) * sizeof(char *)), **nv;
    if (!na) return ENOMEM_;
    e->pa_attr = na;
    nv = realloc(e->pa_val, (size_t)(e->npa + 1) * sizeof(char *));
    if (!nv) return ENOMEM_;
    e->pa_val = nv;
    e->pa_attr[e->npa] = strdup(attr);
    e->pa_val[e->npa] = value ? strdup(value) : 0;
    e->npa++;
    return 0;
}
krb5_error_code krb5_get_init_creds_opt_set_process_last_req(krb5_context c, krb5_get_init_creds_opt *o, krb5_gic_process_last_req f, void *d) {
    (void)c;
    if (!o || !((u32)o->flags & GIC_EXTENDED)) return EINVAL_;
    gic_ext *e = (gic_ext *)o;
    e->lr = f; e->lr_data = d;
    return 0;
}
void krb5_verify_init_creds_opt_init(krb5_verify_init_creds_opt *o) { if (o) memset(o, 0, sizeof *o); }
void krb5_verify_init_creds_opt_set_ap_req_nofail(krb5_verify_init_creds_opt *o, int v) { if (o) { o->flags |= 0x1; o->ap_req_nofail = v; } }

/* ===================================================================================================== sistema */
struct k5_ifaddrs { struct k5_ifaddrs *ifa_next; char *ifa_name; u32 ifa_flags; k5_sa *ifa_addr, *ifa_netmask, *ifa_dstaddr; void *ifa_data; };
int getifaddrs(struct k5_ifaddrs **out);
void freeifaddrs(struct k5_ifaddrs *ifa);
/* endereços das interfaces ativas, fora a de loopback (como o os_localaddr do MIT) */
krb5_error_code krb5_os_localaddr(krb5_context c, krb5_address ***out) {
    (void)c;
    if (!out) return EINVAL_;
    *out = 0;
    struct k5_ifaddrs *ifs = 0;
    if (getifaddrs(&ifs)) return ENOMEM_;
    int n = 0;
    krb5_address **v = calloc(1, sizeof *v);
    for (struct k5_ifaddrs *i = ifs; i && v; i = i->ifa_next) {
        if (!i->ifa_addr || !(i->ifa_flags & 0x1) || (i->ifa_flags & 0x8)) continue;   /* IFF_UP, IFF_LOOPBACK */
        krb5_address *a = 0;
        if (sa_to_addr(i->ifa_addr, &a, 0)) continue;
        int dup = 0;
        for (int k = 0; k < n && !dup; k++) dup = v[k]->addrtype == a->addrtype && v[k]->length == a->length && !memcmp(v[k]->contents, a->contents, a->length);
        if (dup) { free_addr(a); continue; }
        krb5_address **nv = realloc(v, (size_t)(n + 2) * sizeof *v);
        if (!nv) { free_addr(a); break; }
        v = nv;
        v[n++] = a;
        v[n] = 0;
    }
    freeifaddrs(ifs);
    if (!v) return ENOMEM_;
    *out = v;                                           /* sem interface ativa: lista vazia */
    return 0;
}
/* senha do terminal, sem eco; com prompt2, pede de novo e confere */
krb5_error_code krb5_read_password(krb5_context c, const char *prompt, const char *prompt2, char *buf, unsigned int *size) {
    (void)c;
    if (!buf || !size || !*size) return EINVAL_;
    if (!readpassphrase(prompt ? prompt : "", buf, *size, 0)) return KRB5_LIBOS_PWDINTR;
    if (prompt2) {
        char *b2 = malloc(*size);
        if (!b2) return ENOMEM_;
        if (!readpassphrase(prompt2, b2, *size, 0)) { memset(buf, 0, *size); free(b2); return KRB5_LIBOS_PWDINTR; }
        int same = !strcmp(buf, b2);
        memset(b2, 0, *size);
        free(b2);
        if (!same) { memset(buf, 0, *size); return KRB5_LIBOS_BADPWDMATCH; }
    }
    *size = (unsigned)strlen(buf);
    return 0;
}
krb5_error_code krb5_prompter_posix(krb5_context c, void *data, const char *name, const char *banner, int n, krb5_prompt prompts[]) {
    (void)c; (void)data;
    if (name) { write(2, name, strlen(name)); write(2, "\n", 1); }
    if (banner) { write(2, banner, strlen(banner)); write(2, "\n", 1); }
    for (int i = 0; i < n; i++) {
        krb5_data *r = prompts[i].reply;
        if (!r || !r->data || !r->length) return EINVAL_;
        char p[512];
        snprintf(p, sizeof p, "%s: ", prompts[i].prompt ? prompts[i].prompt : "");
        if (!readpassphrase(p, r->data, r->length, prompts[i].hidden ? 0 : 1)) return KRB5_LIBOS_PWDINTR;
        r->length = (unsigned)strlen(r->data);
    }
    return 0;
}
