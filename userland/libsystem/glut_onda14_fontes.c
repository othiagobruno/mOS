/*
 * mOS libSystem — GLUT.framework, as fontes: os sete objetos de fonte bitmap (glutBitmap8By13, 9By15, TimesRoman10/24,
 * Helvetica10/12/18) com o layout BitmapFontRec do glutbitmap.h e os dois de traço (glutStrokeRoman, MonoRoman) com o
 * StrokeFontRec do glutstroke.h: o app passa o endereço deles (GLUT_BITMAP_*, GLUT_STROKE_*) e pode ler os campos.
 * Os glifos saem do CoreText do sistema na primeira vez que a fonte é usada: o bitmap é o glifo rasterizado sem
 * antisserrilhado no corpo da fonte X que o GLUT nomeia (monoespaçada nas de célula fixa, com o avanço da célula), com
 * xorig/yorig medidos da origem do glifo; o traço é o contorno do glifo achatado em segmentos, na escala do GLUT
 * (topo 119,05, base -33,33; MonoRoman com avanço fixo de 104,76). Desenho como o GLUT: glBitmap com o alinhamento de
 * desempacotamento 1 (estado do cliente salvo e restaurado) e GL_LINE_STRIP por traço seguido de glTranslatef(right).
 */
#include "glut_onda14.h"

typedef struct { double x, y; } cgp_t;
typedef struct { double w, h; } cgs_t;
typedef struct { cgp_t o; cgs_t s; } cgr_t;
typedef struct { int type; cgp_t *points; } cgpe_t;
void *CTFontCreateWithName(const void *name, double size, const void *matrix);
u8 CTFontGetGlyphsForCharacters(void *font, const u16 *chars, u16 *glyphs, long count);
double CTFontGetAdvancesForGlyphs(void *font, int orientation, const u16 *glyphs, cgs_t *adv, long count);
double CTFontGetAscent(void *font);
double CTFontGetDescent(void *font);
void CTFontDrawGlyphs(void *font, const u16 *glyphs, const cgp_t *pos, size_t count, void *ctx);
const void *CTFontCreatePathForGlyph(void *font, u16 glyph, const void *transform);
void CGPathApply(const void *path, void *info, void (*fn)(void *info, const cgpe_t *e));
void CGPathRelease(const void *path);
void *CGBitmapContextCreate(void *data, size_t w, size_t h, size_t bpc, size_t bpr, void *cs, u32 info);
void *CGColorSpaceCreateDeviceGray(void);
void CGColorSpaceRelease(void *cs);
void CGContextSetGrayFillColor(void *c, double g, double a);
void CGContextSetShouldAntialias(void *c, u8 v);
void CGContextRelease(void *c);
void CFRelease(const void *o);
const void *CFStringCreateWithCString(const void *alloc, const char *s, u32 enc);
#define KCF_UTF8 0x08000100u

/* ---- layout do glutbitmap.h / glutstroke.h */
typedef struct { GLsizei width, height; GLfloat xorig, yorig, advance; const GLubyte *bitmap; } BitmapCharRec;
typedef struct { const char *name; int num_chars, first; const BitmapCharRec *const *ch; } BitmapFontRec;
typedef struct { float x, y; } CoordRec;
typedef struct { int num_coords; const CoordRec *coord; } StrokeRec;
typedef struct { int num_strokes; const StrokeRec *stroke; float center, right; } StrokeCharRec;
typedef struct { const char *name; int num_chars; const StrokeCharRec *ch; float top, bottom; } StrokeFontRec;

/* como montar cada fonte: a família do CoreText, o corpo em pixels e, nas de célula fixa, o avanço */
typedef struct { const BitmapFontRec *rec; const char *familia; double corpo; int celula; } bmdesc_t;

static const BitmapCharRec *tab_8x13[256], *tab_9x15[256], *tab_tr10[224], *tab_tr24[224];
static const BitmapCharRec *tab_hv10[224], *tab_hv12[224], *tab_hv18[224];
BitmapFontRec glutBitmap8By13 = {"-misc-fixed-medium-r-normal--13-120-75-75-C-80-iso8859-1", 256, 0, tab_8x13};
BitmapFontRec glutBitmap9By15 = {"-misc-fixed-medium-r-normal--15-140-75-75-C-90-iso8859-1", 256, 0, tab_9x15};
BitmapFontRec glutBitmapTimesRoman10 = {"-adobe-times-medium-r-normal--10-100-75-75-p-54-iso8859-1", 224, 32, tab_tr10};
BitmapFontRec glutBitmapTimesRoman24 = {"-adobe-times-medium-r-normal--24-240-75-75-p-124-iso8859-1", 224, 32, tab_tr24};
BitmapFontRec glutBitmapHelvetica10 = {"-adobe-helvetica-medium-r-normal--10-100-75-75-p-56-iso8859-1", 224, 32, tab_hv10};
BitmapFontRec glutBitmapHelvetica12 = {"-adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1", 224, 32, tab_hv12};
BitmapFontRec glutBitmapHelvetica18 = {"-adobe-helvetica-medium-r-normal--18-180-75-75-p-98-iso8859-1", 224, 32, tab_hv18};
static const bmdesc_t g_bm[] = {
    {&glutBitmap8By13, "Menlo", 11, 8},
    {&glutBitmap9By15, "Menlo", 12.5, 9},
    {&glutBitmapTimesRoman10, "Times New Roman", 10, 0},
    {&glutBitmapTimesRoman24, "Times New Roman", 24, 0},
    {&glutBitmapHelvetica10, "Helvetica", 10, 0},
    {&glutBitmapHelvetica12, "Helvetica", 12, 0},
    {&glutBitmapHelvetica18, "Helvetica", 18, 0},
};
static u8 g_bm_pronta[sizeof g_bm / sizeof *g_bm];

static void *fonte_ct(const char *familia, double corpo) {
    const void *nome = CFStringCreateWithCString(0, familia, KCF_UTF8);
    if (!nome) return 0;
    void *f = CTFontCreateWithName(nome, corpo, 0);
    CFRelease(nome);
    return f;
}

/* rasteriza um glifo e recorta o retângulo aceso; 0 se o caractere não tem glifo na fonte */
static BitmapCharRec *rasterizar(void *f, u16 cp, int celula, double asc, double desc) {
    u16 g = 0;
    if (!CTFontGetGlyphsForCharacters(f, &cp, &g, 1)) return 0;
    cgs_t adv = {0, 0};
    CTFontGetAdvancesForGlyphs(f, 0, &g, &adv, 1);
    int margem = 4, base = (int)ceil(desc) + margem;
    int W = (int)ceil(adv.w > 0 ? adv.w : asc) + 3 * margem, H = (int)ceil(asc) + base + margem;
    u8 *px = calloc((size_t)W * H, 1);
    void *cs = CGColorSpaceCreateDeviceGray();
    void *ctx = px && cs ? CGBitmapContextCreate(px, W, H, 8, W, cs, 0) : 0;
    if (cs) CGColorSpaceRelease(cs);
    BitmapCharRec *r = calloc(1, sizeof *r);
    if (!ctx || !r) { if (ctx) CGContextRelease(ctx); free(px); free(r); return 0; }
    CGContextSetShouldAntialias(ctx, 0);
    CGContextSetGrayFillColor(ctx, 1, 1);
    cgp_t pos = {margem, base};
    CTFontDrawGlyphs(f, &g, &pos, 1, ctx);
    CGContextRelease(ctx);
    /* linhas da memória de cima para baixo; achar o retângulo aceso em coordenadas de baixo para cima */
    int x0 = W, x1 = -1, y0 = H, y1 = -1;
    for (int ym = 0; ym < H; ym++)
        for (int x = 0; x < W; x++)
            if (px[ym * W + x] >= 128) {
                int y = H - 1 - ym;
                if (x < x0) x0 = x; if (x > x1) x1 = x;
                if (y < y0) y0 = y; if (y > y1) y1 = y;
            }
    double avanco = celula ? celula : floor(adv.w + 0.5);
    if (x1 < 0) {                                  /* espaço: sem pixel, só o avanço */
        *(GLfloat *)&r->advance = (GLfloat)avanco;
        free(px);
        return r;
    }
    int w = x1 - x0 + 1, h = y1 - y0 + 1, bpr = (w + 7) / 8;
    u8 *bits = calloc((size_t)bpr * h, 1);
    if (!bits) { free(px); free(r); return 0; }
    for (int y = 0; y < h; y++)                    /* glBitmap: a primeira linha é a de baixo, bit mais alto à esquerda */
        for (int x = 0; x < w; x++)
            if (px[(H - 1 - (y0 + y)) * W + x0 + x] >= 128) bits[y * bpr + x / 8] |= (u8)(0x80 >> (x & 7));
    free(px);
    double desloc = celula ? floor((celula - (adv.w > 0 ? adv.w : celula)) / 2 + 0.5) : 0;
    *(GLsizei *)&r->width = w;
    *(GLsizei *)&r->height = h;
    *(GLfloat *)&r->xorig = (GLfloat)(margem - x0 - desloc);
    *(GLfloat *)&r->yorig = (GLfloat)(base - y0);
    *(GLfloat *)&r->advance = (GLfloat)avanco;
    r->bitmap = bits;
    return r;
}
static const BitmapFontRec *bitmap_pronta(void *font) {
    for (unsigned i = 0; i < sizeof g_bm / sizeof *g_bm; i++) {
        if ((void *)g_bm[i].rec != font) continue;
        if (!g_bm_pronta[i]) {
            g_bm_pronta[i] = 1;
            const BitmapFontRec *b = g_bm[i].rec;
            void *f = fonte_ct(g_bm[i].familia, g_bm[i].corpo);
            if (f) {
                double asc = CTFontGetAscent(f), desc = CTFontGetDescent(f);
                const BitmapCharRec **tab = (const BitmapCharRec **)b->ch;
                for (int k = 0; k < b->num_chars; k++) {
                    int c = b->first + k;
                    if (c < 32 || (c >= 127 && c < 160)) continue;      /* controle: o GLUT também não desenha */
                    tab[k] = rasterizar(f, (u16)c, g_bm[i].celula, asc, desc);
                }
                CFRelease(f);
            }
        }
        return g_bm[i].rec;
    }
    return 0;
}
static const BitmapCharRec *bitmap_char(void *font, int c) {
    const BitmapFontRec *b = bitmap_pronta(font);
    if (!b || c < b->first || c >= b->first + b->num_chars) return 0;
    return b->ch[c - b->first];
}
void glutBitmapCharacter(void *font, int character) {
    const BitmapCharRec *ch = bitmap_char(font, character);
    if (!ch) return;
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_UNPACK_SWAP_BYTES, 0);
    glPixelStorei(GL_UNPACK_LSB_FIRST, 0);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glBitmap(ch->width, ch->height, ch->xorig, ch->yorig, ch->advance, 0, ch->bitmap);
    glPopClientAttrib();
}
int glutBitmapWidth(void *font, int character) {
    const BitmapCharRec *ch = bitmap_char(font, character);
    return ch ? (int)ch->advance : 0;
}
int glutBitmapLength(void *font, const unsigned char *string) {
    int n = 0;
    if (!string) return 0;
    for (; *string; string++) {
        const BitmapCharRec *ch = bitmap_char(font, *string);
        if (ch) n += (int)ch->advance;
    }
    return n;
}

/* ================================================================ fontes de traço */
static StrokeCharRec tab_roman[128], tab_mono[128];
StrokeFontRec glutStrokeRoman = {"Roman", 128, tab_roman, 119.05f, -33.33f};
StrokeFontRec glutStrokeMonoRoman = {"Roman", 128, tab_mono, 119.05f, -33.33f};
static u8 g_tr_pronta[2];
#define MONO_AVANCO 104.76f

/* coleta dos contornos: cada subcaminho vira um traço (fechado repetindo o primeiro ponto) */
typedef struct {
    StrokeRec *tr; int ntr, cap_tr;
    CoordRec *pt; int npt, cap_pt;
    double esc, dx;
    cgp_t ini, cur;
    int aberto;
} coleta_t;
static void pt_add(coleta_t *c, double x, double y) {
    if (c->npt == c->cap_pt) {
        int n = c->cap_pt ? c->cap_pt * 2 : 64;
        CoordRec *p = realloc(c->pt, (size_t)n * sizeof *p);
        if (!p) return;
        c->pt = p; c->cap_pt = n;
    }
    c->pt[c->npt].x = (float)(x * c->esc + c->dx);
    c->pt[c->npt].y = (float)(y * c->esc);
    c->npt++;
    c->tr[c->ntr - 1].num_coords++;
}
static void tr_novo(coleta_t *c) {
    if (c->ntr == c->cap_tr) {
        int n = c->cap_tr ? c->cap_tr * 2 : 8;
        StrokeRec *t = realloc(c->tr, (size_t)n * sizeof *t);
        if (!t) return;
        c->tr = t; c->cap_tr = n;
    }
    c->tr[c->ntr].num_coords = 0;
    c->tr[c->ntr].coord = 0;
    c->ntr++;
}
static void fechar(coleta_t *c) {
    if (c->aberto && (c->cur.x != c->ini.x || c->cur.y != c->ini.y)) pt_add(c, c->ini.x, c->ini.y);
    c->aberto = 0;
}
static void elemento(void *info, const cgpe_t *e) {
    coleta_t *c = info;
    const cgp_t *p = e->points;
    switch (e->type) {
    case 0:                                          /* moveTo */
        fechar(c);
        tr_novo(c);
        c->ini = c->cur = p[0];
        c->aberto = 1;
        pt_add(c, p[0].x, p[0].y);
        break;
    case 1: pt_add(c, p[0].x, p[0].y); c->cur = p[0]; break;
    case 2:                                          /* quadrática em 6 segmentos */
        for (int i = 1; i <= 6; i++) {
            double t = i / 6.0, s = 1 - t;
            pt_add(c, s * s * c->cur.x + 2 * s * t * p[0].x + t * t * p[1].x, s * s * c->cur.y + 2 * s * t * p[0].y + t * t * p[1].y);
        }
        c->cur = p[1];
        break;
    case 3:                                          /* cúbica em 8 segmentos */
        for (int i = 1; i <= 8; i++) {
            double t = i / 8.0, s = 1 - t, a = s * s * s, b = 3 * s * s * t, d = 3 * s * t * t, e3 = t * t * t;
            pt_add(c, a * c->cur.x + b * p[0].x + d * p[1].x + e3 * p[2].x, a * c->cur.y + b * p[0].y + d * p[1].y + e3 * p[2].y);
        }
        c->cur = p[2];
        break;
    case 4: fechar(c); break;
    }
}
static void montar_traco(int mono) {
    StrokeCharRec *tab = mono ? tab_mono : tab_roman;
    void *f = fonte_ct(mono ? "Courier" : "Helvetica", 100);
    if (!f) return;
    double esc = 119.05 / CTFontGetAscent(f);
    for (int c = 32; c < 127; c++) {
        u16 cp = (u16)c, g = 0;
        cgs_t adv = {0, 0};
        if (!CTFontGetGlyphsForCharacters(f, &cp, &g, 1)) continue;
        CTFontGetAdvancesForGlyphs(f, 0, &g, &adv, 1);
        coleta_t col;
        memset(&col, 0, sizeof col);
        col.esc = esc;
        double largura = adv.w * esc;
        if (mono) col.dx = (MONO_AVANCO - largura) / 2;
        const void *path = CTFontCreatePathForGlyph(f, g, 0);
        if (path) {
            CGPathApply(path, &col, elemento);
            fechar(&col);
            CGPathRelease(path);
        }
        int k = 0;                                   /* liga cada traço ao seu trecho de pontos */
        for (int i = 0; i < col.ntr; i++) { col.tr[i].coord = col.pt + k; k += col.tr[i].num_coords; }
        tab[c].num_strokes = col.ntr;
        tab[c].stroke = col.tr;
        tab[c].right = mono ? MONO_AVANCO : (float)largura;
        tab[c].center = tab[c].right / 2;
    }
    CFRelease(f);
}
static const StrokeFontRec *traco_pronta(void *font) {
    int mono;
    if (font == (void *)&glutStrokeRoman) mono = 0;
    else if (font == (void *)&glutStrokeMonoRoman) mono = 1;
    else return 0;
    if (!g_tr_pronta[mono]) { g_tr_pronta[mono] = 1; montar_traco(mono); }
    return mono ? &glutStrokeMonoRoman : &glutStrokeRoman;
}
void glutStrokeCharacter(void *font, int character) {
    const StrokeFontRec *f = traco_pronta(font);
    if (!f || character < 0 || character >= f->num_chars) return;
    const StrokeCharRec *ch = &f->ch[character];
    for (int i = 0; i < ch->num_strokes; i++) {
        const StrokeRec *s = &ch->stroke[i];
        glBegin(GL_LINE_STRIP);
        for (int j = 0; j < s->num_coords; j++) glVertex2f(s->coord[j].x, s->coord[j].y);
        glEnd();
    }
    glTranslatef(ch->right, 0, 0);
}
int glutStrokeWidth(void *font, int character) {
    const StrokeFontRec *f = traco_pronta(font);
    if (!f || character < 0 || character >= f->num_chars) return 0;
    return (int)f->ch[character].right;
}
int glutStrokeLength(void *font, const unsigned char *string) {
    const StrokeFontRec *f = traco_pronta(font);
    float n = 0;
    if (!f || !string) return 0;
    for (; *string; string++)
        if (*string < f->num_chars) n += f->ch[*string].right;
    return (int)n;
}
