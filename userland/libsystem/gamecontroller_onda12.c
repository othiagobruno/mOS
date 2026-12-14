/*
 * mOS libSystem — GameController, onda 12: o que os headers públicos do SDK declaram e o gamecontroller.c não tinha.
 *
 *  - GCKeyCode*: os códigos de tecla (uso HID da página de teclado, os valores que o framework do macOS guarda neles).
 *  - GCPoint2Zero e NSStringFromGCPoint2 ("{x, y}" com %g, como no macOS); os nomes compostos GCInputArcadeButtonName,
 *    GCInputBackLeftButton e GCInputBackRightButton ("Arcade Button r, c", "Back Left Button n"...).
 *  - As funções de snapshot (GC*SnapshotData*FromNSData / NSDataFromGC*): as mesmas regras do framework do macOS,
 *    medidas nele: a versão gravada não é conferida; o tamanho do cabeçalho tem de caber na estrutura (no GCGamepad,
 *    tem de ser pelo menos o da estrutura), o que passa do tamanho é zerado e só se copiam os bytes que o NSData tem. Na
 *    volta, uma versão 0 vira a versão atual com o sizeof da estrutura; qualquer outra fica como veio.
 *  - GCExtendedGamepadSnapshot, GCMicroGamepadSnapshot, GCGamepad e GCGamepadSnapshot: perfis de verdade (os mesmos
 *    elementos e handlers dos perfis do gamecontroller.c, montados por +[GCController controllerWith...Gamepad]) que
 *    guardam o snapshotData e aplicam o estado gravado nele aos elementos. GCDirectionalGamepad e GCDeviceCursor são
 *    as subclasses sem API própria. GCDualSenseAdaptiveTrigger: os gatilhos do GCDualSenseGamepad passam a ser desta
 *    classe; o modo pedido fica registrado e o status sai da posição do gatilho contra os parâmetros do efeito (o
 *    driver do kernel não manda os efeitos de resistência ao controle).
 *  - GCMotion (sem sensores: o GCController do mOS não tem motion; os setters só valem num controle snapshot, como no
 *    macOS), GCEventViewController, GCControllerHomeButtonSettingsManager (as respostas de um Mac sem ajustes de botão
 *    Home para o app), GCPhysicalInputElementCollection, GCControllerInputState/GCControllerLiveInput,
 *    GCRacingWheel/GCRacingWheelInput(State), GCSteeringWheelElement e GCGearShifterElement (nenhum volante ligado:
 *    connectedRacingWheels vazio).
 *
 * Gancho: cx_gamecontroller_onda12_init(), chamado depois de cx_gamecontroller_init() (as superclasses vêm de lá).
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id cx_str(const char *s);
const char *cx_cstr(id s);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int snprintf(char *b, size_t n, const char *fmt, ...);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
cx_class_t *object_setClass(id o, cx_class_t *c);
void cx_gamecontroller_init(void);
void *dispatch_get_main_queue(void);

typedef struct { void *isa; int flags, reserved; void *invoke; } gc12_blk_t;
#define ASSOC_RETAIN 1   /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */

static id cls(const char *n) { return (id)cx_class_named(n); }
static id ret(id o) { return o ? objc_retain(o) : 0; }
static void setobj(id *slot, id v) { if (*slot == v) return; if (v) objc_retain(v); if (*slot) objc_release(*slot); *slot = v; }
static void setblk(void **slot, void *b) { void *n = b ? _Block_copy(b) : 0; if (*slot) _Block_release(*slot); *slot = n; }
static float fget(id o, const char *sel) { return o ? ((float (*)(id, SEL))objc_msgSend)(o, sel_registerName(sel)) : 0; }
static void fset(id o, const char *sel, float v) { if (o) ((void (*)(id, SEL, float))objc_msgSend)(o, sel_registerName(sel), v); }
static void fset2(id o, const char *sel, float a, float b) { if (o) ((void (*)(id, SEL, float, float))objc_msgSend)(o, sel_registerName(sel), a, b); }
static id oget(id o, const char *sel) { return o ? MSG0(id, o, sel) : 0; }
static id nsdata(const void *p, u64 n) { return MSG(id, cls("NSData"), "dataWithBytes:length:", p, n); }
static id mdict(void) { return MSG0(id, cls("NSMutableDictionary"), "dictionary"); }
static id error_with(const char *domain, i64 code, const char *msg) {
    id info = mdict();
    MSG(void, info, "setObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str(domain), code, info);
}

/* ================================================================ GCKeyCode (GCKeyCodes.h: CFIndex) */
const long GCKeyCodeApplication = 101, GCKeyCodeBackslash = 49, GCKeyCodeCapsLock = 57, GCKeyCodeCloseBracket = 48, GCKeyCodeComma = 54;
const long GCKeyCodeDeleteForward = 76, GCKeyCodeDeleteOrBackspace = 42, GCKeyCodeDownArrow = 81, GCKeyCodeEight = 37, GCKeyCodeEnd = 77;
const long GCKeyCodeEqualSign = 46, GCKeyCodeEscape = 41, GCKeyCodeF1 = 58, GCKeyCodeF10 = 67, GCKeyCodeF11 = 68;
const long GCKeyCodeF12 = 69, GCKeyCodeF13 = 104, GCKeyCodeF14 = 105, GCKeyCodeF15 = 106, GCKeyCodeF16 = 107;
const long GCKeyCodeF17 = 108, GCKeyCodeF18 = 109, GCKeyCodeF19 = 110, GCKeyCodeF2 = 59, GCKeyCodeF20 = 111;
const long GCKeyCodeF3 = 60, GCKeyCodeF4 = 61, GCKeyCodeF5 = 62, GCKeyCodeF6 = 63, GCKeyCodeF7 = 64;
const long GCKeyCodeF8 = 65, GCKeyCodeF9 = 66, GCKeyCodeFive = 34, GCKeyCodeFour = 33, GCKeyCodeGraveAccentAndTilde = 53;
const long GCKeyCodeHome = 74, GCKeyCodeHyphen = 45, GCKeyCodeInsert = 73, GCKeyCodeInternational1 = 135, GCKeyCodeInternational2 = 136;
const long GCKeyCodeInternational3 = 137, GCKeyCodeInternational4 = 138, GCKeyCodeInternational5 = 139, GCKeyCodeInternational6 = 140, GCKeyCodeInternational7 = 141;
const long GCKeyCodeInternational8 = 142, GCKeyCodeInternational9 = 143, GCKeyCodeKeyA = 4, GCKeyCodeKeyB = 5, GCKeyCodeKeyC = 6;
const long GCKeyCodeKeyD = 7, GCKeyCodeKeyE = 8, GCKeyCodeKeyF = 9, GCKeyCodeKeyG = 10, GCKeyCodeKeyH = 11;
const long GCKeyCodeKeyI = 12, GCKeyCodeKeyJ = 13, GCKeyCodeKeyK = 14, GCKeyCodeKeyL = 15, GCKeyCodeKeyM = 16;
const long GCKeyCodeKeyN = 17, GCKeyCodeKeyO = 18, GCKeyCodeKeyP = 19, GCKeyCodeKeyQ = 20, GCKeyCodeKeyR = 21;
const long GCKeyCodeKeyS = 22, GCKeyCodeKeyT = 23, GCKeyCodeKeyU = 24, GCKeyCodeKeyV = 25, GCKeyCodeKeyW = 26;
const long GCKeyCodeKeyX = 27, GCKeyCodeKeyY = 28, GCKeyCodeKeyZ = 29, GCKeyCodeKeypad0 = 98, GCKeyCodeKeypad1 = 89;
const long GCKeyCodeKeypad2 = 90, GCKeyCodeKeypad3 = 91, GCKeyCodeKeypad4 = 92, GCKeyCodeKeypad5 = 93, GCKeyCodeKeypad6 = 94;
const long GCKeyCodeKeypad7 = 95, GCKeyCodeKeypad8 = 96, GCKeyCodeKeypad9 = 97, GCKeyCodeKeypadAsterisk = 85, GCKeyCodeKeypadEnter = 88;
const long GCKeyCodeKeypadEqualSign = 103, GCKeyCodeKeypadHyphen = 86, GCKeyCodeKeypadNumLock = 83, GCKeyCodeKeypadPeriod = 99, GCKeyCodeKeypadPlus = 87;
const long GCKeyCodeKeypadSlash = 84, GCKeyCodeLANG1 = 144, GCKeyCodeLANG2 = 145, GCKeyCodeLANG3 = 146, GCKeyCodeLANG4 = 147;
const long GCKeyCodeLANG5 = 148, GCKeyCodeLANG6 = 149, GCKeyCodeLANG7 = 150, GCKeyCodeLANG8 = 151, GCKeyCodeLANG9 = 152;
const long GCKeyCodeLeftAlt = 226, GCKeyCodeLeftArrow = 80, GCKeyCodeLeftControl = 224, GCKeyCodeLeftGUI = 227, GCKeyCodeLeftShift = 225;
const long GCKeyCodeNine = 38, GCKeyCodeNonUSBackslash = 100, GCKeyCodeNonUSPound = 50, GCKeyCodeOne = 30, GCKeyCodeOpenBracket = 47;
const long GCKeyCodePageDown = 78, GCKeyCodePageUp = 75, GCKeyCodePause = 72, GCKeyCodePeriod = 55, GCKeyCodePower = 102;
const long GCKeyCodePrintScreen = 70, GCKeyCodeQuote = 52, GCKeyCodeReturnOrEnter = 40, GCKeyCodeRightAlt = 230, GCKeyCodeRightArrow = 79;
const long GCKeyCodeRightControl = 228, GCKeyCodeRightGUI = 231, GCKeyCodeRightShift = 229, GCKeyCodeScrollLock = 71, GCKeyCodeSemicolon = 51;
const long GCKeyCodeSeven = 36, GCKeyCodeSix = 35, GCKeyCodeSlash = 56, GCKeyCodeSpacebar = 44, GCKeyCodeTab = 43;
const long GCKeyCodeThree = 32, GCKeyCodeTwo = 31, GCKeyCodeUpArrow = 82, GCKeyCodeZero = 39;

/* ================================================================ GCTypes.h e GCInputNames.h */
typedef struct { float x, y; } gc12_point2_t;
const gc12_point2_t GCPoint2Zero = {0, 0};
id NSStringFromGCPoint2(gc12_point2_t p) {
    char b[96];
    snprintf(b, sizeof b, "{%g, %g}", (double)p.x, (double)p.y);
    return cx_str(b);
}
id GCInputArcadeButtonName(long row, long column) {
    char b[80];
    snprintf(b, sizeof b, "Arcade Button %ld, %ld", row, column);
    return cx_str(b);
}
id GCInputBackLeftButton(long position) {
    char b[64];
    snprintf(b, sizeof b, "Back Left Button %ld", position);
    return cx_str(b);
}
id GCInputBackRightButton(long position) {
    char b[64];
    snprintf(b, sizeof b, "Back Right Button %ld", position);
    return cx_str(b);
}

/* ================================================================ snapshots: estruturas e funções */
#pragma pack(push, 1)
typedef struct {
    u16 version, size;
    float dpadX, dpadY, buttonA, buttonB, buttonX, buttonY, leftShoulder, rightShoulder;
    float leftThumbstickX, leftThumbstickY, rightThumbstickX, rightThumbstickY, leftTrigger, rightTrigger;
    BOOL supportsClickableThumbsticks, leftThumbstickButton, rightThumbstickButton;
} gc12_ext_t;                                   /* GCExtendedGamepadSnapshotData (63 bytes); os 60 primeiros = V100 */
typedef struct { u16 version, size; float dpadX, dpadY, buttonA, buttonX; } gc12_micro_t;   /* 20 bytes */
typedef struct { u16 version, size; float dpadX, dpadY, buttonA, buttonB, buttonX, buttonY, leftShoulder, rightShoulder; } gc12_gp_t;   /* 36 */
#pragma pack(pop)
#define GC12_EXT_V100 60u
const long GCCurrentMicroGamepadSnapshotDataVersion = 0x0100;

/* leitura no estilo do framework: tamanho do cabeçalho <= max, zera o resto, copia o que o NSData tem */
static BOOL snap_read(void *dst, u32 max, id data) {
    if (!dst || !data) return NO;
    u64 len = MSG0(u64, data, "length");
    const u8 *b = MSG0(const u8 *, data, "bytes");
    if (len < 4 || !b) return NO;
    u32 size = (u32)b[2] | (u32)b[3] << 8;
    if (size > max) return NO;
    memset((u8 *)dst + size, 0, max - size);
    memcpy(dst, b, len < size ? len : size);
    return YES;
}
static id snap_write(const void *src, u32 n, u16 current) {
    if (!src) return 0;
    u8 tmp[64];
    memcpy(tmp, src, n);
    if (!(tmp[0] | tmp[1])) { tmp[0] = current & 0xff; tmp[1] = current >> 8; tmp[2] = n & 0xff; tmp[3] = n >> 8; }
    return nsdata(tmp, n);
}
BOOL GCExtendedGamepadSnapshotDataFromNSData(gc12_ext_t *s, id data) { return snap_read(s, sizeof(gc12_ext_t), data); }
BOOL GCExtendedGamepadSnapShotDataV100FromNSData(void *s, id data) { return snap_read(s, GC12_EXT_V100, data); }
BOOL GCMicroGamepadSnapshotDataFromNSData(gc12_micro_t *s, id data) { return snap_read(s, sizeof(gc12_micro_t), data); }
BOOL GCMicroGamepadSnapShotDataV100FromNSData(gc12_micro_t *s, id data) { return snap_read(s, sizeof(gc12_micro_t), data); }
/* GCGamepad: o cabeçalho tem de anunciar pelo menos a estrutura inteira, e os 36 bytes têm de estar no NSData */
BOOL GCGamepadSnapShotDataV100FromNSData(gc12_gp_t *s, id data) {
    if (!s || !data) return NO;
    u64 len = MSG0(u64, data, "length");
    const u8 *b = MSG0(const u8 *, data, "bytes");
    if (len < sizeof(gc12_gp_t) || !b) return NO;
    u32 size = (u32)b[2] | (u32)b[3] << 8;
    if (size < sizeof(gc12_gp_t)) return NO;
    memcpy(s, b, sizeof(gc12_gp_t));
    return YES;
}
id NSDataFromGCExtendedGamepadSnapshotData(const gc12_ext_t *s) { return snap_write(s, sizeof(gc12_ext_t), 0x0101); }
id NSDataFromGCExtendedGamepadSnapShotDataV100(const void *s) { return snap_write(s, GC12_EXT_V100, 0x0100); }
id NSDataFromGCMicroGamepadSnapshotData(const gc12_micro_t *s) { return snap_write(s, sizeof(gc12_micro_t), 0x0100); }
id NSDataFromGCMicroGamepadSnapShotDataV100(const gc12_micro_t *s) { return snap_write(s, sizeof(gc12_micro_t), 0x0100); }
id NSDataFromGCGamepadSnapShotDataV100(const gc12_gp_t *s) { return snap_write(s, sizeof(gc12_gp_t), 0x0100); }

/* ================================================================ perfis snapshot */
cx_class_t GCExtendedGamepadSnapshot_c __asm__("OBJC_CLASS_$_GCExtendedGamepadSnapshot"), GCExtendedGamepadSnapshot_m __asm__("OBJC_METACLASS_$_GCExtendedGamepadSnapshot");
cx_class_t GCMicroGamepadSnapshot_c __asm__("OBJC_CLASS_$_GCMicroGamepadSnapshot"), GCMicroGamepadSnapshot_m __asm__("OBJC_METACLASS_$_GCMicroGamepadSnapshot");
cx_class_t GCGamepad_c __asm__("OBJC_CLASS_$_GCGamepad"), GCGamepad_m __asm__("OBJC_METACLASS_$_GCGamepad");
cx_class_t GCGamepadSnapshot_c __asm__("OBJC_CLASS_$_GCGamepadSnapshot"), GCGamepadSnapshot_m __asm__("OBJC_METACLASS_$_GCGamepadSnapshot");
cx_class_t GCDirectionalGamepad_c __asm__("OBJC_CLASS_$_GCDirectionalGamepad"), GCDirectionalGamepad_m __asm__("OBJC_METACLASS_$_GCDirectionalGamepad");
cx_class_t GCDeviceCursor_c __asm__("OBJC_CLASS_$_GCDeviceCursor"), GCDeviceCursor_m __asm__("OBJC_METACLASS_$_GCDeviceCursor");
static char K_CTL_INTERNO, K_CTL_PUBLICO, K_DADOS;

/* um perfil de verdade do gamecontroller.c (do controle virtual de +controllerWith...), com a classe trocada: as
 * subclasses não acrescentam ivars, então o objeto tem o tamanho certo; o controle virtual fica preso ao perfil */
static id perfil_de(const char *fabrica, const char *perfil, cx_class_t *k, id ctl_publico) {
    id ctl = MSG0(id, cls("GCController"), fabrica);
    id p = ctl ? MSG0(id, ctl, perfil) : 0;
    if (!p) return 0;
    objc_retain(p);
    object_setClass(p, k);
    objc_setAssociatedObject(p, &K_CTL_INTERNO, ctl, ASSOC_RETAIN);
    if (ctl_publico) objc_setAssociatedObject(p, &K_CTL_PUBLICO, ctl_publico, ASSOC_RETAIN);
    return p;
}
static id snap_controller(id s, SEL c) { (void)c; return objc_getAssociatedObject(s, &K_CTL_PUBLICO); }
static id snap_data(id s, SEL c) { (void)c; return objc_getAssociatedObject(s, &K_DADOS); }

/* ---- GCExtendedGamepadSnapshot */
static void ext_aplica(id s, const gc12_ext_t *d) {
    fset2(oget(s, "dpad"), "setValueForXAxis:yAxis:", d->dpadX, d->dpadY);
    fset(oget(s, "buttonA"), "setValue:", d->buttonA); fset(oget(s, "buttonB"), "setValue:", d->buttonB);
    fset(oget(s, "buttonX"), "setValue:", d->buttonX); fset(oget(s, "buttonY"), "setValue:", d->buttonY);
    fset(oget(s, "leftShoulder"), "setValue:", d->leftShoulder); fset(oget(s, "rightShoulder"), "setValue:", d->rightShoulder);
    fset2(oget(s, "leftThumbstick"), "setValueForXAxis:yAxis:", d->leftThumbstickX, d->leftThumbstickY);
    fset2(oget(s, "rightThumbstick"), "setValueForXAxis:yAxis:", d->rightThumbstickX, d->rightThumbstickY);
    fset(oget(s, "leftTrigger"), "setValue:", d->leftTrigger); fset(oget(s, "rightTrigger"), "setValue:", d->rightTrigger);
    if (d->supportsClickableThumbsticks) {
        fset(oget(s, "leftThumbstickButton"), "setValue:", d->leftThumbstickButton ? 1.0f : 0.0f);
        fset(oget(s, "rightThumbstickButton"), "setValue:", d->rightThumbstickButton ? 1.0f : 0.0f);
    }
}
static void ext_set_data(id s, SEL c, id data) {
    (void)c;
    id copia = data ? MSG0(id, data, "copy") : 0;
    objc_setAssociatedObject(s, &K_DADOS, copia, ASSOC_RETAIN);
    if (copia) objc_release(copia);
    gc12_ext_t d;
    if (GCExtendedGamepadSnapshotDataFromNSData(&d, data)) ext_aplica(s, &d);
}
static id ext_nova(id self, id ctl, id data) {
    if (self) objc_release(self);              /* o objeto do +alloc sai: quem volta é o perfil montado */
    id p = perfil_de("controllerWithExtendedGamepad", "extendedGamepad", &GCExtendedGamepadSnapshot_c, ctl);
    if (!p) return 0;
    if (!data) { gc12_ext_t z; memset(&z, 0, sizeof z); data = NSDataFromGCExtendedGamepadSnapshotData(&z); }
    ext_set_data(p, 0, data);
    return p;
}
static id ext_init(id s, SEL c) { (void)c; return ext_nova(s, 0, 0); }
static id ext_init_data(id s, SEL c, id data) { (void)c; return ext_nova(s, 0, data); }
static id ext_init_ctl_data(id s, SEL c, id ctl, id data) { (void)c; return ext_nova(s, ctl, data); }

/* ---- GCMicroGamepadSnapshot */
static void micro_set_data(id s, SEL c, id data) {
    (void)c;
    id copia = data ? MSG0(id, data, "copy") : 0;
    objc_setAssociatedObject(s, &K_DADOS, copia, ASSOC_RETAIN);
    if (copia) objc_release(copia);
    gc12_micro_t d;
    if (!GCMicroGamepadSnapshotDataFromNSData(&d, data)) return;
    fset2(oget(s, "dpad"), "setValueForXAxis:yAxis:", d.dpadX, d.dpadY);
    fset(oget(s, "buttonA"), "setValue:", d.buttonA);
    fset(oget(s, "buttonX"), "setValue:", d.buttonX);
}
static id micro_nova(id self, id ctl, id data) {
    if (self) objc_release(self);
    id p = perfil_de("controllerWithMicroGamepad", "microGamepad", &GCMicroGamepadSnapshot_c, ctl);
    if (!p) return 0;
    if (!data) { gc12_micro_t z; memset(&z, 0, sizeof z); data = NSDataFromGCMicroGamepadSnapshotData(&z); }
    micro_set_data(p, 0, data);
    return p;
}
static id micro_init(id s, SEL c) { (void)c; return micro_nova(s, 0, 0); }
static id micro_init_data(id s, SEL c, id data) { (void)c; return micro_nova(s, 0, data); }
static id micro_init_ctl_data(id s, SEL c, id ctl, id data) { (void)c; return micro_nova(s, ctl, data); }

/* ---- GCGamepad (perfil padrão antigo: dpad, A/B/X/Y e ombros) e GCGamepadSnapshot */
static void gp_le(id s, gc12_gp_t *d) {
    memset(d, 0, sizeof *d);
    id dp = oget(s, "dpad");
    d->dpadX = fget(oget(dp, "xAxis"), "value"); d->dpadY = fget(oget(dp, "yAxis"), "value");
    d->buttonA = fget(oget(s, "buttonA"), "value"); d->buttonB = fget(oget(s, "buttonB"), "value");
    d->buttonX = fget(oget(s, "buttonX"), "value"); d->buttonY = fget(oget(s, "buttonY"), "value");
    d->leftShoulder = fget(oget(s, "leftShoulder"), "value"); d->rightShoulder = fget(oget(s, "rightShoulder"), "value");
}
static void gp_set_data(id s, SEL c, id data) {
    (void)c;
    id copia = data ? MSG0(id, data, "copy") : 0;
    objc_setAssociatedObject(s, &K_DADOS, copia, ASSOC_RETAIN);
    if (copia) objc_release(copia);
    gc12_gp_t d;
    if (!GCGamepadSnapShotDataV100FromNSData(&d, data)) return;
    fset2(oget(s, "dpad"), "setValueForXAxis:yAxis:", d.dpadX, d.dpadY);
    fset(oget(s, "buttonA"), "setValue:", d.buttonA); fset(oget(s, "buttonB"), "setValue:", d.buttonB);
    fset(oget(s, "buttonX"), "setValue:", d.buttonX); fset(oget(s, "buttonY"), "setValue:", d.buttonY);
    fset(oget(s, "leftShoulder"), "setValue:", d.leftShoulder); fset(oget(s, "rightShoulder"), "setValue:", d.rightShoulder);
}
/* o perfil estendido vira o padrão: saem dos dicionários os elementos que o GCGamepad não tem */
static void gp_poda(id p) {
    static const char *const fora[] = {"Left Trigger", "Right Trigger", "Left Thumbstick", "Right Thumbstick",
        "Left Thumbstick Button", "Right Thumbstick Button", "Button Menu", "Button Options", "Button Home", "Touchpad Button", 0};
    const char *const dic[] = {"buttons", "dpads", "elements"};
    for (int k = 0; k < 3; k++) {
        id d = oget(p, dic[k]);
        if (!d || !cx_responds(object_getClass(d), sel_registerName("removeObjectForKey:"))) continue;
        for (int i = 0; fora[i]; i++) MSG(void, d, "removeObjectForKey:", cx_str(fora[i]));
    }
}
static id gp_nova(id self, id ctl, id data) {
    if (self) objc_release(self);
    id p = perfil_de("controllerWithExtendedGamepad", "extendedGamepad", &GCGamepadSnapshot_c, ctl);
    if (!p) return 0;
    gp_poda(p);
    if (!data) { gc12_gp_t z; memset(&z, 0, sizeof z); data = NSDataFromGCGamepadSnapShotDataV100(&z); }
    gp_set_data(p, 0, data);
    return p;
}
static id gp_init(id s, SEL c) { (void)c; return gp_nova(s, 0, 0); }
static id gp_init_data(id s, SEL c, id data) { (void)c; return gp_nova(s, 0, data); }
static id gp_init_ctl_data(id s, SEL c, id ctl, id data) { (void)c; return gp_nova(s, ctl, data); }
/* -[GCGamepad saveSnapshot]: o estado de agora num GCGamepadSnapshot */
static id gp_save(id s, SEL c) {
    (void)c;
    gc12_gp_t d;
    gp_le(s, &d);
    id ctl = oget(s, "controller");
    id snap = cx_alloc_instance(&GCGamepadSnapshot_c);
    return objc_autorelease(gp_nova(snap, ctl, NSDataFromGCGamepadSnapShotDataV100(&d)));
}

/* ================================================================ GCDualSenseAdaptiveTrigger */
cx_class_t GCDualSenseAdaptiveTrigger_c __asm__("OBJC_CLASS_$_GCDualSenseAdaptiveTrigger"), GCDualSenseAdaptiveTrigger_m __asm__("OBJC_METACLASS_$_GCDualSenseAdaptiveTrigger");
enum { TM_OFF, TM_FEEDBACK, TM_WEAPON, TM_VIBRATION, TM_SLOPE };
typedef struct { float values[10]; } gc12_pos10_t;   /* PositionalAmplitudes / PositionalResistiveStrengths */
typedef struct { i64 mode; float inicio, fim, forca, forca_fim, amplitude, frequencia; gc12_pos10_t posicional; BOOL por_posicao; } gc12_trig_t;
static char K_TRIG;
static gc12_trig_t *trig_de(id s) {
    id d = objc_getAssociatedObject(s, &K_TRIG);
    if (!d) {
        d = MSG(id, cls("NSMutableData"), "dataWithLength:", (u64)sizeof(gc12_trig_t));
        objc_setAssociatedObject(s, &K_TRIG, d, ASSOC_RETAIN);
    }
    return MSG0(gc12_trig_t *, d, "mutableBytes");
}
static float trig_arm(id s, SEL c) { (void)c; return fget(s, "value"); }   /* o braço do gatilho acompanha o quanto está apertado */
static i64 trig_mode(id s, SEL c) { (void)c; return trig_de(s)->mode; }
/* o primeiro ponto com força/amplitude (0..9 → 0..1) faz as vezes da posição de início do efeito por posição */
static float trig_inicio_pos(const gc12_trig_t *t) {
    for (int i = 0; i < 10; i++) if (t->posicional.values[i] > 0) return i / 9.0f;
    return 2.0f;
}
static i64 trig_status(id s, SEL c) {
    (void)c;
    gc12_trig_t *t = trig_de(s);
    float v = fget(s, "value");
    float ini = t->por_posicao ? trig_inicio_pos(t) : t->inicio;
    switch (t->mode) {
    case TM_FEEDBACK: return v > ini ? 1 : 0;                                   /* FeedbackLoadApplied / NoLoad */
    case TM_WEAPON: return v <= t->inicio ? 2 : v < t->fim ? 3 : 4;             /* Ready / Firing / Fired */
    case TM_VIBRATION: return v > ini ? 6 : 5;                                  /* IsVibrating / NotVibrating */
    case TM_SLOPE: return v <= t->inicio ? 7 : v < t->fim ? 8 : 9;              /* Ready / ApplyingLoad / Finished */
    default: return -1;                                                         /* Unknown: sem efeito */
    }
}
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void trig_novo(id s, i64 mode) { gc12_trig_t *t = trig_de(s); memset(t, 0, sizeof *t); t->mode = mode; }
static void trig_off(id s, SEL c) { (void)c; trig_novo(s, TM_OFF); }
static void trig_feedback(id s, SEL c, float ini, float forca) {
    (void)c; trig_novo(s, TM_FEEDBACK); gc12_trig_t *t = trig_de(s); t->inicio = clamp01(ini); t->forca = clamp01(forca);
}
static void trig_feedback_pos(id s, SEL c, gc12_pos10_t p) {
    (void)c; trig_novo(s, TM_FEEDBACK); gc12_trig_t *t = trig_de(s); t->posicional = p; t->por_posicao = YES;
}
static void trig_weapon(id s, SEL c, float ini, float fim, float forca) {
    (void)c; trig_novo(s, TM_WEAPON); gc12_trig_t *t = trig_de(s); t->inicio = clamp01(ini); t->fim = clamp01(fim); t->forca = clamp01(forca);
}
static void trig_vibration(id s, SEL c, float ini, float amp, float freq) {
    (void)c; trig_novo(s, TM_VIBRATION); gc12_trig_t *t = trig_de(s); t->inicio = clamp01(ini); t->amplitude = clamp01(amp); t->frequencia = clamp01(freq);
}
static void trig_vibration_pos(id s, SEL c, gc12_pos10_t p, float freq) {
    (void)c; trig_novo(s, TM_VIBRATION); gc12_trig_t *t = trig_de(s); t->posicional = p; t->por_posicao = YES; t->frequencia = clamp01(freq);
}
static void trig_slope(id s, SEL c, float ini, float fim, float f0, float f1) {
    (void)c; trig_novo(s, TM_SLOPE); gc12_trig_t *t = trig_de(s);
    t->inicio = clamp01(ini); t->fim = clamp01(fim); t->forca = clamp01(f0); t->forca_fim = clamp01(f1);
}
/* -[GCDualSenseGamepad leftTrigger/rightTrigger]: o botão do perfil passa a ser um GCDualSenseAdaptiveTrigger (mesmo
 * tamanho, a classe só acrescenta métodos) */
static IMP g_lt_orig, g_rt_orig;
static id vira_adaptativo(id e) {
    if (e && object_getClass(e) != &GCDualSenseAdaptiveTrigger_c && cx_class_named("GCControllerButtonInput")
        && cx_is_subclass(object_getClass(e), cx_class_named("GCControllerButtonInput"))) object_setClass(e, &GCDualSenseAdaptiveTrigger_c);
    return e;
}
static id ds_lt(id s, SEL c) { return vira_adaptativo(g_lt_orig ? ((id (*)(id, SEL))g_lt_orig)(s, c) : 0); }
static id ds_rt(id s, SEL c) { return vira_adaptativo(g_rt_orig ? ((id (*)(id, SEL))g_rt_orig)(s, c) : 0); }

/* ================================================================ GCMotion */
cx_class_t GCMotion_c __asm__("OBJC_CLASS_$_GCMotion"), GCMotion_m __asm__("OBJC_METACLASS_$_GCMotion");
typedef struct { double x, y, z; } gc12_v3_t;
typedef struct { double x, y, z, w; } gc12_quat_t;
typedef struct {
    void *isa;
    id controller;                 /* fraca, como no header */
    void *value_h;
    BOOL ativos;
    gc12_v3_t gravidade, usuario, aceleracao, rotacao;
    gc12_quat_t atitude;
    BOOL separa;                   /* gravidade e aceleração do usuário vieram separadas */
} gcmotion_t;
#define MO(o) ((gcmotion_t *)(o))
static id mo_controller(id s, SEL c) { (void)c; return MO(s)->controller; }
static void *mo_value_h(id s, SEL c) { (void)c; return MO(s)->value_h; }
static void mo_set_value_h(id s, SEL c, void *b) { (void)c; setblk(&MO(s)->value_h, b); }
static BOOL mo_manual(id s, SEL c) { (void)s; (void)c; return NO; }
static BOOL mo_ativos(id s, SEL c) { (void)c; return MO(s)->ativos; }
static void mo_set_ativos(id s, SEL c, BOOL b) { (void)c; MO(s)->ativos = b; }
static BOOL mo_separa(id s, SEL c) { (void)c; return MO(s)->separa; }
static BOOL mo_no(id s, SEL c) { (void)s; (void)c; return NO; }
static gc12_v3_t mo_gravity(id s, SEL c) { (void)c; return MO(s)->gravidade; }
static gc12_v3_t mo_user(id s, SEL c) { (void)c; return MO(s)->usuario; }
static gc12_v3_t mo_accel(id s, SEL c) { (void)c; return MO(s)->aceleracao; }
static gc12_v3_t mo_rate(id s, SEL c) { (void)c; return MO(s)->rotacao; }
static gc12_quat_t mo_att(id s, SEL c) { (void)c; return MO(s)->atitude; }
/* "If the controller's snapshot flag is set to NO, this method has no effect." */
static BOOL mo_snapshot(id s) { id ctl = MO(s)->controller; return ctl && MSG0(BOOL, ctl, "isSnapshot"); }
static void mo_avisa(id s) { void *h = MO(s)->value_h; if (h) ((void (*)(void *, id))((gc12_blk_t *)h)->invoke)(h, s); }
static void mo_soma(gcmotion_t *m) {
    m->aceleracao.x = m->gravidade.x + m->usuario.x; m->aceleracao.y = m->gravidade.y + m->usuario.y; m->aceleracao.z = m->gravidade.z + m->usuario.z;
}
static void mo_set_gravity(id s, SEL c, gc12_v3_t v) { (void)c; if (!mo_snapshot(s)) return; MO(s)->gravidade = v; MO(s)->separa = YES; mo_soma(MO(s)); mo_avisa(s); }
static void mo_set_user(id s, SEL c, gc12_v3_t v) { (void)c; if (!mo_snapshot(s)) return; MO(s)->usuario = v; MO(s)->separa = YES; mo_soma(MO(s)); mo_avisa(s); }
static void mo_set_accel(id s, SEL c, gc12_v3_t v) {
    (void)c; if (!mo_snapshot(s)) return;
    gcmotion_t *m = MO(s);
    m->aceleracao = v; m->separa = NO;
    memset(&m->gravidade, 0, sizeof m->gravidade); m->usuario = v;
    mo_avisa(s);
}
static void mo_set_att(id s, SEL c, gc12_quat_t q) { (void)c; if (!mo_snapshot(s)) return; MO(s)->atitude = q; mo_avisa(s); }
static void mo_set_rate(id s, SEL c, gc12_v3_t v) { (void)c; if (!mo_snapshot(s)) return; MO(s)->rotacao = v; mo_avisa(s); }
static void mo_set_state(id s, SEL c, id outro) {
    (void)c;
    if (!mo_snapshot(s) || !outro || !cx_is_subclass(object_getClass(outro), &GCMotion_c)) return;
    gcmotion_t *a = MO(s), *b = MO(outro);
    a->gravidade = b->gravidade; a->usuario = b->usuario; a->aceleracao = b->aceleracao;
    a->rotacao = b->rotacao; a->atitude = b->atitude; a->separa = b->separa;
    mo_avisa(s);
}

/* ================================================================ GCEventViewController */
cx_class_t GCEventViewController_c __asm__("OBJC_CLASS_$_GCEventViewController"), GCEventViewController_m __asm__("OBJC_METACLASS_$_GCEventViewController");
static u32 g_evc_off;              /* deslocamento do BOOL acrescentado ao NSViewController */
static BOOL evc_get(id s, SEL c) { (void)c; return *((BOOL *)s + g_evc_off); }
static void evc_set(id s, SEL c, BOOL b) { (void)c; *((BOOL *)s + g_evc_off) = b; }

/* ================================================================ GCControllerHomeButtonSettingsManager */
cx_class_t GCControllerHomeButtonSettingsManager_c __asm__("OBJC_CLASS_$_GCControllerHomeButtonSettingsManager"), GCControllerHomeButtonSettingsManager_m __asm__("OBJC_METACLASS_$_GCControllerHomeButtonSettingsManager");
typedef struct { void *isa; id queue; void *changed_h; } gchome_t;
#define HOME(o) ((gchome_t *)(o))
#define HOME_DOMINIO "GCControllerHomeButtonSettings"
static id home_init_q(id s, SEL c, id q) { (void)c; setobj(&HOME(s)->queue, q); return s; }
static id home_init(id s, SEL c) { (void)c; return s; }
static void *home_h(id s, SEL c) { (void)c; return HOME(s)->changed_h; }
static void home_set_h(id s, SEL c, void *b) { (void)c; setblk(&HOME(s)->changed_h, b); }
/* o mOS não tem o painel de ajustes do botão Home do controle: o pedido falha com o erro do domínio */
static BOOL home_open(id s, SEL c, i64 atividade, id *err) {
    (void)s; (void)c; (void)atividade;
    if (err) *err = error_with(HOME_DOMINIO, 0, "Não foi possível abrir os ajustes do botão Home do controle.");
    return NO;
}
/* ação do sistema: "Other" com o padrão do sistema, a resposta do macOS sem personalização */
static i64 home_sys(id s, SEL c, i64 *custom, id *err) { (void)s; (void)c; if (custom) *custom = 0; if (err) *err = 0; return 0; }
static i64 home_sys_e(id s, SEL c, id *err) { (void)s; (void)c; if (err) *err = 0; return 0; }
/* ação dentro do app: o macOS devolve Unavailable e o erro do domínio quando não há ajustes para o app atual */
static i64 home_app(id s, SEL c, i64 *custom, id *err) {
    (void)s; (void)c;
    if (custom) *custom = 0;
    if (err) *err = error_with(HOME_DOMINIO, 0, "Não foi possível obter os ajustes do aplicativo atual.");
    return -1;
}
static i64 home_app_e(id s, SEL c, id *err) { return home_app(s, c, 0, err); }

/* ================================================================ GCPhysicalInputElementCollection */
cx_class_t GCPhysicalInputElementCollection_c __asm__("OBJC_CLASS_$_GCPhysicalInputElementCollection"), GCPhysicalInputElementCollection_m __asm__("OBJC_METACLASS_$_GCPhysicalInputElementCollection");
typedef struct { void *isa; id ordem; id por_alias; } gccol_t;
#define COL(o) ((gccol_t *)(o))
/* uma coleção a partir de uma lista de elementos: cada alias (e o nome localizado) aponta para o seu elemento */
static id col_nova(id elementos) {
    gccol_t *c = (gccol_t *)cx_alloc_instance(&GCPhysicalInputElementCollection_c);
    c->ordem = elementos ? MSG(id, cls("NSArray"), "arrayWithArray:", elementos) : MSG0(id, cls("NSArray"), "array");
    objc_retain(c->ordem);
    c->por_alias = ret(mdict());
    u64 n = MSG0(u64, c->ordem, "count");
    for (u64 i = 0; i < n; i++) {
        id e = MSG(id, c->ordem, "objectAtIndex:", i);
        id al = cx_responds(object_getClass(e), sel_registerName("aliases")) ? MSG0(id, e, "aliases") : 0;
        id lista = al ? MSG0(id, al, "allObjects") : 0;
        u64 k = lista ? MSG0(u64, lista, "count") : 0;
        for (u64 j = 0; j < k; j++) { id a = MSG(id, lista, "objectAtIndex:", j); MSG(void, c->por_alias, "setObject:forKey:", e, a); }
        id nome = cx_responds(object_getClass(e), sel_registerName("localizedName")) ? MSG0(id, e, "localizedName") : 0;
        if (nome && !MSG(id, c->por_alias, "objectForKey:", nome)) MSG(void, c->por_alias, "setObject:forKey:", e, nome);
    }
    return (id)c;
}
static u64 col_count(id s, SEL c) { (void)c; return MSG0(u64, COL(s)->ordem, "count"); }
static id col_alias(id s, SEL c, id k) { (void)c; return k ? MSG(id, COL(s)->por_alias, "objectForKey:", k) : 0; }
static id col_enum(id s, SEL c) { (void)c; return MSG0(id, COL(s)->ordem, "objectEnumerator"); }
static u64 col_fast(id s, SEL c, void *st, id *buf, u64 n) {
    (void)c;
    return ((u64 (*)(id, SEL, void *, id *, u64))objc_msgSend)(COL(s)->ordem, sel_registerName("countByEnumeratingWithState:objects:count:"), st, buf, n);
}

/* ================================================================ GCControllerInputState / GCControllerLiveInput */
cx_class_t GCControllerInputState_c __asm__("OBJC_CLASS_$_GCControllerInputState"), GCControllerInputState_m __asm__("OBJC_METACLASS_$_GCControllerInputState");
cx_class_t GCControllerLiveInput_c __asm__("OBJC_CLASS_$_GCControllerLiveInput"), GCControllerLiveInput_m __asm__("OBJC_METACLASS_$_GCControllerLiveInput");
typedef struct {
    void *isa;
    id device;                     /* fraca */
    double ts, latencia;
    id elements, buttons, axes, switches, dpads;   /* GCPhysicalInputElementCollection */
    id queue;
    void *value_h, *avail_h;
    i64 profundidade;
} gcinput_t;
#define IN(o) ((gcinput_t *)(o))
static void in_colecoes(gcinput_t *i) {
    id *c[5] = {&i->elements, &i->buttons, &i->axes, &i->switches, &i->dpads};
    for (int k = 0; k < 5; k++) if (!*c[k]) *c[k] = col_nova(0);
}
static id in_init(id s, SEL c) { (void)c; in_colecoes(IN(s)); IN(s)->profundidade = 1; return s; }
static id in_device(id s, SEL c) { (void)c; return IN(s)->device; }
static double in_ts(id s, SEL c) { (void)c; return IN(s)->ts; }
static double in_lat(id s, SEL c) { (void)c; return IN(s)->latencia; }
#define IN_COL(nome, campo) static id nome(id s, SEL c) { (void)c; in_colecoes(IN(s)); return IN(s)->campo; }
IN_COL(in_elements, elements) IN_COL(in_buttons, buttons) IN_COL(in_axes, axes) IN_COL(in_switches, switches) IN_COL(in_dpads, dpads)
static id in_subscript(id s, SEL c, id k) { (void)c; in_colecoes(IN(s)); return col_alias(IN(s)->elements, 0, k); }
static id in_queue(id s, SEL c) { (void)c; return IN(s)->queue; }
static void in_set_queue(id s, SEL c, id q) { (void)c; setobj(&IN(s)->queue, q); }
static void *in_value_h(id s, SEL c) { (void)c; return IN(s)->value_h; }
static void in_set_value_h(id s, SEL c, void *b) { (void)c; setblk(&IN(s)->value_h, b); }
static void *in_avail_h(id s, SEL c) { (void)c; return IN(s)->avail_h; }
static void in_set_avail_h(id s, SEL c, void *b) { (void)c; setblk(&IN(s)->avail_h, b); }
static i64 in_depth(id s, SEL c) { (void)c; return IN(s)->profundidade; }
static void in_set_depth(id s, SEL c, i64 n) { (void)c; IN(s)->profundidade = n < 1 ? 1 : n; }
static id in_nil(id s, SEL c) { (void)s; (void)c; return 0; }
static id in_nil_ts(id s, SEL c, double t) { (void)s; (void)c; (void)t; return 0; }
/* -capture: um estado parado com as mesmas coleções e o mesmo instante */
static id in_copia(id s, cx_class_t *k) {
    gcinput_t *a = IN(s), *b = (gcinput_t *)cx_alloc_instance(k);
    in_colecoes(a);
    b->device = a->device; b->ts = a->ts; b->latencia = a->latencia; b->profundidade = 1;
    b->elements = ret(a->elements); b->buttons = ret(a->buttons); b->axes = ret(a->axes);
    b->switches = ret(a->switches); b->dpads = ret(a->dpads);
    return objc_autorelease((id)b);
}
static id in_capture(id s, SEL c) { (void)c; return in_copia(s, &GCControllerInputState_c); }
/* -nextInputState: a fila de estados só recebe entradas de um dispositivo; sem nenhum evento, vem vazia */
static id in_next(id s, SEL c) { (void)s; (void)c; return 0; }

/* ================================================================ GCSteeringWheelElement / GCGearShifterElement */
cx_class_t GCSteeringWheelElement_c __asm__("OBJC_CLASS_$_GCSteeringWheelElement"), GCSteeringWheelElement_m __asm__("OBJC_METACLASS_$_GCSteeringWheelElement");
cx_class_t GCGearShifterElement_c __asm__("OBJC_CLASS_$_GCGearShifterElement"), GCGearShifterElement_m __asm__("OBJC_METACLASS_$_GCGearShifterElement");
typedef struct { void *isa; id nome, simbolo, aliases; float graus, valor; double ts; void *value_h; } gcwheel_el_t;
#define WE(o) ((gcwheel_el_t *)(o))
static id we_aliases(id s, SEL c) {
    (void)c;
    if (!WE(s)->aliases) WE(s)->aliases = ret(WE(s)->nome ? MSG(id, cls("NSSet"), "setWithObject:", WE(s)->nome) : MSG0(id, cls("NSSet"), "set"));
    return WE(s)->aliases;
}
static id we_nome(id s, SEL c) { (void)c; return WE(s)->nome; }
static id we_simbolo(id s, SEL c) { (void)c; return WE(s)->simbolo; }
static float we_graus(id s, SEL c) { (void)c; return WE(s)->graus; }
static id we_self(id s, SEL c) { (void)c; return s; }          /* o eixo absoluto do volante é o próprio elemento */
static float we_valor(id s, SEL c) { (void)c; return WE(s)->valor; }
static BOOL we_wrap(id s, SEL c) { (void)s; (void)c; return NO; }
static double we_ts(id s, SEL c) { (void)c; return WE(s)->ts; }
static double we_lat(id s, SEL c) { (void)s; (void)c; return 0; }
static id we_fontes(id s, SEL c) { (void)c; return MSG(id, cls("NSSet"), "setWithObject:", s); }
static void *we_value_h(id s, SEL c) { (void)c; return WE(s)->value_h; }
static void we_set_value_h(id s, SEL c, void *b) { (void)c; setblk(&WE(s)->value_h, b); }
static id we_novo(cx_class_t *k, const char *nome, const char *simbolo, float graus) {
    gcwheel_el_t *e = (gcwheel_el_t *)cx_alloc_instance(k);
    e->nome = ret(cx_str(nome)); e->simbolo = simbolo ? ret(cx_str(simbolo)) : 0; e->graus = graus;
    return (id)e;
}

/* ================================================================ GCRacingWheel e GCRacingWheelInput(State) */
cx_class_t GCRacingWheel_c __asm__("OBJC_CLASS_$_GCRacingWheel"), GCRacingWheel_m __asm__("OBJC_METACLASS_$_GCRacingWheel");
cx_class_t GCRacingWheelInputState_c __asm__("OBJC_CLASS_$_GCRacingWheelInputState"), GCRacingWheelInputState_m __asm__("OBJC_METACLASS_$_GCRacingWheelInputState");
cx_class_t GCRacingWheelInput_c __asm__("OBJC_CLASS_$_GCRacingWheelInput"), GCRacingWheelInput_m __asm__("OBJC_METACLASS_$_GCRacingWheelInput");
typedef struct { gcinput_t base; id wheel, acelerador, freio, embreagem, cambio; } gcrwin_t;
#define RWI(o) ((gcrwin_t *)(o))
static void rwi_monta(gcrwin_t *r) {
    if (r->wheel) return;
    r->wheel = we_novo(&GCSteeringWheelElement_c, "Steering Wheel", "steeringwheel", 900);
    id el = MSG(id, cls("NSArray"), "arrayWithObject:", r->wheel);
    setobj(&r->base.elements, objc_autorelease(col_nova(el)));
    setobj(&r->base.axes, objc_autorelease(col_nova(el)));
    in_colecoes(&r->base);
}
static id rwi_init(id s, SEL c) { (void)c; rwi_monta(RWI(s)); RWI(s)->base.profundidade = 1; return s; }
static id rwi_wheel(id s, SEL c) { (void)c; rwi_monta(RWI(s)); return RWI(s)->wheel; }
static id rwi_acel(id s, SEL c) { (void)c; return RWI(s)->acelerador; }
static id rwi_freio(id s, SEL c) { (void)c; return RWI(s)->freio; }
static id rwi_embr(id s, SEL c) { (void)c; return RWI(s)->embreagem; }
static id rwi_cambio(id s, SEL c) { (void)c; return RWI(s)->cambio; }
static id rwi_capture(id s, SEL c) {
    (void)c;
    rwi_monta(RWI(s));
    id copia = in_copia(s, &GCRacingWheelInputState_c);
    gcrwin_t *a = RWI(s), *b = RWI(copia);
    b->wheel = ret(a->wheel); b->acelerador = ret(a->acelerador); b->freio = ret(a->freio);
    b->embreagem = ret(a->embreagem); b->cambio = ret(a->cambio);
    return copia;
}

typedef struct { void *isa; id entrada; id queue; BOOL adquirido, snapshot; } gcrw_t;
#define RW(o) ((gcrw_t *)(o))
/* +connectedRacingWheels: o mOS não tem driver de volante; nenhum aparece ligado */
static id rw_conectados(id k, SEL c) { (void)k; (void)c; return MSG0(id, cls("NSSet"), "set"); }
static BOOL rw_adquire(id s, SEL c, id *err) { (void)c; if (err) *err = 0; RW(s)->adquirido = YES; return YES; }
static void rw_solta(id s, SEL c) { (void)c; RW(s)->adquirido = NO; }
static BOOL rw_adquirido(id s, SEL c) { (void)c; return RW(s)->adquirido; }
static BOOL rw_snapshot(id s, SEL c) { (void)c; return RW(s)->snapshot; }
static id rw_entrada(id s, SEL c) {
    (void)c;
    if (!RW(s)->entrada) { RW(s)->entrada = cx_alloc_instance(&GCRacingWheelInput_c); rwi_init(RW(s)->entrada, 0); IN(RW(s)->entrada)->device = s; }
    return RW(s)->entrada;
}
static id rw_capture(id s, SEL c) {
    (void)c;
    gcrw_t *r = (gcrw_t *)cx_alloc_instance(&GCRacingWheel_c);
    r->snapshot = YES;
    r->queue = ret(RW(s)->queue);
    /* a entrada do snapshot é uma GCRacingWheelInput parada no estado de agora */
    id viva = rw_entrada(s, 0);
    gcrwin_t *a = RWI(viva), *b = (gcrwin_t *)cx_alloc_instance(&GCRacingWheelInput_c);
    b->base.device = (id)r; b->base.ts = a->base.ts; b->base.profundidade = 1;
    b->base.elements = ret(a->base.elements); b->base.buttons = ret(a->base.buttons); b->base.axes = ret(a->base.axes);
    b->base.switches = ret(a->base.switches); b->base.dpads = ret(a->base.dpads);
    b->wheel = ret(a->wheel); b->acelerador = ret(a->acelerador); b->freio = ret(a->freio);
    b->embreagem = ret(a->embreagem); b->cambio = ret(a->cambio);
    r->entrada = (id)b;
    return objc_autorelease((id)r);
}
static id rw_queue(id s, SEL c) { (void)c; return RW(s)->queue ? RW(s)->queue : (id)dispatch_get_main_queue(); }
static void rw_set_queue(id s, SEL c, id q) { (void)c; setobj(&RW(s)->queue, q); }
static id rw_vendor(id s, SEL c) { (void)s; (void)c; return cx_str("Racing Wheel"); }
static id rw_categoria(id s, SEL c) { (void)s; (void)c; return cx_str("Racing Wheel"); }

/* ================================================================ registro */
static void K(cx_class_t *k, cx_class_t *m, const char *name, cx_class_t *super, u32 size) { if (super && !cx_class_named(name)) cx_define_class(k, m, name, super, size); }
#define A(k, s, f) cx_add_method(k, s, (void *)(f))
#define AC(k, s, f) cx_add_cmethod(k, s, (void *)(f))
/* copia para a classe k o método sel da classe de origem (os perfis daqui têm o leiaute dos do gamecontroller.c) */
static void herda(cx_class_t *k, cx_class_t *origem, const char *sel) {
    if (!origem || !cx_responds(origem, sel_registerName(sel))) return;
    cx_add_method(k, sel, (void *)cx_lookup(origem, sel_registerName(sel)));
}
void cx_gamecontroller_onda12_init(void) {
    if (!cx_class_named("GCController")) cx_gamecontroller_init();
    cx_class_t *obj = cx_class_named("NSObject");
    cx_class_t *ext = cx_class_named("GCExtendedGamepad"), *micro = cx_class_named("GCMicroGamepad");
    cx_class_t *prof = cx_class_named("GCPhysicalInputProfile");

    /* perfis snapshot */
    K(&GCExtendedGamepadSnapshot_c, &GCExtendedGamepadSnapshot_m, "GCExtendedGamepadSnapshot", ext, 0);
    cx_class_t *es = &GCExtendedGamepadSnapshot_c;
    A(es, "init", ext_init); A(es, "initWithSnapshotData:", ext_init_data); A(es, "initWithController:snapshotData:", ext_init_ctl_data);
    A(es, "snapshotData", snap_data); A(es, "setSnapshotData:", ext_set_data); A(es, "controller", snap_controller);
    K(&GCMicroGamepadSnapshot_c, &GCMicroGamepadSnapshot_m, "GCMicroGamepadSnapshot", micro, 0);
    cx_class_t *ms = &GCMicroGamepadSnapshot_c;
    A(ms, "init", micro_init); A(ms, "initWithSnapshotData:", micro_init_data); A(ms, "initWithController:snapshotData:", micro_init_ctl_data);
    A(ms, "snapshotData", snap_data); A(ms, "setSnapshotData:", micro_set_data); A(ms, "controller", snap_controller);
    K(&GCDirectionalGamepad_c, &GCDirectionalGamepad_m, "GCDirectionalGamepad", micro, 0);
    K(&GCGamepad_c, &GCGamepad_m, "GCGamepad", prof, 0);
    cx_class_t *gp = &GCGamepad_c;
    const char *const de_ext[] = {"controller", "valueChangedHandler", "setValueChangedHandler:", "dpad", "buttonA", "buttonB",
                                  "buttonX", "buttonY", "leftShoulder", "rightShoulder", 0};
    for (int i = 0; de_ext[i]; i++) herda(gp, ext, de_ext[i]);
    A(gp, "saveSnapshot", gp_save);
    K(&GCGamepadSnapshot_c, &GCGamepadSnapshot_m, "GCGamepadSnapshot", gp, 0);
    cx_class_t *gs = &GCGamepadSnapshot_c;
    A(gs, "init", gp_init); A(gs, "initWithSnapshotData:", gp_init_data); A(gs, "initWithController:snapshotData:", gp_init_ctl_data);
    A(gs, "snapshotData", snap_data); A(gs, "setSnapshotData:", gp_set_data); A(gs, "controller", snap_controller);
    K(&GCDeviceCursor_c, &GCDeviceCursor_m, "GCDeviceCursor", cx_class_named("GCControllerDirectionPad"), 0);

    /* gatilhos adaptativos do DualSense */
    K(&GCDualSenseAdaptiveTrigger_c, &GCDualSenseAdaptiveTrigger_m, "GCDualSenseAdaptiveTrigger", cx_class_named("GCControllerButtonInput"), 0);
    cx_class_t *tr = &GCDualSenseAdaptiveTrigger_c;
    A(tr, "mode", trig_mode); A(tr, "status", trig_status); A(tr, "armPosition", trig_arm); A(tr, "setModeOff", trig_off);
    A(tr, "setModeFeedbackWithStartPosition:resistiveStrength:", trig_feedback);
    A(tr, "setModeFeedbackWithResistiveStrengths:", trig_feedback_pos);
    A(tr, "setModeWeaponWithStartPosition:endPosition:resistiveStrength:", trig_weapon);
    A(tr, "setModeVibrationWithStartPosition:amplitude:frequency:", trig_vibration);
    A(tr, "setModeVibrationWithAmplitudes:frequency:", trig_vibration_pos);
    A(tr, "setModeSlopeFeedbackWithStartPosition:endPosition:startStrength:endStrength:", trig_slope);
    cx_class_t *ds = cx_class_named("GCDualSenseGamepad");
    if (ds && ext && !g_lt_orig) {
        g_lt_orig = cx_lookup(ds, sel_registerName("leftTrigger"));
        g_rt_orig = cx_lookup(ds, sel_registerName("rightTrigger"));
        A(ds, "leftTrigger", ds_lt); A(ds, "rightTrigger", ds_rt);
    }

    /* GCMotion */
    K(&GCMotion_c, &GCMotion_m, "GCMotion", obj, (u32)(sizeof(gcmotion_t) - 8));
    cx_class_t *mo = &GCMotion_c;
    A(mo, "controller", mo_controller); A(mo, "valueChangedHandler", mo_value_h); A(mo, "setValueChangedHandler:", mo_set_value_h);
    A(mo, "sensorsRequireManualActivation", mo_manual); A(mo, "sensorsActive", mo_ativos); A(mo, "setSensorsActive:", mo_set_ativos);
    A(mo, "hasGravityAndUserAcceleration", mo_separa); A(mo, "hasAttitudeAndRotationRate", mo_no); A(mo, "hasAttitude", mo_no);
    A(mo, "hasRotationRate", mo_no); A(mo, "gravity", mo_gravity); A(mo, "userAcceleration", mo_user);
    A(mo, "acceleration", mo_accel); A(mo, "attitude", mo_att); A(mo, "rotationRate", mo_rate);
    A(mo, "setGravity:", mo_set_gravity); A(mo, "setUserAcceleration:", mo_set_user); A(mo, "setAcceleration:", mo_set_accel);
    A(mo, "setAttitude:", mo_set_att); A(mo, "setRotationRate:", mo_set_rate); A(mo, "setStateFromMotion:", mo_set_state);

    /* GCEventViewController (o NSViewController vem do AppKit) */
    cx_class_t *nsvc = cx_class_named("NSViewController");
    if (nsvc && !cx_class_named("GCEventViewController")) {
        g_evc_off = cx_instance_size(nsvc);
        K(&GCEventViewController_c, &GCEventViewController_m, "GCEventViewController", nsvc, 8);
        A(&GCEventViewController_c, "controllerUserInteractionEnabled", evc_get);
        A(&GCEventViewController_c, "setControllerUserInteractionEnabled:", evc_set);
    }

    /* GCControllerHomeButtonSettingsManager */
    K(&GCControllerHomeButtonSettingsManager_c, &GCControllerHomeButtonSettingsManager_m, "GCControllerHomeButtonSettingsManager", obj, (u32)(sizeof(gchome_t) - 8));
    cx_class_t *hm = &GCControllerHomeButtonSettingsManager_c;
    A(hm, "initWithQueue:", home_init_q); A(hm, "init", home_init);
    A(hm, "settingsDidChangeHandler", home_h); A(hm, "setSettingsDidChangeHandler:", home_set_h);
    A(hm, "openControllerHomeButtonSettingsForActivity:error:", home_open);
    A(hm, "readControllerHomeButtonSystemAction:withError:", home_sys); A(hm, "readControllerHomeButtonSystemActionWithError:", home_sys_e);
    A(hm, "readControllerHomeButtonInAppAction:withError:", home_app); A(hm, "readControllerHomeButtonInAppActionWithError:", home_app_e);

    /* entrada física (GCDevicePhysicalInput) */
    K(&GCPhysicalInputElementCollection_c, &GCPhysicalInputElementCollection_m, "GCPhysicalInputElementCollection", obj, (u32)(sizeof(gccol_t) - 8));
    cx_class_t *co = &GCPhysicalInputElementCollection_c;
    A(co, "count", col_count); A(co, "elementForAlias:", col_alias); A(co, "objectForKeyedSubscript:", col_alias);
    A(co, "elementEnumerator", col_enum); A(co, "countByEnumeratingWithState:objects:count:", col_fast);
    K(&GCControllerInputState_c, &GCControllerInputState_m, "GCControllerInputState", obj, (u32)(sizeof(gcinput_t) - 8));
    cx_class_t *is = &GCControllerInputState_c;
    A(is, "init", in_init); A(is, "device", in_device); A(is, "lastEventTimestamp", in_ts); A(is, "lastEventLatency", in_lat);
    A(is, "elements", in_elements); A(is, "buttons", in_buttons); A(is, "axes", in_axes); A(is, "switches", in_switches);
    A(is, "dpads", in_dpads); A(is, "objectForKeyedSubscript:", in_subscript);
    K(&GCControllerLiveInput_c, &GCControllerLiveInput_m, "GCControllerLiveInput", is, 0);
    cx_class_t *li = &GCControllerLiveInput_c;
    A(li, "unmappedInput", in_nil); A(li, "capture", in_capture); A(li, "nextInputState", in_next);
    A(li, "queue", in_queue); A(li, "setQueue:", in_set_queue);
    A(li, "elementValueDidChangeHandler", in_value_h); A(li, "setElementValueDidChangeHandler:", in_set_value_h);
    A(li, "inputStateAvailableHandler", in_avail_h); A(li, "setInputStateAvailableHandler:", in_set_avail_h);
    A(li, "inputStateQueueDepth", in_depth); A(li, "setInputStateQueueDepth:", in_set_depth);
    A(li, "inputStateForSpatialAccessoryAnchorTimestamp:", in_nil_ts);

    /* volantes */
    K(&GCSteeringWheelElement_c, &GCSteeringWheelElement_m, "GCSteeringWheelElement", obj, (u32)(sizeof(gcwheel_el_t) - 8));
    cx_class_t *sw = &GCSteeringWheelElement_c;
    A(sw, "aliases", we_aliases); A(sw, "localizedName", we_nome); A(sw, "sfSymbolsName", we_simbolo);
    A(sw, "maximumDegreesOfRotation", we_graus); A(sw, "absoluteInput", we_self); A(sw, "relativeInput", in_nil);
    A(sw, "value", we_valor); A(sw, "canWrap", we_wrap); A(sw, "lastValueTimestamp", we_ts); A(sw, "lastValueLatency", we_lat);
    A(sw, "sources", we_fontes); A(sw, "valueDidChangeHandler", we_value_h); A(sw, "setValueDidChangeHandler:", we_set_value_h);
    K(&GCGearShifterElement_c, &GCGearShifterElement_m, "GCGearShifterElement", obj, (u32)(sizeof(gcwheel_el_t) - 8));
    cx_class_t *gs2 = &GCGearShifterElement_c;
    A(gs2, "aliases", we_aliases); A(gs2, "localizedName", we_nome); A(gs2, "sfSymbolsName", we_simbolo);
    A(gs2, "patternInput", in_nil); A(gs2, "sequentialInput", in_nil);
    K(&GCRacingWheelInputState_c, &GCRacingWheelInputState_m, "GCRacingWheelInputState", obj, (u32)(sizeof(gcrwin_t) - 8));
    cx_class_t *ri = &GCRacingWheelInputState_c;
    A(ri, "init", rwi_init); A(ri, "device", in_device); A(ri, "lastEventTimestamp", in_ts); A(ri, "lastEventLatency", in_lat);
    A(ri, "elements", in_elements); A(ri, "buttons", in_buttons); A(ri, "axes", in_axes); A(ri, "switches", in_switches);
    A(ri, "dpads", in_dpads); A(ri, "objectForKeyedSubscript:", in_subscript);
    A(ri, "wheel", rwi_wheel); A(ri, "acceleratorPedal", rwi_acel); A(ri, "brakePedal", rwi_freio);
    A(ri, "clutchPedal", rwi_embr); A(ri, "shifter", rwi_cambio);
    K(&GCRacingWheelInput_c, &GCRacingWheelInput_m, "GCRacingWheelInput", ri, 0);
    cx_class_t *rl = &GCRacingWheelInput_c;
    A(rl, "capture", rwi_capture); A(rl, "nextInputState", in_next);
    A(rl, "queue", in_queue); A(rl, "setQueue:", in_set_queue);
    A(rl, "elementValueDidChangeHandler", in_value_h); A(rl, "setElementValueDidChangeHandler:", in_set_value_h);
    A(rl, "inputStateAvailableHandler", in_avail_h); A(rl, "setInputStateAvailableHandler:", in_set_avail_h);
    A(rl, "inputStateQueueDepth", in_depth); A(rl, "setInputStateQueueDepth:", in_set_depth);
    A(rl, "inputStateForSpatialAccessoryAnchorTimestamp:", in_nil_ts);
    K(&GCRacingWheel_c, &GCRacingWheel_m, "GCRacingWheel", obj, (u32)(sizeof(gcrw_t) - 8));
    cx_class_t *rw = &GCRacingWheel_c;
    AC(rw, "connectedRacingWheels", rw_conectados);
    A(rw, "acquireDeviceWithError:", rw_adquire); A(rw, "relinquishDevice", rw_solta); A(rw, "isAcquired", rw_adquirido);
    A(rw, "wheelInput", rw_entrada); A(rw, "isSnapshot", rw_snapshot); A(rw, "capture", rw_capture);
    A(rw, "handlerQueue", rw_queue); A(rw, "setHandlerQueue:", rw_set_queue); A(rw, "vendorName", rw_vendor);
    A(rw, "productCategory", rw_categoria); A(rw, "physicalInputProfile", in_nil);
}
