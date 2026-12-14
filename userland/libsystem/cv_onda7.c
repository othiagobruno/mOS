/*
 * mOS libSystem — CoreVideo, onda 7 da cobertura do SDK: o que faltava da API C pública do CoreVideo.framework.
 *   - kCVZeroTime/kCVIndefiniteTime e CVGetHostClockMinimumTimeDelta (CVBase.h, CVHostTime.h);
 *   - os códigos inteiros (ISO/IEC 23001-8) das cadeias de primárias, função de transferência e matriz YCbCr
 *     (CVImageBuffer.h), o FourCC de um formato em texto (CVPixelFormatTypeCopyFourCharCodeString);
 *   - CVDisplayLink: tipo CF, criação pela máscara de telas OpenGL e a tradução de CVTimeStamp entre o tempo de vídeo e o
 *     do relógio do host (CVDisplayLink.h);
 *   - CVPixelBuffer: atributos de criação, compatibilidade com um dicionário de atributos e a resolução de vários
 *     dicionários num só (CVPixelBuffer.h); o registro de descrições de formato (CVPixelFormatDescription.h);
 *   - CVOpenGLBuffer e CVOpenGLBufferPool sobre os pbuffers da CGL por software (appkit_nsopengl.c);
 *   - CVMetalBuffer e CVMetalBufferCache: um MTLBuffer sobre a memória do IOSurface do CVPixelBuffer (metal.c);
 *   - os CFTypeID de CVDisplayLink, CVOpenGLTexture e CVOpenGLTextureCache (as classes são de corevideo.c).
 * Os valores (códigos, tempos, FourCC em texto, tipos padrão do CVOpenGLBuffer) são os que o CoreVideo do macOS devolve.
 * As classes deste arquivo nascem na primeira criação (cv7_pronto); cx_cv_onda7_init faz o mesmo e liga o -_cfTypeID
 * das classes de corevideo.c, para o CFGetTypeID delas bater com o *GetTypeID logo no início.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
u8 CFEqual(id a, id b);
u64 mach_absolute_time(void);
void cx_objc_boot(u64 a, u64 b);

#define kCVReturnSuccess 0
#define kCVReturnError -6660
#define kCVReturnInvalidArgument -6661
#define kCVReturnAllocationFailed -6662
#define kCVReturnInvalidDisplay -6670
#define kCVReturnInvalidPixelFormat -6680
#define kCVReturnInvalidSize -6681
#define kCVReturnInvalidPixelBufferAttributes -6682
#define kCVReturnPixelBufferNotMetalCompatible -6684
#define kCVReturnInvalidPoolAttributes -6691

/* os CFTypeID ('CV' + ordem); únicos no libSystem */
#define CV7_TID_LINK 0x43560001u
#define CV7_TID_GLBUF 0x43560002u
#define CV7_TID_GLPOOL 0x43560003u
#define CV7_TID_GLTEX 0x43560004u
#define CV7_TID_GLCACHE 0x43560005u
#define CV7_TID_MBUF 0x43560006u
#define CV7_TID_MCACHE 0x43560007u

/* ================================================================ tempo */
typedef struct { i64 timeValue; i32 timeScale; i32 flags; } cv7_time_t;   /* CVTime */
/* os valores do CoreVideo do macOS: zero com escala 0, e o indefinido só com kCVTimeIsIndefinite */
const cv7_time_t kCVZeroTime = {0, 0, 0};
const cv7_time_t kCVIndefiniteTime = {0, 0, 1};

/* o relógio do host do mOS (mach_absolute_time) conta nanossegundos com frequência 1e9 (CVGetHostClockFrequency):
   a menor diferença que ele distingue é uma unidade, como no macOS */
u32 CVGetHostClockMinimumTimeDelta(void) { return 1; }

/* ================================================================ códigos inteiros das cadeias de cor */
extern const void *kCVImageBufferColorPrimaries_ITU_R_709_2, *kCVImageBufferColorPrimaries_EBU_3213,
    *kCVImageBufferColorPrimaries_SMPTE_C, *kCVImageBufferColorPrimaries_DCI_P3, *kCVImageBufferColorPrimaries_P3_D65,
    *kCVImageBufferColorPrimaries_ITU_R_2020, *kCVImageBufferColorPrimaries_P22;
extern const void *kCVImageBufferTransferFunction_ITU_R_709_2, *kCVImageBufferTransferFunction_SMPTE_240M_1995,
    *kCVImageBufferTransferFunction_UseGamma, *kCVImageBufferTransferFunction_ITU_R_2020,
    *kCVImageBufferTransferFunction_SMPTE_ST_428_1, *kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ,
    *kCVImageBufferTransferFunction_ITU_R_2100_HLG, *kCVImageBufferTransferFunction_Linear,
    *kCVImageBufferTransferFunction_sRGB;
extern const void *kCVImageBufferYCbCrMatrix_ITU_R_709_2, *kCVImageBufferYCbCrMatrix_ITU_R_601_4,
    *kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, *kCVImageBufferYCbCrMatrix_ITU_R_2020;

typedef struct { const void *const *cadeia; int codigo; } cv7_codigo_t;
static const cv7_codigo_t cv7_primarias[] = {
    {&kCVImageBufferColorPrimaries_ITU_R_709_2, 1}, {&kCVImageBufferColorPrimaries_EBU_3213, 5},
    {&kCVImageBufferColorPrimaries_SMPTE_C, 6},     {&kCVImageBufferColorPrimaries_ITU_R_2020, 9},
    {&kCVImageBufferColorPrimaries_DCI_P3, 11},     {&kCVImageBufferColorPrimaries_P3_D65, 12},
    {&kCVImageBufferColorPrimaries_P22, 22},
};
/* a função de transferência ITU_R_2020 tem o mesmo código da 709 (1), como no CoreVideo */
static const cv7_codigo_t cv7_transferencias[] = {
    {&kCVImageBufferTransferFunction_ITU_R_709_2, 1},      {&kCVImageBufferTransferFunction_UseGamma, 2},
    {&kCVImageBufferTransferFunction_SMPTE_240M_1995, 7},  {&kCVImageBufferTransferFunction_Linear, 8},
    {&kCVImageBufferTransferFunction_sRGB, 13},            {&kCVImageBufferTransferFunction_ITU_R_2020, 1},
    {&kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ, 16}, {&kCVImageBufferTransferFunction_SMPTE_ST_428_1, 17},
    {&kCVImageBufferTransferFunction_ITU_R_2100_HLG, 18},
};
static const cv7_codigo_t cv7_matrizes[] = {
    {&kCVImageBufferYCbCrMatrix_ITU_R_709_2, 1}, {&kCVImageBufferYCbCrMatrix_ITU_R_601_4, 6},
    {&kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, 7}, {&kCVImageBufferYCbCrMatrix_ITU_R_2020, 9},
};
/* a cadeia é comparada pelo texto (CFEqual), não pelo ponteiro; NULL ou desconhecida dá 2 ("unspecified") */
static int cv7_codigo(id s, const cv7_codigo_t *t, unsigned n) {
    if (!s) return 2;
    for (unsigned i = 0; i < n; i++) {
        id c = (id)*t[i].cadeia;
        if (c && (c == s || CFEqual(s, c))) return t[i].codigo;
    }
    return 2;
}
int CVColorPrimariesGetIntegerCodePointForString(id s) {
    return cv7_codigo(s, cv7_primarias, sizeof cv7_primarias / sizeof cv7_primarias[0]);
}
int CVTransferFunctionGetIntegerCodePointForString(id s) {
    return cv7_codigo(s, cv7_transferencias, sizeof cv7_transferencias / sizeof cv7_transferencias[0]);
}
int CVYCbCrMatrixGetIntegerCodePointForString(id s) {
    return cv7_codigo(s, cv7_matrizes, sizeof cv7_matrizes / sizeof cv7_matrizes[0]);
}

/* ================================================================ FourCC em texto */
/* os quatro bytes viram texto quando todos são imprimíveis em ISO Latin-1 (0x20-0x7E e 0xA0-0xFF, menos o hífen
   condicional 0xAD); senão sai o número em decimal ('BGRA' -> "BGRA", kCVPixelFormatType_32ARGB (0x20) -> "32") */
static int cv7_imprimivel(u32 b) { return (b >= 0x20 && b < 0x7f) || (b >= 0xa0 && b != 0xad); }
id CVPixelFormatTypeCopyFourCharCodeString(u32 fmt) {
    u32 b[4] = {(fmt >> 24) & 0xff, (fmt >> 16) & 0xff, (fmt >> 8) & 0xff, fmt & 0xff};
    char s[16];
    int n = 0;
    if (cv7_imprimivel(b[0]) && cv7_imprimivel(b[1]) && cv7_imprimivel(b[2]) && cv7_imprimivel(b[3])) {
        for (int i = 0; i < 4; i++) {
            if (b[i] < 0x80) s[n++] = (char)b[i];
            else { s[n++] = (char)(0xc0 | (b[i] >> 6)); s[n++] = (char)(0x80 | (b[i] & 0x3f)); }
        }
    } else {
        n = snprintf(s, sizeof s, "%u", fmt);
        if (n < 0) n = 0;
    }
    return cx_str_n(s, (u64)n);
}

/* ================================================================ classes e CFTypeID */
static cx_class_t cv7_glbuf_c, cv7_glbuf_m, cv7_glpool_c, cv7_glpool_m, cv7_mbuf_c, cv7_mbuf_m, cv7_mcache_c, cv7_mcache_m;
static volatile int cv7_trava, cv7_ok, cv7_tids_ok;

static void cv7_super_dealloc(id s, SEL c) {
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static u64 cv7_tid_link(id s, SEL c) { (void)s; (void)c; return CV7_TID_LINK; }
static u64 cv7_tid_glbuf(id s, SEL c) { (void)s; (void)c; return CV7_TID_GLBUF; }
static u64 cv7_tid_glpool(id s, SEL c) { (void)s; (void)c; return CV7_TID_GLPOOL; }
static u64 cv7_tid_gltex(id s, SEL c) { (void)s; (void)c; return CV7_TID_GLTEX; }
static u64 cv7_tid_glcache(id s, SEL c) { (void)s; (void)c; return CV7_TID_GLCACHE; }
static u64 cv7_tid_mbuf(id s, SEL c) { (void)s; (void)c; return CV7_TID_MBUF; }
static u64 cv7_tid_mcache(id s, SEL c) { (void)s; (void)c; return CV7_TID_MCACHE; }

static void cv7_lock(void) { while (__sync_lock_test_and_set(&cv7_trava, 1)) { } }
static void cv7_unlock(void) { __sync_lock_release(&cv7_trava); }

/* o -_cfTypeID das classes de corevideo.c (CVDisplayLink, CVOpenGLTexture, CVOpenGLTextureCache), que nascem no
   cx_corevideo_init: liga quando elas já existem */
static void cv7_liga_tids(void) {
    if (cv7_tids_ok) return;
    cx_class_t *l = cx_class_named("CVDisplayLink"), *t = cx_class_named("CVOpenGLTexture"),
               *k = cx_class_named("CVOpenGLTextureCache");
    if (!l || !t || !k) return;
    cx_add_method(l, "_cfTypeID", (void *)cv7_tid_link);
    cx_add_method(t, "_cfTypeID", (void *)cv7_tid_gltex);
    cx_add_method(k, "_cfTypeID", (void *)cv7_tid_glcache);
    cv7_tids_ok = 1;
}

static void cv7_glbuf_dealloc(id s, SEL c);
static void cv7_glpool_dealloc(id s, SEL c);
static void cv7_mbuf_dealloc(id s, SEL c);
static void cv7_mcache_dealloc(id s, SEL c);

typedef struct {
    cx_class_t *isa;
    /* o mesmo começo do CVPixelBuffer de corevideo.c: CVBuffer*Attachment* e CVImageBufferGet{Encoded,Display}Size
       leem estes campos de qualquer CVImageBuffer */
    id surf;
    u8 *bytes;
    u32 w, h, fmt;
    u64 bpr;
    id attach, attach_np;
    /* o CVOpenGLBuffer */
    void *pb;                       /* CGLPBufferObj */
    u32 target, ifmt;
    int maxlvl;
    id attrs;                       /* CFDictionary com Width, Height, OpenGLTarget, OpenGLInternalFormat, MaximumMipmapLevel */
} cv7_glbuf_t;
typedef struct { cx_class_t *isa; id pool_attrs, buf_attrs; u64 w, h; } cv7_glpool_t;
typedef struct { cx_class_t *isa; id buf; id img; } cv7_mbuf_t;
#define CV7_MCACHE_N 16
typedef struct { id img; id mb; u64 quando; } cv7_mentrada_t;
typedef struct {
    cx_class_t *isa;
    id dev, attrs;
    double idade;                   /* kCVMetalBufferCacheMaximumBufferAgeKey, em segundos (0 = sem expirar) */
    volatile int trava;
    cv7_mentrada_t e[CV7_MCACHE_N];
} cv7_mcache_t;

static int cv7_pronto(void) {
    if (cv7_ok) { cv7_liga_tids(); return 1; }
    cx_objc_boot(0, 0);
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob) return 0;
    cv7_lock();
    if (!cv7_ok) {
        cx_define_class(&cv7_glbuf_c, &cv7_glbuf_m, "CVOpenGLBuffer", ob, (u32)(sizeof(cv7_glbuf_t) - sizeof(void *)));
        cx_add_method(&cv7_glbuf_c, "dealloc", (void *)cv7_glbuf_dealloc);
        cx_add_method(&cv7_glbuf_c, "_cfTypeID", (void *)cv7_tid_glbuf);
        cx_define_class(&cv7_glpool_c, &cv7_glpool_m, "CVOpenGLBufferPool", ob, (u32)(sizeof(cv7_glpool_t) - sizeof(void *)));
        cx_add_method(&cv7_glpool_c, "dealloc", (void *)cv7_glpool_dealloc);
        cx_add_method(&cv7_glpool_c, "_cfTypeID", (void *)cv7_tid_glpool);
        cx_define_class(&cv7_mbuf_c, &cv7_mbuf_m, "CVMetalBuffer", ob, (u32)(sizeof(cv7_mbuf_t) - sizeof(void *)));
        cx_add_method(&cv7_mbuf_c, "dealloc", (void *)cv7_mbuf_dealloc);
        cx_add_method(&cv7_mbuf_c, "_cfTypeID", (void *)cv7_tid_mbuf);
        cx_define_class(&cv7_mcache_c, &cv7_mcache_m, "CVMetalBufferCache", ob, (u32)(sizeof(cv7_mcache_t) - sizeof(void *)));
        cx_add_method(&cv7_mcache_c, "dealloc", (void *)cv7_mcache_dealloc);
        cx_add_method(&cv7_mcache_c, "_cfTypeID", (void *)cv7_tid_mcache);
        cv7_ok = 1;
    }
    cv7_unlock();
    cv7_liga_tids();
    return 1;
}
/* gancho de init: chamar depois do cx_corevideo_init (as classes de lá precisam existir para ganhar o -_cfTypeID) */
void cx_cv_onda7_init(void) { cv7_pronto(); }

static int cv7_eh(void *p, cx_class_t *k) { return p && !((u64)p & 7) && cv7_ok && *(cx_class_t **)p == k; }

u64 CVDisplayLinkGetTypeID(void) { cv7_pronto(); return CV7_TID_LINK; }
u64 CVOpenGLTextureGetTypeID(void) { cv7_pronto(); return CV7_TID_GLTEX; }
u64 CVOpenGLTextureCacheGetTypeID(void) { cv7_pronto(); return CV7_TID_GLCACHE; }
u64 CVOpenGLBufferGetTypeID(void) { cv7_pronto(); return CV7_TID_GLBUF; }
u64 CVOpenGLBufferPoolGetTypeID(void) { cv7_pronto(); return CV7_TID_GLPOOL; }
u64 CVMetalBufferGetTypeID(void) { cv7_pronto(); return CV7_TID_MBUF; }
u64 CVMetalBufferCacheGetTypeID(void) { cv7_pronto(); return CV7_TID_MCACHE; }

/* ---- dicionários */
static id cv7_md(void) { return MSG0(id, MSG0(id, (id)cx_class_named("NSMutableDictionary"), "alloc"), "init"); }
static id cv7_obj(id d, const void *k) { return d && k ? MSG(id, d, "objectForKey:", (id)k) : 0; }
static int cv7_tem_num(id d, const void *k, i64 *v) {
    id o = cv7_obj(d, k);
    if (!o || !MSG(BOOL, o, "respondsToSelector:", sel_registerName("longLongValue"))) return 0;
    *v = MSG0(i64, o, "longLongValue");
    return 1;
}
static void cv7_poe(id d, const void *k, id v) {
    if (!v) return;
    MSG(void, d, "setObject:forKey:", v, (id)k);
    objc_release(v);
}
static void cv7_poe_num(id d, const void *k, i64 v) { cv7_poe(d, k, cx_num_i(v)); }
static int cv7_eh_lista(id o) { return o && MSG(BOOL, o, "respondsToSelector:", sel_registerName("objectAtIndex:")); }

/* ================================================================ CVDisplayLink */
typedef struct {
    u32 version; i32 videoTimeScale; i64 videoTime; u64 hostTime; double rateScalar; i64 videoRefreshPeriod;
    i16 subframes, subframeDivisor; u32 counter, type, flags; i16 hours, minutes, seconds, frames;
    u64 flags2, reserved;
} cv7_ts_t;                                    /* CVTimeStamp (80 bytes) */
enum {
    CV7_VIDEO = 1 << 0, CV7_HOST = 1 << 1, CV7_SMPTE = 1 << 2, CV7_PERIODO = 1 << 3, CV7_RATE = 1 << 4,
};
int CVDisplayLinkCreateWithCGDisplay(u32 display, id *out);
int CVDisplayLinkGetCurrentTime(id link, cv7_ts_t *out);
u32 CGOpenGLDisplayMaskToDisplayID(u32 mask);

/* o link nasce na primeira tela da máscara que existe (bit i = tela i do CGL) */
int CVDisplayLinkCreateWithOpenGLDisplayMask(u32 mask, id *out) {
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    cv7_pronto();
    for (u32 i = 0; i < 32; i++) {
        if (!(mask & (1u << i))) continue;
        u32 d = CGOpenGLDisplayMaskToDisplayID(1u << i);
        if (d) return CVDisplayLinkCreateWithCGDisplay(d, out);
    }
    return kCVReturnInvalidDisplay;
}

/* SMPTE pelo número do quadro, na taxa nominal do link */
static void cv7_smpte(cv7_ts_t *o, i64 video, i32 escala, i64 periodo) {
    i64 qps = periodo > 0 ? ((i64)escala + periodo / 2) / periodo : 60;
    if (qps <= 0) qps = 60;
    i64 quadro = periodo > 0 ? video / periodo : 0;
    if (quadro < 0) quadro = 0;
    i64 seg = quadro / qps;
    o->counter = (u32)quadro;
    /* kCVSMPTETimeType24/25/30/60; as outras taxas saem como 30 */
    o->type = qps == 24 ? 0 : qps == 25 ? 1 : qps == 60 ? 6 : 3;
    o->flags = 1;                                  /* kCVSMPTETimeValid */
    o->frames = (i16)(quadro % qps);
    o->seconds = (i16)(seg % 60);
    o->minutes = (i16)((seg / 60) % 60);
    o->hours = (i16)((seg / 3600) % 24);
}

/* converte entre o tempo de vídeo do link e o do host (ns) pela taxa atual do link; outTime->flags diz que campos
   preencher e volta com os que foram preenchidos */
int CVDisplayLinkTranslateTime(id link, const cv7_ts_t *in, cv7_ts_t *out) {
    if (!link || !in || !out) return kCVReturnInvalidArgument;
    cv7_ts_t agora;
    int r = CVDisplayLinkGetCurrentTime(link, &agora);
    if (r) return r;
    i32 escala = agora.videoTimeScale > 0 ? agora.videoTimeScale : 1000000;
    i64 video;
    u64 host;
    if (in->flags2 & CV7_HOST) {
        host = in->hostTime;
        double dt = (double)(i64)(host - agora.hostTime);
        video = agora.videoTime + (i64)(dt * escala / 1e9);
    } else if (in->flags2 & CV7_VIDEO) {
        video = in->videoTime;
        if (in->videoTimeScale > 0 && in->videoTimeScale != escala)
            video = (i64)((double)video * escala / in->videoTimeScale);
        host = agora.hostTime + (u64)(i64)((double)(video - agora.videoTime) * 1e9 / escala);
    } else {
        return kCVReturnInvalidArgument;
    }
    u64 quer = out->flags2;
    if (!(quer & (CV7_VIDEO | CV7_HOST | CV7_SMPTE | CV7_PERIODO | CV7_RATE))) quer = CV7_VIDEO | CV7_HOST;
    cv7_ts_t o;
    memset(&o, 0, sizeof o);
    o.version = 0;
    o.videoTimeScale = escala;
    u64 feito = 0;
    if (quer & CV7_VIDEO) { o.videoTime = video; feito |= CV7_VIDEO; }
    if (quer & CV7_HOST) { o.hostTime = host; feito |= CV7_HOST; }
    if (quer & CV7_PERIODO) { o.videoRefreshPeriod = agora.videoRefreshPeriod; feito |= CV7_PERIODO; }
    if (quer & CV7_RATE) { o.rateScalar = agora.rateScalar > 0 ? agora.rateScalar : 1.0; feito |= CV7_RATE; }
    if (quer & CV7_SMPTE) { cv7_smpte(&o, video, escala, agora.videoRefreshPeriod); feito |= CV7_SMPTE; }
    o.flags2 = feito;
    *out = o;
    return kCVReturnSuccess;
}

/* ================================================================ CVPixelBuffer: atributos */
extern const void *kCVPixelBufferWidthKey, *kCVPixelBufferHeightKey, *kCVPixelBufferPixelFormatTypeKey,
    *kCVPixelBufferIOSurfacePropertiesKey, *kCVPixelBufferBytesPerRowAlignmentKey, *kCVPixelBufferExtendedPixelsLeftKey,
    *kCVPixelBufferExtendedPixelsTopKey, *kCVPixelBufferExtendedPixelsRightKey, *kCVPixelBufferExtendedPixelsBottomKey;
u64 CVPixelBufferGetWidth(id p);
u64 CVPixelBufferGetHeight(id p);
u32 CVPixelBufferGetPixelFormatType(id p);
u64 CVPixelBufferGetBytesPerRow(id p);
id CVPixelBufferGetIOSurface(id p);
void *CVPixelBufferGetBaseAddress(id p);
u64 CVPixelBufferGetDataSize(id p);

/* os atributos com que o buffer foi criado (+1): tamanho, formato e, se ele está sobre um IOSurface, a chave dele */
id CVPixelBufferCopyCreationAttributes(id pb) {
    id d = cv7_md();
    if (!d || !pb) return d;
    cv7_poe_num(d, kCVPixelBufferWidthKey, (i64)CVPixelBufferGetWidth(pb));
    cv7_poe_num(d, kCVPixelBufferHeightKey, (i64)CVPixelBufferGetHeight(pb));
    cv7_poe_num(d, kCVPixelBufferPixelFormatTypeKey, (i64)CVPixelBufferGetPixelFormatType(pb));
    if (CVPixelBufferGetIOSurface(pb)) cv7_poe(d, kCVPixelBufferIOSurfacePropertiesKey, cv7_md());
    return d;
}

/* o formato está no valor (um número ou uma lista de números)? */
static int cv7_formato_aceito(id v, i64 fmt) {
    if (!v) return 1;
    if (cv7_eh_lista(v)) {
        u64 n = MSG0(u64, v, "count");
        for (u64 i = 0; i < n; i++) {
            id e = MSG(id, v, "objectAtIndex:", i);
            if (e && MSG0(i64, e, "longLongValue") == fmt) return 1;
        }
        return 0;
    }
    return MSG0(i64, v, "longLongValue") == fmt;
}
u8 CVPixelBufferIsCompatibleWithAttributes(id pb, id attrs) {
    if (!pb) return 0;
    if (!attrs) return 1;
    i64 v;
    if (cv7_tem_num(attrs, kCVPixelBufferWidthKey, &v) && (u64)v != CVPixelBufferGetWidth(pb)) return 0;
    if (cv7_tem_num(attrs, kCVPixelBufferHeightKey, &v) && (u64)v != CVPixelBufferGetHeight(pb)) return 0;
    if (!cv7_formato_aceito(cv7_obj(attrs, kCVPixelBufferPixelFormatTypeKey), (i64)CVPixelBufferGetPixelFormatType(pb))) return 0;
    if (cv7_obj(attrs, kCVPixelBufferIOSurfacePropertiesKey) && !CVPixelBufferGetIOSurface(pb)) return 0;
    if (cv7_tem_num(attrs, kCVPixelBufferBytesPerRowAlignmentKey, &v) && v > 1 && CVPixelBufferGetBytesPerRow(pb) % (u64)v)
        return 0;
    /* os buffers do mOS não têm pixels estendidos */
    const void *ext[4] = {kCVPixelBufferExtendedPixelsLeftKey, kCVPixelBufferExtendedPixelsTopKey,
                          kCVPixelBufferExtendedPixelsRightKey, kCVPixelBufferExtendedPixelsBottomKey};
    for (int i = 0; i < 4; i++)
        if (cv7_tem_num(attrs, ext[i], &v) && v > 0) return 0;
    return 1;
}

/* a lista de formatos de um valor (número ou lista), em out[] */
static u32 cv7_formatos(id v, i64 *out, u32 max) {
    u32 n = 0;
    if (!v) return 0;
    if (cv7_eh_lista(v)) {
        u64 c = MSG0(u64, v, "count");
        for (u64 i = 0; i < c && n < max; i++) {
            id e = MSG(id, v, "objectAtIndex:", i);
            if (e) out[n++] = MSG0(i64, e, "longLongValue");
        }
    } else if (MSG(BOOL, v, "respondsToSelector:", sel_registerName("longLongValue"))) {
        out[n++] = MSG0(i64, v, "longLongValue");
    }
    return n;
}
static int cv7_chave(id k, const void *c) { return c && (k == (id)c || CFEqual(k, (id)c)); }

/* junta os dicionários de atributos de vários consumidores num só: tamanho tem de bater, os formatos ficam na
   interseção, alinhamento e pixels estendidos no maior pedido, as outras chaves no primeiro que as trouxe */
int CVPixelBufferCreateResolvedAttributesDictionary(void *alloc, id lista, id *out) {
    (void)alloc;
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    id r = cv7_md();
    if (!r) return kCVReturnAllocationFailed;
    u64 n = lista ? MSG0(u64, lista, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id d = MSG(id, lista, "objectAtIndex:", i);
        if (!d || !MSG(BOOL, d, "respondsToSelector:", sel_registerName("allKeys"))) continue;
        id ks = MSG0(id, d, "allKeys");
        u64 nk = ks ? MSG0(u64, ks, "count") : 0;
        for (u64 j = 0; j < nk; j++) {
            id k = MSG(id, ks, "objectAtIndex:", j);
            id v = MSG(id, d, "objectForKey:", k);
            id atual = MSG(id, r, "objectForKey:", k);
            if (!v) continue;
            if (!atual) { MSG(void, r, "setObject:forKey:", v, k); continue; }
            if (cv7_chave(k, kCVPixelBufferPixelFormatTypeKey)) {
                i64 a[64], b[64], c[64];
                u32 na = cv7_formatos(atual, a, 64), nb = cv7_formatos(v, b, 64), nc = 0;
                for (u32 x = 0; x < na; x++)
                    for (u32 y = 0; y < nb; y++)
                        if (a[x] == b[y] && nc < 64) { c[nc++] = a[x]; break; }
                if (!nc) { objc_release(r); return kCVReturnInvalidPixelFormat; }
                if (nc == 1) {
                    cv7_poe_num(r, kCVPixelBufferPixelFormatTypeKey, c[0]);
                } else {
                    id arr = MSG0(id, MSG0(id, (id)cx_class_named("NSMutableArray"), "alloc"), "init");
                    for (u32 x = 0; arr && x < nc; x++) {
                        id num = cx_num_i(c[x]);
                        MSG(void, arr, "addObject:", num);
                        objc_release(num);
                    }
                    cv7_poe(r, kCVPixelBufferPixelFormatTypeKey, arr);
                }
            } else if (cv7_chave(k, kCVPixelBufferWidthKey) || cv7_chave(k, kCVPixelBufferHeightKey)) {
                if (MSG0(i64, atual, "longLongValue") != MSG0(i64, v, "longLongValue")) {
                    objc_release(r);
                    return kCVReturnInvalidSize;
                }
            } else if (cv7_chave(k, kCVPixelBufferBytesPerRowAlignmentKey) || cv7_chave(k, kCVPixelBufferExtendedPixelsLeftKey) ||
                       cv7_chave(k, kCVPixelBufferExtendedPixelsTopKey) || cv7_chave(k, kCVPixelBufferExtendedPixelsRightKey) ||
                       cv7_chave(k, kCVPixelBufferExtendedPixelsBottomKey)) {
                if (MSG0(i64, v, "longLongValue") > MSG0(i64, atual, "longLongValue")) MSG(void, r, "setObject:forKey:", v, k);
            }
        }
    }
    *out = r;
    return kCVReturnSuccess;
}

/* ================================================================ descrições de formato registradas */
extern const void *kCVPixelFormatConstant;
#define CV7_REG_N 64
static struct { u32 fmt; id desc; } cv7_reg[CV7_REG_N];
static u32 cv7_nreg;
static volatile int cv7_reg_trava;

void CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(id desc, u32 fmt) {
    if (!desc) return;
    id m = MSG0(id, desc, "mutableCopy");
    if (!m) return;
    if (!MSG(id, m, "objectForKey:", (id)kCVPixelFormatConstant)) cv7_poe_num(m, kCVPixelFormatConstant, (i64)fmt);
    while (__sync_lock_test_and_set(&cv7_reg_trava, 1)) { }
    u32 i = 0;
    while (i < cv7_nreg && cv7_reg[i].fmt != fmt) i++;
    id velho = 0;
    if (i < cv7_nreg) { velho = cv7_reg[i].desc; cv7_reg[i].desc = m; }
    else if (cv7_nreg < CV7_REG_N) { cv7_reg[cv7_nreg].fmt = fmt; cv7_reg[cv7_nreg].desc = m; cv7_nreg++; }
    else velho = m;                                 /* tabela cheia: o registro não entra */
    __sync_lock_release(&cv7_reg_trava);
    if (velho) objc_release(velho);
}
/* para o CVPixelFormatDescriptionCreateWithPixelFormatType de corevideo.c: a descrição registrada (+1) ou 0 */
id cx_cv7_descricao_registrada(u32 fmt) {
    id r = 0;
    while (__sync_lock_test_and_set(&cv7_reg_trava, 1)) { }
    for (u32 i = 0; i < cv7_nreg; i++)
        if (cv7_reg[i].fmt == fmt) { r = MSG0(id, cv7_reg[i].desc, "copy"); break; }
    __sync_lock_release(&cv7_reg_trava);
    return r;
}
/* para o CVPixelFormatDescriptionArrayCreateWithAllPixelFormatTypes: os formatos registrados, em out[] */
u32 cx_cv7_formatos_registrados(u32 *out, u32 max) {
    u32 n = 0;
    while (__sync_lock_test_and_set(&cv7_reg_trava, 1)) { }
    for (u32 i = 0; i < cv7_nreg && n < max; i++) out[n++] = cv7_reg[i].fmt;
    __sync_lock_release(&cv7_reg_trava);
    return n;
}

/* ================================================================ CVOpenGLBuffer e CVOpenGLBufferPool */
extern const void *kCVOpenGLBufferWidth, *kCVOpenGLBufferHeight, *kCVOpenGLBufferTarget, *kCVOpenGLBufferInternalFormat,
    *kCVOpenGLBufferMaximumMipmapLevel;
int CGLCreatePBuffer(int w, int h, u32 target, u32 ifmt, int max_level, void **pbuffer);
void CGLReleasePBuffer(void *pb);
int CGLSetPBuffer(void *ctx, void *pb, u32 face, int level, int screen);
#define CV7_GL_TEXTURE_RECTANGLE 0x84F5
#define CV7_GL_RGBA 0x1908

static void cv7_glbuf_dealloc(id s, SEL c) {
    cv7_glbuf_t *b = (cv7_glbuf_t *)s;
    if (b->pb) CGLReleasePBuffer(b->pb);
    if (b->attrs) objc_release(b->attrs);
    if (b->attach) objc_release(b->attach);
    if (b->attach_np) objc_release(b->attach_np);
    cv7_super_dealloc(s, c);
}
static void cv7_glpool_dealloc(id s, SEL c) {
    cv7_glpool_t *p = (cv7_glpool_t *)s;
    if (p->pool_attrs) objc_release(p->pool_attrs);
    if (p->buf_attrs) objc_release(p->buf_attrs);
    cv7_super_dealloc(s, c);
}

/* o padrão do CoreVideo: textura retangular, GL_RGBA, sem mipmap */
int CVOpenGLBufferCreate(void *alloc, u64 w, u64 h, id attrs, id *out) {
    (void)alloc;
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    if (!w || !h || w > 0x7fffffff || h > 0x7fffffff) return kCVReturnInvalidSize;
    if (!cv7_pronto()) return kCVReturnError;
    i64 v;
    u32 target = cv7_tem_num(attrs, kCVOpenGLBufferTarget, &v) ? (u32)v : CV7_GL_TEXTURE_RECTANGLE;
    u32 ifmt = cv7_tem_num(attrs, kCVOpenGLBufferInternalFormat, &v) ? (u32)v : CV7_GL_RGBA;
    int lvl = cv7_tem_num(attrs, kCVOpenGLBufferMaximumMipmapLevel, &v) ? (int)v : 0;
    void *pb = 0;
    /* a CGL recusa a combinação (alvo 2D fora de potência de 2, formato ou nível inválido) */
    if (CGLCreatePBuffer((int)w, (int)h, target, ifmt, lvl, &pb) != 0 || !pb) return kCVReturnInvalidPixelBufferAttributes;
    cv7_glbuf_t *b = (cv7_glbuf_t *)cx_alloc_instance(&cv7_glbuf_c);
    if (!b) { CGLReleasePBuffer(pb); return kCVReturnAllocationFailed; }
    b->w = (u32)w;
    b->h = (u32)h;
    b->pb = pb;
    b->target = target;
    b->ifmt = ifmt;
    b->maxlvl = lvl;
    id d = cv7_md();
    if (d) {
        cv7_poe_num(d, kCVOpenGLBufferWidth, (i64)w);
        cv7_poe_num(d, kCVOpenGLBufferHeight, (i64)h);
        cv7_poe_num(d, kCVOpenGLBufferTarget, (i64)target);
        cv7_poe_num(d, kCVOpenGLBufferInternalFormat, (i64)ifmt);
        cv7_poe_num(d, kCVOpenGLBufferMaximumMipmapLevel, (i64)lvl);
    }
    b->attrs = d;
    *out = (id)b;
    return kCVReturnSuccess;
}
id CVOpenGLBufferGetAttributes(id buf) { return cv7_eh(buf, &cv7_glbuf_c) ? ((cv7_glbuf_t *)buf)->attrs : 0; }
/* o pbuffer do buffer vira o drawable do contexto (face e nível do mipmap) */
int CVOpenGLBufferAttach(id buf, void *cgl, u32 face, int level, int screen) {
    if (!cv7_eh(buf, &cv7_glbuf_c) || !cgl) return kCVReturnInvalidArgument;
    return CGLSetPBuffer(cgl, ((cv7_glbuf_t *)buf)->pb, face, level, screen) == 0 ? kCVReturnSuccess : kCVReturnError;
}
id CVOpenGLBufferRetain(id buf) { if (buf) objc_retain(buf); return buf; }
void CVOpenGLBufferRelease(id buf) { if (buf) objc_release(buf); }

/* o pool cria buffers com os atributos de OpenGL dados (largura e altura obrigatórias) */
int CVOpenGLBufferPoolCreate(void *alloc, id pool_attrs, id gl_attrs, id *out) {
    (void)alloc;
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    i64 w = 0, h = 0;
    if (!cv7_tem_num(gl_attrs, kCVOpenGLBufferWidth, &w) || !cv7_tem_num(gl_attrs, kCVOpenGLBufferHeight, &h) || w <= 0 || h <= 0)
        return kCVReturnInvalidPoolAttributes;
    if (!cv7_pronto()) return kCVReturnError;
    cv7_glpool_t *p = (cv7_glpool_t *)cx_alloc_instance(&cv7_glpool_c);
    if (!p) return kCVReturnAllocationFailed;
    p->pool_attrs = pool_attrs ? MSG0(id, pool_attrs, "copy") : 0;
    p->buf_attrs = MSG0(id, gl_attrs, "copy");
    p->w = (u64)w;
    p->h = (u64)h;
    *out = (id)p;
    return kCVReturnSuccess;
}
id CVOpenGLBufferPoolGetAttributes(id pool) { return cv7_eh(pool, &cv7_glpool_c) ? ((cv7_glpool_t *)pool)->pool_attrs : 0; }
id CVOpenGLBufferPoolGetOpenGLBufferAttributes(id pool) {
    return cv7_eh(pool, &cv7_glpool_c) ? ((cv7_glpool_t *)pool)->buf_attrs : 0;
}
int CVOpenGLBufferPoolCreateOpenGLBuffer(void *alloc, id pool, id *out) {
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    if (!cv7_eh(pool, &cv7_glpool_c)) return kCVReturnInvalidArgument;
    cv7_glpool_t *p = (cv7_glpool_t *)pool;
    return CVOpenGLBufferCreate(alloc, p->w, p->h, p->buf_attrs, out);
}
id CVOpenGLBufferPoolRetain(id pool) { if (pool) objc_retain(pool); return pool; }
void CVOpenGLBufferPoolRelease(id pool) { if (pool) objc_release(pool); }

/* ================================================================ CVMetalBuffer e CVMetalBufferCache */
extern const void *kCVMetalBufferCacheMaximumBufferAgeKey;

static void cv7_mbuf_dealloc(id s, SEL c) {
    cv7_mbuf_t *m = (cv7_mbuf_t *)s;
    if (m->buf) objc_release(m->buf);
    if (m->img) objc_release(m->img);
    cv7_super_dealloc(s, c);
}
static void cv7_mcache_solta(cv7_mcache_t *k, int i) {
    if (k->e[i].img) objc_release(k->e[i].img);
    if (k->e[i].mb) objc_release(k->e[i].mb);
    k->e[i].img = 0;
    k->e[i].mb = 0;
    k->e[i].quando = 0;
}
static void cv7_mcache_dealloc(id s, SEL c) {
    cv7_mcache_t *k = (cv7_mcache_t *)s;
    for (int i = 0; i < CV7_MCACHE_N; i++) cv7_mcache_solta(k, i);
    if (k->dev) objc_release(k->dev);
    if (k->attrs) objc_release(k->attrs);
    cv7_super_dealloc(s, c);
}

/* o cache guarda os buffers criados por imagem; um buffer fica nele até kCVMetalBufferCacheMaximumBufferAgeKey
   segundos (1 s por padrão, 0 desliga a expiração) ou até o Flush */
int CVMetalBufferCacheCreate(void *alloc, id attrs, id dev, id *out) {
    (void)alloc;
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    if (!dev) return kCVReturnInvalidArgument;
    if (!cv7_pronto()) return kCVReturnError;
    cv7_mcache_t *k = (cv7_mcache_t *)cx_alloc_instance(&cv7_mcache_c);
    if (!k) return kCVReturnAllocationFailed;
    k->dev = objc_retain(dev);
    k->attrs = attrs ? MSG0(id, attrs, "copy") : 0;
    k->idade = 1.0;
    id a = cv7_obj(attrs, kCVMetalBufferCacheMaximumBufferAgeKey);
    if (a && MSG(BOOL, a, "respondsToSelector:", sel_registerName("doubleValue"))) k->idade = MSG0(double, a, "doubleValue");
    if (k->idade < 0) k->idade = 0;
    *out = (id)k;
    return kCVReturnSuccess;
}
static void cv7_mcache_expira(cv7_mcache_t *k, u64 agora) {
    if (k->idade <= 0) return;
    u64 lim = (u64)(k->idade * 1e9);
    for (int i = 0; i < CV7_MCACHE_N; i++)
        if (k->e[i].mb && agora - k->e[i].quando > lim) cv7_mcache_solta(k, i);
}
/* o MTLBuffer aponta direto para a memória do IOSurface do pixel buffer (sem cópia); buffer sem IOSurface não serve
   ao Metal, como no macOS */
int CVMetalBufferCacheCreateBufferFromImage(void *alloc, id cache, id img, id *out) {
    (void)alloc;
    if (!out) return kCVReturnInvalidArgument;
    *out = 0;
    if (!cv7_eh(cache, &cv7_mcache_c) || !img) return kCVReturnInvalidArgument;
    cv7_mcache_t *k = (cv7_mcache_t *)cache;
    u64 agora = mach_absolute_time();
    while (__sync_lock_test_and_set(&k->trava, 1)) { }
    cv7_mcache_expira(k, agora);
    for (int i = 0; i < CV7_MCACHE_N; i++)
        if (k->e[i].mb && k->e[i].img == img) {
            k->e[i].quando = agora;
            *out = objc_retain(k->e[i].mb);
            __sync_lock_release(&k->trava);
            return kCVReturnSuccess;
        }
    __sync_lock_release(&k->trava);
    if (!CVPixelBufferGetIOSurface(img)) return kCVReturnPixelBufferNotMetalCompatible;
    void *base = CVPixelBufferGetBaseAddress(img);
    u64 len = CVPixelBufferGetDataSize(img);
    if (!base || !len) return kCVReturnPixelBufferNotMetalCompatible;
    u64 opcoes = 0;                                     /* MTLResourceStorageModeShared */
    void *sem_bloco = 0;
    id b = MSG(id, k->dev, "newBufferWithBytesNoCopy:length:options:deallocator:", base, len, opcoes, sem_bloco);
    if (!b) return kCVReturnAllocationFailed;
    cv7_mbuf_t *m = (cv7_mbuf_t *)cx_alloc_instance(&cv7_mbuf_c);
    if (!m) { objc_release(b); return kCVReturnAllocationFailed; }
    m->buf = b;
    m->img = objc_retain(img);                          /* a memória do IOSurface vive enquanto o MTLBuffer viver */
    while (__sync_lock_test_and_set(&k->trava, 1)) { }
    int livre = -1, velho = 0;
    for (int i = 0; i < CV7_MCACHE_N; i++) {
        if (!k->e[i].mb) { livre = i; break; }
        if (k->e[i].quando < k->e[velho].quando) velho = i;
    }
    if (livre < 0) { cv7_mcache_solta(k, velho); livre = velho; }
    k->e[livre].img = objc_retain(img);
    k->e[livre].mb = objc_retain((id)m);
    k->e[livre].quando = agora;
    __sync_lock_release(&k->trava);
    *out = (id)m;
    return kCVReturnSuccess;
}
/* esvazia o cache: os buffers que só ele retinha são soltos; quem ainda segura um CVMetalBuffer continua com ele
   (as opções do Flush não mudam isso) */
void CVMetalBufferCacheFlush(id cache, u64 opts) {
    (void)opts;
    if (!cv7_eh(cache, &cv7_mcache_c)) return;
    cv7_mcache_t *k = (cv7_mcache_t *)cache;
    while (__sync_lock_test_and_set(&k->trava, 1)) { }
    for (int i = 0; i < CV7_MCACHE_N; i++) cv7_mcache_solta(k, i);
    __sync_lock_release(&k->trava);
}
id CVMetalBufferGetBuffer(id mb) { return cv7_eh(mb, &cv7_mbuf_c) ? ((cv7_mbuf_t *)mb)->buf : 0; }
