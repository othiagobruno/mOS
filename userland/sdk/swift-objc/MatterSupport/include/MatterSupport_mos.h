/*
 * mOS — a parte ObjC que o overlay Swift do MatterSupport (../*.swift) usa: o MTRSetupPayload do Matter do libSystem
 * (matter_onda8_classes.c) e os tipos de rede Wi-Fi do comissionamento, com os nomes, os valores e os nomes Swift do
 * SDK da Apple, para os nomes mangled saírem iguais (So15MTRSetupPayloadC, So36MTRNetworkCommissioningWiFiSecurityV,
 * So32MTRNetworkCommissioningWiFiBandV). O mOS não tem overlay Swift do Matter: se um dia tiver, este cabeçalho passa a
 * importar o módulo dele em vez de declarar estes tipos.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/* MTRBaseClusters.h */
typedef NS_OPTIONS(uint8_t, MTRNetworkCommissioningWiFiSecurity) {
    MTRNetworkCommissioningWiFiSecurityUnencrypted = 0x1,
    MTRNetworkCommissioningWiFiSecurityWEP = 0x2,
    MTRNetworkCommissioningWiFiSecurityWPAPersonal = 0x4,
    MTRNetworkCommissioningWiFiSecurityWPA2Personal = 0x8,
    MTRNetworkCommissioningWiFiSecurityWPA3Personal = 0x10,
};

typedef NS_ENUM(uint8_t, MTRNetworkCommissioningWiFiBand) {
    MTRNetworkCommissioningWiFiBand2G4 = 0x00,
    MTRNetworkCommissioningWiFiBand3G65 = 0x01,
    MTRNetworkCommissioningWiFiBand5G = 0x02,
    MTRNetworkCommissioningWiFiBand6G = 0x03,
    MTRNetworkCommissioningWiFiBand60G = 0x04,
    MTRNetworkCommissioningWiFiBand1G = 0x05,
};

/* MTRSetupPayload.h (o que o overlay usa) */
@interface MTRSetupPayload : NSObject <NSSecureCoding>
- (instancetype)initWithSetupPasscode:(NSNumber *)setupPasscode discriminator:(NSNumber *)discriminator;
+ (nullable MTRSetupPayload *)setupPayloadWithOnboardingPayload:(NSString *)onboardingPayload
                                                          error:(NSError *__autoreleasing *)error;
- (nullable NSString *)qrCodeString;
@property (nonatomic, copy) NSNumber *discriminator;
@property (nonatomic, copy) NSNumber *setupPasscode;
@end

NS_ASSUME_NONNULL_END
