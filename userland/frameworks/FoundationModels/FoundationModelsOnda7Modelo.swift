// mOS — FoundationModels: SystemLanguageModel. O mOS não tem o modelo de linguagem do sistema, então o modelo fica
// no estado que o macOS informa num aparelho sem Apple Intelligence: availability == .unavailable(.deviceNotEligible),
// nenhuma língua suportada, e o que precisa do modelo (contagem de tokens, adaptadores) lança o erro documentado.

import Foundation
import Observation

public final class SystemLanguageModel: Sendable {
    let casoDeUso: UseCase
    let guarda: Guardrails
    let adaptador: String?

    init(casoDeUso: UseCase, guarda: Guardrails, adaptador: String?) {
        self.casoDeUso = casoDeUso
        self.guarda = guarda
        self.adaptador = adaptador
    }
}

extension SystemLanguageModel {
    /// Sem o modelo no sistema: o mesmo estado de um aparelho que não pode rodar o Apple Intelligence.
    public final var availability: SystemLanguageModel.Availability { .unavailable(.deviceNotEligible) }

    public final var isAvailable: Bool { availability == .available }
}

extension SystemLanguageModel {
    public struct UseCase: Sendable, Equatable {
        let nome: String

        public static let general = UseCase(nome: "general")
        public static let contentTagging = UseCase(nome: "contentTagging")

        public static func == (a: SystemLanguageModel.UseCase, b: SystemLanguageModel.UseCase) -> Bool { a.nome == b.nome }
    }
}

extension SystemLanguageModel: Observation.Observable {}

extension SystemLanguageModel {
    public struct Guardrails: Sendable {
        let permissivo: Bool
    }
}

extension SystemLanguageModel.Guardrails {
    // computadas: o valor é imutável e barato, e assim o descritor de propriedade sai como no SDK
    public static var `default`: SystemLanguageModel.Guardrails { SystemLanguageModel.Guardrails(permissivo: false) }
    public static var permissiveContentTransformations: SystemLanguageModel.Guardrails {
        SystemLanguageModel.Guardrails(permissivo: true)
    }
}

extension SystemLanguageModel {
    @frozen public enum Availability: Equatable, Sendable {
        case available
        case unavailable(SystemLanguageModel.Availability.UnavailableReason)
    }
}

extension SystemLanguageModel.Availability {
    public enum UnavailableReason: Equatable, Sendable, Hashable {
        case deviceNotEligible
        case appleIntelligenceNotEnabled
        case modelNotReady
    }
}

func erroSemModelo(_ o_que: String) -> LanguageModelSession.GenerationError {
    .assetsUnavailable(.init(debugDescription: "\(o_que): o modelo de linguagem do sistema não está disponível neste aparelho"))
}

extension SystemLanguageModel {
    static let padrao = SystemLanguageModel(casoDeUso: .general, guarda: .default, adaptador: nil)

    public static var `default`: SystemLanguageModel { padrao }

    public convenience init(useCase: SystemLanguageModel.UseCase = .general,
                            guardrails: SystemLanguageModel.Guardrails = Guardrails.default) {
        self.init(casoDeUso: useCase, guarda: guardrails, adaptador: nil)
    }

    public convenience init(adapter: SystemLanguageModel.Adapter, guardrails: SystemLanguageModel.Guardrails = .default) {
        self.init(casoDeUso: .general, guarda: guardrails, adaptador: adapter.nome)
    }

    /// Sem modelo, nenhuma língua.
    public final var supportedLanguages: Set<Locale.Language> { [] }

    public final func supportsLocale(_ locale: Locale = Locale.current) -> Bool {
        supportedLanguages.contains(locale.language)
    }
}

extension SystemLanguageModel {
    nonisolated(nonsending) public final func tokenCount(for prompt: some PromptRepresentable) async throws -> Int {
        throw erroSemModelo("tokenCount(for:)")
    }

    nonisolated(nonsending) public final func tokenCount(for instructions: Instructions) async throws -> Int {
        throw erroSemModelo("tokenCount(for:)")
    }

    nonisolated(nonsending) public final func tokenCount(for tools: [any Tool]) async throws -> Int {
        throw erroSemModelo("tokenCount(for:)")
    }

    nonisolated(nonsending) public final func tokenCount(for schema: GenerationSchema) async throws -> Int {
        throw erroSemModelo("tokenCount(for:)")
    }

    nonisolated(nonsending) public final func tokenCount(for transcriptEntries: some Collection<Transcript.Entry>) async throws -> Int {
        throw erroSemModelo("tokenCount(for:)")
    }
}

extension SystemLanguageModel {
    /// O tamanho da janela de contexto do modelo do sistema (4096 tokens, o valor que a própria interface usa).
    public final var contextSize: Int { _contextSize }

    @usableFromInline
    final internal var _contextSize: Int { 4096 }
}

extension SystemLanguageModel {
    /// Adaptadores treinados para o modelo do sistema. Sem o modelo no mOS nenhum adaptador carrega: os inits
    /// lançam o AssetError do framework.
    public struct Adapter {
        let nome: String
        let metadados: [String: Any]
    }
}

extension SystemLanguageModel.Adapter {
    public var creatorDefinedMetadata: [String: Any] { metadados }
}

extension SystemLanguageModel.Adapter {
    public init(fileURL: URL) throws {
        let ctx = AssetError.Context(debugDescription:
            "não foi possível carregar o adaptador \(fileURL.lastPathComponent): o modelo de linguagem do sistema não está disponível")
        throw AssetError.invalidAsset(ctx)
    }

    public init(name: String) throws {
        throw AssetError.compatibleAdapterNotFound(.init(debugDescription:
            "nenhum adaptador \"\(name)\" compatível com o modelo do sistema (o modelo não está disponível)"))
    }

    @concurrent public func compile() async throws {
        throw AssetError.invalidAsset(.init(debugDescription: "o adaptador \(nome) não pode ser compilado sem o modelo do sistema"))
    }

    /// Sem o modelo não há adaptador compatível instalado.
    public static func compatibleAdapterIdentifiers(name: String) -> [String] { [] }

    /// Nenhum adaptador instalado: não há nada obsoleto para remover.
    public static func removeObsoleteAdapters() throws {}
}

extension SystemLanguageModel.Adapter {
    public enum AssetError: Error, LocalizedError {
        case invalidAsset(SystemLanguageModel.Adapter.AssetError.Context)
        case invalidAdapterName(SystemLanguageModel.Adapter.AssetError.Context)
        case compatibleAdapterNotFound(SystemLanguageModel.Adapter.AssetError.Context)
    }
}

extension SystemLanguageModel.Adapter.AssetError {
    public struct Context: Sendable {
        public let debugDescription: String

        public init(debugDescription: String) { self.debugDescription = debugDescription }
    }
}

extension SystemLanguageModel.Adapter.AssetError {
    var contexto: Context {
        switch self {
        case .invalidAsset(let c), .invalidAdapterName(let c), .compatibleAdapterNotFound(let c): return c
        }
    }

    public var errorDescription: String? { "Adaptador inválido: \(contexto.debugDescription)" }

    public var recoverySuggestion: String? {
        switch self {
        case .invalidAsset: return "Confira se o arquivo é um adaptador para a versão do modelo do sistema."
        case .invalidAdapterName: return "Use o nome com que o adaptador foi registrado."
        case .compatibleAdapterNotFound: return "Baixe um adaptador compatível com a versão do modelo do sistema."
        }
    }
}

extension SystemLanguageModel {
    public enum Error: LocalizedError {
        case assetsUnavailable(SystemLanguageModel.Error.AssetsUnavailable)

        public var errorDescription: String? {
            switch self {
            case .assetsUnavailable(let a): return "Os recursos do modelo não estão disponíveis: \(a.debugDescription)"
            }
        }
    }
}

extension SystemLanguageModel.Error: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .assetsUnavailable(let a): return "assetsUnavailable(\(a.debugDescription))"
        }
    }
}

extension SystemLanguageModel.Error {
    public struct AssetsUnavailable: Sendable {
        public var debugDescription: String

        public init(debugDescription: String) { self.debugDescription = debugDescription }
    }
}
