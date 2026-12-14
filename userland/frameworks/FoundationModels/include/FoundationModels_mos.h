/* mOS — módulo clang do FoundationModels (o framework é só Swift; o build pede um módulo subjacente) */
#pragma once
#import <Foundation/Foundation.h>

/* NSDecimal do C com o layout público do NSDecimal.h do SDK (20 bytes): no macOS o Foundation.Decimal é este struct
 * (nome mangled So9NSDecimala), e o FoundationModels o usa como Generable, nas guias de geração e nos argumentos de
 * ferramenta. O Foundation Swift do mOS tem um Decimal Swift próprio; a mesma definição do include/StoreKit_mos.h,
 * para os dois módulos verem um tipo só. */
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
