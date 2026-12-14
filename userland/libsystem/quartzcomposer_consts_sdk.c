/*
 * mOS libSystem — QuartzComposer: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o QuartzComposer do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(kC3DGeometryKey, "kMeshKey")
K(kC3DIOSceneSourceAutoAdjustInvalidZRange, "kSceneSourceAdjustInvalidClippingPlanes")
K(kC3DIOSceneSourceAutoLimitMemoryForImages, "kSceneSourceAutoLimitMemoryForImages")
K(kC3DIOSceneSourceCheckConsistency, "kSceneSourceCheckConsistency")
K(kC3DIOSceneSourceCleanupMeshes, "kSceneSourceCleanupMeshes")
K(kC3DIOSceneSourceFlattenScene, "kSceneSourceFlattenScene")
K(kC3DIOSceneSourceInterleaveSources, "kSceneSourceInterleaveSources")
K(kC3DIOSceneSourceMakeSourcesCheaper, "kSceneSourceMakeSourcesCheaper")
K(kC3DIOSceneSourceProcessIsSandboxed, "kSceneSourceProcessIsSandboxed")
K(kC3DIOSceneSourceRemoveAllLights, "kSceneSourceRemoveAllLights")
K(kC3DIOSceneSourceRemoveColorArrays, "kSceneSourceRemoveColorArrays")
K(kC3DIOSceneSourceSplitMeshesForGLES, "kSceneSourceSplitMeshesForGLES")
K(kC3DIOSceneSourceTriggerOptionsForRealtimeViewer, "triggerOptionsForRealtimeViewer")
K(kC3DIOSceneSourceUseSafeMode, "kSceneSourceUseSafeMode")
K(kC3DImageInitFromPath, "initFromPath")
K(kC3DImageLocation, "location")
K(kC3DImageRelativePath, "relativePath")
K(kC3DSceneDidUpdateNotification, "kC3DSceneDidUpdateNotification")
K(kC3DTriggerOptionsForRealtimeViewer, "triggerOptionsForRealtimeViewer")
