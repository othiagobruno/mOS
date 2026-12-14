/*
 * mOS libSystem — CoreGraphics: mais SPI do window server (CGS*) e do Process Services antigo (CPS*), as que têm
 * assinatura conhecida e sentido claro no mOS. As outras operações CGS ficam em cg_wserver.c e cg_corpus.c.
 *
 * Conexão: o mOS tem uma conexão por processo (CGSMainConnectionID, quartzcore.c); pedir uma nova devolve essa.
 * Telas: uma tela (CGMainDisplayID); as listas e os limites vêm do CGDirectDisplay (cgdisplay.c).
 * Janelas: as do compositor (cx_cg_window_at, DEV_WINDOW_LIST); as que mudam estado precisam ser do próprio processo
 * e viram a mensagem do NSWindow correspondente, como em cg_wserver.c. Um Space só (MOS_SPACE em cg_corpus.c).
 * CPS*: a forma antiga das funções do Process Manager (appkit_carbon.c), com o mesmo ProcessSerialNumber.
 */
#include <stdbool.h>
#include "foundation.h"
#include "sys.h"
#include "../../kernel/include/compat_gui.h"
#include "computeruse_win.h"
#include <string.h>
#include <stdlib.h>

typedef double CGFloat;
typedef struct { CGFloat x, y; } CGPoint;
typedef struct { CGFloat width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { CGFloat a, b, c, d, tx, ty; } CGAffineTransform;
typedef i32 CGError;
typedef i16 OSErr;
typedef struct { u32 hi, lo; } cps_psn_t;          /* ProcessSerialNumber / CPSProcessSerNum */
enum { kCGErrorSuccess = 0, kCGErrorFailure = 1000, kCGErrorIllegalArgument = 1001, kCGErrorInvalidConnection = 1002,
       kCGErrorRangeCheck = 1007 };

int getpid(void);
u32 CGSMainConnectionID(void);
u32 CGMainDisplayID(void);
size_t CGDisplayPixelsHigh(u32 d);
int CGGetActiveDisplayList(u32 max, u32 *ids, u32 *count);
int CGGetOnlineDisplayList(u32 max, u32 *ids, u32 *count);
int CGGetDisplaysWithPoint(double x, double y, u32 max, u32 *ids, u32 *count);
int CGGetDisplaysWithRect(CGRect r, u32 max, u32 *ids, u32 *count);
CGRect CGDisplayBounds(u32 d);
CGError CGDisplayHideCursor(u32 d);
CGError CGDisplayShowCursor(u32 d);
void *CGEventCreate(void *src);
CGPoint CGEventGetLocation(void *e);
void CFRelease(const void *o);
u8 IsSecureEventInputEnabled(void);
void NSDisableScreenUpdates(void);
void NSEnableScreenUpdates(void);
CGError CGSGetRegionBounds(const void *r, CGRect *out);
int cx_appkit_window_number(id w);
void objc_release(id o);
OSErr GetCurrentProcess(cps_psn_t *psn);
OSErr GetFrontProcess(cps_psn_t *psn);
OSErr SetFrontProcess(cps_psn_t *psn);
OSErr GetNextProcess(cps_psn_t *psn);
OSErr SameProcess(const cps_psn_t *a, const cps_psn_t *b, u8 *out);
OSErr GetProcessForPID(int pid, cps_psn_t *psn);
OSErr TransformProcessType(const cps_psn_t *psn, u32 type);
void setprogname(const char *p);
SEL sel_registerName(const char *s);

static int conn_ok(u32 cid) { return cid == CGSMainConnectionID() || cid == 0; }

/* ================================================================ conexão */
CGError CGSInitialize(void) { return kCGErrorSuccess; }     /* a conexão já existe quando o processo começa */
CGError CGSNewConnection(i32 attrs, u32 *cid) {
    (void)attrs;
    if (!cid) return kCGErrorIllegalArgument;
    *cid = CGSMainConnectionID();
    return kCGErrorSuccess;
}
CGError CGSReleaseConnection(u32 cid) { return conn_ok(cid) ? kCGErrorSuccess : kCGErrorInvalidConnection; }   /* a do processo não fecha */
CGError CGSConnectionGetPID(u32 cid, int *pid) {
    if (!pid) return kCGErrorIllegalArgument;
    if (!conn_ok(cid)) { *pid = 0; return kCGErrorInvalidConnection; }
    *pid = getpid();
    return kCGErrorSuccess;
}
/* só o próprio processo tem conexão visível daqui */
CGError CGSGetConnectionIDForPSN(u32 cid, const cps_psn_t *psn, u32 *out) {
    (void)cid;
    if (!psn || !out) return kCGErrorIllegalArgument;
    cps_psn_t me;
    u8 same = 0;
    GetCurrentProcess(&me);
    if ((psn->hi == 0 && psn->lo == 2) || (SameProcess(psn, &me, &same) == 0 && same)) { *out = CGSMainConnectionID(); return kCGErrorSuccess; }
    *out = 0;
    return kCGErrorIllegalArgument;
}

/* ================================================================ telas (CGDirectDisplay.h com outro nome) */
u32 CGSMainDisplayID(void) { return CGMainDisplayID(); }
CGError CGSGetDisplayBounds(u32 d, CGRect *r) {
    if (!r) return kCGErrorIllegalArgument;
    if (d != CGMainDisplayID()) { CGRect z = {{0, 0}, {0, 0}}; *r = z; return kCGErrorIllegalArgument; }
    *r = CGDisplayBounds(d);
    return kCGErrorSuccess;
}
CGError CGSGetNumberOfDisplays(u32 cid, i32 *n) { (void)cid; if (!n) return kCGErrorIllegalArgument; *n = 1; return kCGErrorSuccess; }
CGError CGSGetDisplayList(u32 max, u32 *ids, u32 *count) { return CGGetActiveDisplayList(max, ids, count); }
CGError CGSGetActiveDisplayList(u32 max, u32 *ids, u32 *count) { return CGGetActiveDisplayList(max, ids, count); }
CGError CGSGetOnlineDisplayList(u32 max, u32 *ids, u32 *count) { return CGGetOnlineDisplayList(max, ids, count); }
/* a tela só entra se contém o ponto / cruza o retângulo (CGGetDisplaysWith* do mOS lista a tela sempre) */
CGError CGSGetDisplaysWithPoint(const CGPoint *p, i32 max, u32 *ids, i32 *count) {
    if (!p || max < 0) return kCGErrorIllegalArgument;
    CGRect b = CGDisplayBounds(CGMainDisplayID());
    int in = p->x >= b.origin.x && p->y >= b.origin.y && p->x < b.origin.x + b.size.width && p->y < b.origin.y + b.size.height;
    if (in && ids && max) ids[0] = CGMainDisplayID();
    if (count) *count = in && (!ids || max) ? 1 : 0;
    return kCGErrorSuccess;
}
CGError CGSGetDisplaysWithRect(const CGRect *r, i32 max, u32 *ids, i32 *count) {
    if (!r || max < 0) return kCGErrorIllegalArgument;
    CGRect b = CGDisplayBounds(CGMainDisplayID());
    double x0 = r->size.width < 0 ? r->origin.x + r->size.width : r->origin.x, w = r->size.width < 0 ? -r->size.width : r->size.width;
    double y0 = r->size.height < 0 ? r->origin.y + r->size.height : r->origin.y, h = r->size.height < 0 ? -r->size.height : r->size.height;
    int in = x0 < b.origin.x + b.size.width && x0 + w > b.origin.x && y0 < b.origin.y + b.size.height && y0 + h > b.origin.y;
    if (in && ids && max) ids[0] = CGMainDisplayID();
    if (count) *count = in && (!ids || max) ? 1 : 0;
    return kCGErrorSuccess;
}

/* ================================================================ cursor e entrada */
CGError CGSShowCursor(u32 cid) { (void)cid; return CGDisplayShowCursor(CGMainDisplayID()); }
CGError CGSHideCursor(u32 cid) { (void)cid; return CGDisplayHideCursor(CGMainDisplayID()); }
CGError CGSForceShowCursor(u32 cid, bool force) { (void)cid; return force ? CGDisplayShowCursor(CGMainDisplayID()) : kCGErrorSuccess; }
/* esconde até o mouse mexer (NSCursor setHiddenUntilMouseMoves:) */
CGError CGSObscureCursor(u32 cid) {
    (void)cid;
    MSG(void, (id)cx_class_named("NSCursor"), "setHiddenUntilMouseMoves:", (BOOL)1);
    return kCGErrorSuccess;
}
CGError CGSGetCurrentCursorLocation(u32 cid, CGPoint *p) {
    (void)cid;
    if (!p) return kCGErrorIllegalArgument;
    void *e = CGEventCreate(0);
    *p = CGEventGetLocation(e);
    if (e) CFRelease(e);
    return kCGErrorSuccess;
}
bool CGSIsSecureEventInputSet(void) { return IsSecureEventInputEnabled() != 0; }

/* ================================================================ menu bar: esconder sozinha
 * O compositor do mOS não esconde a barra de menus; o pedido fica guardado para o Get e, se o NSApplication souber
 * presentationOptions, vira NSApplicationPresentationAutoHideMenuBar. */
enum { NSAppPresentationAutoHideMenuBar = 1 << 2 };
static id ns_app(void) { return MSG0(id, (id)cx_class_named("NSApplication"), "sharedApplication"); }
static i32 g_mb_autohide;
static int app_has_options(id app) {
    return app && MSG(BOOL, app, "respondsToSelector:", sel_registerName("setPresentationOptions:"));
}
CGError CGSGetMenuBarAutohideEnabled(u32 cid, i32 *on) {
    (void)cid;
    if (!on) return kCGErrorIllegalArgument;
    *on = g_mb_autohide;
    return kCGErrorSuccess;
}
CGError CGSSetMenuBarAutohideEnabled(u32 cid, i32 on) {
    (void)cid;
    g_mb_autohide = on != 0;
    id app = ns_app();
    if (app_has_options(app)) {
        u64 o = MSG0(u64, app, "presentationOptions");
        o = on ? (o | NSAppPresentationAutoHideMenuBar) : (o & ~(u64)NSAppPresentationAutoHideMenuBar);
        MSG(void, app, "setPresentationOptions:", o);
    }
    return kCGErrorSuccess;
}

/* ================================================================ janelas */
static int find_window(u32 wid, gui_cgwindow_t *w) {
    for (int i = 0; cx_cg_window_at(i, w); i++) if (w->number == wid) return 1;
    return 0;
}
static id own_window(u32 wid) {
    id app = ns_app();
    if (!app || !wid) return 0;
    id w = MSG(id, app, "windowWithWindowNumber:", (i64)wid);
    if (w) return w;
    nsarr_t *a = (nsarr_t *)MSG0(id, app, "windows");
    for (u64 i = 0; a && i < a->n; i++) if ((u32)cx_appkit_window_number(a->items[i]) == wid) return a->items[i];
    return 0;
}
#define MOS_SPACE 1
CGError CGSGetWorkspace(u32 cid, i32 *ws) { (void)cid; if (!ws) return kCGErrorIllegalArgument; *ws = MOS_SPACE; return kCGErrorSuccess; }
CGError CGSGetWindowWorkspace(u32 cid, u32 wid, i32 *ws) {
    (void)cid;
    gui_cgwindow_t w;
    if (!ws) return kCGErrorIllegalArgument;
    if (!find_window(wid, &w)) { *ws = 0; return kCGErrorIllegalArgument; }
    *ws = MOS_SPACE;
    return kCGErrorSuccess;
}
/* transformação da janela: do espaço global (origem em cima à esquerda) para o da janela */
CGError CGSGetWindowTransform(u32 cid, u32 wid, CGAffineTransform *t) {
    (void)cid;
    gui_cgwindow_t w;
    if (!t) return kCGErrorIllegalArgument;
    if (!find_window(wid, &w)) return kCGErrorIllegalArgument;
    CGAffineTransform r = {1, 0, 0, 1, -(double)w.x, -(double)w.y};
    *t = r;
    return kCGErrorSuccess;
}
/* atualização: o flush é o -flushWindow do NSWindow; Disable/Reenable são as do AppKit (contadas) */
CGError CGSFlushWindow(u32 cid, u32 wid, const void *region) {
    (void)cid; (void)region;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    MSG0(void, w, "flushWindow");
    return kCGErrorSuccess;
}
CGError CGSDisableUpdate(u32 cid) { if (!conn_ok(cid)) return kCGErrorInvalidConnection; NSDisableScreenUpdates(); return kCGErrorSuccess; }
CGError CGSReenableUpdate(u32 cid) { if (!conn_ok(cid)) return kCGErrorInvalidConnection; NSEnableScreenUpdates(); return kCGErrorSuccess; }

/* etiquetas (tags) da janela: um conjunto de 64 bits por janela; Set liga, Clear desliga, Get lê.
 * As que o compositor do mOS entende viram a propriedade do NSWindow: 0x200 "ignora o mouse"
 * (ignoresMouseEvents) e 0x800 "em todos os Spaces" (collectionBehavior CanJoinAllSpaces). */
#define NTAGS 64
static struct { u32 wid; u64 tags; } g_tags[NTAGS];
static u64 *tags_of(u32 wid, int make) {
    for (int i = 0; i < NTAGS; i++) if (g_tags[i].wid == wid) return &g_tags[i].tags;
    if (!make) return 0;
    for (int i = 0; i < NTAGS; i++) if (!g_tags[i].wid || !own_window(g_tags[i].wid)) { g_tags[i].wid = wid; g_tags[i].tags = 0; return &g_tags[i].tags; }
    return 0;
}
static u64 tags_in(const i32 *t, i32 size) {
    u64 v = 0;
    if (t && size >= 32) v = (u32)t[0];
    if (t && size >= 64) v |= (u64)(u32)t[1] << 32;
    return v;
}
static void tags_apply(id w, u64 tags) {
    MSG(void, w, "setIgnoresMouseEvents:", (BOOL)((tags & 0x200) != 0));
    u64 cb = MSG0(u64, w, "collectionBehavior");
    cb = tags & 0x800 ? cb | 1 : cb & ~(u64)1;            /* NSWindowCollectionBehaviorCanJoinAllSpaces */
    MSG(void, w, "setCollectionBehavior:", cb);
}
static CGError tags_change(u32 wid, const i32 *t, i32 size, int set) {
    id w = own_window(wid);
    if (!w || !t || size < 32) return kCGErrorIllegalArgument;
    u64 *p = tags_of(wid, 1);
    if (!p) return kCGErrorRangeCheck;
    u64 v = tags_in(t, size);
    *p = set ? *p | v : *p & ~v;
    tags_apply(w, *p);
    return kCGErrorSuccess;
}
CGError CGSSetWindowTags(u32 cid, u32 wid, const i32 *tags, i32 size) { (void)cid; return tags_change(wid, tags, size, 1); }
CGError CGSClearWindowTags(u32 cid, u32 wid, const i32 *tags, i32 size) { (void)cid; return tags_change(wid, tags, size, 0); }
CGError CGSGetWindowTags(u32 cid, u32 wid, i32 *tags, i32 size) {
    (void)cid;
    gui_cgwindow_t gw;
    if (!tags || size < 32) return kCGErrorIllegalArgument;
    if (!own_window(wid) && !find_window(wid, &gw)) return kCGErrorIllegalArgument;
    u64 *p = tags_of(wid, 0), v = p ? *p : 0;
    tags[0] = (i32)(u32)v;
    if (size >= 64) tags[1] = (i32)(u32)(v >> 32);
    return kCGErrorSuccess;
}

/* sombra: o compositor desenha a sombra padrão ou nenhuma (hasShadow); os parâmetros ficam guardados para o Get */
#define NSHADOW 32
static struct { u32 wid; float sd, dens; i32 ox, oy; u32 flags; } g_sh[NSHADOW];
CGError CGSSetWindowShadowAndRimParameters(u32 cid, u32 wid, float stddev, float density, i32 ox, i32 oy, u32 flags) {
    (void)cid;
    id w = own_window(wid);
    if (!w || stddev < 0 || density < 0) return kCGErrorIllegalArgument;
    MSG(void, w, "setHasShadow:", (BOOL)(density > 0 && stddev > 0));
    int k = -1;
    for (int i = 0; i < NSHADOW && k < 0; i++) if (g_sh[i].wid == wid) k = i;
    for (int i = 0; i < NSHADOW && k < 0; i++) if (!g_sh[i].wid || !own_window(g_sh[i].wid)) k = i;
    if (k < 0) return kCGErrorSuccess;
    g_sh[k].wid = wid; g_sh[k].sd = stddev; g_sh[k].dens = density; g_sh[k].ox = ox; g_sh[k].oy = oy; g_sh[k].flags = flags;
    return kCGErrorSuccess;
}
CGError CGSGetWindowShadowAndRimParameters(u32 cid, u32 wid, float *stddev, float *density, i32 *ox, i32 *oy, u32 *flags) {
    (void)cid;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    for (int i = 0; i < NSHADOW; i++)
        if (g_sh[i].wid == wid) {
            if (stddev) *stddev = g_sh[i].sd;
            if (density) *density = g_sh[i].dens;
            if (ox) *ox = g_sh[i].ox;
            if (oy) *oy = g_sh[i].oy;
            if (flags) *flags = g_sh[i].flags;
            return kCGErrorSuccess;
        }
    int on = MSG0(BOOL, w, "hasShadow") != 0;              /* a sombra padrão do compositor */
    if (stddev) *stddev = on ? 20.0f : 0;
    if (density) *density = on ? 0.5f : 0;
    if (ox) *ox = 0;
    if (oy) *oy = on ? 10 : 0;
    if (flags) *flags = 0;
    return kCGErrorSuccess;
}

/* janela nova do window server: um NSWindow sem borda, no retângulo da região (coordenadas globais, y para baixo),
 * com o x/y pedido como origem; backing 2 (buffered) é o único do mOS */
CGError CGSNewWindow(u32 cid, i32 backing, float x, float y, const void *region, u32 *wid) {
    (void)backing;
    if (!wid || !conn_ok(cid)) return kCGErrorIllegalArgument;
    *wid = 0;
    CGRect b;
    if (!region || CGSGetRegionBounds(region, &b) != kCGErrorSuccess || b.size.width <= 0 || b.size.height <= 0) return kCGErrorIllegalArgument;
    double H = (double)CGDisplayPixelsHigh(CGMainDisplayID());
    CGRect f = {{x + b.origin.x, H - (y + b.origin.y + b.size.height)}, {b.size.width, b.size.height}};
    id cls = (id)cx_class_named("NSWindow");
    id w = cls ? MSG0(id, cls, "alloc") : 0;
    if (!w) return kCGErrorFailure;
    w = MSG(id, w, "initWithContentRect:styleMask:backing:defer:", f, (u64)0, (u64)2, (BOOL)0);
    if (!w) return kCGErrorFailure;
    MSG(void, w, "setReleasedWhenClosed:", (BOOL)0);
    *wid = (u32)MSG0(i64, w, "windowNumber");
    return *wid ? kCGErrorSuccess : kCGErrorFailure;
}
CGError CGSReleaseWindow(u32 cid, u32 wid) {
    (void)cid;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    MSG0(void, w, "close");
    objc_release(w);                                       /* a referência do alloc do CGSNewWindow */
    return kCGErrorSuccess;
}

/* ================================================================ CPS (Process Services): o Process Manager */
OSErr CPSGetCurrentProcess(cps_psn_t *psn) { return GetCurrentProcess(psn); }
OSErr CPSGetFrontProcess(cps_psn_t *psn) { return GetFrontProcess(psn); }
OSErr CPSSetFrontProcess(cps_psn_t *psn) { return SetFrontProcess(psn); }
OSErr CPSGetNextProcess(cps_psn_t *psn) { return GetNextProcess(psn); }
OSErr CPSFindProcessByPID(int pid, cps_psn_t *psn) { return GetProcessForPID(pid, psn); }
OSErr CPSEqualProcess(const cps_psn_t *a, const cps_psn_t *b, u8 *same) { return SameProcess(a, b, same); }
/* liga a operação em primeiro plano (vira app com Dock e menu): a mesma coisa que TransformProcessType Foreground */
OSErr CPSEnableForegroundOperation(cps_psn_t *psn, u32 a, u32 b, u32 c, u32 d) {
    (void)a; (void)b; (void)c; (void)d;
    return TransformProcessType(psn, 1);                   /* kProcessTransformToForegroundApplication */
}
/* nome do processo no menu do app (o do próprio processo; os outros não são deste processo) */
OSErr CPSSetProcessName(cps_psn_t *psn, const char *name) {
    cps_psn_t me;
    u8 same = 0;
    if (!psn || !name) return -50;                         /* paramErr */
    GetCurrentProcess(&me);
    if (!(psn->hi == 0 && psn->lo == 2) && !(SameProcess(psn, &me, &same) == 0 && same)) return -600;   /* procNotFound */
    size_t n = strlen(name);                               /* o NSProcessInfo processName lê o __progname */
    char *c = malloc(n + 1);
    if (!c) return -108;                                   /* memFullErr */
    memcpy(c, name, n + 1);
    setprogname(c);                                        /* fica com o processo: o nome antigo pode estar em uso */
    return 0;
}
