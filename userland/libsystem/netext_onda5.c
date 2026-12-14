/*
 * mOS libSystem — NetworkExtension (onda 5 da cobertura): as classes públicas do SDK que faltavam (app push, relay,
 * filtro de URL, filtro de pacotes e de controle, helper de hotspot, EAP/Hotspot 2.0, IKEv2, Ethernet tunnel, TLS
 * antigo...). As fachadas antigas (NEVPNManager, NEProvider, NEFilterVerdict...) estão em classes_corpus.c, e as
 * classes daqui herdam delas pelo nome.
 *
 * As classes de dados guardam as propriedades no dicionário do objeto (cx_pb_bag, o mesmo de fw_intents_auth.c): o
 * getter devolve o que foi gravado, e o que não foi gravado tem o valor do objeto recém-criado do macOS (medido no
 * NetworkExtension do Mac: NEVPNIKEv2SecurityAssociationParameters nasce com AES-256, SHA-256, grupo 14 e 10 minutos,
 * NEVPNIKEv2PPKConfiguration nasce obrigatória...). As que são NSCopying/NSSecureCoding copiam e se codificam com o
 * que guardam.
 *
 * O mOS não tem o nesessionmanager nem extensão de rede instalada. O comportamento é o do macOS para um app sem a
 * permissão (entitlement) e sem extensão, medido:
 *  - NERelayManager: +sharedManager é único; carregar termina sem erro; gravar uma configuração sem nome ou sem relay
 *    dá NEConfigurationErrorDomain 2 ("configuration is invalid: ..."), e as outras gravações e a remoção dão
 *    NEConfigurationErrorDomain 10 ("permission denied"); a lista de gerenciadores vem vazia; o bloco roda na fila
 *    principal;
 *  - NEAppPushManager: a lista vem nil sem erro; gravar dá NEAppPushErrorDomain 1 (sem o bundle do provedor); carregar
 *    termina sem erro; remover dá "permission denied"; isActive é NO;
 *  - NEHotspotHelper: registrar e logoff respondem NO, e não há interfaces suportadas (nil);
 *  - NEURLFilter: sem filtro configurado, toda URL recebe NEURLFilterVerdictAllow, na mesma thread.
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_main_queue(void);
cx_class_t *cx_pb_def(cx_class_t *k, cx_class_t *m, const char *n, const char *super);
void cx_pb_props(cx_class_t *k, const char *const *names);
id cx_pb_bag(id o);
id cx_pb_err(const char *dom, long code, const char *msg);

static id cls(const char *n) { return (id)cx_class_named(n); }

#define DEF(name) cx_class_t name##_c __asm__("OBJC_CLASS_$_" #name); cx_class_t name##_m __asm__("OBJC_METACLASS_$_" #name);
DEF(NEAppPushManager) DEF(NEAppPushProvider) DEF(NEAppRule) DEF(NEDNSProxyProviderProtocol)
DEF(NEEthernetTunnelNetworkSettings) DEF(NEEthernetTunnelProvider) DEF(NEFilterBrowserFlow) DEF(NEFilterControlProvider)
DEF(NEFilterControlVerdict) DEF(NEFilterPacketContext) DEF(NEFilterPacketProvider) DEF(NEFilterRemediationVerdict)
DEF(NEFilterReport) DEF(NEFlowMetaData) DEF(NEHotspotEAPSettings) DEF(NEHotspotHS20Settings) DEF(NEHotspotHelper)
DEF(NEHotspotHelperCommand) DEF(NEHotspotHelperResponse) DEF(NEPrivateLTENetwork) DEF(NERelay) DEF(NERelayManager)
DEF(NEURLFilter) DEF(NEVPNIKEv2PPKConfiguration) DEF(NEVPNIKEv2SecurityAssociationParameters) DEF(NWTLSParameters)

/* ---------------------------------------------------------------- dicionário do objeto */
static id st_get(id o, const char *k) { return MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(k)); }
static void st_put(id o, const char *k, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(k));
}
static void st_put_copy(id o, const char *k, id v) {
    id cp = v ? MSG0(id, v, "copy") : 0;
    st_put(o, k, cp);
    if (cp) objc_release(cp);
}
static long st_long(id o, const char *k, long dflt) { id v = st_get(o, k); return v ? MSG0(long, v, "longValue") : dflt; }
static BOOL st_bool(id o, const char *k, BOOL dflt) { id v = st_get(o, k); return v ? MSG0(BOOL, v, "boolValue") : dflt; }
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }
static int is_kind(id o, cx_class_t *k) { return o && cx_is_subclass(object_getClass(o), k); }
static id empty_array(void) { return MSG0(id, cls("NSArray"), "array"); }

/* ---------------------------------------------------------------- cópia e codificação (NSCopying, NSSecureCoding) */
static id d_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id n = MSG0(id, MSG0(id, (id)object_getClass(s), "alloc"), "init");
    if (n) MSG(void, cx_pb_bag(n), "addEntriesFromDictionary:", cx_pb_bag(s));
    return n;
}
#define CODER_KEY "mOS.propriedades"
static void d_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", cx_pb_bag(s), cx_str(CODER_KEY)); }
static id d_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    id d = MSG(id, coder, "decodeObjectForKey:", cx_str(CODER_KEY));
    if (d) MSG(void, cx_pb_bag(s), "addEntriesFromDictionary:", d);
    return s;
}
static BOOL d_secure(id k, SEL c) { (void)k; (void)c; return YES; }
static void data_class(cx_class_t *k, int coding) {
    cx_add_method(k, "copyWithZone:", (void *)d_copy);
    if (!coding) return;
    cx_add_method(k, "encodeWithCoder:", (void *)d_encode);
    cx_add_method(k, "initWithCoder:", (void *)d_decode);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)d_secure);
}

/* ---------------------------------------------------------------- propriedades com apelido, cópia ou valor inicial */
/* getter -> (chave, tipo, valor inicial). Tipos: 'o' objeto, 'c' objeto copiado no setter, 'B' BOOL, 'q' NSInteger,
 * 'i' int32_t, 'w' objeto fraco (delegate). O setter é "set" + chave com a inicial maiúscula. */
typedef struct { cx_class_t *k; const char *getter, *key; char type; long dflt; } prop_t;
static const prop_t PROPS[] = {
    /* NEAppPushManager */
    {&NEAppPushManager_c, "matchSSIDs", "matchSSIDs", 'c', 0},
    {&NEAppPushManager_c, "matchPrivateLTENetworks", "matchPrivateLTENetworks", 'c', 0},
    {&NEAppPushManager_c, "matchEthernet", "matchEthernet", 'B', 0},
    {&NEAppPushManager_c, "matchMissionCriticalService", "matchMissionCriticalService", 'B', 0},
    {&NEAppPushManager_c, "providerConfiguration", "providerConfiguration", 'c', 0},
    {&NEAppPushManager_c, "providerBundleIdentifier", "providerBundleIdentifier", 'c', 0},
    {&NEAppPushManager_c, "delegate", "delegate", 'w', 0},
    {&NEAppPushManager_c, "localizedDescription", "localizedDescription", 'c', 0},
    {&NEAppPushManager_c, "isEnabled", "enabled", 'B', 0},
    /* NEAppRule (matchSigningIdentifier e matchDesignatedRequirement vêm do init) */
    {&NEAppRule_c, "matchPath", "matchPath", 'c', 0},
    {&NEAppRule_c, "matchDomains", "matchDomains", 'c', 0},
    {&NEAppRule_c, "matchTools", "matchTools", 'c', 0},
    /* NEDNSProxyProviderProtocol */
    {&NEDNSProxyProviderProtocol_c, "providerConfiguration", "providerConfiguration", 'c', 0},
    {&NEDNSProxyProviderProtocol_c, "providerBundleIdentifier", "providerBundleIdentifier", 'c', 0},
    /* NEFilterControlProvider, NEFilterPacketProvider */
    {&NEFilterControlProvider_c, "remediationMap", "remediationMap", 'c', 0},
    {&NEFilterControlProvider_c, "URLAppendStringMap", "URLAppendStringMap", 'c', 0},
    /* NEHotspotEAPSettings */
    {&NEHotspotEAPSettings_c, "supportedEAPTypes", "supportedEAPTypes", 'c', 0},
    {&NEHotspotEAPSettings_c, "username", "username", 'c', 0},
    {&NEHotspotEAPSettings_c, "outerIdentity", "outerIdentity", 'c', 0},
    {&NEHotspotEAPSettings_c, "ttlsInnerAuthenticationType", "ttlsInnerAuthenticationType", 'q', 0},
    {&NEHotspotEAPSettings_c, "password", "password", 'c', 0},
    {&NEHotspotEAPSettings_c, "trustedServerNames", "trustedServerNames", 'c', 0},
    {&NEHotspotEAPSettings_c, "isTLSClientCertificateRequired", "tlsClientCertificateRequired", 'B', 0},
    {&NEHotspotEAPSettings_c, "preferredTLSVersion", "preferredTLSVersion", 'q', 0},
    /* NEHotspotHS20Settings (domainName vem do init) */
    {&NEHotspotHS20Settings_c, "isRoamingEnabled", "roamingEnabled", 'B', 0},
    {&NEHotspotHS20Settings_c, "roamingConsortiumOIs", "roamingConsortiumOIs", 'c', 0},
    {&NEHotspotHS20Settings_c, "naiRealmNames", "naiRealmNames", 'c', 0},
    {&NEHotspotHS20Settings_c, "MCCAndMNCs", "MCCAndMNCs", 'c', 0},
    /* NEPrivateLTENetwork */
    {&NEPrivateLTENetwork_c, "mobileCountryCode", "mobileCountryCode", 'c', 0},
    {&NEPrivateLTENetwork_c, "mobileNetworkCode", "mobileNetworkCode", 'c', 0},
    {&NEPrivateLTENetwork_c, "trackingAreaCode", "trackingAreaCode", 'c', 0},
    /* NERelay */
    {&NERelay_c, "HTTP3RelayURL", "HTTP3RelayURL", 'c', 0},
    {&NERelay_c, "HTTP2RelayURL", "HTTP2RelayURL", 'c', 0},
    {&NERelay_c, "dnsOverHTTPSURL", "dnsOverHTTPSURL", 'c', 0},
    {&NERelay_c, "syntheticDNSAnswerIPv4Prefix", "syntheticDNSAnswerIPv4Prefix", 'c', 0},
    {&NERelay_c, "syntheticDNSAnswerIPv6Prefix", "syntheticDNSAnswerIPv6Prefix", 'c', 0},
    {&NERelay_c, "additionalHTTPHeaderFields", "additionalHTTPHeaderFields", 'c', 0},
    {&NERelay_c, "rawPublicKeys", "rawPublicKeys", 'c', 0},
    {&NERelay_c, "identityData", "identityData", 'c', 0},
    {&NERelay_c, "identityDataPassword", "identityDataPassword", 'c', 0},
    /* NERelayManager */
    {&NERelayManager_c, "localizedDescription", "localizedDescription", 'c', 0},
    {&NERelayManager_c, "isEnabled", "enabled", 'B', 0},
    {&NERelayManager_c, "isUIToggleEnabled", "UIToggleEnabled", 'B', 0},
    {&NERelayManager_c, "isDNSFailoverAllowed", "allowDNSFailover", 'B', 0},
    {&NERelayManager_c, "relays", "relays", 'o', 0},
    {&NERelayManager_c, "matchDomains", "matchDomains", 'c', 0},
    {&NERelayManager_c, "matchFQDNs", "matchFQDNs", 'c', 0},
    {&NERelayManager_c, "excludedDomains", "excludedDomains", 'c', 0},
    {&NERelayManager_c, "excludedFQDNs", "excludedFQDNs", 'c', 0},
    {&NERelayManager_c, "onDemandRules", "onDemandRules", 'c', 0},
    /* NEVPNIKEv2PPKConfiguration (identifier e keychainReference vêm do init) */
    {&NEVPNIKEv2PPKConfiguration_c, "isMandatory", "isMandatory", 'B', 1},
    /* NEVPNIKEv2SecurityAssociationParameters: AES-256, SHA-256, grupo 14, 10 minutos (medido) */
    {&NEVPNIKEv2SecurityAssociationParameters_c, "encryptionAlgorithm", "encryptionAlgorithm", 'q', 4},
    {&NEVPNIKEv2SecurityAssociationParameters_c, "integrityAlgorithm", "integrityAlgorithm", 'q', 3},
    {&NEVPNIKEv2SecurityAssociationParameters_c, "diffieHellmanGroup", "diffieHellmanGroup", 'q', 14},
    {&NEVPNIKEv2SecurityAssociationParameters_c, "postQuantumKeyExchangeMethods", "postQuantumKeyExchangeMethods", 'c', 0},
    {&NEVPNIKEv2SecurityAssociationParameters_c, "lifetimeMinutes", "lifetimeMinutes", 'i', 10},
    /* NWTLSParameters */
    {&NWTLSParameters_c, "TLSSessionID", "TLSSessionID", 'c', 0},
    {&NWTLSParameters_c, "SSLCipherSuites", "SSLCipherSuites", 'c', 0},
    {&NWTLSParameters_c, "minimumSSLProtocolVersion", "minimumSSLProtocolVersion", 'q', 0},
    {&NWTLSParameters_c, "maximumSSLProtocolVersion", "maximumSSLProtocolVersion", 'q', 0},
};
#define NPROPS (sizeof PROPS / sizeof PROPS[0])
/* o mesmo seletor aparece em mais de uma classe: procura pela classe do objeto (e superclasses) */
static const prop_t *prop_of(id s, SEL c, int setter) {
    const char *name = sel_getName(c);
    for (cx_class_t *k = object_getClass(s); k; k = k->super)
        for (size_t i = 0; i < NPROPS; i++) {
            if (PROPS[i].k != k) continue;
            if (!setter) { if (!strcmp(PROPS[i].getter, name)) return &PROPS[i]; continue; }
            const char *key = PROPS[i].key;
            if (strncmp(name, "set", 3) || name[3] != (key[0] >= 'a' && key[0] <= 'z' ? key[0] - 32 : key[0])) continue;
            size_t n = strlen(key + 1);
            if (!strncmp(name + 4, key + 1, n) && name[4 + n] == ':' && !name[5 + n]) return &PROPS[i];
        }
    return 0;
}
static id p_get_o(id s, SEL c) {
    const prop_t *p = prop_of(s, c, 0);
    if (!p) return 0;
    id v = st_get(s, p->key);
    if (p->type == 'w') return v ? MSG0(id, v, "nonretainedObjectValue") : 0;
    if (!v && p->k == &NEVPNIKEv2SecurityAssociationParameters_c) return empty_array();   /* postQuantum...: () */
    return v;
}
static void p_set_o(id s, SEL c, id v) {
    const prop_t *p = prop_of(s, c, 1);
    if (!p) return;
    if (p->type == 'w') st_put(s, p->key, v ? MSG(id, cls("NSValue"), "valueWithNonretainedObject:", v) : 0);
    else if (p->type == 'c') st_put_copy(s, p->key, v);
    else st_put(s, p->key, v);
}
static BOOL p_get_B(id s, SEL c) { const prop_t *p = prop_of(s, c, 0); return p ? st_bool(s, p->key, (BOOL)p->dflt) : NO; }
static void p_set_B(id s, SEL c, BOOL v) { const prop_t *p = prop_of(s, c, 1); if (p) st_put(s, p->key, num_b(v)); }
static long p_get_q(id s, SEL c) { const prop_t *p = prop_of(s, c, 0); return p ? st_long(s, p->key, p->dflt) : 0; }
static void p_set_q(id s, SEL c, long v) { const prop_t *p = prop_of(s, c, 1); if (p) st_put(s, p->key, cx_num_i(v)); }
static int p_get_i(id s, SEL c) { return (int)p_get_q(s, c); }
static void p_set_i(id s, SEL c, int v) { const prop_t *p = prop_of(s, c, 1); if (p) st_put(s, p->key, cx_num_i(v)); }
/* as classes que este arquivo definiu (se outra parte do mOS já tinha a classe, vale a dela e nada é acrescentado) */
static cx_class_t *g_mine[32];
static int g_nmine;
static int mine(cx_class_t *k) { for (int i = 0; i < g_nmine; i++) if (g_mine[i] == k) return 1; return 0; }
static void add_i(cx_class_t *k, const char *sel, void *imp) { if (mine(k)) cx_add_method(k, sel, imp); }
static void add_c(cx_class_t *k, const char *sel, void *imp) { if (mine(k)) cx_add_cmethod(k, sel, imp); }
static void reg_props(void) {
    for (size_t i = 0; i < NPROPS; i++) {
        const prop_t *p = &PROPS[i];
        if (!mine(p->k)) continue;
        char set[128];
        snprintf(set, sizeof set, "set%c%s:", p->key[0] >= 'a' && p->key[0] <= 'z' ? p->key[0] - 32 : p->key[0], p->key + 1);
        switch (p->type) {
        case 'B': cx_add_method(p->k, p->getter, (void *)p_get_B); cx_add_method(p->k, set, (void *)p_set_B); break;
        case 'q': cx_add_method(p->k, p->getter, (void *)p_get_q); cx_add_method(p->k, set, (void *)p_set_q); break;
        case 'i': cx_add_method(p->k, p->getter, (void *)p_get_i); cx_add_method(p->k, set, (void *)p_set_i); break;
        default: cx_add_method(p->k, p->getter, (void *)p_get_o); cx_add_method(p->k, set, (void *)p_set_o); break;
        }
    }
}
/* propriedades só de leitura que nascem nil/0 (o sistema preenche no macOS, ao entregar um fluxo ou um relatório) */
static id ro_obj(id s, SEL c) { return st_get(s, sel_getName(c)); }
static long ro_long(id s, SEL c) { return st_long(s, sel_getName(c), 0); }

/* ---------------------------------------------------------------- inits */
static id apprule_init1(id s, SEL c, id ident) { (void)c; if (s) st_put_copy(s, "matchSigningIdentifier", ident); return s; }
static id apprule_init2(id s, SEL c, id ident, id req) {
    (void)c;
    if (!s) return s;
    st_put_copy(s, "matchSigningIdentifier", ident);
    st_put_copy(s, "matchDesignatedRequirement", req);
    return s;
}
static id hs20_init(id s, SEL c, id domain, BOOL roaming) {
    (void)c;
    if (!s) return s;
    st_put_copy(s, "domainName", domain);
    st_put(s, "roamingEnabled", num_b(roaming));
    return s;
}
static id ppk_init(id s, SEL c, id ident, id ref) {
    (void)c;
    if (!s) return s;
    st_put_copy(s, "identifier", ident);
    st_put_copy(s, "keychainReference", ref);
    return s;
}
/* initWithTunnelRemoteAddress:ethernetAddress:mtu: grava o endereço do túnel e o MTU de NEPacketTunnelNetworkSettings */
static id eth_init(id s, SEL c, id remote, id ether, long mtu) {
    (void)c;
    if (!s) return s;
    st_put_copy(s, "tunnelRemoteAddress", remote);
    st_put_copy(s, "ethernetAddress", ether);
    st_put(s, "MTU", cx_num_i(mtu));
    return s;
}
static void set_mtu(id s, SEL c, id v) { (void)c; st_put(s, "MTU", v); }
/* setIdentity: / setTrustedServerCertificates: guardam o que receberam e respondem YES, como o macOS com argumento válido */
static BOOL eap_set_identity(id s, SEL c, id ident) { (void)c; if (!ident) return NO; st_put(s, "identity", ident); return YES; }
static BOOL eap_set_certs(id s, SEL c, id certs) { (void)c; if (!certs) return NO; st_put_copy(s, "trustedServerCertificates", certs); return YES; }

/* ---------------------------------------------------------------- veredictos de filtro */
/* os campos do veredicto do macOS (o que o -description dele lista) */
static const char *const VERDICT_KEYS[] = {"drop", "remediate", "needRules", "shouldReport", "pause", "urlAppendString", 0};
static const char *const NEWFLOW_KEYS[] = {"filterInbound", "peekInboundBytes", "filterOutbound", "peekOutboundBytes",
                                           "statisticsReportFrequency", 0};
static id verdict_new(id k, const char *flag1, const char *flag2) {
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (!o) return 0;
    if (flag1) st_put(o, flag1, num_b(YES));
    if (flag2) st_put(o, flag2, num_b(YES));
    return objc_autorelease(o);
}
static id ctl_allow(id k, SEL c, BOOL upd) { (void)c; return verdict_new(k, upd ? "updateRules" : 0, 0); }
static id ctl_drop(id k, SEL c, BOOL upd) { (void)c; return verdict_new(k, "drop", upd ? "updateRules" : 0); }
static id ctl_update(id k, SEL c) { (void)c; return verdict_new(k, "updateRules", "handledByDataProvider"); }
static id rem_allow(id k, SEL c) { (void)c; return verdict_new(k, 0, 0); }
static id rem_drop(id k, SEL c) { (void)c; return verdict_new(k, "drop", 0); }
static id rem_need(id k, SEL c) { (void)c; return verdict_new(k, "needRules", 0); }
static BOOL v_should_report(id s, SEL c) { (void)c; return st_bool(s, "shouldReport", NO); }
static void v_set_should_report(id s, SEL c, BOOL b) { (void)c; st_put(s, "shouldReport", num_b(b)); }
static void desc_add(id m, const char *key, const char *val) {
    char line[96];                               /* sem appendFormat: (variádico) por causa do arm64 */
    snprintf(line, sizeof line, "\n    %s = %s", key, val);
    MSG(void, m, "appendString:", cx_str(line));
}
static id v_description(id s, SEL c) {
    (void)c;
    id m = MSG0(id, cls("NSMutableString"), "string");
    for (int i = 0; VERDICT_KEYS[i]; i++) desc_add(m, VERDICT_KEYS[i], st_bool(s, VERDICT_KEYS[i], NO) ? "YES" : "NO");
    if (is_kind(s, &NEFilterControlVerdict_c)) {
        char num[32];
        for (int i = 0; NEWFLOW_KEYS[i]; i++) {
            if (!strncmp(NEWFLOW_KEYS[i], "peek", 4)) { snprintf(num, sizeof num, "%ld", st_long(s, NEWFLOW_KEYS[i], 0)); desc_add(m, NEWFLOW_KEYS[i], num); }
            else if (!strcmp(NEWFLOW_KEYS[i], "statisticsReportFrequency")) desc_add(m, NEWFLOW_KEYS[i], "none");
            else desc_add(m, NEWFLOW_KEYS[i], st_bool(s, NEWFLOW_KEYS[i], NO) ? "YES" : "NO");
        }
        desc_add(m, "updateRules", st_bool(s, "updateRules", NO) ? "YES" : "NO");
        desc_add(m, "handledByDataProvider", st_bool(s, "handledByDataProvider", NO) ? "YES" : "NO");
    }
    return m;
}

/* ---------------------------------------------------------------- blocos na fila principal */
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
typedef struct { void *blk; id a, b; int kind; } call_t;        /* kind 1: (id), 2: (id, id) */
static void call_main(void *ctx) {
    call_t *k = ctx;
    blk_t *b = k->blk;
    if (k->kind == 1) ((void (*)(void *, id))b->invoke)(b, k->a);
    else ((void (*)(void *, id, id))b->invoke)(b, k->a, k->b);
    _Block_release(b);
    if (k->a) objc_release(k->a);
    if (k->b) objc_release(k->b);
    free(k);
}
static void on_main(void *blk, int kind, id a, id b) {
    if (!blk) return;
    call_t *k = malloc(sizeof *k);
    if (!k) return;
    k->blk = _Block_copy(blk);
    k->a = a ? objc_retain(a) : 0;
    k->b = b ? objc_retain(b) : 0;
    k->kind = kind;
    dispatch_async_f(dispatch_get_main_queue(), k, call_main);
}
static id err_permission(void) { return cx_pb_err("NEConfigurationErrorDomain", 10, "permission denied"); }

/* ---------------------------------------------------------------- NERelayManager */
static id relay_shared(id k, SEL c) {
    (void)k; (void)c;
    static id one;
    if (!one) {
        id o = MSG0(id, MSG0(id, (id)&NERelayManager_c, "alloc"), "init");
        if (!__sync_bool_compare_and_swap(&one, (id)0, o)) objc_release(o);
    }
    return one;
}
static void relay_load(id s, SEL c, void *blk) { (void)s; (void)c; on_main(blk, 1, 0, 0); }
static void relay_save(id s, SEL c, void *blk) {
    (void)c;
    id name = st_get(s, "localizedDescription"), relays = st_get(s, "relays");
    int no_name = !name || !MSG0(u64, name, "length"), no_relays = !relays || !MSG0(u64, relays, "count");
    id e;
    if (no_name || no_relays) {
        char msg[96];
        snprintf(msg, sizeof msg, "configuration is invalid: %s%s%s", no_name ? "Missing name" : "",
                 no_name && no_relays ? "\n" : "", no_relays ? "Missing relays" : "");
        e = cx_pb_err("NEConfigurationErrorDomain", 2, msg);
    } else e = err_permission();          /* sem o entitlement de relay */
    on_main(blk, 1, e, 0);
}
static void relay_remove(id s, SEL c, void *blk) { (void)s; (void)c; on_main(blk, 1, err_permission(), 0); }
static void relay_load_all(id k, SEL c, void *blk) { (void)k; (void)c; on_main(blk, 2, empty_array(), 0); }
static void relay_last_errors(id s, SEL c, double secs, void *blk) { (void)s; (void)c; (void)secs; on_main(blk, 1, 0, 0); }

/* ---------------------------------------------------------------- NEAppPushManager */
static void push_load_all(id k, SEL c, void *blk) { (void)k; (void)c; on_main(blk, 2, 0, 0); }
static void push_load(id s, SEL c, void *blk) { (void)s; (void)c; on_main(blk, 1, 0, 0); }
static void push_save(id s, SEL c, void *blk) {
    (void)c;
    id name = st_get(s, "localizedDescription");
    int no_name = !name || !MSG0(u64, name, "length");
    char msg[96];
    /* não há extensão de app push instalada: o provedor nunca é achado */
    snprintf(msg, sizeof msg, "%sprovider bundle identifier not found", no_name ? "Missing name\n" : "");
    on_main(blk, 1, cx_pb_err("NEAppPushErrorDomain", 1, msg), 0);
}
static void push_remove(id s, SEL c, void *blk) { (void)s; (void)c; on_main(blk, 1, err_permission(), 0); }
static BOOL push_active(id s, SEL c) { (void)s; (void)c; return NO; }       /* nunca há sessão de app push ativa */

/* ---------------------------------------------------------------- NEHotspotHelper e comandos */
/* sem o entitlement de helper de hotspot o macOS recusa o registro e o logoff, e não lista interfaces */
static BOOL hh_register(id k, SEL c, id opts, void *queue, void *handler) { (void)k; (void)c; (void)opts; (void)queue; (void)handler; return NO; }
static BOOL hh_logoff(id k, SEL c, id net) { (void)k; (void)c; (void)net; return NO; }
static id hh_interfaces(id k, SEL c) { (void)k; (void)c; return 0; }
static id cmd_response(id s, SEL c, long result) {
    (void)c;
    id r = MSG0(id, MSG0(id, (id)&NEHotspotHelperResponse_c, "alloc"), "init");
    if (!r) return 0;
    st_put(r, "result", cx_num_i(result));
    st_put(r, "commandType", cx_num_i(st_long(s, "commandType", 0)));
    return objc_autorelease(r);
}
static void resp_set_network(id s, SEL c, id net) { (void)c; st_put(s, "network", net); }
static void resp_set_list(id s, SEL c, id list) { (void)c; st_put_copy(s, "networkList", list); }

/* ---------------------------------------------------------------- NEURLFilter */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, long); } blk_l_t;
static void urlf_verdict(id k, SEL c, id url, void *blk) {
    (void)k; (void)c; (void)url;
    if (blk) ((blk_l_t *)blk)->invoke(blk, 2);             /* NEURLFilterVerdictAllow: não há filtro configurado */
}

/* ---------------------------------------------------------------- NEFilterPacketProvider */
static id pkt_handler(id s, SEL c) { (void)c; return st_get(s, "packetHandler"); }
static void pkt_set_handler(id s, SEL c, void *b) {
    (void)c;
    id cp = b ? (id)_Block_copy(b) : 0;
    st_put(s, "packetHandler", cp);
    if (cp) _Block_release(cp);
}

/* ---------------------------------------------------------------- registro */

/* NetworkExtension.tbd: valores fora dos headers públicos, lidos do framework do macOS */
const long kNEProfilePayloadTypeNone = 0;
const unsigned char g_cfil_flow_uuid_template[16] = {0xd8, 0x9b, 0x5b, 0x5d, 0x79, 0x3c, 0x49, 0x40, 0, 0, 0, 0, 0, 0, 0, 0};
const unsigned char g_provider_host_primary_neagent_instance_id[16] = {0x87, 0x85, 0x68, 0xf8, 0xcc, 0xe5, 0x41, 0x57,
                                                                       0x83, 0x15, 0x22, 0xf2, 0x0d, 0xc8, 0xfb, 0x0a};

void cx_netext_onda5_init(void) {
    static int done;
    if (done++) return;
    /* superclasses: as fachadas de classes_corpus.c (cx_corpus_classes_init precisa ter rodado antes) */
    static const struct { cx_class_t *c, *m; const char *name, *super; int data; } T[] = {
        {&NEAppPushManager_c, &NEAppPushManager_m, "NEAppPushManager", "NSObject", 0},
        {&NEAppPushProvider_c, &NEAppPushProvider_m, "NEAppPushProvider", "NEProvider", 0},
        {&NEAppRule_c, &NEAppRule_m, "NEAppRule", "NSObject", 2},
        {&NEDNSProxyProviderProtocol_c, &NEDNSProxyProviderProtocol_m, "NEDNSProxyProviderProtocol", "NEVPNProtocol", 0},
        {&NEEthernetTunnelNetworkSettings_c, &NEEthernetTunnelNetworkSettings_m, "NEEthernetTunnelNetworkSettings", "NEPacketTunnelNetworkSettings", 0},
        {&NEEthernetTunnelProvider_c, &NEEthernetTunnelProvider_m, "NEEthernetTunnelProvider", "NEPacketTunnelProvider", 0},
        {&NEFilterBrowserFlow_c, &NEFilterBrowserFlow_m, "NEFilterBrowserFlow", "NEFilterFlow", 2},
        {&NEFilterControlProvider_c, &NEFilterControlProvider_m, "NEFilterControlProvider", "NEFilterProvider", 0},
        {&NEFilterControlVerdict_c, &NEFilterControlVerdict_m, "NEFilterControlVerdict", "NEFilterNewFlowVerdict", 2},
        {&NEFilterPacketContext_c, &NEFilterPacketContext_m, "NEFilterPacketContext", "NSObject", 0},
        {&NEFilterPacketProvider_c, &NEFilterPacketProvider_m, "NEFilterPacketProvider", "NEFilterProvider", 0},
        {&NEFilterRemediationVerdict_c, &NEFilterRemediationVerdict_m, "NEFilterRemediationVerdict", "NEFilterVerdict", 2},
        {&NEFilterReport_c, &NEFilterReport_m, "NEFilterReport", "NSObject", 2},
        {&NEFlowMetaData_c, &NEFlowMetaData_m, "NEFlowMetaData", "NSObject", 2},
        {&NEHotspotEAPSettings_c, &NEHotspotEAPSettings_m, "NEHotspotEAPSettings", "NSObject", 2},
        {&NEHotspotHS20Settings_c, &NEHotspotHS20Settings_m, "NEHotspotHS20Settings", "NSObject", 2},
        {&NEHotspotHelper_c, &NEHotspotHelper_m, "NEHotspotHelper", "NSObject", 0},
        {&NEHotspotHelperCommand_c, &NEHotspotHelperCommand_m, "NEHotspotHelperCommand", "NSObject", 0},
        {&NEHotspotHelperResponse_c, &NEHotspotHelperResponse_m, "NEHotspotHelperResponse", "NSObject", 0},
        {&NEPrivateLTENetwork_c, &NEPrivateLTENetwork_m, "NEPrivateLTENetwork", "NSObject", 2},
        {&NERelay_c, &NERelay_m, "NERelay", "NSObject", 2},
        {&NERelayManager_c, &NERelayManager_m, "NERelayManager", "NSObject", 0},
        {&NEURLFilter_c, &NEURLFilter_m, "NEURLFilter", "NSObject", 0},
        {&NEVPNIKEv2PPKConfiguration_c, &NEVPNIKEv2PPKConfiguration_m, "NEVPNIKEv2PPKConfiguration", "NSObject", 1},
        {&NEVPNIKEv2SecurityAssociationParameters_c, &NEVPNIKEv2SecurityAssociationParameters_m, "NEVPNIKEv2SecurityAssociationParameters", "NSObject", 2},
        {&NWTLSParameters_c, &NWTLSParameters_m, "NWTLSParameters", "NSObject", 0},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        if (cx_pb_def(T[i].c, T[i].m, T[i].name, T[i].super) != T[i].c) continue;   /* outra parte do mOS já tem */
        g_mine[g_nmine++] = T[i].c;
        if (T[i].data) data_class(T[i].c, T[i].data == 2);
    }
    reg_props();

    /* NEAppRule */
    add_i(&NEAppRule_c, "initWithSigningIdentifier:", (void *)apprule_init1);
    add_i(&NEAppRule_c, "initWithSigningIdentifier:designatedRequirement:", (void *)apprule_init2);
    add_i(&NEAppRule_c, "matchSigningIdentifier", (void *)ro_obj);
    add_i(&NEAppRule_c, "matchDesignatedRequirement", (void *)ro_obj);
    /* NEHotspotHS20Settings, NEHotspotEAPSettings */
    add_i(&NEHotspotHS20Settings_c, "initWithDomainName:roamingEnabled:", (void *)hs20_init);
    add_i(&NEHotspotHS20Settings_c, "domainName", (void *)ro_obj);
    add_i(&NEHotspotEAPSettings_c, "setIdentity:", (void *)eap_set_identity);
    add_i(&NEHotspotEAPSettings_c, "setTrustedServerCertificates:", (void *)eap_set_certs);
    /* NEVPNIKEv2PPKConfiguration */
    add_i(&NEVPNIKEv2PPKConfiguration_c, "initWithIdentifier:keychainReference:", (void *)ppk_init);
    add_i(&NEVPNIKEv2PPKConfiguration_c, "identifier", (void *)ro_obj);
    add_i(&NEVPNIKEv2PPKConfiguration_c, "keychainReference", (void *)ro_obj);
    /* NEEthernetTunnelNetworkSettings: o endereço do túnel e o MTU são das superclasses, que no mOS não os guardam */
    add_i(&NEEthernetTunnelNetworkSettings_c, "initWithTunnelRemoteAddress:ethernetAddress:mtu:", (void *)eth_init);
    add_i(&NEEthernetTunnelNetworkSettings_c, "ethernetAddress", (void *)ro_obj);
    if (!cx_lookup(NEEthernetTunnelNetworkSettings_c.super, sel_registerName("tunnelRemoteAddress")))
        add_i(&NEEthernetTunnelNetworkSettings_c, "tunnelRemoteAddress", (void *)ro_obj);
    if (!cx_lookup(NEEthernetTunnelNetworkSettings_c.super, sel_registerName("MTU"))) {
        add_i(&NEEthernetTunnelNetworkSettings_c, "MTU", (void *)ro_obj);
        add_i(&NEEthernetTunnelNetworkSettings_c, "setMTU:", (void *)set_mtu);
    }
    /* fluxos, metadados, relatório: só leitura, preenchidos pelo sistema no macOS */
    static const char *const flow_props[] = {"request", "response", "parentURL", 0};
    for (int i = 0; flow_props[i]; i++) add_i(&NEFilterBrowserFlow_c, flow_props[i], (void *)ro_obj);
    static const char *const meta_props[] = {"sourceAppUniqueIdentifier", "sourceAppSigningIdentifier", "sourceAppAuditToken",
                                             "filterFlowIdentifier", 0};
    for (int i = 0; meta_props[i]; i++) add_i(&NEFlowMetaData_c, meta_props[i], (void *)ro_obj);
    add_i(&NEFilterReport_c, "flow", (void *)ro_obj);
    static const char *const rep_props[] = {"action", "event", "bytesInboundCount", "bytesOutboundCount", 0};
    for (int i = 0; rep_props[i]; i++) add_i(&NEFilterReport_c, rep_props[i], (void *)ro_long);
    add_i(&NEAppPushProvider_c, "providerConfiguration", (void *)ro_obj);
    /* veredictos */
    add_c(&NEFilterControlVerdict_c, "allowVerdictWithUpdateRules:", (void *)ctl_allow);
    add_c(&NEFilterControlVerdict_c, "dropVerdictWithUpdateRules:", (void *)ctl_drop);
    add_c(&NEFilterControlVerdict_c, "updateRules", (void *)ctl_update);
    add_c(&NEFilterRemediationVerdict_c, "allowVerdict", (void *)rem_allow);
    add_c(&NEFilterRemediationVerdict_c, "dropVerdict", (void *)rem_drop);
    add_c(&NEFilterRemediationVerdict_c, "needRulesVerdict", (void *)rem_need);
    cx_class_t *verdicts[] = {&NEFilterControlVerdict_c, &NEFilterRemediationVerdict_c};
    for (int i = 0; i < 2; i++) {
        add_i(verdicts[i], "description", (void *)v_description);
        if (!cx_lookup(verdicts[i]->super, sel_registerName("shouldReport"))) {
            add_i(verdicts[i], "shouldReport", (void *)v_should_report);
            add_i(verdicts[i], "setShouldReport:", (void *)v_set_should_report);
        }
    }
    /* provedores de filtro */
    add_i(&NEFilterPacketProvider_c, "packetHandler", (void *)pkt_handler);
    add_i(&NEFilterPacketProvider_c, "setPacketHandler:", (void *)pkt_set_handler);
    /* NERelayManager */
    add_c(&NERelayManager_c, "sharedManager", (void *)relay_shared);
    add_c(&NERelayManager_c, "loadAllManagersFromPreferencesWithCompletionHandler:", (void *)relay_load_all);
    add_i(&NERelayManager_c, "loadFromPreferencesWithCompletionHandler:", (void *)relay_load);
    add_i(&NERelayManager_c, "saveToPreferencesWithCompletionHandler:", (void *)relay_save);
    add_i(&NERelayManager_c, "removeFromPreferencesWithCompletionHandler:", (void *)relay_remove);
    add_i(&NERelayManager_c, "getLastClientErrors:completionHandler:", (void *)relay_last_errors);
    /* NEAppPushManager */
    add_c(&NEAppPushManager_c, "loadAllFromPreferencesWithCompletionHandler:", (void *)push_load_all);
    add_i(&NEAppPushManager_c, "loadFromPreferencesWithCompletionHandler:", (void *)push_load);
    add_i(&NEAppPushManager_c, "saveToPreferencesWithCompletionHandler:", (void *)push_save);
    add_i(&NEAppPushManager_c, "removeFromPreferencesWithCompletionHandler:", (void *)push_remove);
    add_i(&NEAppPushManager_c, "isActive", (void *)push_active);
    /* NEHotspotHelper */
    add_c(&NEHotspotHelper_c, "registerWithOptions:queue:handler:", (void *)hh_register);
    add_c(&NEHotspotHelper_c, "logoff:", (void *)hh_logoff);
    add_c(&NEHotspotHelper_c, "supportedNetworkInterfaces", (void *)hh_interfaces);
    add_i(&NEHotspotHelperCommand_c, "commandType", (void *)ro_long);
    add_i(&NEHotspotHelperCommand_c, "network", (void *)ro_obj);
    add_i(&NEHotspotHelperCommand_c, "networkList", (void *)ro_obj);
    add_i(&NEHotspotHelperCommand_c, "createResponse:", (void *)cmd_response);
    add_i(&NEHotspotHelperResponse_c, "setNetwork:", (void *)resp_set_network);
    add_i(&NEHotspotHelperResponse_c, "setNetworkList:", (void *)resp_set_list);
    /* NEURLFilter */
    add_c(&NEURLFilter_c, "verdictForURL:completionHandler:", (void *)urlf_verdict);
}
