/*
 * mOS libSystem — CryptoTokenKit: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o CryptoTokenKit do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(TKErrorDomain, "CryptoTokenKit")

/* exportadas sem header */
K(TKAccessControlProtectionTokenIDKey, "tkid")
K(TKClientTokenKeyAttributeECCompactable, "ECCompactable")
K(TKClientTokenParameterAuthenticationContextProvidedBySecCaller, "authenticationContextProvidedBySecCaller")
K(TKClientTokenParameterCallerPID, "callerPID")
K(TKClientTokenParameterForceSystemSession, "forceSystemSession")
K(TKClientTokenParameterPIN, "PIN")
K(TKClientTokenServerPortName, "com.apple.ctkd.token-client")
K(TKEntitlementSlotType, "com.apple.ctk.slottype")
K(TKNFCSlotName, "Built-in NFC Slot")
K(TKNotifyNameFirstSlot, "com.apple.ctk.first-slot")
K(TKProtocolSlotClientName, "com.apple.ctkd.slot-client")
K(TKProtocolSlotRegistryName, "com.apple.ctkd.slot-registry")
K(TKProtocolTokenPairingNotificationName, "com.apple.ctkbind-notification")
K(TKRegisterOptionRemoveObjects, "remove-objects")
K(TKSlotServerStartedNotification, "com.apple.ctkd.slot-server-started")
K(TKSlotTypeSmartCard, "smartcard")
K(TKSmartCardPreferencesDisabledTokensKey, "DisabledTokens")
K(TKSmartCardPreferencesDomain, "com.apple.security.smartcard")
K(TKSmartCardPreferencesPreloadedTokensKey, "PreloadedTokens")
K(TKSmartCardRegistrationClientName, "com.apple.ctkd.smartcardregistration-client")
K(TKSmartCardSessionEndPolicyKey, "endpolicy")
K(TKSmartCardSessionProtocol, "protocol")
K(TKSmartCardSessionSensitive, "sensitive")
K(TKSmartCardSlotATR, "atr")
K(TKSmartCardSlotPowerStateKey, "power")
K(TKSmartCardSlotPreviousStateKey, "prevstate")
K(TKSmartCardSlotShareStateKey, "share")
K(TKSmartCardSlotStateKey, "state")
K(TKTokenClassDriverApplicationIDKey, "com.apple.ctk.aid")
K(TKTokenClassDriverClassIDKey, "com.apple.ctk.class-id")
K(TKTokenClassDriverClassNameKey, "com.apple.ctk.driver-class")
K(TKTokenClassDriverConsoleUserOnly, "com.apple.ctk.consoleUserOnly")
K(TKTokenClassDriverProprietaryCardUsage, "com.apple.ctk.proprietaryCardUsage")
K(TKTokenTypeKey, "com.apple.ctk.token-type")
K(TKTokenWatcherServerStartedNotification, "com.apple.ctkd.watcher-started")
K(TKTransportSlotName, "name")
K(TKTransportSlotParameters, "params")
K(TKUnderlyingAKSErrorKey, "AKSError")
K(TKUserSecretTriesLeftErrorKey, "userSecretTriesLeft")
K(kTKTokenAccessUserPromptInfo, "kTKTokenAccessUserPromptInfo")
