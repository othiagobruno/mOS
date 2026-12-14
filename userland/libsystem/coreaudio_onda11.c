/*
 * mOS libSystem — onda 11 do CoreAudio: o que faltava da API C do HAL para o overlay Swift (AudioHardwareDevice)
 * e a classe CATapDescription com estado de verdade.
 *
 *  - AudioDeviceStartAtTime: liga o IOProc como o AudioDeviceStart e devolve em ioRequestedStartTime a hora em que o
 *    dispositivo começou (o HAL do mOS não agenda partida futura: começa já, como o macOS faz com um tempo que já
 *    passou).
 *  - AudioDeviceGetNearestStartTime: a hora válida mais próxima da pedida; com o dispositivo parado devolve
 *    kAudioHardwareNotRunningError ('stop'), como no macOS.
 *  - CATapDescription: medido no macOS 27.2 (14 dez. 2026): init deixa isPrivate e processRestoreEnabled em YES,
 *    name "", UUID novo, processes e bundleIDs vazios, muteBehavior 0, deviceUID e stream nil; o mixdown estéreo
 *    liga só isMixdown; o mono liga isMono e isMixdown; os inits "GlobalTapButExclude" ligam isExclusive e isMixdown;
 *    initWithProcesses:andDeviceUID:withStream: guarda deviceUID e stream sem mixdown; o "Excluding" liga isExclusive.
 * A classe pode já existir (vscode_fwclasses.c a cria vazia, com 32 bytes de instância): aqui ela é criada com o
 * mesmo símbolo se ainda não existe e ganha os métodos. O estado fica num bloco do malloc apontado pelo 1º ivar.
 * Gancho: cx_coreaudio_onda11_init (pode rodar antes ou depois de cx_framework_classes_init).
 */
#include "foundation.h"

void *calloc(size_t n, size_t m);
void free(void *p);
void objc_msgSendSuper(void);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);

typedef int OSStatus;
typedef struct { double mSampleTime; u64 mHostTime; double mRateScalar; u64 mWordClockTime; u8 smpte[24]; u32 mFlags, mReserved; } ca11_ts_t;

OSStatus AudioDeviceStart(u32 d, void *pid);
OSStatus AudioDeviceGetCurrentTime(u32 d, ca11_ts_t *t);

#define CA11_STOP 0x73746f70   /* 'stop' kAudioHardwareNotRunningError */
#define CA11_PARAM (-50)

OSStatus AudioDeviceStartAtTime(u32 d, void *pid, ca11_ts_t *io, u32 flags) {
    (void)flags;
    if (!io) return CA11_PARAM;
    OSStatus rc = AudioDeviceStart(d, pid);
    if (rc) return rc;
    ca11_ts_t agora;
    if (AudioDeviceGetCurrentTime(d, &agora) == 0) {
        /* um tempo pedido no futuro vale como está (o IOProc já roda); um no passado vira o agora */
        if (!(io->mFlags & 1) || io->mSampleTime < agora.mSampleTime) *io = agora;
        io->mFlags |= 7;
    }
    return 0;
}

OSStatus AudioDeviceGetNearestStartTime(u32 d, ca11_ts_t *io, u32 flags) {
    (void)flags;
    if (!io) return CA11_PARAM;
    ca11_ts_t agora;
    OSStatus rc = AudioDeviceGetCurrentTime(d, &agora);
    if (rc) return rc;
    if (!(io->mFlags & 1) || io->mSampleTime < agora.mSampleTime) {
        io->mSampleTime = agora.mSampleTime;
        io->mHostTime = agora.mHostTime;
    }
    io->mRateScalar = 1;
    io->mFlags |= 7;
    return 0;
}

/* ================================================================ CATapDescription */
extern cx_class_t CATapDescription_c11 __asm__("OBJC_CLASS_$_CATapDescription");
extern cx_class_t CATapDescription_m11 __asm__("OBJC_METACLASS_$_CATapDescription");

typedef struct {
    id name, uuid, processes, bundle_ids, device_uid, stream;
    BOOL mono, exclusive, mixdown, priv, restore;
    i64 mute;
} catap_t;
typedef struct { cx_class_t *isa; catap_t *st; } catap_obj_t;

static catap_t *TAP(id s) {
    catap_obj_t *o = (catap_obj_t *)s;
    if (!o->st) {
        o->st = calloc(1, sizeof(catap_t));
        if (o->st) { o->st->priv = YES; o->st->restore = YES; }
    }
    return o->st;
}
static id copia(id v) { return v ? MSG0(id, v, "copy") : 0; }
static void troca(id *slot, id v) { id n = copia(v); id o = *slot; *slot = n; if (o) objc_release(o); }
static id vazio(void) { return MSG0(id, (id)cx_class_named("NSArray"), "array"); }

static id tap_init(id s, SEL c) {
    (void)c;
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    s = ((id (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("init"));
    if (!s) return 0;
    catap_t *t = TAP(s);
    if (!t) return s;
    t->name = objc_retain(cx_str(""));
    cx_class_t *u = cx_class_named("NSUUID");
    t->uuid = u ? objc_retain(MSG0(id, (id)u, "UUID")) : 0;
    t->processes = objc_retain(vazio());
    t->bundle_ids = objc_retain(vazio());
    return s;
}
static id tap_com(id s, id procs, BOOL mono, BOOL excl, BOOL mix) {
    s = tap_init(s, 0);
    if (!s) return 0;
    catap_t *t = TAP(s);
    if (!t) return s;
    troca(&t->processes, procs ? procs : vazio());
    t->mono = mono; t->exclusive = excl; t->mixdown = mix;
    return s;
}
static id tap_stereo_mix(id s, SEL c, id p) { (void)c; return tap_com(s, p, NO, NO, YES); }
static id tap_mono_mix(id s, SEL c, id p) { (void)c; return tap_com(s, p, YES, NO, YES); }
static id tap_stereo_global(id s, SEL c, id p) { (void)c; return tap_com(s, p, NO, YES, YES); }
static id tap_mono_global(id s, SEL c, id p) { (void)c; return tap_com(s, p, YES, YES, YES); }
static id tap_dispositivo(id s, id p, id uid, i64 stream, BOOL excl) {
    s = tap_com(s, p, NO, excl, NO);
    if (!s || !TAP(s)) return s;
    catap_t *t = TAP(s);
    troca(&t->device_uid, uid);
    if (t->stream) objc_release(t->stream);
    t->stream = objc_retain(cx_num_i(stream));
    return s;
}
static id tap_procs_dev(id s, SEL c, id p, id uid, i64 st) { (void)c; return tap_dispositivo(s, p, uid, st, NO); }
static id tap_excl_dev(id s, SEL c, id p, id uid, i64 st) { (void)c; return tap_dispositivo(s, p, uid, st, YES); }

static void tap_dealloc(id s, SEL c) {
    (void)c;
    catap_obj_t *o = (catap_obj_t *)s;
    catap_t *t = o->st;
    if (t) {
        id *v[] = {&t->name, &t->uuid, &t->processes, &t->bundle_ids, &t->device_uid, &t->stream};
        for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++) if (*v[i]) objc_release(*v[i]);
        free(t);
        o->st = 0;
    }
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("dealloc"));
}

static id tap_copy(id s, SEL c, void *z) {
    (void)c; (void)z;
    id n = tap_init(cx_alloc_instance(object_getClass(s)), 0);
    if (!n || !TAP(n) || !TAP(s)) return n;
    catap_t *a = TAP(s), *b = TAP(n);
    troca(&b->name, a->name); troca(&b->uuid, a->uuid); troca(&b->processes, a->processes);
    troca(&b->bundle_ids, a->bundle_ids); troca(&b->device_uid, a->device_uid); troca(&b->stream, a->stream);
    b->mono = a->mono; b->exclusive = a->exclusive; b->mixdown = a->mixdown; b->priv = a->priv;
    b->restore = a->restore; b->mute = a->mute;
    return n;
}

/* objetos: o getter devolve autoreleased (atomic), o setter copia */
#define OBJ(campo, get, set) \
    static id get(id s, SEL c) { (void)c; catap_t *t = TAP(s); return t && t->campo ? objc_autorelease(objc_retain(t->campo)) : 0; } \
    static void set(id s, SEL c, id v) { (void)c; catap_t *t = TAP(s); if (t) troca(&t->campo, v); }
OBJ(name, g_name, s_name)
OBJ(uuid, g_uuid, s_uuid)
OBJ(processes, g_procs, s_procs)
OBJ(bundle_ids, g_bids, s_bids)
OBJ(device_uid, g_duid, s_duid)
OBJ(stream, g_stream, s_stream)
#define FLAG(campo, get, set) \
    static BOOL get(id s, SEL c) { (void)c; catap_t *t = TAP(s); return t && t->campo ? YES : NO; } \
    static void set(id s, SEL c, BOOL v) { (void)c; catap_t *t = TAP(s); if (t) t->campo = v ? YES : NO; }
FLAG(mono, g_mono, s_mono)
FLAG(exclusive, g_excl, s_excl)
FLAG(mixdown, g_mix, s_mix)
FLAG(priv, g_priv, s_priv)
FLAG(restore, g_rest, s_rest)
static i64 g_mute(id s, SEL c) { (void)c; catap_t *t = TAP(s); return t ? t->mute : 0; }
static void s_mute(id s, SEL c, i64 v) { (void)c; catap_t *t = TAP(s); if (t) t->mute = v; }

static id tap_desc(id s, SEL c) {
    (void)c;
    catap_t *t = TAP(s);
    const char *n = t && t->name ? cx_cstr(t->name) : "";
    char b[256];
    snprintf(b, sizeof b, "<CATapDescription: %p, name: %s, mono: %d, exclusive: %d, mixdown: %d, private: %d>",
             (void *)s, n ? n : "", t ? t->mono : 0, t ? t->exclusive : 0, t ? t->mixdown : 0, t ? t->priv : 1);
    return cx_str(b);
}

void cx_coreaudio_onda11_init(void) {
    cx_class_t *k = cx_class_named("CATapDescription");
    if (!k) k = cx_define_class(&CATapDescription_c11, &CATapDescription_m11, "CATapDescription", cx_class_named("NSObject"), 32);
    if (!k || cx_instance_size(k) < sizeof(catap_obj_t)) return;
    cx_add_method(k, "init", (void *)tap_init);
    cx_add_method(k, "initStereoMixdownOfProcesses:", (void *)tap_stereo_mix);
    cx_add_method(k, "initMonoMixdownOfProcesses:", (void *)tap_mono_mix);
    cx_add_method(k, "initStereoGlobalTapButExcludeProcesses:", (void *)tap_stereo_global);
    cx_add_method(k, "initMonoGlobalTapButExcludeProcesses:", (void *)tap_mono_global);
    cx_add_method(k, "initWithProcesses:andDeviceUID:withStream:", (void *)tap_procs_dev);
    cx_add_method(k, "initExcludingProcesses:andDeviceUID:withStream:", (void *)tap_excl_dev);
    cx_add_method(k, "dealloc", (void *)tap_dealloc);
    cx_add_method(k, "copyWithZone:", (void *)tap_copy);
    cx_add_method(k, "description", (void *)tap_desc);
    cx_add_method(k, "name", (void *)g_name);               cx_add_method(k, "setName:", (void *)s_name);
    cx_add_method(k, "UUID", (void *)g_uuid);               cx_add_method(k, "setUUID:", (void *)s_uuid);
    cx_add_method(k, "processes", (void *)g_procs);         cx_add_method(k, "setProcesses:", (void *)s_procs);
    cx_add_method(k, "bundleIDs", (void *)g_bids);          cx_add_method(k, "setBundleIDs:", (void *)s_bids);
    cx_add_method(k, "deviceUID", (void *)g_duid);          cx_add_method(k, "setDeviceUID:", (void *)s_duid);
    cx_add_method(k, "stream", (void *)g_stream);           cx_add_method(k, "setStream:", (void *)s_stream);
    cx_add_method(k, "isMono", (void *)g_mono);             cx_add_method(k, "setMono:", (void *)s_mono);
    cx_add_method(k, "isExclusive", (void *)g_excl);        cx_add_method(k, "setExclusive:", (void *)s_excl);
    cx_add_method(k, "isMixdown", (void *)g_mix);           cx_add_method(k, "setMixdown:", (void *)s_mix);
    cx_add_method(k, "isPrivate", (void *)g_priv);          cx_add_method(k, "setPrivate:", (void *)s_priv);
    cx_add_method(k, "isProcessRestoreEnabled", (void *)g_rest); cx_add_method(k, "setProcessRestoreEnabled:", (void *)s_rest);
    cx_add_method(k, "isMuted", (void *)g_mute);            cx_add_method(k, "setMuteBehavior:", (void *)s_mute);
}
