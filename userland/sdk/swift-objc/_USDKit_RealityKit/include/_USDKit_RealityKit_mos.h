/*
 * mOS — a parte C que o _USDKit_RealityKit (../*.swift) usa para levar as texturas do USD a RGBA8: o contexto de
 * bitmap e o espaço de cor do CoreGraphics do libSystem (userland/libsystem/coregraphics.c), que o CoreGraphics.h do
 * SDK dos overlays não declara. Nomes próprios com o rótulo do símbolo do libSystem, como no Vision_mos.h, para não
 * colidir com outra declaração. Só o overlay lê este cabeçalho.
 */
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

#pragma clang arc_cf_code_audited begin
extern CGColorSpaceRef USDRKMOSCGColorSpaceCreateDeviceRGB(void) __asm__("_CGColorSpaceCreateDeviceRGB") CF_RETURNS_RETAINED;
extern CGContextRef _Nullable USDRKMOSCGBitmapContextCreate(void *_Nullable data, size_t width, size_t height,
                                                            size_t bitsPerComponent, size_t bytesPerRow,
                                                            CGColorSpaceRef _Nullable space, uint32_t bitmapInfo)
    __asm__("_CGBitmapContextCreate") CF_RETURNS_RETAINED;
#pragma clang arc_cf_code_audited end
