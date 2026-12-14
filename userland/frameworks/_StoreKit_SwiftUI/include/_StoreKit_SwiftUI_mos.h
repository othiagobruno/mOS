/*
 * mOS — a parte ObjC que o _StoreKit_SwiftUI (../StoreKitSwiftUIOnda8*.swift) usa: o SKStoreReviewController do
 * StoreKit 1 (userland/frameworks/StoreKit/StoreKit.m), a quem o RequestReviewAction repassa o pedido de avaliação.
 * O cabeçalho do módulo StoreKit do mOS não o declara (o StoreKit 2 é só Swift). Só este framework lê o arquivo.
 */
#pragma once
#import <Foundation/Foundation.h>

__attribute__((weak_import)) @interface SKStoreReviewController : NSObject
+ (void)requestReview;
@end
