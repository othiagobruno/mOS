/*
 * mOS libSystem — NetworkExtension (onda 13 da cobertura): as preferências de VPN de verdade (NEVPNManager,
 * NETunnelProviderManager, os protocolos NEVPNProtocol* e as regras sob demanda), a conexão sem túnel
 * (NEVPNConnection, NETunnelProviderSession) e os métodos ObjC que o overlay Swift do NetworkExtension
 * (userland/sdk/swift-objc/NetworkExtension) chama por baixo: as regras de rede com nw_endpoint_t, os fluxos de app
 * proxy e o NEHotspotHelperCommand.interface. As fachadas das classes estão em classes_corpus.c e netext_onda5.c;
 * os métodos daqui as completam (o cx_add_method mais novo é o que vale).
 *
 * Medido no NetworkExtension do Mac (macOS 27.2, app sem a permissão de VPN e sem extensão):
 *  - um gerenciador novo (o +sharedManager antes de carregar e um NETunnelProviderManager novo) nasce com
 *    enabled = YES, sem descrição, sem protocolo, onDemandEnabled = NO, sem regras e com a conexão Invalid (0);
 *    depois de carregar sem nada guardado, o +sharedManager fica com enabled = NO;
 *  - carregar termina sem erro, e o bloco roda fora da thread principal (o de +loadAll... também);
 *  - startVPNTunnel sem configuração guardada: NEVPNErrorDomain 1, sem userInfo;
 *  - gravar sem protocolo (ou com um protocolo de outro tipo): NEVPNErrorDomain 1 "Missing protocol or protocol has
 *    invalid type"; um IKEv2 sem método de autenticação e sem autenticação estendida: 1 "Unsupported
 *    authenticationMethod"; um NETunnelProviderProtocol cujo provedor não é uma extensão do app: 1 "Missing plugin
 *    type";
 *  - os valores iniciais dos protocolos: excludeCellularServices, excludeAPNs e excludeDeviceCommunication YES e o
 *    resto NO; o NEVPNProtocolIPSec nasce com useExtendedAuthentication YES e o IKEv2 com NO; o IKEv2 tem detecção
 *    de par morto média (2), certificado RSA (1), IKE SA de 60 minutos e child SA de 30; NETunnelProviderManager tem
 *    roteamento por destino (1) e +forPerAppVPN por app de origem (2); as regras sob demanda têm a ação da classe
 *    (Connect 1, Disconnect 2, EvaluateConnection 3, Ignore 4) e interfaceTypeMatch Any (0).
 *
 * O que muda no mOS: não há o nesessionmanager, então a configuração gravada fica nas preferências do próprio app
 * (NSUserDefaults, chaves mOS.NetworkExtension.*) e volta no carregamento, como um perfil instalado; gravar e remover
 * funcionam sem a permissão. Não há cliente IPsec nem extensão de túnel que rode: a conexão de uma configuração
 * gravada fica Disconnected (1), e startVPNTunnel passa por Connecting e volta a Disconnected, com o último erro em
 * NEVPNConnectionErrorDomain: 12 (PluginFailed) para túnel de extensão e 4 (ConfigurationFailed) para IPsec/IKEv2
 * (a escolha do código não foi medida). Os fluxos de app proxy só existem quando o sistema os entrega; um fluxo
 * criado pelo app não está ligado a nada, e abrir, ler e escrever terminam com NEAppProxyErrorDomain 1
 * (NotConnected).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_main_queue(void);
void *dispatch_get_global_queue(long prio, unsigned long flags);
id cx_pb_bag(id o);
id cx_pb_err(const char *dom, long code, const char *msg);
id objc_getAssociatedObject(id o, const void *key);
void objc_setAssociatedObject(id o, const void *key, id v, long policy);

static id cls(const char *n) { return (id)cx_class_named(n); }
static int is_kind(id o, const char *n) {
    cx_class_t *k = cx_class_named(n);
    return o && k && cx_is_subclass(object_getClass(o), k);
}

/* ---------------------------------------------------------------- dicionário do objeto (cx_pb_bag) */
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
static void st_put_bool(id o, const char *k, BOOL b) { st_put(o, k, MSG(id, cls("NSNumber"), "numberWithBool:", b)); }
static void st_put_long(id o, const char *k, long v) { st_put(o, k, cx_num_i(v)); }
static id empty_array(void) { return MSG0(id, cls("NSArray"), "array"); }
static id ro_obj(id s, SEL c) { return st_get(s, sel_getName(c)); }

/* NSError sem userInfo (startVPNTunnel no Mac) ou com a descrição */
static id err_plain(const char *dom, long code) {
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str(dom), code, (id)0);
}

/* ---------------------------------------------------------------- blocos e entrega assíncrona */
typedef struct { void *isa; int flags, res; void *invoke; } blk_t;
typedef struct { blk_t *b; id a, e; int kind; } call_t;
enum { CALL_E, CALL_AE, CALL_AAE };      /* ^(NSError*), ^(id, NSError*), ^(id, id, NSError*) */
static void call_run(void *ctx) {
    call_t *k = ctx;
    if (k->kind == CALL_E) ((void (*)(void *, id))k->b->invoke)(k->b, k->e);
    else if (k->kind == CALL_AE) ((void (*)(void *, id, id))k->b->invoke)(k->b, k->a, k->e);
    else ((void (*)(void *, id, id, id))k->b->invoke)(k->b, k->a, 0, k->e);
    _Block_release(k->b);
    if (k->a) objc_release(k->a);
    if (k->e) objc_release(k->e);
    free(k);
}
static void deliver(void *q, blk_t *b, int kind, id a, id e) {
    if (!b || !b->invoke) return;
    call_t *k = malloc(sizeof *k);
    if (!k) return;
    k->b = (blk_t *)_Block_copy(b);
    k->a = a ? objc_retain(a) : 0;
    k->e = e ? objc_retain(e) : 0;
    k->kind = kind;
    dispatch_async_f(q, k, call_run);
}
static void *bg_queue(void) { return dispatch_get_global_queue(0, 0); }

/* ---------------------------------------------------------------- propriedades guardadas */
/* getter -> (chave, tipo, valor inicial). Tipos: 'o' objeto, 'c' copiado no setter, 'B' BOOL, 'q' NSInteger,
 * 'i' int32_t; maiúscula = só leitura (sem setter). O setter é "set" + chave com a inicial maiúscula. */
typedef struct { const char *klass, *getter, *key; char type; long dflt; } prop_t;
static const prop_t PROPS[] = {
    /* NEVPNManager (o protocolo antigo "protocol" é o mesmo protocolConfiguration) */
    {"NEVPNManager", "localizedDescription", "localizedDescription", 'c', 0},
    {"NEVPNManager", "protocolConfiguration", "protocolConfiguration", 'o', 0},
    {"NEVPNManager", "protocol", "protocolConfiguration", 'O', 0},
    {"NEVPNManager", "isEnabled", "enabled", 'B', 1},
    {"NEVPNManager", "isOnDemandEnabled", "onDemandEnabled", 'B', 0},
    {"NEVPNManager", "onDemandRules", "onDemandRules", 'c', 0},
    /* NETunnelProviderManager */
    {"NETunnelProviderManager", "routingMethod", "routingMethod", 'Q', 1},
    {"NETunnelProviderManager", "safariDomains", "safariDomains", 'c', 0},
    {"NETunnelProviderManager", "mailDomains", "mailDomains", 'c', 0},
    {"NETunnelProviderManager", "calendarDomains", "calendarDomains", 'c', 0},
    {"NETunnelProviderManager", "contactsDomains", "contactsDomains", 'c', 0},
    {"NETunnelProviderManager", "appRules", "appRules", 'c', 0},
    {"NETunnelProviderManager", "excludedDomains", "excludedDomains", 'c', 0},
    {"NETunnelProviderManager", "associatedDomains", "associatedDomains", 'c', 0},
    /* NEVPNProtocol */
    {"NEVPNProtocol", "serverAddress", "serverAddress", 'c', 0},
    {"NEVPNProtocol", "username", "username", 'c', 0},
    {"NEVPNProtocol", "passwordReference", "passwordReference", 'c', 0},
    {"NEVPNProtocol", "identityReference", "identityReference", 'c', 0},
    {"NEVPNProtocol", "identityData", "identityData", 'c', 0},
    {"NEVPNProtocol", "identityDataPassword", "identityDataPassword", 'c', 0},
    {"NEVPNProtocol", "disconnectOnSleep", "disconnectOnSleep", 'B', 0},
    {"NEVPNProtocol", "proxySettings", "proxySettings", 'c', 0},
    {"NEVPNProtocol", "includeAllNetworks", "includeAllNetworks", 'B', 0},
    {"NEVPNProtocol", "excludeLocalNetworks", "excludeLocalNetworks", 'B', 0},
    {"NEVPNProtocol", "excludeCellularServices", "excludeCellularServices", 'B', 1},
    {"NEVPNProtocol", "excludeAPNs", "excludeAPNs", 'B', 1},
    {"NEVPNProtocol", "excludeDeviceCommunication", "excludeDeviceCommunication", 'B', 1},
    {"NEVPNProtocol", "enforceRoutes", "enforceRoutes", 'B', 0},
    {"NEVPNProtocol", "sliceUUID", "sliceUUID", 'c', 0},
    /* NETunnelProviderProtocol */
    {"NETunnelProviderProtocol", "providerConfiguration", "providerConfiguration", 'c', 0},
    {"NETunnelProviderProtocol", "providerBundleIdentifier", "providerBundleIdentifier", 'c', 0},
    /* NEVPNProtocolIKEv2 antes do IPSec: a busca sobe da classe do objeto, e o IKEv2 nasce sem autenticação
     * estendida */
    {"NEVPNProtocolIKEv2", "useExtendedAuthentication", "useExtendedAuthentication", 'B', 0},
    {"NEVPNProtocolIKEv2", "deadPeerDetectionRate", "deadPeerDetectionRate", 'q', 2},
    {"NEVPNProtocolIKEv2", "serverCertificateIssuerCommonName", "serverCertificateIssuerCommonName", 'c', 0},
    {"NEVPNProtocolIKEv2", "serverCertificateCommonName", "serverCertificateCommonName", 'c', 0},
    {"NEVPNProtocolIKEv2", "certificateType", "certificateType", 'q', 1},
    {"NEVPNProtocolIKEv2", "useConfigurationAttributeInternalIPSubnet", "useConfigurationAttributeInternalIPSubnet", 'B', 0},
    {"NEVPNProtocolIKEv2", "disableMOBIKE", "disableMOBIKE", 'B', 0},
    {"NEVPNProtocolIKEv2", "disableRedirect", "disableRedirect", 'B', 0},
    {"NEVPNProtocolIKEv2", "enablePFS", "enablePFS", 'B', 0},
    {"NEVPNProtocolIKEv2", "allowPostQuantumKeyExchangeFallback", "allowPostQuantumKeyExchangeFallback", 'B', 0},
    {"NEVPNProtocolIKEv2", "enableRevocationCheck", "enableRevocationCheck", 'B', 0},
    {"NEVPNProtocolIKEv2", "strictRevocationCheck", "strictRevocationCheck", 'B', 0},
    {"NEVPNProtocolIKEv2", "minimumTLSVersion", "minimumTLSVersion", 'q', 0},
    {"NEVPNProtocolIKEv2", "maximumTLSVersion", "maximumTLSVersion", 'q', 0},
    {"NEVPNProtocolIKEv2", "enableFallback", "enableFallback", 'B', 0},
    {"NEVPNProtocolIKEv2", "mtu", "mtu", 'q', 0},
    {"NEVPNProtocolIKEv2", "ppkConfiguration", "ppkConfiguration", 'c', 0},
    /* NEVPNProtocolIPSec */
    {"NEVPNProtocolIPSec", "authenticationMethod", "authenticationMethod", 'q', 0},
    {"NEVPNProtocolIPSec", "useExtendedAuthentication", "useExtendedAuthentication", 'B', 1},
    {"NEVPNProtocolIPSec", "sharedSecretReference", "sharedSecretReference", 'c', 0},
    {"NEVPNProtocolIPSec", "localIdentifier", "localIdentifier", 'c', 0},
    {"NEVPNProtocolIPSec", "remoteIdentifier", "remoteIdentifier", 'c', 0},
    /* regras sob demanda: a ação é da classe */
    {"NEOnDemandRuleConnect", "action", "action", 'Q', 1},
    {"NEOnDemandRuleDisconnect", "action", "action", 'Q', 2},
    {"NEOnDemandRuleEvaluateConnection", "action", "action", 'Q', 3},
    {"NEOnDemandRuleIgnore", "action", "action", 'Q', 4},
    {"NEOnDemandRuleEvaluateConnection", "connectionRules", "connectionRules", 'c', 0},
    {"NEOnDemandRule", "action", "action", 'Q', 1},
    {"NEOnDemandRule", "DNSSearchDomainMatch", "DNSSearchDomainMatch", 'c', 0},
    {"NEOnDemandRule", "DNSServerAddressMatch", "DNSServerAddressMatch", 'c', 0},
    {"NEOnDemandRule", "interfaceTypeMatch", "interfaceTypeMatch", 'q', 0},
    {"NEOnDemandRule", "SSIDMatch", "SSIDMatch", 'c', 0},
    {"NEOnDemandRule", "probeURL", "probeURL", 'c', 0},
    {"NEEvaluateConnectionRule", "action", "action", 'Q', 1},
    {"NEEvaluateConnectionRule", "matchDomains", "matchDomains", 'O', 0},
    {"NEEvaluateConnectionRule", "useDNSServers", "useDNSServers", 'c', 0},
    {"NEEvaluateConnectionRule", "probeURL", "probeURL", 'c', 0},
    /* NENetworkRule (os inits gravam) */
    {"NENetworkRule", "matchRemoteHostOrNetworkEndpoint", "matchRemoteHostOrNetworkEndpoint", 'O', 0},
    {"NENetworkRule", "matchRemotePrefix", "matchRemotePrefix", 'Q', 0},
    {"NENetworkRule", "matchLocalNetworkEndpoint", "matchLocalNetworkEndpoint", 'O', 0},
    {"NENetworkRule", "matchLocalPrefix", "matchLocalPrefix", 'Q', 0},
    {"NENetworkRule", "matchProtocol", "matchProtocol", 'Q', 0},
    {"NENetworkRule", "matchDirection", "matchDirection", 'Q', 0},
    /* NEAppProxyFlow: a interface de saída que o provedor escolhe */
    {"NEAppProxyFlow", "networkInterface", "networkInterface", 'o', 0},
};
#define NPROPS (sizeof PROPS / sizeof PROPS[0])
static cx_class_t *g_pk[NPROPS];
static int up(char t) { return t >= 'A' && t <= 'Z'; }
static char low(char t) { return up(t) ? (char)(t + 32) : t; }

/* o mesmo seletor aparece em mais de uma classe: procura pela classe do objeto e sobe */
static const prop_t *prop_of(id s, SEL c, int setter) {
    const char *name = sel_getName(c);
    for (cx_class_t *k = object_getClass(s); k; k = k->super)
        for (size_t i = 0; i < NPROPS; i++) {
            if (g_pk[i] != k) continue;
            if (!setter) { if (!strcmp(PROPS[i].getter, name)) return &PROPS[i]; continue; }
            if (up(PROPS[i].type)) continue;
            const char *key = PROPS[i].key;
            if (strncmp(name, "set", 3) || name[3] != (key[0] >= 'a' && key[0] <= 'z' ? key[0] - 32 : key[0])) continue;
            size_t n = strlen(key + 1);
            if (!strncmp(name + 4, key + 1, n) && name[4 + n] == ':' && !name[5 + n]) return &PROPS[i];
        }
    return 0;
}
static id p_get_o(id s, SEL c) {
    const prop_t *p = prop_of(s, c, 0);
    id v = p ? st_get(s, p->key) : 0;
    /* as listas de domínios do NETunnelProviderManager nascem vazias, não nil (medido) */
    if (!v && p && !strcmp(p->klass, "NETunnelProviderManager")) return empty_array();
    return v;
}
static void p_set_o(id s, SEL c, id v) {
    const prop_t *p = prop_of(s, c, 1);
    if (!p) return;
    if (p->type == 'c') st_put_copy(s, p->key, v);
    else st_put(s, p->key, v);
}
static BOOL p_get_B(id s, SEL c) { const prop_t *p = prop_of(s, c, 0); return p ? st_bool(s, p->key, (BOOL)p->dflt) : NO; }
static void p_set_B(id s, SEL c, BOOL v) { const prop_t *p = prop_of(s, c, 1); if (p) st_put_bool(s, p->key, v); }
static long p_get_q(id s, SEL c) { const prop_t *p = prop_of(s, c, 0); return p ? st_long(s, p->key, p->dflt) : 0; }
static void p_set_q(id s, SEL c, long v) { const prop_t *p = prop_of(s, c, 1); if (p) st_put_long(s, p->key, v); }

static void reg_props(void) {
    for (size_t i = 0; i < NPROPS; i++) {
        const prop_t *p = &PROPS[i];
        cx_class_t *k = g_pk[i] = cx_class_named(p->klass);
        if (!k) continue;
        char set[128];
        snprintf(set, sizeof set, "set%c%s:", p->key[0] >= 'a' && p->key[0] <= 'z' ? p->key[0] - 32 : p->key[0], p->key + 1);
        char t = low(p->type);
        void *g = t == 'b' ? (void *)p_get_B : t == 'q' ? (void *)p_get_q : (void *)p_get_o;
        void *st = t == 'b' ? (void *)p_set_B : t == 'q' ? (void *)p_set_q : (void *)p_set_o;
        cx_add_method(k, p->getter, g);
        if (!up(p->type)) cx_add_method(k, set, st);
    }
}

/* ---------------------------------------------------------------- cópia e codificação */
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
static BOOL d_secure(id s, SEL c) { (void)s; (void)c; return YES; }
static void reg_coding(const char *n) {
    cx_class_t *k = cx_class_named(n);
    if (!k) return;
    cx_add_method(k, "copyWithZone:", (void *)d_copy);
    cx_add_method(k, "encodeWithCoder:", (void *)d_encode);
    cx_add_method(k, "initWithCoder:", (void *)d_decode);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)d_secure);
}

/* ---------------------------------------------------------------- IKEv2: os parâmetros das SAs */
/* só leitura, criados no primeiro acesso com a vida do IKE (60 min) e da child SA (30 min), medidos */
static id sa_params(id s, const char *key, int minutes) {
    id v = st_get(s, key);
    if (v) return v;
    v = MSG0(id, MSG0(id, cls("NEVPNIKEv2SecurityAssociationParameters"), "alloc"), "init");
    if (!v) return 0;
    MSG(void, v, "setLifetimeMinutes:", (int)minutes);
    st_put(s, key, v);
    objc_release(v);
    return v;
}
static id ike_sa(id s, SEL c) { (void)c; return sa_params(s, "IKESecurityAssociationParameters", 60); }
static id child_sa(id s, SEL c) { (void)c; return sa_params(s, "childSecurityAssociationParameters", 30); }

/* ---------------------------------------------------------------- NEEvaluateConnectionRule */
static id ecr_init(id s, SEL c, id domains, long action) {
    (void)c;
    if (!s) return s;
    st_put_copy(s, "matchDomains", domains ? domains : empty_array());
    st_put_long(s, "action", action);
    return s;
}

/* ---------------------------------------------------------------- serialização das preferências */
/* valor de plist como está; NSURL como {"$url": ...}; objeto do NetworkExtension como {"$class", "$props"} com o
 * dicionário dele; nw_* e o resto ficam de fora (só valem enquanto o processo vive) */
static id enc(id v);
static id enc_arr(id a) {
    id out = MSG0(id, cls("NSMutableArray"), "array");
    long n = MSG0(long, a, "count");
    for (long i = 0; i < n; i++) {
        id e = enc(MSG(id, a, "objectAtIndex:", (unsigned long)i));
        if (e) MSG(void, out, "addObject:", e);
    }
    return out;
}
static id enc_dict(id d) {
    id out = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    id keys = MSG0(id, d, "allKeys");
    long n = MSG0(long, keys, "count");
    for (long i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", (unsigned long)i);
        id e = enc(MSG(id, d, "objectForKey:", k));
        if (e && cx_is_str(k)) MSG(void, out, "setObject:forKey:", e, k);
    }
    return out;
}
static id enc(id v) {
    if (!v) return 0;
    if (is_kind(v, "NSString") || is_kind(v, "NSNumber") || is_kind(v, "NSData") || is_kind(v, "NSDate")) return v;
    if (is_kind(v, "NSArray")) return enc_arr(v);
    if (is_kind(v, "NSDictionary")) return enc_dict(v);
    if (is_kind(v, "NSURL")) {
        id s = MSG0(id, v, "absoluteString");
        return s ? MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", s, cx_str("$url")) : 0;
    }
    const char *n = cx_class_name(object_getClass(v));
    if (n && n[0] == 'N' && n[1] == 'E') {
        id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
        MSG(void, d, "setObject:forKey:", cx_str(n), cx_str("$class"));
        MSG(void, d, "setObject:forKey:", enc_dict(cx_pb_bag(v)), cx_str("$props"));
        return d;
    }
    return 0;
}
static id dec(id v);
static id dec_arr(id a) {
    id out = MSG0(id, cls("NSMutableArray"), "array");
    long n = MSG0(long, a, "count");
    for (long i = 0; i < n; i++) {
        id e = dec(MSG(id, a, "objectAtIndex:", (unsigned long)i));
        if (e) MSG(void, out, "addObject:", e);
    }
    return out;
}
static id dec_dict_into(id d, id out) {
    id keys = MSG0(id, d, "allKeys");
    long n = MSG0(long, keys, "count");
    for (long i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", (unsigned long)i);
        id e = dec(MSG(id, d, "objectForKey:", k));
        if (e) MSG(void, out, "setObject:forKey:", e, k);
    }
    return out;
}
static id dec(id v) {
    if (!v) return 0;
    if (is_kind(v, "NSArray")) return dec_arr(v);
    if (!is_kind(v, "NSDictionary")) return v;
    id url = MSG(id, v, "objectForKey:", cx_str("$url"));
    if (url) return MSG(id, cls("NSURL"), "URLWithString:", url);
    id cn = MSG(id, v, "objectForKey:", cx_str("$class"));
    if (cn && cx_is_str(cn)) {
        cx_class_t *k = cx_class_named(cx_cstr(cn));
        if (!k) return 0;
        id o = objc_autorelease(MSG0(id, MSG0(id, (id)k, "alloc"), "init"));
        id props = MSG(id, v, "objectForKey:", cx_str("$props"));
        if (o && props) dec_dict_into(props, cx_pb_bag(o));
        return o;
    }
    return dec_dict_into(v, MSG0(id, cls("NSMutableDictionary"), "dictionary"));
}

/* ---------------------------------------------------------------- gerenciadores */
#define K_VPN "mOS.NetworkExtension.VPN"
#define K_TUNNELS "mOS.NetworkExtension.Tunnels"      /* + "." + a família (NETunnelProviderManager...) */
static const char *const MGR_KEYS[] = {"localizedDescription", "protocolConfiguration", "enabled", "onDemandEnabled",
                                       "onDemandRules", "routingMethod", "safariDomains", "mailDomains",
                                       "calendarDomains", "contactsDomains", "appRules", "excludedDomains",
                                       "associatedDomains", 0};
static id defaults(void) { return MSG0(id, cls("NSUserDefaults"), "standardUserDefaults"); }
/* as famílias de gerenciador de extensão: cada uma guarda a própria lista (o +loadAll... de cada classe devolve as
 * dela); a conexão delas é um NETunnelProviderSession */
static const char *const FAMILIES[] = {"NEAppProxyProviderManager", "NETunnelProviderManager", "NETransparentProxyManager", 0};
static const char *family_of_class(cx_class_t *k) {
    for (int i = 0; FAMILIES[i]; i++) {
        cx_class_t *f = cx_class_named(FAMILIES[i]);
        if (f && cx_is_subclass(k, f)) return FAMILIES[i];
    }
    return 0;
}
static int is_tunnel_mgr(id m) { return m && family_of_class(object_getClass(m)) != 0; }
static BOOL saved(id m) { return st_bool(m, "$saved", NO); }

static id mgr_record(id m) {
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    for (int i = 0; MGR_KEYS[i]; i++) {
        id e = enc(st_get(m, MGR_KEYS[i]));
        if (e) MSG(void, d, "setObject:forKey:", e, cx_str(MGR_KEYS[i]));
    }
    id ident = st_get(m, "$id");
    if (ident) MSG(void, d, "setObject:forKey:", ident, cx_str("$id"));
    return d;
}
static void mgr_apply(id m, id rec) {
    for (int i = 0; MGR_KEYS[i]; i++) {
        id v = MSG(id, rec, "objectForKey:", cx_str(MGR_KEYS[i]));
        st_put(m, MGR_KEYS[i], v ? dec(v) : 0);
    }
    st_put(m, "$id", MSG(id, rec, "objectForKey:", cx_str("$id")));
    st_put_bool(m, "$saved", YES);
}
static id tunnels_key(cx_class_t *k) {
    char b[128];
    snprintf(b, sizeof b, "%s.%s", K_TUNNELS, family_of_class(k));
    return cx_str(b);
}
static id tunnels(cx_class_t *k) {
    id a = MSG(id, defaults(), "arrayForKey:", tunnels_key(k));
    return a ? a : empty_array();
}
static long tunnel_index(id list, id ident) {
    if (!ident) return -1;
    long n = MSG0(long, list, "count");
    for (long i = 0; i < n; i++) {
        id r = MSG(id, list, "objectAtIndex:", (unsigned long)i);
        id x = MSG(id, r, "objectForKey:", cx_str("$id"));
        if (x && MSG(BOOL, x, "isEqualToString:", ident)) return i;
    }
    return -1;
}

/* a extensão que o NETunnelProviderProtocol nomeia tem de estar no app (as .appex de Contents/PlugIns) */
static int has_plugin(id bundle_id) {
    if (!bundle_id) return 0;
    id main = MSG0(id, cls("NSBundle"), "mainBundle");
    id dir = main ? MSG0(id, main, "builtInPlugInsPath") : 0;
    if (!dir) return 0;
    id names = MSG(id, MSG0(id, cls("NSFileManager"), "defaultManager"), "contentsOfDirectoryAtPath:error:", dir, (id *)0);
    long n = names ? MSG0(long, names, "count") : 0;
    for (long i = 0; i < n; i++) {
        id name = MSG(id, names, "objectAtIndex:", (unsigned long)i);
        if (!MSG(BOOL, name, "hasSuffix:", cx_str(".appex"))) continue;
        id path = MSG(id, dir, "stringByAppendingPathComponent:", name);
        id b = MSG(id, cls("NSBundle"), "bundleWithPath:", path);
        id bid = b ? MSG0(id, b, "bundleIdentifier") : 0;
        if (bid && MSG(BOOL, bid, "isEqualToString:", bundle_id)) return 1;
    }
    return 0;
}
/* a validação do nesessionmanager, com as mensagens medidas */
static id validate(id m) {
    id p = st_get(m, "protocolConfiguration");
    if (is_tunnel_mgr(m)) {
        if (!is_kind(p, "NETunnelProviderProtocol"))
            return cx_pb_err("NEVPNErrorDomain", 1, "Missing protocol or protocol has invalid type");
        if (!has_plugin(st_get(p, "providerBundleIdentifier"))) return cx_pb_err("NEVPNErrorDomain", 1, "Missing plugin type");
        return 0;
    }
    if (!is_kind(p, "NEVPNProtocolIPSec")) return cx_pb_err("NEVPNErrorDomain", 1, "Missing protocol or protocol has invalid type");
    long method = MSG0(long, p, "authenticationMethod");
    BOOL xauth = MSG0(BOOL, p, "useExtendedAuthentication");
    if (method == 0 && !xauth) return cx_pb_err("NEVPNErrorDomain", 1, "Unsupported authenticationMethod");
    return 0;
}

static void post(const char *name, id obj) {
    id c = MSG0(id, cls("NSNotificationCenter"), "defaultCenter");
    MSG(void, c, "postNotificationName:object:", cx_str(name), obj);
}

static void mgr_load(id m, SEL c, blk_t *b) {
    (void)c;
    if (is_tunnel_mgr(m)) {
        id list = tunnels(object_getClass(m));
        long i = tunnel_index(list, st_get(m, "$id"));
        if (i >= 0) mgr_apply(m, MSG(id, list, "objectAtIndex:", (unsigned long)i));
    } else {
        id rec = MSG(id, defaults(), "dictionaryForKey:", cx_str(K_VPN));
        if (rec) mgr_apply(m, rec);
        else st_put_bool(m, "enabled", NO);       /* medido: o +sharedManager sem nada guardado fica desligado */
    }
    deliver(bg_queue(), b, CALL_E, 0, 0);
}
static void mgr_save(id m, SEL c, blk_t *b) {
    (void)c;
    id e = validate(m);
    if (e) { deliver(bg_queue(), b, CALL_E, 0, e); return; }
    if (!st_get(m, "$id")) st_put(m, "$id", MSG0(id, objc_autorelease(MSG0(id, MSG0(id, cls("NSUUID"), "alloc"), "init")), "UUIDString"));
    id rec = mgr_record(m);
    if (is_tunnel_mgr(m)) {
        id list = MSG0(id, tunnels(object_getClass(m)), "mutableCopy");
        long i = tunnel_index(list, st_get(m, "$id"));
        if (i >= 0) MSG(void, list, "replaceObjectAtIndex:withObject:", (unsigned long)i, rec);
        else MSG(void, list, "addObject:", rec);
        MSG(void, defaults(), "setObject:forKey:", list, tunnels_key(object_getClass(m)));
        objc_release(list);
    } else {
        MSG(void, defaults(), "setObject:forKey:", rec, cx_str(K_VPN));
    }
    (void)MSG0(BOOL, defaults(), "synchronize");
    st_put_bool(m, "$saved", YES);
    post("NEVPNConfigurationChangeNotification", m);
    deliver(bg_queue(), b, CALL_E, 0, 0);
}
static void mgr_remove(id m, SEL c, blk_t *b) {
    (void)c;
    if (is_tunnel_mgr(m)) {
        id list = MSG0(id, tunnels(object_getClass(m)), "mutableCopy");
        long i = tunnel_index(list, st_get(m, "$id"));
        if (i >= 0) MSG(void, list, "removeObjectAtIndex:", (unsigned long)i);
        MSG(void, defaults(), "setObject:forKey:", list, tunnels_key(object_getClass(m)));
        objc_release(list);
    } else {
        MSG(void, defaults(), "removeObjectForKey:", cx_str(K_VPN));
    }
    (void)MSG0(BOOL, defaults(), "synchronize");
    BOOL was = saved(m);
    st_put_bool(m, "$saved", NO);
    if (was) post("NEVPNConfigurationChangeNotification", m);
    deliver(bg_queue(), b, CALL_E, 0, 0);
}
static void tpm_load_all(id k, SEL c, blk_t *b) {
    (void)c;
    id out = MSG0(id, cls("NSMutableArray"), "array");
    if (!family_of_class((cx_class_t *)k)) { deliver(bg_queue(), b, CALL_AE, out, 0); return; }
    id list = tunnels((cx_class_t *)k);
    long n = MSG0(long, list, "count");
    for (long i = 0; i < n; i++) {
        id m = MSG0(id, MSG0(id, k, "alloc"), "init");
        if (!m) continue;
        mgr_apply(m, MSG(id, list, "objectAtIndex:", (unsigned long)i));
        MSG(void, out, "addObject:", m);
        objc_release(m);
    }
    deliver(bg_queue(), b, CALL_AE, out, 0);
}
static id tpm_per_app(id k, SEL c) {
    (void)c;
    id m = objc_autorelease(MSG0(id, MSG0(id, k, "alloc"), "init"));
    if (m) st_put_long(m, "routingMethod", 2);   /* NETunnelProviderRoutingMethodSourceApplication */
    return m;
}
static id tpm_copy_app_rules(id m, SEL c) {
    (void)c;
    id r = st_get(m, "appRules");
    return r ? MSG0(id, r, "copy") : 0;
}

/* ---------------------------------------------------------------- conexão */
static id mgr_connection(id m, SEL c) {
    (void)c;
    id v = st_get(m, "connection");
    if (v) return v;
    v = MSG0(id, MSG0(id, cls(is_tunnel_mgr(m) ? "NETunnelProviderSession" : "NEVPNConnection"), "alloc"), "init");
    if (!v) return 0;
    st_put(v, "manager", MSG(id, cls("NSValue"), "valueWithNonretainedObject:", m));   /* sem ciclo */
    st_put(m, "connection", v);
    objc_release(v);
    return v;
}
static id conn_manager(id s, SEL c) { (void)c; id v = st_get(s, "manager"); return v ? MSG0(id, v, "nonretainedObjectValue") : 0; }
/* Invalid sem configuração gravada; Disconnected quando há (nenhum túnel sobe no mOS) */
static long conn_status(id s, SEL c) {
    id m = conn_manager(s, c);
    if (!m || !saved(m)) return 0;
    return st_long(s, "$status", 1);
}
static id conn_date(id s, SEL c) { (void)s; (void)c; return 0; }    /* nunca conectada */
static void conn_set(id s, long st) {
    st_put_long(s, "$status", st);
    post("NEVPNStatusDidChangeNotification", s);
}
static void conn_fail(void *ctx) {
    id s = ctx;
    id m = conn_manager(s, 0);
    long code = m && is_tunnel_mgr(m) ? 12 : 4;    /* PluginFailed / ConfigurationFailed */
    st_put(s, "$lastError", err_plain("NEVPNConnectionErrorDomain", code));
    conn_set(s, 1);
    objc_release(s);
}
static BOOL conn_start_opts(id s, SEL c, id opts, id *err) {
    (void)c; (void)opts;
    id m = conn_manager(s, 0);
    id e = !m || !saved(m) ? err_plain("NEVPNErrorDomain", 1) : !MSG0(BOOL, m, "isEnabled") ? err_plain("NEVPNErrorDomain", 2) : 0;
    if (e) { if (err) *err = e; return NO; }
    conn_set(s, 2);                                  /* Connecting */
    dispatch_async_f(dispatch_get_main_queue(), objc_retain(s), conn_fail);
    return YES;
}
static BOOL conn_start(id s, SEL c, id *err) { return conn_start_opts(s, c, 0, err); }
static void conn_stop(id s, SEL c) {
    (void)c;
    long st = conn_status(s, 0);
    if (st == 2 || st == 3 || st == 4) conn_set(s, 1);
}
static void conn_last_error(id s, SEL c, blk_t *b) { (void)c; deliver(dispatch_get_main_queue(), b, CALL_E, 0, st_get(s, "$lastError")); }

/* ---------------------------------------------------------------- NENetworkRule com nw_endpoint_t */
static id nr_dest_net(id s, SEL c, id ep, unsigned long prefix, long proto) {
    (void)c;
    if (!s) return s;
    st_put(s, "matchRemoteHostOrNetworkEndpoint", ep);
    st_put_long(s, "matchRemotePrefix", (long)prefix);
    st_put_long(s, "matchProtocol", proto);
    st_put_long(s, "matchDirection", 1);            /* NETrafficDirectionOutbound */
    return s;
}
static id nr_dest_host(id s, SEL c, id ep, long proto) {
    (void)c;
    if (!s) return s;
    st_put(s, "matchRemoteHostOrNetworkEndpoint", ep);
    st_put_long(s, "matchProtocol", proto);
    st_put_long(s, "matchDirection", 1);
    return s;
}
static id nr_remote_local(id s, SEL c, id rep, unsigned long rprefix, id lep, unsigned long lprefix, long proto, long dir) {
    (void)c;
    if (!s) return s;
    st_put(s, "matchRemoteHostOrNetworkEndpoint", rep);
    st_put_long(s, "matchRemotePrefix", (long)rprefix);
    st_put(s, "matchLocalNetworkEndpoint", lep);
    st_put_long(s, "matchLocalPrefix", (long)lprefix);
    st_put_long(s, "matchProtocol", proto);
    st_put_long(s, "matchDirection", dir);
    return s;
}

/* ---------------------------------------------------------------- fluxos de app proxy */
static id flow_not_connected(void) { return cx_pb_err("NEAppProxyErrorDomain", 1, "The flow is not connected"); }
static void flow_open(id s, SEL c, id ep, blk_t *b) { (void)s; (void)c; (void)ep; deliver(dispatch_get_main_queue(), b, CALL_E, 0, flow_not_connected()); }
static void udp_read(id s, SEL c, blk_t *b) { (void)s; (void)c; deliver(dispatch_get_main_queue(), b, CALL_AAE, 0, flow_not_connected()); }
static void udp_write(id s, SEL c, id dgrams, id eps, blk_t *b) {
    (void)s; (void)c; (void)dgrams; (void)eps;
    deliver(dispatch_get_main_queue(), b, CALL_E, 0, flow_not_connected());
}
/* a metadata do fluxo (NEFlowMetaData, que o sistema preenche) acompanha os parâmetros da conexão de saída */
static const char k_meta = 0;
static void flow_set_metadata(id s, SEL c, id params) {
    (void)c;
    if (params) objc_setAssociatedObject(params, &k_meta, st_get(s, "metaData"), 1 /* RETAIN_NONATOMIC */);
}

/* ---------------------------------------------------------------- registro */
static void m_add(const char *k, const char *sel, void *imp) { cx_class_t *x = cx_class_named(k); if (x) cx_add_method(x, sel, imp); }
static void c_add(const char *k, const char *sel, void *imp) { cx_class_t *x = cx_class_named(k); if (x) cx_add_cmethod(x, sel, imp); }

void cx_networkextension_onda13_init(void) {
    static int done;
    if (done++) return;
    reg_props();
    static const char *const coded[] = {"NEVPNProtocol", "NEOnDemandRule", "NEEvaluateConnectionRule", 0};
    for (int i = 0; coded[i]; i++) reg_coding(coded[i]);
    m_add("NEVPNProtocolIKEv2", "IKESecurityAssociationParameters", (void *)ike_sa);
    m_add("NEVPNProtocolIKEv2", "childSecurityAssociationParameters", (void *)child_sa);
    m_add("NEEvaluateConnectionRule", "initWithMatchDomains:andAction:", (void *)ecr_init);
    /* gerenciadores */
    m_add("NEVPNManager", "loadFromPreferencesWithCompletionHandler:", (void *)mgr_load);
    m_add("NEVPNManager", "saveToPreferencesWithCompletionHandler:", (void *)mgr_save);
    m_add("NEVPNManager", "removeFromPreferencesWithCompletionHandler:", (void *)mgr_remove);
    m_add("NEVPNManager", "connection", (void *)mgr_connection);
    c_add("NETunnelProviderManager", "loadAllFromPreferencesWithCompletionHandler:", (void *)tpm_load_all);
    c_add("NETransparentProxyManager", "loadAllFromPreferencesWithCompletionHandler:", (void *)tpm_load_all);
    c_add("NETunnelProviderManager", "forPerAppVPN", (void *)tpm_per_app);
    m_add("NETunnelProviderManager", "copyAppRules", (void *)tpm_copy_app_rules);
    /* conexão */
    m_add("NEVPNConnection", "status", (void *)conn_status);
    m_add("NEVPNConnection", "connectedDate", (void *)conn_date);
    m_add("NEVPNConnection", "manager", (void *)conn_manager);
    m_add("NEVPNConnection", "startVPNTunnelAndReturnError:", (void *)conn_start);
    m_add("NEVPNConnection", "startVPNTunnelWithOptions:andReturnError:", (void *)conn_start_opts);
    m_add("NEVPNConnection", "stopVPNTunnel", (void *)conn_stop);
    m_add("NEVPNConnection", "fetchLastDisconnectErrorWithCompletionHandler:", (void *)conn_last_error);
    m_add("NETunnelProviderSession", "startTunnelWithOptions:andReturnError:", (void *)conn_start_opts);
    m_add("NETunnelProviderSession", "stopTunnel", (void *)conn_stop);
    /* regras de rede */
    m_add("NENetworkRule", "initWithDestinationNetworkEndpoint:prefix:protocol:", (void *)nr_dest_net);
    m_add("NENetworkRule", "initWithDestinationHostEndpoint:protocol:", (void *)nr_dest_host);
    m_add("NENetworkRule", "initWithRemoteNetworkEndpoint:remotePrefix:localNetworkEndpoint:localPrefix:protocol:direction:",
          (void *)nr_remote_local);
    /* fluxos: os pontos finais e a interface virtual vêm do sistema (nil num objeto criado pelo app) */
    m_add("NEAppProxyFlow", "openWithLocalFlowEndpoint:completionHandler:", (void *)flow_open);
    m_add("NEAppProxyFlow", "setMetadata:", (void *)flow_set_metadata);
    m_add("NEAppProxyTCPFlow", "remoteFlowEndpoint", (void *)ro_obj);
    m_add("NEAppProxyUDPFlow", "localFlowEndpoint", (void *)ro_obj);
    m_add("NEAppProxyUDPFlow", "readDatagramsAndFlowEndpointsWithCompletionHandler:", (void *)udp_read);
    m_add("NEAppProxyUDPFlow", "writeDatagrams:sentByFlowEndpoints:completionHandler:", (void *)udp_write);
    m_add("NEFilterSocketFlow", "remoteFlowEndpoint", (void *)ro_obj);
    m_add("NEFilterSocketFlow", "localFlowEndpoint", (void *)ro_obj);
    m_add("NEPacketTunnelProvider", "virtualInterface", (void *)ro_obj);
    m_add("NEHotspotHelperCommand", "interface", (void *)ro_obj);
}
