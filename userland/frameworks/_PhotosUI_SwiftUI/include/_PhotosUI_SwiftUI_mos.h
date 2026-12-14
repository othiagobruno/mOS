/*
 * mOS — a parte ObjC do Photos que o _PhotosUI_SwiftUI (../PhotosUISwiftUIOnda14*.swift) usa e que o cabeçalho do
 * PhotosUI do mOS (sdk/swift-objc/sdk/PhotosUI/PhotosUI.h, que só traz PHPhotoLibrary e os PHPicker*) não declara. Os
 * nomes são os do SDK, para o mangling sair igual (So7PHAssetC, So11PHLivePhotoC). As classes estão no Photos.framework
 * do mOS (userland/frameworks/Photos/Photos.m), chamado pelo runtime: ficam weak_import. Só este framework lê o arquivo;
 * se o PhotosUI.h do mOS passar a declarar uma delas, a declaração sai daqui.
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

/* PHPicker.h (macOS 27): as opções de metadados do seletor */
typedef NS_OPTIONS(NSUInteger, PHPickerMetadataOptions) {
    PHPickerMetadataOptionsNone = 0,
    PHPickerMetadataOptionsRemoveLocation = 1 << 0,
    PHPickerMetadataOptionsRemoveCaptions = 1 << 1,
};

/* a autorização do PHPhotoLibrary (Photos.m: +authorizationStatus e +requestAuthorization:, pelo TCC
 * kTCCServicePhotos; 3 = autorizado). A classe é declarada no PhotosUI.h do mOS só com sharedPhotoLibrary */
@interface NSObject (MOSPhotosPickerAutorizacao)
+ (NSInteger)authorizationStatus;
+ (void)requestAuthorization:(void (^)(NSInteger status))handler;
@end

NS_ASSUME_NONNULL_END
