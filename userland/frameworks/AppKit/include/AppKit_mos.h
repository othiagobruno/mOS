/* mOS — o mínimo das interfaces do AppKit para o overlay Swift (userland/frameworks/AppKit/AppKit.swift) ter os nomes
 * mangled da Apple (__C.NSEvent, __C.NSLayoutPriority, __C.NSCollectionView...). As classes existem no libSystem.mos. */
#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

typedef float NSLayoutPriority __attribute__((swift_wrapper(struct)));

@interface NSEvent : NSObject
@property (readonly) unsigned long type;
@property (readonly, nullable, copy) NSString *charactersIgnoringModifiers;
@end

@interface NSImage : NSObject
+ (nullable instancetype)imageNamed:(nonnull NSString *)name;
- (nonnull instancetype)initWithSize:(CGSize)size;
@end

@interface NSResponder : NSObject
@end
@interface NSView : NSResponder
@end
@interface NSViewController : NSResponder
@end
@interface NSCollectionViewItem : NSViewController
@end

@class NSCollectionView;
@protocol NSCollectionViewElement;
@protocol NSCollectionViewDataSource <NSObject>
@required
- (long)collectionView:(nonnull NSCollectionView *)collectionView numberOfItemsInSection:(long)section;
- (nonnull NSCollectionViewItem *)collectionView:(nonnull NSCollectionView *)collectionView itemForRepresentedObjectAtIndexPath:(nonnull NSIndexPath *)indexPath;
@optional
- (long)numberOfSectionsInCollectionView:(nonnull NSCollectionView *)collectionView;
- (nonnull NSView<NSCollectionViewElement> *)collectionView:(nonnull NSCollectionView *)collectionView viewForSupplementaryElementOfKind:(nonnull NSString *)kind atIndexPath:(nonnull NSIndexPath *)indexPath;
@end

@interface NSCollectionView : NSView
@property (nullable, weak) id<NSCollectionViewDataSource> dataSource;
- (void)reloadData;
@end

/* ---- acréscimos para AppKit_Modern.swift (APIs do macOS 14 a 26). Os métodos marcados swift_private aparecem com
 * "__" no Swift; o overlay põe a forma da Apple por cima. */
typedef long NSWindowLevel __attribute__((swift_wrapper(struct)));
typedef struct NSEdgeInsets { CGFloat top; CGFloat left; CGFloat bottom; CGFloat right; } NSEdgeInsets;

@interface NSColorSpace : NSObject
+ (nonnull NSColorSpace *)sRGBColorSpace;
@end
@interface NSColor : NSObject
+ (nonnull NSColor *)colorWithSRGBRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
+ (nullable NSColor *)colorNamed:(nonnull NSString *)name bundle:(nullable NSBundle *)bundle;
@end
@interface NSParagraphStyle : NSObject
@end
@interface NSImage (MOSModern)
- (nullable instancetype)initWithContentsOfFile:(nonnull NSString *)path;
- (nullable instancetype)initWithData:(nonnull NSData *)data;
@property (readonly, nullable) NSData *TIFFRepresentation;
@end
@interface NSBundle (MOSAppKitImages)
- (nullable NSImage *)imageForResource:(nonnull NSString *)name;
- (nullable NSString *)pathForImageResource:(nonnull NSString *)name;
@end

@interface NSView (MOSModern)
@property BOOL needsDisplay;
@property BOOL needsLayout;
@property BOOL needsUpdateConstraints;
- (void)invalidateIntrinsicContentSize;
- (void)invalidateRestorableState;
@property (readonly) NSEdgeInsets safeAreaInsets;
@end
@interface NSViewController (MOSModern)
@property (strong, nonnull) NSView *view;
@property (readonly, getter=isViewLoaded) BOOL viewLoaded;
- (void)loadViewIfNeeded;
@end
@interface NSWindowController : NSResponder
@end
@interface NSStoryboard : NSObject
- (nullable id)instantiateInitialController __attribute__((swift_private));
- (nullable id)instantiateInitialControllerWithCreator:(id _Nullable (^ _Nullable)(NSCoder * _Nonnull coder))block __attribute__((swift_private));
- (nonnull id)instantiateControllerWithIdentifier:(nonnull NSString *)identifier
                                          creator:(id _Nullable (^ _Nullable)(NSCoder * _Nonnull coder))block __attribute__((swift_private));
@end
@interface NSStackView : NSView
@end
typedef float NSStackViewVisibilityPriority __attribute__((swift_wrapper(struct))) __attribute__((swift_name("NSStackView.VisibilityPriority")));
@interface NSGradient : NSObject
- (nullable instancetype)initWithColors:(nonnull NSArray *)colors atLocations:(const CGFloat * _Nullable)locations
                             colorSpace:(nonnull NSColorSpace *)colorSpace __attribute__((swift_private));
@end
@interface NSMenuItem : NSObject
+ (nonnull NSMenuItem *)sectionHeaderWithTitle:(nonnull NSString *)title __attribute__((swift_private));
@end
@interface NSPasteboard : NSObject
+ (nonnull NSPasteboard *)generalPasteboard;
- (nullable NSString *)stringForType:(nonnull NSString *)type;
@end

/* DataDetection (macOS 15); as classes são do libSystem.mos (appkit_view_more.c) */
@interface DDMatch : NSObject
@property (readonly, nonnull) NSString *matchedString;
@property (readonly) NSRange range;
@end
@interface DDMatchLink : DDMatch
@property (readonly, nonnull) NSURL *URL;
@end
DDMatch * _Nonnull cx_ddmatch_new(int kind, NSString * _Nonnull matched, NSRange range, id _Nullable value);

/* tabela e coleção para as fontes de dados "diffable" */
@class NSTableView;
@interface NSTableColumn : NSObject
@end
@interface NSTableRowView : NSView
@end
@protocol NSTableViewDataSource <NSObject>
@optional
- (long)numberOfRowsInTableView:(nonnull NSTableView *)tableView;
- (nullable NSView *)tableView:(nonnull NSTableView *)tableView viewForTableColumn:(nullable NSTableColumn *)tableColumn row:(long)row;
@end
@interface NSTableView : NSView
@property (nullable, weak) id<NSTableViewDataSource> dataSource;
- (void)reloadData;
@end
@protocol NSCollectionViewElement <NSObject>
@end

@class NSMenu;
/* ---- acréscimos para AppKit_Mensagens.swift e AppKit_Tipos.swift: as classes que as mensagens de notificação
 * (NSWindow.DidBecomeKeyMessage...) e as extensões Swift do macOS 15 a 26 citam. Só as declarações que o overlay usa;
 * as classes são as do libSystem.mos. Os tipos C seguem os nomes da Apple (o mangling sai deles). */
typedef NS_ENUM(long, NSUserInterfaceLayoutDirection) {
    NSUserInterfaceLayoutDirectionLeftToRight = 0,
    NSUserInterfaceLayoutDirectionRightToLeft = 1,
};
typedef NS_ENUM(unsigned long, NSCompositingOperation) {
    NSCompositingOperationClear = 0,
    NSCompositingOperationCopy = 1,
    NSCompositingOperationSourceOver = 2,
};
typedef NS_OPTIONS(long, NSUnderlineStyle) {
    NSUnderlineStyleNone = 0x00,
    NSUnderlineStyleSingle = 0x01,
    NSUnderlineStyleThick = 0x02,
    NSUnderlineStyleDouble = 0x09,
    NSUnderlineStylePatternSolid = 0x0000,
    NSUnderlineStylePatternDot = 0x0100,
    NSUnderlineStylePatternDash = 0x0200,
    NSUnderlineStylePatternDashDot = 0x0300,
    NSUnderlineStylePatternDashDotDot = 0x0400,
    NSUnderlineStyleByWord = 0x8000,
};
typedef double NSAppKitVersion NS_TYPED_EXTENSIBLE_ENUM;
/* No SDK é NSAttributedString.TextEffectStyle; o Foundation do mOS não declara NSAttributedString, então o tipo fica
 * com o nome C (o mangling, So17NSTextEffectStylea, é o mesmo) */
typedef NSString * NSTextEffectStyle __attribute__((swift_wrapper(struct)));

void NSRectFillListUsingOperation(const CGRect * _Nonnull rects, long count, NSCompositingOperation op);
void NSRectFillListWithColorsUsingOperation(const CGRect * _Nonnull rects, NSColor * _Nonnull const * _Nonnull colors, long num, NSCompositingOperation op);
void NSRectClipList(const CGRect * _Nonnull rects, long count);
void NSRectFillUsingOperation(CGRect rect, NSCompositingOperation op);

@interface NSLayoutGuide : NSObject
@end
@interface NSViewLayoutRegion : NSObject
+ (nonnull NSViewLayoutRegion *)safeAreaLayoutRegionWithCornerAdaptation:(long)axis NS_SWIFT_NAME(__mosSafeArea(axis:));
+ (nonnull NSViewLayoutRegion *)marginsLayoutRegionWithCornerAdaptation:(long)axis NS_SWIFT_NAME(__mosMargins(axis:));
@end
@interface NSView (MOSLayoutRegion)
- (nonnull NSLayoutGuide *)layoutGuideForLayoutRegion:(nonnull NSViewLayoutRegion *)region NS_SWIFT_NAME(__mosLayoutGuide(region:));
- (CGRect)rectForLayoutRegion:(nonnull NSViewLayoutRegion *)region NS_SWIFT_NAME(__mosRect(region:));
@end

@interface NSText : NSView
@end
@interface NSTextView : NSText
@end
@interface NSScrollView : NSView
@end
@interface NSClipView : NSView
@end
@interface NSSplitView : NSView
@end
@interface NSControl : NSView
@end
@interface NSScroller : NSControl
@end
@interface NSRuleEditor : NSControl
@end
@interface NSBrowser : NSControl
@end
@interface NSButton : NSControl
@end
@interface NSPopUpButton : NSButton
@end
@interface NSTextField : NSControl
@end
@interface NSComboBox : NSTextField
@end
@interface NSImageView : NSControl
@end
@interface NSCell : NSObject
@end
@interface NSActionCell : NSCell
@end
@interface NSButtonCell : NSActionCell
@end
@interface NSMenuItemCell : NSButtonCell
@end
@interface NSPopUpButtonCell : NSMenuItemCell
@end
@interface NSOutlineView : NSTableView
@end
typedef NS_OPTIONS(unsigned long, NSTableViewAnimationOptions) {
    NSTableViewAnimationEffectNone = 0x0,
    NSTableViewAnimationEffectFade = 0x1,
    NSTableViewAnimationEffectGap = 0x2,
    NSTableViewAnimationSlideUp = 0x10,
    NSTableViewAnimationSlideDown = 0x20,
    NSTableViewAnimationSlideLeft = 0x30,
    NSTableViewAnimationSlideRight = 0x40,
} NS_SWIFT_NAME(NSTableView.AnimationOptions);
@interface NSWindow : NSResponder
@end
@interface NSPanel : NSWindow
@end
@interface NSWindowController (MOSTipos)
@property (nullable, strong) NSWindow *window;
@end
@interface NSColor (MOSRotulos)
/* As cores de rótulo do sistema que o Swift do overlay usa (a tabela fica em userland/libsystem/appearance_core.c). */
@property (class, strong, readonly, nonnull) NSColor *quinaryLabelColor __attribute__((swift_name("quinaryLabelColor")));   /* como o AppKit.apinotes */
@end
@interface NSColor (MOSTipos)
+ (nonnull NSColor *)colorWithWhite:(CGFloat)white alpha:(CGFloat)alpha;
@end
@interface NSColorPanel : NSPanel
@end
@interface NSApplication : NSResponder
@property (class, readonly, strong, nonnull) NSApplication *sharedApplication NS_SWIFT_NAME(shared);
@end
@interface NSPopover : NSResponder
@end
typedef NSString * NSPopoverCloseReasonValue __attribute__((swift_wrapper(struct))) NS_SWIFT_NAME(NSPopover.CloseReason);
@interface NSMenu : NSObject
@end
@interface NSMenuItemBadge : NSObject
@end
@interface NSToolbar : NSObject
@end
@interface NSToolbarItem : NSObject
@end
@interface NSWorkspace : NSObject
@property (class, readonly, strong, nonnull) NSWorkspace *sharedWorkspace NS_SWIFT_NAME(shared);
@end
@interface NSRunningApplication : NSObject
@end
@interface NSScreen : NSObject
@property (readonly, copy, nonnull) NSDictionary *deviceDescription;
@end
@interface NSSpellChecker : NSObject
@end
@interface NSColorList : NSObject
@end
@interface NSFont : NSObject
@end
@interface NSImageRep : NSObject
@end
@interface NSHelpManager : NSObject
@end
@interface NSTextInputContext : NSObject
@end
@interface NSTextAlternatives : NSObject
@end
@interface NSShadow : NSObject
@end
@interface NSTextAttachment : NSObject
@end
@interface NSGlyphInfo : NSObject
@end
@interface NSFontCollection : NSObject
@end
typedef NSString * NSFontCollectionActionTypeKey __attribute__((swift_wrapper(struct))) NS_SWIFT_NAME(NSFontCollection.ActionTypeKey);
typedef NS_OPTIONS(unsigned long, NSFontCollectionVisibility) {
    NSFontCollectionVisibilityProcess = (1UL << 0),
    NSFontCollectionVisibilityUser = (1UL << 1),
    NSFontCollectionVisibilityComputer = (1UL << 2),
} NS_SWIFT_NAME(NSFontCollection.Visibility);

/* cursores de redimensionamento do macOS 15 (appkit_cursor.c) */
@interface NSCursor : NSObject
@end
typedef NS_ENUM(unsigned long, NSCursorFrameResizePosition) {
    NSCursorFrameResizePositionTop = (1 << 0),
    NSCursorFrameResizePositionLeft = (1 << 1),
    NSCursorFrameResizePositionBottom = (1 << 2),
    NSCursorFrameResizePositionRight = (1 << 3),
    NSCursorFrameResizePositionTopLeft = (1 << 0) | (1 << 1),
    NSCursorFrameResizePositionTopRight = (1 << 0) | (1 << 3),
    NSCursorFrameResizePositionBottomLeft = (1 << 2) | (1 << 1),
    NSCursorFrameResizePositionBottomRight = (1 << 2) | (1 << 3),
} NS_SWIFT_NAME(NSCursor.FrameResizePosition);
@interface NSCursor (MOSRedimensionar)
+ (nonnull NSCursor *)columnResizeCursorInDirections:(unsigned long)directions NS_SWIFT_NAME(__mosColumnResize(directions:));
+ (nonnull NSCursor *)rowResizeCursorInDirections:(unsigned long)directions NS_SWIFT_NAME(__mosRowResize(directions:));
+ (nonnull NSCursor *)frameResizeCursorFromPosition:(NSCursorFrameResizePosition)position inDirections:(unsigned long)directions NS_SWIFT_NAME(__mosFrameResize(position:directions:));
@end

/* AppKit_overlay.c: NSKeyedArchiver/NSKeyedUnarchiver para os atributos codificáveis do AppKitAttributes e os objetos
 * associados (objc_setAssociatedObject) das propriedades Swift guardadas em objetos ObjC */
NSData * _Nullable mos_ak_arquivar(id _Nonnull obj) NS_SWIFT_NAME(__mos_ak_arquivar(_:));
id _Nullable mos_ak_desarquivar(NSData * _Nonnull data, Class _Nonnull cls) NS_SWIFT_NAME(__mos_ak_desarquivar(_:_:));
id _Nullable mos_ak_assoc_get(id _Nonnull obj, const void * _Nonnull key) NS_SWIFT_NAME(__mos_ak_assoc_get(_:_:));
void mos_ak_assoc_set(id _Nonnull obj, const void * _Nonnull key, id _Nullable value) NS_SWIFT_NAME(__mos_ak_assoc_set(_:_:_:));
