/*
 * mOS libSystem — ImageCapture: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o ImageCapture do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(kICABonjourServiceNameKey, "ICABonjourServiceNameKey")
K(kICABonjourServiceTypeKey, "ICABonjourServiceTypeKey")
K(kICABonjourTXTRecordKey, "ICABonjourTXTRecordKey")
K(kICADeviceIconPathKey, "deviceIconPath")
K(kICADevicesArrayKey, "devices")
K(kICAErrorKey, "ICAErrorKey")
K(kICAFireWireGUIDKey, "firewireGUID")
K(kICAIOServicePathKey, "ioServicePath")
K(kICAIPAddressKey, "ipAddress")
K(kICAIPPortKey, "ipPort")
K(kICAMediaHeightKey, "height")
K(kICAMediaWidthKey, "width")
K(kICANotificationDataKey, "ICANotificationDataKey")
K(kICANotificationICAObjectKey, "ICANotificationICAObjectKey")
K(kICANotificationScannerButtonTypeKey, "ICANotificationScannerButtonTypeKey")
K(kICANotificationScannerDocumentNameKey, "ICANotificationScannerDocumentNameKey")
K(kICANotificationSubTypeDocumentLoaded, "ICANotificationSubTypeDocumentLoaded")
K(kICANotificationSubTypeDocumentNotLoaded, "ICANotificationSubTypeDocumentNotLoaded")
K(kICANotificationSubTypeKey, "ICANotificationSubTypeKey")
K(kICANotificationSubTypePerformOverviewScan, "ICANotificationSubTypePerformOverviewScan")
K(kICANotificationSubTypeWarmUpDone, "ICANotificationSubTypeWarmUpDone")
K(kICANotificationSubTypeWarmUpStarted, "ICANotificationSubTypeWarmUpStarted")
K(kICANotificationTypeDeviceRemoved, "ICANotificationTypeDeviceRemoved")
K(kICANotificationTypeDeviceStatusError, "ICANotificationTypeDeviceStatusError")
K(kICANotificationTypeDeviceStatusInfo, "ICANotificationTypeDeviceStatusInfo")
K(kICANotificationTypeKey, "ICANotificationTypeKey")
K(kICANotificationTypeObjectAdded, "ICANotificationTypeObjectAdded")
K(kICANotificationTypeObjectRemoved, "ICANotificationTypeObjectRemoved")
K(kICANotificationTypeScanProgressStatus, "ICANotificationTypeScanProgressStatus")
K(kICANotificationTypeScannerButtonPressed, "ICANotificationTypeScannerButtonPressed")
K(kICANotificationTypeScannerOverviewOverlayAvailable, "ICANotificationTypeScannerOverviewOverlayAvailable")
K(kICANotificationTypeScannerPageDone, "ICANotificationTypeScannerPageDone")
K(kICANotificationTypeScannerScanDone, "ICANotificationTypeScannerScanDone")
K(kICANotificationTypeScannerSessionClosed, "ICANotificationTypeScannerSessionClosed")
K(kICANotificationTypeTransactionCanceled, "ICANotificationTypeTransactionCanceled")
K(kICAObjectKey, "objectID")
K(kICAObjectNameKey, "name")
K(kICAUSBLocationIDKey, "usbLocationID")
K(kICAUserAssignedDeviceNameKey, "ICAUserAssignedDeviceNameKey")
K(kMetaDataDictionaryKey, "metadata")

/* exportadas sem header */
K(kICAModelNameKey, "modelName")
K(kICARemoteObjectKey, "remoteObjectID")
