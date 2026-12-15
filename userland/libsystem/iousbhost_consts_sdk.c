/*
 * mOS libSystem — IOUSBHost: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o IOUSBHost do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(IOUSBHostDevicePropertyKeyContainerID, "kUSBContainerID")
K(IOUSBHostDevicePropertyKeyCurrentConfiguration, "kUSBCurrentConfiguration")
K(IOUSBHostDevicePropertyKeySerialNumberString, "kUSBSerialNumberString")
K(IOUSBHostDevicePropertyKeyVendorString, "kUSBVendorString")
K(IOUSBHostErrorDomain, "IOUSBHostErrorDomain")
K(IOUSBHostInterfacePropertyKeyAlternateSetting, "bAlternateSetting")
K(IOUSBHostMatchingPropertyKeyConfigurationValue, "bConfigurationValue")
K(IOUSBHostMatchingPropertyKeyDeviceClass, "bDeviceClass")
K(IOUSBHostMatchingPropertyKeyDeviceProtocol, "bDeviceProtocol")
K(IOUSBHostMatchingPropertyKeyDeviceReleaseNumber, "bcdDevice")
K(IOUSBHostMatchingPropertyKeyDeviceSubClass, "bDeviceSubClass")
K(IOUSBHostMatchingPropertyKeyInterfaceClass, "bInterfaceClass")
K(IOUSBHostMatchingPropertyKeyInterfaceNumber, "bInterfaceNumber")
K(IOUSBHostMatchingPropertyKeyInterfaceProtocol, "bInterfaceProtocol")
K(IOUSBHostMatchingPropertyKeyInterfaceSubClass, "bInterfaceSubClass")
K(IOUSBHostMatchingPropertyKeyProductID, "idProduct")
K(IOUSBHostMatchingPropertyKeyProductIDArray, "idProductArray")
K(IOUSBHostMatchingPropertyKeyProductIDMask, "idProductMask")
K(IOUSBHostMatchingPropertyKeySpeed, "USBSpeed")
K(IOUSBHostMatchingPropertyKeyVendorID, "idVendor")
K(IOUSBHostPropertyKeyLocationID, "locationID")
