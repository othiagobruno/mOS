// mOS: lote 25 do SwiftUI. Os modificadores de View que o SDK do macOS tem e o mOS ainda não tinha com a mesma
// assinatura: atividade do usuário, ambiente com o valor antigo, importador com cancelamento, valores de foco
// observáveis, configuração de soltar, ações de deslizar, reordenação e as variantes de arrasto.
public import Foundation
public import Observation
public import UniformTypeIdentifiers
public import CoreTransferable
public import OpenSwiftUICore

// MARK: - atividade do usuário (Handoff)

/// Publica uma NSUserActivity enquanto a view aparece e `isActive` é verdadeiro. O mOS registra a atividade como a
/// atual, mas não tem Handoff entre aparelhos: ninguém de fora a recebe.
private struct _MOSAtividade: ViewModifier {
    let tipo: String
    let ativa: Bool
    let atualizar: (NSUserActivity) -> Void
    @State private var atual: NSUserActivity?

    func body(content: Content) -> some View {
        content
            .onAppear { aplicar(ativa) }
            .onDisappear { aplicar(false) }
            .onChange(of: ativa) { _, novo in aplicar(novo) }
    }

    private func aplicar(_ ligada: Bool) {
        if ligada {
            let a = atual ?? NSUserActivity(activityType: tipo)
            atualizar(a)
            a.becomeCurrent()
            atual = a
        } else if let a = atual {
            a.invalidate()
            atual = nil
        }
    }
}

@available(macOS 11.0, *)
extension View {
    nonisolated public func userActivity(_ activityType: String, isActive: Bool = true,
                                         _ update: @escaping (NSUserActivity) -> ()) -> some View {
        modifier(_MOSAtividade(tipo: activityType, ativa: isActive, atualizar: update))
    }

    nonisolated public func userActivity<P>(_ activityType: String, element: P?,
                                            _ update: @escaping (P, NSUserActivity) -> ()) -> some View {
        modifier(_MOSAtividade(tipo: activityType, ativa: element != nil) { a in
            if let e = element { update(e, a) }
        })
    }

    /// O mOS não recebe atividades de outros aparelhos nem de links universais: a ação nunca é chamada.
    nonisolated public func onContinueUserActivity(_ activityType: String,
                                                   perform action: @escaping (NSUserActivity) -> ()) -> some View {
        self
    }
}

// MARK: - margem da cena

@available(macOS 13.0, *)
public struct ScenePadding: Equatable, Sendable {
    internal let tipo: Int
    public static var minimum: ScenePadding { ScenePadding(tipo: 0) }
    @available(macOS, unavailable)
    public static var navigationBar: ScenePadding { ScenePadding(tipo: 1) }
}

@available(macOS 13.0, *)
extension View {
    /// A margem mínima de uma cena do macOS: 20 pontos nas bordas pedidas.
    nonisolated public func scenePadding(_ padding: ScenePadding, edges: Edge.Set = .all) -> some View {
        self.padding(edges, 20)
    }
}

// MARK: - itens exportados (Serviços)

@available(macOS 12.0, *)
extension View {
    /// O mOS não tem o menu Serviços: os provedores não são pedidos e a edição nunca volta.
    nonisolated public func exportsItemProviders(_ contentTypes: [UTType], onExport: @escaping () -> [NSItemProvider],
                                                 onEdit: @escaping ([NSItemProvider]) -> Bool) -> some View {
        self
    }
}

// MARK: - mudança no ambiente, com o valor antigo

private struct _MOSMudancaAmbiente<V: Equatable>: ViewModifier {
    @Environment private var valor: V
    let acao: (V?, V) -> Void

    init(_ caminho: KeyPath<EnvironmentValues, V>, acao: @escaping (V?, V) -> Void) {
        _valor = Environment(caminho)
        self.acao = acao
    }

    func body(content: Content) -> some View {
        content.onChange(of: valor) { antigo, novo in acao(antigo, novo) }
    }
}

@available(macOS 11.0, *)
extension View {
    @MainActor @preconcurrency
    public func _onEnvironmentChange<Value>(_ keyPath: KeyPath<EnvironmentValues, Value>,
                                            perform action: @escaping (_ oldValue: Value?, _ newValue: Value) -> Void) -> some View
    where Value: Equatable {
        modifier(_MOSMudancaAmbiente(keyPath, acao: action))
    }
}

// MARK: - importador com cancelamento

private struct _MOSImportadorCancelavel: ViewModifier {
    var isPresented: Binding<Bool>
    var cancelar: () -> Void

    func body(content: Content) -> some View {
        content.onChange(of: isPresented.wrappedValue) { _, aberto in
            // o mOS ainda não tem o painel de abrir arquivos: o pedido volta como cancelado
            if aberto {
                isPresented.wrappedValue = false
                cancelar()
            }
        }
    }
}

@available(macOS 14.0, *)
extension View {
    nonisolated public func fileImporter(isPresented: Binding<Bool>, allowedContentTypes: [UTType],
                                         allowsMultipleSelection: Bool,
                                         onCompletion: @escaping (_ result: Result<[URL], any Error>) -> Void,
                                         onCancellation: @escaping () -> Void) -> some View {
        modifier(_MOSImportadorCancelavel(isPresented: isPresented, cancelar: onCancellation))
    }
}

// MARK: - valor de foco observável

private struct _MOSChaveFocoObservavel<T: AnyObject>: FocusedValueKey {
    typealias Value = T
}

@available(macOS 14.0, *)
extension View {
    /// Publica o objeto como valor de foco, achado pelo tipo (`@FocusedValue(T.self)`).
    nonisolated public func focusedValue<T>(_ object: T?) -> some View where T: AnyObject, T: Observable {
        focusedValue(\FocusedValues.[_mosFocoObservavel: _MOSTipoFoco<T>()], object)
    }
}

/// A chave de um valor de foco achado pelo tipo (Hashable, para caber num key path).
private struct _MOSTipoFoco<T: AnyObject>: Hashable {}

extension FocusedValues {
    fileprivate subscript<T: AnyObject>(_mosFocoObservavel tipo: _MOSTipoFoco<T>) -> T? {
        get { self[_MOSChaveFocoObservavel<T>.self] }
        set { self[_MOSChaveFocoObservavel<T>.self] = newValue }
    }
}

// MARK: - configuração de soltar

@available(macOS 15.0, *)
extension View {
    /// O mOS não pergunta a operação ao destino: soltar continua com a operação padrão do onDrop.
    nonisolated public func dropConfiguration(_ configuration: @escaping (DropSession) -> DropConfiguration) -> some View {
        self
    }
}

// MARK: - deslizar com aviso

@available(macOS 27.0, *)
extension View {
    /// As linhas de lista do mOS não deslizam: as ações não aparecem e o aviso nunca chega.
    nonisolated public func swipeActions(edge: HorizontalEdge = .trailing, allowsFullSwipe: Bool = true,
                                         @ViewBuilder content: () -> some View,
                                         onPresentationChanged: @escaping (Bool) -> Void) -> some View {
        self
    }
}

// MARK: - reordenação

/// O identificador da única coleção de um contêiner de reordenação.
@available(macOS 27.0, *)
public struct ReorderableSingleCollectionIdentifier: Hashable, Sendable {
    internal init() {}
}

@available(macOS 27.0, *)
extension View {
    /// A lista do mOS ainda não arrasta para reordenar: o `move` nunca é chamado.
    nonisolated public func reorderContainer<Item>(for item: Item.Type, isEnabled: Bool = true,
        move: @escaping (_ difference: ReorderDifference<Item.ID, ReorderableSingleCollectionIdentifier>) -> ()) -> some View
    where Item: Identifiable, Item.ID: Sendable {
        self
    }

    nonisolated public func reorderContainer<Item, CollectionID>(for item: Item.Type, in collectionID: CollectionID.Type,
        isEnabled: Bool = true, move: @escaping (_ difference: ReorderDifference<Item.ID, CollectionID>) -> ()) -> some View
    where Item: Identifiable, CollectionID: Hashable & Sendable, Item.ID: Sendable {
        self
    }

    nonisolated public func reorderContainer<Item, ItemID>(for item: Item.Type, itemID: KeyPath<Item, ItemID>,
        isEnabled: Bool = true,
        move: @escaping (_ difference: ReorderDifference<ItemID, ReorderableSingleCollectionIdentifier>) -> ()) -> some View
    where ItemID: Hashable & Sendable {
        self
    }

    nonisolated public func reorderContainer<Item, ItemID, CollectionID>(for item: Item.Type, itemID: KeyPath<Item, ItemID>,
        in collectionID: CollectionID.Type, isEnabled: Bool = true,
        move: @escaping (_ difference: ReorderDifference<ItemID, CollectionID>) -> ()) -> some View
    where ItemID: Hashable & Sendable, CollectionID: Hashable & Sendable {
        self
    }
}

// MARK: - contêiner de arrasto (as variantes que faltavam)

@available(macOS 26.0, *)
extension View {
    nonisolated public func dragContainer<ItemID, Item, Data>(for itemType: Item.Type = Item.self,
        itemID: KeyPath<Item, ItemID>, in namespace: Namespace.ID? = nil,
        _ payload: @escaping (_ draggedItemIDs: [ItemID]) -> Data) -> some View
    where ItemID: Hashable & Sendable, Item: Transferable, Item == Data.Element, Data: Collection {
        self
    }

    @_disfavoredOverload
    nonisolated public func dragContainer<Item, Data>(for itemType: Item.Type = Item.self, in namespace: Namespace.ID? = nil,
        _ payload: @escaping (_ draggedItemID: Item.ID) -> Data) -> some View
    where Item: Transferable & Identifiable, Item == Data.Element, Data: Collection, Item.ID: Sendable {
        self
    }
}
