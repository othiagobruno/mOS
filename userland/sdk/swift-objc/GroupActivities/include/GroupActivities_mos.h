/*
 * mOS — a parte C do GroupActivities que o overlay Swift (../*.swift) usa: o PNG da imagem de prévia do
 * GroupActivityMetadata (Codable) pelo CFData e pelo ImageIO do libSystem (imageio_cf.inc). O CoreGraphics.h do mOS
 * não declara o ImageIO; os nomes aqui são próprios (GAMOS*), com o símbolo real no __asm__, para não colidir com
 * módulos que um dia os declarem. Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

/* as funções C abaixo seguem a regra Create/Get do CoreFoundation (o Swift gerencia os objetos devolvidos) */
#pragma clang arc_cf_code_audited begin

/* CFData mutável de saída do PNG */
extern CFMutableDataRef _Nullable GAMOSDadosCriar(CFAllocatorRef _Nullable allocator, CFIndex capacity)
    __asm__("_CFDataCreateMutable") CF_RETURNS_RETAINED;
extern const UInt8 *_Nullable GAMOSDadosBytes(CFMutableDataRef data) __asm__("_CFDataGetBytePtr");
extern CFIndex GAMOSDadosTamanho(CFMutableDataRef data) __asm__("_CFDataGetLength");

/* ImageIO: codificar um CGImage e ler de volta */
extern id _Nullable GAMOSDestinoCriar(CFMutableDataRef data, NSString *type, size_t count, NSDictionary *_Nullable options)
    __asm__("_CGImageDestinationCreateWithData") __attribute__((ns_returns_retained));
extern void GAMOSDestinoAdicionar(id destination, CGImageRef image, NSDictionary *_Nullable properties)
    __asm__("_CGImageDestinationAddImage");
extern bool GAMOSDestinoFinalizar(id destination) __asm__("_CGImageDestinationFinalize");
extern id _Nullable GAMOSFonteCriar(NSData *data, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateWithData") __attribute__((ns_returns_retained));
extern CGImageRef _Nullable GAMOSFonteImagem(id source, size_t index, NSDictionary *_Nullable options)
    __asm__("_CGImageSourceCreateImageAtIndex") CF_RETURNS_RETAINED;

#pragma clang arc_cf_code_audited end

NS_ASSUME_NONNULL_END
