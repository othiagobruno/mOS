/* mOS — o que o PaperKit em Swift (userland/frameworks/PaperKit/PaperKitOnda8*.swift) usa e o módulo AppKit mínimo
 * (userland/frameworks/AppKit/include) não declara. São só declarações: as classes e funções são as do libSystem.mos
 * (appkit*.c, coregraphics.c, imageio*.c). As funções C ficam com o prefixo pk_ no Swift (swift_name) para não
 * colidir com o overlay do CoreGraphics. */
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

CF_IMPLICIT_BRIDGING_ENABLED
CF_ASSUME_NONNULL_BEGIN

typedef struct CF_BRIDGED_TYPE(id) CGImageSource *CGImageSourceRef;
typedef struct CF_BRIDGED_TYPE(id) CGImageDestination *CGImageDestinationRef;
CG_EXTERN CGImageSourceRef _Nullable CGImageSourceCreateWithURL(CFURLRef url, CFDictionaryRef _Nullable options)
    __attribute__((swift_name("pk_CGImageSourceCreateWithURL(_:_:)")));
CG_EXTERN CGImageSourceRef _Nullable CGImageSourceCreateWithData(CFDataRef data, CFDictionaryRef _Nullable options)
    __attribute__((swift_name("pk_CGImageSourceCreateWithData(_:_:)")));
CG_EXTERN CGImageRef _Nullable CGImageSourceCreateImageAtIndex(CGImageSourceRef isrc, size_t index, CFDictionaryRef _Nullable options)
    __attribute__((swift_name("pk_CGImageSourceCreateImageAtIndex(_:_:_:)")));
CG_EXTERN CGImageDestinationRef _Nullable CGImageDestinationCreateWithData(CFMutableDataRef data, CFStringRef type, size_t count, CFDictionaryRef _Nullable options)
    __attribute__((swift_name("pk_CGImageDestinationCreateWithData(_:_:_:_:)")));
CG_EXTERN void CGImageDestinationAddImage(CGImageDestinationRef idst, CGImageRef image, CFDictionaryRef _Nullable properties)
    __attribute__((swift_name("pk_CGImageDestinationAddImage(_:_:_:)")));
CG_EXTERN bool CGImageDestinationFinalize(CGImageDestinationRef idst)
    __attribute__((swift_name("pk_CGImageDestinationFinalize(_:)")));

/* ---- CGContext (desenho do PaperMarkup) */
CG_EXTERN void CGContextClipToRect(CGContextRef _Nullable c, CGRect r) __attribute__((swift_name("pk_clip(_:_:)")));
CG_EXTERN void CGContextSetAlpha(CGContextRef _Nullable c, CGFloat a) __attribute__((swift_name("pk_setAlpha(_:_:)")));
CG_EXTERN void CGContextAddPath(CGContextRef _Nullable c, CGPathRef _Nullable path) __attribute__((swift_name("pk_addPath(_:_:)")));
CG_EXTERN void CGContextSetFillColorWithColor(CGContextRef _Nullable c, CGColorRef _Nullable color) __attribute__((swift_name("pk_setFill(_:_:)")));
CG_EXTERN void CGContextSetStrokeColorWithColor(CGContextRef _Nullable c, CGColorRef _Nullable color) __attribute__((swift_name("pk_setStroke(_:_:)")));
CG_EXTERN void CGContextSetLineWidth(CGContextRef _Nullable c, CGFloat width) __attribute__((swift_name("pk_setLineWidth(_:_:)")));
CG_EXTERN void CGContextSetLineCap(CGContextRef _Nullable c, CGLineCap cap) __attribute__((swift_name("pk_setLineCap(_:_:)")));
CG_EXTERN void CGContextSetLineJoin(CGContextRef _Nullable c, CGLineJoin join) __attribute__((swift_name("pk_setLineJoin(_:_:)")));
CG_EXTERN void CGContextStrokePath(CGContextRef _Nullable c) __attribute__((swift_name("pk_strokePath(_:)")));
CG_EXTERN void CGContextFillRect(CGContextRef _Nullable c, CGRect r) __attribute__((swift_name("pk_fillRect(_:_:)")));
CG_EXTERN void CGContextStrokeRectWithWidth(CGContextRef _Nullable c, CGRect r, CGFloat width) __attribute__((swift_name("pk_strokeRect(_:_:_:)")));

/* ---- Foundation: NSAttributedString (__C.NSAttributedString), que o módulo Foundation mínimo não declara */
#ifndef MOS_NSATTRIBUTEDSTRING_DECLARED   /* o Foundation.h do overlay Swift passa a declarar a classe */
@interface NSAttributedString : NSObject
- (instancetype)initWithString:(NSString *)str;
@property (readonly, copy) NSString *string;
@property (readonly) NSUInteger length;
@end
#endif

/* ---- CoreText: o texto das caixas de texto */
typedef const struct CF_BRIDGED_TYPE(id) __CTLine *CTLineRef;
CG_EXTERN CTLineRef CTLineCreateWithAttributedString(NSAttributedString *string)
    __attribute__((swift_name("pk_CTLineCreateWithAttributedString(_:)")));
CG_EXTERN void CTLineDraw(CTLineRef line, CGContextRef context) __attribute__((swift_name("pk_CTLineDraw(_:_:)")));

/* ---- AppKit: o que as telas do PaperKit usam */
@interface NSGraphicsContext : NSObject
@property (class, nullable, readonly) NSGraphicsContext *currentContext __attribute__((swift_name("current")));
@property (readonly) CGContextRef CGContext __attribute__((swift_name("cgContext")));
@end

@interface NSColor (PaperKitMOS)
@property (class, readonly, strong) NSColor *controlAccentColor;
+ (NSColor *)colorWithCGColor:(CGColorRef)cgColor __attribute__((swift_name("init(cgColor:)")));
@property (readonly) CGColorRef CGColor __attribute__((swift_name("cgColor")));
@end

@interface NSImage (PaperKitMOS)
- (instancetype)initWithCGImage:(CGImageRef)cgImage size:(CGSize)size;
- (nullable CGImageRef)CGImageForProposedRect:(nullable CGRect *)proposedDestRect context:(nullable NSGraphicsContext *)referenceContext
                                        hints:(nullable NSDictionary *)hints
    CF_RETURNS_NOT_RETAINED __attribute__((swift_name("cgImage(forProposedRect:context:hints:)")));
@property (readonly) CGSize size;
+ (nullable NSImage *)imageWithSystemSymbolName:(NSString *)name accessibilityDescription:(nullable NSString *)description;
@end

@interface NSEvent (PaperKitMOS)
@property (readonly) CGPoint locationInWindow;
@property (readonly) long clickCount;
@end

@interface NSResponder (PaperKitMOS)
- (void)mouseDown:(NSEvent *)event __attribute__((swift_name("mouseDown(with:)")));
- (void)mouseDragged:(NSEvent *)event __attribute__((swift_name("mouseDragged(with:)")));
- (void)mouseUp:(NSEvent *)event __attribute__((swift_name("mouseUp(with:)")));
- (void)keyDown:(NSEvent *)event __attribute__((swift_name("keyDown(with:)")));
@property (readonly) BOOL acceptsFirstResponder;
@end

@interface NSView (PaperKitMOS)
- (instancetype)initWithFrame:(CGRect)frameRect;
@property CGRect frame;
@property CGRect bounds;
@property (readonly, getter=isFlipped) BOOL flipped;
- (void)drawRect:(CGRect)dirtyRect __attribute__((swift_name("draw(_:)")));
- (void)addSubview:(NSView *)view;
- (CGPoint)convertPoint:(CGPoint)point fromView:(nullable NSView *)view __attribute__((swift_name("convert(_:from:)")));
@property (nullable, readonly) NSView *superview;
@end

@interface NSViewController (PaperKitMOS)
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
- (void)loadView;
- (void)viewDidLoad;
- (void)viewDidAppear;
- (void)viewDidLayout;
@end

@interface NSControl (PaperKitMOS)
@property (nullable, weak) id target;
@property (nullable) SEL action;
@property long tag;
@end

@interface NSButton (PaperKitMOS)
+ (instancetype)buttonWithTitle:(NSString *)title target:(nullable id)target action:(nullable SEL)action;
@end

@interface NSStackView (PaperKitMOS)
+ (instancetype)stackViewWithViews:(NSArray<NSView *> *)views;
- (void)addArrangedSubview:(NSView *)view;
@end

CF_ASSUME_NONNULL_END
CF_IMPLICIT_BRIDGING_DISABLED
