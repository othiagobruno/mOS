/* mOS — o que o VisionKit em Swift (userland/frameworks/VisionKit/VisionKitOnda14*.swift) usa. São só declarações:
 * as classes existem no libSystem.mos (appkit*.c) e no CoreImage.framework do mOS. As classes do Vision (VN*) não são
 * declaradas aqui: o Swift fala com elas pelo runtime ObjC (VisionKitOnda14Analisador.swift), para não duplicar o
 * módulo Vision (userland/sdk/swift-objc/Vision) num cliente que importe os dois. */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <AppKit_mos.h>

/* ---- ImageIO: CGImagePropertyOrientation é __C.CGImagePropertyOrientation (So26CGImagePropertyOrientationV) */
#ifndef MOS_CGIMAGEPROPERTYORIENTATION
#define MOS_CGIMAGEPROPERTYORIENTATION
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
#endif

/* ---- CoreVideo: CVPixelBuffer é __C.CVBufferRef (So11CVBufferRefa) */
#ifndef MOS_CVBUFFERREF
#define MOS_CVBUFFERREF
typedef struct CF_BRIDGED_TYPE(id) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;
#endif

/* ---- CoreImage: só o tipo (__C.CIImage); o VisionKit lê a imagem pelo CIContext do runtime */
@interface CIImage : NSObject
@end

NS_ASSUME_NONNULL_BEGIN

/* ---- AppKit: o que o ImageAnalysisOverlayView usa e o módulo AppKit mínimo não declara */
@interface NSView (VisionKitMOS) <NSCoding>
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
@property CGRect frame;
@property CGRect bounds;
@property (readonly, getter=isFlipped) BOOL flipped;
@property (readonly, nullable, weak) NSView *superview;
- (void)viewDidMoveToSuperview;
@end

@interface NSImage (VisionKitMOS)
@property CGSize size;
@end

@interface NSImageView (VisionKitMOS)
@property (nullable, strong) NSImage *image;
@end

NS_ASSUME_NONNULL_END
