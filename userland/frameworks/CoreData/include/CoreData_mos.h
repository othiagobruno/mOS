/* mOS — parte clang do módulo CoreData para o overlay Swift (userland/frameworks/CoreData/CoreData.swift). Só as
 * interfaces que o overlay chama, com os nomes do SDK (__C.NSManagedObjectContext, __C.NSFetchRequest<A>,
 * __C.NSAttributeType...) para os símbolos mangled saírem iguais aos da Apple. As implementações são as de
 * CoreData.m, CoreData_container.m e CoreData_extra.m. Os métodos com NS_REFINED_FOR_SWIFT viram __nome no Swift e o
 * overlay expõe a forma Swift do macOS por cima deles. */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, NSManagedObjectContextConcurrencyType) {
    NSConfinementConcurrencyType = 0x00,
    NSPrivateQueueConcurrencyType = 0x01,
    NSMainQueueConcurrencyType = 0x02,
};

typedef NS_ENUM(NSUInteger, NSAttributeType) {
    NSUndefinedAttributeType = 0,
    NSInteger16AttributeType = 100,
    NSInteger32AttributeType = 200,
    NSInteger64AttributeType = 300,
    NSDecimalAttributeType = 400,
    NSDoubleAttributeType = 500,
    NSFloatAttributeType = 600,
    NSStringAttributeType = 700,
    NSBooleanAttributeType = 800,
    NSDateAttributeType = 900,
    NSBinaryDataAttributeType = 1000,
    NSUUIDAttributeType = 1100,
    NSURIAttributeType = 1200,
    NSTransformableAttributeType = 1800,
    NSObjectIDAttributeType = 2000,
    NSCompositeAttributeType = 2100,
};

typedef NS_OPTIONS(NSUInteger, NSFetchRequestResultType) {
    NSManagedObjectResultType = 0x00,
    NSManagedObjectIDResultType = 0x01,
    NSDictionaryResultType = 0x02,
    NSCountResultType = 0x04,
};

@protocol NSFetchRequestResult <NSObject>
@end

@class NSManagedObjectContext, NSPersistentStoreCoordinator, NSEntityDescription;

@interface NSManagedObjectModel : NSObject
@property (copy) NSArray<NSEntityDescription *> *entities;
@end

@interface NSMappingModel : NSObject
@end

@interface NSMergeConflict : NSObject
@end

@interface NSPropertyDescription : NSObject
@property (nullable, copy) NSString *name;
@property (getter=isOptional) BOOL optional;
@end

@interface NSAttributeDescription : NSPropertyDescription
@property NSAttributeType attributeType;
@end

@interface NSEntityDescription : NSObject
@property (nullable, copy) NSString *name;
@property (null_resettable, copy) NSString *managedObjectClassName;
@property (copy) NSArray<__kindof NSPropertyDescription *> *properties;
@end

@interface NSManagedObjectID : NSObject <NSCopying, NSFetchRequestResult>
- (NSURL *)URIRepresentation;
@end

@interface NSFetchRequest<__covariant ResultType: id<NSFetchRequestResult>> : NSObject
+ (instancetype)fetchRequestWithEntityName:(NSString *)entityName;
- (instancetype)initWithEntityName:(NSString *)entityName;
@property (nullable, strong) NSPredicate *predicate;
@property (nullable, strong) NSArray<NSSortDescriptor *> *sortDescriptors;
@property NSFetchRequestResultType resultType;
@end

@interface NSManagedObject : NSObject <NSFetchRequestResult>
+ (NSFetchRequest *)fetchRequest NS_REFINED_FOR_SWIFT;
- (instancetype)initWithEntity:(NSEntityDescription *)entity insertIntoManagedObjectContext:(nullable NSManagedObjectContext *)context;
@property (readonly, strong) NSManagedObjectID *objectID;
- (nullable id)valueForKey:(NSString *)key;
- (void)setValue:(nullable id)value forKey:(NSString *)key;
@end

@interface NSNumber (NSFetchedResultSupport) <NSFetchRequestResult>
@end

@interface NSDictionary (NSFetchedResultSupport) <NSFetchRequestResult>
@end

@interface NSPersistentStore : NSObject
@property (readonly, copy) NSString *type;
@end

@interface NSPersistentStoreCoordinator : NSObject
- (instancetype)initWithManagedObjectModel:(NSManagedObjectModel *)model;
+ (void)registerStoreClass:(nullable Class)storeClass forStoreType:(NSString *)storeType NS_REFINED_FOR_SWIFT;
+ (nullable NSDictionary<NSString *, id> *)metadataForPersistentStoreOfType:(NSString *)storeType URL:(NSURL *)url
    options:(nullable NSDictionary *)options error:(NSError **)error NS_SWIFT_NAME(__metadata(type:url:options:));
+ (BOOL)setMetadata:(nullable NSDictionary<NSString *, id> *)metadata forPersistentStoreOfType:(NSString *)storeType
    URL:(NSURL *)url options:(nullable NSDictionary *)options error:(NSError **)error
    NS_SWIFT_NAME(__setMetadata(_:type:url:options:));
- (nullable NSPersistentStore *)addPersistentStoreWithType:(NSString *)storeType configuration:(nullable NSString *)configuration
    URL:(nullable NSURL *)storeURL options:(nullable NSDictionary *)options error:(NSError **)error
    NS_SWIFT_NAME(__addStore(type:configuration:url:options:));
- (BOOL)destroyPersistentStoreAtURL:(NSURL *)url withType:(NSString *)storeType options:(nullable NSDictionary *)options
    error:(NSError **)error NS_SWIFT_NAME(__destroyStore(url:type:options:));
- (BOOL)replacePersistentStoreAtURL:(NSURL *)destinationURL destinationOptions:(nullable NSDictionary *)destinationOptions
    withPersistentStoreFromURL:(NSURL *)sourceURL sourceOptions:(nullable NSDictionary *)sourceOptions
    storeType:(NSString *)storeType error:(NSError **)error
    NS_SWIFT_NAME(__replaceStore(url:destinationOptions:source:sourceOptions:type:));
- (nullable NSPersistentStore *)migratePersistentStore:(NSPersistentStore *)store toURL:(NSURL *)url
    options:(nullable NSDictionary *)options withType:(NSString *)storeType error:(NSError **)error
    NS_SWIFT_NAME(__migrateStore(_:url:options:type:));
- (nullable NSManagedObjectID *)managedObjectIDForURIRepresentation:(NSURL *)url NS_REFINED_FOR_SWIFT;
- (void)performBlockAndWait:(__attribute__((noescape)) void (^)(void))block NS_REFINED_FOR_SWIFT;
@end

@interface NSManagedObjectContext : NSObject
- (instancetype)initWithConcurrencyType:(NSManagedObjectContextConcurrencyType)ct NS_REFINED_FOR_SWIFT;
@property (nullable, strong) NSPersistentStoreCoordinator *persistentStoreCoordinator;
@property (readonly) NSManagedObjectContextConcurrencyType concurrencyType;
- (BOOL)save:(NSError **)error;
- (nullable NSArray *)executeFetchRequest:(NSFetchRequest *)request error:(NSError **)error NS_SWIFT_NAME(__fetch(_:));
- (NSUInteger)countForFetchRequest:(NSFetchRequest *)request error:(NSError **)error NS_REFINED_FOR_SWIFT;
- (void)performBlockAndWait:(__attribute__((noescape)) void (^)(void))block NS_REFINED_FOR_SWIFT;
@end

@interface NSMigrationManager : NSObject
- (BOOL)migrateStoreFromURL:(NSURL *)sourceURL type:(NSString *)sStoreType options:(nullable NSDictionary *)sOptions
    withMappingModel:(nullable NSMappingModel *)mappings toDestinationURL:(NSURL *)dURL
    destinationType:(NSString *)dStoreType destinationOptions:(nullable NSDictionary *)dOptions error:(NSError **)error
    NS_SWIFT_NAME(__migrate(from:type:options:mapping:to:type:options:));
@end

@interface NSPersistentContainer : NSObject
- (instancetype)initWithName:(NSString *)name managedObjectModel:(NSManagedObjectModel *)model;
+ (NSURL *)defaultDirectoryURL NS_REFINED_FOR_SWIFT;
- (NSManagedObjectContext *)newBackgroundContext;
@end

NS_ASSUME_NONNULL_END

#import "CoreData_mos_onda12.h"
