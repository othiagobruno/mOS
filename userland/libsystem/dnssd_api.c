/*
 * mOS libSystem — libsystem_dnssd: o que faltava da API do dns_sd.h (atributos, variantes "WithAttribute",
 * propriedades, TXTRecordRemoveValue / TXTRecordGetItemAtIndex, nomes dos erros).
 *
 * O mOS não tem o mDNSResponder (nem multicast DNS). O que é DNS unicast resolve pelo resolvedor do libSystem
 * (resolv.c: res_query sobre o /etc/resolv.conf), como o DNSServiceGetAddrInfo de resolv.c já faz: a consulta
 * DNSServiceQueryRecordWithAttribute chama o callback com cada registro da resposta, na hora, antes de voltar.
 * Registro, anúncio, keepalive e conexões com o daemon devolvem kDNSServiceErr_ServiceNotRunning (-65563), o erro
 * documentado para "o daemon não está rodando", como o resto do DNSService* do mOS (bunsys.c, services_corpus.c).
 * Não compilado nem rodado nesta onda.
 */
#include "sys.h"

#define kDNSServiceErr_NoError 0
#define kDNSServiceErr_Unknown (-65537)
#define kDNSServiceErr_NoSuchName (-65538)
#define kDNSServiceErr_NoMemory (-65539)
#define kDNSServiceErr_BadParam (-65540)
#define kDNSServiceErr_BadReference (-65541)
#define kDNSServiceErr_NoSuchRecord (-65554)
#define kDNSServiceErr_NoSuchKey (-65556)
#define kDNSServiceErr_Invalid (-65549)
#define kDNSServiceErr_Transient (-65562)
#define kDNSServiceErr_ServiceNotRunning (-65563)
#define kDNSServiceFlagsMoreComing 0x1
#define kDNSServiceFlagsAdd 0x2

void *calloc(size_t, size_t);
void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
int res_query(const char *name, int cls, int type, u8 *ans, int anslen);
int dn_expand(const u8 *msg, const u8 *eom, const u8 *src, char *dst, int dstsiz);
extern int h_errno;
int DNSServiceRegister(void **sd, u32 flags, u32 iface, const char *name, const char *regtype, const char *domain,
                       const char *host, u16 port, u16 txtlen, const void *txt, void *cb, void *ctx);
int DNSServiceRegisterRecord(void *sd, void **rec, u32 flags, u32 iface, const char *name, u16 t, u16 c, u16 len,
                             const void *data, u32 ttl, void *cb, void *ctx);
int DNSServiceUpdateRecord(void *sd, void *rec, u32 flags, u16 len, const void *data, u32 ttl);

/* ======================================================================== atributos */
#define ATTR_MAGIC 0x444e5341u   /* 'DNSA' */
typedef struct {
    u32 magic;
    u32 aaaa_policy;       /* kDNSServiceAAAAPolicyNone 0 / Fallback 1 */
    u32 timestamp;
    u32 hostkeyhash;
    u32 failover;          /* (SPI antiga) permitir troca de resolvedor */
    u32 validation;        /* (SPI antiga) DNSSEC exigido */
    u8 *vdata; size_t vlen;
} dnsattr_t;
/* atributos constantes (const DNSServiceAttribute) */
const dnsattr_t kDNSServiceAttributeAAAAFallback = { ATTR_MAGIC, 1, 0, 0, 0, 0, 0, 0 };
const dnsattr_t kDNSServiceAttrAllowFailover = { ATTR_MAGIC, 0, 0, 0, 1, 0, 0, 0 };
const dnsattr_t kDNSServiceAttrValidationRequired = { ATTR_MAGIC, 0, 0, 0, 0, 1, 0, 0 };
static int attr_ok(const dnsattr_t *a) { return a && a->magic == ATTR_MAGIC; }
static int attr_const(const dnsattr_t *a) {
    return a == &kDNSServiceAttributeAAAAFallback || a == &kDNSServiceAttrAllowFailover || a == &kDNSServiceAttrValidationRequired;
}
dnsattr_t *DNSServiceAttributeCreate(void) { dnsattr_t *a = calloc(1, sizeof *a); if (a) a->magic = ATTR_MAGIC; return a; }
void DNSServiceAttributeDeallocate(dnsattr_t *a) {
    if (!attr_ok(a) || attr_const(a)) return;
    a->magic = 0;
    free(a->vdata);
    free(a);
}
int DNSServiceAttributeSetAAAAPolicy(dnsattr_t *a, u32 policy) {
    if (!attr_ok(a) || attr_const(a) || policy > 1) return kDNSServiceErr_BadParam;
    a->aaaa_policy = policy;
    return 0;
}
int DNSServiceAttributeSetTimestamp(dnsattr_t *a, u32 ts) { if (!attr_ok(a) || attr_const(a)) return kDNSServiceErr_BadParam; a->timestamp = ts; return 0; }
int DNSServiceAttributeSetHostKeyHash(dnsattr_t *a, u32 h) { if (!attr_ok(a) || attr_const(a)) return kDNSServiceErr_BadParam; a->hostkeyhash = h; return 0; }
/* os nomes antigos (DNSServiceAttr*) do mesmo objeto */
dnsattr_t *DNSServiceAttrCreate(void) { return DNSServiceAttributeCreate(); }
void DNSServiceAttrFree(dnsattr_t *a) { DNSServiceAttributeDeallocate(a); }
int DNSServiceAttrSetFailoverPolicy(dnsattr_t *a, u32 p) { if (!attr_ok(a) || attr_const(a)) return kDNSServiceErr_BadParam; a->failover = p; return 0; }
int DNSServiceAttrSetValidationPolicy(dnsattr_t *a, u32 p) { if (!attr_ok(a) || attr_const(a)) return kDNSServiceErr_BadParam; a->validation = p; return 0; }
int DNSServiceAttrSetValidationData(dnsattr_t *a, const u8 *data, size_t len) {
    if (!attr_ok(a) || attr_const(a) || (len && !data)) return kDNSServiceErr_BadParam;
    u8 *c = 0;
    if (len) { c = malloc(len); if (!c) return kDNSServiceErr_NoMemory; memcpy(c, data, len); }
    free(a->vdata);
    a->vdata = c;
    a->vlen = len;
    return 0;
}

/* ======================================================================== consulta unicast (res_query) */
typedef void (*query_cb)(void *sd, u32 flags, u32 iface, int err, const char *fullname, u16 rrtype, u16 rrclass,
                         u16 rdlen, const void *rdata, u32 ttl, void *ctx);
/* consulta e entrega cada RR da seção de resposta; devolve o erro do dns_sd para o chamador */
int cx_dnssd_query_unicast(void **sd, u32 flags, u32 iface, const char *name, u16 rrtype, u16 rrclass, query_cb cb, void *ctx) {
    if (!sd || !name || !cb) return kDNSServiceErr_BadParam;
    *sd = (void *)1;                                   /* como DNSServiceGetAddrInfo: ref que o Deallocate ignora */
    u8 ans[4096];
    int n = res_query(name, rrclass ? rrclass : 1, rrtype, ans, sizeof ans);
    if (n < 12) {
        int e = h_errno == 2 /* TRY_AGAIN */ ? kDNSServiceErr_Transient : kDNSServiceErr_NoSuchRecord;
        cb(*sd, 0, iface, e, name, rrtype, rrclass, 0, 0, 0, ctx);
        return 0;
    }
    const u8 *eom = ans + n, *p = ans + 12;
    int qd = (ans[4] << 8) | ans[5], an = (ans[6] << 8) | ans[7];
    char tmp[1025];
    for (int i = 0; i < qd; i++) {
        int k = dn_expand(ans, eom, p, tmp, sizeof tmp);
        if (k < 0 || p + k + 4 > eom) return kDNSServiceErr_Unknown;
        p += k + 4;
    }
    /* conta os que casam, para marcar MoreComing em todos menos o último */
    int match = 0;
    const u8 *scan = p;
    for (int i = 0; i < an; i++) {
        int k = dn_expand(ans, eom, scan, tmp, sizeof tmp);
        if (k < 0 || scan + k + 10 > eom) break;
        int ty = (scan[k] << 8) | scan[k + 1], rd = (scan[k + 8] << 8) | scan[k + 9];
        if (ty == rrtype || rrtype == 255 /* ANY */) match++;
        scan += k + 10 + rd;
    }
    if (!match) { cb(*sd, 0, iface, kDNSServiceErr_NoSuchRecord, name, rrtype, rrclass, 0, 0, 0, ctx); return 0; }
    for (int i = 0; i < an; i++) {
        int k = dn_expand(ans, eom, p, tmp, sizeof tmp);
        if (k < 0 || p + k + 10 > eom) break;
        u16 ty = (u16)((p[k] << 8) | p[k + 1]);
        u16 cl = (u16)((p[k + 2] << 8) | p[k + 3]);
        u32 ttl = (u32)p[k + 4] << 24 | (u32)p[k + 5] << 16 | (u32)p[k + 6] << 8 | p[k + 7];
        u16 rd = (u16)((p[k + 8] << 8) | p[k + 9]);
        const u8 *rdata = p + k + 10;
        if (rdata + rd > eom) break;
        if (ty == rrtype || rrtype == 255) {
            match--;
            cb(*sd, kDNSServiceFlagsAdd | (match ? kDNSServiceFlagsMoreComing : 0), iface, 0, tmp, ty, cl, rd, rdata, ttl, ctx);
        }
        p = rdata + rd;
    }
    return 0;
}
int DNSServiceQueryRecordWithAttribute(void **sd, u32 flags, u32 iface, const char *name, u16 rrtype, u16 rrclass,
                                       const dnsattr_t *attr, query_cb cb, void *ctx) {
    if (attr && !attr_ok(attr)) return kDNSServiceErr_BadParam;
    int r = cx_dnssd_query_unicast(sd, flags, iface, name, rrtype, rrclass, cb, ctx);
    return r;
}

/* ======================================================================== registro e daemon */
int DNSServiceRegisterWithAttribute(void **sd, u32 flags, u32 iface, const char *name, const char *regtype, const char *domain,
                                    const char *host, u16 port, u16 txtlen, const void *txt, const dnsattr_t *attr, void *cb, void *ctx) {
    return DNSServiceRegister(sd, flags, iface, name, regtype, domain, host, port, txtlen, txt, cb, ctx);
}
int DNSServiceRegisterRecordWithAttribute(void *sd, void **rec, u32 flags, u32 iface, const char *name, u16 t, u16 c, u16 len,
                                          const void *data, u32 ttl, const dnsattr_t *attr, void *cb, void *ctx) {
    return DNSServiceRegisterRecord(sd, rec, flags, iface, name, t, c, len, data, ttl, cb, ctx);
}
int DNSServiceUpdateRecordWithAttribute(void *sd, void *rec, u32 flags, u16 len, const void *data, u32 ttl, const dnsattr_t *attr) {
    return DNSServiceUpdateRecord(sd, rec, flags, len, data, ttl);
}
int DNSServiceSendQueuedRequests(void *sd) { return sd ? kDNSServiceErr_ServiceNotRunning : kDNSServiceErr_BadReference; }
int DNSServiceSleepKeepalive(void **sd, u32 flags, int fd, unsigned timeout, void *cb, void *ctx) { if (sd) *sd = 0; return kDNSServiceErr_ServiceNotRunning; }
int DNSServiceSleepKeepalive_sockaddr(void **sd, u32 flags, const void *local, const void *remote, unsigned timeout, void *cb, void *ctx) { if (sd) *sd = 0; return kDNSServiceErr_ServiceNotRunning; }
int PeerConnectionRelease(u32 flags, const char *name, const char *regtype, const char *domain) { return kDNSServiceErr_ServiceNotRunning; }
int DNSServiceCreateDelegateConnection(void **sd, int pid, const u8 *uuid) { if (sd) *sd = 0; return kDNSServiceErr_ServiceNotRunning; }
int DNSServiceSetDefaultDomainForUser(u32 flags, const char *domain) { return kDNSServiceErr_ServiceNotRunning; }
/* qual processo tem a porta de origem: a pergunta vai ao daemon */
int DNSServiceGetPID(u16 srcport, int *pid) { if (pid) *pid = -1; return kDNSServiceErr_ServiceNotRunning; }
/* DaemonVersion: sem daemon não há versão */
int DNSServiceGetProperty(const char *prop, void *result, u32 *size) {
    if (!prop || !size) return kDNSServiceErr_BadParam;
    if (strcmp(prop, "DaemonVersion")) return kDNSServiceErr_BadParam;
    if (result && *size) memset(result, 0, *size);
    return kDNSServiceErr_ServiceNotRunning;
}

/* ======================================================================== TXT */
/* o TXTRecordRef de services_corpus.c: { u8 *buf; u16 cap, len; u8 own; } */
typedef struct { u8 *buf; u16 cap, len; u8 own; } txtref_t;
int TXTRecordRemoveValue(void *ref, const char *key) {
    txtref_t *t = ref;
    if (!t || !key) return kDNSServiceErr_BadParam;
    size_t kl = strlen(key);
    for (u16 i = 0; i < t->len;) {
        u8 n = t->buf[i];
        const u8 *it = t->buf + i + 1;
        if (i + 1u + n > t->len) break;
        if (n >= kl && !strncmp((const char *)it, key, kl) && (n == kl || it[kl] == '=')) {
            u16 item = (u16)(1 + n);
            memmove(t->buf + i, t->buf + i + item, (size_t)(t->len - i - item));
            t->len = (u16)(t->len - item);
            return 0;
        }
        i = (u16)(i + 1 + n);
    }
    return kDNSServiceErr_NoSuchKey;
}
int TXTRecordGetItemAtIndex(u16 len, const void *txt, u16 idx, u16 keybuflen, char *key, u8 *vlen, const void **value) {
    const u8 *p = txt;
    u16 i = 0, c = 0;
    while (i < len && c < idx) { i = (u16)(i + 1 + p[i]); c++; }
    if (i >= len || i + 1u + p[i] > len) { if (key && keybuflen) key[0] = 0; if (vlen) *vlen = 0; if (value) *value = 0; return kDNSServiceErr_Invalid; }
    u8 n = p[i];
    const u8 *it = p + i + 1;
    u8 kl = 0;
    while (kl < n && it[kl] != '=') kl++;
    if (!key || kl + 1u > keybuflen) { if (key && keybuflen) key[0] = 0; return kDNSServiceErr_NoMemory; }
    memcpy(key, it, kl);
    key[kl] = 0;
    if (kl < n) { if (value) *value = it + kl + 1; if (vlen) *vlen = (u8)(n - kl - 1); }
    else { if (value) *value = 0; if (vlen) *vlen = 0; }
    return 0;
}

/* ======================================================================== nomes dos erros */
const char *DNSServiceErrorCodeToString(int e) {
    switch (e) {
    case 0: return "NoError";
    case -65537: return "Unknown"; case -65538: return "NoSuchName"; case -65539: return "NoMemory";
    case -65540: return "BadParam"; case -65541: return "BadReference"; case -65542: return "BadState";
    case -65543: return "BadFlags"; case -65544: return "Unsupported"; case -65545: return "NotInitialized";
    case -65547: return "AlreadyRegistered"; case -65548: return "NameConflict"; case -65549: return "Invalid";
    case -65550: return "Firewall"; case -65551: return "Incompatible"; case -65552: return "BadInterfaceIndex";
    case -65553: return "Refused"; case -65554: return "NoSuchRecord"; case -65555: return "NoAuth";
    case -65556: return "NoSuchKey"; case -65557: return "NATTraversal"; case -65558: return "DoubleNAT";
    case -65559: return "BadTime"; case -65560: return "BadSig"; case -65561: return "BadKey";
    case -65562: return "Transient"; case -65563: return "ServiceNotRunning"; case -65564: return "NATPortMappingUnsupported";
    case -65565: return "NATPortMappingDisabled"; case -65566: return "NoRouter"; case -65567: return "PollingMode";
    case -65568: return "Timeout"; case -65569: return "DefunctConnection"; case -65570: return "PolicyDenied";
    case -65571: return "NotPermitted"; case -65572: return "StaleData"; case -65573: return "AWDLTimeout";
    default: return "<INVALID ERROR CODE>";
    }
}
