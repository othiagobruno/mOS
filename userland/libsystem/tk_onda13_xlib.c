/*
 * mOS libSystem — Tk 8.5 (onda 13): o Xlib do Tk do macOS sobre buffers de pixels.
 *   GCs (XCreateGC/XChangeGC/XSet*, Tk_GetGC com cache), Pixmaps, regiões, rasterização das primitivas
 *   (retas com largura/tracejado/pontas/junções, retângulos, polígonos par-ímpar e enrolamento, arcos e
 *   fatias, pontos), funções lógicas (GXcopy, GXxor, GXinvert...), estilos de preenchimento (sólido, stipple,
 *   stipple opaco, ladrilho), recortes por região e por bitmap, XCopyArea/XCopyPlane, XImage e TkPutImage,
 *   e as operações de janela do Xlib que o Tk chama.
 */
#include "tk_onda13_int.h"

/* GC estendido: a lista de tracejado e a máscara de recorte ficam depois do XGCValues */
typedef struct mos_tk13_gc {
    XGCValues v;
    int n_dash;
    unsigned char dash[16];
    TkpClipMask clip;
} mos_tk13_gc;
#define GCX(g) ((mos_tk13_gc *)(g))

unsigned int mos_tk13_pixel_rgb(unsigned long pixel) { return 0xff000000u | (unsigned int)(pixel & 0xffffff); }
static unsigned int valor_no_alvo(MacDrawable *md, unsigned long pixel) {
    if (md && (md->flags & MD_BITMAP)) return (unsigned int)(pixel & 1);
    return mos_tk13_pixel_rgb(pixel);
}

/* ================================================================ regiões */
mos_tk13_reg *mos_tk13_reg_nova(void) { return mos_tk13_alloc(sizeof(mos_tk13_reg)); }
static void reg_add(mos_tk13_reg *r, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (r->n == r->cap) {
        r->cap = r->cap ? r->cap * 2 : 8;
        r->r = realloc(r->r, sizeof(XRectangle) * (size_t)r->cap);
        if (!r->r) MOS_TK13_PANICO("Tk: sem memória para a região");
    }
    XRectangle *q = &r->r[r->n++];
    q->x = (short)x;
    q->y = (short)y;
    q->width = (unsigned short)w;
    q->height = (unsigned short)h;
}
void mos_tk13_reg_rect(mos_tk13_reg *r, int x, int y, int w, int h) {
    r->n = 0;
    reg_add(r, x, y, w, h);
}
static int reg_contem(const mos_tk13_reg *r, int x, int y) {
    for (int i = 0; i < r->n; i++) {
        const XRectangle *q = &r->r[i];
        if (x >= q->x && y >= q->y && x < q->x + q->width && y < q->y + q->height) return 1;
    }
    return 0;
}
static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void ordena(int *v, int n) {
    for (int i = 1; i < n; i++) {
        int t = v[i], j = i;
        while (j > 0 && cmp_int(&v[j - 1], &t) > 0) { v[j] = v[j - 1]; j--; }
        v[j] = t;
    }
}
static int unicos(int *v, int n) {
    ordena(v, n);
    int k = 0;
    for (int i = 0; i < n; i++)
        if (!k || v[k - 1] != v[i]) v[k++] = v[i];
    return k;
}
/* combina A e B na grade das arestas: op 0 união, 1 interseção, 2 A - B; resultado em faixas mescladas */
static void reg_op(const mos_tk13_reg *a, const mos_tk13_reg *b, mos_tk13_reg *saida, int op) {
    int na = a ? a->n : 0, nb = b ? b->n : 0;
    int nmax = 2 * (na + nb) + 2;
    int *xs = mos_tk13_alloc(sizeof(int) * (size_t)nmax), *ys = mos_tk13_alloc(sizeof(int) * (size_t)nmax);
    int nx = 0, ny = 0;
    for (int i = 0; i < na; i++) {
        xs[nx++] = a->r[i].x; xs[nx++] = a->r[i].x + a->r[i].width;
        ys[ny++] = a->r[i].y; ys[ny++] = a->r[i].y + a->r[i].height;
    }
    for (int i = 0; i < nb; i++) {
        xs[nx++] = b->r[i].x; xs[nx++] = b->r[i].x + b->r[i].width;
        ys[ny++] = b->r[i].y; ys[ny++] = b->r[i].y + b->r[i].height;
    }
    nx = unicos(xs, nx);
    ny = unicos(ys, ny);
    mos_tk13_reg res = {0, 0, 0};
    /* por faixa horizontal, os trechos que ficam; faixas iguais seguidas se fundem */
    int prev_ini = -1, prev_n = 0;
    for (int j = 0; j + 1 < ny; j++) {
        int y0 = ys[j], y1 = ys[j + 1];
        int ini = res.n;
        for (int i = 0; i + 1 < nx;) {
            int cx = xs[i], cy = y0;
            int ina = a && reg_contem(a, cx, cy), inb = b && reg_contem(b, cx, cy);
            int fica = op == 0 ? (ina || inb) : op == 1 ? (ina && inb) : (ina && !inb);
            if (!fica) { i++; continue; }
            int k = i + 1;
            while (k + 1 < nx) {
                int ina2 = a && reg_contem(a, xs[k], cy), inb2 = b && reg_contem(b, xs[k], cy);
                int f2 = op == 0 ? (ina2 || inb2) : op == 1 ? (ina2 && inb2) : (ina2 && !inb2);
                if (!f2) break;
                k++;
            }
            reg_add(&res, cx, y0, xs[k] - cx, y1 - y0);
            i = k;
        }
        int n = res.n - ini;
        /* funde com a faixa anterior se os trechos são os mesmos e as faixas se tocam */
        if (prev_ini >= 0 && n == prev_n && n > 0 && res.r[prev_ini].y + res.r[prev_ini].height == y0) {
            int igual = 1;
            for (int t = 0; t < n; t++)
                if (res.r[prev_ini + t].x != res.r[ini + t].x || res.r[prev_ini + t].width != res.r[ini + t].width) igual = 0;
            if (igual) {
                for (int t = 0; t < n; t++) res.r[prev_ini + t].height = (unsigned short)(res.r[prev_ini + t].height + (y1 - y0));
                res.n = ini;
                continue;
            }
        }
        if (n > 0) {
            prev_ini = ini;
            prev_n = n;
        } else prev_ini = -1;
    }
    free(xs);
    free(ys);
    free(saida->r);
    *saida = res;
}
TkRegion TkCreateRegion(void) { return (TkRegion)mos_tk13_reg_nova(); }
void TkDestroyRegion(TkRegion rgn) {
    if (!rgn) return;
    free(rgn->r);
    free(rgn);
}
void TkClipBox(TkRegion rgn, XRectangle *rect_return) {
    if (!rgn || rgn->n == 0) {
        rect_return->x = rect_return->y = 0;
        rect_return->width = rect_return->height = 0;
        return;
    }
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
    for (int i = 0; i < rgn->n; i++) {
        XRectangle *q = &rgn->r[i];
        if (q->x < x0) x0 = q->x;
        if (q->y < y0) y0 = q->y;
        if (q->x + q->width > x1) x1 = q->x + q->width;
        if (q->y + q->height > y1) y1 = q->y + q->height;
    }
    rect_return->x = (short)x0;
    rect_return->y = (short)y0;
    rect_return->width = (unsigned short)(x1 - x0);
    rect_return->height = (unsigned short)(y1 - y0);
}
void TkIntersectRegion(TkRegion sra, TkRegion srcb, TkRegion dr_return) { reg_op(sra, srcb, dr_return, 1); }
void TkSubtractRegion(TkRegion sra, TkRegion srcb, TkRegion dr_return) { reg_op(sra, srcb, dr_return, 2); }
void TkUnionRectWithRegion(XRectangle *rect, TkRegion src, TkRegion dr_return) {
    mos_tk13_reg t = {0, 0, 0};
    reg_add(&t, rect->x, rect->y, rect->width, rect->height);
    reg_op(src, &t, dr_return, 0);
    free(t.r);
}
int TkRectInRegion(TkRegion rgn, int x, int y, unsigned int width, unsigned int height) {
    if (!rgn || !width || !height) return RectangleOut;
    mos_tk13_reg t = {0, 0, 0}, i = {0, 0, 0};
    reg_add(&t, x, y, (int)width, (int)height);
    reg_op(rgn, &t, &i, 1);
    long area = 0;
    for (int k = 0; k < i.n; k++) area += (long)i.r[k].width * i.r[k].height;
    free(t.r);
    free(i.r);
    if (area == 0) return RectangleOut;
    return area == (long)width * (long)height ? RectangleIn : RectanglePart;
}

/* ================================================================ GC */
GC XCreateGC(Display *display, Drawable d, unsigned long valuemask, XGCValues *values) {
    (void)d;
    mos_tk13_gc *g = mos_tk13_alloc(sizeof *g);
    g->v.function = GXcopy;
    g->v.plane_mask = ~0ul;
    g->v.foreground = 0;
    g->v.background = 0xffffff;
    g->v.line_width = 0;
    g->v.line_style = LineSolid;
    g->v.cap_style = CapButt;
    g->v.join_style = JoinMiter;
    g->v.fill_style = FillSolid;
    g->v.fill_rule = EvenOddRule;
    g->v.arc_mode = ArcPieSlice;
    g->v.tile = None;
    g->v.stipple = None;
    g->v.font = None;
    g->v.subwindow_mode = ClipByChildren;
    g->v.graphics_exposures = True;
    g->v.clip_mask = None;
    g->v.dash_offset = 0;
    g->v.dashes = 4;
    g->n_dash = 1;
    g->dash[0] = 4;
    XChangeGC(display, &g->v, valuemask, values);
    if (display) display->request++;
    return &g->v;
}
void XChangeGC(Display *d, GC gc, unsigned long mask, XGCValues *v) {
    (void)d;
    if (!v) return;
    if (mask & GCFunction) gc->function = v->function;
    if (mask & GCPlaneMask) gc->plane_mask = v->plane_mask;
    if (mask & GCForeground) gc->foreground = v->foreground;
    if (mask & GCBackground) gc->background = v->background;
    if (mask & GCLineWidth) gc->line_width = v->line_width;
    if (mask & GCLineStyle) gc->line_style = v->line_style;
    if (mask & GCCapStyle) gc->cap_style = v->cap_style;
    if (mask & GCJoinStyle) gc->join_style = v->join_style;
    if (mask & GCFillStyle) gc->fill_style = v->fill_style;
    if (mask & GCFillRule) gc->fill_rule = v->fill_rule;
    if (mask & GCArcMode) gc->arc_mode = v->arc_mode;
    if (mask & GCTile) gc->tile = v->tile;
    if (mask & GCStipple) gc->stipple = v->stipple;
    if (mask & GCTileStipXOrigin) gc->ts_x_origin = v->ts_x_origin;
    if (mask & GCTileStipYOrigin) gc->ts_y_origin = v->ts_y_origin;
    if (mask & GCFont) gc->font = v->font;
    if (mask & GCSubwindowMode) gc->subwindow_mode = v->subwindow_mode;
    if (mask & GCGraphicsExposures) gc->graphics_exposures = v->graphics_exposures;
    if (mask & GCClipXOrigin) gc->clip_x_origin = v->clip_x_origin;
    if (mask & GCClipYOrigin) gc->clip_y_origin = v->clip_y_origin;
    if (mask & GCClipMask) XSetClipMask(d, gc, v->clip_mask);
    if (mask & GCDashOffset) gc->dash_offset = v->dash_offset;
    if (mask & GCDashList) {
        gc->dashes = v->dashes;
        GCX(gc)->n_dash = 1;
        GCX(gc)->dash[0] = (unsigned char)v->dashes;
    }
}
void XFreeGC(Display *display, GC gc) {
    (void)display;
    if (gc) free(GCX(gc));
}
GContext XGContextFromGC(GC g) { return (GContext)(uintptr_t)g; }
void XSetForeground(Display *display, GC gc, unsigned long foreground) { (void)display; gc->foreground = foreground; }
void XSetBackground(Display *display, GC gc, unsigned long foreground) { (void)display; gc->background = foreground; }
void XSetFunction(Display *display, GC gc, int function) { (void)display; gc->function = function; }
void XSetFillRule(Display *display, GC gc, int fill_rule) { (void)display; gc->fill_rule = fill_rule; }
void XSetFillStyle(Display *display, GC gc, int fill_style) { (void)display; gc->fill_style = fill_style; }
void XSetArcMode(Display *display, GC gc, int arc_mode) { (void)display; gc->arc_mode = arc_mode; }
void XSetFont(Display *display, GC gc, Font font) { (void)display; gc->font = font; }
void XSetStipple(Display *display, GC gc, Pixmap stipple) { (void)display; gc->stipple = stipple; }
void XSetTSOrigin(Display *display, GC gc, int x, int y) {
    (void)display;
    gc->ts_x_origin = x;
    gc->ts_y_origin = y;
}
void XSetLineAttributes(Display *display, GC gc, unsigned int line_width, int line_style, int cap_style,
                        int join_style) {
    (void)display;
    gc->line_width = (int)line_width;
    gc->line_style = line_style;
    gc->cap_style = cap_style;
    gc->join_style = join_style;
}
void XSetDashes(Display *display, GC gc, int dash_offset, const char *dash_list, int n) {
    (void)display;
    mos_tk13_gc *g = GCX(gc);
    if (n > (int)sizeof g->dash) n = (int)sizeof g->dash;
    g->n_dash = n > 0 ? n : 1;
    for (int i = 0; i < g->n_dash; i++) g->dash[i] = (unsigned char)(n > 0 ? dash_list[i] : 4);
    if (g->n_dash & 1 && g->n_dash < (int)sizeof g->dash / 2) {
        /* lista ímpar repete-se para completar ligado/desligado, como no X */
        for (int i = 0; i < n; i++) g->dash[n + i] = g->dash[i];
        g->n_dash = 2 * n;
    }
    gc->dash_offset = dash_offset;
    gc->dashes = (char)g->dash[0];
}
void XSetClipMask(Display *display, GC gc, Pixmap pixmap) {
    (void)display;
    mos_tk13_gc *g = GCX(gc);
    if (pixmap == None) {
        gc->clip_mask = None;
        return;
    }
    g->clip.type = TKP_CLIP_PIXMAP;
    g->clip.value.pixmap = pixmap;
    gc->clip_mask = (Pixmap)(uintptr_t)&g->clip;
}
void XSetClipOrigin(Display *display, GC gc, int clip_x_origin, int clip_y_origin) {
    (void)display;
    gc->clip_x_origin = clip_x_origin;
    gc->clip_y_origin = clip_y_origin;
}
void TkSetRegion(Display *display, GC gc, TkRegion rgn) {
    (void)display;
    mos_tk13_gc *g = GCX(gc);
    if (!rgn) {
        gc->clip_mask = None;
        return;
    }
    g->clip.type = TKP_CLIP_REGION;
    g->clip.value.region = rgn;
    gc->clip_mask = (Pixmap)(uintptr_t)&g->clip;
}

/* cache de GCs compartilhados (Tk_GetGC) */
typedef struct gc_cache {
    XGCValues v;
    unsigned long mask;
    Display *display;
    int screen, depth;
    GC gc;
    int refs;
    struct gc_cache *prox;
} gc_cache;
static gc_cache *cache_gc;
static void normaliza(XGCValues *v, unsigned long mask, XGCValues *saida) {
    memset(saida, 0, sizeof *saida);
    XGCValues pad;
    memset(&pad, 0, sizeof pad);
    pad.function = GXcopy;
    pad.plane_mask = ~0ul;
    pad.background = 0xffffff;
    pad.fill_rule = EvenOddRule;
    pad.arc_mode = ArcPieSlice;
    pad.join_style = JoinMiter;
    pad.graphics_exposures = True;
    pad.dashes = 4;
    *saida = pad;
    if (mask & GCFunction) saida->function = v->function;
    if (mask & GCPlaneMask) saida->plane_mask = v->plane_mask;
    if (mask & GCForeground) saida->foreground = v->foreground;
    if (mask & GCBackground) saida->background = v->background;
    if (mask & GCLineWidth) saida->line_width = v->line_width;
    if (mask & GCLineStyle) saida->line_style = v->line_style;
    if (mask & GCCapStyle) saida->cap_style = v->cap_style;
    if (mask & GCJoinStyle) saida->join_style = v->join_style;
    if (mask & GCFillStyle) saida->fill_style = v->fill_style;
    if (mask & GCFillRule) saida->fill_rule = v->fill_rule;
    if (mask & GCArcMode) saida->arc_mode = v->arc_mode;
    if (mask & GCTile) saida->tile = v->tile;
    if (mask & GCStipple) saida->stipple = v->stipple;
    if (mask & GCTileStipXOrigin) saida->ts_x_origin = v->ts_x_origin;
    if (mask & GCTileStipYOrigin) saida->ts_y_origin = v->ts_y_origin;
    if (mask & GCFont) saida->font = v->font;
    if (mask & GCSubwindowMode) saida->subwindow_mode = v->subwindow_mode;
    if (mask & GCGraphicsExposures) saida->graphics_exposures = v->graphics_exposures;
    if (mask & GCClipXOrigin) saida->clip_x_origin = v->clip_x_origin;
    if (mask & GCClipYOrigin) saida->clip_y_origin = v->clip_y_origin;
    if (mask & GCClipMask) saida->clip_mask = v->clip_mask;
    if (mask & GCDashOffset) saida->dash_offset = v->dash_offset;
    if (mask & GCDashList) saida->dashes = v->dashes;
}
GC Tk_GetGC(Tk_Window tkwin, unsigned long valueMask, XGCValues *valuePtr) {
    XGCValues n;
    normaliza(valuePtr, valueMask, &n);
    TkWindow *w = TKW(tkwin);
    for (gc_cache *c = cache_gc; c; c = c->prox)
        if (c->display == w->display && c->screen == w->screenNum && c->depth == w->depth && c->mask == valueMask
            && !memcmp(&c->v, &n, sizeof n)) {
            c->refs++;
            return c->gc;
        }
    gc_cache *c = mos_tk13_alloc(sizeof *c);
    c->v = n;
    c->mask = valueMask;
    c->display = w->display;
    c->screen = w->screenNum;
    c->depth = w->depth;
    c->gc = XCreateGC(w->display, w->window, valueMask, valuePtr);
    c->refs = 1;
    c->prox = cache_gc;
    cache_gc = c;
    return c->gc;
}
void Tk_FreeGC(Display *display, GC gc) {
    for (gc_cache **pp = &cache_gc; *pp; pp = &(*pp)->prox)
        if ((*pp)->gc == gc) {
            gc_cache *c = *pp;
            if (--c->refs <= 0) {
                *pp = c->prox;
                XFreeGC(display, c->gc);
                free(c);
            }
            return;
        }
    Tcl_Panic("Tk_FreeGC received unknown gc argument");
}
void TkGCCleanup(TkDisplay *dispPtr) {
    for (gc_cache **pp = &cache_gc; *pp;) {
        gc_cache *c = *pp;
        if (c->display == dispPtr->display) {
            *pp = c->prox;
            XFreeGC(c->display, c->gc);
            free(c);
        } else pp = &c->prox;
    }
}

/* ================================================================ Pixmaps */
Pixmap Tk_GetPixmap(Display *display, Drawable d, int width, int height, int depth) {
    (void)d;
    MacDrawable *md = mos_tk13_alloc(sizeof(MacDrawable));
    md->flags = MD_PIXMAP | (depth == 1 ? MD_BITMAP : 0);
    md->depth = depth;
    md->toplevel = md;
    md->refs = 1;
    mos_tk13_md_redimensiona(md, width, height);
    /* bitmap nasce zerado; colorido nasce preto opaco */
    if (!(md->flags & MD_BITMAP))
        for (long i = 0; i < (long)md->w * md->h; i++) md->pix[i] = 0xff000000u;
    else memset(md->pix, 0, (size_t)md->w * (size_t)md->h * 4);
    if (display) display->request++;
    return (Pixmap)(uintptr_t)md;
}
void Tk_FreePixmap(Display *display, Pixmap pixmap) {
    (void)display;
    MacDrawable *md = mos_tk13_md(pixmap);
    if (!md || !(md->flags & MD_PIXMAP)) return;
    mos_tk13_cg_solta(md);
    free(md->pix);
    free(md);
}
Pixmap XCreateBitmapFromData(Display *display, Drawable d, const char *data, unsigned int width, unsigned int height) {
    Pixmap p = Tk_GetPixmap(display, d, (int)width, (int)height, 1);
    MacDrawable *md = mos_tk13_md(p);
    int bpl = (int)(width + 7) / 8;
    for (unsigned y = 0; y < height; y++)
        for (unsigned x = 0; x < width; x++)
            md->pix[y * width + x] = ((unsigned char)data[y * (unsigned)bpl + x / 8] >> (x & 7)) & 1;
    return p;
}

/* ================================================================ alvo de desenho */
int mos_tk13_alvo_de(Drawable d, GC gc, mos_tk13_alvo *a) {
    memset(a, 0, sizeof *a);
    MacDrawable *md = mos_tk13_md(d);
    if (!md) return 0;
    if (md->winPtr && !md->toplevel) {
        /* janela ainda sem topo com buffer (filha de topo não mapeado): nada a desenhar */
        return 0;
    }
    if (!mos_tk13_md_buffer(md, &a->pix, &a->w, &a->h, &a->ox, &a->oy, &a->vis)) return 0;
    a->stride = a->w;
    a->md = md;
    a->gc = gc;
    if (gc && gc->clip_mask != None) {
        TkpClipMask *cm = (TkpClipMask *)(uintptr_t)gc->clip_mask;
        a->clip_x = gc->clip_x_origin;
        a->clip_y = gc->clip_y_origin;
        if (cm->type == TKP_CLIP_REGION) a->clip = cm->value.region;
        else a->clip_bitmap = mos_tk13_md(cm->value.pixmap);
    }
    if (a->vis.width == 0 || a->vis.height == 0) return 0;
    return 1;
}
int mos_tk13_visivel(mos_tk13_alvo *a, int x, int y) {
    int bx = x + a->ox, by = y + a->oy;
    if (bx < a->vis.x || by < a->vis.y || bx >= a->vis.x + a->vis.width || by >= a->vis.y + a->vis.height) return 0;
    if (a->clip && !reg_contem(a->clip, x - a->clip_x, y - a->clip_y)) return 0;
    if (a->clip_bitmap) {
        int cx = x - a->clip_x, cy = y - a->clip_y;
        MacDrawable *b = a->clip_bitmap;
        if (cx < 0 || cy < 0 || cx >= b->w || cy >= b->h || !b->pix[cy * b->w + cx]) return 0;
    }
    return 1;
}
static unsigned int combina(int funcao, unsigned int src, unsigned int dst, int bitmap) {
    unsigned int m = bitmap ? 1u : 0xffffffu, s = src & m, d = dst & m, r;
    switch (funcao) {
    case GXclear: r = 0; break;
    case GXand: r = s & d; break;
    case GXandReverse: r = s & ~d; break;
    case GXcopy: r = s; break;
    case GXandInverted: r = ~s & d; break;
    case GXnoop: r = d; break;
    case GXxor: r = s ^ d; break;
    case GXor: r = s | d; break;
    case GXnor: r = ~(s | d); break;
    case GXequiv: r = ~s ^ d; break;
    case GXinvert: r = ~d; break;
    case GXorReverse: r = s | ~d; break;
    case GXcopyInverted: r = ~s; break;
    case GXorInverted: r = ~s | d; break;
    case GXnand: r = ~(s & d); break;
    case GXset: r = ~0u; break;
    default: r = s; break;
    }
    r &= m;
    return bitmap ? r : (0xff000000u | r);
}
static void escreve(mos_tk13_alvo *a, int x, int y, unsigned int v) {
    unsigned int *p = &a->pix[(size_t)(y + a->oy) * a->stride + (x + a->ox)];
    int bm = a->md && (a->md->flags & MD_BITMAP) ? 1 : 0;
    int f = a->gc ? a->gc->function : GXcopy;
    *p = f == GXcopy ? v : combina(f, v, *p, bm);
}
void mos_tk13_ponto(mos_tk13_alvo *a, int x, int y, unsigned int cor) {
    if (!mos_tk13_visivel(a, x, y)) return;
    escreve(a, x, y, cor);
}
/* cor de origem em (x, y) segundo o estilo de preenchimento; 0 se o pixel não é pintado */
static int fonte_pixel(mos_tk13_alvo *a, int x, int y, unsigned int *v) {
    GC gc = a->gc;
    if (!gc) {
        *v = 0xff000000u;
        return 1;
    }
    switch (gc->fill_style) {
    case FillStippled:
    case FillOpaqueStippled: {
        MacDrawable *s = mos_tk13_md(gc->stipple);
        int bit = 1;
        if (s && s->pix && s->w > 0 && s->h > 0) {
            int sx = ((x - gc->ts_x_origin) % s->w + s->w) % s->w, sy = ((y - gc->ts_y_origin) % s->h + s->h) % s->h;
            bit = s->pix[sy * s->w + sx] != 0;
        }
        if (bit) *v = valor_no_alvo(a->md, gc->foreground);
        else if (gc->fill_style == FillOpaqueStippled) *v = valor_no_alvo(a->md, gc->background);
        else return 0;
        return 1;
    }
    case FillTiled: {
        MacDrawable *t = mos_tk13_md(gc->tile);
        if (t && t->pix && t->w > 0 && t->h > 0) {
            int sx = ((x - gc->ts_x_origin) % t->w + t->w) % t->w, sy = ((y - gc->ts_y_origin) % t->h + t->h) % t->h;
            unsigned int c = t->pix[sy * t->w + sx];
            if (t->flags & MD_BITMAP) c = valor_no_alvo(a->md, c ? gc->foreground : gc->background);
            *v = c;
            return 1;
        }
        *v = valor_no_alvo(a->md, gc->foreground);
        return 1;
    }
    default:
        *v = valor_no_alvo(a->md, gc->foreground);
        return 1;
    }
}
/* texto antisserrilhado: mistura a cor do GC pela cobertura; com outra função, stipple ou bitmap vale o limiar */
void mos_tk13_ponto_alfa(mos_tk13_alvo *a, int x, int y, int alfa) {
    if (!mos_tk13_visivel(a, x, y)) return;
    GC gc = a->gc;
    int simples = (!gc || (gc->function == GXcopy && gc->fill_style == FillSolid)) && !(a->md && (a->md->flags & MD_BITMAP));
    if (!simples || alfa >= 255) {
        unsigned int v;
        if (alfa >= 128 && fonte_pixel(a, x, y, &v)) escreve(a, x, y, v);
        return;
    }
    unsigned int src = valor_no_alvo(a->md, gc ? gc->foreground : 0);
    unsigned int *p = &a->pix[(size_t)(y + a->oy) * a->stride + (x + a->ox)], d = *p, r = 0xff000000u;
    for (int s = 0; s <= 16; s += 8) {
        unsigned int cs = src >> s & 0xff, cd = d >> s & 0xff;
        r |= ((cs * (unsigned)alfa + cd * (unsigned)(255 - alfa) + 127) / 255) << s;
    }
    *p = r;
}
void mos_tk13_span(mos_tk13_alvo *a, int x0, int x1, int y) {
    /* recorte rápido pela área visível */
    int vx0 = a->vis.x - a->ox, vx1 = a->vis.x + a->vis.width - a->ox;
    int vy0 = a->vis.y - a->oy, vy1 = a->vis.y + a->vis.height - a->oy;
    if (y < vy0 || y >= vy1) return;
    if (x0 < vx0) x0 = vx0;
    if (x1 > vx1) x1 = vx1;
    int simples = !a->clip && !a->clip_bitmap;
    for (int x = x0; x < x1; x++) {
        if (!simples && !mos_tk13_visivel(a, x, y)) continue;
        unsigned int v;
        if (fonte_pixel(a, x, y, &v)) escreve(a, x, y, v);
    }
    mos_tk13_md_sujo(a->md);
}
void mos_tk13_retangulo(mos_tk13_alvo *a, int x, int y, int w, int h) {
    for (int j = 0; j < h; j++) mos_tk13_span(a, x, x + w, y + j);
}

/* polígono por varredura: pixel pintado se o centro está dentro (par-ímpar ou enrolamento) */
void mos_tk13_poligono(mos_tk13_alvo *a, const double *xy, int n, int regra) {
    if (n < 3) return;
    double ymin = xy[1], ymax = xy[1];
    for (int i = 1; i < n; i++) {
        if (xy[2 * i + 1] < ymin) ymin = xy[2 * i + 1];
        if (xy[2 * i + 1] > ymax) ymax = xy[2 * i + 1];
    }
    int y0 = (int)floor(ymin), y1 = (int)ceil(ymax);
    int vy0 = a->vis.y - a->oy, vy1 = a->vis.y + a->vis.height - a->oy;
    if (y0 < vy0) y0 = vy0;
    if (y1 > vy1) y1 = vy1;
    double *xs = mos_tk13_alloc(sizeof(double) * (size_t)n);
    int *dir = mos_tk13_alloc(sizeof(int) * (size_t)n);
    for (int y = y0; y < y1; y++) {
        double cy = y + 0.5;
        int k = 0;
        for (int i = 0; i < n; i++) {
            double ax = xy[2 * i], ay = xy[2 * i + 1];
            double bx = xy[2 * ((i + 1) % n)], by = xy[2 * ((i + 1) % n) + 1];
            if (ay == by) continue;
            int sobe = ay < by;
            double lo = sobe ? ay : by, hi = sobe ? by : ay;
            if (cy < lo || cy >= hi) continue;
            xs[k] = ax + (cy - ay) * (bx - ax) / (by - ay);
            dir[k] = sobe ? 1 : -1;
            k++;
        }
        /* ordena as interseções */
        for (int i = 1; i < k; i++) {
            double t = xs[i];
            int td = dir[i], j = i;
            while (j > 0 && xs[j - 1] > t) { xs[j] = xs[j - 1]; dir[j] = dir[j - 1]; j--; }
            xs[j] = t;
            dir[j] = td;
        }
        if (regra == WindingRule) {
            int soma = 0;
            for (int i = 0; i + 1 < k; i++) {
                soma += dir[i];
                if (soma != 0) {
                    int px0 = (int)ceil(xs[i] - 0.5), px1 = (int)ceil(xs[i + 1] - 0.5);
                    if (px1 > px0) mos_tk13_span(a, px0, px1, y);
                }
            }
        } else {
            for (int i = 0; i + 1 < k; i += 2) {
                int px0 = (int)ceil(xs[i] - 0.5), px1 = (int)ceil(xs[i + 1] - 0.5);
                if (px1 > px0) mos_tk13_span(a, px0, px1, y);
            }
        }
    }
    free(xs);
    free(dir);
}

/* ================================================================ retas */
typedef struct tracejado {
    mos_tk13_gc *g;
    int idx, resta, ligado;
} tracejado;
static void tracejado_ini(tracejado *t, GC gc) {
    t->g = GCX(gc);
    t->idx = 0;
    t->ligado = 1;
    t->resta = t->g->dash[0] ? t->g->dash[0] : 1;
    /* desloca pelo dash_offset */
    int off = gc->dash_offset;
    while (off-- > 0) {
        if (--t->resta <= 0) {
            t->idx = (t->idx + 1) % t->g->n_dash;
            t->resta = t->g->dash[t->idx] ? t->g->dash[t->idx] : 1;
            t->ligado = !t->ligado;
        }
    }
}
static int tracejado_passo(tracejado *t) {
    int lig = t->ligado;
    if (--t->resta <= 0) {
        t->idx = (t->idx + 1) % t->g->n_dash;
        t->resta = t->g->dash[t->idx] ? t->g->dash[t->idx] : 1;
        t->ligado = !t->ligado;
    }
    return lig;
}
/* reta fina (largura 0/1): Bresenham, sem o último ponto (como o X faz em XDrawLines encadeado) */
static void reta_fina(mos_tk13_alvo *a, int x0, int y0, int x1, int y1, int ultimo, tracejado *t) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int e = dx + dy;
    GC gc = a->gc;
    for (;;) {
        if (x0 == x1 && y0 == y1 && !ultimo) break;
        int pinta = 1;
        unsigned int cor = 0;
        if (t && gc && gc->line_style != LineSolid) {
            int lig = tracejado_passo(t);
            if (!lig) {
                if (gc->line_style == LineDoubleDash) cor = valor_no_alvo(a->md, gc->background);
                else pinta = 0;
            }
            if (pinta && lig) pinta = 2;
        } else pinta = 2;
        if (pinta == 2) mos_tk13_span(a, x0, x0 + 1, y0);
        else if (pinta == 1) mos_tk13_ponto(a, x0, y0, cor);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void disco(mos_tk13_alvo *a, double cx, double cy, double r) {
    int y0 = (int)floor(cy - r), y1 = (int)ceil(cy + r);
    for (int y = y0; y <= y1; y++) {
        double dy = y + 0.5 - cy;
        if (dy * dy > r * r) continue;
        double dx = sqrt(r * r - dy * dy);
        int px0 = (int)ceil(cx - dx - 0.5), px1 = (int)ceil(cx + dx - 0.5);
        if (px1 > px0) mos_tk13_span(a, px0, px1, y);
    }
}
static void reta_grossa(mos_tk13_alvo *a, double x0, double y0, double x1, double y1, int pontas) {
    double lw = a->gc->line_width;
    double dx = x1 - x0, dy = y1 - y0, len = hypot(dx, dy);
    if (len == 0) {
        if (a->gc->cap_style == CapRound) disco(a, x0 + 0.5, y0 + 0.5, lw / 2);
        else if (a->gc->cap_style == CapProjecting) {
            double q[8] = {x0 + 0.5 - lw / 2, y0 + 0.5 - lw / 2, x0 + 0.5 + lw / 2, y0 + 0.5 - lw / 2,
                           x0 + 0.5 + lw / 2, y0 + 0.5 + lw / 2, x0 + 0.5 - lw / 2, y0 + 0.5 + lw / 2};
            mos_tk13_poligono(a, q, 4, WindingRule);
        }
        return;
    }
    double ux = dx / len, uy = dy / len, nx = -uy * lw / 2, ny = ux * lw / 2;
    double ax = x0 + 0.5, ay = y0 + 0.5, bx = x1 + 0.5, by = y1 + 0.5;
    if ((pontas & 1) && a->gc->cap_style == CapProjecting) { ax -= ux * lw / 2; ay -= uy * lw / 2; }
    if ((pontas & 2) && a->gc->cap_style == CapProjecting) { bx += ux * lw / 2; by += uy * lw / 2; }
    double q[8] = {ax + nx, ay + ny, bx + nx, by + ny, bx - nx, by - ny, ax - nx, ay - ny};
    mos_tk13_poligono(a, q, 4, WindingRule);
    if (a->gc->cap_style == CapRound) {
        if (pontas & 1) disco(a, x0 + 0.5, y0 + 0.5, lw / 2);
        if (pontas & 2) disco(a, x1 + 0.5, y1 + 0.5, lw / 2);
    }
}
/* reta grossa tracejada: corta o segmento nos trechos ligados */
static void reta_grossa_tracejada(mos_tk13_alvo *a, double x0, double y0, double x1, double y1, tracejado *t) {
    double len = hypot(x1 - x0, y1 - y0);
    if (len == 0) return;
    double ux = (x1 - x0) / len, uy = (y1 - y0) / len, pos = 0;
    unsigned long fg = a->gc->foreground;
    while (pos < len) {
        double passo = t->resta;
        if (pos + passo > len) passo = len - pos;
        int lig = t->ligado;
        if (lig || a->gc->line_style == LineDoubleDash) {
            if (!lig) a->gc->foreground = a->gc->background;
            reta_grossa(a, x0 + ux * pos, y0 + uy * pos, x0 + ux * (pos + passo), y0 + uy * (pos + passo), 3);
            a->gc->foreground = fg;
        }
        t->resta -= (int)(passo + 0.5);
        if (t->resta <= 0) {
            t->idx = (t->idx + 1) % t->g->n_dash;
            t->resta = t->g->dash[t->idx] ? t->g->dash[t->idx] : 1;
            t->ligado = !t->ligado;
        }
        pos += passo > 0 ? passo : 1;
    }
}
/* junção entre dois segmentos grossos em (x, y) */
static void juncao(mos_tk13_alvo *a, double px, double py, double x, double y, double qx, double qy) {
    double lw = a->gc->line_width;
    if (a->gc->join_style == JoinRound) {
        disco(a, x + 0.5, y + 0.5, lw / 2);
        return;
    }
    double l1 = hypot(x - px, y - py), l2 = hypot(qx - x, qy - y);
    if (l1 == 0 || l2 == 0) return;
    double n1x = -(y - py) / l1 * lw / 2, n1y = (x - px) / l1 * lw / 2;
    double n2x = -(qy - y) / l2 * lw / 2, n2y = (qx - x) / l2 * lw / 2;
    double cx = x + 0.5, cy = y + 0.5;
    double cruz = (x - px) * (qy - y) - (y - py) * (qx - x);
    double s = cruz > 0 ? -1 : 1;   /* lado de fora da curva */
    double ax = cx + s * n1x, ay = cy + s * n1y, bx = cx + s * n2x, by = cy + s * n2y;
    if (a->gc->join_style == JoinMiter) {
        /* ponta do esquadro: interseção das bordas de fora (limite de 11 graus, como no X) */
        double d1x = (x - px) / l1, d1y = (y - py) / l1, d2x = (qx - x) / l2, d2y = (qy - y) / l2;
        double den = d1x * d2y - d1y * d2x;
        double cosang = -(d1x * d2x + d1y * d2y);
        if (den != 0 && cosang < 0.98) {
            double t = ((bx - ax) * d2y - (by - ay) * d2x) / den;
            double mx = ax + d1x * t, my = ay + d1y * t;
            double q[8] = {cx, cy, ax, ay, mx, my, bx, by};
            mos_tk13_poligono(a, q, 4, WindingRule);
            return;
        }
    }
    double q[6] = {cx, cy, ax, ay, bx, by};
    mos_tk13_poligono(a, q, 3, WindingRule);
}
static void linhas(mos_tk13_alvo *a, const int *xy, int n, int fechada) {
    GC gc = a->gc;
    tracejado t;
    tracejado_ini(&t, gc);
    if (gc->line_width <= 1) {
        for (int i = 0; i + 1 < n; i++)
            reta_fina(a, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], i + 2 == n && !fechada, &t);
        return;
    }
    for (int i = 0; i + 1 < n; i++) {
        int pontas = (i == 0 && !fechada ? 1 : 0) | (i + 2 == n && !fechada ? 2 : 0);
        if (gc->line_style != LineSolid)
            reta_grossa_tracejada(a, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], &t);
        else {
            int cap = gc->cap_style;
            if (!pontas && cap == CapRound) gc->cap_style = CapButt;
            reta_grossa(a, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], pontas);
            gc->cap_style = cap;
        }
        if (i + 2 < n) juncao(a, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], xy[2 * i + 4], xy[2 * i + 5]);
    }
    if (fechada && n > 2) {
        juncao(a, xy[2 * (n - 2)], xy[2 * (n - 2) + 1], xy[2 * (n - 1)], xy[2 * (n - 1) + 1], xy[2], xy[3]);
    }
}
void XDrawLine(Display *d, Drawable dr, GC g, int x1, int y1, int x2, int y2) {
    (void)d;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(dr, g, &a)) return;
    int xy[4] = {x1, y1, x2, y2};
    linhas(&a, xy, 2, 0);
}
void XDrawLines(Display *d, Drawable dr, GC g, XPoint *pts, int n, int modo) {
    (void)d;
    mos_tk13_alvo a;
    if (n < 1 || !mos_tk13_alvo_de(dr, g, &a)) return;
    int *xy = mos_tk13_alloc(sizeof(int) * 2 * (size_t)n);
    int x = 0, y = 0;
    for (int i = 0; i < n; i++) {
        if (modo == CoordModePrevious && i > 0) { x += pts[i].x; y += pts[i].y; }
        else { x = pts[i].x; y = pts[i].y; }
        xy[2 * i] = x;
        xy[2 * i + 1] = y;
    }
    int fechada = n > 2 && xy[0] == xy[2 * (n - 1)] && xy[1] == xy[2 * (n - 1) + 1];
    if (n == 1) mos_tk13_span(&a, x, x + 1, y);
    else linhas(&a, xy, n, fechada);
    free(xy);
}
void XDrawSegments(Display *display, Drawable d, GC gc, XSegment *s, int n) {
    (void)display;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(d, gc, &a)) return;
    for (int i = 0; i < n; i++) {
        int xy[4] = {s[i].x1, s[i].y1, s[i].x2, s[i].y2};
        linhas(&a, xy, 2, 0);
    }
}
void XDrawPoint(Display *display, Drawable d, GC gc, int x, int y) {
    (void)display;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(d, gc, &a)) return;
    mos_tk13_span(&a, x, x + 1, y);
}
void XDrawPoints(Display *display, Drawable d, GC gc, XPoint *points, int npoints, int mode) {
    (void)display;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(d, gc, &a)) return;
    int x = 0, y = 0;
    for (int i = 0; i < npoints; i++) {
        if (mode == CoordModePrevious && i > 0) { x += points[i].x; y += points[i].y; }
        else { x = points[i].x; y = points[i].y; }
        mos_tk13_span(&a, x, x + 1, y);
    }
}
void XDrawRectangle(Display *d, Drawable dr, GC g, int x, int y, unsigned int w, unsigned int h) {
    (void)d;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(dr, g, &a)) return;
    int xy[10] = {x, y, x + (int)w, y, x + (int)w, y + (int)h, x, y + (int)h, x, y};
    if (g->line_width <= 1 && g->line_style == LineSolid) {
        /* contorno de w+1 por h+1 pixels, como o X */
        mos_tk13_span(&a, x, x + (int)w + 1, y);
        mos_tk13_span(&a, x, x + (int)w + 1, y + (int)h);
        for (int j = y + 1; j < y + (int)h; j++) {
            mos_tk13_span(&a, x, x + 1, j);
            mos_tk13_span(&a, x + (int)w, x + (int)w + 1, j);
        }
        return;
    }
    linhas(&a, xy, 5, 1);
}
void XFillRectangle(Display *display, Drawable d, GC gc, int x, int y, unsigned int width, unsigned int height) {
    (void)display;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(d, gc, &a)) return;
    mos_tk13_retangulo(&a, x, y, (int)width, (int)height);
}
void XFillRectangles(Display *d, Drawable dr, GC g, XRectangle *r, int n) {
    (void)d;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(dr, g, &a)) return;
    for (int i = 0; i < n; i++) mos_tk13_retangulo(&a, r[i].x, r[i].y, r[i].width, r[i].height);
}
void XFillPolygon(Display *d, Drawable dr, GC g, XPoint *pts, int n, int forma, int modo) {
    (void)d; (void)forma;
    mos_tk13_alvo a;
    if (n < 3 || !mos_tk13_alvo_de(dr, g, &a)) return;
    double *xy = mos_tk13_alloc(sizeof(double) * 2 * (size_t)n);
    int x = 0, y = 0;
    for (int i = 0; i < n; i++) {
        if (modo == CoordModePrevious && i > 0) { x += pts[i].x; y += pts[i].y; }
        else { x = pts[i].x; y = pts[i].y; }
        xy[2 * i] = x;
        xy[2 * i + 1] = y;
    }
    mos_tk13_poligono(&a, xy, n, g->fill_rule);
    free(xy);
}

/* ================================================================ arcos */
static int pontos_arco(int x, int y, unsigned w, unsigned h, int a1, int a2, double **saida, int centro) {
    double rx = w / 2.0, ry = h / 2.0, cx = x + rx, cy = y + ry;
    double ini = a1 / 64.0 * 3.14159265358979323846 / 180.0, ext = a2 / 64.0 * 3.14159265358979323846 / 180.0;
    if (ext > 2 * 3.14159265358979323846) ext = 2 * 3.14159265358979323846;
    if (ext < -2 * 3.14159265358979323846) ext = -2 * 3.14159265358979323846;
    double perim = (rx + ry) * fabs(ext);
    int n = (int)(perim / 2) + 4;
    if (n > 2000) n = 2000;
    double *p = mos_tk13_alloc(sizeof(double) * 2 * (size_t)(n + 2));
    int k = 0;
    for (int i = 0; i <= n; i++) {
        double t = ini + ext * i / n;
        p[2 * k] = cx + rx * cos(t);
        p[2 * k + 1] = cy - ry * sin(t);
        k++;
    }
    if (centro) {
        p[2 * k] = cx;
        p[2 * k + 1] = cy;
        k++;
    }
    *saida = p;
    return k;
}
void XDrawArc(Display *d, Drawable dr, GC g, int x, int y, unsigned int w, unsigned int h, int a1, int a2) {
    (void)d;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(dr, g, &a) || !a2) return;
    double *p;
    int n = pontos_arco(x, y, w, h, a1, a2, &p, 0);
    int *xy = mos_tk13_alloc(sizeof(int) * 2 * (size_t)n);
    for (int i = 0; i < n; i++) {
        xy[2 * i] = (int)floor(p[2 * i] + 0.5);
        xy[2 * i + 1] = (int)floor(p[2 * i + 1] + 0.5);
    }
    linhas(&a, xy, n, a2 >= 360 * 64 || a2 <= -360 * 64);
    free(xy);
    free(p);
}
void XFillArc(Display *d, Drawable dr, GC g, int x, int y, unsigned int w, unsigned int h, int a1, int a2) {
    (void)d;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(dr, g, &a) || !a2) return;
    double *p;
    int cheio = a2 >= 360 * 64 || a2 <= -360 * 64;
    int n = pontos_arco(x, y, w, h, a1, a2, &p, !cheio && g->arc_mode == ArcPieSlice);
    mos_tk13_poligono(&a, p, n, WindingRule);
    free(p);
}

/* ================================================================ cópia de áreas */
static void copia(Drawable src, Drawable dst, GC gc, int sx, int sy, int w, int h, int dx, int dy, int plano,
                  unsigned long mascara_plano) {
    MacDrawable *ms = mos_tk13_md(src);
    mos_tk13_alvo a;
    if (!ms || !mos_tk13_alvo_de(dst, gc, &a)) return;
    unsigned int *sp;
    int sw, sh, sox, soy;
    XRectangle svis;
    if (!mos_tk13_md_buffer(ms, &sp, &sw, &sh, &sox, &soy, &svis)) return;
    /* copia a origem antes (a origem e o destino podem ser o mesmo buffer) */
    unsigned int *tmp = mos_tk13_alloc((size_t)(w > 0 ? w : 1) * (size_t)(h > 0 ? h : 1) * 4);
    unsigned char *ok = mos_tk13_alloc((size_t)(w > 0 ? w : 1) * (size_t)(h > 0 ? h : 1));
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int bx = sx + i + sox, by = sy + j + soy;
            if (bx < svis.x || by < svis.y || bx >= svis.x + svis.width || by >= svis.y + svis.height) continue;
            tmp[j * w + i] = sp[by * sw + bx];
            ok[j * w + i] = 1;
        }
    int bm_src = (ms->flags & MD_BITMAP) != 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            if (!ok[j * w + i]) continue;
            int x = dx + i, y = dy + j;
            if (!mos_tk13_visivel(&a, x, y)) continue;
            unsigned int v = tmp[j * w + i];
            if (plano) {
                int bit = bm_src ? (v & 1) : ((v & mascara_plano) != 0);
                v = valor_no_alvo(a.md, bit ? gc->foreground : gc->background);
            } else if (bm_src && !(a.md->flags & MD_BITMAP)) {
                v = valor_no_alvo(a.md, v ? gc->foreground : gc->background);
            } else if (!bm_src && (a.md->flags & MD_BITMAP)) {
                v = (v & 0xffffff) != 0;
            }
            escreve(&a, x, y, v);
        }
    free(tmp);
    free(ok);
    mos_tk13_md_sujo(a.md);
}
void XCopyArea(Display *d, Drawable dr1, Drawable dr2, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2,
               int i3, int i4) {
    (void)d;
    copia(dr1, dr2, g, i1, i2, (int)ui1, (int)ui2, i3, i4, 0, 0);
}
void XCopyPlane(Display *d, Drawable dr1, Drawable dr2, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2,
                int i3, int i4, unsigned long ul) {
    (void)d;
    copia(dr1, dr2, g, i1, i2, (int)ui1, (int)ui2, i3, i4, 1, ul);
}
int TkScrollWindow(Tk_Window tkwin, GC gc, int x, int y, int width, int height, int dx, int dy, TkRegion damageRgn) {
    Drawable dr = Tk_WindowId(tkwin);
    XCopyArea(Tk_Display(tkwin), dr, dr, gc, x, y, (unsigned)width, (unsigned)height, x + dx, y + dy);
    /* danificado: o retângulo menos o que recebeu pixels da cópia */
    mos_tk13_reg r = {0, 0, 0}, c = {0, 0, 0};
    reg_add(&r, x, y, width, height);
    int cx0 = x + dx > x ? x + dx : x, cy0 = y + dy > y ? y + dy : y;
    int cx1 = x + dx + width < x + width ? x + dx + width : x + width;
    int cy1 = y + dy + height < y + height ? y + dy + height : y + height;
    if (cx1 > cx0 && cy1 > cy0) reg_add(&c, cx0, cy0, cx1 - cx0, cy1 - cy0);
    reg_op(&r, &c, damageRgn, 2);
    free(r.r);
    free(c.r);
    return damageRgn->n > 0;
}

/* ================================================================ XImage */
static unsigned long img_get(XImage *im, int x, int y) {
    if (x < 0 || y < 0 || x >= im->width || y >= im->height || !im->data) return 0;
    unsigned char *l = (unsigned char *)im->data + (long)y * im->bytes_per_line;
    switch (im->bits_per_pixel) {
    case 1: {
        int b = x + im->xoffset;
        int bit = im->bitmap_bit_order == MSBFirst ? (l[b / 8] >> (7 - (b & 7))) & 1 : (l[b / 8] >> (b & 7)) & 1;
        return (unsigned long)bit;
    }
    case 8: return l[x];
    case 16: return im->byte_order == MSBFirst ? (unsigned long)(l[2 * x] << 8 | l[2 * x + 1])
                                                : (unsigned long)(l[2 * x] | l[2 * x + 1] << 8);
    case 24: return (unsigned long)l[3 * x] << 16 | (unsigned long)l[3 * x + 1] << 8 | l[3 * x + 2];
    default: {
        unsigned char *p = l + 4 * x;
        if (im->byte_order == MSBFirst)
            return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 | (unsigned long)p[2] << 8 | p[3];
        return (unsigned long)p[3] << 24 | (unsigned long)p[2] << 16 | (unsigned long)p[1] << 8 | p[0];
    }
    }
}
static int img_put(XImage *im, int x, int y, unsigned long v) {
    if (x < 0 || y < 0 || x >= im->width || y >= im->height || !im->data) return 0;
    unsigned char *l = (unsigned char *)im->data + (long)y * im->bytes_per_line;
    switch (im->bits_per_pixel) {
    case 1: {
        int b = x + im->xoffset;
        unsigned char m = (unsigned char)(im->bitmap_bit_order == MSBFirst ? 0x80 >> (b & 7) : 1 << (b & 7));
        if (v & 1) l[b / 8] |= m;
        else l[b / 8] &= (unsigned char)~m;
        break;
    }
    case 8: l[x] = (unsigned char)v; break;
    case 16:
        if (im->byte_order == MSBFirst) { l[2 * x] = (unsigned char)(v >> 8); l[2 * x + 1] = (unsigned char)v; }
        else { l[2 * x] = (unsigned char)v; l[2 * x + 1] = (unsigned char)(v >> 8); }
        break;
    case 24: l[3 * x] = (unsigned char)(v >> 16); l[3 * x + 1] = (unsigned char)(v >> 8); l[3 * x + 2] = (unsigned char)v; break;
    default: {
        unsigned char *p = l + 4 * x;
        if (im->byte_order == MSBFirst) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
        else { p[3] = (unsigned char)(v >> 24); p[2] = (unsigned char)(v >> 16); p[1] = (unsigned char)(v >> 8); p[0] = (unsigned char)v; }
    }
    }
    return 1;
}
static int img_destroi(XImage *im) {
    free(im->data);
    free(im);
    return 1;
}
static XImage *img_sub(XImage *im, int x, int y, unsigned int w, unsigned int h);
static int img_soma(XImage *im, long v) {
    for (int y = 0; y < im->height; y++)
        for (int x = 0; x < im->width; x++) img_put(im, x, y, img_get(im, x, y) + (unsigned long)v);
    return 1;
}
int _XInitImageFuncPtrs(XImage *image) {
    image->f.create_image = 0;
    image->f.destroy_image = img_destroi;
    image->f.get_pixel = img_get;
    image->f.put_pixel = img_put;
    image->f.sub_image = img_sub;
    image->f.add_pixel = img_soma;
    return 1;
}
XImage *XCreateImage(Display *d, Visual *v, unsigned int depth, int format, int offset, char *data,
                     unsigned int width, unsigned int height, int bitmap_pad, int bytes_per_line) {
    (void)d;
    XImage *im = mos_tk13_alloc(sizeof(XImage));
    im->width = (int)width;
    im->height = (int)height;
    im->xoffset = offset;
    im->format = format;
    im->data = data;
    im->depth = (int)depth;
    im->byte_order = LSBFirst;
    im->bitmap_unit = 8;
    im->bitmap_bit_order = LSBFirst;
    im->bitmap_pad = bitmap_pad ? bitmap_pad : 8;
    if (format == XYBitmap || format == XYPixmap || depth == 1) {
        im->bits_per_pixel = 1;
        im->bitmap_bit_order = LSBFirst;
    } else if (depth <= 8) im->bits_per_pixel = 8;
    else if (depth <= 16) im->bits_per_pixel = 16;
    else im->bits_per_pixel = 32;
    if (bytes_per_line) im->bytes_per_line = bytes_per_line;
    else {
        int bits = (int)width * im->bits_per_pixel + offset * (im->bits_per_pixel == 1);
        int pad = im->bitmap_pad;
        im->bytes_per_line = ((bits + pad - 1) / pad) * pad / 8;
    }
    if (v) {
        im->red_mask = v->red_mask;
        im->green_mask = v->green_mask;
        im->blue_mask = v->blue_mask;
    }
    _XInitImageFuncPtrs(im);
    return im;
}
static XImage *img_sub(XImage *im, int x, int y, unsigned int w, unsigned int h) {
    XImage *n = XCreateImage(0, 0, (unsigned)im->depth, im->format, 0, 0, w, h, im->bitmap_pad, 0);
    n->byte_order = im->byte_order;
    n->bitmap_bit_order = im->bitmap_bit_order;
    n->data = mos_tk13_alloc((size_t)n->bytes_per_line * h + 1);
    for (unsigned j = 0; j < h; j++)
        for (unsigned i = 0; i < w; i++) img_put(n, (int)i, (int)j, img_get(im, x + (int)i, y + (int)j));
    return n;
}
XImage *XGetImage(Display *d, Drawable dr, int x, int y, unsigned int w, unsigned int h, unsigned long planes,
                  int format) {
    MacDrawable *md = mos_tk13_md(dr);
    unsigned int *pix;
    int bw, bh, ox, oy;
    XRectangle vis;
    if (!md || !mos_tk13_md_buffer(md, &pix, &bw, &bh, &ox, &oy, &vis)) {
        mos_tk13_erro_x(d, BadMatch, 73, (XID)dr);
        return 0;
    }
    int bm = (md->flags & MD_BITMAP) != 0;
    XImage *im = XCreateImage(d, 0, bm ? 1 : 24, bm ? XYPixmap : format, 0, 0, w, h, 32, 0);
    im->red_mask = 0xff0000;
    im->green_mask = 0xff00;
    im->blue_mask = 0xff;
    im->data = mos_tk13_alloc((size_t)im->bytes_per_line * h + 1);
    for (unsigned j = 0; j < h; j++)
        for (unsigned i = 0; i < w; i++) {
            int bx = x + (int)i + ox, by = y + (int)j + oy;
            unsigned long v = 0;
            if (bx >= 0 && by >= 0 && bx < bw && by < bh) v = pix[by * bw + bx] & (bm ? 1u : 0xffffffu);
            img_put(im, (int)i, (int)j, v & (bm ? 1ul : planes));
        }
    return im;
}
void TkPutImage(unsigned long *colors, int ncolors, Display *display, Drawable d, GC gc, XImage *image, int src_x,
                int src_y, int dest_x, int dest_y, unsigned int width, unsigned int height) {
    (void)display;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(d, gc, &a)) return;
    int bit1 = image->bits_per_pixel == 1;
    for (unsigned j = 0; j < height; j++)
        for (unsigned i = 0; i < width; i++) {
            int x = dest_x + (int)i, y = dest_y + (int)j;
            if (!mos_tk13_visivel(&a, x, y)) continue;
            unsigned long p = image->f.get_pixel ? image->f.get_pixel(image, src_x + (int)i, src_y + (int)j)
                                                 : img_get(image, src_x + (int)i, src_y + (int)j);
            unsigned int v;
            if (bit1 && (image->format == XYBitmap || !(a.md->flags & MD_BITMAP)))
                v = valor_no_alvo(a.md, p ? gc->foreground : gc->background);
            else {
                if (colors && (long)p < ncolors) p = colors[p];
                v = valor_no_alvo(a.md, p);
            }
            escreve(&a, x, y, v);
        }
    mos_tk13_md_sujo(a.md);
}

/* ================================================================ operações de janela do Xlib */
static TkWindow *janela_de(Display *d, Window w) {
    (void)d;
    MacDrawable *md = mos_tk13_md(w);
    return md ? md->winPtr : 0;
}
void XMapWindow(Display *d, Window w) {
    TkWindow *t = janela_de(d, w);
    if (!t) return;
    if (t->flags & TK_TOP_LEVEL) {
        MacDrawable *md = t->privatePtr;
        if (md && md->nswin) mos_tk13_ns_mostra(md, 1);
    } else if (!(t->flags & TK_MAPPED)) {
        Tk_MapWindow((Tk_Window)t);
    }
}
void XUnmapWindow(Display *d, Window w) {
    TkWindow *t = janela_de(d, w);
    if (!t) return;
    if (t->flags & TK_TOP_LEVEL) {
        MacDrawable *md = t->privatePtr;
        if (md && md->nswin) mos_tk13_ns_mostra(md, 0);
    } else Tk_UnmapWindow((Tk_Window)t);
}
void XDestroyWindow(Display *d, Window w) {
    MacDrawable *md = mos_tk13_md(w);
    if (!md) return;
    if (md->winPtr) {
        if (!(md->winPtr->flags & TK_ALREADY_DEAD)) Tk_DestroyWindow((Tk_Window)md->winPtr);
    } else if (md->flags & MD_PIXMAP) Tk_FreePixmap(d, (Pixmap)w);
}
void XConfigureWindow(Display *d, Window w, unsigned int i, XWindowChanges *x) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_ConfigureWindow((Tk_Window)t, i, x);
}
void XMoveWindow(Display *d, Window w, int x, int y) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_MoveWindow((Tk_Window)t, x, y);
}
void XResizeWindow(Display *d, Window w, unsigned int ww, unsigned int hh) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_ResizeWindow((Tk_Window)t, (int)ww, (int)hh);
}
void XMoveResizeWindow(Display *d, Window w, int x, int y, unsigned int ww, unsigned int hh) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_MoveResizeWindow((Tk_Window)t, x, y, (int)ww, (int)hh);
}
void XRaiseWindow(Display *d, Window w) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_RestackWindow((Tk_Window)t, Above, 0);
}
void XChangeWindowAttributes(Display *d, Window w, unsigned long ul, XSetWindowAttributes *x) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_ChangeWindowAttributes((Tk_Window)t, ul, x);
}
void XSetWindowBackground(Display *d, Window w, unsigned long ul) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowBackground((Tk_Window)t, ul);
}
void XSetWindowBackgroundPixmap(Display *d, Window w, Pixmap p) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowBackgroundPixmap((Tk_Window)t, p);
}
void XSetWindowBorder(Display *d, Window w, unsigned long ul) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowBorder((Tk_Window)t, ul);
}
void XSetWindowBorderPixmap(Display *d, Window w, Pixmap p) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowBorderPixmap((Tk_Window)t, p);
}
void XSetWindowBorderWidth(Display *d, Window w, unsigned int ui) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowBorderWidth((Tk_Window)t, (int)ui);
}
void XSetWindowColormap(Display *d, Window w, Colormap c) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_SetWindowColormap((Tk_Window)t, c);
}
void XDefineCursor(Display *d, Window w, XCursor c) {
    TkWindow *t = janela_de(d, w);
    if (t) Tk_DefineCursor((Tk_Window)t, (Tk_Cursor)c);
}
void XSelectInput(Display *d, Window w, long l) {
    TkWindow *t = janela_de(d, w);
    if (t) t->atts.event_mask = l;
}
void XClearWindow(Display *d, Window w) {
    TkWindow *t = janela_de(d, w);
    if (t) mos_tk13_pinta_fundo(t);
}
int XGetGeometry(Display *d, Drawable dr, Window *root, int *x, int *y, unsigned int *w, unsigned int *h,
                 unsigned int *bw, unsigned int *depth) {
    MacDrawable *md = mos_tk13_md(dr);
    if (!md) return 0;
    if (root) *root = XRootWindow(d, 0);
    if (md->winPtr) {
        TkWindow *t = md->winPtr;
        if (x) *x = t->changes.x;
        if (y) *y = t->changes.y;
        if (w) *w = (unsigned)t->changes.width;
        if (h) *h = (unsigned)t->changes.height;
        if (bw) *bw = (unsigned)t->changes.border_width;
        if (depth) *depth = (unsigned)t->depth;
    } else {
        if (x) *x = 0;
        if (y) *y = 0;
        if (w) *w = (unsigned)md->w;
        if (h) *h = (unsigned)md->h;
        if (bw) *bw = 0;
        if (depth) *depth = (unsigned)md->depth;
    }
    return 1;
}
int XQueryTree(Display *d, Window w1, Window *root, Window *parent, Window **filhos, unsigned int *n) {
    TkWindow *t = janela_de(d, w1);
    *root = XRootWindow(d, 0);
    *parent = None;
    *filhos = 0;
    *n = 0;
    if (!t) {
        if (w1 == *root) {
            /* filhas da raiz: as janelas de topo existentes */
            unsigned k = 0;
            for (TkDisplay *dd = mos_tk13_g.displays; dd; dd = dd->nextPtr)
                for (TkWmInfo *wm = (TkWmInfo *)dd->firstWmPtr; wm; wm = wm->prox) k++;
            Window *v = mos_tk13_alloc(sizeof(Window) * (k + 1));
            k = 0;
            for (TkDisplay *dd = mos_tk13_g.displays; dd; dd = dd->nextPtr)
                for (TkWmInfo *wm = (TkWmInfo *)dd->firstWmPtr; wm; wm = wm->prox)
                    if (wm->winPtr->window) v[k++] = wm->winPtr->window;
            *filhos = v;
            *n = k;
            return 1;
        }
        return 0;
    }
    *parent = (t->flags & TK_TOP_LEVEL) || !t->parentPtr ? *root : t->parentPtr->window;
    unsigned k = 0;
    for (TkWindow *c = t->childList; c; c = c->nextPtr)
        if (c->window && !(c->flags & TK_TOP_LEVEL)) k++;
    Window *v = mos_tk13_alloc(sizeof(Window) * (k + 1));
    k = 0;
    for (TkWindow *c = t->childList; c; c = c->nextPtr)
        if (c->window && !(c->flags & TK_TOP_LEVEL)) v[k++] = c->window;
    *filhos = v;
    *n = k;
    return 1;
}
void XSetIconName(Display *d, Window w, const char *c) {
    TkWindow *t = janela_de(d, w);
    if (!t) return;
    TkWmInfo *wm = mos_tk13_wm(t);
    if (!wm) return;
    free(wm->icone_nome);
    wm->icone_nome = mos_tk13_strdup(c);
}
void XSetWMClientMachine(Display *display, Window w, XTextProperty *tp) {
    if (!tp) return;
    XChangeProperty(display, w, XInternAtom(display, "WM_CLIENT_MACHINE", False), tp->encoding, tp->format,
                    PropModeReplace, tp->value, (int)tp->nitems);
}
int XStringListToTextProperty(char **list, int count, XTextProperty *tp) {
    size_t tot = 0;
    for (int i = 0; i < count; i++) tot += (list[i] ? strlen(list[i]) : 0) + 1;
    unsigned char *buf = malloc(tot ? tot : 1);
    if (!buf) return 0;
    size_t k = 0;
    for (int i = 0; i < count; i++) {
        size_t n = list[i] ? strlen(list[i]) : 0;
        if (n) memcpy(buf + k, list[i], n);
        k += n;
        buf[k++] = 0;
    }
    if (!tot) buf[0] = 0;
    tp->value = buf;
    tp->encoding = XA_STRING;
    tp->format = 8;
    tp->nitems = tot ? tot - 1 : 0;
    return 1;
}
void XBell(Display *d, int i) {
    (void)d; (void)i;
    mos_tk13_ns_beep();
}
void XForceScreenSaver(Display *display, int mode) {
    (void)display;
    if (mode == ScreenSaverReset) Tk_ResetUserInactiveTime(display);
}
struct _XIC {
    int foco;
    Window janela;
};
XIC XCreateIC(void) {
    /* contexto de entrada: no macOS o texto composto chega pronto do AppKit (insertText:) */
    struct _XIC *ic = mos_tk13_alloc(sizeof *ic);
    return ic;
}
