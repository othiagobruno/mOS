/* mOS — o IdentityDocumentServicesUI da Apple não tem parte ObjC: este cabeçalho só existe para o módulo clang que o
 * build-frameworks-objc.sh pede (-import-underlying-module). O NSWindow do IdentityDocumentPresentationAnchor vem do
 * módulo AppKit (userland/frameworks/AppKit/include). */
#pragma once
#import <objc/NSObject.h>
