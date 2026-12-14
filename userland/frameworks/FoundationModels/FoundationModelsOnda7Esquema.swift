// mOS — FoundationModels: GenerationGuide, GenerationSchema e DynamicGenerationSchema. O esquema é uma árvore interna
// (NoEsquema) que vira JSON Schema no Codable e no debugDescription; o GenerationSchema(root:dependencies:) confere os
// tipos duplicados, as propriedades repetidas, as escolhas vazias e as referências sem definição, e lança o
// SchemaError do framework em cada caso.

import Foundation

// MARK: - árvore interna

struct PropriedadeEsquema: Sendable, Equatable {
    var nome: String
    var descricao: String?
    var no: NoEsquema
    var opcional: Bool
}

indirect enum NoEsquema: Sendable, Equatable {
    case qualquer
    case nulo
    case booleano
    case inteiro(minimo: Double?, maximo: Double?)
    case numero(minimo: Double?, maximo: Double?)
    case texto(constante: String?, opcoes: [String]?, padrao: Bool)
    case lista(item: NoEsquema, minimo: Int?, maximo: Int?)
    case objeto(nome: String, descricao: String?, propriedades: [PropriedadeEsquema], nuloExplicito: Bool)
    case enumeracao(nome: String, descricao: String?, opcoes: [String])
    case alternativas(nome: String, descricao: String?, tipos: [NoEsquema])
    case referencia(String)

    var nome: String {
        switch self {
        case .objeto(let n, _, _, _): return n
        case .enumeracao(let n, _, _): return n
        case .alternativas(let n, _, _): return n
        case .referencia(let n): return n
        case .texto: return "String"
        case .inteiro: return "Int"
        case .numero: return "Double"
        case .booleano: return "Bool"
        case .nulo: return "Null"
        case .qualquer: return "GeneratedContent"
        case .lista(let item, _, _): return "[\(item.nome)]"
        }
    }

    /// O nome de um tipo que pode ser definido e referenciado (objeto, enumeração ou alternativas).
    var nomeDeTipo: String? {
        switch self {
        case .objeto(let n, _, _, _): return n
        case .enumeracao(let n, _, _): return n
        case .alternativas(let n, _, _): return n
        default: return nil
        }
    }
}

/// As definições ($defs) de um esquema, na ordem em que entraram.
struct Definicoes: Sendable, Equatable {
    var ordem: [String] = []
    var nos: [String: NoEsquema] = [:]

    mutating func inserir(_ nome: String, _ no: NoEsquema) {
        if nos[nome] == nil { ordem.append(nome) }
        nos[nome] = no
    }

    mutating func juntar(_ outras: Definicoes) {
        for n in outras.ordem where nos[n] == nil {
            if let no = outras.nos[n] { inserir(n, no) }
        }
    }
}

// MARK: - guias

enum RegraGuia: Sendable, Equatable {
    case constante(String)
    case umDe([String])
    case padrao
    case minimo(Double)
    case maximo(Double)
    case minimoItens(Int)
    case maximoItens(Int)
    case elemento([RegraGuia])
}

func aplicarRegras(_ regras: [RegraGuia], a no: NoEsquema) -> NoEsquema {
    var r = no
    for g in regras {
        switch (g, r) {
        case (.constante(let c), .texto(_, let o, let p)): r = .texto(constante: c, opcoes: o, padrao: p)
        case (.umDe(let v), .texto(let c, _, let p)): r = .texto(constante: c, opcoes: v, padrao: p)
        case (.padrao, .texto(let c, let o, _)): r = .texto(constante: c, opcoes: o, padrao: true)
        case (.minimo(let m), .inteiro(_, let mx)): r = .inteiro(minimo: m, maximo: mx)
        case (.maximo(let m), .inteiro(let mn, _)): r = .inteiro(minimo: mn, maximo: m)
        case (.minimo(let m), .numero(_, let mx)): r = .numero(minimo: m, maximo: mx)
        case (.maximo(let m), .numero(let mn, _)): r = .numero(minimo: mn, maximo: m)
        case (.minimoItens(let n), .lista(let it, _, let mx)): r = .lista(item: it, minimo: n, maximo: mx)
        case (.maximoItens(let n), .lista(let it, let mn, _)): r = .lista(item: it, minimo: mn, maximo: n)
        case (.elemento(let rs), .lista(let it, let mn, let mx)):
            r = .lista(item: aplicarRegras(rs, a: it), minimo: mn, maximo: mx)
        default:
            break
        }
    }
    return r
}

public struct GenerationGuide<Value> {
    var regras: [RegraGuia]

    init(_ regras: [RegraGuia]) { self.regras = regras }
}

extension GenerationGuide where Value == String {
    public static func constant(_ value: String) -> GenerationGuide<String> { GenerationGuide<String>([.constante(value)]) }

    public static func anyOf(_ values: [String]) -> GenerationGuide<String> { GenerationGuide<String>([.umDe(values)]) }

    /// O Regex não expõe o texto do padrão: o esquema registra que a propriedade tem um padrão.
    public static func pattern<Output>(_ regex: Regex<Output>) -> GenerationGuide<String> {
        GenerationGuide<String>([.padrao])
    }
}

extension GenerationGuide where Value == Int {
    public static func minimum(_ value: Int) -> GenerationGuide<Int> { GenerationGuide<Int>([.minimo(Double(value))]) }

    public static func maximum(_ value: Int) -> GenerationGuide<Int> { GenerationGuide<Int>([.maximo(Double(value))]) }

    public static func range(_ range: ClosedRange<Int>) -> GenerationGuide<Int> {
        GenerationGuide<Int>([.minimo(Double(range.lowerBound)), .maximo(Double(range.upperBound))])
    }
}

extension GenerationGuide where Value == Float {
    public static func minimum(_ value: Float) -> GenerationGuide<Float> { GenerationGuide<Float>([.minimo(Double(value))]) }

    public static func maximum(_ value: Float) -> GenerationGuide<Float> { GenerationGuide<Float>([.maximo(Double(value))]) }

    public static func range(_ range: ClosedRange<Float>) -> GenerationGuide<Float> {
        GenerationGuide<Float>([.minimo(Double(range.lowerBound)), .maximo(Double(range.upperBound))])
    }
}

extension GenerationGuide where Value == Double {
    public static func minimum(_ value: Double) -> GenerationGuide<Double> { GenerationGuide<Double>([.minimo(value)]) }

    public static func maximum(_ value: Double) -> GenerationGuide<Double> { GenerationGuide<Double>([.maximo(value)]) }

    public static func range(_ range: ClosedRange<Double>) -> GenerationGuide<Double> {
        GenerationGuide<Double>([.minimo(range.lowerBound), .maximo(range.upperBound)])
    }
}

extension GenerationGuide {
    public static func minimumCount<Element>(_ count: Int) -> GenerationGuide<[Element]> where Value == [Element] {
        GenerationGuide<[Element]>([.minimoItens(count)])
    }

    public static func maximumCount<Element>(_ count: Int) -> GenerationGuide<[Element]> where Value == [Element] {
        GenerationGuide<[Element]>([.maximoItens(count)])
    }

    public static func count<Element>(_ range: ClosedRange<Int>) -> GenerationGuide<[Element]> where Value == [Element] {
        GenerationGuide<[Element]>([.minimoItens(range.lowerBound), .maximoItens(range.upperBound)])
    }

    public static func count<Element>(_ count: Int) -> GenerationGuide<[Element]> where Value == [Element] {
        GenerationGuide<[Element]>([.minimoItens(count), .maximoItens(count)])
    }

    public static func element<Element>(_ guide: GenerationGuide<Element>) -> GenerationGuide<[Element]>
        where Value == [Element] {
        GenerationGuide<[Element]>([.elemento(guide.regras)])
    }
}

// MARK: - GenerationSchema

public struct GenerationSchema: Sendable {
    var raiz: NoEsquema
    var definicoes: Definicoes

    init(raiz: NoEsquema, definicoes: Definicoes = Definicoes()) {
        self.raiz = raiz
        self.definicoes = definicoes
    }

    func mesmoEsquema(que outro: GenerationSchema) -> Bool {
        raiz == outro.raiz && definicoes == outro.definicoes
    }
}

func nomeDoTipo(_ tipo: any Generable.Type) -> String { String(describing: tipo) }

extension GenerationSchema {
    public var name: String { raiz.nome }
}

extension GenerationSchema {
    public struct Property: Sendable {
        var dado: PropriedadeEsquema
        var definicoes: Definicoes
    }
}

extension GenerationSchema.Property {
    public init<Value>(name: String, description: String? = nil, type: Value.Type, guides: [GenerationGuide<Value>] = [])
        where Value: Generable {
        let s = Value.generationSchema
        let no = aplicarRegras(guides.flatMap { $0.regras }, a: s.raiz)
        self.init(dado: PropriedadeEsquema(nome: name, descricao: description, no: no, opcional: false),
                  definicoes: s.definicoes)
    }

    public init<Value>(name: String, description: String? = nil, type: Value?.Type, guides: [GenerationGuide<Value>] = [])
        where Value: Generable {
        let s = Value.generationSchema
        let no = aplicarRegras(guides.flatMap { $0.regras }, a: s.raiz)
        self.init(dado: PropriedadeEsquema(nome: name, descricao: description, no: no, opcional: true),
                  definicoes: s.definicoes)
    }

    public init<RegexOutput>(name: String, description: String? = nil, type: String.Type,
                             guides: [Regex<RegexOutput>] = []) {
        let no = NoEsquema.texto(constante: nil, opcoes: nil, padrao: !guides.isEmpty)
        self.init(dado: PropriedadeEsquema(nome: name, descricao: description, no: no, opcional: false),
                  definicoes: Definicoes())
    }

    public init<RegexOutput>(name: String, description: String? = nil, type: String?.Type,
                             guides: [Regex<RegexOutput>] = []) {
        let no = NoEsquema.texto(constante: nil, opcoes: nil, padrao: !guides.isEmpty)
        self.init(dado: PropriedadeEsquema(nome: name, descricao: description, no: no, opcional: true),
                  definicoes: Definicoes())
    }
}

extension GenerationSchema {
    public init(type: any Generable.Type, description: String? = nil, properties: [GenerationSchema.Property]) {
        self.init(type: type, description: description, representNilExplicitlyInGeneratedContent: false,
                  properties: properties)
    }
}

extension GenerationSchema: Codable {
    public init(from decoder: any Decoder) throws {
        let v = try ValorJSON(from: decoder)
        self.init(json: v)
    }

    public func encode(to encoder: any Encoder) throws {
        try json.encode(to: encoder)
    }
}

extension GenerationSchema: CustomDebugStringConvertible {
    public var debugDescription: String { json.serializado(identado: true) }
}

extension GenerationSchema {
    public init(type: any Generable.Type, description: String? = nil,
                representNilExplicitlyInGeneratedContent explicitNil: Bool, properties: [GenerationSchema.Property]) {
        var defs = Definicoes()
        for p in properties { defs.juntar(p.definicoes) }
        self.init(raiz: .objeto(nome: nomeDoTipo(type), descricao: description, propriedades: properties.map { $0.dado },
                                nuloExplicito: explicitNil),
                  definicoes: defs)
    }

    public init(type: any Generable.Type, description: String? = nil, anyOf choices: [String]) {
        self.init(raiz: .enumeracao(nome: nomeDoTipo(type), descricao: description, opcoes: choices))
    }

    public init(type: any Generable.Type, description: String? = nil, anyOf types: [any Generable.Type]) {
        var defs = Definicoes()
        var nos: [NoEsquema] = []
        for t in types {
            let s = t.generationSchema
            defs.juntar(s.definicoes)
            nos.append(s.raiz)
        }
        self.init(raiz: .alternativas(nome: nomeDoTipo(type), descricao: description, tipos: nos), definicoes: defs)
    }

    public init(root: DynamicGenerationSchema, dependencies: [DynamicGenerationSchema]) throws {
        var defs = Definicoes()
        var nomes = Set<String>()
        for d in dependencies {
            guard let n = d.no.nomeDeTipo else { continue }
            if !nomes.insert(n).inserted {
                throw SchemaError.duplicateType(schema: root.no.nomeDeTipo, type: n,
                                                context: .init(debugDescription: "o tipo \(n) aparece mais de uma vez nas dependências"))
            }
            defs.inserir(n, d.no)
        }
        defs.juntar(root.definicoes)
        for d in dependencies { defs.juntar(d.definicoes) }
        var conhecidos = Set(defs.ordem)
        if let n = root.no.nomeDeTipo { conhecidos.insert(n) }
        var faltando: [String] = []
        try GenerationSchema.validar(root.no, conhecidos: conhecidos, faltando: &faltando)
        for d in dependencies { try GenerationSchema.validar(d.no, conhecidos: conhecidos, faltando: &faltando) }
        if !faltando.isEmpty {
            throw SchemaError.undefinedReferences(schema: root.no.nomeDeTipo, references: faltando,
                                                  context: .init(debugDescription:
                                                      "referências sem definição: \(faltando.joined(separator: ", "))"))
        }
        self.init(raiz: root.no, definicoes: defs)
    }

    static func validar(_ no: NoEsquema, conhecidos: Set<String>, faltando: inout [String]) throws {
        switch no {
        case .objeto(let nome, _, let props, _):
            var vistos = Set<String>()
            for p in props {
                if !vistos.insert(p.nome).inserted {
                    throw SchemaError.duplicateProperty(schema: nome, property: p.nome,
                                                        context: .init(debugDescription: "a propriedade \(p.nome) de \(nome) aparece mais de uma vez"))
                }
                try validar(p.no, conhecidos: conhecidos, faltando: &faltando)
            }
        case .alternativas(let nome, _, let tipos):
            if tipos.isEmpty {
                throw SchemaError.emptyTypeChoices(schema: nome, context: .init(debugDescription: "\(nome) não tem nenhuma escolha"))
            }
            for t in tipos { try validar(t, conhecidos: conhecidos, faltando: &faltando) }
        case .enumeracao(let nome, _, let opcoes):
            if opcoes.isEmpty {
                throw SchemaError.emptyTypeChoices(schema: nome, context: .init(debugDescription: "\(nome) não tem nenhuma escolha"))
            }
        case .lista(let item, _, _):
            try validar(item, conhecidos: conhecidos, faltando: &faltando)
        case .referencia(let n):
            if !conhecidos.contains(n) && !faltando.contains(n) { faltando.append(n) }
        default:
            break
        }
    }
}

extension GenerationSchema {
    public enum SchemaError: Error, LocalizedError {
        case duplicateType(schema: String?, type: String, context: GenerationSchema.SchemaError.Context)
        case duplicateProperty(schema: String, property: String, context: GenerationSchema.SchemaError.Context)
        case emptyTypeChoices(schema: String, context: GenerationSchema.SchemaError.Context)
        case undefinedReferences(schema: String?, references: [String], context: GenerationSchema.SchemaError.Context)
    }
}

extension GenerationSchema.SchemaError {
    public struct Context: Sendable {
        public let debugDescription: String

        public init(debugDescription: String) { self.debugDescription = debugDescription }
    }
}

extension GenerationSchema.SchemaError {
    public var errorDescription: String? {
        switch self {
        case .duplicateType(_, let t, let c): return "Tipo duplicado no esquema (\(t)): \(c.debugDescription)"
        case .duplicateProperty(let s, let p, let c): return "Propriedade duplicada em \(s) (\(p)): \(c.debugDescription)"
        case .emptyTypeChoices(let s, let c): return "O tipo \(s) não tem escolhas: \(c.debugDescription)"
        case .undefinedReferences(_, let r, let c):
            return "Referências sem definição (\(r.joined(separator: ", "))): \(c.debugDescription)"
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .duplicateType: return "Dê um nome único a cada tipo das dependências."
        case .duplicateProperty: return "Dê um nome único a cada propriedade do tipo."
        case .emptyTypeChoices: return "Inclua ao menos uma escolha no tipo."
        case .undefinedReferences: return "Inclua nas dependências um esquema com cada nome referenciado."
        }
    }
}

// MARK: - DynamicGenerationSchema

public struct DynamicGenerationSchema: Sendable {
    var no: NoEsquema
    var definicoes: Definicoes

    init(no: NoEsquema, definicoes: Definicoes = Definicoes()) {
        self.no = no
        self.definicoes = definicoes
    }
}

extension DynamicGenerationSchema {
    public static var null: DynamicGenerationSchema { DynamicGenerationSchema(no: .nulo) }

    public init(name: String, description: String? = nil, properties: [DynamicGenerationSchema.Property]) {
        self.init(name: name, description: description, representNilExplicitlyInGeneratedContent: false,
                  properties: properties)
    }

    public init(name: String, description: String? = nil, representNilExplicitlyInGeneratedContent explicitNil: Bool,
                properties: [DynamicGenerationSchema.Property]) {
        var defs = Definicoes()
        for p in properties { defs.juntar(p.definicoes) }
        self.init(no: .objeto(nome: name, descricao: description, propriedades: properties.map { $0.dado },
                              nuloExplicito: explicitNil),
                  definicoes: defs)
    }

    public init(name: String, description: String? = nil, anyOf choices: [DynamicGenerationSchema]) {
        var defs = Definicoes()
        for c in choices { defs.juntar(c.definicoes) }
        self.init(no: .alternativas(nome: name, descricao: description, tipos: choices.map { $0.no }), definicoes: defs)
    }

    public init(name: String, description: String? = nil, anyOf choices: [String]) {
        self.init(no: .enumeracao(nome: name, descricao: description, opcoes: choices))
    }

    public init(arrayOf itemSchema: DynamicGenerationSchema, minimumElements: Int? = nil, maximumElements: Int? = nil) {
        self.init(no: .lista(item: itemSchema.no, minimo: minimumElements, maximo: maximumElements),
                  definicoes: itemSchema.definicoes)
    }

    public init<Value>(type: Value.Type, guides: [GenerationGuide<Value>] = []) where Value: Generable {
        let s = Value.generationSchema
        self.init(no: aplicarRegras(guides.flatMap { $0.regras }, a: s.raiz), definicoes: s.definicoes)
    }

    public init(referenceTo name: String) {
        self.init(no: .referencia(name))
    }
}

extension DynamicGenerationSchema {
    public struct Property: Sendable {
        var dado: PropriedadeEsquema
        var definicoes: Definicoes
    }
}

extension DynamicGenerationSchema.Property {
    public init(name: String, description: String? = nil, schema: DynamicGenerationSchema, isOptional: Bool = false) {
        self.init(dado: PropriedadeEsquema(nome: name, descricao: description, no: schema.no, opcional: isOptional),
                  definicoes: schema.definicoes)
    }
}

// MARK: - JSON Schema

extension NoEsquema {
    var json: ValorJSON {
        var o = ObjetoJSON()
        switch self {
        case .qualquer:
            break
        case .nulo:
            o.por("type", .texto("null"))
        case .booleano:
            o.por("type", .texto("boolean"))
        case .inteiro(let mn, let mx):
            o.por("type", .texto("integer"))
            o.por("minimum", mn.map { ValorJSON.numero($0) })
            o.por("maximum", mx.map { ValorJSON.numero($0) })
        case .numero(let mn, let mx):
            o.por("type", .texto("number"))
            o.por("minimum", mn.map { ValorJSON.numero($0) })
            o.por("maximum", mx.map { ValorJSON.numero($0) })
        case .texto(let c, let ops, let p):
            o.por("type", .texto("string"))
            o.por("const", c.map { ValorJSON.texto($0) })
            o.por("enum", ops.map { l in ValorJSON.lista(l.map { ValorJSON.texto($0) }) })
            if p { o.por("x-pattern", .booleano(true)) }
        case .lista(let item, let mn, let mx):
            o.por("type", .texto("array"))
            o.por("items", item.json)
            o.por("minItems", mn.map { ValorJSON.numero(Double($0)) })
            o.por("maxItems", mx.map { ValorJSON.numero(Double($0)) })
        case .objeto(let n, let d, let props, let explicito):
            o.por("type", .texto("object"))
            o.por("title", .texto(n))
            o.por("description", d.map { ValorJSON.texto($0) })
            var p = ObjetoJSON()
            for prop in props {
                var pj = prop.no.json
                if let pd = prop.descricao, case .objeto(var ch, var va) = pj {
                    if va["description"] == nil { ch.append("description") }
                    va["description"] = .texto(pd)
                    pj = .objeto(chaves: ch, valores: va)
                }
                p.por(prop.nome, pj)
            }
            o.por("properties", p.valor)
            o.por("required", .lista(props.filter { !$0.opcional }.map { ValorJSON.texto($0.nome) }))
            o.por("x-order", .lista(props.map { ValorJSON.texto($0.nome) }))
            o.por("additionalProperties", .booleano(false))
            if explicito { o.por("x-explicit-nil", .booleano(true)) }
        case .enumeracao(let n, let d, let ops):
            o.por("type", .texto("string"))
            o.por("title", .texto(n))
            o.por("description", d.map { ValorJSON.texto($0) })
            o.por("enum", .lista(ops.map { ValorJSON.texto($0) }))
        case .alternativas(let n, let d, let tipos):
            o.por("title", .texto(n))
            o.por("description", d.map { ValorJSON.texto($0) })
            o.por("anyOf", .lista(tipos.map { $0.json }))
        case .referencia(let n):
            o.por("$ref", .texto("#/$defs/" + n))
        }
        return o.valor
    }

    static func de(_ v: ValorJSON) -> NoEsquema {
        if case .texto(let r)? = v["$ref"] {
            return .referencia(r.hasPrefix("#/$defs/") ? String(r.dropFirst(8)) : r)
        }
        let titulo = v["title"]?.comoTexto
        let descricao = v["description"]?.comoTexto
        if let alts = v["anyOf"]?.comoLista {
            return .alternativas(nome: titulo ?? "", descricao: descricao, tipos: alts.map { NoEsquema.de($0) })
        }
        switch v["type"]?.comoTexto {
        case "null"?:
            return .nulo
        case "boolean"?:
            return .booleano
        case "integer"?:
            return .inteiro(minimo: v["minimum"]?.comoNumero, maximo: v["maximum"]?.comoNumero)
        case "number"?:
            return .numero(minimo: v["minimum"]?.comoNumero, maximo: v["maximum"]?.comoNumero)
        case "string"?:
            let ops = v["enum"]?.comoListaDeTextos
            if let t = titulo, let o = ops { return .enumeracao(nome: t, descricao: descricao, opcoes: o) }
            return .texto(constante: v["const"]?.comoTexto, opcoes: ops,
                          padrao: v["pattern"] != nil || v["x-pattern"] != nil)
        case "array"?:
            let item = v["items"].map { NoEsquema.de($0) } ?? NoEsquema.qualquer
            let mn = v["minItems"]?.comoNumero.map { Int($0) }
            let mx = v["maxItems"]?.comoNumero.map { Int($0) }
            return .lista(item: item, minimo: mn, maximo: mx)
        case "object"?:
            var props: [PropriedadeEsquema] = []
            if case .objeto(let chaves, let valores)? = v["properties"] {
                let ordem = v["x-order"]?.comoListaDeTextos ?? chaves
                let obrigatorias = Set(v["required"]?.comoListaDeTextos ?? chaves)
                for k in ordem {
                    guard let pj = valores[k] else { continue }
                    props.append(PropriedadeEsquema(nome: k, descricao: pj["description"]?.comoTexto, no: NoEsquema.de(pj),
                                                    opcional: !obrigatorias.contains(k)))
                }
            }
            return .objeto(nome: titulo ?? "", descricao: descricao, propriedades: props,
                           nuloExplicito: v["x-explicit-nil"]?.comoBool ?? false)
        default:
            return .qualquer
        }
    }
}

extension GenerationSchema {
    var json: ValorJSON {
        guard !definicoes.ordem.isEmpty, case .objeto(var ch, var va) = raiz.json else { return raiz.json }
        var defs = ObjetoJSON()
        for n in definicoes.ordem {
            if let no = definicoes.nos[n] { defs.por(n, no.json) }
        }
        ch.append("$defs")
        va["$defs"] = defs.valor
        return .objeto(chaves: ch, valores: va)
    }

    init(json v: ValorJSON) {
        var defs = Definicoes()
        if case .objeto(let chaves, let valores)? = v["$defs"] {
            for k in chaves {
                if let dv = valores[k] { defs.inserir(k, NoEsquema.de(dv)) }
            }
        }
        self.init(raiz: NoEsquema.de(v), definicoes: defs)
    }
}
