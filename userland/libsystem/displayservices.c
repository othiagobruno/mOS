/*
 * mOS libSystem — dados do monitor e brilho do monitor externo, das partes privadas CoreDisplay e
 * DisplayServices que apps como o IINA e o MonitorControl usam, e os números do EDID do CGDisplay.
 * Tudo vem do kernel pela ABI de GPU revisão 3 (MOS_GPU_DISPLAY_INFO / _BRIGHTNESS): o EDID é lido ao vivo
 * pela linha DDC e o brilho vai por DDC/CI (VCP 0x10) ao monitor. O display 1 do CoreGraphics é o primeiro
 * monitor que responde no DDC. Sem GPU AMD (ou sem monitor com EDID), as consultas devolvem erro e o
 * dicionário sai NULL, como no macOS sem o monitor.
 * Também os avisos de mudança de brilho (callbacks do próprio processo) e a compensação de luz ambiente, que o mOS
 * não tem (sem sensor): consulta = desligada, ligar = kCGErrorNotImplemented.
 */
#include "gpucall.h"
#include "libc.h"

typedef void *id;
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id d, const void *k, const void *v);
id CFNumberCreate(void *alloc, long type, const void *p);
id CFDataCreate(void *alloc, const unsigned char *bytes, long n);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
void CFRelease(id o);
extern const char kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;

#define CF_UTF8      0x08000100u
#define CF_SINT32    3
#define CG_ERR_FAIL  1000           /* kCGErrorFailure */
#define CG_ERR_ARG   1001           /* kCGErrorIllegalArgument */

static int display(unsigned cg_id, mos_gpu_display_t *d) {
    if (!cg_id) return -MOS_EINVAL;
    memset(d, 0, sizeof *d);
    d->index = cg_id - 1;
    int e = mos_gpu_op(MOS_GPU_DISPLAY_INFO, d, sizeof *d);
    if (!e && d->edid_len < 128) e = -MOS_ENOENT;
    return e;
}

/* campos do bloco 0 do EDID */
static unsigned edid_vendor(const unsigned char *e) { return (unsigned)e[8] << 8 | e[9]; }          /* PNP, como o IOKit */
static unsigned edid_product(const unsigned char *e) { return (unsigned)e[10] | (unsigned)e[11] << 8; }
static unsigned edid_serial(const unsigned char *e) { return (unsigned)e[12] | (unsigned)e[13] << 8 | (unsigned)e[14] << 16 | (unsigned)e[15] << 24; }
/* nome do monitor: descritor 0xFC (até 13 caracteres, termina em 0x0A) */
static void edid_name(const unsigned char *e, char *out, unsigned n) {
    out[0] = 0;
    for (int i = 0; i < 4; i++) {
        const unsigned char *x = e + 54 + 18 * i;
        if (x[0] || x[1] || x[3] != 0xFC) continue;
        unsigned k = 0;
        for (int j = 5; j < 18 && k + 1 < n; j++) {
            if (x[j] == 0x0A) break;
            out[k++] = (char)x[j];
        }
        while (k && out[k - 1] == ' ') k--;
        out[k] = 0;
        return;
    }
}

unsigned mos_display_vendor(unsigned cg_id) { mos_gpu_display_t d; return display(cg_id, &d) ? 0 : edid_vendor(d.edid); }
unsigned mos_display_model(unsigned cg_id) { mos_gpu_display_t d; return display(cg_id, &d) ? 0 : edid_product(d.edid); }
unsigned mos_display_serial(unsigned cg_id) { mos_gpu_display_t d; return display(cg_id, &d) ? 0 : edid_serial(d.edid); }

static void put_num(id dict, const char *key, int v) {
    id k = CFStringCreateWithCString(0, key, CF_UTF8), n = CFNumberCreate(0, CF_SINT32, &v);
    CFDictionarySetValue(dict, k, n);
    CFRelease(k); CFRelease(n);
}

/* As chaves de IODisplayCreateInfoDictionary que os apps leem. */
id CoreDisplay_DisplayCreateInfoDictionary(unsigned cg_id) {
    static mos_gpu_display_t d;
    if (display(cg_id, &d)) return 0;
    id dict = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!dict) return 0;
    put_num(dict, "DisplayVendorID", (int)edid_vendor(d.edid));
    put_num(dict, "DisplayProductID", (int)edid_product(d.edid));
    put_num(dict, "DisplaySerialNumber", (int)edid_serial(d.edid));
    put_num(dict, "DisplayWeekManufacture", d.edid[16]);
    put_num(dict, "DisplayYearManufacture", 1990 + d.edid[17]);
    id ek = CFStringCreateWithCString(0, "IODisplayEDID", CF_UTF8), ev = CFDataCreate(0, d.edid, d.edid_len);
    CFDictionarySetValue(dict, ek, ev);
    CFRelease(ek); CFRelease(ev);
    id ok = CFStringCreateWithCString(0, "IODisplayEDIDOriginal", CF_UTF8), ov = CFDataCreate(0, d.edid, d.edid_len);
    CFDictionarySetValue(dict, ok, ov);
    CFRelease(ok); CFRelease(ov);
    char name[16];
    edid_name(d.edid, name, sizeof name);
    if (name[0]) {
        id names = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        id lk = CFStringCreateWithCString(0, "en_US", CF_UTF8), lv = CFStringCreateWithCString(0, name, CF_UTF8);
        CFDictionarySetValue(names, lk, lv);
        CFRelease(lk); CFRelease(lv);
        id nk = CFStringCreateWithCString(0, "DisplayProductName", CF_UTF8);
        CFDictionarySetValue(dict, nk, names);
        CFRelease(nk); CFRelease(names);
    }
    return dict;
}

/* brilho de 0 a 1, pelo DDC/CI do monitor */
static int brightness(unsigned cg_id, int set, float *v) {
    if (!cg_id || !v) return CG_ERR_ARG;
    mos_gpu_display_t d;
    memset(&d, 0, sizeof d);
    d.index = cg_id - 1;
    if (set) {
        /* primeiro o máximo do monitor (MCCS: em geral 100), depois o valor na escala dele */
        if (mos_gpu_op(MOS_GPU_DISPLAY_BRIGHTNESS, &d, sizeof d) || !d.brightness_max) return CG_ERR_FAIL;
        float f = *v < 0 ? 0 : *v > 1 ? 1 : *v;
        d.brightness = (unsigned)(f * (float)d.brightness_max + 0.5f);
        d.flags = MOS_GPU_DISPLAY_SET;
    }
    if (mos_gpu_op(MOS_GPU_DISPLAY_BRIGHTNESS, &d, sizeof d) || !d.brightness_max) return CG_ERR_FAIL;
    if (!set) *v = (float)d.brightness / (float)d.brightness_max;
    return 0;
}

/* ---- avisos de mudança de brilho (DisplayServicesRegisterForBrightnessChangeNotifications)
 * O callback tem a forma do CFNotificationCallback: (centro, observador, nome, objeto, userInfo). Sai com o centro
 * NULL, o nome "com.apple.DisplayServices.BrightnessChanged" (nome escolhido no mOS), o objeto = o CGDirectDisplayID
 * e userInfo = {"value": brilho 0..1 (CFNumber float)}. O aviso nasce de DisplayServicesSetBrightness e de
 * DisplayServicesBrightnessChanged dentro do próprio processo: o mOS não tem um serviço de sistema que avise a mudança
 * feita por outro processo ou pelos botões do monitor. */
typedef void (*ds_callback_t)(void *center, const void *observer, id name, const void *object, id info);
#define DS_MAX_OBS 16
static struct { unsigned display; const void *observer; ds_callback_t cb; } bright_obs[DS_MAX_OBS], alc_obs[DS_MAX_OBS];
static int add_obs(void *tab_, unsigned display, const void *observer, ds_callback_t cb) {
    typeof(bright_obs[0]) *tab = tab_;
    if (!cb) return CG_ERR_ARG;
    for (int i = 0; i < DS_MAX_OBS; i++)
        if (tab[i].cb && tab[i].display == display && tab[i].observer == observer) { tab[i].cb = cb; return 0; }
    for (int i = 0; i < DS_MAX_OBS; i++)
        if (!tab[i].cb) { tab[i].display = display; tab[i].observer = observer; tab[i].cb = cb; return 0; }
    return CG_ERR_FAIL;
}
static int del_obs(void *tab_, unsigned display, const void *observer) {
    typeof(bright_obs[0]) *tab = tab_;
    for (int i = 0; i < DS_MAX_OBS; i++)
        if (tab[i].cb && tab[i].display == display && tab[i].observer == observer) { tab[i].cb = 0; return 0; }
    return 0;                                         /* tirar quem não estava registrado não é erro */
}
#define CF_FLOAT32 5
static void notify_brightness(unsigned cg_id, float v) {
    id name = 0, dict = 0;
    for (int i = 0; i < DS_MAX_OBS; i++) {
        if (!bright_obs[i].cb || bright_obs[i].display != cg_id) continue;
        if (!name) {
            name = CFStringCreateWithCString(0, "com.apple.DisplayServices.BrightnessChanged", CF_UTF8);
            dict = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            id k = CFStringCreateWithCString(0, "value", CF_UTF8), n = CFNumberCreate(0, CF_FLOAT32, &v);
            CFDictionarySetValue(dict, k, n);
            CFRelease(k); CFRelease(n);
        }
        bright_obs[i].cb(0, bright_obs[i].observer, name, (const void *)(unsigned long)cg_id, dict);
    }
    if (name) { CFRelease(name); CFRelease(dict); }
}

int DisplayServicesGetBrightness(unsigned cg_id, float *v) { return brightness(cg_id, 0, v); }
int DisplayServicesSetBrightness(unsigned cg_id, float v) {
    int e = brightness(cg_id, 1, &v);
    if (!e) { float now; if (!brightness(cg_id, 0, &now)) notify_brightness(cg_id, now); }
    return e;
}
_Bool DisplayServicesCanChangeBrightness(unsigned cg_id) { float v; return brightness(cg_id, 0, &v) == 0; }
/* o DDC/CI já é linear: as variantes "Linear" e "Smooth" são o mesmo valor */
int DisplayServicesGetLinearBrightness(unsigned cg_id, float *v) { return brightness(cg_id, 0, v); }
int DisplayServicesSetLinearBrightness(unsigned cg_id, float v) { return DisplayServicesSetBrightness(cg_id, v); }
int DisplayServicesSetBrightnessSmooth(unsigned cg_id, float v) { return DisplayServicesSetBrightness(cg_id, v); }
_Bool DisplayServicesNeedsBrightnessSmoothing(unsigned cg_id) { (void)cg_id; return 0; }
/* quem mudou o brilho por outro caminho (DDC direto) avisa os observadores */
int DisplayServicesBrightnessChanged(unsigned cg_id, double v) { notify_brightness(cg_id, (float)v); return 0; }
int DisplayServicesRegisterForBrightnessChangeNotifications(unsigned cg_id, const void *observer, ds_callback_t cb) {
    return add_obs(bright_obs, cg_id, observer, cb);
}
int DisplayServicesUnregisterForBrightnessChangeNotifications(unsigned cg_id, const void *observer) {
    return del_obs(bright_obs, cg_id, observer);
}

/* ---- compensação de luz ambiente (o brilho automático pelo sensor de luz). O mOS não lê sensor de luz ambiente
 * nenhum (os monitores DDC não têm): Has = falso, Enabled = falso; ligar devolve kCGErrorNotImplemented, desligar
 * (o estado atual) dá certo. Os observadores ficam guardados e nunca são chamados. */
#define CG_ERR_NOT_IMPL 1006
_Bool DisplayServicesHasAmbientLightCompensation(unsigned cg_id) { (void)cg_id; return 0; }
int DisplayServicesAmbientLightCompensationEnabled(unsigned cg_id, _Bool *enabled) {
    if (!enabled) return CG_ERR_ARG;
    (void)cg_id;
    *enabled = 0;
    return 0;
}
int DisplayServicesEnableAmbientLightCompensation(unsigned cg_id, _Bool enable) { (void)cg_id; return enable ? CG_ERR_NOT_IMPL : 0; }
int DisplayServicesResetAmbientLight(unsigned cg_id, unsigned other) { (void)cg_id; (void)other; return 0; }   /* nada a zerar */
int DisplayServicesResetAmbientLightAll(void) { return 0; }
int DisplayServicesRegisterForAmbientLightCompensationNotifications(unsigned cg_id, const void *observer, ds_callback_t cb) {
    return add_obs(alc_obs, cg_id, observer, cb);
}
int DisplayServicesUnregisterForAmbientLightCompensationNotifications(unsigned cg_id, const void *observer) {
    return del_obs(alc_obs, cg_id, observer);
}
