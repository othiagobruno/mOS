/* Teste do UIKit do Catalyst no mOS, ligado ao framework local. */
#import "../userland/frameworks/UIKit/UIKitMOS.h"
#include <stdio.h>
#include <stdlib.h>
#include <execinfo.h>
@interface UIButton (PanelTest)
@property UIEdgeInsets contentEdgeInsets;
- (void)setTitle:(NSString *)s forState:(NSUInteger)state;
- (void)setTitleColor:(UIColor *)c forState:(NSUInteger)state;
@end
@interface NSTextContainer : NSObject
- (instancetype)initWithSize:(CGSize)size;
@end
@interface NSLayoutManager : NSObject
- (void)addTextContainer:(NSTextContainer *)container;
- (CGRect)usedRectForTextContainer:(NSTextContainer *)container;
- (NSRange)glyphRangeForTextContainer:(NSTextContainer *)container;
@end
@interface NSTextStorage : NSMutableAttributedString
- (void)addLayoutManager:(NSLayoutManager *)manager;
@end
/* Assim como um NSArray de ponte Swift, só expõe os itens pelos métodos. */
@interface ConstraintList : NSObject
@property(nonatomic, retain) NSArray *items;
@end
@implementation ConstraintList
- (NSUInteger)count { return _items.count; }
- (id)objectAtIndex:(NSUInteger)i { return _items[i]; }
- (void)dealloc { [_items release]; [super dealloc]; }
@end
@interface DynamicTitle : UILabel @end
@implementation DynamicTitle
- (NSString *)text { return @"Título da tela"; }
@end
@interface PanelControl : UIView @end
@implementation PanelControl
- (CGSize)intrinsicContentSize { return CGSizeMake(92, 24); }
@end
@interface UIView (PanelHit)
@property BOOL translatesAutoresizingMaskIntoConstraints;
@property UIEdgeInsets layoutMargins;
@property(readonly) NSLayoutDimension *widthAnchor, *heightAnchor;
@property(readonly) NSLayoutXAxisAnchor *leadingAnchor, *trailingAnchor, *centerXAnchor;
@property(readonly) NSLayoutYAxisAnchor *topAnchor, *bottomAnchor;
- (UIView *)hitTest:(CGPoint)p withEvent:(id)event;
@end
@interface UIStackView : UIView
@property NSInteger axis, alignment;
@property CGFloat spacing;
- (void)addArrangedSubview:(UIView *)view;
- (void)setCustomSpacing:(CGFloat)gap afterView:(UIView *)view;
@end
@interface UILocalizedIndexedCollation : NSObject
+ (instancetype)currentCollation;
- (NSArray *)sectionTitles;
- (NSInteger)sectionForObject:(id)obj collationStringSelector:(SEL)sel;
@end
@interface UINavigationController (PanelTest)
- (instancetype)initWithNavigationBarClass:(Class)bar toolbarClass:(Class)toolbar;
- (UINavigationBar *)navigationBar;
@end
@interface TestBar : UINavigationBar @end
@implementation TestBar @end
int main(void) {
    @autoreleasepool {
        UIStackView *stack = [[UIStackView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
        stack.axis = 1;
        stack.alignment = 3;
        stack.spacing = 3;
        UIView *a = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 100, 20)];
        UIView *b = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 80, 25)];
        [stack addArrangedSubview:a];
        [stack addArrangedSubview:b];
        [stack setCustomSpacing:9 afterView:a];
        [stack layoutIfNeeded];
        int layout = a.frame.origin.x == 50 && b.frame.origin.y == 29 && stack.intrinsicContentSize.height == 54;
        UIView *art = [[UIView alloc] init];
        art.translatesAutoresizingMaskIntoConstraints = NO;
        [stack addArrangedSubview:art];
        NSArray *square = @[[art.widthAnchor constraintEqualToConstant:60], [art.widthAnchor constraintEqualToAnchor:art.heightAnchor]];
        ConstraintList *list = [[ConstraintList alloc] init];
        list.items = square;
        [NSLayoutConstraint activateConstraints:(NSArray *)list];
        [stack _mosSolveLayout];
        [stack layoutIfNeeded];
        layout &= art.frame.size.width == 60 && art.frame.size.height == 60;
        [NSLayoutConstraint deactivateConstraints:(NSArray *)list];
        layout &= ![(NSLayoutConstraint *)square[0] isActive];
        [list release];
        [art release];
        UIButton *styled = [UIButton buttonWithType:0];
        [styled setTitle:@"Avançar" forState:0];
        [styled setTitleColor:[UIColor whiteColor] forState:0];
        styled.contentEdgeInsets = (UIEdgeInsets){8, 12, 8, 12};
        CGFloat width = styled.intrinsicContentSize.width;
        styled.contentEdgeInsets = (UIEdgeInsets){8, 20, 8, 20};
        int style = styled.titleLabel && [styled titleColorForState:0] && styled.intrinsicContentSize.width == width + 16;
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString:@"Um texto com várias palavras para quebrar linhas."];
        NSTextContainer *container = [[NSTextContainer alloc] initWithSize:CGSizeMake(110, 200)];
        NSLayoutManager *manager = [[NSLayoutManager alloc] init];
        [storage addLayoutManager:manager];
        [manager addTextContainer:container];
        CGRect used = [manager usedRectForTextContainer:container];
        int text = used.size.height > 20 && used.size.width <= 110 &&
            [manager glyphRangeForTextContainer:container].length == storage.string.length;
        printf("PanelTest: estilo %d, texto %d\n", style, text);
        [storage release]; [manager release]; [container release];
        DynamicTitle *title = [[DynamicTitle alloc] init];
        text &= title.intrinsicContentSize.width > 20;
        [title release];
        UILabel *label = [[UILabel alloc] initWithFrame:a.bounds];
        [a addSubview:label];
        [label release];
        layout &= [stack hitTest:CGPointMake(70, 10) withEvent:nil] == a;
        UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 900, 640)];
        UIView *wrapper = [[UIView alloc] init];
        PanelControl *button = [[PanelControl alloc] init];
        [root addSubview:wrapper];
        [wrapper addSubview:button];
        wrapper.translatesAutoresizingMaskIntoConstraints = button.translatesAutoresizingMaskIntoConstraints = NO;
        NSArray *constraints = @[[wrapper.centerXAnchor constraintEqualToAnchor:root.centerXAnchor],
            [wrapper.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-8],
            [button.leadingAnchor constraintEqualToAnchor:wrapper.leadingAnchor],
            [wrapper.trailingAnchor constraintEqualToAnchor:button.trailingAnchor],
            [button.topAnchor constraintEqualToAnchor:wrapper.topAnchor],
            [wrapper.bottomAnchor constraintEqualToAnchor:button.bottomAnchor]];
        [NSLayoutConstraint activateConstraints:constraints];
        [root _mosSolveLayout];
        int pinned = wrapper.frame.origin.x == 404 && wrapper.frame.origin.y == 608 &&
            [root hitTest:CGPointMake(450, 620) withEvent:nil] == button;
        printf("PanelTest: botão ancorado %d\n", pinned);
        UIStackView *footer = [[UIStackView alloc] initWithFrame:CGRectMake(0,0,300,24)];
        footer.axis = 1;
        [footer addArrangedSubview:wrapper];
        [footer layoutIfNeeded];
        pinned &= button.frame.size.width == 300 && wrapper.frame.size.width == 300;
        printf("PanelTest: conteúdo ancorado na pilha %d, título %d\n", pinned, text);
        [NSLayoutConstraint deactivateConstraints:constraints];
        [root addSubview:wrapper];
        [footer release];
        /* NS...Margin do UIKit, incluindo a restrição em sentido inverso. */
        root.layoutMargins = (UIEdgeInsets){2, 13, 17, 23};
        NSArray *edges = @[
            [NSLayoutConstraint constraintWithItem:wrapper attribute:5 relatedBy:0 toItem:root attribute:17 multiplier:1 constant:0],
            [NSLayoutConstraint constraintWithItem:root attribute:18 relatedBy:0 toItem:wrapper attribute:6 multiplier:1 constant:0],
            [NSLayoutConstraint constraintWithItem:root attribute:16 relatedBy:0 toItem:wrapper attribute:4 multiplier:1 constant:0]];
        [NSLayoutConstraint activateConstraints:edges];
        [root _mosSolveLayout];
        int margins = wrapper.frame.origin.x == 13 && wrapper.frame.size.width == 864 &&
            wrapper.frame.origin.y + wrapper.frame.size.height == 623;
        printf("PanelTest: margens %d\n", margins);
        [NSLayoutConstraint deactivateConstraints:edges];
        [button release]; [wrapper release]; [root release];
        UITableViewController *vc = [[UITableViewController alloc] initWithStyle:2];
        int table = !vc.isViewLoaded && vc.tableView.style == 2 && vc.tableView == vc.view &&
            vc.tableView->_dataSource == vc && vc.tableView->_tvDelegate == vc;
        [vc viewWillAppear:NO];
        printf("PanelTest: controlador de tabela %d\n", table);
        [vc release];
        UILocalizedIndexedCollation *coll = [UILocalizedIndexedCollation currentCollation];
        int index = coll.sectionTitles.count == 27 && [coll sectionForObject:@"Água" collationStringSelector:@selector(description)] == 0 &&
            [coll sectionForObject:@"7" collationStringSelector:@selector(description)] == 26;
        UINavigationController *nav = [[UINavigationController alloc] initWithNavigationBarClass:[TestBar class] toolbarClass:Nil];
        int bar = [nav.navigationBar isKindOfClass:[TestBar class]];
        void *pcs[] = {(void *)main, NULL};
        char **lines = backtrace_symbols(pcs, 2);
        int symbols = lines && lines[0][0] && lines[1][0];
        free(lines);
        printf("PanelTest: layout %d, índice %d, barra %d, pilha %d\n", layout, index, bar, symbols);
        [stack release]; [a release]; [b release]; [nav release];
        return !(table && margins && style && text && pinned && layout && index && bar && symbols);
    }
}
