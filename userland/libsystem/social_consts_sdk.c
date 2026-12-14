/*
 * mOS libSystem — Social: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o Social do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(SLServiceTypeFacebook, "com.apple.social.facebook")
K(SLServiceTypeLinkedIn, "com.apple.social.linkedin")
K(SLServiceTypeSinaWeibo, "com.apple.social.sinaweibo")
K(SLServiceTypeTencentWeibo, "com.apple.social.tencentweibo")
K(SLServiceTypeTwitter, "com.apple.social.twitter")

/* exportadas sem header */
K(SLErrorDomain, "SLErrorDomain")
K(SLFacebookGraphAPIShouldUseBetaKey, "SLFacebookGraphAPIShouldUseBeta")
K(SLFacebookIgnoreAccessRequests, "SLFacebookIgnoreAccessRequests")
K(SLFacebookLikeInfoFriendCountKey, "friendCount")
K(SLFacebookLikeInfoFriendsKey, "friends")
K(SLFacebookLikeInfoGlobalCountKey, "globalCount")
K(SLFacebookLikeInfoMeKey, "me")
K(SLFacebookPreferencesAppID, "com.apple.social.facebook")
K(SLFacebookRESTAPIShouldUseBetaKey, "SLFacebookRESTAPIShouldUseBeta")
K(SLFacebookVideoUploadSupportEnabledKey, "SLFacebookVideoUploadSupportEnabledKey")
K(SLLinkedInIgnoreAccessRequests, "SLLinkedInIgnoreAccessRequests")
K(SLLinkedInPreferencesAppID, "com.apple.social.linkedin")
K(SLLogLevelKey, "SLLogLevel")
K(SLNotificationChoices, "Choices")
K(SLNotificationDisplayName, "DisplayName")
K(SLNotificationFacebookBundleID, "com.apple.facebook.xpc")
K(SLNotificationKey, "Key")
K(SLNotificationLinkedInBundleID, "com.apple.linkedin.xpc")
K(SLNotificationPrefsDomain, "com.apple.social.notifications")
K(SLNotificationSinaWeiboBundleID, "com.apple.weibo.xpc")
K(SLNotificationTencentWeiboBundleID, "com.apple.tencentweibo.xpc")
K(SLNotificationTwitterBundleID, "com.apple.twitter.xpc")
K(SLNotificationTypeComments, "Comments")
K(SLNotificationTypeDirectMessages, "Direct Messages")
K(SLNotificationTypeFavorites, "Favorites")
K(SLNotificationTypeMentions, "Mentions")
K(SLNotificationTypeRetweets, "Retweets")
K(SLNotificationValue, "Value")
K(SLOutputLevelKey, "SLOutputLevel")
K(SLServiceTypeFacebookInternal, "com.apple.social.facebook")
K(SLServiceTypeFlickr, "com.apple.social.flickr")
K(SLServiceTypeLinkedInInternal, "com.apple.social.linkedin")
K(SLServiceTypeSinaWeiboInternal, "com.apple.social.sinaweibo")
K(SLServiceTypeTencentWeiboInternal, "com.apple.social.tencentweibo")
K(SLServiceTypeTudou, "com.apple.social.tudou")
K(SLServiceTypeTwitterInternal, "com.apple.social.twitter")
K(SLServiceTypeVimeo, "com.apple.social.vimeo")
K(SLServiceTypeYouku, "com.apple.social.youku")
K(SLTudouErrorDomain, "SLTudouErrorDomain")
K(SLYoukuErrorDomain, "SLYoukuErrorDomain")
