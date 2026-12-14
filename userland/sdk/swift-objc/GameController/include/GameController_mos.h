/*
 * mOS — a parte ObjC do GameController que o overlay Swift (../GameControllerOnda12.swift) usa, com os nomes, os
 * seletores, os valores e os nomes Swift (NS_REFINED_FOR_SWIFT / NS_SWIFT_NAME) do SDK da Apple, para os nomes mangled
 * saírem iguais ($s14GameController...). As classes são as do libSystem do mOS (gamecontroller.c e
 * gamecontroller_onda12.c). Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 * Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>

#ifndef NS_REFINED_FOR_SWIFT
#define NS_REFINED_FOR_SWIFT __attribute__((swift_private))
#endif

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- elementos físicos (GCPhysicalInputElement.h...) */
@protocol GCPhysicalInputElement <NSObject>
@property (readonly) NSSet<NSString *> *aliases;
@property (readonly, nullable) NSString *localizedName;
@property (readonly, nullable) NSString *sfSymbolsName;
@end
@protocol GCButtonElement <GCPhysicalInputElement>
@end
@protocol GCAxisElement <GCPhysicalInputElement>
@end
@protocol GCSwitchElement <GCPhysicalInputElement>
@end
@protocol GCDirectionPadElement <GCPhysicalInputElement>
@end

/* GCPhysicalInputElementCollection<Key, Element> do SDK: o Swift o vê como __GCPhysicalInputElementCollection e o
 * overlay o embrulha na struct genérica de mesmo nome */
NS_REFINED_FOR_SWIFT
@interface GCPhysicalInputElementCollection : NSObject <NSFastEnumeration>
@property (readonly) NSUInteger count;
- (nullable id)elementForAlias:(NSString *)alias;
- (NSEnumerator *)elementEnumerator;
@end

/* ---------------------------------------------------------------- GCControllerHomeButtonSettingsManager.h */
typedef NS_ENUM(NSInteger, GCControllerHomeButtonSettingSystemAction) {
    GCControllerHomeButtonSettingSystemActionUnavailable = -1,
    GCControllerHomeButtonSettingSystemActionOther = 0,
    GCControllerHomeButtonSettingSystemActionOpenCurrentApplication = 1,
    GCControllerHomeButtonSettingSystemActionDisabled = NSIntegerMax,
};
typedef NS_ENUM(NSInteger, GCControllerHomeButtonSettingInAppAction) {
    GCControllerHomeButtonSettingInAppActionUnavailable = -1,
    GCControllerHomeButtonSettingInAppActionDefault NS_SWIFT_NAME(systemDefault) = 0,
    GCControllerHomeButtonSettingInAppActionDefer = 1,
    GCControllerHomeButtonSettingInAppActionDisabled = NSIntegerMax,
};
typedef NS_ENUM(NSInteger, GCControllerHomeButtonSettingCustomizationStatus) {
    GCControllerHomeButtonSettingCustomizationDefault NS_SWIFT_NAME(systemDefault) = 0,
    GCControllerHomeButtonSettingCustomizationUser,
};
typedef NS_ENUM(NSInteger, GCControllerHomeButtonSettingsCustomizationActivity) {
    GCControllerHomeButtonSettingsCustomizeSystemActionActivity NS_SWIFT_NAME(customizeSystemAction) = 1,
    GCControllerHomeButtonSettingsCustomizeInAppActionActivity NS_SWIFT_NAME(customizeInAppAction),
};

@class GCControllerHomeButtonSettingsManager;
typedef void (^GCControllerHomeButtonSettingsDidChangeHandler)(GCControllerHomeButtonSettingsManager *) NS_REFINED_FOR_SWIFT;

NS_REFINED_FOR_SWIFT
@interface GCControllerHomeButtonSettingsManager : NSObject
- (instancetype)initWithQueue:(nullable dispatch_queue_t)queue;
- (instancetype)init;
@property (atomic, copy, nullable) GCControllerHomeButtonSettingsDidChangeHandler settingsDidChangeHandler;
- (BOOL)openControllerHomeButtonSettingsForActivity:(GCControllerHomeButtonSettingsCustomizationActivity)activity error:(NSError * __autoreleasing *)error;
- (GCControllerHomeButtonSettingSystemAction)readControllerHomeButtonSystemAction:(GCControllerHomeButtonSettingCustomizationStatus * _Nullable)customization withError:(NSError * _Nullable __autoreleasing * _Nullable)error;
- (GCControllerHomeButtonSettingInAppAction)readControllerHomeButtonInAppAction:(GCControllerHomeButtonSettingCustomizationStatus * _Nullable)customization withError:(NSError * _Nullable __autoreleasing * _Nullable)error;
@end

NS_ASSUME_NONNULL_END
