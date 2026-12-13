/*
 * mOS libSystem — QuartzCore: o que faltava da API pública.
 *
 *  - CARemoteLayerClient / CARemoteLayerServer e +[CALayer layerWithRemoteClientId:]: a API pública de layers entre
 *    processos usa o mesmo caminho do CAContext/CALayerHost do quartzcore.c. O cliente cria um CAContext remoto e
 *    publica nele o seu layer; clientId é o contextId desse contexto. No outro processo, +layerWithRemoteClientId:
 *    devolve um CALayerHost com esse contextId, que desenha a árvore publicada (o quartzcore.c a achata num buffer
 *    compartilhado). O serverPort do CARemoteLayerServer é um direito de recepção do processo; no mOS o id do contexto
 *    já é global (MACH_VM_CA_ALLOC), então a porta só identifica o servidor e não carrega mensagens.
 *  - CAEAGLLayer: o layer do OpenGL ES (drawableProperties, presentsWithTransaction). O mOS não tem EAGL, então o
 *    layer guarda as propriedades e desenha como um CALayer comum.
 *  - CAScrollLayer: scrollMode (kCAScrollNone/Vertically/Horizontally/Both, padrão Both), -scrollToPoint: e
 *    -scrollToRect: mudam bounds.origin, como no macOS. A categoria do CALayer (-scrollPoint:, -scrollRectToVisible:,
 *    -visibleRect) procura o CAScrollLayer ancestral mais próximo.
 *  - CALayer: contentsFormat (padrão kCAContentsFormatRGBA8Uint), toneMapMode (padrão CAToneMapModeAutomatic) e
 *    preferredDynamicRange (padrão CADynamicRangeAutomatic) ficam guardados no layer; o compositor do mOS desenha
 *    sempre em 8 bits SDR, então eles não mudam o desenho.
 *  - Constantes CADynamicRange*, CAToneMapMode*, kCAContentsFormatAutomatic e kCAScroll*.
 */
#include "metalint.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void objc_setAssociatedObject(id o, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id o, const void *key);
int mach_port_allocate(u32 task, u32 right, u32 *name);
u32 mach_task_self(void);

#define CLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
#define XCLASS(N) extern cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); extern cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
#define P_END {0, 0, 0, 0, 0}
#define ASSOC_RETAIN 1
#define ASSOC_COPY 3

CLASS(CARemoteLayerClient) CLASS(CARemoteLayerServer) CLASS(CAEAGLLayer)
XCLASS(CALayer) XCLASS(CALayerHost) XCLASS(CAContext) XCLASS(CAScrollLayer)

typedef struct { double x, y; } P;
typedef struct { double w, h; } S;
typedef struct { P o; S s; } R;

/* ================================================================ constantes (CFStringRef) */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } ca_cfconst_t;
#define CFCONST(var, text) static ca_cfconst_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;
CFCONST(CADynamicRangeAutomatic, "automatic") CFCONST(CADynamicRangeStandard, "standard")
CFCONST(CADynamicRangeConstrainedHigh, "constrainedHigh") CFCONST(CADynamicRangeHigh, "high")
CFCONST(CAToneMapModeAutomatic, "automatic") CFCONST(CAToneMapModeNever, "never") CFCONST(CAToneMapModeIfSupported, "ifSupported")
CFCONST(kCAContentsFormatAutomatic, "automatic")
CFCONST(kCAScrollNone, "none") CFCONST(kCAScrollVertically, "vertically")
CFCONST(kCAScrollHorizontally, "horizontally") CFCONST(kCAScrollBoth, "both")
/* nomes de filtros do CAFilter (QuartzCore privado; os outros modos estão no corpus2.c) */
CFCONST(kCAFilterColorBlendMode, "colorBlendMode") CFCONST(kCAFilterColorBrightness, "colorBrightness")
CFCONST(kCAFilterColorHueRotate, "colorHueRotate") CFCONST(kCAFilterColorInvert, "colorInvert")
CFCONST(kCAFilterColorMatrix, "colorMatrix") CFCONST(kCAFilterColorMonochrome, "colorMonochrome")
CFCONST(kCAFilterDivideBlendMode, "divideBlendMode") CFCONST(kCAFilterHueBlendMode, "hueBlendMode")
CFCONST(kCAFilterInputColorMatrix, "inputColorMatrix") CFCONST(kCAFilterLinearBurnBlendMode, "linearBurnBlendMode")
CFCONST(kCAFilterLinearDodgeBlendMode, "linearDodgeBlendMode") CFCONST(kCAFilterLinearLightBlendMode, "linearLightBlendMode")
CFCONST(kCAFilterLuminosityBlendMode, "luminosityBlendMode") CFCONST(kCAFilterPinLightBlendMode, "pinLightBlendMode")
CFCONST(kCAFilterPlusD, "plusD") CFCONST(kCAFilterPlusL, "plusL")
CFCONST(kCAFilterSaturationBlendMode, "saturationBlendMode") CFCONST(kCAFilterSubtractBlendMode, "subtractBlendMode")
CFCONST(kCAFilterVibrantColorMatrix, "vibrantColorMatrix")
/* servidor de render e coleta de backing stores (QuartzCore privado): no mOS o compositor está no kernel, sem porta
   Mach de render server, e os backing stores das camadas são soltos quando a camada solta o conteúdo */
u32 CARenderServerGetServerPort(const char *name) { (void)name; return 0; /* MACH_PORT_NULL */ }
void CABackingStoreCollectBlocking(void) {}
extern const void *kCAContentsFormatRGBA8Uint;   /* quartzcore.c */

static BOOL str_eq(id a, const void *b) { return a == (id)b || (a && MSG(BOOL, a, "isEqualToString:", (id)b)); }
static IMP imp_of(id o, const char *sel) { return o ? cx_lookup(o->isa, sel_registerName(sel)) : 0; }
static R layer_bounds(id l) {
    R r = {{0, 0}, {0, 0}};
    IMP i = imp_of(l, "bounds");
    if (i) r = ((R (*)(id, SEL))i)(l, sel_registerName("bounds"));
    return r;
}
static void layer_set_bounds(id l, R r) {
    IMP i = imp_of(l, "setBounds:");
    if (i) ((void (*)(id, SEL, R))i)(l, sel_registerName("setBounds:"), r);
}

/* ================================================================ CARemoteLayerClient / Server */
typedef struct { cx_class_t *isa; id ctx; } rlc_t;
typedef struct { cx_class_t *isa; u32 port; } rls_t;
static id rlc_init_port(id self, SEL c, u32 port) {
    (void)c; (void)port;
    rlc_t *r = (rlc_t *)self;
    id ctx = MSG(id, (id)&CAContext_c, "remoteContextWithOptions:", (id)0);
    if (!ctx) { objc_release(self); return 0; }
    r->ctx = objc_retain(ctx);
    return self;
}
static u32 rlc_client_id(id self, SEL c) { (void)c; rlc_t *r = (rlc_t *)self; return r->ctx ? MSG0(u32, r->ctx, "contextId") : 0; }
static id rlc_layer(id self, SEL c) { (void)c; rlc_t *r = (rlc_t *)self; return r->ctx ? MSG0(id, r->ctx, "layer") : 0; }
static void rlc_set_layer(id self, SEL c, id l) { (void)c; rlc_t *r = (rlc_t *)self; if (r->ctx) MSG(void, r->ctx, "setLayer:", l); }
static void rlc_invalidate(id self, SEL c) {
    (void)c;
    rlc_t *r = (rlc_t *)self;
    if (!r->ctx) return;
    MSG0(void, r->ctx, "invalidate");
    objc_release(r->ctx);
    r->ctx = 0;
}
static void rlc_dealloc(id self, SEL c) {
    rlc_invalidate(self, c);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}
static id g_server;
static id rls_shared(id cls, SEL c) {
    (void)cls; (void)c;
    if (!g_server) {
        rls_t *s = (rls_t *)cx_alloc_instance(&CARemoteLayerServer_c);
        u32 p = 0;
        if (mach_port_allocate(mach_task_self(), 1 /* MACH_PORT_RIGHT_RECEIVE */, &p) != 0) p = 0;
        s->port = p;
        g_server = (id)s;
    }
    return g_server;
}
static u32 rls_port(id self, SEL c) { (void)c; return ((rls_t *)self)->port; }
static id l_with_remote(id cls, SEL c, u32 cid) {
    (void)cls; (void)c;
    id h = MSG0(id, MSG0(id, (id)&CALayerHost_c, "alloc"), "init");
    if (!h) return 0;
    MSG(void, h, "setContextId:", cid);
    return objc_autorelease(h);
}

/* ================================================================ CAEAGLLayer */
static const pspec_t ps_eagl[] = {{"drawableProperties", 'o'}, {"presentsWithTransaction", 'b'}, P_END};
static void eagl_set_props(id self, SEL c, id d) {
    (void)c;
    id v = d ? MSG0(id, d, "copy") : 0;
    mtl_dseto(self, "drawableProperties", v);
    if (v) objc_release(v);
}

/* ================================================================ CAScrollLayer */
static char k_scroll_mode, k_contents_format, k_tone_map, k_dyn_range;
static id sl_mode(id self, SEL c) { (void)c; id m = objc_getAssociatedObject(self, &k_scroll_mode); return m ? m : (id)kCAScrollBoth; }
static void sl_set_mode(id self, SEL c, id m) { (void)c; objc_setAssociatedObject(self, &k_scroll_mode, m, ASSOC_COPY); }
static void sl_scroll_to_point(id self, SEL c, P p) {
    id m = sl_mode(self, c);
    if (str_eq(m, kCAScrollNone)) return;
    R b = layer_bounds(self);
    if (!str_eq(m, kCAScrollVertically)) b.o.x = p.x;
    if (!str_eq(m, kCAScrollHorizontally)) b.o.y = p.y;
    layer_set_bounds(self, b);
}
/* o menor deslocamento que deixa r visível (r maior que os bounds: alinha pela origem) */
static double scroll_axis(double bo, double bl, double ro, double rl) {
    if (rl >= bl || ro < bo) return ro;
    if (ro + rl > bo + bl) return ro + rl - bl;
    return bo;
}
static void sl_scroll_to_rect(id self, SEL c, R r) {
    R b = layer_bounds(self);
    P p = {scroll_axis(b.o.x, b.s.w, r.o.x, r.s.w), scroll_axis(b.o.y, b.s.h, r.o.y, r.s.h)};
    sl_scroll_to_point(self, c, p);
}
static id scroll_ancestor(id l) {
    for (id p = l ? MSG0(id, l, "superlayer") : 0; p; p = MSG0(id, p, "superlayer"))
        if (cx_is_subclass(p->isa, &CAScrollLayer_c)) return p;
    return 0;
}
static P conv_point(id from, P p, id to) {
    IMP i = imp_of(from, "convertPoint:toLayer:");
    return i ? ((P (*)(id, SEL, P, id))i)(from, sel_registerName("convertPoint:toLayer:"), p, to) : p;
}
static R conv_rect(id from, R r, id to) {
    IMP i = imp_of(from, "convertRect:toLayer:");
    return i ? ((R (*)(id, SEL, R, id))i)(from, sel_registerName("convertRect:toLayer:"), r, to) : r;
}
static void l_scroll_point(id self, SEL c, P p) {
    (void)c;
    id s = scroll_ancestor(self);
    if (s) sl_scroll_to_point(s, 0, conv_point(self, p, s));
}
static void l_scroll_rect_visible(id self, SEL c, R r) {
    (void)c;
    id s = scroll_ancestor(self);
    if (s) sl_scroll_to_rect(s, 0, conv_rect(self, r, s));
}
/* a parte dos bounds do layer que o CAScrollLayer ancestral mostra (sem ancestral: os bounds inteiros) */
static R l_visible_rect(id self, SEL c) {
    (void)c;
    R b = layer_bounds(self);
    id s = scroll_ancestor(self);
    if (!s) return b;
    R v = conv_rect(s, layer_bounds(s), self);
    double x0 = b.o.x > v.o.x ? b.o.x : v.o.x, y0 = b.o.y > v.o.y ? b.o.y : v.o.y;
    double x1 = b.o.x + b.s.w < v.o.x + v.s.w ? b.o.x + b.s.w : v.o.x + v.s.w;
    double y1 = b.o.y + b.s.h < v.o.y + v.s.h ? b.o.y + b.s.h : v.o.y + v.s.h;
    R r = {{0, 0}, {0, 0}};
    if (x1 > x0 && y1 > y0) { r.o.x = x0; r.o.y = y0; r.s.w = x1 - x0; r.s.h = y1 - y0; }
    return r;
}

/* ================================================================ CALayer: formato e EDR */
static id l_cformat(id self, SEL c) { (void)c; id v = objc_getAssociatedObject(self, &k_contents_format); return v ? v : (id)kCAContentsFormatRGBA8Uint; }
static void l_set_cformat(id self, SEL c, id v) { (void)c; objc_setAssociatedObject(self, &k_contents_format, v, ASSOC_COPY); }
static id l_tonemap(id self, SEL c) { (void)c; id v = objc_getAssociatedObject(self, &k_tone_map); return v ? v : (id)CAToneMapModeAutomatic; }
static void l_set_tonemap(id self, SEL c, id v) { (void)c; objc_setAssociatedObject(self, &k_tone_map, v, ASSOC_COPY); }
static id l_dynrange(id self, SEL c) { (void)c; id v = objc_getAssociatedObject(self, &k_dyn_range); return v ? v : (id)CADynamicRangeAutomatic; }
static void l_set_dynrange(id self, SEL c, id v) { (void)c; objc_setAssociatedObject(self, &k_dyn_range, v, ASSOC_COPY); }

static void add_if_missing(cx_class_t *cls, const char *sel, void *imp) { if (!cx_responds(cls, sel_registerName(sel))) cx_add_method(cls, sel, imp); }

void ca_api_extra_register(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    cx_define_class(&CARemoteLayerClient_c, &CARemoteLayerClient_m, "CARemoteLayerClient", ob, (u32)(sizeof(rlc_t) - 8));
    cx_add_method(&CARemoteLayerClient_c, "initWithServerPort:", (void *)rlc_init_port);
    cx_add_method(&CARemoteLayerClient_c, "clientId", (void *)rlc_client_id);
    cx_add_method(&CARemoteLayerClient_c, "layer", (void *)rlc_layer);
    cx_add_method(&CARemoteLayerClient_c, "setLayer:", (void *)rlc_set_layer);
    cx_add_method(&CARemoteLayerClient_c, "invalidate", (void *)rlc_invalidate);
    cx_add_method(&CARemoteLayerClient_c, "dealloc", (void *)rlc_dealloc);
    cx_define_class(&CARemoteLayerServer_c, &CARemoteLayerServer_m, "CARemoteLayerServer", ob, (u32)(sizeof(rls_t) - 8));
    cx_add_cmethod(&CARemoteLayerServer_c, "sharedServer", (void *)rls_shared);
    cx_add_method(&CARemoteLayerServer_c, "serverPort", (void *)rls_port);
    if (!cx_responds(&CALayer_m, sel_registerName("layerWithRemoteClientId:")))
        cx_add_cmethod(&CALayer_c, "layerWithRemoteClientId:", (void *)l_with_remote);

    mtl_def_desc(&CAEAGLLayer_c, &CAEAGLLayer_m, "CAEAGLLayer", ps_eagl, &CALayer_c, 0);
    cx_add_method(&CAEAGLLayer_c, "setDrawableProperties:", (void *)eagl_set_props);

    cx_add_method(&CAScrollLayer_c, "scrollMode", (void *)sl_mode);
    cx_add_method(&CAScrollLayer_c, "setScrollMode:", (void *)sl_set_mode);
    cx_add_method(&CAScrollLayer_c, "scrollToPoint:", (void *)sl_scroll_to_point);
    cx_add_method(&CAScrollLayer_c, "scrollToRect:", (void *)sl_scroll_to_rect);
    add_if_missing(&CALayer_c, "scrollPoint:", (void *)l_scroll_point);
    add_if_missing(&CALayer_c, "scrollRectToVisible:", (void *)l_scroll_rect_visible);
    add_if_missing(&CALayer_c, "visibleRect", (void *)l_visible_rect);

    add_if_missing(&CALayer_c, "contentsFormat", (void *)l_cformat);
    add_if_missing(&CALayer_c, "setContentsFormat:", (void *)l_set_cformat);
    add_if_missing(&CALayer_c, "toneMapMode", (void *)l_tonemap);
    add_if_missing(&CALayer_c, "setToneMapMode:", (void *)l_set_tonemap);
    add_if_missing(&CALayer_c, "preferredDynamicRange", (void *)l_dynrange);
    add_if_missing(&CALayer_c, "setPreferredDynamicRange:", (void *)l_set_dynrange);
}
