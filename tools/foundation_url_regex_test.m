/* Mesmo teste em Foundation do macOS e no mOS, com os cabeçalhos mínimos do SDK local.
 * clang -arch x86_64 -fobjc-arc -Iuserland/sdk/include tools/foundation_url_regex_test.m -Wl,-undefined,dynamic_lookup -o URLRegex */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#ifndef NSFoundationVersionNumber10_0
@interface NSURL : NSObject
+ (instancetype)fileURLWithPath:(NSString *)path isDirectory:(BOOL)dir;
+ (instancetype)URLWithString:(NSString *)url;
- (NSURL *)URLByAppendingPathComponent:(NSString *)name isDirectory:(BOOL)dir;
@property(readonly) BOOL hasDirectoryPath;
@property(readonly) NSString *absoluteString;
@end
@protocol NSXMLParserDelegate @end
@interface NSXMLParser : NSObject
- (instancetype)initWithData:(NSData *)data;
- (BOOL)parse;
@property(assign) id<NSXMLParserDelegate> delegate;
@property(readonly) NSError *parserError;
@end
@interface NSString (XMLTest)
- (NSData *)dataUsingEncoding:(NSUInteger)encoding;
@end
__attribute__((objc_root_class))
@interface NSProxy { Class isa; }
+ (instancetype)allocWithZone:(void *)zone;
+ (Class)class;
@end
@interface NSData (BufferTest)
- (instancetype)initWithBytesNoCopy:(void *)bytes length:(NSUInteger)n deallocator:(void (^)(void *, NSUInteger))dispose;
@end
@interface NSError (ErrorTest)
+ (instancetype)errorWithDomain:(NSString *)domain code:(NSInteger)code userInfo:(NSDictionary *)info;
@property(readonly) NSInteger code;
@property(readonly) NSString *domain;
@property(readonly) NSDictionary *userInfo;
@end
@interface NSObject (CodingTest)
- (Class)classForCoder;
@end
@interface NSNumber (NumberTest)
- (instancetype)initWithShort:(short)value;
- (instancetype)initWithBool:(BOOL)value;
- (short)shortValue;
@end
@interface NSDictionary (CopyTest)
- (id)copyWithZone:(void *)zone;
@end
@interface NSEnumerator : NSObject
- (id)nextObject;
@end
@interface NSMapTable : NSObject
+ (instancetype)strongToStrongObjectsMapTable;
- (void)setObject:(id)obj forKey:(id)key;
- (NSEnumerator *)objectEnumerator;
- (NSEnumerator *)keyEnumerator;
@end
@interface NSURLComponents : NSObject
- (instancetype)initWithString:(NSString *)s;
+ (instancetype)componentsWithString:(NSString *)s;
@property(readonly) NSString *scheme, *host, *query, *fragment, *string;
@property(copy) NSString *percentEncodedQuery, *path;
@property(readonly) NSNumber *port;
@end
@interface NSTextCheckingResult : NSObject
@property(readonly) NSRange range;
@end
@interface NSRegularExpression : NSObject
- (instancetype)initWithPattern:(NSString *)pattern options:(NSUInteger)o error:(NSError **)error;
- (NSRange)rangeOfFirstMatchInString:(NSString *)s options:(NSUInteger)o range:(NSRange)range;
- (NSTextCheckingResult *)firstMatchInString:(NSString *)s options:(NSUInteger)o range:(NSRange)range;
@end
#endif

@interface ProxyTeste : NSProxy { @public long valor; }
- (instancetype)init;
@end
@implementation ProxyTeste
- (instancetype)init { valor = 123; return self; }
@end
extern size_t class_getInstanceSize(Class);

static void *testErrors(void *arg) {
    for (int i = 0; i < 100; i++) @autoreleasepool {
        NSInteger code = *(int *)arg - i;
        NSError *error = [NSError errorWithDomain:@"mOS" code:code userInfo:@{@"key":@"value"}];
        if (error.code != code || ![error.domain isEqual:@"mOS"] || ![error.userInfo[@"key"] isEqual:@"value"]) return arg;
    }
    return NULL;
}

@interface XMLProbe : NSObject <NSXMLParserDelegate>
@property BOOL sawTag;
@property(copy) NSString *characters;
@end
@implementation XMLProbe
- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)tag namespaceURI:(NSString *)uri
    qualifiedName:(NSString *)full attributes:(NSDictionary *)attrs {
    self.sawTag = [tag isEqual:@"a"] && [attrs[@"href"] isEqual:@"local"] && [attrs[@"title"] isEqual:@"Ler mais"];
}
- (void)parser:(NSXMLParser *)parser foundCharacters:(NSString *)text { self.characters = [(self.characters ?: @"") stringByAppendingString:text]; }
- (void)parser:(NSXMLParser *)parser didEndElement:(NSString *)tag namespaceURI:(NSString *)uri qualifiedName:(NSString *)full {}
@end
int main(void) {
    @autoreleasepool {
        NSURLComponents *u = [[NSURLComponents alloc] initWithString:@"https://example.org:8443/a%20b/?x=y#f"];
        int ok = [u.scheme isEqualToString:@"https"] && [u.host isEqualToString:@"example.org"] &&
            u.port.integerValue == 8443 && [u.path isEqualToString:@"/a b/"] &&
            [u.query isEqualToString:@"x=y"] && [u.fragment isEqualToString:@"f"];
        u.percentEncodedQuery = @"x=a%20b";
        ok &= [u.percentEncodedQuery isEqualToString:@"x=a%20b"] &&
              [u.string isEqualToString:@"https://example.org:8443/a%20b/?x=a%20b#f"];
        u.percentEncodedQuery = nil;
        ok &= !u.percentEncodedQuery && [u.string isEqualToString:@"https://example.org:8443/a%20b/#f"];
        u.percentEncodedQuery = @"";
        ok &= [u.percentEncodedQuery isEqualToString:@""] && [u.string isEqualToString:@"https://example.org:8443/a%20b/?#f"];
        u.path = @"/um dois/?";
        ok &= [u.string isEqualToString:@"https://example.org:8443/um%20dois/%3F?#f"];
        NSURLComponents *v = [NSURLComponents componentsWithString:@"https://example.org?x=1"];
        int padrao = v && !v.port && [v.path isEqualToString:@""] && [v.host isEqualToString:@"example.org"];
        NSRegularExpression *re = [[NSRegularExpression alloc] initWithPattern:@"a[0-9]+" options:1 error:NULL];
        NSString *s = @"é A42 a3";
        NSRange r = [re rangeOfFirstMatchInString:s options:0 range:NSMakeRange(0, 8)];
        NSRange segundo = [re firstMatchInString:s options:0 range:NSMakeRange(5, 3)].range;
        NSRange vazio = [re rangeOfFirstMatchInString:s options:0 range:NSMakeRange(0, 2)];
        int regex = r.location == 2 && r.length == 3 && segundo.location == 6 && segundo.length == 2 &&
            vazio.location == NSNotFound && vazio.length == 0;
        printf("URLRegex: componentes %d, porta implícita %d, faixas UTF-16 %d\n", ok, padrao, regex);
        NSMapTable *map = [NSMapTable strongToStrongObjectsMapTable];
        NSNumber *n = [[NSNumber alloc] initWithShort:-123];
        [map setObject:n forKey:@"x"];
        NSEnumerator *values = map.objectEnumerator;
        NSDictionary *d = [@{@"key":n} copyWithZone:NULL];
        int objetos = [map.keyEnumerator.nextObject isEqual:@"x"] && values.nextObject == n &&
            !values.nextObject && [d[@"key"] shortValue] == -123 && [[NSNumber alloc] initWithBool:YES].shortValue == 1 &&
            [NSObject new].classForCoder == [NSObject class];
        printf("URLRegex: enumeração, cópia, números e classe %d\n", objetos);
        ProxyTeste *proxy = [[ProxyTeste allocWithZone:NULL] init];
        int raiz = proxy && proxy->valor == 123 && class_getInstanceSize([ProxyTeste class]) == 2 * sizeof(void *);
        printf("URLRegex: subclasse de NSProxy %d\n", raiz);
        pthread_t worker;
        int codes[] = {-25300, 900};
        void *result = NULL;
        int errors = !pthread_create(&worker, NULL, testErrors, codes);
        if (errors) {
            int mainOK = testErrors(codes + 1) == NULL;
            errors = !pthread_join(worker, &result) && !result && mainOK;
        }
        printf("URLRegex: NSError em duas threads %d\n", errors);
        static int freed;
        int dataOK = 0;
        @autoreleasepool {
            unsigned char *bytes = malloc(1);
            *bytes = 42;
            NSData *data = [[NSData alloc] initWithBytesNoCopy:bytes length:1 deallocator:^(void *p, NSUInteger length) {
                if (length == 1 && *(unsigned char *)p == 42) freed++;
                free(p);
            }];
            dataOK = data.length == 1 && *(const unsigned char *)data.bytes == 42;
#if !__has_feature(objc_arc)
            [data release];
#endif
        }
        printf("URLRegex: bytes %d, liberações %d\n", dataOK, freed);
        XMLProbe *probe = [[XMLProbe alloc] init];
        NSData *source = [@"<a href='local' title=\"Ler mais\">Política</a>" dataUsingEncoding:NSUTF8StringEncoding];
        NSXMLParser *parser = [[NSXMLParser alloc] initWithData:source];
        parser.delegate = probe;
        int xml = [parser parse] && !parser.parserError && probe.sawTag && [probe.characters isEqual:@"Política"];
        printf("URLRegex: XML com atributos %d\n", xml);
        NSURL *base = [NSURL fileURLWithPath:@"/tmp" isDirectory:YES];
        NSURL *folder = [base URLByAppendingPathComponent:@"teste" isDirectory:YES];
        int dir = base.hasDirectoryPath && folder.hasDirectoryPath &&
            [folder.absoluteString isEqual:@"file:///tmp/teste/"] &&
            [NSURL URLWithString:@"https://example.org/a/?x=1"].hasDirectoryPath &&
            ![NSURL URLWithString:@"https://example.org/a?x=/"].hasDirectoryPath;
        printf("URLRegex: diretórios %d\n", dir);
        return !(dir && xml && ok && padrao && regex && objetos && raiz && errors && dataOK && freed == 1);
    }
}
