/* Teste do UIKit do Catalyst no mOS, ligado ao framework local. */
#import "../userland/frameworks/UIKit/UIKitMOS.h"
#include <stdio.h>
#include <stdlib.h>
#include <execinfo.h>
@interface PanelControl : UIView @end
@implementation PanelControl
- (CGSize)intrinsicContentSize { return CGSizeMake(92, 24); }
@end
@interface UIView (PanelHit)
@property BOOL translatesAutoresizingMaskIntoConstraints;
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
        [NSLayoutConstraint deactivateConstraints:constraints];
        [button release]; [wrapper release]; [root release];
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
        return !(pinned && layout && index && bar && symbols);
    }
}
