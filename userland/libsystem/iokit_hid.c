/*
 * mOS libSystem — IOKit HID (IOHIDManager, IOHIDDevice, IOHIDElement, IOHIDValue, IOHIDQueue, IOHIDTransaction,
 * IOHIDUserDevice) e o que sobra da hidsystem antiga (IOHIDGet/Set*, NX*).
 *
 * Os dispositivos são as entradas IOHIDDevice do registro (iokit_registro.c): o teclado e o apontador que o
 * window server usa, com o descritor de relatório de boot de cada um. O IOHIDManager acha esses dispositivos
 * pelo dicionário de casamento, chama o callback de casamento quando é agendado (run loop ou fila) e
 * IOHIDDeviceCopyMatchingElements devolve os elementos montados a partir do descritor (parser HID genérico).
 *
 * Ler entrada direto do HID não é possível no mOS: o kernel entrega teclado e apontador só ao window server, e a
 * permissão que o macOS controla por "Monitoração de Entrada" (IOHIDCheckAccess) fica negada. Por isso
 * IOHIDDeviceOpen e IOHIDManagerOpen devolvem kIOReturnNotPermitted, como num Mac sem a permissão, e tudo o que lê
 * ou escreve relatórios num dispositivo fechado devolve kIOReturnNotOpen. Valores, filas e transações são objetos
 * completos (criar, guardar, escalar), só não recebem nada do hardware.
 *
 * Objetos CF do mOS são objetos ObjC; cada tipo aqui é uma classe com o estado nas palavras extras da instância e
 * responde a -_cfTypeID (os números de tipo já usados pelo libSystem).
 */
#include "iokit_priv.h"

void *CFRunLoopSourceCreate(void *alloc, long order, void *ctx);
void CFRunLoopSourceSignal(void *s);
void CFRunLoopAddSource(void *rl, void *s, void *mode);
void CFRunLoopRemoveSource(void *rl, void *s, void *mode);
void CFRunLoopWakeUp(void *rl);
void CFRelease(id o);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void CFPreferencesSetValue(id key, id value, id app, id user, id host);
unsigned char CFPreferencesSynchronize(id app, id user, id host);
double pow(double x, double y);
int IOHIDCheckAccess(u32 type);
IOReturn IOHIDGetParameter(u32 handle, id key, u64 max, void *bytes, u64 *size);
IOReturn IOHIDSetParameter(u32 handle, id key, const void *bytes, u64 size);
IOReturn IOHIDGetModifierLockState(u32 handle, i32 sel, u8 *state);
IOReturn IOHIDSetModifierLockState(u32 handle, i32 sel, u8 state);
typedef struct { double x, y; } iok_pt_t;
i32 CGWarpMouseCursorPosition(iok_pt_t p);
int snprintf(char *b, size_t n, const char *fmt, ...);

enum { TID_ELEMENT = 0x2C0, TID_DEVICE = 0x2C1, TID_VALUE = 0x2C2, TID_QUEUE = 0x2C3, TID_TRANSACTION = 0x2C4,
       TID_USERDEVICE = 0x2C5, TID_MANAGER = 0x48494D };
/* IOHIDElementType */
enum { ET_INPUT_MISC = 1, ET_INPUT_BUTTON = 2, ET_INPUT_AXIS = 3, ET_INPUT_SCANCODES = 4, ET_INPUT_NULL = 5,
       ET_OUTPUT = 129, ET_FEATURE = 257, ET_COLLECTION = 513 };

typedef void (*hid_dev_cb)(void *ctx, IOReturn r, void *sender, id device);

/* ================================================================ classes */
static cx_class_t Mgr_c, Mgr_m, Dev_c, Dev_m, Elem_c, Elem_m, Val_c, Val_m, Q_c, Q_m, Tr_c, Tr_m;
static volatile int g_ready;

typedef struct {
    id matching;              /* NSArray de dicionários; 0 = todos os dispositivos */
    int match_set;            /* SetDeviceMatching foi chamado (com 0 = todos) */
    id input_matching;
    id props;
    id devices;               /* NSMutableArray de __IOHIDDevice já casados (o mesmo objeto a cada cópia) */
    hid_dev_cb match_cb, removal_cb;
    void *match_ctx, *removal_ctx;
    void *value_cb, *value_ctx, *report_cb, *report_ctx, *report_ts_cb, *report_ts_ctx;
    void *runloop, *mode, *queue, *source, *cancel;
    int opened, activated, delivered, cancelled;
} mgr_t;
typedef struct {
    int node;
    id elements;              /* todos os elementos, na ordem do descritor (lazy) */
    id props;                 /* propriedades gravadas pelo app */
    int opened;
    void *value_cb, *value_ctx, *report_cb, *report_ctx, *removal_cb, *removal_ctx;
    id input_matching;
    void *runloop, *mode, *queue, *cancel;
} dev_t_;
typedef struct {
    id device;                /* fraco */
    id parent;                /* fraco */
    id children, attached, props, name;
    u32 type, page, usage, collection, cookie, report_id, report_size, report_count, unit, unit_exp;
    i64 lmin, lmax, pmin, pmax;
    u32 flags;                /* bits do item principal (Input/Output/Feature) */
    u32 usage_min, usage_max;
    int is_array;
    int duplicate_index;
} elem_t;
typedef struct { id element; u64 ts; i64 iv; u8 *bytes; long len; int owns; u8 inline_b[8]; } val_t;
typedef struct {
    id device, elements;
    long depth;
    int started;
    void *cb, *ctx, *runloop, *mode, *queue, *cancel;
} q_t;
typedef struct { id device, elements, values, defaults; int direction; void *runloop, *mode; } tr_t;

static void *ivars(id o) { return (u8 *)o + sizeof(void *); }
static int is_kind(id o, cx_class_t *k) { return o && g_ready && object_getClass(o) == k; }
#define MGR(o) (is_kind((id)(o), &Mgr_c) ? (mgr_t *)ivars((id)(o)) : (mgr_t *)0)
#define DEV(o) (is_kind((id)(o), &Dev_c) ? (dev_t_ *)ivars((id)(o)) : (dev_t_ *)0)
#define ELEM(o) (is_kind((id)(o), &Elem_c) ? (elem_t *)ivars((id)(o)) : (elem_t *)0)
#define VAL(o) (is_kind((id)(o), &Val_c) ? (val_t *)ivars((id)(o)) : (val_t *)0)
#define QUE(o) (is_kind((id)(o), &Q_c) ? (q_t *)ivars((id)(o)) : (q_t *)0)
#define TRA(o) (is_kind((id)(o), &Tr_c) ? (tr_t *)ivars((id)(o)) : (tr_t *)0)

static void rel(id o) { if (o) objc_release(o); }
static void super_dealloc(id self, SEL c) {
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}
static void mgr_dealloc(id self, SEL c) {
    mgr_t *m = ivars(self);
    rel(m->matching); rel(m->input_matching); rel(m->props); rel(m->devices);
    if (m->source) CFRelease((id)m->source);
    if (m->cancel) _Block_release(m->cancel);
    super_dealloc(self, c);
}
static void dev_dealloc(id self, SEL c) {
    dev_t_ *d = ivars(self);
    rel(d->elements); rel(d->props); rel(d->input_matching);
    if (d->cancel) _Block_release(d->cancel);
    super_dealloc(self, c);
}
static void elem_dealloc(id self, SEL c) {
    elem_t *e = ivars(self);
    rel(e->children); rel(e->attached); rel(e->props); rel(e->name);
    super_dealloc(self, c);
}
static void val_dealloc(id self, SEL c) {
    val_t *v = ivars(self);
    rel(v->element);
    if (v->owns && v->bytes && v->bytes != v->inline_b) free(v->bytes);
    super_dealloc(self, c);
}
static void q_dealloc(id self, SEL c) { q_t *q = ivars(self); rel(q->device); rel(q->elements); if (q->cancel) _Block_release(q->cancel); super_dealloc(self, c); }
static void tr_dealloc(id self, SEL c) { tr_t *t = ivars(self); rel(t->device); rel(t->elements); rel(t->values); rel(t->defaults); super_dealloc(self, c); }
static u64 tid_mgr(id s, SEL c) { (void)s; (void)c; return TID_MANAGER; }
static u64 tid_dev(id s, SEL c) { (void)s; (void)c; return TID_DEVICE; }
static u64 tid_elem(id s, SEL c) { (void)s; (void)c; return TID_ELEMENT; }
static u64 tid_val(id s, SEL c) { (void)s; (void)c; return TID_VALUE; }
static u64 tid_q(id s, SEL c) { (void)s; (void)c; return TID_QUEUE; }
static u64 tid_tr(id s, SEL c) { (void)s; (void)c; return TID_TRANSACTION; }

static void hid_init(void) {
    if (g_ready) return;
    static volatile int busy;
    if (__sync_lock_test_and_set(&busy, 1)) { while (!g_ready) { } return; }
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) { __sync_lock_release(&busy); return; }
    cx_define_class(&Mgr_c, &Mgr_m, "__IOHIDManager", ns, (u32)sizeof(mgr_t));
    cx_add_method(&Mgr_c, "dealloc", (void *)mgr_dealloc);
    cx_add_method(&Mgr_c, "_cfTypeID", (void *)tid_mgr);
    cx_define_class(&Dev_c, &Dev_m, "__IOHIDDevice", ns, (u32)sizeof(dev_t_));
    cx_add_method(&Dev_c, "dealloc", (void *)dev_dealloc);
    cx_add_method(&Dev_c, "_cfTypeID", (void *)tid_dev);
    cx_define_class(&Elem_c, &Elem_m, "__IOHIDElement", ns, (u32)sizeof(elem_t));
    cx_add_method(&Elem_c, "dealloc", (void *)elem_dealloc);
    cx_add_method(&Elem_c, "_cfTypeID", (void *)tid_elem);
    cx_define_class(&Val_c, &Val_m, "__IOHIDValue", ns, (u32)sizeof(val_t));
    cx_add_method(&Val_c, "dealloc", (void *)val_dealloc);
    cx_add_method(&Val_c, "_cfTypeID", (void *)tid_val);
    cx_define_class(&Q_c, &Q_m, "__IOHIDQueue", ns, (u32)sizeof(q_t));
    cx_add_method(&Q_c, "dealloc", (void *)q_dealloc);
    cx_add_method(&Q_c, "_cfTypeID", (void *)tid_q);
    cx_define_class(&Tr_c, &Tr_m, "__IOHIDTransaction", ns, (u32)sizeof(tr_t));
    cx_add_method(&Tr_c, "dealloc", (void *)tr_dealloc);
    cx_add_method(&Tr_c, "_cfTypeID", (void *)tid_tr);
    __sync_synchronize();
    g_ready = 1;
}

u64 IOHIDManagerGetTypeID(void) { return TID_MANAGER; }
u64 IOHIDDeviceGetTypeID(void) { return TID_DEVICE; }
u64 IOHIDElementGetTypeID(void) { return TID_ELEMENT; }
u64 IOHIDValueGetTypeID(void) { return TID_VALUE; }
u64 IOHIDQueueGetTypeID(void) { return TID_QUEUE; }
u64 IOHIDTransactionGetTypeID(void) { return TID_TRANSACTION; }
u64 IOHIDUserDeviceGetTypeID(void) { return TID_USERDEVICE; }

/* blocos de cancelamento: invocados uma vez na fila do objeto */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *); } blk_t;
static void call_block(void *b) { if (b) ((blk_t *)b)->invoke(b); }
static void run_cancel(void *queue, void *blk) { if (blk && queue) dispatch_async_f(queue, blk, call_block); }

static id dget(id d, const char *k) { return d && k ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static void dset(id d, const char *k, id v) { if (d && k && v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static long arr_count(id a) { return a ? (long)MSG0(u64, a, "count") : 0; }
static id arr_at(id a, long i) { return MSG(id, a, "objectAtIndex:", (u64)i); }
static int is_dict(id o) { return o && CFGetTypeID(o) == 18; }
static int is_array(id o) { return o && CFGetTypeID(o) == 19; }

/* ================================================================ elementos a partir do descritor */
typedef struct { u32 page; i64 lmin, lmax, pmin, pmax; u32 unit, unit_exp, rsize, rid, rcount; } gstate_t;
static i64 item_signed(const u8 *p, int n) {
    if (n == 1) return (i8)p[0];
    if (n == 2) return (i16)(p[0] | p[1] << 8);
    if (n == 4) return (i32)((u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24);
    return 0;
}
static u32 item_unsigned(const u8 *p, int n) {
    if (n == 1) return p[0];
    if (n == 2) return (u32)(p[0] | p[1] << 8);
    if (n == 4) return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
    return 0;
}
static id elem_new(id device, id parent, u32 *cookie) {
    id o = cx_alloc_instance(&Elem_c);
    if (!o) return 0;
    elem_t *e = ivars(o);
    e->device = device;
    e->parent = parent;
    e->children = cx_arr_new(0);
    e->cookie = (*cookie)++;
    if (parent) cx_arr_add(ELEM(parent)->children, o);
    return o;
}
static int is_axis(u32 page, u32 usage) { return page == 1 && ((usage >= 0x30 && usage <= 0x38) || usage == 0x39); }
static void add_main(id dev, id all, id parent, u32 *cookie, int kind, u32 flags, const gstate_t *g,
                     const u32 *usages, int nus, u32 umin, u32 umax, int has_range) {
    if ((flags & 1) && !nus && !has_range) return;      /* constante sem uso: enchimento */
    int is_array = !(flags & 2);
    u32 count = g->rcount ? g->rcount : 1;
    for (u32 i = 0; i < count; i++) {
        id o = elem_new(dev, parent, cookie);
        if (!o) return;
        elem_t *e = ivars(o);
        u32 u = 0, pg = g->page;
        if (is_array) u = 0xFFFFFFFFu;
        else if (nus) u = usages[i < (u32)nus ? i : (u32)nus - 1];
        else if (has_range) u = umin + i <= umax ? umin + i : umax;
        if (u > 0xFFFF && u != 0xFFFFFFFFu) { pg = u >> 16; u &= 0xFFFF; }   /* uso estendido (página nos 16 de cima) */
        e->page = pg;
        e->usage = u;
        e->usage_min = has_range ? umin : u;
        e->usage_max = has_range ? umax : u;
        e->is_array = is_array;
        e->flags = flags;
        e->lmin = g->lmin; e->lmax = g->lmax;
        e->pmin = g->pmin || g->pmax ? g->pmin : g->lmin;
        e->pmax = g->pmin || g->pmax ? g->pmax : g->lmax;
        e->unit = g->unit; e->unit_exp = g->unit_exp;
        e->report_id = g->rid;
        e->report_size = g->rsize;
        e->report_count = is_array ? count : 1;
        e->duplicate_index = (int)i;
        if (kind == 0x90) e->type = ET_OUTPUT;
        else if (kind == 0xB0) e->type = ET_FEATURE;
        else if (flags & 1) e->type = ET_INPUT_NULL;
        else if (pg == 9 || (!is_array && g->rsize == 1)) e->type = ET_INPUT_BUTTON;
        else if (pg == 7 && is_array) e->type = ET_INPUT_SCANCODES;
        else if (is_axis(pg, u)) e->type = ET_INPUT_AXIS;
        else e->type = ET_INPUT_MISC;
        cx_arr_add(all, o);
        objc_release(o);
        if (is_array) break;                         /* um elemento de array cobre o report count inteiro */
    }
}
/* parser de descritor de relatório (HID 1.11, 6.2.2): globais com Push/Pop, locais e itens principais */
static id parse_descriptor(id dev, const u8 *p, long n) {
    id all = cx_arr_new(0);
    gstate_t g, stack[8];
    int sp = 0;
    u32 usages[64]; int nus = 0;
    u32 umin = 0, umax = 0; int has_range = 0;
    id parents[16]; int depth = 0;
    u32 cookie = 1;
    memset(&g, 0, sizeof g);
    for (long i = 0; i < n;) {
        u8 b = p[i];
        if (b == 0xFE) {                              /* item longo: pula */
            if (i + 2 >= n) break;
            i += 3 + p[i + 1];
            continue;
        }
        int sz = b & 3;
        if (sz == 3) sz = 4;
        if (i + 1 + sz > n) break;
        const u8 *d = p + i + 1;
        u8 tag = b & 0xFC;
        u32 uv = item_unsigned(d, sz);
        i64 sv = item_signed(d, sz);
        switch (tag) {
        case 0x04: g.page = uv; break;
        case 0x14: g.lmin = sv; break;
        case 0x24: g.lmax = sz && g.lmin >= 0 && sv < 0 ? (i64)uv : sv; break;
        case 0x34: g.pmin = sv; break;
        case 0x44: g.pmax = sz && g.pmin >= 0 && sv < 0 ? (i64)uv : sv; break;
        case 0x54: g.unit_exp = uv & 0xF; break;
        case 0x64: g.unit = uv; break;
        case 0x74: g.rsize = uv; break;
        case 0x84: g.rid = uv; break;
        case 0x94: g.rcount = uv; break;
        case 0xA4: if (sp < 8) stack[sp++] = g; break;
        case 0xB4: if (sp > 0) g = stack[--sp]; break;
        case 0x08: if (nus < 64) usages[nus++] = sz == 4 ? uv : (g.page << 16 | uv) & 0xFFFFFFFFu; break;
        case 0x18: umin = sz == 4 ? uv : (g.page << 16 | uv); has_range = 1; break;
        case 0x28: umax = sz == 4 ? uv : (g.page << 16 | uv); has_range = 1; break;
        case 0xA0: {                                  /* Collection */
            id o = elem_new(dev, depth ? parents[depth - 1] : 0, &cookie);
            if (o) {
                elem_t *e = ivars(o);
                u32 u = nus ? usages[0] : 0;
                e->type = ET_COLLECTION;
                e->collection = uv;
                e->page = u >> 16;
                e->usage = u & 0xFFFF;
                e->usage_min = e->usage_max = e->usage;
                cx_arr_add(all, o);
                objc_release(o);
                if (depth < 16) parents[depth++] = o;
            }
            break;
        }
        case 0xC0: if (depth > 0) depth--; break;     /* End Collection */
        case 0x80: case 0x90: case 0xB0: {
            /* os usos guardam a página nos 16 bits de cima; add_main separa */
            u32 us[64];
            for (int k = 0; k < nus; k++) us[k] = usages[k];
            gstate_t gg = g;
            if (has_range) gg.page = umin >> 16 ? umin >> 16 : g.page;
            add_main(dev, all, depth ? parents[depth - 1] : 0, &cookie, tag, uv, &gg, us, nus,
                     has_range ? (umin & 0xFFFF) | (gg.page << 16) : 0, has_range ? (umax & 0xFFFF) | (gg.page << 16) : 0, has_range);
            break;
        }
        default: break;
        }
        if (tag == 0x80 || tag == 0x90 || tag == 0xB0 || tag == 0xA0 || tag == 0xC0) { nus = 0; has_range = 0; umin = umax = 0; }
        i += 1 + sz;
    }
    /* add_main recebeu usos com a página em cima: normaliza os limites do intervalo */
    for (long k = 0; k < arr_count(all); k++) {
        elem_t *e = ELEM(arr_at(all, k));
        if (e->usage_min > 0xFFFF) e->usage_min &= 0xFFFF;
        if (e->usage_max > 0xFFFF) e->usage_max &= 0xFFFF;
    }
    return all;
}
static id dev_elements(id dev) {
    dev_t_ *d = DEV(dev);
    if (!d) return 0;
    if (!d->elements) {
        id desc = dget(iok_node_props(d->node), "ReportDescriptor");
        const u8 *b = desc ? MSG0(const u8 *, desc, "bytes") : 0;
        long n = desc ? (long)MSG0(u64, desc, "length") : 0;
        d->elements = b ? parse_descriptor(dev, b, n) : cx_arr_new(0);
    }
    return d->elements;
}

/* propriedades de um elemento como o dicionário do IOKit (kIOHIDElement*Key) */
static id elem_prop(id el, const char *k) {
    elem_t *e = ELEM(el);
    if (!e || !k) return 0;
    id own = dget(e->props, k);
    if (own) return own;
    if (!strcmp(k, "ElementCookie")) return iok_num(e->cookie);
    if (!strcmp(k, "Type")) return iok_num(e->type);
    if (!strcmp(k, "Usage")) return iok_num(e->usage);
    if (!strcmp(k, "UsagePage")) return iok_num(e->page);
    if (!strcmp(k, "UsageMin")) return iok_num(e->usage_min);
    if (!strcmp(k, "UsageMax")) return iok_num(e->usage_max);
    if (!strcmp(k, "Min")) return iok_num(e->lmin);
    if (!strcmp(k, "Max")) return iok_num(e->lmax);
    if (!strcmp(k, "ScaledMin")) return iok_num(e->pmin);
    if (!strcmp(k, "ScaledMax")) return iok_num(e->pmax);
    if (!strcmp(k, "Size")) return iok_num((i64)e->report_size * e->report_count);
    if (!strcmp(k, "ReportSize")) return iok_num(e->report_size);
    if (!strcmp(k, "ReportCount")) return iok_num(e->report_count);
    if (!strcmp(k, "ReportID")) return iok_num(e->report_id);
    if (!strcmp(k, "IsArray")) return iok_bool(e->is_array);
    if (!strcmp(k, "IsRelative")) return iok_bool((e->flags & 4) != 0);
    if (!strcmp(k, "IsWrapping")) return iok_bool((e->flags & 8) != 0);
    if (!strcmp(k, "IsNonLinear")) return iok_bool((e->flags & 16) != 0);
    if (!strcmp(k, "HasPreferredState")) return iok_bool((e->flags & 32) == 0);
    if (!strcmp(k, "HasNullState")) return iok_bool((e->flags & 64) != 0);
    if (!strcmp(k, "Unit")) return iok_num(e->unit);
    if (!strcmp(k, "UnitExponent")) return iok_num(e->unit_exp);
    if (!strcmp(k, "CollectionType")) return e->type == ET_COLLECTION ? iok_num(e->collection) : 0;
    if (!strcmp(k, "Name")) return e->name;
    if (!strcmp(k, "DuplicateIndex")) return iok_num(e->duplicate_index);
    return 0;
}
static int elem_matches(id el, id m) {
    if (!m) return 1;
    if (!is_dict(m)) return 0;
    elem_t *e = ELEM(el);
    id keys = MSG0(id, m, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        const char *ks = cx_cstr(k);
        id want = MSG(id, m, "objectForKey:", k);
        int ok;
        i64 w = iok_int_of(want, &ok);
        if (ks && !strcmp(ks, "UsageMin") && ok) { if ((i64)e->usage < w) return 0; continue; }
        if (ks && !strcmp(ks, "UsageMax") && ok) { if ((i64)e->usage > w) return 0; continue; }
        if (!iok_value_equal(elem_prop(el, ks), want)) return 0;
    }
    return 1;
}

/* ================================================================ IOHIDElement */
u32 IOHIDElementGetCookie(id el) { elem_t *e = ELEM(el); return e ? e->cookie : 0; }
int IOHIDElementGetType(id el) { elem_t *e = ELEM(el); return e ? (int)e->type : 0; }
u32 IOHIDElementGetCollectionType(id el) { elem_t *e = ELEM(el); return e && e->type == ET_COLLECTION ? e->collection : 0; }
u32 IOHIDElementGetUsagePage(id el) { elem_t *e = ELEM(el); return e ? e->page : 0; }
u32 IOHIDElementGetUsage(id el) { elem_t *e = ELEM(el); return e ? e->usage : 0; }
u8 IOHIDElementIsVirtual(id el) { (void)el; return 0; }          /* todos vêm do descritor */
u8 IOHIDElementIsRelative(id el) { elem_t *e = ELEM(el); return e && (e->flags & 4); }
u8 IOHIDElementIsWrapping(id el) { elem_t *e = ELEM(el); return e && (e->flags & 8); }
u8 IOHIDElementIsArray(id el) { elem_t *e = ELEM(el); return e && e->is_array; }
u8 IOHIDElementIsNonLinear(id el) { elem_t *e = ELEM(el); return e && (e->flags & 16); }
u8 IOHIDElementHasPreferredState(id el) { elem_t *e = ELEM(el); return e && !(e->flags & 32); }
u8 IOHIDElementHasNullState(id el) { elem_t *e = ELEM(el); return e && (e->flags & 64); }
id IOHIDElementGetName(id el) { elem_t *e = ELEM(el); return e ? e->name : 0; }
u32 IOHIDElementGetReportID(id el) { elem_t *e = ELEM(el); return e ? e->report_id : 0; }
u32 IOHIDElementGetReportSize(id el) { elem_t *e = ELEM(el); return e ? e->report_size : 0; }
u32 IOHIDElementGetReportCount(id el) { elem_t *e = ELEM(el); return e ? e->report_count : 0; }
u32 IOHIDElementGetUnit(id el) { elem_t *e = ELEM(el); return e ? e->unit : 0; }
u32 IOHIDElementGetUnitExponent(id el) { elem_t *e = ELEM(el); return e ? e->unit_exp : 0; }
long IOHIDElementGetLogicalMin(id el) { elem_t *e = ELEM(el); return e ? (long)e->lmin : 0; }
long IOHIDElementGetLogicalMax(id el) { elem_t *e = ELEM(el); return e ? (long)e->lmax : 0; }
long IOHIDElementGetPhysicalMin(id el) { elem_t *e = ELEM(el); return e ? (long)e->pmin : 0; }
long IOHIDElementGetPhysicalMax(id el) { elem_t *e = ELEM(el); return e ? (long)e->pmax : 0; }
u32 IOHIDElementGetDuplicateIndex(id el) { elem_t *e = ELEM(el); return e ? (u32)e->duplicate_index : 0; }
id IOHIDElementGetDevice(id el) { elem_t *e = ELEM(el); return e ? e->device : 0; }
id IOHIDElementGetParent(id el) { elem_t *e = ELEM(el); return e ? e->parent : 0; }
id IOHIDElementGetChildren(id el) { elem_t *e = ELEM(el); return e && arr_count(e->children) ? e->children : 0; }
void IOHIDElementAttach(id el, id other) {
    elem_t *e = ELEM(el);
    if (!e || !ELEM(other) || el == other) return;
    if (!e->attached) e->attached = cx_arr_new(0);
    if (!MSG(BOOL, e->attached, "containsObject:", other)) cx_arr_add(e->attached, other);
}
void IOHIDElementDetach(id el, id other) {
    elem_t *e = ELEM(el);
    if (e && e->attached && other) MSG(void, e->attached, "removeObject:", other);
}
id IOHIDElementCopyAttached(id el) {
    elem_t *e = ELEM(el);
    return e && arr_count(e->attached) ? MSG0(id, e->attached, "copy") : 0;
}
id IOHIDElementGetProperty(id el, id key) { return ELEM(el) && key ? elem_prop(el, cx_cstr(key)) : 0; }
u8 IOHIDElementSetProperty(id el, id key, id value) {
    elem_t *e = ELEM(el);
    if (!e || !key) return 0;
    if (!e->props) e->props = iok_dict();
    if (value) MSG(void, e->props, "setObject:forKey:", value, key);
    else MSG(void, e->props, "removeObjectForKey:", key);
    return 1;
}
/* elemento avulso a partir do dicionário (as mesmas chaves kIOHIDElement*Key de IOHIDElementGetProperty) */
id IOHIDElementCreateWithDictionary(void *alloc, id dict) {
    (void)alloc;
    hid_init();
    if (!g_ready || !is_dict(dict)) return 0;
    id o = cx_alloc_instance(&Elem_c);
    if (!o) return 0;
    elem_t *e = ivars(o);
    int ok;
#define GETN(key, field) do { i64 v_ = iok_int_of(dget(dict, key), &ok); if (ok) e->field = v_; } while (0)
    GETN("ElementCookie", cookie); GETN("Type", type); GETN("Usage", usage); GETN("UsagePage", page);
    GETN("Min", lmin); GETN("Max", lmax); GETN("ScaledMin", pmin); GETN("ScaledMax", pmax);
    GETN("ReportSize", report_size); GETN("ReportCount", report_count); GETN("ReportID", report_id);
    GETN("Unit", unit); GETN("UnitExponent", unit_exp); GETN("CollectionType", collection);
#undef GETN
    if (!e->report_count) e->report_count = 1;
    if (iok_int_of(dget(dict, "IsArray"), &ok) && ok) e->is_array = 1;
    if (iok_int_of(dget(dict, "IsRelative"), &ok) && ok) e->flags |= 4;
    if (iok_int_of(dget(dict, "IsWrapping"), &ok) && ok) e->flags |= 8;
    if (iok_int_of(dget(dict, "IsNonLinear"), &ok) && ok) e->flags |= 16;
    if (iok_int_of(dget(dict, "HasNullState"), &ok) && ok) e->flags |= 64;
    if (!e->is_array) e->flags |= 2;
    e->usage_min = e->usage_max = e->usage;
    id nm = dget(dict, "Name");
    if (nm) e->name = objc_retain(nm);
    e->children = cx_arr_new(0);
    return o;
}

/* ================================================================ IOHIDValue */
static id val_new(id el, u64 ts) {
    hid_init();
    if (!g_ready) return 0;
    id o = cx_alloc_instance(&Val_c);
    if (!o) return 0;
    val_t *v = ivars(o);
    v->element = el ? objc_retain(el) : 0;
    v->ts = ts;
    return o;
}
static long elem_bytes(id el) {
    elem_t *e = ELEM(el);
    u64 bits = e ? (u64)e->report_size * (e->is_array ? 1 : e->report_count) : 32;
    long n = (long)((bits + 7) / 8);
    return n ? n : 1;
}
id IOHIDValueCreateWithIntegerValue(void *alloc, id el, u64 ts, long value) {
    (void)alloc;
    id o = val_new(el, ts);
    if (!o) return 0;
    val_t *v = ivars(o);
    v->iv = value;
    v->len = elem_bytes(el);
    if (v->len > 8) v->len = 8;
    for (long i = 0; i < v->len; i++) v->inline_b[i] = (u8)((u64)value >> (8 * i));
    v->bytes = v->inline_b;
    return o;
}
static i64 decode_int(id el, const u8 *b, long len) {
    elem_t *e = ELEM(el);
    u64 x = 0;
    int bits = e && e->report_size ? (int)e->report_size : (int)(len * 8);
    if (bits > 64) bits = 64;
    for (long i = 0; i < len && i < 8; i++) x |= (u64)b[i] << (8 * i);
    if (bits < 64) x &= (1ULL << bits) - 1;
    if (e && e->lmin < 0 && bits < 64 && (x >> (bits - 1)) & 1) x |= ~((1ULL << bits) - 1);   /* sinal */
    return (i64)x;
}
id IOHIDValueCreateWithBytes(void *alloc, id el, u64 ts, const u8 *bytes, long len) {
    (void)alloc;
    if (!bytes || len <= 0) return 0;
    id o = val_new(el, ts);
    if (!o) return 0;
    val_t *v = ivars(o);
    v->bytes = len <= 8 ? v->inline_b : malloc((size_t)len);
    if (!v->bytes) { objc_release(o); return 0; }
    memcpy(v->bytes, bytes, (size_t)len);
    v->len = len;
    v->owns = 1;
    v->iv = decode_int(el, bytes, len);
    return o;
}
id IOHIDValueCreateWithBytesNoCopy(void *alloc, id el, u64 ts, const u8 *bytes, long len) {
    (void)alloc;
    if (!bytes || len <= 0) return 0;
    id o = val_new(el, ts);
    if (!o) return 0;
    val_t *v = ivars(o);
    v->bytes = (u8 *)bytes;          /* o dono do buffer é o chamador, que o mantém vivo enquanto o valor existir */
    v->len = len;
    v->iv = decode_int(el, bytes, len);
    return o;
}
id IOHIDValueGetElement(id val) { val_t *v = VAL(val); return v ? v->element : 0; }
u64 IOHIDValueGetTimeStamp(id val) { val_t *v = VAL(val); return v ? v->ts : 0; }
long IOHIDValueGetLength(id val) { val_t *v = VAL(val); return v ? v->len : 0; }
const u8 *IOHIDValueGetBytePtr(id val) { val_t *v = VAL(val); return v ? v->bytes : 0; }
long IOHIDValueGetIntegerValue(id val) { val_t *v = VAL(val); return v ? (long)v->iv : 0; }
/* kIOHIDValueScaleTypeCalibrated (0): a faixa de calibração do elemento (CalibrationMin/Max, com saturação e
 * zona morta) ou, sem calibração, -1..1; Physical (1): faixa física; Exponent (2): valor × 10^expoente */
double IOHIDValueGetScaledValue(id val, u32 type) {
    val_t *v = VAL(val);
    if (!v) return 0;
    elem_t *e = ELEM(v->element);
    double x = (double)v->iv;
    if (!e) return x;
    if (type == 2) {
        int ex = (int)(e->unit_exp & 0xF);
        if (ex > 7) ex -= 16;
        return x * pow(10.0, ex);
    }
    double lmin = (double)e->lmin, lmax = (double)e->lmax;
    if (type == 1) {
        if (lmax == lmin) return (double)e->pmin;
        return (double)e->pmin + (x - lmin) * ((double)e->pmax - (double)e->pmin) / (lmax - lmin);
    }
    int ok1, ok2, ok3, ok4, ok5, ok6;
    double cmin = (double)iok_int_of(dget(e->props, "CalibrationMin"), &ok1);
    double cmax = (double)iok_int_of(dget(e->props, "CalibrationMax"), &ok2);
    double smin = (double)iok_int_of(dget(e->props, "CalibrationSaturationMin"), &ok3);
    double smax = (double)iok_int_of(dget(e->props, "CalibrationSaturationMax"), &ok4);
    double dmin = (double)iok_int_of(dget(e->props, "CalibrationDeadZoneMin"), &ok5);
    double dmax = (double)iok_int_of(dget(e->props, "CalibrationDeadZoneMax"), &ok6);
    if (!ok1 || !ok2) { cmin = -1; cmax = 1; }
    if (ok3 && ok4 && smax > smin) { lmin = smin; lmax = smax; }
    if (x < lmin) x = lmin;
    if (x > lmax) x = lmax;
    if (ok5 && ok6 && x >= dmin && x <= dmax) return (cmin + cmax) / 2;
    if (lmax == lmin) return cmin;
    return cmin + (x - lmin) * (cmax - cmin) / (lmax - lmin);
}

/* ================================================================ IOHIDDevice */
static id dev_new(int node) {
    hid_init();
    if (!g_ready || node < 0 || !iok_node_conforms(node, "IOHIDDevice")) return 0;
    id o = cx_alloc_instance(&Dev_c);
    if (o) ((dev_t_ *)ivars(o))->node = node;
    return o;
}
id IOHIDDeviceCreate(void *alloc, io_object_t service) { (void)alloc; return dev_new(iok_node_of(service)); }
io_object_t IOHIDDeviceGetService(id dev) { dev_t_ *d = DEV(dev); return d ? iok_node_handle(d->node) : 0; }
u64 IOHIDDeviceGetRegistryEntryID(id dev) { dev_t_ *d = DEV(dev); return d ? iok_node_id(d->node) : 0; }
id IOHIDDeviceGetProperty(id dev, id key) {
    dev_t_ *d = DEV(dev);
    if (!d || !key) return 0;
    id v = d->props ? MSG(id, d->props, "objectForKey:", key) : 0;
    return v ? v : MSG(id, iok_node_props(d->node), "objectForKey:", key);
}
u8 IOHIDDeviceSetProperty(id dev, id key, id value) {
    dev_t_ *d = DEV(dev);
    if (!d || !key) return 0;
    if (!d->props) d->props = iok_dict();
    if (value) MSG(void, d->props, "setObject:forKey:", value, key);
    else MSG(void, d->props, "removeObjectForKey:", key);
    return 1;
}
static int pairs_conform(int node, int has_page, i64 page, int has_usage, i64 usage) {
    id pairs = dget(iok_node_props(node), "DeviceUsagePairs");
    for (long i = 0; i < arr_count(pairs); i++) {
        id p = arr_at(pairs, i);
        int o1, o2;
        i64 pg = iok_int_of(dget(p, "DeviceUsagePage"), &o1), us = iok_int_of(dget(p, "DeviceUsage"), &o2);
        if ((!has_page || (o1 && pg == page)) && (!has_usage || (o2 && us == usage))) return 1;
    }
    return 0;
}
u8 IOHIDDeviceConformsTo(id dev, u32 page, u32 usage) { dev_t_ *d = DEV(dev); return d && pairs_conform(d->node, 1, page, 1, usage); }
id IOHIDDeviceCopyDescription(id dev) {
    dev_t_ *d = DEV(dev);
    if (!d) return 0;
    char buf[160];
    id prod = dget(iok_node_props(d->node), "Product");
    snprintf(buf, sizeof buf, "<IOHIDDevice %p [%p] 'ID' : %llu 'Product' : %s>", (void *)dev, (void *)0,
             (unsigned long long)iok_node_id(d->node), prod ? cx_cstr(prod) : "");
    return iok_str(buf);
}
/* sem a permissão de monitorar a entrada, como no macOS (ver o comentário do topo) */
static IOReturn open_result(u32 options) {
    if (options & 1) return kIOReturnExclusiveAccess;       /* kIOHIDOptionsTypeSeizeDevice: o window server é o dono */
    return IOHIDCheckAccess(1 /* kIOHIDRequestTypeListenEvent */) == 0 ? kIOReturnUnsupported : kIOReturnNotPermitted;
}
IOReturn IOHIDDeviceOpen(id dev, u32 options) { return DEV(dev) ? open_result(options) : kIOReturnBadArgument; }
IOReturn IOHIDDeviceClose(id dev, u32 options) {
    (void)options;
    dev_t_ *d = DEV(dev);
    if (!d) return kIOReturnBadArgument;
    if (!d->opened) return kIOReturnNotOpen;
    d->opened = 0;
    return kIOReturnSuccess;
}
void IOHIDDeviceScheduleWithRunLoop(id dev, void *rl, id mode) { dev_t_ *d = DEV(dev); if (d) { d->runloop = rl; d->mode = mode; } }
void IOHIDDeviceUnscheduleFromRunLoop(id dev, void *rl, id mode) { dev_t_ *d = DEV(dev); (void)mode; if (d && d->runloop == rl) d->runloop = d->mode = 0; }
void IOHIDDeviceSetDispatchQueue(id dev, void *q) { dev_t_ *d = DEV(dev); if (d) d->queue = q; }
void IOHIDDeviceSetCancelHandler(id dev, void *h) { dev_t_ *d = DEV(dev); if (d && h) { if (d->cancel) _Block_release(d->cancel); d->cancel = _Block_copy(h); } }
void IOHIDDeviceActivate(id dev) { (void)dev; }
void IOHIDDeviceCancel(id dev) { dev_t_ *d = DEV(dev); if (d && d->cancel) { void *b = d->cancel; d->cancel = 0; run_cancel(d->queue, b); } }
void IOHIDDeviceRegisterRemovalCallback(id dev, void *cb, void *ctx) { dev_t_ *d = DEV(dev); if (d) { d->removal_cb = cb; d->removal_ctx = ctx; } }
void IOHIDDeviceRegisterInputValueCallback(id dev, void *cb, void *ctx) { dev_t_ *d = DEV(dev); if (d) { d->value_cb = cb; d->value_ctx = ctx; } }
void IOHIDDeviceRegisterInputReportCallback(id dev, u8 *report, long len, void *cb, void *ctx) {
    (void)report; (void)len;
    dev_t_ *d = DEV(dev);
    if (d) { d->report_cb = cb; d->report_ctx = ctx; }
}
void IOHIDDeviceRegisterInputReportWithTimeStampCallback(id dev, u8 *report, long len, void *cb, void *ctx) {
    IOHIDDeviceRegisterInputReportCallback(dev, report, len, cb, ctx);
}
void IOHIDDeviceSetInputValueMatching(id dev, id matching) {
    dev_t_ *d = DEV(dev);
    if (!d) return;
    rel(d->input_matching);
    d->input_matching = 0;
    if (matching) { d->input_matching = cx_arr_new(0); cx_arr_add(d->input_matching, matching); }
}
void IOHIDDeviceSetInputValueMatchingMultiple(id dev, id multiple) {
    dev_t_ *d = DEV(dev);
    if (!d) return;
    rel(d->input_matching);
    d->input_matching = multiple ? MSG0(id, multiple, "mutableCopy") : 0;
}
id IOHIDDeviceCopyMatchingElements(id dev, id matching, u32 options) {
    (void)options;
    id all = dev_elements(dev);
    if (!all) return 0;
    id out = cx_arr_new(0);
    for (long i = 0; i < arr_count(all); i++) {
        id el = arr_at(all, i);
        if (elem_matches(el, matching)) cx_arr_add(out, el);
    }
    if (!arr_count(out)) { objc_release(out); return 0; }
    return out;
}
/* E/S de relatórios e valores: o dispositivo nunca abre (ver o topo) */
static IOReturn io_result(id dev) { dev_t_ *d = DEV(dev); return !d ? kIOReturnBadArgument : !d->opened ? kIOReturnNotOpen : kIOReturnUnsupported; }
IOReturn IOHIDDeviceGetValue(id dev, id el, id *value) { if (value) *value = 0; return ELEM(el) ? io_result(dev) : kIOReturnBadArgument; }
IOReturn IOHIDDeviceGetValueWithOptions(id dev, id el, id *value, u32 options) { (void)options; return IOHIDDeviceGetValue(dev, el, value); }
IOReturn IOHIDDeviceGetValueWithCallback(id dev, id el, id *value, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceGetValue(dev, el, value);
}
IOReturn IOHIDDeviceSetValue(id dev, id el, id value) { return ELEM(el) && VAL(value) ? io_result(dev) : kIOReturnBadArgument; }
IOReturn IOHIDDeviceSetValueWithCallback(id dev, id el, id value, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceSetValue(dev, el, value);
}
IOReturn IOHIDDeviceCopyValueMultiple(id dev, id elements, id *multiple) {
    if (multiple) *multiple = 0;
    return is_array(elements) ? io_result(dev) : kIOReturnBadArgument;
}
IOReturn IOHIDDeviceCopyValueMultipleWithCallback(id dev, id elements, id *multiple, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceCopyValueMultiple(dev, elements, multiple);
}
IOReturn IOHIDDeviceSetValueMultiple(id dev, id multiple) { return is_dict(multiple) ? io_result(dev) : kIOReturnBadArgument; }
IOReturn IOHIDDeviceSetValueMultipleWithCallback(id dev, id multiple, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceSetValueMultiple(dev, multiple);
}
IOReturn IOHIDDeviceSetReport(id dev, int type, long rid, const u8 *report, long len) {
    (void)type; (void)rid;
    return report && len > 0 ? io_result(dev) : kIOReturnBadArgument;
}
IOReturn IOHIDDeviceSetReportWithCallback(id dev, int type, long rid, const u8 *report, long len, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceSetReport(dev, type, rid, report, len);
}
IOReturn IOHIDDeviceGetReport(id dev, int type, long rid, u8 *report, long *len) {
    (void)type; (void)rid;
    if (!report || !len) return kIOReturnBadArgument;
    *len = 0;
    return io_result(dev);
}
IOReturn IOHIDDeviceGetReportWithCallback(id dev, int type, long rid, u8 *report, long *len, double timeout, void *cb, void *ctx) {
    (void)timeout; (void)cb; (void)ctx;
    return IOHIDDeviceGetReport(dev, type, rid, report, len);
}

/* ================================================================ IOHIDManager */
static int dev_dict_matches(int node, id m) {
    if (!is_dict(m)) return 0;
    int has_page = 0, has_usage = 0;
    i64 page = 0, usage = 0;
    id keys = MSG0(id, m, "allKeys");
    for (long i = 0; i < arr_count(keys); i++) {
        id k = arr_at(keys, i);
        const char *ks = cx_cstr(k);
        id want = MSG(id, m, "objectForKey:", k);
        int ok;
        if (ks && !strcmp(ks, "DeviceUsagePage")) { page = iok_int_of(want, &ok); has_page = 1; if (!ok) return 0; continue; }
        if (ks && !strcmp(ks, "DeviceUsage")) { usage = iok_int_of(want, &ok); has_usage = 1; if (!ok) return 0; continue; }
        if (!iok_value_equal(MSG(id, iok_node_props(node), "objectForKey:", k), want)) return 0;
    }
    return !(has_page || has_usage) || pairs_conform(node, has_page, page, has_usage, usage);
}
static int mgr_wants(mgr_t *m, int node) {
    if (!m->match_set) return 0;                  /* sem SetDeviceMatching o gerente não casa nada */
    if (!m->matching) return 1;
    for (long i = 0; i < arr_count(m->matching); i++) if (dev_dict_matches(node, arr_at(m->matching, i))) return 1;
    return 0;
}
/* atualiza a lista de dispositivos casados, reaproveitando os objetos já criados */
static void mgr_refresh(id mgr) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    if (!m->devices) m->devices = cx_arr_new(0);
    id keep = cx_arr_new(0);
    for (int k = 0;; k++) {
        int node = iok_node_by_class("IOHIDDevice", k);
        if (node < 0) break;
        if (!mgr_wants(m, node)) continue;
        id found = 0;
        for (long i = 0; i < arr_count(m->devices); i++) {
            id d = arr_at(m->devices, i);
            if (DEV(d)->node == node) { found = d; break; }
        }
        if (found) cx_arr_add(keep, found);
        else { id d = dev_new(node); if (d) { cx_arr_add(keep, d); objc_release(d); } }
    }
    objc_release(m->devices);
    m->devices = keep;
}
id IOHIDManagerCreate(void *alloc, u32 options) {
    (void)alloc; (void)options;
    hid_init();
    return g_ready ? cx_alloc_instance(&Mgr_c) : 0;
}
void IOHIDManagerSetDeviceMatching(id mgr, id matching) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    rel(m->matching);
    m->matching = 0;
    if (matching) { m->matching = cx_arr_new(0); cx_arr_add(m->matching, matching); }
    m->match_set = 1;
    m->delivered = 0;
    mgr_refresh(mgr);
}
void IOHIDManagerSetDeviceMatchingMultiple(id mgr, id multiple) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    rel(m->matching);
    m->matching = multiple ? MSG0(id, multiple, "mutableCopy") : 0;
    m->match_set = 1;
    m->delivered = 0;
    mgr_refresh(mgr);
}
id IOHIDManagerCopyDevices(id mgr) {
    mgr_t *m = MGR(mgr);
    if (!m) return 0;
    mgr_refresh(mgr);
    if (!arr_count(m->devices)) return 0;       /* NULL: nenhum dispositivo, como a Apple */
    id set = MSG(id, (id)cx_class_named("NSSet"), "setWithArray:", m->devices);
    return set ? objc_retain(set) : 0;
}
/* o callback de casamento recebe cada dispositivo uma vez, depois que o gerente é agendado ou ativado */
static void mgr_deliver(void *info) {
    id mgr = info;
    mgr_t *m = MGR(mgr);
    if (!m || m->cancelled) return;
    mgr_refresh(mgr);
    if (m->delivered || !m->match_cb) return;
    m->delivered = 1;
    for (long i = 0; i < arr_count(m->devices); i++) m->match_cb(m->match_ctx, kIOReturnSuccess, mgr, arr_at(m->devices, i));
}
typedef struct {
    long version; void *info;
    void *retain, *release, *copyDescription, *equal, *hash;
    void *schedule, *cancel;
    void (*perform)(void *info);
} hid_src_ctx_t;
static void mgr_kick(id mgr) {
    mgr_t *m = MGR(mgr);
    if (!m || !m->match_cb || m->delivered) return;
    if (m->runloop) {
        if (!m->source) {
            hid_src_ctx_t c;
            memset(&c, 0, sizeof c);
            c.info = mgr;
            c.perform = mgr_deliver;
            m->source = CFRunLoopSourceCreate(0, 0, &c);
            if (m->source) CFRunLoopAddSource(m->runloop, m->source, m->mode);
        }
        if (m->source) { CFRunLoopSourceSignal(m->source); CFRunLoopWakeUp(m->runloop); }
    } else if (m->queue && m->activated) dispatch_async_f(m->queue, mgr, mgr_deliver);
}
IOReturn IOHIDManagerOpen(id mgr, u32 options) {
    mgr_t *m = MGR(mgr);
    if (!m) return kIOReturnBadArgument;
    mgr_refresh(mgr);
    m->opened = 1;
    mgr_kick(mgr);
    return arr_count(m->devices) ? open_result(options) : kIOReturnSuccess;
}
IOReturn IOHIDManagerClose(id mgr, u32 options) {
    (void)options;
    mgr_t *m = MGR(mgr);
    if (!m) return kIOReturnBadArgument;
    m->opened = 0;
    return kIOReturnSuccess;
}
void IOHIDManagerScheduleWithRunLoop(id mgr, void *rl, id mode) {
    mgr_t *m = MGR(mgr);
    if (!m || !rl) return;
    m->runloop = rl;
    m->mode = mode;
    mgr_kick(mgr);
}
void IOHIDManagerUnscheduleFromRunLoop(id mgr, void *rl, id mode) {
    mgr_t *m = MGR(mgr);
    if (!m || m->runloop != rl) return;
    if (m->source) { CFRunLoopRemoveSource(rl, m->source, mode); CFRelease((id)m->source); m->source = 0; }
    m->runloop = m->mode = 0;
}
void IOHIDManagerSetDispatchQueue(id mgr, void *q) { mgr_t *m = MGR(mgr); if (m) m->queue = q; }
void IOHIDManagerActivate(id mgr) { mgr_t *m = MGR(mgr); if (m && !m->activated) { m->activated = 1; mgr_kick(mgr); } }
void IOHIDManagerSetCancelHandler(id mgr, void *h) { mgr_t *m = MGR(mgr); if (m && h) { if (m->cancel) _Block_release(m->cancel); m->cancel = _Block_copy(h); } }
void IOHIDManagerCancel(id mgr) {
    mgr_t *m = MGR(mgr);
    if (!m || m->cancelled) return;
    m->cancelled = 1;
    if (m->cancel) { void *b = m->cancel; m->cancel = 0; run_cancel(m->queue, b); }
}
void IOHIDManagerRegisterDeviceMatchingCallback(id mgr, void *cb, void *ctx) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    m->match_cb = (hid_dev_cb)cb;
    m->match_ctx = ctx;
    m->delivered = 0;
    mgr_kick(mgr);
}
/* nada é desligado: o callback de remoção fica guardado e nunca é chamado */
void IOHIDManagerRegisterDeviceRemovalCallback(id mgr, void *cb, void *ctx) { mgr_t *m = MGR(mgr); if (m) { m->removal_cb = (hid_dev_cb)cb; m->removal_ctx = ctx; } }
void IOHIDManagerRegisterInputValueCallback(id mgr, void *cb, void *ctx) { mgr_t *m = MGR(mgr); if (m) { m->value_cb = cb; m->value_ctx = ctx; } }
void IOHIDManagerRegisterInputReportCallback(id mgr, void *cb, void *ctx) { mgr_t *m = MGR(mgr); if (m) { m->report_cb = cb; m->report_ctx = ctx; } }
void IOHIDManagerRegisterInputReportWithTimeStampCallback(id mgr, void *cb, void *ctx) { mgr_t *m = MGR(mgr); if (m) { m->report_ts_cb = cb; m->report_ts_ctx = ctx; } }
void IOHIDManagerSetInputValueMatching(id mgr, id matching) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    rel(m->input_matching);
    m->input_matching = 0;
    if (matching) { m->input_matching = cx_arr_new(0); cx_arr_add(m->input_matching, matching); }
}
void IOHIDManagerSetInputValueMatchingMultiple(id mgr, id multiple) {
    mgr_t *m = MGR(mgr);
    if (!m) return;
    rel(m->input_matching);
    m->input_matching = multiple ? MSG0(id, multiple, "mutableCopy") : 0;
}
id IOHIDManagerGetProperty(id mgr, id key) { mgr_t *m = MGR(mgr); return m && m->props && key ? MSG(id, m->props, "objectForKey:", key) : 0; }
u8 IOHIDManagerSetProperty(id mgr, id key, id value) {
    mgr_t *m = MGR(mgr);
    if (!m || !key) return 0;
    if (!m->props) m->props = iok_dict();
    if (value) MSG(void, m->props, "setObject:forKey:", value, key);
    else MSG(void, m->props, "removeObjectForKey:", key);
    for (long i = 0; i < arr_count(m->devices); i++) IOHIDDeviceSetProperty(arr_at(m->devices, i), key, value);
    return 1;
}
/* as propriedades do gerente vão para as preferências do domínio pedido, na chave "IOHIDManager" */
void IOHIDManagerSaveToPropertyDomain(id mgr, id app, id user, id host, u32 options) {
    (void)options;
    mgr_t *m = MGR(mgr);
    if (!m || !app) return;
    CFPreferencesSetValue(cx_str("IOHIDManager"), m->props, app, user, host);
    CFPreferencesSynchronize(app, user, host);
}

/* ================================================================ IOHIDQueue */
id IOHIDQueueCreate(void *alloc, id dev, long depth, u32 options) {
    (void)alloc; (void)options;
    if (!DEV(dev)) return 0;
    id o = cx_alloc_instance(&Q_c);
    if (!o) return 0;
    q_t *q = ivars(o);
    q->device = objc_retain(dev);
    q->elements = cx_arr_new(0);
    q->depth = depth > 0 ? depth : 1;
    return o;
}
id IOHIDQueueGetDevice(id que) { q_t *q = QUE(que); return q ? q->device : 0; }
long IOHIDQueueGetDepth(id que) { q_t *q = QUE(que); return q ? q->depth : 0; }
void IOHIDQueueSetDepth(id que, long depth) { q_t *q = QUE(que); if (q && depth > 0) q->depth = depth; }
void IOHIDQueueAddElement(id que, id el) { q_t *q = QUE(que); if (q && ELEM(el) && !MSG(BOOL, q->elements, "containsObject:", el)) cx_arr_add(q->elements, el); }
void IOHIDQueueRemoveElement(id que, id el) { q_t *q = QUE(que); if (q && el) MSG(void, q->elements, "removeObject:", el); }
u8 IOHIDQueueContainsElement(id que, id el) { q_t *q = QUE(que); return q && el && MSG(BOOL, q->elements, "containsObject:", el); }
void IOHIDQueueStart(id que) { q_t *q = QUE(que); if (q) q->started = 1; }
void IOHIDQueueStop(id que) { q_t *q = QUE(que); if (q) q->started = 0; }
/* a fila só enche com relatórios de um dispositivo aberto; aqui ela fica sempre vazia */
id IOHIDQueueCopyNextValue(id que) { (void)que; return 0; }
id IOHIDQueueCopyNextValueWithTimeout(id que, double timeout) { (void)timeout; return IOHIDQueueCopyNextValue(que); }
void IOHIDQueueRegisterValueAvailableCallback(id que, void *cb, void *ctx) { q_t *q = QUE(que); if (q) { q->cb = cb; q->ctx = ctx; } }
void IOHIDQueueScheduleWithRunLoop(id que, void *rl, id mode) { q_t *q = QUE(que); if (q) { q->runloop = rl; q->mode = mode; } }
void IOHIDQueueUnscheduleFromRunLoop(id que, void *rl, id mode) { q_t *q = QUE(que); (void)mode; if (q && q->runloop == rl) q->runloop = q->mode = 0; }
void IOHIDQueueSetDispatchQueue(id que, void *dq) { q_t *q = QUE(que); if (q) q->queue = dq; }
void IOHIDQueueSetCancelHandler(id que, void *h) { q_t *q = QUE(que); if (q && h) { if (q->cancel) _Block_release(q->cancel); q->cancel = _Block_copy(h); } }
void IOHIDQueueActivate(id que) { q_t *q = QUE(que); if (q) q->started = 1; }
void IOHIDQueueCancel(id que) { q_t *q = QUE(que); if (q) { q->started = 0; if (q->cancel) { void *b = q->cancel; q->cancel = 0; run_cancel(q->queue, b); } } }

/* ================================================================ IOHIDTransaction */
id IOHIDTransactionCreate(void *alloc, id dev, int direction, u32 options) {
    (void)alloc; (void)options;
    if (!DEV(dev) || (direction != 0 && direction != 1)) return 0;   /* kIOHIDTransactionDirectionTypeInput/Output */
    id o = cx_alloc_instance(&Tr_c);
    if (!o) return 0;
    tr_t *t = ivars(o);
    t->device = objc_retain(dev);
    t->elements = cx_arr_new(0);
    t->values = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    t->defaults = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    t->direction = direction;
    return o;
}
id IOHIDTransactionGetDevice(id tr) { tr_t *t = TRA(tr); return t ? t->device : 0; }
int IOHIDTransactionGetDirection(id tr) { tr_t *t = TRA(tr); return t ? t->direction : 0; }
void IOHIDTransactionSetDirection(id tr, int direction) { tr_t *t = TRA(tr); if (t && (direction == 0 || direction == 1)) t->direction = direction; }
void IOHIDTransactionAddElement(id tr, id el) { tr_t *t = TRA(tr); if (t && ELEM(el) && !MSG(BOOL, t->elements, "containsObject:", el)) cx_arr_add(t->elements, el); }
static id cookie_key(id el) { return iok_num(IOHIDElementGetCookie(el)); }
void IOHIDTransactionRemoveElement(id tr, id el) {
    tr_t *t = TRA(tr);
    if (!t || !el) return;
    MSG(void, t->elements, "removeObject:", el);
    MSG(void, t->values, "removeObjectForKey:", cookie_key(el));
    MSG(void, t->defaults, "removeObjectForKey:", cookie_key(el));
}
u8 IOHIDTransactionContainsElement(id tr, id el) { tr_t *t = TRA(tr); return t && el && MSG(BOOL, t->elements, "containsObject:", el); }
/* kIOHIDTransactionOptionDefaultOutputValue (1): o valor padrão, mandado quando não há um valor da vez */
void IOHIDTransactionSetValue(id tr, id el, id value, u32 options) {
    tr_t *t = TRA(tr);
    if (!t || !VAL(value) || !MSG(BOOL, t->elements, "containsObject:", el)) return;
    MSG(void, (options & 1) ? t->defaults : t->values, "setObject:forKey:", value, cookie_key(el));
}
id IOHIDTransactionGetValue(id tr, id el, u32 options) {
    tr_t *t = TRA(tr);
    if (!t || !el) return 0;
    return MSG(id, (options & 1) ? t->defaults : t->values, "objectForKey:", cookie_key(el));
}
void IOHIDTransactionClear(id tr) { tr_t *t = TRA(tr); if (t) { MSG0(void, t->values, "removeAllObjects"); MSG0(void, t->defaults, "removeAllObjects"); } }
IOReturn IOHIDTransactionCommit(id tr) { tr_t *t = TRA(tr); return t ? io_result(t->device) : kIOReturnBadArgument; }
IOReturn IOHIDTransactionCommitWithCallback(id tr, double timeout, void *cb, void *ctx) { (void)timeout; (void)cb; (void)ctx; return IOHIDTransactionCommit(tr); }
void IOHIDTransactionScheduleWithRunLoop(id tr, void *rl, id mode) { tr_t *t = TRA(tr); if (t) { t->runloop = rl; t->mode = mode; } }
void IOHIDTransactionUnscheduleFromRunLoop(id tr, void *rl, id mode) { tr_t *t = TRA(tr); (void)mode; if (t && t->runloop == rl) t->runloop = t->mode = 0; }

/* ================================================================ IOHIDUserDevice */
/* dispositivo HID virtual: no macOS pede o direito com.apple.developer.hid.virtual.device e um driver no kernel
 * (IOHIDUserDevice) que o mOS não tem. Criar falha (NULL), como num processo sem o direito. */
id IOHIDUserDeviceCreateWithProperties(void *alloc, id props, u32 options) { (void)alloc; (void)props; (void)options; return 0; }
id IOHIDUserDeviceCreateWithOptions(void *alloc, id props, u32 options) { (void)alloc; (void)props; (void)options; return 0; }
id IOHIDUserDeviceCreate(void *alloc, id props) { (void)alloc; (void)props; return 0; }
/* as funções abaixo só recebem um IOHIDUserDeviceRef, que nunca existe */
void IOHIDUserDeviceActivate(id dev) { (void)dev; }
void IOHIDUserDeviceCancel(id dev) { (void)dev; }
id IOHIDUserDeviceCopyProperty(id dev, id key) { (void)dev; (void)key; return 0; }
u8 IOHIDUserDeviceSetProperty(id dev, id key, id value) { (void)dev; (void)key; (void)value; return 0; }
IOReturn IOHIDUserDeviceHandleReportWithTimeStamp(id dev, u64 ts, const u8 *report, long len) { (void)dev; (void)ts; (void)report; (void)len; return kIOReturnBadArgument; }
IOReturn IOHIDUserDeviceHandleReport(id dev, const u8 *report, long len) { (void)dev; (void)report; (void)len; return kIOReturnBadArgument; }
void IOHIDUserDeviceRegisterGetReportBlock(id dev, void *blk) { (void)dev; (void)blk; }
void IOHIDUserDeviceRegisterSetReportBlock(id dev, void *blk) { (void)dev; (void)blk; }
void IOHIDUserDeviceScheduleWithDispatchQueue(id dev, void *q) { (void)dev; (void)q; }
void IOHIDUserDeviceSetDispatchQueue(id dev, void *q) { (void)dev; (void)q; }
void IOHIDUserDeviceSetCancelHandler(id dev, void *h) { (void)dev; (void)h; }

/* ================================================================ acesso */
/* um audit token de outro processo não tem como ser conferido aqui; o deste processo segue IOHIDCheckAccess */
typedef struct { u32 val[8]; } iok_audit_token_t;
u8 IOHIDAccessCheckAuditToken(u32 type, iok_audit_token_t token) {
    (void)token;
    return IOHIDCheckAccess(type) == 0;    /* kIOHIDAccessTypeGranted */
}

/* ================================================================ hidsystem antiga (IOHIDSystem por io_connect_t) */
/* os ajustes passam pelos parâmetros do IOHIDSystem (IOHIDGet/SetParameter), como no IOKit da Apple */
static IOReturn get_double(u32 h, const char *key, double *out) {
    if (!out) return kIOReturnBadArgument;
    i32 fixed = 0;
    u64 size = 0;
    IOReturn r = IOHIDGetParameter(h, cx_str(key), sizeof fixed, &fixed, &size);
    if (r == kIOReturnSuccess) *out = (double)fixed / 65536.0;     /* IOFixed 16.16 */
    return r;
}
static IOReturn set_double(u32 h, const char *key, double v) {
    i32 fixed = (i32)(v * 65536.0);
    return IOHIDSetParameter(h, cx_str(key), &fixed, sizeof fixed);
}
IOReturn IOHIDGetMouseAcceleration(u32 h, double *a) { return get_double(h, "HIDMouseAcceleration", a); }
IOReturn IOHIDSetMouseAcceleration(u32 h, double a) { return set_double(h, "HIDMouseAcceleration", a); }
IOReturn IOHIDGetScrollAcceleration(u32 h, double *a) { return get_double(h, "HIDScrollAcceleration", a); }
IOReturn IOHIDSetScrollAcceleration(u32 h, double a) { return set_double(h, "HIDScrollAcceleration", a); }
IOReturn IOHIDGetMouseButtonMode(u32 h, int *mode) {
    if (!mode) return kIOReturnBadArgument;
    u64 size = 0;
    return IOHIDGetParameter(h, cx_str("HIDPointerButtonMode"), sizeof *mode, mode, &size);
}
IOReturn IOHIDSetMouseButtonMode(u32 h, int mode) { return IOHIDSetParameter(h, cx_str("HIDPointerButtonMode"), &mode, sizeof mode); }
IOReturn IOHIDGetStateForSelector(u32 h, int selector, u32 *state) {
    u8 b = 0;
    if (!state) return kIOReturnBadArgument;
    IOReturn r = IOHIDGetModifierLockState(h, selector, &b);
    *state = b;
    return r;
}
IOReturn IOHIDSetStateForSelector(u32 h, int selector, u32 state) { return IOHIDSetModifierLockState(h, selector, state != 0); }
/* atividade e número de evento por botão: o window server não publica isso para os apps */
IOReturn IOHIDGetActivityState(u32 h, u8 *idle) { (void)h; if (idle) *idle = 0; return kIOReturnUnsupported; }
IOReturn IOHIDGetButtonEventNum(u32 h, int button, int *num) { (void)h; (void)button; if (num) *num = 0; return kIOReturnUnsupported; }
IOReturn IOHIDSetMouseLocation(u32 h, int x, int y) {
    (void)h;
    iok_pt_t p = {(double)x, (double)y};
    return CGWarpMouseCursorPosition(p) == 0 ? kIOReturnSuccess : kIOReturnError;
}
/* ligar/desligar o cursor e a entrada de todo o sistema é do window server */
IOReturn IOHIDSetCursorEnable(u32 h, int enable) { (void)h; (void)enable; return kIOReturnNotPrivileged; }
IOReturn IOHIDSetEventsEnable(u32 h, int enable) { (void)h; (void)enable; return kIOReturnNotPrivileged; }
IOReturn IOHIDCreateSharedMemory(u32 h, unsigned version) { (void)h; (void)version; return kIOReturnUnsupported; }
IOReturn IOHIDRegisterVirtualDisplay(u32 h, u32 *token) { (void)h; if (token) *token = 0; return kIOReturnUnsupported; }
IOReturn IOHIDUnregisterVirtualDisplay(u32 h, u32 token) { (void)h; (void)token; return kIOReturnBadArgument; }
IOReturn IOHIDSetVirtualDisplayBounds(u32 h, u32 token, const void *bounds) { (void)h; (void)token; (void)bounds; return kIOReturnBadArgument; }

/* MachineSettings.framework (privado): getEVSHandle dá a conexão com o IOHIDSystem que os ajustes de mouse e teclado
 * usam. A assinatura não é pública; MACH_PORT_NULL é a resposta de "sem conexão", que o chamador já trata. */
u32 getEVSHandle(void) { return 0; }

/* NXEventHandle (o mesmo de NXOpenEventStatus em cg_corpus.c) */
void NXSetClickTime(u32 h, double t) { set_double(h, "HIDClickTime", t); }
void NXSetClickSpace(u32 h, const i32 *area) { if (area) IOHIDSetParameter(h, cx_str("HIDClickSpace"), area, 2 * sizeof(i32)); }
void NXSetKeyRepeatInterval(u32 h, double t) { set_double(h, "HIDKeyRepeat", t); }
void NXSetKeyRepeatThreshold(u32 h, double t) { set_double(h, "HIDInitialKeyRepeat", t); }
void NXResetKeyboard(u32 h) { u32 one = 1; IOHIDSetParameter(h, cx_str("HIDResetKeyboard"), &one, sizeof one); }
void NXResetMouse(u32 h) { u32 one = 1; IOHIDSetParameter(h, cx_str("HIDResetPointer"), &one, sizeof one); }
/* o mapa de teclas do driver (NXKeyMapping) não existe: o layout fica no window server */
int NXKeyMappingLength(u32 h) { (void)h; return 0; }
void *NXGetKeyMapping(u32 h, void *keymap) { (void)h; (void)keymap; return 0; }
void *NXSetKeyMapping(u32 h, void *keymap) { (void)h; (void)keymap; return 0; }
/* NX_EVS_DEVICE_INFO: os dispositivos de entrada (interface, endereço, tipo, id) */
int *NXEventSystemInfo(u32 h, const char *flavor, int *info, unsigned *count) {
    (void)h;
    if (!flavor || !info || !count || strcmp(flavor, "Evs_DeviceInfo")) { if (count) *count = 0; return 0; }
    static const int devs[2][4] = {{0, 0, 1 /* NX_EVS_DEVICE_TYPE_KEYBOARD */, 0}, {0, 0, 2 /* NX_EVS_DEVICE_TYPE_MOUSE */, 1}};
    unsigned max = *count / 4, n = 0;
    for (; n < 2 && n < max; n++) for (int k = 0; k < 4; k++) info[n * 4 + k] = devs[n][k];
    *count = n * 4;
    return info;
}
