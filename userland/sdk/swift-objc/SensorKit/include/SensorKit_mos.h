/*
 * mOS — a parte ObjC do SensorKit (e das amostras do CoreMotion que ele entrega) que o overlay Swift
 * (../SensorKitOnda12.swift) usa, com os nomes, os valores e os nomes Swift (NS_REFINED_FOR_SWIFT / NS_SWIFT_NAME) do
 * SDK da Apple, para os nomes mangled saírem iguais ($s9SensorKit..., So14SRAbsoluteTimea, So21SRAuthorizationStatusV).
 * As classes de amostra só existem no SensorKit do Mac Catalyst; o overlay só as cita em tipos associados e em
 * extensões, sem precisar delas no link. As constantes SRSensor* e SRErrorDomain vêm do libSystem
 * (sensorkit_consts_sdk.c). Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>

#ifndef NS_REFINED_FOR_SWIFT
#define NS_REFINED_FOR_SWIFT __attribute__((swift_private))
#endif
#ifndef NS_TYPED_EXTENSIBLE_ENUM
#define NS_TYPED_EXTENSIBLE_ENUM __attribute__((swift_wrapper(struct)))
#endif

NS_ASSUME_NONNULL_BEGIN

typedef CFTimeInterval SRAbsoluteTime __attribute__((swift_wrapper(struct)));   /* SwiftWrapper nas notas de API do SDK: So14SRAbsoluteTimea */

typedef NS_ENUM(NSInteger, SRAuthorizationStatus) {
    SRAuthorizationStatusNotDetermined = 0,
    SRAuthorizationStatusAuthorized,
    SRAuthorizationStatusDenied,
};

extern NSString *const SRErrorDomain;
/* SRErrorCode (NS_ERROR_ENUM no SDK): o overlay monta o NSError com o domínio e o código */
enum {
    SRErrorInvalidEntitlement = 0,
    SRErrorNoAuthorization = 1,
    SRErrorDataInaccessible = 2,
    SRErrorFetchRequestInvalid = 3,
    SRErrorPromptDeclined = 4,
};

typedef NSString *SRSensor NS_TYPED_EXTENSIBLE_ENUM;
extern SRSensor const SRSensorAmbientLightSensor;
extern SRSensor const SRSensorAccelerometer;
extern SRSensor const SRSensorRotationRate;
extern SRSensor const SRSensorVisits;
extern SRSensor const SRSensorPedometerData;
extern SRSensor const SRSensorDeviceUsageReport;
extern SRSensor const SRSensorMessagesUsageReport;
extern SRSensor const SRSensorPhoneUsageReport;
extern SRSensor const SRSensorOnWristState;
extern SRSensor const SRSensorKeyboardMetrics;
extern SRSensor const SRSensorSiriSpeechMetrics;
extern SRSensor const SRSensorTelephonySpeechMetrics;
extern SRSensor const SRSensorAmbientPressure;
extern SRSensor const SRSensorMediaEvents;
extern SRSensor const SRSensorWristTemperature;
extern SRSensor const SRSensorHeartRate;
extern SRSensor const SRSensorFaceMetrics;
extern SRSensor const SRSensorOdometer;
extern SRSensor const SRSensorElectrocardiogram;
extern SRSensor const SRSensorPhotoplethysmogram;
extern SRSensor const SRSensorAcousticSettings;
extern SRSensor const SRSensorSleepSessions;
extern SRSensor const SRSensorHeadphoneMotion;
extern SRSensor const SRSensorHeadphoneSettings;

@interface SRDevice : NSObject
@property (readonly, copy) NSString *name;
@property (readonly, copy) NSString *model;
@property (readonly, copy) NSString *systemName;
@property (readonly, copy) NSString *systemVersion;
@end
@interface SRSourceDevice : NSObject
@end
@interface SRFetchRequest : NSObject
@property SRAbsoluteTime from;
@property SRAbsoluteTime to;
@property (strong) SRDevice *device;
@end
@interface SRDeletionRecord : NSObject
@end

/* ---------------------------------------------------------------- amostras (tipos associados de cada sensor) */
@interface SRAmbientLightSample : NSObject
@end
@interface SRVisit : NSObject
@end
@interface SRDeviceUsageReport : NSObject
@end
@interface SRMessagesUsageReport : NSObject
@end
@interface SRPhoneUsageReport : NSObject
@end
@interface SRWristDetection : NSObject
@end
@interface SRKeyboardMetrics : NSObject
@end
@interface SRSpeechMetrics : NSObject
@end
@interface SRMediaEvent : NSObject
@end
@interface SRWristTemperature : NSObject
@end
@interface SRWristTemperatureSession : NSObject
@property (nonatomic, copy, readonly) NSEnumerator<SRWristTemperature *> *temperatures NS_REFINED_FOR_SWIFT;
@end
@interface SRFaceMetrics : NSObject
@end
@interface SRAcousticSettings : NSObject
@property (nonatomic, strong, readonly, nullable) NSNumber *headphoneSafetyAudioLevel NS_REFINED_FOR_SWIFT;   /* refinada pelo overlay, como nas notas de API do SDK */
@end
@interface SRSleepSession : NSObject
@end
@interface SRHeadphoneSettings : NSObject
@end
@interface SRElectrocardiogramSample : NSObject
@end
@interface SRPhotoplethysmogramSample : NSObject
@end
@interface SRPhotoplethysmogramOpticalSample : NSObject
@property (nonatomic, readonly, strong, nullable) NSNumber *normalizedReflectance NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, strong, nullable) NSNumber *whiteNoise NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, strong, nullable) NSNumber *pinkNoise NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, strong, nullable) NSNumber *backgroundNoise NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, strong, nullable) NSNumber *backgroundNoiseOffset NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- CoreMotion (amostras de movimento e de saúde) */
@interface CMLogItem : NSObject
@end
@interface CMPedometerData : NSObject
@end
@interface CMHighFrequencyHeartRateData : NSObject
@end
@interface CMOdometerData : NSObject
@end
@interface CMRecordedAccelerometerData : CMLogItem
@end
@interface CMRecordedRotationRateData : CMLogItem
@end
@interface CMRecordedPressureData : CMLogItem
@end
@interface CMRecordedDeviceMotion : CMLogItem
@end

NS_ASSUME_NONNULL_END
