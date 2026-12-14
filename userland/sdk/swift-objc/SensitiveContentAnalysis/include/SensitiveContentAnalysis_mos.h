/*
 * mOS — a parte ObjC do SensitiveContentAnalysis que o overlay Swift (../SensitiveContentAnalysisOnda8.swift) cita, com
 * as assinaturas dos cabeçalhos públicos do SDK. As classes são as do libSystem (sensitivecontentanalysis_onda8.c) e as
 * constantes SCSensitiveContentType* estão em sensitivecontentanalysis_chaves_sdk.c.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *SCSensitiveContentType __attribute__((swift_wrapper(struct))) NS_SWIFT_NAME(SCSensitivityAnalysis.ContentType);
extern const SCSensitiveContentType SCSensitiveContentTypeSexuallyExplicit;
extern const SCSensitiveContentType SCSensitiveContentTypeGoreOrViolence;

extern const double SensitiveContentAnalysisVersionNumber;
extern const unsigned char SensitiveContentAnalysisVersionString[];

@interface SCSensitivityAnalysis : NSObject
@property (readonly, getter=isSensitive) BOOL sensitive;
@property (nonatomic, copy, readonly) NSSet<SCSensitiveContentType> *detectedTypes;
@end

typedef NS_ENUM(NSInteger, SCSensitivityAnalysisPolicy) {
    SCSensitivityAnalysisPolicyDisabled = 0,
    SCSensitivityAnalysisPolicySimpleInterventions = 1,
    SCSensitivityAnalysisPolicyDescriptiveInterventions = 2,
};

@interface SCSensitivityAnalyzer : NSObject
- (instancetype)init;
@property (assign, readonly) SCSensitivityAnalysisPolicy analysisPolicy;
- (void)analyzeImageFile:(NSURL *)fileURL
       completionHandler:(void (^)(SCSensitivityAnalysis *_Nullable results, NSError *_Nullable error))completionHandler
    NS_SWIFT_NAME(analyzeImage(at:completionHandler:));
- (void)analyzeCGImage:(CGImageRef)image
     completionHandler:(void (^)(SCSensitivityAnalysis *_Nullable results, NSError *_Nullable error))completionHandler
    NS_SWIFT_NAME(analyzeImage(_:completionHandler:));
- (NSProgress *)analyzeVideoFile:(NSURL *)fileURL
               completionHandler:(void (^)(SCSensitivityAnalysis *_Nullable results, NSError *_Nullable error))completionHandler
    NS_REFINED_FOR_SWIFT;
@end

typedef struct __CVBuffer *CVPixelBufferRef;
typedef struct OpaqueVTDecompressionSession *VTDecompressionSessionRef;
@class AVCaptureDeviceInput;

typedef NS_ENUM(NSInteger, SCVideoStreamAnalyzerStreamDirection) {
    SCVideoStreamAnalyzerStreamDirectionOutgoing = 1,
    SCVideoStreamAnalyzerStreamDirectionIncoming = 2,
} NS_SWIFT_NAME(SCVideoStreamAnalyzer.StreamDirection);

typedef void (^SCVideoStreamAnalysisChangeHandler)(SCSensitivityAnalysis *_Nullable, NSError *_Nullable);

@interface SCVideoStreamAnalyzer : NSObject
@property (nullable, readonly) SCSensitivityAnalysis *analysis;
@property (nullable, copy, readwrite) SCVideoStreamAnalysisChangeHandler analysisChangedHandler NS_REFINED_FOR_SWIFT;
- (nullable instancetype)initWithParticipantUUID:(NSString *)participantUUID
                                 streamDirection:(SCVideoStreamAnalyzerStreamDirection)streamDirection
                                           error:(NSError **)error;
- (instancetype)init __attribute__((unavailable));
- (void)analyzePixelBuffer:(CVPixelBufferRef)pixelBuffer;
- (BOOL)beginAnalysisOfDecompressionSession:(VTDecompressionSessionRef)decompressionSession error:(NSError **)error
    NS_SWIFT_NAME(beginAnalysis(of:));
- (BOOL)beginAnalysisOfCaptureDeviceInput:(AVCaptureDeviceInput *)captureDeviceInput error:(NSError **)error
    NS_SWIFT_NAME(beginAnalysis(of:));
- (void)endAnalysis;
- (void)continueStream;
@end

@interface SCSensitivityAnalysis (VideoStreamAnalysis)
@property (readonly) BOOL shouldInterruptVideo;
@property (readonly) BOOL shouldIndicateSensitivity;
@property (readonly) BOOL shouldMuteAudio;
@end

NS_ASSUME_NONNULL_END
