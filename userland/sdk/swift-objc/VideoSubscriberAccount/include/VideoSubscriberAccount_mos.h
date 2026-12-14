/*
 * mOS — a parte ObjC do VideoSubscriberAccount que o overlay Swift (../*.swift) usa, com os nomes, os seletores, os
 * valores e os nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT) do SDK da Apple, para os nomes mangled saírem
 * iguais ($sSo20VSUserAccountManagerC22VideoSubscriberAccountE..., $s22VideoSubscriberAccount13VSUserAccountV...).
 * As classes são as do libSystem do mOS (classes_sdk_tab.c, videosubscriberaccount_onda14.c). Só o overlay Swift lê
 * este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, VSUserAccountType) {
    VSUserAccountTypeFree,
    VSUserAccountTypePaid
} NS_REFINED_FOR_SWIFT;

typedef NS_ENUM(NSInteger, VSOriginatingDeviceCategory) {
    VSOriginatingDeviceCategoryMobile,
    VSOriginatingDeviceCategoryOther
} NS_REFINED_FOR_SWIFT;

typedef NS_ENUM(NSInteger, VSAutoSignInAuthorization) {
    VSAutoSignInAuthorizationNotDetermined = 0,
    VSAutoSignInAuthorizationGranted,
    VSAutoSignInAuthorizationDenied
} NS_REFINED_FOR_SWIFT;

NS_REFINED_FOR_SWIFT
@interface VSAppleSubscription : NSObject
@property (nonatomic, strong) NSString *customerID;
@property (nonatomic, strong) NSArray<NSString *> *productCodes;
- (instancetype)initWithCustomerID:(NSString *)customerID productCodes:(NSArray<NSString *> *)productCodes;
@end

NS_REFINED_FOR_SWIFT
@interface VSUserAccount : NSObject
@property (nonatomic, copy, nullable) NSURL *updateURL;
@property (nonatomic, assign) BOOL requiresSystemTrust;
@property (nonatomic, strong, nullable) NSString *accountProviderIdentifier;
@property (nonatomic, copy, nullable) NSString *identifier;
@property (nonatomic, assign) VSUserAccountType accountType;
@property (nonatomic, assign, getter=isSignedOut) BOOL signedOut;
@property (nonatomic, copy, nullable) NSDate *subscriptionBillingCycleEndDate;
@property (nonatomic, copy, nullable) NSArray<NSString *> *tierIdentifiers;
@property (nonatomic, copy, nullable) NSString *billingIdentifier;
@property (nonatomic, copy, nullable) NSString *authenticationData;
@property (nonatomic, readonly, getter=isFromCurrentDevice) BOOL fromCurrentDevice;
@property (nonatomic, readonly) VSOriginatingDeviceCategory deviceCategory;
@property (nonatomic, strong, nullable) VSAppleSubscription *appleSubscription;
- (instancetype)initWithAccountType:(VSUserAccountType)accountType updateURL:(nullable NSURL *)url;
@end

NS_REFINED_FOR_SWIFT
@interface VSAutoSignInToken : NSObject
@property (nonatomic, readonly) VSAutoSignInAuthorization authorization;
@property (nonatomic, readonly, nullable) NSString *value;
@end

typedef NS_OPTIONS(NSInteger, VSUserAccountQueryOptions) {
    VSUserAccountQueryNone = 0,
    VSUserAccountQueryAllDevices
} NS_SWIFT_NAME(VSUserAccountManager.QueryOptions);

@interface VSUserAccountManager : NSObject
@property (nonatomic, readonly, class) VSUserAccountManager *sharedUserAccountManager;
- (void)updateUserAccount:(VSUserAccount *)account completion:(void (^ _Nullable)(NSError * _Nullable error))completion NS_REFINED_FOR_SWIFT;
- (void)queryUserAccountsWithOptions:(VSUserAccountQueryOptions)options completion:(void (^)(NSArray<VSUserAccount *> * _Nullable accounts, NSError * _Nullable error))completion NS_REFINED_FOR_SWIFT;
- (void)queryAutoSignInTokenWithCompletionHandler:(void(^)(VSAutoSignInToken *_Nullable token, NSError *_Nullable error))completion NS_REFINED_FOR_SWIFT;
- (void)deleteAutoSignInTokenWithCompletionHandler:(void(^)(NSError *_Nullable error))completion NS_REFINED_FOR_SWIFT;
@end

NS_ASSUME_NONNULL_END
