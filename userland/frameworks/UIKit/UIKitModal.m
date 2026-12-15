/*
 * mOS — UIKit do Catalyst: apresentação modal e alertas.
 *   -presentViewController:animated:completion: põe a view do controlador apresentado num contêiner que cobre a janela
 *   (fundo escurecido; folha centralizada no estilo padrão do Catalyst, tela inteira em UIModalPresentationFullScreen/
 *   OverFullScreen); -dismissViewControllerAnimated:completion: tira o topo da pilha. As ligações apresentado/
 *   apresentador ficam em objetos associados (sem ivars novos no UIViewController: as subclasses dos apps não mudam).
 *   UIAlertController monta título, mensagem, campos de texto e um botão por UIAlertAction; tocar num botão chama o
 *   handler e fecha o alerta.
 *   UIModalPresentationPopover (7): o popoverPresentationController guarda a âncora (sourceView/sourceRect ou
 *   barButtonItem), as setas permitidas e o delegate; a view apresentada fica ao lado da âncora (embaixo, em cima, à
 *   direita ou à esquerda, na primeira que couber), sem escurecer a janela, e um toque fora dela fecha o popover (o
 *   delegate pode recusar).
 */
#import "UIKitMOS.h"
#include <objc/runtime.h>
#include <objc/message.h>

static char k_presented, k_presenting, k_container, k_style, k_popover, k_pcs;

/* o UIKitMOS.h não traz NSValue nem as funções de CGRect: caixas e contas locais */
@interface _MOSSizeBox : NSObject {
@public
    CGSize _s;
}
@end
@implementation _MOSSizeBox
@end
static BOOL mos_rect_has(CGRect r, CGPoint p) {
    return p.x >= r.origin.x && p.y >= r.origin.y && p.x < r.origin.x + r.size.width && p.y < r.origin.y + r.size.height;
}
static BOOL mos_rect_empty(CGRect r) { return r.size.width <= 0 || r.size.height <= 0; }

@interface UIPresentationController : NSObject
@end
@interface UIViewController (MOSModalDecl)
- (NSInteger)modalPresentationStyle;
- (id)popoverPresentationController;
- (BOOL)isModalInPresentation;
- (void)viewWillDisappear:(BOOL)a;
- (void)viewDidDisappear:(BOOL)a;
@end
/* seletores do UIPopoverPresentationControllerDelegate / UIAdaptivePresentationControllerDelegate */
@interface NSObject (MOSPopoverDelegate)
- (void)prepareForPopoverPresentation:(id)p;
- (BOOL)presentationControllerShouldDismiss:(id)p;
- (BOOL)popoverPresentationControllerShouldDismissPopover:(id)p;
- (void)presentationControllerWillDismiss:(id)p;
- (void)presentationControllerDidDismiss:(id)p;
- (void)popoverPresentationControllerDidDismissPopover:(id)p;
- (void)_mosDismissFromOutside;
- (void)_mosPresentFrom:(id)host;
- (id)customView;
@end
/* UIModalPresentationPopover. Como no UIKit, o controlador só existe quando o estilo é popover. */
@interface UIPopoverPresentationController : UIPresentationController {
@public
    UIViewController *_presented;      /* não retido: o controlador apresentado é dono deste objeto */
    UIViewController *_presenting;     /* não retido */
    UIView *_sourceView;               /* retido */
    CGRect _sourceRect;
    id _barButtonItem;                 /* retido */
    id _delegate;                      /* fraco */
    NSUInteger _permitted, _arrow;
    NSArray *_passthrough;
    UIColor *_background;
    UIEdgeInsets _margins;
    BOOL _overlap, _hasSourceRect;
}
- (CGRect)_mosFrameIn:(CGRect)b window:(UIWindow *)w size:(CGSize)want;
@end

@interface _UIModalContainerView : UIView
@end
@implementation _UIModalContainerView
/* toque fora do popover (no próprio contêiner, não na view apresentada): fecha, se o delegate deixar */
- (void)touchesEnded:(NSSet *)t withEvent:(UIEvent *)e {
    (void)e;
    CGPoint p = [(UITouch *)[t anyObject] locationInView:self];
    for (UIView *s in _subviews) {
        if (mos_rect_has(s->_frame, p)) return;                   /* o toque subiu de dentro do popover */
        UIViewController *vc = nil;
        for (UIResponder *r = [s nextResponder]; r; r = [r nextResponder]) if ([r isKindOfClass:[UIViewController class]]) { vc = (UIViewController *)r; break; }
        if (vc && [vc modalPresentationStyle] == 7) { [(id)[vc popoverPresentationController] _mosDismissFromOutside]; return; }
    }
}
@end

@implementation UIViewController (MOSModal)
- (UIViewController *)presentedViewController { return objc_getAssociatedObject(self, &k_presented); }
- (UIViewController *)presentingViewController { return objc_getAssociatedObject(self, &k_presenting); }
- (NSInteger)modalPresentationStyle {
    NSNumber *n = objc_getAssociatedObject(self, &k_style);
    return n ? [n integerValue] : 2;                                     /* UIModalPresentationPageSheet (padrão no Catalyst) */
}
- (void)setModalPresentationStyle:(NSInteger)s { objc_setAssociatedObject(self, &k_style, [NSNumber numberWithInteger:s], OBJC_ASSOCIATION_RETAIN); }
- (NSInteger)modalTransitionStyle { return 0; }
- (void)setModalTransitionStyle:(NSInteger)s { (void)s; }
- (BOOL)isModalInPresentation { return NO; }
- (void)setModalInPresentation:(BOOL)m { (void)m; }
- (BOOL)isBeingPresented { return NO; }
- (BOOL)isBeingDismissed { return NO; }
- (id)popoverPresentationController {
    if ([self modalPresentationStyle] != 7) return nil;                  /* UIModalPresentationPopover */
    UIPopoverPresentationController *p = objc_getAssociatedObject(self, &k_popover);
    if (!p) {
        p = [[[UIPopoverPresentationController alloc] init] autorelease];
        p->_presented = self;
        objc_setAssociatedObject(self, &k_popover, p, OBJC_ASSOCIATION_RETAIN);
    }
    return p;
}
- (id)presentationController { return [self popoverPresentationController]; }
- (void)setTransitioningDelegate:(id)d { (void)d; }
- (CGSize)preferredContentSize {
    _MOSSizeBox *b = objc_getAssociatedObject(self, &k_pcs);
    return b ? b->_s : CGSizeMake(0, 0);
}
- (void)setPreferredContentSize:(CGSize)s {
    _MOSSizeBox *b = [[[_MOSSizeBox alloc] init] autorelease];
    b->_s = s;
    objc_setAssociatedObject(self, &k_pcs, b, OBJC_ASSOCIATION_RETAIN);
}

/* a janela onde apresentar: a da própria view, senão a janela principal da aplicação */
- (UIWindow *)_mosPresentationWindow {
    for (UIViewController *v = self; v; v = [v presentingViewController]) {
        UIWindow *w = v->_view ? (UIWindow *)[(id)v->_view window] : nil;
        if (w) return w;
        for (UIViewController *p = v->_parent; p; p = p->_parent) if (p->_view && [(id)p->_view window]) return (UIWindow *)[(id)p->_view window];
    }
    return (UIWindow *)[(id)[UIApplication sharedApplication] keyWindow];
}
- (CGRect)_mosModalFrameIn:(CGRect)b {
    NSInteger st = [self modalPresentationStyle];
    if (st == 0 || st == 5) return b;                                    /* FullScreen, OverFullScreen */
    CGSize want = [self preferredContentSize];
    if (st == 7) return [(UIPopoverPresentationController *)[self popoverPresentationController] _mosFrameIn:b window:nil size:want];
    if ([self respondsToSelector:@selector(_mosAlertSize)]) want = ((CGSize (*)(id, SEL))objc_msgSend)(self, @selector(_mosAlertSize));
    CGFloat w = want.width > 0 ? want.width : 540, h = want.height > 0 ? want.height : 620;
    if (w > b.size.width - 40) w = b.size.width - 40;
    if (h > b.size.height - 40) h = b.size.height - 40;
    return CGRectMake(floor((b.size.width - w) / 2), floor((b.size.height - h) / 2), w, h);
}
- (void)presentViewController:(UIViewController *)vc animated:(BOOL)a completion:(void (^)(void))c {
    if (!vc) return;
    UIViewController *host = self;
    while ([host presentedViewController]) host = [host presentedViewController];   /* sempre sobre o topo */
    UIWindow *w = [host _mosPresentationWindow];
    objc_setAssociatedObject(host, &k_presented, vc, OBJC_ASSOCIATION_RETAIN);
    objc_setAssociatedObject(vc, &k_presenting, host, OBJC_ASSOCIATION_ASSIGN);
    /* controladores que o Catalyst mostra numa janela do AppKit (UIDocumentPickerViewController → NSOpenPanel) */
    if ([vc respondsToSelector:@selector(_mosPresentFrom:)]) {
        [vc _mosPresentFrom:host];
        if (c) c();
        return;
    }
    NSInteger st = [vc modalPresentationStyle];
    UIPopoverPresentationController *pop = st == 7 ? [vc popoverPresentationController] : nil;
    if (pop) {
        pop->_presenting = host;
        id d = pop->_delegate;
        if ([d respondsToSelector:@selector(prepareForPopoverPresentation:)]) [d prepareForPopoverPresentation:pop];
    }
    if (w) {
        CGRect b = [w bounds];
        _UIModalContainerView *box = [[[_UIModalContainerView alloc] initWithFrame:b] autorelease];
        box->_autoresizingMask = 18;
        [box setBackgroundColor:(st == 0 || st == 5 || pop) ? [UIColor clearColor] : [UIColor colorWithRed:0 green:0 blue:0 alpha:0.3]];
        UIView *v = [vc view];
        [vc viewWillAppear:a];
        v.frame = pop ? [pop _mosFrameIn:b window:w size:[vc preferredContentSize]] : [vc _mosModalFrameIn:b];
        if (pop && pop->_background) [v setBackgroundColor:pop->_background];
        [box addSubview:v];
        [w addSubview:box];
        objc_setAssociatedObject(vc, &k_container, box, OBJC_ASSOCIATION_RETAIN);
        [v setNeedsLayout];
        [v layoutIfNeeded];
        [vc viewDidAppear:a];
        [w setNeedsDisplay];
    }
    if (c) c();
}
- (void)dismissViewControllerAnimated:(BOOL)a completion:(void (^)(void))c {
    /* como no UIKit: quem apresenta fecha o que apresentou; o apresentado pede ao apresentador */
    UIViewController *top = [self presentedViewController] ? [self presentedViewController] : self;
    UIViewController *host = [top presentingViewController];
    if (!host) { if (c) c(); return; }
    if ([top presentedViewController]) [top dismissViewControllerAnimated:NO completion:nil];
    [top viewWillDisappear:a];
    UIView *box = objc_getAssociatedObject(top, &k_container);
    UIWindow *w = (UIWindow *)[(id)box window];
    [top->_view removeFromSuperview];
    [box removeFromSuperview];
    objc_setAssociatedObject(top, &k_container, nil, OBJC_ASSOCIATION_RETAIN);
    [top viewDidDisappear:a];
    [[top retain] autorelease];
    objc_setAssociatedObject(top, &k_presenting, nil, OBJC_ASSOCIATION_ASSIGN);
    objc_setAssociatedObject(host, &k_presented, nil, OBJC_ASSOCIATION_RETAIN);
    [w setNeedsDisplay];
    if (c) c();
}
/* tira da pilha de apresentação sem mexer em views (o seletor de documentos não tem view na janela) */
- (void)_mosDetachPresentation {
    UIViewController *host = [self presentingViewController];
    if (!host) return;
    [[self retain] autorelease];
    objc_setAssociatedObject(self, &k_presenting, nil, OBJC_ASSOCIATION_ASSIGN);
    objc_setAssociatedObject(host, &k_presented, nil, OBJC_ASSOCIATION_RETAIN);
}
- (void)showViewController:(UIViewController *)vc sender:(id)s {
    (void)s;
    id nav = [self respondsToSelector:@selector(navigationController)] ? [(id)self navigationController] : nil;
    if (nav) [nav pushViewController:vc animated:YES];
    else [self presentViewController:vc animated:YES completion:nil];
}
- (void)showDetailViewController:(UIViewController *)vc sender:(id)s { [self showViewController:vc sender:s]; }
@end

/* ================================================================ popover */
@implementation UIPopoverPresentationController
- (instancetype)init {
    if ((self = [super init])) { _permitted = 15; _arrow = (NSUInteger)-1; }   /* Any; arrowDirection Unknown até apresentar */
    return self;
}
- (void)dealloc { [_sourceView release]; [_barButtonItem release]; [_passthrough release]; [_background release]; [super dealloc]; }
- (UIViewController *)presentedViewController { return _presented; }
- (UIViewController *)presentingViewController { return _presenting; }
- (UIView *)presentedView { return _presented ? _presented->_view : nil; }
- (UIView *)containerView { return _presented ? objc_getAssociatedObject(_presented, &k_container) : nil; }
- (id)delegate { return _delegate; }
- (void)setDelegate:(id)d { _delegate = d; }
- (UIView *)sourceView { return _sourceView; }
- (void)setSourceView:(UIView *)v { [v retain]; [_sourceView release]; _sourceView = v; }
- (CGRect)sourceRect { return _sourceRect; }
- (void)setSourceRect:(CGRect)r { _sourceRect = r; _hasSourceRect = YES; }
- (id)barButtonItem { return _barButtonItem; }
- (void)setBarButtonItem:(id)b { [b retain]; [_barButtonItem release]; _barButtonItem = b; }
- (id)sourceItem { return _barButtonItem ? _barButtonItem : _sourceView; }
- (void)setSourceItem:(id)i {
    if ([i isKindOfClass:[UIView class]]) [self setSourceView:i];
    else [self setBarButtonItem:i];
}
- (NSUInteger)permittedArrowDirections { return _permitted; }
- (void)setPermittedArrowDirections:(NSUInteger)d { _permitted = d ? d : 15; }
- (NSUInteger)arrowDirection { return _arrow; }
- (NSArray *)passthroughViews { return _passthrough; }
- (void)setPassthroughViews:(NSArray *)v { [_passthrough release]; _passthrough = [v copy]; }
- (UIColor *)backgroundColor { return _background; }
- (void)setBackgroundColor:(UIColor *)c { [c retain]; [_background release]; _background = c; }
- (UIEdgeInsets)popoverLayoutMargins { return _margins; }
- (void)setPopoverLayoutMargins:(UIEdgeInsets)m { _margins = m; }
- (BOOL)canOverlapSourceViewRect { return _overlap; }
- (void)setCanOverlapSourceViewRect:(BOOL)o { _overlap = o; }
- (Class)popoverBackgroundViewClass { return Nil; }
- (void)setPopoverBackgroundViewClass:(Class)c { (void)c; }
- (NSInteger)adaptivePresentationStyle { return 7; }                     /* no Mac o popover não se adapta */
- (NSInteger)presentationStyle { return 7; }
- (BOOL)shouldPresentInFullscreen { return NO; }
- (BOOL)shouldRemovePresentersView { return NO; }
- (CGRect)frameOfPresentedViewInContainerView { UIView *v = [self presentedView]; return v ? v->_frame : CGRectZero; }
- (void)containerViewWillLayoutSubviews {}
- (void)containerViewDidLayoutSubviews {}

/* a âncora em coordenadas da janela: sourceRect na sourceView (vazio = bounds), senão a view do barButtonItem */
- (CGRect)_mosAnchorIn:(UIWindow *)w {
    UIView *sv = _sourceView;
    if (!sv && _barButtonItem && [_barButtonItem respondsToSelector:@selector(customView)]) sv = (UIView *)[(id)_barButtonItem customView];
    if (!sv && _barButtonItem && [_barButtonItem respondsToSelector:@selector(view)]) sv = (UIView *)[(id)_barButtonItem view];
    if (![sv isKindOfClass:[UIView class]]) return CGRectMake(0, 0, -1, -1);
    CGRect r = [sv bounds];
    if (_hasSourceRect) {                                                 /* um retângulo vazio vale como ponto */
        r = _sourceRect;
        if (r.size.width < 1) r.size.width = 1;
        if (r.size.height < 1) r.size.height = 1;
    }
    CGPoint o = [sv convertPoint:r.origin toView:nil];
    (void)w;
    return CGRectMake(o.x, o.y, r.size.width, r.size.height);
}
/* lado da âncora: embaixo (seta para cima), em cima, à direita, à esquerda; o primeiro permitido que couber, senão o
 * permitido com mais espaço. O popover fica centrado na âncora no outro eixo e preso a 8 pt da borda. */
- (CGRect)_mosFrameIn:(CGRect)b window:(UIWindow *)w size:(CGSize)want {
    CGFloat pw = want.width > 0 ? want.width : 320, ph = want.height > 0 ? want.height : 320;
    const CGFloat m = 8, gap = 8;
    if (pw > b.size.width - 2 * m) pw = b.size.width - 2 * m;
    if (ph > b.size.height - 2 * m) ph = b.size.height - 2 * m;
    CGRect a = [self _mosAnchorIn:w];
    if (mos_rect_empty(a)) {                                                /* sem âncora: no alto, ao centro */
        _arrow = 1;
        return CGRectMake(floor((b.size.width - pw) / 2), m, pw, ph);
    }
    CGFloat sp[4] = { b.size.height - (a.origin.y + a.size.height) - gap - m,        /* embaixo: seta para cima (1) */
                      a.origin.y - gap - m,                               /* em cima: seta para baixo (2) */
                      b.size.width - (a.origin.x + a.size.width) - gap - m,          /* à direita: seta para a esquerda (4) */
                      a.origin.x - gap - m };                             /* à esquerda: seta para a direita (8) */
    CGFloat need[4] = { ph, ph, pw, pw };
    NSUInteger dir[4] = { 1, 2, 4, 8 };
    int pick = -1, best = -1;
    for (int i = 0; i < 4; i++) {
        if (!(_permitted & dir[i])) continue;
        if (best < 0 || sp[i] - need[i] > sp[best] - need[best]) best = i;
        if (pick < 0 && sp[i] >= need[i]) pick = i;
    }
    if (pick < 0) pick = best >= 0 ? best : 0;
    _arrow = dir[pick];
    CGFloat x, y;
    if (pick < 2) {
        x = (a.origin.x + a.size.width / 2) - pw / 2;
        y = pick == 0 ? (a.origin.y + a.size.height) + gap : a.origin.y - gap - ph;
    } else {
        y = (a.origin.y + a.size.height / 2) - ph / 2;
        x = pick == 2 ? (a.origin.x + a.size.width) + gap : a.origin.x - gap - pw;
    }
    if (x < m) x = m;
    if (x + pw > b.size.width - m) x = b.size.width - m - pw;
    if (y < m) y = m;
    if (y + ph > b.size.height - m) y = b.size.height - m - ph;
    return CGRectMake(floor(x), floor(y), pw, ph);
}
- (void)_mosDismissFromOutside {
    UIViewController *vc = _presented;
    if (!vc || [vc isModalInPresentation]) return;
    id d = _delegate;
    if ([d respondsToSelector:@selector(presentationControllerShouldDismiss:)] && ![d presentationControllerShouldDismiss:self]) return;
    if ([d respondsToSelector:@selector(popoverPresentationControllerShouldDismissPopover:)] && ![d popoverPresentationControllerShouldDismissPopover:self]) return;
    if ([d respondsToSelector:@selector(presentationControllerWillDismiss:)]) [d presentationControllerWillDismiss:self];
    [[self retain] autorelease];
    [vc dismissViewControllerAnimated:YES completion:nil];
    if ([d respondsToSelector:@selector(presentationControllerDidDismiss:)]) [d presentationControllerDidDismiss:self];
    if ([d respondsToSelector:@selector(popoverPresentationControllerDidDismissPopover:)]) [d popoverPresentationControllerDidDismissPopover:self];
}
@end

/* ================================================================ alertas */
@interface UIAlertAction : NSObject <NSCopying> {
@public
    NSString *_title;
    NSInteger _style;
    void (^_handler)(UIAlertAction *);
    BOOL _disabled;
}
@end
@implementation UIAlertAction
+ (instancetype)actionWithTitle:(NSString *)t style:(NSInteger)s handler:(void (^)(UIAlertAction *))h {
    UIAlertAction *a = [[[self alloc] init] autorelease];
    a->_title = [t copy]; a->_style = s; a->_handler = [h copy];
    return a;
}
- (void)dealloc { [_title release]; [_handler release]; [super dealloc]; }
- (id)copyWithZone:(NSZone *)z { (void)z; return [self retain]; }
- (NSString *)title { return _title; }
- (NSInteger)style { return _style; }
- (BOOL)isEnabled { return !_disabled; }
- (void)setEnabled:(BOOL)e { _disabled = !e; }
- (void)setImage:(id)i { (void)i; }
- (void)setAccessibilityIdentifier:(NSString *)s { (void)s; }
@end

@interface UIAlertController : UIViewController {
@public
    NSString *_message;
    NSInteger _alertStyle;
    NSMutableArray *_actions, *_fields;
    UIAlertAction *_preferred;
}
@end
@implementation UIAlertController
+ (instancetype)alertControllerWithTitle:(NSString *)t message:(NSString *)m preferredStyle:(NSInteger)s {
    UIAlertController *a = [[[self alloc] init] autorelease];
    [a setTitle:t];
    a->_message = [m copy];
    a->_alertStyle = s;
    return a;
}
- (instancetype)init {
    if ((self = [super init])) { _actions = [[NSMutableArray alloc] init]; _fields = [[NSMutableArray alloc] init]; }
    return self;
}
- (void)dealloc { [_message release]; [_actions release]; [_fields release]; [super dealloc]; }
- (NSString *)message { return _message; }
- (void)setMessage:(NSString *)m { [_message release]; _message = [m copy]; }
- (NSInteger)preferredStyle { return _alertStyle; }
- (NSArray *)actions { return [[_actions copy] autorelease]; }
- (void)addAction:(UIAlertAction *)a { if (a) [_actions addObject:a]; }
- (UIAlertAction *)preferredAction { return _preferred; }
- (void)setPreferredAction:(UIAlertAction *)a { _preferred = a; }
- (NSArray *)textFields { return [[_fields copy] autorelease]; }
- (void)addTextFieldWithConfigurationHandler:(void (^)(UITextField *))h {
    UITextField *f = [[[UITextField alloc] initWithFrame:CGRectMake(0, 0, 240, 26)] autorelease];
    [_fields addObject:f];
    if (h) h(f);
}
- (NSInteger)modalPresentationStyle { return 6; }                       /* sempre um cartão centralizado */
- (CGSize)_mosAlertSize {
    CGFloat h = 20 + 22;                                                 /* margem + título */
    if (_message.length) h += 20 * (1 + (CGFloat)(_message.length / 40));
    h += 34 * (CGFloat)_fields.count;
    h += 12 + 36 * (CGFloat)(_actions.count > 2 || _alertStyle == 0 ? _actions.count : 1);
    return CGSizeMake(_alertStyle == 0 ? 300 : 280, h + 12);
}
static UILabel *mos_label(NSString *t, CGRect r, UIFont *f) {
    UILabel *l = [[[UILabel alloc] initWithFrame:r] autorelease];
    [l setText:t];
    [(id)l setFont:(id)f];
    l->_alignment = 1;
    l->_lines = 0;
    return l;
}
- (void)loadView {
    CGSize sz = [self _mosAlertSize];
    UIView *v = [[[UIView alloc] initWithFrame:CGRectMake(0, 0, sz.width, sz.height)] autorelease];
    [v setBackgroundColor:[UIColor secondarySystemBackgroundColor]];
    [self setView:v];
    CGFloat y = 20, W = sz.width;
    if (_title.length) { [v addSubview:mos_label(_title, CGRectMake(16, y, W - 32, 20), [UIFont boldSystemFontOfSize:14])]; y += 22; }
    if (_message.length) {
        CGFloat mh = 20 * (1 + (CGFloat)(_message.length / 40));
        [v addSubview:mos_label(_message, CGRectMake(16, y, W - 32, mh), [UIFont systemFontOfSize:12])];
        y += mh;
    }
    for (UITextField *f in _fields) { f.frame = CGRectMake(20, y + 4, W - 40, 26); [v addSubview:f]; y += 34; }
    y += 12;
    BOOL lado = _actions.count <= 2 && _alertStyle != 0;                 /* dois botões lado a lado no alerta */
    NSUInteger n = _actions.count, i = 0;
    for (UIAlertAction *a in _actions) {
        UIButton *b = [UIButton buttonWithType:1];
        [b setTitle:a->_title forState:0];
        b.tag = 9000 + (NSInteger)i;
        b.frame = lado ? CGRectMake(12 + (W - 24) / (CGFloat)n * (CGFloat)i, y, (W - 24) / (CGFloat)n - (n > 1 ? 6 : 0), 30)
                       : CGRectMake(12, y + 36 * (CGFloat)i, W - 24, 30);
        if (a->_disabled) [b setEnabled:NO];
        [b addTarget:self action:@selector(_mosTapped:) forControlEvents:1 << 6];
        [v addSubview:b];
        i++;
    }
}
- (void)_mosTapped:(UIButton *)b {
    NSInteger i = b.tag - 9000;
    if (i < 0 || i >= (NSInteger)_actions.count) return;
    UIAlertAction *a = [[[_actions objectAtIndex:(NSUInteger)i] retain] autorelease];
    [self retain];
    [self dismissViewControllerAnimated:YES completion:nil];
    if (a->_handler) a->_handler(a);
    [self release];
}
@end
