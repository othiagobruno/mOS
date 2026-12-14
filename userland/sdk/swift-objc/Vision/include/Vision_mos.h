/*
 * mOS — a parte ObjC/C do Vision que o overlay Swift (../*.swift) usa. As classes VN* são as do libSystem do mOS
 * (userland/libsystem/vision.c, vision_req2.c, vision_geom.c, vision_more.c); aqui só se declara o que o overlay chama.
 * Os nomes de tipo que entram nos nomes mangled do SDK da Apple são os mesmos do SDK: VNBarcodeSymbology
 * (So18VNBarcodeSymbologya), os VN*JointName / VN*JointsGroupName, CVBufferRef (So11CVBufferRefa), CMSampleBufferRef
 * (So17CMSampleBufferRefa), CGImagePropertyOrientation (So26CGImagePropertyOrientationV), CIImage, AVDepthData e
 * simd_float4x4. As propriedades que o overlay da Apple refina em Swift (normalizedPoints, faceCaptureQuality,
 * precisionEstimatesPerPoint) ficam NS_REFINED_FOR_SWIFT, como nos apinotes do SDK; os métodos que ele substitui
 * (supportedJointNames..., boundingBoxForRange:, getCameraRelativePosition:..., pointsInImageOfSize:) ganham um nome
 * Swift _vnmos* explícito, para não colidir com os membros Swift do overlay. Os métodos com NSError ** levam
 * swift_error(none): o overlay passa o ponteiro de erro e converte ele mesmo para VisionError.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreMedia_mos.h>
#include <simd/simd.h>
#import <CoreML_mos.h>

#define VNMOS_SEMERRO __attribute__((swift_error(none)))

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- tipos de outros frameworks que o Vision cita
 * (no SDK vêm do CoreVideo, CoreMedia, ImageIO, CoreImage, AVFoundation e CoreML; o mOS ainda não tem esses módulos
 * Swift, e os objetos são os do libSystem: corevideo.c, cmsamplebuffer, vscode_fwclasses.c) */
typedef int32_t CVReturn;
typedef uint32_t OSType;
typedef struct CF_BRIDGED_TYPE(id) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;
typedef struct CF_BRIDGED_TYPE(id) opaqueCMSampleBuffer *CMSampleBufferRef;

typedef CF_CLOSED_ENUM(uint32_t, CGImagePropertyOrientation) {
    kCGImagePropertyOrientationUp = 1,
    kCGImagePropertyOrientationUpMirrored,
    kCGImagePropertyOrientationDown,
    kCGImagePropertyOrientationDownMirrored,
    kCGImagePropertyOrientationLeftMirrored,
    kCGImagePropertyOrientationRight,
    kCGImagePropertyOrientationRightMirrored,
    kCGImagePropertyOrientationLeft
};

@interface CIImage : NSObject
@end
/* do CoreImage.framework do mOS (userland/frameworks/CoreImage/CoreImage.m), numa categoria para a interface acima
 * continuar igual à do AVFoundation_onda11.h (os módulos clang a fundem); o overlay só manda mensagens */
@interface CIImage (VNMOSOnda14)
@property (readonly) CGRect extent;
- (CIImage *)imageByApplyingTransform:(CGAffineTransform)matrix NS_SWIFT_NAME(transformed(by:));
+ (nullable CIImage *)imageWithBitmapData:(NSData *)data bytesPerRow:(long)bytesPerRow size:(CGSize)size
                                   format:(int)format colorSpace:(nullable id)colorSpace
    NS_SWIFT_NAME(_vnmosImagem(bitmapData:bytesPerRow:size:format:colorSpace:));
@end
@interface AVDepthData : NSObject
@end
/* CoreML: MLModel, MLFeatureProvider, MLFeatureValue e MLMultiArray vêm do módulo do CoreML do mOS (CoreML_mos.h,
 * importado no topo); VNCoreMLModel e VNCoreMLRequest (vision_req2.c) respondem VNErrorUnsupportedRequest ao rodar */

/* as funções C abaixo seguem a regra Create/Get do CoreFoundation (o Swift gerencia os objetos devolvidos) */
#pragma clang arc_cf_code_audited begin
/* CoreVideo do libSystem (corevideo.c) */
extern size_t CVPixelBufferGetWidth(CVPixelBufferRef pixelBuffer);
extern size_t CVPixelBufferGetHeight(CVPixelBufferRef pixelBuffer);
extern size_t CVPixelBufferGetBytesPerRow(CVPixelBufferRef pixelBuffer);
extern OSType CVPixelBufferGetPixelFormatType(CVPixelBufferRef pixelBuffer);
extern CVReturn CVPixelBufferLockBaseAddress(CVPixelBufferRef pixelBuffer, uint64_t lockFlags);
extern CVReturn CVPixelBufferUnlockBaseAddress(CVPixelBufferRef pixelBuffer, uint64_t unlockFlags);
extern void *_Nullable CVPixelBufferGetBaseAddress(CVPixelBufferRef pixelBuffer);
extern CVReturn CVPixelBufferCreate(CFAllocatorRef _Nullable allocator, size_t width, size_t height, OSType pixelFormatType,
                                    CFDictionaryRef _Nullable pixelBufferAttributes,
                                    CVPixelBufferRef _Nullable *_Nonnull pixelBufferOut __attribute__((cf_returns_retained)));
/* CoreMedia do libSystem: o quadro de uma amostra de vídeo */
extern CVImageBufferRef _Nullable CMSampleBufferGetImageBuffer(CMSampleBufferRef sbuf) CF_RETURNS_NOT_RETAINED;

/* CoreGraphics e ImageIO do libSystem que o CoreGraphics.h do mOS não declara (coregraphics.c, appkit.c,
 * imageio_cf.inc), com nomes próprios para não colidir com módulos que um dia os declarem */
extern id _Nullable VNMOSCGDataProviderCreateWithData(void *_Nullable info, const void *data, size_t size,
                                                      void (*_Nullable release)(void *_Nullable info, const void *data, size_t size))
    __asm__("_CGDataProviderCreateWithData") __attribute__((ns_returns_retained));
/* os espaços de cor com a regra Create (+1); o CoreGraphics do mOS os importa como Unmanaged */
extern CGColorSpaceRef VNMOSCGColorSpaceCreateDeviceRGB(void) __asm__("_CGColorSpaceCreateDeviceRGB") CF_RETURNS_RETAINED;
extern CGColorSpaceRef VNMOSCGColorSpaceCreateDeviceGray(void) __asm__("_CGColorSpaceCreateDeviceGray") CF_RETURNS_RETAINED;
extern CGImageRef _Nullable VNMOSCGImageCreate(size_t width, size_t height, size_t bitsPerComponent, size_t bitsPerPixel,
                                               size_t bytesPerRow, CGColorSpaceRef _Nullable space, uint32_t bitmapInfo,
                                               id _Nullable provider, const CGFloat *_Nullable decode, bool shouldInterpolate,
                                               int32_t intent)
    __asm__("_CGImageCreate") CF_RETURNS_RETAINED;
extern CGContextRef _Nullable VNMOSCGBitmapContextCreate(void *_Nullable data, size_t width, size_t height,
                                                         size_t bitsPerComponent, size_t bytesPerRow,
                                                         CGColorSpaceRef _Nullable space, uint32_t bitmapInfo)
    __asm__("_CGBitmapContextCreate") CF_RETURNS_RETAINED;
extern id _Nullable VNMOSCGImageSourceCreateWithData(NSData *data, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateWithData") __attribute__((ns_returns_retained));
extern CGImageRef _Nullable VNMOSCGImageSourceCreateImageAtIndex(id source, size_t index, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateImageAtIndex") CF_RETURNS_RETAINED;

#pragma clang arc_cf_code_audited end

@interface NSData (VNMOSArquivo)
+ (nullable NSData *)dataWithContentsOfFile:(NSString *)path NS_SWIFT_NAME(_vnmosLer(arquivo:));
@end

/* ---------------------------------------------------------------- tipos de string do Vision (só os que aparecem nos
 * nomes mangled das extensões Swift da Apple) */
typedef NSString *VNBarcodeSymbology NS_STRING_ENUM;
typedef NSString *VNHumanBodyPoseObservationJointName NS_STRING_ENUM;
typedef NSString *VNHumanBodyPoseObservationJointsGroupName NS_STRING_ENUM;
typedef NSString *VNHumanHandPoseObservationJointName NS_STRING_ENUM;
typedef NSString *VNHumanHandPoseObservationJointsGroupName NS_STRING_ENUM;
typedef NSString *VNAnimalBodyPoseObservationJointName NS_STRING_ENUM;
typedef NSString *VNAnimalBodyPoseObservationJointsGroupName NS_STRING_ENUM;
typedef NSString *VNHumanBodyPose3DObservationJointName NS_STRING_ENUM;
typedef NSString *VNHumanBodyPose3DObservationJointsGroupName NS_STRING_ENUM;

extern NSString *const VNErrorDomain;

/* ---------------------------------------------------------------- geometria */
@interface VNPoint : NSObject
- (instancetype)initWithX:(double)x y:(double)y NS_SWIFT_NAME(init(x:y:));
@property (readonly) double x;
@property (readonly) double y;
@property (readonly) CGPoint location;
@end
@interface VNDetectedPoint : VNPoint
@property (readonly) float confidence;
@end
@interface VNRecognizedPoint : VNDetectedPoint
@property (readonly, copy) NSString *identifier;
@end
@interface VNPoint3D : NSObject
@property (readonly) simd_float4x4 position;
@end
@interface VNRecognizedPoint3D : VNPoint3D
@property (readonly, copy) NSString *identifier;
@end
@interface VNHumanBodyRecognizedPoint3D : VNRecognizedPoint3D
@property (readonly) simd_float4x4 localPosition;
@property (readonly, copy, nullable) NSString *parentJoint;
@end

@interface VNContour : NSObject
@property (readonly) NSInteger pointCount;
@property (readonly) const simd_float2 *normalizedPoints NS_REFINED_FOR_SWIFT;
@property (readonly) NSInteger childContourCount;
@property (readonly, copy) NSArray *childContours;
@property (readonly) float aspectRatio;
@property (readonly, copy) NSIndexPath *indexPath;
@end

/* ---------------------------------------------------------------- observações */
@interface VNObservation : NSObject
@property (readonly, copy) NSUUID *uuid;
@property (readonly) float confidence;
@property (readonly) CMTimeRange timeRange;
@end
@interface VNDetectedObjectObservation : VNObservation
+ (instancetype)observationWithBoundingBox:(CGRect)boundingBox NS_SWIFT_NAME(init(boundingBox:));
@property (readonly) CGRect boundingBox;
@end
@interface VNRectangleObservation : VNDetectedObjectObservation
+ (instancetype)rectangleObservationWithRequestRevision:(NSUInteger)revision topLeft:(CGPoint)topLeft
                                             bottomLeft:(CGPoint)bottomLeft bottomRight:(CGPoint)bottomRight
                                               topRight:(CGPoint)topRight
    NS_SWIFT_NAME(init(requestRevision:topLeft:bottomLeft:bottomRight:topRight:));
@property (readonly) CGPoint topLeft;
@property (readonly) CGPoint topRight;
@property (readonly) CGPoint bottomRight;
@property (readonly) CGPoint bottomLeft;
@end
/* VNTextObservation: o libSystem não cria (o detector de retângulos de texto não tem classe ObjC), mas o overlay
 * converte a que vier de fora (TextObservation.init(_:)) */
@interface VNTextObservation : VNRectangleObservation
@property (readonly, nullable, copy) NSArray<VNRectangleObservation *> *characterBoxes;
@end
@interface VNFaceLandmarkRegion : NSObject
@property (readonly) NSUInteger pointCount;
@end
@interface VNFaceLandmarkRegion2D : VNFaceLandmarkRegion
@property (readonly, assign) const CGPoint *normalizedPoints NS_REFINED_FOR_SWIFT;
- (const CGPoint *)pointsInImageOfSize:(CGSize)imageSize NS_SWIFT_NAME(_vnmosPontos(naImagem:));
@property (readonly, nullable) NSArray *precisionEstimatesPerPoint NS_REFINED_FOR_SWIFT;
@property (readonly) NSInteger pointsClassification;
@end
@interface VNFaceLandmarks : NSObject
@property (readonly) float confidence;
@end
@interface VNFaceLandmarks2D : VNFaceLandmarks
@property (readonly, nullable) VNFaceLandmarkRegion2D *allPoints;
@property (readonly, nullable) VNFaceLandmarkRegion2D *faceContour;
@property (readonly, nullable) VNFaceLandmarkRegion2D *leftEye;
@property (readonly, nullable) VNFaceLandmarkRegion2D *rightEye;
@property (readonly, nullable) VNFaceLandmarkRegion2D *leftEyebrow;
@property (readonly, nullable) VNFaceLandmarkRegion2D *rightEyebrow;
@property (readonly, nullable) VNFaceLandmarkRegion2D *nose;
@property (readonly, nullable) VNFaceLandmarkRegion2D *noseCrest;
@property (readonly, nullable) VNFaceLandmarkRegion2D *medianLine;
@property (readonly, nullable) VNFaceLandmarkRegion2D *outerLips;
@property (readonly, nullable) VNFaceLandmarkRegion2D *innerLips;
@property (readonly, nullable) VNFaceLandmarkRegion2D *leftPupil;
@property (readonly, nullable) VNFaceLandmarkRegion2D *rightPupil;
@end
@interface VNFaceObservation : VNDetectedObjectObservation
@property (readonly, nullable) VNFaceLandmarks2D *landmarks;
@property (readonly, nullable) NSNumber *roll;
@property (readonly, nullable) NSNumber *yaw;
@property (readonly, nullable) NSNumber *pitch;
@property (readonly, nullable) NSNumber *faceCaptureQuality NS_REFINED_FOR_SWIFT;
@end
@interface VNHumanObservation : VNDetectedObjectObservation
@property (readonly) BOOL upperBodyOnly;
@end
@interface VNClassificationObservation : VNObservation
@property (readonly, copy) NSString *identifier;
@property (readonly) BOOL hasPrecisionRecallCurve;
- (BOOL)hasMinimumRecall:(float)minimumRecall forPrecision:(float)precision NS_SWIFT_NAME(hasMinimumRecall(_:forPrecision:));
- (BOOL)hasMinimumPrecision:(float)minimumPrecision forRecall:(float)recall NS_SWIFT_NAME(hasMinimumPrecision(_:forRecall:));
@end
@interface VNCoreMLFeatureValueObservation : VNObservation
@property (readonly, nullable, copy) MLFeatureValue *featureValue;
@property (readonly, copy) NSString *featureName;
@end
@interface VNRecognizedObjectObservation : VNDetectedObjectObservation
@property (readonly, copy) NSArray *labels;
@end
@interface VNBarcodeObservation : VNRectangleObservation
@property (readonly, copy) VNBarcodeSymbology symbology;
@property (readonly, nullable, copy) NSString *payloadStringValue;
@property (readonly, nullable, copy) NSData *payloadData;
@end
@interface VNRecognizedText : NSObject
@property (readonly, copy) NSString *string;
@property (readonly) float confidence;
- (nullable VNRectangleObservation *)boundingBoxForRange:(NSRange)range error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(_vnmosCaixa(for:error:));
@end
@interface VNRecognizedTextObservation : VNRectangleObservation
- (NSArray *)topCandidates:(NSUInteger)maxCandidateCount NS_SWIFT_NAME(topCandidates(_:));
@end
@interface VNFeaturePrintObservation : VNObservation
@property (readonly) NSInteger elementType;
@property (readonly) NSUInteger elementCount;
@property (readonly, copy) NSData *data;
- (BOOL)computeDistance:(float *)outDistance toFeaturePrintObservation:(VNFeaturePrintObservation *)featurePrint
                  error:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO NS_SWIFT_NAME(computeDistance(_:to:error:));
@end
@interface VNHorizonObservation : VNObservation
@property (readonly) CGAffineTransform transform;
@property (readonly) CGFloat angle;
@end
@interface VNImageAlignmentObservation : VNObservation
@end
@interface VNImageTranslationAlignmentObservation : VNImageAlignmentObservation
@property (readonly) CGAffineTransform alignmentTransform;
@end
@interface VNImageHomographicAlignmentObservation : VNImageAlignmentObservation
@property (readonly) matrix_float3x3 warpTransform;
@end
@interface VNPixelBufferObservation : VNObservation
@property (readonly) CVPixelBufferRef pixelBuffer;
@property (readonly, nullable, copy) NSString *featureName;
@end
@interface VNSaliencyImageObservation : VNPixelBufferObservation
@property (readonly, nullable) NSArray *salientObjects;
@end
@interface VNInstanceMaskObservation : VNObservation
@property (readonly) CVPixelBufferRef instanceMask;
@property (readonly, copy) NSIndexSet *allInstances;
- (nullable CVPixelBufferRef)generateMaskForInstances:(NSIndexSet *)instances error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO CF_RETURNS_RETAINED NS_SWIFT_NAME(generateMask(forInstances:error:));
@end
@interface VNTrajectoryObservation : VNObservation
@property (readonly, copy) NSArray *detectedPoints;
@property (readonly, copy) NSArray *projectedPoints;
@property (readonly) simd_float3 equationCoefficients;
@property (readonly) CGFloat movingAverageRadius;
@end
@interface VNContoursObservation : VNObservation
@property (readonly) NSInteger contourCount;
@property (readonly) NSInteger topLevelContourCount;
@property (readonly) NSArray *topLevelContours;
@end
@interface VNImageAestheticsScoresObservation : VNObservation
@property (readonly) BOOL isUtility;
@property (readonly) float overallScore;
@end
@interface VNRecognizedPointsObservation : VNObservation
@property (readonly, copy) NSArray *availableKeys;
@property (readonly, copy) NSArray *availableGroupKeys;
- (nullable VNRecognizedPoint *)recognizedPointForKey:(NSString *)pointKey error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(recognizedPoint(forKey:error:));
@end
@interface VNHumanBodyPoseObservation : VNRecognizedPointsObservation
@property (readonly, copy) NSArray *availableJointNames;
@property (readonly, copy) NSArray *availableJointsGroupNames;
@end
@interface VNHumanHandPoseObservation : VNRecognizedPointsObservation
@property (readonly, copy) NSArray *availableJointNames;
@property (readonly, copy) NSArray *availableJointsGroupNames;
@property (readonly) NSInteger chirality;
@end
@interface VNAnimalBodyPoseObservation : VNRecognizedPointsObservation
@property (readonly, copy) NSArray *availableJointNames;
@property (readonly, copy) NSArray *availableJointGroupNames;
@end
@interface VNRecognizedPoints3DObservation : VNObservation
@property (readonly, copy) NSArray *availableKeys;
@property (readonly, copy) NSArray *availableGroupKeys;
- (nullable VNRecognizedPoint3D *)recognizedPointForKey:(NSString *)pointKey error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(recognizedPoint3D(forKey:error:));
@end
@interface VNHumanBodyPose3DObservation : VNRecognizedPoints3DObservation
@property (readonly) NSInteger heightEstimation;
@property (readonly) simd_float4x4 cameraOriginMatrix;
@property (readonly) float bodyHeight;
@property (readonly, copy) NSArray *availableJointNames;
@property (readonly, copy) NSArray *availableJointsGroupNames;
- (nullable VNPoint *)pointInImageForJointName:(NSString *)jointName error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(pointInImage(forJointName:error:));
- (nullable NSString *)parentJointNameForJointName:(NSString *)jointName NS_SWIFT_NAME(parentJointName(forJointName:));
- (BOOL)getCameraRelativePosition:(simd_float4x4 *)modelPositionOut forJointName:(NSString *)jointName
                            error:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosPosicaoNaCamera(_:forJointName:error:));
@end

/* ---------------------------------------------------------------- pedidos */
typedef void (^VNRequestCompletionHandler)(id request, NSError *_Nullable error);

/* VNComputeStage (vision_geom.c) */
typedef NSString *VNComputeStage NS_STRING_ENUM;
extern VNComputeStage const VNComputeStageMain;
extern VNComputeStage const VNComputeStagePostProcessing;
@interface VNRequest : NSObject
- (instancetype)init;
- (instancetype)initWithCompletionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(completionHandler:));
@property (readonly, nullable, copy) NSArray *results;
@property (assign) NSUInteger revision;
@property (assign) BOOL usesCPUOnly;
- (void)cancel;
@end
@interface VNImageBasedRequest : VNRequest
@property (assign) CGRect regionOfInterest;
@end
@interface VNDetectFaceRectanglesRequest : VNImageBasedRequest
@end
@interface VNDetectFaceLandmarksRequest : VNImageBasedRequest
@end
@interface VNDetectFaceCaptureQualityRequest : VNImageBasedRequest
@end
@interface VNDetectHumanRectanglesRequest : VNImageBasedRequest
@property (assign) BOOL upperBodyOnly;
@end
@interface VNClassifyImageRequest : VNImageBasedRequest
@end
@interface VNCalculateImageAestheticsScoresRequest : VNImageBasedRequest
@end
@interface VNGenerateImageFeaturePrintRequest : VNImageBasedRequest
@property (assign) NSUInteger imageCropAndScaleOption;
@end
@interface VNGenerateAttentionBasedSaliencyImageRequest : VNImageBasedRequest
@end
@interface VNGenerateObjectnessBasedSaliencyImageRequest : VNImageBasedRequest
@end
@interface VNGenerateForegroundInstanceMaskRequest : VNImageBasedRequest
@end
@interface VNGeneratePersonInstanceMaskRequest : VNImageBasedRequest
@end
@interface VNDetectDocumentSegmentationRequest : VNImageBasedRequest
@end
@interface VNDetectHorizonRequest : VNImageBasedRequest
@end
@interface VNRecognizeAnimalsRequest : VNImageBasedRequest
@end
@interface VNDetectBarcodesRequest : VNImageBasedRequest
@property (copy) NSArray *symbologies;
- (nullable NSArray *)supportedSymbologiesAndReturnError:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(_vnmosSimbologias(_:));
@end
@interface VNDetectRectanglesRequest : VNImageBasedRequest
@property (assign) float minimumAspectRatio;
@property (assign) float maximumAspectRatio;
@property (assign) float quadratureTolerance;
@property (assign) float minimumSize;
@property (assign) float minimumConfidence;
@property (assign) NSUInteger maximumObservations;
@end
@interface VNRecognizeTextRequest : VNImageBasedRequest
@property (copy) NSArray *recognitionLanguages;
@property (copy) NSArray *customWords;
@property (assign) NSInteger recognitionLevel;
@property (assign) BOOL usesLanguageCorrection;
@property (assign) float minimumTextHeight;
- (nullable NSArray *)supportedRecognitionLanguagesAndReturnError:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(_vnmosIdiomas(_:));
@end
@interface VNDetectContoursRequest : VNImageBasedRequest
@property (assign) float contrastAdjustment;
@property (assign) BOOL detectsDarkOnLight;
@property (assign) NSUInteger maximumImageDimension;
@end
@interface VNDetectHumanBodyPoseRequest : VNImageBasedRequest
- (nullable NSArray *)supportedJointNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosArticulacoes(_:));
- (nullable NSArray *)supportedJointsGroupNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosGrupos(_:));
@end
@interface VNDetectHumanHandPoseRequest : VNImageBasedRequest
@property (assign) NSUInteger maximumHandCount;
- (nullable NSArray *)supportedJointNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosArticulacoes(_:));
- (nullable NSArray *)supportedJointsGroupNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosGrupos(_:));
@end
@interface VNDetectAnimalBodyPoseRequest : VNImageBasedRequest
- (nullable NSArray *)supportedJointNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosArticulacoes(_:));
- (nullable NSArray *)supportedJointsGroupNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosGrupos(_:));
@end

@interface VNCoreMLModel : NSObject
+ (nullable instancetype)modelForMLModel:(MLModel *)model error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(_vnmosModelo(for:error:));
@property (copy) NSString *inputImageFeatureName;
@property (nullable, strong) id<MLFeatureProvider> featureProvider;
@end
@interface VNCoreMLRequest : VNImageBasedRequest
- (instancetype)initWithModel:(VNCoreMLModel *)model NS_SWIFT_NAME(init(model:));
- (instancetype)initWithModel:(VNCoreMLModel *)model completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(model:completionHandler:));
@property (assign) NSUInteger imageCropAndScaleOption;
@end

@interface VNStatefulRequest : VNImageBasedRequest
- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing
                           completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(frameAnalysisSpacing:completionHandler:));
@property (readonly) NSInteger minimumLatencyFrameCount;
@property (readonly) CMTime frameAnalysisSpacing;
@end
@interface VNDetectHumanBodyPose3DRequest : VNStatefulRequest
- (nullable NSArray *)supportedJointNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosArticulacoes(_:));
- (nullable NSArray *)supportedJointsGroupNamesAndReturnError:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO
    NS_SWIFT_NAME(_vnmosGrupos(_:));
@end
@interface VNTrackOpticalFlowRequest : VNStatefulRequest
@property (assign) NSInteger computationAccuracy;
@property (assign) OSType outputPixelFormat;
@property (assign) BOOL keepNetworkOutput;
@end
@interface VNTrackTranslationalImageRegistrationRequest : VNStatefulRequest
@end
@interface VNTrackHomographicImageRegistrationRequest : VNStatefulRequest
@end
@interface VNDetectTrajectoriesRequest : VNStatefulRequest
- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing trajectoryLength:(NSInteger)trajectoryLength
                           completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(frameAnalysisSpacing:trajectoryLength:completionHandler:));
@property (readonly) NSInteger trajectoryLength;
@property (assign) float objectMinimumNormalizedRadius;
@property (assign) float objectMaximumNormalizedRadius;
@property (assign) CMTime targetFrameTime;
@end

@interface VNTargetedImageRequest : VNImageBasedRequest
- (instancetype)initWithTargetedCGImage:(CGImageRef)cgImage options:(NSDictionary *)options
    NS_SWIFT_NAME(init(targetedCGImage:options:));
- (instancetype)initWithTargetedCVPixelBuffer:(CVPixelBufferRef)pixelBuffer options:(NSDictionary *)options
    NS_SWIFT_NAME(init(targetedCVPixelBuffer:options:));
- (instancetype)initWithTargetedCGImage:(CGImageRef)cgImage options:(NSDictionary *)options
                      completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(targetedCGImage:options:completionHandler:));
- (instancetype)initWithTargetedCVPixelBuffer:(CVPixelBufferRef)pixelBuffer options:(NSDictionary *)options
                            completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(targetedCVPixelBuffer:options:completionHandler:));
@end
@interface VNImageRegistrationRequest : VNTargetedImageRequest
@end
@interface VNTranslationalImageRegistrationRequest : VNImageRegistrationRequest
@end
@interface VNHomographicImageRegistrationRequest : VNImageRegistrationRequest
@end
@interface VNGenerateOpticalFlowRequest : VNTargetedImageRequest
@property (assign) NSInteger computationAccuracy;
@property (assign) OSType outputPixelFormat;
@end

@interface VNTrackingRequest : VNImageBasedRequest
@property (strong) VNDetectedObjectObservation *inputObservation;
@property (assign) NSInteger trackingLevel;
@property (assign, getter=isLastFrame) BOOL lastFrame;
@end
@interface VNTrackObjectRequest : VNTrackingRequest
- (instancetype)initWithDetectedObjectObservation:(VNDetectedObjectObservation *)observation
    NS_SWIFT_NAME(init(detectedObjectObservation:));
- (instancetype)initWithDetectedObjectObservation:(VNDetectedObjectObservation *)observation
                                completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(detectedObjectObservation:completionHandler:));
@end
@interface VNTrackRectangleRequest : VNTrackingRequest
- (instancetype)initWithRectangleObservation:(VNRectangleObservation *)observation
    NS_SWIFT_NAME(init(rectangleObservation:));
- (instancetype)initWithRectangleObservation:(VNRectangleObservation *)observation
                           completionHandler:(nullable VNRequestCompletionHandler)completionHandler
    NS_SWIFT_NAME(init(rectangleObservation:completionHandler:));
@end

/* ---------------------------------------------------------------- quem executa */
@interface VNImageRequestHandler : NSObject
- (instancetype)initWithCGImage:(CGImageRef)image orientation:(CGImagePropertyOrientation)orientation
                        options:(NSDictionary *)options NS_SWIFT_NAME(init(cgImage:orientation:options:));
- (instancetype)initWithCVPixelBuffer:(CVPixelBufferRef)pixelBuffer orientation:(CGImagePropertyOrientation)orientation
                              options:(NSDictionary *)options NS_SWIFT_NAME(init(cvPixelBuffer:orientation:options:));
- (instancetype)initWithCMSampleBuffer:(CMSampleBufferRef)sampleBuffer orientation:(CGImagePropertyOrientation)orientation
                               options:(NSDictionary *)options NS_SWIFT_NAME(init(cmSampleBuffer:orientation:options:));
- (instancetype)initWithData:(NSData *)imageData orientation:(CGImagePropertyOrientation)orientation
                     options:(NSDictionary *)options NS_SWIFT_NAME(init(data:orientation:options:));
- (instancetype)initWithURL:(NSURL *)imageURL orientation:(CGImagePropertyOrientation)orientation
                    options:(NSDictionary *)options NS_SWIFT_NAME(init(url:orientation:options:));
- (instancetype)initWithCIImage:(CIImage *)image options:(NSDictionary *)options NS_SWIFT_NAME(init(ciImage:options:));
- (BOOL)performRequests:(NSArray *)requests error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(perform(_:error:));
@end

@interface VNVideoProcessorCadence : NSObject
@end
@interface VNVideoProcessorFrameRateCadence : VNVideoProcessorCadence
- (instancetype)initWithFrameRate:(NSInteger)frameRate NS_SWIFT_NAME(init(frameRate:));
@end
@interface VNVideoProcessorTimeIntervalCadence : VNVideoProcessorCadence
- (instancetype)initWithTimeInterval:(double)timeInterval NS_SWIFT_NAME(init(timeInterval:));
@end
@interface VNVideoProcessorRequestProcessingOptions : NSObject
- (instancetype)init;
@property (nullable, strong) VNVideoProcessorCadence *cadence;
@end
@interface VNVideoProcessor : NSObject
- (instancetype)initWithURL:(NSURL *)videoURL NS_SWIFT_NAME(init(url:));
- (BOOL)addRequest:(VNRequest *)request processingOptions:(VNVideoProcessorRequestProcessingOptions *)processingOptions
             error:(NSError *_Nullable *_Nullable)error VNMOS_SEMERRO NS_SWIFT_NAME(add(_:processingOptions:error:));
- (BOOL)removeRequest:(VNRequest *)request error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(remove(_:error:));
- (BOOL)analyzeTimeRange:(CMTimeRange)timeRange error:(NSError *_Nullable *_Nullable)error
    VNMOS_SEMERRO NS_SWIFT_NAME(analyze(_:error:));
- (void)cancel;
@end

NS_ASSUME_NONNULL_END
