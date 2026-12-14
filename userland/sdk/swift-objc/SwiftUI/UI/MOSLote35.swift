// mOS: lote 35 do SwiftUI. Inserir numa coleção de uma lista por arrasto: onInsert (por UTType e por identificador)
// e dropDestination com o índice. A ação fica no trait das linhas; a List do mOS ainda não aceita soltar entre linhas,
// então a ação só roda quando um contêiner que lê o trait a chama.
public import Foundation
public import OpenSwiftUICore
public import UniformTypeIdentifiers
public import CoreTransferable

/// A ação de inserir da coleção: os tipos aceitos e o que fazer com os itens soltos num índice.
struct _MOSInsercao {
    var tipos: [UTType]
    var acao: (Int, [NSItemProvider]) -> Void
}

struct _MOSInsercaoTraitKey: _ViewTraitKey {
    static var defaultValue: _MOSInsercao? { nil }
}

@available(macOS 11.0, *)
extension DynamicViewContent {
    nonisolated public func onInsert(of supportedContentTypes: [UTType],
                                     perform action: @escaping (Int, [NSItemProvider]) -> Void) -> some DynamicViewContent {
        modifier(_TraitWritingModifier<_MOSInsercaoTraitKey>(value: _MOSInsercao(tipos: supportedContentTypes, acao: action)))
    }
}

extension DynamicViewContent {
    @available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onInsert(of acceptedTypeIdentifiers: [String],
                         perform action: @escaping (Int, [NSItemProvider]) -> Void) -> some DynamicViewContent {
        onInsert(of: acceptedTypeIdentifiers.compactMap { UTType($0) }, perform: action)
    }
}

@available(macOS 14.0, *)
extension DynamicViewContent {
    /// Insere itens `T` soltos no índice: cada NSItemProvider vira um `T` pela representação importável.
    nonisolated public func dropDestination<T>(for payloadType: T.Type = T.self, action: @escaping ([T], Int) -> Void)
        -> some DynamicViewContent where T: Transferable {
        onInsert(of: T.importedContentTypes()) { indice, provedores in
            Task { @MainActor in
                var itens: [T] = []
                for p in provedores {
                    if let v = try? await _mosCarrega(p, como: T.self) { itens.append(v) }
                }
                if !itens.isEmpty { action(itens, indice) }
            }
        }
    }
}

@available(macOS 14.0, *)
private func _mosCarrega<T: Transferable>(_ p: NSItemProvider, como: T.Type) async throws -> T? {
    for tipo in T.importedContentTypes() where p.hasItemConforming(toTypeIdentifier: tipo.identifier) {
        let dados: Data? = await withCheckedContinuation { c in
            _ = p.loadDataRepresentation(forTypeIdentifier: tipo.identifier) { d, _ in c.resume(returning: d) }
        }
        if let dados { return try await T(importing: dados, contentType: tipo) }
    }
    return nil
}
