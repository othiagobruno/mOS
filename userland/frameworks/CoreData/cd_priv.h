/* mOS — CoreData.framework: interfaces internas compartilhadas por CoreData.m, CoreData_container.m e CoreData_extra.m.
 *
 * Dois SDKs compilam estes arquivos:
 *   - o do mOS (userland/sdk/include, tools/build-frameworks-objc.sh): o Foundation.h de lá é mínimo, então o bloco
 *     abaixo declara o resto do Foundation que o Core Data usa (NSSet, NSURL, NSUUID, NSSortDescriptor...). As classes
 *     existem no libSystem; aqui só entram as declarações.
 *   - o do macOS, no teste de host (tools/coredata_dylib_hosttest.sh): o Foundation real, para comparar com o Core Data
 *     da Apple. O CoreData.h da Apple nunca entra aqui.
 * Memória: retain/release manual (-fno-objc-arc), como o resto do framework. */
#pragma once
#if __has_include(<Foundation/NSObjCRuntime.h>)
#define CD_SDK_REAL 1
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#else
#import <Foundation/Foundation.h>
typedef void (*IMP)(void);
typedef struct _NSZone NSZone;
typedef struct { unsigned long state; id *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;
typedef struct objc_property *objc_property_t;
@protocol Protocol;
@class NSSet, NSURL, NSUUID, NSIndexPath, NSPredicate, NSSortDescriptor, NSNull, NSOperationQueue;
@interface NSObject (CDMOSDecl)
+ (BOOL)resolveInstanceMethod:(SEL)s;
- (id)valueForKeyPath:(NSString *)k;
- (void)performSelector:(SEL)s withObject:(id)o afterDelay:(NSTimeInterval)d;
- (id)performSelector:(SEL)s withObject:(id)a withObject:(id)b;
- (void)willChangeValueForKey:(NSString *)k;
- (void)didChangeValueForKey:(NSString *)k;
@end
@interface NSString (CDMOSDecl)
@property (readonly) long long longLongValue;
@end
@interface NSSet : NSObject <NSCopying, NSFastEnumeration>
+ (instancetype)set;
+ (instancetype)setWithArray:(NSArray *)a;
+ (instancetype)setWithObject:(id)o;
@property (readonly) NSUInteger count;
@property (readonly, copy) NSArray *allObjects;
- (BOOL)containsObject:(id)o;
- (id)anyObject;
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)st objects:(id *)buf count:(NSUInteger)n;
@end
@interface NSMutableSet : NSSet
+ (instancetype)setWithCapacity:(NSUInteger)n;
- (void)addObject:(id)o;
- (void)removeObject:(id)o;
- (void)removeAllObjects;
@end
@interface NSNull : NSObject
+ (NSNull *)null;
@end
@interface NSURL : NSObject <NSCopying>
+ (instancetype)fileURLWithPath:(NSString *)p;
+ (instancetype)fileURLWithPath:(NSString *)p isDirectory:(BOOL)d;
+ (instancetype)URLWithString:(NSString *)s;
@property (readonly, copy) NSString *path;
@property (readonly, copy) NSString *absoluteString;
@property (readonly, copy) NSString *lastPathComponent;
@property (readonly, copy) NSString *host;
@property (readonly, copy) NSString *scheme;
@property (readonly, getter=isFileURL) BOOL fileURL;
- (NSURL *)URLByAppendingPathComponent:(NSString *)c;
- (NSURL *)URLByDeletingLastPathComponent;
- (NSURL *)URLByDeletingPathExtension;
@end
@interface NSUUID : NSObject <NSCopying>
+ (instancetype)UUID;
- (instancetype)initWithUUIDString:(NSString *)s;
@property (readonly, copy) NSString *UUIDString;
@end
@interface NSIndexPath : NSObject <NSCopying>
+ (instancetype)indexPathWithIndexes:(const NSUInteger *)i length:(NSUInteger)n;
- (NSUInteger)indexAtPosition:(NSUInteger)p;
@property (readonly) NSUInteger length;
@end
@interface NSPredicate : NSObject <NSCopying>
- (BOOL)evaluateWithObject:(id)o;
@property (readonly, copy) NSString *predicateFormat;
@end
@interface NSSortDescriptor : NSObject <NSCopying>
@property (readonly, copy) NSString *key;
@property (readonly) BOOL ascending;
@end
@interface NSArray (CDMOSDecl)
- (NSArray *)sortedArrayUsingDescriptors:(NSArray *)d;
- (NSArray *)subarrayWithRange:(NSRange)r;
- (NSUInteger)indexOfObjectIdenticalTo:(id)o;
- (void)makeObjectsPerformSelector:(SEL)s;
- (BOOL)isEqualToArray:(NSArray *)a;
@end
@interface NSMutableArray (CDMOSDecl)
- (void)removeObjectIdenticalTo:(id)o;
@end
@interface NSDictionary (CDMOSDecl)
+ (instancetype)dictionaryWithDictionary:(NSDictionary *)d;
@end
@interface NSNumber (CDMOSDecl)
+ (NSNumber *)numberWithUnsignedLong:(unsigned long)v;
+ (NSNumber *)numberWithUnsignedLongLong:(unsigned long long)v;
+ (NSNumber *)numberWithLong:(long)v;
+ (NSNumber *)numberWithShort:(short)v;
+ (NSNumber *)numberWithChar:(char)v;
@property (readonly) const char *objCType;
@property (readonly) unsigned long long unsignedLongLongValue;
@property (readonly) unsigned long unsignedLongValue;
@end
@interface NSDate (CDMOSDecl)
+ (instancetype)dateWithTimeIntervalSinceReferenceDate:(NSTimeInterval)t;
@property (readonly) NSTimeInterval timeIntervalSinceReferenceDate;
@end
@interface NSError (CDMOSDecl)
+ (instancetype)errorWithDomain:(NSString *)d code:(NSInteger)c userInfo:(NSDictionary *)u;
@property (readonly) NSInteger code;
@property (readonly, copy) NSString *domain;
@property (readonly, copy) NSDictionary *userInfo;
@end
@interface NSFileManager (CDMOSDecl)
- (BOOL)removeItemAtPath:(NSString *)p error:(NSError **)e;
- (BOOL)copyItemAtPath:(NSString *)a toPath:(NSString *)b error:(NSError **)e;
- (BOOL)createDirectoryAtPath:(NSString *)p withIntermediateDirectories:(BOOL)i attributes:(NSDictionary *)a error:(NSError **)e;
- (NSArray *)URLsForDirectory:(NSUInteger)d inDomains:(NSUInteger)m;
@end
@interface NSNotificationCenter (CDMOSDecl)
- (void)removeObserver:(id)o name:(NSString *)n object:(id)obj;
@end
@interface NSException : NSObject
+ (void)raise:(NSString *)name format:(NSString *)fmt, ...;
@end
FOUNDATION_EXPORT NSString *const NSInvalidArgumentException;
FOUNDATION_EXPORT NSString *const NSCocoaErrorDomain;
FOUNDATION_EXPORT NSString *const NSLocalizedDescriptionKey;
objc_property_t class_getProperty(Class c, const char *name);
const char *property_getAttributes(objc_property_t p);
BOOL class_addMethod(Class c, SEL s, IMP imp, const char *types);
const char *sel_getName(SEL s);
SEL sel_registerName(const char *s);
Class object_getClass(id o);
Class class_getSuperclass(Class c);
id objc_msgSend(id, SEL, ...);
#endif
#include "cd_api.h"


/* códigos do NSCocoaErrorDomain que o Core Data usa (CoreDataErrors.h) */
enum {
    CDErrValidationMissingMandatoryProperty = 1570,
    CDErrPersistentStoreInvalidType = 134000,
    CDErrPersistentStoreTypeMismatch = 134010,
    CDErrPersistentStoreSave = 134030,
    CDErrPersistentStoreOperation = 134070,
    CDErrPersistentStoreOpen = 134080,
    CDErrPersistentStoreUnsupportedRequestType = 134091,
};
id cd_error(NSInteger code, NSString *msg);
void cd_fail(id *error, NSInteger code, NSString *msg);
const char *cd_path(id url);

extern NSString *const NSSQLiteStoreType;
extern NSString *const NSInMemoryStoreType;
extern NSString *const NSBinaryStoreType;
extern NSString *const NSXMLStoreType;
extern NSString *const NSManagedObjectContextDidSaveNotification;
extern NSString *const NSManagedObjectContextWillSaveNotification;
extern NSString *const NSManagedObjectContextObjectsDidChangeNotification;
extern NSString *const NSManagedObjectContextDidSaveObjectIDsNotification;
extern NSString *const NSInsertedObjectsKey;
extern NSString *const NSUpdatedObjectsKey;
extern NSString *const NSDeletedObjectsKey;
extern NSString *const NSInsertedObjectIDsKey;
extern NSString *const NSUpdatedObjectIDsKey;
extern NSString *const NSDeletedObjectIDsKey;
extern NSString *const NSStoreTypeKey;
extern NSString *const NSStoreUUIDKey;
extern id NSErrorMergePolicy;

@protocol NSFetchRequestResult <NSObject>
@end

@class NSManagedObjectContext, NSPersistentStoreCoordinator, NSManagedObjectModel, NSPersistentStore, NSManagedObject;

@interface NSPropertyDescription : NSObject <NSCopying>
@property (copy) NSString *name;
@property (getter=isOptional) BOOL optional;
@property (getter=isTransient) BOOL transient;
@property (getter=isIndexed) BOOL indexed;
@property (assign) id entity;
@property (retain) NSDictionary *userInfo;
@property (copy) NSString *renamingIdentifier;
@property (copy) NSArray *validationPredicates;
@property (readonly) NSArray *validationWarnings;
@property (getter=isIndexedBySpotlight) BOOL indexedBySpotlight;
- (void)setValidationPredicates:(NSArray *)p withValidationWarnings:(NSArray *)w;
@end

/* NSAttributeType (CoreData/NSAttributeDescription.h) */
enum {
    CDAttrUndefined = 0, CDAttrInteger16 = 100, CDAttrInteger32 = 200, CDAttrInteger64 = 300, CDAttrDecimal = 400,
    CDAttrDouble = 500, CDAttrFloat = 600, CDAttrString = 700, CDAttrBoolean = 800, CDAttrDate = 900,
    CDAttrBinaryData = 1000, CDAttrUUID = 1100, CDAttrURI = 1200, CDAttrTransformable = 1800, CDAttrObjectID = 2000,
    CDAttrComposite = 2100,
};

@interface NSAttributeDescription : NSPropertyDescription
@property unsigned long attributeType;
@property (copy) NSString *attributeValueClassName;
@property (retain) id defaultValue;
@property BOOL allowsExternalBinaryDataStorage;
@property BOOL preservesValueInHistoryOnDeletion;
@property BOOL allowsCloudEncryption;
@property (copy) NSString *valueTransformerName;
@end

@interface NSRelationshipDescription : NSPropertyDescription
@property (assign) id destinationEntity;
@property (assign) id inverseRelationship;
@property unsigned long maxCount, minCount, deleteRule;
@property (getter=isOrdered) BOOL ordered;
@property (readonly, getter=isToMany) BOOL toMany;
@end

@interface NSEntityDescription : NSObject <NSCopying, NSFastEnumeration>
@property (copy) NSString *name;
@property (copy) NSString *managedObjectClassName;
@property (getter=isAbstract) BOOL abstract;
@property (copy) NSArray *properties;
@property (copy) NSArray *subentities;
@property (readonly, assign) NSEntityDescription *superentity;
@property (assign) NSManagedObjectModel *managedObjectModel;
@property (retain) NSDictionary *userInfo;
@property (copy) NSArray *uniquenessConstraints;
@property (copy) NSArray *indexes;
@property (copy) NSString *renamingIdentifier;
@property (copy) NSString *versionHashModifier;
@property (retain) id coreSpotlightDisplayNameExpression;
+ (instancetype)entityForName:(NSString *)name inManagedObjectContext:(NSManagedObjectContext *)ctx;
+ (id)insertNewObjectForEntityForName:(NSString *)name inManagedObjectContext:(NSManagedObjectContext *)ctx;
- (NSDictionary *)propertiesByName;
- (NSDictionary *)attributesByName;
- (NSDictionary *)relationshipsByName;
- (NSArray *)relationshipsWithDestinationEntity:(NSEntityDescription *)e;
- (NSDictionary *)subentitiesByName;
- (BOOL)isKindOfEntity:(NSEntityDescription *)e;
- (Class)_mos_class;
@end

@interface NSManagedObjectModel : NSObject <NSCopying, NSFastEnumeration>
@property (copy) NSArray *entities;
@property (readonly, copy) NSArray *configurations;
@property (copy) NSSet *versionIdentifiers;
@property (copy) NSDictionary *localizationDictionary;
- (instancetype)initWithContentsOfURL:(id)url;
+ (instancetype)mergedModelFromBundles:(NSArray *)bundles;
+ (instancetype)modelByMergingModels:(NSArray *)models;
- (NSDictionary *)entitiesByName;
- (NSArray *)entitiesForConfiguration:(NSString *)c;
- (void)setEntities:(NSArray *)e forConfiguration:(NSString *)c;
- (NSDictionary *)entityVersionHashesByName;
- (BOOL)isConfiguration:(NSString *)c compatibleWithStoreMetadata:(NSDictionary *)m;
@end

@interface NSPersistentStore : NSObject
@property (readonly, copy) NSString *type;
@property (copy) NSString *identifier;
@property (copy) NSURL *URL;
@property (readonly, copy) NSString *configurationName;
@property (readonly, copy) NSDictionary *options;
@property (retain) NSDictionary *metadata;
@property (readonly, assign) NSPersistentStoreCoordinator *persistentStoreCoordinator;
@property (getter=isReadOnly) BOOL readOnly;
+ (NSDictionary *)metadataForPersistentStoreWithURL:(NSURL *)url error:(id *)error;
- (instancetype)initWithPersistentStoreCoordinator:(NSPersistentStoreCoordinator *)c configurationName:(NSString *)n
                                               URL:(NSURL *)u options:(NSDictionary *)o;
- (BOOL)loadMetadata:(id *)error;
- (cd_store *)_mos_store;
- (void)_mos_setStore:(cd_store *)st type:(NSString *)type;
@end

@interface NSPersistentStoreDescription : NSObject <NSCopying>
@property (copy) NSString *type;
@property (copy) NSString *configuration;
@property (copy) NSURL *URL;
@property (readonly) NSDictionary *options;
@property (getter=isReadOnly) BOOL readOnly;
@property NSTimeInterval timeout;
@property (readonly) NSDictionary *sqlitePragmas;
@property BOOL shouldAddStoreAsynchronously;
@property BOOL shouldMigrateStoreAutomatically;
@property BOOL shouldInferMappingModelAutomatically;
@property (retain) id cloudKitContainerOptions;
+ (instancetype)persistentStoreDescriptionWithURL:(NSURL *)url;
- (instancetype)initWithURL:(NSURL *)url;
- (void)setOption:(id)o forKey:(NSString *)k;
- (void)setValue:(id)v forPragmaNamed:(NSString *)n;
@end

@interface NSPersistentStoreCoordinator : NSObject
@property (readonly, strong) NSManagedObjectModel *managedObjectModel;
@property (readonly, copy) NSArray *persistentStores;
@property (copy) NSString *name;
- (instancetype)initWithManagedObjectModel:(NSManagedObjectModel *)model;
- (id)addPersistentStoreWithType:(NSString *)type configuration:(NSString *)conf URL:(id)url options:(NSDictionary *)opts error:(id *)error;
- (void)addPersistentStoreWithDescription:(NSPersistentStoreDescription *)desc completionHandler:(void (^)(id desc, id error))block;
- (BOOL)removePersistentStore:(NSPersistentStore *)store error:(id *)error;
- (NSPersistentStore *)persistentStoreForURL:(NSURL *)url;
- (NSURL *)URLForPersistentStore:(NSPersistentStore *)store;
- (id)managedObjectIDForURIRepresentation:(NSURL *)url;
- (cd_store *)mos_store;
- (NSPersistentStore *)_mos_storeObject;
@end

@interface NSFetchRequest : NSObject <NSCopying>
@property (copy) NSString *entityName;
@property (retain) NSEntityDescription *entity;
@property (retain) id predicate;
@property (copy) NSArray *sortDescriptors;
@property NSUInteger fetchLimit;
@property NSUInteger fetchOffset;
@property NSUInteger fetchBatchSize;
@property NSUInteger resultType;
@property BOOL returnsObjectsAsFaults;
@property BOOL includesSubentities;
@property BOOL includesPendingChanges;
@property BOOL includesPropertyValues;
@property BOOL returnsDistinctResults;
@property BOOL shouldRefreshRefetchedObjects;
@property (copy) NSArray *propertiesToFetch;
@property (copy) NSArray *propertiesToGroupBy;
@property (copy) NSArray *relationshipKeyPathsForPrefetching;
@property (retain) id havingPredicate;
@property (copy) NSArray *affectedStores;
+ (instancetype)fetchRequestWithEntityName:(NSString *)name;
- (instancetype)initWithEntityName:(NSString *)name;
- (NSArray *)execute:(id *)error;
@end

@interface NSManagedObjectID : NSObject <NSCopying, NSFetchRequestResult>
- (instancetype)_mos_initWithObject:(id)obj entity:(id)entity;
- (instancetype)_mos_initWithEntity:(id)entity oid:(unsigned long)oid store:(id)store;
- (id)_mos_object;
- (unsigned long)_mos_oid;
- (void)_mos_setOID:(unsigned long)oid store:(id)store;
- (void)_mos_setObject:(id)o;
- (void)_mos_dropObject;
- (NSEntityDescription *)entity;
- (id)persistentStore;
- (BOOL)isTemporaryID;
- (NSURL *)URIRepresentation;
@end

@interface NSManagedObject : NSObject <NSFetchRequestResult>
@property (readonly, strong) NSEntityDescription *entity;
@property (readonly, assign) NSManagedObjectContext *managedObjectContext;
- (instancetype)initWithEntity:(NSEntityDescription *)entity insertIntoManagedObjectContext:(NSManagedObjectContext *)ctx;
- (instancetype)initWithContext:(NSManagedObjectContext *)ctx;
+ (NSFetchRequest *)fetchRequest;
+ (NSEntityDescription *)entity;
- (NSManagedObjectID *)objectID;
- (BOOL)isInserted;
- (BOOL)isUpdated;
- (BOOL)isDeleted;
- (BOOL)isFault;
- (BOOL)hasChanges;
- (BOOL)hasPersistentChangedValues;
- (NSDictionary *)changedValues;
- (NSDictionary *)changedValuesForCurrentEvent;
- (NSDictionary *)committedValuesForKeys:(NSArray *)keys;
- (id)primitiveValueForKey:(NSString *)key;
- (void)setPrimitiveValue:(id)value forKey:(NSString *)key;
- (void)awakeFromInsert;
- (void)awakeFromFetch;
- (void)willSave;
- (void)didSave;
- (void)prepareForDeletion;
- (void)willTurnIntoFault;
- (void)didTurnIntoFault;
- (BOOL)validateForInsert:(id *)error;
- (BOOL)validateForUpdate:(id *)error;
- (BOOL)validateForDelete:(id *)error;
/* uso interno (contexto e loja) */
- (cd_store *)_mos_store;
- (unsigned long)_mos_oid;
- (void)_mos_bindStore:(cd_store *)st oid:(unsigned long)oid;
- (void)_mos_setContext:(NSManagedObjectContext *)c;
- (void)_mos_setDeleted:(BOOL)d;
- (void)_mos_setInserted:(BOOL)i;
- (BOOL)_mos_pendingInsert;
- (NSArray *)_mos_dirtyKeys;
- (void)_mos_clearDirty;
- (void)_mos_forget;
- (void)_mos_applyDefaults;
- (void)_mos_forgetClean;
@end

@interface NSManagedObjectContext : NSObject
@property (strong) NSPersistentStoreCoordinator *persistentStoreCoordinator;
@property (strong) NSManagedObjectContext *parentContext;
@property BOOL automaticallyMergesChangesFromParent;
@property (strong) id mergePolicy;
@property (strong) id undoManager;
@property (copy) NSString *name;
@property (copy) NSString *transactionAuthor;
@property double stalenessInterval;
@property BOOL retainsRegisteredObjects;
@property BOOL shouldDeleteInaccessibleFaults;
@property BOOL propagatesDeletesAtEndOfEvent;
@property (readonly) NSUInteger concurrencyType;
@property (readonly, retain) NSMutableDictionary *userInfo;
@property (retain) id queryGenerationToken;
- (instancetype)initWithConcurrencyType:(NSUInteger)type;
- (void)insertObject:(id)obj;
- (void)deleteObject:(id)obj;
- (NSArray *)executeFetchRequest:(NSFetchRequest *)request error:(id *)error;
- (NSUInteger)countForFetchRequest:(NSFetchRequest *)request error:(id *)error;
- (id)executeRequest:(id)req error:(id *)error;
- (BOOL)save:(id *)error;
- (BOOL)hasChanges;
- (NSSet *)insertedObjects;
- (NSSet *)updatedObjects;
- (NSSet *)deletedObjects;
- (NSSet *)registeredObjects;
- (void)processPendingChanges;
- (void)performBlock:(void (^)(void))block;
- (void)performBlockAndWait:(void (^)(void))block;
- (void)rollback;
- (void)reset;
- (void)refreshObject:(id)obj mergeChanges:(BOOL)merge;
- (void)refreshAllObjects;
- (id)existingObjectWithID:(id)oid error:(id *)error;
- (id)objectWithID:(id)oid;
- (id)objectRegisteredForID:(id)oid;
- (BOOL)obtainPermanentIDsForObjects:(NSArray *)objs error:(id *)error;
- (void)mergeChangesFromContextDidSaveNotification:(id)note;
- (BOOL)setQueryGenerationFromToken:(id)token error:(id *)error;
/* uso interno */
- (cd_store *)_mos_st;
- (void)_mos_noteUpdate:(id)obj;
- (id)_mos_objectForOID:(unsigned long)oid entityName:(NSString *)name;
- (void)_mos_childSaved;
@end

@interface NSPersistentStoreRequest : NSObject <NSCopying>
@property (copy) NSArray *affectedStores;
@property (readonly) NSUInteger requestType;
@end
@interface NSPersistentStoreResult : NSObject
@end
@interface NSPersistentStoreAsynchronousResult : NSPersistentStoreResult
@property (readonly, retain) NSManagedObjectContext *managedObjectContext;
@property (readonly, retain) NSError *operationError;
@property (readonly, retain) id progress;
- (void)cancel;
@end

/* registro entidade -> classe (CoreData.m) */
Class cd_class_for_entity(NSEntityDescription *e);
void cd_register_model(NSManagedObjectModel *m);
NSString *cd_entity_name_for_class(Class c);
/* executeRequest: dos pedidos que não são NSFetchRequest (CoreData_extra.m) */
void cd_merge_policies_init(void);
id cd_execute_extra(NSManagedObjectContext *ctx, id req, id *error, BOOL *handled);
