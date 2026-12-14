/* mOS — acréscimos da onda 8 ao módulo clang AppKit mínimo (AppKitOnda8.swift): o que os inicializadores de
 * NSPopUpButton do overlay, o Codable de NSMenuItemBadge e os literais de cor e imagem chamam. Valores das enumerações
 * como no AppKit do macOS; as classes e os seletores são do libSystem.mos (appkit*.c). */
#pragma once
#import "AppKit_mos.h"

typedef NS_ENUM(unsigned long, NSBezelStyle) {
    NSBezelStyleAutomatic = 0,
    NSBezelStylePush = 1,
} NS_SWIFT_NAME(NSButton.BezelStyle);

typedef NS_ENUM(unsigned long, NSCellImagePosition) {
    NSNoImage = 0,
    NSImageOnly = 1,
    NSImageLeft = 2,
    NSImageRight = 3,
    NSImageBelow = 4,
    NSImageAbove = 5,
    NSImageOverlaps = 6,
    NSImageLeading = 7,
    NSImageTrailing = 8,
} NS_SWIFT_NAME(NSControl.ImagePosition);

typedef NS_ENUM(unsigned long, NSImageScaling) {
    NSImageScaleProportionallyDown NS_SWIFT_NAME(scaleProportionallyDown) = 0,
    NSImageScaleAxesIndependently NS_SWIFT_NAME(scaleAxesIndependently) = 1,
    NSImageScaleNone NS_SWIFT_NAME(scaleNone) = 2,
    NSImageScaleProportionallyUpOrDown NS_SWIFT_NAME(scaleProportionallyUpOrDown) = 3,
};

typedef NS_ENUM(long, NSLineBreakMode) {
    NSLineBreakByWordWrapping = 0,
    NSLineBreakByCharWrapping = 1,
    NSLineBreakByClipping = 2,
    NSLineBreakByTruncatingHead = 3,
    NSLineBreakByTruncatingTail = 4,
    NSLineBreakByTruncatingMiddle = 5,
};

typedef NS_ENUM(unsigned long, NSButtonType) {
    NSButtonTypeMomentaryLight = 0,
    NSButtonTypePushOnPushOff = 1,
    NSButtonTypeToggle = 2,
    NSButtonTypeSwitch = 3,
    NSButtonTypeRadio = 4,
    NSButtonTypeMomentaryChange = 5,
    NSButtonTypeOnOff = 6,
    NSButtonTypeMomentaryPushIn = 7,
} NS_SWIFT_NAME(NSButton.ButtonType);

typedef NS_ENUM(long, NSMenuItemBadgeType) {
    NSMenuItemBadgeTypeNone = 0,
    NSMenuItemBadgeTypeUpdates = 1,
    NSMenuItemBadgeTypeNewItems = 2,
    NSMenuItemBadgeTypeAlerts = 3,
} NS_SWIFT_NAME(NSMenuItemBadge.BadgeType);

@interface NSFont (MOSOnda8)
+ (nonnull NSFont *)systemFontOfSize:(CGFloat)fontSize;
@end

@interface NSMenu (MOSOnda8)
@property (readonly) long numberOfItems;
- (nullable NSMenuItem *)itemAtIndex:(long)index;
@end

@interface NSMenuItem (MOSOnda8)
@property (copy, nonnull) NSString *title;
@property (strong, nullable) NSImage *image;
@property (getter=isHidden) BOOL hidden;
@end

@interface NSResponder (MOSOnda8)
@property (strong, nullable) NSMenu *menu;
@end

@interface NSView (MOSOnda8)
- (nonnull instancetype)initWithFrame:(CGRect)frameRect;
@end

@interface NSControl (MOSOnda8)
@property (strong, nullable) NSFont *font;
@property (weak, nullable) id target;
@property (nullable) SEL action;
@property NSLineBreakMode lineBreakMode;
@property (strong, nullable) __kindof NSCell *cell;
- (void)sizeToFit;
@end

@interface NSButton (MOSOnda8)
@property NSBezelStyle bezelStyle;
@property NSCellImagePosition imagePosition;
@property NSImageScaling imageScaling;
- (void)setButtonType:(NSButtonType)type;
@end

@interface NSPopUpButton (MOSOnda8)
@property BOOL pullsDown;
- (void)selectItemAtIndex:(long)index;
@end

@interface NSMenuItemCell (MOSOnda8)
@property (strong, nullable) NSMenuItem *menuItem;
@end

@interface NSPopUpButtonCell (MOSOnda8)
@property BOOL usesItemFromMenu;
@end

@interface NSMenuItemBadge (MOSOnda8)
- (nonnull instancetype)initWithCount:(long)itemCount type:(NSMenuItemBadgeType)type;
- (nonnull instancetype)initWithCount:(long)itemCount;
- (nonnull instancetype)initWithString:(nonnull NSString *)string;
@property (readonly) long itemCount;
@property (readonly) NSMenuItemBadgeType type;
@property (readonly, copy, nullable) NSString *stringValue __attribute__((swift_private));
@end
