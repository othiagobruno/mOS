/* Teste de host do SkyLight/CGS do libSystem (userland/libsystem/cg_skylight.c real) sobre um runtime mínimo:
 *   1. notificações: registrar de novo o mesmo par não duplica; Remove tira só o que casa; por conexão é separado;
 *   2. SLSWindowQueryWindows + iterador: todas as janelas na ordem do compositor, ou só as pedidas; Advance antes do
 *      primeiro elemento, tags (documento + as do app), atributo "na tela", nível, pid e título;
 *   3. tags por janela (Set/Clear/Get) e janela inexistente;
 *   4. cursores registrados: registrar, copiar, tamanho dos dados, trocar o mesmo nome, remover; escala de 1 a 4;
 *   5. tema do sistema pelo DEV_THEME (o int 0x80 é uma função do teste, MOS_LIBSYS_SYSCALL);
 *   6. um Space só, conexões novas com números distintos, rotação/underscan/presets da tela única.
 *
 *   cc -std=gnu11 -O1 -w -ffreestanding -fno-builtin -DMOS_LIBSYS_SYSCALL -Iuserland/libsystem/kshim -Iuserland/libsystem/fsinc -Ikernel/include \
 *       -Iuserland/libsystem -c userland/libsystem/cg_skylight.c -o /tmp/cg_skylight.o
 *   cc -std=gnu11 -O1 -Wall -Ikernel/include tools/cg_skylight_host.c /tmp/cg_skylight.o -o /tmp/cg_skylight_host && /tmp/cg_skylight_host
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int32_t i32;
typedef uint32_t u32;
typedef uint64_t u64;
#include "compat_gui.h"

typedef struct { double x, y; } CGPoint;
typedef struct { double width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;

/* ---------------------------------------------------------------- runtime mínimo */
typedef struct { size_t extra; } mcls_t;
static mcls_t nsobject;
void *cx_class_named(const char *n) { return !strcmp(n, "NSObject") ? &nsobject : 0; }
void *cx_define_class(void *cls, void *meta, const char *name, void *super, uint32_t extra) {
    (void)meta; (void)name; (void)super;
    ((mcls_t *)cls)->extra = extra;
    return cls;
}
void *cx_alloc_instance(void *cls) { void **o = calloc(1, sizeof(void *) + ((mcls_t *)cls)->extra); *o = cls; return o; }
void *object_getClass(void *o) { return o ? *(void **)o : 0; }
bool cx_is_subclass(void *a, void *b) { return a == b; }
static int live;
void *objc_retain(void *o) { if (o) live++; return o; }
void objc_release(void *o) { if (o) live--; }
const char *sel_registerName(const char *s) { return s; }
static mcls_t strcls, arrcls, numcls, imgcls;
typedef struct { void *isa; const char *s; } mstr_t;
typedef struct { void *isa; long n; void *v[16]; } marr_t;
typedef struct { void *isa; long long v; } mnum_t;
typedef struct { void *isa; size_t bpr, h; } mimg_t;
void *cx_str(const char *s) { mstr_t *o = calloc(1, sizeof *o); o->isa = &strcls; o->s = strdup(s); return o; }
const char kCFTypeArrayCallBacks[8];
void *CFArrayCreate(void *a, void *const *vals, long n, const void *cb) {
    (void)a; (void)cb;
    marr_t *o = calloc(1, sizeof *o);
    o->isa = &arrcls;
    o->n = n;
    for (long i = 0; i < n && i < 16; i++) o->v[i] = vals[i];
    return o;
}
static void *num(long long v) { mnum_t *o = calloc(1, sizeof *o); o->isa = &numcls; o->v = v; return o; }
/* sem variádico: o MSG do arm64 chama com o protótipo exato (id, SEL, um argumento) */
long objc_msgSend(void *self, const char *sel, long a) {
    if (!strcmp(sel, "count")) return ((marr_t *)self)->n;
    if (!strcmp(sel, "objectAtIndex:")) return (long)((marr_t *)self)->v[a];
    if (!strcmp(sel, "longLongValue")) return (long)((mnum_t *)self)->v;
    fprintf(stderr, "seletor inesperado %s\n", sel);
    abort();
}
size_t CGImageGetBytesPerRow(void *img) { return ((mimg_t *)img)->bpr; }
size_t CGImageGetHeight(void *img) { return ((mimg_t *)img)->h; }

/* ---------------------------------------------------------------- compositor falso: 3 janelas */
static gui_cgwindow_t wins[3] = {
    {.number = 11, .pid = 500, .layer = 0, .onscreen = 1, .x = 10, .y = 20, .w = 300, .h = 200, .name = "Documento"},
    {.number = 12, .pid = 777, .layer = 24, .onscreen = 1, .name = "Barra"},
    {.number = 13, .pid = 500, .layer = 0, .onscreen = 0, .name = "Escondida"},
};
int cx_cg_window_at(int i, gui_cgwindow_t *out) { if (i < 0 || i >= 3) return 0; *out = wins[i]; return 1; }
int getpid(void) { return 999; }
/* GUI_DEVICE / DEV_THEME: bit 0 = escuro, destaque azul nos bits 8.. */
static long last_dev = -1;
long cx_syscall(long n, long a, long b, long c, long d, long e) { (void)n; (void)b; (void)c; (void)d; (void)e; last_dev = a; return 1 | (0x007AFFL << 8); }

/* ---------------------------------------------------------------- o resto do CoreGraphics que o arquivo chama */
uint32_t CGSMainConnectionID(void) { return 1; }
int CGGetActiveDisplayList(uint32_t max, uint32_t *ids, uint32_t *count) { if (ids && max) ids[0] = 1; if (count) *count = 1; return 0; }
int32_t CGWarpMouseCursorPosition(CGPoint p) { (void)p; return 0; }
uint32_t CGDisplayIOServicePort(uint32_t d) { return d == 1 ? 0x4D4F5331u : 0; }
void *IODisplayCreateInfoDictionary(uint32_t fb, uint32_t o) { (void)fb; (void)o; return 0; }
void *CoreDisplay_DisplayCreateInfoDictionary(unsigned d) { (void)d; return 0; }
double CGEventSourceSecondsSinceLastEventType(int s, uint32_t t) { (void)s; (void)t; return 2.5; }
int CGSGetWindowAlpha(uint32_t c, uint32_t w, float *a) { (void)c; (void)w; *a = 1; return 1001; }
uint64_t CGSGetActiveSpace(uint32_t c) { (void)c; return 1; }
int32_t CGSSpaceGetType(uint32_t c, uint64_t s) { (void)c; (void)s; return 0; }
void *CGSCopyManagedDisplaySpaces(uint32_t c) { (void)c; return 0; }
void *CGSCopySpacesForWindows(uint32_t c, int32_t m, void *w) { (void)c; (void)m; (void)w; return 0; }
uint64_t CGSManagedDisplayGetCurrentSpace(uint32_t c, void *d) { (void)c; (void)d; return 1; }
void *CGSCopyActiveMenuBarDisplayIdentifier(uint32_t c) { (void)c; return 0; }
int CGSGetWindowBounds(uint32_t c, uint32_t w, CGRect *r) { (void)c; (void)w; *r = (CGRect){{10, 20}, {300, 200}}; return 0; }
int CGSGetWindowLevel(uint32_t c, uint32_t w, int32_t *l) { (void)c; (void)w; *l = 0; return 0; }
int CGSGetWindowOwner(uint32_t c, uint32_t w, uint32_t *o) { (void)w; *o = c; return 0; }
int CGSGetConnectionPSN(uint32_t c, void *p) { (void)c; (void)p; return 0; }
int CGSCopyWindowProperty(uint32_t c, uint32_t w, void *k, void **o) { (void)c; (void)w; (void)k; *o = 0; return 0; }
void *CGSHWCaptureWindowList(uint32_t c, uint32_t *w, int32_t n, uint32_t o) { (void)c; (void)w; (void)n; (void)o; return 0; }
int CGSGetWindowCount(uint32_t c, uint32_t t, int32_t *n) { (void)c; (void)t; *n = 3; return 0; }
int CGSGetOnScreenWindowCount(uint32_t c, uint32_t t, int32_t *n) { (void)c; (void)t; *n = 2; return 0; }
int CGSGetWindowList(uint32_t c, uint32_t t, int32_t m, uint32_t *l, int32_t *n) { (void)c; (void)t; (void)m; (void)l; *n = 0; return 0; }
int CGSGetOnScreenWindowList(uint32_t c, uint32_t t, int32_t m, uint32_t *l, int32_t *n) { (void)c; (void)t; (void)m; (void)l; *n = 0; return 0; }
int CGSSetSymbolicHotKeyEnabled(int32_t h, uint8_t on) { (void)h; (void)on; return 0; }
uint8_t CGSIsSymbolicHotKeyEnabled(int32_t h) { (void)h; return 1; }
int CGSSetWindowLevel(uint32_t c, uint32_t w, int32_t l) { (void)c; (void)w; (void)l; return 0; }
int CGSOrderWindow(uint32_t c, uint32_t w, int32_t m, uint32_t r) { (void)c; (void)w; (void)m; (void)r; return 0; }
int CGSMoveWindow(uint32_t c, uint32_t w, const CGPoint *p) { (void)c; (void)w; (void)p; return 0; }
int CGSSetWindowListAlpha(uint32_t c, const uint32_t *w, int n, float a, float d) { (void)c; (void)w; (void)n; (void)a; (void)d; return 0; }

/* ---------------------------------------------------------------- o que o teste chama */
typedef void (*notify_fn)(uint32_t, void *, uint32_t, void *);
int CGSRegisterNotifyProc(void *proc, uint32_t type, void *ud);
int CGSRemoveNotifyProc(void *proc, uint32_t type, void *ud);
int CGSRegisterConnectionNotifyProc(uint32_t cid, void *proc, uint32_t type, void *ud);
int SLSRemoveConnectionNotifyProc(uint32_t cid, void *proc, uint32_t type, void *ud);
int cx_cgs_notify_count(void);
int SLSRequestNotificationsForWindows(uint32_t cid, const uint32_t *w, int n);
int cx_cgs_watched_windows(uint32_t *out, int max);
void *SLSWindowQueryWindows(uint32_t cid, void *windows, uint32_t opts);
void *SLSWindowQueryResultCopyWindows(void *q);
int32_t SLSWindowIteratorGetCount(void *it);
bool SLSWindowIteratorAdvance(void *it);
uint32_t SLSWindowIteratorGetWindowID(void *it);
uint32_t SLSWindowIteratorGetParentID(void *it);
int32_t SLSWindowIteratorGetPID(void *it);
int32_t SLSWindowIteratorGetLevel(void *it);
uint64_t SLSWindowIteratorGetTags(void *it);
uint64_t SLSWindowIteratorGetAttributes(void *it);
float SLSWindowIteratorGetAlpha(void *it);
void *SLSWindowIteratorCopyTitle(void *it);
CGRect SLSWindowIteratorGetBounds(void *it);
int CGSSetWindowTags(uint32_t cid, uint32_t wid, const uint32_t *tags, int nbits);
int CGSClearWindowTags(uint32_t cid, uint32_t wid, const uint32_t *tags, int nbits);
int CGSGetWindowTags(uint32_t cid, uint32_t wid, uint32_t *tags, int nbits);
int CGSRegisterCursorWithImages(uint32_t cid, const char *name, bool global, bool instantly, uint64_t frames, void *images,
                                CGSize size, CGPoint hot, int32_t *seed, CGRect bounds, double duration, int64_t repeat);
int CGSCopyRegisteredCursorImages(uint32_t cid, const char *name, CGSize *size, CGPoint *hot, uint64_t *frames, double *dur, void **images);
int CGSGetRegisteredCursorDataSize(uint32_t cid, const char *name, size_t *out);
int CGSRemoveRegisteredCursor(uint32_t cid, const char *name, bool all);
int CGSSetCursorScale(uint32_t cid, float s);
int CGSGetCursorScale(uint32_t cid, float *s);
int CGSManagedDisplaySetCurrentSpace(uint32_t cid, void *display, uint64_t sid);
void *CGSSpaceCopyName(uint32_t cid, uint64_t sid);
bool CGSIsMenuBarVisibleOnSpace(uint32_t cid, uint64_t sid);
int CGSNewConnection(const void *attrs, uint32_t *cid);
int SLSSetDisplayRotation(uint32_t d, double deg);
int SLSDisplaySetUnderscan(uint32_t d, float v);
int32_t SLSDisplayGetPresetCount(uint32_t d);
int CGSGetWindowWorkspace(uint32_t cid, uint32_t wid, int32_t *ws);
int CGSServiceForDisplayNumber(uint32_t d, uint32_t *svc);
double CGSSecondsSinceLastInputEvent(uint32_t type);
int CGSGetZoomParameters(uint32_t cid, CGPoint *o, double *f, bool *smooth);
int CGSConfigureDisplayEnabled(void *cfg, uint32_t d, bool on);
bool SLSGetAppearanceThemeLegacy(void);

static int ok, total;
static void check(int c, const char *m) { total++; if (c) ok++; printf("%s %s\n", c ? "  ok  " : "  FALHA", m); }
static void cb(uint32_t t, void *d, uint32_t n, void *u) { (void)t; (void)d; (void)n; (void)u; }
static void cb2(uint32_t t, void *d, uint32_t n, void *u) { (void)t; (void)d; (void)n; (void)u; }

int main(void) {
    /* 1. notificações */
    int u;
    check(CGSRegisterNotifyProc((void *)cb, 1401, &u) == 0 && CGSRegisterNotifyProc((void *)cb, 1401, &u) == 0 &&
          cx_cgs_notify_count() == 1, "registrar o mesmo (proc, tipo, dado) duas vezes guarda um");
    check(CGSRegisterConnectionNotifyProc(7, (void *)cb, 1401, &u) == 0 && cx_cgs_notify_count() == 2,
          "o registro por conexão é separado do global");
    check(CGSRemoveNotifyProc((void *)cb2, 1401, &u) == 1001 && CGSRemoveNotifyProc((void *)cb, 1402, &u) == 1001,
          "Remove com proc ou tipo diferente: kCGErrorIllegalArgument");
    check(CGSRemoveNotifyProc((void *)cb, 1401, &u) == 0 && cx_cgs_notify_count() == 1 &&
          SLSRemoveConnectionNotifyProc(7, (void *)cb, 1401, &u) == 0 && cx_cgs_notify_count() == 0,
          "Remove global e SLSRemoveConnectionNotifyProc tiram o que casa");
    check(CGSRegisterNotifyProc(0, 1, 0) == 1001, "proc NULL é recusado");
    uint32_t wl[2] = {11, 13}, got[4] = {0};
    check(SLSRequestNotificationsForWindows(1, wl, 2) == 0 && cx_cgs_watched_windows(got, 4) == 2 && got[1] == 13,
          "SLSRequestNotificationsForWindows guarda a lista pedida");

    /* 2. consulta e iterador */
    void *q = SLSWindowQueryWindows(1, 0, 0), *it = SLSWindowQueryResultCopyWindows(q);
    check(SLSWindowIteratorGetCount(it) == 3 && SLSWindowIteratorGetWindowID(it) == 0, "consulta de todas: 3, antes do primeiro Advance não há atual");
    check(!SLSWindowIteratorAdvance(q), "Advance na consulta (não no iterador) é falso");
    check(SLSWindowIteratorAdvance(it) && SLSWindowIteratorGetWindowID(it) == 11 && SLSWindowIteratorGetPID(it) == 500 &&
          SLSWindowIteratorGetLevel(it) == 0 && SLSWindowIteratorGetParentID(it) == 0, "1ª: janela 11 do pid 500, nível 0, sem pai");
    check(SLSWindowIteratorGetTags(it) == 1 && SLSWindowIteratorGetAttributes(it) == 2 && SLSWindowIteratorGetAlpha(it) == 1.0f,
          "1ª: tag de documento, atributo na tela, alfa 1");
    mstr_t *t = SLSWindowIteratorCopyTitle(it);
    CGRect b = SLSWindowIteratorGetBounds(it);
    check(t && !strcmp(t->s, "Documento") && b.size.width == 300, "1ª: título e retângulo");
    check(SLSWindowIteratorAdvance(it) && SLSWindowIteratorGetWindowID(it) == 12 && SLSWindowIteratorGetTags(it) == 0 &&
          SLSWindowIteratorGetLevel(it) == 24, "2ª: barra de menus no nível 24, sem tag de documento");
    check(SLSWindowIteratorAdvance(it) && SLSWindowIteratorGetAttributes(it) == 0, "3ª: fora da tela, sem atributo visível");
    check(!SLSWindowIteratorAdvance(it) && !SLSWindowIteratorAdvance(it) && SLSWindowIteratorGetWindowID(it) == 0,
          "depois da última: Advance falso e nada atual");
    void *ids[2] = {num(13), num(99)};
    void *arr = CFArrayCreate(0, ids, 2, kCFTypeArrayCallBacks);
    it = SLSWindowQueryResultCopyWindows(SLSWindowQueryWindows(1, arr, 2));
    check(SLSWindowIteratorGetCount(it) == 1 && SLSWindowIteratorAdvance(it) && SLSWindowIteratorGetWindowID(it) == 13,
          "consulta de [13, 99]: só a 13 existe");

    /* 3. tags */
    uint32_t tg[2] = {0x80, 0x4000000};
    check(CGSSetWindowTags(1, 11, tg, 64) == 0, "CGSSetWindowTags na 11");
    uint32_t back[2] = {0};
    check(CGSGetWindowTags(1, 11, back, 64) == 0 && back[0] == 0x80 && back[1] == 0x4000000, "CGSGetWindowTags devolve as duas palavras");
    it = SLSWindowQueryResultCopyWindows(SLSWindowQueryWindows(1, 0, 0));
    SLSWindowIteratorAdvance(it);
    check(SLSWindowIteratorGetTags(it) == (1 | 0x80 | ((uint64_t)0x4000000 << 32)), "iterador: tag de documento somada às do app");
    uint32_t clr[1] = {0x80};
    check(CGSClearWindowTags(1, 11, clr, 32) == 0 && CGSGetWindowTags(1, 11, back, 64) == 0 && back[0] == 0 && back[1] == 0x4000000,
          "CGSClearWindowTags com 32 bits tira só a palavra baixa");
    check(CGSSetWindowTags(1, 42, tg, 64) == 1001, "janela que não existe: kCGErrorIllegalArgument");

    /* 4. cursores */
    mimg_t i1 = {&imgcls, 128, 32}, i2 = {&imgcls, 128, 32};
    void *imgs[2] = {&i1, &i2};
    void *ia = CFArrayCreate(0, imgs, 2, kCFTypeArrayCallBacks);
    int32_t seed = 0, seed2 = 0;
    CGRect zr = {{0, 0}, {0, 0}};
    check(CGSRegisterCursorWithImages(1, "com.mos.Teste", false, true, 2, ia, (CGSize){32, 32}, (CGPoint){4, 5}, &seed, zr, 0.1, 0) == 0 && seed > 0,
          "registrar cursor de 2 quadros devolve semente");
    CGSize sz;
    CGPoint hot;
    uint64_t fr = 0;
    double dur = 0;
    void *out = 0;
    check(CGSCopyRegisteredCursorImages(1, "com.mos.Teste", &sz, &hot, &fr, &dur, &out) == 0 && sz.width == 32 && hot.y == 5 &&
          fr == 2 && dur == 0.1 && out == ia, "CGSCopyRegisteredCursorImages devolve tamanho, ponto quente, quadros e imagens");
    size_t ds = 0;
    check(CGSGetRegisteredCursorDataSize(1, "com.mos.Teste", &ds) == 0 && ds == 2 * 128 * 32, "tamanho dos dados: soma das imagens");
    check(CGSRegisterCursorWithImages(1, "com.mos.Teste", false, true, 1, ia, (CGSize){16, 16}, (CGPoint){0, 0}, &seed2, zr, 0, 0) == 0 &&
          seed2 > seed && CGSCopyRegisteredCursorImages(1, "com.mos.Teste", &sz, 0, 0, 0, 0) == 0 && sz.width == 16,
          "registrar o mesmo nome troca o cursor e muda a semente");
    check(CGSRemoveRegisteredCursor(1, "com.mos.Teste", false) == 0 &&
          CGSCopyRegisteredCursorImages(1, "com.mos.Teste", &sz, 0, 0, 0, 0) == 1001, "remover e copiar de novo: não existe");
    float sc = 0;
    check(CGSSetCursorScale(1, 2.5f) == 0 && CGSGetCursorScale(1, &sc) == 0 && sc == 2.5f && CGSSetCursorScale(1, 0.5f) == 1007,
          "escala do cursor de 1 a 4");

    /* 5. Space, conexões, tela */
    mstr_t *nm = CGSSpaceCopyName(1, 1);
    check(CGSManagedDisplaySetCurrentSpace(1, 0, 1) == 0 && CGSManagedDisplaySetCurrentSpace(1, 0, 2) == 1001 && nm &&
          CGSIsMenuBarVisibleOnSpace(1, 1) && !CGSIsMenuBarVisibleOnSpace(1, 5), "um Space só (id 1), com nome e barra de menus");
    uint32_t c1 = 0, c2 = 0;
    check(CGSNewConnection(0, &c1) == 0 && CGSNewConnection(0, &c2) == 0 && c1 && c2 && c1 != c2, "CGSNewConnection dá números distintos");
    check(SLSSetDisplayRotation(1, 0) == 0 && SLSSetDisplayRotation(1, 90) == 1007 && SLSSetDisplayRotation(2, 0) == 1001,
          "rotação: só 0 graus na tela 1");
    check(SLSDisplaySetUnderscan(1, 0) == 0 && SLSDisplaySetUnderscan(1, 0.1f) == 1007 && SLSDisplayGetPresetCount(1) == 0,
          "underscan só 0, nenhum preset");
    int32_t ws = 0;
    uint32_t svc = 0;
    check(CGSGetWindowWorkspace(1, 13, &ws) == 0 && ws == 1 && CGSGetWindowWorkspace(1, 42, &ws) == 1001, "workspace 1 para janela que existe");
    check(CGSServiceForDisplayNumber(1, &svc) == 0 && svc == 0x4D4F5331u && CGSServiceForDisplayNumber(3, &svc) == 1001,
          "serviço do framebuffer da tela 1");
    CGPoint zo = {9, 9};
    double zf = 0;
    bool sm = true;
    check(CGSSecondsSinceLastInputEvent(0xFFFFFFFFu) == 2.5 && CGSGetZoomParameters(1, &zo, &zf, &sm) == 0 && zf == 1.0 && !sm && zo.x == 0,
          "segundos desde a última entrada e zoom desligado");
    int cfg;
    check(CGSConfigureDisplayEnabled(&cfg, 1, true) == 0 && CGSConfigureDisplayEnabled(&cfg, 1, false) == 1001,
          "desligar a única tela é recusado");

    check(SLSGetAppearanceThemeLegacy() && last_dev == DEV_THEME, "SLSGetAppearanceThemeLegacy lê o bit escuro do DEV_THEME");

    printf("cg_skylight_host: %d/%d ok\n", ok, total);
    return ok == total ? 0 : 1;
}
