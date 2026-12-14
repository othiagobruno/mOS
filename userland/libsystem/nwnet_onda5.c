/*
 * mOS — Network.framework, API C (nw_*), terceira parte: o nw_browser (browser.h) e os apelidos network_retain /
 * network_release (Network.apinotes).
 *
 * O browser busca instâncias de um tipo de serviço DNS-SD (RFC 6763) e entrega cada mudança ao bloco de resultados,
 * na fila do app, como nw_browse_result (descritor e resultado ficam em nwnet_ext.c):
 *   - domínio de área ampla (qualquer um fora de local.): DNS-SD sobre DNS unicast, pelo resolvedor do libSystem
 *     (resolv.c). Consulta PTR "<tipo>.<domínio>", e TXT de cada instância quando o descritor pede o TXT. A consulta
 *     se repete no TTL das respostas (entre 15 s e 1 h) e a diferença sai como resultado adicionado, removido ou com
 *     TXT trocado. Sem servidor que responda, o browser fica em waiting com o erro DNS, e volta a ready quando
 *     responde.
 *   - local. (e o domínio NULL, que no macOS começa pelo local.): é multicast DNS, e o mOS não tem o mDNSResponder.
 *     O browser falha com o erro DNS kDNSServiceErr_ServiceNotRunning (-65563), como o macOS com o daemon parado e
 *     como o DNSServiceBrowse do mOS (dnssd_api.c).
 *   - serviço de aplicativo (nw_browse_descriptor_create_application_service): a descoberta é do DeviceDiscovery,
 *     que o mOS não tem: falha com ENOTSUP.
 * As interfaces do resultado ficam vazias: a resposta unicast não vem de uma interface (interface 0, "qualquer").
 * Rótulo de instância com '.' dentro não tem TXT: o res_query só recebe o nome em texto, separado por pontos.
 * Não rodado na VM nesta onda; conferido com o compilador nos dois alvos.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_main_queue(void);
void dispatch_retain(void *o);
void dispatch_release(void *o);
int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
typedef struct { int fd; short events, revents; } o5_pfd_t;
int poll(o5_pfd_t *, unsigned, int);
int snprintf(char *b, size_t n, const char *fmt, ...);
int res_query(const char *name, int cls, int type, u8 *ans, int anslen);
int dn_expand(const u8 *msg, const u8 *eom, const u8 *src, char *dst, int dstsiz);
extern int h_errno;

/* de nwnet.c / nwnet_ext.c */
void cx_nw_init(void);
void *nw_retain(void *o);
void nw_release(void *o);
id cx_nw_error_new(int dom, int code);
id cx_nw_browse_result_new(id ep, id txt, id *ifs, int nifs);
id nw_parameters_create(void);
id nw_parameters_copy(void *p);
id nw_endpoint_create_bonjour_service(const char *name, const char *type, const char *domain);
id nw_txt_record_create_with_bytes(const u8 *b, size_t n);
u8 nw_txt_record_is_equal(void *a, void *b);
const char *nw_browse_descriptor_get_bonjour_service_type(void *d);
const char *nw_browse_descriptor_get_bonjour_service_domain(void *d);
const char *nw_browse_descriptor_get_application_service_name(void *d);
u8 nw_browse_descriptor_get_include_txt_record(void *d);

/* Network.apinotes lista os dois ao lado de nw_retain / nw_release: os mesmos, com o prefixo antigo */
void *network_retain(void *o) { return nw_retain(o); }
void network_release(void *o) { nw_release(o); }

enum { BS_INVALID, BS_READY, BS_FAILED, BS_CANCELLED, BS_WAITING };     /* nw_browser_state_t */
enum { O5_ED_POSIX = 1, O5_ED_DNS = 2 };                                /* nw_error_domain_t */
#define DNS_ERR_UNKNOWN (-65537)
#define DNS_ERR_NOT_RUNNING (-65563)
#define DNS_ERR_TIMEOUT (-65568)
#define O5_ENOTSUP 45
enum { H_NOT_FOUND = 1, H_TRY_AGAIN = 2, H_NO_RECOVERY = 3, H_NO_DATA = 4 };

typedef struct { void *isa; int flags, reserved; void *invoke; void *desc; } o5_blk_t;
#define BLK(b) ((o5_blk_t *)(b))
static id retain(id o) { return o ? objc_retain(o) : 0; }
static void rel(id o) { if (o) objc_release(o); }
static char *dupc(const char *s) {
    if (!s) return 0;
    size_t n = strlen(s);
    char *d = malloc(n + 1);
    if (d) memcpy(d, s, n + 1);
    return d;
}

/* ---------------------------------------------------------------- objeto */
#define BRW_MAX 64
typedef struct { char name[64]; id res, txt; } brw_item_t;
typedef struct {
    cx_class_t *isa;
    id desc, params;
    void *queue, *state_h, *res_h;
    char *type, *domain;
    int include_txt, started, cancel_req, cancel_done;
    brw_item_t items[BRW_MAX]; int nitems;        /* só o fio da busca mexe */
} NWBrowser_t;
#define BW(o) ((NWBrowser_t *)(o))
cx_class_t OS_nw_browser_c __asm__("OBJC_CLASS_$_OS_nw_browser");
cx_class_t OS_nw_browser_m __asm__("OBJC_METACLASS_$_OS_nw_browser");
extern cx_class_t OS_nw_object_c __asm__("OBJC_CLASS_$_OS_nw_object");
static unsigned g_o5_lock;
static int g_o5_ready;

static void bw_dealloc(id s, SEL c) {
    NWBrowser_t *B = BW(s);
    rel(B->desc); rel(B->params);
    if (B->state_h) _Block_release(B->state_h);
    if (B->res_h) _Block_release(B->res_h);
    if (B->queue) dispatch_release(B->queue);
    for (int i = 0; i < B->nitems; i++) { rel(B->items[i].res); rel(B->items[i].txt); }
    free(B->type); free(B->domain);
    IMP sup = cx_lookup(&OS_nw_object_c, c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static id bw_desc(id s, SEL c) {
    (void)c;
    char b[320];
    if (BW(s)->type) snprintf(b, sizeof b, "<nw_browser %s.%s>", BW(s)->type, BW(s)->domain ? BW(s)->domain : "local.");
    else snprintf(b, sizeof b, "<nw_browser application service>");
    return cx_str(b);
}
static void o5_init(void) {
    if (g_o5_ready) return;
    cx_nw_init();
    os_unfair_lock_lock(&g_o5_lock);
    if (!g_o5_ready) {
        cx_define_class(&OS_nw_browser_c, &OS_nw_browser_m, "OS_nw_browser", &OS_nw_object_c, (u32)(sizeof(NWBrowser_t) - 8));
        cx_add_method(&OS_nw_browser_c, "dealloc", (void *)bw_dealloc);
        cx_add_method(&OS_nw_browser_c, "description", (void *)bw_desc);
        __sync_synchronize();
        g_o5_ready = 1;
    }
    os_unfair_lock_unlock(&g_o5_lock);
}
static int is_bw(void *o) { return o && g_o5_ready && object_getClass((id)o) == &OS_nw_browser_c; }

id nw_browser_create(void *desc, void *params) {
    if (!desc) return 0;
    const char *type = nw_browse_descriptor_get_bonjour_service_type(desc);
    if (!type && !nw_browse_descriptor_get_application_service_name(desc)) return 0;   /* não é descritor de busca */
    o5_init();
    id b = cx_alloc_instance(&OS_nw_browser_c);
    memset((u8 *)b + 8, 0, sizeof(NWBrowser_t) - 8);
    NWBrowser_t *B = BW(b);
    B->desc = retain((id)desc);
    B->params = params ? nw_parameters_copy(params) : nw_parameters_create();   /* NULL: parâmetros vazios */
    B->type = dupc(type);
    B->domain = dupc(nw_browse_descriptor_get_bonjour_service_domain(desc));
    B->include_txt = nw_browse_descriptor_get_include_txt_record(desc);
    return b;
}
id nw_browser_copy_parameters(void *b) { return is_bw(b) ? retain(BW(b)->params) : 0; }
id nw_browser_copy_browse_descriptor(void *b) { return is_bw(b) ? retain(BW(b)->desc) : 0; }
void nw_browser_set_queue(void *b, void *q) {
    if (!is_bw(b)) return;
    if (q) dispatch_retain(q);
    if (BW(b)->queue) dispatch_release(BW(b)->queue);
    BW(b)->queue = q;
}
void nw_browser_set_state_changed_handler(void *b, void *h) {
    if (!is_bw(b) || BW(b)->started) return;          /* só antes do start, como no header */
    if (BW(b)->state_h) _Block_release(BW(b)->state_h);
    BW(b)->state_h = h ? _Block_copy(h) : 0;
}
void nw_browser_set_browse_results_changed_handler(void *b, void *h) {
    if (!is_bw(b) || BW(b)->started) return;
    if (BW(b)->res_h) _Block_release(BW(b)->res_h);
    BW(b)->res_h = h ? _Block_copy(h) : 0;
}
static void *bq(id b) { return BW(b)->queue ? BW(b)->queue : dispatch_get_main_queue(); }

/* ---------------------------------------------------------------- eventos na fila do app */
typedef struct { id old, nw; } bchg_t;
typedef struct { id b; int state; id err; bchg_t *ch; int nch; } bev_t;
static void bev_run(void *x) {
    bev_t *e = x;
    NWBrowser_t *B = BW(e->b);
    if (!B->cancel_done) {
        if (e->state) {
            /* cópia própria: o bloco pode trocar o handler do browser enquanto roda */
            void *h = B->state_h ? _Block_copy(B->state_h) : 0;
            if (h) { ((void (*)(void *, int, id))BLK(h)->invoke)(h, e->state, e->err); _Block_release(h); }
            if (e->state == BS_CANCELLED) {
                /* cancelled é o último evento: os blocos saem, e com eles os ciclos de retenção do app */
                B->cancel_done = 1;
                if (B->state_h) { _Block_release(B->state_h); B->state_h = 0; }
                if (B->res_h) { _Block_release(B->res_h); B->res_h = 0; }
            }
        } else if (B->res_h && !B->cancel_req) {
            void *h = _Block_copy(B->res_h);
            for (int i = 0; i < e->nch; i++)
                ((void (*)(void *, id, id, u8))BLK(h)->invoke)(h, e->ch[i].old, e->ch[i].nw, (u8)(i == e->nch - 1));
            _Block_release(h);
        }
    }
    for (int i = 0; i < e->nch; i++) { rel(e->ch[i].old); rel(e->ch[i].nw); }
    free(e->ch); rel(e->err); rel(e->b); free(e);
}
/* err: +1, passa a ser do evento */
static void post_state(id b, int st, id err) {
    bev_t *e = calloc(1, sizeof *e);
    if (!e) { rel(err); return; }
    e->b = retain(b); e->state = st; e->err = err;
    dispatch_async_f(bq(b), e, bev_run);
}

/* ---------------------------------------------------------------- DNS-SD unicast */
static int lc(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int name_eq_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) if (lc((u8)a[i]) != lc((u8)b[i])) return 0;
    return 1;
}
static int name_eq(const char *a, const char *b) {       /* sem caixa, ponto final opcional */
    size_t na = strlen(a), nb = strlen(b);
    if (na && a[na - 1] == '.') na--;
    if (nb && b[nb - 1] == '.') nb--;
    if (na != nb) return 0;
    for (size_t i = 0; i < na; i++) if (lc((u8)a[i]) != lc((u8)b[i])) return 0;
    return 1;
}
static const u8 *skip_name(const u8 *p, const u8 *eom) {
    while (p < eom) {
        if ((*p & 0xC0) == 0xC0) return p + 2 <= eom ? p + 2 : 0;
        if (!*p) return p + 1;
        if (*p & 0xC0) return 0;
        p += 1 + *p;
    }
    return 0;
}
/* primeiro rótulo do nome em src (bytes crus, sem escape) e o resto em texto */
static int first_label(const u8 *msg, const u8 *eom, const u8 *p, char *lab, char *rest, int nrest) {
    for (int jumps = 0; p < eom && (*p & 0xC0) == 0xC0; jumps++) {
        if (p + 1 >= eom || jumps > 16) return -1;
        p = msg + (((*p & 0x3F) << 8) | p[1]);
    }
    if (p >= eom || !*p || (*p & 0xC0) || p + 1 + *p > eom) return -1;
    u8 l = *p;
    memcpy(lab, p + 1, l); lab[l] = 0;
    rest[0] = 0;
    if (p + 1 + l < eom && p[1 + l] && dn_expand(msg, eom, p + 1 + l, rest, nrest) < 0) return -1;
    return 0;
}
/* uma rodada: 0 com a lista (possivelmente vazia), ou o h_errno do resolvedor */
typedef struct { char name[64]; id txt; } inst_t;
static int query_instances(const char *qname, int want_txt, inst_t *out, int *nout, u32 *min_ttl) {
    u8 *ans = malloc(8192);
    if (!ans) return H_NO_RECOVERY;
    *nout = 0; *min_ttl = 0;
    int n = res_query(qname, 1, 12, ans, 8192);           /* IN PTR */
    if (n < 0) { int h = h_errno; free(ans); return h == H_NOT_FOUND || h == H_NO_DATA ? 0 : (h ? h : H_TRY_AGAIN); }
    const u8 *eom = ans + n, *p = ans + 12;
    int qd = (ans[4] << 8) | ans[5], an = (ans[6] << 8) | ans[7];
    for (int i = 0; i < qd && p; i++) { p = skip_name(p, eom); if (p) p += 4; }
    char owner[256], lab[64], rest[256];
    for (int i = 0; i < an && p && p + 10 <= eom; i++) {
        int k = dn_expand(ans, eom, p, owner, sizeof owner);
        if (k < 0) break;
        p += k;
        if (p + 10 > eom) break;
        int type = (p[0] << 8) | p[1];
        u32 ttl = ((u32)p[4] << 24) | ((u32)p[5] << 16) | ((u32)p[6] << 8) | p[7];
        int rdlen = (p[8] << 8) | p[9];
        const u8 *rd = p + 10;
        p = rd + rdlen;
        if (p > eom) break;
        if (type != 12 || !name_eq(owner, qname)) continue;
        if (first_label(ans, eom, rd, lab, rest, sizeof rest) || !name_eq(rest, qname) || *nout >= BRW_MAX) continue;
        int dup = 0;
        for (int j = 0; j < *nout; j++) if (!strcmp(out[j].name, lab)) dup = 1;
        if (dup) continue;
        memcpy(out[*nout].name, lab, sizeof lab); out[*nout].txt = 0;
        (*nout)++;
        if (!*min_ttl || ttl < *min_ttl) *min_ttl = ttl;
    }
    if (want_txt) {
        for (int j = 0; j < *nout; j++) {
            if (strchr(out[j].name, '.')) continue;
            char q[320];
            snprintf(q, sizeof q, "%s.%s", out[j].name, qname);
            int m = res_query(q, 1, 16, ans, 8192);           /* IN TXT */
            if (m < 12) continue;
            const u8 *e2 = ans + m, *r = ans + 12;
            int qd2 = (ans[4] << 8) | ans[5], an2 = (ans[6] << 8) | ans[7];
            for (int i = 0; i < qd2 && r; i++) { r = skip_name(r, e2); if (r) r += 4; }
            for (int i = 0; i < an2 && r && r + 10 <= e2; i++) {
                const u8 *s = skip_name(r, e2);
                if (!s || s + 10 > e2) break;
                int type = (s[0] << 8) | s[1], rdlen = (s[8] << 8) | s[9];
                if (s + 10 + rdlen > e2) break;
                if (type == 16) { out[j].txt = nw_txt_record_create_with_bytes(s + 10, (size_t)rdlen); break; }
                r = s + 10 + rdlen;
            }
        }
    }
    free(ans);
    return 0;
}
static int txt_same(id a, id b) { return a == b || (a && b && nw_txt_record_is_equal(a, b)); }

/* compara a rodada com a lista atual e posta as mudanças num lote só; os TXT de in passam a ser da lista */
static void apply_round(id b, inst_t *in, int nin) {
    NWBrowser_t *B = BW(b);
    bchg_t *ch = calloc(BRW_MAX * 2, sizeof *ch);
    if (!ch) { for (int j = 0; j < nin; j++) rel(in[j].txt); return; }
    int nch = 0;
    for (int i = 0; i < B->nitems; ) {                    /* saíram */
        int found = 0;
        for (int j = 0; j < nin; j++) if (!strcmp(B->items[i].name, in[j].name)) { found = 1; break; }
        if (found) { i++; continue; }
        ch[nch].old = B->items[i].res; ch[nch].nw = 0; nch++;     /* a referência da lista passa ao evento */
        rel(B->items[i].txt);
        B->items[i] = B->items[--B->nitems];
    }
    for (int j = 0; j < nin; j++) {
        int at = -1;
        for (int i = 0; i < B->nitems; i++) if (!strcmp(B->items[i].name, in[j].name)) { at = i; break; }
        if (at >= 0 && txt_same(B->items[at].txt, in[j].txt)) { rel(in[j].txt); continue; }   /* igual */
        if (at < 0 && B->nitems >= BRW_MAX) { rel(in[j].txt); continue; }
        id ep = nw_endpoint_create_bonjour_service(in[j].name, B->type, B->domain);
        id r = cx_nw_browse_result_new(ep, in[j].txt, 0, 0);
        rel(ep);
        if (at >= 0) {                                    /* TXT trocou: resultado novo no lugar do velho */
            ch[nch].old = B->items[at].res; ch[nch].nw = retain(r); nch++;
            rel(B->items[at].txt);
            B->items[at].res = r; B->items[at].txt = in[j].txt;
        } else {                                          /* entrou */
            ch[nch].old = 0; ch[nch].nw = retain(r); nch++;
            brw_item_t *it = &B->items[B->nitems++];
            memcpy(it->name, in[j].name, sizeof it->name);
            it->res = r; it->txt = in[j].txt;
        }
    }
    if (!nch) { free(ch); return; }
    bev_t *e = calloc(1, sizeof *e);
    if (!e) { for (int i = 0; i < nch; i++) { rel(ch[i].old); rel(ch[i].nw); } free(ch); return; }
    e->b = retain(b); e->ch = ch; e->nch = nch;
    dispatch_async_f(bq(b), e, bev_run);
}

/* espera ms, acordando a cada 250 ms para ver o cancelamento; 1 se cancelou */
static int nap(id b, u32 ms) {
    while (ms) {
        if (__atomic_load_n(&BW(b)->cancel_req, __ATOMIC_ACQUIRE)) return 1;
        u32 step = ms > 250 ? 250 : ms;
        poll(0, 0, (int)step);
        ms -= step;
    }
    return __atomic_load_n(&BW(b)->cancel_req, __ATOMIC_ACQUIRE);
}

static void *browse_thread(void *arg) {
    id b = arg;
    NWBrowser_t *B = BW(b);
    char qname[300];
    snprintf(qname, sizeof qname, "%s.%s", B->type, B->domain);
    inst_t *in = calloc(BRW_MAX, sizeof *in);
    int shown = BS_INVALID;
    while (in && !__atomic_load_n(&B->cancel_req, __ATOMIC_ACQUIRE)) {
        int nin = 0; u32 ttl = 0;
        int h = query_instances(qname, B->include_txt, in, &nin, &ttl);
        if (__atomic_load_n(&B->cancel_req, __ATOMIC_ACQUIRE)) { for (int j = 0; j < nin; j++) rel(in[j].txt); break; }
        u32 wait_s;
        if (h) {
            /* sem resposta (TRY_AGAIN) ou falha do servidor: waiting com o erro DNS; os resultados ficam */
            if (shown != BS_WAITING) {
                post_state(b, BS_WAITING, cx_nw_error_new(O5_ED_DNS, h == H_TRY_AGAIN ? DNS_ERR_TIMEOUT : DNS_ERR_UNKNOWN));
                shown = BS_WAITING;
            }
            wait_s = 30;
        } else {
            if (shown != BS_READY) { post_state(b, BS_READY, 0); shown = BS_READY; }
            apply_round(b, in, nin);
            wait_s = !nin ? 60 : ttl < 15 ? 15 : ttl > 3600 ? 3600 : ttl;
        }
        if (nap(b, wait_s * 1000)) break;
    }
    free(in);
    rel(b);
    return 0;
}

static int is_local_domain(const char *d) {
    if (!d || !*d) return 1;                              /* domínios padrão: começa pelo local. */
    size_t n = strlen(d);
    if (d[n - 1] == '.') n--;
    if (n < 5) return 0;
    const char *t = d + n - 5;
    return name_eq_n(t, "local", 5) && (n == 5 || t[-1] == '.');
}

void nw_browser_start(void *b) {
    if (!is_bw(b)) return;
    NWBrowser_t *B = BW(b);
    if (B->started || B->cancel_req) return;
    B->started = 1;
    if (!B->type) { post_state(b, BS_FAILED, cx_nw_error_new(O5_ED_POSIX, O5_ENOTSUP)); return; }
    if (is_local_domain(B->domain)) {
        /* multicast DNS: sem o mDNSResponder, o erro do daemon parado */
        post_state(b, BS_FAILED, cx_nw_error_new(O5_ED_DNS, DNS_ERR_NOT_RUNNING));
        return;
    }
    unsigned long t = 0;
    retain(b);                                            /* do fio da busca */
    if (pthread_create(&t, 0, browse_thread, b)) {
        rel(b);
        post_state(b, BS_FAILED, cx_nw_error_new(O5_ED_POSIX, 35));   /* EAGAIN */
        return;
    }
    pthread_detach(t);
}
void nw_browser_cancel(void *b) {
    if (!is_bw(b)) return;
    if (__atomic_exchange_n(&BW(b)->cancel_req, 1, __ATOMIC_ACQ_REL)) return;
    post_state(b, BS_CANCELLED, 0);
}
