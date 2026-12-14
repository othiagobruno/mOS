// mOS — FoundationModels (macOS 27): o protocolo LanguageModel, as capacidades, o LanguageModelError, o
// LanguageModelExecutor com o canal de geração e o pedido, o SystemLanguageModel e o PrivateCloudComputeLanguageModel
// como modelos. Nomes e assinaturas do FoundationModels.swiftinterface do SDK; o código é do mOS.
//
// Comportamento:
//   - O mOS não tem o modelo do sistema nem o Private Cloud Compute. O executor do SystemLanguageModel lança
//     GenerationError.assetsUnavailable (o mesmo erro da sessão); o do Private Cloud Compute lança
//     PrivateCloudComputeLanguageModel.Error.serviceUnavailable, e o modelo informa .unavailable(.deviceNotEligible).
//   - Um modelo do próprio app (um tipo que conforma a LanguageModel com o seu Executor) funciona de verdade: a
//     LanguageModelSession monta o LanguageModelExecutorGenerationRequest, chama o respond(to:model:streamingInto:) do
//     executor e lê os eventos do canal (FoundationModelsOnda11Executor.swift).
//   - Capacidades e nomes das variantes: os que o FoundationModels do macOS 27.2 informa.

import Foundation
import UniformTypeIdentifiers
import Observation

// MARK: - LanguageModel

public protocol LanguageModel: Sendable {
    associatedtype Executor: LanguageModelExecutor where Self == Self.Executor.Model
    var capabilities: LanguageModelCapabilities { get }
    var executorConfiguration: Self.Executor.Configuration { get }
    nonisolated(nonsending) func supportsDataAttachmentType(_ type: UTType) async throws -> Bool
    nonisolated(nonsending) func supportsDataEntryType(_ type: UTType) async throws -> Bool
}

extension LanguageModel {
    /// Por omissão um modelo aceita anexos de dados só se declarar a capacidade de visão e o tipo for imagem; o
    /// modelo que aceita outros tipos responde por conta própria.
    nonisolated(nonsending) public func supportsDataAttachmentType(_ type: UTType) async throws -> Bool {
        capabilities.contains(.vision) && type.conforms(to: .image)
    }

    /// Por omissão nenhuma entrada de dados é aceita: o modelo que as entende diz quais.
    nonisolated(nonsending) public func supportsDataEntryType(_ type: UTType) async throws -> Bool {
        _ = type
        return false
    }
}

// MARK: - LanguageModelCapabilities

public struct LanguageModelCapabilities: Sendable {
    let conjunto: Set<LanguageModelCapabilities.Capability>

    public init(_ capabilities: [LanguageModelCapabilities.Capability]) {
        conjunto = Set(capabilities)
    }
}

extension LanguageModelCapabilities {
    public func contains(_ capability: LanguageModelCapabilities.Capability) -> Bool {
        conjunto.contains(capability)
    }
}

extension LanguageModelCapabilities {
    public struct Capability: Sendable, Hashable {
        let nome: String

        public static func == (a: LanguageModelCapabilities.Capability, b: LanguageModelCapabilities.Capability) -> Bool {
            a.nome == b.nome
        }

        public func hash(into hasher: inout Hasher) { hasher.combine(nome) }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }
}

extension LanguageModelCapabilities.Capability {
    public static var vision: LanguageModelCapabilities.Capability { .init(nome: "vision") }
    public static var guidedGeneration: LanguageModelCapabilities.Capability { .init(nome: "guidedGeneration") }
    public static var reasoning: LanguageModelCapabilities.Capability { .init(nome: "reasoning") }
    public static var toolCalling: LanguageModelCapabilities.Capability { .init(nome: "toolCalling") }
}

// MARK: - LanguageModelError

public enum LanguageModelError: LocalizedError {
    case contextSizeExceeded(LanguageModelError.ContextSizeExceeded)
    case rateLimited(LanguageModelError.RateLimited)
    case guardrailViolation(LanguageModelError.GuardrailViolation)
    case refusal(LanguageModelError.Refusal)
    case unsupportedCapability(LanguageModelError.UnsupportedCapability)
    case unsupportedTranscriptContent(LanguageModelError.UnsupportedTranscriptContent)
    case unsupportedGenerationGuide(LanguageModelError.UnsupportedGenerationGuide)
    case unsupportedLanguageOrLocale(LanguageModelError.UnsupportedLanguageOrLocale)
    case timeout(LanguageModelError.Timeout)
}

extension LanguageModelError {
    public struct ContextSizeExceeded: Sendable {
        public var contextSize: Int
        public var tokenCount: Int
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(contextSize: Int, tokenCount: Int, debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.contextSize = contextSize
            self.tokenCount = tokenCount
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct RateLimited: Sendable {
        public var resetDate: Date?
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(resetDate: Date?, debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.resetDate = resetDate
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct GuardrailViolation: Sendable {
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct Refusal: Sendable {
        let textoExplicacao: String
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(explanation: String, debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.textoExplicacao = explanation
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct UnsupportedCapability: Sendable {
        public var capability: LanguageModelCapabilities.Capability
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(capability: LanguageModelCapabilities.Capability, debugDescription: String,
                    metadata: [String: any Sendable] = [:]) {
            self.capability = capability
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct UnsupportedTranscriptContent: Sendable {
        public var unsupportedContent: [Transcript.Entry]
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(unsupportedContent: [Transcript.Entry], debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.unsupportedContent = unsupportedContent
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct UnsupportedGenerationGuide: Sendable {
        public var schemaName: String?
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(schemaName: String?, debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.schemaName = schemaName
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct UnsupportedLanguageOrLocale: Sendable {
        public var languageCode: Locale.LanguageCode
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(languageCode: Locale.LanguageCode, debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.languageCode = languageCode
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError {
    public struct Timeout: Sendable {
        public var debugDescription: String
        public var metadata: [String: any Sendable]

        public init(debugDescription: String, metadata: [String: any Sendable] = [:]) {
            self.debugDescription = debugDescription
            self.metadata = metadata
        }
    }
}

extension LanguageModelError: CustomDebugStringConvertible {
    /// O debugDescription do caso, como no macOS.
    public var debugDescription: String {
        switch self {
        case .contextSizeExceeded(let c): return c.debugDescription
        case .rateLimited(let c): return c.debugDescription
        case .guardrailViolation(let c): return c.debugDescription
        case .refusal(let c): return c.debugDescription
        case .unsupportedCapability(let c): return c.debugDescription
        case .unsupportedTranscriptContent(let c): return c.debugDescription
        case .unsupportedGenerationGuide(let c): return c.debugDescription
        case .unsupportedLanguageOrLocale(let c): return c.debugDescription
        case .timeout(let c): return c.debugDescription
        }
    }
}

extension LanguageModelError {
    public var errorDescription: String? {
        switch self {
        case .contextSizeExceeded: return "O transcript da sessão passou do tamanho de contexto do modelo."
        case .rateLimited: return "A sessão atingiu o limite de pedidos."
        case .guardrailViolation: return "As proteções de segurança do modelo foram acionadas."
        case .refusal: return "O modelo se recusou a responder."
        case .unsupportedCapability: return "O modelo não tem a capacidade pedida."
        case .unsupportedTranscriptContent: return "O prompt tem conteúdo que o modelo não consegue processar."
        case .unsupportedGenerationGuide: return "Foi usada uma guia de geração que o modelo não suporta."
        case .unsupportedLanguageOrLocale: return "Foi pedida uma resposta numa língua ou região que o modelo não suporta."
        case .timeout: return "O pedido passou do tempo limite."
        }
    }
}

extension LanguageModelError.Refusal {
    /// A explicação que o modelo deu para a recusa, como uma resposta de texto.
    nonisolated(nonsending) public var explanation: LanguageModelSession.Response<String> {
        get async throws { LanguageModelSession.Response<String>.deTexto(textoExplicacao) }
    }

    /// A mesma explicação como fluxo: um único snapshot com o texto inteiro.
    public var explanationStream: LanguageModelSession.ResponseStream<String> {
        let r = LanguageModelSession.Response<String>.deTexto(textoExplicacao)
        return LanguageModelSession.ResponseStream<String>(pronta: r)
    }
}

extension LanguageModelSession.Response where Content == String {
    /// Uma resposta de texto sem entradas no transcript e sem uso de tokens.
    static func deTexto(_ texto: String) -> LanguageModelSession.Response<String> {
        LanguageModelSession.Response<String>(content: texto, rawContent: GeneratedContent(texto), transcriptEntries: [][...],
                                              usage: .zero)
    }
}

extension LanguageModelSession.Usage {
    static var zero: LanguageModelSession.Usage {
        LanguageModelSession.Usage(input: .init(totalTokenCount: 0, cachedTokenCount: 0),
                                   output: .init(totalTokenCount: 0, reasoningTokenCount: 0))
    }
}

// MARK: - LanguageModelExecutor

public protocol LanguageModelExecutor: Sendable {
    associatedtype Configuration: Hashable, Sendable
    associatedtype Model: LanguageModel
    func prewarm(model: Self.Model, transcript: Transcript)
    init(configuration: Self.Configuration) throws
    nonisolated(nonsending) func respond(to request: LanguageModelExecutorGenerationRequest, model: Self.Model,
                                         streamingInto channel: LanguageModelExecutorGenerationChannel) async throws
}

extension LanguageModelExecutor {
    /// Por omissão o executor não carrega nada antes do primeiro pedido.
    public func prewarm(model: Self.Model, transcript: Transcript) {
        _ = (model, transcript)
    }
}

// MARK: - LanguageModelExecutorGenerationRequest

public struct LanguageModelExecutorGenerationRequest: Sendable {
    public var id: UUID
    public var transcript: Transcript
    public var enabledToolDefinitions: [Transcript.ToolDefinition]
    public var schema: GenerationSchema?
    public var generationOptions: GenerationOptions
    public var contextOptions: ContextOptions
    public var metadata: [String: GeneratedContent]
}

extension LanguageModelExecutorGenerationRequest {
    public init(id: UUID, transcript: Transcript, enabledTools: [Transcript.ToolDefinition], schema: GenerationSchema? = nil,
                generationOptions: GenerationOptions, contextOptions: ContextOptions,
                metadata: [String: any ConvertibleToGeneratedContent]) {
        self.id = id
        self.transcript = transcript
        self.enabledToolDefinitions = enabledTools
        self.schema = schema
        self.generationOptions = generationOptions
        self.contextOptions = contextOptions
        self.metadata = metadadosGerados(metadata)
    }
}

// MARK: - SystemLanguageModel como LanguageModel

extension SystemLanguageModel: LanguageModel {
    /// As capacidades do modelo do sistema no macOS 27.2: visão, geração guiada e ferramentas, sem raciocínio.
    public final var capabilities: LanguageModelCapabilities {
        LanguageModelCapabilities([.vision, .guidedGeneration, .toolCalling])
    }

    public final var executorConfiguration: SystemLanguageModel.Executor.Configuration {
        SystemLanguageModel.Executor.Configuration(casoDeUso: casoDeUso.nome, permissivo: guarda.permissivo,
                                                   adaptador: adaptador)
    }
}

extension SystemLanguageModel {
    public struct Executor: LanguageModelExecutor {
        public typealias Model = SystemLanguageModel

        let configuracao: SystemLanguageModel.Executor.Configuration

        public init(configuration: SystemLanguageModel.Executor.Configuration) {
            configuracao = configuration
        }

        /// Sem o modelo no sistema não há o que carregar.
        public func prewarm(model: SystemLanguageModel.Executor.Model, transcript: Transcript) {
            _ = (model, transcript)
        }

        /// Sem o modelo do sistema no mOS, o pedido termina com o erro de recursos indisponíveis, sem eventos.
        nonisolated(nonsending) public func respond(to request: LanguageModelExecutorGenerationRequest, model: SystemLanguageModel,
                                                    streamingInto channel: LanguageModelExecutorGenerationChannel) async throws {
            _ = (request, model, channel)
            throw erroSemModelo("SystemLanguageModel.Executor.respond")
        }
    }
}

extension SystemLanguageModel.Executor {
    public struct Configuration: Hashable & Sendable {
        let casoDeUso: String
        let permissivo: Bool
        let adaptador: String?

        public static func == (a: SystemLanguageModel.Executor.Configuration, b: SystemLanguageModel.Executor.Configuration) -> Bool {
            a.casoDeUso == b.casoDeUso && a.permissivo == b.permissivo && a.adaptador == b.adaptador
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(casoDeUso)
            hasher.combine(permissivo)
            hasher.combine(adaptador)
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }
}

extension SystemLanguageModel {
    /// A variante do modelo do sistema que o caso de uso usa; no macOS 27.2 o modelo padrão é o AFM 3 Core Advanced.
    public final var variant: SystemLanguageModel.Variant {
        casoDeUso == .contentTagging ? .core3 : .coreAdvanced3
    }
}

extension SystemLanguageModel {
    public struct Variant: Sendable, Hashable {
        public let displayName: String

        public static func == (a: SystemLanguageModel.Variant, b: SystemLanguageModel.Variant) -> Bool {
            a.displayName == b.displayName
        }

        public func hash(into hasher: inout Hasher) { hasher.combine(displayName) }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }

        /// Os nomes que o FoundationModels do macOS 27.2 informa.
        public static var core3: SystemLanguageModel.Variant { Variant(displayName: "AFM 3 Core") }
        public static var coreAdvanced3: SystemLanguageModel.Variant { Variant(displayName: "AFM 3 Core Advanced") }
    }
}

// MARK: - PrivateCloudComputeLanguageModel

public final class PrivateCloudComputeLanguageModel: Sendable {
    public init() {}
}

extension PrivateCloudComputeLanguageModel {
    /// O mOS não tem acesso ao Private Cloud Compute: o mesmo estado de um aparelho sem direito ao serviço.
    public final var availability: PrivateCloudComputeLanguageModel.Availability { .unavailable(.deviceNotEligible) }

    /// Sem uso do serviço, a cota fica abaixo do limite, sem data de renovação nem sugestão de aumento.
    public final var quotaUsage: PrivateCloudComputeLanguageModel.QuotaUsage {
        QuotaUsage(status: .belowLimit(.init(isApproachingLimit: false)), limitIncreaseSuggestion: nil, resetDate: nil)
    }

    public final var isAvailable: Bool { availability == .available }
}

extension PrivateCloudComputeLanguageModel {
    @frozen public enum Availability: Equatable, Sendable {
        case available
        case unavailable(PrivateCloudComputeLanguageModel.Availability.UnavailableReason)

        public static func == (a: PrivateCloudComputeLanguageModel.Availability, b: PrivateCloudComputeLanguageModel.Availability) -> Bool {
            switch (a, b) {
            case (.available, .available): return true
            case (.unavailable(let x), .unavailable(let y)): return x == y
            default: return false
            }
        }
    }
}

extension PrivateCloudComputeLanguageModel.Availability {
    public enum UnavailableReason: Equatable, Sendable {
        case deviceNotEligible
        case systemNotReady

        public static func == (a: PrivateCloudComputeLanguageModel.Availability.UnavailableReason,
                               b: PrivateCloudComputeLanguageModel.Availability.UnavailableReason) -> Bool {
            switch (a, b) {
            case (.deviceNotEligible, .deviceNotEligible), (.systemNotReady, .systemNotReady): return true
            default: return false
            }
        }

        public func hash(into hasher: inout Hasher) {
            switch self {
            case .deviceNotEligible: hasher.combine(0)
            case .systemNotReady: hasher.combine(1)
            }
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }
}

extension PrivateCloudComputeLanguageModel: Observation.Observable {}

extension PrivateCloudComputeLanguageModel: LanguageModel {
    /// As capacidades que o macOS 27.2 informa para o Private Cloud Compute: visão, geração guiada, raciocínio e
    /// ferramentas.
    public final var capabilities: LanguageModelCapabilities {
        LanguageModelCapabilities([.vision, .guidedGeneration, .reasoning, .toolCalling])
    }

    public final var executorConfiguration: PrivateCloudComputeLanguageModel.Executor.Configuration {
        PrivateCloudComputeLanguageModel.Executor.Configuration(servico: "privateCloudCompute")
    }
}

extension PrivateCloudComputeLanguageModel {
    public struct Executor: LanguageModelExecutor {
        public typealias Model = PrivateCloudComputeLanguageModel

        let configuracao: PrivateCloudComputeLanguageModel.Executor.Configuration

        public init(configuration: PrivateCloudComputeLanguageModel.Executor.Configuration) {
            configuracao = configuration
        }

        /// Sem o serviço não há conexão a abrir antes do primeiro pedido.
        public func prewarm(model: PrivateCloudComputeLanguageModel.Executor.Model, transcript: Transcript) {
            _ = (model, transcript)
        }

        /// Sem o Private Cloud Compute no mOS, o pedido termina com serviceUnavailable.
        nonisolated(nonsending) public func respond(to request: LanguageModelExecutorGenerationRequest,
                                                    model: PrivateCloudComputeLanguageModel,
                                                    streamingInto channel: LanguageModelExecutorGenerationChannel) async throws {
            _ = (request, model, channel)
            throw PrivateCloudComputeLanguageModel.Error.semServico("PrivateCloudComputeLanguageModel.Executor.respond")
        }
    }
}

extension PrivateCloudComputeLanguageModel.Executor {
    public struct Configuration: Hashable & Sendable {
        let servico: String

        public static func == (a: PrivateCloudComputeLanguageModel.Executor.Configuration,
                               b: PrivateCloudComputeLanguageModel.Executor.Configuration) -> Bool {
            a.servico == b.servico
        }

        public func hash(into hasher: inout Hasher) { hasher.combine(servico) }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }
}

extension PrivateCloudComputeLanguageModel {
    /// O tamanho de contexto vem do serviço; sem ele, serviceUnavailable.
    nonisolated(nonsending) public final var contextSize: Int {
        get async throws { throw PrivateCloudComputeLanguageModel.Error.semServico("contextSize") }
    }
}

extension PrivateCloudComputeLanguageModel {
    /// As línguas vêm do serviço; sem ele, serviceUnavailable.
    nonisolated(nonsending) public final var supportedLanguages: Set<Locale.Language> {
        get async throws { throw PrivateCloudComputeLanguageModel.Error.semServico("supportedLanguages") }
    }

    nonisolated(nonsending) public final func supportsLocale(_ locale: Locale = Locale.current) async throws -> Bool {
        _ = locale
        throw PrivateCloudComputeLanguageModel.Error.semServico("supportsLocale")
    }
}

extension PrivateCloudComputeLanguageModel {
    public enum Error: Swift.Error, LocalizedError {
        case networkFailure(PrivateCloudComputeLanguageModel.Error.NetworkFailure)
        case quotaLimitReached(PrivateCloudComputeLanguageModel.Error.QuotaLimitReached)
        case serviceUnavailable(PrivateCloudComputeLanguageModel.Error.ServiceUnavailable)

        public var errorDescription: String? {
            switch self {
            case .networkFailure: return "Houve uma falha de rede. Tente de novo."
            case .quotaLimitReached: return "A sua cota acabou. Tente de novo mais tarde."
            case .serviceUnavailable: return "O serviço não está disponível. Tente de novo mais tarde."
            }
        }

        static func semServico(_ o_que: String) -> PrivateCloudComputeLanguageModel.Error {
            .serviceUnavailable(.init(debugDescription: "\(o_que): o Private Cloud Compute não está disponível neste aparelho"))
        }
    }
}

extension PrivateCloudComputeLanguageModel.Error: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .networkFailure(let c): return c.debugDescription
        case .quotaLimitReached(let c): return c.debugDescription
        case .serviceUnavailable(let c): return c.debugDescription
        }
    }
}

extension PrivateCloudComputeLanguageModel.Error {
    public struct NetworkFailure: Sendable {
        public var debugDescription: String

        public init(debugDescription: String) {
            self.debugDescription = debugDescription
        }
    }
}

extension PrivateCloudComputeLanguageModel.Error {
    public struct QuotaLimitReached: Sendable {
        public var limitIncreaseSuggestion: PrivateCloudComputeLanguageModel.QuotaUsage.LimitIncreaseSuggestion?
        public var resetDate: Date?
        public var debugDescription: String

        public init(limitIncreaseSuggestion: PrivateCloudComputeLanguageModel.QuotaUsage.LimitIncreaseSuggestion? = nil,
                    resetDate: Date? = nil, debugDescription: String) {
            self.limitIncreaseSuggestion = limitIncreaseSuggestion
            self.resetDate = resetDate
            self.debugDescription = debugDescription
        }
    }
}

extension PrivateCloudComputeLanguageModel.Error {
    public struct ServiceUnavailable: Sendable {
        public var debugDescription: String

        public init(debugDescription: String) {
            self.debugDescription = debugDescription
        }
    }
}

extension PrivateCloudComputeLanguageModel {
    public struct QuotaUsage: Sendable {
        public var status: PrivateCloudComputeLanguageModel.QuotaUsage.Status
        public var limitIncreaseSuggestion: PrivateCloudComputeLanguageModel.QuotaUsage.LimitIncreaseSuggestion?
        public var resetDate: Date?

        public var isLimitReached: Bool {
            if case .limitReached = status { return true }
            return false
        }
    }
}

extension PrivateCloudComputeLanguageModel.QuotaUsage {
    public enum Status: Sendable {
        case belowLimit(PrivateCloudComputeLanguageModel.QuotaUsage.Status.BelowLimit)
        case limitReached(PrivateCloudComputeLanguageModel.QuotaUsage.Status.LimitReached)
    }
}

extension PrivateCloudComputeLanguageModel.QuotaUsage.Status {
    public struct BelowLimit: Sendable {
        public var isApproachingLimit: Bool
    }
}

extension PrivateCloudComputeLanguageModel.QuotaUsage.Status {
    public struct LimitReached: Sendable {}
}

extension PrivateCloudComputeLanguageModel.QuotaUsage {
    /// A oferta de aumentar a cota; quem a cria diz o que mostrar. O mOS não cria nenhuma (não há cota a aumentar).
    public struct LimitIncreaseSuggestion: Sendable {
        let mostrar: @Sendable () -> Void

        public func show() {
            mostrar()
        }
    }
}
