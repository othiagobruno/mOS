// mOS — overlay Swift do TabularData: leitura e escrita de JSON. A leitura aceita um vetor de objetos (uma linha
// por objeto, uma coluna por chave), infere os tipos (inteiro, booleano, double, texto, vetor, objeto; data quando
// pedida em `types`) e lança os JSONReadingError do SDK; a escrita gera o vetor de objetos, com chaves ordenadas e
// indentação opcionais. Analisador e gerador próprios (o Foundation do mOS não tem JSONSerialization).
// Assinaturas do TabularData.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - valor JSON

internal indirect enum _TDJSON {
    case null
    case bool(Bool)
    case int(Int)
    case double(Double)
    case string(String)
    case array([_TDJSON])
    case object([(String, _TDJSON)])

    var jsonType: JSONType? {
        switch self {
        case .null: return nil
        case .bool: return .boolean
        case .int: return .integer
        case .double: return .double
        case .string: return .string
        case .array: return .array
        case .object: return .object
        }
    }

    /// o valor em Swift: Bool, Int, Double, String, [Any?], [String: Any?]
    var swiftValue: Any? {
        switch self {
        case .null: return nil
        case .bool(let b): return b
        case .int(let i): return i
        case .double(let d): return d
        case .string(let s): return s
        case .array(let a): return a.map { $0.swiftValue }
        case .object(let o):
            var d: [String: Any?] = [:]
            for (k, v) in o { d[k] = .some(v.swiftValue) }
            return d
        }
    }
}

internal struct _TDJSONParser {
    let b: [UInt8]
    var i = 0

    init(_ data: Data) { b = [UInt8](data) }

    mutating func ws() {
        while i < b.count && (b[i] == 0x20 || b[i] == 0x09 || b[i] == 0x0A || b[i] == 0x0D) { i += 1 }
    }

    mutating func parseDocument() throws -> _TDJSON {
        if b.count >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF { i = 3 }
        let v = try value()
        ws()
        guard i == b.count else { throw JSONReadingError.unsupportedStructure }
        return v
    }

    mutating func value() throws -> _TDJSON {
        ws()
        guard i < b.count else { throw JSONReadingError.unsupportedStructure }
        switch b[i] {
        case UInt8(ascii: "{"):
            i += 1
            var out: [(String, _TDJSON)] = []
            ws()
            if i < b.count && b[i] == UInt8(ascii: "}") {
                i += 1
                return .object(out)
            }
            while true {
                ws()
                guard i < b.count, b[i] == UInt8(ascii: "\"") else { throw JSONReadingError.unsupportedStructure }
                let k = try string()
                ws()
                guard i < b.count, b[i] == UInt8(ascii: ":") else { throw JSONReadingError.unsupportedStructure }
                i += 1
                out.append((k, try value()))
                ws()
                guard i < b.count else { throw JSONReadingError.unsupportedStructure }
                if b[i] == UInt8(ascii: ",") {
                    i += 1
                    continue
                }
                if b[i] == UInt8(ascii: "}") {
                    i += 1
                    return .object(out)
                }
                throw JSONReadingError.unsupportedStructure
            }
        case UInt8(ascii: "["):
            i += 1
            var out: [_TDJSON] = []
            ws()
            if i < b.count && b[i] == UInt8(ascii: "]") {
                i += 1
                return .array(out)
            }
            while true {
                out.append(try value())
                ws()
                guard i < b.count else { throw JSONReadingError.unsupportedStructure }
                if b[i] == UInt8(ascii: ",") {
                    i += 1
                    continue
                }
                if b[i] == UInt8(ascii: "]") {
                    i += 1
                    return .array(out)
                }
                throw JSONReadingError.unsupportedStructure
            }
        case UInt8(ascii: "\""):
            return .string(try string())
        case UInt8(ascii: "t"):
            try literal("true")
            return .bool(true)
        case UInt8(ascii: "f"):
            try literal("false")
            return .bool(false)
        case UInt8(ascii: "n"):
            try literal("null")
            return .null
        default:
            return try number()
        }
    }

    mutating func literal(_ s: String) throws {
        let u = Array(s.utf8)
        guard i + u.count <= b.count, Array(b[i..<(i + u.count)]) == u else { throw JSONReadingError.unsupportedStructure }
        i += u.count
    }

    mutating func number() throws -> _TDJSON {
        let start = i
        var isInt = true
        if i < b.count && b[i] == UInt8(ascii: "-") { i += 1 }
        while i < b.count {
            let c = b[i]
            if c >= 0x30 && c <= 0x39 {
                i += 1
            } else if c == UInt8(ascii: ".") || c == UInt8(ascii: "e") || c == UInt8(ascii: "E")
                        || c == UInt8(ascii: "+") || c == UInt8(ascii: "-") {
                isInt = false
                i += 1
            } else {
                break
            }
        }
        let s = String(decoding: b[start..<i], as: UTF8.self)
        if s.isEmpty || s == "-" { throw JSONReadingError.unsupportedStructure }
        if isInt, let v = Int(s) { return .int(v) }
        guard let d = Double(s) else { throw JSONReadingError.unsupportedStructure }
        return .double(d)
    }

    mutating func hex4() throws -> UInt32 {
        guard i + 4 <= b.count else { throw JSONReadingError.unsupportedStructure }
        guard let v = UInt32(String(decoding: b[i..<(i + 4)], as: UTF8.self), radix: 16) else {
            throw JSONReadingError.unsupportedStructure
        }
        i += 4
        return v
    }

    mutating func string() throws -> String {
        i += 1
        var out: [UInt8] = []
        while i < b.count {
            let c = b[i]
            if c == UInt8(ascii: "\"") {
                i += 1
                return String(decoding: out, as: UTF8.self)
            }
            if c == UInt8(ascii: "\\") {
                i += 1
                guard i < b.count else { break }
                let e = b[i]
                i += 1
                switch e {
                case UInt8(ascii: "n"): out.append(0x0A)
                case UInt8(ascii: "t"): out.append(0x09)
                case UInt8(ascii: "r"): out.append(0x0D)
                case UInt8(ascii: "b"): out.append(0x08)
                case UInt8(ascii: "f"): out.append(0x0C)
                case UInt8(ascii: "u"):
                    var cp = try hex4()
                    if cp >= 0xD800 && cp < 0xDC00, i + 1 < b.count, b[i] == UInt8(ascii: "\\"), b[i + 1] == UInt8(ascii: "u") {
                        i += 2
                        let lo = try hex4()
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00)
                    }
                    let scalar = Unicode.Scalar(cp) ?? "\u{FFFD}"
                    out.append(contentsOf: Array(String(Character(scalar)).utf8))
                default: out.append(e)
                }
                continue
            }
            out.append(c)
            i += 1
        }
        throw JSONReadingError.unsupportedStructure
    }
}

// MARK: - leitura

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdJSONColumn(_ name: String, _ cells: [_TDJSON], _ requested: JSONType?, _ o: JSONReadingOptions) throws -> AnyColumn {
    // tipo: o pedido, senão o dos valores (inteiros com doubles viram double)
    var t = requested
    if t == nil {
        for v in cells {
            guard let vt = v.jsonType else { continue }
            if t == nil {
                t = vt
            } else if t != vt {
                if (t == .integer && vt == .double) || (t == .double && vt == .integer) {
                    t = .double
                } else {
                    throw JSONReadingError.incompatibleValues(column: name)
                }
            }
        }
    }
    func wrong(_ k: Int, _ v: _TDJSON, _ type: JSONType) -> JSONReadingError {
        .wrongType(row: k, column: name, expectedType: type, value: String(describing: v.swiftValue.map { $0 } ?? "null"))
    }
    switch t ?? .string {
    case .integer:
        var c = Column<Int>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as Int?)
            case .int(let x): c.append(x)
            default: throw wrong(k, v, .integer)
            }
        }
        return c.eraseToAnyColumn()
    case .boolean:
        var c = Column<Bool>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as Bool?)
            case .bool(let x): c.append(x)
            default: throw wrong(k, v, .boolean)
            }
        }
        return c.eraseToAnyColumn()
    case .double:
        var c = Column<Double>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as Double?)
            case .int(let x): c.append(Double(x))
            case .double(let x): c.append(x)
            default: throw wrong(k, v, .double)
            }
        }
        return c.eraseToAnyColumn()
    case .date:
        var c = Column<Date>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as Date?)
            case .string(let s):
                guard let d = _tdParseDate(s, o.dateParsers) else {
                    throw JSONReadingError.failedToParse(row: k, column: name, type: .date, contents: s)
                }
                c.append(d)
            default: throw wrong(k, v, .date)
            }
        }
        return c.eraseToAnyColumn()
    case .string:
        var c = Column<String>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as String?)
            case .string(let x): c.append(x)
            default: throw wrong(k, v, .string)
            }
        }
        return c.eraseToAnyColumn()
    case .array:
        var c = Column<[Any?]>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as [Any?]?)
            case .array: c.append(v.swiftValue as? [Any?])
            default: throw wrong(k, v, .array)
            }
        }
        return c.eraseToAnyColumn()
    case .object:
        var c = Column<[String: Any?]>(name: name, capacity: cells.count)
        for (k, v) in cells.enumerated() {
            switch v {
            case .null: c.append(nil as [String: Any?]?)
            case .object: c.append(v.swiftValue as? [String: Any?])
            default: throw wrong(k, v, .object)
            }
        }
        return c.eraseToAnyColumn()
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
internal func _tdReadJSON(_ data: Data, columns: [String]?, types: [String: JSONType], options o: JSONReadingOptions) throws -> DataFrame {
    var p = _TDJSONParser(data)
    guard case .array(let items) = try p.parseDocument() else { throw JSONReadingError.unsupportedStructure }
    var order: [String] = []
    var seen = Set<String>()
    var objects: [[String: _TDJSON]] = []
    for it in items {
        guard case .object(let pairs) = it else { throw JSONReadingError.unsupportedStructure }
        var d: [String: _TDJSON] = [:]
        for (k, v) in pairs {
            d[k] = v
            if seen.insert(k).inserted { order.append(k) }
        }
        objects.append(d)
    }
    let names = columns ?? order
    var out = DataFrame()
    for n in names {
        let cells = objects.map { $0[n] ?? .null }
        out.append(column: try _tdJSONColumn(n, cells, types[n], o))
    }
    return out
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension DataFrame {
    public init(contentsOfJSONFile url: URL, columns: [String]? = nil, types: [String: JSONType] = [:],
                options: JSONReadingOptions = .init()) throws {
        let data = try Data(contentsOf: url)
        self = try _tdReadJSON(data, columns: columns, types: types, options: options)
    }

    public init(jsonData data: Data, columns: [String]? = nil, types: [String: JSONType] = [:],
                options: JSONReadingOptions = .init()) throws {
        self = try _tdReadJSON(data, columns: columns, types: types, options: options)
    }
}

// MARK: - escrita

internal func _tdJSONEscape(_ s: String) -> String {
    var out = "\""
    for u in s.unicodeScalars {
        switch u {
        case "\"": out += "\\\""
        case "\\": out += "\\\\"
        case "\n": out += "\\n"
        case "\r": out += "\\r"
        case "\t": out += "\\t"
        default:
            if u.value < 0x20 {
                let h = String(u.value, radix: 16)
                out += "\\u" + String(repeating: "0", count: 4 - h.count) + h
            } else {
                out.unicodeScalars.append(u)
            }
        }
    }
    return out + "\""
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
internal func _tdJSONValue(_ v: Any?, _ o: JSONWritingOptions, _ indent: Int) -> String {
    guard let v = _tdFlatten(v) else { return "null" }
    switch v {
    case let b as Bool: return b ? "true" : "false"
    case let s as String: return _tdJSONEscape(s)
    case let d as Date: return _tdJSONEscape(o.dateFormatter(d))
    case let d as Data: return _tdJSONEscape(d.base64EncodedString())
    case let d as Double: return d.isFinite ? "\(d)" : "null"
    case let f as Float: return f.isFinite ? "\(f)" : "null"
    case let i as any BinaryInteger: return "\(i)"
    case let f as any BinaryFloatingPoint: return "\(f)"
    case let a as [Any?]:
        let items = a.map { _tdJSONValue($0, o, indent + 1) }
        return _tdJSONJoin(items, open: "[", close: "]", o, indent)
    case let d as [String: Any?]:
        let keys = o.sortKeys ? d.keys.sorted() : Array(d.keys)
        let items = keys.map { _tdJSONEscape($0) + (o.prettyPrint ? " : " : ":") + _tdJSONValue(d[$0] ?? nil, o, indent + 1) }
        return _tdJSONJoin(items, open: "{", close: "}", o, indent)
    default: return _tdJSONEscape(String(describing: v))
    }
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
internal func _tdJSONJoin(_ items: [String], open: String, close: String, _ o: JSONWritingOptions, _ indent: Int) -> String {
    if items.isEmpty { return open + close }
    if !o.prettyPrint { return open + items.joined(separator: ",") + close }
    let pad = String(repeating: "  ", count: indent + 1)
    let end = String(repeating: "  ", count: indent)
    return open + "\n" + items.map { pad + $0 }.joined(separator: ",\n") + "\n" + end + close
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
extension DataFrameProtocol {
    public func writeJSON(to url: URL, options: JSONWritingOptions = .init()) throws {
        try jsonRepresentation(options: options).write(to: url)
    }

    public func jsonRepresentation(options: JSONWritingOptions = .init()) throws -> Data {
        let b = base
        var cols = b._columns
        if options.sortKeys { cols.sort { $0.name < $1.name } }
        var rows: [String] = []
        for i in _tdRowIndices {
            let items = cols.map { _tdJSONEscape($0.name) + (options.prettyPrint ? " : " : ":") + _tdJSONValue($0[i], options, 1) }
            rows.append(_tdJSONJoin(items, open: "{", close: "}", options, 1))
        }
        return Data(_tdJSONJoin(rows, open: "[", close: "]", options, 0).utf8)
    }
}
