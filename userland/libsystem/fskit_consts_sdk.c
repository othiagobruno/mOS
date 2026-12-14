/*
 * mOS libSystem — FSKit: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o FSKit do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(FSKitErrorDomain, "FSKitErrorDomain")

/* exportadas sem header */
K(FSBlockDeviceResourceConstantsActivateVolume, "activateVolume")
K(FSBlockDeviceResourceConstantsServiceTerminated, "serviceTerminated")
K(FSDADiskTaskBundleIDKey, "FSTaskBundleID")
K(FSDADiskTaskErrorStateKey, "FSTaskErrorState")
K(FSDADiskTaskExtensionInstanceKey, "FSTaskExtensionInstance")
K(FSDADiskTaskIDKey, "FSTaskID")
K(FSDADiskTaskPurposeKey, "FSTaskPurpose")
K(FSDADiskTaskStateKey, "FSTaskState")
K(FSKitErrorVariantCheck, "Check")
K(FSKitErrorVariantCheckStatus, "CheckStatus")
K(FSKitErrorVariantFormat, "Format")
K(FSKitErrorVariantFormatStatus, "FormatStatus")
K(FSKitErrorVariantKey, "FSKitErrorVariantKey")
K(FSKitErrorVariantMount, "Mount")
K(FSKitErrorVariantMountStatus, "MountStatus")
K(FSKitVolumeMachPortForKernelMount, "machPortForKernelMountUse")
K(FSModuleIdentityAttributeActivateOptionSyntax, "FSActivateOptionSyntax")
K(FSModuleIdentityAttributeAlwaysIgnoreOwnership, "FSVolumeAlwaysIgnoreOwnership")
K(FSModuleIdentityAttributeCheckOptionSyntax, "FSCheckOptionSyntax")
K(FSModuleIdentityAttributeFormatOptionSyntax, "FSFormatOptionSyntax")
K(FSModuleIdentityAttributeMediaTypes, "FSMediaTypes")
K(FSModuleIdentityAttributePersonalities, "FSPersonalities")
K(FSModuleIdentityAttributeRequiresSecurityScopedPathURLResources, "FSRequiresSecurityScopedPathURLResources")
K(FSModuleIdentityAttributeShortName, "FSShortName")
K(FSModuleIdentityAttributeSupportedSchemes, "FSSupportedSchemes")
K(FSModuleIdentityAttributeSupportsBlockResources, "FSSupportsBlockResources")
K(FSModuleIdentityAttributeSupportsGenericURLs, "FSSupportsGenericURLResources")
K(FSModuleIdentityAttributeSupportsKOIO, "FSSupportsKernelOffloadedIO")
K(FSModuleIdentityAttributeSupportsKOIO_OLD, "FSSupportsKOIO")
K(FSModuleIdentityAttributeSupportsPathURLs, "FSSupportsPathURLs")
K(FSModuleIdentityAttributeSupportsServerURLs, "FSSupportsServerURLs")
K(FSTaskParameterConstantForceLoad, "-f")
K(FSTaskParameterConstantOptionReadOnly, "rdonly")
K(FSTaskPurposeActivate, "FSTaskActivate")
K(FSTaskPurposeAddVolume, "FSTaskAddVolume")
K(FSTaskPurposeCheck, "FSTaskCheck")
K(FSTaskPurposeDeactivate, "FSTaskDeactivate")
K(FSTaskPurposeFormat, "FSTaskFormat")
K(FSTaskPurposeLoad, "FSTaskLoad")
K(FSTaskPurposeProbe, "FSTaskProbe")
K(FSTaskPurposeRemoveVolume, "FSTaskRemoveVolume")
K(FSTaskPurposeUnload, "FSTaskUnload")
K(FSTaskStateCanceled, "FSTaskCanceled")
K(FSTaskStateFinished, "FSTaskFinished")
K(FSTaskStatePaused, "FSTaskPaused")
K(FSTaskStateRunning, "FSTaskRunning")
K(FSTaskStateStarting, "FSTaskStarting")
