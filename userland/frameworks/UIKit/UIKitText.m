/*
 * mOS — UIKit.framework do Mac Catalyst: UITextView.
 *   Texto de várias linhas sobre a UIScrollView: quebra por palavra na largura (menos o textContainerInset), "\n" abre
 *   linha, contentSize acompanha o texto e a rolagem é a da UIScrollView. Editável por padrão: o toque o torna
 *   primeiro respondedor e o teclado (UIKeyInput: insertText:/deleteBackward) edita na seleção (selectedRange).
 *   Delegate: textViewShouldBeginEditing:, textViewDidBeginEditing:, textView:shouldChangeTextInRange:replacementText:,
 *   textViewDidChange:, textViewDidChangeSelection:, textViewShouldEndEditing:, textViewDidEndEditing:; as notificações
 *   UITextViewTextDid{Begin,Change,End}EditingNotification. Como no UIKit, setText: não chama o delegate.
 *   A medida do texto é a mesma aproximação do UILabel/UITextField (0,55 do corpo por caractere, linha de 1,2 corpo).
 */
#import "UIKitMOS.h"
#import <objc/message.h>
#include <stdlib.h>

extern NSString *const UITextViewTextDidBeginEditingNotification, *const UITextViewTextDidChangeNotification,
    *const UITextViewTextDidEndEditingNotification;
typedef void *CGContextRef;
extern CGContextRef UIGraphicsGetCurrentContext(void);
extern void CGContextFillRect(CGContextRef c, CGRect r);
extern void CGContextSetFillColorWithColor(CGContextRef c, void *color);

@interface UITextView : UIScrollView {
@public
    NSString *_tvText;
    UIFont *_tvFont;
    UIColor *_tvColor;
    NSInteger _tvAlign;
    id _tvDelegate;                  /* não retido */
    NSRange _sel;
    UIEdgeInsets _inset;
    BOOL _tvEditable, _tvSelectable, _tvEditing;
    NSDictionary *_typing;
}
@end

/* seletores do UITextViewDelegate */
@interface NSObject (MOSTextViewDelegate)
- (BOOL)textViewShouldBeginEditing:(id)t;
- (void)textViewDidBeginEditing:(id)t;
- (BOOL)textViewShouldEndEditing:(id)t;
- (void)textViewDidEndEditing:(id)t;
- (void)textViewDidChange:(id)t;
- (void)textViewDidChangeSelection:(id)t;
@end
@interface UIResponder (MOSTouches)
- (void)touchesEnded:(NSSet *)t withEvent:(UIEvent *)e;
@end

@implementation UITextView
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        _tvText = [@"" retain];
        _tvEditable = _tvSelectable = YES;
        _inset = (UIEdgeInsets){ 8, 0, 8, 0 };                          /* textContainerInset padrão do UIKit */
        [self setBackgroundColor:[UIColor systemBackgroundColor]];
    }
    return self;
}
- (instancetype)initWithFrame:(CGRect)f textContainer:(id)tc { (void)tc; return [self initWithFrame:f]; }
- (void)dealloc { [_tvText release]; [_tvFont release]; [_tvColor release]; [_typing release]; [super dealloc]; }

/* ---- propriedades */
- (NSString *)text { return _tvText; }
- (void)setText:(NSString *)t {
    [_tvText release];
    _tvText = [(t ? t : @"") copy];
    _sel = NSMakeRange(_tvText.length, 0);
    [self _mosRelayout];
}
- (NSAttributedString *)attributedText { return [[[NSAttributedString alloc] initWithString:_tvText] autorelease]; }
- (void)setAttributedText:(NSAttributedString *)a { [self setText:a ? a.string : @""]; }
- (UIFont *)font { return _tvFont ? _tvFont : [UIFont systemFontOfSize:13]; }
- (void)setFont:(UIFont *)f { [f retain]; [_tvFont release]; _tvFont = f; [self _mosRelayout]; }
- (UIColor *)textColor { return _tvColor ? _tvColor : [UIColor labelColor]; }
- (void)setTextColor:(UIColor *)c { [c retain]; [_tvColor release]; _tvColor = c; [self setNeedsDisplay]; }
- (NSInteger)textAlignment { return _tvAlign; }
- (void)setTextAlignment:(NSInteger)a { _tvAlign = a; [self setNeedsDisplay]; }
- (id)delegate { return _tvDelegate; }
- (void)setDelegate:(id)d { _tvDelegate = d; _scrollDelegate = d; }  /* o UITextViewDelegate também é o da rolagem */
- (BOOL)isEditable { return _tvEditable; }
- (void)setEditable:(BOOL)e { _tvEditable = e; if (!e && _tvEditing) [self resignFirstResponder]; }
- (BOOL)isSelectable { return _tvSelectable; }
- (void)setSelectable:(BOOL)s { _tvSelectable = s; }
- (NSRange)selectedRange { return _sel; }
- (void)setSelectedRange:(NSRange)r {
    NSUInteger n = _tvText.length;
    if (r.location > n) r.location = n;
    if (r.location + r.length > n) r.length = n - r.location;
    _sel = r;
    [self setNeedsDisplay];
}
- (UIEdgeInsets)textContainerInset { return _inset; }
- (void)setTextContainerInset:(UIEdgeInsets)i { _inset = i; [self _mosRelayout]; }
- (NSDictionary *)typingAttributes { return _typing ? _typing : [NSDictionary dictionary]; }
- (void)setTypingAttributes:(NSDictionary *)d { [_typing release]; _typing = [d copy]; }
- (BOOL)hasText { return _tvText.length > 0; }
- (BOOL)allowsEditingTextAttributes { return NO; }
- (void)setAllowsEditingTextAttributes:(BOOL)a { (void)a; }
- (NSUInteger)dataDetectorTypes { return 0; }
- (void)setDataDetectorTypes:(NSUInteger)d { (void)d; }
- (BOOL)clearsOnInsertion { return NO; }
- (void)setClearsOnInsertion:(BOOL)c { (void)c; }
- (id)textContainer { return nil; }
- (id)layoutManager { return nil; }
- (id)inputAccessoryView { return nil; }
- (void)setInputAccessoryView:(id)v { (void)v; }
- (id)inputView { return nil; }
- (void)setInputView:(id)v { (void)v; }

/* ---- layout do texto: linhas quebradas por palavra (ou no meio da palavra que não cabe) */
- (CGFloat)_mosCharW { return [self font]->_size * 0.55; }
- (CGFloat)_mosLineH { return ceil([self font]->_size * 1.2); }
/* devolve as linhas (malloc; quem chama dá free) e a contagem */
- (NSUInteger)_mosLines:(NSRange **)out width:(CGFloat)width {
    NSString *t = _tvText;
    NSUInteger n = t.length, i = 0, cnt = 0, cap = 16;
    NSRange *v = malloc(cap * sizeof *v);
    NSUInteger maxc = (NSUInteger)(width / [self _mosCharW]);
    if (maxc < 1) maxc = 1;
    while (v) {
        NSUInteger start = i, end = i, lastSpace = NSNotFound;
        while (end < n && [t characterAtIndex:end] != '\n' && end - start < maxc) {
            if ([t characterAtIndex:end] == ' ') lastSpace = end;
            end++;
        }
        BOOL wrap = end < n && [t characterAtIndex:end] != '\n';
        if (wrap && lastSpace != NSNotFound && lastSpace > start) end = lastSpace + 1;   /* o espaço fica no fim da linha */
        if (cnt == cap) { cap *= 2; NSRange *nv = realloc(v, cap * sizeof *v); if (!nv) break; v = nv; }
        v[cnt++] = NSMakeRange(start, end - start);
        if (wrap) { i = end; continue; }
        if (end >= n) break;
        i = end + 1;                                                     /* pula o "\n" */
    }
    *out = v;
    return v ? cnt : 0;
}
- (CGFloat)_mosTextWidth { CGFloat w = _frame.size.width - _inset.left - _inset.right - 10; return w > 1 ? w : 1; }
- (CGSize)sizeThatFits:(CGSize)s {
    CGFloat w = s.width > 0 ? s.width : _frame.size.width;
    CGFloat tw = w - _inset.left - _inset.right - 10;
    NSRange *lv = 0;
    NSUInteger lines = [self _mosLines:&lv width:tw > 1 ? tw : 1];
    free(lv);
    return CGSizeMake(w, ceil(_inset.top + _inset.bottom + (CGFloat)lines * [self _mosLineH]));
}
- (void)_mosRelayout {
    CGSize s = [self sizeThatFits:CGSizeMake(_frame.size.width, 0)];
    _contentSize = CGSizeMake(_frame.size.width, s.height);
    [self setNeedsDisplay];
}
- (void)setFrame:(CGRect)f { [super setFrame:f]; [self _mosRelayout]; }
/* linha e coluna de um índice do texto */
static void mos_line_of(NSUInteger *li, NSUInteger *co, NSUInteger idx, const NSRange *v, NSUInteger cnt) {
    NSUInteger last = cnt ? cnt - 1 : 0;
    for (NSUInteger k = 0; k < cnt; k++) {
        if (idx <= v[k].location + v[k].length && (k == last || idx < v[k + 1].location)) { *li = k; *co = idx - v[k].location; return; }
    }
    *li = last; *co = 0;
}
- (void)scrollRangeToVisible:(NSRange)r {
    NSRange *lv = 0;
    NSUInteger cnt = [self _mosLines:&lv width:[self _mosTextWidth]];
    NSUInteger li = 0, co = 0;
    mos_line_of(&li, &co, r.location, lv, cnt);
    free(lv);
    CGFloat lh = [self _mosLineH], top = _inset.top + (CGFloat)li * lh, bot = top + lh + _inset.bottom;
    CGPoint o = [self contentOffset];
    if (top < o.y) o.y = top - _inset.top;
    else if (bot > o.y + _frame.size.height) o.y = bot - _frame.size.height;
    if (o.y < 0) o.y = 0;
    [self setContentOffset:o];
}

/* ---- edição */
- (BOOL)canBecomeFirstResponder { return _tvEditable; }
- (BOOL)becomeFirstResponder {
    if (_tvEditing) return YES;
    if (!_tvEditable) return NO;
    if ([_tvDelegate respondsToSelector:@selector(textViewShouldBeginEditing:)] && ![_tvDelegate textViewShouldBeginEditing:self]) return NO;
    if (![super becomeFirstResponder]) return NO;
    _tvEditing = YES;
    if ([_tvDelegate respondsToSelector:@selector(textViewDidBeginEditing:)]) [_tvDelegate textViewDidBeginEditing:self];
    [[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidBeginEditingNotification object:self];
    [self setNeedsDisplay];
    return YES;
}
- (BOOL)resignFirstResponder {
    if (!_tvEditing) return [super resignFirstResponder];
    if ([_tvDelegate respondsToSelector:@selector(textViewShouldEndEditing:)] && ![_tvDelegate textViewShouldEndEditing:self]) return NO;
    _tvEditing = NO;
    [super resignFirstResponder];
    if ([_tvDelegate respondsToSelector:@selector(textViewDidEndEditing:)]) [_tvDelegate textViewDidEndEditing:self];
    [[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidEndEditingNotification object:self];
    [self setNeedsDisplay];
    return YES;
}
- (BOOL)isFirstResponder { return _tvEditing; }
- (void)touchesEnded:(NSSet *)t withEvent:(UIEvent *)e {
    [super touchesEnded:t withEvent:e];
    if (_tvEditable) [self becomeFirstResponder];
}
- (void)_mosReplace:(NSRange)r with:(NSString *)s {
    if ([_tvDelegate respondsToSelector:@selector(textView:shouldChangeTextInRange:replacementText:)]) {
        BOOL (*f)(id, SEL, id, NSRange, id) = (BOOL (*)(id, SEL, id, NSRange, id))objc_msgSend;
        if (!f(_tvDelegate, @selector(textView:shouldChangeTextInRange:replacementText:), self, r, s)) return;
    }
    NSString *n = [[[_tvText substringToIndex:r.location] stringByAppendingString:s]
                      stringByAppendingString:[_tvText substringFromIndex:r.location + r.length]];
    [_tvText release];
    _tvText = [n copy];
    _sel = NSMakeRange(r.location + s.length, 0);
    [self _mosRelayout];
    [self scrollRangeToVisible:_sel];
    if ([_tvDelegate respondsToSelector:@selector(textViewDidChangeSelection:)]) [_tvDelegate textViewDidChangeSelection:self];
    if ([_tvDelegate respondsToSelector:@selector(textViewDidChange:)]) [_tvDelegate textViewDidChange:self];
    [[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidChangeNotification object:self];
}
- (void)insertText:(NSString *)t {
    if (!_tvEditable || !t) return;
    if ([t isEqualToString:@"\r"]) t = @"\n";                            /* Return abre linha (não encerra a edição) */
    [self _mosReplace:_sel with:t];
}
- (void)deleteBackward {
    if (!_tvEditable) return;
    if (_sel.length) { [self _mosReplace:_sel with:@""]; return; }
    if (!_sel.location) return;
    [self _mosReplace:NSMakeRange(_sel.location - 1, 1) with:@""];
}
- (void)insertNewline:(id)s { (void)s; [self insertText:@"\n"]; }
- (void)selectAll:(id)s { (void)s; [self setSelectedRange:NSMakeRange(0, _tvText.length)]; }

/* ---- desenho: as linhas visíveis, o cursor no fim da seleção quando edita */
- (void)drawRect:(CGRect)r {
    (void)r;
    NSRange *lv = 0;
    NSUInteger cnt = [self _mosLines:&lv width:[self _mosTextWidth]];
    UIFont *f = [self font];
    UIColor *tc = [self textColor];
    NSFont *nf = [NSFont systemFontOfSize:f->_size];
    NSColor *nc = [NSColor colorWithRed:tc->_r green:tc->_g blue:tc->_b alpha:tc->_a];
    NSDictionary *at = [NSDictionary dictionaryWithObjectsAndKeys:nf, NSFontAttributeName, nc, NSForegroundColorAttributeName, nil];
    CGFloat lh = [self _mosLineH], cw = [self _mosCharW], oy = [self contentOffset].y;
    CGFloat x0 = _inset.left + 5, tw = [self _mosTextWidth];
    for (NSUInteger k = 0; k < cnt; k++) {
        CGFloat y = _inset.top + (CGFloat)k * lh - oy;
        if (y + lh < 0 || y > _frame.size.height) continue;
        NSRange rg = lv[k];
        if (!rg.length) continue;
        NSString *s = [_tvText substringWithRange:rg];
        CGFloat w = (CGFloat)s.length * cw;
        CGFloat x = _tvAlign == 1 ? x0 + (tw - w) / 2 : _tvAlign == 2 ? x0 + tw - w : x0;
        [s drawAtPoint:NSMakePoint(x, y) withAttributes:at];
    }
    if (_tvEditing) {
        NSUInteger li = 0, co = 0;
        mos_line_of(&li, &co, _sel.location + _sel.length, lv, cnt);
        CGContextRef c = UIGraphicsGetCurrentContext();
        if (c) {
            CGContextSetFillColorWithColor(c, [[self tintColor] CGColor]);
            CGContextFillRect(c, CGRectMake(x0 + (CGFloat)co * cw, _inset.top + (CGFloat)li * lh - oy, 1, lh));
        }
    }
    free(lv);
}
@end
