/*
 * mOS — a parte ObjC do CoreML que o overlay Swift (../CoreMLOnda9*.swift) usa, com os nomes, os seletores, os
 * valores e os nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT, aqui swift_private) do SDK da Apple, para os nomes
 * mangled saírem iguais ($sSo12MLMultiArrayC6CoreMLE..., $s6CoreML8MLTensorV...). As classes são as do libSystem do
 * mOS: MLMultiArray, MLFeatureValue e a carga de MLModel em coreml_onda9.c; dispositivos, MLOptimizationHints e
 * MLComputePlan em coreml.c; MLState, MLStateConstraint, MLSequence e a família MLModelStructure em coreml_onda8.c.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa
 * (sem CVPixelBuffer: as APIs de pixel buffer do CoreML em Swift não existem no macOS).
 */
#pragma once
#import <Foundation/Foundation.h>

#define MOS_ML_REFINED __attribute__((swift_private))
#ifndef NS_NOESCAPE
#define NS_NOESCAPE __attribute__((noescape))
#endif
#ifndef NS_UNAVAILABLE
#define NS_UNAVAILABLE __attribute__((unavailable))
#endif

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- enums */
typedef NS_ENUM(NSInteger, MLMultiArrayDataType) {
    MLMultiArrayDataTypeDouble = 0x10000 | 64,
    MLMultiArrayDataTypeFloat64 = 0x10000 | 64,
    MLMultiArrayDataTypeFloat32 = 0x10000 | 32,
    MLMultiArrayDataTypeFloat16 = 0x10000 | 16,
    MLMultiArrayDataTypeFloat = 0x10000 | 32,
    MLMultiArrayDataTypeInt32 = 0x20000 | 32,
    MLMultiArrayDataTypeInt8 = 0x20000 | 8,
};
typedef NS_ENUM(NSInteger, MLFeatureType) {
    MLFeatureTypeInvalid = 0,
    MLFeatureTypeInt64 = 1,
    MLFeatureTypeDouble = 2,
    MLFeatureTypeString = 3,
    MLFeatureTypeImage = 4,
    MLFeatureTypeMultiArray = 5,
    MLFeatureTypeDictionary = 6,
    MLFeatureTypeSequence = 7,
    MLFeatureTypeState = 8,
};
typedef NS_ENUM(NSInteger, MLComputeUnits) {
    MLComputeUnitsCPUOnly = 0,
    MLComputeUnitsCPUAndGPU = 1,
    MLComputeUnitsAll = 2,
    MLComputeUnitsCPUAndNeuralEngine = 3,
};
typedef NS_ENUM(NSInteger, MLReshapeFrequencyHint) {
    MLReshapeFrequencyHintFrequent = 0,
    MLReshapeFrequencyHintInfrequent = 1,
};
typedef NS_ENUM(NSInteger, MLSpecializationStrategy) {
    MLSpecializationStrategyDefault = 0,
    MLSpecializationStrategyFastPrediction = 1,
};
extern NSString * const MLModelErrorDomain;
typedef NS_ENUM(NSInteger, MLModelError) {
    MLModelErrorGeneric = 0,
    MLModelErrorFeatureType = 1,
    MLModelErrorIO = 3,
    MLModelErrorCustomLayer = 4,
    MLModelErrorCustomModel = 5,
    MLModelErrorUpdate = 6,
    MLModelErrorParameters = 7,
    MLModelErrorModelDecryptionKeyFetch = 8,
    MLModelErrorModelDecryption = 9,
    MLModelErrorModelCollection = 10,
    MLModelErrorPredictionCancelled = 11,
};

/* ---------------------------------------------------------------- MLMultiArray */
@interface MLMultiArray : NSObject
@property (readonly, nonatomic) void *dataPointer;
@property (readonly, nonatomic) MLMultiArrayDataType dataType;
@property (readonly, nonatomic) NSArray<NSNumber *> *shape;
@property (readonly, nonatomic) NSArray<NSNumber *> *strides;
@property (readonly, nonatomic) NSInteger count;
- (nullable instancetype)initWithShape:(NSArray<NSNumber *> *)shape dataType:(MLMultiArrayDataType)dataType
                                 error:(NSError **)error;
- (instancetype)initWithShape:(NSArray<NSNumber *> *)shape dataType:(MLMultiArrayDataType)dataType
                      strides:(NSArray<NSNumber *> *)strides MOS_ML_REFINED;
- (nullable instancetype)initWithDataPointer:(void *)dataPointer shape:(NSArray<NSNumber *> *)shape
                                    dataType:(MLMultiArrayDataType)dataType strides:(NSArray<NSNumber *> *)strides
                                 deallocator:(void (^_Nullable)(void *bytes))deallocator error:(NSError **)error;
- (void)getBytesWithHandler:(void (NS_NOESCAPE ^)(const void *bytes, NSInteger size))handler MOS_ML_REFINED;
- (void)getMutableBytesWithHandler:(void (NS_NOESCAPE ^)(void *mutableBytes, NSInteger size,
                                                         NSArray<NSNumber *> *strides))handler MOS_ML_REFINED;
+ (instancetype)multiArrayByConcatenatingMultiArrays:(NSArray<MLMultiArray *> *)multiArrays alongAxis:(NSInteger)axis
                                            dataType:(MLMultiArrayDataType)dataType;
- (NSNumber *)objectAtIndexedSubscript:(NSInteger)idx;
- (NSNumber *)objectForKeyedSubscript:(NSArray<NSNumber *> *)key;
- (void)setObject:(NSNumber *)obj atIndexedSubscript:(NSInteger)idx;
- (void)setObject:(NSNumber *)obj forKeyedSubscript:(NSArray<NSNumber *> *)key;
- (void)transferToMultiArray:(MLMultiArray *)destinationMultiArray;
@end

/* ---------------------------------------------------------------- MLSequence / MLFeatureValue */
@interface MLSequence : NSObject
@property (readonly, nonatomic) MLFeatureType type;
+ (instancetype)sequenceWithStringArray:(NSArray<NSString *> *)stringValues;
@property (readonly, nonatomic) NSArray<NSString *> *stringValues;
@end

@interface MLFeatureValue : NSObject <NSCopying>
@property (readonly, nonatomic) MLFeatureType type;
@property (readonly, nonatomic, getter=isUndefined) BOOL undefined;
@property (readonly, nonatomic) int64_t int64Value;
@property (readonly, nonatomic) double doubleValue;
@property (readonly, nonatomic, copy) NSString *stringValue;
@property (readonly, nullable, nonatomic) MLMultiArray *multiArrayValue;
@property (readonly, nonatomic) NSDictionary<id, NSNumber *> *dictionaryValue;
@property (readonly, nullable, nonatomic) MLSequence *sequenceValue;
+ (instancetype)featureValueWithInt64:(int64_t)value;
+ (instancetype)featureValueWithDouble:(double)value;
+ (instancetype)featureValueWithString:(NSString *)value;
+ (instancetype)featureValueWithMultiArray:(MLMultiArray *)value;
+ (instancetype)featureValueWithSequence:(MLSequence *)sequence;
+ (instancetype)undefinedFeatureValueWithType:(MLFeatureType)type;
+ (instancetype)featureValueWithUndefinedType:(MLFeatureType)type MOS_ML_REFINED; /* mOS: o mesmo, como fábrica */
+ (nullable instancetype)featureValueWithDictionary:(NSDictionary<id, NSNumber *> *)value error:(NSError **)error;
- (BOOL)isEqualToFeatureValue:(MLFeatureValue *)value;
@end

/* ---------------------------------------------------------------- provedores */
@protocol MLFeatureProvider
@property (readonly, nonatomic) NSSet<NSString *> *featureNames;
- (nullable MLFeatureValue *)featureValueForName:(NSString *)featureName;
@end
@protocol MLBatchProvider
@property (readonly, nonatomic) NSInteger count;
- (id<MLFeatureProvider>)featuresAtIndex:(NSInteger)index;
@end
@interface MLDictionaryFeatureProvider : NSObject <MLFeatureProvider>
@property (readonly, nonatomic) NSDictionary<NSString *, MLFeatureValue *> *dictionary;
- (nullable instancetype)initWithDictionary:(NSDictionary<NSString *, id> *)dictionary error:(NSError **)error;
@end

/* ---------------------------------------------------------------- dispositivos */
@protocol MLComputeDeviceProtocol <NSObject>
@end
__attribute__((objc_subclassing_restricted))
@interface MLCPUComputeDevice : NSObject <MLComputeDeviceProtocol>
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end
__attribute__((objc_subclassing_restricted))
@interface MLGPUComputeDevice : NSObject <MLComputeDeviceProtocol>
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end
__attribute__((objc_subclassing_restricted))
@interface MLNeuralEngineComputeDevice : NSObject <MLComputeDeviceProtocol>
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@property (readonly, assign, nonatomic) NSInteger totalCoreCount;
@end
extern NSArray<id<MLComputeDeviceProtocol>> *MLAllComputeDevices(void) MOS_ML_REFINED;

/* ---------------------------------------------------------------- configuração, opções, estado */
MOS_ML_REFINED
@interface MLOptimizationHints : NSObject <NSCopying>
@property (readwrite, assign, nonatomic) MLReshapeFrequencyHint reshapeFrequency;
@property (readwrite, assign, nonatomic) MLSpecializationStrategy specializationStrategy;
@end

@interface MLModelConfiguration : NSObject <NSCopying>
@property (readwrite) MLComputeUnits computeUnits;
@property (readwrite, copy, nonatomic) MLOptimizationHints *optimizationHints MOS_ML_REFINED;
@end

@interface MLPredictionOptions : NSObject
@end

@interface MLModelAsset : NSObject
@end

@interface MLModelDescription : NSObject
@end

__attribute__((objc_subclassing_restricted))
@interface MLState : NSObject
- (void)getMultiArrayForStateNamed:(NSString *)stateName
                           handler:(void (NS_NOESCAPE ^)(MLMultiArray *buffer))handler MOS_ML_REFINED;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface MLStateConstraint : NSObject
@property (readonly, nonatomic) NSArray<NSNumber *> *bufferShape MOS_ML_REFINED;
@property (readonly, nonatomic) MLMultiArrayDataType dataType;
@end

/* ---------------------------------------------------------------- MLModel */
@interface MLModel : NSObject
@property (readonly, nonatomic) MLModelConfiguration *configuration;
+ (nullable instancetype)modelWithContentsOfURL:(NSURL *)url error:(NSError **)error;
+ (nullable instancetype)modelWithContentsOfURL:(NSURL *)url configuration:(MLModelConfiguration *)configuration
                                          error:(NSError **)error;
+ (void)loadContentsOfURL:(NSURL *)url configuration:(MLModelConfiguration *)configuration
        completionHandler:(void (^)(MLModel *_Nullable model, NSError *_Nullable error))handler MOS_ML_REFINED;
+ (void)loadModelAsset:(MLModelAsset *)asset configuration:(MLModelConfiguration *)configuration
     completionHandler:(void (^)(MLModel *_Nullable model, NSError *_Nullable error))handler;
+ (nullable NSURL *)compileModelAtURL:(NSURL *)modelURL error:(NSError **)error;
+ (void)compileModelAtURL:(NSURL *)modelURL
        completionHandler:(void (^)(NSURL *_Nullable compiledModelURL, NSError *_Nullable error))handler MOS_ML_REFINED;
- (nullable id<MLFeatureProvider>)predictionFromFeatures:(id<MLFeatureProvider>)input
                                                 options:(MLPredictionOptions *)options
                                                   error:(NSError **)error NS_SWIFT_NAME(prediction(from:options:));
- (nullable id<MLBatchProvider>)predictionsFromBatch:(id<MLBatchProvider>)inputBatch
                                             options:(MLPredictionOptions *)options error:(NSError **)error NS_SWIFT_NAME(predictions(from:options:));
- (nullable id<MLFeatureProvider>)predictionFromFeatures:(id<MLFeatureProvider>)inputFeatures
                                              usingState:(MLState *)state
                                                 options:(MLPredictionOptions *)options
                                                   error:(NSError **)error NS_SWIFT_NAME(prediction(from:using:options:));
- (MLState *)newState MOS_ML_REFINED;
@property (class, readonly, nonatomic, copy) NSArray<id<MLComputeDeviceProtocol>> *availableComputeDevices MOS_ML_REFINED;
@end

/* ---------------------------------------------------------------- MLModelStructure (coreml_onda8.c) */
MOS_ML_REFINED @interface MLModelStructureNeuralNetworkLayer : NSObject
@property (readonly, copy, nonatomic) NSString *name;
@property (readonly, copy, nonatomic) NSString *type;
@property (readonly, copy, nonatomic) NSArray<NSString *> *inputNames;
@property (readonly, copy, nonatomic) NSArray<NSString *> *outputNames;
@end
MOS_ML_REFINED @interface MLModelStructureNeuralNetwork : NSObject
@property (readonly, copy, nonatomic) NSArray<MLModelStructureNeuralNetworkLayer *> *layers;
@end
MOS_ML_REFINED @interface MLModelStructureProgramValueType : NSObject
@end
MOS_ML_REFINED @interface MLModelStructureProgramValue : NSObject
@end
MOS_ML_REFINED @interface MLModelStructureProgramNamedValueType : NSObject
@property (readonly, copy, nonatomic) NSString *name;
@property (readonly, strong, nonatomic) MLModelStructureProgramValueType *type;
@end
MOS_ML_REFINED @interface MLModelStructureProgramBinding : NSObject
@property (readonly, nullable, copy, nonatomic) NSString *name;
@property (readonly, nullable, strong, nonatomic) MLModelStructureProgramValue *value;
@end
MOS_ML_REFINED @interface MLModelStructureProgramArgument : NSObject
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramBinding *> *bindings;
@end
@class MLModelStructureProgramBlock;
MOS_ML_REFINED @interface MLModelStructureProgramOperation : NSObject
@property (readonly, copy, nonatomic) NSString *operatorName;
@property (readonly, copy, nonatomic) NSDictionary<NSString *, MLModelStructureProgramArgument *> *inputs;
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramNamedValueType *> *outputs;
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramBlock *> *blocks;
@end
MOS_ML_REFINED @interface MLModelStructureProgramBlock : NSObject
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramNamedValueType *> *inputs;
@property (readonly, copy, nonatomic) NSArray<NSString *> *outputNames;
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramOperation *> *operations;
@end
MOS_ML_REFINED @interface MLModelStructureProgramFunction : NSObject
@property (readonly, copy, nonatomic) NSArray<MLModelStructureProgramNamedValueType *> *inputs;
@property (readonly, strong, nonatomic) MLModelStructureProgramBlock *block;
@end
MOS_ML_REFINED @interface MLModelStructureProgram : NSObject
@property (readonly, copy, nonatomic) NSDictionary<NSString *, MLModelStructureProgramFunction *> *functions;
@end
@class MLModelStructurePipeline;
MOS_ML_REFINED @interface MLModelStructure : NSObject
+ (void)loadContentsOfURL:(NSURL *)url
        completionHandler:(void (^)(MLModelStructure *_Nullable modelStructure, NSError *_Nullable error))handler;
+ (void)loadModelAsset:(MLModelAsset *)asset
     completionHandler:(void (^)(MLModelStructure *_Nullable modelStructure, NSError *_Nullable error))handler;
@property (readonly, nullable, strong, nonatomic) MLModelStructureNeuralNetwork *neuralNetwork;
@property (readonly, nullable, strong, nonatomic) MLModelStructureProgram *program;
@property (readonly, nullable, strong, nonatomic) MLModelStructurePipeline *pipeline;
@end
MOS_ML_REFINED @interface MLModelStructurePipeline : NSObject
@property (readonly, copy, nonatomic) NSArray<NSString *> *subModelNames;
@property (readonly, copy, nonatomic) NSArray<MLModelStructure *> *subModels;
@end

/* ---------------------------------------------------------------- MLComputePlan (coreml.c, coreml_onda8.c) */
MOS_ML_REFINED @interface MLComputePlanCost : NSObject
@property (readonly, assign, nonatomic) double weight;
@end
MOS_ML_REFINED @interface MLComputePlanDeviceUsage : NSObject
@property (readonly, copy, nonatomic) NSArray<id<MLComputeDeviceProtocol>> *supportedComputeDevices;
@property (readonly, strong, nonatomic) id<MLComputeDeviceProtocol> preferredComputeDevice;
@end
MOS_ML_REFINED @interface MLComputePlan : NSObject
+ (void)loadContentsOfURL:(NSURL *)url configuration:(MLModelConfiguration *)configuration
        completionHandler:(void (^)(MLComputePlan *_Nullable computePlan, NSError *_Nullable error))handler;
+ (void)loadModelAsset:(MLModelAsset *)asset configuration:(MLModelConfiguration *)configuration
     completionHandler:(void (^)(MLComputePlan *_Nullable computePlan, NSError *_Nullable error))handler;
@property (readonly, strong, nonatomic) MLModelStructure *modelStructure;
- (nullable MLComputePlanCost *)estimatedCostOfMLProgramOperation:(MLModelStructureProgramOperation *)operation;
- (nullable MLComputePlanDeviceUsage *)computeDeviceUsageForNeuralNetworkLayer:(MLModelStructureNeuralNetworkLayer *)layer;
- (nullable MLComputePlanDeviceUsage *)computeDeviceUsageForMLProgramOperation:(MLModelStructureProgramOperation *)operation;
@end

NS_ASSUME_NONNULL_END
