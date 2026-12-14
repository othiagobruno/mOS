// mOS — FoundationModels: GeneratedContent (o conteúdo estruturado que o modelo gera), GenerationID e os protocolos
// Generable / ConvertibleFromGeneratedContent / ConvertibleToGeneratedContent, com as conformidades dos tipos básicos.
// Tudo isso funciona sem o modelo: é o mesmo conteúdo que o código gerado pela macro @Generable monta e lê, e o
// init(json:) aceita o JSON parcial que chega durante o streaming.

import Foundation

// MARK: - GenerationID

public struct GenerationID: Sendable, Hashable {
    let valor: UUID

    public static func == (a: GenerationID, b: GenerationID) -> Bool { a.valor == b.valor }
    public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
}

extension GenerationID {
    public init() { valor = UUID() }
}

// MARK: - protocolos

public protocol Generable: ConvertibleFromGeneratedContent, ConvertibleToGeneratedContent {
    associatedtype PartiallyGenerated: ConvertibleFromGeneratedContent = Self
    static var generationSchema: GenerationSchema { get }
}

extension Generable {
    public func asPartiallyGenerated() -> Self.PartiallyGenerated {
        if let mesmo = self as? Self.PartiallyGenerated { return mesmo }
        do {
            return try Self.PartiallyGenerated(generatedContent)
        } catch {
            preconditionFailure("FoundationModels: \(Self.self).PartiallyGenerated não aceita o conteúdo de \(Self.self): \(error)")
        }
    }
}

public protocol ConvertibleFromGeneratedContent: SendableMetatype {
    init(_ content: GeneratedContent) throws
}

public protocol ConvertibleToGeneratedContent: InstructionsRepresentable, PromptRepresentable {
    var generatedContent: GeneratedContent { get }
}

extension ConvertibleToGeneratedContent {
    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto(generatedContent.jsonString)])
    }

    public var promptRepresentation: Prompt {
        return Prompt(segmentos: [Transcript.Segment.deTexto(generatedContent.jsonString)])
    }
}

extension Generable {
    /// Um valor Generable entra no prompt como segmento estruturado, com o nome do tipo como esquema.
    public var promptRepresentation: Prompt {
        let s = Transcript.StructuredSegment(schemaName: String(describing: Self.self), content: generatedContent)
        return Prompt(segmentos: [.structure(s)])
    }

    public var instructionsRepresentation: Instructions {
        let s = Transcript.StructuredSegment(schemaName: String(describing: Self.self), content: generatedContent)
        return Instructions(segmentos: [.structure(s)])
    }
}

extension Optional where Wrapped: Generable {
    public typealias PartiallyGenerated = Wrapped.PartiallyGenerated
}

extension Optional: ConvertibleToGeneratedContent, PromptRepresentable, InstructionsRepresentable
    where Wrapped: ConvertibleToGeneratedContent {
    public var generatedContent: GeneratedContent {
        switch self {
        case .some(let v): return v.generatedContent
        case .none: return GeneratedContent(kind: .null)
        }
    }
}

/// O erro de quando o conteúdo não tem a forma do tipo pedido (o mesmo caso que a sessão do macOS 26 informa como
/// GenerationError.decodingFailure).
func erroDeConversao(_ conteudo: GeneratedContent, _ tipo: String) -> LanguageModelSession.GenerationError {
    .decodingFailure(.init(debugDescription: "o conteúdo gerado \(conteudo.jsonString) não é um \(tipo)"))
}

// MARK: - tipos básicos

extension Bool: Generable {
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .booleano) }

    public init(_ content: GeneratedContent) throws {
        guard case .bool(let b) = content.kind else { throw erroDeConversao(content, "Bool") }
        self = b
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .bool(self)) }

    public var promptRepresentation: Prompt { return Prompt(segmentos: [Transcript.Segment.deTexto(self ? "true" : "false")]) }

    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto(self ? "true" : "false")])
    }
}

extension String: Generable {
    public static var generationSchema: GenerationSchema {
        GenerationSchema(raiz: .texto(constante: nil, opcoes: nil, padrao: false))
    }

    public init(_ content: GeneratedContent) throws {
        guard case .string(let s) = content.kind else { throw erroDeConversao(content, "String") }
        self = s
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .string(self)) }
}

extension Int: Generable {
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .inteiro(minimo: nil, maximo: nil)) }

    public init(_ content: GeneratedContent) throws {
        guard case .number(let d) = content.kind, d == d.rounded(), let v = Int(exactly: d) else {
            throw erroDeConversao(content, "Int")
        }
        self = v
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .number(Double(self))) }

    public var promptRepresentation: Prompt { return Prompt(segmentos: [Transcript.Segment.deTexto(String(self))]) }

    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto(String(self))])
    }
}

extension Float: Generable {
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .numero(minimo: nil, maximo: nil)) }

    public init(_ content: GeneratedContent) throws {
        guard case .number(let d) = content.kind else { throw erroDeConversao(content, "Float") }
        self = Float(d)
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .number(Double(self))) }

    public var promptRepresentation: Prompt { return Prompt(segmentos: [Transcript.Segment.deTexto("\(self)")]) }

    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto("\(self)")])
    }
}

extension Double: Generable {
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .numero(minimo: nil, maximo: nil)) }

    public init(_ content: GeneratedContent) throws {
        guard case .number(let d) = content.kind else { throw erroDeConversao(content, "Double") }
        self = d
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .number(self)) }

    public var promptRepresentation: Prompt { return Prompt(segmentos: [Transcript.Segment.deTexto("\(self)")]) }

    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto("\(self)")])
    }
}

extension Array: Generable where Element: Generable {
    public typealias PartiallyGenerated = [Element.PartiallyGenerated]

    public static var generationSchema: GenerationSchema {
        let item = Element.generationSchema
        return GenerationSchema(raiz: .lista(item: item.raiz, minimo: nil, maximo: nil), definicoes: item.definicoes)
    }
}

extension Array: ConvertibleToGeneratedContent where Element: ConvertibleToGeneratedContent {
    public var generatedContent: GeneratedContent {
        GeneratedContent(kind: .array(map { $0.generatedContent }))
    }
}

extension Array: ConvertibleFromGeneratedContent where Element: ConvertibleFromGeneratedContent {
    public init(_ content: GeneratedContent) throws {
        guard case .array(let itens) = content.kind else { throw erroDeConversao(content, "Array") }
        var out: [Element] = []
        out.reserveCapacity(itens.count)
        for item in itens { out.append(try Element(item)) }
        self = out
    }
}

extension Never: Generable {
    public static var generationSchema: GenerationSchema {
        GenerationSchema(raiz: .alternativas(nome: "Never", descricao: nil, tipos: []))
    }

    public init(_ content: GeneratedContent) throws {
        throw erroDeConversao(content, "Never")
    }

    public var generatedContent: GeneratedContent {
        switch self {}
    }
}

// MARK: - GeneratedContent

public struct GeneratedContent: Sendable, Equatable, Generable {
    public var id: GenerationID?
    var tipo: Kind
    var completo: Bool

    init(tipo: Kind, id: GenerationID?, completo: Bool) {
        self.tipo = tipo
        self.id = id
        self.completo = completo
    }

    public static func == (a: GeneratedContent, b: GeneratedContent) -> Bool {
        a.tipo == b.tipo && a.id == b.id
    }
}

extension GeneratedContent {
    /// Sem esquema fixo: qualquer valor JSON.
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .qualquer) }

    public init(_ content: GeneratedContent) throws {
        self = content
    }

    public var generatedContent: GeneratedContent { self }

    public init(properties: KeyValuePairs<String, any ConvertibleToGeneratedContent>, id: GenerationID? = nil) {
        var chaves: [String] = []
        var valores: [String: GeneratedContent] = [:]
        for (k, v) in properties {
            if valores[k] == nil { chaves.append(k) }
            valores[k] = v.generatedContent
        }
        self.init(tipo: .structure(properties: valores, orderedKeys: chaves), id: id, completo: true)
    }

    public init<S>(properties: S, id: GenerationID? = nil,
                   uniquingKeysWith combine: (GeneratedContent, GeneratedContent) throws -> some ConvertibleToGeneratedContent)
        rethrows where S: Sequence, S.Element == (String, any ConvertibleToGeneratedContent) {
        var chaves: [String] = []
        var valores: [String: GeneratedContent] = [:]
        for (k, v) in properties {
            let novo = v.generatedContent
            if let antigo = valores[k] {
                valores[k] = try combine(antigo, novo).generatedContent
            } else {
                chaves.append(k)
                valores[k] = novo
            }
        }
        self.init(tipo: .structure(properties: valores, orderedKeys: chaves), id: id, completo: true)
    }

    public init<S>(elements: S, id: GenerationID? = nil) where S: Sequence, S.Element == any ConvertibleToGeneratedContent {
        var itens: [GeneratedContent] = []
        for e in elements { itens.append(e.generatedContent) }
        self.init(tipo: .array(itens), id: id, completo: true)
    }

    public init(_ value: some ConvertibleToGeneratedContent) {
        self = value.generatedContent
    }

    public init(_ value: some ConvertibleToGeneratedContent, id: GenerationID) {
        self = value.generatedContent
        self.id = id
    }

    /// Lê o JSON que o modelo gerou. Um JSON cortado no meio (streaming) dá o conteúdo que já chegou, com
    /// isComplete == false; texto que não é JSON lança ParsingError.
    public init(json: String) throws {
        var leitor = LeitorJSON(json)
        do {
            let v = try leitor.lerDocumento()
            self.init(valorJSON: v, completo: !leitor.truncado)
        } catch {
            throw ParsingError(rawContent: json, underlyingError: error,
                               debugDescription: "o texto não é JSON válido: \(error)")
        }
    }

    public var jsonString: String { valorJSON.serializado() }

    public func value<Value>(_ type: Value.Type = Value.self) throws -> Value where Value: ConvertibleFromGeneratedContent {
        try Value(self)
    }

    public func value<Value>(_ type: Value.Type = Value.self, forProperty property: String) throws -> Value
        where Value: ConvertibleFromGeneratedContent {
        guard case .structure(let props, _) = tipo else { throw erroDeConversao(self, "objeto com a propriedade \(property)") }
        guard let v = props[property] else {
            throw LanguageModelSession.GenerationError.decodingFailure(
                .init(debugDescription: "o conteúdo gerado não tem a propriedade \(property)"))
        }
        return try Value(v)
    }

    public func value<Value>(_ type: Value?.Type = Value?.self, forProperty property: String) throws -> Value?
        where Value: ConvertibleFromGeneratedContent {
        guard case .structure(let props, _) = tipo else { throw erroDeConversao(self, "objeto com a propriedade \(property)") }
        guard let v = props[property] else { return nil }
        if case .null = v.tipo { return nil }
        return try Value(v)
    }

    public var isComplete: Bool { completo }
}

extension GeneratedContent: CustomDebugStringConvertible {
    public var debugDescription: String { valorJSON.serializado(identado: true) }
}

extension GeneratedContent {
    public enum Kind: Equatable, Sendable {
        case null
        case bool(Bool)
        case number(Double)
        case string(String)
        case array([GeneratedContent])
        case structure(properties: [String: GeneratedContent], orderedKeys: [String])
    }
}

extension GeneratedContent {
    public init(kind: GeneratedContent.Kind, id: GenerationID? = nil) {
        self.init(tipo: kind, id: id, completo: true)
    }

    public var kind: GeneratedContent.Kind { tipo }
}

extension GeneratedContent {
    public struct ParsingError: LocalizedError, Sendable {
        public var rawContent: String
        public var underlyingError: (any Error)?
        public var debugDescription: String

        public init(rawContent: String, underlyingError: (any Error)? = nil, debugDescription: String) {
            self.rawContent = rawContent
            self.underlyingError = underlyingError
            self.debugDescription = debugDescription
        }
    }
}

extension GeneratedContent.ParsingError: CustomDebugStringConvertible {}

extension GeneratedContent.ParsingError {
    public var errorDescription: String? { "Não foi possível ler o conteúdo gerado: \(debugDescription)" }
}

// MARK: - ponte com o JSON interno

extension GeneratedContent {
    init(valorJSON v: ValorJSON, completo: Bool) {
        let t: Kind
        switch v {
        case .nulo: t = .null
        case .booleano(let b): t = .bool(b)
        case .numero(let d): t = .number(d)
        case .texto(let s): t = .string(s)
        case .lista(let itens):
            t = .array(itens.map { GeneratedContent(valorJSON: $0, completo: completo) })
        case .objeto(let chaves, let valores):
            var props: [String: GeneratedContent] = [:]
            for k in chaves { props[k] = GeneratedContent(valorJSON: valores[k] ?? ValorJSON.nulo, completo: completo) }
            t = .structure(properties: props, orderedKeys: chaves)
        }
        self.init(tipo: t, id: nil, completo: completo)
    }

    var valorJSON: ValorJSON {
        switch tipo {
        case .null: return .nulo
        case .bool(let b): return .booleano(b)
        case .number(let d): return .numero(d)
        case .string(let s): return .texto(s)
        case .array(let itens): return .lista(itens.map { $0.valorJSON })
        case .structure(let props, let ordem):
            var chaves = ordem.filter { props[$0] != nil }
            for k in props.keys.sorted() where !chaves.contains(k) { chaves.append(k) }
            var valores: [String: ValorJSON] = [:]
            for k in chaves { valores[k] = props[k]?.valorJSON ?? ValorJSON.nulo }
            return .objeto(chaves: chaves, valores: valores)
        }
    }
}
