// mOS — a parte do SwiftUICore que o Core Data do SwiftUI usa: o `EnvironmentValues.managedObjectContext` e o
// contexto padrão do ambiente. Fica neste módulo porque o EnvironmentValues é dele: o nome mangled sai sem contexto
// de extensão ($s7SwiftUI17EnvironmentValuesV20managedObjectContext...), como no SDK. Os property wrappers estão em
// UI/MOSFrenteCompat.swift. Dentro de `#if canImport(CoreData)`: no build completo o SwiftUI pode compilar antes do
// CoreData.
#if canImport(CoreData)
public import Foundation
public import CoreData

/// O contexto padrão do ambiente. No macOS é um contexto sem coordenador, em que a busca falha; aqui é um contexto de
/// fila principal sem coordenador, em que a busca devolve vazio.
package enum _MOSContextoCoreData {
    // NSMainQueueConcurrencyType = 2 (o `.mainQueue` Swift é do overlay Swift do CoreData, que este módulo não lê)
    nonisolated(unsafe) package static let padrao =
        NSManagedObjectContext(__concurrencyType: NSManagedObjectContextConcurrencyType(rawValue: 2)!)
}

private struct _MOSManagedObjectContextKey: EnvironmentKey {
    static var defaultValue: NSManagedObjectContext { _MOSContextoCoreData.padrao }
}

@available(OpenSwiftUI_v1_0, *)
extension EnvironmentValues {
    /// O contexto do Core Data que os FetchRequest desta hierarquia usam.
    public var managedObjectContext: NSManagedObjectContext {
        get { self[_MOSManagedObjectContextKey.self] }
        set { self[_MOSManagedObjectContextKey.self] = newValue }
    }
}
#endif
