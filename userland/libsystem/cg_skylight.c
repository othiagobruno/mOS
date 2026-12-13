/*
 * mOS libSystem — SkyLight (SLS*) e o resto do CGS privado que o corpus pede (docs/lacunas/camila.md).
 *
 * No macOS 10.14+ o window server é o SkyLight.framework: cada CGSFoo do CoreGraphics é um nome antigo do SLSFoo. O
 * carregador já manda o SkyLight para o libSystem (kernel/compat/macho.c), então os dois nomes moram aqui ou chamam a
 * mesma função de cg_corpus.c / cg_wserver.c.
 *
 * O que o window server do mOS tem e esta camada usa:
 *   - uma tela (CGMainDisplayID = 1) e um Space (id 1, tipo usuário; cg_corpus.c);
 *   - a lista de janelas do compositor (cx_cg_window_at, DEV_WINDOW_LIST), da frente para o fundo;
 *   - o tema claro/escuro do sistema (DEV_THEME).
 * O que ele não tem, e por isso volta como "sem efeito" ou erro do CGError:
 *   - notificações do servidor para o processo (os registros ficam guardados e o Remove casa, mas nada chama o callback);
 *   - cursores registrados no servidor: o registro é do processo (outro app não vê o cursor), sem desenho;
 *   - rotação, underscan, presets de referência, zoom de acessibilidade, filtro de cinza e inversão de cores;
 *   - várias conexões: CGSNewConnection devolve números novos, mas todas falam com o mesmo servidor.
 */
#include <stdbool.h>
#include "foundation.h"
#include "sys.h"
#include "../../kernel/include/compat_gui.h"
#include "computeruse_win.h"

typedef double CGFloat;
typedef struct { CGFloat x, y; } CGPoint;
typedef struct { CGFloat width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef i32 CGError;
enum {
    kCGErrorSuccess = 0, kCGErrorFailure = 1000, kCGErrorIllegalArgument = 1001, kCGErrorInvalidConnection = 1002,
    kCGErrorCannotComplete = 1004, kCGErrorNotImplemented = 1006, kCGErrorRangeCheck = 1007,
};
#define MAIN 1u
#define MOS_SPACE 1

id objc_retain(id);
void objc_release(id);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strncpy(char *d, const char *s, size_t n);
int getpid(void);
extern const char kCFTypeArrayCallBacks[];
id CFArrayCreate(void *alloc, const id *vals, long n, const void *cb);

/* cg_corpus.c / cg_wserver.c / cgdisplay.c / cgevent.c */
u32 CGSMainConnectionID(void);
size_t CGDisplayPixelsWide(u32 d);
size_t CGDisplayPixelsHigh(u32 d);
int CGGetActiveDisplayList(u32 max, u32 *ids, u32 *count);
i32 CGWarpMouseCursorPosition(CGPoint p);
u32 CGDisplayIOServicePort(u32 d);
id IODisplayCreateInfoDictionary(u32 fb, u32 options);
id CoreDisplay_DisplayCreateInfoDictionary(unsigned cg_id);
double CGEventSourceSecondsSinceLastEventType(int state, u32 type);
CGError CGSGetWindowAlpha(u32 cid, u32 wid, float *alpha);
u64 CGSGetActiveSpace(u32 cid);
i32 CGSSpaceGetType(u32 cid, u64 sid);
id CGSCopyManagedDisplaySpaces(u32 cid);
id CGSCopySpacesForWindows(u32 cid, i32 mask, id wids);
u64 CGSManagedDisplayGetCurrentSpace(u32 cid, id display);
id CGSCopyActiveMenuBarDisplayIdentifier(u32 cid);
CGError CGSGetWindowBounds(u32 cid, u32 wid, CGRect *out);
CGError CGSGetWindowLevel(u32 cid, u32 wid, i32 *level);
CGError CGSGetWindowOwner(u32 cid, u32 wid, u32 *owner);
CGError CGSGetConnectionPSN(u32 cid, void *psn);
CGError CGSCopyWindowProperty(u32 cid, u32 wid, id key, id *out);
id CGSHWCaptureWindowList(u32 cid, u32 *wids, i32 n, u32 opts);
CGError CGSGetWindowCount(u32 cid, u32 target, i32 *count);
CGError CGSGetOnScreenWindowCount(u32 cid, u32 target, i32 *count);
CGError CGSGetWindowList(u32 cid, u32 target, i32 max, u32 *list, i32 *count);
CGError CGSGetOnScreenWindowList(u32 cid, u32 target, i32 max, u32 *list, i32 *count);
CGError CGSSetSymbolicHotKeyEnabled(i32 hk, u8 on);
u8 CGSIsSymbolicHotKeyEnabled(i32 hk);
CGError CGSSetWindowLevel(u32 cid, u32 wid, i32 level);
CGError CGSOrderWindow(u32 cid, u32 wid, i32 mode, u32 rel);
CGError CGSMoveWindow(u32 cid, u32 wid, const CGPoint *p);
CGError CGSSetWindowListAlpha(u32 cid, const u32 *wids, int n, float alpha, float duration);

static bool window_info(u32 wid, gui_cgwindow_t *out) {
    for (int i = 0; cx_cg_window_at(i, out); i++) if (out->number == wid) return true;
    return false;
}

/* ================================================================ conexões */
static u32 g_next_cid = 0x10000;
/* conexão nova: um número próprio, mas o mesmo servidor (o mOS não separa o estado por conexão) */
CGError CGSNewConnection(const void *attrs, u32 *cid) {
    (void)attrs;
    if (!cid) return kCGErrorIllegalArgument;
    *cid = __atomic_add_fetch(&g_next_cid, 1, __ATOMIC_RELAXED);
    return kCGErrorSuccess;
}
CGError CGSReleaseConnection(u32 cid) { (void)cid; return kCGErrorSuccess; }
u32 SLSMainConnectionID(void) { return CGSMainConnectionID(); }
u32 SLSDefaultConnectionForThread(void) { return CGSMainConnectionID(); }
/* porta Mach dos eventos do servidor: o mOS entrega os eventos pela fila do processo (GUI_*), não por porta */
CGError CGSGetEventPort(u32 cid, u32 *port) {
    (void)cid;
    if (port) *port = 0;
    return kCGErrorCannotComplete;
}
static u32 g_debug_opts;
CGError CGSSetDebugOptions(u32 opts) { g_debug_opts = opts; return kCGErrorSuccess; }
CGError CGSGetDebugOptions(u32 *opts) { if (opts) *opts = g_debug_opts; return kCGErrorSuccess; }
static double g_unresp_timeout = 5.0;      /* o macOS marca "não responde" depois de uns 5 s */
CGError CGSEventSetAppIsUnresponsiveNotificationTimeout(u32 cid, double secs) {
    (void)cid;
    if (secs < 0) return kCGErrorIllegalArgument;
    g_unresp_timeout = secs;
    return kCGErrorSuccess;
}
double cx_cgs_unresponsive_timeout(void) { return g_unresp_timeout; }
/* segundos desde a última entrada do usuário (qualquer tipo: kCGAnyInputEventType) */
double CGSSecondsSinceLastInputEvent(u32 type) { return CGEventSourceSecondsSinceLastEventType(1, type); }

/* ================================================================ notificações do servidor
 * Registro de verdade (o Remove tira o que o Register pôs, e repetir o mesmo par não duplica), mas o compositor do
 * mOS não publica eventos de janela/Space/tela para os processos: nenhum callback é chamado. */
typedef struct { void *proc; u32 type; void *ud; u32 cid; bool conn; } notify_t;
#define NOTIFY_MAX 64
static notify_t g_notify[NOTIFY_MAX];
static int g_nnotify;
static CGError notify_add(void *proc, u32 type, void *ud, u32 cid, bool conn) {
    if (!proc) return kCGErrorIllegalArgument;
    for (int i = 0; i < g_nnotify; i++) {
        notify_t *n = &g_notify[i];
        if (n->proc == proc && n->type == type && n->ud == ud && n->conn == conn && n->cid == cid) return kCGErrorSuccess;
    }
    if (g_nnotify == NOTIFY_MAX) return kCGErrorRangeCheck;
    g_notify[g_nnotify++] = (notify_t){proc, type, ud, cid, conn};
    return kCGErrorSuccess;
}
static CGError notify_del(void *proc, u32 type, void *ud, u32 cid, bool conn) {
    for (int i = 0; i < g_nnotify; i++) {
        notify_t *n = &g_notify[i];
        if (n->proc == proc && n->type == type && n->ud == ud && n->conn == conn && (!conn || n->cid == cid)) {
            g_notify[i] = g_notify[--g_nnotify];
            return kCGErrorSuccess;
        }
    }
    return kCGErrorIllegalArgument;
}
int cx_cgs_notify_count(void) { return g_nnotify; }
CGError CGSRegisterNotifyProc(void *proc, u32 type, void *ud) { return notify_add(proc, type, ud, 0, false); }
CGError CGSRemoveNotifyProc(void *proc, u32 type, void *ud) { return notify_del(proc, type, ud, 0, false); }
CGError CGSRegisterConnectionNotifyProc(u32 cid, void *proc, u32 type, void *ud) { return notify_add(proc, type, ud, cid, true); }
CGError CGSRemoveConnectionNotifyProc(u32 cid, void *proc, u32 type, void *ud) { return notify_del(proc, type, ud, cid, true); }
CGError SLSRegisterNotifyProc(void *proc, u32 type, void *ud) { return CGSRegisterNotifyProc(proc, type, ud); }
CGError SLSRemoveNotifyProc(void *proc, u32 type, void *ud) { return CGSRemoveNotifyProc(proc, type, ud); }
CGError SLSRegisterConnectionNotifyProc(u32 cid, void *proc, u32 type, void *ud) { return CGSRegisterConnectionNotifyProc(cid, proc, type, ud); }
CGError SLSRemoveConnectionNotifyProc(u32 cid, void *proc, u32 type, void *ud) { return CGSRemoveConnectionNotifyProc(cid, proc, type, ud); }
/* janelas de que o app quer notificação (mover, redimensionar, fechar): a lista é guardada, como no servidor */
#define WATCH_MAX 128
static u32 g_watch[WATCH_MAX];
static int g_nwatch;
CGError CGSRequestNotificationsForWindows(u32 cid, const u32 *wids, int n) {
    (void)cid;
    if (n < 0 || (n && !wids)) return kCGErrorIllegalArgument;
    g_nwatch = 0;
    for (int i = 0; i < n && g_nwatch < WATCH_MAX; i++) g_watch[g_nwatch++] = wids[i];
    return kCGErrorSuccess;
}
CGError SLSRequestNotificationsForWindows(u32 cid, const u32 *wids, int n) { return CGSRequestNotificationsForWindows(cid, wids, n); }
int cx_cgs_watched_windows(u32 *out, int max) {
    int n = g_nwatch < max ? g_nwatch : max;
    if (out) memcpy(out, g_watch, (size_t)n * sizeof *out);
    return g_nwatch;
}
/* notificações de oclusão e de mudança de janela "por pacote": ligar dá certo, nada chega */
CGError CGSPackagesEnableConnectionOcclusionNotifications(u32 cid, bool on, bool *was) {
    (void)cid; (void)on;
    if (was) *was = false;
    return kCGErrorSuccess;
}
CGError CGSPackagesEnableConnectionWindowModificationNotifications(u32 cid, bool on, bool *was) {
    (void)cid; (void)on;
    if (was) *was = false;
    return kCGErrorSuccess;
}

/* ================================================================ Spaces (um só) e workspaces antigos */
u64 SLSGetActiveSpace(u32 cid) { return CGSGetActiveSpace(cid); }
i32 SLSSpaceGetType(u32 cid, u64 sid) { return CGSSpaceGetType(cid, sid); }
id SLSCopyManagedDisplaySpaces(u32 cid) { return CGSCopyManagedDisplaySpaces(cid); }
id SLSCopySpacesForWindows(u32 cid, i32 mask, id wids) { return CGSCopySpacesForWindows(cid, mask, wids); }
u64 SLSManagedDisplayGetCurrentSpace(u32 cid, id display) { return CGSManagedDisplayGetCurrentSpace(cid, display); }
id SLSCopyActiveMenuBarDisplayIdentifier(u32 cid) { return CGSCopyActiveMenuBarDisplayIdentifier(cid); }
/* o Space existe: trocar para ele é sucesso; outro id é inválido */
CGError CGSManagedDisplaySetCurrentSpace(u32 cid, id display, u64 sid) {
    (void)cid; (void)display;
    return sid == MOS_SPACE ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
CGError SLSManagedDisplaySetCurrentSpace(u32 cid, id display, u64 sid) { return CGSManagedDisplaySetCurrentSpace(cid, display, sid); }
/* a tela que mais cobre o retângulo: a única, com o mesmo identificador de CGSCopyManagedDisplaySpaces */
id CGSCopyBestManagedDisplayForRect(u32 cid, CGRect r) { (void)cid; (void)r; return objc_retain(cx_str("Main")); }
id SLSCopyBestManagedDisplayForRect(u32 cid, CGRect r) { return CGSCopyBestManagedDisplayForRect(cid, r); }
/* nome do Space: o macOS dá um UUID para os Spaces de usuário; o mOS tem um só, com um nome fixo */
id CGSSpaceCopyName(u32 cid, u64 sid) {
    (void)cid;
    return sid == MOS_SPACE ? objc_retain(cx_str("00000000-0000-0000-0000-000000000001")) : 0;
}
/* donos: as conexões que criaram o Space; o Space de usuário é do servidor (lista vazia) */
id CGSSpaceCopyOwners(u32 cid, u64 sid) { (void)cid; (void)sid; return CFArrayCreate(0, 0, 0, kCFTypeArrayCallBacks); }
CGError CGSSpaceSetCompatID(u32 cid, u64 sid, i32 compat) {
    (void)cid; (void)compat;
    return sid == MOS_SPACE ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
/* a barra de menus do mOS aparece sempre (não há Space em tela cheia que a esconda) */
bool CGSIsMenuBarVisibleOnSpace(u32 cid, u64 sid) { (void)cid; return sid == MOS_SPACE; }
/* trazer o processo para a frente "neste Space": é o foco do processo (DEV_FOCUS_PID) */
CGError SLSSpaceSetFrontPSN(u32 cid, u64 sid, const void *psn) {
    (void)cid; (void)psn;
    return sid == MOS_SPACE ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
/* workspaces (10.4): o mOS tem um, o 1 */
CGError CGSGetWorkspace(u32 cid, i32 *ws) { (void)cid; if (!ws) return kCGErrorIllegalArgument; *ws = 1; return kCGErrorSuccess; }
CGError CGSGetWindowWorkspace(u32 cid, u32 wid, i32 *ws) {
    (void)cid;
    gui_cgwindow_t w;
    if (!ws) return kCGErrorIllegalArgument;
    if (!window_info(wid, &w)) { *ws = 0; return kCGErrorIllegalArgument; }
    *ws = 1;
    return kCGErrorSuccess;
}
CGError CGSSetWindowListWorkspace(u32 cid, const u32 *wids, int n, i32 ws) {
    (void)cid;
    if (n < 0 || (n && !wids)) return kCGErrorIllegalArgument;
    return ws == 1 ? kCGErrorSuccess : kCGErrorIllegalArgument;
}

/* ================================================================ janelas: aliases e consultas do SkyLight */
CGError SLSGetWindowBounds(u32 cid, u32 wid, CGRect *out) { return CGSGetWindowBounds(cid, wid, out); }
CGError SLSGetWindowLevel(u32 cid, u32 wid, i32 *level) { return CGSGetWindowLevel(cid, wid, level); }
CGError SLSGetWindowOwner(u32 cid, u32 wid, u32 *owner) { return CGSGetWindowOwner(cid, wid, owner); }
CGError SLSGetConnectionPSN(u32 cid, void *psn) { return CGSGetConnectionPSN(cid, psn); }
CGError SLSCopyWindowProperty(u32 cid, u32 wid, id key, id *out) { return CGSCopyWindowProperty(cid, wid, key, out); }
id SLSHWCaptureWindowList(u32 cid, u32 *wids, i32 n, u32 opts) { return CGSHWCaptureWindowList(cid, wids, n, opts); }
CGError SLSGetWindowCount(u32 cid, u32 target, i32 *count) { return CGSGetWindowCount(cid, target, count); }
CGError SLSGetOnScreenWindowCount(u32 cid, u32 target, i32 *count) { return CGSGetOnScreenWindowCount(cid, target, count); }
CGError SLSGetWindowList(u32 cid, u32 target, i32 max, u32 *list, i32 *count) { return CGSGetWindowList(cid, target, max, list, count); }
CGError SLSGetOnScreenWindowList(u32 cid, u32 target, i32 max, u32 *list, i32 *count) { return CGSGetOnScreenWindowList(cid, target, max, list, count); }
CGError SLSGetWindowAlpha(u32 cid, u32 wid, float *alpha) { return CGSGetWindowAlpha(cid, wid, alpha); }
CGError SLSSetWindowListAlpha(u32 cid, const u32 *wids, int n, float alpha, float d) { return CGSSetWindowListAlpha(cid, wids, n, alpha, d); }
CGError SLSSetWindowLevel(u32 cid, u32 wid, i32 level) { return CGSSetWindowLevel(cid, wid, level); }
CGError SLSOrderWindow(u32 cid, u32 wid, i32 mode, u32 rel) { return CGSOrderWindow(cid, wid, mode, rel); }
CGError SLSMoveWindow(u32 cid, u32 wid, const CGPoint *p) { return CGSMoveWindow(cid, wid, p); }
CGError SLSSetSymbolicHotKeyEnabled(i32 hk, u8 on) { return CGSSetSymbolicHotKeyEnabled(hk, on); }
u8 SLSIsSymbolicHotKeyEnabled(i32 hk) { return CGSIsSymbolicHotKeyEnabled(hk); }

/* tags de janela (CGSSetWindowTags / CGSClearWindowTags): 64 bits por janela, guardados no processo. O compositor não
 * lê as tags; o iterador do SkyLight devolve as que o app pôs somadas às que o mOS deduz (documento, na tela). */
typedef struct { u32 wid; u64 tags; } wtags_t;
#define WTAGS_MAX 128
static wtags_t g_wtags[WTAGS_MAX];
static int g_nwtags;
static wtags_t *wtags_of(u32 wid, bool make) {
    for (int i = 0; i < g_nwtags; i++) if (g_wtags[i].wid == wid) return &g_wtags[i];
    if (!make || g_nwtags == WTAGS_MAX) return 0;
    g_wtags[g_nwtags] = (wtags_t){wid, 0};
    return &g_wtags[g_nwtags++];
}
static u64 tags_word(const u32 *tags, int nbits) {
    u64 v = 0;
    if (!tags || nbits <= 0) return 0;
    v = tags[0];
    if (nbits > 32) v |= (u64)tags[1] << 32;
    if (nbits < 64) v &= ((u64)1 << nbits) - 1;
    return v;
}
static bool wid_exists(u32 wid) { gui_cgwindow_t w; return window_info(wid, &w); }
CGError CGSSetWindowTags(u32 cid, u32 wid, const u32 *tags, int nbits) {
    (void)cid;
    if (!tags || nbits <= 0 || !wid_exists(wid)) return kCGErrorIllegalArgument;
    wtags_t *t = wtags_of(wid, true);
    if (!t) return kCGErrorRangeCheck;
    t->tags |= tags_word(tags, nbits);
    return kCGErrorSuccess;
}
CGError CGSClearWindowTags(u32 cid, u32 wid, const u32 *tags, int nbits) {
    (void)cid;
    if (!tags || nbits <= 0 || !wid_exists(wid)) return kCGErrorIllegalArgument;
    wtags_t *t = wtags_of(wid, false);
    if (t) t->tags &= ~tags_word(tags, nbits);
    return kCGErrorSuccess;
}
CGError CGSGetWindowTags(u32 cid, u32 wid, u32 *tags, int nbits) {
    (void)cid;
    if (!tags || nbits <= 0 || !wid_exists(wid)) return kCGErrorIllegalArgument;
    wtags_t *t = wtags_of(wid, false);
    u64 v = t ? t->tags : 0;
    tags[0] = (u32)v;
    if (nbits > 32) tags[1] = (u32)(v >> 32);
    return kCGErrorSuccess;
}
CGError SLSSetWindowTags(u32 cid, u32 wid, const u32 *tags, int nbits) { return CGSSetWindowTags(cid, wid, tags, nbits); }
CGError SLSClearWindowTags(u32 cid, u32 wid, const u32 *tags, int nbits) { return CGSClearWindowTags(cid, wid, tags, nbits); }
/* forma de recorte da janela: o compositor desenha a janela inteira; só a janela que existe é aceita */
CGError CGSSetWindowClipShape(u32 cid, u32 wid, void *region) {
    (void)cid; (void)region;
    return wid_exists(wid) ? kCGErrorSuccess : kCGErrorIllegalArgument;
}

/* ---- SLSWindowQueryWindows / iterador (o AltTab e o yabai): uma foto da lista de janelas na hora da consulta */
#define kCGSTagDocument  ((u64)1 << 0)          /* janela de documento (o "normal" que os alternadores filtram) */
#define kCGSAttrVisible  ((u64)1 << 1)          /* atributo: está na tela */
#define QMAX 128
typedef struct {
    u32 wid, parent;
    i32 pid, level;
    u64 tags, attrs;
    float alpha;
    char title[96];
} qwin_t;
typedef struct {
    cx_class_t *isa;
    u32 kind;                  /* 1 = consulta, 2 = iterador */
    i32 n, cur;
    qwin_t w[QMAX];
} wquery_t;
cx_class_t SLSWindowQueryMOS_c __asm__("OBJC_CLASS_$_SLSWindowQueryMOS"),
    SLSWindowQueryMOS_m __asm__("OBJC_METACLASS_$_SLSWindowQueryMOS");
static int q_ready;
static wquery_t *q_new(u32 kind) {
    if (!q_ready) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&SLSWindowQueryMOS_c, &SLSWindowQueryMOS_m, "SLSWindowQueryMOS", ns, (u32)(sizeof(wquery_t) - sizeof(void *)));
        q_ready = 1;
    }
    wquery_t *q = (wquery_t *)cx_alloc_instance(&SLSWindowQueryMOS_c);
    if (!q) return 0;
    q->kind = kind;
    q->n = 0;
    q->cur = -1;
    return q;
}
static wquery_t *q_of(const void *p, u32 kind) {
    wquery_t *q = (wquery_t *)p;
    if (!p || !q_ready || !cx_is_subclass(object_getClass((id)p), &SLSWindowQueryMOS_c)) return 0;
    return q->kind == kind ? q : 0;
}
static void q_fill(qwin_t *o, const gui_cgwindow_t *w) {
    memset(o, 0, sizeof *o);
    o->wid = w->number;
    o->pid = w->pid;
    o->level = w->layer;
    o->alpha = 1.0f;
    if (w->pid == getpid()) {
        float a = 1.0f;
        if (CGSGetWindowAlpha(0, w->number, &a) == kCGErrorSuccess) o->alpha = a;
    }
    wtags_t *t = wtags_of(w->number, false);
    o->tags = (w->layer == 0 ? kCGSTagDocument : 0) | (t ? t->tags : 0);
    o->attrs = w->onscreen ? kCGSAttrVisible : 0;
    strncpy(o->title, w->name, sizeof o->title - 1);
}
/* windows: CFArray de CFNumber com os ids pedidos; NULL ou vazio pede todas, da frente para o fundo */
void *SLSWindowQueryWindows(u32 cid, id windows, u32 options) {
    (void)cid; (void)options;
    wquery_t *q = q_new(1);
    if (!q) return 0;
    long want = windows ? MSG0(long, windows, "count") : 0;
    gui_cgwindow_t w;
    if (want <= 0) {
        for (int i = 0; q->n < QMAX && cx_cg_window_at(i, &w); i++) q_fill(&q->w[q->n++], &w);
        return q;
    }
    for (long k = 0; k < want && q->n < QMAX; k++) {
        id num = MSG(id, windows, "objectAtIndex:", (u64)k);
        u32 wid = num ? (u32)MSG0(i64, num, "longLongValue") : 0;
        if (wid && window_info(wid, &w)) q_fill(&q->w[q->n++], &w);
    }
    return q;
}
void *SLSWindowQueryResultCopyWindows(void *query) {
    wquery_t *src = q_of(query, 1), *it = src ? q_new(2) : 0;
    if (!it) return 0;
    it->n = src->n;
    memcpy(it->w, src->w, sizeof(qwin_t) * (size_t)src->n);
    return it;
}
static qwin_t *it_cur(void *it) {
    wquery_t *q = q_of(it, 2);
    return q && q->cur >= 0 && q->cur < q->n ? &q->w[q->cur] : 0;
}
i32 SLSWindowIteratorGetCount(void *it) { wquery_t *q = q_of(it, 2); return q ? q->n : 0; }
bool SLSWindowIteratorAdvance(void *it) {
    wquery_t *q = q_of(it, 2);
    if (!q || q->cur >= q->n) return false;
    q->cur++;
    return q->cur < q->n;
}
u32 SLSWindowIteratorGetWindowID(void *it) { qwin_t *w = it_cur(it); return w ? w->wid : 0; }
u32 SLSWindowIteratorGetParentID(void *it) { qwin_t *w = it_cur(it); return w ? w->parent : 0; }   /* sem janelas filhas no compositor */
i32 SLSWindowIteratorGetPID(void *it) { qwin_t *w = it_cur(it); return w ? w->pid : 0; }
i32 SLSWindowIteratorGetLevel(void *it) { qwin_t *w = it_cur(it); return w ? w->level : 0; }
u64 SLSWindowIteratorGetTags(void *it) { qwin_t *w = it_cur(it); return w ? w->tags : 0; }
u64 SLSWindowIteratorGetAttributes(void *it) { qwin_t *w = it_cur(it); return w ? w->attrs : 0; }
float SLSWindowIteratorGetAlpha(void *it) { qwin_t *w = it_cur(it); return w ? w->alpha : 0.0f; }
/* máscara de tipos de Space onde a janela está: o bit do Space de usuário (kCGSSpaceUser = 0 -> bit 0) */
u32 SLSWindowIteratorGetSpaceTypeMask(void *it) { return it_cur(it) ? 1u : 0u; }
id SLSWindowIteratorCopyTitle(void *it) { qwin_t *w = it_cur(it); return w ? objc_retain(cx_str(w->title)) : 0; }
CGRect SLSWindowIteratorGetBounds(void *it) {
    qwin_t *w = it_cur(it);
    CGRect r = {{0, 0}, {0, 0}};
    if (w) CGSGetWindowBounds(0, w->wid, &r);
    return r;
}

/* ================================================================ telas */
CGError CGSGetDisplayList(u32 max, u32 *ids, u32 *count) { return CGGetActiveDisplayList(max, ids, count); }
/* serviço IOKit do framebuffer (o mesmo de CGDisplayIOServicePort) */
CGError CGSServiceForDisplayNumber(u32 d, u32 *service) {
    if (!service) return kCGErrorIllegalArgument;
    *service = CGDisplayIOServicePort(d);
    return *service ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
/* dicionário de informações da tela: o EDID ao vivo (displayservices.c), senão o mínimo de IODisplayCreateInfoDictionary */
id CGSCopyDisplayInfoDictionary(u32 d) {
    if (d != MAIN) return 0;
    id r = CoreDisplay_DisplayCreateInfoDictionary(d);
    return r ? r : IODisplayCreateInfoDictionary(CGDisplayIOServicePort(d), 0);
}
id SLSCopyDisplayInfoDictionary(u32 d) { return CGSCopyDisplayInfoDictionary(d); }
/* procurar telas novas: o kernel já sabe a tela que tem; nada a fazer */
CGError SLSDetectDisplays(void) { return kCGErrorSuccess; }
CGError CGSDetectDisplays(void) { return kCGErrorSuccess; }
/* desligar a única tela não é permitido; ligar a que já está ligada dá certo */
CGError CGSConfigureDisplayEnabled(void *config, u32 d, bool on) {
    if (!config || d != MAIN) return kCGErrorIllegalArgument;
    return on ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
/* rotação: só 0 graus (o compositor não gira a saída) */
CGError SLSSetDisplayRotation(u32 d, double degrees) {
    if (d != MAIN) return kCGErrorIllegalArgument;
    return degrees == 0 || degrees == 360 ? kCGErrorSuccess : kCGErrorRangeCheck;
}
/* underscan: 0 é o único valor que a saída do mOS faz */
CGError SLSDisplaySetUnderscan(u32 d, float v) {
    if (d != MAIN) return kCGErrorIllegalArgument;
    return v == 0.0f ? kCGErrorSuccess : kCGErrorRangeCheck;
}
/* presets de referência (telas XDR): a tela do mOS não tem nenhum */
i32 SLSDisplayGetPresetCount(u32 d) { (void)d; return 0; }
i32 SLSDisplayGetActivePresetIndex(u32 d) { (void)d; return -1; }
CGError SLSDisplaySetActivePresetIndex(u32 d, i32 idx) { (void)d; (void)idx; return kCGErrorIllegalArgument; }
/* estado da tela (ligada, dormindo, espelhada...): estrutura sem cabeçalho público; o mOS não escreve nela */
CGError CGSDisplayStatusQuery(u32 d, void *status) { (void)d; (void)status; return kCGErrorNotImplemented; }
/* zoom de acessibilidade: desligado (fator 1, origem 0, sem suavização) */
CGError CGSGetZoomParameters(u32 cid, CGPoint *origin, double *factor, bool *smooth) {
    (void)cid;
    if (origin) *origin = (CGPoint){0, 0};
    if (factor) *factor = 1.0;
    if (smooth) *smooth = false;
    return kCGErrorSuccess;
}
CGError SLSGetZoomParameters(u32 cid, CGPoint *origin, double *factor, bool *smooth) { return CGSGetZoomParameters(cid, origin, factor, smooth); }
/* desempenho do servidor (quadros por segundo e afins): o compositor não mede; tudo 0 */
CGError CGSGetPerformanceData(u32 cid, float *fps, float *a, float *b, float *c) {
    (void)cid;
    if (fps) *fps = 0; if (a) *a = 0; if (b) *b = 0; if (c) *c = 0;
    return kCGErrorSuccess;
}
/* tema do sistema (o mesmo bit do NSAppearance, DEV_THEME). Trocar o tema do sistema não é dado ao processo. */
bool SLSGetAppearanceThemeLegacy(void) {
    long v = (long)SYS4(GUI_DEVICE, DEV_THEME, 0, 0, 0);
    return v >= 0 && (v & 1);
}
void SLSSetAppearanceThemeLegacy(bool dark) { (void)dark; }
/* nível da janela da Central de Notificações na tela bloqueada: acima do protetor de tela (1000) no mOS */
const i32 kSLSSpaceAbsoluteLevelNotificationCenterAtScreenLock = 1001;

/* ================================================================ cursor */
CGError CGSWarpCursorPosition(u32 cid, double x, double y) {
    (void)cid;
    return CGWarpMouseCursorPosition((CGPoint){x, y}) == 0 ? kCGErrorSuccess : kCGErrorFailure;
}
/* escala do cursor (acessibilidade): guardada; o cursor do compositor continua do tamanho dele */
static float g_cursor_scale = 1.0f;
CGError CGSSetCursorScale(u32 cid, float s) {
    (void)cid;
    if (!(s >= 1.0f && s <= 4.0f)) return kCGErrorRangeCheck;     /* o macOS aceita de 1 a 4 */
    g_cursor_scale = s;
    return kCGErrorSuccess;
}
CGError CGSGetCursorScale(u32 cid, float *s) { (void)cid; if (s) *s = g_cursor_scale; return kCGErrorSuccess; }
/* cursores registrados por nome (com.apple.coregraphics.Arrow...): registro do processo, imagens retidas */
typedef struct {
    char name[64];
    id images;                 /* CFArray de CGImage, retido */
    CGSize size;
    CGPoint hot;
    u64 frames;
    double duration;
    u64 bytes;
} regcursor_t;
#define CURSORS_MAX 32
static regcursor_t g_cursors[CURSORS_MAX];
static int g_seed = 1;
size_t CGImageGetBytesPerRow(void *img);
size_t CGImageGetHeight(void *img);
static regcursor_t *cursor_named(const char *name) {
    for (int i = 0; i < CURSORS_MAX; i++) if (g_cursors[i].images && !strcmp(g_cursors[i].name, name)) return &g_cursors[i];
    return 0;
}
static void cursor_drop(regcursor_t *c) { if (c->images) objc_release(c->images); memset(c, 0, sizeof *c); }
CGError CGSRegisterCursorWithImages(u32 cid, const char *name, bool global, bool instantly, u64 frames, id images,
                                    CGSize size, CGPoint hot, i32 *seed, CGRect bounds, double duration, i64 repeat) {
    (void)cid; (void)global; (void)instantly; (void)bounds; (void)repeat;
    if (!name || !*name || strlen(name) >= 64 || !images) return kCGErrorIllegalArgument;
    long n = MSG0(long, images, "count");
    if (n <= 0 || frames == 0) return kCGErrorIllegalArgument;
    regcursor_t *c = cursor_named(name);
    if (c) cursor_drop(c);
    else for (int i = 0; i < CURSORS_MAX && !c; i++) if (!g_cursors[i].images) c = &g_cursors[i];
    if (!c) return kCGErrorRangeCheck;
    strncpy(c->name, name, sizeof c->name - 1);
    c->images = objc_retain(images);
    c->size = size;
    c->hot = hot;
    c->frames = frames;
    c->duration = duration;
    for (long i = 0; i < n; i++) {
        void *img = MSG(id, images, "objectAtIndex:", (u64)i);
        if (img) c->bytes += (u64)CGImageGetBytesPerRow(img) * CGImageGetHeight(img);
    }
    g_seed++;
    if (seed) *seed = g_seed;
    return kCGErrorSuccess;
}
CGError CGSCopyRegisteredCursorImages(u32 cid, const char *name, CGSize *size, CGPoint *hot, u64 *frames,
                                      double *duration, id *images) {
    (void)cid;
    regcursor_t *c = name ? cursor_named(name) : 0;
    if (!c) return kCGErrorIllegalArgument;
    if (size) *size = c->size;
    if (hot) *hot = c->hot;
    if (frames) *frames = c->frames;
    if (duration) *duration = c->duration;
    if (images) *images = objc_retain(c->images);
    return kCGErrorSuccess;
}
CGError CGSGetRegisteredCursorDataSize(u32 cid, const char *name, size_t *out) {
    (void)cid;
    regcursor_t *c = name ? cursor_named(name) : 0;
    if (!out) return kCGErrorIllegalArgument;
    *out = c ? (size_t)c->bytes : 0;
    return c ? kCGErrorSuccess : kCGErrorIllegalArgument;
}
/* removeAll: tira todos os registrados por esta conexão */
CGError CGSRemoveRegisteredCursor(u32 cid, const char *name, bool all) {
    (void)cid;
    if (all) { for (int i = 0; i < CURSORS_MAX; i++) if (g_cursors[i].images) cursor_drop(&g_cursors[i]); return kCGErrorSuccess; }
    regcursor_t *c = name ? cursor_named(name) : 0;
    if (!c) return kCGErrorIllegalArgument;
    cursor_drop(c);
    g_seed++;
    return kCGErrorSuccess;
}
int cx_cgs_registered_cursor_seed(void) { return g_seed; }

/* ================================================================ resposta tátil (Force Touch) */
/* o mOS não tem trackpad com atuador: não há o que acionar */
CGError CGSActuateDeviceWithPattern(u32 cid, u64 device, i32 pattern, i32 strength) {
    (void)cid; (void)device; (void)pattern; (void)strength;
    return kCGErrorCannotComplete;
}

/* ================================================================ BezelServices: sensor de luz ambiente */
/* sem sensor de luz: o cliente não existe (NULL), como num Mac sem ALS */
void *ALCALSCopyALSServiceClient(void) { return 0; }

/* ================================================================ fila de eventos do servidor */
/* o próximo evento da conexão: o mOS entrega os eventos na fila do processo (NSEvent/CGEventTap); aqui não há nenhum */
void *CGEventCreateNextEvent(u32 cid) { (void)cid; return 0; }
