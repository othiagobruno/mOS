// mOS — Speech: SFCustomLanguageModelData, os dados de treino de um modelo de linguagem próprio (contagens de frases,
// geradores por modelo de frase com classes, pronúncias). A montagem, a expansão dos modelos e o Codable funcionam
// como no macOS; export(to:) grava os dados em JSON (o mOS não tem o compilador de modelos de fala da Apple, então o
// arquivo não serve ao SFSpeechLanguageModel do macOS, só ao próprio Codable).

import Foundation

public protocol DataInsertable {
    func insert(data: SFCustomLanguageModelData)
}

public protocol TemplateInsertable {
    func insert(generator: SFCustomLanguageModelData.TemplatePhraseCountGenerator)
}

/// A junção de vários DataInsertable (o que os result builders devolvem).
struct GrupoDeDados: DataInsertable {
    let itens: [any DataInsertable]
    func insert(data: SFCustomLanguageModelData) { for i in itens { i.insert(data: data) } }
}

struct GrupoDeModelos: TemplateInsertable {
    let itens: [any TemplateInsertable]
    func insert(generator: SFCustomLanguageModelData.TemplatePhraseCountGenerator) { for i in itens { i.insert(generator: generator) } }
}

public class SFCustomLanguageModelData: Hashable, Codable {
    public struct PhraseCount: Hashable, Sendable, CustomStringConvertible, Codable, DataInsertable {
        public let phrase: String
        public let count: Int

        public init(phrase: String, count: Int) {
            self.phrase = phrase
            self.count = count
        }

        public var description: String { "\(phrase) (\(count))" }

        public func insert(data: SFCustomLanguageModelData) { data.insert(phraseCount: self) }
    }

    public struct CustomPronunciation: Hashable, Sendable, CustomStringConvertible, Codable, DataInsertable {
        public let grapheme: String
        public let phonemes: [String]

        public init(grapheme: String, phonemes: [String]) {
            self.grapheme = grapheme
            self.phonemes = phonemes
        }

        public var description: String { "\(grapheme): \(phonemes.joined(separator: " "))" }

        public func insert(data: SFCustomLanguageModelData) { data.insert(term: self) }
    }

    @resultBuilder
    public struct DataInsertableBuilder {
        public static func buildBlock(_ components: any DataInsertable...) -> any DataInsertable { GrupoDeDados(itens: components) }
        public static func buildEither(first: any DataInsertable) -> any DataInsertable { first }
        public static func buildEither(second: any DataInsertable) -> any DataInsertable { second }
        public static func buildOptional(_ component: (any DataInsertable)?) -> any DataInsertable {
            component ?? GrupoDeDados(itens: [])
        }
        public static func buildArray(_ components: [any DataInsertable]) -> any DataInsertable { GrupoDeDados(itens: components) }
    }

    /// Um gerador de contagens de frases. O gerador base não tem frases próprias; o TemplatePhraseCountGenerator
    /// gera as frases dos modelos.
    public class PhraseCountGenerator: Hashable, Codable, AsyncSequence, DataInsertable {
        public typealias AsyncIterator = SFCustomLanguageModelData.PhraseCountGenerator.Iterator
        public typealias Element = SFCustomLanguageModelData.PhraseCount

        public func makeAsyncIterator() -> SFCustomLanguageModelData.PhraseCountGenerator.Iterator {
            Iterator(frases: [])
        }

        public init() {}

        public class Iterator: AsyncIteratorProtocol {
            public typealias Element = SFCustomLanguageModelData.PhraseCount

            var frases: [SFCustomLanguageModelData.PhraseCount]
            var posicao = 0

            init(frases: [SFCustomLanguageModelData.PhraseCount]) { self.frases = frases }

            public func next() async throws -> SFCustomLanguageModelData.PhraseCount? {
                guard posicao < frases.count else { return nil }
                posicao += 1
                return frases[posicao - 1]
            }

            @_implements(AsyncIteratorProtocol, Failure) public typealias __AsyncIteratorProtocol_Failure = any Error
        }

        public static func == (lhs: SFCustomLanguageModelData.PhraseCountGenerator,
                               rhs: SFCustomLanguageModelData.PhraseCountGenerator) -> Bool {
            lhs.igual(rhs)
        }

        func igual(_ outro: PhraseCountGenerator) -> Bool { type(of: outro) == PhraseCountGenerator.self }

        public func hash(into hasher: inout Hasher) { hasher.combine(0) }

        public func insert(data: SFCustomLanguageModelData) { data.insert(phraseCountGenerator: self) }

        @_implements(AsyncSequence, Failure) public typealias __AsyncSequence_Failure = any Error

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encodeNil()
        }

        public required init(from decoder: any Decoder) throws {}
    }

    public class TemplatePhraseCountGenerator: PhraseCountGenerator {
        public struct Template: Hashable, Codable, TemplateInsertable {
            public let body: String
            public let count: Int

            public init(_ body: String, count: Int) {
                self.body = body
                self.count = count
            }

            public func insert(generator: SFCustomLanguageModelData.TemplatePhraseCountGenerator) {
                generator.insert(template: body, count: count)
            }
        }

        var modelos: [Template] = []
        var classes: [String: [String]] = [:]

        public class Iterator: PhraseCountGenerator.Iterator {
            public typealias Element = SFCustomLanguageModelData.PhraseCount

            /// Cada modelo vira uma frase por combinação dos valores das classes que ele cita como <classe>, com a
            /// contagem do modelo.
            public init(templates: [SFCustomLanguageModelData.TemplatePhraseCountGenerator.Template],
                        templateClasses: [String: [String]]) {
                var frases: [SFCustomLanguageModelData.PhraseCount] = []
                for t in templates {
                    for f in Iterator.expandir(t.body, templateClasses) {
                        frases.append(SFCustomLanguageModelData.PhraseCount(phrase: f, count: t.count))
                    }
                }
                super.init(frases: frases)
            }

            static func expandir(_ corpo: String, _ classes: [String: [String]]) -> [String] {
                guard let a = corpo.firstIndex(of: "<"), let b = corpo[a...].firstIndex(of: ">") else { return [corpo] }
                let nome = String(corpo[corpo.index(after: a)..<b])
                let antes = String(corpo[..<a])
                let resto = expandir(String(corpo[corpo.index(after: b)...]), classes)
                guard let valores = classes[nome] else {
                    return resto.map { antes + "<\(nome)>" + $0 }
                }
                var out: [String] = []
                for v in valores { for r in resto { out.append(antes + v + r) } }
                return out
            }

            override public func next() async throws -> SFCustomLanguageModelData.PhraseCount? {
                try await super.next()
            }
        }

        public func insert(template: String, count: Int) { modelos.append(Template(template, count: count)) }

        public func define(className: String, values: [String]) { classes[className] = values }

        override public func makeAsyncIterator() -> SFCustomLanguageModelData.PhraseCountGenerator.Iterator {
            Iterator(templates: modelos, templateClasses: classes)
        }

        override func igual(_ outro: PhraseCountGenerator) -> Bool {
            guard let o = outro as? TemplatePhraseCountGenerator else { return false }
            return modelos == o.modelos && classes == o.classes
        }

        public static func == (lhs: SFCustomLanguageModelData.TemplatePhraseCountGenerator,
                               rhs: SFCustomLanguageModelData.TemplatePhraseCountGenerator) -> Bool {
            lhs.igual(rhs)
        }

        override public func hash(into hasher: inout Hasher) {
            hasher.combine(modelos)
            hasher.combine(classes)
        }

        override public init() { super.init() }

        enum Chave: String, CodingKey { case templates, classes }

        public required init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chave.self)
            modelos = try c.decodeIfPresent([Template].self, forKey: .templates) ?? []
            classes = try c.decodeIfPresent([String: [String]].self, forKey: .classes) ?? [:]
            super.init()
        }

        override public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chave.self)
            try c.encode(modelos, forKey: .templates)
            try c.encode(classes, forKey: .classes)
        }
    }

    public struct CompoundTemplate: TemplateInsertable {
        let partes: [any TemplateInsertable]

        public init(_ components: [any TemplateInsertable]) { partes = components }

        public func insert(generator: SFCustomLanguageModelData.TemplatePhraseCountGenerator) {
            for p in partes { p.insert(generator: generator) }
        }
    }

    @resultBuilder
    public struct TemplateInsertableBuilder {
        public static func buildBlock(_ components: any TemplateInsertable...) -> any TemplateInsertable {
            GrupoDeModelos(itens: components)
        }
        public static func buildEither(first: any TemplateInsertable) -> any TemplateInsertable { first }
        public static func buildEither(second: any TemplateInsertable) -> any TemplateInsertable { second }
        public static func buildOptional(_ component: (any TemplateInsertable)?) -> any TemplateInsertable {
            component ?? GrupoDeModelos(itens: [])
        }
        public static func buildArray(_ components: [any TemplateInsertable]) -> any TemplateInsertable {
            GrupoDeModelos(itens: components)
        }
    }

    public struct PhraseCountsFromTemplates: DataInsertable {
        let classes: [String: [String]]
        let modelos: any TemplateInsertable

        public init(classes: [String: [String]],
                    @SFCustomLanguageModelData.TemplateInsertableBuilder builder: () -> any TemplateInsertable) {
            self.classes = classes
            self.modelos = builder()
        }

        public func insert(data: SFCustomLanguageModelData) {
            let g = TemplatePhraseCountGenerator()
            for (k, v) in classes { g.define(className: k, values: v) }
            modelos.insert(generator: g)
            data.insert(phraseCountGenerator: g)
        }
    }

    public final let locale: Locale
    public final let identifier: String
    public final let version: String

    var contagens: [PhraseCount] = []
    var geradores: [PhraseCountGenerator] = []
    var pronuncias: [CustomPronunciation] = []

    /// O inventário de fonemas vem do modelo de fala da língua; sem modelos no mOS, nenhum.
    public static func supportedPhonemes(locale: Locale) -> [String] { [] }

    public init(locale: Locale, identifier: String, version: String) {
        self.locale = locale
        self.identifier = identifier
        self.version = version
    }

    public convenience init(locale: Locale, identifier: String, version: String,
                            @SFCustomLanguageModelData.DataInsertableBuilder builder: () -> any DataInsertable) {
        self.init(locale: locale, identifier: identifier, version: version)
        builder().insert(data: self)
    }

    public func insert(phraseCount: SFCustomLanguageModelData.PhraseCount) { contagens.append(phraseCount) }

    public func insert(phraseCountGenerator: SFCustomLanguageModelData.PhraseCountGenerator) { geradores.append(phraseCountGenerator) }

    public func insert(term: SFCustomLanguageModelData.CustomPronunciation) { pronuncias.append(term) }

    /// Grava os dados (com as frases dos geradores já expandidas) em JSON no caminho dado.
    public func export(to path: URL) async throws {
        var frases = contagens
        for g in geradores {
            for try await f in g { frases.append(f) }
        }
        struct Exportado: Encodable {
            let locale: String
            let identifier: String
            let version: String
            let phraseCounts: [PhraseCount]
            let customPronunciations: [CustomPronunciation]
        }
        let e = JSONEncoder()
        e.outputFormatting = [.prettyPrinted, .sortedKeys]
        let dados = try e.encode(Exportado(locale: locale.identifier, identifier: identifier, version: version,
                                           phraseCounts: frases, customPronunciations: pronuncias))
        try dados.write(to: path, options: .atomic)
    }

    public static func == (lhs: SFCustomLanguageModelData, rhs: SFCustomLanguageModelData) -> Bool {
        lhs.locale.identifier == rhs.locale.identifier && lhs.identifier == rhs.identifier && lhs.version == rhs.version
            && lhs.contagens == rhs.contagens && lhs.pronuncias == rhs.pronuncias && lhs.geradores == rhs.geradores
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(locale.identifier)
        hasher.combine(identifier)
        hasher.combine(version)
        hasher.combine(contagens)
        hasher.combine(pronuncias)
    }

    enum Chave: String, CodingKey { case locale, identifier, version, phraseCounts, templateGenerators, customPronunciations }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chave.self)
        try c.encode(locale.identifier, forKey: .locale)
        try c.encode(identifier, forKey: .identifier)
        try c.encode(version, forKey: .version)
        try c.encode(contagens, forKey: .phraseCounts)
        try c.encode(geradores.compactMap { $0 as? TemplatePhraseCountGenerator }, forKey: .templateGenerators)
        try c.encode(pronuncias, forKey: .customPronunciations)
    }

    public required init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chave.self)
        locale = Locale(identifier: try c.decode(String.self, forKey: .locale))
        identifier = try c.decode(String.self, forKey: .identifier)
        version = try c.decode(String.self, forKey: .version)
        contagens = try c.decodeIfPresent([PhraseCount].self, forKey: .phraseCounts) ?? []
        geradores = try c.decodeIfPresent([TemplatePhraseCountGenerator].self, forKey: .templateGenerators) ?? []
        pronuncias = try c.decodeIfPresent([CustomPronunciation].self, forKey: .customPronunciations) ?? []
    }
}

extension SFAcousticFeature {
    /// Os valores por quadro de áudio, como Double (a propriedade ObjC é um NSArray de NSNumber).
    public var acousticFeatureValuePerFrame: [Double] {
        __acousticFeatureValuePerFrame.compactMap { ($0 as? NSNumber)?.doubleValue }
    }
}
