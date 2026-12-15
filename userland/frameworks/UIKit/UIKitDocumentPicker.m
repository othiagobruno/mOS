/*
 * mOS — UIKit.framework do Mac Catalyst: UIDocumentPickerViewController.
 *   No Catalyst, apresentar o seletor de documentos abre o painel de arquivos do Mac. Aqui também: o
 *   presentViewController: do UIKitModal.m chama -_mosPresentFrom:, que monta um NSOpenPanel do libSystem
 *   (appkit_panel.c) e o abre com beginWithCompletionHandler:. Nada é posto na janela UIKit.
 *   - abrir (initForOpeningContentTypes:asCopy:, initWithDocumentTypes:inMode: Import/Open): arquivos dos tipos pedidos,
 *     seleção múltipla se allowsMultipleSelection, pasta inicial em directoryURL. Com asCopy (ou modo Import), cada
 *     arquivo é copiado para uma pasta nova no NSTemporaryDirectory() e o delegate recebe as cópias.
 *   - exportar (initForExportingURLs:asCopy:, initWithURL(s):inMode: Export/Move): o painel escolhe a pasta de destino;
 *     os arquivos são copiados (asCopy / Export) ou movidos para lá e o delegate recebe os caminhos novos.
 *   Delegate: documentPicker:didPickDocumentsAtURLs: (ou o antigo documentPicker:didPickDocumentAtURL:, um por URL) e
 *   documentPickerWasCancelled:. Depois, o seletor sai da pilha de apresentação, como no UIKit.
 */
#import "UIKitMOS.h"
#import <objc/runtime.h>
#import <objc/message.h>

@interface NSObject (MOSDocPickerMsgs)
/* delegate */
- (void)documentPicker:(id)p didPickDocumentsAtURLs:(NSArray *)urls;
- (void)documentPicker:(id)p didPickDocumentAtURL:(id)url;
- (void)documentPickerWasCancelled:(id)p;
/* NSOpenPanel / NSURL / NSFileManager do libSystem, chamados pelo runtime */
+ (id)openPanel;
- (void)setCanChooseFiles:(BOOL)b;
- (void)setCanChooseDirectories:(BOOL)b;
- (void)setAllowsMultipleSelection:(BOOL)b;
- (void)setAllowedContentTypes:(NSArray *)a;
- (void)setAllowedFileTypes:(NSArray *)a;
- (void)setDirectoryURL:(id)u;
- (void)setPrompt:(NSString *)s;
- (void)setCanCreateDirectories:(BOOL)b;
- (void)beginWithCompletionHandler:(void (^)(NSInteger))h;
- (NSArray *)URLs;
- (NSString *)lastPathComponent;
- (id)URLByAppendingPathComponent:(NSString *)s;
+ (id)fileURLWithPath:(NSString *)p isDirectory:(BOOL)d;
+ (id)defaultManager;
- (BOOL)copyItemAtURL:(id)a toURL:(id)b error:(id *)e;
- (BOOL)moveItemAtURL:(id)a toURL:(id)b error:(id *)e;
- (BOOL)createDirectoryAtURL:(id)u withIntermediateDirectories:(BOOL)i attributes:(id)a error:(id *)e;
- (BOOL)removeItemAtURL:(id)u error:(id *)e;
- (BOOL)fileExistsAtPath:(NSString *)p;
- (NSString *)path;
- (NSString *)UUIDString;
- (void)_mosDetachPresentation;
- (id)presentingViewController;
@end
extern NSString *NSTemporaryDirectory(void);

@interface UIDocumentPickerViewController : UIViewController {
@public
    id _dpDelegate;                 /* fraco */
    NSArray *_types;                /* UTType (openingContentTypes) */
    NSArray *_legacyTypes;          /* identificadores UTI (initWithDocumentTypes:inMode:) */
    NSArray *_exportURLs;
    NSInteger _mode;                /* UIDocumentPickerMode: Import 0, Open 1, ExportToService 2, MoveToService 3 */
    BOOL _asCopy, _multi, _showExt;
    id _dirURL;
    id _panel;
}
@end

@implementation UIDocumentPickerViewController
- (instancetype)initForOpeningContentTypes:(NSArray *)types asCopy:(BOOL)c {
    if ((self = [super init])) { _types = [types copy]; _mode = c ? 0 : 1; _asCopy = c; }
    return self;
}
- (instancetype)initForOpeningContentTypes:(NSArray *)types { return [self initForOpeningContentTypes:types asCopy:NO]; }
- (instancetype)initForExportingURLs:(NSArray *)urls asCopy:(BOOL)c {
    if ((self = [super init])) { _exportURLs = [urls copy]; _mode = c ? 2 : 3; _asCopy = c; }
    return self;
}
- (instancetype)initForExportingURLs:(NSArray *)urls { return [self initForExportingURLs:urls asCopy:NO]; }
- (instancetype)initWithDocumentTypes:(NSArray *)types inMode:(NSInteger)m {
    if ((self = [super init])) { _legacyTypes = [types copy]; _mode = m; _asCopy = m == 0; }
    return self;
}
- (instancetype)initWithURLs:(NSArray *)urls inMode:(NSInteger)m {
    if ((self = [super init])) { _exportURLs = [urls copy]; _mode = m; _asCopy = m == 2; }
    return self;
}
- (instancetype)initWithURL:(id)url inMode:(NSInteger)m { return [self initWithURLs:url ? [NSArray arrayWithObject:url] : [NSArray array] inMode:m]; }
- (void)dealloc { [_types release]; [_legacyTypes release]; [_exportURLs release]; [_dirURL release]; [_panel release]; [super dealloc]; }
- (id)delegate { return _dpDelegate; }
- (void)setDelegate:(id)d { _dpDelegate = d; }
- (NSInteger)documentPickerMode { return _mode; }
- (BOOL)allowsMultipleSelection { return _multi; }
- (void)setAllowsMultipleSelection:(BOOL)m { _multi = m; }
- (BOOL)shouldShowFileExtensions { return _showExt; }
- (void)setShouldShowFileExtensions:(BOOL)s { _showExt = s; }
- (id)directoryURL { return _dirURL; }
- (void)setDirectoryURL:(id)u { [u retain]; [_dirURL release]; _dirURL = u; }
- (BOOL)_mosExporting { return _mode >= 2; }

/* o painel configurado, ainda fechado (os testes param aqui) */
- (id)_mosPreparePanel {
    Class k = objc_getClass("NSOpenPanel");
    id p = k ? [(id)k openPanel] : nil;
    if (!p) return nil;
    if ([self _mosExporting]) {
        [p setCanChooseFiles:NO];
        [p setCanChooseDirectories:YES];
        [p setCanCreateDirectories:YES];
        [p setAllowsMultipleSelection:NO];
        [p setPrompt:_mode == 3 ? @"Mover" : @"Exportar"];
    } else {
        [p setCanChooseFiles:YES];
        [p setCanChooseDirectories:NO];
        [p setAllowsMultipleSelection:_multi];
        if (_types.count) [p setAllowedContentTypes:_types];
        else if (_legacyTypes.count) [p setAllowedFileTypes:_legacyTypes];
        [p setPrompt:@"Abrir"];
    }
    if (_dirURL) [p setDirectoryURL:_dirURL];
    [p retain];
    [_panel release];
    _panel = p;
    return p;
}
/* chamado pelo presentViewController: do UIKitModal.m */
- (void)_mosPresentFrom:(UIViewController *)host {
    (void)host;
    id p = [self _mosPreparePanel];
    if (!p) { [self _mosFinish:0 urls:nil]; return; }
    [self retain];                                                       /* vive até o painel responder */
    [p beginWithCompletionHandler:^(NSInteger r) {
        [self _mosFinish:r urls:r == 1 ? [p URLs] : nil];
        [self release];
    }];
}

/* abrir com cópia: uma pasta nova no temporário; exportar: a pasta escolhida */
- (NSArray *)_mosTransfer:(NSArray *)urls {
    id fm = [(id)objc_getClass("NSFileManager") defaultManager];
    Class U = objc_getClass("NSURL");
    NSMutableArray *out = [NSMutableArray array];
    if ([self _mosExporting]) {
        id dest = urls.count ? [urls objectAtIndex:0] : nil;
        if (!dest) return out;
        for (id src in _exportURLs) {
            id to = [dest URLByAppendingPathComponent:[src lastPathComponent]];
            BOOL ok = (_mode == 3) ? [fm moveItemAtURL:src toURL:to error:NULL] : [fm copyItemAtURL:src toURL:to error:NULL];
            if (ok) [out addObject:to];
        }
        return out;
    }
    if (!_asCopy) return urls;
    id uuid = [[(id)objc_getClass("NSUUID") alloc] init];
    NSString *dir = [NSString stringWithFormat:@"%@/mos-docpicker-%@", NSTemporaryDirectory(), [uuid UUIDString]];
    [uuid release];
    id dirURL = [(id)U fileURLWithPath:dir isDirectory:YES];
    [fm createDirectoryAtURL:dirURL withIntermediateDirectories:YES attributes:nil error:NULL];
    for (id src in urls) {
        id to = [dirURL URLByAppendingPathComponent:[src lastPathComponent]];
        if ([fm copyItemAtURL:src toURL:to error:NULL]) [out addObject:to];
    }
    return out;
}
- (void)_mosFinish:(NSInteger)r urls:(NSArray *)urls {
    [[self retain] autorelease];
    NSArray *res = (r == 1 && urls.count) ? [self _mosTransfer:urls] : nil;
    if ([self presentingViewController]) [self _mosDetachPresentation];
    id d = _dpDelegate;
    if (!res.count) {
        if ([d respondsToSelector:@selector(documentPickerWasCancelled:)]) [d documentPickerWasCancelled:self];
        return;
    }
    if ([d respondsToSelector:@selector(documentPicker:didPickDocumentsAtURLs:)]) [d documentPicker:self didPickDocumentsAtURLs:res];
    else if ([d respondsToSelector:@selector(documentPicker:didPickDocumentAtURL:)])
        for (id u in res) [d documentPicker:self didPickDocumentAtURL:u];
}
@end
