/*
 * mOS — onda 12 da cobertura do SDK: a parte ObjC do AVAssetWriterInput que os receptores Swift do macOS 26
 * (../AVFoundationOnda12Escrita.swift) usam, com os nomes e os seletores da Apple. As classes e os métodos são os do
 * libSystem do mOS (userland/libsystem/avwriter.c). Só o overlay Swift lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreMedia_mos.h>
#include <CoreVideo_mos.h>
#include "AVFoundation_onda11.h"

NS_ASSUME_NONNULL_BEGIN

@interface AVAssetWriterInput : NSObject
@property (nonatomic, readonly) AVMediaType mediaType;
@property (nonatomic, readonly, getter=isReadyForMoreMediaData) BOOL readyForMoreMediaData;
- (BOOL)appendSampleBuffer:(CMSampleBufferRef)sampleBuffer;
- (void)markAsFinished;
@end

@interface AVAssetWriterInputPixelBufferAdaptor : NSObject
+ (instancetype)assetWriterInputPixelBufferAdaptorWithAssetWriterInput:(AVAssetWriterInput *)input
                                           sourcePixelBufferAttributes:(nullable NSDictionary<NSString *, id> *)attributes;
@property (nonatomic, readonly, nullable) NSDictionary<NSString *, id> *sourcePixelBufferAttributes;
@property (nonatomic, readonly, nullable) CVPixelBufferPoolRef pixelBufferPool;
- (BOOL)appendPixelBuffer:(CVPixelBufferRef)pixelBuffer withPresentationTime:(CMTime)presentationTime;
@end

@interface AVAssetWriter (AVMOSOnda12)
@property (nonatomic, readonly) NSArray<AVAssetWriterInput *> *inputs;
@end

NS_ASSUME_NONNULL_END
