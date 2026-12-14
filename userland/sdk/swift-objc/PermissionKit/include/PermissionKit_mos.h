/*
 * mOS — a parte C do PermissionKit que o overlay Swift (../*.swift) usa: o PNG da foto do contato
 * (CommunicationTopic.PersonInformation.avatarImage, Codable) pelo CFData e pelo ImageIO do libSystem. O CoreGraphics.h
 * do mOS não declara o ImageIO; os nomes aqui são próprios (PKMOS*), com o símbolo real no __asm__, para não colidir
 * com módulos que um dia os declarem. Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

#pragma clang arc_cf_code_audited begin

extern CFMutableDataRef _Nullable PKMOSDadosCriar(CFAllocatorRef _Nullable allocator, CFIndex capacity)
    __asm__("_CFDataCreateMutable") CF_RETURNS_RETAINED;
extern const UInt8 *_Nullable PKMOSDadosBytes(CFMutableDataRef data) __asm__("_CFDataGetBytePtr");
extern CFIndex PKMOSDadosTamanho(CFMutableDataRef data) __asm__("_CFDataGetLength");

extern id _Nullable PKMOSDestinoCriar(CFMutableDataRef data, NSString *type, size_t count, NSDictionary *_Nullable options)
    __asm__("_CGImageDestinationCreateWithData") __attribute__((ns_returns_retained));
extern void PKMOSDestinoAdicionar(id destination, CGImageRef image, NSDictionary *_Nullable properties)
    __asm__("_CGImageDestinationAddImage");
extern bool PKMOSDestinoFinalizar(id destination) __asm__("_CGImageDestinationFinalize");
extern id _Nullable PKMOSFonteCriar(NSData *data, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateWithData") __attribute__((ns_returns_retained));
extern CGImageRef _Nullable PKMOSFonteImagem(id source, size_t index, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateImageAtIndex") CF_RETURNS_RETAINED;

#pragma clang arc_cf_code_audited end

NS_ASSUME_NONNULL_END
