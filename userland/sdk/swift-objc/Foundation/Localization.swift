// mOS — overlay Foundation: localização com os nomes da Apple. String.LocalizationValue (com a interpolação que monta
// a chave "%lld %@" e guarda os argumentos), String(localized:...), LocalizedStringResource com o BundleDescription,
// CustomLocalizedStringResourceConvertible e _FormatSpecifiable. As assinaturas são as do Foundation do macOS 26
// (entram no nome mangled); o corpo é do mOS.
//
// Como no macOS: a chave sai do literal com cada interpolação trocada pelo especificador do tipo (%lld, %d, %llu, %u,
// %f, %lf, %@) e cada "%" literal escrito como "%%". A tradução vem do -[NSBundle localizedStringForKey:value:table:]
// (tabela Localizable quando nil) e, se houve interpolação, é formatada com os argumentos guardados.

import Darwin
import CoreGraphics

// MARK: - _FormatSpecifiable

public protocol _FormatSpecifiable: Equatable, Sendable {
    associatedtype _Arg: CVarArg, Sendable
    var _arg: _Arg { get }
}

extension Int: _FormatSpecifiable { public var _arg: Int64 { Int64(self) } }
extension Int8: _FormatSpecifiable { public var _arg: Int32 { Int32(self) } }
extension Int16: _FormatSpecifiable { public var _arg: Int32 { Int32(self) } }
extension Int32: _FormatSpecifiable { public var _arg: Int32 { self } }
extension Int64: _FormatSpecifiable { public var _arg: Int64 { self } }
extension UInt: _FormatSpecifiable { public var _arg: UInt64 { UInt64(self) } }
extension UInt8: _FormatSpecifiable { public var _arg: UInt32 { UInt32(self) } }
extension UInt16: _FormatSpecifiable { public var _arg: UInt32 { UInt32(self) } }
extension UInt32: _FormatSpecifiable { public var _arg: UInt32 { self } }
extension UInt64: _FormatSpecifiable { public var _arg: UInt64 { self } }
extension Float: _FormatSpecifiable { public var _arg: Float { self } }
#if arch(x86_64)
extension Float80: _FormatSpecifiable { public var _arg: Float80 { self } }
#endif
extension Double: _FormatSpecifiable { public var _arg: Double { self } }
extension CGFloat: _FormatSpecifiable { public var _arg: CGFloat { self } }

/// o especificador que o macOS escolhe para cada tipo (o formatSpecifier(_:) @_alwaysEmitIntoClient do SDK)
internal func _mosFormatSpecifier<T>(_ type: T.Type) -> String {
    switch type {
    case is Int.Type, is Int64.Type: return "%lld"
    case is Int8.Type, is Int16.Type, is Int32.Type: return "%d"
    case is UInt.Type, is UInt64.Type: return "%llu"
    case is UInt8.Type, is UInt16.Type, is UInt32.Type: return "%u"
    case is Float.Type: return "%f"
    case is CGFloat.Type, is Double.Type: return "%lf"
    default: return "%@"
    }
}

// MARK: - argumento guardado de uma interpolação

/// o valor de uma interpolação, guardado para o String(format:) da hora da tradução e comparável (o == da Apple
/// compara a chave e os argumentos)
internal enum _MOSLocalizationArgument: Equatable, Sendable {
    case int(Int64), uint(UInt64), double(Double), string(String)
    case object(_MOSSendableBox)
    case placeholder(String.LocalizationValue.Placeholder)

    init(_ v: CVarArg) {
        switch v {
        case let x as Int64: self = .int(x)
        case let x as Int32: self = .int(Int64(x))
        case let x as Int: self = .int(Int64(x))
        case let x as UInt64: self = .uint(x)
        case let x as UInt32: self = .uint(UInt64(x))
        case let x as UInt: self = .uint(UInt64(x))
        case let x as Double: self = .double(x)
        case let x as Float: self = .double(Double(x))
        case let x as CGFloat: self = .double(Double(x))
        case let x as String: self = .string(x)
        case let x as NSObject: self = .object(_MOSSendableBox(x))
        default: self = .string(String(describing: v))
        }
    }

    /// o argumento para o String(format:); um placeholder sem valor vira o zero do tipo (o macOS também não tem valor)
    var cVarArg: CVarArg {
        switch self {
        case .int(let x): return x
        case .uint(let x): return x
        case .double(let x): return x
        case .string(let x): return _mosNSString(x)
        case .object(let b): return b.object
        case .placeholder(let p):
            switch p {
            case .int: return Int64(0)
            case .uint: return UInt64(0)
            case .float, .double: return Double(0)
            case .object: return _mosNSString("")
            }
        }
    }
}

/// NSObject guardado num valor Sendable (o objeto não é tocado por mais de uma thread pelo mOS)
internal struct _MOSSendableBox: @unchecked Sendable, Equatable {
    let object: NSObject
    init(_ o: NSObject) { object = o }
    static func == (a: _MOSSendableBox, b: _MOSSendableBox) -> Bool { a.object.isEqual(b.object) }
}

// MARK: - String.LocalizationValue

extension String {
    /// opções de String(localized:options:): os argumentos que trocam os %@ da tradução
    public struct LocalizationOptions {
        public var replacements: [any CVarArg]?
        public init() { replacements = nil }
    }

    /// texto localizável: a chave (com os especificadores das interpolações) e os argumentos
    public struct LocalizationValue: Equatable, ExpressibleByStringInterpolation, Sendable {
        internal var _key: String
        internal var _arguments: [_MOSLocalizationArgument]
        /// veio de uma interpolação: a chave é um formato ("%%" é um "%")
        internal var _isFormat: Bool

        public enum Placeholder: Codable, Hashable, Sendable {
            case int
            case uint
            case float
            case double
            case object
        }

        public init(_ value: String) {
            _key = value; _arguments = []; _isFormat = false
        }

        public init(stringLiteral value: String) {
            _key = value; _arguments = []; _isFormat = false
        }

        public init(stringInterpolation: StringInterpolation) {
            _key = stringInterpolation._key; _arguments = stringInterpolation._arguments; _isFormat = true
        }

        public static func == (a: LocalizationValue, b: LocalizationValue) -> Bool {
            a._key == b._key && a._arguments == b._arguments && a._isFormat == b._isFormat
        }

        public struct StringInterpolation: StringInterpolationProtocol, Sendable {
            public typealias StringLiteralType = String
            internal var _key: String
            internal var _arguments: [_MOSLocalizationArgument]

            public init(literalCapacity: Int, interpolationCount: Int) {
                _key = ""; _key.reserveCapacity(literalCapacity + 4 * interpolationCount)
                _arguments = []; _arguments.reserveCapacity(interpolationCount)
            }

            public mutating func appendLiteral(_ literal: String) {
                for c in literal { if c == "%" { _key += "%%" } else { _key.append(c) } }
            }

            public mutating func appendInterpolation(_ string: String) {
                _key += "%@"; _arguments.append(.string(string))
            }

            public mutating func appendInterpolation<Subject: NSObject>(_ subject: Subject) {
                _key += "%@"; _arguments.append(.object(_MOSSendableBox(subject)))
            }

            public mutating func appendInterpolation<T: _FormatSpecifiable>(_ value: T, specifier: String) {
                _key += specifier; _arguments.append(_MOSLocalizationArgument(value._arg))
            }

            public mutating func appendInterpolation(placeholder: Placeholder, specifier: String) {
                _key += specifier; _arguments.append(.placeholder(placeholder))
            }

            public mutating func appendInterpolation<T, F>(_ value: T, format: F)
                where T: Sendable, T == F.FormatInput, F: FormatStyle, F: Sendable, F.FormatOutput: StringProtocol {
                appendInterpolation(String(format.format(value)))
            }

            /// a assinatura do SDK anterior ao macOS 15 (sem Sendable), que os binários antigos importam
            public mutating func appendInterpolation<T, F>(_ value: T, format: F)
                where T == F.FormatInput, F: FormatStyle, F.FormatOutput: StringProtocol {
                appendInterpolation(String(format.format(value)))
            }

            public mutating func appendInterpolation<T: CustomLocalizedStringResourceConvertible>(_ value: T) {
                appendInterpolation(String(localized: value.localizedStringResource))
            }
        }
    }

    // MARK: String(localized:...)

    public init(localized keyAndValue: LocalizationValue, table: String? = nil, bundle: Bundle? = nil,
                locale: Locale = .current, comment: StaticString? = nil) {
        self = _mosLocalize(key: keyAndValue._key, defaultValue: nil, value: keyAndValue, table: table,
                            bundle: bundle ?? Bundle.main, locale: locale, replacements: nil)
    }

    public init(localized key: StaticString, defaultValue: LocalizationValue, table: String? = nil,
                bundle: Bundle? = nil, locale: Locale = .current, comment: StaticString? = nil) {
        self = _mosLocalize(key: key.description, defaultValue: defaultValue._key, value: defaultValue, table: table,
                            bundle: bundle ?? Bundle.main, locale: locale, replacements: nil)
    }

    public init(localized keyAndValue: LocalizationValue, options: LocalizationOptions, table: String? = nil,
                bundle: Bundle? = nil, locale: Locale = .current, comment: StaticString? = nil) {
        self = _mosLocalize(key: keyAndValue._key, defaultValue: nil, value: keyAndValue, table: table,
                            bundle: bundle ?? Bundle.main, locale: locale, replacements: options.replacements)
    }

    public init(localized key: StaticString, defaultValue: LocalizationValue, options: LocalizationOptions,
                table: String? = nil, bundle: Bundle? = nil, locale: Locale = .current, comment: StaticString? = nil) {
        self = _mosLocalize(key: key.description, defaultValue: defaultValue._key, value: defaultValue, table: table,
                            bundle: bundle ?? Bundle.main, locale: locale, replacements: options.replacements)
    }

    @_disfavoredOverload
    public init(localized resource: LocalizedStringResource) {
        self = resource._resolved(replacements: nil)
    }

    @_disfavoredOverload
    public init(localized resource: LocalizedStringResource, options: LocalizationOptions) {
        self = resource._resolved(replacements: options.replacements)
    }
}

/// a tradução de `key` no bundle (sem tradução, o valor padrão ou a própria chave) formatada com os argumentos
internal func _mosLocalize(key: String, defaultValue: String?, value: String.LocalizationValue, table: String?,
                           bundle: Bundle, locale: Locale, replacements: [any CVarArg]?) -> String {
    let fallback = defaultValue ?? key
    let found = _mosString(bundle.localizedString(forKey: _mosNSString(key), value: _mosNSString(fallback),
                                                  table: table.map(_mosNSString)))
    if let r = replacements, !r.isEmpty {
        return String(format: found, locale: locale, arguments: r)
    }
    guard value._isFormat else { return found }
    return String(format: found, locale: locale, arguments: value._arguments.map { $0.cVarArg })
}

// MARK: - LocalizedStringResource

public protocol CustomLocalizedStringResourceConvertible {
    var localizedStringResource: LocalizedStringResource { get }
}

public struct LocalizedStringResource: Equatable, Codable, CustomLocalizedStringResourceConvertible,
                                       ExpressibleByStringInterpolation {
    public typealias StringInterpolation = String.LocalizationValue.StringInterpolation
    public typealias StringLiteralType = String
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias UnicodeScalarLiteralType = String

    public let key: String
    public let defaultValue: String.LocalizationValue
    public let table: String?
    public var locale: Locale
    internal var _bundle: BundleDescription

    public var bundle: BundleDescription { _bundle }

    public enum BundleDescription: Sendable {
        case main
        case forClass(AnyClass)
        case atURL(URL)
    }

    public init(_ keyAndValue: String.LocalizationValue, table: String? = nil, locale: Locale = .current,
                bundle: BundleDescription = .main, comment: StaticString? = nil) {
        key = keyAndValue._key; defaultValue = keyAndValue; self.table = table; self.locale = locale; _bundle = bundle
    }

    public init(_ key: StaticString, defaultValue: String.LocalizationValue, table: String? = nil,
                locale: Locale = .current, bundle: BundleDescription = .main, comment: StaticString? = nil) {
        self.key = key.description; self.defaultValue = defaultValue; self.table = table; self.locale = locale
        _bundle = bundle
    }

    public init(stringLiteral value: String) {
        self.init(String.LocalizationValue(stringLiteral: value))
    }

    public init(stringInterpolation: String.LocalizationValue.StringInterpolation) {
        self.init(String.LocalizationValue(stringInterpolation: stringInterpolation))
    }

    public var localizedStringResource: LocalizedStringResource { self }

    /// o NSBundle descrito
    internal var _nsBundle: Bundle {
        switch _bundle {
        case .main: return Bundle.main
        case .forClass(let c): return Bundle(for: c)
        case .atURL(let u): return Bundle(path: _mosNSString(u.path)) ?? Bundle.main
        }
    }

    internal func _resolved(replacements: [any CVarArg]?) -> String {
        _mosLocalize(key: key, defaultValue: defaultValue._key == key ? nil : defaultValue._key, value: defaultValue,
                     table: table, bundle: _nsBundle, locale: locale, replacements: replacements)
    }

    private enum CodingKeys: String, CodingKey { case key, defaultValue, table, locale, bundleURL }

    /// o valor padrão vai já resolvido (texto); o bundle vai como URL, como o macOS faz com .forClass
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(key, forKey: .key)
        try c.encode(_resolvedDefault, forKey: .defaultValue)
        try c.encodeIfPresent(table, forKey: .table)
        try c.encode(locale, forKey: .locale)
        switch _bundle {
        case .main: break
        case .forClass, .atURL:
            try c.encode(URL(fileURLWithPath: _mosString(_nsBundle.bundlePath)), forKey: .bundleURL)
        }
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        key = try c.decode(String.self, forKey: .key)
        let dv = try c.decodeIfPresent(String.self, forKey: .defaultValue) ?? key
        defaultValue = String.LocalizationValue(dv)
        table = try c.decodeIfPresent(String.self, forKey: .table)
        locale = try c.decodeIfPresent(Locale.self, forKey: .locale) ?? .current
        if let u = try c.decodeIfPresent(URL.self, forKey: .bundleURL) { _bundle = .atURL(u) } else { _bundle = .main }
    }

    private var _resolvedDefault: String {
        guard defaultValue._isFormat else { return defaultValue._key }
        return String(format: defaultValue._key, locale: locale, arguments: defaultValue._arguments.map { $0.cVarArg })
    }

    public static func == (lhs: LocalizedStringResource, rhs: LocalizedStringResource) -> Bool {
        guard lhs.key == rhs.key, lhs.defaultValue == rhs.defaultValue, lhs.table == rhs.table,
              lhs.locale == rhs.locale else { return false }
        switch (lhs._bundle, rhs._bundle) {
        case (.main, .main): return true
        case (.forClass(let a), .forClass(let b)): return a == b
        case (.atURL(let a), .atURL(let b)): return a == b
        default: return false
        }
    }
}

extension LocalizedStringResource: @unchecked Sendable {}

// MARK: - AttributedString(localized:)

extension AttributedString {
    @_disfavoredOverload
    public init(localized resource: LocalizedStringResource) {
        self.init(String(localized: resource))
    }

    public struct FormattingOptions: OptionSet, Sendable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let applyReplacementIndexAttribute = FormattingOptions(rawValue: 1 << 0)
    }

    public init(localized keyAndValue: String.LocalizationValue, options: FormattingOptions = [], table: String? = nil,
                bundle: Bundle? = nil, locale: Locale? = nil, comment: StaticString? = nil) {
        self.init(String(localized: keyAndValue, table: table, bundle: bundle, locale: locale ?? .current))
    }

    public init(localized key: StaticString, defaultValue: String.LocalizationValue, options: FormattingOptions = [],
                table: String? = nil, bundle: Bundle? = nil, locale: Locale? = nil, comment: StaticString? = nil) {
        self.init(String(localized: key, defaultValue: defaultValue, table: table, bundle: bundle,
                         locale: locale ?? .current))
    }
}
