/* CoreGraphics: SPI de CGContext/CGGState/CGPath/CGImage/CGColorTransform/CGIOSurfaceContext que o corpus importa.
 * Incluído no fim do coregraphics.c, depois do cg_spi.inc (usa cgobj_t, cg_bmx_t, cgspace_t, space_prof).
 *
 * Feito de verdade: getters das opções de fonte, CTM base, espaço de cor do contexto, operação de composição (vira
 * blend mode), cópia/troca do estado gráfico do topo (alfa, CTM, cores, fonte, corpo), cantos contínuos e cantos
 * desiguais em CGPath, padrão de uma imagem, CGColorTransform (pelo motor do ColorSync), contexto sobre um IOSurface,
 * PDF marcado (/MarkInfo /Marked).
 * Guardado sem efeito no desenho: CGContextSetStyle, CGImageSetCachingFlags, CGDataProviderSetProperty,
 * CGEnterLockdownModeForPDF. Stubs que devolvem NULL/false: CGContextCreateWithDelegate,
 * CGDataProviderCreateMultiRangeDirectAccess, CGPSConverterAbort (o conversor PostScript não existe no mOS). */

void CGContextSetAlpha(void *c, double a);
void CGContextSetFillColorWithColor(void *c, void *color);
void CGContextSetStrokeColorWithColor(void *c, void *color);
void CGContextSetFont(void *c, void *font);
void CGContextSetFontSize(void *c, double s);
void CGContextSetBlendMode(void *c, int mode);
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
/* a base é o que CGContextResetCTM restaura: a troca de eixo do bitmap, ou a que CGContextSetBaseCTM pôs */
CGAffineTransform CGContextGetBaseCTM(void *c) {
    cgobj_t *o = bm(c);
    CGAffineTransform t = CGAffineTransformIdentity;
    if (!o) return t;
    if (o->hasbase) { t.a = o->base[0]; t.b = o->base[1]; t.c = o->base[2]; t.d = o->base[3]; t.tx = o->base[4]; t.ty = o->base[5]; return t; }
    t.d = -1; t.ty = (double)o->h;
    return t;
}
/* espaço de cor do contexto ("Get": o do bitmap, ou o sRGB guardado) */
void *CGContextGetColorSpace(void *c) {
    cgobj_t *o = bm(c);
    return o && o->space ? o->space : srgb_kept();
}
/* CGCompositeOperation (a ordem do NSCompositingOperation: Clear, Copy, SourceOver, SourceIn, SourceOut, SourceAtop,
 * DestinationOver, DestinationIn, DestinationOut, DestinationAtop, XOR, PlusDarker, Highlight, PlusLighter) → blend mode */
void CGContextSetCompositeOperation(void *c, int op) {
    static const u8 map[14] = {16, 17, 0, 18, 19, 20, 21, 22, 23, 24, 25, 26, 0, 27};
    CGContextSetBlendMode(c, op >= 0 && op < 14 ? map[op] : 0);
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
/* CGPSConverterCreate devolve NULL no mOS (sem interpretador PostScript): não há conversão a abortar */
bool CGPSConverterAbort(void *conv) { (void)conv; return false; }
bool CGPSConverterIsConverting(void *conv) { (void)conv; return false; }
u64 CGPSConverterGetTypeID(void) { return 0x2B8; }
