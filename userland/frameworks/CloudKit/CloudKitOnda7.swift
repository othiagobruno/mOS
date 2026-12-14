// mOS — CloudKit, onda 7: o que faltava do CloudKit.swiftinterface do SDK em volta dos tipos de CloudKit.swift
// (mesmo módulo). Os nomes e as assinaturas são os da Apple, para os nomes mangled ($s8CloudKit…) saírem iguais;
// o código é do mOS.
//
// Sem conta do iCloud no mOS (CKAccountStatus.noAccount, operações com CKError.notAuthenticated, ver CloudKit.m e
// CloudKit.swift). Aqui só entra o que não depende do servidor:
//   - CKRecord.SystemFieldKey e CKShare.SystemFieldKey sobre as constantes de CloudKit_mos.h;
//   - Equatable/Hashable/CustomStringConvertible das mudanças de CKDatabase e dos tipos do CKSyncEngine;
//   - CKSyncEngine.SendChangesOptions.Scope.contains(_: CKRecord.ID).
// Fora daqui (pedem mexer nos tipos de CloudKit.swift, que são de outra onda): Configuration.subscriptionID (precisa
// de armazenamento novo), Configuration.delegate e os operationGroup das opções (o tipo declarado lá é outro:
// `weak var ... ?` e `CKOperationGroup?`, o mangled não bate), os setters/modify das mudanças (lá são `let`),
// DatabaseChange.Deletion.reason e Event.WillFetchChanges/DidFetchChanges.context (sem campo para guardar).

import Foundation

// ---------------------------------------------------------------- chaves de sistema
extension CKRecord {
    public enum SystemFieldKey {
        public static var recordID: String { CKRecordRecordIDKey as String }
        public static var creatorUserRecordID: String { CKRecordCreatorUserRecordIDKey as String }
        public static var creationDate: String { CKRecordCreationDateKey as String }
        public static var lastModifiedUserRecordID: String { CKRecordLastModifiedUserRecordIDKey as String }
        public static var modificationDate: String { CKRecordModificationDateKey as String }
        public static var parent: String { CKRecordParentKey as String }
        public static var share: String { CKRecordShareKey as String }
    }
}

extension CKShare {
    public enum SystemFieldKey {
        public static var title: String { CKShareTitleKey as String }
        public static var thumbnailImageData: String { CKShareThumbnailImageDataKey as String }
        public static var shareType: String { CKShareTypeKey as String }
    }
}

// ---------------------------------------------------------------- mudanças do banco
private func _ckZoneText(_ z: CKRecordZoneID) -> String { "\(z.zoneName as String):\(z.ownerName as String)" }
private func _ckRecordText(_ r: CKRecordID) -> String { "\(r.recordName as String)@\(_ckZoneText(r.zoneID))" }

extension CKDatabase.DatabaseChange.Modification: Hashable, CustomStringConvertible {
    public static func == (a: CKDatabase.DatabaseChange.Modification, b: CKDatabase.DatabaseChange.Modification) -> Bool {
        a.zoneID == b.zoneID
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(zoneID) }
    public var description: String { "<DatabaseChange.Modification zoneID=\(_ckZoneText(zoneID))>" }
}

extension CKDatabase.DatabaseChange.Deletion: Hashable, CustomStringConvertible {
    public static func == (a: CKDatabase.DatabaseChange.Deletion, b: CKDatabase.DatabaseChange.Deletion) -> Bool {
        a.zoneID == b.zoneID
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(zoneID) }
    public var description: String { "<DatabaseChange.Deletion zoneID=\(_ckZoneText(zoneID))>" }
}

extension CKDatabase.RecordZoneChange.Modification: Hashable, CustomStringConvertible {
    /// o mesmo objeto CKRecord, como no macOS (o registro é uma classe mutável)
    public static func == (a: CKDatabase.RecordZoneChange.Modification, b: CKDatabase.RecordZoneChange.Modification) -> Bool {
        a.record === b.record
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(record)) }
    public var description: String {
        "<RecordZoneChange.Modification recordID=\(_ckRecordText(record.recordID)) recordType=\(record.recordType as String)>"
    }
}

extension CKDatabase.RecordZoneChange.Deletion: Hashable, CustomStringConvertible {
    public static func == (a: CKDatabase.RecordZoneChange.Deletion, b: CKDatabase.RecordZoneChange.Deletion) -> Bool {
        a.recordID == b.recordID && a.recordType == b.recordType
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(recordID)
        hasher.combine(recordType)
    }
    public var description: String {
        "<RecordZoneChange.Deletion recordID=\(_ckRecordText(recordID)) recordType=\(recordType)>"
    }
}

// ---------------------------------------------------------------- CKSyncEngine
extension CKSyncEngine: CustomStringConvertible {
    public var description: String {
        "<CKSyncEngine database=\(database.databaseScope.rawValue) \(state.description)>"
    }
}

extension CKSyncEngine.Configuration: CustomStringConvertible {
    public var description: String {
        "<CKSyncEngine.Configuration database=\(database.databaseScope.rawValue) automaticallySync=\(automaticallySync) "
            + "stateSerialization=\(stateSerialization.map { $0.description } ?? "nil")>"
    }
}

extension CKSyncEngine.SyncReason: CustomStringConvertible {
    public var description: String {
        switch self {
        case .scheduled: return "scheduled"
        case .manual: return "manual"
        }
    }
}

extension CKSyncEngine.FetchChangesOptions.Scope: CustomStringConvertible {
    public var description: String {
        switch self {
        case .all: return "all"
        case .allExcluding(let z): return "allExcluding(\(z.map(_ckZoneText)))"
        case .zoneIDs(let z): return "zoneIDs(\(z.map(_ckZoneText)))"
        }
    }
}

extension CKSyncEngine.FetchChangesOptions: CustomStringConvertible {
    public var description: String {
        "<FetchChangesOptions scope=\(scope.description) prioritizedZoneIDs=\(prioritizedZoneIDs.map(_ckZoneText))>"
    }
}

extension CKSyncEngine.SendChangesOptions.Scope: CustomStringConvertible {
    /// o registro entra no escopo pela zona dele, ou pela lista de registros em .recordIDs
    public func contains(_ recordID: CKRecordID) -> Bool {
        switch self {
        case .all: return true
        case .zoneIDs(let z): return z.contains(recordID.zoneID)
        case .allExcluding(let z): return !z.contains(recordID.zoneID)
        case .recordIDs(let r): return r.contains(recordID)
        }
    }

    public var description: String {
        switch self {
        case .all: return "all"
        case .zoneIDs(let z): return "zoneIDs(\(z.map(_ckZoneText)))"
        case .allExcluding(let z): return "allExcluding(\(z.map(_ckZoneText)))"
        case .recordIDs(let r): return "recordIDs(\(r.map(_ckRecordText)))"
        }
    }
}

extension CKSyncEngine.SendChangesOptions: CustomStringConvertible {
    public var description: String { "<SendChangesOptions scope=\(scope.description)>" }
}

extension CKSyncEngine.FetchChangesContext: CustomStringConvertible {
    public var description: String { "<FetchChangesContext reason=\(reason.description) options=\(options.description)>" }
}

extension CKSyncEngine.SendChangesContext: CustomStringConvertible {
    public var description: String { "<SendChangesContext reason=\(reason.description) options=\(options.description)>" }
}

extension CKSyncEngine.RecordZoneChangeBatch: CustomStringConvertible {
    public var description: String {
        "<RecordZoneChangeBatch recordsToSave=\(recordsToSave.map { _ckRecordText($0.recordID) }) "
            + "recordIDsToDelete=\(recordIDsToDelete.map(_ckRecordText)) atomicByZone=\(atomicByZone)>"
    }
}

// ---- eventos
extension CKSyncEngine.Event.StateUpdate: CustomStringConvertible {
    public var description: String { "<StateUpdate \(stateSerialization.description)>" }
}

extension CKSyncEngine.Event.AccountChange.ChangeType: Equatable {
    public static func == (a: CKSyncEngine.Event.AccountChange.ChangeType, b: CKSyncEngine.Event.AccountChange.ChangeType) -> Bool {
        switch (a, b) {
        case (.signIn(let x), .signIn(let y)): return x == y
        case (.signOut(let x), .signOut(let y)): return x == y
        case (.switchAccounts(let p, let c), .switchAccounts(let q, let d)): return p == q && c == d
        default: return false
        }
    }
}

extension CKSyncEngine.Event.AccountChange: CustomStringConvertible {
    public var description: String {
        switch changeType {
        case .signIn(let u): return "<AccountChange signIn currentUser=\(u.recordName as String)>"
        case .signOut(let u): return "<AccountChange signOut previousUser=\(u.recordName as String)>"
        case .switchAccounts(let p, let c):
            return "<AccountChange switchAccounts previousUser=\(p.recordName as String) currentUser=\(c.recordName as String)>"
        }
    }
}

extension CKSyncEngine.Event.FetchedDatabaseChanges: CustomStringConvertible {
    public var description: String {
        "<FetchedDatabaseChanges modifications=\(modifications.count) deletions=\(deletions.count)>"
    }
}

extension CKSyncEngine.Event.FetchedRecordZoneChanges: CustomStringConvertible {
    public var description: String {
        "<FetchedRecordZoneChanges modifications=\(modifications.count) deletions=\(deletions.count)>"
    }
}

extension CKSyncEngine.Event.SentDatabaseChanges.FailedZoneSave: CustomStringConvertible {
    public var description: String { "<FailedZoneSave zoneID=\(_ckZoneText(zone.zoneID)) error=\(error.code.rawValue)>" }
}

extension CKSyncEngine.Event.SentDatabaseChanges: CustomStringConvertible {
    public var description: String {
        "<SentDatabaseChanges savedZones=\(savedZones.count) failedZoneSaves=\(failedZoneSaves.count) "
            + "deletedZoneIDs=\(deletedZoneIDs.count) failedZoneDeletes=\(failedZoneDeletes.count)>"
    }
}

extension CKSyncEngine.Event.SentRecordZoneChanges.FailedRecordSave: CustomStringConvertible {
    public var description: String {
        "<FailedRecordSave recordID=\(_ckRecordText(record.recordID)) error=\(error.code.rawValue)>"
    }
}

extension CKSyncEngine.Event.SentRecordZoneChanges: CustomStringConvertible {
    public var description: String {
        "<SentRecordZoneChanges savedRecords=\(savedRecords.count) failedRecordSaves=\(failedRecordSaves.count) "
            + "deletedRecordIDs=\(deletedRecordIDs.count) failedRecordDeletes=\(failedRecordDeletes.count)>"
    }
}

extension CKSyncEngine.Event.WillFetchChanges: CustomStringConvertible {
    public var description: String { "<WillFetchChanges>" }
}

extension CKSyncEngine.Event.WillFetchRecordZoneChanges: CustomStringConvertible {
    public var description: String { "<WillFetchRecordZoneChanges zoneID=\(_ckZoneText(zoneID))>" }
}

extension CKSyncEngine.Event.DidFetchRecordZoneChanges: CustomStringConvertible {
    public var description: String {
        "<DidFetchRecordZoneChanges zoneID=\(_ckZoneText(zoneID)) error=\(error.map { String($0.code.rawValue) } ?? "nil")>"
    }
}

extension CKSyncEngine.Event.DidFetchChanges: CustomStringConvertible {
    public var description: String { "<DidFetchChanges>" }
}

extension CKSyncEngine.Event.WillSendChanges: CustomStringConvertible {
    public var description: String { "<WillSendChanges \(context.description)>" }
}

extension CKSyncEngine.Event.DidSendChanges: CustomStringConvertible {
    public var description: String { "<DidSendChanges \(context.description)>" }
}
