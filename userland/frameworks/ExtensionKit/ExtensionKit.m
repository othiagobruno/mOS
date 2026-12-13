/* mOS — EXHostViewController (ExtensionKit, macOS 13): a view do hospedeiro que mostra a cena de uma extensão. O mOS não
 * tem o processo de cenas remotas da Apple: a view fica vazia (com placeholderView, se o app deu uma), o delegate não
 * recebe hostViewControllerDidActivate: e makeXPCConnectionWithError: falha com EXErrorDomain. A configuração (a
 * extensão e a cena pedidas) é guardada pelo overlay Swift (ExtensionKit.swift). */
#import <objc/runtime.h>
#import <objc/NSObject.h>

@class NSString, NSDictionary, NSError;
@interface NSError : NSObject
+ (instancetype)errorWithDomain:(NSString *)domain code:(long)code userInfo:(NSDictionary *)info;
@end
@interface NSViewController : NSObject
@end
@interface EXHostViewController : NSViewController
@property (weak) id delegate;
@property (strong) id placeholderView;
- (id)makeXPCConnectionWithError:(NSError **)error;
@end

static char ex_delegate, ex_placeholder;
@implementation EXHostViewController
- (id)delegate { return objc_getAssociatedObject(self, &ex_delegate); }
- (void)setDelegate:(id)d { objc_setAssociatedObject(self, &ex_delegate, d, OBJC_ASSOCIATION_ASSIGN); }
- (id)placeholderView { return objc_getAssociatedObject(self, &ex_placeholder); }
- (void)setPlaceholderView:(id)v { objc_setAssociatedObject(self, &ex_placeholder, v, OBJC_ASSOCIATION_RETAIN); }
/* EXError.Code.extensionNotFound (2): não há processo da extensão para conectar */
- (id)makeXPCConnectionWithError:(NSError **)error {
    if (error) *error = [NSError errorWithDomain:(NSString *)@"EXErrorDomain" code:2 userInfo:nil];
    return nil;
}
@end
