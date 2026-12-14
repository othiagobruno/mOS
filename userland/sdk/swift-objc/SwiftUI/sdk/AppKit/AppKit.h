/* mOS SDK (variante com interop ObjC) — o subconjunto do AppKit que o SwiftUI.framework do mOS usa
 * (NSHostingView/NSHostingController, Color(nsColor:)), com as declarações da Apple. As classes são as do
 * libSystem do mOS (userland/libsystem/appkit.c). Copiado por tools\build-swiftui-objc.ps1 para
 * build\swift\objc\sdk\include\AppKit. */
#pragma once
#import <Foundation/Foundation.h>
#import <Foundation/NSFoundationSwiftUI.h>   /* NSBundle (módulo _MOSFoundationSwiftUI) */
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

typedef CGRect NSRect;
typedef CGSize NSSize;
typedef CGPoint NSPoint;

@class NSWindow, NSEvent;

@interface NSResponder : NSObject
- (BOOL)acceptsFirstResponder;
- (BOOL)becomeFirstResponder;
- (void)mouseDown:(NSEvent *)event;
- (void)mouseUp:(NSEvent *)event;
- (void)mouseDragged:(NSEvent *)event;
- (void)keyDown:(NSEvent *)event;
- (void)scrollWheel:(NSEvent *)event;
@end

/* NSItemProvider vem do Foundation.h do SDK (é do Foundation da Apple; a classe está no foundation_more.c) */

@interface NSWindow : NSResponder
@property (copy) NSString *title;
@property (copy) NSString *subtitle;
@end

@interface NSView : NSResponder
- (instancetype)initWithFrame:(NSRect)frameRect NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property NSRect frame;
@property NSRect bounds;
@property (readonly, getter=isFlipped) BOOL flipped;
@property (nullable, readonly, assign) NSWindow *window;
@property (nullable, readonly, assign) NSView *superview;
@property (copy) NSArray<__kindof NSView *> *subviews;
@property BOOL needsDisplay;
@property BOOL needsLayout;
@property (getter=isHidden) BOOL hidden;
@property (readonly) NSSize intrinsicContentSize;
@property NSSize fittingSize;
- (void)addSubview:(NSView *)view;
- (void)removeFromSuperview;
- (void)setFrameSize:(NSSize)newSize;
- (void)setFrameOrigin:(NSPoint)newOrigin;
- (void)layout;
- (void)drawRect:(NSRect)dirtyRect;
- (void)viewDidMoveToWindow;
- (void)invalidateIntrinsicContentSize;
@end

@interface NSViewController : NSResponder
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property (strong) NSView *view;
@property (nullable, copy) NSString *title;
@property NSSize preferredContentSize;
- (void)loadView;
- (void)viewDidLoad;
@end

@class NSBundle;
@interface NSColor : NSObject
+ (NSColor *)colorWithSRGBRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
+ (NSColor *)colorWithCalibratedRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
- (nullable NSColor *)colorUsingColorSpaceName:(NSString *)name;
+ (nullable NSColor *)colorNamed:(NSString *)name bundle:(nullable NSBundle *)bundle NS_SWIFT_NAME(init(named:bundle:));
@property (readonly) CGFloat redComponent;
@property (readonly) CGFloat greenComponent;
@property (readonly) CGFloat blueComponent;
@property (readonly) CGFloat alphaComponent;
@property (readonly) CGColorRef CGColor;
@end

@interface NSImage : NSObject
- (nullable instancetype)initWithContentsOfFile:(NSString *)fileName;
+ (nullable NSImage *)imageNamed:(NSString *)name;
/* imagem vazia de um tamanho; lockFocusFlipped:/unlockFocus desenham nela (appkit_offscreen.c): ImageRenderer.nsImage */
- (instancetype)initWithSize:(NSSize)size;
- (void)lockFocusFlipped:(BOOL)flipped;
- (void)unlockFocus;
@property NSSize size;
@end

@interface NSFont : NSObject
+ (NSFont *)systemFontOfSize:(CGFloat)fontSize;
@property (readonly) CGFloat pointSize;
@end

/* NSPopover do libSystem (appkit_extra.c / appkit_status.c). showRelativeToRect: só registra o modelo;
 * não abre NSWindow. O cartão visível continua na árvore do SwiftUI. */
typedef NS_ENUM(NSUInteger, NSRectEdge) {
    NSRectEdgeMinX = 0, NSRectEdgeMinY = 1, NSRectEdgeMaxX = 2, NSRectEdgeMaxY = 3
};
typedef NS_ENUM(NSInteger, NSPopoverBehavior) {
    NSPopoverBehaviorApplicationDefined = 0, NSPopoverBehaviorTransient = 1, NSPopoverBehaviorSemitransient = 2
};
@interface NSPopover : NSResponder
@property NSPopoverBehavior behavior;
@property (strong) NSView *contentView;
@property (readonly, getter=isShown) BOOL shown;
- (void)showRelativeToRect:(NSRect)positioningRect ofView:(NSView *)positioningView preferredEdge:(NSRectEdge)preferredEdge
    NS_SWIFT_NAME(show(relativeTo:of:preferredEdge:));
- (void)close;
@end

@class NSApplication;
/* NSApplication do libSystem (appkit.c); o SwiftUI só usa o delegate (@NSApplicationDelegateAdaptor) */
@protocol NSApplicationDelegate <NSObject>
@optional
- (void)applicationWillFinishLaunching:(NSNotification *)notification;
- (void)applicationDidFinishLaunching:(NSNotification *)notification;
- (void)applicationWillTerminate:(NSNotification *)notification;
- (void)applicationDidBecomeActive:(NSNotification *)notification;
- (void)applicationDidResignActive:(NSNotification *)notification;
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender;
@end
@interface NSApplication : NSResponder
@property (class, readonly, strong) NSApplication *sharedApplication;
@property (nullable, weak) id<NSApplicationDelegate> delegate;
@end

/* NSPasteboard do libSystem (appkit.c): o ShareLink do mOS põe os itens na área de transferência geral */
@interface NSPasteboardItem : NSObject
- (BOOL)setData:(NSData *)data forType:(NSString *)type;
- (BOOL)setString:(NSString *)string forType:(NSString *)type;
@end
@interface NSPasteboard : NSObject
@property (class, readonly, strong) NSPasteboard *generalPasteboard;
- (NSInteger)clearContents;
- (BOOL)setString:(NSString *)string forType:(NSString *)dataType;
- (BOOL)setData:(nullable NSData *)data forType:(NSString *)dataType;
- (nullable NSString *)stringForType:(NSString *)dataType;
- (BOOL)writeObjects:(NSArray *)objects;
@end

NS_ASSUME_NONNULL_END
