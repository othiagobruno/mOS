/* CGFont → PostScript (CGFontCreatePostScriptSubset / CGFontCreatePostScriptEncoding, CGFont.h). Incluído no fim do
 * coretext.c (usa cgf_t, cgf_of, cgf_table e os nomes de glifo do 'post').
 *
 * Formato Type 42 (TrueType embrulhado em PostScript, Adobe Technical Note #5012): o dicionário da fonte com
 * Encoding, CharStrings (nome → número do glifo) e sfnts, o sfnt refeito com as tabelas que o interpretador usa
 * (head, hhea, hmtx, loca, glyf, maxp, cvt, fpgm, prep, vhea, vmtx), em strings hexadecimais que terminam em fronteira
 * de tabela ou de glifo. O sfnt leva todos os glifos (um "subconjunto" que contém os pedidos); o CharStrings só os
 * pedidos, os do encoding e o .notdef. Type 1 e Type 3 pedem converter os contornos TrueType em charstrings, o que o
 * mOS não faz: NULL, como o CoreGraphics para um formato que a fonte não pode gerar. Fonte CFF (sem 'glyf') também
 * não vira Type 42: NULL. */

typedef struct { char *b; size_t n, cap; } ps_buf;
static void ps_put(ps_buf *o, const char *s, size_t n) {
    if (o->n + n + 1 > o->cap) {
        size_t c = o->cap ? o->cap * 2 : 4096;
        while (c < o->n + n + 1) c *= 2;
        char *x = realloc(o->b, c);
        if (!x) return;
        o->b = x; o->cap = c;
    }
    memcpy(o->b + o->n, s, n);
    o->n += n;
}
static void ps_s(ps_buf *o, const char *s) { ps_put(o, s, strlen(s)); }
static void ps_i(ps_buf *o, long v) { char t[24]; int k = snprintf(t, sizeof t, "%ld", v); ps_put(o, t, (size_t)k); }
static void ps_f(ps_buf *o, double v) { char t[32]; int k = snprintf(t, sizeof t, "%.6g", v); ps_put(o, t, (size_t)k); }
/* nome PostScript do glifo: o do 'post' se for um nome válido, senão "g<número>" */
static void ps_glyph_name(void *font, u16 g, char *out, size_t max) {
    if (g == 0) { snprintf(out, max, ".notdef"); return; }
    id n = CGFontCopyGlyphNameForGlyph(font, g);
    const char *s = n ? cx_cstr(n) : 0;
    int ok = s && *s && strlen(s) < max;
    for (const char *p = s; ok && *p; p++)
        for (const char *q = "()<>[]{}/%"; ok && *q; q++) if (*p == *q || *p <= ' ' || *p > '~') ok = 0;
    if (ok) snprintf(out, max, "%s", s); else snprintf(out, max, "g%u", (unsigned)g);
    if (n) objc_release(n);
}
static void ps_encoding(ps_buf *o, void *font, const u16 *enc) {
    char nm[64];
    ps_s(o, "/Encoding 256 array\n0 1 255 { 1 index exch /.notdef put } for\n");
    for (int c = 0; enc && c < 256; c++) {
        if (!enc[c]) continue;
        ps_glyph_name(font, enc[c], nm, sizeof nm);
        ps_s(o, "dup "); ps_i(o, c); ps_s(o, " /"); ps_s(o, nm); ps_s(o, " put\n");
    }
    ps_s(o, "readonly def\n");
}
static void ps_hex(ps_buf *o, const u8 *p, size_t n, size_t *col) {
    static const char hx[] = "0123456789ABCDEF";
    char t[2];
    for (size_t i = 0; i < n; i++) {
        t[0] = hx[p[i] >> 4]; t[1] = hx[p[i] & 15];
        ps_put(o, t, 2);
        if (++*col == 36) { ps_put(o, "\n", 1); *col = 0; }
    }
}
/* uma string do sfnts: <...00> (o byte extra no fim é o da nota técnica, ignorado pelo interpretador) */
static void ps_str_open(ps_buf *o, size_t *col) { ps_s(o, "<\n"); *col = 0; }
static void ps_str_close(ps_buf *o, size_t *col) { u8 z = 0; ps_hex(o, &z, 1, col); ps_s(o, "\n>\n"); }

static u32 ps_cksum(const u8 *p, size_t n) {
    u32 s = 0;
    for (size_t i = 0; i < n; i += 4) {
        u32 v = 0;
        for (int k = 0; k < 4; k++) v = v << 8 | (i + (size_t)k < n ? p[i + k] : 0);
        s += v;
    }
    return s;
}
static void ps_w16(u8 *p, u32 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static void ps_w32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }

id CGFontCreatePostScriptEncoding(void *font, const u16 *encoding) {
    if (!cgf_of(font) || !encoding) return 0;
    ps_buf o = {0};
    ps_encoding(&o, font, encoding);
    id d = o.b ? CFDataCreate(0, (const u8 *)o.b, (long)o.n) : 0;
    free(o.b);
    return d;
}

id CGFontCreatePostScriptSubset(void *font, id subsetName, int format, const u16 *glyphs, size_t count, const u16 *encoding) {
    cgf_t *g = cgf_of(font);
    if (!g || format != 42) return 0;
    static const u32 want[11] = {0x68656164u /* head */, 0x68686561u /* hhea */, 0x686D7478u /* hmtx */, 0x6C6F6361u /* loca */,
                                 0x676C7966u /* glyf */, 0x6D617870u /* maxp */, 0x63767420u /* cvt  */, 0x6670676Du /* fpgm */,
                                 0x70726570u /* prep */, 0x76686561u /* vhea */, 0x766D7478u /* vmtx */};
    const u8 *tab[11];
    long len[11];
    int nt = 0;
    for (int i = 0; i < 11; i++) {
        tab[i] = cgf_table(g->b, g->n, want[i], &len[i]);
        if (tab[i] && len[i] > 0) nt++; else tab[i] = 0;
    }
    if (!tab[0] || !tab[3] || !tab[4] || !tab[5] || len[0] < 54 || len[5] < 6) return 0;   /* precisa ser TrueType */
    int longloca = cgf_rd16(tab[0] + 50) != 0;
    u32 ng = cgf_rd16(tab[5] + 4);
    if ((long)(ng + 1) * (longloca ? 4 : 2) > len[3]) return 0;
    double upem = cgf_rd16(tab[0] + 18);
    if (upem <= 0) upem = 1000;

    /* sfnt refeito: cabeçalho, diretório e tabelas alinhadas em 4 bytes; o checkSumAdjustment do head é zerado */
    size_t hdr = 12 + (size_t)nt * 16, total = hdr;
    for (int i = 0; i < 11; i++) if (tab[i]) total += ((size_t)len[i] + 3) & ~(size_t)3;
    u8 *sf = calloc(1, total);
    if (!sf) return 0;
    size_t off[11] = {0};
    int es = 0;
    while ((2 << es) <= nt) es++;
    ps_w32(sf, 0x00010000u); ps_w16(sf + 4, (u32)nt); ps_w16(sf + 6, (u32)(16 << es)); ps_w16(sf + 8, (u32)es);
    ps_w16(sf + 10, (u32)(nt * 16 - (16 << es)));
    size_t at = hdr;
    int d = 0;
    int order[11], no = 0;                         /* o diretório vai em ordem crescente de tag */
    for (int i = 0; i < 11; i++) if (tab[i]) order[no++] = i;
    for (int a = 1; a < no; a++)
        for (int b = a; b > 0 && want[order[b]] < want[order[b - 1]]; b--) { int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t; }
    for (int k = 0; k < no; k++) {
        int i = order[k];
        memcpy(sf + at, tab[i], (size_t)len[i]);
        if (i == 0) ps_w32(sf + at + 8, 0);
        off[i] = at;
        u8 *e = sf + 12 + (size_t)d * 16;
        ps_w32(e, want[i]); ps_w32(e + 4, ps_cksum(sf + at, (size_t)len[i])); ps_w32(e + 8, (u32)at); ps_w32(e + 12, (u32)len[i]);
        d++;
        at += ((size_t)len[i] + 3) & ~(size_t)3;
    }

    ps_buf o = {0};
    char nm[64];
    const char *fname = subsetName ? cx_cstr(subsetName) : 0;
    id psn = 0;
    if (!fname || !*fname) { psn = CGFontCopyPostScriptName(font); fname = psn ? cx_cstr(psn) : "Untitled"; }
    ps_s(&o, "%!PS-TrueTypeFont-65536-65536-1\n%%Creator: mOS CoreGraphics\n11 dict begin\n/FontName /"); ps_s(&o, fname);
    ps_s(&o, " def\n/FontType 42 def\n/PaintType 0 def\n/FontMatrix [1 0 0 1 0 0] def\n/FontBBox [");
    for (int k = 0; k < 4; k++) { ps_f(&o, cgf_i16(tab[0] + 36 + k * 2) / upem); ps_s(&o, k < 3 ? " " : ""); }
    ps_s(&o, "] def\n");
    if (psn) objc_release(psn);
    ps_encoding(&o, font, encoding);
    /* CharStrings: .notdef, os glifos pedidos e os do encoding, sem repetir número */
    u8 *seen = calloc((ng + 7) / 8 + 1, 1);
    u16 *list = malloc((count + 257) * sizeof *list);
    size_t nl = 0;
    if (seen && list) {
        list[nl++] = 0; seen[0] |= 1;
        for (size_t i = 0; i < count + 256; i++) {
            u16 v = i < count ? (glyphs ? glyphs[i] : 0) : (encoding ? encoding[i - count] : 0);
            if (v >= ng || (seen[v >> 3] & (1 << (v & 7)))) continue;
            seen[v >> 3] |= (u8)(1 << (v & 7));
            list[nl++] = v;
        }
    }
    ps_s(&o, "/CharStrings "); ps_i(&o, (long)nl); ps_s(&o, " dict dup begin\n");
    for (size_t i = 0; i < nl; i++) {
        ps_glyph_name(font, list[i], nm, sizeof nm);
        ps_s(&o, "/"); ps_s(&o, nm); ps_s(&o, " "); ps_i(&o, list[i]); ps_s(&o, " def\n");
    }
    ps_s(&o, "end readonly def\n/sfnts [\n");
    free(seen); free(list);
    /* strings de até ~64 KB, quebradas entre tabelas */
    const size_t lim = 65000;
    size_t col = 0, cur = 0;
    ps_str_open(&o, &col);
    ps_hex(&o, sf, hdr, &col);
    cur = hdr;
    for (int k = 0; k < no; k++) {
        int i = order[k];
        size_t tl = ((size_t)len[i] + 3) & ~(size_t)3;
        if (cur + tl > lim && cur) { ps_str_close(&o, &col); ps_str_open(&o, &col); cur = 0; }
        if (tl <= lim || i != 4) { ps_hex(&o, sf + off[i], tl, &col); cur += tl; continue; }
        size_t s0 = 0;                             /* glyf maior que o limite: quebra entre glifos (pelo loca) */
        for (u32 q = 1; q <= ng; q++) {
            size_t e = longloca ? cgf_rd32(tab[3] + q * 4) : (size_t)cgf_rd16(tab[3] + q * 2) * 2;
            if (e > tl) e = tl;
            if (e <= s0) continue;
            if (cur + (e - s0) > lim && cur) { ps_str_close(&o, &col); ps_str_open(&o, &col); cur = 0; }
            ps_hex(&o, sf + off[i] + s0, e - s0, &col);
            cur += e - s0;
            s0 = e;
        }
        if (s0 < tl) {
            if (cur + (tl - s0) > lim && cur) { ps_str_close(&o, &col); ps_str_open(&o, &col); cur = 0; }
            ps_hex(&o, sf + off[i] + s0, tl - s0, &col);
            cur += tl - s0;
        }
    }
    ps_str_close(&o, &col);
    ps_s(&o, "] def\nFontName currentdict end definefont pop\n");
    free(sf);
    id data = o.b ? CFDataCreate(0, (const u8 *)o.b, (long)o.n) : 0;
    free(o.b);
    return data;
}
