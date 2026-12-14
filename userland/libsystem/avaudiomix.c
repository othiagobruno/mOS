/*
 * mOS libSystem — AVAudioMix, AVMutableAudioMix, AVAudioMixInputParameters e AVMutableAudioMixInputParameters
 * (AVFoundation). As rampas de volume ficam no avaudiomix_core.c; a leitura (AVAssetReaderAudioMixOutput, avfaudio.c)
 * pede o ganho por cx_avmix_gains.
 *
 * Comportamento medido no AVFoundation do macOS 27.2 (14 dez. 2026):
 *  - AVAudioMix novo tem inputParameters vazio; o setter do mutável guarda uma cópia do array. copy de um mutável dá um
 *    AVAudioMix com o mesmo array (os mesmos objetos); copy de um imutável é ele mesmo; mutableCopy dá um mutável.
 *  - Os parâmetros: trackID 0, audioTimePitchAlgorithm nil e audioTapProcessor NULL ao nascer;
 *    audioMixInputParametersWithTrack: lê o trackID da faixa (nil dá 0). copy dá um AVAudioMixInputParameters com as
 *    rampas copiadas (mudar o original depois não muda a cópia); isEqual: compara o conteúdo.
 *  - setVolume:atTime: com tempo não numérico, a rampa com início ou duração não numéricos e as rampas que se cruzam
 *    lançam NSInvalidArgumentException (mensagens do macOS).
 *  - O AVAssetReaderAudioMixOutput guarda, no setAudioMix:, um AVAudioMix com cópias dos parâmetros: mudar a mistura
 *    depois não muda a leitura. Vale o primeiro parâmetro com o trackID da faixa; sem ele, ganho 1.
 */
#include "foundation.h"
#include "avaudiomix_core.h"

void *calloc(size_t n, size_t m);
void free(void *p);
void objc_msgSendSuper(void);
id objc_retain(id o);
id objc_autorelease(id o);
void objc_release(id o);
id cx_str(const char *s);

typedef struct { cx_class_t *isa; id params; } avmix_t;
typedef struct { cx_class_t *isa; i32 tid; id algo; id tap; amx_list_t ramps; } avmixp_t;
#define MIX(o) ((avmix_t *)(o))
#define PAR(o) ((avmixp_t *)(o))

cx_class_t AVAudioMix_c __asm__("OBJC_CLASS_$_AVAudioMix"), AVAudioMix_m __asm__("OBJC_METACLASS_$_AVAudioMix");
cx_class_t AVMutableAudioMix_c __asm__("OBJC_CLASS_$_AVMutableAudioMix"), AVMutableAudioMix_m __asm__("OBJC_METACLASS_$_AVMutableAudioMix");
cx_class_t AVAudioMixInputParameters_c __asm__("OBJC_CLASS_$_AVAudioMixInputParameters"),
    AVAudioMixInputParameters_m __asm__("OBJC_METACLASS_$_AVAudioMixInputParameters");
cx_class_t AVMutableAudioMixInputParameters_c __asm__("OBJC_CLASS_$_AVMutableAudioMixInputParameters"),
    AVMutableAudioMixInputParameters_m __asm__("OBJC_METACLASS_$_AVMutableAudioMixInputParameters");

static id cls(const char *n) { return (id)cx_class_named(n); }
static void setobj(id *slot, id v) { if (*slot == v) return; if (v) objc_retain(v); if (*slot) objc_release(*slot); *slot = v; }
static int kind_of(id o, cx_class_t *k) {
    for (cx_class_t *c = o ? object_getClass(o) : 0; c; c = c->super) if (c == k) return 1;
    return 0;
}
static void raise_arg(const char *why) {
    id e = MSG(id, cls("NSException"), "exceptionWithName:reason:userInfo:", cx_str("NSInvalidArgumentException"), cx_str(why), (id)0);
    MSG0(void, e, "raise");
}
static void super_dealloc(id s) {
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("dealloc"));
}

/* ---- AVAudioMix */
static id empty_array(void) { return MSG0(id, cls("NSArray"), "array"); }
static id mix_init(id s, SEL c) { (void)c; MIX(s)->params = objc_retain(empty_array()); return s; }
static id mix_new(cx_class_t *k, id params) {
    id m = cx_alloc_instance(k);
    MIX(m)->params = objc_retain(params ? params : empty_array());
    return m;
}
static id mix_with(id k, SEL c) { (void)c; return objc_autorelease(mix_new((cx_class_t *)k, 0)); }
static id mix_params(id s, SEL c) { (void)c; return MIX(s)->params ? MIX(s)->params : empty_array(); }
static void mix_set_params(id s, SEL c, id arr) {
    (void)c;
    id cp = arr ? MSG0(id, arr, "copy") : objc_retain(empty_array());
    if (MIX(s)->params) objc_release(MIX(s)->params);
    MIX(s)->params = cp;
}
static id mix_copy(id s, SEL c, void *z) {
    (void)c; (void)z;
    if (object_getClass(s) == &AVAudioMix_c) return objc_retain(s);
    return mix_new(&AVAudioMix_c, MIX(s)->params);
}
static id mix_mcopy(id s, SEL c, void *z) { (void)c; (void)z; return mix_new(&AVMutableAudioMix_c, MIX(s)->params); }
static void mix_dealloc(id s, SEL c) {
    (void)c;
    if (MIX(s)->params) objc_release(MIX(s)->params);
    MIX(s)->params = 0;
    super_dealloc(s);
}

/* ---- AVAudioMixInputParameters */
static id par_new(cx_class_t *k, id from) {
    id p = cx_alloc_instance(k);
    if (from) {
        PAR(p)->tid = PAR(from)->tid;
        setobj(&PAR(p)->algo, PAR(from)->algo);
        setobj(&PAR(p)->tap, PAR(from)->tap);
        if (amx_copy(&PAR(p)->ramps, &PAR(from)->ramps)) { objc_release(p); return 0; }
    }
    return p;
}
static id par_with(id k, SEL c) { (void)c; return objc_autorelease(par_new((cx_class_t *)k, 0)); }
static id par_with_track(id k, SEL c, id track) {
    (void)c;
    id p = par_new((cx_class_t *)k, 0);
    if (track) PAR(p)->tid = MSG0(i32, track, "trackID");
    return objc_autorelease(p);
}
static i32 par_tid(id s, SEL c) { (void)c; return PAR(s)->tid; }
static void par_set_tid(id s, SEL c, i32 t) { (void)c; PAR(s)->tid = t; }
static id par_algo(id s, SEL c) { (void)c; return PAR(s)->algo; }
static void par_set_algo(id s, SEL c, id a) {
    (void)c;
    id cp = a ? MSG0(id, a, "copy") : 0;
    if (PAR(s)->algo) objc_release(PAR(s)->algo);
    PAR(s)->algo = cp;
}
static id par_tap(id s, SEL c) { (void)c; return PAR(s)->tap; }
static void par_set_tap(id s, SEL c, id t) { (void)c; setobj(&PAR(s)->tap, t); }
static BOOL par_get(id s, SEL c, amx_time_t t, float *v0, float *v1, amx_time_t *range) {
    (void)c;
    return amx_get(&PAR(s)->ramps, t, v0, v1, range ? &range[0] : 0, range ? &range[1] : 0) ? YES : NO;
}
static void par_fail(int rc, const char *num) {
    if (rc == AMX_NOT_NUMERIC) raise_arg(num);
    else if (rc == AMX_OVERLAP) raise_arg("*** -[AVMutableScheduledAudioParameters _setRamp:] The timeRange of a ramp must not overlap the timeRange of an existing ramp.");
    else if (rc) raise_arg("AVMutableAudioMixInputParameters: sem memória para a rampa.");
}
static void par_set_volume(id s, SEL c, float v, amx_time_t t) {
    (void)c;
    par_fail(amx_set_volume(&PAR(s)->ramps, v, t),
             "*** -[AVMutableAudioMixInputParameters setVolume:atTime:] The time of a volume setting must be numeric.");
}
typedef struct { amx_time_t start, dur; } amx_range_t;   /* = CMTimeRange, passado inteiro (no arm64 vai por referência) */
static void par_set_ramp(id s, SEL c, float v0, float v1, amx_range_t r) {
    (void)c;
    par_fail(amx_set_ramp(&PAR(s)->ramps, v0, v1, r.start, r.dur),
             "*** -[AVMutableAudioMixInputParameters setVolumeRampFromStartVolume:toEndVolume:timeRange:] The timeRange of a volume ramp "
             "must have a numeric start time and a numeric duration.");
}
static id par_copy(id s, SEL c, void *z) {
    (void)c; (void)z;
    if (object_getClass(s) == &AVAudioMixInputParameters_c) return objc_retain(s);
    return par_new(&AVAudioMixInputParameters_c, s);
}
static id par_mcopy(id s, SEL c, void *z) { (void)c; (void)z; return par_new(&AVMutableAudioMixInputParameters_c, s); }
static BOOL par_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!kind_of(o, &AVAudioMixInputParameters_c) || PAR(s)->tid != PAR(o)->tid || PAR(s)->tap != PAR(o)->tap) return NO;
    id a = PAR(s)->algo, b = PAR(o)->algo;
    if (a != b && (!a || !b || !MSG(BOOL, a, "isEqual:", b))) return NO;
    return amx_equal(&PAR(s)->ramps, &PAR(o)->ramps) ? YES : NO;
}
static u64 par_hash(id s, SEL c) { (void)c; return (u64)(u32)PAR(s)->tid; }
static void par_dealloc(id s, SEL c) {
    (void)c;
    amx_free(&PAR(s)->ramps);
    setobj(&PAR(s)->algo, 0);
    setobj(&PAR(s)->tap, 0);
    super_dealloc(s);
}

/* ---- para a leitura (avfaudio.c) */
/* +1: AVAudioMix com cópias imutáveis dos parâmetros (o que o AVAssetReaderAudioMixOutput guarda) */
id cx_avmix_snapshot(id mix) {
    if (!kind_of(mix, &AVAudioMix_c)) return 0;
    id src = mix_params(mix, 0), arr = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = MSG0(u64, src, "count");
    for (u64 i = 0; i < n; i++) {
        id p = MSG(id, src, "objectAtIndex:", i);
        if (!kind_of(p, &AVAudioMixInputParameters_c)) continue;
        id cp = par_new(&AVAudioMixInputParameters_c, p);
        if (cp) { MSG(void, arr, "addObject:", cp); objc_release(cp); }
    }
    return mix_new(&AVAudioMix_c, MSG0(id, arr, "copy"));
}
/* ganho de n quadros da faixa tid a partir de t0 segundos; 0 se a mistura não tem parâmetro dela (ganho 1) */
int cx_avmix_gains(id mix, i32 tid, amx_render_t *st, double t0, double rate, unsigned n, float *out) {
    if (!kind_of(mix, &AVAudioMix_c)) return 0;
    id src = mix_params(mix, 0);
    u64 cnt = MSG0(u64, src, "count");
    for (u64 i = 0; i < cnt; i++) {
        id p = MSG(id, src, "objectAtIndex:", i);
        if (!kind_of(p, &AVAudioMixInputParameters_c) || PAR(p)->tid != tid) continue;
        amx_gains(&PAR(p)->ramps, st, t0, rate, n, out);
        return 1;
    }
    return 0;
}

void cx_avaudiomix_init(void) {
    static int done;
    if (done++) return;
    cx_class_t *ob = cx_class_named("NSObject");
    cx_define_class(&AVAudioMix_c, &AVAudioMix_m, "AVAudioMix", ob, sizeof(avmix_t) - 8);
    cx_define_class(&AVMutableAudioMix_c, &AVMutableAudioMix_m, "AVMutableAudioMix", &AVAudioMix_c, 0);
    cx_define_class(&AVAudioMixInputParameters_c, &AVAudioMixInputParameters_m, "AVAudioMixInputParameters", ob, sizeof(avmixp_t) - 8);
    cx_define_class(&AVMutableAudioMixInputParameters_c, &AVMutableAudioMixInputParameters_m, "AVMutableAudioMixInputParameters",
                    &AVAudioMixInputParameters_c, 0);
    cx_class_t *m = &AVAudioMix_c, *mm = &AVMutableAudioMix_c, *p = &AVAudioMixInputParameters_c, *pm = &AVMutableAudioMixInputParameters_c;
    cx_add_method(m, "init", (void *)mix_init);
    cx_add_method(m, "inputParameters", (void *)mix_params);
    cx_add_method(m, "copyWithZone:", (void *)mix_copy);
    cx_add_method(m, "mutableCopyWithZone:", (void *)mix_mcopy);
    cx_add_method(m, "dealloc", (void *)mix_dealloc);
    cx_add_cmethod(mm, "audioMix", (void *)mix_with);
    cx_add_method(mm, "setInputParameters:", (void *)mix_set_params);

    cx_add_method(p, "trackID", (void *)par_tid);
    cx_add_method(p, "audioTimePitchAlgorithm", (void *)par_algo);
    cx_add_method(p, "audioTapProcessor", (void *)par_tap);
    cx_add_method(p, "getVolumeRampForTime:startVolume:endVolume:timeRange:", (void *)par_get);
    cx_add_method(p, "copyWithZone:", (void *)par_copy);
    cx_add_method(p, "mutableCopyWithZone:", (void *)par_mcopy);
    cx_add_method(p, "isEqual:", (void *)par_equal);
    cx_add_method(p, "hash", (void *)par_hash);
    cx_add_method(p, "dealloc", (void *)par_dealloc);
    cx_add_cmethod(pm, "audioMixInputParameters", (void *)par_with);
    cx_add_cmethod(pm, "audioMixInputParametersWithTrack:", (void *)par_with_track);
    cx_add_method(pm, "setTrackID:", (void *)par_set_tid);
    cx_add_method(pm, "setAudioTimePitchAlgorithm:", (void *)par_set_algo);
    cx_add_method(pm, "setAudioTapProcessor:", (void *)par_set_tap);
    cx_add_method(pm, "setVolume:atTime:", (void *)par_set_volume);
    cx_add_method(pm, "setVolumeRampFromStartVolume:toEndVolume:timeRange:", (void *)par_set_ramp);
}
