/*
 * mOS libSystem — Tk 8.5 (onda 13): cores (nomes do X11 e do sistema, XParseColor, cache de XColor),
 * colormaps e visuais, bordas 3D (sombras, chanfros, retângulos e polígonos em relevo, realce de foco),
 * bitmaps (predefinidos, XBM, Tk_DefineBitmap) e cursores.
 *   A tabela de nomes foi medida no Tk 8.5 do macOS (winfo rgb para cada nome) e fica em tk_onda13_cor_tab.inc.
 *   Os bitmaps predefinidos (error, info, question...) e os ícones nativos são desenhos originais, com os
 *   tamanhos medidos no Tk 8.5.
 */
#include "tk_onda13_int.h"
#include "tk_onda13_cor_tab.inc"

/* ================================================================ nomes e parse */
static int compara_nome(const char *a, const char *b) {
    /* sem caixa e sem espaços, como o Tk */
    for (;;) {
        while (*a == ' ') a++;
        while (*b == ' ') b++;
        int ca = (unsigned char)*a, cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return ca - cb;
        if (!ca) return 0;
        a++;
        b++;
    }
}
int mos_tk13_cor_nome(const char *nome, XColor *c) {
    int lo = 0, hi = (int)(sizeof cores_x / sizeof cores_x[0]) - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        int r = compara_nome(nome, cores_x[m].n);
        if (!r) {
            c->red = (unsigned short)(cores_x[m].r * 257);
            c->green = (unsigned short)(cores_x[m].g * 257);
            c->blue = (unsigned short)(cores_x[m].b * 257);
            c->flags = DoRed | DoGreen | DoBlue;
            return 1;
        }
        if (r < 0) hi = m - 1;
        else lo = m + 1;
    }
    return 0;
}
static int cor_sistema(const char *nome, XColor *c) {
    if (strncmp(nome, "system", 6)) return 0;
    for (size_t i = 0; i < sizeof cores_sis / sizeof cores_sis[0]; i++)
        if (!strcmp(nome, cores_sis[i].n)) {
            c->red = cores_sis[i].r;
            c->green = cores_sis[i].g;
            c->blue = cores_sis[i].b;
            c->flags = DoRed | DoGreen | DoBlue;
            return 1;
        }
    return 0;
}
const char *mos_tk13_nome_rgb(unsigned r, unsigned g, unsigned b) {
    for (size_t i = 0; i < sizeof cores_x / sizeof cores_x[0]; i++)
        if (cores_x[i].r == r && cores_x[i].g == g && cores_x[i].b == b) return cores_x[i].n;
    return 0;
}
static int hex(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
/* #RGB, #RRGGBB, #RRRGGGBBB, #RRRRGGGGBBBB; a expansão para 16 bits é a medida no Tk 8.5 */
static int parse_hex(const char *s, XColor *c) {
    size_t n = strlen(s + 1);
    if (n == 0 || n % 3 || n > 12) return 0;
    int k = (int)(n / 3);
    unsigned v[3];
    for (int i = 0; i < 3; i++) {
        v[i] = 0;
        for (int j = 0; j < k; j++) {
            int h = hex(s[1 + i * k + j]);
            if (h < 0) return 0;
            v[i] = v[i] << 4 | (unsigned)h;
        }
        switch (k) {
        case 1: v[i] *= 0x1001; break;
        case 2: v[i] *= 0x101; break;
        case 3: v[i] = (v[i] << 4) | (v[i] >> 8); break;
        default: break;
        }
    }
    c->red = (unsigned short)v[0];
    c->green = (unsigned short)v[1];
    c->blue = (unsigned short)v[2];
    c->flags = DoRed | DoGreen | DoBlue;
    return 1;
}
int XParseColor(Display *display, Colormap map, const char *spec, XColor *colorPtr) {
    (void)display; (void)map;
    if (!spec) return 0;
    if (spec[0] == '#') return parse_hex(spec, colorPtr);
    return mos_tk13_cor_nome(spec, colorPtr);
}

/* ================================================================ colormaps */
typedef struct mos_cmap {
    Colormap id;
    int refs, alocadas;
    struct mos_cmap *prox;
} mos_cmap;
static mos_cmap *cmaps;
static Colormap prox_cmap = 2;
static mos_cmap *acha_cmap(Colormap c) {
    for (mos_cmap *m = cmaps; m; m = m->prox)
        if (m->id == c) return m;
    return 0;
}
static unsigned long empacota(XColor *c) {
    return ((unsigned long)(c->red >> 8) << 16) | ((unsigned long)(c->green >> 8) << 8) | (unsigned long)(c->blue >> 8);
}
int XAllocColor(Display *d, Colormap c, XColor *xp) {
    (void)d;
    /* TrueColor de 24 bits: o pixel é o próprio RGB e a cor volta arredondada para 8 bits por canal */
    xp->pixel = empacota(xp);
    xp->red = (unsigned short)((xp->pixel >> 16 & 0xff) * 257);
    xp->green = (unsigned short)((xp->pixel >> 8 & 0xff) * 257);
    xp->blue = (unsigned short)((xp->pixel & 0xff) * 257);
    mos_cmap *m = acha_cmap(c);
    if (m) m->alocadas++;
    return 1;
}
void XQueryColor(Display *display, Colormap colormap, XColor *c) {
    (void)display; (void)colormap;
    c->red = (unsigned short)((c->pixel >> 16 & 0xff) * 257);
    c->green = (unsigned short)((c->pixel >> 8 & 0xff) * 257);
    c->blue = (unsigned short)((c->pixel & 0xff) * 257);
    c->flags = DoRed | DoGreen | DoBlue;
}
void XQueryColors(Display *display, Colormap colormap, XColor *defs, int n) {
    for (int i = 0; i < n; i++) XQueryColor(display, colormap, &defs[i]);
}
void XFreeColors(Display *d, Colormap c, unsigned long *ulp, int n, unsigned long planes) {
    (void)d; (void)ulp; (void)planes;
    mos_cmap *m = acha_cmap(c);
    if (m) m->alocadas = m->alocadas > n ? m->alocadas - n : 0;
}
Colormap XCreateColormap(Display *d, Window w, Visual *v, int alloc) {
    (void)d; (void)w; (void)v; (void)alloc;
    mos_cmap *m = mos_tk13_alloc(sizeof *m);
    m->id = prox_cmap++;
    m->refs = 1;
    m->prox = cmaps;
    cmaps = m;
    return m->id;
}
void XFreeColormap(Display *d, Colormap c) {
    (void)d;
    for (mos_cmap **pp = &cmaps; *pp; pp = &(*pp)->prox)
        if ((*pp)->id == c) {
            mos_cmap *m = *pp;
            *pp = m->prox;
            free(m);
            return;
        }
}
void Tk_PreserveColormap(Display *display, Colormap colormap) {
    (void)display;
    mos_cmap *m = acha_cmap(colormap);
    if (m) m->refs++;
}
void Tk_FreeColormap(Display *display, Colormap colormap) {
    mos_cmap *m = acha_cmap(colormap);
    if (m && --m->refs <= 0) XFreeColormap(display, colormap);
}
Colormap Tk_GetColormap(Tcl_Interp *interp, Tk_Window tkwin, const char *str) {
    if (!strcmp(str, "new")) return XCreateColormap(Tk_Display(tkwin), RootWindowOfScreen(Tk_Screen(tkwin)),
                                                    Tk_Visual(tkwin), AllocNone);
    Tk_Window outra = Tk_NameToWindow(interp, str, tkwin);
    if (!outra) return None;
    if (Tk_Screen(outra) != Tk_Screen(tkwin)) {
        mos_tk13_erro(interp, "can't use colormap for %s: not on same screen", str);
        return None;
    }
    if (Tk_Visual(outra) != Tk_Visual(tkwin)) {
        mos_tk13_erro(interp, "can't use colormap for %s: incompatible visuals", str);
        return None;
    }
    Colormap c = Tk_Colormap(outra);
    Tk_PreserveColormap(Tk_Display(tkwin), c);
    return c;
}
XVisualInfo *XGetVisualInfo(Display *display, long mask, XVisualInfo *t, int *n) {
    Screen *s = DefaultScreenOfDisplay(display);
    Visual *v = s->root_visual;
    XVisualInfo vi;
    memset(&vi, 0, sizeof vi);
    vi.visual = v;
    vi.visualid = v->visualid;
    vi.screen = 0;
    vi.depth = 24;
    vi.class = v->class;
    vi.red_mask = v->red_mask;
    vi.green_mask = v->green_mask;
    vi.blue_mask = v->blue_mask;
    vi.colormap_size = v->map_entries;
    vi.bits_per_rgb = v->bits_per_rgb;
    *n = 0;
    if (t) {
        if ((mask & VisualIDMask) && t->visualid != vi.visualid) return 0;
        if ((mask & VisualScreenMask) && t->screen != 0) return 0;
        if ((mask & VisualDepthMask) && t->depth != 24) return 0;
        if ((mask & VisualClassMask) && t->class != vi.class) return 0;
        if ((mask & VisualRedMaskMask) && t->red_mask != vi.red_mask) return 0;
        if ((mask & VisualGreenMaskMask) && t->green_mask != vi.green_mask) return 0;
        if ((mask & VisualBlueMaskMask) && t->blue_mask != vi.blue_mask) return 0;
        if ((mask & VisualColormapSizeMask) && t->colormap_size != vi.colormap_size) return 0;
        if ((mask & VisualBitsPerRGBMask) && t->bits_per_rgb != vi.bits_per_rgb) return 0;
    }
    XVisualInfo *r = malloc(sizeof *r);
    if (!r) return 0;
    *r = vi;
    *n = 1;
    return r;
}
Visual *Tk_GetVisual(Tcl_Interp *interp, Tk_Window tkwin, const char *str, int *depthPtr, Colormap *colormapPtr) {
    Visual *v = Tk_Visual(tkwin);
    if (str[0] == '.') {
        Tk_Window o = Tk_NameToWindow(interp, str, tkwin);
        if (!o) return 0;
        if (Tk_Screen(o) != Tk_Screen(tkwin)) {
            mos_tk13_erro(interp, "can't use visual for %s: not on same screen", str);
            return 0;
        }
        *depthPtr = Tk_Depth(o);
        if (colormapPtr) {
            *colormapPtr = Tk_Colormap(o);
            Tk_PreserveColormap(Tk_Display(tkwin), *colormapPtr);
        }
        return Tk_Visual(o);
    }
    if (!strcmp(str, "default")) {
        *depthPtr = DefaultDepthOfScreen(Tk_Screen(tkwin));
        v = DefaultVisualOfScreen(Tk_Screen(tkwin));
        if (colormapPtr) {
            *colormapPtr = DefaultColormapOfScreen(Tk_Screen(tkwin));
            Tk_PreserveColormap(Tk_Display(tkwin), *colormapPtr);
        }
        return v;
    }
    /* classe [profundidade] | best [profundidade] | número do visual */
    static const char *const classes[] = {"best", "directcolor", "grayscale", "greyscale", "pseudocolor",
                                          "staticcolor", "staticgray", "staticgrey", "truecolor", 0};
    char nome[64];
    int prof = -1;
    const char *p = str;
    while (*p == ' ') p++;
    size_t k = 0;
    while (*p && *p != ' ' && k + 1 < sizeof nome) nome[k++] = *p++;
    nome[k] = 0;
    while (*p == ' ') p++;
    if (*p) {
        char *fim;
        long d = strtol(p, &fim, 0);
        if (fim == p || *fim) {
            mos_tk13_erro(interp, "expected integer but got \"%s\"", p);
            return 0;
        }
        prof = (int)d;
    }
    char *fim;
    long id = strtol(nome, &fim, 0);
    if (*nome && !*fim) {
        if ((VisualID)id != v->visualid) {
            mos_tk13_erro(interp, "couldn't find an appropriate visual");
            return 0;
        }
    } else {
        int achou = -1, n = 0;
        size_t len = strlen(nome);
        for (int i = 0; classes[i]; i++)
            if (len && !strncmp(nome, classes[i], len)) {
                achou = i;
                n++;
            }
        if (n != 1 && !(achou >= 0 && strlen(classes[achou]) == len)) {
            mos_tk13_erro(interp,
                          "unknown or ambiguous visual name \"%s\": class must be best, directcolor, grayscale, "
                          "greyscale, pseudocolor, staticcolor, staticgray, staticgrey, truecolor, or default",
                          str);
            return 0;
        }
        /* só existe TrueColor de 24 bits */
        if (achou != 0 && achou != 8) {
            mos_tk13_erro(interp, "couldn't find an appropriate visual");
            return 0;
        }
    }
    if (prof > 0 && prof != 24 && prof != 32) {
        mos_tk13_erro(interp, "couldn't find an appropriate visual");
        return 0;
    }
    *depthPtr = 24;
    if (colormapPtr) {
        *colormapPtr = DefaultColormapOfScreen(Tk_Screen(tkwin));
        Tk_PreserveColormap(Tk_Display(tkwin), *colormapPtr);
    }
    return DefaultVisualOfScreen(Tk_Screen(tkwin));
}

/* ================================================================ XColor do Tk */
typedef struct mos_cor {
    XColor c;                       /* primeiro: XColor * é a cor */
    Tk_Uid nome;                    /* NULL: alocada por valor */
    Display *display;
    Colormap cmap;
    Screen *screen;
    GC gc;
    int refs, obj_refs;
    struct mos_cor *prox;
} mos_cor;
static mos_cor *cores;
static mos_cor *acha_cor(XColor *p) {
    for (mos_cor *c = cores; c; c = c->prox)
        if (&c->c == p) return c;
    return 0;
}
static int resolve(Tcl_Interp *interp, Tk_Window tkwin, const char *nome, XColor *c) {
    if (cor_sistema(nome, c)) return 1;
    if (XParseColor(Tk_Display(tkwin), Tk_Colormap(tkwin), nome, c)) return 1;
    if (interp) {
        if (nome[0] == '#') mos_tk13_erro(interp, "invalid color name \"%s\"", nome);
        else mos_tk13_erro(interp, "unknown color name \"%s\"", nome);
    }
    return 0;
}
XColor *Tk_GetColor(Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid name) {
    Display *d = Tk_Display(tkwin);
    Colormap cm = Tk_Colormap(tkwin);
    for (mos_cor *c = cores; c; c = c->prox)
        if (c->nome == name && c->display == d && c->cmap == cm) {
            c->refs++;
            return &c->c;
        }
    XColor x;
    memset(&x, 0, sizeof x);
    if (!resolve(interp, tkwin, name, &x)) return 0;
    XAllocColor(d, cm, &x);
    mos_cor *c = mos_tk13_alloc(sizeof *c);
    c->c = x;
    c->nome = name;
    c->display = d;
    c->cmap = cm;
    c->screen = Tk_Screen(tkwin);
    c->refs = 1;
    c->prox = cores;
    cores = c;
    return &c->c;
}
XColor *Tk_GetColorByValue(Tk_Window tkwin, XColor *colorPtr) {
    Display *d = Tk_Display(tkwin);
    Colormap cm = Tk_Colormap(tkwin);
    for (mos_cor *c = cores; c; c = c->prox)
        if (!c->nome && c->display == d && c->cmap == cm && c->c.red == colorPtr->red && c->c.green == colorPtr->green
            && c->c.blue == colorPtr->blue) {
            c->refs++;
            return &c->c;
        }
    mos_cor *c = mos_tk13_alloc(sizeof *c);
    c->c.red = colorPtr->red;
    c->c.green = colorPtr->green;
    c->c.blue = colorPtr->blue;
    c->c.flags = DoRed | DoGreen | DoBlue;
    XAllocColor(d, cm, &c->c);
    /* o valor pedido fica no XColor (Tk_NameOfColor mostra o pedido) */
    c->c.red = colorPtr->red;
    c->c.green = colorPtr->green;
    c->c.blue = colorPtr->blue;
    c->display = d;
    c->cmap = cm;
    c->screen = Tk_Screen(tkwin);
    c->refs = 1;
    c->prox = cores;
    cores = c;
    return &c->c;
}
const char *Tk_NameOfColor(XColor *colorPtr) {
    mos_cor *c = acha_cor(colorPtr);
    if (c && c->nome) return c->nome;
    static char buf[20];
    snprintf(buf, sizeof buf, "#%04x%04x%04x", colorPtr->red, colorPtr->green, colorPtr->blue);
    return buf;
}
GC Tk_GCForColor(XColor *colorPtr, Drawable drawable) {
    mos_cor *c = acha_cor(colorPtr);
    if (!c) Tcl_Panic("Tk_GCForColor called with bogus color");
    if (!c->gc) {
        XGCValues v;
        v.foreground = colorPtr->pixel;
        c->gc = XCreateGC(c->display, drawable, GCForeground, &v);
    }
    return c->gc;
}
void Tk_FreeColor(XColor *colorPtr) {
    for (mos_cor **pp = &cores; *pp; pp = &(*pp)->prox)
        if (&(*pp)->c == colorPtr) {
            mos_cor *c = *pp;
            if (--c->refs > 0) return;
            *pp = c->prox;
            if (c->gc) XFreeGC(c->display, c->gc);
            XFreeColors(c->display, c->cmap, &c->c.pixel, 1, 0);
            free(c);
            return;
        }
    Tcl_Panic("Tk_FreeColor called with bogus color");
}
XColor *Tk_AllocColorFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr) {
    XColor *c = Tk_GetColor(interp, tkwin, Tk_GetUid(Tcl_GetString(objPtr)));
    if (c) acha_cor(c)->obj_refs++;
    return c;
}
XColor *Tk_GetColorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Uid n = Tk_GetUid(Tcl_GetString(objPtr));
    for (mos_cor *c = cores; c; c = c->prox)
        if (c->nome == n && c->display == Tk_Display(tkwin) && c->cmap == Tk_Colormap(tkwin)) return &c->c;
    return 0;
}
void Tk_FreeColorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    XColor *c = Tk_GetColorFromObj(tkwin, objPtr);
    if (!c) return;
    mos_cor *m = acha_cor(c);
    if (m->obj_refs > 0) m->obj_refs--;
    Tk_FreeColor(c);
}
int TkSetMacColor(unsigned long pixel, void *macColor) {
    unsigned short *rgb = macColor;   /* RGBColor do QuickDraw: red, green, blue de 16 bits */
    if (!rgb) return 0;
    rgb[0] = (unsigned short)((pixel >> 16 & 0xff) * 257);
    rgb[1] = (unsigned short)((pixel >> 8 & 0xff) * 257);
    rgb[2] = (unsigned short)((pixel & 0xff) * 257);
    return 1;
}
static Tcl_Obj *debug_par(int a, int b) {
    Tcl_Obj *p = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, p, Tcl_NewIntObj(a));
    Tcl_ListObjAppendElement(0, p, Tcl_NewIntObj(b));
    return p;
}
Tcl_Obj *TkDebugColor(Tk_Window tkwin, char *name) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tk_Uid n = Tk_GetUid(name);
    for (mos_cor *c = cores; c; c = c->prox)
        if (c->nome == n && c->display == Tk_Display(tkwin)) Tcl_ListObjAppendElement(0, l, debug_par(c->refs, c->obj_refs));
    return l;
}

/* ================================================================ bordas 3D */
typedef struct mos_borda {
    Tk_Uid nome;
    Display *display;
    Screen *screen;
    Colormap cmap;
    XColor *bg, *escuro, *claro;
    GC bgGC, escuroGC, claroGC;
    int refs, obj_refs;
    struct mos_borda *prox;
} mos_borda;
#define BRD(b) ((mos_borda *)(b))
static mos_borda *bordas;
static void sombras(mos_borda *b, Tk_Window tkwin) {
    if (b->claroGC) return;
    int r = b->bg->red, g = b->bg->green, bl = b->bg->blue;
    const int MAX = 65535;
    XColor e, c;
    memset(&e, 0, sizeof e);
    memset(&c, 0, sizeof c);
    /* sombra escura: 60% do fundo; num fundo muito escuro, um cinza entre o fundo e o branco */
    if (r * 0.5 * r + g * 1.0 * g + bl * 0.28 * bl < MAX * (0.05 * MAX)) {
        e.red = (unsigned short)((MAX + 3 * r) / 4);
        e.green = (unsigned short)((MAX + 3 * g) / 4);
        e.blue = (unsigned short)((MAX + 3 * bl) / 4);
    } else {
        e.red = (unsigned short)(60 * r / 100);
        e.green = (unsigned short)(60 * g / 100);
        e.blue = (unsigned short)(60 * bl / 100);
    }
    /* sombra clara: 40% mais clara ou metade do caminho até o branco, o maior; perto do branco, 90% */
    if (g > MAX * 0.95) {
        c.red = (unsigned short)(90 * r / 100);
        c.green = (unsigned short)(90 * g / 100);
        c.blue = (unsigned short)(90 * bl / 100);
    } else {
        int v[3] = {r, g, bl}, o[3];
        for (int i = 0; i < 3; i++) {
            int t1 = 14 * v[i] / 10;
            if (t1 > MAX) t1 = MAX;
            int t2 = (MAX + v[i]) / 2;
            o[i] = t1 > t2 ? t1 : t2;
        }
        c.red = (unsigned short)o[0];
        c.green = (unsigned short)o[1];
        c.blue = (unsigned short)o[2];
    }
    b->escuro = Tk_GetColorByValue(tkwin, &e);
    b->claro = Tk_GetColorByValue(tkwin, &c);
    XGCValues v;
    v.foreground = b->escuro->pixel;
    b->escuroGC = Tk_GetGC(tkwin, GCForeground, &v);
    v.foreground = b->claro->pixel;
    b->claroGC = Tk_GetGC(tkwin, GCForeground, &v);
}
Tk_3DBorder Tk_Get3DBorder(Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid colorName) {
    for (mos_borda *b = bordas; b; b = b->prox)
        if (b->nome == colorName && b->display == Tk_Display(tkwin) && b->cmap == Tk_Colormap(tkwin)) {
            b->refs++;
            return (Tk_3DBorder)b;
        }
    XColor *bg = Tk_GetColor(interp, tkwin, colorName);
    if (!bg) return 0;
    mos_borda *b = mos_tk13_alloc(sizeof *b);
    b->nome = colorName;
    b->display = Tk_Display(tkwin);
    b->screen = Tk_Screen(tkwin);
    b->cmap = Tk_Colormap(tkwin);
    b->bg = bg;
    XGCValues v;
    v.foreground = bg->pixel;
    b->bgGC = Tk_GetGC(tkwin, GCForeground, &v);
    b->refs = 1;
    b->prox = bordas;
    bordas = b;
    return (Tk_3DBorder)b;
}
XColor *Tk_3DBorderColor(Tk_3DBorder border) { return BRD(border)->bg; }
const char *Tk_NameOf3DBorder(Tk_3DBorder border) { return BRD(border)->nome; }
GC Tk_3DBorderGC(Tk_Window tkwin, Tk_3DBorder border, int which) {
    mos_borda *b = BRD(border);
    if (which == TK_3D_FLAT_GC) return b->bgGC;
    sombras(b, tkwin);
    if (which == TK_3D_LIGHT_GC) return b->claroGC;
    if (which == TK_3D_DARK_GC) return b->escuroGC;
    Tcl_Panic("bogus \"which\" value in Tk_3DBorderGC");
    return 0;
}
void Tk_Free3DBorder(Tk_3DBorder border) {
    for (mos_borda **pp = &bordas; *pp; pp = &(*pp)->prox)
        if (*pp == BRD(border)) {
            mos_borda *b = *pp;
            if (--b->refs > 0) return;
            *pp = b->prox;
            if (b->bgGC) Tk_FreeGC(b->display, b->bgGC);
            if (b->escuroGC) Tk_FreeGC(b->display, b->escuroGC);
            if (b->claroGC) Tk_FreeGC(b->display, b->claroGC);
            if (b->escuro) Tk_FreeColor(b->escuro);
            if (b->claro) Tk_FreeColor(b->claro);
            Tk_FreeColor(b->bg);
            free(b);
            return;
        }
}
Tk_3DBorder Tk_Alloc3DBorderFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_3DBorder b = Tk_Get3DBorder(interp, tkwin, Tk_GetUid(Tcl_GetString(objPtr)));
    if (b) BRD(b)->obj_refs++;
    return b;
}
Tk_3DBorder Tk_Get3DBorderFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Uid n = Tk_GetUid(Tcl_GetString(objPtr));
    for (mos_borda *b = bordas; b; b = b->prox)
        if (b->nome == n && b->display == Tk_Display(tkwin) && b->cmap == Tk_Colormap(tkwin)) return (Tk_3DBorder)b;
    return 0;
}
void Tk_Free3DBorderFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_3DBorder b = Tk_Get3DBorderFromObj(tkwin, objPtr);
    if (!b) return;
    if (BRD(b)->obj_refs > 0) BRD(b)->obj_refs--;
    Tk_Free3DBorder(b);
}
void Tk_SetBackgroundFromBorder(Tk_Window tkwin, Tk_3DBorder border) {
    Tk_SetWindowBackground(tkwin, BRD(border)->bg->pixel);
}
Tcl_Obj *TkDebugBorder(Tk_Window tkwin, char *name) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tk_Uid n = Tk_GetUid(name);
    for (mos_borda *b = bordas; b; b = b->prox)
        if (b->nome == n && b->display == Tk_Display(tkwin)) Tcl_ListObjAppendElement(0, l, debug_par(b->refs, b->obj_refs));
    return l;
}
static GC gc_solido(Tk_Window tkwin, mos_borda *b) {
    (void)b;
    XColor *preto = Tk_GetColor(0, tkwin, Tk_GetUid("black"));
    GC g = Tk_GCForColor(preto, Tk_WindowId(tkwin));
    Tk_FreeColor(preto);    /* o GC vive com a entrada do cache, que fica enquanto alguém usa "black" */
    return g;
}
static void gcs_relevo(Tk_Window tkwin, mos_borda *b, int relief, int primeiro, GC *a, GC *z) {
    sombras(b, tkwin);
    switch (relief) {
    case TK_RELIEF_RAISED: *a = *z = primeiro ? b->claroGC : b->escuroGC; break;
    case TK_RELIEF_SUNKEN: *a = *z = primeiro ? b->escuroGC : b->claroGC; break;
    case TK_RELIEF_RIDGE: *a = b->claroGC; *z = b->escuroGC; break;
    case TK_RELIEF_GROOVE: *a = b->escuroGC; *z = b->claroGC; break;
    case TK_RELIEF_SOLID: *a = *z = gc_solido(tkwin, b); break;
    default: *a = *z = b->bgGC; break;
    }
}
void Tk_3DVerticalBevel(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height,
                        int leftBevel, int relief) {
    mos_borda *b = BRD(border);
    Display *d = Tk_Display(tkwin);
    GC a, z;
    gcs_relevo(tkwin, b, relief, leftBevel, &a, &z);
    if (relief == TK_RELIEF_RIDGE || relief == TK_RELIEF_GROOVE) {
        int meio = width / 2;
        if (!leftBevel && (width & 1)) meio++;
        XFillRectangle(d, drawable, a, x, y, (unsigned)meio, (unsigned)height);
        XFillRectangle(d, drawable, z, x + meio, y, (unsigned)(width - meio), (unsigned)height);
        return;
    }
    XFillRectangle(d, drawable, a, x, y, (unsigned)width, (unsigned)height);
}
void Tk_3DHorizontalBevel(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height,
                          int leftIn, int rightIn, int topBevel, int relief) {
    mos_borda *b = BRD(border);
    Display *d = Tk_Display(tkwin);
    GC cima, baixo;
    gcs_relevo(tkwin, b, relief, topBevel, &cima, &baixo);
    int x1 = x, x2 = x + width;
    if (!leftIn) x1 += height;
    if (!rightIn) x2 -= height;
    int d1 = leftIn ? 1 : -1, d2 = rightIn ? -1 : 1;
    int meio = y + height / 2;
    if (!topBevel && (height & 1)) meio++;
    int fim = y + height;
    for (; y < fim; y++) {
        GC g = y < meio ? cima : baixo;
        if (x1 < x2) XFillRectangle(d, drawable, g, x1, y, (unsigned)(x2 - x1), 1);
        x1 += d1;
        x2 += d2;
    }
}
void Tk_Draw3DRectangle(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height,
                        int borderWidth, int relief) {
    if (width < 2 * borderWidth) borderWidth = width / 2;
    if (height < 2 * borderWidth) borderWidth = height / 2;
    if (borderWidth <= 0 || relief == TK_RELIEF_FLAT) {
        if (borderWidth > 0 && relief == TK_RELIEF_FLAT) {
            /* plano: a borda tem a cor do fundo */
            GC g = BRD(border)->bgGC;
            Display *d = Tk_Display(tkwin);
            XFillRectangle(d, drawable, g, x, y, (unsigned)width, (unsigned)borderWidth);
            XFillRectangle(d, drawable, g, x, y + height - borderWidth, (unsigned)width, (unsigned)borderWidth);
            XFillRectangle(d, drawable, g, x, y, (unsigned)borderWidth, (unsigned)height);
            XFillRectangle(d, drawable, g, x + width - borderWidth, y, (unsigned)borderWidth, (unsigned)height);
        }
        return;
    }
    Tk_3DVerticalBevel(tkwin, drawable, border, x, y, borderWidth, height, 1, relief);
    Tk_3DVerticalBevel(tkwin, drawable, border, x + width - borderWidth, y, borderWidth, height, 0, relief);
    Tk_3DHorizontalBevel(tkwin, drawable, border, x, y, width, borderWidth, 1, 1, 1, relief);
    Tk_3DHorizontalBevel(tkwin, drawable, border, x, y + height - borderWidth, width, borderWidth, 0, 0, 0, relief);
}
void Tk_Fill3DRectangle(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height,
                        int borderWidth, int relief) {
    int dentro = relief == TK_RELIEF_FLAT ? 0 : borderWidth;
    if (width > 2 * dentro && height > 2 * dentro)
        XFillRectangle(Tk_Display(tkwin), drawable, BRD(border)->bgGC, x + dentro, y + dentro,
                       (unsigned)(width - 2 * dentro), (unsigned)(height - 2 * dentro));
    if (relief == TK_RELIEF_FLAT && borderWidth > 0 && (width <= 2 * dentro || height <= 2 * dentro || !dentro))
        XFillRectangle(Tk_Display(tkwin), drawable, BRD(border)->bgGC, x, y, (unsigned)width, (unsigned)height);
    if (relief != TK_RELIEF_FLAT) Tk_Draw3DRectangle(tkwin, drawable, border, x, y, width, height, borderWidth, relief);
}
/* faixa de largura w do lado esquerdo de cada aresta (no sentido p[i] -> p[i+1]) */
static void faixa(Tk_Window tkwin, Drawable dr, GC g, double ax, double ay, double bx, double by, double off0,
                  double off1) {
    double dx = bx - ax, dy = by - ay, len = hypot(dx, dy);
    if (len == 0 || !g) return;
    double nx = dy / len, ny = -dx / len;   /* esquerda com y para baixo */
    XPoint q[4];
    q[0].x = (short)floor(ax + nx * off0 + 0.5); q[0].y = (short)floor(ay + ny * off0 + 0.5);
    q[1].x = (short)floor(bx + nx * off0 + 0.5); q[1].y = (short)floor(by + ny * off0 + 0.5);
    q[2].x = (short)floor(bx + nx * off1 + 0.5); q[2].y = (short)floor(by + ny * off1 + 0.5);
    q[3].x = (short)floor(ax + nx * off1 + 0.5); q[3].y = (short)floor(ay + ny * off1 + 0.5);
    XFillPolygon(Tk_Display(tkwin), dr, g, q, 4, Convex, CoordModeOrigin);
}
void Tk_Draw3DPolygon(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, XPoint *pointPtr, int numPoints,
                      int borderWidth, int leftRelief) {
    mos_borda *b = BRD(border);
    if (numPoints < 2 || borderWidth <= 0) return;
    sombras(b, tkwin);
    for (int i = 0; i + 1 < numPoints; i++) {
        double ax = pointPtr[i].x, ay = pointPtr[i].y, bx = pointPtr[i + 1].x, by = pointPtr[i + 1].y;
        double dx = bx - ax, dy = by - ay, len = hypot(dx, dy);
        if (len == 0) continue;
        /* a faixa olha para a esquerda; ela é clara se essa esquerda aponta para cima/esquerda (relevo alto) */
        double nx = dy / len, ny = -dx / len;
        int para_cima = nx + ny < 0;
        GC claro = b->claroGC, escuro = b->escuroGC;
        switch (leftRelief) {
        case TK_RELIEF_RAISED: faixa(tkwin, drawable, para_cima ? escuro : claro, ax, ay, bx, by, 0, borderWidth); break;
        case TK_RELIEF_SUNKEN: faixa(tkwin, drawable, para_cima ? claro : escuro, ax, ay, bx, by, 0, borderWidth); break;
        case TK_RELIEF_RIDGE:
            faixa(tkwin, drawable, para_cima ? escuro : claro, ax, ay, bx, by, 0, borderWidth / 2.0);
            faixa(tkwin, drawable, para_cima ? claro : escuro, ax, ay, bx, by, borderWidth / 2.0, borderWidth);
            break;
        case TK_RELIEF_GROOVE:
            faixa(tkwin, drawable, para_cima ? claro : escuro, ax, ay, bx, by, 0, borderWidth / 2.0);
            faixa(tkwin, drawable, para_cima ? escuro : claro, ax, ay, bx, by, borderWidth / 2.0, borderWidth);
            break;
        case TK_RELIEF_SOLID: faixa(tkwin, drawable, gc_solido(tkwin, b), ax, ay, bx, by, 0, borderWidth); break;
        default: faixa(tkwin, drawable, b->bgGC, ax, ay, bx, by, 0, borderWidth); break;
        }
    }
}
void Tk_Fill3DPolygon(Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, XPoint *pointPtr, int numPoints,
                      int borderWidth, int leftRelief) {
    XFillPolygon(Tk_Display(tkwin), drawable, BRD(border)->bgGC, pointPtr, numPoints, Complex, CoordModeOrigin);
    if (leftRelief != TK_RELIEF_FLAT) Tk_Draw3DPolygon(tkwin, drawable, border, pointPtr, numPoints, borderWidth, leftRelief);
}
void TkDrawInsetFocusHighlight(Tk_Window tkwin, GC gc, int width, Drawable drawable, int padding) {
    if (width <= 0) return;
    Display *d = Tk_Display(tkwin);
    int w = Tk_Width(tkwin), h = Tk_Height(tkwin);
    XRectangle r[4] = {
        {(short)padding, (short)padding, (unsigned short)(w - 2 * padding), (unsigned short)width},
        {(short)padding, (short)(h - width - padding), (unsigned short)(w - 2 * padding), (unsigned short)width},
        {(short)padding, (short)(padding + width), (unsigned short)width, (unsigned short)(h - 2 * width - 2 * padding)},
        {(short)(w - width - padding), (short)(padding + width), (unsigned short)width,
         (unsigned short)(h - 2 * width - 2 * padding)},
    };
    if (h - 2 * width - 2 * padding <= 0) {
        XFillRectangles(d, drawable, gc, r, 2);
        return;
    }
    XFillRectangles(d, drawable, gc, r, 4);
}
void Tk_DrawFocusHighlight(Tk_Window tkwin, GC gc, int width, Drawable drawable) {
    TkDrawInsetFocusHighlight(tkwin, gc, width, drawable, 0);
}
void TkpDrawHighlightBorder(Tk_Window tkwin, GC fgGC, GC bgGC, int highlightWidth, Drawable drawable) {
    /* no Aqua o anel de foco tem uma linha de fundo por fora e o realce por dentro */
    if (highlightWidth <= 1) {
        TkDrawInsetFocusHighlight(tkwin, fgGC, highlightWidth, drawable, 0);
        return;
    }
    TkDrawInsetFocusHighlight(tkwin, bgGC, highlightWidth, drawable, 0);
    if (fgGC != bgGC) TkDrawInsetFocusHighlight(tkwin, fgGC, highlightWidth - 1, drawable, 0);
}
void TkpDrawFrame(Tk_Window tkwin, Tk_3DBorder border, int highlightWidth, int borderWidth, int relief) {
    Tk_Fill3DRectangle(tkwin, Tk_WindowId(tkwin), border, highlightWidth, highlightWidth,
                       Tk_Width(tkwin) - 2 * highlightWidth, Tk_Height(tkwin) - 2 * highlightWidth, borderWidth, relief);
}

/* ================================================================ bitmaps */
typedef struct mos_bitmap {
    Pixmap p;
    int w, h;
    Tk_Uid nome;                    /* NULL: de dados (Tk_GetBitmapFromData) */
    const char *fonte;
    Display *display;
    int refs, obj_refs;
    struct mos_bitmap *prox;
} mos_bitmap;
static mos_bitmap *bitmaps;
static Tcl_HashTable predef;
static int predef_ok, n_dados;
/* desenhos originais nos tamanhos do Tk 8.5 (bits XBM, LSB primeiro) */
static char *xbm_de(int w, int h, int (*f)(int x, int y, int w, int h)) {
    int bpl = (w + 7) / 8;
    char *d = mos_tk13_alloc((size_t)(bpl * h) + 1);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (f(x, y, w, h)) d[y * bpl + x / 8] = (char)(d[y * bpl + x / 8] | (1 << (x & 7)));
    return d;
}
static int dentro_circ(double x, double y, double cx, double cy, double r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }
static int f_gray50(int x, int y, int w, int h) { (void)w; (void)h; return ((x + y) & 1) == 0; }
static int f_gray25(int x, int y, int w, int h) { (void)w; (void)h; return (y & 1) == 0 && ((x + (y & 2)) & 3) == 0; }
static int f_gray75(int x, int y, int w, int h) { return !f_gray25(x, y, w, h); }
static int f_gray12(int x, int y, int w, int h) { (void)w; (void)h; return (y & 1) == 0 && ((x + (y & 2) * 2) & 7) == 0; }
static int f_error(int x, int y, int w, int h) {
    double c = (w - 1) / 2.0;
    if (!dentro_circ(x, y, c, c, w / 2.0)) return 0;
    int dx = x - (int)c, dy = y - (int)c;
    int cruz = (dx - dy >= -1 && dx - dy <= 1) || (dx + dy >= -1 && dx + dy <= 1);
    (void)h;
    return !(cruz && dx * dx + dy * dy <= 22);
}
static int f_info(int x, int y, int w, int h) {
    (void)w; (void)h;
    if (y < 4) return dentro_circ(x, y, 3.5, 1.5, 2.2);
    if (y < 7) return 0;
    if (y < 9) return x >= 1 && x <= 5;
    if (y < 19) return x >= 2 && x <= 5;
    return x >= 0 && x <= 7;
}
static int f_warning(int x, int y, int w, int h) {
    (void)w; (void)h;
    if (y < 13) return x >= 1 && x <= 4 && !(y == 0 && (x == 1 || x == 4));
    if (y < 15) return 0;
    return x >= 1 && x <= 4;
}
static int f_question(int x, int y, int w, int h) {
    (void)h;
    double c = (w - 1) / 2.0;
    if (y < 15) {
        double r = 7.5, ri = 4;
        int anel = dentro_circ(x, y, c, 7, r) && !dentro_circ(x, y, c, 7, ri);
        if (anel && y > 8 && x < c) return 0;   /* abre o lado esquerdo de baixo */
        if (y >= 11 && y < 15 && x >= c - 2 && x <= c + 1) return 1;
        return anel;
    }
    if (y < 18) return x >= c - 2 && x <= c + 1;
    if (y < 21) return 0;
    return dentro_circ(x, y, c, 23.5, 2.6);
}
static int f_hourglass(int x, int y, int w, int h) {
    if (y < 2 || y >= h - 2) return 1;
    double meio = (h - 1) / 2.0, t = (y < meio ? meio - y : y - meio) / meio;
    double larg = (w - 4) / 2.0 * t + 1;
    double c = (w - 1) / 2.0;
    int borda = fabs(x - c) <= larg && fabs(x - c) > larg - 1.5;
    int areia = (y > meio + 3 && fabs(x - c) <= larg - 1) || (y < meio && y > 3 && fabs(x - c) <= 1);
    return borda || areia;
}
static int f_questhead(int x, int y, int w, int h) {
    (void)w; (void)h;
    int cabeca = dentro_circ(x, y, 9.5, 8.5, 8.5) || (y > 12 && y < 22 && x >= 5 && x <= 14);
    if (!cabeca) return 0;
    /* um "?" vazado no rosto */
    int vaz = (dentro_circ(x, y, 9.5, 6.5, 3.5) && !dentro_circ(x, y, 9.5, 6.5, 1.6) && !(y > 6 && x < 9.5))
              || (y >= 9 && y <= 12 && x >= 9 && x <= 10) || (y >= 14 && y <= 15 && x >= 9 && x <= 10);
    return !vaz;
}
static void define_predef(const char *nome, int w, int h, const char *dados, int nativo) {
    int novo;
    Tcl_HashEntry *e = Tcl_CreateHashEntry(&predef, nome, &novo);
    TkPredefBitmap *p = novo ? mos_tk13_alloc(sizeof *p) : Tcl_GetHashValue(e);
    p->source = dados;
    p->width = w;
    p->height = h;
    p->native = nativo;
    Tcl_SetHashValue(e, p);
}
static const char *const icones_nativos[] = {"document", "stationery", "edition", "application", "accessory",
                                             "folder", "pfolder", "trash", "floppy", "ramdisk", "cdrom",
                                             "preferences", "querydoc", "stop", "note", "caution", 0};
static void predef_init(void) {
    if (predef_ok) return;
    predef_ok = 1;
    Tcl_InitHashTable(&predef, TCL_STRING_KEYS);
    define_predef("error", 17, 17, xbm_de(17, 17, f_error), 0);
    define_predef("gray75", 16, 16, xbm_de(16, 16, f_gray75), 0);
    define_predef("gray50", 16, 16, xbm_de(16, 16, f_gray50), 0);
    define_predef("gray25", 16, 16, xbm_de(16, 16, f_gray25), 0);
    define_predef("gray12", 16, 16, xbm_de(16, 16, f_gray12), 0);
    define_predef("hourglass", 19, 21, xbm_de(19, 21, f_hourglass), 0);
    define_predef("info", 8, 21, xbm_de(8, 21, f_info), 0);
    define_predef("questhead", 20, 22, xbm_de(20, 22, f_questhead), 0);
    define_predef("question", 17, 27, xbm_de(17, 27, f_question), 0);
    define_predef("warning", 6, 19, xbm_de(6, 19, f_warning), 0);
    TkpDefineNativeBitmaps();
}
Tcl_HashTable *TkGetBitmapPredefTable(void) {
    predef_init();
    return &predef;
}
void TkpDefineNativeBitmaps(void) {
    if (!predef_ok) {
        predef_init();
        return;
    }
    for (int i = 0; icones_nativos[i]; i++) {
        if (Tcl_FindHashEntry(&predef, icones_nativos[i])) continue;
        define_predef(icones_nativos[i], 32, 32, icones_nativos[i], 1);
    }
}
/* pictogramas originais de 32x32 para os ícones nativos */
static int icone_px(const char *n, int x, int y) {
    double cx = x + 0.5, cy = y + 0.5;
    if (!strcmp(n, "stop")) {
        double ax = fabs(cx - 16), ay = fabs(cy - 16);
        int oct = ax <= 14 && ay <= 14 && ax + ay <= 20;
        int barra = cy > 13 && cy < 19 && cx > 7 && cx < 25;
        return oct && !barra;
    }
    if (!strcmp(n, "caution")) {
        int tri = cy >= 3 && cy <= 29 && fabs(cx - 16) <= (cy - 3) / 2 + 0.5;
        int dentro = cy >= 7 && cy <= 27 && fabs(cx - 16) <= (cy - 7) / 2 - 1.5;
        int exc = (fabs(cx - 16) <= 1.5 && cy >= 12 && cy <= 21) || (fabs(cx - 16) <= 1.5 && cy >= 23 && cy <= 25);
        return tri && (!dentro || exc);
    }
    if (!strcmp(n, "note")) {
        int bal = ((cx - 16) * (cx - 16)) / 196 + ((cy - 13) * (cy - 13)) / 100 <= 1;
        int miolo = ((cx - 16) * (cx - 16)) / 144 + ((cy - 13) * (cy - 13)) / 64 <= 1;
        int rabo = cy > 21 && cy < 30 && cx > 8 && cx < 8 + (30 - cy);
        int i = (fabs(cx - 16) <= 1.5 && cy >= 11 && cy <= 18) || (fabs(cx - 16) <= 1.5 && cy >= 7 && cy <= 9);
        return (bal && !miolo) || rabo || i;
    }
    if (!strcmp(n, "folder") || !strcmp(n, "pfolder")) {
        int aba = cy >= 6 && cy <= 9 && cx >= 3 && cx <= 13;
        int corpo = cy >= 9 && cy <= 27 && cx >= 3 && cx <= 29;
        int miolo = cy >= 11 && cy <= 25 && cx >= 5 && cx <= 27;
        int tranca = !strcmp(n, "pfolder") && cy >= 15 && cy <= 22 && cx >= 13 && cx <= 19;
        return aba || (corpo && !miolo) || tranca;
    }
    if (!strcmp(n, "trash")) {
        int tampa = cy >= 5 && cy <= 7 && cx >= 6 && cx <= 26;
        int alca = cy >= 2 && cy <= 5 && cx >= 12 && cx <= 20 && !(cy > 3 && cx > 14 && cx < 18);
        int lata = cy >= 8 && cy <= 29 && cx >= 8 + (cy - 8) / 10 && cx <= 24 - (cy - 8) / 10;
        int fresta = cy >= 11 && cy <= 26 && ((int)cx == 12 || (int)cx == 16 || (int)cx == 20);
        int miolo = cy >= 10 && cy <= 27 && cx >= 10 + (cy - 8) / 10 && cx <= 22 - (cy - 8) / 10;
        return tampa || alca || (lata && (!miolo || fresta));
    }
    if (!strcmp(n, "floppy") || !strcmp(n, "ramdisk") || !strcmp(n, "cdrom")) {
        if (!strcmp(n, "cdrom")) {
            int disco = dentro_circ(cx, cy, 16, 16, 14) && !dentro_circ(cx, cy, 16, 16, 12.5);
            int furo = dentro_circ(cx, cy, 16, 16, 4) && !dentro_circ(cx, cy, 16, 16, 2);
            return disco || furo;
        }
        int caixa = cx >= 3 && cx <= 29 && cy >= 3 && cy <= 29;
        int miolo = cx >= 5 && cx <= 27 && cy >= 5 && cy <= 27;
        int etiqueta = !strcmp(n, "floppy") ? (cx >= 9 && cx <= 23 && cy >= 5 && cy <= 12) : (cy >= 14 && cy <= 18 && ((int)cx % 4) < 2 && cx >= 7 && cx <= 25);
        return (caixa && !miolo) || etiqueta;
    }
    if (!strcmp(n, "preferences")) {
        double r = hypot(cx - 16, cy - 16), a = atan2(cy - 16, cx - 16);
        int dente = r < 13 && cos(8 * a) > 0.3;
        return (r < 10 && r > 4) || (dente && r > 9);
    }
    if (!strcmp(n, "application") || !strcmp(n, "accessory")) {
        int losango = fabs(cx - 16) + fabs(cy - 16) <= 14 && fabs(cx - 16) + fabs(cy - 16) >= 12;
        int mao = !strcmp(n, "accessory") && fabs(cx - 16) + fabs(cy - 16) <= 5;
        return losango || mao;
    }
    /* documento (document, stationery, edition, querydoc): folha com o canto dobrado */
    int folha = cx >= 6 && cx <= 26 && cy >= 2 && cy <= 30 && !(cx > 20 && cy < 2 + (cx - 20));
    int miolo = cx >= 8 && cx <= 24 && cy >= 4 && cy <= 28 && !(cx > 18 && cy < 10 - (24 - cx) + 2);
    int dobra = cx >= 20 && cy >= 2 && cy <= 8 && fabs((cx - 20) - (cy - 2)) <= 1;
    int extra = 0;
    if (!strcmp(n, "stationery")) extra = cy >= 12 && cy <= 26 && ((int)cy % 4) == 0 && cx >= 10 && cx <= 22;
    if (!strcmp(n, "edition")) extra = cx >= 11 && cx <= 21 && cy >= 13 && cy <= 23 && !(cx > 12 && cx < 20 && cy > 14 && cy < 22);
    if (!strcmp(n, "querydoc")) extra = (dentro_circ(cx, cy, 16, 15, 4.5) && !dentro_circ(cx, cy, 16, 15, 2.5) && !(cy > 15 && cx < 16)) || (fabs(cx - 16) <= 1 && cy >= 19 && cy <= 21) || (fabs(cx - 16) <= 1 && cy >= 23 && cy <= 25);
    return (folha && !miolo) || dobra || extra;
}
Pixmap TkpCreateNativeBitmap(Display *display, const char *source) {
    Pixmap p = Tk_GetPixmap(display, None, 32, 32, 1);
    MacDrawable *md = mos_tk13_md(p);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) md->pix[y * 32 + x] = (unsigned)icone_px(source, x, y);
    return p;
}
Pixmap TkpGetNativeAppBitmap(Display *display, const char *name, int *width, int *height) {
    for (int i = 0; icones_nativos[i]; i++)
        if (!strcmp(name, icones_nativos[i])) {
            *width = *height = 32;
            return TkpCreateNativeBitmap(display, icones_nativos[i]);
        }
    return None;
}
/* XBM: "#define nome_width N", "#define nome_height N", "_x_hot"/"_y_hot" e "static char nome_bits[] = {...}" */
char *TkGetBitmapData(Tcl_Interp *interp, char *string, char *fileName, int *widthPtr, int *heightPtr, int *hotXPtr,
                      int *hotYPtr) {
    char *texto = string;
    Tcl_Obj *conteudo = 0;
    if (!texto) {
        Tcl_Channel ch = Tcl_OpenFileChannel(interp, fileName, "r", 0);
        if (!ch) return 0;
        conteudo = Tcl_NewObj();
        Tcl_IncrRefCount(conteudo);
        Tcl_ReadChars(ch, conteudo, -1, 0);
        Tcl_Close(0, ch);
        texto = Tcl_GetString(conteudo);
    }
    int w = -1, h = -1, hx = -1, hy = -1;
    char *p = texto, *dados = 0;
    while (*p) {
        while (*p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ',')) p++;
        if (!*p) break;
        if (!strncmp(p, "#define", 7)) {
            p += 7;
            while (*p == ' ' || *p == '\t') p++;
            char *nome = p;
            while (*p && *p != ' ' && *p != '\t') p++;
            size_t ln = (size_t)(p - nome);
            long v = strtol(p, &p, 0);
            if (ln >= 6 && !strncmp(nome + ln - 6, "_width", 6)) w = (int)v;
            else if (ln >= 7 && !strncmp(nome + ln - 7, "_height", 7)) h = (int)v;
            else if (ln >= 6 && !strncmp(nome + ln - 6, "_x_hot", 6)) hx = (int)v;
            else if (ln >= 6 && !strncmp(nome + ln - 6, "_y_hot", 6)) hy = (int)v;
            continue;
        }
        /* como no Tk, as palavras se separam por espaço ou vírgula e a abertura tem de ser a palavra "{"
           sozinha ("{0x01,0x02}" sem espaço é erro de formato, medido) */
        char *ch = p;
        for (;;) {
            ch = strchr(ch, '{');
            if (!ch) break;
            int antes = ch == texto || strchr(" \t\n\r,", ch[-1]) != 0;
            int depois = ch[1] == 0 || strchr(" \t\n\r,", ch[1]) != 0;
            if (antes && depois) break;
            ch++;
        }
        if (!ch || w <= 0 || h <= 0) break;
        p = ch + 1;
        int bpl = (w + 7) / 8, total = bpl * h, k = 0;
        dados = Tcl_Alloc((unsigned)total + 1);
        memset(dados, 0, (size_t)total + 1);
        while (*p && *p != '}' && k < total) {
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ',') p++;
            if (*p == '}' || !*p) break;
            char *f;
            long v = strtol(p, &f, 0);
            if (f == p) {
                Tcl_Free(dados);
                dados = 0;
                break;
            }
            dados[k++] = (char)v;
            p = f;
        }
        if (dados && k < total) {
            Tcl_Free(dados);
            dados = 0;
        }
        break;
    }
    if (conteudo) Tcl_DecrRefCount(conteudo);
    if (!dados) {
        if (interp) {
            if (fileName) mos_tk13_erro(interp, "format error in bitmap data; looks like it's an obsolete X10 bitmap file");
            else mos_tk13_erro(interp, "format error in bitmap data");
        }
        return 0;
    }
    *widthPtr = w;
    *heightPtr = h;
    if (hotXPtr) *hotXPtr = hx;
    if (hotYPtr) *hotYPtr = hy;
    return dados;
}
int TkReadBitmapFile(Display *display, Drawable d, const char *filename, unsigned int *width_return,
                     unsigned int *height_return, Pixmap *bitmap_return, int *x_hot_return, int *y_hot_return) {
    int w, h;
    char *dados = TkGetBitmapData(0, 0, (char *)filename, &w, &h, x_hot_return, y_hot_return);
    if (!dados) return BitmapFileInvalid;
    *width_return = (unsigned)w;
    *height_return = (unsigned)h;
    *bitmap_return = XCreateBitmapFromData(display, d, dados, (unsigned)w, (unsigned)h);
    Tcl_Free(dados);
    return BitmapSuccess;
}
Pixmap Tk_GetBitmap(Tcl_Interp *interp, Tk_Window tkwin, const char *str) {
    Tk_Uid nome = Tk_GetUid(str);
    Display *dpy = Tk_Display(tkwin);
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->nome == nome && b->display == dpy) {
            b->refs++;
            return b->p;
        }
    predef_init();
    Pixmap p = None;
    int w = 0, h = 0;
    if (str[0] == '@') {
        if (interp && Tcl_IsSafe(interp)) {
            mos_tk13_erro(interp, "can't specify bitmap with '@' in a safe interpreter");
            return None;
        }
        Tcl_DString ds;
        const char *arq = Tcl_TranslateFileName(interp, str + 1, &ds);
        if (!arq) return None;
        unsigned uw, uh;
        int hx, hy;
        int r = TkReadBitmapFile(dpy, RootWindowOfScreen(Tk_Screen(tkwin)), arq, &uw, &uh, &p, &hx, &hy);
        Tcl_DStringFree(&ds);
        if (r != BitmapSuccess) {
            mos_tk13_erro(interp, "error reading bitmap file \"%s\"", str + 1);
            return None;
        }
        w = (int)uw;
        h = (int)uh;
    } else {
        Tcl_HashEntry *e = Tcl_FindHashEntry(&predef, str);
        if (!e) {
            p = TkpGetNativeAppBitmap(dpy, str, &w, &h);
            if (p == None) {
                mos_tk13_erro(interp, "bitmap \"%s\" not defined", str);
                return None;
            }
        } else {
            TkPredefBitmap *pd = Tcl_GetHashValue(e);
            if (pd->native) p = TkpCreateNativeBitmap(dpy, pd->source);
            else p = XCreateBitmapFromData(dpy, RootWindowOfScreen(Tk_Screen(tkwin)), pd->source,
                                           (unsigned)pd->width, (unsigned)pd->height);
            w = pd->width;
            h = pd->height;
        }
    }
    mos_bitmap *b = mos_tk13_alloc(sizeof *b);
    b->p = p;
    b->w = w;
    b->h = h;
    b->nome = nome;
    b->display = dpy;
    b->refs = 1;
    b->prox = bitmaps;
    bitmaps = b;
    return p;
}
int Tk_DefineBitmap(Tcl_Interp *interp, const char *name, const char *source, int width, int height) {
    predef_init();
    int novo;
    Tcl_HashEntry *e = Tcl_CreateHashEntry(&predef, name, &novo);
    if (!novo) {
        mos_tk13_erro(interp, "bitmap \"%s\" is already defined", name);
        return TCL_ERROR;
    }
    TkPredefBitmap *p = mos_tk13_alloc(sizeof *p);
    p->source = source;
    p->width = width;
    p->height = height;
    p->native = 0;
    Tcl_SetHashValue(e, p);
    return TCL_OK;
}
Pixmap Tk_GetBitmapFromData(Tcl_Interp *interp, Tk_Window tkwin, const char *source, int width, int height) {
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->fonte == source && b->w == width && b->h == height && b->display == Tk_Display(tkwin)) {
            b->refs++;
            return b->p;
        }
    char nome[32];
    snprintf(nome, sizeof nome, "_tk%d", n_dados++);
    if (Tk_DefineBitmap(interp, nome, source, width, height) != TCL_OK) return None;
    Pixmap p = Tk_GetBitmap(interp, tkwin, nome);
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->p == p) b->fonte = source;
    return p;
}
static mos_bitmap *acha_bitmap(Display *d, Pixmap p) {
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->p == p && b->display == d) return b;
    return 0;
}
const char *Tk_NameOfBitmap(Display *display, Pixmap bitmap) {
    mos_bitmap *b = acha_bitmap(display, bitmap);
    if (!b) Tcl_Panic("Tk_NameOfBitmap received unknown bitmap argument");
    return b->nome;
}
void Tk_SizeOfBitmap(Display *display, Pixmap bitmap, int *widthPtr, int *heightPtr) {
    mos_bitmap *b = acha_bitmap(display, bitmap);
    if (!b) Tcl_Panic("Tk_SizeOfBitmap received unknown bitmap argument");
    *widthPtr = b->w;
    *heightPtr = b->h;
}
void Tk_FreeBitmap(Display *display, Pixmap bitmap) {
    for (mos_bitmap **pp = &bitmaps; *pp; pp = &(*pp)->prox)
        if ((*pp)->p == bitmap && (*pp)->display == display) {
            mos_bitmap *b = *pp;
            if (--b->refs > 0) return;
            *pp = b->prox;
            Tk_FreePixmap(display, b->p);
            free(b);
            return;
        }
    Tcl_Panic("Tk_FreeBitmap received unknown bitmap argument");
}
Pixmap Tk_AllocBitmapFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr) {
    Pixmap p = Tk_GetBitmap(interp, tkwin, Tcl_GetString(objPtr));
    if (p) acha_bitmap(Tk_Display(tkwin), p)->obj_refs++;
    return p;
}
Pixmap Tk_GetBitmapFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Uid n = Tk_GetUid(Tcl_GetString(objPtr));
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->nome == n && b->display == Tk_Display(tkwin)) return b->p;
    return None;
}
void Tk_FreeBitmapFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Pixmap p = Tk_GetBitmapFromObj(tkwin, objPtr);
    if (p == None) return;
    mos_bitmap *b = acha_bitmap(Tk_Display(tkwin), p);
    if (b->obj_refs > 0) b->obj_refs--;
    Tk_FreeBitmap(Tk_Display(tkwin), p);
}
Tcl_Obj *TkDebugBitmap(Tk_Window tkwin, char *name) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tk_Uid n = Tk_GetUid(name);
    for (mos_bitmap *b = bitmaps; b; b = b->prox)
        if (b->nome == n && b->display == Tk_Display(tkwin)) Tcl_ListObjAppendElement(0, l, debug_par(b->refs, b->obj_refs));
    return l;
}
void *TkMacOSXMakeStippleMap(Drawable d1, Drawable d2) {
    /* mapa de stipple do tamanho do drawable: 1 byte por pixel, o stipple ladrilhado a partir de (0, 0) */
    MacDrawable *alvo = mos_tk13_md(d1), *st = mos_tk13_md(d2);
    if (!alvo || !st || !st->pix || st->w <= 0 || st->h <= 0) return 0;
    int w = alvo->winPtr ? alvo->winPtr->changes.width : alvo->w, h = alvo->winPtr ? alvo->winPtr->changes.height : alvo->h;
    unsigned char *m = mos_tk13_alloc((size_t)(w > 0 ? w : 1) * (size_t)(h > 0 ? h : 1));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) m[y * w + x] = st->pix[(y % st->h) * st->w + (x % st->w)] ? 1 : 0;
    return m;
}

/* ================================================================ cursores */
static const char *const cursores_x[] = {
    "X_cursor", "arrow", "based_arrow_down", "based_arrow_up", "boat", "bogosity", "bottom_left_corner",
    "bottom_right_corner", "bottom_side", "bottom_tee", "box_spiral", "center_ptr", "circle", "clock", "coffee_mug",
    "cross", "cross_reverse", "crosshair", "diamond_cross", "dot", "dotbox", "double_arrow", "draft_large",
    "draft_small", "draped_box", "exchange", "fleur", "gobbler", "gumby", "hand1", "hand2", "heart", "icon",
    "iron_cross", "left_ptr", "left_side", "left_tee", "leftbutton", "ll_angle", "lr_angle", "man", "middlebutton",
    "mouse", "pencil", "pirate", "plus", "question_arrow", "right_ptr", "right_side", "right_tee", "rightbutton",
    "rtl_logo", "sailboat", "sb_down_arrow", "sb_h_double_arrow", "sb_left_arrow", "sb_right_arrow", "sb_up_arrow",
    "sb_v_double_arrow", "shuttle", "sizing", "spider", "spraycan", "star", "target", "tcross", "top_left_arrow",
    "top_left_corner", "top_right_corner", "top_side", "top_tee", "trek", "ul_angle", "umbrella", "ur_angle", "watch",
    "xterm", "none", "ibeam", "text", "cross-hair", "copyarrow", "aliasarrow", "contextualmenuarrow", "movearrow",
    "notallowed", "poof", "countingupanddownhand", "spinning", "resizeleft", "resizeright", "resizeleftright",
    "resizeup", "resizedown", "resizeupdown", "openhand", "closedhand", "pointinghand", 0};
/* cursor do AppKit equivalente (nomes dos métodos de classe do NSCursor) */
static const char *ns_do_cursor(const char *n) {
    static const char *const m[][2] = {
        {"xterm", "IBeamCursor"}, {"ibeam", "IBeamCursor"}, {"text", "IBeamCursor"},
        {"crosshair", "crosshairCursor"}, {"cross", "crosshairCursor"}, {"cross-hair", "crosshairCursor"},
        {"tcross", "crosshairCursor"}, {"plus", "crosshairCursor"},
        {"hand1", "pointingHandCursor"}, {"hand2", "pointingHandCursor"}, {"pointinghand", "pointingHandCursor"},
        {"openhand", "openHandCursor"}, {"closedhand", "closedHandCursor"}, {"fleur", "openHandCursor"},
        {"sb_h_double_arrow", "resizeLeftRightCursor"}, {"resizeleftright", "resizeLeftRightCursor"},
        {"sb_v_double_arrow", "resizeUpDownCursor"}, {"resizeupdown", "resizeUpDownCursor"},
        {"double_arrow", "resizeUpDownCursor"}, {"resizeleft", "resizeLeftCursor"}, {"left_side", "resizeLeftCursor"},
        {"resizeright", "resizeRightCursor"}, {"right_side", "resizeRightCursor"}, {"resizeup", "resizeUpCursor"},
        {"top_side", "resizeUpCursor"}, {"resizedown", "resizeDownCursor"}, {"bottom_side", "resizeDownCursor"},
        {"notallowed", "operationNotAllowedCursor"}, {"pirate", "operationNotAllowedCursor"},
        {"X_cursor", "operationNotAllowedCursor"}, {"copyarrow", "dragCopyCursor"}, {"aliasarrow", "dragLinkCursor"},
        {"contextualmenuarrow", "contextualMenuCursor"}, {"poof", "disappearingItemCursor"},
        {"none", "-"}, {0, 0}};
    for (int i = 0; m[i][0]; i++)
        if (!strcmp(n, m[i][0])) return m[i][1];
    return "arrowCursor";
}
typedef struct mos_cursor {
    TkCursor info;                  /* primeiro: o TkCursor do tkInt.h */
    char *nome;
    const char *ns;
    Tk_Uid uid;
    int fg_bg;
    struct mos_cursor *prox;
} mos_cursor;
static mos_cursor *cursores;
TkCursor *TkGetCursorByName(Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid string) {
    int argc;
    const char **argv;
    if (Tcl_SplitList(interp, string, &argc, &argv) != TCL_OK) return 0;
    if (argc < 1 || argc > 3) goto ruim;
    int ok = 0;
    for (int i = 0; cursores_x[i]; i++)
        if (!strcmp(argv[0], cursores_x[i])) ok = 1;
    if (!ok) goto ruim;
    for (int i = 1; i < argc; i++) {
        XColor c;
        if (!XParseColor(Tk_Display(tkwin), Tk_Colormap(tkwin), argv[i], &c) && !cor_sistema(argv[i], &c)) {
            mos_tk13_erro(interp, "invalid color name \"%s\"", argv[i]);
            Tcl_Free((char *)argv);
            return 0;
        }
    }
    mos_cursor *c = mos_tk13_alloc(sizeof *c);
    c->nome = mos_tk13_strdup(argv[0]);
    c->ns = ns_do_cursor(argv[0]);
    c->fg_bg = argc - 1;
    c->info.cursor = (Tk_Cursor)c;
    c->info.display = Tk_Display(tkwin);
    Tcl_Free((char *)argv);
    return &c->info;
ruim:
    Tcl_Free((char *)argv);
    mos_tk13_erro(interp, "bad cursor spec \"%s\"", string);
    return 0;
}
TkCursor *TkCreateCursorFromData(Tk_Window tkwin, const char *source, const char *mask, int width, int height, int xHot,
                                 int yHot, XColor fg, XColor bg) {
    (void)source; (void)mask; (void)xHot; (void)yHot; (void)fg; (void)bg;
    if (width <= 0 || height <= 0) return 0;
    mos_cursor *c = mos_tk13_alloc(sizeof *c);
    c->nome = mos_tk13_strdup("");
    /* o AppKit do mOS não monta NSCursor a partir de bits: o cursor de dados aparece como a seta */
    c->ns = "arrowCursor";
    c->info.cursor = (Tk_Cursor)c;
    c->info.display = Tk_Display(tkwin);
    return &c->info;
}
void TkpFreeCursor(TkCursor *cursorPtr) {
    mos_cursor *c = (mos_cursor *)cursorPtr;
    free(c->nome);
    c->nome = 0;
}
Tk_Cursor Tk_GetCursor(Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid str) {
    for (mos_cursor *c = cursores; c; c = c->prox)
        if (c->uid == str && c->info.display == Tk_Display(tkwin)) {
            c->info.resourceRefCount++;
            return c->info.cursor;
        }
    if (!*str) {
        mos_tk13_erro(interp, "bad cursor spec \"\"");
        return None;
    }
    TkCursor *t = TkGetCursorByName(interp, tkwin, str);
    if (!t) return None;
    mos_cursor *c = (mos_cursor *)t;
    c->uid = str;
    c->info.resourceRefCount = 1;
    c->prox = cursores;
    cursores = c;
    return c->info.cursor;
}
Tk_Cursor Tk_GetCursorFromData(Tcl_Interp *interp, Tk_Window tkwin, const char *source, const char *mask, int width,
                               int height, int xHot, int yHot, Tk_Uid fg, Tk_Uid bg) {
    XColor f, b;
    if (!XParseColor(Tk_Display(tkwin), Tk_Colormap(tkwin), fg, &f)) {
        mos_tk13_erro(interp, "invalid color name \"%s\"", fg);
        return None;
    }
    if (!XParseColor(Tk_Display(tkwin), Tk_Colormap(tkwin), bg, &b)) {
        mos_tk13_erro(interp, "invalid color name \"%s\"", bg);
        return None;
    }
    TkCursor *t = TkCreateCursorFromData(tkwin, source, mask, width, height, xHot, yHot, f, b);
    if (!t) {
        mos_tk13_erro(interp, "couldn't create cursor from data");
        return None;
    }
    mos_cursor *c = (mos_cursor *)t;
    c->info.resourceRefCount = 1;
    c->prox = cursores;
    cursores = c;
    return c->info.cursor;
}
static mos_cursor *acha_cursor(Tk_Cursor cur) {
    for (mos_cursor *c = cursores; c; c = c->prox)
        if (c->info.cursor == cur) return c;
    return 0;
}
const char *Tk_NameOfCursor(Display *display, Tk_Cursor cursor) {
    (void)display;
    mos_cursor *c = acha_cursor(cursor);
    if (c && c->uid) return c->uid;
    static char buf[40];
    snprintf(buf, sizeof buf, "cursor id %p", (void *)cursor);
    return buf;
}
void Tk_FreeCursor(Display *display, Tk_Cursor cursor) {
    (void)display;
    for (mos_cursor **pp = &cursores; *pp; pp = &(*pp)->prox)
        if ((*pp)->info.cursor == cursor) {
            mos_cursor *c = *pp;
            if (--c->info.resourceRefCount > 0) return;
            *pp = c->prox;
            TkpFreeCursor(&c->info);
            free(c);
            return;
        }
    Tcl_Panic("Tk_FreeCursor received unknown cursor argument");
}
Tk_Cursor Tk_AllocCursorFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Cursor c = Tk_GetCursor(interp, tkwin, Tk_GetUid(Tcl_GetString(objPtr)));
    if (c) acha_cursor(c)->info.objRefCount++;
    return c;
}
Tk_Cursor Tk_GetCursorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Uid n = Tk_GetUid(Tcl_GetString(objPtr));
    for (mos_cursor *c = cursores; c; c = c->prox)
        if (c->uid == n && c->info.display == Tk_Display(tkwin)) return c->info.cursor;
    return None;
}
void Tk_FreeCursorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    Tk_Cursor c = Tk_GetCursorFromObj(tkwin, objPtr);
    if (!c) return;
    mos_cursor *m = acha_cursor(c);
    if (m->info.objRefCount > 0) m->info.objRefCount--;
    Tk_FreeCursor(Tk_Display(tkwin), c);
}
Tcl_Obj *TkDebugCursor(Tk_Window tkwin, char *name) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tk_Uid n = Tk_GetUid(name);
    for (mos_cursor *c = cursores; c; c = c->prox)
        if (c->uid == n && c->info.display == Tk_Display(tkwin))
            Tcl_ListObjAppendElement(0, l, debug_par(c->info.resourceRefCount, c->info.objRefCount));
    return l;
}
static const char *cursor_atual;
void TkpSetCursor(TkpCursor cursor) {
    if (mos_tk13_g.cursor_proprio) return;   /* o app tirou do Tk o controle do cursor */
    const char *ns = "arrowCursor";
    mos_cursor *c = (mos_cursor *)cursor;
    if (c && c->ns) ns = c->ns;
    if (cursor_atual && !strcmp(cursor_atual, ns)) return;
    cursor_atual = ns;
    mos_tk13_ns_cursor(ns);
}
void Tk_MacOSXTkOwnsCursor(int tkOwnsIt) {
    mos_tk13_g.cursor_proprio = tkOwnsIt ? 0 : 1;
    cursor_atual = 0;
}
void TkMacOSXInstallCursor(int resizeOverride) {
    cursor_atual = 0;
    if (resizeOverride) {
        mos_tk13_ns_cursor("resizeLeftRightCursor");
        cursor_atual = "resizeLeftRightCursor";
        return;
    }
    TkWindow *w = mos_tk13_g.ponteiro_win;
    while (w && w->atts.cursor == None && !(w->flags & TK_TOP_LEVEL)) w = w->parentPtr;
    TkpSetCursor(w ? (TkpCursor)w->atts.cursor : 0);
}
