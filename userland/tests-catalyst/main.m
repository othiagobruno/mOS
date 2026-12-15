/* mOS — amostra Catalyst mínima para o UIKit.framework do mOS (userland/frameworks/UIKit): app com delegate de cena,
 * como um app UIKit moderno. UIApplicationMain -> application:didFinishLaunching -> configuração da cena ->
 * scene:willConnectToSession: -> UIWindow + UIViewController com uma faixa colorida e um UILabel.
 *   ver tools/test-catalyst.ps1 (compila contra o UIKit do Catalyst, roda no harness e grava a tela em BMP)
 * Imprime "catalyst: N/N ok" quando a cena fica ativa; o laço do NSApplication segue até o watchdog do harness. */
#import "../frameworks/UIKit/UIKitMOS.h"
#include <stdio.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <math.h>
#include <stdlib.h>

int UIApplicationMain(int argc, char *argv[], NSString *principal, NSString *delegate);
extern NSString *const UIWindowSceneSessionRoleApplication;

/* seletores de UITabBarController/UISplitViewController (declarados só no UIKitContainers.m): com ARC, o clang recusa
 * mensagem a id com seletor que nenhum @interface visível declara */
@interface NSObject (MOSTesteContainers)
- (void)setViewControllers:(NSArray *)vcs animated:(BOOL)a;
- (void)setViewControllers:(NSArray *)vcs;
- (void)viewDidLayoutSubviews;
- (NSInteger)selectedIndex;
- (void)setSelectedIndex:(NSInteger)i;
- (id)selectedViewController;
- (BOOL)isCollapsed;
- (void)setModalPresentationStyle:(NSInteger)s;
- (id)popoverPresentationController;
- (void)setSourceView:(id)v;
- (void)setSourceRect:(CGRect)r;
- (void)setPermittedArrowDirections:(NSUInteger)d;
- (NSUInteger)arrowDirection;
- (void)setPreferredContentSize:(CGSize)s;
- (CGSize)preferredContentSize;
@end
/* delegate do UITextView: conta as chamadas e recusa o "x" */
static int tvComecou, tvMudou, tvTerminou;
@interface TVDelegado : NSObject
@end
@implementation TVDelegado
- (void)textViewDidBeginEditing:(id)t { (void)t; tvComecou++; }
- (void)textViewDidChange:(id)t { (void)t; tvMudou++; }
- (void)textViewDidEndEditing:(id)t { (void)t; tvTerminou++; }
- (BOOL)textView:(id)t shouldChangeTextInRange:(NSRange)r replacementText:(NSString *)s { (void)t; (void)r; return ![s isEqualToString:@"x"]; }
@end
@interface NSObject (MOSTesteTextView)
- (NSString *)text;
- (void)setText:(NSString *)t;
- (NSRange)selectedRange;
- (void)setSelectedRange:(NSRange)r;
- (CGSize)contentSize;
- (CGPoint)contentOffset;
- (BOOL)isFirstResponder;
- (BOOL)resignFirstResponder;
@end
/* delegate do UIDocumentPickerViewController */
static int docCancelou;
static NSArray *docURLs;
@interface DocDelegado : NSObject
@end
@implementation DocDelegado
- (void)documentPicker:(id)p didPickDocumentsAtURLs:(NSArray *)u { (void)p; docURLs = u; }
- (void)documentPickerWasCancelled:(id)p { (void)p; docCancelou++; }
@end
@interface NSObject (MOSTesteDocPicker)
- (instancetype)initWithDocumentTypes:(NSArray *)t inMode:(NSInteger)m;
- (instancetype)initForExportingURLs:(NSArray *)u asCopy:(BOOL)c;
- (void)setAllowsMultipleSelection:(BOOL)m;
- (BOOL)allowsMultipleSelection;
- (id)_mosPreparePanel;
- (void)_mosFinish:(NSInteger)r urls:(NSArray *)u;
- (BOOL)canChooseFiles;
- (BOOL)canChooseDirectories;
- (NSArray *)allowedFileTypes;
+ (id)fileURLWithPath:(NSString *)p;
+ (id)fileURLWithPath:(NSString *)p isDirectory:(BOOL)d;
- (NSString *)path;
+ (id)defaultManager;
- (BOOL)fileExistsAtPath:(NSString *)p;
- (BOOL)removeItemAtPath:(NSString *)p error:(id *)e;
- (BOOL)createDirectoryAtPath:(NSString *)p withIntermediateDirectories:(BOOL)i attributes:(id)a error:(id *)e;
- (BOOL)writeToFile:(NSString *)p atomically:(BOOL)a encoding:(NSUInteger)e error:(id *)err;
@end
extern NSString *NSTemporaryDirectory(void);
static void nada_present(id self, SEL _c, id host) { (void)self; (void)_c; (void)host; }
/* menu de contexto: o delegate monta um menu com ação, submenu, item em linha e um comando pela cadeia de resposta */
@interface NSObject (MOSTesteMenus)
+ (id)actionWithTitle:(NSString *)t image:(id)i identifier:(NSString *)ident handler:(void (^)(UIAction *))h;
+ (id)menuWithTitle:(NSString *)t children:(NSArray *)c;
+ (id)menuWithTitle:(NSString *)t image:(id)i identifier:(NSString *)ident options:(NSUInteger)o children:(NSArray *)c;
+ (id)commandWithTitle:(NSString *)t image:(id)i action:(SEL)a propertyList:(id)p;
- (void)setAttributes:(NSUInteger)a;
@end
static int ctxAcao, ctxComando, ctxMostrou, ctxTerminou;
static CGPoint ctxPonto;
@interface CtxDelegado : NSObject
@end
@implementation CtxDelegado
- (id)contextMenuInteraction:(id)i configurationForMenuAtLocation:(CGPoint)p {
    (void)i; ctxPonto = p;
    Class Cfg = NSClassFromString(@"UIContextMenuConfiguration");
    return ((id (*)(id, SEL, id, id, id))objc_msgSend)(Cfg, NSSelectorFromString(@"configurationWithIdentifier:previewProvider:actionProvider:"), nil, nil,
        ^id(NSArray *sugestoes) {
            (void)sugestoes;
            UIAction *copiar = [UIAction actionWithTitle:@"Copiar" image:nil identifier:nil handler:^(UIAction *a) { (void)a; ctxAcao++; }];
            UIAction *off = [UIAction actionWithTitle:@"Desligada" image:nil identifier:nil handler:^(UIAction *a) { (void)a; ctxAcao += 100; }];
            [off setAttributes:1];
            UIMenu *sub = [UIMenu menuWithTitle:@"Compartilhar" children:@[[UIAction actionWithTitle:@"Mail" image:nil identifier:nil handler:^(UIAction *a) { (void)a; }]]];
            UIMenu *linha = [UIMenu menuWithTitle:@"" image:nil identifier:nil options:1 children:@[[UICommand commandWithTitle:@"Apagar" image:nil action:@selector(mosApagar:) propertyList:nil]]];
            return [UIMenu menuWithTitle:@"" children:@[copiar, off, sub, linha]];
        });
}
- (void)contextMenuInteraction:(id)i willDisplayMenuForConfiguration:(id)c animator:(id)a { (void)i; (void)c; (void)a; ctxMostrou++; }
- (void)contextMenuInteraction:(id)i willEndForConfiguration:(id)c animator:(id)a { (void)i; (void)c; (void)a; ctxTerminou++; }
@end
@interface CtxView : UIView
@end
@implementation CtxView
- (void)mosApagar:(id)s { (void)s; ctxComando++; }
@end
@interface NSObject (MOSTesteCtx)
- (instancetype)initWithDelegate:(id)d;
- (void)addInteraction:(id)i;
- (NSArray *)interactions;
- (id)_mosContextNSMenuAt:(CGPoint)p;
- (NSArray *)itemArray;
- (id)itemAtIndex:(NSInteger)i;
- (NSString *)title;
- (id)submenu;
- (BOOL)isSeparatorItem;
- (BOOL)isEnabled;
- (id)target;
- (SEL)action;
@end
/* delegate do popover: conta o fim e pode recusar o toque de fora */
static int popFechou, popPreparou;
static BOOL popRecusa;
@interface PopDelegado : NSObject
@end
@implementation PopDelegado
- (void)prepareForPopoverPresentation:(id)p { (void)p; popPreparou++; }
- (BOOL)presentationControllerShouldDismiss:(id)p { (void)p; return !popRecusa; }
- (void)presentationControllerDidDismiss:(id)p { (void)p; popFechou++; }
@end

static int ok, total;
#define CHECK(c, ...) do { total++; if (c) { ok++; printf("  ok   "); } else printf("  FALHA "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
static int launched, connected;
static int toques, cliques, gestos, mudou, hovers;
@interface HoverAlvo : NSObject
@end
@implementation HoverAlvo
- (void)mosHover:(id)g { (void)g; hovers++; }
@end

/* toques e teclado como o AppKit os entrega à NSView hospedeira (UIKitEvents.m) */
@interface _UIHostingView (MOSEvents)
- (void)_mosTouchDownAt:(CGPoint)p clickCount:(NSInteger)n;
- (void)_mosTouchUpAt:(CGPoint)p;
- (void)_mosTypeText:(NSString *)s;
- (void)_mosScrollAt:(CGPoint)p dy:(CGFloat)dy;
- (void)_mosPointerMovedTo:(CGPoint)p;
@end
static void clicar(UIWindow *w, CGPoint p) {
    _UIHostingView *h = (_UIHostingView *)w->_nsWindow.contentView;
    [h _mosTouchDownAt:p clickCount:1];
    [h _mosTouchUpAt:p];
}

/* Auto Layout por âncoras (as classes de restrição do AppKit do mOS) e o que o UIKitMOS.h não declara */
@interface NSIndexPath : NSObject
+ (instancetype)indexPathForRow:(NSInteger)r inSection:(NSInteger)s;
- (NSInteger)row;
@end
@interface NSObject (MOSAnchors)
- (instancetype)initWithStyle:(NSInteger)s reuseIdentifier:(NSString *)r;
- (instancetype)initWithRootViewController:(id)vc;
- (void)setTranslatesAutoresizingMaskIntoConstraints:(BOOL)t;
- (void)setDataSource:(id)d;
- (void)setDelegate:(id)d;
- (void)setTitle:(NSString *)t;
- (id)leadingAnchor; - (id)topAnchor; - (id)widthAnchor; - (id)heightAnchor;
- (id)constraintEqualToAnchor:(id)a constant:(CGFloat)k;
- (id)constraintEqualToAnchor:(id)a multiplier:(CGFloat)m;
- (id)constraintEqualToConstant:(CGFloat)k;
- (void)setActive:(BOOL)a;
- (void)_mosSolveLayout;
- (NSIndexPath *)indexPathForSelectedRow;
- (id)cellForRowAtIndexPath:(NSIndexPath *)ip;
- (id)topViewController;
- (id)navigationController;
- (id)hitTest:(CGPoint)p withEvent:(id)e;
- (id)trailingAnchor;
- (id)constraintLessThanOrEqualToConstant:(CGFloat)k;
- (void)setPriority:(float)p;
- (void)presentViewController:(id)vc animated:(BOOL)a completion:(void (^)(void))c;
- (void)dismissViewControllerAnimated:(BOOL)a completion:(void (^)(void))c;
- (id)presentedViewController;
- (id)presentingViewController;
+ (id)alertControllerWithTitle:(NSString *)t message:(NSString *)m preferredStyle:(NSInteger)s;
+ (id)actionWithTitle:(NSString *)t style:(NSInteger)s handler:(void (^)(id))h;
- (void)addAction:(id)a;
+ (void)animateWithDuration:(double)d animations:(void (^)(void))a completion:(void (^)(BOOL))c;
+ (void)animateWithDuration:(double)d delay:(double)dl options:(NSUInteger)o animations:(void (^)(void))a completion:(void (^)(BOOL))c;
+ (void)animateWithDuration:(double)d delay:(double)dl usingSpringWithDamping:(CGFloat)z initialSpringVelocity:(CGFloat)v options:(NSUInteger)o animations:(void (^)(void))a completion:(void (^)(BOOL))c;
+ (void)transitionWithView:(id)v duration:(double)d options:(NSUInteger)o animations:(void (^)(void))a completion:(void (^)(BOOL))c;
+ (void)_mosAdvanceAnimationClock:(double)s;
+ (NSUInteger)_mosRunningAnimationCount;
- (CGRect)_mosPresentationFrame;
- (CGFloat)_mosPresentationAlpha;
- (instancetype)initWithDuration:(double)d curve:(NSInteger)c animations:(void (^)(void))a;
- (void)addCompletion:(void (^)(NSInteger))c;
- (void)pauseAnimation;
- (void)startAnimation;
- (void)stopAnimation:(BOOL)w;
- (void)setFractionComplete:(CGFloat)f;
- (NSInteger)state;
@end
const char *object_getClassName(id o);
extern CGAffineTransform CGAffineTransformMakeRotation(CGFloat a);
extern CGAffineTransform CGAffineTransformMakeScale(CGFloat sx, CGFloat sy);
extern CGAffineTransform CGAffineTransformMakeTranslation(CGFloat tx, CGFloat ty);
extern CATransform3D CATransform3DMakeScale(CGFloat x, CGFloat y, CGFloat z);
extern CATransform3D CATransform3DMakeRotation(CGFloat a, CGFloat x, CGFloat y, CGFloat z);
extern void UIGraphicsBeginImageContextWithOptions(CGSize size, BOOL opaque, CGFloat scale);
extern void *UIGraphicsGetCurrentContext(void);
extern void UIGraphicsEndImageContext(void);
extern void *CGBitmapContextGetData(void *);
extern size_t CGBitmapContextGetBytesPerRow(void *);
@interface UIView (MOSRender)
- (void)_mosRender:(void *)c;
@end
@interface CALayer : NSObject
- (void)setTransform:(CATransform3D)t;
- (CATransform3D)transform;
@end
static int px_at(UIView *v, int x, int y, unsigned char o[4]) {
    o[0] = o[1] = o[2] = o[3] = 0;
    CGSize s = v.frame.size;
    if (s.width < 1 || s.height < 1 || x < 0 || y < 0 || x >= (int)s.width || y >= (int)s.height) return 0;
    UIGraphicsBeginImageContextWithOptions(s, NO, 1);
    void *c = UIGraphicsGetCurrentContext();
    if (c) [v _mosRender:c];
    unsigned char *d = c ? (unsigned char *)CGBitmapContextGetData(c) : 0;
    size_t bpr = c ? CGBitmapContextGetBytesPerRow(c) : 0;
    int okp = d && bpr;
    if (okp) { unsigned char *p = d + (size_t)y * bpr + (size_t)x * 4; o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = p[3]; }
    UIGraphicsEndImageContext();
    return okp;
}
static int linhasPedidas, selecionou;
@interface Fonte : NSObject
@end
@implementation Fonte
- (NSInteger)numberOfSectionsInTableView:(UITableView *)t { return 1; }
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return 30; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)ip {
    linhasPedidas++;
    UITableViewCell *c = (UITableViewCell *)[[UITableViewCell alloc] initWithStyle:0 reuseIdentifier:@"c"];
    [c.textLabel performSelector:@selector(setText:) withObject:[NSString stringWithFormat:@"Linha %d", (int)[ip row]]];
    return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)ip { selecionou = (int)[ip row] + 1; }
@end
static Fonte *fonte;

@interface Alvo : NSObject
@end
@implementation Alvo
- (void)botao:(id)s { cliques++; }
- (void)toque:(id)g { gestos++; }
- (void)mudanca:(id)s { mudou++; }
@end
static Alvo *alvo;

@interface Tela : UIViewController
@end
@implementation Tela
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor systemBackgroundColor];
    UIView *faixa = [[UIView alloc] initWithFrame:CGRectMake(20, 20, 300, 60)];
    faixa.backgroundColor = [UIColor systemGreenColor];
    faixa.tag = 7;
    [self.view addSubview:faixa];
    UILabel *l = [[UILabel alloc] initWithFrame:CGRectMake(20, 100, 400, 30)];
    [l performSelector:@selector(setText:) withObject:@"Olá do UIKit do mOS"];
    [self.view addSubview:l];
    alvo = [Alvo new];
    UIButton *b = [UIButton buttonWithType:1];
    b.frame = CGRectMake(20, 150, 120, 30);
    b.tag = 8;
    [b performSelector:@selector(setTitle:forState:) withObject:@"Enviar" withObject:nil];
    [b addTarget:alvo action:@selector(botao:) forControlEvents:1 << 6];
    [self.view addSubview:b];
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:alvo action:@selector(toque:)];
    [faixa performSelector:@selector(addGestureRecognizer:) withObject:tap];
    UITextField *tf = [[UITextField alloc] initWithFrame:CGRectMake(20, 200, 200, 26)];
    tf.tag = 9;
    [tf performSelector:@selector(setPlaceholder:) withObject:@"Mensagem"];
    [tf addTarget:alvo action:@selector(mudanca:) forControlEvents:1 << 17];
    [self.view addSubview:tf];
    UISwitch *sw = [[UISwitch alloc] initWithFrame:CGRectMake(20, 240, 0, 0)];
    sw.tag = 10;
    [self.view addSubview:sw];
    UIView *vazio = [[UIView alloc] initWithFrame:CGRectMake(400, 300, 50, 50)];
    vazio.tag = 11;
    vazio.alpha = 0.5;
    vazio.backgroundColor = [UIColor systemBlueColor];
    [self.view addSubview:vazio];
}
- (void)touchesBegan:(NSSet *)t withEvent:(UIEvent *)e { toques++; }
@end

@interface Cena : UIResponder
@property (strong) UIWindow *window;
@end
@implementation Cena
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)s options:(id)o {
    connected = 1;
    UIWindow *w = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    w.rootViewController = [[Tela alloc] init];
    self.window = w;
    [w makeKeyAndVisible];
}
- (void)sceneDidBecomeActive:(UIScene *)scene {
    UIWindow *w = self.window;
    UIApplication *app = [UIApplication sharedApplication];
    CHECK(launched, "application:didFinishLaunchingWithOptions:");
    CHECK(connected, "scene:willConnectToSession:options:");
    CHECK([app.delegate isKindOfClass:NSClassFromString(@"App")], "UIApplication.delegate");
    CHECK([[app performSelector:@selector(connectedScenes)] count] == 1, "uma cena conectada");
    CHECK(w && [w isKeyWindow] && w->_nsWindow != nil, "UIWindow visível sobre uma NSWindow");
    UIView *root = w.rootViewController.view;
    CHECK(root.superview == w && root.window == w, "a view do rootViewController está na janela");
    UIView *faixa = [root viewWithTag:7];
    CHECK(faixa && faixa.backgroundColor && faixa.frame.size.width == 300, "subview com cor de fundo");
    CGPoint p = [faixa convertPoint:CGPointMake(0, 0) toView:nil];
    CHECK(p.x == 20 && p.y == 20, "convertPoint:toView:nil (%g, %g)", p.x, p.y);
    CHECK([UIDevice currentDevice] && [[UIScreen mainScreen] bounds].size.width > 0, "UIDevice e UIScreen");
    /* entrada: cliques no botão e na faixa, cadeia de resposta, teclado no campo de texto, interruptor */
    UIButton *b = (UIButton *)[root viewWithTag:8];
    clicar(w, CGPointMake(60, 160));
    CHECK(cliques == 1 && !b->_highlighted, "clique no UIButton dispara TouchUpInside (alvo/ação)");
    clicar(w, CGPointMake(100, 40));
    CHECK(gestos == 1, "UITapGestureRecognizer na faixa");
    clicar(w, CGPointMake(420, 320));
    CHECK(toques >= 1, "touchesBegan sobe da view até o view controller (%d)", toques);
    UITextField *tf = (UITextField *)[root viewWithTag:9];
    clicar(w, CGPointMake(60, 210));
    CHECK(tf->_editing && w->_firstResponder == tf, "toque no UITextField o torna primeiro respondedor");
    _UIHostingView *h = (_UIHostingView *)w->_nsWindow.contentView;
    [h _mosTypeText:@"o"]; [h _mosTypeText:@"i"]; [h _mosTypeText:@"x"]; [h _mosTypeText:@"\x7f"];
    CHECK([tf->_text isEqualToString:@"oi"] && mudou == 4, "teclado no UITextField (texto '%s', %d mudanças)", [tf->_text UTF8String], mudou);
    UISwitch *sw = (UISwitch *)[root viewWithTag:10];
    clicar(w, CGPointMake(30, 250));
    CHECK(sw->_on, "clique alterna o UISwitch");
    /* Auto Layout: filho preso ao contêiner, altura = 2 x largura */
    UIView *caixa = [[UIView alloc] initWithFrame:CGRectMake(500, 20, 200, 200)];
    UIView *filho = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 0, 0)];
    [filho setTranslatesAutoresizingMaskIntoConstraints:NO];
    [caixa addSubview:filho];
    [root addSubview:caixa];
    [[[filho leadingAnchor] constraintEqualToAnchor:[caixa leadingAnchor] constant:10] setActive:YES];
    [[[filho topAnchor] constraintEqualToAnchor:[caixa topAnchor] constant:20] setActive:YES];
    [[[filho widthAnchor] constraintEqualToConstant:50] setActive:YES];
    [[[filho heightAnchor] constraintEqualToAnchor:[filho widthAnchor] multiplier:2] setActive:YES];
    [w _mosSolveLayout];
    CGRect ff = filho.frame;
    CHECK(ff.origin.x == 10 && ff.origin.y == 20 && ff.size.width == 50 && ff.size.height == 100,
          "Auto Layout por âncoras (%g, %g, %g, %g)", ff.origin.x, ff.origin.y, ff.size.width, ff.size.height);
    /* UITableView: só as células visíveis, rolagem pela roda, toque seleciona */
    fonte = [Fonte new];
    UITableView *tv = [[UITableView alloc] initWithFrame:CGRectMake(500, 240, 200, 220)];
    [root addSubview:tv];
    [tv setDataSource:fonte];
    [tv setDelegate:fonte];
    [tv layoutSubviews];
    CHECK(tv->_contentSize.height == 30 * 44 && linhasPedidas > 0 && linhasPedidas < 30,
          "UITableView pede só as células visíveis (%d de 30, conteúdo %g)", linhasPedidas, tv->_contentSize.height);
    [h _mosScrollAt:CGPointMake(550, 300) dy:440];
    CHECK([tv contentOffset].y == 440 && [tv cellForRowAtIndexPath:[NSIndexPath indexPathForRow:10 inSection:0]] != nil,
          "roda do mouse rola a tabela (offset %g)", [tv contentOffset].y);
    [h _mosScrollAt:CGPointMake(550, 300) dy:100000];
    CHECK([tv contentOffset].y == 30 * 44 - 220, "rolagem limitada ao conteúdo (%g)", [tv contentOffset].y);
    [tv setContentOffset:CGPointMake(0, 0)];
    clicar(w, CGPointMake(550, 240 + 44 * 2 + 10));
    CHECK(selecionou == 3 && [[tv indexPathForSelectedRow] row] == 2, "toque seleciona a linha (didSelectRow %d)", selecionou - 1);
    /* UINavigationController: push/pop e a barra com o botão voltar */
    UIViewController *v1 = [[UIViewController alloc] init], *v2 = [[UIViewController alloc] init];
    [v1 setTitle:@"Conversas"]; [v2 setTitle:@"Detalhe"];
    UINavigationController *nav = (UINavigationController *)[[UINavigationController alloc] initWithRootViewController:v1];
    UIView *nv = nav.view;
    nv.frame = CGRectMake(20, 300, 400, 200);
    [root addSubview:nv];
    [nav pushViewController:v2 animated:NO];
    CHECK([nav topViewController] == v2 && v2.view.superview == nv && v1.view.superview == nil && [v2 navigationController] == nav,
          "pushViewController troca a view do topo");
    CHECK(v2.view.frame.origin.y > 0 && nav->_bar.superview == nv, "conteúdo abaixo da UINavigationBar (y %g)", v2.view.frame.origin.y);
    clicar(w, CGPointMake(40, 300 + 15));
    CHECK([nav topViewController] == v1 && v1.view.superview == nv, "botão voltar da barra faz pop");
    /* prioridades: largura 150 opcional contra <= 100 obrigatório; altura 80 (250) perde para 40 (999) */
    UIView *pv = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 0, 0)];
    [pv setTranslatesAutoresizingMaskIntoConstraints:NO];
    [caixa addSubview:pv];
    id cw = [[pv widthAnchor] constraintEqualToConstant:150]; [cw setPriority:250]; [cw setActive:YES];
    [[[pv widthAnchor] constraintLessThanOrEqualToConstant:100] setActive:YES];
    id ch1 = [[pv heightAnchor] constraintEqualToConstant:80]; [ch1 setPriority:250]; [ch1 setActive:YES];
    id ch2 = [[pv heightAnchor] constraintEqualToConstant:40]; [ch2 setPriority:999]; [ch2 setActive:YES];
    [[[pv leadingAnchor] constraintEqualToAnchor:[caixa leadingAnchor] constant:0] setActive:YES];
    [[[pv topAnchor] constraintEqualToAnchor:[caixa topAnchor] constant:150] setActive:YES];
    [w _mosSolveLayout];
    CHECK(pv.frame.size.width == 100 && pv.frame.size.height == 40, "prioridades no Auto Layout (%g x %g)", pv.frame.size.width, pv.frame.size.height);
    /* modal: folha centralizada sobre a janela; dismiss tira e chama o completion */
    UIViewController *tela = w.rootViewController;
    UIViewController *folha = [[UIViewController alloc] init];
    __block int prontos = 0;
    [tela presentViewController:folha animated:YES completion:^{ prontos++; }];
    CGRect fr = folha.view.frame;
    CHECK([tela presentedViewController] == folha && [folha presentingViewController] == tela && (id)[(id)folha.view window] == (id)w
          && fr.size.width == 540 && fr.origin.x == (900 - 540) / 2 && prontos == 1,
          "presentViewController: folha na janela (%g, %g, %g, %g)", fr.origin.x, fr.origin.y, fr.size.width, fr.size.height);
    [folha dismissViewControllerAnimated:YES completion:^{ prontos++; }];
    CHECK(folha.view.superview == nil && [tela presentedViewController] == nil && prontos == 2, "dismissViewController fecha a folha");
    /* alerta: dois botões; o toque em "Apagar" chama o handler e fecha */
    __block int apagou = 0;
    id alerta = [NSClassFromString(@"UIAlertController") alertControllerWithTitle:@"Apagar conversa?" message:@"Não dá para desfazer." preferredStyle:1];
    Class acao = NSClassFromString(@"UIAlertAction");
    [alerta addAction:[acao actionWithTitle:@"Cancelar" style:1 handler:nil]];
    [alerta addAction:[acao actionWithTitle:@"Apagar" style:2 handler:^(id a) { apagou++; }]];
    [tela presentViewController:alerta animated:YES completion:nil];
    UIView *bApagar = (UIView *)[(UIView *)[alerta view] viewWithTag:9001];
    CGPoint pa = [bApagar convertPoint:CGPointMake(10, 10) toView:nil];
    clicar(w, pa);
    CHECK(bApagar && apagou == 1 && [tela presentedViewController] == nil, "UIAlertController: toque na ação chama o handler e fecha");
    /* popover: ao lado da âncora, sem escurecer, fecha com toque fora (o delegate pode recusar) */
    UIViewController *semPop = [[UIViewController alloc] init];
    CHECK([semPop popoverPresentationController] == nil, "popoverPresentationController é nil fora do estilo popover");
    UIView *ancora = [[UIView alloc] initWithFrame:CGRectMake(100, 100, 40, 20)];
    [root addSubview:ancora];
    UIViewController *pop = [[UIViewController alloc] init];
    [pop setModalPresentationStyle:7];
    [pop setPreferredContentSize:CGSizeMake(200, 150)];
    id pc = [pop popoverPresentationController];
    PopDelegado *pdel = [[PopDelegado alloc] init];
    [pc setDelegate:pdel];
    [pc setSourceView:ancora];
    [pc setSourceRect:ancora.bounds];
    CGPoint ancW = [ancora convertPoint:CGPointMake(0, 0) toView:nil];
    [tela presentViewController:pop animated:YES completion:nil];
    CGRect pf = pop.view.frame;
    CGPoint pfW = [pop.view convertPoint:CGPointMake(0, 0) toView:nil];
    CHECK(pc && [pop preferredContentSize].width == 200 && pf.size.width == 200 && pf.size.height == 150 && [pc arrowDirection] == 1
          && fabs(pfW.y - (ancW.y + 20 + 8)) < 0.5 && fabs(pfW.x + 100 - (ancW.x + 20)) < 0.5 && popPreparou == 1,
          "popover embaixo da âncora, centrado (%g, %g, %g x %g; âncora %g, %g; seta %lu)", pfW.x, pfW.y, pf.size.width, pf.size.height,
          ancW.x, ancW.y, (unsigned long)[pc arrowDirection]);
    clicar(w, CGPointMake(pfW.x + 20, pfW.y + 20));
    CHECK([tela presentedViewController] == pop && popFechou == 0, "toque dentro do popover não fecha");
    popRecusa = YES;
    clicar(w, CGPointMake(pfW.x + 400, pfW.y + 100));
    CHECK([tela presentedViewController] == pop && popFechou == 0, "delegate recusa o toque de fora");
    popRecusa = NO;
    clicar(w, CGPointMake(pfW.x + 400, pfW.y + 100));
    CHECK([tela presentedViewController] == nil && pop.view.superview == nil && popFechou == 1, "toque fora fecha o popover e avisa o delegate");
    /* sem espaço embaixo nem em cima com a seta só para a esquerda: popover à direita da âncora */
    UIViewController *pv2 = [[UIViewController alloc] init];
    [pv2 setModalPresentationStyle:7];
    [pv2 setPreferredContentSize:CGSizeMake(120, 80)];
    id pc2 = [pv2 popoverPresentationController];
    [pc2 setSourceView:ancora];
    [pc2 setPermittedArrowDirections:4];
    [tela presentViewController:pv2 animated:NO completion:nil];
    CGPoint p2W = [pv2.view convertPoint:CGPointMake(0, 0) toView:nil];
    CHECK([pc2 arrowDirection] == 4 && fabs(p2W.x - (ancW.x + 40 + 8)) < 0.5, "popover à direita com a seta para a esquerda (x %g)", p2W.x);
    [pv2 dismissViewControllerAnimated:NO completion:nil];
    [ancora removeFromSuperview];
    /* animações: o modelo vai direto ao final; a apresentação anda no relógio */
    UIView *bola = [[UIView alloc] initWithFrame:CGRectMake(600, 500, 50, 50)];
    bola.backgroundColor = [UIColor systemBlueColor];
    [root addSubview:bola];
    __block int fim = 0;
    [UIView animateWithDuration:1 animations:^{ bola.frame = CGRectMake(700, 500, 50, 50); bola.alpha = 0; } completion:^(BOOL f) { fim = f ? 1 : -1; }];
    CHECK(bola.frame.origin.x == 700 && [bola _mosPresentationFrame].origin.x == 600, "animate: modelo final, apresentação no início");
    [UIView _mosAdvanceAnimationClock:0.5];
    CGFloat meio = [bola _mosPresentationFrame].origin.x;
    CHECK(fabs(meio - 650) < 1 && fabs([bola _mosPresentationAlpha] - 0.5) < 0.01 && fim == 0, "animate: meio da curva easeInOut (x %g)", meio);
    [UIView _mosAdvanceAnimationClock:0.6];
    CHECK(fim == 1 && [UIView _mosRunningAnimationCount] == 0 && [bola _mosPresentationFrame].origin.x == 700, "animate: completion no fim");
    [UIView animateWithDuration:0.5 delay:0 usingSpringWithDamping:0.5 initialSpringVelocity:0 options:0
                     animations:^{ bola.frame = CGRectMake(700, 600, 50, 50); } completion:nil];
    [UIView _mosAdvanceAnimationClock:0.125];
    CGFloat ym = [bola _mosPresentationFrame].origin.y;
    CHECK(ym > 600, "mola com dampingRatio 0,5 passa do alvo (y %g)", ym);
    [UIView _mosAdvanceAnimationClock:0.5];
    /* UIViewPropertyAnimator: fração manual, retomada, parada no meio */
    __block NSInteger posFim = -1;
    id an = [[NSClassFromString(@"UIViewPropertyAnimator") alloc] initWithDuration:1 curve:3 animations:^{ bola.alpha = 1; }];
    [an addCompletion:^(NSInteger p) { posFim = p; }];
    [an pauseAnimation];
    [an setFractionComplete:0.25];
    CGFloat a25 = [bola _mosPresentationAlpha];
    [an startAnimation];
    [UIView _mosAdvanceAnimationClock:0.8];
    CHECK(fabs(a25 - 0.25) < 0.01 && posFim == 0 && bola.alpha == 1, "UIViewPropertyAnimator: fração e conclusão (%g)", a25);
    id an2 = [[NSClassFromString(@"UIViewPropertyAnimator") alloc] initWithDuration:1 curve:3 animations:^{ bola.alpha = 0; }];
    [an2 startAnimation];
    [UIView _mosAdvanceAnimationClock:0.5];
    [an2 stopAnimation:YES];
    CHECK(fabs(bola.alpha - 0.5) < 0.05 && [an2 state] == 0 && [UIView _mosRunningAnimationCount] == 0,
          "stopAnimation deixa o modelo onde estava (alpha %g)", bola.alpha);
    /* transform: rotação e escala em volta do centro; o frame vira a caixa alinhada; a identidade continua exata */
    UIView *giro = [[UIView alloc] initWithFrame:CGRectMake(100, 100, 40, 20)];
    giro.transform = CGAffineTransformMakeRotation(3.141592653589793 / 2);
    CGRect gf = giro.frame;
    CHECK(fabs(giro.center.x - 120) < 0.01 && fabs(giro.center.y - 110) < 0.01 && giro.bounds.size.width == 40 && giro.bounds.size.height == 20,
          "rotação não mexe no centro nem nos bounds");
    CHECK(fabs(gf.origin.x - 110) < 0.01 && fabs(gf.origin.y - 90) < 0.01 && fabs(gf.size.width - 20) < 0.01 && fabs(gf.size.height - 40) < 0.01,
          "rotação de 90°: frame é a AABB (%g, %g, %g, %g)", gf.origin.x, gf.origin.y, gf.size.width, gf.size.height);
    giro.transform = CGAffineTransformMakeScale(2, 2);
    gf = giro.frame;
    CHECK(fabs(giro.center.x - 120) < 0.01 && fabs(gf.origin.x - 80) < 0.01 && fabs(gf.origin.y - 90) < 0.01 && fabs(gf.size.width - 80) < 0.01 && fabs(gf.size.height - 40) < 0.01,
          "escala 2: AABB 80x40 com o mesmo centro (%g, %g, %g, %g)", gf.origin.x, gf.origin.y, gf.size.width, gf.size.height);
    giro.transform = CGAffineTransformMakeTranslation(0, 0);
    CHECK(giro.frame.origin.x == 100 && giro.frame.size.width == 40, "transform identidade devolve o frame exato");
    /* translação entra na matriz e não no center; o hit-test acompanha o retângulo visual */
    UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 300)];
    UIView *caixaT = [[UIView alloc] initWithFrame:CGRectMake(100, 100, 40, 20)];
    [host addSubview:caixaT];
    caixaT.transform = CGAffineTransformMakeTranslation(50, 0);
    CGPoint qt = [caixaT convertPoint:CGPointMake(0, 0) toView:host];
    CHECK(fabs(caixaT.center.x - 120) < 0.01 && fabs(qt.x - 150) < 0.01 && fabs(qt.y - 100) < 0.01,
          "translação não muda o center; convertPoint aplica (%g, %g)", qt.x, qt.y);
    CHECK([host hitTest:CGPointMake(170, 110) withEvent:nil] == caixaT, "hitTest acerta o centro visual da translação");
    CHECK([host hitTest:CGPointMake(120, 110) withEvent:nil] == host, "hitTest erra o centro antigo depois da translação");
    /* CATransform3D no layer espelha a view */
    UIView *esc = [[UIView alloc] initWithFrame:CGRectMake(100, 100, 40, 20)];
    CATransform3D t3 = CATransform3DMakeScale(2, 3, 1);
    [(CALayer *)esc.layer setTransform:t3];
    CATransform3D volta = [(CALayer *)esc.layer transform];
    CATransform3D daView = esc.transform3D;
    gf = esc.frame;
    CHECK(fabs(gf.size.width - 80) < 0.01 && fabs(gf.size.height - 60) < 0.01 && fabs(esc.center.x - 120) < 0.01,
          "CATransform3D de escala: frame %g x %g", gf.size.width, gf.size.height);
    CHECK(fabs(volta.m11 - 2) < 0.01 && fabs(volta.m22 - 3) < 0.01 && fabs(daView.m11 - 2) < 0.01 && fabs(daView.m22 - 3) < 0.01,
          "layer.transform e transform3D da view batem (m11 %g m22 %g)", volta.m11, volta.m22);
    t3 = CATransform3DMakeRotation(3.141592653589793 / 2, 0, 0, 1);
    [esc setTransform3D:t3];
    volta = [(CALayer *)esc.layer transform];
    CHECK(fabs(volta.m11) < 0.01 && fabs(volta.m12 - 1) < 0.01 && fabs(volta.m21 + 1) < 0.01 && fabs(volta.m22) < 0.01,
          "rotação Z no layer (m11 %g m12 %g m21 %g m22 %g)", volta.m11, volta.m12, volta.m21, volta.m22);
    /* bitmap: a translação desloca o preenchimento; o alfa do ancestral entra no pixel */
    UIView *palco = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 40)];
    UIView *miolo = [[UIView alloc] initWithFrame:CGRectMake(10, 10, 20, 20)];
    miolo.backgroundColor = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
    [palco addSubview:miolo];
    miolo.transform = CGAffineTransformMakeTranslation(30, 0);
    unsigned char px[4];
    int tem = px_at(palco, 15, 15, px);
    unsigned char px2[4];
    int tem2 = px_at(palco, 50, 20, px2);
    CHECK(tem && px[3] == 0 && tem2 && px2[0] > 200 && px2[3] > 200, "bitmap: translação tira o pixel antigo e pinta o visual (A %u, R %u)", px[3], px2[0]);
    UIView *pai = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 40, 40)];
    pai.alpha = 0.5;
    UIView *filhoA = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 40, 40)];
    filhoA.backgroundColor = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
    [pai addSubview:filhoA];
    unsigned char pxa[4];
    int tema = px_at(pai, 20, 20, pxa);
    /* o contexto do UIGraphics é premultiplicado (como no UIKit): vermelho a 50% sai R ~128, A ~128 */
    CHECK(tema && pxa[3] > 100 && pxa[3] < 160 && abs((int)pxa[0] - (int)pxa[3]) < 8 && pxa[2] < 20, "alfa do ancestral multiplica o preenchimento (R %u G %u B %u A %u)", pxa[0], pxa[1], pxa[2], pxa[3]);
    /* animação do transform: o modelo já é a escala final; a apresentação anda */
    UIView *cresce = [[UIView alloc] initWithFrame:CGRectMake(800, 20, 40, 20)];
    [root addSubview:cresce];
    [UIView animateWithDuration:1 delay:0 options:(3u << 16) animations:^{ cresce.transform = CGAffineTransformMakeScale(3, 1); } completion:nil];
    CHECK(fabs(cresce.frame.size.width - 120) < 0.01 && fabs([cresce _mosPresentationFrame].size.width - 40) < 1,
          "animate do transform: modelo na escala final, apresentação no início");
    [UIView _mosAdvanceAnimationClock:0.5];
    CHECK(fabs([cresce _mosPresentationFrame].size.width - 80) < 2, "animate do transform no meio (largura %g)", [cresce _mosPresentationFrame].size.width);
    [UIView _mosAdvanceAnimationClock:0.6];
    /* contentOffset animado: 0,25 s linear, com teto do conteúdo */
    UIScrollView *sc = [[UIScrollView alloc] initWithFrame:CGRectMake(20, 400, 100, 100)];
    sc->_contentSize = CGSizeMake(100, 500);
    [root addSubview:sc];
    [sc setContentOffset:CGPointMake(0, 200) animated:YES];
    CHECK(sc.contentOffset.y == 200 && [sc _mosPresentationContentOffset].y == 0, "contentOffset animado: modelo no fim, apresentação no início");
    [UIView _mosAdvanceAnimationClock:0.125];
    CGFloat oy = [sc _mosPresentationContentOffset].y;
    CHECK(fabs(oy - 100) < 8, "contentOffset animado no meio (%g)", oy);
    [UIView _mosAdvanceAnimationClock:0.2];
    CHECK(fabs([sc _mosPresentationContentOffset].y - 200) < 0.01 && [UIView _mosRunningAnimationCount] == 0, "contentOffset animado termina");
    [sc setContentOffset:CGPointMake(0, 10000) animated:YES];
    CHECK(sc.contentOffset.y == 400, "contentOffset animado respeita o teto do conteúdo (%g)", sc.contentOffset.y);
    [UIView _mosAdvanceAnimationClock:0.3];
    [UIView animateWithDuration:1 delay:0 options:(3u << 16) animations:^{ [sc setContentOffset:CGPointMake(0, 0)]; } completion:nil];
    [UIView _mosAdvanceAnimationClock:0.5];
    CHECK(fabs([sc _mosPresentationContentOffset].y - 200) < 8, "animateWithDuration do contentOffset no meio (%g)", [sc _mosPresentationContentOffset].y);
    [UIView _mosAdvanceAnimationClock:0.6];
    /* transitionWithView: o quadro 0 é o snapshot de antes, não o modelo que já está no fim */
    UIView *troca = [[UIView alloc] initWithFrame:CGRectMake(20, 520, 40, 40)];
    troca.backgroundColor = [UIColor colorWithRed:1 green:0 blue:0 alpha:1];
    [root addSubview:troca];
    __block int trocou = 0;
    [UIView transitionWithView:troca duration:1 options:(3u << 16) | (5u << 20) animations:^{
        troca.backgroundColor = [UIColor colorWithRed:0 green:0 blue:1 alpha:1];
    } completion:^(BOOL f) { trocou = f ? 1 : -1; }];
    unsigned char p0[4], p1[4];
    int t0 = px_at(troca, 20, 20, p0);
    [UIView _mosAdvanceAnimationClock:0.5];
    int t1 = px_at(troca, 20, 20, p1);
    CHECK(t0 && p0[0] > 200 && p0[2] < 40, "transitionWithView no início é o snapshot vermelho (R %u G %u B %u A %u)", p0[0], p0[1], p0[2], p0[3]);
    CHECK(t1 && p1[0] > 80 && p1[0] < 180 && p1[2] > 80 && p1[2] < 180, "transitionWithView no meio cruza as cores (R %u B %u)", p1[0], p1[2]);
    [UIView _mosAdvanceAnimationClock:0.6];
    CHECK(trocou == 1 && [UIView _mosRunningAnimationCount] == 0, "transitionWithView chama o completion");
    [w->_nsWindow.contentView setNeedsDisplay:YES];
    extern const NSInteger UIUserInterfaceIdiomMac;
    CHECK(UIUserInterfaceIdiomMac == 5 && [[UIDevice currentDevice] userInterfaceIdiom] == UIUserInterfaceIdiomMac,
          "UIUserInterfaceIdiomMac");
    UIViewController *abaA = [[UIViewController alloc] init];
    [abaA setTitle:@"Um"];
    UIViewController *abaB = [[UIViewController alloc] init];
    [abaB setTitle:@"Dois"];
    id tabs = [[NSClassFromString(@"UITabBarController") alloc] init];
    [tabs setViewControllers:@[abaA, abaB] animated:NO];
    [[tabs view] setFrame:CGRectMake(0, 0, 400, 300)];
    [tabs viewDidLayoutSubviews];
    CHECK([tabs selectedIndex] == 0 && [tabs selectedViewController] == abaA && abaA.view.superview != nil,
          "UITabBarController mostra a primeira aba");
    [tabs setSelectedIndex:1];
    CHECK([tabs selectedViewController] == abaB && abaB.view.superview != nil && abaA.view.superview == nil, "troca de aba");
    UIViewController *pri = [[UIViewController alloc] init];
    UIViewController *sec = [[UIViewController alloc] init];
    id split = [[NSClassFromString(@"UISplitViewController") alloc] init];
    [split setViewControllers:@[pri, sec]];
    [[split view] setFrame:CGRectMake(0, 0, 900, 500)];
    [split viewDidLayoutSubviews];
    CHECK(![split isCollapsed] && pri.view.frame.size.width > 0 && sec.view.frame.origin.x + 1 >= pri.view.frame.size.width,
          "UISplitViewController lado a lado");
    [[split view] setFrame:CGRectMake(0, 0, 400, 500)];
    [split viewDidLayoutSubviews];
    CHECK([split isCollapsed] && fabs(sec.view.frame.size.width - 400) < 1, "split estreito fica collapsed no detalhe");
    hovers = 0;
    /* o reconhecedor não retém o alvo (como no UIKit): com ARC, o alvo precisa de uma referência forte aqui */
    HoverAlvo *alvoHover = [[HoverAlvo alloc] init];
    id hg = [[NSClassFromString(@"UIHoverGestureRecognizer") alloc] initWithTarget:alvoHover action:@selector(mosHover:)];
    [faixa addGestureRecognizer:hg];
    CGPoint hp = [faixa convertPoint:CGPointMake(10, 10) toView:nil];
    [(_UIHostingView *)w->_nsWindow.contentView _mosPointerMovedTo:hp];
    CHECK(hovers >= 1, "ponteiro vira UIHoverGestureRecognizer (%d)", hovers);
    (void)alvoHover;
    /* UITextView: toque edita, teclado na seleção, Return abre linha, quebra por palavra e rolagem até o cursor */
    id texto = [[NSClassFromString(@"UITextView") alloc] initWithFrame:CGRectMake(560, 40, 200, 60)];
    TVDelegado *tvd = [[TVDelegado alloc] init];
    [texto setDelegate:tvd];
    [root addSubview:texto];
    CGPoint tvp = [texto convertPoint:CGPointMake(20, 20) toView:nil];
    clicar(w, tvp);
    CHECK([texto isFirstResponder] && w->_firstResponder == texto && tvComecou == 1, "toque no UITextView começa a edição");
    [h _mosTypeText:@"a"]; [h _mosTypeText:@"b"]; [h _mosTypeText:@"x"]; [h _mosTypeText:@"\r"]; [h _mosTypeText:@"c"]; [h _mosTypeText:@"\x7f"];
    CHECK([[texto text] isEqualToString:@"ab\n"] && tvMudou == 5 && [texto selectedRange].location == 3,
          "teclado no UITextView (Return abre linha, delegate recusa o x; %d mudanças, cursor %lu)", tvMudou, (unsigned long)[texto selectedRange].location);
    [texto setSelectedRange:NSMakeRange(1, 1)];
    [h _mosTypeText:@"Z"];
    CHECK([[texto text] isEqualToString:@"aZ\n"], "digitar troca a seleção");
    int antes = tvMudou;
    [texto setText:@"palavra palavra palavra palavra palavra palavra palavra palavra palavra palavra"];
    CGSize tcs = [texto contentSize];
    CHECK(tvMudou == antes && tcs.height > 60 && tcs.height < 200, "setText não chama o delegate; quebra por palavra (altura %g)", tcs.height);
    [texto setSelectedRange:NSMakeRange([[texto text] length], 0)];
    [h _mosTypeText:@"!"];
    CHECK([texto contentOffset].y > 0 && [texto contentOffset].y + 60 >= tcs.height - 1, "rola até o cursor no fim (offset %g)", [texto contentOffset].y);
    [texto resignFirstResponder];
    CHECK(![texto isFirstResponder] && tvTerminou == 1 && w->_firstResponder == nil, "resignFirstResponder termina a edição");
    [texto removeFromSuperview];
    /* UIDocumentPickerViewController: o painel de arquivos do Mac e a resposta ao delegate */
    Class DP = NSClassFromString(@"UIDocumentPickerViewController");
    id dp = [[DP alloc] initWithDocumentTypes:@[@"public.plain-text"] inMode:1];
    DocDelegado *dd = [[DocDelegado alloc] init];
    [dp setDelegate:dd];
    [dp setAllowsMultipleSelection:YES];
    id painel = [dp _mosPreparePanel];
    CHECK(painel && [painel canChooseFiles] && ![painel canChooseDirectories] && [painel allowsMultipleSelection]
          && [[painel allowedFileTypes] containsObject:@"public.plain-text"], "seletor de documentos monta o NSOpenPanel (tipos, múltipla)");
    Class Teste = objc_allocateClassPair(DP, "PickerSemPainel", 0);
    class_addMethod(Teste, @selector(_mosPresentFrom:), (IMP)nada_present, "v@:@");
    objc_registerClassPair(Teste);
    id dp2 = [[Teste alloc] initWithDocumentTypes:@[@"public.data"] inMode:1];
    [dp2 setDelegate:dd];
    [tela presentViewController:dp2 animated:YES completion:nil];
    CHECK([tela presentedViewController] == dp2 && [dp2 presentingViewController] == tela, "seletor de documentos entra na pilha de apresentação");
    id u1 = [NSClassFromString(@"NSURL") fileURLWithPath:@"/tmp/a.txt"];
    [dp2 _mosFinish:1 urls:@[u1]];
    CHECK(docURLs.count == 1 && [docURLs objectAtIndex:0] == u1 && [tela presentedViewController] == nil,
          "escolha entrega as URLs (modo Open, sem cópia) e sai da pilha");
    [dp _mosFinish:0 urls:nil];
    CHECK(docCancelou == 1, "cancelar chama documentPickerWasCancelled:");
    id fm = [NSClassFromString(@"NSFileManager") defaultManager];
    NSString *tmp = NSTemporaryDirectory();
    NSString *orig = [tmp stringByAppendingPathComponent:@"mos-doc-orig.txt"];
    NSString *destDir = [tmp stringByAppendingPathComponent:@"mos-doc-destino"];
    [fm createDirectoryAtPath:destDir withIntermediateDirectories:YES attributes:nil error:NULL];
    [fm removeItemAtPath:[destDir stringByAppendingPathComponent:@"mos-doc-orig.txt"] error:NULL];   /* rodada anterior */
    BOOL escreveu = [@"conteúdo" writeToFile:orig atomically:NO encoding:4 error:NULL];
    id ex = [[DP alloc] initForExportingURLs:@[[NSClassFromString(@"NSURL") fileURLWithPath:orig]] asCopy:YES];
    [ex setDelegate:dd];
    docURLs = nil;
    [ex _mosFinish:1 urls:@[[NSClassFromString(@"NSURL") fileURLWithPath:destDir isDirectory:YES]]];
    NSString *copia = [destDir stringByAppendingPathComponent:@"mos-doc-orig.txt"];
    CHECK(escreveu && docURLs.count == 1 && [fm fileExistsAtPath:copia] && [fm fileExistsAtPath:orig],
          "exportar com cópia grava na pasta escolhida e mantém o original (escreveu %d, urls %lu, cópia %d, original %d)",
          escreveu, (unsigned long)docURLs.count, [fm fileExistsAtPath:copia], [fm fileExistsAtPath:orig]);
    /* menu de contexto: clique secundário numa view com UIContextMenuInteraction */
    CtxView *cv = [[CtxView alloc] initWithFrame:CGRectMake(560, 120, 100, 40)];
    [root addSubview:cv];
    CtxDelegado *cdel = [[CtxDelegado alloc] init];
    id cix = [[NSClassFromString(@"UIContextMenuInteraction") alloc] initWithDelegate:cdel];
    [cv addInteraction:cix];
    CHECK([[cv interactions] count] == 1 && [cix view] == cv, "addInteraction guarda a interação e liga a view");
    CGPoint cvp = [cv convertPoint:CGPointMake(10, 5) toView:nil];
    id nsm = [h _mosContextNSMenuAt:cvp];
    NSArray *its = [nsm itemArray];
    CHECK(nsm && its.count == 5 && [[[its objectAtIndex:0] title] isEqualToString:@"Copiar"] && ![[its objectAtIndex:1] isEnabled]
          && [[its objectAtIndex:2] submenu] && [[its objectAtIndex:3] isSeparatorItem] && [[[its objectAtIndex:4] title] isEqualToString:@"Apagar"]
          && fabs(ctxPonto.x - 10) < 0.5 && fabs(ctxPonto.y - 5) < 0.5 && ctxMostrou == 1,
          "UIMenu vira NSMenu (ação, desligada, submenu, separador, comando; %lu itens, ponto %g,%g)", (unsigned long)its.count, ctxPonto.x, ctxPonto.y);
    id it0 = [its objectAtIndex:0];
    ((void (*)(id, SEL, id))objc_msgSend)([it0 target], [it0 action], it0);
    CHECK(ctxAcao == 1 && ctxTerminou == 1, "escolher a UIAction chama o handler e o willEnd");
    nsm = [h _mosContextNSMenuAt:cvp];
    id it4 = [[nsm itemArray] objectAtIndex:4];
    ((void (*)(id, SEL, id))objc_msgSend)([it4 target], [it4 action], it4);
    CHECK(ctxComando == 1, "UICommand sobe pela cadeia de resposta até a view");
    CHECK([h _mosContextNSMenuAt:[root convertPoint:CGPointMake(5, 5) toView:nil]] == nil, "sem interação no caminho, sem menu");
    [cv removeFromSuperview];
    printf("catalyst: %d/%d ok\n", ok, total);
    fflush(stdout);
}
@end

@interface App : UIResponder
@end
@implementation App
- (BOOL)application:(UIApplication *)a didFinishLaunchingWithOptions:(NSDictionary *)o { launched = 1; return YES; }
- (UISceneConfiguration *)application:(UIApplication *)a configurationForConnectingSceneSession:(UISceneSession *)s options:(id)o {
    UISceneConfiguration *c = [[UISceneConfiguration alloc] initWithName:@"Padrão" sessionRole:UIWindowSceneSessionRoleApplication];
    [c performSelector:@selector(setDelegateClass:) withObject:[Cena class]];
    return c;
}
@end

int main(int argc, char *argv[]) {
    return UIApplicationMain(argc, argv, nil, @"App");
}
