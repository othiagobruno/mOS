/*
 * mOS libSystem — constantes do IOUSBHost.framework (IOUSBHostDefinitions.h).
 *
 * As chaves de casamento e de propriedade são as mesmas strings do IOKit (IOKit/usb/IOUSBHostFamilyDefinitions.h:
 * kUSBHostMatchingProperty*, kUSBHostDevicePropertyKey*, kUSBHostPropertyLocationID): o framework só as publica
 * como NSString. IOUSBHostDefaultControlCompletionTimeout é kUSBDefaultControlCompletionTimeoutMS (0, sem prazo)
 * em segundos. As classes (IOUSBHostDevice, IOUSBHostInterface...) ficam em classes_corpus.c: o mOS não deixa um
 * processo tomar um dispositivo USB, então elas não acham nada para abrir.
 */
#include "sys.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } usbh_const_t;
#define USBH(var, text) static usbh_const_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

USBH(IOUSBHostErrorDomain, "IOUSBHostErrorDomain")
/* casamento */
USBH(IOUSBHostMatchingPropertyKeyVendorID, "idVendor")
USBH(IOUSBHostMatchingPropertyKeyProductID, "idProduct")
USBH(IOUSBHostMatchingPropertyKeyProductIDMask, "idProductMask")
USBH(IOUSBHostMatchingPropertyKeyProductIDArray, "idProductArray")
USBH(IOUSBHostMatchingPropertyKeyDeviceClass, "bDeviceClass")
USBH(IOUSBHostMatchingPropertyKeyDeviceSubClass, "bDeviceSubClass")
USBH(IOUSBHostMatchingPropertyKeyDeviceProtocol, "bDeviceProtocol")
USBH(IOUSBHostMatchingPropertyKeyDeviceReleaseNumber, "bcdDevice")
USBH(IOUSBHostMatchingPropertyKeyConfigurationValue, "bConfigurationValue")
USBH(IOUSBHostMatchingPropertyKeyInterfaceClass, "bInterfaceClass")
USBH(IOUSBHostMatchingPropertyKeyInterfaceSubClass, "bInterfaceSubClass")
USBH(IOUSBHostMatchingPropertyKeyInterfaceProtocol, "bInterfaceProtocol")
USBH(IOUSBHostMatchingPropertyKeyInterfaceNumber, "bInterfaceNumber")
USBH(IOUSBHostMatchingPropertyKeySpeed, "USBSpeed")
/* propriedades */
USBH(IOUSBHostPropertyKeyLocationID, "locationID")
USBH(IOUSBHostDevicePropertyKeyVendorString, "kUSBVendorString")
USBH(IOUSBHostDevicePropertyKeySerialNumberString, "kUSBSerialNumberString")
USBH(IOUSBHostDevicePropertyKeyContainerID, "kUSBContainerID")
USBH(IOUSBHostDevicePropertyKeyCurrentConfiguration, "kUSBCurrentConfiguration")
USBH(IOUSBHostInterfacePropertyKeyAlternateSetting, "bAlternateSetting")

const double IOUSBHostDefaultControlCompletionTimeout = 0.0;
