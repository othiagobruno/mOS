// mOS — overlay Swift do CoreData.framework, onda 12: o NSManagedObject como ObservableObject do Combine, as formas
// Swift da migração em etapas (NSStagedMigrationManager, NSLightweightMigrationStage, NSCustomMigrationStage com os
// tratadores que lançam erro), o NSExpressionDescription.resultType, as conformidades do ConcurrencyType e o aviso do
// delegado do Spotlight. A parte ObjC fica em CoreData_extra.m e CoreData_onda12.m (include/CoreData_mos_onda12.h).
// tools/build-frameworks-objc.sh

import Combine
import Foundation

// MARK: - NSManagedObject: ObservableObject

// A caixa NSObject que guarda o publicador; fica associada ao objeto gerenciado (CoreData_onda12.m) e é ela que o
// gancho recebe antes de cada -willChangeValueForKey:.
private final class _CDMOSCaixaDeMudanca: NSObject {
    let publicador = ObservableObjectPublisher()
}

extension NSManagedObject: ObservableObject {
    /// Emite antes de cada mudança de valor do objeto (o mesmo momento do -willChangeValueForKey: do macOS).
    nonisolated public var objectWillChange: ObservableObjectPublisher {
        if let c = cd_mos_object_will_change_box(self, nil) as? _CDMOSCaixaDeMudanca { return c.publicador }
        cd_mos_object_will_change_install { caixa in
            (caixa as? _CDMOSCaixaDeMudanca)?.publicador.send()
        }
        let nova: _CDMOSCaixaDeMudanca = _CDMOSCaixaDeMudanca()
        if let c = cd_mos_object_will_change_box(self, nova) as? _CDMOSCaixaDeMudanca { return c.publicador }
        return nova.publicador
    }
}

// MARK: - ConcurrencyType

// As conformidades que o SDK declara no tipo (Hashable, Equatable, RawRepresentable); o valor é o do enum ObjC.
extension NSManagedObjectContext.ConcurrencyType: Hashable, RawRepresentable {
    public static func == (a: NSManagedObjectContext.ConcurrencyType, b: NSManagedObjectContext.ConcurrencyType) -> Bool {
        a.rawValue == b.rawValue
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(rawValue.rawValue)
    }
}

// MARK: - NSExpressionDescription

extension NSExpressionDescription {
    /// O tipo do resultado da expressão (o expressionResultType do ObjC) na forma Swift.
    public var resultType: NSAttributeDescription.AttributeType {
        get { NSAttributeDescription.AttributeType(rawValue: expressionResultType) }
        set { expressionResultType = newValue.rawValue }
    }
}

// MARK: - Migração em etapas

extension NSStagedMigrationManager {
    public convenience init(_ stages: [NSMigrationStage]) {
        self.init(__migrationStages: stages as NSArray)
    }
}

extension NSLightweightMigrationStage {
    public convenience init(_ checksums: [String]) {
        self.init(__versionChecksums: checksums.map { $0 as NSString } as NSArray)
    }
}

// O erro de quando um tratador ObjC devolve NO sem preencher o NSError: o código genérico de migração do Core Data
// (NSMigrationError, 134110).
private func _cdMOSErroDeMigracao() -> NSError {
    NSError(domain: NSCocoaErrorDomain, code: 134110, userInfo: nil)
}

extension NSCustomMigrationStage {
    public convenience init(migratingFrom currentModel: NSManagedObjectModelReference,
                            to nextModel: NSManagedObjectModelReference) {
        self.init(__currentModelReference: currentModel, nextModelReference: nextModel)
    }

    /// Roda antes da etapa; um erro lançado interrompe a migração.
    public var willMigrateHandler: ((_ migrationManager: NSStagedMigrationManager,
                                     _ migrationStage: NSCustomMigrationStage) throws -> Void)? {
        get { _CDMOSTratadorDeEtapa.lancador(__willMigrateHandler) }
        set { __willMigrateHandler = _CDMOSTratadorDeEtapa.bloco(newValue) }
    }

    /// Roda depois da etapa; um erro lançado interrompe a migração.
    public var didMigrateHandler: ((_ migrationManager: NSStagedMigrationManager,
                                    _ migrationStage: NSCustomMigrationStage) throws -> Void)? {
        get { _CDMOSTratadorDeEtapa.lancador(__didMigrateHandler) }
        set { __didMigrateHandler = _CDMOSTratadorDeEtapa.bloco(newValue) }
    }
}

// A ponte entre o bloco ObjC (BOOL com NSError **) e o tratador Swift que lança erro, nos dois sentidos.
private enum _CDMOSTratadorDeEtapa {
    typealias Lancador = (NSStagedMigrationManager, NSCustomMigrationStage) throws -> Void
    typealias Bloco = (NSStagedMigrationManager, NSCustomMigrationStage,
                       AutoreleasingUnsafeMutablePointer<NSError?>?) -> Bool

    static func lancador(_ b: Bloco?) -> Lancador? {
        guard let b else { return nil }
        return { gerente, etapa in
            var erro: NSError?
            if !b(gerente, etapa, &erro) { throw erro ?? _cdMOSErroDeMigracao() }
        }
    }

    static func bloco(_ h: Lancador?) -> Bloco? {
        guard let h else { return nil }
        return { gerente, etapa, ponteiro in
            do {
                try h(gerente, etapa)
                return true
            } catch {
                ponteiro?.pointee = error as NSError
                return false
            }
        }
    }
}

// MARK: - NSCoreDataCoreSpotlightDelegate

extension NSCoreDataCoreSpotlightDelegate {
    /// O aviso de quando o índice do Spotlight foi atualizado (o mesmo nome do NSString ObjC do macOS). O mOS não
    /// indexa no Spotlight (CoreData_extra.m), então o aviso nunca é postado pelo sistema.
    public static var indexDidUpdateNotification: NSNotificationName {
        NSNotificationName(rawValue: "NSCoreDataCoreSpotlightDelegateIndexDidUpdateNotification")
    }
}
