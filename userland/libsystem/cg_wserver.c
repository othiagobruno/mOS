/*
 * mOS libSystem — CoreGraphics: o resto da interface com o window server. As APIs de tela antigas (modo como
 * CFDictionary, pré-10.6), os eventos sintéticos antigos (CGPostKeyboardEvent, CGPostScrollWheelEvent), o callback de
 * erro, a máscara de OpenGL e as operações CGS* privadas sobre janelas que têm sentido claro no mOS.
 *
 * Tela: o mOS tem uma tela (CGMainDisplayID) e um modo (o do compositor: BGRA 8 bits, 60 Hz; cg_corpus.c). Os
 * dicionários de modo descrevem esse modo; trocar de modo só aceita o próprio modo atual.
 *
 * Janelas CGS: o window server do mOS não deixa um processo mexer na janela de outro. O identificador que o app passa
 * é o -windowNumber do NSWindow dele (ou o número do compositor, o de CGWindowListCopyWindowInfo); a operação vira a
 * mensagem correspondente do NSWindow (alphaValue, level, orderWindow:relativeTo:, setFrameTopLeftPoint:...).
 * Janela que não é deste processo: kCGErrorIllegalArgument, como o macOS responde a um wid inválido.
 */
#include <stdbool.h>
#include <stdarg.h>
#include "foundation.h"

typedef double CGFloat;
typedef struct { CGFloat x, y; } CGPoint;
typedef struct { CGFloat width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef i32 CGError;
enum {
    kCGErrorSuccess = 0, kCGErrorFailure = 1000, kCGErrorIllegalArgument = 1001, kCGErrorInvalidConnection = 1002,
    kCGErrorCannotComplete = 1004, kCGErrorNotImplemented = 1006, kCGErrorRangeCheck = 1007,
};

void *malloc(size_t n);
void free(void *p);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
long write(int fd, const void *b, size_t n);
size_t strlen(const char *s);
id objc_retain(id);
void objc_release(id);
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
extern const char kCFTypeArrayCallBacks[];
id CFDictionaryCreate(void *alloc, const id *keys, const id *vals, long n, const void *kcb, const void *vcb);
id CFArrayCreate(void *alloc, const id *vals, long n, const void *cb);
id CFDictionaryGetValue(id d, const void *k);
u8 CFNumberGetValue(id n, long type, void *out);

u32 CGMainDisplayID(void);
size_t CGDisplayPixelsWide(u32 d);
size_t CGDisplayPixelsHigh(u32 d);
void *CGDisplayCopyDisplayMode(u32 d);
void CGDisplayModeRelease(void *m);
double CGDisplayModeGetRefreshRate(void *m);
u32 CGDisplayModeGetIOFlags(void *m);
i32 CGDisplayModeGetIODisplayModeID(void *m);
void *CGEventCreateKeyboardEvent(void *src, u16 key, u8 down);
void *CGEventCreateScrollWheelEvent(void *src, i32 units, u32 count, ...);
void CGEventKeyboardSetUnicodeString(void *e, u64 n, const u16 *s);
void CGEventPost(u32 tap, void *e);
int cx_appkit_window_number(id w);

#define MAIN 1u
enum { kCFNumberSInt32Type = 3, kCFNumberSInt64Type = 4, kCFNumberDoubleType = 13 };

/* ================================================================ modos como dicionário (CGDirectDisplay.h antigo) */
static id num_d(double v) { return cx_num_d(v); }
static id num_i(i64 v) { return cx_num_i(v); }
/* chaves: os textos dos #define kCGDisplay* do CGDirectDisplay.h (CFSTR) */
static id mode_dict(void) {
    void *m = CGDisplayCopyDisplayMode(MAIN);
    size_t w = CGDisplayPixelsWide(MAIN), h = CGDisplayPixelsHigh(MAIN);
    id keys[11] = {cx_str("Width"), cx_str("Height"), cx_str("Mode"), cx_str("BitsPerPixel"), cx_str("BitsPerSample"),
                   cx_str("SamplesPerPixel"), cx_str("RefreshRate"), cx_str("UsableForDesktopGUI"), cx_str("IOFlags"),
                   cx_str("kCGDisplayBytesPerRow"), cx_str("IODisplayModeID")};
    id vals[11] = {num_i((i64)w), num_i((i64)h), num_i(m ? CGDisplayModeGetIODisplayModeID(m) : 1), num_i(32), num_i(8),
                   num_i(3), num_d(m ? CGDisplayModeGetRefreshRate(m) : 60), MSG(id, (id)cx_class_named("NSNumber"), "numberWithBool:", (BOOL)1),
                   num_i(m ? CGDisplayModeGetIOFlags(m) : 0), num_i((i64)w * 4), num_i(m ? CGDisplayModeGetIODisplayModeID(m) : 1)};
    if (m) CGDisplayModeRelease(m);
    return CFDictionaryCreate(0, keys, vals, 11, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
}
/* "Get" do macOS antigo: o dicionário pertence ao CoreGraphics; aqui fica um por processo e é refeito se a tela mudou */
static id g_mode;
static size_t g_mode_w, g_mode_h;
static id current_mode(void) {
    size_t w = CGDisplayPixelsWide(MAIN), h = CGDisplayPixelsHigh(MAIN);
    if (!g_mode || g_mode_w != w || g_mode_h != h) {
        if (g_mode) objc_release(g_mode);
        g_mode = mode_dict();
        g_mode_w = w; g_mode_h = h;
    }
    return g_mode;
}
static id g_modes;
id CGDisplayCurrentMode(u32 d) { return d == MAIN ? current_mode() : 0; }
id CGDisplayAvailableModes(u32 d) {
    if (d != MAIN) return 0;
    id m = current_mode();
    if (g_modes) objc_release(g_modes);
    g_modes = CFArrayCreate(0, &m, 1, kCFTypeArrayCallBacks);
    return g_modes;
}
static i64 dict_int(id d, const char *k) {
    i64 v = 0;
    id n = d ? CFDictionaryGetValue(d, cx_str(k)) : 0;
    if (n) CFNumberGetValue(n, kCFNumberSInt64Type, &v);
    return v;
}
/* o único modo é o melhor; exactMatch diz se ele bate com o pedido */
id CGDisplayBestModeForParametersAndRefreshRate(u32 d, size_t bpp, size_t w, size_t h, double hz, int *exact) {
    if (d != MAIN) { if (exact) *exact = 0; return 0; }
    id m = current_mode();
    if (exact)
        *exact = (bpp == 32 || bpp == 24) && w == (size_t)dict_int(m, "Width") && h == (size_t)dict_int(m, "Height") &&
                 (hz == 0 || (hz > 59.5 && hz < 60.5));
    return m;
}
id CGDisplayBestModeForParameters(u32 d, size_t bpp, size_t w, size_t h, int *exact) {
    return CGDisplayBestModeForParametersAndRefreshRate(d, bpp, w, h, 0, exact);
}
static bool is_current(id mode) {
    return mode && dict_int(mode, "Width") == (i64)CGDisplayPixelsWide(MAIN) && dict_int(mode, "Height") == (i64)CGDisplayPixelsHigh(MAIN);
}
CGError CGDisplaySwitchToMode(u32 d, id mode) {
    if (d != MAIN || !mode) return kCGErrorIllegalArgument;
    return is_current(mode) ? kCGErrorSuccess : kCGErrorIllegalArgument;   /* o mOS tem um modo só */
}
CGError CGConfigureDisplayMode(void *config, u32 d, id mode) {
    if (!config) return kCGErrorIllegalArgument;
    return CGDisplaySwitchToMode(d, mode);
}
/* o compositor não escurece a tela (CGDisplayFade em appkit_carbon.c também dá certo sem efeito visual) */
CGError CGConfigureDisplayFadeEffect(void *config, float out, float in, float r, float g, float b) {
    (void)r; (void)g; (void)b;
    if (!config || out < 0 || in < 0) return kCGErrorIllegalArgument;
    return kCGErrorSuccess;
}
int CGDisplayFadeOperationInProgress(void) { return 0; }      /* nenhum fade roda: o de cima não tem duração real */
/* sem saída estéreo: ligar é kCGErrorRangeCheck, como no CGConfigureDisplayStereoOperation (cg_corpus.c) */
CGError CGDisplaySetStereoOperation(u32 d, int stereo, int blueline, u32 option) {
    (void)blueline; (void)option;
    if (d != MAIN) return kCGErrorIllegalArgument;
    return stereo ? kCGErrorRangeCheck : kCGErrorSuccess;
}
/* a tela principal é o bit 0 da máscara (CGOpenGLDisplayMaskToDisplayID em cg_corpus.c) */
CGError CGGetDisplaysWithOpenGLDisplayMask(u32 mask, u32 max, u32 *displays, u32 *count) {
    u32 n = (mask & 1) ? 1 : 0;
    if (displays && max && n) displays[0] = MAIN;
    if (count) *count = displays ? (n < max ? n : max) : n;
    return kCGErrorSuccess;
}

/* ================================================================ notificação de áreas da tela redesenhadas
 * O compositor do mOS não publica para os processos a lista de retângulos que mudou. O registro guarda o callback
 * (para o Unregister casar), mas ele nunca é chamado; esperar pelas áreas é kCGErrorCannotComplete. */
typedef struct { void *cb, *info; int move; } refresh_cb_t;
static refresh_cb_t g_cbs[16];
static int g_ncbs;
static CGError cb_add(void *cb, void *info, int move) {
    if (!cb) return kCGErrorIllegalArgument;
    if (g_ncbs == 16) return kCGErrorRangeCheck;
    g_cbs[g_ncbs].cb = cb; g_cbs[g_ncbs].info = info; g_cbs[g_ncbs].move = move;
    g_ncbs++;
    return kCGErrorSuccess;
}
static void cb_del(void *cb, void *info, int move) {
    for (int i = 0; i < g_ncbs; i++)
        if (g_cbs[i].cb == cb && g_cbs[i].info == info && g_cbs[i].move == move) { g_cbs[i] = g_cbs[--g_ncbs]; return; }
}
CGError CGRegisterScreenRefreshCallback(void *cb, void *info) { return cb_add(cb, info, 0); }
void CGUnregisterScreenRefreshCallback(void *cb, void *info) { cb_del(cb, info, 0); }
CGError CGScreenRegisterMoveCallback(void *cb, void *info) { return cb_add(cb, info, 1); }
void CGScreenUnregisterMoveCallback(void *cb, void *info) { cb_del(cb, info, 1); }
CGError CGWaitForScreenRefreshRects(CGRect **rects, u32 *count) {
    if (rects) *rects = 0;
    if (count) *count = 0;
    return kCGErrorCannotComplete;
}
CGError CGWaitForScreenUpdateRects(u32 ops, u32 *cur, CGRect **rects, size_t *count, void *delta) {
    (void)ops; (void)delta;
    if (cur) *cur = 0;
    if (rects) *rects = 0;
    if (count) *count = 0;
    return kCGErrorCannotComplete;
}
void CGReleaseScreenRefreshRects(CGRect *rects) { free(rects); }

/* ================================================================ eventos antigos (CGRemoteOperation.h) */
/* tecla: o código virtual vai no evento e o caractere vira o texto Unicode dele; postado na fila global */
CGError CGPostKeyboardEvent(u16 ch, u16 vkey, int down) {
    void *e = CGEventCreateKeyboardEvent(0, vkey, down ? 1 : 0);
    if (!e) return kCGErrorFailure;
    if (ch) CGEventKeyboardSetUnicodeString(e, 1, &ch);
    CGEventPost(0, e);                                   /* kCGHIDEventTap */
    objc_release((id)e);
    return kCGErrorSuccess;
}
/* rolagem em linhas (kCGScrollEventUnitLine), de 1 a 3 eixos */
CGError CGPostScrollWheelEvent(u32 count, i32 w1, ...) {
    if (count < 1 || count > 3) return kCGErrorRangeCheck;
    i32 w2 = 0, w3 = 0;
    va_list ap;
    va_start(ap, w1);
    if (count >= 2) w2 = va_arg(ap, i32);
    if (count >= 3) w3 = va_arg(ap, i32);
    va_end(ap);
    void *e = CGEventCreateScrollWheelEvent(0, 1, count, w1, w2, w3);
    if (!e) return kCGErrorFailure;
    CGEventPost(0, e);
    objc_release((id)e);
    return kCGErrorSuccess;
}
/* desligar teclado e mouse locais é do window server; o mOS não deixa um processo fazer isso */
CGError CGInhibitLocalEvents(int inhibit) { (void)inhibit; return kCGErrorCannotComplete; }

/* ================================================================ erros (CGError.h) */
static void (*g_errcb)(void);
void CGErrorSetCallback(void (*cb)(void)) { g_errcb = cb; }
/* mensagem de erro do CoreGraphics: vai para o stderr e dispara o callback do app, como no macOS */
void CGPostErrorWithArguments(const char *fmt, va_list ap) {
    char buf[512];
    int n = vsnprintf(buf, sizeof buf, fmt ? fmt : "", ap);
    if (n < 0) n = 0;
    if ((size_t)n >= sizeof buf) n = (int)sizeof buf - 1;
    buf[n] = '\n';
    write(2, buf, (size_t)n + 1);
    if (g_errcb) g_errcb();
}
void CGPostError(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    CGPostErrorWithArguments(fmt, ap);
    va_end(ap);
}

/* ================================================================ CGS: janelas do próprio processo */
static id own_window(u32 wid) {
    id app = MSG0(id, (id)cx_class_named("NSApplication"), "sharedApplication");
    if (!app || !wid) return 0;
    id w = MSG(id, app, "windowWithWindowNumber:", (i64)wid);
    if (w) return w;
    nsarr_t *a = (nsarr_t *)MSG0(id, app, "windows");       /* número do compositor */
    for (u64 i = 0; a && i < a->n; i++) if ((u32)cx_appkit_window_number(a->items[i]) == wid) return a->items[i];
    return 0;
}
CGError CGSGetWindowAlpha(u32 cid, u32 wid, float *alpha) {
    (void)cid;
    id w = own_window(wid);
    if (!alpha) return kCGErrorIllegalArgument;
    if (!w) { *alpha = 0; return kCGErrorIllegalArgument; }
    *alpha = (float)MSG0(double, w, "alphaValue");
    return kCGErrorSuccess;
}
CGError CGSSetWindowListAlpha(u32 cid, const u32 *wids, int n, float alpha, float duration) {
    (void)cid; (void)duration;                               /* sem animação: o alfa vale na hora */
    if (n < 0 || (n && !wids)) return kCGErrorIllegalArgument;
    CGError r = kCGErrorSuccess;
    for (int i = 0; i < n; i++) {
        id w = own_window(wids[i]);
        if (w) MSG(void, w, "setAlphaValue:", (double)alpha); else r = kCGErrorIllegalArgument;
    }
    return r;
}
CGError CGSSetWindowLevel(u32 cid, u32 wid, i32 level) {
    (void)cid;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    MSG(void, w, "setLevel:", (i64)level);
    return kCGErrorSuccess;
}
/* modo: 1 acima, -1 abaixo, 0 fora (os mesmos valores do NSWindowOrderingMode) */
CGError CGSOrderWindow(u32 cid, u32 wid, i32 mode, u32 rel) {
    (void)cid;
    id w = own_window(wid);
    if (!w || mode < -1 || mode > 1) return kCGErrorIllegalArgument;
    id r = rel ? own_window(rel) : 0;
    MSG(void, w, "orderWindow:relativeTo:", (i64)mode, r ? MSG0(i64, r, "windowNumber") : (i64)0);
    return kCGErrorSuccess;
}
CGError CGSOrderWindowList(u32 cid, const u32 *wids, const i32 *modes, const u32 *rels, int n) {
    if (n < 0 || (n && (!wids || !modes))) return kCGErrorIllegalArgument;
    CGError r = kCGErrorSuccess;
    for (int i = 0; i < n; i++) {
        CGError e = CGSOrderWindow(cid, wids[i], modes[i], rels ? rels[i] : 0);
        if (e) r = e;
    }
    return r;
}
/* origem no canto superior esquerdo, coordenadas globais com y para baixo; o NSWindow quer y para cima */
CGError CGSMoveWindow(u32 cid, u32 wid, const CGPoint *p) {
    (void)cid;
    id w = own_window(wid);
    if (!w || !p) return kCGErrorIllegalArgument;
    CGPoint top = {p->x, (double)CGDisplayPixelsHigh(MAIN) - p->y};
    MSG(void, w, "setFrameTopLeftPoint:", top);
    return kCGErrorSuccess;
}
CGError CGSSetWindowOpacity(u32 cid, u32 wid, bool opaque) {
    (void)cid;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    MSG(void, w, "setOpaque:", (BOOL)(opaque ? 1 : 0));
    return kCGErrorSuccess;
}
CGError CGSGetWindowOpacity(u32 cid, u32 wid, bool *opaque) {
    (void)cid;
    id w = own_window(wid);
    if (!opaque) return kCGErrorIllegalArgument;
    if (!w) { *opaque = false; return kCGErrorIllegalArgument; }
    *opaque = MSG0(BOOL, w, "isOpaque") != 0;
    return kCGErrorSuccess;
}
CGError CGSWindowIsOrderedIn(u32 cid, u32 wid, bool *in) {
    (void)cid;
    id w = own_window(wid);
    if (!in) return kCGErrorIllegalArgument;
    if (!w) { *in = false; return kCGErrorIllegalArgument; }
    *in = MSG0(BOOL, w, "isVisible") != 0;
    return kCGErrorSuccess;
}
CGError CGSSetWindowTitle(u32 cid, u32 wid, id title) {
    (void)cid;
    id w = own_window(wid);
    if (!w) return kCGErrorIllegalArgument;
    MSG(void, w, "setTitle:", title ? title : cx_str(""));
    return kCGErrorSuccess;
}

/* ================================================================ porta do window server (CGEventSource.h, CGSession.h)
 * O window server do mOS é o compositor do kernel e vive enquanto o processo vive: a porta é um CFMachPort do
 * processo, criado uma vez, que nunca é invalidado (o callback de invalidação que o app instalar não dispara, que é
 * o que o macOS faz enquanto o servidor não morre). */
void *CFMachPortCreate(void *alloc, void *callout, const void *ctx, u8 *should_free);
static void *g_wsport;
void *CGWindowServerCreateServerPort(void) {
    if (!g_wsport) g_wsport = CFMachPortCreate(0, 0, 0, 0);
    return g_wsport ? (void *)objc_retain((id)g_wsport) : 0;
}
void *CGWindowServerCFMachPort(void) { return CGWindowServerCreateServerPort(); }
