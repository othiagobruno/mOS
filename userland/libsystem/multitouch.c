/*
 * mOS libSystem — MultitouchSupport.framework (privado; as assinaturas são as que os apps usam desde o 10.5).
 *
 * O mOS não tem trackpad multitoque nem Force Touch: o apontador é um mouse comum (kernel/dev/hid_*). A lista de
 * dispositivos é vazia e MTDeviceCreateDefault devolve NULL, como num Mac mini sem Magic Trackpad. Nenhuma
 * MTDeviceRef existe, então as funções de dispositivo e de atuador recebem NULL (ou um ponteiro que o mOS não deu)
 * e respondem "sem dispositivo": kIOReturnNoDevice nas que devolvem status, 0/NULL/falso nas outras, e as saídas
 * zeradas. Registrar e tirar callbacks não faz nada: nenhum quadro de contato nem clique de botão vai chegar.
 */
#include "sys.h"

typedef void *id;
typedef i32 OSStatus;
#define kIOReturnNoDevice ((OSStatus)0xe00002c0)

extern const char kCFTypeArrayCallBacks[];
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);

#define Z(p) do { if (p) *(p) = 0; } while (0)

/* ---- lista e ciclo de vida */
id MTDeviceCreateList(void) { return CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks); }
void *MTDeviceCreateDefault(void) { return 0; }
void *MTDeviceCreateFromDeviceID(u64 id_) { (void)id_; return 0; }
void *MTDeviceCreateFromService(u32 service) { (void)service; return 0; }
u8 MTDeviceIsAvailable(void) { return 0; }
void MTDeviceRelease(void *dev) { (void)dev; }
OSStatus MTDeviceStart(void *dev, int mode) { (void)dev; (void)mode; return kIOReturnNoDevice; }
OSStatus MTDeviceStop(void *dev) { (void)dev; return kIOReturnNoDevice; }
u8 MTDeviceIsRunning(void *dev) { (void)dev; return 0; }

/* ---- propriedades */
u8 MTDeviceIsBuiltIn(void *dev) { (void)dev; return 0; }
u8 MTDeviceSupportsForce(void *dev) { (void)dev; return 0; }
u8 MTDeviceSupportsActuation(void *dev) { (void)dev; return 0; }
OSStatus MTDeviceGetFamilyID(void *dev, int *family) { (void)dev; Z(family); return kIOReturnNoDevice; }
OSStatus MTDeviceGetDeviceID(void *dev, u64 *id_) { (void)dev; Z(id_); return kIOReturnNoDevice; }
OSStatus MTDeviceGetSensorSurfaceDimensions(void *dev, int *w, int *h) { (void)dev; Z(w); Z(h); return kIOReturnNoDevice; }
OSStatus MTDeviceGetSensorDimensions(void *dev, int *rows, int *cols) { (void)dev; Z(rows); Z(cols); return kIOReturnNoDevice; }
u32 MTDeviceGetService(void *dev) { (void)dev; return 0; }                       /* IO_OBJECT_NULL */
OSStatus MTDeviceSetSurfaceOrientation(void *dev, int orientation) { (void)dev; (void)orientation; return kIOReturnNoDevice; }
u8 MTDeviceGetSystemForceResponseEnabled(void *dev) { (void)dev; return 0; }
OSStatus MTDeviceSetSystemForceResponseEnabled(void *dev, u8 on) { (void)dev; (void)on; return kIOReturnNoDevice; }
/* nome salvo do dispositivo (as preferências do Trackpad guardam por ele): sem dispositivo, sem nome */
id mt_CreateSavedNameForDevice(void *dev) { (void)dev; return 0; }

/* ---- callbacks de contato e de botão: nada chega */
void MTRegisterContactFrameCallback(void *dev, void *cb) { (void)dev; (void)cb; }
void MTRegisterContactFrameCallbackWithRefcon(void *dev, void *cb, void *refcon) { (void)dev; (void)cb; (void)refcon; }
void MTUnregisterContactFrameCallback(void *dev, void *cb) { (void)dev; (void)cb; }
void MTRegisterButtonStateCallback(void *dev, void *cb, void *refcon) { (void)dev; (void)cb; (void)refcon; }
void MTUnregisterButtonStateCallback(void *dev, void *cb) { (void)dev; (void)cb; }

/* ---- atuador háptico (Force Touch) */
void *MTDeviceGetMTActuator(void *dev) { (void)dev; return 0; }
void *MTActuatorCreateFromDeviceID(u64 id_) { (void)id_; return 0; }
OSStatus MTActuatorOpen(void *act) { (void)act; return kIOReturnNoDevice; }
OSStatus MTActuatorClose(void *act) { (void)act; return kIOReturnNoDevice; }
u8 MTActuatorIsOpen(void *act) { (void)act; return 0; }
OSStatus MTActuatorActuate(void *act, i32 actuation, u32 unk1, float unk2, float unk3) {
    (void)act; (void)actuation; (void)unk1; (void)unk2; (void)unk3; return kIOReturnNoDevice;
}
u8 MTActuatorGetSystemActuationsEnabled(void *act) { (void)act; return 0; }
OSStatus MTActuatorSetSystemActuationsEnabled(void *act, u8 on) { (void)act; (void)on; return kIOReturnNoDevice; }
/* uma atuação descrita por dicionário só tem efeito num atuador; sem atuador, não é criada */
void *MTActuationCreateFromDictionary(id dict) { (void)dict; return 0; }
OSStatus MTActuationActuate(void *actuation, void *act) { (void)actuation; (void)act; return kIOReturnNoDevice; }
