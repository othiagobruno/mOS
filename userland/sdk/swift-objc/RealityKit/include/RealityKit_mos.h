/*
 * mOS — a parte ObjC do AppKit que o overlay Swift do RealityKit (../*.swift) usa: NSColor, NSFont e NSImage do
 * libSystem (userland/libsystem/appkit*.c) e o NSEdgeInsets. O nome mangled de uma classe ObjC importada usa o nome ObjC
 * (So7NSColorC), o mesmo do SDK. Declara só os seletores que o overlay chama.
 */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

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

#ifndef MOS_APPKIT_NSEDGEINSETS
typedef struct NSEdgeInsets {
    CGFloat top;
    CGFloat left;
    CGFloat bottom;
    CGFloat right;
} NSEdgeInsets;
#endif

NS_ASSUME_NONNULL_END
