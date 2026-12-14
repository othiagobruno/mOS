/*
 * mOS libSystem — AudioToolbox: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o AudioToolbox do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(kAudioSessionInputRoute_BluetoothHFP, "MicrophoneBluetooth")
K(kAudioSessionInputRoute_BuiltInMic, "MicrophoneBuiltIn")
K(kAudioSessionInputRoute_HeadsetMic, "MicrophoneWired")
K(kAudioSessionInputRoute_LineIn, "LineIn")
K(kAudioSessionInputRoute_USBAudio, "USBInput")
K(kAudioSessionOutputRoute_AirPlay, "AirPlay")
K(kAudioSessionOutputRoute_BluetoothA2DP, "BluetoothA2DPOutput")
K(kAudioSessionOutputRoute_BluetoothHFP, "BluetoothHFPOutput")
K(kAudioSessionOutputRoute_BuiltInReceiver, "Receiver")
K(kAudioSessionOutputRoute_BuiltInSpeaker, "Speaker")
K(kAudioSessionOutputRoute_HDMI, "HDMIOutput")
K(kAudioSessionOutputRoute_Headphones, "Headphones")
K(kAudioSessionOutputRoute_LineOut, "LineOut")
K(kAudioSessionOutputRoute_USBAudio, "USBOutput")
K(kAudioSession_AudioRouteChangeKey_CurrentRouteDescription, "ActiveAudioRouteDidChange_NewDetailedRoute")
K(kAudioSession_AudioRouteChangeKey_PreviousRouteDescription, "ActiveAudioRouteDidChange_OldDetailedRoute")
K(kAudioSession_AudioRouteKey_Inputs, "RouteDetailedDescription_Inputs")
K(kAudioSession_AudioRouteKey_Outputs, "RouteDetailedDescription_Outputs")
K(kAudioSession_AudioRouteKey_Type, "RouteDetailedDescription_PortType")
K(kAudioSession_InputSourceKey_Description, "input source name")
K(kAudioSession_InputSourceKey_ID, "input source ID")
K(kAudioSession_OutputDestinationKey_Description, "output destination name")
K(kAudioSession_OutputDestinationKey_ID, "output destination ID")
K(kAudioSession_RouteChangeKey_Reason, "OutputDeviceDidChange_Reason")
