/*
 * mOS libSystem — NSOpenGL (NSOpenGLPixelFormat, NSOpenGLContext, NSOpenGLView) e a CGL que esses apps importam.
 * Cada CGLContextObj tem um contexto do OpenGL por software (gl_ctx.c e vizinhos): 2.1 compat por padrão e
 * 4.1 core com kCGLPFAOpenGLProfile 3_2_Core/GL4_Core. O pixel format guarda os atributos pedidos e responde
 * getValues/CGLDescribePixelFormat com o que o renderizador de software tem; o contexto conta referências,
 * vira o current da thread (chave pthread, que o gl* também usa), tranca e destranca, guarda os parâmetros.
 * O framebuffer acompanha o tamanho da view (bounds × escala com wantsBestResolutionOpenGLSurface) ou o
 * kCGLCPSurfaceBackingSize; flushBuffer/CGLFlushDrawable trocam os buffers e copiam o quadro para um IOSurface
 * BGRA que vira o contents do layer da view (o compositor do QuartzCore desenha). CGLSetOffScreen copia para a
 * memória do app. CGLTexImageIOSurface2D cria a textura a partir dos pixels do IOSurface. Os pbuffers da CGL
 * (CGLCreatePBuffer/CGLSetPBuffer/CGLTexImagePBuffer) guardam RGBA8 por face e nível; CGLCopyContext copia os
 * grupos de glPushAttrib.
 * CGLChoosePixelFormat recusa só nos processos do Chromium/Electron: o caminho deles é o Metal/SwiftShader
 * (metal_gate.c), e o OpenGL por software seria mais lento que esse.
 * Registro: cx_appkit_nsopengl_init(), chamado no cx_appkit_input_init (appkit_input.c), junto do Postico.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
int pthread_key_create(unsigned long *k, void (*dtor)(void *));
void *pthread_getspecific(unsigned long k);
int pthread_setspecific(unsigned long k, const void *v);
void *pthread_self(void);

typedef struct { double x, y, w, h; } gl_rect_t;
/* OpenGL por software (gl_ctx.c, gl_tex.c) */
typedef struct gl_ctx gl_ctx_t;
gl_ctx_t *gl_ctx_create(gl_ctx_t *share, int core, int major, int minor, int w, int h, int depth, int stencil, int dbl, int alpha);
void gl_ctx_destroy(gl_ctx_t *C);
void gl_ctx_make_current(gl_ctx_t *C);
void gl_ctx_swap(gl_ctx_t *C);
void gl_ctx_read_bgra(gl_ctx_t *C, u8 *dst, u64 dbpr, int w, int h);
void gl_fb_resize(gl_ctx_t *C, int w, int h);
void gl_ctx_size(gl_ctx_t *C, int *w, int *h);
void gl_ctx_set_samples(gl_ctx_t *C, int n);
int gl_tex_from_surface(gl_ctx_t *C, u32 target, u32 ifmt, int w, int h, u32 fmt, u32 type, const u8 *base, u64 bpr);
void *IOSurfaceGetBaseAddress(void *s);
void *IOSurfaceGetBaseAddressOfPlane(void *s, u64 i);
u64 IOSurfaceGetBytesPerRow(void *s);
u64 IOSurfaceGetBytesPerRowOfPlane(void *s, u64 i);
u64 IOSurfaceGetWidth(void *s);
u64 IOSurfaceGetHeight(void *s);
int IOSurfaceLock(void *s, u32 opts, u32 *seed);
int IOSurfaceUnlock(void *s, u32 opts, u32 *seed);
void *IOSurfaceCreate(id props);
extern const void *kIOSurfaceWidth, *kIOSurfaceHeight, *kIOSurfaceBytesPerElement, *kIOSurfacePixelFormat;
id cx_num_i(i64 v);
u32 _dyld_image_count(void);
const char *_dyld_get_image_name(u32 i);
void objc_msgSend_stret(void);   /* NSRect (32 bytes) volta por ponteiro oculto: MSG0 leria o isa do buffer */
#define MSGR(T, obj, sel) ((T (*)(id, SEL))objc_msgSend_stret)((id)(obj), sel_registerName(sel))
typedef struct { double w, h; } gl_size_t;

#define K(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
K(NSOpenGLPixelFormat) K(NSOpenGLContext) K(NSOpenGLView)

/* ---- erros e atributos da CGL (CGLTypes.h); NSOpenGLPFA* tem os mesmos valores */
enum {
    kCGLNoError = 0, kCGLBadAttribute = 10000, kCGLBadProperty = 10001, kCGLBadPixelFormat = 10002,
    kCGLBadContext = 10004, kCGLBadValue = 10008, kCGLBadMatch = 10009, kCGLBadEnumeration = 10013,
    kCGLBadAddress = 10014, kCGLBadRendererInfo = 10012, kCGLBadState = 10016, kCGLBadAlloc = 10007,
};
enum {
    PFA_AllRenderers = 1, PFA_TripleBuffer = 3, PFA_DoubleBuffer = 5, PFA_Stereo = 6, PFA_AuxBuffers = 7,
    PFA_ColorSize = 8, PFA_AlphaSize = 11, PFA_DepthSize = 12, PFA_StencilSize = 13, PFA_AccumSize = 14,
    PFA_MinimumPolicy = 51, PFA_MaximumPolicy = 52, PFA_OffScreen = 53, PFA_FullScreen = 54, PFA_SampleBuffers = 55,
    PFA_Samples = 56, PFA_AuxDepthStencil = 57, PFA_ColorFloat = 58, PFA_Multisample = 59, PFA_Supersample = 60,
    PFA_SampleAlpha = 61, PFA_RendererID = 70, PFA_SingleRenderer = 71, PFA_NoRecovery = 72, PFA_Accelerated = 73,
    PFA_ClosestPolicy = 74, PFA_Robust = 75, PFA_BackingStore = 76, PFA_MPSafe = 78, PFA_Window = 80,
    PFA_MultiScreen = 81, PFA_Compliant = 83, PFA_ScreenMask = 84, PFA_PixelBuffer = 90, PFA_RemotePixelBuffer = 91,
    PFA_AllowOfflineRenderers = 96, PFA_AcceleratedCompute = 97, PFA_OpenGLProfile = 99, PFA_VirtualScreenCount = 128,
    PFA_SupportsAutomaticGraphicsSwitching = 101,
};
#define GL_RENDERER_SOFT 0x00020400u          /* kCGLRendererGenericFloatID: o renderizador genérico da Apple */
#define GL_PROFILE_LEGACY 0x1000

/* atributo com valor depois dele na lista */
static int pfa_has_value(u32 a) {
    switch (a) {
    case PFA_AuxBuffers: case PFA_ColorSize: case PFA_AlphaSize: case PFA_DepthSize: case PFA_StencilSize:
    case PFA_AccumSize: case PFA_SampleBuffers: case PFA_Samples: case PFA_RendererID: case PFA_ScreenMask:
    case PFA_OpenGLProfile: case PFA_VirtualScreenCount:
        return 1;
    default:
        return 0;
    }
}

/* ================================================================ CGLPixelFormatObj */
#define PIX_MAGIC 0x43474C50u   /* 'CGLP' */
#define PIX_NATTR 160
typedef struct {
    u32 magic;
    int refs;
    int set[PIX_NATTR];          /* 1 = o app pediu o atributo */
    int val[PIX_NATTR];          /* valor (ou 1 para os booleanos pedidos) */
} cgl_pix_t;
static cgl_pix_t *pix_of(void *p) { cgl_pix_t *x = p; return x && x->magic == PIX_MAGIC ? x : 0; }
/* atributos terminados em 0, no formato de NSOpenGLPixelFormatAttribute/CGLPixelFormatAttribute (u32) */
static cgl_pix_t *pix_new(const u32 *attrs) {
    cgl_pix_t *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->magic = PIX_MAGIC;
    p->refs = 1;
    for (int i = 0; attrs && attrs[i] && i < 256; i++) {
        u32 a = attrs[i];
        int v = 1;
        if (pfa_has_value(a)) v = (int)attrs[++i];
        if (a < PIX_NATTR) { p->set[a] = 1; p->val[a] = v; }
        if (pfa_has_value(a) && !attrs[i]) break;   /* lista terminou no lugar do valor */
    }
    return p;
}
/* o que o renderizador de software tem: cor 32 (24 + alfa 8), profundidade e stencil como pedidos, 1 tela virtual */
/* multiamostra: kCGLPFASamples > 1 com kCGLPFASampleBuffers (ou kCGLPFAMultisample); 2, 4 ou 8 amostras */
static int pix_samples(const cgl_pix_t *p) {
    int n = p->set[PFA_Samples] ? p->val[PFA_Samples] : 0;
    int sb = (p->set[PFA_SampleBuffers] && p->val[PFA_SampleBuffers] > 0) || p->set[PFA_Multisample];
    if (!sb || n < 2) return 0;
    return n <= 2 ? 2 : n <= 4 ? 4 : 8;
}
static int pix_value(const cgl_pix_t *p, u32 a) {
    int asked = a < PIX_NATTR && p->set[a], v = asked ? p->val[a] : 0;
    switch (a) {
    case PFA_Samples: return pix_samples(p);
    case PFA_SampleBuffers: return pix_samples(p) ? 1 : 0;
    case PFA_ColorSize: return asked && v > 0 ? (v > 32 ? 64 : 32) : 32;
    case PFA_AlphaSize: return asked ? (v > 8 ? 16 : 8) : 8;
    case PFA_DepthSize: return asked ? (v > 24 ? 32 : v > 16 ? 24 : v) : 0;
    case PFA_StencilSize: return asked ? (v > 0 ? 8 : 0) : 0;
    case PFA_AuxBuffers: case PFA_AccumSize: return asked ? v : 0;
    case PFA_RendererID: return GL_RENDERER_SOFT;
    case PFA_ScreenMask: return asked ? v : 1;
    case PFA_OpenGLProfile: return asked ? v : GL_PROFILE_LEGACY;
    case PFA_VirtualScreenCount: return 1;
    case PFA_Accelerated: case PFA_AcceleratedCompute: return 0;   /* software */
    case PFA_Window: case PFA_MPSafe: case PFA_Compliant: case PFA_SingleRenderer: case PFA_NoRecovery: return 1;
    default: return asked ? v : 0;
    }
}

void CGLReleasePixelFormat(void *pix);
static int is_chromium(void) {
    static int cached = -1;
    if (cached >= 0) return cached;
    cached = 0;
    u32 n = _dyld_image_count();
    for (u32 i = 0; i < n; i++) {
        const char *nm = _dyld_get_image_name(i);
        if (!nm) continue;
        static const char *fw[] = {"Electron Framework", "Chromium Framework", "Chromium Embedded Framework", "Google Chrome Framework", "Microsoft Edge Framework", 0};
        for (int k = 0; fw[k]; k++) {
            const char *a = nm;
            for (; *a; a++) { const char *x = a, *y = fw[k]; while (*x && *y && *x == *y) { x++; y++; } if (!*y) { cached = 1; return 1; } }
        }
    }
    return 0;
}
int CGLChoosePixelFormat(const int *attrs, void **pix, int *npix) {
    if (pix) *pix = 0;
    if (npix) *npix = 0;
    if (!pix || !npix) return kCGLBadAddress;
    if (is_chromium()) return kCGLBadPixelFormat;   /* ver o cabeçalho */
    cgl_pix_t *p = pix_new((const u32 *)attrs);
    if (!p) return kCGLBadAlloc;
    if (p->set[PFA_OpenGLProfile]) {
        int v = p->val[PFA_OpenGLProfile];
        if (v != GL_PROFILE_LEGACY && v != 0x3200 && v != 0x4100) { CGLReleasePixelFormat(p); return kCGLBadPixelFormat; }
    }
    if (p->set[PFA_Accelerated] && p->set[PFA_NoRecovery]) { /* pede hardware sem recuperação: o renderizador é de software */ }
    *pix = p;
    *npix = 1;
    return kCGLNoError;
}
int CGLDescribePixelFormat(void *pix, int vs, int attrib, int *value) {
    cgl_pix_t *p = pix_of(pix);
    if (!p) return kCGLBadPixelFormat;
    if (!value) return kCGLBadAddress;
    if (vs != 0) return kCGLBadValue;
    *value = pix_value(p, (u32)attrib);
    return kCGLNoError;
}
void *CGLRetainPixelFormat(void *pix) { cgl_pix_t *p = pix_of(pix); if (p) __atomic_add_fetch(&p->refs, 1, __ATOMIC_ACQ_REL); return pix; }
void CGLReleasePixelFormat(void *pix) {
    cgl_pix_t *p = pix_of(pix);
    if (p && __atomic_sub_fetch(&p->refs, 1, __ATOMIC_ACQ_REL) == 0) { p->magic = 0; free(p); }
}
int CGLDestroyPixelFormat(void *pix) { if (!pix_of(pix)) return kCGLBadPixelFormat; CGLReleasePixelFormat(pix); return kCGLNoError; }
unsigned CGLGetPixelFormatRetainCount(void *pix) { cgl_pix_t *p = pix_of(pix); return p ? (unsigned)p->refs : 0; }

/* ================================================================ CGLContextObj */
#define CTX_MAGIC 0x43474C43u   /* 'CGLC' */
#define CTX_NPARAM 512
typedef struct cgl_ctx {
    u32 magic;
    int refs;
    cgl_pix_t *pix;
    struct cgl_ctx *share;
    id view;                     /* NSView (fraca, como no Cocoa) */
    id owner;                    /* NSOpenGLContext que embrulha (fraco) */
    int params[CTX_NPARAM];      /* CGLContextParameter: só o primeiro valor de cada um */
    int enabled[CTX_NPARAM];     /* CGLContextEnable */
    int vscreen;
    void *lock_owner;
    int lock_depth;
    unsigned long flushes;
    gl_ctx_t *gl;
    id surf;                     /* IOSurface do último quadro apresentado */
    int sw, sh;
    void *off_base;              /* CGLSetOffScreen */
    int off_w, off_h, off_rb;
    int bsize[2];                /* kCGLCPSurfaceBackingSize */
    struct cgl_pb *pb;           /* CGLSetPBuffer: o drawable é o pbuffer (retido) */
    int pb_face, pb_level;
} cgl_ctx_t;
enum { kCGLCESurfaceBackingSize = 305, kCGLCPSwapRectangle = 200, kCGLCPSwapInterval = 222, kCGLCPSurfaceOrder = 235, kCGLCPSurfaceOpacity = 236,
       kCGLCPSurfaceBackingSize = 304, kCGLCPSurfaceSurfaceVolatile = 306, kCGLCPHasDrawable = 314,
       kCGLCPCurrentRendererID = 309, kCGLCPGPUVertexProcessing = 310, kCGLCPGPUFragmentProcessing = 311 };
static cgl_ctx_t *ctx_of(void *c) { cgl_ctx_t *x = c; return x && x->magic == CTX_MAGIC ? x : 0; }

static unsigned long g_cur_key;
static int g_cur_ready;
static void cur_init(void) {
    if (__atomic_load_n(&g_cur_ready, __ATOMIC_ACQUIRE)) return;
    unsigned long k = 0;
    if (pthread_key_create(&k, 0) == 0) { g_cur_key = k; __atomic_store_n(&g_cur_ready, 1, __ATOMIC_RELEASE); }
}

int CGLCreateContext(void *pix, void *share, void **ctx) {
    cgl_pix_t *p = pix_of(pix);
    if (!ctx) return kCGLBadAddress;
    *ctx = 0;
    if (!p) return kCGLBadPixelFormat;
    if (share && !ctx_of(share)) return kCGLBadContext;
    cgl_ctx_t *c = calloc(1, sizeof *c);
    if (!c) return kCGLBadState;
    c->magic = CTX_MAGIC;
    c->refs = 1;
    c->pix = CGLRetainPixelFormat(p);
    c->share = share;
    c->params[kCGLCPSwapInterval] = 0;
    c->params[kCGLCPSurfaceOpacity] = 1;
    c->params[kCGLCPSurfaceOrder] = 1;
    c->params[kCGLCPCurrentRendererID] = (int)GL_RENDERER_SOFT;
    int core = pix_value(p, PFA_OpenGLProfile) >= 0x3200;
    c->gl = gl_ctx_create(share ? ((cgl_ctx_t *)share)->gl : 0, core, core ? 4 : 2, 1, 1, 1, pix_value(p, PFA_DepthSize) > 0,
                          pix_value(p, PFA_StencilSize) > 0, p->set[PFA_DoubleBuffer] || p->set[PFA_TripleBuffer], 1);
    if (!c->gl) { CGLReleasePixelFormat(p); free(c); return kCGLBadAlloc; }
    if (pix_samples(p)) gl_ctx_set_samples(c->gl, pix_samples(p));
    *ctx = c;
    return kCGLNoError;
}
void *CGLGetCurrentContext(void) { cur_init(); return g_cur_ready ? pthread_getspecific(g_cur_key) : 0; }
int CGLSetCurrentContext(void *ctx) {
    if (ctx && !ctx_of(ctx)) return kCGLBadContext;
    cur_init();
    if (!g_cur_ready) return kCGLBadState;
    pthread_setspecific(g_cur_key, ctx);
    gl_ctx_make_current(ctx ? ((cgl_ctx_t *)ctx)->gl : 0);
    return kCGLNoError;
}
static void pb_detach(cgl_ctx_t *c);
static void pb_pull(cgl_ctx_t *c);
static void ctx_free(cgl_ctx_t *c) {
    pb_detach(c);
    if (CGLGetCurrentContext() == c) CGLSetCurrentContext(0);
    gl_ctx_destroy(c->gl);
    if (c->surf) objc_release(c->surf);
    CGLReleasePixelFormat(c->pix);
    c->magic = 0;
    free(c);
}
void *CGLRetainContext(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); if (c) __atomic_add_fetch(&c->refs, 1, __ATOMIC_ACQ_REL); return ctx; }
void CGLReleaseContext(void *ctx) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (c && __atomic_sub_fetch(&c->refs, 1, __ATOMIC_ACQ_REL) == 0) ctx_free(c);
}
int CGLDestroyContext(void *ctx) { if (!ctx_of(ctx)) return kCGLBadContext; CGLReleaseContext(ctx); return kCGLNoError; }
unsigned CGLGetContextRetainCount(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); return c ? (unsigned)c->refs : 0; }
void *CGLGetPixelFormat(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); return c ? c->pix : 0; }
void *CGLGetShareGroup(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); while (c && c->share && ctx_of(c->share)) c = c->share; return c; }
/* trava recursiva por thread, como a CGL */
int CGLLockContext(void *ctx) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    void *me = pthread_self();
    if (__atomic_load_n(&c->lock_owner, __ATOMIC_ACQUIRE) == me) { c->lock_depth++; return kCGLNoError; }
    for (;;) {
        void *expect = 0;
        if (__atomic_compare_exchange_n(&c->lock_owner, &expect, me, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) break;
        __builtin_ia32_pause();
    }
    c->lock_depth = 1;
    return kCGLNoError;
}
int CGLUnlockContext(void *ctx) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (__atomic_load_n(&c->lock_owner, __ATOMIC_ACQUIRE) != pthread_self()) return kCGLBadState;
    if (--c->lock_depth == 0) __atomic_store_n(&c->lock_owner, (void *)0, __ATOMIC_RELEASE);
    return kCGLNoError;
}
static void ctx_sync_size(cgl_ctx_t *c);
int CGLSetParameter(void *ctx, int pname, const int *params) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (!params) return kCGLBadAddress;
    if (pname < 0 || pname >= CTX_NPARAM) return kCGLBadEnumeration;
    if (pname == kCGLCPCurrentRendererID || pname == kCGLCPHasDrawable) return kCGLBadValue;   /* só leitura */
    c->params[pname] = params[0];
    if (pname == kCGLCPSurfaceBackingSize) { c->bsize[0] = params[0]; c->bsize[1] = params[1]; ctx_sync_size(c); }
    return kCGLNoError;
}
int CGLGetParameter(void *ctx, int pname, int *params) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (!params) return kCGLBadAddress;
    if (pname < 0 || pname >= CTX_NPARAM) return kCGLBadEnumeration;
    if (pname == kCGLCPHasDrawable) { params[0] = c->view != 0 || c->off_base != 0; return kCGLNoError; }
    if (pname == kCGLCPSurfaceBackingSize) { params[0] = c->bsize[0]; params[1] = c->bsize[1]; return kCGLNoError; }
    if (pname == kCGLCPGPUVertexProcessing || pname == kCGLCPGPUFragmentProcessing) { params[0] = 0; return kCGLNoError; }
    params[0] = c->params[pname];
    return kCGLNoError;
}
static void ctx_sync_size(cgl_ctx_t *c);
int CGLEnable(void *ctx, int pname) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (pname < 0 || pname >= CTX_NPARAM) return kCGLBadEnumeration;
    c->enabled[pname] = 1;
    if (pname == kCGLCESurfaceBackingSize) ctx_sync_size(c);
    return kCGLNoError;
}
int CGLDisable(void *ctx, int pname) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (pname < 0 || pname >= CTX_NPARAM) return kCGLBadEnumeration;
    c->enabled[pname] = 0;
    return kCGLNoError;
}
int CGLIsEnabled(void *ctx, int pname, int *enable) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (!enable) return kCGLBadAddress;
    if (pname < 0 || pname >= CTX_NPARAM) return kCGLBadEnumeration;
    *enable = c->enabled[pname];
    return kCGLNoError;
}
int CGLSetVirtualScreen(void *ctx, int vs) { cgl_ctx_t *c = ctx_of(ctx); if (!c) return kCGLBadContext; if (vs != 0) return kCGLBadValue; c->vscreen = vs; return kCGLNoError; }
int CGLGetVirtualScreen(void *ctx, int *vs) { cgl_ctx_t *c = ctx_of(ctx); if (!c) return kCGLBadContext; if (!vs) return kCGLBadAddress; *vs = c->vscreen; return kCGLNoError; }
/* tamanho do framebuffer: o da view (em pixels) ou o kCGLCPSurfaceBackingSize */
static char glv_best_key;
static void ctx_sync_size(cgl_ctx_t *c) {
    if (c->off_base || c->pb) return;
    int w = 0, h = 0;
    if (c->enabled[kCGLCESurfaceBackingSize]) { w = c->bsize[0]; h = c->bsize[1]; }
    if ((!w || !h) && c->view) {
        gl_rect_t b = MSGR(gl_rect_t, c->view, "bounds");
        double sc = 1;
        if (objc_getAssociatedObject(c->view, &glv_best_key)) {
            id win = MSG0(id, c->view, "window");
            double f = win ? MSG0(double, win, "backingScaleFactor") : 1;
            if (f > 0) sc = f;
        }
        w = (int)(b.w * sc + 0.5);
        h = (int)(b.h * sc + 0.5);
    }
    if (w > 0 && h > 0) gl_fb_resize(c->gl, w, h);
}
static void present_view(cgl_ctx_t *c) {
    int w, h;
    gl_ctx_size(c->gl, &w, &h);
    if (!c->surf || c->sw != w || c->sh != h) {
        if (c->surf) objc_release(c->surf);
        id keys[4] = {(id)kIOSurfaceWidth, (id)kIOSurfaceHeight, (id)kIOSurfaceBytesPerElement, (id)kIOSurfacePixelFormat};
        id vals[4] = {cx_num_i(w), cx_num_i(h), cx_num_i(4), cx_num_i(0x42475241 /* 'BGRA' */)};
        id d = MSG(id, (id)cx_class_named("NSDictionary"), "dictionaryWithObjects:forKeys:count:", vals, keys, (u64)4);
        for (int i = 0; i < 4; i++) objc_release(vals[i]);
        c->surf = (id)IOSurfaceCreate(d);
        c->sw = w;
        c->sh = h;
        if (!c->surf) return;
    }
    IOSurfaceLock(c->surf, 0, 0);
    gl_ctx_read_bgra(c->gl, IOSurfaceGetBaseAddress(c->surf), IOSurfaceGetBytesPerRow(c->surf), w, h);
    IOSurfaceUnlock(c->surf, 0, 0);
    if (!MSG0(BOOL, c->view, "wantsLayer")) MSG(void, c->view, "setWantsLayer:", (BOOL)1);
    id layer = MSG0(id, c->view, "layer");
    if (layer) {
        MSG(void, layer, "setContents:", c->surf);
        MSG(void, layer, "setOpaque:", (BOOL)(c->params[kCGLCPSurfaceOpacity] != 0));
    }
}
int CGLFlushDrawable(void *ctx) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    c->flushes++;
    gl_ctx_swap(c->gl);
    if (c->off_base) {
        int w, h;
        gl_ctx_size(c->gl, &w, &h);
        gl_ctx_read_bgra(c->gl, c->off_base, (u64)c->off_rb, w < c->off_w ? w : c->off_w, h < c->off_h ? h : c->off_h);
    } else if (c->pb) pb_pull(c);
    else if (c->view) present_view(c);
    return kCGLNoError;
}
int CGLUpdateContext(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); if (!c) return kCGLBadContext; ctx_sync_size(c); return kCGLNoError; }
int CGLClearDrawable(void *ctx) { cgl_ctx_t *c = ctx_of(ctx); if (!c) return kCGLBadContext; pb_detach(c); c->view = 0; c->off_base = 0; return kCGLNoError; }
int CGLSetOffScreen(void *ctx, int w, int h, int rowbytes, void *base) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (w <= 0 || h <= 0 || rowbytes < w * 4 || !base) return kCGLBadValue;
    pb_detach(c);
    c->off_base = base;
    c->off_w = w;
    c->off_h = h;
    c->off_rb = rowbytes;
    c->view = 0;
    gl_fb_resize(c->gl, w, h);
    return kCGLNoError;
}
int CGLGetOffScreen(void *ctx, int *w, int *h, int *rowbytes, void **base) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (w) *w = c->off_w;
    if (h) *h = c->off_h;
    if (rowbytes) *rowbytes = c->off_rb;
    if (base) *base = c->off_base;
    return kCGLNoError;
}
/* tela cheia de CGL (obsoleta desde o 10.7): o macOS atual também recusa */
int CGLSetFullScreen(void *ctx) { return ctx_of(ctx) ? kCGLBadMatch : kCGLBadContext; }
int CGLSetFullScreenOnDisplay(void *ctx, u32 mask) { (void)mask; return ctx_of(ctx) ? kCGLBadMatch : kCGLBadContext; }
/* IOSurface como textura (GL_TEXTURE_RECTANGLE normalmente): os pixels do plano viram a imagem do nível 0 */
int CGLTexImageIOSurface2D(void *ctx, u32 target, u32 ifmt, int w, int h, u32 fmt, u32 type, void *surf, u32 plane) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (!surf) return kCGLBadAddress;
    const u8 *base = plane ? IOSurfaceGetBaseAddressOfPlane(surf, plane) : IOSurfaceGetBaseAddress(surf);
    u64 bpr = plane ? IOSurfaceGetBytesPerRowOfPlane(surf, plane) : IOSurfaceGetBytesPerRow(surf);
    if (!base) return kCGLBadValue;
    if ((u64)w > IOSurfaceGetWidth(surf) || (u64)h > IOSurfaceGetHeight(surf)) return kCGLBadValue;
    IOSurfaceLock(surf, 1, 0);
    int r = gl_tex_from_surface(c->gl, target, ifmt, w, h, fmt, type, base, bpr);
    IOSurfaceUnlock(surf, 1, 0);
    return r ? kCGLNoError : kCGLBadValue;
}
/* ================================================================ CGLPBufferObj (CGL.h, obsoleto desde o 10.7) */
/* O pbuffer guarda RGBA8 por face e nível, com a linha 0 embaixo. Com CGLSetPBuffer ele vira o drawable do
   contexto: o framebuffer padrão assume o tamanho do nível e recebe o conteúdo; o que se desenha volta para o
   pbuffer quando ele sai do contexto (outro drawable, CGLClearDrawable, contexto liberado), no CGLFlushDrawable e
   antes do CGLTexImagePBuffer. Um pbuffer fica em um contexto por vez (o último CGLSetPBuffer ganha). */
enum { PB_TEX_2D = 0x0DE1, PB_TEX_RECT = 0x84F5, PB_TEX_CUBE = 0x8513, PB_CUBE_PX = 0x8515, PB_RGB = 0x1907, PB_RGBA = 0x1908,
       PB_FRONT = 0x0404, PB_BACK = 0x0405, PB_FRONT_LEFT = 0x0400, PB_BACK_LEFT = 0x0402, PB_UBYTE = 0x1401, PB_MAXDIM = 16384 };
#define PB_MAGIC 0x43474C50u   /* 'CGLP' */
typedef struct cgl_pb {
    u32 magic;
    int refs;
    int w, h, maxl, nfaces;
    u32 target, ifmt;
    u8 *img[6][16];
    cgl_ctx_t *att;              /* contexto em que está (fraco: o contexto retém o pbuffer) */
} cgl_pb_t;
static cgl_pb_t *pb_of(void *p) { cgl_pb_t *x = p; return x && x->magic == PB_MAGIC ? x : 0; }
static int pb_lw(const cgl_pb_t *p, int l) { int v = p->w >> l; return v < 1 ? 1 : v; }
static int pb_lh(const cgl_pb_t *p, int l) { int v = p->h >> l; return v < 1 ? 1 : v; }
void gl_ctx_fb_rgba(gl_ctx_t *C, u8 *pix, int w, int h, int to_fb);
int gl_tex_image2d_raw(gl_ctx_t *C, u32 target, int lvl, u32 ifmt, int w, int h, u32 fmt, u32 type, const void *px);
void gl_ctx_copy_attrib(gl_ctx_t *dst, const gl_ctx_t *src, u32 mask);
/* o que o contexto desenhou volta para a face/nível do pbuffer */
static void pb_pull(cgl_ctx_t *c) {
    cgl_pb_t *p = c->pb;
    if (!p) return;
    u8 *img = p->img[c->pb_face][c->pb_level];
    if (img) gl_ctx_fb_rgba(c->gl, img, pb_lw(p, c->pb_level), pb_lh(p, c->pb_level), 0);
}
void CGLReleasePBuffer(void *pb);
static void pb_detach(cgl_ctx_t *c) {
    cgl_pb_t *p = c->pb;
    if (!p) return;
    pb_pull(c);
    if (p->att == c) p->att = 0;
    c->pb = 0;
    CGLReleasePBuffer(p);
}
static int pow2(int v) { return v > 0 && !(v & (v - 1)); }
int CGLCreatePBuffer(int w, int h, u32 target, u32 ifmt, int max_level, void **pbuffer) {
    if (!pbuffer) return kCGLBadAddress;
    *pbuffer = 0;
    if (target != PB_TEX_2D && target != PB_TEX_RECT && target != PB_TEX_CUBE) return kCGLBadValue;
    if (ifmt != PB_RGB && ifmt != PB_RGBA) return kCGLBadValue;
    if (w <= 0 || h <= 0 || w > PB_MAXDIM || h > PB_MAXDIM || max_level < 0) return kCGLBadValue;
    /* como no NSOpenGLPixelBuffer: 2D e cubo em potência de 2, cubo quadrado, retângulo sem mipmap */
    if (target != PB_TEX_RECT && (!pow2(w) || !pow2(h))) return kCGLBadValue;
    if (target == PB_TEX_CUBE && w != h) return kCGLBadValue;
    int top = 0;
    for (int m = w > h ? w : h; m > 1; m >>= 1) top++;
    if (max_level > top || (target == PB_TEX_RECT && max_level)) return kCGLBadValue;
    cgl_pb_t *p = calloc(1, sizeof *p);
    if (!p) return kCGLBadAlloc;
    p->magic = PB_MAGIC;
    p->refs = 1;
    p->w = w; p->h = h; p->maxl = max_level; p->target = target; p->ifmt = ifmt;
    p->nfaces = target == PB_TEX_CUBE ? 6 : 1;
    for (int f = 0; f < p->nfaces; f++)
        for (int l = 0; l <= max_level; l++) {
            p->img[f][l] = calloc((size_t)pb_lw(p, l) * pb_lh(p, l), 4);
            if (!p->img[f][l]) { p->refs = 0; for (int a = 0; a < 6; a++) for (int b = 0; b < 16; b++) free(p->img[a][b]); free(p); return kCGLBadAlloc; }
        }
    *pbuffer = p;
    return kCGLNoError;
}
int CGLDescribePBuffer(void *pb, int *w, int *h, u32 *target, u32 *ifmt, int *mipmap) {
    cgl_pb_t *p = pb_of(pb);
    if (!p) return kCGLBadAddress;
    if (w) *w = p->w;
    if (h) *h = p->h;
    if (target) *target = p->target;
    if (ifmt) *ifmt = p->ifmt;
    if (mipmap) *mipmap = p->maxl;
    return kCGLNoError;
}
void *CGLRetainPBuffer(void *pb) { cgl_pb_t *p = pb_of(pb); if (p) __atomic_add_fetch(&p->refs, 1, __ATOMIC_ACQ_REL); return pb; }
void CGLReleasePBuffer(void *pb) {
    cgl_pb_t *p = pb_of(pb);
    if (!p || __atomic_sub_fetch(&p->refs, 1, __ATOMIC_ACQ_REL) != 0) return;
    p->magic = 0;
    for (int f = 0; f < 6; f++) for (int l = 0; l < 16; l++) free(p->img[f][l]);
    free(p);
}
int CGLDestroyPBuffer(void *pb) { if (!pb_of(pb)) return kCGLBadAddress; CGLReleasePBuffer(pb); return kCGLNoError; }
unsigned CGLGetPBufferRetainCount(void *pb) { cgl_pb_t *p = pb_of(pb); return p ? (unsigned)p->refs : 0; }
int CGLSetPBuffer(void *ctx, void *pb, u32 face, int level, int screen) {
    cgl_ctx_t *c = ctx_of(ctx);
    cgl_pb_t *p = pb_of(pb);
    if (!c) return kCGLBadContext;
    if (!p) return kCGLBadAddress;
    int fi = 0;
    if (p->target == PB_TEX_CUBE) {
        if (face < PB_CUBE_PX || face > PB_CUBE_PX + 5) return kCGLBadValue;
        fi = (int)(face - PB_CUBE_PX);
    } else if (face) return kCGLBadValue;
    if (level < 0 || level > p->maxl || screen != 0) return kCGLBadValue;
    CGLRetainPBuffer(p);
    pb_detach(c);
    if (p->att && p->att != c) pb_detach(p->att);   /* sai do contexto anterior com o que ele desenhou */
    c->view = 0;
    c->off_base = 0;
    c->pb = p;
    c->pb_face = fi;
    c->pb_level = level;
    p->att = c;
    int w = pb_lw(p, level), h = pb_lh(p, level);
    gl_fb_resize(c->gl, w, h);
    gl_ctx_fb_rgba(c->gl, p->img[fi][level], w, h, 1);
    return kCGLNoError;
}
int CGLGetPBuffer(void *ctx, void **pb, u32 *face, int *level, int *screen) {
    cgl_ctx_t *c = ctx_of(ctx);
    if (!c) return kCGLBadContext;
    if (pb) *pb = c->pb;
    if (face) *face = c->pb && c->pb->target == PB_TEX_CUBE ? PB_CUBE_PX + (u32)c->pb_face : 0;
    if (level) *level = c->pb ? c->pb_level : 0;
    if (screen) *screen = 0;
    return kCGLNoError;
}
/* a textura vinculada ao alvo do pbuffer no contexto recebe todos os níveis (e faces) do pbuffer */
int CGLTexImagePBuffer(void *ctx, void *pb, u32 source) {
    cgl_ctx_t *c = ctx_of(ctx);
    cgl_pb_t *p = pb_of(pb);
    if (!c) return kCGLBadContext;
    if (!p) return kCGLBadAddress;
    if (source != PB_FRONT && source != PB_BACK && source != PB_FRONT_LEFT && source != PB_BACK_LEFT) return kCGLBadValue;
    if (p->att) pb_pull(p->att);
    cgl_ctx_t *cur = ctx_of(CGLGetCurrentContext());
    int ok = 1;
    for (int f = 0; f < p->nfaces && ok; f++)
        for (int l = 0; l <= p->maxl && ok; l++)
            ok = gl_tex_image2d_raw(c->gl, p->nfaces == 6 ? PB_CUBE_PX + (u32)f : p->target, l, p->ifmt, pb_lw(p, l), pb_lh(p, l),
                                    PB_RGBA, PB_UBYTE, p->img[f][l]);
    gl_ctx_make_current(cur ? cur->gl : 0);
    return ok ? kCGLNoError : kCGLBadMatch;
}
/* os grupos de estado de glPushAttrib (mask) de src vão para dst */
int CGLCopyContext(void *src, void *dst, u32 mask) {
    cgl_ctx_t *s = ctx_of(src), *d = ctx_of(dst);
    if (!s || !d) return kCGLBadContext;
    gl_ctx_copy_attrib(d->gl, s->gl, mask);
    return kCGLNoError;
}
void CGLGetVersion(int *major, int *minor) { if (major) *major = 1; if (minor) *minor = 2; }
/* opções globais: kCGLGOFormatCacheSize (501) .. kCGLGOUseBuildCache (506), as mesmas do NSOpenGLGlobalOption */
static int g_opts[8] = {0, 5};
static int gopt_ok(int opt) { return opt >= 501 && opt <= 507; }
int CGLSetOption(int opt, int val) {
    if (!gopt_ok(opt)) return kCGLBadEnumeration;
    if (opt == 502 || opt == 504) return kCGLNoError; /* limpar cache / reiniciar: não há cache de formatos nem renderers carregados */
    g_opts[opt - 500] = val;
    return kCGLNoError;
}
int CGLGetOption(int opt, int *val) {
    if (!gopt_ok(opt)) return kCGLBadEnumeration;
    if (!val) return kCGLBadAddress;
    *val = g_opts[opt - 500];
    return kCGLNoError;
}
int CGLSetGlobalOption(int opt, const int *val) { return val ? CGLSetOption(opt, *val) : kCGLBadAddress; }
int CGLGetGlobalOption(int opt, int *val) { return CGLGetOption(opt, val); }
void NSOpenGLSetOption(int opt, int val) { CGLSetOption(opt, val); }
void NSOpenGLGetOption(int opt, int *val) { if (CGLGetOption(opt, val) != kCGLNoError && val) *val = 0; }
void NSOpenGLGetVersion(int *major, int *minor) { CGLGetVersion(major, minor); }
const char *CGLErrorString(int err) {
    switch (err) {
    case kCGLNoError: return "no error";
    case kCGLBadAttribute: return "invalid pixel format attribute";
    case kCGLBadProperty: return "invalid renderer property";
    case kCGLBadPixelFormat: return "invalid pixel format";
    case kCGLBadContext: return "invalid context";
    case kCGLBadValue: return "invalid numerical value";
    case kCGLBadMatch: return "invalid share context";
    case kCGLBadEnumeration: return "invalid enumerant";
    case kCGLBadAddress: return "invalid memory address";
    case kCGLBadRendererInfo: return "invalid renderer information";
    case kCGLBadState: return "invalid state";
    default: return "unknown error";
    }
}
/* informação de renderizador: um, o genérico de software */
#define RI_MAGIC 0x43474C52u
typedef struct { u32 magic; } cgl_ri_t;
int CGLQueryRendererInfo(u32 mask, void **rend, int *nrend) {
    (void)mask;
    if (!rend || !nrend) return kCGLBadAddress;
    cgl_ri_t *r = calloc(1, sizeof *r);
    if (!r) return kCGLBadState;
    r->magic = RI_MAGIC;
    *rend = r;
    *nrend = 1;
    return kCGLNoError;
}
int CGLDestroyRendererInfo(void *rend) { cgl_ri_t *r = rend; if (!r || r->magic != RI_MAGIC) return kCGLBadRendererInfo; r->magic = 0; free(r); return kCGLNoError; }
enum { kCGLRPOffScreen = 53, kCGLRPFullScreen = 54, kCGLRPRendererID = 70, kCGLRPAccelerated = 73, kCGLRPRobust = 75,
       kCGLRPBackingStore = 76, kCGLRPMPSafe = 78, kCGLRPWindow = 80, kCGLRPMultiScreen = 81, kCGLRPCompliant = 83,
       kCGLRPDisplayMask = 84, kCGLRPVideoMemoryMegabytes = 131, kCGLRPTextureMemoryMegabytes = 132,
       kCGLRPRendererCount = 128, kCGLRPOnline = 129, kCGLRPMajorGLVersion = 133 };
int CGLDescribeRenderer(void *rend, int idx, int prop, int *value) {
    cgl_ri_t *r = rend;
    if (!r || r->magic != RI_MAGIC) return kCGLBadRendererInfo;
    if (idx != 0) return kCGLBadValue;
    if (!value) return kCGLBadAddress;
    switch (prop) {
    case kCGLRPRendererID: *value = (int)GL_RENDERER_SOFT; break;
    case kCGLRPRendererCount: case kCGLRPOnline: case kCGLRPWindow: case kCGLRPMPSafe: case kCGLRPCompliant:
    case kCGLRPBackingStore: case kCGLRPDisplayMask: *value = 1; break;
    case kCGLRPMajorGLVersion: *value = 4; break;
    case kCGLRPVideoMemoryMegabytes: case kCGLRPTextureMemoryMegabytes: *value = 256; break;
    case kCGLRPAccelerated: case kCGLRPOffScreen: case kCGLRPFullScreen: case kCGLRPRobust: case kCGLRPMultiScreen: *value = 0; break;
    default: return kCGLBadProperty;
    }
    return kCGLNoError;
}

/* ================================================================ objetos ObjC: ponteiro C num valor associado */
static char gl_obj_key, gl_fmt_key;
static void *gl_get(id o) { id v = o ? objc_getAssociatedObject(o, &gl_obj_key) : 0; return v ? MSG0(void *, v, "pointerValue") : 0; }
static void gl_set(id o, void *p) {
    id v = p ? MSG(id, (id)cx_class_named("NSValue"), "valueWithPointer:", p) : 0;
    objc_setAssociatedObject(o, &gl_obj_key, v, 1);
}
static void super_dealloc(id self, const char *cls) {
    ((void (*)(id, SEL))class_getMethodImplementation(cx_class_named(cls), sel_registerName("dealloc")))(self, sel_registerName("dealloc"));
}

/* ---- NSOpenGLPixelFormat */
static id pf_init_attrs(id self, SEL c, const u32 *attrs) {
    (void)c;
    self = ((id (*)(id, SEL))class_getMethodImplementation(cx_class_named("NSObject"), sel_registerName("init")))(self, sel_registerName("init"));
    if (!self) return 0;
    cgl_pix_t *p = pix_new(attrs);
    if (!p) { objc_release(self); return 0; }
    gl_set(self, p);
    return self;
}
static id pf_init(id self, SEL c) {
    static const u32 dflt[] = {PFA_DoubleBuffer, PFA_ColorSize, 24, PFA_DepthSize, 16, 0};
    return pf_init_attrs(self, c, dflt);
}
static id pf_init_cgl(id self, SEL c, void *pix) {
    (void)c;
    if (!pix_of(pix)) { objc_release(self); return 0; }
    self = ((id (*)(id, SEL))class_getMethodImplementation(cx_class_named("NSObject"), sel_registerName("init")))(self, sel_registerName("init"));
    if (self) gl_set(self, CGLRetainPixelFormat(pix));
    return self;
}
static void *pf_cgl(id self, SEL c) { (void)c; return gl_get(self); }
static void pf_get_values(id self, SEL c, int *vals, u32 attr, int vs) {
    (void)c;
    if (vals) CGLDescribePixelFormat(gl_get(self), vs, (int)attr, vals);
}
static i64 pf_nscreens(id self, SEL c) { (void)c; int v = 0; CGLDescribePixelFormat(gl_get(self), 0, PFA_VirtualScreenCount, &v); return v; }
static void pf_dealloc(id self, SEL c) {
    (void)c;
    CGLReleasePixelFormat(gl_get(self));
    gl_set(self, 0);
    super_dealloc(self, "NSObject");
}

/* ---- NSOpenGLContext */
static id ctx_init_fmt(id self, SEL c, id fmt, id share) {
    (void)c;
    void *pix = fmt ? gl_get(fmt) : 0, *sh = share ? gl_get(share) : 0, *ctx = 0;
    if (CGLCreateContext(pix, sh, &ctx) != kCGLNoError) { objc_release(self); return 0; }
    self = ((id (*)(id, SEL))class_getMethodImplementation(cx_class_named("NSObject"), sel_registerName("init")))(self, sel_registerName("init"));
    if (!self) { CGLReleaseContext(ctx); return 0; }
    ctx_of(ctx)->owner = self;
    gl_set(self, ctx);
    objc_setAssociatedObject(self, &gl_fmt_key, fmt, 1);   /* pixelFormat retido */
    return self;
}
static id ctx_init_cgl(id self, SEL c, void *cgl) {
    (void)c;
    cgl_ctx_t *x = ctx_of(cgl);
    if (!x) { objc_release(self); return 0; }
    self = ((id (*)(id, SEL))class_getMethodImplementation(cx_class_named("NSObject"), sel_registerName("init")))(self, sel_registerName("init"));
    if (!self) return 0;
    CGLRetainContext(x);
    if (!x->owner) x->owner = self;
    gl_set(self, x);
    return self;
}
static void *ctx_cgl(id self, SEL c) { (void)c; return gl_get(self); }
static id ctx_pixel_format(id self, SEL c) {
    (void)c;
    id f = objc_getAssociatedObject(self, &gl_fmt_key);
    if (f) return f;
    cgl_ctx_t *x = ctx_of(gl_get(self));
    if (!x) return 0;
    f = MSG(id, MSG0(id, (id)&NSOpenGLPixelFormat_c, "alloc"), "initWithCGLPixelFormatObj:", (void *)x->pix);
    objc_setAssociatedObject(self, &gl_fmt_key, f, 1);
    objc_release(f);
    return f;
}
static void ctx_make_current(id self, SEL c) { (void)c; CGLSetCurrentContext(gl_get(self)); }
static id ctx_current(id cls, SEL c) {
    (void)cls; (void)c;
    cgl_ctx_t *x = ctx_of(CGLGetCurrentContext());
    return x ? x->owner : 0;
}
static void ctx_clear_current(id cls, SEL c) { (void)cls; (void)c; CGLSetCurrentContext(0); }
static void ctx_flush(id self, SEL c) { (void)c; CGLFlushDrawable(gl_get(self)); }
static void ctx_set_view(id self, SEL c, id v) {
    (void)c;
    cgl_ctx_t *x = ctx_of(gl_get(self));
    if (x) { pb_detach(x); x->view = v; x->off_base = 0; ctx_sync_size(x); }
}
static id ctx_view(id self, SEL c) { (void)c; cgl_ctx_t *x = ctx_of(gl_get(self)); return x ? x->view : 0; }
static void ctx_clear_drawable(id self, SEL c) { (void)c; CGLClearDrawable(gl_get(self)); }
static void ctx_update(id self, SEL c) { (void)c; CGLUpdateContext(gl_get(self)); }
static void ctx_set_values(id self, SEL c, const int *vals, i64 param) { (void)c; CGLSetParameter(gl_get(self), (int)param, vals); }
static void ctx_get_values(id self, SEL c, int *vals, i64 param) { (void)c; CGLGetParameter(gl_get(self), (int)param, vals); }
static void ctx_lock(id self, SEL c) { (void)c; CGLLockContext(gl_get(self)); }
static void ctx_unlock(id self, SEL c) { (void)c; CGLUnlockContext(gl_get(self)); }
static i64 ctx_vscreen(id self, SEL c) { (void)c; int v = 0; CGLGetVirtualScreen(gl_get(self), &v); return v; }
static void ctx_set_vscreen(id self, SEL c, i64 v) { (void)c; CGLSetVirtualScreen(gl_get(self), (int)v); }
static void ctx_dealloc(id self, SEL c) {
    (void)c;
    cgl_ctx_t *x = ctx_of(gl_get(self));
    if (x && x->owner == self) x->owner = 0;
    CGLReleaseContext(x);
    gl_set(self, 0);
    objc_setAssociatedObject(self, &gl_fmt_key, 0, 1);
    super_dealloc(self, "NSObject");
}

/* ---- NSOpenGLView: pixel format e contexto preguiçosos, prepareOpenGL uma vez antes do primeiro desenho */
static char glv_fmt_key, glv_ctx_key, glv_prep_key;
static id glv_default_fmt(id cls, SEL c) {
    (void)cls; (void)c;
    return objc_autorelease(MSG0(id, MSG0(id, (id)&NSOpenGLPixelFormat_c, "alloc"), "init"));
}
static id glv_init_fmt(id self, SEL c, gl_rect_t f, id fmt) {
    (void)c;
    self = ((id (*)(id, SEL, gl_rect_t))class_getMethodImplementation(cx_class_named("NSView"), sel_registerName("initWithFrame:")))(self, sel_registerName("initWithFrame:"), f);
    if (self && fmt) objc_setAssociatedObject(self, &glv_fmt_key, fmt, 1);
    return self;
}
static id glv_init(id self, SEL c, gl_rect_t f) { (void)c; return glv_init_fmt(self, 0, f, 0); }
static id glv_fmt(id self, SEL c) {
    (void)c;
    id f = objc_getAssociatedObject(self, &glv_fmt_key);
    if (!f) {
        f = MSG0(id, (id)self->isa, "defaultPixelFormat");
        if (f) objc_setAssociatedObject(self, &glv_fmt_key, f, 1);
    }
    return f;
}
static void glv_set_fmt(id self, SEL c, id f) { (void)c; objc_setAssociatedObject(self, &glv_fmt_key, f, 1); }
static id glv_ctx(id self, SEL c) {
    (void)c;
    id x = objc_getAssociatedObject(self, &glv_ctx_key);
    if (!x) {
        x = MSG(id, MSG0(id, (id)&NSOpenGLContext_c, "alloc"), "initWithFormat:shareContext:", glv_fmt(self, 0), (id)0);
        if (!x) return 0;
        objc_setAssociatedObject(self, &glv_ctx_key, x, 1);
        objc_release(x);
        MSG(void, x, "setView:", self);
    }
    return x;
}
static void glv_set_ctx(id self, SEL c, id x) {
    (void)c;
    objc_setAssociatedObject(self, &glv_ctx_key, x, 1);
    if (x) MSG(void, x, "setView:", self);
}
static void glv_clear_ctx(id self, SEL c) {
    (void)c;
    id x = objc_getAssociatedObject(self, &glv_ctx_key);
    if (x) MSG0(void, x, "clearDrawable");
    objc_setAssociatedObject(self, &glv_ctx_key, 0, 1);
}
static void glv_noop(id self, SEL c) { (void)self; (void)c; }
static void glv_update(id self, SEL c) { (void)c; id x = objc_getAssociatedObject(self, &glv_ctx_key); if (x) MSG0(void, x, "update"); }
static void glv_prepare_once(id self) {
    if (objc_getAssociatedObject(self, &glv_prep_key)) return;
    objc_setAssociatedObject(self, &glv_prep_key, (id)cx_class_named("NSObject"), 0);   /* marca: já preparado */
    id x = glv_ctx(self, 0);
    if (x) MSG0(void, x, "makeCurrentContext");
    MSG0(void, self, "prepareOpenGL");
}
void NSRectFill(gl_rect_t r);
static void glv_draw(id self, SEL c, gl_rect_t r) {
    (void)c; (void)r;
    glv_prepare_once(self);
    /* o app que não desenha no drawRect: vê a superfície GL limpa; depois do primeiro flush o layer já tem o quadro */
    id x = objc_getAssociatedObject(self, &glv_ctx_key);
    cgl_ctx_t *cx = x ? ctx_of(gl_get(x)) : 0;
    if (cx && cx->flushes) return;
    id black = MSG(id, (id)cx_class_named("NSColor"), "colorWithCalibratedWhite:alpha:", 0.0, 1.0);
    if (black) MSG0(void, black, "setFill");
    NSRectFill(MSGR(gl_rect_t, self, "bounds"));
}
/* mudou o tamanho: o contexto se atualiza e o app recebe reshape (prepareOpenGL antes, uma vez) */
static void glv_set_frame_size(id self, SEL c, gl_size_t z) {
    (void)c;
    ((void (*)(id, SEL, gl_size_t))class_getMethodImplementation(cx_class_named("NSView"), sel_registerName("setFrameSize:")))(self, sel_registerName("setFrameSize:"), z);
    glv_prepare_once(self);
    glv_update(self, 0);
    MSG0(void, self, "reshape");
}
static BOOL glv_yes(id s, SEL c) { (void)s; (void)c; return 1; }
static BOOL glv_wants_best(id self, SEL c) { (void)c; return objc_getAssociatedObject(self, &glv_best_key) != 0; }
static void glv_set_wants_best(id self, SEL c, BOOL b) { (void)c; objc_setAssociatedObject(self, &glv_best_key, b ? (id)cx_class_named("NSObject") : 0, 0); }

void cx_appkit_nsopengl_init(void) {
    cx_class_t *ob = cx_class_named("NSObject"), *nv = cx_class_named("NSView");
    if (!ob || !nv) return;
    if (!NSOpenGLPixelFormat_c.vtable) cx_define_class(&NSOpenGLPixelFormat_c, &NSOpenGLPixelFormat_m, "NSOpenGLPixelFormat", ob, 8);
    cx_add_method(&NSOpenGLPixelFormat_c, "init", (void *)pf_init);
    cx_add_method(&NSOpenGLPixelFormat_c, "initWithAttributes:", (void *)pf_init_attrs);
    cx_add_method(&NSOpenGLPixelFormat_c, "initWithCGLPixelFormatObj:", (void *)pf_init_cgl);
    cx_add_method(&NSOpenGLPixelFormat_c, "CGLPixelFormatObj", (void *)pf_cgl);
    cx_add_method(&NSOpenGLPixelFormat_c, "getValues:forAttribute:forVirtualScreen:", (void *)pf_get_values);
    cx_add_method(&NSOpenGLPixelFormat_c, "numberOfVirtualScreens", (void *)pf_nscreens);
    cx_add_method(&NSOpenGLPixelFormat_c, "dealloc", (void *)pf_dealloc);

    if (!NSOpenGLContext_c.vtable) cx_define_class(&NSOpenGLContext_c, &NSOpenGLContext_m, "NSOpenGLContext", ob, 8);
    cx_add_method(&NSOpenGLContext_c, "initWithFormat:shareContext:", (void *)ctx_init_fmt);
    cx_add_method(&NSOpenGLContext_c, "initWithCGLContextObj:", (void *)ctx_init_cgl);
    cx_add_method(&NSOpenGLContext_c, "CGLContextObj", (void *)ctx_cgl);
    cx_add_method(&NSOpenGLContext_c, "pixelFormat", (void *)ctx_pixel_format);
    cx_add_method(&NSOpenGLContext_c, "makeCurrentContext", (void *)ctx_make_current);
    cx_add_cmethod(&NSOpenGLContext_c, "currentContext", (void *)ctx_current);
    cx_add_cmethod(&NSOpenGLContext_c, "clearCurrentContext", (void *)ctx_clear_current);
    cx_add_method(&NSOpenGLContext_c, "flushBuffer", (void *)ctx_flush);
    cx_add_method(&NSOpenGLContext_c, "setView:", (void *)ctx_set_view);
    cx_add_method(&NSOpenGLContext_c, "view", (void *)ctx_view);
    cx_add_method(&NSOpenGLContext_c, "clearDrawable", (void *)ctx_clear_drawable);
    cx_add_method(&NSOpenGLContext_c, "update", (void *)ctx_update);
    cx_add_method(&NSOpenGLContext_c, "setValues:forParameter:", (void *)ctx_set_values);
    cx_add_method(&NSOpenGLContext_c, "getValues:forParameter:", (void *)ctx_get_values);
    cx_add_method(&NSOpenGLContext_c, "lock", (void *)ctx_lock);
    cx_add_method(&NSOpenGLContext_c, "unlock", (void *)ctx_unlock);
    cx_add_method(&NSOpenGLContext_c, "currentVirtualScreen", (void *)ctx_vscreen);
    cx_add_method(&NSOpenGLContext_c, "setCurrentVirtualScreen:", (void *)ctx_set_vscreen);
    cx_add_method(&NSOpenGLContext_c, "dealloc", (void *)ctx_dealloc);

    if (!NSOpenGLView_c.vtable) cx_define_class(&NSOpenGLView_c, &NSOpenGLView_m, "NSOpenGLView", nv, 8);
    cx_add_cmethod(&NSOpenGLView_c, "defaultPixelFormat", (void *)glv_default_fmt);
    cx_add_method(&NSOpenGLView_c, "initWithFrame:", (void *)glv_init);
    cx_add_method(&NSOpenGLView_c, "initWithFrame:pixelFormat:", (void *)glv_init_fmt);
    cx_add_method(&NSOpenGLView_c, "pixelFormat", (void *)glv_fmt);
    cx_add_method(&NSOpenGLView_c, "setPixelFormat:", (void *)glv_set_fmt);
    cx_add_method(&NSOpenGLView_c, "openGLContext", (void *)glv_ctx);
    cx_add_method(&NSOpenGLView_c, "setOpenGLContext:", (void *)glv_set_ctx);
    cx_add_method(&NSOpenGLView_c, "clearGLContext", (void *)glv_clear_ctx);
    cx_add_method(&NSOpenGLView_c, "prepareOpenGL", (void *)glv_noop);
    cx_add_method(&NSOpenGLView_c, "reshape", (void *)glv_noop);
    cx_add_method(&NSOpenGLView_c, "update", (void *)glv_update);
    cx_add_method(&NSOpenGLView_c, "drawRect:", (void *)glv_draw);
    cx_add_method(&NSOpenGLView_c, "setFrameSize:", (void *)glv_set_frame_size);
    cx_add_method(&NSOpenGLView_c, "isOpaque", (void *)glv_yes);
    cx_add_method(&NSOpenGLView_c, "wantsBestResolutionOpenGLSurface", (void *)glv_wants_best);
    cx_add_method(&NSOpenGLView_c, "setWantsBestResolutionOpenGLSurface:", (void *)glv_set_wants_best);
}
