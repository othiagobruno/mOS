/* Stubs do kernel para tools/glifos_host.c. Sem os headers do kernel de propósito: só o nome importa ao ligar. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { int x, y, w, h; } rect_t;
void *kmalloc(size_t n) { return malloc(n); }
void *kcalloc(size_t n, size_t s) { return calloc(n, s); }
void *krealloc(void *p, size_t n) { return realloc(p, n); }
void kfree(void *p) { free(p); }
void kprintf(const char *fmt, ...) { (void)fmt; }
float fsqrt(float x) { return sqrtf(x); }
float fabsf_(float x) { return fabsf(x); }
float fsin(float x) { return sinf(x); }
float fcos(float x) { return cosf(x); }
float fexp(float x) { return expf(x); }
float fpow(float b, float e) { return powf(b, e); }
float ffloor(float x) { return floorf(x); }
float fceil(float x) { return ceilf(x); }
void *g_boot;
volatile unsigned g_irqoff[64];
_Alignas(16) char g_aj[65536];          /* ajustes_t zerado: sem contraste aumentado etc. */
typedef void (*par_fn_t)(void *ctx, int begin, int end, int cpu);
void par_for(int n, int grain, par_fn_t fn, void *ctx) { (void)grain; if (n > 0) fn(ctx, 0, n, 0); }
typedef struct { int year, month, day, hour, minute, second, weekday; } datetime_t;
void rtc_now(datetime_t *d) { *d = (datetime_t){2026, 12, 13, 10, 9, 0, 0}; }
void *vfs_lookup(const char *p) { (void)p; return 0; }
int vfs_ensure(void *n) { (void)n; return 0; }
void *vfs_mkdir(const char *p) { (void)p; return 0; }
void *vfs_write_file(const char *p, const void *d, size_t n) { (void)p; (void)d; (void)n; return 0; }
void desktop_displays_changed(void) {}
void wm_displays_changed(void) {}
void gpu_displays_changed(void) {}
int gpu_present(void) { return 0; }
void gpu_vsync_wait(void) {}
void wm_damage(rect_t r) { (void)r; }
void *wm_focused(void) { return 0; }
rect_t wm_content_rect(void *w) { (void)w; rect_t r = {0, 0, 0, 0}; return r; }
void popup_open(void) {}
int popup_take_result(void) { return 0; }
void *compat_app_bundle(void *a) { (void)a; return 0; }
void *compat_app_custom_icon(void *a) { (void)a; return 0; }
int horizonte_motor_bundle(const char *b) { (void)b; return 0; }
void *macho_bundle_icon(const char *b, int sz) { (void)b; (void)sz; return 0; }
int tahoe_icon(void) { return 0; }
int par_cpus(void) { return 1; }
