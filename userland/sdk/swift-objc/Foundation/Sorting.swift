// mOS — overlay Foundation: os comparadores de ordenação do Foundation da Apple que o swift-foundation não traz
// (String.StandardComparator, String.Comparator, KeyPathComparator e SortDescriptor), sobre o SortComparator e o
// SortOrder que ele já tem e as comparações de String do StringAPI.swift.

import ObjectiveC

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension SortOrder {
    @inline(__always) internal func _apply(_ r: ComparisonResult) -> ComparisonResult {
        if self == .forward { return r }
        switch r {
        case .orderedAscending: return .orderedDescending
        case .orderedDescending: return .orderedAscending
        case .orderedSame: return .orderedSame
        }
    }
}

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension String {
    public struct StandardComparator: SortComparator, Codable, Sendable {
        public typealias Compared = String

        /// 0 léxico, 1 localizado, 2 localizado padrão (o do Finder)
        internal let _kind: Int

        public static var localizedStandard: StandardComparator { StandardComparator(_kind: 2, order: .forward) }
        public static var localized: StandardComparator { StandardComparator(_kind: 1, order: .forward) }
        public static var lexical: StandardComparator { StandardComparator(_kind: 0, order: .forward) }

        public var order: SortOrder

        internal init(_kind: Int, order: SortOrder) {
            self._kind = _kind
            self.order = order
        }

        public init(_ base: StandardComparator, order: SortOrder = .forward) {
            self.init(_kind: base._kind, order: order)
        }

        private enum CodingKeys: String, CodingKey { case kind, order }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            _kind = try c.decode(Int.self, forKey: .kind)
            order = try c.decode(SortOrder.self, forKey: .order)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(_kind, forKey: .kind)
            try c.encode(order, forKey: .order)
        }

        public func compare(_ lhs: String, _ rhs: String) -> ComparisonResult {
            let r: ComparisonResult
            switch _kind {
            case 2: r = lhs.localizedStandardCompare(rhs)
            case 1: r = lhs.localizedCompare(rhs)
            default: r = lhs.compare(rhs)
            }
            return order._apply(r)
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(_kind)
            hasher.combine(order)
        }

        public static func == (a: StandardComparator, b: StandardComparator) -> Bool { a._kind == b._kind && a.order == b.order }
    }

    public struct Comparator: SortComparator, Codable, Sendable {
        public typealias Compared = String

        public let options: String.CompareOptions
        public let locale: Locale?
        public var order: SortOrder

        public init(options: String.CompareOptions, locale: Locale? = Locale.current, order: SortOrder = .forward) {
            self.options = options
            self.locale = locale
            self.order = order
        }

        public init(_ standardComparison: StandardComparator) {
            switch standardComparison._kind {
            case 2: self.init(options: [.caseInsensitive, .numeric, .widthInsensitive, .forcedOrdering], locale: .current,
                              order: standardComparison.order)
            case 1: self.init(options: [], locale: .current, order: standardComparison.order)
            default: self.init(options: [], locale: nil, order: standardComparison.order)
            }
        }

        private enum CodingKeys: String, CodingKey { case options, locale, order }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            options = String.CompareOptions(rawValue: try c.decode(UInt.self, forKey: .options))
            locale = try c.decodeIfPresent(Locale.self, forKey: .locale)
            order = try c.decode(SortOrder.self, forKey: .order)
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(options.rawValue, forKey: .options)
            try c.encodeIfPresent(locale, forKey: .locale)
            try c.encode(order, forKey: .order)
        }

        public func compare(_ lhs: String, _ rhs: String) -> ComparisonResult {
            order._apply(lhs.compare(rhs, options: options, range: nil, locale: locale))
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(options.rawValue)
            hasher.combine(locale)
            hasher.combine(order)
        }

        public static func == (a: Comparator, b: Comparator) -> Bool {
            a.options == b.options && a.locale == b.locale && a.order == b.order
        }
    }
}

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension SortComparator where Self == String.Comparator {
    public static var localizedStandard: String.Comparator { String.Comparator(.localizedStandard) }
    public static var localized: String.Comparator { String.Comparator(.localized) }
}

// MARK: - comparação por key path

/// compara dois valores opcionais: nil vem antes de qualquer valor, como na Apple
@inline(__always)
internal func _mosCompareOptional<V>(_ a: V?, _ b: V?, _ cmp: (V, V) -> ComparisonResult) -> ComparisonResult {
    switch (a, b) {
    case (nil, nil): return .orderedSame
    case (nil, _): return .orderedAscending
    case (_, nil): return .orderedDescending
    case let (x?, y?): return cmp(x, y)
    }
}

@inline(__always)
internal func _mosCompareComparable<V: Comparable>(_ a: V, _ b: V) -> ComparisonResult {
    a < b ? .orderedAscending : (b < a ? .orderedDescending : .orderedSame)
}

/// a comparação guardada (sem a ordem), mais uma identidade para == e hash
internal struct _MOSKeyPathCompare: @unchecked Sendable {
    let compare: (Any, Any) -> ComparisonResult
    let identity: AnyHashable
}

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
public struct KeyPathComparator<Compared>: SortComparator {
    @preconcurrency public let keyPath: any PartialKeyPath<Compared> & Sendable
    internal let _cmp: _MOSKeyPathCompare
    public var order: SortOrder

    internal init(_keyPath: PartialKeyPath<Compared>, cmp: _MOSKeyPathCompare, order: SortOrder) {
        self.keyPath = unsafeBitCast(_keyPath, to: (any PartialKeyPath<Compared> & Sendable).self)
        self._cmp = cmp
        self.order = order
    }

    @_alwaysEmitIntoClient
    public init<Value: Comparable>(_ keyPath: any KeyPath<Compared, Value> & Sendable, order: SortOrder = .forward) {
        self.init(keyPath as KeyPath<Compared, Value>, order: order)
    }
    @_alwaysEmitIntoClient
    public init<Value: Comparable>(_ keyPath: any KeyPath<Compared, Value?> & Sendable, order: SortOrder = .forward) {
        self.init(keyPath as KeyPath<Compared, Value?>, order: order)
    }
    @_alwaysEmitIntoClient
    public init<Value, Comparator: SortComparator>(_ keyPath: any KeyPath<Compared, Value> & Sendable, comparator: Comparator)
        where Value == Comparator.Compared {
        self.init(keyPath as KeyPath<Compared, Value>, comparator: comparator)
    }
    @_alwaysEmitIntoClient
    public init<Value, Comparator: SortComparator>(_ keyPath: any KeyPath<Compared, Value?> & Sendable, comparator: Comparator)
        where Value == Comparator.Compared {
        self.init(keyPath as KeyPath<Compared, Value?>, comparator: comparator)
    }
    @_alwaysEmitIntoClient
    public init<Value, Comparator: SortComparator>(_ keyPath: any KeyPath<Compared, Value> & Sendable, comparator: Comparator,
                                                   order: SortOrder) where Value == Comparator.Compared {
        self.init(keyPath as KeyPath<Compared, Value>, comparator: comparator, order: order)
    }
    @_alwaysEmitIntoClient
    public init<Value, Comparator: SortComparator>(_ keyPath: any KeyPath<Compared, Value?> & Sendable, comparator: Comparator,
                                                   order: SortOrder) where Value == Comparator.Compared {
        self.init(keyPath as KeyPath<Compared, Value?>, comparator: comparator, order: order)
    }

    @usableFromInline
    internal init<Value: Comparable>(_ keyPath: KeyPath<Compared, Value>, order: SortOrder = .forward) {
        self.init(_keyPath: keyPath, cmp: _MOSKeyPathCompare(compare: { a, b in
            _mosCompareComparable((a as! Compared)[keyPath: keyPath], (b as! Compared)[keyPath: keyPath])
        }, identity: AnyHashable(keyPath)), order: order)
    }
    @usableFromInline
    internal init<Value: Comparable>(_ keyPath: KeyPath<Compared, Value?>, order: SortOrder = .forward) {
        self.init(_keyPath: keyPath, cmp: _MOSKeyPathCompare(compare: { a, b in
            _mosCompareOptional((a as! Compared)[keyPath: keyPath], (b as! Compared)[keyPath: keyPath], _mosCompareComparable)
        }, identity: AnyHashable(keyPath)), order: order)
    }
    @usableFromInline
    internal init<Value, Comparator: SortComparator>(_ keyPath: KeyPath<Compared, Value>, comparator: Comparator)
        where Value == Comparator.Compared {
        self.init(keyPath, comparator: comparator, order: comparator.order)
    }
    @usableFromInline
    internal init<Value, Comparator: SortComparator>(_ keyPath: KeyPath<Compared, Value?>, comparator: Comparator)
        where Value == Comparator.Compared {
        self.init(keyPath, comparator: comparator, order: comparator.order)
    }
    @usableFromInline
    internal init<Value, Comparator: SortComparator>(_ keyPath: KeyPath<Compared, Value>, comparator: Comparator, order: SortOrder)
        where Value == Comparator.Compared {
        var base = comparator
        base.order = .forward
        let b = base
        self.init(_keyPath: keyPath, cmp: _MOSKeyPathCompare(compare: { x, y in
            b.compare((x as! Compared)[keyPath: keyPath], (y as! Compared)[keyPath: keyPath])
        }, identity: AnyHashable([AnyHashable(keyPath), AnyHashable(b)])), order: order)
    }
    @usableFromInline
    internal init<Value, Comparator: SortComparator>(_ keyPath: KeyPath<Compared, Value?>, comparator: Comparator, order: SortOrder)
        where Value == Comparator.Compared {
        var base = comparator
        base.order = .forward
        let b = base
        self.init(_keyPath: keyPath, cmp: _MOSKeyPathCompare(compare: { x, y in
            _mosCompareOptional((x as! Compared)[keyPath: keyPath], (y as! Compared)[keyPath: keyPath], b.compare)
        }, identity: AnyHashable([AnyHashable(keyPath), AnyHashable(b)])), order: order)
    }

    public func compare(_ lhs: Compared, _ rhs: Compared) -> ComparisonResult { order._apply(_cmp.compare(lhs, rhs)) }

    public static func == (lhs: KeyPathComparator<Compared>, rhs: KeyPathComparator<Compared>) -> Bool {
        lhs._cmp.identity == rhs._cmp.identity && lhs.order == rhs.order
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_cmp.identity)
        hasher.combine(order)
    }
}

// MARK: - SortDescriptor

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
public struct SortDescriptor<Compared>: SortComparator, Codable, Sendable {
    /// como comparar: por key path Swift, ou (depois de decodificar) pela chave KVC de um NSObject
    internal enum _How: @unchecked Sendable {
        case keyPath(PartialKeyPath<Compared>, _MOSKeyPathCompare)
        case kvc(String)
    }

    internal let _how: _How
    /// a chave KVC (o _kvcKeyPathString do key path), quando há: é o que vai no Codable
    internal let _key: String?
    internal let _string: String.StandardComparator?
    public var order: SortOrder

    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    public var keyPath: PartialKeyPath<Compared>? {
        if case .keyPath(let k, _) = _how { return k }
        return nil
    }

    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    public var stringComparator: String.StandardComparator? { _string }

    internal init<V>(_kp: KeyPath<Compared, V>, string: String.StandardComparator?, order: SortOrder,
                     cmp: @escaping (V, V) -> ComparisonResult) {
        _how = .keyPath(_kp, _MOSKeyPathCompare(compare: { a, b in cmp((a as! Compared)[keyPath: _kp], (b as! Compared)[keyPath: _kp]) },
                                               identity: AnyHashable(_kp)))
        _key = _kp._kvcKeyPathString
        _string = string
        self.order = order
    }

    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init<Value: Comparable>(_ keyPath: KeyPath<Compared, Value>, order: SortOrder = .forward) {
        self.init(_kp: keyPath, string: nil, order: order, cmp: _mosCompareComparable)
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init<Value: Comparable>(_ keyPath: KeyPath<Compared, Value?>, order: SortOrder = .forward) {
        self.init(_kp: keyPath, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) }
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init(_ keyPath: KeyPath<Compared, String>, comparator: String.StandardComparator = .localizedStandard) {
        self.init(keyPath, comparator: comparator, order: comparator.order)
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init(_ keyPath: KeyPath<Compared, String?>, comparator: String.StandardComparator = .localizedStandard) {
        self.init(keyPath, comparator: comparator, order: comparator.order)
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init(_ keyPath: KeyPath<Compared, String>, comparator: String.StandardComparator = .localizedStandard, order: SortOrder) {
        let c = String.StandardComparator(comparator, order: .forward)
        self.init(_kp: keyPath, string: c, order: order, cmp: c.compare)
    }
    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    @usableFromInline
    internal init(_ keyPath: KeyPath<Compared, String?>, comparator: String.StandardComparator = .localizedStandard, order: SortOrder) {
        let c = String.StandardComparator(comparator, order: .forward)
        self.init(_kp: keyPath, string: c, order: order) { _mosCompareOptional($0, $1, c.compare) }
    }

    public func compare(_ lhs: Compared, _ rhs: Compared) -> ComparisonResult {
        switch _how {
        case .keyPath(_, let c): return order._apply(c.compare(lhs, rhs))
        case .kvc(let key): return order._apply(_MOSKVCCompare.compare(lhs as AnyObject, rhs as AnyObject, key, _string))
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch _how {
        case .keyPath(_, let c): hasher.combine(c.identity)
        case .kvc(let k): hasher.combine(k)
        }
        hasher.combine(_string)
        hasher.combine(order)
    }

    public static func == (a: SortDescriptor<Compared>, b: SortDescriptor<Compared>) -> Bool {
        guard a.order == b.order, a._string == b._string else { return false }
        switch (a._how, b._how) {
        case let (.keyPath(_, x), .keyPath(_, y)): return x.identity == y.identity
        case let (.kvc(x), .kvc(y)): return x == y
        default: return a._key != nil && a._key == b._key
        }
    }

    // o Codable só existe para descritores de NSObject com chave KVC, como no macOS
    private enum CodingKeys: String, CodingKey { case key, order, comparator }

    public func encode(to encoder: any Encoder) throws {
        guard let key = _key else {
            throw EncodingError.invalidValue(self, .init(codingPath: encoder.codingPath,
                                                         debugDescription: "SortDescriptor whose key path is not an Objective-C key path cannot be encoded"))
        }
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(key, forKey: .key)
        try c.encode(order, forKey: .order)
        try c.encodeIfPresent(_string, forKey: .comparator)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        guard Compared.self is NSObject.Type else {
            throw DecodingError.dataCorruptedError(forKey: .key, in: c, debugDescription: "SortDescriptor can only be decoded for NSObject subclasses")
        }
        let key = try c.decode(String.self, forKey: .key)
        _how = .kvc(key)
        _key = key
        _string = try c.decodeIfPresent(String.StandardComparator.self, forKey: .comparator)
        order = try c.decode(SortOrder.self, forKey: .order)
    }
}

@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension SortDescriptor where Compared: NSObject {
    // os tipos que o NSSortDescriptor sabe comparar; no macOS estas formas existem para a conversão com ele
    @usableFromInline internal init(_ k: KeyPath<Compared, Bool>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareComparable($0 ? 1 : 0, $1 ? 1 : 0) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Bool?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0.map { $0 ? 1 : 0 }, $1.map { $0 ? 1 : 0 }, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Double>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Double?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Float>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Float?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int8>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int8?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int16>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int16?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int32>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int32?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int64>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int64?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Int?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt8>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt8?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt16>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt16?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt32>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt32?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt64>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt64?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UInt?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, Date>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, Date?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, UUID>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order, cmp: _mosCompareComparable) }
    @usableFromInline internal init(_ k: KeyPath<Compared, UUID?>, order: SortOrder = .forward) { self.init(_kp: k, string: nil, order: order) { _mosCompareOptional($0, $1, _mosCompareComparable) } }
    @usableFromInline internal init(_ k: KeyPath<Compared, String>, comparator: String.StandardComparator = .localizedStandard) {
        self.init(k, comparator: comparator, order: comparator.order)
    }
    @usableFromInline internal init(_ k: KeyPath<Compared, String?>, comparator: String.StandardComparator = .localizedStandard) {
        self.init(k, comparator: comparator, order: comparator.order)
    }
    @usableFromInline internal init(_ k: KeyPath<Compared, String>, comparator: String.StandardComparator = .localizedStandard, order: SortOrder) {
        let c = String.StandardComparator(comparator, order: .forward)
        self.init(_kp: k, string: c, order: order, cmp: c.compare)
    }
    @usableFromInline internal init(_ k: KeyPath<Compared, String?>, comparator: String.StandardComparator = .localizedStandard, order: SortOrder) {
        let c = String.StandardComparator(comparator, order: .forward)
        self.init(_kp: k, string: c, order: order) { _mosCompareOptional($0, $1, c.compare) }
    }

    /// a forma Swift de um NSSortDescriptor (chave e sentido) para objetos da classe dada
    public init?(_ descriptor: NSSortDescriptor, comparing comparedType: Compared.Type) {
        guard let k = descriptor.key.map({ _mosString($0) }) else { return nil }
        let asc = descriptor.ascending
        _how = .kvc(k)
        _key = k
        _string = nil
        order = asc ? .forward : .reverse
    }
}

/// comparação pela chave KVC (valueForKeyPath: e compare: do libSystem), para descritores decodificados ou vindos
/// de um NSSortDescriptor
internal enum _MOSKVCCompare {
    static func compare(_ a: AnyObject, _ b: AnyObject, _ key: String, _ s: String.StandardComparator?) -> ComparisonResult {
        let k = _mosNSString(key)
        let x = _MOSObjC.obj(a, "valueForKeyPath:", k), y = _MOSObjC.obj(b, "valueForKeyPath:", k)
        switch (x, y) {
        case (nil, nil): return .orderedSame
        case (nil, _): return .orderedAscending
        case (_, nil): return .orderedDescending
        case let (x?, y?):
            if let s, let xs = x as? NSString, let ys = y as? NSString { return s.compare(_mosString(xs), _mosString(ys)) }
            let r = _MOSObjC.int(x, "compare:", y)
            return r < 0 ? .orderedAscending : (r > 0 ? .orderedDescending : .orderedSame)
        }
    }
}
