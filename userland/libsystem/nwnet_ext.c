/*
 * mOS — Network.framework, API C (nw_*), segunda parte: os objetos que não mexem no transporte de nwnet.c.
 *
 * Coberto aqui: registros TXT (RFC 6763, bytes e dicionário), descritores de anúncio e de busca (Bonjour e serviço de
 * aplicativo), resultado de busca, contexto de privacidade (com o padrão NW_DEFAULT_PRIVACY_CONTEXT), proxies
 * (HTTP CONNECT, SOCKS v5, relay, Oblivious HTTP) e saltos de relay, resolvedor criptografado (DoH, DoT),
 * descritores de grupo (multicast e multiplex), grupos de conexão sobre UDP multicast (socket do kernel, entrada no
 * grupo com IP_ADD_MEMBERSHIP / IPV6_JOIN_GROUP), canal Ethernet e as constantes kNWErrorDomain*. O nw_framer (definição,
 * opções, mensagens e o motor no fio da conexão) é todo de nwnet.c.
 *
 * Limites, com o porquê:
 *   - o nw_browser em si (objeto, fila, estados, busca DNS-SD) mora em nwnet_onda5.c; aqui ficam o descritor e o
 *     resultado, com cx_nw_browse_result_new para o browser montar os resultados.
 *   - canal Ethernet: o kernel do mOS não dá a um processo acesso ao enlace (nem BPF, nem canal de interface);
 *     o canal falha ao iniciar com ENOTSUP, como no macOS sem o direito de protocolo próprio.
 *   - grupo multiplex: precisa de um transporte multiplexado (QUIC), que o mOS ainda não tem: falha com
 *     EPROTONOSUPPORT.
 *   - proxies e resolvedor do contexto de privacidade ficam guardados; o transporte de nwnet.c conecta direto.
 */
#include "foundation.h"
#include "libc.h"
#include "mnet.h"

id objc_retain(id o);
void objc_release(id o);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_main_queue(void);
void dispatch_retain(void *o);
void dispatch_release(void *o);
void *dispatch_data_create(const void *buf, size_t n, void *queue, void *destructor);
void *dispatch_data_create_map(void *d, const void **buf, size_t *n);
int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
int socket(int, int, int);
int bind(int, const void *, unsigned);
int getsockname(int, void *, unsigned *);
int setsockopt(int, int, int, const void *, unsigned);
long sendto(int, const void *, unsigned long, int, const void *, unsigned);
long recvfrom(int, void *, unsigned long, int, void *, unsigned *);
int close(int);
int fcntl(int, int, ...);
typedef struct { int fd; short events, revents; } pfd_t;
int poll(pfd_t *, unsigned, int);
int *__error(void);
u64 clock_gettime_nsec_np(int clk);

/* de nwnet.c */
void cx_nw_init(void);
id cx_nw_error_new(int dom, int code);
id cx_nw_path_now(void);
void cx_nw_ip_metadata_set_receive_time(id m, u64 t);
id cx_nw_parameters_privacy_context(void *p);
u8 cx_nw_parameters_multicast_loopback_disabled(void *p);
id nw_endpoint_create_address(const u8 *sa);
const u8 *nw_endpoint_get_address(void *e);
int nw_endpoint_get_type(void *e);
id nw_parameters_copy(void *p);
id nw_connection_create(void *endpoint, void *params);
void nw_connection_cancel(void *c);
id nw_content_context_create(const char *ident);
id nw_ip_create_metadata(void);
id nw_udp_create_metadata(void);
id nw_protocol_copy_ip_definition(void);
id nw_protocol_copy_udp_definition(void);
u8 nw_protocol_definition_is_equal(void *a, void *b);
int nw_interface_get_type(void *i);
const char *nw_interface_get_name(void *i);
const char *nw_endpoint_get_bonjour_service_name(void *e);
const char *nw_endpoint_get_bonjour_service_type(void *e);
const char *nw_endpoint_get_bonjour_service_domain(void *e);

enum { ED_INVALID, ED_POSIX, ED_DNS, ED_TLS };

/* blocos */
typedef struct { void *isa; int flags, reserved; void *invoke; void *desc; } blk_t;
#define BLK(b) ((blk_t *)(b))
static void *bcopy_(void *b) { return b ? _Block_copy(b) : 0; }
static void brel(void *b) { if (b) _Block_release(b); }

static unsigned g_lock;
static void LK(void) { os_unfair_lock_lock(&g_lock); }
static void ULK(void) { os_unfair_lock_unlock(&g_lock); }
static id retain(id o) { return o ? objc_retain(o) : 0; }
static void rel(id o) { if (o) objc_release(o); }
static char *dupc(const char *s) { return s ? mnet_strndup(s, strlen(s)) : 0; }

/* lista de textos (domínios de proxy, cabeçalhos) */
typedef struct { char **v; int n; } strs_t;
static void strs_add(strs_t *l, const char *s) {
    if (!s) return;
    char **nv = realloc(l->v, (size_t)(l->n + 1) * sizeof(char *));
    if (!nv) return;
    l->v = nv; l->v[l->n++] = dupc(s);
}
static void strs_clear(strs_t *l) { for (int i = 0; i < l->n; i++) free(l->v[i]); free(l->v); l->v = 0; l->n = 0; }

/* ---------------------------------------------------------------- classes */
#define CLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
extern cx_class_t OS_nw_object_c __asm__("OBJC_CLASS_$_OS_nw_object");
extern cx_class_t OS_nw_interface_c __asm__("OBJC_CLASS_$_OS_nw_interface");
CLASS(OS_nw_txt_record) CLASS(OS_nw_advertise_descriptor) CLASS(OS_nw_browse_descriptor) CLASS(OS_nw_browse_result)
CLASS(OS_nw_privacy_context) CLASS(OS_nw_proxy_config) CLASS(OS_nw_relay_hop) CLASS(OS_nw_resolver_config)
CLASS(OS_nw_group_descriptor) CLASS(OS_nw_connection_group) CLASS(OS_nw_ethernet_channel)
static int g_ready;
static id xnew(cx_class_t *k, size_t sz) { cx_nw_init(); id o = cx_alloc_instance(k); memset((u8 *)o + 8, 0, sz - 8); return o; }
static int isa_is(void *o, cx_class_t *k) { return o && object_getClass((id)o) == k; }
static void super_dealloc(id s, SEL c) { IMP sup = cx_lookup(&OS_nw_object_c, c); if (sup) ((void (*)(id, SEL))sup)(s, c); }

/* ---------------------------------------------------------------- constantes de domínio de erro */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cx_cfconst_t;
#define CFCONST(var, text) \
    static cx_cfconst_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s;
CFCONST(kNWErrorDomainPOSIX, "kNWErrorDomainPOSIX")
CFCONST(kNWErrorDomainDNS, "kNWErrorDomainDNS")
CFCONST(kNWErrorDomainTLS, "kNWErrorDomainTLS")
CFCONST(kNWErrorDomainWiFiAware, "kNWErrorDomainWiFiAware")

/* ---------------------------------------------------------------- TXT (RFC 6763 §6) */
/* o registro guarda sempre os bytes: uma sequência de strings com 1 byte de tamanho na frente. Dicionário quando
 * todas as strings são "chave" ou "chave=valor" com chave ASCII válida e sem repetição. */
enum { TXK_INVALID, TXK_NOT_PRESENT, TXK_NO_VALUE, TXK_EMPTY_VALUE, TXK_NON_EMPTY_VALUE };
typedef struct { cx_class_t *isa; u8 *b; size_t n; int dict; } NWTxt_t;
#define TX(o) ((NWTxt_t *)(o))
static void tx_dealloc(id s, SEL c) { free(TX(s)->b); super_dealloc(s, c); }
static int is_tx(void *o) { return isa_is(o, &OS_nw_txt_record_c); }
static int key_ok(const char *k) {
    if (!k || !*k) return 0;
    size_t n = strlen(k);
    if (n > 255) return 0;
    for (size_t i = 0; i < n; i++) if ((u8)k[i] < 0x20 || (u8)k[i] > 0x7e || k[i] == '=') return 0;
    return 1;
}
static int key_eq(const u8 *a, size_t na, const char *k) {      /* chaves comparadas sem caixa (RFC 6763 §6.4) */
    size_t nk = strlen(k);
    if (na != nk) return 0;
    for (size_t i = 0; i < na; i++) {
        int x = a[i], y = (u8)k[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return 1;
}
/* percorre as strings: cb(chave, tamanho da chave, valor, tamanho do valor, tem '=', ctx) */
typedef int (*txt_cb)(const u8 *k, size_t nk, const u8 *v, size_t nv, int has_eq, void *ctx);
static int txt_walk(const u8 *b, size_t n, txt_cb cb, void *ctx) {
    size_t i = 0;
    while (i < n) {
        size_t l = b[i++];
        if (i + l > n) return -1;
        const u8 *s = b + i;
        size_t e = 0;
        while (e < l && s[e] != '=') e++;
        if (cb && !cb(s, e, e < l ? s + e + 1 : 0, e < l ? l - e - 1 : 0, e < l, ctx)) return 0;
        i += l;
    }
    return 1;
}
static int dict_check_cb(const u8 *k, size_t nk, const u8 *v, size_t nv, int eq, void *ctx) {
    (void)v; (void)nv; (void)eq;
    int *ok = ctx;
    if (!nk) { *ok = 0; return 0; }
    for (size_t i = 0; i < nk; i++) if (k[i] < 0x20 || k[i] > 0x7e) { *ok = 0; return 0; }
    return 1;
}
static int txt_is_dict(const u8 *b, size_t n) {
    int ok = 1;
    if (txt_walk(b, n, dict_check_cb, &ok) < 0) return 0;
    return ok;
}
id nw_txt_record_create_with_bytes(const u8 *b, size_t n) {
    if (!b || !n) return 0;
    id t = xnew(&OS_nw_txt_record_c, sizeof(NWTxt_t));
    TX(t)->b = malloc(n);
    if (!TX(t)->b) { rel(t); return 0; }
    memcpy(TX(t)->b, b, n); TX(t)->n = n;
    TX(t)->dict = txt_is_dict(b, n);
    return t;
}
id nw_txt_record_create_dictionary(void) { id t = xnew(&OS_nw_txt_record_c, sizeof(NWTxt_t)); TX(t)->dict = 1; return t; }
id nw_txt_record_copy(void *t) {
    if (!is_tx(t)) return 0;
    id c = xnew(&OS_nw_txt_record_c, sizeof(NWTxt_t));
    LK();
    if (TX(t)->n && (TX(c)->b = malloc(TX(t)->n))) { memcpy(TX(c)->b, TX(t)->b, TX(t)->n); TX(c)->n = TX(t)->n; }
    TX(c)->dict = TX(t)->dict;
    ULK();
    return c;
}
u8 nw_txt_record_is_dictionary(void *t) { return is_tx(t) && TX(t)->dict; }
u8 nw_txt_record_is_equal(void *a, void *b) {
    if (a == b) return 1;
    if (!is_tx(a) || !is_tx(b)) return 0;
    LK(); int eq = TX(a)->n == TX(b)->n && (!TX(a)->n || !memcmp(TX(a)->b, TX(b)->b, TX(a)->n)); ULK();
    return eq;
}
typedef struct { const char *key; const u8 *base; long off; const u8 *v; size_t nv; int eq; } find_t;
static int find_cb(const u8 *k, size_t nk, const u8 *v, size_t nv, int eq, void *ctx) {
    find_t *f = ctx;
    if (!key_eq(k, nk, f->key)) return 1;
    f->off = (long)(k - 1 - f->base); f->v = v; f->nv = nv; f->eq = eq;
    return 0;
}
/* procura a chave; devolve o deslocamento do byte de tamanho, ou -1 */
static long txt_find(NWTxt_t *t, const char *key, find_t *f) {
    memset(f, 0, sizeof *f); f->key = key; f->off = -1; f->base = t->b;
    if (!t->b) return -1;
    txt_walk(t->b, t->n, find_cb, f);
    return f->off;
}
static int found_kind(const find_t *f) { return f->off < 0 ? TXK_NOT_PRESENT : !f->eq ? TXK_NO_VALUE : f->nv ? TXK_NON_EMPTY_VALUE : TXK_EMPTY_VALUE; }
int nw_txt_record_find_key(void *t, const char *key) {
    if (!is_tx(t) || !key_ok(key)) return TXK_INVALID;
    find_t f;
    LK(); txt_find(TX(t), key, &f); int k = found_kind(&f); ULK();
    return k;
}
u8 nw_txt_record_access_key(void *t, const char *key, void *blk) {
    if (!blk) return 0;
    if (!is_tx(t) || !key_ok(key)) return ((u8 (*)(void *, const char *, int, const u8 *, size_t))BLK(blk)->invoke)(blk, key, TXK_INVALID, 0, 0);
    find_t f;
    LK();
    txt_find(TX(t), key, &f);
    int k = found_kind(&f);
    /* o bloco recebe uma cópia: o registro pode mudar em outro fio */
    u8 *v = k == TXK_NON_EMPTY_VALUE ? malloc(f.nv) : 0;
    if (v) memcpy(v, f.v, f.nv);
    size_t nv = v ? f.nv : 0;
    ULK();
    u8 r = ((u8 (*)(void *, const char *, int, const u8 *, size_t))BLK(blk)->invoke)(blk, key, k, k == TXK_EMPTY_VALUE ? (const u8 *)"" : v, nv);
    free(v);
    return r;
}
static void txt_cut(NWTxt_t *t, long off) {
    size_t l = (size_t)t->b[off] + 1;
    memmove(t->b + off, t->b + off + (long)l, t->n - (size_t)off - l);
    t->n -= l;
}
u8 nw_txt_record_set_key(void *t, const char *key, const u8 *v, size_t nv) {
    if (!is_tx(t) || !TX(t)->dict || !key_ok(key) || (!v && nv)) return 0;     /* buffer que não é dicionário: só leitura */
    size_t nk = strlen(key), l = nk + (v ? 1 + nv : 0);
    if (l > 255) return 0;
    LK();
    find_t f;
    if (txt_find(TX(t), key, &f) >= 0) txt_cut(TX(t), f.off);
    u8 *nb = realloc(TX(t)->b, TX(t)->n + 1 + l);
    if (!nb) { ULK(); return 0; }
    TX(t)->b = nb;
    u8 *p = nb + TX(t)->n;
    *p++ = (u8)l;
    memcpy(p, key, nk); p += nk;
    if (v) { *p++ = '='; if (nv) memcpy(p, v, nv); }
    TX(t)->n += 1 + l;
    ULK();
    return 1;
}
u8 nw_txt_record_remove_key(void *t, const char *key) {
    if (!is_tx(t) || !TX(t)->dict || !key_ok(key)) return 0;
    LK();
    find_t f;
    int ok = txt_find(TX(t), key, &f) >= 0;
    if (ok) txt_cut(TX(t), f.off);
    ULK();
    return ok;
}
static int count_cb(const u8 *k, size_t nk, const u8 *v, size_t nv, int eq, void *ctx) { (void)k; (void)nk; (void)v; (void)nv; (void)eq; (*(size_t *)ctx)++; return 1; }
size_t nw_txt_record_get_key_count(void *t) {
    if (!is_tx(t) || !TX(t)->dict) return 0;
    size_t n = 0;
    LK(); if (TX(t)->b) txt_walk(TX(t)->b, TX(t)->n, count_cb, &n); ULK();
    return n;
}
/* acesso aos bytes e ao percurso trabalham sobre uma cópia (o bloco não pode mexer no registro) */
static u8 *txt_snapshot(void *t, size_t *n) {
    LK();
    u8 *b = TX(t)->n ? malloc(TX(t)->n) : 0;
    if (b) memcpy(b, TX(t)->b, TX(t)->n);
    *n = b ? TX(t)->n : 0;
    ULK();
    return b;
}
u8 nw_txt_record_access_bytes(void *t, void *blk) {
    if (!is_tx(t) || !blk) return 0;
    size_t n; u8 *b = txt_snapshot(t, &n);
    u8 r = ((u8 (*)(void *, const u8 *, size_t))BLK(blk)->invoke)(blk, b ? b : (const u8 *)"", n);
    free(b);
    return r;
}
typedef struct { void *blk; int stopped; } apply_t;
static int apply_cb(const u8 *k, size_t nk, const u8 *v, size_t nv, int eq, void *ctx) {
    apply_t *a = ctx;
    char key[256];
    memcpy(key, k, nk); key[nk] = 0;
    int kind = !eq ? TXK_NO_VALUE : nv ? TXK_NON_EMPTY_VALUE : TXK_EMPTY_VALUE;
    if (!((u8 (*)(void *, const char *, int, const u8 *, size_t))BLK(a->blk)->invoke)(a->blk, key, kind, eq ? (v ? v : (const u8 *)"") : 0, nv)) { a->stopped = 1; return 0; }
    return 1;
}
/* devolve false se o percurso parou antes do fim (o bloco devolveu false) ou se o registro não é dicionário */
u8 nw_txt_record_apply(void *t, void *blk) {
    if (!is_tx(t) || !blk || !TX(t)->dict) return 0;
    size_t n; u8 *b = txt_snapshot(t, &n);
    apply_t a = {blk, 0};
    if (b) txt_walk(b, n, apply_cb, &a);
    free(b);
    return !a.stopped;
}

/* ---------------------------------------------------------------- descritores de anúncio e de busca */
typedef struct { cx_class_t *isa; char *name, *type, *domain, *app_service; id txt; int no_auto_rename; } NWAdv_t;
#define AD(o) ((NWAdv_t *)(o))
static void ad_dealloc(id s, SEL c) { free(AD(s)->name); free(AD(s)->type); free(AD(s)->domain); free(AD(s)->app_service); rel(AD(s)->txt); super_dealloc(s, c); }
static int is_ad(void *o) { return isa_is(o, &OS_nw_advertise_descriptor_c); }
id nw_advertise_descriptor_create_bonjour_service(const char *name, const char *type, const char *domain) {
    if (!type || !*type) return 0;
    id d = xnew(&OS_nw_advertise_descriptor_c, sizeof(NWAdv_t));
    AD(d)->name = dupc(name); AD(d)->type = dupc(type); AD(d)->domain = dupc(domain);
    return d;
}
id nw_advertise_descriptor_create_application_service(const char *svc) {
    if (!svc) return 0;
    id d = xnew(&OS_nw_advertise_descriptor_c, sizeof(NWAdv_t));
    AD(d)->app_service = dupc(svc);
    return d;
}
const char *nw_advertise_descriptor_get_application_service_name(void *d) { return is_ad(d) ? AD(d)->app_service : 0; }
void nw_advertise_descriptor_set_txt_record(void *d, const void *b, size_t n) {
    if (!is_ad(d)) return;
    id t = b && n ? nw_txt_record_create_with_bytes(b, n) : 0;
    LK(); id o = AD(d)->txt; AD(d)->txt = t; ULK();
    rel(o);
}
void nw_advertise_descriptor_set_txt_record_object(void *d, void *t) {
    if (!is_ad(d)) return;
    id c = nw_txt_record_copy(t);
    LK(); id o = AD(d)->txt; AD(d)->txt = c; ULK();
    rel(o);
}
id nw_advertise_descriptor_copy_txt_record_object(void *d) {
    if (!is_ad(d)) return 0;
    LK(); id t = retain(AD(d)->txt); ULK();
    if (!t) return 0;
    id c = nw_txt_record_copy(t);
    rel(t);
    return c;
}
void nw_advertise_descriptor_set_no_auto_rename(void *d, u8 v) { if (is_ad(d)) AD(d)->no_auto_rename = v; }
u8 nw_advertise_descriptor_get_no_auto_rename(void *d) { return is_ad(d) && AD(d)->no_auto_rename; }

typedef struct { cx_class_t *isa; char *type, *domain, *app_service; int include_txt; } NWBrowseD_t;
#define BD(o) ((NWBrowseD_t *)(o))
static void bd_dealloc(id s, SEL c) { free(BD(s)->type); free(BD(s)->domain); free(BD(s)->app_service); super_dealloc(s, c); }
static int is_bd(void *o) { return isa_is(o, &OS_nw_browse_descriptor_c); }
/* domínio NULL: os domínios padrão de busca (no macOS, local. mais os de área ampla) */
id nw_browse_descriptor_create_bonjour_service(const char *type, const char *domain) {
    if (!type) return 0;
    id d = xnew(&OS_nw_browse_descriptor_c, sizeof(NWBrowseD_t));
    BD(d)->type = dupc(type); BD(d)->domain = dupc(domain);
    return d;
}
id nw_browse_descriptor_create_application_service(const char *svc) {
    if (!svc) return 0;
    id d = xnew(&OS_nw_browse_descriptor_c, sizeof(NWBrowseD_t));
    BD(d)->app_service = dupc(svc);
    return d;
}
const char *nw_browse_descriptor_get_application_service_name(void *d) { return is_bd(d) ? BD(d)->app_service : 0; }
const char *nw_browse_descriptor_get_bonjour_service_type(void *d) { return is_bd(d) ? BD(d)->type : 0; }
const char *nw_browse_descriptor_get_bonjour_service_domain(void *d) { return is_bd(d) ? BD(d)->domain : 0; }
void nw_browse_descriptor_set_include_txt_record(void *d, u8 v) { if (is_bd(d)) BD(d)->include_txt = v; }
u8 nw_browse_descriptor_get_include_txt_record(void *d) { return is_bd(d) && BD(d)->include_txt; }

/* resultado de uma busca: o endpoint encontrado, as interfaces em que apareceu e o TXT */
typedef struct { cx_class_t *isa; id ifs[8]; int nifs; id txt; id endpoint; } NWBrowseR_t;
#define BR(o) ((NWBrowseR_t *)(o))
static void br_dealloc(id s, SEL c) { for (int i = 0; i < BR(s)->nifs; i++) rel(BR(s)->ifs[i]); rel(BR(s)->txt); rel(BR(s)->endpoint); super_dealloc(s, c); }
static int is_br(void *o) { return isa_is(o, &OS_nw_browse_result_c); }
size_t nw_browse_result_get_interfaces_count(void *r) { return is_br(r) ? (size_t)BR(r)->nifs : 0; }
id nw_browse_result_copy_txt_record_object(void *r) { return is_br(r) ? nw_txt_record_copy(BR(r)->txt) : 0; }
void nw_browse_result_enumerate_interfaces(void *r, void *blk) {
    if (!is_br(r) || !blk) return;
    for (int i = 0; i < BR(r)->nifs; i++) if (!((u8 (*)(void *, id))BLK(blk)->invoke)(blk, BR(r)->ifs[i])) break;
}
id nw_browse_result_copy_endpoint(void *r) { return is_br(r) ? retain(BR(r)->endpoint) : 0; }
/* para nwnet_onda5.c (nw_browser): resultado +1 com o endpoint, o TXT (copiado) e as interfaces (retidas) */
id cx_nw_browse_result_new(id ep, id txt, id *ifs, int nifs) {
    id r = xnew(&OS_nw_browse_result_c, sizeof(NWBrowseR_t));
    BR(r)->endpoint = retain(ep); BR(r)->txt = txt ? nw_txt_record_copy(txt) : 0;
    for (int i = 0; i < nifs && i < 8; i++) BR(r)->ifs[BR(r)->nifs++] = retain(ifs[i]);
    return r;
}
static int str_eq(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }
static int ep_same(void *a, void *b) {
    if (a == b) return 1;
    if (!a || !b || nw_endpoint_get_type(a) != nw_endpoint_get_type(b)) return 0;
    if (nw_endpoint_get_type(a) == 3)      /* nw_endpoint_type_bonjour_service */
        return str_eq(nw_endpoint_get_bonjour_service_name(a), nw_endpoint_get_bonjour_service_name(b)) &&
               str_eq(nw_endpoint_get_bonjour_service_type(a), nw_endpoint_get_bonjour_service_type(b)) &&
               str_eq(nw_endpoint_get_bonjour_service_domain(a), nw_endpoint_get_bonjour_service_domain(b));
    return 0;
}
static int if_in(id i, NWBrowseR_t *r) {
    for (int k = 0; k < r->nifs; k++)
        if (r->ifs[k] == i || str_eq(nw_interface_get_name(r->ifs[k]), nw_interface_get_name(i))) return 1;
    return 0;
}
/* nw_browse_result_change_t: identical 0x01, result_added 0x02, result_removed 0x04, interface_added 0x08,
 * interface_removed 0x10, txt_record_changed 0x20 */
u64 nw_browse_result_get_changes(void *o, void *n) {
    if (!o && !n) return 0;
    if (!o) return is_br(n) ? 0x02 : 0;
    if (!n) return is_br(o) ? 0x04 : 0;
    if (!is_br(o) || !is_br(n)) return 0;
    if (!ep_same(BR(o)->endpoint, BR(n)->endpoint)) return 0x04 | 0x02;   /* outro serviço: sai um, entra outro */
    u64 ch = 0;
    for (int k = 0; k < BR(n)->nifs; k++) if (!if_in(BR(n)->ifs[k], BR(o))) { ch |= 0x08; break; }
    for (int k = 0; k < BR(o)->nifs; k++) if (!if_in(BR(o)->ifs[k], BR(n))) { ch |= 0x10; break; }
    id ta = BR(o)->txt, tb = BR(n)->txt;
    if ((ta || tb) && !(ta && tb && nw_txt_record_is_equal(ta, tb))) ch |= 0x20;
    return ch ? ch : 0x01;
}

/* ---------------------------------------------------------------- resolvedor, proxies, contexto de privacidade */
enum { RC_HTTPS = 1, RC_TLS = 2 };
typedef struct { cx_class_t *isa; int kind; id endpoint; id servers[8]; int nservers; } NWResolver_t;
#define RC(o) ((NWResolver_t *)(o))
static void rc_dealloc(id s, SEL c) { rel(RC(s)->endpoint); for (int i = 0; i < RC(s)->nservers; i++) rel(RC(s)->servers[i]); super_dealloc(s, c); }
static int is_rc(void *o) { return isa_is(o, &OS_nw_resolver_config_c); }
static id rc_new(int kind, void *ep) {
    if (!ep) return 0;
    id r = xnew(&OS_nw_resolver_config_c, sizeof(NWResolver_t));
    RC(r)->kind = kind; RC(r)->endpoint = retain((id)ep);
    return r;
}
id nw_resolver_config_create_https(void *url_ep) { return rc_new(RC_HTTPS, url_ep); }
id nw_resolver_config_create_tls(void *server_ep) { return rc_new(RC_TLS, server_ep); }
void nw_resolver_config_add_server_address(void *r, void *ep) {
    if (!is_rc(r) || !ep) return;
    LK(); if (RC(r)->nservers < 8) RC(r)->servers[RC(r)->nservers++] = retain((id)ep); ULK();
}
void nw_resolver_config_add_name_server(void *r, void *ep) { nw_resolver_config_add_server_address(r, ep); }

typedef struct { cx_class_t *isa; id h3, h2, tls; mnet_hdrs_t hdrs; } NWHop_t;
#define HP(o) ((NWHop_t *)(o))
static void hp_dealloc(id s, SEL c) { rel(HP(s)->h3); rel(HP(s)->h2); rel(HP(s)->tls); mnet_hdrs_free(&HP(s)->hdrs); super_dealloc(s, c); }
static int is_hp(void *o) { return isa_is(o, &OS_nw_relay_hop_c); }
id nw_relay_hop_create(void *h3, void *h2, void *tls) {
    if (!h3 && !h2) return 0;
    id h = xnew(&OS_nw_relay_hop_c, sizeof(NWHop_t));
    HP(h)->h3 = retain((id)h3); HP(h)->h2 = retain((id)h2); HP(h)->tls = retain((id)tls);
    return h;
}
void nw_relay_hop_add_additional_http_header_field(void *h, const char *n, const char *v) {
    if (!is_hp(h) || !n || !v) return;
    LK(); mnet_hdrs_add(&HP(h)->hdrs, n, strlen(n), v, strlen(v)); ULK();
}

enum { PX_HTTP_CONNECT = 1, PX_SOCKS5, PX_RELAY, PX_OHTTP };
typedef struct {
    cx_class_t *isa; int kind; id endpoint, tls, hop1, hop2;
    char *path, *user, *pass; u8 *key; size_t nkey; int failover;
    strs_t match, excluded;
} NWProxy_t;
#define PX(o) ((NWProxy_t *)(o))
static void px_dealloc(id s, SEL c) {
    NWProxy_t *p = PX(s);
    rel(p->endpoint); rel(p->tls); rel(p->hop1); rel(p->hop2);
    free(p->path); free(p->user); free(p->pass); free(p->key);
    strs_clear(&p->match); strs_clear(&p->excluded);
    super_dealloc(s, c);
}
static int is_px(void *o) { return isa_is(o, &OS_nw_proxy_config_c); }
static id px_new(int kind) { id p = xnew(&OS_nw_proxy_config_c, sizeof(NWProxy_t)); PX(p)->kind = kind; return p; }
id nw_proxy_config_create_http_connect(void *ep, void *tls) { if (!ep) return 0; id p = px_new(PX_HTTP_CONNECT); PX(p)->endpoint = retain((id)ep); PX(p)->tls = retain((id)tls); return p; }
id nw_proxy_config_create_socksv5(void *ep) { if (!ep) return 0; id p = px_new(PX_SOCKS5); PX(p)->endpoint = retain((id)ep); return p; }
id nw_proxy_config_create_relay(void *first, void *second) {
    if (!is_hp(first)) return 0;
    id p = px_new(PX_RELAY);
    PX(p)->hop1 = retain((id)first); PX(p)->hop2 = is_hp(second) ? retain((id)second) : 0;
    return p;
}
id nw_proxy_config_create_oblivious_http(void *relay, const char *path, const u8 *key, size_t nkey) {
    if (!is_hp(relay) || !path || !key || !nkey) return 0;
    id p = px_new(PX_OHTTP);
    PX(p)->hop1 = retain((id)relay); PX(p)->path = dupc(path);
    PX(p)->key = malloc(nkey);
    if (PX(p)->key) { memcpy(PX(p)->key, key, nkey); PX(p)->nkey = nkey; }
    return p;
}
void nw_proxy_config_set_username_and_password(void *p, const char *user, const char *pass) {
    if (!is_px(p)) return;
    char *u = dupc(user), *w = dupc(pass);
    LK(); free(PX(p)->user); free(PX(p)->pass); PX(p)->user = u; PX(p)->pass = w; ULK();
}
void nw_proxy_config_set_failover_allowed(void *p, u8 v) { if (is_px(p)) PX(p)->failover = v; }
u8 nw_proxy_config_get_failover_allowed(void *p) { return is_px(p) && PX(p)->failover; }
void nw_proxy_config_add_match_domain(void *p, const char *d) { if (is_px(p) && d) { LK(); strs_add(&PX(p)->match, d); ULK(); } }
void nw_proxy_config_clear_match_domains(void *p) { if (is_px(p)) { LK(); strs_clear(&PX(p)->match); ULK(); } }
void nw_proxy_config_add_excluded_domain(void *p, const char *d) { if (is_px(p) && d) { LK(); strs_add(&PX(p)->excluded, d); ULK(); } }
void nw_proxy_config_clear_excluded_domains(void *p) { if (is_px(p)) { LK(); strs_clear(&PX(p)->excluded); ULK(); } }
static void strs_enum(strs_t *l, void *blk) {
    LK();
    strs_t c = {0};
    for (int i = 0; i < l->n; i++) strs_add(&c, l->v[i]);
    ULK();
    for (int i = 0; i < c.n; i++) ((void (*)(void *, const char *))BLK(blk)->invoke)(blk, c.v[i]);
    strs_clear(&c);
}
void nw_proxy_config_enumerate_match_domains(void *p, void *blk) { if (is_px(p) && blk) strs_enum(&PX(p)->match, blk); }
void nw_proxy_config_enumerate_excluded_domains(void *p, void *blk) { if (is_px(p) && blk) strs_enum(&PX(p)->excluded, blk); }

typedef struct { cx_class_t *isa; char *desc; int no_log, require_enc, flushes; id fallback; id proxies[8]; int nproxies; } NWPriv_t;
#define PV(o) ((NWPriv_t *)(o))
static void pv_dealloc(id s, SEL c) { free(PV(s)->desc); rel(PV(s)->fallback); for (int i = 0; i < PV(s)->nproxies; i++) rel(PV(s)->proxies[i]); super_dealloc(s, c); }
static int is_pv(void *o) { return isa_is(o, &OS_nw_privacy_context_c); }
/* NW_DEFAULT_PRIVACY_CONTEXT: objeto global criado na inicialização das classes */
id _nw_privacy_context_default_context;
id nw_privacy_context_create(const char *desc) {
    id p = xnew(&OS_nw_privacy_context_c, sizeof(NWPriv_t));
    PV(p)->desc = dupc(desc ? desc : "");
    return p;
}
/* o contexto não tem cache próprio no mOS: as respostas de DNS ficam no cache do kernel, que é do sistema todo e
 * não aceita limpeza vinda de um processo; os tickets de TLS não são reaproveitados entre conexões do Network.
 * Conta a limpeza pedida (não há o que descartar). */
void nw_privacy_context_flush_cache(void *p) { if (is_pv(p)) __sync_fetch_and_add(&PV(p)->flushes, 1); }
void nw_privacy_context_disable_logging(void *p) { if (is_pv(p)) PV(p)->no_log = 1; }
void nw_privacy_context_require_encrypted_name_resolution(void *p, u8 req, void *fallback) {
    if (!is_pv(p)) return;
    id f = is_rc(fallback) ? retain((id)fallback) : 0;
    LK(); id o = PV(p)->fallback; PV(p)->fallback = f; PV(p)->require_enc = req; ULK();
    rel(o);
}
void nw_privacy_context_add_proxy(void *p, void *px) {
    if (!is_pv(p) || !is_px(px)) return;
    LK(); if (PV(p)->nproxies < 8) PV(p)->proxies[PV(p)->nproxies++] = retain((id)px); ULK();
}
void nw_privacy_context_clear_proxies(void *p) {
    if (!is_pv(p)) return;
    LK(); int n = PV(p)->nproxies; id v[8]; memcpy(v, PV(p)->proxies, sizeof v); PV(p)->nproxies = 0; ULK();
    for (int i = 0; i < n; i++) rel(v[i]);
}

/* ---------------------------------------------------------------- descritores de grupo */
enum { GD_MULTICAST = 1, GD_MULTIPLEX };
typedef struct { cx_class_t *isa; int kind; id eps[8]; int neps; id source; int no_unicast; } NWGroupD_t;
#define GD(o) ((NWGroupD_t *)(o))
static void gd_dealloc(id s, SEL c) { for (int i = 0; i < GD(s)->neps; i++) rel(GD(s)->eps[i]); rel(GD(s)->source); super_dealloc(s, c); }
static int is_gd(void *o) { return isa_is(o, &OS_nw_group_descriptor_c); }
static int is_mcast(const u8 *sa) {
    if (!sa) return 0;
    if (sa[1] == 2) return (sa[4] & 0xF0) == 0xE0;          /* 224.0.0.0/4 */
    if (sa[1] == 30) return sa[8] == 0xFF;                  /* ff00::/8 */
    return 0;
}
id nw_group_descriptor_create_multicast(void *group) {
    if (!group || !is_mcast(nw_endpoint_get_address(group))) return 0;
    id d = xnew(&OS_nw_group_descriptor_c, sizeof(NWGroupD_t));
    GD(d)->kind = GD_MULTICAST; GD(d)->eps[GD(d)->neps++] = retain((id)group);
    return d;
}
id nw_group_descriptor_create_multiplex(void *remote) {
    if (!remote) return 0;
    id d = xnew(&OS_nw_group_descriptor_c, sizeof(NWGroupD_t));
    GD(d)->kind = GD_MULTIPLEX; GD(d)->eps[GD(d)->neps++] = retain((id)remote);
    return d;
}
/* multicast: só endereços de grupo; multiplex: um endpoint só */
u8 nw_group_descriptor_add_endpoint(void *d, void *ep) {
    if (!is_gd(d) || !ep) return 0;
    if (GD(d)->kind == GD_MULTIPLEX || !is_mcast(nw_endpoint_get_address(ep))) return 0;
    LK(); int ok = GD(d)->neps < 8; if (ok) GD(d)->eps[GD(d)->neps++] = retain((id)ep); ULK();
    return ok;
}
void nw_group_descriptor_enumerate_endpoints(void *d, void *blk) {
    if (!is_gd(d) || !blk) return;
    for (int i = 0; i < GD(d)->neps; i++) if (!((u8 (*)(void *, id))BLK(blk)->invoke)(blk, GD(d)->eps[i])) break;
}
void nw_multicast_group_descriptor_set_specific_source(void *d, void *src) {
    if (!is_gd(d) || GD(d)->kind != GD_MULTICAST) return;
    LK(); id o = GD(d)->source; GD(d)->source = retain((id)src); ULK();
    rel(o);
}
void nw_multicast_group_descriptor_set_disable_unicast_traffic(void *d, u8 v) { if (is_gd(d) && GD(d)->kind == GD_MULTICAST) GD(d)->no_unicast = v; }
u8 nw_multicast_group_descriptor_get_disable_unicast_traffic(void *d) { return is_gd(d) && GD(d)->no_unicast; }

/* ---------------------------------------------------------------- grupos de conexão (UDP multicast) */
enum { GS_INVALID, GS_WAITING, GS_READY, GS_FAILED, GS_CANCELLED };
#define RING 32
typedef struct {
    cx_class_t *isa; id desc, params;
    void *queue, *state_h, *recv_h, *newconn_h;
    u32 max_msg; int reject_big;
    int state, started, cancel, fd;
    id extracted[8]; int nextr;
    struct { id ctx; u8 sa[28]; u64 t; } ring[RING]; int ring_pos;
} NWGroup_t;
#define GR(o) ((NWGroup_t *)(o))
static void gr_dealloc(id s, SEL c) {
    NWGroup_t *g = GR(s);
    rel(g->desc); rel(g->params); brel(g->state_h); brel(g->recv_h); brel(g->newconn_h);
    if (g->queue) dispatch_release(g->queue);
    for (int i = 0; i < g->nextr; i++) rel(g->extracted[i]);
    for (int i = 0; i < RING; i++) rel(g->ring[i].ctx);
    super_dealloc(s, c);
}
static int is_gr(void *o) { return isa_is(o, &OS_nw_connection_group_c); }
static void *gq(id g) { return GR(g)->queue ? GR(g)->queue : dispatch_get_main_queue(); }
id nw_connection_group_create(void *desc, void *params) {
    if (!is_gd(desc) || !params) return 0;
    id g = xnew(&OS_nw_connection_group_c, sizeof(NWGroup_t));
    GR(g)->desc = retain((id)desc); GR(g)->params = nw_parameters_copy(params); GR(g)->fd = -1;
    return g;
}
id nw_connection_group_copy_descriptor(void *g) { return is_gr(g) ? retain(GR(g)->desc) : 0; }
id nw_connection_group_copy_parameters(void *g) { return is_gr(g) ? retain(GR(g)->params) : 0; }
void nw_connection_group_set_queue(void *g, void *q) {
    if (!is_gr(g)) return;
    if (q) dispatch_retain(q);
    if (GR(g)->queue) dispatch_release(GR(g)->queue);
    GR(g)->queue = q;
}
void nw_connection_group_set_state_changed_handler(void *g, void *b) { if (!is_gr(g)) return; brel(GR(g)->state_h); GR(g)->state_h = bcopy_(b); }
void nw_connection_group_set_receive_handler(void *g, u32 max, u8 reject, void *b) {
    if (!is_gr(g)) return;
    brel(GR(g)->recv_h); GR(g)->recv_h = bcopy_(b); GR(g)->max_msg = max; GR(g)->reject_big = reject;
}
/* conexões novas de entrada só existem em grupos multiplexados (fluxos QUIC); o bloco fica guardado */
void nw_connection_group_set_new_connection_handler(void *g, void *b) { if (!is_gr(g)) return; brel(GR(g)->newconn_h); GR(g)->newconn_h = bcopy_(b); }

typedef struct { id g; int state; id err; void *data; id ctx; int complete; void *blk; int kind; } gev_t;
enum { GE_STATE, GE_RECV, GE_SENT };
static void gev_run(void *x) {
    gev_t *e = x;
    NWGroup_t *g = GR(e->g);
    if (e->kind == GE_STATE) { if (g->state_h) ((void (*)(void *, int, id))BLK(g->state_h)->invoke)(g->state_h, e->state, e->err); }
    else if (e->kind == GE_RECV) { if (g->recv_h && !g->cancel) ((void (*)(void *, void *, id, u8))BLK(g->recv_h)->invoke)(g->recv_h, e->data, e->ctx, (u8)e->complete); }
    else if (e->blk) ((void (*)(void *, id))BLK(e->blk)->invoke)(e->blk, e->err);
    if (e->data) dispatch_release(e->data);
    brel(e->blk); rel(e->err); rel(e->ctx); rel(e->g); free(e);
}
static void gstate(id g, int st, id err) {
    if (GR(g)->state == st || GR(g)->state == GS_CANCELLED) { rel(err); return; }
    GR(g)->state = st;
    gev_t *e = calloc(1, sizeof *e); e->g = retain(g); e->state = st; e->err = err; e->kind = GE_STATE;
    dispatch_async_f(gq(g), e, gev_run);
}
static void gsent(id g, void *blk, id err) {
    if (!blk) { rel(err); return; }
    gev_t *e = calloc(1, sizeof *e); e->g = retain(g); e->blk = bcopy_(blk); e->err = err; e->kind = GE_SENT;
    dispatch_async_f(gq(g), e, gev_run);
}
/* entra no grupo: IP_ADD_MEMBERSHIP (12) ou IP_ADD_SOURCE_MEMBERSHIP (70) em IPv4, IPV6_JOIN_GROUP (12) em IPv6 */
static int join_group(int fd, const u8 *sa, const u8 *src) {
    if (sa[1] == 2) {
        if (src && src[1] == 2) {
            u8 m[12]; memcpy(m, sa + 4, 4); memcpy(m + 4, src + 4, 4); memset(m + 8, 0, 4);
            return setsockopt(fd, 0, 70, m, sizeof m);
        }
        u8 m[8]; memcpy(m, sa + 4, 4); memset(m + 4, 0, 4);
        return setsockopt(fd, 0, 12, m, sizeof m);
    }
    u8 m[20]; memcpy(m, sa + 8, 16); memset(m + 16, 0, 4);
    return setsockopt(fd, 41, 12, m, sizeof m);
}
static void *group_thread(void *arg) {
    id g = arg;
    NWGroup_t *G = GR(g);
    NWGroupD_t *D = GD(G->desc);
    int err = 0;
    const u8 *gsa = D->neps ? nw_endpoint_get_address(D->eps[0]) : 0;
    if (D->kind == GD_MULTIPLEX) err = 43;                          /* EPROTONOSUPPORT: falta o transporte QUIC */
    else if (!gsa) err = 22;                                       /* EINVAL */
    if (!err) {
        u8 any[28];
        memset(any, 0, sizeof any);
        any[0] = gsa[1] == 2 ? 16 : 28; any[1] = gsa[1]; any[2] = gsa[2]; any[3] = gsa[3];
        /* unicast desligado com um grupo só: o socket liga no próprio endereço do grupo, e o kernel só entrega o que
         * foi mandado para ele */
        if (D->no_unicast && D->neps == 1) memcpy(any, gsa, any[0]);
        G->fd = socket(gsa[1], 2, 17);
        int one = 1;
        if (G->fd < 0) err = *__error() ? *__error() : 47;
        else {
            setsockopt(G->fd, 0xffff, 4, &one, sizeof one);         /* SO_REUSEADDR */
            setsockopt(G->fd, 0xffff, 0x200, &one, sizeof one);     /* SO_REUSEPORT: outros ouvintes do mesmo grupo */
            if (bind(G->fd, any, any[0])) err = *__error() ? *__error() : 48;
        }
        const u8 *src = D->source ? nw_endpoint_get_address(D->source) : 0;
        for (int i = 0; !err && i < D->neps; i++) {
            const u8 *a = nw_endpoint_get_address(D->eps[i]);
            if (a && a[1] == gsa[1] && join_group(G->fd, a, src)) err = *__error() ? *__error() : 45;
        }
        if (!err && cx_nw_parameters_multicast_loopback_disabled(G->params)) {
            u8 off = 0; unsigned offi = 0;
            if (gsa[1] == 2) setsockopt(G->fd, 0, 11, &off, 1);    /* IP_MULTICAST_LOOP */
            else setsockopt(G->fd, 41, 11, &offi, sizeof offi);   /* IPV6_MULTICAST_LOOP */
        }
        if (!err) { int fl = fcntl(G->fd, 3, 0); fcntl(G->fd, 4, fl | 4); }
    }
    if (err) {
        if (G->fd >= 0) { close(G->fd); G->fd = -1; }
        gstate(g, G->cancel ? GS_CANCELLED : GS_FAILED, cx_nw_error_new(ED_POSIX, err));
        rel(g);
        return 0;
    }
    gstate(g, GS_READY, 0);
    u8 *buf = malloc(65536);
    while (!G->cancel && buf) {
        pfd_t pf = {G->fd, 1, 0};
        if (poll(&pf, 1, 100) <= 0) continue;
        u8 peer[28]; unsigned pl = sizeof peer;
        long k = recvfrom(G->fd, buf, 65536, 0, peer, &pl);
        if (k < 0) continue;
        size_t n = (size_t)k;
        int complete = 1;
        if (G->max_msg && n > G->max_msg) {
            if (G->reject_big) continue;
            n = G->max_msg; complete = 0;
        }
        id ctx = nw_content_context_create("group");
        LK();
        int slot = G->ring_pos++ % RING;
        id old = G->ring[slot].ctx;
        G->ring[slot].ctx = retain(ctx);
        memset(G->ring[slot].sa, 0, 28); memcpy(G->ring[slot].sa, peer, pl < 28 ? pl : 28);
        G->ring[slot].t = clock_gettime_nsec_np(4);
        ULK();
        rel(old);
        gev_t *e = calloc(1, sizeof *e);
        e->g = retain(g); e->kind = GE_RECV; e->data = dispatch_data_create(buf, n, 0, 0); e->ctx = ctx; e->complete = complete;
        dispatch_async_f(gq(g), e, gev_run);
    }
    free(buf);
    close(G->fd); G->fd = -1;
    gstate(g, GS_CANCELLED, 0);
    rel(g);
    return 0;
}
void nw_connection_group_start(void *g) {
    if (!is_gr(g) || GR(g)->started) return;
    GR(g)->started = 1;
    gstate((id)g, GS_WAITING, 0);
    retain((id)g);
    unsigned long t;
    if (!pthread_create(&t, 0, group_thread, g)) pthread_detach(t);
    else { gstate((id)g, GS_FAILED, cx_nw_error_new(ED_POSIX, 35)); rel((id)g); }
}
void nw_connection_group_cancel(void *g) {
    if (!is_gr(g)) return;
    GR(g)->cancel = 1;
    for (int i = 0; i < GR(g)->nextr; i++) nw_connection_cancel(GR(g)->extracted[i]);
    if (!GR(g)->started) { GR(g)->started = 1; gstate((id)g, GS_CANCELLED, 0); }
}
static int ring_find(NWGroup_t *G, void *ctx, u8 *sa, u64 *t) {
    int ok = 0;
    LK();
    for (int i = 0; ctx && i < RING; i++) if ((void *)G->ring[i].ctx == ctx) { memcpy(sa, G->ring[i].sa, 28); if (t) *t = G->ring[i].t; ok = 1; break; }
    ULK();
    return ok;
}
id nw_connection_group_copy_remote_endpoint_for_message(void *g, void *ctx) {
    u8 sa[28];
    return is_gr(g) && ring_find(GR(g), ctx, sa, 0) ? nw_endpoint_create_address(sa) : 0;
}
id nw_connection_group_copy_local_endpoint_for_message(void *g, void *ctx) {
    u8 sa[28], loc[28]; unsigned l = sizeof loc;
    if (!is_gr(g) || !ring_find(GR(g), ctx, sa, 0) || GR(g)->fd < 0) return 0;
    memset(loc, 0, sizeof loc);
    if (getsockname(GR(g)->fd, loc, &l)) return 0;
    return nw_endpoint_create_address(loc);
}
id nw_connection_group_copy_path_for_message(void *g, void *ctx) {
    u8 sa[28];
    return is_gr(g) && ring_find(GR(g), ctx, sa, 0) ? cx_nw_path_now() : 0;
}
id nw_connection_group_copy_protocol_metadata(void *g, void *def) {
    if (!is_gr(g) || !def) return 0;
    id ip = nw_protocol_copy_ip_definition(), udp = nw_protocol_copy_udp_definition();
    id m = nw_protocol_definition_is_equal(def, ip) ? nw_ip_create_metadata() : nw_protocol_definition_is_equal(def, udp) ? nw_udp_create_metadata() : 0;
    rel(ip); rel(udp);
    return m;
}
id nw_connection_group_copy_protocol_metadata_for_message(void *g, void *ctx, void *def) {
    u8 sa[28]; u64 t = 0;
    if (!is_gr(g) || !ring_find(GR(g), ctx, sa, &t)) return 0;
    id m = nw_connection_group_copy_protocol_metadata(g, def);
    if (m) cx_nw_ip_metadata_set_receive_time(m, t);
    return m;
}
static void group_sendto(id g, const u8 *sa, void *content, void *done) {
    NWGroup_t *G = GR(g);
    if (G->state != GS_READY || G->fd < 0) { gsent(g, done, cx_nw_error_new(ED_POSIX, 57)); return; }   /* ENOTCONN */
    if (!sa) { gsent(g, done, cx_nw_error_new(ED_POSIX, 22)); return; }
    const void *p = ""; size_t n = 0;
    void *map = content ? dispatch_data_create_map(content, &p, &n) : 0;
    long k = sendto(G->fd, p, n, 0, sa, sa[1] == 2 ? 16 : 28);
    int e = k < 0 ? (*__error() ? *__error() : 5) : 0;
    if (map) dispatch_release(map);
    gsent(g, done, e ? cx_nw_error_new(ED_POSIX, e) : 0);
}
/* endpoint NULL: manda para o grupo (o primeiro endereço do descritor) */
void nw_connection_group_send_message(void *g, void *content, void *ep, void *ctx, void *done) {
    (void)ctx;
    if (!is_gr(g)) return;
    const u8 *sa = ep ? nw_endpoint_get_address(ep) : GD(GR(g)->desc)->neps ? nw_endpoint_get_address(GD(GR(g)->desc)->eps[0]) : 0;
    group_sendto((id)g, sa, content, done);
}
void nw_connection_group_reply(void *g, void *inbound, void *outbound, void *content) {
    (void)outbound;
    u8 sa[28];
    if (!is_gr(g) || !ring_find(GR(g), inbound, sa, 0)) return;
    group_sendto((id)g, sa, content, 0);
}
static id extract_to(void *g, id ep) {
    if (!ep) return 0;
    id c = nw_connection_create(ep, GR(g)->params);
    if (!c) return 0;
    LK();
    if (GR(g)->nextr < 8) GR(g)->extracted[GR(g)->nextr++] = retain(c);
    ULK();
    return c;
}
/* conexão separada para um remetente (um socket UDP próprio, com os parâmetros do grupo) */
id nw_connection_group_extract_connection_for_message(void *g, void *ctx) {
    if (!is_gr(g)) return 0;
    id ep = nw_connection_group_copy_remote_endpoint_for_message(g, ctx);
    id c = extract_to(g, ep);
    rel(ep);
    return c;
}
id nw_connection_group_extract_connection(void *g, void *ep, void *opts) {
    (void)opts;
    return is_gr(g) && ep ? extract_to(g, (id)ep) : 0;
}
/* devolve ao grupo uma conexão extraída: ela é cancelada e o tráfego volta pelo socket do grupo */
u8 nw_connection_group_reinsert_extracted_connection(void *g, void *c) {
    if (!is_gr(g) || !c) return 0;
    int found = 0;
    LK();
    for (int i = 0; i < GR(g)->nextr; i++)
        if ((void *)GR(g)->extracted[i] == c) { GR(g)->extracted[i] = GR(g)->extracted[--GR(g)->nextr]; found = 1; break; }
    ULK();
    if (!found) return 0;
    nw_connection_cancel(c);
    rel((id)c);
    return 1;
}

/* ---------------------------------------------------------------- canal Ethernet */
enum { EC_INVALID, EC_WAITING, EC_PREPARING, EC_READY, EC_FAILED, EC_CANCELLED };
typedef struct { cx_class_t *isa; u16 ether_type; id iface, params; void *queue, *state_h, *recv_h; int state, started; } NWEth_t;
#define EC(o) ((NWEth_t *)(o))
static void ec_dealloc(id s, SEL c) {
    rel(EC(s)->iface); rel(EC(s)->params); brel(EC(s)->state_h); brel(EC(s)->recv_h);
    if (EC(s)->queue) dispatch_release(EC(s)->queue);
    super_dealloc(s, c);
}
static int is_ec(void *o) { return isa_is(o, &OS_nw_ethernet_channel_c); }
id nw_ethernet_channel_create_with_parameters(u16 type, void *iface, void *params) {
    if (!iface) return 0;
    id e = xnew(&OS_nw_ethernet_channel_c, sizeof(NWEth_t));
    EC(e)->ether_type = type; EC(e)->iface = retain((id)iface); EC(e)->params = params ? nw_parameters_copy(params) : 0;
    return e;
}
id nw_ethernet_channel_create(u16 type, void *iface) { return nw_ethernet_channel_create_with_parameters(type, iface, 0); }
void nw_ethernet_channel_set_queue(void *e, void *q) {
    if (!is_ec(e)) return;
    if (q) dispatch_retain(q);
    if (EC(e)->queue) dispatch_release(EC(e)->queue);
    EC(e)->queue = q;
}
void nw_ethernet_channel_set_state_changed_handler(void *e, void *b) { if (!is_ec(e)) return; brel(EC(e)->state_h); EC(e)->state_h = bcopy_(b); }
void nw_ethernet_channel_set_receive_handler(void *e, void *b) { if (!is_ec(e)) return; brel(EC(e)->recv_h); EC(e)->recv_h = bcopy_(b); }
/* carga útil de um quadro Ethernet II sem VLAN */
u32 nw_ethernet_channel_get_maximum_payload_size(void *e) { return is_ec(e) ? 1500 : 0; }
typedef struct { id e; int state; id err; void *blk; } eev_t;
static void eev_run(void *x) {
    eev_t *v = x;
    if (v->blk) ((void (*)(void *, id))BLK(v->blk)->invoke)(v->blk, v->err);
    else if (EC(v->e)->state_h) ((void (*)(void *, int, id))BLK(EC(v->e)->state_h)->invoke)(EC(v->e)->state_h, v->state, v->err);
    brel(v->blk); rel(v->err); rel(v->e); free(v);
}
static void *eq(id e) { return EC(e)->queue ? EC(e)->queue : dispatch_get_main_queue(); }
static void estate(id e, int st, id err) {
    if (EC(e)->state == st || EC(e)->state == EC_CANCELLED) { rel(err); return; }
    EC(e)->state = st;
    eev_t *v = calloc(1, sizeof *v); v->e = retain(e); v->state = st; v->err = err;
    dispatch_async_f(eq(e), v, eev_run);
}
/* o kernel do mOS não dá a um processo um canal no enlace: preparando e depois falha com ENOTSUP */
void nw_ethernet_channel_start(void *e) {
    if (!is_ec(e) || EC(e)->started) return;
    EC(e)->started = 1;
    estate((id)e, EC_PREPARING, 0);
    estate((id)e, EC_FAILED, cx_nw_error_new(ED_POSIX, 45));
}
void nw_ethernet_channel_cancel(void *e) { if (is_ec(e)) { EC(e)->started = 1; estate((id)e, EC_CANCELLED, 0); } }
void nw_ethernet_channel_send(void *e, void *content, u16 vlan, const u8 *remote, void *done) {
    (void)content; (void)vlan; (void)remote;
    if (!is_ec(e) || !done) return;
    eev_t *v = calloc(1, sizeof *v); v->e = retain((id)e); v->blk = bcopy_(done); v->err = cx_nw_error_new(ED_POSIX, 57);   /* ENOTCONN */
    dispatch_async_f(eq((id)e), v, eev_run);
}

/* ---------------------------------------------------------------- registro das classes */
static id tx_desc(id s, SEL c) {
    (void)c;
    char b[96];
    snprintf(b, sizeof b, "<nw_txt_record %s, %lu bytes>", TX(s)->dict ? "dictionary" : "buffer", (unsigned long)TX(s)->n);
    return cx_str(b);
}
void cx_nw_ext_init(void) {
    if (g_ready) return;
    LK();
    if (!g_ready) {
#define D(N, T) cx_define_class(&N##_c, &N##_m, #N, &OS_nw_object_c, (u32)(sizeof(T) - 8))
        D(OS_nw_txt_record, NWTxt_t); D(OS_nw_advertise_descriptor, NWAdv_t); D(OS_nw_browse_descriptor, NWBrowseD_t);
        D(OS_nw_browse_result, NWBrowseR_t); D(OS_nw_privacy_context, NWPriv_t); D(OS_nw_proxy_config, NWProxy_t);
        D(OS_nw_relay_hop, NWHop_t); D(OS_nw_resolver_config, NWResolver_t); D(OS_nw_group_descriptor, NWGroupD_t);
        D(OS_nw_connection_group, NWGroup_t); D(OS_nw_ethernet_channel, NWEth_t);
#undef D
        cx_add_method(&OS_nw_txt_record_c, "dealloc", (void *)tx_dealloc); cx_add_method(&OS_nw_txt_record_c, "description", (void *)tx_desc);
        cx_add_method(&OS_nw_advertise_descriptor_c, "dealloc", (void *)ad_dealloc);
        cx_add_method(&OS_nw_browse_descriptor_c, "dealloc", (void *)bd_dealloc);
        cx_add_method(&OS_nw_browse_result_c, "dealloc", (void *)br_dealloc);
        cx_add_method(&OS_nw_privacy_context_c, "dealloc", (void *)pv_dealloc);
        cx_add_method(&OS_nw_proxy_config_c, "dealloc", (void *)px_dealloc);
        cx_add_method(&OS_nw_relay_hop_c, "dealloc", (void *)hp_dealloc);
        cx_add_method(&OS_nw_resolver_config_c, "dealloc", (void *)rc_dealloc);
        cx_add_method(&OS_nw_group_descriptor_c, "dealloc", (void *)gd_dealloc);
        cx_add_method(&OS_nw_connection_group_c, "dealloc", (void *)gr_dealloc);
        cx_add_method(&OS_nw_ethernet_channel_c, "dealloc", (void *)ec_dealloc);
        __sync_synchronize();
        g_ready = 1;
    }
    ULK();
    if (!_nw_privacy_context_default_context) {
        id p = nw_privacy_context_create("default");
        if (!__sync_bool_compare_and_swap(&_nw_privacy_context_default_context, (id)0, p)) rel(p);
    }
}
