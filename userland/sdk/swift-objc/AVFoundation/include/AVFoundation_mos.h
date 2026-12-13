/*
 * mOS — a parte ObjC do AVFoundation que o overlay Swift (../AVFoundation.swift) usa, com os nomes e os seletores da
 * Apple. As classes são as do libSystem do mOS (userland/libsystem/avfaudio.c). Os seletores que o libSystem ainda não
 * tem em todas as classes (statusOfValueForKey:error:, loadValuesAsynchronouslyForKeys:completionHandler: e
 * formatDescriptions no AVAssetTrack) o overlay só chama depois de -respondsToSelector:.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreMedia_mos.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, AVKeyValueStatus) {
    AVKeyValueStatusUnknown = 0,
    AVKeyValueStatusLoading = 1,
    AVKeyValueStatusLoaded = 2,
    AVKeyValueStatusFailed = 3,
    AVKeyValueStatusCancelled = 4,
};

@protocol AVAsynchronousKeyValueLoading <NSObject>
- (AVKeyValueStatus)statusOfValueForKey:(NSString *)key error:(NSError *_Nullable *_Nullable)outError;
- (void)loadValuesAsynchronouslyForKeys:(NSArray<NSString *> *)keys completionHandler:(nullable void (^)(void))handler;
@end

@class AVAssetTrack;

@interface AVAsset : NSObject <AVAsynchronousKeyValueLoading>
@property (nonatomic, readonly) CMTime duration;
@property (nonatomic, readonly, getter=isPlayable) BOOL playable;
@property (nonatomic, readonly) NSArray<AVAssetTrack *> *tracks;
@end

@interface AVAssetTrack : NSObject <AVAsynchronousKeyValueLoading>
@property (nonatomic, readonly) CMTimeRange timeRange;
@property (nonatomic, readonly) CMTimeScale naturalTimeScale;
@property (nonatomic, readonly) CGSize naturalSize;
@property (nonatomic, readonly) CGAffineTransform preferredTransform;
@property (nonatomic, readonly) float nominalFrameRate;
@property (nonatomic, readonly, getter=isPlayable) BOOL playable;
@property (nonatomic, readonly, getter=isEnabled) BOOL enabled;
@property (nonatomic, readonly, getter=isDecodable) BOOL decodable;
/* NSArray de CMFormatDescriptionRef; o AVAssetTrack do libSystem ainda não tem: só depois de -respondsToSelector: */
@property (nonatomic, readonly) NSArray *formatDescriptions;
@end

NS_ASSUME_NONNULL_END
