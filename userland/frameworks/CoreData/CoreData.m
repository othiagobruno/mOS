/*
 * mOS — CoreData.framework (Mach-O, em /System/Library/Frameworks): modelo, coordenador, objetos e contexto.
 * O contêiner, as descrições de loja, a política de merge e as constantes estão em CoreData_container.m; migração,
 * descrições de propriedade, pedidos em lote, histórico e o NSFetchedResultsController em CoreData_extra.m.
 *
 * Loja: NSSQLiteStoreType grava o SQLite do libSystem (tabelas mos_object e mos_attr, coredata_store.inc, chamado pelas
 * funções moscd_* de cd_api.h). Binary e XML gravam o mesmo SQLite no caminho pedido (o formato não é o da Apple).
 * NSInMemoryStoreType não toca disco. Um arquivo MOSCD1 antigo é migrado na abertura.
 *
 * Como no macOS, a loja só muda no -save: do contexto. Até lá as mudanças ficam no objeto (valores e chaves sujas) e no
 * contexto (inseridos, atualizados, apagados); o fetch junta a loja com as mudanças pendentes (includesPendingChanges),
 * -rollback descarta e -save grava tudo numa transação e avisa (NSManagedObjectContextDidSaveNotification).
 *
 * O que falta: o mOS não lê modelos compilados (.momd/.mom). Sem modelo, a entidade é criada pelo nome e a classe vem do
 * registro entidade -> classe (a subclasse que chamou +entity, -initWithContext: ou +fetchRequest) ou do nome. Os
 * acessores @NSManaged/@dynamic saem de +resolveInstanceMethod: pelas propriedades ObjC declaradas na subclasse.
 * Relacionamentos guardam o id do destino; o inverso só é mantido pelo app. Faults não existem: o objeto lê a loja na
 * hora. performBlock: roda na hora, na thread de quem chamou.
 * tools/build-frameworks-objc.sh; teste: tools/coredata_dylib_hosttest.sh (compara com o Core Data do macOS).
 */
#import "cd_priv.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ---------------------------------------------------------------- erros e caminhos */

id cd_error(NSInteger code, NSString *msg) {
    NSDictionary *ui = msg ? [NSDictionary dictionaryWithObject:msg forKey:NSLocalizedDescriptionKey] : nil;
    return [NSError errorWithDomain:NSCocoaErrorDomain code:code userInfo:ui];
}
void cd_fail(id *error, NSInteger code, NSString *msg) {
    if (error) *error = cd_error(code, msg);
}
const char *cd_path(id url) {
    if (!url) return 0;
    if ([url isKindOfClass:[NSString class]]) return [(NSString *)url UTF8String];
    if ([url respondsToSelector:@selector(path)]) {
        id p = [url path];
        if ([p isKindOfClass:[NSString class]]) return [(NSString *)p UTF8String];
    }
    return 0;
}

/* ---------------------------------------------------------------- registro de modelos e classes */

static NSMutableArray *cd_models;          /* modelos com entidades, para +[NSManagedObject entity] */
static NSMutableDictionary *cd_classes;    /* nome da entidade -> subclasse de NSManagedObject */
static NSMutableDictionary *cd_adhoc;      /* entidades criadas pelo nome quando não há modelo */

void cd_register_model(NSManagedObjectModel *m) {
    if (!m) return;
    if (!cd_models) cd_models = [[NSMutableArray alloc] init];
    if ([cd_models indexOfObjectIdenticalTo:m] == (NSUInteger)NSNotFound) [cd_models addObject:m];
}
NSString *cd_entity_name_for_class(Class c) {
    NSString *n = NSStringFromClass(c);
    NSRange r = [n rangeOfString:@"."];
    /* classe Swift sem @objc(Nome): "Modulo.Item" -> "Item" (o nome que o Xcode dá à entidade) */
    while (r.length) {
        n = [n substringFromIndex:r.location + 1];
        r = [n rangeOfString:@"."];
    }
    return n;
}
static void cd_note_class(NSString *entity, Class c) {
    if (!entity || !c || c == [NSManagedObject class]) return;
    if (!cd_classes) cd_classes = [[NSMutableDictionary alloc] init];
    if (![cd_classes objectForKey:entity]) [cd_classes setObject:c forKey:entity];
}
static BOOL cd_is_mo_class(Class c) {
    return c && [c isSubclassOfClass:[NSManagedObject class]];
}
Class cd_class_for_entity(NSEntityDescription *e) {
    NSString *cn = e.managedObjectClassName;
    Class c;
    if (cn && ![cn isEqualToString:@"NSManagedObject"]) {
        c = NSClassFromString(cn);
        if (cd_is_mo_class(c)) return c;
    }
    if (e.name) {
        c = [cd_classes objectForKey:e.name];
        if (c) return c;
        c = NSClassFromString(e.name);
        if (cd_is_mo_class(c)) return c;
    }
    return [NSManagedObject class];
}
static NSEntityDescription *cd_adhoc_entity(NSString *name) {
    NSEntityDescription *e;
    if (!name) return nil;
    if (!cd_adhoc) cd_adhoc = [[NSMutableDictionary alloc] init];
    e = [cd_adhoc objectForKey:name];
    if (!e) {
        e = [[NSEntityDescription alloc] init];
        e.name = name;
        [cd_adhoc setObject:e forKey:name];
        [e release];
    }
    return e;
}
static NSManagedObjectModel *cd_model_of_ctx(NSManagedObjectContext *ctx) {
    for (NSManagedObjectContext *c = ctx; c; c = c.parentContext)
        if (c.persistentStoreCoordinator) return c.persistentStoreCoordinator.managedObjectModel;
    return nil;
}
static NSEntityDescription *cd_entity_named(NSString *name, NSManagedObjectContext *ctx) {
    NSEntityDescription *e = nil;
    if (!name) return nil;
    e = [[cd_model_of_ctx(ctx) entitiesByName] objectForKey:name];
    if (e) return e;
    for (NSManagedObjectModel *m in cd_models) {
        e = [[m entitiesByName] objectForKey:name];
        if (e) return e;
    }
    return cd_adhoc_entity(name);
}

/* ---------------------------------------------------------------- NSEntityDescription */

@implementation NSEntityDescription {
    NSEntityDescription *_super;
}
@synthesize name = _name, managedObjectClassName = _cls, abstract = _abstract, properties = _props, subentities = _subs,
    managedObjectModel = _model, userInfo = _userInfo, uniquenessConstraints = _uniq, indexes = _indexes,
    renamingIdentifier = _renaming, versionHashModifier = _vhm, coreSpotlightDisplayNameExpression = _spot;
- (instancetype)init {
    if ((self = [super init])) _cls = [@"NSManagedObject" copy];
    return self;
}
- (void)dealloc {
    [_name release]; [_cls release]; [_props release]; [_subs release]; [_userInfo release]; [_uniq release];
    [_indexes release]; [_renaming release]; [_vhm release]; [_spot release];
    [super dealloc];
}
+ (instancetype)entityForName:(NSString *)name inManagedObjectContext:(NSManagedObjectContext *)ctx {
    return cd_entity_named(name, ctx);
}
+ (id)insertNewObjectForEntityForName:(NSString *)name inManagedObjectContext:(NSManagedObjectContext *)ctx {
    NSEntityDescription *e = [self entityForName:name inManagedObjectContext:ctx];
    Class cls = cd_class_for_entity(e);
    return [[[cls alloc] initWithEntity:e insertIntoManagedObjectContext:ctx] autorelease];
}
- (void)setProperties:(NSArray *)p {
    NSArray *c = [p copy];
    for (NSPropertyDescription *d in c) if ([d respondsToSelector:@selector(setEntity:)]) d.entity = self;
    [_props release];
    _props = c;
}
- (void)setSubentities:(NSArray *)s {
    NSArray *c = [s copy];
    for (NSEntityDescription *e in c) e->_super = self;
    [_subs release];
    _subs = c;
}
- (NSEntityDescription *)superentity { return _super; }
- (NSDictionary *)propertiesByName {
    NSMutableDictionary *d = _super ? [[[_super propertiesByName] mutableCopy] autorelease] : [NSMutableDictionary dictionary];
    for (NSPropertyDescription *p in _props) if (p.name) [d setObject:p forKey:p.name];
    return d;
}
static NSDictionary *cd_props_of_kind(NSEntityDescription *e, Class k) {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    NSDictionary *all = [e propertiesByName];
    for (NSString *key in [all allKeys]) {
        id p = [all objectForKey:key];
        if ([p isKindOfClass:k]) [d setObject:p forKey:key];
    }
    return d;
}
- (NSDictionary *)attributesByName { return cd_props_of_kind(self, [NSAttributeDescription class]); }
- (NSDictionary *)relationshipsByName { return cd_props_of_kind(self, [NSRelationshipDescription class]); }
- (NSArray *)relationshipsWithDestinationEntity:(NSEntityDescription *)e {
    NSMutableArray *r = [NSMutableArray array];
    for (NSRelationshipDescription *d in [[self relationshipsByName] allValues]) if (d.destinationEntity == e) [r addObject:d];
    return r;
}
- (NSDictionary *)subentitiesByName {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (NSEntityDescription *e in _subs) if (e.name) [d setObject:e forKey:e.name];
    return d;
}
- (BOOL)isKindOfEntity:(NSEntityDescription *)e {
    for (NSEntityDescription *x = self; x; x = x->_super)
        if (x == e || (x.name && e.name && [x.name isEqualToString:e.name])) return YES;
    return NO;
}
- (Class)_mos_class { return cd_class_for_entity(self); }
- (id)copyWithZone:(NSZone *)zone {
    NSEntityDescription *c = [[NSEntityDescription alloc] init];
    NSMutableArray *ps = [NSMutableArray array];
    c.name = _name; c.managedObjectClassName = _cls; c.abstract = _abstract; c.userInfo = _userInfo;
    c.uniquenessConstraints = _uniq; c.indexes = _indexes; c.renamingIdentifier = _renaming;
    for (id p in _props) [ps addObject:[[p copy] autorelease]];
    c.properties = ps;
    return c;
}
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)n {
    return [(_props ? _props : [NSArray array]) countByEnumeratingWithState:st objects:buf count:n];
}
- (NSString *)description {
    return [NSString stringWithFormat:@"(<NSEntityDescription: %p>) name %@, managedObjectClassName %@", self, _name, _cls];
}
@end

/* ---------------------------------------------------------------- NSManagedObjectModel */

@implementation NSManagedObjectModel {
    NSMutableDictionary *_confs;
}
@synthesize entities = _entities, versionIdentifiers = _versions, localizationDictionary = _loc;
- (void)dealloc { [_entities release]; [_confs release]; [_versions release]; [_loc release]; [super dealloc]; }
- (instancetype)initWithContentsOfURL:(id)url { (void)url; return [self init]; }   /* .mom compilado: não lido */
+ (instancetype)mergedModelFromBundles:(NSArray *)bundles { (void)bundles; return [[[self alloc] init] autorelease]; }
+ (instancetype)mergedModelFromBundles:(NSArray *)bundles forStoreMetadata:(NSDictionary *)m { return [self mergedModelFromBundles:bundles]; }
+ (instancetype)modelByMergingModels:(NSArray *)models {
    NSManagedObjectModel *m = [[[self alloc] init] autorelease];
    NSMutableArray *all = [NSMutableArray array];
    for (NSManagedObjectModel *x in models) if (x.entities) [all addObjectsFromArray:x.entities];
    m.entities = all;
    return m;
}
+ (instancetype)modelByMergingModels:(NSArray *)models forStoreMetadata:(NSDictionary *)md { return [self modelByMergingModels:models]; }
- (void)setEntities:(NSArray *)e {
    NSArray *c = [e copy];
    for (NSEntityDescription *x in c) x.managedObjectModel = self;
    [_entities release];
    _entities = c;
    if (c.count) cd_register_model(self);
}
- (NSDictionary *)entitiesByName {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (NSEntityDescription *e in _entities) if (e.name) [d setObject:e forKey:e.name];
    return d;
}
- (NSArray *)configurations { return _confs ? [_confs allKeys] : [NSArray array]; }
- (NSArray *)entitiesForConfiguration:(NSString *)c {
    NSArray *r = c ? [_confs objectForKey:c] : nil;
    return r ? r : (c ? nil : _entities);
}
- (void)setEntities:(NSArray *)e forConfiguration:(NSString *)c {
    if (!c) return;
    if (!_confs) _confs = [[NSMutableDictionary alloc] init];
    [_confs setObject:e ? e : [NSArray array] forKey:c];
}
- (NSDictionary *)entityVersionHashesByName {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (NSEntityDescription *e in _entities)
        if (e.name) [d setObject:[NSData dataWithBytes:e.name.UTF8String length:strlen(e.name.UTF8String)] forKey:e.name];
    return d;
}
- (BOOL)isConfiguration:(NSString *)c compatibleWithStoreMetadata:(NSDictionary *)m { return YES; }
- (NSString *)versionChecksum { return @""; }
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)n {
    return [(_entities ? _entities : [NSArray array]) countByEnumeratingWithState:st objects:buf count:n];
}
@end

/* ---------------------------------------------------------------- NSPersistentStoreCoordinator */

@implementation NSPersistentStoreCoordinator {
    NSMutableArray *_stores;
}
@synthesize managedObjectModel = _managedObjectModel, name = _name;
static NSMutableDictionary *cd_store_classes;
- (instancetype)init { return [self initWithManagedObjectModel:nil]; }
- (instancetype)initWithManagedObjectModel:(NSManagedObjectModel *)model {
    if ((self = [super init])) {
        _managedObjectModel = [model retain];
        _stores = [[NSMutableArray alloc] init];
        cd_register_model(model);
    }
    return self;
}
- (void)dealloc {
    for (NSPersistentStore *s in _stores) {
        if ([s _mos_store]) moscd_close([s _mos_store]);
        [s _mos_setStore:0 type:nil];
    }
    [_stores release]; [_managedObjectModel release]; [_name release];
    [super dealloc];
}
- (NSArray *)persistentStores { return [[_stores copy] autorelease]; }
- (NSPersistentStore *)_mos_storeObject { return _stores.count ? [_stores objectAtIndex:0] : nil; }
- (cd_store *)mos_store { return [[self _mos_storeObject] _mos_store]; }
+ (NSDictionary *)registeredStoreTypes {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    [d setObject:[NSPersistentStore class] forKey:NSSQLiteStoreType];
    [d setObject:[NSPersistentStore class] forKey:NSInMemoryStoreType];
    [d setObject:[NSPersistentStore class] forKey:NSBinaryStoreType];
    [d setObject:[NSPersistentStore class] forKey:NSXMLStoreType];
    for (id k in [cd_store_classes allKeys]) [d setObject:[cd_store_classes objectForKey:k] forKey:k];
    return d;
}
+ (void)registerStoreClass:(Class)c forStoreType:(NSString *)t {
    if (!t) return;
    if (!cd_store_classes) cd_store_classes = [[NSMutableDictionary alloc] init];
    if (c) [cd_store_classes setObject:c forKey:t]; else [cd_store_classes removeObjectForKey:t];
}
static BOOL cd_known_type(NSString *t) {
    return [t isEqual:NSSQLiteStoreType] || [t isEqual:NSInMemoryStoreType] || [t isEqual:NSBinaryStoreType] || [t isEqual:NSXMLStoreType];
}
static void cd_post(NSString *name, id obj, NSDictionary *info) {
    [[NSNotificationCenter defaultCenter] postNotificationName:name object:obj userInfo:info];
}
- (id)addPersistentStoreWithType:(NSString *)type configuration:(NSString *)conf URL:(id)url options:(NSDictionary *)opts error:(id *)error {
    const char *path = cd_path(url);
    cd_store *st;
    NSPersistentStore *store;
    if (error) *error = nil;
    if (!type) type = NSSQLiteStoreType;
    if (!cd_known_type(type)) {   /* como no macOS: exceção, não erro */
        [NSException raise:NSInvalidArgumentException format:@"Unsupported store type."];
        return nil;
    }
    if (![type isEqual:NSInMemoryStoreType]) {
        if (!path || !path[0]) {
            cd_fail(error, CDErrPersistentStoreOpen, @"a loja precisa de uma URL de arquivo");
            return nil;
        }
        for (NSPersistentStore *s in _stores)
            if (s.URL && cd_path(s.URL) && !strcmp(cd_path(s.URL), path)) {
                cd_fail(error, 134081, @"a loja já foi acrescentada a este coordenador");
                return nil;
            }
        st = moscd_open_file(path);
    } else st = moscd_open_memory();
    if (!st) {
        cd_fail(error, CDErrPersistentStoreOpen, @"não foi possível abrir a loja do Core Data");
        return nil;
    }
    store = [[[NSPersistentStore alloc] initWithPersistentStoreCoordinator:self configurationName:conf
                                                                       URL:url ? ([url isKindOfClass:[NSString class]] ? [NSURL fileURLWithPath:url] : url) : nil
                                                                   options:opts] autorelease];
    [store _mos_setStore:st type:type];
    [store loadMetadata:0];
    if ([[opts objectForKey:@"NSReadOnlyPersistentStoreOption"] boolValue]) store.readOnly = YES;
    [_stores addObject:store];
    cd_post(@"NSPersistentStoreCoordinatorStoresDidChangeNotification", self,
            [NSDictionary dictionaryWithObject:[NSArray arrayWithObject:store] forKey:@"added"]);
    return store;
}
- (void)addPersistentStoreWithDescription:(NSPersistentStoreDescription *)desc completionHandler:(void (^)(id, id))block {
    id err = nil;
    [self addPersistentStoreWithType:desc.type configuration:desc.configuration URL:desc.URL options:desc.options error:&err];
    if (block) block(desc, err);
}
- (BOOL)removePersistentStore:(NSPersistentStore *)store error:(id *)error {
    if (error) *error = nil;
    if (!store || [_stores indexOfObjectIdenticalTo:store] == (NSUInteger)NSNotFound) {
        cd_fail(error, CDErrPersistentStoreOperation, @"a loja não pertence a este coordenador");
        return NO;
    }
    [store retain];
    if ([store _mos_store]) moscd_close([store _mos_store]);
    [store _mos_setStore:0 type:nil];
    [_stores removeObjectIdenticalTo:store];
    cd_post(@"NSPersistentStoreCoordinatorStoresDidChangeNotification", self,
            [NSDictionary dictionaryWithObject:[NSArray arrayWithObject:store] forKey:@"removed"]);
    [store release];
    return YES;
}
- (NSPersistentStore *)persistentStoreForURL:(NSURL *)url {
    const char *p = cd_path(url);
    for (NSPersistentStore *s in _stores) if (p && cd_path(s.URL) && !strcmp(cd_path(s.URL), p)) return s;
    return nil;
}
- (NSURL *)URLForPersistentStore:(NSPersistentStore *)store { return store.URL; }
- (BOOL)setURL:(NSURL *)url forPersistentStore:(NSPersistentStore *)store { store.URL = url; return YES; }
- (NSDictionary *)metadataForPersistentStore:(NSPersistentStore *)store { return store.metadata; }
- (void)setMetadata:(NSDictionary *)m forPersistentStore:(NSPersistentStore *)store { store.metadata = m; }
- (id)managedObjectIDForURIRepresentation:(NSURL *)url {
    /* x-coredata://<UUID da loja>/<Entidade>/p<id> */
    NSString *s = [url respondsToSelector:@selector(absoluteString)] ? [url absoluteString] : nil;
    NSArray *parts;
    NSString *uuid, *ent, *pk;
    if (![s hasPrefix:@"x-coredata://"]) return nil;
    parts = [[s substringFromIndex:13] componentsSeparatedByString:@"/"];
    if (parts.count != 3) return nil;
    uuid = [parts objectAtIndex:0]; ent = [parts objectAtIndex:1]; pk = [parts objectAtIndex:2];
    if (![pk hasPrefix:@"p"]) return nil;
    for (NSPersistentStore *st in _stores)
        if ([st.identifier isEqualToString:uuid]) {
            NSEntityDescription *e = [[_managedObjectModel entitiesByName] objectForKey:ent];
            if (!e) e = cd_adhoc_entity(ent);
            return [[[NSManagedObjectID alloc] _mos_initWithEntity:e oid:(unsigned long)[[pk substringFromIndex:1] longLongValue] store:st] autorelease];
        }
    return nil;
}
- (id)managedObjectIDFromUTF8String:(const char *)s length:(NSUInteger)n {
    NSString *str = [NSString stringWithUTF8String:s];
    return [self managedObjectIDForURIRepresentation:[NSURL URLWithString:str]];
}
+ (NSDictionary *)metadataForPersistentStoreOfType:(NSString *)type URL:(NSURL *)url options:(NSDictionary *)o error:(id *)error {
    return [NSPersistentStore metadataForPersistentStoreWithURL:url error:error];
}
+ (NSDictionary *)metadataForPersistentStoreOfType:(NSString *)type URL:(NSURL *)url error:(id *)error {
    return [NSPersistentStore metadataForPersistentStoreWithURL:url error:error];
}
+ (BOOL)setMetadata:(NSDictionary *)m forPersistentStoreOfType:(NSString *)type URL:(NSURL *)url options:(NSDictionary *)o error:(id *)error {
    NSPersistentStoreCoordinator *c = [[[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:nil] autorelease];
    NSPersistentStore *s = [c addPersistentStoreWithType:type configuration:nil URL:url options:o error:error];
    if (!s) return NO;
    s.metadata = m;
    return [c removePersistentStore:s error:error];
}
+ (BOOL)setMetadata:(NSDictionary *)m forPersistentStoreOfType:(NSString *)type URL:(NSURL *)url error:(id *)error {
    return [self setMetadata:m forPersistentStoreOfType:type URL:url options:nil error:error];
}
static void cd_unlink_sqlite(const char *p) {
    char b[1100];
    if (!p) return;
    remove(p);
    snprintf(b, sizeof b, "%s-wal", p); remove(b);
    snprintf(b, sizeof b, "%s-shm", p); remove(b);
    snprintf(b, sizeof b, "%s-journal", p); remove(b);
}
- (BOOL)destroyPersistentStoreAtURL:(NSURL *)url withType:(NSString *)type options:(NSDictionary *)o error:(id *)error {
    NSPersistentStore *s = [self persistentStoreForURL:url];
    if (error) *error = nil;
    if (s) [self removePersistentStore:s error:0];
    if (![type isEqual:NSInMemoryStoreType] && cd_path(url)) {
        /* como no macOS, o arquivo fica, vazio (uma loja SQLite sem tabelas); só o conteúdo some */
        FILE *f;
        cd_unlink_sqlite(cd_path(url));
        f = fopen(cd_path(url), "w");
        if (f) fclose(f);
    }
    return YES;
}
- (BOOL)replacePersistentStoreAtURL:(NSURL *)dst destinationOptions:(NSDictionary *)dopts withPersistentStoreFromURL:(NSURL *)src
                      sourceOptions:(NSDictionary *)sopts storeType:(NSString *)type error:(id *)error {
    NSString *sp, *dp;
    if (error) *error = nil;
    if ([type isEqual:NSInMemoryStoreType]) return YES;
    if (!cd_path(src) || !cd_path(dst)) { cd_fail(error, CDErrPersistentStoreOperation, @"URL de loja inválida"); return NO; }
    sp = [NSString stringWithUTF8String:cd_path(src)];
    dp = [NSString stringWithUTF8String:cd_path(dst)];
    if ([sp isEqualToString:dp]) return YES;
    cd_unlink_sqlite(dp.UTF8String);
    if (![[NSFileManager defaultManager] copyItemAtPath:sp toPath:dp error:0]) {
        cd_fail(error, CDErrPersistentStoreOperation, @"não foi possível copiar a loja");
        return NO;
    }
    return YES;
}
- (NSPersistentStore *)migratePersistentStore:(NSPersistentStore *)store toURL:(NSURL *)url options:(NSDictionary *)o
                                     withType:(NSString *)type error:(id *)error {
    NSString *t = store.type;
    if (![t isEqual:NSInMemoryStoreType] && ![type isEqual:NSInMemoryStoreType])
        if (![self replacePersistentStoreAtURL:url destinationOptions:o withPersistentStoreFromURL:store.URL sourceOptions:store.options storeType:type error:error])
            return nil;
    if (![self removePersistentStore:store error:error]) return nil;
    return [self addPersistentStoreWithType:type configuration:nil URL:url options:o error:error];
}
- (void)performBlock:(void (^)(void))block { if (block) block(); }
- (void)performBlockAndWait:(void (^)(void))block { if (block) block(); }
- (void)lock {}
- (void)unlock {}
- (BOOL)tryLock { return YES; }
- (id)currentPersistentHistoryTokenFromStores:(NSArray *)stores {
    Class c = NSClassFromString(@"NSPersistentHistoryToken");
    return c ? [[[c alloc] init] autorelease] : nil;
}
- (id)executeRequest:(id)req withContext:(NSManagedObjectContext *)ctx error:(id *)error {
    return [ctx executeRequest:req error:error];
}
@end

/* ---------------------------------------------------------------- NSFetchRequest */

static NSManagedObjectContext *cd_current_ctx;    /* o contexto do performBlock: em curso, para -[NSFetchRequest execute:] */

@implementation NSFetchRequest {
    NSString *_entityName;
}
@synthesize entity = _entity, predicate = _predicate, sortDescriptors = _sortDescriptors, fetchLimit = _fetchLimit,
    fetchOffset = _fetchOffset, fetchBatchSize = _fetchBatchSize, resultType = _resultType,
    returnsObjectsAsFaults = _faults, includesSubentities = _subs, includesPendingChanges = _pending,
    includesPropertyValues = _values, returnsDistinctResults = _distinct, shouldRefreshRefetchedObjects = _refresh,
    propertiesToFetch = _toFetch, propertiesToGroupBy = _groupBy, relationshipKeyPathsForPrefetching = _prefetch,
    havingPredicate = _having, affectedStores = _stores;
+ (instancetype)fetchRequestWithEntityName:(NSString *)name { return [[[self alloc] initWithEntityName:name] autorelease]; }
- (instancetype)init {
    if ((self = [super init])) { _faults = YES; _subs = YES; _pending = YES; _values = YES; }
    return self;
}
- (instancetype)initWithEntityName:(NSString *)name {
    if ((self = [self init])) _entityName = [name copy];
    return self;
}
- (void)dealloc {
    [_entityName release]; [_entity release]; [_predicate release]; [_sortDescriptors release]; [_toFetch release];
    [_groupBy release]; [_prefetch release]; [_having release]; [_stores release];
    [super dealloc];
}
- (NSString *)entityName { return _entityName ? _entityName : _entity.name; }
- (void)setEntityName:(NSString *)n { NSString *c = [n copy]; [_entityName release]; _entityName = c; }
- (id)copyWithZone:(NSZone *)zone {
    NSFetchRequest *r = [[[self class] alloc] initWithEntityName:_entityName];
    r.entity = _entity; r.predicate = _predicate; r.sortDescriptors = _sortDescriptors; r.fetchLimit = _fetchLimit;
    r.fetchOffset = _fetchOffset; r.fetchBatchSize = _fetchBatchSize; r.resultType = _resultType;
    r.returnsObjectsAsFaults = _faults; r.includesSubentities = _subs; r.includesPendingChanges = _pending;
    r.includesPropertyValues = _values; r.returnsDistinctResults = _distinct; r.propertiesToFetch = _toFetch;
    r.propertiesToGroupBy = _groupBy; r.relationshipKeyPathsForPrefetching = _prefetch; r.havingPredicate = _having;
    r.affectedStores = _stores; r.shouldRefreshRefetchedObjects = _refresh;
    return r;
}
- (NSArray *)execute:(id *)error {
    if (!cd_current_ctx) { cd_fail(error, CDErrPersistentStoreOperation, @"-execute: fora de performBlock:"); return nil; }
    return [cd_current_ctx executeFetchRequest:self error:error];
}
- (NSString *)description {
    return [NSString stringWithFormat:@"<NSFetchRequest: %p> (entity: %@; predicate: (%@); sortDescriptors: (%@); type: %lu)",
            self, self.entityName, _predicate, _sortDescriptors, (unsigned long)_resultType];
}
@end

/* ---------------------------------------------------------------- NSManagedObjectID */

@implementation NSManagedObjectID {
    id _obj;                       /* fraco: o objeto é dono do id */
    id _entity;
    unsigned long _oid;
    NSPersistentStore *_store;     /* fraco */
}
- (instancetype)_mos_initWithObject:(id)obj entity:(id)entity {
    if ((self = [super init])) { _obj = obj; _entity = [entity retain]; }
    return self;
}
- (instancetype)_mos_initWithEntity:(id)entity oid:(unsigned long)oid store:(id)store {
    if ((self = [super init])) { _entity = [entity retain]; _oid = oid; _store = store; }
    return self;
}
- (void)dealloc { [_entity release]; [super dealloc]; }
- (id)_mos_object { return _obj; }
- (void)_mos_dropObject { _obj = nil; }
- (void)_mos_setObject:(id)o { _obj = o; }
- (unsigned long)_mos_oid { return _oid; }
- (void)_mos_setOID:(unsigned long)oid store:(id)store { _oid = oid; _store = store; }
- (NSEntityDescription *)entity { return _entity; }
- (id)persistentStore { return _store; }
- (BOOL)isTemporaryID { return _oid == 0; }
- (NSURL *)URIRepresentation {
    NSString *name = [_entity respondsToSelector:@selector(name)] ? [(NSEntityDescription *)_entity name] : @"Entity";
    NSString *s = _oid ? [NSString stringWithFormat:@"x-coredata://%@/%@/p%lu", _store.identifier ? _store.identifier : @"", name, _oid]
                       : [NSString stringWithFormat:@"x-coredata:///%@/t%p", name, _obj];
    return [NSURL URLWithString:s];
}
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (BOOL)isEqual:(id)o {
    NSManagedObjectID *x;
    if (o == self) return YES;
    if (![o isKindOfClass:[NSManagedObjectID class]]) return NO;
    x = o;
    if (_oid || [x _mos_oid]) return _oid == [x _mos_oid] && [x persistentStore] == _store;
    return _obj && [x _mos_object] == _obj;
}
- (NSUInteger)hash { return _oid ? _oid : (NSUInteger)_obj >> 4; }
- (NSString *)description { return [NSString stringWithFormat:@"%@", [[self URIRepresentation] absoluteString]]; }
@end

/* ---------------------------------------------------------------- valores na loja
 * A loja guarda texto, inteiro e real (mos_attr.kind 1, 2 e 3). Os outros tipos do Core Data vão como texto marcado
 * com ESC + letra + ':' (data, dados, UUID, URL, decimal, arquivo NSKeyedArchiver, relacionamento por id). */

#define CD_TAG '\x1b'
static void cd_hex(NSData *d, NSMutableString *out) {
    const unsigned char *b = d.bytes;
    for (NSUInteger i = 0; i < d.length; i++) [out appendFormat:@"%02x", b[i]];
}
static NSData *cd_unhex(const char *s) {
    size_t n = strlen(s) / 2;
    unsigned char *b = malloc(n ? n : 1);
    NSData *d;
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        sscanf(s + 2 * i, "%2x", &v);
        b[i] = (unsigned char)v;
    }
    d = [NSData dataWithBytes:b length:n];
    free(b);
    return d;
}
static BOOL cd_is(id v, const char *cls) {
    Class c = NSClassFromString([NSString stringWithUTF8String:cls]);
    return c && [v isKindOfClass:c];
}
static NSString *cd_oid_list(id coll) {
    NSMutableString *s = [NSMutableString string];
    for (id o in coll) {
        unsigned long oid = [o isKindOfClass:[NSManagedObject class]] ? [(NSManagedObject *)o _mos_oid] : 0;
        if (!oid) continue;
        if (s.length) [s appendString:@","];
        [s appendFormat:@"%lu", oid];
    }
    return s;
}
static BOOL cd_all_mo(id coll) {
    for (id o in coll) if (![o isKindOfClass:[NSManagedObject class]]) return NO;
    return YES;
}
static void cd_write(cd_store *st, unsigned long oid, NSString *key, id v) {
    const char *k = key.UTF8String;
    if (!st || !oid || !k) return;
    if (!v || [v isKindOfClass:[NSNull class]]) { moscd_set_str(st, oid, k, 0); return; }
    if ([v isKindOfClass:[NSString class]]) {
        const char *s = [(NSString *)v UTF8String];
        if (s[0] == CD_TAG) moscd_set_str(st, oid, k, [[NSString stringWithFormat:@"%cT:%@", CD_TAG, v] UTF8String]);
        else moscd_set_str(st, oid, k, s);
        return;
    }
    if (cd_is(v, "NSDecimalNumber")) { moscd_set_str(st, oid, k, [[NSString stringWithFormat:@"%cM:%@", CD_TAG, [v description]] UTF8String]); return; }
    if ([v isKindOfClass:[NSNumber class]]) {
        const char *t = [v respondsToSelector:@selector(objCType)] ? [(NSNumber *)v objCType] : 0;
        if (t && (t[0] == 'f' || t[0] == 'd')) moscd_set_f64(st, oid, k, [(NSNumber *)v doubleValue]);
        else if (t) moscd_set_i64(st, oid, k, [(NSNumber *)v longLongValue]);
        else {
            double d = [(NSNumber *)v doubleValue];
            long long i = [(NSNumber *)v longLongValue];
            if (d == (double)i) moscd_set_i64(st, oid, k, i); else moscd_set_f64(st, oid, k, d);
        }
        return;
    }
    NSMutableString *s = [NSMutableString string];
    if ([v isKindOfClass:[NSDate class]]) [s appendFormat:@"%cD:%.17g", CD_TAG, [(NSDate *)v timeIntervalSinceReferenceDate]];
    else if ([v isKindOfClass:[NSData class]]) { [s appendFormat:@"%cX:", CD_TAG]; cd_hex(v, s); }
    else if (cd_is(v, "NSUUID")) [s appendFormat:@"%cU:%@", CD_TAG, [(NSUUID *)v UUIDString]];
    else if (cd_is(v, "NSURL")) [s appendFormat:@"%cL:%@", CD_TAG, [(NSURL *)v absoluteString]];
    else if ([v isKindOfClass:[NSManagedObject class]]) [s appendFormat:@"%cR:%lu", CD_TAG, [(NSManagedObject *)v _mos_oid]];
    else if (cd_is(v, "NSOrderedSet") && cd_all_mo(v)) [s appendFormat:@"%cO:%@", CD_TAG, cd_oid_list(v)];
    else if ((cd_is(v, "NSSet") || [v isKindOfClass:[NSArray class]]) && [v count] && cd_all_mo(v))
        [s appendFormat:@"%cS:%@", CD_TAG, cd_oid_list(v)];
    else {
        /* transformable: NSKeyedArchiver (NSArray, NSDictionary, NSColor, objetos NSCoding) */
        Class ka = NSClassFromString(@"NSKeyedArchiver");
        NSData *d = ka && [ka respondsToSelector:@selector(archivedDataWithRootObject:)] ? [ka performSelector:@selector(archivedDataWithRootObject:) withObject:v] : nil;
        if (d) { [s appendFormat:@"%cK:", CD_TAG]; cd_hex(d, s); }
        else [s appendString:[v description]];
    }
    moscd_set_str(st, oid, k, s.UTF8String);
}
static id cd_ids_to_objects(NSManagedObjectContext *ctx, const char *list, int kind) {
    NSMutableArray *a = [NSMutableArray array];
    const char *p = list;
    while (p && *p) {
        char *end;
        unsigned long oid = strtoul(p, &end, 10);
        id o = oid && ctx ? [ctx _mos_objectForOID:oid entityName:nil] : nil;
        if (o) [a addObject:o];
        p = *end == ',' ? end + 1 : 0;
    }
    if (kind == 'O') {
        Class os = NSClassFromString(@"NSOrderedSet");
        return os ? [os performSelector:@selector(orderedSetWithArray:) withObject:a] : a;
    }
    return [NSSet setWithArray:a];
}
static id cd_read(cd_store *st, unsigned long oid, NSString *key, NSManagedObjectContext *ctx, unsigned long atype) {
    const char *k = key.UTF8String;
    int kind;
    if (!st || !oid || !k) return nil;
    kind = moscd_get_kind(st, oid, k);
    if (kind == 2) {
        long long i = moscd_get_i64(st, oid, k);
        if (atype == CDAttrBoolean) return [NSNumber numberWithBool:i != 0];
        if (atype == CDAttrDate) return [NSDate dateWithTimeIntervalSinceReferenceDate:(double)i];
        return [NSNumber numberWithLongLong:i];
    }
    if (kind == 3) {
        double d = moscd_get_f64(st, oid, k);
        if (atype == CDAttrDate) return [NSDate dateWithTimeIntervalSinceReferenceDate:d];
        if (atype == CDAttrFloat) return [NSNumber numberWithFloat:(float)d];
        return [NSNumber numberWithDouble:d];
    }
    if (kind == 1) {
        const char *s = moscd_get_str(st, oid, k);
        if (!s) return nil;
        if (s[0] == CD_TAG && s[1] && s[2] == ':') {
            const char *b = s + 3;
            switch (s[1]) {
            case 'T': return [NSString stringWithUTF8String:b];
            case 'D': return [NSDate dateWithTimeIntervalSinceReferenceDate:strtod(b, 0)];
            case 'X': return cd_unhex(b);
            case 'U': return [[[NSUUID alloc] initWithUUIDString:[NSString stringWithUTF8String:b]] autorelease];
            case 'L': return [NSURL URLWithString:[NSString stringWithUTF8String:b]];
            case 'M': {
                Class dn = NSClassFromString(@"NSDecimalNumber");
                return dn ? [dn performSelector:@selector(decimalNumberWithString:) withObject:[NSString stringWithUTF8String:b]] : [NSString stringWithUTF8String:b];
            }
            case 'R': return ctx ? [ctx _mos_objectForOID:strtoul(b, 0, 10) entityName:nil] : nil;
            case 'S': case 'O': {
                char *copy = strdup(b);
                id r = cd_ids_to_objects(ctx, copy, s[1]);
                free(copy);
                return r;
            }
            case 'K': {
                Class ku = NSClassFromString(@"NSKeyedUnarchiver");
                NSData *d = cd_unhex(b);
                return ku && [ku respondsToSelector:@selector(unarchiveObjectWithData:)] ? [ku performSelector:@selector(unarchiveObjectWithData:) withObject:d] : d;
            }
            }
        }
        return [NSString stringWithUTF8String:s];
    }
    return nil;
}

/* ---------------------------------------------------------------- NSManagedObject */

/* acessores de @NSManaged/@dynamic: cada propriedade ObjC sem variável (sem 'V' nos atributos) de uma subclasse vira
 * getter/setter que passa por -valueForKey:/-setValue:forKey: (o mesmo caminho do KVC e do NSPredicate) */
static NSString *cd_key_of_getter(SEL s) { return [NSString stringWithUTF8String:sel_getName(s)]; }
static NSString *cd_key_of_setter(SEL s) {
    const char *n = sel_getName(s);
    size_t len = strlen(n);
    char b[256];
    if (len < 5 || len - 4 >= sizeof b || strncmp(n, "set", 3) || n[len - 1] != ':') return nil;
    memcpy(b, n + 3, len - 4);
    b[len - 4] = 0;
    return [NSString stringWithUTF8String:b];
}
static id cd_get_o(id self, SEL s) { return [self valueForKey:cd_key_of_getter(s)]; }
static long long cd_get_q(id self, SEL s) { return [[self valueForKey:cd_key_of_getter(s)] longLongValue]; }
static int cd_get_i(id self, SEL s) { return [[self valueForKey:cd_key_of_getter(s)] intValue]; }
static short cd_get_s(id self, SEL s) { return (short)[[self valueForKey:cd_key_of_getter(s)] intValue]; }
static signed char cd_get_c(id self, SEL s) { return (signed char)[[self valueForKey:cd_key_of_getter(s)] intValue]; }
static _Bool cd_get_B(id self, SEL s) { return [[self valueForKey:cd_key_of_getter(s)] boolValue] ? 1 : 0; }
static double cd_get_d(id self, SEL s) { return [[self valueForKey:cd_key_of_getter(s)] doubleValue]; }
static float cd_get_f(id self, SEL s) { return [[self valueForKey:cd_key_of_getter(s)] floatValue]; }
static NSString *cd_setter_key(id self, SEL s) {
    NSString *k = cd_key_of_setter(s);
    NSString *lower;
    if (!k.length) return k;
    lower = [[[k substringToIndex:1] lowercaseString] stringByAppendingString:[k substringFromIndex:1]];
    if (class_getProperty(object_getClass(self), lower.UTF8String) || !class_getProperty(object_getClass(self), k.UTF8String)) return lower;
    return k;
}
static void cd_set_o(id self, SEL s, id v) { [self setValue:v forKey:cd_setter_key(self, s)]; }
static void cd_set_q(id self, SEL s, long long v) { [self setValue:[NSNumber numberWithLongLong:v] forKey:cd_setter_key(self, s)]; }
static void cd_set_i(id self, SEL s, int v) { [self setValue:[NSNumber numberWithInt:v] forKey:cd_setter_key(self, s)]; }
static void cd_set_s(id self, SEL s, short v) { [self setValue:[NSNumber numberWithShort:v] forKey:cd_setter_key(self, s)]; }
static void cd_set_c(id self, SEL s, signed char v) { [self setValue:[NSNumber numberWithBool:v != 0] forKey:cd_setter_key(self, s)]; }
static void cd_set_B(id self, SEL s, _Bool v) { [self setValue:[NSNumber numberWithBool:v] forKey:cd_setter_key(self, s)]; }
static void cd_set_d(id self, SEL s, double v) { [self setValue:[NSNumber numberWithDouble:v] forKey:cd_setter_key(self, s)]; }
static void cd_set_f(id self, SEL s, float v) { [self setValue:[NSNumber numberWithFloat:v] forKey:cd_setter_key(self, s)]; }

/* a propriedade é @dynamic/@NSManaged: declarada numa subclasse de NSManagedObject e sem variável de instância */
static objc_property_t cd_dynamic_prop(Class cls, const char *name) {
    objc_property_t p;
    const char *a;
    if (!cls || !name || !name[0]) return 0;
    p = class_getProperty(cls, name);
    if (!p) return 0;
    a = property_getAttributes(p);
    if (!a) return 0;
    for (const char *q = a; *q; q++)
        if (*q == ',' && q[1] == 'V') return 0;
    return p;
}
static char cd_prop_type(objc_property_t p) {
    const char *a = property_getAttributes(p);
    return a && a[0] == 'T' ? a[1] : '@';
}
static BOOL cd_class_has_dynamic(Class cls, NSString *key) {
    return cls != [NSManagedObject class] && cd_dynamic_prop(cls, key.UTF8String) != 0;
}

@implementation NSManagedObject {
    NSMutableDictionary *_values;   /* valores lidos ou escritos (NSNull = nil explícito) */
    NSMutableArray *_dirty;         /* chaves mudadas desde o último save */
    NSMutableDictionary *_committed;/* valor anterior das chaves sujas */
    NSEntityDescription *_entity;
    NSManagedObjectContext *_ctx;   /* fraco */
    cd_store *_st;
    unsigned long _oid;
    BOOL _deleted, _pendingInsert;
    NSManagedObjectID *_mid;
}
+ (BOOL)resolveInstanceMethod:(SEL)sel {
    const char *n = sel_getName(sel);
    size_t len = n ? strlen(n) : 0;
    objc_property_t p;
    if (self != [NSManagedObject class] && len && n[len - 1] == ':') {
        NSString *k = cd_key_of_setter(sel);
        NSString *lower = k.length ? [[[k substringToIndex:1] lowercaseString] stringByAppendingString:[k substringFromIndex:1]] : nil;
        p = lower ? cd_dynamic_prop(self, lower.UTF8String) : 0;
        if (!p && k) p = cd_dynamic_prop(self, k.UTF8String);
        if (p && strchr(n, ':') == n + len - 1) {
            switch (cd_prop_type(p)) {
            case 'q': case 'l': case 'Q': case 'L': return class_addMethod(self, sel, (IMP)cd_set_q, "v@:q");
            case 'i': case 'I': return class_addMethod(self, sel, (IMP)cd_set_i, "v@:i");
            case 's': case 'S': return class_addMethod(self, sel, (IMP)cd_set_s, "v@:s");
            case 'c': case 'C': return class_addMethod(self, sel, (IMP)cd_set_c, "v@:c");
            case 'B': return class_addMethod(self, sel, (IMP)cd_set_B, "v@:B");
            case 'd': return class_addMethod(self, sel, (IMP)cd_set_d, "v@:d");
            case 'f': return class_addMethod(self, sel, (IMP)cd_set_f, "v@:f");
            default: return class_addMethod(self, sel, (IMP)cd_set_o, "v@:@");
            }
        }
    } else if (self != [NSManagedObject class] && len && (p = cd_dynamic_prop(self, n))) {
        switch (cd_prop_type(p)) {
        case 'q': case 'l': case 'Q': case 'L': return class_addMethod(self, sel, (IMP)cd_get_q, "q@:");
        case 'i': case 'I': return class_addMethod(self, sel, (IMP)cd_get_i, "i@:");
        case 's': case 'S': return class_addMethod(self, sel, (IMP)cd_get_s, "s@:");
        case 'c': case 'C': return class_addMethod(self, sel, (IMP)cd_get_c, "c@:");
        case 'B': return class_addMethod(self, sel, (IMP)cd_get_B, "B@:");
        case 'd': return class_addMethod(self, sel, (IMP)cd_get_d, "d@:");
        case 'f': return class_addMethod(self, sel, (IMP)cd_get_f, "f@:");
        default: return class_addMethod(self, sel, (IMP)cd_get_o, "@@:");
        }
    }
    return [super resolveInstanceMethod:sel];
}
+ (NSEntityDescription *)entity {
    NSString *cn = NSStringFromClass(self), *en = cd_entity_name_for_class(self);
    for (NSManagedObjectModel *m in cd_models)
        for (NSEntityDescription *e in m.entities)
            if ([e.managedObjectClassName isEqualToString:cn]) return e;
    for (NSManagedObjectModel *m in cd_models) {
        NSEntityDescription *e = [[m entitiesByName] objectForKey:en];
        if (e) { cd_note_class(en, self); return e; }
    }
    cd_note_class(en, self);
    return cd_adhoc_entity(en);
}
+ (NSFetchRequest *)fetchRequest {
    NSEntityDescription *e = [self entity];
    return [NSFetchRequest fetchRequestWithEntityName:e.name];
}
+ (BOOL)contextShouldIgnoreUnmodeledPropertyChanges { return YES; }
- (instancetype)init { return [self initWithEntity:[[self class] entity] insertIntoManagedObjectContext:nil]; }
- (instancetype)initWithEntity:(NSEntityDescription *)entity insertIntoManagedObjectContext:(NSManagedObjectContext *)ctx {
    if ((self = [super init])) {
        _values = [[NSMutableDictionary alloc] init];
        _dirty = [[NSMutableArray alloc] init];
        _committed = [[NSMutableDictionary alloc] init];
        _entity = [entity retain];
        if ([self class] != [NSManagedObject class]) cd_note_class(entity.name, [self class]);
        if (ctx) [ctx insertObject:self];
    }
    return self;
}
- (instancetype)initWithContext:(NSManagedObjectContext *)ctx {
    NSEntityDescription *e = [[self class] entity];
    NSEntityDescription *m = [[cd_model_of_ctx(ctx) entitiesByName] objectForKey:e.name];
    return [self initWithEntity:m ? m : e insertIntoManagedObjectContext:ctx];
}
- (void)dealloc {
    if (_mid) [_mid _mos_dropObject];
    [_mid release]; [_values release]; [_dirty release]; [_committed release]; [_entity release];
    [super dealloc];
}
- (NSEntityDescription *)entity { return _entity; }
- (NSManagedObjectContext *)managedObjectContext { return _ctx; }
- (void)_mos_setContext:(NSManagedObjectContext *)c { _ctx = c; }
- (cd_store *)_mos_store { return _st; }
- (unsigned long)_mos_oid { return _oid; }
- (void)_mos_setDeleted:(BOOL)d { _deleted = d; }
- (void)_mos_setInserted:(BOOL)i { _pendingInsert = i; }
- (BOOL)_mos_pendingInsert { return _pendingInsert; }
- (NSArray *)_mos_dirtyKeys { return _dirty; }
- (void)_mos_clearDirty { [_dirty removeAllObjects]; [_committed removeAllObjects]; }
- (void)_mos_bindStore:(cd_store *)st oid:(unsigned long)oid {
    NSPersistentStore *ps = [_ctx.persistentStoreCoordinator _mos_storeObject];
    for (NSManagedObjectContext *c = _ctx; !ps && c; c = c.parentContext) ps = [c.persistentStoreCoordinator _mos_storeObject];
    _st = st;
    _oid = oid;
    if (_mid) [_mid _mos_setOID:oid store:ps];
}
/* descarta os valores lidos (o próximo acesso lê a loja) e as mudanças não gravadas */
- (void)_mos_forget {
    [_values removeAllObjects];
    [self _mos_clearDirty];
}
- (void)_mos_forgetClean {
    NSMutableDictionary *keep = [NSMutableDictionary dictionary];
    for (NSString *k in _dirty) { id v = [_values objectForKey:k]; if (v) [keep setObject:v forKey:k]; }
    [_values removeAllObjects];
    for (NSString *k in [keep allKeys]) [_values setObject:[keep objectForKey:k] forKey:k];
}
- (void)_mos_applyDefaults {
    NSDictionary *attrs = [_entity attributesByName];
    for (NSString *k in [attrs allKeys]) {
        NSAttributeDescription *a = [attrs objectForKey:k];
        if (a.defaultValue && ![_values objectForKey:k]) {
            [_values setObject:a.defaultValue forKey:k];
            if (![_dirty containsObject:k]) [_dirty addObject:k];
        }
    }
}
- (NSManagedObjectID *)objectID {
    if (!_mid) {
        NSPersistentStore *ps = nil;
        for (NSManagedObjectContext *c = _ctx; !ps && c; c = c.parentContext) ps = [c.persistentStoreCoordinator _mos_storeObject];
        _mid = _oid ? [[NSManagedObjectID alloc] _mos_initWithEntity:_entity oid:_oid store:ps]
                    : [[NSManagedObjectID alloc] _mos_initWithObject:self entity:_entity];
        if (_oid) [_mid _mos_setObject:self];
    }
    return _mid;
}
- (BOOL)isInserted { return _pendingInsert && _ctx != nil; }
- (BOOL)isUpdated { return _ctx && !_pendingInsert && !_deleted && _dirty.count; }
- (BOOL)isDeleted { return _deleted; }
- (BOOL)isFault { return NO; }
- (BOOL)hasFaultForRelationshipNamed:(NSString *)k { return NO; }
- (NSArray *)objectIDsForRelationshipNamed:(NSString *)k {
    id v = [self valueForKey:k];
    NSMutableArray *r = [NSMutableArray array];
    if ([v isKindOfClass:[NSManagedObject class]]) [r addObject:[v objectID]];
    else for (id o in v) if ([o isKindOfClass:[NSManagedObject class]]) [r addObject:[o objectID]];
    return r;
}
- (NSUInteger)faultingState { return 0; }
- (BOOL)hasChanges { return _pendingInsert || _deleted || _dirty.count; }
- (BOOL)hasPersistentChangedValues { return _dirty.count != 0; }
- (NSDictionary *)changedValues {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (NSString *k in _dirty) { id v = [_values objectForKey:k]; [d setObject:v ? v : [NSNull null] forKey:k]; }
    return d;
}
- (NSDictionary *)changedValuesForCurrentEvent { return [self changedValues]; }
- (NSDictionary *)committedValuesForKeys:(NSArray *)keys {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    NSArray *ks = keys ? keys : [[_entity attributesByName] allKeys];
    if (_pendingInsert) return d;
    for (NSString *k in ks) {
        id v = [_committed objectForKey:k];
        if (!v && ![_dirty containsObject:k]) v = [self primitiveValueForKey:k];
        [d setObject:v ? v : [NSNull null] forKey:k];
    }
    return d;
}
static unsigned long cd_attr_type(NSEntityDescription *e, NSString *key) {
    id a = [[e propertiesByName] objectForKey:key];
    return [a isKindOfClass:[NSAttributeDescription class]] ? [(NSAttributeDescription *)a attributeType] : 0;
}
- (id)primitiveValueForKey:(NSString *)key {
    id v;
    if (!key) return nil;
    v = [_values objectForKey:key];
    if (v) return [v isKindOfClass:[NSNull class]] ? nil : v;
    if (_st && _oid && !_pendingInsert) {
        v = cd_read(_st, _oid, key, _ctx, cd_attr_type(_entity, key));
        [_values setObject:v ? v : (id)[NSNull null] forKey:key];
        return v;
    }
    return nil;
}
- (void)setPrimitiveValue:(id)value forKey:(NSString *)key {
    id old;
    if (!key) return;
    if (![_dirty containsObject:key]) {
        old = _pendingInsert ? nil : [self primitiveValueForKey:key];
        [_committed setObject:old ? old : (id)[NSNull null] forKey:key];
        [_dirty addObject:key];
    }
    [_values setObject:value ? value : (id)[NSNull null] forKey:key];
    if (_ctx) [_ctx _mos_noteUpdate:self];
}
/* chave do modelo, propriedade @NSManaged, valor já guardado ou (sem modelo) qualquer chave que a classe não responde */
- (BOOL)_mos_managesKey:(NSString *)key setter:(BOOL)setter {
    NSDictionary *props;
    if (!key) return NO;
    if ([_values objectForKey:key] || [_dirty containsObject:key]) return YES;
    props = [_entity propertiesByName];
    if ([props objectForKey:key]) return YES;
    if (cd_class_has_dynamic([self class], key)) return YES;
    if (props.count) return NO;
    if (setter) {
        NSString *s = [NSString stringWithFormat:@"set%@%@:", [[key substringToIndex:1] uppercaseString], [key substringFromIndex:1]];
        return ![self respondsToSelector:NSSelectorFromString(s)];
    }
    return ![self respondsToSelector:NSSelectorFromString(key)];
}
- (id)valueForKey:(NSString *)key {
    if ([self _mos_managesKey:key setter:NO]) {
        [self willAccessValueForKey:key];
        id v = [self primitiveValueForKey:key];
        [self didAccessValueForKey:key];
        return v;
    }
    return [super valueForKey:key];
}
- (void)setValue:(id)value forKey:(NSString *)key {
    if ([self _mos_managesKey:key setter:YES]) {
        BOOL kvo = [self respondsToSelector:@selector(willChangeValueForKey:)];
        if (kvo) [self willChangeValueForKey:key];
        [self setPrimitiveValue:value forKey:key];
        if (kvo) [self didChangeValueForKey:key];
        return;
    }
    [super setValue:value forKey:key];
}
- (void)willAccessValueForKey:(NSString *)key {}
- (void)didAccessValueForKey:(NSString *)key {}
- (void)awakeFromInsert {}
- (void)awakeFromFetch {}
- (void)awakeFromSnapshotEvents:(NSUInteger)flags {}
- (void)willSave {}
- (void)didSave {}
- (void)prepareForDeletion {}
- (void)willTurnIntoFault {}
- (void)didTurnIntoFault {}
- (BOOL)validateValue:(id *)value forKey:(NSString *)key error:(NSError **)error { return YES; }
- (BOOL)_mos_validate:(id *)error {
    NSDictionary *attrs = [_entity attributesByName];
    for (NSString *k in [attrs allKeys]) {
        NSAttributeDescription *a = [attrs objectForKey:k];
        if (!a.optional && !a.transient && ![self primitiveValueForKey:k]) {
            if (error) {
                NSMutableDictionary *ui = [NSMutableDictionary dictionary];
                [ui setObject:[NSString stringWithFormat:@"%@ é obrigatório.", k] forKey:NSLocalizedDescriptionKey];
                [ui setObject:k forKey:@"NSValidationErrorKey"];
                [ui setObject:self forKey:@"NSValidationErrorObject"];
                *error = [NSError errorWithDomain:NSCocoaErrorDomain code:CDErrValidationMissingMandatoryProperty userInfo:ui];
            }
            return NO;
        }
    }
    return YES;
}
- (BOOL)validateForInsert:(id *)error { return [self _mos_validate:error]; }
- (BOOL)validateForUpdate:(id *)error { return [self _mos_validate:error]; }
- (BOOL)validateForDelete:(id *)error { return YES; }
- (NSString *)description {
    return [NSString stringWithFormat:@"<%@: %p> (entity: %@; id: %@)", NSStringFromClass([self class]), self, _entity.name,
            [[self objectID] description]];
}
@end

/* ---------------------------------------------------------------- NSManagedObjectContext */

@implementation NSManagedObjectContext {
    NSMutableArray *_registered;           /* todos os objetos do contexto (retidos) */
    NSMutableDictionary *_byOID;           /* id na loja -> objeto */
    NSMutableArray *_inserted, *_updated, *_deleted;
    NSMutableArray *_pinserted, *_pupdated, *_pdeleted;   /* ainda não avisados (ObjectsDidChange) */
    NSUInteger _ctype;
    BOOL _ppScheduled;
}
@synthesize persistentStoreCoordinator = _coord, parentContext = _parent, automaticallyMergesChangesFromParent = _autoMerge,
    mergePolicy = _mergePolicy, undoManager = _undo, name = _name, transactionAuthor = _author, stalenessInterval = _staleness,
    retainsRegisteredObjects = _retains, shouldDeleteInaccessibleFaults = _deleteFaults,
    propagatesDeletesAtEndOfEvent = _propagates, userInfo = _userInfo, queryGenerationToken = _qgen;
- (instancetype)init { return [self initWithConcurrencyType:0]; }
- (instancetype)initWithConcurrencyType:(NSUInteger)type {
    if ((self = [super init])) {
        cd_merge_policies_init();
        _ctype = type;
        _registered = [[NSMutableArray alloc] init];
        _byOID = [[NSMutableDictionary alloc] init];
        _inserted = [[NSMutableArray alloc] init];
        _updated = [[NSMutableArray alloc] init];
        _deleted = [[NSMutableArray alloc] init];
        _pinserted = [[NSMutableArray alloc] init];
        _pupdated = [[NSMutableArray alloc] init];
        _pdeleted = [[NSMutableArray alloc] init];
        _userInfo = [[NSMutableDictionary alloc] init];
        _mergePolicy = [NSErrorMergePolicy retain];
        _staleness = -1;
        _deleteFaults = YES;
        _propagates = YES;
    }
    return self;
}
- (void)dealloc {
    for (NSManagedObject *o in _registered) [o _mos_setContext:nil];
    [_registered release]; [_byOID release]; [_inserted release]; [_updated release]; [_deleted release];
    [_pinserted release]; [_pupdated release]; [_pdeleted release]; [_userInfo release];
    [_coord release]; [_parent release]; [_mergePolicy release]; [_undo release]; [_name release]; [_author release]; [_qgen release];
    [super dealloc];
}
- (NSUInteger)concurrencyType { return _ctype; }
- (cd_store *)_mos_st {
    for (NSManagedObjectContext *c = self; c; c = c.parentContext)
        if (c.persistentStoreCoordinator) return [c.persistentStoreCoordinator mos_store];
    return 0;
}
static BOOL cd_has(NSMutableArray *a, id o) { return [a indexOfObjectIdenticalTo:o] != (NSUInteger)NSNotFound; }
static void cd_add(NSMutableArray *a, id o) { if (!cd_has(a, o)) [a addObject:o]; }
- (void)_mos_schedule {
    if (_ppScheduled) return;
    _ppScheduled = YES;
    if ([self respondsToSelector:@selector(performSelector:withObject:afterDelay:)])
        [self performSelector:@selector(_mos_scheduledProcess) withObject:nil afterDelay:0];
}
- (void)_mos_scheduledProcess { _ppScheduled = NO; [self processPendingChanges]; }
- (void)_mos_register:(NSManagedObject *)o {
    cd_add(_registered, o);
    if ([o _mos_oid]) [_byOID setObject:o forKey:[NSNumber numberWithUnsignedLong:[o _mos_oid]]];
}
- (void)_mos_unregister:(NSManagedObject *)o {
    [o retain];
    if ([o _mos_oid]) [_byOID removeObjectForKey:[NSNumber numberWithUnsignedLong:[o _mos_oid]]];
    [_registered removeObjectIdenticalTo:o];
    [o _mos_setContext:nil];
    [o autorelease];
}
- (id)_mos_objectForOID:(unsigned long)oid entityName:(NSString *)name {
    NSManagedObject *o = [_byOID objectForKey:[NSNumber numberWithUnsignedLong:oid]];
    cd_store *st;
    const char *en;
    NSEntityDescription *e;
    if (o) return o;
    st = [self _mos_st];
    if (!st || !oid) return nil;
    en = moscd_entity_of(st, oid);
    if (!en || !en[0]) return nil;
    if (!name || ![name isEqualToString:[NSString stringWithUTF8String:en]]) name = [NSString stringWithUTF8String:en];
    e = cd_entity_named(name, self);
    o = [[[cd_class_for_entity(e) alloc] initWithEntity:e insertIntoManagedObjectContext:nil] autorelease];
    [o _mos_setContext:self];
    [o _mos_bindStore:st oid:oid];
    [self _mos_register:o];
    [o awakeFromFetch];
    return o;
}
- (void)insertObject:(id)obj {
    NSManagedObject *o = obj;
    if (!o) return;
    if (cd_has(_deleted, o)) {          /* inserir de novo desfaz o delete pendente */
        [_deleted removeObjectIdenticalTo:o];
        [_pdeleted removeObjectIdenticalTo:o];
        [o _mos_setDeleted:NO];
        return;
    }
    if (cd_has(_registered, o)) return;
    [o _mos_setContext:self];
    [o _mos_setInserted:YES];
    [self _mos_register:o];
    cd_add(_inserted, o);
    cd_add(_pinserted, o);
    [o _mos_applyDefaults];
    [o awakeFromInsert];
    [self _mos_schedule];
}
- (void)_mos_noteUpdate:(id)obj {
    NSManagedObject *o = obj;
    if (!cd_has(_registered, o) || [o _mos_pendingInsert] || [o isDeleted]) return;
    cd_add(_updated, o);
    cd_add(_pupdated, o);
    [self _mos_schedule];
}
- (void)deleteObject:(id)obj {
    NSManagedObject *o = obj;
    if (!o || !cd_has(_registered, o) || [o isDeleted]) return;
    [o prepareForDeletion];
    /* regra de cascata do modelo */
    for (NSRelationshipDescription *r in [[[o entity] relationshipsByName] allValues]) {
        if (r.deleteRule != 2) continue;
        id v = [o primitiveValueForKey:r.name];
        if ([v isKindOfClass:[NSManagedObject class]]) [self deleteObject:v];
        else for (id x in [[v copy] autorelease]) [self deleteObject:x];
    }
    if ([o _mos_pendingInsert]) {       /* nunca foi gravado: só sai do contexto */
        [o retain];
        [_inserted removeObjectIdenticalTo:o];
        [_pinserted removeObjectIdenticalTo:o];
        [o _mos_setInserted:NO];
        [o _mos_setDeleted:YES];
        [self _mos_unregister:o];
        [o release];
        return;
    }
    [_updated removeObjectIdenticalTo:o];
    [_pupdated removeObjectIdenticalTo:o];
    [o _mos_setDeleted:YES];
    cd_add(_deleted, o);
    cd_add(_pdeleted, o);
    [self _mos_schedule];
}
- (BOOL)hasChanges { return _inserted.count || _updated.count || _deleted.count; }
- (NSSet *)insertedObjects { return [NSSet setWithArray:_inserted]; }
- (NSSet *)updatedObjects { return [NSSet setWithArray:_updated]; }
- (NSSet *)deletedObjects { return [NSSet setWithArray:_deleted]; }
- (NSSet *)registeredObjects { return [NSSet setWithArray:_registered]; }
static NSDictionary *cd_change_info(NSArray *ins, NSArray *upd, NSArray *del) {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    if (ins.count) [d setObject:[NSSet setWithArray:ins] forKey:NSInsertedObjectsKey];
    if (upd.count) [d setObject:[NSSet setWithArray:upd] forKey:NSUpdatedObjectsKey];
    if (del.count) [d setObject:[NSSet setWithArray:del] forKey:NSDeletedObjectsKey];
    return d;
}
- (void)processPendingChanges {
    NSDictionary *info;
    if (!_pinserted.count && !_pupdated.count && !_pdeleted.count) return;
    info = cd_change_info(_pinserted, _pupdated, _pdeleted);
    [_pinserted removeAllObjects];
    [_pupdated removeAllObjects];
    [_pdeleted removeAllObjects];
    cd_post(NSManagedObjectContextObjectsDidChangeNotification, self, info);
}
static BOOL cd_entity_matches(NSEntityDescription *e, NSString *name, NSEntityDescription *target, BOOL subs) {
    if (!name) return YES;
    if (e.name && [e.name isEqualToString:name]) return YES;
    return subs && target && [e isKindOfEntity:target];
}
- (NSArray *)executeFetchRequest:(NSFetchRequest *)request error:(id *)error {
    NSString *name = request.entityName;
    NSEntityDescription *target = request.entity ? request.entity : (name ? cd_entity_named(name, self) : nil);
    BOOL subs = request.includesSubentities && target.subentities.count;
    cd_store *st = [self _mos_st];
    NSMutableArray *r = [NSMutableArray array];
    NSArray *out;
    id pred = request.predicate;
    BOOL can_eval = pred && [pred respondsToSelector:@selector(evaluateWithObject:)];
    NSUInteger off = request.fetchOffset, lim = request.fetchLimit, n2;
    if (error) *error = nil;
    if (st) {
        unsigned n = 0;
        unsigned long *ids = moscd_fetch(st, subs ? 0 : name.UTF8String, 0, 0, 0, 0, &n);
        for (unsigned k = 0; k < n; k++) {
            NSManagedObject *o = [self _mos_objectForOID:ids[k] entityName:subs ? nil : name];
            if (!o || [o isDeleted] || [o _mos_pendingInsert]) continue;
            if (subs && !cd_entity_matches(o.entity, name, target, YES)) continue;
            [r addObject:o];
        }
        free(ids);
    } else {
        for (NSManagedObject *o in _registered)
            if (![o _mos_pendingInsert] && ![o isDeleted] && cd_entity_matches(o.entity, name, target, subs)) [r addObject:o];
    }
    if (request.includesPendingChanges)
        for (NSManagedObject *o in _inserted)
            if (cd_entity_matches(o.entity, name, target, subs)) [r addObject:o];
    if (can_eval) {
        NSMutableArray *f = [NSMutableArray array];
        for (id o in r) if ([pred evaluateWithObject:o]) [f addObject:o];
        r = f;
    }
    out = r;
    if (request.sortDescriptors.count) out = [out sortedArrayUsingDescriptors:request.sortDescriptors];
    n2 = out.count;
    if (off >= n2) out = [NSArray array];
    else {
        NSUInteger len = n2 - off;
        if (lim && lim < len) len = lim;
        if (off || len != n2) out = [out subarrayWithRange:NSMakeRange(off, len)];
    }
    switch (request.resultType) {
    case 4: return [NSArray arrayWithObject:[NSNumber numberWithUnsignedLong:out.count]];
    case 1: {
        NSMutableArray *ids = [NSMutableArray arrayWithCapacity:out.count];
        for (NSManagedObject *o in out) [ids addObject:[o objectID]];
        return ids;
    }
    case 2: {
        NSMutableArray *dicts = [NSMutableArray arrayWithCapacity:out.count];
        NSMutableArray *keys = [NSMutableArray array];
        for (id p in request.propertiesToFetch) {
            if ([p isKindOfClass:[NSString class]]) [keys addObject:p];
            else if ([p respondsToSelector:@selector(name)] && ![p isKindOfClass:NSClassFromString(@"NSExpressionDescription")]) [keys addObject:[p name]];
        }
        if (!request.propertiesToFetch) [keys addObjectsFromArray:[[target attributesByName] allKeys]];
        for (NSManagedObject *o in out) {
            NSMutableDictionary *d = [NSMutableDictionary dictionary];
            for (NSString *k in keys) {
                id v = [o valueForKey:k];
                if ([v isKindOfClass:[NSManagedObject class]]) v = [v objectID];
                if (v) [d setObject:v forKey:k];
            }
            if (request.returnsDistinctResults && [dicts containsObject:d]) continue;
            [dicts addObject:d];
        }
        return dicts;
    }
    }
    return out;
}
- (NSUInteger)countForFetchRequest:(NSFetchRequest *)request error:(id *)error {
    NSFetchRequest *r = [[request copy] autorelease];
    r.resultType = 0;
    return [[self executeFetchRequest:r error:error] count];
}
- (BOOL)save:(id *)error {
    cd_store *st = [self _mos_st];
    NSArray *ins, *upd, *del;
    NSDictionary *info;
    NSMutableDictionary *idinfo;
    if (error) *error = nil;
    [self processPendingChanges];
    if (![self hasChanges]) return YES;
    for (NSManagedObject *o in _inserted) if (![o validateForInsert:error]) return NO;
    for (NSManagedObject *o in _updated) if (![o validateForUpdate:error]) return NO;
    if (!st) {
        cd_fail(error, CDErrPersistentStoreSave, @"o contexto não tem loja (persistentStoreCoordinator sem lojas)");
        return NO;
    }
    cd_post(NSManagedObjectContextWillSaveNotification, self, nil);
    ins = [[_inserted copy] autorelease];
    upd = [[_updated copy] autorelease];
    del = [[_deleted copy] autorelease];
    for (NSManagedObject *o in ins) [o willSave];
    for (NSManagedObject *o in upd) [o willSave];
    for (NSManagedObject *o in del) [o willSave];
    moscd_begin(st);
    for (NSManagedObject *o in ins) {           /* primeiro os ids: um relacionamento pode apontar para outro inserido */
        unsigned long oid = moscd_insert(st, o.entity.name ? o.entity.name.UTF8String : "Entity");
        if (!oid) {
            moscd_commit(st, 0);
            cd_fail(error, CDErrPersistentStoreSave, @"a loja recusou o objeto novo");
            return NO;
        }
        [o _mos_bindStore:st oid:oid];
        [_byOID setObject:o forKey:[NSNumber numberWithUnsignedLong:oid]];
    }
    for (NSArray *grp in [NSArray arrayWithObjects:ins, upd, nil])
        for (NSManagedObject *o in grp)
            for (NSString *k in [o _mos_dirtyKeys]) cd_write(st, [o _mos_oid], k, [o primitiveValueForKey:k]);
    for (NSManagedObject *o in del) if ([o _mos_oid]) moscd_delete(st, [o _mos_oid]);
    if (moscd_commit(st, 1) || moscd_save(st)) {
        cd_fail(error, CDErrPersistentStoreSave, @"falha ao gravar a loja do Core Data");
        return NO;
    }
    idinfo = [NSMutableDictionary dictionary];
    {
        NSMutableArray *a = [NSMutableArray array], *b = [NSMutableArray array], *c = [NSMutableArray array];
        for (NSManagedObject *o in ins) [a addObject:[o objectID]];
        for (NSManagedObject *o in upd) [b addObject:[o objectID]];
        for (NSManagedObject *o in del) [c addObject:[o objectID]];
        if (a.count) [idinfo setObject:[NSSet setWithArray:a] forKey:NSInsertedObjectIDsKey];
        if (b.count) [idinfo setObject:[NSSet setWithArray:b] forKey:NSUpdatedObjectIDsKey];
        if (c.count) [idinfo setObject:[NSSet setWithArray:c] forKey:NSDeletedObjectIDsKey];
    }
    info = cd_change_info(ins, upd, del);
    [_inserted removeAllObjects];
    [_updated removeAllObjects];
    [_deleted removeAllObjects];
    for (NSManagedObject *o in ins) { [o _mos_setInserted:NO]; [o _mos_clearDirty]; }
    for (NSManagedObject *o in upd) [o _mos_clearDirty];
    for (NSManagedObject *o in ins) [o didSave];
    for (NSManagedObject *o in upd) [o didSave];
    for (NSManagedObject *o in del) [o didSave];
    [del makeObjectsPerformSelector:@selector(retain)];
    for (NSManagedObject *o in del) [self _mos_unregister:o];
    cd_post(NSManagedObjectContextDidSaveObjectIDsNotification, self, idinfo);
    cd_post(NSManagedObjectContextDidSaveNotification, self, info);
    [del makeObjectsPerformSelector:@selector(autorelease)];
    if (_parent) [_parent _mos_childSaved];
    return YES;
}
- (void)_mos_childSaved {
    /* o filho grava na mesma loja: os objetos do pai que a loja mudou voltam a ler dela */
    for (NSManagedObject *o in _registered) if (![o _mos_pendingInsert]) [o _mos_forgetClean];
}
- (void)performBlock:(void (^)(void))block {
    NSManagedObjectContext *prev = cd_current_ctx;
    cd_current_ctx = self;
    if (block) block();
    cd_current_ctx = prev;
}
- (void)performBlockAndWait:(void (^)(void))block { [self performBlock:block]; }
- (void)enqueueBlock:(void (^)(void))block { [self performBlock:block]; }
- (void)rollback {
    NSArray *ins = [[_inserted copy] autorelease];
    for (NSManagedObject *o in ins) {
        [o _mos_setInserted:NO];
        [self _mos_unregister:o];
    }
    for (NSManagedObject *o in _updated) [o _mos_forget];
    for (NSManagedObject *o in _deleted) { [o _mos_setDeleted:NO]; [o _mos_forget]; }
    [_inserted removeAllObjects]; [_updated removeAllObjects]; [_deleted removeAllObjects];
    [_pinserted removeAllObjects]; [_pupdated removeAllObjects]; [_pdeleted removeAllObjects];
}
- (void)reset {
    NSArray *all = [[_registered copy] autorelease];
    [self rollback];
    for (NSManagedObject *o in all) if (cd_has(_registered, o)) [self _mos_unregister:o];
    [_byOID removeAllObjects];
}
- (void)undo {}
- (void)redo {}
- (void)lock {}
- (void)unlock {}
- (BOOL)tryLock { return YES; }
- (void)refreshObject:(id)obj mergeChanges:(BOOL)merge {
    NSManagedObject *o = obj;
    if (!cd_has(_registered, o) || [o _mos_pendingInsert]) return;
    if (merge) { [o _mos_forgetClean]; return; }
    [o _mos_forget];
    [_updated removeObjectIdenticalTo:o];
    [_pupdated removeObjectIdenticalTo:o];
}
- (void)refreshAllObjects { for (NSManagedObject *o in [[_registered copy] autorelease]) [self refreshObject:o mergeChanges:YES]; }
- (void)detectConflictsForObject:(id)obj {}
- (void)observeValueForKeyPath:(NSString *)kp ofObject:(id)o change:(NSDictionary *)c context:(void *)ctx {}
- (id)objectRegisteredForID:(id)oid {
    if (![oid isKindOfClass:[NSManagedObjectID class]]) return cd_has(_registered, oid) ? oid : nil;
    id o = [(NSManagedObjectID *)oid _mos_object];
    if (o && cd_has(_registered, o)) return o;
    if ([(NSManagedObjectID *)oid _mos_oid]) return [_byOID objectForKey:[NSNumber numberWithUnsignedLong:[(NSManagedObjectID *)oid _mos_oid]]];
    return nil;
}
- (id)existingObjectWithID:(id)oid error:(id *)error {
    id o = [self objectRegisteredForID:oid];
    if (error) *error = nil;
    if (o && ![o isDeleted]) return o;
    if ([oid isKindOfClass:[NSManagedObjectID class]] && [(NSManagedObjectID *)oid _mos_oid]) {
        o = [self _mos_objectForOID:[(NSManagedObjectID *)oid _mos_oid] entityName:[[(NSManagedObjectID *)oid entity] name]];
        if (o) return o;
    }
    cd_fail(error, 133000, @"o objeto não existe na loja");
    return nil;
}
- (id)objectWithID:(id)oid {
    id o = [self objectRegisteredForID:oid];
    if (o) return o;
    if ([oid isKindOfClass:[NSManagedObjectID class]] && [(NSManagedObjectID *)oid _mos_oid])
        return [self _mos_objectForOID:[(NSManagedObjectID *)oid _mos_oid] entityName:[[(NSManagedObjectID *)oid entity] name]];
    return nil;
}
- (BOOL)obtainPermanentIDsForObjects:(NSArray *)objs error:(id *)error {
    cd_store *st = [self _mos_st];
    if (error) *error = nil;
    for (NSManagedObject *o in objs) {
        if ([o _mos_oid] || !st) continue;
        unsigned long oid = moscd_insert(st, o.entity.name ? o.entity.name.UTF8String : "Entity");
        if (!oid) continue;
        [o _mos_bindStore:st oid:oid];
        [_byOID setObject:o forKey:[NSNumber numberWithUnsignedLong:oid]];
    }
    return YES;
}
- (void)mergeChangesFromContextDidSaveNotification:(id)note {
    /* a loja é a mesma: basta esquecer o que foi lido dos objetos atualizados e tirar os apagados */
    NSDictionary *info = [note userInfo];
    for (id o in [info objectForKey:NSUpdatedObjectsKey]) {
        id mine = [self objectRegisteredForID:[o objectID]];
        if (mine && mine != o) [mine _mos_forgetClean];
    }
    for (id o in [info objectForKey:NSDeletedObjectsKey]) {
        id mine = [self objectRegisteredForID:[o objectID]];
        if (mine && mine != o && ![mine hasChanges]) [self _mos_unregister:mine];
    }
}
+ (void)mergeChangesFromRemoteContextSave:(NSDictionary *)changes intoContexts:(NSArray *)ctxs {}
- (BOOL)setQueryGenerationFromToken:(id)token error:(id *)error { if (error) *error = nil; self.queryGenerationToken = token; return YES; }
- (id)executeRequest:(id)req error:(id *)error {
    BOOL handled = NO;
    id r;
    if (error) *error = nil;
    if ([req isKindOfClass:[NSFetchRequest class]]) return [self executeFetchRequest:req error:error];
    r = cd_execute_extra(self, req, error, &handled);
    if (handled) return r;
    cd_fail(error, CDErrPersistentStoreUnsupportedRequestType, @"pedido não suportado");
    return nil;
}
- (void)shouldHandleInaccessibleFault:(id)f forObjectID:(id)oid triggeredByProperty:(id)p {}
@end

