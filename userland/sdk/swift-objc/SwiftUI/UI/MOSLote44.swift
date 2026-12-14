// mOS — lote 44 do SwiftUI: modificadores de linha de tabela e o _DraggingModifier, com os nomes do
// x86_64-apple-macos.swiftinterface do SwiftUI.
//  - TableRowContent.itemProvider(_:) (ItemProviderTableRowModifier): a linha passa a poder ser arrastada, com o item
//    que a ação devolve (o onDrag de cada linha). Uma ação nil, ou que devolve nil, deixa a linha como estava.
//  - _TypeSelectEquivalentTableRowModifier: o texto da busca por digitação da linha. A tabela do mOS ainda não tem
//    busca por digitação; o modificador guarda o texto e não muda as linhas.
//  - _DraggingModifier: no SDK é o modificador interno do arrasto de uma view, sem init público. No mOS repassa a
//    view como está.
public import Foundation

@available(macOS 12.0, *)
@MainActor @preconcurrency public struct ItemProviderTableRowModifier: _TableRowContentModifier {
    var action: (() -> NSItemProvider?)?

    @MainActor @preconcurrency public var body: some _TableRowContentModifier {
        let action = self.action
        return _MOSRowDecorationModifier { r in
            guard let action else { return }
            r.decorations.append { v in
                AnyView(v.onDrag { action() ?? NSItemProvider() })
            }
        }
    }
}

@available(macOS 12.0, *)
extension TableRowContent {
    @MainActor @preconcurrency public func itemProvider(_ action: (() -> NSItemProvider?)?)
        -> ModifiedContent<Self, ItemProviderTableRowModifier> {
        ModifiedContent(content: self, modifier: ItemProviderTableRowModifier(action: action))
    }
}

@available(macOS 13.0, *)
@MainActor @preconcurrency public struct _TypeSelectEquivalentTableRowModifier: _TableRowContentModifier {
    var text: Text?

    @MainActor @preconcurrency public var body: some _TableRowContentModifier {
        _MOSRowDecorationModifier { _ in }
    }
}

@available(macOS 10.15, *)
nonisolated public struct _DraggingModifier: ViewModifier {
    public static func _makeView(modifier: _GraphValue<_DraggingModifier>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        body(_Graph(), inputs)
    }

    public typealias Body = Never
}
