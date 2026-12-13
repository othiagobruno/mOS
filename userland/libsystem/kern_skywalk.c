/*
 * mOS libSystem — libsystem_kernel: a API do Skywalk (os_channel_*, os_nexus_*, os_packet_*, os_buflet_*) e as
 * somas de verificação da Internet (os_inet_checksum, os_cpu_in_cksum).
 *
 * O Skywalk é a pilha de rede em espaço de usuário do XNU: um "nexus" do kernel expõe anéis de pacotes que o
 * processo mapeia por um "channel". O kernel do mOS não tem nexus nem channel (a rede é kernel/net, com sockets),
 * então:
 *   - os atributos (os_channel_attr_*, os_nexus_attr_*) são objetos de verdade daqui: criar, copiar, ler, gravar;
 *   - abrir um channel ou um controlador de nexus falha com ENOTSUP, que é o que o libsystem_kernel devolve num
 *     kernel sem SKYWALK; as syscalls cruas (__channel_open, __nexus_open...) também;
 *   - as operações sobre channel/anel/slot conferem o objeto e, como nenhum channel abre, devolvem EINVAL / NULL;
 *   - os pacotes e buflets são estruturas daqui com os metadados do Skywalk (os getters leem o que os setters
 *     gravaram). Sem channel não há pool, então nenhum pacote nasce de os_channel_packet_alloc.
 *   - as somas de verificação são o algoritmo da RFC 1071 (complemento de um, 16 bits), real.
 */
#include "sys.h"

#define E_INVAL 22
#define E_NOENT 2
#define E_NOTSUP 45
#define E_NOMEM 12

void *calloc(size_t, size_t);
void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);

static long fail(int e) { *__error() = e; return -1; }

/* ---------------------------------------------------------------- atributos */
#define ATTR_MAGIC 0x534b5941u                     /* 'SKYA' */
#define ATTR_KEYS 64
typedef struct { u32 magic; u64 v[ATTR_KEYS]; void *key; u32 keylen; } skattr_t;
static skattr_t *attr_new(void) { skattr_t *a = calloc(1, sizeof *a); if (a) a->magic = ATTR_MAGIC; return a; }
static int attr_ok(const skattr_t *a) { return a && a->magic == ATTR_MAGIC; }
static skattr_t *attr_clone(const skattr_t *a) {
    if (!attr_ok(a)) { *__error() = E_INVAL; return 0; }
    skattr_t *n = attr_new();
    if (!n) return 0;
    memcpy(n->v, a->v, sizeof n->v);
    if (a->key && a->keylen) {
        n->key = malloc(a->keylen);
        if (n->key) { memcpy(n->key, a->key, a->keylen); n->keylen = a->keylen; }
    }
    return n;
}
static void attr_destroy(skattr_t *a) { if (!attr_ok(a)) return; a->magic = 0; free(a->key); free(a); }
static int attr_get(const skattr_t *a, u32 type, u64 *v) {
    if (!attr_ok(a) || !v || type >= ATTR_KEYS) return E_INVAL;
    *v = a->v[type];
    return 0;
}
static int attr_set(skattr_t *a, u32 type, u64 v) {
    if (!attr_ok(a) || type >= ATTR_KEYS) return E_INVAL;
    a->v[type] = v;
    return 0;
}
void *os_channel_attr_create(void) { return attr_new(); }
void *os_channel_attr_clone(const void *a) { return attr_clone(a); }
void os_channel_attr_destroy(void *a) { attr_destroy(a); }
int os_channel_attr_get(const void *a, u32 type, u64 *v) { return attr_get(a, type, v); }
int os_channel_attr_set(void *a, u32 type, u64 v) { return attr_set(a, type, v); }
int os_channel_attr_set_key(void *at, const void *key, u32 len) {
    skattr_t *a = at;
    if (!attr_ok(a) || (len && !key)) return E_INVAL;
    void *k = 0;
    if (len) { k = malloc(len); if (!k) return E_NOMEM; memcpy(k, key, len); }
    free(a->key);
    a->key = k;
    a->keylen = len;
    return 0;
}
int os_channel_attr_get_key(const void *at, void *key, u32 *len) {
    const skattr_t *a = at;
    if (!attr_ok(a) || !len) return E_INVAL;
    if (key) {
        if (*len < a->keylen) return E_INVAL;
        if (a->keylen) memcpy(key, a->key, a->keylen);
    }
    *len = a->keylen;
    return 0;
}
void *os_nexus_attr_create(void) { return attr_new(); }
void *os_nexus_attr_clone(const void *a) { return attr_clone(a); }
void os_nexus_attr_destroy(void *a) { attr_destroy(a); }
int os_nexus_attr_get(const void *a, u32 type, u64 *v) { return attr_get(a, type, v); }
int os_nexus_attr_set(void *a, u32 type, u64 v) { return attr_set(a, type, v); }

/* ---------------------------------------------------------------- channel (não abre: sem nexus no kernel) */
#define CHAN_MAGIC 0x534b5943u                     /* 'SKYC': nenhum objeto tem, nenhum channel é criado */
typedef struct { u32 magic; int fd; } skchan_t;
static int chan_ok(const void *c) { return c && ((const skchan_t *)c)->magic == CHAN_MAGIC; }
void *os_channel_create(const u8 *uuid, u32 port) { (void)uuid; (void)port; *__error() = E_NOTSUP; return 0; }
void *os_channel_create_extended(const u8 *uuid, u32 port, int dir, int ring, const void *attr) {
    (void)uuid; (void)port; (void)dir; (void)ring; (void)attr;
    *__error() = E_NOTSUP;
    return 0;
}
void os_channel_destroy(void *c) { if (chan_ok(c)) { ((skchan_t *)c)->magic = 0; free(c); } }
int os_channel_get_fd(const void *c) { return chan_ok(c) ? ((const skchan_t *)c)->fd : (int)fail(E_INVAL); }
int os_channel_read_attr(const void *c, void *attr) { (void)attr; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_write_attr(const void *c, void *attr) { (void)attr; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_read_nexus_extension_info(const void *c, void *type, u16 *ver) { (void)type; (void)ver; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_sync(const void *c, int mode) { (void)mode; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_is_defunct(const void *c) { (void)c; return 1; }      /* sem channel vivo: defunto, como após o fechamento */
int os_channel_pending(const void *ring) { (void)ring; return 0; }
void *os_channel_rx_ring(const void *c, u32 id) { (void)c; (void)id; *__error() = E_INVAL; return 0; }
void *os_channel_tx_ring(const void *c, u32 id) { (void)c; (void)id; *__error() = E_INVAL; return 0; }
u32 os_channel_ring_id(const void *c, int type) { (void)c; (void)type; return (u32)-1; }
u64 os_channel_ring_sync_time(const void *ring) { (void)ring; return 0; }
u64 os_channel_ring_notify_time(const void *ring) { (void)ring; return 0; }
u32 os_channel_available_slot_count(const void *ring) { (void)ring; return 0; }
void *os_channel_get_next_slot(const void *ring, const void *slot, void *props) { (void)ring; (void)slot; (void)props; return 0; }
int os_channel_advance_slot(void *ring, const void *slot) { (void)ring; (void)slot; return E_INVAL; }
void os_channel_set_slot_properties(const void *ring, const void *slot, const void *props) { (void)ring; (void)slot; (void)props; }
u64 os_channel_slot_get_packet(const void *ring, const void *slot) { (void)ring; (void)slot; return 0; }
int os_channel_slot_attach_packet(const void *ring, const void *slot, u64 ph) { (void)ring; (void)slot; (void)ph; return E_INVAL; }
int os_channel_slot_detach_packet(const void *ring, const void *slot, u64 ph) { (void)ring; (void)slot; (void)ph; return E_INVAL; }
int os_channel_packet_alloc(const void *c, u64 *ph) { if (ph) *ph = 0; return chan_ok(c) ? E_NOMEM : E_INVAL; }
int os_channel_large_packet_alloc(const void *c, u64 *ph, u32 size) { (void)size; return os_channel_packet_alloc(c, ph); }
int os_channel_packet_free(const void *c, u64 ph) { (void)ph; return chan_ok(c) ? E_INVAL : E_INVAL; }
int os_channel_packet_pool_purge(const void *c) { return chan_ok(c) ? 0 : E_INVAL; }
int os_channel_buflet_alloc(const void *c, u64 *bh) { if (bh) *bh = 0; return chan_ok(c) ? E_NOMEM : E_INVAL; }
int os_channel_buflet_free(const void *c, u64 bh) { (void)c; (void)bh; return E_INVAL; }
void *os_channel_get_advisory_region(const void *c) { (void)c; return 0; }
void *os_channel_get_stats_region(const void *c, int type) { (void)c; (void)type; return 0; }
int os_channel_get_interface_advisory(const void *c, void *adv) { (void)adv; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_configure_interface_advisory(const void *c, int enable) { (void)enable; return chan_ok(c) ? E_NOTSUP : E_INVAL; }
int os_channel_get_upp_buffer_stats(const void *c, u64 *total, u64 *inuse) {
    if (total) *total = 0;
    if (inuse) *inuse = 0;
    return chan_ok(c) ? 0 : E_INVAL;
}
int os_channel_flow_admissible(const void *ring, const u8 *flow_id, u32 flowadv_idx) { (void)ring; (void)flow_id; (void)flowadv_idx; return E_INVAL; }
int os_channel_flow_adv_get_ce_count(const void *ring, const u8 *flow_id, u32 idx, u32 *ce, u32 *pkt) {
    (void)ring; (void)flow_id; (void)idx;
    if (ce) *ce = 0;
    if (pkt) *pkt = 0;
    return E_INVAL;
}
int os_channel_flow_adv_get_feedback(const void *ring, const u8 *flow_id, u32 idx, u32 *ce, u32 *pkt) {
    return os_channel_flow_adv_get_ce_count(ring, flow_id, idx, ce, pkt);
}
int os_channel_get_next_event_handle(const void *c, u64 *eh, int *type, u32 *nev) {
    if (eh) *eh = 0;
    if (type) *type = 0;
    if (nev) *nev = 0;
    return chan_ok(c) ? E_NOENT : E_INVAL;
}
int os_channel_event_get_next_event(u64 eh, void *prev, void *ev) { (void)eh; (void)prev; (void)ev; return E_INVAL; }
int os_channel_event_get_event_data(void *ev, void *data) { (void)ev; (void)data; return E_INVAL; }
int os_channel_event_free(const void *c, u64 eh) { (void)eh; return chan_ok(c) ? 0 : E_INVAL; }

/* ---------------------------------------------------------------- controlador de nexus */
void *os_nexus_controller_create(void) { *__error() = E_NOTSUP; return 0; }
void os_nexus_controller_destroy(void *ctl) { (void)ctl; }
int os_nexus_controller_get_fd(const void *ctl) { (void)ctl; return (int)fail(E_INVAL); }
#define NXC(name, ...) int name(const void *ctl, ##__VA_ARGS__) { (void)ctl; return E_NOTSUP; }
NXC(os_nexus_controller_register_provider, const char *name, int type, const void *attr, u8 *prov)
NXC(os_nexus_controller_deregister_provider, const u8 *prov)
NXC(os_nexus_controller_alloc_provider_instance, const u8 *prov, u8 *inst)
NXC(os_nexus_controller_free_provider_instance, const u8 *inst)
NXC(os_nexus_controller_bind_provider_instance, const u8 *inst, u32 port, int pid, const u8 *exec_uuid, const void *key, u32 keylen, u32 flags)
NXC(os_nexus_controller_unbind_provider_instance, const u8 *inst, u32 port)
NXC(os_nexus_controller_read_provider_attr, const u8 *prov, void *attr)
NXC(os_nexus_controller_add_traffic_rule, const char *ifname, const void *desc, const void *action, u32 flags, u8 *rule)
NXC(os_nexus_controller_remove_traffic_rule, const u8 *rule)
NXC(os_nexus_controller_iterate_traffic_rules, void *cb, void *arg)
#undef NXC
int os_nexus_flow_set_wake_from_sleep(const u8 *nx, const u8 *flow, int enable) { (void)nx; (void)flow; (void)enable; return E_NOTSUP; }
int os_nexus_flow_set_connection_idle(const u8 *nx, const u8 *flow, int enable) { (void)nx; (void)flow; (void)enable; return E_NOTSUP; }

/* ---------------------------------------------------------------- syscalls cruas do Skywalk */
#define SKY_RAW(name, ...) int name(__VA_ARGS__) { return (int)fail(E_NOTSUP); }
SKY_RAW(__channel_open, void *init, u32 len)
SKY_RAW(__channel_get_info, int fd, void *info, u32 len)
SKY_RAW(__channel_sync, int fd, int mode, int flags)
SKY_RAW(__channel_get_opt, int fd, u32 opt, void *val, u32 *len)
SKY_RAW(__channel_set_opt, int fd, u32 opt, const void *val, u32 len)
SKY_RAW(__nexus_open, void)
SKY_RAW(__nexus_register, int ctl, void *reg, u32 len, u8 *uuid, u32 uuidlen)
SKY_RAW(__nexus_deregister, int ctl, const u8 *uuid, u32 len)
SKY_RAW(__nexus_create, int ctl, const u8 *prov, u32 provlen, u8 *inst, u32 instlen)
SKY_RAW(__nexus_destroy, int ctl, const u8 *inst, u32 len)
SKY_RAW(__nexus_get_opt, int ctl, u32 opt, void *val, u32 *len)
SKY_RAW(__nexus_set_opt, int ctl, u32 opt, const void *val, u32 len)
SKY_RAW(__os_nexus_ifattach, int ctl, const u8 *inst, const char *ifname, const u8 *dev, int host, u8 *out)
SKY_RAW(__os_nexus_ifdetach, int ctl, const u8 *inst, const u8 *nx_if)
SKY_RAW(__os_nexus_flow_add, int ctl, const u8 *nx, void *req)
SKY_RAW(__os_nexus_flow_del, int ctl, const u8 *nx, void *req)
SKY_RAW(__os_nexus_get_llink_info, int ctl, const u8 *nx, void *info, u32 len)
#undef SKY_RAW

/* ---------------------------------------------------------------- pacotes e buflets */
#define PKT_MAGIC 0x534b5950u                      /* 'SKYP' */
#define BUF_MAGIC 0x534b5942u                      /* 'SKYB' */
typedef struct skbuf { u32 magic; struct skbuf *next; u8 *obj; u32 limit, off, len; } skbuf_t;
enum {
    PF_AGG, PF_COMPGEN, PF_EXPIRE, PF_EXPIRY_ACT, PF_GRP_START, PF_GRP_END, PF_HEADROOM, PF_CSUM_START, PF_CSUM_VAL,
    PF_CSUM_FLAGS, PF_KEEPALIVE, PF_LINK_BCAST, PF_LINK_FCS, PF_LINK_HDRLEN, PF_LINK_MCAST, PF_PKTID, PF_SEGS,
    PF_SVC, PF_TRACE, PF_TC, PF_RETRANS, PF_TRAFFIC_BG, PF_TRAFFIC_RT, PF_TRUNC, PF_VLAN, PF_WAKE, PF_USE,
    PF_L4S, PF_PROTO_SEG, PF_LAST_PKT, PF_TSO, PF_TXTS, PF_APPMETA_TYPE, PF_APPMETA_VAL, PF_FINAL, PF_N
};
typedef struct { u32 magic; u64 f[PF_N]; u8 flow[16]; int has_flow; u8 token[16]; u16 toklen; skbuf_t *bufs; } skpkt_t;
static skpkt_t *pkt(u64 ph) { skpkt_t *p = (skpkt_t *)(uintptr_t)ph; return p && p->magic == PKT_MAGIC ? p : 0; }
static skbuf_t *buf(u64 bh) { skbuf_t *b = (skbuf_t *)(uintptr_t)bh; return b && b->magic == BUF_MAGIC ? b : 0; }
#define PGET(name, idx, T) T name(u64 ph) { skpkt_t *p = pkt(ph); return p ? (T)p->f[idx] : (T)0; }
#define PSET(name, idx, T) int name(u64 ph, T v) { skpkt_t *p = pkt(ph); if (!p) return E_INVAL; p->f[idx] = (u64)v; return 0; }
PGET(os_packet_get_aggregation_type, PF_AGG, u32)
PGET(os_packet_get_compression_generation_count, PF_COMPGEN, u32)
PSET(os_packet_set_compression_generation_count, PF_COMPGEN, u32)
PGET(os_packet_get_expiry_action, PF_EXPIRY_ACT, u32)
PSET(os_packet_set_expiry_action, PF_EXPIRY_ACT, u32)
PGET(os_packet_get_group_start, PF_GRP_START, int)
PSET(os_packet_set_group_start, PF_GRP_START, int)
PGET(os_packet_get_group_end, PF_GRP_END, int)
PSET(os_packet_set_group_end, PF_GRP_END, int)
PGET(os_packet_get_headroom, PF_HEADROOM, u8)
PSET(os_packet_set_headroom, PF_HEADROOM, u8)
PGET(os_packet_get_keep_alive, PF_KEEPALIVE, int)
PSET(os_packet_set_keep_alive, PF_KEEPALIVE, int)
PGET(os_packet_get_link_broadcast, PF_LINK_BCAST, int)
PSET(os_packet_set_link_broadcast, PF_LINK_BCAST, int)
PGET(os_packet_get_link_ethfcs, PF_LINK_FCS, int)
PSET(os_packet_set_link_ethfcs, PF_LINK_FCS, int)
PGET(os_packet_get_link_header_length, PF_LINK_HDRLEN, u8)
PSET(os_packet_set_link_header_length, PF_LINK_HDRLEN, u8)
PGET(os_packet_get_link_multicast, PF_LINK_MCAST, int)
PSET(os_packet_set_link_multicast, PF_LINK_MCAST, int)
PGET(os_packet_get_segment_count, PF_SEGS, u16)
PGET(os_packet_get_service_class, PF_SVC, u32)
PSET(os_packet_set_service_class, PF_SVC, u32)
PGET(os_packet_get_trace_id, PF_TRACE, u64)
PSET(os_packet_set_trace_id, PF_TRACE, u64)
PGET(os_packet_get_traffic_class, PF_TC, u32)
PSET(os_packet_set_traffic_class, PF_TC, u32)
PGET(os_packet_get_transport_retransmit, PF_RETRANS, int)
PSET(os_packet_set_transport_retransmit, PF_RETRANS, int)
PGET(os_packet_get_transport_traffic_background, PF_TRAFFIC_BG, int)
PSET(os_packet_set_transport_traffic_background, PF_TRAFFIC_BG, int)
PGET(os_packet_get_transport_traffic_realtime, PF_TRAFFIC_RT, int)
PSET(os_packet_set_transport_traffic_realtime, PF_TRAFFIC_RT, int)
PGET(os_packet_get_truncated, PF_TRUNC, int)
PGET(os_packet_get_wake_flag, PF_WAKE, int)
PSET(os_packet_set_wake_flag, PF_WAKE, int)
PSET(os_packet_set_l4s_flag, PF_L4S, int)
PSET(os_packet_set_protocol_segment_size, PF_PROTO_SEG, u16)
PSET(os_packet_set_transport_last_packet, PF_LAST_PKT, int)
PSET(os_packet_set_tso_flags, PF_TSO, u32)
PSET(os_packet_set_tx_timestamp, PF_TXTS, u64)
PSET(os_packet_set_packetid, PF_PKTID, u64)
#undef PGET
#undef PSET
int os_packet_get_packetid(u64 ph, u64 *id) { skpkt_t *p = pkt(ph); if (!p || !id) return E_INVAL; *id = p->f[PF_PKTID]; return 0; }
int os_packet_get_expire_time(u64 ph, u64 *t) { skpkt_t *p = pkt(ph); if (!p || !t) return E_INVAL; if (!p->f[PF_EXPIRE]) return E_NOENT; *t = p->f[PF_EXPIRE]; return 0; }
int os_packet_set_expire_time(u64 ph, u64 t) { skpkt_t *p = pkt(ph); if (!p) return E_INVAL; p->f[PF_EXPIRE] = t; return 0; }
/* VLAN: tag de 16 bits = prioridade (3 bits) | DEI | id (12 bits) */
int os_packet_set_vlan_tag(u64 ph, u16 tag, int tag_in_pkt) { (void)tag_in_pkt; skpkt_t *p = pkt(ph); if (!p) return E_INVAL; p->f[PF_VLAN] = (u64)tag | 0x10000; return 0; }
int os_packet_get_vlan_tag(u64 ph, u16 *tag, int *tag_in_pkt) {
    skpkt_t *p = pkt(ph);
    if (!p || !tag) return E_INVAL;
    if (!(p->f[PF_VLAN] & 0x10000)) return E_NOENT;
    *tag = (u16)p->f[PF_VLAN];
    if (tag_in_pkt) *tag_in_pkt = 0;
    return 0;
}
u16 os_packet_get_vlan_id(u16 tag) { return tag & 0x0fff; }
u8 os_packet_get_vlan_priority(u16 tag) { return (u8)(tag >> 13); }
int os_packet_set_inet_checksum(u64 ph, u32 flags, u16 start, u16 stuff_or_val) {
    skpkt_t *p = pkt(ph);
    if (!p) return E_INVAL;
    p->f[PF_CSUM_FLAGS] = flags; p->f[PF_CSUM_START] = start; p->f[PF_CSUM_VAL] = stuff_or_val;
    return 0;
}
int os_packet_add_inet_csum_flags(u64 ph, u32 flags) { skpkt_t *p = pkt(ph); if (!p) return E_INVAL; p->f[PF_CSUM_FLAGS] |= flags; return 0; }
u32 os_packet_get_inet_checksum(u64 ph, u16 *start, u16 *val, int *tx) {
    skpkt_t *p = pkt(ph);
    if (!p) return 0;
    if (start) *start = (u16)p->f[PF_CSUM_START];
    if (val) *val = (u16)p->f[PF_CSUM_VAL];
    if (tx) *tx = 1;
    return (u32)p->f[PF_CSUM_FLAGS];
}
int os_packet_set_flow_uuid(u64 ph, const u8 *u) { skpkt_t *p = pkt(ph); if (!p || !u) return E_INVAL; memcpy(p->flow, u, 16); p->has_flow = 1; return 0; }
int os_packet_get_flow_uuid(u64 ph, u8 *u) { skpkt_t *p = pkt(ph); if (!p || !u) return E_INVAL; if (p->has_flow) memcpy(u, p->flow, 16); else memset(u, 0, 16); return 0; }
int os_packet_clear_flow_uuid(u64 ph) { skpkt_t *p = pkt(ph); if (!p) return E_INVAL; memset(p->flow, 0, 16); p->has_flow = 0; return 0; }
int os_packet_set_token(u64 ph, const void *tok, u16 len) {
    skpkt_t *p = pkt(ph);
    if (!p || (len && !tok) || len > 16) return E_INVAL;
    if (len) memcpy(p->token, tok, len);
    p->toklen = len;
    return 0;
}
int os_packet_get_token(u64 ph, void *tok, u16 *len) {
    skpkt_t *p = pkt(ph);
    if (!p || !len) return E_INVAL;
    if (!p->toklen) return E_NOENT;
    if (!tok || *len < p->toklen) return E_INVAL;
    memcpy(tok, p->token, p->toklen);
    *len = p->toklen;
    return 0;
}
int os_packet_set_app_metadata(u64 ph, u8 type, u8 val) { skpkt_t *p = pkt(ph); if (!p) return E_INVAL; p->f[PF_APPMETA_TYPE] = type; p->f[PF_APPMETA_VAL] = val; return 0; }
u16 os_packet_increment_use_count(u64 ph) { skpkt_t *p = pkt(ph); return p ? (u16)++p->f[PF_USE] : 0; }
u16 os_packet_decrement_use_count(u64 ph) { skpkt_t *p = pkt(ph); if (!p || !p->f[PF_USE]) return 0; return (u16)--p->f[PF_USE]; }
u32 os_packet_get_data_length(u64 ph) {
    skpkt_t *p = pkt(ph);
    u32 n = 0;
    for (skbuf_t *b = p ? p->bufs : 0; b; b = b->next) n += b->len;
    return n;
}
u16 os_packet_get_buflet_count(u64 ph) {
    skpkt_t *p = pkt(ph);
    u16 n = 0;
    for (skbuf_t *b = p ? p->bufs : 0; b; b = b->next) n++;
    return n;
}
u64 os_packet_get_next_buflet(u64 ph, u64 bprev) {
    skpkt_t *p = pkt(ph);
    if (!p) return 0;
    skbuf_t *b = bprev ? buf(bprev) : 0;
    return (u64)(uintptr_t)(b ? b->next : (bprev ? 0 : p->bufs));
}
int os_packet_add_buflet(u64 ph, u64 bprev, u64 bnew) {
    skpkt_t *p = pkt(ph);
    skbuf_t *n = buf(bnew), *prev = bprev ? buf(bprev) : 0;
    if (!p || !n || (bprev && !prev) || n->next) return E_INVAL;
    if (prev) { n->next = prev->next; prev->next = n; }
    else { n->next = p->bufs; p->bufs = n; }
    return 0;
}
/* finalize fecha os metadados: o pacote precisa ter dados e o primeiro buflet tem de caber o headroom */
int os_packet_finalize(u64 ph) {
    skpkt_t *p = pkt(ph);
    if (!p || !p->bufs) return E_INVAL;
    if (p->f[PF_HEADROOM] > p->bufs->off) return E_INVAL;
    p->f[PF_FINAL] = 1;
    return 0;
}
void os_packet_trace_event(u64 ph, u32 event) { skpkt_t *p = pkt(ph); if (p && !p->f[PF_TRACE]) p->f[PF_TRACE] = event; }
void *os_buflet_get_object_address(u64 bh) { skbuf_t *b = buf(bh); return b ? b->obj : 0; }
u32 os_buflet_get_object_limit(u64 bh) { skbuf_t *b = buf(bh); return b ? b->limit : 0; }
void *os_buflet_get_data_address(u64 bh) { skbuf_t *b = buf(bh); return b ? b->obj + b->off : 0; }
u32 os_buflet_get_data_limit(u64 bh) { skbuf_t *b = buf(bh); return b ? b->limit - b->off : 0; }
u32 os_buflet_get_data_offset(u64 bh) { skbuf_t *b = buf(bh); return b ? b->off : 0; }
u32 os_buflet_get_data_length(u64 bh) { skbuf_t *b = buf(bh); return b ? b->len : 0; }
int os_buflet_set_data_offset(u64 bh, u32 off) {
    skbuf_t *b = buf(bh);
    if (!b || off > b->limit || off + b->len > b->limit) return E_INVAL;
    b->off = off;
    return 0;
}
int os_buflet_set_data_length(u64 bh, u32 len) {
    skbuf_t *b = buf(bh);
    if (!b || b->off + len > b->limit) return E_INVAL;
    b->len = len;
    return 0;
}

/* ---------------------------------------------------------------- somas de verificação (RFC 1071) */
/* soma parcial em 32 bits, palavras de 16 bits na ordem da memória (como o in_cksum do BSD) */
static u64 sum16(const u8 *p, u32 len, u64 s, int odd_start) {
    if (odd_start && len) { s += (u64)p[0] << 8; p++; len--; }   /* byte que completa a palavra anterior */
    while (len >= 2) { s += (u64)(p[0] | (u32)p[1] << 8); p += 2; len -= 2; }
    if (len) s += p[0];
    return s;
}
static u32 fold32(u64 s) {
    while (s >> 32) s = (s & 0xffffffffull) + (s >> 32);
    return (u32)s;
}
static u16 fold16(u64 s) {
    while (s >> 16) s = (s & 0xffff) + (s >> 16);
    return (u16)s;
}
u32 os_cpu_in_cksum(const void *data, u32 len, u32 initial) { return fold32(sum16(data, len, initial, 0)); }
u32 os_cpu_copy_in_cksum(const void *src, void *dst, u32 len, u32 initial) {
    if (len) memcpy(dst, src, len);
    return os_cpu_in_cksum(dst, len, initial);
}
/* a cadeia de mbufs é do kernel: no espaço de usuário não existe mbuf; um ponteiro nulo é a cadeia vazia */
u32 os_cpu_in_cksum_mbuf(const void *m, int len, int off, u32 initial) { (void)off; return m && len > 0 ? (u32)fail(E_INVAL) : initial; }
/* soma final de 16 bits (sem o complemento: o chamador inverte, como o os_inet_checksum do libsystem_kernel) */
u16 os_inet_checksum(const void *data, u32 len, u32 sum0) { return fold16(sum16(data, len, sum0, 0)); }
u16 os_copy_and_inet_checksum(const void *src, void *dst, u32 len, u32 sum0) {
    if (len) memcpy(dst, src, len);
    return os_inet_checksum(dst, len, sum0);
}
