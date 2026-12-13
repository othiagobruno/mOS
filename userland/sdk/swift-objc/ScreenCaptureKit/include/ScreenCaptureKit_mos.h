/*
 * mOS — a parte ObjC do ScreenCaptureKit que o overlay Swift (../ScreenCaptureKit.swift) usa, com os nomes, os
 * seletores e os valores da Apple. As classes são as do libSystem do mOS (sck_core.c, screencapturekit.c,
 * sck_picker_recording.c). Como no SDK, SCContentSharingPickerConfiguration e os membros que o overlay refina ficam
 * escondidos do Swift (NS_REFINED_FOR_SWIFT): o struct do overlay toma o nome, e os nomes mangled saem iguais aos da
 * Apple ($s16ScreenCaptureKit35SCContentSharingPickerConfigurationV..., $sSo22SCContentSharingPickerC16ScreenCaptureKitE...).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSUInteger, SCContentSharingPickerMode) {
    SCContentSharingPickerModeSingleWindow = 1 << 0,
    SCContentSharingPickerModeMultipleWindows = 1 << 1,
    SCContentSharingPickerModeSingleApplication = 1 << 2,
    SCContentSharingPickerModeMultipleApplications = 1 << 3,
    SCContentSharingPickerModeSingleDisplay = 1 << 4,
};

@interface SCStream : NSObject
@end

NS_REFINED_FOR_SWIFT
@interface SCContentSharingPickerConfiguration : NSObject
- (instancetype)init;   /* não nulo, como no SDK: o overlay cria a cópia ObjC com __SCContentSharingPickerConfiguration() */
@property (nonatomic, assign) SCContentSharingPickerMode allowedPickerModes;
@property (nonatomic, strong) NSArray<NSNumber *> *excludedWindowIDs;
@property (nonatomic, strong) NSArray<NSString *> *excludedBundleIDs;
@property (nonatomic, assign) BOOL allowsChangingSelectedContent;
@property (nonatomic, assign) BOOL showsMicrophoneControl;
@property (nonatomic, assign) BOOL showsCameraControl;
@end

@interface SCContentSharingPicker : NSObject
- (instancetype)init __attribute__((unavailable("use +sharedPicker")));
@property (class, readonly) SCContentSharingPicker *sharedPicker;
@property (nonatomic, copy) SCContentSharingPickerConfiguration *defaultConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, nullable, strong) NSNumber *maximumStreamCount NS_REFINED_FOR_SWIFT;
@property (nonatomic, assign, getter=isActive) BOOL active;
- (void)setConfiguration:(nullable SCContentSharingPickerConfiguration *)pickerConfig forStream:(SCStream *)stream NS_REFINED_FOR_SWIFT;
- (void)present;
- (void)presentPickerForStream:(SCStream *)stream;
@end

NS_ASSUME_NONNULL_END
