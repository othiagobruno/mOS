// mOS — overlay Swift do CreateML (onda 11): a tabela de dados do CreateML. MLDataTable (linhas, nomes de colunas,
// filtros por máscara, junção, agrupamento com agregadores, empacotar/desempacotar, divisões aleatórias e
// estratificadas, leitura de CSV/JSON e escrita), MLUntypedColumn e MLDataColumn<Element> (aritmética, comparação,
// estatística, conversão de tipo), a ponte do MultiArrayType com o MLMultiArray do CoreML e o show() que desenha o
// histograma ou a dispersão num CGImage. Tudo guardado em memória como [MLDataValue]: o que no macOS é preguiçoso
// (o SFrame do Turi) aqui é calculado na hora, por isso materialize() não tem trabalho e os visualizadores já nascem
// completos. write(to:) grava num formato JSON do mOS (o SFrame binário da Apple não é público), que
// init(contentsOf:) lê de volta.
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData
import CoreML
import CoreGraphics

// MARK: - valores: ordem, conversão e aritmética

/// ordem total dos valores: números juntos, depois texto; inválidos por último
internal func _cmlCompare(_ a: MLDataValue, _ b: MLDataValue) -> Int? {
    switch (a, b) {
    case let (.int(x), .int(y)): return x < y ? -1 : (x > y ? 1 : 0)
    case (.int, .double), (.double, .int), (.double, .double):
        let x = _cmlNumber(a)!, y = _cmlNumber(b)!
        return x < y ? -1 : (x > y ? 1 : 0)
    case let (.string(x), .string(y)): return x < y ? -1 : (x > y ? 1 : 0)
    default:
        return a == b ? 0 : nil
    }
}

internal func _cmlNumber(_ v: MLDataValue) -> Double? {
    switch v {
    case .int(let i): return Double(i)
    case .double(let d): return d
    default: return nil
    }
}

internal func _cmlSortLess(_ a: MLDataValue, _ b: MLDataValue) -> Bool {
    if !a.isValid { return false }
    if !b.isValid { return true }
    if let c = _cmlCompare(a, b) { return c < 0 }
    let ra = _cmlRank(a.type), rb = _cmlRank(b.type)
    if ra != rb { return ra < rb }
    return a.description < b.description
}

private func _cmlRank(_ t: MLDataValue.ValueType) -> Int {
    switch t {
    case .int, .double: return 0
    case .string: return 1
    case .sequence: return 2
    case .dictionary: return 3
    case .multiArray: return 4
    case .invalid: return 5
    }
}

internal enum _CMLOp { case add, sub, mul, div }

/// aritmética de dois valores; Int com Int dá Int, menos na divisão (que dá Double, como no Turi)
internal func _cmlArith(_ a: MLDataValue, _ b: MLDataValue, _ op: _CMLOp, intDivision: Bool = false) -> MLDataValue {
    if case let .int(x) = a, case let .int(y) = b {
        switch op {
        case .add: return .int(x &+ y)
        case .sub: return .int(x &- y)
        case .mul: return .int(x &* y)
        case .div:
            if intDivision { return y == 0 ? .invalid : .int(x / y) }
            return .double(Double(x) / Double(y))
        }
    }
    if let x = _cmlNumber(a), let y = _cmlNumber(b) {
        switch op {
        case .add: return .double(x + y)
        case .sub: return .double(x - y)
        case .mul: return .double(x * y)
        case .div: return .double(x / y)
        }
    }
    if op == .add, case let .string(x) = a, case let .string(y) = b { return .string(x + y) }
    return .invalid
}

internal enum _CMLCmp { case eq, ne, gt, lt, ge, le }

internal func _cmlCmp(_ a: MLDataValue, _ b: MLDataValue, _ op: _CMLCmp) -> MLDataValue {
    guard a.isValid, b.isValid else { return .invalid }
    if op == .eq { return .int(a == b || _cmlCompare(a, b) == 0 ? 1 : 0) }
    if op == .ne { return .int(a == b || _cmlCompare(a, b) == 0 ? 0 : 1) }
    guard let c = _cmlCompare(a, b) else { return .invalid }
    switch op {
    case .gt: return .int(c > 0 ? 1 : 0)
    case .lt: return .int(c < 0 ? 1 : 0)
    case .ge: return .int(c >= 0 ? 1 : 0)
    case .le: return .int(c <= 0 ? 1 : 0)
    case .eq, .ne: return .invalid
    }
}

internal func _cmlTruth(_ v: MLDataValue) -> Bool {
    switch v {
    case .int(let i): return i != 0
    case .double(let d): return d != 0 && !d.isNaN
    case .string(let s): return !s.isEmpty
    case .sequence(let s): return !s.isEmpty
    case .dictionary(let d): return !d.isEmpty
    case .multiArray(let m): return !m._values.isEmpty
    case .invalid: return false
    }
}

/// converte um valor para o tipo pedido (o que `MLDataColumn<T>(column:)` faz elemento a elemento)
internal func _cmlConvert(_ v: MLDataValue, to t: MLDataValue.ValueType) -> MLDataValue {
    if !v.isValid || v.type == t { return v }
    switch t {
    case .int:
        switch v {
        case .double(let d): return d.isFinite ? .int(Int(d)) : .invalid
        case .string(let s):
            let x = s.trimmingCharacters(in: .whitespaces)
            if let i = Int(x) { return .int(i) }
            if let d = Double(x), d.isFinite { return .int(Int(d)) }
            return .invalid
        default: return .invalid
        }
    case .double:
        switch v {
        case .int(let i): return .double(Double(i))
        case .string(let s): return Double(s.trimmingCharacters(in: .whitespaces)).map { .double($0) } ?? .invalid
        default: return .invalid
        }
    case .string:
        return .string(v.description)
    case .sequence:
        switch v {
        case .multiArray(let m): return .sequence(MLDataValue.SequenceType(m._values.map { MLDataValue.double($0) }))
        case .dictionary(let d): return .sequence(MLDataValue.SequenceType(d.map { MLDataValue.sequence([$0.key, $0.value]) }))
        case .string(let s): return _cmlParseLiteral(s).flatMap { $0.type == .sequence ? $0 : nil } ?? .invalid
        default: return .invalid
        }
    case .dictionary:
        if case .string(let s) = v, let p = _cmlParseLiteral(s), p.type == .dictionary { return p }
        return .invalid
    case .multiArray:
        if case .sequence(let s) = v {
            var vals: [Double] = []
            for e in s { guard let d = _cmlNumber(e) else { return .invalid }; vals.append(d) }
            return .multiArray(MLDataValue.MultiArrayType(_shape: [vals.count], _values: vals))
        }
        return .invalid
    case .invalid:
        return .invalid
    }
}

/// tipo de uma coluna: o primeiro tipo válido; Int com Double vira Double; mistura dá erro
internal func _cmlInferType(_ values: [MLDataValue]) -> (MLDataValue.ValueType, Bool) {
    var t: MLDataValue.ValueType = .invalid
    var mixed = false
    for v in values where v.isValid {
        if t == .invalid { t = v.type; continue }
        if t == v.type { continue }
        if (t == .int && v.type == .double) || (t == .double && v.type == .int) { t = .double; continue }
        mixed = true
    }
    return (t, mixed)
}

// MARK: - JSON (analisador e gerador próprios: o Foundation do mOS não tem JSONSerialization)

internal indirect enum _CMLJSON {
    case null
    case bool(Bool)
    case int(Int)
    case double(Double)
    case string(String)
    case array([_CMLJSON])
    case object([(String, _CMLJSON)])

    subscript(key: String) -> _CMLJSON? {
        if case .object(let o) = self { return o.first { $0.0 == key }?.1 }
        return nil
    }

    var arrayValue: [_CMLJSON]? { if case .array(let a) = self { return a }; return nil }
    var stringValue: String? { if case .string(let s) = self { return s }; return nil }
    var intValue: Int? {
        switch self {
        case .int(let i): return i
        case .double(let d): return d.isFinite ? Int(d) : nil
        default: return nil
        }
    }
    var doubleValue: Double? {
        switch self {
        case .int(let i): return Double(i)
        case .double(let d): return d
        case .string(let s): return Double(s)
        default: return nil
        }
    }

    static func parse(_ text: String) -> _CMLJSON? {
        var p = _CMLJSONParser(b: Array(text.utf8))
        guard let v = p.value() else { return nil }
        p.ws()
        return p.i == p.b.count ? v : nil
    }

    func serialized() -> String {
        var s = ""
        write(&s)
        return s
    }

    func write(_ s: inout String) {
        switch self {
        case .null: s += "null"
        case .bool(let b): s += b ? "true" : "false"
        case .int(let i): s += String(i)
        case .double(let d): s += d.isFinite ? String(d) : "null"
        case .string(let x): _cmlJSONQuote(x, &s)
        case .array(let a):
            s += "["
            for (k, v) in a.enumerated() {
                if k > 0 { s += "," }
                v.write(&s)
            }
            s += "]"
        case .object(let o):
            s += "{"
            for (k, (key, v)) in o.enumerated() {
                if k > 0 { s += "," }
                _cmlJSONQuote(key, &s)
                s += ":"
                v.write(&s)
            }
            s += "}"
        }
    }
}

internal func _cmlJSONQuote(_ x: String, _ s: inout String) {
    s += "\""
    for u in x.unicodeScalars {
        switch u {
        case "\"": s += "\\\""
        case "\\": s += "\\\\"
        case "\n": s += "\\n"
        case "\r": s += "\\r"
        case "\t": s += "\\t"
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

internal struct _CMLJSONParser {
    var b: [UInt8]
    var i = 0

    mutating func ws() {
        while i < b.count, b[i] == 0x20 || b[i] == 0x0A || b[i] == 0x0D || b[i] == 0x09 { i += 1 }
    }

    mutating func lit(_ w: String) -> Bool {
        let u = Array(w.utf8)
        guard i + u.count <= b.count, Array(b[i..<(i + u.count)]) == u else { return false }
        i += u.count
        return true
    }

    mutating func value() -> _CMLJSON? {
        ws()
        guard i < b.count else { return nil }
        switch b[i] {
        case UInt8(ascii: "{"):
            i += 1
            var o: [(String, _CMLJSON)] = []
            ws()
            if i < b.count, b[i] == UInt8(ascii: "}") { i += 1; return .object(o) }
            while true {
                ws()
                guard let k = string() else { return nil }
                ws()
                guard i < b.count, b[i] == UInt8(ascii: ":") else { return nil }
                i += 1
                guard let v = value() else { return nil }
                o.append((k, v))
                ws()
                guard i < b.count else { return nil }
                if b[i] == UInt8(ascii: ",") { i += 1; continue }
                if b[i] == UInt8(ascii: "}") { i += 1; return .object(o) }
                return nil
            }
        case UInt8(ascii: "["):
            i += 1
            var a: [_CMLJSON] = []
            ws()
            if i < b.count, b[i] == UInt8(ascii: "]") { i += 1; return .array(a) }
            while true {
                guard let v = value() else { return nil }
                a.append(v)
                ws()
                guard i < b.count else { return nil }
                if b[i] == UInt8(ascii: ",") { i += 1; continue }
                if b[i] == UInt8(ascii: "]") { i += 1; return .array(a) }
                return nil
            }
        case UInt8(ascii: "\""):
            return string().map { .string($0) }
        case UInt8(ascii: "t"): return lit("true") ? .bool(true) : nil
        case UInt8(ascii: "f"): return lit("false") ? .bool(false) : nil
        case UInt8(ascii: "n"): return lit("null") ? .null : nil
        default:
            let s = i
            while i < b.count, "+-0123456789.eE".utf8.contains(b[i]) { i += 1 }
            guard i > s, let t = String(bytes: b[s..<i], encoding: .utf8) else { return nil }
            if !t.contains("."), !t.contains("e"), !t.contains("E"), let n = Int(t) { return .int(n) }
            return Double(t).map { .double($0) }
        }
    }

    mutating func hex4() -> UInt32? {
        guard i + 4 <= b.count, let s = String(bytes: b[i..<(i + 4)], encoding: .ascii), let v = UInt32(s, radix: 16) else { return nil }
        i += 4
        return v
    }

    mutating func string() -> String? {
        guard i < b.count, b[i] == UInt8(ascii: "\"") else { return nil }
        i += 1
        var out: [UInt8] = []
        while i < b.count {
            let c = b[i]
            i += 1
            if c == UInt8(ascii: "\"") { return String(decoding: out, as: UTF8.self) }
            if c != UInt8(ascii: "\\") { out.append(c); continue }
            guard i < b.count else { return nil }
            let e = b[i]
            i += 1
            switch e {
            case UInt8(ascii: "n"): out.append(0x0A)
            case UInt8(ascii: "r"): out.append(0x0D)
            case UInt8(ascii: "t"): out.append(0x09)
            case UInt8(ascii: "b"): out.append(0x08)
            case UInt8(ascii: "f"): out.append(0x0C)
            case UInt8(ascii: "u"):
                guard var v = hex4() else { return nil }
                if v >= 0xD800 && v < 0xDC00, i + 1 < b.count, b[i] == UInt8(ascii: "\\"), b[i + 1] == UInt8(ascii: "u") {
                    i += 2
                    guard let lo = hex4() else { return nil }
                    v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00)
                }
                out.append(contentsOf: Array(String(Unicode.Scalar(v).map { Character($0) } ?? "?").utf8))
            default: out.append(e)
            }
        }
        return nil
    }
}

// MARK: - leitura de literais e JSON

/// lê "[1, 2]" ou "{\"a\": 1}" como sequência/dicionário (o formato das colunas de lista no CSV do CreateML)
internal func _cmlParseLiteral(_ s: String) -> MLDataValue? {
    let t = s.trimmingCharacters(in: .whitespaces)
    guard let f = t.first, f == "[" || f == "{", let o = _CMLJSON.parse(t) else { return nil }
    return _cmlFromJSON(o)
}

internal func _cmlFromJSON(_ o: _CMLJSON) -> MLDataValue {
    switch o {
    case .null: return .invalid
    case .bool(let b): return .int(b ? 1 : 0)
    case .int(let i): return .int(i)
    case .double(let d): return .double(d)
    case .string(let s): return .string(s)
    case .array(let a): return .sequence(MLDataValue.SequenceType(a.map { _cmlFromJSON($0) }))
    case .object(let d):
        var seen = Set<String>()
        var pairs: [(MLDataValue, MLDataValue)] = []
        for (k, v) in d where seen.insert(k).inserted { pairs.append((.string(k), _cmlFromJSON(v))) }
        return .dictionary(MLDataValue.DictionaryType(uniqueKeysWithValues: pairs))
    }
}

/// JSON simples (para o CSV)
internal func _cmlToPlainJSON(_ v: MLDataValue) -> _CMLJSON {
    switch v {
    case .int(let i): return .int(i)
    case .double(let d): return d.isFinite ? .double(d) : .null
    case .string(let s): return .string(s)
    case .sequence(let s): return .array(s.map { _cmlToPlainJSON($0) })
    case .dictionary(let d): return .object(d.map { ($0.key.stringValue ?? $0.key.description, _cmlToPlainJSON($0.value)) })
    case .multiArray(let m): return .array(m._values.map { .double($0) })
    case .invalid: return .null
    }
}

/// JSON com o tipo marcado, para o formato de diretório do mOS (volta igual)
internal func _cmlToTaggedJSON(_ v: MLDataValue) -> _CMLJSON {
    switch v {
    case .int(let i): return .object([("i", .int(i))])
    case .double(let d): return .object([("d", .string(String(d)))])
    case .string(let s): return .object([("s", .string(s))])
    case .sequence(let s): return .object([("q", .array(s.map { _cmlToTaggedJSON($0) }))])
    case .dictionary(let d): return .object([("m", .array(d.map { .array([_cmlToTaggedJSON($0.key), _cmlToTaggedJSON($0.value)]) }))])
    case .multiArray(let m):
        return .object([("a", .object([("shape", .array(m._shape.map { .int($0) })), ("values", .array(m._values.map { .string(String($0)) }))]))])
    case .invalid: return .null
    }
}

internal func _cmlFromTaggedJSON(_ o: _CMLJSON) -> MLDataValue {
    guard case .object(let d) = o, let (k, x) = d.first else { return .invalid }
    switch k {
    case "i": return .int(x.intValue ?? 0)
    case "d": return .double(x.stringValue.flatMap { Double($0) } ?? .nan)
    case "s": return .string(x.stringValue ?? "")
    case "q": return .sequence(MLDataValue.SequenceType((x.arrayValue ?? []).map { _cmlFromTaggedJSON($0) }))
    case "m":
        var pairs: [(MLDataValue, MLDataValue)] = []
        for p in x.arrayValue ?? [] {
            if let a = p.arrayValue, a.count == 2 { pairs.append((_cmlFromTaggedJSON(a[0]), _cmlFromTaggedJSON(a[1]))) }
        }
        return .dictionary(MLDataValue.DictionaryType(uniqueKeysWithValues: pairs))
    case "a":
        let shape = (x["shape"]?.arrayValue ?? []).compactMap { $0.intValue }
        let vals = (x["values"]?.arrayValue ?? []).map { $0.doubleValue ?? .nan }
        return .multiArray(MLDataValue.MultiArrayType(_shape: shape, _values: vals))
    default: return .invalid
    }
}

// MARK: - MLUntypedColumn

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLUntypedColumn {
    internal var _values: [MLDataValue]
    internal var _type: MLDataValue.ValueType
    internal var _error: (any Error)?

    internal init(_values: [MLDataValue], type: MLDataValue.ValueType? = nil, error: (any Error)? = nil) {
        var vals = _values
        if let t = type {
            self._type = t
            if t != .invalid { vals = vals.map { _cmlConvert($0, to: t) } }
            self._error = error
        } else {
            let (t, mixed) = _cmlInferType(vals)
            self._type = t
            if t == .double { vals = vals.map { _cmlConvert($0, to: .double) } }
            self._error = error ?? (mixed ? MLCreateError.type(reason: "The column has values of different types.") : nil)
        }
        self._values = vals
    }

    internal init(_failure e: any Error) {
        _values = []
        _type = .invalid
        _error = e
    }

    public var count: Int { _values.count }
    public var isEmpty: Bool { _values.isEmpty }
    public var type: MLDataValue.ValueType { _type }
    public var error: (any Error)? { _error }
    public var isValid: Bool { _error == nil }

    public func column<T>(type: T.Type) -> MLDataColumn<T>? where T: MLDataValueConvertible {
        guard _error == nil else { return nil }
        let want = T.dataValueType
        if _type != want && _type != .invalid && !(want == .double && _type == .int) { return nil }
        return MLDataColumn<T>(_values: _values)
    }

    public var ints: MLDataColumn<Int>? { column(type: Int.self) }
    public var doubles: MLDataColumn<Double>? { column(type: Double.self) }
    public var strings: MLDataColumn<String>? { column(type: String.self) }
    public var sequences: MLDataColumn<MLDataValue.SequenceType>? { column(type: MLDataValue.SequenceType.self) }
    public var dictionaries: MLDataColumn<MLDataValue.DictionaryType>? { column(type: MLDataValue.DictionaryType.self) }
    public var multiArrays: MLDataColumn<MLDataValue.MultiArrayType>? { column(type: MLDataValue.MultiArrayType.self) }

    public init<S>(_ source: S) where S: Sequence, S.Element == MLDataValue {
        self.init(_values: Array(source))
    }

    public init<S>(_ source: S) where S: Sequence, S.Element: MLDataValueConvertible {
        self.init(_values: source.map { $0.dataValue }, type: S.Element.dataValueType)
    }

    public init(repeating repeatedValue: MLDataValue, count: Int) {
        self.init(_values: Array(repeating: repeatedValue, count: Swift.max(0, count)))
    }

    public init<T>(repeating repeatedValue: T, count: Int) where T: MLDataValueConvertible {
        self.init(_values: Array(repeating: repeatedValue.dataValue, count: Swift.max(0, count)), type: T.dataValueType)
    }

    public init(_ range: Range<Int>) {
        self.init(_values: range.map { MLDataValue.int($0) }, type: .int)
    }

    public init(_ range: ClosedRange<Int>) {
        self.init(_values: range.map { MLDataValue.int($0) }, type: .int)
    }

    public init() {
        self.init(_values: [], type: .invalid)
    }

    public mutating func append(contentsOf newColumn: MLUntypedColumn) {
        if _error == nil, let e = newColumn._error { _error = e }
        if _type == .invalid {
            _type = newColumn._type
        } else if newColumn._type != .invalid && newColumn._type != _type {
            if (_type == .int && newColumn._type == .double) || (_type == .double && newColumn._type == .int) {
                _type = .double
                _values = _values.map { _cmlConvert($0, to: .double) }
            } else if _error == nil {
                _error = MLCreateError.type(reason: "Can't append a column of type \(newColumn._type) to a column of type \(_type).")
            }
        }
        _values.append(contentsOf: _type == .double ? newColumn._values.map { _cmlConvert($0, to: .double) } : newColumn._values)
    }

    internal func _with(_ vals: [MLDataValue]) -> MLUntypedColumn {
        MLUntypedColumn(_values: vals, type: _type, error: _error)
    }
}

@available(*, unavailable)
extension MLUntypedColumn: Sendable {}

internal func _cmlBinary(_ a: MLUntypedColumn, _ b: MLUntypedColumn, _ f: (MLDataValue, MLDataValue) -> MLDataValue) -> MLUntypedColumn {
    if let e = a._error ?? b._error { return MLUntypedColumn(_failure: e) }
    guard a.count == b.count else {
        return MLUntypedColumn(_failure: MLCreateError.generic(reason: "The columns have different lengths (\(a.count) and \(b.count))."))
    }
    var out: [MLDataValue] = []
    out.reserveCapacity(a.count)
    for i in 0..<a.count { out.append(f(a._values[i], b._values[i])) }
    return MLUntypedColumn(_values: out)
}

internal func _cmlUnary(_ a: MLUntypedColumn, _ f: (MLDataValue) -> MLDataValue) -> MLUntypedColumn {
    if let e = a._error { return MLUntypedColumn(_failure: e) }
    return MLUntypedColumn(_values: a._values.map(f))
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public static func == (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .eq) } }
    public static func != (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .ne) } }
    public static func > (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .gt) } }
    public static func < (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .lt) } }
    public static func >= (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .ge) } }
    public static func <= (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlCmp($0, v, .le) } }
    public static func + (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlArith($0, v, .add) } }
    public static func - (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlArith($0, v, .sub) } }
    public static func * (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlArith($0, v, .mul) } }
    public static func / (a: MLUntypedColumn, b: any MLDataValueConvertible) -> MLUntypedColumn { let v = b.dataValue; return _cmlUnary(a) { _cmlArith($0, v, .div) } }
    public static func == (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .eq) } }
    public static func != (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .ne) } }
    public static func > (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .gt) } }
    public static func < (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .lt) } }
    public static func >= (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .ge) } }
    public static func <= (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlCmp(v, $0, .le) } }
    public static func + (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlArith(v, $0, .add) } }
    public static func - (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlArith(v, $0, .sub) } }
    public static func * (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlArith(v, $0, .mul) } }
    public static func / (a: any MLDataValueConvertible, b: MLUntypedColumn) -> MLUntypedColumn { let v = a.dataValue; return _cmlUnary(b) { _cmlArith(v, $0, .div) } }
    public static func == (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .eq) } }
    public static func != (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .ne) } }
    public static func > (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .gt) } }
    public static func < (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .lt) } }
    public static func >= (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .ge) } }
    public static func <= (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlCmp($0, $1, .le) } }
    public static func && (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn {
        _cmlBinary(a, b) { x, y in (x.isValid && y.isValid) ? .int(_cmlTruth(x) && _cmlTruth(y) ? 1 : 0) : .invalid }
    }
    public static func || (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn {
        _cmlBinary(a, b) { x, y in (x.isValid && y.isValid) ? .int(_cmlTruth(x) || _cmlTruth(y) ? 1 : 0) : .invalid }
    }
    public static func + (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlArith($0, $1, .add) } }
    public static func - (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlArith($0, $1, .sub) } }
    public static func * (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlArith($0, $1, .mul) } }
    public static func / (a: MLUntypedColumn, b: MLUntypedColumn) -> MLUntypedColumn { _cmlBinary(a, b) { _cmlArith($0, $1, .div) } }
}

internal func _cmlMaskIndices(_ mask: [MLDataValue], count: Int) -> [Int]? {
    guard mask.count == count else { return nil }
    var out: [Int] = []
    for i in 0..<count where _cmlTruth(mask[i]) { out.append(i) }
    return out
}

internal func _cmlDistinct(_ v: [MLDataValue]) -> [Int] {
    var seen = Set<MLDataValue>()
    var out: [Int] = []
    for (i, x) in v.enumerated() where seen.insert(x).inserted { out.append(i) }
    return out
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public subscript(mask: MLUntypedColumn) -> MLUntypedColumn {
        if let e = _error ?? mask._error { return MLUntypedColumn(_failure: e) }
        guard let idx = _cmlMaskIndices(mask._values, count: count) else {
            return MLUntypedColumn(_failure: MLCreateError.generic(reason: "The mask has \(mask.count) values; the column has \(count)."))
        }
        return _with(idx.map { _values[$0] })
    }

    public subscript(mask: MLDataColumn<Bool>) -> MLUntypedColumn {
        self[MLUntypedColumn(_values: mask._values, type: .int, error: mask._error)]
    }

    public func map<T>(_ lazyTransform: @escaping (MLDataValue) -> T?) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { $0.isValid ? (lazyTransform($0)?.dataValue ?? .invalid) : .invalid }, error: _error)
    }

    public func map<T>(_ lazyTransform: @escaping (MLDataValue) -> T) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { $0.isValid ? lazyTransform($0).dataValue : .invalid }, error: _error)
    }

    /// como map, mas o valor inválido (ausente) também passa pela função
    public func mapMissing<T>(_ lazyTransform: @escaping (MLDataValue) -> T?) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { lazyTransform($0)?.dataValue ?? .invalid }, error: _error)
    }

    public func map<T>(to type: T.Type) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { _cmlConvert($0, to: T.dataValueType) }, error: _error)
    }

    public func dropMissing() -> MLUntypedColumn { _with(_values.filter { $0.isValid }) }

    public func fillMissing(with value: MLDataValue) -> MLUntypedColumn { _with(_values.map { $0.isValid ? $0 : value }) }

    public func dropDuplicates() -> MLUntypedColumn { _with(_cmlDistinct(_values).map { _values[$0] }) }

    public func prefix(_ maxLength: Int = 10) -> MLUntypedColumn { _with(Array(_values.prefix(Swift.max(0, maxLength)))) }

    public func suffix(_ maxLength: Int = 10) -> MLUntypedColumn { _with(Array(_values.suffix(Swift.max(0, maxLength)))) }

    public func sort(byIncreasingOrder: Bool = true) -> MLUntypedColumn {
        let s = _values.sorted(by: _cmlSortLess)
        if byIncreasingOrder { return _with(s) }
        let valid = s.filter { $0.isValid }
        return _with(valid.reversed() + s.filter { !$0.isValid })
    }

    public func copy() -> MLUntypedColumn { self }

    public func materialize() throws -> MLUntypedColumn {
        if let e = _error { throw e }
        return self
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public init(ints: MLUntypedColumn) { self.init(_values: ints._values, type: .int, error: ints._error) }
    public init(doubles: MLUntypedColumn) { self.init(_values: doubles._values, type: .double, error: doubles._error) }
    public init(strings: MLUntypedColumn) { self.init(_values: strings._values, type: .string, error: strings._error) }
    public init(sequences: MLUntypedColumn) { self.init(_values: sequences._values, type: .sequence, error: sequences._error) }
    public init(dictionaries: MLUntypedColumn) { self.init(_values: dictionaries._values, type: .dictionary, error: dictionaries._error) }
    public init(multiArrays: MLUntypedColumn) { self.init(_values: multiArrays._values, type: .multiArray, error: multiArrays._error) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public subscript(index: Int) -> MLDataValue {
        precondition(index >= 0 && index < _values.count, "MLUntypedColumn: índice \(index) fora da coluna (\(_values.count) valores)")
        return _values[index]
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public subscript(slice: Range<Int>) -> MLUntypedColumn {
        let r = slice.clamped(to: 0..<_values.count)
        return _with(Array(_values[r]))
    }

    public subscript<R>(slice: R) -> MLUntypedColumn where R: RangeExpression, R.Bound == Int {
        self[slice.relative(to: 0..<_values.count)]
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Array where Element == MLDataValue {
    public init(_ untypedColumn: MLUntypedColumn) {
        self = untypedColumn._values
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn {
    public func show() -> any MLStreamingVisualizable { _CMLPlot(column: _values, name: "") }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _values, displayStyle: .collection) }
}

internal func _cmlColumnDescription(_ type: String, _ values: [MLDataValue], _ error: (any Error)?) -> String {
    if let e = error { return "Invalid column: \(e)" }
    var s = "ValueType: \(type)\nValues: ["
    s += values.prefix(10).map { $0.isValid ? $0.debugDescription : "nil" }.joined(separator: ", ")
    if values.count > 10 { s += ", ... (\(values.count) values)" }
    return s + "]"
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLUntypedColumn: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String { _cmlColumnDescription(_type.description, _values, _error) }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLDataColumn

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLDataColumn<Element> where Element: MLDataValueConvertible {
    internal var _values: [MLDataValue]
    internal var _error: (any Error)?

    internal init(_values: [MLDataValue], error: (any Error)? = nil) {
        let t = Element.dataValueType
        self._values = _values.map { $0.isValid && $0.type != t ? _cmlConvert($0, to: t) : $0 }
        self._error = error
    }

    public var count: Int { _values.count }
    public var isEmpty: Bool { _values.isEmpty }
    public var error: (any Error)? { _error }
    public var isValid: Bool { _error == nil }

    public init<S>(_ source: S) where Element == S.Element, S: Sequence {
        self.init(_values: source.map { $0.dataValue })
    }

    public init(repeating repeatedValue: MLDataValue, count: Int) {
        let v = _cmlConvert(repeatedValue, to: Element.dataValueType)
        let bad = repeatedValue.isValid && !v.isValid
        self.init(_values: Array(repeating: v, count: Swift.max(0, count)),
                  error: bad ? MLCreateError.type(reason: "The value \(repeatedValue) can't be stored in a column of \(Element.self).") : nil)
    }

    public init(repeating repeatedValue: Element, count: Int) {
        self.init(_values: Array(repeating: repeatedValue.dataValue, count: Swift.max(0, count)))
    }

    public init() {
        self.init(_values: [])
    }

    public mutating func append(contentsOf newColumn: MLDataColumn<Element>) {
        if _error == nil { _error = newColumn._error }
        _values.append(contentsOf: newColumn._values)
    }

    internal func _with(_ v: [MLDataValue]) -> MLDataColumn<Element> { MLDataColumn(_values: v, error: _error) }
    internal var _untyped: MLUntypedColumn { MLUntypedColumn(_values: _values, type: Element.dataValueType, error: _error) }
}

@available(*, unavailable)
extension MLDataColumn: Sendable {}

internal func _cmlBool(_ u: MLUntypedColumn) -> MLDataColumn<Bool> { MLDataColumn<Bool>(_values: u._values, error: u._error) }

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn {
    public static func == (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped == b._untyped) }
    public static func != (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped != b._untyped) }
    public static func > (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped > b._untyped) }
    public static func < (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped < b._untyped) }
    public static func >= (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped >= b._untyped) }
    public static func <= (a: MLDataColumn<Element>, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a._untyped <= b._untyped) }
    public static func == (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped == b) }
    public static func != (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped != b) }
    public static func > (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped > b) }
    public static func < (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped < b) }
    public static func >= (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped >= b) }
    public static func <= (a: MLDataColumn<Element>, b: Element) -> MLDataColumn<Bool> { _cmlBool(a._untyped <= b) }
    public static func == (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a == b._untyped) }
    public static func != (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a != b._untyped) }
    public static func > (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a > b._untyped) }
    public static func < (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a < b._untyped) }
    public static func >= (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a >= b._untyped) }
    public static func <= (a: Element, b: MLDataColumn<Element>) -> MLDataColumn<Bool> { _cmlBool(a <= b._untyped) }
}

internal func _cmlTyped<T: MLDataValueConvertible>(_ a: MLDataColumn<T>, _ b: MLDataColumn<T>, _ op: _CMLOp) -> MLDataColumn<T> {
    let u = _cmlBinary(a._untyped, b._untyped) { _cmlArith($0, $1, op, intDivision: true) }
    return MLDataColumn<T>(_values: u._values, error: u._error)
}

internal func _cmlTyped<T: MLDataValueConvertible>(_ a: MLDataColumn<T>, _ v: MLDataValue, _ op: _CMLOp, left: Bool) -> MLDataColumn<T> {
    if let e = a._error { return MLDataColumn<T>(_values: [], error: e) }
    return MLDataColumn<T>(_values: a._values.map { left ? _cmlArith(v, $0, op, intDivision: true) : _cmlArith($0, v, op, intDivision: true) })
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Int {
    public static func + (a: MLDataColumn<Int>, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(a, b, .add) }
    public static func - (a: MLDataColumn<Int>, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(a, b, .sub) }
    public static func * (a: MLDataColumn<Int>, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(a, b, .mul) }
    public static func / (a: MLDataColumn<Int>, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(a, b, .div) }
    public static func + (a: Int, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(b, .int(a), .add, left: true) }
    public static func - (a: Int, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(b, .int(a), .sub, left: true) }
    public static func * (a: Int, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(b, .int(a), .mul, left: true) }
    public static func / (a: Int, b: MLDataColumn<Int>) -> MLDataColumn<Int> { _cmlTyped(b, .int(a), .div, left: true) }
    public static func + (a: MLDataColumn<Int>, b: Int) -> MLDataColumn<Int> { _cmlTyped(a, .int(b), .add, left: false) }
    public static func - (a: MLDataColumn<Int>, b: Int) -> MLDataColumn<Int> { _cmlTyped(a, .int(b), .sub, left: false) }
    public static func * (a: MLDataColumn<Int>, b: Int) -> MLDataColumn<Int> { _cmlTyped(a, .int(b), .mul, left: false) }
    public static func / (a: MLDataColumn<Int>, b: Int) -> MLDataColumn<Int> { _cmlTyped(a, .int(b), .div, left: false) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Double {
    public static func + (a: MLDataColumn<Double>, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(a, b, .add) }
    public static func - (a: MLDataColumn<Double>, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(a, b, .sub) }
    public static func * (a: MLDataColumn<Double>, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(a, b, .mul) }
    public static func / (a: MLDataColumn<Double>, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(a, b, .div) }
    public static func + (a: Double, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(b, .double(a), .add, left: true) }
    public static func - (a: Double, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(b, .double(a), .sub, left: true) }
    public static func * (a: Double, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(b, .double(a), .mul, left: true) }
    public static func / (a: Double, b: MLDataColumn<Double>) -> MLDataColumn<Double> { _cmlTyped(b, .double(a), .div, left: true) }
    public static func + (a: MLDataColumn<Double>, b: Double) -> MLDataColumn<Double> { _cmlTyped(a, .double(b), .add, left: false) }
    public static func - (a: MLDataColumn<Double>, b: Double) -> MLDataColumn<Double> { _cmlTyped(a, .double(b), .sub, left: false) }
    public static func * (a: MLDataColumn<Double>, b: Double) -> MLDataColumn<Double> { _cmlTyped(a, .double(b), .mul, left: false) }
    public static func / (a: MLDataColumn<Double>, b: Double) -> MLDataColumn<Double> { _cmlTyped(a, .double(b), .div, left: false) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Bool {
    public static func || (a: MLDataColumn<Bool>, b: MLDataColumn<Bool>) -> MLDataColumn<Bool> { _cmlBool(a._untyped || b._untyped) }
    public static func && (a: MLDataColumn<Bool>, b: MLDataColumn<Bool>) -> MLDataColumn<Bool> { _cmlBool(a._untyped && b._untyped) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn {
    public subscript(mask: MLUntypedColumn) -> MLDataColumn<Element> {
        let u = _untyped[mask]
        return MLDataColumn(_values: u._values, error: u._error)
    }

    public subscript(mask: MLDataColumn<Bool>) -> MLDataColumn<Element> {
        let u = _untyped[mask]
        return MLDataColumn(_values: u._values, error: u._error)
    }

    public func map<T>(_ lazyTransform: @escaping (Element) -> T?) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { v in Element(from: v).flatMap { lazyTransform($0)?.dataValue } ?? .invalid }, error: _error)
    }

    public func map<T>(_ lazyTransform: @escaping (Element) -> T) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { v in Element(from: v).map { lazyTransform($0).dataValue } ?? .invalid }, error: _error)
    }

    public func mapMissing<T>(_ lazyTransform: @escaping (Element?) -> T?) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { lazyTransform(Element(from: $0))?.dataValue ?? .invalid }, error: _error)
    }

    public func map<T>(to type: T.Type) -> MLDataColumn<T> where T: MLDataValueConvertible {
        MLDataColumn<T>(_values: _values.map { _cmlConvert($0, to: T.dataValueType) }, error: _error)
    }

    public func dropMissing() -> MLDataColumn<Element> { _with(_values.filter { $0.isValid }) }
    public func fillMissing(with value: Element) -> MLDataColumn<Element> { let v = value.dataValue; return _with(_values.map { $0.isValid ? $0 : v }) }
    public func dropDuplicates() -> MLDataColumn<Element> { _with(_cmlDistinct(_values).map { _values[$0] }) }
    public func prefix(_ maxLength: Int = 10) -> MLDataColumn<Element> { _with(Array(_values.prefix(Swift.max(0, maxLength)))) }
    public func suffix(_ maxLength: Int = 10) -> MLDataColumn<Element> { _with(Array(_values.suffix(Swift.max(0, maxLength)))) }

    public func sort(byIncreasingOrder: Bool = true) -> MLDataColumn<Element> {
        let u = _untyped.sort(byIncreasingOrder: byIncreasingOrder)
        return _with(u._values)
    }

    public func copy() -> MLDataColumn<Element> { self }

    public func materialize() throws -> MLDataColumn<Element> {
        if let e = _error { throw e }
        return self
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn {
    /// nil quando o valor falta
    public func element(at index: Int) -> Element? {
        guard index >= 0 && index < _values.count else { return nil }
        return Element(from: _values[index])
    }

    public subscript(index: Int) -> Element {
        precondition(index >= 0 && index < _values.count, "MLDataColumn: índice \(index) fora da coluna (\(_values.count) valores)")
        return Element(from: _values[index]) ?? Element()
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn {
    public subscript(slice: Range<Int>) -> MLDataColumn<Element> {
        _with(Array(_values[slice.clamped(to: 0..<_values.count)]))
    }

    public subscript<R>(slice: R) -> MLDataColumn<Element> where R: RangeExpression, R.Bound == Int {
        self[slice.relative(to: 0..<_values.count)]
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn {
    public func show() -> any MLStreamingVisualizable { _CMLPlot(column: _values, name: String(describing: Element.self)) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Array where Element: MLDataValueConvertible {
    /// os valores ausentes viram o valor padrão do tipo
    public init(_ column: MLDataColumn<Element>) {
        self = column._values.map { Element(from: $0) ?? Element() }
    }
}

internal func _cmlStats(_ v: [MLDataValue]) -> (n: Int, sum: Double, mean: Double, std: Double, min: Double, max: Double)? {
    var xs: [Double] = []
    for x in v { if let d = _cmlNumber(x) { xs.append(d) } }
    guard !xs.isEmpty else { return nil }
    let s = xs.reduce(0, +)
    let m = s / Double(xs.count)
    let va = xs.reduce(0) { $0 + ($1 - m) * ($1 - m) } / Double(xs.count)
    return (xs.count, s, m, va.squareRoot(), xs.min()!, xs.max()!)
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Int {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlConvert($0, to: .int) }, error: column._error)
    }

    public func sum() -> Int? {
        var s = 0, any = false
        for v in _values { if case .int(let i) = v { s &+= i; any = true } }
        return any ? s : nil
    }

    public func min() -> Int? { _values.compactMap { $0.intValue }.min() }
    public func max() -> Int? { _values.compactMap { $0.intValue }.max() }

    @available(macOS, introduced: 10.14, deprecated: 10.15, renamed: "stdev")
    @available(iOS, introduced: 15.0, deprecated: 16.0, renamed: "stdev")
    public func std() -> Double? { _cmlStats(_values)?.std }

    public func mean() -> Double? { _cmlStats(_values)?.mean }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Double {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlConvert($0, to: .double) }, error: column._error)
    }

    public func sum() -> Double? { _cmlStats(_values)?.sum }
    public func min() -> Double? { _cmlStats(_values)?.min }
    public func max() -> Double? { _cmlStats(_values)?.max }

    @available(macOS, introduced: 10.14, deprecated: 10.15, renamed: "stdev")
    @available(iOS, introduced: 15.0, deprecated: 16.0, renamed: "stdev")
    public func std() -> Double? { _cmlStats(_values)?.std }

    public func mean() -> Double? { _cmlStats(_values)?.mean }
}

@available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Int {
    /// desvio padrão da população (o std do Turi)
    public func stdev() -> Double? { _cmlStats(_values)?.std }
}

@available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == Double {
    public func stdev() -> Double? { _cmlStats(_values)?.std }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == String {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlConvert($0, to: .string) }, error: column._error)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == MLDataValue.SequenceType {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlConvert($0, to: .sequence) }, error: column._error)
    }
}

internal func _cmlSequenceOf(_ v: MLDataValue, _ t: MLDataValue.ValueType) -> MLDataValue {
    let s = _cmlConvert(v, to: .sequence)
    guard case .sequence(let q) = s else { return .invalid }
    var out: [MLDataValue] = []
    for e in q {
        let c = _cmlConvert(e, to: t)
        if !c.isValid && e.isValid { return .invalid }
        out.append(c)
    }
    return .sequence(MLDataValue.SequenceType(out))
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == [Int] {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlSequenceOf($0, .int) }, error: column._error)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == [Double] {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlSequenceOf($0, .double) }, error: column._error)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == [String] {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlSequenceOf($0, .string) }, error: column._error)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn where Element == MLDataValue.DictionaryType {
    public init<T>(column: MLDataColumn<T>) where T: MLDataValueConvertible {
        self.init(_values: column._values.map { _cmlConvert($0, to: .dictionary) }, error: column._error)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn: CustomReflectable {
    public var customMirror: Mirror {
        Mirror(self, unlabeledChildren: _values.map { Element(from: $0) as Any }, displayStyle: .collection)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataColumn: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String { _cmlColumnDescription(String(describing: Element.self), _values, _error) }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MultiArrayType e o MLMultiArray

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataValue.MultiArrayType {
    /// copia forma e valores (em Double) do MLMultiArray
    public init(_ contents: MLMultiArray) {
        let shape = contents.shape.map { ($0 as? NSNumber)?.intValue ?? 0 }
        let n = contents.count
        var vals: [Double] = []
        vals.reserveCapacity(n)
        for i in 0..<n { vals.append(contents[i].doubleValue) }
        self.init(_shape: shape, _values: vals)
    }

    /// um MLMultiArray de Double com a mesma forma (ordem de linha)
    public var mlMultiArray: MLMultiArray {
        let shape = _shape.map { NSNumber(value: $0) }._bridgeToObjectiveC()
        let m: MLMultiArray
        do {
            m = try MLMultiArray(shape: shape, dataType: .double)
        } catch {
            preconditionFailure("MLDataValue.MultiArrayType: o MLMultiArray de forma \(_shape) não pôde ser criado: \(error)")
        }
        for (i, v) in _values.enumerated() { m[i] = NSNumber(value: v) }
        return m
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Double {
    public static var mlMultiArrayDataType: MLMultiArrayDataType { .double }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Float {
    public static var mlMultiArrayDataType: MLMultiArrayDataType { .float32 }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension Int32 {
    public static var mlMultiArrayDataType: MLMultiArrayDataType { .int32 }
}

// MARK: - MLDataTable

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLDataTable {
    internal var _names: [String]
    internal var _columns: [MLUntypedColumn]
    internal var _error: (any Error)?
    internal var _rowCount: Int

    internal init(_names: [String], columns: [MLUntypedColumn], error: (any Error)? = nil) {
        self._names = _names
        self._columns = columns
        self._rowCount = columns.first?.count ?? 0
        var e = error
        if e == nil {
            for c in columns where c.count != _rowCount {
                e = MLCreateError.generic(reason: "The columns have different lengths.")
                break
            }
            if e == nil { e = columns.first { $0._error != nil }?._error }
        }
        self._error = e
    }

    internal init(_failure e: any Error) {
        self.init(_names: [], columns: [], error: e)
    }

    public var error: (any Error)? { _error }
    public var isValid: Bool { _error == nil }
    public var size: (rows: Int, columns: Int) { (_rowCount, _names.count) }

    public var columnTypes: [String: MLDataValue.ValueType] {
        var d: [String: MLDataValue.ValueType] = [:]
        for (n, c) in zip(_names, _columns) { d[n] = c._type }
        return d
    }

    public init() {
        self.init(_names: [], columns: [])
    }

    /// as colunas entram em ordem alfabética do nome
    public init(namedColumns: [String: MLUntypedColumn]) throws {
        let names = namedColumns.keys.sorted()
        let cols = names.map { namedColumns[$0]! }
        if let n = cols.first?.count, cols.contains(where: { $0.count != n }) {
            throw MLCreateError.generic(reason: "All the columns must have the same number of values.")
        }
        if let e = cols.first(where: { $0._error != nil })?._error { throw e }
        self.init(_names: names, columns: cols)
    }

    /// cada valor é uma coluna: um Array vira os valores da coluna; um valor sozinho, uma linha
    public init(dictionary: [String: any MLDataValueConvertible]) throws {
        var d: [String: MLUntypedColumn] = [:]
        for (k, v) in dictionary {
            let dv = v.dataValue
            if case .sequence(let s) = dv {
                d[k] = MLUntypedColumn(_values: Array(s))
            } else {
                d[k] = MLUntypedColumn(_values: [dv])
            }
        }
        try self.init(namedColumns: d)
    }

    internal func _index(_ name: String) -> Int? { _names.firstIndex(of: name) }

    internal func _missing(_ name: String) -> MLCreateError {
        MLCreateError.generic(reason: "Column '\(name)' not found in the table. Columns: \(_names.joined(separator: ", ")).")
    }

    public subscript(columnName: String) -> MLUntypedColumn {
        get {
            if let e = _error { return MLUntypedColumn(_failure: e) }
            guard let i = _index(columnName) else { return MLUntypedColumn(_failure: _missing(columnName)) }
            return _columns[i]
        }
        set(newValue) {
            addColumn(newValue, named: columnName)
        }
    }

    public subscript<Element>(columnName: String) -> MLDataColumn<Element> where Element: MLDataValueConvertible {
        get {
            let u = self[columnName]
            if let e = u._error { return MLDataColumn<Element>(_values: [], error: e) }
            return u.column(type: Element.self)
                ?? MLDataColumn<Element>(_values: [], error: MLCreateError.type(reason: "Column '\(columnName)' has type \(u._type), not \(Element.self)."))
        }
        set(newValue) {
            addColumn(newValue, named: columnName)
        }
    }

    public subscript<T>(columnName: String, columnType: T.Type) -> MLDataColumn<T>? where T: MLDataValueConvertible {
        guard _error == nil, let i = _index(columnName) else { return nil }
        return _columns[i].column(type: T.self)
    }

    public subscript<S>(columnNames: S) -> MLDataTable where S: Sequence, S.Element == String {
        if let e = _error { return MLDataTable(_failure: e) }
        var n: [String] = [], c: [MLUntypedColumn] = []
        for name in columnNames {
            guard let i = _index(name) else { return MLDataTable(_failure: _missing(name)) }
            if n.contains(name) { continue }
            n.append(name)
            c.append(_columns[i])
        }
        return MLDataTable(_names: n, columns: c)
    }

    internal func _rows(_ idx: [Int]) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        return MLDataTable(_names: _names, columns: _columns.map { c in c._with(idx.map { c._values[$0] }) })
    }

    public subscript(slice: Range<Int>) -> MLDataTable {
        _rows(Array(slice.clamped(to: 0..<_rowCount)))
    }

    public subscript<R>(slice: R) -> MLDataTable where R: RangeExpression, R.Bound == Int {
        self[slice.relative(to: 0..<_rowCount)]
    }

    public mutating func addColumn(_ newColumn: MLUntypedColumn, named: String) {
        if _error != nil { return }
        if let e = newColumn._error { _error = e; return }
        if !_names.isEmpty && newColumn.count != _rowCount {
            _error = MLCreateError.generic(reason: "The column '\(named)' has \(newColumn.count) values; the table has \(_rowCount) rows.")
            return
        }
        if let i = _index(named) {
            _columns[i] = newColumn
        } else {
            _names.append(named)
            _columns.append(newColumn)
        }
        _rowCount = newColumn.count
    }

    public mutating func addColumn<Element>(_ newColumn: MLDataColumn<Element>, named: String) where Element: MLDataValueConvertible {
        addColumn(newColumn._untyped, named: named)
    }

    public mutating func removeColumn(named: String) {
        guard let i = _index(named) else { return }
        _names.remove(at: i)
        _columns.remove(at: i)
        if _names.isEmpty { _rowCount = 0 }
    }

    public mutating func renameColumn(named: String, to: String) {
        guard let i = _index(named) else {
            if _error == nil { _error = _missing(named) }
            return
        }
        if named == to { return }
        if let j = _index(to) {
            _names.remove(at: j)
            _columns.remove(at: j)
            _names[j < i ? i - 1 : i] = to
        } else {
            _names[i] = to
        }
    }

    /// as tabelas precisam das mesmas colunas (na ordem de nomes desta)
    public mutating func append(contentsOf newTable: MLDataTable) {
        if _error != nil { return }
        if let e = newTable._error { _error = e; return }
        if _names.isEmpty { self = newTable; return }
        guard Set(_names) == Set(newTable._names) else {
            _error = MLCreateError.generic(reason: "The tables don't have the same columns.")
            return
        }
        for (k, n) in _names.enumerated() {
            _columns[k].append(contentsOf: newTable._columns[newTable._index(n)!])
            if let e = _columns[k]._error { _error = e; return }
        }
        _rowCount += newTable._rowCount
    }

    public func randomSample(by proportion: Double, seed: Int = 42) -> MLDataTable {
        var g = _CMLRandom(seed: seed)
        var idx: [Int] = []
        let p = Swift.min(Swift.max(proportion, 0), 1)
        for i in 0..<_rowCount where Double(g.next() >> 11) / Double(1 << 53) < p { idx.append(i) }
        return _rows(idx)
    }

    public func intersect<T>(_ values: T..., of columnNamed: String) -> MLDataTable where T: MLDataValueConvertible {
        _filterIn(Set(values.map { $0.dataValue }), columnNamed, keep: true)
    }

    public func exclude<T>(_ values: T..., of columnNamed: String) -> MLDataTable where T: MLDataValueConvertible {
        _filterIn(Set(values.map { $0.dataValue }), columnNamed, keep: false)
    }

    internal func _filterIn(_ set: Set<MLDataValue>, _ name: String, keep: Bool) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(name) else { return MLDataTable(_failure: _missing(name)) }
        let c = _columns[k]._values
        return _rows((0..<_rowCount).filter { set.contains(c[$0]) == keep })
    }

    public func join(with: MLDataTable, on columnsNamed: String..., type: MLDataTable.JoinType = .inner) -> MLDataTable {
        if let e = _error ?? with._error { return MLDataTable(_failure: e) }
        let keys = columnsNamed.isEmpty ? _names.filter { with._names.contains($0) } : columnsNamed
        for k in keys {
            if _index(k) == nil { return MLDataTable(_failure: _missing(k)) }
            if with._index(k) == nil { return MLDataTable(_failure: with._missing(k)) }
        }
        if keys.isEmpty { return MLDataTable(_failure: MLCreateError.generic(reason: "The tables have no column in common to join on.")) }
        let lk = keys.map { _columns[_index($0)!]._values }
        let rk = keys.map { with._columns[with._index($0)!]._values }
        var rmap: [[MLDataValue]: [Int]] = [:]
        for j in 0..<with._rowCount { rmap[rk.map { $0[j] }, default: []].append(j) }
        let rOther = with._names.filter { !keys.contains($0) }
        let lOther = _names.filter { !keys.contains($0) }
        var pairs: [(Int?, Int?)] = []
        var usedRight = Set<Int>()
        for i in 0..<_rowCount {
            let key = lk.map { $0[i] }
            if let js = rmap[key] {
                for j in js { pairs.append((i, j)); usedRight.insert(j) }
            } else if type == .left || type == .outer {
                pairs.append((i, nil))
            }
        }
        if type == .right || type == .outer {
            for j in 0..<with._rowCount where !usedRight.contains(j) { pairs.append((nil, j)) }
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (n, k) in keys.enumerated() {
            let lc = lk[n], rc = rk[n]
            let t = _columns[_index(k)!]._type
            names.append(k)
            cols.append(MLUntypedColumn(_values: pairs.map { p in p.0.map { lc[$0] } ?? rc[p.1!] }, type: t))
        }
        for n in lOther {
            let c = _columns[_index(n)!]
            names.append(n)
            cols.append(c._with(pairs.map { p in p.0.map { c._values[$0] } ?? .invalid }))
        }
        for n in rOther {
            let c = with._columns[with._index(n)!]
            var name = n
            while names.contains(name) { name += ".1" }
            names.append(name)
            cols.append(c._with(pairs.map { p in p.1.map { c._values[$0] } ?? .invalid }))
        }
        return MLDataTable(_names: names, columns: cols)
    }

    public enum JoinType: Sendable {
        case inner
        case outer
        case left
        case right
    }

    public subscript(mask: MLUntypedColumn) -> MLDataTable {
        if let e = _error ?? mask._error { return MLDataTable(_failure: e) }
        guard let idx = _cmlMaskIndices(mask._values, count: _rowCount) else {
            return MLDataTable(_failure: MLCreateError.generic(reason: "The mask has \(mask.count) values; the table has \(_rowCount) rows."))
        }
        return _rows(idx)
    }

    public subscript(mask: MLDataColumn<Bool>) -> MLDataTable {
        self[mask._untyped]
    }

    public func map<T>(_ lazyTransform: @escaping (MLDataTable.Row) -> T?) -> MLDataColumn<T> where T: MLDataValueConvertible {
        if let e = _error { return MLDataColumn<T>(_values: [], error: e) }
        return MLDataColumn<T>(_values: (0..<_rowCount).map { lazyTransform(_row($0))?.dataValue ?? .invalid })
    }

    public func map<T>(_ lazyTransform: @escaping (MLDataTable.Row) -> T) -> MLDataColumn<T> where T: MLDataValueConvertible {
        if let e = _error { return MLDataColumn<T>(_values: [], error: e) }
        return MLDataColumn<T>(_values: (0..<_rowCount).map { lazyTransform(_row($0)).dataValue })
    }

    /// tira as linhas com algum valor ausente
    public func dropMissing() -> MLDataTable {
        _rows((0..<_rowCount).filter { i in _columns.allSatisfy { $0._values[i].isValid } })
    }

    public func fillMissing(columnNamed: String, with value: MLDataValue) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(columnNamed) else { return MLDataTable(_failure: _missing(columnNamed)) }
        var t = self
        t._columns[k] = _columns[k].fillMissing(with: value)
        return t
    }

    public func dropDuplicates() -> MLDataTable {
        var seen = Set<[MLDataValue]>()
        return _rows((0..<_rowCount).filter { i in seen.insert(_columns.map { $0._values[i] }).inserted })
    }

    public func prefix(_ maxLength: Int = 10) -> MLDataTable { _rows(Array(0..<Swift.min(_rowCount, Swift.max(0, maxLength)))) }

    public func suffix(_ maxLength: Int = 10) -> MLDataTable {
        _rows(Array(Swift.max(0, _rowCount - Swift.max(0, maxLength))..<_rowCount))
    }

    /// ordenação estável; os ausentes ficam no fim
    public func sort(columnNamed: String, byIncreasingOrder: Bool = true) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(columnNamed) else { return MLDataTable(_failure: _missing(columnNamed)) }
        let c = _columns[k]._values
        let idx = (0..<_rowCount).sorted { a, b in
            let x = c[a], y = c[b]
            if !x.isValid || !y.isValid { return x.isValid && !y.isValid ? true : (!x.isValid && !y.isValid ? a < b : false) }
            if byIncreasingOrder ? _cmlSortLess(x, y) : _cmlSortLess(y, x) { return true }
            if byIncreasingOrder ? _cmlSortLess(y, x) : _cmlSortLess(x, y) { return false }
            return a < b
        }
        return _rows(idx)
    }

    /// uma linha por elemento da coluna de sequência (ou por par chave/valor do dicionário); a coluna vira `to`
    public func expand(columnNamed: String, to: String) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(columnNamed) else { return MLDataTable(_failure: _missing(columnNamed)) }
        let c = _columns[k]._values
        var src: [Int] = [], vals: [MLDataValue] = []
        for i in 0..<_rowCount {
            switch c[i] {
            case .sequence(let s):
                for e in s { src.append(i); vals.append(e) }
            case .dictionary(let d):
                for p in d { src.append(i); vals.append(.sequence([p.key, p.value])) }
            case .invalid:
                src.append(i); vals.append(.invalid)
            default:
                return MLDataTable(_failure: MLCreateError.type(reason: "Column '\(columnNamed)' must contain sequences or dictionaries."))
            }
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (j, n) in _names.enumerated() where j != k {
            names.append(n)
            cols.append(_columns[j]._with(src.map { _columns[j]._values[$0] }))
        }
        names.append(to)
        cols.append(MLUntypedColumn(_values: vals))
        return MLDataTable(_names: names, columns: cols)
    }

    /// o inverso do expand: junta numa sequência os valores da coluna das linhas com as outras colunas iguais
    public func condense(columnNamed: String, to: String) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(columnNamed) else { return MLDataTable(_failure: _missing(columnNamed)) }
        let others = (0..<_names.count).filter { $0 != k }
        var order: [[MLDataValue]] = []
        var groups: [[MLDataValue]: [MLDataValue]] = [:]
        for i in 0..<_rowCount {
            let key = others.map { _columns[$0]._values[i] }
            if groups[key] == nil { order.append(key) }
            let v = _columns[k]._values[i]
            groups[key, default: []].append(contentsOf: v.isValid ? [v] : [])
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (n, j) in others.enumerated() {
            names.append(_names[j])
            cols.append(_columns[j]._with(order.map { $0[n] }))
        }
        names.append(to)
        cols.append(MLUntypedColumn(_values: order.map { MLDataValue.sequence(MLDataValue.SequenceType(groups[$0]!)) }, type: .sequence))
        return MLDataTable(_names: names, columns: cols)
    }

    internal func _row(_ i: Int) -> MLDataTable.Row {
        Row(_names: _names, _values: _columns.map { $0._values[i] })
    }
}

@available(*, unavailable)
extension MLDataTable: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.JoinType: Equatable {}
@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.JoinType: Hashable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    public func show() -> any MLStreamingVisualizable { _CMLPlot(table: self) }
}

internal func _cmlCell(_ v: MLDataValue) -> String {
    let s = v.isValid ? v.description : ""
    return s.count > 24 ? String(s.prefix(21)) + "..." : s
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable: CustomStringConvertible, CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }

    /// as primeiras 10 linhas em colunas alinhadas
    public var description: String {
        if let e = _error { return "Invalid table: \(e)" }
        let shown = Swift.min(_rowCount, 10)
        var w = _names.map { $0.count }
        var cells: [[String]] = []
        for i in 0..<shown {
            let r = _columns.map { _cmlCell($0._values[i]) }
            for (k, s) in r.enumerated() { w[k] = Swift.max(w[k], s.count) }
            cells.append(r)
        }
        func line(_ r: [String]) -> String {
            zip(r, w).map { $0.0.padding(toLength: $0.1, withPad: " ", startingAt: 0) }.joined(separator: " | ")
        }
        var out = "Columns:\n" + zip(_names, _columns).map { "    \($0.0)\t\($0.1._type.description.lowercased())" }.joined(separator: "\n")
        out += "\nRows: \(_rowCount)\nData:\n"
        out += line(_names) + "\n" + w.map { String(repeating: "-", count: $0) }.joined(separator: "-+-")
        for r in cells { out += "\n" + line(r) }
        if _rowCount > shown { out += "\n[\(_rowCount) rows x \(_names.count) columns]" }
        return out
    }
}

// MARK: - nomes das colunas

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    public struct ColumnNames: RandomAccessCollection {
        internal var _names: [String]

        public var startIndex: Int { 0 }
        public var endIndex: Int { _names.count }
        public subscript(i: Int) -> String { _names[i] }

        public typealias Element = String
        public typealias Index = Int
        public typealias Indices = Range<Int>
        public typealias Iterator = IndexingIterator<MLDataTable.ColumnNames>
        public typealias SubSequence = Slice<MLDataTable.ColumnNames>
    }

    public var columnNames: MLDataTable.ColumnNames { ColumnNames(_names: _names) }
}

@available(*, unavailable)
extension MLDataTable.ColumnNames: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.ColumnNames: Equatable {
    public static func == (lhs: MLDataTable.ColumnNames, rhs: MLDataTable.ColumnNames) -> Bool { lhs._names == rhs._names }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.ColumnNames: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String { "[" + _names.map { "\"\($0)\"" }.joined(separator: ", ") + "]" }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - linhas

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    public var rows: MLDataTable.Rows { Rows(_table: self) }

    public struct Rows {
        internal var _table: MLDataTable
    }
}

@available(*, unavailable)
extension MLDataTable.Rows: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Rows: RandomAccessCollection {
    public typealias Element = MLDataTable.Row

    public subscript(index: Int) -> MLDataTable.Rows.Element {
        precondition(index >= 0 && index < _table._rowCount, "MLDataTable.Rows: linha \(index) fora da tabela")
        return _table._row(index)
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { _table._error == nil ? _table._rowCount : 0 }

    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<MLDataTable.Rows>
    public typealias SubSequence = Slice<MLDataTable.Rows>
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Rows: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String { _table.description }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    public struct Row {
        internal var _names: [String]
        internal var _values: [MLDataValue]

        public typealias Keys = MLDataTable.ColumnNames
        public typealias Key = MLDataTable.Row.Keys.Element
        public typealias Value = MLDataTable.Row.Values.Element

        public var keys: MLDataTable.Row.Keys { ColumnNames(_names: _names) }
        public var values: MLDataTable.Row.Values { Values(_values: _values) }

        public subscript(name: MLDataTable.Row.Key) -> MLDataTable.Row.Value? {
            guard let i = _names.firstIndex(of: name) else { return nil }
            return _values[i]
        }

        public subscript<T>(name: MLDataTable.Row.Key, type: T.Type) -> T? where T: MLDataValueConvertible {
            guard let v = self[name] else { return nil }
            return T(from: v)
        }
    }
}

@available(*, unavailable)
extension MLDataTable.Row: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row: Equatable {
    public static func == (lhs: MLDataTable.Row, rhs: MLDataTable.Row) -> Bool {
        lhs._names == rhs._names && lhs._values == rhs._values
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row: Collection {
    public typealias Element = (MLDataTable.Row.Key, MLDataTable.Row.Value)
    public typealias Index = Int

    public var count: Int { _names.count }
    public var isEmpty: Bool { _names.isEmpty }
    public var startIndex: Int { 0 }
    public var endIndex: Int { _names.count }

    public func index(after i: Int) -> Int { i + 1 }

    public func index(forKey key: MLDataTable.Row.Key) -> MLDataTable.Row.Index? { _names.firstIndex(of: key) }

    public subscript(position: Int) -> (MLDataTable.Row.Key, MLDataTable.Row.Value) { (_names[position], _values[position]) }

    public typealias Indices = DefaultIndices<MLDataTable.Row>
    public typealias Iterator = IndexingIterator<MLDataTable.Row>
    public typealias SubSequence = Slice<MLDataTable.Row>
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        "[" + zip(_names, _values).map { "\"\($0.0)\": \($0.1.isValid ? $0.1.debugDescription : "nil")" }.joined(separator: ", ") + "]"
    }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row {
    public struct Values: RandomAccessCollection {
        internal var _values: [MLDataValue]

        public var startIndex: Int { 0 }
        public var endIndex: Int { _values.count }
        public subscript(i: Int) -> MLDataValue { _values[i] }

        public typealias Element = MLDataValue
        public typealias Index = Int
        public typealias Indices = Range<Int>
        public typealias Iterator = IndexingIterator<MLDataTable.Row.Values>
        public typealias SubSequence = Slice<MLDataTable.Row.Values>
    }
}

@available(*, unavailable)
extension MLDataTable.Row.Values: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row.Values: Equatable {
    public static func == (lhs: MLDataTable.Row.Values, rhs: MLDataTable.Row.Values) -> Bool { lhs._values == rhs._values }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.Row.Values: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String { "[" + _values.map { $0.isValid ? $0.debugDescription : "nil" }.joined(separator: ", ") + "]" }
    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - agrupamento

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// uma linha por combinação dos valores das colunas de agrupamento (na ordem em que aparecem), com uma coluna por
    /// operação de cada agregador
    public func group<S>(columnsNamed: String..., aggregators: S) -> MLDataTable where S: Sequence, S.Element == MLDataTable.Aggregator {
        if let e = _error { return MLDataTable(_failure: e) }
        var keyIdx: [Int] = []
        for n in columnsNamed {
            guard let k = _index(n) else { return MLDataTable(_failure: _missing(n)) }
            keyIdx.append(k)
        }
        var order: [[MLDataValue]] = []
        var groups: [[MLDataValue]: [Int]] = [:]
        for i in 0..<_rowCount {
            let key = keyIdx.map { _columns[$0]._values[i] }
            if groups[key] == nil { order.append(key) }
            groups[key, default: []].append(i)
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (n, k) in keyIdx.enumerated() {
            names.append(_names[k])
            cols.append(_columns[k]._with(order.map { $0[n] }))
        }
        var g = _CMLRandom(seed: 1)
        for ag in aggregators {
            guard let src = _index(ag.columnName) else { return MLDataTable(_failure: _missing(ag.columnName)) }
            let c = _columns[src]._values
            for op in ag.operations {
                var out: [MLDataValue] = []
                for key in order {
                    let rows = groups[key]!
                    let vals = rows.map { c[$0] }
                    let st = _cmlStats(vals)
                    let allInt = vals.allSatisfy { !$0.isValid || $0.type == .int }
                    switch op {
                    case .min: out.append(st.map { allInt ? .int(Int($0.min)) : .double($0.min) } ?? .invalid)
                    case .max: out.append(st.map { allInt ? .int(Int($0.max)) : .double($0.max) } ?? .invalid)
                    case .sum: out.append(st.map { allInt ? .int(Int($0.sum)) : .double($0.sum) } ?? (allInt ? .int(0) : .double(0)))
                    case .mean: out.append(st.map { .double($0.mean) } ?? .invalid)
                    case .stdev: out.append(st.map { .double($0.std) } ?? .invalid)
                    case .variance: out.append(st.map { .double($0.std * $0.std) } ?? .invalid)
                    case .count: out.append(.int(rows.count))
                    case .distinctCount: out.append(.int(Set(vals.filter { $0.isValid }).count))
                    case .sequenceMerge: out.append(.sequence(MLDataValue.SequenceType(vals.filter { $0.isValid })))
                    case .randomlySelectOne:
                        let v = vals.filter { $0.isValid }
                        out.append(v.isEmpty ? .invalid : v[Int(g.next() % UInt64(v.count))])
                    case .dictionaryMerge(let valueColumn):
                        guard let vi = _index(valueColumn) else { return MLDataTable(_failure: _missing(valueColumn)) }
                        var pairs: [(MLDataValue, MLDataValue)] = []
                        var seen = Set<MLDataValue>()
                        for r in rows where c[r].isValid && seen.insert(c[r]).inserted { pairs.append((c[r], _columns[vi]._values[r])) }
                        out.append(.dictionary(MLDataValue.DictionaryType(uniqueKeysWithValues: pairs)))
                    case .argmin(let oc), .argmax(let oc):
                        guard let oi = _index(oc) else { return MLDataTable(_failure: _missing(oc)) }
                        var best: Int? = nil
                        for r in rows where c[r].isValid {
                            if let b = best {
                                let cmp = _cmlCompare(c[r], c[b]) ?? 0
                                if case .argmin = op { if cmp < 0 { best = r } } else if cmp > 0 { best = r }
                            } else {
                                best = r
                            }
                        }
                        out.append(best.map { _columns[oi]._values[$0] } ?? .invalid)
                    }
                }
                names.append(op._columnName(ag.columnName))
                cols.append(MLUntypedColumn(_values: out))
            }
        }
        return MLDataTable(_names: names, columns: cols)
    }

    public struct Aggregator: Sendable {
        public var operations: [MLDataTable.Aggregator.Operations]
        public var columnName: String

        public init(operations: MLDataTable.Aggregator.Operations..., of columnNamed: String) {
            self.operations = operations
            self.columnName = columnNamed
        }

        public enum Operations: Sendable {
            case min
            case max
            case sum
            case mean
            case stdev
            case count
            case distinctCount
            case variance
            case sequenceMerge
            case randomlySelectOne
            case dictionaryMerge(valueColumn: String)
            case argmin(outputColumn: String)
            case argmax(outputColumn: String)

            /// o nome da coluna de saída, como o Turi dá
            internal func _columnName(_ c: String) -> String {
                switch self {
                case .min: return "Min of \(c)"
                case .max: return "Max of \(c)"
                case .sum: return "Sum of \(c)"
                case .mean: return "Avg of \(c)"
                case .stdev: return "Stdv of \(c)"
                case .count: return "Count"
                case .distinctCount: return "Count Distinct of \(c)"
                case .variance: return "Var of \(c)"
                case .sequenceMerge: return "List of \(c)"
                case .randomlySelectOne: return "Select One of \(c)"
                case .dictionaryMerge(let v): return "Dict of \(c)_\(v)"
                case .argmin(let o): return "Argmin of \(c) for \(o)"
                case .argmax(let o): return "Argmax of \(c) for \(o)"
                }
            }
        }
    }
}

// MARK: - empacotar e desempacotar

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// junta as colunas numa coluna de sequência ou de dicionário (chave = nome da coluna); o ausente vira `filling`
    /// (com o padrão .invalid, no dicionário a chave fica de fora)
    public func pack(columnsNamed: String..., to: String, type: MLDataTable.PackType = .sequence,
                     filling: MLDataValue = MLDataValue.invalid) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        var idx: [Int] = []
        for n in columnsNamed {
            guard let k = _index(n) else { return MLDataTable(_failure: _missing(n)) }
            idx.append(k)
        }
        var out: [MLDataValue] = []
        for i in 0..<_rowCount {
            switch type {
            case .sequence:
                out.append(.sequence(MLDataValue.SequenceType(idx.map { let v = _columns[$0]._values[i]; return v.isValid ? v : filling })))
            case .dictionary:
                var pairs: [(MLDataValue, MLDataValue)] = []
                for k in idx {
                    let v = _columns[k]._values[i]
                    if v.isValid { pairs.append((.string(_names[k]), v)) } else if filling.isValid { pairs.append((.string(_names[k]), filling)) }
                }
                out.append(.dictionary(MLDataValue.DictionaryType(uniqueKeysWithValues: pairs)))
            }
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (j, n) in _names.enumerated() where !idx.contains(j) {
            names.append(n)
            cols.append(_columns[j])
        }
        names.append(to)
        cols.append(MLUntypedColumn(_values: out, type: type == .sequence ? .sequence : .dictionary))
        return MLDataTable(_names: names, columns: cols)
    }

    /// abre uma coluna de sequência (colunas "<nome>.0", "<nome>.1"...) ou de dicionário ("<nome>.<chave>")
    public func unpack(columnNamed: String, valueTypes: [MLDataValue.ValueType]? = nil, indexSubset: [Int]? = nil,
                       keySubset: [String]? = nil) -> MLDataTable {
        if let e = _error { return MLDataTable(_failure: e) }
        guard let k = _index(columnNamed) else { return MLDataTable(_failure: _missing(columnNamed)) }
        let c = _columns[k]._values
        var newNames: [String] = [], newCols: [[MLDataValue]] = []
        switch _columns[k]._type {
        case .sequence, .multiArray:
            var width = 0
            for v in c {
                if case .sequence(let s) = v { width = Swift.max(width, s.count) }
                if case .multiArray(let m) = v { width = Swift.max(width, m._values.count) }
            }
            let sel = indexSubset ?? Array(0..<width)
            for j in sel {
                newNames.append("\(columnNamed).\(j)")
                newCols.append(c.map { v in
                    switch v {
                    case .sequence(let s): return j >= 0 && j < s.count ? s[j] : .invalid
                    case .multiArray(let m): return j >= 0 && j < m._values.count ? .double(m._values[j]) : .invalid
                    default: return .invalid
                    }
                })
            }
        case .dictionary:
            var keys: [MLDataValue] = []
            var seen = Set<MLDataValue>()
            for v in c { if case .dictionary(let d) = v { for p in d where seen.insert(p.key).inserted { keys.append(p.key) } } }
            if let ks = keySubset { keys = ks.map { MLDataValue.string($0) } } else { keys.sort(by: _cmlSortLess) }
            for key in keys {
                newNames.append("\(columnNamed).\(key.stringValue ?? key.description)")
                newCols.append(c.map { $0.dictionaryValue?[key] ?? .invalid })
            }
        default:
            return MLDataTable(_failure: MLCreateError.type(reason: "Column '\(columnNamed)' must contain sequences or dictionaries to unpack."))
        }
        var names: [String] = [], cols: [MLUntypedColumn] = []
        for (j, n) in _names.enumerated() where j != k {
            names.append(n)
            cols.append(_columns[j])
        }
        for (j, n) in newNames.enumerated() {
            names.append(n)
            if let vt = valueTypes, j < vt.count {
                cols.append(MLUntypedColumn(_values: newCols[j], type: vt[j]))
            } else {
                cols.append(MLUntypedColumn(_values: newCols[j]))
            }
        }
        return MLDataTable(_names: names, columns: cols)
    }

    public enum PackType: Sendable {
        case sequence
        case dictionary
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.PackType: Equatable {}
@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable.PackType: Hashable {}

// MARK: - divisões

/// uma semente a partir do relógio
@available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
public func timestampSeed() -> Int {
    Int(truncatingIfNeeded: Int64(Date().timeIntervalSince1970 * 1_000_000))
}

internal struct _CMLSeeded: RandomNumberGenerator {
    var g: _CMLRandom
    mutating func next() -> UInt64 { g.next() }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// divide inteiros os grupos (sequências) de `sequenceIdentifierColumn`, ~`proportion` deles no primeiro
    public func randomSplitBySequence(proportion: Double, by sequenceIdentifierColumn: String, on column: String,
                                      seed: Int = 1) -> (MLDataTable, remaining: MLDataTable) {
        if let e = _error { return (MLDataTable(_failure: e), MLDataTable(_failure: e)) }
        guard let k = _index(sequenceIdentifierColumn) else {
            let e = _missing(sequenceIdentifierColumn)
            return (MLDataTable(_failure: e), MLDataTable(_failure: e))
        }
        if _index(column) == nil { let e = _missing(column); return (MLDataTable(_failure: e), MLDataTable(_failure: e)) }
        let ids = _columns[k]._values
        var g = _CMLRandom(seed: seed)
        var pick: [MLDataValue: Bool] = [:]
        var a: [Int] = [], b: [Int] = []
        for i in 0..<_rowCount {
            let id = ids[i]
            if pick[id] == nil { pick[id] = Double(g.next() >> 11) / Double(1 << 53) < proportion }
            if pick[id]! { a.append(i) } else { b.append(i) }
        }
        return (_rows(a), remaining: _rows(b))
    }

    public func randomSplit(by proportion: Double, seed: Int = 1) -> (MLDataTable, MLDataTable) {
        var g = _CMLRandom(seed: seed)
        var a: [Int] = [], b: [Int] = []
        for i in 0..<_rowCount {
            if Double(g.next() >> 11) / Double(1 << 53) < proportion { a.append(i) } else { b.append(i) }
        }
        return (_rows(a), _rows(b))
    }

    public func stratifiedSplit(proportions: [Double], on column: String, seed: Int = timestampSeed()) throws -> MLDataTable {
        var g = _CMLSeeded(g: _CMLRandom(seed: seed))
        return try stratifiedSplit(proportions: proportions, on: column, generator: &g)
    }

    /// acrescenta a coluna "split" (índice da parte) dividindo cada classe de `column` pelas proporções
    public func stratifiedSplit<RNG>(proportions: [Double], on column: String, generator: inout RNG) throws -> MLDataTable
        where RNG: RandomNumberGenerator {
        if let e = _error { throw e }
        guard let k = _index(column) else { throw _missing(column) }
        let parts = try _cmlNormalize(proportions)
        var groups: [MLDataValue: [Int]] = [:]
        var order: [MLDataValue] = []
        for i in 0..<_rowCount {
            let v = _columns[k]._values[i]
            if groups[v] == nil { order.append(v) }
            groups[v, default: []].append(i)
        }
        var split = Array(repeating: MLDataValue.int(0), count: _rowCount)
        for v in order {
            var rows = groups[v]!
            rows.shuffle(using: &generator)
            for (r, p) in _cmlAssign(rows.count, parts).enumerated() { split[rows[r]] = .int(p) }
        }
        var t = self
        t.addColumn(MLUntypedColumn(_values: split, type: .int), named: "split")
        return t
    }

    /// como stratifiedSplit, mas cada sequência (mesmo identificador) cai inteira numa parte
    public func stratifiedSplitBySequence<RNG>(proportions: [Double], by sequenceIdentifierColumn: String, on column: String,
                                               generator: inout RNG) throws -> MLDataTable where RNG: RandomNumberGenerator {
        if let e = _error { throw e }
        guard let s = _index(sequenceIdentifierColumn) else { throw _missing(sequenceIdentifierColumn) }
        guard let k = _index(column) else { throw _missing(column) }
        let parts = try _cmlNormalize(proportions)
        var seqLabel: [MLDataValue: MLDataValue] = [:]
        var byLabel: [MLDataValue: [MLDataValue]] = [:]
        var labelOrder: [MLDataValue] = []
        for i in 0..<_rowCount {
            let id = _columns[s]._values[i]
            if seqLabel[id] == nil {
                let l = _columns[k]._values[i]
                seqLabel[id] = l
                if byLabel[l] == nil { labelOrder.append(l) }
                byLabel[l, default: []].append(id)
            }
        }
        var partOf: [MLDataValue: Int] = [:]
        for l in labelOrder {
            var ids = byLabel[l]!
            ids.shuffle(using: &generator)
            for (r, p) in _cmlAssign(ids.count, parts).enumerated() { partOf[ids[r]] = p }
        }
        var t = self
        t.addColumn(MLUntypedColumn(_values: (0..<_rowCount).map { .int(partOf[_columns[s]._values[$0]] ?? 0) }, type: .int),
                    named: "split")
        return t
    }

    public func stratifiedSplitBySequence(proportions: [Double], by sequenceIdentifierColumn: String, on column: String,
                                          seed: Int = timestampSeed()) throws -> MLDataTable {
        var g = _CMLSeeded(g: _CMLRandom(seed: seed))
        return try stratifiedSplitBySequence(proportions: proportions, by: sequenceIdentifierColumn, on: column, generator: &g)
    }
}

internal func _cmlNormalize(_ p: [Double]) throws -> [Double] {
    guard !p.isEmpty, p.allSatisfy({ $0 >= 0 && $0.isFinite }) else {
        throw MLCreateError.generic(reason: "The proportions must be non-negative numbers.")
    }
    let s = p.reduce(0, +)
    guard s > 0 else { throw MLCreateError.generic(reason: "The proportions must not all be zero.") }
    return p.map { $0 / s }
}

/// parte de cada um dos n itens pela divisão acumulada das proporções
internal func _cmlAssign(_ n: Int, _ parts: [Double]) -> [Int] {
    var out: [Int] = []
    var acc = 0.0
    var bounds: [Int] = []
    for p in parts {
        acc += p
        bounds.append(Int((acc * Double(n)).rounded()))
    }
    var part = 0
    for i in 0..<n {
        while part < bounds.count - 1 && i >= bounds[part] { part += 1 }
        out.append(part)
    }
    return out
}

// MARK: - leitura e escrita

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// lê um CSV (ou texto com outro separador), um JSON (lista de objetos ou objeto de listas) ou um diretório
    /// gravado por write(to:)
    public init(contentsOf url: URL, options: MLDataTable.ParsingOptions = ParsingOptions()) throws {
        let path = url.path
        if FileManager.default.fileExists(atPath: url.appendingPathComponent(_cmlDirFile).path) {
            self = try _cmlReadDirectory(url)
            return
        }
        guard let data = FileManager.default.contents(atPath: path) else {
            throw MLCreateError.io(reason: "Can't read the file at \(path).")
        }
        if url.pathExtension.lowercased() == "json" {
            self = try _cmlReadJSON(data)
        } else {
            guard let text = String(data: data, encoding: .utf8) ?? String(data: data, encoding: .isoLatin1) else {
                throw MLCreateError.io(reason: "The file at \(path) isn't text.")
            }
            self = try _cmlReadCSV(text, options)
        }
        if let max = options.maxRows, max < _rowCount { self = self.prefix(max) }
    }

    public struct ParsingOptions: Sendable {
        public var containsHeader: Bool
        public var delimiter: String
        public var comment: String
        public var escape: String
        public var doubleQuote: Bool
        public var quote: String
        public var skipInitialSpaces: Bool
        public var missingValues: [String]
        public var lineTerminator: String
        public var selectColumns: [String]?
        public var maxRows: Int?
        public var skipRows: Int

        public init(containsHeader: Bool = true, delimiter: String = ",", comment: String = "", escape: String = "\\",
                    doubleQuote: Bool = true, quote: String = "\"", skipInitialSpaces: Bool = true,
                    missingValues: [String] = ["NA"], lineTerminator: String = "\n", selectColumns: [String]? = nil,
                    maxRows: Int? = nil, skipRows: Int = 0) {
            self.containsHeader = containsHeader
            self.delimiter = delimiter
            self.comment = comment
            self.escape = escape
            self.doubleQuote = doubleQuote
            self.quote = quote
            self.skipInitialSpaces = skipInitialSpaces
            self.missingValues = missingValues
            self.lineTerminator = lineTerminator
            self.selectColumns = selectColumns
            self.maxRows = maxRows
            self.skipRows = skipRows
        }
    }
}

/// separa o texto em registros e campos; o campo entre aspas guarda separadores e quebras de linha
internal func _cmlSplitCSV(_ text: String, _ o: MLDataTable.ParsingOptions) -> [[(String, Bool)]] {
    let delim = Array(o.delimiter.isEmpty ? "," : o.delimiter)
    let quote = o.quote.first
    let esc = o.escape.first
    let term = Array(o.lineTerminator.isEmpty ? "\n" : o.lineTerminator)
    let chars = Array(text)
    var rows: [[(String, Bool)]] = []
    var row: [(String, Bool)] = []
    var field = ""
    var quoted = false, inQuote = false, atStart = true
    var i = 0
    func matches(_ p: [Character], _ at: Int) -> Bool {
        guard at + p.count <= chars.count else { return false }
        for k in 0..<p.count where chars[at + k] != p[k] { return false }
        return true
    }
    func endField() {
        row.append((field, quoted))
        field = ""
        quoted = false
        atStart = true
    }
    while i < chars.count {
        let ch = chars[i]
        if inQuote {
            if let e = esc, ch == e, e != quote, i + 1 < chars.count {
                let n = chars[i + 1]
                field.append(n == "n" ? "\n" : (n == "t" ? "\t" : n))
                i += 2
                continue
            }
            if ch == quote {
                if o.doubleQuote && i + 1 < chars.count && chars[i + 1] == quote {
                    field.append(ch)
                    i += 2
                    continue
                }
                inQuote = false
                i += 1
                continue
            }
            field.append(ch)
            i += 1
            continue
        }
        if atStart && o.skipInitialSpaces && ch == " " && !delim.contains(" ") { i += 1; continue }
        if atStart, let q = quote, ch == q {
            inQuote = true
            quoted = true
            atStart = false
            i += 1
            continue
        }
        if matches(delim, i) { endField(); i += delim.count; continue }
        if matches(term, i) || (term == ["\n"] && ch == "\r\n") {
            endField()
            rows.append(row)
            row = []
            i += (ch == "\r\n" ? 1 : term.count)
            continue
        }
        if ch == "\r" && term == ["\n"] && i + 1 < chars.count && chars[i + 1] == "\n" { i += 1; continue }
        field.append(ch)
        atStart = false
        i += 1
    }
    if !field.isEmpty || quoted || !row.isEmpty { endField(); rows.append(row) }
    return rows
}

internal func _cmlReadCSV(_ text: String, _ o: MLDataTable.ParsingOptions) throws -> MLDataTable {
    var records = _cmlSplitCSV(text, o)
    if !o.comment.isEmpty {
        records = records.filter { r in !(r.first.map { !$0.1 && $0.0.hasPrefix(o.comment) } ?? false) }
    }
    records = records.filter { !($0.count == 1 && $0[0].0.isEmpty && !$0[0].1) }
    if o.skipRows > 0 { records = Array(records.dropFirst(o.skipRows)) }
    guard !records.isEmpty else { return MLDataTable() }
    var header: [String]
    if o.containsHeader {
        header = records.removeFirst().map { $0.0.trimmingCharacters(in: .whitespaces) }
    } else {
        header = (0..<(records.map { $0.count }.max() ?? 0)).map { "X\($0 + 1)" }
    }
    var seen: [String: Int] = [:]
    header = header.map { h in
        let n = seen[h, default: 0]
        seen[h] = n + 1
        return n == 0 ? h : "\(h).\(n)"
    }
    if let mx = o.maxRows, records.count > mx { records = Array(records.prefix(mx)) }
    let missing = Set(o.missingValues)
    var names: [String] = [], cols: [MLUntypedColumn] = []
    for (j, h) in header.enumerated() {
        if let sel = o.selectColumns, !sel.contains(h) { continue }
        let raw: [(String, Bool)?] = records.map { j < $0.count ? $0[j] : nil }
        var allInt = true, allNum = true, allList = true, anyValue = false
        for r in raw {
            guard let (s, q) = r, !(s.isEmpty && !q), !missing.contains(s) else { continue }
            anyValue = true
            if q { allInt = false; allNum = false }
            let t = s.trimmingCharacters(in: .whitespaces)
            if Int(t) == nil { allInt = false }
            if Double(t) == nil { allNum = false }
            if !((t.hasPrefix("[") && t.hasSuffix("]")) || (t.hasPrefix("{") && t.hasSuffix("}"))) || _cmlParseLiteral(t) == nil { allList = false }
        }
        var vals: [MLDataValue] = []
        vals.reserveCapacity(raw.count)
        for r in raw {
            guard let (s, q) = r, !(s.isEmpty && !q), !missing.contains(s) else { vals.append(.invalid); continue }
            let t = s.trimmingCharacters(in: .whitespaces)
            if anyValue && allInt { vals.append(.int(Int(t)!)) }
            else if anyValue && allNum { vals.append(.double(Double(t)!)) }
            else if anyValue && allList { vals.append(_cmlParseLiteral(t) ?? .invalid) }
            else { vals.append(.string(s)) }
        }
        names.append(h)
        cols.append(MLUntypedColumn(_values: vals))
    }
    if let sel = o.selectColumns {
        for s in sel where !names.contains(s) { throw MLCreateError.generic(reason: "Column '\(s)' not found in the file.") }
    }
    return MLDataTable(_names: names, columns: cols)
}

internal func _cmlReadJSON(_ data: Data) throws -> MLDataTable {
    guard let o = _CMLJSON.parse(String(decoding: data, as: UTF8.self)) else {
        throw MLCreateError.io(reason: "The file isn't valid JSON.")
    }
    if let rows = o.arrayValue {
        var names: [String] = []
        for r in rows {
            guard case .object(let fields) = r else { throw MLCreateError.type(reason: "The JSON list must contain objects.") }
            for (k, _) in fields where !names.contains(k) { names.append(k) }
        }
        return MLDataTable(_names: names, columns: names.map { n in MLUntypedColumn(_values: rows.map { r in r[n].map { _cmlFromJSON($0) } ?? .invalid }) })
    }
    if case .object(let cols) = o {
        var names: [String] = [], out: [MLUntypedColumn] = []
        for (k, v) in cols {
            guard let a = v.arrayValue else { throw MLCreateError.type(reason: "The JSON value of '\(k)' isn't a list.") }
            names.append(k)
            out.append(MLUntypedColumn(_values: a.map { _cmlFromJSON($0) }))
        }
        if let n = out.first?.count, out.contains(where: { $0.count != n }) {
            throw MLCreateError.generic(reason: "All the columns must have the same number of values.")
        }
        return MLDataTable(_names: names, columns: out)
    }
    throw MLCreateError.type(reason: "The JSON must be a list of objects or an object of lists.")
}

private let _cmlDirFile = "mos-mldatatable.json"

internal func _cmlReadDirectory(_ url: URL) throws -> MLDataTable {
    let f = url.appendingPathComponent(_cmlDirFile)
    guard let data = FileManager.default.contents(atPath: f.path),
          let o = _CMLJSON.parse(String(decoding: data, as: UTF8.self)),
          let cols = o["columns"]?.arrayValue else {
        throw MLCreateError.io(reason: "The directory \(url.path) doesn't contain a data table.")
    }
    var names: [String] = [], out: [MLUntypedColumn] = []
    for c in cols {
        let n = c["name"]?.stringValue ?? "X\(names.count + 1)"
        let t: MLDataValue.ValueType
        switch c["type"]?.stringValue ?? "" {
        case "int": t = .int
        case "double": t = .double
        case "string": t = .string
        case "sequence": t = .sequence
        case "dictionary": t = .dictionary
        case "multiArray": t = .multiArray
        default: t = .invalid
        }
        names.append(n)
        out.append(MLUntypedColumn(_values: (c["values"]?.arrayValue ?? []).map { _cmlFromTaggedJSON($0) }, type: t))
    }
    return MLDataTable(_names: names, columns: out)
}

internal func _cmlCSVField(_ v: MLDataValue) -> String {
    let s: String
    switch v {
    case .invalid: return ""
    case .string(let x): s = x
    case .sequence, .dictionary, .multiArray:
        s = _cmlToPlainJSON(v).serialized()
    default: s = v.description
    }
    if s.contains(",") || s.contains("\"") || s.contains("\n") || s.contains("\r") || s.hasPrefix(" ") {
        return "\"" + s.replacingOccurrences(of: "\"", with: "\"\"") + "\""
    }
    return s
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// grava a tabela num diretório (criado se não existir), no formato JSON do mOS
    public func write(to directoryURL: URL) throws {
        if let e = _error { throw e }
        let fm = FileManager.default
        do {
            try fm.createDirectory(at: directoryURL, withIntermediateDirectories: true, attributes: nil)
        } catch {
            throw MLCreateError.io(reason: "Can't create the directory \(directoryURL.path): \(error)")
        }
        var cols: [_CMLJSON] = []
        for (n, c) in zip(_names, _columns) {
            let t: String
            switch c._type {
            case .int: t = "int"
            case .double: t = "double"
            case .string: t = "string"
            case .sequence: t = "sequence"
            case .dictionary: t = "dictionary"
            case .multiArray: t = "multiArray"
            case .invalid: t = "invalid"
            }
            cols.append(.object([("name", .string(n)), ("type", .string(t)), ("values", .array(c._values.map { _cmlToTaggedJSON($0) }))]))
        }
        let doc = _CMLJSON.object([("format", .int(1)), ("rows", .int(_rowCount)), ("columns", .array(cols))])
        let data = Data(doc.serialized().utf8)
        guard fm.createFile(atPath: directoryURL.appendingPathComponent(_cmlDirFile).path, contents: data, attributes: nil) else {
            throw MLCreateError.io(reason: "Can't write to the directory \(directoryURL.path).")
        }
    }

    public func write(toDirectory path: String) throws {
        try write(to: URL(fileURLWithPath: path, isDirectory: true))
    }

    public func writeCSV(to fileURL: URL) throws {
        if let e = _error { throw e }
        var s = _names.map { _cmlCSVField(.string($0)) }.joined(separator: ",") + "\n"
        for i in 0..<_rowCount {
            s += _columns.map { _cmlCSVField($0._values[i]) }.joined(separator: ",") + "\n"
        }
        guard FileManager.default.createFile(atPath: fileURL.path, contents: s.data(using: .utf8), attributes: nil) else {
            throw MLCreateError.io(reason: "Can't write the file \(fileURL.path).")
        }
    }

    public func writeCSV(toFile path: String) throws {
        try writeCSV(to: URL(fileURLWithPath: path))
    }
}

// MARK: - ponte com o DataFrame (para os modelos)

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// Int, Double e String viram colunas do mesmo tipo; as compostas guardam o MLDataValue
    internal var _dataFrame: DataFrame {
        var df = DataFrame()
        for (n, c) in zip(_names, _columns) {
            switch c._type {
            case .int: df.append(column: Column<Int>(name: n, contents: c._values.map { $0.intValue }))
            case .double: df.append(column: Column<Double>(name: n, contents: c._values.map { _cmlNumber($0) }))
            case .string, .invalid: df.append(column: Column<String>(name: n, contents: c._values.map { $0.stringValue }))
            case .sequence: df.append(column: Column<MLDataValue.SequenceType>(name: n, contents: c._values.map { $0.sequenceValue }))
            case .dictionary: df.append(column: Column<MLDataValue.DictionaryType>(name: n, contents: c._values.map { $0.dictionaryValue }))
            case .multiArray: df.append(column: Column<MLDataValue.MultiArrayType>(name: n, contents: c._values.map { $0.multiArrayValue }))
            }
        }
        return df
    }

    internal init(_dataFrame df: DataFrame) {
        self.init(_names: df.columns.map { $0.name }, columns: df.columns.map { _cmlUntyped($0) })
    }
}

internal func _cmlValue(_ v: Any?) -> MLDataValue {
    switch v {
    case nil: return .invalid
    case let i as Int: return .int(i)
    case let b as Bool: return .int(b ? 1 : 0)
    case let d as Double: return .double(d)
    case let f as Float: return .double(Double(f))
    case let s as String: return .string(s)
    case let x as MLDataValue: return x
    case let x as any MLDataValueConvertible: return x.dataValue
    case let i as any BinaryInteger: return .int(Int(truncatingIfNeeded: i))
    case let f as any BinaryFloatingPoint: return .double(Double(f))
    default: return .string(String(describing: v!))
    }
}

internal func _cmlUntyped(_ c: AnyColumn) -> MLUntypedColumn {
    MLUntypedColumn(_values: c.map { _cmlValue($0) })
}

// MARK: - visualização

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public protocol MLVisualizable: CustomPlaygroundDisplayConvertible {
    var cgImage: CGImage? { get }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public protocol MLStreamingVisualizable: MLVisualizable {
    mutating func nextIteration()
    var hasFinishedStreaming: Bool { get }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public func show(_ x: MLUntypedColumn, _ y: MLUntypedColumn) -> any MLStreamingVisualizable {
    _CMLPlot(x: x._values, y: y._values)
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public func show<ElementX, ElementY>(_ x: MLDataColumn<ElementX>, _ y: MLDataColumn<ElementY>) -> any MLStreamingVisualizable
    where ElementX: MLDataValueConvertible, ElementY: MLDataValueConvertible {
    _CMLPlot(x: x._values, y: y._values)
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public func show(_ column: MLUntypedColumn) -> any MLStreamingVisualizable { column.show() }

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public func show<Element>(_ column: MLDataColumn<Element>) -> any MLStreamingVisualizable where Element: MLDataValueConvertible {
    column.show()
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public func show(_ table: MLDataTable) -> any MLStreamingVisualizable { table.show() }

@_silgen_name("CGColorSpaceCreateDeviceRGB")
private func _cmlCGColorSpaceCreateDeviceRGB() -> Unmanaged<CGColorSpace>

@_silgen_name("CGBitmapContextCreate")
private func _cmlCGBitmapContextCreate(_ data: UnsafeMutableRawPointer?, _ w: Int, _ h: Int, _ bpc: Int, _ bpr: Int,
                                       _ cs: CGColorSpace, _ info: UInt32) -> Unmanaged<CGContext>?

@_silgen_name("CGBitmapContextCreateImage")
private func _cmlCGBitmapContextCreateImage(_ c: CGContext) -> Unmanaged<CGImage>?

/// o gráfico do show(): histograma (números), barras de contagem (texto) ou dispersão (duas colunas), desenhado
/// pixel a pixel numa imagem RGBA de 480x320; uma tabela mostra a descrição em texto
internal struct _CMLPlot: MLStreamingVisualizable {
    var bars: [Double] = []
    var labels: [String] = []
    var points: [(Double, Double)] = []
    var text: String

    init(column v: [MLDataValue], name: String) {
        let nums = v.compactMap { _cmlNumber($0) }.filter { $0.isFinite }
        if !nums.isEmpty, nums.count == v.filter({ $0.isValid }).count {
            let lo = nums.min()!, hi = nums.max()!
            let k = Swift.max(1, Swift.min(20, Int(Double(nums.count).squareRoot().rounded(.up))))
            bars = Array(repeating: 0, count: k)
            for x in nums {
                let b = hi > lo ? Swift.min(k - 1, Int((x - lo) / (hi - lo) * Double(k))) : 0
                bars[b] += 1
            }
            text = "Histogram\(name.isEmpty ? "" : " of \(name)"): \(nums.count) values in [\(lo), \(hi)], \(k) bins"
        } else {
            var count: [MLDataValue: Int] = [:]
            for x in v where x.isValid { count[x, default: 0] += 1 }
            let top = count.sorted { $0.value > $1.value || ($0.value == $1.value && _cmlSortLess($0.key, $1.key)) }.prefix(20)
            bars = top.map { Double($0.value) }
            labels = top.map { $0.key.description }
            text = "Counts: " + zip(labels, bars).map { "\($0.0): \(Int($0.1))" }.joined(separator: ", ")
        }
    }

    init(x: [MLDataValue], y: [MLDataValue]) {
        for i in 0..<Swift.min(x.count, y.count) {
            if let a = _cmlNumber(x[i]), let b = _cmlNumber(y[i]), a.isFinite, b.isFinite { points.append((a, b)) }
        }
        text = "Scatter plot: \(points.count) points"
    }

    init(table: MLDataTable) {
        text = table.description
    }

    var hasFinishedStreaming: Bool { true }

    /// os dados já estão todos calculados: não há mais iterações
    mutating func nextIteration() {}

    var playgroundDescription: Any { cgImage.map { $0 as Any } ?? text }

    var cgImage: CGImage? {
        if bars.isEmpty && points.isEmpty { return nil }
        let w = 480, h = 320
        var px = [UInt8](repeating: 255, count: w * h * 4)
        func fill(_ x0: Int, _ y0: Int, _ x1: Int, _ y1: Int, _ r: UInt8, _ g: UInt8, _ b: UInt8) {
            for yy in Swift.max(0, y0)..<Swift.min(h, y1) {
                for xx in Swift.max(0, x0)..<Swift.min(w, x1) {
                    let o = (yy * w + xx) * 4
                    px[o] = r; px[o + 1] = g; px[o + 2] = b; px[o + 3] = 255
                }
            }
        }
        let m = 24
        fill(m, h - m, w - m, h - m + 1, 64, 64, 64)
        fill(m, m, m + 1, h - m, 64, 64, 64)
        if !bars.isEmpty {
            let top = Swift.max(bars.max() ?? 1, 1)
            let bw = Double(w - 2 * m) / Double(bars.count)
            for (i, b) in bars.enumerated() {
                let x0 = m + Int(Double(i) * bw) + 1, x1 = m + Int(Double(i + 1) * bw) - 1
                let bh = Int(b / top * Double(h - 2 * m))
                fill(x0, h - m - bh, Swift.max(x0 + 1, x1), h - m, 52, 120, 246)
            }
        } else {
            let xs = points.map { $0.0 }, ys = points.map { $0.1 }
            let x0 = xs.min()!, x1 = xs.max()!, y0 = ys.min()!, y1 = ys.max()!
            for (a, b) in points {
                let px0 = m + Int(x1 > x0 ? (a - x0) / (x1 - x0) * Double(w - 2 * m - 4) : Double(w - 2 * m) / 2)
                let py0 = h - m - 4 - Int(y1 > y0 ? (b - y0) / (y1 - y0) * Double(h - 2 * m - 4) : Double(h - 2 * m) / 2)
                fill(px0, py0, px0 + 4, py0 + 4, 52, 120, 246)
            }
        }
        let cs = _cmlCGColorSpaceCreateDeviceRGB().takeRetainedValue()
        return px.withUnsafeMutableBytes { buf -> CGImage? in
            // kCGImageAlphaPremultipliedLast | kCGBitmapByteOrderDefault
            guard let ctx = _cmlCGBitmapContextCreate(buf.baseAddress, w, h, 8, w * 4, cs, 1)?.takeRetainedValue() else { return nil }
            return _cmlCGBitmapContextCreateImage(ctx)?.takeRetainedValue()
        }
    }
}
