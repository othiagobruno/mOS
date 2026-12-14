/*
 * mOS — a parte C/ObjC que o overlay Swift do DockKit (../*.swift) usa. O DockKit.h do SDK não declara nada além do
 * próprio framework; a API Swift cita tipos do AVFoundation (AVCaptureDevice.DeviceType, AVCaptureDevice.Position,
 * AVMetadataObject), do CoreVideo (CVPixelBuffer), do Spatial (Vector3D, Rotation3D) e do simd. Os três do
 * AVFoundation ainda não estão no módulo AVFoundation do mOS: ficam aqui, com os nomes C e os swift_name do
 * MacOSX.sdk, para os nomes mangled (So25AVCaptureDeviceTypea, So23AVCaptureDevicePositionV, So16AVMetadataObjectC)
 * saírem iguais (o Swift mangla os tipos C pelo nome C). O importador não aninha um tipo numa classe de outro módulo
 * clang: o AVCaptureDevice.DeviceType e o AVCaptureDevice.Position são typealias do overlay (../DockKitOnda13.swift).
 * Se o AVFoundation do mOS passar a declará-los, saem daqui e de lá.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <simd/simd.h>
#include <AVFoundation_onda11.h>   /* AVCaptureDevice (módulo AVFoundation.Onda11) */
#include <CoreVideo_mos.h>         /* CVPixelBufferRef */
#include <Spatial_mos.h>           /* SPVector3D, SPRotation3D */

NS_ASSUME_NONNULL_BEGIN

/* AVCaptureDevice.h: o tipo de dispositivo é uma string (AVCaptureDeviceTypeBuiltInWideAngleCamera...) */
typedef NSString *AVCaptureDeviceType __attribute__((swift_wrapper(struct)));

typedef NS_ENUM(NSInteger, AVCaptureDevicePosition) {
    AVCaptureDevicePositionUnspecified = 0,
    AVCaptureDevicePositionBack = 1,
    AVCaptureDevicePositionFront = 2,
};

/* AVMetadataObject.h: a classe existe no libSystem (classes_corpus.c); o overlay só a passa adiante */
@interface AVMetadataObject : NSObject
@end

NS_ASSUME_NONNULL_END
