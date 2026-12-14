/* mOS — o que o PencilKit em Swift (userland/frameworks/PencilKit/PencilKitOnda13*.swift) usa. São só declarações:
 * as classes PK* são as do libSystem.mos (classes_sdk_tab.c, das assinaturas dos headers do MacOSX.sdk), e o AppKit e o
 * CoreGraphics são os do libSystem (appkit*.c, coregraphics*.c). Os nomes Swift das classes seguem o PencilKit.apinotes
 * do SDK (PKDrawing -> PKDrawingReference...): é com esses nomes que os nomes mangled saem iguais aos da Apple
 * (__C.PKDrawing). As funções C do CoreGraphics ficam com o prefixo pkd_ no Swift para não colidir com o overlay. */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <AppKit_mos.h>

NS_ASSUME_NONNULL_BEGIN

/* ---- PKContentVersion (So16PKContentVersionV) */
typedef NS_ENUM(NSInteger, PKContentVersion) {
    PKContentVersion1 NS_SWIFT_NAME(version1) = 1,
    PKContentVersion2 NS_SWIFT_NAME(version2),
    PKContentVersion3 NS_SWIFT_NAME(version3),
    PKContentVersion4 NS_SWIFT_NAME(version4),
    PKContentVersion5 NS_SWIFT_NAME(version5),
    PKContentVersionLatest = 5
};

/* ---- PKInkType e PKEraserType: refinados para o Swift, como no SDK */
typedef NSString *PKInkType NS_REFINED_FOR_SWIFT;
typedef NS_ENUM(NSInteger, PKEraserType) {
    PKEraserTypeVector,
    PKEraserTypeBitmap,
    PKEraserTypeFixedWidthBitmap
} NS_REFINED_FOR_SWIFT;

/* ---- AppKit: o que o PencilKit usa e o módulo AppKit mínimo não declara */
@interface NSBezierPath : NSObject
+ (NSBezierPath *)bezierPathWithCGPath:(CGPathRef)path NS_SWIFT_NAME(init(cgPath:));
@property CGPathRef CGPath NS_SWIFT_NAME(cgPath);
@end

@interface NSColor (PencilKitMOS)
@property (class, readonly, strong) NSColor *blackColor;
+ (NSColor *)colorWithCGColor:(CGColorRef)cgColor NS_SWIFT_NAME(init(cgColor:));
@property (readonly) CGColorRef CGColor NS_SWIFT_NAME(cgColor);
- (void)getRed:(nullable CGFloat *)red green:(nullable CGFloat *)green blue:(nullable CGFloat *)blue alpha:(nullable CGFloat *)alpha;
@end

@interface NSImage (PencilKitMOS)
- (instancetype)initWithCGImage:(CGImageRef)cgImage size:(CGSize)size;
@end

/* ---- as classes do PencilKit (libSystem.mos) */
@class PKStroke, PKStrokePath, PKStrokePoint, PKInk, PKFloatRange, PKStrokeRenderState;

NS_REFINED_FOR_SWIFT
@interface PKFloatRange : NSObject <NSCopying>
@property (nonatomic, readonly) CGFloat lowerBound;
@property (nonatomic, readonly) CGFloat upperBound;
- (instancetype)initWithLowerBound:(CGFloat)lowerBound upperBound:(CGFloat)upperBound;
@end

NS_SWIFT_NAME(PKInkReference)
@interface PKInk : NSObject <NSCopying>
- (instancetype)initWithInkType:(PKInkType)type color:(NSColor *)color;
@property (nonatomic, readonly) PKInkType inkType;
@property (nonatomic, readonly) NSColor *color;
@property (nonatomic, readonly) PKContentVersion requiredContentVersion;
@end

NS_SWIFT_NAME(PKStrokePointReference)
@interface PKStrokePoint : NSObject <NSCopying>
- (instancetype)init;
@property (nonatomic, readonly) CGPoint location;
@property (nonatomic, readonly) NSTimeInterval timeOffset;
@property (nonatomic, readonly) CGSize size;
@property (nonatomic, readonly) CGFloat opacity;
@property (nonatomic, readonly) CGFloat force;
@property (nonatomic, readonly) CGFloat azimuth;
@property (nonatomic, readonly) CGFloat altitude;
@property (nonatomic, readonly) CGFloat secondaryScale;
@property (nonatomic, readonly) CGFloat threshold;
@property (nonatomic, readonly) CGFloat lateralJitter;
@end

NS_SWIFT_NAME(PKStrokePathReference)
@interface PKStrokePath : NSObject <NSCopying>
/* NSDate e NSUUID entram como id: o Foundation mínimo do mOS não declara as propriedades deles, e o Swift faz a ponte
 * Date/UUID <-> NSDate/NSUUID pelo valor (Bridging.swift). */
- (instancetype)initWithControlPoints:(NSArray *)controlPoints creationDate:(id)creationDate strokePathID:(id)strokePathID;
@property (nonatomic, readonly) id strokePathID;
@property (nonatomic, readonly) NSUInteger count;
@property (nonatomic, readonly) id creationDate;
@end

NS_SWIFT_NAME(PKStrokeRenderStateReference)
@interface PKStrokeRenderState : NSObject <NSCopying>
- (instancetype)init;
@property (nonatomic, assign) CGPoint grainOffset;
@end

NS_SWIFT_NAME(PKStrokeReference)
@interface PKStroke : NSObject <NSCopying>
- (instancetype)init;
@property (nonatomic, readonly) PKContentVersion requiredContentVersion;
@property (nonatomic, readonly) PKInk *ink;
@property (nonatomic, readonly, nullable) id strokeID;
@property (nonatomic, readonly, nullable) PKStrokePath *path;
@property (nonatomic, readonly, nullable) NSBezierPath *mask;
@property (nonatomic, readonly) CGRect renderBounds;
@property (nonatomic, readonly) uint32_t randomSeed;
@property (nonatomic, readonly, nullable) id renderGroupID;
@property (nonatomic, readonly, nullable) PKStrokeRenderState *renderState;
@end

NS_SWIFT_NAME(PKDrawingReference)
@interface PKDrawing : NSObject <NSCopying>
- (instancetype)initWithStrokes:(NSArray *)strokes;
@property (nonatomic, readonly) NSArray *strokes;
@end

NS_REFINED_FOR_SWIFT
@interface PKTool : NSObject <NSCopying>
@end

NS_SWIFT_NAME(PKInkingToolReference)
@interface PKInkingTool : PKTool
- (instancetype)initWithInkType:(PKInkType)type color:(NSColor *)color width:(CGFloat)width azimuth:(CGFloat)angle;
@property (nonatomic, readonly) PKInkType inkType;
@property (nonatomic, readonly) NSColor *color;
@property (nonatomic, readonly) CGFloat width;
@property (nonatomic, readonly) CGFloat azimuth;
@end

NS_SWIFT_NAME(PKEraserToolReference)
@interface PKEraserTool : PKTool
- (instancetype)initWithEraserType:(PKEraserType)eraserType width:(CGFloat)width;
@property (nonatomic, readonly) PKEraserType eraserType;
@property (nonatomic, readonly) CGFloat width;
@end

NS_SWIFT_NAME(PKLassoToolReference)
@interface PKLassoTool : PKTool
- (instancetype)init;
@end

@interface PKToolPickerItem : NSObject <NSCopying>
@property (nonatomic, readonly) NSString *identifier;
@end

@interface PKToolPickerEraserItem : PKToolPickerItem
- (instancetype)initWithEraserType:(PKEraserType)eraserType width:(CGFloat)width NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) PKEraserTool *eraserTool NS_REFINED_FOR_SWIFT;
@end

@interface PKToolPickerInkingItem : PKToolPickerItem
- (instancetype)initWithInkType:(PKInkType)inkType color:(NSColor *)color width:(CGFloat)width azimuth:(CGFloat)azimuth
                     identifier:(nullable NSString *)identifier NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) PKInkingTool *inkingTool NS_REFINED_FOR_SWIFT;
@property (nonatomic, assign) BOOL allowsColorSelection;
@end

/* ---- CoreGraphics: o desenho dos traços (coregraphics.c, coregraphics_bm.inc, appkit.c) */
CG_EXTERN CGContextRef _Nullable CGBitmapContextCreate(void *_Nullable data, size_t width, size_t height, size_t bitsPerComponent,
                                                       size_t bytesPerRow, CGColorSpaceRef _Nullable space, uint32_t bitmapInfo)
    CF_RETURNS_RETAINED NS_SWIFT_NAME(pkd_bitmapContext(_:_:_:_:_:_:_:));
CG_EXTERN CGImageRef _Nullable CGBitmapContextCreateImage(CGContextRef _Nullable c) CF_RETURNS_RETAINED NS_SWIFT_NAME(pkd_image(_:));
CG_EXTERN void CGContextSaveGState(CGContextRef _Nullable c) NS_SWIFT_NAME(pkd_save(_:));
CG_EXTERN void CGContextRestoreGState(CGContextRef _Nullable c) NS_SWIFT_NAME(pkd_restore(_:));
CG_EXTERN void CGContextConcatCTM(CGContextRef _Nullable c, CGAffineTransform t) NS_SWIFT_NAME(pkd_concat(_:_:));
CG_EXTERN void CGContextClipToRect(CGContextRef _Nullable c, CGRect r) NS_SWIFT_NAME(pkd_clipRect(_:_:));
CG_EXTERN void CGContextClip(CGContextRef _Nullable c) NS_SWIFT_NAME(pkd_clip(_:));
CG_EXTERN void CGContextBeginPath(CGContextRef _Nullable c) NS_SWIFT_NAME(pkd_beginPath(_:));
CG_EXTERN void CGContextAddPath(CGContextRef _Nullable c, CGPathRef _Nullable path) NS_SWIFT_NAME(pkd_addPath(_:_:));
CG_EXTERN void CGContextMoveToPoint(CGContextRef _Nullable c, CGFloat x, CGFloat y) NS_SWIFT_NAME(pkd_move(_:_:_:));
CG_EXTERN void CGContextAddLineToPoint(CGContextRef _Nullable c, CGFloat x, CGFloat y) NS_SWIFT_NAME(pkd_line(_:_:_:));
CG_EXTERN void CGContextStrokePath(CGContextRef _Nullable c) NS_SWIFT_NAME(pkd_strokePath(_:));
CG_EXTERN void CGContextFillEllipseInRect(CGContextRef _Nullable c, CGRect r) NS_SWIFT_NAME(pkd_fillEllipse(_:_:));
CG_EXTERN void CGContextSetLineWidth(CGContextRef _Nullable c, CGFloat width) NS_SWIFT_NAME(pkd_setLineWidth(_:_:));
CG_EXTERN void CGContextSetLineCap(CGContextRef _Nullable c, CGLineCap cap) NS_SWIFT_NAME(pkd_setLineCap(_:_:));
CG_EXTERN void CGContextSetLineJoin(CGContextRef _Nullable c, CGLineJoin join) NS_SWIFT_NAME(pkd_setLineJoin(_:_:));
CG_EXTERN void CGContextSetAlpha(CGContextRef _Nullable c, CGFloat a) NS_SWIFT_NAME(pkd_setAlpha(_:_:));
CG_EXTERN void CGContextSetStrokeColorWithColor(CGContextRef _Nullable c, CGColorRef _Nullable color) NS_SWIFT_NAME(pkd_setStroke(_:_:));
CG_EXTERN void CGContextSetFillColorWithColor(CGContextRef _Nullable c, CGColorRef _Nullable color) NS_SWIFT_NAME(pkd_setFill(_:_:));

NS_ASSUME_NONNULL_END
