/*
 * mOS libSystem — ParavirtualizedGraphics.framework (o lado do host da GPU paravirtualizada da Apple, que um
 * programa de VM usa para dar ao macOS convidado a "Apple Paravirtual device").
 *
 * O mOS não tem essa GPU: o dispositivo depende do Metal de uma GPU da Apple no host e do driver do convidado que
 * vem na option ROM do framework. O que existe aqui é a parte de configuração, com o comportamento do macOS:
 * PGDeviceDescriptor, PGDisplayDescriptor e PGDisplayMode guardam o que o app põe neles (blocos copiados, objetos
 * retidos), e é aí que um app como um gerenciador de VMs para quando o host não tem a GPU:
 *   PGCreateDeviceWithDescriptor / PGNewDeviceWithDescriptor  -> nil (não há dispositivo para criar)
 *   PGCopyOptionROMURL                                        -> NULL (não há option ROM do convidado)
 *   PGMaxDisplayPortCount                                     -> 1 (o padrão do displayPortCount)
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
int strcmp(const char *a, const char *b);
void _Block_release(const void *b);

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n); cx_class_t n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(PGDeviceDescriptor) CLS(PGDisplayDescriptor) CLS(PGDisplayMode)

extern cx_class_t NSConstantString_c __asm__("__CFConstantStringClassReference");
#define KS(sym, lit) static nsstr_t sym##_o = { &NSConstantString_c, 0, (char *)lit, sizeof(lit) - 1 }; id sym = (id)&sym##_o;
KS(PGResumeErrorDomain, "PGResumeErrorDomain")
KS(PGResumeErrorStringKey, "PGResumeErrorStringKey")

id PGCreateDeviceWithDescriptor(id descriptor) { (void)descriptor; return 0; }
id PGNewDeviceWithDescriptor(id descriptor) { (void)descriptor; return 0; }
id PGCopyOptionROMURL(void) { return 0; }
u32 PGMaxDisplayPortCount(void) { return 1; }

/* ---- propriedades de objeto/bloco por nome: o seletor é um ponteiro canônico para o nome (objc.h) */
typedef struct { const char *get, *set; int block; } prop_t;
#define MAXP 10
typedef struct { cx_class_t *isa; id v[MAXP]; u64 mmio; u32 ports; double mm_w, mm_h; } pgobj_t;
#define PG(o) ((pgobj_t *)(o))

static const prop_t dev_props[] = {
    {"device", "setDevice:", 0}, {"createTask", "setCreateTask:", 1}, {"destroyTask", "setDestroyTask:", 1},
    {"mapMemory", "setMapMemory:", 1}, {"unmapMemory", "setUnmapMemory:", 1}, {"readMemory", "setReadMemory:", 1},
    {"raiseInterrupt", "setRaiseInterrupt:", 1}, {"addTraceRange", "setAddTraceRange:", 1},
    {"removeTraceRange", "setRemoveTraceRange:", 1}, {0, 0, 0}};
static const prop_t disp_props[] = {
    {"name", "setName:", 2}, {"queue", "setQueue:", 0}, {"modeChangeHandler", "setModeChangeHandler:", 1},
    {"newFrameEventHandler", "setNewFrameEventHandler:", 1}, {"cursorGlyphHandler", "setCursorGlyphHandler:", 1},
    {"cursorShowHandler", "setCursorShowHandler:", 1}, {"cursorMoveHandler", "setCursorMoveHandler:", 1}, {0, 0, 0}};

static const prop_t *props_of(id s) { return cx_is_subclass(object_getClass(s), &PGDeviceDescriptor_c) ? dev_props : disp_props; }
static int find_get(const prop_t *t, SEL c) { for (int i = 0; t[i].get; i++) if (!strcmp(t[i].get, c)) return i; return -1; }
static int find_set(const prop_t *t, SEL c) { for (int i = 0; t[i].get; i++) if (!strcmp(t[i].set, c)) return i; return -1; }
static void drop(id v, int kind) { if (!v) return; if (kind == 1) _Block_release(v); else objc_release(v); }

static id pg_get(id s, SEL c) { int i = find_get(props_of(s), c); return i >= 0 ? PG(s)->v[i] : 0; }
static void pg_set(id s, SEL c, id v) {
    const prop_t *t = props_of(s);
    int i = find_set(t, c);
    if (i < 0) return;
    id nv = !v ? 0 : t[i].block == 1 ? (id)_Block_copy(v) : t[i].block == 2 ? MSG(id, v, "copyWithZone:", (void *)0) : objc_retain(v);
    drop(PG(s)->v[i], t[i].block);
    PG(s)->v[i] = nv;
}
static void pg_dealloc(id s, SEL c) {
    const prop_t *t = props_of(s);
    for (int i = 0; t[i].get; i++) { drop(PG(s)->v[i], t[i].block); PG(s)->v[i] = 0; }
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static id dev_init(id s, SEL c) { (void)c; PG(s)->ports = 1; return s; }   /* displayPortCount padrão: 1 */
static u64 dev_mmio(id s, SEL c) { (void)c; return PG(s)->mmio; }
static void dev_set_mmio(id s, SEL c, u64 v) { (void)c; PG(s)->mmio = v; }
static u32 dev_ports(id s, SEL c) { (void)c; return PG(s)->ports; }
static void dev_set_ports(id s, SEL c, u32 v) { (void)c; PG(s)->ports = v; }
typedef struct { double w, h; } pgsize_t;
static pgsize_t disp_mm(id s, SEL c) { (void)c; return (pgsize_t){PG(s)->mm_w, PG(s)->mm_h}; }
static void disp_set_mm(id s, SEL c, pgsize_t v) { (void)c; PG(s)->mm_w = v.w; PG(s)->mm_h = v.h; }

/* ---- PGDisplayMode: valor imutável */
typedef struct { u16 x, y; } pgcoord_t;
typedef struct { cx_class_t *isa; pgcoord_t size; double hz; } pgmode_t;
#define MODE(o) ((pgmode_t *)(o))
static id mode_init(id s, SEL c, pgcoord_t size, double hz) {
    (void)c;
    if (!size.x || !size.y || !(hz > 0)) { objc_release(s); return 0; }
    MODE(s)->size = size;
    MODE(s)->hz = hz;
    return s;
}
static pgcoord_t mode_size(id s, SEL c) { (void)c; return MODE(s)->size; }
static double mode_hz(id s, SEL c) { (void)c; return MODE(s)->hz; }
static BOOL mode_equal(id s, SEL c, id o) {
    (void)c;
    if (!o || object_getClass(o) != &PGDisplayMode_c) return NO;
    return MODE(s)->size.x == MODE(o)->size.x && MODE(s)->size.y == MODE(o)->size.y && MODE(s)->hz == MODE(o)->hz;
}
static u64 mode_hash(id s, SEL c) { (void)c; return (u64)MODE(s)->size.x << 16 ^ MODE(s)->size.y ^ (u64)MODE(s)->hz << 32; }
static id mode_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static id mode_desc(id s, SEL c) {
    (void)c;
    char b[96];
    snprintf(b, sizeof b, "<PGDisplayMode: %p> %ux%u @ %.2f Hz", (void *)s, MODE(s)->size.x, MODE(s)->size.y, MODE(s)->hz);
    return cx_str(b);
}

void cx_paravirtgfx_init(void) {
    if (cx_class_named("PGDisplayMode")) return;
    cx_class_t *obj = cx_class_named("NSObject");
    cx_define_class(&PGDeviceDescriptor_c, &PGDeviceDescriptor_m, "PGDeviceDescriptor", obj, (u32)(sizeof(pgobj_t) - 8));
    cx_class_t *k = &PGDeviceDescriptor_c;
    cx_add_method(k, "init", dev_init); cx_add_method(k, "dealloc", pg_dealloc);
    for (int i = 0; dev_props[i].get; i++) { cx_add_method(k, dev_props[i].get, pg_get); cx_add_method(k, dev_props[i].set, pg_set); }
    cx_add_method(k, "mmioLength", dev_mmio); cx_add_method(k, "setMmioLength:", dev_set_mmio);
    cx_add_method(k, "displayPortCount", dev_ports); cx_add_method(k, "setDisplayPortCount:", dev_set_ports);

    cx_define_class(&PGDisplayDescriptor_c, &PGDisplayDescriptor_m, "PGDisplayDescriptor", obj, (u32)(sizeof(pgobj_t) - 8));
    k = &PGDisplayDescriptor_c;
    cx_add_method(k, "dealloc", pg_dealloc);
    for (int i = 0; disp_props[i].get; i++) { cx_add_method(k, disp_props[i].get, pg_get); cx_add_method(k, disp_props[i].set, pg_set); }
    cx_add_method(k, "sizeInMillimeters", disp_mm); cx_add_method(k, "setSizeInMillimeters:", disp_set_mm);

    cx_define_class(&PGDisplayMode_c, &PGDisplayMode_m, "PGDisplayMode", obj, (u32)(sizeof(pgmode_t) - 8));
    k = &PGDisplayMode_c;
    cx_add_method(k, "initWithSizeInPixels:refreshRateInHz:", mode_init);
    cx_add_method(k, "sizeInPixels", mode_size); cx_add_method(k, "refreshRate", mode_hz); cx_add_method(k, "refreshRateInHz", mode_hz);
    cx_add_method(k, "isEqual:", mode_equal); cx_add_method(k, "hash", mode_hash); cx_add_method(k, "copyWithZone:", mode_copy);
    cx_add_method(k, "description", mode_desc);
}
