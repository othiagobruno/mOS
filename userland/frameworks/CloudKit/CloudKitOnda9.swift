// mOS — CloudKit, onda 9: o resto da API pública do CloudKit.swiftinterface do SDK sobre as classes de CloudKit.m
// (mesmo módulo de CloudKit.swift e CloudKitOnda7.swift). Os nomes e as assinaturas são os da Apple, para os nomes
// mangled ($s…8CloudKit…) saírem iguais; o código é do mOS.
//
// Sem conta do iCloud no mOS: as chamadas de rede passam pelas operações de CloudKit.m, que terminam com
// CKError.notAuthenticated no bloco de conclusão (os blocos por item não são chamados: o servidor nem é contatado).
// Os blocos com Result deste arquivo ficam ligados aos blocos ObjC das operações, então também recebem esse erro.
// As propriedades locais (operationID, participantID, desiredKeys, recordType, os argumentos de localização das
// notificações...) guardam e devolvem valores de verdade.

import Foundation

// ---------------------------------------------------------------- apoio
/// caixa para guardar um closure Swift no dicionário do CKOperation (CloudKit.m, __mosSetSwiftValue:forKey:)
private final class _CK9Caixa<T> {
    let valor: T
    init(_ v: T) { valor = v }
}
extension CKOperation {
    fileprivate func _ck9Ler<T>(_ chave: String, _ tipo: T.Type) -> T? {
        return (__mosSwiftValue(forKey: chave as NSString) as? _CK9Caixa<T>)?.valor
    }
    fileprivate func _ck9Gravar<T>(_ chave: String, _ v: T?) {
        __mosSetSwiftValue(v.map { _CK9Caixa($0) }, forKey: chave as NSString)
    }
}
private func _ck9Falha(_ e: Error?) -> Error { return e ?? CKError(.internalError) }
private func _ck9Fim(_ e: Error?) -> Result<Void, Error> { return e.map { .failure($0) } ?? .success(()) }
private func _ck9Strings(_ a: NSArray?) -> [String]? { return a.flatMap { $0 as? [String] } }
private func _ck9NSArray(_ a: [String]?) -> NSArray? { return a.map { $0._bridgeToObjectiveC() } }

// ---------------------------------------------------------------- constantes antigas (nomes do Swift 4)
// No SDK são `let` globais marcados como obsoletos no Swift 4.2; o valor é o mesmo das constantes ObjC do header
// (lá com o nome refinado, __CK...).
public var CKRecordTypeUserRecord: String { return __CKRecordTypeUserRecord as String }
public var CKRecordParentKey: String { return __CKRecordParentKey as String }
public var CKRecordShareKey: String { return __CKRecordShareKey as String }
public var CKRecordZoneDefaultName: String { return __CKRecordZoneDefaultName as String }
public var CKRecordTypeShare: String { return __CKRecordTypeShare as String }
public var CKShareTitleKey: String { return __CKShareTitleKey as String }
public var CKShareThumbnailImageDataKey: String { return __CKShareThumbnailImageDataKey as String }
public var CKShareTypeKey: String { return __CKShareTypeKey as String }

private let _ck9ZonaPadrao = CKRecordZoneID(zoneName: __CKRecordZoneDefaultName as String,
                                            ownerName: CKCurrentUserDefaultName as String)
@nonobjc extension CKRecordZoneID {
    /// a zona padrão do usuário atual (sempre o mesmo objeto)
    public static var `default`: CKRecordZoneID { return _ck9ZonaPadrao }
    public static var defaultZoneName: String { return __CKRecordZoneDefaultName as String }
}

// ---------------------------------------------------------------- contêiner
@nonobjc extension CKContainer {
    /// nomes antigos das permissões do aplicativo (renomeados no SDK para CKContainer.ApplicationPermission*)
    public enum Application {
        public typealias Permissions = CKApplicationPermissions
        public typealias PermissionStatus = CKApplicationPermissionStatus
        public typealias PermissionBlock = (CKApplicationPermissionStatus, Error?) -> Void
    }

    @preconcurrency public func fetchAllLongLivedOperationIDs(completionHandler: @escaping @Sendable ([String]?, (any Error)?) -> Void) {
        __fetchAllLongLivedOperationIDs { ids, error in completionHandler(_ck9Strings(ids), error) }
    }
    public func allLongLivedOperationIDs() async throws -> [String] {
        return try await withCheckedThrowingContinuation { c in
            self.fetchAllLongLivedOperationIDs { ids, error in
                if let e = error { c.resume(throwing: e) } else { c.resume(returning: ids ?? []) }
            }
        }
    }
    @preconcurrency public func fetchLongLivedOperation(withID operationID: String, completionHandler: @escaping @Sendable (CKOperation?, (any Error)?) -> Void) {
        __fetchLongLivedOperation(withID: operationID as NSString) { op, error in completionHandler(op, error) }
    }
    public func longLivedOperation(for operationID: String) async throws -> CKOperation? {
        return try await withCheckedThrowingContinuation { c in
            self.fetchLongLivedOperation(withID: operationID) { op, error in
                if let e = error { c.resume(throwing: e) } else { c.resume(returning: op) }
            }
        }
    }

    /// Sem servidor não há configuração de rede a aplicar: o corpo roda com este contêiner (como a versão async).
    public func configuredWith<R>(configuration: CKOperationConfiguration? = nil, group: CKOperationGroup? = nil,
                                  body: (_ configuredContainer: CKContainer) throws -> R) rethrows -> R {
        return try body(self)
    }

    // identidades: CKDiscoverUserIdentitiesOperation, uma busca por endereço/telefone/registro
    private func _ck9Descobrir<K: Hashable>(_ infos: [CKUserIdentityLookupInfo], _ chave: @escaping (CKUserIdentityLookupInfo) -> K?,
                                            _ fim: @escaping (Result<[K: CKUserIdentity], Error>) -> Void) {
        let op = CKDiscoverUserIdentitiesOperation(userIdentityLookupInfos: infos._bridgeToObjectiveC())
        var achados: [K: CKUserIdentity] = [:]
        op.userIdentityDiscoveredBlock = { ident, info in if let k = chave(info) { achados[k] = ident } }
        op.discoverUserIdentitiesResultBlock = { r in
            switch r {
            case .success: fim(.success(achados))
            case .failure(let e): fim(.failure(e))
            }
        }
        add(op)
    }
    @preconcurrency public func discoverUserIdentities(forEmailAddresses emails: [String], completionHandler: @escaping @Sendable (Result<[String: CKUserIdentity], any Error>) -> Void) {
        _ck9Descobrir(emails.map { CKUserIdentityLookupInfo(emailAddress: $0 as NSString) }, { $0.emailAddress.map { $0 as String } }, completionHandler)
    }
    @preconcurrency public func discoverUserIdentities(forPhoneNumbers phoneNumbers: [String], completionHandler: @escaping @Sendable (Result<[String: CKUserIdentity], any Error>) -> Void) {
        _ck9Descobrir(phoneNumbers.map { CKUserIdentityLookupInfo(phoneNumber: $0 as NSString) }, { $0.phoneNumber.map { $0 as String } }, completionHandler)
    }
    @preconcurrency public func discoverUserIdentities(forUserRecordIDs userRecordIDs: [CKRecordID], completionHandler: @escaping @Sendable (Result<[CKRecordID: CKUserIdentity], any Error>) -> Void) {
        _ck9Descobrir(userRecordIDs.map { CKUserIdentityLookupInfo(userRecordID: $0) }, { $0.userRecordID }, completionHandler)
    }
    public func userIdentities(forEmailAddresses emails: [String]) async throws -> [String: CKUserIdentity] {
        return try await withCheckedThrowingContinuation { c in self.discoverUserIdentities(forEmailAddresses: emails) { c.resume(with: $0) } }
    }
    public func userIdentities(forPhoneNumbers phoneNumbers: [String]) async throws -> [String: CKUserIdentity] {
        return try await withCheckedThrowingContinuation { c in self.discoverUserIdentities(forPhoneNumbers: phoneNumbers) { c.resume(with: $0) } }
    }
    public func userIdentities(forUserRecordIDs userRecordIDs: [CKRecordID]) async throws -> [CKRecordID: CKUserIdentity] {
        return try await withCheckedThrowingContinuation { c in self.discoverUserIdentities(forUserRecordIDs: userRecordIDs) { c.resume(with: $0) } }
    }

    // participantes: CKFetchShareParticipantsOperation
    private func _ck9Participantes<K: Hashable>(_ infos: [CKUserIdentityLookupInfo], _ chave: @escaping (CKUserIdentityLookupInfo) -> K?,
                                                _ fim: @escaping (Result<[K: Result<CKShareParticipant, Error>], Error>) -> Void) {
        let op = CKFetchShareParticipantsOperation(userIdentityLookupInfos: infos._bridgeToObjectiveC())
        var achados: [K: Result<CKShareParticipant, Error>] = [:]
        op.perShareParticipantResultBlock = { info, r in if let k = chave(info) { achados[k] = r } }
        op.fetchShareParticipantsResultBlock = { r in
            switch r {
            case .success: fim(.success(achados))
            case .failure(let e): fim(.failure(e))
            }
        }
        add(op)
    }
    @preconcurrency public func fetchShareParticipants(forEmailAddresses emails: [String], completionHandler: @escaping @Sendable (Result<[String: Result<CKShareParticipant, any Error>], any Error>) -> Void) {
        _ck9Participantes(emails.map { CKUserIdentityLookupInfo(emailAddress: $0 as NSString) }, { $0.emailAddress.map { $0 as String } }, completionHandler)
    }
    @preconcurrency public func fetchShareParticipants(forPhoneNumbers phoneNumbers: [String], completionHandler: @escaping @Sendable (Result<[String: Result<CKShareParticipant, any Error>], any Error>) -> Void) {
        _ck9Participantes(phoneNumbers.map { CKUserIdentityLookupInfo(phoneNumber: $0 as NSString) }, { $0.phoneNumber.map { $0 as String } }, completionHandler)
    }
    @preconcurrency public func fetchShareParticipants(forUserRecordIDs userRecordIDs: [CKRecordID], completionHandler: @escaping @Sendable (Result<[CKRecordID: Result<CKShareParticipant, any Error>], any Error>) -> Void) {
        _ck9Participantes(userRecordIDs.map { CKUserIdentityLookupInfo(userRecordID: $0) }, { $0.userRecordID }, completionHandler)
    }
    public func shareParticipants(forEmailAddresses emails: [String]) async throws -> [String: Result<CKShareParticipant, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetchShareParticipants(forEmailAddresses: emails) { c.resume(with: $0) } }
    }
    public func shareParticipants(forPhoneNumbers phoneNumbers: [String]) async throws -> [String: Result<CKShareParticipant, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetchShareParticipants(forPhoneNumbers: phoneNumbers) { c.resume(with: $0) } }
    }
    public func shareParticipants(forUserRecordIDs userRecordIDs: [CKRecordID]) async throws -> [CKRecordID: Result<CKShareParticipant, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetchShareParticipants(forUserRecordIDs: userRecordIDs) { c.resume(with: $0) } }
    }
    public func shareParticipants(for lookupInfos: [CKUserIdentityLookupInfo]) async throws -> [CKUserIdentityLookupInfo: Result<CKShareParticipant, any Error>] {
        return try await withCheckedThrowingContinuation { c in
            self._ck9Participantes(lookupInfos, { $0 }) { c.resume(with: $0) }
        }
    }

    // compartilhamentos: CKFetchShareMetadataOperation e CKAcceptSharesOperation
    @preconcurrency public func fetchShareMetadatas(for urls: [URL], completionHandler: @escaping @Sendable (Result<[URL: Result<CKShareMetadata, any Error>], any Error>) -> Void) {
        let op = CKFetchShareMetadataOperation(share: urls.map { $0 as NSURL }._bridgeToObjectiveC())
        var achados: [URL: Result<CKShareMetadata, Error>] = [:]
        op.perShareMetadataResultBlock = { url, r in achados[url] = r }
        op.fetchShareMetadataResultBlock = { r in
            switch r {
            case .success: completionHandler(.success(achados))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    public func shareMetadatas(for urls: [URL]) async throws -> [URL: Result<CKShareMetadata, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetchShareMetadatas(for: urls) { c.resume(with: $0) } }
    }
    @preconcurrency public func accept(_ metadatas: [CKShareMetadata], completionHandler: @escaping @Sendable (Result<[CKShareMetadata: Result<CKShare, any Error>], any Error>) -> Void) {
        let op = CKAcceptSharesOperation(shareMetadatas: metadatas._bridgeToObjectiveC())
        var aceitos: [CKShareMetadata: Result<CKShare, Error>] = [:]
        op.perShareResultBlock = { m, r in aceitos[m] = r }
        op.acceptSharesResultBlock = { r in
            switch r {
            case .success: completionHandler(.success(aceitos))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    public func accept(_ metadatas: [CKShareMetadata]) async throws -> [CKShareMetadata: Result<CKShare, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.accept(metadatas) { c.resume(with: $0) } }
    }
    /// pedir acesso a um compartilhamento é um pedido ao servidor do iCloud, em nome da conta do usuário; sem conta
    /// no mOS o pedido inteiro falha com CKError.notAuthenticated, como no macOS sem iCloud
    public func requestShareAccess(for urls: [URL]) async throws -> [URL: Result<Void, any Error>] {
        throw CKError(.notAuthenticated)
    }
}

// ---------------------------------------------------------------- banco
@nonobjc extension CKDatabase {
    @preconcurrency public func fetch(withSubscriptionID subscriptionID: String, completionHandler: @escaping @Sendable (CKSubscription?, (any Error)?) -> Void) {
        fetchSubscription(withID: subscriptionID as NSString) { s, e in completionHandler(s, e) }
    }
    @preconcurrency public func delete(withSubscriptionID subscriptionID: String, completionHandler: @escaping @Sendable (String?, (any Error)?) -> Void) {
        deleteSubscription(withID: subscriptionID as NSString) { s, e in completionHandler(s.map { $0 as String }, e) }
    }
    public func deleteSubscription(withID subscriptionID: String) async throws -> String {
        return try await withCheckedThrowingContinuation { c in
            self.delete(withSubscriptionID: subscriptionID) { s, e in
                if let id = s, e == nil { c.resume(returning: id) } else { c.resume(throwing: _ck9Falha(e)) }
            }
        }
    }

    /// Sem servidor não há configuração de rede a aplicar: o corpo roda com este banco.
    public func configuredWith<R>(configuration: CKOperationConfiguration? = nil, group: CKOperationGroup? = nil,
                                  body: (_ configuredDatabase: CKDatabase) throws -> R) rethrows -> R {
        return try body(self)
    }
    @preconcurrency public func configuredWith<R>(configuration: CKOperationConfiguration? = nil, group: CKOperationGroup? = nil,
                                                  body: @Sendable (_ configuredDatabase: CKDatabase) async throws -> R) async rethrows -> R {
        return try await body(self)
    }

    // registros
    @preconcurrency public func fetch(withRecordIDs recordIDs: [CKRecordID], desiredKeys: [String]? = nil,
                                      completionHandler: @escaping @Sendable (Result<[CKRecordID: Result<CKRecord, any Error>], any Error>) -> Void) {
        let op = CKFetchRecordsOperation(recordIDs: recordIDs._bridgeToObjectiveC())
        op.desiredKeys = desiredKeys
        var achados: [CKRecordID: Result<CKRecord, Error>] = [:]
        op.perRecordResultBlock = { id, r in achados[id] = r }
        op.fetchRecordsResultBlock = { r in
            switch r {
            case .success: completionHandler(.success(achados))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    @preconcurrency public func modifyRecords(saving recordsToSave: [CKRecord], deleting recordIDsToDelete: [CKRecordID],
                                              savePolicy: CKRecordSavePolicy = .ifServerRecordUnchanged, atomically: Bool = true,
                                              completionHandler: @escaping @Sendable (Result<(saveResults: [CKRecordID: Result<CKRecord, any Error>], deleteResults: [CKRecordID: Result<Void, any Error>]), any Error>) -> Void) {
        let op = CKModifyRecordsOperation(recordsToSave: recordsToSave, recordIDsToDelete: recordIDsToDelete)
        op.savePolicy = savePolicy
        op.atomic = atomically
        var salvos: [CKRecordID: Result<CKRecord, Error>] = [:]
        var apagados: [CKRecordID: Result<Void, Error>] = [:]
        op.perRecordSaveBlock = { id, r in salvos[id] = r }
        op.perRecordDeleteBlock = { id, r in apagados[id] = r }
        op.modifyRecordsResultBlock = { r in
            switch r {
            case .success: completionHandler(.success((saveResults: salvos, deleteResults: apagados)))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }

    // consultas: CKQueryOperation; o cursor de volta continua a mesma consulta
    private func _ck9Consulta(_ op: CKQueryOperation, _ desiredKeys: [String]?, _ resultsLimit: Int,
                              _ fim: @escaping (Result<(matchResults: [(CKRecordID, Result<CKRecord, Error>)], queryCursor: CKQueryCursor?), Error>) -> Void) {
        op.desiredKeys = desiredKeys
        op.resultsLimit = resultsLimit
        var achados: [(CKRecordID, Result<CKRecord, Error>)] = []
        op.recordMatchedBlock = { id, r in achados.append((id, r)) }
        op.queryResultBlock = { r in
            switch r {
            case .success(let cursor): fim(.success((matchResults: achados, queryCursor: cursor)))
            case .failure(let e): fim(.failure(e))
            }
        }
        add(op)
    }
    @preconcurrency public func fetch(withQuery query: CKQuery, inZoneWith zoneID: CKRecordZoneID? = nil, desiredKeys: [String]? = nil,
                                      resultsLimit: Int = Int(CKQueryOperationMaximumResults),
                                      completionHandler: @escaping @Sendable (Result<(matchResults: [(CKRecordID, Result<CKRecord, any Error>)], queryCursor: CKQueryCursor?), any Error>) -> Void) {
        let op = CKQueryOperation(query: query)
        op.zoneID = zoneID
        _ck9Consulta(op, desiredKeys, resultsLimit, completionHandler)
    }
    @preconcurrency public func fetch(withCursor queryCursor: CKQueryCursor, desiredKeys: [String]? = nil,
                                      resultsLimit: Int = Int(CKQueryOperationMaximumResults),
                                      completionHandler: @escaping @Sendable (Result<(matchResults: [(CKRecordID, Result<CKRecord, any Error>)], queryCursor: CKQueryCursor?), any Error>) -> Void) {
        _ck9Consulta(CKQueryOperation(cursor: queryCursor), desiredKeys, resultsLimit, completionHandler)
    }
    public func records(matching query: CKQuery, inZoneWith zoneID: CKRecordZoneID? = nil, desiredKeys: [String]? = nil,
                        resultsLimit: Int = Int(CKQueryOperationMaximumResults)) async throws
        -> (matchResults: [(CKRecordID, Result<CKRecord, any Error>)], queryCursor: CKQueryCursor?) {
        return try await withCheckedThrowingContinuation { c in
            self.fetch(withQuery: query, inZoneWith: zoneID, desiredKeys: desiredKeys, resultsLimit: resultsLimit) { c.resume(with: $0) }
        }
    }
    public func records(continuingMatchFrom queryCursor: CKQueryCursor, desiredKeys: [String]? = nil,
                        resultsLimit: Int = Int(CKQueryOperationMaximumResults)) async throws
        -> (matchResults: [(CKRecordID, Result<CKRecord, any Error>)], queryCursor: CKQueryCursor?) {
        return try await withCheckedThrowingContinuation { c in
            self.fetch(withCursor: queryCursor, desiredKeys: desiredKeys, resultsLimit: resultsLimit) { c.resume(with: $0) }
        }
    }
    /// a forma antiga (macOS 12, já obsoleta): o performQuery:inZoneWithID: do banco
    @_disfavoredOverload public func records(matching query: CKQuery, inZoneWith zoneID: CKRecordZoneID?) async throws -> [CKRecord] {
        return try await withCheckedThrowingContinuation { c in
            self.perform(query, inZoneWith: zoneID) { recs, e in
                if let e = e { c.resume(throwing: e) } else { c.resume(returning: (recs as? [CKRecord]) ?? []) }
            }
        }
    }

    // zonas
    @preconcurrency public func fetch(withRecordZoneIDs zoneIDs: [CKRecordZoneID],
                                      completionHandler: @escaping @Sendable (Result<[CKRecordZoneID: Result<CKRecordZone, any Error>], any Error>) -> Void) {
        let op = CKFetchRecordZonesOperation(recordZoneIDs: zoneIDs._bridgeToObjectiveC())
        var achadas: [CKRecordZoneID: Result<CKRecordZone, Error>] = [:]
        op.perRecordZoneResultBlock = { id, r in achadas[id] = r }
        op.fetchRecordZonesResultBlock = { r in
            switch r {
            case .success: completionHandler(.success(achadas))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    public func recordZones(for ids: [CKRecordZoneID]) async throws -> [CKRecordZoneID: Result<CKRecordZone, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetch(withRecordZoneIDs: ids) { c.resume(with: $0) } }
    }
    @preconcurrency public func modifyRecordZones(saving recordZonesToSave: [CKRecordZone], deleting recordZoneIDsToDelete: [CKRecordZoneID],
                                                  completionHandler: @escaping @Sendable (Result<(saveResults: [CKRecordZoneID: Result<CKRecordZone, any Error>], deleteResults: [CKRecordZoneID: Result<Void, any Error>]), any Error>) -> Void) {
        let op = CKModifyRecordZonesOperation(recordZonesToSave: recordZonesToSave, recordZoneIDsToDelete: recordZoneIDsToDelete)
        var salvas: [CKRecordZoneID: Result<CKRecordZone, Error>] = [:]
        var apagadas: [CKRecordZoneID: Result<Void, Error>] = [:]
        op.perRecordZoneSaveBlock = { id, r in salvas[id] = r }
        op.perRecordZoneDeleteBlock = { id, r in apagadas[id] = r }
        op.modifyRecordZonesResultBlock = { r in
            switch r {
            case .success: completionHandler(.success((saveResults: salvas, deleteResults: apagadas)))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }

    // assinaturas: CKFetchSubscriptionsOperation e CKModifySubscriptionsOperation
    @preconcurrency public func fetch(withSubscriptionIDs subscriptionIDs: [String],
                                      completionHandler: @escaping @Sendable (Result<[String: Result<CKSubscription, any Error>], any Error>) -> Void) {
        let op = CKFetchSubscriptionsOperation(subscriptionIDs: subscriptionIDs)
        var achadas: [String: Result<CKSubscription, Error>] = [:]
        op.perSubscriptionResultBlock = { id, r in achadas[id] = r }
        op.fetchSubscriptionsResultBlock = { r in
            switch r {
            case .success: completionHandler(.success(achadas))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    public func subscriptions(for ids: [String]) async throws -> [String: Result<CKSubscription, any Error>] {
        return try await withCheckedThrowingContinuation { c in self.fetch(withSubscriptionIDs: ids) { c.resume(with: $0) } }
    }
    @preconcurrency public func modifySubscriptions(saving subscriptionsToSave: [CKSubscription], deleting subscriptionIDsToDelete: [String],
                                                    completionHandler: @escaping @Sendable (Result<(saveResults: [String: Result<CKSubscription, any Error>], deleteResults: [String: Result<Void, any Error>]), any Error>) -> Void) {
        let op = CKModifySubscriptionsOperation(subscriptionsToSave: subscriptionsToSave, subscriptionIDsToDelete: subscriptionIDsToDelete)
        var salvas: [String: Result<CKSubscription, Error>] = [:]
        var apagadas: [String: Result<Void, Error>] = [:]
        op.perSubscriptionSaveBlock = { id, r in salvas[id] = r }
        op.perSubscriptionDeleteBlock = { id, r in apagadas[id] = r }
        op.modifySubscriptionsResultBlock = { r in
            switch r {
            case .success: completionHandler(.success((saveResults: salvas, deleteResults: apagadas)))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }

    // mudanças: CKFetchDatabaseChangesOperation e CKFetchRecordZoneChangesOperation
    @preconcurrency public func fetchDatabaseChanges(since changeToken: CKServerChangeToken?, resultsLimit: Int? = nil,
                                                     completionHandler: @escaping @Sendable (Result<(modifications: [CKDatabase.DatabaseChange.Modification], deletions: [CKDatabase.DatabaseChange.Deletion], changeToken: CKServerChangeToken, moreComing: Bool), any Error>) -> Void) {
        let op = CKFetchDatabaseChangesOperation(previousServerChangeToken: changeToken)
        if let l = resultsLimit { op.resultsLimit = l }
        var mods: [DatabaseChange.Modification] = []
        var dels: [DatabaseChange.Deletion] = []
        op.recordZoneWithIDChangedBlock = { id in mods.append(DatabaseChange.Modification(zoneID: id)) }
        op.recordZoneWithIDWasDeletedBlock = { id in dels.append(DatabaseChange.Deletion(zoneID: id, reason: .deleted)) }
        op.recordZoneWithIDWasPurgedBlock = { id in dels.append(DatabaseChange.Deletion(zoneID: id, reason: .purged)) }
        op.fetchDatabaseChangesResultBlock = { r in
            switch r {
            case .success(let z):
                completionHandler(.success((modifications: mods, deletions: dels, changeToken: z.serverChangeToken, moreComing: z.moreComing)))
            case .failure(let e): completionHandler(.failure(e))
            }
        }
        add(op)
    }
    public func databaseChanges(since changeToken: CKServerChangeToken?, resultsLimit: Int? = nil) async throws
        -> (modifications: [CKDatabase.DatabaseChange.Modification], deletions: [CKDatabase.DatabaseChange.Deletion], changeToken: CKServerChangeToken, moreComing: Bool) {
        return try await withCheckedThrowingContinuation { c in
            self.fetchDatabaseChanges(since: changeToken, resultsLimit: resultsLimit) { c.resume(with: $0) }
        }
    }
    @preconcurrency public func fetchRecordZoneChanges(inZoneWith zoneID: CKRecordZoneID, since changeToken: CKServerChangeToken?,
                                                       desiredKeys: [String]? = nil, resultsLimit: Int? = nil,
                                                       completionHandler: @escaping @Sendable (Result<(modificationResultsByID: [CKRecordID: Result<CKDatabase.RecordZoneChange.Modification, any Error>], deletions: [CKDatabase.RecordZoneChange.Deletion], changeToken: CKServerChangeToken, moreComing: Bool), any Error>) -> Void) {
        let cfg = CKFetchRecordZoneChangesConfiguration(previousServerChangeToken: changeToken, resultsLimit: resultsLimit, desiredKeys: desiredKeys)
        let op = CKFetchRecordZoneChangesOperation(recordZoneIDs: [zoneID], configurationsByRecordZoneID: [zoneID: cfg])
        var mods: [CKRecordID: Result<RecordZoneChange.Modification, Error>] = [:]
        var dels: [RecordZoneChange.Deletion] = []
        var daZona: Result<(serverChangeToken: CKServerChangeToken, clientChangeTokenData: Data?, moreComing: Bool), Error>?
        op.recordWasChangedBlock = { id, r in mods[id] = r.map { RecordZoneChange.Modification(record: $0) } }
        op.recordWithIDWasDeletedBlock = { id, tipo in dels.append(RecordZoneChange.Deletion(recordID: id, recordType: tipo)) }
        op.recordZoneFetchResultBlock = { _, r in daZona = r }
        op.fetchRecordZoneChangesResultBlock = { r in
            switch (r, daZona) {
            case (.failure(let e), _): completionHandler(.failure(e))
            case (.success, .some(.failure(let e))): completionHandler(.failure(e))
            case (.success, .some(.success(let z))):
                completionHandler(.success((modificationResultsByID: mods, deletions: dels, changeToken: z.serverChangeToken, moreComing: z.moreComing)))
            case (.success, .none): completionHandler(.failure(CKError(.internalError)))
            }
        }
        add(op)
    }
}

extension CKDatabase.DatabaseChange.Deletion {
    public enum Reason: Sendable, Equatable, Hashable {
        case deleted
        case purged
        case encryptedDataReset
    }
    /// forma antiga de Reason.purged
    public var purged: Bool { return reason == .purged }
}

// ---------------------------------------------------------------- operações: blocos com Result
extension CKAcceptSharesOperation {
    public var perShareResultBlock: ((_ metadata: CKShareMetadata, _ metadataResult: Result<CKShare, any Error>) -> Void)? {
        get { return _ck9Ler("perShareResultBlock", ((CKShareMetadata, Result<CKShare, Error>) -> Void).self) }
        set {
            _ck9Gravar("perShareResultBlock", newValue)
            guard let b = newValue else { perShareCompletionBlock = nil; return }
            perShareCompletionBlock = { m, share, e in
                if let s = share, e == nil { b(m, .success(s)) } else { b(m, .failure(_ck9Falha(e))) }
            }
        }
    }
    public var acceptSharesResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("acceptSharesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("acceptSharesResultBlock", newValue)
            guard let b = newValue else { acceptSharesCompletionBlock = nil; return }
            acceptSharesCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

extension CKDiscoverAllUserIdentitiesOperation {
    public var discoverAllUserIdentitiesResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("discoverAllUserIdentitiesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("discoverAllUserIdentitiesResultBlock", newValue)
            guard let b = newValue else { discoverAllUserIdentitiesCompletionBlock = nil; return }
            discoverAllUserIdentitiesCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

extension CKDiscoverUserIdentitiesOperation {
    public var discoverUserIdentitiesResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("discoverUserIdentitiesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("discoverUserIdentitiesResultBlock", newValue)
            guard let b = newValue else { discoverUserIdentitiesCompletionBlock = nil; return }
            discoverUserIdentitiesCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

extension CKFetchRecordZonesOperation {
    public var perRecordZoneResultBlock: ((_ recordZoneID: CKRecordZoneID, _ recordZoneResult: Result<CKRecordZone, any Error>) -> Void)? {
        get { return _ck9Ler("perRecordZoneResultBlock", ((CKRecordZoneID, Result<CKRecordZone, Error>) -> Void).self) }
        set {
            _ck9Gravar("perRecordZoneResultBlock", newValue)
            guard let b = newValue else { perRecordZoneCompletionBlock = nil; return }
            perRecordZoneCompletionBlock = { id, zona, e in
                if let z = zona, e == nil { b(id, .success(z)) } else { b(id, .failure(_ck9Falha(e))) }
            }
        }
    }
    public var fetchRecordZonesResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("fetchRecordZonesResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("fetchRecordZonesResultBlock", newValue)
            guard let b = newValue else { fetchRecordZonesCompletionBlock = nil; return }
            fetchRecordZonesCompletionBlock = { _, e in b(_ck9Fim(e)) }
        }
    }
}

extension CKFetchShareMetadataOperation {
    public var rootRecordDesiredKeys: [String]? {
        get { return _ck9Strings(__rootRecordDesiredKeys) }
        set { __rootRecordDesiredKeys = _ck9NSArray(newValue) }
    }
    public var fetchShareMetadataResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("fetchShareMetadataResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("fetchShareMetadataResultBlock", newValue)
            guard let b = newValue else { fetchShareMetadataCompletionBlock = nil; return }
            fetchShareMetadataCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

extension CKFetchShareParticipantsOperation {
    /// o bloco ObjC entrega só o participante: a chave de busca é a lookupInfo da identidade dele
    public var perShareParticipantResultBlock: ((_ lookupInfo: CKUserIdentityLookupInfo, _ shareParticipantResult: Result<CKShareParticipant, any Error>) -> Void)? {
        get { return _ck9Ler("perShareParticipantResultBlock", ((CKUserIdentityLookupInfo, Result<CKShareParticipant, Error>) -> Void).self) }
        set {
            _ck9Gravar("perShareParticipantResultBlock", newValue)
            guard let b = newValue else { shareParticipantFetchedBlock = nil; return }
            shareParticipantFetchedBlock = { p in if let info = p.userIdentity.lookupInfo { b(info, .success(p)) } }
        }
    }
    public var fetchShareParticipantsResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("fetchShareParticipantsResultBlock", ((Result<Void, Error>) -> Void).self) }
        set {
            _ck9Gravar("fetchShareParticipantsResultBlock", newValue)
            guard let b = newValue else { fetchShareParticipantsCompletionBlock = nil; return }
            fetchShareParticipantsCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

extension CKFetchSubscriptionsOperation {
    /// seletor próprio do mOS (o initWithSubscriptionIDs: do header recebe NSArray); o objeto é o mesmo
    @objc(initMOSWithSubscriptionIDs:)
    public convenience init(subscriptionIDs: [String]) {
        self.init(subscriptionIDs: subscriptionIDs._bridgeToObjectiveC())
    }
    public var subscriptionIDs: [String]? {
        get { return _ck9Strings(__subscriptionIDs) }
        set { __subscriptionIDs = _ck9NSArray(newValue) }
    }
    // o bloco de conclusão ObjC é um só: entrega o dicionário ao bloco antigo, cada assinatura ao bloco por item e o
    // erro ao bloco de Result
    private func _ck9Ligar() {
        let antigo = _ck9Ler("fetchSubscriptionCompletionBlock", (([String: CKSubscription]?, Error?) -> Void).self)
        let porItem = _ck9Ler("perSubscriptionResultBlock", ((String, Result<CKSubscription, Error>) -> Void).self)
        let geral = _ck9Ler("fetchSubscriptionsResultBlock", ((Result<Void, Error>) -> Void).self)
        if antigo == nil && porItem == nil && geral == nil { __fetchSubscriptionCompletionBlock = nil; return }
        __fetchSubscriptionCompletionBlock = { d, e in
            let porID = d.flatMap { $0 as? [String: CKSubscription] }
            if let b = porItem, let todas = porID { for (id, s) in todas { b(id, .success(s)) } }
            antigo?(porID, e)
            geral?(_ck9Fim(e))
        }
    }
    public var fetchSubscriptionCompletionBlock: ((_ subscriptionsBySubscriptionID: [String: CKSubscription]?, _ operationError: (any Error)?) -> Void)? {
        get { return _ck9Ler("fetchSubscriptionCompletionBlock", (([String: CKSubscription]?, Error?) -> Void).self) }
        set { _ck9Gravar("fetchSubscriptionCompletionBlock", newValue); _ck9Ligar() }
    }
    public var perSubscriptionResultBlock: ((_ subscriptionID: String, _ subscriptionResult: Result<CKSubscription, any Error>) -> Void)? {
        get { return _ck9Ler("perSubscriptionResultBlock", ((String, Result<CKSubscription, Error>) -> Void).self) }
        set { _ck9Gravar("perSubscriptionResultBlock", newValue); _ck9Ligar() }
    }
    public var fetchSubscriptionsResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("fetchSubscriptionsResultBlock", ((Result<Void, Error>) -> Void).self) }
        set { _ck9Gravar("fetchSubscriptionsResultBlock", newValue); _ck9Ligar() }
    }
}

extension CKModifySubscriptionsOperation {
    @objc(initMOSWithSubscriptionsToSave:subscriptionIDsToDelete:)
    public convenience init(subscriptionsToSave: [CKSubscription]? = nil, subscriptionIDsToDelete: [String]? = nil) {
        self.init(subscriptionsToSave: subscriptionsToSave.map { $0._bridgeToObjectiveC() }, subscriptionIDsToDelete: _ck9NSArray(subscriptionIDsToDelete))
    }
    public var subscriptionIDsToDelete: [String]? {
        get { return _ck9Strings(__subscriptionIDsToDelete) }
        set { __subscriptionIDsToDelete = _ck9NSArray(newValue) }
    }
    // um bloco de conclusão ObjC para os quatro blocos Swift (como em CKFetchSubscriptionsOperation)
    private func _ck9Ligar() {
        let antigo = _ck9Ler("modifySubscriptionsCompletionBlock", (([CKSubscription]?, [String]?, Error?) -> Void).self)
        let salvou = _ck9Ler("perSubscriptionSaveBlock", ((String, Result<CKSubscription, Error>) -> Void).self)
        let apagou = _ck9Ler("perSubscriptionDeleteBlock", ((String, Result<Void, Error>) -> Void).self)
        let geral = _ck9Ler("modifySubscriptionsResultBlock", ((Result<Void, Error>) -> Void).self)
        if antigo == nil && salvou == nil && apagou == nil && geral == nil { __modifySubscriptionsCompletionBlock = nil; return }
        __modifySubscriptionsCompletionBlock = { s, d, e in
            let salvas = s.flatMap { $0 as? [CKSubscription] }
            let apagadas = _ck9Strings(d)
            if let b = salvou, let todas = salvas { for sub in todas { b(sub.subscriptionID, .success(sub)) } }
            if let b = apagou, let ids = apagadas { for id in ids { b(id, .success(())) } }
            antigo?(salvas, apagadas, e)
            geral?(_ck9Fim(e))
        }
    }
    public var modifySubscriptionsCompletionBlock: ((_ savedSubscriptions: [CKSubscription]?, _ deletedSubscriptionIDs: [String]?, _ operationError: (any Error)?) -> Void)? {
        get { return _ck9Ler("modifySubscriptionsCompletionBlock", (([CKSubscription]?, [String]?, Error?) -> Void).self) }
        set { _ck9Gravar("modifySubscriptionsCompletionBlock", newValue); _ck9Ligar() }
    }
    public var perSubscriptionSaveBlock: ((_ subscriptionID: String, _ saveResult: Result<CKSubscription, any Error>) -> Void)? {
        get { return _ck9Ler("perSubscriptionSaveBlock", ((String, Result<CKSubscription, Error>) -> Void).self) }
        set { _ck9Gravar("perSubscriptionSaveBlock", newValue); _ck9Ligar() }
    }
    public var perSubscriptionDeleteBlock: ((_ subscriptionID: String, _ deleteResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("perSubscriptionDeleteBlock", ((String, Result<Void, Error>) -> Void).self) }
        set { _ck9Gravar("perSubscriptionDeleteBlock", newValue); _ck9Ligar() }
    }
    public var modifySubscriptionsResultBlock: ((_ operationResult: Result<Void, any Error>) -> Void)? {
        get { return _ck9Ler("modifySubscriptionsResultBlock", ((Result<Void, Error>) -> Void).self) }
        set { _ck9Gravar("modifySubscriptionsResultBlock", newValue); _ck9Ligar() }
    }
}

/// a classe vem do libSystem (classes_sdk_tab.inc): os blocos Swift ficam sobre os blocos ObjC dela
@nonobjc extension CKShareRequestAccessOperation {
    public var perShareAccessRequestResultBlock: ((URL, Result<Void, any Error>) -> Void)? {
        get {
            guard let b = perShareAccessRequestCompletionBlock else { return nil }
            return { url, r in
                switch r {
                case .success: b(url as NSURL, nil)
                case .failure(let e): b(url as NSURL, e as NSError)
                }
            }
        }
        set {
            guard let b = newValue else { perShareAccessRequestCompletionBlock = nil; return }
            perShareAccessRequestCompletionBlock = { url, e in b(url as URL, _ck9Fim(e)) }
        }
    }
    public var shareAccessRequestResultBlock: ((Result<Void, any Error>) -> Void)? {
        get {
            guard let b = shareRequestAccessCompletionBlock else { return nil }
            return { r in
                switch r {
                case .success: b(nil)
                case .failure(let e): b(e as NSError)
                }
            }
        }
        set {
            guard let b = newValue else { shareRequestAccessCompletionBlock = nil; return }
            shareRequestAccessCompletionBlock = { e in b(_ck9Fim(e)) }
        }
    }
}

@nonobjc extension CKSystemSharingUIObserver {
    @preconcurrency public var systemSharingUIDidSaveShareBlock: (@Sendable (_ recordID: CKRecordID, _ saveResult: Result<CKShare, any Error>) -> Void)? {
        get {
            guard let b = __systemSharingUIDidSaveShareBlock else { return nil }
            return { id, r in
                switch r {
                case .success(let s): b(id, s, nil)
                case .failure(let e): b(id, nil, e as NSError)
                }
            }
        }
        set {
            guard let b = newValue else { __systemSharingUIDidSaveShareBlock = nil; return }
            __systemSharingUIDidSaveShareBlock = { id, share, e in
                if let s = share, e == nil { b(id, .success(s)) } else { b(id, .failure(_ck9Falha(e))) }
            }
        }
    }
    @preconcurrency public var systemSharingUIDidStopSharingBlock: (@Sendable (_ recordID: CKRecordID, _ deleteResult: Result<Void, any Error>) -> Void)? {
        get {
            guard let b = __systemSharingUIDidStopSharingBlock else { return nil }
            return { id, r in
                switch r {
                case .success: b(id, nil)
                case .failure(let e): b(id, e as NSError)
                }
            }
        }
        set {
            guard let b = newValue else { __systemSharingUIDidStopSharingBlock = nil; return }
            __systemSharingUIDidStopSharingBlock = { id, e in b(id, _ck9Fim(e)) }
        }
    }
}

// ---------------------------------------------------------------- propriedades com String/[String]
@nonobjc extension CKOperation {
    public var operationID: String { return __operationID as String }
}

@nonobjc extension CKQuery {
    public var recordType: String { return __recordType as String }
}

@nonobjc extension CKQueryOperation {
    public var desiredKeys: [String]? {
        get { return _ck9Strings(__desiredKeys) }
        set { __desiredKeys = _ck9NSArray(newValue) }
    }
}

@nonobjc extension CKFetchRecordZoneChangesConfiguration {
    public var desiredKeys: [String]? {
        get { return _ck9Strings(__desiredKeys) }
        set { __desiredKeys = _ck9NSArray(newValue) }
    }
}

@nonobjc extension CKSubscription {
    public var subscriptionID: String { return __subscriptionID as String }
}

extension CKQuerySubscription {
    @objc(initMOSWithRecordType:predicate:subscriptionID:options:)
    public convenience init(recordType: String, predicate: NSPredicate, subscriptionID: String, options querySubscriptionOptions: CKQuerySubscriptionOptions = []) {
        self.init(recordType: recordType as NSString, predicate: predicate, subscriptionID: subscriptionID as NSString, options: querySubscriptionOptions)
    }
    @nonobjc public var recordType: String? { return (__recordType as NSString?).map { $0 as String } }
}

@nonobjc extension CKRecordZoneSubscription {
    public var recordType: String? {
        get { return __recordType.map { $0 as String } }
        set { __recordType = newValue.map { $0 as NSString } }
    }
}

extension CKNotificationInfo {
    @nonobjc public var alertLocalizationArgs: [String]? {
        get { return _ck9Strings(__alertLocalizationArgs) }
        set { __alertLocalizationArgs = _ck9NSArray(newValue) }
    }
    @nonobjc public var titleLocalizationArgs: [String]? {
        get { return _ck9Strings(__titleLocalizationArgs) }
        set { __titleLocalizationArgs = _ck9NSArray(newValue) }
    }
    @nonobjc public var subtitleLocalizationArgs: [String]? {
        get { return _ck9Strings(__subtitleLocalizationArgs) }
        set { __subtitleLocalizationArgs = _ck9NSArray(newValue) }
    }
    @nonobjc public var desiredKeys: [String]? {
        get { return _ck9Strings(__desiredKeys) }
        set { __desiredKeys = _ck9NSArray(newValue) }
    }
    /// listas vazias ficam nil, como no macOS (o padrão dos argumentos é [])
    @objc(initMOSWithAlertBody:alertLocalizationKey:alertLocalizationArgs:title:titleLocalizationKey:titleLocalizationArgs:subtitle:subtitleLocalizationKey:subtitleLocalizationArgs:alertActionLocalizationKey:alertLaunchImage:soundName:desiredKeys:shouldBadge:shouldSendContentAvailable:shouldSendMutableContent:category:collapseIDKey:)
    public convenience init(alertBody: String? = nil, alertLocalizationKey: String? = nil, alertLocalizationArgs: [String] = [],
                            title: String? = nil, titleLocalizationKey: String? = nil, titleLocalizationArgs: [String] = [],
                            subtitle: String? = nil, subtitleLocalizationKey: String? = nil, subtitleLocalizationArgs: [String] = [],
                            alertActionLocalizationKey: String? = nil, alertLaunchImage: String? = nil, soundName: String? = nil,
                            desiredKeys: [String] = [], shouldBadge: Bool = false, shouldSendContentAvailable: Bool = false,
                            shouldSendMutableContent: Bool = false, category: String? = nil, collapseIDKey: String? = nil) {
        self.init()
        self.alertBody = alertBody.map { $0 as NSString }
        self.alertLocalizationKey = alertLocalizationKey.map { $0 as NSString }
        self.alertLocalizationArgs = alertLocalizationArgs.isEmpty ? nil : alertLocalizationArgs
        self.title = title.map { $0 as NSString }
        self.titleLocalizationKey = titleLocalizationKey.map { $0 as NSString }
        self.titleLocalizationArgs = titleLocalizationArgs.isEmpty ? nil : titleLocalizationArgs
        self.subtitle = subtitle.map { $0 as NSString }
        self.subtitleLocalizationKey = subtitleLocalizationKey.map { $0 as NSString }
        self.subtitleLocalizationArgs = subtitleLocalizationArgs.isEmpty ? nil : subtitleLocalizationArgs
        self.alertActionLocalizationKey = alertActionLocalizationKey.map { $0 as NSString }
        self.alertLaunchImage = alertLaunchImage.map { $0 as NSString }
        self.soundName = soundName.map { $0 as NSString }
        self.desiredKeys = desiredKeys.isEmpty ? nil : desiredKeys
        self.shouldBadge = shouldBadge
        self.shouldSendContentAvailable = shouldSendContentAvailable
        self.shouldSendMutableContent = shouldSendMutableContent
        self.category = category.map { $0 as NSString }
        self.collapseIDKey = collapseIDKey.map { $0 as NSString }
    }
}

@nonobjc extension CKShareParticipant {
    public var participantID: String { return __participantID as String }
}

@nonobjc extension CKShare {
    /// a URL de uso único é gerada pelo servidor do iCloud para um participante de um compartilhamento já salvo lá;
    /// no mOS nenhum compartilhamento chega ao servidor (url é sempre nil), então não há URL para nenhum participante
    public func oneTimeURL(for participantID: String) -> URL? {
        guard let base = self.url, participants.contains(where: { ($0 as? CKShareParticipant)?.participantID == participantID }) else {
            return nil
        }
        return base as URL
    }
}

// ---------------------------------------------------------------- registro: chaves, valores e sequência
public struct CKRecordKeyValueIterator: IteratorProtocol {
    private let registro: CKRecord
    private var chaves: IndexingIterator<[String]>
    init(_ r: CKRecord) {
        registro = r
        chaves = r.allKeys().makeIterator()
    }
    /// pula as chaves sem valor (removidas depois de o iterador começar)
    public mutating func next() -> (String, CKRecordValueProtocol)? {
        while let k = chaves.next() {
            if let v = registro.object(forKey: k as NSString) as? CKRecordValueProtocol { return (k, v) }
        }
        return nil
    }
}

extension CKRecord: Sequence {
    public typealias Element = (String, CKRecordValueProtocol)
    public typealias Iterator = CKRecordKeyValueIterator
    public func makeIterator() -> CKRecordKeyValueIterator { return CKRecordKeyValueIterator(self) }
}

@nonobjc extension CKRecord {
    public func object(forKey key: String) -> __CKRecordObjCValue? {
        return object(forKey: key as NSString) as? __CKRecordObjCValue
    }
    public func setObject(_ object: __CKRecordObjCValue?, forKey key: String) {
        setObject(object, forKey: key as NSString)
    }
    public func changedKeys() -> [String] { return (__changedKeys() as? [String]) ?? [] }
}

extension CKRecord {
    @available(*, deprecated, message: "Use init(recordType:recordID:) + CKRecord.ID(zoneID:) instead")
    @objc(initMOSWithRecordType:zoneID:)
    public convenience init(recordType: String, zoneID: CKRecordZoneID) {
        self.init(recordType: recordType as NSString, zoneID: zoneID)
    }
}

// ---------------------------------------------------------------- CKAsset exportado
extension CKAsset {
    /// identifica o arquivo de um CKAsset para outro processo; no mOS é o caminho do arquivo local do asset (sem iCloud
    /// não há asset no servidor), codificado como um valor único
    public struct ExportedAssetID: Codable, Sendable {
        let caminho: String
        public init(from decoder: any Decoder) throws {
            caminho = try decoder.singleValueContainer().decode(String.self)
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(caminho)
        }
    }
    public convenience init(importing exportedAssetID: ExportedAssetID) {
        self.init(fileURL: URL(fileURLWithPath: exportedAssetID.caminho) as NSURL)
    }
}
