// mOS — FoundationModels (macOS 27): o LanguageModelExecutorGenerationChannel, por onde um executor manda à sessão os
// pedaços da resposta (texto, raciocínio, chamadas de ferramenta, entradas de dados, metadados e uso de tokens).
// O canal é uma fila assíncrona sem limite: o executor manda com send(_:), quem lê percorre o canal como AsyncSequence
// e a leitura termina quando o dono do canal o fecha (a sessão fecha quando o respond(to:model:streamingInto:) volta).

import Foundation
import UniformTypeIdentifiers

public struct LanguageModelExecutorGenerationChannel: AsyncSequence, Sendable {
    let caixa: CaixaCanal

    public init() {
        caixa = CaixaCanal()
    }

    public typealias Element = LanguageModelExecutorGenerationChannel.Event
    @_implements(AsyncSequence, Failure) public typealias __AsyncSequence_Failure = any Swift.Error
}

/// O fluxo e a continuação do canal, compartilhados pelas cópias do struct.
final class CaixaCanal: @unchecked Sendable {
    let fluxo: AsyncThrowingStream<LanguageModelExecutorGenerationChannel.Event, any Swift.Error>
    let continuacao: AsyncThrowingStream<LanguageModelExecutorGenerationChannel.Event, any Swift.Error>.Continuation

    init() {
        (fluxo, continuacao) = AsyncThrowingStream.makeStream(of: LanguageModelExecutorGenerationChannel.Event.self,
                                                              throwing: (any Swift.Error).self)
    }

    func terminar(_ erro: (any Swift.Error)?) {
        if let e = erro { continuacao.finish(throwing: e) } else { continuacao.finish() }
    }
}

extension LanguageModelExecutorGenerationChannel {
    public struct AsyncIterator: AsyncIteratorProtocol {
        var base: AsyncThrowingStream<LanguageModelExecutorGenerationChannel.Event, any Swift.Error>.AsyncIterator

        public typealias Element = LanguageModelExecutorGenerationChannel.Event
        @_implements(AsyncIteratorProtocol, Failure) public typealias __AsyncIteratorProtocol_Failure = any Swift.Error
    }
}

extension LanguageModelExecutorGenerationChannel.AsyncIterator {
    public mutating func next(isolation actor: isolated (any Actor)?) async throws -> LanguageModelExecutorGenerationChannel.Event? {
        try await base.next(isolation: actor)
    }
}

extension LanguageModelExecutorGenerationChannel {
    public func makeAsyncIterator() -> LanguageModelExecutorGenerationChannel.AsyncIterator {
        AsyncIterator(base: caixa.fluxo.makeAsyncIterator())
    }

    /// Põe o evento na fila do canal; depois que o canal foi fechado o evento é descartado, como no macOS.
    nonisolated(nonsending) public func send(_ event: LanguageModelExecutorGenerationChannel.Event) async {
        caixa.continuacao.yield(event)
    }
}

// MARK: - eventos

extension LanguageModelExecutorGenerationChannel {
    public struct Event: Sendable {
        enum Tipo: Sendable {
            case response(LanguageModelExecutorGenerationChannel.Response)
            case reasoning(LanguageModelExecutorGenerationChannel.Reasoning)
            case toolCalls(LanguageModelExecutorGenerationChannel.ToolCalls)
            case data(LanguageModelExecutorGenerationChannel.DataEntry)
        }

        let tipo: Tipo
    }
}

extension LanguageModelExecutorGenerationChannel.Event {
    public static func response(entryID: String? = nil, action: LanguageModelExecutorGenerationChannel.Response.Action)
        -> LanguageModelExecutorGenerationChannel.Event {
        .init(tipo: .response(.init(entryID: entryID, action: action)))
    }

    public static func reasoning(entryID: String? = nil, action: LanguageModelExecutorGenerationChannel.Reasoning.Action)
        -> LanguageModelExecutorGenerationChannel.Event {
        .init(tipo: .reasoning(.init(entryID: entryID, action: action)))
    }

    public static func toolCalls(entryID: String? = nil, action: LanguageModelExecutorGenerationChannel.ToolCalls.Action)
        -> LanguageModelExecutorGenerationChannel.Event {
        .init(tipo: .toolCalls(.init(entryID: entryID, action: action)))
    }

    public static func data(entryID: String? = nil, action: LanguageModelExecutorGenerationChannel.DataEntry.Action)
        -> LanguageModelExecutorGenerationChannel.Event {
        .init(tipo: .data(.init(entryID: entryID, action: action)))
    }
}

extension LanguageModelExecutorGenerationChannel {
    public struct Metadata: Sendable {
        public var values: [String: GeneratedContent]
    }

    public struct Usage: Sendable {
        public var input: LanguageModelExecutorGenerationChannel.Usage.Input
        public var output: LanguageModelExecutorGenerationChannel.Usage.Output
        public var metadata: [String: GeneratedContent]

        public init(input: LanguageModelExecutorGenerationChannel.Usage.Input,
                    output: LanguageModelExecutorGenerationChannel.Usage.Output,
                    metadata: [String: any ConvertibleToGeneratedContent] = [:]) {
            self.input = input
            self.output = output
            self.metadata = metadadosGerados(metadata)
        }
    }

    public struct TextFragment: Sendable {
        public var content: String
        public var segmentID: String?
        public var tokenCount: Int
    }

    public struct TextSegmentReplacement: Sendable {
        public var content: String
        public var segmentID: String?
        public var tokenCount: Int
    }

    public struct Response: Sendable {
        public var entryID: String?
        public var action: LanguageModelExecutorGenerationChannel.Response.Action
    }

    public struct Reasoning: Sendable {
        public var entryID: String?
        public var action: LanguageModelExecutorGenerationChannel.Reasoning.Action
    }

    public struct ReasoningSignature: Sendable {
        public var signature: Data
        public var tokenCount: Int
    }

    public struct ToolCalls: Sendable {
        public var entryID: String?
        public var action: LanguageModelExecutorGenerationChannel.ToolCalls.Action
    }

    public struct DataEntry: Sendable {
        public var entryID: String?
        public var action: LanguageModelExecutorGenerationChannel.DataEntry.Action
    }
}

extension LanguageModelExecutorGenerationChannel.Usage {
    public struct Input: Sendable {
        public var totalTokenCount: Int
        public var cachedTokenCount: Int

        public init(totalTokenCount: Int, cachedTokenCount: Int) {
            self.totalTokenCount = totalTokenCount
            self.cachedTokenCount = cachedTokenCount
        }
    }

    public struct Output: Sendable {
        public var totalTokenCount: Int
        public var reasoningTokenCount: Int

        public init(totalTokenCount: Int, reasoningTokenCount: Int) {
            self.totalTokenCount = totalTokenCount
            self.reasoningTokenCount = reasoningTokenCount
        }
    }
}

extension LanguageModelExecutorGenerationChannel.Response {
    public struct Action: Sendable {
        enum Tipo: Sendable {
            case texto(LanguageModelExecutorGenerationChannel.TextFragment)
            case troca(LanguageModelExecutorGenerationChannel.TextSegmentReplacement)
            case anexo(Transcript.AttachmentSegment)
            case tiraAnexo(String)
            case metadados(LanguageModelExecutorGenerationChannel.Metadata)
            case uso(LanguageModelExecutorGenerationChannel.Usage)
        }

        let tipo: Tipo
    }
}

extension LanguageModelExecutorGenerationChannel.Reasoning {
    public struct Action: Sendable {
        enum Tipo: Sendable {
            case texto(LanguageModelExecutorGenerationChannel.TextFragment)
            case troca(LanguageModelExecutorGenerationChannel.TextSegmentReplacement)
            case assinatura(LanguageModelExecutorGenerationChannel.ReasoningSignature)
            case metadados(LanguageModelExecutorGenerationChannel.Metadata)
            case uso(LanguageModelExecutorGenerationChannel.Usage)
        }

        let tipo: Tipo
    }
}

extension LanguageModelExecutorGenerationChannel.ToolCalls {
    public struct Action: Sendable {
        enum Tipo: Sendable {
            case chamada(LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall)
            case tiraChamada(String)
            case metadados(LanguageModelExecutorGenerationChannel.Metadata)
            case uso(LanguageModelExecutorGenerationChannel.Usage)
        }

        let tipo: Tipo
    }

    public struct ToolCall: Sendable {
        public var id: String
        public var name: String
        public var action: LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.Action
    }
}

extension LanguageModelExecutorGenerationChannel.DataEntry {
    public struct Action: Sendable {
        let atualizacao: LanguageModelExecutorGenerationChannel.DataEntry.Update
    }
}

extension LanguageModelExecutorGenerationChannel.DataEntry {
    public struct Update: Sendable {
        public var contentType: UTType
        public var content: Data
        public var metadata: GeneratedContent
    }
}

extension LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall {
    public struct Action: Sendable {
        enum Tipo: Sendable {
            case argumentos(LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.ArgumentsFragment)
            case metadados(LanguageModelExecutorGenerationChannel.Metadata)
        }

        let tipo: Tipo
    }

    public struct ArgumentsFragment: Sendable {
        public var content: String
        public var tokenCount: Int
    }
}

extension LanguageModelExecutorGenerationChannel.Response.Action {
    public static func appendText(_ text: String, segmentID: String? = nil, tokenCount: Int)
        -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .texto(.init(content: text, segmentID: segmentID, tokenCount: tokenCount)))
    }

    public static func replaceTextSegment(_ text: String, segmentID: String? = nil, tokenCount: Int)
        -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .troca(.init(content: text, segmentID: segmentID, tokenCount: tokenCount)))
    }

    public static func addAttachmentSegment(_ segment: Transcript.AttachmentSegment)
        -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .anexo(segment))
    }

    public static func removeAttachmentSegment(id: String) -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .tiraAnexo(id))
    }

    public static func updateMetadata(_ values: [String: any ConvertibleToGeneratedContent])
        -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .metadados(.init(values: metadadosGerados(values))))
    }

    public static func updateUsage(input: LanguageModelExecutorGenerationChannel.Usage.Input,
                                   output: LanguageModelExecutorGenerationChannel.Usage.Output,
                                   metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> LanguageModelExecutorGenerationChannel.Response.Action {
        .init(tipo: .uso(.init(input: input, output: output, metadata: metadata)))
    }
}

extension LanguageModelExecutorGenerationChannel.ToolCalls.Action {
    public static func toolCall(id: String, name: String, action: LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.Action)
        -> LanguageModelExecutorGenerationChannel.ToolCalls.Action {
        .init(tipo: .chamada(.init(id: id, name: name, action: action)))
    }

    public static func removeToolCall(id: String) -> LanguageModelExecutorGenerationChannel.ToolCalls.Action {
        .init(tipo: .tiraChamada(id))
    }

    public static func updateMetadata(_ values: [String: any ConvertibleToGeneratedContent])
        -> LanguageModelExecutorGenerationChannel.ToolCalls.Action {
        .init(tipo: .metadados(.init(values: metadadosGerados(values))))
    }

    public static func updateUsage(input: LanguageModelExecutorGenerationChannel.Usage.Input,
                                   output: LanguageModelExecutorGenerationChannel.Usage.Output,
                                   metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> LanguageModelExecutorGenerationChannel.ToolCalls.Action {
        .init(tipo: .uso(.init(input: input, output: output, metadata: metadata)))
    }
}

extension LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.Action {
    public static func appendArguments(_ content: String, tokenCount: Int)
        -> LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.Action {
        .init(tipo: .argumentos(.init(content: content, tokenCount: tokenCount)))
    }

    public static func updateMetadata(_ values: [String: any ConvertibleToGeneratedContent])
        -> LanguageModelExecutorGenerationChannel.ToolCalls.ToolCall.Action {
        .init(tipo: .metadados(.init(values: metadadosGerados(values))))
    }
}

extension LanguageModelExecutorGenerationChannel.Reasoning.Action {
    public static func appendText(_ text: String, segmentID: String? = nil, tokenCount: Int)
        -> LanguageModelExecutorGenerationChannel.Reasoning.Action {
        .init(tipo: .texto(.init(content: text, segmentID: segmentID, tokenCount: tokenCount)))
    }

    public static func replaceTextSegment(_ text: String, segmentID: String? = nil, tokenCount: Int)
        -> LanguageModelExecutorGenerationChannel.Reasoning.Action {
        .init(tipo: .troca(.init(content: text, segmentID: segmentID, tokenCount: tokenCount)))
    }

    public static func updateSignature(_ signature: Data, tokenCount: Int) -> LanguageModelExecutorGenerationChannel.Reasoning.Action {
        .init(tipo: .assinatura(.init(signature: signature, tokenCount: tokenCount)))
    }

    public static func updateMetadata(_ values: [String: any ConvertibleToGeneratedContent])
        -> LanguageModelExecutorGenerationChannel.Reasoning.Action {
        .init(tipo: .metadados(.init(values: metadadosGerados(values))))
    }

    public static func updateUsage(input: LanguageModelExecutorGenerationChannel.Usage.Input,
                                   output: LanguageModelExecutorGenerationChannel.Usage.Output,
                                   metadata: [String: any ConvertibleToGeneratedContent] = [:])
        -> LanguageModelExecutorGenerationChannel.Reasoning.Action {
        .init(tipo: .uso(.init(input: input, output: output, metadata: metadata)))
    }
}

extension LanguageModelExecutorGenerationChannel.DataEntry.Action {
    public static func update(contentType: UTType, content: Data, metadata: GeneratedContent = GeneratedContent(properties: [:]))
        -> LanguageModelExecutorGenerationChannel.DataEntry.Action {
        .init(atualizacao: .init(contentType: contentType, content: content, metadata: metadata))
    }
}
