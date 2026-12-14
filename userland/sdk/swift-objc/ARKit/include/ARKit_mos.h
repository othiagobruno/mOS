/*
 * mOS — a parte ObjC/C que o overlay Swift do ARKit (../ARKitOnda8*.swift) cita. No SDK da Apple estes tipos vêm do
 * GameController (GCDevice, So8GCDevice_p), do CoreVideo (CVBufferRef, So11CVBufferRefa) e do ImageIO
 * (CGImagePropertyOrientation, So26CGImagePropertyOrientationV); o mOS ainda não tem esses módulos clang, então o
 * cabeçalho declara só o nome e o layout que entram nos nomes mangled. Os objetos de verdade são os do libSystem
 * (gamecontroller.c, corevideo.c).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

/* GameController: o acessório rastreável vem de um GCDevice (GCController, GCStylus) */
@protocol GCDevice <NSObject>
@property (nonatomic, readonly, nullable) NSString *vendorName;
@property (nonatomic, readonly) NSString *productCategory;
@end

/* CoreVideo */
typedef int32_t CVReturn;
typedef struct CF_BRIDGED_TYPE(id) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;

/* ImageIO */
typedef CF_CLOSED_ENUM(uint32_t, CGImagePropertyOrientation) {
    kCGImagePropertyOrientationUp = 1,
    kCGImagePropertyOrientationUpMirrored,
    kCGImagePropertyOrientationDown,
    kCGImagePropertyOrientationDownMirrored,
    kCGImagePropertyOrientationLeftMirrored,
    kCGImagePropertyOrientationRight,
    kCGImagePropertyOrientationRightMirrored,
    kCGImagePropertyOrientationLeft
};

#pragma clang arc_cf_code_audited begin
/* CoreVideo do libSystem (corevideo.c): o tamanho da imagem de referência */
extern size_t CVPixelBufferGetWidth(CVPixelBufferRef pixelBuffer);
extern size_t CVPixelBufferGetHeight(CVPixelBufferRef pixelBuffer);
#pragma clang arc_cf_code_audited end

/* CGDataProvider e a decodificação PNG/JPEG do CoreGraphics do libSystem (coregraphics.c), que o módulo
 * CoreGraphics do mOS ainda não declara: nomes C próprios deste cabeçalho, ligados ao símbolo da Apple por asm label,
 * para não colidir com o módulo CoreGraphics quando ele passar a declará-los. As imagens das pastas
 * .arresourcegroup entram por aqui. */
extern void *_Nullable armos_provedor_url(CFURLRef url) __asm__("_CGDataProviderCreateWithURL");
extern void armos_provedor_solta(void *_Nullable provedor) __asm__("_CGDataProviderRelease");
extern CGImageRef _Nullable armos_imagem_png(void *provedor, const CGFloat *_Nullable decode, bool interpolar,
                                             int32_t intencao) CF_RETURNS_RETAINED __asm__("_CGImageCreateWithPNGDataProvider");
extern CGImageRef _Nullable armos_imagem_jpeg(void *provedor, const CGFloat *_Nullable decode, bool interpolar,
                                              int32_t intencao) CF_RETURNS_RETAINED __asm__("_CGImageCreateWithJPEGDataProvider");

NS_ASSUME_NONNULL_END
