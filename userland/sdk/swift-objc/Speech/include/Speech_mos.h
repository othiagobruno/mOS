/*
 * mOS — a parte ObjC/C do Speech que o overlay Swift (../SpeechOnda7*.swift) usa. As classes são as do libSystem do
 * mOS: SFSpeech* em userland/libsystem/speech.c (SFSpeechErrorDomain em speech_chaves_sdk.c; SFAcousticFeature,
 * SFVoiceAnalytics, SFSpeechRecognitionMetadata e SFSpeechLanguageModel[Configuration] em speech_onda7.c), AVAudio* em avfaudio.c,
 * AVCaptureDevice/AVCaptureSession em avcapture.c, AVCaptureAudioDataOutput em slack_frameworks.c; AVAsset/AVAssetTrack vêm
 * do AVFoundation_mos.h, para não haver duas declarações da mesma classe. Aqui só se declara o que o overlay chama, com os nomes do SDK (as classes ObjC entram nos nomes
 * mangled como So<nome>C, o CMTime/CMTimeRange do CoreMedia_mos.h como So6CMTimea / So11CMTimeRangea e o código de erro
 * como So17SFSpeechErrorCodeV, o mesmo do SDK). Só o overlay Swift lê este cabeçalho: os apps foram compilados contra
 * o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreMedia_mos.h>
#include <AVFoundation_mos.h>   /* AVAsset, AVAssetTrack (módulo AVFoundation) */

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- AVFAudio (avfaudio.c) */
typedef uint32_t AVAudioFrameCount;
typedef int64_t AVAudioFramePosition;
typedef uint32_t AVAudioPacketCount;
typedef uint32_t AVAudioChannelCount;

typedef NS_ENUM(NSInteger, AVAudioConverterInputStatus) {
    AVAudioConverterInputStatus_HaveData = 0,
    AVAudioConverterInputStatus_NoDataNow = 1,
    AVAudioConverterInputStatus_EndOfStream = 2
};
typedef NS_ENUM(NSInteger, AVAudioConverterOutputStatus) {
    AVAudioConverterOutputStatus_HaveData = 0,
    AVAudioConverterOutputStatus_InputRanDry = 1,
    AVAudioConverterOutputStatus_EndOfStream = 2,
    AVAudioConverterOutputStatus_Error = 3
};

@interface AVAudioFormat : NSObject <NSCopying>
@property (nonatomic, readonly) double sampleRate;
@property (nonatomic, readonly) AVAudioChannelCount channelCount;
@end

@interface AVAudioBuffer : NSObject
@property (nonatomic, readonly) AVAudioFormat *format;
@end

@interface AVAudioPCMBuffer : AVAudioBuffer
- (nullable instancetype)initWithPCMFormat:(AVAudioFormat *)format frameCapacity:(AVAudioFrameCount)frameCapacity;
@property (nonatomic, readonly) AVAudioFrameCount frameCapacity;
@property (nonatomic) AVAudioFrameCount frameLength;
@end

@interface AVAudioTime : NSObject
@property (nonatomic, readonly, getter=isSampleTimeValid) BOOL sampleTimeValid;
@property (nonatomic, readonly) AVAudioFramePosition sampleTime;
@property (nonatomic, readonly) double sampleRate;
@end

@interface AVAudioFile : NSObject
@property (nonatomic, readonly) AVAudioFormat *processingFormat;
@property (nonatomic, readonly) AVAudioFramePosition length;
@property (nonatomic) AVAudioFramePosition framePosition;
@property (nonatomic, readonly) NSURL *url;
@end

typedef AVAudioBuffer *_Nullable (^AVAudioConverterInputBlock)(AVAudioPacketCount inNumberOfPackets,
                                                                 AVAudioConverterInputStatus *outStatus);

@interface AVAudioConverter : NSObject
- (nullable instancetype)initFromFormat:(AVAudioFormat *)fromFormat toFormat:(AVAudioFormat *)toFormat;
@property (nonatomic, readonly) AVAudioFormat *inputFormat;
@property (nonatomic, readonly) AVAudioFormat *outputFormat;
- (void)reset;
- (AVAudioConverterOutputStatus)convertToBuffer:(AVAudioBuffer *)outputBuffer
                                          error:(NSError **)outError
                             withInputFromBlock:(AVAudioConverterInputBlock)inputBlock;
@end

/* ---------------------------------------------------------------- AVFoundation (avcapture.c, slack_frameworks.c) */
@interface AVCaptureDevice : NSObject
@end
@interface AVCaptureSession : NSObject
- (instancetype)init;
@end
@interface AVCaptureOutput : NSObject
@end
@interface AVCaptureAudioDataOutput : AVCaptureOutput
- (instancetype)init;
@end

/* ---------------------------------------------------------------- Speech (speech.c, speech_onda7.c, speech_chaves_sdk.c) */
@interface SFAcousticFeature : NSObject <NSCopying, NSSecureCoding>
/* refinada: o overlay Swift dá [Double] (SpeechOnda7Dados.swift) */
@property (nonatomic, readonly, copy) NSArray<NSNumber *> *acousticFeatureValuePerFrame NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) NSTimeInterval frameDuration;
@end

@interface SFVoiceAnalytics : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly, copy) SFAcousticFeature *jitter;
@property (nonatomic, readonly, copy) SFAcousticFeature *shimmer;
@property (nonatomic, readonly, copy) SFAcousticFeature *pitch;
@property (nonatomic, readonly, copy) SFAcousticFeature *voicing;
@end

@interface SFSpeechRecognitionMetadata : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly) double speakingRate;
@property (nonatomic, readonly) NSTimeInterval averagePauseDuration;
@property (nonatomic, readonly) NSTimeInterval speechStartTimestamp;
@property (nonatomic, readonly) NSTimeInterval speechDuration;
@property (nonatomic, nullable, readonly) SFVoiceAnalytics *voiceAnalytics;
@end

@class SFSpeechLanguageModelConfiguration;
@interface SFSpeechLanguageModel : NSObject
+ (void)prepareCustomLanguageModelForUrl:(NSURL *)asset configuration:(SFSpeechLanguageModelConfiguration *)configuration
                              completion:(void (^)(NSError *_Nullable error))completion;
+ (void)prepareCustomLanguageModelForUrl:(NSURL *)asset configuration:(SFSpeechLanguageModelConfiguration *)configuration
                            ignoresCache:(BOOL)ignoresCache
                              completion:(void (^)(NSError *_Nullable error))completion;
@end

NS_SWIFT_NAME(SFSpeechLanguageModel.Configuration)
@interface SFSpeechLanguageModelConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly, copy) NSURL *languageModel;
@property (nonatomic, readonly, nullable, copy) NSURL *vocabulary;
@property (nonatomic, readonly, nullable, copy) NSNumber *weight;
- (instancetype)initWithLanguageModel:(NSURL *)languageModel;
- (instancetype)initWithLanguageModel:(NSURL *)languageModel vocabulary:(nullable NSURL *)vocabulary;
- (instancetype)initWithLanguageModel:(NSURL *)languageModel vocabulary:(nullable NSURL *)vocabulary
                               weight:(nullable NSNumber *)weight;
@end

extern NSErrorDomain const SFSpeechErrorDomain;

/* os códigos do SFErrors.h; os outros (audioDisordered, noModel...) o overlay Swift dá como SFSpeechError.Code */
typedef enum __attribute__((ns_error_domain(SFSpeechErrorDomain))) SFSpeechErrorCode : NSInteger SFSpeechErrorCode;
enum __attribute__((ns_error_domain(SFSpeechErrorDomain))) SFSpeechErrorCode : NSInteger {
    SFSpeechErrorCodeInternalServiceError = 1,
    SFSpeechErrorCodeAudioReadFailed = 2,
    SFSpeechErrorCodeUndefinedTemplateClassName = 7,
    SFSpeechErrorCodeMalformedSupplementalModel = 8,
    SFSpeechErrorCodeTimeout = 12,
    SFSpeechErrorCodeMissingParameter = 13
};

NS_ASSUME_NONNULL_END
