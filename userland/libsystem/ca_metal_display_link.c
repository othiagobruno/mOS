/*
 * mOS libSystem — QuartzCore: CAMetalDisplayLink e CAMetalDisplayLinkUpdate.
 *
 * -initWithMetalLayer: guarda o CAMetalLayer. -addToRunLoop:forMode: agenda um NSTimer no run loop corrente (o mesmo
 * caminho do CADisplayLink do coreanimation.c): 60 Hz, ou a taxa preferredFrameRateRange.preferred quando ela é
 * maior que 0. Em cada tique, sem pausa e com delegate, o link pede -nextDrawable ao layer; com um drawable, monta
 * um CAMetalDisplayLinkUpdate (drawable, targetTimestamp = agora + intervalo, targetPresentationTimestamp = alvo +
 * (preferredFrameLatency − 1) intervalos) e chama -metalDisplayLink:needsUpdate: no delegate. Sem drawable livre o
 * quadro é pulado, como no macOS. -invalidate e -removeFromRunLoop:forMode: param o timer e soltam o layer.
 * delegate é fraco (não retido), como na API. Padrões: preferredFrameLatency 2, preferredFrameRateRange {0, 0, 0}
 * (CAFrameRateRangeDefault), paused NO.
 */
#include "metalint.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
double CACurrentMediaTime(void);

cx_class_t CAMetalDisplayLink_c __asm__("OBJC_CLASS_$_CAMetalDisplayLink");
cx_class_t CAMetalDisplayLink_m __asm__("OBJC_METACLASS_$_CAMetalDisplayLink");
cx_class_t CAMetalDisplayLinkUpdate_c __asm__("OBJC_CLASS_$_CAMetalDisplayLinkUpdate");
cx_class_t CAMetalDisplayLinkUpdate_m __asm__("OBJC_METACLASS_$_CAMetalDisplayLinkUpdate");

#define P_END {0, 0, 0, 0, 0}
static const pspec_t ps_mdl[] = {
    {"delegate", 'w'}, {"preferredFrameLatency", 'f', 0, 2.0}, {"paused", 'b'},
    {"_layer", 'o'}, {"_timer", 'o'}, {"_rrMin", 'f'}, {"_rrMax", 'f'}, {"_rrPref", 'f'}, {"_valid", 'b', 1}, P_END};
static const pspec_t ps_mdlu[] = {{"drawable", 'o'}, {"targetTimestamp", 'd'}, {"targetPresentationTimestamp", 'd'}, P_END};

typedef struct { float minimum, maximum, preferred; } ca_frame_rate_range_t;

/* propriedade 'f' do descritor genérico: o float nos 4 primeiros bytes do slot */
static void mdl_setf(id s, const char *k, float v) {
    double slot = 0;
    memcpy(&slot, &v, sizeof v);
    mtl_dsetv(s, k, &slot, 1);
}

static double mdl_interval(id s) {
    float pref = mtl_dgetf(s, "_rrPref");
    return pref > 0 ? 1.0 / (double)pref : 1.0 / 60;
}

static id mdl_init_layer(id self, SEL c, id layer) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    mtl_dseto(self, "_layer", layer);
    return self;
}

static void mdl_fire(id s, SEL c, id timer) {
    (void)c; (void)timer;
    if (mtl_dget(s, "paused") || !mtl_dget(s, "_valid")) return;
    id dlg = (id)mtl_dget(s, "delegate");
    id layer = (id)mtl_dget(s, "_layer");
    if (!dlg || !layer) return;
    void *pool = objc_autoreleasePoolPush();
    id drawable = MSG0(id, layer, "nextDrawable");
    if (drawable) {
        double iv = mdl_interval(s), now = CACurrentMediaTime();
        float lat = mtl_dgetf(s, "preferredFrameLatency");
        double target = now + iv;
        double present = target + (lat > 1 ? (double)(lat - 1) * iv : 0);
        id up = MSG0(id, MSG0(id, (id)&CAMetalDisplayLinkUpdate_c, "alloc"), "init");
        if (up) {
            mtl_dseto(up, "drawable", drawable);
            mtl_dsetv(up, "targetTimestamp", &target, 1);
            mtl_dsetv(up, "targetPresentationTimestamp", &present, 1);
            MSG(void, dlg, "metalDisplayLink:needsUpdate:", s, up);
            objc_release(up);
        }
    }
    objc_autoreleasePoolPop(pool);
}

static void mdl_stop_timer(id s) {
    id t = (id)mtl_dget(s, "_timer");
    if (t) {
        MSG0(void, t, "invalidate");
        mtl_dseto(s, "_timer", 0);
    }
}

static void mdl_add(id s, SEL c, id rl, id mode) {
    (void)c; (void)rl; (void)mode;
    if (!mtl_dget(s, "_valid") || mtl_dget(s, "_timer")) return;
    /* o timer retém o link (como o run loop no macOS) até o -invalidate */
    id t = MSG(id, (id)cx_class_named("NSTimer"), "scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:",
               mdl_interval(s), s, sel_registerName("_mosMetalFire:"), (id)0, (BOOL)YES);
    if (t) mtl_dseto(s, "_timer", t);
}
static void mdl_invalidate(id s, SEL c) {
    (void)c;
    u64 z = 0;
    mtl_dsetv(s, "_valid", (double *)&z, 1);
    mdl_stop_timer(s);
    mtl_dseto(s, "_layer", 0);
}
static void mdl_remove(id s, SEL c, id rl, id mode) { (void)rl; (void)mode; mdl_invalidate(s, c); }

static ca_frame_rate_range_t mdl_range(id s, SEL c) {
    (void)c;
    ca_frame_rate_range_t r = {mtl_dgetf(s, "_rrMin"), mtl_dgetf(s, "_rrMax"), mtl_dgetf(s, "_rrPref")};
    return r;
}
static void mdl_set_range(id s, SEL c, ca_frame_rate_range_t r) {
    (void)c;
    mdl_setf(s, "_rrMin", r.minimum);
    mdl_setf(s, "_rrMax", r.maximum);
    mdl_setf(s, "_rrPref", r.preferred);
    /* taxa nova com o link rodando: o timer volta com o intervalo novo */
    if (mtl_dget(s, "_timer")) {
        mdl_stop_timer(s);
        mdl_add(s, 0, 0, 0);
    }
}

void ca_metal_display_link_register(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    mtl_def_desc(&CAMetalDisplayLinkUpdate_c, &CAMetalDisplayLinkUpdate_m, "CAMetalDisplayLinkUpdate", ps_mdlu, ob, 0);
    mtl_def_desc(&CAMetalDisplayLink_c, &CAMetalDisplayLink_m, "CAMetalDisplayLink", ps_mdl, ob, 0);
    cx_add_method(&CAMetalDisplayLink_c, "initWithMetalLayer:", (void *)mdl_init_layer);
    cx_add_method(&CAMetalDisplayLink_c, "addToRunLoop:forMode:", (void *)mdl_add);
    cx_add_method(&CAMetalDisplayLink_c, "removeFromRunLoop:forMode:", (void *)mdl_remove);
    cx_add_method(&CAMetalDisplayLink_c, "invalidate", (void *)mdl_invalidate);
    cx_add_method(&CAMetalDisplayLink_c, "preferredFrameRateRange", (void *)mdl_range);
    cx_add_method(&CAMetalDisplayLink_c, "setPreferredFrameRateRange:", (void *)mdl_set_range);
    cx_add_method(&CAMetalDisplayLink_c, "_mosMetalFire:", (void *)mdl_fire);
}
