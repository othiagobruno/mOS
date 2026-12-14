/*
 * mOS — a parte ObjC do NetworkExtension que o overlay Swift (../*.swift) usa, com os nomes, os seletores, os valores
 * e os nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT) do SDK da Apple, para os nomes mangled saírem iguais
 * ($sSo13NENetworkRuleC16NetworkExtensionE..., $sSo11NEURLFilterC16NetworkExtensionE...). As classes são as do
 * libSystem do mOS (classes_corpus.c, netext_onda5.c, networkextension_onda13.c).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>
#import <Network_mos.h>

#ifndef NS_REFINED_FOR_SWIFT
#define NS_REFINED_FOR_SWIFT __attribute__((swift_private))
#endif

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- provedores */
typedef NS_ENUM(NSInteger, NEProviderStopReason) {
    NEProviderStopReasonNone = 0,
    NEProviderStopReasonUserInitiated = 1,
    NEProviderStopReasonProviderFailed = 2,
    NEProviderStopReasonNoNetworkAvailable = 3,
    NEProviderStopReasonUnrecoverableNetworkChange = 4,
    NEProviderStopReasonProviderDisabled = 5,
    NEProviderStopReasonAuthenticationCanceled = 6,
    NEProviderStopReasonConfigurationFailed = 7,
    NEProviderStopReasonIdleTimeout = 8,
    NEProviderStopReasonConfigurationDisabled = 9,
    NEProviderStopReasonConfigurationRemoved = 10,
    NEProviderStopReasonSuperceded = 11,
    NEProviderStopReasonUserLogout = 12,
    NEProviderStopReasonUserSwitch = 13,
    NEProviderStopReasonConnectionFailed = 14,
    NEProviderStopReasonSleep = 15,
    NEProviderStopReasonAppUpdate = 16,
    NEProviderStopReasonInternalError = 17,
};

@interface NEProvider : NSObject
@end
@interface NETunnelProvider : NEProvider
@end
@interface NEPacketTunnelProvider : NETunnelProvider
@property (readonly, nullable) nw_interface_t virtualInterface NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- regras de rede */
typedef NS_ENUM(NSInteger, NETrafficDirection) {
    NETrafficDirectionAny = 0,
    NETrafficDirectionInbound = 1,
    NETrafficDirectionOutbound = 2,
};

@class NENetworkRule;
typedef NS_ENUM(NSInteger, NENetworkRuleProtocol) {
    NENetworkRuleProtocolAny = 0,
    NENetworkRuleProtocolTCP = 1,
    NENetworkRuleProtocolUDP = 2,
} NS_SWIFT_NAME(NENetworkRule.Protocol);

@interface NENetworkRule : NSObject
- (instancetype)initWithDestinationNetworkEndpoint:(nw_endpoint_t)networkEndpoint prefix:(NSUInteger)destinationPrefix
                                          protocol:(NENetworkRuleProtocol)protocol
    NS_SWIFT_NAME(init(__destinationNetworkEndpoint:prefix:protocol:));
- (instancetype)initWithDestinationHostEndpoint:(nw_endpoint_t)hostEndpoint protocol:(NENetworkRuleProtocol)protocol
    NS_SWIFT_NAME(init(__destinationHostEndpoint:protocol:));
- (instancetype)initWithRemoteNetworkEndpoint:(nullable nw_endpoint_t)remoteNetwork remotePrefix:(NSUInteger)remotePrefix
                         localNetworkEndpoint:(nullable nw_endpoint_t)localNetwork localPrefix:(NSUInteger)localPrefix
                                     protocol:(NENetworkRuleProtocol)protocol direction:(NETrafficDirection)direction
    NS_SWIFT_NAME(init(__remoteNetworkEndpoint:remotePrefix:localNetworkEndpoint:localPrefix:protocol:direction:));
@property (readonly, nullable) nw_endpoint_t matchRemoteHostOrNetworkEndpoint NS_REFINED_FOR_SWIFT;
@property (readonly, nullable) nw_endpoint_t matchLocalNetworkEndpoint NS_REFINED_FOR_SWIFT;
@property (readonly) NSUInteger matchRemotePrefix;
@property (readonly) NSUInteger matchLocalPrefix;
@property (readonly) NENetworkRuleProtocol matchProtocol;
@property (readonly) NETrafficDirection matchDirection;
@end

/* ---------------------------------------------------------------- fluxos de proxy de app */
@interface NEAppProxyFlow : NSObject
- (void)openWithLocalFlowEndpoint:(nullable nw_endpoint_t)localEndpoint
                completionHandler:(void (^)(NSError *_Nullable error))completionHandler
    NS_SWIFT_NAME(__open(withLocalFlowEndpoint:completionHandler:));
- (void)setMetadata:(nw_parameters_t)parameters NS_SWIFT_NAME(__setMetadata(_:));
@property (copy, nullable) nw_interface_t networkInterface NS_REFINED_FOR_SWIFT;
@end
@interface NEAppProxyTCPFlow : NEAppProxyFlow
/* nonnull no SDK; aqui nullable: o fluxo que o sistema não entregou não tem destino */
@property (readonly, nullable) nw_endpoint_t remoteFlowEndpoint NS_REFINED_FOR_SWIFT;
@end
@interface NEAppProxyUDPFlow : NEAppProxyFlow
- (void)readDatagramsAndFlowEndpointsWithCompletionHandler:
    (void (^)(NSArray<NSData *> *_Nullable datagrams, NSArray<nw_endpoint_t> *_Nullable remoteEndpoints,
              NSError *_Nullable error))completionHandler NS_SWIFT_NAME(__readDatagramsAndFlowEndpoints(completionHandler:));
- (void)writeDatagrams:(NSArray<NSData *> *)datagrams sentByFlowEndpoints:(NSArray<nw_endpoint_t> *)remoteEndpoints
     completionHandler:(void (^)(NSError *_Nullable error))completionHandler
    NS_SWIFT_NAME(__writeDatagrams(_:sentByFlowEndpoints:completionHandler:));
@property (readonly, nullable) nw_endpoint_t localFlowEndpoint NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- filtros */
@interface NEFilterFlow : NSObject
@end
@interface NEFilterSocketFlow : NEFilterFlow
@property (readonly, nullable) nw_endpoint_t remoteFlowEndpoint NS_REFINED_FOR_SWIFT;
@property (readonly, nullable) nw_endpoint_t localFlowEndpoint NS_REFINED_FOR_SWIFT;
@end
@interface NEFilterProvider : NEProvider
@end
@interface NEFilterPacketContext : NSObject
@end
@class NEFilterPacketProvider;
typedef NS_ENUM(NSInteger, NEFilterPacketProviderVerdict) {
    NEFilterPacketProviderVerdictAllow = 0,
    NEFilterPacketProviderVerdictDrop = 1,
    NEFilterPacketProviderVerdictDelay = 2,
} NS_SWIFT_NAME(NEFilterPacketProvider.Verdict);
typedef NEFilterPacketProviderVerdict (^NEFilterPacketHandler)(NEFilterPacketContext *context, nw_interface_t interface,
                                                               NETrafficDirection direction, const void *packetBytes,
                                                               const size_t packetLength);
@interface NEFilterPacketProvider : NEFilterProvider
@property (strong, nullable) NEFilterPacketHandler packetHandler NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- filtro de URL */
@class NEURLFilter;
typedef NS_ENUM(NSInteger, NEURLFilterVerdict) {
    NEURLFilterVerdictUnknown = 1,
    NEURLFilterVerdictAllow = 2,
    NEURLFilterVerdictDeny = 3,
} NS_SWIFT_NAME(NEURLFilter.Verdict);
@interface NEURLFilter : NSObject
+ (void)verdictForURL:(NSURL *)url completionHandler:(void (^)(NEURLFilterVerdict result))completionHandler
    NS_SWIFT_NAME(__verdict(for:completionHandler:));
@end

/* ---------------------------------------------------------------- helper de hotspot */
@interface NEHotspotHelperCommand : NSObject
/* nonnull no SDK; aqui nullable: o comando que o sistema não entregou não tem interface */
@property (readonly, nullable) nw_interface_t interface NS_REFINED_FOR_SWIFT;
@end
@interface NEHotspotHelperResponse : NSObject
@end

/* ---------------------------------------------------------------- IKEv2 */
typedef NS_ENUM(NSInteger, NEVPNIKEv2PostQuantumKeyExchangeMethod) {
    NEVPNIKEv2PostQuantumKeyExchangeMethodNone = 0,
    NEVPNIKEv2PostQuantumKeyExchangeMethod36 = 36,
    NEVPNIKEv2PostQuantumKeyExchangeMethod37 = 37,
};
@interface NEVPNIKEv2SecurityAssociationParameters : NSObject
@property (copy) NSArray<NSNumber *> *postQuantumKeyExchangeMethods NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- preferências do app (foundation.c do libSystem;
 * o Foundation.h do SDK do mOS não declara a classe) */
@interface NSUserDefaults : NSObject
@property (class, readonly, strong) NSUserDefaults *standardUserDefaults;
- (nullable NSData *)dataForKey:(NSString *)defaultName;
- (void)setObject:(nullable id)value forKey:(NSString *)defaultName;
- (void)removeObjectForKey:(NSString *)defaultName;
- (BOOL)synchronize;
@end

NS_ASSUME_NONNULL_END
