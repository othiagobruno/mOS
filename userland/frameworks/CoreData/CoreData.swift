// mOS — overlay Swift do CoreData.framework (no SDK da Apple ele fica dentro do próprio framework). A parte Swift
// da API do macOS por cima das classes de CoreData.m: fetch e count que lançam erro, os tipos ConcurrencyType,
// StoreType e AttributeType, os avisos com o nome Swift, os códigos de erro do CocoaError, perform/performAndWait e
// as formas tipadas do coordenador. Os valores foram conferidos com o Core Data do macOS 26 (docs/coredata.md).
// tools/build-frameworks-objc.sh

@_exported import CoreData
import Foundation

// No SDK do mOS os parâmetros ObjC chegam como NSString/NSURL/NSDictionary/NSArray (sem a ponte automática do
// macOS); a conversão fica nestes auxiliares. Com -D MOS_HOST_TEST o mesmo fonte compila contra o SDK do macOS, onde a
// ponte é automática (tools/coredata_dylib_hosttest.sh, parte Swift).
#if MOS_HOST_TEST
public typealias _MOSNotificationName = NSNotification.Name
@inline(__always) private func _ns<T>(_ x: T) -> T { x }
@inline(__always) private func _items(_ a: [Any]) -> [Any] { a }
@inline(__always) private func _dict(_ d: [String: Any]) -> [String: Any] { d }
#else
public typealias _MOSNotificationName = NSNotificationName
@inline(__always) private func _ns(_ s: String) -> NSString { s as NSString }
@inline(__always) private func _ns(_ s: String?) -> NSString? { s.map { $0 as NSString } }
@inline(__always) private func _ns(_ u: URL) -> NSURL { u as NSURL }
@inline(__always) private func _ns(_ d: [AnyHashable: Any]?) -> NSDictionary? { d.map { $0 as NSDictionary } }
@inline(__always) private func _ns(_ d: [String: Any]?) -> NSDictionary? { d.map { $0 as NSDictionary } }
private func _items(_ a: NSArray) -> [Any] {
    var out: [Any] = []
    let n = Int(a.count)
    out.reserveCapacity(n)
    for i in 0..<n { out.append(a.object(at: i)) }
    return out
}
@inline(__always) private func _dict(_ d: NSDictionary) -> [String: Any] { d as! [String: Any] }
#endif

// MARK: - NSManagedObjectContext

extension NSManagedObjectContext {
    public struct ConcurrencyType {
        public var rawValue: NSManagedObjectContextConcurrencyType
        public init(rawValue: NSManagedObjectContextConcurrencyType) { self.rawValue = rawValue }
        public static var privateQueue: ConcurrencyType { ConcurrencyType(rawValue: NSManagedObjectContextConcurrencyType(rawValue: 1)!) }
        public static var mainQueue: ConcurrencyType { ConcurrencyType(rawValue: NSManagedObjectContextConcurrencyType(rawValue: 2)!) }
    }

    public convenience init(_ type: ConcurrencyType) {
        self.init(__concurrencyType: type.rawValue)
    }

    public enum ScheduledTaskType: Hashable {
        case immediate
        case enqueued
    }

    /// Chaves do userInfo dos avisos do contexto (os valores são os do macOS).
    public enum NotificationKey: String {
        case insertedObjects = "inserted"
        case updatedObjects = "updated"
        case deletedObjects = "deleted"
        case refreshedObjects = "refreshed"
        case invalidatedObjects = "invalidated"
        case invalidatedAllObjects = "invalidatedAll"
        case queryGeneration = "newQueryGeneration"
        case insertedObjectIDs = "inserted_objectIDs"
        case updatedObjectIDs = "updated_objectIDs"
        case deletedObjectIDs = "deleted_objectIDs"
        case refreshedObjectIDs = "refreshed_objectIDs"
        case invalidatedObjectIDs = "invalidated_objectIDs"
    }

    public static var willSaveObjectsNotification: _MOSNotificationName {
        _MOSNotificationName(rawValue: "NSManagingContextWillSaveChangesNotification")
    }
    public static var didSaveObjectsNotification: _MOSNotificationName {
        _MOSNotificationName(rawValue: "NSManagingContextDidSaveChangesNotification")
    }
    public static var didChangeObjectsNotification: _MOSNotificationName {
        _MOSNotificationName(rawValue: "NSObjectsChangedInManagingContextNotification")
    }
    public static var didSaveObjectIDsNotification: _MOSNotificationName {
        _MOSNotificationName(rawValue: "NSManagedObjectContextDidSaveObjectIDsNotification")
    }
    public static var didMergeChangesObjectIDsNotification: _MOSNotificationName {
        _MOSNotificationName(rawValue: "NSManagedObjectContextDidMergeChangesObjectIDsNotification")
    }

    public func fetch<T>(_ request: NSFetchRequest<T>) throws -> [T] where T: NSFetchRequestResult {
        let list = try __fetch(unsafeDowncast(request, to: NSFetchRequest<NSFetchRequestResult>.self))
        return _items(list).map { $0 as! T }
    }

    public func fetch(_ request: NSFetchRequest<NSFetchRequestResult>) throws -> [Any] {
        _items(try __fetch(request))
    }

    public func count<T>(for request: NSFetchRequest<T>) throws -> Int where T: NSFetchRequestResult {
        var error: NSError?
        let n = __count(for: unsafeDowncast(request, to: NSFetchRequest<NSFetchRequestResult>.self), error: &error)
        if let error { throw error }
        return Int(n)
    }

    // O contexto do mOS roda os blocos na hora, na thread de quem chama (docs/coredata.md); as duas formas Swift
    // do macOS ficam com o mesmo efeito.
    public func performAndWait<T>(_ block: () throws -> T) rethrows -> T {
        try block()
    }

    public func perform<T>(schedule: ScheduledTaskType = .immediate, _ block: @escaping () throws -> T) async rethrows -> T {
        try block()
    }
}

// MARK: - NSManagedObject

extension NSManagedObject {
    public static func fetchRequest() -> NSFetchRequest<NSFetchRequestResult> {
        __fetchRequest()
    }

    public subscript(key: String) -> Any? {
        get { value(forKey: _ns(key)) }
        set { setValue(newValue, forKey: _ns(key)) }
    }
}

// MARK: - NSPersistentStore.StoreType

extension NSPersistentStore {
    public struct StoreType: Hashable, RawRepresentable {
        public var rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static var sqlite: StoreType { StoreType(rawValue: "SQLite") }
        public static var inMemory: StoreType { StoreType(rawValue: "InMemory") }
        public static var binary: StoreType { StoreType(rawValue: "Binary") }
        public static var xml: StoreType { StoreType(rawValue: "XML") }
    }
}

// MARK: - NSAttributeDescription.AttributeType

extension NSAttributeDescription {
    public struct AttributeType: Hashable, RawRepresentable {
        public var rawValue: NSAttributeType
        public init(rawValue: NSAttributeType) { self.rawValue = rawValue }
        public static var undefined: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 0)!) }
        public static var integer16: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 100)!) }
        public static var integer32: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 200)!) }
        public static var integer64: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 300)!) }
        public static var decimal: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 400)!) }
        public static var double: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 500)!) }
        public static var float: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 600)!) }
        public static var string: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 700)!) }
        public static var boolean: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 800)!) }
        public static var date: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 900)!) }
        public static var binaryData: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 1000)!) }
        public static var uuid: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 1100)!) }
        public static var uri: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 1200)!) }
        public static var transformable: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 1800)!) }
        public static var objectID: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 2000)!) }
        public static var composite: AttributeType { AttributeType(rawValue: NSAttributeType(rawValue: 2100)!) }
    }

    public var type: AttributeType {
        get { AttributeType(rawValue: attributeType) }
        set { attributeType = newValue.rawValue }
    }
}

// MARK: - NSPersistentStoreCoordinator

extension NSPersistentStoreCoordinator {
    @discardableResult
    public func addPersistentStore(type: NSPersistentStore.StoreType, configuration: String? = nil, at storeURL: URL,
                                   options: [AnyHashable: Any]? = nil) throws -> NSPersistentStore {
        try __addStore(type: _ns(type.rawValue), configuration: _ns(configuration), url: _ns(storeURL), options: _ns(options))
    }

    public func destroyPersistentStore(at url: URL, type: NSPersistentStore.StoreType,
                                       options: [AnyHashable: Any]? = nil) throws {
        try __destroyStore(url: _ns(url), type: _ns(type.rawValue), options: _ns(options))
    }

    public func migratePersistentStore(_ store: NSPersistentStore, to url: URL, options: [AnyHashable: Any]? = nil,
                                       type: NSPersistentStore.StoreType) throws -> NSPersistentStore {
        try __migrateStore(store, url: _ns(url), options: _ns(options), type: _ns(type.rawValue))
    }

    public func replacePersistentStore(at destinationURL: URL, destinationOptions: [AnyHashable: Any]? = nil,
                                       withPersistentStoreFrom sourceURL: URL, sourceOptions: [AnyHashable: Any]? = nil,
                                       type: NSPersistentStore.StoreType) throws {
        try __replaceStore(url: _ns(destinationURL), destinationOptions: _ns(destinationOptions), source: _ns(sourceURL),
                           sourceOptions: _ns(sourceOptions), type: _ns(type.rawValue))
    }

    public static func registerStoreClass(_ storeClass: AnyClass?, type: NSPersistentStore.StoreType) {
        __registerStoreClass(storeClass, forStoreType: _ns(type.rawValue))
    }

    public static func metadataForPersistentStore(type: NSPersistentStore.StoreType, at url: URL,
                                                  options: [AnyHashable: Any]? = nil) throws -> [String: Any] {
        _dict(try __metadata(type: _ns(type.rawValue), url: _ns(url), options: _ns(options)))
    }

    public static func setMetadata(_ metadata: [String: Any]?, type: NSPersistentStore.StoreType, at url: URL,
                                   options: [AnyHashable: Any]? = nil) throws {
        try __setMetadata(_ns(metadata), type: _ns(type.rawValue), url: _ns(url), options: _ns(options))
    }

    /// O id de um objeto a partir da forma em texto da URI (x-coredata://<loja>/<Entidade>/p<n>).
    public func managedObjectID(for uriRepresentation: String) -> NSManagedObjectID? {
        guard let url = URL(string: uriRepresentation) else { return nil }
        return __managedObjectID(forURIRepresentation: _ns(url))
    }

    public func performAndWait<T>(_ block: () throws -> T) rethrows -> T {
        try block()
    }

    public func perform<T>(_ block: @escaping () throws -> T) async rethrows -> T {
        try block()
    }
}

// MARK: - NSMigrationManager

extension NSMigrationManager {
    public func migrateStore(from sourceURL: URL, type sourceType: NSPersistentStore.StoreType,
                             options sourceOptions: [AnyHashable: Any]? = nil, mapping: NSMappingModel,
                             to destinationURL: URL, type destinationType: NSPersistentStore.StoreType,
                             options destinationOptions: [AnyHashable: Any]? = nil) throws {
        try __migrate(from: _ns(sourceURL), type: _ns(sourceType.rawValue), options: _ns(sourceOptions), mapping: mapping,
                      to: _ns(destinationURL), type: _ns(destinationType.rawValue), options: _ns(destinationOptions))
    }
}

// MARK: - NSPersistentContainer

extension NSPersistentContainer {
    public static var defaultDirectoryURL: URL {
        __defaultDirectoryURL() as URL
    }

    public func performBackgroundTask<T>(_ block: @escaping (NSManagedObjectContext) throws -> T) async rethrows -> T {
        let context = newBackgroundContext()
        return try block(context)
    }
}

// MARK: - CocoaError.Code

// Os códigos de erro do Core Data (valores de CoreDataErrors.h, conferidos com o macOS 26), com os nomes novos e os
// antigos terminados em Error.
extension CocoaError.Code {
    public static var managedObjectValidation: CocoaError.Code { CocoaError.Code(rawValue: 1550) }
    public static var validationMultipleErrors: CocoaError.Code { CocoaError.Code(rawValue: 1560) }
    public static var validationMissingMandatoryProperty: CocoaError.Code { CocoaError.Code(rawValue: 1570) }
    public static var validationRelationshipLacksMinimumCount: CocoaError.Code { CocoaError.Code(rawValue: 1580) }
    public static var validationRelationshipExceedsMaximumCount: CocoaError.Code { CocoaError.Code(rawValue: 1590) }
    public static var validationRelationshipDeniedDelete: CocoaError.Code { CocoaError.Code(rawValue: 1600) }
    public static var validationNumberTooLarge: CocoaError.Code { CocoaError.Code(rawValue: 1610) }
    public static var validationNumberTooSmall: CocoaError.Code { CocoaError.Code(rawValue: 1620) }
    public static var validationDateTooLate: CocoaError.Code { CocoaError.Code(rawValue: 1630) }
    public static var validationDateTooSoon: CocoaError.Code { CocoaError.Code(rawValue: 1640) }
    public static var validationInvalidDate: CocoaError.Code { CocoaError.Code(rawValue: 1650) }
    public static var validationStringTooLong: CocoaError.Code { CocoaError.Code(rawValue: 1660) }
    public static var validationStringTooShort: CocoaError.Code { CocoaError.Code(rawValue: 1670) }
    public static var validationStringPatternMatching: CocoaError.Code { CocoaError.Code(rawValue: 1680) }
    public static var managedObjectContextLocking: CocoaError.Code { CocoaError.Code(rawValue: 132000) }
    public static var persistentStoreCoordinatorLocking: CocoaError.Code { CocoaError.Code(rawValue: 132010) }
    public static var managedObjectReferentialIntegrity: CocoaError.Code { CocoaError.Code(rawValue: 133000) }
    public static var managedObjectExternalRelationship: CocoaError.Code { CocoaError.Code(rawValue: 133010) }
    public static var managedObjectMerge: CocoaError.Code { CocoaError.Code(rawValue: 133020) }
    public static var managedObjectConstraintMerge: CocoaError.Code { CocoaError.Code(rawValue: 133021) }
    public static var persistentStoreInvalidType: CocoaError.Code { CocoaError.Code(rawValue: 134000) }
    public static var persistentStoreTypeMismatch: CocoaError.Code { CocoaError.Code(rawValue: 134010) }
    public static var persistentStoreIncompatibleSchema: CocoaError.Code { CocoaError.Code(rawValue: 134020) }
    public static var persistentStoreSave: CocoaError.Code { CocoaError.Code(rawValue: 134030) }
    public static var persistentStoreIncompleteSave: CocoaError.Code { CocoaError.Code(rawValue: 134040) }
    public static var persistentStoreSaveConflicts: CocoaError.Code { CocoaError.Code(rawValue: 134050) }
    public static var coreData: CocoaError.Code { CocoaError.Code(rawValue: 134060) }
    public static var persistentStoreOperation: CocoaError.Code { CocoaError.Code(rawValue: 134070) }
    public static var persistentStoreOpen: CocoaError.Code { CocoaError.Code(rawValue: 134080) }
    public static var persistentStoreTimeout: CocoaError.Code { CocoaError.Code(rawValue: 134090) }
    public static var persistentStoreUnsupportedRequestType: CocoaError.Code { CocoaError.Code(rawValue: 134091) }
    public static var persistentStoreIncompatibleVersionHash: CocoaError.Code { CocoaError.Code(rawValue: 134100) }
    public static var migration: CocoaError.Code { CocoaError.Code(rawValue: 134110) }
    public static var migrationCancelled: CocoaError.Code { CocoaError.Code(rawValue: 134120) }
    public static var migrationMissingSourceModel: CocoaError.Code { CocoaError.Code(rawValue: 134130) }
    public static var migrationMissingMappingModel: CocoaError.Code { CocoaError.Code(rawValue: 134140) }
    public static var migrationManagerSourceStore: CocoaError.Code { CocoaError.Code(rawValue: 134150) }
    public static var migrationManagerDestinationStore: CocoaError.Code { CocoaError.Code(rawValue: 134160) }
    public static var entityMigrationPolicy: CocoaError.Code { CocoaError.Code(rawValue: 134170) }
    public static var sqlite: CocoaError.Code { CocoaError.Code(rawValue: 134180) }
    public static var inferredMappingModel: CocoaError.Code { CocoaError.Code(rawValue: 134190) }
    public static var externalRecordImport: CocoaError.Code { CocoaError.Code(rawValue: 134200) }

    public static var managedObjectValidationError: CocoaError.Code { .managedObjectValidation }
    public static var validationMultipleErrorsError: CocoaError.Code { .validationMultipleErrors }
    public static var validationMissingMandatoryPropertyError: CocoaError.Code { .validationMissingMandatoryProperty }
    public static var validationRelationshipLacksMinimumCountError: CocoaError.Code { .validationRelationshipLacksMinimumCount }
    public static var validationRelationshipExceedsMaximumCountError: CocoaError.Code { .validationRelationshipExceedsMaximumCount }
    public static var validationRelationshipDeniedDeleteError: CocoaError.Code { .validationRelationshipDeniedDelete }
    public static var validationNumberTooLargeError: CocoaError.Code { .validationNumberTooLarge }
    public static var validationNumberTooSmallError: CocoaError.Code { .validationNumberTooSmall }
    public static var validationDateTooLateError: CocoaError.Code { .validationDateTooLate }
    public static var validationDateTooSoonError: CocoaError.Code { .validationDateTooSoon }
    public static var validationInvalidDateError: CocoaError.Code { .validationInvalidDate }
    public static var validationStringTooLongError: CocoaError.Code { .validationStringTooLong }
    public static var validationStringTooShortError: CocoaError.Code { .validationStringTooShort }
    public static var validationStringPatternMatchingError: CocoaError.Code { .validationStringPatternMatching }
    public static var managedObjectContextLockingError: CocoaError.Code { .managedObjectContextLocking }
    public static var persistentStoreCoordinatorLockingError: CocoaError.Code { .persistentStoreCoordinatorLocking }
    public static var managedObjectReferentialIntegrityError: CocoaError.Code { .managedObjectReferentialIntegrity }
    public static var managedObjectExternalRelationshipError: CocoaError.Code { .managedObjectExternalRelationship }
    public static var managedObjectMergeError: CocoaError.Code { .managedObjectMerge }
    public static var managedObjectConstraintMergeError: CocoaError.Code { .managedObjectConstraintMerge }
    public static var persistentStoreInvalidTypeError: CocoaError.Code { .persistentStoreInvalidType }
    public static var persistentStoreTypeMismatchError: CocoaError.Code { .persistentStoreTypeMismatch }
    public static var persistentStoreIncompatibleSchemaError: CocoaError.Code { .persistentStoreIncompatibleSchema }
    public static var persistentStoreSaveError: CocoaError.Code { .persistentStoreSave }
    public static var persistentStoreIncompleteSaveError: CocoaError.Code { .persistentStoreIncompleteSave }
    public static var persistentStoreSaveConflictsError: CocoaError.Code { .persistentStoreSaveConflicts }
    public static var coreDataError: CocoaError.Code { .coreData }
    public static var persistentStoreOperationError: CocoaError.Code { .persistentStoreOperation }
    public static var persistentStoreOpenError: CocoaError.Code { .persistentStoreOpen }
    public static var persistentStoreTimeoutError: CocoaError.Code { .persistentStoreTimeout }
    public static var persistentStoreUnsupportedRequestTypeError: CocoaError.Code { .persistentStoreUnsupportedRequestType }
    public static var persistentStoreIncompatibleVersionHashError: CocoaError.Code { .persistentStoreIncompatibleVersionHash }
    public static var migrationError: CocoaError.Code { .migration }
    public static var migrationCancelledError: CocoaError.Code { .migrationCancelled }
    public static var migrationMissingSourceModelError: CocoaError.Code { .migrationMissingSourceModel }
    public static var migrationMissingMappingModelError: CocoaError.Code { .migrationMissingMappingModel }
    public static var migrationManagerSourceStoreError: CocoaError.Code { .migrationManagerSourceStore }
    public static var migrationManagerDestinationStoreError: CocoaError.Code { .migrationManagerDestinationStore }
    public static var entityMigrationPolicyError: CocoaError.Code { .entityMigrationPolicy }
    public static var sqliteError: CocoaError.Code { .sqlite }
    public static var inferredMappingModelError: CocoaError.Code { .inferredMappingModel }
    public static var externalRecordImportError: CocoaError.Code { .externalRecordImport }
}

// Os mesmos códigos como membros de CocoaError (os três nomes do macOS) e as chaves do userInfo dos erros do Core
// Data (valores de CoreData_container.m).
extension CocoaError {
    public static var managedObjectValidation: CocoaError.Code { .managedObjectValidation }
    public static var validationMultipleErrors: CocoaError.Code { .validationMultipleErrors }
    public static var validationMissingMandatoryProperty: CocoaError.Code { .validationMissingMandatoryProperty }
    public static var validationRelationshipLacksMinimumCount: CocoaError.Code { .validationRelationshipLacksMinimumCount }
    public static var validationRelationshipExceedsMaximumCount: CocoaError.Code { .validationRelationshipExceedsMaximumCount }
    public static var validationRelationshipDeniedDelete: CocoaError.Code { .validationRelationshipDeniedDelete }
    public static var validationNumberTooLarge: CocoaError.Code { .validationNumberTooLarge }
    public static var validationNumberTooSmall: CocoaError.Code { .validationNumberTooSmall }
    public static var validationDateTooLate: CocoaError.Code { .validationDateTooLate }
    public static var validationDateTooSoon: CocoaError.Code { .validationDateTooSoon }
    public static var validationInvalidDate: CocoaError.Code { .validationInvalidDate }
    public static var validationStringTooLong: CocoaError.Code { .validationStringTooLong }
    public static var validationStringTooShort: CocoaError.Code { .validationStringTooShort }
    public static var validationStringPatternMatching: CocoaError.Code { .validationStringPatternMatching }
    public static var managedObjectContextLocking: CocoaError.Code { .managedObjectContextLocking }
    public static var persistentStoreCoordinatorLocking: CocoaError.Code { .persistentStoreCoordinatorLocking }
    public static var managedObjectReferentialIntegrity: CocoaError.Code { .managedObjectReferentialIntegrity }
    public static var managedObjectExternalRelationship: CocoaError.Code { .managedObjectExternalRelationship }
    public static var managedObjectMerge: CocoaError.Code { .managedObjectMerge }
    public static var managedObjectConstraintMerge: CocoaError.Code { .managedObjectConstraintMerge }
    public static var persistentStoreInvalidType: CocoaError.Code { .persistentStoreInvalidType }
    public static var persistentStoreTypeMismatch: CocoaError.Code { .persistentStoreTypeMismatch }
    public static var persistentStoreIncompatibleSchema: CocoaError.Code { .persistentStoreIncompatibleSchema }
    public static var persistentStoreSave: CocoaError.Code { .persistentStoreSave }
    public static var persistentStoreIncompleteSave: CocoaError.Code { .persistentStoreIncompleteSave }
    public static var persistentStoreSaveConflicts: CocoaError.Code { .persistentStoreSaveConflicts }
    public static var coreData: CocoaError.Code { .coreData }
    public static var persistentStoreOperation: CocoaError.Code { .persistentStoreOperation }
    public static var persistentStoreOpen: CocoaError.Code { .persistentStoreOpen }
    public static var persistentStoreTimeout: CocoaError.Code { .persistentStoreTimeout }
    public static var persistentStoreUnsupportedRequestType: CocoaError.Code { .persistentStoreUnsupportedRequestType }
    public static var persistentStoreIncompatibleVersionHash: CocoaError.Code { .persistentStoreIncompatibleVersionHash }
    public static var migration: CocoaError.Code { .migration }
    public static var migrationCancelled: CocoaError.Code { .migrationCancelled }
    public static var migrationMissingSourceModel: CocoaError.Code { .migrationMissingSourceModel }
    public static var migrationMissingMappingModel: CocoaError.Code { .migrationMissingMappingModel }
    public static var migrationManagerSourceStore: CocoaError.Code { .migrationManagerSourceStore }
    public static var migrationManagerDestinationStore: CocoaError.Code { .migrationManagerDestinationStore }
    public static var entityMigrationPolicy: CocoaError.Code { .entityMigrationPolicy }
    public static var sqlite: CocoaError.Code { .sqlite }
    public static var inferredMappingModel: CocoaError.Code { .inferredMappingModel }
    public static var externalRecordImport: CocoaError.Code { .externalRecordImport }
    public static var managedObjectValidationError: CocoaError.Code { .managedObjectValidation }
    public static var validationMultipleErrorsError: CocoaError.Code { .validationMultipleErrors }
    public static var validationMissingMandatoryPropertyError: CocoaError.Code { .validationMissingMandatoryProperty }
    public static var validationRelationshipLacksMinimumCountError: CocoaError.Code { .validationRelationshipLacksMinimumCount }
    public static var validationRelationshipExceedsMaximumCountError: CocoaError.Code { .validationRelationshipExceedsMaximumCount }
    public static var validationRelationshipDeniedDeleteError: CocoaError.Code { .validationRelationshipDeniedDelete }
    public static var validationNumberTooLargeError: CocoaError.Code { .validationNumberTooLarge }
    public static var validationNumberTooSmallError: CocoaError.Code { .validationNumberTooSmall }
    public static var validationDateTooLateError: CocoaError.Code { .validationDateTooLate }
    public static var validationDateTooSoonError: CocoaError.Code { .validationDateTooSoon }
    public static var validationInvalidDateError: CocoaError.Code { .validationInvalidDate }
    public static var validationStringTooLongError: CocoaError.Code { .validationStringTooLong }
    public static var validationStringTooShortError: CocoaError.Code { .validationStringTooShort }
    public static var validationStringPatternMatchingError: CocoaError.Code { .validationStringPatternMatching }
    public static var managedObjectContextLockingError: CocoaError.Code { .managedObjectContextLocking }
    public static var persistentStoreCoordinatorLockingError: CocoaError.Code { .persistentStoreCoordinatorLocking }
    public static var managedObjectReferentialIntegrityError: CocoaError.Code { .managedObjectReferentialIntegrity }
    public static var managedObjectExternalRelationshipError: CocoaError.Code { .managedObjectExternalRelationship }
    public static var managedObjectMergeError: CocoaError.Code { .managedObjectMerge }
    public static var managedObjectConstraintMergeError: CocoaError.Code { .managedObjectConstraintMerge }
    public static var persistentStoreInvalidTypeError: CocoaError.Code { .persistentStoreInvalidType }
    public static var persistentStoreTypeMismatchError: CocoaError.Code { .persistentStoreTypeMismatch }
    public static var persistentStoreIncompatibleSchemaError: CocoaError.Code { .persistentStoreIncompatibleSchema }
    public static var persistentStoreSaveError: CocoaError.Code { .persistentStoreSave }
    public static var persistentStoreIncompleteSaveError: CocoaError.Code { .persistentStoreIncompleteSave }
    public static var persistentStoreSaveConflictsError: CocoaError.Code { .persistentStoreSaveConflicts }
    public static var coreDataError: CocoaError.Code { .coreData }
    public static var persistentStoreOperationError: CocoaError.Code { .persistentStoreOperation }
    public static var persistentStoreOpenError: CocoaError.Code { .persistentStoreOpen }
    public static var persistentStoreTimeoutError: CocoaError.Code { .persistentStoreTimeout }
    public static var persistentStoreUnsupportedRequestTypeError: CocoaError.Code { .persistentStoreUnsupportedRequestType }
    public static var persistentStoreIncompatibleVersionHashError: CocoaError.Code { .persistentStoreIncompatibleVersionHash }
    public static var migrationError: CocoaError.Code { .migration }
    public static var migrationCancelledError: CocoaError.Code { .migrationCancelled }
    public static var migrationMissingSourceModelError: CocoaError.Code { .migrationMissingSourceModel }
    public static var migrationMissingMappingModelError: CocoaError.Code { .migrationMissingMappingModel }
    public static var migrationManagerSourceStoreError: CocoaError.Code { .migrationManagerSourceStore }
    public static var migrationManagerDestinationStoreError: CocoaError.Code { .migrationManagerDestinationStore }
    public static var entityMigrationPolicyError: CocoaError.Code { .entityMigrationPolicy }
    public static var sqliteError: CocoaError.Code { .sqlite }
    public static var inferredMappingModelError: CocoaError.Code { .inferredMappingModel }
    public static var externalRecordImportError: CocoaError.Code { .externalRecordImport }
    public static var ManagedObjectValidationError: CocoaError.Code { .managedObjectValidation }
    public static var ValidationMultipleErrorsError: CocoaError.Code { .validationMultipleErrors }
    public static var ValidationMissingMandatoryPropertyError: CocoaError.Code { .validationMissingMandatoryProperty }
    public static var ValidationRelationshipLacksMinimumCountError: CocoaError.Code { .validationRelationshipLacksMinimumCount }
    public static var ValidationRelationshipExceedsMaximumCountError: CocoaError.Code { .validationRelationshipExceedsMaximumCount }
    public static var ValidationRelationshipDeniedDeleteError: CocoaError.Code { .validationRelationshipDeniedDelete }
    public static var ValidationNumberTooLargeError: CocoaError.Code { .validationNumberTooLarge }
    public static var ValidationNumberTooSmallError: CocoaError.Code { .validationNumberTooSmall }
    public static var ValidationDateTooLateError: CocoaError.Code { .validationDateTooLate }
    public static var ValidationDateTooSoonError: CocoaError.Code { .validationDateTooSoon }
    public static var ValidationInvalidDateError: CocoaError.Code { .validationInvalidDate }
    public static var ValidationStringTooLongError: CocoaError.Code { .validationStringTooLong }
    public static var ValidationStringTooShortError: CocoaError.Code { .validationStringTooShort }
    public static var ValidationStringPatternMatchingError: CocoaError.Code { .validationStringPatternMatching }
    public static var ManagedObjectContextLockingError: CocoaError.Code { .managedObjectContextLocking }
    public static var PersistentStoreCoordinatorLockingError: CocoaError.Code { .persistentStoreCoordinatorLocking }
    public static var ManagedObjectReferentialIntegrityError: CocoaError.Code { .managedObjectReferentialIntegrity }
    public static var ManagedObjectExternalRelationshipError: CocoaError.Code { .managedObjectExternalRelationship }
    public static var ManagedObjectMergeError: CocoaError.Code { .managedObjectMerge }
    public static var ManagedObjectConstraintMergeError: CocoaError.Code { .managedObjectConstraintMerge }
    public static var PersistentStoreInvalidTypeError: CocoaError.Code { .persistentStoreInvalidType }
    public static var PersistentStoreTypeMismatchError: CocoaError.Code { .persistentStoreTypeMismatch }
    public static var PersistentStoreIncompatibleSchemaError: CocoaError.Code { .persistentStoreIncompatibleSchema }
    public static var PersistentStoreSaveError: CocoaError.Code { .persistentStoreSave }
    public static var PersistentStoreIncompleteSaveError: CocoaError.Code { .persistentStoreIncompleteSave }
    public static var PersistentStoreSaveConflictsError: CocoaError.Code { .persistentStoreSaveConflicts }
    public static var CoreDataError: CocoaError.Code { .coreData }
    public static var PersistentStoreOperationError: CocoaError.Code { .persistentStoreOperation }
    public static var PersistentStoreOpenError: CocoaError.Code { .persistentStoreOpen }
    public static var PersistentStoreTimeoutError: CocoaError.Code { .persistentStoreTimeout }
    public static var PersistentStoreUnsupportedRequestTypeError: CocoaError.Code { .persistentStoreUnsupportedRequestType }
    public static var PersistentStoreIncompatibleVersionHashError: CocoaError.Code { .persistentStoreIncompatibleVersionHash }
    public static var MigrationError: CocoaError.Code { .migration }
    public static var MigrationCancelledError: CocoaError.Code { .migrationCancelled }
    public static var MigrationMissingSourceModelError: CocoaError.Code { .migrationMissingSourceModel }
    public static var MigrationMissingMappingModelError: CocoaError.Code { .migrationMissingMappingModel }
    public static var MigrationManagerSourceStoreError: CocoaError.Code { .migrationManagerSourceStore }
    public static var MigrationManagerDestinationStoreError: CocoaError.Code { .migrationManagerDestinationStore }
    public static var EntityMigrationPolicyError: CocoaError.Code { .entityMigrationPolicy }
    public static var SQLiteError: CocoaError.Code { .sqlite }
    public static var InferredMappingModelError: CocoaError.Code { .inferredMappingModel }
    public static var ExternalRecordImportError: CocoaError.Code { .externalRecordImport }

    public var validationKey: String? { userInfo["NSValidationErrorKey"] as? String }
    public var validationValue: Any? { userInfo["NSValidationErrorValue"] }
    public var validationObject: Any? { userInfo["NSValidationErrorObject"] }
    public var validationPredicate: NSPredicate? { userInfo["NSValidationErrorPredicate"] as? NSPredicate }
    public var affectedStores: [AnyObject]? { userInfo["NSAffectedStoresErrorKey"] as? [AnyObject] }
    public var affectedObjects: [AnyObject]? { userInfo["NSAffectedObjectsErrorKey"] as? [AnyObject] }
    public var persistentStoreSaveConflicts: [NSMergeConflict]? { userInfo["conflictList"] as? [NSMergeConflict] }
}
