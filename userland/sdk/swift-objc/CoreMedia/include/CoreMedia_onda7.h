/*
 * mOS — a parte da API C de CMSync.h e CMSimpleQueue.h que o overlay Swift da onda 7 (../CoreMediaOnda7Sync.swift e
 * ../CoreMediaOnda7Filas.swift) usa, com os nomes, os tipos e as assinaturas do SDK da Apple. As funções são as do
 * libSystem do mOS (cmtime.c, openbot_cm.c, vscode_media.c) e a constante, de cm_constantes.c.
 * CMClockRef/CMTimebaseRef/CMSimpleQueueRef são ponteiros não const de struct opaca com objc_bridge, como no SDK, para
 * o Swift importar os tipos CF CMClock, CMTimebase e CMSimpleQueue (So10CMClockRefa, So13CMTimebaseRefa,
 * So16CMSimpleQueueRefa).
 * Só os overlays Swift leem este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>
#include "CoreMedia_mos.h"

#pragma clang assume_nonnull begin
#pragma clang arc_cf_code_audited begin

typedef int32_t OSStatus;
typedef double Float64;   /* MacTypes.h, que o CoreFoundation do mOS não traz */

/* CM_SWIFT_SENDABLE do SDK: relógio e timebase são Sendable no Swift (CMSyncProtocol: Sendable) */
typedef struct __attribute__((objc_bridge(id))) OpaqueCMClock *CMClockRef __attribute__((swift_attr("@Sendable")));
typedef struct __attribute__((objc_bridge(id))) OpaqueCMTimebase *CMTimebaseRef __attribute__((swift_attr("@Sendable")));
typedef CFTypeRef CMClockOrTimebaseRef;
typedef struct __attribute__((objc_bridge(id))) opaqueCMSimpleQueue *CMSimpleQueueRef;

/* ---- CMClock */
CFTypeID CMClockGetTypeID(void);
CMClockRef CMClockGetHostTimeClock(void);
uint64_t CMClockConvertHostTimeToSystemUnits(CMTime hostTime);
CMTime CMClockMakeHostTimeFromSystemUnits(uint64_t hostTime);
CMTime CMClockGetTime(CMClockRef clock);
OSStatus CMClockGetAnchorTime(CMClockRef clock, CMTime *clockTimeOut, CMTime *referenceClockTimeOut);
Boolean CMClockMightDrift(CMClockRef clock, CMClockRef otherClock);
void CMClockInvalidate(CMClockRef clock);
Boolean CMClockImplementsGetPreferredStartTimePattern(CMClockRef clock);
OSStatus CMClockGetPreferredStartTimePattern(CMClockRef clock, CMTime *_Nullable outClockStartTime,
                                             CMTime *_Nullable outHostClockStartTime,
                                             CMTime *_Nullable outDeltaBetweenPreferredStartTimes);

/* ---- CMAudioDeviceClock (AudioDeviceID como no AudioHardwareBase.h do CoreAudio) */
typedef uint32_t AudioObjectID;
typedef AudioObjectID AudioDeviceID;
OSStatus CMAudioDeviceClockCreate(CFAllocatorRef _Nullable allocator, CFStringRef _Nullable deviceUID,
                                  CMClockRef _Nullable *_Nonnull clockOut CF_RETURNS_RETAINED);
OSStatus CMAudioDeviceClockCreateFromAudioDeviceID(CFAllocatorRef _Nullable allocator, AudioDeviceID deviceID,
                                                   CMClockRef _Nullable *_Nonnull clockOut CF_RETURNS_RETAINED);
OSStatus CMAudioDeviceClockSetAudioDeviceUID(CMClockRef clock, CFStringRef _Nullable deviceUID);
OSStatus CMAudioDeviceClockSetAudioDeviceID(CMClockRef clock, AudioDeviceID deviceID);
OSStatus CMAudioDeviceClockGetAudioDevice(CMClockRef clock, CFStringRef _Nullable *_Nullable deviceUIDOut,
                                          AudioDeviceID *_Nullable deviceIDOut,
                                          uint8_t *_Nullable trackingDefaultDeviceOut);   /* Boolean* (o mesmo ABI) */

/* ---- CMTimebase */
CFTypeID CMTimebaseGetTypeID(void);
OSStatus CMTimebaseCreateWithSourceClock(CFAllocatorRef _Nullable allocator, CMClockRef sourceClock,
                                         CMTimebaseRef _Nullable *_Nonnull timebaseOut CF_RETURNS_RETAINED);
OSStatus CMTimebaseCreateWithSourceTimebase(CFAllocatorRef _Nullable allocator, CMTimebaseRef sourceTimebase,
                                            CMTimebaseRef _Nullable *_Nonnull timebaseOut CF_RETURNS_RETAINED);
CMTimebaseRef _Nullable CMTimebaseCopySourceTimebase(CMTimebaseRef timebase) CF_RETURNS_RETAINED;
CMClockRef _Nullable CMTimebaseCopySourceClock(CMTimebaseRef timebase) CF_RETURNS_RETAINED;
CMClockOrTimebaseRef CMTimebaseCopySource(CMTimebaseRef timebase) CF_RETURNS_RETAINED;
CMClockRef CMTimebaseCopyUltimateSourceClock(CMTimebaseRef timebase) CF_RETURNS_RETAINED;
OSStatus CMTimebaseSetSourceClock(CMTimebaseRef timebase, CMClockRef newSourceClock);
OSStatus CMTimebaseSetSourceTimebase(CMTimebaseRef timebase, CMTimebaseRef newSourceTimebase);
CMTime CMTimebaseGetTime(CMTimebaseRef timebase);
CMTime CMTimebaseGetTimeWithTimeScale(CMTimebaseRef timebase, CMTimeScale timescale, CMTimeRoundingMethod method);
OSStatus CMTimebaseSetTime(CMTimebaseRef timebase, CMTime time);
OSStatus CMTimebaseSetAnchorTime(CMTimebaseRef timebase, CMTime timebaseTime, CMTime immediateSourceTime);
Float64 CMTimebaseGetRate(CMTimebaseRef timebase);
OSStatus CMTimebaseGetTimeAndRate(CMTimebaseRef timebase, CMTime *_Nullable timeOut, Float64 *_Nullable rateOut);
OSStatus CMTimebaseSetRate(CMTimebaseRef timebase, Float64 rate);
OSStatus CMTimebaseSetRateAndAnchorTime(CMTimebaseRef timebase, Float64 rate, CMTime timebaseTime,
                                        CMTime immediateSourceTime);
Float64 CMTimebaseGetEffectiveRate(CMTimebaseRef timebase);
OSStatus CMTimebaseNotificationBarrier(CMTimebaseRef timebase);
extern const CFStringRef kCMTimebaseNotificationKey_EventTime;

/* ---- CMSync (relógio ou timebase) */
Float64 CMSyncGetRelativeRate(CMClockOrTimebaseRef ofClockOrTimebase, CMClockOrTimebaseRef relativeToClockOrTimebase);
OSStatus CMSyncGetRelativeRateAndAnchorTime(CMClockOrTimebaseRef ofClockOrTimebase,
                                            CMClockOrTimebaseRef relativeToClockOrTimebase,
                                            Float64 *_Nullable outRelativeRate,
                                            CMTime *_Nullable outOfClockOrTimebaseAnchorTime,
                                            CMTime *_Nullable outRelativeToClockOrTimebaseAnchorTime);
CMTime CMSyncConvertTime(CMTime time, CMClockOrTimebaseRef fromClockOrTimebase, CMClockOrTimebaseRef toClockOrTimebase);
Boolean CMSyncMightDrift(CMClockOrTimebaseRef clockOrTimebase1, CMClockOrTimebaseRef clockOrTimebase2);
CMTime CMSyncGetTime(CMClockOrTimebaseRef clockOrTimebase);

/* ---- CMSimpleQueue */
CFTypeID CMSimpleQueueGetTypeID(void);
OSStatus CMSimpleQueueCreate(CFAllocatorRef _Nullable allocator, int32_t capacity,
                             CMSimpleQueueRef _Nullable *_Nonnull queueOut CF_RETURNS_RETAINED);
OSStatus CMSimpleQueueEnqueue(CMSimpleQueueRef queue, const void *element);
const void *_Nullable CMSimpleQueueDequeue(CMSimpleQueueRef queue);
const void *_Nullable CMSimpleQueueGetHead(CMSimpleQueueRef queue);
OSStatus CMSimpleQueueReset(CMSimpleQueueRef queue);
int32_t CMSimpleQueueGetCapacity(CMSimpleQueueRef queue);
int32_t CMSimpleQueueGetCount(CMSimpleQueueRef queue);

#pragma clang arc_cf_code_audited end
#pragma clang assume_nonnull end
