/*
 * mOS — a parte C/ObjC que o overlay Swift do Cinematic (../CinematicOnda13*.swift) cita, com os nomes e os valores dos
 * headers públicos do SDK (CNDetection.h, CNAssetInfo.h, CNRenderingSession.h, CNSpatialAudio.h, CNCinematicError.h).
 * As classes ObjC do framework (CNScript, CNAssetInfo...) são NS_REFINED_FOR_SWIFT no SDK: o Swift vê as classes do
 * overlay, e por isso elas não entram aqui. O domínio de erro é o de userland/libsystem/cinematic_consts_sdk.c.
 * Do AVFoundation entram só os seletores que o libSystem tem (avcomposition.c, avaudiomix.c) e o overlay usa.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreMedia_mos.h>
#include <AVFoundation_mos.h>
#include <AVFoundation_onda11.h>

NS_ASSUME_NONNULL_BEGIN

#ifndef NS_TYPED_EXTENSIBLE_ENUM
#define NS_TYPED_EXTENSIBLE_ENUM __attribute__((swift_wrapper(struct)))
#endif

/* ---------------------------------------------------------------- CNDetection.h */
typedef int64_t CNDetectionID NS_TYPED_EXTENSIBLE_ENUM;
typedef int64_t CNDetectionGroupID NS_TYPED_EXTENSIBLE_ENUM;

typedef NS_ENUM(NSInteger, CNDetectionType) {
    CNDetectionTypeUnknown = 0,
    CNDetectionTypeHumanFace = 1,
    CNDetectionTypeHumanHead = 2,
    CNDetectionTypeHumanTorso = 3,
    CNDetectionTypeCatBody = 4,
    CNDetectionTypeDogBody = 5,
    CNDetectionTypeCatHead = 9,
    CNDetectionTypeDogHead = 10,
    CNDetectionTypeSportsBall = 11,
    CNDetectionTypeAutoFocus = 100,
    CNDetectionTypeFixedFocus = 101,
    CNDetectionTypeCustom = 102,
};

/* ---------------------------------------------------------------- CNRenderingSession.h */
typedef NS_ENUM(NSInteger, CNRenderingQuality) {
    CNRenderingQualityThumbnail,
    CNRenderingQualityPreview,
    CNRenderingQualityExport,
    CNRenderingQualityExportHigh,
};

/* ---------------------------------------------------------------- CNAssetInfo.h */
typedef NS_ENUM(NSInteger, CNCinematicResourceVersion) {
    CNCinematicResourceVersion1 = 1,
};

typedef NS_ENUM(NSInteger, CNCinematicCapability) {
    CNCinematicCapabilityNone = 0,
    CNCinematicCapabilityRenderable = 1,
    CNCinematicCapabilityNeedsPreprocessing = 2,
};

typedef NS_ENUM(NSInteger, CNResourceStatus) {
    CNResourceStatusReady,
    CNResourceStatusNeedsDownloading,
    CNResourceStatusUnsupportedDevice,
    CNResourceStatusUnsupportedAsset
};

/* ---------------------------------------------------------------- CNSpatialAudio.h */
typedef NS_ENUM(NSInteger, CNSpatialAudioRenderingStyle) {
    CNSpatialAudioRenderingStyleCinematic = 0,
    CNSpatialAudioRenderingStyleStudio = 1,
    CNSpatialAudioRenderingStyleInFrame = 2,
    CNSpatialAudioRenderingStyleCinematicBackgroundStem = 3,
    CNSpatialAudioRenderingStyleCinematicForegroundStem = 4,
    CNSpatialAudioRenderingStyleStudioForegroundStem = 5,
    CNSpatialAudioRenderingStyleInFrameForegroundStem = 6,
    CNSpatialAudioRenderingStyleStandard = 7,
    CNSpatialAudioRenderingStyleStudioBackgroundStem = 8,
    CNSpatialAudioRenderingStyleInFrameBackgroundStem = 9,
};

typedef NS_ENUM(NSInteger, CNSpatialAudioContentType) {
    CNSpatialAudioContentTypeStereo,
    CNSpatialAudioContentTypeSpatial,
};

/* ---------------------------------------------------------------- CNCinematicError.h */
extern NSErrorDomain const CNCinematicErrorDomain;

/* NS_ERROR_ENUM no SDK: o Swift sintetiza a struct CNCinematicError (So16CNCinematicErrorLeV) com o Code */
typedef enum __attribute__((ns_error_domain(CNCinematicErrorDomain))) __attribute__((enum_extensibility(open)))
    CNCinematicErrorCode : NSInteger CNCinematicErrorCode;
enum CNCinematicErrorCode : NSInteger {
    CNCinematicErrorCodeUnknown = 1,
    CNCinematicErrorCodeUnreadable = 2,
    CNCinematicErrorCodeIncomplete = 3,
    CNCinematicErrorCodeMalformed = 4,
    CNCinematicErrorCodeUnsupported = 5,
    CNCinematicErrorCodeIncompatible = 6,
    CNCinematicErrorCodeCancelled = 7,
    CNCinematicErrorCodeDownloadFailed = 8,
};

/* ---------------------------------------------------------------- AVFoundation (avcomposition.c, avaudiomix.c) */
@interface AVMutableComposition (CNMOSOnda13)
- (nullable AVMutableCompositionTrack *)addMutableTrackWithMediaType:(AVMediaType)mediaType
                                                    preferredTrackID:(CMPersistentTrackID)preferredTrackID;
@end

@interface AVMutableCompositionTrack (CNMOSOnda13)
- (BOOL)insertTimeRange:(CMTimeRange)timeRange ofTrack:(AVAssetTrack *)track atTime:(CMTime)startTime
                  error:(NSError *_Nullable *_Nullable)outError;
@end

/* AVAudioMix.h: o AVFoundation_mos.h ainda não declara; as classes e os seletores são os de avaudiomix.c */
@interface AVAudioMixInputParameters : NSObject
@property (nonatomic, readonly) CMPersistentTrackID trackID;
@end

@interface AVMutableAudioMixInputParameters : AVAudioMixInputParameters
+ (instancetype)audioMixInputParametersWithTrack:(nullable AVAssetTrack *)track;
- (void)setVolume:(float)volume atTime:(CMTime)time;
@end

@interface AVAudioMix : NSObject
@property (nonatomic, readonly, copy) NSArray<AVAudioMixInputParameters *> *inputParameters;
@end

@interface AVMutableAudioMix : AVAudioMix
+ (instancetype)audioMix;
- (instancetype)init;
@property (nonatomic, readwrite, copy) NSArray<AVAudioMixInputParameters *> *inputParameters;
@end

NS_ASSUME_NONNULL_END
