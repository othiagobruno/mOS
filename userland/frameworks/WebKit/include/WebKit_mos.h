/* mOS — o mínimo do WebKit para o overlay Swift (WebKit.swift) ter os nomes mangled da Apple (__C.WKWebView,
 * __C.WKPDFConfiguration...). As classes são as do WebKit.m. Só para compilar o overlay: o WKWebView aparece aqui
 * como filho de NSObject (o nome mangled não leva a superclasse) e só com os métodos que o overlay chama; os marcados
 * swift_private ficam com "__" no Swift e o overlay põe a forma da Apple por cima. */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

@interface WKContentWorld : NSObject
@end
@interface WKFrameInfo : NSObject
@end
@interface WKFindConfiguration : NSObject
- (instancetype)init;
@end
@interface WKFindResult : NSObject
@property (readonly) BOOL matchFound;
@end
@interface WKPDFConfiguration : NSObject
- (instancetype)init;
@property (nonatomic) CGRect rect __attribute__((swift_private));
@end
@interface WKWebsiteDataStore : NSObject
@end
@interface WKWebView : NSObject
- (void)evaluateJavaScript:(NSString *)javaScriptString inFrame:(nullable WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world
         completionHandler:(void (^ _Nullable)(id _Nullable result, NSError * _Nullable error))handler __attribute__((swift_private));
- (void)findString:(NSString *)string withConfiguration:(nullable WKFindConfiguration *)configuration
 completionHandler:(void (^)(WKFindResult *result))handler __attribute__((swift_private));
- (void)createPDFWithConfiguration:(nullable WKPDFConfiguration *)configuration
                 completionHandler:(void (^)(NSData * _Nullable pdfDocumentData, NSError * _Nullable error))handler __attribute__((swift_private));
- (void)createWebArchiveDataWithCompletionHandler:(void (^)(NSData * _Nullable data, NSError * _Nullable error))handler __attribute__((swift_private));
@end

NS_ASSUME_NONNULL_END
