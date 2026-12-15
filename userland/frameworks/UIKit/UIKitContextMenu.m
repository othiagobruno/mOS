/*
 * mOS — UIKit.framework do Mac Catalyst: menus de contexto.
 *   UIContextMenuInteraction + UIContextMenuConfiguration. No Catalyst, o clique secundário numa view com a interação
 *   abre um menu do AppKit. Aqui: o rightMouseDown: da NSView hospedeira (UIKitEvents.m) chama
 *   -_mosContextMenuAt:, que sobe do hitTest: até a primeira view com uma UIContextMenuInteraction, pede a configuração
 *   ao delegate (contextMenuInteraction:configurationForMenuAtLocation:), roda o actionProvider e mostra o UIMenu como
 *   NSMenu (popUpContextMenu:withEvent:forView: do libSystem). UIMenu filho vira submenu (ou entra em linha, entre
 *   separadores, com UIMenuOptionsDisplayInline); UIAction chama o handler; UICommand manda a ação pela cadeia de
 *   resposta a partir da view. Avisos: willDisplayMenuForConfiguration:animator: e willEndForConfiguration:animator:.
 *   Sem interação no caminho, o clique secundário continua sendo um toque, como antes.
 */
#import "UIKitMOS.h"
#import <objc/runtime.h>
#import <objc/message.h>

@interface NSObject (MOSContextMenuMsgs)
- (id)contextMenuInteraction:(id)i configurationForMenuAtLocation:(CGPoint)p;
- (void)contextMenuInteraction:(id)i willDisplayMenuForConfiguration:(id)c animator:(id)a;
- (void)contextMenuInteraction:(id)i willEndForConfiguration:(id)c animator:(id)a;
- (void)willMoveToView:(UIView *)v;
- (void)didMoveToView:(UIView *)v;
/* NSMenu / NSMenuItem do libSystem */
- (instancetype)initWithTitle:(NSString *)t;
- (instancetype)initWithTitle:(NSString *)t action:(SEL)a keyEquivalent:(NSString *)k;
- (void)addItem:(id)i;
- (void)setTarget:(id)t;
- (void)setRepresentedObject:(id)o;
- (id)representedObject;
- (void)setSubmenu:(id)m;
- (void)setEnabled:(BOOL)e;
- (void)setState:(NSInteger)s;
+ (id)separatorItem;
+ (void)popUpContextMenu:(id)m withEvent:(id)e forView:(id)v;
- (NSArray *)children;
- (UIView *)hitTest:(CGPoint)p withEvent:(id)e;
@end

/* ================================================================ configuração */
@interface UIContextMenuConfiguration : NSObject {
@public
    id _identifier;
    id (^_preview)(void);
    UIMenu *(^_actions)(NSArray *);
    NSInteger _order;
}
@end
@implementation UIContextMenuConfiguration
+ (instancetype)configurationWithIdentifier:(id)ident previewProvider:(id (^)(void))p actionProvider:(UIMenu *(^)(NSArray *))a {
    UIContextMenuConfiguration *c = [[[self alloc] init] autorelease];
    c->_identifier = [ident retain];
    c->_preview = [p copy];
    c->_actions = [a copy];
    return c;
}
- (void)dealloc { [_identifier release]; [_preview release]; [_actions release]; [super dealloc]; }
- (id)identifier { return _identifier; }
- (NSInteger)preferredMenuElementOrder { return _order; }
- (void)setPreferredMenuElementOrder:(NSInteger)o { _order = o; }
- (id)secondaryItemIdentifiers { return nil; }
- (void)setSecondaryItemIdentifiers:(id)s { (void)s; }
- (UIMenu *)_mosMenu { return _actions ? _actions([NSArray array]) : nil; }
@end

/* ================================================================ interação */
@interface UIContextMenuInteraction : NSObject {
@public
    id _delegate;                   /* fraco */
    UIView *_view;                  /* fraco: a view é dona da interação */
    CGPoint _loc;                   /* onde o menu abriu, coordenadas da janela */
    UIContextMenuConfiguration *_shown;
}
@end
@implementation UIContextMenuInteraction
- (instancetype)initWithDelegate:(id)d { if ((self = [super init])) _delegate = d; return self; }
- (void)dealloc { [_shown release]; [super dealloc]; }
- (id)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)v { (void)v; }
- (void)didMoveToView:(UIView *)v { _view = v; }
- (NSInteger)menuAppearance { return 2; }                                /* UIContextMenuInteractionAppearanceCompact no Mac */
- (CGPoint)locationInView:(UIView *)v { return v ? [v convertPoint:_loc fromView:nil] : _loc; }
- (void)dismissMenu { [self _mosEnded]; }
- (void)updateVisibleMenuWithBlock:(UIMenu *(^)(UIMenu *))b { (void)b; }
- (UIMenu *)_mosMenuAt:(CGPoint)winPt {
    _loc = winPt;
    if (![_delegate respondsToSelector:@selector(contextMenuInteraction:configurationForMenuAtLocation:)]) return nil;
    CGPoint p = _view ? [_view convertPoint:winPt fromView:nil] : winPt;
    UIContextMenuConfiguration *c = [_delegate contextMenuInteraction:self configurationForMenuAtLocation:p];
    if (![c isKindOfClass:[UIContextMenuConfiguration class]]) return nil;   /* nil = sem menu aqui */
    UIMenu *m = [c _mosMenu];
    if (!m || ![[m children] count]) return nil;
    [c retain]; [_shown release]; _shown = c;
    if ([_delegate respondsToSelector:@selector(contextMenuInteraction:willDisplayMenuForConfiguration:animator:)])
        [_delegate contextMenuInteraction:self willDisplayMenuForConfiguration:c animator:nil];
    return m;
}
- (void)_mosEnded {
    UIContextMenuConfiguration *c = _shown;
    if (!c) return;
    _shown = nil;
    if ([_delegate respondsToSelector:@selector(contextMenuInteraction:willEndForConfiguration:animator:)])
        [_delegate contextMenuInteraction:self willEndForConfiguration:c animator:nil];
    [c release];
}
@end

/* ================================================================ interações nas views */
static char k_interactions;
@implementation UIView (MOSInteractions)
- (NSArray *)interactions { NSArray *a = objc_getAssociatedObject(self, &k_interactions); return a ? [[a copy] autorelease] : [NSArray array]; }
- (void)addInteraction:(id)i {
    if (!i) return;
    NSMutableArray *a = objc_getAssociatedObject(self, &k_interactions);
    if (!a) { a = [NSMutableArray array]; objc_setAssociatedObject(self, &k_interactions, a, OBJC_ASSOCIATION_RETAIN); }
    if ([a containsObject:i]) return;
    UIView *old = [i respondsToSelector:@selector(view)] ? (UIView *)[(id)i view] : nil;
    if (old && old != self) [old removeInteraction:i];
    if ([i respondsToSelector:@selector(willMoveToView:)]) [i willMoveToView:self];
    [a addObject:i];
    if ([i respondsToSelector:@selector(didMoveToView:)]) [i didMoveToView:self];
}
- (void)removeInteraction:(id)i {
    NSMutableArray *a = objc_getAssociatedObject(self, &k_interactions);
    if (!i || ![a containsObject:i]) return;
    [[i retain] autorelease];
    if ([i respondsToSelector:@selector(willMoveToView:)]) [i willMoveToView:nil];
    [a removeObject:i];
    if ([i respondsToSelector:@selector(didMoveToView:)]) [i didMoveToView:nil];
}
@end

/* ================================================================ UIMenu → NSMenu */
@interface _UIContextMenuTarget : NSObject {
@public
    UIView *_origin;                /* retida enquanto o menu existe */
    UIContextMenuInteraction *_interaction;
}
@end
@implementation _UIContextMenuTarget
- (void)dealloc { [_origin release]; [_interaction release]; [super dealloc]; }
- (void)_mosPick:(id)item {
    id el = [item representedObject];
    if ([el isKindOfClass:[UIAction class]]) {
        ((UIAction *)el)->_sender = _origin;
        [(UIAction *)el _mosPerform];
    } else if ([el isKindOfClass:[UICommand class]]) {
        SEL s = ((UICommand *)el)->_action;
        for (UIResponder *r = (UIResponder *)_origin; r && s; r = [r nextResponder])
            if ([r respondsToSelector:s]) { ((void (*)(id, SEL, id))objc_msgSend)(r, s, el); break; }
    }
    [_interaction _mosEnded];
}
@end

static void mos_fill_nsmenu(id ns, UIMenu *m, _UIContextMenuTarget *tg) {
    Class Item = objc_getClass("NSMenuItem"), Menu = objc_getClass("NSMenu");
    BOOL needSep = NO, any = NO;
    for (id el in [m children]) {
        if ([el isKindOfClass:[UIMenu class]]) {
            UIMenu *sub = el;
            if (sub->_options & 1) {                                       /* UIMenuOptionsDisplayInline */
                if (any) [ns addItem:[(id)Item separatorItem]];               /* seção em linha: separada do que veio antes */
                mos_fill_nsmenu(ns, sub, tg);
                needSep = any = YES;
                continue;
            }
            id it = [[(id)Item alloc] initWithTitle:sub->_title ? sub->_title : @"" action:NULL keyEquivalent:@""];
            id nsSub = [[(id)Menu alloc] initWithTitle:sub->_title ? sub->_title : @""];
            mos_fill_nsmenu(nsSub, sub, tg);
            [it setSubmenu:nsSub];
            if (needSep) { [ns addItem:[(id)Item separatorItem]]; needSep = NO; }
            [ns addItem:it];
            any = YES;
            [nsSub release]; [it release];
            continue;
        }
        if (needSep) { [ns addItem:[(id)Item separatorItem]]; needSep = NO; }
        UIMenuElement *e = el;
        id it = [[(id)Item alloc] initWithTitle:e->_title ? e->_title : @"" action:@selector(_mosPick:) keyEquivalent:@""];
        [it setTarget:tg];
        [it setRepresentedObject:el];
        NSUInteger attrs = [el isKindOfClass:[UIAction class]] ? ((UIAction *)el)->_attributes
                         : [el isKindOfClass:[UICommand class]] ? ((UICommand *)el)->_attributes : 0;
        NSInteger st = [el isKindOfClass:[UIAction class]] ? ((UIAction *)el)->_state
                     : [el isKindOfClass:[UICommand class]] ? ((UICommand *)el)->_state : 0;
        if (attrs & 1) [it setEnabled:NO];                                 /* UIMenuElementAttributesDisabled */
        if (st) [it setState:st];
        if (!(attrs & 4)) { [ns addItem:it]; any = YES; }                  /* Hidden não entra */
        [it release];
    }
}

@implementation _UIHostingView (MOSContextMenu)
/* a interação e o menu no ponto (coordenadas da janela UIKit); nil se nenhuma view no caminho tem menu */
- (UIMenu *)_mosContextMenuAt:(CGPoint)p interaction:(UIContextMenuInteraction **)out view:(UIView **)vout {
    for (UIView *v = [_uiWindow hitTest:p withEvent:nil]; v; v = v->_superview) {
        for (id i in [v interactions]) {
            if (![i isKindOfClass:[UIContextMenuInteraction class]]) continue;
            UIMenu *m = [(UIContextMenuInteraction *)i _mosMenuAt:p];
            if (m) { if (out) *out = i; if (vout) *vout = v; return m; }
        }
    }
    return nil;
}
/* monta o NSMenu (sem mostrar): também o caminho dos testes */
- (id)_mosContextNSMenuAt:(CGPoint)p {
    UIContextMenuInteraction *ix = nil;
    UIView *v = nil;
    UIMenu *m = [self _mosContextMenuAt:p interaction:&ix view:&v];
    Class Menu = objc_getClass("NSMenu");
    if (!m || !Menu) return nil;
    _UIContextMenuTarget *tg = [[[_UIContextMenuTarget alloc] init] autorelease];
    tg->_origin = [v retain];
    tg->_interaction = [ix retain];
    id ns = [[[(id)Menu alloc] initWithTitle:m->_title ? m->_title : @""] autorelease];
    mos_fill_nsmenu(ns, m, tg);
    objc_setAssociatedObject(ns, &k_interactions, tg, OBJC_ASSOCIATION_RETAIN);   /* o alvo vive com o menu */
    return ns;
}
- (BOOL)_mosShowContextMenuAt:(CGPoint)p event:(id)e {
    id ns = [self _mosContextNSMenuAt:p];
    if (!ns) return NO;
    [(id)objc_getClass("NSMenu") popUpContextMenu:ns withEvent:e forView:self];
    return YES;
}
@end
