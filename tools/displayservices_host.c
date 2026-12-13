/*
 * Teste de host do userland/libsystem/displayservices.c: brilho por DDC/CI (MOS_GPU_DISPLAY_BRIGHTNESS), os avisos
 * de mudança de brilho e a compensação de luz ambiente (que o mOS não tem). O kernel e o CoreFoundation são falsos:
 * mos_gpu_op faz o papel de um monitor com VCP 0x10 de 0 a 100, e o CF guarda só o que o teste confere.
 *
 *   cc -O1 -Wall -Wno-incompatible-library-redeclaration -I userland/libsystem tools/displayservices_host.c \
 *      userland/libsystem/displayservices.c -o /tmp/displayservices_host && /tmp/displayservices_host
 */
#include "gpucall.h"     /* antes dos cabeçalhos do host: o sys.h do libSystem define os tipos */
int printf(const char *f, ...);
int snprintf(char *b, unsigned long n, const char *f, ...);
void *calloc(unsigned long n, unsigned long s);
char *strdup(const char *s);
int strcmp(const char *a, const char *b);

typedef void *id;
static int falhas, oks;
#define CHECK(c, ...) do { if (c) oks++; else { falhas++; printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- monitor falso: display 1 responde, os outros não */
static unsigned brilho = 40, brilho_max = 100, escritas;
int mos_gpu_op(unsigned op, void *st, unsigned n) {
    (void)n;
    mos_gpu_display_t *d = st;
    if (d->index != 0) return -MOS_ENOENT;
    if (op == MOS_GPU_DISPLAY_BRIGHTNESS) {
        if (d->flags & MOS_GPU_DISPLAY_SET) { brilho = d->brightness; escritas++; }
        d->brightness = brilho; d->brightness_max = brilho_max;
        return 0;
    }
    return -MOS_ENOENT;
}

/* ---- CF mínimo: string = cópia do texto, número = float, dicionário = uma chave "value" */
typedef struct { int tipo; char *s; float f; id val; } cfo_t;
const char kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;
id CFDictionaryCreateMutable(void *a, long c, const void *k, const void *v) { (void)a; (void)c; (void)k; (void)v; cfo_t *o = calloc(1, sizeof *o); o->tipo = 3; return o; }
void CFDictionarySetValue(id d, const void *k, const void *v) { (void)k; ((cfo_t *)d)->val = (id)v; ((cfo_t *)v)->tipo |= 0x100; }
id CFNumberCreate(void *a, long t, const void *p) { (void)a; cfo_t *o = calloc(1, sizeof *o); o->tipo = 2; o->f = t == 5 ? *(const float *)p : (float)*(const int *)p; return o; }
id CFDataCreate(void *a, const unsigned char *b, long n) { (void)a; (void)b; (void)n; cfo_t *o = calloc(1, sizeof *o); o->tipo = 4; return o; }
id CFStringCreateWithCString(void *a, const char *s, unsigned e) { (void)a; (void)e; cfo_t *o = calloc(1, sizeof *o); o->tipo = 1; o->s = strdup(s); return o; }
void CFRelease(id o) { (void)o; }   /* o teste não confere vazamento */

int DisplayServicesGetBrightness(unsigned, float *);
int DisplayServicesSetBrightness(unsigned, float);
_Bool DisplayServicesCanChangeBrightness(unsigned);
int DisplayServicesBrightnessChanged(unsigned, double);
typedef void (*cb_t)(void *, const void *, id, const void *, id);
int DisplayServicesRegisterForBrightnessChangeNotifications(unsigned, const void *, cb_t);
int DisplayServicesUnregisterForBrightnessChangeNotifications(unsigned, const void *);
_Bool DisplayServicesHasAmbientLightCompensation(unsigned);
int DisplayServicesAmbientLightCompensationEnabled(unsigned, _Bool *);
int DisplayServicesEnableAmbientLightCompensation(unsigned, _Bool);
int DisplayServicesRegisterForAmbientLightCompensationNotifications(unsigned, const void *, cb_t);
int DisplayServicesUnregisterForAmbientLightCompensationNotifications(unsigned, const void *);

static int avisos;
static float ultimo;
static const void *ultimo_obs;
static unsigned long ultimo_disp;
static char ultimo_nome[96];
static void cb(void *centro, const void *obs, id nome, const void *obj, id info) {
    (void)centro;
    avisos++;
    ultimo_obs = obs;
    ultimo_disp = (unsigned long)obj;
    snprintf(ultimo_nome, sizeof ultimo_nome, "%s", ((cfo_t *)nome)->s);
    cfo_t *v = ((cfo_t *)info)->val;
    ultimo = v ? v->f : -1;
}

int main(void) {
    float v = -1;
    CHECK(DisplayServicesGetBrightness(1, &v) == 0 && v > 0.399f && v < 0.401f, "leitura 40/100 = %f", v);
    CHECK(DisplayServicesGetBrightness(2, &v) == 1000, "display sem DDC dá kCGErrorFailure");
    CHECK(DisplayServicesGetBrightness(0, &v) == 1001, "display 0 dá kCGErrorIllegalArgument");
    CHECK(DisplayServicesCanChangeBrightness(1) && !DisplayServicesCanChangeBrightness(2), "CanChange só no monitor DDC");

    int obs1 = 1, obs2 = 2;
    CHECK(DisplayServicesRegisterForBrightnessChangeNotifications(1, &obs1, cb) == 0, "registro 1");
    CHECK(DisplayServicesRegisterForBrightnessChangeNotifications(1, &obs1, cb) == 0, "registro repetido não duplica");
    CHECK(DisplayServicesRegisterForBrightnessChangeNotifications(2, &obs2, cb) == 0, "registro em outro display");
    CHECK(DisplayServicesRegisterForBrightnessChangeNotifications(1, &obs2, 0) == 1001, "callback nulo recusado");

    CHECK(DisplayServicesSetBrightness(1, 0.75f) == 0 && brilho == 75, "escrita 0,75 -> VCP 75 (%u)", brilho);
    CHECK(avisos == 1 && ultimo_obs == &obs1 && ultimo_disp == 1, "um aviso, só para o observador do display 1 (%d)", avisos);
    CHECK(ultimo > 0.749f && ultimo < 0.751f, "userInfo value = 0,75 (%f)", ultimo);
    CHECK(!strcmp(ultimo_nome, "com.apple.DisplayServices.BrightnessChanged"), "nome do aviso");
    CHECK(DisplayServicesSetBrightness(1, 2.0f) == 0 && brilho == 100, "acima de 1 vira o máximo");
    CHECK(DisplayServicesSetBrightness(1, -1.0f) == 0 && brilho == 0, "abaixo de 0 vira 0");
    CHECK(avisos == 3, "cada escrita avisa (%d)", avisos);
    unsigned e0 = escritas;
    CHECK(DisplayServicesSetBrightness(2, 0.5f) == 1000 && escritas == e0, "display sem DDC: erro e nada escrito");
    CHECK(avisos == 3, "escrita que falhou não avisa");
    CHECK(DisplayServicesBrightnessChanged(2, 0.25) == 0 && avisos == 4 && ultimo_obs == &obs2, "BrightnessChanged avisa o display 2");
    CHECK(DisplayServicesUnregisterForBrightnessChangeNotifications(1, &obs1) == 0, "tirar o registro");
    CHECK(DisplayServicesSetBrightness(1, 0.5f) == 0 && avisos == 4, "sem registro, sem aviso");
    CHECK(DisplayServicesUnregisterForBrightnessChangeNotifications(1, &obs1) == 0, "tirar de novo não é erro");

    _Bool en = 1;
    CHECK(!DisplayServicesHasAmbientLightCompensation(1), "sem sensor de luz");
    CHECK(DisplayServicesAmbientLightCompensationEnabled(1, &en) == 0 && !en, "compensação desligada");
    CHECK(DisplayServicesAmbientLightCompensationEnabled(1, 0) == 1001, "ponteiro nulo recusado");
    CHECK(DisplayServicesEnableAmbientLightCompensation(1, 1) == 1006, "ligar: kCGErrorNotImplemented");
    CHECK(DisplayServicesEnableAmbientLightCompensation(1, 0) == 0, "desligar: ok");
    CHECK(DisplayServicesRegisterForAmbientLightCompensationNotifications(1, &obs1, cb) == 0 &&
          DisplayServicesUnregisterForAmbientLightCompensationNotifications(1, &obs1) == 0, "observador da luz ambiente");

    printf("displayservices_host: %d/%d\n", oks, oks + falhas);
    return falhas != 0;
}
