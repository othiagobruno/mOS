/*
 * mOS — a parte ObjC que o overlay Swift do CreateML usa: o NSProgressUserInfoKey do Foundation (NSProgress.h do SDK),
 * com o mesmo nome C, para o nome mangled das chaves do MLProgress sair igual ($s8CreateML10MLProgressV7phaseKeySo24
 * NSProgressUserInfoKeyavgZ). Só o overlay lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>

typedef NSString *NSProgressUserInfoKey NS_TYPED_EXTENSIBLE_ENUM NS_SWIFT_NAME(ProgressUserInfoKey);
