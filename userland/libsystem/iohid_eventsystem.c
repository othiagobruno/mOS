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
enum { HID_EVENT_FIELDS = 48 };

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
/* um IOHIDEvent: tipo, instante, opções (kIOHIDEventOption*), fase, remetente, os campos do próprio tipo (como
 * inteiro e como double: gravar um atualiza os dois) e a árvore de filhos (eventos agrupados) */
typedef struct {
    u32 type; u32 nfields; u64 timestamp; double f[HID_EVENT_FIELDS];
    i64 iv[HID_EVENT_FIELDS];
    u32 flags, phase; u64 sender;
    id children;                    /* NSMutableArray retido ou NULL */
    id parent;                      /* não retido (o pai retém o filho) */
    id attr;                        /* CFData de atributos retido ou NULL */
} hid_event_t;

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
static void event_dealloc(id self, SEL c) {
    hid_event_t *e = ivars(self);
    if (e->children) {
        u64 n = MSG0(u64, e->children, "count");
        for (u64 i = 0; i < n; i++) ((hid_event_t *)ivars(MSG(id, e->children, "objectAtIndex:", i)))->parent = 0;
        objc_release(e->children);
    }
    if (e->attr) objc_release(e->attr);
    e->children = e->attr = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}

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
    cx_add_method(&HIDEvent_c, "dealloc", (void *)event_dealloc);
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

/* campo = (tipo << 16) | índice (IOHIDEventFieldBase). O campo de outro tipo é procurado no próprio evento e depois
 * nos filhos (o primeiro do tipo, em profundidade), como a Apple faz com eventos agrupados; sem evento do tipo, 0. */
static hid_event_t *event_of_type(id e, u32 type) {
    if (!is_kind(e, &HIDEvent_c)) return 0;
    hid_event_t *ev = ivars(e);
    if (ev->type == type) return ev;
    u64 n = ev->children ? MSG0(u64, ev->children, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        hid_event_t *c = event_of_type(MSG(id, ev->children, "objectAtIndex:", i), type);
        if (c) return c;
    }
    return 0;
}
static hid_event_t *field_slot(void *event, u32 field, u32 *idx) {
    hid_event_t *ev = event_of_type((id)event, field >> 16);
    *idx = field & 0xffff;
    return ev && *idx < HID_EVENT_FIELDS ? ev : 0;
}
double IOHIDEventGetFloatValue(void *event, u32 field) {
    u32 i;
    hid_event_t *ev = field_slot(event, field, &i);
    return ev ? ev->f[i] : 0.0;
}

/* ================================================================ IOHIDEvent (IOHIDEvent.h / IOHIDEventPrivate.h) */
#define kIOHIDEventOptionIsAbsolute 0x00000001u
#define kIOHIDEventOptionIsRepeat   0x00010000u
static id event_new(u32 type, u64 ts, u32 options) {
    hid_init();
    if (!hid_ready) return 0;
    id e = cx_alloc_instance(&HIDEvent_c);
    if (!e) return 0;
    hid_event_t *ev = ivars(e);
    ev->type = type;
    ev->nfields = HID_EVENT_FIELDS;
    ev->timestamp = ts;
    ev->flags = options;
    return e;
}
static void set_i(hid_event_t *ev, u32 idx, i64 v) { if (idx < HID_EVENT_FIELDS) { ev->iv[idx] = v; ev->f[idx] = (double)v; } }
static void set_d(hid_event_t *ev, u32 idx, double v) { if (idx < HID_EVENT_FIELDS) { ev->f[idx] = v; ev->iv[idx] = (i64)v; } }
void *IOHIDEventCreate(void *alloc, u32 type, u64 timestamp, u32 options) { (void)alloc; return event_new(type, timestamp, options); }
/* cópia funda: campos, atributos e filhos */
void *IOHIDEventCreateCopy(void *alloc, void *event) {
    if (!is_kind((id)event, &HIDEvent_c)) return 0;
    hid_event_t *src = ivars((id)event);
    id e = event_new(src->type, src->timestamp, src->flags);
    if (!e) return 0;
    hid_event_t *ev = ivars(e);
    for (int i = 0; i < HID_EVENT_FIELDS; i++) { ev->f[i] = src->f[i]; ev->iv[i] = src->iv[i]; }
    ev->phase = src->phase;
    ev->sender = src->sender;
    if (src->attr) ev->attr = MSG0(id, src->attr, "copy");
    u64 n = src->children ? MSG0(u64, src->children, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id c = IOHIDEventCreateCopy(alloc, MSG(id, src->children, "objectAtIndex:", i));
        if (!c) continue;
        if (!ev->children) ev->children = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
        MSG(void, ev->children, "addObject:", c);
        ((hid_event_t *)ivars(c))->parent = e;
        objc_release(c);
    }
    return e;
}
u32 IOHIDEventGetType(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->type : 0; }
u64 IOHIDEventGetTimeStamp(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->timestamp : 0; }
void IOHIDEventSetTimeStamp(void *event, u64 ts) { if (is_kind((id)event, &HIDEvent_c)) ((hid_event_t *)ivars((id)event))->timestamp = ts; }
u32 IOHIDEventGetEventFlags(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->flags : 0; }
void IOHIDEventSetEventFlags(void *event, u32 f) { if (is_kind((id)event, &HIDEvent_c)) ((hid_event_t *)ivars((id)event))->flags = f; }
u32 IOHIDEventGetPhase(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->phase : 0; }
void IOHIDEventSetPhase(void *event, u32 p) { if (is_kind((id)event, &HIDEvent_c)) ((hid_event_t *)ivars((id)event))->phase = p; }
void IOHIDEventSetSenderID(void *event, u64 sender) { if (is_kind((id)event, &HIDEvent_c)) ((hid_event_t *)ivars((id)event))->sender = sender; }
u8 IOHIDEventIsAbsolute(void *event) { return (IOHIDEventGetEventFlags(event) & kIOHIDEventOptionIsAbsolute) != 0; }
u8 IOHIDEventIsRepeat(void *event) { return (IOHIDEventGetEventFlags(event) & kIOHIDEventOptionIsRepeat) != 0; }
void IOHIDEventSetRepeat(void *event, u8 r) {
    u32 f = IOHIDEventGetEventFlags(event);
    IOHIDEventSetEventFlags(event, r ? f | kIOHIDEventOptionIsRepeat : f & ~kIOHIDEventOptionIsRepeat);
}

/* valores: inteiro (CFIndex), double, float (IOHIDFloat = double no x86_64 e no arm64) e u64. As variantes
 * WithOptions escolhem o evento pelo tipo do campo do mesmo jeito (as opções não mudam a busca aqui). */
long IOHIDEventGetIntegerValue(void *event, u32 field) { u32 i; hid_event_t *ev = field_slot(event, field, &i); return ev ? (long)ev->iv[i] : 0; }
void IOHIDEventSetIntegerValue(void *event, u32 field, long v) { u32 i; hid_event_t *ev = field_slot(event, field, &i); if (ev) set_i(ev, i, v); }
double IOHIDEventGetDoubleValue(void *event, u32 field) { return IOHIDEventGetFloatValue(event, field); }
void IOHIDEventSetDoubleValue(void *event, u32 field, double v) { u32 i; hid_event_t *ev = field_slot(event, field, &i); if (ev) set_d(ev, i, v); }
void IOHIDEventSetFloatValue(void *e, u32 f, double v) { IOHIDEventSetDoubleValue(e, f, v); }
u64 IOHIDEventGetUInt64Value(void *event, u32 field) { return (u64)IOHIDEventGetIntegerValue(event, field); }
void IOHIDEventSetUInt64Value(void *event, u32 field, u64 v) { IOHIDEventSetIntegerValue(event, field, (long)v); }
long IOHIDEventGetIntegerValueWithOptions(void *e, u32 f, u32 o) { (void)o; return IOHIDEventGetIntegerValue(e, f); }
void IOHIDEventSetIntegerValueWithOptions(void *e, u32 f, long v, u32 o) { (void)o; IOHIDEventSetIntegerValue(e, f, v); }
double IOHIDEventGetFloatValueWithOptions(void *e, u32 f, u32 o) { (void)o; return IOHIDEventGetFloatValue(e, f); }
void IOHIDEventSetFloatValueWithOptions(void *e, u32 f, double v, u32 o) { (void)o; IOHIDEventSetDoubleValue(e, f, v); }
double IOHIDEventGetDoubleValueWithOptions(void *e, u32 f, u32 o) { (void)o; return IOHIDEventGetFloatValue(e, f); }
void IOHIDEventSetDoubleValueWithOptions(void *e, u32 f, double v, u32 o) { (void)o; IOHIDEventSetDoubleValue(e, f, v); }
u64 IOHIDEventGetUInt64ValueWithOptions(void *e, u32 f, u32 o) { (void)o; return IOHIDEventGetUInt64Value(e, f); }
void IOHIDEventSetUInt64ValueWithOptions(void *e, u32 f, u64 v, u32 o) { (void)o; IOHIDEventSetUInt64Value(e, f, v); }

/* árvore de eventos */
void IOHIDEventAppendEvent(void *parent, void *child, u32 options) {
    (void)options;
    if (!is_kind((id)parent, &HIDEvent_c) || !is_kind((id)child, &HIDEvent_c) || parent == child) return;
    hid_event_t *p = ivars((id)parent), *c = ivars((id)child);
    if (c->parent) return;                              /* um evento tem um pai só */
    if (!p->children) p->children = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    MSG(void, p->children, "addObject:", (id)child);
    c->parent = (id)parent;
}
void IOHIDEventRemoveEvent(void *parent, void *child, u32 options) {
    (void)options;
    if (!is_kind((id)parent, &HIDEvent_c) || !is_kind((id)child, &HIDEvent_c)) return;
    hid_event_t *p = ivars((id)parent), *c = ivars((id)child);
    if (!p->children || c->parent != (id)parent) return;
    c->parent = 0;
    MSG(void, p->children, "removeObjectIdenticalTo:", (id)child);
}
id IOHIDEventGetChildren(void *event) {
    hid_event_t *ev = is_kind((id)event, &HIDEvent_c) ? ivars((id)event) : 0;
    return ev && ev->children && MSG0(u64, ev->children, "count") ? ev->children : 0;
}
void *IOHIDEventGetParent(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->parent : 0; }
void *IOHIDEventGetEvent(void *event, u32 type) {
    if (!is_kind((id)event, &HIDEvent_c)) return 0;
    if (((hid_event_t *)ivars((id)event))->type == type) return event;
    id kids = IOHIDEventGetChildren(event);
    u64 n = kids ? MSG0(u64, kids, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        void *r = IOHIDEventGetEvent(MSG(id, kids, "objectAtIndex:", i), type);
        if (r) return r;
    }
    return 0;
}
void *IOHIDEventGetEventWithOptions(void *event, u32 type, u32 options) { (void)options; return IOHIDEventGetEvent(event, type); }
u8 IOHIDEventConformsTo(void *event, u32 type) { return IOHIDEventGetEvent(event, type) != 0; }
u8 IOHIDEventConformsToWithOptions(void *event, u32 type, u32 options) { (void)options; return IOHIDEventConformsTo(event, type); }

/* atributos: um CFData qualquer que acompanha o evento */
id IOHIDEventGetAttributeData(void *event) { return is_kind((id)event, &HIDEvent_c) ? ((hid_event_t *)ivars((id)event))->attr : 0; }
void IOHIDEventSetAttributeData(void *event, id data) {
    if (!is_kind((id)event, &HIDEvent_c)) return;
    hid_event_t *ev = ivars((id)event);
    id d = data ? MSG0(id, data, "copy") : 0;
    if (ev->attr) objc_release(ev->attr);
    ev->attr = d;
}
const u8 *IOHIDEventGetAttributeDataPtr(void *event) { id d = IOHIDEventGetAttributeData(event); return d ? MSG0(const u8 *, d, "bytes") : 0; }
long IOHIDEventGetAttributeDataLength(void *event) { id d = IOHIDEventGetAttributeData(event); return d ? (long)MSG0(u64, d, "length") : 0; }

/* teclado (kIOHIDEventTypeKeyboard = 3): UsagePage, Usage, Down nos campos 0, 1 e 2 */
void *IOHIDEventCreateKeyboardEvent(void *alloc, u64 ts, u32 page, u32 usage, u8 down, u32 options) {
    (void)alloc;
    id e = event_new(3, ts, options);
    if (!e) return 0;
    hid_event_t *ev = ivars(e);
    set_i(ev, 0, page); set_i(ev, 1, usage); set_i(ev, 2, down ? 1 : 0);
    return e;
}
/* definido pelo fabricante (kIOHIDEventTypeVendorDefined = 1): UsagePage, Usage, Version, DataLength e os bytes */
void *IOHIDEventCreateVendorDefinedEvent(void *alloc, u64 ts, u32 page, u32 usage, u32 version, const u8 *data, long len, u32 options) {
    (void)alloc;
    id e = event_new(1, ts, options);
    if (!e) return 0;
    hid_event_t *ev = ivars(e);
    set_i(ev, 0, page); set_i(ev, 1, usage); set_i(ev, 2, version); set_i(ev, 3, data && len > 0 ? len : 0);
    if (data && len > 0) {
        id d = MSG(id, (id)cx_class_named("NSData"), "dataWithBytes:length:", data, (u64)len);
        ev->attr = d ? objc_retain(d) : 0;
    }
    return e;
}
void IOHIDEventGetVendorDefinedData(void *event, u8 **data, long *len) {
    hid_event_t *ev = event_of_type((id)event, 1);
    if (data) *data = ev && ev->attr ? (u8 *)MSG0(const u8 *, ev->attr, "bytes") : 0;
    if (len) *len = ev && ev->attr ? (long)MSG0(u64, ev->attr, "length") : 0;
}

/* nomes dos tipos (IOHIDEventTypes.h) */
static const char *const k_type_names[] = {
    "NULL", "VendorDefined", "Button", "Keyboard", "Translation", "Rotation", "Scroll", "Scale", "Zoom", "Velocity",
    "Orientation", "Digitizer", "AmbientLightSensor", "Accelerometer", "Proximity", "Temperature", "NavigationSwipe",
    "Pointer", "Progress", "MultiAxisPointer", "Gyro", "Compass", "ZoomToggle", "DockSwipe", "SymbolicHotKey", "Power",
    "LED", "FluidTouchGesture", "BoundaryScroll", "Biometric", "Unicode", "AtmosphericPressure", "Force",
};
const char *IOHIDEventGetTypeString(u32 type) {
    return type < sizeof k_type_names / sizeof k_type_names[0] ? k_type_names[type] : "Unknown";
}
id IOHIDEventTypeGetName(u32 type) {
    static id names[sizeof k_type_names / sizeof k_type_names[0]];
    if (type >= sizeof k_type_names / sizeof k_type_names[0]) return 0;
    if (!names[type]) names[type] = cx_str(k_type_names[type]);
    return names[type];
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

/* ================================================================ IOHIDEvent (o que o bloco acima não cobre) */
static hid_event_t *event_of(void *e) { return is_kind((id)e, &HIDEvent_c) ? ivars((id)e) : 0; }
u64 IOHIDEventGetSenderID(void *e) { hid_event_t *ev = event_of(e); return ev ? ev->sender : 0; }
/* fase de momentum da rolagem (kIOHIDEventScrollMomentum*): só eventos de rolagem têm; os do mOS não */
u32 IOHIDEventGetScrollMomentum(void *e) { (void)e; return 0; }
