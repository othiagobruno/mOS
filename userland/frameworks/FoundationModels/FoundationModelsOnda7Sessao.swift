// mOS — FoundationModels: LanguageModelSession, GenerationOptions, ContextOptions, Tool, os erros e o feedback.
// A sessão monta o Transcript (instruções, definições das ferramentas, prompts) como no macOS. Sem o modelo do
// sistema no mOS, cada pedido termina com LanguageModelSession.GenerationError.assetsUnavailable — o erro que o
// macOS 26 lança quando os recursos do modelo não existem, e o que os apps compilados com o SDK 26 tratam.

import Foundation
import Observation

// MARK: - GenerationOptions

public struct GenerationOptions: Sendable, Equatable {
    public var sampling: GenerationOptions.SamplingMode?
    public var temperature: Double?
    public var maximumResponseTokens: Int?
    public var toolCallingMode: GenerationOptions.ToolCallingMode?

    public init(samplingMode: GenerationOptions.SamplingMode? = nil, temperature: Double? = nil,
                maximumResponseTokens: Int? = nil) {
        self.init(sampling: samplingMode, temperature: temperature, maximumResponseTokens: maximumResponseTokens)
    }

    public static func == (a: GenerationOptions, b: GenerationOptions) -> Bool {
        a.sampling == b.sampling && a.temperature == b.temperature && a.maximumResponseTokens == b.maximumResponseTokens
            && a.toolCallingMode == b.toolCallingMode
    }
}

extension GenerationOptions {
    public var samplingMode: GenerationOptions.SamplingMode? {
        get { sampling }
        set { sampling = newValue }
    }
}

extension GenerationOptions {
    public init(samplingMode: GenerationOptions.SamplingMode? = nil, temperature: Double? = nil,
                maximumResponseTokens: Int? = nil, toolCallingMode: GenerationOptions.ToolCallingMode?) {
        self.init(sampling: samplingMode, temperature: temperature, maximumResponseTokens: maximumResponseTokens)
        self.toolCallingMode = toolCallingMode
    }
}

extension GenerationOptions {
    public init(sampling: GenerationOptions.SamplingMode?, temperature: Double? = nil, maximumResponseTokens: Int? = nil) {
        self.sampling = sampling
        self.temperature = temperature
        self.maximumResponseTokens = maximumResponseTokens
        self.toolCallingMode = nil
    }
}

extension GenerationOptions {
    public struct SamplingMode: Sendable, Equatable {
        public let kind: GenerationOptions.SamplingMode.Kind

        public static func == (a: GenerationOptions.SamplingMode, b: GenerationOptions.SamplingMode) -> Bool { a.kind == b.kind }
    }
}

extension GenerationOptions.SamplingMode {
    public static var greedy: GenerationOptions.SamplingMode { GenerationOptions.SamplingMode(kind: .greedy) }

    public static func random(top k: Int, seed: UInt64? = nil) -> GenerationOptions.SamplingMode {
        GenerationOptions.SamplingMode(kind: .randomTopK(k, seed: seed))
    }

    public static func random(probabilityThreshold: Double, seed: UInt64? = nil) -> GenerationOptions.SamplingMode {
        GenerationOptions.SamplingMode(kind: .randomProbabilityThreshold(probabilityThreshold, seed: seed))
    }
}

extension GenerationOptions.SamplingMode {
    public enum Kind: Sendable, Equatable {
        case greedy
        case randomTopK(_: Int, seed: UInt64?)
        case randomProbabilityThreshold(_: Double, seed: UInt64?)
    }
}

extension GenerationOptions {
    public struct ToolCallingMode: Sendable, Equatable {
        public var kind: GenerationOptions.ToolCallingMode.Kind

        public static let allowed = ToolCallingMode(kind: .allowed)
        public static let required = ToolCallingMode(kind: .required)
        public static let disallowed = ToolCallingMode(kind: .disallowed)

        public static func == (a: GenerationOptions.ToolCallingMode, b: GenerationOptions.ToolCallingMode) -> Bool {
            a.kind == b.kind
        }
    }
}

extension GenerationOptions.ToolCallingMode {
    public enum Kind: Sendable, Equatable, Hashable {
        case allowed
        case required
        case disallowed
    }
}

// MARK: - ContextOptions

public struct ContextOptions: Sendable, Equatable {
    public var includeSchemaInPrompt: Bool?
    public var reasoningLevel: ContextOptions.ReasoningLevel?

    public init(includeSchemaInPrompt: Bool? = nil, reasoningLevel: ContextOptions.ReasoningLevel? = nil) {
        self.includeSchemaInPrompt = includeSchemaInPrompt
        self.reasoningLevel = reasoningLevel
    }
}

extension ContextOptions {
    public enum ReasoningLevel: Sendable, Equatable {
        case light
        case moderate
        case deep
        case custom(String)
    }
}

// MARK: - Tool

public protocol Tool<Arguments, Output>: Sendable {
    associatedtype Output: PromptRepresentable
    associatedtype Arguments: ConvertibleFromGeneratedContent
    var name: String { get }
    var description: String { get }
    var parameters: GenerationSchema { get }
    var includesSchemaInInstructions: Bool { get }
    @concurrent func call(arguments: Self.Arguments) async throws -> Self.Output
}

extension Tool {
    /// O nome do tipo, como no macOS.
    public var name: String { String(describing: Self.self) }

    public var includesSchemaInInstructions: Bool { true }
}

extension Tool where Self.Arguments: Generable {
    public var parameters: GenerationSchema { Arguments.generationSchema }
}

// MARK: - LanguageModelSession

public final class LanguageModelSession {
    let modelo: SystemLanguageModel
    let ferramentas: [any Tool]
    var _transcript: Transcript
    var politica: TranscriptErrorHandlingPolicy?
    var respondendo = false
    var _uso: Usage
    /// estado do macOS 27 (modelo do app, instruções e perfil dinâmicos, propriedades): FoundationModelsOnda11Sessao.swift
    let _onda11 = EstadoSessaoOnda11()

    init(modelo: SystemLanguageModel, ferramentas: [any Tool], transcript: Transcript) {
        self.modelo = modelo
        self.ferramentas = ferramentas
        self._transcript = transcript
        self.politica = nil
        self._uso = Usage(input: .init(totalTokenCount: 0, cachedTokenCount: 0),
                          output: .init(totalTokenCount: 0, reasoningTokenCount: 0))
    }

    convenience init(modelo: SystemLanguageModel, ferramentas: [any Tool], instrucoes: Instructions?) {
        var t = Transcript()
        if instrucoes != nil || !ferramentas.isEmpty {
            let defs = ferramentas.map { Transcript.ToolDefinition(tool: $0) }
            t.append(.instructions(Transcript.Instructions(segments: instrucoes?.segmentos ?? [], toolDefinitions: defs)))
        }
        self.init(modelo: modelo, ferramentas: ferramentas, transcript: t)
    }

    public final var transcript: Transcript {
        get { _transcript }
        _modify { yield &_transcript }
    }
}

extension LanguageModelSession: Observation.Observable {}

extension LanguageModelSession: @unchecked Sendable {}

extension LanguageModelSession {
    public final var transcriptErrorHandlingPolicy: TranscriptErrorHandlingPolicy? {
        get { politica }
        set { politica = newValue }
    }

    public final var isResponding: Bool { respondendo }

    public final var usage: LanguageModelSession.Usage { _uso }
}

extension LanguageModelSession {
    @_disfavoredOverload
    public convenience init(model: SystemLanguageModel = .default, tools: [any Tool] = [], instructions: String? = nil) {
        self.init(modelo: model, ferramentas: tools, instrucoes: instructions.map { Instructions($0) })
    }

    public convenience init(model: SystemLanguageModel = .default, tools: [any Tool] = [],
                            @InstructionsBuilder instructions: () throws -> Instructions) rethrows {
        self.init(modelo: model, ferramentas: tools, instrucoes: try instructions())
    }

    public convenience init(model: SystemLanguageModel = .default, tools: [any Tool] = [], instructions: Instructions? = nil) {
        self.init(modelo: model, ferramentas: tools, instrucoes: instructions)
    }

    public convenience init(model: SystemLanguageModel = .default, tools: [any Tool] = [], transcript: Transcript) {
        self.init(modelo: model, ferramentas: tools, transcript: transcript)
    }
}

extension LanguageModelSession {
    /// Sem o modelo no sistema não há o que carregar antes do primeiro pedido.
    public final func prewarm(promptPrefix: Prompt? = nil) {
        _ = promptPrefix
    }
}

extension LanguageModelSession {
    public struct Response<Content> where Content: Generable {
        public let content: Content
        public let rawContent: GeneratedContent
        public let transcriptEntries: ArraySlice<Transcript.Entry>
        public let usage: LanguageModelSession.Usage
    }
}

extension LanguageModelSession.Response: Sendable where Content: Sendable {}

extension LanguageModelSession {
    public struct Usage: Sendable {
        public var input: LanguageModelSession.Usage.Input
        public var output: LanguageModelSession.Usage.Output
        public var metadata: [String: GeneratedContent]

        public init(input: LanguageModelSession.Usage.Input, output: LanguageModelSession.Usage.Output,
                    metadata: [String: any ConvertibleToGeneratedContent] = [:]) {
            self.input = input
            self.output = output
            self.metadata = metadadosGerados(metadata)
        }
    }
}

extension LanguageModelSession.Usage {
    public struct Input: Sendable {
        public var totalTokenCount: Int
        public var cachedTokenCount: Int

        public init(totalTokenCount: Int, cachedTokenCount: Int) {
            self.totalTokenCount = totalTokenCount
            self.cachedTokenCount = cachedTokenCount
        }
    }
}

extension LanguageModelSession.Usage {
    public struct Output: Sendable {
        public var totalTokenCount: Int
        public var reasoningTokenCount: Int

        public init(totalTokenCount: Int, reasoningTokenCount: Int) {
            self.totalTokenCount = totalTokenCount
            self.reasoningTokenCount = reasoningTokenCount
        }
    }
}

extension LanguageModelSession.Usage {
    public var totalTokenCount: Int { input.totalTokenCount + output.totalTokenCount }
}

extension LanguageModelSession {
    public enum Error: LocalizedError, Hashable {
        case concurrentRequests
        case transcriptMutationWhileResponding
    }
}

extension LanguageModelSession.Error: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .concurrentRequests: return "concurrentRequests"
        case .transcriptMutationWhileResponding: return "transcriptMutationWhileResponding"
        }
    }
}

extension LanguageModelSession.Error {
    public var errorDescription: String? {
        switch self {
        case .concurrentRequests: return "A sessão já está respondendo a outro pedido."
        case .transcriptMutationWhileResponding: return "O Transcript foi alterado enquanto a sessão respondia."
        }
    }
}

// MARK: - pedidos

extension LanguageModelSession {
    /// Registra o prompt no Transcript e devolve o erro do pedido. Sem o modelo do sistema todo pedido falha com
    /// assetsUnavailable; com .revertTranscript o prompt sai de novo do Transcript.
    final func pedir(_ prompt: Prompt, formato: Transcript.ResponseFormat?, opcoes: GenerationOptions,
                     contexto: ContextOptions, metadados: [String: any ConvertibleToGeneratedContent]) -> any Swift.Error {
        if respondendo { return GenerationError.concurrentRequests(.init(debugDescription: "a sessão já está respondendo")) }
        let entrada = Transcript.Prompt(metadata: metadados, segments: prompt.segmentos, options: opcoes,
                                        responseFormat: formato, contextOptions: contexto)
        _transcript.append(.prompt(entrada))
        if politica?.reverte == true, let i = _transcript.entradas.lastIndex(where: { $0.id == entrada.id }) {
            _transcript.entradas.remove(at: i)
        }
        return erroSemModelo("LanguageModelSession.respond")
    }

    final func fluxo<Content: Generable>(_ prompt: Prompt, formato: Transcript.ResponseFormat?, opcoes: GenerationOptions,
                                         contexto: ContextOptions, metadados: [String: any ConvertibleToGeneratedContent])
        -> ResponseStream<Content> {
        fluxoAsync(prompt, formato: formato, opcoes: opcoes, contexto: contexto, metadados: metadados)
    }

    static func contextoComEsquema(_ inclui: Bool) -> ContextOptions { ContextOptions(includeSchemaInPrompt: inclui) }
}

extension LanguageModelSession {
    public final func streamResponse(to prompt: Prompt, options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(prompt, formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    @_disfavoredOverload
    public final func streamResponse(to prompt: String, options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(Prompt(prompt), formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    public final func streamResponse(options: GenerationOptions = GenerationOptions(),
                                     @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(try prompt(), formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    public final func streamResponse(to prompt: Prompt, schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                     options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(prompt, formato: .init(schema: schema), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @_disfavoredOverload
    public final func streamResponse(to prompt: String, schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                     options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(Prompt(prompt), formato: .init(schema: schema), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    public final func streamResponse(schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                     options: GenerationOptions = GenerationOptions(),
                                     @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(try prompt(), formato: .init(schema: schema), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    public final func streamResponse<Content>(to prompt: Prompt, generating type: Content.Type = Content.self,
                                              includeSchemaInPrompt: Bool = true, options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(prompt, formato: .init(type: type), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @_disfavoredOverload
    public final func streamResponse<Content>(to prompt: String, generating type: Content.Type = Content.self,
                                              includeSchemaInPrompt: Bool = true, options: GenerationOptions = GenerationOptions())
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(Prompt(prompt), formato: .init(type: type), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    public final func streamResponse<Content>(generating type: Content.Type = Content.self, includeSchemaInPrompt: Bool = true,
                                              options: GenerationOptions = GenerationOptions(),
                                              @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(try prompt(), formato: .init(type: type), opcoes: options,
              contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    public final func streamResponse(to prompt: Prompt, options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(prompt, formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @_disfavoredOverload
    public final func streamResponse(to prompt: String, options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(Prompt(prompt), formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    public final func streamResponse(options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                     @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<String> {
        fluxo(try prompt(), formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @_disfavoredOverload
    public final func streamResponse(to prompt: Prompt, schema: GenerationSchema, options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(prompt, formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @_disfavoredOverload
    public final func streamResponse(to prompt: String, schema: GenerationSchema, options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(Prompt(prompt), formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @_disfavoredOverload
    public final func streamResponse(schema: GenerationSchema, options: GenerationOptions = GenerationOptions(),
                                     contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                     metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                     @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<GeneratedContent> {
        fluxo(try prompt(), formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    public final func streamResponse<Content>(to prompt: Prompt, generating type: Content.Type = Content.self,
                                              options: GenerationOptions = GenerationOptions(),
                                              contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                              metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(prompt, formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @_disfavoredOverload
    public final func streamResponse<Content>(to prompt: String, generating type: Content.Type = Content.self,
                                              options: GenerationOptions = GenerationOptions(),
                                              contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                              metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(Prompt(prompt), formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    public final func streamResponse<Content>(generating type: Content.Type = Content.self,
                                              options: GenerationOptions = GenerationOptions(),
                                              contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                              metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                              @PromptBuilder prompt: () throws -> Prompt) rethrows
        -> sending LanguageModelSession.ResponseStream<Content> where Content: Generable {
        fluxo(try prompt(), formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    // respond: todas as formas passam por pedir(...) e lançam o erro dele

    @discardableResult
    nonisolated(nonsending) public final func respond(to prompt: Prompt, options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(prompt, formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(to prompt: String, options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(Prompt(prompt), formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond(options: GenerationOptions = GenerationOptions(),
                                                      @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(try prompt(), formato: nil, opcoes: options, contexto: ContextOptions(), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond(to prompt: Prompt, schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                                      options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(prompt, formato: .init(schema: schema), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(to prompt: String, schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                                      options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(Prompt(prompt), formato: .init(schema: schema), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond(schema: GenerationSchema, includeSchemaInPrompt: Bool = true,
                                                      options: GenerationOptions = GenerationOptions(),
                                                      @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(try prompt(), formato: .init(schema: schema), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond<Content>(to prompt: Prompt, generating type: Content.Type = Content.self,
                                                               includeSchemaInPrompt: Bool = true,
                                                               options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(prompt, formato: .init(type: type), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond<Content>(to prompt: String, generating type: Content.Type = Content.self,
                                                               includeSchemaInPrompt: Bool = true,
                                                               options: GenerationOptions = GenerationOptions())
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(Prompt(prompt), formato: .init(type: type), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond<Content>(generating type: Content.Type = Content.self,
                                                               includeSchemaInPrompt: Bool = true,
                                                               options: GenerationOptions = GenerationOptions(),
                                                               @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(try prompt(), formato: .init(type: type), opcoes: options,
                    contexto: Self.contextoComEsquema(includeSchemaInPrompt), metadados: [:])
    }

    @discardableResult
    nonisolated(nonsending) public final func respond(to prompt: Prompt, options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(prompt, formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(to prompt: String, options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(Prompt(prompt), formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult
    nonisolated(nonsending) public final func respond(options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                                      @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<String> {
        return try await pedirAsync(try prompt(), formato: nil, opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(to prompt: Prompt, schema: GenerationSchema,
                                                      options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(prompt, formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(to prompt: String, schema: GenerationSchema,
                                                      options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(Prompt(prompt), formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond(schema: GenerationSchema, options: GenerationOptions = GenerationOptions(),
                                                      contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                      metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                                      @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<GeneratedContent> {
        return try await pedirAsync(try prompt(), formato: .init(schema: schema), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult
    nonisolated(nonsending) public final func respond<Content>(to prompt: Prompt, generating type: Content.Type = Content.self,
                                                               options: GenerationOptions = GenerationOptions(),
                                                               contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                               metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(prompt, formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult @_disfavoredOverload
    nonisolated(nonsending) public final func respond<Content>(to prompt: String, generating type: Content.Type = Content.self,
                                                               options: GenerationOptions = GenerationOptions(),
                                                               contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                               metadata: [String: any ConvertibleToGeneratedContent] = [:])
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(Prompt(prompt), formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }

    @discardableResult
    nonisolated(nonsending) public final func respond<Content>(generating type: Content.Type = Content.self,
                                                               options: GenerationOptions = GenerationOptions(),
                                                               contextOptions: ContextOptions = ContextOptions(includeSchemaInPrompt: true),
                                                               metadata: [String: any ConvertibleToGeneratedContent] = [:],
                                                               @PromptBuilder prompt: () throws -> Prompt)
        async throws -> LanguageModelSession.Response<Content> where Content: Generable {
        return try await pedirAsync(try prompt(), formato: .init(type: type), opcoes: options, contexto: contextOptions, metadados: metadata)
    }
}

// MARK: - ResponseStream

extension LanguageModelSession {
    public struct ResponseStream<Content> where Content: Generable {
        var falha: (any Swift.Error)?
        /// o pedido de verdade (modelo do app ou resposta pronta): FoundationModelsOnda11Sessao.swift
        var produtor: ProdutorResposta<Content>? = nil
    }
}

extension LanguageModelSession.ResponseStream {
    public struct Snapshot {
        public var content: Content.PartiallyGenerated
        public var rawContent: GeneratedContent
        public var transcriptEntries: ArraySlice<Transcript.Entry>
        public var usage: LanguageModelSession.Usage
    }
}

extension LanguageModelSession.ResponseStream: AsyncSequence {
    public typealias Element = LanguageModelSession.ResponseStream<Content>.Snapshot

    public func makeAsyncIterator() -> LanguageModelSession.ResponseStream<Content>.AsyncIterator {
        AsyncIterator(falha: falha, produtor: produtor)
    }

    /// Sem modelo não chega nenhum snapshot: a coleta termina com o erro do pedido.
    nonisolated(nonsending) public func collect() async throws -> sending LanguageModelSession.Response<Content> {
        if let p = produtor { return try await p.executar() }
        throw falha ?? erroSemModelo("ResponseStream.collect")
    }

    @_implements(AsyncSequence, Failure) public typealias __AsyncSequence_Failure = any Swift.Error
}

extension LanguageModelSession.ResponseStream {
    public struct AsyncIterator: AsyncIteratorProtocol {
        var falha: (any Swift.Error)?
        var produtor: ProdutorResposta<Content>? = nil

        public typealias Element = LanguageModelSession.ResponseStream<Content>.Snapshot
        @_implements(AsyncIteratorProtocol, Failure) public typealias __AsyncIteratorProtocol_Failure = any Swift.Error
    }
}

extension LanguageModelSession.ResponseStream.AsyncIterator {
    public mutating func next(isolation actor: isolated (any Actor)? = #isolation) async throws
        -> LanguageModelSession.ResponseStream<Content>.Snapshot? {
        if let p = produtor {
            produtor = nil
            falha = nil
            return try await p.executar().comoSnapshot()
        }
        if let f = falha {
            falha = nil
            throw f
        }
        return nil
    }
}

// MARK: - erros

extension LanguageModelSession {
    public struct ToolCallError: Swift.Error, LocalizedError {
        public var tool: any Tool
        public var underlyingError: any Swift.Error

        public init(tool: any Tool, underlyingError: any Swift.Error) {
            self.tool = tool
            self.underlyingError = underlyingError
        }
    }
}

extension LanguageModelSession.ToolCallError {
    public var errorDescription: String? {
        "A ferramenta \(tool.name) falhou: \(underlyingError.localizedDescription)"
    }
}

extension LanguageModelSession {
    public enum GenerationError: Swift.Error, LocalizedError {
        case exceededContextWindowSize(LanguageModelSession.GenerationError.Context)
        case assetsUnavailable(LanguageModelSession.GenerationError.Context)
        case guardrailViolation(LanguageModelSession.GenerationError.Context)
        case unsupportedGuide(LanguageModelSession.GenerationError.Context)
        case unsupportedLanguageOrLocale(LanguageModelSession.GenerationError.Context)
        case decodingFailure(LanguageModelSession.GenerationError.Context)
        case rateLimited(LanguageModelSession.GenerationError.Context)
        case concurrentRequests(LanguageModelSession.GenerationError.Context)
        case refusal(LanguageModelSession.GenerationError.Refusal, LanguageModelSession.GenerationError.Context)
    }
}

extension LanguageModelSession.GenerationError {
    public struct Context: Sendable {
        public let debugDescription: String

        public init(debugDescription: String) { self.debugDescription = debugDescription }
    }
}

extension LanguageModelSession.GenerationError {
    public struct Refusal: Sendable {
        let entradas: [Transcript.Entry]
    }
}

extension LanguageModelSession.GenerationError.Refusal {
    public init(transcriptEntries: [Transcript.Entry]) { entradas = transcriptEntries }

    /// A explicação da recusa sai do modelo; sem ele, o mesmo erro de recursos indisponíveis.
    nonisolated(nonsending) public var explanation: LanguageModelSession.Response<String> {
        get async throws { throw erroSemModelo("Refusal.explanation") }
    }

    public var explanationStream: LanguageModelSession.ResponseStream<String> {
        LanguageModelSession.ResponseStream<String>(falha: erroSemModelo("Refusal.explanationStream"))
    }
}

extension LanguageModelSession.GenerationError {
    var contexto: Context {
        switch self {
        case .exceededContextWindowSize(let c), .assetsUnavailable(let c), .guardrailViolation(let c),
             .unsupportedGuide(let c), .unsupportedLanguageOrLocale(let c), .decodingFailure(let c),
             .rateLimited(let c), .concurrentRequests(let c), .refusal(_, let c):
            return c
        }
    }

    public var errorDescription: String? {
        switch self {
        case .exceededContextWindowSize: return "O conteúdo passou do tamanho da janela de contexto do modelo."
        case .assetsUnavailable: return "Os recursos do modelo de linguagem não estão disponíveis."
        case .guardrailViolation: return "O pedido foi bloqueado pelas proteções de conteúdo."
        case .unsupportedGuide: return "O esquema usa uma guia de geração que o modelo não suporta."
        case .unsupportedLanguageOrLocale: return "O modelo não suporta a língua do pedido."
        case .decodingFailure: return "Não foi possível converter a resposta para o tipo pedido."
        case .rateLimited: return "Pedidos demais em pouco tempo."
        case .concurrentRequests: return "A sessão já está respondendo a outro pedido."
        case .refusal: return "O modelo recusou o pedido."
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .exceededContextWindowSize: return "Comece uma sessão nova ou encurte o Transcript."
        case .assetsUnavailable: return "Confira SystemLanguageModel.availability antes de pedir uma resposta."
        case .guardrailViolation: return "Reformule o pedido."
        case .unsupportedGuide: return "Tire do esquema a guia que não é suportada."
        case .unsupportedLanguageOrLocale: return "Use uma língua de SystemLanguageModel.supportedLanguages."
        case .decodingFailure: return "Confira o esquema do tipo gerado."
        case .rateLimited: return "Espere um pouco e tente de novo."
        case .concurrentRequests: return "Espere o pedido anterior terminar."
        case .refusal: return "Reformule o pedido."
        }
    }

    public var failureReason: String? { contexto.debugDescription }
}

// MARK: - feedback

public struct LanguageModelFeedback {}

extension LanguageModelFeedback {
    public enum Sentiment: Sendable, CaseIterable, Hashable {
        case positive
        case negative
        case neutral
    }
}

extension LanguageModelFeedback {
    public struct Issue: Sendable {
        let categoria: Category
        let explicacao: String?

        public init(category: LanguageModelFeedback.Issue.Category, explanation: String? = nil) {
            categoria = category
            explicacao = explanation
        }
    }
}

extension LanguageModelFeedback.Issue {
    public enum Category: Sendable, CaseIterable, Hashable {
        case unhelpful
        case tooVerbose
        case didNotFollowInstructions
        case incorrect
        case stereotypeOrBias
        case suggestiveOrSexual
        case vulgarOrOffensive
        case triggeredGuardrailUnexpectedly
    }
}

extension LanguageModelSession {
    /// O anexo de feedback: um JSON com o sentimento, os problemas, a saída desejada e o Transcript da sessão, para o
    /// app juntar ao relatório que envia.
    @discardableResult
    public final func logFeedbackAttachment(sentiment: LanguageModelFeedback.Sentiment?, issues: [LanguageModelFeedback.Issue] = [],
                                            desiredOutput: Transcript.Entry? = nil) -> Data {
        var o = ObjetoJSON()
        if let s = sentiment { o.por("sentiment", .texto("\(s)")) }
        o.por("issues", .lista(issues.map { i in
            var d = ObjetoJSON()
            d.por("category", .texto("\(i.categoria)"))
            d.por("explanation", i.explicacao.map { ValorJSON.texto($0) })
            return d.valor
        }))
        if let e = desiredOutput { o.por("desiredOutput", CodificacaoTranscript.json(e)) }
        o.por("transcript", .lista(_transcript.entradas.map { CodificacaoTranscript.json($0) }))
        return Data(o.valor.serializado().utf8)
    }

    @discardableResult
    public final func logFeedbackAttachment(sentiment: LanguageModelFeedback.Sentiment?, issues: [LanguageModelFeedback.Issue] = [],
                                            desiredResponseText: String?) -> Data {
        let entry = desiredResponseText.map { content in
            Transcript.Entry.response(Transcript.Response(assetIDs: [], segments: [.text(Transcript.TextSegment(content: content))]))
        }
        return logFeedbackAttachment(sentiment: sentiment, issues: issues, desiredOutput: entry)
    }

    @discardableResult
    public final func logFeedbackAttachment(sentiment: LanguageModelFeedback.Sentiment?, issues: [LanguageModelFeedback.Issue] = [],
                                            desiredResponseContent: (any ConvertibleToGeneratedContent)?) -> Data {
        let entry = desiredResponseContent.map { desejado in
            let s = Transcript.StructuredSegment(schemaName: String(describing: type(of: desejado)), content: desejado.generatedContent)
            return Transcript.Entry.response(Transcript.Response(assetIDs: [], segments: [.structure(s)]))
        }
        return logFeedbackAttachment(sentiment: sentiment, issues: issues, desiredOutput: entry)
    }
}
