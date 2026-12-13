/*
 * mOS libSystem — IOKit: o registro de dispositivos (IORegistryEntry*, IOService*, IOIterator*, IOObject*,
 * IONotificationPort*, IOConnect*, IOCatalogue*, IODataQueue* e o resto de IOKitLib.h).
 *
 * O mOS não tem um IOKit no kernel: não há syscall que liste os dispositivos de kernel/dev. O registro aqui é
 * montado no processo, na primeira chamada, com o que o sistema já informa por chamadas existentes:
 *   - a raiz (IORegistryEntry "Root") e o especialista de plataforma (IOPlatformExpertDevice), com o modelo do
 *     sysctl hw.model, o IOPlatformUUID de gethostuuid e um número de série derivado dele;
 *   - as CPUs (sysctl hw.ncpu), cada uma um IOCPU;
 *   - o framebuffer da tela principal (o mesmo nome 0x4D4F5331 que CGDisplayIOServicePort devolve) e a tela;
 *   - IOResources, IOPMrootDomain (energia, iokit_energia.c) e IOHIDSystem;
 *   - o teclado e o apontador do window server como IOHIDDevice (iokit_hid.c), com os registry IDs que
 *     iohid_eventsystem.c já usa;
 *   - as placas de rede de cx_netif_list (netif.c): controlador (IOEthernetController, com IOMACAddress) e
 *     interface (IOEthernetInterface, com "BSD Name" e IOPrimaryInterface), Wi-Fi como IO80211*;
 *   - a NVRAM ("IODeviceTree:/options", IODTNVRAM) sem variáveis: o mOS não expõe a NVRAM do firmware.
 * Planos: IOService (tudo), IODeviceTree (especialista de plataforma, options e CPUs) e IOPower (raiz e
 * IOPMrootDomain). O registro não muda depois de montado; por isso as notificações de publicação devolvem o
 * iterador já com os serviços que existem e nunca chamam o callback depois, como num Mac em que nada é ligado.
 *
 * Nomes: entradas têm nome fixo (0x4D4F54xx; o framebuffer mantém 0x4D4F5331), iteradores 0x49540000 | n,
 * conexões 0x434E0000 | n e objetos de notificação 0x4E540000 | n. IOObjectRelease solta iteradores, conexões e
 * notificações; entradas são permanentes (como no kernel), só a contagem do usuário muda.
 */
#include "iokit_priv.h"

void *CFRunLoopSourceCreate(void *alloc, long order, void *ctx);
void CFRunLoopSourceInvalidate(void *s);
void CFRelease(id o);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *newp, size_t newlen);
int gethostuuid(u8 *uuid, const void *timeout);
u32 mach_task_self(void);
int mach_port_allocate(u32 task, int right, u32 *name);
int mach_port_deallocate(u32 task, u32 name);
int snprintf(char *b, size_t n, const char *fmt, ...);
int geteuid(void);
int *__error(void);
id IODisplayCreateInfoDictionary(io_object_t fb, u32 options);
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
extern void *kCFBooleanTrue, *kCFBooleanFalse;

/* ================================================================ valores CF */
id iok_dict(void) { return CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks); }
id iok_str(const char *s) { return cx_str(s ? s : ""); }
id iok_num(i64 v) { return cx_num_i(v); }
id iok_bool(int v) { return (id)(v ? kCFBooleanTrue : kCFBooleanFalse); }
id iok_data(const void *p, long n) { return CFDataCreate(0, (const u8 *)p, n); }

i64 iok_int_of(id v, int *ok) {
    *ok = 0;
    if (!v) return 0;
    u64 t = CFGetTypeID(v);
    if (t != 22 && t != 21) return 0;          /* CFNumber, CFBoolean */
    *ok = 1;
    return (i64)MSG0(long long, v, "longLongValue");
}
int iok_value_equal(id a, id b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    int oa, ob;
    i64 x = iok_int_of(a, &oa), y = iok_int_of(b, &ob);
    if (oa && ob) return x == y;
    return MSG(BOOL, a, "isEqual:", b) != 0;
}
static void dset(id d, const char *k, id v) { if (d && k && v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static id dget(id d, const char *k) { return d && k ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static int is_dict(id o) { return o && CFGetTypeID(o) == 18; }
static int is_array(id o) { return o && CFGetTypeID(o) == 19; }
static int is_string(id o) { return o && CFGetTypeID(o) == 7; }
static long arr_count(id a) { return a ? (long)MSG0(u64, a, "count") : 0; }
static id arr_at(id a, long i) { return MSG(id, a, "objectAtIndex:", (u64)i); }

/* trava simples para as tabelas de iteradores, conexões e notificações */
static volatile int g_lock;
static void lock(void) { while (__sync_lock_test_and_set(&g_lock, 1)) { } }
static void unlock(void) { __sync_lock_release(&g_lock); }

/* ================================================================ entradas */
enum { PL_SERVICE, PL_DT, PL_POWER, PL_N };
static const char *const k_plane[PL_N] = {"IOService", "IODeviceTree", "IOPower"};
#define OUT (-2)          /* fora do plano */
#define IOK_MAXN 48
#define IOK_FB_HANDLE 0x4D4F5331u    /* = MOS_FB_SERVICE de cg_corpus.c */

typedef struct {
    io_object_t h;
    int par[PL_N];        /* pai em cada plano: -1 = é a raiz do registro, OUT = não está no plano */
    char name[48];
    char loc[16];
    const char *cls[7];   /* do mais específico para o mais genérico, termina em 0 */
    u64 eid;
    id props;
    u32 refs;
} node_t;

static node_t g_n[IOK_MAXN];
static int g_nn;
static volatile int g_built, g_building;
static int g_pe = 1;      /* especialista de plataforma: raiz do plano IODeviceTree */
static int g_disp = -1;   /* a tela (IODisplay) */

static const char *const C_ROOT[] = {"IORegistryEntry", "OSObject", 0};
static const char *const C_PE[] = {"IOPlatformExpertDevice", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_NVRAM[] = {"IODTNVRAM", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_RES[] = {"IOResources", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_PM[] = {"IOPMrootDomain", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_HIDSYS[] = {"IOHIDSystem", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_HIDDEV[] = {"IOHIDDevice", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_CPU[] = {"IOCPU", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_FB[] = {"IOFramebuffer", "IOGraphicsDevice", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_DISP[] = {"IODisplay", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_ENC[] = {"IOEthernetController", "IONetworkController", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_ENI[] = {"IOEthernetInterface", "IONetworkInterface", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_WIC[] = {"IO80211Controller", "IOEthernetController", "IONetworkController", "IOService", "IORegistryEntry", "OSObject", 0};
static const char *const C_WII[] = {"IO80211Interface", "IOEthernetInterface", "IONetworkInterface", "IOService", "IORegistryEntry", "OSObject", 0};

static int add_node(const char *name, const char *const *cls, int svc_parent, int dt_parent, int pw_parent, io_object_t h, u64 eid) {
    if (g_nn >= IOK_MAXN) return -1;
    int i = g_nn++;
    node_t *n = &g_n[i];
    memset(n, 0, sizeof *n);
    strncpy(n->name, name, sizeof n->name - 1);
    for (int k = 0; k < 7 && cls[k]; k++) n->cls[k] = cls[k];
    n->par[PL_SERVICE] = svc_parent;
    n->par[PL_DT] = dt_parent;
    n->par[PL_POWER] = pw_parent;
    n->h = h ? h : 0x4D4F5400u + (u32)i;
    n->eid = eid ? eid : 0x100000100ULL + (u64)i;
    n->props = iok_dict();
    return i;
}

static void sysctl_str(const char *name, char *buf, size_t cap, const char *fallback) {
    size_t len = cap;
    buf[0] = 0;
    if (sysctlbyname(name, buf, &len, 0, 0) != 0 || !buf[0]) strncpy(buf, fallback, cap - 1);
    buf[cap - 1] = 0;
}
static i64 sysctl_int(const char *name, i64 fallback) {
    i64 v = 0;
    size_t len = sizeof v;
    if (sysctlbyname(name, &v, &len, 0, 0) != 0) return fallback;
    if (len == 4) v = (i64)(i32)v;
    return v;
}

/* as placas de rede, no mesmo formato que netif.c preenche (cx_netif_t) */
typedef struct {
    char bsd[16];
    char driver[48];
    unsigned index, flags;
    int loopback, wifi, link, active;
    unsigned char mac[6];
    unsigned ip, mask;
    unsigned char ll6[16], global6[16]; int has_ll6, has_g6, prefix6;
    unsigned long long rx_bytes, tx_bytes, rx_packets, tx_packets;
} iok_netif_t;
int cx_netif_list(iok_netif_t *out, int max);

/* descritores de relatório HID de verdade (teclado e mouse do protocolo de boot): o iokit_hid.c monta os
 * elementos a partir das mesmas tabelas */
static const u8 k_kbd_desc[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x95, 0x01, 0x75, 0x08, 0x81, 0x01, 0x95, 0x05, 0x75, 0x01,
    0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x01, 0x95, 0x06,
    0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00, 0xC0};
static const u8 k_ptr_desc[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03,
    0x81, 0x06, 0xC0, 0xC0};

static id usage_pair(int page, int usage) {
    id d = iok_dict();
    dset(d, "DeviceUsagePage", iok_num(page));
    dset(d, "DeviceUsage", iok_num(usage));
    return d;
}
static void hid_props(id p, const char *product, int usage, const u8 *desc, long ndesc, int in_size, int out_size, u64 eid) {
    dset(p, "Product", iok_str(product));
    dset(p, "Manufacturer", iok_str("mOS"));
    dset(p, "Transport", iok_str("Virtual"));      /* o mesmo de iohid_eventsystem.c */
    dset(p, "VendorID", iok_num(0));
    dset(p, "ProductID", iok_num(0));
    dset(p, "VersionNumber", iok_num(1));
    dset(p, "SerialNumber", iok_str(""));
    dset(p, "LocationID", iok_num(0));
    dset(p, "CountryCode", iok_num(0));
    dset(p, "PrimaryUsagePage", iok_num(1));
    dset(p, "PrimaryUsage", iok_num(usage));
    dset(p, "Built-In", iok_bool(1));
    dset(p, "ReportDescriptor", iok_data(desc, ndesc));
    dset(p, "MaxInputReportSize", iok_num(in_size));
    dset(p, "MaxOutputReportSize", iok_num(out_size));
    dset(p, "MaxFeatureReportSize", iok_num(0));
    dset(p, "ReportInterval", iok_num(8000));
    dset(p, "IORegistryEntryID", iok_num((i64)eid));
    id pair = usage_pair(1, usage);
    id arr = cx_arr_new(0);
    cx_arr_add(arr, pair);
    dset(p, "DeviceUsagePairs", arr);
}

static void build(void) {
    char model[64], brand[128], buf[160];
    u8 uuid[16];
    sysctl_str("hw.model", model, sizeof model, "mOS1,1");
    sysctl_str("machdep.cpu.brand_string", brand, sizeof brand, "");
    memset(uuid, 0, sizeof uuid);
    gethostuuid(uuid, 0);

    int root = add_node("Root", C_ROOT, -1, -1, -1, 0, 0x100000100ULL);
    id rp = g_n[root].props;
    id planes = iok_dict();
    for (int p = 0; p < PL_N; p++) dset(planes, k_plane[p], iok_str(k_plane[p]));
    dset(rp, "IORegistryPlanes", planes);
    dset(rp, "IOKitBuildVersion", iok_str("mOS IOKit (registro do processo)"));

    int pe = add_node(model, C_PE, root, root, OUT, 0, 0);
    g_pe = pe;
    id pp = g_n[pe].props;
    snprintf(buf, sizeof buf, "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
             uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7], uuid[8], uuid[9],
             uuid[10], uuid[11], uuid[12], uuid[13], uuid[14], uuid[15]);
    dset(pp, "IOPlatformUUID", iok_str(buf));
    /* número de série: 12 caracteres derivados do UUID (o mOS não tem um número de série de fábrica) */
    {
        static const char al[] = "0123456789ABCDEFGHJKLMNPQRSTVWXYZ";
        char sn[13];
        u64 acc = 0;
        for (int i = 0; i < 16; i++) acc = acc * 131 + uuid[i];
        for (int i = 0; i < 12; i++) { sn[i] = al[acc % 33]; acc /= 33; if (!acc) acc = 0x9E3779B97F4A7C15ULL ^ (u64)i; }
        sn[12] = 0;
        dset(pp, "IOPlatformSerialNumber", iok_str(sn));
    }
    dset(pp, "model", iok_data(model, (long)strlen(model) + 1));
    dset(pp, "compatible", iok_data(model, (long)strlen(model) + 1));
    dset(pp, "manufacturer", iok_data("mOS", 4));
    dset(pp, "product-name", iok_data(model, (long)strlen(model) + 1));
    dset(pp, "board-id", iok_data("Mac-mOS", 8));
    dset(pp, "IOPlatformArgs", iok_data("", 1));
    dset(pp, "name", iok_data("/", 2));

    int nv = add_node("options", C_NVRAM, pe, pe, OUT, 0, 0);
    (void)nv;

    i64 ncpu = sysctl_int("hw.ncpu", 1);
    if (ncpu < 1) ncpu = 1;
    if (ncpu > 16) ncpu = 16;
    i64 freq = sysctl_int("hw.cpufrequency", 0);
    for (int c = 0; c < ncpu; c++) {
        char nm[16];
        snprintf(nm, sizeof nm, "CPU%d", c);
        int n = add_node(nm, C_CPU, pe, pe, OUT, 0, 0);
        if (n < 0) break;
        dset(g_n[n].props, "IOCPUNumber", iok_num(c));
        dset(g_n[n].props, "IOCPUState", iok_str("Running"));
        dset(g_n[n].props, "cpu-type", iok_data("x86_64", 7));
        if (brand[0]) dset(g_n[n].props, "brand-string", iok_str(brand));
        if (freq > 0) dset(g_n[n].props, "clock-frequency", iok_num(freq));
    }

    int res = add_node("IOResources", C_RES, root, OUT, OUT, 0, 0);
    dset(g_n[res].props, "IOKit", iok_str("IOService"));
    dset(g_n[res].props, "IOBSD", iok_str("IOService"));

    int pm = add_node("IOPMrootDomain", C_PM, res, OUT, root, 0, 0);
    dset(g_n[pm].props, "IOSleepSupported", iok_bool(0));
    dset(g_n[pm].props, "System Boot Complete", iok_bool(1));
    dset(g_n[pm].props, "Supported Features", iok_dict());

    int hs = add_node("IOHIDSystem", C_HIDSYS, res, OUT, OUT, 0, 0);
    dset(g_n[hs].props, "HIDKeyboardModifierMappingPairs", cx_arr_new(0));

    int kb = add_node("mOS Keyboard", C_HIDDEV, hs, OUT, OUT, 0, IOK_HID_KEYBOARD_ID);
    hid_props(g_n[kb].props, "mOS Keyboard", 6, k_kbd_desc, (long)sizeof k_kbd_desc, 8, 1, IOK_HID_KEYBOARD_ID);
    int pt = add_node("mOS Pointer", C_HIDDEV, hs, OUT, OUT, 0, IOK_HID_POINTER_ID);
    hid_props(g_n[pt].props, "mOS Pointer", 2, k_ptr_desc, (long)sizeof k_ptr_desc, 4, 0, IOK_HID_POINTER_ID);

    int fb = add_node("mOSFramebuffer", C_FB, pe, OUT, OUT, IOK_FB_HANDLE, 0);
    dset(g_n[fb].props, "IOFBDependentIndex", iok_num(0));
    g_disp = add_node("display0", C_DISP, fb, OUT, OUT, 0, 0);   /* propriedades do EDID: lazy_props */

    iok_netif_t nf[8];
    int nn = cx_netif_list(nf, 8);
    for (int i = 0; i < nn; i++) {
        if (nf[i].loopback) continue;
        char nm[64];
        snprintf(nm, sizeof nm, "%s", nf[i].driver[0] ? nf[i].driver : (nf[i].wifi ? "Wi-Fi" : "Ethernet"));
        int c = add_node(nm, nf[i].wifi ? C_WIC : C_ENC, pe, OUT, OUT, 0, 0);
        if (c < 0) break;
        dset(g_n[c].props, "IOMACAddress", iok_data(nf[i].mac, 6));
        dset(g_n[c].props, "IOVendor", iok_str("mOS"));
        dset(g_n[c].props, "IOModel", iok_str(nm));
        dset(g_n[c].props, "IOLinkStatus", iok_num(nf[i].link ? 3 : 1));     /* kIONetworkLinkValid | Active */
        int f = add_node(nf[i].bsd, nf[i].wifi ? C_WII : C_ENI, c, OUT, OUT, 0, 0);
        if (f < 0) break;
        id fp = g_n[f].props;
        dset(fp, "BSD Name", iok_str(nf[i].bsd));
        dset(fp, "IOInterfaceName", iok_str("en"));
        dset(fp, "IOInterfaceNamePrefix", iok_str("en"));
        dset(fp, "IOInterfaceUnit", iok_num(nf[i].bsd[2] - '0'));
        dset(fp, "IOInterfaceType", iok_num(6));
        dset(fp, "IOMaxTransferUnit", iok_num(1500));
        dset(fp, "IOMediaAddressLength", iok_num(6));
        dset(fp, "IOBuiltin", iok_bool(1));
        dset(fp, "IOPrimaryInterface", iok_bool(!strcmp(nf[i].bsd, "en0")));
        dset(fp, "IOLocation", iok_str(""));
    }
}

static void ensure(void) {
    if (g_built) return;
    if (__sync_lock_test_and_set(&g_building, 1)) { while (!g_built) { } return; }
    build();
    __sync_synchronize();
    g_built = 1;
}
/* a tela pega o dicionário do EDID (displayservices.c) só na primeira leitura, já com o registro pronto: o
 * CoreDisplay pode voltar ao IOKit e não pode encontrar o registro pela metade */
static volatile int g_disp_done;
static void lazy_props(int n) {
    if (n != g_disp || g_disp < 0 || g_disp_done) return;
    if (__sync_lock_test_and_set(&g_disp_done, 1)) return;
    id info = IODisplayCreateInfoDictionary(IOK_FB_HANDLE, 0);
    if (!info) return;
    id keys = MSG0(id, info, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        id v = MSG(id, info, "objectForKey:", k);
        MSG(void, g_n[n].props, "setObject:forKey:", v, k);
    }
    objc_release(info);
}

int iok_node_of(io_object_t h) {
    if (!h) return -1;
    if ((h & 0xFFFF0000u) != 0x4D4F0000u) return -1;
    ensure();
    for (int i = 0; i < g_nn; i++) if (g_n[i].h == h) { lazy_props(i); return i; }
    return -1;
}
io_object_t iok_node_handle(int n) { ensure(); return n >= 0 && n < g_nn ? g_n[n].h : 0; }
id iok_node_props(int n) { ensure(); if (n < 0 || n >= g_nn) return 0; lazy_props(n); return g_n[n].props; }
u64 iok_node_id(int n) { ensure(); return n >= 0 && n < g_nn ? g_n[n].eid : 0; }
const char *iok_node_name(int n) { ensure(); return n >= 0 && n < g_nn ? g_n[n].name : ""; }
int iok_node_conforms(int n, const char *cls) {
    if (n < 0 || n >= g_nn || !cls) return 0;
    for (int k = 0; k < 7 && g_n[n].cls[k]; k++) if (!strcmp(g_n[n].cls[k], cls)) return 1;
    return 0;
}
int iok_node_by_id(u64 eid) { ensure(); for (int i = 0; i < g_nn; i++) if (g_n[i].eid == eid) return i; return -1; }
int iok_node_by_class(const char *cls, int nth) {
    ensure();
    for (int i = 0; i < g_nn; i++) if (iok_node_conforms(i, cls) && nth-- == 0) return i;
    return -1;
}
void iok_node_retain(int n) { if (n >= 0 && n < g_nn) __sync_fetch_and_add(&g_n[n].refs, 1); }

static int plane_of(const char *plane) {
    if (!plane || !plane[0]) return PL_SERVICE;
    for (int p = 0; p < PL_N; p++) if (!strcmp(plane, k_plane[p])) return p;
    return -1;
}
static int in_plane(int n, int p) { return n == 0 || g_n[n].par[p] != OUT; }
/* a raiz dos caminhos do plano: o "Root" no IOService e no IOPower; o especialista de plataforma no IODeviceTree */
static int path_root(int p) { return p == PL_DT ? g_pe : 0; }

/* ================================================================ casamento (matching) */
static int name_matches(int n, id want) {
    if (is_array(want)) {
        for (long i = 0; i < arr_count(want); i++) if (name_matches(n, arr_at(want, i))) return 1;
        return 0;
    }
    if (!is_string(want)) return 0;
    const char *w = cx_cstr(want);
    if (!w) return 0;
    if (!strcmp(g_n[n].name, w)) return 1;
    /* "compatible": strings separadas por 0 num CFData */
    id comp = dget(g_n[n].props, "compatible");
    if (comp && CFGetTypeID(comp) == 20) {
        const char *b = MSG0(const char *, comp, "bytes");
        long len = (long)MSG0(u64, comp, "length");
        for (long i = 0; i < len;) {
            if (!strcmp(b + i, w)) return 1;
            i += (long)strlen(b + i) + 1;
        }
    }
    return 0;
}
static int props_match(int n, id want) {
    if (is_array(want)) {
        for (long i = 0; i < arr_count(want); i++) if (props_match(n, arr_at(want, i))) return 1;
        return 0;
    }
    if (!is_dict(want)) return 0;
    id keys = MSG0(id, want, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        id have = MSG(id, g_n[n].props, "objectForKey:", k);
        if (!iok_value_equal(have, MSG(id, want, "objectForKey:", k))) return 0;
    }
    return 1;
}
static int path_lookup(const char *path);
static int match_dict(int n, id m);

static int match_key(int n, id key, id want) {
    const char *k = cx_cstr(key);
    if (!k) return 0;
    if (!strcmp(k, "IOProviderClass")) return is_string(want) && iok_node_conforms(n, cx_cstr(want));
    if (!strcmp(k, "IONameMatch")) return name_matches(n, want);
    if (!strcmp(k, "IOPropertyMatch")) return props_match(n, want);
    if (!strcmp(k, "IOPropertyExistsMatch")) {
        if (is_string(want)) return dget(g_n[n].props, cx_cstr(want)) != 0;
        for (long i = 0; i < arr_count(want); i++)
            if (!MSG(id, g_n[n].props, "objectForKey:", arr_at(want, i))) return 0;
        return is_array(want);
    }
    if (!strcmp(k, "IORegistryEntryID")) { int ok; i64 v = iok_int_of(want, &ok); return ok && (u64)v == g_n[n].eid; }
    if (!strcmp(k, "IOPathMatch")) return is_string(want) && path_lookup(cx_cstr(want)) == n;
    if (!strcmp(k, "IOParentMatch")) {
        for (int p = g_n[n].par[PL_SERVICE]; p >= 0; p = g_n[p].par[PL_SERVICE]) if (match_dict(p, want)) return 1;
        return 0;
    }
    if (!strcmp(k, "IOLocationMatch")) return is_string(want) && !strcmp(g_n[n].loc, cx_cstr(want));
    if (!strcmp(k, "IOResourceMatch")) { int r = iok_node_by_class("IOResources", 0); return r >= 0 && is_string(want) && dget(g_n[r].props, cx_cstr(want)) != 0; }
    /* chaves que só valem para drivers no kernel */
    if (!strcmp(k, "IOMatchCategory") || !strcmp(k, "IOProbeScore") || !strcmp(k, "IOKitDebug") ||
        !strcmp(k, "IOUserClientClass") || !strcmp(k, "CFBundleIdentifier") || !strcmp(k, "IOMatchedPersonality")) return 1;
    /* o resto (ex.: "BSD Name", PrimaryUsagePage do HID): a família compara com a propriedade do mesmo nome */
    return iok_value_equal(MSG(id, g_n[n].props, "objectForKey:", key), want);
}
static int match_dict(int n, id m) {
    if (!is_dict(m)) return 0;
    if (!in_plane(n, PL_SERVICE)) return 0;
    if (n == 0) return 0;                 /* a raiz não é um IOService */
    id keys = MSG0(id, m, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        if (!match_key(n, k, MSG(id, m, "objectForKey:", k))) return 0;
    }
    return 1;
}
int iok_node_matches(int n, id matching) { ensure(); return n >= 0 && n < g_nn && match_dict(n, matching); }

/* ================================================================ caminhos */
static int children(int parent, int p, int *out, int max) {
    int c = 0;
    for (int i = 1; i < g_nn && c < max; i++) if (g_n[i].par[p] == parent) out[c++] = i;
    return c;
}
static int comp_eq(int n, const char *s, size_t len) {
    size_t nl = strlen(g_n[n].name);
    if (nl == len && !strncmp(g_n[n].name, s, len)) return 1;
    if (g_n[n].loc[0]) {
        size_t ll = strlen(g_n[n].loc);
        if (nl + 1 + ll == len && !strncmp(g_n[n].name, s, nl) && s[nl] == '@' && !strncmp(g_n[n].loc, s + nl + 1, ll)) return 1;
    }
    return 0;
}
static int path_lookup(const char *path) {
    ensure();
    if (!path) return -1;
    const char *colon = 0;
    for (const char *q = path; *q && *q != '/'; q++) if (*q == ':') { colon = q; break; }
    if (!colon) return -1;
    char pl[32];
    size_t pn = (size_t)(colon - path);
    if (pn >= sizeof pl) return -1;
    memcpy(pl, path, pn);
    pl[pn] = 0;
    int p = plane_of(pl);
    if (p < 0) return -1;
    const char *s = colon + 1;
    if (*s != '/') return -1;
    int cur = path_root(p);
    while (*s == '/') s++;
    while (*s) {
        const char *e = s;
        while (*e && *e != '/') e++;
        int kids[IOK_MAXN], nk = children(cur, p, kids, IOK_MAXN), next = -1;
        for (int i = 0; i < nk; i++) if (comp_eq(kids[i], s, (size_t)(e - s))) { next = kids[i]; break; }
        if (next < 0) return -1;
        cur = next;
        s = e;
        while (*s == '/') s++;
    }
    return cur;
}
/* "Plano:/a/b" em out (cap bytes); 0 = sucesso */
static int path_of(int n, int p, char *out, size_t cap) {
    int chain[IOK_MAXN], depth = 0, root = path_root(p);
    if (!in_plane(n, p)) return -1;
    for (int c = n; c != root; c = g_n[c].par[p]) {
        if (c < 0 || depth >= IOK_MAXN) return -1;
        chain[depth++] = c;
    }
    size_t len = (size_t)snprintf(out, cap, "%s:", k_plane[p]);
    if (!depth && len + 1 < cap) { out[len++] = '/'; out[len] = 0; }
    for (int i = depth - 1; i >= 0 && len < cap; i--) {
        int c = chain[i];
        len += (size_t)snprintf(out + len, cap - len, g_n[c].loc[0] ? "/%s@%s" : "/%s", g_n[c].name, g_n[c].loc);
    }
    return len < cap ? 0 : -1;
}

/* ================================================================ iteradores */
#define IOK_MAXIT 32
typedef struct {
    int used;
    u32 refs;
    int plane, recursive, parents;
    int list[IOK_MAXN], n, pos, last, valid;
    int stk_parent[8], stk_pos[8], depth;
} iter_t;
static iter_t g_it[IOK_MAXIT];

static int iter_of(io_object_t h) {
    if ((h & 0xFFFF0000u) != 0x49540000u) return -1;
    int i = (int)(h & 0xFFFFu) - 1;
    return i >= 0 && i < IOK_MAXIT && g_it[i].used ? i : -1;
}
static void dfs(int from, int p, int *out, int *n) {
    int kids[IOK_MAXN], nk = children(from, p, kids, IOK_MAXN);
    for (int i = 0; i < nk && *n < IOK_MAXN; i++) { out[(*n)++] = kids[i]; dfs(kids[i], p, out, n); }
}
static void iter_fill(iter_t *t, int from) {
    t->n = 0;
    if (t->parents) {
        for (int c = g_n[from].par[t->plane]; c >= 0 && t->n < IOK_MAXN; c = t->recursive ? g_n[c].par[t->plane] : -1)
            t->list[t->n++] = c;
    } else if (t->recursive) dfs(from, t->plane, t->list, &t->n);
    else t->n = children(from, t->plane, t->list, IOK_MAXN);
    t->pos = 0;
    t->last = -1;
}
static io_object_t iter_new(int plane, int recursive, int parents, int from, const int *list, int n) {
    lock();
    int s = -1;
    for (int i = 0; i < IOK_MAXIT; i++) if (!g_it[i].used) { s = i; break; }
    if (s < 0) { unlock(); return 0; }
    iter_t *t = &g_it[s];
    memset(t, 0, sizeof *t);
    t->used = 1;
    t->refs = 1;
    t->plane = plane;
    t->recursive = recursive;
    t->parents = parents;
    t->valid = 1;
    if (list) { for (int i = 0; i < n && i < IOK_MAXN; i++) t->list[i] = list[i]; t->n = n < IOK_MAXN ? n : IOK_MAXN; t->last = -1; }
    else iter_fill(t, from);
    unlock();
    return 0x49540000u | (u32)(s + 1);
}

/* ================================================================ conexões e notificações */
#define IOK_MAXCONN 16
typedef struct { int used; u32 refs; int node; u32 type; id props; } conn_t;
static conn_t g_conn[IOK_MAXCONN];
static int conn_of(io_object_t h) {
    if ((h & 0xFFFF0000u) != 0x434E0000u) return -1;
    int i = (int)(h & 0xFFFFu) - 1;
    return i >= 0 && i < IOK_MAXCONN && g_conn[i].used ? i : -1;
}
static io_object_t conn_new(int node, u32 type) {
    lock();
    for (int i = 0; i < IOK_MAXCONN; i++) if (!g_conn[i].used) {
        g_conn[i].used = 1; g_conn[i].refs = 1; g_conn[i].node = node; g_conn[i].type = type; g_conn[i].props = 0;
        unlock();
        return 0x434E0000u | (u32)(i + 1);
    }
    unlock();
    return 0;
}
static void conn_free(int c) {
    lock();
    id p = g_conn[c].props;
    g_conn[c].used = 0;
    g_conn[c].props = 0;
    unlock();
    if (p) objc_release(p);
}

/* objeto de notificação de interesse (IOServiceAddInterestNotification, IORegisterForSystemPower) */
#define IOK_MAXNOTE 32
typedef struct { int used; u32 refs; int node; void *cb; void *ref; } note_t;
static note_t g_note[IOK_MAXNOTE];
static int note_of(io_object_t h) {
    if ((h & 0xFFFF0000u) != 0x4E540000u) return -1;
    int i = (int)(h & 0xFFFFu) - 1;
    return i >= 0 && i < IOK_MAXNOTE && g_note[i].used ? i : -1;
}
static io_object_t note_new(int node, void *cb, void *ref) {
    lock();
    for (int i = 0; i < IOK_MAXNOTE; i++) if (!g_note[i].used) {
        g_note[i].used = 1; g_note[i].refs = 1; g_note[i].node = node; g_note[i].cb = cb; g_note[i].ref = ref;
        unlock();
        return 0x4E540000u | (u32)(i + 1);
    }
    unlock();
    return 0;
}

/* ================================================================ IOObject */
/* MACH_PORT_NULL é aceito e não faz nada, como o mach_port_deallocate; um nome desconhecido dá KERN_INVALID_NAME */
IOReturn IOObjectRetain(io_object_t o) {
    int i;
    if (!o) return kIOReturnSuccess;
    if ((i = iok_node_of(o)) >= 0) { iok_node_retain(i); return kIOReturnSuccess; }
    lock();
    IOReturn r = kIOReturnSuccess;
    if ((i = iter_of(o)) >= 0) g_it[i].refs++;
    else if ((i = conn_of(o)) >= 0) g_conn[i].refs++;
    else if ((i = note_of(o)) >= 0) g_note[i].refs++;
    else r = IOK_KERN_INVALID_NAME;
    unlock();
    return r;
}
IOReturn IOObjectRelease(io_object_t o) {
    int i;
    if (!o) return kIOReturnSuccess;
    if ((i = iok_node_of(o)) >= 0) {
        u32 v = g_n[i].refs;
        while (v && !__sync_bool_compare_and_swap(&g_n[i].refs, v, v - 1)) v = g_n[i].refs;
        return kIOReturnSuccess;
    }
    if ((i = conn_of(o)) >= 0) {
        lock();
        int last = --g_conn[i].refs == 0;
        unlock();
        if (last) conn_free(i);
        return kIOReturnSuccess;
    }
    lock();
    IOReturn r = kIOReturnSuccess;
    if ((i = iter_of(o)) >= 0) { if (--g_it[i].refs == 0) g_it[i].used = 0; }
    else if ((i = note_of(o)) >= 0) { if (--g_note[i].refs == 0) g_note[i].used = 0; }
    else r = IOK_KERN_INVALID_NAME;
    unlock();
    return r;
}
u32 IOObjectGetRetainCount(io_object_t o) {
    int i;
    if ((i = iok_node_of(o)) >= 0) return g_n[i].refs + 1;
    if ((i = iter_of(o)) >= 0) return g_it[i].refs;
    if ((i = conn_of(o)) >= 0) return g_conn[i].refs;
    if ((i = note_of(o)) >= 0) return g_note[i].refs;
    return 0;
}
u32 IOObjectGetKernelRetainCount(io_object_t o) { return IOObjectGetRetainCount(o); }
u32 IOObjectGetUserRetainCount(io_object_t o) {
    int i = iok_node_of(o);
    return i >= 0 ? g_n[i].refs : IOObjectGetRetainCount(o);
}
u32 IOObjectIsEqualTo(io_object_t a, io_object_t b) { return a == b; }
static const char *class_of(io_object_t o) {
    int i;
    if ((i = iok_node_of(o)) >= 0) return g_n[i].cls[0];
    if (iter_of(o) >= 0) return "IOUserIterator";
    if (conn_of(o) >= 0) return "IOUserClient";
    if (note_of(o) >= 0) return "IOServiceUserNotification";
    return 0;
}
IOReturn IOObjectGetClass(io_object_t o, char *name) {
    if (!name) return kIOReturnBadArgument;
    const char *c = class_of(o);
    name[0] = 0;
    if (!c) return kIOReturnBadArgument;
    strncpy(name, c, 127);
    name[127] = 0;
    return kIOReturnSuccess;
}
id IOObjectCopyClass(io_object_t o) { const char *c = class_of(o); return c ? iok_str(c) : 0; }
id IOObjectCopySuperclassForClass(id cls) {
    const char *c = is_string(cls) ? cx_cstr(cls) : 0;
    if (!c) return 0;
    ensure();
    for (int i = 0; i < g_nn; i++)
        for (int k = 0; k < 6 && g_n[i].cls[k]; k++)
            if (!strcmp(g_n[i].cls[k], c)) return g_n[i].cls[k + 1] ? iok_str(g_n[i].cls[k + 1]) : 0;
    if (!strcmp(c, "IOUserIterator") || !strcmp(c, "IOUserClient")) return iok_str(!strcmp(c, "IOUserClient") ? "IOService" : "OSIterator");
    return 0;
}
/* as classes do registro são as do IOKit do kernel; a dona do bundle é a KPI do IOKit */
id IOObjectCopyBundleIdentifierForClass(id cls) {
    id sup = IOObjectCopySuperclassForClass(cls);
    int known = sup != 0 || (is_string(cls) && !strcmp(cx_cstr(cls), "OSObject"));
    if (sup) objc_release(sup);
    return known ? iok_str("com.apple.kpi.iokit") : 0;
}
u8 IOObjectConformsTo(io_object_t o, const char *name) {
    int i;
    if (!name) return 0;
    if ((i = iok_node_of(o)) >= 0) return (u8)iok_node_conforms(i, name);
    const char *c = class_of(o);
    if (!c) return 0;
    return !strcmp(c, name) || !strcmp(name, "OSObject") || (!strcmp(name, "OSIterator") && iter_of(o) >= 0) ||
           (!strcmp(name, "IOService") && conn_of(o) >= 0);
}

/* ================================================================ IOIterator */
io_object_t IOIteratorNext(io_object_t it) {
    lock();
    int i = iter_of(it);
    if (i < 0) { unlock(); return 0; }
    iter_t *t = &g_it[i];
    if (!t->valid || t->pos >= t->n) { unlock(); return 0; }
    int n = t->list[t->pos++];
    t->last = n;
    unlock();
    iok_node_retain(n);
    return g_n[n].h;
}
void IOIteratorReset(io_object_t it) {
    lock();
    int i = iter_of(it);
    if (i >= 0) { g_it[i].pos = 0; g_it[i].valid = 1; g_it[i].last = -1; }
    unlock();
}
u32 IOIteratorIsValid(io_object_t it) {
    int i = iter_of(it);
    return i >= 0 && g_it[i].valid;   /* o registro não muda: um iterador vivo nunca fica inválido */
}
/* entra na última entrada devolvida: o iterador passa a percorrer os filhos dela */
IOReturn IORegistryIteratorEnterEntry(io_object_t it) {
    lock();
    int i = iter_of(it);
    if (i < 0) { unlock(); return kIOReturnBadArgument; }
    iter_t *t = &g_it[i];
    if (t->last < 0 || t->depth >= 8 || t->parents) { unlock(); return kIOReturnNoDevice; }
    t->stk_parent[t->depth] = t->last;
    t->stk_pos[t->depth] = t->pos;
    t->depth++;
    iter_fill(t, t->last);
    unlock();
    return kIOReturnSuccess;
}
IOReturn IORegistryIteratorExitEntry(io_object_t it) {
    lock();
    int i = iter_of(it);
    if (i < 0) { unlock(); return kIOReturnBadArgument; }
    iter_t *t = &g_it[i];
    if (!t->depth) { unlock(); return kIOReturnNoDevice; }
    t->depth--;
    int parent = t->stk_parent[t->depth], pos = t->stk_pos[t->depth];
    int up = g_n[parent].par[t->plane];
    iter_fill(t, up < 0 ? 0 : up);
    t->pos = pos <= t->n ? pos : t->n;
    t->last = parent;
    unlock();
    return kIOReturnSuccess;
}

/* ================================================================ IORegistry */
#define kIORegistryIterateRecursively 1u
#define kIORegistryIterateParents     2u

io_object_t IORegistryGetRootEntry(u32 main) { (void)main; ensure(); iok_node_retain(0); return g_n[0].h; }
io_object_t IORegistryEntryFromPath(u32 main, const char *path) {
    (void)main;
    int n = path_lookup(path);
    if (n < 0) return 0;
    iok_node_retain(n);
    return g_n[n].h;
}
io_object_t IORegistryEntryCopyFromPath(u32 main, id path) {
    return is_string(path) ? IORegistryEntryFromPath(main, cx_cstr(path)) : 0;
}
IOReturn IORegistryCreateIterator(u32 main, const char *plane, u32 options, io_object_t *it) {
    (void)main;
    ensure();
    int p = plane_of(plane);
    if (!it) return kIOReturnBadArgument;
    *it = 0;
    if (p < 0) return kIOReturnBadArgument;
    *it = iter_new(p, (options & kIORegistryIterateRecursively) != 0, 0, 0, 0, 0);   /* a partir da raiz */
    return *it ? kIOReturnSuccess : kIOReturnNoResources;
}
IOReturn IORegistryEntryCreateIterator(io_object_t e, const char *plane, u32 options, io_object_t *it) {
    int n = iok_node_of(e), p = plane_of(plane);
    if (!it) return kIOReturnBadArgument;
    *it = 0;
    if (n < 0 || p < 0) return kIOReturnBadArgument;
    *it = iter_new(p, (options & kIORegistryIterateRecursively) != 0, (options & kIORegistryIterateParents) != 0, n, 0, 0);
    return *it ? kIOReturnSuccess : kIOReturnNoResources;
}
IOReturn IORegistryEntryGetChildIterator(io_object_t e, const char *plane, io_object_t *it) {
    return IORegistryEntryCreateIterator(e, plane, 0, it);
}
IOReturn IORegistryEntryGetParentIterator(io_object_t e, const char *plane, io_object_t *it) {
    return IORegistryEntryCreateIterator(e, plane, kIORegistryIterateParents, it);
}
IOReturn IORegistryEntryGetChildEntry(io_object_t e, const char *plane, io_object_t *child) {
    int n = iok_node_of(e), p = plane_of(plane), kids[IOK_MAXN];
    if (!child) return kIOReturnBadArgument;
    *child = 0;
    if (n < 0 || p < 0) return kIOReturnBadArgument;
    if (!children(n, p, kids, IOK_MAXN)) return kIOReturnNoDevice;
    iok_node_retain(kids[0]);
    *child = g_n[kids[0]].h;
    return kIOReturnSuccess;
}
IOReturn IORegistryEntryGetParentEntry(io_object_t e, const char *plane, io_object_t *parent) {
    int n = iok_node_of(e), p = plane_of(plane);
    if (!parent) return kIOReturnBadArgument;
    *parent = 0;
    if (n < 0 || p < 0) return kIOReturnBadArgument;
    int up = g_n[n].par[p];
    if (up < 0) return kIOReturnNoDevice;
    iok_node_retain(up);
    *parent = g_n[up].h;
    return kIOReturnSuccess;
}
IOReturn IORegistryEntryGetName(io_object_t e, char *name) {
    int n = iok_node_of(e);
    if (!name) return kIOReturnBadArgument;
    name[0] = 0;
    if (n < 0) return kIOReturnBadArgument;
    strncpy(name, g_n[n].name, 127);
    name[127] = 0;
    return kIOReturnSuccess;
}
IOReturn IORegistryEntryGetLocationInPlane(io_object_t e, const char *plane, char *location) {
    int n = iok_node_of(e), p = plane_of(plane);
    if (!location) return kIOReturnBadArgument;
    location[0] = 0;
    if (n < 0 || p < 0 || !in_plane(n, p)) return kIOReturnBadArgument;
    if (!g_n[n].loc[0]) return kIOReturnNotFound;
    strncpy(location, g_n[n].loc, 127);
    location[127] = 0;
    return kIOReturnSuccess;
}
IOReturn IORegistryEntryGetPath(io_object_t e, const char *plane, char *path) {
    int n = iok_node_of(e), p = plane_of(plane);
    if (!path) return kIOReturnBadArgument;
    path[0] = 0;
    if (n < 0 || p < 0) return kIOReturnBadArgument;
    return path_of(n, p, path, 512) == 0 ? kIOReturnSuccess : kIOReturnBadArgument;   /* io_string_t: 512 bytes */
}
id IORegistryEntryCopyPath(io_object_t e, const char *plane) {
    char buf[1024];
    int n = iok_node_of(e), p = plane_of(plane);
    if (n < 0 || p < 0 || path_of(n, p, buf, sizeof buf)) return 0;
    return iok_str(buf);
}
u32 IORegistryEntryInPlane(io_object_t e, const char *plane) {
    int n = iok_node_of(e), p = plane_of(plane);
    return n >= 0 && p >= 0 && in_plane(n, p);
}
IOReturn IORegistryEntryGetRegistryEntryID(io_object_t e, u64 *entry_id) {
    int n = iok_node_of(e);
    if (!entry_id) return kIOReturnBadArgument;
    *entry_id = 0;
    if (n < 0) return kIOReturnBadArgument;
    *entry_id = g_n[n].eid;
    return kIOReturnSuccess;
}
id IORegistryEntryCreateCFProperty(io_object_t e, id key, void *alloc, u32 options) {
    (void)alloc; (void)options;
    int n = iok_node_of(e);
    if (n < 0 || !key) return 0;
    id v = MSG(id, g_n[n].props, "objectForKey:", key);
    return v ? objc_retain(v) : 0;
}
IOReturn IORegistryEntryCreateCFProperties(io_object_t e, id *props, void *alloc, u32 options) {
    (void)alloc; (void)options;
    int n = iok_node_of(e);
    if (!props) return kIOReturnBadArgument;
    *props = 0;
    if (n < 0) return kIOReturnBadArgument;
    *props = MSG0(id, g_n[n].props, "mutableCopy");
    return *props ? kIOReturnSuccess : kIOReturnNoMemory;
}
id IORegistryEntrySearchCFProperty(io_object_t e, const char *plane, id key, void *alloc, u32 options) {
    int n = iok_node_of(e), p = plane_of(plane);
    if (n < 0 || p < 0 || !key) return 0;
    id v = MSG(id, g_n[n].props, "objectForKey:", key);
    if (v) return objc_retain(v);
    if (!(options & kIORegistryIterateRecursively)) return 0;
    if (options & kIORegistryIterateParents) {
        for (int c = g_n[n].par[p]; c >= 0; c = g_n[c].par[p])
            if ((v = MSG(id, g_n[c].props, "objectForKey:", key))) return objc_retain(v);
        return 0;
    }
    int list[IOK_MAXN], cnt = 0;
    dfs(n, p, list, &cnt);
    for (int i = 0; i < cnt; i++) if ((v = MSG(id, g_n[list[i]].props, "objectForKey:", key))) return objc_retain(v);
    (void)alloc;
    return 0;
}
/* a API antiga: copia os bytes de uma propriedade CFData/CFString (com o 0 final)/CFNumber (32 bits) */
IOReturn IORegistryEntryGetProperty(io_object_t e, const char *name, char *buffer, u32 *size) {
    int n = iok_node_of(e);
    if (!name || !size) return kIOReturnBadArgument;
    if (n < 0) return kIOReturnBadArgument;
    id v = dget(g_n[n].props, name);
    if (!v) return kIOReturnNotFound;
    u64 t = CFGetTypeID(v);
    const void *src = 0;
    u32 len = 0, num = 0;
    if (t == 20) { src = MSG0(const void *, v, "bytes"); len = (u32)MSG0(u64, v, "length"); }
    else if (t == 7) { src = cx_cstr(v); len = src ? (u32)strlen(src) + 1 : 0; }
    else if (t == 22 || t == 21) { int ok; num = (u32)iok_int_of(v, &ok); src = &num; len = 4; }
    else return kIOReturnBadArgument;
    if (!buffer || *size < len) { *size = len; return kIOReturnNoSpace; }
    if (len) memcpy(buffer, src, len);
    *size = len;
    return kIOReturnSuccess;
}
/* propriedades vêm do sistema: só o domínio de energia e o IOHIDSystem aceitam ajustes do usuário */
IOReturn IORegistryEntrySetCFProperty(io_object_t e, id key, id value) {
    int n = iok_node_of(e);
    if (n < 0 || !key) return kIOReturnBadArgument;
    if (!iok_node_conforms(n, "IOHIDSystem") && !iok_node_conforms(n, "IOHIDDevice")) return kIOReturnUnsupported;
    if (value) MSG(void, g_n[n].props, "setObject:forKey:", value, key);
    else MSG(void, g_n[n].props, "removeObjectForKey:", key);
    return kIOReturnSuccess;
}
IOReturn IORegistryEntrySetCFProperties(io_object_t e, id props) {
    if (!is_dict(props)) return kIOReturnBadArgument;
    id keys = MSG0(id, props, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        IOReturn r = IORegistryEntrySetCFProperty(e, k, MSG(id, props, "objectForKey:", k));
        if (r) return r;
    }
    return kIOReturnSuccess;
}

/* o enumerador antigo (iokitmig): um iterador recursivo do plano IOService que pula o que não conforma */
IOReturn IORegistryCreateEnumerator(u32 main, u32 *enumerator) {
    return IORegistryCreateIterator(main, "IOService", kIORegistryIterateRecursively, enumerator);
}
IOReturn IORegistryEnumeratorReset(u32 enumerator) {
    if (iter_of(enumerator) < 0) return kIOReturnBadArgument;
    IOIteratorReset(enumerator);
    return kIOReturnSuccess;
}
IOReturn IORegistryEnumeratorNextConforming(u32 enumerator, const char *name, u32 recursive) {
    (void)recursive;
    if (iter_of(enumerator) < 0) return kIOReturnBadArgument;
    for (;;) {
        io_object_t o = IOIteratorNext(enumerator);
        if (!o) return kIOReturnNoDevice;
        int ok = !name || IOObjectConformsTo(o, name);
        IOObjectRelease(o);
        if (ok) return kIOReturnSuccess;
    }
}
IOReturn IORegistryDisposeEnumerator(u32 enumerator) { return IOObjectRelease(enumerator); }

/* ================================================================ IOService: dicionários e busca */
static id matching_with(const char *key, id value) {
    id d = iok_dict();
    if (d && value) MSG(void, d, "setObject:forKey:", value, cx_str(key));
    return d;
}
id IOServiceMatching(const char *name) { return name ? matching_with("IOProviderClass", iok_str(name)) : 0; }
id IOBSDNameMatching(u32 main, u32 options, const char *name) { (void)main; (void)options; return name ? matching_with("BSD Name", iok_str(name)) : 0; }
id IORegistryEntryIDMatching(u64 entry_id) { return matching_with("IORegistryEntryID", iok_num((i64)entry_id)); }
id IOOpenFirmwarePathMatching(u32 main, u32 options, const char *path) {
    (void)main; (void)options;
    char buf[600];
    if (!path) return 0;
    snprintf(buf, sizeof buf, "IODeviceTree:%s", path);
    return matching_with("IOPathMatch", iok_str(buf));
}

/* serviços que casam, na ordem do plano IOService; a função consome uma referência do dicionário */
static int collect(id matching, int *out) {
    int n = 0, all[IOK_MAXN], cnt = 0;
    ensure();
    lazy_props(g_disp);
    dfs(0, PL_SERVICE, all, &cnt);
    for (int i = 0; i < cnt; i++) if (match_dict(all[i], matching)) out[n++] = all[i];
    return n;
}
IOReturn IOServiceGetMatchingServices(u32 main, id matching, io_object_t *existing) {
    (void)main;
    if (!existing) { if (matching) CFRelease(matching); return kIOReturnBadArgument; }
    *existing = 0;
    if (!matching) return kIOReturnBadArgument;
    int list[IOK_MAXN], n = collect(matching, list);
    CFRelease(matching);
    *existing = iter_new(PL_SERVICE, 0, 0, 0, list, n);
    return *existing ? kIOReturnSuccess : kIOReturnNoResources;
}
io_object_t IOServiceGetMatchingService(u32 main, id matching) {
    (void)main;
    if (!matching) return 0;
    int list[IOK_MAXN], n = collect(matching, list);
    CFRelease(matching);
    if (!n) return 0;
    iok_node_retain(list[0]);
    return g_n[list[0]].h;
}
IOReturn IOServiceMatchPropertyTable(io_object_t service, id matching, u8 *matches) {
    int n = iok_node_of(service);
    if (!matches) return kIOReturnBadArgument;
    *matches = 0;
    if (n < 0 || !is_dict(matching)) return kIOReturnBadArgument;
    *matches = (u8)match_dict(n, matching);
    return kIOReturnSuccess;
}

/* IONotificationPortRef: uma porta de recepção de verdade e a fonte do run loop. Nenhuma mensagem chega por ela,
 * porque o registro não muda depois de montado. */
typedef struct { u32 magic; u32 port; void *source; void *queue; } iok_port_t;
#define IOK_PORT_MAGIC 0x494F4E50u
typedef struct {
    long version; void *info;
    void *retain, *release, *copyDescription, *equal, *hash;
    void *schedule, *cancel;
    void (*perform)(void *info);
} iok_src_ctx_t;
static void port_perform(void *info) { (void)info; }
static iok_port_t *port_of(void *p) { iok_port_t *x = p; return x && x->magic == IOK_PORT_MAGIC ? x : 0; }

void *IONotificationPortCreate(u32 main) {
    (void)main;
    iok_port_t *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->magic = IOK_PORT_MAGIC;
    if (mach_port_allocate(mach_task_self(), 1 /* MACH_PORT_RIGHT_RECEIVE */, &p->port) != 0) p->port = 0;
    return p;
}
void IONotificationPortDestroy(void *port) {
    iok_port_t *p = port_of(port);
    if (!p) return;
    if (p->source) { CFRunLoopSourceInvalidate(p->source); CFRelease((id)p->source); }
    if (p->port) mach_port_deallocate(mach_task_self(), p->port);
    p->magic = 0;
    free(p);
}
void *IONotificationPortGetRunLoopSource(void *port) {
    iok_port_t *p = port_of(port);
    if (!p) return 0;
    if (!p->source) {
        iok_src_ctx_t c;
        memset(&c, 0, sizeof c);
        c.info = p;
        c.perform = port_perform;
        p->source = CFRunLoopSourceCreate(0, 0, &c);
    }
    return p->source;
}
u32 IONotificationPortGetMachPort(void *port) { iok_port_t *p = port_of(port); return p ? p->port : 0; }
void IONotificationPortSetDispatchQueue(void *port, void *queue) { iok_port_t *p = port_of(port); if (p) p->queue = queue; }
IOReturn IONotificationPortSetImportanceReceiver(void *port) { return port_of(port) ? kIOReturnSuccess : kIOReturnBadArgument; }
/* sem mensagens do IOKit no mOS: não há o que despachar */
void IODispatchCalloutFromMessage(void *unused, void *msg, void *reference) { (void)unused; (void)msg; (void)reference; }
void IODispatchCalloutFromCFMessage(void *port, void *msg, long size, void *info) { (void)port; (void)msg; (void)size; (void)info; }
IOReturn IOCreateReceivePort(u32 msg_type, u32 *recv_port) {
    (void)msg_type;
    if (!recv_port) return kIOReturnBadArgument;
    *recv_port = 0;
    return mach_port_allocate(mach_task_self(), 1, recv_port) == 0 ? kIOReturnSuccess : kIOReturnNoResources;
}

static int is_publish_type(const char *t) {
    return t && (!strcmp(t, "IOServicePublish") || !strcmp(t, "IOServiceFirstPublish") ||
                 !strcmp(t, "IOServiceMatched") || !strcmp(t, "IOServiceFirstMatch"));
}
static int is_known_type(const char *t) {
    return is_publish_type(t) || (t && (!strcmp(t, "IOServiceTerminate") || !strcmp(t, "IOServiceWillTerminate")));
}
/* publicação: o iterador já traz os serviços que existem (o app precisa esvaziá-lo para "armar" a notificação);
 * terminação: vazio, porque nada é removido */
IOReturn IOServiceAddMatchingNotification(void *port, const char *type, id matching, void *callback, void *ref, io_object_t *notification) {
    (void)callback; (void)ref;
    if (!notification) { if (matching) CFRelease(matching); return kIOReturnBadArgument; }
    *notification = 0;
    if (!matching) return kIOReturnBadArgument;
    if (!port_of(port) || !is_known_type(type)) { CFRelease(matching); return kIOReturnBadArgument; }
    int list[IOK_MAXN], n = is_publish_type(type) ? collect(matching, list) : 0;
    CFRelease(matching);
    *notification = iter_new(PL_SERVICE, 0, 0, 0, list, n);
    return *notification ? kIOReturnSuccess : kIOReturnNoResources;
}
IOReturn IOServiceAddNotification(u32 main, const char *type, id matching, u32 wake_port, uintptr_t ref, io_object_t *notification) {
    (void)main; (void)wake_port; (void)ref;
    if (!notification) { if (matching) CFRelease(matching); return kIOReturnBadArgument; }
    *notification = 0;
    if (!matching) return kIOReturnBadArgument;
    if (!is_known_type(type)) { CFRelease(matching); return kIOReturnBadArgument; }
    int list[IOK_MAXN], n = is_publish_type(type) ? collect(matching, list) : 0;
    CFRelease(matching);
    *notification = iter_new(PL_SERVICE, 0, 0, 0, list, n);
    return *notification ? kIOReturnSuccess : kIOReturnNoResources;
}
/* interesse geral: o objeto existe e é solto com IOObjectRelease; o serviço nunca manda mensagem (o mOS não
 * desliga dispositivos nem muda o estado de energia deles por baixo do processo) */
IOReturn IOServiceAddInterestNotification(void *port, io_object_t service, const char *type, void *callback, void *ref, io_object_t *notification) {
    int n = iok_node_of(service);
    if (!notification) return kIOReturnBadArgument;
    *notification = 0;
    if (n < 0 || !port_of(port) || !type) return kIOReturnBadArgument;
    *notification = note_new(n, callback, ref);
    return *notification ? kIOReturnSuccess : kIOReturnNoResources;
}

/* estado: tudo registrado e casado, nada ocupado */
#define kIOServiceRegisteredState 0x2u
#define kIOServiceMatchedState    0x4u
#define kIOServiceFirstPublishState 0x8u
#define kIOServiceFirstMatchState 0x10u
IOReturn IOServiceGetState(io_object_t service, u64 *state) {
    if (!state) return kIOReturnBadArgument;
    *state = 0;
    if (iok_node_of(service) < 0) return kIOReturnBadArgument;
    *state = kIOServiceRegisteredState | kIOServiceMatchedState | kIOServiceFirstPublishState | kIOServiceFirstMatchState;
    return kIOReturnSuccess;
}
IOReturn IOServiceGetBusyState(io_object_t service, u32 *busy) {
    if (!busy) return kIOReturnBadArgument;
    *busy = 0;
    return iok_node_of(service) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument;
}
IOReturn IOServiceGetBusyStateAndTime(io_object_t service, u64 *state, u32 *busy, u64 *accumulated) {
    if (accumulated) *accumulated = 0;
    if (busy) *busy = 0;
    IOReturn r = state ? IOServiceGetState(service, state) : (iok_node_of(service) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument);
    return r;
}
IOReturn IOServiceWaitQuiet(io_object_t service, void *wait_time) { (void)wait_time; return iok_node_of(service) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument; }
IOReturn IOKitGetBusyState(u32 main, u32 *busy) { (void)main; if (!busy) return kIOReturnBadArgument; *busy = 0; return kIOReturnSuccess; }
IOReturn IOKitWaitQuiet(u32 main, void *wait_time) { (void)main; (void)wait_time; return kIOReturnSuccess; }
IOReturn IOKitWaitQuietWithOptions(u32 main, void *wait_time, u32 options) { (void)main; (void)wait_time; (void)options; return kIOReturnSuccess; }
/* sem probe: os serviços daqui já estão casados e não há driver para sondar */
IOReturn IOServiceRequestProbe(io_object_t service, u32 options) { (void)options; return iok_node_of(service) >= 0 ? kIOReturnUnsupported : kIOReturnBadArgument; }
IOReturn IOServiceAuthorize(io_object_t service, u32 options) { (void)options; return iok_node_of(service) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument; }
/* o descritor de arquivo de um IOService (macOS 11+) só existe para user clients DriverKit */
int IOServiceOpenAsFileDescriptor(io_object_t service, int oflag) {
    (void)oflag;
    *__error() = iok_node_of(service) >= 0 ? 45 /* ENOTSUP */ : 22 /* EINVAL */;
    return -1;
}
IOReturn IOServiceOFPathToBSDName(u32 main, const char *of_path, char *bsd_name) {
    (void)main;
    char buf[600];
    if (!of_path || !bsd_name) return kIOReturnBadArgument;
    bsd_name[0] = 0;
    snprintf(buf, sizeof buf, "IODeviceTree:%s", of_path);
    int n = path_lookup(buf);
    if (n < 0) return kIOReturnBadArgument;
    int list[IOK_MAXN], cnt = 0;
    list[cnt++] = n;
    dfs(n, PL_SERVICE, list, &cnt);
    for (int i = 0; i < cnt; i++) {
        id b = dget(g_n[list[i]].props, "BSD Name");
        if (b) { strncpy(bsd_name, cx_cstr(b), 127); bsd_name[127] = 0; return kIOReturnSuccess; }
    }
    return kIOReturnBadArgument;
}

/* estado do sistema (SPI do macOS 13): os itens são publicados por daemons da Apple que o mOS não tem */
IOReturn IOServiceCopySystemStateNotificationService(u32 main, io_object_t *service) {
    (void)main;
    if (service) *service = 0;
    return kIOReturnUnsupported;
}
IOReturn IOServiceStateNotificationItemCreate(io_object_t service, id name, id schema) { (void)service; (void)name; (void)schema; return kIOReturnUnsupported; }
IOReturn IOServiceStateNotificationItemSet(io_object_t service, id name, id value) { (void)service; (void)name; (void)value; return kIOReturnUnsupported; }
id IOServiceStateNotificationItemCopy(io_object_t service, id name) { (void)service; (void)name; return 0; }

/* ================================================================ conexões (IOUserClient) */
/* só o IOHIDSystem (parâmetros do HID), o IOPMrootDomain (energia) e o framebuffer aceitam conexão; nenhum
 * driver de kernel/dev publica user client para o userland */
static int openable(int n) { return iok_node_conforms(n, "IOHIDSystem") || iok_node_conforms(n, "IOPMrootDomain") || iok_node_conforms(n, "IOFramebuffer"); }
IOReturn IOServiceOpen(io_object_t service, u32 owning_task, u32 type, io_object_t *connect) {
    (void)owning_task;
    int n = iok_node_of(service);
    if (!connect) return kIOReturnBadArgument;
    *connect = 0;
    if (n < 0) return kIOReturnBadArgument;
    if (!openable(n)) return kIOReturnUnsupported;
    *connect = conn_new(n, type);
    return *connect ? kIOReturnSuccess : kIOReturnNoResources;
}
IOReturn IOFramebufferOpen(io_object_t service, u32 owning_task, u32 type, io_object_t *connect) {
    return iok_node_conforms(iok_node_of(service), "IOFramebuffer") ? IOServiceOpen(service, owning_task, type, connect) : kIOReturnBadArgument;
}
IOReturn IOServiceClose(io_object_t connect) {
    int c = conn_of(connect);
    if (c < 0) return kIOReturnBadArgument;
    conn_free(c);
    return kIOReturnSuccess;
}
IOReturn IOConnectAddRef(io_object_t connect) { return conn_of(connect) >= 0 ? IOObjectRetain(connect) : kIOReturnBadArgument; }
IOReturn IOConnectRelease(io_object_t connect) { return conn_of(connect) >= 0 ? IOObjectRelease(connect) : kIOReturnBadArgument; }
IOReturn IOConnectGetService(io_object_t connect, io_object_t *service) {
    int c = conn_of(connect);
    if (!service) return kIOReturnBadArgument;
    *service = 0;
    if (c < 0) return kIOReturnBadArgument;
    iok_node_retain(g_conn[c].node);
    *service = g_n[g_conn[c].node].h;
    return kIOReturnSuccess;
}
int iok_connect_node(io_object_t connect) { int c = conn_of(connect); return c >= 0 ? g_conn[c].node : -1; }
IOReturn IOConnectAddClient(io_object_t connect, io_object_t client) {
    return conn_of(connect) >= 0 && conn_of(client) >= 0 ? kIOReturnUnsupported : kIOReturnBadArgument;
}
IOReturn IOConnectSetCFProperty(io_object_t connect, id name, id value) {
    int c = conn_of(connect);
    if (c < 0 || !is_string(name)) return kIOReturnBadArgument;
    if (!iok_node_conforms(g_conn[c].node, "IOHIDSystem")) return kIOReturnUnsupported;
    lock();
    if (!g_conn[c].props) g_conn[c].props = iok_dict();
    id p = g_conn[c].props;
    unlock();
    if (value) MSG(void, p, "setObject:forKey:", value, name);
    else MSG(void, p, "removeObjectForKey:", name);
    return kIOReturnSuccess;
}
IOReturn IOConnectSetCFProperties(io_object_t connect, id props) {
    if (conn_of(connect) < 0 || !is_dict(props)) return kIOReturnBadArgument;
    id keys = MSG0(id, props, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        IOReturn r = IOConnectSetCFProperty(connect, k, MSG(id, props, "objectForKey:", k));
        if (r) return r;
    }
    return kIOReturnSuccess;
}
/* o valor gravado por IOConnectSetCFProperty (iokit_hid.c lê os parâmetros do IOHIDSystem por aqui) */
id iok_connect_property(io_object_t connect, id name) {
    int c = conn_of(connect);
    return c >= 0 && g_conn[c].props && name ? MSG(id, g_conn[c].props, "objectForKey:", name) : 0;
}
IOReturn IOCompatibiltyNumber(io_object_t connect, u32 *number) {
    if (!number) return kIOReturnBadArgument;
    *number = 0;
    return conn_of(connect) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument;
}
/* nenhum user client daqui tem métodos externos nem traps */
static IOReturn no_method(io_object_t connect) { return conn_of(connect) >= 0 ? kIOReturnUnsupported : kIOReturnBadArgument; }
IOReturn IOConnectCallAsyncMethod(io_object_t connect, u32 selector, u32 wake, u64 *ref, u32 nref, const u64 *in, u32 nin,
                                  const void *sin, size_t sinl, u64 *out, u32 *nout, void *sout, size_t *soutl) {
    (void)selector; (void)wake; (void)ref; (void)nref; (void)in; (void)nin; (void)sin; (void)sinl; (void)out; (void)sout;
    if (nout) *nout = 0;
    if (soutl) *soutl = 0;
    return no_method(connect);
}
IOReturn IOConnectTrap0(io_object_t c, u32 i) { (void)i; return no_method(c); }
IOReturn IOConnectTrap1(io_object_t c, u32 i, uintptr_t a) { (void)i; (void)a; return no_method(c); }
IOReturn IOConnectTrap2(io_object_t c, u32 i, uintptr_t a, uintptr_t b) { (void)i; (void)a; (void)b; return no_method(c); }
IOReturn IOConnectTrap3(io_object_t c, u32 i, uintptr_t a, uintptr_t b, uintptr_t d) { (void)i; (void)a; (void)b; (void)d; return no_method(c); }
IOReturn IOConnectTrap4(io_object_t c, u32 i, uintptr_t a, uintptr_t b, uintptr_t d, uintptr_t e) { (void)i; (void)a; (void)b; (void)d; (void)e; return no_method(c); }
IOReturn IOConnectTrap5(io_object_t c, u32 i, uintptr_t a, uintptr_t b, uintptr_t d, uintptr_t e, uintptr_t f) {
    (void)i; (void)a; (void)b; (void)d; (void)e; (void)f; return no_method(c);
}
IOReturn IOConnectTrap6(io_object_t c, u32 i, uintptr_t a, uintptr_t b, uintptr_t d, uintptr_t e, uintptr_t f, uintptr_t g) {
    (void)i; (void)a; (void)b; (void)d; (void)e; (void)f; (void)g; return no_method(c);
}

/* ================================================================ energia do sistema (IORegisterForSystemPower) */
/* a conexão é com o IOPMrootDomain de verdade do registro; o mOS não suspende a máquina com processos de
 * usuário rodando, então nenhuma mensagem kIOMessageSystemWillSleep chega e o callback nunca é chamado */
io_object_t IORegisterForSystemPower(void *refcon, void **port_ref, void *callback, io_object_t *notifier) {
    if (port_ref) *port_ref = 0;
    if (notifier) *notifier = 0;
    if (!port_ref || !callback || !notifier) return 0;
    int pm = iok_node_by_class("IOPMrootDomain", 0);
    io_object_t conn = conn_new(pm, 0);
    if (!conn) return 0;
    *port_ref = IONotificationPortCreate(0);
    *notifier = note_new(pm, callback, refcon);
    if (!*port_ref || !*notifier) {
        if (*port_ref) IONotificationPortDestroy(*port_ref);
        if (*notifier) IOObjectRelease(*notifier);
        *port_ref = 0; *notifier = 0;
        IOServiceClose(conn);
        return 0;
    }
    return conn;
}
io_object_t IORegisterApp(void *refcon, io_object_t service, void **port_ref, void *callback, io_object_t *notifier) {
    if (port_ref) *port_ref = 0;
    if (notifier) *notifier = 0;
    int n = iok_node_of(service);
    if (n < 0 || !port_ref || !callback || !notifier) return 0;
    io_object_t conn = conn_new(n, 0);
    if (!conn) return 0;
    *port_ref = IONotificationPortCreate(0);
    *notifier = note_new(n, callback, refcon);
    return conn;
}
IOReturn IODeregisterForSystemPower(io_object_t *notifier) {
    if (!notifier) return kIOReturnBadArgument;
    IOReturn r = note_of(*notifier) >= 0 ? IOObjectRelease(*notifier) : kIOReturnBadArgument;
    *notifier = 0;
    return r;
}
IOReturn IODeregisterApp(io_object_t *notifier) { return IODeregisterForSystemPower(notifier); }
IOReturn IOAllowPowerChange(io_object_t kernel_port, intptr_t notification_id) {
    (void)notification_id;
    return conn_of(kernel_port) >= 0 ? kIOReturnSuccess : kIOReturnBadArgument;
}
IOReturn IOCancelPowerChange(io_object_t kernel_port, intptr_t notification_id) { return IOAllowPowerChange(kernel_port, notification_id); }

/* ================================================================ IOCatalogue: o mOS não carrega kexts */
IOReturn IOCatalogueSendData(u32 main, u32 flag, const char *buffer, u32 size) {
    (void)main; (void)flag; (void)buffer; (void)size;
    return geteuid() ? kIOReturnNotPrivileged : kIOReturnUnsupported;
}
IOReturn IOCatalogueTerminate(u32 main, u32 flag, const char *description) {
    (void)main; (void)flag; (void)description;
    return geteuid() ? kIOReturnNotPrivileged : kIOReturnUnsupported;
}
IOReturn IOCatalogueGetData(u32 main, u32 flag, char **buffer, u32 *size) {
    (void)main; (void)flag;
    if (buffer) *buffer = 0;
    if (size) *size = 0;
    return kIOReturnUnsupported;
}
IOReturn IOCatalogueModuleLoaded(u32 main, const char *name) {
    (void)main; (void)name;
    return geteuid() ? kIOReturnNotPrivileged : kIOReturnUnsupported;
}
IOReturn IOCatalogueReset(u32 main, u32 flag) {
    (void)main; (void)flag;
    return geteuid() ? kIOReturnNotPrivileged : kIOReturnUnsupported;
}

/* ================================================================ telas e aceleradores */
io_object_t IODisplayForFramebuffer(io_object_t framebuffer, u32 options) {
    (void)options;
    int fb = iok_node_of(framebuffer), kids[4];
    if (fb < 0 || !iok_node_conforms(fb, "IOFramebuffer") || !children(fb, PL_SERVICE, kids, 4)) return 0;
    iok_node_retain(kids[0]);
    return g_n[kids[0]].h;
}
static int display_node(io_object_t s) {
    int n = iok_node_of(s);
    if (n >= 0 && iok_node_conforms(n, "IOFramebuffer")) { int k[2]; n = children(n, PL_SERVICE, k, 2) ? k[0] : -1; }
    return n >= 0 && iok_node_conforms(n, "IODisplay") ? n : -1;
}
/* o mOS não controla a luz da tela: o brilho aparece fixo no máximo, e não muda */
IOReturn IODisplayCopyParameters(io_object_t service, u32 options, id *params) {
    (void)options;
    if (!params) return kIOReturnBadArgument;
    *params = 0;
    if (display_node(service) < 0) return kIOReturnBadArgument;
    id d = iok_dict(), b = iok_dict();
    dset(b, "min", iok_num(0));
    dset(b, "max", iok_num(1024));
    dset(b, "value", iok_num(1024));
    dset(d, "brightness", b);
    *params = d;
    return kIOReturnSuccess;
}
IOReturn IODisplayCopyFloatParameters(io_object_t service, u32 options, id *params) {
    (void)options;
    if (!params) return kIOReturnBadArgument;
    *params = 0;
    if (display_node(service) < 0) return kIOReturnBadArgument;
    id d = iok_dict();
    dset(d, "brightness", cx_num_d(1.0));
    *params = d;
    return kIOReturnSuccess;
}
IOReturn IODisplaySetParameters(io_object_t service, u32 options, id params) {
    (void)options; (void)params;
    return display_node(service) >= 0 ? kIOReturnUnsupported : kIOReturnBadArgument;
}
IOReturn IODisplayCommitParameters(io_object_t service, u32 options) {
    (void)options;
    return display_node(service) >= 0 ? kIOReturnUnsupported : kIOReturnBadArgument;
}
/* duas telas são a mesma quando fabricante, produto e número de série batem */
u8 IODisplayMatchDictionaries(id a, id b, u32 options) {
    (void)options;
    static const char *const keys[] = {"DisplayVendorID", "DisplayProductID", "DisplaySerialNumber"};
    if (!is_dict(a) || !is_dict(b)) return 0;
    for (int i = 0; i < 3; i++) {
        id x = dget(a, keys[i]), y = dget(b, keys[i]);
        if ((x || y) && !iok_value_equal(x, y)) return 0;
    }
    return 1;
}
id IOCreateDisplayInfoDictionary(io_object_t framebuffer, u32 options) { return IODisplayCreateInfoDictionary(framebuffer, options); }
/* sem acelerador gráfico publicado (o GPU do mOS fala com o Metal/OpenGL do libSystem, não com IOAccelerator) */
IOReturn IOAccelFindAccelerator(io_object_t framebuffer, io_object_t *accelerator, u32 *fb_index) {
    if (accelerator) *accelerator = 0;
    if (fb_index) *fb_index = 0;
    return iok_node_conforms(iok_node_of(framebuffer), "IOFramebuffer") ? kIOReturnNoDevice : kIOReturnBadArgument;
}
IOReturn IOAccelCreateSurface(io_object_t accelerator, u32 wid, u32 modebits, io_object_t *connect) {
    (void)accelerator; (void)wid; (void)modebits;
    if (connect) *connect = 0;
    return kIOReturnBadArgument;   /* nunca há um IOAccelerator válido para receber */
}
IOReturn IOI2CCopyInterfaceForID(id identifier, io_object_t *interface) {
    (void)identifier;
    if (interface) *interface = 0;
    return kIOReturnNotFound;      /* nenhum barramento I2C publicado (corpus2.c: IOFBGetI2CInterfaceCount = 0) */
}

/* ================================================================ IONetwork (IONetworkUserClient) */
/* as interfaces existem no registro, mas o kernel não tem o user client de estatísticas: abrir falha */
IOReturn IONetworkOpen(io_object_t obj, io_object_t *con) {
    if (con) *con = 0;
    int n = iok_node_of(obj);
    if (!con || n < 0 || !iok_node_conforms(n, "IONetworkInterface")) return kIOReturnBadArgument;
    return kIOReturnUnsupported;
}
IOReturn IONetworkClose(io_object_t con) { return IOServiceClose(con); }
IOReturn IONetworkWriteData(io_object_t con, u32 handle, u8 *src, u32 size) { (void)handle; (void)src; (void)size; return no_method(con); }
IOReturn IONetworkReadData(io_object_t con, u32 handle, u8 *dst, u32 *size) { (void)handle; (void)dst; if (size) *size = 0; return no_method(con); }
IOReturn IONetworkResetData(io_object_t con, u32 handle) { (void)handle; return no_method(con); }
IOReturn IONetworkGetDataCapacity(io_object_t con, u32 handle, u32 *capacity) { (void)handle; if (capacity) *capacity = 0; return no_method(con); }
IOReturn IONetworkGetDataHandle(io_object_t con, const char *name, u32 *handle) { (void)name; if (handle) *handle = 0; return no_method(con); }
IOReturn IONetworkGetPacketFiltersMask(io_object_t con, const char *group, u32 *mask, u32 options) { (void)group; (void)options; if (mask) *mask = 0; return no_method(con); }
IOReturn IONetworkSetPacketFiltersMask(io_object_t con, const char *group, u32 mask, u32 options) { (void)group; (void)mask; (void)options; return no_method(con); }

/* ================================================================ IODataQueue (fila circular em memória compartilhada) */
/* Layout de IODataQueueShared.h: {queueSize, head, tail} e as entradas {size, data[]} alinhadas a 4 bytes. Uma
 * entrada que não cabe no fim volta ao começo; quando ainda cabe um cabeçalho no fim, ele grava o tamanho como
 * marca de volta (o leitor que vê a entrada passar do fim também volta). Depois da fila vem o apêndice com a
 * mensagem de aviso (IODataQueueAppendix). */
typedef struct { u32 size; u8 data[4]; } dq_entry_t;
typedef struct { u32 queue_size; volatile u32 head, tail; dq_entry_t queue[1]; } dq_mem_t;
typedef struct { u32 bits, size, remote, local, voucher; i32 id; } dq_msgh_t;
typedef struct { u32 version; dq_msgh_t msgh; } dq_appendix_t;
#define DQ_HDR 4u
int mach_msg(void *msg, int option, u32 send_size, u32 rcv_size, u32 rcv_name, u32 timeout, u32 notify);

static u32 dq_align(u32 n) { return (n + 3u) & ~3u; }
static dq_appendix_t *dq_appendix(dq_mem_t *q) { return (dq_appendix_t *)((u8 *)q + 12 + q->queue_size); }
static dq_entry_t *dq_at(dq_mem_t *q, u32 off) { return (dq_entry_t *)((u8 *)q->queue + off); }

u8 IODataQueueDataAvailable(dq_mem_t *q) { return q && q->head != q->tail; }
dq_entry_t *IODataQueuePeek(dq_mem_t *q) {
    if (!q || q->head == q->tail) return 0;
    u32 head = q->head;
    dq_entry_t *e = dq_at(q, head);
    if (head + DQ_HDR > q->queue_size || head + DQ_HDR + e->size > q->queue_size) e = dq_at(q, 0);
    return e;
}
IOReturn IODataQueueDequeue(dq_mem_t *q, void *data, u32 *size) {
    if (!q) return kIOReturnBadArgument;
    if (q->head == q->tail) return kIOReturnUnderrun;
    u32 head = q->head;
    dq_entry_t *e = dq_at(q, head);
    if (head + DQ_HDR > q->queue_size || head + DQ_HDR + e->size > q->queue_size) { head = 0; e = dq_at(q, 0); }
    u32 len = e->size;
    if (data) {
        if (!size || *size < len) { if (size) *size = len; return kIOReturnNoSpace; }
        memcpy(data, e->data, len);
    }
    if (size) *size = len;
    __sync_synchronize();
    q->head = head + dq_align(DQ_HDR + len);
    return kIOReturnSuccess;
}
static void dq_notify(dq_mem_t *q) {
    dq_appendix_t *a = dq_appendix(q);
    if (!a->msgh.remote) return;
    dq_msgh_t m = a->msgh;
    mach_msg(&m, 0x11 /* MACH_SEND_MSG | MACH_SEND_TIMEOUT */, m.size ? m.size : (u32)sizeof m, 0, 0, 0, 0);
}
IOReturn IODataQueueEnqueue(dq_mem_t *q, void *data, u32 size) {
    if (!q || (!data && size)) return kIOReturnBadArgument;
    u32 need = dq_align(DQ_HDR + size), head = q->head, tail = q->tail;
    if (need > q->queue_size) return kIOReturnNoSpace;
    if (tail >= head) {
        if (tail + need <= q->queue_size) {
            dq_entry_t *e = dq_at(q, tail);
            e->size = size;
            if (size) memcpy(e->data, data, size);
            tail += need;
        } else if (head > need) {           /* volta ao começo; deixa a marca se o cabeçalho couber no fim */
            dq_entry_t *e = dq_at(q, 0);
            e->size = size;
            if (size) memcpy(e->data, data, size);
            if (tail + DQ_HDR <= q->queue_size) dq_at(q, tail)->size = size;
            tail = need;
        } else return kIOReturnNoSpace;
    } else {
        if (tail + need >= head) return kIOReturnNoSpace;
        dq_entry_t *e = dq_at(q, tail);
        e->size = size;
        if (size) memcpy(e->data, data, size);
        tail += need;
    }
    int was_empty = head == q->tail;
    __sync_synchronize();
    q->tail = tail;
    if (was_empty) dq_notify(q);
    return kIOReturnSuccess;
}
IOReturn IODataQueueSetNotificationPort(dq_mem_t *q, u32 port) {
    if (!q) return kIOReturnBadArgument;
    dq_appendix_t *a = dq_appendix(q);
    memset(&a->msgh, 0, sizeof a->msgh);
    a->version = 0;
    a->msgh.bits = 20;                 /* MACH_MSG_TYPE_COPY_SEND, sem porta local */
    a->msgh.size = (u32)sizeof a->msgh;
    a->msgh.remote = port;
    return kIOReturnSuccess;
}
u32 IODataQueueAllocateNotificationPort(void) {
    u32 p = 0;
    if (mach_port_allocate(mach_task_self(), 1, &p) != 0) return 0;
    return p;
}
IOReturn IODataQueueWaitForAvailableData(dq_mem_t *q, u32 port) {
    if (!q || !port) return kIOReturnBadArgument;
    if (q->head != q->tail) return kIOReturnSuccess;
    struct { dq_msgh_t h; u8 trailer[64]; } msg;
    memset(&msg, 0, sizeof msg);
    int r = mach_msg(&msg, 2 /* MACH_RCV_MSG */, 0, (u32)sizeof msg, port, 0, 0);
    return r == 0 ? kIOReturnSuccess : kIOReturnError;
}
