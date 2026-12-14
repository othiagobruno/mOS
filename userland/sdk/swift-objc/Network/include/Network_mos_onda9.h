/*
 * mOS — onda 9 do overlay Swift do Network.framework: o NSURLSessionConfiguration do libSystem
 * (userland/libsystem/nsurlsession.c), que a extensão URLSessionConfiguration.proxyConfigurations do Network
 * (../NetworkOnda9URLSession.swift) usa. O Foundation.h do importador Swift (userland/sdk/swift-objc/sdk/Foundation)
 * ainda não declara a classe; quando declarar, ele define MOS_FOUNDATION_TEM_NSURLSESSIONCONFIGURATION e esta
 * declaração sai. O nome ObjC é o do SDK, para o nome mangled da extensão sair igual
 * ($sSo25NSURLSessionConfigurationC7NetworkE19proxyConfigurations...).
 */
#pragma once
#include <Foundation/Foundation.h>

#if !defined(MOS_FOUNDATION_TEM_NSURLSESSIONCONFIGURATION) && !__has_include(<Foundation/NSURLSession.h>)
#pragma clang assume_nonnull begin
__attribute__((swift_name("URLSessionConfiguration")))
@interface NSURLSessionConfiguration : NSObject
/* o dicionário de proxy da sessão (as chaves de kCFNetworkProxies*, userland/libsystem/cfproxy.c) */
@property (nullable, copy) NSDictionary *connectionProxyDictionary;
@end
#pragma clang assume_nonnull end
#endif
