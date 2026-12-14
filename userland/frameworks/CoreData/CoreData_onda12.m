/*
 * mOS — CoreData.framework (onda 12): a expressão de busca, os eventos do NSPersistentCloudKitContainer e o gancho do
 * objectWillChange do overlay Swift.
 *
 * NSFetchRequestExpression: FETCH(pedido, contexto, sóContagem). Avaliar a expressão avalia as duas subexpressões e
 * roda o pedido no contexto (-executeFetchRequest:error: ou, com countOnly, -countForFetchRequest:error: num NSNumber),
 * como no macOS; pedido ou contexto nil levanta NSInternalInconsistencyException com a mesma mensagem.
 * Eventos do CloudKit: o mOS não sincroniza (CoreData_container.m), então nenhum evento nasce; as classes existem com a
 * API do macOS (o pedido guarda o critério, requestType 11, e o resultado guarda result/resultType).
 * objectWillChange (CoreData_onda12.swift): o NSManagedObject avisa o publicador do Combine antes de cada mudança de
 * valor (-willChangeValueForKey: e a forma com mutação de conjunto), pelo gancho que o Swift instala no primeiro
 * acesso ao objectWillChange. A caixa com o publicador fica num objeto associado ao objeto gerenciado.
 */
#import "cd_priv.h"

#ifndef CD_SDK_REAL
typedef unsigned long cd_assoc_policy_t;
id objc_getAssociatedObject(id object, const void *key);
void objc_setAssociatedObject(id object, const void *key, id value, cd_assoc_policy_t policy);
typedef NSUInteger NSExpressionType;
@interface NSExpression : NSObject <NSCopying>
- (id)expressionValueWithObject:(id)object context:(NSMutableDictionary *)context;
@property (readonly) NSExpressionType expressionType;
@end
typedef NSUInteger NSKeyValueSetMutationKind;
@interface NSObject (CDMOSDeclOnda12)
- (void)willChangeValueForKey:(NSString *)key withSetMutation:(NSKeyValueSetMutationKind)m usingObjects:(NSSet *)objs;
@end
#endif

/* ---------------------------------------------------------------- NSFetchRequestExpression */

@interface NSFetchRequestExpression : NSExpression
+ (NSExpression *)expressionForFetch:(NSExpression *)fetch context:(NSExpression *)context countOnly:(BOOL)countFlag;
@property (readonly, retain) NSExpression *requestExpression;
@property (readonly, retain) NSExpression *contextExpression;
@property (readonly, getter=isCountOnlyRequest) BOOL countOnlyRequest;
@end

@implementation NSFetchRequestExpression {
    NSExpression *_req, *_ctx;
    BOOL _count;
}
- (instancetype)_mos_initWithFetch:(NSExpression *)f context:(NSExpression *)c countOnly:(BOOL)n {
    if ((self = [super init])) { _req = [f retain]; _ctx = [c retain]; _count = n; }
    return self;
}
+ (NSExpression *)expressionForFetch:(NSExpression *)fetch context:(NSExpression *)context countOnly:(BOOL)countFlag {
    return [[[self alloc] _mos_initWithFetch:fetch context:context countOnly:countFlag] autorelease];
}
- (void)dealloc { [_req release]; [_ctx release]; [super dealloc]; }
- (NSExpression *)requestExpression { return _req; }
- (NSExpression *)contextExpression { return _ctx; }
- (BOOL)isCountOnlyRequest { return _count; }
- (NSExpressionType)expressionType { return (NSExpressionType)50; }   /* NSFetchRequestExpressionType */
- (id)expressionValueWithObject:(id)object context:(NSMutableDictionary *)context {
    id req = [_req expressionValueWithObject:object context:context];
    id moc = [_ctx expressionValueWithObject:object context:context];
    if (!req || !moc) {
        [NSException raise:@"NSInternalInconsistencyException" format:@"NSFetchRequestExpression could not evaluate its request or context."];
        return nil;
    }
    if (_count) {
        NSUInteger n = [moc countForFetchRequest:req error:NULL];
        return [NSNumber numberWithUnsignedLong:n];
    }
    return [moc executeFetchRequest:req error:NULL];
}
- (NSString *)description {
    return [NSString stringWithFormat:@"FETCH(%@, %@, %@)", _req, _ctx, _count ? @"YES" : @"NO"];
}
- (NSString *)predicateFormat { return [self description]; }
- (BOOL)isEqual:(id)o {
    if (o == self) return YES;
    if (![o isKindOfClass:[NSFetchRequestExpression class]]) return NO;
    NSFetchRequestExpression *x = o;
    if (x->_count != _count) return NO;
    if (_req != x->_req && ![_req isEqual:x->_req]) return NO;
    return _ctx == x->_ctx || [_ctx isEqual:x->_ctx];
}
- (NSUInteger)hash { return [_req hash] ^ ([_ctx hash] << 1) ^ (NSUInteger)_count; }
- (id)copyWithZone:(NSZone *)zone {
    return [[NSFetchRequestExpression alloc] _mos_initWithFetch:_req context:_ctx countOnly:_count];
}
- (id)copy { return [self copyWithZone:NULL]; }
@end

/* ---------------------------------------------------------------- eventos do NSPersistentCloudKitContainer */

@interface NSPersistentCloudKitContainerEvent : NSObject <NSCopying>
@property (readonly, copy) NSUUID *identifier;
@property (readonly, copy) NSString *storeIdentifier;
@property (readonly) NSInteger type;       /* NSPersistentCloudKitContainerEventType: setup 0, import 1, export 2 */
@property (readonly, copy) NSDate *startDate;
@property (readonly, copy) NSDate *endDate;
@property (readonly) BOOL succeeded;
@property (readonly, copy) NSError *error;
@end
@implementation NSPersistentCloudKitContainerEvent
@synthesize identifier = _ident, storeIdentifier = _store, type = _type, startDate = _start, endDate = _end,
    succeeded = _ok, error = _err;
- (void)dealloc { [_ident release]; [_store release]; [_start release]; [_end release]; [_err release]; [super dealloc]; }
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }   /* imutável */
- (NSString *)description {
    static const char *const nomes[] = { "Setup", "Import", "Export" };
    const char *t = _type >= 0 && _type <= 2 ? nomes[_type] : "Unknown";
    return [NSString stringWithFormat:@"<NSPersistentCloudKitContainerEvent: %p> { type: %s store: %@ started: %@ ended: %@ succeeded: %@ error: %@ }",
        self, t, _store, _start, _end, _ok ? @"YES" : @"NO", _err];
}
@end

@interface NSPersistentCloudKitContainerEventResult : NSPersistentStoreResult
@property (readonly, retain) id result;
@property (readonly) NSInteger resultType;   /* NSPersistentCloudKitContainerEventResultType: events 0, countEvents 1 */
@end
@implementation NSPersistentCloudKitContainerEventResult
@synthesize result = _result, resultType = _rtype;
- (instancetype)_mos_initWithResult:(id)r type:(NSInteger)t {
    if ((self = [super init])) { _result = [r retain]; _rtype = t; }
    return self;
}
- (void)dealloc { [_result release]; [super dealloc]; }
@end

@interface NSPersistentCloudKitContainerEventRequest : NSPersistentStoreRequest
@property NSInteger resultType;
+ (instancetype)fetchEventsAfterDate:(NSDate *)date;
+ (instancetype)fetchEventsAfterEvent:(NSPersistentCloudKitContainerEvent *)event;
+ (instancetype)fetchEventsMatchingFetchRequest:(NSFetchRequest *)fetchRequest;
+ (NSFetchRequest *)fetchRequestForEvents;
@end
@implementation NSPersistentCloudKitContainerEventRequest {
    NSDate *_after;
    NSPersistentCloudKitContainerEvent *_afterEvent;
    NSFetchRequest *_fr;
}
@synthesize resultType = _rtype;
- (void)_mos_setDate:(NSDate *)d event:(NSPersistentCloudKitContainerEvent *)e fetch:(NSFetchRequest *)f {
    [_after release]; _after = [d copy];
    [_afterEvent release]; _afterEvent = [e retain];
    [_fr release]; _fr = [f retain];
}
+ (instancetype)fetchEventsAfterDate:(NSDate *)date {
    NSPersistentCloudKitContainerEventRequest *r = [[[self alloc] init] autorelease];
    [r _mos_setDate:date event:nil fetch:nil];
    return r;
}
+ (instancetype)fetchEventsAfterEvent:(NSPersistentCloudKitContainerEvent *)event {
    NSPersistentCloudKitContainerEventRequest *r = [[[self alloc] init] autorelease];
    [r _mos_setDate:nil event:event fetch:nil];
    return r;
}
+ (instancetype)fetchEventsMatchingFetchRequest:(NSFetchRequest *)fetchRequest {
    NSPersistentCloudKitContainerEventRequest *r = [[[self alloc] init] autorelease];
    [r _mos_setDate:nil event:nil fetch:fetchRequest];
    return r;
}
/* o pedido de busca da entidade dos eventos (o mesmo nome de entidade do macOS) */
+ (NSFetchRequest *)fetchRequestForEvents {
    return [NSFetchRequest fetchRequestWithEntityName:@"NSPersistentCloudKitContainerEvent"];
}
- (NSUInteger)requestType { return 11; }
- (id)copyWithZone:(NSZone *)zone {
    NSPersistentCloudKitContainerEventRequest *c = [[[self class] alloc] init];
    c.affectedStores = self.affectedStores;
    c.resultType = _rtype;
    [c _mos_setDate:_after event:_afterEvent fetch:_fr];
    return c;
}
- (void)dealloc { [_after release]; [_afterEvent release]; [_fr release]; [super dealloc]; }
@end

/* ---------------------------------------------------------------- objectWillChange (gancho do overlay Swift) */

static void (*volatile cd_owc_hook)(NSObject *caixa);
static char cd_owc_chave;
static volatile int cd_owc_trava;

void cd_mos_object_will_change_install(void (*hook)(NSObject *caixa)) { cd_owc_hook = hook; }

/* a caixa do objeto (com nova != nil, guarda nova se ainda não houver uma); devolve a que ficou */
NSObject *cd_mos_object_will_change_box(NSManagedObject *objeto, NSObject *nova) {
    while (__atomic_exchange_n(&cd_owc_trava, 1, __ATOMIC_ACQUIRE)) {}
    NSObject *c = objc_getAssociatedObject(objeto, &cd_owc_chave);
    if (!c && nova) {
        objc_setAssociatedObject(objeto, &cd_owc_chave, nova, 1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */);
        c = nova;
    }
    __atomic_store_n(&cd_owc_trava, 0, __ATOMIC_RELEASE);
    return c;
}

static void cd_owc_avisa(NSManagedObject *o) {
    void (*f)(NSObject *) = cd_owc_hook;
    if (!f) return;
    NSObject *c = objc_getAssociatedObject(o, &cd_owc_chave);
    if (c) f(c);
}

@implementation NSManagedObject (CDMOSObjectWillChange)
- (void)willChangeValueForKey:(NSString *)key {
    cd_owc_avisa(self);
    [super willChangeValueForKey:key];
}
- (void)willChangeValueForKey:(NSString *)key withSetMutation:(NSKeyValueSetMutationKind)m usingObjects:(NSSet *)objs {
    cd_owc_avisa(self);
    [super willChangeValueForKey:key withSetMutation:m usingObjects:objs];
}
@end
