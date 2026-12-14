/*
 * mOS — a parte C/ObjC do MapKit e do CoreLocation que o _MapKit_SwiftUI (../MapKitSwiftUIOnda12*.swift) usa. No SDK
 * ela vem dos módulos MapKit e _LocationEssentials/CoreLocation, que o mOS não tem em Swift; os nomes são os do SDK,
 * para o mangling sair igual (So22CLLocationCoordinate2DV, So18MKCoordinateRegiona, So9MKMapItemC...).
 *
 * As classes são as do libSystem (userland/libsystem/mapkit.c: MKMapItem, MKPlacemark, MKMapCamera, MKCircle;
 * vscode_fwclasses.c: CLLocation). MKPolygon, MKPolyline, MKRoute, MKLookAroundScene e CLHeading não existem lá: ficam
 * weak_import, e o Swift só manda mensagem a uma instância depois de conferir respondsToSelector:. Só este framework
 * lê o arquivo.
 */
#pragma once
#import <Foundation/Foundation.h>

#ifndef NS_TYPED_ENUM
#define NS_TYPED_ENUM __attribute__((swift_wrapper(struct)))
#endif

NS_ASSUME_NONNULL_BEGIN

/* CoreLocation (CLLocation.h) */
typedef double CLLocationDegrees;
typedef double CLLocationDistance;
typedef double CLLocationDirection;

typedef struct CLLocationCoordinate2D {
    CLLocationDegrees latitude;
    CLLocationDegrees longitude;
} CLLocationCoordinate2D;

__attribute__((weak_import)) @interface CLLocation : NSObject
@end

__attribute__((weak_import)) @interface CLHeading : NSObject
@end

/* MapKit (MKGeometry.h) */
typedef struct {
    CLLocationDegrees latitudeDelta;
    CLLocationDegrees longitudeDelta;
} MKCoordinateSpan;

typedef struct {
    CLLocationCoordinate2D center;
    MKCoordinateSpan span;
} MKCoordinateRegion;

typedef struct {
    double x;
    double y;
} MKMapPoint;

typedef struct {
    double width;
    double height;
} MKMapSize;

typedef struct {
    MKMapPoint origin;
    MKMapSize size;
} MKMapRect;

/* MKMapView.h e MKLookAroundViewController.h */
typedef NS_ENUM(NSInteger, MKOverlayLevel) {
    MKOverlayLevelAboveRoads = 0,
    MKOverlayLevelAboveLabels
};

typedef NS_ENUM(NSInteger, MKLookAroundBadgePosition) {
    MKLookAroundBadgePositionTopLeading = 0,
    MKLookAroundBadgePositionTopTrailing,
    MKLookAroundBadgePositionBottomTrailing
};

/* MKPointOfInterestCategory.h */
typedef NSString *MKPointOfInterestCategory NS_TYPED_ENUM;

/* as classes: só o que o Swift chama (anulável aqui, porque o libSystem pode devolver nil onde o SDK promete objeto) */
__attribute__((weak_import)) @interface MKPlacemark : NSObject
@property (nonatomic, readonly) CLLocationCoordinate2D coordinate;
@property (nonatomic, readonly, copy, nullable) NSString *title;
@property (nonatomic, readonly, copy, nullable) NSString *locality;
@property (nonatomic, readonly, copy, nullable) NSString *country;
@end

__attribute__((weak_import)) @interface MKMapItem : NSObject
@property (nonatomic, readonly, nullable) MKPlacemark *placemark;
@property (nonatomic, copy, nullable) NSString *name;
@property (nonatomic, copy, nullable) NSString *phoneNumber;
@property (nonatomic, copy, nullable) NSURL *url;
@property (nonatomic, copy, nullable) MKPointOfInterestCategory pointOfInterestCategory;
@end

__attribute__((weak_import)) @interface MKMapCamera : NSObject
@property (nonatomic) CLLocationCoordinate2D centerCoordinate;
@property (nonatomic) CLLocationDistance centerCoordinateDistance;
@property (nonatomic) CLLocationDistance altitude;
@property (nonatomic) CLLocationDirection heading;
@property (nonatomic) double pitch;
@end

__attribute__((weak_import)) @interface MKShape : NSObject
@end

__attribute__((weak_import)) @interface MKMultiPoint : MKShape
- (MKMapPoint *)points;
@property (nonatomic, readonly) NSUInteger pointCount;
@end

__attribute__((weak_import)) @interface MKPolyline : MKMultiPoint
@end

__attribute__((weak_import)) @interface MKPolygon : MKMultiPoint
@end

__attribute__((weak_import)) @interface MKCircle : MKShape
@property (nonatomic, readonly) CLLocationCoordinate2D coordinate;
@property (nonatomic, readonly) CLLocationDistance radius;
@end

__attribute__((weak_import)) @interface MKRoute : NSObject
@property (nonatomic, readonly, nullable) MKPolyline *polyline;
@property (nonatomic, readonly, copy, nullable) NSString *name;
@end

__attribute__((weak_import)) @interface MKLookAroundScene : NSObject <NSCopying>
@end

NS_ASSUME_NONNULL_END
