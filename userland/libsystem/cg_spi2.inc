/* CoreGraphics: o que faltava da API pública recente (macOS 15/26) e as SPI de CGContext, CGGState, CGPath, CGImage,
 * CGColorTransform, CGIOSurfaceContext, CGPattern, CGShading, CGFunction, CGGradient, CGDataProvider e CGDataConsumer
 * que têm semântica clara. Incluído no fim do cg_spi.inc (usa cgobj_t, cg_bmx_t, cgspace_t, cgcolx_t, cgconv_t,
 * cgpattern_t, cgshade_t, cgfunc_t, cggrad_t, cgpath_t e space_prof, todos do coregraphics.c e dos .inc dele).
 *
 * Cores e conversão: o mOS guarda e desenha em ARGB de 8 bits por canal (cg_spi.inc). O headroom de uma cor é um
 * metadado guardado na cor; a conversão de buffers (CGConvertColorDataWithFormat, CGColorConversionInfoConvertData)
 * passa pelo caminho do CGImage → CGBitmapContext, o mesmo do CGContextDrawImage, e aceita os formatos que esse
 * caminho aceita (cg_pixel.inc).
 *
 * Feito de verdade: getters das opções de fonte, CTM base, espaço de cor do contexto, operação de composição (vira
 * blend mode, e volta), cópia/troca do estado gráfico do topo (alfa, CTM, cores, fonte, corpo), cantos contínuos e
 * cantos desiguais em CGPath, padrão de uma imagem, CGColorTransform (pelo motor do ColorSync), contexto sobre um
 * IOSurface, PDF marcado (/MarkInfo /Marked).
 * Guardado sem efeito no desenho: CGContextSetStyle, CGImageSetCachingFlags, CGDataProviderSetProperty,
 * CGEnterLockdownModeForPDF. Stubs que devolvem NULL/false: CGContextCreateWithDelegate,
 * CGDataProviderCreateMultiRangeDirectAccess, CGPSConverterAbort (o conversor PostScript não existe no mOS). */

extern const void *kCGColorSpaceExtendedRange;
extern const void *kCGEXRToneMappingGammaDefog, *kCGEXRToneMappingGammaExposure, *kCGEXRToneMappingGammaKneeLow,
    *kCGEXRToneMappingGammaKneeHigh;
extern const void *kCGAdaptiveMaximumBitDepth;
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
id CFDictionaryCreate(void *alloc, const void **keys, const void **vals, long n, const void *kcb, const void *vcb);
void *ColorSyncProfileCopyData(void *prof, void **err);
id CFErrorCreate(void *alloc, id domain, long code, id info);
extern const void *kCFErrorDomainOSStatus;
void _Block_release(const void *b);
void *CGColorSpaceCreateExtended(void *s);
void CGContextDrawImage(void *c, CGRect rect, void *image);
void CGContextSetBlendMode(void *c, int mode);
void *CGBitmapContextCreateWithData(void *data, size_t w, size_t h, size_t bpc, size_t bpr, void *space, u32 info,
                                    void (*release)(void *info, void *data), void *rinfo);

/* invocação de bloco: o ponteiro da função fica em +16 (layout do Block ABI) */
#define CG2_INVOKE(blk) (*(void **)((u8 *)(blk) + 16))

/* ================================================================ CGColor: content headroom (macOS 26) */
/* o espaço tem de ser HDR (PQ/HLG) ou RGB de faixa estendida; headroom 0 num espaço HDR pede o padrão do espaço,
 * que é o kCGDefaultHDRImageContentHeadroom (cg_keys.c) */
extern float kCGDefaultHDRImageContentHeadroom;
void *CGColorCreateWithContentHeadroom(float headroom, void *space, CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    cgspace_t *s = space;
    void *own = 0;
    if (!s) s = own = CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB);
    if (!s || s->model != 1 || (!s->extended && !space_is_hdr(s)) || headroom < 0) {
        if (own) CGColorSpaceRelease(own);
        return 0;
    }
    if (headroom == 0 && space_is_hdr(s)) headroom = kCGDefaultHDRImageContentHeadroom;
    CGFloat c[4] = {r, g, b, a};
    id o = space_color(s, c, 4, 0);
    cgcolx_t *x = colx(o);
    if (x) x->headroom = headroom;
    if (own) CGColorSpaceRelease(own);
    return o;
}
float CGColorGetContentHeadroom(const void *c) { cgcolx_t *x = colx(c); return x ? x->headroom : 0.0f; }

/* ================================================================ CGColorSpace a partir de um perfil do ColorSync */
void *CGColorSpaceCreateWithColorSyncProfile(void *prof, id options) {
    if (!prof) return 0;
    id data = (id)ColorSyncProfileCopyData(prof, 0);
    if (!data) return 0;
    void *s = CGColorSpaceCreateWithICCData(data);
    objc_release(data);
    id ext = options ? CFDictionaryGetValue(options, kCGColorSpaceExtendedRange) : 0;
    if (s && ext && (const void *)ext == kCFBooleanTrue) {
        void *e = CGColorSpaceCreateExtended(s);
        CGColorSpaceRelease(s);
        s = e;
    }
    return s;
}

/* ================================================================ CGColorConversionInfo */
/* a lista (espaço, tipo, intenção)... termina num espaço NULL, como na CGColorConversionInfoCreateFromList */
void *CGColorConversionInfoCreateFromListWithArguments(id options, void *space, int type, int intent, va_list args) {
    (void)options;
    if (!space) return 0;
    cgconv_t *c = conv_new();
    if (!c) return 0;
    c->space[0] = objc_retain((id)space); c->type[0] = type; c->intent[0] = intent; c->n = 1;
    va_list aq;                                   /* cópia: o va_list do chamador continua utilizável */
    va_copy(aq, args);
    for (;;) {
        void *s = va_arg(aq, void *);
        if (!s || c->n >= 8) break;
        c->space[c->n] = objc_retain((id)s);
        c->type[c->n] = va_arg(aq, int);
        c->intent[c->n] = va_arg(aq, int);
        c->n++;
    }
    va_end(aq);
    return c;
}
/* tone mapping entre headrooms: o conteúdo do mOS já é cortado em 1.0 (8 bits), então o mapeamento é a
 * identidade e a conversão é a de espaço para espaço; métodos fora de CGToneMapping (0...5) são recusados */
void *CGColorConversionInfoCreateForToneMapping(void *src, float sh, void *dst, float dh, u32 method, id options, id *error) {
    (void)options;
    if (error) *error = 0;
    if (!src || !dst || method > 5 || sh < 0 || dh < 0) {
        if (error) *error = CFErrorCreate(0, (id)kCFErrorDomainOSStatus, -50, 0);
        return 0;
    }
    return CGColorConversionInfoCreate(src, dst);
}
typedef struct { u32 version; u32 bitmapInfo; size_t bpc, bpp, bpr; } cg2_buffer_format;   /* CGColorBufferFormat */
/* converte um buffer: o de origem vira CGImage no primeiro espaço, e é desenhado (modo cópia) num CGBitmapContext
 * do último espaço em cima do buffer de destino */
static bool cg2_convert(size_t w, size_t h, void *dst, void *dspace, u32 dinfo, size_t dbpc, size_t dbpr,
                        const void *src, void *sspace, u32 sinfo, size_t sbpc, size_t sbpp, size_t sbpr) {
    if (!w || !h || !dst || !src || !dspace || !sspace || !sbpc || !sbpp || !sbpr || !dbpr) return false;
    void *prov = CGDataProviderCreateWithData(0, src, sbpr * h, 0);
    if (!prov) return false;
    void *img = CGImageCreate(w, h, sbpc, sbpp, sbpr, sspace, sinfo, prov, 0, false, 0);
    CGDataProviderRelease(prov);
    if (!img) return false;
    void *ctx = CGBitmapContextCreate(dst, w, h, dbpc, dbpr, dspace, dinfo);
    if (!ctx) { CGImageRelease(img); return false; }
    CGContextSetBlendMode(ctx, 17);                /* kCGBlendModeCopy */
    CGRect r = {{0, 0}, {(double)w, (double)h}};
    CGContextDrawImage(ctx, r, img);
    CGContextRelease(ctx);
    CGImageRelease(img);
    return true;
}
bool CGColorConversionInfoConvertData(void *info, size_t w, size_t h, void *dst, cg2_buffer_format df, const void *src,
                                      cg2_buffer_format sf, id options) {
    (void)options;
    cgconv_t *c = info;
    if (!c || c->n < 2 || df.version != 0 || sf.version != 0) return false;
    return cg2_convert(w, h, dst, c->space[c->n - 1], df.bitmapInfo, df.bpc, df.bpr ? df.bpr : (w * df.bpp + 7) / 8,
                       src, c->space[0], sf.bitmapInfo, sf.bpc, sf.bpp, sf.bpr ? sf.bpr : (w * sf.bpp + 7) / 8);
}
/* CGColorDataFormat: o espaço vem como CGColorSpace ou como nome; a forma de property list do IOSurface não é
 * aceita (false), como um espaço que o CoreGraphics não reconhece */
typedef struct { u32 version; id space; u32 bitmapInfo; size_t bpc, bpr; i32 intent; CGFloat *decode; } cg2_color_data_format;
static void *cg2_fmt_space(id v) {
    if (!v) return 0;
    if (cx_is_str(v)) return CGColorSpaceCreateWithName(v);
    if (space_cls && cx_is_subclass(*(cx_class_t **)v, space_cls)) return CGColorSpaceRetain(v);
    return 0;
}
static size_t cg2_fmt_bpp(void *space, u32 info, size_t bpc) {
    u32 ai = info & 0x1F;
    size_t n = CGColorSpaceGetNumberOfComponents(space);
    if (ai == AI_ONLY) n = 0;
    if (ai != AI_NONE) n++;
    return n * bpc;
}
bool CGConvertColorDataWithFormat(size_t w, size_t h, void *dst, cg2_color_data_format df, void *src, cg2_color_data_format sf, id options) {
    (void)options;
    if (df.version != 0 || sf.version != 0 || !df.bpc || !sf.bpc) return false;
    void *ds = cg2_fmt_space(df.space), *ss = cg2_fmt_space(sf.space);
    bool ok = false;
    if (ds && ss) {
        size_t dbpp = cg2_fmt_bpp(ds, df.bitmapInfo, df.bpc), sbpp = cg2_fmt_bpp(ss, sf.bitmapInfo, sf.bpc);
        if ((sf.bitmapInfo & 0x1F) == AI_ONLY) sbpp = sf.bpc;
        ok = cg2_convert(w, h, dst, ds, df.bitmapInfo, df.bpc, df.bpr ? df.bpr : (w * dbpp + 7) / 8,
                         src, ss, sf.bitmapInfo, sf.bpc, sbpp, sf.bpr ? sf.bpr : (w * sbpp + 7) / 8);
    }
    if (ds) CGColorSpaceRelease(ds);
    if (ss) CGColorSpaceRelease(ss);
    return ok;
}

/* ================================================================ tone mapping EXR gamma: as opções padrão
 * (os valores que o CGEXRToneMappingGamma.h documenta: defog 0, exposição 0, knee low 0, knee high 5) */
id CGEXRToneMappingGammaGetDefaultOptions(void) {
    static id d;
    if (!d) {
        const void *k[4] = {kCGEXRToneMappingGammaDefog, kCGEXRToneMappingGammaExposure, kCGEXRToneMappingGammaKneeLow,
                            kCGEXRToneMappingGammaKneeHigh};
        const void *v[4] = {cx_num_d(0), cx_num_d(0), cx_num_d(0), cx_num_d(5)};
        d = CFDictionaryCreate(0, k, v, 4, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    }
    return d;
}

/* ================================================================ CGRenderingBufferProvider (macOS 26) */
typedef struct {
    cx_class_t *isa; u32 magic;
    void *info; size_t size;
    void *lock, *unlock, *rel;           /* blocos copiados */
    id data;                             /* CreateWithCFData: o CFMutableData retido */
    void *ptr; int locks;
} cgrbp_t;
#define RBP_MAGIC 0x52425056u
static cx_class_t rbp_c, rbp_m;
static int rbp_ready;
static void rbp_dealloc(id self, SEL s) {
    (void)s;
    cgrbp_t *p = (cgrbp_t *)self;
    if (p->rel) { ((void (*)(void *, void *))CG2_INVOKE(p->rel))(p->rel, p->info); _Block_release(p->rel); }
    if (p->lock) _Block_release(p->lock);
    if (p->unlock) _Block_release(p->unlock);
    if (p->data) objc_release(p->data);
    p->magic = 0;
    cx_object_free(self);
}
static u64 rbp_tid(id self, SEL s) { (void)self; (void)s; return 0x2BD; }
static cgrbp_t *rbp_new(void) {
    if (!rbp_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&rbp_c, &rbp_m, "CGRenderingBufferProvider", ns, (u32)(sizeof(cgrbp_t) - sizeof(void *)));
        cx_add_method(&rbp_c, "dealloc", (void *)rbp_dealloc);
        cx_add_method(&rbp_c, "_cfTypeID", (void *)rbp_tid);
        rbp_ready = 1;
    }
    cgrbp_t *p = (cgrbp_t *)cx_alloc_instance(&rbp_c);
    if (p) p->magic = RBP_MAGIC;
    return p;
}
static cgrbp_t *as_rbp(const void *p) { const cgrbp_t *r = p; return r && r->magic == RBP_MAGIC ? (cgrbp_t *)r : 0; }
u64 CGRenderingBufferProviderGetTypeID(void) { return 0x2BD; }
void *CGRenderingBufferProviderCreate(void *info, size_t size, void *lock, void *unlock, void *rel) {
    if (!lock || !size) return 0;
    cgrbp_t *p = rbp_new();
    if (!p) return 0;
    p->info = info; p->size = size;
    p->lock = _Block_copy(lock);
    p->unlock = unlock ? _Block_copy(unlock) : 0;
    p->rel = rel ? _Block_copy(rel) : 0;
    return p;
}
u8 *CFDataGetMutableBytePtr(id d);
id CFDataCreateMutable(void *alloc, long cap);
void CFDataSetLength(id d, long n);
void *CGRenderingBufferProviderCreateWithCFData(id data) {
    if (!data || CFDataGetLength(data) <= 0) return 0;
    cgrbp_t *p = rbp_new();
    if (!p) return 0;
    p->data = objc_retain(data);
    p->size = (size_t)CFDataGetLength(data);
    return p;
}
size_t CGRenderingBufferProviderGetSize(void *p) { cgrbp_t *r = as_rbp(p); return r ? r->size : 0; }
/* travas aninhadas: o bloco de lock roda na primeira, o de unlock na última */
void *CGRenderingBufferLockBytePtr(void *p) {
    cgrbp_t *r = as_rbp(p);
    if (!r) return 0;
    if (r->locks) { r->locks++; return r->ptr; }
    void *ptr = r->data ? (void *)CFDataGetMutableBytePtr(r->data)
                        : ((void *(*)(void *, void *))CG2_INVOKE(r->lock))(r->lock, r->info);
    if (!ptr) return 0;
    r->ptr = ptr;
    r->locks = 1;
    return ptr;
}
void CGRenderingBufferUnlockBytePtr(void *p) {
    cgrbp_t *r = as_rbp(p);
    if (!r || !r->locks) return;
    if (--r->locks) return;
    if (r->unlock) ((void (*)(void *, void *, void *))CG2_INVOKE(r->unlock))(r->unlock, r->info, r->ptr);
    r->ptr = 0;
}

/* ================================================================ CGBitmapContextCreateAdaptive (macOS 26)
 * No macOS o contexto grava o desenho e escolhe profundidade, espaço e headroom quando a imagem é pedida. O mOS
 * desenha em 8 bits por canal e não tem conteúdo acima de 1.0, então a escolha é feita na criação: RGBA 8 bits
 * pré-multiplicado em sRGB (ou o que o onResolve devolver), com o buffer do onAllocate (ou do próprio contexto). */
typedef struct { u32 deepest; u32 models; bool wide, transparency; float headroom; } cg2_content_info;
typedef struct {
    size_t width, height, bytesPerPixel, alignedBytesPerRow;
    u32 component, layout, format;
    void *colorSpace;
    bool premultiplied;
    u32 byteOrder;
    float edrTargetHeadroom;
} cg2_bitmap_params;
typedef struct { void *prov, *onfree; cg2_content_info ci; cg2_bitmap_params bp; } cg2_adaptive_t;
static void cg2_adaptive_release(void *info, void *data) {
    (void)data;
    cg2_adaptive_t *a = info;
    CGRenderingBufferUnlockBytePtr(a->prov);
    if (a->onfree) {
        ((void (*)(void *, void *, const void *, const void *))CG2_INVOKE(a->onfree))(a->onfree, a->prov, &a->ci, &a->bp);
        _Block_release(a->onfree);
    }
    objc_release((id)a->prov);
    if (a->bp.colorSpace) CGColorSpaceRelease(a->bp.colorSpace);
    free(a);
}
/* CGBitmapParameters → (bits por componente, CGBitmapInfo) aceitos pelo CGBitmapContextCreate do mOS */
static int cg2_params_info(const cg2_bitmap_params *p, size_t *bpc, u32 *info) {
    static const u8 bits[7] = {0, 8, 16, 32, 32, 16, 10};
    if (p->component > 6 || !bits[p->component] || p->component == 5 || p->component == 6) return 0;
    *bpc = bits[p->component];
    u32 fl = p->component == 4 ? BI_FLOAT : 0, bo = p->byteOrder == 1 ? (*bpc == 16 ? BO_16L : BO_32L) : 0;
    u32 pm = p->premultiplied;
    switch (p->layout) {
    case 0: *info = AI_ONLY; break;                                     /* alfa só */
    case 1: *info = AI_NONE; break;                                     /* cinza */
    case 2: *info = pm ? AI_PLAST : AI_LAST; break;                     /* cinza + alfa */
    case 3: *info = (pm ? AI_PLAST : AI_LAST) | fl | bo; break;         /* RGBA */
    case 4: *info = (pm ? AI_PFIRST : AI_FIRST) | fl | bo; break;       /* ARGB */
    case 5: *info = AI_SKIPLAST | fl | bo; break;                       /* RGBX */
    case 6: *info = AI_SKIPFIRST | fl | bo; break;                      /* XRGB */
    case 7: *info = (pm ? AI_PFIRST : AI_FIRST) | BO_32L; break;        /* BGRA (8 bits) */
    case 8: *info = AI_SKIPFIRST | BO_32L; break;                       /* BGRX (8 bits) */
    default: return 0;
    }
    return 1;
}
static void cg2_adaptive_error(void *onerr, long code, const cg2_content_info *ci, const cg2_bitmap_params *bp) {
    if (!onerr) return;
    id e = CFErrorCreate(0, (id)kCFErrorDomainOSStatus, code, 0);
    if (!e) return;
    ((void (*)(void *, id, const void *, const void *))CG2_INVOKE(onerr))(onerr, e, ci, bp);
    objc_release(e);
}
void *CGBitmapContextCreateAdaptive(size_t w, size_t h, id aux, void *onResolve, void *onAllocate, void *onFree, void *onError) {
    (void)aux;                                   /* kCGAdaptiveMaximumBitDepth: o mOS já fica em 8 bits */
    if (!w || !h) return 0;
    cg2_adaptive_t *a = calloc(1, sizeof *a);
    if (!a) return 0;
    a->ci.deepest = 1; a->ci.models = 1u << 1; a->ci.transparency = true; a->ci.headroom = 1.0f;   /* 8 bits, RGB */
    a->bp.width = w; a->bp.height = h; a->bp.bytesPerPixel = 4;
    a->bp.alignedBytesPerRow = (w * 4 + 63) & ~(size_t)63;
    a->bp.component = 1; a->bp.layout = 3; a->bp.format = 0;
    a->bp.colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    a->bp.premultiplied = true; a->bp.byteOrder = 0; a->bp.edrTargetHeadroom = 1.0f;
    void *cs0 = a->bp.colorSpace;
    if (onResolve) ((bool (*)(void *, const void *, void *))CG2_INVOKE(onResolve))(onResolve, &a->ci, &a->bp);
    if (a->bp.colorSpace != cs0) {               /* o cliente trocou o espaço: passa a ser retido aqui */
        if (a->bp.colorSpace) CGColorSpaceRetain(a->bp.colorSpace);
        CGColorSpaceRelease(cs0);
    }
    size_t bpc;
    u32 info;
    if (!cg2_params_info(&a->bp, &bpc, &info) || a->bp.width != w || a->bp.height != h || !a->bp.colorSpace) {
        cg2_adaptive_error(onError, -50, &a->ci, &a->bp);
        if (a->bp.colorSpace) CGColorSpaceRelease(a->bp.colorSpace);
        free(a);
        return 0;
    }
    size_t bpr = a->bp.alignedBytesPerRow, need = bpr * h;
    void *prov = onAllocate ? ((void *(*)(void *, const void *, const void *))CG2_INVOKE(onAllocate))(onAllocate, &a->ci, &a->bp) : 0;
    if (!prov && !onAllocate) {
        id d = CFDataCreateMutable(0, (long)need);
        if (d) { CFDataSetLength(d, (long)need); prov = CGRenderingBufferProviderCreateWithCFData(d); objc_release(d); }
    }
    void *data = prov && CGRenderingBufferProviderGetSize(prov) >= need ? CGRenderingBufferLockBytePtr(prov) : 0;
    void *ctx = data ? CGBitmapContextCreateWithData(data, w, h, bpc, bpr, a->bp.colorSpace, info, cg2_adaptive_release, a) : 0;
    if (!ctx) {
        cg2_adaptive_error(onError, -108, &a->ci, &a->bp);
        if (data) CGRenderingBufferUnlockBytePtr(prov);
        if (prov) objc_release((id)prov);
        CGColorSpaceRelease(a->bp.colorSpace);
        free(a);
        return 0;
    }
    a->prov = prov;
    a->onfree = onFree ? _Block_copy(onFree) : 0;
    memset(data, 0, need);
    return ctx;
}
void CGContextSetAlpha(void *c, double a);
void CGContextSetFillColorWithColor(void *c, void *color);
void CGContextSetStrokeColorWithColor(void *c, void *color);
void CGContextSetFont(void *c, void *font);
void CGContextSetFontSize(void *c, double s);
void *CGColorRetain(void *c);
void CGColorRelease(void *c);
void *CGFontRetain(void *f);
void CGFontRelease(void *f);
void *IOSurfaceGetBaseAddress(void *s);
u64 IOSurfaceGetWidth(void *s);
u64 IOSurfaceGetHeight(void *s);
u64 IOSurfaceGetBytesPerRow(void *s);
void *CFURLCreateFromFileSystemRepresentation(void *alloc, const u8 *buf, long len, u8 isdir);
void *CGImageDestinationCreateWithURL(void *url, const void *type, size_t count, void *opts);
void CGImageDestinationAddImage(void *d, void *img, void *props);
bool CGImageDestinationFinalize(void *d);
void *CFStringCreateWithCString(void *alloc, const char *s, u32 enc);
void CFRelease(void *o);
pdf_obj *CGPDFDocumentGetCatalog(void *d);
bool CGPDFDictionaryGetBoolean(pdf_obj *d, const char *k, u8 *v);
bool CGPDFDictionaryGetDictionary(pdf_obj *d, const char *k, pdf_obj **v);

/* ---------------------------------------------------------------- CGContext: fontes, base, espaço, composição */
bool CGContextGetAllowsFontSmoothing(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 1); }
bool CGContextGetShouldSmoothFonts(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 2); }
bool CGContextGetAllowsFontSubpixelPositioning(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 4); }
bool CGContextGetShouldSubpixelPositionFonts(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 8); }
bool CGContextGetAllowsFontSubpixelQuantization(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 16); }
bool CGContextGetShouldSubpixelQuantizeFonts(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 32); }
bool CGContextGetShouldAntialiasFonts(void *c) { cgobj_t *o = bm(c); return !o || !(o->ffl & 64); }
/* CGFontRenderingStyle: 1 antisserrilhado, 2 suavização, 4 posição subpixel, 8 quantização subpixel (0x200,
 * "plataforma", não muda o desenho aqui e não é guardado). O estilo é a soma dos bits "Should*" do contexto e o
 * permitido, a dos "Allows*" (o antisserrilhado permitido é o geral, CGContextSetAllowsAntialiasing). */
bool CGContextGetAllowsAntialiasing(void *c);
void CGContextSetFontRenderingStyle(void *c, u32 style) {
    if (!bm(c)) return;
    CGContextSetShouldAntialiasFonts(c, (style & 1) != 0);
    CGContextSetShouldSmoothFonts(c, (style & 2) != 0);
    CGContextSetShouldSubpixelPositionFonts(c, (style & 4) != 0);
    CGContextSetShouldSubpixelQuantizeFonts(c, (style & 8) != 0);
}
u32 CGContextGetFontRenderingStyle(void *c) {
    if (!bm(c)) return 0;
    return (CGContextGetShouldAntialiasFonts(c) ? 1u : 0) | (CGContextGetShouldSmoothFonts(c) ? 2u : 0) |
           (CGContextGetShouldSubpixelPositionFonts(c) ? 4u : 0) | (CGContextGetShouldSubpixelQuantizeFonts(c) ? 8u : 0);
}
u32 CGContextGetAllowedFontRenderingStyle(void *c) {
    if (!bm(c)) return 0;
    return (CGContextGetAllowsAntialiasing(c) ? 1u : 0) | (CGContextGetAllowsFontSmoothing(c) ? 2u : 0) |
           (CGContextGetAllowsFontSubpixelPositioning(c) ? 4u : 0) | (CGContextGetAllowsFontSubpixelQuantization(c) ? 8u : 0);
}
/* a base é o que CGContextResetCTM restaura: a troca de eixo do bitmap (origem embaixo à esquerda, y para cima), ou a
 * que CGContextSetBaseCTM pôs; é também a transformação padrão do espaço do usuário para o do dispositivo */
CGAffineTransform CGContextGetBaseCTM(void *c) {
    cgobj_t *o = bm(c);
    CGAffineTransform t = CGAffineTransformIdentity;
    if (!o) return t;
    if (o->hasbase) { t.a = o->base[0]; t.b = o->base[1]; t.c = o->base[2]; t.d = o->base[3]; t.tx = o->base[4]; t.ty = o->base[5]; return t; }
    t.d = -1; t.ty = (double)o->h;
    return t;
}
CGAffineTransform CGContextGetDefaultUserSpaceToDeviceSpaceTransform(void *c) { return CGContextGetBaseCTM(c); }
/* espaço de cor do contexto ("Get": sem referência nova) */
void *CGContextGetColorSpace(void *c) {
    cgobj_t *o = bm(c);
    return o && o->space ? o->space : srgb_kept();
}
/* operações de composição do NSCompositingOperation/CGCompositeOperation (0 Clear, 1 Copy, 2 SourceOver ...
 * 13 PlusLighter) e os modos de mistura de Porter-Duff do CGBlendMode (16 Clear ... 27 PlusLighter);
 * 12 (Highlight) desenha como SourceOver */
static const i32 comp_to_blend[14] = { 16, 17, 0, 18, 19, 20, 21, 22, 23, 24, 25, 26, 0, 27 };
void CGContextSetCompositeOperation(void *c, i32 op) {
    if (op < 0 || op > 13) return;
    CGContextSetBlendMode(c, comp_to_blend[op]);
}
i32 CGContextGetCompositeOperation(void *c) {
    i32 b = CGContextGetBlendMode(c);
    if (b == 0) return 2;                                 /* normal = SourceOver */
    for (int i = 0; i < 14; i++) if (i != 2 && i != 12 && comp_to_blend[i] == b) return i;
    return 2;                                             /* os modos não Porter-Duff desenham sobre o destino */
}
/* padrão do tracejado: a fase e até CGContextGetLineDashCount comprimentos (o chamador dimensiona pelo Count) */
void CGContextGetLineDashPattern(void *c, CGFloat *phase, CGFloat *lengths) {
    cg_bmx_t *g = bmx(bm(c));
    if (phase) *phase = g ? g->phase : 0;
    for (int i = 0; g && lengths && i < g->ndash; i++) lengths[i] = g->dash[i];
}
/* a parte do CGContextSetStyle (cg_spi.inc) que guarda o estilo para o CGContextCopyTopGState */
static void cg_style_keep(void *c, void *style) {
    cgobj_t *o = bm(c);
    if (!o || o->style == style) return;
    if (style) objc_retain((id)style);
    if (o->style) objc_release((id)o->style);
    o->style = style;
}

/* ---------------------------------------------------------------- CGGState: cópia do estado do topo */
typedef struct {
    cx_class_t *isa; u64 cfinfo;
    double alpha; CGAffineTransform ctm;
    void *fill, *stroke, *font, *style; double fsize;
} cggstate_t;
static cx_class_t GS_c, GS_m;
static int gs_ready;
static void gs_dealloc(id self, SEL s) {
    (void)s;
    cggstate_t *g = (cggstate_t *)self;
    if (g->fill) objc_release((id)g->fill);
    if (g->stroke) objc_release((id)g->stroke);
    if (g->font) objc_release((id)g->font);
    if (g->style) objc_release((id)g->style);
    cx_object_free(self);
}
static cggstate_t *as_gs(const void *p) { const cggstate_t *g = p; return g && g->isa == &GS_c ? (cggstate_t *)g : 0; }
void *CGContextCopyTopGState(void *c) {
    cgobj_t *o = bm(c);
    if (!o) return 0;
    if (!gs_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&GS_c, &GS_m, "CGGState", ns, (u32)(sizeof(cggstate_t) - sizeof(void *)));
        cx_add_method(&GS_c, "dealloc", (void *)gs_dealloc);
        gs_ready = 1;
    }
    cggstate_t *g = (cggstate_t *)cx_alloc_instance(&GS_c);
    if (!g) return 0;
    g->alpha = CGContextGetAlpha(c);
    g->ctm = CGContextGetCTM(c);
    g->fill = objc_retain((id)CGContextGetFillColorAsColor(c));
    g->stroke = objc_retain((id)CGContextGetStrokeColorAsColor(c));
    void *f = CGContextGetFont(c);
    g->font = f ? objc_retain((id)f) : 0;
    g->fsize = CGContextGetFontSize(c);
    g->style = o->style ? objc_retain((id)o->style) : 0;
    return g;
}
void CGContextReplaceTopGState(void *c, void *gstate) {
    cggstate_t *g = as_gs(gstate);
    if (!g || !bm(c)) return;
    CGContextSetAlpha(c, g->alpha);
    CGContextSetCTM(c, g->ctm);
    if (g->fill) CGContextSetFillColorWithColor(c, g->fill);
    if (g->stroke) CGContextSetStrokeColorWithColor(c, g->stroke);
    if (g->font) CGContextSetFont(c, g->font);
    CGContextSetFontSize(c, g->fsize);
    CGContextSetStyle(c, g->style);
}
CGFloat CGGStateGetAlpha(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->alpha : 1; }
CGAffineTransform CGGStateGetCTM(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->ctm : CGAffineTransformIdentity; }
void *CGGStateGetFillColor(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->fill : 0; }
void *CGGStateGetStrokeColor(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->stroke : 0; }
void *CGGStateGetFont(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->font : 0; }
CGFloat CGGStateGetFontSize(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->fsize : 0; }
void *CGGStateGetStyle(void *gs) { cggstate_t *g = as_gs(gs); return g ? g->style : 0; }
void CGGStateRelease(void *gs) { if (as_gs(gs)) objc_release((id)gs); }

/* ---------------------------------------------------------------- CGContextDelegate: sem desenho por delegado */
typedef struct { cx_class_t *isa; u64 cfinfo; void *info; void *cb[64]; } cgdelegate_t;
static cx_class_t DG_c, DG_m;
static int dg_ready;
static cgdelegate_t *as_dg(const void *p) { const cgdelegate_t *d = p; return d && d->isa == &DG_c ? (cgdelegate_t *)d : 0; }
void *CGContextDelegateCreate(void *info) {
    if (!dg_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&DG_c, &DG_m, "CGContextDelegate", ns, (u32)(sizeof(cgdelegate_t) - sizeof(void *)));
        dg_ready = 1;
    }
    cgdelegate_t *d = (cgdelegate_t *)cx_alloc_instance(&DG_c);
    if (d) d->info = info;
    return d;
}
void *CGContextDelegateGetInfo(void *dg) { cgdelegate_t *d = as_dg(dg); return d ? d->info : 0; }
void CGContextDelegateSetCallback(void *dg, int type, void *cb) { cgdelegate_t *d = as_dg(dg); if (d && type >= 0 && type < 64) d->cb[type] = cb; }
/* um contexto que repassa cada operação ao delegado não existe no mOS: quem chama cai no seu caminho sem delegado */
void *CGContextCreateWithDelegate(void *dg, int type, void *renderingState, void *gstate) { (void)dg; (void)type; (void)renderingState; (void)gstate; return 0; }

/* ---------------------------------------------------------------- CGPath: cantos contínuos e desiguais */
/* canto contínuo (curvatura sem salto, como o "squircle" do macOS): 3 cúbicas por canto, que começam a 1,5287 raios do
 * vértice. (X, Y) são frações do raio a partir do vértice, ao longo da aresta que chega e da que sai. */
static const double cont_k[10][2] = {
    {1.08849323, 0.0}, {0.86840689, 0.0}, {0.66993427, 0.06549600},
    {0.37282401, 0.16359108}, {0.16359022, 0.37282499}, {0.06549569, 0.66993493},
    {0.02307572, 0.86840701}, {0.0, 1.08849299}, {0.0, 1.52866483}, {1.52866483, 0.0}};
/* vértice v, direção da aresta de chegada (−a para trás) e da de saída (b) */
static void cont_corner(void *p, const CGAffineTransform *m, CGPoint v, CGPoint a, CGPoint b, double rx, double ry) {
    CGPoint q[9];
    for (int i = 0; i < 9; i++) {
        double X = cont_k[i][0], Y = cont_k[i][1];
        q[i].x = v.x - a.x * X * rx + b.x * Y * rx;
        q[i].y = v.y - a.y * X * ry + b.y * Y * ry;
    }
    for (int i = 0; i < 9; i += 3) CGPathAddCurveToPoint(p, m, q[i].x, q[i].y, q[i + 1].x, q[i + 1].y, q[i + 2].x, q[i + 2].y);
}
void CGPathAddContinuousRoundedRect(void *path, const CGAffineTransform *m, CGRect r, CGFloat cw, CGFloat ch) {
    r = CGRectStandardize(r);
    double w = r.size.width, h = r.size.height, lim = 1.52866483;
    double rx = cw < w / 2 / lim ? cw : w / 2 / lim, ry = ch < h / 2 / lim ? ch : h / 2 / lim;
    if (rx <= 0 || ry <= 0) { CGPathAddRect(path, m, r); return; }
    double x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + w, y1 = y0 + h;
    CGPoint px = {1, 0}, nx = {-1, 0}, py = {0, 1}, ny = {0, -1};
    CGPathMoveToPoint(path, m, x0 + lim * rx, y0);
    CGPathAddLineToPoint(path, m, x1 - lim * rx, y0);
    cont_corner(path, m, (CGPoint){x1, y0}, px, py, rx, ry);
    CGPathAddLineToPoint(path, m, x1, y1 - lim * ry);
    cont_corner(path, m, (CGPoint){x1, y1}, py, nx, rx, ry);
    CGPathAddLineToPoint(path, m, x0 + lim * rx, y1);
    cont_corner(path, m, (CGPoint){x0, y1}, nx, ny, rx, ry);
    CGPathAddLineToPoint(path, m, x0, y0 + lim * ry);
    cont_corner(path, m, (CGPoint){x0, y0}, ny, px, rx, ry);
    CGPathCloseSubpath(path);
}
/* cantos elípticos de raios diferentes; radii = {superior esquerdo, superior direito, inferior direito, inferior
 * esquerdo}, com "superior" em minY (a ordem do WebKit). Raios que somam mais que o lado são reduzidos na mesma
 * proporção, como no CSS. */
void CGPathAddUnevenCornersRoundedRect(void *path, const CGAffineTransform *m, CGRect r, const CGSize *radii) {
    r = CGRectStandardize(r);
    if (!radii) { CGPathAddRect(path, m, r); return; }
    double w = r.size.width, h = r.size.height, f = 1;
    CGSize c[4];
    for (int i = 0; i < 4; i++) {
        c[i].width = radii[i].width > 0 ? radii[i].width : 0;
        c[i].height = radii[i].height > 0 ? radii[i].height : 0;
    }
    double s;
    if ((s = c[0].width + c[1].width) > w && s > 0) f = f < w / s ? f : w / s;
    if ((s = c[3].width + c[2].width) > w && s > 0) f = f < w / s ? f : w / s;
    if ((s = c[0].height + c[3].height) > h && s > 0) f = f < h / s ? f : h / s;
    if ((s = c[1].height + c[2].height) > h && s > 0) f = f < h / s ? f : h / s;
    for (int i = 0; i < 4; i++) { c[i].width *= f; c[i].height *= f; }
    const double k = 0.5522847498307936;
    double x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + w, y1 = y0 + h;
    CGPathMoveToPoint(path, m, x0 + c[0].width, y0);
    CGPathAddLineToPoint(path, m, x1 - c[1].width, y0);
    if (c[1].width > 0 && c[1].height > 0)
        CGPathAddCurveToPoint(path, m, x1 - c[1].width * (1 - k), y0, x1, y0 + c[1].height * (1 - k), x1, y0 + c[1].height);
    CGPathAddLineToPoint(path, m, x1, y1 - c[2].height);
    if (c[2].width > 0 && c[2].height > 0)
        CGPathAddCurveToPoint(path, m, x1, y1 - c[2].height * (1 - k), x1 - c[2].width * (1 - k), y1, x1 - c[2].width, y1);
    CGPathAddLineToPoint(path, m, x0 + c[3].width, y1);
    if (c[3].width > 0 && c[3].height > 0)
        CGPathAddCurveToPoint(path, m, x0 + c[3].width * (1 - k), y1, x0, y1 - c[3].height * (1 - k), x0, y1 - c[3].height);
    CGPathAddLineToPoint(path, m, x0, y0 + c[0].height);
    if (c[0].width > 0 && c[0].height > 0)
        CGPathAddCurveToPoint(path, m, x0, y0 + c[0].height * (1 - k), x0 + c[0].width * (1 - k), y0, x0 + c[0].width, y0);
    CGPathCloseSubpath(path);
}

/* ---------------------------------------------------------------- gradiente, padrão, imagem */
void *CGGradientCreateWithColorComponentsAndOptions(const void *space, const double *comps, const double *locations, size_t n, void *options) {
    (void)options;                       /* opções de interpolação: o mOS interpola sempre no espaço do gradiente */
    return CGGradientCreateWithColorComponents(space, comps, locations, n);
}
static void imgpat_draw(void *info, void *ctx) {
    CGRect r = {{0, 0}, {(double)CGImageGetWidth(info), (double)CGImageGetHeight(info)}};
    CGContextDrawImage(ctx, r, info);
}
static void imgpat_release(void *info) { if (info) objc_release((id)info); }
/* padrão que ladrilha a imagem no tamanho dela, com a transformação dada */
void *CGPatternCreateWithImage2(void *image, CGAffineTransform m, int tiling) {
    if (!as_kind(image, CGK_IM)) return 0;
    static const cgpattern_cb cb = {0, imgpat_draw, imgpat_release};
    double w = (double)CGImageGetWidth(image), h = (double)CGImageGetHeight(image);
    CGRect b = {{0, 0}, {w, h}};
    void *p = CGPatternCreate(objc_retain((id)image), b, m, w, h, tiling, true, &cb);
    if (!p) objc_release((id)image);
    return p;
}
u32 CGImageGetCachingFlags(void *img) { cgobj_t *o = as_kind(img, CGK_IM); return o ? o->cachef : 0; }
void CGImageSetCachingFlags(void *img, u32 flags) { cgobj_t *o = as_kind(img, CGK_IM); if (o) o->cachef = flags; }

/* ---------------------------------------------------------------- CGImage: orientação e propriedades (SPI)
 * Comportamento conferido contra o CoreGraphics do macOS 27 (chamadas no host, caixa-preta):
 *  - toda imagem nasce com orientação 1; CGImageCreateCopyWithOrientation devolve a mesma imagem retida quando a
 *    orientação não muda, NULL fora de 1..8, e uma cópia com a orientação nova nos outros casos;
 *  - CGImageCreateCopy leva as propriedades e volta a orientação a 1;
 *  - CGImageSetProperty com a chave "com.apple.ImageIO.orientation" e um CFNumber 1..8 muda a orientação (e não guarda
 *    o par); qualquer outra chave guarda o valor retido, kCFNull incluído (não apaga);
 *  - CGImageGetTransformForOrientationAndSize: a matriz que leva a imagem orientada para a posição de pé (tabela EXIF),
 *    identidade com orientação inválida ou tamanho com lado zero. */
typedef struct { int n, cap; id *k, *v; } cgiprops_t;
u8 CFNumberGetValue(id n, long type, void *out);
static int iprops_key_eq(id a, const void *b) {
    if (a == (id)b) return 1;
    return cx_is_str(a) && cx_is_str((id)b) && !strcmp(cx_cstr(a), cx_cstr((id)b));
}
static void iprops_free(void *p) {
    cgiprops_t *t = p;
    if (!t) return;
    for (int i = 0; i < t->n; i++) { objc_release(t->k[i]); objc_release(t->v[i]); }
    free(t->k); free(t->v); free(t);
}
static void *iprops_copy(const void *p) {
    const cgiprops_t *t = p;
    if (!t || !t->n) return 0;
    cgiprops_t *n = calloc(1, sizeof *n);
    if (!n) return 0;
    n->k = malloc(sizeof(id) * (size_t)t->n); n->v = malloc(sizeof(id) * (size_t)t->n);
    if (!n->k || !n->v) { free(n->k); free(n->v); free(n); return 0; }
    n->cap = n->n = t->n;
    for (int i = 0; i < t->n; i++) { n->k[i] = objc_retain(t->k[i]); n->v[i] = objc_retain(t->v[i]); }
    return n;
}
static id iprops_get(const cgobj_t *o, const void *key) {
    const cgiprops_t *t = o ? o->iprops : 0;
    if (!t || !key) return 0;
    for (int i = 0; i < t->n; i++) if (iprops_key_eq(t->k[i], key)) return t->v[i];
    return 0;
}
int CGImageGetOrientation(void *img) { cgobj_t *o = as_kind(img, CGK_IM); return o && o->orient ? o->orient : 1; }
void *CGImageCreateCopyWithOrientation(void *img, int orient) {
    if (!as_kind(img, CGK_IM)) return 0;
    if (orient == CGImageGetOrientation(img)) return objc_retain((id)img);
    if (orient < 1 || orient > 8) return 0;
    cgobj_t *n = CGImageCreateCopy(img);
    if (n) n->orient = (u8)orient;
    return n;
}
/* tamanho de pé: orientações 5..8 trocam largura e altura */
CGSize CGImageGetSizeAfterOrientation(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    CGSize s = {0, 0};
    if (!o) return s;
    int r = CGImageGetOrientation(img) > 4;
    s.width = r ? o->h : o->w;
    s.height = r ? o->w : o->h;
    return s;
}
CGAffineTransform CGImageGetTransformForOrientationAndSize(int orient, CGSize sz) {
    double w = sz.width, h = sz.height;
    CGAffineTransform t = {1, 0, 0, 1, 0, 0};
    if (orient < 1 || orient > 8 || w == 0 || h == 0) return t;
    static const double m[8][4] = {{1, 0, 0, 1}, {-1, 0, 0, 1}, {-1, 0, 0, -1}, {1, 0, 0, -1},
                                   {0, -1, -1, 0}, {0, -1, 1, 0}, {0, 1, 1, 0}, {0, 1, -1, 0}};
    /* translação: tx = c[0]*w + c[1]*h, ty = c[2]*w + c[3]*h (2 → (w,0), 3 → (w,h), 4 → (0,h), 5 → (h,w), 6 → (0,w),
     * 8 → (h,0)) */
    static const double c[8][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 1}, {0, 0, 0, 1},
                                   {0, 1, 1, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}, {0, 1, 0, 0}};
    const double *a = m[orient - 1], *k = c[orient - 1];
    t.a = a[0]; t.b = a[1]; t.c = a[2]; t.d = a[3];
    t.tx = k[0] * w + k[1] * h;
    t.ty = k[2] * w + k[3] * h;
    return t;
}
CGAffineTransform CGImageGetTransformForOrientation(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    CGAffineTransform id_ = {1, 0, 0, 1, 0, 0};
    if (!o) return id_;
    CGSize s = {(double)o->w, (double)o->h};
    return CGImageGetTransformForOrientationAndSize(CGImageGetOrientation(img), s);
}
void CGImageSetProperty(void *img, const void *key, const void *value) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o || !key || !value) return;
    if (cx_is_str((id)key) && !strcmp(cx_cstr((id)key), "com.apple.ImageIO.orientation")) {
        int v = 0;
        if (CFNumberGetValue((id)value, 9 /* kCFNumberIntType */, &v) && v >= 1 && v <= 8) o->orient = (u8)v;
        return;                                  /* valor inválido: o macOS só registra no log */
    }
    cgiprops_t *t = o->iprops;
    if (!t) { t = o->iprops = calloc(1, sizeof *t); if (!t) return; }
    for (int i = 0; i < t->n; i++)
        if (iprops_key_eq(t->k[i], key)) { id old = t->v[i]; t->v[i] = objc_retain((id)value); objc_release(old); return; }
    if (t->n == t->cap) {
        int nc = t->cap ? t->cap * 2 : 4;
        id *nk = realloc(t->k, sizeof(id) * (size_t)nc);
        if (!nk) return;
        t->k = nk;
        id *nv = realloc(t->v, sizeof(id) * (size_t)nc);
        if (!nv) return;
        t->v = nv; t->cap = nc;
    }
    t->k[t->n] = objc_retain((id)key); t->v[t->n] = objc_retain((id)value); t->n++;
}
const void *CGImageGetProperty(void *img, const void *key) { return iprops_get(as_kind(img, CGK_IM), key); }
/* o macOS lê aqui outro depósito do CGImage (não identificado; sem ele a chamada cai); no mOS é o mesmo do
 * CGImageSetProperty, com o valor retido para o chamador */
const void *CGImageCopyProperty(void *img, const void *key) {
    id v = iprops_get(as_kind(img, CGK_IM), key);
    return v ? objc_retain(v) : 0;
}
/* depuração: grava a imagem como PNG no caminho dado (pelo ImageIO) */
bool CGImageWriteToFile(void *img, const char *path) {
    if (!as_kind(img, CGK_IM) || !path || !path[0]) return false;
    void *url = CFURLCreateFromFileSystemRepresentation(0, (const u8 *)path, (long)strlen(path), 0);
    void *uti = CFStringCreateWithCString(0, "public.png", 0x08000100);
    void *d = url && uti ? CGImageDestinationCreateWithURL(url, uti, 1, 0) : 0;
    bool ok = false;
    if (d) { CGImageDestinationAddImage(d, img, 0); ok = CGImageDestinationFinalize(d); CFRelease(d); }
    if (uti) CFRelease(uti);
    if (url) CFRelease(url);
    return ok;
}

/* ---------------------------------------------------------------- CGColorSpace/CGColorTransform */
/* descrição do perfil ICC ('desc'), ou o nome do espaço quando ele não tem perfil */
void *CGColorSpaceCopyICCProfileDescription(void *space) {
    cgspace_t *s = space;
    if (!s) return 0;
    const cs_prof *p = space_prof(s);
    if (!p && s->prof && s->prof != (void *)1) p = (const cs_prof *)s->prof;   /* sRGB: o perfil existe, só não converte */
    if (p && p->desc[0]) return CFStringCreateWithCString(0, p->desc, 0x08000100);
    const char *n = s->name ? cfstr_c(s->name) : 0;
    return n ? CFStringCreateWithCString(0, n, 0x08000100) : 0;
}
typedef struct { cx_class_t *isa; u64 cfinfo; void *dst; } cgxform_t;
static cx_class_t CT_c, CT_m;
static int ct_ready;
static void ctx_dealloc(id self, SEL s) { (void)s; cgxform_t *x = (cgxform_t *)self; if (x->dst) objc_release((id)x->dst); cx_object_free(self); }
static cgxform_t *as_ctx(const void *p) { const cgxform_t *x = p; return x && x->isa == &CT_c ? (cgxform_t *)x : 0; }
/* transformação para o espaço de destino; a fonte vem em cada conversão */
void *CGColorTransformCreate(void *dst, void *options) {
    (void)options;
    if (!dst) return 0;
    if (!ct_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&CT_c, &CT_m, "CGColorTransform", ns, (u32)(sizeof(cgxform_t) - sizeof(void *)));
        cx_add_method(&CT_c, "dealloc", (void *)ctx_dealloc);
        ct_ready = 1;
    }
    cgxform_t *x = (cgxform_t *)cx_alloc_instance(&CT_c);
    if (x) x->dst = objc_retain((id)dst);
    return x;
}
static const cs_prof *xf_prof(cgspace_t *s, cs_prof *tmp) {
    const cs_prof *p = space_prof(s);
    if (p) return p;
    cs_builtin(s->model == 0 ? "Gray" : s->model == 2 ? "CMYK" : "sRGB", tmp);
    return tmp;
}
/* componentes de src → componentes do destino (sem alfa), pelo XYZ D50 do motor; espaços indexados e de padrão não */
bool CGColorTransformConvertColorComponents(void *xf, void *src, int intent, const double *in, double *out) {
    (void)intent;
    cgxform_t *x = as_ctx(xf);
    cgspace_t *s = src, *d = x ? x->dst : 0;
    if (!x || !s || !d || !in || !out || s->model == 5 || s->model == 6 || d->model == 5 || d->model == 6) return false;
    cs_prof ts, td;
    memset(&ts, 0, sizeof ts); memset(&td, 0, sizeof td);
    const cs_prof *ps = xf_prof(s, &ts), *pd = xf_prof(d, &td);
    double xyz[3], o[8] = {0};
    cs_to_xyz(ps, in, xyz);
    cs_from_xyz(pd, xyz, o);
    for (u32 i = 0; i < d->ncomp && i < 8; i++) out[i] = o[i];
    if (ps == &ts) cs_free(&ts);
    if (pd == &td) cs_free(&td);
    return true;
}

/* ---------------------------------------------------------------- CGIOSurfaceContext: bitmap sobre a memória do IOSurface */
void *CGIOSurfaceContextCreate(void *surface, size_t w, size_t h, size_t bpc, size_t bpp, void *space, u32 info) {
    (void)bpp;
    u8 *base = surface ? IOSurfaceGetBaseAddress(surface) : 0;
    if (!base) return 0;
    if (w > IOSurfaceGetWidth(surface) || h > IOSurfaceGetHeight(surface)) return 0;
    return CGBitmapContextCreate(base, w, h, bpc, (size_t)IOSurfaceGetBytesPerRow(surface), space, info);
}
void *CGIOSurfaceContextCreateImage(void *c) { return CGBitmapContextCreateImage(c); }
void *CGIOSurfaceContextCreateImageReference(void *c) { return CGBitmapContextCreateImage(c); }   /* cópia, não referência */
u32 CGIOSurfaceContextGetBitmapInfo(void *c) { return CGBitmapContextGetBitmapInfo(c); }
void *CGIOSurfaceContextGetColorSpace(void *c) { return CGContextGetColorSpace(c); }
void CGIOSurfaceContextSetDisplayMask(void *c, u32 mask) { (void)c; (void)mask; }   /* uma tela só */

/* ---------------------------------------------------------------- PDF, provedor de dados, PostScript */
/* PDF marcado: o catálogo tem /MarkInfo << /Marked true >> */
bool CGPDFDocumentIsTaggedPDF(void *doc) {
    pdf_obj *cat = CGPDFDocumentGetCatalog(doc), *mi = 0;
    u8 marked = 0;
    return cat && CGPDFDictionaryGetDictionary(cat, "MarkInfo", &mi) && CGPDFDictionaryGetBoolean(mi, "Marked", &marked) && marked;
}
static int cg_pdf_lockdown;
void CGEnterLockdownModeForPDF(void) { cg_pdf_lockdown = 1; }      /* o leitor de PDF do mOS não roda JavaScript */
void CGDataProviderSetProperty(void *p, const void *key, const void *value) { (void)p; (void)key; (void)value; }
void *CGDataProviderCreateMultiRangeDirectAccess(void *info, size_t size, const void *callbacks) { (void)info; (void)size; (void)callbacks; return 0; }
const size_t kCGDataProviderIndeterminateSize = (size_t)-1;


/* ================================================================ CGPSConverter
 * O mOS não tem interpretador PostScript: CGPSConverterCreate devolve NULL (corpus2.c), então nunca há conversão
 * em andamento para interromper. */
u64 CGPSConverterGetTypeID(void) { return 0x2BC; }
bool CGPSConverterIsConverting(void *conv) { (void)conv; return false; }
bool CGPSConverterAbort(void *conv) { (void)conv; return false; }
