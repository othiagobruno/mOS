/* CoreText: SPI que o corpus importa (WebKit, Blink e os frameworks da Apple embutidos em apps). Incluído no fim do
 * coretext.c (usa font_for_cp, ct_range_t, os descritores e o CTLine/CTTypesetter dele).
 *
 * Feito de verdade: glifos por intervalo de code points e verticais (os mesmos da horizontal: o mOS não aplica 'vert'),
 * fallback por caracteres com o comprimento coberto, descritores por família CSS genérica, por estilo de texto e o de
 * último recurso (a fonte do sistema), CTLine/CTTypesetter a partir de um provedor de UniChar, fontes de dados.
 * Respostas fixas, coerentes com as fontes do mOS (sem emoji colorido, sem 'sbix', sem cobertura de cor): a cobertura de
 * glifos coloridos é NULL, CTFontIsAppleColorEmoji é false, o tamanho de imagem sbix é zero, o avanço inicial do run é
 * zero (o layout do mOS não põe recuo antes do primeiro glifo). CTFontTransformGlyphsWithLanguage e CTFontShapeGlyphs
 * aplicam o GSUB e o kerning da fonte pelo ct_shape.c (assinaturas e opções conferidas no CoreText do macOS 27). */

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

/* ---------------------------------------------------------------- substituição e kerning sobre glifos (ct_shape.c)
 * Medido no CoreText do macOS 27 (caixa-preta, fontes OpenType Inter e JetBrains Mono):
 *  - a contagem não muda: o glifo da ligadura fica na posição do primeiro componente, os outros viram 0xFFFF com
 *    avanço zero, e o glifo trocado recebe o avanço próprio dele (hmtx); o kerning soma no avanço do glifo da esquerda;
 *  - Transform: opções bit 0 = substituição, bit 1 = posicionamento, 0 = os dois; devolve 0 e não chama o bloco;
 *  - Shape: substitui sempre; bit 0 = kerning, bit 2 = direita para a esquerda (o vetor é invertido antes, glifos,
 *    avanços e offsets juntos); as origens não mudam; devolve CGSize zero.
 * O mOS liga as features padrão do macOS para texto horizontal (ccmp, locl, rlig, liga, clig, calt, rclt) e o 'kern';
 * não faz as formas contextuais do árabe (init/medi/fina, que pedem a análise de junção dos caracteres), nem
 * substituição múltipla, marcas (mark/mkmk) ou AAT (morx/kerx), então o bloco de realocação nunca é chamado. */
#include "ct_shape.h"
typedef struct { ct_tab_t gsub, gpos, gdef, kern; cts_font_t f; } ct_shape_tabs_t;
/* As tabelas de uma face do kernel vêm por cópia (GF_TABLE) e não mudam: ficam guardadas por face, publicadas com
 * CAS e nunca liberadas (sem despejo, não há uso depois de liberar entre threads). As fontes do processo já apontam
 * para os bytes registrados, sem cópia. */
#define CT_SHAPE_FACES 64
static ct_shape_tabs_t *ct_shape_cache[CT_SHAPE_FACES];
static void ct_shape_fetch(id font, ct_shape_tabs_t *t) {
    ct_tab(font, 0x47535542u, &t->gsub); ct_tab(font, 0x47504F53u, &t->gpos);
    ct_tab(font, 0x47444546u, &t->gdef); ct_tab(font, 0x6B65726Eu, &t->kern);
    t->f.gsub = t->gsub.p; t->f.ngsub = t->gsub.n; t->f.gpos = t->gpos.p; t->f.ngpos = t->gpos.n;
    t->f.gdef = t->gdef.p; t->f.ngdef = t->gdef.n; t->f.kern = t->kern.p; t->f.nkern = t->kern.n;
}
static void ct_shape_close(ct_shape_tabs_t *t) { free(t->gsub.own); free(t->gpos.own); free(t->gdef.own); free(t->kern.own); }
static void ct_shape_open(id font, ct_shape_tabs_t *t) {
    int w = fweight_raw(font), face = is_user(w) ? -1 : (w >= 0 ? w : fweight(font));
    if (face >= 0 && face < CT_SHAPE_FACES && !is_user(face)) {
        ct_shape_tabs_t *c = __atomic_load_n(&ct_shape_cache[face], __ATOMIC_ACQUIRE);
        if (!c) {
            ct_shape_tabs_t *n = calloc(1, sizeof *n), *nul = 0;
            if (n) {
                ct_shape_fetch(font, n);
                if (__atomic_compare_exchange_n(&ct_shape_cache[face], &nul, n, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) c = n;
                else { ct_shape_close(n); free(n); c = nul; }
            }
        }
        if (c) { *t = *c; t->gsub.own = t->gpos.own = t->gdef.own = t->kern.own = 0; return; }
    }
    ct_shape_fetch(font, t);
}
/* script OpenType pelo idioma (só os que mudam a escolha no GSUB; o resto vai para 'latn'/'DFLT') */
static u32 ct_shape_script(id lang) {
    const char *l = lang && cx_is_str(lang) ? cx_cstr(lang) : "";
    static const struct { const char *p; u32 tag; } m[] = {
        {"ar", CTS_TAG('a', 'r', 'a', 'b')}, {"fa", CTS_TAG('a', 'r', 'a', 'b')}, {"ur", CTS_TAG('a', 'r', 'a', 'b')},
        {"he", CTS_TAG('h', 'e', 'b', 'r')}, {"el", CTS_TAG('g', 'r', 'e', 'k')}, {"ru", CTS_TAG('c', 'y', 'r', 'l')},
        {"uk", CTS_TAG('c', 'y', 'r', 'l')}, {"bg", CTS_TAG('c', 'y', 'r', 'l')}, {"sr", CTS_TAG('c', 'y', 'r', 'l')}};
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++)
        if (l[0] == m[i].p[0] && l[1] == m[i].p[1] && (!l[2] || l[2] == '-' || l[2] == '_')) return m[i].tag;
    return 0;
}
static const u32 ct_shape_feats[] = {CTS_TAG('c', 'c', 'm', 'p'), CTS_TAG('l', 'o', 'c', 'l'), CTS_TAG('r', 'l', 'i', 'g'),
                                     CTS_TAG('l', 'i', 'g', 'a'), CTS_TAG('c', 'l', 'i', 'g'), CTS_TAG('c', 'a', 'l', 't'),
                                     CTS_TAG('r', 'c', 'l', 't')};
/* o trabalho comum: subst = aplica o GSUB, pos = soma o kerning em adv */
static void ct_shape_run(id font, u16 *g, ct_sz_t *adv, long n, int subst, int pos, id lang) {
    ct_shape_tabs_t t;
    memset(&t, 0, sizeof t);
    ct_shape_open(font, &t);
    u32 script = ct_shape_script(lang);
    if (subst && t.f.gsub) {
        u16 *orig = malloc((size_t)n * sizeof *orig);
        if (orig) {
            memcpy(orig, g, (size_t)n * sizeof *orig);
            if (cts_substitute(&t.f, script, ct_shape_feats, (int)(sizeof ct_shape_feats / sizeof ct_shape_feats[0]), g, n))
                for (long i = 0; i < n; i++) {
                    if (g[i] == orig[i]) continue;
                    if (g[i] == CTS_DELETED) { adv[i].w = 0; adv[i].h = 0; }
                    else CTFontGetAdvancesForGlyphs(font, 0, &g[i], &adv[i], 1);
                }
            free(orig);
        }
    }
    if (pos && (t.f.gpos || t.f.kern)) {
        int *dx = calloc((size_t)n, sizeof *dx);
        unsigned upem = CTFontGetUnitsPerEm(font);
        if (dx && upem && cts_kern(&t.f, script, g, n, dx)) {
            double k = CTFontGetSize(font) / (double)upem;
            for (long i = 0; i < n; i++) if (dx[i] && g[i] != CTS_DELETED) adv[i].w += dx[i] * k;
        }
        free(dx);
    }
    ct_shape_close(&t);
}
long CTFontTransformGlyphsWithLanguage(id font, u16 *glyphs, ct_sz_t *adv, long count, u32 opts, id lang, void *handler) {
    (void)handler;
    if (!font || !glyphs || !adv || count <= 0) return 0;
    if (!opts) opts = 3;
    ct_shape_run(font, glyphs, adv, count, opts & 1, (opts >> 1) & 1, lang);
    return 0;
}
ct_sz_t CTFontShapeGlyphs(id font, u16 *glyphs, ct_sz_t *adv, ct_pt_t *origins, long *offsets, const u16 *chars, long count,
                          u32 opts, id lang, void *handler) {
    ct_sz_t z = {0, 0};
    (void)chars;
    if (!font || !glyphs || !adv || !origins || !offsets || !handler || count <= 0) return z;
    if (opts & 4)
        for (long i = 0, j = count - 1; i < j; i++, j--) {
            u16 tg = glyphs[i]; glyphs[i] = glyphs[j]; glyphs[j] = tg;
            ct_sz_t ta = adv[i]; adv[i] = adv[j]; adv[j] = ta;
            long to = offsets[i]; offsets[i] = offsets[j]; offsets[j] = to;
        }
    ct_shape_run(font, glyphs, adv, count, 1, opts & 1, lang);
    return z;
}
