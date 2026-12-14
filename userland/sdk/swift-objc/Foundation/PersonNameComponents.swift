// mOS — overlay Foundation: PersonNameComponents (o struct da Apple sobre o NSPersonNameComponents do libSystem,
// fdn_formatters.c) e os estilos de formatação dele, que usam o NSPersonNameComponentsFormatter de lá (ICU).

import ObjectiveC

@available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
public struct PersonNameComponents: ReferenceConvertible, Hashable, Equatable, Sendable {
    public typealias ReferenceType = NSPersonNameComponents

    public init() {}

    @available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
    public init(namePrefix: String? = nil, givenName: String? = nil, middleName: String? = nil, familyName: String? = nil,
                nameSuffix: String? = nil, nickname: String? = nil, phoneticRepresentation: PersonNameComponents? = nil) {
        self.namePrefix = namePrefix
        self.givenName = givenName
        self.middleName = middleName
        self.familyName = familyName
        self.nameSuffix = nameSuffix
        self.nickname = nickname
        self.phoneticRepresentation = phoneticRepresentation
    }

    public var namePrefix: String?
    public var givenName: String?
    public var middleName: String?
    public var familyName: String?
    public var nameSuffix: String?
    public var nickname: String?

    // a representação fonética é outro PersonNameComponents: guardada numa caixa (struct recursivo)
    internal final class _Box: @unchecked Sendable {
        let value: PersonNameComponents
        init(_ v: PersonNameComponents) { value = v }
    }
    internal var _phonetic: _Box?

    public var phoneticRepresentation: PersonNameComponents? {
        get { _phonetic?.value }
        set { _phonetic = newValue.map(_Box.init) }
    }

    internal var _parts: [String?] { [namePrefix, givenName, middleName, familyName, nameSuffix, nickname] }

    public func hash(into hasher: inout Hasher) {
        for p in _parts { hasher.combine(p) }
        hasher.combine(phoneticRepresentation)
    }

    @available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
    public static func == (lhs: PersonNameComponents, rhs: PersonNameComponents) -> Bool {
        lhs._parts == rhs._parts && lhs.phoneticRepresentation == rhs.phoneticRepresentation
    }
}

@available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
extension PersonNameComponents: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    /// como na Apple: o nome no estilo médio do formatter
    public var description: String { _MOSPersonNameFormat.string(self, style: 2, locale: nil) }

    public var debugDescription: String { description }

    public var customMirror: Mirror {
        var c: [(label: String?, value: Any)] = []
        if let namePrefix { c.append(("namePrefix", namePrefix)) }
        if let givenName { c.append(("givenName", givenName)) }
        if let middleName { c.append(("middleName", middleName)) }
        if let familyName { c.append(("familyName", familyName)) }
        if let nameSuffix { c.append(("nameSuffix", nameSuffix)) }
        if let nickname { c.append(("nickname", nickname)) }
        if let phoneticRepresentation { c.append(("phoneticRepresentation", phoneticRepresentation)) }
        return Mirror(self, children: c, displayStyle: .struct)
    }
}

@available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
extension PersonNameComponents: _ObjectiveCBridgeable {
    public static func _getObjectiveCType() -> Any.Type { NSPersonNameComponents.self }

    @_semantics("convertToObjectiveC")
    public func _bridgeToObjectiveC() -> NSPersonNameComponents {
        let o = NSPersonNameComponents()!
        o.namePrefix = namePrefix.map(_mosNSString)
        o.givenName = givenName.map(_mosNSString)
        o.middleName = middleName.map(_mosNSString)
        o.familyName = familyName.map(_mosNSString)
        o.nameSuffix = nameSuffix.map(_mosNSString)
        o.nickname = nickname.map(_mosNSString)
        o.phoneticRepresentation = phoneticRepresentation?._bridgeToObjectiveC()
        return o
    }

    internal init(_mos o: NSPersonNameComponents) {
        namePrefix = o.namePrefix.map { _mosString($0) }
        givenName = o.givenName.map { _mosString($0) }
        middleName = o.middleName.map { _mosString($0) }
        familyName = o.familyName.map { _mosString($0) }
        nameSuffix = o.nameSuffix.map { _mosString($0) }
        nickname = o.nickname.map { _mosString($0) }
        phoneticRepresentation = o.phoneticRepresentation.map { PersonNameComponents(_mos: $0) }
    }

    public static func _forceBridgeFromObjectiveC(_ personNameComponents: NSPersonNameComponents, result: inout PersonNameComponents?) {
        result = PersonNameComponents(_mos: personNameComponents)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ personNameComponents: NSPersonNameComponents,
                                                          result: inout PersonNameComponents?) -> Bool {
        result = PersonNameComponents(_mos: personNameComponents)
        return true
    }

    @_effects(readonly)
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSPersonNameComponents?) -> PersonNameComponents {
        source.map { PersonNameComponents(_mos: $0) } ?? PersonNameComponents()
    }
}

@available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
extension NSPersonNameComponents: _HasCustomAnyHashableRepresentation {
    @nonobjc public func _toCustomAnyHashable() -> AnyHashable? { AnyHashable(PersonNameComponents(_mos: self)) }
}

@available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
extension PersonNameComponents: Codable {
    private enum CodingKeys: Int, CodingKey {
        case namePrefix, givenName, middleName, familyName, nameSuffix, nickname
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        namePrefix = try c.decodeIfPresent(String.self, forKey: .namePrefix)
        givenName = try c.decodeIfPresent(String.self, forKey: .givenName)
        middleName = try c.decodeIfPresent(String.self, forKey: .middleName)
        familyName = try c.decodeIfPresent(String.self, forKey: .familyName)
        nameSuffix = try c.decodeIfPresent(String.self, forKey: .nameSuffix)
        nickname = try c.decodeIfPresent(String.self, forKey: .nickname)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encodeIfPresent(namePrefix, forKey: .namePrefix)
        try c.encodeIfPresent(givenName, forKey: .givenName)
        try c.encodeIfPresent(middleName, forKey: .middleName)
        try c.encodeIfPresent(familyName, forKey: .familyName)
        try c.encodeIfPresent(nameSuffix, forKey: .nameSuffix)
        try c.encodeIfPresent(nickname, forKey: .nickname)
    }
}

// MARK: - formatação (NSPersonNameComponentsFormatter do libSystem)

internal enum _MOSPersonNameFormat {
    /// style: o NSPersonNameComponentsFormatterStyle (0 padrão, 1 curto, 2 médio, 3 longo, 4 abreviado)
    static func string(_ v: PersonNameComponents, style: Int, locale: Locale?) -> String {
        guard let f = _MOSObjC.new("NSPersonNameComponentsFormatter") else {
            // sem o formatter: a ordem ocidental, com as partes que existirem
            return [v.givenName, v.familyName].compactMap { $0 }.joined(separator: " ")
        }
        _MOSObjC.void(f, "setStyle:", style)
        if let locale { _MOSObjC.void(f, "setLocale:", locale._bridgeToObjectiveC()) }
        return _MOSObjC.string(_MOSObjC.obj(f, "stringFromPersonNameComponents:", v._bridgeToObjectiveC())) ?? ""
    }

    static func parse(_ s: String) -> PersonNameComponents? {
        guard let f = _MOSObjC.new("NSPersonNameComponentsFormatter"),
              let o = _MOSObjC.obj(f, "personNameComponentsFromString:", _mosNSString(s)) as? NSPersonNameComponents
        else { return nil }
        return PersonNameComponents(_mos: o)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension PersonNameComponents {
    public struct FormatStyle: Foundation.FormatStyle, Sendable {
        public var style: Style
        public var locale: Locale

        public var attributed: AttributedStyle { AttributedStyle(style: style, locale: locale) }

        public init(style: Style = .medium, locale: Locale = .autoupdatingCurrent) {
            self.style = style
            self.locale = locale
        }

        public func locale(_ locale: Locale) -> FormatStyle {
            var s = self
            s.locale = locale
            return s
        }

        public func format(_ value: PersonNameComponents) -> String {
            _MOSPersonNameFormat.string(value, style: style.rawValue + 1, locale: locale)
        }

        public enum Style: Int, Codable, Hashable, Sendable {
            case short
            case medium
            case long
            case abbreviated
        }

        public static func == (a: FormatStyle, b: FormatStyle) -> Bool { a.style == b.style && a.locale == b.locale }

        public typealias FormatInput = PersonNameComponents
        public typealias FormatOutput = String
    }

    public struct AttributedStyle: Foundation.FormatStyle, Sendable {
        public var style: FormatStyle.Style
        public var locale: Locale

        public init(style: FormatStyle.Style = .medium, locale: Locale = .autoupdatingCurrent) {
            self.style = style
            self.locale = locale
        }

        public func format(_ value: PersonNameComponents) -> AttributedString {
            AttributedString(FormatStyle(style: style, locale: locale).format(value))
        }

        public func locale(_ locale: Locale) -> AttributedStyle {
            var s = self
            s.locale = locale
            return s
        }

        public static func == (a: AttributedStyle, b: AttributedStyle) -> Bool { a.style == b.style && a.locale == b.locale }

        public typealias FormatInput = PersonNameComponents
        public typealias FormatOutput = AttributedString
    }

    public struct ParseStrategy: Foundation.ParseStrategy, Sendable {
        public init() {}

        public func parse(_ value: String) throws -> PersonNameComponents {
            guard let r = _MOSPersonNameFormat.parse(value) else {
                throw CocoaError(.formatting, userInfo: ["NSDebugDescription": "Cannot parse \(value)"])
            }
            return r
        }

        public static func == (a: ParseStrategy, b: ParseStrategy) -> Bool { true }

        public typealias ParseInput = String
        public typealias ParseOutput = PersonNameComponents
    }

    public func formatted<S>(_ style: S) -> S.FormatOutput where S: Foundation.FormatStyle, S.FormatInput == PersonNameComponents {
        style.format(self)
    }

    public func formatted() -> String { FormatStyle().format(self) }

    public init<S>(_ value: S.ParseInput, strategy: S) throws where S: Foundation.ParseStrategy, S.ParseOutput == PersonNameComponents {
        self = try strategy.parse(value)
    }

    public init(_ value: String) throws {
        self = try ParseStrategy().parse(value)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension PersonNameComponents.FormatStyle: ParseableFormatStyle {
    public var parseStrategy: PersonNameComponents.ParseStrategy { PersonNameComponents.ParseStrategy() }
    public typealias Strategy = PersonNameComponents.ParseStrategy
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension FormatStyle where Self == PersonNameComponents.FormatStyle {
    public static func name(style: PersonNameComponents.FormatStyle.Style) -> Self { PersonNameComponents.FormatStyle(style: style) }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension ParseableFormatStyle where Self == PersonNameComponents.FormatStyle {
    public static func name(style: PersonNameComponents.FormatStyle.Style) -> Self { PersonNameComponents.FormatStyle(style: style) }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension ParseStrategy where Self == PersonNameComponents.ParseStrategy {
    public static var name: PersonNameComponents.ParseStrategy { PersonNameComponents.ParseStrategy() }
}
