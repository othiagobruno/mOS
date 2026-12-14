/* mOS — a parte do MediaPlayer que o NowPlaying (../*.swift) usa para publicar a sessão primária: o centro do
 * "tocando agora" e o centro de comandos remotos do libSystem (userland/libsystem/mediaplayer.c), com os nomes e os
 * seletores da Apple. Só o overlay lê este cabeçalho; as classes chegam em execução pelos símbolos OBJC_CLASS_$ do
 * libSystem. Declara só o que o overlay usa. */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface MPRemoteCommandEvent : NSObject
@property (readonly) NSTimeInterval timestamp;
@end
@interface MPChangePlaybackPositionCommandEvent : MPRemoteCommandEvent
@property (readonly) NSTimeInterval positionTime;
@end
@interface MPChangePlaybackRateCommandEvent : MPRemoteCommandEvent
@property (readonly) float playbackRate;
@end
@interface MPSkipIntervalCommandEvent : MPRemoteCommandEvent
@property (readonly) NSTimeInterval interval;
@end
@interface MPSeekCommandEvent : MPRemoteCommandEvent
@property (readonly) NSInteger type;   /* MPSeekCommandEventType: 0 começo, 1 fim */
@end
@interface MPChangeRepeatModeCommandEvent : MPRemoteCommandEvent
@property (readonly) NSInteger repeatType;
@end
@interface MPChangeShuffleModeCommandEvent : MPRemoteCommandEvent
@property (readonly) NSInteger shuffleType;
@end
@interface MPFeedbackCommandEvent : MPRemoteCommandEvent
@property (readonly, getter=isNegative) BOOL negative;
@end

@interface MPRemoteCommand : NSObject
@property (getter=isEnabled) BOOL enabled;
- (id)addTargetWithHandler:(NSInteger (^)(MPRemoteCommandEvent *event))handler;
- (void)removeTarget:(nullable id)target;
@end
@interface MPSkipIntervalCommand : MPRemoteCommand
@property (copy) NSArray<NSNumber *> *preferredIntervals;
@end
@interface MPChangePlaybackRateCommand : MPRemoteCommand
@property (copy) NSArray<NSNumber *> *supportedPlaybackRates;
@end
@interface MPChangePlaybackPositionCommand : MPRemoteCommand
@end
@interface MPChangeRepeatModeCommand : MPRemoteCommand
@property NSInteger currentRepeatType;
@end
@interface MPChangeShuffleModeCommand : MPRemoteCommand
@property NSInteger currentShuffleType;
@end
@interface MPFeedbackCommand : MPRemoteCommand
@property (getter=isActive) BOOL active;
@property (copy) NSString *localizedTitle;
@end

@interface MPRemoteCommandCenter : NSObject
+ (MPRemoteCommandCenter *)sharedCommandCenter;
@property (readonly) MPRemoteCommand *playCommand;
@property (readonly) MPRemoteCommand *pauseCommand;
@property (readonly) MPRemoteCommand *stopCommand;
@property (readonly) MPRemoteCommand *togglePlayPauseCommand;
@property (readonly) MPRemoteCommand *nextTrackCommand;
@property (readonly) MPRemoteCommand *previousTrackCommand;
@property (readonly) MPChangePlaybackRateCommand *changePlaybackRateCommand;
@property (readonly) MPSkipIntervalCommand *skipForwardCommand;
@property (readonly) MPSkipIntervalCommand *skipBackwardCommand;
@property (readonly) MPChangePlaybackPositionCommand *changePlaybackPositionCommand;
@property (readonly) MPRemoteCommand *seekForwardCommand;
@property (readonly) MPRemoteCommand *seekBackwardCommand;
@property (readonly) MPChangeRepeatModeCommand *changeRepeatModeCommand;
@property (readonly) MPChangeShuffleModeCommand *changeShuffleModeCommand;
@property (readonly) MPFeedbackCommand *likeCommand;
@property (readonly) MPFeedbackCommand *dislikeCommand;
@end

@interface MPNowPlayingInfoCenter : NSObject
+ (MPNowPlayingInfoCenter *)defaultCenter;
@property (copy, nullable) NSDictionary<NSString *, id> *nowPlayingInfo;
@property NSUInteger playbackState;   /* MPNowPlayingPlaybackState: 1 tocando, 2 pausado, 3 parado, 4 interrompido */
@end

NS_ASSUME_NONNULL_END
