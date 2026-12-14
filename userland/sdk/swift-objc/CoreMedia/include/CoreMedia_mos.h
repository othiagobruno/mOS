/*
 * mOS — a parte do CoreMedia que o overlay Swift (../CoreMedia.swift) e o do AVFoundation usam, com os nomes, os
 * layouts e os valores da Apple: CMTime { value, timescale, flags, epoch } (24 bytes), CMTimeRange, as flags e os
 * métodos de arredondamento. As funções são as do libSystem do mOS (userland/libsystem/cmtime.c) e as constantes,
 * kCMTime* de vscode_cf.c/cmtime.c/wa_media_consts.c. CMTime é um typedef de struct anônima, como no SDK, para o Swift
 * mangar o tipo como So6CMTimea (o nome que os apps importam).
 * Só os overlays Swift leem este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>

#pragma clang assume_nonnull begin

typedef int64_t CMTimeValue;
typedef int32_t CMTimeScale;
typedef int64_t CMTimeEpoch;

typedef uint32_t CMTimeFlags;
enum __attribute__((flag_enum)) {
    kCMTimeFlags_Valid = 1UL << 0,
    kCMTimeFlags_HasBeenRounded = 1UL << 1,
    kCMTimeFlags_PositiveInfinity = 1UL << 2,
    kCMTimeFlags_NegativeInfinity = 1UL << 3,
    kCMTimeFlags_Indefinite = 1UL << 4,
    kCMTimeFlags_ImpliedValueFlagsMask = kCMTimeFlags_PositiveInfinity | kCMTimeFlags_NegativeInfinity | kCMTimeFlags_Indefinite,
};

typedef struct {
    CMTimeValue value;
    CMTimeScale timescale;
    CMTimeFlags flags;
    CMTimeEpoch epoch;
} CMTime;

typedef struct {
    CMTime start;
    CMTime duration;
} CMTimeRange;

/* CF_ENUM como no SDK: o Swift importa CMTimeRoundingMethod como struct (So20CMTimeRoundingMethodV) */
typedef enum __attribute__((enum_extensibility(open))) CMTimeRoundingMethod : uint32_t {
    kCMTimeRoundingMethod_RoundHalfAwayFromZero = 1,
    kCMTimeRoundingMethod_RoundTowardZero = 2,
    kCMTimeRoundingMethod_RoundAwayFromZero = 3,
    kCMTimeRoundingMethod_QuickTime = 4,
    kCMTimeRoundingMethod_RoundTowardPositiveInfinity = 5,
    kCMTimeRoundingMethod_RoundTowardNegativeInfinity = 6,
    kCMTimeRoundingMethod_Default = kCMTimeRoundingMethod_RoundHalfAwayFromZero,
} CMTimeRoundingMethod;

/* CMFormatDescriptionRef: tipo CF (objeto com isa), mangado como So22CMFormatDescriptionRefa */
typedef const struct __attribute__((objc_bridge(id))) opaqueCMFormatDescription *CMFormatDescriptionRef;

extern const CMTime kCMTimeInvalid __attribute__((swift_name("CMTime.invalid")));
extern const CMTime kCMTimeIndefinite __attribute__((swift_name("CMTime.indefinite")));
extern const CMTime kCMTimePositiveInfinity __attribute__((swift_name("CMTime.positiveInfinity")));
extern const CMTime kCMTimeNegativeInfinity __attribute__((swift_name("CMTime.negativeInfinity")));
extern const CMTime kCMTimeZero __attribute__((swift_name("CMTime.zero")));
extern const CMTimeRange kCMTimeRangeZero __attribute__((swift_name("CMTimeRange.zero")));
extern const CMTimeRange kCMTimeRangeInvalid __attribute__((swift_name("CMTimeRange.invalid")));

CMTime CMTimeMake(int64_t value, int32_t timescale);
CMTime CMTimeMakeWithSeconds(double seconds, int32_t preferredTimescale);
double CMTimeGetSeconds(CMTime time);
CMTime CMTimeConvertScale(CMTime time, int32_t newTimescale, CMTimeRoundingMethod method);
int32_t CMTimeCompare(CMTime time1, CMTime time2);
CMTime CMTimeAdd(CMTime lhs, CMTime rhs);
CMTime CMTimeSubtract(CMTime lhs, CMTime rhs);
CMTime CMTimeMultiply(CMTime time, int32_t multiplier);
CMTime CMTimeMultiplyByRatio(CMTime time, int32_t multiplier, int32_t divisor);
CMTime CMTimeAbsoluteValue(CMTime time);
CMTime CMTimeMinimum(CMTime time1, CMTime time2);
CMTime CMTimeMaximum(CMTime time1, CMTime time2);

CMTimeRange CMTimeRangeMake(CMTime start, CMTime duration);
CMTimeRange CMTimeRangeFromTimeToTime(CMTime start, CMTime end);
CMTimeRange CMTimeRangeGetUnion(CMTimeRange range, CMTimeRange otherRange);
CMTimeRange CMTimeRangeGetIntersection(CMTimeRange range, CMTimeRange otherRange);
CMTime CMTimeRangeGetEnd(CMTimeRange range);
uint8_t CMTimeRangeContainsTime(CMTimeRange range, CMTime time);
uint8_t CMTimeRangeContainsTimeRange(CMTimeRange range, CMTimeRange otherRange);
uint8_t CMTimeRangeEqual(CMTimeRange range1, CMTimeRange range2);

#pragma clang assume_nonnull end
