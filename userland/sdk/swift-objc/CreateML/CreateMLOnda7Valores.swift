// mOS — overlay Swift do CreateML: os valores das tabelas (MLDataValue e os tipos SequenceType, DictionaryType,
// MultiArrayType e ValueType), o protocolo MLDataValueConvertible com as conformidades de Int, Bool, Int64, Double,
// String, Array e Dictionary, e o MLIdentifier. O MultiArrayType guarda forma e valores em Double (ordem de linha);
// a ponte com o MLMultiArray do CoreML fica de fora (não há módulo Swift do CoreML no mOS).
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - MLDataValue

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public enum MLDataValue {
    case int(Int)
    case double(Double)
    case string(String)
    case sequence(MLDataValue.SequenceType)
    case dictionary(MLDataValue.DictionaryType)
    case multiArray(MLDataValue.MultiArrayType)
    case invalid

    public var type: MLDataValue.ValueType {
        switch self {
        case .int: return .int
        case .double: return .double
        case .string: return .string
        case .sequence: return .sequence
        case .dictionary: return .dictionary
        case .multiArray: return .multiArray
        case .invalid: return .invalid
        }
    }

    public var isValid: Bool {
        if case .invalid = self { return false }
        return true
    }

    public var intValue: Int? {
        if case .int(let v) = self { return v }
        return nil
    }

    public var doubleValue: Double? {
        if case .double(let v) = self { return v }
        return nil
    }

    public var stringValue: String? {
        if case .string(let v) = self { return v }
        return nil
    }

    public var sequenceValue: MLDataValue.SequenceType? {
        if case .sequence(let v) = self { return v }
        return nil
    }

    public var dictionaryValue: MLDataValue.DictionaryType? {
        if case .dictionary(let v) = self { return v }
        return nil
    }

    public var multiArrayValue: MLDataValue.MultiArrayType? {
        if case .multiArray(let v) = self { return v }
        return nil
    }

    public struct SequenceType {
        internal var _elements: [MLDataValue]
    }

    public struct DictionaryType {
        internal var _keys: [MLDataValue]
        internal var _storage: [MLDataValue: MLDataValue]
    }

    public struct MultiArrayType {
        internal var _shape: [Int]
        internal var _values: [Double]
    }
}

@available(*, unavailable)
extension MLDataValue: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue {
    public enum ValueType {
        case int
        case double
        case string
        case sequence
        case dictionary
        case multiArray
        case invalid
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.ValueType: Equatable {}
@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.ValueType: Hashable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.ValueType: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .int: return "Int"
        case .double: return "Double"
        case .string: return "String"
        case .sequence: return "Sequence"
        case .dictionary: return "Dictionary"
        case .multiArray: return "MultiArray"
        case .invalid: return "Invalid"
        }
    }

    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .int(let v): return "\(v)"
        case .double(let v): return "\(v)"
        case .string(let v): return v
        case .sequence(let v): return v.description
        case .dictionary(let v): return v.description
        case .multiArray(let v): return v.description
        case .invalid: return "Invalid"
        }
    }

    public var debugDescription: String {
        switch self {
        case .string(let v): return "\"\(v)\""
        default: return description
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue: Hashable {
    public static func == (left: MLDataValue, right: MLDataValue) -> Bool {
        switch (left, right) {
        case let (.int(a), .int(b)): return a == b
        case let (.double(a), .double(b)): return a == b || (a.isNaN && b.isNaN)
        case let (.string(a), .string(b)): return a == b
        case let (.sequence(a), .sequence(b)): return a == b
        case let (.dictionary(a), .dictionary(b)): return a == b
        case let (.multiArray(a), .multiArray(b)): return a == b
        case (.invalid, .invalid): return true
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(type)
        switch self {
        case .int(let v): hasher.combine(v)
        case .double(let v): if !v.isNaN { hasher.combine(v) }
        case .string(let v): hasher.combine(v)
        case .sequence(let v): hasher.combine(v._elements)
        case .dictionary(let v): hasher.combine(v._storage)
        case .multiArray(let v):
            hasher.combine(v._shape)
            hasher.combine(v._values)
        case .invalid: break
        }
    }
}

// MARK: - SequenceType

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType {
    public init() {
        _elements = []
    }

    public init<S>(_ elements: S) where S: Sequence, S.Element == MLDataValue {
        _elements = Array(elements)
    }

    public init<S>(_ elements: S) where S: Sequence, S.Element: MLDataValueConvertible {
        _elements = elements.map { $0.dataValue }
    }
}

@available(*, unavailable)
extension MLDataValue.SequenceType: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType: RandomAccessCollection {
    public typealias Element = MLDataValue
    public typealias Index = Int

    public var startIndex: MLDataValue.SequenceType.Index { 0 }
    public var endIndex: MLDataValue.SequenceType.Index { _elements.count }

    public subscript(index: MLDataValue.SequenceType.Index) -> MLDataValue.SequenceType.Element {
        _elements[index]
    }

    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias Indices = Range<MLDataValue.SequenceType.Index>
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias Iterator = IndexingIterator<MLDataValue.SequenceType>
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias SubSequence = Slice<MLDataValue.SequenceType>
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MLDataValue.SequenceType.Element...) {
        _elements = arrayLiteral
    }

    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias ArrayLiteralElement = MLDataValue.SequenceType.Element
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType: Equatable {
    public static func == (lhs: MLDataValue.SequenceType, rhs: MLDataValue.SequenceType) -> Bool {
        lhs._elements == rhs._elements
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { "[" + _elements.map { $0.debugDescription }.joined(separator: ", ") + "]" }
    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.SequenceType: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .sequence }

    public init?(from dataValue: MLDataValue) {
        guard case .sequence(let s) = dataValue else { return nil }
        self = s
    }

    public var dataValue: MLDataValue { .sequence(self) }
}

// MARK: - DictionaryType

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.DictionaryType {
    public typealias Key = MLDataValue
    public typealias Value = MLDataValue

    public init() {
        _keys = []
        _storage = [:]
    }

    public init(_ contents: [MLDataValue: MLDataValue]) {
        _keys = Array(contents.keys)
        _storage = contents
    }

    public init<S>(uniqueKeysWithValues keysAndValues: S) where S: Sequence, S.Element == (MLDataValue, MLDataValue) {
        _keys = []
        _storage = [:]
        for (k, v) in keysAndValues {
            precondition(_storage[k] == nil, "MLDataValue.DictionaryType: chave repetida \(k)")
            _keys.append(k)
            _storage[k] = v
        }
    }

    public var count: Int { _keys.count }

    public var isEmpty: Bool { _keys.isEmpty }

    public subscript(key: MLDataValue.DictionaryType.Key) -> MLDataValue.DictionaryType.Value? {
        _storage[key]
    }
}

@available(*, unavailable)
extension MLDataValue.DictionaryType: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.DictionaryType: Collection {
    public struct Index: Comparable {
        internal var _offset: Int

        public static func == (lhs: MLDataValue.DictionaryType.Index, rhs: MLDataValue.DictionaryType.Index) -> Bool {
            lhs._offset == rhs._offset
        }

        public static func < (lhs: MLDataValue.DictionaryType.Index, rhs: MLDataValue.DictionaryType.Index) -> Bool {
            lhs._offset < rhs._offset
        }
    }

    public typealias Element = (key: MLDataValue, value: MLDataValue)

    public var startIndex: MLDataValue.DictionaryType.Index { Index(_offset: 0) }
    public var endIndex: MLDataValue.DictionaryType.Index { Index(_offset: _keys.count) }

    public subscript(index: MLDataValue.DictionaryType.Index) -> MLDataValue.DictionaryType.Element {
        let k = _keys[index._offset]
        return (key: k, value: _storage[k] ?? .invalid)
    }

    public func index(after i: MLDataValue.DictionaryType.Index) -> MLDataValue.DictionaryType.Index {
        Index(_offset: i._offset + 1)
    }

    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias Indices = DefaultIndices<MLDataValue.DictionaryType>
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias Iterator = IndexingIterator<MLDataValue.DictionaryType>
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public typealias SubSequence = Slice<MLDataValue.DictionaryType>
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.DictionaryType: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        if _keys.isEmpty { return "[:]" }
        return "[" + _keys.map { "\($0.debugDescription): \((_storage[$0] ?? .invalid).debugDescription)" }.joined(separator: ", ") + "]"
    }

    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.DictionaryType: Equatable {
    public static func == (lhs: MLDataValue.DictionaryType, rhs: MLDataValue.DictionaryType) -> Bool {
        lhs._storage == rhs._storage
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.DictionaryType: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .dictionary }

    public init?(from dataValue: MLDataValue) {
        guard case .dictionary(let d) = dataValue else { return nil }
        self = d
    }

    public var dataValue: MLDataValue { .dictionary(self) }
}

// MARK: - MultiArrayType

@available(*, unavailable)
extension MLDataValue.MultiArrayType: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.MultiArrayType: Equatable {
    /// zeros com a forma dada
    public init(shape: [Int]) {
        precondition(shape.allSatisfy { $0 >= 0 }, "MLDataValue.MultiArrayType: dimensão negativa")
        _shape = shape
        _values = Array(repeating: 0, count: shape.reduce(1, *))
    }

    public subscript(index: Int) -> Double {
        _values[index]
    }

    public subscript(index: [Int]) -> Double {
        precondition(index.count == _shape.count, "MLDataValue.MultiArrayType: número de índices diferente do de dimensões")
        var off = 0
        for k in 0..<index.count {
            precondition(index[k] >= 0 && index[k] < _shape[k], "MLDataValue.MultiArrayType: índice fora da dimensão")
            off = off * _shape[k] + index[k]
        }
        return _values[off]
    }

    public static func == (lhs: MLDataValue.MultiArrayType, rhs: MLDataValue.MultiArrayType) -> Bool {
        lhs._shape == rhs._shape && lhs._values == rhs._values
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.MultiArrayType: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        "MultiArray(shape: \(_shape), values: \(_values.prefix(16).map { "\($0)" }.joined(separator: ", "))\(_values.count > 16 ? ", …" : ""))"
    }

    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.MultiArrayType: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .multiArray }

    public init?(from dataValue: MLDataValue) {
        guard case .multiArray(let m) = dataValue else { return nil }
        self = m
    }

    public init() {
        _shape = [0]
        _values = []
    }

    public var dataValue: MLDataValue { .multiArray(self) }
}

// MARK: - MLDataValueConvertible

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public protocol MLDataValueConvertible {
    static var dataValueType: MLDataValue.ValueType { get }
    init?(from dataValue: MLDataValue)
    init()
    var dataValue: MLDataValue { get }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Int: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .int }

    public init?(from dataValue: MLDataValue) {
        guard case .int(let v) = dataValue else { return nil }
        self = v
    }

    public var dataValue: MLDataValue { .int(self) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Bool: MLDataValueConvertible {
    /// guardado como inteiro (0 ou 1)
    public static var dataValueType: MLDataValue.ValueType { .int }

    public init?(from dataValue: MLDataValue) {
        guard case .int(let v) = dataValue else { return nil }
        self = v != 0
    }

    public var dataValue: MLDataValue { .int(self ? 1 : 0) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Int64: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .int }

    public init?(from dataValue: MLDataValue) {
        guard case .int(let v) = dataValue else { return nil }
        self = Int64(v)
    }

    public var dataValue: MLDataValue { .int(Int(self)) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Double: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .double }

    public init?(from dataValue: MLDataValue) {
        switch dataValue {
        case .double(let v): self = v
        case .int(let v): self = Double(v)
        default: return nil
        }
    }

    public var dataValue: MLDataValue { .double(self) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension String: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .string }

    public init?(from dataValue: MLDataValue) {
        guard case .string(let v) = dataValue else { return nil }
        self = v
    }

    public var dataValue: MLDataValue { .string(self) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Array: MLDataValueConvertible where Element: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .sequence }

    public init?(from dataValue: MLDataValue) {
        guard case .sequence(let s) = dataValue else { return nil }
        var out: [Element] = []
        out.reserveCapacity(s.count)
        for v in s {
            guard let e = Element(from: v) else { return nil }
            out.append(e)
        }
        self = out
    }

    public var dataValue: MLDataValue { .sequence(MLDataValue.SequenceType(self)) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Dictionary: MLDataValueConvertible where Key: MLDataValueConvertible, Value: MLDataValueConvertible {
    public static var dataValueType: MLDataValue.ValueType { .dictionary }

    public init?(from dataValue: MLDataValue) {
        guard case .dictionary(let d) = dataValue else { return nil }
        self.init(from: d)
    }

    public init?(from dictionaryType: MLDataValue.DictionaryType) {
        var out: [Key: Value] = [:]
        for (k, v) in dictionaryType {
            guard let kk = Key(from: k), let vv = Value(from: v) else { return nil }
            out[kk] = vv
        }
        self = out
    }

    public var dataValue: MLDataValue {
        .dictionary(MLDataValue.DictionaryType(uniqueKeysWithValues: map { ($0.key.dataValue, $0.value.dataValue) }))
    }
}

// MARK: - MLIdentifier

@available(macOS, introduced: 10.15, deprecated: 14.0)
@available(iOS, unavailable)
@available(tvOS, unavailable)
public protocol MLIdentifier {
    var identifierValue: MLDataValue { get }
}

@available(macOS, introduced: 10.15, deprecated: 14.0)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension Int: MLIdentifier {
    public var identifierValue: MLDataValue { .int(self) }
}

@available(macOS, introduced: 10.15, deprecated: 14.0)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension String: MLIdentifier {
    public var identifierValue: MLDataValue { .string(self) }
}
