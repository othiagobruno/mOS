/* CoreGraphics: o que faltava da API pública recente (macOS 15/26) e as SPI do CGContext, CGPattern, CGShading,
 * CGFunction, CGGradient, CGPath, CGDataProvider e CGDataConsumer que têm semântica clara. Incluído no fim do
 * cg_spi.inc (usa cgobj_t, cg_bmx_t, cgspace_t, cgcolx_t, cgconv_t, cgpattern_t, cgshade_t, cgfunc_t, cggrad_t e
 * cgpath_t, todos do coregraphics.c e dos .inc dele).
 *
 * Cores e conversão: o mOS guarda e desenha em ARGB de 8 bits por canal (cg_spi.inc). O headroom de uma cor é um
 * metadado guardado na cor; a conversão de buffers (CGConvertColorDataWithFormat, CGColorConversionInfoConvertData)
 * passa pelo caminho do CGImage → CGBitmapContext, o mesmo do CGContextDrawImage, e aceita os formatos que esse
 * caminho aceita (cg_pixel.inc). */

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
    for (;;) {
        void *s = va_arg(args, void *);
        if (!s || c->n >= 8) break;
        c->space[c->n] = objc_retain((id)s);
        c->type[c->n] = va_arg(args, int);
        c->intent[c->n] = va_arg(args, int);
        c->n++;
    }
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

/* ================================================================ CGPSConverter
 * O mOS não tem interpretador PostScript: CGPSConverterCreate devolve NULL (corpus2.c), então nunca há conversão
 * em andamento para interromper. */
u64 CGPSConverterGetTypeID(void) { return 0x2BC; }
bool CGPSConverterIsConverting(void *conv) { (void)conv; return false; }
bool CGPSConverterAbort(void *conv) { (void)conv; return false; }

/* ---------------------------------------------------------------- CGContext: SPI de estado com semântica clara */
/* base = a CTM do momento da criação do bitmap (origem embaixo à esquerda, y para cima: a mesma do ResetCTM);
 * é também a transformação padrão do espaço do usuário para o do dispositivo */
CGAffineTransform CGContextGetBaseCTM(void *c) {
    cgobj_t *o = bm(c);
    CGAffineTransform t = {1, 0, 0, 1, 0, 0};
    if (o) { t.d = -1; t.ty = (double)o->h; }
    return t;
}
CGAffineTransform CGContextGetDefaultUserSpaceToDeviceSpaceTransform(void *c) { return CGContextGetBaseCTM(c); }
/* espaço de cor do contexto ("Get": sem referência nova) */
void *CGContextGetColorSpace(void *c) {
    cgobj_t *o = bm(c);
    return o && o->space ? o->space : srgb_kept();
}
/* operações de composição do NSCompositingOperation/CGCompositeOperation (0 Clear, 1 Copy, 2 SourceOver ...
 * 13 PlusLighter) e os modos de mistura de Porter-Duff do CGBlendMode (16 Clear ... 27 PlusLighter) */
static const i32 comp_to_blend[14] = { 16, 17, 0, 18, 19, 20, 21, 22, 23, 24, 25, 26, 0, 27 };
void CGContextSetCompositeOperation(void *c, i32 op) {
    if (op < 0 || op > 13 || op == 12) return;            /* 12 (Highlight) é o SourceOver */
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
