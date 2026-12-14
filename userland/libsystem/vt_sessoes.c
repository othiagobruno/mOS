/*
 * mOS libSystem — VideoToolbox: o que fica em volta das sessões H.264 de vscode_media.c.
 *
 *  - VTPixelTransferSession: conversão de formato e escala de verdade entre CVPixelBuffers ('BGRA', '32ARGB', 'RGBA',
 *    '420v', '420f', 'y420', '2vuy', 'yuvs'), com ScalingMode (Normal, Letterbox, Trim, CropSourceToCleanAperture),
 *    SourceCropRectangle, DestinationRectangle e as propriedades de cor do destino anexadas ao quadro de saída.
 *    A origem passa por BGRA (BT.601 em SD, BT.709 em HD ou o que o anexo de matriz disser), a escala é bilinear
 *    (sck_core.c) e a saída sai pelo avcap_conv.c. Mesmo formato e tamanho: cópia plano a plano.
 *  - As variantes por tipo de sessão (VTCompressionSessionSetProperty, VTDecompressionSessionCopyProperty...), que no
 *    macOS são a mesma VTSession: aqui encaminham para VTSessionSetProperty/CopyProperty.
 *  - VTSessionCopySupportedPropertyDictionary e VTSessionCopySerializableProperties com as chaves que cada sessão do
 *    mOS de fato atende, no formato do macOS (kVTPropertyTypeKey, kVTPropertyReadWriteStatusKey...).
 *  - Decodificação com opções por quadro e com saída de várias imagens; passadas da compressão.
 *  - VTFrameSilo e VTMultiPassStorage em memória.
 *  - O que depende de hardware ou de extensões da Apple (estimativa de movimento, processadores RAW, metadados HDR
 *    por quadro, MV-HEVC) devolve o erro documentado do VideoToolbox, explicado em cada função.
 */
#include "foundation.h"
#include "avcap_conv.h"
#include "sck_core.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
id objc_retain(id o);
void objc_release(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
extern const void *kCFBooleanTrue, *kCFBooleanFalse;
void cx_objc_boot(u64 sects, u64 n);

typedef int OSStatus_t;
typedef struct { i64 value; i32 timescale; u32 flags; i64 epoch; } vx_time_t;
typedef struct { vx_time_t start, duration; } vx_range_t;
i32 CMTimeCompare(vx_time_t a, vx_time_t b);
double CMTimeGetSeconds(vx_time_t t);
vx_time_t CMSampleBufferGetDecodeTimeStamp(void *s);
vx_time_t CMSampleBufferGetPresentationTimeStamp(void *s);

/* VTErrors.h */
#define kVTPropertyNotSupportedErr (-12900)
#define kVTPropertyReadOnlyErr (-12901)
#define kVTParameterErr (-12902)
#define kVTInvalidSessionErr (-12903)
#define kVTAllocationFailedErr (-12904)
#define kVTPixelTransferNotSupportedErr (-12905)
#define kVTCouldNotFindVideoDecoderErr (-12906)
#define kVTCouldNotCreateInstanceErr (-12907)
#define kVTCouldNotFindVideoEncoderErr (-12908)
#define kVTMultiPassStorageInvalidErr (-12214)
#define kVTFrameSiloInvalidTimeStampErr (-12215)
#define kVTFrameSiloInvalidTimeRangeErr (-12216)
#define kVTCouldNotFindExtensionErr (-19510)

/* tipos CF das sessões deste arquivo (0x2E0 rotação: openbot_vt.c; 0x2E1/0x2E2: vscode_media.c; 0x2E6 tap: wa_media_funcs.c) */
#define VT_TYPEID_PIXEL_TRANSFER 0x2E3
#define VT_TYPEID_FRAME_SILO 0x2E4
#define VT_TYPEID_MULTIPASS 0x2E5
#define VT_TYPEID_MOTION 0x2E7
#define VT_TYPEID_RAW 0x2E8
#define VT_TYPEID_HDR_PER_FRAME 0x2E9

int cx_vt_session_kind(void *s);                                    /* vscode_media.c: 1 compressão, 2 descompressão */
int cx_vt_is_rot(void *s);                                          /* openbot_vt.c */
int cx_vt_rot_copy(void *s, id key, void **out, int *rc);           /* openbot_vt.c */
OSStatus_t VTSessionSetProperty(void *s, id key, id val);
OSStatus_t VTSessionSetProperties(void *s, id props);
OSStatus_t VTSessionCopyProperty(void *s, id key, void *alloc, void *out);
OSStatus_t VTDecompressionSessionDecodeFrame(void *s, void *sb, u32 flags, void *ref, u32 *info);
OSStatus_t VTDecompressionSessionDecodeFrameWithOutputHandler(void *s, void *sb, u32 flags, u32 *info, void *handler);
enum { VK_ENC = 1, VK_DEC = 2 };

static cx_class_t *cls(const char *n) { return cx_class_named(n); }
static id mdict(void) { return MSG0(id, (id)cls("NSMutableDictionary"), "dictionary"); }
static void dset(id d, id v, const char *k) { if (v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static id num_i(i64 v) { return MSG(id, (id)cls("NSNumber"), "numberWithLongLong:", v); }
static id num_d(double v) { return MSG(id, (id)cls("NSNumber"), "numberWithDouble:", v); }
static id cfbool(int v) { return (id)(v ? kCFBooleanTrue : kCFBooleanFalse); }

/* nome da chave sem prefixo: as constantes do libSystem valem "ScalingMode" (como no macOS) e algumas, antigas,
 * "kVTPixelTransferPropertyKey_ScalingMode" */
static const char *vk(id key) {
    const char *k = key && cx_is_str(key) ? cx_cstr(key) : 0;
    if (!k) return "";
    if (!strncmp(k, "kVT", 3)) for (const char *p = k; *p; p++) if (*p == '_') return p + 1;
    return k;
}

/* uma entrada do dicionário de propriedades suportadas (VTSession.h) */
static id pinfo(const char *type, int read_only, int serialize, id list) {
    id d = mdict();
    if (type) dset(d, cx_str(type), "PropertyType");
    dset(d, cx_str(read_only ? "ReadOnly" : "ReadWrite"), "ReadWriteStatus");
    dset(d, cfbool(serialize), "ShouldBeSerialized");
    if (list) dset(d, list, "SupportedValueList");
    return d;
}
static id strlist(const char *const *v, int n) {
    id a = MSG0(id, (id)cls("NSMutableArray"), "array");
    for (int i = 0; i < n; i++) MSG(void, a, "addObject:", cx_str(v[i]));
    return a;
}

/* ================================================================ VTPixelTransferSession */
#define PX_MAGIC 0x50585431u
#define FMT_BGRA 0x42475241u
#define FMT_ARGB 0x00000020u
#define FMT_RGBA 0x52474241u
enum { SC_NORMAL, SC_LETTERBOX, SC_TRIM, SC_CROP_CLEAN };
typedef struct {
    cx_class_t *isa;
    u32 magic;
    int live;
    int scaling;
    id props;    /* NSMutableDictionary com o valor de cada propriedade ajustada */
} vtpx_t;
static cx_class_t PX_c, PX_m;
static int px_ready;
static void px_dealloc(id s, SEL c) {
    vtpx_t *p = (vtpx_t *)s;
    if (p->props) { objc_release(p->props); p->props = 0; }
    p->magic = 0;
    IMP sup = cx_lookup(cls("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static u64 px_typeid(id s, SEL c) { (void)s; (void)c; return VT_TYPEID_PIXEL_TRANSFER; }
static vtpx_t *px_as(void *s) {
    vtpx_t *p = s;
    if (!p || ((u64)p & 7) || !px_ready || p->isa != &PX_c || p->magic != PX_MAGIC) return 0;
    return p;
}
u64 VTPixelTransferSessionGetTypeID(void) { return VT_TYPEID_PIXEL_TRANSFER; }
OSStatus_t VTPixelTransferSessionCreate(void *alloc, void **out) {
    (void)alloc;
    if (!out) return kVTParameterErr;
    *out = 0;
    if (!px_ready) {
        cx_objc_boot(0, 0);
        cx_class_t *ob = cls("NSObject");
        if (!ob) return kVTAllocationFailedErr;
        cx_define_class(&PX_c, &PX_m, "VTPixelTransferSession", ob, (u32)(sizeof(vtpx_t) - sizeof(void *)));
        cx_add_method(&PX_c, "dealloc", (void *)px_dealloc);
        cx_add_method(&PX_c, "_cfTypeID", (void *)px_typeid);
        px_ready = 1;
    }
    vtpx_t *p = (vtpx_t *)cx_alloc_instance(&PX_c);
    if (!p) return kVTAllocationFailedErr;
    p->magic = PX_MAGIC; p->live = 1; p->scaling = SC_NORMAL;
    p->props = objc_retain(mdict());
    *out = p;
    return 0;
}
void VTPixelTransferSessionInvalidate(void *s) { vtpx_t *p = px_as(s); if (p) p->live = 0; }

/* chaves que a transferência do mOS atende; as de hardware (aceleração, Metal, ASE) não existem aqui */
static const char *const px_keys[] = {
    "ScalingMode", "SourceCropRectangle", "DestinationRectangle", "DestinationCleanAperture", "DestinationPixelAspectRatio",
    "DownsamplingMode", "RealTime", "DestinationColorPrimaries", "DestinationTransferFunction", "DestinationYCbCrMatrix",
    "DestinationICCProfile",
};
static int px_known(const char *k) {
    for (unsigned i = 0; i < sizeof px_keys / sizeof px_keys[0]; i++) if (!strcmp(px_keys[i], k)) return 1;
    return 0;
}
/* VTSessionSetProperty (vscode_media.c) chama primeiro: 1 = era sessão de transferência, resultado em *rc */
int cx_vt_px_property(void *s, id key, id val, int *rc) {
    vtpx_t *p = px_as(s);
    if (!p) return 0;
    const char *k = vk(key);
    *rc = 0;
    if (!px_known(k)) { *rc = kVTPropertyNotSupportedErr; return 1; }
    if (!strcmp(k, "ScalingMode")) {
        const char *m = val && cx_is_str(val) ? cx_cstr(val) : 0;
        int mode = !m ? SC_NORMAL : !strcmp(m, "Normal") ? SC_NORMAL : !strcmp(m, "Letterbox") ? SC_LETTERBOX
                 : !strcmp(m, "Trim") ? SC_TRIM : !strcmp(m, "CropSourceToCleanAperture") ? SC_CROP_CLEAN : -1;
        if (mode < 0) { *rc = kVTParameterErr; return 1; }
        p->scaling = mode;
    }
    if (!strcmp(k, "DownsamplingMode") && val) {
        const char *m = cx_is_str(val) ? cx_cstr(val) : "";
        if (strcmp(m, "Decimate") && strcmp(m, "Average")) { *rc = kVTParameterErr; return 1; }
    }
    if (val) MSG(void, p->props, "setObject:forKey:", val, cx_str(k));
    else MSG(void, p->props, "removeObjectForKey:", cx_str(k));
    return 1;
}

u64 CVPixelBufferGetWidth(void *p);
u64 CVPixelBufferGetHeight(void *p);
u32 CVPixelBufferGetPixelFormatType(void *p);
u64 CVPixelBufferGetPlaneCount(void *p);
void *CVPixelBufferGetBaseAddress(void *p);
u64 CVPixelBufferGetBytesPerRow(void *p);
void *CVPixelBufferGetBaseAddressOfPlane(void *p, u64 i);
u64 CVPixelBufferGetBytesPerRowOfPlane(void *p, u64 i);
u64 CVPixelBufferGetHeightOfPlane(void *p, u64 i);
u64 CVPixelBufferGetWidthOfPlane(void *p, u64 i);
int CVPixelBufferLockBaseAddress(void *p, u64 f);
int CVPixelBufferUnlockBaseAddress(void *p, u64 f);
id CVBufferGetAttachment(void *b, id key, u32 *mode);
void CVBufferSetAttachment(void *b, id key, id val, u32 mode);
extern const void *kCVImageBufferYCbCrMatrixKey, *kCVImageBufferColorPrimariesKey, *kCVImageBufferTransferFunctionKey,
    *kCVImageBufferCleanApertureKey, *kCVImageBufferPixelAspectRatioKey, *kCVImageBufferICCProfileKey;

static void *plane(void *pb, int i) { return CVPixelBufferGetPlaneCount(pb) ? CVPixelBufferGetBaseAddressOfPlane(pb, (u64)i) : CVPixelBufferGetBaseAddress(pb); }
static u64 plane_bpr(void *pb, int i) { return CVPixelBufferGetPlaneCount(pb) ? CVPixelBufferGetBytesPerRowOfPlane(pb, (u64)i) : CVPixelBufferGetBytesPerRow(pb); }
static int src_ok(u32 f) {
    return f == FMT_BGRA || f == FMT_ARGB || f == FMT_RGBA || f == AVC_FMT_420V || f == AVC_FMT_420F || f == AVC_FMT_Y420 ||
           f == AVC_FMT_2VUY || f == AVC_FMT_YUVS;
}
static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* coeficientes Y'CbCr -> RGB (x1024): BT.601 ou BT.709; faixa de vídeo (16..235) ou cheia */
typedef struct { int cy, crv, cgu, cgv, cbu, off; } yuvk_t;
static yuvk_t yuv_coefs(int bt709, int full) {
    yuvk_t k;
    if (bt709) { k.crv = 1613; k.cgu = 192; k.cgv = 479; k.cbu = 1900; }   /* 1.5748, 0.1873, 0.4681, 1.8556 */
    else { k.crv = 1436; k.cgu = 352; k.cgv = 731; k.cbu = 1815; }         /* 1.402, 0.3441, 0.7141, 1.772 */
    if (full) { k.cy = 1024; k.off = 0; }
    else { k.cy = 1192; k.off = 16; k.crv = k.crv * 1167 / 1024; k.cgu = k.cgu * 1167 / 1024; k.cgv = k.cgv * 1167 / 1024; k.cbu = k.cbu * 1167 / 1024; }   /* 255/219 e 255/224 */
    return k;
}
static u32 yuv_px(const yuvk_t *k, int y, int u, int v) {
    int c = (y - k->off) * k->cy, d = u - 128, e = v - 128;
    int r = clamp8((c + k->crv * e + 512) >> 10), g = clamp8((c - k->cgu * d - k->cgv * e + 512) >> 10), b = clamp8((c + k->cbu * d + 512) >> 10);
    return 0xFF000000u | (u32)r << 16 | (u32)g << 8 | (u32)b;   /* BGRA na memória (little-endian) */
}
static int matrix_709(void *pb, int h) {
    id m = CVBufferGetAttachment(pb, (id)kCVImageBufferYCbCrMatrixKey, 0);
    const char *s = m && cx_is_str(m) ? cx_cstr(m) : 0;
    if (s) { for (const char *p = s; *p; p++) if (!strncmp(p, "709", 3)) return 1; return 0; }
    return h >= 720;   /* sem anexo: HD em BT.709, SD em BT.601 */
}
/* origem (já travada) -> BGRA compacto */
static void src_to_bgra(void *pb, u32 f, int w, int h, u32 *out) {
    if (f == FMT_BGRA || f == FMT_ARGB || f == FMT_RGBA) {
        const u8 *b = plane(pb, 0);
        u64 bpr = plane_bpr(pb, 0);
        for (int y = 0; y < h; y++) {
            const u8 *r = b + (u64)y * bpr;
            u32 *o = out + (size_t)y * w;
            for (int x = 0; x < w; x++, r += 4) {
                u8 B, G, R, A;
                if (f == FMT_BGRA) { B = r[0]; G = r[1]; R = r[2]; A = r[3]; }
                else if (f == FMT_ARGB) { A = r[0]; R = r[1]; G = r[2]; B = r[3]; }
                else { R = r[0]; G = r[1]; B = r[2]; A = r[3]; }
                o[x] = (u32)A << 24 | (u32)R << 16 | (u32)G << 8 | B;
            }
        }
        return;
    }
    yuvk_t k = yuv_coefs(matrix_709(pb, h), f == AVC_FMT_420F);
    if (f == AVC_FMT_420V || f == AVC_FMT_420F || f == AVC_FMT_Y420) {
        const u8 *Y = plane(pb, 0), *U = plane(pb, 1), *V = f == AVC_FMT_Y420 ? plane(pb, 2) : 0;
        u64 yb = plane_bpr(pb, 0), ub = plane_bpr(pb, 1), vb = f == AVC_FMT_Y420 ? plane_bpr(pb, 2) : 0;
        for (int y = 0; y < h; y++) {
            const u8 *ry = Y + (u64)y * yb, *ru = U + (u64)(y / 2) * ub, *rv = V ? V + (u64)(y / 2) * vb : 0;
            for (int x = 0; x < w; x++) {
                int u = rv ? ru[x / 2] : ru[(x / 2) * 2], v = rv ? rv[x / 2] : ru[(x / 2) * 2 + 1];
                out[(size_t)y * w + x] = yuv_px(&k, ry[x], u, v);
            }
        }
        return;
    }
    /* 4:2:2 empacotado: '2vuy' = Cb Y0 Cr Y1, 'yuvs' = Y0 Cb Y1 Cr */
    const u8 *b = plane(pb, 0);
    u64 bpr = plane_bpr(pb, 0);
    for (int y = 0; y < h; y++) {
        const u8 *r = b + (u64)y * bpr;
        for (int x = 0; x < w; x++) {
            const u8 *q = r + (x / 2) * 4;
            int Yv, u, v;
            if (f == AVC_FMT_2VUY) { u = q[0]; Yv = q[(x & 1) ? 3 : 1]; v = q[2]; }
            else { Yv = q[(x & 1) ? 2 : 0]; u = q[1]; v = q[3]; }
            out[(size_t)y * w + x] = yuv_px(&k, Yv, u, v);
        }
    }
}
static int rect_of(id d, sck_rect *r) {
    if (!d || !MSG(BOOL, d, "respondsToSelector:", sel_registerName("objectForKey:"))) return 0;
    id x = MSG(id, d, "objectForKey:", cx_str("X")), y = MSG(id, d, "objectForKey:", cx_str("Y"));
    id w = MSG(id, d, "objectForKey:", cx_str("Width")), h = MSG(id, d, "objectForKey:", cx_str("Height"));
    if (!w || !h) return 0;
    r->x = x ? MSG0(double, x, "doubleValue") : 0; r->y = y ? MSG0(double, y, "doubleValue") : 0;
    r->w = MSG0(double, w, "doubleValue"); r->h = MSG0(double, h, "doubleValue");
    return r->w > 0 && r->h > 0;
}
/* abertura limpa (kCVImageBufferCleanApertureKey): largura, altura e deslocamento do centro */
static int clean_aperture(void *pb, int w, int h, sck_rect *r) {
    id d = CVBufferGetAttachment(pb, (id)kCVImageBufferCleanApertureKey, 0);
    if (!d) return 0;
    id cw = MSG(id, d, "objectForKey:", cx_str("Width")), ch = MSG(id, d, "objectForKey:", cx_str("Height"));
    id ho = MSG(id, d, "objectForKey:", cx_str("HorizontalOffset")), vo = MSG(id, d, "objectForKey:", cx_str("VerticalOffset"));
    if (!cw || !ch) return 0;
    r->w = MSG0(double, cw, "doubleValue"); r->h = MSG0(double, ch, "doubleValue");
    r->x = (w - r->w) / 2 + (ho ? MSG0(double, ho, "doubleValue") : 0);
    r->y = (h - r->h) / 2 + (vo ? MSG0(double, vo, "doubleValue") : 0);
    return r->w > 0 && r->h > 0;
}
/* recorte inteiro da origem (dentro dos limites) */
static u32 *crop_bgra(const u32 *src, int w, int h, sck_rect c, int *cw, int *ch) {
    int x0 = (int)(c.x + 0.5), y0 = (int)(c.y + 0.5), x1 = (int)(c.x + c.w + 0.5), y1 = (int)(c.y + c.h + 0.5);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    if (x1 <= x0 || y1 <= y0) return 0;
    *cw = x1 - x0; *ch = y1 - y0;
    u32 *o = malloc((size_t)*cw * *ch * 4);
    if (!o) return 0;
    for (int y = 0; y < *ch; y++) memcpy(o + (size_t)y * *cw, src + (size_t)(y0 + y) * w + x0, (size_t)*cw * 4);
    return o;
}
/* BGRA compacto -> destino (já travado) */
static int bgra_to_dst(const u32 *img, int w, int h, void *pb, u32 f) {
    if (f == FMT_BGRA || f == FMT_ARGB || f == FMT_RGBA) {
        u8 *b = plane(pb, 0);
        u64 bpr = plane_bpr(pb, 0);
        for (int y = 0; y < h; y++) {
            u8 *r = b + (u64)y * bpr;
            for (int x = 0; x < w; x++, r += 4) {
                u32 p = img[(size_t)y * w + x];
                u8 A = (u8)(p >> 24), R = (u8)(p >> 16), G = (u8)(p >> 8), B = (u8)p;
                if (f == FMT_BGRA) { r[0] = B; r[1] = G; r[2] = R; r[3] = A; }
                else if (f == FMT_ARGB) { r[0] = A; r[1] = R; r[2] = G; r[3] = B; }
                else { r[0] = R; r[1] = G; r[2] = B; r[3] = A; }
            }
        }
        return 0;
    }
    int np = f == AVC_FMT_Y420 ? 3 : (f == AVC_FMT_420V || f == AVC_FMT_420F) ? 2 : 1;
    u8 *pl[3] = {0, 0, 0};
    size_t bpr[3] = {0, 0, 0};
    for (int i = 0; i < np; i++) { pl[i] = plane(pb, i); bpr[i] = (size_t)plane_bpr(pb, i); if (!pl[i]) return -1; }
    return avc_convert(AVC_SRC_BGRA, (const u8 *)img, (size_t)w * h * 4, w, h, f, pl, bpr);
}
/* mesmo formato e tamanho: plano a plano */
static int copy_planes(void *src, void *dst) {
    u64 n = CVPixelBufferGetPlaneCount(src);
    if (n != CVPixelBufferGetPlaneCount(dst)) return -1;
    for (u64 i = 0; i < (n ? n : 1); i++) {
        u8 *a = plane(src, (int)i), *b = plane(dst, (int)i);
        u64 sa = plane_bpr(src, (int)i), sb = plane_bpr(dst, (int)i);
        u64 rows = n ? CVPixelBufferGetHeightOfPlane(src, i) : CVPixelBufferGetHeight(src);
        u64 row = sa < sb ? sa : sb;
        if (!a || !b) return -1;
        for (u64 r = 0; r < rows; r++) memcpy(b + r * sb, a + r * sa, (size_t)row);
    }
    return 0;
}
static void px_attach(vtpx_t *p, void *dst) {
    static const struct { const char *prop; const void *const *key; } m[] = {
        {"DestinationColorPrimaries", &kCVImageBufferColorPrimariesKey},
        {"DestinationTransferFunction", &kCVImageBufferTransferFunctionKey},
        {"DestinationYCbCrMatrix", &kCVImageBufferYCbCrMatrixKey},
        {"DestinationCleanAperture", &kCVImageBufferCleanApertureKey},
        {"DestinationPixelAspectRatio", &kCVImageBufferPixelAspectRatioKey},
        {"DestinationICCProfile", &kCVImageBufferICCProfileKey},
    };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) {
        id v = MSG(id, p->props, "objectForKey:", cx_str(m[i].prop));
        if (v) CVBufferSetAttachment(dst, (id)*m[i].key, v, 1 /* kCVAttachmentMode_ShouldPropagate */);
    }
}
OSStatus_t VTPixelTransferSessionTransferImage(void *s, void *src, void *dst) {
    vtpx_t *p = px_as(s);
    if (!p || !p->live) return kVTInvalidSessionErr;
    if (!src || !dst) return kVTParameterErr;
    u32 sf = CVPixelBufferGetPixelFormatType(src), df = CVPixelBufferGetPixelFormatType(dst);
    int sw = (int)CVPixelBufferGetWidth(src), sh = (int)CVPixelBufferGetHeight(src);
    int dw = (int)CVPixelBufferGetWidth(dst), dh = (int)CVPixelBufferGetHeight(dst);
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return kVTParameterErr;
    id scrop = MSG(id, p->props, "objectForKey:", cx_str("SourceCropRectangle"));
    id drect = MSG(id, p->props, "objectForKey:", cx_str("DestinationRectangle"));
    if (CVPixelBufferLockBaseAddress(src, 1)) return kVTPixelTransferNotSupportedErr;
    if (CVPixelBufferLockBaseAddress(dst, 0)) { CVPixelBufferUnlockBaseAddress(src, 1); return kVTPixelTransferNotSupportedErr; }
    int rc = 0;
    if (sf == df && sw == dw && sh == dh && !scrop && !drect && p->scaling != SC_CROP_CLEAN) {
        if (copy_planes(src, dst)) rc = kVTPixelTransferNotSupportedErr;
    } else if (!src_ok(sf) || !(df == FMT_BGRA || df == FMT_ARGB || df == FMT_RGBA || avc_supported(df))) {
        rc = kVTPixelTransferNotSupportedErr;
    } else {
        u32 *full = malloc((size_t)sw * sh * 4), *out = malloc((size_t)dw * dh * 4);
        if (!full || !out) rc = kVTAllocationFailedErr;
        else {
            src_to_bgra(src, sf, sw, sh, full);
            u32 *img = full;
            int iw = sw, ih = sh;
            sck_rect c;
            if ((scrop && rect_of(scrop, &c)) || (p->scaling == SC_CROP_CLEAN && clean_aperture(src, sw, sh, &c))) {
                int cw, ch;
                u32 *cut = crop_bgra(full, sw, sh, c, &cw, &ch);
                if (cut) { img = cut; iw = cw; ih = ch; }
            }
            sck_rect area = {0, 0, dw, dh}, r;
            if (drect) rect_of(drect, &area);
            if (p->scaling == SC_LETTERBOX) r = sck_layout(iw, ih, dw, dh, 1, 1, area);
            else if (p->scaling == SC_TRIM) {   /* preenche a área sem distorcer: o excesso da origem fica de fora */
                double k = area.w / iw > area.h / ih ? area.w / iw : area.h / ih;
                r.w = iw * k; r.h = ih * k;
                r.x = area.x + (area.w - r.w) / 2; r.y = area.y + (area.h - r.h) / 2;
            } else r = area;
            /* fora da área de destino o mOS escreve preto (no macOS isso depende de WriteBlackPixelsOutsideDestRect;
             * sem ela, o destino fica como estava) */
            sck_place(img, iw, ih, iw, out, dw, dh, r, 0xFF000000u);
            if (p->scaling == SC_TRIM || drect) {   /* o que passou da área de destino volta a preto */
                for (int y = 0; y < dh; y++)
                    for (int x = 0; x < dw; x++)
                        if (x < (int)area.x || y < (int)area.y || x >= (int)(area.x + area.w) || y >= (int)(area.y + area.h))
                            out[(size_t)y * dw + x] = 0xFF000000u;
            }
            if (bgra_to_dst(out, dw, dh, dst, df)) rc = kVTPixelTransferNotSupportedErr;
            if (img != full) free(img);
        }
        free(full);
        free(out);
    }
    CVPixelBufferUnlockBaseAddress(dst, 0);
    CVPixelBufferUnlockBaseAddress(src, 1);
    if (!rc) px_attach(p, dst);
    return rc;
}

/* ================================================================ propriedades de qualquer sessão */
/* outras sessões que VTSessionSetProperties aceita (vscode_media.c pergunta) */
int cx_vt_other_session(void *s) { return px_as(s) || cx_vt_is_rot(s); }

static const char *const h264_profiles[] = {
    "H264_Baseline_AutoLevel", "H264_Main_AutoLevel", "H264_High_AutoLevel",
    "H264_Baseline_3_0", "H264_Baseline_3_1", "H264_Baseline_4_0", "H264_Baseline_4_1",
    "H264_Main_3_0", "H264_Main_3_1", "H264_Main_4_0", "H264_Main_4_1", "H264_Main_5_0",
    "H264_High_3_0", "H264_High_3_1", "H264_High_4_0", "H264_High_4_1", "H264_High_5_0",
};
/* formatos que o decodificador do mOS entrega (vscode_media.c vt_fmt_ok), do melhor para o pior */
static id dec_formats(void) {
    static const u32 f[] = {AVC_FMT_420V, AVC_FMT_420F, AVC_FMT_Y420, AVC_FMT_2VUY, AVC_FMT_YUVS, AVC_FMT_BGRA};
    id a = MSG0(id, (id)cls("NSMutableArray"), "array");
    for (unsigned i = 0; i < sizeof f / sizeof f[0]; i++) MSG(void, a, "addObject:", num_i(f[i]));
    return a;
}

/* VTSessionCopyProperty (vscode_media.c) chama primeiro: 1 = respondeu aqui, resultado em *rc */
int cx_vt_copy_property(void *s, id key, void **out, int *rc) {
    if (cx_vt_rot_copy(s, key, out, rc)) return 1;
    const char *k = vk(key);
    vtpx_t *p = px_as(s);
    if (p) {
        *rc = 0;
        if (!px_known(k)) { *rc = kVTPropertyNotSupportedErr; return 1; }
        id v = MSG(id, p->props, "objectForKey:", cx_str(k));
        if (!v && !strcmp(k, "ScalingMode")) v = cx_str("Normal");
        if (!v && !strcmp(k, "RealTime")) v = cfbool(0);
        *out = v ? objc_retain(v) : 0;
        return 1;
    }
    int kind = cx_vt_session_kind(s);
    if (kind == VK_ENC) {
        id v = 0;
        if (!strcmp(k, "UsingHardwareAcceleratedVideoEncoder")) v = cfbool(0);
        else if (!strcmp(k, "EncoderID")) v = cx_str("com.mos.openh264");
        else if (!strcmp(k, "AllowTemporalCompression")) v = cfbool(1);   /* quadros P */
        else if (!strcmp(k, "AllowOpenGOP")) v = cfbool(0);               /* sem quadros B, GOP sempre fechado */
        else return 0;                                                     /* o resto: vscode_media.c */
        *rc = 0;
        *out = objc_retain(v);
        return 1;
    }
    if (kind == VK_DEC) {
        id v = 0;
        if (!strcmp(k, "UsingHardwareAcceleratedVideoDecoder")) v = cfbool(0);
        else if (!strcmp(k, "SupportedPixelFormatsOrderedByQuality") || !strcmp(k, "SupportedPixelFormatsOrderedByPerformance")) v = dec_formats();
        else return 0;
        *rc = 0;
        *out = objc_retain(v);
        return 1;
    }
    return 0;
}

/* o dicionário de propriedades suportadas de cada sessão: as chaves que o mOS atende */
static id supported_dict(void *s) {
    id d = mdict();
    int kind = cx_vt_session_kind(s);
    if (kind == VK_ENC) {
        static const char *const ent[] = {"CAVLC", "CABAC"};
        const char *nums[] = {"AverageBitRate", "ExpectedFrameRate", "MaxKeyFrameInterval", "MaxKeyFrameIntervalDuration"};
        for (int i = 0; i < 4; i++) dset(d, pinfo("Number", 0, 1, 0), nums[i]);
        id q = pinfo("Number", 0, 1, 0);
        dset(q, num_d(0), "SupportedValueMinimum");
        dset(q, num_d(1), "SupportedValueMaximum");
        dset(d, q, "Quality");
        dset(d, pinfo(0, 0, 1, 0), "DataRateLimits");
        const char *bools[] = {"RealTime", "AllowFrameReordering", "AllowTemporalCompression", "AllowOpenGOP"};
        for (int i = 0; i < 4; i++) dset(d, pinfo("Boolean", 0, 1, 0), bools[i]);
        dset(d, pinfo("Enumeration", 0, 1, strlist(ent, 2)), "H264EntropyMode");
        dset(d, pinfo("Enumeration", 0, 1, strlist(h264_profiles, (int)(sizeof h264_profiles / sizeof h264_profiles[0]))), "ProfileLevel");
        dset(d, pinfo("Number", 1, 0, 0), "NumberOfPendingFrames");
        dset(d, pinfo("Boolean", 1, 0, 0), "UsingHardwareAcceleratedVideoEncoder");
        dset(d, pinfo(0, 1, 0, 0), "EncoderID");
    } else if (kind == VK_DEC) {
        dset(d, pinfo("Boolean", 1, 0, 0), "UsingHardwareAcceleratedVideoDecoder");
        dset(d, pinfo(0, 1, 0, 0), "SupportedPixelFormatsOrderedByQuality");
        dset(d, pinfo(0, 1, 0, 0), "SupportedPixelFormatsOrderedByPerformance");
    } else if (px_as(s)) {
        static const char *const modes[] = {"Normal", "CropSourceToCleanAperture", "Letterbox", "Trim"};
        static const char *const down[] = {"Decimate", "Average"};
        dset(d, pinfo("Enumeration", 0, 1, strlist(modes, 4)), "ScalingMode");
        dset(d, pinfo("Enumeration", 0, 1, strlist(down, 2)), "DownsamplingMode");
        dset(d, pinfo("Boolean", 0, 1, 0), "RealTime");
        for (unsigned i = 0; i < sizeof px_keys / sizeof px_keys[0]; i++)
            if (strcmp(px_keys[i], "ScalingMode") && strcmp(px_keys[i], "DownsamplingMode") && strcmp(px_keys[i], "RealTime"))
                dset(d, pinfo(0, 0, 1, 0), px_keys[i]);
    } else if (cx_vt_is_rot(s)) {
        static const char *const rots[] = {"Rotation_0", "Rotation_CW90", "Rotation_180", "Rotation_CCW90"};
        dset(d, pinfo("Enumeration", 0, 1, strlist(rots, 4)), "Rotation");
        dset(d, pinfo("Boolean", 0, 1, 0), "FlipHorizontalOrientation");
        dset(d, pinfo("Boolean", 0, 1, 0), "FlipVerticalOrientation");
    } else return 0;
    return d;
}
OSStatus_t VTSessionCopySupportedPropertyDictionary(void *s, id *out) {
    if (!out) return kVTParameterErr;
    *out = 0;
    id d = supported_dict(s);
    if (!d) return kVTInvalidSessionErr;
    *out = objc_retain(d);
    return 0;
}
/* as propriedades marcadas ShouldBeSerialized, com o valor atual de cada uma que a sessão sabe devolver */
OSStatus_t VTSessionCopySerializableProperties(void *s, void *alloc, id *out) {
    (void)alloc;
    if (!out) return kVTParameterErr;
    *out = 0;
    id sup = supported_dict(s);
    if (!sup) return kVTInvalidSessionErr;
    id res = mdict();
    id keys = MSG0(id, sup, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        id info = MSG(id, sup, "objectForKey:", k);
        id ser = MSG(id, info, "objectForKey:", cx_str("ShouldBeSerialized"));
        if (!ser || !MSG0(BOOL, ser, "boolValue")) continue;
        void *v = 0;
        if (VTSessionCopyProperty(s, k, 0, &v) == 0 && v) { MSG(void, res, "setObject:forKey:", (id)v, k); objc_release((id)v); }
    }
    *out = objc_retain(res);
    return 0;
}

/* as variantes por tipo: no macOS são a mesma VTSession */
#define FWD(prefix)                                                                                                  \
    OSStatus_t prefix##SetProperty(void *s, id k, id v) { return VTSessionSetProperty(s, k, v); }                    \
    OSStatus_t prefix##SetProperties(void *s, id d) { return VTSessionSetProperties(s, d); }                         \
    OSStatus_t prefix##CopyProperty(void *s, id k, void *a, void *o) { return VTSessionCopyProperty(s, k, a, o); }   \
    OSStatus_t prefix##CopySupportedPropertyDictionary(void *s, id *o) { return VTSessionCopySupportedPropertyDictionary(s, o); } \
    OSStatus_t prefix##CopySerializableProperties(void *s, void *a, id *o) { return VTSessionCopySerializableProperties(s, a, o); }
FWD(VTCompressionSession)
FWD(VTDecompressionSession)
FWD(VTPixelTransferSession)
FWD(VTPixelRotationSession)

/* ================================================================ descompressão: opções por quadro e várias imagens */
/* As opções por quadro (kVTDecodeFrameOptionKey_*) ajustam o recorte do analisador de conteúdo, que o mOS não tem:
 * o quadro decodifica igual. */
OSStatus_t VTDecompressionSessionDecodeFrameWithOptions(void *s, void *sb, u32 flags, id opts, void *ref, u32 *info) {
    (void)opts;
    return VTDecompressionSessionDecodeFrame(s, sb, flags, ref, info);
}
OSStatus_t VTDecompressionSessionDecodeFrameWithOptionsAndOutputHandler(void *s, void *sb, u32 flags, id opts, u32 *info, void *handler) {
    (void)opts;
    return VTDecompressionSessionDecodeFrameWithOutputHandler(s, sb, flags, info, handler);
}
/* O decodificador do mOS (H.264) entrega sempre uma imagem por quadro: o bloco capaz de várias imagens recebe a
 * imagem com o CMTaggedBufferGroup NULL, como o macOS faz com conteúdo de uma camada só. O adaptador é um bloco com
 * cópia/descarte que segura o bloco do app até a saída daquele quadro. */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, OSStatus_t, u32, void *, void *, vx_time_t, vx_time_t); } mi_user_t;
typedef struct { unsigned long reserved, size; void (*copy)(void *, const void *); void (*dispose)(const void *); } mi_desc_t;
typedef struct { void *isa; int flags, reserved; void *invoke; const mi_desc_t *desc; mi_user_t *user; } mi_blk_t;
extern char _NSConcreteStackBlock[];
static void mi_copy(void *dst, const void *src) { ((mi_blk_t *)dst)->user = _Block_copy(((const mi_blk_t *)src)->user); }
static void mi_dispose(const void *b) { _Block_release(((const mi_blk_t *)b)->user); }
static const mi_desc_t mi_desc = {0, sizeof(mi_blk_t), mi_copy, mi_dispose};
static void mi_invoke(mi_blk_t *b, OSStatus_t st, u32 info, void *img, vx_time_t pts, vx_time_t dur) {
    if (b->user && b->user->invoke) b->user->invoke(b->user, st, info, img, 0, pts, dur);
}
static OSStatus_t mi_decode(void *s, void *sb, u32 flags, u32 *info, void *handler) {
    if (!handler) return kVTParameterErr;
    mi_blk_t b = {_NSConcreteStackBlock, 1 << 25 /* BLOCK_HAS_COPY_DISPOSE */, 0, (void *)mi_invoke, &mi_desc, handler};
    return VTDecompressionSessionDecodeFrameWithOutputHandler(s, sb, flags, info, &b);
}
OSStatus_t VTDecompressionSessionDecodeFrameWithMultiImageCapableOutputHandler(void *s, void *sb, u32 flags, u32 *info, void *handler) {
    return mi_decode(s, sb, flags, info, handler);
}
OSStatus_t VTDecompressionSessionDecodeFrameWithOptionsAndMultiImageCapableOutputHandler(void *s, void *sb, u32 flags, id opts, u32 *info, void *handler) {
    (void)opts;
    return mi_decode(s, sb, flags, info, handler);
}
/* A callback de várias imagens só é chamada para saída MV-HEVC; o H.264 do mOS sai sempre pela callback normal. */
OSStatus_t VTDecompressionSessionSetMultiImageCallback(void *s, void *cb, void *ref) {
    (void)ref;
    if (cx_vt_session_kind(s) != VK_DEC) return kVTInvalidSessionErr;
    return cb ? 0 : kVTParameterErr;
}

/* ================================================================ compressão: passadas e várias imagens */
/* O codificador do mOS faz uma passada só (kVTCompressionPropertyKey_MultiPassStorage não é aceita): a passada que o
 * app começa é a única, e EndPass responde que não precisa de outra. */
OSStatus_t VTCompressionSessionBeginPass(void *s, u32 flags, u32 *reserved) {
    (void)flags; (void)reserved;
    return cx_vt_session_kind(s) == VK_ENC ? 0 : kVTInvalidSessionErr;
}
OSStatus_t VTCompressionSessionEndPass(void *s, u8 *further, u32 *reserved) {
    (void)reserved;
    if (further) *further = 0;
    return cx_vt_session_kind(s) == VK_ENC ? 0 : kVTInvalidSessionErr;
}
/* Quadro de várias imagens é MV-HEVC (vídeo estéreo); o mOS não tem codificador HEVC. */
OSStatus_t VTCompressionSessionEncodeMultiImageFrame(void *s, void *group, vx_time_t pts, vx_time_t dur, id props, void *ref, u32 *info) {
    (void)pts; (void)dur; (void)props; (void)ref;
    if (info) *info = 0;
    if (cx_vt_session_kind(s) != VK_ENC) return kVTInvalidSessionErr;
    return group ? kVTCouldNotFindVideoEncoderErr : kVTParameterErr;
}
OSStatus_t VTCompressionSessionEncodeMultiImageFrameWithOutputHandler(void *s, void *group, vx_time_t pts, vx_time_t dur, id props, u32 *info, void *handler) {
    (void)pts; (void)dur; (void)props;
    if (info) *info = 0;
    if (cx_vt_session_kind(s) != VK_ENC) return kVTInvalidSessionErr;
    return group && handler ? kVTCouldNotFindVideoEncoderErr : kVTParameterErr;
}
u8 VTIsStereoMVHEVCEncodeSupported(void) { return 0; }
u8 VTIsStereoMVHEVCDecodeSupported(void) { return 0; }

/* ================================================================ VTFrameSilo (em memória) */
/* As amostras ficam na memória, em ordem de decodificação; o arquivo de apoio do macOS é um detalhe de implementação
 * (o header avisa que o ponteiro devolvido pode não ser o mesmo que entrou). */
#define SILO_MAGIC 0x53494C4Fu
typedef struct {
    cx_class_t *isa;
    u32 magic;
    vx_range_t range;            /* faixa válida (pode ser inválida: progresso 0) */
    void **sb; vx_time_t *dts;   /* amostras retidas e o instante de decodificação de cada uma */
    long n, cap;
    vx_range_t *pass; long npass;   /* faixas da passada atual (0 = primeira passada) */
    vx_time_t last; int has_last;
} silo_t;
static cx_class_t SILO_c, SILO_m;
static int silo_ready;
static void silo_dealloc(id s, SEL c) {
    silo_t *f = (silo_t *)s;
    for (long i = 0; i < f->n; i++) objc_release((id)f->sb[i]);
    free(f->sb); free(f->dts); free(f->pass);
    f->sb = 0; f->dts = 0; f->pass = 0; f->n = 0; f->magic = 0;
    IMP sup = cx_lookup(cls("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static u64 silo_typeid(id s, SEL c) { (void)s; (void)c; return VT_TYPEID_FRAME_SILO; }
static silo_t *silo_as(void *p) {
    silo_t *f = p;
    if (!f || ((u64)f & 7) || !silo_ready || f->isa != &SILO_c || f->magic != SILO_MAGIC) return 0;
    return f;
}
static int t_ok(vx_time_t t) { return (t.flags & 1) && !(t.flags & 0x1C); }   /* válido e numérico */
static int range_ok(vx_range_t r) { return t_ok(r.start) && t_ok(r.duration) && r.duration.value >= 0; }
static vx_time_t t_end(vx_range_t r) {
    vx_time_t e = r.start;
    double s = CMTimeGetSeconds(r.start) + CMTimeGetSeconds(r.duration);
    i32 ts = r.start.timescale > r.duration.timescale ? r.start.timescale : r.duration.timescale;
    if (ts <= 0) ts = 600;
    e.timescale = ts;
    e.value = (i64)(s * ts + (s >= 0 ? 0.5 : -0.5));
    if (r.start.timescale == r.duration.timescale) e.value = r.start.value + r.duration.value;
    return e;
}
static int in_range(vx_range_t r, vx_time_t t) { return CMTimeCompare(t, r.start) >= 0 && CMTimeCompare(t, t_end(r)) < 0; }
static vx_time_t sample_dts(void *sb) {
    vx_time_t t = CMSampleBufferGetDecodeTimeStamp(sb);
    return t_ok(t) ? t : CMSampleBufferGetPresentationTimeStamp(sb);
}
u64 VTFrameSiloGetTypeID(void) { return VT_TYPEID_FRAME_SILO; }
OSStatus_t VTFrameSiloCreate(void *alloc, id url, vx_range_t range, id options, void **out) {
    (void)alloc; (void)url; (void)options;
    if (!out) return kVTParameterErr;
    *out = 0;
    if (!silo_ready) {
        cx_objc_boot(0, 0);
        cx_class_t *ob = cls("NSObject");
        if (!ob) return kVTAllocationFailedErr;
        cx_define_class(&SILO_c, &SILO_m, "VTFrameSilo", ob, (u32)(sizeof(silo_t) - sizeof(void *)));
        cx_add_method(&SILO_c, "dealloc", (void *)silo_dealloc);
        cx_add_method(&SILO_c, "_cfTypeID", (void *)silo_typeid);
        silo_ready = 1;
    }
    silo_t *f = (silo_t *)cx_alloc_instance(&SILO_c);
    if (!f) return kVTAllocationFailedErr;
    f->magic = SILO_MAGIC;
    f->range = range;
    *out = f;
    return 0;
}
OSStatus_t VTFrameSiloAddSampleBuffer(void *silo, void *sb) {
    silo_t *f = silo_as(silo);
    if (!f || !sb) return kVTParameterErr;
    vx_time_t t = sample_dts(sb);
    if (!t_ok(t)) return kVTFrameSiloInvalidTimeStampErr;
    if (f->has_last && CMTimeCompare(t, f->last) <= 0) return kVTFrameSiloInvalidTimeStampErr;   /* estritamente crescente */
    if (f->npass) {
        int inside = 0;
        for (long i = 0; i < f->npass && !inside; i++) inside = in_range(f->pass[i], t);
        if (!inside) return kVTFrameSiloInvalidTimeStampErr;
    }
    if (f->n == f->cap) {
        long nc = f->cap ? f->cap * 2 : 64;
        void **a = realloc(f->sb, (size_t)nc * sizeof *a);
        if (!a) return kVTAllocationFailedErr;
        f->sb = a;
        vx_time_t *d = realloc(f->dts, (size_t)nc * sizeof *d);
        if (!d) return kVTAllocationFailedErr;
        f->dts = d;
        f->cap = nc;
    }
    long at = f->n;   /* posição em ordem de decodificação (nas passadas seguintes entra no meio) */
    while (at > 0 && CMTimeCompare(f->dts[at - 1], t) > 0) at--;
    for (long i = f->n; i > at; i--) { f->sb[i] = f->sb[i - 1]; f->dts[i] = f->dts[i - 1]; }
    f->sb[at] = objc_retain((id)sb);
    f->dts[at] = t;
    f->n++;
    f->last = t; f->has_last = 1;
    return 0;
}
OSStatus_t VTFrameSiloSetTimeRangesForNextPass(void *silo, long count, const vx_range_t *ranges) {
    silo_t *f = silo_as(silo);
    if (!f || count <= 0 || !ranges) return kVTParameterErr;
    for (long i = 0; i < count; i++) {   /* numéricas, em ordem e sem sobreposição */
        if (!range_ok(ranges[i])) return kVTFrameSiloInvalidTimeRangeErr;
        if (i && CMTimeCompare(ranges[i].start, t_end(ranges[i - 1])) < 0) return kVTFrameSiloInvalidTimeRangeErr;
    }
    vx_range_t *p = malloc((size_t)count * sizeof *p);
    if (!p) return kVTAllocationFailedErr;
    memcpy(p, ranges, (size_t)count * sizeof *p);
    free(f->pass);
    f->pass = p; f->npass = count;
    long w = 0;   /* as amostras dessas faixas saem; a passada nova as substitui */
    for (long i = 0; i < f->n; i++) {
        int drop = 0;
        for (long j = 0; j < count && !drop; j++) drop = in_range(p[j], f->dts[i]);
        if (drop) objc_release((id)f->sb[i]);
        else { f->sb[w] = f->sb[i]; f->dts[w] = f->dts[i]; w++; }
    }
    f->n = w;
    f->has_last = 0;
    return 0;
}
OSStatus_t VTFrameSiloGetProgressOfCurrentPass(void *silo, float *progress) {
    silo_t *f = silo_as(silo);
    if (!f || !progress) return kVTParameterErr;
    *progress = 0;
    const vx_range_t *r = f->npass ? f->pass : &f->range;
    long nr = f->npass ? f->npass : 1;
    double total = 0, done = 0;
    for (long i = 0; i < nr; i++) {
        if (!range_ok(r[i])) return f->npass ? kVTFrameSiloInvalidTimeRangeErr : 0;
        double d = CMTimeGetSeconds(r[i].duration);
        total += d;
        if (!f->has_last) continue;
        double a = CMTimeGetSeconds(r[i].start), now = CMTimeGetSeconds(f->last);
        if (now >= a + d) done += d;
        else if (now > a) done += now - a;
    }
    if (total > 0) *progress = (float)(done / total > 1 ? 1 : done / total);
    return 0;
}
typedef OSStatus_t (*silo_fn)(void *refcon, void *sb);
typedef struct { void *isa; int flags, reserved; OSStatus_t (*invoke)(void *, void *); } silo_blk_t;
static OSStatus_t silo_each(silo_t *f, vx_range_t range, silo_fn fn, void *refcon, silo_blk_t *blk) {
    int all = !t_ok(range.start);   /* kCMTimeRangeInvalid: todas */
    for (long i = 0; i < f->n; i++) {
        if (!all && !in_range(range, f->dts[i])) continue;
        void *sb = objc_retain((id)f->sb[i]);   /* o callback pode mexer no silo */
        OSStatus_t st = fn ? fn(refcon, sb) : blk->invoke(blk, sb);
        objc_release((id)sb);
        if (st) return st;
    }
    return 0;
}
OSStatus_t VTFrameSiloCallFunctionForEachSampleBuffer(void *silo, vx_range_t range, void *refcon, silo_fn fn) {
    silo_t *f = silo_as(silo);
    if (!f || !fn) return kVTParameterErr;
    return silo_each(f, range, fn, refcon, 0);
}
OSStatus_t VTFrameSiloCallBlockForEachSampleBuffer(void *silo, vx_range_t range, void *handler) {
    silo_t *f = silo_as(silo);
    silo_blk_t *b = handler;
    if (!f || !b || !b->invoke) return kVTParameterErr;
    return silo_each(f, range, 0, 0, b);
}

/* ================================================================ VTMultiPassStorage */
/* Guarda o que o codificador precisa entre passadas. O codificador do mOS é de uma passada, então o armazenamento
 * existe (o app pode criar e fechar) mas nenhuma sessão o aceita como kVTCompressionPropertyKey_MultiPassStorage. */
#define MPS_MAGIC 0x4D505331u
typedef struct { cx_class_t *isa; u32 magic; int closed; vx_range_t range; } mps_t;
static cx_class_t MPS_c, MPS_m;
static int mps_ready;
static u64 mps_typeid(id s, SEL c) { (void)s; (void)c; return VT_TYPEID_MULTIPASS; }
u64 VTMultiPassStorageGetTypeID(void) { return VT_TYPEID_MULTIPASS; }
OSStatus_t VTMultiPassStorageCreate(void *alloc, id url, vx_range_t range, id options, void **out) {
    (void)alloc; (void)url; (void)options;
    if (!out) return kVTParameterErr;
    *out = 0;
    if (!mps_ready) {
        cx_objc_boot(0, 0);
        cx_class_t *ob = cls("NSObject");
        if (!ob) return kVTAllocationFailedErr;
        cx_define_class(&MPS_c, &MPS_m, "VTMultiPassStorage", ob, (u32)(sizeof(mps_t) - sizeof(void *)));
        cx_add_method(&MPS_c, "_cfTypeID", (void *)mps_typeid);
        mps_ready = 1;
    }
    mps_t *m = (mps_t *)cx_alloc_instance(&MPS_c);
    if (!m) return kVTAllocationFailedErr;
    m->magic = MPS_MAGIC; m->range = range;
    *out = m;
    return 0;
}
OSStatus_t VTMultiPassStorageClose(void *s) {
    mps_t *m = s;
    if (!m || ((u64)m & 7) || !mps_ready || m->isa != &MPS_c || m->magic != MPS_MAGIC) return kVTMultiPassStorageInvalidErr;
    m->closed = 1;
    return 0;
}

/* ================================================================ extensões, hardware e serviços que o mOS não tem */
/* Decodificadores e processadores RAW de terceiros vêm como extensões de mídia (MediaExtension) do macOS; o mOS não
 * carrega extensões, então nenhum formato é atendido por uma. */
OSStatus_t VTCopyVideoDecoderExtensionProperties(void *fd, id *out) {
    if (!out) return kVTParameterErr;
    *out = 0;
    return fd ? kVTCouldNotFindExtensionErr : kVTParameterErr;
}
OSStatus_t VTCopyRAWProcessorExtensionProperties(void *fd, id *out) {
    if (!out) return kVTParameterErr;
    *out = 0;
    return fd ? kVTCouldNotFindExtensionErr : kVTParameterErr;
}
/* VTRAWProcessingSession: o processador RAW é sempre uma extensão (acima): nenhuma sessão pode ser criada, e as
 * funções que recebem uma sessão respondem kVTInvalidSessionErr. */
u64 VTRAWProcessingSessionGetTypeID(void) { return VT_TYPEID_RAW; }
OSStatus_t VTRAWProcessingSessionCreate(void *alloc, void *fd, id attrs, id opts, void **out) {
    (void)alloc; (void)attrs; (void)opts;
    if (!out) return kVTParameterErr;
    *out = 0;
    return fd ? kVTCouldNotFindExtensionErr : kVTParameterErr;
}
void VTRAWProcessingSessionInvalidate(void *s) { (void)s; }
OSStatus_t VTRAWProcessingSessionSetParameterChangedHandler(void *s, void *h) { (void)s; (void)h; return kVTInvalidSessionErr; }
OSStatus_t VTRAWProcessingSessionSetParameterChangedHander(void *s, void *h) { return VTRAWProcessingSessionSetParameterChangedHandler(s, h); }
OSStatus_t VTRAWProcessingSessionProcessFrame(void *s, void *pb, id opts, void *h) { (void)s; (void)pb; (void)opts; (void)h; return kVTInvalidSessionErr; }
OSStatus_t VTRAWProcessingSessionCompleteFrames(void *s) { (void)s; return kVTInvalidSessionErr; }
OSStatus_t VTRAWProcessingSessionCopyProcessingParameters(void *s, id *out) { (void)s; if (out) *out = 0; return kVTInvalidSessionErr; }
OSStatus_t VTRAWProcessingSessionSetProcessingParameters(void *s, id params) { (void)s; (void)params; return kVTInvalidSessionErr; }

/* VTMotionEstimationSession: no macOS é o estimador de movimento do hardware de vídeo, e o formato do buffer de
 * vetores que ele devolve não é público. Sem esse hardware, a sessão não é criada. */
u64 VTMotionEstimationSessionGetTypeID(void) { return VT_TYPEID_MOTION; }
OSStatus_t VTMotionEstimationSessionCreate(void *alloc, id opts, u32 w, u32 h, void **out) {
    (void)alloc; (void)opts;
    if (!out) return kVTParameterErr;
    *out = 0;
    return w && h ? kVTCouldNotCreateInstanceErr : kVTParameterErr;
}
OSStatus_t VTMotionEstimationSessionCopySourcePixelBufferAttributes(void *s, id *out) { (void)s; if (out) *out = 0; return kVTInvalidSessionErr; }
void VTMotionEstimationSessionInvalidate(void *s) { (void)s; }
OSStatus_t VTMotionEstimationSessionEstimateMotionVectors(void *s, void *ref, void *cur, u32 flags, id opts, void *h) {
    (void)s; (void)ref; (void)cur; (void)flags; (void)opts; (void)h;
    return kVTInvalidSessionErr;
}
OSStatus_t VTMotionEstimationSessionCompleteFrames(void *s) { (void)s; return kVTInvalidSessionErr; }

/* VTHDRPerFrameMetadataGenerationSession: gera metadados Dolby Vision por quadro, um serviço licenciado do macOS que
 * o mOS não tem. */
u64 VTHDRPerFrameMetadataGenerationSessionGetTypeID(void) { return VT_TYPEID_HDR_PER_FRAME; }
OSStatus_t VTHDRPerFrameMetadataGenerationSessionCreate(void *alloc, float fps, id opts, void **out) {
    (void)alloc; (void)opts;
    if (!out) return kVTParameterErr;
    *out = 0;
    return fps > 0 ? kVTCouldNotCreateInstanceErr : kVTParameterErr;
}
OSStatus_t VTHDRPerFrameMetadataGenerationSessionAttachMetadata(void *s, void *pb, u8 scene_change) {
    (void)s; (void)pb; (void)scene_change;
    return kVTInvalidSessionErr;
}
