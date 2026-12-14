/*
 * mOS libSystem — CoreDisplay: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o CoreDisplay do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(kCDDisplayPresetBT2020CapableKey, "PresetBT2020Capable")
K(kCDDisplayPresetColorSpaceKey, "PresetColorSpace")
K(kCDDisplayPresetDescriptionKey, "PresetDescription")
K(kCDDisplayPresetHostDefaultSliderBrightnessKey, "PresetHostDefaultSliderBrightness")
K(kCDDisplayPresetHostDisableAutoBlackLevelKey, "PresetHostDisableAutoBlackLevel")
K(kCDDisplayPresetHostDisableAutoBrightnessKey, "PresetHostDisableAutoBrightness")
K(kCDDisplayPresetHostDisableHarmonyKey, "PresetHostDisableHarmony")
K(kCDDisplayPresetHostDisableNightShiftKey, "PresetHostDisableNightShift")
K(kCDDisplayPresetHostHighPrecision, "PresetHostHighPrecision")
K(kCDDisplayPresetHostMaxSliderBrightnessKey, "PresetHostMaxSliderBrightness")
K(kCDDisplayPresetHostMinSliderBrightnessKey, "PresetHostMinSliderBrightness")
K(kCDDisplayPresetHostSystemGammaKey, "PresetHostSystemGamma")
K(kCDDisplayPresetHostTargetAmbientBrightnessExcursionKey, "PresetHostTargetAmbientBrightnessExcursion")
K(kCDDisplayPresetHostTargetAmbientBrightnessKey, "PresetHostTargetAmbientBrightness")
K(kCDDisplayPresetMaxHDRLuminanceKey, "PresetMaxHDRLuminance")
K(kCDDisplayPresetMaxSDRLuminanceKey, "PresetMaxSDRLuminance")
K(kCDDisplayPresetMinLuminanceKey, "PresetMinLuminance")
K(kCDDisplayPresetNameKey, "PresetName")
K(kCDDisplayPresetUniqueIDKey, "PresetUniqueID")
K(kCDDisplayPresetValidKey, "PresetValid")
K(kCDDisplayUserAdjustmentDescriptionKey, "UserAdjustmentDescription")
K(kCDDisplayUserAdjustmentExpectedLuminanceKey, "UserAdjustmentExpectedLuminance")
K(kCDDisplayUserAdjustmentExpectedWhitePointXKey, "UserAdjustmentExpectedWhitePointX")
K(kCDDisplayUserAdjustmentExpectedWhitePointYKey, "UserAdjustmentExpectedWhitePointY")
K(kCDDisplayUserAdjustmentFrontAmblientIlluminanceKey, "UserAdjustmentFrontAmblientIlluminance")
K(kCDDisplayUserAdjustmentFrontAmblientWhitePointXKey, "UserAdjustmentFrontAmblientWhitePointX")
K(kCDDisplayUserAdjustmentFrontAmblientWhitePointYKey, "UserAdjustmentFrontAmblientWhitePointY")
K(kCDDisplayUserAdjustmentMeasuredLuminanceScaleFactorKey, "UserAdjustmentMeasuredLuminanceScaleFactor")
K(kCDDisplayUserAdjustmentMeasuredWhitePointXDeltaKey, "UserAdjustmentMeasuredWhitePointXDelta")
K(kCDDisplayUserAdjustmentMeasuredWhitePointYDeltaKey, "UserAdjustmentMeasuredWhitePointYDelta")
K(kCDDisplayUserAdjustmentRearAmblientIlluminanceKey, "UserAdjustmentRearAmblientIlluminance")
K(kCDDisplayUserAdjustmentRearAmblientWhitePointXKey, "UserAdjustmentRearAmblientWhitePointX")
K(kCDDisplayUserAdjustmentRearAmblientWhitePointYKey, "UserAdjustmentRearAmblientWhitePointY")
K(kCDDisplayUserAdjustmentTemperatureKey, "UserAdjustmentTemperature")
K(kCDDisplayUserAdjustmentTimeStampKey, "UserAdjustmentTimeStamp")
