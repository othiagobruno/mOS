/*
 * mOS — a parte ObjC que o overlay Swift do MusicKit (../*.swift) usa e que o Foundation.h do SDK do mOS não declara.
 * MusicDataResponse.urlResponse é um HTTPURLResponse: a classe é a NSHTTPURLResponse do libSystem
 * (userland/libsystem/foundation_more.c), com o nome Swift da Apple. O nome mangled de uma classe ObjC importada usa o
 * nome ObjC (So17NSHTTPURLResponseC), o mesmo do SDK. Só o overlay lê este cabeçalho; declara só o que ele usa.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

#ifndef MOS_FOUNDATION_NSHTTPURLRESPONSE   /* o Foundation.h do SDK do mOS ainda não declara */
__attribute__((swift_name("HTTPURLResponse")))
@interface NSHTTPURLResponse : NSURLResponse
- (nullable instancetype)initWithURL:(NSURL *)url
                          statusCode:(NSInteger)statusCode
                         HTTPVersion:(nullable NSString *)HTTPVersion
                        headerFields:(nullable NSDictionary<NSString *, NSString *> *)headerFields;
@property (readonly) NSInteger statusCode;
- (nullable NSString *)valueForHTTPHeaderField:(NSString *)field;
@end
#endif

NS_ASSUME_NONNULL_END
