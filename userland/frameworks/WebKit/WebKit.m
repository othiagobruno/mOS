/*
 * mOS — WebKit.framework (Mach-O, em /System/Library/Frameworks): WKWebView e companhia sobre o motor web do sistema,
 * o mesmo do Horizonte (kernel/web: HTML, CSS, layout e o JavaScript "Brisa"), pela syscall SYS_WEB
 * (kernel/web/webview.c). O kernel carrega a página, roda os scripts e pinta num buffer BGRA; aqui ficam a API da
 * Apple, os delegates (WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler), o KVO, a entrada de mouse e
 * teclado e o desenho na NSView.
 *
 * Como o WebKit da Apple:
 *  - evaluateJavaScript: devolve o valor convertido (NSString, NSNumber, NSNull, NSDictionary, NSArray, NSDate) ou
 *    um NSError do WKErrorDomain (exceção, tipo sem conversão), sempre de forma assíncrona;
 *  - window.webkit.messageHandlers.<nome>.postMessage(x) chega a userContentController:didReceiveScriptMessage:
 *    (e, com WKScriptMessageHandlerWithReply, a promessa do JavaScript resolve com a resposta do app);
 *  - toda navegação passa por webView:decidePolicyForNavigationAction:decisionHandler:;
 *  - WKURLSchemeHandler serve a navegação principal de esquemas próprios (app://...);
 *  - alert/confirm/prompt param o script no kernel até o completionHandler do WKUIDelegate (ou o WebUIDelegate
 *    síncrono do WebKit1); sem delegate, alert segue, confirm é false e prompt é null, como no WebKit. Com o diálogo
 *    aberto, cargas, navegação e evaluateJavaScript da vista esperam e rodam quando ele fecha. window.close() chega
 *    ao webViewDidClose:.
 * Limites: um mundo de conteúdo só (WKContentWorld é aceito e ignorado), sem mídia, sem impressão, e os
 * recursos de esquemas próprios só valem para o documento principal. Iframes carregam no motor (kernel/web/frame.c).
 * createPDFWithConfiguration: é raster: a página (inteira, ou o rect pedido) é pintada pelo motor numa imagem e vira um
 * PDF de uma página pelo CGPDFContext; o texto não fica selecionável. createWebArchiveData guarda o HTML serializado do
 * documento (doctype + outerHTML) como recurso principal, sem sub-recursos.
 * WebArchive/WebResource (WebKit1) guardam o plist da Apple (WebMainResource / WebSubresources /
 * WebSubframeArchives). `data` grava XML; `initWithData:` lê XML e bplist. Não há desafio de autenticação nem painel
 * de arquivo: o motor não emite esses eventos. WKDownload baixa pelo NSURLSession (startDownloadUsingRequest: e a
 * política WKNavigationActionPolicyDownload); o download que o motor descobre sozinho (resposta não exibível) não vira
 * WKDownload. Os elementos do DOM (WebKit1) ganham a classe ObjC pela etiqueta (div, pre, table, thead/tbody/tfoot, tr,
 * td/th); o resto fica DOMHTMLElement. WKView e a API C do inspetor existem para ligar; o mOS não tem Web Inspector.
 *   tools/build-frameworks-objc.ps1 -Only WebKit
 */
#import <AppKit/AppKit.h>
typedef unsigned long long u64;   /* o syscall.h usa u64 em mos_desk_banner_t; o userland sem mos.h não o define */
#include "../../../kernel/include/syscall.h"

/* WebUIDelegate do WebKit1 (síncrono): a WebView legada é subclasse do WKWebView aqui */
@protocol WKMOSLegacyUIDelegate
- (void)webView:(id)w runJavaScriptAlertPanelWithMessage:(NSString *)m initiatedByFrame:(id)f;
- (BOOL)webView:(id)w runJavaScriptConfirmPanelWithMessage:(NSString *)m initiatedByFrame:(id)f;
- (NSString *)webView:(id)w runJavaScriptTextInputPanelWithPrompt:(NSString *)p defaultText:(NSString *)d initiatedByFrame:(id)f;
@end


/* ---------------------------------------------------------------- o que o SDK mínimo do mOS não declara */
typedef struct _NSZone NSZone;
@interface NSURL : NSObject <NSCopying>
+ (instancetype)URLWithString:(NSString *)s;
+ (instancetype)URLWithString:(NSString *)s relativeToURL:(NSURL *)base;
+ (instancetype)fileURLWithPath:(NSString *)p;
- (NSString *)absoluteString;
- (NSString *)scheme;
- (NSString *)host;
- (NSNumber *)port;
- (NSString *)path;
- (BOOL)isFileURL;
@end
@interface NSURLRequest : NSObject <NSCopying>
+ (instancetype)requestWithURL:(NSURL *)u;
- (instancetype)initWithURL:(NSURL *)u;
- (NSURL *)URL;
- (NSString *)HTTPMethod;
- (NSData *)HTTPBody;
- (NSDictionary *)allHTTPHeaderFields;
- (NSString *)valueForHTTPHeaderField:(NSString *)f;
@end
@interface NSMutableURLRequest : NSURLRequest
- (void)setHTTPMethod:(NSString *)m;
- (void)setHTTPBody:(NSData *)b;
- (void)setValue:(NSString *)v forHTTPHeaderField:(NSString *)f;
@end
@interface NSURLResponse : NSObject
- (instancetype)initWithURL:(NSURL *)u MIMEType:(NSString *)m expectedContentLength:(NSInteger)n textEncodingName:(NSString *)e;
- (NSString *)MIMEType;
- (NSString *)textEncodingName;
- (NSURL *)URL;
@end
@interface NSHTTPURLResponse : NSURLResponse
- (instancetype)initWithURL:(NSURL *)u statusCode:(NSInteger)s HTTPVersion:(NSString *)v headerFields:(NSDictionary *)h;
- (NSInteger)statusCode;
@end
@interface NSJSONSerialization : NSObject
+ (id)JSONObjectWithData:(NSData *)d options:(NSUInteger)o error:(NSError **)e;
+ (NSData *)dataWithJSONObject:(id)o options:(NSUInteger)opt error:(NSError **)e;
+ (BOOL)isValidJSONObject:(id)o;
@end
@interface NSNull : NSObject
+ (NSNull *)null;
@end
@interface NSSet : NSObject
+ (instancetype)setWithArray:(NSArray *)a;
+ (instancetype)set;
- (BOOL)containsObject:(id)o;
- (NSArray *)allObjects;
@end
@interface NSHTTPCookie : NSObject
- (NSString *)name;
- (NSString *)value;
- (NSString *)domain;
@end
@interface NSHTTPCookieStorage : NSObject
+ (NSHTTPCookieStorage *)sharedHTTPCookieStorage;
- (NSArray *)cookies;
- (void)setCookie:(NSHTTPCookie *)c;
- (void)deleteCookie:(NSHTTPCookie *)c;
@end
@interface NSTrackingArea : NSObject
- (instancetype)initWithRect:(NSRect)r options:(NSUInteger)o owner:(id)owner userInfo:(NSDictionary *)i;
@end
@interface NSCursor : NSObject
+ (NSCursor *)arrowCursor;
+ (NSCursor *)IBeamCursor;
+ (NSCursor *)pointingHandCursor;
- (void)set;
@end
@interface NSView (MOSWebKit)
- (void)addTrackingArea:(NSTrackingArea *)a;
- (void)removeTrackingArea:(NSTrackingArea *)a;
- (NSRect)bounds;
@end
@interface NSObject (MOSWebKitKVO)
- (void)willChangeValueForKey:(NSString *)k;
- (void)didChangeValueForKey:(NSString *)k;
- (BOOL)respondsToSelector:(SEL)s;
@end
@interface NSString (MOSWebKit)
- (NSString *)lowercaseString;
- (BOOL)hasPrefix:(NSString *)p;
- (NSString *)stringByReplacingOccurrencesOfString:(NSString *)a withString:(NSString *)b;
@end
@interface NSEvent (MOSWebKit)
- (NSInteger)clickCount;
- (CGFloat)deltaY;
- (BOOL)hasPreciseScrollingDeltas;
@end
@interface NSImage (MOSWebKit)
- (instancetype)initWithCGImage:(void *)cg size:(NSSize)s;
@end
@interface NSMutableData : NSData
- (void)appendData:(NSData *)d;
@end
@interface NSException : NSObject
+ (void)raise:(NSString *)n format:(NSString *)f, ...;
@end
@interface NSPropertyListSerialization (MOSWebArchive)
+ (NSData *)dataWithPropertyList:(id)plist format:(NSUInteger)format options:(NSUInteger)opt error:(NSError **)error;
@end

void *_Block_copy(const void *b);
void *dispatch_get_main_queue(void);   /* libSystem: a fila principal como função */
void dispatch_async(void *q, void (^b)(void));
void _Block_release(const void *b);
/* libSystem (appkit.c): a conversão da view em drawRect: e a composição de uma imagem ARGB em pixels da janela */
void cx_gfx_view_xform(double *ox, double *oy, double *sy);
void cx_gfx_image_px(int x, int y, int w, int h, const unsigned int *px);
void *CGDataProviderCreateWithData(void *info, const void *data, size_t size, void (*release)(void *, const void *, size_t));
void CGDataProviderRelease(void *p);
void *CGImageCreate(size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr, const void *space, uint32_t info, void *prov,
                    const CGFloat *decode, bool interp, int intent);
void *CGColorSpaceCreateDeviceRGB(void);
void CGColorSpaceRelease(void *s);
void CGImageRelease(void *i);
/* CGPDFContext do libSystem (coregraphics_pdf.inc), para o createPDF */
void *CFDataCreateMutable(void *alloc, long cap);
void *CGDataConsumerCreateWithCFData(void *data);
void CGDataConsumerRelease(void *c);
void *CGPDFContextCreate(void *consumer, const NSRect *mediaBox, void *aux);
void CGPDFContextBeginPage(void *c, void *info);
void CGPDFContextEndPage(void *c);
void CGPDFContextClose(void *c);
void CGContextRelease(void *c);
void CGContextDrawImage(void *c, NSRect r, void *img);
void CGContextSetRGBFillColor(void *c, CGFloat r, CGFloat g, CGFloat b, CGFloat a);
void CGContextFillRect(void *c, NSRect r);
static NSData *wk_archive_data(NSString *html, NSURL *url);   /* WebArchive, mais abaixo */

#if defined(__aarch64__)
/* slice arm64 (tradutor arm64, docs/tradutor-arm64.md): svc #0x4d4f, número em x8, argumentos x0..x3 */
static long wk_sys(long op, long id, long a, long b) {
    register long x8 __asm__("x8") = SYS_WEB;
    register long x0 __asm__("x0") = op;
    register long x1 __asm__("x1") = id;
    register long x2 __asm__("x2") = a;
    register long x3 __asm__("x3") = b;
    __asm__ volatile("svc #0x4d4f" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3) : "memory");
    return x0;
}
#else
static long wk_sys(long op, long id, long a, long b) {
    long r;
    register long r10 __asm__("r10") = b;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"((long)SYS_WEB), "D"(op), "S"(id), "d"(a), "r"(r10) : "rcx", "r11", "memory");
    return r;
}
#endif

/* ---------------------------------------------------------------- constantes públicas */
NSString *const WKErrorDomain = @"WKErrorDomain";
NSString *const WKJavaScriptExceptionMessageErrorKey = @"WKJavaScriptExceptionMessage";
NSString *const WKJavaScriptExceptionLineNumberErrorKey = @"WKJavaScriptExceptionLineNumber";
NSString *const WKJavaScriptExceptionColumnNumberErrorKey = @"WKJavaScriptExceptionColumnNumber";
NSString *const WKJavaScriptExceptionSourceURLErrorKey = @"WKJavaScriptExceptionSourceURL";
NSString *const WKWebsiteDataTypeCookies = @"WKWebsiteDataTypeCookies";
NSString *const WKWebsiteDataTypeDiskCache = @"WKWebsiteDataTypeDiskCache";
NSString *const WKWebsiteDataTypeMemoryCache = @"WKWebsiteDataTypeMemoryCache";
NSString *const WKWebsiteDataTypeOfflineWebApplicationCache = @"WKWebsiteDataTypeOfflineWebApplicationCache";
NSString *const WKWebsiteDataTypeSessionStorage = @"WKWebsiteDataTypeSessionStorage";
NSString *const WKWebsiteDataTypeLocalStorage = @"WKWebsiteDataTypeLocalStorage";
NSString *const WKWebsiteDataTypeWebSQLDatabases = @"WKWebsiteDataTypeWebSQLDatabases";
NSString *const WKWebsiteDataTypeIndexedDBDatabases = @"WKWebsiteDataTypeIndexedDBDatabases";
NSString *const WKWebsiteDataTypeServiceWorkerRegistrations = @"WKWebsiteDataTypeServiceWorkerRegistrations";
NSString *const WKWebsiteDataTypeFetchCache = @"WKWebsiteDataTypeFetchCache";
NSString *const WKWebsiteDataTypeFileSystem = @"WKWebsiteDataTypeFileSystem";
NSString *const WKWebsiteDataTypeSearchFieldRecentSearches = @"WKWebsiteDataTypeSearchFieldRecentSearches";
NSString *const WKWebsiteDataTypeMediaKeys = @"WKWebsiteDataTypeMediaKeys";
NSString *const WKWebsiteDataTypeHashSalt = @"WKWebsiteDataTypeHashSalt";
NSString *const WKWebsiteDataTypeScreenTime = @"WKWebsiteDataTypeScreenTime";
NSString *const NSURLErrorDomainWK = @"NSURLErrorDomain";

typedef NS_ENUM(NSInteger, WKNavigationType) {
    WKNavigationTypeLinkActivated, WKNavigationTypeFormSubmitted, WKNavigationTypeBackForward, WKNavigationTypeReload,
    WKNavigationTypeFormResubmitted, WKNavigationTypeOther = -1
};
typedef NS_ENUM(NSInteger, WKNavigationActionPolicy) { WKNavigationActionPolicyCancel, WKNavigationActionPolicyAllow, WKNavigationActionPolicyDownload };
typedef NS_ENUM(NSInteger, WKNavigationResponsePolicy) { WKNavigationResponsePolicyCancel, WKNavigationResponsePolicyAllow, WKNavigationResponsePolicyDownload };
typedef NS_ENUM(NSInteger, WKUserScriptInjectionTime) { WKUserScriptInjectionTimeAtDocumentStart, WKUserScriptInjectionTimeAtDocumentEnd };
typedef NS_ENUM(NSInteger, WKErrorCode) {
    WKErrorUnknown = 1, WKErrorWebContentProcessTerminated, WKErrorWebViewInvalidated, WKErrorJavaScriptExceptionOccurred,
    WKErrorJavaScriptResultTypeIsUnsupported, WKErrorContentRuleListStoreCompileFailed, WKErrorContentRuleListStoreLookUpFailed,
    WKErrorContentRuleListStoreRemoveFailed, WKErrorContentRuleListStoreVersionMismatch, WKErrorAttributedStringContentFailedToLoad,
    WKErrorAttributedStringContentLoadTimedOut, WKErrorJavaScriptInvalidFrameTarget, WKErrorNavigationAppBoundDomain,
    WKErrorJavaScriptAppBoundDomain
};

static NSString *wk_str(const char *s, size_t n) {
    return [[[NSString alloc] initWithBytes:s length:n encoding:NSUTF8StringEncoding] autorelease];
}
static NSString *wk_cstr(const char *s) { return s ? [NSString stringWithUTF8String:s] : @""; }
static NSError *wk_error(NSString *domain, NSInteger code, NSString *msg, NSDictionary *extra) {
    NSMutableDictionary *ui = [NSMutableDictionary dictionary];
    if (msg) [ui setObject:msg forKey:@"NSLocalizedDescription"];
    if (extra) [ui addEntriesFromDictionary:extra];
    return [NSError errorWithDomain:domain code:code userInfo:ui];
}

/* valor do motor (tipo MOS_WEB_T_* + texto) -> objeto Foundation */
static id wk_value(int type, const char *s, size_t n, BOOL *unsupported) {
    if (unsupported) *unsupported = NO;
    switch (type) {
    case MOS_WEB_T_UNDEFINED: return nil;
    case MOS_WEB_T_NULL: return [NSNull null];
    case MOS_WEB_T_BOOL: return [NSNumber numberWithBool:n >= 4 && !memcmp(s, "true", 4)];
    case MOS_WEB_T_NUMBER: {
        char b[64];
        size_t k = n < 63 ? n : 63;
        memcpy(b, s, k);
        b[k] = 0;
        return [NSNumber numberWithDouble:strtod(b, NULL)];
    }
    case MOS_WEB_T_DATE: {
        char b[64];
        size_t k = n < 63 ? n : 63;
        memcpy(b, s, k);
        b[k] = 0;
        return [NSDate dateWithTimeIntervalSince1970:strtod(b, NULL) / 1000.0];
    }
    case MOS_WEB_T_STRING: return wk_str(s, n);
    case MOS_WEB_T_JSON: {
        NSData *d = [NSData dataWithBytes:s length:n];
        id o = [NSJSONSerialization JSONObjectWithData:d options:4 /* fragmentos */ error:NULL];
        if (!o && unsupported) *unsupported = YES;
        return o;
    }
    default:
        if (unsupported) *unsupported = YES;
        return nil;
    }
}

/* objeto Foundation -> literal JavaScript (argumentos de callAsyncJavaScript, respostas de messageHandlers) */
static NSString *wk_js_literal(id v) {
    if (!v || v == (id)[NSNull null]) return v ? @"null" : @"undefined";
    if ([v isKindOfClass:[NSString class]] || [v isKindOfClass:[NSArray class]] || [v isKindOfClass:[NSDictionary class]] ||
        [v isKindOfClass:[NSNumber class]]) {
        NSData *d = [NSJSONSerialization dataWithJSONObject:[NSArray arrayWithObject:v] options:0 error:NULL];
        if (d) {
            NSString *s = wk_str([d bytes], [d length]);
            if ([s length] >= 2) return [s substringWithRange:NSMakeRange(1, [s length] - 2)];
        }
        if ([v isKindOfClass:[NSNumber class]]) return [v stringValue];
    }
    if ([v isKindOfClass:[NSDate class]]) return [NSString stringWithFormat:@"new Date(%.0f)", [v timeIntervalSince1970] * 1000.0];
    return @"undefined";
}

@interface NSString (MOSWebKitMore)
- (instancetype)initWithBytes:(const void *)b length:(NSUInteger)n encoding:(NSUInteger)e;
- (NSData *)dataUsingEncoding:(NSUInteger)e;
- (NSString *)uppercaseString;
- (NSString *)substringWithRange:(NSRange)r;
@end
@interface NSMutableDictionary (MOSWebKit)
- (void)addEntriesFromDictionary:(NSDictionary *)d;
@end
@interface NSError (MOSWebKit)
+ (instancetype)errorWithDomain:(NSString *)d code:(NSInteger)c userInfo:(NSDictionary *)u;
@end
@interface NSView (MOSWebKitTracking)
- (void)updateTrackingAreas;
@end

/* ================================================================ objetos de configuração */
@class WKWebView, WKUserContentController, WKWebsiteDataStore, WKProcessPool, WKContentWorld, WKFrameInfo, WKWebViewConfiguration;

@interface WKWebView : NSView
@property (readonly, copy) WKWebViewConfiguration *configuration;
@property (assign) id navigationDelegate;
@property (assign) id UIDelegate;
@property BOOL allowsBackForwardNavigationGestures;
@property BOOL allowsMagnification;
@property BOOL allowsLinkPreview;
@property (copy) NSString *customUserAgent;
@property (getter=isInspectable) BOOL inspectable;
@property (retain) NSColor *underPageBackgroundColor;
@property (copy) NSString *mediaType;
@property (copy) NSString *interactionState;
- (instancetype)initWithFrame:(NSRect)frame configuration:(WKWebViewConfiguration *)configuration;
- (void)_mosDecide:(BOOL)allow seq:(int)seq url:(NSString *)url;
@end

@interface WKPreferences : NSObject <NSCopying>
@property BOOL javaScriptEnabled;
@property BOOL javaScriptCanOpenWindowsAutomatically;
@property CGFloat minimumFontSize;
@property BOOL tabFocusesLinks;
@property BOOL fraudulentWebsiteWarningEnabled;
@property BOOL textInteractionEnabled;
@property BOOL elementFullscreenEnabled;
@property BOOL siteSpecificQuirksModeEnabled;
@property BOOL shouldPrintBackgrounds;
@property BOOL javaEnabled;
@property BOOL plugInsEnabled;
@property NSInteger inactiveSchedulingPolicy;
@end
@implementation WKPreferences
- (instancetype)init {
    if ((self = [super init])) { _javaScriptEnabled = YES; _fraudulentWebsiteWarningEnabled = YES; _textInteractionEnabled = YES; }
    return self;
}
- (id)copyWithZone:(NSZone *)z {
    WKPreferences *p = [[WKPreferences alloc] init];
    p.javaScriptEnabled = _javaScriptEnabled;
    p.javaScriptCanOpenWindowsAutomatically = _javaScriptCanOpenWindowsAutomatically;
    p.minimumFontSize = _minimumFontSize;
    p.tabFocusesLinks = _tabFocusesLinks;
    return p;
}
- (BOOL)isFraudulentWebsiteWarningEnabled { return _fraudulentWebsiteWarningEnabled; }
- (BOOL)isTextInteractionEnabled { return _textInteractionEnabled; }
- (BOOL)isElementFullscreenEnabled { return _elementFullscreenEnabled; }
- (BOOL)isSiteSpecificQuirksModeEnabled { return _siteSpecificQuirksModeEnabled; }
/* chaves privadas que os apps ligam por KVC (setValue:@YES forKey:@"developerExtrasEnabled") */
- (void)setValue:(id)v forUndefinedKey:(NSString *)k {}
- (id)valueForUndefinedKey:(NSString *)k { return nil; }
@end

@interface WKWebpagePreferences : NSObject <NSCopying>
@property BOOL allowsContentJavaScript;
@property NSInteger preferredContentMode;
@property BOOL lockdownModeEnabled;
@end
@implementation WKWebpagePreferences
- (instancetype)init { if ((self = [super init])) _allowsContentJavaScript = YES; return self; }
- (id)copyWithZone:(NSZone *)z {
    WKWebpagePreferences *p = [[WKWebpagePreferences alloc] init];
    p.allowsContentJavaScript = _allowsContentJavaScript;
    p.preferredContentMode = _preferredContentMode;
    return p;
}
- (BOOL)isLockdownModeEnabled { return _lockdownModeEnabled; }
@end

@interface WKContentWorld : NSObject
+ (WKContentWorld *)pageWorld;
+ (WKContentWorld *)defaultClientWorld;
+ (WKContentWorld *)worldWithName:(NSString *)n;
@property (readonly, copy) NSString *name;
@end
@implementation WKContentWorld {
    NSString *_name;
}
static WKContentWorld *wk_world(NSString *n) {
    WKContentWorld *w = [[WKContentWorld alloc] init];
    w->_name = [n copy];
    return w;
}
+ (WKContentWorld *)pageWorld { static WKContentWorld *w; if (!w) w = wk_world(nil); return w; }
+ (WKContentWorld *)defaultClientWorld { static WKContentWorld *w; if (!w) w = wk_world(@"defaultClient"); return w; }
+ (WKContentWorld *)worldWithName:(NSString *)n { return [wk_world(n) autorelease]; }
- (NSString *)name { return _name; }
- (void)dealloc { [_name release]; [super dealloc]; }
@end

@interface WKUserScript : NSObject <NSCopying>
- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)t forMainFrameOnly:(BOOL)main;
- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)t forMainFrameOnly:(BOOL)main inContentWorld:(WKContentWorld *)w;
@property (readonly, copy) NSString *source;
@property (readonly) WKUserScriptInjectionTime injectionTime;
@property (readonly, getter=isForMainFrameOnly) BOOL forMainFrameOnly;
@end
@implementation WKUserScript
- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)t forMainFrameOnly:(BOOL)main {
    if ((self = [super init])) { _source = [source copy]; _injectionTime = t; _forMainFrameOnly = main; }
    return self;
}
- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)t forMainFrameOnly:(BOOL)main inContentWorld:(WKContentWorld *)w {
    return [self initWithSource:source injectionTime:t forMainFrameOnly:main];
}
- (id)copyWithZone:(NSZone *)z { return [self retain]; }
- (void)dealloc { [_source release]; [super dealloc]; }
@end

@interface WKContentRuleList : NSObject {
@public
    NSString *_ident;
}
@property (readonly, copy) NSString *identifier;
@end
@implementation WKContentRuleList
- (NSString *)identifier { return _ident; }
- (void)dealloc { [_ident release]; [super dealloc]; }
@end

@protocol WKScriptMessageHandler;
@interface WKScriptMessage : NSObject
@property (readonly, retain) id body;
@property (readonly, assign) WKWebView *webView;
@property (readonly, retain) WKFrameInfo *frameInfo;
@property (readonly, copy) NSString *name;
@property (readonly, retain) WKContentWorld *world;
@end

/* um manipulador por nome: o objeto do app e se ele responde com reply */
@interface WKHandlerEntry : NSObject {
@public
    NSString *name;
    id handler;
    BOOL reply;
}
@end
@implementation WKHandlerEntry
- (void)dealloc { [name release]; [handler release]; [super dealloc]; }
@end

@interface WKUserContentController : NSObject
- (void)addScriptMessageHandler:(id)h name:(NSString *)n;
- (void)addScriptMessageHandler:(id)h contentWorld:(WKContentWorld *)w name:(NSString *)n;
- (void)addScriptMessageHandlerWithReply:(id)h contentWorld:(WKContentWorld *)w name:(NSString *)n;
- (void)removeScriptMessageHandlerForName:(NSString *)n;
- (void)removeScriptMessageHandlerForName:(NSString *)n contentWorld:(WKContentWorld *)w;
- (void)removeAllScriptMessageHandlersFromContentWorld:(WKContentWorld *)w;
- (void)removeAllScriptMessageHandlers;
- (void)addUserScript:(WKUserScript *)s;
- (void)removeAllUserScripts;
- (NSArray *)userScripts;
- (void)addContentRuleList:(WKContentRuleList *)l;
- (void)removeContentRuleList:(WKContentRuleList *)l;
- (void)removeAllContentRuleLists;
@end

@interface WKWebView (MOSInternal)
- (void)_mosHandlersChanged;
- (void)_mosScriptsChanged;
- (id)_mosEval:(NSString *)js error:(NSError **)err;
@end

#define WK_MAXVIEWS 64
@implementation WKUserContentController {
@public
    NSMutableArray *_handlers;   /* WKHandlerEntry */
    NSMutableArray *_scripts;
    NSMutableArray *_rules;
    WKWebView *_views[WK_MAXVIEWS];   /* vistas que usam este controlador (sem retenção) */
    int _nviews;
}
- (instancetype)init {
    if ((self = [super init])) { _handlers = [[NSMutableArray alloc] init]; _scripts = [[NSMutableArray alloc] init]; _rules = [[NSMutableArray alloc] init]; }
    return self;
}
- (void)dealloc { [_handlers release]; [_scripts release]; [_rules release]; [super dealloc]; }
- (void)_attach:(WKWebView *)v { if (_nviews < WK_MAXVIEWS) _views[_nviews++] = v; }
- (void)_detach:(WKWebView *)v {
    for (int i = 0; i < _nviews; i++) if (_views[i] == v) { _views[i] = _views[--_nviews]; break; }
}
- (void)_notifyHandlers { for (int i = 0; i < _nviews; i++) [_views[i] _mosHandlersChanged]; }
- (void)_notifyScripts { for (int i = 0; i < _nviews; i++) [_views[i] _mosScriptsChanged]; }
- (WKHandlerEntry *)_entryNamed:(NSString *)n {
    for (WKHandlerEntry *e in _handlers) if ([e->name isEqualToString:n]) return e;
    return nil;
}
- (void)_add:(id)h name:(NSString *)n reply:(BOOL)reply {
    if (!h || !n) return;
    if ([self _entryNamed:n]) {
        [NSException raise:@"NSInvalidArgumentException" format:@"Attempt to add script message handler with name '%@' when one already exists.", n];
        return;
    }
    WKHandlerEntry *e = [[WKHandlerEntry alloc] init];
    e->name = [n copy];
    e->handler = [h retain];
    e->reply = reply;
    [_handlers addObject:e];
    [e release];
    [self _notifyHandlers];
}
- (void)addScriptMessageHandler:(id)h name:(NSString *)n { [self _add:h name:n reply:NO]; }
- (void)addScriptMessageHandler:(id)h contentWorld:(WKContentWorld *)w name:(NSString *)n { [self _add:h name:n reply:NO]; }
- (void)addScriptMessageHandlerWithReply:(id)h contentWorld:(WKContentWorld *)w name:(NSString *)n { [self _add:h name:n reply:YES]; }
- (void)removeScriptMessageHandlerForName:(NSString *)n {
    WKHandlerEntry *e = [self _entryNamed:n];
    if (!e) return;
    [_handlers removeObject:e];
    [self _notifyHandlers];
}
- (void)removeScriptMessageHandlerForName:(NSString *)n contentWorld:(WKContentWorld *)w { [self removeScriptMessageHandlerForName:n]; }
- (void)removeAllScriptMessageHandlersFromContentWorld:(WKContentWorld *)w { [self removeAllScriptMessageHandlers]; }
- (void)removeAllScriptMessageHandlers { [_handlers removeAllObjects]; [self _notifyHandlers]; }
- (void)addUserScript:(WKUserScript *)s { if (s) { [_scripts addObject:s]; [self _notifyScripts]; } }
- (void)removeAllUserScripts { [_scripts removeAllObjects]; [self _notifyScripts]; }
- (void)_removeAllUserScriptsAssociatedWithContentWorld:(WKContentWorld *)w { [self removeAllUserScripts]; }
- (NSArray *)userScripts { return [[_scripts copy] autorelease]; }
- (void)addContentRuleList:(WKContentRuleList *)l { if (l) [_rules addObject:l]; }
- (void)removeContentRuleList:(WKContentRuleList *)l { [_rules removeObject:l]; }
- (void)removeAllContentRuleLists { [_rules removeAllObjects]; }
@end

@interface WKProcessPool : NSObject
@end
@implementation WKProcessPool
@end

@interface WKHTTPCookieStore : NSObject
- (void)getAllCookies:(void (^)(NSArray *))h;
- (void)setCookie:(NSHTTPCookie *)c completionHandler:(void (^)(void))h;
- (void)deleteCookie:(NSHTTPCookie *)c completionHandler:(void (^)(void))h;
- (void)addObserver:(id)o;
- (void)removeObserver:(id)o;
- (void)setCookiePolicy:(NSInteger)p completionHandler:(void (^)(void))h;
- (void)getCookiePolicy:(void (^)(NSInteger))h;
@end
@implementation WKHTTPCookieStore
- (void)getAllCookies:(void (^)(NSArray *))h { if (h) h([[NSHTTPCookieStorage sharedHTTPCookieStorage] cookies] ?: [NSArray array]); }
- (void)setCookie:(NSHTTPCookie *)c completionHandler:(void (^)(void))h { if (c) [[NSHTTPCookieStorage sharedHTTPCookieStorage] setCookie:c]; if (h) h(); }
- (void)deleteCookie:(NSHTTPCookie *)c completionHandler:(void (^)(void))h { if (c) [[NSHTTPCookieStorage sharedHTTPCookieStorage] deleteCookie:c]; if (h) h(); }
- (void)addObserver:(id)o {}
- (void)removeObserver:(id)o {}
- (void)setCookiePolicy:(NSInteger)p completionHandler:(void (^)(void))h { if (h) h(); }
- (void)getCookiePolicy:(void (^)(NSInteger))h { if (h) h(0); }
@end

@interface WKWebsiteDataRecord : NSObject
@property (readonly, copy) NSString *displayName;
@property (readonly, copy) NSSet *dataTypes;
@end
@implementation WKWebsiteDataRecord
@end

@interface WKWebsiteDataStore : NSObject
+ (WKWebsiteDataStore *)defaultDataStore;
+ (WKWebsiteDataStore *)nonPersistentDataStore;
+ (NSSet *)allWebsiteDataTypes;
@property (readonly, getter=isPersistent) BOOL persistent;
@property (readonly) WKHTTPCookieStore *httpCookieStore;
@end
@implementation WKWebsiteDataStore {
    WKHTTPCookieStore *_cookies;
    BOOL _persistent;
}
static WKWebsiteDataStore *wk_store(BOOL persistent) {
    WKWebsiteDataStore *s = [[WKWebsiteDataStore alloc] init];
    s->_cookies = [[WKHTTPCookieStore alloc] init];
    s->_persistent = persistent;
    return s;
}
+ (WKWebsiteDataStore *)defaultDataStore { static WKWebsiteDataStore *s; if (!s) s = wk_store(YES); return s; }
+ (WKWebsiteDataStore *)nonPersistentDataStore { return [wk_store(NO) autorelease]; }
+ (WKWebsiteDataStore *)dataStoreForIdentifier:(id)uuid { return [wk_store(YES) autorelease]; }
+ (void)fetchAllDataStoreIdentifiers:(void (^)(NSArray *))h { if (h) h([NSArray array]); }
+ (void)removeDataStoreForIdentifier:(id)uuid completionHandler:(void (^)(NSError *))h { if (h) h(nil); }
+ (NSSet *)allWebsiteDataTypes {
    return [NSSet setWithArray:[NSArray arrayWithObjects:WKWebsiteDataTypeCookies, WKWebsiteDataTypeDiskCache, WKWebsiteDataTypeMemoryCache,
        WKWebsiteDataTypeOfflineWebApplicationCache, WKWebsiteDataTypeSessionStorage, WKWebsiteDataTypeLocalStorage,
        WKWebsiteDataTypeWebSQLDatabases, WKWebsiteDataTypeIndexedDBDatabases, WKWebsiteDataTypeServiceWorkerRegistrations,
        WKWebsiteDataTypeFetchCache, WKWebsiteDataTypeFileSystem, WKWebsiteDataTypeSearchFieldRecentSearches,
        WKWebsiteDataTypeMediaKeys, WKWebsiteDataTypeHashSalt, nil]];
}
- (BOOL)isPersistent { return _persistent; }
- (WKHTTPCookieStore *)httpCookieStore { return _cookies; }
- (void)fetchDataRecordsOfTypes:(NSSet *)t completionHandler:(void (^)(NSArray *))h { if (h) h([NSArray array]); }
- (void)removeDataOfTypes:(NSSet *)t forDataRecords:(NSArray *)r completionHandler:(void (^)(void))h { if (h) h(); }
- (void)removeDataOfTypes:(NSSet *)t modifiedSince:(NSDate *)d completionHandler:(void (^)(void))h { if (h) h(); }
- (id)identifier { return nil; }
- (void)dealloc { [_cookies release]; [super dealloc]; }
@end

@protocol WKURLSchemeHandler;
@interface WKWebViewConfiguration : NSObject <NSCopying>
@property (retain) WKPreferences *preferences;
@property (retain) WKUserContentController *userContentController;
@property (retain) WKWebsiteDataStore *websiteDataStore;
@property (retain) WKProcessPool *processPool;
@property (retain) WKWebpagePreferences *defaultWebpagePreferences;
@property (copy) NSString *applicationNameForUserAgent;
@property BOOL suppressesIncrementalRendering;
@property BOOL allowsAirPlayForMediaPlayback;
@property BOOL allowsInlinePredictions;
@property BOOL limitsNavigationsToAppBoundDomains;
@property BOOL upgradeKnownHostsToHTTPS;
@property NSUInteger mediaTypesRequiringUserActionForPlayback;
@property NSInteger userInterfaceDirectionPolicy;
@property NSUInteger dataDetectorTypes;
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s;
- (id)urlSchemeHandlerForURLScheme:(NSString *)s;
@end
@implementation WKWebViewConfiguration {
@public
    NSMutableDictionary *_schemes;
}
- (instancetype)init {
    if ((self = [super init])) {
        _preferences = [[WKPreferences alloc] init];
        _userContentController = [[WKUserContentController alloc] init];
        _websiteDataStore = [[WKWebsiteDataStore defaultDataStore] retain];
        _processPool = [[WKProcessPool alloc] init];
        _defaultWebpagePreferences = [[WKWebpagePreferences alloc] init];
        _schemes = [[NSMutableDictionary alloc] init];
        _upgradeKnownHostsToHTTPS = YES;
    }
    return self;
}
- (id)copyWithZone:(NSZone *)z {
    WKWebViewConfiguration *c = [[WKWebViewConfiguration alloc] init];
    c.preferences = [[_preferences copy] autorelease];
    c.userContentController = _userContentController;   /* compartilhado, como no WebKit */
    c.websiteDataStore = _websiteDataStore;
    c.processPool = _processPool;
    c.defaultWebpagePreferences = [[_defaultWebpagePreferences copy] autorelease];
    c.applicationNameForUserAgent = _applicationNameForUserAgent;
    c.suppressesIncrementalRendering = _suppressesIncrementalRendering;
    c.mediaTypesRequiringUserActionForPlayback = _mediaTypesRequiringUserActionForPlayback;
    [c->_schemes addEntriesFromDictionary:_schemes];
    return c;
}
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s {
    if (!s) return;
    NSString *k = [s lowercaseString];
    if ([k isEqualToString:@"http"] || [k isEqualToString:@"https"] || [k isEqualToString:@"file"] || [k isEqualToString:@"about"] ||
        [k isEqualToString:@"data"] || [k isEqualToString:@"blob"] || [k isEqualToString:@"javascript"] || [k isEqualToString:@"ws"] || [k isEqualToString:@"wss"]) {
        [NSException raise:@"NSInvalidArgumentException" format:@"'%@' is a URL scheme that WKWebView handles natively", s];
        return;
    }
    if (h) [_schemes setObject:h forKey:k];
    else [_schemes removeObjectForKey:k];
}
- (id)urlSchemeHandlerForURLScheme:(NSString *)s { return s ? [_schemes objectForKey:[s lowercaseString]] : nil; }
- (void)setValue:(id)v forUndefinedKey:(NSString *)k {}
- (id)valueForUndefinedKey:(NSString *)k { return nil; }
- (void)dealloc {
    [_preferences release]; [_userContentController release]; [_websiteDataStore release]; [_processPool release];
    [_defaultWebpagePreferences release]; [_applicationNameForUserAgent release]; [_schemes release];
    [super dealloc];
}
@end

/* ================================================================ navegação */
@interface WKSecurityOrigin : NSObject
@property (readonly, copy) NSString *protocol;
@property (readonly, copy) NSString *host;
@property (readonly) NSInteger port;
@end
@implementation WKSecurityOrigin {
@public
    NSString *_p, *_h;
    NSInteger _port;
}
- (NSString *)protocol { return _p ?: @""; }
- (NSString *)host { return _h ?: @""; }
- (NSInteger)port { return _port; }
- (void)dealloc { [_p release]; [_h release]; [super dealloc]; }
@end

@interface WKFrameInfo : NSObject <NSCopying>
@property (readonly, getter=isMainFrame) BOOL mainFrame;
@property (readonly, copy) NSURLRequest *request;
@property (readonly) WKSecurityOrigin *securityOrigin;
@property (readonly, assign) WKWebView *webView;
@end
@implementation WKFrameInfo {
@public
    NSURLRequest *_req;
    WKSecurityOrigin *_origin;
    WKWebView *_wv;
    BOOL _main;
}
/* main: o quadro principal (NO = iframe; o kernel diz quem mandou a mensagem ou abriu o diálogo) */
static WKFrameInfo *wk_frame(WKWebView *wv, NSString *url, BOOL main) {
    WKFrameInfo *f = [[[WKFrameInfo alloc] init] autorelease];
    f->_main = main;
    NSURL *u = url && [url length] ? [NSURL URLWithString:url] : nil;
    f->_req = [(u ? [NSURLRequest requestWithURL:u] : [[[NSURLRequest alloc] init] autorelease]) retain];
    f->_origin = [[WKSecurityOrigin alloc] init];
    f->_origin->_p = [([u scheme] ?: @"") copy];
    f->_origin->_h = [([u host] ?: @"") copy];
    f->_origin->_port = [[u port] integerValue];
    f->_wv = wv;
    return f;
}
- (BOOL)isMainFrame { return _main; }
- (NSURLRequest *)request { return _req; }
- (WKSecurityOrigin *)securityOrigin { return _origin; }
- (WKWebView *)webView { return _wv; }
- (id)copyWithZone:(NSZone *)z { return [self retain]; }
- (void)dealloc { [_req release]; [_origin release]; [super dealloc]; }
@end

@implementation WKScriptMessage {
@public
    id _b;
    WKWebView *_w;
    WKFrameInfo *_f;
    NSString *_n;
}
- (id)body { return _b; }
- (WKWebView *)webView { return _w; }
- (WKFrameInfo *)frameInfo { return _f; }
- (NSString *)name { return _n; }
- (WKContentWorld *)world { return [WKContentWorld pageWorld]; }
- (void)dealloc { [_b release]; [_f release]; [_n release]; [super dealloc]; }
@end

@interface WKNavigation : NSObject
@property (readonly, retain) WKWebpagePreferences *effectiveContentMode;
@end
@implementation WKNavigation
- (WKWebpagePreferences *)effectiveContentMode { return nil; }
@end

@interface WKNavigationAction : NSObject
@property (readonly, copy) NSURLRequest *request;
@property (readonly) WKNavigationType navigationType;
@property (readonly, retain) WKFrameInfo *sourceFrame;
@property (readonly, retain) WKFrameInfo *targetFrame;
@property (readonly) NSUInteger modifierFlags;
@property (readonly) NSInteger buttonNumber;
@property (readonly) BOOL shouldPerformDownload;
@end
@implementation WKNavigationAction {
@public
    NSURLRequest *_r;
    WKNavigationType _t;
    WKFrameInfo *_src, *_dst;
    NSUInteger _mods;
}
- (NSURLRequest *)request { return _r; }
- (WKNavigationType)navigationType { return _t; }
- (WKFrameInfo *)sourceFrame { return _src; }
- (WKFrameInfo *)targetFrame { return _dst; }
- (NSUInteger)modifierFlags { return _mods; }
- (NSInteger)buttonNumber { return _t == WKNavigationTypeLinkActivated ? 1 : 0; }
- (BOOL)shouldPerformDownload { return NO; }
- (void)dealloc { [_r release]; [_src release]; [_dst release]; [super dealloc]; }
@end

@interface WKNavigationResponse : NSObject
@property (readonly, getter=isForMainFrame) BOOL forMainFrame;
@property (readonly, copy) NSURLResponse *response;
@property (readonly) BOOL canShowMIMEType;
@end
@implementation WKNavigationResponse {
@public
    NSURLResponse *_resp;
}
- (BOOL)isForMainFrame { return YES; }
- (NSURLResponse *)response { return _resp; }
- (BOOL)canShowMIMEType { return YES; }
- (void)dealloc { [_resp release]; [super dealloc]; }
@end

@interface WKWindowFeatures : NSObject
@property (readonly) NSNumber *menuBarVisibility, *statusBarVisibility, *toolbarsVisibility, *allowsResizing, *x, *y, *width, *height;
@end
@implementation WKWindowFeatures
@end

@interface WKBackForwardListItem : NSObject
@property (readonly, copy) NSURL *URL;
@property (readonly, copy) NSString *title;
@property (readonly, copy) NSURL *initialURL;
@end
@implementation WKBackForwardListItem {
@public
    NSURL *_u;
    NSString *_t;
    int _rel;
}
- (NSURL *)URL { return _u; }
- (NSURL *)initialURL { return _u; }
- (NSString *)title { return _t; }
- (void)dealloc { [_u release]; [_t release]; [super dealloc]; }
@end

@interface WKBackForwardList : NSObject
@property (readonly) WKBackForwardListItem *currentItem, *backItem, *forwardItem;
@property (readonly, copy) NSArray *backList, *forwardList;
- (WKBackForwardListItem *)itemAtIndex:(NSInteger)i;
@end
@implementation WKBackForwardList {
@public
    int _wid;
}
- (WKBackForwardListItem *)itemAtIndex:(NSInteger)i {
    mos_web_hist_t h;
    if (_wid <= 0 || wk_sys(MOS_WEB_HISTORY, _wid, (long)i, (long)&h) != 1) return nil;
    WKBackForwardListItem *it = [[[WKBackForwardListItem alloc] init] autorelease];
    it->_u = [[NSURL URLWithString:wk_cstr(h.url)] retain];
    it->_t = [wk_cstr(h.title) copy];
    it->_rel = (int)i;
    return it;
}
- (WKBackForwardListItem *)currentItem { return [self itemAtIndex:0]; }
- (WKBackForwardListItem *)backItem { return [self itemAtIndex:-1]; }
- (WKBackForwardListItem *)forwardItem { return [self itemAtIndex:1]; }
- (NSArray *)backList {
    NSMutableArray *a = [NSMutableArray array];
    for (int i = -1;; i--) { WKBackForwardListItem *it = [self itemAtIndex:i]; if (!it) break; [a insertObject:it atIndex:0]; }
    return a;
}
- (NSArray *)forwardList {
    NSMutableArray *a = [NSMutableArray array];
    for (int i = 1;; i++) { WKBackForwardListItem *it = [self itemAtIndex:i]; if (!it) break; [a addObject:it]; }
    return a;
}
@end

@interface WKFindConfiguration : NSObject <NSCopying>
@property BOOL backwards, caseSensitive, wraps;
@end
@implementation WKFindConfiguration
- (instancetype)init { if ((self = [super init])) _wraps = YES; return self; }
- (id)copyWithZone:(NSZone *)z { return [self retain]; }
@end
@interface WKFindResult : NSObject
@property (readonly) BOOL matchFound;
@end
@implementation WKFindResult {
@public
    BOOL _found;
}
- (BOOL)matchFound { return _found; }
@end

@interface WKSnapshotConfiguration : NSObject <NSCopying>
@property NSRect rect;
@property (retain) NSNumber *snapshotWidth;
@property BOOL afterScreenUpdates;
@end
@implementation WKSnapshotConfiguration
- (instancetype)init { if ((self = [super init])) { _rect = NSMakeRect(0, 0, 0, 0); _afterScreenUpdates = YES; } return self; }
- (id)copyWithZone:(NSZone *)z { return [self retain]; }
- (void)dealloc { [_snapshotWidth release]; [super dealloc]; }
@end
@interface WKPDFConfiguration : NSObject <NSCopying>
@property NSRect rect;
@property BOOL allowTransparentBackground;
@end
@implementation WKPDFConfiguration
/* o padrão é CGRectNull: a página inteira */
- (instancetype)init { if ((self = [super init])) _rect = NSMakeRect(__builtin_inf(), __builtin_inf(), 0, 0); return self; }
- (id)copyWithZone:(NSZone *)z {
    WKPDFConfiguration *c = [[WKPDFConfiguration alloc] init];
    c.rect = _rect;
    c.allowTransparentBackground = _allowTransparentBackground;
    return c;
}
@end

/* ---------------------------------------------------------------- WKDownload
 * Download de verdade pelo NSURLSession do sistema (fila principal): startDownloadUsingRequest:, a política
 * WKNavigationActionPolicyDownload e resumeDownloadFromResumeData: (sem retomada parcial: recomeça do início).
 * Ordem do WebKit: o app recebe o WKDownload, define o delegate; chegada a resposta, o delegate escolhe o destino em
 * download:decideDestinationUsingResponse:suggestedFilename:completionHandler: (nil cancela); os bytes vão para o
 * arquivo e vem downloadDidFinish: ou download:didFailWithError:resumeData:. Arquivo já existente no destino falha
 * (NSCocoaErrorDomain 516, NSFileWriteFileExistsError), como no WebKit. */
@interface NSURLSession : NSObject
+ (NSURLSession *)sessionWithConfiguration:(id)c delegate:(id)d delegateQueue:(id)q;
- (id)dataTaskWithRequest:(NSURLRequest *)r completionHandler:(void (^)(NSData *, NSURLResponse *, NSError *))h;
@end
@interface NSURLSessionConfiguration : NSObject
+ (id)defaultSessionConfiguration;
@end
@interface NSOperationQueue : NSObject
+ (id)mainQueue;
@end
@interface NSProgress : NSObject
+ (NSProgress *)progressWithTotalUnitCount:(long long)n;
@property long long totalUnitCount, completedUnitCount;
@property (copy) void (^cancellationHandler)(void);
@end
@interface NSObject (WKMOSTask)
- (void)resume;
- (void)cancel;
- (NSString *)suggestedFilename;
- (long long)expectedContentLength;
- (BOOL)writeToURL:(NSURL *)u atomically:(BOOL)a;
- (BOOL)fileExistsAtPath:(NSString *)p;
@end
@class WKWebView, WKFrameInfo;
@interface WKDownload : NSObject
@property (readonly) NSURLRequest *originalRequest;
@property (readonly, assign) WKWebView *webView;
@property (assign) id delegate;
@property (readonly, retain) NSProgress *progress;
@property (readonly) BOOL userInitiated;
@property (readonly, retain) WKFrameInfo *originatingFrame;
- (void)cancel:(void (^)(NSData *resumeData))h;
@end
@implementation WKDownload {
@public
    id _task;
    BOOL _cancelled, _done;
}
@synthesize originalRequest = _originalRequest, webView = _webView, progress = _progress, userInitiated = _userInitiated, originatingFrame = _originatingFrame;
- (instancetype)_mosInitWithRequest:(NSURLRequest *)r view:(WKWebView *)wv user:(BOOL)u frame:(WKFrameInfo *)f {
    if ((self = [super init])) {
        _originalRequest = [r copy];
        _webView = wv;
        _userInitiated = u;
        _originatingFrame = [f retain];
        _progress = [[NSProgress progressWithTotalUnitCount:-1] retain];
    }
    return self;
}
- (void)dealloc { [_originalRequest release]; [_progress release]; [_originatingFrame release]; [_task release]; [super dealloc]; }
- (NSError *)_mosErr:(NSString *)domain code:(NSInteger)c msg:(NSString *)m {
    return wk_error(domain, c, m, [NSDictionary dictionaryWithObject:[[_originalRequest URL] absoluteString] ?: @"" forKey:@"NSErrorFailingURLStringKey"]);
}
- (void)_mosFail:(NSError *)e {
    if (_done) return;
    _done = YES;
    id d = _delegate;
    if ([d respondsToSelector:@selector(download:didFailWithError:resumeData:)]) [d download:self didFailWithError:e resumeData:nil];
    [self release];   /* a referência do download em andamento */
}
- (void)_mosStart {
    [self retain];   /* vive até terminar, como no WebKit */
    NSURLSession *ss = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration defaultSessionConfiguration] delegate:nil
                                                delegateQueue:[NSOperationQueue mainQueue]];
    _task = [[ss dataTaskWithRequest:_originalRequest completionHandler:^(NSData *data, NSURLResponse *resp, NSError *err) {
        if (_done) return;
        if (_cancelled) { [self _mosFail:[self _mosErr:@"NSURLErrorDomain" code:-999 msg:@"cancelled"]]; return; }
        if (err || !resp) { [self _mosFail:err ?: [self _mosErr:@"NSURLErrorDomain" code:-1 msg:@"download falhou"]]; return; }
        long long n = (long long)[data length];
        _progress.totalUnitCount = [resp expectedContentLength] > 0 ? [resp expectedContentLength] : n;
        NSString *name = [resp suggestedFilename] ?: [[[_originalRequest URL] path] lastPathComponent];
        if (![name length]) name = @"Unknown";
        [data retain];
        void (^gravar)(NSURL *) = ^(NSURL *dst) {
            [data autorelease];
            if (_done) return;
            if (!dst || _cancelled) { [self _mosFail:[self _mosErr:@"NSURLErrorDomain" code:-999 msg:@"cancelled"]]; return; }
            if (![dst isFileURL]) { [self _mosFail:[self _mosErr:@"NSURLErrorDomain" code:-1100 msg:@"o destino não é um arquivo"]]; return; }
            if ([[NSFileManager defaultManager] fileExistsAtPath:[dst path]]) {
                [self _mosFail:[self _mosErr:@"NSCocoaErrorDomain" code:516 msg:@"já existe um arquivo no destino"]];
                return;
            }
            if (![data writeToURL:dst atomically:YES]) { [self _mosFail:[self _mosErr:@"NSCocoaErrorDomain" code:512 msg:@"não foi possível gravar o arquivo"]]; return; }
            _progress.completedUnitCount = n;
            _done = YES;
            id d = _delegate;
            if ([d respondsToSelector:@selector(downloadDidFinish:)]) [d downloadDidFinish:self];
            [self release];
        };
        id d = _delegate;
        if ([d respondsToSelector:@selector(download:decideDestinationUsingResponse:suggestedFilename:completionHandler:)])
            [d download:self decideDestinationUsingResponse:resp suggestedFilename:name completionHandler:gravar];
        else gravar(nil);   /* sem delegate não há destino: o WebKit cancela */
    }] retain];
    [_task resume];
}
- (void)cancel:(void (^)(NSData *))h {
    if (!_done && !_cancelled) { _cancelled = YES; [_task cancel]; }
    if (h) { void (^b)(NSData *) = [[h copy] autorelease]; dispatch_async(dispatch_get_main_queue(), ^{ b(nil); }); }
}
@end

@interface WKOpenPanelParameters : NSObject
@property (readonly) BOOL allowsMultipleSelection, allowsDirectories;
@end
@implementation WKOpenPanelParameters
@end

/* ---------------------------------------------------------------- esquemas próprios (WKURLSchemeHandler) */
@protocol WKURLSchemeTask <NSObject>
@property (readonly, copy) NSURLRequest *request;
- (void)didReceiveResponse:(NSURLResponse *)r;
- (void)didReceiveData:(NSData *)d;
- (void)didFinish;
- (void)didFailWithError:(NSError *)e;
@end
@interface WKMOSSchemeTask : NSObject <WKURLSchemeTask> {
@public
    NSURLRequest *_req;
    NSURLResponse *_resp;
    NSMutableData *_data;
    WKWebView *_wv;
    id _handler;
    BOOL _done, _stopped;
}
@end

/* ================================================================ WKWebView */
@class WKNavigation, WKNavigationAction, WKNavigationResponse, WKWindowFeatures, WKScriptMessage, WKWebpagePreferences;
@protocol WKNavigationDelegate <NSObject>
@optional
- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))h;
- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a preferences:(WKWebpagePreferences *)p
    decisionHandler:(void (^)(WKNavigationActionPolicy, WKWebpagePreferences *))h;
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))h;
- (void)webView:(WKWebView *)w didStartProvisionalNavigation:(WKNavigation *)n;
- (void)webView:(WKWebView *)w didReceiveServerRedirectForProvisionalNavigation:(WKNavigation *)n;
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e;
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n;
- (void)webView:(WKWebView *)w didFinishNavigation:(WKNavigation *)n;
- (void)webView:(WKWebView *)w didFailNavigation:(WKNavigation *)n withError:(NSError *)e;
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w;
@end
@protocol WKUIDelegate <NSObject>
@optional
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(id)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f;
- (void)webViewDidClose:(WKWebView *)w;
- (void)webView:(WKWebView *)w runJavaScriptAlertPanelWithMessage:(NSString *)m initiatedByFrame:(id)f completionHandler:(void (^)(void))h;
- (void)webView:(WKWebView *)w runJavaScriptConfirmPanelWithMessage:(NSString *)m initiatedByFrame:(id)f completionHandler:(void (^)(BOOL))h;
- (void)webView:(WKWebView *)w runJavaScriptTextInputPanelWithPrompt:(NSString *)p defaultText:(NSString *)d initiatedByFrame:(id)f
    completionHandler:(void (^)(NSString *))h;
@end
@protocol WKScriptMessageHandler <NSObject>
- (void)userContentController:(id)c didReceiveScriptMessage:(WKScriptMessage *)m;
@end
@protocol WKScriptMessageHandlerWithReply <NSObject>
- (void)userContentController:(id)c didReceiveScriptMessage:(WKScriptMessage *)m replyHandler:(void (^)(id, NSString *))h;
@end
@protocol WKURLSchemeHandler <NSObject>
- (void)webView:(WKWebView *)w startURLSchemeTask:(id)t;
- (void)webView:(WKWebView *)w stopURLSchemeTask:(id)t;
@end
@protocol WebPolicyDelegate <NSObject>
@optional
- (void)webView:(id)w decidePolicyForNavigationAction:(NSDictionary *)info request:(NSURLRequest *)r frame:(id)f decisionListener:(id)l;
@end
@protocol WebFrameLoadDelegate <NSObject>
@optional
- (void)webView:(id)w didStartProvisionalLoadForFrame:(id)f;
- (void)webView:(id)w didCommitLoadForFrame:(id)f;
- (void)webView:(id)w didFinishLoadForFrame:(id)f;
- (void)webView:(id)w didFailProvisionalLoadWithError:(NSError *)e forFrame:(id)f;
- (void)webView:(id)w didFailLoadWithError:(NSError *)e forFrame:(id)f;
- (void)webView:(id)w didReceiveTitle:(NSString *)t forFrame:(id)f;
@end
@interface WKWebView (MOSLegacyPolicy)
- (void)_mosLegacyDecide:(WKNavigationAction *)act url:(NSString *)url seq:(int)seq;
@end

@interface WKTimerTarget : NSObject {
@public
    WKWebView *wv;
}
@end


#define WK_MAXPENDING 64
@implementation WKWebView {
@public
    int _wid;
    WKWebViewConfiguration *_config;
    NSTimer *_timer;
    WKTimerTarget *_tt;
    unsigned int *_buf;
    size_t _bufcap;
    int _sw, _sh;               /* tamanho mandado ao kernel */
    NSString *_title;
    NSURL *_URL;
    BOOL _loading, _canBack, _canForward, _secure, _committed;
    double _progress;
    WKNavigation *_nav;          /* navegação em andamento */
    WKNavigation *_pendingNav;   /* criada por load*, à espera do START */
    int _reqSeq;                 /* identifica a decisão pendente */
    BOOL _reqSubframe;           /* a decisão pendente é de um iframe */
    WKBackForwardList *_bfl;
    double _pageZoom, _magnification;
    BOOL _drawsBackground;
    NSTrackingArea *_ta;
    void *_pending[WK_MAXPENDING];   /* blocos para o próximo tique (completions assíncronos) */
    int _npending;
    int _asyncSeq;
    NSMutableDictionary *_asyncHandlers;   /* id -> bloco de callAsyncJavaScript */
    NSMutableArray *_schemeTasks;
    int _cursor;
    BOOL _closed;
    NSMutableArray *_kernelHandlers;       /* nomes que o kernel conhece (MOS_WEB_HANDLER) */
    /* alert/confirm/prompt que bloqueia: o script está parado no kernel até a resposta */
    BOOL _dlgOpen;
    NSMutableArray *_afterDialog;          /* chamadas que o kernel recusou (-MOS_EBUSY) com o diálogo aberto */
    NSMutableArray *_evalWaiting;          /* completions de evaluateJavaScript que esperam o diálogo (FIFO) */
    long _lastEvalRet;
    BOOL _syncEvalDone;                    /* stringByEvaluatingJavaScriptFromString: esperando um diálogo */
    id _syncEvalValue;
}

static NSString *const kReplyShimFmt =
    @"(function(){var hs=window.webkit&&window.webkit.messageHandlers;if(!hs)return;var n=%@;var h=hs[n];"
     "if(!h||h.__mosReply)return;var post=h.postMessage;var seq=0;window.__mosReplies=window.__mosReplies||{};"
     "h.__mosReply=true;h.postMessage=function(b){var id=n+':'+(++seq);return new Promise(function(res,rej){"
     "window.__mosReplies[id]={res:res,rej:rej};post.call(h,{__mosReplyId:id,body:b});});};})();";

- (void)_mosSetup:(WKWebViewConfiguration *)configuration {
    _config = configuration ? [configuration copy] : [[WKWebViewConfiguration alloc] init];
    _wid = (int)wk_sys(MOS_WEB_NEW, 0, 0, 0);
    if (_wid <= 0) fprintf(stderr, "WebKit[mOS]: o motor web recusou a vista (%d)\n", _wid);
    _pageZoom = 1;
    _magnification = 1;
    _drawsBackground = YES;
    _progress = 0;
    _bfl = [[WKBackForwardList alloc] init];
    _bfl->_wid = _wid;
    _asyncHandlers = [[NSMutableDictionary alloc] init];
    _schemeTasks = [[NSMutableArray alloc] init];
    _kernelHandlers = [[NSMutableArray alloc] init];
    [_config.userContentController _attach:self];
    wk_sys(MOS_WEB_POLICY, _wid, 1, 0);   /* toda navegação passa pelo framework (delegate e esquemas próprios) */
    [self _mosApplyOptions];
    [self _mosHandlersChanged];
    [self _mosScriptsChanged];
    NSRect b = [self bounds];
    [self _mosSyncSize:b.size];
    _tt = [[WKTimerTarget alloc] init];
    _tt->wv = self;
    _timer = [[NSTimer scheduledTimerWithTimeInterval:1.0 / 60 target:_tt selector:@selector(fire:) userInfo:nil repeats:YES] retain];
}

- (instancetype)initWithFrame:(NSRect)frame configuration:(WKWebViewConfiguration *)configuration {
    if ((self = [super initWithFrame:frame])) [self _mosSetup:configuration];
    return self;
}
- (instancetype)initWithFrame:(NSRect)frame { return [self initWithFrame:frame configuration:nil]; }
- (instancetype)initWithCoder:(NSCoder *)c {
    if ((self = [super initWithFrame:NSMakeRect(0, 0, 400, 300)])) [self _mosSetup:nil];
    return self;
}

- (void)dealloc {
    [_timer invalidate];
    [_timer release];
    if (_tt) _tt->wv = nil;
    [_tt release];
    [_config.userContentController _detach:self];
    if (_wid > 0) wk_sys(MOS_WEB_FREE, _wid, 0, 0);
    for (int i = 0; i < _npending; i++) _Block_release(_pending[i]);
    free(_buf);
    [_config release]; [_title release]; [_URL release]; [_nav release]; [_pendingNav release]; [_bfl release];
    [_asyncHandlers release]; [_schemeTasks release]; [_ta release]; [_kernelHandlers release];
    [_customUserAgent release]; [_underPageBackgroundColor release]; [_mediaType release]; [_interactionState release];
    [super dealloc];
}

+ (BOOL)handlesURLScheme:(NSString *)s {
    NSString *k = [s lowercaseString];
    return [k isEqualToString:@"http"] || [k isEqualToString:@"https"] || [k isEqualToString:@"file"] || [k isEqualToString:@"about"] ||
           [k isEqualToString:@"data"] || [k isEqualToString:@"blob"] || [k isEqualToString:@"javascript"] || [k isEqualToString:@"ws"] ||
           [k isEqualToString:@"wss"];
}

- (WKWebViewConfiguration *)configuration { return [[_config copy] autorelease]; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (BOOL)isOpaque { return _drawsBackground; }

/* ---------------------------------------------------------------- opções, handlers e scripts */
- (void)_mosApplyOptions {
    long o = 0;
    if (!_config.preferences.javaScriptEnabled || !_config.defaultWebpagePreferences.allowsContentJavaScript) o |= MOS_WEB_OPT_NOJS;
    if (!_drawsBackground) o |= MOS_WEB_OPT_TRANSPARENT;
    wk_sys(MOS_WEB_OPTS, _wid, o, 0);
}
- (void)_mosHandlersChanged {
    /* o kernel guarda a lista e a repõe em cada página nova; ele recusa nome repetido, então tira os que conhece e
     * põe a lista atual do controlador */
    for (NSString *n in _kernelHandlers) wk_sys(MOS_WEB_HANDLER, _wid, (long)[n UTF8String], 0);
    [_kernelHandlers removeAllObjects];
    for (WKHandlerEntry *e in _config.userContentController->_handlers)
        if (wk_sys(MOS_WEB_HANDLER, _wid, (long)[e->name UTF8String], 1) == 0) [_kernelHandlers addObject:e->name];
    [self _mosScriptsChanged];   /* o calço de reply depende da lista */
}
- (void)_mosAddScript:(NSString *)src atEnd:(BOOL)end allFrames:(BOOL)all {
    const char *s = [src UTF8String];
    mos_web_script_t S = {(unsigned long long)(uintptr_t)s, (unsigned)strlen(s), end ? 1 : 0, all ? 1 : 0, 0};
    wk_sys(MOS_WEB_SCRIPT, _wid, (long)&S, 0);
}
- (void)_mosScriptsChanged {
    mos_web_script_t clear = {0, 0, 0, 0, 0};
    wk_sys(MOS_WEB_SCRIPT, _wid, (long)&clear, 0);
    WKUserContentController *ucc = _config.userContentController;
    for (WKHandlerEntry *e in ucc->_handlers)
        if (e->reply) [self _mosAddScript:[NSString stringWithFormat:kReplyShimFmt, wk_js_literal(e->name)] atEnd:NO allFrames:YES];
    for (WKUserScript *s in ucc->_scripts)
        [self _mosAddScript:s.source atEnd:s.injectionTime == WKUserScriptInjectionTimeAtDocumentEnd allFrames:!s.forMainFrameOnly];
}

/* ---------------------------------------------------------------- tamanho e desenho */
- (void)_mosSyncSize:(NSSize)s {
    int w = (int)(s.width + 0.5), h = (int)(s.height + 0.5);
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    if (w == _sw && h == _sh) return;
    _sw = w; _sh = h;
    wk_sys(MOS_WEB_SIZE, _wid, w, h);
    [self setNeedsDisplay:YES];
}
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; [self _mosSyncSize:s]; }
- (void)setFrame:(NSRect)f { [super setFrame:f]; [self _mosSyncSize:f.size]; }

- (BOOL)_mosPaint {
    if (_sw <= 0 || _sh <= 0 || _wid <= 0) return NO;
    size_t need = (size_t)_sw * _sh * 4;
    if (need > _bufcap) {
        free(_buf);
        _buf = malloc(need);
        _bufcap = _buf ? need : 0;
        if (!_buf) return NO;
    }
    return wk_sys(MOS_WEB_PAINT, _wid, (long)_buf, (long)_bufcap) == (long)need;
}

- (void)drawRect:(NSRect)dirty {
    [self _mosSyncSize:[self bounds].size];
    if (![self _mosPaint]) return;
    double ox = 0, oy = 0, sy = 1;
    cx_gfx_view_xform(&ox, &oy, &sy);
    cx_gfx_image_px((int)(ox + 0.5), (int)(oy + 0.5), _sw, _sh, _buf);
}

- (void)viewDidMoveToWindow {
    if ([self window]) [self updateTrackingAreas];
}
- (void)updateTrackingAreas {
    if (_ta) { [self removeTrackingArea:_ta]; [_ta release]; _ta = nil; }
    /* NSTrackingMouseEnteredAndExited | MouseMoved | ActiveInKeyWindow | InVisibleRect */
    _ta = [[NSTrackingArea alloc] initWithRect:[self bounds] options:0x01 | 0x02 | 0x20 | 0x200 owner:self userInfo:nil];
    [self addTrackingArea:_ta];
    [super updateTrackingAreas];
}

/* ---------------------------------------------------------------- entrada */
static int wk_mods(NSEvent *e) {
    NSUInteger f = [e modifierFlags];
    int m = 0;
    if (f & (1 << 17)) m |= MOS_WEB_M_SHIFT;
    if (f & (1 << 18)) m |= MOS_WEB_M_CTRL;
    if (f & (1 << 19)) m |= MOS_WEB_M_ALT;
    if (f & (1 << 20)) m |= MOS_WEB_M_CMD;
    return m;
}
- (void)_mosInput:(mos_web_input_t *)in {
    long cur = wk_sys(MOS_WEB_INPUT, _wid, (long)in, 0);
    if (cur >= 0 && cur != _cursor) {
        _cursor = (int)cur;
        [(cur == MOS_WEB_CURSOR_HAND ? [NSCursor pointingHandCursor] : cur == MOS_WEB_CURSOR_IBEAM ? [NSCursor IBeamCursor] : [NSCursor arrowCursor]) set];
    }
    [self _mosTick];
}
- (void)_mosMouse:(NSEvent *)e kind:(int)kind {
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    mos_web_input_t in;
    memset(&in, 0, sizeof in);
    in.kind = kind;
    in.x = (int)p.x;
    in.y = (int)p.y;
    in.mods = wk_mods(e);
    in.clicks = kind == MOS_WEB_IN_DOWN ? (int)[e clickCount] : 0;
    [self _mosInput:&in];
}
- (void)mouseDown:(NSEvent *)e { [[self window] makeFirstResponder:self]; [self _mosMouse:e kind:MOS_WEB_IN_DOWN]; }
- (void)mouseUp:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_UP]; }
- (void)mouseDragged:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_MOVE]; }
- (void)mouseMoved:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_MOVE]; }
- (void)mouseEntered:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_MOVE]; }
- (void)mouseExited:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_EXIT]; }
- (void)rightMouseDown:(NSEvent *)e { [self _mosMouse:e kind:MOS_WEB_IN_MOVE]; }
- (void)scrollWheel:(NSEvent *)e {
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    mos_web_input_t in;
    memset(&in, 0, sizeof in);
    in.kind = MOS_WEB_IN_WHEEL;
    in.x = (int)p.x;
    in.y = (int)p.y;
    double dy = [e scrollingDeltaY];
    in.wheel = (int)(-dy * ([e hasPreciseScrollingDeltas] ? 1 : 40));
    if (!in.wheel) return;
    [self _mosInput:&in];
}
- (void)keyDown:(NSEvent *)e {
    mos_web_input_t in;
    memset(&in, 0, sizeof in);
    in.kind = MOS_WEB_IN_KEY;
    in.mods = wk_mods(e);
    switch ([e keyCode]) {
    case 123: in.key = MOS_WEB_K_LEFT; break;
    case 124: in.key = MOS_WEB_K_RIGHT; break;
    case 125: in.key = MOS_WEB_K_DOWN; break;
    case 126: in.key = MOS_WEB_K_UP; break;
    case 51: in.key = MOS_WEB_K_BACKSPACE; break;
    case 117: in.key = MOS_WEB_K_DELETE; break;
    case 36: case 76: in.key = MOS_WEB_K_ENTER; break;
    case 48: in.key = MOS_WEB_K_TAB; break;
    case 53: in.key = MOS_WEB_K_ESC; break;
    case 115: in.key = MOS_WEB_K_HOME; break;
    case 119: in.key = MOS_WEB_K_END; break;
    case 116: in.key = MOS_WEB_K_PGUP; break;
    case 121: in.key = MOS_WEB_K_PGDN; break;
    default: break;
    }
    if (!in.key) {
        NSString *ch = [e characters];
        const char *u = ch ? [ch UTF8String] : NULL;
        if (!u || !*u) return;
        strncpy(in.text, u, sizeof in.text - 1);
        unsigned char c0 = (unsigned char)u[0];
        if (c0 == 0x7f) in.key = MOS_WEB_K_BACKSPACE, in.text[0] = 0;
        else if (c0 == '\r' || c0 == '\n') in.key = MOS_WEB_K_ENTER, in.text[0] = 0;
        else if (c0 == '\t') in.key = MOS_WEB_K_TAB, in.text[0] = 0;
        else if (c0 == 0x1b) in.key = MOS_WEB_K_ESC, in.text[0] = 0;
        else if (c0 == 0xEF && (unsigned char)u[1] >= 0x9C && (unsigned char)u[1] <= 0xA3) return;   /* U+F700–U+F8FF: teclas de função do AppKit */
        else in.key = c0 < 0x80 ? c0 : 0;
    }
    [self _mosInput:&in];
}
- (BOOL)resignFirstResponder {
    mos_web_input_t in;
    memset(&in, 0, sizeof in);
    in.kind = MOS_WEB_IN_BLUR;
    wk_sys(MOS_WEB_INPUT, _wid, (long)&in, 0);
    [self setNeedsDisplay:YES];
    return YES;
}

/* ---------------------------------------------------------------- KVO */
- (void)_mosSet:(NSString *)key old:(BOOL)ov new:(BOOL)nv store:(BOOL *)slot {
    if (ov == nv) return;
    [self willChangeValueForKey:key];
    *slot = nv;
    [self didChangeValueForKey:key];
}

- (void)_mosRefreshInfo:(mos_web_info_t *)I events:(long)ev {
    NSString *t = wk_cstr(I->title);
    if (![t isEqualToString:_title ?: @""]) {
        [self willChangeValueForKey:@"title"];
        [_title release];
        _title = [t copy];
        [self didChangeValueForKey:@"title"];
        [self _mosTitleChanged];
    }
    NSString *us = wk_cstr(I->url);
    if (![us isEqualToString:[_URL absoluteString] ?: @""]) {
        [self willChangeValueForKey:@"URL"];
        [_URL release];
        _URL = [us length] ? [[NSURL URLWithString:us] retain] : nil;
        [self didChangeValueForKey:@"URL"];
    }
    [self _mosSet:@"canGoBack" old:_canBack new:I->can_back != 0 store:&_canBack];
    [self _mosSet:@"canGoForward" old:_canForward new:I->can_forward != 0 store:&_canForward];
    [self _mosSet:@"hasOnlySecureContent" old:_secure new:I->secure != 0 store:&_secure];
    double pr = I->progress / 1000.0;
    if (pr != _progress) {
        [self willChangeValueForKey:@"estimatedProgress"];
        _progress = pr;
        [self didChangeValueForKey:@"estimatedProgress"];
    }
}

/* ---------------------------------------------------------------- tique */
- (void)_mosDefer:(void (^)(void))b {
    if (!b) return;
    if (_npending >= WK_MAXPENDING) { b(); return; }
    _pending[_npending++] = _Block_copy(b);
}

- (WKNavigationAction *)_mosAction:(NSString *)url kind:(int)kind {
    return [self _mosAction:url kind:kind frame:nil];
}

/* frame: URL atual do iframe que navega (nil = quadro principal) */
- (WKNavigationAction *)_mosAction:(NSString *)url kind:(int)kind frame:(NSString *)frame {
    WKNavigationAction *a = [[[WKNavigationAction alloc] init] autorelease];
    NSURL *u = [NSURL URLWithString:url];
    a->_r = [(u ? [NSURLRequest requestWithURL:u] : [[[NSURLRequest alloc] init] autorelease]) retain];
    a->_t = (WKNavigationType)kind;
    a->_src = [wk_frame(self, frame ?: [_URL absoluteString], frame == nil) retain];
    a->_dst = [wk_frame(self, frame ?: url, frame == nil) retain];
    return a;
}

- (void)_mosDecide:(BOOL)allow seq:(int)seq url:(NSString *)url {
    if (seq != _reqSeq || _closed) return;
    _reqSeq++;
    if (_reqSubframe) {   /* iframe: o kernel carrega ou descarta; não mexe na navegação do quadro principal */
        if (wk_sys(MOS_WEB_DECIDE, _wid, allow ? 1 : 0, 0) == -MOS_EBUSY) { _reqSeq--; [self _mosAfterDialog:^{ [self _mosDecide:allow seq:seq url:url]; }]; }
        return;
    }
    NSURL *u = [NSURL URLWithString:url];
    id sh = u ? [_config urlSchemeHandlerForURLScheme:[u scheme]] : nil;
    if (allow && sh) {
        if (wk_sys(MOS_WEB_DECIDE, _wid, 0, 0) == -MOS_EBUSY) { _reqSeq--; [self _mosAfterDialog:^{ [self _mosDecide:allow seq:seq url:url]; }]; return; }
        [self _mosStartSchemeTask:sh request:[NSURLRequest requestWithURL:u]];
        return;
    }
    if (wk_sys(MOS_WEB_DECIDE, _wid, allow ? 1 : 0, 0) == -MOS_EBUSY) { _reqSeq--; [self _mosAfterDialog:^{ [self _mosDecide:allow seq:seq url:url]; }]; return; }
    if (!allow) { [_pendingNav release]; _pendingNav = nil; }
}

/* WKNavigationActionPolicyDownload: a navegação é cancelada e o pedido vira um WKDownload, entregue ao
 * webView:navigationAction:didBecomeDownload: (sem esse método o WebKit também não baixa) */
- (void)_mosBecomeDownload:(WKNavigationAction *)act {
    id d = _navigationDelegate;
    NSURLRequest *r = act.request;
    if (!r || ![d respondsToSelector:@selector(webView:navigationAction:didBecomeDownload:)]) return;
    WKDownload *dl = [self _mosDownload:r user:YES];
    [d webView:self navigationAction:act didBecomeDownload:dl];
}
- (void)_mosNavRequest:(mos_web_info_t *)I {
    int seq = ++_reqSeq;
    NSString *url = wk_cstr(I->req_url);
    _reqSubframe = I->req_subframe != 0;
    WKNavigationAction *act = [self _mosAction:url kind:I->req_kind frame:_reqSubframe ? wk_cstr(I->req_frame) : nil];
    id d = _navigationDelegate;
    __block BOOL called = NO;
    if (d && [d respondsToSelector:@selector(webView:decidePolicyForNavigationAction:preferences:decisionHandler:)]) {
        [d webView:self decidePolicyForNavigationAction:act preferences:[[_config.defaultWebpagePreferences copy] autorelease]
            decisionHandler:^(WKNavigationActionPolicy p, WKWebpagePreferences *pref) {
                if (called) return;
                called = YES;
                [self _mosDecide:p == WKNavigationActionPolicyAllow seq:seq url:url];
                if (p == WKNavigationActionPolicyDownload) [self _mosBecomeDownload:act];
            }];
    } else if (d && [d respondsToSelector:@selector(webView:decidePolicyForNavigationAction:decisionHandler:)]) {
        [d webView:self decidePolicyForNavigationAction:act decisionHandler:^(WKNavigationActionPolicy p) {
            if (called) return;
            called = YES;
            [self _mosDecide:p == WKNavigationActionPolicyAllow seq:seq url:url];
            if (p == WKNavigationActionPolicyDownload) [self _mosBecomeDownload:act];
        }];
    } else [self _mosLegacyDecide:act url:url seq:seq];   /* WebView: o policyDelegate do WebKit1; senão permite */
}

- (void)_mosNewWindow:(mos_web_info_t *)I {
    NSString *url = wk_cstr(I->newwin);
    if (![url length]) return;
    id u = _UIDelegate;
    if (u && [u respondsToSelector:@selector(webView:createWebViewWithConfiguration:forNavigationAction:windowFeatures:)]) {
        WKWebViewConfiguration *cfg = [[_config copy] autorelease];
        WKWebView *nw = [u webView:self createWebViewWithConfiguration:cfg forNavigationAction:[self _mosAction:url kind:0]
                    windowFeatures:[[[WKWindowFeatures alloc] init] autorelease]];
        NSURL *nu = [NSURL URLWithString:url];
        if (nw && nu) [nw loadRequest:[NSURLRequest requestWithURL:nu]];
    }
}

- (void)_mosHandleMessages {
    size_t cap = 4096;
    char *buf = malloc(cap);
    mos_web_msg_t *M = calloc(1, sizeof *M);
    if (!buf || !M) { free(buf); free(M); return; }
    for (;;) {
        M->body = (unsigned long long)(uintptr_t)buf;
        M->cap = (unsigned)cap;
        long r = wk_sys(MOS_WEB_TAKEMSG, _wid, (long)M, 0);
        if (r == -MOS_EINVAL && M->len > cap) {
            char *nb = realloc(buf, (size_t)M->len + 1);
            if (!nb) break;
            buf = nb;
            cap = (size_t)M->len + 1;
            continue;
        }
        if (r != 1) break;
        BOOL bad = NO;
        id body = wk_value(M->type, buf, M->len, &bad);
        NSString *name = wk_cstr(M->name);
        NSString *src = wk_cstr(M->url);
        if ([name isEqualToString:@"__mosAlert"]) { [self _mosAlert:body frame:src main:!M->subframe]; continue; }
        if ([name isEqualToString:@"__mosAsync"]) { [self _mosAsyncDone:body]; continue; }
        WKHandlerEntry *e = [_config.userContentController _entryNamed:name];
        if (!e) continue;
        NSString *replyId = nil;
        if (e->reply && [body isKindOfClass:[NSDictionary class]] && [body objectForKey:@"__mosReplyId"]) {
            replyId = [body objectForKey:@"__mosReplyId"];
            body = [body objectForKey:@"body"];
        }
        WKScriptMessage *m = [[WKScriptMessage alloc] init];
        m->_b = [body retain];
        m->_w = self;
        m->_f = [wk_frame(self, src, !M->subframe) retain];
        m->_n = [name copy];
        if (e->reply && [e->handler respondsToSelector:@selector(userContentController:didReceiveScriptMessage:replyHandler:)]) {
            NSString *rid = [[replyId copy] autorelease];
            [e->handler userContentController:_config.userContentController didReceiveScriptMessage:m replyHandler:^(id reply, NSString *err) {
                if (!rid) return;
                NSString *js = err ? [NSString stringWithFormat:@"(function(r){if(r){delete window.__mosReplies[%@];r.rej(new Error(%@));}})(window.__mosReplies&&window.__mosReplies[%@])",
                                         wk_js_literal(rid), wk_js_literal(err), wk_js_literal(rid)]
                                   : [NSString stringWithFormat:@"(function(r){if(r){delete window.__mosReplies[%@];r.res(%@);}})(window.__mosReplies&&window.__mosReplies[%@])",
                                         wk_js_literal(rid), wk_js_literal(reply), wk_js_literal(rid)];
                [self _mosEvalRaw:js];
            }];
        } else if ([e->handler respondsToSelector:@selector(userContentController:didReceiveScriptMessage:)])
            [e->handler userContentController:_config.userContentController didReceiveScriptMessage:m];
        [m release];
    }
    free(buf);
    free(M);
}

/* ---------------------------------------------------------------- diálogos que bloqueiam (MOS_WEB_EV_DIALOG) */
- (void)_mosAfterDialog:(void (^)(void))b {
    if (!_afterDialog) _afterDialog = [[NSMutableArray alloc] init];
    [_afterDialog addObject:[[b copy] autorelease]];
}
- (void)_mosRunAfterDialog {
    NSArray *run = [_afterDialog autorelease];
    _afterDialog = nil;
    for (void (^b)(void) in run) { if (_dlgOpen) [self _mosAfterDialog:b]; else b(); }
}
- (void)_mosDialogReply:(BOOL)ok text:(NSString *)text {
    if (!_dlgOpen || _closed) return;
    _dlgOpen = NO;
    mos_web_dialog_t D;
    memset(&D, 0, sizeof D);
    D.op = MOS_WEB_DLG_REPLY;
    D.ok = ok ? 1 : 0;
    const char *t = text ? [text UTF8String] : NULL;
    if (t) { D.text = (unsigned long long)(uintptr_t)t; D.text_len = (unsigned)strlen(t); }
    [self retain];
    wk_sys(MOS_WEB_DIALOG, _wid, (long)&D, 0);
    /* o script seguiu: eventos (inclusive outro diálogo ou o fim do EVAL) chegam no PUMP */
    [self _mosTick];
    [self release];
}
- (void)_mosDialog {
    if (_dlgOpen || _closed) return;
    char msg[4096], def[2048], frame[1024];
    mos_web_dialog_t D;
    memset(&D, 0, sizeof D);
    D.op = MOS_WEB_DLG_GET;
    D.msg = (unsigned long long)(uintptr_t)msg; D.msg_cap = sizeof msg;
    D.def = (unsigned long long)(uintptr_t)def; D.def_cap = sizeof def;
    D.frame_url = (unsigned long long)(uintptr_t)frame; D.frame_cap = sizeof frame;
    if (wk_sys(MOS_WEB_DIALOG, _wid, (long)&D, 0) != 0) return;
    _dlgOpen = YES;
    NSString *m = wk_cstr(msg), *dt = D.has_default ? wk_cstr(def) : nil;
    WKFrameInfo *fi = wk_frame(self, wk_cstr(frame), !D.subframe);
    id u = _UIDelegate;
    __block BOOL answered = NO;
    if (D.kind == MOS_WEB_DLG_ALERT) {
        if ([u respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:completionHandler:)])
            [u webView:self runJavaScriptAlertPanelWithMessage:m initiatedByFrame:fi completionHandler:^{ if (!answered) { answered = YES; [self _mosDialogReply:YES text:nil]; } }];
        else if ([u respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:)]) {
            [(id<WKMOSLegacyUIDelegate>)u webView:self runJavaScriptAlertPanelWithMessage:m initiatedByFrame:fi];
            [self _mosDialogReply:YES text:nil];
        } else [self _mosDialogReply:YES text:nil];
    } else if (D.kind == MOS_WEB_DLG_CONFIRM) {
        if ([u respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:completionHandler:)])
            [u webView:self runJavaScriptConfirmPanelWithMessage:m initiatedByFrame:fi completionHandler:^(BOOL r) { if (!answered) { answered = YES; [self _mosDialogReply:r text:nil]; } }];
        else if ([u respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:)]) {
            BOOL r = [(id<WKMOSLegacyUIDelegate>)u webView:self runJavaScriptConfirmPanelWithMessage:m initiatedByFrame:fi];
            [self _mosDialogReply:r text:nil];
        } else [self _mosDialogReply:NO text:nil];       /* sem WKUIDelegate o WebKit devolve false */
    } else {
        if ([u respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:completionHandler:)])
            [u webView:self runJavaScriptTextInputPanelWithPrompt:m defaultText:dt initiatedByFrame:fi completionHandler:^(NSString *r) { if (!answered) { answered = YES; [self _mosDialogReply:r != nil text:r]; } }];
        else if ([u respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:)]) {
            NSString *r = [(id<WKMOSLegacyUIDelegate>)u webView:self runJavaScriptTextInputPanelWithPrompt:m defaultText:dt initiatedByFrame:fi];
            [self _mosDialogReply:r != nil text:r];
        } else [self _mosDialogReply:NO text:nil];       /* sem WKUIDelegate: null */
    }
}
/* o EVAL que abriu o diálogo terminou: entrega ao completion que esperava (ordem de chegada) */
- (void)_mosEvalDone {
    size_t cap = 64 * 1024;
    char *buf = malloc(cap);
    if (!buf) return;
    mos_web_eval_t E = {0, (unsigned long long)(uintptr_t)buf, 0, (unsigned)cap, 0, 0};
    if (wk_sys(MOS_WEB_EVALDONE, _wid, (long)&E, 0) < 0) { free(buf); return; }
    NSError *e = nil;
    id v = [self _mosEvalValue:&E buf:buf error:&e];
    id h = [_evalWaiting count] ? [[[_evalWaiting objectAtIndex:0] retain] autorelease] : nil;
    if ([_evalWaiting count]) [_evalWaiting removeObjectAtIndex:0];
    if (h && h != (id)[NSNull null]) ((void (^)(id, NSError *))h)(v, e);
    _syncEvalDone = YES;
    [_syncEvalValue release];
    _syncEvalValue = [v retain];
}

- (void)_mosAlert:(id)body frame:(NSString *)src main:(BOOL)main {
    if (![body isKindOfClass:[NSDictionary class]]) return;
    NSString *kind = [body objectForKey:@"kind"], *msg = [body objectForKey:@"message"];
    if (![msg isKindOfClass:[NSString class]]) msg = @"";
    id u = _UIDelegate;
    WKFrameInfo *fi = wk_frame(self, src, main);
    if ([kind isEqualToString:@"alert"] && [u respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:completionHandler:)])
        [u webView:self runJavaScriptAlertPanelWithMessage:msg initiatedByFrame:fi completionHandler:^{}];
    else if ([kind isEqualToString:@"confirm"] && [u respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:completionHandler:)])
        [u webView:self runJavaScriptConfirmPanelWithMessage:msg initiatedByFrame:fi completionHandler:^(BOOL r) {}];
    else if ([kind isEqualToString:@"prompt"] && [u respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:completionHandler:)]) {
        id dt = [body objectForKey:@"defaultText"];
        [u webView:self runJavaScriptTextInputPanelWithPrompt:msg defaultText:[dt isKindOfClass:[NSString class]] ? dt : nil
            initiatedByFrame:fi completionHandler:^(NSString *r) {}];
    } else if ([kind isEqualToString:@"close"] && [u respondsToSelector:@selector(webViewDidClose:)]) [u webViewDidClose:self];
}

- (NSError *)_mosNavError:(mos_web_info_t *)I {
    NSString *url = wk_cstr(I->req_url[0] ? I->req_url : I->url);
    NSInteger code = I->error_code ? I->error_code : -1;
    NSString *msg = wk_cstr(I->error);
    NSDictionary *extra = [NSDictionary dictionaryWithObjectsAndKeys:url, @"NSErrorFailingURLStringKey", url, @"NSURLErrorFailingURLStringErrorKey",
                           [NSURL URLWithString:url] ?: (id)url, @"NSErrorFailingURLKey", nil];
    return wk_error(code == -1 ? WKErrorDomain : NSURLErrorDomainWK, code == -1 ? WKErrorUnknown : code, msg, extra);
}

/* ganchos que a WebView legada sobrescreve */
- (void)_mosDidStart {}
- (void)_mosDidCommit {}
- (void)_mosDidFinish {}
- (void)_mosDidFail:(NSError *)e provisional:(BOOL)prov {}
- (void)_mosTitleChanged {}

- (void)_mosTick {
    if (_wid <= 0 || _closed) return;
    /* completions adiados primeiro (como o WebKit, nunca dentro da chamada que os pediu) */
    if (_npending) {
        int n = _npending;
        void *run[WK_MAXPENDING];
        memcpy(run, _pending, sizeof(void *) * (size_t)n);
        _npending = 0;
        [self retain];
        for (int i = 0; i < n; i++) { ((void (^)(void))run[i])(); _Block_release(run[i]); }
        [self release];
    }
    long ev = wk_sys(MOS_WEB_PUMP, _wid, 0, 0);
    if (ev <= 0) return;
    [self retain];
    mos_web_info_t *I = calloc(1, sizeof *I);
    if (!I) { [self release]; return; }
    wk_sys(MOS_WEB_INFO, _wid, (long)I, 0);
    id d = _navigationDelegate;
    if (ev & MOS_WEB_EV_START) {
        [_nav release];
        _nav = _pendingNav ? _pendingNav : [[WKNavigation alloc] init];
        _pendingNav = nil;
        _committed = NO;
        if (!_loading) { [self willChangeValueForKey:@"loading"]; _loading = YES; [self didChangeValueForKey:@"loading"]; }
        if ([d respondsToSelector:@selector(webView:didStartProvisionalNavigation:)]) [d webView:self didStartProvisionalNavigation:_nav];
        [self _mosDidStart];
    }
    if ((ev & MOS_WEB_EV_REDIRECT) && [d respondsToSelector:@selector(webView:didReceiveServerRedirectForProvisionalNavigation:)])
        [d webView:self didReceiveServerRedirectForProvisionalNavigation:_nav];
    if (ev & MOS_WEB_EV_COMMIT) {
        _committed = YES;
        if ([d respondsToSelector:@selector(webView:decidePolicyForNavigationResponse:decisionHandler:)]) {
            WKNavigationResponse *nr = [[[WKNavigationResponse alloc] init] autorelease];
            NSURL *u = [NSURL URLWithString:wk_cstr(I->url)];
            nr->_resp = [[NSHTTPURLResponse alloc] initWithURL:u statusCode:I->http_status ?: 200 HTTPVersion:@"HTTP/1.1"
                                                  headerFields:[NSDictionary dictionaryWithObject:wk_cstr(I->mime) forKey:@"Content-Type"]];
            __block int cancel = -1;
            [d webView:self decidePolicyForNavigationResponse:nr decisionHandler:^(WKNavigationResponsePolicy p) { if (cancel < 0) cancel = p != WKNavigationResponsePolicyAllow; }];
            /* o documento já chegou: "cancelar" volta ao anterior, o mais perto do WebKit que dá depois do commit */
            if (cancel == 1) { if (I->can_back) [self goBack]; else [self loadHTMLString:@"" baseURL:nil]; }
        }
        if ([d respondsToSelector:@selector(webView:didCommitNavigation:)]) [d webView:self didCommitNavigation:_nav];
        [self _mosDidCommit];
    }
    [self _mosRefreshInfo:I events:ev];
    if (ev & MOS_WEB_EV_MSG) [self _mosHandleMessages];
    if (ev & MOS_WEB_EV_EVALDONE) [self _mosEvalDone];
    if (ev & MOS_WEB_EV_DIALOG) [self _mosDialog];
    if (!_dlgOpen && [_afterDialog count]) [self _mosRunAfterDialog];
    if (ev & MOS_WEB_EV_NAVREQ) [self _mosNavRequest:I];
    if (ev & MOS_WEB_EV_NEWWIN) [self _mosNewWindow:I];
    if (ev & MOS_WEB_EV_FAIL) {
        NSError *e = [self _mosNavError:I];
        BOOL prov = !_committed;
        if (_loading) { [self willChangeValueForKey:@"loading"]; _loading = NO; [self didChangeValueForKey:@"loading"]; }
        if (prov && [d respondsToSelector:@selector(webView:didFailProvisionalNavigation:withError:)]) [d webView:self didFailProvisionalNavigation:_nav withError:e];
        else if (!prov && [d respondsToSelector:@selector(webView:didFailNavigation:withError:)]) [d webView:self didFailNavigation:_nav withError:e];
        [self _mosDidFail:e provisional:prov];
    }
    if (ev & MOS_WEB_EV_FINISH) {
        if (_loading) { [self willChangeValueForKey:@"loading"]; _loading = NO; [self didChangeValueForKey:@"loading"]; }
        if ([d respondsToSelector:@selector(webView:didFinishNavigation:)]) [d webView:self didFinishNavigation:_nav];
        [self _mosDidFinish];
    }
    if (ev & MOS_WEB_EV_DIRTY) [self setNeedsDisplay:YES];
    free(I);
    [self release];
}

/* ---------------------------------------------------------------- carregar */
- (WKNavigation *)_mosBeginNav {
    [_pendingNav release];
    _pendingNav = [[WKNavigation alloc] init];
    return _pendingNav;
}
/* pergunta ao navigationDelegate (ou ao policyDelegate da WebView legada) sobre uma navegação que o framework faz
 * sozinho, sem o kernel: loadHTMLString/loadData e esquemas próprios; then roda com a decisão */
- (void)_mosAskPolicy:(NSString *)url kind:(int)kind then:(void (^)(BOOL))then {
    int seq = ++_reqSeq;
    void (^go)(BOOL) = [[then copy] autorelease];
    __block BOOL called = NO;
    void (^decide)(BOOL) = ^(BOOL allow) {
        if (called || seq != _reqSeq || _closed) return;
        called = YES;
        _reqSeq++;
        if (!allow) { [_pendingNav release]; _pendingNav = nil; }
        go(allow);
    };
    WKNavigationAction *act = [self _mosAction:url kind:kind];
    id d = _navigationDelegate;
    if ([d respondsToSelector:@selector(webView:decidePolicyForNavigationAction:preferences:decisionHandler:)])
        [d webView:self decidePolicyForNavigationAction:act preferences:[[_config.defaultWebpagePreferences copy] autorelease]
            decisionHandler:^(WKNavigationActionPolicy p, WKWebpagePreferences *pref) { decide(p == WKNavigationActionPolicyAllow); }];
    else if ([d respondsToSelector:@selector(webView:decidePolicyForNavigationAction:decisionHandler:)])
        [d webView:self decidePolicyForNavigationAction:act decisionHandler:^(WKNavigationActionPolicy p) { decide(p == WKNavigationActionPolicyAllow); }];
    else decide(YES);
}

- (WKNavigation *)loadRequest:(NSURLRequest *)request {
    NSURL *u = [request URL];
    NSString *s = [u absoluteString];
    if (!s) return nil;
    WKNavigation *n = [self _mosBeginNav];
    id sh = [_config urlSchemeHandlerForURLScheme:[u scheme]];
    if (sh) {
        /* esquema próprio: o pedido também passa pela política (WKNavigationTypeOther) */
        NSURLRequest *rq = [[request copy] autorelease];
        [self _mosAskPolicy:s kind:WKNavigationTypeOther then:^(BOOL allow) { if (allow) [self _mosStartSchemeTask:sh request:rq]; }];
        return n;
    }
    mos_web_load_t L;
    memset(&L, 0, sizeof L);
    const char *us = [s UTF8String];
    L.url = (unsigned long long)(uintptr_t)us;
    NSData *body = [request HTTPBody];
    NSString *method = [request HTTPMethod];
    if (body && [[method uppercaseString] isEqualToString:@"POST"]) {
        L.post = (unsigned long long)(uintptr_t)[body bytes];
        L.post_len = [body length];
        NSString *ct = [request valueForHTTPHeaderField:@"Content-Type"];
        if (ct) strncpy(L.content_type, [ct UTF8String], sizeof L.content_type - 1);
    }
    if (wk_sys(MOS_WEB_LOAD, _wid, (long)&L, 0) == -MOS_EBUSY) {
        NSURLRequest *rq = [request copy];
        [self _mosAfterDialog:^{ [self loadRequest:rq]; [rq release]; }];
    }
    return n;
}
/* conteúdo direto (loadHTMLString/loadData): pergunta à política como o WebKit e depois entrega ao motor */
- (WKNavigation *)_mosLoadContent:(NSData *)data mime:(NSString *)mime base:(NSURL *)base {
    WKNavigation *n = [self _mosBeginNav];
    NSString *url = [base absoluteString] ?: @"about:blank";
    NSData *keep = [[data copy] autorelease];
    NSURL *b = [[base copy] autorelease];
    NSString *m = [[mime copy] autorelease];
    [self _mosAskPolicy:url kind:WKNavigationTypeOther then:^(BOOL allow) {
        if (!allow) return;
        WKNavigation *cur = [_pendingNav retain];
        [self _mosLoadBytes:[keep bytes] length:[keep length] mime:m base:b];
        if (cur) { [_pendingNav release]; _pendingNav = cur; }
    }];
    return n;
}
- (WKNavigation *)_mosLoadBytes:(const void *)bytes length:(size_t)len mime:(NSString *)mime base:(NSURL *)base {
    if (!_pendingNav) [self _mosBeginNav];
    WKNavigation *n = _pendingNav;
    mos_web_load_t L;
    memset(&L, 0, sizeof L);
    static const char empty[1] = {0};
    L.html = (unsigned long long)(uintptr_t)(bytes ? bytes : empty);
    L.html_len = len;
    NSString *bs = [base absoluteString];
    L.base = bs ? (unsigned long long)(uintptr_t)[bs UTF8String] : 0;
    if (mime) strncpy(L.mime, [mime UTF8String], sizeof L.mime - 1);
    if (wk_sys(MOS_WEB_LOAD, _wid, (long)&L, 0) == -MOS_EBUSY) {
        NSData *dt = [[NSData alloc] initWithBytes:bytes ? bytes : empty length:len];
        NSString *mm = [mime copy];
        NSURL *bu = [base copy];
        [self _mosAfterDialog:^{ [self _mosLoadBytes:[dt bytes] length:[dt length] mime:mm base:bu]; [dt release]; [mm release]; [bu release]; }];
    }
    return n;
}
- (WKNavigation *)loadHTMLString:(NSString *)html baseURL:(NSURL *)baseURL {
    return [self _mosLoadContent:[html ?: @"" dataUsingEncoding:NSUTF8StringEncoding] mime:@"text/html;charset=utf-8" base:baseURL];
}
- (WKNavigation *)loadData:(NSData *)data MIMEType:(NSString *)mime characterEncodingName:(NSString *)enc baseURL:(NSURL *)baseURL {
    NSString *m = mime ?: @"text/html";
    if (enc && [enc length]) m = [NSString stringWithFormat:@"%@;charset=%@", m, enc];
    return [self _mosLoadContent:data ?: [NSData data] mime:m base:baseURL];
}
- (WKNavigation *)loadFileURL:(NSURL *)url allowingReadAccessToURL:(NSURL *)dir { return [self loadRequest:[NSURLRequest requestWithURL:url]]; }
- (WKNavigation *)loadFileRequest:(NSURLRequest *)r allowingReadAccessToURL:(NSURL *)dir { return [self loadRequest:r]; }
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)r responseHTMLString:(NSString *)html { return [self loadHTMLString:html baseURL:[r URL]]; }
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)r response:(NSURLResponse *)resp responseData:(NSData *)data {
    return [self loadData:data MIMEType:[resp MIMEType] characterEncodingName:[resp textEncodingName] baseURL:[r URL]];
}
- (void)_mosGo:(int)g { if (wk_sys(MOS_WEB_GO, _wid, g, 0) == -MOS_EBUSY) [self _mosAfterDialog:^{ wk_sys(MOS_WEB_GO, _wid, g, 0); }]; }
- (WKNavigation *)reload { WKNavigation *n = [self _mosBeginNav]; [self _mosGo:MOS_WEB_GO_RELOAD]; return n; }
- (WKNavigation *)reloadFromOrigin { return [self reload]; }
- (void)stopLoading { [self _mosGo:MOS_WEB_GO_STOP]; for (WKMOSSchemeTask *t in _schemeTasks) [self _mosStopTask:t]; }
- (WKNavigation *)goBack { if (!_canBack) return nil; WKNavigation *n = [self _mosBeginNav]; [self _mosGo:MOS_WEB_GO_BACK]; return n; }
- (WKNavigation *)goForward { if (!_canForward) return nil; WKNavigation *n = [self _mosBeginNav]; [self _mosGo:MOS_WEB_GO_FORWARD]; return n; }
- (void)_mosGoRelative:(int)rel {
    for (; rel < 0; rel++) [self _mosGo:MOS_WEB_GO_BACK];
    for (; rel > 0; rel--) [self _mosGo:MOS_WEB_GO_FORWARD];
}
- (WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item {
    if (!item || !item->_rel) return nil;
    int rel = item->_rel;
    WKNavigation *n = [self _mosBeginNav];
    id d = _navigationDelegate;
    if ([d respondsToSelector:@selector(webView:shouldGoToBackForwardListItem:willUseInstantBack:completionHandler:)]) {
        __block BOOL called = NO;
        /* instant back não existe neste motor: o terceiro argumento é NO */
        [d webView:self shouldGoToBackForwardListItem:item willUseInstantBack:NO completionHandler:^(BOOL allow) {
            if (called || _closed) return;
            called = YES;
            if (!allow) { [_pendingNav autorelease]; _pendingNav = nil; return; }
            [self _mosGoRelative:rel];
        }];
        return n;
    }
    [self _mosGoRelative:rel];
    return n;
}
- (IBAction)goBack:(id)s { [self goBack]; }
- (IBAction)goForward:(id)s { [self goForward]; }
- (IBAction)reload:(id)s { [self reload]; }
- (IBAction)reloadFromOrigin:(id)s { [self reload]; }
- (IBAction)stopLoading:(id)s { [self stopLoading]; }

/* ---------------------------------------------------------------- estado */
- (NSString *)title { return _title; }
- (NSURL *)URL { return _URL; }
- (BOOL)isLoading { return _loading; }
- (double)estimatedProgress { return _progress; }
- (BOOL)canGoBack { return _canBack; }
- (BOOL)canGoForward { return _canForward; }
- (BOOL)hasOnlySecureContent { return _secure; }
- (void *)serverTrust { return NULL; }
- (WKBackForwardList *)backForwardList { return _bfl; }
- (NSColor *)themeColor { return nil; }
- (NSInteger)cameraCaptureState { return 0; }
- (NSInteger)microphoneCaptureState { return 0; }
- (BOOL)isWritingToolsActive { return NO; }
- (double)pageZoom { return _pageZoom; }
- (void)setPageZoom:(double)z { if (z <= 0) return; _pageZoom = z; wk_sys(MOS_WEB_ZOOM, _wid, (long)(z * _magnification * 1000), 0); [self setNeedsDisplay:YES]; }
- (double)magnification { return _magnification; }
- (void)setMagnification:(double)m { if (m <= 0) return; _magnification = m; wk_sys(MOS_WEB_ZOOM, _wid, (long)(m * _pageZoom * 1000), 0); [self setNeedsDisplay:YES]; }
- (void)setMagnification:(double)m centeredAtPoint:(NSPoint)p { [self setMagnification:m]; }
- (BOOL)drawsBackground { return _drawsBackground; }
- (void)setDrawsBackground:(BOOL)b { _drawsBackground = b; [self _mosApplyOptions]; [self setNeedsDisplay:YES]; }
- (void)_setDrawsBackground:(BOOL)b { [self setDrawsBackground:b]; }
- (void)setValue:(id)v forUndefinedKey:(NSString *)k {}
- (id)valueForUndefinedKey:(NSString *)k { return nil; }
- (NSString *)_mosUserAgent { return _customUserAgent ?: @"Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko)"; }

/* ---------------------------------------------------------------- JavaScript */
- (void)_mosEvalRaw:(NSString *)js {
    const char *s = [js UTF8String];
    char tmp[256];
    mos_web_eval_t E = {(unsigned long long)(uintptr_t)s, (unsigned long long)(uintptr_t)tmp, (unsigned)strlen(s), sizeof tmp, 0, 0};
    wk_sys(MOS_WEB_EVAL, _wid, (long)&E, 0);
    if (E.len > sizeof tmp) { char *big = malloc(E.len); if (big) { wk_sys(MOS_WEB_RESULT, _wid, (long)big, E.len); free(big); } }
    [self setNeedsDisplay:YES];
}

/* avalia agora e devolve (resultado, erro) já convertidos */
- (id)_mosEval:(NSString *)js error:(NSError **)err {
    if (err) *err = nil;
    const char *s = [js ?: @"" UTF8String];
    size_t cap = 64 * 1024;
    char *buf = malloc(cap);
    if (!buf) { if (err) *err = wk_error(WKErrorDomain, WKErrorUnknown, @"sem memória", nil); return nil; }
    mos_web_eval_t E = {(unsigned long long)(uintptr_t)s, (unsigned long long)(uintptr_t)buf, (unsigned)strlen(s), (unsigned)cap, 0, 0};
    long r = wk_sys(MOS_WEB_EVAL, _wid, (long)&E, 0);
    _lastEvalRet = r;
    if (r == -MOS_EINPROGRESS || r == -MOS_EBUSY) { free(buf); return nil; }   /* parou num diálogo, ou outro está aberto */
    if (r < 0) { free(buf); if (err) *err = wk_error(WKErrorDomain, WKErrorWebViewInvalidated, @"a vista não existe mais", nil); return nil; }
    return [self _mosEvalValue:&E buf:buf error:err];
}

/* converte o resultado de MOS_WEB_EVAL/EVALDONE (libera buf) */
- (id)_mosEvalValue:(mos_web_eval_t *)Ep buf:(char *)buf error:(NSError **)err {
    mos_web_eval_t E = *Ep;
    size_t cap = E.cap;
    if (E.len > cap) {
        char *nb = realloc(buf, E.len);
        if (!nb) { free(buf); return nil; }
        buf = nb;
        wk_sys(MOS_WEB_RESULT, _wid, (long)buf, E.len);
    }
    id v = nil;
    if (E.type == MOS_WEB_T_EXCEPTION) {
        NSString *m = wk_str(buf, E.len);
        if (err) *err = wk_error(WKErrorDomain, WKErrorJavaScriptExceptionOccurred, @"A JavaScript exception occurred",
                                 [NSDictionary dictionaryWithObjectsAndKeys:m, WKJavaScriptExceptionMessageErrorKey,
                                  [NSNumber numberWithInt:0], WKJavaScriptExceptionLineNumberErrorKey,
                                  [_URL absoluteString] ?: @"", WKJavaScriptExceptionSourceURLErrorKey, nil]);
    } else {
        BOOL bad = NO;
        v = wk_value(E.type, buf, E.len, &bad);
        if (bad && err) *err = wk_error(WKErrorDomain, WKErrorJavaScriptResultTypeIsUnsupported, @"JavaScript execution returned a result of an unsupported type", nil);
    }
    free(buf);
    [self setNeedsDisplay:YES];
    return v;
}

- (void)evaluateJavaScript:(NSString *)js completionHandler:(void (^)(id, NSError *))handler {
    NSError *e = nil;
    id v = [self _mosEval:js error:&e];
    if (_lastEvalRet == -MOS_EBUSY) {           /* diálogo aberto: roda depois que ele fechar */
        NSString *j = [js copy];
        void (^h)(id, NSError *) = [handler copy];
        [self _mosAfterDialog:^{ [self evaluateJavaScript:j completionHandler:h]; [j release]; [h release]; }];
        return;
    }
    if (_lastEvalRet == -MOS_EINPROGRESS) {     /* este script abriu o diálogo: o resultado chega com EV_EVALDONE */
        if (!_evalWaiting) _evalWaiting = [[NSMutableArray alloc] init];
        id h = handler ? [[handler copy] autorelease] : (id)[NSNull null];
        [_evalWaiting addObject:h];
        return;
    }
    if (!handler) return;
    [v retain];
    [e retain];
    [self _mosDefer:^{ handler(v, e); [v release]; [e release]; }];
}
- (void)evaluateJavaScript:(NSString *)js inFrame:(WKFrameInfo *)f inContentWorld:(WKContentWorld *)w completionHandler:(void (^)(id, NSError *))h {
    [self evaluateJavaScript:js completionHandler:h];
}
- (void)callAsyncJavaScript:(NSString *)body arguments:(NSDictionary *)args inFrame:(WKFrameInfo *)f inContentWorld:(WKContentWorld *)w
          completionHandler:(void (^)(id, NSError *))handler {
    NSMutableString *names = [NSMutableString string], *vals = [NSMutableString string];
    for (NSString *k in args) {
        if ([names length]) { [names appendString:@","]; [vals appendString:@","]; }
        [names appendString:k];
        [vals appendString:wk_js_literal([args objectForKey:k])];
    }
    int aid = ++_asyncSeq;
    if (handler) [_asyncHandlers setObject:[[handler copy] autorelease] forKey:[NSNumber numberWithInt:aid]];
    NSString *js = [NSString stringWithFormat:
        @"(function(){var h=window.webkit.messageHandlers.__mosAsync;try{Promise.resolve((async function(%@){%@\n})(%@)).then("
         "function(v){var t=typeof v;h.postMessage({id:%d,ok:true,undef:t==='undefined',v:(t==='function'||t==='symbol')?null:v,bad:(t==='function'||t==='symbol')});},"
         "function(e){h.postMessage({id:%d,ok:false,e:String(e&&e.message||e)});});}catch(e){h.postMessage({id:%d,ok:false,e:String(e&&e.message||e)});}})()",
        names, body ?: @"", vals, aid, aid, aid];
    NSError *e = nil;
    [self _mosEval:js error:&e];
    if (_lastEvalRet == -MOS_EBUSY) {             /* diálogo aberto: roda depois */
        [_asyncHandlers removeObjectForKey:[NSNumber numberWithInt:aid]];
        NSString *b2 = [body copy]; NSDictionary *a2 = [args copy];
        void (^h2)(id, NSError *) = [handler copy];
        [self _mosAfterDialog:^{ [self callAsyncJavaScript:b2 arguments:a2 inFrame:f inContentWorld:w completionHandler:h2]; [b2 release]; [a2 release]; [h2 release]; }];
        return;
    }
    if (e) {
        void (^hb)(id, NSError *) = [_asyncHandlers objectForKey:[NSNumber numberWithInt:aid]];
        if (hb) { [[hb retain] autorelease]; [_asyncHandlers removeObjectForKey:[NSNumber numberWithInt:aid]]; [e retain]; [self _mosDefer:^{ hb(nil, e); [e release]; }]; }
    }
}
- (void)_mosAsyncDone:(id)body {
    if (![body isKindOfClass:[NSDictionary class]]) return;
    NSNumber *aid = [body objectForKey:@"id"];
    void (^h)(id, NSError *) = aid ? [_asyncHandlers objectForKey:aid] : nil;
    if (!h) return;
    [[h retain] autorelease];
    [_asyncHandlers removeObjectForKey:aid];
    if ([[body objectForKey:@"ok"] boolValue]) {
        if ([[body objectForKey:@"bad"] boolValue]) h(nil, wk_error(WKErrorDomain, WKErrorJavaScriptResultTypeIsUnsupported, @"JavaScript execution returned a result of an unsupported type", nil));
        else if ([[body objectForKey:@"undef"] boolValue]) h(nil, nil);
        else h([body objectForKey:@"v"], nil);
    } else {
        NSString *m = [body objectForKey:@"e"];
        h(nil, wk_error(WKErrorDomain, WKErrorJavaScriptExceptionOccurred, @"A JavaScript exception occurred",
                        [NSDictionary dictionaryWithObject:m ?: @"" forKey:WKJavaScriptExceptionMessageErrorKey]));
    }
}

/* ---------------------------------------------------------------- busca, texto, imagem */
- (void)findString:(NSString *)s withConfiguration:(WKFindConfiguration *)c completionHandler:(void (^)(WKFindResult *))h {
    WKFindResult *r = [[[WKFindResult alloc] init] autorelease];
    r->_found = s && wk_sys(MOS_WEB_FIND, _wid, (long)[s UTF8String], 0) == 1;
    [self setNeedsDisplay:YES];
    if (h) { [r retain]; [self _mosDefer:^{ h(r); [r release]; }]; }
}
- (NSString *)_mosPageText {
    long n = wk_sys(MOS_WEB_TEXT, _wid, 0, 0);
    if (n <= 0) return @"";
    char *b = malloc((size_t)n);
    if (!b) return @"";
    long m = wk_sys(MOS_WEB_TEXT, _wid, (long)b, n);
    NSString *s = m > 0 ? wk_str(b, (size_t)(m < n ? m : n)) : @"";
    free(b);
    return s;
}
- (void)takeSnapshotWithConfiguration:(WKSnapshotConfiguration *)cfg completionHandler:(void (^)(NSImage *, NSError *))h {
    if (!h) return;
    NSImage *img = nil;
    if ([self _mosPaint]) {
        size_t n = (size_t)_sw * _sh * 4;
        void *copy = malloc(n);
        if (copy) {
            memcpy(copy, _buf, n);
            void *prov = CGDataProviderCreateWithData(NULL, copy, n, NULL);
            void *cs = CGColorSpaceCreateDeviceRGB();
            /* kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little: BGRA na memória, como o buffer do motor */
            void *cg = CGImageCreate((size_t)_sw, (size_t)_sh, 8, 32, (size_t)_sw * 4, cs, 2 | (2 << 12), prov, NULL, false, 0);
            CGColorSpaceRelease(cs);
            CGDataProviderRelease(prov);
            if (cg) {
                Class ic = NSClassFromString(@"NSImage");
                id im = [ic alloc];
                if ([im respondsToSelector:@selector(initWithCGImage:size:)])
                    img = [[im initWithCGImage:cg size:NSMakeSize(_sw, _sh)] autorelease];
                else [im release];
            }
        }
    }
    NSError *e = img ? nil : wk_error(WKErrorDomain, WKErrorUnknown, @"O instantâneo não pôde ser criado", nil);
    [img retain];
    [e retain];
    [self _mosDefer:^{ h(img, e); [img release]; [e release]; }];
}
/* PDF de uma página com a pintura do motor (imagem, não texto vetorial): sem retângulo (CGRectNull), a página inteira,
 * pintada com a vista do motor do tamanho do documento (até 16384 pt de altura) e depois devolvida ao tamanho da
 * vista; com retângulo, o recorte da área visível, nas coordenadas da vista */
- (NSData *)_mosPDF:(WKPDFConfiguration *)cfg {
    NSRect r = cfg ? cfg.rect : NSMakeRect(__builtin_inf(), __builtin_inf(), 0, 0);
    BOOL whole = !(r.origin.x == r.origin.x && r.origin.x < 1e300 && r.origin.y < 1e300) || r.size.width <= 0 || r.size.height <= 0;
    int vw = _sw, vh = _sh;
    if (vw <= 0 || vh <= 0 || _wid <= 0) return nil;
    int pw = vw, ph = vh;
    BOOL resized = NO;
    if (whole) {
        id dim = [self _mosEval:@"(function(){var e=document.documentElement,b=document.body;"
                                 "return [Math.max(e?e.scrollHeight:0,b?b.scrollHeight:0,innerHeight|0),scrollY|0];})()" error:NULL];
        int full = [dim isKindOfClass:[NSArray class]] && [dim count] == 2 ? [[dim objectAtIndex:0] intValue] : vh;
        int sy = [dim isKindOfClass:[NSArray class]] && [dim count] == 2 ? [[dim objectAtIndex:1] intValue] : 0;
        if (full > 16384) full = 16384;
        if (full > vh) {
            ph = full;
            _sh = ph;
            wk_sys(MOS_WEB_SIZE, _wid, pw, ph);
            wk_sys(MOS_WEB_SCROLL, _wid, 0, 0);
            resized = YES;
        }
        if (![self _mosPaint]) ph = 0;
        if (resized) {
            _sh = vh;
            wk_sys(MOS_WEB_SIZE, _wid, vw, vh);
            wk_sys(MOS_WEB_SCROLL, _wid, sy, 0);
        }
    } else if (![self _mosPaint]) ph = 0;
    if (ph <= 0) { if (resized) [self setNeedsDisplay:YES]; return nil; }
    /* recorte (só com retângulo): em pixels do buffer, origem no alto */
    int x0 = 0, y0 = 0, cw = pw, ch = ph;
    if (!whole) {
        x0 = (int)r.origin.x; y0 = (int)r.origin.y; cw = (int)(r.size.width + 0.5); ch = (int)(r.size.height + 0.5);
        if (x0 < 0) { cw += x0; x0 = 0; }
        if (y0 < 0) { ch += y0; y0 = 0; }
        if (x0 + cw > pw) cw = pw - x0;
        if (y0 + ch > ph) ch = ph - y0;
        if (cw <= 0 || ch <= 0) return nil;
    }
    size_t n = (size_t)cw * ch * 4;
    unsigned char *px = malloc(n);
    if (!px) return nil;
    for (int y = 0; y < ch; y++) memcpy(px + (size_t)y * cw * 4, (unsigned char *)_buf + ((size_t)(y0 + y) * pw + x0) * 4, (size_t)cw * 4);
    if (resized) [self setNeedsDisplay:YES];
    void *prov = CGDataProviderCreateWithData(NULL, px, n, NULL);
    void *cs = CGColorSpaceCreateDeviceRGB();
    void *img = CGImageCreate((size_t)cw, (size_t)ch, 8, 32, (size_t)cw * 4, cs, 2 | (2 << 12), prov, NULL, false, 0);
    CGColorSpaceRelease(cs);
    CGDataProviderRelease(prov);
    NSData *out = nil;
    if (img) {
        void *data = CFDataCreateMutable(NULL, 0);
        void *cons = data ? CGDataConsumerCreateWithCFData(data) : NULL;
        NSRect box = NSMakeRect(0, 0, cw, ch);
        void *pdf = cons ? CGPDFContextCreate(cons, &box, NULL) : NULL;
        if (pdf) {
            CGPDFContextBeginPage(pdf, NULL);
            if (!(cfg && cfg.allowTransparentBackground)) { CGContextSetRGBFillColor(pdf, 1, 1, 1, 1); CGContextFillRect(pdf, box); }
            CGContextDrawImage(pdf, box, img);
            CGPDFContextEndPage(pdf);
            CGPDFContextClose(pdf);
            CGContextRelease(pdf);
            out = [[(NSData *)data copy] autorelease];
        }
        if (cons) CGDataConsumerRelease(cons);
        if (data) [(id)data release];
        CGImageRelease(img);
    }
    free(px);
    return out;
}
- (void)createPDFWithConfiguration:(WKPDFConfiguration *)c completionHandler:(void (^)(NSData *, NSError *))h {
    if (!h) return;
    NSData *d = [[self _mosPDF:c] retain];
    NSError *e = d ? nil : [wk_error(WKErrorDomain, WKErrorUnknown, @"O PDF não pôde ser criado (vista sem conteúdo pintado)", nil) retain];
    [self _mosDefer:^{ h(d, e); [d release]; [e release]; }];
}
/* WebArchive do documento atual: o HTML serializado do DOM (com o estado que os scripts deixaram) como recurso
 * principal. Os sub-recursos (imagens, folhas) não entram: o motor não expõe os bytes que baixou */
- (void)createWebArchiveDataWithCompletionHandler:(void (^)(NSData *, NSError *))h {
    if (!h) return;
    NSError *err = nil;
    id html = [self _mosEval:@"(function(){var d=document,t=d.doctype,s='';"
                              "if(t&&t.name)s='<!DOCTYPE '+t.name+(t.publicId?' PUBLIC \"'+t.publicId+'\"':'')+(t.systemId?' \"'+t.systemId+'\"':'')+'>\\n';"
                              "return d.documentElement?s+d.documentElement.outerHTML:null;})()" error:&err];
    NSData *d = [html isKindOfClass:[NSString class]] ? [wk_archive_data(html, _URL) retain] : nil;
    NSError *e = d ? nil : [(err ?: wk_error(WKErrorDomain, WKErrorUnknown, @"Não há documento para arquivar", nil)) retain];
    [self _mosDefer:^{ h(d, e); [d release]; [e release]; }];
}
- (id)printOperationWithPrintInfo:(id)info { return nil; }
- (void)pauseAllMediaPlaybackWithCompletionHandler:(void (^)(void))h { if (h) [self _mosDefer:h]; }
- (void)closeAllMediaPresentationsWithCompletionHandler:(void (^)(void))h { if (h) [self _mosDefer:h]; }
- (void)closeAllMediaPresentations {}
- (void)setAllMediaPlaybackSuspended:(BOOL)s completionHandler:(void (^)(void))h { if (h) [self _mosDefer:h]; }
- (void)requestMediaPlaybackStateWithCompletionHandler:(void (^)(NSInteger))h { if (h) [self _mosDefer:^{ h(0); }]; }
- (void)setCameraCaptureState:(NSInteger)s completionHandler:(void (^)(void))h { if (h) [self _mosDefer:h]; }
- (void)setMicrophoneCaptureState:(NSInteger)s completionHandler:(void (^)(void))h { if (h) [self _mosDefer:h]; }
- (WKDownload *)_mosDownload:(NSURLRequest *)r user:(BOOL)user {
    WKDownload *d = [[[WKDownload alloc] _mosInitWithRequest:r view:self user:user frame:wk_frame(self, [_URL absoluteString], YES)] autorelease];
    /* o app recebe o download e define o delegate antes de a rede começar */
    [d retain];
    dispatch_async(dispatch_get_main_queue(), ^{ [d _mosStart]; [d release]; });
    return d;
}
- (void)startDownloadUsingRequest:(NSURLRequest *)r completionHandler:(void (^)(WKDownload *))h {
    if (!r) { if (h) [self _mosDefer:^{ h(nil); }]; return; }
    WKDownload *d = [[self _mosDownload:r user:YES] retain];
    if (h) [self _mosDefer:^{ h(d); [d release]; }];
    else [d release];
}
/* os dados de retomada não guardam progresso parcial (o download só grava no fim): recomeça pelo pedido guardado */
- (void)resumeDownloadFromResumeData:(NSData *)data completionHandler:(void (^)(WKDownload *))h {
    id pl = data ? [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL] : nil;
    NSString *us = [pl isKindOfClass:[NSDictionary class]] ? [pl objectForKey:@"NSURLSessionDownloadURL"] : nil;
    NSURL *u = [us isKindOfClass:[NSString class]] ? [NSURL URLWithString:us] : nil;
    if (!u) { if (h) [self _mosDefer:^{ h(nil); }]; return; }
    [self startDownloadUsingRequest:[NSURLRequest requestWithURL:u] completionHandler:h];
}
/* WKView do WebKit2 antigo e WKPageRef: o próprio WKWebView faz as vezes da página */
- (void *)_pageRefForTransitionToWKWebView { return (void *)self; }

/* ---------------------------------------------------------------- esquemas próprios */
- (void)_mosStartSchemeTask:(id)handler request:(NSURLRequest *)rq {
    WKMOSSchemeTask *t = [[WKMOSSchemeTask alloc] init];
    t->_req = [rq copy];
    t->_data = [[NSMutableData alloc] init];
    t->_wv = self;
    t->_handler = [handler retain];
    [_schemeTasks addObject:t];
    [t release];
    if (!_pendingNav) [self _mosBeginNav];
    [handler webView:self startURLSchemeTask:t];
}
- (void)_mosStopTask:(WKMOSSchemeTask *)t {
    if (t->_done || t->_stopped) return;
    t->_stopped = YES;
    if ([t->_handler respondsToSelector:@selector(webView:stopURLSchemeTask:)]) [t->_handler webView:self stopURLSchemeTask:t];
}
- (void)_mosSchemeTaskDone:(WKMOSSchemeTask *)t error:(NSError *)err {
    [[t retain] autorelease];
    [_schemeTasks removeObject:t];
    if (t->_stopped) return;
    if (err) {
        id d = _navigationDelegate;
        WKNavigation *n = _pendingNav ? [[_pendingNav retain] autorelease] : [[[WKNavigation alloc] init] autorelease];
        [_pendingNav release];
        _pendingNav = nil;
        if ([d respondsToSelector:@selector(webView:didFailProvisionalNavigation:withError:)]) [d webView:self didFailProvisionalNavigation:n withError:err];
        [self _mosDidFail:err provisional:YES];
        return;
    }
    NSString *mime = [t->_resp MIMEType] ?: @"text/html";
    WKNavigation *keep = [_pendingNav retain];
    [self _mosLoadBytes:[t->_data bytes] length:[t->_data length] mime:mime base:[t->_req URL]];
    if (keep) { [_pendingNav release]; _pendingNav = keep; }
}

/* ---------------------------------------------------------------- outros */
- (int)_mosEngineID { return _wid; }   /* testes (userland/tests-webkit): a vista do motor, para MOS_WEB_INPUT/PAINT diretos */
- (BOOL)performKeyEquivalent:(NSEvent *)e { return NO; }
- (void)viewWillMoveToWindow:(NSWindow *)w {}
- (void)_mosClose {
    _closed = YES;
    [_timer invalidate];
}
- (void)removeFromSuperview { [super removeFromSuperview]; }
@end

@implementation WKTimerTarget
- (void)fire:(NSTimer *)t { if (wv) [wv _mosTick]; else [t invalidate]; }
@end

@implementation WKMOSSchemeTask
- (NSURLRequest *)request { return _req; }
- (void)didReceiveResponse:(NSURLResponse *)r {
    if (_done) [NSException raise:@"NSInternalInconsistencyException" format:@"This task has already been stopped"];
    [_resp release];
    _resp = [r retain];
}
- (void)didReceiveData:(NSData *)d {
    if (_done) [NSException raise:@"NSInternalInconsistencyException" format:@"This task has already been stopped"];
    if (d) [_data appendData:d];
}
- (void)didFinish {
    if (_done) return;
    _done = YES;
    [_wv _mosSchemeTaskDone:self error:nil];
}
- (void)didFailWithError:(NSError *)e {
    if (_done) return;
    _done = YES;
    [_wv _mosSchemeTaskDone:self error:e ?: wk_error(NSURLErrorDomainWK, -1, @"falha no esquema", nil)];
}
- (void)dealloc { [_req release]; [_resp release]; [_data release]; [_handler release]; [super dealloc]; }
@end

/* ================================================================ WKContentRuleListStore */
@interface WKContentRuleListStore : NSObject
+ (instancetype)defaultStore;
+ (instancetype)storeWithURL:(NSURL *)u;
@end
@implementation WKContentRuleListStore {
    NSMutableDictionary *_lists;
}
+ (instancetype)defaultStore { static WKContentRuleListStore *s; if (!s) { s = [[self alloc] init]; s->_lists = [[NSMutableDictionary alloc] init]; } return s; }
+ (instancetype)storeWithURL:(NSURL *)u { WKContentRuleListStore *s = [[[self alloc] init] autorelease]; s->_lists = [[NSMutableDictionary alloc] init]; return s; }
- (void)compileContentRuleListForIdentifier:(NSString *)i encodedContentRuleList:(NSString *)l completionHandler:(void (^)(WKContentRuleList *, NSError *))h {
    /* as regras são validadas como JSON e guardadas; o motor do mOS não bloqueia conteúdo por elas */
    id parsed = l ? [NSJSONSerialization JSONObjectWithData:[l dataUsingEncoding:NSUTF8StringEncoding] options:0 error:NULL] : nil;
    if (![parsed isKindOfClass:[NSArray class]]) {
        if (h) h(nil, wk_error(WKErrorDomain, WKErrorContentRuleListStoreCompileFailed, @"Rule list compilation failed", nil));
        return;
    }
    WKContentRuleList *r = [[[WKContentRuleList alloc] init] autorelease];
    r->_ident = [i copy];
    if (i) [_lists setObject:r forKey:i];
    if (h) h(r, nil);
}
- (void)lookUpContentRuleListForIdentifier:(NSString *)i completionHandler:(void (^)(WKContentRuleList *, NSError *))h {
    WKContentRuleList *r = i ? [_lists objectForKey:i] : nil;
    if (h) h(r, r ? nil : wk_error(WKErrorDomain, WKErrorContentRuleListStoreLookUpFailed, @"Rule list lookup failed", nil));
}
- (void)removeContentRuleListForIdentifier:(NSString *)i completionHandler:(void (^)(NSError *))h {
    BOOL had = i && [_lists objectForKey:i];
    if (i) [_lists removeObjectForKey:i];
    if (h) h(had ? nil : wk_error(WKErrorDomain, WKErrorContentRuleListStoreRemoveFailed, @"Rule list removal failed", nil));
}
- (void)getAvailableContentRuleListIdentifiers:(void (^)(NSArray *))h { if (h) h([_lists allKeys]); }
- (void)dealloc { [_lists release]; [super dealloc]; }
@end

/* ================================================================ WebArchive / WebResource (WebKit1)
 * Plist da Apple, o que o CUALockScreenGuardian do ChatGPT/Codex liga forte:
 *   WebMainResource, WebSubresources, WebSubframeArchives
 *   WebResourceData, WebResourceURL, WebResourceMIMEType, WebResourceTextEncodingName, WebResourceFrameName
 * `data` grava XML (NSPropertyListXMLFormat_v1_0 = 100). `initWithData:` aceita XML e bplist. */
static NSString *wa_str(id v) { return [v isKindOfClass:[NSString class]] ? v : nil; }
static NSData *wa_bytes(id v) { return [v isKindOfClass:[NSData class]] ? v : nil; }

@interface WebResource : NSObject
- (instancetype)initWithData:(NSData *)data URL:(NSURL *)url MIMEType:(NSString *)mime textEncodingName:(NSString *)enc frameName:(NSString *)frame;
- (NSData *)data;
- (NSURL *)URL;
- (NSString *)MIMEType;
- (NSString *)textEncodingName;
- (NSString *)frameName;
- (NSDictionary *)_mosPlist;
@end
@interface WebArchive : NSObject
- (instancetype)initWithMainResource:(WebResource *)main subresources:(NSArray *)subs subframeArchives:(NSArray *)frames;
- (instancetype)initWithData:(NSData *)data;
- (NSData *)data;
- (WebResource *)mainResource;
- (NSArray *)subresources;
- (NSArray *)subframeArchives;
@end

@implementation WebResource {
    NSData *_data;
    NSURL *_url;
    NSString *_mime, *_enc, *_frame;
}
- (instancetype)initWithData:(NSData *)data URL:(NSURL *)url MIMEType:(NSString *)mime textEncodingName:(NSString *)enc frameName:(NSString *)frame {
    if ((self = [super init])) {
        _data = [data copy];
        _url = [url copy];
        _mime = [mime copy];
        _enc = [enc copy];
        _frame = [frame copy];
    }
    return self;
}
- (NSData *)data { return _data; }
- (NSURL *)URL { return _url; }
- (NSString *)MIMEType { return _mime; }
- (NSString *)textEncodingName { return _enc; }
- (NSString *)frameName { return _frame; }
- (NSDictionary *)_mosPlist {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    if (_data) [d setObject:_data forKey:@"WebResourceData"];
    if (_url) [d setObject:[_url absoluteString] ?: @"" forKey:@"WebResourceURL"];
    if (_mime) [d setObject:_mime forKey:@"WebResourceMIMEType"];
    if (_enc) [d setObject:_enc forKey:@"WebResourceTextEncodingName"];
    if (_frame) [d setObject:_frame forKey:@"WebResourceFrameName"];
    return d;
}
+ (WebResource *)_mosFromPlist:(id)pl {
    if (![pl isKindOfClass:[NSDictionary class]]) return nil;
    NSString *us = wa_str([pl objectForKey:@"WebResourceURL"]);
    return [[[self alloc] initWithData:wa_bytes([pl objectForKey:@"WebResourceData"])
                                    URL:us ? [NSURL URLWithString:us] : nil
                               MIMEType:wa_str([pl objectForKey:@"WebResourceMIMEType"])
                       textEncodingName:wa_str([pl objectForKey:@"WebResourceTextEncodingName"])
                              frameName:wa_str([pl objectForKey:@"WebResourceFrameName"])] autorelease];
}
- (void)dealloc { [_data release]; [_url release]; [_mime release]; [_enc release]; [_frame release]; [super dealloc]; }
@end

@implementation WebArchive {
    WebResource *_main;
    NSArray *_subs, *_frames;
}
+ (NSArray *)_mosResources:(id)a {
    NSMutableArray *o = [NSMutableArray array];
    if ([a isKindOfClass:[NSArray class]]) for (id x in a) { WebResource *r = [WebResource _mosFromPlist:x]; if (r) [o addObject:r]; }
    return o;
}
+ (NSArray *)_mosArchives:(id)a {
    NSMutableArray *o = [NSMutableArray array];
    if ([a isKindOfClass:[NSArray class]]) for (id x in a) {
        WebArchive *sub = nil;
        if ([x isKindOfClass:[NSDictionary class]]) {
            sub = [[self alloc] init];
            sub = [sub _mosInitWithPlist:x];
        }
        if (sub) [o addObject:[sub autorelease]];
    }
    return o;
}
/* self já passou por init. Não chama [super init] de novo. */
- (instancetype)_mosInitWithPlist:(NSDictionary *)pl {
    if (![pl isKindOfClass:[NSDictionary class]]) { [self release]; return nil; }
    _main = [[WebResource _mosFromPlist:[pl objectForKey:@"WebMainResource"]] retain];
    _subs = [[[self class] _mosResources:[pl objectForKey:@"WebSubresources"]] retain];
    _frames = [[[self class] _mosArchives:[pl objectForKey:@"WebSubframeArchives"]] retain];
    return self;
}
- (instancetype)initWithMainResource:(WebResource *)main subresources:(NSArray *)subs subframeArchives:(NSArray *)frames {
    if ((self = [super init])) {
        _main = [main retain];
        _subs = [[WebArchive _mosKeep:subs class:[WebResource class]] retain];
        _frames = [[WebArchive _mosKeep:frames class:[WebArchive class]] retain];
    }
    return self;
}
+ (NSArray *)_mosKeep:(NSArray *)a class:(Class)c {
    NSMutableArray *o = [NSMutableArray array];
    if (c && [a isKindOfClass:[NSArray class]]) for (id x in a) if ([x isKindOfClass:c]) [o addObject:x];
    return o;
}
- (instancetype)initWithData:(NSData *)data {
    if (!(self = [super init])) return nil;
    id pl = data ? [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL] : nil;
    if (![pl isKindOfClass:[NSDictionary class]]) { [self release]; return nil; }
    return [self _mosInitWithPlist:pl];
}
- (NSDictionary *)_mosPlist {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    if (_main) [d setObject:[_main _mosPlist] forKey:@"WebMainResource"];
    NSMutableArray *subs = [NSMutableArray array];
    for (WebResource *r in _subs) [subs addObject:[r _mosPlist]];
    if ([subs count]) [d setObject:subs forKey:@"WebSubresources"];
    NSMutableArray *frames = [NSMutableArray array];
    for (WebArchive *a in _frames) [frames addObject:[a _mosPlist]];
    if ([frames count]) [d setObject:frames forKey:@"WebSubframeArchives"];
    return d;
}
- (NSData *)data { return [NSPropertyListSerialization dataWithPropertyList:[self _mosPlist] format:100 options:0 error:NULL]; }
- (WebResource *)mainResource { return _main; }
- (NSArray *)subresources { return _subs ?: [NSArray array]; }
- (NSArray *)subframeArchives { return _frames ?: [NSArray array]; }
- (void)dealloc { [_main release]; [_subs release]; [_frames release]; [super dealloc]; }
@end

static NSData *wk_archive_data(NSString *html, NSURL *url) {
    NSData *bytes = [html dataUsingEncoding:NSUTF8StringEncoding];
    WebResource *main = [[[WebResource alloc] initWithData:bytes URL:url ?: [NSURL URLWithString:@"about:blank"] MIMEType:@"text/html"
                                          textEncodingName:@"UTF-8" frameName:@""] autorelease];
    WebArchive *a = [[[WebArchive alloc] initWithMainResource:main subresources:nil subframeArchives:nil] autorelease];
    return [a data];
}

/* ================================================================ WebKit1 (WebView legada) sobre o WKWebView */
@interface WebPreferences : NSObject
+ (instancetype)standardPreferences;
@property BOOL javaScriptEnabled;
@property BOOL javaScriptCanOpenWindowsAutomatically;
@property BOOL plugInsEnabled;
@property BOOL javaEnabled;
@property BOOL loadsImagesAutomatically;
@property BOOL autosaves;
@property BOOL privateBrowsingEnabled;
@property int defaultFontSize;
@property (copy) NSString *standardFontFamily;
@property (copy) NSString *identifier;
@end
@implementation WebPreferences
+ (instancetype)standardPreferences {
    static WebPreferences *s;
    if (!s) { s = [[self alloc] init]; s.javaScriptEnabled = YES; s.loadsImagesAutomatically = YES; s.defaultFontSize = 16; }
    return s;
}
- (instancetype)initWithIdentifier:(NSString *)i { if ((self = [self init])) { self.identifier = i; _javaScriptEnabled = YES; _loadsImagesAutomatically = YES; } return self; }
- (BOOL)isJavaScriptEnabled { return _javaScriptEnabled; }
- (BOOL)arePlugInsEnabled { return _plugInsEnabled; }
- (BOOL)isJavaEnabled { return _javaEnabled; }
- (void)setValue:(id)v forUndefinedKey:(NSString *)k {}
- (id)valueForUndefinedKey:(NSString *)k { return nil; }
- (void)dealloc { [_standardFontFamily release]; [_identifier release]; [super dealloc]; }
@end

@class WebView;
@interface WebDataSource : NSObject
- (NSURLRequest *)request;
- (NSURLRequest *)initialRequest;
- (NSURLResponse *)response;
- (NSString *)pageTitle;
- (BOOL)isLoading;
@end
@interface WebFrame : NSObject
- (WebView *)webView;
- (NSString *)name;
- (void)loadRequest:(NSURLRequest *)r;
- (void)loadHTMLString:(NSString *)s baseURL:(NSURL *)u;
- (void)loadData:(NSData *)d MIMEType:(NSString *)m textEncodingName:(NSString *)e baseURL:(NSURL *)u;
- (void)stopLoading;
- (void)reload;
- (WebDataSource *)dataSource;
- (WebDataSource *)provisionalDataSource;
- (WebFrame *)parentFrame;
- (NSArray *)childFrames;
- (id)DOMDocument;
- (id)frameView;
- (id)windowObject;
@end

@interface WebView : WKWebView
@property (retain) WebPreferences *preferences;
@property (assign) id frameLoadDelegate;
@property (assign) id policyDelegate;
@property (assign) id resourceLoadDelegate;
@property (assign) id downloadDelegate;
@property (assign) id editingDelegate;
@property (assign) id UIDelegate_legacy;
@property (copy) NSString *applicationNameForUserAgent;
@property (copy) NSString *groupName;
@property BOOL shouldUpdateWhileOffscreen;
@property BOOL maintainsBackForwardList;
@property float textSizeMultiplier;
@property BOOL drawsBackgroundLegacy;
@property (copy) NSString *customTextEncodingName;
@end

@implementation WebDataSource {
@public
    WebView *_wv;
}
- (NSURLRequest *)request { NSURL *u = [_wv URL]; return u ? [NSURLRequest requestWithURL:u] : nil; }
- (NSURLRequest *)initialRequest { return [self request]; }
- (NSURLResponse *)response {
    NSURL *u = [_wv URL];
    return u ? [[[NSURLResponse alloc] initWithURL:u MIMEType:@"text/html" expectedContentLength:-1 textEncodingName:@"utf-8"] autorelease] : nil;
}
- (NSString *)pageTitle { return [_wv title]; }
- (BOOL)isLoading { return [_wv isLoading]; }
- (WebFrame *)webFrame { return [_wv mainFrame]; }
- (NSData *)data { return [[_wv _mosPageText] dataUsingEncoding:NSUTF8StringEncoding]; }
- (NSString *)textEncodingName { return @"utf-8"; }
@end


/* ================================================================ DOM do WebKit1 (DOMNode, DOMElement, DOMDocument...)
 * Cada objeto guarda o número do nó num registro da página (window.__mosDom); as propriedades e os métodos rodam no
 * JavaScript da vista. O registro é do documento atual: depois de navegar, os objetos antigos respondem nil/0. */
NSString *const WebActionNavigationTypeKey = @"WebActionNavigationTypeKey";
NSString *const WebActionElementKey = @"WebActionElementKey";
NSString *const WebActionButtonKey = @"WebActionButtonKey";
NSString *const WebActionModifierFlagsKey = @"WebActionModifierFlagsKey";
NSString *const WebActionOriginalURLKey = @"WebActionOriginalURLKey";
/* chaves do dicionário de elemento (menu de contexto, WebUIDelegate) e notificações de progresso do WebView legado */
NSString *const WebElementLinkURLKey = @"WebElementLinkURL";
NSString *const WebElementLinkTargetFrameKey = @"WebElementTargetFrame";
NSString *const WebElementLinkLabelKey = @"WebElementLinkLabel";
NSString *const WebElementLinkTitleKey = @"WebElementLinkTitle";
NSString *const WebElementImageURLKey = @"WebElementImageURL";
NSString *const WebElementImageKey = @"WebElementImage";
NSString *const WebElementImageAltStringKey = @"WebElementImageAltString";
NSString *const WebElementImageRectKey = @"WebElementImageRect";
NSString *const WebElementFrameKey = @"WebElementFrame";
NSString *const WebElementIsSelectedKey = @"WebElementIsSelected";
NSString *const WebElementDOMNodeKey = @"WebElementDOMNode";
NSString *const WebElementIsContentEditableKey = @"WebElementIsContentEditableKey";
NSString *const WebViewProgressStartedNotification = @"WebProgressStartedNotification";
NSString *const WebViewProgressEstimateChangedNotification = @"WebProgressEstimateChangedNotification";
NSString *const WebViewProgressFinishedNotification = @"WebProgressFinishedNotification";
NSString *const WebKitErrorDomain = @"WebKitErrorDomain";
NSString *const WebArchivePboardType = @"Apple Web Archive pasteboard type";

/* WKView: a vista do WebKit2 antigo (C API). Aqui é um WKWebView; o pageRef é a própria vista, e a API C do
 * inspetor (WKPageGetInspector, WKInspectorShowConsole, WKInspectorDetach) responde sem efeito: o mOS não tem o Web
 * Inspector. */
@interface WKView : WKWebView
@end
@implementation WKView
- (instancetype)initWithFrame:(NSRect)f contextRef:(void *)ctx pageGroupRef:(void *)pg { return [self initWithFrame:f configuration:nil]; }
- (instancetype)initWithFrame:(NSRect)f contextRef:(void *)ctx pageGroupRef:(void *)pg relatedToPage:(void *)rel { return [self initWithFrame:f configuration:nil]; }
- (instancetype)initWithFrame:(NSRect)f processGroup:(id)pg browsingContextGroup:(id)bg { return [self initWithFrame:f configuration:nil]; }
- (void *)pageRef { return (void *)self; }
@end
typedef struct { int magic; void *page; } wk_inspector_t;
__attribute__((visibility("default"))) void *WKPageGetInspector(void *page) {
    if (!page) return NULL;
    static wk_inspector_t tab[16];
    for (int i = 0; i < 16; i++) if (tab[i].page == page) return &tab[i];
    for (int i = 0; i < 16; i++) if (!tab[i].page) { tab[i].magic = 0x494e5350; tab[i].page = page; return &tab[i]; }
    return &tab[0];
}
__attribute__((visibility("default"))) void WKInspectorShowConsole(void *inspector) { (void)inspector; }
__attribute__((visibility("default"))) void WKInspectorShow(void *inspector) { (void)inspector; }
__attribute__((visibility("default"))) void WKInspectorClose(void *inspector) { (void)inspector; }
__attribute__((visibility("default"))) void WKInspectorDetach(void *inspector) { (void)inspector; }
__attribute__((visibility("default"))) void WKInspectorAttach(void *inspector) { (void)inspector; }
__attribute__((visibility("default"))) bool WKInspectorIsVisible(void *inspector) { (void)inspector; return false; }
/* WebUndefined: o valor "undefined" do JavaScript nas pontes do WebScriptObject */
@interface WebUndefined : NSObject <NSCopying>
+ (WebUndefined *)undefined;
@end
@implementation WebUndefined
+ (WebUndefined *)undefined { static WebUndefined *u; if (!u) u = [[WebUndefined alloc] init]; return u; }
- (id)copyWithZone:(void *)z { (void)z; return self; }
- (NSString *)description { return @"undefined"; }
@end
/* WebDownload: o NSURLDownload do libSystem (foundation_corpus.c), que avisa o delegate de que falhou */
@interface NSURLDownload : NSObject
@end
@interface WebDownload : NSURLDownload
@end
@implementation WebDownload
@end

static NSString *const kDomShim =
    @"(window.__mosDom||(window.__mosDom={n:[null],d:document,id:function(x){if(!x)return 0;var t=this;if(t.d!==document){t.n=[null];t.d=document;}"
     "for(var i=1;i<t.n.length;i++)if(t.n[i]===x)return i;t.n.push(x);return t.n.length-1;},"
     "kind:function(i){var x=this.n[i];if(!x)return '0';return x.nodeType===1&&x.tagName?'1:'+String(x.tagName).toLowerCase():String(x.nodeType);},"
     /* linhas de uma tabela ou seção (as dela, não as de tabelas aninhadas), na ordem thead, tbody/tr, tfoot */
     "own:function(t,x){for(var p=x.parentNode;p;p=p.parentNode){if(p===t)return true;if(p.nodeType===1&&/^table$/i.test(p.tagName))return false;}return false;},"
     "rows:function(t){var r=[],h=[],f=[],l=t.getElementsByTagName('tr');for(var i=0;i<l.length;i++){var x=l[i];if(!this.own(t,x)&&x.parentNode!==t)continue;"
     "var s=x.parentNode&&x.parentNode.tagName?String(x.parentNode.tagName).toLowerCase():'';if(/^table$/i.test(t.tagName)&&s==='thead')h.push(x);else if(/^table$/i.test(t.tagName)&&s==='tfoot')f.push(x);else r.push(x);}"
     "return h.concat(r,f);},"
     "kids:function(e,tags){var r=[];for(var c=e.firstChild;c;c=c.nextSibling)if(c.nodeType===1&&tags.test(c.tagName))r.push(c);return r;},"
     /* IndexSizeError: o DOMException quando o motor o tem, senão um Error com esse nome */
     "err:function(){var m='índice fora da tabela';if(typeof DOMException==='function')return new DOMException(m,'IndexSizeError');var e=new Error(m);e.name='IndexSizeError';return e;},"
     "ids:function(a){var o=[];for(var i=0;i<a.length;i++)o.push(this.id(a[i]));return o;},"
     /* insertRow do HTML: -1 ou o fim vai para o último tbody (criado se faltar) ou para o fim da seção */
     "insRow:function(t,i){var rs=this.rows(t),n=rs.length;if(i<-1||i>n)throw this.err();var tr=t.ownerDocument.createElement('tr');"
     "if(i===-1||i===n){if(/^table$/i.test(t.tagName)){var bs=this.kids(t,/^tbody$/i),p=bs[bs.length-1];"
     "if(!p){p=t.ownerDocument.createElement('tbody');t.appendChild(p);}p.appendChild(tr);}else t.appendChild(tr);}"
     "else rs[i].parentNode.insertBefore(tr,rs[i]);return tr;},"
     "delRow:function(t,i){var rs=this.rows(t);if(i===-1)i=rs.length-1;if(i<0||i>=rs.length){if(i===-1)return;throw this.err();}rs[i].parentNode.removeChild(rs[i]);}}))";

@interface DOMObject : NSObject {
@public
    WKWebView *_wv;   /* sem retenção: o objeto vive menos que a vista na prática */
    int _nid;
}
@end
@interface DOMNode : DOMObject
@end
@interface DOMNodeList : DOMObject {
@public
    NSArray *_items;
}
@end
@interface DOMElement : DOMNode
@end
@interface DOMHTMLElement : DOMElement
@end
@interface DOMCharacterData : DOMNode
@end
@interface DOMText : DOMCharacterData
@end
@interface DOMComment : DOMCharacterData
@end
@interface DOMDocument : DOMNode
@end
@interface DOMHTMLDocument : DOMDocument
@end
@interface DOMHTMLCollection : DOMNodeList
@end
@interface DOMHTMLDivElement : DOMHTMLElement
@end
@interface DOMHTMLPreElement : DOMHTMLElement
@end
@interface DOMHTMLTableElement : DOMHTMLElement
@end
@interface DOMHTMLTableSectionElement : DOMHTMLElement
@end
@interface DOMHTMLTableRowElement : DOMHTMLElement
@end
@interface DOMHTMLTableCellElement : DOMHTMLElement
@end

/* a classe ObjC do elemento pela etiqueta, como o WebKit1 (o resto fica DOMHTMLElement) */
static Class dom_element_class(NSString *tag) {
    if ([tag isEqualToString:@"div"]) return [DOMHTMLDivElement class];
    if ([tag isEqualToString:@"pre"] || [tag isEqualToString:@"listing"] || [tag isEqualToString:@"xmp"]) return [DOMHTMLPreElement class];
    if ([tag isEqualToString:@"table"]) return [DOMHTMLTableElement class];
    if ([tag isEqualToString:@"thead"] || [tag isEqualToString:@"tbody"] || [tag isEqualToString:@"tfoot"]) return [DOMHTMLTableSectionElement class];
    if ([tag isEqualToString:@"tr"]) return [DOMHTMLTableRowElement class];
    if ([tag isEqualToString:@"td"] || [tag isEqualToString:@"th"]) return [DOMHTMLTableCellElement class];
    return [DOMHTMLElement class];
}

static id dom_eval(WKWebView *wv, NSString *js) {
    if (!wv) return nil;
    return [wv _mosEval:[NSString stringWithFormat:@"(function(){var D=%@;%@})()", kDomShim, js] error:NULL];
}
static DOMNode *dom_wrap(WKWebView *wv, id num) {
    int i = [num isKindOfClass:[NSNumber class]] ? [num intValue] : 0;
    if (i <= 0) return nil;
    id k = dom_eval(wv, [NSString stringWithFormat:@"return D.kind(%d)", i]);
    NSString *ks = [k isKindOfClass:[NSString class]] ? k : @"0";
    int t = [ks intValue];
    Class c = t == 1 ? dom_element_class([ks length] > 2 ? [ks substringFromIndex:2] : @"") : t == 3 ? [DOMText class] : t == 8 ? [DOMComment class]
            : t == 9 ? [DOMHTMLDocument class] : [DOMNode class];
    DOMNode *n = [[[c alloc] init] autorelease];
    n->_wv = wv;
    n->_nid = i;
    return n;
}
static DOMNodeList *dom_list(WKWebView *wv, id arr, Class cls) {
    NSMutableArray *a = [NSMutableArray array];
    if ([arr isKindOfClass:[NSArray class]]) for (id x in arr) { DOMNode *n = dom_wrap(wv, x); if (n) [a addObject:n]; }
    DOMNodeList *l = [[[cls alloc] init] autorelease];
    l->_wv = wv;
    l->_items = [a retain];
    return l;
}

@implementation DOMObject
- (id)_js:(NSString *)body { return dom_eval(_wv, [NSString stringWithFormat:@"var N=D.n[%d];if(!N)return null;%@", _nid, body]); }
- (BOOL)isEqual:(id)o { return [o isKindOfClass:[DOMObject class]] && ((DOMObject *)o)->_nid == _nid && ((DOMObject *)o)->_wv == _wv; }
- (NSUInteger)hash { return (NSUInteger)_nid; }
@end

@implementation DOMNode
- (NSString *)_str:(NSString *)expr { id v = [self _js:[NSString stringWithFormat:@"var v=%@;return v==null?null:String(v);", expr]]; return [v isKindOfClass:[NSString class]] ? v : nil; }
- (DOMNode *)_node:(NSString *)expr { return dom_wrap(_wv, [self _js:[NSString stringWithFormat:@"return D.id(%@);", expr]]); }
- (NSString *)nodeName { return [self _str:@"N.nodeName"]; }
- (unsigned short)nodeType { return (unsigned short)[[self _js:@"return N.nodeType;"] intValue]; }
- (NSString *)nodeValue { return [self _str:@"N.nodeValue"]; }
- (void)setNodeValue:(NSString *)v { [self _js:[NSString stringWithFormat:@"N.nodeValue=%@;", wk_js_literal(v ?: @"")]]; }
- (NSString *)textContent { return [self _str:@"N.textContent"]; }
- (void)setTextContent:(NSString *)v { [self _js:[NSString stringWithFormat:@"N.textContent=%@;", wk_js_literal(v ?: @"")]]; }
- (DOMNode *)parentNode { return [self _node:@"N.parentNode"]; }
- (DOMElement *)parentElement { return (DOMElement *)[self _node:@"N.parentElement"]; }
- (DOMNode *)firstChild { return [self _node:@"N.firstChild"]; }
- (DOMNode *)lastChild { return [self _node:@"N.lastChild"]; }
- (DOMNode *)previousSibling { return [self _node:@"N.previousSibling"]; }
- (DOMNode *)nextSibling { return [self _node:@"N.nextSibling"]; }
- (DOMDocument *)ownerDocument { return (DOMDocument *)[self _node:@"N.ownerDocument||document"]; }
- (DOMNodeList *)childNodes { return dom_list(_wv, [self _js:@"var r=[];for(var c=N.firstChild;c;c=c.nextSibling)r.push(D.id(c));return r;"], [DOMNodeList class]); }
- (BOOL)hasChildNodes { return [[self _js:@"return N.firstChild!=null;"] boolValue]; }
- (DOMNode *)_op:(NSString *)fmt with:(DOMNode *)a and:(DOMNode *)b {
    if (a && a->_wv != _wv) return nil;
    return [self _node:[NSString stringWithFormat:fmt, a ? a->_nid : 0, b ? b->_nid : 0]];
}
- (DOMNode *)appendChild:(DOMNode *)c { return [self _op:@"N.appendChild(D.n[%d])" with:c and:nil]; }
- (DOMNode *)removeChild:(DOMNode *)c { return [self _op:@"N.removeChild(D.n[%d])" with:c and:nil]; }
- (DOMNode *)insertBefore:(DOMNode *)c refChild:(DOMNode *)r { return [self _op:@"N.insertBefore(D.n[%d],D.n[%d]||null)" with:c and:r]; }
- (DOMNode *)replaceChild:(DOMNode *)c oldChild:(DOMNode *)o { return [self _op:@"N.replaceChild(D.n[%d],D.n[%d])" with:c and:o]; }
- (DOMNode *)cloneNode:(BOOL)deep { return [self _node:[NSString stringWithFormat:@"N.cloneNode(%@)", deep ? @"true" : @"false"]]; }
- (BOOL)contains:(DOMNode *)o { return o && [[self _js:[NSString stringWithFormat:@"return N.contains(D.n[%d]);", o->_nid]] boolValue]; }
- (BOOL)isSameNode:(DOMNode *)o { return [self isEqual:o]; }
- (NSString *)description { return [NSString stringWithFormat:@"<%@ %@>", NSStringFromClass([self class]), [self nodeName] ?: @"?"]; }
@end

@implementation DOMNodeList
- (unsigned)length { return (unsigned)[_items count]; }
- (DOMNode *)item:(unsigned)i { return i < [_items count] ? [_items objectAtIndex:i] : nil; }
- (void)dealloc { [_items release]; [super dealloc]; }
@end
@implementation DOMHTMLCollection
- (DOMNode *)namedItem:(NSString *)name {
    for (DOMNode *n in _items) if ([[(DOMElement *)n getAttribute:@"id"] isEqualToString:name] || [[(DOMElement *)n getAttribute:@"name"] isEqualToString:name]) return n;
    return nil;
}
@end

@implementation DOMElement
- (NSString *)tagName { return [self _str:@"N.tagName"]; }
- (NSString *)getAttribute:(NSString *)n { return [self _str:[NSString stringWithFormat:@"N.getAttribute(%@)", wk_js_literal(n ?: @"")]]; }
- (void)setAttribute:(NSString *)n value:(NSString *)v { [self _js:[NSString stringWithFormat:@"N.setAttribute(%@,%@);", wk_js_literal(n ?: @""), wk_js_literal(v ?: @"")]]; }
- (void)removeAttribute:(NSString *)n { [self _js:[NSString stringWithFormat:@"N.removeAttribute(%@);", wk_js_literal(n ?: @"")]]; }
- (BOOL)hasAttribute:(NSString *)n { return [[self _js:[NSString stringWithFormat:@"return N.hasAttribute(%@);", wk_js_literal(n ?: @"")]] boolValue]; }
- (DOMNodeList *)getElementsByTagName:(NSString *)t {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.getElementsByTagName(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(t ?: @"*")]], [DOMNodeList class]);
}
- (DOMNodeList *)getElementsByClassName:(NSString *)c {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.getElementsByClassName(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(c ?: @"")]], [DOMNodeList class]);
}
- (DOMElement *)querySelector:(NSString *)s { return (DOMElement *)[self _node:[NSString stringWithFormat:@"N.querySelector(%@)", wk_js_literal(s ?: @"")]]; }
- (DOMNodeList *)querySelectorAll:(NSString *)s {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.querySelectorAll(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(s ?: @"")]], [DOMNodeList class]);
}
- (int)offsetTop { return [[self _js:@"return N.offsetTop|0;"] intValue]; }
- (int)offsetLeft { return [[self _js:@"return N.offsetLeft|0;"] intValue]; }
- (int)offsetWidth { return [[self _js:@"return N.offsetWidth|0;"] intValue]; }
- (int)offsetHeight { return [[self _js:@"return N.offsetHeight|0;"] intValue]; }
- (int)scrollTop { return [[self _js:@"return N.scrollTop|0;"] intValue]; }
- (void)setScrollTop:(int)v { [self _js:[NSString stringWithFormat:@"N.scrollTop=%d;", v]]; }
- (void)scrollIntoView:(BOOL)top { [self _js:[NSString stringWithFormat:@"N.scrollIntoView(%@);", top ? @"true" : @"false"]]; }
- (void)scrollIntoViewIfNeeded:(BOOL)c { [self scrollIntoView:c]; }
- (void)focus { [self _js:@"if(N.focus)N.focus();"]; }
- (void)blur { [self _js:@"if(N.blur)N.blur();"]; }
- (DOMElement *)firstElementChild { return (DOMElement *)[self _node:@"N.firstElementChild"]; }
- (DOMElement *)lastElementChild { return (DOMElement *)[self _node:@"N.lastElementChild"]; }
- (unsigned)childElementCount { return (unsigned)[[self _js:@"return N.childElementCount|0;"] intValue]; }
@end

@implementation DOMHTMLElement
- (NSString *)innerHTML { return [self _str:@"N.innerHTML"]; }
- (void)setInnerHTML:(NSString *)h { [self _js:[NSString stringWithFormat:@"N.innerHTML=%@;", wk_js_literal(h ?: @"")]]; }
- (NSString *)outerHTML { return [self _str:@"N.outerHTML"]; }
- (void)setOuterHTML:(NSString *)h { [self _js:[NSString stringWithFormat:@"N.outerHTML=%@;", wk_js_literal(h ?: @"")]]; }
- (NSString *)innerText { return [self _str:@"N.innerText!==undefined?N.innerText:N.textContent"]; }
- (void)setInnerText:(NSString *)t { [self setTextContent:t]; }
- (NSString *)idName { return [self getAttribute:@"id"]; }
- (void)setIdName:(NSString *)v { [self setAttribute:@"id" value:v]; }
- (NSString *)className { return [self _str:@"N.className"]; }
- (void)setClassName:(NSString *)v { [self _js:[NSString stringWithFormat:@"N.className=%@;", wk_js_literal(v ?: @"")]]; }
- (NSString *)title { return [self getAttribute:@"title"]; }
- (NSString *)lang { return [self getAttribute:@"lang"]; }
- (void)click { [self _js:@"if(N.click)N.click();"]; }
@end

/* atributo refletido como texto (o "" do WebKit1 quando falta) e como inteiro */
#define DOM_ATTR_STR(getter, setter, attr) \
    - (NSString *)getter { return [self getAttribute:@attr] ?: @""; } \
    - (void)setter:(NSString *)v { [self setAttribute:@attr value:v ?: @""]; }
#define DOM_ATTR_INT(getter, setter, attr, def) \
    - (int)getter { NSString *v = [self getAttribute:@attr]; return v && [v length] ? [v intValue] : (def); } \
    - (void)setter:(int)v { [self setAttribute:@attr value:[NSString stringWithFormat:@"%d", v]]; }

@implementation DOMHTMLDivElement
DOM_ATTR_STR(align, setAlign, "align")
@end
@implementation DOMHTMLPreElement
DOM_ATTR_INT(width, setWidth, "width", 0)
- (BOOL)wrap { return [self hasAttribute:@"wrap"]; }
- (void)setWrap:(BOOL)w { if (w) [self setAttribute:@"wrap" value:@""]; else [self removeAttribute:@"wrap"]; }
@end

@implementation DOMHTMLTableElement
- (DOMHTMLElement *)_kid:(NSString *)tag { return (DOMHTMLElement *)[self _node:[NSString stringWithFormat:@"D.kids(N,/^%@$/i)[0]", tag]]; }
- (DOMHTMLElement *)caption { return [self _kid:@"caption"]; }
- (DOMHTMLTableSectionElement *)tHead { return (DOMHTMLTableSectionElement *)[self _kid:@"thead"]; }
- (DOMHTMLTableSectionElement *)tFoot { return (DOMHTMLTableSectionElement *)[self _kid:@"tfoot"]; }
- (DOMHTMLCollection *)rows { return (DOMHTMLCollection *)dom_list(_wv, [self _js:@"return D.ids(D.rows(N));"], [DOMHTMLCollection class]); }
- (DOMHTMLCollection *)tBodies { return (DOMHTMLCollection *)dom_list(_wv, [self _js:@"return D.ids(D.kids(N,/^tbody$/i));"], [DOMHTMLCollection class]); }
- (DOMHTMLElement *)_create:(NSString *)tag before:(NSString *)beforeJS {
    return (DOMHTMLElement *)[self _node:[NSString stringWithFormat:@"(function(){var e=D.kids(N,/^%@$/i)[0];if(e)return e;e=N.ownerDocument.createElement('%@');"
                                          "N.insertBefore(e,%@);return e;})()", tag, tag, beforeJS]];
}
- (DOMHTMLElement *)createCaption { return [self _create:@"caption" before:@"N.firstChild"]; }
- (DOMHTMLElement *)createTHead { return [self _create:@"thead" before:@"D.kids(N,/^(tbody|tr|tfoot)$/i)[0]||null"]; }
- (DOMHTMLElement *)createTFoot { return [self _create:@"tfoot" before:@"null"]; }
- (void)_delete:(NSString *)tag { [self _js:[NSString stringWithFormat:@"var e=D.kids(N,/^%@$/i)[0];if(e)N.removeChild(e);", tag]]; }
- (void)deleteCaption { [self _delete:@"caption"]; }
- (void)deleteTHead { [self _delete:@"thead"]; }
- (void)deleteTFoot { [self _delete:@"tfoot"]; }
- (DOMHTMLElement *)insertRow:(int)i { return (DOMHTMLElement *)[self _node:[NSString stringWithFormat:@"D.insRow(N,%d)", i]]; }
- (void)deleteRow:(int)i { [self _js:[NSString stringWithFormat:@"D.delRow(N,%d);", i]]; }
DOM_ATTR_STR(align, setAlign, "align")
DOM_ATTR_STR(bgColor, setBgColor, "bgcolor")
DOM_ATTR_STR(border, setBorder, "border")
DOM_ATTR_STR(cellPadding, setCellPadding, "cellpadding")
DOM_ATTR_STR(cellSpacing, setCellSpacing, "cellspacing")
DOM_ATTR_STR(frameBorders, setFrameBorders, "frame")
DOM_ATTR_STR(rules, setRules, "rules")
DOM_ATTR_STR(summary, setSummary, "summary")
DOM_ATTR_STR(width, setWidth, "width")
@end

@implementation DOMHTMLTableSectionElement
- (DOMHTMLCollection *)rows { return (DOMHTMLCollection *)dom_list(_wv, [self _js:@"return D.ids(D.kids(N,/^tr$/i));"], [DOMHTMLCollection class]); }
- (DOMHTMLElement *)insertRow:(int)i { return (DOMHTMLElement *)[self _node:[NSString stringWithFormat:@"D.insRow(N,%d)", i]]; }
- (void)deleteRow:(int)i { [self _js:[NSString stringWithFormat:@"D.delRow(N,%d);", i]]; }
DOM_ATTR_STR(align, setAlign, "align")
DOM_ATTR_STR(ch, setCh, "char")
DOM_ATTR_STR(chOff, setChOff, "charoff")
DOM_ATTR_STR(vAlign, setVAlign, "valign")
@end

@implementation DOMHTMLTableRowElement
- (int)rowIndex {
    return [[self _js:@"for(var t=N.parentNode;t&&!(t.nodeType===1&&/^table$/i.test(t.tagName));t=t.parentNode);return t?D.rows(t).indexOf(N):-1;"] intValue];
}
- (int)sectionRowIndex {
    return [[self _js:@"var p=N.parentNode;return p?(/^table$/i.test(p.tagName)?D.rows(p):D.kids(p,/^tr$/i)).indexOf(N):-1;"] intValue];
}
- (DOMHTMLCollection *)cells { return (DOMHTMLCollection *)dom_list(_wv, [self _js:@"return D.ids(D.kids(N,/^t[dh]$/i));"], [DOMHTMLCollection class]); }
- (DOMHTMLElement *)insertCell:(int)i {
    return (DOMHTMLElement *)[self _node:[NSString stringWithFormat:@"(function(){var cs=D.kids(N,/^t[dh]$/i),i=%d;"
                                          "if(i<-1||i>cs.length)throw D.err();"
                                          "var td=N.ownerDocument.createElement('td');N.insertBefore(td,i===-1||i===cs.length?null:cs[i]);return td;})()", i]];
}
- (void)deleteCell:(int)i {
    [self _js:[NSString stringWithFormat:@"var cs=D.kids(N,/^t[dh]$/i),i=%d;if(i===-1)i=cs.length-1;if(i>=0&&i<cs.length)N.removeChild(cs[i]);", i]];
}
DOM_ATTR_STR(align, setAlign, "align")
DOM_ATTR_STR(bgColor, setBgColor, "bgcolor")
DOM_ATTR_STR(ch, setCh, "char")
DOM_ATTR_STR(chOff, setChOff, "charoff")
DOM_ATTR_STR(vAlign, setVAlign, "valign")
@end

@implementation DOMHTMLTableCellElement
- (int)cellIndex { return [[self _js:@"var p=N.parentNode;return p&&/^tr$/i.test(p.tagName)?D.kids(p,/^t[dh]$/i).indexOf(N):-1;"] intValue]; }
DOM_ATTR_INT(colSpan, setColSpan, "colspan", 1)
DOM_ATTR_INT(rowSpan, setRowSpan, "rowspan", 1)
DOM_ATTR_STR(abbr, setAbbr, "abbr")
DOM_ATTR_STR(align, setAlign, "align")
DOM_ATTR_STR(axis, setAxis, "axis")
DOM_ATTR_STR(bgColor, setBgColor, "bgcolor")
DOM_ATTR_STR(ch, setCh, "char")
DOM_ATTR_STR(chOff, setChOff, "charoff")
DOM_ATTR_STR(headers, setHeaders, "headers")
DOM_ATTR_STR(height, setHeight, "height")
DOM_ATTR_STR(scope, setScope, "scope")
DOM_ATTR_STR(vAlign, setVAlign, "valign")
DOM_ATTR_STR(width, setWidth, "width")
- (BOOL)noWrap { return [self hasAttribute:@"nowrap"]; }
- (void)setNoWrap:(BOOL)w { if (w) [self setAttribute:@"nowrap" value:@""]; else [self removeAttribute:@"nowrap"]; }
@end

@implementation DOMCharacterData
- (NSString *)data { return [self _str:@"N.data"]; }
- (void)setData:(NSString *)d { [self _js:[NSString stringWithFormat:@"N.data=%@;", wk_js_literal(d ?: @"")]]; }
- (unsigned)length { return (unsigned)[[self _js:@"return (N.data||'').length;"] intValue]; }
@end
@implementation DOMText
- (NSString *)wholeText { return [self data]; }
@end
@implementation DOMComment
@end

@implementation DOMDocument
- (DOMElement *)documentElement { return (DOMElement *)[self _node:@"N.documentElement"]; }
- (DOMHTMLElement *)body { return (DOMHTMLElement *)[self _node:@"N.body"]; }
- (DOMHTMLElement *)head { return (DOMHTMLElement *)[self _node:@"N.head"]; }
- (NSString *)title { return [self _str:@"N.title"]; }
- (void)setTitle:(NSString *)t { [self _js:[NSString stringWithFormat:@"N.title=%@;", wk_js_literal(t ?: @"")]]; }
- (NSString *)URL { return [self _str:@"N.URL||location.href"]; }
- (NSString *)cookie { return [self _str:@"N.cookie"]; }
- (DOMElement *)getElementById:(NSString *)i { return (DOMElement *)[self _node:[NSString stringWithFormat:@"N.getElementById(%@)", wk_js_literal(i ?: @"")]]; }
- (DOMElement *)createElement:(NSString *)t { return (DOMElement *)[self _node:[NSString stringWithFormat:@"N.createElement(%@)", wk_js_literal(t ?: @"div")]]; }
- (DOMText *)createTextNode:(NSString *)t { return (DOMText *)[self _node:[NSString stringWithFormat:@"N.createTextNode(%@)", wk_js_literal(t ?: @"")]]; }
- (DOMNodeList *)getElementsByTagName:(NSString *)t {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.getElementsByTagName(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(t ?: @"*")]], [DOMNodeList class]);
}
- (DOMNodeList *)getElementsByClassName:(NSString *)c {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.getElementsByClassName(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(c ?: @"")]], [DOMNodeList class]);
}
- (DOMElement *)querySelector:(NSString *)s { return (DOMElement *)[self _node:[NSString stringWithFormat:@"N.querySelector(%@)", wk_js_literal(s ?: @"")]]; }
- (DOMNodeList *)querySelectorAll:(NSString *)s {
    return dom_list(_wv, [self _js:[NSString stringWithFormat:@"var r=[],l=N.querySelectorAll(%@);for(var i=0;i<l.length;i++)r.push(D.id(l[i]));return r;", wk_js_literal(s ?: @"")]], [DOMNodeList class]);
}
@end
@implementation DOMHTMLDocument
- (NSString *)domain { return [self _str:@"location.hostname"]; }
- (void)open {}
- (void)close {}
- (void)write:(NSString *)t { [self _js:[NSString stringWithFormat:@"N.write(%@);", wk_js_literal(t ?: @"")]]; }
@end

@implementation WebFrame {
@public
    WebView *_wv;
    WebDataSource *_ds;
}
- (WebView *)webView { return _wv; }
- (NSString *)name { return @""; }
- (void)loadRequest:(NSURLRequest *)r { [_wv loadRequest:r]; }
- (void)loadHTMLString:(NSString *)s baseURL:(NSURL *)u { [_wv loadHTMLString:s baseURL:u]; }
- (void)loadData:(NSData *)d MIMEType:(NSString *)m textEncodingName:(NSString *)e baseURL:(NSURL *)u { [_wv loadData:d MIMEType:m characterEncodingName:e baseURL:u]; }
- (void)loadData:(NSData *)d MIMEType:(NSString *)m textEncodingName:(NSString *)e baseURL:(NSURL *)u completionHandler:(void (^)(NSError *))h {
    [self loadData:d MIMEType:m textEncodingName:e baseURL:u];
    if (h) h(nil);
}
- (void)loadAlternateHTMLString:(NSString *)s baseURL:(NSURL *)u forUnreachableURL:(NSURL *)x { [_wv loadHTMLString:s baseURL:u]; }
- (void)stopLoading { [_wv stopLoading]; }
- (void)reload { [_wv reload]; }
- (void)reloadFromOrigin { [_wv reload]; }
- (WebDataSource *)dataSource { return [_wv URL] ? _ds : nil; }
- (WebDataSource *)provisionalDataSource { return [_wv isLoading] ? _ds : nil; }
- (WebFrame *)parentFrame { return nil; }
- (NSArray *)childFrames { return [NSArray array]; }
- (WebFrame *)findFrameNamed:(NSString *)n { return self; }
- (id)DOMDocument { return [_wv URL] || [_wv isLoading] ? dom_wrap(_wv, dom_eval(_wv, @"return D.id(document);")) : nil; }
- (id)frameView { return _wv; }
- (id)windowObject { return nil; }
- (id)globalContext { return NULL; }
- (void)dealloc { [_ds release]; [super dealloc]; }
@end

@implementation WebView {
    WebFrame *_frame;
}
+ (BOOL)canShowMIMEType:(NSString *)m {
    NSString *l = [m lowercaseString];
    return [l hasPrefix:@"text/"] || [l hasPrefix:@"image/"] || [l isEqualToString:@"application/xhtml+xml"] || [l isEqualToString:@"application/json"];
}
+ (BOOL)canShowMIMETypeAsHTML:(NSString *)m { return [[m lowercaseString] hasPrefix:@"text/html"]; }
+ (NSArray *)MIMETypesShownAsHTML { return [NSArray arrayWithObjects:@"text/html", @"application/xhtml+xml", nil]; }
+ (BOOL)handlesURLScheme:(NSString *)s { return [WKWebView handlesURLScheme:s]; }
- (instancetype)initWithFrame:(NSRect)frame frameName:(NSString *)fn groupName:(NSString *)gn {
    if ((self = [super initWithFrame:frame configuration:nil])) {
        _frame = [[WebFrame alloc] init];
        _frame->_wv = self;
        _frame->_ds = [[WebDataSource alloc] init];
        _frame->_ds->_wv = self;
        self.preferences = [WebPreferences standardPreferences];
        self.groupName = gn;
        self.maintainsBackForwardList = YES;
        self.textSizeMultiplier = 1;
    }
    return self;
}
- (instancetype)initWithFrame:(NSRect)frame { return [self initWithFrame:frame frameName:nil groupName:nil]; }
- (instancetype)initWithCoder:(NSCoder *)c { return [self initWithFrame:NSMakeRect(0, 0, 400, 300) frameName:nil groupName:nil]; }
- (void)dealloc {
    [_frame release];
    [_preferences release]; [_applicationNameForUserAgent release]; [_groupName release]; [_customTextEncodingName release];
    [super dealloc];
}
- (void)setPreferences:(WebPreferences *)p {
    [p retain];
    [_preferences release];
    _preferences = p;
    _config.preferences.javaScriptEnabled = p ? p.javaScriptEnabled : YES;
    [self _mosApplyOptions];
}
- (WebFrame *)mainFrame { return _frame; }
- (WebFrame *)selectedFrame { return _frame; }
- (NSString *)mainFrameURL { return [[self URL] absoluteString]; }
- (void)setMainFrameURL:(NSString *)s { NSURL *u = [NSURL URLWithString:s]; if (u) [self loadRequest:[NSURLRequest requestWithURL:u]]; }
- (NSString *)mainFrameTitle { return [self title] ?: @""; }
- (NSImage *)mainFrameIcon { return nil; }
- (double)estimatedProgress { return [super estimatedProgress]; }
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)js {
    id v = [self _mosEval:js error:NULL];
    if (_lastEvalRet == -MOS_EINPROGRESS) {
        /* API síncrona: o diálogo é atendido aqui mesmo (WebUIDelegate síncrono ou run loop) até o script terminar */
        if (!_evalWaiting) _evalWaiting = [[NSMutableArray alloc] init];
        [_evalWaiting addObject:[NSNull null]];
        _syncEvalDone = NO;
        for (int i = 0; i < 200000 && !_syncEvalDone && !_closed; i++) {
            [self _mosTick];
            if (!_syncEvalDone && _dlgOpen) [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
        }
        v = [[_syncEvalValue retain] autorelease];
        [_syncEvalValue release];
        _syncEvalValue = nil;
    }
    if (!v || v == (id)[NSNull null]) return @"";
    if ([v isKindOfClass:[NSString class]]) return v;
    if ([v isKindOfClass:[NSNumber class]]) return [v stringValue];
    return [v description];
}
- (id)windowScriptObject { return nil; }
- (BOOL)goBack { BOOL c = [self canGoBack]; [super goBack]; return c; }
- (BOOL)goForward { BOOL c = [self canGoForward]; [super goForward]; return c; }
- (IBAction)goBack:(id)s { [self goBack]; }
- (IBAction)goForward:(id)s { [self goForward]; }
- (IBAction)reload:(id)s { [super reload]; }
- (IBAction)stopLoading:(id)s { [super stopLoading]; }
- (IBAction)makeTextLarger:(id)s { self.textSizeMultiplier *= 1.2f; [self setPageZoom:self.textSizeMultiplier]; }
- (IBAction)makeTextSmaller:(id)s { self.textSizeMultiplier /= 1.2f; [self setPageZoom:self.textSizeMultiplier]; }
- (IBAction)makeTextStandardSize:(id)s { self.textSizeMultiplier = 1; [self setPageZoom:1]; }
- (BOOL)canMakeTextLarger { return YES; }
- (BOOL)canMakeTextSmaller { return YES; }
- (BOOL)canMakeTextStandardSize { return self.textSizeMultiplier != 1; }
- (BOOL)searchFor:(NSString *)s direction:(BOOL)fwd caseSensitive:(BOOL)cs wrap:(BOOL)w {
    BOOL ok = s && wk_sys(MOS_WEB_FIND, _wid, (long)[s UTF8String], 0) == 1;
    [self setNeedsDisplay:YES];
    return ok;
}
- (void)setCustomUserAgent:(NSString *)ua { [super setCustomUserAgent:ua]; }
- (NSString *)userAgentForURL:(NSURL *)u { return [self _mosUserAgent]; }
- (void)setUIDelegate:(id)d { [super setUIDelegate:d]; }
- (id)backForwardList { return [super backForwardList]; }
- (void)setMaintainsBackForwardList:(BOOL)b { _maintainsBackForwardList = b; }
- (BOOL)isLoading { return [super isLoading]; }
- (void)setDrawsBackground:(BOOL)b { [super setDrawsBackground:b]; }
- (BOOL)drawsBackground { return [super drawsBackground]; }
- (void)setHostWindow:(NSWindow *)w {}
- (NSWindow *)hostWindow { return [self window]; }
- (void)close { [self _mosClose]; }
- (void)setShouldCloseWithWindow:(BOOL)b {}

/* delegates do WebKit1, chamados pelos ganchos do WKWebView */
- (void)_mosDidStart {
    id d = _frameLoadDelegate;
    if ([d respondsToSelector:@selector(webView:didStartProvisionalLoadForFrame:)]) [d webView:self didStartProvisionalLoadForFrame:_frame];
}
- (void)_mosDidCommit {
    id d = _frameLoadDelegate;
    if ([d respondsToSelector:@selector(webView:didCommitLoadForFrame:)]) [d webView:self didCommitLoadForFrame:_frame];
}
- (void)_mosDidFinish {
    id d = _frameLoadDelegate;
    if ([d respondsToSelector:@selector(webView:didFinishLoadForFrame:)]) [d webView:self didFinishLoadForFrame:_frame];
}
- (void)_mosDidFail:(NSError *)e provisional:(BOOL)prov {
    id d = _frameLoadDelegate;
    if (prov && [d respondsToSelector:@selector(webView:didFailProvisionalLoadWithError:forFrame:)]) [d webView:self didFailProvisionalLoadWithError:e forFrame:_frame];
    else if (!prov && [d respondsToSelector:@selector(webView:didFailLoadWithError:forFrame:)]) [d webView:self didFailLoadWithError:e forFrame:_frame];
}
- (void)_mosTitleChanged {
    id d = _frameLoadDelegate;
    if ([d respondsToSelector:@selector(webView:didReceiveTitle:forFrame:)]) [d webView:self didReceiveTitle:[self title] ?: @"" forFrame:_frame];
}
@end

/* o ouvinte de decisão do WebKit1 */
@interface WebPolicyDecisionListenerMOS : NSObject {
@public
    void (^_decide)(BOOL);
}
- (void)use;
- (void)ignore;
- (void)download;
@end
@implementation WebPolicyDecisionListenerMOS
- (void)use { if (_decide) { _decide(YES); _Block_release(_decide); _decide = nil; } }
- (void)ignore { if (_decide) { _decide(NO); _Block_release(_decide); _decide = nil; } }
- (void)download { [self ignore]; }
- (void)dealloc { if (_decide) _Block_release(_decide); [super dealloc]; }
@end

/* o WebView decide pelo policyDelegate antigo quando não há navigationDelegate novo */
@implementation WKWebView (MOSLegacyPolicy)
- (void)_mosLegacyDecide:(WKNavigationAction *)act url:(NSString *)url seq:(int)seq {
    id pd = [self isKindOfClass:[WebView class]] ? [(WebView *)self policyDelegate] : nil;
    if (pd && [pd respondsToSelector:@selector(webView:decidePolicyForNavigationAction:request:frame:decisionListener:)]) {
        WebPolicyDecisionListenerMOS *l = [[[WebPolicyDecisionListenerMOS alloc] init] autorelease];
        l->_decide = _Block_copy(^(BOOL allow) { [self _mosDecide:allow seq:seq url:url]; });
        NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithInteger:act.navigationType], @"WebActionNavigationTypeKey",
                              [act.request URL] ?: (id)[NSNull null], @"WebActionOriginalURLKey", nil];
        [pd webView:(WebView *)self decidePolicyForNavigationAction:info request:act.request frame:[(WebView *)self mainFrame] decisionListener:l];
        return;
    }
    [self _mosDecide:YES seq:seq url:url];
}
@end
