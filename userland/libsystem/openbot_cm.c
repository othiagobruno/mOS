/*
 * CoreMedia que o OpenBot (cua-driver, Sunshine, onnx) importa e que antes só devolvia erro.
 * Bloco, formato e sample buffer guardam os bytes, o timing e a imagem. Não há decodificador:
 * parameter set de H.264/HEVC é memória guardada, não um quadro decodificado.
 */
#include "foundation.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
id objc_retain(id o);
void objc_release(id o);
void cx_objc_boot(unsigned long long sects, unsigned long long n);
int h264_sps_wh(const u8 *nal, int n, int *w, int *h);

#include "cm_objs.h"
void _Block_release(const void *b);
typedef struct { u32 mNumberChannels; u32 mDataByteSize; void *mData; } audio_buf_t;
typedef struct { u32 mNumberBuffers; audio_buf_t mBuffers[1]; } abl_t;

#define CM_BAD_BLOCK (-12702)
#define CM_BAD_FMT (-12710)
#define CM_BAD_SAMPLE (-12743)
#define CM_TIME_VALID 1u

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cm_cf_t;
#define CFCONST(var, text) \
    static cm_cf_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s;

CFCONST(kCMFormatDescriptionExtensionKey_MetadataKeyTable, "MetadataKeyTable")
CFCONST(kCMFormatDescriptionExtension_AmbientViewingEnvironment, "AmbientViewingEnvironment")
CFCONST(kCMSampleAttachmentKey_DoNotDisplay, "DoNotDisplay")
CFCONST(kCMSampleBufferAttachmentKey_EmptyMedia, "EmptyMedia")
CFCONST(kCMFormatDescriptionExtension_VerbatimSampleDescription, "VerbatimSampleDescription")
CFCONST(kCMMetadataFormatDescriptionKey_Namespace, "MetadataKeyNamespace")
CFCONST(kCMMetadataFormatDescriptionKey_Value, "MetadataKeyValue")
CFCONST(kCMMetadataFormatDescriptionKey_LocalID, "MetadataKeyLocalID")
CFCONST(kCMMetadataFormatDescriptionKey_DataType, "MetadataKeyDataType")
CFCONST(kCMMetadataFormatDescriptionKey_DataTypeNamespace, "MetadataKeyDataTypeNameSpace")
CFCONST(kCMMetadataFormatDescriptionKey_ConformingDataTypes, "MetadataKeyConformingDataTypes")
CFCONST(kCMMetadataFormatDescriptionKey_LanguageTag, "MetadataKeyLanguageTag")
CFCONST(kCMMetadataFormatDescriptionKey_SetupData, "MetadataKeySetupData")
CFCONST(kCMMetadataFormatDescriptionKey_StructuralDependency, "MetadataKeyStructuralDependency")
CFCONST(kCMMetadataFormatDescriptionMetadataSpecificationKey_Identifier, "MetadataIdentifier")
CFCONST(kCMMetadataFormatDescriptionMetadataSpecificationKey_DataType, "MetadataDataType")
CFCONST(kCMMetadataFormatDescriptionMetadataSpecificationKey_ExtendedLanguageTag, "MetadataExtendedLanguageTag")
CFCONST(kCMMetadataFormatDescriptionMetadataSpecificationKey_SetupData, "MetadataKeySetupData")
CFCONST(kCMMetadataFormatDescriptionMetadataSpecificationKey_StructuralDependency, "StructuralDependency")
CFCONST(kCMMetadataFormatDescription_StructuralDependencyKey_DependencyIsInvalidFlag, "StructuralDependencyIsInvalidFlag")

/* bb_t, fd_t e sb_t: cm_objs.h */
static cx_class_t BB_c, BB_m, FD_c, FD_m, SB_c, SB_m;
static int cm_ready;

static void bb_dealloc(id s, SEL c) {
    bb_t *b = (bb_t *)s;
    free(b->data);
    b->data = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static void fd_dealloc(id s, SEL c) {
    fd_t *f = (fd_t *)s;
    if (f->ext) objc_release(f->ext);
    if (f->specs) objc_release(f->specs);
    free(f->pset);
    free(f->poff);
    free(f->psz);
    free(f->cookie);
    free(f->layout);
    free(f->fmtlist);
    if (f->tags) objc_release(f->tags);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static void sb_dealloc(id s, SEL c) {
    sb_t *b = (sb_t *)s;
    if (b->data) objc_release((id)b->data);
    if (b->image) objc_release(b->image);
    if (b->fmt) objc_release((id)b->fmt);
    if (b->attach) objc_release(b->attach);
    free(b->times);
    free(b->sizes);
    free(b->pkts);
    if (b->tbg) objc_release(b->tbg);
    if (b->track) objc_release((id)b->track);
    if (b->noprop) objc_release(b->noprop);
    if (b->ready_blk) _Block_release(b->ready_blk);
    if (b->inval_blk) _Block_release(b->inval_blk);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* CFGetTypeID: os tipos respondem a -_cfTypeID (cfcollections.c) */
static u64 bb_tid(id s, SEL c) { (void)s; (void)c; return 0x434D4101; }
static u64 fd_tid(id s, SEL c) { (void)s; (void)c; return 0x434D4102; }
static u64 sb_tid(id s, SEL c) { (void)s; (void)c; return 0x434D4103; }
static void cm_ensure(void) {
    if (cm_ready) return;
    cx_objc_boot(0, 0);
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob) return;
    cx_define_class(&BB_c, &BB_m, "CMBlockBuffer", ob, (u32)(sizeof(bb_t) - sizeof(void *)));
    cx_add_method(&BB_c, "dealloc", (void *)bb_dealloc);
    cx_add_method(&BB_c, "_cfTypeID", (void *)bb_tid);
    cx_define_class(&FD_c, &FD_m, "CMFormatDescription", ob, (u32)(sizeof(fd_t) - sizeof(void *)));
    cx_add_method(&FD_c, "dealloc", (void *)fd_dealloc);
    cx_add_method(&FD_c, "_cfTypeID", (void *)fd_tid);
    cx_define_class(&SB_c, &SB_m, "CMSampleBuffer", ob, (u32)(sizeof(sb_t) - sizeof(void *)));
    cx_add_method(&SB_c, "dealloc", (void *)sb_dealloc);
    cx_add_method(&SB_c, "_cfTypeID", (void *)sb_tid);
    cm_ready = 1;
}

static int is_a(void *p, cx_class_t *k, u32 kind) {
    if (!p || ((unsigned long long)p & 7)) return 0;
    return *(cx_class_t **)p == k && ((bb_t *)p)->kind == kind;
}
static bb_t *as_bb(void *p) { return is_a(p, &BB_c, KIND_BB) ? (bb_t *)p : 0; }
static fd_t *as_fd(void *p) { return is_a(p, &FD_c, KIND_FD) ? (fd_t *)p : 0; }
static sb_t *as_sb(void *p) { return is_a(p, &SB_c, KIND_SB) ? (sb_t *)p : 0; }

static bb_t *bb_new(void) {
    cm_ensure();
    bb_t *b = (bb_t *)cx_alloc_instance(&BB_c);
    if (b) b->kind = KIND_BB;
    return b;
}
static fd_t *fd_new(u32 media, u32 sub) {
    cm_ensure();
    fd_t *f = (fd_t *)cx_alloc_instance(&FD_c);
    if (!f) return 0;
    f->kind = KIND_FD;
    f->media = media;
    f->subtype = sub;
    f->ext = objc_retain(MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary"));
    return f;
}
static int bb_grow(bb_t *b, size_t need);
static int fd_store_sets(fd_t *f, size_t n, const u8 *const *p, const size_t *sz, int nal);
static sb_t *sb_new(void);
static int sb_copy_timing(sb_t *s, long ns, long nt, const cm_timing_t *t, long nsz, const size_t *sz);
/* para os cm_*.c que completam as famílias (cm_objs.h) */
bb_t *cx_cm_as_bb(void *p) { return as_bb(p); }
fd_t *cx_cm_as_fd(void *p) { return as_fd(p); }
sb_t *cx_cm_as_sb(void *p) { return as_sb(p); }
bb_t *cx_cm_bb_new(void) { return bb_new(); }
fd_t *cx_cm_fd_new(u32 media, u32 sub) { return fd_new(media, sub); }
sb_t *cx_cm_sb_new(void) { return sb_new(); }
int cx_cm_bb_grow(bb_t *b, size_t need) { return bb_grow(b, need); }
int cx_cm_fd_store_sets(fd_t *f, size_t n, const u8 *const *p, const size_t *sz, int nal) { return fd_store_sets(f, n, p, sz, nal); }
int cx_cm_sb_copy_timing(sb_t *s, long ns, long nt, const cm_timing_t *t, long nsz, const size_t *sz) { return sb_copy_timing(s, ns, nt, t, nsz, sz); }
static int bb_grow(bb_t *b, size_t need) {
    if (need <= b->cap) return 0;
    size_t ncap = b->cap ? b->cap : 64;
    while (ncap < need) ncap *= 2;
    u8 *p = realloc(b->data, ncap);
    if (!p) return -1;
    b->data = p;
    b->cap = ncap;
    return 0;
}

int CMBlockBufferCreateEmpty(void *a, u32 cap, u32 flags, void **out) {
    (void)a; (void)flags;
    if (!out) return CM_BAD_BLOCK;
    bb_t *b = bb_new();
    if (!b) return CM_BAD_BLOCK;
    if (cap && bb_grow(b, cap)) { objc_release((id)b); return CM_BAD_BLOCK; }
    *out = b;
    return 0;
}
int CMBlockBufferCreateWithMemoryBlock(void *a, void *mem, size_t len, void *ba, const void *cb, size_t off, size_t dlen, u32 flags, void **out) {
    (void)a; (void)ba; (void)cb; (void)flags;
    if (!out) return CM_BAD_BLOCK;
    size_t n = dlen ? dlen : len;
    if (off > len || n > len - off) return CM_BAD_BLOCK;
    bb_t *b = bb_new();
    if (!b) return CM_BAD_BLOCK;
    if (n && bb_grow(b, n)) { objc_release((id)b); return CM_BAD_BLOCK; }
    if (n && mem) memcpy(b->data, (u8 *)mem + off, n);
    else if (n) memset(b->data, 0, n);
    b->len = n;
    *out = b;
    return 0;
}
int CMBlockBufferCreateContiguous(void *a, void *src, void *ba, const void *cb, size_t off, size_t len, u32 flags, void **out) {
    bb_t *s = as_bb(src);
    if (!s) { if (out) *out = 0; return CM_BAD_BLOCK; }
    size_t n = len ? len : (off < s->len ? s->len - off : 0);
    return CMBlockBufferCreateWithMemoryBlock(a, s->data, s->len, ba, cb, off, n, flags, out);
}
int CMBlockBufferAppendMemoryBlock(void *b, void *mem, size_t len, void *ba, const void *cb, size_t off, size_t dlen, u32 flags) {
    (void)ba; (void)cb; (void)flags;
    bb_t *x = as_bb(b);
    if (!x) return CM_BAD_BLOCK;
    size_t n = dlen ? dlen : len;
    if (mem && (off > len || n > len - off)) return CM_BAD_BLOCK;
    if (bb_grow(x, x->len + n)) return CM_BAD_BLOCK;
    if (n && mem) memcpy(x->data + x->len, (u8 *)mem + off, n);
    else if (n) memset(x->data + x->len, 0, n);
    x->len += n;
    return 0;
}
int CMBlockBufferAccessDataBytes(void *b, size_t off, size_t len, void *tmpAlloc, char **ptr) {
    (void)tmpAlloc;
    bb_t *x = as_bb(b);
    if (!x || off > x->len) return CM_BAD_BLOCK;
    if (!len) len = x->len - off;
    if (len > x->len - off) return CM_BAD_BLOCK;
    if (ptr) *ptr = (char *)(x->data ? x->data + off : 0);
    return 0;
}
int CMBlockBufferGetDataPointer(void *b, size_t off, size_t *lenAt, size_t *total, char **ptr) {
    bb_t *x = as_bb(b);
    if (!x || off > x->len) return CM_BAD_BLOCK;
    if (lenAt) *lenAt = x->len - off;
    if (total) *total = x->len;
    if (ptr) *ptr = (char *)(x->data ? x->data + off : 0);
    return 0;
}
size_t CMBlockBufferGetDataLength(void *b) { bb_t *x = as_bb(b); return x ? x->len : 0; }
u8 CMBlockBufferIsEmpty(void *b) { bb_t *x = as_bb(b); return !x || x->len == 0; }
u8 CMBlockBufferIsRangeContiguous(void *b, size_t off, size_t len) {
    bb_t *x = as_bb(b);
    if (!x) return 0;
    if (!len) len = off < x->len ? x->len - off : 0;
    return off <= x->len && len <= x->len - off;
}
int CMBlockBufferReplaceDataBytes(const void *src, void *b, size_t off, size_t len) {
    bb_t *x = as_bb(b);
    if (!x || !src || off > x->len || len > x->len - off) return CM_BAD_BLOCK;
    memcpy(x->data + off, src, len);
    return 0;
}
int CMBlockBufferCopyDataBytes(void *b, size_t off, size_t len, void *dst) {
    bb_t *x = as_bb(b);
    if (!x || !dst || off > x->len || len > x->len - off) return CM_BAD_BLOCK;
    if (len) memcpy(dst, x->data + off, len);
    return 0;
}
int CMBlockBufferAssureBlockMemory(void *b) {
    bb_t *x = as_bb(b);
    if (!x) return CM_BAD_BLOCK;
    if (!x->data && x->cap && bb_grow(x, x->cap)) return CM_BAD_BLOCK;
    return 0;
}

static int fd_store_sets(fd_t *f, size_t n, const u8 *const *p, const size_t *sz, int nal) {
    size_t total = 0;
    for (size_t i = 0; i < n; i++) total += sz ? sz[i] : 0;
    u8 *buf = total ? malloc(total) : 0;
    size_t *off = n ? calloc(n, sizeof(size_t)) : 0;
    size_t *ls = n ? calloc(n, sizeof(size_t)) : 0;
    if (n && (!off || !ls || (total && !buf))) { free(buf); free(off); free(ls); return -1; }
    size_t at = 0;
    for (size_t i = 0; i < n; i++) {
        off[i] = at;
        ls[i] = sz[i];
        if (sz[i] && p && p[i]) memcpy(buf + at, p[i], sz[i]);
        at += sz[i];
    }
    free(f->pset); free(f->poff); free(f->psz);
    f->pset = buf; f->poff = off; f->psz = ls; f->np = n; f->nal = (size_t)nal;
    return 0;
}
static int fd_get_set(fd_t *f, size_t i, const u8 **p, size_t *s, size_t *n, int *nal) {
    if (!f || i >= f->np) return CM_BAD_FMT;
    if (p) *p = f->pset ? f->pset + f->poff[i] : 0;
    if (s) *s = f->psz[i];
    if (n) *n = f->np;
    if (nal) *nal = (int)f->nal;
    return 0;
}

u64 CVPixelBufferGetWidth(void *p);
u64 CVPixelBufferGetHeight(void *p);
u32 CVPixelBufferGetPixelFormatType(void *p);

int CMVideoFormatDescriptionCreate(void *a, u32 codec, i32 w, i32 h, id ext, void **out) {
    (void)a;
    if (!out || w < 0 || h < 0) return CM_BAD_FMT;
    fd_t *f = fd_new(0x76696465 /* vide */, codec);
    if (!f) return CM_BAD_FMT;
    f->w = w; f->h = h;
    if (ext) {
        objc_release(f->ext);
        f->ext = objc_retain(ext);
    }
    *out = f;
    return 0;
}
int CMVideoFormatDescriptionCreateForImageBuffer(void *a, void *img, void **out) {
    if (!img) return CM_BAD_FMT;
    u32 fmt = CVPixelBufferGetPixelFormatType(img);
    return CMVideoFormatDescriptionCreate(a, fmt ? fmt : 0x42475241, (i32)CVPixelBufferGetWidth(img), (i32)CVPixelBufferGetHeight(img), 0, out);
}
int CMVideoFormatDescriptionCreateFromH264ParameterSets(void *a, size_t n, const u8 *const *p, const size_t *s, int nal, void **out) {
    (void)a;
    if (!out || !n || !p || !s) return CM_BAD_FMT;
    fd_t *f = fd_new(0x76696465, 0x61766331 /* avc1 */);
    if (!f || fd_store_sets(f, n, p, s, nal)) { if (f) objc_release((id)f); return CM_BAD_FMT; }
    for (size_t i = 0; i < n; i++) {
        if (!p[i] || s[i] < 1 || (p[i][0] & 31) != 7) continue;
        int sw = 0, sh = 0;
        if (h264_sps_wh(p[i], (int)s[i], &sw, &sh) == 0) { f->w = sw; f->h = sh; }
        break;
    }
    *out = f;
    return 0;
}
int CMVideoFormatDescriptionCreateFromHEVCParameterSets(void *a, size_t n, const u8 *const *p, const size_t *s, int nal, id ext, void **out) {
    (void)a; (void)ext;
    if (!out || !n || !p || !s) return CM_BAD_FMT;
    fd_t *f = fd_new(0x76696465, 0x68766331 /* hvc1 */);
    if (!f || fd_store_sets(f, n, p, s, nal)) { if (f) objc_release((id)f); return CM_BAD_FMT; }
    if (ext) { objc_release(f->ext); f->ext = objc_retain(ext); }
    *out = f;
    return 0;
}
int CMVideoFormatDescriptionGetH264ParameterSetAtIndex(void *d, size_t i, const u8 **p, size_t *s, size_t *n, int *nal) {
    fd_t *f = as_fd(d);
    if (!f || f->subtype != 0x61766331) return CM_BAD_FMT;
    return fd_get_set(f, i, p, s, n, nal);
}
int CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(void *d, size_t i, const u8 **p, size_t *s, size_t *n, int *nal) {
    fd_t *f = as_fd(d);
    if (!f || f->subtype != 0x68766331) return CM_BAD_FMT;
    return fd_get_set(f, i, p, s, n, nal);
}
cm_dim_t CMVideoFormatDescriptionGetDimensions(void *d) {
    fd_t *f = as_fd(d);
    cm_dim_t r = {f ? f->w : 0, f ? f->h : 0};
    return r;
}
cm_dim_t cm_presentation_dimensions(i32 w, i32 h, int par_n, int par_d, int clean_w, int clean_h, int use_par, int use_clean);
cm_dim_t CMVideoFormatDescriptionGetPresentationDimensions(void *d, u8 use_par, u8 use_clean) {
    fd_t *f = as_fd(d);
    if (!f) { cm_dim_t z = {0, 0}; return z; }
    return cm_presentation_dimensions(f->w, f->h, 1, 1, 0, 0, use_par, use_clean);
}
int cm_copy_asbd(const void *src, int has, void *dst, unsigned n);
int CMAudioFormatDescriptionGetRichestDecodableFormat(void *d, void *asbd) {
    fd_t *f = as_fd(d);
    return cm_copy_asbd(f ? f->asbd : 0, f && f->has_asbd, asbd, 40);
}
int CMAudioFormatDescriptionCreate(void *a, const void *asbd, size_t ls, const void *l, size_t cs, const void *c, id ext, void **out) {
    (void)a;
    if (!out || !asbd) return CM_BAD_FMT;
    u32 fmtid;
    memcpy(&fmtid, (const u8 *)asbd + 8, 4);   /* mFormatID: o subtipo, como no macOS */
    fd_t *f = fd_new(0x736F756E /* soun */, fmtid);
    if (!f) return CM_BAD_FMT;
    memcpy(f->asbd, asbd, sizeof f->asbd);
    f->has_asbd = 1;
    if (cs && c && (f->cookie = malloc(cs))) { memcpy(f->cookie, c, cs); f->cookie_n = cs; }
    if (ls && l && (f->layout = malloc(ls))) { memcpy(f->layout, l, ls); f->layout_n = ls; }
    if (ext) { objc_release(f->ext); f->ext = objc_retain(ext); }
    *out = f;
    return 0;
}
const void *CMAudioFormatDescriptionGetMagicCookie(void *d, size_t *size) {
    fd_t *f = as_fd(d);
    if (size) *size = f ? f->cookie_n : 0;
    return f && f->cookie_n ? f->cookie : 0;
}
const void *CMAudioFormatDescriptionGetStreamBasicDescription(void *d) {
    fd_t *f = as_fd(d);
    return f && f->has_asbd ? f->asbd : 0;
}
u32 CMFormatDescriptionGetMediaSubType(void *d) { fd_t *f = as_fd(d); return f ? f->subtype : 0; }
u32 CMFormatDescriptionGetMediaType(void *d) { fd_t *f = as_fd(d); return f ? f->media : 0; }
id CMFormatDescriptionGetExtensions(void *d) { fd_t *f = as_fd(d); return f ? f->ext : 0; }
id CMFormatDescriptionGetExtension(void *d, id key) {
    fd_t *f = as_fd(d);
    if (!f || !f->ext || !key) return 0;
    return MSG(id, f->ext, "objectForKey:", key);
}

static fd_t *meta_new(u32 type, id specs) {
    fd_t *f = fd_new(0x6D657461 /* meta */, type);
    if (!f) return 0;
    if (specs) f->specs = objc_retain(specs);
    if (f->ext && specs) MSG(void, f->ext, "setObject:forKey:", specs, (id)kCMFormatDescriptionExtensionKey_MetadataKeyTable);
    return f;
}
int CMMetadataFormatDescriptionCreateWithMetadataSpecifications(void *a, u32 type, id specs, void **out) {
    (void)a;
    if (!out) return CM_BAD_FMT;
    fd_t *f = meta_new(type, specs);
    if (!f) return CM_BAD_FMT;
    *out = f;
    return 0;
}
int CMMetadataFormatDescriptionCreateWithKeys(void *a, u32 type, id keys, void **out) {
    return CMMetadataFormatDescriptionCreateWithMetadataSpecifications(a, type, keys, out);
}
int CMMetadataFormatDescriptionCreateWithMetadataFormatDescriptionAndMetadataSpecifications(void *a, void *base, id specs, void **out) {
    (void)a;
    fd_t *src = as_fd(base);
    if (!out || !src) return CM_BAD_FMT;
    id merged = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    if (src->specs) {
        u64 n = MSG0(u64, src->specs, "count");
        for (u64 i = 0; i < n; i++) {
            id it = MSG(id, src->specs, "objectAtIndex:", i);
            MSG(void, merged, "addObject:", it);
        }
    }
    if (specs) {
        u64 n = MSG0(u64, specs, "count");
        for (u64 i = 0; i < n; i++) {
            id it = MSG(id, specs, "objectAtIndex:", i);
            MSG(void, merged, "addObject:", it);
        }
    }
    fd_t *f = meta_new(src->subtype, merged);
    if (!f) return CM_BAD_FMT;
    *out = f;
    return 0;
}
int CMMetadataFormatDescriptionCreateByMergingMetadataFormatDescriptions(void *a, void *a1, void *a2, void **out) {
    fd_t *s2 = as_fd(a2);
    return CMMetadataFormatDescriptionCreateWithMetadataFormatDescriptionAndMetadataSpecifications(a, a1, s2 ? s2->specs : 0, out);
}
id CMMetadataFormatDescriptionGetIdentifiers(void *d) {
    fd_t *f = as_fd(d);
    if (!f || !f->specs) return 0;
    id arr = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    u64 n = MSG0(u64, f->specs, "count");
    for (u64 i = 0; i < n; i++) {
        id spec = MSG(id, f->specs, "objectAtIndex:", i);
        id ident = spec ? MSG(id, spec, "objectForKey:", (id)kCMMetadataFormatDescriptionMetadataSpecificationKey_Identifier) : 0;
        if (!ident) ident = spec ? MSG(id, spec, "objectForKey:", (id)kCMMetadataFormatDescriptionKey_Value) : 0;
        if (ident) MSG(void, arr, "addObject:", ident);
    }
    return arr;
}
id CMMetadataFormatDescriptionGetKeyWithLocalID(void *d, i32 local) {
    fd_t *f = as_fd(d);
    if (!f || !f->specs) return 0;
    u64 n = MSG0(u64, f->specs, "count");
    for (u64 i = 0; i < n; i++) {
        id spec = MSG(id, f->specs, "objectAtIndex:", i);
        id lid = spec ? MSG(id, spec, "objectForKey:", (id)kCMMetadataFormatDescriptionKey_LocalID) : 0;
        if (lid && MSG0(i64, lid, "longLongValue") == local) return spec;
    }
    return 0;
}

static cm_time_t time_invalid(void) { cm_time_t t = {0, 0, 0, 0}; return t; }
static sb_t *sb_new(void) {
    cm_ensure();
    sb_t *s = (sb_t *)cx_alloc_instance(&SB_c);
    if (!s) return 0;
    s->kind = KIND_SB;
    s->valid = 1;
    s->ready = 1;
    s->attach = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    id one = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary");
    if (s->attach && one) MSG(void, s->attach, "addObject:", one);
    return s;
}
static int sb_copy_timing(sb_t *s, long ns, long nt, const cm_timing_t *t, long nsz, const size_t *sz) {
    if (ns < 0) ns = 0;
    if (!ns) ns = 1;
    s->ns = ns;
    s->times = calloc((size_t)ns, sizeof(cm_timing_t));
    s->sizes = calloc((size_t)ns, sizeof(size_t));
    if (!s->times || !s->sizes) return -1;
    for (long i = 0; i < ns; i++) {
        if (t && nt > 0) s->times[i] = t[nt == 1 ? 0 : (i < nt ? i : nt - 1)];
        else s->times[i].duration = s->times[i].presentationTimeStamp = s->times[i].decodeTimeStamp = time_invalid();
        if (sz && nsz == 1) s->sizes[i] = sz[0];
        else if (sz && i < nsz) s->sizes[i] = sz[i];
    }
    return 0;
}
int CMSampleBufferCreate(void *a, void *db, u8 ready, void *cb, void *ref, void *fd, long ns, long nt, const void *t, long nsz, const size_t *sz, void **out) {
    (void)a;
    if (!out) return CM_BAD_SAMPLE;
    sb_t *s = sb_new();
    if (!s) return CM_BAD_SAMPLE;
    s->ready = ready ? 1 : 0;
    s->ready_cb = cb;                                     /* CMSampleBufferMakeDataReadyCallback e o refcon */
    s->ready_ref = ref;
    if (db && as_bb(db)) s->data = (bb_t *)objc_retain((id)db);
    if (fd && as_fd(fd)) s->fmt = (fd_t *)objc_retain((id)fd);
    if (sb_copy_timing(s, ns, nt, (const cm_timing_t *)t, nsz, sz)) { objc_release((id)s); return CM_BAD_SAMPLE; }
    *out = s;
    return 0;
}
/* PCM s16 estéreo intercalado do AVCapture. O bloco copia os bytes; não há quadro de vídeo aqui. */
void *cx_cm_audio_sample(const short *pcm, unsigned frames, double rate) {
    if (!pcm || !frames) return 0;
    void *bb = 0;
    size_t nbytes = (size_t)frames * 4;
    if (CMBlockBufferCreateWithMemoryBlock(0, (void *)pcm, nbytes, 0, 0, 0, nbytes, 0, &bb) || !bb) return 0;
    cm_timing_t timing;
    memset(&timing, 0, sizeof timing);
    i32 scale = rate > 0 && rate < 200000 ? (i32)(rate + 0.5) : 48000;
    timing.duration.value = (i64)frames;
    timing.duration.timescale = scale;
    timing.duration.flags = 1;
    timing.presentationTimeStamp.timescale = scale;
    timing.presentationTimeStamp.flags = 1;
    timing.decodeTimeStamp = timing.presentationTimeStamp;
    size_t sz = nbytes;
    void *out = 0;
    if (CMSampleBufferCreate(0, bb, 1, 0, 0, 0, (long)frames, 1, &timing, 1, &sz, &out)) {
        objc_release((id)bb);
        return 0;
    }
    objc_release((id)bb);
    return out;
}
/* áudio Float32 não intercalado (o formato do SCStream e do AVAudioEngine): canais um depois do outro, pts dado; +1 */
void *cx_cm_audio_float_planar(const float *planar, unsigned frames, unsigned ch, double rate, cm_time_t pts) {
    if (!planar || !frames || !ch || ch > 8) return 0;
    u8 asbd[40];
    memset(asbd, 0, sizeof asbd);
    double r = rate > 0 ? rate : 48000;
    u32 fid = 0x6C70636D /* lpcm */, fl = 0x1 | 0x8 | 0x20 /* float, packed, não intercalado */, bpp = 4, fpp = 1, bpf = 4, bits = 32;
    memcpy(asbd, &r, 8); memcpy(asbd + 8, &fid, 4); memcpy(asbd + 12, &fl, 4); memcpy(asbd + 16, &bpp, 4);
    memcpy(asbd + 20, &fpp, 4); memcpy(asbd + 24, &bpf, 4); memcpy(asbd + 28, &ch, 4); memcpy(asbd + 32, &bits, 4);
    void *fd = 0, *bb = 0, *out = 0;
    if (CMAudioFormatDescriptionCreate(0, asbd, 0, 0, 0, 0, 0, &fd) || !fd) return 0;
    size_t nbytes = (size_t)frames * ch * 4;
    if (CMBlockBufferCreateWithMemoryBlock(0, (void *)planar, nbytes, 0, 0, 0, nbytes, 0, &bb) || !bb) { objc_release((id)fd); return 0; }
    cm_timing_t t;
    memset(&t, 0, sizeof t);
    t.duration.value = 1; t.duration.timescale = (i32)(r + 0.5); t.duration.flags = 1;
    t.presentationTimeStamp = pts;
    t.decodeTimeStamp.flags = 0;
    size_t sz = 4;
    CMSampleBufferCreate(0, bb, 1, 0, 0, fd, (long)frames, 1, &t, 1, &sz, &out);
    objc_release((id)bb);
    objc_release((id)fd);
    return out;
}
int CMSampleBufferCreateForImageBuffer(void *a, void *img, u8 ready, void *cb, void *ref, void *fd, const void *t, void **out) {
    (void)cb; (void)ref;
    if (!out || !img) return CM_BAD_SAMPLE;
    void *fmt = fd;
    int own = 0;
    if (!fmt) {
        if (CMVideoFormatDescriptionCreateForImageBuffer(a, img, &fmt) != 0) return CM_BAD_SAMPLE;
        own = 1;
    }
    size_t one = 1;
    int rc = CMSampleBufferCreate(a, 0, ready, 0, 0, fmt, 1, t ? 1 : 0, t, 1, &one, out);
    if (own && fmt) objc_release((id)fmt);
    if (rc == 0 && *out) {
        sb_t *s = as_sb(*out);
        if (s) { s->image = objc_retain((id)img); s->ready_cb = cb; s->ready_ref = ref; }
    }
    return rc;
}
int CMFormatDescriptionEqual(void *a, void *b) {
    fd_t *x = as_fd(a), *y = as_fd(b);
    if (x == y) return 1;
    if (!x || !y) return 0;
    if (x->media != y->media || x->subtype != y->subtype || x->w != y->w || x->h != y->h) return 0;
    if (x->np != y->np || x->nal != y->nal) return 0;
    for (size_t i = 0; i < x->np; i++) {
        if (x->psz[i] != y->psz[i]) return 0;
        if (x->psz[i] && memcmp(x->pset + x->poff[i], y->pset + y->poff[i], x->psz[i])) return 0;
    }
    return 1;
}
int CMSampleBufferCreateReady(void *a, void *db, void *fd, long ns, long nt, const void *t, long nsz, const size_t *sz, void **out) {
    return CMSampleBufferCreate(a, db, 1, 0, 0, fd, ns, nt, t, nsz, sz, out);
}
/* CMTextFormatDescriptionCreateFromBigEndianTextDescriptionData: cm_descricoes.c */
int CMSampleBufferCreateReadyWithImageBuffer(void *a, void *img, void *fd, const void *timing, void **out) {
    return CMSampleBufferCreateForImageBuffer(a, img, 1, 0, 0, fd, timing, out);
}
int CMSampleBufferCreateCopyWithNewTiming(void *a, void *src, long nt, const void *t, void **out) {
    sb_t *s = as_sb(src);
    if (!s || !out) return CM_BAD_SAMPLE;
    int rc = CMSampleBufferCreate(a, s->data, (u8)s->ready, 0, 0, s->fmt, s->ns, nt, t, s->ns, s->sizes, out);
    if (rc == 0 && *out && s->image) ((sb_t *)*out)->image = objc_retain(s->image);
    return rc;
}

long CMSampleBufferGetNumSamples(void *s) { sb_t *b = as_sb(s); return b ? b->ns : 0; }
void *CMSampleBufferGetFormatDescription(void *s) { sb_t *b = as_sb(s); return b ? b->fmt : 0; }
void *CMSampleBufferGetDataBuffer(void *s) { sb_t *b = as_sb(s); return b ? b->data : 0; }
void *CMSampleBufferGetImageBuffer(void *s) { sb_t *b = as_sb(s); return b ? b->image : 0; }
cm_time_t CMSampleBufferGetPresentationTimeStamp(void *s) {
    sb_t *b = as_sb(s);
    return b && b->times ? b->times[0].presentationTimeStamp : time_invalid();
}
cm_time_t CMSampleBufferGetDecodeTimeStamp(void *s) {
    sb_t *b = as_sb(s);
    return b && b->times ? b->times[0].decodeTimeStamp : time_invalid();
}
cm_time_t CMSampleBufferGetDuration(void *s) {
    sb_t *b = as_sb(s);
    return b && b->times ? b->times[0].duration : time_invalid();
}
cm_time_t CMSampleBufferGetOutputPresentationTimeStamp(void *s) {
    sb_t *b = as_sb(s);
    if (!b) return time_invalid();
    if (b->has_opt) return b->opt;
    return CMSampleBufferGetPresentationTimeStamp(s);
}
int CMSampleBufferSetOutputPresentationTimeStamp(void *s, cm_time_t t) {
    sb_t *b = as_sb(s);
    if (!b) return CM_BAD_SAMPLE;
    b->opt = t;
    b->has_opt = 1;
    return 0;
}
int CMSampleBufferGetSampleTimingInfo(void *s, long i, cm_timing_t *out) {
    sb_t *b = as_sb(s);
    if (!b || !out || i < 0 || i >= b->ns || !b->times) return CM_BAD_SAMPLE;
    *out = b->times[i];
    return 0;
}
int cm_timing_copy(const cm_timing_t *src, long nsrc, cm_timing_t *dst, long ndst, long *need);
int CMSampleBufferGetSampleTimingInfoArray(void *s, long entries, cm_timing_t *out, long *need) {
    sb_t *b = as_sb(s);
    if (!b) return CM_BAD_SAMPLE;
    return cm_timing_copy(b->times, b->ns, out, entries, need);
}
int CMAudioSampleBufferCreateReadyWithPacketDescriptions(void *a, void *db, void *fd, long ns, cm_time_t pts, const void *pkts, void **out) {
    cm_timing_t t;
    memset(&t, 0, sizeof t);
    t.presentationTimeStamp = pts;
    t.decodeTimeStamp = pts;
    t.duration.flags = 1;
    t.duration.timescale = pts.timescale > 0 ? pts.timescale : 1;
    int rc = CMSampleBufferCreate(a, db, 1, 0, 0, fd, ns, 1, &t, 0, 0, out);
    if (rc || !out || !*out || !pkts || ns <= 0) return rc;
    sb_t *s = as_sb(*out);
    if (!s) return rc;
    s->pkts = malloc((size_t)ns * 16);
    if (!s->pkts) return CM_BAD_SAMPLE;
    memcpy(s->pkts, pkts, (size_t)ns * 16);
    s->npkts = ns;
    return 0;
}
const void *CMSampleBufferGetAudioStreamPacketDescriptionsPtr(void *s) {
    sb_t *b = as_sb(s);
    return b ? b->pkts : 0;
}
size_t CMSampleBufferGetSampleSize(void *s, long i) {
    sb_t *b = as_sb(s);
    if (!b || i < 0 || i >= b->ns) return 0;
    if (b->sizes && b->sizes[i]) return b->sizes[i];
    return b->ns ? CMBlockBufferGetDataLength(b->data) / (size_t)b->ns : 0;
}
size_t CMSampleBufferGetTotalSampleSize(void *s) {
    sb_t *b = as_sb(s);
    if (!b) return 0;
    size_t n = 0;
    for (long i = 0; i < b->ns; i++) n += CMSampleBufferGetSampleSize(s, i);
    if (!n) n = CMBlockBufferGetDataLength(b->data);
    return n;
}
/* com CMSampleBufferTrackDataReadiness, a prontidão é a do buffer rastreado */
u8 CMSampleBufferDataIsReady(void *s) {
    sb_t *b = as_sb(s);
    if (!b || !b->valid || b->failed) return 0;
    if (b->track) return CMSampleBufferDataIsReady(b->track);
    return b->ready;
}
u8 CMSampleBufferIsValid(void *s) { sb_t *b = as_sb(s); return b && b->valid; }
/* chama a callback (ou o bloco) de "make data ready"; se ela devolver 0, os dados ficam prontos. Sem callback e
 * sem dados prontos é kCMSampleBufferError_BufferNotReady. */
int CMSampleBufferMakeDataReady(void *s) {
    sb_t *b = as_sb(s);
    if (!b) return -12731;                               /* kCMSampleBufferError_RequiredParameterMissing */
    if (!b->valid) return -12744;                        /* kCMSampleBufferError_Invalidated */
    if (b->failed) return b->fail_status ? b->fail_status : -12733;
    if (CMSampleBufferDataIsReady(s)) return 0;
    if (b->track) return CMSampleBufferMakeDataReady(b->track);
    int rc;
    if (b->ready_blk) rc = ((int (*)(void *, void *))((void **)b->ready_blk)[2])(b->ready_blk, s);
    else if (b->ready_cb) rc = ((int (*)(void *, void *))b->ready_cb)(s, b->ready_ref);
    else return -12733;                                  /* kCMSampleBufferError_BufferNotReady */
    if (rc) return rc;
    b->ready = 1;
    return 0;
}
/* a callback/bloco de invalidação roda uma vez, antes de marcar inválido */
int CMSampleBufferInvalidate(void *s) {
    sb_t *b = as_sb(s);
    if (!b) return -12731;
    if (!b->valid) return 0;
    void *cb = b->inval_cb, *blk = b->inval_blk;
    b->inval_cb = 0; b->inval_blk = 0;
    if (blk) { ((void (*)(void *, void *))((void **)blk)[2])(blk, s); _Block_release(blk); }
    else if (cb) ((void (*)(void *, u64))cb)(s, b->inval_ref);
    b->valid = 0;
    b->ready = 0;
    return 0;
}
id CMSampleBufferGetSampleAttachmentsArray(void *s, u8 create) {
    sb_t *b = as_sb(s);
    if (!b) return 0;
    if (!b->attach && create) b->attach = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    return b->attach;
}

static id sb_dict(sb_t *b) {
    if (!b) return 0;
    if (!b->attach) b->attach = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    id d = b->attach ? MSG(id, b->attach, "objectAtIndex:", (u64)0) : 0;
    if (!d && b->attach) {
        d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary");
        if (d) MSG(void, b->attach, "addObject:", d);
    }
    return d;
}
/* Anexos: num sample buffer ficam no dicionário dele (o mesmo que o CMGetAttachment lê), com as chaves de
 * kCMAttachmentMode_ShouldNotPropagate (0) anotadas à parte; numa descrição são as extensões; num CVBuffer
 * vão para o CVBuffer. */
void CVBufferSetAttachment(void *buf, id key, id val, u32 mode);
id CVBufferCopyAttachments(void *buf, u32 mode);
static void sb_note_mode(sb_t *b, id key, u32 mode, int present) {
    if (!b->noprop && mode == 0 && present) b->noprop = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    if (!b->noprop) return;
    MSG(void, b->noprop, "removeObject:", key);
    if (present && mode == 0) MSG(void, b->noprop, "addObject:", key);
}
void CMSetAttachment(void *target, id key, id value, u32 mode) {
    sb_t *b = as_sb(target);
    if (!key) return;
    if (b) {
        id d = sb_dict(b);
        if (!d) return;
        if (value) MSG(void, d, "setObject:forKey:", value, key);
        else MSG(void, d, "removeObjectForKey:", key);
        sb_note_mode(b, key, mode, value != 0);
        return;
    }
    fd_t *f = as_fd(target);
    if (f) {
        if (!f->ext) return;
        if (value) MSG(void, f->ext, "setObject:forKey:", value, key);
        else MSG(void, f->ext, "removeObjectForKey:", key);
        return;
    }
    if (target) CVBufferSetAttachment(target, key, value, mode);
}
/* mode 1 (ShouldPropagate) devolve só as que propagam; mode 0, só as que não propagam (como no CoreMedia) */
id CMCopyDictionaryOfAttachments(void *a, void *target, u32 mode) {
    (void)a;
    id src = 0;
    sb_t *b = as_sb(target);
    fd_t *f = as_fd(target);
    if (b) src = sb_dict(b);
    else if (f) src = f->ext;
    else if (target) return CVBufferCopyAttachments(target, mode);
    cx_class_t *mk = cx_class_named("NSMutableDictionary");
    id d = mk ? cx_alloc_instance(mk) : 0;
    if (src && d) {
        id keys = MSG0(id, src, "allKeys");
        u64 n = keys ? MSG0(u64, keys, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id k = MSG(id, keys, "objectAtIndex:", i);
            int np = b && b->noprop && MSG(BOOL, b->noprop, "containsObject:", k);
            if (b && (mode == 0) != (np != 0)) continue;
            id v = MSG(id, src, "objectForKey:", k);
            MSG(void, d, "setObject:forKey:", v, k);
        }
    }
    return d;
}

static int pcm_copy_out(sb_t *b, abl_t *list) {
    if (!b->data || !list || !list->mNumberBuffers) return CM_BAD_SAMPLE;
    size_t len = b->data->len;
    audio_buf_t *dst = &list->mBuffers[0];
    if (!dst->mData || dst->mDataByteSize < len) return CM_BAD_SAMPLE;
    if (len) memcpy(dst->mData, b->data->data, len);
    dst->mDataByteSize = (u32)len;
    return 0;
}
int CMSampleBufferCopyPCMDataIntoAudioBufferList(void *s, long frame, long frames, abl_t *list) {
    (void)frame; (void)frames;
    sb_t *b = as_sb(s);
    if (!b || !b->valid) return CM_BAD_SAMPLE;
    return pcm_copy_out(b, list);
}
int CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(void *s, size_t *need, abl_t *list, size_t listSize, void *sa, void *ma, u32 flags, void **blockOut) {
    (void)sa; (void)ma; (void)flags;
    sb_t *b = as_sb(s);
    if (!b || !b->data) return CM_BAD_SAMPLE;
    /* o ASBD da descrição diz quantos canais e se vêm separados (kAudioFormatFlagIsNonInterleaved: um buffer por canal) */
    u32 ch = 0, fl = 0;
    if (b->fmt && b->fmt->has_asbd) { memcpy(&fl, b->fmt->asbd + 12, 4); memcpy(&ch, b->fmt->asbd + 28, 4); }
    int planar = (fl & 0x20) && ch > 1;
    u32 nb = planar ? ch : 1;
    size_t bytes = __builtin_offsetof(abl_t, mBuffers) + (size_t)nb * sizeof(audio_buf_t);
    if (need) *need = bytes;
    if (!list) return 0;
    if (listSize < bytes) return CM_BAD_SAMPLE;
    list->mNumberBuffers = nb;
    size_t per = b->data->len / nb;
    for (u32 i = 0; i < nb; i++) {
        audio_buf_t *ab = &((audio_buf_t *)((u8 *)list + __builtin_offsetof(abl_t, mBuffers)))[i];
        ab->mNumberChannels = planar ? 1 : (ch ? ch : 1);
        ab->mDataByteSize = (u32)per;
        ab->mData = (u8 *)b->data->data + per * i;
    }
    if (blockOut) *blockOut = objc_retain((id)b->data);
    return 0;
}

/* ---- WhatsApp (machocheck, 10 nov. 2026): anexos, cópia, áudio de AudioBufferList,
 * CMTime/CMTimeRange em dicionário ---- */
u64 CMFormatDescriptionGetTypeID(void) { return 0x434D4102; }
u64 CMSampleBufferGetTypeID(void) { return 0x434D4103; }
id CVBufferGetAttachment(void *buf, id key, u32 *mode);
/* CMGetAttachment: anexos de sample buffer e extensões de descrição; num CVBuffer, os dele. */
id CMGetAttachment(void *target, id key, u32 *mode) {
    sb_t *b = as_sb(target);
    fd_t *f = as_fd(target);
    if (mode) *mode = 1;                                  /* kCMAttachmentMode_ShouldPropagate */
    if (!key) return 0;
    if (b) { id d = b->attach ? MSG(id, b->attach, "firstObject") : 0; return d ? MSG(id, d, "objectForKey:", key) : 0; }
    if (f) return f->ext ? MSG(id, f->ext, "objectForKey:", key) : 0;
    return target ? CVBufferGetAttachment(target, key, mode) : 0;
}
/* Cópia rasa: mesmos dados, imagem e descrição (retidos), timing e tamanhos copiados. */
int CMSampleBufferCreateCopy(void *a, void *src, void **out) {
    sb_t *s = as_sb(src), *d;
    (void)a;
    if (!s || !out) return CM_BAD_SAMPLE;
    if (CMSampleBufferCreate(0, s->data, (u8)s->ready, 0, 0, s->fmt, s->ns, s->times ? s->ns : 0, s->times, s->sizes ? s->ns : 0, s->sizes, out)) return CM_BAD_SAMPLE;
    d = as_sb(*out);
    if (s->image) d->image = objc_retain(s->image);
    if (s->attach) d->attach = objc_retain(MSG0(id, s->attach, "mutableCopy"));
    d->opt = s->opt; d->has_opt = s->has_opt;
    if (s->pkts && s->npkts > 0 && (d->pkts = malloc((size_t)s->npkts * 16)) != 0) { memcpy(d->pkts, s->pkts, (size_t)s->npkts * 16); d->npkts = s->npkts; }
    return 0;
}
/* AudioBufferList { u32 n; AudioBuffer b[n] } com AudioBuffer { u32 canais; u32 bytes; void *dados }:
 * os buffers (intercalados ou não) viram um bloco só, na ordem. */
typedef struct { u32 channels, bytes; void *data; } cm_abuf_t;
int CMSampleBufferSetDataBufferFromAudioBufferList(void *sbuf, void *bba, void *bbma, u32 flags, const void *abl) {
    sb_t *s = as_sb(sbuf);
    const u8 *l = abl;
    void *bb = 0;
    size_t total = 0;
    u32 n;
    (void)bba; (void)bbma; (void)flags;
    if (!s || !l) return CM_BAD_SAMPLE;
    if (s->data) return -12735;                            /* kCMSampleBufferError_BufferHasNoSampleSizes: já tem dados */
    n = *(const u32 *)l;
    const cm_abuf_t *ab = (const cm_abuf_t *)(l + 8);
    for (u32 i = 0; i < n; i++) total += ab[i].bytes;
    if (CMBlockBufferCreateEmpty(0, (u32)total, 0, &bb) || !bb) return CM_BAD_SAMPLE;
    for (u32 i = 0; i < n; i++)
        if (ab[i].bytes && CMBlockBufferAppendMemoryBlock(bb, ab[i].data, ab[i].bytes, 0, 0, 0, ab[i].bytes, 0)) {
            objc_release((id)bb);
            return CM_BAD_SAMPLE;
        }
    (void)total;
    s->data = bb;
    s->ready = 1;
    return 0;
}
int CMAudioSampleBufferCreateWithPacketDescriptions(void *a, void *db, u8 ready, void *cb, void *ref, void *fd, long ns, cm_time_t pts, const void *pkts, void **out) {
    int rc = CMAudioSampleBufferCreateReadyWithPacketDescriptions(a, db, fd, ns, pts, pkts, out);
    sb_t *s = !rc && out ? as_sb(*out) : 0;
    if (s) { s->ready = ready ? 1 : 0; s->ready_cb = cb; s->ready_ref = ref; }
    return rc;
}
/* (valores das chaves de metadados conferidos com o CoreMedia do macOS) */
/* chaves de kCMTimeValueKey etc. ("value", "timescale", "flags", "epoch") e da faixa ("start", "duration") */
id CMTimeCopyAsDictionary(cm_time_t t, void *alloc) {
    id d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    (void)alloc;
    if (!d) return 0;
    MSG(void, d, "setObject:forKey:", cx_num_i(t.value), cx_str("value"));
    MSG(void, d, "setObject:forKey:", cx_num_i(t.timescale), cx_str("timescale"));
    MSG(void, d, "setObject:forKey:", cx_num_i(t.flags), cx_str("flags"));
    MSG(void, d, "setObject:forKey:", cx_num_i(t.epoch), cx_str("epoch"));
    return d;
}
typedef struct { cm_time_t start, duration; } cm_range_wa_t;
id CMTimeRangeCopyAsDictionary(cm_range_wa_t r, void *alloc) {
    id d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    id s = CMTimeCopyAsDictionary(r.start, alloc), u = CMTimeCopyAsDictionary(r.duration, alloc);
    if (d && s && u) {
        MSG(void, d, "setObject:forKey:", s, cx_str("start"));
        MSG(void, d, "setObject:forKey:", u, cx_str("duration"));
    }
    if (s) objc_release(s);
    if (u) objc_release(u);
    return d;
}

/* Tempos de saída: o deslocamento do output PTS (CMSampleBufferSetOutputPresentationTimeStamp) vale para
 * todas as amostras; sem ele são os tempos de entrada. Não há multiplicador de velocidade no mOS. */
cm_time_t CMTimeAdd(cm_time_t a, cm_time_t b);
cm_time_t CMTimeSubtract(cm_time_t a, cm_time_t b);
int CMSampleBufferGetOutputSampleTimingInfoArray(void *s, long entries, cm_timing_t *out, long *need) {
    sb_t *b = as_sb(s);
    if (!b) return CM_BAD_SAMPLE;
    int rc = cm_timing_copy(b->times, b->ns, out, entries, need);
    if (rc || !out || !b->has_opt || !b->times || b->ns < 1) return rc;
    if (!(b->times[0].presentationTimeStamp.flags & 1)) return 0;
    cm_time_t delta = CMTimeSubtract(b->opt, b->times[0].presentationTimeStamp);
    for (long i = 0; i < b->ns; i++) {
        if (out[i].presentationTimeStamp.flags & 1) out[i].presentationTimeStamp = CMTimeAdd(out[i].presentationTimeStamp, delta);
        if (out[i].decodeTimeStamp.flags & 1) out[i].decodeTimeStamp = CMTimeAdd(out[i].decodeTimeStamp, delta);
    }
    return 0;
}
cm_time_t CMSampleBufferGetOutputDuration(void *s) { return CMSampleBufferGetDuration(s); }
cm_time_t CMSampleBufferGetOutputDecodeTimeStamp(void *s) {
    sb_t *b = as_sb(s);
    if (!b || !b->times) return time_invalid();
    cm_time_t d = b->times[0].decodeTimeStamp;
    if (!b->has_opt || !(d.flags & 1) || !(b->times[0].presentationTimeStamp.flags & 1)) return d;
    return CMTimeAdd(d, CMTimeSubtract(b->opt, b->times[0].presentationTimeStamp));
}

/* ---- lacunas do corpus */
CFCONST(kCMFormatDescriptionExtension_ContainsAlphaChannel, "ContainsAlphaChannel")
CFCONST(kCMFormatDescriptionTransferFunction_ITU_R_709_2, "ITU_R_709_2")
CFCONST(kCMSampleAttachmentKey_DependsOnOthers, "DependsOnOthers")
CFCONST(kCMSampleBufferAttachmentKey_DroppedFrameReason, "DroppedFrameReason")
CFCONST(kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration, "EndsPreviousSampleDuration")
/* medidos num macOS 26 (13 dez. 2026) */
CFCONST(kCMHEVCTemporalLevelInfoKey_LevelIndex, "LevelIndex")
CFCONST(kCMHEVCTemporalLevelInfoKey_ProfileIndex, "ProfileIndex")
CFCONST(kCMHEVCTemporalLevelInfoKey_TemporalLevel, "TemporalLevel")
CFCONST(kCMHEVCTemporalLevelInfoKey_TierFlag, "TierFlag")
CFCONST(kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType, "HEVCSyncSampleNALUnitType")
CFCONST(kCMSampleAttachmentKey_HEVCTemporalLevelInfo, "HEVCTemporalLevelInfo")
CFCONST(kCMSampleAttachmentKey_PartialSync, "PartialSync")
CFCONST(kCMSampleBufferAttachmentKey_TrimDurationAtStart, "TrimDurationAtStart")
CFCONST(kCMSoundDescriptionFlavor_ISOFamily, "ISOFamily")
const void *CMAudioFormatDescriptionGetChannelLayout(void *d, size_t *size) {
    fd_t *f = as_fd(d);
    if (size) *size = f ? f->layout_n : 0;
    return f && f->layout_n ? f->layout : 0;
}
int CMFormatDescriptionCreate(void *a, u32 media, u32 sub, id ext, void **out) {
    (void)a;
    if (!out) return CM_BAD_FMT;
    fd_t *f = fd_new(media, sub);
    if (!f) return CM_BAD_FMT;
    if (ext) { objc_release(f->ext); f->ext = objc_retain(MSG0(id, ext, "mutableCopy")); }
    *out = f;
    return 0;
}
typedef struct { double x, y, w, h; } cm_rect_t;
/* CleanAperture (Width, Height, HorizontalOffset, VerticalOffset: deslocamento do centro) ou o quadro inteiro */
cm_rect_t CMVideoFormatDescriptionGetCleanAperture(void *d, u8 top_left) {
    (void)top_left;   /* a abertura é centrada: a origem fica igual nos dois sentidos de y */
    fd_t *f = as_fd(d);
    cm_rect_t r = {0, 0, f ? f->w : 0, f ? f->h : 0};
    id ca = f && f->ext ? MSG(id, f->ext, "objectForKey:", cx_str("CleanAperture")) : 0;
    if (!ca) return r;
    id W = MSG(id, ca, "objectForKey:", cx_str("Width")), H = MSG(id, ca, "objectForKey:", cx_str("Height"));
    id HO = MSG(id, ca, "objectForKey:", cx_str("HorizontalOffset")), VO = MSG(id, ca, "objectForKey:", cx_str("VerticalOffset"));
    double w = W ? MSG0(double, W, "doubleValue") : r.w, h = H ? MSG0(double, H, "doubleValue") : r.h;
    double ho = HO ? MSG0(double, HO, "doubleValue") : 0, vo = VO ? MSG0(double, VO, "doubleValue") : 0;
    r.x = (f->w - w) / 2 + ho; r.y = (f->h - h) / 2 + vo; r.w = w; r.h = h;
    return r;
}
extern const void *kCMSampleBufferNotification_DataBecameReady;
int CMSampleBufferSetDataReady(void *s) {
    sb_t *b = as_sb(s);
    if (!b) return CM_BAD_SAMPLE;
    int was = b->ready;
    b->ready = 1;
    if (!was) cx_cm_sb_post(b, kCMSampleBufferNotification_DataBecameReady, 0);
    return 0;
}
/* CMTimeMakeFromDictionary: chaves value, timescale, flags, epoch */
cm_time_t CMTimeMakeFromDictionary(id d) {
    cm_time_t t = {0, 0, 0, 0};
    if (!d) return t;
    id v = MSG(id, d, "objectForKey:", cx_str("value")), s = MSG(id, d, "objectForKey:", cx_str("timescale"));
    id fl = MSG(id, d, "objectForKey:", cx_str("flags")), ep = MSG(id, d, "objectForKey:", cx_str("epoch"));
    if (!v || !s || !fl) return t;
    t.value = MSG0(i64, v, "longLongValue");
    t.timescale = (i32)MSG0(i64, s, "longLongValue");
    t.flags = (u32)MSG0(i64, fl, "longLongValue");
    t.epoch = ep ? MSG0(i64, ep, "longLongValue") : 0;
    return t;
}
/* CMSimpleQueue: anel de ponteiros de um produtor e um consumidor */
typedef struct { u32 magic; i32 cap; volatile i32 head, count; const void **e; } cm_sq_t;
#define SQ_MAGIC 0x53514d43u
int CMSimpleQueueCreate(void *a, i32 capacity, void **out) {
    (void)a;
    if (!out || capacity <= 0) return -12770;
    cm_sq_t *q = calloc(1, sizeof *q);
    if (!q || !(q->e = calloc((size_t)capacity, sizeof(void *)))) { free(q); return -12770; }
    q->magic = SQ_MAGIC; q->cap = capacity;
    *out = q;
    return 0;
}
static cm_sq_t *sq(void *p) { cm_sq_t *q = p; return q && q->magic == SQ_MAGIC ? q : 0; }
int CMSimpleQueueEnqueue(void *p, const void *e) {
    cm_sq_t *q = sq(p);
    if (!q || !e) return -12770;
    if (__atomic_load_n(&q->count, __ATOMIC_ACQUIRE) >= q->cap) return -12771;   /* cheia */
    q->e[(q->head + q->count) % q->cap] = e;
    __atomic_add_fetch(&q->count, 1, __ATOMIC_RELEASE);
    return 0;
}
const void *CMSimpleQueueDequeue(void *p) {
    cm_sq_t *q = sq(p);
    if (!q || __atomic_load_n(&q->count, __ATOMIC_ACQUIRE) <= 0) return 0;
    const void *e = q->e[q->head];
    q->head = (q->head + 1) % q->cap;
    __atomic_sub_fetch(&q->count, 1, __ATOMIC_RELEASE);
    return e;
}
const void *CMSimpleQueueGetHead(void *p) { cm_sq_t *q = sq(p); return q && q->count > 0 ? q->e[q->head] : 0; }
int CMSimpleQueueReset(void *p) { cm_sq_t *q = sq(p); if (!q) return -12770; q->head = 0; q->count = 0; return 0; }
i32 CMSimpleQueueGetCapacity(void *p) { cm_sq_t *q = sq(p); return q ? q->cap : 0; }
i32 CMSimpleQueueGetCount(void *p) { cm_sq_t *q = sq(p); return q ? __atomic_load_n(&q->count, __ATOMIC_ACQUIRE) : 0; }
/* CMMemoryPool: os blocos vêm do alocador padrão (o malloc do mOS já reaproveita); Invalidate desliga o pool */
typedef struct { u32 magic; int valid; } cm_pool_t;
void *CMMemoryPoolCreate(id options) { (void)options; cm_pool_t *p = calloc(1, sizeof *p); if (p) { p->magic = 0x4c4f4f50; p->valid = 1; } return p; }
void *CMMemoryPoolGetAllocator(void *pool) { (void)pool; return 0; /* kCFAllocatorDefault */ }
void CMMemoryPoolFlush(void *pool) { (void)pool; }
void CMMemoryPoolInvalidate(void *pool) { cm_pool_t *p = pool; if (p && p->magic == 0x4c4f4f50) p->valid = 0; }
/* relógio do dispositivo de áudio: o mOS tem uma saída; o relógio anda com o host, como o CMAudioClock */
int CMAudioClockCreate(void *a, void **out);
/* qual dispositivo cada relógio segue fica numa tabela ao lado (UID nulo / id 0 = segue o dispositivo padrão) */
typedef struct { void *clock; id uid; u32 dev; int tracking; } cm_adc_t;
static cm_adc_t g_adc[32];
static volatile int g_adc_lock;
static cm_adc_t *adc_slot(void *clock, int make) {
    cm_adc_t *free_s = 0;
    for (int i = 0; i < 32; i++) {
        if (g_adc[i].clock == clock) return &g_adc[i];
        if (!g_adc[i].clock && !free_s) free_s = &g_adc[i];
    }
    if (make && free_s) { free_s->clock = clock; return free_s; }
    return 0;
}
static int adc_set(void *clock, id uid, u32 dev, int make) {
    while (__atomic_exchange_n(&g_adc_lock, 1, __ATOMIC_ACQUIRE)) {}
    cm_adc_t *s = adc_slot(clock, make);
    if (s) {
        if (s->uid) objc_release(s->uid);
        s->uid = uid ? objc_retain(uid) : 0;
        s->dev = dev;
        s->tracking = !uid && !dev;
    }
    __atomic_store_n(&g_adc_lock, 0, __ATOMIC_RELEASE);
    return s ? 0 : -12746;                               /* kCMClockError_InvalidParameter: não é relógio de dispositivo */
}
int CMAudioDeviceClockCreate(void *a, id uid, void **out) {
    int rc = CMAudioClockCreate(a, out);
    if (!rc && out && *out) adc_set(*out, uid, 0, 1);
    return rc;
}
int CMAudioDeviceClockCreateFromAudioDeviceID(void *a, u32 dev, void **out) {
    int rc = CMAudioClockCreate(a, out);
    if (!rc && out && *out) adc_set(*out, 0, dev, 1);
    return rc;
}
int CMAudioDeviceClockSetAudioDeviceUID(void *clock, id uid) { return clock ? adc_set(clock, uid, 0, 0) : -12745; }
int CMAudioDeviceClockSetAudioDeviceID(void *clock, u32 dev) { return clock ? adc_set(clock, 0, dev, 0) : -12745; }
int CMAudioDeviceClockGetAudioDevice(void *clock, id *uid, u32 *dev, u8 *tracking) {
    if (!clock) return -12745;                           /* kCMClockError_MissingRequiredParameter */
    while (__atomic_exchange_n(&g_adc_lock, 1, __ATOMIC_ACQUIRE)) {}
    cm_adc_t *s = adc_slot(clock, 0);
    if (s) {
        if (uid) *uid = s->uid;
        if (dev) *dev = s->dev;
        if (tracking) *tracking = (u8)s->tracking;
    }
    __atomic_store_n(&g_adc_lock, 0, __ATOMIC_RELEASE);
    return s ? 0 : -12746;
}
/* CFTypeIDs da faixa do CoreMedia do mOS (cm_objs.h) */
u64 CMSimpleQueueGetTypeID(void) { return 0x434D4107; }
u64 CMMemoryPoolGetTypeID(void) { return 0x434D4108; }
