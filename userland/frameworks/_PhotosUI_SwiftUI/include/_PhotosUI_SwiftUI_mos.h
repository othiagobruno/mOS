/*
 * mOS — a parte ObjC do Photos e do PhotosUI que o _PhotosUI_SwiftUI (../PhotosUISwiftUIOnda14*.swift) usa. Os nomes
 * são os do SDK, para o mangling sair igual (So14PHPhotoLibraryC, So7PHAssetC, So11PHLivePhotoC,
 * So20PHPickerCapabilitiesV). As classes estão no Photos.framework do mOS (userland/frameworks/Photos/Photos.m),
 * chamado pelo runtime: ficam weak_import.
 *
 * PHPhotoLibrary e PHPickerCapabilities também estão no PhotosUI.h do mOS (sdk/swift-objc/sdk/PhotosUI), cópia do
 * subconjunto que este framework lê: o módulo PhotosUI (o clang e o overlay Swift) importa o UIKit, e o UIKit não
 * convive com o AppKit do sdk-include do SwiftUI (UIView, UIColor, UIImage e UIViewController declarados lá como
 * NSObject; o clang recusa as duas definições no mesmo módulo). Só este framework lê o arquivo; quando o PhotosUI puder
 * ser importado junto com o SwiftUI, as duas declarações saem daqui.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/* PHAsset.h: só o que o seletor lê. No Photos do mOS o identificador local é o caminho do arquivo na biblioteca */
__attribute__((weak_import)) @interface PHFetchResult : NSObject
@property (readonly) NSUInteger count;
- (id)objectAtIndex:(NSUInteger)index;
@end

__attribute__((weak_import)) @interface PHAsset : NSObject
@property (nonatomic, readonly, copy) NSString *localIdentifier;
@property (nonatomic, readonly) NSInteger mediaType;
@property (nonatomic, readonly) NSUInteger mediaSubtypes;
@property (nonatomic, readonly, nullable) NSDate *creationDate;
+ (PHFetchResult *)fetchAssetsWithOptions:(nullable id)options;
+ (PHFetchResult *)fetchAssetsWithLocalIdentifiers:(NSArray<NSString *> *)identifiers options:(nullable id)options;
@end

/* PHLivePhoto.h */
__attribute__((weak_import)) @interface PHLivePhoto : NSObject
@end

/* PHPhotoLibrary.h: a biblioteca e a autorização (Photos.m: +authorizationStatus e +requestAuthorization:, pelo TCC
 * kTCCServicePhotos; 3 = autorizado, 4 = limitado) */
__attribute__((weak_import)) @interface PHPhotoLibrary : NSObject
+ (PHPhotoLibrary *)sharedPhotoLibrary;
+ (NSInteger)authorizationStatus;
+ (void)requestAuthorization:(void (^)(NSInteger status))handler;
@end

/* PHPicker.h: o que o seletor deixa desligar (photosPickerDisabledCapabilities) */
typedef NS_OPTIONS(NSUInteger, PHPickerCapabilities) {
    PHPickerCapabilitiesNone = 0,
    PHPickerCapabilitiesSearch = 1 << 0,
    PHPickerCapabilitiesStagingArea = 1 << 1,
    PHPickerCapabilitiesCollectionNavigation = 1 << 2,
    PHPickerCapabilitiesSelectionActions = 1 << 3,
    PHPickerCapabilitiesSensitivityAnalysisIntervention = 1 << 4,
};

NS_ASSUME_NONNULL_END
