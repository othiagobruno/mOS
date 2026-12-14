/*
 * mOS — a parte ObjC que o ImagePlayground (../ImagePlaygroundOnda8*.swift) usa e que o AppKit.h do SwiftUI do mOS
 * não declara: os avisos de aparecer e sumir do NSViewController (o NSViewController do libSystem responde a eles).
 * Só o framework lê este cabeçalho.
 */
#pragma once
#import <AppKit/AppKit.h>

@interface NSViewController (MOSImagePlayground)
- (void)viewWillAppear;
- (void)viewDidDisappear;
@end
