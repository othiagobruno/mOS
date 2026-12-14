// mOS — FoundationModels: o Transcript (a história de uma sessão: instruções, prompts, chamadas de ferramenta, saídas,
// respostas, raciocínio e dados), os seus segmentos e anexos, o HistoryView e o Codable. Sem modelo no sistema a
// sessão não acrescenta respostas, mas o Transcript é montado, editado, gravado e lido como no macOS.

import Foundation
import UniformTypeIdentifiers

public struct Transcript: Sendable, Equatable {
    var entradas: [Entry]

    public init(entries: some Sequence<Entry> = []) {
        entradas = Array(entries)
    }

    public static func == (a: Transcript, b: Transcript) -> Bool { a.entradas == b.entradas }
}

extension Transcript: RandomAccessCollection {
    public typealias Index = Int

    public subscript(index: Transcript.Index) -> Transcript.Entry {
        get { entradas[index] }
        set { entradas[index] = newValue }
    }

    public var startIndex: Int { entradas.startIndex }
    public var endIndex: Int { entradas.endIndex }
}

extension Transcript: MutableCollection {
    public typealias Element = Transcript.Entry
    public typealias SubSequence = Slice<Transcript>
}

extension Transcript: RangeReplaceableCollection {
    public init() { entradas = [] }

    public mutating func replaceSubrange<C>(_ subrange: Range<Int>, with newElements: consuming C)
        where C: Collection, C.Element == Transcript.Entry {
        entradas.replaceSubrange(subrange, with: Array(newElements))
    }
}

// MARK: - entradas e segmentos

extension Transcript {
    public enum Entry: Sendable, Identifiable, Equatable {
        case instructions(Transcript.Instructions)
        case prompt(Transcript.Prompt)
        case toolCalls(Transcript.ToolCalls)
        case toolOutput(Transcript.ToolOutput)
        case response(Transcript.Response)
        case reasoning(Transcript.Reasoning)
        case data(Transcript.DataEntry)

        public typealias ID = String
    }
}

extension Transcript.Entry {
    public var id: String {
        switch self {
        case .instructions(let v): return v.id
        case .prompt(let v): return v.id
        case .toolCalls(let v): return v.id
        case .toolOutput(let v): return v.id
        case .response(let v): return v.id
        case .reasoning(let v): return v.id
        case .data(let v): return v.id
        }
    }
}

extension Transcript {
    public enum Segment: Sendable, Identifiable, Equatable {
        case text(Transcript.TextSegment)
        case structure(Transcript.StructuredSegment)
        case attachment(Transcript.AttachmentSegment)

        public typealias ID = String
    }
}

extension Transcript.Segment {
    public var id: String {
        switch self {
        case .text(let s): return s.id
        case .structure(let s): return s.id
        case .attachment(let s): return s.id
        }
    }

    public static func == (lhs: Transcript.Segment, rhs: Transcript.Segment) -> Bool {
        switch (lhs, rhs) {
        case (.text(let a), .text(let b)): return a == b
        case (.structure(let a), .structure(let b)): return a == b
        case (.attachment(let a), .attachment(let b)): return a == b
        default: return false
        }
    }

    static func deTexto(_ s: String) -> Transcript.Segment { .text(Transcript.TextSegment(content: s)) }
}

extension Transcript {
    public struct TextSegment: Sendable, Identifiable, Equatable {
        public var id: String
        public var content: String

        public init(id: String = UUID().uuidString, content: String) {
            self.id = id
            self.content = content
        }

        public static func == (a: Transcript.TextSegment, b: Transcript.TextSegment) -> Bool {
            a.id == b.id && a.content == b.content
        }

        public typealias ID = String
    }
}

extension Transcript {
    public struct StructuredSegment: Sendable, Identifiable, Equatable {
        public var id: String
        public var source: String
        var conteudo: GeneratedContent

        public var content: GeneratedContent {
            get { conteudo }
            set { conteudo = newValue }
        }

        public init(id: String = UUID().uuidString, source: String, content: GeneratedContent) {
            self.id = id
            self.source = source
            self.conteudo = content
        }

        public static func == (a: Transcript.StructuredSegment, b: Transcript.StructuredSegment) -> Bool {
            a.id == b.id && a.source == b.source && a.conteudo == b.conteudo
        }

        public typealias ID = String
    }
}

extension Transcript.StructuredSegment {
    public var schemaName: String {
        get { source }
        set { source = newValue }
    }

    public init(id: String = UUID().uuidString, schemaName: String, content: GeneratedContent) {
        self.init(id: id, source: schemaName, content: content)
    }
}

extension Transcript {
    public struct AttachmentSegment: Sendable, Identifiable, Equatable {
        public var id: String
        public var content: Transcript.Attachment
        public var label: String?

        public init(id: String = UUID().uuidString, content: Transcript.Attachment, label: String? = nil) {
            self.id = id
            self.content = content
            self.label = label
        }

        public static func == (a: Transcript.AttachmentSegment, b: Transcript.AttachmentSegment) -> Bool {
            a.id == b.id && a.content == b.content && a.label == b.label
        }

        public typealias ID = String
    }
}

extension Transcript {
    public enum Attachment: Sendable, Equatable {
        case image(Transcript.ImageAttachment)
        case data(Transcript.DataAttachment)

        public static func == (a: Transcript.Attachment, b: Transcript.Attachment) -> Bool {
            switch (a, b) {
            case (.image(let x), .image(let y)): return x == y
            case (.data(let x), .data(let y)): return x == y
            default: return false
            }
        }
    }
}

extension Transcript {
    /// Uma imagem anexada. No mOS a imagem chega pelo Transcript gravado (URL do arquivo); os inits a partir de
    /// CGImage/CIImage/CVPixelBuffer não estão neste módulo.
    public struct ImageAttachment: Sendable, Equatable {
        var endereco: URL?

        init(endereco: URL?) { self.endereco = endereco }

        public static func == (a: Transcript.ImageAttachment, b: Transcript.ImageAttachment) -> Bool {
            a.endereco == b.endereco
        }
    }
}

extension Transcript.ImageAttachment {
    public var url: URL? { endereco }
}

extension Transcript {
    public struct DataAttachment: Sendable, Equatable {
        public var contentType: UTType
        public var content: Data
        public var metadata: GeneratedContent

        public init(contentType: UTType, content: Data, metadata: GeneratedContent = GeneratedContent(properties: [:])) {
            self.contentType = contentType
            self.content = content
            self.metadata = metadata
        }

        public static func == (a: Transcript.DataAttachment, b: Transcript.DataAttachment) -> Bool {
            a.contentType == b.contentType && a.content == b.content && a.metadata == b.metadata
        }
    }
}

extension Transcript {
    public struct Instructions: Sendable, Identifiable, Equatable {
        public var id: String
        public var segments: [Transcript.Segment]
        public var toolDefinitions: [Transcript.ToolDefinition]

        public init(id: String = UUID().uuidString, segments: [Transcript.Segment], toolDefinitions: [Transcript.ToolDefinition]) {
            self.id = id
            self.segments = segments
            self.toolDefinitions = toolDefinitions
        }

        public static func == (a: Transcript.Instructions, b: Transcript.Instructions) -> Bool {
            a.id == b.id && a.segments == b.segments && a.toolDefinitions == b.toolDefinitions
        }

        public typealias ID = String
    }
}

extension Transcript {
    public struct ToolDefinition: Sendable, Equatable {
        public var name: String
        public var description: String
        var parametros: GenerationSchema

        public var parameters: GenerationSchema {
            get { parametros }
            set { parametros = newValue }
        }

        public init(name: String, description: String, parameters: GenerationSchema) {
            self.name = name
            self.description = description
            self.parametros = parameters
        }
    }
}

extension Transcript.ToolDefinition {
    public init(tool: some Tool) {
        self.init(name: tool.name, description: tool.description, parameters: tool.parameters)
    }

    public static func == (lhs: Transcript.ToolDefinition, rhs: Transcript.ToolDefinition) -> Bool {
        lhs.name == rhs.name && lhs.description == rhs.description && lhs.parametros.mesmoEsquema(que: rhs.parametros)
    }
}

/// Converte um dicionário de metadados para GeneratedContent (o tipo guardado em todas as entradas).
func metadadosGerados(_ m: [String: any ConvertibleToGeneratedContent]) -> [String: GeneratedContent] {
    var out: [String: GeneratedContent] = [:]
    for (k, v) in m { out[k] = v.generatedContent }
    return out
}

extension Transcript {
    public struct Prompt: Sendable, Identifiable, Equatable {
        public var id: String
        public var segments: [Transcript.Segment]
        public var options: GenerationOptions
        public var contextOptions: ContextOptions
        public var metadata: [String: GeneratedContent]
        public var responseFormat: Transcript.ResponseFormat?

        public init(id: String = UUID().uuidString, metadata: [String: any ConvertibleToGeneratedContent] = [:],
                    segments: [Transcript.Segment], options: GenerationOptions = GenerationOptions(),
                    responseFormat: Transcript.ResponseFormat? = nil, contextOptions: ContextOptions = ContextOptions()) {
            self.id = id
            self.metadata = metadadosGerados(metadata)
            self.segments = segments
            self.options = options
            self.responseFormat = responseFormat
            self.contextOptions = contextOptions
        }

        public typealias ID = String
    }
}

extension Transcript.Prompt {
    public init(id: String = UUID().uuidString, segments: [Transcript.Segment], options: GenerationOptions = GenerationOptions(),
                responseFormat: Transcript.ResponseFormat? = nil) {
        self.init(id: id, metadata: [:], segments: segments, options: options, responseFormat: responseFormat,
                  contextOptions: ContextOptions())
    }

    public static func == (lhs: Transcript.Prompt, rhs: Transcript.Prompt) -> Bool {
        lhs.id == rhs.id && lhs.segments == rhs.segments && lhs.options == rhs.options
            && lhs.contextOptions == rhs.contextOptions && lhs.metadata == rhs.metadata
            && lhs.responseFormat == rhs.responseFormat
    }
}

extension Transcript {
    public struct ResponseFormat: Sendable, Equatable {
        public let kind: Transcript.ResponseFormat.Kind

        public static func == (a: Transcript.ResponseFormat, b: Transcript.ResponseFormat) -> Bool { a.kind == b.kind }
    }
}

extension Transcript.ResponseFormat {
    public var name: String {
        switch kind {
        case .schema(let s): return s.name
        }
    }

    public init<Content>(type: Content.Type) where Content: Generable {
        kind = .schema(Content.generationSchema)
    }

    public init(schema: GenerationSchema) {
        kind = .schema(schema)
    }
}

extension Transcript.ResponseFormat {
    public enum Kind: Sendable {
        case schema(GenerationSchema)
    }
}

extension Transcript.ResponseFormat.Kind: Equatable {
    public static func == (lhs: Transcript.ResponseFormat.Kind, rhs: Transcript.ResponseFormat.Kind) -> Bool {
        switch (lhs, rhs) {
        case (.schema(let a), .schema(let b)): return a.mesmoEsquema(que: b)
        }
    }
}

extension Transcript {
    public struct ToolCalls: Sendable, Identifiable, Equatable {
        public var id: String
        var chamadas: [Transcript.ToolCall]

        public init<S>(id: String = UUID().uuidString, _ calls: S) where S: Sequence, S.Element == Transcript.ToolCall {
            self.id = id
            self.chamadas = Array(calls)
        }

        public static func == (a: Transcript.ToolCalls, b: Transcript.ToolCalls) -> Bool {
            a.id == b.id && a.chamadas == b.chamadas
        }

        public typealias ID = String
    }
}

extension Transcript.ToolCalls: RandomAccessCollection {
    public subscript(position: Int) -> Transcript.ToolCall { chamadas[position] }
    public var startIndex: Int { chamadas.startIndex }
    public var endIndex: Int { chamadas.endIndex }

    public typealias Element = Transcript.ToolCall
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<Transcript.ToolCalls>
    public typealias SubSequence = Slice<Transcript.ToolCalls>
}

extension Transcript {
    public struct ToolCall: Sendable, Identifiable, Equatable {
        public var id: String
        public var toolName: String
        var argumentos: GeneratedContent
        public var metadata: [String: GeneratedContent]

        public var arguments: GeneratedContent {
            get { argumentos }
            set { argumentos = newValue }
        }

        public typealias ID = String
    }
}

extension Transcript.ToolCall {
    public init(id: String, toolName: String, arguments: GeneratedContent) {
        self.init(id: id, toolName: toolName, argumentos: arguments, metadata: [:])
    }

    public init(id: String, metadata: [String: any ConvertibleToGeneratedContent], toolName: String, arguments: GeneratedContent) {
        self.init(id: id, toolName: toolName, argumentos: arguments, metadata: metadadosGerados(metadata))
    }

    public static func == (lhs: Transcript.ToolCall, rhs: Transcript.ToolCall) -> Bool {
        lhs.id == rhs.id && lhs.toolName == rhs.toolName && lhs.argumentos == rhs.argumentos && lhs.metadata == rhs.metadata
    }
}

extension Transcript {
    public struct ToolOutput: Sendable, Identifiable, Equatable {
        public var id: String
        public var toolName: String
        public var segments: [Transcript.Segment]

        public init(id: String, toolName: String, segments: [Transcript.Segment]) {
            self.id = id
            self.toolName = toolName
            self.segments = segments
        }

        public static func == (a: Transcript.ToolOutput, b: Transcript.ToolOutput) -> Bool {
            a.id == b.id && a.toolName == b.toolName && a.segments == b.segments
        }

        public typealias ID = String
    }
}

extension Transcript {
    public struct Response: Sendable, Identifiable, Equatable {
        public var id: String
        public var assetIDs: [String]
        @usableFromInline
        internal var _metadata: [String: GeneratedContent]
        public var segments: [Transcript.Segment]

        public typealias ID = String
    }
}

extension Transcript.Response {
    public var metadata: [String: GeneratedContent] { _metadata }

    public init(id: String = UUID().uuidString, assetIDs: [String], segments: [Transcript.Segment]) {
        self.id = id
        self.assetIDs = assetIDs
        self._metadata = ["assetIDs": GeneratedContent(assetIDs)]
        self.segments = segments
    }

    public init(id: String = UUID().uuidString, metadata: [String: any ConvertibleToGeneratedContent] = [:],
                segments: [Transcript.Segment]) {
        let m = metadadosGerados(metadata)
        self.id = id
        self.assetIDs = (m["assetIDs"]).flatMap { try? [String]($0) } ?? []
        self._metadata = m
        self.segments = segments
    }

    public static func == (lhs: Transcript.Response, rhs: Transcript.Response) -> Bool {
        lhs.id == rhs.id && lhs.assetIDs == rhs.assetIDs && lhs._metadata == rhs._metadata && lhs.segments == rhs.segments
    }
}

extension Transcript {
    public struct DataEntry: Sendable, Identifiable, Equatable {
        public var id: String
        public var contentType: UTType
        public var content: Data
        public var metadata: GeneratedContent

        public init(id: String = UUID().uuidString, contentType: UTType, content: Data,
                    metadata: GeneratedContent = GeneratedContent(properties: [:])) {
            self.id = id
            self.contentType = contentType
            self.content = content
            self.metadata = metadata
        }

        public static func == (a: Transcript.DataEntry, b: Transcript.DataEntry) -> Bool {
            a.id == b.id && a.contentType == b.contentType && a.content == b.content && a.metadata == b.metadata
        }

        public typealias ID = String
    }
}

/// Um tipo do app que vira uma entrada de dados do transcript e volta dela (macOS 27.2).
public protocol DataEntryRepresentable: Sendable {
    init(_ entry: Transcript.DataEntry) throws
    var transcriptRepresentation: Transcript.DataEntry { get }
}

extension Transcript {
    public struct Reasoning: Sendable, Identifiable, Equatable {
        public var id: String
        public var segments: [Transcript.Segment]
        public var signature: Data?
        public var metadata: [String: GeneratedContent]

        public init(id: String = UUID().uuidString, metadata: [String: any ConvertibleToGeneratedContent] = [:],
                    segments: [Transcript.Segment], signature: Data? = nil) {
            self.id = id
            self.metadata = metadadosGerados(metadata)
            self.segments = segments
            self.signature = signature
        }

        public typealias ID = String
    }
}

extension Transcript.Reasoning {
    public static func == (lhs: Transcript.Reasoning, rhs: Transcript.Reasoning) -> Bool {
        lhs.id == rhs.id && lhs.segments == rhs.segments && lhs.signature == rhs.signature && lhs.metadata == rhs.metadata
    }
}

// MARK: - HistoryView: uma vista mutável das entradas, com índices próprios

extension Transcript {
    public struct HistoryView: MutableCollection, RandomAccessCollection, RangeReplaceableCollection, Sendable {
        public typealias Element = Transcript.Entry
        public typealias SubSequence = Transcript.HistoryView

        var base: [Transcript.Entry]
        var inicio: Int
        var fim: Int

        init(base: [Transcript.Entry], inicio: Int, fim: Int) {
            self.base = base
            self.inicio = inicio
            self.fim = fim
        }

        public init() { self.init(base: [], inicio: 0, fim: 0) }

        public var startIndex: Transcript.HistoryView.Index { Index(posicao: inicio) }
        public var endIndex: Transcript.HistoryView.Index { Index(posicao: fim) }

        public subscript(position: Transcript.HistoryView.Index) -> Transcript.Entry {
            get {
                precondition(position.posicao >= inicio && position.posicao < fim, "Transcript.HistoryView: índice fora da vista")
                return base[position.posicao]
            }
            set {
                precondition(position.posicao >= inicio && position.posicao < fim, "Transcript.HistoryView: índice fora da vista")
                base[position.posicao] = newValue
            }
        }

        public subscript(bounds: Range<Transcript.HistoryView.Index>) -> Transcript.HistoryView {
            get {
                precondition(bounds.lowerBound.posicao >= inicio && bounds.upperBound.posicao <= fim,
                             "Transcript.HistoryView: faixa fora da vista")
                return HistoryView(base: base, inicio: bounds.lowerBound.posicao, fim: bounds.upperBound.posicao)
            }
            set {
                replaceSubrange(bounds, with: Array(newValue))
            }
        }

        public mutating func replaceSubrange<C>(_ subrange: Range<Transcript.HistoryView.Index>, with newElements: C)
            where C: Collection, C.Element == Transcript.Entry {
            let novos = Array(newElements)
            base.replaceSubrange(subrange.lowerBound.posicao..<subrange.upperBound.posicao, with: novos)
            fim += novos.count - (subrange.upperBound.posicao - subrange.lowerBound.posicao)
        }

        public mutating func append(_ newElement: Transcript.Entry) {
            replaceSubrange(endIndex..<endIndex, with: CollectionOfOne(newElement))
        }

        public mutating func append(contentsOf newElements: some Sequence<Entry>) {
            replaceSubrange(endIndex..<endIndex, with: Array(newElements))
        }

        public typealias Indices = Range<Transcript.HistoryView.Index>
        public typealias Iterator = IndexingIterator<Transcript.HistoryView>
    }

    /// As entradas da sessão como HistoryView; atribuir troca as entradas pelas da vista.
    public var history: Transcript.HistoryView {
        get { HistoryView(base: entradas, inicio: 0, fim: entradas.count) }
        set { entradas = Array(newValue) }
    }
}

extension Transcript.HistoryView {
    public struct Index: Comparable, Hashable, Sendable, Strideable {
        var posicao: Int

        init(posicao: Int) { self.posicao = posicao }

        public static func < (lhs: Transcript.HistoryView.Index, rhs: Transcript.HistoryView.Index) -> Bool {
            lhs.posicao < rhs.posicao
        }

        public func distance(to other: Transcript.HistoryView.Index) -> Int { other.posicao - posicao }

        public func advanced(by n: Int) -> Transcript.HistoryView.Index { Index(posicao: posicao + n) }

        public typealias Stride = Int

        public func hash(into hasher: inout Hasher) { hasher.combine(posicao) }
    }
}

extension Transcript.HistoryView: ExpressibleByArrayLiteral {
    public typealias ArrayLiteralElement = Transcript.Entry

    public init(arrayLiteral elements: Transcript.Entry...) {
        self.init(base: elements, inicio: 0, fim: elements.count)
    }
}

// MARK: - descrições

extension Transcript.Entry: CustomStringConvertible {
    public var description: String {
        switch self {
        case .instructions(let v): return v.description
        case .prompt(let v): return v.description
        case .toolCalls(let v): return v.description
        case .toolOutput(let v): return v.description
        case .response(let v): return v.description
        case .reasoning(let v): return v.description
        case .data(let v): return v.description
        }
    }
}

extension Transcript.TextSegment: CustomStringConvertible {
    public var description: String { content }
}

extension Transcript.StructuredSegment: CustomStringConvertible {
    public var description: String { conteudo.jsonString }
}

extension Transcript.AttachmentSegment: CustomStringConvertible {
    public var description: String {
        let nome = label.map { " \($0)" } ?? ""
        switch content {
        case .image(let i): return "[imagem\(nome)\(i.url.map { ": \($0.path)" } ?? "")]"
        case .data(let d): return "[\(d.contentType.identifier)\(nome), \(d.content.count) bytes]"
        }
    }
}

extension Transcript.DataEntry: CustomStringConvertible {
    public var description: String { "(Dados) \(contentType.identifier), \(content.count) bytes" }
}

extension Transcript.Reasoning {
    public var description: String { "(Raciocínio) " + segments.map { $0.description }.joined(separator: "\n") }
}

extension Transcript.Segment: CustomStringConvertible {
    public var description: String {
        switch self {
        case .text(let s): return s.description
        case .structure(let s): return s.description
        case .attachment(let s): return s.description
        }
    }
}

extension Transcript.Instructions: CustomStringConvertible {
    public var description: String {
        var s = "(Instruções) " + segments.map { $0.description }.joined(separator: "\n")
        for t in toolDefinitions { s += "\n(Ferramenta) \(t.name): \(t.description)" }
        return s
    }
}

extension Transcript.Prompt: CustomStringConvertible {
    public var description: String {
        var s = "(Prompt) " + segments.map { $0.description }.joined(separator: "\n")
        if let f = responseFormat { s += "\n" + f.description }
        return s
    }
}

extension Transcript.ResponseFormat: CustomStringConvertible {
    public var description: String { "(Formato da resposta) \(name)" }
}

extension Transcript.ToolCalls: CustomStringConvertible {
    public var description: String {
        "(Chamadas de ferramenta) " + chamadas.map { $0.description }.joined(separator: "\n")
    }
}

extension Transcript.ToolCall: CustomStringConvertible {
    public var description: String { "\(toolName)(\(argumentos.jsonString))" }
}

extension Transcript.ToolOutput: CustomStringConvertible {
    public var description: String {
        "(Saída de \(toolName)) " + segments.map { $0.description }.joined(separator: "\n")
    }
}

extension Transcript.Response: CustomStringConvertible {
    public var description: String { "(Resposta) " + segments.map { $0.description }.joined(separator: "\n") }
}

public struct TranscriptErrorHandlingPolicy: Sendable {
    let reverte: Bool

    /// Quando um pedido falha, as entradas que ele acrescentou saem do Transcript.
    public static let revertTranscript = TranscriptErrorHandlingPolicy(reverte: true)
    /// Quando um pedido falha, o prompt fica no Transcript.
    public static let preserveTranscript = TranscriptErrorHandlingPolicy(reverte: false)
}

// MARK: - Codable

extension Transcript: Codable {
    public init(from decoder: any Decoder) throws {
        let v = try ValorJSON(from: decoder)
        let corpo = v["transcript"] ?? v
        guard let lista = corpo["entries"]?.comoLista else {
            throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath,
                                                    debugDescription: "Transcript sem a lista \"entries\""))
        }
        var out: [Entry] = []
        for e in lista { out.append(try CodificacaoTranscript.entrada(e, caminho: decoder.codingPath)) }
        entradas = out
    }

    public func encode(to encoder: any Encoder) throws {
        var corpo = ObjetoJSON()
        corpo.por("entries", .lista(entradas.map { CodificacaoTranscript.json($0) }))
        var o = ObjetoJSON()
        o.por("type", .texto("FoundationModels.Transcript"))
        o.por("version", .numero(1))
        o.por("transcript", corpo.valor)
        try o.valor.encode(to: encoder)
    }
}

enum CodificacaoTranscript {
    static func falha(_ msg: String, _ caminho: [any CodingKey]) -> DecodingError {
        DecodingError.dataCorrupted(.init(codingPath: caminho, debugDescription: msg))
    }

    static func texto(_ s: String?) -> ValorJSON? { s.map { ValorJSON.texto($0) } }

    static func conteudo(_ c: GeneratedContent) -> ValorJSON { c.valorJSON }

    static func metadados(_ m: [String: GeneratedContent]) -> ValorJSON {
        var o = ObjetoJSON()
        for k in m.keys.sorted() { o.por(k, m[k]?.valorJSON) }
        return o.valor
    }

    static func lerMetadados(_ v: ValorJSON?) -> [String: GeneratedContent] {
        guard case .objeto(let chaves, let valores)? = v else { return [:] }
        var out: [String: GeneratedContent] = [:]
        for k in chaves { out[k] = GeneratedContent(valorJSON: valores[k] ?? ValorJSON.nulo, completo: true) }
        return out
    }

    static func tipoUT(_ id: String?) -> UTType {
        guard let id = id else { return UTType.data }
        return UTType(id) ?? UTType(exportedAs: id)
    }

    static func dados(_ v: ValorJSON?) -> Data {
        guard let s = v?.comoTexto else { return Data() }
        return Data(base64Encoded: s) ?? Data()
    }

    // segmentos

    static func json(_ s: Transcript.Segment) -> ValorJSON {
        var o = ObjetoJSON()
        o.por("id", .texto(s.id))
        switch s {
        case .text(let t):
            o.por("type", .texto("text"))
            o.por("text", .texto(t.content))
        case .structure(let st):
            o.por("type", .texto("structure"))
            o.por("source", .texto(st.source))
            o.por("content", conteudo(st.conteudo))
        case .attachment(let a):
            o.por("type", .texto("attachment"))
            o.por("label", texto(a.label))
            switch a.content {
            case .image(let i):
                o.por("kind", .texto("image"))
                o.por("url", texto(i.url?.absoluteString))
            case .data(let d):
                o.por("kind", .texto("data"))
                o.por("contentType", .texto(d.contentType.identifier))
                o.por("content", .texto(d.content.base64EncodedString()))
                o.por("metadata", conteudo(d.metadata))
            }
        }
        return o.valor
    }

    static func segmento(_ v: ValorJSON, caminho: [any CodingKey]) throws -> Transcript.Segment {
        let id = v["id"]?.comoTexto ?? UUID().uuidString
        switch v["type"]?.comoTexto {
        case "text"?:
            return .text(Transcript.TextSegment(id: id, content: v["text"]?.comoTexto ?? ""))
        case "structure"?:
            let c = GeneratedContent(valorJSON: v["content"] ?? ValorJSON.nulo, completo: true)
            return .structure(Transcript.StructuredSegment(id: id, source: v["source"]?.comoTexto ?? "", content: c))
        case "attachment"?:
            let anexo: Transcript.Attachment
            if v["kind"]?.comoTexto == "image" {
                anexo = .image(Transcript.ImageAttachment(endereco: v["url"]?.comoTexto.flatMap { URL(string: $0) }))
            } else {
                let meta = v["metadata"].map { GeneratedContent(valorJSON: $0, completo: true) } ?? GeneratedContent(properties: [:])
                anexo = .data(Transcript.DataAttachment(contentType: tipoUT(v["contentType"]?.comoTexto),
                                                        content: dados(v["content"]), metadata: meta))
            }
            return .attachment(Transcript.AttachmentSegment(id: id, content: anexo, label: v["label"]?.comoTexto))
        default:
            throw falha("segmento de tipo desconhecido no Transcript", caminho)
        }
    }

    static func segmentos(_ v: ValorJSON?, caminho: [any CodingKey]) throws -> [Transcript.Segment] {
        guard let l = v?.comoLista else { return [] }
        return try l.map { try segmento($0, caminho: caminho) }
    }

    // opções

    static func json(_ o: GenerationOptions) -> ValorJSON {
        var j = ObjetoJSON()
        j.por("temperature", o.temperature.map { ValorJSON.numero($0) })
        j.por("maximumResponseTokens", o.maximumResponseTokens.map { ValorJSON.numero(Double($0)) })
        if let s = o.sampling {
            var a = ObjetoJSON()
            switch s.kind {
            case .greedy:
                a.por("mode", .texto("greedy"))
            case .randomTopK(let k, let seed):
                a.por("mode", .texto("topK"))
                a.por("k", .numero(Double(k)))
                a.por("seed", seed.map { ValorJSON.texto(String($0)) })
            case .randomProbabilityThreshold(let p, let seed):
                a.por("mode", .texto("probabilityThreshold"))
                a.por("threshold", .numero(p))
                a.por("seed", seed.map { ValorJSON.texto(String($0)) })
            }
            j.por("sampling", a.valor)
        }
        if let t = o.toolCallingMode {
            switch t.kind {
            case .allowed: j.por("toolCallingMode", .texto("allowed"))
            case .required: j.por("toolCallingMode", .texto("required"))
            case .disallowed: j.por("toolCallingMode", .texto("disallowed"))
            }
        }
        return j.valor
    }

    static func opcoes(_ v: ValorJSON?) -> GenerationOptions {
        guard let v = v else { return GenerationOptions() }
        var sampling: GenerationOptions.SamplingMode?
        if let a = v["sampling"] {
            let seed = a["seed"]?.comoTexto.flatMap { UInt64($0) }
            switch a["mode"]?.comoTexto {
            case "topK"?: sampling = .random(top: Int(a["k"]?.comoNumero ?? 1), seed: seed)
            case "probabilityThreshold"?: sampling = .random(probabilityThreshold: a["threshold"]?.comoNumero ?? 1, seed: seed)
            default: sampling = .greedy
            }
        }
        var modo: GenerationOptions.ToolCallingMode?
        switch v["toolCallingMode"]?.comoTexto {
        case "allowed"?: modo = .allowed
        case "required"?: modo = .required
        case "disallowed"?: modo = .disallowed
        default: modo = nil
        }
        return GenerationOptions(samplingMode: sampling, temperature: v["temperature"]?.comoNumero,
                                 maximumResponseTokens: v["maximumResponseTokens"]?.comoNumero.map { Int($0) },
                                 toolCallingMode: modo)
    }

    static func json(_ c: ContextOptions) -> ValorJSON {
        var j = ObjetoJSON()
        j.por("includeSchemaInPrompt", c.includeSchemaInPrompt.map { ValorJSON.booleano($0) })
        if let r = c.reasoningLevel {
            switch r {
            case .light: j.por("reasoningLevel", .texto("light"))
            case .moderate: j.por("reasoningLevel", .texto("moderate"))
            case .deep: j.por("reasoningLevel", .texto("deep"))
            case .custom(let s): j.por("reasoningLevel", .texto("custom:" + s))
            }
        }
        return j.valor
    }

    static func contexto(_ v: ValorJSON?) -> ContextOptions {
        guard let v = v else { return ContextOptions() }
        var nivel: ContextOptions.ReasoningLevel?
        if let s = v["reasoningLevel"]?.comoTexto {
            switch s {
            case "light": nivel = .light
            case "moderate": nivel = .moderate
            case "deep": nivel = .deep
            default: nivel = .custom(s.hasPrefix("custom:") ? String(s.dropFirst(7)) : s)
            }
        }
        return ContextOptions(includeSchemaInPrompt: v["includeSchemaInPrompt"]?.comoBool, reasoningLevel: nivel)
    }

    // entradas

    static func json(_ e: Transcript.Entry) -> ValorJSON {
        var o = ObjetoJSON()
        o.por("id", .texto(e.id))
        switch e {
        case .instructions(let i):
            o.por("role", .texto("instructions"))
            o.por("contents", .lista(i.segments.map { json($0) }))
            o.por("tools", .lista(i.toolDefinitions.map { t in
                var d = ObjetoJSON()
                d.por("name", .texto(t.name))
                d.por("description", .texto(t.description))
                d.por("parameters", t.parametros.json)
                return d.valor
            }))
        case .prompt(let p):
            o.por("role", .texto("user"))
            o.por("contents", .lista(p.segments.map { json($0) }))
            o.por("options", json(p.options))
            o.por("contextOptions", json(p.contextOptions))
            if !p.metadata.isEmpty { o.por("metadata", metadados(p.metadata)) }
            if let f = p.responseFormat, case .schema(let s) = f.kind { o.por("responseFormat", s.json) }
        case .toolCalls(let c):
            o.por("role", .texto("toolCalls"))
            o.por("calls", .lista(c.chamadas.map { t in
                var d = ObjetoJSON()
                d.por("id", .texto(t.id))
                d.por("name", .texto(t.toolName))
                d.por("arguments", conteudo(t.argumentos))
                if !t.metadata.isEmpty { d.por("metadata", metadados(t.metadata)) }
                return d.valor
            }))
        case .toolOutput(let t):
            o.por("role", .texto("tool"))
            o.por("toolName", .texto(t.toolName))
            o.por("contents", .lista(t.segments.map { json($0) }))
        case .response(let r):
            o.por("role", .texto("response"))
            o.por("assetIDs", .lista(r.assetIDs.map { ValorJSON.texto($0) }))
            o.por("contents", .lista(r.segments.map { json($0) }))
            if !r._metadata.isEmpty { o.por("metadata", metadados(r._metadata)) }
        case .reasoning(let r):
            o.por("role", .texto("reasoning"))
            o.por("contents", .lista(r.segments.map { json($0) }))
            o.por("signature", r.signature.map { ValorJSON.texto($0.base64EncodedString()) })
            if !r.metadata.isEmpty { o.por("metadata", metadados(r.metadata)) }
        case .data(let d):
            o.por("role", .texto("data"))
            o.por("contentType", .texto(d.contentType.identifier))
            o.por("content", .texto(d.content.base64EncodedString()))
            o.por("metadata", conteudo(d.metadata))
        }
        return o.valor
    }

    static func entrada(_ v: ValorJSON, caminho: [any CodingKey]) throws -> Transcript.Entry {
        let id = v["id"]?.comoTexto ?? UUID().uuidString
        let segs = try segmentos(v["contents"], caminho: caminho)
        switch v["role"]?.comoTexto {
        case "instructions"?:
            var defs: [Transcript.ToolDefinition] = []
            for t in v["tools"]?.comoLista ?? [] {
                defs.append(Transcript.ToolDefinition(name: t["name"]?.comoTexto ?? "",
                                                      description: t["description"]?.comoTexto ?? "",
                                                      parameters: GenerationSchema(json: t["parameters"] ?? ValorJSON.objetoVazio)))
            }
            return .instructions(Transcript.Instructions(id: id, segments: segs, toolDefinitions: defs))
        case "user"?:
            var p = Transcript.Prompt(id: id, metadata: [:], segments: segs, options: opcoes(v["options"]),
                                      responseFormat: v["responseFormat"].map { Transcript.ResponseFormat(schema: GenerationSchema(json: $0)) },
                                      contextOptions: contexto(v["contextOptions"]))
            p.metadata = lerMetadados(v["metadata"])
            return .prompt(p)
        case "toolCalls"?:
            var chamadas: [Transcript.ToolCall] = []
            for c in v["calls"]?.comoLista ?? [] {
                var t = Transcript.ToolCall(id: c["id"]?.comoTexto ?? UUID().uuidString, toolName: c["name"]?.comoTexto ?? "",
                                            arguments: GeneratedContent(valorJSON: c["arguments"] ?? ValorJSON.objetoVazio, completo: true))
                t.metadata = lerMetadados(c["metadata"])
                chamadas.append(t)
            }
            return .toolCalls(Transcript.ToolCalls(id: id, chamadas))
        case "tool"?:
            return .toolOutput(Transcript.ToolOutput(id: id, toolName: v["toolName"]?.comoTexto ?? "", segments: segs))
        case "response"?:
            var r = Transcript.Response(id: id, assetIDs: v["assetIDs"]?.comoListaDeTextos ?? [], segments: segs)
            let m = lerMetadados(v["metadata"])
            if !m.isEmpty { r._metadata = m }
            return .response(r)
        case "reasoning"?:
            var r = Transcript.Reasoning(id: id, segments: segs, signature: v["signature"]?.comoTexto.flatMap { Data(base64Encoded: $0) })
            r.metadata = lerMetadados(v["metadata"])
            return .reasoning(r)
        case "data"?:
            let meta = v["metadata"].map { GeneratedContent(valorJSON: $0, completo: true) } ?? GeneratedContent(properties: [:])
            return .data(Transcript.DataEntry(id: id, contentType: tipoUT(v["contentType"]?.comoTexto),
                                              content: dados(v["content"]), metadata: meta))
        default:
            throw falha("entrada de papel desconhecido no Transcript", caminho)
        }
    }
}
