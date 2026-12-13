/*
 * mOS libSystem — IOBluetooth.framework: IOBluetoothDevicePair.
 *
 * O pareamento no mOS é feito pelo kernel (kernel/bt/ble.c: teclado e mouse BLE, Just Works e passkey; o A2DP pareia
 * pelo Ajustes) e não há syscall para um app pedir o pareamento de um aparelho clássico. O objeto guarda device e
 * delegate (fraco, como no macOS) e -start devolve kIOReturnUnsupported sem chamar o delegate: o app vê na hora que o
 * pareamento não começou. -stop, -replyPINCode:PINCode: e -replyUserConfirmation: não têm o que fazer.
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n); cx_class_t n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(IOBluetoothDevicePair)

#define kIOReturnUnsupported ((int)0xe00002c7)

typedef struct { cx_class_t *isa; id device, delegate; } btpair_t;
#define BP(o) ((btpair_t *)(o))

static id bp_device(id s, SEL c) { (void)c; return BP(s)->device; }
static void bp_set_device(id s, SEL c, id d) {
    (void)c;
    id old = BP(s)->device;
    BP(s)->device = d ? objc_retain(d) : 0;
    if (old) objc_release(old);
}
static id bp_pair_with(id k, SEL c, id d) {
    (void)c;
    id o = MSG0(id, cx_alloc_instance((cx_class_t *)k), "init");
    if (o) bp_set_device(o, 0, d);
    return o ? objc_autorelease(o) : 0;
}
static id bp_delegate(id s, SEL c) { (void)c; return BP(s)->delegate; }
static void bp_set_delegate(id s, SEL c, id d) { (void)c; BP(s)->delegate = d; }
static int bp_start(id s, SEL c) { (void)s; (void)c; return kIOReturnUnsupported; }
static void bp_stop(id s, SEL c) { (void)s; (void)c; }
static void bp_reply_pin(id s, SEL c, u64 n, const void *pin) { (void)s; (void)c; (void)n; (void)pin; }
static void bp_reply_confirm(id s, SEL c, BOOL r) { (void)s; (void)c; (void)r; }
static void bp_dealloc(id s, SEL c) {
    if (BP(s)->device) objc_release(BP(s)->device);
    BP(s)->device = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

void cx_iobluetooth_init(void) {
    if (cx_class_named("IOBluetoothDevicePair")) return;
    cx_define_class(&IOBluetoothDevicePair_c, &IOBluetoothDevicePair_m, "IOBluetoothDevicePair", cx_class_named("NSObject"),
                    (u32)(sizeof(btpair_t) - 8));
    cx_class_t *k = &IOBluetoothDevicePair_c;
    cx_add_cmethod(k, "pairWithDevice:", bp_pair_with);
    cx_add_method(k, "device", bp_device); cx_add_method(k, "setDevice:", bp_set_device);
    cx_add_method(k, "delegate", bp_delegate); cx_add_method(k, "setDelegate:", bp_set_delegate);
    cx_add_method(k, "start", bp_start); cx_add_method(k, "stop", bp_stop);
    cx_add_method(k, "replyPINCode:PINCode:", bp_reply_pin); cx_add_method(k, "replyUserConfirmation:", bp_reply_confirm);
    cx_add_method(k, "dealloc", bp_dealloc);
}
