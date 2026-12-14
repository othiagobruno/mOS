/* mOS — parte clang do módulo CoreData para o overlay da onda 12 (CoreDataOnda12.swift): as classes de migração em
 * etapas, o NSExpressionDescription, o delegado do Spotlight e o gancho do objectWillChange (CoreData_onda12.m). As
 * implementações são as de CoreData_extra.m e CoreData_onda12.m; os métodos com NS_REFINED_FOR_SWIFT viram __nome no
 * Swift e o overlay põe a forma Swift do macOS por cima. */
#pragma once

NS_ASSUME_NONNULL_BEGIN

@class NSStagedMigrationManager, NSCustomMigrationStage;

@interface NSManagedObjectModelReference : NSObject
@end

@interface NSMigrationStage : NSObject
@property (nullable, copy) NSString *label;
@end

@interface NSLightweightMigrationStage : NSMigrationStage
- (instancetype)initWithVersionChecksums:(NSArray *)versionChecksums NS_REFINED_FOR_SWIFT;
@end

@interface NSCustomMigrationStage : NSMigrationStage
- (instancetype)initWithCurrentModelReference:(NSManagedObjectModelReference *)currentModel
    nextModelReference:(NSManagedObjectModelReference *)nextModel NS_REFINED_FOR_SWIFT;
@property (nullable, copy) BOOL (^willMigrateHandler)(NSStagedMigrationManager *migrationManager,
    NSCustomMigrationStage *migrationStage, NSError * _Nullable * _Nullable error) NS_REFINED_FOR_SWIFT;
@property (nullable, copy) BOOL (^didMigrateHandler)(NSStagedMigrationManager *migrationManager,
    NSCustomMigrationStage *migrationStage, NSError * _Nullable * _Nullable error) NS_REFINED_FOR_SWIFT;
@end

@interface NSStagedMigrationManager : NSObject
- (instancetype)initWithMigrationStages:(NSArray *)stages NS_REFINED_FOR_SWIFT;
@end

@interface NSExpressionDescription : NSPropertyDescription
@property NSAttributeType expressionResultType;
@end

@interface NSCoreDataCoreSpotlightDelegate : NSObject
@end

/* objectWillChange: o gancho chamado antes de cada mudança de valor de um objeto que já tem caixa, e a caixa do
 * objeto (com nova != nil, guarda nova se ainda não houver uma; devolve a que ficou) */
void cd_mos_object_will_change_install(void (*hook)(NSObject *caixa));
NSObject * _Nullable cd_mos_object_will_change_box(NSManagedObject *objeto, NSObject * _Nullable nova);

NS_ASSUME_NONNULL_END
