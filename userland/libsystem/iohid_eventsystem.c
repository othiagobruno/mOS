/*
 * mOS libSystem — IOHIDEventSystemClient (IOKit, SPI que o Chromium/Electron usa para ler sensores).
 *
 * O Electron (Cursor, VS Code) cria um cliente, filtra com IOHIDEventSystemClientSetMatching
 * ({PrimaryUsagePage, PrimaryUsage}) e, para cada serviço, pede o último evento de temperatura
 * (IOHIDServiceClientCopyEvent + IOHIDEventGetFloatValue). No mOS os serviços do sistema de eventos são os
 * dispositivos de entrada que o window server já tem: o teclado (página 1, uso 6) e o apontador (página 1,
 * uso 2). Não há sensores de temperatura, acelerômetro nem luz ambiente: o filtro desses não acha
 * serviço, CopyServices devolve um array vazio e o app segue sem a leitura, como num Mac sem o sensor.
 * Um serviço só entrega evento do tipo que produz; pedir outro tipo devolve NULL, como no macOS.
 *
 * Os apps de mouse e trackpad (rolagem invertida, aceleração) registram blocos de evento, de serviço novo e de
 * propriedade: eles ficam guardados no cliente, mas o window server não entrega eventos crus a um cliente nem
 * aparece serviço HID depois do boot, então nenhum é chamado. O app vê os dois serviços fixos e segue.
 *
 * Objetos CF do mOS são objetos ObjC (CFRetain/CFRelease/CFGetTypeID por mensagem); os três tipos aqui
 * são classes com o estado nas palavras extras da instância.
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
int strcmp(const char *a, const char *b);
void *_Block_copy(const void *b);
void _Block_release(const void *b);

enum { HID_PAGE_GENERIC_DESKTOP = 1, HID_USAGE_POINTER = 1, HID_USAGE_MOUSE = 2, HID_USAGE_KEYBOARD = 6 };
enum { HID_EVENT_FIELDS = 8 };

typedef struct {
    const char *product;
    int page, usage;
    int event_type;                 /* tipo de IOHIDEvent que o serviço produz (kIOHIDEventType*) */
    u64 registry_id;
} hid_service_desc_t;

/* kIOHIDEventTypeKeyboard = 3, kIOHIDEventTypePointer = 17 */
static const hid_service_desc_t k_services[] = {
    {"mOS Keyboard", HID_PAGE_GENERIC_DESKTOP, HID_USAGE_KEYBOARD, 3, 0x100000501ULL},
    {"mOS Pointer", HID_PAGE_GENERIC_DESKTOP, HID_USAGE_MOUSE, 17, 0x100000502ULL},
};
#define N_SERVICES ((int)(sizeof k_services / sizeof k_services[0]))

static cx_class_t HIDClient_c, HIDClient_m, HIDService_c, HIDService_m, HIDEvent_c, HIDEvent_m;
static int hid_ready;

/* matching: um dicionário (SetMatching) ou um array de dicionários (SetMatchingMultiple, casa com qualquer um).
 * Os blocos e callbacks ficam guardados (cópia do bloco) até o Unregister ou o dealloc: o mOS não tem serviço
 * HID que apareça ou suma depois do boot nem entrega eventos crus ao cliente, então nenhum deles é chamado. */
typedef struct {
    id matching; id props;
    void *event_blk, *match_blk, *queue, *runloop;
    void *prop_cb, *prop_target, *prop_ctx; id prop_key;
    int active;
} hid_client_t;                                                             /* +8 */
typedef struct { const hid_service_desc_t *d; } hid_service_t;              /* +8 */
typedef struct { u32 type; u32 nfields; u64 timestamp; u64 sender; double f[HID_EVENT_FIELDS]; } hid_event_t;

static void *ivars(id o) { return (u8 *)o + sizeof(void *); }

static void client_dealloc(id self, SEL c) {
    hid_client_t *s = ivars(self);
    if (s->matching) objc_release(s->matching);
    if (s->props) objc_release(s->props);
    if (s->prop_key) objc_release(s->prop_key);
    if (s->event_blk) _Block_release(s->event_blk);
    if (s->match_blk) _Block_release(s->match_blk);
    s->matching = s->props = s->prop_key = 0;
    s->event_blk = s->match_blk = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}

/* números de tipo CF (CFGetTypeID chama -_cfTypeID) */
enum { TID_CLIENT = 0x2C6, TID_SERVICE = 0x2C7, TID_EVENT = 0x2C8 };
static u64 tid_client(id s, SEL c) { (void)s; (void)c; return TID_CLIENT; }
static u64 tid_service(id s, SEL c) { (void)s; (void)c; return TID_SERVICE; }
static u64 tid_event(id s, SEL c) { (void)s; (void)c; return TID_EVENT; }

static void hid_init(void) {
    if (hid_ready) return;
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) return;
    cx_define_class(&HIDClient_c, &HIDClient_m, "__IOHIDEventSystemClient", ns, (u32)sizeof(hid_client_t));
    cx_add_method(&HIDClient_c, "dealloc", (void *)client_dealloc);
    cx_define_class(&HIDService_c, &HIDService_m, "__IOHIDServiceClient", ns, (u32)sizeof(hid_service_t));
    cx_define_class(&HIDEvent_c, &HIDEvent_m, "__IOHIDEvent", ns, (u32)sizeof(hid_event_t));
    cx_add_method(&HIDClient_c, "_cfTypeID", (void *)tid_client);
    cx_add_method(&HIDService_c, "_cfTypeID", (void *)tid_service);
    cx_add_method(&HIDEvent_c, "_cfTypeID", (void *)tid_event);
    hid_ready = 1;
}

static int is_kind(id o, cx_class_t *k) { return o && hid_ready && object_getClass(o) == k; }

/* um serviço novo a cada cópia, como o IOHIDServiceClientRef que a Apple devolve no array */
static id service_new(const hid_service_desc_t *d) {
    id o = cx_alloc_instance(&HIDService_c);
    if (o) ((hid_service_t *)ivars(o))->d = d;
    return o;
}

static long num_of(id v, int *ok) {
    *ok = 0;
    if (!v || !cx_responds(object_getClass(v), sel_registerName("longLongValue"))) return 0;
    *ok = 1;
    return (long)MSG0(long long, v, "longLongValue");
}

static id service_property(const hid_service_desc_t *d, const char *k) {
    if (!strcmp(k, "PrimaryUsagePage") || !strcmp(k, "DeviceUsagePage")) return cx_num_i(d->page);
    if (!strcmp(k, "PrimaryUsage") || !strcmp(k, "DeviceUsage")) return cx_num_i(d->usage);
    if (!strcmp(k, "Product")) return cx_str(d->product);
    if (!strcmp(k, "Manufacturer")) return cx_str("mOS");
    if (!strcmp(k, "Transport")) return cx_str("Virtual");
    if (!strcmp(k, "Built-In")) return MSG(id, (id)cx_class_named("NSNumber"), "numberWithBool:", (BOOL)1);
    if (!strcmp(k, "RegistryID")) return cx_num_i((i64)d->registry_id);
    if (!strcmp(k, "LocationID")) return cx_num_i(0);
    return 0;
}

/* cada chave do dicionário de filtro tem de bater com a propriedade do serviço */
static int service_matches(const hid_service_desc_t *d, id matching);
static int service_matches_any(const hid_service_desc_t *d, id matching) {
    if (!matching || !cx_responds(object_getClass(matching), sel_registerName("objectAtIndex:"))) return service_matches(d, matching);
    u64 n = MSG0(u64, matching, "count");
    if (!n) return 1;                       /* array vazio: sem filtro, como o NULL */
    for (u64 i = 0; i < n; i++) if (service_matches(d, MSG(id, matching, "objectAtIndex:", i))) return 1;
    return 0;
}
static int service_matches(const hid_service_desc_t *d, id matching) {
    if (!matching) return 1;
    if (!cx_responds(object_getClass(matching), sel_registerName("allKeys"))) return 1;
    id keys = MSG0(id, matching, "allKeys");
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id key = MSG(id, keys, "objectAtIndex:", i);
        id want = MSG(id, matching, "objectForKey:", key);
        const char *k = key && cx_is_str(key) ? cx_cstr(key) : 0;
        id have = k ? service_property(d, k) : 0;
        if (!have) return 0;
        int ok1, ok2;
        long a = num_of(want, &ok1), b = num_of(have, &ok2);
        if (ok1 && ok2) { if (a != b) return 0; continue; }
        if (!MSG(BOOL, have, "isEqual:", want)) return 0;
    }
    return 1;
}

void *IOHIDEventSystemClientCreate(void *allocator) {
    (void)allocator;
    hid_init();
    if (!hid_ready) return 0;
    return cx_alloc_instance(&HIDClient_c);
}

void IOHIDEventSystemClientSetMatching(void *client, id matching) {
    if (!is_kind((id)client, &HIDClient_c)) return;
    hid_client_t *s = ivars((id)client);
    if (matching) objc_retain(matching);
    if (s->matching) objc_release(s->matching);
    s->matching = matching;
}

u64 IOHIDEventSystemClientGetTypeID(void) { return TID_CLIENT; }
u64 IOHIDServiceClientGetTypeID(void) { return TID_SERVICE; }
u64 IOHIDEventGetTypeID(void) { return TID_EVENT; }

/* as propriedades do cliente ficam com ele (no macOS elas vão para os serviços que aceitam a chave; os dois
 * serviços daqui não têm ajustes graváveis) */
u8 IOHIDEventSystemClientSetProperty(void *client, id key, id value) {
    if (!is_kind((id)client, &HIDClient_c) || !key) return 0;
    hid_client_t *s = ivars((id)client);
    if (!s->props) s->props = objc_retain(MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary"));
    if (value) MSG(void, s->props, "setObject:forKey:", value, key);
    else MSG(void, s->props, "removeObjectForKey:", key);
    return 1;
}
id IOHIDEventSystemClientCopyProperty(void *client, id key) {
    if (!is_kind((id)client, &HIDClient_c) || !key) return 0;
    hid_client_t *s = ivars((id)client);
    id v = s->props ? MSG(id, s->props, "objectForKey:", key) : 0;
    return v ? objc_retain(v) : 0;
}

id IOHIDEventSystemClientCopyServices(void *client) {
    if (!is_kind((id)client, &HIDClient_c)) return 0;
    hid_client_t *s = ivars((id)client);
    id arr = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    for (int i = 0; arr && i < N_SERVICES; i++) {
        if (!service_matches_any(&k_services[i], s->matching)) continue;
        id sv = service_new(&k_services[i]);
        if (!sv) continue;
        MSG(void, arr, "addObject:", sv);
        objc_release(sv);
    }
    return arr;
}

id IOHIDServiceClientCopyProperty(void *service, id key) {
    if (!is_kind((id)service, &HIDService_c) || !key || !cx_is_str(key)) return 0;
    const hid_service_desc_t *d = ((hid_service_t *)ivars((id)service))->d;
    id v = d ? service_property(d, cx_cstr(key)) : 0;
    return v ? objc_retain(v) : 0;
}

/* O window server do mOS não guarda um "último evento" por dispositivo para consulta: teclado e apontador
 * entregam os eventos pela fila de cada app. Um tipo que o serviço não produz (temperatura, luz...) é NULL
 * no macOS também. Pedido do tipo do próprio serviço: evento sem campos preenchidos e marcado com o
 * instante do pedido, que é o que o serviço sabe dizer. */
void *IOHIDServiceClientCopyEvent(void *service, long long type, long long options, u64 timestamp) {
    (void)options;
    if (!is_kind((id)service, &HIDService_c)) return 0;
    const hid_service_desc_t *d = ((hid_service_t *)ivars((id)service))->d;
    if (!d || d->event_type != (int)type) return 0;
    id e = cx_alloc_instance(&HIDEvent_c);
    if (!e) return 0;
    hid_event_t *ev = ivars(e);
    ev->type = (u32)type;
    ev->nfields = HID_EVENT_FIELDS;
    ev->timestamp = timestamp;
    ev->sender = d->registry_id;
    return e;
}

/* campo = (tipo << 16) | índice (IOHIDEventFieldBase). Campo de outro tipo de evento é 0, como na Apple. */
double IOHIDEventGetFloatValue(void *event, u32 field) {
    if (!is_kind((id)event, &HIDEvent_c)) return 0.0;
    hid_event_t *ev = ivars((id)event);
    u32 type = field >> 16, idx = field & 0xffff;
    if (type != ev->type || idx >= ev->nfields) return 0.0;
    return ev->f[idx];
}

/* ================================================================ criação e ciclo de vida do cliente */
/* simples, monitor, passivo, rastreador ou administrador (IOHIDEventSystemClientType): o mOS dá o mesmo cliente */
void *IOHIDEventSystemClientCreateSimpleClient(void *allocator) { return IOHIDEventSystemClientCreate(allocator); }
void *IOHIDEventSystemClientCreateWithType(void *allocator, i32 type, id attrs) { (void)type; (void)attrs; return IOHIDEventSystemClientCreate(allocator); }

void IOHIDEventSystemClientSetMatchingMultiple(void *client, id arr) { IOHIDEventSystemClientSetMatching(client, arr); }

static hid_client_t *client_of(void *c) { return is_kind((id)c, &HIDClient_c) ? ivars((id)c) : 0; }
void IOHIDEventSystemClientScheduleWithRunLoop(void *c, void *rl, id mode) { hid_client_t *s = client_of(c); (void)mode; if (s) s->runloop = rl; }
void IOHIDEventSystemClientUnscheduleWithRunLoop(void *c, void *rl, id mode) { hid_client_t *s = client_of(c); (void)mode; if (s && s->runloop == rl) s->runloop = 0; }
void IOHIDEventSystemClientScheduleWithDispatchQueue(void *c, void *q) { hid_client_t *s = client_of(c); if (s) s->queue = q; }
void IOHIDEventSystemClientUnscheduleFromDispatchQueue(void *c, void *q) { hid_client_t *s = client_of(c); if (s && s->queue == q) s->queue = 0; }
void IOHIDEventSystemClientSetDispatchQueue(void *c, void *q) { hid_client_t *s = client_of(c); if (s) s->queue = q; }
void IOHIDEventSystemClientActivate(void *c) { hid_client_t *s = client_of(c); if (s) s->active = 1; }
void IOHIDEventSystemClientCancel(void *c) { hid_client_t *s = client_of(c); if (s) { s->active = 0; s->queue = 0; } }

/* ================================================================ blocos e callbacks */
static void set_block(void **slot, void *blk) {
    void *n = blk ? _Block_copy(blk) : 0;
    if (*slot) _Block_release(*slot);
    *slot = n;
}
/* eventos crus (rolagem, ponteiro) não saem do window server para o cliente: o bloco fica guardado e não é chamado */
void IOHIDEventSystemClientRegisterEventBlock(void *c, void *blk, void *target, void *refcon) {
    hid_client_t *s = client_of(c); (void)target; (void)refcon; if (s) set_block(&s->event_blk, blk);
}
void IOHIDEventSystemClientUnregisterEventBlock(void *c, void *blk, void *target, void *refcon) {
    hid_client_t *s = client_of(c); (void)blk; (void)target; (void)refcon; if (s) set_block(&s->event_blk, 0);
}
void IOHIDEventSystemClientRegisterEventCallback(void *c, void *cb, void *target, void *ref) { (void)c; (void)cb; (void)target; (void)ref; }
void IOHIDEventSystemClientUnregisterEventCallback(void *c, void *cb, void *target, void *ref) { (void)c; (void)cb; (void)target; (void)ref; }
/* o bloco de serviço novo vale para os que aparecerem depois; teclado e apontador já estão em CopyServices */
void IOHIDEventSystemClientRegisterDeviceMatchingBlock(void *c, void *blk, void *target, void *refcon) {
    hid_client_t *s = client_of(c); (void)target; (void)refcon; if (s) set_block(&s->match_blk, blk);
}
void IOHIDEventSystemClientUnregisterDeviceMatchingBlock(void *c) { hid_client_t *s = client_of(c); if (s) set_block(&s->match_blk, 0); }
void IOHIDEventSystemClientRegisterDeviceMatchingCallback(void *c, void *cb, void *target, void *refcon) { (void)c; (void)cb; (void)target; (void)refcon; }
/* a propriedade só muda por IOHIDEventSystemClientSetProperty deste processo, que já sabe o valor novo */
void IOHIDEventSystemClientRegisterPropertyChangedCallback(void *c, id key, void *cb, void *target, void *ctx) {
    hid_client_t *s = client_of(c);
    if (!s) return;
    if (key) objc_retain(key);
    if (s->prop_key) objc_release(s->prop_key);
    s->prop_key = key;
    s->prop_cb = cb; s->prop_target = target; s->prop_ctx = ctx;
}
void IOHIDEventSystemClientUnregisterPropertyChangedCallback(void *c, id key, void *cb, void *target, void *ctx) {
    hid_client_t *s = client_of(c);
    (void)key; (void)cb; (void)target; (void)ctx;
    if (!s) return;
    if (s->prop_key) objc_release(s->prop_key);
    s->prop_key = 0; s->prop_cb = s->prop_target = s->prop_ctx = 0;
}
/* um serviço do mOS não é removido enquanto o sistema roda */
void IOHIDServiceClientRegisterRemovalBlock(void *svc, void *blk, void *target, void *refcon) { (void)svc; (void)blk; (void)target; (void)refcon; }
void IOHIDServiceClientRegisterRemovalCallback(void *svc, void *cb, void *target, void *refcon) { (void)svc; (void)cb; (void)target; (void)refcon; }

/* ================================================================ serviços */
void *IOHIDEventSystemClientCopyServiceForRegistryID(void *client, u64 rid) {
    if (!client_of(client)) return 0;
    for (int i = 0; i < N_SERVICES; i++) if (k_services[i].registry_id == rid) return service_new(&k_services[i]);
    return 0;
}
/* os dois serviços não têm ajuste gravável (aceleração e afins ficam no window server) */
u8 IOHIDServiceClientSetProperty(void *service, id key, id v) { (void)service; (void)key; (void)v; return 0; }
/* regra Get: o número vive com o serviço (as propriedades são estáticas e o cx_num_i fica no pool) */
id IOHIDServiceClientGetRegistryID(void *service) {
    if (!is_kind((id)service, &HIDService_c)) return 0;
    const hid_service_desc_t *d = ((hid_service_t *)ivars((id)service))->d;
    return d ? cx_num_i((i64)d->registry_id) : 0;
}
u8 IOHIDServiceClientConformsTo(void *service, u32 page, u32 usage) {
    if (!is_kind((id)service, &HIDService_c)) return 0;
    const hid_service_desc_t *d = ((hid_service_t *)ivars((id)service))->d;
    return d && (u32)d->page == page && (u32)d->usage == usage;
}

/* ================================================================ IOHIDEvent */
static hid_event_t *event_of(void *e) { return is_kind((id)e, &HIDEvent_c) ? ivars((id)e) : 0; }
u32 IOHIDEventGetType(void *e) { hid_event_t *ev = event_of(e); return ev ? ev->type : 0; }   /* kIOHIDEventTypeNULL */
u64 IOHIDEventGetTimeStamp(void *e) { hid_event_t *ev = event_of(e); return ev ? ev->timestamp : 0; }
void IOHIDEventSetTimeStamp(void *e, u64 ts) { hid_event_t *ev = event_of(e); if (ev) ev->timestamp = ts; }
u64 IOHIDEventGetSenderID(void *e) { hid_event_t *ev = event_of(e); return ev ? ev->sender : 0; }
/* fase de momentum da rolagem (kIOHIDEventScrollMomentum*): só eventos de rolagem têm; os do mOS não */
u32 IOHIDEventGetScrollMomentum(void *e) { (void)e; return 0; }
/* mesmo campo que IOHIDEventGetFloatValue lê: (tipo << 16) | índice, só do tipo do próprio evento */
void IOHIDEventSetFloatValue(void *e, u32 field, double v) {
    hid_event_t *ev = event_of(e);
    u32 type = field >> 16, idx = field & 0xffff;
    if (ev && type == ev->type && idx < ev->nfields) ev->f[idx] = v;
}
long IOHIDEventGetIntegerValue(void *e, u32 field) { return (long)IOHIDEventGetFloatValue(e, field); }
void IOHIDEventSetIntegerValue(void *e, u32 field, long v) { IOHIDEventSetFloatValue(e, field, (double)v); }
