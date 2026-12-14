// mOS — AppIntents, onda 10: a delegação a modelo (o intent que recebe o pedido de um modelo do sistema — o assistente,
// as Ferramentas de Escrita, o Image Playground, a Inteligência Visual e o Atalhos —, a configuração de cada origem, o
// prompt, o resultado e o fluxo de resposta). O mOS não tem a Apple Intelligence: o estado do recurso é "indisponível
// neste aparelho", como no macOS de um Mac sem suporte, e fora de um pedido do sistema não há fluxo de resposta
// aberto (o macOS também lança erro nesse caso). Os valores (opções, nomes, representações) seguem o AppIntents do Mac.

import Foundation

// ---------------------------------------------------------------- o intent e os recursos

public protocol _ModelDelegationIntent: SystemIntent where Self.PerformResult.Value == _ModelDelegationResult {
    static var supportedFeatures: _ModelDelegationFeatures { get }
}

public struct _ModelDelegationFeatures: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static var systemAssistant: _ModelDelegationFeatures { _ModelDelegationFeatures(rawValue: 1) }
    public static var imagePlayground: _ModelDelegationFeatures { _ModelDelegationFeatures(rawValue: 2) }
    public static var writingTools: _ModelDelegationFeatures { _ModelDelegationFeatures(rawValue: 4) }
    public static var visualIntelligence: _ModelDelegationFeatures { _ModelDelegationFeatures(rawValue: 8) }
    public static var shortcuts: _ModelDelegationFeatures { _ModelDelegationFeatures(rawValue: 16) }
    public typealias ArrayLiteralElement = _ModelDelegationFeatures
    public typealias Element = _ModelDelegationFeatures
    public typealias RawValue = Int
}

// ---------------------------------------------------------------- o prompt

public struct IntentPrompt: Sendable {
    public var text: String
    public var files: [IntentFile]
    public init(text: String, files: [IntentFile]) {
        self.text = text
        self.files = files
    }
    public static let typeDisplayRepresentation: TypeDisplayRepresentation = TypeDisplayRepresentation(name: "Prompt representation")
    /// o texto do prompt, como no macOS
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: LocalizedStringResource(stringLiteral: text))
    }
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<IntentPrompt>() }
}

extension IntentPrompt: _SystemIntentValue {
    public typealias UnwrappedType = IntentPrompt
    public typealias ValueType = IntentPrompt
}

// ---------------------------------------------------------------- a configuração de cada origem

public enum _ModelDelegationConfiguration: Sendable {
    case systemAssistant(_ModelDelegationConfiguration.SystemAssistant)
    case visualIntelligence(_ModelDelegationConfiguration.VisualIntelligence)
    case writingTools(_ModelDelegationConfiguration.WritingTools)
    case imagePlayground(_ModelDelegationConfiguration.ImagePlayground)
    case shortcuts(_ModelDelegationConfiguration.Shortcuts)

    public struct SystemAssistant: Sendable {
        public var selectedText: String?
        public init() { selectedText = nil }
        public init(selectedText: String?) { self.selectedText = selectedText }
    }

    public struct VisualIntelligence: Sendable {
        public init() {}
    }

    public struct WritingTools: Sendable {
        public var selectedText: String?
        public var allText: String?
        public var selectedRange: Range<String.Index>?
        public init(selectedText: String?, allText: String?, selectedRange: Range<String.Index>?) {
            self.selectedText = selectedText
            self.allText = allText
            self.selectedRange = selectedRange
        }
    }

    public struct ImagePlayground: Sendable {
        public var size: CGSize
        public init(size: CGSize) { self.size = size }
    }

    public struct Shortcuts: Sendable {
        public enum OutputType: String, Sendable {
            case text
            case number
            case boolean
            case date
            case textList
            case uuidList
            case dictionary
            public typealias RawValue = String
        }
        public var outputType: _ModelDelegationConfiguration.Shortcuts.OutputType
        public init(outputType: _ModelDelegationConfiguration.Shortcuts.OutputType) { self.outputType = outputType }
    }

    public static let typeDisplayRepresentation: TypeDisplayRepresentation = TypeDisplayRepresentation(name: "Configuration for model delegation")
    /// o nome da origem do pedido, como no macOS
    public var displayRepresentation: DisplayRepresentation {
        switch self {
        case .systemAssistant: return DisplayRepresentation(title: "System Assistant")
        case .visualIntelligence: return DisplayRepresentation(title: "Visual Intelligence")
        case .writingTools: return DisplayRepresentation(title: "Writing Tools")
        case .imagePlayground: return DisplayRepresentation(title: "Image Playground")
        case .shortcuts: return DisplayRepresentation(title: "Shortcuts")
        }
    }
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<_ModelDelegationConfiguration>() }
}

extension _ModelDelegationConfiguration: _SystemIntentValue {
    public typealias UnwrappedType = _ModelDelegationConfiguration
    public typealias ValueType = _ModelDelegationConfiguration
}

extension _ModelDelegationConfiguration.Shortcuts.OutputType: Equatable, Hashable, RawRepresentable {}

// ---------------------------------------------------------------- o resultado

public struct _ModelDelegationResult: Sendable, Equatable {
    enum Estado: Sendable, Equatable {
        case completo
        case sugestao(String)
    }
    let _estado: Estado

    public static func complete() -> _ModelDelegationResult { _ModelDelegationResult(_estado: .completo) }
    public static func suggestion(_ suggestion: String) -> _ModelDelegationResult { _ModelDelegationResult(_estado: .sugestao(suggestion)) }
    public static func == (a: _ModelDelegationResult, b: _ModelDelegationResult) -> Bool { a._estado == b._estado }

    public static let typeDisplayRepresentation: TypeDisplayRepresentation = TypeDisplayRepresentation(name: "Model Delegation Response")
    /// o macOS mostra o resultado sem título
    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "") }
    public static let defaultResolverSpecification: EmptyResolverSpecification<_ModelDelegationResult> = EmptyResolverSpecification<_ModelDelegationResult>()
}

extension _ModelDelegationResult: _SystemIntentValue {
    public typealias Specification = EmptyResolverSpecification<_ModelDelegationResult>
    public typealias UnwrappedType = _ModelDelegationResult
    public typealias ValueType = _ModelDelegationResult
}

// ---------------------------------------------------------------- o fluxo de resposta

public struct _ModelDelegationOutput: Sendable {}

/// o que o intent já mandou pelo fluxo de resposta, na ordem
final class _MosFluxoDeResposta: @unchecked Sendable {
    enum Item {
        case texto(String)
        case arquivo(UUID, IntentFile)
        case textoDeEscrita(String)
    }
    private let fila = DispatchQueue(label: "mos.appintents.fluxo")
    private(set) var itens: [Item] = []
    private(set) var estado: String?

    func acrescentar(_ i: Item) {
        fila.sync { itens.append(i) }
    }
    func trocarArquivo(_ id: UUID, _ f: IntentFile) {
        fila.sync {
            for (k, i) in itens.enumerated() {
                if case .arquivo(let u, _) = i, u == id { itens[k] = .arquivo(id, f) }
            }
        }
    }
    func definirEstado(_ s: String) {
        fila.sync { estado = s }
    }
}

/// o fluxo pelo qual um intent manda a resposta em partes enquanto roda
public struct IntentResponseStream<Value> {
    let _fluxo: _MosFluxoDeResposta
    init(_fluxo: _MosFluxoDeResposta) { self._fluxo = _fluxo }
}

extension IntentResponseStream where Value == _ModelDelegationOutput {
    public func append(text: String) { _fluxo.acrescentar(.texto(text)) }
    /// o arquivo entra no fluxo com um identificador novo, para o update(fileId:with:) trocá-lo depois
    @discardableResult
    public func append(file: IntentFile) -> UUID {
        let id = UUID()
        _fluxo.acrescentar(.arquivo(id, file))
        return id
    }
    public func update(fileId: UUID, with file: IntentFile) { _fluxo.trocarArquivo(fileId, file) }
    public func setStatus(_ status: String) { _fluxo.definirEstado(status) }
    public func append(writingToolsOutput: String) { _fluxo.acrescentar(.textoDeEscrita(writingToolsOutput)) }
}

/// o erro de quando o intent pede o fluxo ou abre outro intent fora de um pedido de um modelo do sistema
func _mosSemPedidoDeModelo() -> AppIntentError {
    AppIntentError(reason: "the intent is not running for a model delegation request")
}

extension _ModelDelegationIntent {
    /// só existe enquanto o intent atende a um pedido de um modelo do sistema; no mOS nenhum pedido chega
    public var responseStream: IntentResponseStream<_ModelDelegationOutput> {
        get throws { throw _mosSemPedidoDeModelo() }
    }
}

extension _ModelDelegationIntent {
    /// o intent que o sistema abre ao fim do pedido; fora de um pedido do sistema não há a quem entregá-lo
    public func setOpensIntent(_ opensIntent: some AppIntent) async throws { throw _mosSemPedidoDeModelo() }
}

extension _ModelDelegationIntent {
    /// o mOS não tem a Apple Intelligence: o recurso não está disponível neste aparelho
    @MainActor public static var enabledStatus: _ModelDelegationIntentEnabledStatus { .unavailable(reasons: .deviceNotEligible) }
}

public enum _ModelDelegationIntentEnabledStatus: Hashable, Sendable {
    public enum UnavailableReason: Hashable, Sendable {
        case appleIntelligenceNotEnabled
        case deviceNotEligible
        case appleIntelligenceAssetsNotReady
        case restricted
        case unknown
    }
    case enabled
    case notEnabled
    case unavailable(reasons: _ModelDelegationIntentEnabledStatus.UnavailableReason)
}
