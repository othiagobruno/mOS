/*
 * mOS libSystem — Tk 8.5 (onda 13): displays, janelas, árvore de nomes, mapeamento, geometria pedida,
 * coordenadas, Tk_Init/Tk_MainLoop/Tk_MainEx.
 *   A janela do Tk é o TkWindow do tkInt.h; Window e Drawable são o MacDrawable dela (tk_onda13_int.h).
 *   Um display só (":0" = a tela do mOS, uma Screen TrueColor de 24 bits).
 */
#include "tk_onda13_int.h"

mos_tk13_estado mos_tk13_g;

/* ================================================================ utilidades */
void *mos_tk13_alloc(size_t n) {
    void *p = calloc(1, n ? n : 1);
    if (!p) Tcl_Panic("Tk: sem memória (%lu bytes)", (unsigned long)n);
    return p;
}
char *mos_tk13_strdup(const char *s) {
    if (!s) return 0;
    size_t n = strlen(s) + 1;
    char *d = mos_tk13_alloc(n);
    memcpy(d, s, n);
    return d;
}
unsigned long mos_tk13_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (unsigned long)tv.tv_sec * 1000ul + (unsigned long)(tv.tv_usec / 1000);
}
void mos_tk13_erro(Tcl_Interp *interp, const char *fmt, ...) {
    if (!interp) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(buf, -1));
}
unsigned long TkpGetMS(void) { return mos_tk13_ms(); }
Time TkCurrentTime(TkDisplay *dispPtr) {
    if (dispPtr && dispPtr->lastEventTime) return dispPtr->lastEventTime;
    return (Time)mos_tk13_ms();
}

/* ================================================================ Uid */
Tk_Uid Tk_GetUid(const char *str) {
    if (!mos_tk13_g.uids_ok) { Tcl_InitHashTable(&mos_tk13_g.uids, TCL_STRING_KEYS); mos_tk13_g.uids_ok = 1; }
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&mos_tk13_g.uids, str ? str : "", &novo);
    return (Tk_Uid)Tcl_GetHashKey(&mos_tk13_g.uids, h);
}

/* ================================================================ MacDrawable */
MacDrawable *mos_tk13_md(Drawable d) { return (MacDrawable *)(uintptr_t)d; }
TkWindow *mos_tk13_topo_de(TkWindow *w) {
    while (w && !(w->flags & TK_TOP_LEVEL) && w->parentPtr) w = w->parentPtr;
    return w;
}
/* buffer onde o drawable desenha: pix/w/h do dono, origem (ox, oy) e retângulo visível (no buffer) */
int mos_tk13_md_buffer(MacDrawable *md, unsigned int **pix, int *w, int *h, int *ox, int *oy, XRectangle *vis) {
    if (!md) return 0;
    MacDrawable *t = md->toplevel ? md->toplevel : md;
    if (!t->pix) return 0;
    *pix = t->pix;
    *w = t->w;
    *h = t->h;
    *ox = md->xOff;
    *oy = md->yOff;
    int x0 = 0, y0 = 0, x1 = t->w, y1 = t->h;
    if (md->winPtr) {
        /* a janela e os ancestrais até o topo recortam */
        for (TkWindow *p = md->winPtr; p; p = p->parentPtr) {
            MacDrawable *pm = p->privatePtr;
            if (!pm) break;
            int bw = (p == md->winPtr) ? 0 : 0;
            int px0 = pm->xOff - bw, py0 = pm->yOff - bw;
            int px1 = pm->xOff + p->changes.width, py1 = pm->yOff + p->changes.height;
            if (px0 > x0) x0 = px0;
            if (py0 > y0) y0 = py0;
            if (px1 < x1) x1 = px1;
            if (py1 < y1) y1 = py1;
            if (p->flags & TK_TOP_LEVEL) break;
        }
    }
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    vis->x = (short)x0;
    vis->y = (short)y0;
    vis->width = (unsigned short)(x1 - x0);
    vis->height = (unsigned short)(y1 - y0);
    return 1;
}
void mos_tk13_md_sujo(MacDrawable *md) {
    if (!md) return;
    MacDrawable *t = md->toplevel ? md->toplevel : md;
    t->sujo = 1;
}
void mos_tk13_md_redimensiona(MacDrawable *md, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (md->pix && md->w == w && md->h == h) return;
    unsigned int *n = mos_tk13_alloc((size_t)w * (size_t)h * 4);
    if (md->pix) {
        int cw = md->w < w ? md->w : w, ch = md->h < h ? md->h : h;
        for (int y = 0; y < ch; y++) memcpy(n + (size_t)y * w, md->pix + (size_t)y * md->w, (size_t)cw * 4);
        free(md->pix);
    }
    mos_tk13_cg_solta(md);
    md->pix = n;
    md->w = w;
    md->h = h;
    md->sujo = 1;
}
/* posição de cada janela no buffer do topo */
void mos_tk13_recalcula_offsets(TkWindow *w) {
    MacDrawable *md = w->privatePtr;
    if (md) {
        if (w->flags & TK_TOP_LEVEL) {
            md->xOff = md->yOff = 0;
            md->toplevel = md;
        } else if (w->parentPtr && w->parentPtr->privatePtr) {
            MacDrawable *pm = w->parentPtr->privatePtr;
            md->toplevel = pm->toplevel;
            md->xOff = pm->xOff + w->changes.x + w->changes.border_width;
            md->yOff = pm->yOff + w->changes.y + w->changes.border_width;
        }
    }
    for (TkWindow *c = w->childList; c; c = c->nextPtr)
        if (!(c->flags & TK_TOP_LEVEL)) mos_tk13_recalcula_offsets(c);
}
/* janela visível mais funda sob (x, y) do buffer do topo */
TkWindow *mos_tk13_janela_em(TkWindow *topo, int x, int y) {
    TkWindow *achou = topo;
    for (;;) {
        TkWindow *dentro = 0;
        for (TkWindow *c = achou->childList; c; c = c->nextPtr) {
            if ((c->flags & TK_TOP_LEVEL) || !(c->flags & TK_MAPPED) || !c->privatePtr) continue;
            MacDrawable *m = c->privatePtr;
            if (x >= m->xOff && y >= m->yOff && x < m->xOff + c->changes.width && y < m->yOff + c->changes.height)
                dentro = c;             /* a última da lista está por cima */
        }
        if (!dentro) return achou;
        achou = dentro;
    }
}
/* pinta o fundo como o servidor X faz antes do Expose */
void mos_tk13_pinta_fundo(TkWindow *w) {
    MacDrawable *md = w->privatePtr;
    if (!md) return;
    unsigned int *pix;
    int bw, bh, ox, oy;
    XRectangle vis;
    if (!mos_tk13_md_buffer(md, &pix, &bw, &bh, &ox, &oy, &vis)) return;
    if (w->atts.background_pixmap == None && (w->dirtyAtts & CWBackPixmap)) return;  /* fundo "None": não pinta */
    unsigned int cor = mos_tk13_pixel_rgb(w->atts.background_pixel);
    MacDrawable *bgp = (w->atts.background_pixmap && w->atts.background_pixmap != ParentRelative)
                           ? mos_tk13_md(w->atts.background_pixmap) : 0;
    for (int y = vis.y; y < vis.y + vis.height; y++)
        for (int x = vis.x; x < vis.x + vis.width; x++) {
            unsigned int c = cor;
            if (bgp && bgp->pix && bgp->w > 0 && bgp->h > 0)
                c = bgp->pix[((y - oy) % bgp->h + bgp->h) % bgp->h * bgp->w + ((x - ox) % bgp->w + bgp->w) % bgp->w];
            pix[(size_t)y * bw + x] = c;
        }
    mos_tk13_md_sujo(md);
}
void mos_tk13_expose(TkWindow *w, int x, int y, int wd, int ht) {
    if (!w || !(w->flags & TK_MAPPED) || !w->window || (w->flags & TK_ALREADY_DEAD)) return;
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xexpose.type = Expose;
    e.xexpose.serial = LastKnownRequestProcessed(w->display);
    e.xexpose.display = w->display;
    e.xexpose.window = w->window;
    e.xexpose.x = x;
    e.xexpose.y = y;
    e.xexpose.width = wd;
    e.xexpose.height = ht;
    Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
}
/* fundo + Expose para a janela e as filhas mapeadas (sem entrar em outras janelas de topo) */
void mos_tk13_expose_arvore(TkWindow *w) {
    if (!(w->flags & TK_MAPPED) || (w->flags & TK_ALREADY_DEAD)) return;
    mos_tk13_pinta_fundo(w);
    mos_tk13_expose(w, 0, 0, w->changes.width, w->changes.height);
    for (TkWindow *c = w->childList; c; c = c->nextPtr)
        if (!(c->flags & TK_TOP_LEVEL)) mos_tk13_expose_arvore(c);
}
static int visivel_na_tela(TkWindow *w) {
    for (TkWindow *p = w; p; p = p->parentPtr) {
        if (!(p->flags & TK_MAPPED)) return 0;
        if (p->flags & TK_TOP_LEVEL) return 1;
    }
    return 0;
}
static void reexpoe_pai(TkWindow *w) {
    TkWindow *p = (w->flags & TK_TOP_LEVEL) ? 0 : w->parentPtr;
    if (p && visivel_na_tela(p)) mos_tk13_expose_arvore(p);
}

/* ================================================================ displays */
static Visual mos_tk13_visual = {0, 0, TrueColor, 0xff0000, 0x00ff00, 0x0000ff, 8, 256};
static Depth mos_tk13_depths[2];
TkDisplay *TkpOpenDisplay(const char *display_name) {
    Display *dpy = mos_tk13_alloc(sizeof(Display));
    Screen *scr = mos_tk13_alloc(sizeof(Screen));
    int sw = 1440, sh = 900;
    mos_tk13_ns_tela(&sw, &sh);
    mos_tk13_depths[0].depth = 24;
    mos_tk13_depths[0].nvisuals = 1;
    mos_tk13_depths[0].visuals = &mos_tk13_visual;
    mos_tk13_depths[1].depth = 1;
    mos_tk13_depths[1].nvisuals = 1;
    mos_tk13_depths[1].visuals = &mos_tk13_visual;
    mos_tk13_visual.visualid = 0;   /* "winfo visualid" do Aqua: 0x0 (medido) */
    scr->display = dpy;
    scr->width = sw;
    scr->height = sh;
    scr->mwidth = (sw * 254 + 360) / 720;    /* 72 dpi, como o Tk do macOS informa */
    scr->mheight = (sh * 254 + 360) / 720;
    scr->ndepths = 2;
    scr->depths = mos_tk13_depths;
    scr->root_depth = 24;
    scr->root_visual = &mos_tk13_visual;
    scr->cmap = 1;
    scr->white_pixel = 0xffffff;
    scr->black_pixel = 0x000000;
    scr->max_maps = scr->min_maps = 1;
    /* a raiz é um MacDrawable sem buffer, do tamanho da tela */
    MacDrawable *raiz = mos_tk13_alloc(sizeof(MacDrawable));
    raiz->w = sw;
    raiz->h = sh;
    raiz->depth = 24;
    raiz->flags = MD_PIXMAP;
    scr->root = (Window)(uintptr_t)raiz;
    dpy->screens = scr;
    dpy->nscreens = 1;
    dpy->default_screen = 0;
    dpy->display_name = mos_tk13_strdup(display_name && *display_name ? display_name : ":0");
    dpy->vendor = mos_tk13_strdup("mOS");
    dpy->release = 1;
    dpy->proto_major_version = 11;
    dpy->min_keycode = 8;
    dpy->max_keycode = 255;
    dpy->byte_order = LSBFirst;
    dpy->bitmap_unit = 32;
    dpy->bitmap_pad = 32;
    dpy->bitmap_bit_order = LSBFirst;
    dpy->qlen = 0;
    TkDisplay *d = mos_tk13_alloc(sizeof(TkDisplay));
    d->display = dpy;
    d->name = mos_tk13_strdup(dpy->display_name);
    d->lastEventTime = (Time)mos_tk13_ms();
    Tcl_InitHashTable(&d->winTable, TCL_ONE_WORD_KEYS);
    d->metaModMask = Mod1Mask;
    d->altModMask = Mod2Mask;
    d->modeModMask = 0;
    d->lockUsage = LU_CAPS;
    d->refCount = 0;
    d->multipleAtom = d->incrAtom = d->targetsAtom = None;
    return d;
}
static void abre_atomos(TkDisplay *d);
static int app_morta_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    (void)objc;
    mos_tk13_erro(interp, "can't invoke \"%s\" command:  application has been destroyed", Tcl_GetString(objv[0]));
    return TCL_ERROR;
}
static TkDisplay *display_por_nome(const char *nome, Tcl_Interp *interp) {
    const char *n = nome && *nome ? nome : ":0";
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        if (!strcmp(d->name, n)) return d;
    /* como no Aqua, há um display só e qualquer nome de tela (-screen :1, por exemplo) leva a ele (medido) */
    (void)interp;
    if (mos_tk13_g.displays) return mos_tk13_g.displays;
    TkDisplay *d = TkpOpenDisplay(n);
    d->nextPtr = mos_tk13_g.displays;
    mos_tk13_g.displays = d;
    abre_atomos(d);
    mos_tk13_eventos_init();
    return d;
}
void TkpCloseDisplay(TkDisplay *dispPtr) {
    if (!dispPtr) return;
    TkDisplay **pp = &mos_tk13_g.displays;
    while (*pp && *pp != dispPtr) pp = &(*pp)->nextPtr;
    if (*pp) *pp = dispPtr->nextPtr;
    TkGCCleanup(dispPtr);
    TkClipCleanup(dispPtr);
    Tcl_DeleteHashTable(&dispPtr->winTable);
    if (dispPtr->display) {
        free(dispPtr->display->display_name);
        free(dispPtr->display->vendor);
        free((void *)(uintptr_t)dispPtr->display->screens->root);
        free(dispPtr->display->screens);
        free(dispPtr->display);
    }
    free(dispPtr->name);
    free(dispPtr);
}
TkDisplay *TkGetDisplay(Display *display) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        if (d->display == display) return d;
    return 0;
}
TkDisplay *TkGetDisplayList(void) { return mos_tk13_g.displays; }
TkMainInfo *TkGetMainInfoList(void) { return mos_tk13_g.mains; }
const char *TkGetDefaultScreenName(Tcl_Interp *interp, const char *screenName) {
    if (screenName && *screenName) return screenName;
    const char *e = getenv("DISPLAY");
    return e && *e ? e : ":0";
}
const char *Tk_DisplayName(Tk_Window tkwin) { return tkwin ? TKW(tkwin)->dispPtr->name : 0; }
Window XRootWindow(Display *d, int i) { return d && i >= 0 && i < d->nscreens ? d->screens[i].root : None; }
void Tk_GetVRootGeometry(Tk_Window tkwin, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr) {
    Screen *s = Tk_Screen(tkwin);
    *xPtr = *yPtr = 0;
    *widthPtr = s->width;
    *heightPtr = s->height;
}
void TkGetServerInfo(Tcl_Interp *interp, Tk_Window tkwin) {
    char buf[64];
    snprintf(buf, sizeof buf, "QD10R%d mOS", ProtocolVersion(Tk_Display(tkwin)));
    Tcl_SetObjResult(interp, Tcl_NewStringObj(buf, -1));
}
int Tk_GetNumMainWindows(void) { return mos_tk13_g.n_mains; }

/* ================================================================ criação */
static void abre_atomos(TkDisplay *d) {
    Tk_Window w = 0;
    (void)w;
    d->multipleAtom = XInternAtom(d->display, "MULTIPLE", False);
    d->incrAtom = XInternAtom(d->display, "INCR", False);
    d->targetsAtom = XInternAtom(d->display, "TARGETS", False);
    d->timestampAtom = XInternAtom(d->display, "TIMESTAMP", False);
    d->textAtom = XInternAtom(d->display, "TEXT", False);
    d->compoundTextAtom = XInternAtom(d->display, "COMPOUND_TEXT", False);
    d->applicationAtom = XInternAtom(d->display, "TK_APPLICATION", False);
    d->windowAtom = XInternAtom(d->display, "TK_WINDOW", False);
    d->clipboardAtom = XInternAtom(d->display, "CLIPBOARD", False);
    d->utf8Atom = XInternAtom(d->display, "UTF8_STRING", False);
}
TkWindow *TkAllocWindow(TkDisplay *dispPtr, int screenNum, TkWindow *parentPtr) {
    TkWindow *w = mos_tk13_alloc(sizeof(TkWindow));
    w->display = dispPtr->display;
    w->dispPtr = dispPtr;
    w->screenNum = screenNum;
    if (parentPtr && parentPtr->screenNum == screenNum) {
        w->visual = parentPtr->visual;
        w->depth = parentPtr->depth;
        w->atts.colormap = parentPtr->atts.colormap;
    } else {
        w->visual = DefaultVisual(dispPtr->display, screenNum);
        w->depth = DefaultDepth(dispPtr->display, screenNum);
        w->atts.colormap = DefaultColormap(dispPtr->display, screenNum);
    }
    w->window = None;
    w->changes.width = 1;
    w->changes.height = 1;
    w->changes.border_width = 0;
    w->changes.stack_mode = Above;
    w->atts.background_pixmap = None;
    w->atts.background_pixel = 0;
    w->atts.border_pixmap = None;
    w->atts.border_pixel = 0;
    w->atts.bit_gravity = NorthWestGravity;
    w->atts.win_gravity = NorthWestGravity;
    w->atts.backing_store = NotUseful;
    w->atts.event_mask = 0;
    w->atts.cursor = None;
    w->flags = 0;
    w->optionLevel = -1;
    w->reqWidth = 1;
    w->reqHeight = 1;
    dispPtr->refCount++;
    return w;
}
static int nomeia(Tcl_Interp *interp, TkWindow *w, TkWindow *pai, const char *nome) {
    size_t lp = strlen(pai->pathName), ln = strlen(nome);
    char *p = mos_tk13_alloc(lp + ln + 2);
    if (lp == 1 && pai->pathName[0] == '.') snprintf(p, lp + ln + 2, ".%s", nome);
    else snprintf(p, lp + ln + 2, "%s.%s", pai->pathName, nome);
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&pai->mainPtr->nameTable, p, &novo);
    if (!novo) {
        free(p);
        mos_tk13_erro(interp, "window name \"%s\" already exists in parent", nome);
        return TCL_ERROR;
    }
    Tcl_SetHashValue(h, w);
    w->pathName = (char *)Tcl_GetHashKey(&pai->mainPtr->nameTable, h);
    free(p);
    w->nameUid = Tk_GetUid(nome);
    w->mainPtr = pai->mainPtr;
    w->mainPtr->refCount++;
    /* fim da lista de filhos */
    w->parentPtr = pai;
    if (!pai->childList) pai->childList = w;
    else pai->lastChildPtr->nextPtr = w;
    pai->lastChildPtr = w;
    return TCL_OK;
}
static void tags_padrao(TkWindow *w);
static Tk_Window cria_topo(Tcl_Interp *interp, Tk_Window pai, const char *nome, const char *tela, unsigned int flags) {
    const char *sn = TkGetDefaultScreenName(interp, tela);
    TkDisplay *d = display_por_nome(sn, interp);
    if (!d) return 0;
    TkWindow *pw = TKW(pai);
    TkWindow *w = TkAllocWindow(d, 0, pw);
    w->flags |= TK_TOP_LEVEL | TK_HAS_WRAPPER | flags;
    w->classUid = Tk_GetUid("Toplevel");
    if (pw) {
        if (nomeia(interp, w, pw, nome) != TCL_OK) {
            d->refCount--;
            free(w);
            return 0;
        }
    }
    w->changes.x = w->changes.y = 0;
    w->changes.width = w->changes.height = 1;
    TkWmNewWindow(w);
    if (w->mainPtr) tags_padrao(w);
    return (Tk_Window)w;
}
Tk_Window Tk_CreateWindow(Tcl_Interp *interp, Tk_Window parent, const char *name, const char *screenName) {
    TkWindow *pai = TKW(parent);
    if (!pai) {
        mos_tk13_erro(interp, "can't create window: no parent");
        return 0;
    }
    if (pai->flags & TK_ALREADY_DEAD) {
        mos_tk13_erro(interp, "can't create window: parent has been destroyed");
        return 0;
    }
    if (pai->flags & TK_CONTAINER) {
        mos_tk13_erro(interp, "can't create window: its parent has -container = yes");
        return 0;
    }
    if (screenName) return cria_topo(interp, parent, name, screenName, 0);
    TkWindow *w = TkAllocWindow(pai->dispPtr, pai->screenNum, pai);
    if (nomeia(interp, w, pai, name) != TCL_OK) {
        pai->dispPtr->refCount--;
        free(w);
        return 0;
    }
    w->classUid = Tk_GetUid("");    /* a classe vem do Tk_SetClass do widget */
    tags_padrao(w);
    return (Tk_Window)w;
}
Tk_Window Tk_CreateAnonymousWindow(Tcl_Interp *interp, Tk_Window parent, const char *screenName) {
    TkWindow *pai = TKW(parent);
    if (!pai) {
        mos_tk13_erro(interp, "can't create window: no parent");
        return 0;
    }
    if (pai->flags & TK_ALREADY_DEAD) {
        mos_tk13_erro(interp, "can't create window: parent has been destroyed");
        return 0;
    }
    TkWindow *w;
    if (screenName) {
        w = TKW(cria_topo(interp, 0, 0, screenName, TK_ANONYMOUS_WINDOW));
        if (!w) return 0;
        w->mainPtr = pai->mainPtr;
        w->mainPtr->refCount++;
        w->parentPtr = pai;
    } else {
        w = TkAllocWindow(pai->dispPtr, pai->screenNum, pai);
        w->flags |= TK_ANONYMOUS_WINDOW;
        w->mainPtr = pai->mainPtr;
        w->mainPtr->refCount++;
        w->parentPtr = pai;
        w->classUid = Tk_GetUid("");
    }
    if (!pai->childList) pai->childList = w;
    else pai->lastChildPtr->nextPtr = w;
    pai->lastChildPtr = w;
    w->pathName = 0;
    return (Tk_Window)w;
}
Tk_Window Tk_CreateWindowFromPath(Tcl_Interp *interp, Tk_Window tkwin, const char *pathName, const char *screenName) {
    const char *p = strrchr(pathName, '.');
    if (!p) {
        mos_tk13_erro(interp, "bad window path name \"%s\"", pathName);
        return 0;
    }
    size_t n = (size_t)(p - pathName);
    char *pai = mos_tk13_alloc(n + 2);
    if (n == 0) { pai[0] = '.'; pai[1] = 0; }
    else memcpy(pai, pathName, n);
    Tk_Window pw = Tk_NameToWindow(interp, pai, tkwin);
    free(pai);
    if (!pw) return 0;
    if (TKW(pw)->flags & TK_ALREADY_DEAD) {
        mos_tk13_erro(interp, "can't create window: parent has been destroyed");
        return 0;
    }
    if (TKW(pw)->flags & TK_CONTAINER) {
        mos_tk13_erro(interp, "can't create window: its parent has -container = yes");
        return 0;
    }
    if (screenName) return cria_topo(interp, pw, p + 1, screenName, 0);
    return Tk_CreateWindow(interp, pw, p + 1, 0);
}
/* janela principal "." da aplicação */
Tk_Window TkCreateMainWindow(Tcl_Interp *interp, const char *screenName, char *baseName) {
    TkMainInfo *m = mos_tk13_alloc(sizeof(TkMainInfo));
    const char *sn = TkGetDefaultScreenName(interp, screenName);
    TkDisplay *d = display_por_nome(sn, interp);
    if (!d) {
        free(m);
        return 0;
    }
    TkWindow *w = TkAllocWindow(d, 0, 0);
    w->flags |= TK_TOP_LEVEL | TK_HAS_WRAPPER;
    m->winPtr = w;
    m->interp = interp;
    m->refCount = 1;
    Tcl_InitHashTable(&m->nameTable, TCL_STRING_KEYS);
    Tcl_InitHashTable(&m->imageTable, TCL_STRING_KEYS);
    m->deletionEpoch = 0;
    m->strictMotif = 0;
    m->alwaysShowSelection = 0;
    m->nextPtr = mos_tk13_g.mains;
    mos_tk13_g.mains = m;
    mos_tk13_g.n_mains++;
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&m->nameTable, ".", &novo);
    Tcl_SetHashValue(h, w);
    w->pathName = (char *)Tcl_GetHashKey(&m->nameTable, h);
    w->mainPtr = m;
    const char *base = baseName && *baseName ? baseName : "tk";
    w->nameUid = Tk_GetUid(base);
    char cls[256];
    snprintf(cls, sizeof cls, "%s", base);
    if (cls[0] >= 'a' && cls[0] <= 'z') cls[0] = (char)(cls[0] - 'a' + 'A');
    w->classUid = Tk_GetUid(cls);
    TkBindInit(m);
    TkFontPkgInit(m);
    TkStylePkgInit(m);
    TkWmNewWindow(w);
    tags_padrao(w);
    TkFocusFree(0);
    mos_tk13_imagens_init();
    return (Tk_Window)w;
}

/* ================================================================ nomes, classes */
Tk_Window Tk_NameToWindow(Tcl_Interp *interp, const char *pathName, Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (!w || !w->mainPtr) {
        mos_tk13_erro(interp, "NULL main window");
        return 0;
    }
    Tcl_HashEntry *h = Tcl_FindHashEntry(&w->mainPtr->nameTable, pathName);
    if (!h) {
        mos_tk13_erro(interp, "bad window path name \"%s\"", pathName);
        return 0;
    }
    return (Tk_Window)Tcl_GetHashValue(h);
}
Tk_Window Tk_IdToWindow(Display *display, Window window) {
    TkDisplay *d = TkGetDisplay(display);
    if (!d || !window) return 0;
    Tcl_HashEntry *h = Tcl_FindHashEntry(&d->winTable, (char *)(uintptr_t)window);
    return h ? (Tk_Window)Tcl_GetHashValue(h) : 0;
}
Tk_Window Tk_MainWindow(Tcl_Interp *interp) {
    for (TkMainInfo *m = mos_tk13_g.mains; m; m = m->nextPtr)
        if (m->interp == interp) return (Tk_Window)m->winPtr;
    mos_tk13_erro(interp, "this isn't a Tk application");
    return 0;
}
Tcl_Interp *Tk_Interp(Tk_Window tkwin) {
    return tkwin && TKW(tkwin)->mainPtr ? TKW(tkwin)->mainPtr->interp : 0;
}
int Tk_StrictMotif(Tk_Window tkwin) { return tkwin && TKW(tkwin)->mainPtr ? TKW(tkwin)->mainPtr->strictMotif : 0; }
void Tk_SetClass(Tk_Window tkwin, const char *className) {
    TkWindow *w = TKW(tkwin);
    w->classUid = Tk_GetUid(className);
    if (w->flags & TK_WIN_MANAGED) TkWmSetClass(w);
    TkOptionClassChanged(w);
    if (w->numTags && w->tagPtr) tags_padrao(w);
}
void Tk_SetClassProcs(Tk_Window tkwin, Tk_ClassProcs *procs, ClientData instanceData) {
    TKW(tkwin)->classProcsPtr = procs;
    TKW(tkwin)->instanceData = instanceData;
}
int TkGetWindowFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, Tk_Window *windowPtr) {
    Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString(objPtr), tkwin);
    if (!w) return TCL_ERROR;
    *windowPtr = w;
    return TCL_OK;
}
int TkGetDisplayOf(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], Tk_Window *tkwinPtr) {
    if (objc < 1) return 0;
    int n;
    const char *s = Tcl_GetStringFromObj(objv[0], &n);
    if (n >= 2 && n <= 10 && !strncmp(s, "-displayof", (size_t)n)) {
        if (objc < 2) {
            mos_tk13_erro(interp, "value for \"-displayof\" missing");
            return -1;
        }
        Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString(objv[1]), *tkwinPtr);
        if (!w) return -1;
        *tkwinPtr = w;
        return 2;
    }
    return 0;
}
/* bindtags padrão: {caminho classe topo all} (o topo some quando a janela é ela mesma de topo) */
static void tags_padrao(TkWindow *w) {
    if (!w->pathName) return;
    TkFreeBindingTags(w);
    TkWindow *t = mos_tk13_topo_de(w);
    int n = (t && t != w) ? 4 : 3;
    w->tagPtr = mos_tk13_alloc(sizeof(ClientData) * 4);
    int k = 0;
    w->tagPtr[k++] = (ClientData)Tk_GetUid(w->pathName);
    w->tagPtr[k++] = (ClientData)w->classUid;
    if (n == 4) w->tagPtr[k++] = (ClientData)Tk_GetUid(t->pathName);
    w->tagPtr[k++] = (ClientData)Tk_GetUid("all");
    w->numTags = k;
}
void TkFreeBindingTags(TkWindow *winPtr) {
    if (!winPtr->tagPtr) return;
    for (int i = 0; i < winPtr->numTags; i++) {
        const char *s = (const char *)winPtr->tagPtr[i];
        /* tags com '.' que não são uids alocados via ckalloc (bindtags) são guardadas com o prefixo '\001' */
        if (s && s[0] == 1) free((void *)s);
    }
    free(winPtr->tagPtr);
    winPtr->tagPtr = 0;
    winPtr->numTags = 0;
}

/* ================================================================ existir, mapear */
Window TkpMakeWindow(TkWindow *winPtr, Window parent) {
    MacDrawable *md = winPtr->privatePtr;
    if (!md) {
        md = mos_tk13_alloc(sizeof(MacDrawable));
        md->winPtr = winPtr;
        md->depth = winPtr->depth;
        md->refs = 1;
        winPtr->privatePtr = md;
    }
    if (winPtr->flags & TK_TOP_LEVEL) {
        md->toplevel = md;
        mos_tk13_md_redimensiona(md, winPtr->changes.width, winPtr->changes.height);
    } else {
        MacDrawable *pm = winPtr->parentPtr ? winPtr->parentPtr->privatePtr : 0;
        md->toplevel = pm ? pm->toplevel : 0;
    }
    (void)parent;
    return (Window)(uintptr_t)md;
}
void Tk_MakeWindowExist(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (w->window != None) return;
    Window paiId = XRootWindow(w->display, w->screenNum);
    if (!(w->flags & TK_TOP_LEVEL) && w->parentPtr) {
        if (w->parentPtr->window == None) Tk_MakeWindowExist((Tk_Window)w->parentPtr);
        paiId = w->parentPtr->window;
    }
    Tk_ClassCreateProc *cp = Tk_GetClassProc(w->classProcsPtr, createProc);
    if (cp) w->window = cp(tkwin, paiId, w->instanceData);
    else w->window = TkpMakeWindow(w, paiId);
    int novo;
    Tcl_HashEntry *h = Tcl_CreateHashEntry(&w->dispPtr->winTable, (char *)(uintptr_t)w->window, &novo);
    Tcl_SetHashValue(h, w);
    w->dirtyAtts = 0;
    w->dirtyChanges = 0;
    mos_tk13_recalcula_offsets(w);
    /* filhas que já existiam mas foram criadas antes (ordem de empilhamento) */
    for (TkWindow *c = w->childList; c; c = c->nextPtr)
        if (c->window != None && !(c->flags & TK_TOP_LEVEL)) mos_tk13_recalcula_offsets(c);
    if (w->flags & TK_NEED_CONFIG_NOTIFY) {
        w->flags &= ~TK_NEED_CONFIG_NOTIFY;
        TkDoConfigureNotify(w);
    }
}
static void manda_map(TkWindow *w, int tipo) {
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xmap.type = tipo;
    e.xmap.serial = LastKnownRequestProcessed(w->display);
    e.xmap.display = w->display;
    e.xmap.event = w->window;
    e.xmap.window = w->window;
    e.xmap.override_redirect = w->atts.override_redirect;
    Tk_HandleEvent(&e);
}
void Tk_MapWindow(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (w->flags & TK_MAPPED) return;
    if (w->window == None) Tk_MakeWindowExist(tkwin);
    if (w->flags & TK_WIN_MANAGED) {
        /* o wm decide a geometria e mapeia (TkWmMapWindow manda o MapNotify) */
        TkWmMapWindow(w);
        return;
    }
    w->flags |= TK_MAPPED;
    manda_map(w, MapNotify);
    if (visivel_na_tela(w)) mos_tk13_expose_arvore(w);
}
void Tk_UnmapWindow(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (!(w->flags & TK_MAPPED) || (w->flags & TK_ALREADY_DEAD)) return;
    if (w->flags & TK_WIN_MANAGED) {
        TkWmUnmapWindow(w);
        return;
    }
    w->flags &= ~TK_MAPPED;
    manda_map(w, UnmapNotify);
    reexpoe_pai(w);
}
/* depois de o wm decidir: mapeia a janela de topo de fato (tk_onda13_wm.c) */
void mos_tk13_mapeia_topo(TkWindow *w, int sim) {
    if (sim) {
        if (w->flags & TK_MAPPED) return;
        w->flags |= TK_MAPPED;
        manda_map(w, MapNotify);
        mos_tk13_expose_arvore(w);
    } else {
        if (!(w->flags & TK_MAPPED)) return;
        w->flags &= ~TK_MAPPED;
        manda_map(w, UnmapNotify);
    }
}

/* ================================================================ configurar */
void TkDoConfigureNotify(TkWindow *winPtr) {
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xconfigure.type = ConfigureNotify;
    e.xconfigure.serial = LastKnownRequestProcessed(winPtr->display);
    e.xconfigure.send_event = False;
    e.xconfigure.display = winPtr->display;
    e.xconfigure.event = winPtr->window;
    e.xconfigure.window = winPtr->window;
    e.xconfigure.x = winPtr->changes.x;
    e.xconfigure.y = winPtr->changes.y;
    e.xconfigure.width = winPtr->changes.width;
    e.xconfigure.height = winPtr->changes.height;
    e.xconfigure.border_width = winPtr->changes.border_width;
    if (winPtr->changes.stack_mode == Above) e.xconfigure.above = winPtr->changes.sibling;
    else e.xconfigure.above = None;
    e.xconfigure.override_redirect = winPtr->atts.override_redirect;
    Tk_HandleEvent(&e);
}
static void depois_de_mudar(TkWindow *w, int moveu, int redim) {
    if (w->window == None) {
        w->flags |= TK_NEED_CONFIG_NOTIFY;
        return;
    }
    if (w->flags & TK_TOP_LEVEL) {
        MacDrawable *md = w->privatePtr;
        if (redim && md) mos_tk13_md_redimensiona(md, w->changes.width, w->changes.height);
        mos_tk13_recalcula_offsets(w);
        if (md && md->nswin) mos_tk13_ns_quadro(md, w->changes.x, w->changes.y, w->changes.width, w->changes.height);
    } else {
        mos_tk13_recalcula_offsets(w);
    }
    TkDoConfigureNotify(w);
    if ((moveu || redim) && visivel_na_tela(w)) {
        if (w->flags & TK_TOP_LEVEL) mos_tk13_expose_arvore(w);
        else reexpoe_pai(w);
    }
}
void Tk_ConfigureWindow(Tk_Window tkwin, unsigned int valueMask, XWindowChanges *v) {
    TkWindow *w = TKW(tkwin);
    int moveu = 0, redim = 0;
    if (valueMask & CWX) { moveu |= w->changes.x != v->x; w->changes.x = v->x; }
    if (valueMask & CWY) { moveu |= w->changes.y != v->y; w->changes.y = v->y; }
    if (valueMask & CWWidth) { int n = v->width > 0 ? v->width : 1; redim |= w->changes.width != n; w->changes.width = n; }
    if (valueMask & CWHeight) { int n = v->height > 0 ? v->height : 1; redim |= w->changes.height != n; w->changes.height = n; }
    if (valueMask & CWBorderWidth) { redim |= w->changes.border_width != v->border_width; w->changes.border_width = v->border_width; }
    if (valueMask & CWSibling) w->changes.sibling = v->sibling;
    if (valueMask & CWStackMode) w->changes.stack_mode = v->stack_mode;
    w->dirtyChanges |= valueMask;
    if (valueMask & CWStackMode) {
        TkWindow *outro = (valueMask & CWSibling) ? TKW(Tk_IdToWindow(w->display, v->sibling)) : 0;
        Tk_RestackWindow(tkwin, v->stack_mode, (Tk_Window)outro);
    }
    depois_de_mudar(w, moveu, redim);
}
void Tk_MoveWindow(Tk_Window tkwin, int x, int y) {
    TkWindow *w = TKW(tkwin);
    int moveu = w->changes.x != x || w->changes.y != y;
    w->changes.x = x;
    w->changes.y = y;
    w->dirtyChanges |= CWX | CWY;
    depois_de_mudar(w, moveu, 0);
}
void Tk_ResizeWindow(Tk_Window tkwin, int width, int height) {
    TkWindow *w = TKW(tkwin);
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    int redim = w->changes.width != width || w->changes.height != height;
    w->changes.width = width;
    w->changes.height = height;
    w->dirtyChanges |= CWWidth | CWHeight;
    depois_de_mudar(w, 0, redim);
}
void Tk_MoveResizeWindow(Tk_Window tkwin, int x, int y, int width, int height) {
    TkWindow *w = TKW(tkwin);
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    int moveu = w->changes.x != x || w->changes.y != y;
    int redim = w->changes.width != width || w->changes.height != height;
    w->changes.x = x;
    w->changes.y = y;
    w->changes.width = width;
    w->changes.height = height;
    w->dirtyChanges |= CWX | CWY | CWWidth | CWHeight;
    depois_de_mudar(w, moveu, redim);
}
void Tk_SetWindowBorderWidth(Tk_Window tkwin, int width) {
    TkWindow *w = TKW(tkwin);
    w->changes.border_width = width;
    w->dirtyChanges |= CWBorderWidth;
    if (w->window != None) depois_de_mudar(w, 1, 0);
}
void Tk_ChangeWindowAttributes(Tk_Window tkwin, unsigned long m, XSetWindowAttributes *a) {
    TkWindow *w = TKW(tkwin);
    if (m & CWBackPixmap) w->atts.background_pixmap = a->background_pixmap;
    if (m & CWBackPixel) { w->atts.background_pixel = a->background_pixel; w->atts.background_pixmap = None; }
    if (m & CWBorderPixmap) w->atts.border_pixmap = a->border_pixmap;
    if (m & CWBorderPixel) { w->atts.border_pixel = a->border_pixel; w->atts.border_pixmap = None; }
    if (m & CWBitGravity) w->atts.bit_gravity = a->bit_gravity;
    if (m & CWWinGravity) w->atts.win_gravity = a->win_gravity;
    if (m & CWBackingStore) w->atts.backing_store = a->backing_store;
    if (m & CWBackingPlanes) w->atts.backing_planes = a->backing_planes;
    if (m & CWBackingPixel) w->atts.backing_pixel = a->backing_pixel;
    if (m & CWOverrideRedirect) w->atts.override_redirect = a->override_redirect;
    if (m & CWSaveUnder) w->atts.save_under = a->save_under;
    if (m & CWEventMask) w->atts.event_mask = a->event_mask;
    if (m & CWDontPropagate) w->atts.do_not_propagate_mask = a->do_not_propagate_mask;
    if (m & CWColormap) w->atts.colormap = a->colormap;
    if (m & CWCursor) w->atts.cursor = a->cursor;
    w->dirtyAtts |= m;
    if ((m & CWCursor) && w == mos_tk13_g.ponteiro_win) TkpSetCursor((TkpCursor)a->cursor);
}
void Tk_SetWindowBackground(Tk_Window tkwin, unsigned long pixel) {
    XSetWindowAttributes a;
    a.background_pixel = pixel;
    Tk_ChangeWindowAttributes(tkwin, CWBackPixel, &a);
    TKW(tkwin)->dirtyAtts &= ~(unsigned long)CWBackPixmap;
}
void Tk_SetWindowBackgroundPixmap(Tk_Window tkwin, Pixmap pixmap) {
    XSetWindowAttributes a;
    a.background_pixmap = pixmap;
    Tk_ChangeWindowAttributes(tkwin, CWBackPixmap, &a);
}
void Tk_SetWindowBorder(Tk_Window tkwin, unsigned long pixel) {
    XSetWindowAttributes a;
    a.border_pixel = pixel;
    Tk_ChangeWindowAttributes(tkwin, CWBorderPixel, &a);
}
void Tk_SetWindowBorderPixmap(Tk_Window tkwin, Pixmap pixmap) {
    XSetWindowAttributes a;
    a.border_pixmap = pixmap;
    Tk_ChangeWindowAttributes(tkwin, CWBorderPixmap, &a);
}
void Tk_SetWindowColormap(Tk_Window tkwin, Colormap colormap) {
    XSetWindowAttributes a;
    a.colormap = colormap;
    Tk_ChangeWindowAttributes(tkwin, CWColormap, &a);
    if (!(TKW(tkwin)->flags & TK_TOP_LEVEL)) TkWmAddToColormapWindows(TKW(tkwin));
}
int Tk_SetWindowVisual(Tk_Window tkwin, Visual *visual, int depth, Colormap colormap) {
    TkWindow *w = TKW(tkwin);
    if (w->window != None) return 0;    /* só antes de a janela existir */
    w->visual = visual;
    w->depth = depth;
    w->atts.colormap = colormap;
    w->dirtyAtts |= CWColormap;
    return 1;
}
void Tk_DefineCursor(Tk_Window window, Tk_Cursor cursor) {
    XSetWindowAttributes a;
    a.cursor = (XCursor)cursor;
    Tk_ChangeWindowAttributes(window, CWCursor, &a);
}
void Tk_UndefineCursor(Tk_Window window) { Tk_DefineCursor(window, None); }

/* ================================================================ empilhamento */
static void tira_da_lista(TkWindow *w) {
    TkWindow *p = w->parentPtr;
    if (!p) return;
    TkWindow *ant = 0;
    for (TkWindow *c = p->childList; c; ant = c, c = c->nextPtr)
        if (c == w) {
            if (ant) ant->nextPtr = w->nextPtr;
            else p->childList = w->nextPtr;
            if (p->lastChildPtr == w) p->lastChildPtr = ant;
            w->nextPtr = 0;
            return;
        }
}
int Tk_RestackWindow(Tk_Window tkwin, int aboveBelow, Tk_Window other) {
    TkWindow *w = TKW(tkwin), *o = TKW(other);
    if (w->flags & TK_TOP_LEVEL) {
        TkWmRestackToplevel(w, aboveBelow, o);
        return TCL_OK;
    }
    if (o) {
        while (o && o->parentPtr != w->parentPtr) o = o->parentPtr;   /* sobe até um irmão */
        if (!o || o == w) return TCL_ERROR;
    }
    TkWindow *p = w->parentPtr;
    tira_da_lista(w);
    /* a lista vai de baixo para cima (o último é o de cima) */
    if (!o) {
        if (aboveBelow == Above) {
            if (!p->childList) p->childList = w;
            else p->lastChildPtr->nextPtr = w;
            p->lastChildPtr = w;
        } else {
            w->nextPtr = p->childList;
            p->childList = w;
            if (!p->lastChildPtr) p->lastChildPtr = w;
        }
    } else if (aboveBelow == Above) {
        w->nextPtr = o->nextPtr;
        o->nextPtr = w;
        if (p->lastChildPtr == o) p->lastChildPtr = w;
    } else {
        TkWindow *ant = 0;
        for (TkWindow *c = p->childList; c && c != o; c = c->nextPtr) ant = c;
        w->nextPtr = o;
        if (ant) ant->nextPtr = w;
        else p->childList = w;
    }
    if (visivel_na_tela(w)) reexpoe_pai(w);
    return TCL_OK;
}
int TkPositionInTree(TkWindow *winPtr, TkWindow *treePtr) {
    for (TkWindow *p = winPtr; p != treePtr; p = p->parentPtr) {
        if (!p) return TK_GRAB_EXCLUDED;
        if (p->flags & TK_TOP_LEVEL && p->parentPtr == 0) return TK_GRAB_EXCLUDED;
    }
    return TK_GRAB_IN_TREE;
}

/* ================================================================ coordenadas */
void Tk_GetRootCoords(Tk_Window tkwin, int *xPtr, int *yPtr) {
    int x = 0, y = 0;
    for (TkWindow *w = TKW(tkwin); w; w = w->parentPtr) {
        x += w->changes.x + w->changes.border_width;
        y += w->changes.y + w->changes.border_width;
        if (w->flags & TK_TOP_LEVEL) break;
    }
    *xPtr = x;
    *yPtr = y;
}
static TkWindow *topo_em(TkMainInfo *m, int rx, int ry) {
    TkWindow *achou = 0;
    for (TkWmInfo *wm = (TkWmInfo *)m->winPtr->dispPtr->firstWmPtr; wm; wm = wm->prox) {
        TkWindow *t = wm->winPtr;
        if (!t || t->mainPtr != m || !(t->flags & TK_MAPPED)) continue;
        if (rx >= t->changes.x && ry >= t->changes.y && rx < t->changes.x + t->changes.width
            && ry < t->changes.y + t->changes.height)
            achou = t;                  /* a lista do wm vai do de baixo para o de cima */
    }
    return achou;
}
Tk_Window Tk_CoordsToWindow(int rootX, int rootY, Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (!w || !w->mainPtr) return 0;
    TkWindow *t = topo_em(w->mainPtr, rootX, rootY);
    if (!t) return 0;
    return (Tk_Window)mos_tk13_janela_em(t, rootX - t->changes.x, rootY - t->changes.y);
}
Tk_Window Tk_TopCoordsToWindow(Tk_Window tkwin, int rootX, int rootY, int *newX, int *newY) {
    TkWindow *t = TKW(tkwin);
    if (rootX < 0 || rootY < 0 || rootX >= t->changes.width || rootY >= t->changes.height) return 0;
    TkWindow *w = mos_tk13_janela_em(t, rootX, rootY);
    MacDrawable *md = w->privatePtr;
    *newX = rootX - (md ? md->xOff : 0);
    *newY = rootY - (md ? md->yOff : 0);
    return (Tk_Window)w;
}

/* ================================================================ geometria pedida */
void Tk_GeometryRequest(Tk_Window tkwin, int reqWidth, int reqHeight) {
    TkWindow *w = TKW(tkwin);
    if (reqWidth <= 0) reqWidth = 1;
    if (reqHeight <= 0) reqHeight = 1;
    if (w->minReqWidth > 0 && reqWidth < w->minReqWidth) reqWidth = w->minReqWidth;
    if (w->minReqHeight > 0 && reqHeight < w->minReqHeight) reqHeight = w->minReqHeight;
    if (reqWidth == w->reqWidth && reqHeight == w->reqHeight) return;
    w->reqWidth = reqWidth;
    w->reqHeight = reqHeight;
    if (w->geomMgrPtr && w->geomMgrPtr->requestProc) w->geomMgrPtr->requestProc(w->geomData, tkwin);
    else if (w->flags & TK_TOP_LEVEL) mos_tk13_wm_geometria(w);
}
void Tk_SetInternalBorderEx(Tk_Window tkwin, int left, int right, int top, int bottom) {
    TkWindow *w = TKW(tkwin);
    int mudou = left != w->internalBorderLeft || right != w->internalBorderRight || top != w->internalBorderTop
                || bottom != w->internalBorderBottom;
    w->internalBorderLeft = left < 0 ? 0 : left;
    w->internalBorderRight = right < 0 ? 0 : right;
    w->internalBorderTop = top < 0 ? 0 : top;
    w->internalBorderBottom = bottom < 0 ? 0 : bottom;
    /* os gerentes de geometria das filhas recalculam com um ConfigureNotify (como o Tk faz) */
    if (mudou) TkDoConfigureNotify(w);
}
void Tk_SetInternalBorder(Tk_Window tkwin, int width) { Tk_SetInternalBorderEx(tkwin, width, width, width, width); }
void Tk_SetMinimumRequestSize(Tk_Window tkwin, int minWidth, int minHeight) {
    TkWindow *w = TKW(tkwin);
    if (w->minReqWidth == minWidth && w->minReqHeight == minHeight) return;
    w->minReqWidth = minWidth;
    w->minReqHeight = minHeight;
    if (w->geomMgrPtr && w->geomMgrPtr->requestProc) w->geomMgrPtr->requestProc(w->geomData, tkwin);
    else if (w->flags & TK_TOP_LEVEL) mos_tk13_wm_geometria(w);
}
void Tk_ManageGeometry(Tk_Window tkwin, const Tk_GeomMgr *mgrPtr, ClientData clientData) {
    TkWindow *w = TKW(tkwin);
    if (w->geomMgrPtr && mgrPtr && (w->geomMgrPtr != mgrPtr || w->geomData != clientData)
        && w->geomMgrPtr->lostSlaveProc)
        w->geomMgrPtr->lostSlaveProc(w->geomData, tkwin);
    w->geomMgrPtr = mgrPtr;
    w->geomData = clientData;
}
void TkComputeAnchor(Tk_Anchor anchor, Tk_Window tkwin, int padX, int padY, int innerWidth, int innerHeight,
                     int *xPtr, int *yPtr) {
    TkWindow *w = TKW(tkwin);
    switch (anchor) {
    case TK_ANCHOR_NW: case TK_ANCHOR_W: case TK_ANCHOR_SW:
        *xPtr = w->internalBorderLeft + padX;
        break;
    case TK_ANCHOR_N: case TK_ANCHOR_CENTER: case TK_ANCHOR_S:
        *xPtr = (w->changes.width - innerWidth - w->internalBorderLeft - w->internalBorderRight) / 2
                + w->internalBorderLeft;
        break;
    default:
        *xPtr = w->changes.width - w->internalBorderRight - padX - innerWidth;
        break;
    }
    switch (anchor) {
    case TK_ANCHOR_NW: case TK_ANCHOR_N: case TK_ANCHOR_NE:
        *yPtr = w->internalBorderTop + padY;
        break;
    case TK_ANCHOR_W: case TK_ANCHOR_CENTER: case TK_ANCHOR_E:
        *yPtr = (w->changes.height - innerHeight - w->internalBorderTop - w->internalBorderBottom) / 2
                + w->internalBorderTop;
        break;
    default:
        *yPtr = w->changes.height - w->internalBorderBottom - padY - innerHeight;
        break;
    }
}

/* ================================================================ destruição */
typedef struct mos_tk13_cmdreg { Tcl_Command cmd; struct mos_tk13_cmdreg *prox; } mos_tk13_cmdreg;
static void some_da_tabela(TkWindow *w) {
    if (w->window != None) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(&w->dispPtr->winTable, (char *)(uintptr_t)w->window);
        if (h) Tcl_DeleteHashEntry(h);
    }
}
static void libera_janela(char *p) {
    TkWindow *w = (TkWindow *)p;
    free(w);
}
void Tk_DestroyWindow(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (!w || (w->flags & TK_ALREADY_DEAD)) return;
    w->flags |= TK_ALREADY_DEAD;
    TkDisplay *d = w->dispPtr;
    /* filhas primeiro (as de topo também morrem com o pai, menos as de outra aplicação) */
    while (w->childList) {
        TkWindow *c = w->childList;
        if ((c->flags & TK_ALREADY_DEAD) || ((c->flags & TK_TOP_LEVEL) && c->mainPtr != w->mainPtr)) {
            tira_da_lista(c);
            c->parentPtr = 0;
            continue;
        }
        Tk_DestroyWindow((Tk_Window)c);
        if (w->childList == c) {    /* não saiu da lista (proteção) */
            tira_da_lista(c);
            c->parentPtr = 0;
        }
    }
    /* DestroyNotify síncrono para os handlers e as bindings */
    if (w->pathName || (w->flags & TK_ANONYMOUS_WINDOW)) {
        XEvent e;
        memset(&e, 0, sizeof e);
        if (w->window == None) Tk_MakeWindowExist(tkwin);
        e.xdestroywindow.type = DestroyNotify;
        e.xdestroywindow.serial = LastKnownRequestProcessed(w->display);
        e.xdestroywindow.display = w->display;
        e.xdestroywindow.event = w->window;
        e.xdestroywindow.window = w->window;
        Tk_HandleEvent(&e);
    }
    int era_visivel = visivel_na_tela(w);
    if (w->flags & TK_WIN_MANAGED) TkWmDeadWindow(w);
    else if (w->flags & TK_WM_COLORMAP_WINDOW) TkWmRemoveFromColormapWindows(w);
    TkFocusDeadWindow(w);
    TkGrabDeadWindow(w);
    TkPointerDeadWindow(w);
    TkSelDeadWindow(w);
    mos_tk13_geom_morreu(w);
    if (w->geomMgrPtr && w->geomMgrPtr->lostSlaveProc) w->geomMgrPtr->lostSlaveProc(w->geomData, tkwin);
    w->geomMgrPtr = 0;
    TkEventDeadWindow(w);
    if (w->mainPtr) {
        TkBindDeadWindow(w);
        TkOptionDeadWindow(w);
    }
    TkFreeBindingTags(w);
    if (w->flags & TK_MAPPED) w->flags &= ~TK_MAPPED;
    some_da_tabela(w);
    MacDrawable *md = w->privatePtr;
    if (md) {
        if (md->nswin) mos_tk13_ns_destroi(md);
        if (w->flags & TK_TOP_LEVEL) {
            mos_tk13_cg_solta(md);
            free(md->pix);
        }
        free(md);
        w->privatePtr = 0;
    }
    w->window = None;
    TkWindow *pai = w->parentPtr;
    if (pai) tira_da_lista(w);
    if (era_visivel && pai && !(w->flags & TK_TOP_LEVEL) && visivel_na_tela(pai)) mos_tk13_expose_arvore(pai);
    TkMainInfo *m = w->mainPtr;
    if (m) {
        if (w->pathName) {
            Tcl_HashEntry *h = Tcl_FindHashEntry(&m->nameTable, w->pathName);
            if (h) Tcl_DeleteHashEntry(h);
        }
        w->pathName = 0;
        if (m->winPtr == w) {
            /* morreu a principal: a aplicação acaba; os comandos do Tk ficam e respondem
               "can't invoke ... application has been destroyed", como no Tk (TkDeadAppCmd) */
            m->winPtr = 0;
            Tcl_Interp *interp = m->interp;
            if (interp && !Tcl_InterpDeleted(interp)) {
                static const char *const cmds[] = {"bell", "bind", "bindtags", "clipboard", "destroy", "event",
                                                   "focus", "font", "frame", "grab", "image", "label", "lower",
                                                   "option", "pack", "place", "raise", "selection", "send", "tk",
                                                   "tkwait", "toplevel", "update", "winfo", "wm", "canvas",
                                                   "button", 0};
                for (int i = 0; cmds[i]; i++) {
                    Tcl_CmdInfo ci;
                    if (Tcl_GetCommandInfo(interp, cmds[i], &ci))
                        Tcl_CreateObjCommand(interp, cmds[i], app_morta_cmd, 0, 0);
                }
            }
            TkDeleteAllImages(m);
            TkBindFree(m);
            TkFontPkgFree(m);
            TkStylePkgFree(m);
            TkFocusFree(m);
            TkMainInfo **pp = &mos_tk13_g.mains;
            while (*pp && *pp != m) pp = &(*pp)->nextPtr;
            if (*pp) *pp = m->nextPtr;
            mos_tk13_g.n_mains--;
        }
        if (--m->refCount <= 0) {
            Tcl_DeleteHashTable(&m->nameTable);
            Tcl_DeleteHashTable(&m->imageTable);
            free(m);
        }
        w->mainPtr = 0;
    }
    if (d && --d->refCount <= 0 && mos_tk13_g.n_mains == 0) {
        /* o display fica aberto para uma próxima aplicação (como no macOS, onde ele nunca fecha) */
    }
    Tcl_EventuallyFree((ClientData)w, libera_janela);
}
int TkpWindowWasRecentlyDeleted(Window win, TkDisplay *dispPtr) { (void)win; (void)dispPtr; return 0; }
void Tk_FreeXId(Display *display, XID xid) { (void)display; (void)xid; }

/* ================================================================ nome da aplicação */
const char *Tk_SetAppName(Tk_Window tkwin, const char *name) {
    TkWindow *w = TKW(tkwin);
    /* nomes únicos entre as aplicações do processo: "nome", "nome #2"... */
    static char buf[300];
    int n = 1;
    for (;;) {
        if (n == 1) snprintf(buf, sizeof buf, "%s", name);
        else snprintf(buf, sizeof buf, "%s #%d", name, n);
        int usado = 0;
        for (TkMainInfo *m = mos_tk13_g.mains; m; m = m->nextPtr)
            if (m->winPtr && m->winPtr != w && m->winPtr->nameUid && !strcmp(m->winPtr->nameUid, buf)) usado = 1;
        if (!usado) break;
        n++;
    }
    w->nameUid = Tk_GetUid(buf);
    return w->nameUid;
}
void TkpGetAppName(Tcl_Interp *interp, Tcl_DString *name) {
    const char *p = Tcl_GetVar(interp, "argv0", TCL_GLOBAL_ONLY);
    if (!p || !*p) p = "tk";
    else {
        const char *b = strrchr(p, '/');
        if (b) p = b + 1;
    }
    Tcl_DStringAppend(name, p, -1);
}
int TkGetInterpNames(Tcl_Interp *interp, Tk_Window tkwin) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (TkMainInfo *m = mos_tk13_g.mains; m; m = m->nextPtr)
        if (m->winPtr) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(m->winPtr->nameUid, -1));
    (void)tkwin;
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}

/* ================================================================ init */
static int cria_principal(Tcl_Interp *interp) {
    if (Tcl_PkgRequire(interp, "Tcl", "8.5", 0) == 0) return TCL_ERROR;
    /* argv: -name, -display, -geometry, -sync, -use, -class, -colormap, -visual (TK_ARGV) */
    const char *nome = 0, *tela = 0, *geom = 0, *classe = 0, *usar = 0;
    const char *av = Tcl_GetVar2(interp, "argv", 0, TCL_GLOBAL_ONLY);
    if (av) {
        int argc;
        const char **argv;
        if (Tcl_SplitList(interp, av, &argc, &argv) == TCL_OK) {
            Tcl_Obj *resto = Tcl_NewListObj(0, 0);
            int i = 0;
            for (; i < argc; i++) {
                const char *a = argv[i];
                if (!strcmp(a, "--")) { i++; break; }
                if (a[0] != '-' || i + 1 >= argc) break;
                if (!strcmp(a, "-name")) nome = argv[++i];
                else if (!strcmp(a, "-display")) tela = argv[++i];
                else if (!strcmp(a, "-geometry")) geom = argv[++i];
                else if (!strcmp(a, "-class")) classe = argv[++i];
                else if (!strcmp(a, "-use")) usar = argv[++i];
                else if (!strcmp(a, "-colormap") || !strcmp(a, "-visual")) i++;
                else if (!strcmp(a, "-sync")) {}
                else break;
            }
            for (; i < argc; i++) Tcl_ListObjAppendElement(0, resto, Tcl_NewStringObj(argv[i], -1));
            int n;
            Tcl_ListObjLength(0, resto, &n);
            Tcl_SetVar2Ex(interp, "argv", 0, resto, TCL_GLOBAL_ONLY);
            Tcl_SetVar2Ex(interp, "argc", 0, Tcl_NewIntObj(n), TCL_GLOBAL_ONLY);
            /* dados de geometria e nomes ficam guardados para o -geometry */
            nome = nome ? Tk_GetUid(nome) : 0;
            tela = tela ? Tk_GetUid(tela) : 0;
            geom = geom ? Tk_GetUid(geom) : 0;
            classe = classe ? Tk_GetUid(classe) : 0;
            usar = usar ? Tk_GetUid(usar) : 0;
            Tcl_Free((char *)argv);
        }
    }
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    if (!nome) {
        TkpGetAppName(interp, &ds);
        nome = Tk_GetUid(Tcl_DStringValue(&ds));
    }
    Tcl_DStringFree(&ds);
    Tk_Window w = TkCreateMainWindow(interp, tela, (char *)nome);
    if (!w) return TCL_ERROR;
    Tk_SetAppName(w, nome);
    if (classe) Tk_SetClass(w, classe);
    TkWindow *tw = TKW(w);
    if (geom) Tcl_SetVar(interp, "geometry", geom, TCL_GLOBAL_ONLY);
    if (usar && TkpUseWindow(interp, w, usar) != TCL_OK) return TCL_ERROR;
    if (mos_tk13_cmds_init(interp, tw->mainPtr) != TCL_OK) return TCL_ERROR;
    if (geom) {
        char buf[300];
        snprintf(buf, sizeof buf, "wm geometry . %s", geom);
        if (Tcl_Eval(interp, buf) != TCL_OK) return TCL_ERROR;
    }
    if (TkpInit(interp) != TCL_OK) return TCL_ERROR;
    TkpInitializeMenuBindings(interp, tw->mainPtr->bindingTable);
    if (Tcl_PkgProvideEx(interp, "Tk", TK_PATCH_LEVEL, (ClientData)tkStubsPtr) != TCL_OK) return TCL_ERROR;
    Tcl_SetVar(interp, "tk_version", TK_VERSION, TCL_GLOBAL_ONLY);
    Tcl_SetVar(interp, "tk_patchLevel", TK_PATCH_LEVEL, TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tk_library", 0, "/System/Library/Frameworks/Tk.framework/Versions/8.5/Resources/Scripts",
                TCL_GLOBAL_ONLY);
    Tcl_SetVar2(interp, "tk_strictMotif", 0, "0", TCL_GLOBAL_ONLY);
    /* a aplicação nasce mapeada no próximo idle, como no Tk (a janela "." aparece com o tamanho natural) */
    Tcl_DoWhenIdle((Tcl_IdleProc *)Tk_MapWindow, (ClientData)w);
    return TCL_OK;
}
int Tk_Init(Tcl_Interp *interp) {
    if (Tk_MainWindow(interp)) {
        Tcl_ResetResult(interp);
        return TCL_OK;
    }
    Tcl_ResetResult(interp);
    return cria_principal(interp);
}
int Tk_SafeInit(Tcl_Interp *interp) {
    /* no interpretador seguro o Tk funciona, mas o "send" e o "selection" pelo servidor não existem */
    int r = Tk_Init(interp);
    if (r == TCL_OK) {
        Tcl_CmdInfo ci;
        if (Tcl_GetCommandInfo(interp, "send", &ci)) Tcl_DeleteCommand(interp, "send");
    }
    return r;
}
int TkpInit(Tcl_Interp *interp) {
    TkMacOSXInitAppleEvents(interp);
    TkMacOSXInitMenus(interp);
    Tcl_SetVar2(interp, "tcl_platform", "windowingsystem", "aqua", TCL_GLOBAL_ONLY);
    return TCL_OK;
}
void Tk_MainLoop(void) {
    while (Tk_GetNumMainWindows() > 0) Tcl_DoOneEvent(0);
}
void Tk_InitConsoleChannels(Tcl_Interp *interp) {
    /* no macOS o console é o próprio terminal quando há um: os canais padrão do Tcl já são os do processo */
    (void)interp;
}
int Tk_CreateConsoleWindow(Tcl_Interp *interp) {
    /* o console do Tk é uma janela com um text widget; aqui ele é o terminal: "console" ecoa para o stdout */
    (void)interp;
    return TCL_OK;
}
void Tk_MainEx(int argc, char **argv, Tcl_AppInitProc *appInitProc, Tcl_Interp *interp) {
    if (!interp) interp = Tcl_CreateInterp();
    Tcl_FindExecutable(argc > 0 ? argv[0] : 0);
    const char *script = 0;
    int i = 1;
    if (argc > 1 && argv[1][0] != '-') {
        script = argv[1];
        i = 2;
    } else if (argc > 2 && !strcmp(argv[1], "-file")) {
        script = argv[2];
        i = 3;
    }
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (int k = i; k < argc; k++) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(argv[k], -1));
    int n;
    Tcl_ListObjLength(0, l, &n);
    Tcl_SetVar2Ex(interp, "argv", 0, l, TCL_GLOBAL_ONLY);
    Tcl_SetVar2Ex(interp, "argc", 0, Tcl_NewIntObj(n), TCL_GLOBAL_ONLY);
    Tcl_SetVar(interp, "argv0", script ? script : (argc > 0 ? argv[0] : "wish"), TCL_GLOBAL_ONLY);
    Tcl_SetVar(interp, "tcl_interactive", script ? "0" : "1", TCL_GLOBAL_ONLY);
    if (appInitProc && appInitProc(interp) != TCL_OK) {
        Tcl_Channel e = Tcl_GetStdChannel(TCL_STDERR);
        if (e) {
            Tcl_WriteChars(e, "application-specific initialization failed: ", -1);
            Tcl_WriteObj(e, Tcl_GetObjResult(interp));
            Tcl_WriteChars(e, "\n", 1);
        }
    }
    if (script) {
        if (Tcl_EvalFile(interp, script) != TCL_OK) {
            Tcl_Channel e = Tcl_GetStdChannel(TCL_STDERR);
            const char *info = Tcl_GetVar(interp, "errorInfo", TCL_GLOBAL_ONLY);
            if (e) {
                Tcl_WriteChars(e, info ? info : Tcl_GetStringResult(interp), -1);
                Tcl_WriteChars(e, "\n", 1);
            }
            Tcl_DeleteInterp(interp);
            Tcl_Exit(1);
        }
    } else {
        Tcl_SourceRCFile(interp);
    }
    Tk_MainLoop();
    Tcl_DeleteInterp(interp);
    Tcl_Exit(0);
}
int TkCopyAndGlobalEval(Tcl_Interp *interp, char *script) {
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, script, -1);
    int r = Tcl_GlobalEval(interp, Tcl_DStringValue(&ds));
    Tcl_DStringFree(&ds);
    return r;
}
void TkCreateThreadExitHandler(Tcl_ExitProc *proc, ClientData clientData) { Tcl_CreateThreadExitHandler(proc, clientData); }
void TkDeleteThreadExitHandler(Tcl_ExitProc *proc, ClientData clientData) { Tcl_DeleteThreadExitHandler(proc, clientData); }
Tk_Window TkToplevelWindowForCommand(Tcl_Interp *interp, const char *cmdName) {
    Tcl_CmdInfo ci;
    if (!Tcl_GetCommandInfo(interp, cmdName, &ci)) return 0;
    Tk_Window main = Tk_MainWindow(interp);
    if (!main) return 0;
    Tcl_ResetResult(interp);
    Tk_Window w = Tk_NameToWindow(interp, cmdName, main);
    Tcl_ResetResult(interp);
    if (!w || !(TKW(w)->flags & TK_TOP_LEVEL)) return 0;
    return w;
}
void TkQueueEventForAllChildren(TkWindow *winPtr, XEvent *eventPtr) {
    if (!(winPtr->flags & TK_ALREADY_DEAD)) {
        eventPtr->xany.window = winPtr->window;
        Tk_QueueWindowEvent(eventPtr, TCL_QUEUE_TAIL);
    }
    for (TkWindow *c = winPtr->childList; c; c = c->nextPtr)
        if (!(c->flags & TK_TOP_LEVEL)) TkQueueEventForAllChildren(c, eventPtr);
}
