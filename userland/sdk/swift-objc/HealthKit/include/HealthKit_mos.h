/*
 * mOS — a parte ObjC do HealthKit que o overlay Swift (../*.swift) usa, com os nomes, os seletores, os valores e os
 * nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT) do SDK da Apple, para os nomes mangled saírem iguais
 * ($sSo13HKHealthStoreC9HealthKitE..., $s9HealthKit17HKSamplePredicateV...). As classes são as do libSystem do mOS
 * (healthkit_classes.c, healthkit_unit.c), que respondem como o HealthKit de um Mac sem dados de saúde.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#ifndef NS_TYPED_ENUM
#define NS_TYPED_ENUM __attribute__((swift_wrapper(struct)))
#endif
#ifndef NS_UNAVAILABLE
#define NS_UNAVAILABLE __attribute__((unavailable))
#endif

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- Foundation e CoreLocation que o Foundation.h do
 * mOS não declara (as classes existem no libSystem: foundation_more.c, fdn_formatters.c, vscode_fwclasses.c) */
@interface NSComparisonPredicate : NSPredicate
@end
typedef NS_ENUM(NSUInteger, NSPredicateOperatorType) {
    NSLessThanPredicateOperatorType = 0,
    NSLessThanOrEqualToPredicateOperatorType,
    NSGreaterThanPredicateOperatorType,
    NSGreaterThanOrEqualToPredicateOperatorType,
    NSEqualToPredicateOperatorType,
    NSNotEqualToPredicateOperatorType,
    NSMatchesPredicateOperatorType,
    NSLikePredicateOperatorType,
    NSBeginsWithPredicateOperatorType,
    NSEndsWithPredicateOperatorType,
    NSInPredicateOperatorType,
    NSCustomSelectorPredicateOperatorType,
    NSContainsPredicateOperatorType = 99,
    NSBetweenPredicateOperatorType
} NS_SWIFT_NAME(NSComparisonPredicate.Operator);

#ifndef MOS_FOUNDATION_NSDATEINTERVAL   /* o Foundation.h do SDK do mOS já declara */
@interface NSDateInterval : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate;
@property (readonly, copy) NSDate *startDate;
@property (readonly, copy) NSDate *endDate;
@end
#endif

@interface CLLocation : NSObject <NSCopying, NSSecureCoding>
@end

/* ---------------------------------------------------------------- identificadores e enums (HKTypeIdentifiers.h,
 * HKCategoryValues.h, HKStatistics.h...) */
typedef NSString *HKQuantityTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKCategoryTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKCharacteristicTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKCorrelationTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKDocumentTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKScoredAssessmentTypeIdentifier NS_STRING_ENUM;
typedef NSString *HKClinicalTypeIdentifier NS_TYPED_ENUM;
FOUNDATION_EXPORT HKScoredAssessmentTypeIdentifier const HKScoredAssessmentTypeIdentifierGAD7;
FOUNDATION_EXPORT HKScoredAssessmentTypeIdentifier const HKScoredAssessmentTypeIdentifierPHQ9;
typedef NSString *HKVerifiableClinicalRecordSourceType NS_TYPED_ENUM;
typedef NSString *HKVerifiableClinicalRecordCredentialType NS_TYPED_ENUM;

typedef NS_OPTIONS(NSUInteger, HKStatisticsOptions) {
    HKStatisticsOptionNone = 0,
    HKStatisticsOptionSeparateBySource = 1 << 0,
    HKStatisticsOptionDiscreteAverage = 1 << 1,
    HKStatisticsOptionDiscreteMin = 1 << 2,
    HKStatisticsOptionDiscreteMax = 1 << 3,
    HKStatisticsOptionCumulativeSum = 1 << 4,
    HKStatisticsOptionMostRecent = 1 << 5,
    HKStatisticsOptionDuration = 1 << 6,
};
typedef NS_ENUM(NSInteger, HKWorkoutEffortRelationshipQueryOptions) {
    HKWorkoutEffortRelationshipQueryOptionsDefault = 0,
    HKWorkoutEffortRelationshipQueryOptionsMostRelevant = 1 << 0,
};

typedef NS_ENUM(NSInteger, HKCategoryValue) {
    HKCategoryValueNotApplicable = 0,
};
typedef NS_ENUM(NSInteger, HKCategoryValueAppetiteChanges) {
    HKCategoryValueAppetiteChangesUnspecified = 0,
    HKCategoryValueAppetiteChangesNoChange = 1,
    HKCategoryValueAppetiteChangesDecreased = 2,
    HKCategoryValueAppetiteChangesIncreased = 3,
};
typedef NS_ENUM(NSInteger, HKCategoryValueAppleStandHour) {
    HKCategoryValueAppleStandHourStood = 0,
    HKCategoryValueAppleStandHourIdle = 1,
};
typedef NS_ENUM(NSInteger, HKCategoryValueAppleWalkingSteadinessEvent) {
    HKCategoryValueAppleWalkingSteadinessEventInitialLow = 1,
    HKCategoryValueAppleWalkingSteadinessEventInitialVeryLow = 2,
    HKCategoryValueAppleWalkingSteadinessEventRepeatLow = 3,
    HKCategoryValueAppleWalkingSteadinessEventRepeatVeryLow = 4,
};
typedef NS_ENUM(NSInteger, HKCategoryValueCervicalMucusQuality) {
    HKCategoryValueCervicalMucusQualityDry = 1,
    HKCategoryValueCervicalMucusQualitySticky = 2,
    HKCategoryValueCervicalMucusQualityCreamy = 3,
    HKCategoryValueCervicalMucusQualityWatery = 4,
    HKCategoryValueCervicalMucusQualityEggWhite = 5,
};
typedef NS_ENUM(NSInteger, HKCategoryValueContraceptive) {
    HKCategoryValueContraceptiveUnspecified = 1,
    HKCategoryValueContraceptiveImplant = 2,
    HKCategoryValueContraceptiveInjection = 3,
    HKCategoryValueContraceptiveIntrauterineDevice = 4,
    HKCategoryValueContraceptiveIntravaginalRing = 5,
    HKCategoryValueContraceptiveOral = 6,
    HKCategoryValueContraceptivePatch = 7,
};
typedef NS_ENUM(NSInteger, HKCategoryValueEnvironmentalAudioExposureEvent) {
    HKCategoryValueEnvironmentalAudioExposureEventMomentaryLimit = 1,
};
typedef NS_ENUM(NSInteger, HKCategoryValueHeadphoneAudioExposureEvent) {
    HKCategoryValueHeadphoneAudioExposureEventSevenDayLimit = 1,
};
typedef NS_ENUM(NSInteger, HKCategoryValueLowCardioFitnessEvent) {
    HKCategoryValueLowCardioFitnessEventLowFitness = 1,
};
typedef NS_ENUM(NSInteger, HKCategoryValueMenopausalState) {
    HKCategoryValueMenopausalStateMenopause = 1,
    HKCategoryValueMenopausalStatePerimenopause = 2,
    HKCategoryValueMenopausalStateNone = 3,
};
typedef NS_ENUM(NSInteger, HKCategoryValueMenstrualFlow) {
    HKCategoryValueMenstrualFlowUnspecified = 1,
    HKCategoryValueMenstrualFlowLight = 2,
    HKCategoryValueMenstrualFlowMedium = 3,
    HKCategoryValueMenstrualFlowHeavy = 4,
    HKCategoryValueMenstrualFlowNone = 5,
};
typedef NS_ENUM(NSInteger, HKCategoryValueOvulationTestResult) {
    HKCategoryValueOvulationTestResultNegative = 1,
    HKCategoryValueOvulationTestResultLuteinizingHormoneSurge = 2,
    HKCategoryValueOvulationTestResultIndeterminate = 3,
    HKCategoryValueOvulationTestResultEstrogenSurge = 4,
};
typedef NS_ENUM(NSInteger, HKCategoryValuePregnancyTestResult) {
    HKCategoryValuePregnancyTestResultNegative = 1,
    HKCategoryValuePregnancyTestResultPositive = 2,
    HKCategoryValuePregnancyTestResultIndeterminate = 3,
};
typedef NS_ENUM(NSInteger, HKCategoryValuePresence) {
    HKCategoryValuePresencePresent = 0,
    HKCategoryValuePresenceNotPresent = 1,
};
typedef NS_ENUM(NSInteger, HKCategoryValueProgesteroneTestResult) {
    HKCategoryValueProgesteroneTestResultNegative = 1,
    HKCategoryValueProgesteroneTestResultPositive = 2,
    HKCategoryValueProgesteroneTestResultIndeterminate = 3,
};
typedef NS_ENUM(NSInteger, HKCategoryValueSeverity) {
    HKCategoryValueSeverityUnspecified = 0,
    HKCategoryValueSeverityNotPresent = 1,
    HKCategoryValueSeverityMild = 2,
    HKCategoryValueSeverityModerate = 3,
    HKCategoryValueSeveritySevere = 4,
};
typedef NS_ENUM(NSInteger, HKCategoryValueSleepAnalysis) {
    HKCategoryValueSleepAnalysisInBed = 0,
    HKCategoryValueSleepAnalysisAsleepUnspecified = 1,
    HKCategoryValueSleepAnalysisAwake = 2,
    HKCategoryValueSleepAnalysisAsleepCore = 3,
    HKCategoryValueSleepAnalysisAsleepDeep = 4,
    HKCategoryValueSleepAnalysisAsleepREM = 5,
};
typedef NS_ENUM(NSInteger, HKCategoryValueVaginalBleeding) {
    HKCategoryValueVaginalBleedingUnspecified = 1,
    HKCategoryValueVaginalBleedingLight = 2,
    HKCategoryValueVaginalBleedingMedium = 3,
    HKCategoryValueVaginalBleedingHeavy = 4,
    HKCategoryValueVaginalBleedingNone = 5,
};

typedef NS_ENUM(NSInteger, HKAppleWalkingSteadinessClassification) {
    HKAppleWalkingSteadinessClassificationOK NS_SWIFT_NAME(ok) = 1,
    HKAppleWalkingSteadinessClassificationLow,
    HKAppleWalkingSteadinessClassificationVeryLow,
};
typedef NS_ENUM(NSInteger, HKAppleSleepingBreathingDisturbancesClassification) {
    HKAppleSleepingBreathingDisturbancesClassificationNotElevated,
    HKAppleSleepingBreathingDisturbancesClassificationElevated,
};

/* ---------------------------------------------------------------- unidades, quantidades, tipos */
@interface HKUnit : NSObject <NSSecureCoding, NSCopying>
@property (readonly, strong) NSString *unitString;
+ (instancetype)unitFromString:(NSString *)string;
@end

@interface HKQuantity : NSObject <NSSecureCoding, NSCopying>
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)quantityWithUnit:(HKUnit *)unit doubleValue:(double)value;
- (BOOL)isCompatibleWithUnit:(HKUnit *)unit;
- (double)doubleValueForUnit:(HKUnit *)unit;
- (NSComparisonResult)compare:(HKQuantity *)quantity;
/* a unidade em que a quantidade foi criada (o libSystem guarda e responde a -_unit, como o HealthKit da Apple) */
- (HKUnit *)_unit;
@end

@class HKQuantityType, HKCategoryType, HKCharacteristicType, HKCorrelationType, HKDocumentType, HKScoredAssessmentType,
    HKClinicalType, HKSeriesType, HKWorkoutType, HKActivitySummaryType, HKAudiogramSampleType, HKElectrocardiogramType,
    HKPrescriptionType, HKStateOfMindType;

/* as fábricas +quantityTypeForIdentifier: e irmãs são do HKObjectType no libSystem; aqui ficam declaradas em cada
 * subclasse, vistas pelo Swift como init(__mosIdentifier:), a que os init(_:) do overlay delegam */
@interface HKObjectType : NSObject <NSSecureCoding, NSCopying>
@property (readonly, strong) NSString *identifier;
- (instancetype)init NS_UNAVAILABLE;
+ (nullable HKSeriesType *)seriesTypeForIdentifier:(NSString *)identifier;
+ (HKWorkoutType *)workoutType;
+ (HKActivitySummaryType *)activitySummaryType;
+ (HKAudiogramSampleType *)audiogramSampleType;
+ (HKElectrocardiogramType *)electrocardiogramType;
+ (HKPrescriptionType *)visionPrescriptionType;
+ (HKStateOfMindType *)stateOfMindType;
@end
@interface HKCharacteristicType : HKObjectType
+ (nullable instancetype)characteristicTypeForIdentifier:(HKCharacteristicTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKSampleType : HKObjectType
@end
@interface HKCategoryType : HKSampleType
+ (nullable instancetype)categoryTypeForIdentifier:(HKCategoryTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKCorrelationType : HKSampleType
+ (nullable instancetype)correlationTypeForIdentifier:(HKCorrelationTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKDocumentType : HKSampleType
+ (nullable instancetype)documentTypeForIdentifier:(HKDocumentTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKQuantityType : HKSampleType
- (BOOL)isCompatibleWithUnit:(HKUnit *)unit;
+ (nullable instancetype)quantityTypeForIdentifier:(HKQuantityTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKClinicalType : HKSampleType
+ (nullable instancetype)clinicalTypeForIdentifier:(HKClinicalTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKScoredAssessmentType : HKSampleType
+ (nullable instancetype)scoredAssessmentTypeForIdentifier:(HKScoredAssessmentTypeIdentifier)identifier NS_SWIFT_NAME(init(__mosIdentifier:));
@end
@interface HKWorkoutType : HKSampleType
@end
@interface HKSeriesType : HKSampleType
+ (instancetype)workoutRouteType;
+ (instancetype)heartbeatSeriesType;
@end
@interface HKActivitySummaryType : HKObjectType
@end
@interface HKAudiogramSampleType : HKSampleType
@end
@interface HKElectrocardiogramType : HKSampleType
@end
@interface HKPrescriptionType : HKSampleType
@end
@interface HKStateOfMindType : HKSampleType
@end

/* ---------------------------------------------------------------- objetos e amostras */
@interface HKSource : NSObject <NSSecureCoding, NSCopying>
@property (readonly, strong) NSString *name;
@property (readonly, strong) NSString *bundleIdentifier;
@end

@interface HKObject : NSObject <NSSecureCoding>
@property (readonly, strong) NSUUID *UUID;
@property (readonly, copy, nullable) NSDictionary<NSString *, id> *metadata;
- (instancetype)init NS_UNAVAILABLE;
@end
@interface HKSample : HKObject
@property (readonly, copy) HKSampleType *sampleType;
@property (readonly, strong) NSDate *startDate;
@property (readonly, strong) NSDate *endDate;
@end
@interface HKQuantitySample : HKSample
@property (readonly, strong) HKQuantityType *quantityType;
@property (readonly, strong) HKQuantity *quantity;
@end
@interface HKCategorySample : HKSample
@end
@interface HKCorrelation : HKSample
@end
@interface HKAudiogramSample : HKSample
@end
@interface HKClinicalRecord : HKSample
@end
@interface HKVisionPrescription : HKSample
@end
@interface HKSeriesSample : HKSample
@property (readonly) NSUInteger count;
@end
@interface HKHeartbeatSeriesSample : HKSeriesSample
@end
@interface HKWorkoutRoute : HKSeriesSample
@end

typedef NS_ENUM(NSInteger, HKElectrocardiogramLead) {
    HKElectrocardiogramLeadAppleWatchSimilarToLeadI = 1
} NS_SWIFT_NAME(HKElectrocardiogram.Lead);
@interface HKElectrocardiogram : HKSample
@property (nonatomic, readonly, assign) NSInteger numberOfVoltageMeasurements;
@end

@interface HKWorkoutActivity : NSObject <NSSecureCoding, NSCopying>
@property (copy, readonly) NSUUID *UUID;
@end
@interface HKWorkout : HKSample
@end

@interface HKScoredAssessment : HKSample
@property (nonatomic, assign, readonly) NSInteger score;
@end

typedef NS_ENUM(NSInteger, HKGAD7AssessmentAnswer) {
    HKGAD7AssessmentAnswerNotAtAll = 0,
    HKGAD7AssessmentAnswerSeveralDays,
    HKGAD7AssessmentAnswerMoreThanHalfTheDays,
    HKGAD7AssessmentAnswerNearlyEveryDay,
} NS_SWIFT_NAME(HKGAD7Assessment.Answer);
@interface HKGAD7Assessment : HKScoredAssessment
@property (nonatomic, copy, readonly) NSArray<NSNumber *> *answers NS_REFINED_FOR_SWIFT;
+ (instancetype)assessmentWithDate:(NSDate *)date answers:(NSArray<NSNumber *> *)answers
                          metadata:(nullable NSDictionary<NSString *, id> *)metadata NS_REFINED_FOR_SWIFT;
@end

typedef NS_ENUM(NSInteger, HKPHQ9AssessmentAnswer) {
    HKPHQ9AssessmentAnswerNotAtAll = 0,
    HKPHQ9AssessmentAnswerSeveralDays,
    HKPHQ9AssessmentAnswerMoreThanHalfTheDays,
    HKPHQ9AssessmentAnswerNearlyEveryDay,
    HKPHQ9AssessmentAnswerPreferNotToAnswer
} NS_SWIFT_NAME(HKPHQ9Assessment.Answer);
@interface HKPHQ9Assessment : HKScoredAssessment
@property (nonatomic, copy, readonly) NSArray<NSNumber *> *answers NS_REFINED_FOR_SWIFT;
+ (instancetype)assessmentWithDate:(NSDate *)date answers:(NSArray<NSNumber *> *)answers
                          metadata:(nullable NSDictionary<NSString *, id> *)metadata NS_REFINED_FOR_SWIFT;
@end

typedef NS_ENUM(NSInteger, HKStateOfMindValenceClassification) {
    HKStateOfMindValenceClassificationVeryUnpleasant = 1,
    HKStateOfMindValenceClassificationUnpleasant,
    HKStateOfMindValenceClassificationSlightlyUnpleasant,
    HKStateOfMindValenceClassificationNeutral,
    HKStateOfMindValenceClassificationSlightlyPleasant,
    HKStateOfMindValenceClassificationPleasant,
    HKStateOfMindValenceClassificationVeryPleasant,
} NS_SWIFT_NAME(HKStateOfMind.ValenceClassification);
typedef NS_ENUM(NSInteger, HKStateOfMindLabel) {
    HKStateOfMindLabelAmazed = 1,
} NS_SWIFT_NAME(HKStateOfMind.Label);
typedef NS_ENUM(NSInteger, HKStateOfMindAssociation) {
    HKStateOfMindAssociationCommunity = 1,
} NS_SWIFT_NAME(HKStateOfMind.Association);
typedef NS_ENUM(NSInteger, HKStateOfMindKind) {
    HKStateOfMindKindMomentaryEmotion = 1,
    HKStateOfMindKindDailyMood = 2,
} NS_SWIFT_NAME(HKStateOfMind.Kind);
@interface HKStateOfMind : HKSample <NSSecureCoding, NSCopying>
@property (nonatomic, copy, readonly) NSArray<NSNumber *> *labels NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy, readonly) NSArray<NSNumber *> *associations NS_REFINED_FOR_SWIFT;
+ (instancetype)stateOfMindWithDate:(NSDate *)date kind:(HKStateOfMindKind)kind valence:(double)valence
                             labels:(NSArray<NSNumber *> *)labels associations:(NSArray<NSNumber *> *)associations
                           metadata:(nullable NSDictionary<NSString *, id> *)metadata NS_REFINED_FOR_SWIFT;
@end
FOUNDATION_EXPORT NSNumber *_Nullable HKStateOfMindValenceClassificationForValence(double valence) NS_REFINED_FOR_SWIFT;

@interface HKMedicationDoseEvent : HKSample <NSSecureCoding, NSCopying>
@property (nonatomic, copy, readonly, nullable) NSNumber *scheduledDoseQuantity NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy, readonly, nullable) NSNumber *doseQuantity NS_REFINED_FOR_SWIFT;
@end

@interface HKVerifiableClinicalRecord : HKSample
@end
@interface HKUserAnnotatedMedication : NSObject <NSSecureCoding, NSCopying>
@end
@interface HKActivitySummary : NSObject <NSSecureCoding, NSCopying>
@end
@interface HKDeletedObject : NSObject <NSSecureCoding>
@end
@interface HKQueryAnchor : NSObject <NSSecureCoding, NSCopying>
@end

@interface HKStatistics : NSObject <NSSecureCoding, NSCopying>
@end
@interface HKStatisticsCollection : NSObject
@end

@interface HKWorkoutEffortRelationship : NSObject <NSSecureCoding, NSCopying>
@end

NS_SWIFT_NAME(HKElectrocardiogram.VoltageMeasurement)
@interface HKElectrocardiogramVoltageMeasurement : NSObject <NSCopying>
@end

FOUNDATION_EXPORT BOOL HKAppleWalkingSteadinessClassificationForQuantity(HKQuantity *value,
    HKAppleWalkingSteadinessClassification *classificationOut, NSError **errorOut) NS_REFINED_FOR_SWIFT;
FOUNDATION_EXPORT HKQuantity *HKAppleWalkingSteadinessMinimumQuantityForClassification(
    HKAppleWalkingSteadinessClassification classification) NS_REFINED_FOR_SWIFT;
FOUNDATION_EXPORT HKQuantity *HKAppleWalkingSteadinessMaximumQuantityForClassification(
    HKAppleWalkingSteadinessClassification classification) NS_REFINED_FOR_SWIFT;
FOUNDATION_EXPORT NSNumber *_Nullable HKAppleSleepingBreathingDisturbancesClassificationForQuantity(HKQuantity *value) NS_REFINED_FOR_SWIFT;
FOUNDATION_EXPORT NSSet<NSNumber *> *HKCategoryValueSleepAnalysisAsleepValues(void) NS_REFINED_FOR_SWIFT;

/* ---------------------------------------------------------------- consultas */
@interface HKQuery : NSObject
@property (readonly, strong, nullable) NSPredicate *predicate;
- (instancetype)init NS_UNAVAILABLE;
+ (NSPredicate *)predicateForCategorySamplesWithOperatorType:(NSPredicateOperatorType)operatorType value:(NSInteger)value;
+ (NSPredicate *)predicateForCategorySamplesEqualToValues:(NSSet<NSNumber *> *)values NS_REFINED_FOR_SWIFT;
@end

@interface HKQueryDescriptor : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithSampleType:(HKSampleType *)sampleType predicate:(nullable NSPredicate *)predicate;
@end

@interface HKSampleQuery : HKQuery
- (instancetype)initWithQueryDescriptors:(NSArray<HKQueryDescriptor *> *)queryDescriptors
                                   limit:(NSInteger)limit
                          resultsHandler:(void (^)(HKSampleQuery *query, NSArray *_Nullable results, NSError *_Nullable error))resultsHandler;
@end

@interface HKAnchoredObjectQuery : HKQuery
@property (nonatomic, copy, nullable) void (^updateHandler)(HKAnchoredObjectQuery *query, NSArray *_Nullable addedObjects,
    NSArray *_Nullable deletedObjects, HKQueryAnchor *_Nullable newAnchor, NSError *_Nullable error);
- (instancetype)initWithQueryDescriptors:(NSArray<HKQueryDescriptor *> *)queryDescriptors
                                  anchor:(nullable HKQueryAnchor *)anchor
                                   limit:(NSInteger)limit
                          resultsHandler:(void (^)(HKAnchoredObjectQuery *query, NSArray *_Nullable sampleObjects,
                                              NSArray *_Nullable deletedObjects, HKQueryAnchor *_Nullable newAnchor,
                                              NSError *_Nullable error))handler;
@end

@interface HKActivitySummaryQuery : HKQuery
@property (nonatomic, copy, nullable) void (^updateHandler)(HKActivitySummaryQuery *query,
    NSArray *_Nullable updatedActivitySummaries, NSError *_Nullable error);
- (instancetype)initWithPredicate:(nullable NSPredicate *)predicate
                   resultsHandler:(void (^)(HKActivitySummaryQuery *query, NSArray *_Nullable activitySummaries,
                                      NSError *_Nullable error))handler;
@end

@interface HKSourceQuery : HKQuery
- (instancetype)initWithSampleType:(HKSampleType *)sampleType
                   samplePredicate:(nullable NSPredicate *)objectPredicate
                 completionHandler:(void (^)(HKSourceQuery *query, NSSet *_Nullable sources, NSError *_Nullable error))completionHandler;
@end

@interface HKStatisticsQuery : HKQuery
- (instancetype)initWithQuantityType:(HKQuantityType *)quantityType
             quantitySamplePredicate:(nullable NSPredicate *)quantitySamplePredicate
                             options:(HKStatisticsOptions)options
                   completionHandler:(void (^)(HKStatisticsQuery *query, HKStatistics *_Nullable result, NSError *_Nullable error))handler;
@end

@interface HKStatisticsCollectionQuery : HKQuery
@property (nonatomic, copy, nullable) void (^initialResultsHandler)(HKStatisticsCollectionQuery *query,
    HKStatisticsCollection *_Nullable result, NSError *_Nullable error);
@property (nonatomic, copy, nullable) void (^statisticsUpdateHandler)(HKStatisticsCollectionQuery *query,
    HKStatistics *_Nullable statistics, HKStatisticsCollection *_Nullable collection, NSError *_Nullable error);
- (instancetype)initWithQuantityType:(HKQuantityType *)quantityType
             quantitySamplePredicate:(nullable NSPredicate *)quantitySamplePredicate
                             options:(HKStatisticsOptions)options
                          anchorDate:(NSDate *)anchorDate
                  intervalComponents:(NSDateComponents *)intervalComponents;
@end

@interface HKQuantitySeriesSampleQuery : HKQuery
@property (nonatomic, assign) BOOL includeSample;
@property (nonatomic, assign) BOOL orderByQuantitySampleStartDate;
- (instancetype)initWithQuantityType:(HKQuantityType *)quantityType
                           predicate:(nullable NSPredicate *)predicate
                     quantityHandler:(void (^)(HKQuantitySeriesSampleQuery *query, HKQuantity *_Nullable quantity,
                                         NSDateInterval *_Nullable dateInterval, HKQuantitySample *_Nullable quantitySample,
                                         BOOL done, NSError *_Nullable error))quantityHandler;
@end

@interface HKHeartbeatSeriesQuery : HKQuery
- (instancetype)initWithHeartbeatSeries:(HKHeartbeatSeriesSample *)heartbeatSeries
                            dataHandler:(void (^)(HKHeartbeatSeriesQuery *query, NSTimeInterval timeSinceSeriesStart,
                                            BOOL precededByGap, BOOL done, NSError *_Nullable error))dataHandler;
@end

@interface HKElectrocardiogramQuery : HKQuery
- (instancetype)initWithElectrocardiogram:(HKElectrocardiogram *)electrocardiogram
                              dataHandler:(void (^)(HKElectrocardiogramQuery *query,
                                              HKElectrocardiogramVoltageMeasurement *_Nullable voltageMeasurement,
                                              BOOL done, NSError *_Nullable error))dataHandler
    NS_SWIFT_NAME(init(electrocardiogram:dataHandler:));
@end

@interface HKWorkoutRouteQuery : HKQuery
- (instancetype)initWithRoute:(HKWorkoutRoute *)workoutRoute
                  dataHandler:(void (^)(HKWorkoutRouteQuery *query, NSArray *_Nullable routeData, BOOL done,
                                  NSError *_Nullable error))dataHandler;
@end

@interface HKVerifiableClinicalRecordQuery : HKQuery
- (instancetype)initWithRecordTypes:(NSArray<NSString *> *)recordTypes
                        sourceTypes:(NSArray<NSString *> *)sourceTypes
                          predicate:(nullable NSPredicate *)predicate
                     resultsHandler:(void (^)(HKVerifiableClinicalRecordQuery *query, NSArray *_Nullable records,
                                        NSError *_Nullable error))resultsHandler;
@end

@interface HKWorkoutEffortRelationshipQuery : HKQuery
- (instancetype)initWithPredicate:(nullable NSPredicate *)predicate
                           anchor:(nullable HKQueryAnchor *)anchor
                          options:(HKWorkoutEffortRelationshipQueryOptions)options
                   resultsHandler:(void (^)(HKWorkoutEffortRelationshipQuery *query, NSArray *_Nullable relationships,
                                      HKQueryAnchor *_Nullable newAnchor, NSError *_Nullable error))resultsHandler;
@end

@interface HKUserAnnotatedMedicationQuery : HKQuery
- (instancetype)initWithPredicate:(nullable NSPredicate *)predicate
                            limit:(NSUInteger)limit
                   resultsHandler:(void (^)(HKUserAnnotatedMedicationQuery *query,
                                      HKUserAnnotatedMedication *_Nullable userAnnotatedMedication, BOOL done,
                                      NSError *_Nullable error))resultsHandler;
@end

/* ---------------------------------------------------------------- o banco de saúde */
@interface HKHealthStore : NSObject
+ (BOOL)isHealthDataAvailable;
- (void)requestAuthorizationToShareTypes:(nullable NSSet *)typesToShare
                               readTypes:(nullable NSSet *)typesToRead
                              completion:(void (^)(BOOL success, NSError *_Nullable error))completion NS_REFINED_FOR_SWIFT;
- (void)getEarliestAuthorizedSampleDateForTypes:(NSSet *)types
                                     completion:(void (^)(NSDictionary *_Nullable dates, NSError *_Nullable error))completion NS_REFINED_FOR_SWIFT;
- (void)executeQuery:(HKQuery *)query;
- (void)stopQuery:(HKQuery *)query;
@end

@interface HKWorkoutBuilder : NSObject
@end

/* ---------------------------------------------------------------- anexos */
@interface HKAttachment : NSObject <NSSecureCoding, NSCopying>
@property (copy, readonly) NSUUID *identifier;
@property (assign, readonly) NSInteger size;
@end

@interface HKAttachmentStore : NSObject
- (instancetype)initWithHealthStore:(HKHealthStore *)healthStore;
- (void)addAttachmentToObject:(HKObject *)object
                         name:(NSString *)name
                  contentType:(UTType *)contentType
                          URL:(NSURL *)URL
                     metadata:(nullable NSDictionary<NSString *, id> *)metadata
                   completion:(void (^)(HKAttachment *_Nullable attachment, NSError *_Nullable error))completion NS_REFINED_FOR_SWIFT;
- (NSProgress *)streamDataForAttachment:(HKAttachment *)attachment
                            dataHandler:(void (^)(NSData *_Nullable dataChunk, NSError *_Nullable error, BOOL done))dataHandler;
@end

NS_ASSUME_NONNULL_END
