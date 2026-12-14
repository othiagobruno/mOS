/*
 * mOS — a parte ObjC do BackgroundAssets que o overlay Swift (../*.swift) usa, com os nomes, os seletores, os valores
 * e os nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT) do SDK da Apple, para os nomes mangled saírem iguais
 * ($sSo18BAAppExtensionInfoC16BackgroundAssetsE..., $sSo17BADownloadManagerC16BackgroundAssetsE...). As classes são as
 * do libSystem do mOS (classes_sdk_tab.inc); as constantes, de backgroundassets_consts_sdk.c e backgroundassets_onda14.c.
 * O Foundation.h do mOS não declara a autenticação do URLSession; os três tipos dela vão aqui, com os nomes C do SDK
 * (o mangling dos apps usa So28NSURLAuthenticationChallengeC, So15NSURLCredentialC e
 * So36NSURLSessionAuthChallengeDispositionV). O mOS não tem o tipo URLSession: a disposição fica com o nome C no Swift
 * (o mangling é o mesmo). Quando o Foundation do mOS os declarar, saem daqui.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>

#ifndef NS_UNAVAILABLE
#define NS_UNAVAILABLE __attribute__((unavailable))
#endif
#ifndef NS_SWIFT_SENDABLE
#define NS_SWIFT_SENDABLE __attribute__((swift_attr("@Sendable")))
#endif

NS_ASSUME_NONNULL_BEGIN

/* ---------------------------------------------------------------- NSURLSession.h / NSURLAuthenticationChallenge.h */
typedef NS_ENUM(NSInteger, NSURLSessionAuthChallengeDisposition) {
    NSURLSessionAuthChallengeUseCredential = 0,
    NSURLSessionAuthChallengePerformDefaultHandling = 1,
    NSURLSessionAuthChallengeCancelAuthenticationChallenge = 2,
    NSURLSessionAuthChallengeRejectProtectionSpace = 3,
};

#ifndef MOS_NSURLCREDENTIAL_DECLARED
#define MOS_NSURLCREDENTIAL_DECLARED
NS_SWIFT_NAME(URLCredential)
@interface NSURLCredential : NSObject <NSSecureCoding, NSCopying>
@end
#endif

#ifndef MOS_NSURLAUTHENTICATIONCHALLENGE_DECLARED
#define MOS_NSURLAUTHENTICATIONCHALLENGE_DECLARED
NS_SWIFT_NAME(URLAuthenticationChallenge)
@interface NSURLAuthenticationChallenge : NSObject <NSSecureCoding>
@property (readonly) NSInteger previousFailureCount;
@end
#endif

/* ---------------------------------------------------------------- BATypes.h */
typedef NS_ENUM(NSInteger, BAContentRequest) {
    BAContentRequestInstall = 1,
    BAContentRequestUpdate,
    BAContentRequestPeriodic,
    BAContentRequestLanguageChange,
};

/* ---------------------------------------------------------------- BASizeCalculationMethod.h */
typedef NS_ENUM(NSInteger, BASizeCalculationMethod) {
    BASizeCalculationMethodLogical,
    BASizeCalculationMethodAllocated,
} NS_SWIFT_NAME(SizeCalculationMethod);

/* ---------------------------------------------------------------- BADownload.h */
@class BADownload;

typedef NS_ENUM(NSInteger, BADownloadState) {
    BADownloadStateFailed = -1,
    BADownloadStateCreated = 0,
    BADownloadStateWaiting,
    BADownloadStateDownloading,
    BADownloadStateFinished,
} NS_SWIFT_NAME(BADownload.State);

typedef NSInteger BADownloaderPriority NS_TYPED_EXTENSIBLE_ENUM NS_SWIFT_NAME(BADownload.Priority);
FOUNDATION_EXPORT const BADownloaderPriority BADownloaderPriorityMin;
FOUNDATION_EXPORT const BADownloaderPriority BADownloaderPriorityDefault;
FOUNDATION_EXPORT const BADownloaderPriority BADownloaderPriorityMax;

NS_SWIFT_SENDABLE
@interface BADownload : NSObject <NSCoding, NSSecureCoding, NSCopying>
@property (readonly, nonatomic) BADownloadState state;
@property (readonly, nonatomic) NSString *identifier;
@property (readonly, nonatomic) NSString *uniqueIdentifier;
@property (readonly) BADownloaderPriority priority;
@property (readonly) BOOL isEssential;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

/* ---------------------------------------------------------------- BAURLDownload.h */
NS_SWIFT_SENDABLE
@interface BAURLDownload : BADownload <NSCopying>
- (instancetype)initWithIdentifier:(NSString *)identifier
                           request:(NSURLRequest *)request
        applicationGroupIdentifier:(NSString *)applicationGroupIdentifier
                          priority:(BADownloaderPriority)priority;
@end

/* ---------------------------------------------------------------- BAAppExtensionInfo.h */
NS_SWIFT_SENDABLE
@interface BAAppExtensionInfo : NSObject <NSSecureCoding>
@property (readonly, strong, nullable) NSNumber *restrictedDownloadSizeRemaining NS_REFINED_FOR_SWIFT;
@property (readonly, strong, nullable) NSNumber *restrictedEssentialDownloadSizeRemaining NS_REFINED_FOR_SWIFT;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

/* ---------------------------------------------------------------- BADownloadManager.h */
@protocol BADownloadManagerDelegate <NSObject>
@optional
- (void)downloadDidBegin:(BADownload *)download;
- (void)downloadDidPause:(BADownload *)download;
- (void)download:(BADownload *)download didWriteBytes:(int64_t)bytesWritten
                                    totalBytesWritten:(int64_t)totalBytesWritten
                            totalBytesExpectedToWrite:(int64_t)totalExpectedBytes;
- (void)download:(BADownload *)download failedWithError:(NSError *)error;
- (void)download:(BADownload *)download finishedWithFileURL:(NSURL *)fileURL;
@end

@interface BADownloadManager : NSObject
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

/* ---------------------------------------------------------------- BAError.h / BAManagedError.h */
FOUNDATION_EXPORT NSString *const BAErrorDomain;
FOUNDATION_EXPORT NSString *const BAManagedErrorDomain NS_REFINED_FOR_SWIFT;

typedef NS_ENUM(NSInteger, BAErrorCode) {
    BAErrorCodeDownloadInvalid = 0,
    BAErrorCodeCallFromExtensionNotAllowed = 50,
    BAErrorCodeCallFromInactiveProcessNotAllowed = 51,
    BAErrorCodeCallerConnectionNotAccepted = 55,
    BAErrorCodeCallerConnectionInvalid = 56,
    BAErrorCodeDownloadAlreadyScheduled = 100,
    BAErrorCodeDownloadNotScheduled = 101,
    BAErrorCodeDownloadFailedToStart = 102,
    BAErrorCodeDownloadAlreadyFailed = 103,
    BAErrorCodeDownloadEssentialDownloadNotPermitted = 109,
    BAErrorCodeDownloadBackgroundActivityProhibited = 111,
    BAErrorCodeDownloadWouldExceedAllowance = 112,
    BAErrorCodeDownloadDoesNotExist = 113,
    BAErrorCodeSessionDownloadDisallowedByDomain = 202,
    BAErrorCodeSessionDownloadDisallowedByAllowance = 203,
    BAErrorCodeSessionDownloadAllowanceExceeded = 204,
    BAErrorCodeSessionDownloadNotPermittedBeforeAppLaunch = 206,
};

NS_ASSUME_NONNULL_END
