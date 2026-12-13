/* CoreGraphics: funções públicas do SDK que faltavam (incluído no fim do coregraphics.c, depois do cg_spi2.inc).
 * Feito: as caixas e a rotação por documento (API antiga, pela página), CGColorSpaceCreateWithColorSyncProfile,
 * CGColorConversionInfoCreateFromListWithArguments, CGPDFTagTypeGetName.
 * Sem HDR no mOS (tudo em 8 bits por canal, cortado em 1.0): CGColorCreateWithContentHeadroom cria a cor comum e
 * CGColorGetContentHeadroom devolve 1; CGColorConversionInfoCreateForToneMapping é a conversão sem tone mapping;
 * CGEXRToneMappingGammaGetDefaultOptions é um dicionário vazio.
 * Stubs (NULL/false): CGFontCreatePostScriptEncoding/Subset (o mOS não gera fontes Type 1/42) e
 * CGColorConversionInfoConvertData. */

void *CGPDFDocumentGetPage(void *d, size_t n);
CGRect CGPDFPageGetBoxRect(void *p, int box);
int CGPDFPageGetRotationAngle(void *p);
const u8 *cx_colorsync_profile_bytes(const void *prof, size_t *n);
void *CGColorCreate(const void *space, const CGFloat *comps);
void *CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);

/* caixas do documento = as da página (CGPDFBox: media 0, crop 1, bleed 2, trim 3, art 4) */
static CGRect doc_box(void *doc, int page, int box) {
    void *p = doc && page > 0 ? CGPDFDocumentGetPage(doc, (size_t)page) : 0;
    CGRect z = {{0, 0}, {0, 0}};
    return p ? CGPDFPageGetBoxRect(p, box) : z;
}
CGRect CGPDFDocumentGetMediaBox(void *doc, int page) { return doc_box(doc, page, 0); }
CGRect CGPDFDocumentGetCropBox(void *doc, int page) { return doc_box(doc, page, 1); }
CGRect CGPDFDocumentGetBleedBox(void *doc, int page) { return doc_box(doc, page, 2); }
CGRect CGPDFDocumentGetTrimBox(void *doc, int page) { return doc_box(doc, page, 3); }
CGRect CGPDFDocumentGetArtBox(void *doc, int page) { return doc_box(doc, page, 4); }
int CGPDFDocumentGetRotationAngle(void *doc, int page) {
    void *p = doc && page > 0 ? CGPDFDocumentGetPage(doc, (size_t)page) : 0;
    return p ? CGPDFPageGetRotationAngle(p) : 0;
}

/* o perfil ICC do ColorSyncProfile vira um espaço ICCBased */
void *CGColorSpaceCreateWithColorSyncProfile(const void *prof, void *options) {
    (void)options;
    size_t n = 0;
    const u8 *b = prof ? cx_colorsync_profile_bytes(prof, &n) : 0;
    if (!b || !n) return 0;
    id d = (id)CFDataCreate(0, b, (long)n);
    void *s = d ? CGColorSpaceCreateWithICCData(d) : 0;
    if (d) objc_release(d);
    return s;
}

void *CGColorCreateWithContentHeadroom(float headroom, const void *space, CGFloat r, CGFloat g, CGFloat b, CGFloat a) {
    (void)headroom;
    const CGFloat c[4] = {r, g, b, a};
    return CGColorCreate(space ? space : srgb_kept(), c);
}
float CGColorGetContentHeadroom(const void *color) { return color ? 1.0f : 0.0f; }

/* (opções, espaço, tipo, intenção, va_list com mais trios terminados em NULL) */
void *CGColorConversionInfoCreateFromListWithArguments(id options, void *space, int type, int intent, va_list ap) {
    (void)options;
    if (!space) return 0;
    cgconv_t *c = conv_new();
    if (!c) return 0;
    c->space[0] = objc_retain((id)space); c->type[0] = type; c->intent[0] = intent; c->n = 1;
    va_list aq;
    va_copy(aq, ap);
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
void *CGColorConversionInfoCreateForToneMapping(void *src, float sh, void *dst, float th, int method, void *opts, void **err) {
    (void)sh; (void)th; (void)method; (void)opts;
    if (err) *err = 0;
    return CGColorConversionInfoCreate(src, dst);
}
bool CGColorConversionInfoConvertData(void *info, size_t w, size_t h, void *dst, const void *dfmt, const void *src, const void *sfmt, void *opts) {
    (void)info; (void)w; (void)h; (void)dst; (void)dfmt; (void)src; (void)sfmt; (void)opts;
    return false;
}
void *CGEXRToneMappingGammaGetDefaultOptions(void) {
    static void *d;
    if (!d) d = CFDictionaryCreateMutable(0, 0, 0, 0);
    return d;
}
void *CGFontCreatePostScriptEncoding(void *font, const u16 *encoding) { (void)font; (void)encoding; return 0; }
void *CGFontCreatePostScriptSubset(void *font, void *name, int format, const u16 *glyphs, size_t count, const u16 *encoding) {
    (void)font; (void)name; (void)format; (void)glyphs; (void)count; (void)encoding;
    return 0;
}

/* nome PDF da estrutura (ISO 32000, 14.8.4) */
const char *CGPDFTagTypeGetName(int t) {
    static const char *const g1[] = {"Document", "Part", "Art", "Sect", "Div", "BlockQuote", "Caption", "TOC", "TOCI", "Index", "NonStruct", "Private"};
    static const char *const g2[] = {"P", "H", "H1", "H2", "H3", "H4", "H5", "H6"};
    static const char *const g3[] = {"L", "LI", "Lbl", "LBody"};
    static const char *const g4[] = {"Table", "TR", "TH", "TD", "THead", "TBody", "TFoot"};
    static const char *const g5[] = {"Span", "Quote", "Note", "Reference", "BibEntry", "Code", "Link", "Annot"};
    static const char *const g6[] = {"Ruby", "RB", "RT", "RP", "Warichu", "WT", "WP"};
    static const char *const g7[] = {"Figure", "Formula", "Form"};
    static const struct { const char *const *n; int k; } g[] = {{g1, 12}, {g2, 8}, {g3, 4}, {g4, 7}, {g5, 8}, {g6, 7}, {g7, 3}};
    if (t == 800) return "OBJR";
    int grp = t / 100 - 1, i = t % 100;
    if (grp < 0 || grp >= 7 || i >= g[grp].k) return 0;
    return g[grp].n[i];
}
