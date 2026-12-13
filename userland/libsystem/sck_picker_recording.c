/*
 * mOS libSystem — ScreenCaptureKit: o seletor de conteúdo do sistema (SCContentSharingPicker e
 * SCContentSharingPickerConfiguration), a gravação em arquivo (SCRecordingOutput e SCRecordingOutputConfiguration,
 * -[SCStream addRecordingOutput:error:]) e a chave SCStreamFrameInfoPresenterOverlayContentRect.
 *
 * SCContentSharingPicker: +sharedPicker (um por processo), defaultConfiguration (cópia), maximumStreamCount, active,
 * available, observadores (não retidos, como na API) e configuração por stream. O mOS não tem a interface do
 * seletor do sistema (a do Control Center): com o seletor ativo, -present e as variantes avisam os observadores na
 * fila principal com -contentSharingPickerStartDidFailWithError: (SCStreamErrorFailedToStart). Sem active = YES nada
 * aparece e ninguém é avisado, como no macOS. O app que precisa do conteúdo usa SCShareableContent e SCContentFilter,
 * que funcionam (screencapturekit.c).
 *
 * SCRecordingOutputConfiguration: outputURL, videoCodecType (padrão AVVideoCodecTypeH264, "avc1"), outputFileType
 * (padrão AVFileTypeMPEG4), as listas do que é aceito e mixesAudioWithMicrophone (padrão YES). SCRecordingOutput guarda a
 * configuração e o delegate (não retido); recordedDuration começa em kCMTimeZero e recordedFileSize em 0. O SCStream do
 * mOS ainda não escreve o arquivo: -addRecordingOutput:error: devolve NO com SCStreamErrorFailedToStart, e
 * -removeRecordingOutput:error: de uma saída que não foi aceita devolve NO com SCStreamErrorInvalidParameter.
 *
 * SCStreamFrameInfoPresenterOverlayContentRect: só a chave. O mOS não tem o Presenter Overlay, então os quadros não
 * trazem esse anexo.
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *calloc(size_t n, size_t s);
void free(void *p);
void *dispatch_get_main_queue(void);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } sckp_cf_t;
#define CFCONST(var, text) static sckp_cf_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;
CFCONST(SCStreamFrameInfoPresenterOverlayContentRect, "SCStreamFrameInfoPresenterOverlayContentRect")
extern const void *SCStreamErrorDomain;   /* screencapturekit.c */

#define SCK_ERR_FAILED_TO_START (-3802)
#define SCK_ERR_INVALID_PARAMETER (-3812)

cx_class_t SCContentSharingPicker_c __asm__("OBJC_CLASS_$_SCContentSharingPicker");
cx_class_t SCContentSharingPicker_m __asm__("OBJC_METACLASS_$_SCContentSharingPicker");
cx_class_t SCContentSharingPickerConfiguration_c __asm__("OBJC_CLASS_$_SCContentSharingPickerConfiguration");
cx_class_t SCContentSharingPickerConfiguration_m __asm__("OBJC_METACLASS_$_SCContentSharingPickerConfiguration");
cx_class_t SCRecordingOutput_c __asm__("OBJC_CLASS_$_SCRecordingOutput");
cx_class_t SCRecordingOutput_m __asm__("OBJC_METACLASS_$_SCRecordingOutput");
cx_class_t SCRecordingOutputConfiguration_c __asm__("OBJC_CLASS_$_SCRecordingOutputConfiguration");
cx_class_t SCRecordingOutputConfiguration_m __asm__("OBJC_METACLASS_$_SCRecordingOutputConfiguration");

static id sckp_error(long code, const char *msg) {
    id info = cx_alloc_instance(cx_class_named("NSMutableDictionary"));
    id desc = cx_str(msg);
    id key = cx_str("NSLocalizedDescription");
    if (info && desc && key) MSG(void, info, "setObject:forKey:", desc, key);
    id err = MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", (id)SCStreamErrorDomain, code, info);
    if (desc) objc_release(desc);
    if (key) objc_release(key);
    if (info) objc_release(info);
    return err;
}
static id sckp_copy(id o) { return o ? MSG0(id, o, "copy") : 0; }
static void sckp_set(id *slot, id v) {   /* troca um objeto retido */
    if (*slot == v) return;
    if (v) objc_retain(v);
    if (*slot) objc_release(*slot);
    *slot = v;
}
static BOOL sckp_yes(id self, SEL c) { (void)self; (void)c; return YES; }
static void sckp_super_dealloc(id self, SEL c) {
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, c);
}

/* ================================================================ SCContentSharingPickerConfiguration */
typedef struct {
    cx_class_t *isa;
    u64 modes;
    id windows, bundles;
    BOOL allows_change, mic, camera;
} sckp_cfg_t;

static id pc_init(id self, SEL c) {
    (void)c;
    if (!self) return 0;
    sckp_cfg_t *k = (sckp_cfg_t *)self;
    k->modes = 0;                 /* 0 = nenhum modo excluído */
    k->allows_change = YES;
    k->windows = MSG0(id, (id)cx_class_named("NSArray"), "array");
    k->bundles = MSG0(id, (id)cx_class_named("NSArray"), "array");
    if (k->windows) objc_retain(k->windows);
    if (k->bundles) objc_retain(k->bundles);
    return self;
}
static id pc_new_default(void) { return pc_init(cx_alloc_instance(&SCContentSharingPickerConfiguration_c), 0); }
static u64 pc_modes(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->modes; }
static void pc_set_modes(id s, SEL c, u64 v) { (void)c; ((sckp_cfg_t *)s)->modes = v; }
static id pc_windows(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->windows; }
static void pc_set_windows(id s, SEL c, id v) { (void)c; sckp_set(&((sckp_cfg_t *)s)->windows, v); }
static id pc_bundles(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->bundles; }
static void pc_set_bundles(id s, SEL c, id v) { (void)c; sckp_set(&((sckp_cfg_t *)s)->bundles, v); }
static BOOL pc_allows(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->allows_change; }
static void pc_set_allows(id s, SEL c, BOOL v) { (void)c; ((sckp_cfg_t *)s)->allows_change = v ? YES : NO; }
static BOOL pc_mic(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->mic; }
static void pc_set_mic(id s, SEL c, BOOL v) { (void)c; ((sckp_cfg_t *)s)->mic = v ? YES : NO; }
static BOOL pc_camera(id s, SEL c) { (void)c; return ((sckp_cfg_t *)s)->camera; }
static void pc_set_camera(id s, SEL c, BOOL v) { (void)c; ((sckp_cfg_t *)s)->camera = v ? YES : NO; }
static id pc_copy(id s, SEL c) {
    (void)c;
    sckp_cfg_t *a = (sckp_cfg_t *)s;
    sckp_cfg_t *b = (sckp_cfg_t *)cx_alloc_instance(object_getClass(s));
    if (!b) return 0;
    b->modes = a->modes;
    b->allows_change = a->allows_change;
    b->mic = a->mic;
    b->camera = a->camera;
    b->windows = sckp_copy(a->windows);
    b->bundles = sckp_copy(a->bundles);
    return (id)b;
}
static id pc_copyz(id s, SEL c, void *z) { (void)z; return pc_copy(s, c); }
static void pc_dealloc(id s, SEL c) {
    sckp_cfg_t *k = (sckp_cfg_t *)s;
    sckp_set(&k->windows, 0);
    sckp_set(&k->bundles, 0);
    sckp_super_dealloc(s, c);
}

/* ================================================================ SCContentSharingPicker */
#define SCKP_MAX 16
typedef struct {
    cx_class_t *isa;
    id def_cfg, max_streams;
    BOOL active;
    id observers[SCKP_MAX];          /* não retidos */
    int nobs;
    struct { id stream; id cfg; } per[SCKP_MAX];   /* stream não retido, cfg retida */
    int nper;
} sckp_picker_t;

static id sp_shared(id cls, SEL c) {
    (void)cls; (void)c;
    static id shared;
    if (!shared) {
        id p = cx_alloc_instance(&SCContentSharingPicker_c);
        if (!p) return 0;
        ((sckp_picker_t *)p)->def_cfg = pc_new_default();
        if (!__sync_bool_compare_and_swap(&shared, (id)0, p)) objc_release(p);
    }
    return shared;
}
static id sp_unavailable(id self, SEL c) { (void)c; if (self && (cx_class_t *)self != &SCContentSharingPicker_c) objc_release(self); return 0; }
static id sp_def(id s, SEL c) { (void)c; return ((sckp_picker_t *)s)->def_cfg; }
static void sp_set_def(id s, SEL c, id cfg) {
    (void)c;
    id k = cfg ? sckp_copy(cfg) : pc_new_default();
    sckp_picker_t *p = (sckp_picker_t *)s;
    if (p->def_cfg) objc_release(p->def_cfg);
    p->def_cfg = k;
}
static id sp_max(id s, SEL c) { (void)c; return ((sckp_picker_t *)s)->max_streams; }
static void sp_set_max(id s, SEL c, id n) { (void)c; sckp_set(&((sckp_picker_t *)s)->max_streams, n); }
static BOOL sp_active(id s, SEL c) { (void)c; return ((sckp_picker_t *)s)->active; }
static void sp_set_active(id s, SEL c, BOOL v) { (void)c; ((sckp_picker_t *)s)->active = v ? YES : NO; }
static void sp_add_obs(id s, SEL c, id o) {
    (void)c;
    sckp_picker_t *p = (sckp_picker_t *)s;
    if (!o) return;
    for (int i = 0; i < p->nobs; i++) if (p->observers[i] == o) return;
    if (p->nobs < SCKP_MAX) p->observers[p->nobs++] = o;
}
static void sp_remove_obs(id s, SEL c, id o) {
    (void)c;
    sckp_picker_t *p = (sckp_picker_t *)s;
    for (int i = 0; i < p->nobs; i++)
        if (p->observers[i] == o) { p->observers[i] = p->observers[--p->nobs]; return; }
}
static void sp_set_cfg_stream(id s, SEL c, id cfg, id stream) {
    (void)c;
    sckp_picker_t *p = (sckp_picker_t *)s;
    if (!stream) return;
    for (int i = 0; i < p->nper; i++)
        if (p->per[i].stream == stream) {
            if (p->per[i].cfg) objc_release(p->per[i].cfg);
            if (cfg) p->per[i].cfg = sckp_copy(cfg);
            else p->per[i] = p->per[--p->nper];   /* nil volta para a defaultConfiguration */
            return;
        }
    if (cfg && p->nper < SCKP_MAX) { p->per[p->nper].stream = stream; p->per[p->nper].cfg = sckp_copy(cfg); p->nper++; }
}

/* aviso aos observadores na fila principal: o mOS não tem a interface do seletor */
typedef struct { id picker; id err; id obs[SCKP_MAX]; int n; } sckp_note_t;
static void sp_notify(void *ctx) {
    sckp_note_t *n = ctx;
    SEL fail = sel_registerName("contentSharingPickerStartDidFailWithError:");
    for (int i = 0; i < n->n; i++)
        if (n->obs[i] && cx_responds(object_getClass(n->obs[i]), fail)) MSG(void, n->obs[i], "contentSharingPickerStartDidFailWithError:", n->err);
    if (n->err) objc_release(n->err);
    free(n);
}
static void sp_present_common(id s) {
    sckp_picker_t *p = (sckp_picker_t *)s;
    if (!p->active || !p->nobs) return;   /* inativo: a interface não aparece e ninguém é avisado */
    sckp_note_t *n = calloc(1, sizeof *n);
    if (!n) return;
    n->picker = s;
    n->err = sckp_error(SCK_ERR_FAILED_TO_START, "o seletor de conteúdo do sistema não existe no mOS");
    if (n->err) objc_retain(n->err);
    for (int i = 0; i < p->nobs; i++) n->obs[n->n++] = p->observers[i];
    dispatch_async_f(dispatch_get_main_queue(), n, sp_notify);
}
static void sp_present(id s, SEL c) { (void)c; sp_present_common(s); }
static void sp_present_style(id s, SEL c, long style) { (void)c; (void)style; sp_present_common(s); }
static void sp_present_stream(id s, SEL c, id stream) { (void)c; (void)stream; sp_present_common(s); }
static void sp_present_stream_style(id s, SEL c, id stream, long style) { (void)c; (void)stream; (void)style; sp_present_common(s); }

/* ================================================================ SCRecordingOutputConfiguration / SCRecordingOutput */
typedef struct { cx_class_t *isa; id url, codec, filetype; BOOL mix; } sckr_cfg_t;
typedef struct { cx_class_t *isa; id cfg; id delegate; } sckr_out_t;
typedef struct { long long value; int timescale; unsigned flags; long long epoch; } sckr_cmtime_t;

static id rc_init(id self, SEL c) {
    (void)c;
    if (!self) return 0;
    sckr_cfg_t *k = (sckr_cfg_t *)self;
    k->codec = cx_str("avc1");              /* AVVideoCodecTypeH264 */
    k->filetype = cx_str("public.mpeg-4");  /* AVFileTypeMPEG4 */
    k->mix = YES;
    return self;
}
static id rc_url(id s, SEL c) { (void)c; return ((sckr_cfg_t *)s)->url; }
static void rc_set_url(id s, SEL c, id v) { (void)c; id k = sckp_copy(v); sckp_set(&((sckr_cfg_t *)s)->url, k); if (k) objc_release(k); }
static id rc_codec(id s, SEL c) { (void)c; return ((sckr_cfg_t *)s)->codec; }
static void rc_set_codec(id s, SEL c, id v) { (void)c; id k = sckp_copy(v); sckp_set(&((sckr_cfg_t *)s)->codec, k); if (k) objc_release(k); }
static id rc_type(id s, SEL c) { (void)c; return ((sckr_cfg_t *)s)->filetype; }
static void rc_set_type(id s, SEL c, id v) { (void)c; id k = sckp_copy(v); sckp_set(&((sckr_cfg_t *)s)->filetype, k); if (k) objc_release(k); }
static BOOL rc_mix(id s, SEL c) { (void)c; return ((sckr_cfg_t *)s)->mix; }
static void rc_set_mix(id s, SEL c, BOOL v) { (void)c; ((sckr_cfg_t *)s)->mix = v ? YES : NO; }
static id rc_list2(const char *a, const char *b) {
    id arr = cx_alloc_instance(cx_class_named("NSMutableArray"));
    id x = cx_str(a), y = cx_str(b);
    if (arr && x) MSG(void, arr, "addObject:", x);
    if (arr && y) MSG(void, arr, "addObject:", y);
    if (x) objc_release(x);
    if (y) objc_release(y);
    return objc_autorelease(arr);
}
static id rc_codecs(id s, SEL c) { (void)s; (void)c; return rc_list2("avc1", "hvc1"); }   /* H.264, HEVC */
static id rc_types(id s, SEL c) { (void)s; (void)c; return rc_list2("public.mpeg-4", "com.apple.quicktime-movie"); }
static void rc_dealloc(id s, SEL c) {
    sckr_cfg_t *k = (sckr_cfg_t *)s;
    sckp_set(&k->url, 0);
    sckp_set(&k->codec, 0);
    sckp_set(&k->filetype, 0);
    sckp_super_dealloc(s, c);
}

static id ro_init(id self, SEL c, id cfg, id delegate) {
    (void)c;
    if (!self) return 0;
    sckr_out_t *o = (sckr_out_t *)self;
    o->cfg = cfg ? objc_retain(cfg) : 0;
    o->delegate = delegate;   /* não retido */
    return self;
}
static sckr_cmtime_t ro_duration(id s, SEL c) { (void)s; (void)c; sckr_cmtime_t t = {0, 1, 1, 0}; return t; }   /* kCMTimeZero */
static long ro_size(id s, SEL c) { (void)s; (void)c; return 0; }
static void ro_dealloc(id s, SEL c) {
    sckp_set(&((sckr_out_t *)s)->cfg, 0);
    sckp_super_dealloc(s, c);
}

/* -[SCStream addRecordingOutput:error:] / -removeRecordingOutput:error: */
static BOOL st_add_rec(id s, SEL c, id out, id *err) {
    (void)s; (void)c;
    if (err) *err = out ? sckp_error(SCK_ERR_FAILED_TO_START, "o SCStream do mOS não grava em arquivo")
                        : sckp_error(SCK_ERR_INVALID_PARAMETER, "SCRecordingOutput ausente");
    return NO;
}
static BOOL st_remove_rec(id s, SEL c, id out, id *err) {
    (void)s; (void)c; (void)out;
    if (err) *err = sckp_error(SCK_ERR_INVALID_PARAMETER, "a saída de gravação não está neste SCStream");
    return NO;
}

void cx_sck_picker_recording_init(void) {
    if (cx_class_named("SCContentSharingPicker")) return;
    cx_class_t *ob = cx_class_named("NSObject");

    cx_define_class(&SCContentSharingPickerConfiguration_c, &SCContentSharingPickerConfiguration_m,
                    "SCContentSharingPickerConfiguration", ob, (u32)(sizeof(sckp_cfg_t) - 8));
    cx_class_t *k = &SCContentSharingPickerConfiguration_c;
    cx_add_method(k, "init", (void *)pc_init);
    cx_add_method(k, "allowedPickerModes", (void *)pc_modes);
    cx_add_method(k, "setAllowedPickerModes:", (void *)pc_set_modes);
    cx_add_method(k, "excludedWindowIDs", (void *)pc_windows);
    cx_add_method(k, "setExcludedWindowIDs:", (void *)pc_set_windows);
    cx_add_method(k, "excludedBundleIDs", (void *)pc_bundles);
    cx_add_method(k, "setExcludedBundleIDs:", (void *)pc_set_bundles);
    cx_add_method(k, "allowsChangingSelectedContent", (void *)pc_allows);
    cx_add_method(k, "setAllowsChangingSelectedContent:", (void *)pc_set_allows);
    cx_add_method(k, "showsMicrophoneControl", (void *)pc_mic);
    cx_add_method(k, "setShowsMicrophoneControl:", (void *)pc_set_mic);
    cx_add_method(k, "showsCameraControl", (void *)pc_camera);
    cx_add_method(k, "setShowsCameraControl:", (void *)pc_set_camera);
    cx_add_method(k, "copy", (void *)pc_copy);
    cx_add_method(k, "copyWithZone:", (void *)pc_copyz);
    cx_add_method(k, "dealloc", (void *)pc_dealloc);

    cx_define_class(&SCContentSharingPicker_c, &SCContentSharingPicker_m, "SCContentSharingPicker", ob,
                    (u32)(sizeof(sckp_picker_t) - 8));
    k = &SCContentSharingPicker_c;
    cx_add_cmethod(k, "sharedPicker", (void *)sp_shared);
    cx_add_cmethod(k, "new", (void *)sp_unavailable);
    cx_add_method(k, "init", (void *)sp_unavailable);
    cx_add_method(k, "defaultConfiguration", (void *)sp_def);
    cx_add_method(k, "setDefaultConfiguration:", (void *)sp_set_def);
    cx_add_method(k, "maximumStreamCount", (void *)sp_max);
    cx_add_method(k, "setMaximumStreamCount:", (void *)sp_set_max);
    cx_add_method(k, "isActive", (void *)sp_active);
    cx_add_method(k, "active", (void *)sp_active);
    cx_add_method(k, "setActive:", (void *)sp_set_active);
    cx_add_method(k, "isAvailable", (void *)sckp_yes);     /* a captura de tela existe (SCStream) */
    cx_add_method(k, "available", (void *)sckp_yes);
    cx_add_method(k, "addObserver:", (void *)sp_add_obs);
    cx_add_method(k, "removeObserver:", (void *)sp_remove_obs);
    cx_add_method(k, "setConfiguration:forStream:", (void *)sp_set_cfg_stream);
    cx_add_method(k, "present", (void *)sp_present);
    cx_add_method(k, "presentPickerUsingContentStyle:", (void *)sp_present_style);
    cx_add_method(k, "presentPickerForStream:", (void *)sp_present_stream);
    cx_add_method(k, "presentPickerForStream:usingContentStyle:", (void *)sp_present_stream_style);

    cx_define_class(&SCRecordingOutputConfiguration_c, &SCRecordingOutputConfiguration_m, "SCRecordingOutputConfiguration", ob,
                    (u32)(sizeof(sckr_cfg_t) - 8));
    k = &SCRecordingOutputConfiguration_c;
    cx_add_method(k, "init", (void *)rc_init);
    cx_add_method(k, "outputURL", (void *)rc_url);
    cx_add_method(k, "setOutputURL:", (void *)rc_set_url);
    cx_add_method(k, "videoCodecType", (void *)rc_codec);
    cx_add_method(k, "setVideoCodecType:", (void *)rc_set_codec);
    cx_add_method(k, "outputFileType", (void *)rc_type);
    cx_add_method(k, "setOutputFileType:", (void *)rc_set_type);
    cx_add_method(k, "availableVideoCodecTypes", (void *)rc_codecs);
    cx_add_method(k, "availableOutputFileTypes", (void *)rc_types);
    cx_add_method(k, "mixesAudioWithMicrophone", (void *)rc_mix);
    cx_add_method(k, "setMixesAudioWithMicrophone:", (void *)rc_set_mix);
    cx_add_method(k, "dealloc", (void *)rc_dealloc);

    cx_define_class(&SCRecordingOutput_c, &SCRecordingOutput_m, "SCRecordingOutput", ob, (u32)(sizeof(sckr_out_t) - 8));
    k = &SCRecordingOutput_c;
    cx_add_method(k, "initWithConfiguration:delegate:", (void *)ro_init);
    cx_add_method(k, "recordedDuration", (void *)ro_duration);
    cx_add_method(k, "recordedFileSize", (void *)ro_size);
    cx_add_method(k, "dealloc", (void *)ro_dealloc);

    cx_class_t *st = cx_class_named("SCStream");
    if (st) {
        cx_add_method(st, "addRecordingOutput:error:", (void *)st_add_rec);
        cx_add_method(st, "removeRecordingOutput:error:", (void *)st_remove_rec);
    }
}
