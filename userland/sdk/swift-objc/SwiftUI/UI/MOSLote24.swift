// mOS: lote 24 do SwiftUI. O menu e a cena hospedados no AppKit, os contextos de leitura e criação de documentos, a
// configuração de soltar, o contexto de busca e a raiz das divisórias.
public import AppKit
public import Foundation
public import UniformTypeIdentifiers
public import OpenSwiftUICore

// MARK: - NSHostingMenu

/// Um NSMenu cujo conteúdo vem de uma view de SwiftUI. O mOS ainda não converte a árvore de botões em itens de menu:
/// o menu guarda a view e fica vazio até haver essa ponte.
@available(macOS 14.4, *)
public class NSHostingMenu<Content>: NSMenu where Content: View {
    private var _raiz: Content

    public init(rootView: Content) {
        _raiz = rootView
        super.init(title: "")
    }

    required override init(coder: NSCoder) {
        fatalError("NSHostingMenu não sai de arquivo")
    }

    public var rootView: Content {
        get { _raiz }
        set { _raiz = newValue }
    }

    @objc override dynamic public func copy(with zone: NSZone? = nil) -> Any {
        NSHostingMenu(rootView: _raiz)
    }
}

// MARK: - NSHostingSceneRepresentation

/// Uma cena de SwiftUI dentro de um app de AppKit. O mOS guarda a cena e entrega o ambiente padrão.
@available(macOS 26.0, *)
@MainActor
open class NSHostingSceneRepresentation<Content> where Content: Scene {
    internal let _cena: Content

    public init(@SceneBuilder rootScene: () -> Content) {
        _cena = rootScene()
    }

    public var environment: EnvironmentValues { EnvironmentValues() }
}

// MARK: - documentos

/// O que o leitor de um documento recebe: o tipo do conteúdo.
@available(macOS 11.0, *)
public struct DocumentReadConfiguration {
    public internal(set) var contentType: UTType
}

@available(*, unavailable)
extension DocumentReadConfiguration: Sendable {}

@available(macOS 11.0, *)
extension DocumentReadConfiguration: CustomStringConvertible, Hashable {
    public var description: String { "DocumentReadConfiguration(contentType: \(contentType.identifier))" }
}

/// De onde veio um documento novo.
@available(macOS 26.0, *)
public struct DocumentCreationContext: Sendable, CustomStringConvertible, Hashable {
    public internal(set) var creationSource: DocumentCreationSource?
    public var description: String {
        creationSource.map { "DocumentCreationContext(creationSource: \($0.id))" } ?? "DocumentCreationContext()"
    }
}

// MARK: - soltar

/// O que uma área de soltar aceita: a operação e, opcionalmente, quantos itens.
@available(macOS 15.0, *)
public struct DropConfiguration {
    public internal(set) var operation: DropOperation
    @available(macOS 26.0, *)
    public var acceptedItemCount: Int? {
        get { _quantos }
        set { _quantos = newValue }
    }
    internal var _quantos: Int?
    internal var _destino: Any?

    public init(operation: DropOperation) {
        self.operation = operation
    }

    @available(macOS 27.0, *)
    public init<ItemID, CollectionID>(operation: DropOperation, destination: ReorderDifference<ItemID, CollectionID>.Destination)
    where ItemID: Hashable & Sendable, CollectionID: Hashable & Sendable {
        self.operation = operation
        _destino = destination
    }
}

// MARK: - busca

/// O estado da barra de busca de um texto: se aparece e se aceita substituir.
@available(macOS 13.0, *)
public struct FindContext: Sendable {
    public var isPresented: Binding<Bool>?
    public var supportsReplace: Bool
}

// MARK: - divisórias

/// A raiz que põe os filhos lado a lado com divisórias (a do HSplitView).
@available(macOS 10.15, *)
@MainActor @preconcurrency
public struct _SplitViewContainer: _VariadicView.UnaryViewRoot {
    public func body(children: _VariadicView.Children) -> some View {
        HStack(spacing: 0) {
            ForEach(children) { filho in
                filho
                if filho.id != children.last?.id { Divider() }
            }
        }
    }
    public static var _viewListOptions: Int { 0 }
}
