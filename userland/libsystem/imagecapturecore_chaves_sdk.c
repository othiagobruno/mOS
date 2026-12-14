/*
 * mOS libSystem — ImageCaptureCore: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o ImageCaptureCore do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(ICButtonTypeCopy, "ICButtonTypeCopy")
K(ICButtonTypeMail, "ICButtonTypeMail")
K(ICButtonTypePrint, "ICButtonTypePrint")
K(ICButtonTypeScan, "ICButtonTypeScan")
K(ICButtonTypeTransfer, "ICButtonTypeTransfer")
K(ICButtonTypeWeb, "ICButtonTypeWeb")
K(ICCameraDeviceCanAcceptPTPCommands, "ICCameraDeviceCanAcceptPTPCommands")
K(ICCameraDeviceCanDeleteAllFiles, "ICCameraDeviceCanDeleteAllFiles")
K(ICCameraDeviceCanDeleteOneFile, "ICCameraDeviceCanDeleteOneFile")
K(ICCameraDeviceCanReceiveFile, "ICCameraDeviceCanReceiveFile")
K(ICCameraDeviceCanSyncClock, "ICCameraDeviceCanSyncClock")
K(ICCameraDeviceCanTakePicture, "ICCameraDeviceCanTakePicture")
K(ICCameraDeviceCanTakePictureUsingShutterReleaseOnCamera, "ICCameraDeviceCanTakePictureUsingShutterReleaseOnCamera")
K(ICCameraDeviceSupportsHEIF, "ICCameraDeviceSupportsHEIF")
K(ICDeleteCanceled, "ICDeleteCanceled")
K(ICDeleteErrorCanceled, "ICDeleteErrorCanceled")
K(ICDeleteErrorDeviceMissing, "ICDeleteErrorDeviceMissing")
K(ICDeleteErrorFileMissing, "ICDeleteErrorFileMissing")
K(ICDeleteErrorReadOnly, "ICDeleteErrorReadOnly")
K(ICDeleteFailed, "ICDeleteFailed")
K(ICDeleteSuccessful, "ICDeleteSuccessful")
K(ICDeviceCanEjectOrDisconnect, "ICDeviceCanEjectOrDisconnect")
K(ICDeviceLocationDescriptionBluetooth, "ICDeviceLocationDescriptionBluetooth")
K(ICDeviceLocationDescriptionFireWire, "ICDeviceLocationDescriptionFireWire")
K(ICDeviceLocationDescriptionMassStorage, "ICDeviceLocationDescriptionMassStorage")
K(ICDeviceLocationDescriptionUSB, "ICDeviceLocationDescriptionUSB")
K(ICEnumerationChronologicalOrder, "ICEnumerationChronologicalOrder")
K(ICErrorDomain, "com.apple.ImageCaptureCore")
K(ICImageSourceShouldCache, "kCGImageSourceShouldCache")
K(ICImageSourceThumbnailMaxPixelSize, "kCGImageSourceThumbnailMaxPixelSize")
K(ICLocalizedStatusNotificationKey, "ICLocalizedStatusNotificationKey")
K(ICRunLoopMode, "com.apple.ImageCaptureCore")
K(ICSavedAncillaryFiles, "ICSavedAncillaryFiles")
K(ICScannerStatusRequestsOverviewScan, "ICScannerStatusRequestsOverviewScan")
K(ICScannerStatusWarmUpDone, "ICScannerStatusWarmUpDone")
K(ICScannerStatusWarmingUp, "ICScannerStatusWarmingUp")
K(ICStatusCodeKey, "ICStatusCodeKey")
K(ICStatusNotificationKey, "ICStatusNotificationKey")
K(ICTransportTypeBluetooth, "ICTransportTypeBluetooth")
K(ICTransportTypeFireWire, "ICTransportTypeFireWire")
K(ICTransportTypeProximity, "ICTransportTypeProximity")
K(ICTruncateAfterSuccessfulDownload, "ICTruncateAfterSuccessfulDownload")
