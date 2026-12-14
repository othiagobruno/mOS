/*
 * mOS — onda 12 da cobertura do SDK: as funções C do libSystem que o overlay Swift do CoreMedia passou a usar agora que
 * importa o Foundation e o CoreVideo (anexos de qualquer portador, timers do CMTimebase, cookie, layout e lista de
 * formatos de áudio, conjuntos de parâmetros H.264/HEVC, descrições criadas de buffers de imagem). Assinaturas do SDK
 * da Apple; os ponteiros de timer, de run loop e de fonte de dispatch ficam como void * (o overlay passa o objeto).
 * Implementações: openbot_cm.c, cm_amostra.c, cmtime.c, avwriter.c, avfaudio.c, avcapture.c e cm_tag.c.
 */
#pragma once
#include "CoreMedia_onda7.h"
#include "CoreMedia_onda8.h"

#pragma clang assume_nonnull begin

/* ---- CMAttachment (o portador é qualquer CFType: CMSampleBuffer, CMFormatDescription ou CVBuffer) */
void CMSetAttachment(CFTypeRef target, CFStringRef key, CFTypeRef _Nullable value, uint32_t attachmentMode);
void CMRemoveAttachment(CFTypeRef target, CFStringRef key);
void CMRemoveAllAttachments(CFTypeRef target);
CFDictionaryRef _Nullable CMCopyDictionaryOfAttachments(CFAllocatorRef _Nullable allocator, CFTypeRef target,
                                                        uint32_t attachmentMode) CF_RETURNS_RETAINED;
void CMSetAttachments(CFTypeRef target, CFDictionaryRef theAttachments, uint32_t attachmentMode);
void CMPropagateAttachments(CFTypeRef source, CFTypeRef destination);

/* ---- timers do CMTimebase (CFRunLoopTimer e dispatch_source_t) */
OSStatus CMTimebaseAddTimerDispatchSource(CMTimebaseRef timebase, void *timerSource);
OSStatus CMTimebaseRemoveTimerDispatchSource(CMTimebaseRef timebase, void *timerSource);
OSStatus CMTimebaseSetTimerDispatchSourceNextFireTime(CMTimebaseRef timebase, void *timerSource, CMTime fireTime,
                                                      uint32_t flags);
OSStatus CMTimebaseSetTimerDispatchSourceToFireImmediately(CMTimebaseRef timebase, void *timerSource);

/* um item da lista de formatos (CoreAudioTypes.h): o ASBD e a etiqueta do layout */
struct AudioFormatListItem {
    AudioStreamBasicDescription mASBD;
    AudioChannelLayoutTag mChannelLayoutTag;
};
typedef struct AudioFormatListItem AudioFormatListItem;

/* ---- CMNotificationCenter (cm_notificacao.c): o timebase posta nele a troca de taxa e o salto de tempo */
typedef void (*CMNotificationCallback)(void *center, const void *_Nullable listener, CFStringRef name,
                                       const void *_Nullable object, CFTypeRef _Nullable payload);
void *CMNotificationCenterGetDefaultLocalCenter(void);
OSStatus CMNotificationCenterAddListener(void *center, const void *_Nullable listener, CMNotificationCallback callback,
                                         CFStringRef _Nullable notification, const void *_Nullable object,
                                         uint32_t flags);

const AudioStreamBasicDescription *_Nullable CMAudioFormatDescriptionGetStreamBasicDescription(
    CMAudioFormatDescriptionRef desc);

/* ---- áudio: cookie, layout e lista de formatos (AudioFormatListItem = { ASBD; AudioChannelLayoutTag }) */
const void *_Nullable CMAudioFormatDescriptionGetMagicCookie(CMAudioFormatDescriptionRef desc,
                                                             size_t *_Nullable sizeOut);
const AudioChannelLayout *_Nullable CMAudioFormatDescriptionGetChannelLayout(CMAudioFormatDescriptionRef desc,
                                                                            size_t *_Nullable sizeOut);
const AudioFormatListItem *_Nullable CMAudioFormatDescriptionGetFormatList(CMAudioFormatDescriptionRef desc,
                                                                           size_t *_Nullable sizeOut);
const AudioFormatListItem *_Nullable CMAudioFormatDescriptionGetRichestDecodableFormat(CMAudioFormatDescriptionRef desc);
const AudioFormatListItem *_Nullable CMAudioFormatDescriptionGetMostCompatibleFormat(CMAudioFormatDescriptionRef desc);
OSStatus CMAudioFormatDescriptionCreate(CFAllocatorRef _Nullable allocator, const AudioStreamBasicDescription *asbd,
                                        size_t layoutSize, const AudioChannelLayout *_Nullable layout,
                                        size_t magicCookieSize, const void *_Nullable magicCookie,
                                        CFDictionaryRef _Nullable extensions,
                                        CMAudioFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut
                                            CF_RETURNS_RETAINED);
OSStatus CMAudioFormatDescriptionCreateSummary(CFAllocatorRef _Nullable allocator, CFArrayRef formatDescriptionArray,
                                               uint32_t flags,
                                               CMAudioFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut
                                                   CF_RETURNS_RETAINED);

/* ---- vídeo: conjuntos de parâmetros e buffers de imagem */
OSStatus CMVideoFormatDescriptionGetH264ParameterSetAtIndex(CMFormatDescriptionRef videoDesc, size_t parameterSetIndex,
                                                            const uint8_t *_Nullable *_Nullable parameterSetPointerOut,
                                                            size_t *_Nullable parameterSetSizeOut,
                                                            size_t *_Nullable parameterSetCountOut,
                                                            int *_Nullable NALUnitHeaderLengthOut);
OSStatus CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(CMFormatDescriptionRef videoDesc, size_t parameterSetIndex,
                                                            const uint8_t *_Nullable *_Nullable parameterSetPointerOut,
                                                            size_t *_Nullable parameterSetSizeOut,
                                                            size_t *_Nullable parameterSetCountOut,
                                                            int *_Nullable NALUnitHeaderLengthOut);
OSStatus CMVideoFormatDescriptionCreateFromH264ParameterSets(CFAllocatorRef _Nullable allocator,
                                                             size_t parameterSetCount,
                                                             const uint8_t *const _Nonnull *_Nonnull parameterSetPointers,
                                                             const size_t *parameterSetSizes, int NALUnitHeaderLength,
                                                             CMFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut
                                                                 CF_RETURNS_RETAINED);
OSStatus CMVideoFormatDescriptionCreateFromHEVCParameterSets(CFAllocatorRef _Nullable allocator,
                                                             size_t parameterSetCount,
                                                             const uint8_t *const _Nonnull *_Nonnull parameterSetPointers,
                                                             const size_t *parameterSetSizes, int NALUnitHeaderLength,
                                                             CFDictionaryRef _Nullable extensions,
                                                             CMFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut
                                                                 CF_RETURNS_RETAINED);
Boolean CMVideoFormatDescriptionMatchesImageBuffer(CMFormatDescriptionRef desc, CVImageBufferRef imageBuffer);
OSStatus CMVideoFormatDescriptionCreateForImageBuffer(CFAllocatorRef _Nullable allocator, CVImageBufferRef imageBuffer,
                                                      CMFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut
                                                          CF_RETURNS_RETAINED);
OSStatus CMVideoFormatDescriptionCopyTagCollectionArray(CMFormatDescriptionRef formatDescription,
                                                        CFArrayRef _Nullable *_Nullable tagCollectionsOut
                                                            CF_RETURNS_RETAINED);

/* ---- metadados */
OSStatus CMMetadataFormatDescriptionCreateWithMetadataFormatDescriptionAndMetadataSpecifications(
    CFAllocatorRef _Nullable allocator, CMFormatDescriptionRef sourceDescription, CFArrayRef metadataSpecifications,
    CMFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);

#pragma clang assume_nonnull end
