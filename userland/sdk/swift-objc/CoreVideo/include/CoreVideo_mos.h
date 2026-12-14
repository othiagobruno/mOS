/*
 * mOS — a parte C/ObjC do CoreVideo que o overlay Swift (../CoreVideoOnda9*.swift) usa, com os nomes, os layouts e
 * as assinaturas do SDK da Apple. As funções são as do libSystem do mOS (corevideo.c, cv_onda7.c, corpus2.c) e as
 * constantes, kCVZeroTime/kCVIndefiniteTime de cv_onda7.c. Os tipos que entram nos nomes mangled do SDK têm a mesma
 * forma de lá: CVBufferRef (So11CVBufferRefa), CVPixelBufferPoolRef (So20CVPixelBufferPoolRefa), CVTime e CVTimeStamp
 * (typedef de struct anônima: So6CVTimea, So11CVTimeStampa), struct CVSMPTETime (So11CVSMPTETimeV), os CF_ENUM/
 * CF_OPTIONS (So15CVSMPTETimeTypeV, So11CVTimeFlagsV...) e a classe ObjC IOSurface (So9IOSurfaceC), para a qual o
 * IOSurfaceRef faz ponte como no SDK.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <stdint.h>
#include <stddef.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

#pragma clang assume_nonnull begin
#pragma clang arc_cf_code_audited begin

#define CVMOS_SENDABLE __attribute__((swift_attr("@Sendable")))

typedef uint32_t OSType;
typedef int32_t CVReturn;
typedef uint64_t CVOptionFlags;

enum {
    kCVReturnSuccess = 0,
    kCVReturnFirst = -6660,
    kCVReturnError = kCVReturnFirst,
    kCVReturnInvalidArgument = -6661,
    kCVReturnAllocationFailed = -6662,
    kCVReturnUnsupported = -6663,
    kCVReturnInvalidDisplay = -6670,
    kCVReturnDisplayLinkAlreadyRunning = -6671,
    kCVReturnDisplayLinkNotRunning = -6672,
    kCVReturnDisplayLinkCallbacksNotSet = -6673,
    kCVReturnInvalidPixelFormat = -6680,
    kCVReturnInvalidSize = -6681,
    kCVReturnInvalidPixelBufferAttributes = -6682,
    kCVReturnPixelBufferNotOpenGLCompatible = -6683,
    kCVReturnPixelBufferNotMetalCompatible = -6684,
    kCVReturnWouldExceedAllocationThreshold = -6689,
    kCVReturnPoolAllocationFailed = -6690,
    kCVReturnInvalidPoolAttributes = -6691,
    kCVReturnRetry = -6692,
    kCVReturnLast = -6699
};

/* ---- CVBase.h */
struct CVSMPTETime {
    int16_t subframes;
    int16_t subframeDivisor;
    uint32_t counter;
    uint32_t type;
    uint32_t flags;
    int16_t hours;
    int16_t minutes;
    int16_t seconds;
    int16_t frames;
} CVMOS_SENDABLE;
typedef struct CVSMPTETime CVSMPTETime;

typedef CF_ENUM(uint32_t, CVSMPTETimeType) {
    kCVSMPTETimeType24 = 0,
    kCVSMPTETimeType25 = 1,
    kCVSMPTETimeType30Drop = 2,
    kCVSMPTETimeType30 = 3,
    kCVSMPTETimeType2997 = 4,
    kCVSMPTETimeType2997Drop = 5,
    kCVSMPTETimeType60 = 6,
    kCVSMPTETimeType5994 = 7
} CVMOS_SENDABLE;

typedef CF_OPTIONS(uint32_t, CVSMPTETimeFlags) {
    kCVSMPTETimeValid = (1L << 0),
    kCVSMPTETimeRunning = (1L << 1)
} CVMOS_SENDABLE;

typedef CF_OPTIONS(int32_t, CVTimeFlags) {
    kCVTimeIsIndefinite = 1 << 0
} CVMOS_SENDABLE;

typedef struct {
    int64_t timeValue;
    int32_t timeScale;
    int32_t flags;
} CVTime CVMOS_SENDABLE;

extern const CVTime kCVZeroTime;
extern const CVTime kCVIndefiniteTime;

typedef struct {
    uint32_t version;
    int32_t videoTimeScale;
    int64_t videoTime;
    uint64_t hostTime;
    double rateScalar;
    int64_t videoRefreshPeriod;
    CVSMPTETime smpteTime;
    uint64_t flags;
    uint64_t reserved;
} CVTimeStamp CVMOS_SENDABLE;

typedef CF_OPTIONS(uint64_t, CVTimeStampFlags) {
    kCVTimeStampVideoTimeValid = (1L << 0),
    kCVTimeStampHostTimeValid = (1L << 1),
    kCVTimeStampSMPTETimeValid = (1L << 2),
    kCVTimeStampVideoRefreshPeriodValid = (1L << 3),
    kCVTimeStampRateScalarValid = (1L << 4),
    kCVTimeStampTopField = (1L << 16),
    kCVTimeStampBottomField = (1L << 17),
    kCVTimeStampVideoHostTimeValid = (kCVTimeStampVideoTimeValid | kCVTimeStampHostTimeValid),
    kCVTimeStampIsInterlaced = (kCVTimeStampTopField | kCVTimeStampBottomField)
} CVMOS_SENDABLE;

/* ---- CGBitmapInfo (CGImage.h; o CoreGraphics.h do mOS não o declara) */
typedef CF_OPTIONS(uint32_t, CGBitmapInfo) {
    kCGBitmapAlphaInfoMask = 0x1F,
    kCGBitmapComponentInfoMask = 0xF00,
    kCGBitmapFloatInfoMask = 0xF00,
    kCGBitmapFloatComponents = (1 << 8),
    kCGBitmapByteOrderMask = 0x7000,
    kCGBitmapByteOrderDefault = (0 << 12),
    kCGBitmapByteOrder16Little = (1 << 12),
    kCGBitmapByteOrder32Little = (2 << 12),
    kCGBitmapByteOrder16Big = (3 << 12),
    kCGBitmapByteOrder32Big = (4 << 12)
};

/* ---- IOSurface: a classe ObjC e o IOSurfaceRef que faz ponte com ela, como no IOSurfaceRef.h/IOSurfaceObjC.h */
@class IOSurface;
typedef struct __attribute__((objc_bridge_mutable(IOSurface))) __IOSurface *IOSurfaceRef;
@interface IOSurface : NSObject
@end

/* ---- CVBuffer.h */
typedef CF_ENUM(uint32_t, CVAttachmentMode) {
    kCVAttachmentMode_ShouldNotPropagate = 0,
    kCVAttachmentMode_ShouldPropagate = 1
};
typedef struct __attribute__((objc_bridge(id))) __CVBuffer *CVBufferRef;
typedef CVBufferRef CVImageBufferRef;
typedef CVImageBufferRef CVPixelBufferRef;

void CVBufferSetAttachment(CVBufferRef buffer, CFStringRef key, CFTypeRef value, CVAttachmentMode attachmentMode);
void CVBufferRemoveAttachment(CVBufferRef buffer, CFStringRef key);
void CVBufferRemoveAllAttachments(CVBufferRef buffer);
void CVBufferSetAttachments(CVBufferRef buffer, CFDictionaryRef theAttachments, CVAttachmentMode attachmentMode);
void CVBufferPropagateAttachments(CVBufferRef sourceBuffer, CVBufferRef destinationBuffer);
CFDictionaryRef _Nullable CVBufferCopyAttachments(CVBufferRef buffer, CVAttachmentMode attachmentMode) CF_RETURNS_RETAINED;
CFTypeRef _Nullable CVBufferCopyAttachment(CVBufferRef buffer, CFStringRef key,
                                           CVAttachmentMode *_Nullable attachmentMode) CF_RETURNS_RETAINED;
Boolean CVBufferHasAttachment(CVBufferRef buffer, CFStringRef key);

/* ---- CVImageBuffer.h */
CGSize CVImageBufferGetEncodedSize(CVImageBufferRef imageBuffer);
CGSize CVImageBufferGetDisplaySize(CVImageBufferRef imageBuffer);
CGRect CVImageBufferGetCleanRect(CVImageBufferRef imageBuffer);
Boolean CVImageBufferIsFlipped(CVImageBufferRef imageBuffer);
CGColorSpaceRef _Nullable CVImageBufferGetColorSpace(CVImageBufferRef imageBuffer);

/* ---- CVPixelBuffer.h */
typedef CF_OPTIONS(CVOptionFlags, CVPixelBufferLockFlags) {
    kCVPixelBufferLock_ReadOnly = 0x00000001,
};
CFTypeID CVPixelBufferGetTypeID(void);
CVReturn CVPixelBufferCreate(CFAllocatorRef _Nullable allocator, size_t width, size_t height, OSType pixelFormatType,
                             CFDictionaryRef _Nullable pixelBufferAttributes,
                             CVPixelBufferRef _Nullable *_Nonnull pixelBufferOut CF_RETURNS_RETAINED);
CVReturn CVPixelBufferCreateResolvedAttributesDictionary(CFAllocatorRef _Nullable allocator,
                                                         CFArrayRef _Nullable attributes,
                                                         CFDictionaryRef _Nullable *_Nonnull resolvedDictionaryOut CF_RETURNS_RETAINED);
/* as bandeiras vão como CVOptionFlags (o mesmo uint64_t do CVPixelBufferLockFlags): assim a declaração é idêntica à
 * que o Vision_mos.h já faz, e os dois módulos clang a fundem */
CVReturn CVPixelBufferLockBaseAddress(CVPixelBufferRef pixelBuffer, CVOptionFlags lockFlags);
CVReturn CVPixelBufferUnlockBaseAddress(CVPixelBufferRef pixelBuffer, CVOptionFlags unlockFlags);
size_t CVPixelBufferGetWidth(CVPixelBufferRef pixelBuffer);
size_t CVPixelBufferGetHeight(CVPixelBufferRef pixelBuffer);
OSType CVPixelBufferGetPixelFormatType(CVPixelBufferRef pixelBuffer);
void *_Nullable CVPixelBufferGetBaseAddress(CVPixelBufferRef pixelBuffer);
size_t CVPixelBufferGetBytesPerRow(CVPixelBufferRef pixelBuffer);
size_t CVPixelBufferGetDataSize(CVPixelBufferRef pixelBuffer);
Boolean CVPixelBufferIsPlanar(CVPixelBufferRef pixelBuffer);
size_t CVPixelBufferGetPlaneCount(CVPixelBufferRef pixelBuffer);
size_t CVPixelBufferGetWidthOfPlane(CVPixelBufferRef pixelBuffer, size_t planeIndex);
size_t CVPixelBufferGetHeightOfPlane(CVPixelBufferRef pixelBuffer, size_t planeIndex);
void *_Nullable CVPixelBufferGetBaseAddressOfPlane(CVPixelBufferRef pixelBuffer, size_t planeIndex);
size_t CVPixelBufferGetBytesPerRowOfPlane(CVPixelBufferRef pixelBuffer, size_t planeIndex);
void CVPixelBufferGetExtendedPixels(CVPixelBufferRef pixelBuffer, size_t *_Nullable extraColumnsOnLeft,
                                    size_t *_Nullable extraColumnsOnRight, size_t *_Nullable extraRowsOnTop,
                                    size_t *_Nullable extraRowsOnBottom);
CVReturn CVPixelBufferFillExtendedPixels(CVPixelBufferRef pixelBuffer);
CFDictionaryRef CVPixelBufferCopyCreationAttributes(CVPixelBufferRef pixelBuffer) CF_RETURNS_RETAINED;
Boolean CVPixelBufferIsCompatibleWithAttributes(CVPixelBufferRef pixelBuffer, CFDictionaryRef _Nullable attributes);

/* ---- CVPixelBufferIOSurface.h */
IOSurfaceRef _Nullable CVPixelBufferGetIOSurface(CVPixelBufferRef _Nullable pixelBuffer);
CVReturn CVPixelBufferCreateWithIOSurface(CFAllocatorRef _Nullable allocator, IOSurfaceRef surface,
                                          CFDictionaryRef _Nullable pixelBufferAttributes,
                                          CVPixelBufferRef _Nullable *_Nonnull pixelBufferOut CF_RETURNS_RETAINED);

/* ---- CVPixelBufferPool.h */
typedef struct __attribute__((objc_bridge(id))) __CVPixelBufferPool *CVPixelBufferPoolRef;
typedef CF_OPTIONS(CVOptionFlags, CVPixelBufferPoolFlushFlags) {
    kCVPixelBufferPoolFlushExcessBuffers = 1,
};
CVReturn CVPixelBufferPoolCreate(CFAllocatorRef _Nullable allocator, CFDictionaryRef _Nullable poolAttributes,
                                 CFDictionaryRef _Nullable pixelBufferAttributes,
                                 CVPixelBufferPoolRef _Nullable *_Nonnull poolOut CF_RETURNS_RETAINED);
CFDictionaryRef _Nullable CVPixelBufferPoolGetAttributes(CVPixelBufferPoolRef pool);
CFDictionaryRef _Nullable CVPixelBufferPoolGetPixelBufferAttributes(CVPixelBufferPoolRef pool);
CVReturn CVPixelBufferPoolCreatePixelBuffer(CFAllocatorRef _Nullable allocator, CVPixelBufferPoolRef pixelBufferPool,
                                            CVPixelBufferRef _Nullable *_Nonnull pixelBufferOut CF_RETURNS_RETAINED);
CVReturn CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(CFAllocatorRef _Nullable allocator,
                                                             CVPixelBufferPoolRef pixelBufferPool,
                                                             CFDictionaryRef _Nullable auxAttributes,
                                                             CVPixelBufferRef _Nullable *_Nonnull pixelBufferOut CF_RETURNS_RETAINED);
void CVPixelBufferPoolFlush(CVPixelBufferPoolRef pool, CVPixelBufferPoolFlushFlags options);

/* ---- CVPixelFormatDescription.h */
CFDictionaryRef _Nullable CVPixelFormatDescriptionCreateWithPixelFormatType(CFAllocatorRef _Nullable allocator,
                                                                            OSType pixelFormat) CF_RETURNS_RETAINED;
void CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(CFDictionaryRef description, OSType pixelFormat);
Boolean CVIsCompressedPixelFormatAvailable(OSType pixelFormatType);

#pragma clang arc_cf_code_audited end
#pragma clang assume_nonnull end
