/*
 * mOS libSystem — QuartzCore: CAOpenGLLayer, e o NSOpenGLLayer do AppKit por cima dele.
 *
 * O CAOpenGLLayer (definido vazio no quartzcore.c) ganha o ciclo do macOS: quando o layer é exibido (setNeedsDisplay,
 * ou a cada quadro com asynchronous = YES), ele pede uma vez -copyCGLPixelFormatForDisplayMask: e
 * -copyCGLContextForPixelFormat:, aponta o framebuffer do contexto para o bitmap do layer (CGLSetOffScreen, no
 * tamanho em pixels do layer), torna o contexto corrente, pergunta -canDrawInCGLContext:pixelFormat:forLayerTime:
 * displayTime: e, se puder, chama -drawInCGLContext:pixelFormat:forLayerTime:displayTime:. Depois o quadro é copiado
 * para o contents (CGLFlushDrawable). Com canDraw = NO o contents repete o último quadro do framebuffer. O contexto
 * corrente da thread volta ao que era. O pixel format padrão é RGBA 8 bits sem profundidade; o contexto padrão é um
 * CGLCreateContext sem compartilhamento; -releaseCGLContext:/-releaseCGLPixelFormat: soltam os objetos, e o estado
 * é solto (CGLReleaseContext/CGLReleasePixelFormat) quando o layer morre.
 *
 * O NSOpenGLLayer (classe do classes_corpus.c, registrada depois deste arquivo) recebe os métodos no primeiro +alloc
 * de um CAOpenGLLayer ou subclasse: view, openGLPixelFormat, openGLContext, -openGLPixelFormatForDisplayMask: (o
 * pixelFormat do NSOpenGLView, se a view for um; senão RGBA 8 bits), -openGLContextForPixelFormat: (um NSOpenGLContext
 * novo), -canDrawInOpenGLContext:... e -drawInOpenGLContext:..., ligados aos métodos da CGL como no AppKit.
 *
 * O renderizador é o OpenGL por software do libSystem (gl_*.c). layerTime é o CACurrentMediaTime(); displayTime aponta
 * para um CVTimeStamp com hostTime, videoTime em nanossegundos e período de 1/60 s.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void cx_add_cmethod(cx_class_t *cls, const char *sel, void *imp);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
double CACurrentMediaTime(void);
u64 mach_absolute_time(void);
void *CGBitmapContextGetData(void *c);
u64 CGBitmapContextGetWidth(void *c);
u64 CGBitmapContextGetHeight(void *c);
u64 CGBitmapContextGetBytesPerRow(void *c);
int CGLChoosePixelFormat(const int *attrs, void **pix, int *npix);
void CGLReleasePixelFormat(void *pix);
void *CGLRetainPixelFormat(void *pix);
int CGLCreateContext(void *pix, void *share, void **ctx);
void CGLReleaseContext(void *ctx);
void *CGLRetainContext(void *ctx);
void *CGLGetCurrentContext(void);
int CGLSetCurrentContext(void *ctx);
int CGLSetOffScreen(void *ctx, int w, int h, int rowbytes, void *base);
int CGLFlushDrawable(void *ctx);
void glFlush(void);

extern cx_class_t CAOpenGLLayer_c __asm__("OBJC_CLASS_$_CAOpenGLLayer");
extern cx_class_t CAOpenGLLayer_m __asm__("OBJC_METACLASS_$_CAOpenGLLayer");
extern cx_class_t NSOpenGLLayer_c __asm__("OBJC_CLASS_$_NSOpenGLLayer");
cx_class_t MOSGLLayerState_c __asm__("OBJC_CLASS_$__MOSGLLayerState");
cx_class_t MOSGLLayerState_m __asm__("OBJC_METACLASS_$__MOSGLLayerState");

typedef struct {
    u32 version;
    i32 videoTimeScale;
    i64 videoTime;
    u64 hostTime;
    double rateScalar;
    i64 videoRefreshPeriod;
    struct { i16 subframes, subframeDivisor; u32 counter, type, flags; i16 hours, minutes, seconds, frames; } smpteTime;
    u64 flags, reserved;
} cv_timestamp_t;
enum { kCVTimeStampVideoTimeValid = 1, kCVTimeStampHostTimeValid = 2, kCVTimeStampVideoRefreshPeriodValid = 1 << 4,
       kCVTimeStampRateScalarValid = 1 << 4 | 1 << 3 };

/* estado por layer (objeto associado, solto junto com o layer) */
typedef struct {
    cx_class_t *isa;
    void *pf, *ctx;           /* CGLPixelFormatObj / CGLContextObj (+1) */
    id nspf, nsctx;           /* NSOpenGLLayer: openGLPixelFormat / openGLContext (retidos) */
    id view;                  /* NSOpenGLLayer.view (assign, como no AppKit) */
    BOOL async;
} glst_t;
static const char k_state = 0;
static glst_t *st_of(id l, int make) {
    id o = objc_getAssociatedObject(l, &k_state);
    if (!o && make) {
        o = cx_alloc_instance(&MOSGLLayerState_c);
        if (!o) return 0;
        objc_setAssociatedObject(l, &k_state, o, 1 /* RETAIN_NONATOMIC */);
        objc_release(o);
    }
    return (glst_t *)o;
}
static void st_dealloc(id s, SEL c) {
    glst_t *g = (glst_t *)s;
    if (g->ctx) { if (CGLGetCurrentContext() == g->ctx) CGLSetCurrentContext(0); CGLReleaseContext(g->ctx); }
    if (g->pf) CGLReleasePixelFormat(g->pf);
    if (g->nsctx) objc_release(g->nsctx);
    if (g->nspf) objc_release(g->nspf);
    g->ctx = g->pf = 0;
    g->nsctx = g->nspf = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* ---- CAOpenGLLayer: implementações padrão */
static void *gl_default_pf(void) {
    static const int attrs[] = {8 /* ColorSize */, 24, 11 /* AlphaSize */, 8, 84 /* DisplayMask */, 1, 0};
    void *pf = 0;
    int n = 0;
    CGLChoosePixelFormat(attrs, &pf, &n);
    return pf;
}
static void *l_copy_pf(id s, SEL c, u32 mask) { (void)s; (void)c; (void)mask; return gl_default_pf(); }
static void l_release_pf(id s, SEL c, void *pf) { (void)s; (void)c; if (pf) CGLReleasePixelFormat(pf); }
static void *l_copy_ctx(id s, SEL c, void *pf) {
    (void)s; (void)c;
    void *ctx = 0;
    if (pf) CGLCreateContext(pf, 0, &ctx);
    return ctx;
}
static void l_release_ctx(id s, SEL c, void *ctx) { (void)s; (void)c; if (ctx) CGLReleaseContext(ctx); }
static BOOL l_can_draw(id s, SEL c, void *ctx, void *pf, double t, const cv_timestamp_t *ts) { (void)s; (void)c; (void)ctx; (void)pf; (void)t; (void)ts; return YES; }
static void l_draw_gl(id s, SEL c, void *ctx, void *pf, double t, const cv_timestamp_t *ts) { (void)s; (void)c; (void)ctx; (void)pf; (void)t; (void)ts; glFlush(); }
static BOOL l_async(id s, SEL c) { (void)c; glst_t *g = st_of(s, 0); return g ? g->async : NO; }
static void l_set_async(id s, SEL c, BOOL b) {
    (void)c;
    glst_t *g = st_of(s, 1);
    if (!g) return;
    g->async = b;
    if (b) MSG0(void, s, "setNeedsDisplay");
}

/* -drawInContext: (chamado pelo -display do quartzcore.c com um bitmap BGRA sobre o IOSurface do contents) */
static void l_draw_in_context(id s, SEL c, void *cg) {
    (void)c;
    glst_t *g = st_of(s, 1);
    if (!g || !cg) return;
    u8 *px = CGBitmapContextGetData(cg);
    int w = (int)CGBitmapContextGetWidth(cg), h = (int)CGBitmapContextGetHeight(cg), bpr = (int)CGBitmapContextGetBytesPerRow(cg);
    if (!px || w <= 0 || h <= 0) return;
    if (!g->pf) g->pf = MSG(void *, s, "copyCGLPixelFormatForDisplayMask:", (u32)0xffffffffu);
    if (g->pf && !g->ctx) g->ctx = MSG(void *, s, "copyCGLContextForPixelFormat:", g->pf);
    if (!g->ctx) return;
    if (CGLSetOffScreen(g->ctx, w, h, bpr, px) != 0) return;
    void *prev = CGLGetCurrentContext();
    CGLSetCurrentContext(g->ctx);
    double t = CACurrentMediaTime();
    cv_timestamp_t ts;
    memset(&ts, 0, sizeof ts);
    ts.hostTime = mach_absolute_time();
    ts.videoTimeScale = 1000000000;
    ts.videoTime = (i64)ts.hostTime;
    ts.rateScalar = 1;
    ts.videoRefreshPeriod = 1000000000 / 60;
    ts.flags = kCVTimeStampVideoTimeValid | kCVTimeStampHostTimeValid | kCVTimeStampRateScalarValid;
    if (MSG(BOOL, s, "canDrawInCGLContext:pixelFormat:forLayerTime:displayTime:", g->ctx, g->pf, t, &ts))
        MSG(void, s, "drawInCGLContext:pixelFormat:forLayerTime:displayTime:", g->ctx, g->pf, t, &ts);
    CGLFlushDrawable(g->ctx);
    CGLSetCurrentContext(prev);
    if (g->async) MSG0(void, s, "setNeedsDisplay");   /* asynchronous: o próximo quadro é pedido */
}

/* ---- NSOpenGLLayer */
static id ns_view(id s, SEL c) { (void)c; glst_t *g = st_of(s, 0); return g ? g->view : 0; }
static void ns_set_view(id s, SEL c, id v) { (void)c; glst_t *g = st_of(s, 1); if (g) g->view = v; }
static id ns_pf(id s, SEL c) { (void)c; glst_t *g = st_of(s, 0); return g ? g->nspf : 0; }
static id ns_ctx(id s, SEL c) { (void)c; glst_t *g = st_of(s, 0); return g ? g->nsctx : 0; }
static void ns_set_pf(id s, SEL c, id v) {
    (void)c;
    glst_t *g = st_of(s, 1);
    if (!g || g->nspf == v) return;
    if (v) objc_retain(v);
    if (g->nspf) objc_release(g->nspf);
    g->nspf = v;
}
static void ns_set_ctx(id s, SEL c, id v) {
    (void)c;
    glst_t *g = st_of(s, 1);
    if (!g || g->nsctx == v) return;
    if (v) objc_retain(v);
    if (g->nsctx) objc_release(g->nsctx);
    g->nsctx = v;
}
static id ns_pf_for_mask(id s, SEL c, u32 mask) {
    (void)c; (void)mask;
    glst_t *g = st_of(s, 0);
    cx_class_t *glv = cx_class_named("NSOpenGLView");
    if (g && g->view && glv && MSG(BOOL, g->view, "isKindOfClass:", glv)) {
        id pf = MSG0(id, g->view, "pixelFormat");
        if (pf) return pf;
    }
    cx_class_t *pfc = cx_class_named("NSOpenGLPixelFormat");
    if (!pfc) return 0;
    static const u32 attrs[] = {8, 24, 11, 8, 0};
    id pf = MSG(id, MSG0(id, (id)pfc, "alloc"), "initWithAttributes:", attrs);
    return pf ? objc_autorelease(pf) : 0;
}
static id ns_ctx_for_pf(id s, SEL c, id pf) {
    (void)s; (void)c;
    cx_class_t *cc = cx_class_named("NSOpenGLContext");
    if (!cc || !pf) return 0;
    id ctx = MSG(id, MSG0(id, (id)cc, "alloc"), "initWithFormat:shareContext:", pf, (id)0);
    return ctx ? objc_autorelease(ctx) : 0;
}
static BOOL ns_can_draw(id s, SEL c, id ctx, id pf, double t, const cv_timestamp_t *ts) { (void)s; (void)c; (void)ctx; (void)pf; (void)t; (void)ts; return YES; }
static void ns_draw(id s, SEL c, id ctx, id pf, double t, const cv_timestamp_t *ts) { (void)s; (void)c; (void)ctx; (void)pf; (void)t; (void)ts; glFlush(); }
/* a ponte para os métodos da CGL do CAOpenGLLayer */
static void *ns_copy_pf(id s, SEL c, u32 mask) {
    (void)c;
    id pf = MSG(id, s, "openGLPixelFormatForDisplayMask:", mask);
    ns_set_pf(s, 0, pf);
    void *obj = pf ? MSG0(void *, pf, "CGLPixelFormatObj") : 0;
    return obj ? CGLRetainPixelFormat(obj) : 0;
}
static void *ns_copy_ctx(id s, SEL c, void *pfobj) {
    (void)c; (void)pfobj;
    glst_t *g = st_of(s, 1);
    if (!g) return 0;
    id ctx = MSG(id, s, "openGLContextForPixelFormat:", g->nspf);
    ns_set_ctx(s, 0, ctx);
    void *obj = ctx ? MSG0(void *, ctx, "CGLContextObj") : 0;
    return obj ? CGLRetainContext(obj) : 0;
}
static BOOL ns_can_draw_cgl(id s, SEL c, void *ctx, void *pf, double t, const cv_timestamp_t *ts) {
    (void)c; (void)ctx; (void)pf;
    glst_t *g = st_of(s, 0);
    return g ? MSG(BOOL, s, "canDrawInOpenGLContext:pixelFormat:forLayerTime:displayTime:", g->nsctx, g->nspf, t, ts) : NO;
}
static void ns_draw_cgl(id s, SEL c, void *ctx, void *pf, double t, const cv_timestamp_t *ts) {
    (void)c; (void)ctx; (void)pf;
    glst_t *g = st_of(s, 0);
    if (!g || !g->nsctx) return;
    MSG0(void, g->nsctx, "makeCurrentContext");
    MSG(void, s, "drawInOpenGLContext:pixelFormat:forLayerTime:displayTime:", g->nsctx, g->nspf, t, ts);
}
static void nsgl_register(void) {
    static int done;
    if (done++) return;
    cx_class_t *k = &NSOpenGLLayer_c;
    cx_add_method(k, "view", (void *)ns_view);
    cx_add_method(k, "setView:", (void *)ns_set_view);
    cx_add_method(k, "openGLPixelFormat", (void *)ns_pf);
    cx_add_method(k, "setOpenGLPixelFormat:", (void *)ns_set_pf);
    cx_add_method(k, "openGLContext", (void *)ns_ctx);
    cx_add_method(k, "setOpenGLContext:", (void *)ns_set_ctx);
    cx_add_method(k, "openGLPixelFormatForDisplayMask:", (void *)ns_pf_for_mask);
    cx_add_method(k, "openGLContextForPixelFormat:", (void *)ns_ctx_for_pf);
    cx_add_method(k, "canDrawInOpenGLContext:pixelFormat:forLayerTime:displayTime:", (void *)ns_can_draw);
    cx_add_method(k, "drawInOpenGLContext:pixelFormat:forLayerTime:displayTime:", (void *)ns_draw);
    cx_add_method(k, "copyCGLPixelFormatForDisplayMask:", (void *)ns_copy_pf);
    cx_add_method(k, "copyCGLContextForPixelFormat:", (void *)ns_copy_ctx);
    cx_add_method(k, "canDrawInCGLContext:pixelFormat:forLayerTime:displayTime:", (void *)ns_can_draw_cgl);
    cx_add_method(k, "drawInCGLContext:pixelFormat:forLayerTime:displayTime:", (void *)ns_draw_cgl);
}
/* +alloc do CAOpenGLLayer (herdado pelo NSOpenGLLayer e pelas subclasses do app): põe os métodos do NSOpenGLLayer
 * antes do primeiro objeto e segue para o +alloc do CALayer */
static id l_alloc(id cls, SEL c) {
    nsgl_register();
    cx_class_t *cal = cx_class_named("CALayer");
    IMP sup = cal ? cx_lookup(object_getClass((id)cal), c) : 0;
    return sup ? ((id (*)(id, SEL))sup)(cls, c) : 0;
}
static id l_alloc_zone(id cls, SEL c, void *z) { (void)c; (void)z; return l_alloc(cls, sel_registerName("alloc")); }

void ca_opengl_layer_register(void) {
    static int done;
    if (done++) return;
    cx_define_class(&MOSGLLayerState_c, &MOSGLLayerState_m, "_MOSGLLayerState", cx_class_named("NSObject"), (u32)(sizeof(glst_t) - 8));
    cx_add_method(&MOSGLLayerState_c, "dealloc", (void *)st_dealloc);
    cx_class_t *k = &CAOpenGLLayer_c;
    cx_add_method(k, "copyCGLPixelFormatForDisplayMask:", (void *)l_copy_pf);
    cx_add_method(k, "releaseCGLPixelFormat:", (void *)l_release_pf);
    cx_add_method(k, "copyCGLContextForPixelFormat:", (void *)l_copy_ctx);
    cx_add_method(k, "releaseCGLContext:", (void *)l_release_ctx);
    cx_add_method(k, "canDrawInCGLContext:pixelFormat:forLayerTime:displayTime:", (void *)l_can_draw);
    cx_add_method(k, "drawInCGLContext:pixelFormat:forLayerTime:displayTime:", (void *)l_draw_gl);
    cx_add_method(k, "isAsynchronous", (void *)l_async);
    cx_add_method(k, "asynchronous", (void *)l_async);
    cx_add_method(k, "setAsynchronous:", (void *)l_set_async);
    cx_add_method(k, "drawInContext:", (void *)l_draw_in_context);
    cx_add_cmethod(k, "alloc", (void *)l_alloc);
    cx_add_cmethod(k, "allocWithZone:", (void *)l_alloc_zone);
}
