/*
 * mOS — UIKit.framework do Mac Catalyst: as classes que os apps referenciam (OBJC_CLASS_$_...), com a hierarquia do SDK
 * da Apple, para subclasses e casts dos apps funcionarem. Ainda sem comportamento próprio além do herdado (UIView,
 * UIViewController, UIControl... em UIKitCore.m); vão ganhando implementação aos poucos
 * (NSShadow: no Catalyst é do UIKit; o libSystem só tem a chave NSShadowAttributeName).
 */
#import "UIKitMOS.h"

#define K(N, S) @interface N : S @end @implementation N @end

/* ---- views */
@interface UIImageView : UIView {
    UIImage *_image;
}
@property(nonatomic, retain) UIImage *image;
@end
@implementation UIImageView
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) _userInteraction = NO;
    return self;
}
- (instancetype)initWithImage:(UIImage *)image {
    CGSize size = image ? image.size : CGSizeMake(0, 0);
    if ((self = [self initWithFrame:CGRectMake(0, 0, size.width, size.height)]))
        _image = [image retain];
    return self;
}
- (void)dealloc { [_image release]; [super dealloc]; }
- (UIImage *)image { return _image; }
- (void)setImage:(UIImage *)image {
    if (_image == image) return;
    [_image release];
    _image = [image retain];
    [self.superview setNeedsLayout];
    [self setNeedsDisplay];
}
- (CGSize)intrinsicContentSize { return _image ? _image.size : [super intrinsicContentSize]; }
- (CGSize)sizeThatFits:(CGSize)size { return _image ? _image.size : CGSizeMake(0, 0); }
- (void)drawRect:(CGRect)dirty {
    if (!_image) return;
    CGRect r = self.bounds;
    CGSize s = _image.size;
    if (s.width <= 0 || s.height <= 0) return;
    if (_contentMode == 1 || _contentMode == 2 || _contentMode == 4) {
        CGFloat x = r.size.width / s.width, y = r.size.height / s.height;
        CGFloat scale = _contentMode == 4 ? 1 : (_contentMode == 1 ? (x < y ? x : y) : (x > y ? x : y));
        r.origin.x += (r.size.width - s.width * scale) / 2;
        r.origin.y += (r.size.height - s.height * scale) / 2;
        r.size = CGSizeMake(s.width * scale, s.height * scale);
    }
    [_image drawInRect:r];
}
@end
K(UISearchTextField, UITextField)
K(UISearchBar, UIView) K(UIToolbar, UIView)
@interface UIVisualEffectView : UIView {
    UIView *_contentView;
}
@property(nonatomic, retain) id effect;
@end
@implementation UIVisualEffectView
- (instancetype)initWithEffect:(id)effect {
    if ((self = [self initWithFrame:CGRectMake(0,0,0,0)])) self.effect = effect;
    return self;
}
- (UIView *)contentView {
    if (!_contentView) {
        _contentView = [[UIView alloc] initWithFrame:self.bounds];
        [self addSubview:_contentView];
    }
    return _contentView;
}
- (void)layoutSubviews { [super layoutSubviews]; _contentView.frame = self.bounds; }
- (void)dealloc { [_effect release]; [_contentView release]; [super dealloc]; }
@end
K(UIActivityIndicatorView, UIView) K(UIProgressView, UIView) K(UIPickerView, UIView)
K(UIDatePicker, UIControl) K(UISlider, UIControl) K(UIStepper, UIControl)
K(UISegmentedControl, UIControl) K(UIPageControl, UIControl) K(UIRefreshControl, UIControl) K(UIInputView, UIView)
K(UITableViewHeaderFooterView, UIView)
/* UIScrollView, UITableView(Cell), UICollectionView(+células, layouts), UINavigation*, UILayoutGuide: UIKitViews.m */
K(UIListContentView, UIView)

/* ---- view controllers */
/* UITabBar, UITabBarItem, UITabBarController, UISplitViewController: UIKitContainers.m */
K(UITableViewController, UIViewController)
K(UICollectionViewController, UIViewController)
K(UISearchController, UIViewController) K(UIPageViewController, UIViewController)
K(UIActivityViewController, UIViewController)
K(UIImagePickerController, UINavigationController)

/* ---- gestos */
/* UIGestureRecognizer, UITapGestureRecognizer, UIPanGestureRecognizer, UILongPressGestureRecognizer, UITouch, UIEvent: UIKitEvents.m */
K(UISwipeGestureRecognizer, UIGestureRecognizer)
K(UIPinchGestureRecognizer, UIGestureRecognizer) K(UIRotationGestureRecognizer, UIGestureRecognizer)
/* UIHoverGestureRecognizer: UIKitEvents.m */
K(UIScreenEdgePanGestureRecognizer, UIPanGestureRecognizer)

/* ---- barras, menus, ações */
K(UIBarButtonItemGroup, NSObject)
K(UIBarAppearance, NSObject) K(UINavigationBarAppearance, UIBarAppearance)
K(UIToolbarAppearance, UIBarAppearance) K(UITabBarAppearance, UIBarAppearance)
/* UIMenuElement, UIMenu, UIAction, UICommand, UIKeyCommand, UIBarItem, UIBarButtonItem, UIButton: UIKitMenus.m */
K(UIDeferredMenuElement, UIMenuElement) K(UIMenuSystem, NSObject)
K(UIMenuController, NSObject) K(UIMenuItem, NSObject)
K(UIContextualAction, NSObject)
K(UISwipeActionsConfiguration, NSObject) K(UIActivity, NSObject) K(UIApplicationShortcutItem, NSObject)
K(UIApplicationShortcutIcon, NSObject)

/* ---- efeitos, animação, feedback, dinâmica */
K(UIVisualEffect, NSObject)
@interface UIBlurEffect : UIVisualEffect
@property(nonatomic) NSInteger style;
@end
@implementation UIBlurEffect
+ (instancetype)effectWithStyle:(NSInteger)style {
    UIBlurEffect *effect = [[[self alloc] init] autorelease];
    effect.style = style;
    return effect;
}
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
@end
 K(UIVibrancyEffect, UIVisualEffect)
K(UIMotionEffect, NSObject) K(UIInterpolatingMotionEffect, UIMotionEffect) K(UIMotionEffectGroup, UIMotionEffect)
K(UIFeedbackGenerator, NSObject) K(UIImpactFeedbackGenerator, UIFeedbackGenerator)
K(UISelectionFeedbackGenerator, UIFeedbackGenerator) K(UINotificationFeedbackGenerator, UIFeedbackGenerator)
/* UIViewPropertyAnimator, UICubicTimingParameters, UISpringTimingParameters: UIKitAnimation.m */
K(UIPercentDrivenInteractiveTransition, NSObject) K(UIDynamicAnimator, NSObject) K(UIDynamicBehavior, NSObject)
K(UIDynamicItemBehavior, UIDynamicBehavior) K(UIFieldBehavior, UIDynamicBehavior) K(UIGravityBehavior, UIDynamicBehavior)
K(UICollisionBehavior, UIDynamicBehavior) K(UIFocusSystem, NSObject) K(UIFocusEffect, NSObject)
K(UIFocusHaloEffect, UIFocusEffect)

/* ---- interações, arrastar e soltar, prévias, ponteiro */
K(UIPreviewParameters, NSObject) K(UITargetedPreview, NSObject) K(UIPreviewTarget, NSObject)
K(UIPreviewInteraction, NSObject) K(UIDragItem, NSObject) K(UIDragInteraction, NSObject) K(UIDropInteraction, NSObject)
K(UIDropProposal, NSObject) K(UITableViewDropProposal, UIDropProposal) K(UIPointerInteraction, NSObject)
K(UIPointerStyle, NSObject) K(UIToolTipInteraction, NSObject) K(UILargeContentViewerInteraction, NSObject)
K(UITextInteraction, NSObject) K(UIPress, NSObject)

/* ---- coleções e tabelas */

K(UICollectionViewCompositionalLayoutConfiguration, NSObject)
K(UICollectionViewLayoutAttributes, NSObject) K(UICollectionViewLayoutInvalidationContext, NSObject)
K(UICollectionViewFlowLayoutInvalidationContext, UICollectionViewLayoutInvalidationContext)
K(UICollectionViewUpdateItem, NSObject) K(UICollectionViewDiffableDataSource, NSObject)
K(NSDiffableDataSourceSnapshot, NSObject) K(NSCollectionLayoutDimension, NSObject) K(NSCollectionLayoutSize, NSObject)
K(NSCollectionLayoutItem, NSObject) K(NSCollectionLayoutGroup, NSCollectionLayoutItem) K(NSCollectionLayoutSection, NSObject)
K(NSCollectionLayoutEdgeSpacing, NSObject) K(NSCollectionLayoutSpacing, NSObject)
K(NSCollectionLayoutSupplementaryItem, NSCollectionLayoutItem)
K(NSCollectionLayoutBoundarySupplementaryItem, NSCollectionLayoutSupplementaryItem)
K(NSCollectionLayoutDecorationItem, NSCollectionLayoutItem)
K(UIListContentConfiguration, NSObject) K(UIBackgroundConfiguration, NSObject) K(UIButtonConfiguration, NSObject)
K(UICellAccessoryCustomView, NSObject)
/* Índice latino (português e inglês). Nomes sem inicial alfabética vão para #. */
@interface UILocalizedIndexedCollation : NSObject
@end
@implementation UILocalizedIndexedCollation
+ (instancetype)currentCollation {
    static UILocalizedIndexedCollation *current;
    @synchronized(self) {
        if (!current) current = [[self alloc] init];
        return current;
    }
}
- (NSArray *)sectionTitles {
    return @[@"A", @"B", @"C", @"D", @"E", @"F", @"G", @"H", @"I", @"J", @"K", @"L", @"M",
             @"N", @"O", @"P", @"Q", @"R", @"S", @"T", @"U", @"V", @"W", @"X", @"Y", @"Z", @"#"];
}
- (NSArray *)sectionIndexTitles { return self.sectionTitles; }
- (NSInteger)sectionForSectionIndexTitleAtIndex:(NSInteger)index { return index; }
- (NSInteger)sectionForObject:(id)object collationStringSelector:(SEL)selector {
    NSString *text = [object performSelector:selector];
    if (!text.length) return 26;
    unsigned short ch = [text.uppercaseString characterAtIndex:0];
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    NSString *accented = @"ÀÁÂÃÄÅÇÈÉÊËÌÍÎÏÑÒÓÔÕÖÙÚÛÜÝ";
    for (NSUInteger i = 0; i < accented.length; i++)
        if ([accented characterAtIndex:i] == ch) return "AAAAAACEEEEIIIINOOOOOUUUUY"[i] - 'A';
    return 26;
}
@end

/* ---- texto */
/* TextKit: texto mutável, contêiner em pontos e desenho pelo AppKit. */
@interface NSTextContainer : NSObject
@property(nonatomic) CGSize size;
@property(nonatomic) CGFloat lineFragmentPadding;
@property(nonatomic) NSUInteger maximumNumberOfLines;
@end
@implementation NSTextContainer
- (instancetype)initWithSize:(CGSize)size {
    if ((self = [super init])) { _size = size; _lineFragmentPadding = 5; }
    return self;
}
- (instancetype)init { return [self initWithSize:CGSizeMake(0, 0)]; }
@end
@class NSTextStorage;
@interface NSLayoutManager : NSObject
@property(nonatomic, assign) NSTextStorage *textStorage;
@property(nonatomic, retain) NSTextContainer *container;
@property(nonatomic) BOOL usesFontLeading;
@end
@interface NSTextStorage : NSMutableAttributedString {
    NSMutableArray *_managers;
}
@end
@implementation NSTextStorage
- (void)addLayoutManager:(NSLayoutManager *)manager {
    if (!_managers) _managers = [[NSMutableArray alloc] init];
    [_managers addObject:manager];
    manager.textStorage = self;
}
- (void)removeLayoutManager:(NSLayoutManager *)manager {
    [_managers removeObject:manager];
    if (manager.textStorage == self) manager.textStorage = nil;
}
- (void)dealloc {
    for (NSLayoutManager *m in _managers) m.textStorage = nil;
    [_managers release];
    [super dealloc];
}
@end
@implementation NSLayoutManager
- (void)dealloc { [_container release]; [super dealloc]; }
- (void)addTextContainer:(NSTextContainer *)container { self.container = container; }
- (void)ensureLayoutForTextContainer:(NSTextContainer *)container { self.container = container; }
- (NSUInteger)numberOfGlyphs { return _textStorage.string.length; }
- (NSRange)glyphRangeForTextContainer:(NSTextContainer *)container { return NSMakeRange(0, self.numberOfGlyphs); }
/* A medição e o desenho percorrem os mesmos intervalos UTF-16. */
- (CGFloat)_line:(NSRange)range at:(CGPoint)point draw:(BOOL)draw {
    NSUInteger end = range.location + range.length;
    CGFloat x = 0;
    for (NSUInteger i = range.location; i < end;) {
        NSRange run = {0, 0};
        NSDictionary *attrs = [_textStorage attributesAtIndex:i effectiveRange:&run];
        NSUInteger stop = run.location + run.length;
        if (stop <= i || stop > end) stop = end;
        UIFont *font = attrs[NSFontAttributeName];
        UIColor *color = attrs[NSForegroundColorAttributeName];
        if (![font isKindOfClass:[UIFont class]]) font = [UIFont systemFontOfSize:13];
        if (![color isKindOfClass:[UIColor class]]) color = attrs[@"NSLink"] ? [UIColor systemBlueColor] : [UIColor labelColor];
        NSDictionary *style = mos_text_attributes(font, color);
        NSString *text = mos_visible_text([_textStorage.string substringWithRange:NSMakeRange(i, stop-i)]);
        if (draw) [text drawAtPoint:NSMakePoint(point.x + x, point.y) withAttributes:style];
        x += [text sizeWithAttributes:style].width;
        i = stop;
    }
    return x;
}
- (CGRect)_layout:(NSTextContainer *)container range:(NSRange)range at:(CGPoint)point draw:(BOOL)draw {
    NSString *text = _textStorage.string;
    if (!text.length || range.location >= text.length || !range.length) return CGRectMake(0, 0, 0, 0);
    NSUInteger end = range.length > text.length - range.location ? text.length : range.location + range.length;
    NSDictionary *attrs = [_textStorage attributesAtIndex:range.location effectiveRange:NULL];
    UIFont *font = attrs[NSFontAttributeName];
    if (![font isKindOfClass:[UIFont class]]) font = [UIFont systemFontOfSize:13];
    CGFloat padding = container.lineFragmentPadding, limit = container.size.width - 2 * padding;
    CGFloat height = __builtin_ceil(font.pointSize * 1.25), widest = 0;
    NSUInteger lines = 0, start = range.location;
    while (start < end) {
        NSUInteger stop = start;
        CGFloat width = 0;
        for (NSUInteger i = start; i <= end; i++) {
            unsigned ch = i == end ? '\n' : [text characterAtIndex:i];
            if (ch != ' ' && ch != '\n') continue;
            CGFloat w = [self _line:NSMakeRange(start, i-start) at:point draw:NO];
            if (limit > 0 && w > limit && stop > start) break;
            stop = i;
            width = w;
            if (ch == '\n') break;
        }
        if (width > widest) widest = width;
        if (draw) {
            CGFloat x = limit > width && limit < 100000 ? (limit - width) / 2 : 0;
            [self _line:NSMakeRange(start, stop-start) at:CGPointMake(point.x + padding + x, point.y + lines * height) draw:YES];
        }
        lines++;
        if (container.maximumNumberOfLines && lines >= container.maximumNumberOfLines) break;
        start = stop + 1;
    }
    return CGRectMake(0, 0, widest + 2 * padding, lines * height);
}
- (CGRect)usedRectForTextContainer:(NSTextContainer *)container {
    return [self _layout:container range:[self glyphRangeForTextContainer:container] at:CGPointMake(0, 0) draw:NO];
}
- (void)drawGlyphsForGlyphRange:(NSRange)range atPoint:(CGPoint)p {
    [self _layout:_container range:range at:p draw:YES];
}
@end

K(NSTextContentManager, NSObject) K(NSTextContentStorage, NSTextContentManager) K(NSTextTab, NSObject)
K(NSStringDrawingContext, NSObject) K(UITextPosition, NSObject)
K(UITextRange, NSObject) K(UITextSelectionRect, NSObject) K(UITextInputMode, NSObject)
K(UITextInputStringTokenizer, NSObject) K(UISearchToken, NSObject)

/* ---- imagens, gráficos, impressão, recursos */
K(UIImageConfiguration, NSObject) K(UIImageSymbolConfiguration, UIImageConfiguration) K(UIImageAsset, NSObject)
K(UIGraphicsRendererFormat, NSObject) K(UIGraphicsImageRendererFormat, UIGraphicsRendererFormat)
K(UIGraphicsRenderer, NSObject) K(UIGraphicsImageRenderer, UIGraphicsRenderer) K(UIGraphicsPDFRenderer, UIGraphicsRenderer)
K(UIBezierPath, NSObject) K(UIPrintFormatter, NSObject) K(UISimpleTextPrintFormatter, UIPrintFormatter)
K(UIPrintInteractionController, NSObject) K(UIPrintInfo, NSObject) K(UIPrintPageRenderer, NSObject)
@interface NSBundle (MOSDataAsset)
- (NSData *)_mosDataAssetNamed:(NSString *)name type:(NSString **)type;
@end
@interface NSDataAsset : NSObject <NSCopying> {
    NSString *_name;
    NSData *_data;
    NSString *_type;
}
@end
@implementation NSDataAsset
- (instancetype)initWithName:(NSString *)name bundle:(NSBundle *)bundle {
    if ((self = [super init])) {
        if (!bundle) bundle = [NSBundle mainBundle];
        NSString *type = nil;
        _data = [[bundle _mosDataAssetNamed:name type:&type] retain];
        _type = [type copy];
        if (!_data) { [self release]; return nil; }
        _name = [name copy];
        extern void mos_vector_asset(NSString *, NSString *, NSData *);
        mos_vector_asset(_name, _type, _data);
    }
    return self;
}
- (instancetype)initWithName:(NSString *)name { return [self initWithName:name bundle:nil]; }
- (NSString *)name { return _name; }
- (NSData *)data { return _data; }
- (NSString *)typeIdentifier { return _type; }
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (void)dealloc { [_type release]; [_data release]; [_name release]; [super dealloc]; }
@end
 K(UINib, NSObject) K(UIStoryboard, NSObject)

/* ---- apresentação, cenas, sistema */
K(UIPresentationController, NSObject) K(UISheetPresentationController, UIPresentationController)
K(UISheetPresentationControllerDetent, NSObject) K(UISceneOpenURLOptions, NSObject) K(UIOpenURLContext, NSObject)
K(UIWindowSceneActivationRequestOptions, NSObject) K(UIPasteboard, NSObject) K(UIDocumentInteractionController, NSObject)
K(UIAccessibilityElement, NSObject) K(UIAccessibilityCustomAction, NSObject) K(UIAccessibilityCustomRotor, NSObject)
K(UIAccessibilityCustomRotorItemResult, NSObject) K(NSShadow, NSObject) K(UICellConfigurationState, NSObject)
