/*
 * mOS — a parte ObjC/C que o overlay Swift do ImmersiveMediaSupport (../ImmersiveMediaSupportOnda8*.swift) cita. No SDK
 * da Apple estes tipos vêm do ModelIO (MDLMesh, MDLAsset), do CoreVideo (CVBufferRef, So11CVBufferRefa), do CoreMedia
 * (CMSampleBufferRef, So17CMSampleBufferRefa) e do AVFoundation (AVURLAsset, AVMetadataItem); o mOS ainda não tem esses
 * módulos clang completos, então o cabeçalho declara o nome, o layout e os seletores que o overlay usa. Os objetos são
 * os do libSystem: classes_corpus.c (MDLObject, MDLMesh, MDLAsset), avfaudio.c (AVURLAsset), avmetadata.c
 * (AVMetadataItem, AVMutableMetadataItem), avfaudio.c/accelerate_corpus2.c (CVPixelBuffer*), avcapture.c,
 * avplayervideo.c, avwriter.c (CMSampleBuffer*, CMBlockBuffer*).
 * As funções C têm nome próprio deste cabeçalho, ligado ao símbolo da Apple por asm label, para não colidir com os
 * módulos CoreVideo/CoreMedia quando eles passarem a declará-las.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreMedia_mos.h>
#include <AVFoundation_mos.h>

NS_ASSUME_NONNULL_BEGIN

/* ---- ModelIO (o libSystem tem as classes, sem geometria: a malha de cada olho fica vazia) */
@interface MDLObject : NSObject
@end
@interface MDLMesh : MDLObject
- (instancetype)init;
@end
@interface MDLAsset : NSObject
- (instancetype)init;
@end

/* ---- AVFoundation */
@interface AVURLAsset : AVAsset
+ (instancetype)URLAssetWithURL:(NSURL *)URL options:(nullable NSDictionary<NSString *, id> *)options;
@property (nonatomic, readonly, copy) NSURL *URL;
@end

@interface AVMetadataItem : NSObject
@property (nonatomic, readonly, copy, nullable) NSString *identifier;
@property (nonatomic, readonly, copy, nullable) id<NSObject, NSCopying> value;
@property (nonatomic, readonly, copy, nullable) NSString *dataType;
@property (nonatomic, readonly) CMTime time;
@property (nonatomic, readonly) CMTime duration;
@end

@interface AVMutableMetadataItem : AVMetadataItem
- (instancetype)init;
- (void)setIdentifier:(nullable NSString *)identifier;
- (void)setValue:(nullable id<NSObject, NSCopying>)value;
- (void)setDataType:(nullable NSString *)dataType;
- (void)setTime:(CMTime)time;
- (void)setDuration:(CMTime)duration;
@end

/* ---- CoreVideo e CoreMedia: os tipos (iguais aos do Vision_mos.h e do CoreMedia_onda8.h) */
typedef int32_t CVReturn;
typedef uint32_t OSType;
typedef struct CF_BRIDGED_TYPE(id) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;
typedef struct CF_BRIDGED_TYPE(id) opaqueCMSampleBuffer *CMSampleBufferRef;

#pragma clang arc_cf_code_audited begin
extern size_t imsmos_pb_largura(CVPixelBufferRef pb) __asm__("_CVPixelBufferGetWidth");
extern size_t imsmos_pb_altura(CVPixelBufferRef pb) __asm__("_CVPixelBufferGetHeight");
extern size_t imsmos_pb_bytes_linha(CVPixelBufferRef pb) __asm__("_CVPixelBufferGetBytesPerRow");
extern OSType imsmos_pb_formato(CVPixelBufferRef pb) __asm__("_CVPixelBufferGetPixelFormatType");
extern CVReturn imsmos_pb_trava(CVPixelBufferRef pb, uint64_t flags) __asm__("_CVPixelBufferLockBaseAddress");
extern CVReturn imsmos_pb_destrava(CVPixelBufferRef pb, uint64_t flags) __asm__("_CVPixelBufferUnlockBaseAddress");
extern void *_Nullable imsmos_pb_base(CVPixelBufferRef pb) __asm__("_CVPixelBufferGetBaseAddress");
extern CVReturn imsmos_pb_cria(CFAllocatorRef _Nullable alloc, size_t largura, size_t altura, OSType formato,
                               CFDictionaryRef _Nullable atributos,
                               CVPixelBufferRef _Nullable *_Nonnull saida CF_RETURNS_RETAINED) __asm__("_CVPixelBufferCreate");
extern CVImageBufferRef _Nullable imsmos_sb_imagem(CMSampleBufferRef sb) __asm__("_CMSampleBufferGetImageBuffer");
extern void *_Nullable imsmos_sb_dados(CMSampleBufferRef sb) __asm__("_CMSampleBufferGetDataBuffer");
extern CMTime imsmos_sb_pts(CMSampleBufferRef sb) __asm__("_CMSampleBufferGetPresentationTimeStamp");
extern CMTime imsmos_sb_duracao(CMSampleBufferRef sb) __asm__("_CMSampleBufferGetDuration");
extern size_t imsmos_bb_tamanho(void *bb) __asm__("_CMBlockBufferGetDataLength");
extern int32_t imsmos_bb_copia(void *bb, size_t offset, size_t tamanho, void *destino) __asm__("_CMBlockBufferCopyDataBytes");
#pragma clang arc_cf_code_audited end

NS_ASSUME_NONNULL_END
