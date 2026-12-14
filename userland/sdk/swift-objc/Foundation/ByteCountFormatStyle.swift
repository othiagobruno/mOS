// mOS — overlay Foundation: ByteCountFormatStyle (o estilo de formatação de tamanhos do Foundation da Apple) sobre o
// NSByteCountFormatter do libSystem (fdn_formatters.c, com ICU). As opções têm os mesmos valores das do
// NSByteCountFormatter (countStyle e allowedUnits), então passam direto.
// Diferença: o NSByteCountFormatter do mOS formata na língua do sistema; o `locale` do estilo fica guardado (Codable,
// ==) mas não troca a língua. A saída atribuída é o mesmo texto, sem os atributos de componente da Apple.
#if !MOS_FI   // com o FoundationInternationalization (MOS_FI) estes estilos vêm de lá, sobre a ICU

import ObjectiveC

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public struct ByteCountFormatStyle: FormatStyle, Sendable {
    public var style: Style {
        get { attributed.style }
        set { attributed.style = newValue }
    }
    public var allowedUnits: Units {
        get { attributed.allowedUnits }
        set { attributed.allowedUnits = newValue }
    }
    public var spellsOutZero: Bool {
        get { attributed.spellsOutZero }
        set { attributed.spellsOutZero = newValue }
    }
    public var includesActualByteCount: Bool {
        get { attributed.includesActualByteCount }
        set { attributed.includesActualByteCount = newValue }
    }
    public var locale: Locale {
        get { attributed.locale }
        set { attributed.locale = newValue }
    }

    /// o estado do estilo (na Apple também é guardado no Attributed)
    public var attributed: Attributed

    public init(style: Style = .file, allowedUnits: Units = .all, spellsOutZero: Bool = true, includesActualByteCount: Bool = false,
                locale: Locale = .autoupdatingCurrent) {
        attributed = Attributed(style: style, allowedUnits: allowedUnits, spellsOutZero: spellsOutZero,
                                includesActualByteCount: includesActualByteCount, locale: locale)
    }

    public func format(_ value: Int64) -> String { attributed._string(value) }

    public func locale(_ locale: Locale) -> ByteCountFormatStyle {
        var s = self
        s.locale = locale
        return s
    }

    public enum Style: Int, Codable, Hashable, Sendable {
        case file
        case memory
        case decimal
        case binary
    }

    public struct Units: OptionSet, Codable, Hashable, Sendable {
        public var rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }

        public static var bytes: Units { Units(rawValue: 1 << 0) }
        public static var kb: Units { Units(rawValue: 1 << 1) }
        public static var mb: Units { Units(rawValue: 1 << 2) }
        public static var gb: Units { Units(rawValue: 1 << 3) }
        public static var tb: Units { Units(rawValue: 1 << 4) }
        public static var pb: Units { Units(rawValue: 1 << 5) }
        public static var eb: Units { Units(rawValue: 1 << 6) }
        public static var zb: Units { Units(rawValue: 1 << 7) }
        public static var ybOrHigher: Units { Units(rawValue: 0x0FF << 8) }
        public static var all: Units { Units(rawValue: 0x0FFFF) }
        public static var `default`: Units { all }
    }

    public struct Attributed: FormatStyle, Sendable {
        public var style: Style
        public var allowedUnits: Units
        public var spellsOutZero: Bool
        public var includesActualByteCount: Bool
        public var locale: Locale

        internal init(style: Style, allowedUnits: Units, spellsOutZero: Bool, includesActualByteCount: Bool, locale: Locale) {
            self.style = style
            self.allowedUnits = allowedUnits
            self.spellsOutZero = spellsOutZero
            self.includesActualByteCount = includesActualByteCount
            self.locale = locale
        }

        public func locale(_ locale: Locale) -> Attributed {
            var s = self
            s.locale = locale
            return s
        }

        public func format(_ value: Int64) -> AttributedString { AttributedString(_string(value)) }

        internal func _string(_ value: Int64) -> String {
            guard let f = _MOSObjC.new("NSByteCountFormatter") else { return "\(value) bytes" }
            _MOSObjC.void(f, "setCountStyle:", style.rawValue)
            // "all" da Apple é 0xFFFF; o NSByteCountFormatter também usa 0 como "padrão"
            _MOSObjC.void(f, "setAllowedUnits:", Int(allowedUnits.rawValue))
            _MOSObjC.void(f, "setAllowsNonnumericFormatting:", spellsOutZero)
            _MOSObjC.void(f, "setIncludesActualByteCount:", includesActualByteCount)
            typealias F = @convention(c) (AnyObject, Selector, Int64) -> Unmanaged<AnyObject>?
            let r = unsafeBitCast(_MOSObjC.msgSend, to: F.self)(f, _MOSObjC.sel("stringFromByteCount:"), value)?.takeUnretainedValue()
            return _MOSObjC.string(r) ?? "\(value) bytes"
        }

        public static func == (a: Attributed, b: Attributed) -> Bool {
            a.style == b.style && a.allowedUnits == b.allowedUnits && a.spellsOutZero == b.spellsOutZero
                && a.includesActualByteCount == b.includesActualByteCount && a.locale == b.locale
        }

        public typealias FormatInput = Int64
        public typealias FormatOutput = AttributedString
    }

    public static func == (a: ByteCountFormatStyle, b: ByteCountFormatStyle) -> Bool { a.attributed == b.attributed }

    public typealias FormatInput = Int64
    public typealias FormatOutput = String
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension FormatStyle where Self == ByteCountFormatStyle {
    public static func byteCount(style: ByteCountFormatStyle.Style, allowedUnits: ByteCountFormatStyle.Units = .all,
                                 spellsOutZero: Bool = true, includesActualByteCount: Bool = false) -> Self {
        ByteCountFormatStyle(style: style, allowedUnits: allowedUnits, spellsOutZero: spellsOutZero,
                             includesActualByteCount: includesActualByteCount)
    }
}
#endif
