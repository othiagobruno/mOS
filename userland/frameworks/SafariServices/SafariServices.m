/* mOS — SafariServices.framework: a API das extensões do Safari (SFSafariApplication, SFSafariExtensionHandler,
 * SFSafariExtensionManager, SFSafariExtensionState, SFSafariExtensionViewController, SFSafariWindow/Tab/Page...),
 * o SFSafariViewController do Catalyst e a SSReadingList. No mOS não há Safari; o navegador do sistema é o Horizonte.
 * Então: abrir uma janela com URL abre no navegador padrão (NSWorkspace), e o que depende do Safari (mensagem para a
 * extensão, preferências, janela ativa, lista de leitura) responde como um Mac sem o Safari: erro do SFErrorDomain ou
 * nil/desativado. O SFSafariViewController abre o URL no navegador padrão e se dá por terminado. */
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

@interface NSURL : NSObject
+ (instancetype)URLWithString:(NSString *)s;
- (NSString *)scheme;
@end
@interface NSObject (MOSSafariUIKit)
- (void)viewDidAppear:(BOOL)animated;
@end
@interface NSWorkspace : NSObject
+ (NSWorkspace *)sharedWorkspace;
- (BOOL)openURL:(NSURL *)u;
@end
Class objc_getClass(const char *name);
Class class_setSuperclass(Class cls, Class sup);

NSString *const SFErrorDomain = @"SFErrorDomain";
NSString *const SFExtensionMessageKey = @"message";
enum { SFErrorNoExtensionFound = 1, SFErrorNoAttachmentFound = 2, SFErrorLoadingInterrupted = 3 };

static NSError *no_safari(NSInteger code) {
    return [NSError errorWithDomain:SFErrorDomain code:code
                           userInfo:[NSDictionary dictionaryWithObject:@"O Safari não está instalado neste sistema (mOS)" forKey:@"NSLocalizedDescription"]];
}

@interface SFSafariExtensionState : NSObject { BOOL _enabled; }
@property (readonly, getter=isEnabled) BOOL enabled;
@end
@implementation SFSafariExtensionState
- (BOOL)isEnabled { return _enabled; }
@end

@interface SFSafariApplication : NSObject
@end
@implementation SFSafariApplication
+ (void)getActiveWindowWithCompletionHandler:(void (^)(id window))h { if (h) h(nil); }
+ (void)getAllWindowsWithCompletionHandler:(void (^)(NSArray *windows))h { if (h) h([NSArray array]); }
+ (void)openWindowWithURL:(NSURL *)url completionHandler:(void (^)(id window))h {
    if (url) [[NSWorkspace sharedWorkspace] openURL:url];   /* no navegador padrão do mOS */
    if (h) h(nil);
}
+ (void)setToolbarItemsNeedUpdate {}
+ (void)showPreferencesForExtensionWithIdentifier:(NSString *)ident completionHandler:(void (^)(NSError *error))h { if (h) h(no_safari(SFErrorNoExtensionFound)); }
+ (void)dispatchMessageWithName:(NSString *)name toExtensionWithIdentifier:(NSString *)ident userInfo:(NSDictionary *)info
              completionHandler:(void (^)(NSError *error))h { if (h) h(no_safari(SFErrorNoExtensionFound)); }
+ (void)getHostApplicationWithCompletionHandler:(void (^)(id app))h { if (h) h(nil); }
@end

@interface SFSafariExtensionManager : NSObject
@end
@implementation SFSafariExtensionManager
+ (void)getStateOfSafariExtensionWithIdentifier:(NSString *)ident completionHandler:(void (^)(SFSafariExtensionState *state, NSError *error))h {
    if (h) h(nil, no_safari(SFErrorNoExtensionFound));
}
@end

/* a extensão é carregada pelo Safari, que não existe aqui: a classe só precisa existir para a subclasse do app ligar */
@interface SFSafariExtensionHandler : NSObject
@end
@implementation SFSafariExtensionHandler
- (void)messageReceivedWithName:(NSString *)name fromPage:(id)page userInfo:(NSDictionary *)info {}
- (void)messageReceivedFromContainingAppWithName:(NSString *)name userInfo:(NSDictionary *)info {}
- (void)toolbarItemClickedInWindow:(id)window {}
- (void)validateToolbarItemInWindow:(id)window validationHandler:(void (^)(BOOL enabled, NSString *badge))h { if (h) h(YES, @""); }
- (id)popoverViewController { return nil; }
- (void)popoverWillShowInWindow:(id)window {}
- (void)popoverDidCloseInWindow:(id)window {}
- (void)contextMenuItemSelectedWithCommand:(NSString *)cmd inPage:(id)page userInfo:(NSDictionary *)info {}
- (void)validateContextMenuItemWithCommand:(NSString *)cmd inPage:(id)page userInfo:(NSDictionary *)info
                         validationHandler:(void (^)(BOOL hidden, NSString *text))h { if (h) h(NO, nil); }
- (void)page:(id)page willNavigateToURL:(NSURL *)url {}
- (void)additionalRequestHeadersForURL:(NSURL *)url completionHandler:(void (^)(NSDictionary *))h { if (h) h(nil); }
@end

/* ---- SFSafariExtensionViewController: o popover da extensão (NSViewController); o Safari o mostraria */
@interface SFSafariExtensionViewController : NSViewController
- (void)dismissPopover;
@end
@implementation SFSafariExtensionViewController
- (void)dismissPopover {}
@end

/* ---- SFSafariExtension: a base de URI dos recursos da extensão (safari-web-extension://...) só existe dentro do Safari */
@interface SFSafariExtension : NSObject
@end
@implementation SFSafariExtension
+ (void)getBaseURIWithCompletionHandler:(void (^)(NSURL *baseURI))h { if (h) h(nil); }
@end

/* ---- SFSafariWindow, SFSafariTab, SFSafariPage, SFSafariPageProperties, SFSafariToolbarItem: o Safari as cria e
 * entrega à extensão; sem Safari nenhuma instância chega ao app, mas as classes respondem como uma janela vazia */
@interface SFSafariPageProperties : NSObject
@property (readonly) NSURL *url;
@property (readonly) NSString *title;
@property (readonly, getter=isActive) BOOL active;
@property (readonly) BOOL usesPrivateBrowsing;
@end
@implementation SFSafariPageProperties
@synthesize url = _url, title = _title, active = _active, usesPrivateBrowsing = _usesPrivateBrowsing;
@end

@interface SFSafariPage : NSObject
@end
@implementation SFSafariPage
- (void)dispatchMessageToScriptWithName:(NSString *)name userInfo:(NSDictionary *)info {}
- (void)reload {}
- (void)getPagePropertiesWithCompletionHandler:(void (^)(SFSafariPageProperties *))h { if (h) h(nil); }
- (void)getContainingTabWithCompletionHandler:(void (^)(id tab))h { if (h) h(nil); }
- (void)getScreenshotOfVisibleAreaWithCompletionHandler:(void (^)(NSImage *))h { if (h) h(nil); }
@end

@interface SFSafariTab : NSObject
@end
@implementation SFSafariTab
- (void)getActivePageWithCompletionHandler:(void (^)(SFSafariPage *))h { if (h) h(nil); }
- (void)getPagesWithCompletionHandler:(void (^)(NSArray *))h { if (h) h([NSArray array]); }
- (void)getContainingWindowWithCompletionHandler:(void (^)(id window))h { if (h) h(nil); }
- (void)activateWithCompletionHandler:(void (^)(void))h { if (h) h(); }
- (void)navigateToURL:(NSURL *)url { if (url) [[NSWorkspace sharedWorkspace] openURL:url]; }
- (void)close {}
@end

@interface SFSafariToolbarItem : NSObject
@end
@implementation SFSafariToolbarItem
- (void)setEnabled:(BOOL)e {}
- (void)setEnabled:(BOOL)e withBadgeText:(NSString *)b {}
- (void)setBadgeText:(NSString *)b {}
- (void)setImage:(NSImage *)i {}
- (void)setLabel:(NSString *)l {}
- (void)showPopover {}
@end

@interface SFSafariWindow : NSObject
@end
@implementation SFSafariWindow
- (void)getActiveTabWithCompletionHandler:(void (^)(SFSafariTab *))h { if (h) h(nil); }
- (void)getAllTabsWithCompletionHandler:(void (^)(NSArray *))h { if (h) h([NSArray array]); }
/* a aba nova é a do navegador padrão: o URL abre lá e não há SFSafariTab para devolver */
- (void)openTabWithURL:(NSURL *)url makeActiveIfPossible:(BOOL)active completionHandler:(void (^)(SFSafariTab *))h {
    if (url) [[NSWorkspace sharedWorkspace] openURL:url];
    if (h) h(nil);
}
- (void)getToolbarItemWithCompletionHandler:(void (^)(SFSafariToolbarItem *))h { if (h) h(nil); }
- (void)close {}
@end

/* ---- SSReadingList: a lista de leitura é do Safari. Sem ele, +defaultReadingList é nil (o caso "não disponível" da
 * API); +supportsURL: segue a regra da Apple (só http e https) */
NSString *const SSReadingListErrorDomain = @"SSReadingListErrorDomain";
enum { SSReadingListErrorURLSchemeNotAllowed = 1 };
@interface SSReadingList : NSObject
@end
@implementation SSReadingList
+ (SSReadingList *)defaultReadingList { return nil; }
+ (BOOL)supportsURL:(NSURL *)url {
    NSString *s = [[url scheme] lowercaseString];
    return [s isEqualToString:@"http"] || [s isEqualToString:@"https"];
}
- (BOOL)addReadingListItemWithURL:(NSURL *)url title:(NSString *)title previewText:(NSString *)text error:(NSError **)err {
    if (err) {
        *err = [SSReadingList supportsURL:url] ? no_safari(SFErrorNoExtensionFound)
             : [NSError errorWithDomain:SSReadingListErrorDomain code:SSReadingListErrorURLSchemeNotAllowed userInfo:nil];
    }
    return NO;
}
@end

/* ---- SFSafariViewController (Catalyst): um UIViewController. A classe nasce filha de NSObject (o SafariServices
 * não pode exigir o UIKit, que um app AppKit não carrega) e passa a filha do UIViewController no primeiro +alloc,
 * quando o UIKit do Catalyst já está no processo (como o QLPreviewController do libSystem). Por isso não tem ivars:
 * o estado fica em objetos associados e a instância cresce até o tamanho do UIViewController. Sem Safari para
 * embutir: ao aparecer, abre o URL no navegador padrão e avisa o delegate (safariViewController:didCompleteInitialLoad:
 * e safariViewControllerDidFinish:), como quem fechou. */
@interface SFSafariViewControllerConfiguration : NSObject <NSCopying>
@property BOOL entersReaderIfAvailable, barCollapsingEnabled;
@end
@implementation SFSafariViewControllerConfiguration
- (instancetype)init { if ((self = [super init])) _barCollapsingEnabled = YES; return self; }
- (id)copyWithZone:(void *)z {
    SFSafariViewControllerConfiguration *c = [[[self class] alloc] init];
    c.entersReaderIfAvailable = _entersReaderIfAvailable;
    c.barCollapsingEnabled = _barCollapsingEnabled;
    return c;
}
@end

void objc_setAssociatedObject(id o, const void *k, id v, long policy);
id objc_getAssociatedObject(id o, const void *k);
unsigned long class_getInstanceSize(Class c);
BOOL class_addIvar(Class c, const char *name, unsigned long size, unsigned char align, const char *types);
static char k_sv_url, k_sv_cfg, k_sv_del, k_sv_opened, k_sv_style, k_sv_bar, k_sv_ctl;
#define SV_SET(k, v, pol) objc_setAssociatedObject(self, &(k), (v), (pol))   /* 1 = retain, 3 = copy, 0 = assign */
#define SV_GET(k) objc_getAssociatedObject(self, &(k))

@interface SFSafariViewController : NSObject
@end
@implementation SFSafariViewController
+ (void)_mosAdoptUIKit {
    Class ui = objc_getClass("UIViewController");
    if (!ui || [SFSafariViewController superclass] == ui) return;
    class_setSuperclass([SFSafariViewController class], ui);
    unsigned long need = class_getInstanceSize(ui), have = class_getInstanceSize([SFSafariViewController class]);
    if (need > have) class_addIvar([SFSafariViewController class], "_mosUIKitPad", need - have, 3, "?");
}
+ (id)allocWithZone:(void *)z { [self _mosAdoptUIKit]; return [super allocWithZone:z]; }
+ (id)alloc { [self _mosAdoptUIKit]; return [super alloc]; }
- (instancetype)initWithURL:(NSURL *)url configuration:(SFSafariViewControllerConfiguration *)cfg {
    if ((self = [super init])) {
        SV_SET(k_sv_url, url, 1);
        SV_SET(k_sv_cfg, cfg ? [[cfg copy] autorelease] : [[[SFSafariViewControllerConfiguration alloc] init] autorelease], 1);
    }
    return self;
}
- (instancetype)initWithURL:(NSURL *)url entersReaderIfAvailable:(BOOL)r {
    SFSafariViewControllerConfiguration *c = [[[SFSafariViewControllerConfiguration alloc] init] autorelease];
    c.entersReaderIfAvailable = r;
    return [self initWithURL:url configuration:c];
}
- (instancetype)initWithURL:(NSURL *)url { return [self initWithURL:url configuration:nil]; }
- (SFSafariViewControllerConfiguration *)configuration { return [[SV_GET(k_sv_cfg) copy] autorelease]; }
- (id)delegate { return SV_GET(k_sv_del); }
- (void)setDelegate:(id)d { SV_SET(k_sv_del, d, 0); }
- (NSInteger)dismissButtonStyle { return [SV_GET(k_sv_style) integerValue]; }
- (void)setDismissButtonStyle:(NSInteger)s { SV_SET(k_sv_style, [NSNumber numberWithInteger:s], 1); }
- (id)preferredBarTintColor { return SV_GET(k_sv_bar); }
- (void)setPreferredBarTintColor:(id)c { SV_SET(k_sv_bar, c, 1); }
- (id)preferredControlTintColor { return SV_GET(k_sv_ctl); }
- (void)setPreferredControlTintColor:(id)c { SV_SET(k_sv_ctl, c, 1); }
- (void)_mosOpen {
    if (SV_GET(k_sv_opened)) return;
    SV_SET(k_sv_opened, [NSNumber numberWithBool:YES], 1);
    NSURL *u = SV_GET(k_sv_url);
    BOOL ok = u && [[NSWorkspace sharedWorkspace] openURL:u];
    id d = [self delegate];
    if ([d respondsToSelector:@selector(safariViewController:didCompleteInitialLoad:)]) [d safariViewController:self didCompleteInitialLoad:ok];
    if ([d respondsToSelector:@selector(safariViewControllerDidFinish:)]) [d safariViewControllerDidFinish:self];
}
- (void)viewDidAppear:(BOOL)animated {
    /* a superclasse é lida em tempo de execução: o UIViewController, se o alloc a trocou */
    if ([[SFSafariViewController superclass] instancesRespondToSelector:@selector(viewDidAppear:)]) [super viewDidAppear:animated];
    [self _mosOpen];
}
+ (void)prewarmConnectionsToURLs:(NSArray *)urls { (void)urls; }
@end
