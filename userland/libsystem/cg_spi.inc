/* CoreGraphics: os getters do estado gráfico, HDR (content headroom, tone mapping) e o que falta de CGColorSpace e
 * CGDataProvider. Incluído no fim do coregraphics.c (usa cgobj_t, cg_bmx_t, cgspace_t, cggrad_t e cgshade_t).
 *
 * Getters do CGContext: leem o que os setters guardaram no contexto de bitmap (e no do PDF, que é um bitmap com
 * gravador). O contexto de janela do AppKit (appkit.c) guarda o estado dele à parte e não é visível aqui: para ele os
 * getters devolvem o padrão de um contexto novo (alfa 1, linha 1, junção miter, limite 10, achatamento 1...).
 *
 * HDR: o mOS guarda imagens e desenha em ARGB de 8 bits por canal, então nada passa de 1.0 na tela. O headroom e o
 * nível médio de luz são metadados: ficam guardados na imagem/no gradiente/no shading e voltam nos getters, como no
 * macOS; o desenho é o mesmo de uma imagem SDR (o tone mapping de um conteúdo já cortado em 1.0 é a identidade). */

void CGContextSaveGState(void *c);
void CGContextRestoreGState(void *c);
void *CGPDFDocumentGetPage(void *d, size_t n);
CGAffineTransform CGPDFPageGetDrawingTransform(void *page, int box, CGRect rect, int rotate, bool preserveAspect);
void CGContextDrawPDFPage(void *ctx, void *page);

/* ---------------------------------------------------------------- CGContext: estado gráfico */
CGFloat CGContextGetAlpha(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->galpha : 1; }
CGFloat CGContextGetLineWidth(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->lw : 1; }
i32 CGContextGetLineCap(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->cap : 0; }
i32 CGContextGetLineJoin(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->join : 0; }
CGFloat CGContextGetMiterLimit(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->miter : 10; }
/* achatamento 0 = nunca definido: o padrão do CoreGraphics é 1 */
CGFloat CGContextGetFlatness(void *c) { cgobj_t *o = bm(c); return o && o->gx && o->gx->flat > 0 ? o->gx->flat : 1; }
i32 CGContextGetBlendMode(void *c) { cgobj_t *o = bm(c); return o ? o->blend : 0; }
void *CGContextGetFont(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->font : 0; }
CGFloat CGContextGetFontSize(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->fsize : 0; }
CGFloat CGContextGetCharacterSpacing(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->charsp : 0; }
i32 CGContextGetTextDrawingMode(void *c) { cgobj_t *o = bm(c); return o && o->gx ? o->gx->tmode : 0; }
size_t CGContextGetLineDashCount(void *c) { cgobj_t *o = bm(c); return o && o->gx ? (size_t)o->gx->ndash : 0; }
/* o mOS guarda uma chave só para SetShouldAntialias e SetAllowsAntialiasing (cx_bm_set_aa e o SetAllows do
 * coregraphics_bm.inc gravam o mesmo campo); os dois getters leem essa chave */
bool CGContextGetShouldAntialias(void *c) { cgobj_t *o = bm(c); return !o || !o->gx || o->gx->aa; }
bool CGContextGetAllowsAntialiasing(void *c) { cgobj_t *o = bm(c); return !o || !o->gx || o->gx->aa; }

/* "Get" não transfere posse: o sRGB e o preto padrão ficam guardados aqui, uma referência só */
static void *srgb_kept(void) {
    static void *s;
    if (!s) s = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    return s;
}
static void *argb_color(u32 v) { return cx_color(((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, (v >> 24) / 255.0); }
static void *black_kept(void) {
    static void *k;
    if (!k) k = objc_retain((id)argb_color(0xFF000000u));
    return k;
}
/* espaço de cor: o do preenchimento/traço se foi definido, senão o do dispositivo (sRGB no mOS) */
void *CGContextGetFillColorSpace(void *c) {
    cgobj_t *o = bm(c);
    if (o && o->gx && o->gx->fill_space) return o->gx->fill_space;
    return srgb_kept();
}
void *CGContextGetStrokeColorSpace(void *c) {
    cgobj_t *o = bm(c);
    if (o && o->gx && o->gx->stroke_space) return o->gx->stroke_space;
    return srgb_kept();
}
/* a cor fica em cache no contexto (liberada no bmx_free) e é refeita quando o ARGB muda */
void *CGContextGetFillColorAsColor(void *c) {
    cgobj_t *o = bm(c);
    cg_bmx_t *g = bmx(o);
    if (!g) return black_kept();
    if (!g->fillc || g->fillc_argb != o->fill) {
        if (g->fillc) objc_release((id)g->fillc);
        g->fillc = objc_retain((id)argb_color(o->fill));
        g->fillc_argb = o->fill;
    }
    return g->fillc;
}
void *CGContextGetStrokeColorAsColor(void *c) {
    cg_bmx_t *g = bmx(bm(c));
    if (!g) return black_kept();
    if (!g->strokec || g->strokec_argb != g->stroke) {
        if (g->strokec) objc_release((id)g->strokec);
        g->strokec = objc_retain((id)argb_color(g->stroke));
        g->strokec_argb = g->stroke;
    }
    return g->strokec;
}
void *CGContextCopyDeviceColorSpace(void *c) {
    cgobj_t *o = bm(c);
    if (o && o->space) return CGColorSpaceRetain(o->space);
    return CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
}

/* recorte no espaço do dispositivo (os pixels do bitmap; é o espaço em que a CTM do mOS desemboca) */
CGRect CGContextGetDeviceClipBoundingBox(void *c) {
    cgobj_t *o = bm(c);
    CGRect r = {{0, 0}, {0, 0}};
    if (!o) return r;
    if (o->cr <= o->cl || o->cbt <= o->ct) { r.origin.x = r.origin.y = INF; return r; }   /* CGRectNull */
    r.origin.x = o->cl; r.origin.y = o->ct; r.size.width = o->cr - o->cl; r.size.height = o->cbt - o->ct;
    return r;
}
bool CGContextIsEmptyClipBoundingBox(void *c) {
    cgobj_t *o = bm(c);
    return o && (o->cr <= o->cl || o->cbt <= o->ct);
}
/* volta a CTM do bitmap à do momento da criação (origem embaixo à esquerda, y para cima) */
void CGContextResetCTM(void *c) {
    cgobj_t *o = bm(c);
    if (!o) return;
    o->ca = 1; o->cb = 0; o->cc = 0; o->cd = -1; o->cu = 0; o->cv = (double)o->h;
}
/* o gravador de PDF acumula o estado e emite só quando algo é desenhado: sincronizar é emitir o pendente */
void CGContextSynchronizeAttributes(void *c) { cgobj_t *o = bm(c); if (o && o->pdf) pw_flush(o); }

/* ---------------------------------------------------------------- CGContext: HDR e tone mapping */
float CGContextGetEDRTargetHeadroom(void *c) { cgobj_t *o = bm(c); return o && o->hdr[0] >= 1 ? (float)o->hdr[0] : 1.0f; }
typedef struct { u32 method; id options; } cg_tmap_info;     /* CGContentToneMappingInfo */
cg_tmap_info CGContextGetContentToneMappingInfo(void *c) {
    cgobj_t *o = bm(c);
    cg_tmap_info r = {0, 0};
    if (o) { r.method = (u32)o->tmap; r.options = o->tmopts; }
    return r;
}
void CGContextSetContentToneMappingInfo(void *c, cg_tmap_info info) {
    cgobj_t *o = bm(c);
    if (!o) return;
    if (info.options) objc_retain(info.options);
    if (o->tmopts) objc_release(o->tmopts);
    o->tmap = (int)info.method;
    o->tmopts = info.options;
}
/* conteúdo de 8 bits: o tone mapping é a identidade, desenha como CGContextDrawImage. false só sem contexto/imagem
 * (o que o macOS também recusa) */
bool CGContextDrawImageApplyingToneMapping(void *c, CGRect r, void *image, u32 method, id options) {
    (void)method; (void)options;
    if (!bm(c) || !as_kind(image, CGK_IM)) return false;
    CGContextDrawImage(c, r, image);
    return true;
}

/* desenho de PDF antigo (pré-10.3): a página (1 = primeira) na caixa de mídia, encaixada no retângulo */
void CGContextDrawPDFDocument(void *c, CGRect rect, void *doc, int page) {
    void *pg = doc && page >= 1 ? CGPDFDocumentGetPage(doc, (size_t)page) : 0;
    if (!pg) return;
    CGContextSaveGState(c);
    CGContextConcatCTM(c, CGPDFPageGetDrawingTransform(pg, 0, rect, 0, true));   /* kCGPDFMediaBox */
    CGContextDrawPDFPage(c, pg);
    CGContextRestoreGState(c);
}

/* ---------------------------------------------------------------- CGImage: alfa e HDR */
bool CGImageHasAlpha(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o) return false;
    if (o->ismask) return true;
    u32 ai = o->info & 31;
    return ai != 0 && ai != 5 && ai != 6;                    /* None, NoneSkipLast, NoneSkipFirst */
}
static bool space_is_hdr(const void *s) {
    const cgspace_t *cs = s;
    return cs && (cs->extended || strstr(cfstr_c(cs->name), "PQ") || strstr(cfstr_c(cs->name), "HLG"));
}
/* 0 = desconhecido; o macOS só aceita 0 ou >= 1 */
float CGImageGetContentHeadroom(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o) return 0;
    if (o->hdr[0] >= 1) return (float)o->hdr[0];
    return space_is_hdr(o->space) ? 0.0f : 1.0f;             /* SDR: o branco de referência é o máximo */
}
static void *image_with_hdr(void *n, float headroom, float avll) {
    cgobj_t *o = as_kind(n, CGK_IM);
    if (!o) return n;
    if (headroom >= 1) o->hdr[0] = headroom;
    if (avll > 0) o->hdr[1] = avll;
    return n;
}
void *CGImageCreateWithContentHeadroom(float headroom, size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr,
                                       void *space, u32 info, void *provider, const double *decode, bool interp, int intent) {
    if (headroom != 0 && headroom < 1) return 0;
    void *img = CGImageCreate(w, h, bpc, bpp, bpr, space, info, provider, decode, interp, intent);
    return image_with_hdr(img, headroom, 0);
}
void *CGImageCreateCopyWithContentHeadroom(float headroom, void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o || (headroom != 0 && headroom < 1)) return 0;
    void *n = CGImageCreateCopy(img);
    cgobj_t *k = as_kind(n, CGK_IM);
    if (k) { k->hdr[0] = headroom; k->hdr[1] = o->hdr[1]; }
    return n;
}
/* calculado dos pixels: com 8 bits por canal o maior valor é 1.0 (ou menos), então o headroom é 1 */
float CGImageCalculateContentHeadroom(void *img) { return as_kind(img, CGK_IM) ? 1.0f : 0.0f; }
float CGImageGetContentAverageLightLevel(void *img) { cgobj_t *o = as_kind(img, CGK_IM); return o ? (float)o->hdr[1] : 0; }
/* nível médio de luz relativo ao branco de referência: média da luminância Rec. 709 dos pixels, sem o alfa
 * (o pixel é ARGB em memória; pré-multiplicado se cb_size marcar) */
float CGImageCalculateContentAverageLightLevel(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o || !o->data || !o->w || !o->h) return 0;
    double sum = 0;
    u64 n = 0;
    for (u32 y = 0; y < o->h; y++) {
        const u32 *row = (const u32 *)(o->data + (size_t)y * o->bpr);
        for (u32 x = 0; x < o->w; x++) {
            u32 p = row[x], a = p >> 24;
            if (!a && !o->ismask) continue;
            double r = ((p >> 16) & 255) / 255.0, g = ((p >> 8) & 255) / 255.0, b = (p & 255) / 255.0;
            if (o->cb_size && a) { r = r * 255 / a; g = g * 255 / a; b = b * 255 / a; }
            sum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
            n++;
        }
    }
    return n ? (float)(sum / (double)n) : 0;
}
void *CGImageCreateCopyWithContentAverageLightLevel(void *img, float avll) {
    cgobj_t *o = as_kind(img, CGK_IM);
    if (!o || avll < 0) return 0;
    void *n = CGImageCreateCopy(img);
    cgobj_t *k = as_kind(n, CGK_IM);
    if (k) { k->hdr[0] = o->hdr[0]; k->hdr[1] = avll; }
    return n;
}
void *CGImageCreateCopyWithCalculatedHDRStats(void *img) {
    if (!as_kind(img, CGK_IM)) return 0;
    return image_with_hdr(CGImageCreateCopy(img), CGImageCalculateContentHeadroom(img), CGImageCalculateContentAverageLightLevel(img));
}
/* precisa de tone mapping quando o conteúdo passa do que o destino mostra; o destino do mOS é SDR (headroom 1) */
bool CGImageShouldToneMap(void *img) {
    cgobj_t *o = as_kind(img, CGK_IM);
    return o && (o->hdr[0] > 1 || (o->hdr[0] == 0 && space_is_hdr(o->space)));
}

/* ---------------------------------------------------------------- CGGradient e CGShading com headroom */
void *CGGradientCreateWithContentHeadroom(float headroom, const void *space, const double *comps, const double *locations, size_t n) {
    if (headroom != 0 && headroom < 1) return 0;
    cggrad_t *g = CGGradientCreateWithColorComponents(space, comps, locations, n);
    if (g) g->headroom = headroom;
    return g;
}
float CGGradientGetContentHeadroom(const void *g) {
    const cggrad_t *k = g;
    return !k ? 0 : k->headroom >= 1 ? k->headroom : 1.0f;
}
void *CGShadingCreateAxialWithContentHeadroom(float headroom, void *space, CGPoint start, CGPoint end, void *fn, bool e0, bool e1) {
    if (headroom != 0 && headroom < 1) return 0;
    cgshade_t *h = CGShadingCreateAxial(space, start, end, fn, e0, e1);
    if (h) h->headroom = headroom;
    return h;
}
void *CGShadingCreateRadialWithContentHeadroom(float headroom, void *space, CGPoint start, double r0, CGPoint end, double r1,
                                               void *fn, bool e0, bool e1) {
    if (headroom != 0 && headroom < 1) return 0;
    cgshade_t *h = CGShadingCreateRadial(space, start, r0, end, r1, fn, e0, e1);
    if (h) h->headroom = headroom;
    return h;
}
float CGShadingGetContentHeadroom(const void *s) {
    const cgshade_t *h = s;
    return !h ? 0 : h->headroom >= 1 ? h->headroom : 1.0f;
}

/* gradiente cônico como CGShading (SPI): o ângulo em volta do centro, a partir de 'angle' (radianos), percorre o
 * domínio da função de 0 a 1, como o CGContextDrawConicGradient. Desenhado por CGContextDrawShading (radial = 2). */
void *CGShadingCreateConic(void *space, CGPoint center, double angle, void *fn) {
    return shade_new(2, space, center, angle, center, 0, fn, 0, 0);
}

/* ---------------------------------------------------------------- CGStyle (SPI que o WebKit usa) */
/* tipos e estruturas de CoreGraphicsSPI.h (WebKit). CGContextSetStyle aplica a sombra pelo mesmo caminho de
 * CGContextSetShadowWithColor; anel de foco, desfoque gaussiano e matriz de cor ficam guardados no estilo, mas o
 * rasterizador do mOS não tem esses efeitos e o desenho sai sem eles. */
enum { kCGStyleUnknown = 0, kCGStyleShadow = 1, kCGStyleFocusRing = 2, kCGStyleGaussianBlur = 3, kCGStyleColorMatrix = 4 };
typedef struct { u32 version; CGFloat azimuth, altitude, height, radius, saturation; } cg_shadow_style_t;
typedef struct { u32 version; i32 ordering; CGFloat alpha, radius, threshold; CGRect bounds; i32 accumulate; CGFloat tint, attenuation; } cg_focus_style_t;
typedef struct { u32 version; CGFloat radius; } cg_blur_style_t;
typedef struct { u32 version; CGFloat matrix[20]; } cg_matrix_style_t;
typedef struct {
    cx_class_t *isa; u64 cfinfo;
    i32 type;
    void *color;                     /* CGColor retido (sombra e anel de foco) */
    CGSize off;                      /* deslocamento da sombra no espaço do usuário */
    union { cg_shadow_style_t shadow; cg_focus_style_t focus; cg_blur_style_t blur; cg_matrix_style_t matrix; } d;
} cgstyle_t;
static cx_class_t *style_cls;
void *CGColorRetain(void *c);
void CGColorRelease(void *c);
static void style_dealloc(id self, SEL s) {
    (void)s;
    cgstyle_t *st = (cgstyle_t *)self;
    if (st->color) CGColorRelease(st->color);
    cx_object_free(self);
}
static cgstyle_t *style_new(i32 type, void *color) {
    if (!style_cls) style_cls = mkcls("CGStyle", sizeof(cgstyle_t), style_dealloc);
    cgstyle_t *st = (cgstyle_t *)class_createInstance(style_cls, 0);
    if (!st) return 0;
    st->type = type;
    st->color = color ? CGColorRetain(color) : 0;
    return st;
}
static cgstyle_t *style_of(const void *p) {
    return p && style_cls && *(cx_class_t *const *)p == style_cls ? (cgstyle_t *)p : 0;     /* CGStyle não tem subclasse */
}
/* azimute (graus, a partir do eixo x), altura (distância) e raio: a sombra antiga do CGStyleCreateShadow */
void *CGStyleCreateShadow(const void *style) {
    const cg_shadow_style_t *in = style;
    if (!in) return 0;
    cgstyle_t *st = style_new(kCGStyleShadow, 0);
    if (!st) return 0;
    st->d.shadow = *in;
    double a = in->azimuth * 3.141592653589793 / 180.0;
    st->off.width = in->height * cos(a);
    st->off.height = in->height * sin(a);
    return st;
}
void *CGStyleCreateShadow2(CGSize offset, CGFloat radius, void *color) {
    cgstyle_t *st = style_new(kCGStyleShadow, color);
    if (!st) return 0;
    st->off = offset;
    st->d.shadow.azimuth = atan2(offset.height, offset.width) * 180.0 / 3.141592653589793;
    st->d.shadow.height = sqrt(offset.width * offset.width + offset.height * offset.height);
    st->d.shadow.radius = radius;
    return st;
}
void *CGStyleCreateFocusRingWithColor(const void *style, void *color) {
    if (!style) return 0;
    cgstyle_t *st = style_new(kCGStyleFocusRing, color);
    if (st) memcpy(&st->d.focus, style, sizeof st->d.focus);
    return st;
}
void *CGStyleCreateFocusRing(const void *style) { return CGStyleCreateFocusRingWithColor(style, 0); }
void *CGStyleCreateGaussianBlur(const void *style) {
    if (!style) return 0;
    cgstyle_t *st = style_new(kCGStyleGaussianBlur, 0);
    if (st) memcpy(&st->d.blur, style, sizeof st->d.blur);
    return st;
}
void *CGStyleCreateColorMatrix(const void *style) {
    if (!style) return 0;
    cgstyle_t *st = style_new(kCGStyleColorMatrix, 0);
    if (st) memcpy(&st->d.matrix, style, sizeof st->d.matrix);
    return st;
}
i32 CGStyleGetType(const void *style) { cgstyle_t *st = style_of(style); return st ? st->type : kCGStyleUnknown; }
const void *CGStyleGetData(const void *style) { cgstyle_t *st = style_of(style); return st ? (const void *)&st->d : 0; }
void *CGStyleGetColor(const void *style) { cgstyle_t *st = style_of(style); return st ? st->color : 0; }
void *CGStyleRetain(void *style) { return style ? (void *)objc_retain((id)style) : 0; }
void CGStyleRelease(void *style) { if (style) objc_release((id)style); }
u64 CGStyleGetTypeID(void) { return 0x2AE; }
/* NULL tira a sombra; um estilo de sombra vira a sombra do estado gráfico (vale até o próximo RestoreGState) */
static void cg_style_keep(void *c, void *style);   /* cg_spi2.inc: guarda o estilo no contexto (CGGState) */
void CGContextSetStyle(void *c, void *style) {
    cgstyle_t *st = style_of(style);
    cg_style_keep(c, style);
    if (!style) { CGContextSetShadowWithColor(c, (CGSize){0, 0}, 0, 0); return; }
    if (!st || st->type != kCGStyleShadow) return;
    if (st->color) CGContextSetShadowWithColor(c, st->off, st->d.shadow.radius, st->color);
    else CGContextSetShadow(c, st->off, st->d.shadow.radius);
}

/* ---------------------------------------------------------------- CGColorSpace */
void *CGColorSpaceCopyBaseColorSpace(const void *s) {
    const cgspace_t *cs = s;
    if (!cs) return 0;
    if (cs->model == 5 && cs->base) return CGColorSpaceRetain(cs->base);   /* indexado */
    void *b = CGColorSpaceGetBaseColorSpace(s);                           /* padrão */
    return b ? CGColorSpaceRetain(b) : 0;
}
void *CGColorSpaceCreateWithICCProfile(id data) { return CGColorSpaceCreateWithICCData(data); }
/* a tela do mOS é sRGB e o cinza é gamma 2.2 */
void *CGColorSpaceCreateDisplayRGB(void) { return CGColorSpaceCreateWithName(kCGColorSpaceSRGB); }
void *CGColorSpaceCreateDisplayGray(void) { return CGColorSpaceCreateWithName(kCGColorSpaceGenericGrayGamma2_2); }
void *CGColorSpaceCreateSystemDefaultRGB(void) { return CGColorSpaceCreateWithName(kCGColorSpaceSRGB); }
void *CGColorSpaceCreateSystemDefaultGray(void) { return CGColorSpaceCreateWithName(kCGColorSpaceGenericGrayGamma2_2); }
void *CGColorSpaceCreateSystemDefaultCMYK(void) { return CGColorSpaceCreateWithName(kCGColorSpaceGenericCMYK); }
/* iguais: o mesmo objeto, o mesmo nome, ou o mesmo modelo com o mesmo perfil ICC / os mesmos parâmetros */
bool CGColorSpaceEqualToColorSpace(const void *a, const void *b) {
    const cgspace_t *x = a, *y = b;
    if (x == y) return true;
    if (!x || !y) return false;
    if (x->name && y->name) return !strcmp(cfstr_c(x->name), cfstr_c(y->name));
    if (x->name || y->name || x->model != y->model || x->ncomp != y->ncomp || x->calib != y->calib) return false;
    if (x->nicc || y->nicc) return x->nicc == y->nicc && !memcmp(x->icc, y->icc, (size_t)x->nicc);
    if (x->model == 5)
        return x->ntable == y->ntable && CGColorSpaceEqualToColorSpace(x->base, y->base) &&
               (!x->ntable || !memcmp(x->table, y->table, (size_t)x->ntable * (x->base ? ((const cgspace_t *)x->base)->ncomp : 3)));
    return !memcmp(x->white, y->white, sizeof x->white) && !memcmp(x->black, y->black, sizeof x->black) &&
           !memcmp(x->gamma, y->gamma, sizeof x->gamma) && !memcmp(x->matrix, y->matrix, sizeof x->matrix);
}

/* ---------------------------------------------------------------- CGDataProvider */
/* o provedor do mOS é sempre direto (bytes na memória): tamanho e ponteiro são os da criação */
size_t CGDataProviderGetSize(void *p) { cgobj_t *o = as_kind(p, CGK_PR); return o ? (size_t)o->cb_size : 0; }
const void *CGDataProviderGetBytePtr(void *p) { cgobj_t *o = as_kind(p, CGK_PR); return o ? o->data : 0; }
bool CGDataProviderHasDataPtr(void *p) { cgobj_t *o = as_kind(p, CGK_PR); return o && o->data; }
size_t CGDataProviderGetBytesAtPosition(void *p, void *buf, off_t pos, size_t count) {
    cgobj_t *o = as_kind(p, CGK_PR);
    if (!o || !o->data || !buf || pos < 0 || (u64)pos >= o->cb_size) return 0;
    size_t left = (size_t)(o->cb_size - (u64)pos);
    if (count > left) count = left;
    memcpy(buf, o->data + pos, count);
    return count;
}
void *CGDataProviderCreateWithCopyOfData(const void *data, size_t size) {
    if (!data || !size) return 0;
    u8 *copy = malloc(size);
    if (!copy) return 0;
    memcpy(copy, data, size);
    void *p = CGDataProviderCreateWithData(0, copy, size, cg_free_bytes);
    if (!p) free(copy);
    return p;
}

/* API pública recente e SPI com semântica clara (CGContext, CGPattern, CGShading, CGPath, CGDataProvider...) */
#include "cg_spi2.inc"
