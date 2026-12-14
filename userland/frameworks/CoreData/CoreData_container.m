/*
 * mOS — CoreData.framework: constantes, NSPersistentStore, NSPersistentStoreDescription, NSPersistentContainer e
 * NSMergePolicy. Os valores das constantes são os do Core Data do macOS (lidos com dlsym no host,
 * tools/coredata_dylib_hosttest.sh confere os principais).
 *
 * NSPersistentContainer segue o macOS: a pasta padrão é ~/Library/Application Support/<nome do processo> e a loja é
 * <pasta>/<nome>.sqlite, com migração e inferência de mapeamento ligadas. Sem um modelo compilado (.momd), o mOS cria
 * um modelo vazio em vez de falhar; as entidades nascem pelo nome (CoreData.m).
 * O NSPersistentCloudKitContainer não sincroniza: é o contêiner local com as opções do CloudKit guardadas.
 */
#import "cd_priv.h"
#include <string.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- constantes */

#define CDK(n, v) NSString *const n = @v;
CDK(NSSQLiteStoreType, "SQLite")
CDK(NSInMemoryStoreType, "InMemory")
CDK(NSBinaryStoreType, "Binary")
CDK(NSXMLStoreType, "XML")
CDK(NSXPCStoreType, "NSXPCStore")
CDK(NSInferMappingModelAutomaticallyOption, "NSInferMappingModelAutomaticallyOption")
CDK(NSMigratePersistentStoresAutomaticallyOption, "NSMigratePersistentStoresAutomaticallyOption")
CDK(NSReadOnlyPersistentStoreOption, "NSReadOnlyPersistentStoreOption")
CDK(NSPersistentStoreFileProtectionKey, "NSPersistentStoreFileProtectionKey")
CDK(NSSQLitePragmasOption, "NSSQLitePragmasOption")
CDK(NSPersistentStoreTimeoutOption, "NSPersistentStoreTimeoutOption")
CDK(NSSQLiteAnalyzeOption, "NSSQLiteAnalyzeOption")
CDK(NSSQLiteManualVacuumOption, "NSSQLiteManualVacuumOption")
CDK(NSIgnorePersistentStoreVersioningOption, "NSIgnorePersistentStoreVersioningOption")
CDK(NSValidateXMLStoreOption, "NSValidateXMLStoreOption")
CDK(NSPersistentHistoryTrackingKey, "NSPersistentHistoryTrackingKey")
CDK(NSPersistentHistoryTokenKey, "historyToken")
CDK(NSPersistentStoreURLKey, "storeURL")
CDK(NSPersistentStoreRemoteChangeNotification, "NSPersistentStoreRemoteChangeNotification")
CDK(NSPersistentStoreRemoteChangeNotificationPostOptionKey, "NSPersistentStoreRemoteChangeNotificationOptionKey")
CDK(NSPersistentStoreDeferredLightweightMigrationOptionKey, "NSPersistentStoreDeferredLightweightMigrationOptionKey")
CDK(NSPersistentStoreStagedMigrationManagerOptionKey, "NSPersistentStoreStagedMigrationManagerOptionKey")
CDK(NSPersistentStoreModelVersionChecksumKey, "NSStoreModelVersionChecksumKey")
CDK(NSPersistentStoreConnectionPoolMaxSizeKey, "NSPersistentStoreConnectionPoolMaxSize")
CDK(NSPersistentStoreOSCompatibility, "NSPersistentStoreOSCompatibility")
CDK(NSCoreDataCoreSpotlightExporter, "NSCoreDataCoreSpotlightExporter")
CDK(NSBinaryStoreSecureDecodingClasses, "NSBinaryStoreSecureDecodingClasses")
CDK(NSBinaryStoreInsecureDecodingCompatibilityOption, "_NSBinaryStoreInsecureDecodingCompatibilityOption")
CDK(NSStoreTypeKey, "NSStoreType")
CDK(NSStoreUUIDKey, "NSStoreUUID")
CDK(NSStoreModelVersionHashesKey, "NSStoreModelVersionHashes")
CDK(NSStoreModelVersionIdentifiersKey, "NSStoreModelVersionIdentifiers")
CDK(NSManagedObjectContextDidSaveNotification, "NSManagingContextDidSaveChangesNotification")
CDK(NSManagedObjectContextWillSaveNotification, "NSManagingContextWillSaveChangesNotification")
CDK(NSManagedObjectContextObjectsDidChangeNotification, "NSObjectsChangedInManagingContextNotification")
CDK(NSManagedObjectContextDidSaveObjectIDsNotification, "NSManagedObjectContextDidSaveObjectIDsNotification")
CDK(NSManagedObjectContextDidMergeChangesObjectIDsNotification, "NSManagedObjectContextDidMergeChangesObjectIDsNotification")
CDK(NSManagedObjectContextQueryGenerationKey, "newQueryGeneration")
CDK(NSPersistentStoreCoordinatorStoresDidChangeNotification, "NSPersistentStoreCoordinatorStoresDidChangeNotification")
CDK(NSPersistentStoreCoordinatorStoresWillChangeNotification, "NSPersistentStoreCoordinatorStoresWillChangeNotification")
CDK(NSPersistentStoreCoordinatorWillRemoveStoreNotification, "NSPersistentStoreCoordinatorWillRemoveStoreNotification")
CDK(NSAddedPersistentStoresKey, "added")
CDK(NSRemovedPersistentStoresKey, "removed")
CDK(NSUUIDChangedPersistentStoresKey, "changedUUID")
CDK(NSInsertedObjectsKey, "inserted")
CDK(NSUpdatedObjectsKey, "updated")
CDK(NSDeletedObjectsKey, "deleted")
CDK(NSRefreshedObjectsKey, "refreshed")
CDK(NSInvalidatedObjectsKey, "invalidated")
CDK(NSInvalidatedAllObjectsKey, "invalidatedAll")
CDK(NSInsertedObjectIDsKey, "inserted_objectIDs")
CDK(NSUpdatedObjectIDsKey, "updated_objectIDs")
CDK(NSDeletedObjectIDsKey, "deleted_objectIDs")
CDK(NSRefreshedObjectIDsKey, "refreshed_objectIDs")
CDK(NSInvalidatedObjectIDsKey, "invalidated_objectIDs")
CDK(NSDetailedErrorsKey, "NSDetailedErrors")
CDK(NSValidationObjectErrorKey, "NSValidationErrorObject")
CDK(NSValidationKeyErrorKey, "NSValidationErrorKey")
CDK(NSValidationPredicateErrorKey, "NSValidationErrorPredicate")
CDK(NSValidationValueErrorKey, "NSValidationErrorValue")
CDK(NSAffectedStoresErrorKey, "NSAffectedStoresErrorKey")
CDK(NSAffectedObjectsErrorKey, "NSAffectedObjectsErrorKey")
CDK(NSPersistentStoreSaveConflictsErrorKey, "conflictList")
CDK(NSSQLiteErrorDomain, "NSSQLiteErrorDomain")
CDK(NSMigrationManagerKey, "manager")
CDK(NSMigrationSourceObjectKey, "source")
CDK(NSMigrationDestinationObjectKey, "destination")
CDK(NSMigrationEntityMappingKey, "entityMapping")
CDK(NSMigrationPropertyMappingKey, "propertyMapping")
CDK(NSMigrationEntityPolicyKey, "entityPolicy")
CDK(NSPersistentStoreUbiquitousContentNameKey, "NSPersistentStoreUbiquitousContentNameKey")
CDK(NSPersistentStoreUbiquitousContentURLKey, "NSPersistentStoreUbiquitousContentURLKey")
CDK(NSPersistentStoreUbiquitousContainerIdentifierKey, "NSPersistentStoreUbiquitousContainerIdentifierKey")
CDK(NSPersistentStoreUbiquitousPeerTokenOption, "NSPersistentStoreUbiquitousPeerTokenOption")
CDK(NSPersistentStoreUbiquitousTransitionTypeKey, "NSPersistentStoreUbiquitousTransitionTypeKey")
CDK(NSPersistentStoreRebuildFromUbiquitousContentOption, "NSPersistentStoreRebuildFromUbiquitousContentOption")
CDK(NSPersistentStoreRemoveUbiquitousMetadataOption, "NSPersistentStoreRemoveUbiquitousMetadataOption")
CDK(NSPersistentStoreDidImportUbiquitousContentChangesNotification, "com.apple.coredata.ubiquity.importer.didfinishimport")
/* as que faltavam no SDK (valores do macOS) */
CDK(NSAutomaticMigrationUseDocumentDestinationOption, "NSAutomaticMigrationUseDocumentDestinationOption")
CDK(NSCKRecordIDAttributeName, "ckRecordID")
CDK(NSCKRecordSystemFieldsAttributeName, "ckRecordSystemFields")
CDK(NSCloudKitMirroringDelegateDidResetSyncNotificationName, "NSCloudKitMirroringDelegateDidResetSyncNotificationName")
CDK(NSCloudKitMirroringDelegateIgnoredPropertyKey, "NSCloudKitMirroringDelegateIgnoredPropertyKey")
CDK(NSCloudKitMirroringDelegateResetSyncReasonKey, "NSCloudKitMirroringDelegateResetSyncReasonKey")
CDK(NSCloudKitMirroringDelegateWillResetSyncNotificationName, "NSCloudKitMirroringDelegateWillResetSyncNotificationName")
CDK(NSEntityRenamingShouldRebaseKey, "NSEntityRenamingShouldRebaseKey")
CDK(NSFetchRequestLimitSubstitutionKey, "FETCH_REQUEST_LIMIT_SUBSTITUTION")
CDK(NSFetchRequestOffsetSubstitutionKey, "FETCH_REQUEST_OFFSET_SUBSTITUTION")
CDK(NSManagedObjectContextDidSaveFromPersistentDocumentNotification, "NSManagedObjectContextDidSaveFromPersistentDocumentNotification")
CDK(NSManagedObjectContextWillSaveFromPersistentDocumentNotification, "NSManagedObjectContextWillSaveFromPersistentDocumentNotification")
CDK(NSManagedObjectContextHistoryTokenKey, "newHistoryToken")
CDK(NSManagedObjectContextKey, "managedObjectContext")
CDK(NSManagedObjectContextTransactionAuthorKey, "transactionAuthor")
CDK(NSMigrationAllowTypeTransformationKey, "NSMigrationAllowTypeTransformation")
CDK(NSPersistentCloudKitContainerActivityChangedNotificationName, "NSPersistentCloudKitContainerActivityChangedNotificationName")
CDK(NSPersistentCloudKitContainerEncryptedAttributeKey, "NSPersistentCloudKitContainerEncryptedAttributeKey")
CDK(NSPersistentCloudKitContainerExternalizedAttributeKey, "NSPersistentCloudKitContainerExternalizedAttributeKey")
CDK(NSPersistentHistoryAllowPartialHistoryMigration, "NSPersistentHistoryAllowPartialHistoryMigration")
CDK(NSPersistentHistoryTombstoneAttributes, "NSPersistentHistoryTombstoneAttributes")
CDK(NSPersistentHistoryTrackingEntitiesToExclude, "NSPersistentHistoryTrackingEntitiesToExclude")
CDK(NSPersistentHistoryTrackingEntitiesToInclude, "NSPersistentHistoryTrackingEntitiesToInclude")
CDK(NSPersistentHistoryTrackingExcludeUnmodifiedPropertiesForBatchUpdate, "NSPersistentHistoryTrackingExcludeUnmodifiedPropertiesForBatchUpdate")
CDK(NSPersistentHistoryUseContextObjectsForDeletes, "NSPersistentHistoryUseContextObjectsForDeletes")
CDK(NSPersistentStoreCoordinatorResourceBundlesForMigration, "NSPersistentStoreCoordinatorResourceBundlesForMigration")
CDK(NSPersistentStoreForceLightweightMigrationOption, "NSPersistentStoreForceLightweightMigrationOption")
CDK(NSPersistentStoreFullTextTokenizerProvider, "NSPersistentStoreFullTextTokenizerProvider")
CDK(NSPersistentStoreMirroringDelegateOptionKey, "NSPersistentStoreMirroringDelegateOptionKey")
CDK(NSPersistentStoreMirroringOptionsKey, "NSPersistentStoreMirroringOptionsKey")
CDK(NSPersistentStoreOrderKeyUpdateNotification, "NSPersistentStoreOrderKeyUpdateNotification")
CDK(NSPersistentStoreRemoteChangeNotificationOptionKey, "NSPersistentStoreRemoteChangeNotificationOptionKey")
CDK(NSPersistentStoreServiceConfigurationOptionKey, "NSPersistentStoreServiceConfigurationOptionKey")
CDK(NSPersistentStoreTrackIndexUseOptionKey, "NSPersistentStoreTrackIndexUseOptionKey")
CDK(NSPersistentStoreTypeKey, "NSPersistentStoreTypeKey")
CDK(NSPersistentStoreUnlinkDestroyOption, "NSPersistentStoreUnlinkDestroyOption")
CDK(NSRelationshipDescriptionOrderKeyIndexOption, "NSRelationshipDescriptionOrderKeyIndexOption")
CDK(NSRemotePersistentStoreDidChangeNotification, "NSRemotePersistentStoreDidChangeNotification")
CDK(NSSQLitePersistWALOption, "NSSQLitePersistWALOption")
CDK(NSSQLiteSEEKeychainItemOption, "_NSSQLiteSEEKeychainItemOption")
CDK(NSXPCStoreAnonymousListenerKey, "NSXPCStoreListener")
CDK(NSXPCStoreDaemonizeKey, "NSXPCStoreDaemonize")
CDK(NSXPCStoreEntitlementNamesKey, "NSXPCStoreEntitlementNames")
CDK(NSXPCStorePostUpdateNotificationsKey, "NSXPCStorePostUpdateNotifications")
CDK(NSXPCStoreServerEndpointFactoryKey, "NSXPCStoreServerEndpointFactory")
CDK(NSXPCStoreServiceNameKey, "NSXPCStoreServiceName")
CDK(NSXPCStoreSkipModelCheckKey, "skipModelCheck")
CDK(NSXPCStoreSkipRetryWaitKey, "NSXPCStoreSkipRetryWaitKey")
CDK(_NSManagedObjectContextObjectsDidChangePrivateNotification, "_NSObjectsChangedInManagingContextPrivateNotification")
CDK(_NSPersistentStoreCoordinatorStoresDidChangePrivateNotification, "_NSPersistentStoreCoordinatorStoresDidChangePrivateNotification")
CDK(_NSTriggerModifiedObjectIDsKey, "_NSTriggerModifiedObjectIDsKey")
CDK(_NSTriggerModifiedObjectsKey, "_NSTriggerModifiedObjectsKey")
const double NSCoreDataVersionNumber = 1634.0;
const unsigned long _NSBackgroundThreadConfinementConcurrencyType = 0;   /* privado; o mesmo que NSConfinementConcurrencyType */

/* ---------------------------------------------------------------- NSMergePolicy
 * Como no macOS, as cinco políticas globais ficam nil até o Core Data inicializar (aqui: o primeiro contexto). */

typedef enum { CDMergeError = 0, CDMergeStoreTrump = 1, CDMergeObjectTrump = 2, CDMergeOverwrite = 3, CDMergeRollback = 4 } CDMergeType;

@interface NSMergePolicy : NSObject
@property (readonly) NSUInteger mergeType;
- (instancetype)initWithMergeType:(NSUInteger)t;
@end

id NSErrorMergePolicy, NSMergeByPropertyStoreTrumpMergePolicy, NSMergeByPropertyObjectTrumpMergePolicy,
   NSOverwriteMergePolicy, NSRollbackMergePolicy;

void cd_merge_policies_init(void) {
    if (NSErrorMergePolicy) return;
    NSErrorMergePolicy = [[NSMergePolicy alloc] initWithMergeType:CDMergeError];
    NSMergeByPropertyStoreTrumpMergePolicy = [[NSMergePolicy alloc] initWithMergeType:CDMergeStoreTrump];
    NSMergeByPropertyObjectTrumpMergePolicy = [[NSMergePolicy alloc] initWithMergeType:CDMergeObjectTrump];
    NSOverwriteMergePolicy = [[NSMergePolicy alloc] initWithMergeType:CDMergeOverwrite];
    NSRollbackMergePolicy = [[NSMergePolicy alloc] initWithMergeType:CDMergeRollback];
}

@implementation NSMergePolicy {
    NSUInteger _type;
}
+ (NSMergePolicy *)errorPolicy { cd_merge_policies_init(); return NSErrorMergePolicy; }
+ (NSMergePolicy *)rollbackPolicy { cd_merge_policies_init(); return NSRollbackMergePolicy; }
+ (NSMergePolicy *)overwritePolicy { cd_merge_policies_init(); return NSOverwriteMergePolicy; }
+ (NSMergePolicy *)mergeByPropertyObjectTrumpPolicy { cd_merge_policies_init(); return NSMergeByPropertyObjectTrumpMergePolicy; }
+ (NSMergePolicy *)mergeByPropertyStoreTrumpPolicy { cd_merge_policies_init(); return NSMergeByPropertyStoreTrumpMergePolicy; }
- (instancetype)init { return [self initWithMergeType:CDMergeError]; }
- (instancetype)initWithMergeType:(NSUInteger)t {
    if ((self = [super init])) _type = t;
    return self;
}
- (NSUInteger)mergeType { return _type; }
/* um contexto só por loja e gravação imediata: não há conflito otimista para resolver */
- (BOOL)resolveConflicts:(NSArray *)list error:(id *)error { if (error) *error = nil; return YES; }
- (BOOL)resolveOptimisticLockingVersionConflicts:(NSArray *)list error:(id *)error { if (error) *error = nil; return YES; }
- (BOOL)resolveConstraintConflicts:(NSArray *)list error:(id *)error { if (error) *error = nil; return YES; }
@end

/* ---------------------------------------------------------------- NSPersistentStore */

@implementation NSPersistentStore {
    NSString *_type, *_conf;
    NSDictionary *_opts;
    cd_store *_st;
}
@synthesize identifier = _identifier, URL = _url, metadata = _metadata, persistentStoreCoordinator = _coord, readOnly = _ro;
+ (NSDictionary *)metadataForPersistentStoreWithURL:(NSURL *)url error:(id *)error {
    const char *p = cd_path(url);
    cd_store *st;
    NSMutableDictionary *m;
    if (error) *error = nil;
    if (!p || !(st = moscd_open_file(p))) { cd_fail(error, CDErrPersistentStoreOpen, @"loja não encontrada"); return nil; }
    m = [NSMutableDictionary dictionary];
    [m setObject:NSSQLiteStoreType forKey:NSStoreTypeKey];
    {
        unsigned n = 0;
        unsigned long *ids = moscd_fetch(st, "_MOSMetadata", 0, 0, 1, 0, &n);
        if (n) {
            const char *u = moscd_get_str(st, ids[0], "uuid");
            if (u) [m setObject:[NSString stringWithUTF8String:u] forKey:NSStoreUUIDKey];
        }
        free(ids);
    }
    moscd_close(st);
    return m;
}
+ (BOOL)setMetadata:(NSDictionary *)m forPersistentStoreWithURL:(NSURL *)url error:(id *)error { if (error) *error = nil; return YES; }
+ (Class)migrationManagerClass { return NSClassFromString(@"NSMigrationManager"); }
- (instancetype)initWithPersistentStoreCoordinator:(NSPersistentStoreCoordinator *)c configurationName:(NSString *)n
                                               URL:(NSURL *)u options:(NSDictionary *)o {
    if ((self = [super init])) {
        _coord = c;
        _conf = [(n ? n : @"PF_DEFAULT_CONFIGURATION_NAME") copy];
        _url = [u copy];
        _opts = [o copy];
        _type = [NSSQLiteStoreType copy];
    }
    return self;
}
- (void)dealloc {
    [_type release]; [_conf release]; [_opts release]; [_identifier release]; [_url release]; [_metadata release];
    [super dealloc];
}
- (NSString *)type { return _type; }
- (NSString *)configurationName { return _conf; }
- (NSDictionary *)options { return _opts; }
- (cd_store *)_mos_store { return _st; }
- (void)_mos_setStore:(cd_store *)st type:(NSString *)type {
    _st = st;
    if (type) { [_type release]; _type = [type copy]; }
    if (!st) _coord = nil;
}
/* o UUID da loja fica numa linha da entidade interna _MOSMetadata (o fetch das entidades do app não a enxerga) */
- (BOOL)loadMetadata:(id *)error {
    NSString *uuid = nil;
    NSMutableDictionary *m;
    if (error) *error = nil;
    if (_st) {
        unsigned n = 0;
        unsigned long *ids = moscd_fetch(_st, "_MOSMetadata", 0, 0, 1, 0, &n);
        if (n) {
            const char *u = moscd_get_str(_st, ids[0], "uuid");
            if (u) uuid = [NSString stringWithUTF8String:u];
        }
        free(ids);
        if (!uuid) {
            unsigned long oid;
            uuid = [[NSUUID UUID] UUIDString];
            oid = moscd_insert(_st, "_MOSMetadata");
            if (oid) moscd_set_str(_st, oid, "uuid", uuid.UTF8String);
            moscd_save(_st);
        }
    }
    if (!uuid) uuid = [[NSUUID UUID] UUIDString];
    self.identifier = uuid;
    m = [NSMutableDictionary dictionary];
    [m setObject:_type forKey:NSStoreTypeKey];
    [m setObject:uuid forKey:NSStoreUUIDKey];
    self.metadata = m;
    return YES;
}
- (void)didAddToPersistentStoreCoordinator:(NSPersistentStoreCoordinator *)c {}
- (void)willRemoveFromPersistentStoreCoordinator:(NSPersistentStoreCoordinator *)c {}
- (id)coreSpotlightExporter { return nil; }
- (NSString *)description {
    return [NSString stringWithFormat:@"<%@: %p> (URL: %@)", NSStringFromClass([self class]), self, [_url absoluteString]];
}
@end

/* ---------------------------------------------------------------- NSPersistentStoreDescription */


@implementation NSPersistentStoreDescription {
    NSMutableDictionary *_opts, *_pragmas;
}
@synthesize type = _type, configuration = _conf, URL = _url, timeout = _timeout, shouldAddStoreAsynchronously = _async,
    cloudKitContainerOptions = _ck;
+ (instancetype)persistentStoreDescriptionWithURL:(NSURL *)url { return [[[self alloc] initWithURL:url] autorelease]; }
- (instancetype)init { return [self initWithURL:nil]; }
- (instancetype)initWithURL:(NSURL *)url {
    if ((self = [super init])) {
        _type = [NSSQLiteStoreType copy];
        _url = [url copy];
        _opts = [[NSMutableDictionary alloc] init];
        _pragmas = [[NSMutableDictionary alloc] init];
        _timeout = 240;
        self.shouldMigrateStoreAutomatically = YES;
        self.shouldInferMappingModelAutomatically = YES;
    }
    return self;
}
- (void)dealloc { [_type release]; [_conf release]; [_url release]; [_opts release]; [_pragmas release]; [_ck release]; [super dealloc]; }
- (NSDictionary *)options { return [[_opts copy] autorelease]; }
- (void)setOption:(id)o forKey:(NSString *)k {
    if (!k) return;
    if (o) [_opts setObject:o forKey:k]; else [_opts removeObjectForKey:k];
}
- (NSDictionary *)sqlitePragmas { return [[_pragmas copy] autorelease]; }
- (void)setValue:(id)v forPragmaNamed:(NSString *)n {
    if (!n) return;
    if (v) [_pragmas setObject:v forKey:n]; else [_pragmas removeObjectForKey:n];
    [_opts setObject:[[_pragmas copy] autorelease] forKey:NSSQLitePragmasOption];
}
static BOOL cd_opt(NSDictionary *d, NSString *k) { return [[d objectForKey:k] boolValue]; }
- (BOOL)isReadOnly { return cd_opt(_opts, NSReadOnlyPersistentStoreOption); }
- (void)setReadOnly:(BOOL)r { [self setOption:r ? [NSNumber numberWithBool:YES] : nil forKey:NSReadOnlyPersistentStoreOption]; }
- (BOOL)shouldMigrateStoreAutomatically { return cd_opt(_opts, NSMigratePersistentStoresAutomaticallyOption); }
- (void)setShouldMigrateStoreAutomatically:(BOOL)b {
    [self setOption:[NSNumber numberWithBool:b] forKey:NSMigratePersistentStoresAutomaticallyOption];
}
- (BOOL)shouldInferMappingModelAutomatically { return cd_opt(_opts, NSInferMappingModelAutomaticallyOption); }
- (void)setShouldInferMappingModelAutomatically:(BOOL)b {
    [self setOption:[NSNumber numberWithBool:b] forKey:NSInferMappingModelAutomaticallyOption];
}
- (id)copyWithZone:(NSZone *)zone {
    NSPersistentStoreDescription *c = [[[self class] alloc] initWithURL:_url];
    c.type = _type; c.configuration = _conf; c.timeout = _timeout; c.shouldAddStoreAsynchronously = _async;
    c.cloudKitContainerOptions = _ck;
    for (NSString *k in [_opts allKeys]) [c setOption:[_opts objectForKey:k] forKey:k];
    for (NSString *k in [_pragmas allKeys]) [c setValue:[_pragmas objectForKey:k] forPragmaNamed:k];
    return c;
}
- (NSString *)description {
    return [NSString stringWithFormat:@"<NSPersistentStoreDescription: %p> (type: %@, url: %@)", self, _type, [_url absoluteString]];
}
@end

/* ---------------------------------------------------------------- NSPersistentContainer */

@interface NSPersistentContainer : NSObject
@property (readonly, copy) NSString *name;
@property (readonly, strong) NSManagedObjectContext *viewContext;
@property (readonly, strong) NSManagedObjectModel *managedObjectModel;
@property (readonly, strong) NSPersistentStoreCoordinator *persistentStoreCoordinator;
@property (copy) NSArray *persistentStoreDescriptions;
+ (instancetype)persistentContainerWithName:(NSString *)name;
+ (instancetype)persistentContainerWithName:(NSString *)name managedObjectModel:(NSManagedObjectModel *)model;
+ (NSURL *)defaultDirectoryURL;
- (instancetype)initWithName:(NSString *)name;
- (instancetype)initWithName:(NSString *)name managedObjectModel:(NSManagedObjectModel *)model;
- (void)loadPersistentStoresWithCompletionHandler:(void (^)(NSPersistentStoreDescription *, NSError *))block;
- (NSManagedObjectContext *)newBackgroundContext;
- (void)performBackgroundTask:(void (^)(NSManagedObjectContext *))block;
@end

@implementation NSPersistentContainer
@synthesize name = _name, viewContext = _viewContext, managedObjectModel = _model, persistentStoreCoordinator = _coord,
    persistentStoreDescriptions = _descs;
+ (instancetype)persistentContainerWithName:(NSString *)name { return [[[self alloc] initWithName:name] autorelease]; }
+ (instancetype)persistentContainerWithName:(NSString *)name managedObjectModel:(NSManagedObjectModel *)model {
    return [[[self alloc] initWithName:name managedObjectModel:model] autorelease];
}
+ (NSURL *)defaultDirectoryURL {
    NSArray *urls = [[NSFileManager defaultManager] URLsForDirectory:14 /* NSApplicationSupportDirectory */ inDomains:1];
    NSString *proc = [[NSProcessInfo processInfo] processName];
    NSURL *base = urls.count ? [urls objectAtIndex:0] : [NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support"]];
    return proc.length ? [base URLByAppendingPathComponent:proc] : base;
}
- (instancetype)init { return [self initWithName:@"Model"]; }
- (instancetype)initWithName:(NSString *)name {
    /* o macOS procura <nome>.momd no bundle; o mOS não lê modelos compilados e começa com um modelo vazio */
    NSManagedObjectModel *m = [[[NSManagedObjectModel alloc] init] autorelease];
    return [self initWithName:name managedObjectModel:m];
}
- (instancetype)initWithName:(NSString *)name managedObjectModel:(NSManagedObjectModel *)model {
    if ((self = [super init])) {
        NSURL *url = [[[self class] defaultDirectoryURL] URLByAppendingPathComponent:[name stringByAppendingString:@".sqlite"]];
        _name = [name copy];
        _model = [model retain];
        _coord = [[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:model];
        _viewContext = [[NSManagedObjectContext alloc] initWithConcurrencyType:2 /* NSMainQueueConcurrencyType */];
        _viewContext.persistentStoreCoordinator = _coord;
        _descs = [[NSArray arrayWithObject:[NSPersistentStoreDescription persistentStoreDescriptionWithURL:url]] retain];
    }
    return self;
}
- (void)dealloc { [_name release]; [_viewContext release]; [_model release]; [_coord release]; [_descs release]; [super dealloc]; }
- (void)loadPersistentStoresWithCompletionHandler:(void (^)(NSPersistentStoreDescription *, NSError *))block {
    for (NSPersistentStoreDescription *d in _descs) {
        NSURL *u = d.URL;
        if (![d.type isEqual:NSInMemoryStoreType] && cd_path(u)) {
            NSString *dir = [[NSString stringWithUTF8String:cd_path(u)] stringByDeletingLastPathComponent];
            [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:0];
        }
        [_coord addPersistentStoreWithDescription:d completionHandler:^(id desc, id err) { if (block) block(desc, err); }];
    }
}
- (NSManagedObjectContext *)newBackgroundContext {
    NSManagedObjectContext *c = [[NSManagedObjectContext alloc] initWithConcurrencyType:1 /* NSPrivateQueueConcurrencyType */];
    c.persistentStoreCoordinator = _coord;
    return c;
}
- (void)performBackgroundTask:(void (^)(NSManagedObjectContext *))block {
    NSManagedObjectContext *c = [self newBackgroundContext];
    [c performBlock:^{ if (block) block(c); }];
    [c release];
}
@end

/* ---------------------------------------------------------------- NSPersistentCloudKitContainer (sem sincronização) */

@interface NSPersistentCloudKitContainerOptions : NSObject
@property (readonly, copy) NSString *containerIdentifier;
@property NSInteger databaseScope;
- (instancetype)initWithContainerIdentifier:(NSString *)i;
@end
@implementation NSPersistentCloudKitContainerOptions
@synthesize containerIdentifier = _cid, databaseScope = _scope;
- (instancetype)initWithContainerIdentifier:(NSString *)i {
    if ((self = [super init])) { _cid = [i copy]; _scope = 2; /* CKDatabaseScopePrivate */ }
    return self;
}
- (void)dealloc { [_cid release]; [super dealloc]; }
@end

@interface NSPersistentCloudKitContainer : NSPersistentContainer
@end
@implementation NSPersistentCloudKitContainer
- (BOOL)initializeCloudKitSchemaWithOptions:(NSUInteger)o error:(id *)error {
    cd_fail(error, CDErrPersistentStoreOperation, @"o mOS não sincroniza com o CloudKit");
    return NO;
}
- (id)recordForManagedObjectID:(id)oid { return nil; }
- (NSDictionary *)recordsForManagedObjectIDs:(NSArray *)ids { return [NSDictionary dictionary]; }
- (id)recordIDForManagedObjectID:(id)oid { return nil; }
- (NSDictionary *)recordIDsForManagedObjectIDs:(NSArray *)ids { return [NSDictionary dictionary]; }
- (BOOL)canUpdateRecordForManagedObjectWithID:(id)oid { return YES; }
- (BOOL)canDeleteRecordForManagedObjectWithID:(id)oid { return YES; }
- (BOOL)canModifyManagedObjectsInStore:(id)store { return YES; }
@end
