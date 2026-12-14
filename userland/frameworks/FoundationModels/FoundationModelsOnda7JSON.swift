// mOS — FoundationModels: o valor JSON interno do framework. GeneratedContent, GenerationSchema e o Codable do
// Transcript passam por ele: a ordem das chaves de um objeto fica guardada (o modelo gera as propriedades na ordem do
// esquema) e o leitor aceita um texto JSON truncado, como o que chega durante o streaming (o conteúdo sai incompleto,
// GeneratedContent.isComplete == false).

import Foundation

enum ValorJSON: Sendable, Equatable {
    case nulo
    case booleano(Bool)
    case numero(Double)
    case texto(String)
    case lista([ValorJSON])
    case objeto(chaves: [String], valores: [String: ValorJSON])

    static var objetoVazio: ValorJSON { .objeto(chaves: [], valores: [:]) }

    subscript(chave: String) -> ValorJSON? {
        if case .objeto(_, let valores) = self { return valores[chave] }
        return nil
    }

    var comoTexto: String? {
        if case .texto(let t) = self { return t }
        return nil
    }

    var comoNumero: Double? {
        if case .numero(let d) = self { return d }
        return nil
    }

    var comoBool: Bool? {
        if case .booleano(let b) = self { return b }
        return nil
    }

    var comoLista: [ValorJSON]? {
        if case .lista(let l) = self { return l }
        return nil
    }

    var comoListaDeTextos: [String]? {
        guard case .lista(let l) = self else { return nil }
        var out: [String] = []
        for v in l {
            guard case .texto(let t) = v else { return nil }
            out.append(t)
        }
        return out
    }

    // MARK: escrita

    func serializado(identado: Bool = false) -> String {
        var s = ""
        escrever(em: &s, nivel: 0, identado: identado)
        return s
    }

    func escrever(em s: inout String, nivel: Int, identado: Bool) {
        switch self {
        case .nulo:
            s += "null"
        case .booleano(let b):
            s += b ? "true" : "false"
        case .numero(let d):
            s += ValorJSON.formatar(d)
        case .texto(let t):
            ValorJSON.escapar(t, em: &s)
        case .lista(let itens):
            if itens.isEmpty {
                s += "[]"
                return
            }
            s += "["
            var primeiro = true
            for v in itens {
                if !primeiro { s += "," }
                primeiro = false
                if identado { s += "\n" + String(repeating: "  ", count: nivel + 1) }
                v.escrever(em: &s, nivel: nivel + 1, identado: identado)
            }
            if identado { s += "\n" + String(repeating: "  ", count: nivel) }
            s += "]"
        case .objeto(let chaves, let valores):
            if chaves.isEmpty {
                s += "{}"
                return
            }
            s += "{"
            var primeiro = true
            for k in chaves {
                if !primeiro { s += "," }
                primeiro = false
                if identado { s += "\n" + String(repeating: "  ", count: nivel + 1) }
                ValorJSON.escapar(k, em: &s)
                s += identado ? ": " : ":"
                (valores[k] ?? ValorJSON.nulo).escrever(em: &s, nivel: nivel + 1, identado: identado)
            }
            if identado { s += "\n" + String(repeating: "  ", count: nivel) }
            s += "}"
        }
    }

    static func formatar(_ d: Double) -> String {
        if d.isNaN || d.isInfinite { return "null" }
        if d == d.rounded() && abs(d) < 9.007199254740992e15 { return String(Int64(d)) }
        return "\(d)"
    }

    static func escapar(_ t: String, em s: inout String) {
        s += "\""
        for u in t.unicodeScalars {
            switch u.value {
            case 0x22: s += "\\\""
            case 0x5C: s += "\\\\"
            case 0x0A: s += "\\n"
            case 0x0D: s += "\\r"
            case 0x09: s += "\\t"
            case 0x08: s += "\\b"
            case 0x0C: s += "\\f"
            default:
                if u.value < 0x20 {
                    let h = String(u.value, radix: 16)
                    s += "\\u" + String(repeating: "0", count: 4 - h.count) + h
                } else {
                    s.unicodeScalars.append(u)
                }
            }
        }
        s += "\""
    }
}

/// Monta um objeto JSON guardando a ordem em que as chaves entram.
struct ObjetoJSON {
    var chaves: [String] = []
    var valores: [String: ValorJSON] = [:]

    mutating func por(_ chave: String, _ valor: ValorJSON?) {
        guard let v = valor else { return }
        if valores[chave] == nil { chaves.append(chave) }
        valores[chave] = v
    }

    var valor: ValorJSON { .objeto(chaves: chaves, valores: valores) }
}

// MARK: - leitura

struct FalhaJSON: Error, CustomStringConvertible {
    var description: String
}

/// Leitor de JSON (RFC 8259) que aceita o texto cortado no meio: o que já chegou vira valor e `truncado` fica true.
struct LeitorJSON {
    let u: [UInt8]
    var i = 0
    var truncado = false

    init(_ texto: String) { u = Array(texto.utf8) }

    mutating func lerDocumento() throws -> ValorJSON {
        pularEspaco()
        guard i < u.count else { throw FalhaJSON(description: "texto JSON vazio") }
        let v = try lerValor()
        pularEspaco()
        if i < u.count { throw FalhaJSON(description: "sobra texto depois do valor JSON (posição \(i))") }
        return v
    }

    mutating func pularEspaco() {
        while i < u.count, u[i] == 0x20 || u[i] == 0x0A || u[i] == 0x0D || u[i] == 0x09 { i += 1 }
    }

    mutating func lerValor() throws -> ValorJSON {
        pularEspaco()
        guard i < u.count else {
            truncado = true
            return .nulo
        }
        switch u[i] {
        case 0x7B: return try lerObjeto()                       // {
        case 0x5B: return try lerLista()                        // [
        case 0x22: return .texto(try lerTexto())                // "
        case 0x74: return try lerPalavra("true", .booleano(true))
        case 0x66: return try lerPalavra("false", .booleano(false))
        case 0x6E: return try lerPalavra("null", .nulo)
        default: return try lerNumero()
        }
    }

    mutating func lerPalavra(_ palavra: String, _ valor: ValorJSON) throws -> ValorJSON {
        for b in palavra.utf8 {
            guard i < u.count else {
                truncado = true
                return valor
            }
            guard u[i] == b else { throw FalhaJSON(description: "valor JSON inválido na posição \(i)") }
            i += 1
        }
        return valor
    }

    mutating func lerNumero() throws -> ValorJSON {
        let ini = i
        while i < u.count {
            let c = u[i]
            let ehNumero = (c >= 0x30 && c <= 0x39) || c == 0x2D || c == 0x2B || c == 0x2E || c == 0x65 || c == 0x45
            if !ehNumero { break }
            i += 1
        }
        guard i > ini else { throw FalhaJSON(description: "caractere inesperado na posição \(i)") }
        if i >= u.count { truncado = true }
        let txt = String(decoding: u[ini..<i], as: UTF8.self)
        guard let d = Double(txt) else {
            if truncado { return .nulo }
            throw FalhaJSON(description: "número JSON inválido: \(txt)")
        }
        return .numero(d)
    }

    func hex4(em p: Int) -> UInt32? {
        guard p + 4 <= u.count else { return nil }
        var v: UInt32 = 0
        for k in p..<(p + 4) {
            let c = u[k]
            let d: UInt32
            if c >= 0x30 && c <= 0x39 {
                d = UInt32(c - 0x30)
            } else if c >= 0x41 && c <= 0x46 {
                d = UInt32(c - 0x41) + 10
            } else if c >= 0x61 && c <= 0x66 {
                d = UInt32(c - 0x61) + 10
            } else {
                return nil
            }
            v = v * 16 + d
        }
        return v
    }

    mutating func lerTexto() throws -> String {
        i += 1
        var b: [UInt8] = []
        while i < u.count {
            let c = u[i]
            if c == 0x22 {
                i += 1
                return String(decoding: b, as: UTF8.self)
            }
            if c == 0x5C {
                guard i + 1 < u.count else {
                    i = u.count
                    break
                }
                let e = u[i + 1]
                i += 2
                switch e {
                case 0x6E: b.append(0x0A)
                case 0x74: b.append(0x09)
                case 0x72: b.append(0x0D)
                case 0x62: b.append(0x08)
                case 0x66: b.append(0x0C)
                case 0x75:
                    guard i + 4 <= u.count else {
                        i = u.count
                        truncado = true
                        return String(decoding: b, as: UTF8.self)
                    }
                    guard var cp = hex4(em: i) else { throw FalhaJSON(description: "escape \\u inválido na posição \(i)") }
                    i += 4
                    if cp >= 0xD800 && cp < 0xDC00 && i + 6 <= u.count && u[i] == 0x5C && u[i + 1] == 0x75,
                       let baixo = hex4(em: i + 2), baixo >= 0xDC00 && baixo < 0xE000 {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (baixo - 0xDC00)
                        i += 6
                    }
                    let escalar: Unicode.Scalar = Unicode.Scalar(cp) ?? "\u{FFFD}"
                    b.append(contentsOf: Array(String(Character(escalar)).utf8))
                default:
                    b.append(e)   // \" \\ \/
                }
                continue
            }
            b.append(c)
            i += 1
        }
        truncado = true
        return String(decoding: b, as: UTF8.self)
    }

    mutating func lerLista() throws -> ValorJSON {
        i += 1
        var itens: [ValorJSON] = []
        pularEspaco()
        if i < u.count && u[i] == 0x5D {
            i += 1
            return .lista(itens)
        }
        while true {
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            let v = try lerValor()
            itens.append(v)
            if truncado { break }
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            if u[i] == 0x2C {
                i += 1
                continue
            }
            if u[i] == 0x5D {
                i += 1
                break
            }
            throw FalhaJSON(description: "esperava ',' ou ']' na posição \(i)")
        }
        return .lista(itens)
    }

    mutating func lerObjeto() throws -> ValorJSON {
        i += 1
        var chaves: [String] = []
        var valores: [String: ValorJSON] = [:]
        pularEspaco()
        if i < u.count && u[i] == 0x7D {
            i += 1
            return .objeto(chaves: chaves, valores: valores)
        }
        while true {
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            guard u[i] == 0x22 else { throw FalhaJSON(description: "esperava o nome de uma chave na posição \(i)") }
            let k = try lerTexto()
            if truncado { break }   // chave cortada: fica de fora
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            guard u[i] == 0x3A else { throw FalhaJSON(description: "esperava ':' na posição \(i)") }
            i += 1
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            let v = try lerValor()
            if valores[k] == nil { chaves.append(k) }
            valores[k] = v
            if truncado { break }
            pularEspaco()
            guard i < u.count else {
                truncado = true
                break
            }
            if u[i] == 0x2C {
                i += 1
                continue
            }
            if u[i] == 0x7D {
                i += 1
                break
            }
            throw FalhaJSON(description: "esperava ',' ou '}' na posição \(i)")
        }
        return .objeto(chaves: chaves, valores: valores)
    }
}

// MARK: - Codable (o Transcript e o GenerationSchema gravam por aqui)

struct ChaveJSON: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init(_ s: String) { stringValue = s }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

extension ValorJSON: Codable {
    init(from decoder: any Decoder) throws {
        if let c = try? decoder.container(keyedBy: ChaveJSON.self) {
            var chaves: [String] = []
            var valores: [String: ValorJSON] = [:]
            for k in c.allKeys {
                chaves.append(k.stringValue)
                valores[k.stringValue] = try c.decode(ValorJSON.self, forKey: k)
            }
            self = .objeto(chaves: chaves, valores: valores)
            return
        }
        if var c = try? decoder.unkeyedContainer() {
            var itens: [ValorJSON] = []
            while !c.isAtEnd { itens.append(try c.decode(ValorJSON.self)) }
            self = .lista(itens)
            return
        }
        let c = try decoder.singleValueContainer()
        if c.decodeNil() {
            self = .nulo
        } else if let b = try? c.decode(Bool.self) {
            self = .booleano(b)
        } else if let d = try? c.decode(Double.self) {
            self = .numero(d)
        } else {
            self = .texto(try c.decode(String.self))
        }
    }

    func encode(to encoder: any Encoder) throws {
        switch self {
        case .nulo:
            var c = encoder.singleValueContainer()
            try c.encodeNil()
        case .booleano(let b):
            var c = encoder.singleValueContainer()
            try c.encode(b)
        case .numero(let d):
            var c = encoder.singleValueContainer()
            try c.encode(d)
        case .texto(let t):
            var c = encoder.singleValueContainer()
            try c.encode(t)
        case .lista(let itens):
            var c = encoder.unkeyedContainer()
            for v in itens { try c.encode(v) }
        case .objeto(let chaves, let valores):
            var c = encoder.container(keyedBy: ChaveJSON.self)
            for k in chaves { try c.encode(valores[k] ?? ValorJSON.nulo, forKey: ChaveJSON(k)) }
        }
    }
}
