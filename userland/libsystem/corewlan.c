/*
 * mOS libSystem — CoreWLAN: CWWiFiClient, CWInterface, CWChannel, CWNetwork, CWNetworkProfile e CWConfiguration
 * com o estado real do Wi-Fi do kernel (GUI_DEVICE: DEV_WIFI_INFO, DEV_WIFI_NET e DEV_WIFI_CTL, kernel/wifi/wifi.c).
 * Reimplementação própria da API pública.
 *
 * Cada pergunta ao CWInterface lê o estado na hora (um app como o Stats consulta rssiValue e transmitRate a
 * cada segundo). Sem placa, +interface devolve nil (como o macOS sem Wi-Fi). Desconectado: ssid/bssid nil,
 * rssi/ruído/taxa 0, wlanChannel nil, serviceActive NO. O ruído vem 0 porque o RTL8821CE não o mede.
 * Constantes: CWChannelBand (1 = 2,4 GHz, 2 = 5 GHz), CWChannelWidth (1/2/3 = 20/40/80 MHz), CWPHYMode
 * (1 11a, 2 11b, 3 11g, 4 11n, 5 11ac), CWSecurity (0 nenhuma, 1 WEP, 4 WPA2 Pessoal, 9 WPA2 Empresarial,
 * 11 WPA3 Pessoal), CWInterfaceMode (0 nenhum, 1 estação).
 *
 * Varredura: scanForNetworksWith... pede uma varredura ao kernel (~2 s, 2,4 GHz e 5 GHz) e espera ela terminar,
 * síncrona como no macOS. Conectado, a pilha do kernel não varre (não derruba o enlace): devolve o cache da última.
 * associateToNetwork:password:error: pede a associação e espera o enlace (WPA2-PSK ou aberta) por até 20 s.
 *
 * Eventos: -startMonitoringEventWithType:error: liga um timer de 1 s no run loop principal que compara o estado
 * (energia, SSID, BSSID, país, enlace, RSSI/taxa, modo, varreduras concluídas) e chama o delegate de cada
 * CWWiFiClient que pediu o evento. As notificações antigas (CW*DidChangeNotification, objeto = nome da interface,
 * CWLinkQualityNotificationRSSIKey/TransmitRateKey no userInfo) saem no NSNotificationCenter junto, enquanto
 * houver monitoramento ligado.
 *
 * Senhas (CWKeychain*): itens genéricos do Keychain do mOS (security.c) no serviço "AirPort" com a conta = SSID,
 * o mesmo formato do macOS. O kernel não lê esse Keychain: a senha que o Ajustes usa para conectar não vai para lá.
 */
#include "foundation.h"
#include "sys.h"
#include "../../kernel/include/compat_gui.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
int strcmp(const char *a, const char *b);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
void *malloc(size_t n);
void free(void *p);
int usleep(unsigned us);

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n); cx_class_t n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(CWWiFiClient) CLS(CWInterface) CLS(CWChannel) CLS(CWNetwork) CLS(CWNetworkProfile) CLS(CWMutableNetworkProfile)
CLS(CWConfiguration) CLS(CWMutableConfiguration) CLS(CWMOSWatcher)

/* ---------------------------------------------------------------- constantes (CoreWLANConstants.h) */
extern cx_class_t NSConstantString_c __asm__("__CFConstantStringClassReference");
#define KS(sym, lit) static nsstr_t sym##_o = { &NSConstantString_c, 0, (char *)lit, sizeof(lit) - 1 }; id sym = (id)&sym##_o;
/* definidas com o valor do SDK em corewlan_chaves_sdk.c */
extern const void *CWLinkQualityNotificationRSSIKey;
extern const void *CWLinkQualityNotificationTransmitRateKey;
KS(CWErrorDomain, "com.apple.coreWLAN.error")
KS(CWPowerDidChangeNotification, "com.apple.coreWLAN.notification.power")
KS(CWSSIDDidChangeNotification, "com.apple.coreWLAN.notification.ssid")
KS(CWBSSIDDidChangeNotification, "com.apple.coreWLAN.notification.bssid")
KS(CWLinkDidChangeNotification, "com.apple.coreWLAN.notification.link")
KS(CWModeDidChangeNotification, "com.apple.coreWLAN.notification.mode")
KS(CWCountryCodeDidChangeNotification, "com.apple.coreWLAN.notification.countryCode")
KS(CWScanCacheDidUpdateNotification, "com.apple.coreWLAN.notification.scanCache")
KS(CWLinkQualityDidChangeNotification, "com.apple.coreWLAN.notification.linkQuality")
/* nomes antigos (10.6) com o prefixo k: mesmos textos */
KS(kCWPowerDidChangeNotification, "com.apple.coreWLAN.notification.power")
KS(kCWSSIDDidChangeNotification, "com.apple.coreWLAN.notification.ssid")
KS(kCWLinkDidChangeNotification, "com.apple.coreWLAN.notification.link")
KS(kCWModeDidChangeNotification, "com.apple.coreWLAN.notification.mode")
KS(kCWCountryCodeDidChangeNotification, "com.apple.coreWLAN.notification.countryCode")

/* CWErr */
#define kCWInvalidParameterErr (-3900)
#define kCWNotSupportedErr (-3903)
#define kCWTimeoutErr (-3905)
#define kCWUnspecifiedFailureErr (-3906)
#define kCWUnsupportedCapabilitiesErr (-3907)
#define kCWOperationNotPermittedErr (-3930)

static id cls(const char *n) { return (id)cx_class_named(n); }
static void set_err(id *out, id domain, long code) {
    if (!out) return;
    *out = MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", domain, code, (id)0);
}
static id cstr_or_nil(const char *s) { return s && s[0] ? cx_str(s) : 0; }
static const char *str_of(id s) { return s && cx_is_str(s) ? cx_cstr(s) : s ? MSG0(const char *, s, "UTF8String") : 0; }
static id data_of(const char *s) { return MSG(id, cls("NSData"), "dataWithBytes:length:", (const void *)s, (u64)strlen(s)); }
/* SSID de um NSData (até 32 bytes) */
static int ssid_from_data(id d, char out[33]) {
    out[0] = 0;
    if (!d) return 0;
    u64 n = MSG0(u64, d, "length");
    if (n > 32) return 0;
    if (n) memcpy(out, MSG0(const void *, d, "bytes"), n);
    out[n] = 0;
    return 1;
}
static IMP super_imp(const char *cname, const char *sel) { return cx_lookup(cx_class_named(cname), sel_registerName(sel)); }

static BOOL info(gui_wifi_info_t *o) {
    memset(o, 0, sizeof *o);
    return SYS2(GUI_DEVICE, DEV_WIFI_INFO, o) == 1 && o->present;
}
static BOOL linked(gui_wifi_info_t *o) { return info(o) && o->state == 6; }
static long ctl(long op, long arg) { return SYS3(GUI_DEVICE, DEV_WIFI_CTL, op, arg); }

/* WIFI_SEC_* do kernel -> CWSecurity */
static long sec_cw(int s) {
    switch (s) { case 0: return 0; case 1: return 1; case 2: return 4; case 3: return 11; case 4: return 9; default: return 0x7FFFFFFFFFFFFFFFL; }
}

/* ---------------------------------------------------------------- CWChannel: valor imutável */
typedef struct { cx_class_t *isa; long number, band, width; } cwch_t;
static id ch_new(long number, long band, long width) {
    cwch_t *c = (cwch_t *)cx_alloc_instance(&CWChannel_c);
    if (!c) return 0;
    c->number = number; c->band = band; c->width = width;
    return objc_autorelease((id)c);
}
static long ch_number(id s, SEL c) { (void)c; return ((cwch_t *)s)->number; }
static long ch_band(id s, SEL c) { (void)c; return ((cwch_t *)s)->band; }
static long ch_width(id s, SEL c) { (void)c; return ((cwch_t *)s)->width; }
static BOOL ch_equal(id s, SEL c, id o) {
    (void)c;
    if (!o || object_getClass(o) != &CWChannel_c) return NO;
    cwch_t *a = (cwch_t *)s, *b = (cwch_t *)o;
    return a->number == b->number && a->band == b->band && a->width == b->width;
}
static BOOL ch_isequal(id s, SEL c, id o) { return ch_equal(s, c, o); }
static u64 ch_hash(id s, SEL c) { (void)c; cwch_t *a = (cwch_t *)s; return (u64)(a->number << 8 | a->band << 4 | a->width); }
static id ch_copy(id s, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(s); }
static id ch_desc(id s, SEL c) {
    (void)c;
    cwch_t *a = (cwch_t *)s;
    char b[96];
    snprintf(b, sizeof b, "[channelNumber=%ld(%s), channelWidth={%d MHz}]", a->number, a->band == 2 ? "5GHz" : "2GHz",
             a->width == 3 ? 80 : a->width == 2 ? 40 : 20);
    return cx_str(b);
}

/* ---------------------------------------------------------------- CWNetwork: um resultado de varredura */
typedef struct { cx_class_t *isa; gui_wifi_net_t n; } cwnet_t;
#define NET(o) (&((cwnet_t *)(o))->n)
static id net_new(const gui_wifi_net_t *n) {
    cwnet_t *o = (cwnet_t *)cx_alloc_instance(&CWNetwork_c);
    if (!o) return 0;
    o->n = *n;
    return objc_autorelease((id)o);
}
static id net_ssid(id s, SEL c) { (void)c; return cstr_or_nil(NET(s)->ssid); }
static id net_ssid_data(id s, SEL c) { (void)c; return data_of(NET(s)->ssid); }
static id net_bssid(id s, SEL c) { (void)c; return cstr_or_nil(NET(s)->bssid); }
static id net_channel(id s, SEL c) { (void)c; return NET(s)->channel ? ch_new(NET(s)->channel, NET(s)->band, 0) : 0; }   /* largura: a varredura não informa */
static long net_rssi(id s, SEL c) { (void)c; return NET(s)->rssi; }
static long net_zero(id s, SEL c) { (void)s; (void)c; return 0; }          /* ruído e intervalo de beacon: o driver não informa */
static id net_nil(id s, SEL c) { (void)s; (void)c; return 0; }             /* IEs e país do beacon: idem */
static BOOL net_no(id s, SEL c) { (void)s; (void)c; return NO; }
static BOOL net_supports_sec(id s, SEL c, long sec) {
    (void)c;
    switch (NET(s)->security) {
    case 0: return sec == 0;
    case 1: return sec == 1;
    case 2: return sec == 4 || sec == 5;                              /* WPA2 Pessoal (e "Pessoal", o genérico) */
    case 3: return sec == 11 || sec == 5;                             /* WPA3 Pessoal */
    case 4: return sec == 9 || sec == 10;                             /* WPA2 Empresarial */
    }
    return NO;
}
/* a varredura não guarda os IEs de HT/VHT: só o modo de base da banda, que todo AP dela tem */
static BOOL net_supports_phy(id s, SEL c, long phy) { (void)c; return NET(s)->band == 2 ? phy == 1 : (phy == 2 || phy == 3); }
static BOOL net_equal(id s, SEL c, id o) {
    (void)c;
    if (!o || !cx_is_subclass(object_getClass(o), &CWNetwork_c)) return NO;
    return !strcmp(NET(s)->ssid, NET(o)->ssid) && NET(s)->security == NET(o)->security;   /* SSID, segurança e IBSS, como o macOS */
}
static u64 net_hash(id s, SEL c) {
    (void)c;
    u64 h = 1469598103934665603ull;
    for (const char *p = NET(s)->ssid; *p; p++) h = (h ^ (u8)*p) * 1099511628211ull;
    return h ^ (u64)NET(s)->security;
}
static id net_copy(id s, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(s); }
static id net_desc(id s, SEL c) {
    (void)c;
    char b[192];
    gui_wifi_net_t *n = NET(s);
    snprintf(b, sizeof b, "<CWNetwork: %p> [ssid=%s, bssid=%s, security=%ld, rssi=%d, channel=[channelNumber=%d(%s)], ibss=0]",
             (void *)s, n->ssid[0] ? n->ssid : "(null)", n->bssid, sec_cw(n->security), n->rssi, n->channel, n->band == 2 ? "5GHz" : "2GHz");
    return cx_str(b);
}

/* resultados do kernel como NSSet<CWNetwork>; name/hidden filtram */
static id scan_results(const char *name, BOOL hidden) {
    id arr = MSG0(id, cls("NSMutableArray"), "array");
    gui_wifi_net_t n;
    for (long i = 0; i < 64; i++) {
        memset(&n, 0, sizeof n);
        if (SYS3(GUI_DEVICE, DEV_WIFI_NET, i, &n) != 1) break;
        if (!n.ssid[0] && !hidden) continue;
        if (name && strcmp(name, n.ssid)) continue;
        id o = net_new(&n);
        if (o) MSG(void, arr, "addObject:", o);
    }
    return MSG(id, cls("NSSet"), "setWithArray:", arr);
}

/* CWMergeNetworks: um CWNetwork por rede (SSID + segurança), o de RSSI mais forte */
id CWMergeNetworks(id networks) {
    id all = networks ? MSG0(id, networks, "allObjects") : 0;
    u64 n = all ? MSG0(u64, all, "count") : 0;
    id out = MSG0(id, cls("NSMutableArray"), "array");
    for (u64 i = 0; i < n; i++) {
        id a = MSG(id, all, "objectAtIndex:", i);
        if (!a || !cx_is_subclass(object_getClass(a), &CWNetwork_c)) continue;
        u64 m = MSG0(u64, out, "count"), k;
        for (k = 0; k < m; k++) {
            id b = MSG(id, out, "objectAtIndex:", k);
            if (net_equal(b, 0, a)) {
                if (NET(a)->rssi > NET(b)->rssi) MSG(void, out, "replaceObjectAtIndex:withObject:", k, a);
                break;
            }
        }
        if (k == m) MSG(void, out, "addObject:", a);
    }
    return MSG(id, cls("NSSet"), "setWithArray:", out);
}

/* ---------------------------------------------------------------- CWNetworkProfile / CWMutableNetworkProfile */
typedef struct { cx_class_t *isa; id ssid_data; long security; } cwprof_t;
#define PROF(o) ((cwprof_t *)(o))
static id prof_init(id s, SEL c) { (void)c; PROF(s)->ssid_data = 0; PROF(s)->security = 0; return s; }
static id prof_init_with(id s, SEL c, id other) {
    (void)c;
    if (other && cx_is_subclass(object_getClass(other), &CWNetworkProfile_c)) {
        PROF(s)->ssid_data = PROF(other)->ssid_data ? MSG(id, PROF(other)->ssid_data, "copyWithZone:", (void *)0) : 0;
        PROF(s)->security = PROF(other)->security;
    }
    return s;
}
static id prof_new_cls(id k, SEL c) { (void)c; return objc_autorelease(prof_init(cx_alloc_instance((cx_class_t *)k), 0)); }
static id prof_with_cls(id k, SEL c, id other) { (void)c; return objc_autorelease(prof_init_with(cx_alloc_instance((cx_class_t *)k), 0, other)); }
static id prof_ssid(id s, SEL c) {
    (void)c;
    char b[33];
    return ssid_from_data(PROF(s)->ssid_data, b) && b[0] ? cx_str(b) : 0;
}
static id prof_ssid_data(id s, SEL c) { (void)c; return PROF(s)->ssid_data; }
static long prof_security(id s, SEL c) { (void)c; return PROF(s)->security; }
static void prof_set_ssid_data(id s, SEL c, id d) {
    (void)c;
    id old = PROF(s)->ssid_data;
    PROF(s)->ssid_data = d ? MSG(id, d, "copyWithZone:", (void *)0) : 0;
    if (old) objc_release(old);
}
static void prof_set_security(id s, SEL c, long v) { (void)c; PROF(s)->security = v; }
static BOOL prof_equal(id s, SEL c, id o) {
    (void)c;
    if (!o || !cx_is_subclass(object_getClass(o), &CWNetworkProfile_c)) return NO;
    id a = PROF(s)->ssid_data, b = PROF(o)->ssid_data;
    if (PROF(s)->security != PROF(o)->security) return NO;
    if (!a || !b) return a == b;
    return MSG(BOOL, a, "isEqualToData:", b);
}
static u64 prof_hash(id s, SEL c) { (void)c; return (PROF(s)->ssid_data ? MSG0(u64, PROF(s)->ssid_data, "hash") : 0) ^ (u64)PROF(s)->security; }
static id prof_copy(id s, SEL c, void *z) { (void)c; (void)z; return prof_init_with(cx_alloc_instance(&CWNetworkProfile_c), 0, s); }
static id prof_mcopy(id s, SEL c, void *z) { (void)c; (void)z; return prof_init_with(cx_alloc_instance(&CWMutableNetworkProfile_c), 0, s); }
static void prof_dealloc(id s, SEL c) {
    if (PROF(s)->ssid_data) objc_release(PROF(s)->ssid_data);
    PROF(s)->ssid_data = 0;
    IMP sup = super_imp("NSObject", "dealloc");
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static id prof_desc(id s, SEL c) {
    char b[33], o[96];
    ssid_from_data(PROF(s)->ssid_data, b);
    (void)c;
    snprintf(o, sizeof o, "<CWNetworkProfile: %p> [ssid=%s, security=%ld]", (void *)s, b[0] ? b : "(null)", PROF(s)->security);
    return cx_str(o);
}

/* ---------------------------------------------------------------- CWConfiguration / CWMutableConfiguration */
typedef struct { cx_class_t *isa; id profiles; BOOL req_assoc, req_power, req_ibss, remember; } cwconf_t;
#define CONF(o) ((cwconf_t *)(o))
static id conf_init(id s, SEL c) {
    (void)c;
    CONF(s)->profiles = objc_retain(MSG0(id, cls("NSOrderedSet"), "orderedSet"));
    CONF(s)->req_assoc = CONF(s)->req_power = CONF(s)->req_ibss = NO;
    CONF(s)->remember = YES;
    return s;
}
static id conf_init_with(id s, SEL c, id o) {
    (void)c;
    conf_init(s, 0);
    if (o && cx_is_subclass(object_getClass(o), &CWConfiguration_c)) {
        objc_release(CONF(s)->profiles);
        CONF(s)->profiles = MSG(id, CONF(o)->profiles, "copyWithZone:", (void *)0);
        CONF(s)->req_assoc = CONF(o)->req_assoc; CONF(s)->req_power = CONF(o)->req_power;
        CONF(s)->req_ibss = CONF(o)->req_ibss; CONF(s)->remember = CONF(o)->remember;
    }
    return s;
}
static id conf_new_cls(id k, SEL c) { (void)c; return objc_autorelease(conf_init(cx_alloc_instance((cx_class_t *)k), 0)); }
static id conf_with_cls(id k, SEL c, id o) { (void)c; return objc_autorelease(conf_init_with(cx_alloc_instance((cx_class_t *)k), 0, o)); }
static id conf_profiles(id s, SEL c) { (void)c; return CONF(s)->profiles; }
static void conf_set_profiles(id s, SEL c, id p) {
    (void)c;
    id old = CONF(s)->profiles;
    CONF(s)->profiles = p ? MSG(id, p, "copyWithZone:", (void *)0) : objc_retain(MSG0(id, cls("NSOrderedSet"), "orderedSet"));
    if (old) objc_release(old);
}
static BOOL conf_req_assoc(id s, SEL c) { (void)c; return CONF(s)->req_assoc; }
static BOOL conf_req_power(id s, SEL c) { (void)c; return CONF(s)->req_power; }
static BOOL conf_req_ibss(id s, SEL c) { (void)c; return CONF(s)->req_ibss; }
static BOOL conf_remember(id s, SEL c) { (void)c; return CONF(s)->remember; }
static void conf_set_req_assoc(id s, SEL c, BOOL v) { (void)c; CONF(s)->req_assoc = v; }
static void conf_set_req_power(id s, SEL c, BOOL v) { (void)c; CONF(s)->req_power = v; }
static void conf_set_req_ibss(id s, SEL c, BOOL v) { (void)c; CONF(s)->req_ibss = v; }
static void conf_set_remember(id s, SEL c, BOOL v) { (void)c; CONF(s)->remember = v; }
static BOOL conf_equal(id s, SEL c, id o) {
    (void)c;
    if (!o || !cx_is_subclass(object_getClass(o), &CWConfiguration_c)) return NO;
    return CONF(s)->req_assoc == CONF(o)->req_assoc && CONF(s)->req_power == CONF(o)->req_power &&
           CONF(s)->req_ibss == CONF(o)->req_ibss && CONF(s)->remember == CONF(o)->remember &&
           MSG(BOOL, CONF(s)->profiles, "isEqualToOrderedSet:", CONF(o)->profiles);
}
static u64 conf_hash(id s, SEL c) { (void)c; return MSG0(u64, CONF(s)->profiles, "hash"); }
static id conf_copy(id s, SEL c, void *z) { (void)c; (void)z; return conf_init_with(cx_alloc_instance(&CWConfiguration_c), 0, s); }
static id conf_mcopy(id s, SEL c, void *z) { (void)c; (void)z; return conf_init_with(cx_alloc_instance(&CWMutableConfiguration_c), 0, s); }
static void conf_dealloc(id s, SEL c) {
    if (CONF(s)->profiles) objc_release(CONF(s)->profiles);
    CONF(s)->profiles = 0;
    IMP sup = super_imp("NSObject", "dealloc");
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* ---------------------------------------------------------------- CWInterface */
typedef struct { cx_class_t *isa; char name[16]; } cwif_t;
static id if_make(const char *name) {
    gui_wifi_info_t o;
    if (!info(&o)) return 0;
    if (name && strcmp(name, o.ifname)) return 0;                 /* só existe a en1 */
    cwif_t *i = (cwif_t *)cx_alloc_instance(&CWInterface_c);
    if (!i) return 0;
    snprintf(i->name, sizeof i->name, "%s", o.ifname);
    return (id)i;
}
static id if_class_interface(id cls_, SEL c) { (void)cls_; (void)c; id i = if_make(0); return i ? objc_autorelease(i) : 0; }
static id if_class_with_name(id cls_, SEL c, id name) {
    (void)cls_; (void)c;
    id i = if_make(name ? str_of(name) : 0);
    return i ? objc_autorelease(i) : 0;
}
static id if_init(id s, SEL c) {
    (void)c;
    gui_wifi_info_t o;
    if (!info(&o)) return 0;
    snprintf(((cwif_t *)s)->name, 16, "%s", o.ifname);
    return s;
}
static id if_init_name(id s, SEL c, id name) {
    (void)c;
    gui_wifi_info_t o;
    const char *n = name ? str_of(name) : 0;
    if (!info(&o) || (n && strcmp(n, o.ifname))) return 0;
    snprintf(((cwif_t *)s)->name, 16, "%s", o.ifname);
    return s;
}
static id if_name(id s, SEL c) { (void)c; return cx_str(((cwif_t *)s)->name); }
static id if_ssid(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) && o.ssid[0] ? cx_str(o.ssid) : 0; }
static id if_ssid_data(id s, SEL c) {
    (void)s; (void)c;
    gui_wifi_info_t o;
    if (!linked(&o) || !o.ssid[0]) return 0;
    return data_of(o.ssid);
}
static id if_bssid(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? cx_str(o.bssid) : 0; }
static long if_rssi(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? o.rssi : 0; }
static long if_noise(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? o.noise : 0; }
static double if_rate(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? o.tx_kbps / 1000.0 : 0.0; }
static long if_tx_power(id s, SEL c) { (void)s; (void)c; return 0; }       /* o driver não informa mW de saída */
static id if_channel(id s, SEL c) {
    (void)s; (void)c;
    gui_wifi_info_t o;
    return linked(&o) && o.channel ? ch_new(o.channel, o.band, o.width ? o.width : 1) : 0;
}
static BOOL if_power(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return info(&o) && o.power ? YES : NO; }
static BOOL if_active(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? YES : NO; }
static long if_security(id s, SEL c) {
    (void)s; (void)c;
    gui_wifi_info_t o;
    if (!linked(&o)) return 0;
    return sec_cw(o.security);
}
static long if_phy(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? o.phy : 0; }
static long if_mode(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return linked(&o) ? 1 : 0; }
static id if_country(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return info(&o) && o.country[0] ? cx_str(o.country) : 0; }
static id if_hwaddr(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return info(&o) ? cx_str(o.mac) : 0; }
static id if_hwaddr_cfg(id s, SEL c) { return if_hwaddr(s, c); }
static id if_desc(id s, SEL c) {
    (void)c;
    gui_wifi_info_t o;
    char b[160];
    if (linked(&o)) snprintf(b, sizeof b, "<CWInterface: %s ssid=%s rssi=%d canal=%d>", ((cwif_t *)s)->name, o.ssid, o.rssi, o.channel);
    else snprintf(b, sizeof b, "<CWInterface: %s desconectada>", ((cwif_t *)s)->name);
    return cx_str(b);
}
/* os canais que a pilha do kernel varre (kernel/wifi/ieee80211.c), em 20 MHz; os de 5 GHz também em 40 e 80 */
static id if_channels(id s, SEL c) {
    (void)s; (void)c;
    gui_wifi_info_t o;
    if (!info(&o)) return 0;
    id arr = MSG0(id, cls("NSMutableArray"), "array");
    for (long ch = 1; ch <= 13; ch++) MSG(void, arr, "addObject:", ch_new(ch, 1, 1));
    static const long five[] = {36, 40, 44, 48, 149, 153, 157, 161};
    for (unsigned i = 0; i < sizeof five / sizeof *five; i++)
        for (long w = 1; w <= 3; w++) MSG(void, arr, "addObject:", ch_new(five[i], 2, w));
    return MSG(id, cls("NSSet"), "setWithArray:", arr);
}
static id if_cached(id s, SEL c) { (void)s; (void)c; gui_wifi_info_t o; return info(&o) ? scan_results(0, NO) : 0; }
static id if_configuration(id s, SEL c) {
    (void)s; (void)c;
    id conf = conf_new_cls((id)&CWConfiguration_c, 0);
    gui_wifi_info_t o;
    if (linked(&o) && o.ssid[0]) {                                     /* a rede de agora é a única "preferida" que o mOS conhece */
        id p = prof_new_cls((id)&CWNetworkProfile_c, 0);
        prof_set_ssid_data(p, 0, data_of(o.ssid));
        PROF(p)->security = sec_cw(o.security);
        conf_set_profiles(conf, 0, MSG(id, cls("NSOrderedSet"), "orderedSetWithObject:", p));
    }
    return conf;
}

/* varredura síncrona: pede, espera o número de varreduras mudar (até 10 s: 38 canais, 18 deles passivos, ~4,5 s), lê o cache */
static id scan_named(const char *name, BOOL hidden, id *err) {
    gui_wifi_info_t o;
    if (!info(&o)) { set_err(err, CWErrorDomain, kCWNotSupportedErr); return 0; }
    if (!o.power) { set_err(err, cx_str("NSPOSIXErrorDomain"), 50); return 0; }   /* ENETDOWN */
    long seq0 = ctl(WIFI_CTL_SCANSEQ, 0);
    long rc = ctl(WIFI_CTL_SCAN, 0);
    if (rc == 0 || o.state == 2 /* WIFI_SCANNING */) {
        for (int i = 0; i < 100 && ctl(WIFI_CTL_SCANSEQ, 0) == seq0; i++) usleep(100000);
    }
    return scan_results(name, hidden);
}
static id if_scan_ssid(id s, SEL c, id ssid, id *err) {
    (void)s; (void)c;
    char b[33];
    if (ssid && !ssid_from_data(ssid, b)) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return 0; }
    return scan_named(ssid ? b : 0, NO, err);
}
static id if_scan_ssid_h(id s, SEL c, id ssid, BOOL hidden, id *err) {
    (void)s; (void)c;
    char b[33];
    if (ssid && !ssid_from_data(ssid, b)) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return 0; }
    return scan_named(ssid ? b : 0, hidden, err);
}
static id if_scan_name(id s, SEL c, id name, id *err) { (void)s; (void)c; return scan_named(name ? str_of(name) : 0, NO, err); }
static id if_scan_name_h(id s, SEL c, id name, BOOL hidden, id *err) { (void)s; (void)c; return scan_named(name ? str_of(name) : 0, hidden, err); }

static BOOL if_set_power(id s, SEL c, BOOL on, id *err) {
    (void)s; (void)c;
    long rc = ctl(WIFI_CTL_POWER, on ? 1 : 0);
    if (rc) { set_err(err, CWErrorDomain, kCWNotSupportedErr); return NO; }
    return YES;
}
static BOOL if_not_supported(id s, SEL c, id a, id *err) { (void)s; (void)c; (void)a; set_err(err, CWErrorDomain, kCWNotSupportedErr); return NO; }
static BOOL if_set_wep(id s, SEL c, id key, u64 flags, long idx, id *err) { (void)s; (void)c; (void)key; (void)flags; (void)idx; set_err(err, CWErrorDomain, kCWNotSupportedErr); return NO; }
static BOOL if_assoc(id s, SEL c, id network, id password, id *err) {
    (void)s; (void)c;
    if (!network || !cx_is_subclass(object_getClass(network), &CWNetwork_c)) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return NO; }
    gui_wifi_net_t *n = NET(network);
    if (!n->supported) { set_err(err, CWErrorDomain, kCWUnsupportedCapabilitiesErr); return NO; }
    gui_wifi_join_t j;
    memset(&j, 0, sizeof j);
    snprintf(j.ssid, sizeof j.ssid, "%s", n->ssid);
    const char *pw = password ? str_of(password) : 0;
    if (pw) {
        size_t l = strlen(pw);
        if (l >= sizeof j.pass) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return NO; }
        memcpy(j.pass, pw, l);
    }
    long rc = ctl(WIFI_CTL_JOIN, (long)&j);
    memset(&j, 0, sizeof j);
    if (rc == -50) { set_err(err, cx_str("NSPOSIXErrorDomain"), 50); return NO; }
    if (rc) { set_err(err, CWErrorDomain, rc == -22 ? kCWInvalidParameterErr : kCWUnspecifiedFailureErr); return NO; }
    gui_wifi_info_t o;
    for (int i = 0; i < 200; i++) {                                   /* 20 s: varredura antes, autenticação, handshake */
        usleep(100000);
        if (!info(&o)) break;
        if (o.state == 6 && !strcmp(o.ssid, n->ssid)) return YES;
        if (o.state == 7 /* WIFI_FAILED */) { set_err(err, CWErrorDomain, kCWUnspecifiedFailureErr); return NO; }
        if (o.state == 1 && i > 30) { set_err(err, CWErrorDomain, kCWUnspecifiedFailureErr); return NO; }   /* voltou a ocioso */
    }
    set_err(err, CWErrorDomain, kCWTimeoutErr);
    return NO;
}
static BOOL if_assoc_ent(id s, SEL c, id network, void *identity, id user, id pass, id *err) {
    (void)s; (void)c; (void)network; (void)identity; (void)user; (void)pass;
    set_err(err, CWErrorDomain, kCWNotSupportedErr);             /* 802.1X: a pilha do kernel não tem EAP */
    return NO;
}
static BOOL if_ibss(id s, SEL c, id ssid, long sec, u64 ch, id pass, id *err) {
    (void)s; (void)c; (void)ssid; (void)sec; (void)ch; (void)pass;
    set_err(err, CWErrorDomain, kCWNotSupportedErr);
    return NO;
}
static BOOL if_commit(id s, SEL c, id conf, id auth, id *err) {
    (void)s; (void)c; (void)conf; (void)auth;
    set_err(err, CWErrorDomain, kCWOperationNotPermittedErr);   /* o kernel não guarda redes preferidas */
    return NO;
}
static void if_disassoc(id s, SEL c) { (void)s; (void)c; ctl(WIFI_CTL_LEAVE, 0); }

/* ---------------------------------------------------------------- CWWiFiClient e os eventos */
typedef struct { cx_class_t *isa; id delegate; u32 events; } cwcl_t;
#define CL(o) ((cwcl_t *)(o))
#define MAX_CLIENTS 16
static id clients[MAX_CLIENTS];
static int nclients;
static id client_shared;
static void cl_register(id s) {
    for (int i = 0; i < nclients; i++) if (clients[i] == s) return;
    if (nclients < MAX_CLIENTS) clients[nclients++] = s;
}
static void cl_unregister(id s) {
    for (int i = 0; i < nclients; i++) if (clients[i] == s) { clients[i] = clients[--nclients]; return; }
}
static id cl_shared(id cls_, SEL c) {
    (void)cls_; (void)c;
    if (!client_shared) { client_shared = objc_retain(cx_alloc_instance(&CWWiFiClient_c)); cl_register(client_shared); }
    return client_shared;
}
static id cl_init(id s, SEL c) { (void)c; CL(s)->delegate = 0; CL(s)->events = 0; cl_register(s); return s; }
static void cl_dealloc(id s, SEL c) {
    cl_unregister(s);
    IMP sup = super_imp("NSObject", "dealloc");
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static id cl_delegate(id s, SEL c) { (void)c; return CL(s)->delegate; }
static void cl_set_delegate(id s, SEL c, id d) { (void)c; CL(s)->delegate = d; }      /* weak, como no macOS */
static id cl_interface(id s, SEL c) { (void)s; (void)c; id i = if_make(0); return i ? objc_autorelease(i) : 0; }
static id cl_interface_named(id s, SEL c, id name) { return if_class_with_name(s, c, name); }
static id cl_interfaces(id s, SEL c) {
    (void)s; (void)c;
    id arr = MSG0(id, cls("NSMutableArray"), "array");
    id i = if_make(0);
    if (i) MSG(void, arr, "addObject:", objc_autorelease(i));
    return arr;
}
static id cl_names(id cls_, SEL c) {
    (void)cls_; (void)c;
    id arr = MSG0(id, cls("NSMutableArray"), "array");
    gui_wifi_info_t o;
    if (info(&o)) MSG(void, arr, "addObject:", cx_str(o.ifname));
    return arr;
}
static id if_class_names(id cls_, SEL c) { return MSG(id, cls("NSSet"), "setWithArray:", cl_names(cls_, c)); }   /* +[CWInterface interfaceNames]: NSSet */

/* estado anterior para os eventos */
static struct { int valid, power, linked, rssi, rate, mode; char ssid[33], bssid[18], country[3]; long seq; } last;
static id watcher;
static int monitoring;
static void snap(gui_wifi_info_t *o, int *power, int *lk, int *mode) {
    BOOL ok = info(o);
    *power = ok && o->power;
    *lk = ok && o->state == 6;
    *mode = *lk ? 1 : 0;
    if (!*lk) { o->ssid[0] = 0; o->bssid[0] = 0; o->rssi = 0; o->tx_kbps = 0; }
}
static void emit(int type, id note_name, const char *dsel, id ifname, id info_dict) {
    for (int i = 0; i < nclients; i++) {
        id cl = clients[i];
        id d = CL(cl)->delegate;
        if (!(CL(cl)->events & (1u << type)) || !d) continue;
        SEL sel = sel_registerName(dsel);
        if (!cx_responds(object_getClass(d), sel)) continue;
        if (type == 6) {
            long rssi = MSG(long, MSG(id, info_dict, "objectForKey:", CWLinkQualityNotificationRSSIKey), "longValue");
            double rate = MSG0(double, MSG(id, info_dict, "objectForKey:", CWLinkQualityNotificationTransmitRateKey), "doubleValue");
            ((void (*)(id, SEL, id, long, double))objc_msgSend)(d, sel, ifname, rssi, rate);
        } else ((void (*)(id, SEL, id))objc_msgSend)(d, sel, ifname);
    }
    id nc = MSG0(id, cls("NSNotificationCenter"), "defaultCenter");
    MSG(void, nc, "postNotificationName:object:userInfo:", note_name, ifname, info_dict);
}
static void watch_tick(id s, SEL c, id t) {
    (void)s; (void)c; (void)t;
    if (!monitoring) return;
    gui_wifi_info_t o;
    int power, lk, mode;
    snap(&o, &power, &lk, &mode);
    long seq = ctl(WIFI_CTL_SCANSEQ, 0);
    if (!last.valid) {
        last.valid = 1; last.power = power; last.linked = lk; last.mode = mode; last.rssi = o.rssi; last.rate = o.tx_kbps; last.seq = seq;
        memcpy(last.ssid, o.ssid, sizeof last.ssid); memcpy(last.bssid, o.bssid, sizeof last.bssid); memcpy(last.country, o.country, sizeof last.country);
        return;
    }
    id ifname = cx_str(o.ifname[0] ? o.ifname : "en1");
    if (power != last.power) emit(1, CWPowerDidChangeNotification, "powerStateDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (strcmp(o.ssid, last.ssid)) emit(2, CWSSIDDidChangeNotification, "ssidDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (strcmp(o.bssid, last.bssid)) emit(3, CWBSSIDDidChangeNotification, "bssidDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (strcmp(o.country, last.country)) emit(4, CWCountryCodeDidChangeNotification, "countryCodeDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (lk != last.linked) emit(5, CWLinkDidChangeNotification, "linkDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (lk && (o.rssi != last.rssi || o.tx_kbps != last.rate)) {
        id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
        MSG(void, d, "setObject:forKey:", cx_num_i(o.rssi), CWLinkQualityNotificationRSSIKey);
        MSG(void, d, "setObject:forKey:", cx_num_d(o.tx_kbps / 1000.0), CWLinkQualityNotificationTransmitRateKey);
        emit(6, CWLinkQualityDidChangeNotification, "linkQualityDidChangeForWiFiInterfaceWithName:rssi:transmitRate:", ifname, d);
    }
    if (mode != last.mode) emit(7, CWModeDidChangeNotification, "modeDidChangeForWiFiInterfaceWithName:", ifname, 0);
    if (seq != last.seq && seq >= 0) emit(8, CWScanCacheDidUpdateNotification, "scanCacheUpdatedForWiFiInterfaceWithName:", ifname, 0);
    last.power = power; last.linked = lk; last.mode = mode; last.rssi = o.rssi; last.rate = o.tx_kbps; last.seq = seq;
    memcpy(last.ssid, o.ssid, sizeof last.ssid); memcpy(last.bssid, o.bssid, sizeof last.bssid); memcpy(last.country, o.country, sizeof last.country);
}
static void ensure_watcher(void) {
    monitoring = 1;
    if (watcher) return;
    watcher = objc_retain(cx_alloc_instance(&CWMOSWatcher_c));
    last.valid = 0;
    watch_tick(watcher, 0, 0);                                         /* estado de partida */
    MSG(id, cls("NSTimer"), "scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:", 1.0, watcher, sel_registerName("tick:"), (id)0, YES);
}
static void recount(void) {
    int any = 0;
    for (int i = 0; i < nclients; i++) if (CL(clients[i])->events) any = 1;
    monitoring = any;
    if (!any) last.valid = 0;                                          /* ao voltar, parte do estado daquela hora */
}
static BOOL cl_start(id s, SEL c, long type, id *err) {
    (void)c;
    if (type < 1 || type > 9) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return NO; }
    if (type == 9) { set_err(err, CWErrorDomain, kCWNotSupportedErr); return NO; }   /* estatísticas de coex do BT: privadas */
    CL(s)->events |= 1u << type;
    int was = monitoring;
    ensure_watcher();
    if (!was) { last.valid = 0; watch_tick(watcher, 0, 0); }
    return YES;
}
static BOOL cl_stop(id s, SEL c, long type, id *err) {
    (void)c;
    if (type < 1 || type > 9) { set_err(err, CWErrorDomain, kCWInvalidParameterErr); return NO; }
    CL(s)->events &= ~(1u << type);
    recount();
    return YES;
}
static BOOL cl_stop_all(id s, SEL c, id *err) { (void)c; (void)err; CL(s)->events = 0; recount(); return YES; }

/* ---------------------------------------------------------------- CWKeychain* (CoreWLANUtil.h) */
typedef int OSStatus;
#define errSecSuccess 0
#define errSecUnimplemented (-4)
#define errSecParam (-50)
#define errSecItemNotFound (-25300)
OSStatus SecKeychainFindGenericPassword(void *kc, u32 sl, const char *svc, u32 al, const char *acc, u32 *pl, void **pw, id *item);
OSStatus SecKeychainAddGenericPassword(void *kc, u32 sl, const char *svc, u32 al, const char *acc, u32 pl, const void *pw, id *item);
OSStatus SecKeychainItemModifyAttributesAndData(id item, const void *attrs, u32 len, const void *data);
OSStatus SecKeychainItemDelete(id item);
OSStatus SecKeychainItemFreeContent(void *attrs, void *data);
void CFRelease(const void *o);

static const char AIRPORT[] = "AirPort";
static void eap_service(const char *ssid, char out[96]) { snprintf(out, 96, "com.apple.network.eap.user.item.wlan.ssid.%s", ssid); }

static OSStatus kc_find(const char *svc, const char *acc, void **pw, u32 *pl) {
    return SecKeychainFindGenericPassword(0, (u32)strlen(svc), svc, (u32)strlen(acc), acc, pl, pw, 0);
}
static OSStatus kc_set(const char *svc, const char *acc, const void *pw, u32 pl) {
    id item = 0;
    OSStatus st = SecKeychainFindGenericPassword(0, (u32)strlen(svc), svc, (u32)strlen(acc), acc, 0, 0, &item);
    if (st == errSecSuccess && item) {
        st = SecKeychainItemModifyAttributesAndData(item, 0, pl, pw);
        CFRelease(item);
        return st;
    }
    return SecKeychainAddGenericPassword(0, (u32)strlen(svc), svc, (u32)strlen(acc), acc, pl, pw, 0);
}
static OSStatus kc_delete(const char *svc, const char *acc) {
    id item = 0;
    OSStatus st = SecKeychainFindGenericPassword(0, (u32)strlen(svc), svc, (u32)strlen(acc), acc, 0, 0, &item);
    if (st != errSecSuccess || !item) return st ? st : errSecItemNotFound;
    st = SecKeychainItemDelete(item);
    CFRelease(item);
    return st;
}
static int domain_ok(long domain) { return domain == 1 || domain == 2; }   /* kCWKeychainDomainUser / System: o mOS tem um Keychain só */

OSStatus CWKeychainFindWiFiPassword(long domain, id ssid, id *password) {
    char s[33];
    if (password) *password = 0;
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0]) return errSecParam;
    void *pw = 0;
    u32 pl = 0;
    OSStatus st = kc_find(AIRPORT, s, &pw, &pl);
    if (st == errSecSuccess && password) *password = cx_str_n((const char *)pw, pl);
    if (pw) SecKeychainItemFreeContent(0, pw);
    return st;
}
OSStatus CWKeychainSetWiFiPassword(long domain, id ssid, id password) {
    char s[33];
    const char *p = password ? str_of(password) : 0;
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0] || !p) return errSecParam;
    return kc_set(AIRPORT, s, p, (u32)strlen(p));
}
OSStatus CWKeychainDeleteWiFiPassword(long domain, id ssid) {
    char s[33];
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0]) return errSecParam;
    return kc_delete(AIRPORT, s);
}
/* EAP: um item por rede, com "usuário\0senha" no dado (o mOS não conecta em 802.1X: só guarda) */
OSStatus CWKeychainFindWiFiEAPUsernameAndPassword(long domain, id ssid, id *user, id *password) {
    char s[33], svc[96];
    if (user) *user = 0;
    if (password) *password = 0;
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0]) return errSecParam;
    eap_service(s, svc);
    void *pw = 0;
    u32 pl = 0;
    OSStatus st = kc_find(svc, "", &pw, &pl);
    if (st == errSecSuccess) {
        const char *b = (const char *)pw;
        u32 k = 0;
        while (k < pl && b[k]) k++;
        if (user && k) *user = cx_str_n(b, k);
        if (password && k + 1 < pl) *password = cx_str_n(b + k + 1, pl - k - 1);
    }
    if (pw) SecKeychainItemFreeContent(0, pw);
    return st;
}
OSStatus CWKeychainSetWiFiEAPUsernameAndPassword(long domain, id ssid, id user, id password) {
    char s[33], svc[96];
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0]) return errSecParam;
    const char *u = user ? str_of(user) : "", *p = password ? str_of(password) : "";
    size_t ul = strlen(u), plen = strlen(p);
    char *buf = malloc(ul + plen + 2);
    if (!buf) return -108;                                             /* errSecAllocate */
    memcpy(buf, u, ul); buf[ul] = 0; memcpy(buf + ul + 1, p, plen);
    eap_service(s, svc);
    OSStatus st = kc_set(svc, "", buf, (u32)(ul + plen + 1));
    memset(buf, 0, ul + plen + 2);
    free(buf);
    return st;
}
OSStatus CWKeychainDeleteWiFiEAPUsernameAndPassword(long domain, id ssid) {
    char s[33], svc[96];
    if (!domain_ok(domain) || !ssid_from_data(ssid, s) || !s[0]) return errSecParam;
    eap_service(s, svc);
    return kc_delete(svc, "");
}
/* identidades (certificado + chave) para EAP-TLS: o Keychain do mOS não guarda SecIdentity */
OSStatus CWKeychainCopyWiFiEAPIdentity(long domain, id ssid, void **identity) { (void)domain; (void)ssid; if (identity) *identity = 0; return errSecItemNotFound; }
OSStatus CWKeychainSetWiFiEAPIdentity(long domain, id ssid, void *identity) { (void)domain; (void)ssid; (void)identity; return errSecUnimplemented; }
OSStatus CWKeychainCopyEAPIdentityList(id *list) {
    if (list) *list = objc_retain(MSG0(id, cls("NSArray"), "array"));     /* CFArrayRef de Copy: +1 */
    return errSecSuccess;
}
/* as versões 10.7 (CFData/CFString, domínio do usuário; Copy devolve +1) */
OSStatus CWKeychainCopyPassword(id ssid, id *password) {
    OSStatus st = CWKeychainFindWiFiPassword(1, ssid, password);
    if (st == errSecSuccess && password && *password) objc_retain(*password);
    return st;
}
OSStatus CWKeychainSetPassword(id ssid, id password) { return CWKeychainSetWiFiPassword(1, ssid, password); }
OSStatus CWKeychainDeletePassword(id ssid) { return CWKeychainDeleteWiFiPassword(1, ssid); }
OSStatus CWKeychainCopyEAPUsernameAndPassword(id ssid, id *user, id *password) {
    OSStatus st = CWKeychainFindWiFiEAPUsernameAndPassword(1, ssid, user, password);
    if (st == errSecSuccess) { if (user && *user) objc_retain(*user); if (password && *password) objc_retain(*password); }
    return st;
}
OSStatus CWKeychainSetEAPUsernameAndPassword(id ssid, id user, id password) { return CWKeychainSetWiFiEAPUsernameAndPassword(1, ssid, user, password); }
OSStatus CWKeychainDeleteEAPUsernameAndPassword(id ssid) { return CWKeychainDeleteWiFiEAPUsernameAndPassword(1, ssid); }
OSStatus CWKeychainCopyEAPIdentity(id ssid, void **identity) { return CWKeychainCopyWiFiEAPIdentity(1, ssid, identity); }
OSStatus CWKeychainSetEAPIdentity(id ssid, void *identity) { return CWKeychainSetWiFiEAPIdentity(1, ssid, identity); }

/* ---------------------------------------------------------------- registro */
void cx_corewlan_init(void) {
    if (cx_class_named("CWInterface")) return;
    cx_class_t *obj = cx_class_named("NSObject");
    cx_define_class(&CWChannel_c, &CWChannel_m, "CWChannel", obj, (u32)(sizeof(cwch_t) - 8));
    cx_class_t *k = &CWChannel_c;
    cx_add_method(k, "channelNumber", ch_number); cx_add_method(k, "channelBand", ch_band); cx_add_method(k, "channelWidth", ch_width);
    cx_add_method(k, "isEqualToChannel:", ch_equal); cx_add_method(k, "isEqual:", ch_isequal); cx_add_method(k, "hash", ch_hash);
    cx_add_method(k, "copyWithZone:", ch_copy); cx_add_method(k, "description", ch_desc);

    cx_define_class(&CWNetwork_c, &CWNetwork_m, "CWNetwork", obj, (u32)(sizeof(cwnet_t) - 8));
    k = &CWNetwork_c;
    cx_add_method(k, "ssid", net_ssid); cx_add_method(k, "ssidData", net_ssid_data); cx_add_method(k, "bssid", net_bssid);
    cx_add_method(k, "wlanChannel", net_channel); cx_add_method(k, "rssiValue", net_rssi); cx_add_method(k, "noiseMeasurement", net_zero);
    cx_add_method(k, "beaconInterval", net_zero); cx_add_method(k, "informationElementData", net_nil); cx_add_method(k, "countryCode", net_nil);
    cx_add_method(k, "ibss", net_no); cx_add_method(k, "supportsSecurity:", net_supports_sec); cx_add_method(k, "supportsPHYMode:", net_supports_phy);
    cx_add_method(k, "isEqualToNetwork:", net_equal); cx_add_method(k, "isEqual:", net_equal); cx_add_method(k, "hash", net_hash);
    cx_add_method(k, "copyWithZone:", net_copy); cx_add_method(k, "description", net_desc);

    cx_define_class(&CWNetworkProfile_c, &CWNetworkProfile_m, "CWNetworkProfile", obj, (u32)(sizeof(cwprof_t) - 8));
    k = &CWNetworkProfile_c;
    cx_add_cmethod(k, "networkProfile", prof_new_cls); cx_add_cmethod(k, "networkProfileWithNetworkProfile:", prof_with_cls);
    cx_add_method(k, "init", prof_init); cx_add_method(k, "initWithNetworkProfile:", prof_init_with);
    cx_add_method(k, "ssid", prof_ssid); cx_add_method(k, "ssidData", prof_ssid_data); cx_add_method(k, "security", prof_security);
    cx_add_method(k, "isEqualToNetworkProfile:", prof_equal); cx_add_method(k, "isEqual:", prof_equal); cx_add_method(k, "hash", prof_hash);
    cx_add_method(k, "copyWithZone:", prof_copy); cx_add_method(k, "mutableCopyWithZone:", prof_mcopy);
    cx_add_method(k, "dealloc", prof_dealloc); cx_add_method(k, "description", prof_desc);
    cx_define_class(&CWMutableNetworkProfile_c, &CWMutableNetworkProfile_m, "CWMutableNetworkProfile", &CWNetworkProfile_c, 0);
    k = &CWMutableNetworkProfile_c;
    cx_add_method(k, "setSsidData:", prof_set_ssid_data); cx_add_method(k, "setSecurity:", prof_set_security);

    cx_define_class(&CWConfiguration_c, &CWConfiguration_m, "CWConfiguration", obj, (u32)(sizeof(cwconf_t) - 8));
    k = &CWConfiguration_c;
    cx_add_cmethod(k, "configuration", conf_new_cls); cx_add_cmethod(k, "configurationWithConfiguration:", conf_with_cls);
    cx_add_method(k, "init", conf_init); cx_add_method(k, "initWithConfiguration:", conf_init_with);
    cx_add_method(k, "networkProfiles", conf_profiles); cx_add_method(k, "requireAdministratorForAssociation", conf_req_assoc);
    cx_add_method(k, "requireAdministratorForPower", conf_req_power); cx_add_method(k, "requireAdministratorForIBSSMode", conf_req_ibss);
    cx_add_method(k, "rememberJoinedNetworks", conf_remember);
    cx_add_method(k, "isEqualToConfiguration:", conf_equal); cx_add_method(k, "isEqual:", conf_equal); cx_add_method(k, "hash", conf_hash);
    cx_add_method(k, "copyWithZone:", conf_copy); cx_add_method(k, "mutableCopyWithZone:", conf_mcopy); cx_add_method(k, "dealloc", conf_dealloc);
    cx_define_class(&CWMutableConfiguration_c, &CWMutableConfiguration_m, "CWMutableConfiguration", &CWConfiguration_c, 0);
    k = &CWMutableConfiguration_c;
    cx_add_method(k, "setNetworkProfiles:", conf_set_profiles); cx_add_method(k, "setRequireAdministratorForAssociation:", conf_set_req_assoc);
    cx_add_method(k, "setRequireAdministratorForPower:", conf_set_req_power); cx_add_method(k, "setRequireAdministratorForIBSSMode:", conf_set_req_ibss);
    cx_add_method(k, "setRememberJoinedNetworks:", conf_set_remember);

    cx_define_class(&CWInterface_c, &CWInterface_m, "CWInterface", obj, (u32)(sizeof(cwif_t) - 8));
    k = &CWInterface_c;
    cx_add_cmethod(k, "interface", if_class_interface);
    cx_add_cmethod(k, "interfaceWithName:", if_class_with_name);
    cx_add_cmethod(k, "interfaceNames", if_class_names);
    cx_add_method(k, "init", if_init); cx_add_method(k, "initWithInterfaceName:", if_init_name);
    cx_add_method(k, "interfaceName", if_name); cx_add_method(k, "ssid", if_ssid); cx_add_method(k, "ssidData", if_ssid_data);
    cx_add_method(k, "bssid", if_bssid); cx_add_method(k, "rssiValue", if_rssi); cx_add_method(k, "noiseMeasurement", if_noise);
    cx_add_method(k, "transmitRate", if_rate); cx_add_method(k, "transmitPower", if_tx_power); cx_add_method(k, "wlanChannel", if_channel);
    cx_add_method(k, "powerOn", if_power); cx_add_method(k, "serviceActive", if_active); cx_add_method(k, "security", if_security);
    cx_add_method(k, "activePHYMode", if_phy); cx_add_method(k, "interfaceMode", if_mode); cx_add_method(k, "countryCode", if_country);
    cx_add_method(k, "hardwareAddress", if_hwaddr); cx_add_method(k, "configuredHardwareAddress", if_hwaddr_cfg);
    cx_add_method(k, "description", if_desc);
    cx_add_method(k, "supportedWLANChannels", if_channels); cx_add_method(k, "cachedScanResults", if_cached);
    cx_add_method(k, "configuration", if_configuration);
    cx_add_method(k, "scanForNetworksWithSSID:error:", if_scan_ssid); cx_add_method(k, "scanForNetworksWithSSID:includeHidden:error:", if_scan_ssid_h);
    cx_add_method(k, "scanForNetworksWithName:error:", if_scan_name); cx_add_method(k, "scanForNetworksWithName:includeHidden:error:", if_scan_name_h);
    cx_add_method(k, "setPower:error:", if_set_power); cx_add_method(k, "setWLANChannel:error:", if_not_supported);
    cx_add_method(k, "setPairwiseMasterKey:error:", if_not_supported); cx_add_method(k, "setWEPKey:flags:index:error:", if_set_wep);
    cx_add_method(k, "associateToNetwork:password:error:", if_assoc);
    cx_add_method(k, "associateToEnterpriseNetwork:identity:username:password:error:", if_assoc_ent);
    cx_add_method(k, "startIBSSModeWithSSID:security:channel:password:error:", if_ibss);
    cx_add_method(k, "commitConfiguration:authorization:error:", if_commit);
    cx_add_method(k, "disassociate", if_disassoc);

    cx_define_class(&CWWiFiClient_c, &CWWiFiClient_m, "CWWiFiClient", obj, (u32)(sizeof(cwcl_t) - 8));
    k = &CWWiFiClient_c;
    cx_add_cmethod(k, "sharedWiFiClient", cl_shared);
    cx_add_cmethod(k, "interfaceNames", cl_names);
    cx_add_method(k, "init", cl_init); cx_add_method(k, "dealloc", cl_dealloc); cx_add_method(k, "interface", cl_interface);
    cx_add_method(k, "interfaceNames", cl_names);
    cx_add_method(k, "interfaceWithName:", cl_interface_named); cx_add_method(k, "interfaces", cl_interfaces);
    cx_add_method(k, "delegate", cl_delegate); cx_add_method(k, "setDelegate:", cl_set_delegate);
    cx_add_method(k, "startMonitoringEventWithType:error:", cl_start); cx_add_method(k, "stopMonitoringEventWithType:error:", cl_stop);
    cx_add_method(k, "stopMonitoringAllEventsAndReturnError:", cl_stop_all);

    cx_define_class(&CWMOSWatcher_c, &CWMOSWatcher_m, "CWMOSWatcher", obj, 0);
    cx_add_method(&CWMOSWatcher_c, "tick:", watch_tick);
}
