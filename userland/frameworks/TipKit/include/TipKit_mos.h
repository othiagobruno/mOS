/* mOS — módulo clang subjacente do TipKit. O framework é Swift; aqui só o que o TipKitOnda13AppKit.swift (TipNSView e
 * TipNSPopover) precisa do AppKit e que o AppKit.h do SwiftUI do mOS não declara. Só o framework lê este cabeçalho. */
#pragma once
#import <AppKit/AppKit.h>

/* o tipo do delegate de TipNSPopover(_:delegate:actionHandler:) */
@protocol NSPopoverDelegate <NSObject>
@end

/* o TipNSPopover sobrescreve contentSize (o tamanho vai para a view da dica) */
@interface NSPopover (MOSTipKit)
@property NSSize contentSize;
@end

/* o TipNSView sobrescreve viewWillDraw (o NSView do libSystem não implementa: a sobrescrita não chama o super) */
@interface NSView (MOSTipKit)
- (void)viewWillDraw;
@end
