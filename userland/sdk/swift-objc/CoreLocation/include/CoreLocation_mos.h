/*
 * mOS — a parte C/ObjC que o overlay Swift do CoreLocation (../CoreLocationOnda14*.swift) cita, com os nomes e os
 * valores dos headers públicos do SDK (CLLocation.h, CLRegion.h, CLPlacemark.h, CLLocationManager.h, CLError.h,
 * CLErrorDomain.h, CLBeaconIdentityConstraint.h, CLMonitoringEvent.h). Só entram os seletores que o libSystem tem
 * (wa_small_fw.c, fw_small.c, vscode_fwclasses.c) e o overlay usa. As constantes são as de
 * userland/libsystem/compat_agentes.c (kCLErrorDomain) e corelocation_chaves_sdk.c (kCLErrorUserInfoAlternateRegionKey).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 * Atenção: HealthKit_mos.h e WeatherKit_mos.h declaram CLLocation, e TelephonyMessagingKit_mos.h declara
 * CLLocationCoordinate2D; um overlay que importe um deles e este módulo ao mesmo tempo precisa trocar a declaração
 * local por @import CoreLocation.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- CLLocation.h */
typedef double CLLocationDegrees;
typedef double CLLocationAccuracy;
typedef double CLLocationSpeed;
typedef double CLLocationDirection;
typedef double CLLocationDistance;
typedef struct CLLocationCoordinate2D {
    CLLocationDegrees latitude;
    CLLocationDegrees longitude;
} CLLocationCoordinate2D;

@interface CLLocation : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithLatitude:(CLLocationDegrees)latitude longitude:(CLLocationDegrees)longitude;
@property (readonly, nonatomic) CLLocationCoordinate2D coordinate;
@property (readonly, copy, nonatomic) NSDate *timestamp;
@end

/* NSValue com CLLocationCoordinate2D: o NSValue do libSystem (coreanimation.c) guarda bytes com o @encode da Apple */
@interface NSValue (CLMOSOnda14)
+ (NSValue *)valueWithBytes:(const void *)value objCType:(const char *)type;
- (void)getValue:(void *)value size:(NSUInteger)size;
@property (readonly) const char *objCType NS_RETURNS_INNER_POINTER;
@end

/* ---------------------------------------------------------------- CLRegion.h / CLPlacemark.h */
@interface CLRegion : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nonatomic) NSString *identifier;
@end

@interface CLPlacemark : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nonatomic, nullable) CLLocation *location;
@property (readonly, copy, nonatomic, nullable) NSString *name;
@end

/* ---------------------------------------------------------------- CLLocationManager.h */
typedef NS_ENUM(int, CLAuthorizationStatus) {
    kCLAuthorizationStatusNotDetermined = 0,
    kCLAuthorizationStatusRestricted = 1,
    kCLAuthorizationStatusDenied = 2,
    kCLAuthorizationStatusAuthorizedAlways = 3,
    kCLAuthorizationStatusAuthorizedWhenInUse = 4,
};

@interface CLLocationManager : NSObject
+ (CLAuthorizationStatus)authorizationStatus;
@property (readonly, nonatomic) CLAuthorizationStatus authorizationStatus;
@property (readonly, copy, nonatomic, nullable) CLLocation *location;
- (void)requestWhenInUseAuthorization;
@end

/* ---------------------------------------------------------------- CLErrorDomain.h / CLError.h */
extern NSString *const kCLErrorDomain;
extern NSString *const kCLErrorUserInfoAlternateRegionKey;
/* NS_ERROR_ENUM no SDK: o Swift sintetiza a struct CLError (SC7CLErrorLeV) com o Code */
typedef enum __attribute__((ns_error_domain(kCLErrorDomain))) __attribute__((enum_extensibility(open))) CLError : NSInteger CLError;
enum CLError : NSInteger {
    kCLErrorLocationUnknown = 0,
    kCLErrorDenied,
    kCLErrorNetwork,
    kCLErrorHeadingFailure,
    kCLErrorRegionMonitoringDenied,
    kCLErrorRegionMonitoringFailure,
    kCLErrorRegionMonitoringSetupDelayed,
    kCLErrorRegionMonitoringResponseDelayed,
    kCLErrorGeocodeFoundNoResult,
    kCLErrorGeocodeFoundPartialResult,
    kCLErrorGeocodeCanceled,
    kCLErrorDeferredFailed,
    kCLErrorDeferredNotUpdatingLocation,
    kCLErrorDeferredAccuracyTooLow,
    kCLErrorDeferredDistanceFiltered,
    kCLErrorDeferredCanceled,
    kCLErrorRangingUnavailable,
    kCLErrorRangingFailure,
    kCLErrorPromptDeclined,
    kCLErrorHistoricalLocationError,
};

/* ---------------------------------------------------------------- CLBeaconIdentityConstraint.h */
typedef uint16_t CLBeaconMajorValue;
typedef uint16_t CLBeaconMinorValue;
@interface CLBeaconIdentityConstraint : NSObject <NSCopying, NSSecureCoding>
@property (readonly, copy, nonatomic) NSUUID *UUID;
@property (readonly, copy, nonatomic, nullable) NSNumber *major NS_REFINED_FOR_SWIFT;
@property (readonly, copy, nonatomic, nullable) NSNumber *minor NS_REFINED_FOR_SWIFT;
@end

/* ---------------------------------------------------------------- CLMonitoringEvent.h */
typedef NS_ENUM(NSUInteger, CLMonitoringState) {
    CLMonitoringStateUnknown = 0,
    CLMonitoringStateSatisfied = 1,
    CLMonitoringStateUnsatisfied = 2,
    CLMonitoringStateUnmonitored = 3,
} NS_REFINED_FOR_SWIFT;

NS_ASSUME_NONNULL_END
