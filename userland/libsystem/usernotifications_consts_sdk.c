/*
 * mOS libSystem — UserNotifications: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o UserNotifications do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(UNNotificationAttachmentOptionsThumbnailTimeKey, "thumbnailTime")

/* exportadas sem header */
K(UNLogDeveloperAPIDomainDescriptionBadging, "-[UNUserNotificationCenter setBadgeCount:(NSInteger) error:(NSError *)]")
K(UNLogDeveloperAPIDomainDescriptionCommunication, "-[UNNotificationContent contentByUpdatingWithProvider:(id<UNNotificationContentProviding>) error:(NSError *)]")
K(UNLogDeveloperAPIDomainDescriptionFirstPartyWarning, "(<UserNotifications | All>: warning to internal client)")
K(UNNotificationActionTextInputButtonTitleKey, "UNNotificationActionTextInputButtonTitle")
K(UNNotificationActionTextInputPlaceholderKey, "UNNotificationActionTextInputPlaceholder")
K(UNNotificationAttachmentOptionsHiddenFromDefaultExpandedViewKey, "hidden")
K(UNNotificationAttachmentUserInfoDataKey, "data")
K(UNNotificationAttachmentUserInfoIdentityImageStyleKey, "identityImageStyle")
K(UNNotificationAttachmentUserInfoPurposeKey, "purpose")
K(UNNotificationAttachmentUserInfoRelocationUUIDKey, "relocationUUID")
K(UNNotificationFollowActivityActionIdentifier, "com.apple.UNNotificationFollowActivityActionIdentifier")
K(UNNotificationIconCalendarKey, "NotificationIconCalendarKey")
K(UNNotificationIconDateComponentsKey, "NotificationIconDateComponents")
K(UNNotificationIconDateFormatKey, "NotificationIconDateFormatKey")
K(UNNotificationSandboxExtensionClassGenericReadOnly, "com.apple.app-sandbox.read-only")
K(UNNotificationSandboxExtensionClassGenericReadWrite, "com.apple.app-sandbox.read-write")
K(UNNotificationSilenceActionIdentifier, "com.apple.UNNotificationSilenceActionIdentifier")
K(UNOneTimeCodeMachServiceName, "com.apple.UserNotifications.OneTimeCodeService")
K(UNUserNotificationDaemonServiceName, "com.apple.usernotifications.listener")
K(UNUserNotificationServiceName, "com.apple.usernotifications.usernotificationservice")
K(_UNNotificationContentTypeAirDrop, "UNNotificationContentTypeAirDrop")
K(_UNNotificationContentTypeCallOther, "UNNotificationContentTypeCallOther")
K(_UNNotificationContentTypeDefault, "UNNotificationContentTypeDefault")
K(_UNNotificationContentTypeIncomingCall, "UNNotificationContentTypeIncomingCall")
K(_UNNotificationContentTypeIntercom, "UNNotificationContentTypeIntercom")
K(_UNNotificationContentTypeMessagingDirect, "UNNotificationContentTypeMessagingDirect")
K(_UNNotificationContentTypeMessagingGroup, "UNNotificationContentTypeMessagingGroup")
K(_UNNotificationContentTypeMissedCall, "UNNotificationContentTypeMissedCall")
K(_UNNotificationContentTypeVoicemail, "UNNotificationContentTypeVoicemail")
K(kUNResponseContextArchivedUserNotificationKey, "UNResponseContextArchivedUserNotificationKey")
