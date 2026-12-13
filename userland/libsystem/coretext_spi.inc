/* CoreText: SPI que o corpus importa (WebKit, Blink e os frameworks da Apple embutidos em apps). Incluído no fim do
 * coretext.c (usa font_for_cp, ct_range_t, os descritores e o CTLine/CTTypesetter dele).
 *
 * Feito de verdade: glifos por intervalo de code points e verticais (os mesmos da horizontal: o mOS não aplica 'vert'),
 * fallback por caracteres com o comprimento coberto, descritores por família CSS genérica, por estilo de texto e o de
 * último recurso (a fonte do sistema), CTLine/CTTypesetter a partir de um provedor de UniChar, fontes de dados.
 * Respostas fixas, coerentes com as fontes do mOS (sem emoji colorido, sem 'sbix', sem cobertura de cor): a cobertura de
 * glifos coloridos é NULL, CTFontIsAppleColorEmoji é false, o tamanho de imagem sbix é zero, o avanço inicial do run é
 * zero (o layout do mOS não põe recuo antes do primeiro glifo). Não feitos (assinatura incerta): CTFontShapeGlyphs e
 * CTFontTransformGlyphsWithLanguage. */

id CTFontDescriptorCreateForUIType(u32 type, double size, id language);
id CTFontDescriptorCreateWithTextStyleAndAttributes(id style, id category, id attributes);
id objc_autorelease(id o);

/* glifos dos code points range.loc ..< range.loc+range.len (fora do BMP vai o par substituto) */
BOOL CTFontGetGlyphsForCharacterRange(id f, u16 *glyphs, ct_range_t r) {
    if (!glyphs || r.len <= 0 || r.loc < 0) return 0;
    BOOL all = 1;
    for (long i = 0; i < r.len; i++) {
        u32 cp = (u32)(r.loc + i);
        u16 ch[2], g[2] = {0, 0};
        long n = 1;
        if (cp >= 0x10000 && cp <= 0x10FFFF) { ch[0] = (u16)(0xD800 + ((cp - 0x10000) >> 10)); ch[1] = (u16)(0xDC00 + ((cp - 0x10000) & 0x3FF)); n = 2; }
        else ch[0] = (u16)cp;
        if (!CTFontGetGlyphsForCharacters(f, ch, g, n)) all = 0;
        glyphs[i] = g[0];
    }
    return all;
}
/* sem a feature 'vert': os glifos verticais são os horizontais */
BOOL CTFontGetVerticalGlyphsForCharacters(id f, const u16 *chars, u16 *glyphs, long n) { return CTFontGetGlyphsForCharacters(f, chars, glyphs, n); }

/* fallback: a fonte do primeiro caractere; *covered = quantos UniChar seguidos essa fonte cobre */
static u32 ct_spi_cp(const u16 *c, long n, long i, int *w) {
    u32 x = c[i];
    *w = 1;
    if (x >= 0xD800 && x < 0xDC00 && i + 1 < n && c[i + 1] >= 0xDC00 && c[i + 1] < 0xE000) { x = 0x10000 + ((x - 0xD800) << 10) + (c[i + 1] - 0xDC00); *w = 2; }
    return x;
}
id CTFontCreateForCharactersWithLanguageAndOption(id f, const u16 *chars, long n, id lang, u32 option, long *covered) {
    (void)option;
    if (covered) *covered = 0;
    if (!chars || n <= 0) return 0;
    int w;
    u32 cp = ct_spi_cp(chars, n, 0, &w);
    id r = font_for_cp(f, cp, lang && cx_is_str(lang) ? cx_cstr(lang) : 0);
    if (covered) {
        long i = 0;
        while (i < n) {
            u16 g[2] = {0, 0};
            ct_spi_cp(chars, n, i, &w);
            if (!CTFontGetGlyphsForCharacters(r, chars + i, g, w) && i > 0) break;
            i += w;
        }
        *covered = i;
    }
    return objc_retain(r);
}
id CTFontCreateForCharactersWithLanguage(id f, const u16 *chars, long n, id lang, long *covered) {
    return CTFontCreateForCharactersWithLanguageAndOption(f, chars, n, lang, 0, covered);
}

/* cor e emoji: as fontes do mOS são só contorno */
void *CTFontCopyColorGlyphCoverage(id f) { (void)f; return 0; }
void *CTFontCopyGlyphCoverageForFeature(id f, id feature) { (void)f; (void)feature; return 0; }
BOOL CTFontIsAppleColorEmoji(id f) { (void)f; return 0; }
ct_sz_t CTFontGetSbixImageSizeForGlyphAndContentsScale(id f, u16 glyph, double scale) { (void)f; (void)glyph; (void)scale; ct_sz_t s = {0, 0}; return s; }
u32 CTFontGetPhysicalSymbolicTraits(id f) { return CTFontGetSymbolicTraits(f); }

/* ---- descritores */
/* famílias genéricas do CSS que o sistema resolve: system-ui/-apple-system/ui-sans-serif/ui-rounded/ui-serif → a fonte do
 * sistema; ui-monospace → Menlo (a monoespaçada do mOS). Outras: NULL, como no macOS. */
id CTFontDescriptorCreateForCSSFamily(id family, id lang) {
    const char *s = family && cx_is_str(family) ? cx_cstr(family) : 0;
    if (!s) return 0;
    if (!strcmp(s, "ui-monospace")) {
        id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
        MSG(void, d, "setObject:forKey:", cx_str("Menlo"), (id)kCTFontFamilyNameAttribute);
        return CTFontDescriptorCreateWithAttributes(d);
    }
    if (!strcmp(s, "system-ui") || !strcmp(s, "-apple-system") || !strcmp(s, "ui-sans-serif") || !strcmp(s, "ui-serif") ||
        !strcmp(s, "ui-rounded"))
        return CTFontDescriptorCreateForUIType(2, 0, lang);
    return 0;
}
/* não há LastResort no mOS: a fonte do sistema, que tem o glifo .notdef */
id CTFontDescriptorCreateLastResort(void) { return CTFontDescriptorCreateForUIType(2, 0, 0); }
id CTFontDescriptorCreateWithTextStyle(id style, id size, id lang) { (void)lang; return CTFontDescriptorCreateWithTextStyleAndAttributes(style, size, 0); }
/* as opções de CTFontDescriptorCreateWithAttributesAndOptions não ficam no descritor */
u32 CTFontDescriptorGetOptions(id d) { (void)d; return 0; }

/* ---- gerenciador */
/* o leitor do mOS já valida as tabelas antes de usar a fonte: a versão "memory safe" é a mesma */
id CTFontManagerCreateMemorySafeFontDescriptorFromData(id data) { return CTFontManagerCreateFontDescriptorFromData(data); }
void CTFontManagerEnableAllUserFonts(u8 enable) { (void)enable; }   /* toda fonte registrada fica ativa */

/* ---- texto vindo de um provedor de UniChar: (índice, &quantos, &atributos, refCon) → trecho; o descarte devolve o
 * trecho ao dono. Os trechos viram um NSAttributedString e seguem o caminho normal. */
typedef const u16 *(*ct_uc_provider)(long idx, long *count, id *attrs, void *refcon);
typedef void (*ct_uc_dispose)(const u16 *chars, void *refcon);
static id ct_astr_from_provider(ct_uc_provider prov, ct_uc_dispose disp, void *refcon) {
    if (!prov) return 0;
    id m = objc_autorelease(MSG0(id, MSG0(id, cls("NSMutableAttributedString"), "alloc"), "init"));
    long idx = 0;
    for (int guard = 0; guard < 1 << 20; guard++) {
        long count = 0;
        id attrs = 0;
        const u16 *c = prov(idx, &count, &attrs, refcon);
        if (!c || count <= 0) break;
        id s = (id)CFStringCreateWithCharacters(0, c, count);
        id piece = MSG(id, MSG0(id, cls("NSAttributedString"), "alloc"), "initWithString:attributes:", s, attrs);
        if (disp) disp(c, refcon);
        if (piece) { MSG(void, m, "appendAttributedString:", piece); objc_release(piece); }
        if (s) objc_release(s);
        idx += count;
    }
    return m;
}
id CTLineCreateWithUniCharProvider(ct_uc_provider prov, ct_uc_dispose disp, void *refcon) {
    id a = ct_astr_from_provider(prov, disp, refcon);
    return a ? CTLineCreateWithAttributedString(a) : 0;
}
id CTTypesetterCreateWithUniCharProviderAndOptions(ct_uc_provider prov, ct_uc_dispose disp, void *refcon, id opts) {
    id a = ct_astr_from_provider(prov, disp, refcon);
    return a ? CTTypesetterCreateWithAttributedStringAndOptions(a, opts) : 0;
}

/* o idioma de composição (CJK) não muda o layout do mOS: aceito e ignorado */
void CTParagraphStyleSetCompositionLanguage(id style, int lang) { (void)style; (void)lang; }
ct_sz_t CTRunGetInitialAdvance(id run) { (void)run; ct_sz_t s = {0, 0}; return s; }
