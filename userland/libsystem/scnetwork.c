/*
 * mOS — SystemConfiguration de rede: SCNetworkInterface, SCNetworkService, SCPreferences e as chaves kSC* que os apps
 * usam (stats, Firefox, Thunderbird, Blender, GIMP...). Interfaces vêm do kernel (netif.c: lo0 + en0, en1...); cada
 * placa vira um serviço com ID estável tirado do MAC. SCPreferences lê/grava o plist de preferências do sistema
 * (/Library/Preferences/SystemConfiguration/preferences.plist), com Lock/Commit/Apply.
 */
#include "foundation.h"
#include "libc.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cfconst_t;
#define K(var, text) \
    static cfconst_t var##_cs = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_cs;
K(kSCNetworkInterfaceTypeEthernet, "Ethernet") K(kSCNetworkInterfaceTypeIEEE80211, "IEEE80211")
K(kSCNetworkInterfaceTypeBluetooth, "Bluetooth") K(kSCNetworkInterfaceTypeWWAN, "WWAN") K(kSCNetworkInterfaceType6to4, "6to4")
K(kSCNetworkInterfaceTypeBond, "Bond") K(kSCNetworkInterfaceTypeBridge, "Bridge") K(kSCNetworkInterfaceTypeFireWire, "FireWire")
K(kSCNetworkInterfaceTypeIPSec, "IPSec") K(kSCNetworkInterfaceTypeIrDA, "IrDA") K(kSCNetworkInterfaceTypeL2TP, "L2TP")
K(kSCNetworkInterfaceTypeModem, "Modem") K(kSCNetworkInterfaceTypePPP, "PPP") K(kSCNetworkInterfaceTypePPTP, "PPTP")
K(kSCNetworkInterfaceTypeSerial, "Serial") K(kSCNetworkInterfaceTypeVLAN, "VLAN") K(kSCNetworkInterfaceTypeIPv4, "IPv4")
K(kSCPropNetEthernetMediaSubType, "MediaSubType") K(kSCPropNetEthernetMediaOptions, "MediaOptions") K(kSCPropNetEthernetMTU, "MTU")
K(kSCEntNetDNS, "DNS") K(kSCEntNetAirPort, "AirPort") K(kSCEntNetEthernet, "Ethernet") K(kSCEntNetLink, "Link")
K(kSCEntNetProxies, "Proxies") K(kSCEntNetDHCP, "DHCP") K(kSCEntNetPPP, "PPP") K(kSCEntNetSMB, "SMB")
K(kSCDynamicStoreDomainSetup, "Setup:") K(kSCDynamicStoreDomainFile, "File:") K(kSCDynamicStoreDomainPlugin, "Plugin:")
K(kSCDynamicStoreDomainPrefs, "Prefs:")
K(kSCCompAnyRegex, "[^/]+") K(kSCCompNetwork, "Network") K(kSCCompGlobal, "Global") K(kSCCompService, "Service")
K(kSCCompInterface, "Interface") K(kSCCompSystem, "System") K(kSCCompUsers, "Users") K(kSCCompHostNames, "HostNames")
K(kSCPropNetProxiesGopherEnable, "GopherEnable") K(kSCPropNetProxiesGopherPort, "GopherPort")
K(kSCPropNetProxiesGopherProxy, "GopherProxy") K(kSCPropNetProxiesFTPPassive, "FTPPassive")
K(kSCPropNetProxiesRTSPEnable, "RTSPEnable") K(kSCPropNetProxiesRTSPPort, "RTSPPort") K(kSCPropNetProxiesRTSPProxy, "RTSPProxy")
K(kSCPropNetProxiesProxyAutoConfigJavaScript, "ProxyAutoConfigJavaScript")
K(kSCPropNetDNSServerAddresses, "ServerAddresses") K(kSCPropNetDNSSearchDomains, "SearchDomains")
K(kSCPropNetDNSDomainName, "DomainName") K(kSCPropNetDNSServerPort, "ServerPort")
K(kSCPropNetIPv4Addresses, "Addresses") K(kSCPropNetIPv4SubnetMasks, "SubnetMasks") K(kSCPropNetIPv4Router, "Router")
K(kSCPropNetIPv4ConfigMethod, "ConfigMethod") K(kSCValNetIPv4ConfigMethodDHCP, "DHCP")
K(kSCPropNetIPv6Addresses, "Addresses6") K(kSCPropNetIPv6Router, "Router6") K(kSCPropNetIPv6PrefixLength, "PrefixLength6")
K(kSCDynamicStoreKeyConsoleUser_s, "State:/Users/ConsoleUser")
K(kSCPropInterfaceName, "InterfaceName") K(kSCPropNetInterfaceType, "Type") K(kSCPropNetInterfaceDeviceName, "DeviceName")
K(kSCPropNetInterfaceHardware, "Hardware") K(kSCPropUserDefinedName, "UserDefinedName")
K(kSCPropNetLinkActive, "Active") K(kSCPropNetServiceOrder, "ServiceOrder")
K(kSCPrefNetworkServices, "NetworkServices") K(kSCPrefSets, "Sets") K(kSCPrefCurrentSet, "CurrentSet") K(kSCPrefSystem, "System")

typedef struct {
    char bsd[16]; char driver[48]; unsigned index, flags; int loopback, wifi, link, active;
    unsigned char mac[6]; unsigned ip, mask; unsigned char ll6[16], global6[16]; int has_ll6, has_g6, prefix6;
    unsigned long long rx_bytes, tx_bytes, rx_packets, tx_packets;
} cx_netif_t;                                              /* netif.c */
int cx_netif_list(cx_netif_t *out, int max);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id cx_plist_parse(const u8 *b, u64 n);

#define CLASS(N) static cx_class_t N##_c, N##_m;
CLASS(MOSSCNetworkInterface) CLASS(MOSSCNetworkService) CLASS(MOSSCPreferences) CLASS(MOSSCNetworkSet)
CLASS(MOSSCNetworkProtocol)
typedef struct { cx_class_t *isa; cx_netif_t f; } MOSSCNetworkInterface_t;
typedef struct { cx_class_t *isa; id iface; char sid[40]; char name[64]; int enabled; id prefs; } MOSSCNetworkService_t;
typedef struct {
    cx_class_t *isa; id name, prefs_id; id dict; int locked, dirty; char path[256];
    void (*callout)(void *prefs, u32 type, void *info); void *info; void *queue; int scheduled;
} MOSSCPreferences_t;
typedef struct { cx_class_t *isa; id service; char type[16]; } MOSSCNetworkProtocol_t;
void _SCErrorSet(int error);                                   /* sysconfig.c */
#define kSCStatusFailed 1001
#define kSCStatusInvalidArgument 1002
#define kSCStatusNoKey 1004
#define kSCStatusKeyExists 1005
#define kSCStatusNoPrefsSession 3001
static u8 sc_fail(int status) { _SCErrorSet(status); return 0; }
#define IF(o) ((MOSSCNetworkInterface_t *)(o))
#define SV(o) ((MOSSCNetworkService_t *)(o))
#define PF(o) ((MOSSCPreferences_t *)(o))
#define PR(o) ((MOSSCNetworkProtocol_t *)(o))
static id cls(const char *n) { return (id)(void *)cx_class_named(n); }
static int sc_ready;

static void sc_init(void);
static id iface_new(const cx_netif_t *f) {
    sc_init();
    id o = cx_alloc_instance(&MOSSCNetworkInterface_c);
    IF(o)->f = *f;
    return o;
}
static id all_ifaces(int skip_loop) {
    cx_netif_t f[9];
    int n = cx_netif_list(f, 9);
    id a = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    for (int i = 0; i < n; i++) {
        if (skip_loop && f[i].loopback) continue;
        id o = iface_new(&f[i]);
        MSG(void, a, "addObject:", o);
        objc_release(o);
    }
    return a;
}
static int is_iface(void *i) { return i && object_getClass((id)i) == &MOSSCNetworkInterface_c; }
id SCNetworkInterfaceCopyAll(void) { return all_ifaces(1); }      /* o macOS não lista o lo0 */
unsigned long SCNetworkInterfaceGetTypeID(void) { sc_init(); return (unsigned long)(void *)&MOSSCNetworkInterface_c; }
id SCNetworkInterfaceGetBSDName(void *i) { return is_iface(i) ? objc_autorelease(cx_str(IF(i)->f.bsd)) : 0; }
id SCNetworkInterfaceGetInterfaceType(void *i) {
    if (!is_iface(i)) return 0;
    return IF(i)->f.wifi ? (id)kSCNetworkInterfaceTypeIEEE80211 : (id)kSCNetworkInterfaceTypeEthernet;
}
id SCNetworkInterfaceGetLocalizedDisplayName(void *i) {
    if (!is_iface(i)) return 0;
    return objc_autorelease(cx_str(IF(i)->f.wifi ? "Wi-Fi" : IF(i)->f.loopback ? "Loopback" : "Ethernet"));
}
id SCNetworkInterfaceGetHardwareAddressString(void *i) {
    if (!is_iface(i) || IF(i)->f.loopback) return 0;
    char b[18];
    static const char h[] = "0123456789abcdef";
    for (int k = 0; k < 6; k++) { b[3 * k] = h[IF(i)->f.mac[k] >> 4]; b[3 * k + 1] = h[IF(i)->f.mac[k] & 15]; b[3 * k + 2] = k < 5 ? ':' : 0; }
    return objc_autorelease(cx_str(b));
}
id SCNetworkInterfaceGetInterface(void *i) { (void)i; return 0; }                /* nenhuma camada por baixo (sem PPP/VLAN) */
id SCNetworkInterfaceGetSupportedInterfaceTypes(void *i) { (void)i; return 0; }
id SCNetworkInterfaceGetSupportedProtocolTypes(void *i) {
    if (!is_iface(i)) return 0;
    id a = MSG0(id, cls("NSMutableArray"), "array");
    const char *p[] = {"DNS", "IPv4", "IPv6", "Proxies", "SMB"};
    for (int k = 0; k < 5; k++) MSG(void, a, "addObject:", cx_str(p[k]));
    return a;
}
static id if_config(void *i, const char *ext, id set, int write);
id SCNetworkInterfaceGetConfiguration(void *i) { return if_config(i, "", 0, 0); }
u8 SCNetworkInterfaceCopyMTU(void *i, int *cur, int *min, int *max) {
    if (!is_iface(i)) return 0;
    if (cur) *cur = IF(i)->f.loopback ? 16384 : 1500;
    if (min) *min = 1280;
    if (max) *max = IF(i)->f.loopback ? 16384 : 1500;
    return 1;
}
static id media_dict(const char *sub, int full) {
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    MSG(void, d, "setObject:forKey:", cx_str(sub), (id)kSCPropNetEthernetMediaSubType);
    id o = MSG0(id, cls("NSMutableArray"), "array");
    if (full) MSG(void, o, "addObject:", cx_str("full-duplex"));
    MSG(void, d, "setObject:forKey:", o, (id)kSCPropNetEthernetMediaOptions);
    return d;
}
/* mídia: o autoselect é o atual; o ativo é o que a placa negociou (com link) */
u8 SCNetworkInterfaceCopyMediaOptions(void *i, id *current, id *active, id *available, u8 filter) {
    (void)filter;
    if (!is_iface(i) || IF(i)->f.loopback) return 0;
    if (current) *current = objc_retain(media_dict("autoselect", 0));
    if (active) *active = IF(i)->f.link ? objc_retain(media_dict(IF(i)->f.wifi ? "autoselect" : "1000baseT", 1)) : 0;
    if (available) {
        id a = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
        MSG(void, a, "addObject:", media_dict("autoselect", 0));
        if (!IF(i)->f.wifi) {
            const char *s[] = {"10baseT/UTP", "100baseTX", "1000baseT"};
            for (int k = 0; k < 3; k++) { MSG(void, a, "addObject:", media_dict(s[k], 0)); MSG(void, a, "addObject:", media_dict(s[k], 1)); }
        }
        *available = a;
    }
    return 1;
}
id SCNetworkInterfaceCopyMediaSubTypes(id available) {
    id out = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    u64 n = available ? MSG0(u64, available, "count") : 0;
    for (u64 k = 0; k < n; k++) {
        id s = MSG(id, MSG(id, available, "objectAtIndex:", k), "objectForKey:", (id)kSCPropNetEthernetMediaSubType);
        if (s && !MSG(BOOL, out, "containsObject:", s)) MSG(void, out, "addObject:", s);
    }
    return out;
}

/* ---- serviços: um por placa */
static id service_new(id iface) {
    id s = cx_alloc_instance(&MOSSCNetworkService_c);
    SV(s)->iface = objc_retain(iface);
    const unsigned char *m = IF(iface)->f.mac;
    /* ID estável: formato de UUID com um prefixo fixo, o índice e o MAC da placa (o mesmo a cada boot) */
    static const char h[] = "0123456789ABCDEF";
    unsigned char u[16] = {0x6d, 0x4f, 0x53, 0x00, 0x00, 0x00, 0x40, 0x00, 0x80, 0x00, m[0], m[1], m[2], m[3], m[4], m[5]};
    u[5] = (unsigned char)IF(iface)->f.index;
    int k = 0;
    for (int b = 0; b < 16; b++) {
        if (b == 4 || b == 6 || b == 8 || b == 10) SV(s)->sid[k++] = '-';
        SV(s)->sid[k++] = h[u[b] >> 4]; SV(s)->sid[k++] = h[u[b] & 15];
    }
    SV(s)->sid[k] = 0;
    strcpy(SV(s)->name, IF(iface)->f.wifi ? "Wi-Fi" : "Ethernet");
    SV(s)->enabled = 1;
    return s;
}
static void svc_apply_prefs(id s, void *prefs);
id SCNetworkServiceCopyAll(void *prefs) {
    sc_init();
    id ifs = all_ifaces(1);
    id out = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    u64 n = MSG0(u64, ifs, "count");
    int eth = 0, wifi = 0;
    for (u64 k = 0; k < n; k++) {
        id s = service_new(MSG(id, ifs, "objectAtIndex:", k));
        /* nomes repetidos ganham número, como no Ajustes */
        int *c = IF(SV(s)->iface)->f.wifi ? &wifi : &eth;
        if ((*c)++) { char b[64]; snprintf(b, sizeof b, "%s %d", SV(s)->name, *c); strcpy(SV(s)->name, b); }
        svc_apply_prefs(s, prefs);
        MSG(void, out, "addObject:", s);
        objc_release(s);
    }
    objc_release(ifs);
    return out;
}
static int is_svc(void *s) { return s && object_getClass((id)s) == &MOSSCNetworkService_c; }
id SCNetworkServiceGetInterface(void *s) { return is_svc(s) ? SV(s)->iface : 0; }
id SCNetworkServiceGetServiceID(void *s) { return is_svc(s) ? objc_autorelease(cx_str(SV(s)->sid)) : 0; }
id SCNetworkServiceGetName(void *s) { return is_svc(s) ? objc_autorelease(cx_str(SV(s)->name)) : 0; }
u8 SCNetworkServiceGetEnabled(void *s) { return is_svc(s) && SV(s)->enabled; }
unsigned long SCNetworkServiceGetTypeID(void) { sc_init(); return (unsigned long)(void *)&MOSSCNetworkService_c; }
id SCNetworkServiceCopy(void *prefs, id sid) {
    id all = SCNetworkServiceCopyAll(prefs), found = 0;
    u64 n = MSG0(u64, all, "count");
    for (u64 k = 0; k < n && !found; k++) {
        id s = MSG(id, all, "objectAtIndex:", k);
        if (sid && !strcmp(SV(s)->sid, cx_cstr(sid))) found = objc_retain(s);
    }
    objc_release(all);
    return found;
}

/* ---- SCPreferences */
static const char *PREFS = "/Library/Preferences/SystemConfiguration/preferences.plist";
id SCPreferencesCreate(void *alloc, id name, id prefs_id) {
    (void)alloc;
    sc_init();
    id p = cx_alloc_instance(&MOSSCPreferences_c);
    PF(p)->name = objc_retain(name);
    PF(p)->prefs_id = objc_retain(prefs_id);
    const char *path = prefs_id ? cx_cstr(prefs_id) : 0;
    snprintf(PF(p)->path, sizeof PF(p)->path, "%s", path && path[0] == '/' ? path : PREFS);
    id url = MSG(id, cls("NSURL"), "fileURLWithPath:", cx_str(PF(p)->path));
    id data = MSG(id, cls("NSData"), "dataWithContentsOfURL:", url);
    id d = data ? cx_plist_parse(MSG0(const u8 *, data, "bytes"), MSG0(u64, data, "length")) : 0;
    PF(p)->dict = d && MSG(BOOL, d, "isKindOfClass:", cls("NSDictionary")) ? MSG0(id, d, "mutableCopy")
                                                                             : MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    return p;
}
id SCPreferencesCreateWithAuthorization(void *alloc, id name, id prefs_id, void *auth) { (void)auth; return SCPreferencesCreate(alloc, name, prefs_id); }
/* as opções (kSCPreferencesOptionChangeNetworkSet, kSCPreferencesOptionRemoveWhenEmpty...) não mudam a leitura */
id SCPreferencesCreateWithOptions(void *alloc, id name, id prefs_id, void *auth, id options) { (void)auth; (void)options; return SCPreferencesCreate(alloc, name, prefs_id); }
static int is_pref(void *p) { return p && object_getClass((id)p) == &MOSSCPreferences_c; }
unsigned long SCPreferencesGetTypeID(void) { sc_init(); return (unsigned long)(void *)&MOSSCPreferences_c; }
id SCPreferencesGetValue(void *p, id key) { return is_pref(p) && key ? MSG(id, PF(p)->dict, "objectForKey:", key) : 0; }
id SCPreferencesCopyKeyList(void *p) { return is_pref(p) ? objc_retain(MSG0(id, PF(p)->dict, "allKeys")) : 0; }
u8 SCPreferencesSetValue(void *p, id key, id v) { if (!is_pref(p) || !key || !v) return 0; MSG(void, PF(p)->dict, "setObject:forKey:", v, key); PF(p)->dirty = 1; return 1; }
u8 SCPreferencesAddValue(void *p, id key, id v) { if (!is_pref(p) || !key || SCPreferencesGetValue(p, key)) return 0; return SCPreferencesSetValue(p, key, v); }
u8 SCPreferencesRemoveValue(void *p, id key) { if (!is_pref(p) || !key || !SCPreferencesGetValue(p, key)) return 0; MSG(void, PF(p)->dict, "removeObjectForKey:", key); PF(p)->dirty = 1; return 1; }
u8 SCPreferencesLock(void *p, u8 wait) { (void)wait; if (!is_pref(p) || PF(p)->locked) return 0; PF(p)->locked = 1; return 1; }
u8 SCPreferencesUnlock(void *p) { if (!is_pref(p) || !PF(p)->locked) return 0; PF(p)->locked = 0; return 1; }
/* aviso de commit/apply ao callback do SCPreferencesSetCallback: pela fila (SetDispatchQueue) ou, com run loop,
 * na hora (o processo que muda é o único que o mOS avisa: não há outro escritor do preferences.plist) */
static void pref_notify(void *p, u32 type);
u8 SCPreferencesCommitChanges(void *p) {
    if (!is_pref(p)) return 0;
    if (!PF(p)->dirty) return 1;
    id url = MSG(id, cls("NSURL"), "fileURLWithPath:", cx_str(PF(p)->path));
    id data = MSG(id, cls("NSPropertyListSerialization"), "dataWithPropertyList:format:options:error:", PF(p)->dict, (u64)100, (u64)0, (id *)0);
    u8 ok = data && MSG(BOOL, data, "writeToURL:atomically:", url, (BOOL)YES);
    if (ok) { PF(p)->dirty = 0; pref_notify(p, 1); }               /* kSCPreferencesNotificationCommit */
    return ok;
}
u8 SCPreferencesApplyChanges(void *p) { if (!is_pref(p)) return 0; pref_notify(p, 2); return 1; }   /* o configd relê o arquivo; não há outro estado */
void SCPreferencesSynchronize(void *p) { (void)p; }
id SCPreferencesGetSignature(void *p) {
    if (!is_pref(p)) return 0;
    char b[64]; snprintf(b, sizeof b, "%lx", (unsigned long)MSG0(u64, PF(p)->dict, "hash"));
    return MSG(id, cls("NSData"), "dataWithBytes:length:", b, (u64)strlen(b));
}

static void svc_dealloc(id s, SEL c) { objc_release(SV(s)->iface); objc_release(SV(s)->prefs); IMP sup = cx_lookup(cx_class_named("NSObject"), c); if (sup) ((void (*)(id, SEL))sup)(s, c); }
static void pref_dealloc(id s, SEL c) {
    objc_release(PF(s)->name); objc_release(PF(s)->prefs_id); objc_release(PF(s)->dict);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c); if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static void proto_dealloc(id s, SEL c) { objc_release(PR(s)->service); IMP sup = cx_lookup(cx_class_named("NSObject"), c); if (sup) ((void (*)(id, SEL))sup)(s, c); }
static void sc_init(void) {
    if (sc_ready) return;
    sc_ready = 1;
    cx_class_t *ob = cx_class_named("NSObject");
    cx_define_class(&MOSSCNetworkInterface_c, &MOSSCNetworkInterface_m, "MOSSCNetworkInterface", ob, (u32)(sizeof(MOSSCNetworkInterface_t) - 8));
    cx_define_class(&MOSSCNetworkService_c, &MOSSCNetworkService_m, "MOSSCNetworkService", ob, (u32)(sizeof(MOSSCNetworkService_t) - 8));
    cx_define_class(&MOSSCPreferences_c, &MOSSCPreferences_m, "MOSSCPreferences", ob, (u32)(sizeof(MOSSCPreferences_t) - 8));
    cx_add_method(&MOSSCNetworkService_c, "dealloc", (void *)svc_dealloc);
    cx_add_method(&MOSSCPreferences_c, "dealloc", (void *)pref_dealloc);
    cx_define_class(&MOSSCNetworkSet_c, &MOSSCNetworkSet_m, "MOSSCNetworkSet", ob, 8);
    cx_define_class(&MOSSCNetworkProtocol_c, &MOSSCNetworkProtocol_m, "MOSSCNetworkProtocol", ob, (u32)(sizeof(MOSSCNetworkProtocol_t) - 8));
    cx_add_method(&MOSSCNetworkProtocol_c, "dealloc", (void *)proto_dealloc);
}
/* conjuntos de rede ("locais" do Ajustes): o mOS tem um, o Automático, com todos os serviços */
static int is_set(void *s) { return s && object_getClass((id)s) == &MOSSCNetworkSet_c; }
id SCNetworkSetCopyCurrent(void *prefs) { (void)prefs; sc_init(); return cx_alloc_instance(&MOSSCNetworkSet_c); }
id SCNetworkSetCopyAll(void *prefs) {
    id s = SCNetworkSetCopyCurrent(prefs);
    id a = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    MSG(void, a, "addObject:", s);
    objc_release(s);
    return a;
}
id SCNetworkSetCopyServices(void *set) { return is_set(set) ? SCNetworkServiceCopyAll(0) : 0; }
id SCNetworkSetGetName(void *set) { return is_set(set) ? objc_autorelease(cx_str("Automático")) : 0; }
id SCNetworkSetGetSetID(void *set) { return is_set(set) ? objc_autorelease(cx_str("6D4F5300-0000-4000-8000-000000000001")) : 0; }
id SCNetworkSetGetServiceOrder(void *set) {
    if (!is_set(set)) return 0;
    id svcs = SCNetworkServiceCopyAll(0), ids = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = MSG0(u64, svcs, "count");
    for (u64 k = 0; k < n; k++) { id sv = MSG(id, svcs, "objectAtIndex:", k); MSG(void, ids, "addObject:", SCNetworkServiceGetServiceID(sv)); }
    objc_release(svcs);
    return ids;
}
u8 SCNetworkSetContainsInterface(void *set, void *iface) { (void)iface; return is_set(set); }
unsigned long SCNetworkSetGetTypeID(void) { sc_init(); return (unsigned long)(void *)&MOSSCNetworkSet_c; }
/* chaves e informações do configd */
id SCDynamicStoreKeyCreateConsoleUser(void *alloc) { (void)alloc; return objc_retain((id)kSCDynamicStoreKeyConsoleUser_s); }
id SCDynamicStoreCopyDHCPInfo(void *store, id service) { (void)store; (void)service; return 0; }   /* sem o lease do DHCP no espaço do app */
id DHCPInfoGetOptionData(id info, u8 code) { (void)code; return info ? MSG(id, info, "objectForKey:", cx_str("Option")) : 0; }
id DHCPInfoGetLeaseStartTime(id info) { (void)info; return 0; }
id DHCPInfoGetLeaseExpirationTime(id info) { (void)info; return 0; }
/* conexões PPP/VPN do SystemConfiguration: o mOS não tem serviço desse tipo */
void *SCNetworkConnectionCreateWithServiceID(void *alloc, id sid, void *cb, void *ctx) { (void)alloc; (void)sid; (void)cb; (void)ctx; return 0; }
u8 SCNetworkConnectionCopyUserPreferences(id opts, id *sid, id *uopts) { (void)opts; if (sid) *sid = 0; if (uopts) *uopts = 0; return 0; }

/* ================================================================ API pública que faltava (SCPreferencesPath.h,
 * SCPreferences.h, SCPreferencesSetSpecific.h, SCNetworkConfiguration.h, SCNetworkConnection.h, SCNetwork.h) */
static id mdict(void) { return MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init"); }
static int is_dict(id o) { return o && MSG(BOOL, o, "isKindOfClass:", cls("NSDictionary")); }

/* ---- caminhos do SCPreferences: "/a/b/c" desce pelos dicionários; um nó {"__LINK__": "/x/y"} é um link
 * (kSCResvLink) e é seguido nos componentes do meio e, em GetValue, no último */
static id pf_link_of(id node) { id l = is_dict(node) ? MSG(id, node, "objectForKey:", cx_str("__LINK__")) : 0; return l && cx_is_str(l) ? l : 0; }
static int pf_comp(const char **pp, char *out, size_t cap) {
    const char *p = *pp;
    while (*p == '/') p++;
    if (!*p) { *pp = p; return 0; }
    const char *e = strchr(p, '/');
    size_t l = e ? (size_t)(e - p) : strlen(p);
    if (l >= cap) return -1;
    memcpy(out, p, l); out[l] = 0;
    *pp = p + l;
    return 1;
}
static id pf_get(id root, const char *path, int follow_last, int depth) {
    if (!path || path[0] != '/' || depth > 8) return 0;
    id cur = root;
    char comp[128];
    const char *p = path;
    int r;
    while ((r = pf_comp(&p, comp, sizeof comp)) > 0) {
        if (!is_dict(cur)) return 0;
        cur = MSG(id, cur, "objectForKey:", cx_str(comp));
        while (*p == '/') p++;
        id lk = (*p || follow_last) ? pf_link_of(cur) : 0;
        if (lk) cur = pf_get(root, cx_cstr(lk), 1, depth + 1);
    }
    return r < 0 ? 0 : cur;
}
/* grava (value != 0) ou apaga (value == 0) o nó do caminho, criando os dicionários do meio; cada nível vira cópia
 * mutável antes de mudar, porque o plist lido do disco é imutável abaixo da raiz */
static int pf_put(void *p, const char *path, id value) {
    if (!is_pref(p) || !path || path[0] != '/') return sc_fail(kSCStatusInvalidArgument);
    char comp[128], next[128];
    const char *q = path;
    id parent = PF(p)->dict;
    int r = pf_comp(&q, comp, sizeof comp);
    if (r <= 0) return sc_fail(kSCStatusInvalidArgument);          /* a raiz não se grava por caminho */
    for (;;) {
        int more = pf_comp(&q, next, sizeof next);
        if (more < 0) return sc_fail(kSCStatusInvalidArgument);
        if (!more) break;
        id child = MSG(id, parent, "objectForKey:", cx_str(comp));
        if (!value && !is_dict(child)) return sc_fail(kSCStatusNoKey);
        id m = is_dict(child) ? MSG0(id, child, "mutableCopy") : mdict();
        MSG(void, parent, "setObject:forKey:", m, cx_str(comp));
        objc_release(m);
        parent = m;
        memcpy(comp, next, sizeof comp);
    }
    if (value) MSG(void, parent, "setObject:forKey:", value, cx_str(comp));
    else {
        if (!MSG(id, parent, "objectForKey:", cx_str(comp))) return sc_fail(kSCStatusNoKey);
        MSG(void, parent, "removeObjectForKey:", cx_str(comp));
    }
    PF(p)->dirty = 1;
    return 1;
}
id SCPreferencesPathGetValue(void *p, id path) {
    if (!is_pref(p) || !path) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    id v = pf_get(PF(p)->dict, cx_cstr(path), 1, 0);
    if (!is_dict(v)) { _SCErrorSet(kSCStatusNoKey); return 0; }
    return v;
}
id SCPreferencesPathGetLink(void *p, id path) {
    if (!is_pref(p) || !path) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    id lk = pf_link_of(pf_get(PF(p)->dict, cx_cstr(path), 0, 0));
    if (!lk) _SCErrorSet(kSCStatusNoKey);
    return lk;
}
u8 SCPreferencesPathSetValue(void *p, id path, id value) {
    if (!is_dict(value) || !path) return sc_fail(kSCStatusInvalidArgument);
    return (u8)pf_put(p, cx_cstr(path), value);
}
u8 SCPreferencesPathSetLink(void *p, id path, id link) {
    if (!path || !link || !cx_is_str(link) || cx_cstr(link)[0] != '/') return sc_fail(kSCStatusInvalidArgument);
    id d = mdict();
    MSG(void, d, "setObject:forKey:", link, cx_str("__LINK__"));
    int ok = pf_put(p, cx_cstr(path), d);
    objc_release(d);
    return (u8)ok;
}
u8 SCPreferencesPathRemoveValue(void *p, id path) { return path ? (u8)pf_put(p, cx_cstr(path), 0) : sc_fail(kSCStatusInvalidArgument); }
/* filho novo com nome de UUID sob o prefixo (como o configd faz com os serviços e conjuntos) */
void uuid_generate_random(unsigned char *u);
static void uuid_text(char out[37]) {
    unsigned char u[16];
    static const char h[] = "0123456789ABCDEF";
    uuid_generate_random(u);
    int k = 0;
    for (int b = 0; b < 16; b++) {
        if (b == 4 || b == 6 || b == 8 || b == 10) out[k++] = '-';
        out[k++] = h[u[b] >> 4]; out[k++] = h[u[b] & 15];
    }
    out[k] = 0;
}
id SCPreferencesPathCreateUniqueChild(void *p, id prefix) {
    if (!is_pref(p) || !prefix) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    const char *pre = cx_cstr(prefix);
    id parent = pf_get(PF(p)->dict, pre, 1, 0);
    if (parent && !is_dict(parent)) { _SCErrorSet(kSCStatusFailed); return 0; }
    for (int tries = 0; tries < 8; tries++) {
        char us[37], b[512];
        uuid_text(us);
        snprintf(b, sizeof b, "%s%s%s", pre, pre[0] && pre[strlen(pre) - 1] == '/' ? "" : "/", us);
        if (pf_get(PF(p)->dict, b, 0, 0)) continue;
        id d = mdict();
        int ok = pf_put(p, b, d);
        objc_release(d);
        if (!ok) return 0;
        return objc_retain(cx_str(b));
    }
    _SCErrorSet(kSCStatusFailed);
    return 0;
}

/* ---- chaves de caminho (SCPreferencesPathKey.h, SPI do configd): os mesmos caminhos do preferences.plist do macOS */
id SCPreferencesPathKeyCreate(void *alloc, id fmt, ...) {
    (void)alloc;
    va_list ap;
    va_start(ap, fmt);
    id s = fmt ? cx_str_vfmt(fmt, ap) : 0;
    va_end(ap);
    return s ? objc_retain(s) : 0;
}
static id pathf(const char *a, id x, const char *b, id y, const char *c, id z) {
    char buf[512];
    snprintf(buf, sizeof buf, "%s%s%s%s%s%s", a, x ? cx_cstr(x) : "", y && b ? b : "", y ? cx_cstr(y) : "", z && c ? c : "", z ? cx_cstr(z) : "");
    return objc_retain(cx_str(buf));
}
id SCPreferencesPathKeyCreateNetworkServices(void *alloc) { (void)alloc; return objc_retain(cx_str("/NetworkServices")); }
id SCPreferencesPathKeyCreateNetworkServiceEntity(void *alloc, id service, id entity) { (void)alloc; return pathf("/NetworkServices/", service, "/", entity, 0, 0); }
id SCPreferencesPathKeyCreateSets(void *alloc) { (void)alloc; return objc_retain(cx_str("/Sets")); }
id SCPreferencesPathKeyCreateSet(void *alloc, id set) { (void)alloc; return pathf("/Sets/", set, 0, 0, 0, 0); }
id SCPreferencesPathKeyCreateSetNetworkGlobalEntity(void *alloc, id set, id entity) { (void)alloc; return pathf("/Sets/", set, "/Network/Global/", entity, 0, 0); }
id SCPreferencesPathKeyCreateSetNetworkInterfaceEntity(void *alloc, id set, id ifname, id entity) { (void)alloc; return pathf("/Sets/", set, "/Network/Interface/", ifname, "/", entity); }
id SCPreferencesPathKeyCreateSetNetworkService(void *alloc, id set, id service) { (void)alloc; return pathf("/Sets/", set, "/Network/Service/", service, 0, 0); }
id SCPreferencesPathKeyCreateSetNetworkServiceEntity(void *alloc, id set, id service, id entity) { (void)alloc; return pathf("/Sets/", set, "/Network/Service/", service, "/", entity); }

/* ---- nomes do computador (SCPreferencesSetSpecific.h): /System/System e /System/Network/HostNames */
static u8 pf_set_field(void *p, const char *path, const char *field, id v) {
    if (!is_pref(p)) return sc_fail(kSCStatusNoPrefsSession);
    id cur = pf_get(PF(p)->dict, path, 1, 0);
    id d = is_dict(cur) ? MSG0(id, cur, "mutableCopy") : mdict();
    if (v) MSG(void, d, "setObject:forKey:", v, cx_str(field)); else MSG(void, d, "removeObjectForKey:", cx_str(field));
    int ok = pf_put(p, path, d);
    objc_release(d);
    return (u8)ok;
}
u8 SCPreferencesSetComputerName(void *p, id name, u32 enc) {
    if (!pf_set_field(p, "/System/System", "ComputerName", name)) return 0;
    return pf_set_field(p, "/System/System", "ComputerNameEncoding", name ? cx_num_i((i64)enc) : 0);
}
/* nome local (Bonjour): rótulo DNS de 1 a 63 letras, dígitos ou hífen */
static int dns_label_ok(const char *s) {
    size_t n = s ? strlen(s) : 0;
    if (!n || n > 63 || s[0] == '-' || s[n - 1] == '-') return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) return 0;
    }
    return 1;
}
u8 SCPreferencesSetLocalHostName(void *p, id name) {
    if (name && (!cx_is_str(name) || !dns_label_ok(cx_cstr(name)))) return sc_fail(kSCStatusInvalidArgument);
    return pf_set_field(p, "/System/Network/HostNames", "LocalHostName", name);
}
/* SPI (SCPreferencesSetSpecificPrivate.h): o nome DNS do computador, em /System/System HostName */
id SCPreferencesGetHostName(void *p) {
    id d = is_pref(p) ? pf_get(PF(p)->dict, "/System/System", 1, 0) : 0;
    id v = is_dict(d) ? MSG(id, d, "objectForKey:", cx_str("HostName")) : 0;
    return v && cx_is_str(v) ? v : 0;
}
u8 SCPreferencesSetHostName(void *p, id name) {
    if (name && (!cx_is_str(name) || !cx_cstr(name)[0])) name = 0;     /* vazio = apagar, como no configd */
    return pf_set_field(p, "/System/System", "HostName", name);
}
id _SCPreferencesCopyComputerName(void *p, u32 *enc) {
    id d = is_pref(p) ? pf_get(PF(p)->dict, "/System/System", 1, 0) : 0;
    id v = is_dict(d) ? MSG(id, d, "objectForKey:", cx_str("ComputerName")) : 0;
    if (enc) {
        id e = is_dict(d) ? MSG(id, d, "objectForKey:", cx_str("ComputerNameEncoding")) : 0;
        *enc = e ? (u32)MSG0(i64, e, "longLongValue") : 0x08000100u;          /* kCFStringEncodingUTF8 */
    }
    return v && cx_is_str(v) ? objc_retain(v) : 0;
}
id _SCPreferencesCopyLocalHostName(void *p) {
    id d = is_pref(p) ? pf_get(PF(p)->dict, "/System/Network/HostNames", 1, 0) : 0;
    id v = is_dict(d) ? MSG(id, d, "objectForKey:", cx_str("LocalHostName")) : 0;
    return v && cx_is_str(v) ? objc_retain(v) : 0;
}

/* ---- avisos de mudança do SCPreferences */
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
typedef struct { void *p; u32 type; } pref_note_t;
static void pref_note_fn(void *ctx) {
    pref_note_t *n = ctx;
    if (is_pref(n->p) && PF(n->p)->callout) PF(n->p)->callout(n->p, n->type, PF(n->p)->info);
    objc_release((id)n->p);
    free(n);
}
static void pref_notify(void *p, u32 type) {
    if (!is_pref(p) || !PF(p)->callout || !PF(p)->scheduled) return;
    if (PF(p)->queue) {
        pref_note_t *n = malloc(sizeof *n);
        if (!n) return;
        n->p = objc_retain((id)p); n->type = type;
        dispatch_async_f(PF(p)->queue, n, pref_note_fn);
    } else PF(p)->callout(p, type, PF(p)->info);
}
u8 SCPreferencesSetCallback(void *p, void *callout, void *ctx) {
    if (!is_pref(p)) return sc_fail(kSCStatusNoPrefsSession);
    PF(p)->callout = (void (*)(void *, u32, void *))callout;
    PF(p)->info = ctx ? ((void **)ctx)[1] : 0;                  /* SCPreferencesContext: version, info, retain... */
    return 1;
}
u8 SCPreferencesScheduleWithRunLoop(void *p, void *rl, id mode) {
    (void)mode;
    if (!is_pref(p) || !rl) return sc_fail(kSCStatusInvalidArgument);
    if (PF(p)->queue) return sc_fail(kSCStatusInvalidArgument);  /* já está numa fila */
    PF(p)->scheduled++;
    return 1;
}
u8 SCPreferencesUnscheduleFromRunLoop(void *p, void *rl, id mode) {
    (void)rl; (void)mode;
    if (!is_pref(p) || PF(p)->queue || PF(p)->scheduled <= 0) return sc_fail(kSCStatusInvalidArgument);
    PF(p)->scheduled--;
    return 1;
}
u8 SCPreferencesSetDispatchQueue(void *p, void *queue) {
    if (!is_pref(p)) return sc_fail(kSCStatusNoPrefsSession);
    if (queue && PF(p)->scheduled && !PF(p)->queue) return sc_fail(kSCStatusInvalidArgument);  /* já está num run loop */
    PF(p)->queue = queue;
    PF(p)->scheduled = queue ? 1 : 0;
    return 1;
}

/* ---- serviços e protocolos: a configuração de cada serviço fica em /NetworkServices/<id> do SCPreferences
 * (o mesmo lugar do macOS); sem prefs o serviço só tem o estado da placa. */
static void svc_apply_prefs(id s, void *prefs) {
    if (!is_pref(prefs)) return;
    SV(s)->prefs = objc_retain((id)prefs);
    char b[96];
    snprintf(b, sizeof b, "/NetworkServices/%s", SV(s)->sid);
    id d = pf_get(PF(prefs)->dict, b, 1, 0);
    if (!is_dict(d)) return;
    id n = MSG(id, d, "objectForKey:", cx_str("UserDefinedName"));
    if (n && cx_is_str(n)) snprintf(SV(s)->name, sizeof SV(s)->name, "%s", cx_cstr(n));
    if (MSG(id, d, "objectForKey:", cx_str("__INACTIVE__"))) SV(s)->enabled = 0;
}
static const char *const proto_types[] = {"DNS", "IPv4", "IPv6", "Proxies", "SMB"};
static id proto_default(const char *t) {
    id d = mdict();
    if (!strcmp(t, "IPv4")) MSG(void, d, "setObject:forKey:", cx_str("DHCP"), cx_str("ConfigMethod"));
    else if (!strcmp(t, "IPv6")) MSG(void, d, "setObject:forKey:", cx_str("Automatic"), cx_str("ConfigMethod"));
    else if (!strcmp(t, "Proxies")) {
        id ex = MSG0(id, cls("NSMutableArray"), "array");
        MSG(void, ex, "addObject:", cx_str("*.local"));
        MSG(void, ex, "addObject:", cx_str("169.254/16"));
        MSG(void, d, "setObject:forKey:", ex, cx_str("ExceptionsList"));
        MSG(void, d, "setObject:forKey:", cx_num_i(1), cx_str("FTPPassive"));
    }
    return d;
}
static int svc_path(id s, const char *entity, char *b, size_t cap) {
    return snprintf(b, cap, "/NetworkServices/%s%s%s", SV(s)->sid, entity ? "/" : "", entity ? entity : "") < (int)cap;
}
/* materializa a configuração padrão do serviço no prefs (o que o kernel já usa: DHCP/automático) */
static int svc_materialize(id s) {
    void *p = SV(s)->prefs;
    char b[128];
    svc_path(s, 0, b, sizeof b);
    id cur = pf_get(PF(p)->dict, b, 1, 0);
    if (is_dict(cur) && MSG(id, cur, "objectForKey:", cx_str("Interface"))) return 1;
    id d = is_dict(cur) ? MSG0(id, cur, "mutableCopy") : mdict();
    id itf = mdict();
    MSG(void, itf, "setObject:forKey:", cx_str(IF(SV(s)->iface)->f.bsd), cx_str("DeviceName"));
    MSG(void, itf, "setObject:forKey:", cx_str(IF(SV(s)->iface)->f.wifi ? "AirPort" : "Ethernet"), cx_str("Hardware"));
    MSG(void, itf, "setObject:forKey:", cx_str("Ethernet"), cx_str("Type"));
    MSG(void, itf, "setObject:forKey:", cx_str(SV(s)->name), cx_str("UserDefinedName"));
    MSG(void, d, "setObject:forKey:", itf, cx_str("Interface"));
    objc_release(itf);
    for (int k = 0; k < 5; k++) {
        if (MSG(id, d, "objectForKey:", cx_str(proto_types[k]))) continue;
        id e = proto_default(proto_types[k]);
        MSG(void, d, "setObject:forKey:", e, cx_str(proto_types[k]));
        objc_release(e);
    }
    MSG(void, d, "setObject:forKey:", cx_str(SV(s)->name), cx_str("UserDefinedName"));
    int ok = pf_put(p, b, d);
    objc_release(d);
    return ok;
}
static int svc_has_proto(id s, const char *t) {
    if (!SV(s)->prefs) return 1;
    char b[128];
    svc_path(s, 0, b, sizeof b);
    id cur = pf_get(PF(SV(s)->prefs)->dict, b, 1, 0);
    if (!is_dict(cur) || !MSG(id, cur, "objectForKey:", cx_str("Interface"))) return 1;   /* ainda no padrão */
    return MSG(id, cur, "objectForKey:", cx_str(t)) != 0;
}
static int is_proto(void *o) { return o && sc_ready && object_getClass((id)o) == &MOSSCNetworkProtocol_c; }
static id proto_new(id svc, const char *t) {
    id o = cx_alloc_instance(&MOSSCNetworkProtocol_c);
    PR(o)->service = objc_retain(svc);
    snprintf(PR(o)->type, sizeof PR(o)->type, "%s", t);
    return o;
}
static int proto_known(const char *t) { for (int k = 0; k < 5; k++) if (!strcmp(t, proto_types[k])) return 1; return 0; }
id SCNetworkServiceCopyProtocols(void *s) {
    if (!is_svc(s)) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    id a = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    for (int k = 0; k < 5; k++) {
        if (!svc_has_proto((id)s, proto_types[k])) continue;
        id o = proto_new((id)s, proto_types[k]);
        MSG(void, a, "addObject:", o);
        objc_release(o);
    }
    return a;
}
void *SCNetworkServiceCopyProtocol(void *s, id type) {
    if (!is_svc(s) || !type || !proto_known(cx_cstr(type))) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    if (!svc_has_proto((id)s, cx_cstr(type))) { _SCErrorSet(kSCStatusNoKey); return 0; }
    return proto_new((id)s, cx_cstr(type));
}
id SCNetworkProtocolGetConfiguration(void *pr) {
    if (!is_proto(pr)) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    id s = PR(pr)->service;
    if (SV(s)->prefs) {
        char b[128];
        svc_path(s, PR(pr)->type, b, sizeof b);
        id d = pf_get(PF(SV(s)->prefs)->dict, b, 1, 0);
        if (is_dict(d)) return d;
    }
    return objc_autorelease(proto_default(PR(pr)->type));
}
unsigned long SCNetworkProtocolGetTypeID(void) { sc_init(); return (unsigned long)(void *)&MOSSCNetworkProtocol_c; }
id SCNetworkProtocolGetProtocolType(void *pr) { return is_proto(pr) ? objc_autorelease(cx_str(PR(pr)->type)) : 0; }
u8 SCNetworkProtocolGetEnabled(void *pr) {
    if (!is_proto(pr)) return sc_fail(kSCStatusInvalidArgument);
    id s = PR(pr)->service;
    if (!SV(s)->prefs) return 1;
    char b[128];
    svc_path(s, PR(pr)->type, b, sizeof b);
    id d = pf_get(PF(SV(s)->prefs)->dict, b, 1, 0);
    return !(is_dict(d) && MSG(id, d, "objectForKey:", cx_str("__INACTIVE__")));
}
/* as mudanças de protocolo vão para o prefs do serviço; sem prefs não há onde guardar (kSCStatusNoPrefsSession) */
static u8 proto_write(void *pr, id config, int enable) {
    if (!is_proto(pr)) return sc_fail(kSCStatusInvalidArgument);
    id s = PR(pr)->service;
    if (!SV(s)->prefs) return sc_fail(kSCStatusNoPrefsSession);
    if (!svc_materialize(s)) return 0;
    char b[128];
    svc_path(s, PR(pr)->type, b, sizeof b);
    id cur = pf_get(PF(SV(s)->prefs)->dict, b, 1, 0);
    id d;
    if (config) {
        d = MSG0(id, config, "mutableCopy");
        if (is_dict(cur) && MSG(id, cur, "objectForKey:", cx_str("__INACTIVE__"))) MSG(void, d, "setObject:forKey:", cx_num_i(1), cx_str("__INACTIVE__"));
    } else d = is_dict(cur) ? MSG0(id, cur, "mutableCopy") : mdict();
    if (enable == 1) MSG(void, d, "removeObjectForKey:", cx_str("__INACTIVE__"));
    else if (enable == 0) MSG(void, d, "setObject:forKey:", cx_num_i(1), cx_str("__INACTIVE__"));
    int ok = pf_put(SV(s)->prefs, b, d);
    objc_release(d);
    return (u8)ok;
}
u8 SCNetworkProtocolSetConfiguration(void *pr, id config) {
    if (config && !is_dict(config)) return sc_fail(kSCStatusInvalidArgument);
    id empty = config ? 0 : mdict();
    u8 r = proto_write(pr, config ? config : empty, -1);
    objc_release(empty);
    return r;
}
u8 SCNetworkProtocolSetEnabled(void *pr, u8 enabled) { return proto_write(pr, 0, enabled ? 1 : 0); }
u8 SCNetworkServiceAddProtocolType(void *s, id type) {
    if (!is_svc(s) || !type || !proto_known(cx_cstr(type))) return sc_fail(kSCStatusInvalidArgument);
    if (!SV(s)->prefs) return sc_fail(kSCStatusNoPrefsSession);
    if (!svc_materialize((id)s)) return 0;
    if (svc_has_proto((id)s, cx_cstr(type))) return sc_fail(kSCStatusKeyExists);
    char b[128];
    svc_path((id)s, cx_cstr(type), b, sizeof b);
    id d = proto_default(cx_cstr(type));
    int ok = pf_put(SV(s)->prefs, b, d);
    objc_release(d);
    return (u8)ok;
}
u8 SCNetworkServiceRemoveProtocolType(void *s, id type) {
    if (!is_svc(s) || !type) return sc_fail(kSCStatusInvalidArgument);
    if (!SV(s)->prefs) return sc_fail(kSCStatusNoPrefsSession);
    if (!svc_materialize((id)s)) return 0;
    if (!svc_has_proto((id)s, cx_cstr(type))) return sc_fail(kSCStatusNoKey);
    char b[128];
    svc_path((id)s, cx_cstr(type), b, sizeof b);
    return (u8)pf_put(SV(s)->prefs, b, 0);
}
u8 SCNetworkServiceEstablishDefaultConfiguration(void *s) {
    if (!is_svc(s)) return sc_fail(kSCStatusInvalidArgument);
    return SV(s)->prefs ? (u8)svc_materialize((id)s) : 1;        /* sem prefs o serviço já está no padrão */
}
u8 SCNetworkServiceSetName(void *s, id name) {
    if (!is_svc(s) || (name && !cx_is_str(name))) return sc_fail(kSCStatusInvalidArgument);
    if (name) snprintf(SV(s)->name, sizeof SV(s)->name, "%s", cx_cstr(name));
    if (!SV(s)->prefs) return 1;
    char b[128];
    svc_path((id)s, 0, b, sizeof b);
    return pf_set_field(SV(s)->prefs, b, "UserDefinedName", name);
}
u8 SCNetworkServiceSetEnabled(void *s, u8 enabled) {
    if (!is_svc(s)) return sc_fail(kSCStatusInvalidArgument);
    SV(s)->enabled = enabled ? 1 : 0;
    if (!SV(s)->prefs) return 1;
    char b[128];
    svc_path((id)s, 0, b, sizeof b);
    return pf_set_field(SV(s)->prefs, b, "__INACTIVE__", enabled ? 0 : cx_num_i(1));
}
/* serviço para uma placa (o mOS tem um por placa; o ID é o mesmo do SCNetworkServiceCopyAll) */
id SCNetworkServiceCreate(void *prefs, void *iface) {
    if (!is_iface(iface) || IF(iface)->f.loopback) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    id s = service_new((id)iface);
    svc_apply_prefs(s, prefs);
    return s;
}
/* o serviço de uma placa física sai quando a placa sai; o mOS não apaga serviço de placa presente */
u8 SCNetworkServiceRemove(void *s) { return is_svc(s) ? sc_fail(kSCStatusFailed) : sc_fail(kSCStatusInvalidArgument); }

/* ---- conjuntos: o mOS tem um (Automático), com todos os serviços na ordem do kernel */
#define MOS_SET_ID "6D4F5300-0000-4000-8000-000000000001"
id SCNetworkSetCopy(void *prefs, id set_id) {
    if (!set_id || strcmp(cx_cstr(set_id), MOS_SET_ID)) { _SCErrorSet(kSCStatusNoKey); return 0; }
    return SCNetworkSetCopyCurrent(prefs);
}
id SCNetworkSetCreate(void *prefs) { (void)prefs; _SCErrorSet(kSCStatusFailed); return 0; }   /* um conjunto só */
u8 SCNetworkSetRemove(void *set) { return sc_fail(is_set(set) ? kSCStatusFailed : kSCStatusInvalidArgument); }  /* o atual não sai */
u8 SCNetworkSetSetCurrent(void *set) { return is_set(set) ? 1 : sc_fail(kSCStatusInvalidArgument); }
u8 SCNetworkSetAddService(void *set, void *s) {
    if (!is_set(set) || !is_svc(s)) return sc_fail(kSCStatusInvalidArgument);
    return sc_fail(kSCStatusKeyExists);                           /* todo serviço já está no conjunto */
}
u8 SCNetworkSetRemoveService(void *set, void *s) {
    if (!is_set(set) || !is_svc(s)) return sc_fail(kSCStatusInvalidArgument);
    return sc_fail(kSCStatusFailed);                              /* o serviço segue a placa */
}
u8 SCNetworkSetSetName(void *set, id name) { (void)name; return sc_fail(is_set(set) ? kSCStatusFailed : kSCStatusInvalidArgument); }
u8 SCNetworkSetSetServiceOrder(void *set, id order) {
    if (!is_set(set) || !order) return sc_fail(kSCStatusInvalidArgument);
    id cur = SCNetworkSetGetServiceOrder(set);
    return MSG(BOOL, cur, "isEqual:", order) ? 1 : sc_fail(kSCStatusFailed);   /* a ordem é a do kernel */
}

/* ---- interfaces: configuração por placa (nome BSD), extensões por tipo ("" = a básica). Ficam no processo:
 * o kernel configura a placa sozinho (DHCP), então o que o app grava só volta para ele mesmo. */
static id if_cfg_table;
static id if_config(void *i, const char *ext, id set, int write) {
    if (!is_iface(i)) { _SCErrorSet(kSCStatusInvalidArgument); return 0; }
    if (!if_cfg_table) if_cfg_table = mdict();
    char k[96];
    snprintf(k, sizeof k, "%s/%s", IF(i)->f.bsd, ext ? ext : "");
    if (write) {
        if (set) MSG(void, if_cfg_table, "setObject:forKey:", set, cx_str(k));
        else MSG(void, if_cfg_table, "removeObjectForKey:", cx_str(k));
        return (id)1;
    }
    return MSG(id, if_cfg_table, "objectForKey:", cx_str(k));
}
u8 SCNetworkInterfaceSetConfiguration(void *i, id config) {
    if (config && !is_dict(config)) return sc_fail(kSCStatusInvalidArgument);
    return if_config(i, "", config, 1) ? 1 : 0;
}
id SCNetworkInterfaceGetExtendedConfiguration(void *i, id type) { return type ? if_config(i, cx_cstr(type), 0, 0) : 0; }
u8 SCNetworkInterfaceSetExtendedConfiguration(void *i, id type, id config) {
    if (!type || (config && !is_dict(config))) return sc_fail(kSCStatusInvalidArgument);
    return if_config(i, cx_cstr(type), config, 1) ? 1 : 0;
}
/* MTU: só o valor que a placa já usa é aceito (o driver não muda o MTU em funcionamento) */
u8 SCNetworkInterfaceSetMTU(void *i, int mtu) {
    int cur, mn, mx;
    if (!SCNetworkInterfaceCopyMTU(i, &cur, &mn, &mx) || mtu < mn || mtu > mx) return sc_fail(kSCStatusInvalidArgument);
    return mtu == cur ? 1 : sc_fail(kSCStatusFailed);
}
/* mídia: autoselect é o que a placa usa; outra escolha não tem como ser forçada */
u8 SCNetworkInterfaceSetMediaOptions(void *i, id subtype, id options) {
    if (!is_iface(i) || IF(i)->f.loopback) return sc_fail(kSCStatusInvalidArgument);
    long no = options ? MSG0(long, options, "count") : 0;
    if (subtype && !strcmp(cx_cstr(subtype), "autoselect") && no == 0) return 1;
    return sc_fail(kSCStatusFailed);
}
/* conjuntos de opções disponíveis para um subtipo, tirados da lista de SCNetworkInterfaceCopyMediaOptions */
id SCNetworkInterfaceCopyMediaSubTypeOptions(id available, id subtype) {
    if (!available || !subtype) return 0;
    id out = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    u64 n = MSG0(u64, available, "count");
    for (u64 k = 0; k < n; k++) {
        id d = MSG(id, available, "objectAtIndex:", k);
        id s = is_dict(d) ? MSG(id, d, "objectForKey:", (id)kSCPropNetEthernetMediaSubType) : 0;
        if (!s || !MSG(BOOL, s, "isEqual:", subtype)) continue;
        id o = MSG(id, d, "objectForKey:", (id)kSCPropNetEthernetMediaOptions);
        if (!o) o = MSG0(id, cls("NSArray"), "array");
        if (!MSG(BOOL, out, "containsObject:", o)) MSG(void, out, "addObject:", o);
    }
    if (!MSG0(u64, out, "count")) { objc_release(out); return 0; }
    return out;
}
/* camadas (PPP, VLAN, Bond, 6to4, IPSec sobre outra interface): o kernel do mOS não tem nenhuma */
id SCNetworkInterfaceCreateWithInterface(void *i, id type) { (void)i; (void)type; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
/* refresh: o configd recebe o aviso State:/Network/Interface/<bsd>/RefreshConfiguration, como no macOS */
u8 SCDynamicStoreNotifyValue(void *store, id key);
u8 SCNetworkInterfaceRefreshConfiguration(id ifname) {
    if (!ifname || !cx_is_str(ifname)) return sc_fail(kSCStatusInvalidArgument);
    char k[128];
    snprintf(k, sizeof k, "State:/Network/Interface/%s/RefreshConfiguration", cx_cstr(ifname));
    return SCDynamicStoreNotifyValue(0, cx_str(k));
}
u8 SCNetworkInterfaceForceConfigurationRefresh(void *i) {
    if (!is_iface(i)) return sc_fail(kSCStatusInvalidArgument);
    return SCNetworkInterfaceRefreshConfiguration(cx_str(IF(i)->f.bsd));
}
/* kSCNetworkInterfaceIPv4 e kSCNetworkInterfaceLoopback: objetos estáticos da classe das interfaces (como o
 * __kCFBooleanTrue do foundation.c); só valem depois do sc_init, que toda função daqui chama */
static MOSSCNetworkInterface_t sc_if_ipv4 = {.isa = &MOSSCNetworkInterface_c, .f = {.bsd = ""}};
/* lo0 = 127.0.0.1/8; ip e máscara na ordem de rede, como o cx_netif_list entrega */
static MOSSCNetworkInterface_t sc_if_lo = {.isa = &MOSSCNetworkInterface_c, .f = {.bsd = "lo0", .loopback = 1, .link = 1, .active = 1, .ip = 0x0100007Fu, .mask = 0xFFu}};
const void *kSCNetworkInterfaceIPv4 = &sc_if_ipv4;
const void *kSCNetworkInterfaceLoopback = &sc_if_lo;

/* ---- Bond e VLAN (SCNetworkConfiguration.h): o kernel não agrega nem marca placas, então não há nenhuma; as
 * placas que poderiam entrar são as Ethernet físicas, e criar uma falha com kSCStatusFailed */
static id ethernet_ifaces(void) {
    id all = all_ifaces(1), out = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    u64 n = MSG0(u64, all, "count");
    for (u64 k = 0; k < n; k++) { id o = MSG(id, all, "objectAtIndex:", k); if (!IF(o)->f.wifi) MSG(void, out, "addObject:", o); }
    objc_release(all);
    return out;
}
id SCBondInterfaceCopyAll(void *prefs) { (void)prefs; return MSG0(id, MSG0(id, cls("NSArray"), "alloc"), "init"); }
id SCBondInterfaceCopyAvailableMemberInterfaces(void *prefs) { (void)prefs; return ethernet_ifaces(); }
id SCBondInterfaceCreate(void *prefs) { (void)prefs; _SCErrorSet(kSCStatusFailed); return 0; }
/* nenhum SCBondInterfaceRef existe no mOS: tudo que recebe um responde kSCStatusInvalidArgument */
id SCBondInterfaceCopyStatus(void *b) { (void)b; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCBondInterfaceGetMemberInterfaces(void *b) { (void)b; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCBondInterfaceGetOptions(void *b) { (void)b; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
u8 SCBondInterfaceRemove(void *b) { (void)b; return sc_fail(kSCStatusInvalidArgument); }
u8 SCBondInterfaceSetLocalizedDisplayName(void *b, id n) { (void)b; (void)n; return sc_fail(kSCStatusInvalidArgument); }
u8 SCBondInterfaceSetMemberInterfaces(void *b, id m) { (void)b; (void)m; return sc_fail(kSCStatusInvalidArgument); }
u8 SCBondInterfaceSetOptions(void *b, id o) { (void)b; (void)o; return sc_fail(kSCStatusInvalidArgument); }
id SCBondStatusGetInterfaceStatus(void *st, void *i) { (void)st; (void)i; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCBondStatusGetMemberInterfaces(void *st) { (void)st; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
unsigned long SCBondStatusGetTypeID(void) { return 0x5c0b0u; }
id SCVLANInterfaceCopyAll(void *prefs) { (void)prefs; return MSG0(id, MSG0(id, cls("NSArray"), "alloc"), "init"); }
id SCVLANInterfaceCopyAvailablePhysicalInterfaces(void) { return ethernet_ifaces(); }
id SCVLANInterfaceCreate(void *prefs, void *phys, id tag) { (void)prefs; (void)phys; (void)tag; _SCErrorSet(kSCStatusFailed); return 0; }
id SCVLANInterfaceGetOptions(void *v) { (void)v; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCVLANInterfaceGetPhysicalInterface(void *v) { (void)v; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCVLANInterfaceGetTag(void *v) { (void)v; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
u8 SCVLANInterfaceRemove(void *v) { (void)v; return sc_fail(kSCStatusInvalidArgument); }
u8 SCVLANInterfaceSetLocalizedDisplayName(void *v, id n) { (void)v; (void)n; return sc_fail(kSCStatusInvalidArgument); }
u8 SCVLANInterfaceSetOptions(void *v, id o) { (void)v; (void)o; return sc_fail(kSCStatusInvalidArgument); }
u8 SCVLANInterfaceSetPhysicalInterfaceAndTag(void *v, void *p, id t) { (void)v; (void)p; (void)t; return sc_fail(kSCStatusInvalidArgument); }

/* ---- SCNetworkConnection: o mOS não tem serviço PPP/VPN, então SCNetworkConnectionCreateWithServiceID devolve
 * NULL e nenhuma conexão existe; o resto responde kSCStatusInvalidArgument para a referência inválida */
unsigned long SCNetworkConnectionGetTypeID(void) { return 0x5c0c0u; }
id SCNetworkConnectionCopyServiceID(void *c) { (void)c; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCNetworkConnectionCopyExtendedStatus(void *c) { (void)c; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCNetworkConnectionCopyStatistics(void *c) { (void)c; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
id SCNetworkConnectionCopyUserOptions(void *c) { (void)c; _SCErrorSet(kSCStatusInvalidArgument); return 0; }
u8 SCNetworkConnectionScheduleWithRunLoop(void *c, void *rl, id m) { (void)c; (void)rl; (void)m; return sc_fail(kSCStatusInvalidArgument); }
u8 SCNetworkConnectionUnscheduleFromRunLoop(void *c, void *rl, id m) { (void)c; (void)rl; (void)m; return sc_fail(kSCStatusInvalidArgument); }
u8 SCNetworkConnectionSetDispatchQueue(void *c, void *q) { (void)c; (void)q; return sc_fail(kSCStatusInvalidArgument); }

/* ---- SCNetwork.h (legado): a resposta é a mesma do SCNetworkReachability (wa_net.c) */
id SCNetworkReachabilityCreateWithName(void *alloc, const char *name);
id SCNetworkReachabilityCreateWithAddress(void *alloc, const void *addr);
u8 SCNetworkReachabilityGetFlags(id t, u32 *flags);
static u8 check_reach(id t, u32 *flags) {
    if (flags) *flags = 0;
    if (!t) return sc_fail(kSCStatusInvalidArgument);
    u8 ok = SCNetworkReachabilityGetFlags(t, flags);
    objc_release(t);
    return ok;
}
u8 SCNetworkCheckReachabilityByName(const char *name, u32 *flags) { return check_reach(name ? SCNetworkReachabilityCreateWithName(0, name) : 0, flags); }
u8 SCNetworkCheckReachabilityByAddress(const void *addr, unsigned len, u32 *flags) {
    return check_reach(addr && len >= 2 ? SCNetworkReachabilityCreateWithAddress(0, addr) : 0, flags);
}

/* ---- auxiliares de nomes do configd (SCPrivate.h) */
u8 _SC_stringIsValidDNSName(const char *name) {
    size_t n = name ? strlen(name) : 0;
    if (!n || n > 253) return 0;
    char lab[64];
    size_t l = 0;
    for (size_t i = 0; i <= n; i++) {
        if (i == n || name[i] == '.') {
            if (i == n && l == 0 && n > 0 && name[n - 1] == '.') break;   /* ponto final aceito */
            lab[l] = 0;
            if (!dns_label_ok(lab)) return 0;
            l = 0;
            continue;
        }
        if (l >= 63) return 0;
        lab[l++] = name[i];
    }
    return 1;
}
u8 _SC_CFStringIsValidDNSName(id name) { return name && cx_is_str(name) && _SC_stringIsValidDNSName(cx_cstr(name)); }
/* NetBIOS: até 15 caracteres, sem os proibidos \ / : * ? " < > | */
u8 _SC_CFStringIsValidNetBIOSName(id name) {
    const char *s = name && cx_is_str(name) ? cx_cstr(name) : 0;
    size_t n = s ? strlen(s) : 0;
    if (!n || n > 15) return 0;
    for (size_t i = 0; i < n; i++) if (strchr("\\/:*?\"<>|", s[i])) return 0;
    return 1;
}
/* tira pontos das pontas: " .apple.com. " -> "apple.com" (NULL se sobrar vazio) */
id _SC_trimDomain(id domain) {
    const char *s = domain && cx_is_str(domain) ? cx_cstr(domain) : 0;
    if (!s) return 0;
    size_t a = 0, b = strlen(s);
    while (a < b && (s[a] == '.' || s[a] == ' ')) a++;
    while (b > a && (s[b - 1] == '.' || s[b - 1] == ' ')) b--;
    return b > a ? objc_retain(cx_str_n(s + a, b - a)) : 0;
}
static int ends_with_ci(const char *s, const char *suf) {
    size_t n = strlen(s), m = strlen(suf);
    return m <= n && !strcasecmp(s + n - m, suf);
}
/* o domínio d1 termina no domínio d2 (sem diferenciar caixa, por rótulo inteiro) */
u8 _SC_domainEndsWithDomain(id d1, id d2) {
    if (!d1 || !d2 || !cx_is_str(d1) || !cx_is_str(d2)) return 0;
    const char *a = cx_cstr(d1), *b = cx_cstr(d2);
    size_t n = strlen(a), m = strlen(b);
    if (!ends_with_ci(a, b)) return 0;
    return n == m || a[n - m - 1] == '.';
}
u8 _SC_hostMatchesDomain(id host, id domain) {
    id h = _SC_trimDomain(host), d = _SC_trimDomain(domain);
    u8 r = h && d && _SC_domainEndsWithDomain(h, d);
    objc_release(h); objc_release(d);
    return r;
}
/* CFString -> C no buffer dado (ou num malloc se buf == NULL); só UTF-8/ASCII, que é o que o mOS guarda */
char *_SC_cfstring_to_cstring(id s, char *buf, long len, u32 enc) {
    (void)enc;
    const char *c = s && cx_is_str(s) ? cx_cstr(s) : 0;
    if (!c) return 0;
    size_t n = strlen(c);
    if (!buf) { buf = malloc(n + 1); if (!buf) return 0; len = (long)n + 1; }
    if ((long)n + 1 > len) return 0;
    memcpy(buf, c, n + 1);
    return buf;
}
/* o mOS nunca roda do ambiente de instalação do macOS */
u8 _SC_isInstallEnvironment(void) { return 0; }
