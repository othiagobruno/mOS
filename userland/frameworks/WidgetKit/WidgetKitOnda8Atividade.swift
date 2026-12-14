// mOS — overlay Swift do WidgetKit, onda 8: as Live Activities (ActivityConfiguration, ActivityViewContext), a prévia
// de uma atividade (ActivityAttributes.previewContext, PreviewActivityBuilder e o #Preview de atividade). Assinaturas
// do WidgetKit.swiftinterface do SDK; código do mOS. O ActivityAttributes é o do ActivityKit do mOS
// (userland/sdk/swift-objc/ActivityKit).
//
// O mOS não tem a tela de bloqueio nem a Dynamic Island que mostram as atividades (o Activity.request do ActivityKit
// do mOS recusa com unsupported). A configuração guarda as views que o app declarou e se registra pelo tipo dos
// atributos, como o WidgetKit faz com as configurações do bundle: é esse registro que o previewContext usa para
// desenhar a apresentação pedida com o estado dado.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import ActivityKit
public import DeveloperToolsSupport

// MARK: - contexto de uma atividade

/// O que as views de uma Live Activity recebem: o id, os atributos, o estado e se o estado ficou velho.
@available(iOS 16.1, *)
public struct ActivityViewContext<Attributes> where Attributes: ActivityAttributes {
    public let activityID: String
    public let attributes: Attributes
    public let state: Attributes.ContentState
    @available(iOS 16.2, macOS 26.0, macCatalyst 18.2, *)
    public let isStale: Bool

    internal init(activityID: String, attributes: Attributes, state: Attributes.ContentState, isStale: Bool) {
        self.activityID = activityID
        self.attributes = attributes
        self.state = state
        self.isStale = isStale
    }
}

// MARK: - registro das configurações de atividade

/// As views de cada tipo de atributos, como a última ActivityConfiguration criada as declarou. Só a thread principal
/// mexe nele: a configuração é criada no ator principal e o corpo da view da prévia é lido pelo SwiftUI na mesma thread.
internal final class _MOSRegistroAtividades: @unchecked Sendable {
    internal static let compartilhado = _MOSRegistroAtividades()

    /// recebe os atributos, o estado e se está velho; devolve a view da tela de bloqueio e a da ilha
    internal typealias Montador = (Any, Any, Bool) -> (AnyView, DynamicIsland)?

    private var montadores: [ObjectIdentifier: Montador] = [:]

    internal func registrar(_ tipo: Any.Type, _ montador: @escaping Montador) {
        montadores[ObjectIdentifier(tipo)] = montador
    }

    internal func montador(_ tipo: Any.Type) -> Montador? {
        montadores[ObjectIdentifier(tipo)]
    }
}

// MARK: - ActivityConfiguration

/// A configuração das views de uma Live Activity: a da tela de bloqueio e a da Dynamic Island.
@available(iOS 16.1, *)
@MainActor @preconcurrency
public struct ActivityConfiguration<Attributes>: WidgetConfiguration where Attributes: ActivityAttributes {
    internal let _montador: _MOSRegistroAtividades.Montador

    @MainActor @preconcurrency
    public init<Content>(for attributesType: Attributes.Type,
                         @ViewBuilder content: @escaping (ActivityViewContext<Attributes>) -> Content,
                         dynamicIsland: @escaping (ActivityViewContext<Attributes>) -> DynamicIsland)
        where Content: View {
        let montador: _MOSRegistroAtividades.Montador = { atributos, estado, velho in
            guard let a = atributos as? Attributes, let e = estado as? Attributes.ContentState else { return nil }
            let contexto = ActivityViewContext(activityID: "", attributes: a, state: e, isStale: velho)
            return (AnyView(content(contexto)), dynamicIsland(contexto))
        }
        self._montador = montador
        _MOSRegistroAtividades.compartilhado.registrar(attributesType, montador)
    }

    /// sem host de atividades, a configuração não desce a outra: o corpo é a configuração vazia do SwiftUI do mOS
    @MainActor @preconcurrency public var body: some WidgetConfiguration {
        _MOSWidgetConfiguracaoVazia()
    }
}

@available(iOS 16.1, *)
extension ActivityConfiguration: @unchecked Sendable {}

// MARK: - prévia de uma atividade

/// A apresentação de uma atividade desenhada com um estado, para a prévia.
internal struct _MOSPreviaAtividade: View {
    internal let tipo: Any.Type
    internal let atributos: Any
    internal let estado: Any
    internal let velho: Bool
    internal let tipoDeView: ActivityPreviewViewKind

    internal var body: some View {
        if let m = _MOSRegistroAtividades.compartilhado.montador(tipo), let (tela, ilha) = m(atributos, estado, velho) {
            switch tipoDeView {
            case .content:
                tela
            case .dynamicIsland(.expanded):
                ilha._expandida()
            case .dynamicIsland(.compact):
                HStack {
                    ilha._compactaInicio()
                    Spacer(minLength: 0)
                    ilha._compactaFim()
                }
            case .dynamicIsland(.minimal):
                ilha._minima()
            }
        } else {
            // nenhuma ActivityConfiguration declarou views para este tipo de atributos: nada a desenhar
            EmptyView()
        }
    }
}

@available(iOS 16.2, *)
extension ActivityAttributes {
    /// A apresentação pedida da atividade, com o estado dado, pelas views da ActivityConfiguration deste tipo.
    public func previewContext(_ contentState: Self.ContentState, isStale: Bool = false,
                               viewKind: ActivityPreviewViewKind) -> some View {
        _MOSPreviaAtividade(tipo: Self.self, atributos: self, estado: contentState, velho: isStale,
                            tipoDeView: viewKind)
    }
}

/// O construtor da lista de estados de uma prévia de atividade.
@available(iOS 17.0, *)
@resultBuilder public struct PreviewActivityBuilder<A> where A: ActivityAttributes {
    public static func buildExpression(_ contentState: A.ContentState) -> [A.ContentState] {
        [contentState]
    }

    public static func buildPartialBlock(first: [A.ContentState]) -> [A.ContentState] {
        first
    }

    public static func buildPartialBlock(accumulated: [A.ContentState], next: [A.ContentState]) -> [A.ContentState] {
        accumulated + next
    }

    public static func buildArray(_ components: [[A.ContentState]]) -> [A.ContentState] {
        components.flatMap { $0 }
    }
}

@available(iOS 17.0, *)
extension Preview {
    @MainActor
    public init<Attributes>(_ name: String? = nil, as viewKind: ActivityPreviewViewKind, using attributes: Attributes,
                            widget: @escaping () -> some Widget,
                            @PreviewActivityBuilder<Attributes> contentStates:
                                @escaping @MainActor () async -> [Attributes.ContentState])
        where Attributes: ActivityAttributes {
        self.init(_mosNome: name, tracos: [], corpo: {
            _MOSPreviaWidget(familia: nil, widget: widget(), fonte: (viewKind, attributes, contentStates))
        })
    }
}
