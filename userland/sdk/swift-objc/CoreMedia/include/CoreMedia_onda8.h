/*
 * mOS — a parte da API C de CMBlockBuffer.h, CMSampleBuffer.h, CMBufferQueue.h, CMTag.h, CMTagCollection.h e
 * CMTaggedBufferGroup.h que o overlay Swift da onda 8 (../CoreMediaOnda8*.swift) usa, com os nomes, os tipos e as
 * assinaturas do SDK da Apple. As funções são as do libSystem do mOS (cm_amostra.c, cm_filas.c, cm_tags.c,
 * openbot_cm.c, vscode_media.c); as constantes kCMSampleBuffer*, de cm_constantes.c.
 * Os tipos CF (CMBlockBufferRef, CMSampleBufferRef, CMBufferQueueRef, CMTaggedBufferGroupRef, CMTagCollectionRef,
 * CVBufferRef) são ponteiros de struct opaca com objc_bridge, como no SDK, para o Swift mangar So16CMBlockBufferRefa,
 * So17CMSampleBufferRefa, So16CMBufferQueueRefa, So22CMTaggedBufferGroupRefa e So11CVBufferRefa.
 * Só os overlays Swift leem este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>
#include "CoreMedia_mos.h"
#include "CoreMedia_onda5.h"
#include "CoreAudio_mos.h"

#pragma clang assume_nonnull begin
#pragma clang arc_cf_code_audited begin

typedef CFIndex CMItemCount;
typedef CFIndex CMItemIndex;
typedef int32_t CMPersistentTrackID;

/* ---- CoreVideo (só o tipo: CVImageBufferRef e CVPixelBufferRef são o mesmo CVBufferRef no SDK) */
typedef struct __attribute__((objc_bridge(id))) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;

/* ---- CoreAudioTypes */
struct AudioStreamPacketDescription {
    int64_t mStartOffset;
    uint32_t mVariableFramesInPacket;
    uint32_t mDataByteSize;
};
typedef struct AudioStreamPacketDescription AudioStreamPacketDescription;

/* ---- CMBlockBuffer */
typedef uint32_t CMBlockBufferFlags;
enum {
    kCMBlockBufferAssureMemoryNowFlag = (1L << 0),
    kCMBlockBufferAlwaysCopyDataFlag = (1L << 1),
    kCMBlockBufferDontOptimizeDepthFlag = (1L << 2),
    kCMBlockBufferPermitEmptyReferenceFlag = (1L << 3),
};
typedef struct __attribute__((objc_bridge(id))) OpaqueCMBlockBuffer *CMBlockBufferRef;

/* #pragma pack(4) como no CMBlockBuffer.h: os ponteiros começam no byte 4 */
#pragma pack(push, 4)
typedef struct {
    uint32_t version;
    void *_Nullable (*_Nullable AllocateBlock)(void *_Nullable refcon, size_t sizeInBytes);
    void (*_Nullable FreeBlock)(void *_Nullable refcon, void *doomedMemoryBlock, size_t sizeInBytes);
    void *_Nullable refCon;
} CMBlockBufferCustomBlockSource;
#pragma pack(pop)

CFTypeID CMBlockBufferGetTypeID(void);
OSStatus CMBlockBufferCreateEmpty(CFAllocatorRef _Nullable structureAllocator, uint32_t subBlockCapacity,
                                  CMBlockBufferFlags flags,
                                  CMBlockBufferRef _Nullable *_Nonnull blockBufferOut CF_RETURNS_RETAINED);
OSStatus CMBlockBufferCreateWithMemoryBlock(CFAllocatorRef _Nullable structureAllocator, void *_Nullable memoryBlock,
                                            size_t blockLength, CFAllocatorRef _Nullable blockAllocator,
                                            const CMBlockBufferCustomBlockSource *_Nullable customBlockSource,
                                            size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags,
                                            CMBlockBufferRef _Nullable *_Nonnull blockBufferOut CF_RETURNS_RETAINED);
OSStatus CMBlockBufferCreateWithBufferReference(CFAllocatorRef _Nullable structureAllocator,
                                                CMBlockBufferRef bufferReference, size_t offsetToData,
                                                size_t dataLength, CMBlockBufferFlags flags,
                                                CMBlockBufferRef _Nullable *_Nonnull blockBufferOut CF_RETURNS_RETAINED);
OSStatus CMBlockBufferCreateContiguous(CFAllocatorRef _Nullable structureAllocator, CMBlockBufferRef sourceBuffer,
                                       CFAllocatorRef _Nullable blockAllocator,
                                       const CMBlockBufferCustomBlockSource *_Nullable customBlockSource,
                                       size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags,
                                       CMBlockBufferRef _Nullable *_Nonnull blockBufferOut CF_RETURNS_RETAINED);
OSStatus CMBlockBufferAppendMemoryBlock(CMBlockBufferRef theBuffer, void *_Nullable memoryBlock, size_t blockLength,
                                        CFAllocatorRef _Nullable blockAllocator,
                                        const CMBlockBufferCustomBlockSource *_Nullable customBlockSource,
                                        size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags);
OSStatus CMBlockBufferAppendBufferReference(CMBlockBufferRef theBuffer, CMBlockBufferRef targetBBuf,
                                            size_t offsetToData, size_t dataLength, CMBlockBufferFlags flags);
OSStatus CMBlockBufferAssureBlockMemory(CMBlockBufferRef theBuffer);
OSStatus CMBlockBufferAccessDataBytes(CMBlockBufferRef theBuffer, size_t offset, size_t length, void *temporaryBlock,
                                      char *_Nullable *_Nonnull returnedPointerOut);
OSStatus CMBlockBufferCopyDataBytes(CMBlockBufferRef theSourceBuffer, size_t offsetToData, size_t dataLength,
                                    void *destination);
OSStatus CMBlockBufferReplaceDataBytes(const void *sourceBytes, CMBlockBufferRef destinationBuffer,
                                       size_t offsetIntoDestination, size_t dataLength);
OSStatus CMBlockBufferFillDataBytes(char fillByte, CMBlockBufferRef destinationBuffer, size_t offsetIntoDestination,
                                    size_t dataLength);
OSStatus CMBlockBufferGetDataPointer(CMBlockBufferRef theBuffer, size_t offset, size_t *_Nullable lengthAtOffsetOut,
                                     size_t *_Nullable totalLengthOut, char *_Nullable *_Nullable dataPointerOut);
size_t CMBlockBufferGetDataLength(CMBlockBufferRef theBuffer);
Boolean CMBlockBufferIsRangeContiguous(CMBlockBufferRef theBuffer, size_t offset, size_t length);
Boolean CMBlockBufferIsEmpty(CMBlockBufferRef theBuffer);

/* ---- CMMemoryPool: o do libSystem (openbot_cm.c) é uma struct C, não um objeto CF; por isso o overlay o vê como
 * ponteiro opaco (um CMMemoryPoolRef com objc_bridge faria o Swift mandar retain/release a ele) */
void *_Nullable CMMemoryPoolCreate(CFDictionaryRef _Nullable options);
void CMMemoryPoolFlush(void *pool);
void CMMemoryPoolInvalidate(void *pool);

/* ---- CMTag e CMTagCollection */
typedef CF_ENUM(FourCharCode, CMTagCategory) {
    kCMTagCategory_Undefined = 0,
    kCMTagCategory_MediaType = 'mdia',
    kCMTagCategory_MediaSubType = 'msub',
    kCMTagCategory_TrackID = 'trak',
    kCMTagCategory_ChannelID = 'vchn',
    kCMTagCategory_VideoLayerID = 'vlay',
    kCMTagCategory_PixelFormat = 'pixf',
    kCMTagCategory_PackingType = 'pack',
    kCMTagCategory_ProjectionType = 'proj',
    kCMTagCategory_StereoView = 'eyes',
    kCMTagCategory_StereoViewInterpretation = 'eyip',
};
typedef CF_ENUM(uint32_t, CMTagDataType) {
    kCMTagDataType_Invalid = 0,
    kCMTagDataType_SInt64 = 2,
    kCMTagDataType_Float64 = 3,
    kCMTagDataType_OSType = 5,
    kCMTagDataType_Flags = 7,
};
typedef uint64_t CMTagValue;
/* CF_REFINED_FOR_SWIFT como no SDK: no Swift a struct C é __CMTag e CMTag é a classe do overlay */
struct __attribute__((swift_private)) CMTag {
    CMTagCategory category;
    CMTagDataType dataType;
    CMTagValue value;
};
typedef struct CMTag CMTag __attribute__((swift_private));
CFStringRef CMTagCopyDescription(CFAllocatorRef _Nullable allocator, CMTag tag) CF_RETURNS_RETAINED;

typedef CF_OPTIONS(uint64_t, CMStereoViewComponents) {
    kCMStereoView_None = 0,
    kCMStereoView_LeftEye = 1UL << 0,
    kCMStereoView_RightEye = 1UL << 1,
};
typedef CF_OPTIONS(uint64_t, CMStereoViewInterpretationOptions) {
    kCMStereoViewInterpretation_Default = 0,
    kCMStereoViewInterpretation_StereoOrderReversed = 1UL << 0,
    kCMStereoViewInterpretation_AdditionalViews = 1UL << 1,
};
typedef CF_ENUM(uint64_t, CMProjectionType) {
    kCMProjectionType_Rectangular = 'rect',
    kCMProjectionType_Equirectangular = 'equi',
    kCMProjectionType_HalfEquirectangular = 'hequ',
    kCMProjectionType_Fisheye = 'fish',
    kCMProjectionType_ParametricImmersive = 'prim',
};
typedef CF_ENUM(uint64_t, CMPackingType) {
    kCMPackingType_None = 'none',
    kCMPackingType_SideBySide = 'side',
    kCMPackingType_OverUnder = 'over',
};

typedef const struct __attribute__((objc_bridge(id))) OpaqueCMTagCollection *CMTagCollectionRef;
CFTypeID CMTagCollectionGetTypeID(void);
OSStatus CMTagCollectionCreate(CFAllocatorRef _Nullable allocator, const CMTag *_Nullable tags, CMItemCount tagCount,
                               CMTagCollectionRef _Nullable *_Nonnull newCollectionOut CF_RETURNS_RETAINED);
CMItemCount CMTagCollectionGetCount(CMTagCollectionRef tagCollection);
OSStatus CMTagCollectionGetTags(CMTagCollectionRef tagCollection, CMTag *tagBuffer, CMItemCount tagBufferCount,
                                CMItemCount *_Nullable numberOfTagsCopied);

typedef struct __attribute__((objc_bridge(id))) opaqueCMSampleBuffer *CMSampleBufferRef;

/* ---- CMTaggedBufferGroup */
typedef struct __attribute__((objc_bridge(id))) OpaqueCMTaggedBufferGroup *CMTaggedBufferGroupRef;
typedef CMFormatDescriptionRef CMTaggedBufferGroupFormatDescriptionRef;
CFTypeID CMTaggedBufferGroupGetTypeID(void);
OSStatus CMTaggedBufferGroupCreate(CFAllocatorRef _Nullable allocator, CFArrayRef tagCollections, CFArrayRef buffers,
                                   CMTaggedBufferGroupRef _Nullable *_Nonnull groupOut CF_RETURNS_RETAINED);
CMItemCount CMTaggedBufferGroupGetCount(CMTaggedBufferGroupRef group);
CMTagCollectionRef _Nullable CMTaggedBufferGroupGetTagCollectionAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
    CF_RETURNS_NOT_RETAINED;
CVPixelBufferRef _Nullable CMTaggedBufferGroupGetCVPixelBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
    CF_RETURNS_NOT_RETAINED;
CMSampleBufferRef _Nullable CMTaggedBufferGroupGetCMSampleBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
    CF_RETURNS_NOT_RETAINED;
OSStatus CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(
    CFAllocatorRef _Nullable allocator, CMTaggedBufferGroupRef taggedBufferGroup,
    CMTaggedBufferGroupFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
OSStatus CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroupWithExtensions(
    CFAllocatorRef _Nullable allocator, CMTaggedBufferGroupRef taggedBufferGroup, CFDictionaryRef _Nullable extensions,
    CMTaggedBufferGroupFormatDescriptionRef _Nullable *_Nonnull formatDescriptionOut CF_RETURNS_RETAINED);
Boolean CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(CMTaggedBufferGroupFormatDescriptionRef desc,
                                                                     CMTaggedBufferGroupRef taggedBufferGroup);

/* ---- CMSampleBuffer */
typedef struct {
    CMTime duration;
    CMTime presentationTimeStamp;
    CMTime decodeTimeStamp;
} CMSampleTimingInfo;
extern const CMSampleTimingInfo kCMTimingInfoInvalid __attribute__((swift_name("CMSampleTimingInfo.invalid")));

typedef OSStatus (^CMSampleBufferMakeDataReadyHandler)(CMSampleBufferRef sbuf);
typedef void (^CMSampleBufferInvalidateHandler)(CMSampleBufferRef sbuf);

CFTypeID CMSampleBufferGetTypeID(void);
OSStatus CMSampleBufferCreate(CFAllocatorRef _Nullable allocator, CMBlockBufferRef _Nullable dataBuffer,
                              Boolean dataReady, void *_Nullable makeDataReadyCallback,
                              void *_Nullable makeDataReadyRefcon, CMFormatDescriptionRef _Nullable formatDescription,
                              CMItemCount numSamples, CMItemCount numSampleTimingEntries,
                              const CMSampleTimingInfo *_Nullable sampleTimingArray, CMItemCount numSampleSizeEntries,
                              const size_t *_Nullable sampleSizeArray,
                              CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCreateWithMakeDataReadyHandler(
    CFAllocatorRef _Nullable allocator, CMBlockBufferRef _Nullable dataBuffer, Boolean dataReady,
    CMFormatDescriptionRef _Nullable formatDescription, CMItemCount numSamples, CMItemCount numSampleTimingEntries,
    const CMSampleTimingInfo *_Nullable sampleTimingArray, CMItemCount numSampleSizeEntries,
    const size_t *_Nullable sampleSizeArray, CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED,
    CMSampleBufferMakeDataReadyHandler _Nullable makeDataReadyHandler);
OSStatus CMSampleBufferCreateReady(CFAllocatorRef _Nullable allocator, CMBlockBufferRef _Nullable dataBuffer,
                                   CMFormatDescriptionRef _Nullable formatDescription, CMItemCount numSamples,
                                   CMItemCount numSampleTimingEntries,
                                   const CMSampleTimingInfo *_Nullable sampleTimingArray,
                                   CMItemCount numSampleSizeEntries, const size_t *_Nullable sampleSizeArray,
                                   CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED);
OSStatus CMAudioSampleBufferCreateWithPacketDescriptionsAndMakeDataReadyHandler(
    CFAllocatorRef _Nullable allocator, CMBlockBufferRef _Nullable dataBuffer, Boolean dataReady,
    CMFormatDescriptionRef formatDescription, CMItemCount numSamples, CMTime presentationTimeStamp,
    const AudioStreamPacketDescription *_Nullable packetDescriptions,
    CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED,
    CMSampleBufferMakeDataReadyHandler _Nullable makeDataReadyHandler);
OSStatus CMAudioSampleBufferCreateReadyWithPacketDescriptions(
    CFAllocatorRef _Nullable allocator, CMBlockBufferRef dataBuffer, CMFormatDescriptionRef formatDescription,
    CMItemCount numSamples, CMTime presentationTimeStamp,
    const AudioStreamPacketDescription *_Nullable packetDescriptions,
    CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCreateReadyWithImageBuffer(CFAllocatorRef _Nullable allocator, CVImageBufferRef imageBuffer,
                                                  CMVideoFormatDescriptionRef formatDescription,
                                                  const CMSampleTimingInfo *sampleTiming,
                                                  CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut
                                                      CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCreateForImageBufferWithMakeDataReadyHandler(
    CFAllocatorRef _Nullable allocator, CVImageBufferRef imageBuffer, Boolean dataReady,
    CMVideoFormatDescriptionRef formatDescription, const CMSampleTimingInfo *sampleTiming,
    CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED,
    CMSampleBufferMakeDataReadyHandler _Nullable makeDataReadyHandler);
OSStatus CMSampleBufferCreateForTaggedBufferGroup(CFAllocatorRef _Nullable allocator,
                                                  CMTaggedBufferGroupRef taggedBufferGroup, CMTime sbufPTS,
                                                  CMTime sbufDuration,
                                                  CMTaggedBufferGroupFormatDescriptionRef formatDescription,
                                                  CMSampleBufferRef _Nullable *_Nonnull sBufOut CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCreateCopy(CFAllocatorRef _Nullable allocator, CMSampleBufferRef sbuf,
                                  CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCreateCopyWithNewTiming(CFAllocatorRef _Nullable allocator, CMSampleBufferRef originalSBuf,
                                               CMItemCount numSampleTimingEntries,
                                               const CMSampleTimingInfo *_Nullable sampleTimingArray,
                                               CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut
                                                   CF_RETURNS_RETAINED);
OSStatus CMSampleBufferCopySampleBufferForRange(CFAllocatorRef _Nullable allocator, CMSampleBufferRef sbuf,
                                                CFRange sampleRange,
                                                CMSampleBufferRef _Nullable *_Nonnull sampleBufferOut
                                                    CF_RETURNS_RETAINED);
OSStatus CMSampleBufferSetDataBuffer(CMSampleBufferRef sbuf, CMBlockBufferRef dataBuffer);
CMBlockBufferRef _Nullable CMSampleBufferGetDataBuffer(CMSampleBufferRef sbuf);
CVImageBufferRef _Nullable CMSampleBufferGetImageBuffer(CMSampleBufferRef sbuf);
CMTaggedBufferGroupRef _Nullable CMSampleBufferGetTaggedBufferGroup(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferSetDataBufferFromAudioBufferList(CMSampleBufferRef sbuf,
                                                        CFAllocatorRef _Nullable blockBufferStructureAllocator,
                                                        CFAllocatorRef _Nullable blockBufferBlockAllocator,
                                                        uint32_t flags, const AudioBufferList *bufferList);
OSStatus CMSampleBufferGetAudioStreamPacketDescriptionsPtr(
    CMSampleBufferRef sbuf, const AudioStreamPacketDescription *_Nullable *_Nullable packetDescriptionsPointerOut,
    size_t *_Nullable packetDescriptionsSizeOut);
OSStatus CMSampleBufferCopyPCMDataIntoAudioBufferList(CMSampleBufferRef sbuf, int32_t frameOffset, int32_t numFrames,
                                                      AudioBufferList *bufferList);
OSStatus CMSampleBufferSetDataReady(CMSampleBufferRef sbuf);
Boolean CMSampleBufferDataIsReady(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferSetDataFailed(CMSampleBufferRef sbuf, OSStatus status);
Boolean CMSampleBufferHasDataFailed(CMSampleBufferRef sbuf, OSStatus *_Nullable statusOut);
OSStatus CMSampleBufferMakeDataReady(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferTrackDataReadiness(CMSampleBufferRef sbuf, CMSampleBufferRef sampleBufferToTrack);
OSStatus CMSampleBufferInvalidate(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferSetInvalidateHandler(CMSampleBufferRef sbuf, CMSampleBufferInvalidateHandler invalidateHandler);
Boolean CMSampleBufferIsValid(CMSampleBufferRef sbuf);
CMItemCount CMSampleBufferGetNumSamples(CMSampleBufferRef sbuf);
CMTime CMSampleBufferGetDuration(CMSampleBufferRef sbuf);
CMTime CMSampleBufferGetPresentationTimeStamp(CMSampleBufferRef sbuf);
CMTime CMSampleBufferGetDecodeTimeStamp(CMSampleBufferRef sbuf);
CMTime CMSampleBufferGetOutputDuration(CMSampleBufferRef sbuf);
CMTime CMSampleBufferGetOutputPresentationTimeStamp(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferSetOutputPresentationTimeStamp(CMSampleBufferRef sbuf, CMTime outputPresentationTimeStamp);
CMTime CMSampleBufferGetOutputDecodeTimeStamp(CMSampleBufferRef sbuf);
OSStatus CMSampleBufferGetSampleTimingInfoArray(CMSampleBufferRef sbuf, CMItemCount numSampleTimingEntries,
                                                CMSampleTimingInfo *_Nullable timingArrayOut,
                                                CMItemCount *_Nullable timingArrayEntriesNeededOut);
OSStatus CMSampleBufferGetOutputSampleTimingInfoArray(CMSampleBufferRef sbuf, CMItemCount timingArrayEntries,
                                                      CMSampleTimingInfo *_Nullable timingArrayOut,
                                                      CMItemCount *_Nullable timingArrayEntriesNeededOut);
OSStatus CMSampleBufferGetSampleTimingInfo(CMSampleBufferRef sbuf, CMItemIndex sampleIndex,
                                           CMSampleTimingInfo *timingInfoOut);
OSStatus CMSampleBufferGetSampleSizeArray(CMSampleBufferRef sbuf, CMItemCount sizeArrayEntries,
                                          size_t *_Nullable sizeArrayOut,
                                          CMItemCount *_Nullable sizeArrayEntriesNeededOut);
size_t CMSampleBufferGetSampleSize(CMSampleBufferRef sbuf, CMItemIndex sampleIndex);
size_t CMSampleBufferGetTotalSampleSize(CMSampleBufferRef sbuf);
CMFormatDescriptionRef _Nullable CMSampleBufferGetFormatDescription(CMSampleBufferRef sbuf);

CFArrayRef _Nullable CMSampleBufferGetSampleAttachmentsArray(CMSampleBufferRef sbuf, Boolean createIfNecessary);
OSStatus CMSampleBufferCallBlockForEachSample(CMSampleBufferRef sbuf,
                                              OSStatus (^handler)(CMSampleBufferRef sampleBuffer, CMItemCount index));
OSStatus CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(
    CMSampleBufferRef sbuf, size_t *_Nullable bufferListSizeNeededOut, AudioBufferList *_Nullable bufferListOut,
    size_t bufferListSize, CFAllocatorRef _Nullable blockBufferStructureAllocator,
    CFAllocatorRef _Nullable blockBufferBlockAllocator, uint32_t flags,
    CMBlockBufferRef _Nullable *_Nullable blockBufferOut CF_RETURNS_RETAINED);
CFTypeRef _Nullable CMGetAttachment(CFTypeRef target, CFStringRef key, uint32_t *_Nullable attachmentModeOut);
enum { kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment = (1L << 0) };

extern const CFStringRef kCMSampleAttachmentKey_NotSync;
extern const CFStringRef kCMSampleAttachmentKey_PartialSync;
extern const CFStringRef kCMSampleAttachmentKey_HasRedundantCoding;
extern const CFStringRef kCMSampleAttachmentKey_IsDependedOnByOthers;
extern const CFStringRef kCMSampleAttachmentKey_DependsOnOthers;
extern const CFStringRef kCMSampleAttachmentKey_EarlierDisplayTimesAllowed;
extern const CFStringRef kCMSampleAttachmentKey_DisplayImmediately;
extern const CFStringRef kCMSampleAttachmentKey_DoNotDisplay;
extern const CFStringRef kCMSampleAttachmentKey_HEVCTemporalLevelInfo;
extern const CFStringRef kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess;
extern const CFStringRef kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess;
extern const CFStringRef kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType;
extern const CFStringRef kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount;
extern const CFStringRef kCMSampleAttachmentKey_PostDecodeProcessingMetadata;
extern const CFStringRef kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding;
extern const CFStringRef kCMSampleBufferAttachmentKey_DrainAfterDecoding;
extern const CFStringRef kCMSampleBufferAttachmentKey_PostNotificationWhenConsumed;
extern const CFStringRef kCMSampleBufferAttachmentKey_ResumeOutput;
extern const CFStringRef kCMSampleBufferAttachmentKey_TransitionID;
extern const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtStart;
extern const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtEnd;
extern const CFStringRef kCMSampleBufferAttachmentKey_SpeedMultiplier;
extern const CFStringRef kCMSampleBufferAttachmentKey_Reverse;
extern const CFStringRef kCMSampleBufferAttachmentKey_FillDiscontinuitiesWithSilence;
extern const CFStringRef kCMSampleBufferAttachmentKey_EmptyMedia;
extern const CFStringRef kCMSampleBufferAttachmentKey_PermanentEmptyMedia;
extern const CFStringRef kCMSampleBufferAttachmentKey_DisplayEmptyMediaImmediately;
extern const CFStringRef kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration;
extern const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceURL;
extern const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceByteOffset;
extern const CFStringRef kCMSampleBufferAttachmentKey_GradualDecoderRefresh;
extern const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReason;
extern const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReasonInfo;
extern const CFStringRef kCMSampleBufferAttachmentKey_StillImageLensStabilizationInfo;
extern const CFStringRef kCMSampleBufferAttachmentKey_CameraIntrinsicMatrix;
extern const CFStringRef kCMSampleBufferAttachmentKey_ForceKeyFrame;
extern const CFStringRef kCMSampleBufferNotification_DataBecameReady;
extern const CFStringRef kCMSampleBufferNotification_DataFailed;
extern const CFStringRef kCMSampleBufferNotificationParameter_OSStatus;

/* ---- CMBufferQueue */
typedef struct __attribute__((objc_bridge(id))) opaqueCMBufferQueue *CMBufferQueueRef;
typedef CFTypeRef CMBufferRef;
typedef CMTime (^CMBufferGetTimeHandler)(CMBufferRef buf);
typedef Boolean (^CMBufferGetBooleanHandler)(CMBufferRef buf);
typedef CFComparisonResult (^CMBufferCompareHandler)(CMBufferRef buf1, CMBufferRef buf2);
typedef size_t (^CMBufferGetSizeHandler)(CMBufferRef buf);
typedef OSStatus (^CMBufferValidationHandler)(CMBufferQueueRef queue, CMBufferRef buf);

typedef CMTime (*CMBufferGetTimeCallback)(CMBufferRef buf, void *_Nullable refcon);
typedef Boolean (*CMBufferGetBooleanCallback)(CMBufferRef buf, void *_Nullable refcon);
typedef CFComparisonResult (*CMBufferCompareCallback)(CMBufferRef buf1, CMBufferRef buf2, void *_Nullable refcon);
typedef size_t (*CMBufferGetSizeCallback)(CMBufferRef buf, void *_Nullable refcon);

/* #pragma pack(4) como no CMBufferQueue.h: refcon começa no byte 4 */
#pragma pack(push, 4)
typedef struct {
    uint32_t version;
    void *_Nullable refcon;
    CMBufferGetTimeCallback _Nullable getDecodeTimeStamp;
    CMBufferGetTimeCallback _Nullable getPresentationTimeStamp;
    CMBufferGetTimeCallback _Nullable getDuration;
    CMBufferGetBooleanCallback _Nullable isDataReady;
    CMBufferCompareCallback _Nullable compare;
    CFStringRef _Nullable dataBecameReadyNotification;
    CMBufferGetSizeCallback _Nullable getSize;
} CMBufferCallbacks;
#pragma pack(pop)

/* CMBufferHandlers: empacotamento padrão (#pragma pack() no SDK), version é uintptr_t. Os campos são blocos no SDK;
 * aqui são ponteiros crus, porque o importador do Swift não traz struct C com campo de bloco. O overlay põe nele os
 * blocos de CMBufferQueue.Handlers (a fila faz _Block_copy de cada um no create). */
typedef struct {
    uintptr_t version;
    const void *_Nullable getDecodeTimeStamp;
    const void *_Nullable getPresentationTimeStamp;
    const void *_Nullable getDuration;
    const void *_Nullable isDataReady;
    const void *_Nullable compare;
    CFStringRef _Nullable dataBecameReadyNotification;
    const void *_Nullable getSize;
} CMBufferHandlers;

typedef struct opaqueCMBufferQueueTriggerToken *CMBufferQueueTriggerToken;
typedef void (^CMBufferQueueTriggerHandler)(CMBufferQueueTriggerToken triggerToken);
typedef int32_t CMBufferQueueTriggerCondition;
enum {
    kCMBufferQueueTrigger_WhenDurationBecomesLessThan = 1,
    kCMBufferQueueTrigger_WhenDurationBecomesLessThanOrEqualTo = 2,
    kCMBufferQueueTrigger_WhenDurationBecomesGreaterThan = 3,
    kCMBufferQueueTrigger_WhenDurationBecomesGreaterThanOrEqualTo = 4,
    kCMBufferQueueTrigger_WhenMinPresentationTimeStampChanges = 5,
    kCMBufferQueueTrigger_WhenMaxPresentationTimeStampChanges = 6,
    kCMBufferQueueTrigger_WhenDataBecomesReady = 7,
    kCMBufferQueueTrigger_WhenEndOfDataReached = 8,
    kCMBufferQueueTrigger_WhenReset = 9,
    kCMBufferQueueTrigger_WhenBufferCountBecomesLessThan = 10,
    kCMBufferQueueTrigger_WhenBufferCountBecomesGreaterThan = 11,
};

const CMBufferCallbacks *CMBufferQueueGetCallbacksForUnsortedSampleBuffers(void);
const CMBufferCallbacks *CMBufferQueueGetCallbacksForSampleBuffersSortedByOutputPTS(void);
CFTypeID CMBufferQueueGetTypeID(void);
OSStatus CMBufferQueueCreate(CFAllocatorRef _Nullable allocator, CMItemCount capacity,
                             const CMBufferCallbacks *callbacks,
                             CMBufferQueueRef _Nullable *_Nonnull queueOut CF_RETURNS_RETAINED);
OSStatus CMBufferQueueCreateWithHandlers(CFAllocatorRef _Nullable allocator, CMItemCount capacity,
                                         const CMBufferHandlers *handlers,
                                         CMBufferQueueRef _Nullable *_Nonnull queueOut CF_RETURNS_RETAINED);
OSStatus CMBufferQueueEnqueue(CMBufferQueueRef queue, CMBufferRef buf);
/* o Swift recusa função "...AndRetain" que devolve CF; os mesmos símbolos com outro nome para o overlay */
CMBufferRef _Nullable __CMBufferQueueDequeue(CMBufferQueueRef queue) CF_RETURNS_RETAINED
    __asm__("_CMBufferQueueDequeueAndRetain");
CMBufferRef _Nullable __CMBufferQueueDequeueIfDataReady(CMBufferQueueRef queue) CF_RETURNS_RETAINED
    __asm__("_CMBufferQueueDequeueIfDataReadyAndRetain");
CMBufferRef _Nullable CMBufferQueueCopyHead(CMBufferQueueRef queue) CF_RETURNS_RETAINED;
Boolean CMBufferQueueIsEmpty(CMBufferQueueRef queue);
OSStatus CMBufferQueueMarkEndOfData(CMBufferQueueRef queue);
Boolean CMBufferQueueContainsEndOfData(CMBufferQueueRef queue);
Boolean CMBufferQueueIsAtEndOfData(CMBufferQueueRef queue);
OSStatus CMBufferQueueReset(CMBufferQueueRef queue);
OSStatus CMBufferQueueResetWithCallback(CMBufferQueueRef queue,
                                        void (*callback)(CMBufferRef buffer, void *_Nullable refcon),
                                        void *_Nullable refcon);
OSStatus CMBufferQueueCallForEachBuffer(CMBufferQueueRef queue,
                                        OSStatus (*callback)(CMBufferRef buffer, void *_Nullable refcon),
                                        void *_Nullable refcon);
CMItemCount CMBufferQueueGetBufferCount(CMBufferQueueRef queue);
CMTime CMBufferQueueGetDuration(CMBufferQueueRef queue);
CMTime CMBufferQueueGetMinDecodeTimeStamp(CMBufferQueueRef queue);
CMTime CMBufferQueueGetFirstDecodeTimeStamp(CMBufferQueueRef queue);
CMTime CMBufferQueueGetMinPresentationTimeStamp(CMBufferQueueRef queue);
CMTime CMBufferQueueGetFirstPresentationTimeStamp(CMBufferQueueRef queue);
CMTime CMBufferQueueGetMaxPresentationTimeStamp(CMBufferQueueRef queue);
CMTime CMBufferQueueGetEndPresentationTimeStamp(CMBufferQueueRef queue);
size_t CMBufferQueueGetTotalSize(CMBufferQueueRef queue);
OSStatus CMBufferQueueInstallTriggerHandler(CMBufferQueueRef queue, CMBufferQueueTriggerCondition condition,
                                            CMTime time, CMBufferQueueTriggerToken _Nullable *_Nullable triggerTokenOut,
                                            CMBufferQueueTriggerHandler _Nullable handler);
OSStatus CMBufferQueueInstallTriggerHandlerWithIntegerThreshold(
    CMBufferQueueRef queue, CMBufferQueueTriggerCondition condition, CMItemCount threshold,
    CMBufferQueueTriggerToken _Nullable *_Nullable triggerTokenOut, CMBufferQueueTriggerHandler _Nullable handler);
OSStatus CMBufferQueueRemoveTrigger(CMBufferQueueRef queue, CMBufferQueueTriggerToken triggerToken);
Boolean CMBufferQueueTestTrigger(CMBufferQueueRef queue, CMBufferQueueTriggerToken triggerToken);
OSStatus CMBufferQueueSetValidationHandler(CMBufferQueueRef queue, CMBufferValidationHandler handler);

#pragma clang arc_cf_code_audited end
#pragma clang assume_nonnull end
