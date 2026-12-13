/*
 * mOS libSystem — constantes do CFNetwork que o SDK do macOS publica e o libSystem ainda não exportava:
 * propriedades de stream (FTP, CONNECT, proxy, MPTCP, interface, conexão condicional, TLS/PSK e níveis de segurança
 * por versão de TLS), chaves de CFHost, de cookie (kCFHTTPCookie*), do servidor HTTP (_kCFHTTPServer*), dos recursos
 * FTP (kCFFTPResource*, usadas por CFFTPCreateParsedResourceListing em cfnet_ftp.c), do diagnóstico de rede, de
 * CFURLConnection/CFURLRequest, HSTS, keep-alive de TCP e os métodos de autenticação e protection spaces que a
 * Foundation reexporta (NSURLAuthenticationMethodOAuth, NSURLProtectionSpaceHTTP...).
 *
 * O texto é o mesmo do macOS: o app usa a constante como chave de dicionário de propriedade e compara por isEqual:.
 * Strings constantes imortais, como em cfnetstream.c. As que o macOS publica como char* (as do nsurlsessiond e do
 * diagnóstico) ficam como char*; kCFStreamErrorHTTPConnectionLost é SInt32 (CFHTTPStream.h).
 */
#include "sys.h"
#include "libc.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } nk_t;
#define K(var, text) \
    static nk_t var##_k = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_k;

/* CFNetDiagnosticProtocol */
K(CFNetDiagnosticProtocolFTP, "ftp")
K(CFNetDiagnosticProtocolHTTP, "http")
K(CFNetDiagnosticProtocolIMAP, "imap")
K(CFNetDiagnosticProtocolOSCAR, "oscar")
K(CFNetDiagnosticProtocolSMTP, "smtp")
K(CFNetDiagnosticProtocolUnknown, "unknown")

/* NSServerConfiguration */
K(_NSServerConfigurationOutboundConnectionProxyDictionary, "NSServerConfigurationOutboundConnectionProxyDictionary")
K(_NSServerConfigurationSOCKS5ServerCredentials, "NSServerConfigurationSOCKS5ServerCredentials")

/* NSURLAuthenticationMethod */
K(NSURLAuthenticationMethodOAuth, "NSURLAuthenticationMethodOAuth")
K(NSURLAuthenticationMethodOAuthBearerToken, "NSURLAuthenticationMethodOAuthBearerToken")
K(NSURLAuthenticationMethodPrivateAccessToken, "NSURLAuthenticationMethodPrivateAccessToken")
K(NSURLAuthenticationMethodXMobileMeAuthToken, "NSURLAuthenticationMethodXMobileMeAuthToken")

/* NSURLCredentialStorage */
K(NSURLCredentialStorageRemoveSynchronizableCredentials, "NSURLCredentialStorageRemoveSynchronizableCredentials")

/* NSURLError */
K(_NSURLErrorBlockedTrackerFailureKey, "_NSURLErrorBlockedTrackerFailureKey")
K(_NSURLErrorNWPathKey, "_NSURLErrorNWPathKey")
K(_NSURLErrorNWResolutionReportKey, "_NSURLErrorNWResolutionReportKey")
K(_NSURLErrorPrivacyProxyFailureKey, "_NSURLErrorPrivacyProxyFailureKey")
K(_NSURLErrorVPNInactiveFailureKey, "_NSURLErrorVPNInactiveFailureKey")
K(_NSURLErrorWebSocketHandshakeFailureReasonKey, "_NSURLErrorWebSocketHandshakeFailureReasonKey")

/* NSURLProtectionSpace */
K(NSURLProtectionSpaceFTP, "ftp")
K(NSURLProtectionSpaceHTTP, "http")
K(NSURLProtectionSpaceHTTPS, "https")

/* NSURLSession */
K(NSURLSessionProxyErrorDomain, "NSURLSessionProxyErrorDomain")
K(NSURLSessionSourceApplicationBundleIdentifierIsExternal, "NSURLSessionSourceApplicationBundleIdentifierIsExternal")
K(NSURLSessionTaskOriginalStartTimeKey, "NSURLSessionTaskOriginalStartTimeKey")
K(NSURLSessionUploadTaskResumeData, "NSURLSessionUploadTaskResumeData")

/* kATS */
K(_kATSAllowsArbitraryLoadsForMediaKey, "NSAllowsArbitraryLoadsForMedia")

/* kCF */
K(kCFDNSServiceFailureKey, "kCFDNSServiceFailureKey")
K(kCFErrorDomainWinSock, "kCFErrorDomainWinSock")
K(kCFHTTPRedirectionResponse, "kCFHTTPRedirectionResponse")

/* kCFFTP */
K(kCFFTPResourceGroup, "kCFFTPResourceGroup")
K(kCFFTPResourceLink, "kCFFTPResourceLink")
K(kCFFTPResourceModDate, "kCFFTPResourceModDate")
K(kCFFTPResourceMode, "kCFFTPResourceMode")
K(kCFFTPResourceName, "kCFFTPResourceName")
K(kCFFTPResourceOwner, "kCFFTPResourceOwner")
K(kCFFTPResourceSize, "kCFFTPResourceSize")
K(kCFFTPResourceType, "kCFFTPResourceType")
K(kCFFTPStatusCodeKey, "kCFFTPStatusCodeKey")

/* kCFHTTPCookie */
K(kCFHTTPCookieDomain, "Domain")
K(kCFHTTPCookieLocalFileDomain, ".^filecookies^")
K(kCFHTTPCookieName, "Name")
K(kCFHTTPCookiePath, "Path")
K(kCFHTTPCookieValue, "Value")

/* kCFHTTPCookiePolicy */
K(_kCFHTTPCookiePolicyPropertyIsTopLevelNavigation, "_kCFHTTPCookiePolicyPropertyIsTopLevelNavigation")
K(_kCFHTTPCookiePolicyPropertySiteForCookies, "_kCFHTTPCookiePolicyPropertySiteForCookies")

/* kCFHTTPServer */
K(_kCFHTTPServerAllInterfacesIdentifier, "all")
K(_kCFHTTPServerAllowAnonymousServer, "kCFHTTPServerAllowAnonymousServer")
K(_kCFHTTPServerBoundInterfaceIdentifier, "kCFHTTPServerBoundInterfaceIdentifier")
K(_kCFHTTPServerConnectionClientTrust, "kCFHTTPServerConnectionClientTrust")
K(_kCFHTTPServerConnectionMaxRequestBufferSize, "kCFHTTPServerConnectionMaxBufferSize")
K(_kCFHTTPServerConnectionPeer, "kCFHTTPServerConnectionPeer")
K(_kCFHTTPServerConnectionPeerCerts, "kCFHTTPServerConnectionPeerCerts")
K(_kCFHTTPServerConnectionServer, "kCFHTTPServerConnectionServer")
K(_kCFHTTPServerErrorDomain, "kCFHTTPServerErrorDomain")
K(_kCFHTTPServerFailingRequest, "kCFHTTPServerFailingRequest")
K(_kCFHTTPServerFailingResponse, "kCFHTTPServerFailingResponse")
K(_kCFHTTPServerHTTPServiceType, "_http._tcp")
K(_kCFHTTPServerIdleTimeout, "kCFHTTPServerIdleTimeout")
K(_kCFHTTPServerKeychain, "kCFHTTPServerKeychain")
K(_kCFHTTPServerName, "kCFHTTPServerName")
K(_kCFHTTPServerRequestConnection, "kCFHTTPServerRequestConnection")
K(_kCFHTTPServerRequestHTTPVersion, "kCFHTTPServerRequestHTTPVersion")
K(_kCFHTTPServerRequestHeaderOrderKey, "kCFHTTPServerRequestHeaderOrder")
K(_kCFHTTPServerRequestHeaderValuesKey, "kCFHTTPServerRequestHeaderValues")
K(_kCFHTTPServerRequestHeaders, "kCFHTTPServerRequestHeaders")
K(_kCFHTTPServerRequestMethod, "kCFHTTPServerRequestMethod")
K(_kCFHTTPServerRequestPath, "kCFHTTPServerRequestPath")
K(_kCFHTTPServerRequestURL, "kCFHTTPServerRequestURL")
K(_kCFHTTPServerRequireClientCertificate, "kCFHTTPServerRequireClientCertificate")
K(_kCFHTTPServerResponseConnection, "kCFHTTPServerResponseConnection")
K(_kCFHTTPServerResponseMessage, "kCFHTTPServerResponseMessage")
K(_kCFHTTPServerResponseRequest, "kCFHTTPServerResponseRequest")
K(_kCFHTTPServerReuseLocalAddress, "kCFHTTPServerReuseLocalAddress")
K(_kCFHTTPServerSSLSettings, "kCFHTTPServerSSLSettings")
K(_kCFHTTPServerServerIdentity, "kCFHTTPServerServerIdentity")
K(_kCFHTTPServerServerTrustChain, "kCFHTTPServerServerTrustChain")
K(_kCFHTTPServerServicePort, "kCFHTTPServerServicePort")
K(_kCFHTTPServerServiceType, "kCFHTTPServerServiceType")
K(_kCFHTTPServerStreamSSLSettings, "kCFHTTPServerStreamSSLSettings")
K(_kCFHTTPServerWatchdogTimeout, "kCFHTTPServerWatchdogTimeout")

/* kCFHost */
K(_kCFHostByPassMasterAddressLookupString, "_kCFHostByPassMasterAddressLookup")
K(_kCFHostConnectByNamePortString, "_kCFHostConnectByNamePort")
K(_kCFHostIPv4AddressesString, "_kCFHostIPv4Addresses")
K(_kCFHostIPv6AddressesString, "_kCFHostIPv6Addresses")
K(_kCFHostMasterAddressLookupString, "_kCFHostMasterAddressLookup")
K(kCFHostAddressesString, "kCFHostAddresses")
K(kCFHostNamesString, "kCFHostNames")
K(kCFHostReachabilityString, "kCFHostReachability")

/* kCFNetDiagnosticPingOption */
K(kCFNetDiagnosticPingOptionDataLength, "kCFNetDiagnosticPingOptionDataLength")
K(kCFNetDiagnosticPingOptionPacketCount, "kCFNetDiagnosticPingOptionPacketCount")
K(kCFNetDiagnosticPingOptionTimeout, "kCFNetDiagnosticPingOptionTimeout")
K(kCFNetDiagnosticPingOptionTrafficClass, "kCFNetDiagnosticPingOptionTrafficClass")
K(kCFNetDiagnosticPingOptionTypeOfService, "kCFNetDiagnosticPingOptionTypeOfService")

/* kCFNetworkHSTS */
K(_kCFNetworkHSTSExpiry, "_kCFNetworkHSTSExpiry")
K(_kCFNetworkHSTSIncludeSubDomains, "_kCFNetworkHSTSIncludeSubDomains")
K(_kCFNetworkHSTSPreloaded, "_kCFNetworkHSTSPreloaded")

/* kCFNullHost */
K(_kCFNullHostInfoTypeString, "_kCFNullHostInfoType")

/* kCFSOCKS */
K(kCFSOCKSNegotiationMethodKey, "kCFSOCKSNegotiationMethodKey")
K(kCFSOCKSStatusCodeKey, "kCFSOCKSStatusCodeKey")
K(kCFSOCKSVersionKey, "kCFSOCKSVersionKey")

/* kCFStreamError */
K(_kCFStreamErrorCodeKey, "_kCFStreamErrorCodeKey")
K(_kCFStreamErrorDomainKey, "_kCFStreamErrorDomainKey")

/* kCFStreamNetworkServiceType */
K(kCFStreamNetworkServiceTypeBackgroundSystemInitiated, "kCFStreamNetworkServiceTypeBackgroundSystemInitiated")
K(kCFStreamNetworkServiceTypeNetworkControl, "kCFStreamNetworkServiceTypeNetworkControl")
K(kCFStreamNetworkServiceTypeOAM, "kCFStreamNetworkServiceTypeOAM")

/* kCFStreamProperty */
K(_kCFStreamPropertyAllowConstrainedNetworkAccess, "_kCFStreamPropertyAllowConstrainedNetworkAccess")
K(_kCFStreamPropertyAllowExpensiveAccess, "_kCFStreamPropertyAllowExpensiveAccess")
K(_kCFStreamPropertyConnectionIsExpensive, "_kCFStreamPropertyConnectionIsExpensive")
K(_kCFStreamPropertyConnectionStatistics, "_kCFStreamPropertyConnectionStatistics")
K(_kCFStreamPropertyConnectionViabilityChangedBlock, "_kCFStreamPropertyConnectionViabilityChangedBlock")
K(_kCFStreamPropertyDNSIncludeAWDL, "_kCFStreamPropertyDNSIncludeAWDL")
K(_kCFStreamPropertyDNSIncludeP2P, "_kCFStreamPropertyDNSIncludeP2P")
K(_kCFStreamPropertyEnableConnectionStatistics, "_kCFStreamPropertyEnableConnectionStatistics")
K(_kCFStreamPropertyIndefiniteConnectionKickInterval, "_kCFStreamPropertyIndefiniteConnectionKickInterval")
K(_kCFStreamPropertyLargeDownload, "_kCFStreamPropertyLargeDownload")
K(_kCFStreamPropertyLocalAddressPreference, "_kCFStreamPropertyLocalAddressPreference")
K(_kCFStreamPropertyLowThroughputBlock, "_kCFStreamPropertyLowThroughputBlock")
K(_kCFStreamPropertyLowThroughputThreshold, "_kCFStreamPropertyLowThroughputThreshold")
K(_kCFStreamPropertyNPNProtocolsAvailable, "_kCFStreamPropertyNPNProtocolsAvailable")
K(_kCFStreamPropertyNPNSelectedProtocol, "_kCFStreamPropertyNPNSelectedProtocol")
K(_kCFStreamPropertyNoCompanion, "_kCFStreamPropertyNoCompanion")
K(_kCFStreamPropertyPrefersNoProxy, "_kCFStreamPropertyPrefersNoProxy")
K(_kCFStreamPropertyPreventsAppSSO, "_kCFStreamPropertyPreventsAppSSO")
K(_kCFStreamPropertyProhibitInfraWiFi, "_kCFStreamPropertyProhibitInfraWiFi")
K(_kCFStreamPropertyQOSClass, "_kCFStreamPropertyQOSClass")
K(_kCFStreamPropertyRaceTCPQUICForDomains, "_kCFStreamPropertyRaceTCPQUICForDomains")
K(_kCFStreamPropertySSLClientCertificateState, "_kCFStreamPropertySSLClientCertificateState")
K(_kCFStreamPropertySSLClientCertificates, "_kCFStreamPropertySSLClientCertificates")
K(_kCFStreamPropertySSLClientSideAuthentication, "_kCFStreamPropertySSLClientSideAuthentication")
K(_kCFStreamPropertySSLNegotiatedCipher, "_kCFStreamPropertySSLNegotiatedCipher")
K(_kCFStreamPropertySSLNegotiatedProtocol, "_kCFStreamPropertySSLNegotiatedProtocol")
K(_kCFStreamPropertySocketImmediateBufferSize, "_kCFStreamPropertySocketImmediateBufferSize")
K(_kCFStreamPropertySocketImmediateBufferTimeOut, "_kCFStreamPropertySocketImmediateBufferTimeOut")
K(_kCFStreamPropertySocketLowPriorityIO, "_kCFStreamPropertySocketLowPriorityIO")
K(_kCFStreamPropertyTCPAdaptiveReadTimeout, "_kCFStreamPropertyTCPAdaptiveReadTimeout")
K(_kCFStreamPropertyTCPAdaptiveWriteTimeout, "_kCFStreamPropertyTCPAdaptiveWriteTimeout")
K(_kCFStreamPropertyTCPConnectionMetadata, "_kCFStreamPropertyTCPConnectionMetadata")
K(_kCFStreamPropertyTCPInfo, "_kCFStreamPropertyTCPInfo")
K(_kCFStreamPropertyTCPKeepAliveOffload, "_kCFStreamPropertyTCPKeepAliveOffload")
K(_kCFStreamPropertyTCPKeepAliveParameters, "_kCFStreamPropertyTCPKeepAliveParameters")
K(_kCFStreamPropertyWakeReadEvent, "_kCFStreamPropertyWakeReadEvent")
K(_kCFStreamPropertyWatchdogTimeout, "_kCFStreamPropertyWatchdogTimeout")
K(kCFStreamPropertyAccountIdentifier, "kCFStreamPropertyAccountIdentifier")
K(kCFStreamPropertyBoundInterfaceIdentifier, "kCFStreamPropertyBoundInterfaceIdentifier")
K(kCFStreamPropertyConditionalConnectionProperties, "kCFStreamPropertyConditionalConnectionProperties")
K(kCFStreamPropertyConnectionFallbackEnabled, "kCFStreamPropertyConnectionFallbackEnabled")
K(kCFStreamPropertyConnectionFastFallbackEnabled, "kCFStreamPropertyConnectionFastFallbackEnabled")
K(kCFStreamPropertyConnectionIsMultipath, "kCFStreamPropertyConnectionIsMultipath")
K(kCFStreamPropertyDUETConditional, "kCFStreamPropertyDUETConditional")
K(kCFStreamPropertyDataContextIdentifier, "kCFStreamPropertyDataContextIdentifier")
K(kCFStreamPropertyDataContextOnDemand, "kCFStreamPropertyDataContextOnDemand")
K(kCFStreamPropertyHTTPUseSystemProxySettings, "kCFStreamPropertyHTTPUseSystemProxySettings")
K(kCFStreamPropertyIndefiniteConnection, "kCFStreamPropertyIndefiniteConnection")
K(kCFStreamPropertyInterfaceIdentifier, "kCFStreamPropertyInterfaceIdentifier")
K(kCFStreamPropertyOpportunisticConnection, "kCFStreamPropertyOpportunisticConnection")
K(kCFStreamPropertyPersistentConnection, "kCFStreamPropertyPersistentConnection")
K(kCFStreamPropertyProxyLocalBypass, "ExcludeSimpleHostnames")
K(kCFStreamPropertySocketExtendedBackgroundIdleMode, "kCFStreamPropertySocketExtendedBackgroundIdleMode")
K(kCFStreamPropertySocketRemoteHost, "kCFStreamPropertySocketRemoteHost")
K(kCFStreamPropertySocketRemoteNetService, "kCFStreamPropertySocketRemoteNetService")
K(kCFStreamPropertySourceApplication, "kCFStreamPropertySourceApplication")
K(kCFStreamPropertySourceApplicationBundleIdentifier, "kCFStreamPropertySourceApplicationBundleIdentifier")

/* kCFStreamPropertyCONNECT */
K(kCFStreamPropertyCONNECTAdditionalHeaders, "kCFStreamPropertyCONNECTAdditionalHeaders")
K(kCFStreamPropertyCONNECTProxy, "kCFStreamPropertyCONNECTProxy")
K(kCFStreamPropertyCONNECTProxyHost, "kCFStreamPropertyCONNECTProxyHost")
K(kCFStreamPropertyCONNECTProxyPort, "kCFStreamPropertyCONNECTProxyPort")
K(kCFStreamPropertyCONNECTResponse, "kCFStreamPropertyCONNECTResponse")

/* kCFStreamPropertyFTP */
K(_kCFStreamPropertyFTPLogInOnly, "_kCFStreamPropertyFTPLogInOnly")
K(_kCFStreamPropertyFTPRemoveResource, "_kCFStreamPropertyFTPRemoveResource")
K(kCFStreamPropertyFTPAttemptPersistentConnection, "kCFStreamPropertyFTPAttemptPersistentConnection")
K(kCFStreamPropertyFTPFetchResourceInfo, "kCFStreamPropertyFTPFetchResourceInfo")
K(kCFStreamPropertyFTPFileTransferOffset, "kCFStreamPropertyFTPFileTransferOffset")
K(kCFStreamPropertyFTPPassword, "kCFStreamPropertyFTPPassword")
K(kCFStreamPropertyFTPProxy, "kCFStreamPropertyFTPProxy")
K(kCFStreamPropertyFTPProxyHost, "FTPProxy")
K(kCFStreamPropertyFTPProxyPassword, "kCFStreamPropertyFTPProxyPassword")
K(kCFStreamPropertyFTPProxyPort, "FTPPort")
K(kCFStreamPropertyFTPProxyUser, "kCFStreamPropertyFTPProxyUser")
K(kCFStreamPropertyFTPResourceSize, "kCFStreamPropertyFTPResourceSize")
K(kCFStreamPropertyFTPUsePassiveMode, "kCFStreamPropertyFTPUsePassiveMode")
K(kCFStreamPropertyFTPUserName, "kCFStreamPropertyFTPUserName")

/* kCFStreamPropertyMPTCP */
K(kCFStreamPropertyMPTCPConnectedSubflowCount, "kCFStreamPropertyMPTCPConnectedSubflowCount")
K(kCFStreamPropertyMPTCPPrimarySubflowInterfaceName, "kCFStreamPropertyMPTCPPrimarySubflowInterfaceName")
K(kCFStreamPropertyMPTCPSubflowCount, "kCFStreamPropertyMPTCPSubflowCount")
K(kCFStreamPropertyMPTCPSubflowSwitchCounts, "kCFStreamPropertyMPTCPSubflowSwitchCounts")

/* kCFStreamSSL */
K(_kCFStreamSSLDisableEphemeralDiffieHellmanCiphers, "_kCFStreamSSLDisableEphemeralDiffieHellmanCiphers")
K(_kCFStreamSSLShouldSetPeerID, "_kCFStreamSSLShouldSetPeerID")
K(_kCFStreamSSLTrustedLeafCertificates, "_kCFStreamSSLTrustedLeafCertificates")
K(_kCFStreamSSLUseFalseStart, "_kCFStreamSSLUseFalseStart")
K(kCFStreamSSLEnabledCiphers, "kCFStreamSSLEnabledCiphers")
K(kCFStreamSSLPSKIdentity, "kCFStreamSSLPSKIdentity")
K(kCFStreamSSLPSKSharedSecret, "kCFStreamSSLPSKSharedSecret")

/* kCFStreamSocket */
K(_kCFStreamSocketEnableECN, "_kCFStreamSocketEnableECN")
K(_kCFStreamSocketSetNoDelay, "_kCFStreamSocketSetNoDelay")
K(_kCFStreamSocketSetRecvAnyIf, "_kCFStreamSocketSetRecvAnyIf")

/* kCFStreamSocketSecurityLevel */
K(kCFStreamSocketSecurityLevelTLSv1SSLv3, "kCFStreamSocketSecurityLevelTLSv1SSLv3")
K(kCFStreamSocketSecurityLevelTLSv1_0, "kCFStreamSocketSecurityLevelTLSv1_0")
K(kCFStreamSocketSecurityLevelTLSv1_0SSLv3, "kCFStreamSocketSecurityLevelTLSv1_0SSLv3")
K(kCFStreamSocketSecurityLevelTLSv1_1, "kCFStreamSocketSecurityLevelTLSv1_1")
K(kCFStreamSocketSecurityLevelTLSv1_2, "kCFStreamSocketSecurityLevelTLSv1_2")

/* kCFURLCache */
K(_kCFURLCachePartitionKey, "_kCFURLCachePartitionKey")

/* kCFURLConnection */
K(kCFURLConnectionProhibitAuthChallengeUI, "kCFURLConnectionProhibitAuthChallengeUI")
K(kCFURLConnectionSocketStreamProperties, "kCFURLConnectionSocketStreamProperties")
K(kCFURLConnectionSuspensionThreshold, "kCFURLConnectionSuspensionThreshold")
K(kCFURLConnectionURLConnectionProperties, "kCFURLConnectionURLConnectionProperties")

/* kCFURLConnectionProperty */
K(_kCFURLConnectionPropertyATSContext, "_kCFURLConnectionPropertyATSContext")
K(_kCFURLConnectionPropertyATSFrameworkOverrides, "_kCFURLConnectionPropertyATSFrameworkOverrides")
K(_kCFURLConnectionPropertyRespectConnectionClose, "_kCFURLConnectionPropertyRespectConnectionClose")
K(_kCFURLConnectionPropertyShouldReportTimingDataToAWD, "_kCFURLConnectionPropertyShouldReportTimingDataToAWD")
K(_kCFURLConnectionPropertyShouldSniff, "_kCFURLConnectionPropertyShouldSniff")
K(_kCFURLConnectionPropertyTimingDataOptions, "_kCFURLConnectionPropertyTimingDataOptions")
K(kCFURLConnectionPropertyStrictContentLength, "kCFURLConnectionPropertyStrictContentLength")

/* kCFURLCredential */
K(kCFURLCredentialKerberosTicketAllowDelegation, "kCFURLCredentialKerberosTicketAllowDelegation")

/* kCFURLError */
K(_kCFURLErrorAuthFailedResponseKey, "_kCFURLErrorAuthFailedResponseKey")
K(kCFURLErrorFailingURLErrorKey, "NSErrorFailingURLKey")
K(kCFURLErrorFailingURLStringErrorKey, "NSErrorFailingURLStringKey")
K(kCFURLErrorPeerAddressKey, "NSErrorPeerAddressKey")

/* kCFURLRequest */
K(kCFURLRequestAllowAllPOSTCaching, "kCFURLRequestAllowAllPOSTCaching")
K(kCFURLRequestContentDecoderSkipURLCheck, "kCFURLRequestContentDecoderSkipURLCheck")
K(kCFURLRequestDoNotDecodeData, "kCFURLRequestDoNotDecodeData")
K(kCFURLRequestPreAuthXMMeAuthToken, "kCFURLRequestPreAuthXMMeAuthToken")

/* kCFURLStorageSession */
K(_kCFURLStorageSessionIsPrivate, "kCFURLStorageSessionIsPrivate")
K(_kCFURLStorageSessionProcessSharing, "kCFURLStorageSessionProcessSharing")

/* kConditionalConnection */
K(kConditionalConnectionActivityName, "kConditionalConnectionActivityName")
K(kConditionalConnectionClientOptInDiscretionary, "kConditionalConnectionClientOptInDiscretionary")
K(kConditionalConnectionInTransitionalDiscretionaryPeriod, "kConditionalConnectionInTransitionalDiscretionaryPeriod")
K(kConditionalConnectionIsDiscretionary, "kConditionalConnectionIsDiscretionary")
K(kConditionalConnectionIsUpload, "kConditionalConnectionIsUpload")
K(kConditionalConnectionOnBehalfOfPairedDevice, "kConditionalConnectionOnBehalfOfPairedDevice")

/* kConditionalConnectionRequirement */
K(kConditionalConnectionRequirementDiscretionaryElevated, "kConditionalConnectionRequirementDiscretionaryElevated")
K(kConditionalConnectionRequirementDownloadBytes, "kConditionalConnectionRequirementDownloadBytes")
K(kConditionalConnectionRequirementDuetPreClearedMode, "kConditionalConnectionRequirementDuetPreClearedMode")
K(kConditionalConnectionRequirementPowerPluggedIn, "kConditionalConnectionRequirementPowerPluggedIn")
K(kConditionalConnectionRequirementTimeWindowDelay, "kConditionalConnectionRequirementTimeWindowDelay")
K(kConditionalConnectionRequirementTimeWindowDuration, "kConditionalConnectionRequirementTimeWindowDuration")
K(kConditionalConnectionRequirementUploadBytes, "kConditionalConnectionRequirementUploadBytes")
K(kConditionalConnectionRequirementWorkload, "kConditionalConnectionRequirementWorkload")

/* kTCPKeepAliveParameters */
K(_kTCPKeepAliveParametersEnabled, "_kTCPKeepAliveParametersEnabled")
K(_kTCPKeepAliveParametersIdleTime, "_kTCPKeepAliveParametersIdleTime")
K(_kTCPKeepAliveParametersInterval, "_kTCPKeepAliveParametersInterval")

/* outros */
K(CFNetDiagnosticSetName, "SudCnemtjC.")
K(NSHTTPCookieSetByJavaScript, "SetInJavaScript")
K(NSTCPConnectionConditionsUnmetReasonErrorDomain, "NSTCPConnectionConditionsUnmetReasonErrorDomain")

/* ---------------------------------------------------------------- constantes que não são CFString */
/* CFHTTPStream.h: erro do domínio kCFStreamErrorDomainHTTP quando a conexão persistente caiu */
const int kCFStreamErrorHTTPConnectionLost = -4;
/* CFURLResponse: tamanho esperado desconhecido (o -1 de -[NSURLResponse expectedContentLength]) */
const long long kCFURLResponseExpectedContentLengthUnknown = -1;
/* prioridade padrão de carga das tarefas (a NSURLSessionTaskPriorityDefault) */
const double NSURLSessionDefaultLoadingPriority = 0.5;
/* nomes que o macOS publica como char* (notificação do nsurlsessiond e do diagnóstico de rede) */
const char *kNSURLSessionLaunchOnDemandNotificationName = "com.apple.nsurlsessiond-events";
const char *kNSURLSessionLaunchOnDemandClientIdentifierKey = "ClientIdentifier";
const char *kNSURLSessionLaunchOnDemandSessionIdentifierKey = "SessionIdentifier";
const char *CFNetDiagnosticNotifyKey = "com.apple.NetworkDiagnostics.notification";
