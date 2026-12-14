/*
 * mOS — a parte da API C do IOKit HID que o overlay Swift do CoreHID (../*.swift) usa. As funções são as do libSystem
 * do mOS (userland/libsystem/iokit_hid.c), com o ABI do SDK da Apple: os objetos CF do mOS são objetos ObjC, então os
 * gerentes e dispositivos aparecem aqui como id e as chaves e dicionários como NSString/NSDictionary (o mesmo
 * ponteiro que o CFStringRef/CFDictionaryRef do SDK). A exceção é o IOHIDUserDeviceRef: o tipo aparece na API pública
 * (HIDVirtualDevice.hidDevice), e o typedef CF dá o nome mangled do SDK (So18IOHIDUserDeviceRefa).
 * Só o overlay lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#include <stdint.h>
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef struct CF_BRIDGED_TYPE(id) __IOHIDUserDevice *IOHIDUserDeviceRef;

/* IOHIDReportType: kIOHIDReportTypeInput = 0, Output = 1, Feature = 2 */
typedef void (*MOSHIDReportWithTimeStampCallback)(void *_Nullable context, int32_t result, void *_Nullable sender,
                                                   int32_t type, uint32_t reportID, uint8_t *report, long reportLength,
                                                   uint64_t timeStamp);
typedef int32_t (^MOSHIDUserDeviceGetReportBlock)(int32_t type, uint32_t reportID, uint8_t *report, long *reportLength);
typedef int32_t (^MOSHIDUserDeviceSetReportBlock)(int32_t type, uint32_t reportID, const uint8_t *report, long reportLength);

/* IOHIDManager */
id _Nullable IOHIDManagerCreate(void *_Nullable allocator, uint32_t options) __attribute__((ns_returns_retained));
void IOHIDManagerSetDeviceMatching(id manager, NSDictionary *_Nullable matching);
NSSet *_Nullable IOHIDManagerCopyDevices(id manager) __attribute__((ns_returns_retained));
/* IOHIDDeviceCallback: o dispositivo vem como ponteiro cru (o mesmo id), para o tipo da função ser representável em C */
typedef void (*MOSHIDDeviceCallback)(void *_Nullable context, int32_t result, void *_Nullable sender, void *device);
void IOHIDManagerRegisterDeviceMatchingCallback(id manager, MOSHIDDeviceCallback _Nullable callback, void *_Nullable context);
void IOHIDManagerRegisterDeviceRemovalCallback(id manager, MOSHIDDeviceCallback _Nullable callback, void *_Nullable context);
void IOHIDManagerSetDispatchQueue(id manager, dispatch_queue_t queue);
void IOHIDManagerActivate(id manager);
void IOHIDManagerCancel(id manager);

/* IOHIDDevice */
uint64_t IOHIDDeviceGetRegistryEntryID(id device);
id _Nullable IOHIDDeviceGetProperty(id device, NSString *key);
unsigned char IOHIDDeviceSetProperty(id device, NSString *key, id _Nullable value);
int32_t IOHIDDeviceOpen(id device, uint32_t options);
int32_t IOHIDDeviceClose(id device, uint32_t options);
void IOHIDDeviceSetDispatchQueue(id device, dispatch_queue_t queue);
void IOHIDDeviceActivate(id device);
void IOHIDDeviceCancel(id device);
/* IOHIDCallback (a remoção de um dispositivo) */
typedef void (*MOSHIDCallback)(void *_Nullable context, int32_t result, void *_Nullable sender);
void IOHIDDeviceRegisterRemovalCallback(id device, MOSHIDCallback _Nullable callback, void *_Nullable context);
void IOHIDDeviceRegisterInputReportWithTimeStampCallback(id device, uint8_t *report, long reportLength,
                                                         MOSHIDReportWithTimeStampCallback _Nullable callback,
                                                         void *_Nullable context);
int32_t IOHIDDeviceSetReport(id device, int32_t reportType, long reportID, const uint8_t *report, long reportLength);
int32_t IOHIDDeviceGetReport(id device, int32_t reportType, long reportID, uint8_t *report, long *pReportLength);

/* IOHIDUserDevice (o dispositivo virtual: no macOS pede o direito com.apple.developer.hid.virtual.device) */
IOHIDUserDeviceRef _Nullable IOHIDUserDeviceCreateWithProperties(void *_Nullable allocator, NSDictionary *properties,
                                                                 uint32_t options) CF_RETURNS_RETAINED;
id _Nullable IOHIDUserDeviceCopyProperty(IOHIDUserDeviceRef device, NSString *key) __attribute__((ns_returns_retained));
void IOHIDUserDeviceRegisterGetReportBlock(IOHIDUserDeviceRef device, MOSHIDUserDeviceGetReportBlock block);
void IOHIDUserDeviceRegisterSetReportBlock(IOHIDUserDeviceRef device, MOSHIDUserDeviceSetReportBlock block);
void IOHIDUserDeviceActivate(IOHIDUserDeviceRef device);
void IOHIDUserDeviceCancel(IOHIDUserDeviceRef device);
int32_t IOHIDUserDeviceHandleReportWithTimeStamp(IOHIDUserDeviceRef device, uint64_t timestamp, const uint8_t *report,
                                                 long reportLength);

NS_ASSUME_NONNULL_END
