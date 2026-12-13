/*
 * mOS libSystem — vmnet: a API de redes (vmnet_network_configuration_* e vmnet_network_*, macOS 26).
 *
 * Configuração e rede são objetos CF (classes ObjC com o estado depois do isa): CFRetain/CFRelease funcionam.
 *   - vmnet_network_configuration_create aceita VMNET_SHARED_MODE e VMNET_HOST_MODE (o bridged não tem rede própria:
 *     VMNET_INVALID_ARGUMENT). Padrões da API: NAT44, NAT66, DHCP, proxy de DNS e anúncio de roteador ligados,
 *     MTU 1500, sub-rede IPv4 /24 dentro de 192.168/16 e prefixo IPv6 ULA aleatório (/64).
 *   - disable_* desligam o serviço; set_ipv4_subnet aceita máscara contígua de /8 a /30 e guarda o endereço já
 *     mascarado; set_mtu aceita de 1280 a 9216 (sem jumbo maior que isso); set_external_interface guarda o nome.
 *   - vmnet_network_create reserva a configuração: quando a sub-rede ficou no padrão, cada rede recebe uma /24
 *     própria (192.168.64.0, 192.168.65.0, ...), e get_ipv4_subnet/get_ipv6_prefix devolvem o que foi reservado.
 *   - vmnet_interface_start_with_network falha como o vmnet_start_interface do libSystem (services_corpus.c): o mOS
 *     não tem o serviço com.apple.vmnet, então o bloco recebe (VMNET_FAILURE, NULL) e nenhuma interface é criada.
 */
#include "foundation.h"

void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);
void arc4random_buf(void *buf, size_t n);
id objc_retain(id o);
void objc_release(id o);

#define VMNET_SUCCESS 1000
#define VMNET_FAILURE 1001
#define VMNET_INVALID_ARGUMENT 1003
#define VMNET_HOST_MODE 1000
#define VMNET_SHARED_MODE 1001

typedef struct {
    u32 mode;
    u8 nat44, nat66, dhcp, dns_proxy, router_adv, subnet_set, prefix_set, pad;
    u32 mtu;
    u8 subnet[4], mask[4];
    u8 prefix[16];
    u8 prefix_len;
    char ext_if[32];
} vmn_cfg_t;

typedef struct { cx_class_t *isa; vmn_cfg_t c; } vmn_obj_t;

static cx_class_t vmn_config_c, vmn_config_m, vmn_network_c, vmn_network_m;
static volatile int vmn_lock;
static u32 vmn_next_subnet;   /* próxima /24 de 192.168.64.0 em diante */

static void vmn_classes(void) {
    if (__atomic_load_n(&vmn_lock, __ATOMIC_ACQUIRE) == 2) return;
    int z = 0;
    if (__atomic_compare_exchange_n(&vmn_lock, &z, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        cx_class_t *ob = cx_class_named("NSObject");
        u32 extra = (u32)(sizeof(vmn_obj_t) - sizeof(cx_class_t *));
        cx_define_class(&vmn_config_c, &vmn_config_m, "OS_vmnet_network_configuration", ob, extra);
        cx_define_class(&vmn_network_c, &vmn_network_m, "OS_vmnet_network", ob, extra);
        __atomic_store_n(&vmn_lock, 2, __ATOMIC_RELEASE);
    }
    while (__atomic_load_n(&vmn_lock, __ATOMIC_ACQUIRE) != 2) {}
}

static vmn_obj_t *vmn_as(void *ref, cx_class_t *k) {
    vmn_obj_t *o = ref;
    return o && o->isa == k ? o : 0;
}
static void vmn_status(u32 *st, u32 v) { if (st) *st = v; }

void *vmnet_network_configuration_create(u32 mode, u32 *status) {
    if (mode != VMNET_SHARED_MODE && mode != VMNET_HOST_MODE) { vmn_status(status, VMNET_INVALID_ARGUMENT); return 0; }
    vmn_classes();
    vmn_obj_t *o = (vmn_obj_t *)cx_alloc_instance(&vmn_config_c);
    if (!o) { vmn_status(status, VMNET_FAILURE); return 0; }
    vmn_cfg_t *c = &o->c;
    memset(c, 0, sizeof *c);
    c->mode = mode;
    c->nat44 = c->nat66 = c->dhcp = c->dns_proxy = c->router_adv = 1;
    c->mtu = 1500;
    /* prefixo ULA: fd + 40 bits aleatórios + sub-rede 0, /64 */
    c->prefix[0] = 0xfd;
    arc4random_buf(&c->prefix[1], 5);
    c->prefix_len = 64;
    vmn_status(status, VMNET_SUCCESS);
    return o;
}

void vmnet_network_configuration_disable_nat44(void *cfg) { vmn_obj_t *o = vmn_as(cfg, &vmn_config_c); if (o) o->c.nat44 = 0; }
void vmnet_network_configuration_disable_nat66(void *cfg) { vmn_obj_t *o = vmn_as(cfg, &vmn_config_c); if (o) o->c.nat66 = 0; }
void vmnet_network_configuration_disable_dhcp(void *cfg) { vmn_obj_t *o = vmn_as(cfg, &vmn_config_c); if (o) o->c.dhcp = 0; }
void vmnet_network_configuration_disable_dns_proxy(void *cfg) { vmn_obj_t *o = vmn_as(cfg, &vmn_config_c); if (o) o->c.dns_proxy = 0; }
void vmnet_network_configuration_disable_router_advertisement(void *cfg) {
    vmn_obj_t *o = vmn_as(cfg, &vmn_config_c);
    if (o) o->c.router_adv = 0;
}

u32 vmnet_network_configuration_set_mtu(void *cfg, u32 mtu) {
    vmn_obj_t *o = vmn_as(cfg, &vmn_config_c);
    if (!o || mtu < 1280 || mtu > 9216) return VMNET_INVALID_ARGUMENT;
    o->c.mtu = mtu;
    return VMNET_SUCCESS;
}

u32 vmnet_network_configuration_set_external_interface(void *cfg, const char *name) {
    vmn_obj_t *o = vmn_as(cfg, &vmn_config_c);
    if (!o || !name) return VMNET_INVALID_ARGUMENT;
    size_t n = strlen(name);
    if (n == 0 || n >= sizeof o->c.ext_if) return VMNET_INVALID_ARGUMENT;
    memcpy(o->c.ext_if, name, n + 1);
    return VMNET_SUCCESS;
}

u32 vmnet_network_configuration_set_ipv4_subnet(void *cfg, const void *addr, const void *mask) {
    vmn_obj_t *o = vmn_as(cfg, &vmn_config_c);
    if (!o || !addr || !mask) return VMNET_INVALID_ARGUMENT;
    const u8 *a = addr, *m = mask;
    u32 mv = (u32)m[0] << 24 | (u32)m[1] << 16 | (u32)m[2] << 8 | m[3];
    u32 inv = ~mv;
    if ((inv & (inv + 1)) != 0) return VMNET_INVALID_ARGUMENT;      /* máscara não contígua */
    int bits = 0;
    for (u32 v = mv; v & 0x80000000u; v <<= 1) bits++;
    if (bits < 8 || bits > 30) return VMNET_INVALID_ARGUMENT;
    for (int i = 0; i < 4; i++) { o->c.subnet[i] = a[i] & m[i]; o->c.mask[i] = m[i]; }
    o->c.subnet_set = 1;
    return VMNET_SUCCESS;
}

void *vmnet_network_create(void *cfg, u32 *status) {
    vmn_obj_t *c = vmn_as(cfg, &vmn_config_c);
    if (!c) { vmn_status(status, VMNET_INVALID_ARGUMENT); return 0; }
    vmn_classes();
    vmn_obj_t *n = (vmn_obj_t *)cx_alloc_instance(&vmn_network_c);
    if (!n) { vmn_status(status, VMNET_FAILURE); return 0; }
    n->c = c->c;
    if (!n->c.subnet_set) {
        u32 k = __atomic_fetch_add(&vmn_next_subnet, 1, __ATOMIC_RELAXED) % 192;   /* 192.168.64.0 .. 192.168.255.0 */
        n->c.subnet[0] = 192; n->c.subnet[1] = 168; n->c.subnet[2] = (u8)(64 + k); n->c.subnet[3] = 0;
        n->c.mask[0] = n->c.mask[1] = n->c.mask[2] = 255; n->c.mask[3] = 0;
    }
    vmn_status(status, VMNET_SUCCESS);
    return n;
}

void vmnet_network_get_ipv4_subnet(void *net, void *subnet, void *mask) {
    vmn_obj_t *n = vmn_as(net, &vmn_network_c);
    if (subnet) { if (n) memcpy(subnet, n->c.subnet, 4); else memset(subnet, 0, 4); }
    if (mask) { if (n) memcpy(mask, n->c.mask, 4); else memset(mask, 0, 4); }
}

void vmnet_network_get_ipv6_prefix(void *net, void *prefix, u8 *len) {
    vmn_obj_t *n = vmn_as(net, &vmn_network_c);
    if (prefix) { if (n) memcpy(prefix, n->c.prefix, 16); else memset(prefix, 0, 16); }
    if (len) *len = n ? n->c.prefix_len : 0;
}

typedef struct { void *isa; int flags, res; void (*invoke)(void *, ...); } vmn_blk_t;
/* sem o serviço com.apple.vmnet: o bloco recebe (VMNET_FAILURE, NULL), como o vmnet_start_interface */
void *vmnet_interface_start_with_network(void *net, void *desc, void *queue, vmn_blk_t *done) {
    (void)net; (void)desc; (void)queue;
    if (done && done->invoke) done->invoke(done, (u32)VMNET_FAILURE, (void *)0);
    return 0;
}
