/* mOS — o que o Accessibility.swift chama no AppKit do libSystem (cgdisplay.c) e as classes ObjC do Accessibility
 * que o overlay estende (ax_chart.c no libSystem). Os inits ObjC são swift_private: o overlay dá os inits Swift do
 * macOS (AXDataPoint(x:y:additionalValues:label:) e afins) por cima deles. O SDK Foundation do mOS não tem o
 * NSAttributedString: as variantes attributedTitle ficam de fora. */
#pragma once
#import <Foundation/Foundation.h>

void cx_ax_announce(const char *text, long priority);
void cx_ax_post_named(const char *note);

/* AXSettings.h (libSystem, accessibility_onda14.c): os ajustes de acessibilidade que o Swift lê pelas funções
 * AXPrefersHorizontalTextLayout() e AXAnimatedImagesEnabled() do overlay (AccessibilityOnda14.swift). */
BOOL AXPrefersHorizontalTextLayout(void) __attribute__((swift_private));
BOOL AXAnimatedImagesEnabled(void) __attribute__((swift_private));

/* a importância de um conteúdo personalizado de acessibilidade (no SDK, AXCustomContent.h). O SwiftUI do mOS usa este
 * enum como AXCustomContent.Importance, para o nome mangled sair __C.AXCustomContentImportance, como na Apple. */
typedef NS_ENUM(NSUInteger, AXCustomContentImportance) {
    AXCustomContentImportanceDefault = 0,
    AXCustomContentImportanceHigh = 1,
};

@protocol AXDataAxisDescriptor <NSObject>
@property (copy, nonnull) NSString *title;
@end

@interface AXDataPointValue : NSObject
+ (nonnull instancetype)valueWithNumber:(double)number __attribute__((swift_private));
+ (nonnull instancetype)valueWithCategory:(nonnull NSString *)category __attribute__((swift_private));
@property (assign) double number;
@property (copy, nullable) NSString *category;
@end

@interface AXDataPoint : NSObject
- (nonnull instancetype)initWithX:(nonnull AXDataPointValue *)xValue y:(nullable AXDataPointValue *)yValue
                 additionalValues:(nullable NSArray<AXDataPointValue *> *)additionalValues
                            label:(nullable NSString *)label __attribute__((swift_private));
@property (copy, nonnull) AXDataPointValue *xValue;
@property (copy, nullable) AXDataPointValue *yValue;
@property (copy, nullable) NSString *label;
@end

@interface AXDataSeriesDescriptor : NSObject
- (nonnull instancetype)initWithName:(nullable NSString *)name isContinuous:(BOOL)isContinuous
                          dataPoints:(nonnull NSArray<AXDataPoint *> *)dataPoints;
@property (copy, nullable) NSString *name;
@property (assign) BOOL isContinuous;
@property (copy, nonnull) NSArray<AXDataPoint *> *dataPoints;
@end

@interface AXNumericDataAxisDescriptor : NSObject <AXDataAxisDescriptor>
- (nonnull instancetype)initWithTitle:(nonnull NSString *)title lowerBound:(double)lowerbound upperBound:(double)upperBound
                    gridlinePositions:(nullable NSArray<NSNumber *> *)gridlinePositions
             valueDescriptionProvider:(NSString * _Nonnull (^ _Nonnull)(double))valueDescriptionProvider __attribute__((swift_private));
@property (assign) double lowerBound;
@property (assign) double upperBound;
@property (copy, nonnull) NSArray<NSNumber *> *gridlinePositions __attribute__((swift_private));
@end

@interface AXCategoricalDataAxisDescriptor : NSObject <AXDataAxisDescriptor>
- (nonnull instancetype)initWithTitle:(nonnull NSString *)title categoryOrder:(nonnull NSArray<NSString *> *)categoryOrder;
@property (copy, nonnull) NSArray<NSString *> *categoryOrder;
@end

@interface AXChartDescriptor : NSObject
- (nonnull instancetype)initWithTitle:(nullable NSString *)title summary:(nullable NSString *)summary
                      xAxisDescriptor:(nonnull id<AXDataAxisDescriptor>)xAxis yAxisDescriptor:(nullable AXNumericDataAxisDescriptor *)yAxis
                       additionalAxes:(nullable NSArray<id<AXDataAxisDescriptor>> *)additionalAxes
                               series:(nonnull NSArray<AXDataSeriesDescriptor *> *)series __attribute__((swift_private));
@property (copy, nullable) NSString *title;
@property (copy, nullable) NSString *summary;
@property (copy, nonnull) NSArray<AXDataSeriesDescriptor *> *series;
@end
