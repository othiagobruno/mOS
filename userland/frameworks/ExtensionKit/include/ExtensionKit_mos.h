/* mOS — a parte ObjC do ExtensionKit (EXHostViewController, ExtensionKit.m). Para o overlay Swift a classe aparece como
 * filha de NSObject, sem trazer o AppKit para este módulo: os nomes mangled da extensão Swift (__C.EXHostViewController)
 * não dependem da classe-mãe, e em execução a classe de ExtensionKit.m é filha do NSViewController do libSystem. */
#pragma once
#import <objc/NSObject.h>

@class EXHostViewController, NSXPCConnection, NSError;
@protocol EXHostViewControllerDelegate <NSObject>
@optional
- (BOOL)shouldAcceptXPCConnection:(NSXPCConnection *)connection;
- (void)hostViewControllerDidActivate:(EXHostViewController *)viewController;
- (void)hostViewControllerWillDeactivate:(EXHostViewController *)viewController error:(NSError *)error;
@end

@interface EXHostViewController : NSObject
@property (nullable, weak) id<EXHostViewControllerDelegate> delegate;
@property (nullable, strong) id placeholderView;
- (nullable NSXPCConnection *)makeXPCConnectionWithError:(NSError *_Nullable *_Nullable)error;
@end
