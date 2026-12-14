/*
 * mOS — a parte ObjC do AVFAudio que o overlay Swift (../AVFAudioOnda9*.swift) usa, com os nomes, os seletores e os
 * valores das constantes do SDK da Apple. As classes são as do libSystem do mOS (userland/libsystem/avfaudio.c):
 * AVAudioFormat, AVAudioBuffer/AVAudioPCMBuffer (planos de verdade, floatChannelData/int16ChannelData/
 * int32ChannelData), AVAudioTime, AVAudioFile (leitura de WAV/AIFF/CAF, escrita de WAV), AVAudioNode (taps),
 * AVAudioIONode e AVAudioPlayerNode.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreAudio_mos.h>

#ifndef NS_NOESCAPE
#define NS_NOESCAPE __attribute__((noescape))
#endif

NS_ASSUME_NONNULL_BEGIN

typedef uint32_t AVAudioFrameCount;
typedef int64_t AVAudioFramePosition;
typedef uint32_t AVAudioPacketCount;
typedef uint32_t AVAudioChannelCount;
typedef NSUInteger AVAudioNodeBus;

typedef NS_ENUM(NSUInteger, AVAudioCommonFormat) {
    AVAudioOtherFormat = 0,
    AVAudioPCMFormatFloat32 = 1,
    AVAudioPCMFormatFloat64 = 2,
    AVAudioPCMFormatInt16 = 3,
    AVAudioPCMFormatInt32 = 4,
};

typedef NS_OPTIONS(NSUInteger, AVAudioPlayerNodeBufferOptions) {
    AVAudioPlayerNodeBufferLoops = 1UL << 0,
    AVAudioPlayerNodeBufferInterrupts = 1UL << 1,
    AVAudioPlayerNodeBufferInterruptsAtLoop = 1UL << 2,
};

typedef NS_ENUM(NSInteger, AVAudioPlayerNodeCompletionCallbackType) {
    AVAudioPlayerNodeCompletionDataConsumed = 0,
    AVAudioPlayerNodeCompletionDataRendered = 1,
    AVAudioPlayerNodeCompletionDataPlayedBack = 2,
};

/* AudioUnit = AudioComponentInstance = struct ComponentInstanceRecord * (CoreServices/AudioToolbox da Apple) */
struct ComponentInstanceRecord { long data[1]; };
typedef struct ComponentInstanceRecord *AudioComponentInstance;
typedef AudioComponentInstance AudioUnit;

@interface AVAudioFormat : NSObject
- (nullable instancetype)initStandardFormatWithSampleRate:(double)sampleRate channels:(AVAudioChannelCount)channels;
- (nullable instancetype)initWithCommonFormat:(AVAudioCommonFormat)format sampleRate:(double)sampleRate
                                     channels:(AVAudioChannelCount)channels interleaved:(BOOL)interleaved;
@property (nonatomic, readonly) double sampleRate;
@property (nonatomic, readonly) AVAudioChannelCount channelCount;
@property (nonatomic, readonly) AVAudioCommonFormat commonFormat;
@property (nonatomic, readonly, getter=isInterleaved) BOOL interleaved;
@property (nonatomic, readonly, getter=isStandard) BOOL standard;
@end

@interface AVAudioBuffer : NSObject <NSCopying, NSMutableCopying>
@property (nonatomic, readonly) AVAudioFormat *format;
@property (nonatomic, readonly) const AudioBufferList *audioBufferList;
@property (nonatomic, readonly) AudioBufferList *mutableAudioBufferList;
@end

@interface AVAudioPCMBuffer : AVAudioBuffer
- (nullable instancetype)initWithPCMFormat:(AVAudioFormat *)format frameCapacity:(AVAudioFrameCount)frameCapacity;
@property (nonatomic, readonly) AVAudioFrameCount frameCapacity;
@property (nonatomic) AVAudioFrameCount frameLength;
@property (nonatomic, readonly) NSUInteger stride;
@property (nonatomic, readonly) float *const _Nonnull *_Nullable floatChannelData;
@property (nonatomic, readonly) int16_t *const _Nonnull *_Nullable int16ChannelData;
@property (nonatomic, readonly) int32_t *const _Nonnull *_Nullable int32ChannelData;
@end

@interface AVAudioTime : NSObject
@end

@interface AVAudioFile : NSObject
- (nullable instancetype)initForReading:(NSURL *)fileURL error:(NSError **)outError;
- (nullable instancetype)initForReading:(NSURL *)fileURL commonFormat:(AVAudioCommonFormat)format
                            interleaved:(BOOL)interleaved error:(NSError **)outError;
@property (nonatomic, readonly) AVAudioFramePosition length;
@property (nonatomic) AVAudioFramePosition framePosition;
@property (nonatomic, readonly) AVAudioFormat *processingFormat;
@property (nonatomic, readonly) AVAudioFormat *fileFormat;
- (BOOL)readIntoBuffer:(AVAudioPCMBuffer *)buffer frameCount:(AVAudioFrameCount)frames error:(NSError **)outError;
- (BOOL)writeFromBuffer:(const AVAudioPCMBuffer *)buffer error:(NSError **)outError;
@end

typedef void (^AVAudioNodeTapBlock)(AVAudioPCMBuffer *buffer, AVAudioTime *when);

@interface AVAudioNode : NSObject
- (void)installTapOnBus:(AVAudioNodeBus)bus bufferSize:(AVAudioFrameCount)bufferSize
                 format:(AVAudioFormat *_Nullable)format block:(AVAudioNodeTapBlock)tapBlock;
- (void)removeTapOnBus:(AVAudioNodeBus)bus;
@end

@interface AVAudioIONode : AVAudioNode
@property (nonatomic, readonly, nullable) AudioUnit audioUnit __attribute__((swift_private));
@end

@interface AVAudioPlayerNode : AVAudioNode
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer atTime:(AVAudioTime *_Nullable)when
               options:(AVAudioPlayerNodeBufferOptions)options
completionCallbackType:(AVAudioPlayerNodeCompletionCallbackType)callbackType
     completionHandler:(void (^_Nullable)(AVAudioPlayerNodeCompletionCallbackType callbackType))completionHandler;
@end

NS_ASSUME_NONNULL_END
