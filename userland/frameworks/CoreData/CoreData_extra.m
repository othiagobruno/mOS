/*
 * mOS — CoreData.framework: descrições de propriedade, migração, pedidos (lote, assíncrono, histórico, gravação),
 * conflitos, lojas incremental/atômica e o NSFetchedResultsController.
 *
 * Migração: a loja do mOS guarda objetos e atributos por nome (mos_object/mos_attr), sem esquema compilado; não há .cdm.
 * +mappingModelFromBundles:... devolve nil, o mapeamento inferido é vazio (os atributos seguem pelo nome) e
 * -migrateStoreFromURL:... copia a loja.
 * Histórico persistente: a loja não registra transações; o pedido devolve um resultado vazio (sem mudanças).
 * NSFetchedResultsController: seções pelo sectionNameKeyPath, índices e o aviso ao delegate quando o contexto muda
 * (controllerWillChangeContent:, controller:didChangeObject:..., controllerDidChangeContent:).
 */
#import "cd_priv.h"
#include <string.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- descrições de propriedade */

@implementation NSPropertyDescription {
    NSArray *_warnings;
}
@synthesize name = _name, optional = _optional, transient = _transient, indexed = _indexed, entity = _entity,
    userInfo = _userInfo, renamingIdentifier = _renaming, validationPredicates = _preds,
    indexedBySpotlight = _spot;
- (instancetype)init {
    if ((self = [super init])) _optional = YES;
    return self;
}
- (void)dealloc { [_name release]; [_userInfo release]; [_renaming release]; [_preds release]; [_warnings release]; [super dealloc]; }
- (NSArray *)validationWarnings { return _warnings ? _warnings : [NSArray array]; }
- (void)setValidationPredicates:(NSArray *)p withValidationWarnings:(NSArray *)w {
    self.validationPredicates = p;
    [_warnings release];
    _warnings = [w copy];
}
- (NSData *)versionHash { return [NSData dataWithBytes:"" length:0]; }
- (NSString *)versionHashModifier { return nil; }
- (BOOL)isStoredInExternalRecord { return NO; }
- (id)copyWithZone:(NSZone *)zone {
    NSPropertyDescription *c = [[[self class] alloc] init];
    c.name = _name; c.optional = _optional; c.transient = _transient; c.indexed = _indexed;
    c.userInfo = _userInfo; c.renamingIdentifier = _renaming;
    [c setValidationPredicates:_preds withValidationWarnings:_warnings];
    return c;
}
@end

@implementation NSAttributeDescription
@synthesize attributeType = _atype, attributeValueClassName = _vclass, defaultValue = _default,
    allowsExternalBinaryDataStorage = _external, preservesValueInHistoryOnDeletion = _preserve,
    allowsCloudEncryption = _cloudEnc, valueTransformerName = _transformer;
- (void)dealloc { [_vclass release]; [_default release]; [_transformer release]; [super dealloc]; }
static NSString *cd_class_for_type(unsigned long t) {
    switch (t) {
    case CDAttrInteger16: case CDAttrInteger32: case CDAttrInteger64: case CDAttrDouble: case CDAttrFloat: case CDAttrBoolean:
        return @"NSNumber";
    case CDAttrDecimal: return @"NSDecimalNumber";
    case CDAttrString: return @"NSString";
    case CDAttrDate: return @"NSDate";
    case CDAttrBinaryData: return @"NSData";
    case CDAttrUUID: return @"NSUUID";
    case CDAttrURI: return @"NSURL";
    case CDAttrObjectID: return @"NSManagedObjectID";
    }
    return nil;
}
- (void)setAttributeType:(unsigned long)t {
    _atype = t;
    if (t != CDAttrTransformable && t != CDAttrUndefined) self.attributeValueClassName = cd_class_for_type(t);
}
- (id)copyWithZone:(NSZone *)zone {
    NSAttributeDescription *c = [super copyWithZone:zone];
    c.attributeType = _atype; c.attributeValueClassName = _vclass; c.defaultValue = _default;
    c.allowsExternalBinaryDataStorage = _external; c.preservesValueInHistoryOnDeletion = _preserve;
    c.allowsCloudEncryption = _cloudEnc; c.valueTransformerName = _transformer;
    return c;
}
@end

@implementation NSRelationshipDescription
@synthesize destinationEntity = _dest, inverseRelationship = _inverse, maxCount = _max, minCount = _min, deleteRule = _rule,
    ordered = _ordered;
- (instancetype)init {
    if ((self = [super init])) _rule = 1;   /* NSNullifyDeleteRule */
    return self;
}
- (BOOL)isToMany { return _max != 1; }
- (id)copyWithZone:(NSZone *)zone {
    NSRelationshipDescription *c = [super copyWithZone:zone];
    c.destinationEntity = _dest; c.inverseRelationship = _inverse; c.maxCount = _max; c.minCount = _min;
    c.deleteRule = _rule; c.ordered = _ordered;
    return c;
}
@end

@interface NSFetchedPropertyDescription : NSPropertyDescription
@property (retain) NSFetchRequest *fetchRequest;
@end
@implementation NSFetchedPropertyDescription
@synthesize fetchRequest = _fr;
- (void)dealloc { [_fr release]; [super dealloc]; }
@end

@interface NSExpressionDescription : NSPropertyDescription
@property (retain) id expression;
@property unsigned long expressionResultType;
@end
@implementation NSExpressionDescription
@synthesize expression = _expr, expressionResultType = _rtype;
- (void)dealloc { [_expr release]; [super dealloc]; }
@end

/* atributo derivado: o mOS guarda a expressão; o valor é calculado pelo app (a loja não roda a expressão) */
@interface NSDerivedAttributeDescription : NSAttributeDescription
@property (retain) id derivationExpression;
@end
@implementation NSDerivedAttributeDescription
@synthesize derivationExpression = _deriv;
- (void)dealloc { [_deriv release]; [super dealloc]; }
@end

@interface NSCompositeAttributeDescription : NSAttributeDescription
@property (copy) NSArray *elements;
@end
@implementation NSCompositeAttributeDescription
@synthesize elements = _elements;
- (instancetype)init {
    if ((self = [super init])) self.attributeType = CDAttrComposite;
    return self;
}
- (void)dealloc { [_elements release]; [super dealloc]; }
@end

@interface NSCodableAttributeDescription : NSAttributeDescription
@end
@implementation NSCodableAttributeDescription
@end

@interface NSFetchIndexElementDescription : NSObject <NSCopying>
@property (retain) id property;
@property (copy) NSString *propertyName;
@property (getter=isAscending) BOOL ascending;
@property unsigned long collationType;
@property (assign) id indexDescription;
@end
@implementation NSFetchIndexElementDescription
@synthesize property = _prop, propertyName = _pname, ascending = _asc, collationType = _coll, indexDescription = _idx;
- (instancetype)initWithProperty:(id)p collationType:(unsigned long)t {
    if ((self = [super init])) {
        self.property = p;
        self.propertyName = [p respondsToSelector:@selector(name)] ? [p name] : nil;
        _coll = t;
        _asc = YES;
    }
    return self;
}
- (void)dealloc { [_prop release]; [_pname release]; [super dealloc]; }
- (id)copyWithZone:(NSZone *)zone { return [[[self class] alloc] initWithProperty:_prop collationType:_coll]; }
@end

@interface NSFetchIndexDescription : NSObject <NSCopying>
@property (copy) NSString *name;
@property (copy) NSArray *elements;
@property (retain) id partialIndexPredicate;
@property (assign) id entity;
@end
@implementation NSFetchIndexDescription
@synthesize name = _name, elements = _elements, partialIndexPredicate = _partial, entity = _entity;
- (instancetype)initWithName:(NSString *)n elements:(NSArray *)e {
    if ((self = [super init])) { self.name = n; self.elements = e; }
    return self;
}
- (void)dealloc { [_name release]; [_elements release]; [_partial release]; [super dealloc]; }
- (id)copyWithZone:(NSZone *)zone { return [[[self class] alloc] initWithName:_name elements:_elements]; }
@end

/* ---------------------------------------------------------------- migração */

@interface NSPropertyMapping : NSObject
@property (copy) NSString *name;
@property (retain) id valueExpression;
@property (retain) NSDictionary *userInfo;
@end
@implementation NSPropertyMapping
@synthesize name = _name, valueExpression = _value, userInfo = _userInfo;
- (void)dealloc { [_name release]; [_value release]; [_userInfo release]; [super dealloc]; }
@end

@interface NSEntityMapping : NSObject
@property (copy) NSString *name;
@property NSUInteger mappingType;
@property (copy) NSString *sourceEntityName, *destinationEntityName, *entityMigrationPolicyClassName;
@property (copy) NSData *sourceEntityVersionHash, *destinationEntityVersionHash;
@property (retain) NSArray *attributeMappings, *relationshipMappings;
@property (retain) id sourceExpression;
@property (retain) NSDictionary *userInfo;
@end
@implementation NSEntityMapping
@synthesize name = _name, mappingType = _type, sourceEntityName = _src, destinationEntityName = _dst,
    entityMigrationPolicyClassName = _policy, sourceEntityVersionHash = _sh, destinationEntityVersionHash = _dh,
    attributeMappings = _attrs, relationshipMappings = _rels, sourceExpression = _expr, userInfo = _userInfo;
- (void)dealloc {
    [_name release]; [_src release]; [_dst release]; [_policy release]; [_sh release]; [_dh release];
    [_attrs release]; [_rels release]; [_expr release]; [_userInfo release];
    [super dealloc];
}
@end

@interface NSMappingModel : NSObject
@property (retain) NSArray *entityMappings;
@end
@implementation NSMappingModel
@synthesize entityMappings = _maps;
+ (id)mappingModelFromBundles:(NSArray *)bundles forSourceModel:(id)source destinationModel:(id)destination { return nil; }
+ (id)inferredMappingModelForSourceModel:(id)source destinationModel:(id)destination error:(id *)error {
    NSMappingModel *m = [[[self alloc] init] autorelease];
    NSMutableArray *maps = [NSMutableArray array];
    NSDictionary *dst = [destination entitiesByName];
    if (error) *error = nil;
    for (NSEntityDescription *e in [source entities]) {
        NSEntityMapping *em = [[[NSEntityMapping alloc] init] autorelease];
        em.sourceEntityName = e.name;
        em.destinationEntityName = [dst objectForKey:e.name] ? e.name : nil;
        em.name = [NSString stringWithFormat:@"%@To%@", e.name, e.name];
        em.mappingType = em.destinationEntityName ? 2 /* NSCopyEntityMappingType */ : 3 /* NSRemoveEntityMappingType */;
        [maps addObject:em];
    }
    m.entityMappings = maps;
    return m;
}
- (instancetype)initWithContentsOfURL:(id)url { [self release]; return nil; }   /* sem formato .cdm no mOS */
- (void)dealloc { [_maps release]; [super dealloc]; }
- (NSDictionary *)entityMappingsByName {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (NSEntityMapping *e in _maps) if (e.name) [d setObject:e forKey:e.name];
    return d;
}
@end

@interface NSMigrationManager : NSObject
@property (readonly, retain) NSManagedObjectModel *sourceModel, *destinationModel;
@property (readonly, retain) NSMappingModel *mappingModel;
@property (readonly) float migrationProgress;
@property (retain) NSDictionary *userInfo;
@property BOOL usesStoreSpecificMigrationManager;
- (instancetype)initWithSourceModel:(id)source destinationModel:(id)destination;
@end
@implementation NSMigrationManager {
    BOOL _cancelled;
}
@synthesize sourceModel = _src, destinationModel = _dst, mappingModel = _map, migrationProgress = _progress,
    userInfo = _userInfo, usesStoreSpecificMigrationManager = _specific;
- (instancetype)initWithSourceModel:(id)source destinationModel:(id)destination {
    if ((self = [super init])) { _src = [source retain]; _dst = [destination retain]; }
    return self;
}
- (void)dealloc { [_src release]; [_dst release]; [_map release]; [_userInfo release]; [super dealloc]; }
- (void)cancelMigrationWithError:(id)error { _cancelled = YES; }
- (NSManagedObjectContext *)sourceContext { return nil; }
- (NSManagedObjectContext *)destinationContext { return nil; }
- (BOOL)migrateStoreFromURL:(id)srcURL type:(NSString *)srcType options:(NSDictionary *)srcOpts withMappingModel:(id)mapping
           toDestinationURL:(id)dstURL destinationType:(NSString *)dstType destinationOptions:(NSDictionary *)dstOpts error:(id *)error {
    const char *s, *d;
    [mapping retain]; [_map release]; _map = mapping;
    if (error) *error = nil;
    if (_cancelled) { cd_fail(error, CDErrPersistentStoreOperation, @"migração cancelada"); return NO; }
    if ([dstType isEqual:NSInMemoryStoreType] || [srcType isEqual:NSInMemoryStoreType]) { _progress = 1; return YES; }
    s = cd_path(srcURL); d = cd_path(dstURL);
    if (!s || !d) { cd_fail(error, CDErrPersistentStoreOperation, @"URL de loja inválida"); return NO; }
    if (strcmp(s, d)) {
        NSString *sp = [NSString stringWithUTF8String:s], *dp = [NSString stringWithUTF8String:d];
        [[NSFileManager defaultManager] removeItemAtPath:dp error:0];
        if (![[NSFileManager defaultManager] copyItemAtPath:sp toPath:dp error:0]) {
            cd_fail(error, CDErrPersistentStoreOperation, @"não foi possível copiar a loja para o destino");
            return NO;
        }
    }
    _progress = 1;
    return YES;
}
@end

/* a política padrão da Apple: cada etapa dá certo sem fazer nada; subclasses sobrescrevem a que precisam */
@interface NSEntityMigrationPolicy : NSObject
@end
@implementation NSEntityMigrationPolicy
- (BOOL)beginEntityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)createDestinationInstancesForSourceInstance:(id)s entityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)endInstanceCreationForEntityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)createRelationshipsForDestinationInstance:(id)d entityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)endRelationshipCreationForEntityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)performCustomValidationForEntityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
- (BOOL)endEntityMapping:(id)m manager:(id)mgr error:(id *)e { return YES; }
@end

/* migração em etapas (macOS 14): o gerenciador guarda as etapas; a loja do mOS não precisa convertê-las */
@interface NSManagedObjectModelReference : NSObject
@property (readonly, retain) NSManagedObjectModel *resolvedModel;
@property (readonly, copy) NSString *versionChecksum;
@end
@implementation NSManagedObjectModelReference
@synthesize resolvedModel = _model, versionChecksum = _sum;
- (instancetype)initWithModel:(NSManagedObjectModel *)m versionChecksum:(NSString *)c {
    if ((self = [super init])) { _model = [m retain]; _sum = [c copy]; }
    return self;
}
- (instancetype)initWithFileURL:(NSURL *)u versionChecksum:(NSString *)c { return [self initWithModel:[[[NSManagedObjectModel alloc] init] autorelease] versionChecksum:c]; }
- (instancetype)initWithEntityVersionHashes:(NSDictionary *)h inBundle:(id)b versionChecksum:(NSString *)c { return [self initWithFileURL:nil versionChecksum:c]; }
- (instancetype)initWithName:(NSString *)n inBundle:(id)b versionChecksum:(NSString *)c { return [self initWithFileURL:nil versionChecksum:c]; }
- (void)dealloc { [_model release]; [_sum release]; [super dealloc]; }
@end
@interface NSMigrationStage : NSObject
@property (copy) NSString *label;
@end
@implementation NSMigrationStage
@synthesize label = _label;
- (void)dealloc { [_label release]; [super dealloc]; }
@end
@interface NSLightweightMigrationStage : NSMigrationStage
@property (readonly, copy) NSArray *versionChecksums;
@end
@implementation NSLightweightMigrationStage
@synthesize versionChecksums = _sums;
- (instancetype)initWithVersionChecksums:(NSArray *)s { if ((self = [super init])) _sums = [s copy]; return self; }
- (void)dealloc { [_sums release]; [super dealloc]; }
@end
@interface NSCustomMigrationStage : NSMigrationStage
@property (readonly, retain) NSManagedObjectModelReference *currentModel, *nextModel;
@property (copy) id willMigrateHandler, didMigrateHandler;
@end
@implementation NSCustomMigrationStage
@synthesize currentModel = _cur, nextModel = _next, willMigrateHandler = _will, didMigrateHandler = _did;
- (instancetype)initWithCurrentModelReference:(id)c nextModelReference:(id)n {
    if ((self = [super init])) { _cur = [c retain]; _next = [n retain]; }
    return self;
}
- (void)dealloc { [_cur release]; [_next release]; [_will release]; [_did release]; [super dealloc]; }
@end
@interface NSStagedMigrationManager : NSObject
@property (readonly, copy) NSArray *stages;
@property (readonly, retain) id container;
@end
@implementation NSStagedMigrationManager
@synthesize stages = _stages, container = _container;
- (instancetype)initWithMigrationStages:(NSArray *)s { if ((self = [super init])) _stages = [s copy]; return self; }
- (void)dealloc { [_stages release]; [_container release]; [super dealloc]; }
@end

/* ---------------------------------------------------------------- conflitos e gerações */

@interface NSMergeConflict : NSObject
@end
@implementation NSMergeConflict {
    id _src;
    NSDictionary *_obj, *_cached, *_persisted;
    NSUInteger _newv, _oldv;
}
- (instancetype)initWithSource:(id)src newVersion:(NSUInteger)nv oldVersion:(NSUInteger)ov cachedSnapshot:(NSDictionary *)c
             persistedSnapshot:(NSDictionary *)p {
    if ((self = [super init])) { _src = [src retain]; _newv = nv; _oldv = ov; _cached = [c retain]; _persisted = [p retain]; }
    return self;
}
- (void)dealloc { [_src release]; [_obj release]; [_cached release]; [_persisted release]; [super dealloc]; }
- (id)sourceObject { return _src; }
- (NSDictionary *)objectSnapshot { return _obj; }
- (NSDictionary *)cachedSnapshot { return _cached; }
- (NSDictionary *)persistedSnapshot { return _persisted; }
- (NSUInteger)newVersionNumber { return _newv; }
- (NSUInteger)oldVersionNumber { return _oldv; }
@end

@interface NSConstraintConflict : NSObject
@end
@implementation NSConstraintConflict {
    NSArray *_props, *_objs, *_snaps;
    id _db;
    NSDictionary *_dbSnap;
}
- (instancetype)initWithConstraint:(NSArray *)c databaseObject:(id)db databaseSnapshot:(NSDictionary *)ds
                 conflictingObjects:(NSArray *)objs conflictingSnapshots:(NSArray *)snaps {
    if ((self = [super init])) { _props = [c copy]; _db = [db retain]; _dbSnap = [ds retain]; _objs = [objs copy]; _snaps = [snaps copy]; }
    return self;
}
- (void)dealloc { [_props release]; [_db release]; [_dbSnap release]; [_objs release]; [_snaps release]; [super dealloc]; }
- (NSArray *)constraint { return _props; }
- (NSDictionary *)constraintValues { return [NSDictionary dictionary]; }
- (id)databaseObject { return _db; }
- (NSDictionary *)databaseSnapshot { return _dbSnap; }
- (NSArray *)conflictingObjects { return _objs; }
- (NSArray *)conflictingSnapshots { return _snaps; }
@end

@interface NSQueryGenerationToken : NSObject <NSCopying>
+ (instancetype)currentQueryGenerationToken;
@end
@implementation NSQueryGenerationToken
+ (instancetype)currentQueryGenerationToken { static id t; if (!t) t = [[self alloc] init]; return t; }
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
@end

/* ---------------------------------------------------------------- pedidos e resultados */

@implementation NSPersistentStoreRequest
@synthesize affectedStores = _stores;
- (void)dealloc { [_stores release]; [super dealloc]; }
- (NSUInteger)requestType { return 0; }
- (id)copyWithZone:(NSZone *)zone { NSPersistentStoreRequest *c = [[[self class] alloc] init]; c.affectedStores = _stores; return c; }
@end
@implementation NSPersistentStoreResult
@end
@implementation NSPersistentStoreAsynchronousResult {
    NSManagedObjectContext *_ctx;
    NSError *_err;
}
- (NSManagedObjectContext *)managedObjectContext { return _ctx; }
- (NSError *)operationError { return _err; }
- (id)progress { return nil; }
- (void)cancel {}
- (void)_mos_setContext:(NSManagedObjectContext *)c error:(NSError *)e {
    [_ctx release]; _ctx = [c retain];
    [_err release]; _err = [e retain];
}
- (void)dealloc { [_ctx release]; [_err release]; [super dealloc]; }
@end

@interface NSAsynchronousFetchResult : NSPersistentStoreAsynchronousResult
@property (readonly, retain) id fetchRequest;
@property (readonly, retain) NSArray *finalResult;
@end
@implementation NSAsynchronousFetchResult {
    id _req;
    NSArray *_final;
}
- (id)fetchRequest { return _req; }
- (NSArray *)finalResult { return _final; }
- (void)_mos_setRequest:(id)r result:(NSArray *)a { [_req release]; _req = [r retain]; [_final release]; _final = [a retain]; }
- (void)dealloc { [_req release]; [_final release]; [super dealloc]; }
@end

/* o fetch assíncrono roda na hora (o mOS não tem fila do contexto) e chama o bloco antes de -executeRequest: voltar */
@interface NSAsynchronousFetchRequest : NSPersistentStoreRequest
@property (readonly, retain) NSFetchRequest *fetchRequest;
@property (readonly, copy) void (^completionBlock)(NSAsynchronousFetchResult *);
@property NSInteger estimatedResultCount;
@end
@implementation NSAsynchronousFetchRequest
@synthesize fetchRequest = _fr, completionBlock = _block, estimatedResultCount = _estimate;
- (instancetype)initWithFetchRequest:(NSFetchRequest *)r completionBlock:(void (^)(NSAsynchronousFetchResult *))b {
    if ((self = [super init])) { _fr = [r retain]; _block = [b copy]; }
    return self;
}
- (void)dealloc { [_fr release]; [_block release]; [super dealloc]; }
- (NSUInteger)requestType { return 1; }
@end

@interface NSBatchDeleteResult : NSPersistentStoreResult
@property (retain) id result;
@property NSUInteger resultType;
@end
@implementation NSBatchDeleteResult
@synthesize result = _result, resultType = _rtype;
- (void)dealloc { [_result release]; [super dealloc]; }
@end
@interface NSBatchUpdateResult : NSPersistentStoreResult
@property (retain) id result;
@property NSUInteger resultType;
@end
@implementation NSBatchUpdateResult
@synthesize result = _result, resultType = _rtype;
- (void)dealloc { [_result release]; [super dealloc]; }
@end
@interface NSBatchInsertResult : NSPersistentStoreResult
@property (retain) id result;
@property NSUInteger resultType;
@end
@implementation NSBatchInsertResult
@synthesize result = _result, resultType = _rtype;
- (void)dealloc { [_result release]; [super dealloc]; }
@end

/* lote: o mOS apaga, atualiza e insere objeto a objeto e grava na hora, como o Core Data faz direto na loja (os
 * objetos já carregados num contexto não são avisados, como no macOS) */
@interface NSBatchDeleteRequest : NSPersistentStoreRequest
@property (readonly, retain) NSFetchRequest *fetchRequest;
@property NSUInteger resultType;
- (instancetype)initWithFetchRequest:(NSFetchRequest *)r;
- (instancetype)initWithObjectIDs:(NSArray *)ids;
@end
@implementation NSBatchDeleteRequest {
    NSFetchRequest *_fr;
    NSArray *_ids;
    NSUInteger _rt;
}
- (instancetype)initWithFetchRequest:(NSFetchRequest *)r { if ((self = [super init])) _fr = [r retain]; return self; }
- (instancetype)initWithObjectIDs:(NSArray *)ids { if ((self = [super init])) _ids = [ids copy]; return self; }
- (void)dealloc { [_fr release]; [_ids release]; [super dealloc]; }
- (NSFetchRequest *)fetchRequest { return _fr; }
- (NSArray *)_mos_ids { return _ids; }
- (NSUInteger)resultType { return _rt; }
- (void)setResultType:(NSUInteger)t { _rt = t; }
- (NSUInteger)requestType { return 7; }
@end
@interface NSBatchUpdateRequest : NSPersistentStoreRequest
@property (copy) NSString *entityName;
@property (retain) NSEntityDescription *entity;
@property (retain) id predicate;
@property (copy) NSDictionary *propertiesToUpdate;
@property NSUInteger resultType;
@property BOOL includesSubentities;
@end
@implementation NSBatchUpdateRequest
@synthesize entityName = _name, entity = _entity, predicate = _pred, propertiesToUpdate = _props, resultType = _rt,
    includesSubentities = _subs;
+ (instancetype)batchUpdateRequestWithEntityName:(NSString *)n { return [[[self alloc] initWithEntityName:n] autorelease]; }
- (instancetype)initWithEntityName:(NSString *)n { if ((self = [super init])) { self.entityName = n; _subs = YES; } return self; }
- (instancetype)initWithEntity:(NSEntityDescription *)e { if ((self = [self initWithEntityName:e.name])) self.entity = e; return self; }
- (void)dealloc { [_name release]; [_entity release]; [_pred release]; [_props release]; [super dealloc]; }
- (NSUInteger)requestType { return 6; }
@end
@interface NSBatchInsertRequest : NSPersistentStoreRequest
@property (copy) NSString *entityName;
@property (retain) NSEntityDescription *entity;
@property (copy) NSArray *objectsToInsert;
@property NSUInteger resultType;
@property (copy) BOOL (^dictionaryHandler)(NSMutableDictionary *);
@property (copy) BOOL (^managedObjectHandler)(id);
@end
@implementation NSBatchInsertRequest
@synthesize entityName = _name, entity = _entity, objectsToInsert = _objs, resultType = _rt, dictionaryHandler = _dh,
    managedObjectHandler = _mh;
+ (instancetype)batchInsertRequestWithEntityName:(NSString *)n objects:(NSArray *)o { return [[[self alloc] initWithEntityName:n objects:o] autorelease]; }
- (instancetype)initWithEntityName:(NSString *)n objects:(NSArray *)o { if ((self = [super init])) { self.entityName = n; self.objectsToInsert = o; } return self; }
- (instancetype)initWithEntity:(NSEntityDescription *)e objects:(NSArray *)o { if ((self = [self initWithEntityName:e.name objects:o])) self.entity = e; return self; }
- (instancetype)initWithEntityName:(NSString *)n dictionaryHandler:(BOOL (^)(NSMutableDictionary *))h { if ((self = [self initWithEntityName:n objects:nil])) self.dictionaryHandler = h; return self; }
- (instancetype)initWithEntity:(NSEntityDescription *)e dictionaryHandler:(BOOL (^)(NSMutableDictionary *))h { if ((self = [self initWithEntity:e objects:nil])) self.dictionaryHandler = h; return self; }
- (instancetype)initWithEntityName:(NSString *)n managedObjectHandler:(BOOL (^)(id))h { if ((self = [self initWithEntityName:n objects:nil])) self.managedObjectHandler = h; return self; }
- (instancetype)initWithEntity:(NSEntityDescription *)e managedObjectHandler:(BOOL (^)(id))h { if ((self = [self initWithEntity:e objects:nil])) self.managedObjectHandler = h; return self; }
- (void)dealloc { [_name release]; [_entity release]; [_objs release]; [_dh release]; [_mh release]; [super dealloc]; }
- (NSUInteger)requestType { return 5; }
@end

/* gravação pedida a uma loja incremental: guarda os conjuntos */
@interface NSSaveChangesRequest : NSPersistentStoreRequest
@property (readonly, retain) NSSet *insertedObjects, *updatedObjects, *deletedObjects, *lockedObjects;
@end
@implementation NSSaveChangesRequest
@synthesize insertedObjects = _ins, updatedObjects = _upd, deletedObjects = _del, lockedObjects = _lock;
- (instancetype)initWithInsertedObjects:(NSSet *)i updatedObjects:(NSSet *)u deletedObjects:(NSSet *)d lockedObjects:(NSSet *)l {
    if ((self = [super init])) { _ins = [i copy]; _upd = [u copy]; _del = [d copy]; _lock = [l copy]; }
    return self;
}
- (void)dealloc { [_ins release]; [_upd release]; [_del release]; [_lock release]; [super dealloc]; }
- (NSUInteger)requestType { return 2; }
@end

/* ---------------------------------------------------------------- histórico persistente (sem registro de transações) */

@interface NSPersistentHistoryToken : NSObject <NSCopying>
@end
@implementation NSPersistentHistoryToken
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (BOOL)isEqual:(id)o { return [o isKindOfClass:[NSPersistentHistoryToken class]]; }
- (NSUInteger)hash { return 7; }
@end
@interface NSPersistentHistoryChange : NSObject
@end
@implementation NSPersistentHistoryChange
+ (NSEntityDescription *)entityDescription { return nil; }
+ (NSEntityDescription *)entityDescriptionWithContext:(NSManagedObjectContext *)c { return nil; }
+ (NSFetchRequest *)fetchRequest { return nil; }
- (long long)changeID { return 0; }
- (id)changedObjectID { return nil; }
- (NSInteger)changeType { return 0; }
- (NSDictionary *)tombstone { return nil; }
- (id)transaction { return nil; }
- (NSSet *)updatedProperties { return nil; }
@end
@interface NSPersistentHistoryTransaction : NSObject
@end
@implementation NSPersistentHistoryTransaction
+ (NSEntityDescription *)entityDescription { return nil; }
+ (NSEntityDescription *)entityDescriptionWithContext:(NSManagedObjectContext *)c { return nil; }
+ (NSFetchRequest *)fetchRequest { return nil; }
- (NSDate *)timestamp { return nil; }
- (NSArray *)changes { return [NSArray array]; }
- (long long)transactionNumber { return 0; }
- (NSString *)storeID { return nil; }
- (NSString *)bundleID { return nil; }
- (NSString *)processID { return nil; }
- (NSString *)contextName { return nil; }
- (NSString *)author { return nil; }
- (NSPersistentHistoryToken *)token { return [[[NSPersistentHistoryToken alloc] init] autorelease]; }
- (id)objectIDNotification { return nil; }
@end
@interface NSPersistentHistoryResult : NSPersistentStoreResult
@property (readonly) NSInteger resultType;
@property (readonly, retain) id result;
@end
@implementation NSPersistentHistoryResult {
    NSInteger _rt;
    id _res;
}
- (NSInteger)resultType { return _rt; }
- (id)result { return _res; }
- (void)_mos_setType:(NSInteger)t result:(id)r { _rt = t; [_res release]; _res = [r retain]; }
- (void)dealloc { [_res release]; [super dealloc]; }
@end
@interface NSPersistentHistoryChangeRequest : NSPersistentStoreRequest
@property NSInteger resultType;
@property (readonly, retain) NSPersistentHistoryToken *token;
@property (retain) NSFetchRequest *fetchRequest;
@end
@implementation NSPersistentHistoryChangeRequest
@synthesize resultType = _rt, token = _token, fetchRequest = _fr;
+ (instancetype)fetchHistoryAfterDate:(NSDate *)d { NSPersistentHistoryChangeRequest *r = [[[self alloc] init] autorelease]; r.resultType = 5; return r; }
+ (instancetype)fetchHistoryAfterToken:(NSPersistentHistoryToken *)t { return [self fetchHistoryAfterDate:nil]; }
+ (instancetype)fetchHistoryAfterTransaction:(id)t { return [self fetchHistoryAfterDate:nil]; }
+ (instancetype)fetchHistoryWithFetchRequest:(NSFetchRequest *)f { NSPersistentHistoryChangeRequest *r = [self fetchHistoryAfterDate:nil]; r.fetchRequest = f; return r; }
+ (instancetype)deleteHistoryBeforeDate:(NSDate *)d { NSPersistentHistoryChangeRequest *r = [[[self alloc] init] autorelease]; r.resultType = 1; return r; }
+ (instancetype)deleteHistoryBeforeToken:(NSPersistentHistoryToken *)t { return [self deleteHistoryBeforeDate:nil]; }
+ (instancetype)deleteHistoryBeforeTransaction:(id)t { return [self deleteHistoryBeforeDate:nil]; }
- (void)dealloc { [_token release]; [_fr release]; [super dealloc]; }
- (NSUInteger)requestType { return 8; }
@end

/* ---------------------------------------------------------------- lojas incremental e atômica (base para subclasses) */

@interface NSIncrementalStore : NSPersistentStore
@end
@implementation NSIncrementalStore
+ (id)identifierForNewStoreAtURL:(NSURL *)u { return [[NSUUID UUID] UUIDString]; }
- (id)executeRequest:(id)req withContext:(NSManagedObjectContext *)c error:(id *)e { cd_fail(e, CDErrPersistentStoreUnsupportedRequestType, nil); return nil; }
- (id)newValuesForObjectWithID:(id)oid withContext:(NSManagedObjectContext *)c error:(id *)e { return nil; }
- (id)newValueForRelationship:(id)r forObjectWithID:(id)oid withContext:(NSManagedObjectContext *)c error:(id *)e { return nil; }
- (NSArray *)obtainPermanentIDsForObjects:(NSArray *)a error:(id *)e { return [NSArray array]; }
- (void)managedObjectContextDidRegisterObjectsWithIDs:(NSArray *)a {}
- (void)managedObjectContextDidUnregisterObjectsWithIDs:(NSArray *)a {}
- (id)newObjectIDForEntity:(NSEntityDescription *)e referenceObject:(id)ref {
    unsigned long oid = [ref respondsToSelector:@selector(unsignedLongValue)] ? [ref unsignedLongValue] : (unsigned long)[ref hash];
    return [[NSManagedObjectID alloc] _mos_initWithEntity:e oid:oid store:self];
}
- (id)referenceObjectForObjectID:(id)oid { return [NSNumber numberWithUnsignedLong:[oid _mos_oid]]; }
@end
@interface NSIncrementalStoreNode : NSObject
@end
@implementation NSIncrementalStoreNode {
    id _oid;
    NSDictionary *_values;
    unsigned long long _version;
}
- (instancetype)initWithObjectID:(id)oid withValues:(NSDictionary *)v version:(unsigned long long)ver {
    if ((self = [super init])) { _oid = [oid retain]; _values = [v copy]; _version = ver; }
    return self;
}
- (void)dealloc { [_oid release]; [_values release]; [super dealloc]; }
- (void)updateWithValues:(NSDictionary *)v version:(unsigned long long)ver { [_values release]; _values = [v copy]; _version = ver; }
- (id)objectID { return _oid; }
- (unsigned long long)version { return _version; }
- (id)valueForPropertyDescription:(NSPropertyDescription *)p { return [_values objectForKey:p.name]; }
@end
@interface NSAtomicStore : NSPersistentStore
@end
@implementation NSAtomicStore {
    NSMutableSet *_nodes;
}
- (void)dealloc { [_nodes release]; [super dealloc]; }
- (BOOL)load:(id *)e { return YES; }
- (BOOL)save:(id *)e { return YES; }
- (id)newCacheNodeForManagedObject:(id)o { return nil; }
- (void)updateCacheNode:(id)n fromManagedObject:(id)o {}
- (NSSet *)cacheNodes { return _nodes ? _nodes : [NSSet set]; }
- (void)addCacheNodes:(NSSet *)s { if (!_nodes) _nodes = [[NSMutableSet alloc] init]; for (id n in s) [_nodes addObject:n]; }
- (void)willRemoveCacheNodes:(NSSet *)s { for (id n in s) [_nodes removeObject:n]; }
- (id)cacheNodeForObjectID:(id)oid { for (id n in _nodes) if ([[n objectID] isEqual:oid]) return n; return nil; }
- (id)objectIDForEntity:(NSEntityDescription *)e referenceObject:(id)ref {
    unsigned long oid = [ref respondsToSelector:@selector(unsignedLongValue)] ? [ref unsignedLongValue] : (unsigned long)[ref hash];
    return [[[NSManagedObjectID alloc] _mos_initWithEntity:e oid:oid store:self] autorelease];
}
- (id)newReferenceObjectForManagedObject:(id)o { return [[NSNumber numberWithUnsignedLong:[o _mos_oid]] retain]; }
- (id)referenceObjectForObjectID:(id)oid { return [NSNumber numberWithUnsignedLong:[oid _mos_oid]]; }
@end
@interface NSAtomicStoreCacheNode : NSObject
@property (retain) NSMutableDictionary *propertyCache;
@end
@implementation NSAtomicStoreCacheNode {
    id _oid;
}
@synthesize propertyCache = _cache;
- (instancetype)initWithObjectID:(id)oid { if ((self = [super init])) _oid = [oid retain]; return self; }
- (void)dealloc { [_oid release]; [_cache release]; [super dealloc]; }
- (id)objectID { return _oid; }
- (id)valueForKey:(NSString *)k { return [_cache objectForKey:k]; }
- (void)setValue:(id)v forKey:(NSString *)k {
    if (!_cache) _cache = [[NSMutableDictionary alloc] init];
    if (v) [_cache setObject:v forKey:k]; else [_cache removeObjectForKey:k];
}
@end

/* Spotlight: o mOS não indexa; o delegado só guarda o estado */
@interface NSCoreDataCoreSpotlightDelegate : NSObject
@property (readonly, getter=isIndexingEnabled) BOOL indexingEnabled;
@end
@implementation NSCoreDataCoreSpotlightDelegate {
    BOOL _on;
}
- (instancetype)initForStoreWithDescription:(id)d coordinator:(NSPersistentStoreCoordinator *)c { return [super init]; }
- (instancetype)initForStoreWithDescription:(id)d model:(NSManagedObjectModel *)m { return [super init]; }
- (BOOL)isIndexingEnabled { return _on; }
- (void)startSpotlightIndexing { _on = YES; }
- (void)stopSpotlightIndexing { _on = NO; }
- (NSString *)domainIdentifier { return @"com.apple.coredata.spotlight"; }
- (NSString *)indexName { return nil; }
- (id)attributeSetForObject:(id)o { return nil; }
- (void)deleteSpotlightIndexWithCompletionHandler:(void (^)(NSError *))h { if (h) h(nil); }
@end

/* ---------------------------------------------------------------- executeRequest: dos pedidos que não são fetch */

static NSManagedObject *cd_unwrap(NSManagedObjectContext *ctx, id o) {
    if ([o isKindOfClass:[NSManagedObjectID class]]) return [ctx objectWithID:o];
    return o;
}
static NSArray *cd_batch_targets(NSManagedObjectContext *ctx, NSString *entity, id pred, id *error) {
    NSFetchRequest *fr = [NSFetchRequest fetchRequestWithEntityName:entity];
    fr.predicate = pred;
    fr.includesPendingChanges = NO;
    return [ctx executeFetchRequest:fr error:error];
}
/* o lote vai direto para a loja: um contexto auxiliar no mesmo coordenador faz o trabalho e grava */
static NSManagedObjectContext *cd_batch_ctx(NSManagedObjectContext *ctx) {
    NSManagedObjectContext *c = [[[NSManagedObjectContext alloc] initWithConcurrencyType:1] autorelease];
    NSManagedObjectContext *root = ctx;
    while (root.parentContext) root = root.parentContext;
    c.persistentStoreCoordinator = root.persistentStoreCoordinator;
    return c;
}
static id cd_batch_result(Class cls, NSUInteger rt, NSArray *ids) {
    NSBatchDeleteResult *r = [[[cls alloc] init] autorelease];
    r.resultType = rt;
    /* 0 = status (NSNumber YES), 1 = ids, 2 = contagem (o mesmo para update; insert: 0 status, 1 ids, 2 contagem) */
    r.result = rt == 1 ? (id)ids : rt == 2 ? (id)[NSNumber numberWithUnsignedLong:ids.count] : (id)[NSNumber numberWithBool:YES];
    return r;
}
id cd_execute_extra(NSManagedObjectContext *ctx, id req, id *error, BOOL *handled) {
    *handled = YES;
    if ([req isKindOfClass:[NSAsynchronousFetchRequest class]]) {
        NSAsynchronousFetchRequest *r = req;
        NSAsynchronousFetchResult *res = [[[NSAsynchronousFetchResult alloc] init] autorelease];
        id err = nil;
        NSArray *a = [ctx executeFetchRequest:r.fetchRequest error:&err];
        [res _mos_setRequest:r result:a];
        [res _mos_setContext:ctx error:err];
        if (r.completionBlock) r.completionBlock(res);
        return res;
    }
    if ([req isKindOfClass:[NSBatchDeleteRequest class]]) {
        NSBatchDeleteRequest *r = req;
        NSManagedObjectContext *bc = cd_batch_ctx(ctx);
        NSArray *objs = [r _mos_ids];
        NSMutableArray *ids = [NSMutableArray array];
        if (!objs && r.fetchRequest) {
            NSFetchRequest *fr = [[r.fetchRequest copy] autorelease];
            fr.includesPendingChanges = NO;
            fr.resultType = 0;
            objs = [bc executeFetchRequest:fr error:error];
        }
        for (id o in objs) {
            NSManagedObject *x = cd_unwrap(bc, o);
            if (!x) continue;
            [ids addObject:[x objectID]];
            [bc deleteObject:x];
        }
        if (![bc save:error]) return nil;
        return cd_batch_result([NSBatchDeleteResult class], r.resultType, ids);
    }
    if ([req isKindOfClass:[NSBatchUpdateRequest class]]) {
        NSBatchUpdateRequest *r = req;
        NSManagedObjectContext *bc = cd_batch_ctx(ctx);
        NSArray *objs = cd_batch_targets(bc, r.entityName, r.predicate, error);
        NSMutableArray *ids = [NSMutableArray array];
        for (NSManagedObject *o in objs) {
            for (id k in [r.propertiesToUpdate allKeys]) {
                id v = [r.propertiesToUpdate objectForKey:k];
                NSString *key = [k isKindOfClass:[NSString class]] ? k : [k name];
                if ([v respondsToSelector:@selector(expressionValueWithObject:context:)])
                    v = [v performSelector:@selector(expressionValueWithObject:context:) withObject:o withObject:nil];
                [o setValue:v forKey:key];
            }
            [ids addObject:[o objectID]];
        }
        if (![bc save:error]) return nil;
        return cd_batch_result([NSBatchUpdateResult class], r.resultType, ids);
    }
    if ([req isKindOfClass:[NSBatchInsertRequest class]]) {
        NSBatchInsertRequest *r = req;
        NSManagedObjectContext *bc = cd_batch_ctx(ctx);
        NSMutableArray *made = [NSMutableArray array], *ids = [NSMutableArray array];
        NSString *name = r.entityName ? r.entityName : r.entity.name;
        for (NSDictionary *d in r.objectsToInsert) {
            NSManagedObject *o = [NSEntityDescription insertNewObjectForEntityForName:name inManagedObjectContext:bc];
            for (NSString *k in [d allKeys]) [o setValue:[d objectForKey:k] forKey:k];
            [made addObject:o];
        }
        if (r.dictionaryHandler) {
            for (;;) {
                NSMutableDictionary *d = [NSMutableDictionary dictionary];
                if (r.dictionaryHandler(d)) break;
                NSManagedObject *o = [NSEntityDescription insertNewObjectForEntityForName:name inManagedObjectContext:bc];
                for (NSString *k in [d allKeys]) [o setValue:[d objectForKey:k] forKey:k];
                [made addObject:o];
            }
        }
        if (r.managedObjectHandler) {
            for (;;) {
                NSManagedObject *o = [NSEntityDescription insertNewObjectForEntityForName:name inManagedObjectContext:bc];
                if (r.managedObjectHandler(o)) { [bc deleteObject:o]; break; }
                [made addObject:o];
            }
        }
        if (![bc save:error]) return nil;
        for (NSManagedObject *o in made) [ids addObject:[o objectID]];
        return cd_batch_result([NSBatchInsertResult class], r.resultType, ids);
    }
    if ([req isKindOfClass:[NSPersistentHistoryChangeRequest class]]) {
        NSPersistentHistoryResult *res = [[[NSPersistentHistoryResult alloc] init] autorelease];
        NSInteger rt = [(NSPersistentHistoryChangeRequest *)req resultType];
        [res _mos_setType:rt result:rt == 1 ? (id)[NSNumber numberWithBool:YES] : rt == 2 ? (id)[NSNumber numberWithInt:0] : (id)[NSArray array]];
        return res;
    }
    if ([req isKindOfClass:[NSSaveChangesRequest class]]) {
        return [ctx save:error] ? [NSArray array] : nil;
    }
    *handled = NO;
    return nil;
}

/* ---------------------------------------------------------------- NSFetchedResultsController */

@protocol NSFetchedResultsSectionInfo
@end

@interface CDFRCSection : NSObject <NSFetchedResultsSectionInfo>
@property (copy) NSString *name;
@property (copy) NSString *indexTitle;
@property (retain) NSMutableArray *objects;
@end
@implementation CDFRCSection
@synthesize name = _name, indexTitle = _title, objects = _objects;
- (void)dealloc { [_name release]; [_title release]; [_objects release]; [super dealloc]; }
- (NSUInteger)numberOfObjects { return _objects.count; }
@end

@interface NSFetchedResultsController : NSObject
@property (readonly, retain) NSFetchRequest *fetchRequest;
@property (readonly, retain) NSManagedObjectContext *managedObjectContext;
@property (readonly, copy) NSString *sectionNameKeyPath, *cacheName;
@property (assign) id delegate;
@property (readonly, retain) NSArray *fetchedObjects;
@end
@implementation NSFetchedResultsController {
    NSFetchRequest *_fr;
    NSManagedObjectContext *_ctx;
    NSString *_kp, *_cache;
    NSArray *_objs;
    NSMutableArray *_sections;
    id _delegate;
    BOOL _observing;
}
+ (void)deleteCacheWithName:(NSString *)n {}
- (instancetype)initWithFetchRequest:(NSFetchRequest *)fr managedObjectContext:(NSManagedObjectContext *)ctx
                  sectionNameKeyPath:(NSString *)kp cacheName:(NSString *)cn {
    if ((self = [super init])) { _fr = [fr retain]; _ctx = [ctx retain]; _kp = [kp copy]; _cache = [cn copy]; }
    return self;
}
- (void)dealloc {
    if (_observing) [[NSNotificationCenter defaultCenter] removeObserver:self];
    [_fr release]; [_ctx release]; [_kp release]; [_cache release]; [_objs release]; [_sections release];
    [super dealloc];
}
- (NSFetchRequest *)fetchRequest { return _fr; }
- (NSManagedObjectContext *)managedObjectContext { return _ctx; }
- (NSString *)sectionNameKeyPath { return _kp; }
- (NSString *)cacheName { return _cache; }
- (id)delegate { return _delegate; }
- (void)setDelegate:(id)d { _delegate = d; }
- (NSArray *)fetchedObjects { return _objs; }
static NSString *cd_section_name(id o, NSString *kp) {
    id v = kp ? [o valueForKeyPath:kp] : nil;
    if (!v) return @"";
    return [v isKindOfClass:[NSString class]] ? v : [v description];
}
- (NSString *)sectionIndexTitleForSectionName:(NSString *)n {
    if ([_delegate respondsToSelector:@selector(controller:sectionIndexTitleForSectionName:)])
        return [_delegate performSelector:@selector(controller:sectionIndexTitleForSectionName:) withObject:self withObject:n];
    return n.length ? [[n substringToIndex:1] uppercaseString] : n;
}
- (void)_mos_build {
    [_sections release];
    _sections = [[NSMutableArray alloc] init];
    for (id o in _objs) {
        NSString *n = cd_section_name(o, _kp);
        CDFRCSection *s = [_sections lastObject];
        if (!s || ![s.name isEqualToString:n]) {
            s = [[[CDFRCSection alloc] init] autorelease];
            s.name = n;
            s.indexTitle = [self sectionIndexTitleForSectionName:n];
            s.objects = [NSMutableArray array];
            [_sections addObject:s];
        }
        [s.objects addObject:o];
    }
    if (!_kp && !_sections.count) {
        CDFRCSection *s = [[[CDFRCSection alloc] init] autorelease];
        s.name = @""; s.objects = [NSMutableArray array];
        [_sections addObject:s];
    }
}
- (BOOL)performFetch:(id *)error {
    NSArray *r = [_ctx executeFetchRequest:_fr error:error];
    if (!r) return NO;
    [_objs release];
    _objs = [r retain];
    [self _mos_build];
    if (!_observing) {
        _observing = YES;
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_mos_contextChanged:)
                                                     name:NSManagedObjectContextObjectsDidChangeNotification object:_ctx];
    }
    return YES;
}
- (NSArray *)sections { return _sections; }
- (NSArray *)sectionIndexTitles {
    NSMutableArray *a = [NSMutableArray array];
    for (CDFRCSection *s in _sections) if (s.indexTitle && ![a containsObject:s.indexTitle]) [a addObject:s.indexTitle];
    return a;
}
- (NSInteger)sectionForSectionIndexTitle:(NSString *)t atIndex:(NSInteger)i {
    for (NSUInteger k = 0; k < _sections.count; k++)
        if ([[[_sections objectAtIndex:k] indexTitle] isEqualToString:t]) return (NSInteger)k;
    return 0;
}
- (id)objectAtIndexPath:(NSIndexPath *)ip {
    NSUInteger sec = ip.length > 1 ? [ip indexAtPosition:0] : 0, row = [ip indexAtPosition:ip.length > 1 ? 1 : 0];
    CDFRCSection *s = sec < _sections.count ? [_sections objectAtIndex:sec] : nil;
    return s && row < s.objects.count ? [s.objects objectAtIndex:row] : nil;
}
- (NSIndexPath *)indexPathForObject:(id)o {
    for (NSUInteger sec = 0; sec < _sections.count; sec++) {
        NSUInteger row = [[[_sections objectAtIndex:sec] objects] indexOfObjectIdenticalTo:o];
        if (row != (NSUInteger)NSNotFound) {
            NSUInteger idx[2] = { sec, row };
            return [NSIndexPath indexPathWithIndexes:idx length:2];
        }
    }
    return nil;
}
/* o contexto mudou: busca de novo e conta ao delegate o que entrou, saiu, mudou ou mexeu de lugar */
- (void)_mos_contextChanged:(id)note {
    NSArray *old = [[_objs retain] autorelease];
    NSMutableArray *oldPaths = [NSMutableArray array];
    NSDictionary *info = [note userInfo];
    NSSet *upd = [info objectForKey:NSUpdatedObjectsKey];
    NSArray *now;
    BOOL wantsObj = [_delegate respondsToSelector:@selector(controller:didChangeObject:atIndexPath:forChangeType:newIndexPath:)];
    for (id o in old) { NSIndexPath *p = [self indexPathForObject:o]; [oldPaths addObject:p ? (id)p : (id)[NSNull null]]; }
    now = [_ctx executeFetchRequest:_fr error:0];
    if (!now) return;
    if ([now isEqualToArray:old] && !upd.count) return;
    if ([_delegate respondsToSelector:@selector(controllerWillChangeContent:)])
        [_delegate performSelector:@selector(controllerWillChangeContent:) withObject:self];
    [_objs release];
    _objs = [now retain];
    [self _mos_build];
    if (wantsObj) {
        typedef void (*cd_chg_fn)(id, SEL, id, id, id, NSUInteger, id);
        cd_chg_fn fn = (cd_chg_fn)objc_msgSend;
        SEL sel = @selector(controller:didChangeObject:atIndexPath:forChangeType:newIndexPath:);
        for (NSUInteger i = 0; i < old.count; i++) {
            id o = [old objectAtIndex:i];
            if ([now indexOfObjectIdenticalTo:o] == (NSUInteger)NSNotFound)
                fn(_delegate, sel, self, o, [oldPaths objectAtIndex:i], 2 /* NSFetchedResultsChangeDelete */, nil);
        }
        for (id o in now) {
            NSUInteger oi = [old indexOfObjectIdenticalTo:o];
            NSIndexPath *np = [self indexPathForObject:o];
            if (oi == (NSUInteger)NSNotFound) fn(_delegate, sel, self, o, nil, 1 /* Insert */, np);
            else if (![[oldPaths objectAtIndex:oi] isEqual:np]) fn(_delegate, sel, self, o, [oldPaths objectAtIndex:oi], 3 /* Move */, np);
            else if ([upd containsObject:o]) fn(_delegate, sel, self, o, np, 4 /* Update */, nil);
        }
    }
    if ([_delegate respondsToSelector:@selector(controllerDidChangeContent:)])
        [_delegate performSelector:@selector(controllerDidChangeContent:) withObject:self];
}
@end
