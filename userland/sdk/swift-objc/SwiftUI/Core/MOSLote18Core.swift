// mOS: lote 18 do SwiftUICore. Font.Resolved (macOS 26), as variantes Bool dos modificadores de Font, pointSize(_:),
// scaled(by:), Font.default e Font.TextStyle Codable, com os nomes do SDK. A fonte resolvida vem do mesmo cache de
// CTFont que o texto usa (platformFont(in:)); os traços saem do CTFont.

public import Foundation
public import CoreFoundation
public import CoreText

@available(OpenSwiftUI_v1_0, *)
extension Font {
    public struct Resolved: Hashable, Sendable {
        nonisolated(unsafe) private let _fonte: CTFont
        private let _tamanho: CGFloat
        private let _tracos: UInt32
        private let _peso: CGFloat
        private let _largura: CGFloat
        private let _entrelinha: Int
        private let _versaletesMin: Bool
        private let _versaletesMai: Bool

        init(fonte: CTFont, peso: CGFloat, largura: CGFloat, entrelinha: Int, versaletesMin: Bool, versaletesMai: Bool) {
            _fonte = fonte
            _tamanho = CTFontGetSize(fonte)
            _tracos = CTFontGetSymbolicTraits(fonte).rawValue
            _peso = peso
            _largura = largura
            _entrelinha = entrelinha
            _versaletesMin = versaletesMin
            _versaletesMai = versaletesMai
        }

        public var ctFont: CTFont { _fonte }
        public var isBold: Bool { _tracos & CTFontSymbolicTraits.traitBold.rawValue != 0 || _peso >= Font.Weight.semibold.value }
        public var isItalic: Bool { _tracos & CTFontSymbolicTraits.traitItalic.rawValue != 0 }
        public var pointSize: CGFloat { _tamanho }
        public var weight: Font.Weight { Font.Weight(value: _peso) }
        public var width: Font.Width { Font.Width(_largura) }
        public var leading: Font.Leading { _entrelinha < 0 ? .tight : (_entrelinha > 0 ? .loose : .standard) }
        public var isMonospaced: Bool { _tracos & CTFontSymbolicTraits.traitMonoSpace.rawValue != 0 }
        public var isLowercaseSmallCaps: Bool { _versaletesMin }
        public var isUppercaseSmallCaps: Bool { _versaletesMai }
        public var isSmallCaps: Bool { _versaletesMin && _versaletesMai }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(_tamanho)
            hasher.combine(_tracos)
            hasher.combine(_peso)
            hasher.combine(_largura)
            hasher.combine(_entrelinha)
            hasher.combine(_versaletesMin)
            hasher.combine(_versaletesMai)
        }

        public static func == (lhs: Font.Resolved, rhs: Font.Resolved) -> Bool {
            lhs._tamanho == rhs._tamanho && lhs._tracos == rhs._tracos && lhs._peso == rhs._peso
                && lhs._largura == rhs._largura && lhs._entrelinha == rhs._entrelinha
                && lhs._versaletesMin == rhs._versaletesMin && lhs._versaletesMai == rhs._versaletesMai
        }
    }

    // o resolve(in:) interno do upstream devolve o CTFontDescriptor; este perde na escolha (o nome não muda)
    @_spi(Private) @_disfavoredOverload
    public func resolve(in context: Font.Context) -> Font.Resolved {
        let fonte = platformFont(in: context)
        let tracos = Font.ResolvedTraits(fonte.descritorMOS)
        return Font.Resolved(fonte: fonte, peso: tracos.weight, largura: tracos.width ?? 0,
                             entrelinha: 0, versaletesMin: false, versaletesMai: false)
    }

    // As variantes Bool (macOS 26): com isActive falso a fonte fica como está (o mOS não guarda a remoção de um
    // traço já aplicado acima).
    public func italic(_ isActive: Bool) -> Font { isActive ? italic() : self }
    public func smallCaps(_ isActive: Bool) -> Font { isActive ? smallCaps() : self }
    public func lowercaseSmallCaps(_ isActive: Bool) -> Font { isActive ? lowercaseSmallCaps() : self }
    public func uppercaseSmallCaps(_ isActive: Bool) -> Font { isActive ? uppercaseSmallCaps() : self }
    public func bold(_ isActive: Bool) -> Font { isActive ? bold() : self }
    public func monospaced(_ isActive: Bool) -> Font { isActive ? monospaced() : self }

    public func pointSize(_ size: CGFloat) -> Font { modifier(_MOSTamanhoFonte(fixo: size, fator: 1)) }
    public func scaled(by factor: CGFloat) -> Font { modifier(_MOSTamanhoFonte(fixo: nil, fator: factor)) }

    public static var `default`: Font { .body }
}

private struct _MOSTamanhoFonte: FontModifier {
    var fixo: CGFloat?
    var fator: CGFloat

    func modify(descriptor: inout CTFontDescriptor, in context: Font.Context) {
        let atual = Font.ResolvedTraits(descriptor).pointSize
        let novo = (fixo ?? atual) * fator
        descriptor = CTFontDescriptorCreateCopyWithAttributes(descriptor, [kCTFontSizeAttribute: novo]._mosCF)
    }

    func modify(traits: inout Font.ResolvedTraits) {
        traits.pointSize = (fixo ?? traits.pointSize) * fator
    }
}

extension CTFont {
    fileprivate var descritorMOS: CTFontDescriptor { CTFontCopyFontDescriptor(self) }
}

@available(OpenSwiftUI_v1_0, *)
extension Font.TextStyle: Codable {
    private static let _nomes: [(Font.TextStyle, String)] = [
        (.largeTitle, "largeTitle"), (.title, "title"), (.title2, "title2"), (.title3, "title3"),
        (.headline, "headline"), (.subheadline, "subheadline"), (.body, "body"), (.callout, "callout"),
        (.footnote, "footnote"), (.caption, "caption"), (.caption2, "caption2"),
    ]

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(Self._nomes.first { $0.0 == self }?.1 ?? "body")
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let nome = try c.decode(String.self)
        guard let estilo = Self._nomes.first(where: { $0.1 == nome })?.0 else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "Font.TextStyle desconhecido: \(nome)")
        }
        self = estilo
    }
}
