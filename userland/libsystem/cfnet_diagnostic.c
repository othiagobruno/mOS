/*
 * mOS libSystem — CFNetDiagnostics.h: CFNetDiagnosticCreateWithURL / CreateWithStreams, CFNetDiagnosticSetName,
 * CFNetDiagnosticDiagnoseProblemInteractively e CFNetDiagnosticCopyNetworkStatusPassively.
 *
 * O objeto guarda o que o app informou (URL ou host do stream, nome do serviço) para a descrição. O estado
 * "passivo" olha as interfaces de rede, como o CFNetwork faz sem mandar pacotes: alguma interface ativa que não
 * é loopback, com endereço IPv4 ou IPv6, dá kCFNetDiagnosticConnectionUp; nenhuma dá ConnectionDown.
 * O diagnóstico interativo abre o assistente de rede da Apple, que não existe no mOS: devolve kCFNetDiagnosticErr
 * (-66560), o código documentado para "não foi possível diagnosticar".
 * (Estes eram retornos fixos em misc_corpus.c; saíram de lá.)
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void cx_object_free(id o);
id CFReadStreamCopyProperty(id s, id key);
id CFWriteStreamCopyProperty(id s, id key);
extern const void *kCFStreamPropertySocketRemoteHostName;
typedef struct ifa { struct ifa *next; char *name; unsigned flags; u8 *addr, *netmask, *dst; void *data; } ifa_t;
int getifaddrs(ifa_t **out);
void freeifaddrs(ifa_t *p);

enum { kCFNetDiagnosticNoErr = 0, kCFNetDiagnosticErr = -66560, kCFNetDiagnosticConnectionUp = -66559,
       kCFNetDiagnosticConnectionIndeterminate = -66558, kCFNetDiagnosticConnectionDown = -66557 };

typedef struct { cx_class_t *isa; id host, name, url; } diag_t;
static cx_class_t dg_c, dg_m;

static void store(id *slot, id v) { id o = *slot; *slot = v ? objc_retain(v) : 0; if (o) objc_release(o); }
static void dg_dealloc(id s, SEL c) {
    (void)c;
    diag_t *d = (diag_t *)s;
    store(&d->host, 0); store(&d->name, 0); store(&d->url, 0);
    cx_object_free(s);
}
static u64 dg_tid(id s, SEL c) { (void)s; (void)c; return 0x3E3; }
static void ensure(void) {
    static volatile int st;
    if (st == 2) return;
    if (!__sync_bool_compare_and_swap(&st, 0, 1)) { while (st != 2) { } return; }
    cx_define_class(&dg_c, &dg_m, "__NSCFNetDiagnostic", cx_class_named("NSObject"), (u32)(sizeof(diag_t) - 8));
    cx_add_method(&dg_c, "dealloc", (void *)dg_dealloc);
    cx_add_method(&dg_c, "_cfTypeID", (void *)dg_tid);
    st = 2;
}
static diag_t *DG(id o) { return o && dg_c.isa && object_getClass(o) == &dg_c ? (diag_t *)o : 0; }
static diag_t *dg_new(void) { ensure(); return (diag_t *)cx_alloc_instance(&dg_c); }

id CFNetDiagnosticCreateWithURL(void *alloc, id url) {
    (void)alloc;
    if (!url) return 0;
    diag_t *d = dg_new();
    store(&d->url, url);
    store(&d->host, MSG0(id, url, "host"));
    return (id)d;
}
id CFNetDiagnosticCreateWithStreams(void *alloc, id rs, id ws) {
    (void)alloc;
    diag_t *d = dg_new();
    id h = rs ? CFReadStreamCopyProperty(rs, (id)kCFStreamPropertySocketRemoteHostName) : 0;
    if (!h && ws) h = CFWriteStreamCopyProperty(ws, (id)kCFStreamPropertySocketRemoteHostName);
    if (h) { store(&d->host, h); objc_release(h); }
    return (id)d;
}
void CFNetDiagnosticSetName(id details, id name) {
    diag_t *d = DG(details);
    if (!d) return;
    id c = name ? MSG0(id, name, "copy") : 0;
    store(&d->name, c);
    if (c) objc_release(c);
}
/* sem o assistente de rede (comentário no topo) */
int CFNetDiagnosticDiagnoseProblemInteractively(id details) { (void)details; return kCFNetDiagnosticErr; }

static int link_up(void) {
    ifa_t *l = 0;
    int up = 0;
    if (getifaddrs(&l) != 0) return -1;
    for (ifa_t *i = l; i; i = i->next)
        if ((i->flags & 1) && !(i->flags & 8) && i->addr && (i->addr[1] == 2 || i->addr[1] == 30)) up = 1;   /* IFF_UP, sem loopback */
    freeifaddrs(l);
    return up;
}
int CFNetDiagnosticCopyNetworkStatusPassively(id details, id *description) {
    diag_t *d = DG(details);
    int up = link_up();
    int st = up < 0 ? kCFNetDiagnosticConnectionIndeterminate : up ? kCFNetDiagnosticConnectionUp : kCFNetDiagnosticConnectionDown;
    if (description) {
        const char *who = d && d->name ? cx_cstr(d->name) : d && d->host ? cx_cstr(d->host) : 0;
        char b[384];
        const char *what = up < 0 ? "Não foi possível ler as interfaces de rede." :
                           up ? "A conexão de rede está ativa." : "Não há conexão de rede ativa.";
        if (who && *who) snprintf(b, sizeof b, "%s (%s)", what, who);
        else snprintf(b, sizeof b, "%s", what);
        *description = cx_str(b);   /* +1: Copy */
    }
    return st;
}
