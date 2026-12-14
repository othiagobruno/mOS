/*
 * Teste de host da casca CF do ImageIO (userland/libsystem/imageio_cf.inc) com uma CF mínima.
 *   gcc -O1 -DIIO_CF_HOST -Iuserland/libsystem -Itools tools/imageio_cf_host.c userland/libsystem/imageio.c \
 *     userland/libsystem/iio_xmp.c -lz -lm -o /tmp/imageio_cf_host && /tmp/imageio_cf_host
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "iio_cf_host.h"

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;

/* ---------------------------------------------------------------- CF mínima */
char cf_str_isa[16] __asm__("__CFConstantStringClassReference");
static cx_class_t num_c = {"num"}, bool_c = {"bool"}, dict_c = {"dict"}, data_c = {"data"}, arr_c = {"arr"}, img_c = {"img"},
                  prov_c = {"prov"}, col_c = {"col"}, cs_c = {"cs"}, ns_c = {"NSObject"};
typedef struct { void *isa; u64 flags; const char *s; u64 n; } str_t;
typedef struct { void *isa; double d; } num_t;
typedef struct { void *isa; int n; void *k[96], *v[96]; } dict_t;
typedef struct { void *isa; u8 *b; long n; } data_t;
typedef struct { void *isa; long n; void **v; } arr_t;
typedef struct { void *isa; int w, h; u32 *px; } img_t;
typedef struct { void *isa; const void *d; size_t n; } prov_t;
typedef struct { void *isa; double c[4]; } col_t;
static num_t t_true = {&bool_c, 1}, t_false = {&bool_c, 0};
void *kCFBooleanTrue = &t_true, *kCFBooleanFalse = &t_false;

static int is_str(const void *o) { return o && *(void **)o == (void *)cf_str_isa; }
void *CFStringCreateWithCString(void *a, const char *s, u32 e) {
    (void)a; (void)e;
    str_t *o = calloc(1, sizeof *o);
    o->isa = cf_str_isa; o->s = strdup(s); o->n = strlen(s);
    return o;
}
const char *cx_cstr(id o) { return is_str(o) ? ((str_t *)o)->s : 0; }
BOOL cx_is_str(id o) { return is_str(o); }
static int keq(const void *a, const void *b) { return a == b || (is_str(a) && is_str(b) && !strcmp(((str_t *)a)->s, ((str_t *)b)->s)); }
void *CFDictionaryCreateMutable(void *a, long c, const void *k, const void *v) { (void)a; (void)c; (void)k; (void)v; dict_t *d = calloc(1, sizeof *d); d->isa = &dict_c; return d; }
void CFDictionarySetValue(void *dd, const void *k, const void *v) {
    dict_t *d = dd;
    for (int i = 0; i < d->n; i++) if (keq(d->k[i], k)) { d->v[i] = (void *)v; return; }
    if (d->n < 96) { d->k[d->n] = (void *)k; d->v[d->n++] = (void *)v; }
}
void *CFDictionaryGetValue(void *dd, const void *k) {
    dict_t *d = dd;
    if (!d) return 0;
    for (int i = 0; i < d->n; i++) if (keq(d->k[i], k)) return d->v[i];
    return 0;
}
void *CFNumberCreate(void *a, long t, const void *p) {
    (void)a;
    num_t *n = calloc(1, sizeof *n);
    n->isa = &num_c;
    n->d = t == 13 ? *(const double *)p : (double)*(const long long *)p;
    return n;
}
u8 CFNumberGetValue(void *o, long t, void *out) {
    num_t *n = o;
    if (!n || (n->isa != &num_c && n->isa != &bool_c)) return 0;
    if (t == 13) *(double *)out = n->d; else *(long long *)out = (long long)n->d;
    return 1;
}
u8 CFBooleanGetValue(void *b) { return b && ((num_t *)b)->d != 0; }
u64 CFDictionaryGetTypeID(void) { return 18; }
u64 CFGetTypeID(void *o) {
    cx_class_t *c = *(cx_class_t **)o;
    if (is_str(o)) return 7;
    if (c == &dict_c) return 18;
    if (c == &arr_c) return 19;
    if (c == &data_c) return 20;
    if (c == &bool_c) return 21;
    if (c == &num_c) return 22;
    if (c->tid) return ((u64 (*)(void *, void *))c->tid)(o, 0);
    return 1;
}
u64 CFNumberGetTypeID(void) { return 22; }
u64 CFBooleanGetTypeID(void) { return 21; }
u64 CFDataGetTypeID(void) { return 20; }
void *CFDataCreate(void *a, const u8 *b, long n) { (void)a; data_t *d = calloc(1, sizeof *d); d->isa = &data_c; d->b = malloc((size_t)n + 1); memcpy(d->b, b, (size_t)n); d->n = n; return d; }
const u8 *CFDataGetBytePtr(void *d) { return ((data_t *)d)->b; }
long CFDataGetLength(void *d) { return ((data_t *)d)->n; }
void CFDataAppendBytes(void *dd, const u8 *b, long n) { data_t *d = dd; d->b = realloc(d->b, (size_t)(d->n + n)); memcpy(d->b + d->n, b, (size_t)n); d->n += n; }
void *CFArrayCreate(void *a, const void **v, long n, const void *cb) { (void)a; (void)cb; arr_t *r = calloc(1, sizeof *r); r->isa = &arr_c; r->n = n; r->v = calloc((size_t)n + 1, sizeof(void *)); memcpy(r->v, v, (size_t)n * sizeof(void *)); return r; }
/* WebP vem do motor web (iio_webp.c), fora deste teste */
int iio_webp(const u8 *d, size_t n, void *out) { (void)d; (void)n; (void)out; return -1; }
u64 CFArrayGetTypeID(void) { return 19; }
void *CFArrayCreateMutable(void *a, long c, const void *cb) { return CFArrayCreate(a, 0, 0, cb); }
void CFArrayAppendValue(void *aa, const void *v) { arr_t *a = aa; a->v = realloc(a->v, (size_t)(a->n + 1) * sizeof(void *)); a->v[a->n++] = (void *)v; }
long CFArrayGetCount(void *a) { return a ? ((arr_t *)a)->n : 0; }
void *CFArrayGetValueAtIndex(void *a, long i) { return ((arr_t *)a)->v[i]; }
long CFDictionaryGetCount(void *d) { return d ? ((dict_t *)d)->n : 0; }
void CFDictionaryGetKeysAndValues(void *dd, const void **k, const void **v) { dict_t *d = dd; for (int i = 0; i < d->n; i++) { if (k) k[i] = d->k[i]; if (v) v[i] = d->v[i]; } }
static int released_srcdst;
void CFRelease(void *o) {
    if (!o) return;
    cx_class_t *c = *(cx_class_t **)o;
    if (c && c->dealloc && c != (void *)cf_str_isa) { released_srcdst++; ((void (*)(void *, void *))c->dealloc)(o, 0); }
}
void *CFRetain(void *o) { return o; }
u8 CFURLGetFileSystemRepresentation(void *url, u8 r, u8 *buf, long max) { (void)r; snprintf((char *)buf, (size_t)max, "%s", cx_cstr(url)); return 1; }
void *CGDataProviderCreateWithData(void *info, const void *d, size_t n, void (*rel)(void *, const void *, size_t)) { (void)info; (void)rel; prov_t *p = calloc(1, sizeof *p); p->isa = &prov_c; p->d = d; p->n = n; return p; }
void CGDataProviderRelease(void *p) { free(p); }
void *CGDataProviderCopyData(void *p) { return CFDataCreate(0, ((prov_t *)p)->d, (long)((prov_t *)p)->n); }
static u32 last_info;
void *CGImageCreate(size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr, const void *cs, u32 info, void *prov, const void *dec, bool ip, int intent) {
    (void)bpc; (void)bpp; (void)cs; (void)dec; (void)ip; (void)intent;
    img_t *i = calloc(1, sizeof *i);
    i->isa = &img_c; i->w = (int)w; i->h = (int)h; i->px = malloc(w * h * 4);
    for (size_t y = 0; y < h; y++) memcpy(i->px + y * w, (const u8 *)((prov_t *)prov)->d + y * bpr, w * 4);
    last_info = info;
    return i;
}
void *CGColorSpaceCreateDeviceRGB(void) { static void *cs = &cs_c; return &cs; }
void CGColorSpaceRelease(void *s) { (void)s; }
int cx_cgimage_src(const void *img, const u8 **px, long *bpr, int *w, int *h, int *pm) {
    const img_t *i = img;
    if (!i || i->isa != &img_c) return 0;
    *px = (const u8 *)i->px; *bpr = i->w * 4; *w = i->w; *h = i->h; *pm = 0;
    return 1;
}
size_t CGColorGetNumberOfComponents(const void *c) { (void)c; return 4; }
const double *CGColorGetComponents(const void *c) { return ((const col_t *)c)->c; }
long cx_consumer_put(void *c, const void *b, size_t n) { CFDataAppendBytes(c, b, (long)n); return (long)n; }
void cx_object_free(id o) { free(o); }
void cx_cgimage_set_uti(void *img, const void *uti) { (void)img; (void)uti; }
void *CGColorSpaceCreateWithICCData(void *d) { (void)d; return 0; }
int CGColorSpaceGetModel(const void *s) { (void)s; return 1; }
cx_class_t *cx_class_named(const char *n) { return !strcmp(n, "NSObject") ? &ns_c : 0; }
cx_class_t *cx_define_class(cx_class_t *c, cx_class_t *m, const char *n, cx_class_t *s, u32 extra) { (void)m; (void)s; (void)extra; c->name = n; return c; }
static size_t inst_size(cx_class_t *c) { return !strcmp(c->name, "CGImageSource") ? 1024 : 1024; }
void cx_add_method(cx_class_t *c, const char *sel, void *imp) { if (!strcmp(sel, "dealloc")) c->dealloc = imp; else c->tid = imp; }
id cx_alloc_instance(cx_class_t *c) { id o = calloc(1, inst_size(c)); o->isa = c; return o; }

/* ---------------------------------------------------------------- declarações do ImageIO */
void *CGImageDestinationCreateWithData(void *, const void *, size_t, void *);
void *CGImageDestinationCreateWithURL(void *, const void *, size_t, void *);
void *CGImageDestinationCreateWithDataConsumer(void *, const void *, size_t, void *);
void CGImageDestinationAddImage(void *, void *, void *);
void CGImageDestinationAddImageFromSource(void *, void *, size_t, void *);
void CGImageDestinationSetProperties(void *, void *);
bool CGImageDestinationFinalize(void *);
void *CGImageSourceCreateWithData(void *, void *);
void *CGImageSourceCreateWithURL(void *, void *);
void *CGImageSourceCreateIncremental(void *);
void CGImageSourceUpdateData(void *, void *, bool);
int CGImageSourceGetStatus(void *);
size_t CGImageSourceGetCount(void *);
const void *CGImageSourceGetType(void *);
void *CGImageSourceCopyPropertiesAtIndex(void *, size_t, void *);
void *CGImageSourceCopyProperties(void *, void *);
void *CGImageSourceCreateImageAtIndex(void *, size_t, void *);
void *CGImageSourceCreateThumbnailAtIndex(void *, size_t, void *);
void *CGImageSourceCopyTypeIdentifiers(void);
u64 CGImageSourceGetTypeID(void);
const void *CGImageSourceGetTypeWithData(void *, void *, bool *);
int CGImageSourceSetAllowableTypes(void *);
extern const void *kCGImageSourceAllowableTypes;
extern const void *kCGImagePropertyPixelWidth, *kCGImagePropertyPixelHeight, *kCGImagePropertyHasAlpha, *kCGImagePropertyOrientation,
    *kCGImagePropertyGIFDictionary, *kCGImagePropertyGIFDelayTime, *kCGImagePropertyGIFLoopCount, *kCGImagePropertyDPIWidth,
    *kCGImageDestinationLossyCompressionQuality, *kCGImageSourceCreateThumbnailFromImageAlways, *kCGImageSourceThumbnailMaxPixelSize,
    *kCGImageSourceCreateThumbnailWithTransform, *kCGImagePropertyColorModel, *kCGImageDestinationBackgroundColor,
    *kCGImagePropertyTIFFDictionary, *kCGImagePropertyTIFFCompression, *kCGImageDestinationImageMaxPixelSize,
    *kCGImagePropertyGPSDictionary, *kCGImagePropertyGPSLatitude, *kCGImagePropertyGPSLatitudeRef, *kCGImagePropertyGPSTimeStamp,
    *kCGImagePropertyGPSAltitude;

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FALHA %s\n", m); fails++; } else printf("ok   %s\n", m); } while (0)
void *CGImageMetadataCreateMutable(void);
void *CGImageMetadataCreateMutableCopy(void *);
void *CGImageMetadataCreateFromXMPData(void *);
void *CGImageMetadataCreateXMPData(void *, void *);
void *CGImageMetadataTagCreate(void *, void *, void *, int, void *);
void *CGImageMetadataTagCopyValue(void *);
void *CGImageMetadataTagCopyName(void *);
void *CGImageMetadataTagCopyPrefix(void *);
void *CGImageMetadataTagCopyQualifiers(void *);
int CGImageMetadataTagGetType(void *);
void *CGImageMetadataCopyTags(void *);
void *CGImageMetadataCopyTagWithPath(void *, void *, void *);
void *CGImageMetadataCopyStringValueWithPath(void *, void *, void *);
u8 CGImageMetadataSetTagWithPath(void *, void *, void *, void *);
u8 CGImageMetadataSetValueWithPath(void *, void *, void *, void *);
u8 CGImageMetadataRemoveTagWithPath(void *, void *, void *);
u8 CGImageMetadataRegisterNamespaceForPrefix(void *, void *, void *, void **);
void CGImageMetadataEnumerateTagsUsingBlock(void *, void *, void *, void *);
void *CGImageMetadataCopyTagMatchingImageProperty(void *, void *, void *);
u8 CGImageMetadataSetValueMatchingImageProperty(void *, void *, void *, void *);
void *CGImageSourceCopyMetadataAtIndex(void *, size_t, void *);
void CGImageDestinationAddImageAndMetadata(void *, void *, void *, void *);
u8 CGImageDestinationCopyImageSource(void *, void *, void *, void **);
extern const void *kCGImageMetadataNamespaceDublinCore, *kCGImageMetadataPrefixDublinCore, *kCGImageMetadataEnumerateRecursively,
    *kCGImageDestinationMergeMetadata, *kCGImageDestinationMetadata, *kCGImagePropertyIPTCDictionary, *kCGImageDestinationDateTime, *kCGImageMetadataShouldExcludeGPS;
typedef struct { void *isa; int flags, res; void *invoke; void *desc; } blk_t;
static int enum_n, enum_hit;
static u8 enum_cb(void *b, void *path, void *tag) { (void)b; (void)tag; enum_n++; if (!strcmp(cx_cstr(path), "dc:subject[1]")) enum_hit = 1; return 1; }
static int contains(void *d, const char *needle) { data_t *x = d; size_t l = strlen(needle); for (long i = 0; i + (long)l <= x->n; i++) if (!memcmp(x->b + i, needle, l)) return 1; return 0; }
static double numv(void *d, const void *k) { double v = -1; void *n = CFDictionaryGetValue(d, k); if (n) CFNumberGetValue(n, 13, &v); return v; }
static void *mkdict(void) { return CFDictionaryCreateMutable(0, 0, 0, 0); }
static void *S(const char *s) { return CFStringCreateWithCString(0, s, 0); }
static const char *sval(void *meta, const char *p) { void *v = CGImageMetadataCopyStringValueWithPath(meta, 0, S(p)); return v ? cx_cstr(v) : ""; }
static void *N(double v) { return CFNumberCreate(0, 13, &v); }
static void *mkimg(int w, int h, u32 seed) {
    u32 *px = malloc((size_t)w * h * 4);
    for (int i = 0; i < w * h; i++) { seed = seed * 1103515245u + 12345u; px[i] = (i % 7 ? 0xFF000000u : 0x80000000u) | (seed >> 8 & 0xFFFFFF); }
    prov_t p = {&prov_c, px, (size_t)w * h * 4};
    void *img = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4, 0, 0, &p, 0, 0, 0);
    free(px);
    return img;
}

int main(void) {
    /* 1. PNG por CFData, ida e volta exata, propriedades */
    void *img = mkimg(20, 10, 7);
    void *data = CFDataCreate(0, (const u8 *)"", 0);
    void *dst = CGImageDestinationCreateWithData(data, S("public.png"), 1, 0);
    CHECK(dst, "destino PNG criado");
    CGImageDestinationAddImage(dst, img, 0);
    CHECK(CGImageDestinationFinalize(dst), "Finalize PNG");
    CHECK(!CGImageDestinationFinalize(dst), "segundo Finalize recusa");
    void *src = CGImageSourceCreateWithData(data, 0);
    CHECK(src && CGImageSourceGetCount(src) == 1, "fonte PNG com 1 imagem");
    CHECK(src && CFGetTypeID(src) == CGImageSourceGetTypeID(), "CFGetTypeID da fonte");
    CHECK(!strcmp(cx_cstr((id)CGImageSourceGetType(src)), "public.png"), "GetType = public.png");
    void *pr = CGImageSourceCopyPropertiesAtIndex(src, 0, 0);
    CHECK(numv(pr, kCGImagePropertyPixelWidth) == 20 && numv(pr, kCGImagePropertyPixelHeight) == 10, "PixelWidth/Height");
    CHECK(CFDictionaryGetValue(pr, kCGImagePropertyHasAlpha) == kCFBooleanTrue, "HasAlpha");
    CHECK(!strcmp(cx_cstr(CFDictionaryGetValue(pr, S("ColorModel"))), "RGB"), "ColorModel por chave de outro ponteiro");
    img_t *back = CGImageSourceCreateImageAtIndex(src, 0, 0);
    CHECK(back && back->w == 20 && !memcmp(back->px, ((img_t *)img)->px, 20 * 10 * 4), "pixels iguais depois da ida e volta");
    CHECK(last_info == (4u | 0x2000u), "bitmapInfo AlphaFirst|32Little com alfa");
    CFRelease(src);

    /* 2. GIF animado: atraso por quadro e repetições */
    data = CFDataCreate(0, (const u8 *)"", 0);
    dst = CGImageDestinationCreateWithData(data, S("com.compuserve.gif"), 3, 0);
    void *gp = mkdict(), *gd = mkdict();
    CFDictionarySetValue(gd, kCGImagePropertyGIFLoopCount, N(2));
    CFDictionarySetValue(gp, kCGImagePropertyGIFDictionary, gd);
    CGImageDestinationSetProperties(dst, gp);
    for (int i = 0; i < 3; i++) {
        void *fp = mkdict(), *fg = mkdict();
        CFDictionarySetValue(fg, kCGImagePropertyGIFDelayTime, N(0.2 + i * 0.1));
        CFDictionarySetValue(fp, kCGImagePropertyGIFDictionary, fg);
        CGImageDestinationAddImage(dst, mkimg(16, 12, (u32)i + 1), fp);
    }
    CHECK(CGImageDestinationFinalize(dst), "Finalize GIF animado");
    src = CGImageSourceCreateWithData(data, 0);
    CHECK(CGImageSourceGetCount(src) == 3, "GIF com 3 quadros");
    void *cp = CGImageSourceCopyProperties(src, 0);
    CHECK(numv(CFDictionaryGetValue(cp, kCGImagePropertyGIFDictionary), kCGImagePropertyGIFLoopCount) == 2, "LoopCount 2");
    pr = CGImageSourceCopyPropertiesAtIndex(src, 2, 0);
    CHECK(numv(CFDictionaryGetValue(pr, kCGImagePropertyGIFDictionary), kCGImagePropertyGIFDelayTime) == 0.4, "DelayTime do quadro 3 = 0.4");
    CHECK(!CGImageSourceCreateImageAtIndex(src, 3, 0), "índice fora devolve NULL");

    /* 3. JPEG com orientação, miniatura com transformação e limite */
    data = CFDataCreate(0, (const u8 *)"", 0);
    dst = CGImageDestinationCreateWithData(data, S("public.jpeg"), 1, 0);
    void *jp = mkdict();
    CFDictionarySetValue(jp, kCGImageDestinationLossyCompressionQuality, N(0.9));
    CFDictionarySetValue(jp, kCGImagePropertyOrientation, N(6));
    CFDictionarySetValue(jp, kCGImagePropertyDPIWidth, N(300));
    CGImageDestinationAddImage(dst, mkimg(20, 10, 3), jp);
    CHECK(CGImageDestinationFinalize(dst), "Finalize JPEG");
    src = CGImageSourceCreateWithData(data, 0);
    pr = CGImageSourceCopyPropertiesAtIndex(src, 0, 0);
    CHECK(numv(pr, kCGImagePropertyOrientation) == 6, "Orientation 6 gravada e lida");
    CHECK(numv(pr, kCGImagePropertyDPIWidth) == 300, "DPIWidth 300");
    CHECK(CFDictionaryGetValue(pr, kCGImagePropertyHasAlpha) == kCFBooleanFalse, "JPEG sem alfa");
    CHECK(!CGImageSourceCreateThumbnailAtIndex(src, 0, 0), "sem opção, sem miniatura");
    void *to = mkdict();
    CFDictionarySetValue(to, kCGImageSourceCreateThumbnailFromImageAlways, kCFBooleanTrue);
    CFDictionarySetValue(to, kCGImageSourceCreateThumbnailWithTransform, kCFBooleanTrue);
    CFDictionarySetValue(to, kCGImageSourceThumbnailMaxPixelSize, N(8));
    img_t *th = CGImageSourceCreateThumbnailAtIndex(src, 0, to);
    CHECK(th && th->w == 4 && th->h == 8, "miniatura girada 4x8");

    /* 3b. {GPS}: um APP1 Exif com IFD GPS posto logo depois do SOI do JPEG acima */
    {
        static const u8 tif[] = {
            'I', 'I', 42, 0, 8, 0, 0, 0,
            1, 0, 0x25, 0x88, 4, 0, 1, 0, 0, 0, 26, 0, 0, 0, 0, 0, 0, 0,   /* IFD0: ponteiro GPS -> 26 */
            4, 0,                                                       /* GPS: 4 entradas */
            1, 0, 2, 0, 2, 0, 0, 0, 'S', 0, 0, 0,                         /* LatitudeRef "S" */
            2, 0, 5, 0, 3, 0, 0, 0, 80, 0, 0, 0,                          /* Latitude -> 80 */
            7, 0, 5, 0, 3, 0, 0, 0, 104, 0, 0, 0,                         /* TimeStamp -> 104 */
            6, 0, 5, 0, 1, 0, 0, 0, 128, 0, 0, 0,                         /* Altitude -> 128 */
            0, 0, 0, 0,
            23, 0, 0, 0, 1, 0, 0, 0, 30, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,   /* 23 30 0 */
            18, 0, 0, 0, 1, 0, 0, 0, 56, 0, 0, 0, 1, 0, 0, 0, 9, 0, 0, 0, 1, 0, 0, 0,   /* 18:56:09 */
            0xE8, 3, 0, 0, 10, 0, 0, 0};                                                /* 100,0 m */
        data_t *jd = data;
        size_t seg = sizeof tif + 8, nn = (size_t)jd->n + 2 + seg;
        u8 *b = malloc(nn);
        memcpy(b, jd->b, 2);
        b[2] = 0xFF; b[3] = 0xE1; b[4] = (u8)(seg >> 8); b[5] = (u8)seg;
        memcpy(b + 6, "Exif\0\0", 6);
        memcpy(b + 12, tif, sizeof tif);
        memcpy(b + 12 + sizeof tif, jd->b + 2, (size_t)jd->n - 2);
        void *gsrc = CGImageSourceCreateWithData(CFDataCreate(0, b, (long)nn), 0);
        void *gp = CGImageSourceCopyPropertiesAtIndex(gsrc, 0, 0);
        void *g = gp ? CFDictionaryGetValue(gp, kCGImagePropertyGPSDictionary) : 0;
        CHECK(g != 0, "{GPS} presente");
        CHECK(g && fabs(numv(g, kCGImagePropertyGPSLatitude) - 23.5) < 1e-9, "GPS Latitude em graus decimais (23,5)");
        void *lr = g ? CFDictionaryGetValue(g, kCGImagePropertyGPSLatitudeRef) : 0;
        CHECK(lr && !strcmp(cx_cstr(lr), "S"), "GPS LatitudeRef S");
        void *ts = g ? CFDictionaryGetValue(g, kCGImagePropertyGPSTimeStamp) : 0;
        CHECK(ts && !strcmp(cx_cstr(ts), "18:56:09"), "GPS TimeStamp 18:56:09");
        CHECK(g && fabs(numv(g, kCGImagePropertyGPSAltitude) - 100) < 1e-9, "GPS Altitude 100");
        free(b);
    }

    /* 3c. SPI: tipo direto dos bytes e lista de tipos aceitos */
    {
        bool comp = 0;
        const void *ty = CGImageSourceGetTypeWithData(data, 0, &comp);
        CHECK(ty && !strcmp(cx_cstr((id)ty), "public.jpeg") && comp, "GetTypeWithData: public.jpeg, completo");
        CHECK(!CGImageSourceGetTypeWithData(CFDataCreate(0, (const u8 *)"ab", 2), 0, &comp) && !comp, "2 bytes: sem tipo, incompleto");
        /* lista da fonte (kCGImageSourceAllowableTypes); a do processo vale até o fim, então fica no fim do teste */
        const void *only_png[] = {S("public.png")};
        void *ao = mkdict();
        CFDictionarySetValue(ao, kCGImageSourceAllowableTypes, CFArrayCreate(0, only_png, 1, 0));
        CHECK(CGImageSourceGetCount(CGImageSourceCreateWithData(data, ao)) == 0, "JPEG fora da lista da fonte não decodifica");
        CHECK(CGImageSourceGetCount(CGImageSourceCreateWithData(data, 0)) == 1, "sem lista: decodifica");
    }

    /* 4. TIFF por URL, duas páginas, LZW pedido em {TIFF} */
    void *url = S("/tmp/mariana-cf.tif");
    dst = CGImageDestinationCreateWithURL(url, S("public.tiff"), 2, 0);
    void *tp = mkdict(), *td = mkdict();
    CFDictionarySetValue(td, kCGImagePropertyTIFFCompression, N(5));
    CFDictionarySetValue(tp, kCGImagePropertyTIFFDictionary, td);
    CGImageDestinationSetProperties(dst, tp);
    CGImageDestinationAddImage(dst, mkimg(9, 9, 1), 0);
    CGImageDestinationAddImageFromSource(dst, src, 0, 0);
    CHECK(CGImageDestinationFinalize(dst), "Finalize TIFF em arquivo");
    void *ts = CGImageSourceCreateWithURL(url, 0);
    CHECK(ts && CGImageSourceGetCount(ts) == 2, "TIFF com 2 páginas pela URL");
    pr = CGImageSourceCopyPropertiesAtIndex(ts, 1, 0);
    CHECK(numv(CFDictionaryGetValue(pr, kCGImagePropertyTIFFDictionary), kCGImagePropertyTIFFCompression) == 5, "{TIFF} Compression 5");
    CHECK(numv(pr, kCGImagePropertyOrientation) == 6, "página copiada da fonte leva a orientação");
    remove("/tmp/mariana-cf.tif");

    /* 5. incremental */
    void *inc = CGImageSourceCreateIncremental(0);
    CHECK(CGImageSourceGetStatus(inc) == -2, "incremental vazio: lendo cabeçalho");
    data_t *full = data;
    void *half = CFDataCreate(0, full->b, full->n / 2);
    CGImageSourceUpdateData(inc, half, 0);
    CHECK(CGImageSourceGetStatus(inc) == -1, "metade: incompleto");
    CGImageSourceUpdateData(inc, data, 1);
    CHECK(CGImageSourceGetStatus(inc) == 0 && CGImageSourceGetCount(inc) == 1, "completo depois do final");

    /* 6. recusas, consumidor, limite de tamanho, fundo do JPEG */
    CHECK(!CGImageDestinationCreateWithData(data, S("public.heic"), 1, 0), "tipo sem gravador: NULL");
    CHECK(!CGImageDestinationCreateWithData(data, S("public.png"), 0, 0), "count 0: NULL");
    void *cons = CFDataCreate(0, (const u8 *)"", 0);
    dst = CGImageDestinationCreateWithDataConsumer(cons, S("image/png"), 1, 0);
    void *mp = mkdict();
    CFDictionarySetValue(mp, kCGImageDestinationImageMaxPixelSize, N(5));
    CGImageDestinationAddImage(dst, mkimg(20, 10, 9), mp);
    CHECK(CGImageDestinationFinalize(dst), "Finalize por consumidor (MIME image/png)");
    src = CGImageSourceCreateWithData(cons, 0);
    pr = CGImageSourceCopyPropertiesAtIndex(src, 0, 0);
    CHECK(numv(pr, kCGImagePropertyPixelWidth) == 5 && numv(pr, kCGImagePropertyPixelHeight) == 3, "ImageMaxPixelSize 5 → 5x3");
    data = CFDataCreate(0, (const u8 *)"", 0);
    dst = CGImageDestinationCreateWithData(data, S("public.jpeg"), 1, 0);
    u32 clear = 0;
    prov_t cpv = {&prov_c, &clear, 4};
    col_t red = {&col_c, {1, 0, 0, 1}};
    void *bp = mkdict();
    CFDictionarySetValue(bp, kCGImageDestinationBackgroundColor, &red);
    CGImageDestinationAddImage(dst, CGImageCreate(1, 1, 8, 32, 4, 0, 0, &cpv, 0, 0, 0), bp);
    CGImageDestinationFinalize(dst);
    img_t *r = CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithData(data, 0), 0, 0);
    CHECK(r && (r->px[0] >> 16 & 255) > 200 && (r->px[0] >> 8 & 255) < 60, "alfa achatado sobre o fundo vermelho");
    arr_t *types = CGImageSourceCopyTypeIdentifiers();
    CHECK(types && types->n == 8, "8 tipos de leitura");

    /* 7. CGImageMetadata: criar, caminhos, XMP, enumerar, propriedades */
    void *md = CGImageMetadataCreateMutable();
    CHECK(CGImageMetadataSetValueWithPath(md, 0, S("dc:creator"), S("Mariana")), "SetValue dc:creator");
    const void *kw[2] = {S("praia"), S("sol")};
    void *ta = CGImageMetadataTagCreate((void *)kCGImageMetadataNamespaceDublinCore, (void *)kCGImageMetadataPrefixDublinCore, S("subject"), 2, CFArrayCreate(0, kw, 2, 0));
    CHECK(ta && CGImageMetadataTagGetType(ta) == 2, "TagCreate bag");
    CHECK(CGImageMetadataSetTagWithPath(md, 0, S("dc:subject"), ta), "SetTag dc:subject");
    CHECK(!strcmp(sval(md, "dc:subject[1]"), "sol"), "caminho com índice");
    CHECK(CGImageMetadataSetValueWithPath(md, 0, S("exif:Flash.Fired"), kCFBooleanTrue), "estrutura criada no caminho");
    CHECK(!strcmp(sval(md, "exif:Flash.Fired"), "True"), "campo de estrutura");
    CHECK(CGImageMetadataSetValueMatchingImageProperty(md, (void *)kCGImagePropertyTIFFDictionary, S("Orientation"), N(6)), "propriedade TIFF → tiff:Orientation");
    CHECK(!strcmp(sval(md, "tiff:Orientation"), "6"), "tiff:Orientation = 6");
    void *tm = CGImageMetadataCopyTagMatchingImageProperty(md, (void *)kCGImagePropertyIPTCDictionary, S("Keywords"));
    CHECK(tm && CFArrayGetCount(CGImageMetadataTagCopyValue(tm)) == 2, "IPTC Keywords → dc:subject");
    CHECK(CGImageMetadataRegisterNamespaceForPrefix(md, S("http://example.com/mos/1.0/"), S("mos"), 0), "namespace próprio");
    CHECK(CGImageMetadataSetValueWithPath(md, 0, S("mos:Teste"), S("ok")), "valor no namespace próprio");
    blk_t blk = {0, 0, 0, (void *)enum_cb, 0};
    void *eo = mkdict();
    CFDictionarySetValue(eo, kCGImageMetadataEnumerateRecursively, kCFBooleanTrue);
    CGImageMetadataEnumerateTagsUsingBlock(md, 0, eo, &blk);
    CHECK(enum_hit && enum_n >= 8, "enumeração recursiva");
    void *xd = CGImageMetadataCreateXMPData(md, 0);
    CHECK(xd && contains(xd, "x:xmpmeta") && contains(xd, "mos:Teste"), "CreateXMPData");
    void *md2 = CGImageMetadataCreateFromXMPData(xd);
    CHECK(md2 && !strcmp(sval(md2, "dc:subject[0]"), "praia") && !strcmp(sval(md2, "mos:Teste"), "ok") && !strcmp(sval(md2, "exif:Flash.Fired"), "True"), "XMP ida e volta");
    CHECK(CFArrayGetCount(CGImageMetadataCopyTags(md2)) == 5, "CopyTags: 5 propriedades");
    void *mc = CGImageMetadataCreateMutableCopy(md2);
    CHECK(CGImageMetadataRemoveTagWithPath(mc, 0, S("dc:subject[0]")) && !strcmp(sval(mc, "dc:subject[0]"), "sol"), "remove item do array");
    CHECK(CGImageMetadataRemoveTagWithPath(mc, 0, S("mos:Teste")) && !CGImageMetadataCopyTagWithPath(mc, 0, S("mos:Teste")), "remove propriedade");
    CHECK(!strcmp(sval(md2, "mos:Teste"), "ok"), "cópia independente");
    void *tq = CGImageMetadataTagCreate((void *)kCGImageMetadataNamespaceDublinCore, 0, S("title"), 5, mkdict());
    CHECK(tq && CGImageMetadataTagGetType(tq) == 5 && !strcmp(cx_cstr(CGImageMetadataTagCopyPrefix(tq)), "dc"), "prefixo deduzido do namespace");

    /* 8. destino com metadados e leitura de volta (JPEG, PNG, TIFF, GIF) */
    const char *fmts[4] = {"public.jpeg", "public.png", "public.tiff", "com.compuserve.gif"};
    for (int f = 0; f < 4; f++) {
        void *od = CFDataCreate(0, (const u8 *)"", 0);
        void *dd = CGImageDestinationCreateWithData(od, S(fmts[f]), 1, 0);
        CGImageDestinationAddImageAndMetadata(dd, mkimg(16, 8, 3), md, 0);
        CHECK(CGImageDestinationFinalize(dd), fmts[f]);
        void *rs = CGImageSourceCreateWithData(od, 0);
        CHECK(CGImageSourceGetCount(rs) == 1 && CGImageSourceCreateImageAtIndex(rs, 0, 0), "a imagem continua legível");
        void *rm = CGImageSourceCopyMetadataAtIndex(rs, 0, 0);
        CHECK(rm && !strcmp(sval(rm, "dc:creator"), "Mariana") && !strcmp(sval(rm, "dc:subject[1]"), "sol"), "XMP relido do arquivo");
        if (f == 0) {
            /* CopyImageSource: troca (mescla) sem recomprimir */
            void *nm = CGImageMetadataCreateMutable();
            CGImageMetadataSetValueWithPath(nm, 0, S("dc:creator"), S("Thiago"));
            void *co = mkdict();
            CFDictionarySetValue(co, kCGImageDestinationMetadata, nm);
            CFDictionarySetValue(co, kCGImageDestinationMergeMetadata, kCFBooleanTrue);
            CFDictionarySetValue(co, kCGImageDestinationDateTime, S("2026-11-16T10:00:00"));
            void *cd = CFDataCreate(0, (const u8 *)"", 0);
            void *cdst = CGImageDestinationCreateWithData(cd, S("public.jpeg"), 1, 0);
            CHECK(CGImageDestinationCopyImageSource(cdst, rs, co, 0), "CopyImageSource JPEG");
            void *cm = CGImageSourceCopyMetadataAtIndex(CGImageSourceCreateWithData(cd, 0), 0, 0);
            CHECK(cm && !strcmp(sval(cm, "dc:creator"), "Thiago") && !strcmp(sval(cm, "dc:subject[0]"), "praia") && !strcmp(sval(cm, "xmp:ModifyDate"), "2026-11-16T10:00:00"), "mescla: troca, mantém e data");
            void *png = CGImageDestinationCreateWithData(CFDataCreate(0, (const u8 *)"", 0), S("public.png"), 1, 0);
            CHECK(!CGImageDestinationCopyImageSource(png, rs, co, 0), "CopyImageSource recusa outro formato");
            FILE *fo = fopen("/tmp/mariana-meta.jpg", "wb"); fwrite(((data_t *)cd)->b, 1, (size_t)((data_t *)cd)->n, fo); fclose(fo);
        }
        char fn[64];
        snprintf(fn, sizeof fn, "/tmp/mariana-meta%d.bin", f);
        FILE *fo = fopen(fn, "wb"); fwrite(((data_t *)od)->b, 1, (size_t)((data_t *)od)->n, fo); fclose(fo);
    }
    /* lista do processo: NULL é paramErr; só a primeira chamada vale, depois não muda mais */
    {
        const void *only_png[] = {S("public.png")}, *only_jpeg[] = {S("public.jpeg")};
        CHECK(CGImageSourceSetAllowableTypes(0) == -50, "SetAllowableTypes(NULL): paramErr");
        CHECK(CGImageSourceSetAllowableTypes(CFArrayCreate(0, only_png, 1, 0)) == 0, "SetAllowableTypes(png)");
        CHECK(CGImageSourceGetCount(CGImageSourceCreateWithData(data, 0)) == 0, "JPEG fora da lista do processo não decodifica");
        CGImageSourceSetAllowableTypes(CFArrayCreate(0, only_jpeg, 1, 0));
        CHECK(CGImageSourceGetCount(CGImageSourceCreateWithData(data, 0)) == 0, "a segunda chamada não troca a lista");
    }
    printf("imageio_cf_host: %s (%d falhas)\n", fails ? "FALHOU" : "ok", fails);
    return fails != 0;
}
