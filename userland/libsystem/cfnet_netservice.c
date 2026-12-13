/*
 * mOS libSystem — CFNetServices (CFNetServices.h): CFNetService, CFNetServiceBrowser e CFNetServiceMonitor, os
 * registros TXT (CFNetServiceCreateTXTDataWithDictionary / CreateDictionaryWithTXTData, no formato do DNS-SD:
 * cadeias "chave=valor" com um byte de tamanho na frente) e CFStreamCreatePairWithSocketToNetService.
 *
 * O objeto guarda domínio, tipo, nome, porta, TXT, host de destino e endereços, cliente (callback + contexto com
 * retain/release) e os run loops agendados, como no macOS. O que precisa do mDNSResponder (publicar, resolver,
 * procurar serviços e domínios, monitorar o TXT) não roda no mOS: o DNS-SD do libSystem responde
 * kDNSServiceErr_ServiceNotRunning (bunsys.c, services_corpus.c). Então essas chamadas devolvem FALSE com o
 * CFStreamError {kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown}, que é o que o CFNetwork devolve
 * quando o daemon não responde, e o NSNetService de foundation_more.c dá o mesmo código (-72000). Um serviço
 * criado com porta e nome continua usável como descrição (getters, TXT, cópia).
 *
 * CFStreamCreatePairWithSocketToNetService conecta ao host de destino (resolvido) ou, sem resolução, ao nome
 * "<nome>.<tipo><domínio>" pelo resolvedor comum: sem mDNS esse nome .local não resolve e o open do stream
 * falha com o erro do getaddrinfo, como num Mac sem o serviço anunciado.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void cx_object_free(id o);
id objc_autorelease(id o);
id CFDataCreate(void *alloc, const u8 *bytes, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
void CFStreamCreatePairWithSocketToHost(void *alloc, id host, unsigned port, id *rd, id *wr);
extern const int kCFStreamErrorDomainNetServices;

typedef struct { long domain; int error; } cf_serr;
typedef struct {
    long version; void *info;
    const void *(*retain)(const void *); void (*release)(const void *);
    id (*copyDescription)(const void *);
} ns_ctx_t;
enum { kCFNetServicesErrorUnknown = -72000, kCFNetServicesErrorBadArgument = -72004, kCFNetServicesErrorInvalid = -72006 };
#define MAX_RL 8

typedef struct {
    void *cb;
    void *info;
    void (*info_release)(const void *);
    void *rl[MAX_RL];
    id mode[MAX_RL];
    int nrl;
    int valid;
} client_t;

typedef struct { cx_class_t *isa; id domain, type, name, txt, target, addrs; int port; int busy; client_t c; } nsvc_t;
typedef struct { cx_class_t *isa; client_t c; int searching; } nsbrowser_t;
typedef struct { cx_class_t *isa; id service; client_t c; int running; } nsmonitor_t;

static cx_class_t svc_c, svc_m, br_c, br_m, mon_c, mon_m;
static id cls(const char *n) { return (id)cx_class_named(n); }
static void store(id *slot, id v) { id o = *slot; *slot = v ? objc_retain(v) : 0; if (o) objc_release(o); }
static void set_err(cf_serr *e, long domain, int code) { if (e) { e->domain = domain; e->error = code; } }
static void no_err(cf_serr *e) { set_err(e, 0, 0); }

static void client_clear(client_t *c) {
    if (c->info_release && c->info) c->info_release(c->info);
    c->cb = 0; c->info = 0; c->info_release = 0;
}
static void client_set(client_t *c, void *cb, const ns_ctx_t *ctx) {
    client_clear(c);
    if (!cb) return;
    c->cb = cb;
    if (ctx) {
        c->info = ctx->retain ? (void *)ctx->retain(ctx->info) : ctx->info;
        c->info_release = ctx->release;
    }
}
static void client_free(client_t *c) {
    client_clear(c);
    for (int i = 0; i < c->nrl; i++) if (c->mode[i]) objc_release(c->mode[i]);
    c->nrl = 0;
}
static void sched(client_t *c, void *rl, id mode) {
    if (!rl || !mode) return;
    for (int i = 0; i < c->nrl; i++) if (c->rl[i] == rl && MSG(BOOL, c->mode[i], "isEqual:", mode)) return;
    if (c->nrl == MAX_RL) return;
    c->rl[c->nrl] = rl; c->mode[c->nrl] = MSG0(id, mode, "copy"); c->nrl++;
}
static void unsched(client_t *c, void *rl, id mode) {
    for (int i = 0; i < c->nrl; i++)
        if (c->rl[i] == rl && (!mode || MSG(BOOL, c->mode[i], "isEqual:", mode))) {
            if (c->mode[i]) objc_release(c->mode[i]);
            c->nrl--;
            c->rl[i] = c->rl[c->nrl]; c->mode[i] = c->mode[c->nrl];
            return;
        }
}

/* ---------------------------------------------------------------- classes */
static void svc_dealloc(id s, SEL c) {
    (void)c;
    nsvc_t *v = (nsvc_t *)s;
    store(&v->domain, 0); store(&v->type, 0); store(&v->name, 0); store(&v->txt, 0); store(&v->target, 0); store(&v->addrs, 0);
    client_free(&v->c);
    cx_object_free(s);
}
static void br_dealloc(id s, SEL c) { (void)c; client_free(&((nsbrowser_t *)s)->c); cx_object_free(s); }
static void mon_dealloc(id s, SEL c) { (void)c; nsmonitor_t *m = (nsmonitor_t *)s; store(&m->service, 0); client_free(&m->c); cx_object_free(s); }
static u64 svc_tid(id s, SEL c) { (void)s; (void)c; return 0x3E0; }
static u64 br_tid(id s, SEL c) { (void)s; (void)c; return 0x3E1; }
static u64 mon_tid(id s, SEL c) { (void)s; (void)c; return 0x3E2; }
static id svc_desc(id s, SEL c) {
    (void)c;
    nsvc_t *v = (nsvc_t *)s;
    char b[512];
    snprintf(b, sizeof b, "<CFNetService %p>{domain = %s, type = %s, name = %s, port = %d}", (void *)s,
             v->domain ? cx_cstr(v->domain) : "", v->type ? cx_cstr(v->type) : "", v->name ? cx_cstr(v->name) : "", v->port);
    return objc_autorelease(cx_str(b));
}
static void ensure(void) {
    static volatile int st;
    if (st == 2) return;
    if (!__sync_bool_compare_and_swap(&st, 0, 1)) { while (st != 2) { } return; }
    cx_class_t *ob = cx_class_named("NSObject");
    cx_define_class(&svc_c, &svc_m, "__NSCFNetService", ob, (u32)(sizeof(nsvc_t) - 8));
    cx_add_method(&svc_c, "dealloc", (void *)svc_dealloc);
    cx_add_method(&svc_c, "_cfTypeID", (void *)svc_tid);
    cx_add_method(&svc_c, "description", (void *)svc_desc);
    cx_define_class(&br_c, &br_m, "__NSCFNetServiceBrowser", ob, (u32)(sizeof(nsbrowser_t) - 8));
    cx_add_method(&br_c, "dealloc", (void *)br_dealloc);
    cx_add_method(&br_c, "_cfTypeID", (void *)br_tid);
    cx_define_class(&mon_c, &mon_m, "__NSCFNetServiceMonitor", ob, (u32)(sizeof(nsmonitor_t) - 8));
    cx_add_method(&mon_c, "dealloc", (void *)mon_dealloc);
    cx_add_method(&mon_c, "_cfTypeID", (void *)mon_tid);
    st = 2;
}
static nsvc_t *SVC(id o) { return o && svc_c.isa && object_getClass(o) == &svc_c ? (nsvc_t *)o : 0; }
static nsbrowser_t *BR(id o) { return o && br_c.isa && object_getClass(o) == &br_c ? (nsbrowser_t *)o : 0; }
static nsmonitor_t *MON(id o) { return o && mon_c.isa && object_getClass(o) == &mon_c ? (nsmonitor_t *)o : 0; }

u64 CFNetServiceGetTypeID(void) { return 0x3E0; }
u64 CFNetServiceBrowserGetTypeID(void) { return 0x3E1; }
u64 CFNetServiceMonitorGetTypeID(void) { return 0x3E2; }

/* ---------------------------------------------------------------- CFNetService */
id CFNetServiceCreate(void *alloc, id domain, id type, id name, int port) {
    (void)alloc;
    if (!domain || !type || !name) return 0;
    ensure();
    nsvc_t *v = (nsvc_t *)cx_alloc_instance(&svc_c);
    v->domain = MSG0(id, domain, "copy"); v->type = MSG0(id, type, "copy"); v->name = MSG0(id, name, "copy");
    v->port = port;
    v->c.valid = 1;
    return (id)v;
}
id CFNetServiceCreateCopy(void *alloc, id service) {
    nsvc_t *s = SVC(service);
    if (!s) return 0;
    nsvc_t *v = (nsvc_t *)CFNetServiceCreate(alloc, s->domain, s->type, s->name, s->port);
    if (!v) return 0;
    store(&v->txt, s->txt); store(&v->target, s->target); store(&v->addrs, s->addrs);
    return (id)v;
}
id CFNetServiceGetDomain(id s) { nsvc_t *v = SVC(s); return v ? v->domain : 0; }
id CFNetServiceGetType(id s) { nsvc_t *v = SVC(s); return v ? v->type : 0; }
id CFNetServiceGetName(id s) { nsvc_t *v = SVC(s); return v ? v->name : 0; }
int CFNetServiceGetPortNumber(id s) { nsvc_t *v = SVC(s); return v ? v->port : -1; }
/* só existem depois de resolver (CFNetServiceResolveWithTimeout) */
id CFNetServiceGetTargetHost(id s) { nsvc_t *v = SVC(s); return v ? v->target : 0; }
id CFNetServiceGetAddressing(id s) { nsvc_t *v = SVC(s); return v ? v->addrs : 0; }
id CFNetServiceGetTXTData(id s) { nsvc_t *v = SVC(s); return v ? v->txt : 0; }
/* o TXT de um serviço registrado seria atualizado no mDNSResponder; aqui fica no objeto (vale para o registro) */
BOOL CFNetServiceSetTXTData(id s, id txt) {
    nsvc_t *v = SVC(s);
    if (!v) return NO;
    id c = txt ? MSG0(id, txt, "copy") : 0;
    store(&v->txt, c);
    if (c) objc_release(c);
    return YES;
}
/* protocolo antigo (10.2/10.3): o texto "chave=valor" do registro TXT de um item só */
id CFNetServiceGetProtocolSpecificInformation(id s) {
    nsvc_t *v = SVC(s);
    if (!v || !v->txt) return 0;
    long n = CFDataGetLength(v->txt);
    const u8 *p = CFDataGetBytePtr(v->txt);
    if (n < 1 || p[0] + 1 > n) return 0;
    return objc_autorelease(cx_str_n((const char *)p + 1, p[0]));   /* Get: sem posse */
}
void CFNetServiceSetProtocolSpecificInformation(id s, id info) {
    nsvc_t *v = SVC(s);
    if (!v) return;
    if (!info) { store(&v->txt, 0); return; }
    const char *t = cx_cstr(info);
    size_t n = t ? strlen(t) : 0;
    if (n > 255) n = 255;
    u8 b[256];
    b[0] = (u8)n;
    memcpy(b + 1, t, n);
    id d = CFDataCreate(0, b, (long)n + 1);
    store(&v->txt, d);
    if (d) objc_release(d);
}
BOOL CFNetServiceSetClient(id s, void *cb, ns_ctx_t *ctx) {
    nsvc_t *v = SVC(s);
    if (!v) return NO;
    client_set(&v->c, cb, ctx);
    return YES;
}
void CFNetServiceScheduleWithRunLoop(id s, void *rl, id mode) { nsvc_t *v = SVC(s); if (v) sched(&v->c, rl, mode); }
void CFNetServiceUnscheduleFromRunLoop(id s, void *rl, id mode) { nsvc_t *v = SVC(s); if (v) unsched(&v->c, rl, mode); }
/* sem mDNSResponder: nem publicar nem resolver (comentário no topo) */
BOOL CFNetServiceRegisterWithOptions(id s, u64 options, cf_serr *err) {
    (void)options;
    if (!SVC(s)) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorInvalid); return NO; }
    set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown);
    return NO;
}
BOOL CFNetServiceRegister(id s, cf_serr *err) { return CFNetServiceRegisterWithOptions(s, 0, err); }
BOOL CFNetServiceResolveWithTimeout(id s, double timeout, cf_serr *err) {
    (void)timeout;
    if (!SVC(s)) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorInvalid); return NO; }
    set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown);
    return NO;
}
BOOL CFNetServiceResolve(id s, cf_serr *err) { return CFNetServiceResolveWithTimeout(s, 0, err); }
/* cancela o registro/resolução em andamento (aqui nunca chegam a começar) e solta o cliente da operação */
void CFNetServiceCancel(id s) { nsvc_t *v = SVC(s); if (v) v->busy = 0; }

/* ---------------------------------------------------------------- TXT */
static id utf8_data(id v) {
    if (!v) return 0;
    if (cx_is_str(v)) { const char *t = cx_cstr(v); return CFDataCreate(0, (const u8 *)t, (long)strlen(t)); }
    if (MSG(BOOL, v, "isKindOfClass:", cls("NSData"))) return objc_retain(v);
    return 0;
}
id CFNetServiceCreateTXTDataWithDictionary(void *alloc, id dict) {
    (void)alloc;
    if (!dict) return 0;
    id keys = MSG0(id, dict, "allKeys");
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    u8 *out = 0;
    u64 len = 0, cap = 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        if (!k || !cx_is_str(k)) { free(out); return 0; }
        const char *ks = cx_cstr(k);
        size_t kl = strlen(ks);
        if (!kl || strchr(ks, '=')) { free(out); return 0; }   /* chave vazia ou com '=' não é válida no DNS-SD */
        id val = MSG(id, dict, "objectForKey:", k);
        int null_val = val && MSG(BOOL, val, "isKindOfClass:", cls("NSNull"));
        id d = null_val ? 0 : utf8_data(val);
        if (val && !null_val && !d) { free(out); return 0; }
        long vl = d ? CFDataGetLength(d) : 0;
        u64 item = kl + (null_val ? 0 : 1 + (u64)vl);
        if (item > 255) { if (d) objc_release(d); free(out); return 0; }
        if (len + item + 1 > cap) { cap = (len + item + 1) * 2 + 64; out = realloc(out, cap); }
        out[len++] = (u8)item;
        memcpy(out + len, ks, kl); len += kl;
        if (!null_val) {
            out[len++] = '=';
            if (vl) { memcpy(out + len, CFDataGetBytePtr(d), (size_t)vl); len += (u64)vl; }
        }
        if (d) objc_release(d);
    }
    if (!len) { u8 z = 0; free(out); return CFDataCreate(0, &z, 1); }   /* TXT vazio = um byte zero (RFC 6763 6.1) */
    id r = CFDataCreate(0, out, (long)len);
    free(out);
    return r;
}
id CFNetServiceCreateDictionaryWithTXTData(void *alloc, id txt) {
    (void)alloc;
    if (!txt) return 0;
    const u8 *p = CFDataGetBytePtr(txt);
    long n = CFDataGetLength(txt);
    id d = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    for (long i = 0; i < n;) {
        u8 l = p[i++];
        if (i + l > n) { objc_release(d); return 0; }
        if (l) {
            const u8 *e = memchr(p + i, '=', l);
            long kl = e ? (long)(e - (p + i)) : l;
            if (kl > 0) {
                id k = cx_str_n((const char *)p + i, (u64)kl);
                /* a primeira ocorrência de uma chave vale (RFC 6763 6.4) */
                if (k && !MSG(id, d, "objectForKey:", k)) {
                    id v = e ? CFDataCreate(0, e + 1, l - kl - 1) : MSG0(id, cls("NSNull"), "null");
                    if (v) MSG(void, d, "setObject:forKey:", v, k);
                    if (v && e) objc_release(v);
                }
                if (k) objc_release(k);
            }
        }
        i += l;
    }
    return d;
}

/* ---------------------------------------------------------------- CFNetServiceBrowser */
id CFNetServiceBrowserCreate(void *alloc, void *cb, ns_ctx_t *ctx) {
    (void)alloc;
    if (!cb) return 0;
    ensure();
    nsbrowser_t *b = (nsbrowser_t *)cx_alloc_instance(&br_c);
    b->c.valid = 1;
    client_set(&b->c, cb, ctx);
    return (id)b;
}
void CFNetServiceBrowserInvalidate(id o) { nsbrowser_t *b = BR(o); if (b) { b->searching = 0; b->c.valid = 0; client_clear(&b->c); } }
BOOL CFNetServiceBrowserSearchForDomains(id o, BOOL registrationDomains, cf_serr *err) {
    (void)registrationDomains;
    nsbrowser_t *b = BR(o);
    if (!b || !b->c.valid) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorInvalid); return NO; }
    set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown);
    return NO;
}
BOOL CFNetServiceBrowserSearchForServices(id o, id domain, id type, cf_serr *err) {
    nsbrowser_t *b = BR(o);
    if (!b || !b->c.valid) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorInvalid); return NO; }
    if (!domain || !type) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorBadArgument); return NO; }
    set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown);
    return NO;
}
void CFNetServiceBrowserStopSearch(id o, cf_serr *err) { nsbrowser_t *b = BR(o); if (b) b->searching = 0; no_err(err); }
void CFNetServiceBrowserScheduleWithRunLoop(id o, void *rl, id mode) { nsbrowser_t *b = BR(o); if (b) sched(&b->c, rl, mode); }
void CFNetServiceBrowserUnscheduleFromRunLoop(id o, void *rl, id mode) { nsbrowser_t *b = BR(o); if (b) unsched(&b->c, rl, mode); }

/* ---------------------------------------------------------------- CFNetServiceMonitor */
id CFNetServiceMonitorCreate(void *alloc, id service, void *cb, ns_ctx_t *ctx) {
    (void)alloc;
    if (!SVC(service) || !cb) return 0;
    ensure();
    nsmonitor_t *m = (nsmonitor_t *)cx_alloc_instance(&mon_c);
    m->service = objc_retain(service);
    m->c.valid = 1;
    client_set(&m->c, cb, ctx);
    return (id)m;
}
void CFNetServiceMonitorInvalidate(id o) { nsmonitor_t *m = MON(o); if (m) { m->running = 0; m->c.valid = 0; client_clear(&m->c); } }
BOOL CFNetServiceMonitorStart(id o, int recordType, cf_serr *err) {
    nsmonitor_t *m = MON(o);
    if (!m || !m->c.valid) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorInvalid); return NO; }
    if (recordType != 1) { set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorBadArgument); return NO; }   /* só kCFNetServiceMonitorTXT */
    set_err(err, kCFStreamErrorDomainNetServices, kCFNetServicesErrorUnknown);
    return NO;
}
void CFNetServiceMonitorStop(id o, cf_serr *err) { nsmonitor_t *m = MON(o); if (m) m->running = 0; no_err(err); }
void CFNetServiceMonitorScheduleWithRunLoop(id o, void *rl, id mode) { nsmonitor_t *m = MON(o); if (m) sched(&m->c, rl, mode); }
void CFNetServiceMonitorUnscheduleFromRunLoop(id o, void *rl, id mode) { nsmonitor_t *m = MON(o); if (m) unsched(&m->c, rl, mode); }

/* ---------------------------------------------------------------- streams */
void CFStreamCreatePairWithSocketToNetService(void *alloc, id service, id *rd, id *wr) {
    if (rd) *rd = 0;
    if (wr) *wr = 0;
    nsvc_t *v = SVC(service);
    if (!v) return;
    id host = v->target;
    id tmp = 0;
    if (!host) {
        /* "<nome>.<tipo><domínio>", ex.: "Impressora._ipp._tcp.local." */
        char b[1024];
        snprintf(b, sizeof b, "%s.%s%s", cx_cstr(v->name), cx_cstr(v->type), cx_cstr(v->domain));
        host = tmp = cx_str(b);
    }
    CFStreamCreatePairWithSocketToHost(alloc, host, (unsigned)(v->port > 0 ? v->port : 0), rd, wr);
    if (tmp) objc_release(tmp);
}
