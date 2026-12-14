/*
 * mOS — onda 11 da cobertura do SDK: o resto da parte ObjC do AVFoundation que o overlay Swift
 * (../AVFoundationOnda11*.swift) usa, com os nomes e os seletores da Apple. AVFoundation_mos.h inclui este arquivo.
 * As classes são as do libSystem do mOS (avfaudio.c, avmetadata.c, avcomposition.c, avvideocomp.c, avimagegen.c,
 * avexport_objc.c, avwriter.c, avcapture.c). Os seletores que o libSystem ainda não tem o overlay só chama depois de
 * -respondsToSelector:; as classes que o libSystem não define (AVMovie, AVFragmentedAsset, AVAssetTrackGroup,
 * AVMediaSelection, AVAssetVariant...) entram só como tipo, para os nomes mangled saírem iguais aos do SDK.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreMedia_mos.h>
#include <objc/runtime.h>

NS_ASSUME_NONNULL_BEGIN

#define AVMOS_STR_EXT __attribute__((swift_wrapper(struct)))
#define AVMOS_STR_ENUM __attribute__((swift_wrapper(enum)))

/* ---------------------------------------------------------------- os tipos-string do SDK (AVMediaFormat.h,
 * AVMetadataFormat.h, AVAssetTrack.h, AVVideoComposition.h, AVAssetExportSession.h) */
typedef NSString *AVMediaType AVMOS_STR_EXT;
typedef NSString *AVMediaCharacteristic AVMOS_STR_EXT;
typedef NSString *AVFileType AVMOS_STR_EXT;
typedef NSString *AVMetadataFormat AVMOS_STR_ENUM;
typedef NSString *AVMetadataKey AVMOS_STR_EXT;
typedef NSString *AVMetadataKeySpace AVMOS_STR_EXT;
typedef NSString *AVMetadataIdentifier AVMOS_STR_EXT;
typedef NSString *AVMetadataExtraAttributeKey AVMOS_STR_EXT;
typedef NSString *AVTrackAssociationType AVMOS_STR_ENUM NS_SWIFT_NAME(AVAssetTrack.AssociationType);
typedef NSString *AVVideoCompositionPerFrameHDRDisplayMetadataPolicy AVMOS_STR_ENUM
    NS_SWIFT_NAME(AVVideoComposition.PerFrameHDRDisplayMetadataPolicy);
typedef NSString *AVAssetExportSessionResumptionFailureReason AVMOS_STR_EXT
    NS_SWIFT_NAME(AVAssetExportSession.ResumptionFailureReason);

/* ---------------------------------------------------------------- AVError (AVError.h): o domínio e os códigos;
 * o Swift sintetiza a struct AVError (So7AVErrorLeV) com o Code */
extern NSString *const AVFoundationErrorDomain;
typedef enum __attribute__((ns_error_domain(AVFoundationErrorDomain))) __attribute__((enum_extensibility(open))) AVError : NSInteger AVError;
enum AVError : NSInteger {
    AVErrorUnknown = -11800,
    AVErrorOutOfMemory = -11801,
    AVErrorSessionNotRunning = -11803,
    AVErrorDeviceAlreadyUsedByAnotherSession = -11804,
    AVErrorNoDataCaptured = -11805,
    AVErrorSessionConfigurationChanged = -11806,
    AVErrorDiskFull = -11807,
    AVErrorDeviceWasDisconnected = -11808,
    AVErrorMediaChanged = -11809,
    AVErrorMaximumDurationReached = -11810,
    AVErrorMaximumFileSizeReached = -11811,
    AVErrorMediaDiscontinuity = -11812,
    AVErrorMaximumNumberOfSamplesForFileFormatReached = -11813,
    AVErrorDeviceNotConnected = -11814,
    AVErrorDeviceInUseByAnotherApplication = -11815,
    AVErrorDeviceLockedForConfigurationByAnotherProcess = -11817,
    AVErrorExportFailed = -11820,
    AVErrorDecodeFailed = -11821,
    AVErrorInvalidSourceMedia = -11822,
    AVErrorFileAlreadyExists = -11823,
    AVErrorCompositionTrackSegmentsNotContiguous = -11824,
    AVErrorInvalidCompositionTrackSegmentDuration = -11825,
    AVErrorInvalidCompositionTrackSegmentSourceStartTime = -11826,
    AVErrorInvalidCompositionTrackSegmentSourceDuration = -11827,
    AVErrorFileFormatNotRecognized = -11828,
    AVErrorFileFailedToParse = -11829,
    AVErrorMaximumStillImageCaptureRequestsExceeded = -11830,
    AVErrorContentIsProtected = -11831,
    AVErrorNoImageAtTime = -11832,
    AVErrorDecoderNotFound = -11833,
    AVErrorEncoderNotFound = -11834,
    AVErrorContentIsNotAuthorized = -11835,
    AVErrorApplicationIsNotAuthorized = -11836,
    AVErrorOperationNotSupportedForAsset = -11838,
    AVErrorDecoderTemporarilyUnavailable = -11839,
    AVErrorEncoderTemporarilyUnavailable = -11840,
    AVErrorInvalidVideoComposition = -11841,
    AVErrorReferenceForbiddenByReferencePolicy = -11842,
    AVErrorInvalidOutputURLPathExtension = -11843,
    AVErrorScreenCaptureFailed = -11844,
    AVErrorDisplayWasDisabled = -11845,
    AVErrorTorchLevelUnavailable = -11846,
    AVErrorIncompatibleAsset = -11848,
    AVErrorFailedToLoadMediaData = -11849,
    AVErrorServerIncorrectlyConfigured = -11850,
    AVErrorApplicationIsNotAuthorizedToUseDevice = -11852,
    AVErrorFailedToParse = -11853,
    AVErrorFileTypeDoesNotSupportSampleReferences = -11854,
    AVErrorUndecodableMediaData = -11855,
    AVErrorAirPlayControllerRequiresInternet = -11856,
    AVErrorAirPlayReceiverRequiresInternet = -11857,
    AVErrorVideoCompositorFailed = -11858,
    AVErrorCreateContentKeyRequestFailed = -11860,
    AVErrorUnsupportedOutputSettings = -11861,
    AVErrorOperationNotAllowed = -11862,
    AVErrorContentIsUnavailable = -11863,
    AVErrorFormatUnsupported = -11864,
    AVErrorMalformedDepth = -11865,
    AVErrorContentNotUpdated = -11866,
    AVErrorNoLongerPlayable = -11867,
    AVErrorNoCompatibleAlternatesForExternalDisplay = -11868,
    AVErrorNoSourceTrack = -11869,
    AVErrorExternalPlaybackNotSupportedForAsset = -11870,
    AVErrorOperationNotSupportedForPreset = -11871,
    AVErrorSessionHardwareCostOverage = -11872,
    AVErrorUnsupportedDeviceActiveFormat = -11873,
    AVErrorIncorrectlyConfigured = -11875,
    AVErrorSegmentStartedWithNonSyncSample = -11876,
    AVErrorRosettaNotInstalled = -11877,
    AVErrorOperationCancelled = -11878,
    AVErrorContentKeyRequestCancelled = -11879,
    AVErrorInvalidSampleCursor = -11880,
    AVErrorFailedToLoadSampleData = -11881,
    AVErrorAirPlayReceiverTemporarilyUnavailable = -11882,
    AVErrorEncodeFailed = -11883,
    AVErrorSandboxExtensionDenied = -11884,
    AVErrorToneMappingFailed = -11885,
    AVErrorMediaExtensionDisabled = -11886,
    AVErrorMediaExtensionConflict = -11887,
};

/* ---------------------------------------------------------------- tipos de outros frameworks (CoreImage,
 * QuartzCore) que só entram nas assinaturas; CIImage igual ao Vision_mos.h, para os módulos se fundirem */
@interface CIImage : NSObject
@end
@interface CIContext : NSObject
@end
@interface CALayer : NSObject
@end

/* ---------------------------------------------------------------- NSValue com CMTime/CMTimeRange/CMTimeMapping:
 * o NSValue do libSystem (coreanimation.c) guarda bytes com o @encode da Apple */
@interface NSValue (AVMOSOnda11)
+ (NSValue *)valueWithBytes:(const void *)value objCType:(const char *)type;
- (void)getValue:(void *)value size:(NSUInteger)size;
@property (readonly) const char *objCType NS_RETURNS_INNER_POINTER;
@end

/* ---------------------------------------------------------------- AVMetadataItem (avmetadata.c)
 * A definição da classe é a mesma, token por token, do ImmersiveMediaSupport_mos.h (que inclui o AVFoundation_mos.h e
 * declara as dele): o clang só junta as duas se forem iguais. O resto vai em categoria. */
@interface AVMetadataItem : NSObject
@property (nonatomic, readonly, copy, nullable) NSString *identifier;
@property (nonatomic, readonly, copy, nullable) id<NSObject, NSCopying> value;
@property (nonatomic, readonly, copy, nullable) NSString *dataType;
@property (nonatomic, readonly) CMTime time;
@property (nonatomic, readonly) CMTime duration;
@end

@interface AVMetadataItem (AVMOSOnda11) <AVAsynchronousKeyValueLoading, NSCopying>
@property (nonatomic, readonly, copy, nullable) AVMetadataKey commonKey;
@property (nonatomic, readonly, copy, nullable) NSString *stringValue;
@property (nonatomic, readonly, copy, nullable) NSNumber *numberValue;
@property (nonatomic, readonly, copy, nullable) NSDate *dateValue;
@property (nonatomic, readonly, copy, nullable) NSData *dataValue;
@property (nonatomic, readonly, copy, nullable) NSDictionary<AVMetadataExtraAttributeKey, id> *extraAttributes;
@end
@interface AVTimedMetadataGroup : NSObject
@property (nonatomic, readonly) CMTimeRange timeRange;
@property (nonatomic, readonly, copy) NSArray<AVMetadataItem *> *items;
@end

/* ---------------------------------------------------------------- AVAsset e AVAssetTrack: o que o libSystem tem e
 * o resto das propriedades do SDK (só depois de -respondsToSelector:) */
@class AVAssetTrackGroup, AVMediaSelection, AVAssetVariant, AVAssetTrackSegment;
@interface AVAsset (AVMOSOnda11)
@property (nonatomic, readonly) float preferredRate;
@property (nonatomic, readonly) float preferredVolume;
@property (nonatomic, readonly) CGAffineTransform preferredTransform;
@property (nonatomic, readonly) CMTime minimumTimeOffsetFromLive;
@property (nonatomic, readonly) BOOL providesPreciseDurationAndTiming;
@property (nonatomic, readonly) NSArray *trackGroups;
@property (nonatomic, readonly, nullable) AVMetadataItem *creationDate;
@property (nonatomic, readonly, nullable) NSString *lyrics;
@property (nonatomic, readonly) NSArray<AVMetadataItem *> *commonMetadata;
@property (nonatomic, readonly) NSArray<AVMetadataItem *> *metadata;
@property (nonatomic, readonly) NSArray<AVMetadataFormat> *availableMetadataFormats;
@property (nonatomic, readonly) NSArray<NSLocale *> *availableChapterLocales;
@property (nonatomic, readonly) NSArray<AVMediaCharacteristic> *availableMediaCharacteristicsWithMediaSelectionOptions;
@property (nonatomic, readonly) NSArray *allMediaSelections;
@property (nonatomic, readonly) BOOL hasProtectedContent;
@property (nonatomic, readonly) BOOL canContainFragments;
@property (nonatomic, readonly) BOOL containsFragments;
@property (nonatomic, readonly) CMTime overallDurationHint;
@property (nonatomic, readonly, getter=isExportable) BOOL exportable;
@property (nonatomic, readonly, getter=isReadable) BOOL readable;
@property (nonatomic, readonly, getter=isComposable) BOOL composable;
@property (nonatomic, readonly, getter=isCompatibleWithSavedPhotosAlbum) BOOL compatibleWithSavedPhotosAlbum;
@property (nonatomic, readonly, getter=isCompatibleWithAirPlayVideo) BOOL compatibleWithAirPlayVideo;
- (NSArray<AVAssetTrack *> *)tracksWithMediaType:(AVMediaType)mediaType;
- (NSArray<AVTimedMetadataGroup *> *)chapterMetadataGroupsWithTitleLocale:(NSLocale *)locale
                                           containingItemsWithCommonKeys:(nullable NSArray<AVMetadataKey> *)commonKeys;
@end

/* igual, token por token, à do ImmersiveMediaSupport_mos.h (ver o AVMetadataItem acima) */
@interface AVURLAsset : AVAsset
+ (instancetype)URLAssetWithURL:(NSURL *)URL options:(nullable NSDictionary<NSString *, id> *)options;
@property (nonatomic, readonly, copy) NSURL *URL;
@end
@interface AVURLAsset (AVMOSOnda11)
@property (nonatomic, readonly, nullable) NSURL *sidecarURL;
@property (nonatomic, readonly) NSArray *variants;
@end

@interface AVAssetTrack (AVMOSOnda11)
@property (nonatomic, readonly) AVMediaType mediaType;
@property (nonatomic, readonly) CMPersistentTrackID trackID;
@property (nonatomic, readonly, getter=isSelfContained) BOOL selfContained;
@property (nonatomic, readonly) long long totalSampleDataLength;
@property (nonatomic, readonly) NSArray<AVMediaCharacteristic> *mediaCharacteristics;
@property (nonatomic, readonly) float estimatedDataRate;
@property (nonatomic, readonly, nullable) NSString *languageCode;
@property (nonatomic, readonly, nullable) NSString *extendedLanguageTag;
@property (nonatomic, readonly) float preferredVolume;
@property (nonatomic, readonly) BOOL hasAudioSampleDependencies;
@property (nonatomic, readonly) CMTime minFrameDuration;
@property (nonatomic, readonly) BOOL requiresFrameReordering;
@property (nonatomic, readonly) NSArray *segments;
@property (nonatomic, readonly) NSArray<AVMetadataItem *> *commonMetadata;
@property (nonatomic, readonly) NSArray<AVMetadataItem *> *metadata;
@property (nonatomic, readonly) NSArray<AVMetadataFormat> *availableMetadataFormats;
@property (nonatomic, readonly) NSArray<AVTrackAssociationType> *availableTrackAssociationTypes;
@property (nonatomic, readonly) BOOL canProvideSampleCursors;
@end

/* as classes do SDK que o libSystem não define: só tipos (ver o comentário do topo) */
@interface AVAssetTrackGroup : NSObject
@end
@interface AVMediaSelection : NSObject
@end
@interface AVAssetVariant : NSObject
@end
@interface AVAssetTrackSegment : NSObject
@end
@interface AVComposition : AVAsset
@end
@interface AVMutableComposition : AVComposition
- (BOOL)insertTimeRange:(CMTimeRange)timeRange ofAsset:(AVAsset *)asset atTime:(CMTime)startTime
                  error:(NSError *_Nullable *_Nullable)outError;
@end
@interface AVCompositionTrack : AVAssetTrack
@end
@interface AVMutableCompositionTrack : AVCompositionTrack
@end
@interface AVMovie : AVAsset
@end
@interface AVMutableMovie : AVMovie
@end
@interface AVFragmentedAsset : AVURLAsset
@end
@interface AVFragmentedMovie : AVMovie
@end
@interface AVMovieTrack : AVAssetTrack
@end
@interface AVMutableMovieTrack : AVMovieTrack
@end
@interface AVFragmentedAssetTrack : AVAssetTrack
@end
@interface AVFragmentedMovieTrack : AVMovieTrack
@end

/* ---------------------------------------------------------------- AVPlayerItem (avfaudio.c) */
@interface AVPlayerItem : NSObject
- (instancetype)initWithAsset:(AVAsset *)asset;
@property (nonatomic, readonly) AVAsset *asset;
- (void)seekToDate:(NSDate *)date completionHandler:(void (^_Nullable)(BOOL finished))completionHandler;
@end

/* ---------------------------------------------------------------- AVAssetImageGenerator (avimagegen.c) */
typedef NS_ENUM(NSInteger, AVAssetImageGeneratorResult) {
    AVAssetImageGeneratorSucceeded = 0,
    AVAssetImageGeneratorFailed = 1,
    AVAssetImageGeneratorCancelled = 2,
};
typedef void (^AVAssetImageGeneratorCompletionHandler)(CMTime requestedTime, CGImageRef _Nullable image, CMTime actualTime,
                                                       AVAssetImageGeneratorResult result, NSError *_Nullable error);
@interface AVAssetImageGenerator : NSObject
- (instancetype)initWithAsset:(AVAsset *)asset;
- (void)generateCGImageAsynchronouslyForTime:(CMTime)requestedTime
                           completionHandler:(void (^)(CGImageRef _Nullable image, CMTime actualTime, NSError *_Nullable error))handler;
- (void)generateCGImagesAsynchronouslyForTimes:(NSArray<NSValue *> *)requestedTimes
                             completionHandler:(AVAssetImageGeneratorCompletionHandler)handler;
- (void)cancelAllCGImageGeneration;
@end

/* ---------------------------------------------------------------- AVAssetExportSession (avexport_objc.c) */
typedef NS_ENUM(NSInteger, AVAssetExportSessionStatus) {
    AVAssetExportSessionStatusUnknown = 0,
    AVAssetExportSessionStatusWaiting = 1,
    AVAssetExportSessionStatusExporting = 2,
    AVAssetExportSessionStatusCompleted = 3,
    AVAssetExportSessionStatusFailed = 4,
    AVAssetExportSessionStatusCancelled = 5,
};
@interface AVAssetExportSession : NSObject
@property (nonatomic, copy, nullable) NSURL *outputURL;
@property (nonatomic, copy, nullable) AVFileType outputFileType;
@property (nonatomic, readonly) AVAssetExportSessionStatus status;
@property (nonatomic, readonly, nullable) NSError *error;
@property (nonatomic, readonly) float progress;
@property (nonatomic, copy, nullable) NSURL *directoryForTemporaryFiles;
- (void)exportAsynchronouslyWithCompletionHandler:(void (^)(void))handler;
- (void)cancelExport;
@end

/* ---------------------------------------------------------------- AVAssetReader / AVAssetWriter (avfaudio.c,
 * avwriter.c) */
typedef NS_ENUM(NSInteger, AVAssetReaderStatus) {
    AVAssetReaderStatusUnknown = 0, AVAssetReaderStatusReading, AVAssetReaderStatusCompleted,
    AVAssetReaderStatusFailed, AVAssetReaderStatusCancelled,
};
@interface AVAssetReader : NSObject
- (BOOL)startReading;
@property (nonatomic, readonly) AVAssetReaderStatus status;
@property (nonatomic, readonly, nullable) NSError *error;
@end
typedef NS_ENUM(NSInteger, AVAssetWriterStatus) {
    AVAssetWriterStatusUnknown = 0, AVAssetWriterStatusWriting, AVAssetWriterStatusCompleted,
    AVAssetWriterStatusFailed, AVAssetWriterStatusCancelled,
};
@interface AVAssetWriter : NSObject
- (BOOL)startWriting;
@property (nonatomic, readonly) AVAssetWriterStatus status;
@property (nonatomic, readonly, nullable) NSError *error;
@end

/* ---------------------------------------------------------------- composição de vídeo (avvideocomp.c) */
NS_SWIFT_NAME(AVVideoCompositionInstructionProtocol)
@protocol AVVideoCompositionInstruction <NSObject>
@property (nonatomic, readonly) CMTimeRange timeRange;
@property (nonatomic, readonly) BOOL enablePostProcessing;
@end
@protocol AVVideoCompositing <NSObject>
@end
@interface AVVideoCompositionCoreAnimationTool : NSObject
+ (instancetype)videoCompositionCoreAnimationToolWithPostProcessingAsVideoLayers:(NSArray<CALayer *> *)videoLayers
                                                                         inLayer:(CALayer *)animationLayer;
@end
@interface AVVideoCompositionLayerInstruction : NSObject <NSCopying>
@property (nonatomic, readonly) CMPersistentTrackID trackID;
- (BOOL)getTransformRampForTime:(CMTime)time startTransform:(nullable CGAffineTransform *)startTransform
                   endTransform:(nullable CGAffineTransform *)endTransform timeRange:(nullable CMTimeRange *)timeRange;
- (BOOL)getOpacityRampForTime:(CMTime)time startOpacity:(nullable float *)startOpacity
                   endOpacity:(nullable float *)endOpacity timeRange:(nullable CMTimeRange *)timeRange;
- (BOOL)getCropRectangleRampForTime:(CMTime)time startCropRectangle:(nullable CGRect *)startCropRectangle
                   endCropRectangle:(nullable CGRect *)endCropRectangle timeRange:(nullable CMTimeRange *)timeRange;
@end
@interface AVMutableVideoCompositionLayerInstruction : AVVideoCompositionLayerInstruction
@property (nonatomic, assign) CMPersistentTrackID trackID;
- (void)setTransform:(CGAffineTransform)transform atTime:(CMTime)time;
- (void)setTransformRampFromStartTransform:(CGAffineTransform)startTransform toEndTransform:(CGAffineTransform)endTransform
                                 timeRange:(CMTimeRange)timeRange;
- (void)setOpacity:(float)opacity atTime:(CMTime)time;
- (void)setOpacityRampFromStartOpacity:(float)startOpacity toEndOpacity:(float)endOpacity timeRange:(CMTimeRange)timeRange;
- (void)setCropRectangle:(CGRect)cropRectangle atTime:(CMTime)time;
- (void)setCropRectangleRampFromStartCropRectangle:(CGRect)startCropRectangle toEndCropRectangle:(CGRect)endCropRectangle
                                         timeRange:(CMTimeRange)timeRange;
@end
@interface AVVideoCompositionInstruction : NSObject <AVVideoCompositionInstruction, NSCopying>
@property (nonatomic, readonly) CMTimeRange timeRange;
@property (nonatomic, readonly, nullable) CGColorRef backgroundColor;
@property (nonatomic, readonly, copy) NSArray<AVVideoCompositionLayerInstruction *> *layerInstructions;
@property (nonatomic, readonly) BOOL enablePostProcessing;
@end
@interface AVMutableVideoCompositionInstruction : AVVideoCompositionInstruction
@property (nonatomic, assign) CMTimeRange timeRange;
@property (nonatomic, retain, nullable) __attribute__((NSObject)) CGColorRef backgroundColor;
@property (nonatomic, copy) NSArray<AVVideoCompositionLayerInstruction *> *layerInstructions;
@property (nonatomic, assign) BOOL enablePostProcessing;
@end
@interface AVVideoComposition : NSObject <NSCopying>
+ (instancetype)videoCompositionWithPropertiesOfAsset:(AVAsset *)asset;
@property (nonatomic, readonly, nullable) Class<AVVideoCompositing> customVideoCompositorClass;
@property (nonatomic, readonly) CMTime frameDuration;
@property (nonatomic, readonly) CMPersistentTrackID sourceTrackIDForFrameTiming;
@property (nonatomic, readonly) CGSize renderSize;
@property (nonatomic, readonly) float renderScale;
@property (nonatomic, readonly, copy) NSArray<id<AVVideoCompositionInstruction>> *instructions;
@property (nonatomic, readonly, retain, nullable) AVVideoCompositionCoreAnimationTool *animationTool;
@property (nonatomic, readonly, nullable) NSString *colorPrimaries;
@property (nonatomic, readonly, nullable) NSString *colorYCbCrMatrix;
@property (nonatomic, readonly, nullable) NSString *colorTransferFunction;
@end
@interface AVMutableVideoComposition : AVVideoComposition
@property (nonatomic, retain, nullable) Class<AVVideoCompositing> customVideoCompositorClass;
@property (nonatomic, assign) CMTime frameDuration;
@property (nonatomic, assign) CMPersistentTrackID sourceTrackIDForFrameTiming;
@property (nonatomic, assign) CGSize renderSize;
@property (nonatomic, assign) float renderScale;
@property (nonatomic, copy) NSArray<id<AVVideoCompositionInstruction>> *instructions;
@property (nonatomic, retain, nullable) AVVideoCompositionCoreAnimationTool *animationTool;
@property (nonatomic, copy, nullable) NSString *colorPrimaries;
@property (nonatomic, copy, nullable) NSString *colorYCbCrMatrix;
@property (nonatomic, copy, nullable) NSString *colorTransferFunction;
@end

/* ---------------------------------------------------------------- captura (avcapture.c) */
@interface AVCaptureDevice : NSObject
@end
typedef NS_ENUM(NSInteger, AVCaptureFlashMode) {
    AVCaptureFlashModeOff = 0, AVCaptureFlashModeOn = 1, AVCaptureFlashModeAuto = 2,
} NS_SWIFT_NAME(AVCaptureDevice.FlashMode);
typedef NS_ENUM(NSInteger, AVCaptureColorSpace) {
    AVCaptureColorSpace_sRGB = 0, AVCaptureColorSpace_P3_D65 = 1, AVCaptureColorSpace_HLG_BT2020 = 2,
    AVCaptureColorSpace_AppleLog = 3, AVCaptureColorSpace_AppleLog2 = 4,
};
NS_SWIFT_NAME(AVCaptureDevice.Format)
@interface AVCaptureDeviceFormat : NSObject
@property (nonatomic, readonly) NSArray<NSNumber *> *supportedColorSpaces NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSValue *> *supportedMaxPhotoDimensions NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *secondaryNativeResolutionZoomFactors NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *supportedVideoZoomFactorsForDepthDataDelivery NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray *supportedVideoZoomRangesForDepthDataDelivery NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) id systemRecommendedVideoZoomRange NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) id systemRecommendedExposureBiasRange NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *recommendedLensApertureStops NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) CMVideoDimensions highResolutionStillImageDimensions;
@end
@interface AVCaptureOutput : NSObject
@end
@interface AVCaptureVideoDataOutput : AVCaptureOutput
@property (nonatomic, readonly) NSArray<NSNumber *> *availableVideoCVPixelFormatTypes NS_REFINED_FOR_SWIFT;
@end
@interface AVCapturePhotoOutput : AVCaptureOutput
@property (nonatomic, readonly) NSArray<NSNumber *> *supportedFlashModes NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *availablePhotoPixelFormatTypes NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSArray<NSNumber *> *availableRawPhotoPixelFormatTypes NS_REFINED_FOR_SWIFT;
- (NSArray<NSNumber *> *)supportedPhotoPixelFormatTypesForFileType:(AVFileType)fileType NS_REFINED_FOR_SWIFT;
- (NSArray<NSNumber *> *)supportedRawPhotoPixelFormatTypesForFileType:(AVFileType)fileType NS_REFINED_FOR_SWIFT;
@end
@interface AVCapturePhotoSettings : NSObject
@property (nonatomic, readonly) NSArray<NSNumber *> *availablePreviewPhotoPixelFormatTypes NS_REFINED_FOR_SWIFT;
@end
@interface AVCapturePhoto : NSObject
- (nullable CGImageRef)CGImageRepresentation NS_REFINED_FOR_SWIFT;
- (nullable CGImageRef)previewCGImageRepresentation NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) CVPixelBufferRef pixelBuffer;
@end

NS_ASSUME_NONNULL_END
