/*
 * mOS — a parte da API C do CMFormatDescription que o overlay Swift (../CMFormatDescriptionOnda5.swift) usa, com os
 * nomes, os tipos e as assinaturas do SDK da Apple. As funções são as do libSystem do mOS (cm_descricoes.c,
 * cm_amostra.c, openbot_cm.c, cmtime.c). CMVideoDimensions é typedef de struct anônima, como no SDK, para o Swift
 * mangar o tipo como So17CMVideoDimensionsa.
 * Só os overlays Swift leem este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include "CoreMedia_mos.h"

#pragma clang assume_nonnull begin
#pragma clang arc_cf_code_audited begin

/* os tipos do MacTypes.h (redefinição idêntica de typedef é válida em C11) */
typedef uint32_t FourCharCode;
typedef FourCharCode OSType;
typedef int32_t OSStatus;
typedef FourCharCode CMMediaType;
typedef FourCharCode CMVideoCodecType;
typedef FourCharCode CMTimeCodeFormatType;
typedef FourCharCode CMMuxedStreamType;
typedef FourCharCode CMMetadataFormatType;

typedef struct {
    int32_t width;
    int32_t height;
} CMVideoDimensions;

typedef uint32_t CMAudioFormatDescriptionMask;
enum {
    kCMAudioFormatDescriptionMask_StreamBasicDescription = (1 << 0),
    kCMAudioFormatDescriptionMask_MagicCookie = (1 << 1),
    kCMAudioFormatDescriptionMask_ChannelLayout = (1 << 2),
    kCMAudioFormatDescriptionMask_Extensions = (1 << 3),
    kCMAudioFormatDescriptionMask_All = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3),
};

typedef uint32_t CMTextDisplayFlags;
typedef int8_t CMTextJustificationValue;

/* os subtipos do CMFormatDescription são o mesmo objeto CF */
typedef CMFormatDescriptionRef CMVideoFormatDescriptionRef;
typedef CMFormatDescriptionRef CMAudioFormatDescriptionRef;
typedef CMFormatDescriptionRef CMTimeCodeFormatDescriptionRef;
typedef CMFormatDescriptionRef CMMuxedFormatDescriptionRef;
typedef CMFormatDescriptionRef CMMetadataFormatDescriptionRef;

CFTypeID CMFormatDescriptionGetTypeID(void);
OSStatus CMFormatDescriptionCreate(CFAllocatorRef _Nullable allocator, CMMediaType mediaType, FourCharCode mediaSubType,
                                       CFDictionaryRef _Nullable extensions,
                                       CMFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
CMMediaType CMFormatDescriptionGetMediaType(CMFormatDescriptionRef desc);
FourCharCode CMFormatDescriptionGetMediaSubType(CMFormatDescriptionRef desc);
CFDictionaryRef _Nullable CMFormatDescriptionGetExtensions(CMFormatDescriptionRef desc);
CFPropertyListRef _Nullable CMFormatDescriptionGetExtension(CMFormatDescriptionRef desc, CFStringRef extensionKey);
Boolean CMFormatDescriptionEqual(CMFormatDescriptionRef _Nullable formatDescription,
                                 CMFormatDescriptionRef _Nullable otherFormatDescription);
Boolean CMFormatDescriptionEqualIgnoringExtensionKeys(CMFormatDescriptionRef _Nullable formatDescription,
                                                      CMFormatDescriptionRef _Nullable otherFormatDescription,
                                                      CFTypeRef _Nullable formatDescriptionExtensionKeysToIgnore,
                                                      CFTypeRef _Nullable sampleDescriptionExtensionAtomKeysToIgnore);

Boolean CMAudioFormatDescriptionEqual(CMAudioFormatDescriptionRef formatDescription,
                                      CMAudioFormatDescriptionRef otherFormatDescription,
                                      CMAudioFormatDescriptionMask equalityMask,
                                      CMAudioFormatDescriptionMask *_Nullable equalityMaskOut);

OSStatus CMVideoFormatDescriptionCreate(CFAllocatorRef _Nullable allocator, CMVideoCodecType codecType, int32_t width,
                                            int32_t height, CFDictionaryRef _Nullable extensions,
                                            CMVideoFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
CMVideoDimensions CMVideoFormatDescriptionGetDimensions(CMVideoFormatDescriptionRef videoDesc);
CGSize CMVideoFormatDescriptionGetPresentationDimensions(CMVideoFormatDescriptionRef videoDesc, Boolean usePixelAspectRatio,
                                                         Boolean useCleanAperture);
CGRect CMVideoFormatDescriptionGetCleanAperture(CMVideoFormatDescriptionRef videoDesc, Boolean originIsAtTopLeft);
CFArrayRef CMVideoFormatDescriptionGetExtensionKeysCommonWithImageBuffers(void);

OSStatus CMMuxedFormatDescriptionCreate(CFAllocatorRef _Nullable allocator, CMMuxedStreamType muxType,
                                            CFDictionaryRef _Nullable extensions,
                                            CMMuxedFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);

OSStatus CMTimeCodeFormatDescriptionCreate(CFAllocatorRef _Nullable allocator, CMTimeCodeFormatType timeCodeFormatType,
                                               CMTime frameDuration, uint32_t frameQuanta, uint32_t flags,
                                               CFDictionaryRef _Nullable extensions,
                                               CMTimeCodeFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
CMTime CMTimeCodeFormatDescriptionGetFrameDuration(CMTimeCodeFormatDescriptionRef timeCodeFormatDescription);
uint32_t CMTimeCodeFormatDescriptionGetFrameQuanta(CMTimeCodeFormatDescriptionRef timeCodeFormatDescription);
uint32_t CMTimeCodeFormatDescriptionGetTimeCodeFlags(CMTimeCodeFormatDescriptionRef desc);

OSStatus CMTextFormatDescriptionGetDisplayFlags(CMFormatDescriptionRef desc, CMTextDisplayFlags *displayFlagsOut);
OSStatus CMTextFormatDescriptionGetJustification(CMFormatDescriptionRef desc,
                                                     CMTextJustificationValue *_Nullable horizontaJustificationlOut,
                                                     CMTextJustificationValue *_Nullable verticalJustificationOut);
OSStatus CMTextFormatDescriptionGetDefaultTextBox(CMFormatDescriptionRef desc, Boolean originIsAtTopLeft,
                                                      CGFloat heightOfTextTrack, CGRect *defaultTextBoxOut);
OSStatus CMTextFormatDescriptionGetDefaultStyle(CMFormatDescriptionRef desc, uint16_t *_Nullable localFontIDOut,
                                                    Boolean *_Nullable boldOut, Boolean *_Nullable italicOut,
                                                    Boolean *_Nullable underlineOut, CGFloat *_Nullable fontSizeOut,
                                                    CGFloat *_Nullable colorComponentsOut);
OSStatus CMTextFormatDescriptionGetFontName(CMFormatDescriptionRef desc, uint16_t localFontID,
                                                CFStringRef _Nullable *_Nonnull fontNameOut);

OSStatus CMMetadataFormatDescriptionCreateWithKeys(CFAllocatorRef _Nullable allocator, CMMetadataFormatType metadataType,
                                                       CFArrayRef _Nullable keys,
                                                       CMMetadataFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
OSStatus CMMetadataFormatDescriptionCreateWithMetadataSpecifications(
    CFAllocatorRef _Nullable allocator, CMMetadataFormatType metadataType, CFArrayRef metadataSpecifications,
    CMMetadataFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
OSStatus CMMetadataFormatDescriptionCreateByMergingMetadataFormatDescriptions(
    CFAllocatorRef _Nullable allocator, CMMetadataFormatDescriptionRef sourceDescription,
    CMMetadataFormatDescriptionRef otherSourceDescription,
    CMMetadataFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
CFDictionaryRef _Nullable CMMetadataFormatDescriptionGetKeyWithLocalID(CMMetadataFormatDescriptionRef desc,
                                                                       FourCharCode localKeyID);
CFArrayRef _Nullable CMMetadataFormatDescriptionGetIdentifiers(CMMetadataFormatDescriptionRef desc);

/* CMTimeMapping e o mapeamento de tempos (cmtime.c) */
typedef struct {
    CMTimeRange source;
    CMTimeRange target;
} CMTimeMapping;

CMTimeMapping CMTimeMappingMake(CMTimeRange source, CMTimeRange target);
CMTimeMapping CMTimeMappingMakeEmpty(CMTimeRange target);
CMTime CMTimeMapTimeFromRangeToRange(CMTime t, CMTimeRange fromRange, CMTimeRange toRange);
CMTime CMTimeMapDurationFromRangeToRange(CMTime dur, CMTimeRange fromRange, CMTimeRange toRange);
CMTime CMTimeClampToRange(CMTime time, CMTimeRange range);
CMTime CMTimeMultiplyByFloat64(CMTime time, double multiplier);

#pragma clang arc_cf_code_audited end
#pragma clang assume_nonnull end
