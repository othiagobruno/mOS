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
/* margens com leading/trailing (macOS 10.15); o SwiftUI tem EdgeInsets(_: NSDirectionalEdgeInsets) */
typedef struct NSDirectionalEdgeInsets { CGFloat top; CGFloat leading; CGFloat bottom; CGFloat trailing; } NSDirectionalEdgeInsets;
/* tipos do UIKit (Mac Catalyst) que aparecem nas assinaturas do SwiftUI de iOSSupport, que o mOS serve com o mesmo
 * binário: Color(uiColor:), Image(uiImage:), View.keyboardType(_:). Só nomes: o SwiftUI fala com eles pela ponte ObjC
 * (MOSBridge), sem ligar com o UIKit; weak_import para nenhuma referência de classe virar dependência. */
__attribute__((weak_import)) @interface UIColor : NSObject
@end
__attribute__((weak_import)) @interface UIImage : NSObject
@end
__attribute__((weak_import)) @interface UIView : NSObject
@end
/* tipo do conteúdo de um campo de texto (View.textContentType do SwiftUI) */
typedef NSString *NSTextContentType __attribute__((swift_wrapper(struct)));
/* base do UIHostingController do SwiftUI de iOSSupport */
__attribute__((weak_import)) @interface UIViewController : NSObject
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil
    __attribute__((objc_designated_initializer));
- (nullable instancetype)initWithCoder:(NSCoder *)coder __attribute__((objc_designated_initializer));
@property (null_resettable, nonatomic, strong) UIView *view;
- (void)loadView;
@end
typedef NS_ENUM(NSInteger, UIKeyboardType) {
    UIKeyboardTypeDefault, UIKeyboardTypeASCIICapable, UIKeyboardTypeNumbersAndPunctuation, UIKeyboardTypeURL,
    UIKeyboardTypeNumberPad, UIKeyboardTypePhonePad, UIKeyboardTypeNamePhonePad, UIKeyboardTypeEmailAddress,
    UIKeyboardTypeDecimalPad, UIKeyboardTypeTwitter, UIKeyboardTypeWebSearch, UIKeyboardTypeASCIICapableNumberPad,
    UIKeyboardTypeAlphabet = UIKeyboardTypeASCIICapable,
};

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

/* NSGestureRecognizer do libSystem (appkit_more.c): o tipo do NSGestureRecognizerRepresentable */
@interface NSGestureRecognizer : NSObject
@property (getter=isEnabled) BOOL enabled;
@end

/* NSMenu do libSystem (appkit.c): a base do NSHostingMenu */
@interface NSMenu : NSObject <NSCopying>
- (instancetype)initWithTitle:(NSString *)title NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property (copy) NSString *title;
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

/* NSPasteboard do libSystem (appkit.c): o ShareLink do mOS põe os itens na área de transferência geral; o arrastar e
 * soltar do SwiftUI lê e escreve o pasteboard de arrasto */
@protocol NSPasteboardWriting <NSObject>
@end
@interface NSPasteboardItem : NSObject <NSPasteboardWriting>
@property (readonly, copy) NSArray<NSString *> *types;
- (BOOL)setData:(NSData *)data forType:(NSString *)type;
- (BOOL)setString:(NSString *)string forType:(NSString *)type;
- (nullable NSData *)dataForType:(NSString *)type;
- (nullable NSString *)stringForType:(NSString *)type;
@end
@interface NSPasteboard : NSObject
@property (class, readonly, strong) NSPasteboard *generalPasteboard;
@property (nullable, readonly, copy) NSArray<NSString *> *types;
@property (nullable, readonly, copy) NSArray<NSPasteboardItem *> *pasteboardItems;
- (NSInteger)clearContents;
- (BOOL)setString:(NSString *)string forType:(NSString *)dataType;
- (BOOL)setData:(nullable NSData *)data forType:(NSString *)dataType;
- (nullable NSString *)stringForType:(NSString *)dataType;
- (nullable NSData *)dataForType:(NSString *)dataType;
- (BOOL)writeObjects:(NSArray *)objects;
@end

/* arrastar e soltar (appkit_input.c): o window server leva o arrasto entre janelas e apps */
typedef NS_OPTIONS(NSUInteger, NSDragOperation) {
    NSDragOperationNone = 0,
    NSDragOperationCopy = 1,
    NSDragOperationLink = 2,
    NSDragOperationGeneric = 4,
    NSDragOperationPrivate = 8,
    NSDragOperationMove = 16,
    NSDragOperationDelete = 32,
    NSDragOperationEvery = NSUIntegerMax,
};
typedef NS_ENUM(NSInteger, NSDraggingContext) {
    NSDraggingContextOutsideApplication = 0,
    NSDraggingContextWithinApplication,
};
@interface NSEvent : NSObject
@property (readonly) NSPoint locationInWindow;
@property (nullable, readonly, weak) NSWindow *window;
@end
@protocol NSDraggingInfo <NSObject>
@property (readonly, strong) NSPasteboard *draggingPasteboard;
@property (readonly) NSPoint draggingLocation;
@property (readonly) NSDragOperation draggingSourceOperationMask;
@property (readonly) NSInteger draggingSequenceNumber;
@end
@interface NSDraggingSession : NSObject
@property (readonly) NSPasteboard *draggingPasteboard;
@property (readonly) NSInteger draggingSequenceNumber;
@end
@protocol NSDraggingSource <NSObject>
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context;
@optional
- (void)draggingSession:(NSDraggingSession *)session willBeginAtPoint:(NSPoint)screenPoint;
- (void)draggingSession:(NSDraggingSession *)session movedToPoint:(NSPoint)screenPoint;
- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)screenPoint operation:(NSDragOperation)operation;
@end
/* validação de menus e botões (NSHostingView: NSUserInterfaceValidations) */
@protocol NSValidatedUserInterfaceItem
@property (readonly, nullable) SEL action;
@property (readonly) NSInteger tag;
@end
@protocol NSUserInterfaceValidations
- (BOOL)validateUserInterfaceItem:(id <NSValidatedUserInterfaceItem>)item __attribute__((swift_name("validateUserInterfaceItem(_:)")));
@end
@interface NSDraggingItem : NSObject
- (instancetype)initWithPasteboardWriter:(id<NSPasteboardWriting>)pasteboardWriter;
- (void)setDraggingFrame:(NSRect)frame contents:(nullable id)contents;
@end
@interface NSView (NSDraggingMOS)
- (void)registerForDraggedTypes:(NSArray<NSString *> *)newTypes;
- (void)unregisterDraggedTypes;
- (NSDraggingSession *)beginDraggingSessionWithItems:(NSArray<NSDraggingItem *> *)items event:(NSEvent *)event source:(id<NSDraggingSource>)source;
- (NSPoint)convertPoint:(NSPoint)point fromView:(nullable NSView *)view;
@end
@interface NSApplication (NSEventMOS)
@property (nullable, readonly, strong) NSEvent *currentEvent;
@end

/* documentos (FileDocument, fileExporter): NSFileWrapper do Foundation (libSystem fdn_classes2.c) e o painel de
   salvar do AppKit (appkit_extra.c). O Foundation.h do SDK Swift não declara o NSFileWrapper. */
@class NSFileWrapper;
typedef NS_OPTIONS(NSUInteger, NSFileWrapperReadingOptions) __attribute__((swift_name("FileWrapper.ReadingOptions"))) {
    NSFileWrapperReadingImmediate = 1 << 0, NSFileWrapperReadingWithoutMapping = 1 << 1
};
typedef NS_OPTIONS(NSUInteger, NSFileWrapperWritingOptions) __attribute__((swift_name("FileWrapper.WritingOptions"))) {
    NSFileWrapperWritingAtomic = 1 << 0, NSFileWrapperWritingWithNameUpdating = 1 << 1
};
__attribute__((swift_name("FileWrapper")))
@interface NSFileWrapper : NSObject
- (nullable instancetype)initWithURL:(NSURL *)url options:(NSFileWrapperReadingOptions)options error:(NSError **)outError;
- (instancetype)initDirectoryWithFileWrappers:(NSDictionary<NSString *, NSFileWrapper *> *)childrenByPreferredName;
- (instancetype)initRegularFileWithContents:(NSData *)contents;
@property (readonly, getter=isDirectory) BOOL directory;
@property (readonly, getter=isRegularFile) BOOL regularFile;
@property (nullable, copy) NSString *preferredFilename;
@property (nullable, readonly, copy) NSString *filename;
@property (nullable, readonly, copy) NSData *regularFileContents;
@property (nullable, readonly, copy) NSDictionary<NSString *, NSFileWrapper *> *fileWrappers;
- (BOOL)writeToURL:(NSURL *)url options:(NSFileWrapperWritingOptions)options
    originalContentsURL:(nullable NSURL *)originalContentsURL error:(NSError **)outError;
@end
typedef NSInteger NSModalResponse;
@interface NSSavePanel : NSObject
+ (NSSavePanel *)savePanel;
@property (nullable, readonly, copy) NSURL *URL;
@property (copy) NSString *nameFieldStringValue;
@property (nullable, copy) NSString *title;
@property (nullable, copy) NSString *message;
@property BOOL canCreateDirectories;
- (NSModalResponse)runModal;
@end

/* WindowDragGesture e HelpLink */
@interface NSWindow (NSWindowDragMOS)
- (void)performWindowDragWithEvent:(NSEvent *)event;
@end
@interface NSWorkspace : NSObject
@property (class, readonly, strong) NSWorkspace *sharedWorkspace;
- (BOOL)openURL:(NSURL *)url;
@end
@interface NSHelpManager : NSObject
@property (class, readonly, strong) NSHelpManager *sharedHelpManager;
- (void)openHelpAnchor:(NSString *)anchor inBook:(nullable NSString *)book;
@end


// para View.sharingServices(_:) e View.accessibilitySubrole(_:) do SwiftUI: o mOS não tem serviços de compartilhar,
// a classe só dá o nome ao tipo; o subrole é a string do atributo de acessibilidade, como no AppKit.
@interface NSSharingService : NSObject
@end
typedef NSString *NSAccessibilitySubrole NS_TYPED_EXTENSIBLE_ENUM;


/* tipos do UIKit que o SwiftUI de iOSSupport usa nas assinaturas (ImageRenderer.uiImage, os init(UI...) dos traços,
 * OpenURLOptions): weak_import, como o UIView acima; o SwiftUI acha as classes pelo nome e não liga com o UIKit. */
@interface UIImage (MOSImageRenderer)
+ (UIImage *)imageWithCGImage:(void *)cgImage scale:(CGFloat)scale orientation:(NSInteger)orientation;
@end
__attribute__((weak_import)) @interface UISceneOpenURLOptions : NSObject
@property (nullable, nonatomic, readonly, copy) NSString *sourceApplication;
@property (nullable, nonatomic, readonly) id annotation;
@property (nonatomic, readonly) BOOL openInPlace;
@end
/* BackBoardServices: o processo que pediu a abertura; o mOS não o conhece */
__attribute__((weak_import)) @interface BSProcessHandle : NSObject
@end
typedef NSString *UIContentSizeCategory __attribute__((swift_wrapper(enum)));
typedef NS_ENUM(NSInteger, UITraitEnvironmentLayoutDirection) {
    UITraitEnvironmentLayoutDirectionUnspecified = -1,
    UITraitEnvironmentLayoutDirectionLeftToRight = 0,
    UITraitEnvironmentLayoutDirectionRightToLeft = 1,
};
typedef NS_ENUM(NSInteger, UILegibilityWeight) {
    UILegibilityWeightUnspecified = -1,
    UILegibilityWeightRegular = 0,
    UILegibilityWeightBold = 1,
};
typedef NS_ENUM(NSInteger, UIUserInterfaceSizeClass) {
    UIUserInterfaceSizeClassUnspecified = 0,
    UIUserInterfaceSizeClassCompact = 1,
    UIUserInterfaceSizeClassRegular = 2,
};

NS_ASSUME_NONNULL_END
