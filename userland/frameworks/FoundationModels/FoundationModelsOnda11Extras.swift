// mOS — FoundationModels (macOS 27): o Decimal do Foundation (NSDecimal do C, como no macOS) como Generable, as guias
// numéricas dele, o esquema das ferramentas cujos argumentos são um tipo simples, o ImageReference (o modelo cita uma
// imagem do transcript pelo rótulo) e o ImageAttachmentContent.
//
// O NSDecimal vem do include/FoundationModels_mos.h. No JSON gerado ele é um número; a conversão de e para texto é
// exata (mantissa de até 64 bits), sem passar por Double quando o modelo manda o número como texto.

import Foundation

// MARK: - NSDecimal

extension NSDecimal {
    static var _fmZero: NSDecimal {
        NSDecimal(_exponent: 0, _length: 0, _isNegative: 0, _isCompact: 1, _reserved: 0, _mantissa: (0, 0, 0, 0, 0, 0, 0, 0))
    }

    /// mantissa inteira, expoente decimal e sinal → NSDecimal compacto (sem zeros à direita)
    static func _fm(mantissa m0: UInt64, expoente e0: Int, negativo: Bool) -> NSDecimal {
        var m = m0
        var e = e0
        if m == 0 { return _fmZero }
        while m % 10 == 0 && e < 127 { m /= 10; e += 1 }
        while e < -128 && m > 0 { m /= 10; e += 1 }
        if m == 0 { return _fmZero }
        let w0 = UInt16(truncatingIfNeeded: m), w1 = UInt16(truncatingIfNeeded: m >> 16)
        let w2 = UInt16(truncatingIfNeeded: m >> 32), w3 = UInt16(truncatingIfNeeded: m >> 48)
        let n: UInt32 = w3 != 0 ? 4 : w2 != 0 ? 3 : w1 != 0 ? 2 : 1
        return NSDecimal(_exponent: Int32(max(-128, min(127, e))), _length: n, _isNegative: negativo ? 1 : 0,
                         _isCompact: 1, _reserved: 0, _mantissa: (w0, w1, w2, w3, 0, 0, 0, 0))
    }

    /// texto decimal: "-12.345", "0.99", "1e3"
    init?(_fmTexto texto: String) {
        var u = Substring(texto.trimmingCharacters(in: .whitespaces))
        var neg = false
        if u.hasPrefix("-") { neg = true; u = u.dropFirst() } else if u.hasPrefix("+") { u = u.dropFirst() }
        var m: UInt64 = 0
        var e = 0
        var digitos = 0
        var ponto = false
        var resto = Substring("")
        for (i, c) in zip(u.indices, u) {
            if c == "." {
                if ponto { return nil }
                ponto = true
                continue
            }
            if c == "e" || c == "E" { resto = u[u.index(after: i)...]; break }
            guard let d = c.wholeNumberValue, c.isASCII else { return nil }
            digitos += 1
            // além de 19 algarismos o UInt64 não cabe: o algarismo cai e o expoente sobe (antes do ponto)
            if m <= (UInt64.max - 9) / 10 {
                m = m * 10 + UInt64(d)
                if ponto { e -= 1 }
            } else if !ponto {
                e += 1
            }
        }
        if digitos == 0 { return nil }
        if !resto.isEmpty {
            guard let x = Int(resto) else { return nil }
            e += x
        }
        self = NSDecimal._fm(mantissa: m, expoente: e, negativo: neg)
    }

    /// o texto decimal do valor
    var _fmTexto: String {
        if _length == 0 { return "0" }
        let m = UInt64(_mantissa.0) | UInt64(_mantissa.1) << 16 | UInt64(_mantissa.2) << 32 | UInt64(_mantissa.3) << 48
        var s = String(m)
        let e = Int(_exponent)
        if e > 0 {
            s += String(repeating: "0", count: e)
        } else if e < 0 {
            let k = -e
            if s.count <= k { s = String(repeating: "0", count: k - s.count + 1) + s }
            s.insert(".", at: s.index(s.endIndex, offsetBy: -k))
        }
        return (_isNegative != 0 ? "-" : "") + s
    }

    var _fmDouble: Double { Double(_fmTexto) ?? 0 }
}

extension NSDecimal: Generable {
    public static var generationSchema: GenerationSchema { GenerationSchema(raiz: .numero(minimo: nil, maximo: nil)) }

    /// Aceita o número do JSON ou o mesmo número escrito como texto.
    public init(_ content: GeneratedContent) throws {
        switch content.kind {
        case .number(let d):
            guard d.isFinite, let v = NSDecimal(_fmTexto: "\(d)") else { throw erroDeConversao(content, "Decimal") }
            self = v
        case .string(let s):
            guard let v = NSDecimal(_fmTexto: s) else { throw erroDeConversao(content, "Decimal") }
            self = v
        default:
            throw erroDeConversao(content, "Decimal")
        }
    }

    public var generatedContent: GeneratedContent { GeneratedContent(kind: .number(_fmDouble)) }

    public var promptRepresentation: Prompt { Prompt(segmentos: [Transcript.Segment.deTexto(_fmTexto)]) }

    public var instructionsRepresentation: Instructions { Instructions(segmentos: [Transcript.Segment.deTexto(_fmTexto)]) }
}

extension GenerationGuide where Value == NSDecimal {
    public static func minimum(_ value: NSDecimal) -> GenerationGuide<NSDecimal> {
        GenerationGuide<NSDecimal>([.minimo(value._fmDouble)])
    }

    public static func maximum(_ value: NSDecimal) -> GenerationGuide<NSDecimal> {
        GenerationGuide<NSDecimal>([.maximo(value._fmDouble)])
    }

    public static func range(_ range: ClosedRange<NSDecimal>) -> GenerationGuide<NSDecimal> {
        GenerationGuide<NSDecimal>([.minimo(range.lowerBound._fmDouble), .maximo(range.upperBound._fmDouble)])
    }
}

extension NSDecimal: @retroactive Comparable {
    public static func < (a: NSDecimal, b: NSDecimal) -> Bool { a._fmDouble < b._fmDouble }

    public static func == (a: NSDecimal, b: NSDecimal) -> Bool { a._fmTexto == b._fmTexto }
}

// MARK: - esquema das ferramentas com argumentos simples

extension Tool where Self.Arguments == String {
    public var parameters: GenerationSchema { String.generationSchema }
}

extension Tool where Self.Arguments == Int {
    public var parameters: GenerationSchema { Int.generationSchema }
}

extension Tool where Self.Arguments == Double {
    public var parameters: GenerationSchema { Double.generationSchema }
}

extension Tool where Self.Arguments == Float {
    public var parameters: GenerationSchema { Float.generationSchema }
}

extension Tool where Self.Arguments == NSDecimal {
    public var parameters: GenerationSchema { NSDecimal.generationSchema }
}

extension Tool where Self.Arguments == Bool {
    public var parameters: GenerationSchema { Bool.generationSchema }
}

// MARK: - ImageReference

/// Uma imagem do transcript citada pelo rótulo do anexo (Attachment.label).
public struct ImageReference: Sendable, Equatable {
    public let attachmentLabel: String

    public static func == (a: ImageReference, b: ImageReference) -> Bool { a.attachmentLabel == b.attachmentLabel }
}

extension ImageReference {
    /// A última imagem anexada com este rótulo nas entradas (prompts, instruções, respostas e saídas de ferramenta).
    public func resolved(in transcript: some Sequence<Transcript.Entry>) -> Transcript.ImageAttachment? {
        var achada: Transcript.ImageAttachment?
        for e in transcript {
            let segmentos: [Transcript.Segment]
            switch e {
            case .instructions(let i): segmentos = i.segments
            case .prompt(let p): segmentos = p.segments
            case .response(let r): segmentos = r.segments
            case .toolOutput(let o): segmentos = o.segments
            case .reasoning(let r): segmentos = r.segments
            default: segmentos = []
            }
            for s in segmentos {
                if case .attachment(let a) = s, a.label == attachmentLabel, case .image(let img) = a.content {
                    achada = img
                }
            }
        }
        return achada
    }
}

extension ImageReference {
    public struct PartiallyGenerated: Identifiable, ConvertibleFromGeneratedContent, Equatable {
        public var id: GenerationID
        public var attachmentLabel: String.PartiallyGenerated?

        public init(_ content: GeneratedContent) throws {
            id = content.id ?? GenerationID()
            attachmentLabel = try content.value(String.PartiallyGenerated?.self, forProperty: "attachmentLabel")
        }

        public static func == (a: ImageReference.PartiallyGenerated, b: ImageReference.PartiallyGenerated) -> Bool {
            a.id == b.id && a.attachmentLabel == b.attachmentLabel
        }

        public typealias ID = GenerationID
    }
}

extension ImageReference: Generable {
    public static var generationSchema: GenerationSchema {
        GenerationSchema(type: ImageReference.self, description: "Uma imagem anexada, citada pelo rótulo do anexo",
                         properties: [GenerationSchema.Property(name: "attachmentLabel", type: String.self)])
    }

    public var generatedContent: GeneratedContent {
        GeneratedContent(properties: ["attachmentLabel": attachmentLabel])
    }

    public init(_ content: GeneratedContent) throws {
        attachmentLabel = try content.value(String.self, forProperty: "attachmentLabel")
    }
}

// MARK: - ImageAttachmentContent

/// O conteúdo de um Attachment de imagem.
public struct ImageAttachmentContent: Sendable, Equatable {
    let imagem: Transcript.ImageAttachment

    public static func == (a: ImageAttachmentContent, b: ImageAttachmentContent) -> Bool { a.imagem == b.imagem }
}
