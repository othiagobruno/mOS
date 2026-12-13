/*
 * mOS libSystem — CoreBrightness.framework (privado): CBBlueLightClient (Night Shift) e CBTrueToneClient (True Tone).
 *
 * O mOS não tem Night Shift nem True Tone: o compositor não aplica filtro de temperatura de cor e não há sensor de
 * cor ambiente. As duas classes respondem como o macOS numa máquina sem o recurso:
 *   +[CBBlueLightClient supportsBlueLightReduction] = NO; getBlueLightStatus:, getStrength: e getCCT: devolvem NO
 *   sem escrever no ponteiro (a struct StatusData muda de tamanho entre versões do macOS: escrever nela às cegas
 *   estouraria a do app); setEnabled:, setMode:, setSchedule:, setStrength:commit:, setCCT:commit: = NO.
 *   CBTrueToneClient: supported/available/enabled = NO, setEnabled: = NO.
 * O bloco de setStatusNotificationBlock: fica guardado (copiado) e nunca é chamado, porque o estado nunca muda.
 */
#include "foundation.h"

void _Block_release(const void *b);

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n); cx_class_t n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(CBBlueLightClient) CLS(CBTrueToneClient)

typedef struct { cx_class_t *isa; void *block; } cbc_t;

static BOOL no0(id s, SEL c) { (void)s; (void)c; return NO; }
static BOOL no1(id s, SEL c, u64 a) { (void)s; (void)c; (void)a; return NO; }
static BOOL no_ptr(id s, SEL c, void *p) { (void)s; (void)c; (void)p; return NO; }
static BOOL no_float_commit(id s, SEL c, float v, BOOL commit) { (void)s; (void)c; (void)v; (void)commit; return NO; }
static BOOL cls_no(id k, SEL c) { (void)k; (void)c; return NO; }
static void set_block(id s, SEL c, void *b) {
    (void)c;
    cbc_t *o = (cbc_t *)s;
    void *nb = b ? _Block_copy(b) : 0;
    if (o->block) _Block_release(o->block);
    o->block = nb;
}
static void cb_dealloc(id s, SEL c) {
    cbc_t *o = (cbc_t *)s;
    if (o->block) _Block_release(o->block);
    o->block = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

void cx_corebrightness_init(void) {
    if (cx_class_named("CBBlueLightClient")) return;
    cx_class_t *obj = cx_class_named("NSObject");
    cx_define_class(&CBBlueLightClient_c, &CBBlueLightClient_m, "CBBlueLightClient", obj, (u32)(sizeof(cbc_t) - 8));
    cx_class_t *k = &CBBlueLightClient_c;
    cx_add_cmethod(k, "supportsBlueLightReduction", cls_no);
    cx_add_method(k, "supportsBlueLightReduction", no0);
    cx_add_method(k, "getBlueLightStatus:", no_ptr); cx_add_method(k, "getStrength:", no_ptr); cx_add_method(k, "getCCT:", no_ptr);
    cx_add_method(k, "getCCTRange:", no_ptr);
    cx_add_method(k, "setEnabled:", no1); cx_add_method(k, "setActive:", no1); cx_add_method(k, "setMode:", no1);
    cx_add_method(k, "setSchedule:", no_ptr);
    cx_add_method(k, "setStrength:commit:", no_float_commit); cx_add_method(k, "setCCT:commit:", no_float_commit);
    cx_add_method(k, "setStatusNotificationBlock:", set_block); cx_add_method(k, "dealloc", cb_dealloc);

    cx_define_class(&CBTrueToneClient_c, &CBTrueToneClient_m, "CBTrueToneClient", obj, (u32)(sizeof(cbc_t) - 8));
    k = &CBTrueToneClient_c;
    cx_add_method(k, "supported", no0); cx_add_method(k, "isSupported", no0);
    cx_add_method(k, "available", no0); cx_add_method(k, "isAvailable", no0);
    cx_add_method(k, "enabled", no0); cx_add_method(k, "isEnabled", no0);
    cx_add_method(k, "setEnabled:", no1);
    cx_add_method(k, "setStatusNotificationBlock:", set_block); cx_add_method(k, "dealloc", cb_dealloc);
}
