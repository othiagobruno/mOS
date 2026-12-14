/*
 * mOS — a parte ObjC do AppKit que o overlay Swift do RealityKit (../*.swift) usa: NSColor, NSFont e NSImage do
 * libSystem (userland/libsystem/appkit*.c) e o NSEdgeInsets. O nome mangled de uma classe ObjC importada usa o nome ObjC
 * (So7NSColorC), o mesmo do SDK. Declara só os seletores que o overlay chama.
 */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

/* Quem importa o RealityKit com o AppKit do mOS no caminho (o _RealityKit_SwiftUI, compilado com as opções do
 * OpenSwiftUI, que traz swiftui/sdk-include/AppKit) usa as classes de lá: duas @interface NSColor em módulos
 * diferentes fazem o clang recusar o import ("has different definitions in different modules"). */
#if __has_include(<AppKit/AppKit.h>)
#import <AppKit/AppKit.h>
#define MOS_RK_APPKIT_EXTERNO 1
#endif

NS_ASSUME_NONNULL_BEGIN

#ifndef MOS_RK_APPKIT_EXTERNO
#ifndef MOS_APPKIT_NSCOLOR
@interface NSColor : NSObject <NSCopying>
+ (NSColor *)colorWithSRGBRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
+ (NSColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
@property (class, strong, readonly) NSColor *blackColor;
@property (class, strong, readonly) NSColor *whiteColor;
@property (class, strong, readonly) NSColor *clearColor;
@property (readonly) CGFloat redComponent;
@property (readonly) CGFloat greenComponent;
@property (readonly) CGFloat blueComponent;
@property (readonly) CGFloat alphaComponent;
- (NSColor *)colorWithAlphaComponent:(CGFloat)alpha;
@end
#endif

#ifndef MOS_APPKIT_NSFONT
@interface NSFont : NSObject <NSCopying>
+ (NSFont *)systemFontOfSize:(CGFloat)fontSize;
+ (NSFont *)boldSystemFontOfSize:(CGFloat)fontSize;
+ (nullable NSFont *)fontWithName:(NSString *)fontName size:(CGFloat)fontSize;
@property (class, readonly) CGFloat systemFontSize;
@property (readonly) CGFloat pointSize;
@end
#endif

#ifndef MOS_APPKIT_NSIMAGE
@interface NSImage : NSObject <NSCopying>
@end
#endif

/* a base do ARView (RealityKitOnda12ARView.swift): os eventos e as sobrescritas que a vista do RealityKit faz */
@interface NSEvent : NSObject
@property (readonly) CGPoint locationInWindow;
@property (readonly) CGFloat deltaX;
@property (readonly) CGFloat deltaY;
@property (readonly) CGFloat scrollingDeltaY;
@property (readonly) unsigned short keyCode;
@property (readonly) NSUInteger modifierFlags;
@end

@interface NSResponder : NSObject
@property (readonly) BOOL acceptsFirstResponder;
- (void)mouseDown:(NSEvent *)event __attribute__((swift_name("mouseDown(with:)")));
- (void)rightMouseDown:(NSEvent *)event __attribute__((swift_name("rightMouseDown(with:)")));
- (void)otherMouseDown:(NSEvent *)event __attribute__((swift_name("otherMouseDown(with:)")));
- (void)mouseUp:(NSEvent *)event __attribute__((swift_name("mouseUp(with:)")));
- (void)rightMouseUp:(NSEvent *)event __attribute__((swift_name("rightMouseUp(with:)")));
- (void)otherMouseUp:(NSEvent *)event __attribute__((swift_name("otherMouseUp(with:)")));
- (void)mouseDragged:(NSEvent *)event __attribute__((swift_name("mouseDragged(with:)")));
- (void)rightMouseDragged:(NSEvent *)event __attribute__((swift_name("rightMouseDragged(with:)")));
- (void)otherMouseDragged:(NSEvent *)event __attribute__((swift_name("otherMouseDragged(with:)")));
- (void)mouseMoved:(NSEvent *)event __attribute__((swift_name("mouseMoved(with:)")));
- (void)scrollWheel:(NSEvent *)event __attribute__((swift_name("scrollWheel(with:)")));
- (void)keyDown:(NSEvent *)event __attribute__((swift_name("keyDown(with:)")));
- (void)keyUp:(NSEvent *)event __attribute__((swift_name("keyUp(with:)")));
@end

@interface NSView : NSResponder
- (instancetype)initWithFrame:(CGRect)frameRect NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property CGRect frame;
@property CGRect bounds;
@property (nullable, readonly, assign) NSView *superview;
@property BOOL needsDisplay;
- (void)layout;
- (void)viewDidChangeBackingProperties;
- (void)viewDidMoveToSuperview;
- (CGPoint)convertPoint:(CGPoint)point fromView:(nullable NSView *)view __attribute__((swift_name("convert(_:from:)")));
@end
#endif /* MOS_RK_APPKIT_EXTERNO */

#ifndef MOS_APPKIT_NSEDGEINSETS
typedef struct NSEdgeInsets {
    CGFloat top;
    CGFloat left;
    CGFloat bottom;
    CGFloat right;
} NSEdgeInsets;
#endif

NS_ASSUME_NONNULL_END
