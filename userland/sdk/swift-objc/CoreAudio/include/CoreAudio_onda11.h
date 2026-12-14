/*
 * mOS — onda 11: o que as classes AudioHardware* (../CoreAudioOnda11*.swift) usam do HAL do libSystem
 * (userland/libsystem/coreaudio.c, openbot_audiotap.c, coreaudio_onda11.c), com os nomes, os tipos e o layout do
 * CoreAudioTypes/AudioHardware.h da Apple para os nomes mangled saírem iguais (So14AudioTimeStampV,
 * So27AudioObjectPropertyAddressV, So16CATapDescriptionC...). Só o overlay Swift lê este cabeçalho.
 */
#pragma once
#include <stdint.h>
#import <Foundation/Foundation.h>
#include <os/workgroup.h>

#pragma clang assume_nonnull begin

#ifndef CF_ENUM
#define CF_ENUM(_t, _n) enum _n : _t _n; enum _n : _t
#endif
#ifndef CF_OPTIONS
#define CF_OPTIONS(_t, _n) enum __attribute__((flag_enum)) _n : _t _n; enum _n : _t
#endif

typedef int32_t OSStatus_mos_ca;   /* o OSStatus do MacTypes.h (Int32) */

/* ---------------------------------------------------------------- CoreAudioTypes */
struct AudioValueRange {
    double mMinimum;
    double mMaximum;
};
typedef struct AudioValueRange AudioValueRange;

typedef uint32_t AudioFormatID;
typedef uint32_t AudioFormatFlags;
struct AudioStreamBasicDescription {
    double mSampleRate;
    AudioFormatID mFormatID;
    AudioFormatFlags mFormatFlags;
    uint32_t mBytesPerPacket;
    uint32_t mFramesPerPacket;
    uint32_t mBytesPerFrame;
    uint32_t mChannelsPerFrame;
    uint32_t mBitsPerChannel;
    uint32_t mReserved;
};
typedef struct AudioStreamBasicDescription AudioStreamBasicDescription;

typedef CF_ENUM(uint32_t, SMPTETimeType) { kSMPTETimeType24 = 0 };
typedef CF_OPTIONS(uint32_t, SMPTETimeFlags) { kSMPTETimeUnknown = 0, kSMPTETimeValid = 1U << 0, kSMPTETimeRunning = 1U << 1 };
struct SMPTETime {
    int16_t mSubframes;
    int16_t mSubframeDivisor;
    uint32_t mCounter;
    SMPTETimeType mType;
    SMPTETimeFlags mFlags;
    int16_t mHours;
    int16_t mMinutes;
    int16_t mSeconds;
    int16_t mFrames;
};
typedef struct SMPTETime SMPTETime;

typedef CF_OPTIONS(uint32_t, AudioTimeStampFlags) {
    kAudioTimeStampNothingValid = 0,
    kAudioTimeStampSampleTimeValid = 1U << 0,
    kAudioTimeStampHostTimeValid = 1U << 1,
    kAudioTimeStampRateScalarValid = 1U << 2,
    kAudioTimeStampWordClockTimeValid = 1U << 3,
    kAudioTimeStampSMPTETimeValid = 1U << 4,
};
struct AudioTimeStamp {
    double mSampleTime;
    uint64_t mHostTime;
    double mRateScalar;
    uint64_t mWordClockTime;
    SMPTETime mSMPTETime;
    AudioTimeStampFlags mFlags;
    uint32_t mReserved;
};
typedef struct AudioTimeStamp AudioTimeStamp;

typedef uint32_t AudioChannelLabel;
typedef uint32_t AudioChannelLayoutTag;
typedef CF_OPTIONS(uint32_t, AudioChannelBitmap) {
    kAudioChannelBit_Left = 1U << 0,
    kAudioChannelBit_Right = 1U << 1,
    kAudioChannelBit_Center = 1U << 2,
    kAudioChannelBit_LFEScreen = 1U << 3,
};
typedef CF_OPTIONS(uint32_t, AudioChannelFlags) {
    kAudioChannelFlags_AllOff = 0,
    kAudioChannelFlags_RectangularCoordinates = 1U << 0,
    kAudioChannelFlags_SphericalCoordinates = 1U << 1,
    kAudioChannelFlags_Meters = 1U << 2,
};
struct AudioChannelDescription {
    AudioChannelLabel mChannelLabel;
    AudioChannelFlags mChannelFlags;
    float mCoordinates[3];
};
typedef struct AudioChannelDescription AudioChannelDescription;
struct AudioChannelLayout {
    AudioChannelLayoutTag mChannelLayoutTag;
    AudioChannelBitmap mChannelBitmap;
    uint32_t mNumberChannelDescriptions;
    AudioChannelDescription mChannelDescriptions[1];
};
typedef struct AudioChannelLayout AudioChannelLayout;

/* ---------------------------------------------------------------- AudioHardwareBase.h */
typedef uint32_t AudioObjectID;
typedef uint32_t AudioClassID;
typedef uint32_t AudioObjectPropertySelector;
typedef uint32_t AudioObjectPropertyScope;
typedef uint32_t AudioObjectPropertyElement;
struct AudioObjectPropertyAddress {
    AudioObjectPropertySelector mSelector;
    AudioObjectPropertyScope mScope;
    AudioObjectPropertyElement mElement;
};
typedef struct AudioObjectPropertyAddress AudioObjectPropertyAddress;
enum { kAudioObjectPropertyScopeGlobal = 0x676c6f62u /* 'glob' */, kAudioObjectPropertyElementMain = 0u };

struct AudioStreamRangedDescription {
    AudioStreamBasicDescription mFormat;
    AudioValueRange mSampleRateRange;
};
typedef struct AudioStreamRangedDescription AudioStreamRangedDescription;

typedef CF_ENUM(uint32_t, AudioHardwarePowerHint) {
    kAudioHardwarePowerHintNone = 0,
    kAudioHardwarePowerHintFavorSavingPower = 1,
};

/* ---------------------------------------------------------------- AudioHardware.h */
typedef OSStatus_mos_ca (*AudioDeviceIOProc)(AudioObjectID inDevice, const AudioTimeStamp *inNow,
                                             const AudioBufferList *inInputData, const AudioTimeStamp *inInputTime,
                                             AudioBufferList *outOutputData, const AudioTimeStamp *inOutputTime,
                                             void *_Nullable inClientData);
typedef AudioDeviceIOProc AudioDeviceIOProcID;
typedef void (^AudioObjectPropertyListenerBlock)(uint32_t inNumberAddresses,
                                                 const AudioObjectPropertyAddress *inAddresses);

Boolean AudioObjectHasProperty(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress);
OSStatus_mos_ca AudioObjectIsPropertySettable(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress,
                                              Boolean *outIsSettable);
OSStatus_mos_ca AudioObjectGetPropertyDataSize(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress,
                                               uint32_t inQualifierDataSize, const void *_Nullable inQualifierData,
                                               uint32_t *outDataSize);
OSStatus_mos_ca AudioObjectGetPropertyData(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress,
                                           uint32_t inQualifierDataSize, const void *_Nullable inQualifierData,
                                           uint32_t *ioDataSize, void *outData);
OSStatus_mos_ca AudioObjectSetPropertyData(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress,
                                           uint32_t inQualifierDataSize, const void *_Nullable inQualifierData,
                                           uint32_t inDataSize, const void *inData);
OSStatus_mos_ca AudioObjectAddPropertyListenerBlock(AudioObjectID inObjectID, const AudioObjectPropertyAddress *inAddress,
                                                    dispatch_queue_t _Nullable inDispatchQueue,
                                                    AudioObjectPropertyListenerBlock inListener);
OSStatus_mos_ca AudioObjectRemovePropertyListenerBlock(AudioObjectID inObjectID,
                                                       const AudioObjectPropertyAddress *inAddress,
                                                       dispatch_queue_t _Nullable inDispatchQueue,
                                                       AudioObjectPropertyListenerBlock inListener);
OSStatus_mos_ca AudioHardwareUnload(void);
OSStatus_mos_ca AudioHardwareCreateAggregateDevice(NSDictionary *inDescription, AudioObjectID *outDeviceID);
OSStatus_mos_ca AudioHardwareDestroyAggregateDevice(AudioObjectID inDeviceID);
OSStatus_mos_ca AudioDeviceStart(AudioObjectID inDevice, AudioDeviceIOProcID _Nullable inProcID);
OSStatus_mos_ca AudioDeviceStartAtTime(AudioObjectID inDevice, AudioDeviceIOProcID _Nullable inProcID,
                                       AudioTimeStamp *ioRequestedStartTime, uint32_t inFlags);
OSStatus_mos_ca AudioDeviceStop(AudioObjectID inDevice, AudioDeviceIOProcID _Nullable inProcID);
OSStatus_mos_ca AudioDeviceGetCurrentTime(AudioObjectID inDevice, AudioTimeStamp *outTime);
OSStatus_mos_ca AudioDeviceTranslateTime(AudioObjectID inDevice, const AudioTimeStamp *inTime, AudioTimeStamp *outTime);
OSStatus_mos_ca AudioDeviceGetNearestStartTime(AudioObjectID inDevice, AudioTimeStamp *ioRequestedStartTime,
                                               uint32_t inFlags);

/* ---------------------------------------------------------------- AudioHardwareTapping.h / CATapDescription.h */
@class CATapDescription;
OSStatus_mos_ca AudioHardwareCreateProcessTap(CATapDescription *_Nullable inDescription, AudioObjectID *outTapID);
OSStatus_mos_ca AudioHardwareDestroyProcessTap(AudioObjectID inTapID);

typedef NS_ENUM(NSInteger, CATapMuteBehavior) {
    CATapUnmuted = 0,
    CATapMuted = 1,
    CATapMutedWhenTapped = 2
};

@interface CATapDescription : NSObject
- (instancetype)init;
- (instancetype)initStereoMixdownOfProcesses:(NSArray<NSNumber *> *)processesObjectIDsToIncludeInTap NS_REFINED_FOR_SWIFT;
- (instancetype)initStereoGlobalTapButExcludeProcesses:(NSArray<NSNumber *> *)processesObjectIDsToExcludeFromTap NS_REFINED_FOR_SWIFT;
- (instancetype)initMonoMixdownOfProcesses:(NSArray<NSNumber *> *)processesObjectIDsToIncludeInTap NS_REFINED_FOR_SWIFT;
- (instancetype)initMonoGlobalTapButExcludeProcesses:(NSArray<NSNumber *> *)processesObjectIDsToExcludeFromTap NS_REFINED_FOR_SWIFT;
- (instancetype)initWithProcesses:(NSArray<NSNumber *> *)processesObjectIDsToIncludeInTap
                     andDeviceUID:(NSString *)deviceUID
                       withStream:(NSInteger)stream NS_REFINED_FOR_SWIFT;
- (instancetype)initExcludingProcesses:(NSArray<NSNumber *> *)processesObjectIDsToExcludeFromTap
                          andDeviceUID:(NSString *)deviceUID
                            withStream:(NSInteger)stream NS_REFINED_FOR_SWIFT;
@property (atomic, copy) NSString *name;
@property (atomic, copy) NSUUID *UUID;
@property (atomic, copy, readwrite) NSArray<NSNumber *> *processes NS_REFINED_FOR_SWIFT;
@property (atomic, copy, readwrite) NSArray<NSString *> *bundleIDs;
@property (atomic, readwrite, getter=isMono) BOOL mono;
@property (atomic, readwrite, getter=isExclusive) BOOL exclusive;
@property (atomic, readwrite, getter=isMixdown) BOOL mixdown;
@property (atomic, readwrite, getter=isPrivate, setter=setPrivate:) BOOL privateTap;
@property (atomic, readwrite, getter=isProcessRestoreEnabled) BOOL processRestoreEnabled;
@property (atomic, readwrite, getter=isMuted) CATapMuteBehavior muteBehavior;
@property (atomic, copy, nullable) NSString *deviceUID;
@property (atomic, copy, nullable) NSNumber *stream NS_REFINED_FOR_SWIFT;
@end

#pragma clang assume_nonnull end
