// mOS — overlay Swift do CloudKit.framework (no SDK da Apple ele fica dentro do próprio framework). As assinaturas são
// as do overlay da Apple, para os nomes mangled ($s…8CloudKit…) que os apps importam saírem iguais; por baixo, as
// classes ObjC de CloudKit.m (sem conta do iCloud: tudo termina com CKError.notAuthenticated).
// tools/build-frameworks-objc.sh (precisa do Foundation Swift real: arquivo swift-needs).
// Fora do módulo Foundation o importador do mOS não faz a ponte nos tipos importados (NSString, NSArray...): as
// conversões aqui são explícitas (as String, as NSString), como no overlay do UIKit.

@_exported import CloudKit
import Foundation
import Darwin

// ---------------------------------------------------------------- valores de registro
public protocol CKRecordValueProtocol {}
extension String: CKRecordValueProtocol {}
extension Date: CKRecordValueProtocol {}
extension Data: CKRecordValueProtocol {}
extension Bool: CKRecordValueProtocol {}
extension Double: CKRecordValueProtocol {}
extension Float: CKRecordValueProtocol {}
extension Int: CKRecordValueProtocol {}
extension Int8: CKRecordValueProtocol {}
extension Int16: CKRecordValueProtocol {}
extension Int32: CKRecordValueProtocol {}
extension Int64: CKRecordValueProtocol {}
extension UInt: CKRecordValueProtocol {}
extension UInt8: CKRecordValueProtocol {}
extension UInt16: CKRecordValueProtocol {}
extension UInt32: CKRecordValueProtocol {}
extension UInt64: CKRecordValueProtocol {}
extension Array: CKRecordValueProtocol where Element: CKRecordValueProtocol {}
extension CKAsset: CKRecordValueProtocol {}
extension CKReference: CKRecordValueProtocol {}
extension NSString: CKRecordValueProtocol {}
extension NSNumber: CKRecordValueProtocol {}
extension NSDate: CKRecordValueProtocol {}
extension NSData: CKRecordValueProtocol {}
extension NSArray: CKRecordValueProtocol {}

extension CKRecordKeyValueSetting {
    public subscript(key: String) -> CKRecordValueProtocol? {
        get { return self.object(forKey: key as NSString) as? CKRecordValueProtocol }
        set { self.setObject(newValue.map { $0 as AnyObject }, forKey: key as NSString) }
    }
    public subscript<T: CKRecordValueProtocol>(key: String) -> T? {
        return self.object(forKey: key as NSString) as? T
    }
}

extension CKRecord {
    public convenience init(recordType: String, recordID: CKRecordID = CKRecordID(recordName: UUID().uuidString)) {
        self.init(__recordType: recordType as NSString, recordID: recordID)
    }
    public var recordType: String { return __recordType as String }
    public func allKeys() -> [String] { return (__allKeys() as? [String]) ?? [] }
    public subscript(key: String) -> __CKRecordObjCValue? {
        get { return self.object(forKey: key as NSString) as? __CKRecordObjCValue }
        set { self.setObject(newValue, forKey: key as NSString) }
    }
}

extension CKRecordID {
    public convenience init(recordName: String, zoneID: CKRecordZoneID = CKRecordZoneID(zoneName: CKRecordZoneDefaultName as String, ownerName: CKCurrentUserDefaultName as String)) {
        self.init(__recordName: recordName as NSString, zoneID: zoneID)
    }
}

extension CKRecordZoneID {
    public convenience init(zoneName: String = CKRecordZoneDefaultName as String, ownerName: String = CKCurrentUserDefaultName as String) {
        self.init(__zoneName: zoneName as NSString, ownerName: ownerName as NSString)
    }
}

// ---------------------------------------------------------------- erros
extension CKError {
    public var clientRecord: CKRecord? { return userInfo[CKRecordChangedErrorClientRecordKey as String] as? CKRecord }
    public var serverRecord: CKRecord? { return userInfo[CKRecordChangedErrorServerRecordKey as String] as? CKRecord }
    public var ancestorRecord: CKRecord? { return userInfo[CKRecordChangedErrorAncestorRecordKey as String] as? CKRecord }
    public var retryAfterSeconds: Double? { return (userInfo[CKErrorRetryAfterKey as String] as? NSNumber)?.doubleValue }
    public var partialErrorsByItemID: [AnyHashable: Error]? {
        return userInfo[CKPartialErrorsByItemIDKey as String] as? [AnyHashable: Error]
    }
}

private func _ckFailure(_ e: Error?) -> Error { return e ?? CKError(.internalError) }

/// caixa para guardar um closure Swift no dicionário do CKOperation (CloudKit.m)
private final class _MOSBox<T> {
    let value: T
    init(_ v: T) { value = v }
}
extension CKOperation {
    fileprivate func _mosGet<T>(_ key: String, _ type: T.Type) -> T? {
        return (__mosSwiftValue(forKey: key as NSString) as? _MOSBox<T>)?.value
    }
    fileprivate func _mosSet<T>(_ key: String, _ v: T?) {
        __mosSetSwiftValue(v.map { _MOSBox($0) }, forKey: key as NSString)
    }
}

// ---------------------------------------------------------------- notificações e assinaturas
extension CKNotification {
    public var subscriptionID: String? { return __subscriptionID.map { $0 as String } }
}

extension CKDatabaseSubscription {
    public convenience init(subscriptionID: String = UUID().uuidString) {
        self.init(__subscriptionID: subscriptionID as NSString)
    }
    public var recordType: String? {
        get { return __recordType.map { $0 as String } }
        set { __recordType = newValue.map { $0 as NSString } }
    }
}

// ---------------------------------------------------------------- operações (blocos com Result, iOS 15 / macOS 12)
extension CKFetchRecordsOperation {
    public var desiredKeys: [String]? {
        get { return __desiredKeys.flatMap { $0 as? [String] } }
        set { __desiredKeys = newValue.map { $0._bridgeToObjectiveC() } }
    }
    public var perRecordResultBlock: ((_ recordID: CKRecordID, _ recordResult: Result<CKRecord, Error>) -> Void)? {
        get { return _mosGet("perRecordResultBlock", ((CKRecordID, Result<CKRecord, Error>) -> Void).self) }
        set {
            _mosSet("perRecordResultBlock", newValue)
            guard let b = newValue else { perRecordCompletionBlock = nil; return }
            perRecordCompletionBlock = { record, recordID, error in
                guard let id = recordID ?? record?.recordID else { return }
                if let r = record, error == nil { b(id, .success(r)) } else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var fetchRecordsResultBlock: ((_ operationResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("fetchRecordsResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("fetchRecordsResultBlock", newValue)
            guard let b = newValue else { fetchRecordsCompletionBlock = nil; return }
            fetchRecordsCompletionBlock = { _, error in b(error.map { .failure($0) } ?? .success(())) }
        }
    }
}

extension CKFetchWebAuthTokenOperation {
    /// o token da web vem do iCloud: no mOS (sem conta) o resultado é a falha de CKErrorNotAuthenticated
    public var fetchWebAuthTokenResultBlock: ((_ operationResult: Result<String, Error>) -> Void)? {
        get { return _mosGet("fetchWebAuthTokenResultBlock", ((Result<String, Error>) -> Void).self) }
        set {
            _mosSet("fetchWebAuthTokenResultBlock", newValue)
            guard let b = newValue else { fetchWebAuthTokenCompletionBlock = nil; return }
            fetchWebAuthTokenCompletionBlock = { token, error in
                if let t = token, error == nil { b(.success(t as String)) } else { b(.failure(_ckFailure(error))) }
            }
        }
    }
}

extension CKModifyRecordsOperation {
    public convenience init(recordsToSave: [CKRecord]? = nil, recordIDsToDelete: [CKRecordID]? = nil) {
        self.init(__recordsToSave: recordsToSave.map { $0._bridgeToObjectiveC() }, recordIDsToDelete: recordIDsToDelete.map { $0._bridgeToObjectiveC() })
    }
    public var perRecordSaveBlock: ((_ recordID: CKRecordID, _ saveResult: Result<CKRecord, Error>) -> Void)? {
        get { return _mosGet("perRecordSaveBlock", ((CKRecordID, Result<CKRecord, Error>) -> Void).self) }
        set {
            _mosSet("perRecordSaveBlock", newValue)
            guard let b = newValue else { __perRecordSaveBlock = nil; return }
            __perRecordSaveBlock = { id, record, error in
                if let r = record, error == nil { b(id, .success(r)) } else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var perRecordDeleteBlock: ((_ recordID: CKRecordID, _ deleteResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("perRecordDeleteBlock", ((CKRecordID, Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("perRecordDeleteBlock", newValue)
            guard let b = newValue else { __perRecordDeleteBlock = nil; return }
            __perRecordDeleteBlock = { id, error in b(id, error.map { .failure($0) } ?? .success(())) }
        }
    }
    public var modifyRecordsResultBlock: ((_ operationResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("modifyRecordsResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("modifyRecordsResultBlock", newValue)
            guard let b = newValue else { modifyRecordsCompletionBlock = nil; return }
            modifyRecordsCompletionBlock = { _, _, error in b(error.map { .failure($0) } ?? .success(())) }
        }
    }
}

extension CKModifyRecordZonesOperation {
    public convenience init(recordZonesToSave: [CKRecordZone]? = nil, recordZoneIDsToDelete: [CKRecordZoneID]? = nil) {
        self.init(__recordZonesToSave: recordZonesToSave.map { $0._bridgeToObjectiveC() }, recordZoneIDsToDelete: recordZoneIDsToDelete.map { $0._bridgeToObjectiveC() })
    }
    public var perRecordZoneSaveBlock: ((_ recordZoneID: CKRecordZoneID, _ recordZoneResult: Result<CKRecordZone, Error>) -> Void)? {
        get { return _mosGet("perRecordZoneSaveBlock", ((CKRecordZoneID, Result<CKRecordZone, Error>) -> Void).self) }
        set {
            _mosSet("perRecordZoneSaveBlock", newValue)
            guard let b = newValue else { __perRecordZoneSaveBlock = nil; return }
            __perRecordZoneSaveBlock = { id, zone, error in
                if let z = zone, error == nil { b(id, .success(z)) } else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var perRecordZoneDeleteBlock: ((_ recordZoneID: CKRecordZoneID, _ deleteResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("perRecordZoneDeleteBlock", ((CKRecordZoneID, Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("perRecordZoneDeleteBlock", newValue)
            guard let b = newValue else { __perRecordZoneDeleteBlock = nil; return }
            __perRecordZoneDeleteBlock = { id, error in b(id, error.map { .failure($0) } ?? .success(())) }
        }
    }
    public var modifyRecordZonesResultBlock: ((_ operationResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("modifyRecordZonesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("modifyRecordZonesResultBlock", newValue)
            guard let b = newValue else { modifyRecordZonesCompletionBlock = nil; return }
            modifyRecordZonesCompletionBlock = { _, _, error in b(error.map { .failure($0) } ?? .success(())) }
        }
    }
}

extension CKFetchDatabaseChangesOperation {
    public var fetchDatabaseChangesResultBlock: ((_ operationResult: Result<(serverChangeToken: CKServerChangeToken, moreComing: Bool), Error>) -> Void)? {
        get { return _mosGet("fetchDatabaseChangesResultBlock", ((Result<(serverChangeToken: CKServerChangeToken, moreComing: Bool), Error>) -> Void).self) }
        set {
            _mosSet("fetchDatabaseChangesResultBlock", newValue)
            guard let b = newValue else { fetchDatabaseChangesCompletionBlock = nil; return }
            fetchDatabaseChangesCompletionBlock = { token, more, error in
                if let t = token, error == nil { b(.success((serverChangeToken: t, moreComing: more))) }
                else { b(.failure(_ckFailure(error))) }
            }
        }
    }
}

extension CKFetchRecordZoneChangesConfiguration {
    public convenience init(previousServerChangeToken: CKServerChangeToken? = nil, resultsLimit: Int? = nil, desiredKeys: [String]? = nil) {
        self.init()
        self.previousServerChangeToken = previousServerChangeToken
        if let l = resultsLimit { self.resultsLimit = l }
        self.__desiredKeys = desiredKeys.map { $0._bridgeToObjectiveC() }
    }
}

extension CKFetchRecordZoneChangesOperation {
    public convenience init(recordZoneIDs: [CKRecordZoneID]? = nil, configurationsByRecordZoneID: [CKRecordZoneID: CKFetchRecordZoneChangesConfiguration]? = nil) {
        self.init(__recordZoneIDs: (recordZoneIDs ?? [])._bridgeToObjectiveC(), configurationsByRecordZoneID: configurationsByRecordZoneID.map { $0._bridgeToObjectiveC() })
    }
    public var recordWasChangedBlock: ((_ recordID: CKRecordID, _ recordResult: Result<CKRecord, Error>) -> Void)? {
        get { return _mosGet("recordWasChangedBlock", ((CKRecordID, Result<CKRecord, Error>) -> Void).self) }
        set {
            _mosSet("recordWasChangedBlock", newValue)
            guard let b = newValue else { __recordWasChangedBlock = nil; return }
            __recordWasChangedBlock = { id, record, error in
                if let r = record, error == nil { b(id, .success(r)) } else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var recordWithIDWasDeletedBlock: ((CKRecordID, String) -> Void)? {
        get { return _mosGet("recordWithIDWasDeletedBlock", ((CKRecordID, String) -> Void).self) }
        set {
            _mosSet("recordWithIDWasDeletedBlock", newValue)
            guard let b = newValue else { __recordWithIDWasDeletedBlock = nil; return }
            __recordWithIDWasDeletedBlock = { id, type in b(id, type as String) }
        }
    }
    public var recordZoneFetchResultBlock: ((_ recordZoneID: CKRecordZoneID, _ fetchChangesResult: Result<(serverChangeToken: CKServerChangeToken, clientChangeTokenData: Data?, moreComing: Bool), Error>) -> Void)? {
        get { return _mosGet("recordZoneFetchResultBlock", ((CKRecordZoneID, Result<(serverChangeToken: CKServerChangeToken, clientChangeTokenData: Data?, moreComing: Bool), Error>) -> Void).self) }
        set {
            _mosSet("recordZoneFetchResultBlock", newValue)
            guard let b = newValue else { recordZoneFetchCompletionBlock = nil; return }
            recordZoneFetchCompletionBlock = { id, token, data, more, error in
                if let t = token, error == nil { b(id, .success((serverChangeToken: t, clientChangeTokenData: data.map { $0 as Data }, moreComing: more))) }
                else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var fetchRecordZoneChangesResultBlock: ((_ operationResult: Result<Void, Error>) -> Void)? {
        get { return _mosGet("fetchRecordZoneChangesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _mosSet("fetchRecordZoneChangesResultBlock", newValue)
            guard let b = newValue else { fetchRecordZoneChangesCompletionBlock = nil; return }
            fetchRecordZoneChangesCompletionBlock = { error in b(error.map { .failure($0) } ?? .success(())) }
        }
    }
}

extension CKRecordZoneSubscription {
    public convenience init(zoneID: CKRecordZoneID, subscriptionID: String) {
        self.init(__zoneID: zoneID, subscriptionID: subscriptionID as NSString)
    }
}

extension CKRecord {
    public enum SystemType {
        public static var userRecord: String { return CKRecordTypeUserRecord as String }
        public static var share: String { return CKRecordTypeShare as String }
    }
}

extension CKQueryOperation {
    public var recordMatchedBlock: ((_ recordID: CKRecordID, _ recordResult: Result<CKRecord, Error>) -> Void)? {
        get { return _mosGet("recordMatchedBlock", ((CKRecordID, Result<CKRecord, Error>) -> Void).self) }
        set {
            _mosSet("recordMatchedBlock", newValue)
            guard let b = newValue else { __recordMatchedBlock = nil; return }
            __recordMatchedBlock = { id, record, error in
                if let r = record, error == nil { b(id, .success(r)) } else { b(id, .failure(_ckFailure(error))) }
            }
        }
    }
    public var queryResultBlock: ((_ operationResult: Result<CKQueryCursor?, Error>) -> Void)? {
        get { return _mosGet("queryResultBlock", ((Result<CKQueryCursor?, Error>) -> Void).self) }
        set {
            _mosSet("queryResultBlock", newValue)
            guard let b = newValue else { queryCompletionBlock = nil; return }
            queryCompletionBlock = { cursor, error in b(error.map { .failure($0) } ?? .success(cursor)) }
        }
    }
}

extension CKFetchShareMetadataOperation {
    public var perShareMetadataResultBlock: ((_ shareURL: URL, _ shareMetadataResult: Result<CKShareMetadata, Error>) -> Void)? {
        get { return _mosGet("perShareMetadataResultBlock", ((URL, Result<CKShareMetadata, Error>) -> Void).self) }
        set {
            _mosSet("perShareMetadataResultBlock", newValue)
            guard let b = newValue else { perShareMetadataBlock = nil; return }
            perShareMetadataBlock = { url, meta, error in
                if let m = meta, error == nil { b(url as URL, .success(m)) } else { b(url as URL, .failure(_ckFailure(error))) }
            }
        }
    }
}

// ---------------------------------------------------------------- async
extension CKDatabase {
    // campos var (get/set), como no SDK; Deletion.Reason e purged ficam em CloudKitOnda9.swift
    public enum DatabaseChange {
        public struct Modification: Sendable {
            public var zoneID: CKRecordZoneID
        }
        public struct Deletion: Sendable {
            public var zoneID: CKRecordZoneID
            public var reason: Reason = .deleted
        }
    }
    public enum RecordZoneChange {
        public struct Modification: Sendable {
            public var record: CKRecord
        }
        public struct Deletion: Sendable {
            public var recordID: CKRecordID
            public var recordType: String
        }
    }

    public func records(for ids: [CKRecordID], desiredKeys: [String]? = nil) async throws -> [CKRecordID: Result<CKRecord, Error>] {
        return try await withCheckedThrowingContinuation { cont in
            let op = CKFetchRecordsOperation(recordIDs: ids._bridgeToObjectiveC())
            op.desiredKeys = desiredKeys
            var out: [CKRecordID: Result<CKRecord, Error>] = [:]
            op.perRecordResultBlock = { id, r in out[id] = r }
            op.fetchRecordsResultBlock = { r in
                switch r {
                case .success: cont.resume(returning: out)
                case .failure(let e): cont.resume(throwing: e)
                }
            }
            self.add(op)
        }
    }

    public func modifyRecords(saving recordsToSave: [CKRecord], deleting recordIDsToDelete: [CKRecordID],
                              savePolicy: CKRecordSavePolicy = .ifServerRecordUnchanged, atomically: Bool = true) async throws
        -> (saveResults: [CKRecordID: Result<CKRecord, Error>], deleteResults: [CKRecordID: Result<Void, Error>]) {
        return try await withCheckedThrowingContinuation { cont in
            let op = CKModifyRecordsOperation(recordsToSave: recordsToSave, recordIDsToDelete: recordIDsToDelete)
            op.savePolicy = savePolicy
            op.atomic = atomically
            var saves: [CKRecordID: Result<CKRecord, Error>] = [:]
            var deletes: [CKRecordID: Result<Void, Error>] = [:]
            op.perRecordSaveBlock = { id, r in saves[id] = r }
            op.perRecordDeleteBlock = { id, r in deletes[id] = r }
            op.modifyRecordsResultBlock = { r in
                switch r {
                case .success: cont.resume(returning: (saveResults: saves, deleteResults: deletes))
                case .failure(let e): cont.resume(throwing: e)
                }
            }
            self.add(op)
        }
    }

    public func subscription(for subscriptionID: String) async throws -> CKSubscription {
        return try await withCheckedThrowingContinuation { cont in
            self.fetchSubscription(withID: subscriptionID as NSString) { sub, error in
                if let s = sub, error == nil { cont.resume(returning: s) } else { cont.resume(throwing: _ckFailure(error)) }
            }
        }
    }

    /// cada assinatura vai pelo saveSubscription/deleteSubscription do banco; sem conta todas falham com o mesmo erro,
    /// e o resultado geral é esse erro, como a operação de lote do macOS
    public func modifySubscriptions(saving subscriptionsToSave: [CKSubscription], deleting subscriptionIDsToDelete: [String]) async throws
        -> (saveResults: [String: Result<CKSubscription, Error>], deleteResults: [String: Result<Void, Error>]) {
        var saves: [String: Result<CKSubscription, Error>] = [:]
        var deletes: [String: Result<Void, Error>] = [:]
        var firstError: Error?
        for sub in subscriptionsToSave {
            let id = sub.subscriptionID as String
            do {
                let saved: CKSubscription = try await withCheckedThrowingContinuation { cont in
                    self.save(sub) { s, error in
                        if let s = s, error == nil { cont.resume(returning: s) } else { cont.resume(throwing: _ckFailure(error)) }
                    }
                }
                saves[id] = .success(saved)
            } catch { saves[id] = .failure(error); firstError = firstError ?? error }
        }
        for id in subscriptionIDsToDelete {
            do {
                try await withCheckedThrowingContinuation { (cont: CheckedContinuation<Void, Error>) in
                    self.deleteSubscription(withID: id as NSString) { _, error in
                        if let e = error { cont.resume(throwing: e) } else { cont.resume() }
                    }
                }
                deletes[id] = .success(())
            } catch { deletes[id] = .failure(error); firstError = firstError ?? error }
        }
        if let e = firstError, saves.values.allSatisfy({ if case .failure = $0 { return true }; return false }),
           deletes.values.allSatisfy({ if case .failure = $0 { return true }; return false }) {
            throw e
        }
        return (saveResults: saves, deleteResults: deletes)
    }

    public func recordZoneChanges(inZoneWith zoneID: CKRecordZoneID, since changeToken: CKServerChangeToken?,
                                  desiredKeys: [String]? = nil, resultsLimit: Int? = nil) async throws
        -> (modificationResultsByID: [CKRecordID: Result<RecordZoneChange.Modification, Error>], deletions: [RecordZoneChange.Deletion],
            changeToken: CKServerChangeToken, moreComing: Bool) {
        return try await withCheckedThrowingContinuation { cont in
            let cfg = CKFetchRecordZoneChangesConfiguration(previousServerChangeToken: changeToken, resultsLimit: resultsLimit,
                                                            desiredKeys: desiredKeys)
            let op = CKFetchRecordZoneChangesOperation(recordZoneIDs: [zoneID], configurationsByRecordZoneID: [zoneID: cfg])
            var mods: [CKRecordID: Result<RecordZoneChange.Modification, Error>] = [:]
            var dels: [RecordZoneChange.Deletion] = []
            var zoneResult: Result<(serverChangeToken: CKServerChangeToken, clientChangeTokenData: Data?, moreComing: Bool), Error>?
            op.recordWasChangedBlock = { id, r in mods[id] = r.map { RecordZoneChange.Modification(record: $0) } }
            op.recordWithIDWasDeletedBlock = { id, type in dels.append(RecordZoneChange.Deletion(recordID: id, recordType: type)) }
            op.recordZoneFetchResultBlock = { _, r in zoneResult = r }
            op.fetchRecordZoneChangesResultBlock = { r in
                switch (r, zoneResult) {
                case (.failure(let e), _): cont.resume(throwing: e)
                case (.success, .some(.failure(let e))): cont.resume(throwing: e)
                case (.success, .some(.success(let z))):
                    cont.resume(returning: (modificationResultsByID: mods, deletions: dels, changeToken: z.serverChangeToken, moreComing: z.moreComing))
                case (.success, .none): cont.resume(throwing: CKError(.internalError))
                }
            }
            self.add(op)
        }
    }

    public func modifyRecordZones(saving recordZonesToSave: [CKRecordZone], deleting recordZoneIDsToDelete: [CKRecordZoneID]) async throws
        -> (saveResults: [CKRecordZoneID: Result<CKRecordZone, Error>], deleteResults: [CKRecordZoneID: Result<Void, Error>]) {
        return try await withCheckedThrowingContinuation { cont in
            let op = CKModifyRecordZonesOperation(recordZonesToSave: recordZonesToSave, recordZoneIDsToDelete: recordZoneIDsToDelete)
            var saves: [CKRecordZoneID: Result<CKRecordZone, Error>] = [:]
            var deletes: [CKRecordZoneID: Result<Void, Error>] = [:]
            op.perRecordZoneSaveBlock = { id, r in saves[id] = r }
            op.perRecordZoneDeleteBlock = { id, r in deletes[id] = r }
            op.modifyRecordZonesResultBlock = { r in
                switch r {
                case .success: cont.resume(returning: (saveResults: saves, deleteResults: deletes))
                case .failure(let e): cont.resume(throwing: e)
                }
            }
            self.add(op)
        }
    }
}

extension CKContainer {
    /// Sem servidor não há configuração de rede a aplicar: o corpo roda com este contêiner.
    public func configuredWith<R>(configuration: CKOperationConfiguration? = nil, group: CKOperationGroup? = nil,
                                  body: (CKContainer) async throws -> R) async throws -> R {
        return try await body(self)
    }
}

extension CKQuery {
    public convenience init(recordType: String, predicate: NSPredicate) {
        self.init(__recordType: recordType as NSString, predicate: predicate)
    }
}

// ---------------------------------------------------------------- CKSyncEngine (macOS 14)
// O estado (mudanças pendentes) é real e vai e volta pela Serialization; cada mudança de estado chega ao delegate como
// .stateUpdate, como no macOS. Sem conta do iCloud no mOS, fetchChanges/sendChanges lançam CKError.notAuthenticated e
// o motor não sincroniza sozinho (automaticallySync não agenda nada).

public protocol CKSyncEngineDelegate: AnyObject, Sendable {
    func handleEvent(_ event: CKSyncEngine.Event, syncEngine: CKSyncEngine) async
    func nextRecordZoneChangeBatch(_ context: CKSyncEngine.SendChangesContext, syncEngine: CKSyncEngine) async -> CKSyncEngine.RecordZoneChangeBatch?
    func nextFetchChangesOptions(_ context: CKSyncEngine.FetchChangesContext, syncEngine: CKSyncEngine) async -> CKSyncEngine.FetchChangesOptions
}
extension CKSyncEngineDelegate {
    public func nextFetchChangesOptions(_ context: CKSyncEngine.FetchChangesContext, syncEngine: CKSyncEngine) async -> CKSyncEngine.FetchChangesOptions {
        return context.options
    }
}

/// trava do estado do motor (o Foundation Swift do mOS não tem NSLock); o mutex fica no heap, fora do objeto Swift
private final class _CKLock: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        m.initialize(to: pthread_mutex_t())
        pthread_mutex_init(m, nil)
    }
    deinit {
        pthread_mutex_destroy(m)
        m.deinitialize(count: 1)
        m.deallocate()
    }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

private func _ckZoneKey(_ z: CKRecordZoneID) -> [String] { return [z.zoneName as String, z.ownerName as String] }
private func _ckRecordKey(_ r: CKRecordID) -> [String] { return [r.recordName as String] + _ckZoneKey(r.zoneID) }

public final class CKSyncEngine: @unchecked Sendable {
    public struct Configuration: @unchecked Sendable {
        public var database: CKDatabase
        public var stateSerialization: CKSyncEngine.State.Serialization?
        /// a configuração guarda o delegate; o motor fica só com uma referência fraca a ele (init abaixo), como no macOS
        public var delegate: any CKSyncEngineDelegate
        public var automaticallySync: Bool = true
        public var subscriptionID: String?
        public init(database: CKDatabase, stateSerialization: CKSyncEngine.State.Serialization?, delegate: any CKSyncEngineDelegate) {
            self.database = database
            self.stateSerialization = stateSerialization
            self.delegate = delegate
        }
    }

    public enum PendingRecordZoneChange: Hashable, Sendable, CustomStringConvertible {
        case saveRecord(CKRecordID)
        case deleteRecord(CKRecordID)
        public var description: String {
            switch self {
            case .saveRecord(let id): return "saveRecord(\(id.recordName as String))"
            case .deleteRecord(let id): return "deleteRecord(\(id.recordName as String))"
            }
        }
        var recordID: CKRecordID {
            switch self { case .saveRecord(let id), .deleteRecord(let id): return id }
        }
    }

    public enum PendingDatabaseChange: Hashable, Sendable, CustomStringConvertible {
        case saveZone(CKRecordZone)
        case deleteZone(CKRecordZoneID)
        public var zoneID: CKRecordZoneID {
            switch self {
            case .saveZone(let z): return z.zoneID
            case .deleteZone(let id): return id
            }
        }
        public var description: String {
            switch self {
            case .saveZone(let z): return "saveZone(\(z.zoneID.zoneName as String))"
            case .deleteZone(let id): return "deleteZone(\(id.zoneName as String))"
            }
        }
        public static func == (a: PendingDatabaseChange, b: PendingDatabaseChange) -> Bool {
            switch (a, b) {
            case (.saveZone(let x), .saveZone(let y)): return x.zoneID == y.zoneID
            case (.deleteZone(let x), .deleteZone(let y)): return x == y
            default: return false
            }
        }
        public func hash(into h: inout Hasher) {
            switch self {
            case .saveZone(let z): h.combine(0); h.combine(z.zoneID)
            case .deleteZone(let id): h.combine(1); h.combine(id)
            }
        }
    }

    public final class State: @unchecked Sendable, CustomStringConvertible {
        private let lock = _CKLock()
        private var records: [PendingRecordZoneChange] = []
        private var zones: [PendingDatabaseChange] = []
        private var untracked = false
        fileprivate var onChange: (() -> Void)?

        public struct Serialization: Sendable, Codable, Hashable, CustomStringConvertible {
            // as listas guardam [tipo, nome do registro?, zona, dono]; tipo: "sr"/"dr" (registro), "sz"/"dz" (zona)
            var records: [[String]]
            var zones: [[String]]
            var untracked: Bool
            public var description: String { "CKSyncEngine.State.Serialization(\(records.count) registros, \(zones.count) zonas)" }
        }

        init(_ s: Serialization?) {
            guard let s = s else { return }
            for r in s.records where r.count == 4 {
                let id = CKRecordID(recordName: r[1], zoneID: CKRecordZoneID(zoneName: r[2], ownerName: r[3]))
                records.append(r[0] == "dr" ? .deleteRecord(id) : .saveRecord(id))
            }
            for z in s.zones where z.count == 3 {
                let id = CKRecordZoneID(zoneName: z[1], ownerName: z[2])
                zones.append(z[0] == "dz" ? .deleteZone(id) : .saveZone(CKRecordZone(zoneID: id)))
            }
            untracked = s.untracked
        }

        var serialization: Serialization {
            lock.lock(); defer { lock.unlock() }
            return Serialization(
                records: records.map { c in
                    switch c {
                    case .saveRecord(let id): return ["sr"] + _ckRecordKey(id)
                    case .deleteRecord(let id): return ["dr"] + _ckRecordKey(id)
                    }
                },
                zones: zones.map { c in
                    switch c {
                    case .saveZone(let z): return ["sz"] + _ckZoneKey(z.zoneID)
                    case .deleteZone(let id): return ["dz"] + _ckZoneKey(id)
                    }
                },
                untracked: untracked)
        }

        public var pendingRecordZoneChanges: [PendingRecordZoneChange] { lock.lock(); defer { lock.unlock() }; return records }
        public var pendingDatabaseChanges: [PendingDatabaseChange] { lock.lock(); defer { lock.unlock() }; return zones }
        public var hasPendingUntrackedChanges: Bool {
            get { lock.lock(); defer { lock.unlock() }; return untracked }
            set { lock.lock(); let mudou = untracked != newValue; untracked = newValue; lock.unlock(); if mudou { onChange?() } }
        }
        /// sem servidor não há o que buscar
        public var zoneIDsWithUnfetchedServerChanges: [CKRecordZoneID] { return [] }

        /// a mesma mudança não entra duas vezes; a ordem de chegada fica (como no macOS)
        public func add(pendingRecordZoneChanges changes: [PendingRecordZoneChange]) {
            lock.lock()
            var mudou = false
            for c in changes where !records.contains(c) { records.append(c); mudou = true }
            lock.unlock()
            if mudou { onChange?() }
        }
        public func remove(pendingRecordZoneChanges changes: [PendingRecordZoneChange]) {
            lock.lock()
            let antes = records.count
            records.removeAll { changes.contains($0) }
            let mudou = records.count != antes
            lock.unlock()
            if mudou { onChange?() }
        }
        public func add(pendingDatabaseChanges changes: [PendingDatabaseChange]) {
            lock.lock()
            var mudou = false
            for c in changes where !zones.contains(c) { zones.append(c); mudou = true }
            lock.unlock()
            if mudou { onChange?() }
        }
        public func remove(pendingDatabaseChanges changes: [PendingDatabaseChange]) {
            lock.lock()
            let antes = zones.count
            zones.removeAll { changes.contains($0) }
            let mudou = zones.count != antes
            lock.unlock()
            if mudou { onChange?() }
        }
        public var description: String {
            lock.lock(); defer { lock.unlock() }
            return "CKSyncEngine.State(\(records.count) mudanças de registro, \(zones.count) de zona)"
        }
    }

    public enum SyncReason: Sendable, Hashable {
        case scheduled
        case manual
    }

    public struct FetchChangesOptions: @unchecked Sendable {
        public enum Scope: Sendable, Hashable {
            case all
            case allExcluding([CKRecordZoneID])
            case zoneIDs([CKRecordZoneID])
            public func contains(_ zoneID: CKRecordZoneID) -> Bool {
                switch self {
                case .all: return true
                case .allExcluding(let z): return !z.contains(zoneID)
                case .zoneIDs(let z): return z.contains(zoneID)
                }
            }
        }
        public var scope: Scope
        /// sem grupo pedido, a busca ganha um grupo próprio (o macOS cria um CKOperationGroup por chamada)
        public var operationGroup: CKOperationGroup
        public var prioritizedZoneIDs: [CKRecordZoneID] = []
        public init(scope: Scope = .all, operationGroup: CKOperationGroup? = nil) {
            self.scope = scope
            self.operationGroup = operationGroup ?? CKOperationGroup()
        }
    }

    public struct SendChangesOptions: @unchecked Sendable {
        public enum Scope: Sendable, Hashable {
            case all
            case zoneIDs([CKRecordZoneID])
            case allExcluding([CKRecordZoneID])
            case recordIDs([CKRecordID])
            public func contains(_ zoneID: CKRecordZoneID) -> Bool {
                switch self {
                case .all: return true
                case .zoneIDs(let z): return z.contains(zoneID)
                case .allExcluding(let z): return !z.contains(zoneID)
                case .recordIDs(let r): return r.contains { $0.zoneID == zoneID }
                }
            }
            public func contains(_ pendingChange: PendingRecordZoneChange) -> Bool {
                if case .recordIDs(let r) = self { return r.contains(pendingChange.recordID) }
                return contains(pendingChange.recordID.zoneID)
            }
        }
        public var scope: Scope
        public var operationGroup: CKOperationGroup
        public init(scope: Scope = .all, operationGroup: CKOperationGroup? = nil) {
            self.scope = scope
            self.operationGroup = operationGroup ?? CKOperationGroup()
        }
    }

    public struct FetchChangesContext: Sendable {
        public let reason: SyncReason
        public let options: FetchChangesOptions
    }

    public struct SendChangesContext: Sendable {
        public let reason: SyncReason
        public let options: SendChangesOptions
    }

    public struct RecordZoneChangeBatch: @unchecked Sendable {
        public var recordsToSave: [CKRecord]
        public var recordIDsToDelete: [CKRecordID]
        public var atomicByZone: Bool

        public init(recordsToSave: [CKRecord] = [], recordIDsToDelete: [CKRecordID] = [], atomicByZone: Bool = false) {
            self.recordsToSave = recordsToSave
            self.recordIDsToDelete = recordIDsToDelete
            self.atomicByZone = atomicByZone
        }

        /// monta o lote a partir das mudanças pendentes: salvar pede o registro ao app (sem registro, a mudança fica de
        /// fora); nil quando não sobra nada, como no macOS
        public init?(pendingChanges: [PendingRecordZoneChange], recordProvider: @Sendable (CKRecordID) async -> CKRecord?) async {
            var save: [CKRecord] = []
            var del: [CKRecordID] = []
            for c in pendingChanges {
                switch c {
                case .saveRecord(let id): if let r = await recordProvider(id) { save.append(r) }
                case .deleteRecord(let id): del.append(id)
                }
            }
            if save.isEmpty && del.isEmpty { return nil }
            self.init(recordsToSave: save, recordIDsToDelete: del)
        }
    }

    public enum Event: @unchecked Sendable, CustomStringConvertible {
        case stateUpdate(StateUpdate)
        case accountChange(AccountChange)
        case fetchedDatabaseChanges(FetchedDatabaseChanges)
        case fetchedRecordZoneChanges(FetchedRecordZoneChanges)
        case sentDatabaseChanges(SentDatabaseChanges)
        case sentRecordZoneChanges(SentRecordZoneChanges)
        case willFetchChanges(WillFetchChanges)
        case willFetchRecordZoneChanges(WillFetchRecordZoneChanges)
        case didFetchRecordZoneChanges(DidFetchRecordZoneChanges)
        case didFetchChanges(DidFetchChanges)
        case willSendChanges(WillSendChanges)
        case didSendChanges(DidSendChanges)

        public struct StateUpdate: Sendable {
            public let stateSerialization: State.Serialization
        }
        public struct AccountChange: Sendable {
            public enum ChangeType: Sendable {
                case signIn(currentUser: CKRecordID)
                case signOut(previousUser: CKRecordID)
                case switchAccounts(previousUser: CKRecordID, currentUser: CKRecordID)
            }
            public let changeType: ChangeType
        }
        public struct FetchedDatabaseChanges: Sendable {
            public let modifications: [CKDatabase.DatabaseChange.Modification]
            public let deletions: [CKDatabase.DatabaseChange.Deletion]
        }
        public struct FetchedRecordZoneChanges: Sendable {
            public let modifications: [CKDatabase.RecordZoneChange.Modification]
            public let deletions: [CKDatabase.RecordZoneChange.Deletion]
        }
        public struct SentDatabaseChanges: @unchecked Sendable {
            public struct FailedZoneSave: @unchecked Sendable {
                public let zone: CKRecordZone
                public let error: CKError
            }
            public let savedZones: [CKRecordZone]
            public let failedZoneSaves: [FailedZoneSave]
            public let deletedZoneIDs: [CKRecordZoneID]
            public let failedZoneDeletes: [CKRecordZoneID: CKError]
        }
        public struct SentRecordZoneChanges: @unchecked Sendable {
            public struct FailedRecordSave: @unchecked Sendable {
                public let record: CKRecord
                public let error: CKError
            }
            public let savedRecords: [CKRecord]
            public let failedRecordSaves: [FailedRecordSave]
            public let deletedRecordIDs: [CKRecordID]
            public let failedRecordDeletes: [CKRecordID: CKError]
        }
        public struct WillFetchChanges: Sendable { public let context: FetchChangesContext }
        public struct WillFetchRecordZoneChanges: Sendable { public let zoneID: CKRecordZoneID }
        public struct DidFetchRecordZoneChanges: Sendable {
            public let zoneID: CKRecordZoneID
            public let error: CKError?
        }
        public struct DidFetchChanges: Sendable { public let context: FetchChangesContext }
        public struct WillSendChanges: Sendable { public let context: SendChangesContext }
        public struct DidSendChanges: Sendable { public let context: SendChangesContext }

        public var description: String {
            switch self {
            case .stateUpdate: return "stateUpdate"
            case .accountChange: return "accountChange"
            case .fetchedDatabaseChanges: return "fetchedDatabaseChanges"
            case .fetchedRecordZoneChanges: return "fetchedRecordZoneChanges"
            case .sentDatabaseChanges: return "sentDatabaseChanges"
            case .sentRecordZoneChanges: return "sentRecordZoneChanges"
            case .willFetchChanges: return "willFetchChanges"
            case .willFetchRecordZoneChanges: return "willFetchRecordZoneChanges"
            case .didFetchRecordZoneChanges: return "didFetchRecordZoneChanges"
            case .didFetchChanges: return "didFetchChanges"
            case .willSendChanges: return "willSendChanges"
            case .didSendChanges: return "didSendChanges"
            }
        }
    }

    public let database: CKDatabase
    public let state: State
    private weak var delegate: (any CKSyncEngineDelegate)?

    public init(_ configuration: Configuration) {
        database = configuration.database
        delegate = configuration.delegate
        state = State(configuration.stateSerialization)
        state.onChange = { [weak self] in self?.postStateUpdate() }
    }

    private func postStateUpdate() {
        guard let d = delegate else { return }
        let ev = Event.stateUpdate(Event.StateUpdate(stateSerialization: state.serialization))
        Task { await d.handleEvent(ev, syncEngine: self) }
    }

    /// sem conta do iCloud: CKError.notAuthenticated, como as operações de CloudKit.m
    public func fetchChanges(_ options: FetchChangesOptions = FetchChangesOptions()) async throws {
        throw CKError(.notAuthenticated)
    }

    public func sendChanges(_ options: SendChangesOptions = SendChangesOptions()) async throws {
        throw CKError(.notAuthenticated)
    }

    /// nenhuma operação fica em voo
    public func cancelOperations() async {}
}
