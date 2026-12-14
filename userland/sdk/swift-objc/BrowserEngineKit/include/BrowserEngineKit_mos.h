/*
 * mOS — a parte C/ObjC que o overlay Swift do BrowserEngineKit (../*.swift) usa. As classes ObjC do framework
 * (BETextInput, BEAccessibilityTextMarker...) estão no libSystem (classes_sdk_tab.inc) e os apps as usam pelo
 * cabeçalho do SDK; aqui só entra o que a API Swift cita, com os nomes C do MacOSX.sdk para os nomes mangled saírem
 * iguais:
 *  - xpc_object_t (o existencial do protocolo OS_xpc_object, So13OS_xpc_object_p): o mOS ainda não tem um módulo C
 *    do XPC para os overlays (veja userland/sdk/swift-objc/XPC/XPC.swift); as funções são as do xpc.c;
 *  - AVCaptureSession (So16AVCaptureSessionC): a classe é a do libSystem (avcapture.c); o módulo AVFoundation do mOS
 *    não a declara (o Speech_mos.h tem a sua). Se um módulo XPC ou o AVFoundation passarem a declará-los, saem daqui.
 * Só o overlay lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

/* xpc/xpc.h (OS_OBJECT_DECL(xpc_object)) */
@protocol OS_xpc_object <NSObject>
@end
typedef NSObject<OS_xpc_object> *xpc_object_t;

xpc_object_t xpc_dictionary_create(const char *_Nonnull const *_Nullable keys,
                                   const xpc_object_t _Nullable *_Nullable values, size_t count)
    __attribute__((ns_returns_retained));
void xpc_dictionary_set_string(xpc_object_t dictionary, const char *key, const char *string);
const char *_Nullable xpc_dictionary_get_string(xpc_object_t dictionary, const char *key);

/* AVCaptureSession.h */
@interface AVCaptureSession : NSObject
- (instancetype)init;
@end

/* BEAccessibility.h: o elemento de acessibilidade do motor responde com o tamanho da imagem que representa (o Swift
 * vê o refinamento NSObject.browserAccessibilityImageDataSize) */
@interface NSObject (BEAccessibilityImageMOS)
- (nullable NSValue *)browserAccessibilityImageDataSize __attribute__((swift_private));
@end

/* NSURL.h: o bookmark do libSystem (bookmark.c), para o BEDownloadMonitor.Location */
@interface NSURL (BEBookmarkMOS)
- (nullable NSData *)bookmarkDataWithOptions:(NSUInteger)options
              includingResourceValuesForKeys:(nullable NSArray<NSString *> *)keys
                               relativeToURL:(nullable NSURL *)relativeURL
                                       error:(NSError **)error
    __attribute__((swift_name("_mosBookmarkData(options:includingResourceValuesForKeys:relativeTo:)")));
@end

NS_ASSUME_NONNULL_END
