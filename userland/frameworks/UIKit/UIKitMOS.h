/*
 * mOS — UIKit.framework do Mac Catalyst: interfaces internas das classes. Os nomes e a hierarquia são os do SDK da Apple
 * (os apps Catalyst herdam delas: OBJC_CLASS_$_UIView etc.). O comportamento de verdade está em UIKitCore.m
 * (UIApplicationMain, UIApplication, UIScene/UIWindowScene, UIWindow sobre NSWindow, UIView desenhada por uma NSView
 * hospedeira, UIViewController, UIColor, UIFont, UIImage, UIScreen, UIDevice); as demais classes (UIKitClasses.m)
 * existem com a hierarquia certa e os métodos herdados, e vão ganhando implementação aos poucos.
 */
#import <AppKit/AppKit.h>

/* ---- o que o Foundation.h mínimo do SDK do mOS não declara (as classes existem no libSystem) */
typedef struct _NSZone NSZone;
@interface NSProcessInfo (MOSUptime)
- (NSTimeInterval)systemUptime;
@end
typedef NS_ENUM(NSInteger, NSComparisonResult) { NSOrderedAscending = -1L, NSOrderedSame, NSOrderedDescending };
@interface NSSet : NSObject <NSFastEnumeration>
+ (instancetype)set;
- (NSUInteger)count;
- (NSArray *)allObjects;
- (BOOL)containsObject:(id)o;
- (id)anyObject;
+ (instancetype)setWithObject:(id)o;
@end
@interface NSMutableSet : NSSet
- (void)addObject:(id)o;
- (void)removeObject:(id)o;
@end
@class NSURL;
@interface NSUUID : NSObject
@end
#ifndef MOS_NSATTRIBUTEDSTRING_DECLARED  /* o Foundation.h do overlay pode declará-lo por inteiro */
@interface NSAttributedString : NSObject
- (instancetype)initWithString:(NSString *)s;
- (NSString *)string;
@end
@interface NSMutableAttributedString : NSAttributedString
@end
#endif

typedef struct { CGFloat top, left, bottom, right; } UIEdgeInsets;

/* Geometria do UIKit. Os layouts batem com CoreGraphics/QuartzCore; o typedef fica aqui para o framework não
 * incluir CoreGraphics.h (que redefiniria CGPoint/CGRect já vindos do Foundation). */
#ifndef MOS_CGAFFINE_DEFINED
#define MOS_CGAFFINE_DEFINED
typedef struct CGAffineTransform { CGFloat a, b, c, d, tx, ty; } CGAffineTransform;
#endif
#ifndef MOS_CAT3D_DEFINED
#define MOS_CAT3D_DEFINED
typedef struct CATransform3D {
    CGFloat m11, m12, m13, m14, m21, m22, m23, m24, m31, m32, m33, m34, m41, m42, m43, m44;
} CATransform3D;
#endif

/* ---- raiz da cadeia de resposta */
@interface UIResponder : NSObject
- (UIResponder *)nextResponder;
- (BOOL)becomeFirstResponder;
- (BOOL)resignFirstResponder;
- (BOOL)canBecomeFirstResponder;
- (BOOL)isFirstResponder;
- (void)touchesBegan:(NSSet *)touches withEvent:(id)event;
@end

@class UIView, UIWindow, UIViewController, UIScene, UIWindowScene, UISceneSession, UIColor, UIFont, UIImage, UIScreen;

@interface UIColor : NSObject <NSCopying> {
@public
    CGFloat _r, _g, _b, _a;
    void *_cg;
}
+ (UIColor *)colorWithRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a;
+ (UIColor *)colorWithWhite:(CGFloat)w alpha:(CGFloat)a;
- (instancetype)initWithRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a;
- (void *)CGColor;
- (void)setFill;
+ (UIColor *)systemBackgroundColor;
+ (UIColor *)labelColor;
+ (UIColor *)systemGreenColor;
+ (UIColor *)systemGray4Color;
+ (UIColor *)placeholderTextColor;
+ (UIColor *)opaqueSeparatorColor;
- (UIColor *)colorWithAlphaComponent:(CGFloat)a;
+ (UIColor *)systemBlueColor;
+ (UIColor *)whiteColor;
+ (UIColor *)blackColor;
+ (UIColor *)clearColor;
- (void)set;
@end

@interface UIFont : NSObject <NSCopying> {
@public
    NSString *_name;
    CGFloat _size, _weight;
}
+ (UIFont *)systemFontOfSize:(CGFloat)s;
+ (UIFont *)systemFontOfSize:(CGFloat)s weight:(CGFloat)w;
+ (UIFont *)boldSystemFontOfSize:(CGFloat)s;
+ (UIFont *)fontWithName:(NSString *)n size:(CGFloat)s;
+ (UIFont *)preferredFontForTextStyle:(NSString *)style;
- (CGFloat)pointSize;
- (NSString *)fontName;
- (NSString *)familyName;
- (UIFont *)fontWithSize:(CGFloat)s;
@end

@interface UIImage : NSObject {
@public
    void *_cg;          /* CGImageRef */
    CGFloat _scale;
}
+ (UIImage *)imageWithCGImage:(void *)cg;
+ (UIImage *)imageNamed:(NSString *)n;
+ (UIImage *)imageNamed:(NSString *)n inBundle:(NSBundle *)bundle compatibleWithTraitCollection:(id)traits;
+ (UIImage *)imageWithData:(NSData *)data;
+ (UIImage *)systemImageNamed:(NSString *)n;
- (instancetype)initWithCGImage:(void *)cg;
- (instancetype)initWithData:(NSData *)d;
- (void *)CGImage;
- (void)drawInRect:(CGRect)rect;
- (CGSize)size;
- (CGFloat)scale;
@end

@interface UIScreen : NSObject
+ (UIScreen *)mainScreen;
- (CGRect)bounds;
- (CGFloat)scale;
- (CGFloat)nativeScale;
@end

@interface UIDevice : NSObject
+ (UIDevice *)currentDevice;
- (NSInteger)userInterfaceIdiom;
@end

@interface UITraitCollection : NSObject
+ (UITraitCollection *)currentTraitCollection;
@end

@interface UIView : UIResponder {
@public
    CGRect _frame;
    CGPoint _boundsOrigin;
    UIView *_superview;
    NSMutableArray *_subviews;
    UIColor *_backgroundColor;
    BOOL _hidden, _userInteraction, _clipsToBounds, _tamic;
    CGFloat _alpha;
    NSInteger _tag;
    id _layer;
    UIColor *_tintColor;
    NSInteger _contentMode;
    NSUInteger _autoresizingMask;
    NSMutableArray *_gestures;      /* UIGestureRecognizer */
    id _viewController;             /* o UIViewController dono (não retido): próximo na cadeia de resposta */
    CATransform3D _t3;              /* transform em volta do centro; identidade no init. O layer espelha. */
}
- (instancetype)initWithFrame:(CGRect)frame;
- (CGRect)frame;
- (void)setFrame:(CGRect)f;
- (CGRect)bounds;
- (void)setBounds:(CGRect)b;
- (CGPoint)center;
- (void)setCenter:(CGPoint)c;
- (UIView *)superview;
- (NSArray *)subviews;
- (UIWindow *)window;
- (void)addSubview:(UIView *)v;
- (void)insertSubview:(UIView *)v atIndex:(NSInteger)i;
- (void)removeFromSuperview;
- (void)bringSubviewToFront:(UIView *)v;
- (void)sendSubviewToBack:(UIView *)v;
- (UIColor *)backgroundColor;
- (void)setBackgroundColor:(UIColor *)c;
- (BOOL)isHidden;
- (void)setHidden:(BOOL)h;
- (CGFloat)alpha;
- (void)setAlpha:(CGFloat)a;
- (void)setNeedsDisplay;
- (void)setNeedsLayout;
- (void)layoutIfNeeded;
- (void)layoutSubviews;
- (void)drawRect:(CGRect)r;
- (CGSize)sizeThatFits:(CGSize)s;
- (void)sizeToFit;
- (CGSize)intrinsicContentSize;
- (void)_mosSolveLayout;
- (NSInteger)tag;
- (void)setTag:(NSInteger)t;
- (UIView *)viewWithTag:(NSInteger)t;
- (CGPoint)convertPoint:(CGPoint)p toView:(UIView *)v;
- (CGPoint)convertPoint:(CGPoint)p fromView:(UIView *)v;
- (CGRect)convertRect:(CGRect)r toView:(UIView *)v;
- (CGRect)convertRect:(CGRect)r fromView:(UIView *)v;
- (UIColor *)tintColor;
- (id)layer;
- (CGAffineTransform)transform;
- (void)setTransform:(CGAffineTransform)t;
- (CATransform3D)transform3D;
- (void)setTransform3D:(CATransform3D)t;
- (UIImage *)_mosSnapshotImage;
@end
@class UIGestureRecognizer;
@interface UIView (MOSGestures)
- (void)addGestureRecognizer:(UIGestureRecognizer *)g;
- (void)removeGestureRecognizer:(UIGestureRecognizer *)g;
@end
@interface UIView (MOSAnimation)
+ (BOOL)areAnimationsEnabled;
+ (void)animateWithDuration:(NSTimeInterval)d delay:(NSTimeInterval)dl options:(NSUInteger)o animations:(void (^)(void))a completion:(void (^)(BOOL))c;
@end

@interface UIWindow : UIView {
@public
    NSWindow *_nsWindow;
    UIViewController *_rootViewController;
    UIWindowScene *_windowScene;
    BOOL _key;
    UIResponder *_firstResponder;   /* não retido */
}
- (instancetype)initWithWindowScene:(UIWindowScene *)scene;
- (void)makeKeyAndVisible;
- (BOOL)isKeyWindow;
- (UIViewController *)rootViewController;
- (void)setRootViewController:(UIViewController *)vc;
@end

@interface UIControl : UIView {
@public
    NSMutableArray *_handlers;      /* _UIControlHandler */
    BOOL _disabled, _selected, _highlighted;
}
- (void)addTarget:(id)t action:(SEL)a forControlEvents:(NSUInteger)e;
- (void)sendActionsForControlEvents:(NSUInteger)e;
- (void)setHighlighted:(BOOL)h;
@end

@interface UILabel : UIView {
@public
    NSString *_text;
    UIFont *_font;
    UIColor *_textColor;
    NSInteger _alignment, _lines;
}
@end

@interface UIViewController : UIResponder {
@public
    UIView *_view;
    NSString *_title;
    UIViewController *_parent;
    NSMutableArray *_children;
}
- (UIView *)view;
- (void)setView:(UIView *)v;
- (BOOL)isViewLoaded;
- (void)loadView;
- (void)viewDidLoad;
- (void)viewWillAppear:(BOOL)a;
- (void)viewDidAppear:(BOOL)a;
@end

@interface UIApplication : UIResponder {
@public
    id _delegate;
    NSMutableSet *_scenes;
}
+ (UIApplication *)sharedApplication;
- (id)delegate;
- (void)setDelegate:(id)d;
@end

@interface UISceneSession : NSObject {
@public
    NSString *_role;
    id _configuration;
    UIScene *_scene;
}
@end

@interface UISceneConfiguration : NSObject {
@public
    NSString *_name, *_role;
    Class _delegateClass, _sceneClass;
}
- (instancetype)initWithName:(NSString *)n sessionRole:(NSString *)r;
@end

@interface UIScene : UIResponder {
@public
    UISceneSession *_session;
    id _delegate;
    NSString *_title;
}
@end

@interface UIWindowScene : UIScene {
@public
    NSMutableArray *_windows;
}
@end

/* ---- menus, ações, comandos, itens de barra, botão (UIKitMenus.m) */
@interface UIMenuElement : NSObject <NSCopying> {
@public
    NSString *_title, *_subtitle;
    UIImage *_image;
}
@end
@interface UIAction : UIMenuElement {
@public
    NSString *_identifier, *_discoverabilityTitle;
    NSUInteger _attributes;
    NSInteger _state;
    void (^_handler)(UIAction *);
    id _sender;
}
- (void)_mosPerform;
@end
@interface UIMenu : UIMenuElement {
@public
    NSString *_identifier;
    NSUInteger _options;
    NSArray *_children;
}
@end
@interface UICommandAlternate : NSObject
@end
@interface UICommand : UIMenuElement {
@public
    SEL _action;
    id _propertyList;
    NSArray *_alternates;
    NSString *_discoverabilityTitle;
    NSUInteger _attributes;
    NSInteger _state;
}
@end
@interface UIKeyCommand : UICommand {
@public
    NSString *_input;
    NSInteger _modifierFlags;
}
@end
@interface UIBarItem : NSObject {
@public
    NSString *_title;
    UIImage *_image;
    BOOL _enabled;
    NSInteger _tag;
}
@end
@interface UIBarButtonItem : UIBarItem {
@public
    UIAction *_primaryAction;
    UIMenu *_menu;
    NSInteger _systemItem;
    id _target;
    SEL _action;
}
@end
@interface UIButton : UIControl {
@public
    NSInteger _buttonType;
    NSMutableDictionary *_titles, *_titleColors;
    UILabel *_titleLabel;
    UIEdgeInsets _buttonInsets;
    BOOL _hasInsets;
}
- (UIColor *)titleColorForState:(NSUInteger)state;
- (UILabel *)titleLabel;
+ (instancetype)buttonWithType:(NSInteger)type;
@end

/* ---- eventos (UIKitEvents.m): toques vindos do mouse do AppKit, gestos */
@interface UITouch : NSObject {
@public
    UIView *_view;
    UIWindow *_window;
    CGPoint _loc, _prev;            /* coordenadas da janela */
    NSInteger _phase, _tapCount;
    NSTimeInterval _timestamp;
}
- (CGPoint)locationInView:(UIView *)v;
- (CGPoint)previousLocationInView:(UIView *)v;
@end
@interface UIEvent : NSObject {
@public
    NSSet *_touches;
    NSTimeInterval _timestamp;
}
- (NSSet *)allTouches;
@end
@interface UIGestureRecognizer : NSObject {
@public
    NSMutableArray *_targets;       /* pares alvo/seletor em _UIGestureTarget */
    UIView *_view;                  /* não retido */
    NSInteger _state;
    BOOL _disabled;
    id _delegate;
    CGPoint _start, _cur;           /* coordenadas da janela */
    NSTimeInterval _t0;
}
- (instancetype)initWithTarget:(id)target action:(SEL)action;
- (void)_mosBegan:(UITouch *)t;
- (void)_mosMoved:(UITouch *)t;
- (void)_mosEnded:(UITouch *)t;
- (void)_mosFire;
@end
@interface UITapGestureRecognizer : UIGestureRecognizer {
@public
    NSUInteger _taps;
}
@end
@interface UIPanGestureRecognizer : UIGestureRecognizer
@end
@interface UILongPressGestureRecognizer : UIGestureRecognizer {
@public
    NSTimeInterval _minDuration;
}
@end

/* NSView hospedeira de uma UIWindow: desenha a árvore (UIKitCore.m) e traduz mouse/teclado em toques (UIKitEvents.m) */
@interface _UIHostingView : NSView {
@public
    UIWindow *_uiWindow;
    UITouch *_touch;                /* o toque em curso (botão do mouse apertado) */
    NSArray *_touchGestures;        /* os gestos que estão acompanhando o toque */
    UIView *_hoverView;             /* view sob o ponteiro (sem botão) */
    BOOL _mosCtxMenu;               /* o clique secundário abriu um menu de contexto: o rightMouseUp não vira toque */
}
@end

/* ---- controles com comportamento (UIKitControls.m) */
@interface UITextField : UIControl {
@public
    NSString *_text, *_placeholder;
    UIFont *_tfFont;
    UIColor *_tfColor;
    NSInteger _tfAlignment, _borderStyle;
    id _tfDelegate;                 /* não retido */
    BOOL _editing, _secure;
}
@end
@interface UISwitch : UIControl {
@public
    BOOL _on;
    UIColor *_onTint;
}
@end

/* ---- rolagem, tabelas, coleções, navegação, layout (UIKitViews.m) */
@interface UIScrollView : UIView {
@public
    CGSize _contentSize;
    UIEdgeInsets _contentInset, _verticalScrollIndicatorInsets;
    id _scrollDelegate;             /* não retido */
    BOOL _scrollDisabled;
    CGPoint _dragLast;
}
- (CGPoint)contentOffset;
- (void)setContentOffset:(CGPoint)p;
- (void)setContentOffset:(CGPoint)p animated:(BOOL)a;
- (void)_mosScrollBy:(CGFloat)dy dx:(CGFloat)dx;
@end
@interface UIScrollView (MOSAnimOffset)
- (CGPoint)_mosPresentationContentOffset;
@end
@interface UITableViewCell : UIView {
@public
    UIView *_contentView;
    UILabel *_textLabel, *_detailLabel;
    NSString *_reuseId;
    NSInteger _style, _row, _section;
    BOOL _cellSelected;
}
- (UILabel *)textLabel;
@end
@interface UITableView : UIScrollView {
@public
    id _dataSource, _tvDelegate;    /* não retidos */
    CGFloat _rowHeight, _headerHeight;
    NSInteger _tableStyle;
    NSMutableDictionary *_registered;   /* identificador -> classe */
    NSMutableDictionary *_cells;        /* "seção:linha" -> célula visível */
    NSMutableArray *_rowY;              /* [seção][linha] -> NSNumber y */
    NSInteger _selSection, _selRow;
    CGPoint _touchStart;
}
- (instancetype)initWithFrame:(CGRect)frame style:(NSInteger)style;
- (NSInteger)style;
- (void)setDelegate:(id)d;
- (void)reloadData;
@end
@interface UITableViewController : UIViewController {
    NSInteger _tableStyle;
}
- (instancetype)initWithStyle:(NSInteger)style;
@property(nonatomic, retain) UITableView *tableView;
@end
@interface UICollectionReusableView : UIView {
@public
    NSString *_reuseId;
}
@end
@interface UICollectionViewCell : UICollectionReusableView {
@public
    UIView *_contentView;
    UILabel *_mosLabel;
    BOOL _cellSelected;
}
@end
@interface UICollectionViewListCell : UICollectionViewCell
@end
@interface UICollectionViewLayout : NSObject {
@public
    id _collectionView;             /* não retido */
}
@end
@interface UICollectionViewFlowLayout : UICollectionViewLayout {
@public
    CGSize _itemSize;
    CGFloat _lineSpacing, _itemSpacing;
    NSInteger _direction;
    UIEdgeInsets _sectionInset;
}
@end
@interface UICollectionViewCompositionalLayout : UICollectionViewLayout
@end
@interface UICollectionView : UIScrollView {
@public
    id _dataSource, _cvDelegate;    /* não retidos */
    UICollectionViewLayout *_layout;
    NSMutableDictionary *_registered;
    NSMutableDictionary *_cells;
    NSMutableArray *_frames;            /* [seção][item] -> NSValue-like: guardado como 4 NSNumber */
    CGPoint _touchStart;
}
- (void)reloadData;
@end
@interface UINavigationItem : NSObject {
@public
    NSString *_title;
    id _rightItems, _leftItems, _titleView;
}
@end
@interface UINavigationBar : UIView {
@public
    id _navController;              /* não retido */
}
@end
@interface UINavigationController : UIViewController {
@public
    NSMutableArray *_vcs;
    UINavigationBar *_bar;
    Class _barClass, _toolbarClass;
    UIView *_toolbar;
    BOOL _barHidden;
}
- (void)pushViewController:(UIViewController *)vc animated:(BOOL)a;
- (UIViewController *)popViewControllerAnimated:(BOOL)a;
@end
@interface UILayoutGuide : NSObject {
@public
    UIView *_owningView;            /* não retido */
}
@end

NSString *mos_visible_text(NSString *text);
NSDictionary *mos_text_attributes(UIFont *font, UIColor *color);
@interface NSAttributedString (MOSAttributes)
- (NSDictionary *)attributesAtIndex:(NSUInteger)i effectiveRange:(NSRange *)range;
@end
