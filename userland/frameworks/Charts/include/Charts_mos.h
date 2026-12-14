/* mOS — módulo clang subjacente do Charts (o framework é só Swift; ver ../ChartsOnda7*.swift e ../ChartsOnda13*.swift).
 *
 * Os tipos do C que a API pública do Charts usa, com os nomes C, os swift_name e os layouts dos headers do MacOSX.sdk:
 * o Swift mangla tipos importados do C pelo nome C (So7SPAnglea, So12SPRotation3Da, So9NSDecimala), sem o módulo.
 * - SPAngle (Angle2D) e SPRotation3D (Rotation3D), do Spatial: o Chart3DPose e o symbolRotation do Chart3D. Iguais
 *   aos de userland/sdk/swift-objc/Spatial/include/Spatial_mos.h; o build do framework não passa aquela pasta com -I,
 *   e a conta (radianos, quatérnio) é feita no Charts.
 * - NSDecimal, do Foundation: o Decimal do macOS é este struct do C. O Foundation Swift do mOS tem um Decimal Swift
 *   próprio (que o Charts também torna Plottable); este é o do app compilado com o SDK.
 * O simd/simd.h pede -D__CLANG_TGMATH_H (arquivo ../swift-flags), como no RealityFoundation. */
#pragma once

#include <simd/simd.h>

#if !defined(NSDecimalMaxSize)
typedef struct {
    signed int _exponent : 8;
    unsigned int _length : 4;
    unsigned int _isNegative : 1;
    unsigned int _isCompact : 1;
    unsigned int _reserved : 18;
    unsigned short _mantissa[8];
} NSDecimal;
#endif

typedef struct {
    double radians;
} SPAngle
__attribute__((swift_name("Angle2D")));

typedef
union {
    struct {
        simd_double4 vector;
    };
    simd_quatd quaternion;
} SPRotation3D
__attribute__((__aligned__(16)))
__attribute__((swift_name("Rotation3D")));
