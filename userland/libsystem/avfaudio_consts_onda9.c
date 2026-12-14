/*
 * mOS libSystem — AVFAudio (onda 9): as constantes de texto públicas do AVAudioSession que faltavam (portas, modos,
 * padrões polares, orientação e posição de fonte de dados, nomes de notificação e chaves de userInfo), mais a
 * AVExtendedNoteOnEventDefaultInstrument do AVMusicEvents.h. Cada valor é o que o AVFAudio do macOS guarda no símbolo
 * (lido do próprio framework no host, não inventado; repare que AVAudioSessionSpatialAudioEnabledKey vale
 * "AVAudioSessionSpatializationEnabledKey"). As constantes do AVAudioSession existem no macOS para o código
 * Catalyst/iOS: o AVAudioSession do libSystem (avfaudio.c) responde com essas mesmas strings.
 * Só as que aparecem nos headers públicos do SDK; as sem declaração pública (categorias e modos internos) ficam de fora.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk9_t;
#define K9(var, text) static cfk9_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K9(AVAudioSessionAvailableInputsChangeNotification, "AVAudioSessionAvailableInputsChangeNotification")
K9(AVAudioSessionDeactivationContextKey, "AVAudioSessionDeactivationContextKey")
K9(AVAudioSessionDidBecomeActiveNotification, "AVAudioSessionDidBecomeActiveNotification")
K9(AVAudioSessionDidBecomeInactiveNotification, "AVAudioSessionDidBecomeInactiveNotification")
K9(AVAudioSessionInterruptionWasSuspendedKey, "AVAudioSessionInterruptionWasSuspendedKey")
K9(AVAudioSessionLocationLower, "Lower")
K9(AVAudioSessionLocationUpper, "Upper")
K9(AVAudioSessionMicrophoneInjectionCapabilitiesChangeNotification, "AVAudioSessionMicrophoneInjectionCapabilitiesChangeNotification")
K9(AVAudioSessionMicrophoneInjectionIsAvailableKey, "AVAudioSessionMicrophoneInjectionIsAvailableKey")
K9(AVAudioSessionModeDualRoute, "AVAudioSessionModeDualRoute")
K9(AVAudioSessionModeShortFormVideo, "AVAudioSessionModeShortFormVideo")
K9(AVAudioSessionMuteStateKey, "AVAudioSessionMuteStateKey")
K9(AVAudioSessionOrientationLeft, "Left")
K9(AVAudioSessionOrientationRight, "Right")
K9(AVAudioSessionOutputMuteStateChangeNotification, "AVAudioSessionOutputMuteStateChangeNotification")
K9(AVAudioSessionPolarPatternCardioid, "Cardioid")
K9(AVAudioSessionPolarPatternOmnidirectional, "Omnidirectional")
K9(AVAudioSessionPolarPatternStereo, "Stereo")
K9(AVAudioSessionPolarPatternSubcardioid, "Subcardioid")
K9(AVAudioSessionPortAVB, "AVB")
K9(AVAudioSessionPortAirPlay, "AirPlay")
K9(AVAudioSessionPortContinuityMicrophone, "ContinuityMicrophone")
K9(AVAudioSessionPortDisplayPort, "DisplayPort")
K9(AVAudioSessionPortFireWire, "FireWire")
K9(AVAudioSessionPortLineIn, "LineIn")
K9(AVAudioSessionPortMediaDeviceExtension, "MediaDeviceExtension")
K9(AVAudioSessionPortPCI, "PCI")
K9(AVAudioSessionPortThunderbolt, "Thunderbolt")
K9(AVAudioSessionPortUSBAudio, "USBAudio")
K9(AVAudioSessionPortVirtual, "Virtual")
K9(AVAudioSessionRenderingCapabilitiesChangeNotification, "AVAudioSessionRenderingCapabilitiesChangeNotification")
K9(AVAudioSessionRenderingModeChangeNotification, "AVAudioSessionRenderingModeChangeNotification")
K9(AVAudioSessionRenderingModeNewRenderingModeKey, "AVAudioSessionRenderingModeNewRenderingModeKey")
K9(AVAudioSessionResumptionContextKey, "AVAudioSessionResumptionContextKey")
K9(AVAudioSessionResumptionRecommendationNotification, "AVAudioSessionResumptionRecommendationNotification")
K9(AVAudioSessionSilenceSecondaryAudioHintTypeKey, "AVAudioSessionSilenceSecondaryAudioHintTypeKey")
K9(AVAudioSessionSpatialAudioEnabledKey, "AVAudioSessionSpatializationEnabledKey")
K9(AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification, "AVAudioSessionSpatialPlaybackCapabilitiesChangedNotification")
K9(AVAudioSessionUserIntentToUnmuteOutputNotification, "AVAudioSessionUserIntentToUnmuteOutputNotification")

/* AVMusicEvents.h: o instrumento padrão de AVExtendedNoteOnEvent (UInt32, todos os bits ligados) */
const unsigned int AVExtendedNoteOnEventDefaultInstrument = 0xFFFFFFFFu;
