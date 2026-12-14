/* mOS — parte clang do módulo StoreKit para o overlay Swift (StoreKit.swift). O StoreKit 2 é todo Swift; as classes
 * do StoreKit 1 ficam em StoreKit.m e não são usadas pelo overlay, então aqui só entra o Foundation. */
#pragma once
#import <Foundation/Foundation.h>

/* NSDecimal do C com o layout público do NSDecimal.h do SDK (20 bytes): o StoreKit 2 da Apple expõe os preços como
 * Foundation.Decimal, que no macOS é este struct do C (nome mangled So9NSDecimala). O Foundation Swift do mOS tem um
 * Decimal Swift próprio; os membros de preço do StoreKit usam este tipo para o nome e o ABI baterem com o do macOS. */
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
