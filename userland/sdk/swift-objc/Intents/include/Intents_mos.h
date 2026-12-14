/*
 * mOS — a parte ObjC que o overlay Swift do Intents (../IntentsOnda14*.swift) cita. Gerado das assinaturas dos headers
 * públicos do SDK (nomes, tipos, nomes de parâmetro e os NS_REFINED_FOR_SWIFT/NS_SWIFT_NAME), sem os comentários nem as
 * macros de disponibilidade; os renomes do Intents.apinotes (INShortcut -> INShortcutReference, INMediaDestination ->
 * INMediaDestinationReference) entram como NS_SWIFT_NAME. As classes são as do libSystem
 * (userland/libsystem/intents_tab_classes.inc, intents_classes.c, intents_onda5.c).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
@import CoreLocation;

NS_ASSUME_NONNULL_BEGIN

#ifndef NS_UNAVAILABLE
#define NS_UNAVAILABLE __attribute__((unavailable))
#endif

#ifndef NS_TYPED_ENUM
#define NS_TYPED_ENUM __attribute__((swift_wrapper(struct)))
#endif

/* NSUserActivity (NSUserActivity.h): o Foundation do SDK do mOS ainda não declara; o overlay só a cita como tipo.
 * Quem passar a declarar define MOS_NSUSERACTIVITY_DECLARED e esta cópia some. */
#ifndef MOS_NSUSERACTIVITY_DECLARED
#define MOS_NSUSERACTIVITY_DECLARED 1
@interface NSUserActivity : NSObject
@end
#endif

/* ---------------------------------------------------------------- enums e tipos */
typedef NS_ENUM(NSInteger, INMediaReference) {
    INMediaReferenceUnknown = 0,
    INMediaReferenceCurrentlyPlaying,
    INMediaReferenceMy  ,
}  ;
typedef NS_ENUM(NSInteger, INMediaItemType) {
    INMediaItemTypeUnknown = 0,
    INMediaItemTypeSong,
    INMediaItemTypeAlbum,
    INMediaItemTypeArtist,
    INMediaItemTypeGenre,
    INMediaItemTypePlaylist,
    INMediaItemTypePodcastShow,
    INMediaItemTypePodcastEpisode,
    INMediaItemTypePodcastPlaylist,
    INMediaItemTypeMusicStation,
    INMediaItemTypeAudioBook,
    INMediaItemTypeMovie,
    INMediaItemTypeTVShow,
    INMediaItemTypeTVShowEpisode,
    INMediaItemTypeMusicVideo,
    INMediaItemTypePodcastStation ,
    INMediaItemTypeRadioStation ,
    INMediaItemTypeStation ,
    INMediaItemTypeMusic ,
    INMediaItemTypeAlgorithmicRadioStation ,
    INMediaItemTypeNews ,
}  ;
typedef NS_ENUM(NSInteger, INMediaSortOrder) {
    INMediaSortOrderUnknown = 0,
    INMediaSortOrderNewest,
    INMediaSortOrderOldest,
    INMediaSortOrderBest,
    INMediaSortOrderWorst,
    INMediaSortOrderPopular,
    INMediaSortOrderUnpopular,
    INMediaSortOrderTrending,
    INMediaSortOrderRecommended,
}  ;
typedef NS_OPTIONS(NSUInteger, INShortcutAvailabilityOptions) {
    INShortcutAvailabilityOptionSleepMindfulness = (1UL << 0),
    INShortcutAvailabilityOptionSleepJournaling = (1UL << 1),
    INShortcutAvailabilityOptionSleepMusic = (1UL << 2),
    INShortcutAvailabilityOptionSleepPodcasts = (1UL << 3),
    INShortcutAvailabilityOptionSleepReading = (1UL << 4),
    INShortcutAvailabilityOptionSleepWrapUpYourDay = (1UL << 5),
    INShortcutAvailabilityOptionSleepYogaAndStretching = (1UL << 6),
}  ;
typedef NS_ENUM(NSInteger, INNotebookItemType) {
    INNotebookItemTypeUnknown = 0,
    INNotebookItemTypeNote,
    INNotebookItemTypeTaskList,
    INNotebookItemTypeTask,
}  ;
typedef NS_ENUM(NSInteger, INPlaybackQueueLocation) {
    INPlaybackQueueLocationUnknown = 0,
    INPlaybackQueueLocationNow,
    INPlaybackQueueLocationNext,
    INPlaybackQueueLocationLater,
}  ;
typedef NS_ENUM(NSInteger, INPlaybackRepeatMode) {
    INPlaybackRepeatModeUnknown = 0,
    INPlaybackRepeatModeNone,
    INPlaybackRepeatModeAll,
    INPlaybackRepeatModeOne,
}  ;
typedef NS_OPTIONS(NSUInteger, INCallRecordTypeOptions) {
    INCallRecordTypeOptionOutgoing = (1UL << 0),
    INCallRecordTypeOptionMissed = (1UL << 1),
    INCallRecordTypeOptionReceived = (1UL << 2),
    INCallRecordTypeOptionLatest  = (1UL << 3),
    INCallRecordTypeOptionVoicemail  = (1UL << 4),
    INCallRecordTypeOptionRinging  = (1UL << 5),
    INCallRecordTypeOptionInProgress  = (1UL << 6),
    INCallRecordTypeOptionOnHold  = (1UL << 7),
}  ;
typedef NS_OPTIONS(NSUInteger, INCallCapabilityOptions) {
    INCallCapabilityOptionAudioCall = (1UL << 0),
    INCallCapabilityOptionVideoCall = (1UL << 1),
}  ;
typedef NS_ENUM(NSInteger, INCarDefroster) {
    INCarDefrosterUnknown = 0,
    INCarDefrosterFront,
    INCarDefrosterRear,
    INCarDefrosterAll,
}  ;
typedef NS_ENUM(NSInteger, INCarAirCirculationMode) {
    INCarAirCirculationModeUnknown = 0,
    INCarAirCirculationModeFreshAir,
    INCarAirCirculationModeRecirculateAir,
}  ;
typedef NS_ENUM(NSInteger, INRelativeSetting) {
    INRelativeSettingUnknown = 0,
    INRelativeSettingLowest,
    INRelativeSettingLower,
    INRelativeSettingHigher,
    INRelativeSettingHighest,
}  ;
typedef NS_ENUM(NSInteger, INCarSeat) {
    INCarSeatUnknown = 0,
    INCarSeatDriver,
    INCarSeatPassenger,
    INCarSeatFrontLeft,
    INCarSeatFrontRight,
    INCarSeatFront,
    INCarSeatRearLeft,
    INCarSeatRearRight,
    INCarSeatRear,
    INCarSeatThirdRowLeft,
    INCarSeatThirdRowRight,
    INCarSeatThirdRow,
    INCarSeatAll,
}  ;
typedef NS_ENUM(NSInteger, INCallRecordType) {
    INCallRecordTypeUnknown = 0,
    INCallRecordTypeOutgoing,
    INCallRecordTypeMissed,
    INCallRecordTypeReceived,
    INCallRecordTypeLatest ,
    INCallRecordTypeVoicemail ,
    INCallRecordTypeRinging ,
    INCallRecordTypeInProgress ,
    INCallRecordTypeOnHold ,
}  ;
typedef NS_ENUM(NSInteger, INCallCapability) {
    INCallCapabilityUnknown = 0,
    INCallCapabilityAudioCall,
    INCallCapabilityVideoCall,
}  ;
typedef NS_ENUM(NSInteger, INMediaUserContextSubscriptionStatus) {
    INMediaUserContextSubscriptionStatusUnknown = 0,
    INMediaUserContextSubscriptionStatusNotSubscribed,
    INMediaUserContextSubscriptionStatusSubscribed
}   NS_SWIFT_NAME(INMediaUserContext.SubscriptionStatus);
typedef NS_ENUM(NSInteger, INGetCarPowerLevelStatusIntentResponseCode) {
    INGetCarPowerLevelStatusIntentResponseCodeUnspecified = 0,
    INGetCarPowerLevelStatusIntentResponseCodeReady,
    INGetCarPowerLevelStatusIntentResponseCodeInProgress,
    INGetCarPowerLevelStatusIntentResponseCodeSuccess,
    INGetCarPowerLevelStatusIntentResponseCodeFailure,
    INGetCarPowerLevelStatusIntentResponseCodeFailureRequiringAppLaunch,
}  ;
typedef NSString *INCarChargingConnectorType NS_TYPED_ENUM;
typedef NS_ENUM(NSInteger, INSearchForPhotosIntentResponseCode) {
    INSearchForPhotosIntentResponseCodeUnspecified = 0,
    INSearchForPhotosIntentResponseCodeReady,
    INSearchForPhotosIntentResponseCodeContinueInApp,
    INSearchForPhotosIntentResponseCodeFailure,
    INSearchForPhotosIntentResponseCodeFailureRequiringAppLaunch,
    INSearchForPhotosIntentResponseCodeFailureAppConfigurationRequired,
}  ;
typedef NS_ENUM(NSInteger, INMediaDestinationType) {
    INMediaDestinationTypeUnknown = 0,
    INMediaDestinationTypeLibrary,
    INMediaDestinationTypePlaylist,
}  ;
typedef NS_ENUM(NSInteger, INWorkoutLocationType) {
    INWorkoutLocationTypeUnknown = 0,
    INWorkoutLocationTypeOutdoor,
    INWorkoutLocationTypeIndoor,
}  ;
typedef NS_ENUM(NSInteger, INWorkoutGoalUnitType) {
    INWorkoutGoalUnitTypeUnknown = 0,
    INWorkoutGoalUnitTypeInch,
    INWorkoutGoalUnitTypeMeter,
    INWorkoutGoalUnitTypeFoot,
    INWorkoutGoalUnitTypeMile,
    INWorkoutGoalUnitTypeYard,
    INWorkoutGoalUnitTypeSecond,
    INWorkoutGoalUnitTypeMinute,
    INWorkoutGoalUnitTypeHour,
    INWorkoutGoalUnitTypeJoule,
    INWorkoutGoalUnitTypeKiloCalorie,
}  ;
typedef NS_ENUM(NSInteger, INReservationStatus) {
    INReservationStatusUnknown = 0,
    INReservationStatusCanceled,
    INReservationStatusPending,
    INReservationStatusHold,
    INReservationStatusConfirmed,
}  ;
typedef NS_ENUM(NSInteger, INGetCarLockStatusIntentResponseCode) {
    INGetCarLockStatusIntentResponseCodeUnspecified = 0,
    INGetCarLockStatusIntentResponseCodeReady,
    INGetCarLockStatusIntentResponseCodeInProgress,
    INGetCarLockStatusIntentResponseCodeSuccess,
    INGetCarLockStatusIntentResponseCodeFailure,
    INGetCarLockStatusIntentResponseCodeFailureRequiringAppLaunch,
}  ;
typedef NS_ENUM(NSInteger, INRadioType) {
    INRadioTypeUnknown = 0,
    INRadioTypeAM,
    INRadioTypeFM,
    INRadioTypeHD,
    INRadioTypeSatellite,
    INRadioTypeDAB,
}  ;
typedef NS_ENUM(NSInteger, INStartPhotoPlaybackIntentResponseCode) {
    INStartPhotoPlaybackIntentResponseCodeUnspecified = 0,
    INStartPhotoPlaybackIntentResponseCodeReady,
    INStartPhotoPlaybackIntentResponseCodeContinueInApp,
    INStartPhotoPlaybackIntentResponseCodeFailure,
    INStartPhotoPlaybackIntentResponseCodeFailureRequiringAppLaunch,
    INStartPhotoPlaybackIntentResponseCodeFailureAppConfigurationRequired,
}  ;

/* ---------------------------------------------------------------- classes citadas como tipo */
@interface INDateComponentsRange : NSObject
@end
@interface INIntentDonationMetadata : NSObject
@end
@interface INImage : NSObject
@end
@interface INSpeakableString : NSObject
@end
@interface INPaymentMethod : NSObject
@end
@interface INRidePartySizeOption : NSObject
@end
@interface INPriceRange : NSObject
@end
@interface INRideFareLineItem : NSObject
@end
@interface INMediaItem : NSObject
@end
@interface INPerson : NSObject
@end
@interface INUserContext : NSObject
@end
@interface INTask : NSObject
@end
@interface INTaskList : NSObject
@end
@interface INIntentResponse : NSObject
@end
@interface INReservation : NSObject
@end
@interface INReservationAction : NSObject
@end

/* ---------------------------------------------------------------- classes do overlay */
@interface INMediaSearch : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithMediaType:(INMediaItemType)mediaType
                        sortOrder:(INMediaSortOrder)sortOrder
                        mediaName:(nullable NSString *)mediaName
                       artistName:(nullable NSString *)artistName
                        albumName:(nullable NSString *)albumName
                       genreNames:(nullable NSArray<NSString *> *)genreNames
                        moodNames:(nullable NSArray<NSString *> *)moodNames
                      releaseDate:(nullable INDateComponentsRange *)releaseDate
                        reference:(INMediaReference)reference
                  mediaIdentifier:(nullable NSString *)mediaIdentifier NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INMediaItemType mediaType;
@property (readonly, assign, nonatomic) INMediaSortOrder sortOrder;
@property (readonly, copy, nullable, nonatomic) NSString *mediaName;
@property (readonly, copy, nullable, nonatomic) NSString *artistName;
@property (readonly, copy, nullable, nonatomic) NSString *albumName;
@property (readonly, copy, nullable, nonatomic) NSArray<NSString *> *genreNames;
@property (readonly, copy, nullable, nonatomic) NSArray<NSString *> *moodNames;
@property (readonly, copy, nullable, nonatomic) INDateComponentsRange *releaseDate;
@property (readonly, assign, nonatomic) INMediaReference reference;
@property (readonly, copy, nullable, nonatomic) NSString *mediaIdentifier;
@end
@interface INParameter : NSObject <NSSecureCoding, NSCopying>
+ (instancetype)parameterForClass:(Class)aClass keyPath:(NSString *)keyPath;
@property (nonatomic, readonly) Class parameterClass;
@property (nonatomic, copy, readonly) NSString *parameterKeyPath;
- (BOOL)isEqualToParameter:(INParameter *)parameter;
- (void)setIndex:(NSUInteger)index forSubKeyPath:(NSString *)subKeyPath;
- (NSUInteger)indexForSubKeyPath:(NSString *)subKeyPath;
@end
@interface INIntent : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nullable, nonatomic) NSString *identifier;
@property (readonly, copy, nullable, nonatomic) NSString *intentDescription ;
@property (readwrite, copy, nullable, nonatomic) NSString *suggestedInvocationPhrase ;
@property (readwrite, assign, nonatomic) INShortcutAvailabilityOptions shortcutAvailability  ;
@property (copy, nullable, nonatomic) INIntentDonationMetadata *donationMetadata ;
- (void)setImage:(INImage * _Nullable)image forParameterNamed:(NSString *)parameterName  NS_REFINED_FOR_SWIFT;
- (INImage * _Nullable)imageForParameterNamed:(NSString *)parameterName  NS_REFINED_FOR_SWIFT;
- (INImage * _Nullable)keyImage;
@end
@interface INSetCarLockStatusIntent : INIntent
- (instancetype)initWithLocked:(nullable NSNumber *)locked
                       carName:(nullable INSpeakableString *)carName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *locked NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *carName;
@end
@interface INRequestRideIntent : INIntent
- (instancetype)initWithPickupLocation:(nullable CLPlacemark *)pickupLocation
                       dropOffLocation:(nullable CLPlacemark *)dropOffLocation
                        rideOptionName:(nullable INSpeakableString *)rideOptionName
                             partySize:(nullable NSNumber *)partySize
                         paymentMethod:(nullable INPaymentMethod *)paymentMethod
                   scheduledPickupTime:(nullable INDateComponentsRange *)scheduledPickupTime NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) CLPlacemark *pickupLocation;
@property (readonly, copy, nullable, nonatomic) CLPlacemark *dropOffLocation;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *rideOptionName;
@property (readonly, copy, nullable, nonatomic) NSNumber *partySize NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) INPaymentMethod *paymentMethod;
@property (readonly, copy, nullable, nonatomic) INDateComponentsRange *scheduledPickupTime ;
@end
@interface INIntentResolutionResult : NSObject
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)needsValue NS_SWIFT_NAME(needsValue());
+ (instancetype)notRequired NS_SWIFT_NAME(notRequired());
+ (instancetype)unsupported NS_SWIFT_NAME(unsupported());
@end
@interface INNotebookItemTypeResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedNotebookItemType:(INNotebookItemType)resolvedNotebookItemType NS_SWIFT_NAME(success(with:));
+ (instancetype)disambiguationWithNotebookItemTypesToDisambiguate:(NSArray<NSNumber *> *)notebookItemTypesToDisambiguate NS_REFINED_FOR_SWIFT;
+ (instancetype)confirmationRequiredWithNotebookItemTypeToConfirm:(INNotebookItemType)notebookItemTypeToConfirm NS_SWIFT_NAME(confirmationRequired(with:));
@end
@interface INRideOption : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithName:(NSString *)name
         estimatedPickupDate:(NSDate *)estimatedPickupDate NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)decoder NS_DESIGNATED_INITIALIZER;
@property (readwrite, copy, nonatomic) NSString *name;
@property (readwrite, copy, nonatomic) NSDate *estimatedPickupDate;
@property (readwrite, copy, nullable, nonatomic) INPriceRange *priceRange;
@property (readwrite, copy, nullable, nonatomic) NSNumber *usesMeteredFare NS_REFINED_FOR_SWIFT;
@property (readwrite, copy, nullable, nonatomic) NSString *disclaimerMessage;
@property (readwrite, copy, nullable, nonatomic) NSArray<INRidePartySizeOption *> *availablePartySizeOptions;
@property (readwrite, copy, nullable, nonatomic) NSString *availablePartySizeOptionsSelectionPrompt;
@property (readwrite, copy, nullable, nonatomic) NSString *specialPricing;
@property (readwrite, copy, nullable, nonatomic) INImage *specialPricingBadgeImage;
@property (readwrite, copy, nullable, nonatomic) NSArray<INRideFareLineItem *> *fareLineItems;
@property (readwrite, strong, nullable, nonatomic) NSUserActivity *userActivityForBookingInApplication;
@end
@interface INIntegerResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedValue:(NSInteger)resolvedValue NS_SWIFT_NAME(success(with:));
+ (instancetype)confirmationRequiredWithValueToConfirm:(nullable NSNumber *)valueToConfirm NS_REFINED_FOR_SWIFT;
@end
@interface INPlayMediaIntent : INIntent
- (instancetype)initWithMediaItems:(nullable NSArray<INMediaItem *> *)mediaItems
                    mediaContainer:(nullable INMediaItem *)mediaContainer
                      playShuffled:(nullable NSNumber *)playShuffled
                playbackRepeatMode:(INPlaybackRepeatMode)playbackRepeatMode
                    resumePlayback:(nullable NSNumber *)resumePlayback
             playbackQueueLocation:(INPlaybackQueueLocation)playbackQueueLocation
                     playbackSpeed:(nullable NSNumber *)playbackSpeed
                       mediaSearch:(nullable INMediaSearch *)mediaSearch NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSArray<INMediaItem *> *mediaItems;
@property (readonly, copy, nullable, nonatomic) INMediaItem *mediaContainer;
@property (readonly, copy, nullable, nonatomic) NSNumber *playShuffled NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INPlaybackRepeatMode playbackRepeatMode;
@property (readonly, copy, nullable, nonatomic) NSNumber *resumePlayback NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INPlaybackQueueLocation playbackQueueLocation ;
@property (readonly, copy, nullable, nonatomic) NSNumber *playbackSpeed NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) INMediaSearch *mediaSearch ;
@end
@interface INSearchCallHistoryIntent : INIntent
- (instancetype)initWithDateCreated:(nullable INDateComponentsRange *)dateCreated
                          recipient:(nullable INPerson *)recipient
                   callCapabilities:(INCallCapabilityOptions)callCapabilities
                          callTypes:(INCallRecordTypeOptions)callTypes
                             unseen:(nullable NSNumber *)unseen NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) INDateComponentsRange *dateCreated;
@property (readonly, copy, nullable, nonatomic) INPerson *recipient;
@property (readonly, assign, nonatomic) INCallCapabilityOptions callCapabilities;
@property (readonly, assign, nonatomic) INCallRecordTypeOptions callTypes  ;
@property (readonly, copy, nullable, nonatomic) NSNumber *unseen NS_REFINED_FOR_SWIFT  ;
@end
@interface INSetDefrosterSettingsInCarIntent : INIntent
- (instancetype)initWithEnable:(nullable NSNumber *)enable
                     defroster:(INCarDefroster)defroster
                       carName:(nullable INSpeakableString *)carName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *enable NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INCarDefroster defroster;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *carName ;
@end
@interface INSetClimateSettingsInCarIntent : INIntent
- (instancetype)initWithEnableFan:(nullable NSNumber *)enableFan
             enableAirConditioner:(nullable NSNumber *)enableAirConditioner
             enableClimateControl:(nullable NSNumber *)enableClimateControl
                   enableAutoMode:(nullable NSNumber *)enableAutoMode
               airCirculationMode:(INCarAirCirculationMode)airCirculationMode
                    fanSpeedIndex:(nullable NSNumber *)fanSpeedIndex
               fanSpeedPercentage:(nullable NSNumber *)fanSpeedPercentage
          relativeFanSpeedSetting:(INRelativeSetting)relativeFanSpeedSetting
                      temperature:(nullable NSMeasurement *)temperature
       relativeTemperatureSetting:(INRelativeSetting)relativeTemperatureSetting
                      climateZone:(INCarSeat)climateZone
                          carName:(nullable INSpeakableString *)carName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableFan NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableAirConditioner NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableClimateControl NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableAutoMode NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INCarAirCirculationMode airCirculationMode;
@property (readonly, copy, nullable, nonatomic) NSNumber *fanSpeedIndex NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *fanSpeedPercentage NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INRelativeSetting relativeFanSpeedSetting;
@property (readonly, copy, nullable, nonatomic) NSMeasurement *temperature;
@property (readonly, assign, nonatomic) INRelativeSetting relativeTemperatureSetting;
@property (readonly, assign, nonatomic) INCarSeat climateZone;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *carName ;
@end
@interface INSetProfileInCarIntent : INIntent
- (instancetype)initWithProfileNumber:(nullable NSNumber *)profileNumber
                          profileName:(nullable NSString *)profileName
                       defaultProfile:(nullable NSNumber *)defaultProfile
                              carName:(nullable INSpeakableString *)carName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *profileNumber NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSString *profileName ;
@property (readonly, copy, nullable, nonatomic) NSNumber *defaultProfile NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *carName ;
@end
@interface INSetSeatSettingsInCarIntent : INIntent
- (instancetype)initWithEnableHeating:(nullable NSNumber *)enableHeating
                        enableCooling:(nullable NSNumber *)enableCooling
                        enableMassage:(nullable NSNumber *)enableMassage
                                 seat:(INCarSeat)seat
                                level:(nullable NSNumber *)level
                 relativeLevelSetting:(INRelativeSetting)relativeLevelSetting
                              carName:(nullable INSpeakableString *)carName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableHeating NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableCooling NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *enableMassage NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INCarSeat seat;
@property (readonly, copy, nullable, nonatomic) NSNumber *level NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INRelativeSetting relativeLevelSetting;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *carName ;
@end
@interface INCallRecord : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithIdentifier:(NSString *)identifier
                       dateCreated:(nullable NSDate *)dateCreated
                    callRecordType:(INCallRecordType)callRecordType
                    callCapability:(INCallCapability)callCapability
                      callDuration:(nullable NSNumber *)callDuration
                            unseen:(nullable NSNumber *)unseen
                      participants:(nullable NSArray<INPerson *> *)participants
                     numberOfCalls:(nullable NSNumber *)numberOfCalls
                 isCallerIdBlocked:(nullable NSNumber *)isCallerIdBlocked NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
- (instancetype)initWithIdentifier:(NSString *)identifier
                       dateCreated:(nullable NSDate *)dateCreated
                    callRecordType:(INCallRecordType)callRecordType
                    callCapability:(INCallCapability)callCapability
                      callDuration:(nullable NSNumber *)callDuration
                            unseen:(nullable NSNumber *)unseen NS_REFINED_FOR_SWIFT;
- (instancetype)initWithIdentifier:(NSString *)identifier
                       dateCreated:(nullable NSDate *)dateCreated
                    callRecordType:(INCallRecordType)callRecordType
                    callCapability:(INCallCapability)callCapability
                      callDuration:(nullable NSNumber *)callDuration
                            unseen:(nullable NSNumber *)unseen
                     numberOfCalls:(nullable NSNumber *)numberOfCalls NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nonatomic) NSString *identifier;
@property (readonly, copy, nullable, nonatomic) NSDate *dateCreated;
@property (readonly, assign, nonatomic) INCallRecordType callRecordType;
@property (readonly, copy, nullable, nonatomic) NSNumber *callDuration NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *unseen NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INCallCapability callCapability;
@property (readonly, copy, nullable, nonatomic) NSNumber *numberOfCalls NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *isCallerIdBlocked NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSArray<INPerson *> *participants ;
@end
@interface INDoubleResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedValue:(double)resolvedValue NS_SWIFT_NAME(success(with:));
+ (instancetype)confirmationRequiredWithValueToConfirm:(nullable NSNumber *)valueToConfirm NS_REFINED_FOR_SWIFT;
@end
@interface INMediaUserContext : INUserContext
- (instancetype)init;
@property (readwrite, assign, nonatomic) INMediaUserContextSubscriptionStatus subscriptionStatus;
@property (nullable, readwrite, copy, nonatomic) NSNumber *numberOfLibraryItems NS_REFINED_FOR_SWIFT;
@end
@interface INDeleteTasksIntent : INIntent
- (instancetype)initWithTaskList:(nullable INTaskList *)taskList
                           tasks:(nullable NSArray<INTask *> *)tasks
                             all:(nullable NSNumber *)all NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) INTaskList *taskList;
@property (readonly, copy, nullable, nonatomic) NSArray<INTask *> *tasks;
@property (readonly, copy, nullable, nonatomic) NSNumber *all NS_REFINED_FOR_SWIFT;
@end
@interface INGetCarPowerLevelStatusIntentResponse : INIntentResponse
- (id)init NS_UNAVAILABLE;
- (instancetype)initWithCode:(INGetCarPowerLevelStatusIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity NS_DESIGNATED_INITIALIZER;
@property (readonly, nonatomic) INGetCarPowerLevelStatusIntentResponseCode code;
@property (readwrite, copy, nullable, nonatomic) NSString *carIdentifier ;
@property (readwrite, copy, nullable, nonatomic) NSNumber *fuelPercentRemaining NS_REFINED_FOR_SWIFT;
@property (readwrite, copy, nullable, nonatomic) NSNumber *chargePercentRemaining NS_REFINED_FOR_SWIFT;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *distanceRemaining;
@property (readwrite, copy, nullable, nonatomic) NSNumber *charging NS_REFINED_FOR_SWIFT ;
@property (readwrite, copy, nullable, nonatomic) NSNumber *minutesToFull NS_REFINED_FOR_SWIFT ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *maximumDistance ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *distanceRemainingElectric ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *maximumDistanceElectric ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *distanceRemainingFuel ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *maximumDistanceFuel ;
@property (readwrite, copy, nullable, nonatomic) NSDictionary<NSString *, id> *consumptionFormulaArguments ;
@property (readwrite, copy, nullable, nonatomic) NSDictionary<NSString *, id> *chargingFormulaArguments ;
@property (readwrite, copy, nullable, nonatomic) NSDateComponents *dateOfLastStateUpdate ;
@property (readwrite, copy, nullable, nonatomic) INCarChargingConnectorType activeConnector ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *maximumBatteryCapacity ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *currentBatteryCapacity ;
@property (readwrite, copy, nullable, nonatomic) NSMeasurement *minimumBatteryCapacity ;
@end
@interface INSearchForPhotosIntentResponse : INIntentResponse
- (id)init NS_UNAVAILABLE;
- (instancetype)initWithCode:(INSearchForPhotosIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity NS_DESIGNATED_INITIALIZER;
@property (readonly, nonatomic) INSearchForPhotosIntentResponseCode code;
@property (readwrite, copy, nullable, nonatomic) NSNumber *searchResultsCount NS_REFINED_FOR_SWIFT;
@end
@interface INSnoozeTasksIntent : INIntent
- (instancetype)initWithTasks:(nullable NSArray<INTask *> *)tasks
              nextTriggerTime:(nullable INDateComponentsRange *)nextTriggerTime
                          all:(nullable NSNumber *)all NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSArray<INTask *> *tasks;
@property (readonly, copy, nullable, nonatomic) INDateComponentsRange *nextTriggerTime;
@property (readonly, copy, nullable, nonatomic) NSNumber *all NS_REFINED_FOR_SWIFT;
@end
@interface INSaveProfileInCarIntent : INIntent
- (instancetype)initWithProfileNumber:(nullable NSNumber *)profileNumber
                          profileName:(nullable NSString *)profileName NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
@property (readonly, copy, nullable, nonatomic) NSNumber *profileNumber NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSString *profileName ;
@end
NS_SWIFT_NAME(INMediaDestinationReference)
@interface INMediaDestination : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)libraryDestination;
+ (instancetype)playlistDestinationWithName:(NSString *)playlistName;
@property (readonly, assign, nonatomic) INMediaDestinationType mediaDestinationType;
@property (readonly, copy, nullable, nonatomic) NSString *playlistName;
@end
@interface INStartWorkoutIntent : INIntent
- (instancetype)initWithWorkoutName:(nullable INSpeakableString *)workoutName
                          goalValue:(nullable NSNumber *)goalValue
                workoutGoalUnitType:(INWorkoutGoalUnitType)workoutGoalUnitType
                workoutLocationType:(INWorkoutLocationType)workoutLocationType
                        isOpenEnded:(nullable NSNumber *)isOpenEnded NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) INSpeakableString *workoutName;
@property (readonly, copy, nullable, nonatomic) NSNumber *goalValue NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INWorkoutGoalUnitType workoutGoalUnitType;
@property (readonly, assign, nonatomic) INWorkoutLocationType workoutLocationType;
@property (readonly, copy, nullable, nonatomic) NSNumber *isOpenEnded NS_REFINED_FOR_SWIFT;
@end
@interface INRestaurantReservation : INReservation <NSCopying, NSSecureCoding>
- (instancetype)initWithItemReference:(INSpeakableString *)itemReference
                    reservationNumber:(nullable NSString *)reservationNumber
                          bookingTime:(nullable NSDate *)bookingTime
                    reservationStatus:(INReservationStatus)reservationStatus
                reservationHolderName:(nullable NSString *)reservationHolderName
                              actions:(nullable NSArray<INReservationAction *> *)actions
                                  URL:(nullable NSURL *)URL
                  reservationDuration:(INDateComponentsRange *)reservationDuration
                            partySize:(nullable NSNumber *)partySize
                   restaurantLocation:(CLPlacemark *)restaurantLocation NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
- (instancetype)initWithItemReference:(INSpeakableString *)itemReference
                    reservationNumber:(nullable NSString *)reservationNumber
                          bookingTime:(nullable NSDate *)bookingTime
                    reservationStatus:(INReservationStatus)reservationStatus
                reservationHolderName:(nullable NSString *)reservationHolderName
                              actions:(nullable NSArray<INReservationAction *> *)actions
                  reservationDuration:(INDateComponentsRange *)reservationDuration
                            partySize:(nullable NSNumber *)partySize
                   restaurantLocation:(CLPlacemark *)restaurantLocation NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nonatomic) INDateComponentsRange *reservationDuration;
@property (readonly, copy, nullable, nonatomic) NSNumber *partySize NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nonatomic) CLPlacemark *restaurantLocation;
@end
@interface INBooleanResolutionResult : INIntentResolutionResult
+ (instancetype)successWithResolvedValue:(BOOL)resolvedValue NS_SWIFT_NAME(success(with:));
+ (instancetype)confirmationRequiredWithValueToConfirm:(nullable NSNumber *)valueToConfirm NS_REFINED_FOR_SWIFT;
@end
NS_SWIFT_NAME(INShortcutReference)
@interface INShortcut : NSObject <NSSecureCoding, NSCopying>
@property (readonly, copy, nullable, nonatomic) INIntent *intent;
@property (readonly, strong, nullable, nonatomic) NSUserActivity *userActivity;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (nullable instancetype)initWithIntent:(INIntent *)intent;
- (instancetype)initWithUserActivity:(NSUserActivity *)userActivity;
@end
@interface INLodgingReservation : INReservation <NSCopying, NSSecureCoding>
- (instancetype)initWithItemReference:(INSpeakableString *)itemReference
                    reservationNumber:(nullable NSString *)reservationNumber
                          bookingTime:(nullable NSDate *)bookingTime
                    reservationStatus:(INReservationStatus)reservationStatus
                reservationHolderName:(nullable NSString *)reservationHolderName
                              actions:(nullable NSArray<INReservationAction *> *)actions
                                  URL:(nullable NSURL *)URL
              lodgingBusinessLocation:(CLPlacemark *)lodgingBusinessLocation
                  reservationDuration:(INDateComponentsRange *)reservationDuration
                       numberOfAdults:(nullable NSNumber *)numberOfAdults
                     numberOfChildren:(nullable NSNumber *)numberOfChildren NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT ;
- (instancetype)initWithItemReference:(INSpeakableString *)itemReference
                    reservationNumber:(nullable NSString *)reservationNumber
                          bookingTime:(nullable NSDate *)bookingTime
                    reservationStatus:(INReservationStatus)reservationStatus
                reservationHolderName:(nullable NSString *)reservationHolderName
                              actions:(nullable NSArray<INReservationAction *> *)actions
              lodgingBusinessLocation:(CLPlacemark *)lodgingBusinessLocation
                  reservationDuration:(INDateComponentsRange *)reservationDuration
                       numberOfAdults:(nullable NSNumber *)numberOfAdults
                     numberOfChildren:(nullable NSNumber *)numberOfChildren NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nonatomic) CLPlacemark *lodgingBusinessLocation;
@property (readonly, copy, nonatomic) INDateComponentsRange *reservationDuration;
@property (readonly, copy, nullable, nonatomic) NSNumber *numberOfAdults NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *numberOfChildren NS_REFINED_FOR_SWIFT;
@end
@interface INGetCarLockStatusIntentResponse : INIntentResponse
- (id)init NS_UNAVAILABLE;
- (instancetype)initWithCode:(INGetCarLockStatusIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity NS_DESIGNATED_INITIALIZER;
@property (readonly, nonatomic) INGetCarLockStatusIntentResponseCode code;
@property (readwrite, copy, nullable, nonatomic) NSNumber *locked NS_REFINED_FOR_SWIFT;
@end
@interface INFocusStatus : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithIsFocused:(nullable NSNumber *)isFocused NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSNumber *isFocused NS_REFINED_FOR_SWIFT;
@end
@interface INSetRadioStationIntent : INIntent
- (instancetype)initWithRadioType:(INRadioType)radioType
                        frequency:(nullable NSNumber *)frequency
                      stationName:(nullable NSString *)stationName
                          channel:(nullable NSString *)channel
                     presetNumber:(nullable NSNumber *)presetNumber NS_DESIGNATED_INITIALIZER NS_REFINED_FOR_SWIFT;
@property (readonly, assign, nonatomic) INRadioType radioType;
@property (readonly, copy, nullable, nonatomic) NSNumber *frequency NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nullable, nonatomic) NSString *stationName;
@property (readonly, copy, nullable, nonatomic) NSString *channel;
@property (readonly, copy, nullable, nonatomic) NSNumber *presetNumber NS_REFINED_FOR_SWIFT;
@end
@interface INStartPhotoPlaybackIntentResponse : INIntentResponse
- (id)init NS_UNAVAILABLE;
- (instancetype)initWithCode:(INStartPhotoPlaybackIntentResponseCode)code userActivity:(nullable NSUserActivity *)userActivity NS_DESIGNATED_INITIALIZER;
@property (readonly, nonatomic) INStartPhotoPlaybackIntentResponseCode code;
@property (readwrite, copy, nullable, nonatomic) NSNumber *searchResultsCount NS_REFINED_FOR_SWIFT;
@end

NS_ASSUME_NONNULL_END
