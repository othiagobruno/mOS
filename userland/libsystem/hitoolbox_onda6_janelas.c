/*
 * mOS libSystem — HIToolbox (onda 6): Window Manager do Carbon (MacWindows.h) sobre o NSWindow.
 *   WindowRef é o próprio NSWindow (hitoolbox_onda6.h); o que o AppKit não guarda (classe, atributos, grupo, modalidade,
 *   botões padrão, estado do zoom, proxy, barra de ferramentas) fica no h6_win do registro da janela.
 *   Coordenadas globais do Carbon: origem em cima, à esquerda (h6_global_from_cocoa/h6_cocoa_from_global).
 *   Eventos: as janelas criadas aqui têm um delegate (_CXCarbonWindowDelegate) que traduz o fechar, o ganhar e o
 *   perder o foco e o redimensionar do AppKit em kEventWindowClose/Activated/Deactivated/BoundsChanged para o alvo do
 *   Carbon da janela. A classe é criada na primeira janela (cx_define_class), sem gancho de inicialização.
 */
#include "hitoolbox_onda6.h"

void NSDisableScreenUpdates(void);
void NSEnableScreenUpdates(void);
void h6_views_relayout(void *parent);              /* hitoolbox_onda6_views.c */
id HIShapeCreateWithRect(const h6_R *r);           /* carbon_shape.c */
u32 CGMainDisplayID(void);
h6_R CGDisplayBounds(u32 d);
OSStatus InstallStandardEventHandler(void *target); /* hitoolbox_onda6_obj.c */
id h6_last_nsevent(void);                          /* hitoolbox_onda6_obj.c: último evento do WaitNextEvent */

/* ================================================================ constantes (MacWindows.h, CarbonEvents.h) */
#define W_kAlert 1u
#define W_kMovableAlert 2u
#define W_kModal 3u
#define W_kMovableModal 4u
#define W_kFloating 5u
#define W_kDocument 6u
#define W_kDesktop 7u
#define W_kUtility 8u
#define W_kHelp 10u
#define W_kSheet 11u
#define W_kToolbar 12u
#define W_kPlain 13u
#define W_kOverlay 14u
#define W_kSheetAlert 15u
#define W_kAltPlain 16u
#define W_kSimple 18u
#define W_kDrawer 20u
#define W_kAllClasses 0xFFFFFFFFu

#define WA_CLOSE (1u << 0)
#define WA_HZOOM (1u << 1)
#define WA_VZOOM (1u << 2)
#define WA_COLLAPSE (1u << 3)
#define WA_RESIZE (1u << 4)
#define WA_SIDETITLE (1u << 5)
#define WA_TOOLBARBTN (1u << 6)
#define WA_UNIFIED (1u << 7)
#define WA_METAL (1u << 8)
#define WA_NOTITLE (1u << 9)
#define WA_NOSHADOW (1u << 21)
#define WA_STDHANDLER (1u << 25)
#define WA_IGNORECLICKS (1u << 29)
#define WA_NOCONSTRAIN 0x80000000u

/* WindowRegionCode */
enum { R_TITLEBAR = 0, R_TITLETEXT = 1, R_CLOSE = 2, R_ZOOM = 3, R_DRAG = 5, R_GROW = 6, R_COLLAPSE = 7, R_PROXY = 8,
       R_STRUCT = 32, R_CONTENT = 33, R_UPDATE = 34, R_OPAQUE = 35, R_PORT = 40, R_TBBUTTON = 41 };
/* WindowPartCode */
enum { inDesk = 0, inMenuBar = 1, inContent = 3, inDrag = 4, inGrow = 5, inGoAway = 6, inZoomIn = 7, inZoomOut = 8,
       inCollapseBox = 11, inProxyIcon = 12, inToolbarButton = 13, inStructure = 15 };
/* eventos de janela */
enum { kWinActivated = 5, kWinDeactivated = 6, kWinShown = 24, kWinHidden = 25, kWinBoundsChanged = 27,
       kWinCollapsed = 67, kWinExpanded = 70, kWinClose = 72, kWinClosed = 73, kWinZoomed = 76,
       kWinFocusAcquired = 200, kWinFocusRelinquish = 201, kWinModified = 1007 };
#define W_kEventParamAttributes 0x61747472u      /* 'attr' */
#define W_kEventParamCurrentBounds 0x63726374u   /* 'crct' */
#define W_kEventParamPreviousBounds 0x70726374u  /* 'prct' */
#define W_kEventParamOriginalBounds 0x6f726374u  /* 'orct' */

#define W_TITLE_H 22.0            /* altura da barra de título que o window server do mOS desenha (appkit.c) */

static int responds(id o, const char *sel) { return o && cx_responds(object_getClass(o), sel_registerName(sel)); }
static h6_win *wi_of(void *w) { return h6_wininfo(w); }

/* ================================================================ classes de janela */
static int class_ok(u32 c) {
    switch (c) {
    case W_kAlert: case W_kMovableAlert: case W_kModal: case W_kMovableModal: case W_kFloating: case W_kDocument:
    case W_kDesktop: case W_kUtility: case W_kHelp: case W_kSheet: case W_kToolbar: case W_kPlain: case W_kOverlay:
    case W_kSheetAlert: case W_kAltPlain: case W_kSimple: case W_kDrawer: return 1;
    default: return 0;
    }
}
static int class_floating(u32 c) { return c == W_kFloating || c == W_kUtility || c == W_kToolbar || c == W_kHelp; }
static int class_titled(u32 c) { return c == W_kMovableAlert || c == W_kMovableModal || c == W_kFloating || c == W_kDocument || c == W_kUtility; }
/* nível do CGWindowLevel do grupo padrão de cada classe (kCGFloatingWindowLevel 3, kCGModalPanelWindowLevel 8,
 * kCGUtilityWindowLevel 19, kCGHelpWindowLevel 200, kCGOverlayWindowLevel 102, kCGDesktopWindowLevel) */
static i32 class_level(u32 c) {
    switch (c) {
    case W_kFloating: case W_kToolbar: return 3;
    case W_kUtility: return 19;
    case W_kAlert: case W_kMovableAlert: case W_kModal: case W_kMovableModal: return 8;
    case W_kHelp: return 200;
    case W_kOverlay: return 102;
    case W_kDesktop: return -2147483627;
    default: return 0;
    }
}
static u64 style_for(u32 c, u32 a) {
    u64 m = 0;
    if (class_titled(c) && !(a & WA_NOTITLE)) m |= 1;           /* NSWindowStyleMaskTitled */
    if (m && (a & WA_CLOSE)) m |= 2;                             /* Closable */
    if (m && (a & WA_COLLAPSE)) m |= 4;                          /* Miniaturizable */
    if (a & WA_RESIZE) m |= 8;                                   /* Resizable */
    if (a & WA_METAL) m |= 256;                                  /* TexturedBackground */
    if (m && (a & WA_UNIFIED)) m |= 4096;                        /* UnifiedTitleAndToolbar */
    return m;
}
/* classe de uma janela que não nasceu no Carbon: pelo nível */
static u32 infer_class(void *w) {
    i64 lv = responds((id)w, "level") ? MSG0(i64, (id)w, "level") : 0;
    if (lv == 3) return W_kFloating;
    if (lv == 8) return W_kMovableModal;
    if (lv == 19) return W_kUtility;
    if (lv >= 100 && lv < 200) return W_kOverlay;
    return W_kDocument;
}
static h6_win *wi_known(void *w) {
    if (!h6_is_window(w)) return 0;
    int fresh = !h6_find(w) || !h6_find(w)->ext;
    h6_win *wi = wi_of(w);
    if (wi && fresh) {
        wi->wclass = infer_class(w);
        u64 sm = MSG0(u64, (id)w, "styleMask");
        if (sm & 2) wi->attrs |= WA_CLOSE;
        if (sm & 4) wi->attrs |= WA_COLLAPSE;
        if (sm & 8) wi->attrs |= WA_RESIZE | WA_HZOOM | WA_VZOOM;
        if (!(sm & 1)) wi->attrs |= WA_NOTITLE;
        wi->want_visible = MSG0(BOOL, (id)w, "isVisible");
        h6_rec *r = h6_find(w);
        if (r) { r->wclass = wi->wclass; r->attrs = wi->attrs; }
    }
    return wi;
}

/* ================================================================ lista de janelas (de frente para trás) */
#define W_MAXLIST 512
static int win_list(id *out, int cap) {
    int n = 0;
    id o = NSApp ? MSG0(id, NSApp, "orderedWindows") : 0;
    u64 c = o ? MSG0(u64, o, "count") : 0;
    for (u64 i = 0; i < c && n < cap; i++) out[n++] = MSG(id, o, "objectAtIndex:", i);
    id all = NSApp ? MSG0(id, NSApp, "windows") : 0;   /* as invisíveis entram atrás, como no Carbon */
    c = all ? MSG0(u64, all, "count") : 0;
    for (u64 i = 0; i < c && n < cap; i++) {
        id w = MSG(id, all, "objectAtIndex:", i);
        int seen = 0;
        for (int k = 0; k < n; k++) if (out[k] == w) { seen = 1; break; }
        if (!seen) out[n++] = w;
    }
    return n;
}
static int visible(void *w) { return w && MSG0(BOOL, (id)w, "isVisible"); }

/* ================================================================ eventos da janela */
static cc_event *wev(void *w, u32 kind) {
    cc_event *e = cc_event_new(H6_kEventClassWindow, kind, GetCurrentEventTime(), 0);
    if (!e) return 0;
    void *v = w;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeWindowRef, sizeof v, &v);
    return e;
}
static OSStatus wsend_ev(void *w, cc_event *e) {
    h6_rec *r = h6_get(w, H6_K_WIN);
    OSStatus rc = r ? SendEventToEventTarget(e, &r->tgt) : paramErr;
    cc_event_release(e);
    return rc;
}
static OSStatus wsend(void *w, u32 kind) {
    cc_event *e = wev(w, kind);
    return e ? wsend_ev(w, e) : h6_memFullErr;
}

/* ================================================================ retângulos (globais, y para baixo) */
static h6_R frame_g(void *w) { return h6_global_from_cocoa(h6_ns_frame((id)w)); }
static h6_R content_g(void *w) {
    h6_R f = h6_ns_frame((id)w);
    h6_R c = ((h6_R (*)(id, SEL, h6_R))objc_msgSend_stret)((id)w, sel_registerName("contentRectForFrameRect:"), f);
    return h6_global_from_cocoa(c);
}
static int collapsed(void *w, h6_win *wi) {
    if (wi && wi->collapsed) return 1;
    return responds((id)w, "isMiniaturized") && MSG0(BOOL, (id)w, "isMiniaturized");
}
static h6_R empty_at(h6_R r) { r.w = 0; r.h = 0; return r; }
static int region_of(void *w, u32 code, h6_R *out) {
    h6_win *wi = wi_known(w);
    if (!wi) return 0;
    h6_R fr = frame_g(w), cr = content_g(w);
    h6_R tb = {fr.x, fr.y, fr.w, cr.y - fr.y};
    int titled = tb.h > 0;
    h6_R z = empty_at(fr);
    switch (code) {
    case R_STRUCT: *out = fr; return 1;
    case R_CONTENT: *out = collapsed(w, wi) ? empty_at(cr) : cr; return 1;
    case R_PORT: *out = cr; return 1;
    case R_TITLEBAR: case R_DRAG: *out = titled ? tb : z; return 1;
    case R_TITLETEXT: {
        if (!titled) { *out = z; return 1; }
        h6_R t = {tb.x + 70, tb.y, tb.w > 140 ? tb.w - 140 : 0, tb.h};
        *out = t; return 1;
    }
    case R_CLOSE: case R_COLLAPSE: case R_ZOOM: {
        /* botões do window server do mOS: fechar, minimizar e zoom a 8, 28 e 48 pontos da esquerda, 12×12 */
        u32 need = code == R_CLOSE ? WA_CLOSE : code == R_COLLAPSE ? WA_COLLAPSE : (WA_HZOOM | WA_VZOOM);
        if (!titled || !(wi->attrs & need)) { *out = z; return 1; }
        double dx = code == R_CLOSE ? 8 : code == R_COLLAPSE ? 28 : 48;
        h6_R b = {tb.x + dx, tb.y + (tb.h - 12) / 2, 12, 12};
        *out = b; return 1;
    }
    case R_GROW: {
        if (!(wi->attrs & WA_RESIZE) || collapsed(w, wi)) { *out = empty_at(cr); return 1; }
        h6_R g = {cr.x + cr.w - 15, cr.y + cr.h - 15, 15, 15};
        *out = g; return 1;
    }
    case R_PROXY: {
        if (!titled || !wi->proxy_url) { *out = z; return 1; }
        h6_R p = {tb.x + tb.w / 2 - 60, tb.y + (tb.h - 16) / 2, 16, 16};
        *out = p; return 1;
    }
    case R_OPAQUE: *out = MSG0(BOOL, (id)w, "isOpaque") ? fr : z; return 1;
    case R_UPDATE: case R_TBBUTTON: *out = z; return 1;
    default: return 0;
    }
}
static int g_in_set;              /* moldura mudada por nós: o delegate não repete o BoundsChanged */
static void send_bounds_changed(void *w, h6_R oldc, h6_R newc, u32 why) {
    cc_event *e = wev(w, kWinBoundsChanged);
    if (!e) return;
    u32 attrs = why;
    if (oldc.w != newc.w || oldc.h != newc.h) attrs |= 1u << 2;   /* kWindowBoundsChangeSizeChanged */
    if (oldc.x != newc.x || oldc.y != newc.y) attrs |= 1u << 3;   /* kWindowBoundsChangeOriginChanged */
    h6_Rect o = h6_to_qd(oldc), c = h6_to_qd(newc);
    cc_event_set(e, W_kEventParamAttributes, H6_typeUInt32, sizeof attrs, &attrs);
    cc_event_set(e, W_kEventParamOriginalBounds, H6_typeQDRectangle, sizeof o, &o);
    cc_event_set(e, W_kEventParamPreviousBounds, H6_typeQDRectangle, sizeof o, &o);
    cc_event_set(e, W_kEventParamCurrentBounds, H6_typeQDRectangle, sizeof c, &c);
    wsend_ev(w, e);
}
static void set_frame_g(void *w, h6_R g) {
    h6_R oldc = content_g(w);
    g_in_set++;
    MSG(void, (id)w, "setFrame:display:", h6_cocoa_from_global(g), (BOOL)YES);
    g_in_set--;
    h6_R newc = content_g(w);
    if (oldc.w != newc.w || oldc.h != newc.h) h6_views_relayout(MSG0(id, (id)w, "contentView"));
    if (oldc.x != newc.x || oldc.y != newc.y || oldc.w != newc.w || oldc.h != newc.h) send_bounds_changed(w, oldc, newc, 0);
}
static void set_content_g(void *w, h6_R g) {
    h6_R c = h6_cocoa_from_global(g);
    h6_R f = ((h6_R (*)(id, SEL, h6_R))objc_msgSend_stret)((id)w, sel_registerName("frameRectForContentRect:"), c);
    set_frame_g(w, h6_global_from_cocoa(f));
}

/* ================================================================ delegate do AppKit → eventos do Carbon */
static cx_class_t *g_wdel;
static id g_wdel_obj;
static BOOL wd_should_close(id self, SEL c, id w) {
    (void)self; (void)c;
    /* o Carbon só manda kEventWindowClose: quem fecha é o tratador (o padrão chama DisposeWindow) */
    wsend(w, kWinClose);
    return NO;
}
static void wd_key(id self, SEL c, id note) {
    (void)self; (void)c;
    id w = note ? MSG0(id, note, "object") : 0;
    h6_win *wi = w ? wi_of(w) : 0;
    if (!wi) return;
    wi->hilited = 1;
    wsend(w, kWinActivated);
    wsend(w, kWinFocusAcquired);
}
static void wd_resign(id self, SEL c, id note) {
    (void)self; (void)c;
    id w = note ? MSG0(id, note, "object") : 0;
    h6_win *wi = w ? wi_of(w) : 0;
    if (!wi) return;
    wi->hilited = 0;
    wsend(w, kWinFocusRelinquish);
    wsend(w, kWinDeactivated);
}
static void wd_resize(id self, SEL c, id note) {
    (void)self; (void)c;
    id w = note ? MSG0(id, note, "object") : 0;
    if (!w || g_in_set || !h6_find(w)) return;
    h6_R cr = content_g(w);
    h6_views_relayout(MSG0(id, w, "contentView"));
    send_bounds_changed(w, cr, cr, 1u << 0 /* kWindowBoundsChangeUserDrag/Resize: mudança do usuário */);
}
static id wdelegate(void) {
    if (g_wdel_obj) return g_wdel_obj;
    if (!g_wdel) {
        cx_class_t *ns = h6_cls("NSObject");
        if (!ns) return 0;
        g_wdel = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXCarbonWindowDelegate", ns, 0);
        if (!g_wdel) return 0;
        cx_add_method(g_wdel, "windowShouldClose:", (void *)wd_should_close);
        cx_add_method(g_wdel, "windowDidBecomeKey:", (void *)wd_key);
        cx_add_method(g_wdel, "windowDidResignKey:", (void *)wd_resign);
        cx_add_method(g_wdel, "windowDidResize:", (void *)wd_resize);
    }
    g_wdel_obj = MSG0(id, MSG0(id, (id)g_wdel, "alloc"), "init");
    return g_wdel_obj;
}

/* ================================================================ grupos de janelas */
typedef struct {
    i32 level, promoted;          /* kWindowGroupLevelActive (= level), Inactive, Promoted */
    i32 inactive;
    void *parent;                 /* WindowGroupRef */
} wgroup;
static void *g_root_group;
static void *g_class_group[21];
static wgroup *grp(void *g) { h6_rec *r = h6_find(g); return r && r->pure && r->kind == H6_K_GROUP ? r->ext : 0; }
static void *group_new(u32 attrs, i32 level, void *parent) {
    h6_rec *r = h6_new_pure(H6_K_GROUP, sizeof(wgroup));
    if (!r) return 0;
    wgroup *g = r->ext;
    r->attrs = attrs;
    g->level = g->inactive = g->promoted = level;
    g->parent = parent;
    return r->key;
}
static void *root_group(void) {
    if (!g_root_group) g_root_group = group_new(0, 0, 0);
    return g_root_group;
}
static void *class_group(u32 c) {
    if (c >= 21 || !class_ok(c)) return 0;
    if (!g_class_group[c]) {
        void *root = root_group();
        /* os grupos padrão do sistema têm nível fixo e põem as janelas como camada (kWindowGroupAttrSelectAsLayer |
         * MoveTogether | LayerTogether | FixedLevel nos flutuantes; os de documento só SelectAsLayer) */
        u32 a = class_floating(c) ? (1u << 0) | (1u << 2) | (1u << 5) : (1u << 0);
        g_class_group[c] = group_new(a, class_level(c), root);
    }
    return g_class_group[c];
}
static void *group_of(void *w) {
    h6_win *wi = wi_known(w);
    if (!wi) return 0;
    if (!wi->group) wi->group = class_group(wi->wclass);
    return wi->group;
}
static i32 group_level(void *g) { wgroup *x = grp(g); return x ? x->level : 0; }
static void apply_level(void *w) {
    void *g = group_of(w);
    if (g) MSG(void, (id)w, "setLevel:", (i64)group_level(g));
}
typedef struct { void *g; } lvctx;
static int relevel_each(h6_rec *r, void *ctx) {
    lvctx *c = ctx;
    h6_win *wi = r->ext;
    if (!r->pure && wi && wi->group == c->g) MSG(void, (id)r->key, "setLevel:", (i64)group_level(c->g));
    return 0;
}

OSStatus CreateWindowGroup(u32 inAttributes, void **outGroup) {
    if (!outGroup) return paramErr;
    if (inAttributes & ~0x3Fu) return paramErr;
    *outGroup = group_new(inAttributes, 0, root_group());
    return *outGroup ? noErr : h6_memFullErr;
}
void *GetWindowGroupOfClass(u32 windowClass) {
    if (windowClass == W_kAllClasses) return root_group();
    return class_group(windowClass);
}
void *GetWindowGroup(void *inWindow) { return h6_is_window(inWindow) ? group_of(inWindow) : 0; }
OSStatus SetWindowGroup(void *inWindow, void *inNewGroup) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!grp(inNewGroup)) return paramErr;
    if (wi->group && wi->group != inNewGroup && !h6_find(wi->group)) wi->group = 0;
    wi->group = inNewGroup;
    apply_level(inWindow);
    return noErr;
}
void *GetWindowGroupParent(void *inGroup) { wgroup *g = grp(inGroup); return g ? g->parent : 0; }
OSStatus GetWindowGroupLevel(void *inGroup, i32 *outLevel) {
    wgroup *g = grp(inGroup);
    if (!g || !outLevel) return paramErr;
    *outLevel = g->level;
    return noErr;
}
OSStatus SetWindowGroupLevel(void *inGroup, i32 inLevel) {
    wgroup *g = grp(inGroup);
    if (!g) return paramErr;
    g->level = g->inactive = g->promoted = inLevel;
    lvctx c = {inGroup};
    h6_each(H6_K_WIN, relevel_each, &c);
    return noErr;
}
/* põe as janelas do grupo atrás das do outro grupo (ou atrás de todas, com 0), mantendo a ordem interna */
OSStatus SendWindowGroupBehind(void *inGroup, void *behindGroup) {
    if (!grp(inGroup) || (behindGroup && !grp(behindGroup))) return paramErr;
    if (inGroup == behindGroup) return paramErr;
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    i64 anchor = 0;
    for (int i = 0; i < n && behindGroup; i++) {   /* a última (mais ao fundo) janela visível do outro grupo */
        h6_win *wi = h6_find(ws[i]) ? wi_of(ws[i]) : 0;
        if (wi && wi->group == behindGroup && visible(ws[i])) anchor = MSG0(i64, ws[i], "windowNumber");
    }
    for (int i = 0; i < n; i++) {                  /* da frente para trás: cada uma atrás da anterior */
        h6_win *wi = h6_find(ws[i]) ? wi_of(ws[i]) : 0;
        if (!wi || wi->group != inGroup || !visible(ws[i])) continue;
        MSG(void, ws[i], "orderWindow:relativeTo:", (i64)-1 /* NSWindowBelow */, anchor);
        anchor = MSG0(i64, ws[i], "windowNumber");
    }
    return noErr;
}

/* ================================================================ criar e destruir */
OSStatus CreateNewWindow(u32 windowClass, u32 attributes, const h6_Rect *contentBounds, void **outWindow) {
    if (!outWindow || !contentBounds) return paramErr;
    *outWindow = 0;
    if (!class_ok(windowClass)) return h6_errUnrecognizedWindowClass;
    h6_R g = h6_from_qd(contentBounds);
    if (g.w < 0 || g.h < 0) return paramErr;
    h6_R cr = h6_cocoa_from_global(g);
    u64 style = style_for(windowClass, attributes);
    id a = MSG0(id, (id)h6_cls("NSWindow"), "alloc");
    id w = a ? MSG(id, a, "initWithContentRect:styleMask:backing:defer:", cr, style, (u64)2, (BOOL)YES) : 0;
    if (!w) return h6_memFullErr;
    MSG(void, w, "setReleasedWhenClosed:", (BOOL)NO);
    h6_R lr = {0, 0, g.w, g.h};
    id root = h6_hiview_new(lr);
    if (root) { MSG(void, w, "setContentView:", root); objc_release(root); }
    h6_win *wi = wi_of(w);
    h6_rec *r = h6_find(w);
    if (!wi || !r) { objc_release(w); return h6_memFullErr; }
    wi->wclass = windowClass;
    wi->attrs = attributes;
    wi->root = root;
    wi->group = class_group(windowClass);
    wi->hilited = 0;
    r->wclass = windowClass; r->attrs = attributes;
    apply_level(w);
    if (attributes & WA_NOSHADOW) MSG(void, w, "setHasShadow:", (BOOL)NO);
    if (attributes & WA_IGNORECLICKS) MSG(void, w, "setIgnoresMouseEvents:", (BOOL)YES);
    if (windowClass == W_kOverlay) MSG(void, w, "setOpaque:", (BOOL)NO);
    id d = wdelegate();
    if (d) MSG(void, w, "setDelegate:", d);
    if (attributes & WA_STDHANDLER) InstallStandardEventHandler(&r->tgt);
    *outWindow = w;
    return noErr;
}
typedef struct { void *w; void *keys[256]; int n; } vctx;
static int views_of(h6_rec *r, void *ctx) {
    vctx *c = ctx;
    if (!r->pure && c->n < 256 && h6_window_of_view(r->key) == c->w) c->keys[c->n++] = r->key;
    return 0;
}
void DisposeWindow(void *window) {
    h6_win *wi = wi_known(window);
    if (!wi) return;
    wsend(window, kWinClosed);
    if (wi->toolbar) { h6_release(wi->toolbar); wi->toolbar = 0; }
    id sheet = responds((id)window, "attachedSheet") ? MSG0(id, (id)window, "attachedSheet") : 0;
    if (sheet && responds((id)window, "endSheet:")) MSG(void, (id)window, "endSheet:", sheet);
    if (MSG0(id, (id)window, "delegate") == g_wdel_obj && g_wdel_obj) MSG(void, (id)window, "setDelegate:", (id)0);
    MSG(void, (id)window, "orderOut:", (id)0);
    vctx c;
    c.w = window; c.n = 0;
    h6_each(H6_K_VIEW, views_of, &c);
    for (int i = 0; i < c.n; i++) h6_forget(c.keys[i]);
    h6_forget(window);
    MSG0(void, (id)window, "close");
    objc_release((id)window);
}
u8 IsValidWindowPtr(void *possibleWindow) { return h6_is_window(possibleWindow); }

/* ================================================================ classe, atributos, características */
OSStatus GetWindowClass(void *window, u32 *outClass) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outClass) return paramErr;
    *outClass = wi->wclass;
    return noErr;
}
OSStatus HIWindowChangeClass(void *inWindow, u32 inWindowClass) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    /* só entre classes de mesma moldura (MacWindows.h): documento, flutuante, utilitária, modal e alerta móveis */
    static const u32 ok[] = {W_kDocument, W_kFloating, W_kUtility, W_kMovableModal, W_kMovableAlert, W_kPlain, W_kToolbar};
    int good = 0;
    for (unsigned i = 0; i < sizeof ok / sizeof ok[0]; i++) if (ok[i] == inWindowClass) good = 1;
    if (!good) return h6_errUnrecognizedWindowClass;
    if (wi->group == class_group(wi->wclass)) wi->group = 0;
    wi->wclass = inWindowClass;
    h6_rec *r = h6_find(inWindow);
    if (r) r->wclass = inWindowClass;
    group_of(inWindow);
    apply_level(inWindow);
    MSG(void, (id)inWindow, "setStyleMask:", style_for(inWindowClass, wi->attrs));
    return noErr;
}
static void apply_attrs(void *w, h6_win *wi, u32 before) {
    u32 a = wi->attrs;
    MSG(void, (id)w, "setStyleMask:", style_for(wi->wclass, a));
    if ((a ^ before) & WA_NOSHADOW) MSG(void, (id)w, "setHasShadow:", (BOOL)!(a & WA_NOSHADOW));
    if ((a ^ before) & WA_IGNORECLICKS) MSG(void, (id)w, "setIgnoresMouseEvents:", (BOOL)((a & WA_IGNORECLICKS) != 0));
    if ((a & WA_STDHANDLER) && !(before & WA_STDHANDLER)) { h6_rec *r = h6_get(w, H6_K_WIN); if (r) InstallStandardEventHandler(&r->tgt); }
    h6_rec *r = h6_find(w);
    if (r) r->attrs = a;
}
OSStatus GetWindowAttributes(void *window, u32 *outAttributes) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outAttributes) return paramErr;
    h6_rec *r = h6_find(window);
    *outAttributes = wi->attrs | ((r && (r->attrs_hi & 1u)) ? WA_NOCONSTRAIN : 0);
    return noErr;
}
OSStatus ChangeWindowAttributes(void *window, u32 setThese, u32 clearThese) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (setThese & clearThese) return paramErr;
    u32 before = wi->attrs;
    h6_rec *r = h6_find(window);
    if (r && (setThese & WA_NOCONSTRAIN)) r->attrs_hi |= 1u;
    if (r && (clearThese & WA_NOCONSTRAIN)) r->attrs_hi &= ~1u;
    wi->attrs = (wi->attrs | (setThese & ~WA_NOCONSTRAIN)) & ~(clearThese & ~WA_NOCONSTRAIN);
    apply_attrs(window, wi, before);
    return noErr;
}
/* listas de kHIWindowBit* terminadas em 0 (kHIWindowBitNone); bit b vale 1 << (b - 1); o 32 (NoConstrain) é o bit 0 do attrs_hi e o b > 32 é o bit b - 32 */
static int bits_to(const int *list, u32 *lo, u32 *hi) {
    *lo = 0; *hi = 0;
    for (int i = 0; list && list[i]; i++) {
        int b = list[i];
        if (b < 1 || b > 63) return 0;
        if (b <= 32) *lo |= 1u << (b - 1); else *hi |= 1u << (b - 32);
    }
    return 1;
}
OSStatus HIWindowChangeAttributes(void *inWindow, const int *inAttrToSet, const int *inAttrToClear) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    u32 sl, sh, cl, ch;
    if (!bits_to(inAttrToSet, &sl, &sh) || !bits_to(inAttrToClear, &cl, &ch)) return paramErr;
    if ((sl & cl) || (sh & ch)) return paramErr;
    h6_rec *r = h6_find(inWindow);
    /* kHIWindowBitNoConstrain (32) é o kWindowNoConstrainAttribute 0x80000000 */
    if (sl & WA_NOCONSTRAIN) { sh |= 1u; sl &= ~WA_NOCONSTRAIN; }
    if (cl & WA_NOCONSTRAIN) { ch |= 1u; cl &= ~WA_NOCONSTRAIN; }
    u32 before = wi->attrs;
    wi->attrs = (wi->attrs | sl) & ~cl;
    if (r) r->attrs_hi = (r->attrs_hi | sh) & ~ch;
    apply_attrs(inWindow, wi, before);
    return noErr;
}
u8 HIWindowTestAttribute(void *inWindow, int inAttr) {
    h6_win *wi = wi_known(inWindow);
    if (!wi || inAttr < 1 || inAttr > 63) return 0;
    h6_rec *r = h6_find(inWindow);
    if (inAttr == 32) return r && (r->attrs_hi & 1u);          /* kHIWindowBitNoConstrain */
    if (inAttr > 32) return r && (r->attrs_hi & (1u << (inAttr - 32)));
    return (wi->attrs & (1u << (inAttr - 1))) != 0;
}
/* características: as que valem para o tipo de moldura, mais as que o programa mudou (HIWindowChangeFeatures) */
static u32 base_features(void *w, h6_win *wi) {
    u32 f = (1u << 4) | (1u << 11) | (1u << 9);   /* CanGetWindowRegion, CanMeasureTitle, CanDrawInCurrentPort */
    if (wi->attrs & WA_RESIZE) f |= 1u << 0;      /* kWindowCanGrow */
    if (wi->attrs & (WA_HZOOM | WA_VZOOM)) f |= 1u << 1;
    if (wi->attrs & WA_COLLAPSE) f |= 1u << 2;
    if (class_titled(wi->wclass) && !(wi->attrs & WA_NOTITLE)) f |= (1u << 6) | (1u << 10);   /* HasTitleBar, CanSetupProxyDragImage */
    if (MSG0(BOOL, (id)w, "isOpaque")) f |= 1u << 14;
    return f;
}
OSStatus GetWindowFeatures(void *window, u32 *outFeatures) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outFeatures) return paramErr;
    h6_rec *r = h6_find(window);
    u32 f = base_features(window, wi);
    if (r && (r->flags & 0x8000)) f = r->features;   /* o programa já mudou as características */
    *outFeatures = f;
    return noErr;
}
OSStatus HIWindowChangeFeatures(void *inWindow, u64 inSetThese, u64 inClearThese) {
    h6_win *wi = wi_known(inWindow);
    h6_rec *r = h6_find(inWindow);
    if (!wi || !r) return h6_errInvalidWindowRef;
    u32 f = (r->flags & 0x8000) ? r->features : base_features(inWindow, wi);
    r->features = (u32)((f | inSetThese) & ~inClearThese);
    r->flags |= 0x8000;
    return noErr;
}

/* ================================================================ título, refcon, tipo, modificada, propriedades */
OSStatus SetWindowTitleWithCFString(void *inWindow, id inString) {
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    MSG(void, (id)inWindow, "setTitle:", inString ? inString : cx_str(""));
    return noErr;
}
OSStatus CopyWindowTitleAsCFString(void *inWindow, id *outString) {
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    if (!outString) return paramErr;
    id t = MSG0(id, (id)inWindow, "title");
    *outString = h6_cfstr(t ? t : cx_str(""));
    return noErr;
}
OSStatus SetWindowAlternateTitle(void *inWindow, id inTitle) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    id n = h6_cfstr(inTitle);
    if (wi->alt_title) objc_release(wi->alt_title);
    wi->alt_title = n;
    if (responds((id)inWindow, "setMiniwindowTitle:")) MSG(void, (id)inWindow, "setMiniwindowTitle:", n ? n : MSG0(id, (id)inWindow, "title"));
    return noErr;
}
i64 GetWRefCon(void *window) { h6_rec *r = h6_is_window(window) ? h6_get(window, H6_K_WIN) : 0; return r ? r->refcon : 0; }
void SetWRefCon(void *window, i64 data) { h6_rec *r = h6_is_window(window) ? h6_get(window, H6_K_WIN) : 0; if (r) r->refcon = data; }
i16 GetWindowKind(void *window) { h6_win *wi = wi_known(window); return wi ? wi->kind : 0; }
void SetWindowKind(void *window, i16 kind) { h6_win *wi = wi_known(window); if (wi) wi->kind = kind; }
OSStatus SetWindowModified(void *window, u8 modified) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    int was = wi->modified;
    wi->modified = modified != 0;
    MSG(void, (id)window, "setDocumentEdited:", (BOOL)(modified != 0));
    if (was != wi->modified) wsend(window, kWinModified);
    return noErr;
}
u8 IsWindowModified(void *window) { h6_win *wi = wi_known(window); return wi && wi->modified; }
OSStatus GetWindowProperty(void *window, u32 creator, u32 tag, u64 bufferSize, u64 *actualSize, void *buffer) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    usize sz = 0;
    OSStatus rc = h6_prop_get(h6_get(window, H6_K_WIN), 0, creator, tag, (usize)bufferSize, &sz, buffer, h6_errWindowPropertyNotFound);
    if (actualSize && (rc == noErr || rc == -30603)) *actualSize = sz;
    return rc;
}
OSStatus SetWindowProperty(void *window, u32 creator, u32 tag, u64 size, const void *buffer) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (creator == 0) return -5603;               /* errInvalidWindowProperty */
    return h6_prop_set(h6_get(window, H6_K_WIN), 0, creator, tag, (usize)size, buffer);
}
OSStatus RemoveWindowProperty(void *window, u32 creator, u32 tag) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    return h6_prop_remove(h6_get(window, H6_K_WIN), 0, creator, tag, h6_errWindowPropertyNotFound);
}

/* ================================================================ mostrar, esconder, ordem, ativação */
void ShowWindow(void *window) {
    h6_win *wi = wi_known(window);
    if (!wi) return;
    int was = visible(window);
    wi->want_visible = 1;
    /* como no Carbon: a janela que fica na frente das não flutuantes vira a ativa */
    if (!class_floating(wi->wclass) && (!responds((id)window, "canBecomeKeyWindow") || MSG0(BOOL, (id)window, "canBecomeKeyWindow"))) MSG(void, (id)window, "makeKeyAndOrderFront:", (id)0);
    else MSG(void, (id)window, "orderFront:", (id)0);
    if (!was) wsend(window, kWinShown);
}
void HideWindow(void *window) {
    h6_win *wi = wi_known(window);
    if (!wi) return;
    int was = visible(window);
    wi->want_visible = 0;
    MSG(void, (id)window, "orderOut:", (id)0);
    if (was) wsend(window, kWinHidden);
}
/* mostra ou esconde sem mudar a ordem nem a ativação */
void ShowHide(void *window, u8 showFlag) {
    h6_win *wi = wi_known(window);
    if (!wi) return;
    int was = visible(window);
    wi->want_visible = showFlag != 0;
    if (showFlag && !was) { MSG(void, (id)window, "orderFront:", (id)0); wsend(window, kWinShown); }
    else if (!showFlag && was) { MSG(void, (id)window, "orderOut:", (id)0); wsend(window, kWinHidden); }
}
void SelectWindow(void *window) {
    h6_win *wi = wi_known(window);
    if (!wi) return;
    wi->want_visible = 1;
    MSG(void, (id)window, "makeKeyAndOrderFront:", (id)0);
}
void BringToFront(void *window) { if (h6_is_window(window)) MSG(void, (id)window, "orderFront:", (id)0); }
void SendBehind(void *window, void *behindWindow) {
    if (!h6_is_window(window)) return;
    i64 rel = h6_is_window(behindWindow) ? MSG0(i64, (id)behindWindow, "windowNumber") : 0;
    if (!rel) {      /* atrás de todas as janelas do mesmo grupo */
        id ws[W_MAXLIST];
        int n = win_list(ws, W_MAXLIST);
        void *g = group_of(window);
        for (int i = 0; i < n; i++) if (ws[i] != window && visible(ws[i]) && h6_find(ws[i]) && wi_of(ws[i])->group == g) rel = MSG0(i64, ws[i], "windowNumber");
    }
    MSG(void, (id)window, "orderWindow:relativeTo:", (i64)-1, rel);
}
static int active(void *w) { return w && (MSG0(BOOL, (id)w, "isKeyWindow") || MSG0(BOOL, (id)w, "isMainWindow")); }
OSStatus ActivateWindow(void *inWindow, u8 inActivate) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (inActivate) {
        if (!MSG0(BOOL, (id)inWindow, "isKeyWindow")) MSG0(void, (id)inWindow, "makeKeyWindow");
        if (!wi->hilited) { wi->hilited = 1; wsend(inWindow, kWinActivated); }
    } else if (wi->hilited) {
        wi->hilited = 0;
        wsend(inWindow, kWinDeactivated);
    }
    return noErr;
}
u8 IsWindowActive(void *inWindow) {
    h6_win *wi = wi_known(inWindow);
    return wi && (active(inWindow) || wi->hilited) && visible(inWindow);
}
void HiliteWindow(void *window, u8 fHilite) { h6_win *wi = wi_known(window); if (wi) wi->hilited = fHilite != 0; }
u8 IsWindowHilited(void *window) { h6_win *wi = wi_known(window); return wi && (wi->hilited || MSG0(BOOL, (id)window, "isKeyWindow")); }
OSStatus GetWindowActivationScope(void *inWindow, u32 *outScope) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outScope) return paramErr;
    *outScope = wi->activation_scope;
    return noErr;
}
OSStatus SetWindowActivationScope(void *inWindow, u32 inScope) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (inScope > 2) return paramErr;
    wi->activation_scope = inScope;
    return noErr;
}

/* ================================================================ listas */
void *GetWindowList(void) { id ws[W_MAXLIST]; int n = win_list(ws, W_MAXLIST); return n ? ws[0] : 0; }
void *GetNextWindow(void *window) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i + 1 < n; i++) if (ws[i] == window) return ws[i + 1];
    return 0;
}
void *GetPreviousWindow(void *inWindow) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 1; i < n; i++) if (ws[i] == inWindow) return ws[i - 1];
    return 0;
}
void *FrontWindow(void) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i < n; i++) if (visible(ws[i])) return ws[i];
    return 0;
}
void *FrontNonFloatingWindow(void) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i < n; i++) { h6_win *wi = wi_known(ws[i]); if (wi && visible(ws[i]) && !class_floating(wi->wclass)) return ws[i]; }
    return 0;
}
void *ActiveNonFloatingWindow(void) {
    id k = NSApp ? MSG0(id, NSApp, "mainWindow") : 0;
    if (!k && NSApp) k = MSG0(id, NSApp, "keyWindow");
    h6_win *wi = k ? wi_known(k) : 0;
    if (wi && !class_floating(wi->wclass)) return k;
    return FrontNonFloatingWindow();
}
static int class_match(void *w, u32 c, u8 must_visible) {
    h6_win *wi = wi_known(w);
    return wi && (c == W_kAllClasses || wi->wclass == c) && (!must_visible || visible(w));
}
void *GetFrontWindowOfClass(u32 inWindowClass, u8 mustBeVisible) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i < n; i++) if (class_match(ws[i], inWindowClass, mustBeVisible)) return ws[i];
    return 0;
}
void *GetNextWindowOfClass(void *inWindow, u32 inWindowClass, u8 mustBeVisible) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST), i = 0;
    while (i < n && ws[i] != inWindow) i++;
    for (i++; i < n; i++) if (class_match(ws[i], inWindowClass, mustBeVisible)) return ws[i];
    return 0;
}

/* ================================================================ foco do usuário e botões padrão */
void *GetUserFocusWindow(void) { return NSApp ? (void *)MSG0(id, NSApp, "keyWindow") : 0; }
OSStatus SetUserFocusWindow(void *inWindow) {
    if (inWindow == (void *)-1) {        /* kUserFocusAuto: a janela ativa recebe o foco */
        void *w = ActiveNonFloatingWindow();
        if (w) MSG0(void, (id)w, "makeKeyWindow");
        return noErr;
    }
    if (!inWindow) {                     /* nenhuma janela com o foco */
        id k = NSApp ? MSG0(id, NSApp, "keyWindow") : 0;
        if (k && responds(k, "resignKeyWindow")) MSG0(void, k, "resignKeyWindow");
        return noErr;
    }
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    void *old = GetUserFocusWindow();
    if (old == inWindow) return noErr;
    MSG0(void, (id)inWindow, "makeKeyWindow");
    return noErr;
}
void *GetUserFocusEventTarget(void) {
    void *w = GetUserFocusWindow();
    h6_rec *r = w ? h6_get(w, H6_K_WIN) : 0;
    return r ? (void *)&r->tgt : GetApplicationEventTarget();
}
void *GetWindowEventTarget(void *inWindow) {
    h6_rec *r = h6_is_window(inWindow) ? h6_get(inWindow, H6_K_WIN) : 0;
    return r ? (void *)&r->tgt : 0;
}
static OSStatus set_btn(void *w, void *ctl, int cancel) {
    h6_win *wi = wi_known(w);
    if (!wi) return h6_errInvalidWindowRef;
    if (ctl && !h6_is_view(ctl)) return paramErr;
    void **slot = cancel ? &wi->cancel_btn : &wi->default_btn;
    const char *key = cancel ? "\033" : "\r";
    if (*slot && *slot != ctl && responds((id)*slot, "setKeyEquivalent:")) MSG(void, (id)*slot, "setKeyEquivalent:", cx_str(""));
    *slot = ctl;
    if (ctl && responds((id)ctl, "setKeyEquivalent:")) MSG(void, (id)ctl, "setKeyEquivalent:", cx_str(key));
    return noErr;
}
OSStatus SetWindowDefaultButton(void *inWindow, void *inControl) { return set_btn(inWindow, inControl, 0); }
OSStatus SetWindowCancelButton(void *inWindow, void *inControl) { return set_btn(inWindow, inControl, 1); }
OSStatus GetWindowDefaultButton(void *inWindow, void **outControl) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outControl) return paramErr;
    *outControl = wi->default_btn;
    return noErr;
}
OSStatus GetWindowCancelButton(void *inWindow, void **outControl) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outControl) return paramErr;
    *outControl = wi->cancel_btn;
    return noErr;
}

/* ================================================================ limites, tamanho e posição */
OSStatus GetWindowBounds(void *window, u32 regionCode, h6_Rect *globalBounds) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (!globalBounds) return paramErr;
    h6_R r;
    if (!region_of(window, regionCode, &r)) return h6_errWindowRegionCodeInvalid;
    *globalBounds = h6_to_qd(r);
    return noErr;
}
OSStatus SetWindowBounds(void *window, u32 regionCode, const h6_Rect *globalBounds) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (!globalBounds) return paramErr;
    h6_R g = h6_from_qd(globalBounds);
    if (regionCode == R_STRUCT) set_frame_g(window, g);
    else if (regionCode == R_CONTENT) set_content_g(window, g);
    else return h6_errWindowRegionCodeInvalid;
    return noErr;
}
/* kHICoordSpace72DPIGlobal 1, ScreenPixel 2, Window 3 (relativo à estrutura) */
OSStatus HIWindowGetBounds(void *inWindow, u32 inRegion, u32 inSpace, h6_R *outBounds) {
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    if (!outBounds) return paramErr;
    h6_R r;
    if (!region_of(inWindow, inRegion, &r)) return h6_errWindowRegionCodeInvalid;
    h6_win *wi = wi_of(inWindow);
    double sc = wi && wi->scale > 0 ? wi->scale : 1.0;
    if (inSpace == 1) { *outBounds = r; return noErr; }
    if (inSpace == 2) { r.x *= sc; r.y *= sc; r.w *= sc; r.h *= sc; *outBounds = r; return noErr; }
    if (inSpace == 3) { h6_R f = frame_g(inWindow); r.x -= f.x; r.y -= f.y; *outBounds = r; return noErr; }
    return paramErr;
}
void MoveWindow(void *window, i16 hGlobal, i16 vGlobal, u8 front) {
    if (!h6_is_window(window)) return;
    h6_R c = content_g(window), f = frame_g(window);
    f.x += hGlobal - c.x; f.y += vGlobal - c.y;
    set_frame_g(window, f);
    if (front) SelectWindow(window);
}
OSStatus MoveWindowStructure(void *window, i16 hGlobal, i16 vGlobal) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    h6_R f = frame_g(window);
    f.x = hGlobal; f.y = vGlobal;
    set_frame_g(window, f);
    return noErr;
}
void SizeWindow(void *window, i16 w, i16 h, u8 fUpdate) {
    (void)fUpdate;
    if (!h6_is_window(window) || w < 0 || h < 0) return;
    h6_R c = content_g(window);
    c.w = w; c.h = h;
    set_content_g(window, c);
}
OSStatus SetWindowResizeLimits(void *inWindow, const h6_S *inMinLimits, const h6_S *inMaxLimits) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (inMinLimits) { wi->min_size = *inMinLimits; MSG(void, (id)inWindow, "setContentMinSize:", *inMinLimits); }
    if (inMaxLimits) { wi->max_size = *inMaxLimits; MSG(void, (id)inWindow, "setContentMaxSize:", *inMaxLimits); }
    wi->has_limits = 1;
    return noErr;
}
/* área útil da tela: o visibleFrame (sem a barra de menus e o Dock), global */
static h6_R avail_g(void *w) {
    id sc = w && responds((id)w, "screen") ? MSG0(id, (id)w, "screen") : 0;
    if (!sc) sc = MSG0(id, (id)h6_cls("NSScreen"), "mainScreen");
    h6_R v = sc ? ((h6_R (*)(id, SEL))objc_msgSend_stret)(sc, sel_registerName("visibleFrame")) : (h6_R){0, 0, 0, 0};
    if (v.w <= 0 || v.h <= 0) { h6_R s = {0, 24, 1440, h6_screen_h() - 24}; return s; }
    return h6_global_from_cocoa(v);
}
OSStatus HIWindowGetAvailablePositioningBounds(u32 inDisplay, u32 inSpace, h6_R *outAvailableRect) {
    (void)inDisplay;
    if (!outAvailableRect) return paramErr;
    if (inSpace != 1 && inSpace != 2) return paramErr;
    h6_R r = avail_g(0);
    if (inSpace == 2) {
        double f = MSG0(double, MSG0(id, (id)h6_cls("NSScreen"), "mainScreen"), "backingScaleFactor");
        if (f <= 0) f = 1;
        r.x *= f; r.y *= f; r.w *= f; r.h *= f;
    }
    *outAvailableRect = r;
    return noErr;
}
OSStatus HIWindowCopyAvailablePositioningShape(u32 inDisplay, u32 inSpace, id *outShape) {
    if (!outShape) return paramErr;
    h6_R r;
    OSStatus rc = HIWindowGetAvailablePositioningBounds(inDisplay, inSpace, &r);
    if (rc) return rc;
    *outShape = HIShapeCreateWithRect(&r);
    return *outShape ? noErr : h6_memFullErr;
}
OSStatus HIWindowGetGreatestAreaDisplay(void *inWindow, u32 inRegion, u32 inSpace, u32 *outGreatestDisplay, h6_R *outGreatestDisplayRect) {
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    h6_R r;
    if (!region_of(inWindow, inRegion, &r)) return h6_errWindowRegionCodeInvalid;
    if (inSpace != 1 && inSpace != 2) return paramErr;
    /* o mOS tem uma tela: a maior área é sempre a dela */
    u32 d = CGMainDisplayID();
    if (outGreatestDisplay) *outGreatestDisplay = d;
    if (outGreatestDisplayRect) *outGreatestDisplayRect = CGDisplayBounds(d);
    return noErr;
}
/* estado padrão (zoom): o maior retângulo de conteúdo que cabe na área útil, ou o ideal limitado a ela */
static h6_R standard_state(void *w, const h6_Point *ideal) {
    h6_R a = avail_g(w), f = frame_g(w), c = content_g(w);
    double l = c.x - f.x, t = c.y - f.y, rr = (f.x + f.w) - (c.x + c.w), b = (f.y + f.h) - (c.y + c.h);
    h6_R s = {a.x + l, a.y + t, a.w - l - rr, a.h - t - b};
    if (ideal && ideal->h > 0 && ideal->v > 0) {
        if (ideal->h < s.w) s.w = ideal->h;
        if (ideal->v < s.h) s.h = ideal->v;
        /* fica onde está, puxada para dentro da área útil */
        s.x = c.x; s.y = c.y;
        if (s.x + s.w + rr > a.x + a.w) s.x = a.x + a.w - rr - s.w;
        if (s.y + s.h + b > a.y + a.h) s.y = a.y + a.h - b - s.h;
        if (s.x - l < a.x) s.x = a.x + l;
        if (s.y - t < a.y) s.y = a.y + t;
    }
    return s;
}
h6_Rect *GetWindowStandardState(void *window, h6_Rect *rect) {
    if (!rect) return 0;
    if (!h6_is_window(window)) { memset(rect, 0, sizeof *rect); return rect; }
    *rect = h6_to_qd(standard_state(window, 0));
    return rect;
}
u8 IsWindowInStandardState(void *inWindow, const h6_Point *inIdealSize, h6_Rect *outIdealStandardState) {
    if (!h6_is_window(inWindow)) return 0;
    h6_R s = standard_state(inWindow, inIdealSize);
    if (outIdealStandardState) *outIdealStandardState = h6_to_qd(s);
    h6_Rect a = h6_to_qd(content_g(inWindow)), b = h6_to_qd(s);
    return a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right;
}
OSStatus GetWindowIdealUserState(void *inWindow, h6_Rect *outUserState) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!outUserState) return paramErr;
    /* sem estado guardado, o do usuário é o atual */
    *outUserState = wi->has_user_state ? wi->user_state : h6_to_qd(content_g(inWindow));
    return noErr;
}
OSStatus SetWindowIdealUserState(void *inWindow, const h6_Rect *inUserState) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!inUserState) return paramErr;
    wi->user_state = *inUserState;
    wi->has_user_state = 1;
    return noErr;
}
h6_Rect *GetWindowPortBounds(void *window, h6_Rect *bounds) {
    if (!bounds) return 0;
    memset(bounds, 0, sizeof *bounds);
    if (!h6_is_window(window)) return bounds;
    h6_R c = content_g(window);
    bounds->right = (i16)c.w; bounds->bottom = (i16)c.h;
    return bounds;
}
/* kWindowConstrainMayResize 1, MoveRegardlessOfFit 2, AllowPartial 4, CalcOnly 8, MoveMinimum 64 */
OSStatus ConstrainWindowToScreen(void *inWindowRef, u32 inRegionCode, u32 inOptions, const h6_Rect *inScreenRect, h6_Rect *outStructure) {
    if (!h6_is_window(inWindowRef)) return h6_errInvalidWindowRef;
    h6_R reg;
    if (!region_of(inWindowRef, inRegionCode, &reg)) return h6_errWindowRegionCodeInvalid;
    h6_R scr = inScreenRect ? h6_from_qd(inScreenRect) : avail_g(inWindowRef);
    h6_R f = frame_g(inWindowRef);
    double dx = 0, dy = 0, dw = 0, dh = 0;
    OSStatus rc = noErr;
    if (inOptions & 4) {                 /* parte da região basta: só puxa se saiu de todo */
        if (reg.x >= scr.x + scr.w) dx = scr.x + scr.w - 20 - reg.x;
        if (reg.x + reg.w <= scr.x) dx = scr.x + 20 - (reg.x + reg.w);
        if (reg.y >= scr.y + scr.h) dy = scr.y + scr.h - 20 - reg.y;
        if (reg.y < scr.y) dy = scr.y - reg.y;           /* a barra de título nunca fica acima da área útil */
    } else {
        if ((reg.w > scr.w || reg.h > scr.h) && (inOptions & 1)) {   /* não cabe: encolhe */
            if (reg.w > scr.w) dw = scr.w - reg.w;
            if (reg.h > scr.h) dh = scr.h - reg.h;
            reg.w += dw; reg.h += dh;
        } else if ((reg.w > scr.w || reg.h > scr.h) && !(inOptions & 2)) rc = -5611;   /* errWindowDoesNotFitOnscreen */
        if (reg.x + reg.w > scr.x + scr.w) dx = scr.x + scr.w - (reg.x + reg.w);
        if (reg.x + dx < scr.x) dx = scr.x - reg.x;
        if (reg.y + reg.h > scr.y + scr.h) dy = scr.y + scr.h - (reg.y + reg.h);
        if (reg.y + dy < scr.y) dy = scr.y - reg.y;
    }
    if (rc) return rc;
    f.x += dx; f.y += dy; f.w += dw; f.h += dh;
    if (outStructure) *outStructure = h6_to_qd(f);
    if (!(inOptions & 8) && (dx || dy || dw || dh)) set_frame_g(inWindowRef, f);
    return noErr;
}
/* kWindowCenterOnMainScreen 1, OnParentWindow 2, OnParentWindowScreen 3, Cascade… 4/5/6/10, AlertPosition… 7/8/9 */
OSStatus RepositionWindow(void *window, void *parentWindow, u32 method) {
    if (!h6_is_window(window)) return h6_errInvalidWindowRef;
    if (method < 1 || method > 10) return paramErr;
    int on_parent = method == 2 || method == 5 || method == 8;
    int parent_screen = method == 3 || method == 6 || method == 9 || method == 10;
    if ((on_parent || method == 10) && !h6_is_window(parentWindow)) return paramErr;
    h6_R f = frame_g(window);
    h6_R area = on_parent ? frame_g(parentWindow) : avail_g(parent_screen && h6_is_window(parentWindow) ? parentWindow : 0);
    if (method == 1 || method == 2 || method == 3) {          /* centro */
        f.x = area.x + (area.w - f.w) / 2; f.y = area.y + (area.h - f.h) / 2;
    } else if (method >= 7 && method <= 9) {                  /* posição de alerta: centro na horizontal, 1/3 acima */
        f.x = area.x + (area.w - f.w) / 2; f.y = area.y + (area.h - f.h) / 3;
    } else {                                                  /* cascata: 10 + 10 a partir da mãe ou do canto */
        h6_R p = h6_is_window(parentWindow) ? frame_g(parentWindow) : (h6_R){area.x, area.y, 0, 0};
        f.x = (method == 4 || method == 6) && !h6_is_window(parentWindow) ? area.x + 10 : p.x + 10;
        f.y = (method == 4 || method == 6) && !h6_is_window(parentWindow) ? area.y + 10 : p.y + 10;
        if (f.x + f.w > area.x + area.w || f.y + f.h > area.y + area.h) { f.x = area.x + 10; f.y = area.y + 10; }
    }
    if (f.y < area.y && !on_parent) f.y = area.y;
    set_frame_g(window, f);
    return noErr;
}
void DragWindow(void *window, h6_Point startPt, const h6_Rect *boundsRect) {
    (void)startPt; (void)boundsRect;
    if (!h6_is_window(window)) return;
    id ev = NSApp ? MSG0(id, NSApp, "currentEvent") : 0;
    if (!ev) ev = h6_last_nsevent();
    h6_R before = content_g(window);
    if (ev) MSG(void, (id)window, "performWindowDragWithEvent:", ev);
    h6_R after = content_g(window);
    if (before.x != after.x || before.y != after.y) send_bounds_changed(window, before, after, 1u << 0);
    /* sem a tecla Command, o Carbon também traz a janela para a frente */
    if (!ev || !(MSG0(u64, ev, "modifierFlags") & (1u << 20))) SelectWindow(window);
}

/* ================================================================ achar a janela num ponto */
static i16 part_at(void *w, h6_R p) {
    h6_R r;
    static const u32 order[] = {R_CLOSE, R_ZOOM, R_COLLAPSE, R_PROXY, R_GROW, R_CONTENT, R_DRAG};
    static const i16 part[] = {inGoAway, inZoomIn, inCollapseBox, inProxyIcon, inGrow, inContent, inDrag};
    for (unsigned i = 0; i < sizeof order / sizeof order[0]; i++)
        if (region_of(w, order[i], &r) && r.w > 0 && r.h > 0 && p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h) {
            if (part[i] == inZoomIn && IsWindowInStandardState(w, 0, 0)) return inZoomOut;
            return part[i];
        }
    return inStructure;
}
i16 FindWindow(h6_Point thePoint, void **window) {
    h6_R p = {thePoint.h, thePoint.v, 0, 0};
    if (window) *window = 0;
    if (p.y < 24 && p.y >= 0) return inMenuBar;       /* barra de menus do mOS: 24 pontos */
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i < n; i++) {
        if (!visible(ws[i])) continue;
        h6_R f = frame_g(ws[i]);
        if (p.x < f.x || p.x >= f.x + f.w || p.y < f.y || p.y >= f.y + f.h) continue;
        h6_win *wi = wi_known(ws[i]);
        if (wi && (wi->attrs & WA_IGNORECLICKS)) continue;
        if (window) *window = ws[i];
        return part_at(ws[i], p);
    }
    return inDesk;
}
/* kHIWindowIgnoreClicks / opções: 0 = todas as janelas visíveis que recebem cliques */
OSStatus HIWindowFindAtLocation(const h6_P *inLocation, u32 inSpace, void *inStartWindow, u32 inOptions, void **outWindow,
                                i16 *outWindowPart, h6_P *outWindowLocation) {
    (void)inOptions;
    if (!inLocation) return paramErr;
    if (inSpace != 1 && inSpace != 2) return paramErr;
    h6_P loc = *inLocation;
    if (inSpace == 2) {
        double f = MSG0(double, MSG0(id, (id)h6_cls("NSScreen"), "mainScreen"), "backingScaleFactor");
        if (f > 0) { loc.x /= f; loc.y /= f; }
    }
    h6_R p = {loc.x, loc.y, 0, 0};
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST), i = 0;
    if (inStartWindow) { while (i < n && ws[i] != inStartWindow) i++; if (i == n) return h6_errInvalidWindowRef; }
    for (; i < n; i++) {
        if (!visible(ws[i])) continue;
        h6_R f = frame_g(ws[i]);
        if (p.x < f.x || p.x >= f.x + f.w || p.y < f.y || p.y >= f.y + f.h) continue;
        h6_win *wi = wi_known(ws[i]);
        if (wi && (wi->attrs & WA_IGNORECLICKS)) continue;
        if (outWindow) *outWindow = ws[i];
        if (outWindowPart) *outWindowPart = part_at(ws[i], p);
        if (outWindowLocation) { outWindowLocation->x = p.x - f.x; outWindowLocation->y = p.y - f.y; }
        return noErr;
    }
    if (outWindow) *outWindow = 0;
    if (outWindowPart) *outWindowPart = inDesk;
    return -5610;                                     /* errWindowNotFound */
}

/* ================================================================ recolher (minimizar) */
OSStatus CollapseWindow(void *window, u8 collapse) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (collapse && !(wi->attrs & WA_COLLAPSE)) return -5601;   /* errUnsupportedWindowAttributesForClass */
    if ((collapse != 0) == collapsed(window, wi)) return noErr;
    if (collapse) {
        if (responds((id)window, "miniaturize:")) MSG(void, (id)window, "miniaturize:", (id)0);
        else MSG(void, (id)window, "orderOut:", (id)0);
        wi->collapsed = 1;
        wsend(window, kWinCollapsed);
    } else {
        if (responds((id)window, "deminiaturize:")) MSG(void, (id)window, "deminiaturize:", (id)0);
        else MSG(void, (id)window, "orderFront:", (id)0);
        wi->collapsed = 0;
        wsend(window, kWinExpanded);
    }
    return noErr;
}
u8 IsWindowCollapsed(void *window) { h6_win *wi = wi_known(window); return wi && collapsed(window, wi); }
OSStatus CollapseAllWindows(u8 collapse) {
    id ws[W_MAXLIST];
    int n = win_list(ws, W_MAXLIST);
    for (int i = 0; i < n; i++) {
        h6_win *wi = wi_known(ws[i]);
        if (wi && (wi->attrs & WA_COLLAPSE) && (collapse ? visible(ws[i]) : collapsed(ws[i], wi))) CollapseWindow(ws[i], collapse);
    }
    return noErr;
}
u8 IsWindowLatentVisible(void *inWindow, u32 *outLatentVisible) {
    h6_win *wi = wi_known(inWindow);
    u32 why = 0;
    if (wi && wi->want_visible && !visible(inWindow) && !collapsed(inWindow, wi)) {
        if (NSApp && MSG0(BOOL, NSApp, "isHidden")) why |= 1u << 3;               /* kWindowLatentVisibleAppHidden */
        else if (class_floating(wi->wclass)) why |= 1u << 0;                       /* Floater: some com o app inativo */
        else why |= 1u << 1;                                                       /* Suspend */
        void *sp = wi->sheet_parent;
        h6_win *pw = sp ? wi_known(sp) : 0;
        if (pw && collapsed(sp, pw)) why = 1u << 4;                                /* CollapsedOwner */
    }
    if (outLatentVisible) *outLatentVisible = why;
    return why != 0;
}

/* ================================================================ modalidade */
OSStatus SetWindowModality(void *inWindow, u32 inModalKind, void *inUnavailableWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (inModalKind > 3) return paramErr;
    if (inModalKind == 3 && !h6_is_window(inUnavailableWindow)) return paramErr;   /* WindowModal pede a janela-mãe */
    wi->modality = inModalKind;
    wi->modal_parent = inModalKind == 3 ? inUnavailableWindow : 0;
    if (inModalKind == 1 || inModalKind == 2) MSG(void, (id)inWindow, "setLevel:", (i64)8);
    return noErr;
}
OSStatus GetWindowModality(void *inWindow, u32 *outModalKind, void **outUnavailableWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (outModalKind) *outModalKind = wi->modality;
    if (outUnavailableWindow) *outUnavailableWindow = wi->modality == 3 ? wi->modal_parent : 0;
    return noErr;
}
typedef struct { void *owner; void *found; } modctx;
static int modal_target(h6_rec *r, void *ctx) {
    modctx *c = ctx;
    h6_win *wi = r->ext;
    if (r->pure || !wi || r->key == c->owner) return 0;
    if (wi->modality == 3 && wi->modal_parent == c->owner && visible(r->key)) { c->found = r->key; return 1; }
    if (wi->sheet_parent == c->owner && visible(r->key)) { c->found = r->key; return 1; }
    return 0;
}
u8 HIWindowIsDocumentModalTarget(void *inWindow, void **outOwner) {
    if (outOwner) *outOwner = 0;
    if (!h6_is_window(inWindow)) return 0;
    modctx c = {inWindow, 0};
    h6_each(H6_K_WIN, modal_target, &c);
    if (outOwner) *outOwner = c.found;
    return c.found != 0;
}
OSStatus BeginAppModalStateForWindow(void *inWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    wi->modal_depth++;
    if (wi->modality == 0) wi->modality = 2;          /* kWindowModalityAppModal enquanto durar */
    MSG(void, (id)inWindow, "setLevel:", (i64)8);
    return noErr;
}
OSStatus EndAppModalStateForWindow(void *inWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (wi->modal_depth <= 0) return paramErr;
    if (--wi->modal_depth == 0) { if (wi->modality == 2) wi->modality = 0; apply_level(inWindow); }
    return noErr;
}
OSStatus RunAppModalLoopForWindow(void *inWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    BeginAppModalStateForWindow(inWindow);
    ShowWindow(inWindow);
    if (NSApp) MSG(i64, NSApp, "runModalForWindow:", (id)inWindow);
    EndAppModalStateForWindow(inWindow);
    return noErr;
}
OSStatus QuitAppModalLoopForWindow(void *inWindow) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (NSApp) MSG0(void, NSApp, "stopModal");
    return noErr;
}

/* ================================================================ folhas */
OSStatus ShowSheetWindow(void *inSheet, void *inParentWindow) {
    h6_win *si = wi_known(inSheet);
    if (!si || !h6_is_window(inParentWindow)) return h6_errInvalidWindowRef;
    if (si->wclass != W_kSheet && si->wclass != W_kSheetAlert) return -5601;
    if (si->sheet_parent && visible(inSheet)) return paramErr;      /* já aberta */
    si->sheet_parent = inParentWindow;
    si->modality = 3; si->modal_parent = inParentWindow;
    si->want_visible = 1;
    if (responds((id)inParentWindow, "beginSheet:completionHandler:")) {
        MSG(void, (id)inParentWindow, "beginSheet:completionHandler:", (id)inSheet, (id)0);
    } else {
        /* sem folha no AppKit: janela-filha no alto, centrada na mãe */
        h6_R p = content_g(inParentWindow), f = frame_g(inSheet);
        f.x = p.x + (p.w - f.w) / 2; f.y = p.y;
        set_frame_g(inSheet, f);
        MSG(void, (id)inParentWindow, "addChildWindow:ordered:", (id)inSheet, (i64)1);
        MSG(void, (id)inSheet, "makeKeyAndOrderFront:", (id)0);
    }
    wsend(inSheet, kWinShown);
    return noErr;
}
OSStatus HideSheetWindow(void *inSheet) {
    h6_win *si = wi_known(inSheet);
    if (!si) return h6_errInvalidWindowRef;
    void *p = si->sheet_parent;
    if (!p) return paramErr;
    if (responds((id)p, "endSheet:") && responds((id)p, "attachedSheet") && MSG0(id, (id)p, "attachedSheet") == (id)inSheet)
        MSG(void, (id)p, "endSheet:", (id)inSheet);
    else { MSG(void, (id)p, "removeChildWindow:", (id)inSheet); MSG(void, (id)inSheet, "orderOut:", (id)0); }
    si->sheet_parent = 0; si->modality = 0; si->modal_parent = 0; si->want_visible = 0;
    wsend(inSheet, kWinHidden);
    if (h6_is_window(p) && visible(p)) MSG0(void, (id)p, "makeKeyWindow");
    return noErr;
}
/* solta a folha da mãe sem esconder (ela continua aberta como janela) */
OSStatus DetachSheetWindow(void *inSheet) {
    h6_win *si = wi_known(inSheet);
    if (!si) return h6_errInvalidWindowRef;
    if (!si->sheet_parent) return paramErr;
    if (responds((id)si->sheet_parent, "removeChildWindow:")) MSG(void, (id)si->sheet_parent, "removeChildWindow:", (id)inSheet);
    si->sheet_parent = 0; si->modality = 0; si->modal_parent = 0;
    return noErr;
}
OSStatus GetSheetWindowParent(void *inSheet, void **outParentWindow) {
    h6_win *si = wi_known(inSheet);
    if (!si) return h6_errInvalidWindowRef;
    if (!outParentWindow) return paramErr;
    *outParentWindow = si->sheet_parent;
    return si->sheet_parent ? noErr : paramErr;
}

/* ================================================================ ícone proxy */
typedef char **AliasHandle_t;
int FSRefMakePath(const void *ref, u8 *path, u32 max);
OSErr FSResolveAlias(const void *fromFile, AliasHandle_t alias, void *target, u8 *wasChanged);
static void set_proxy(void *w, h6_win *wi, id url) {
    if (wi->proxy_url) objc_release(wi->proxy_url);
    wi->proxy_url = url;
    MSG(void, (id)w, "setRepresentedURL:", url);
}
OSStatus SetWindowProxyAlias(void *inWindow, AliasHandle_t inAlias) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!inAlias || !*inAlias) return paramErr;
    u8 ref[80];
    u8 changed = 0;
    OSStatus rc = FSResolveAlias(0, inAlias, ref, &changed);
    if (rc) return rc;
    char path[1024];
    if (FSRefMakePath(ref, (u8 *)path, sizeof path)) return -43;   /* fnfErr */
    id url = MSG(id, (id)h6_cls("NSURL"), "fileURLWithPath:", cx_str(path));
    set_proxy(inWindow, wi, url ? objc_retain(url) : 0);
    return noErr;
}
/* IconRef: o window server do mOS desenha o ícone do arquivo representado; sem arquivo, guarda só o tipo genérico */
OSStatus SetWindowProxyIcon(void *window, void *icon) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (!icon) return paramErr;
    if (!wi->proxy_url) {
        id url = MSG(id, (id)h6_cls("NSURL"), "fileURLWithPath:", cx_str("/"));
        set_proxy(window, wi, url ? objc_retain(url) : 0);
    }
    wi->proxy_type = 1;
    return noErr;
}
OSStatus RemoveWindowProxy(void *window) {
    h6_win *wi = wi_known(window);
    if (!wi) return h6_errInvalidWindowRef;
    if (wi->proxy_url) objc_release(wi->proxy_url);
    wi->proxy_url = 0; wi->proxy_type = 0;
    MSG(void, (id)window, "setRepresentedURL:", (id)0);
    return noErr;
}

/* ================================================================ barra de ferramentas */
OSStatus SetWindowToolbar(void *inWindow, void *inToolbar) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    h6_rec *t = inToolbar ? h6_find(inToolbar) : 0;
    if (inToolbar && (!t || t->kind != H6_K_TOOLBAR)) return paramErr;
    if (inToolbar) h6_retain(inToolbar);
    if (wi->toolbar) h6_release(wi->toolbar);
    wi->toolbar = inToolbar;
    if (!inToolbar) wi->toolbar_visible = 0;
    return noErr;
}
OSStatus ShowHideWindowToolbar(void *inWindow, u8 inShow, u8 inAnimate) {
    (void)inAnimate;
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    if (!wi->toolbar) return paramErr;
    wi->toolbar_visible = inShow != 0;
    return noErr;
}
u8 IsWindowToolbarVisible(void *inWindow) { h6_win *wi = wi_known(inWindow); return wi && wi->toolbar && wi->toolbar_visible; }

/* ================================================================ tela, escala, CGWindowID */
static int g_updates_off;
OSStatus DisableScreenUpdates(void) { g_updates_off++; NSDisableScreenUpdates(); return noErr; }
OSStatus EnableScreenUpdates(void) {
    if (g_updates_off <= 0) return noErr;
    g_updates_off--;
    NSEnableScreenUpdates();
    return noErr;
}
OSStatus HIWindowFlush(void *inWindow) {
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    /* o compositor do mOS apresenta o que foi desenhado a cada quadro: o flush explícito só pede o redesenho pendente */
    if (responds((id)inWindow, "flushWindow")) MSG0(void, (id)inWindow, "flushWindow");
    else if (responds((id)inWindow, "displayIfNeeded")) MSG0(void, (id)inWindow, "displayIfNeeded");
    return noErr;
}
u32 HIWindowGetCGWindowID(void *inWindow) { return h6_is_window(inWindow) ? (u32)MSG0(i64, (id)inWindow, "windowNumber") : 0; }
void *HIWindowFromCGWindowID(u32 inWindowID) {
    if (!inWindowID || !NSApp) return 0;
    id w = MSG(id, NSApp, "windowWithWindowNumber:", (i64)inWindowID);
    return h6_is_window(w) ? (void *)w : 0;
}
/* kHIWindowScaleModeUnscaled 0, Magnified 1, FrameworkScaled 2 */
OSStatus HIWindowGetScaleMode(void *inWindow, u32 *outMode, double *outScaleFactor) {
    h6_win *wi = wi_known(inWindow);
    if (!wi) return h6_errInvalidWindowRef;
    double f = MSG0(double, (id)inWindow, "backingScaleFactor");
    if (f <= 0) f = 1;
    /* o mOS usa resolução independente (fator 1 em pontos): sem ampliação nem escala do framework */
    if (outMode) *outMode = (wi->attrs & (1u << 20)) && f != 1 ? 2 : 0;
    if (outScaleFactor) *outScaleFactor = (wi->attrs & (1u << 20)) ? f : 1.0;
    return noErr;
}

/* ================================================================ transições */
H6_PACK_BEGIN
typedef struct { u32 version; double duration; void *window; void *userData; } h6_TransitionWindowOptions;
H6_PACK_END
static OSStatus transition(void *w, u32 effect, u32 action, const h6_R *bounds, void *parent) {
    h6_win *wi = wi_known(w);
    if (!wi) return h6_errInvalidWindowRef;
    if (effect < 1 || effect > 5 || action < 1 || action > 4) return paramErr;
    /* o mOS não anima a transição: o estado final vem de uma vez (o que o macOS faz com as animações desligadas) */
    switch (action) {
    case 1:                                     /* kWindowShowTransitionAction */
        if (effect == 2 && parent) return ShowSheetWindow(w, parent);
        ShowWindow(w);
        return noErr;
    case 2:                                     /* kWindowHideTransitionAction */
        if (effect == 2 && wi->sheet_parent) return HideSheetWindow(w);
        if (effect == 5 && (wi->attrs & WA_COLLAPSE)) return CollapseWindow(w, 1);   /* gênio: recolhe para o Dock */
        HideWindow(w);
        return noErr;
    case 3: case 4:                             /* Move / Resize: bounds é a nova estrutura */
        if (!bounds) return paramErr;
        if (action == 3) { h6_R f = frame_g(w); f.x = bounds->x; f.y = bounds->y; set_frame_g(w, f); }
        else set_frame_g(w, *bounds);
        return noErr;
    }
    return paramErr;
}
OSStatus TransitionWindow(void *inWindow, u32 inEffect, u32 inAction, const h6_Rect *inRect) {
    h6_R r;
    if (inRect) r = h6_from_qd(inRect);
    return transition(inWindow, inEffect, inAction, inRect ? &r : 0, 0);
}
OSStatus TransitionWindowWithOptions(void *inWindow, u32 inEffect, u32 inAction, const h6_R *inBounds, u8 inAsync,
                                     const h6_TransitionWindowOptions *inOptions) {
    (void)inAsync;
    void *parent = inOptions && inOptions->window && h6_is_window(inOptions->window) ? inOptions->window : 0;
    if (inEffect == 2 && inAction == 1 && !parent) return paramErr;
    OSStatus rc = transition(inWindow, inEffect, inAction, inBounds, parent);
    if (rc == noErr && inAsync) {
        /* kEventWindowTransitionCompleted (89) com o userData das opções */
        cc_event *e = wev(inWindow, 89);
        if (e) {
            void *ud = inOptions ? inOptions->userData : 0;
            cc_event_set(e, 0x77747564u /* kEventParamWindowTransitionUserData 'wtud' */, H6_typeVoidPtr, sizeof ud, &ud);
            cc_event_set(e, 0x77746163u /* kEventParamWindowTransitionAction 'wtac' */, 0x77746163u, sizeof inAction, &inAction);
            cc_event_set(e, 0x77746566u /* kEventParamWindowTransitionEffect 'wtef' */, 0x77746566u, sizeof inEffect, &inEffect);
            wsend_ev(inWindow, e);
        }
    }
    return rc;
}
