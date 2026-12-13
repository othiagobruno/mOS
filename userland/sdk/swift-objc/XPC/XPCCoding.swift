// mOS — Codable <-> objetos XPC para as mensagens de XPCSession/XPCListener (XPCSession.swift). Implementação própria:
// o Encodable vira uma árvore (_XPCValue) e a árvore vira xpc_dictionary/xpc_array/escalares pela API C do libSystem;
// a decodificação faz o caminho inverso.
//
// Mapeamento: Bool -> bool; Int, Int8...Int64 -> int64; UInt, UInt8...UInt64 -> uint64; Float/Double -> double;
// String -> string; nil -> null; contêiner com chaves -> dictionary; sem chaves -> array; xpc_data recebido -> array de
// uint64 (um por byte). Na decodificação os inteiros aceitam int64, uint64 ou double exato no intervalo do tipo.
// Mensagem: um valor de topo com chaves é o dicionário da mensagem; os outros vão na chave "root".

import Darwin

// MARK: - API C (xpc.c)

@_silgen_name("xpc_dictionary_create_empty") internal func _xpc_dictionary_create_empty() -> _XO
@_silgen_name("xpc_dictionary_set_value") internal func _xpc_dictionary_set_value(_ d: _XO, _ k: UnsafePointer<CChar>, _ v: _XO?)
@_silgen_name("xpc_dictionary_get_value") internal func _xpc_dictionary_get_value(_ d: _XO, _ k: UnsafePointer<CChar>) -> _XO?
@_silgen_name("xpc_dictionary_apply")
internal func _xpc_dictionary_apply(_ d: _XO, _ b: @convention(block) (UnsafePointer<CChar>, _XO) -> Bool) -> Bool
@_silgen_name("xpc_array_create_empty") internal func _xpc_array_create_empty() -> _XO
@_silgen_name("xpc_array_append_value") internal func _xpc_array_append_value(_ a: _XO, _ v: _XO)
@_silgen_name("xpc_array_get_count") internal func _xpc_array_get_count(_ a: _XO) -> Int
@_silgen_name("xpc_array_get_value") internal func _xpc_array_get_value(_ a: _XO, _ i: Int) -> _XO?
@_silgen_name("xpc_null_create") internal func _xpc_null_create() -> _XO
@_silgen_name("xpc_bool_create") internal func _xpc_bool_create(_ v: Bool) -> _XO
@_silgen_name("xpc_bool_get_value") internal func _xpc_bool_get_value(_ o: _XO) -> Bool
@_silgen_name("xpc_int64_create") internal func _xpc_int64_create(_ v: Int64) -> _XO
@_silgen_name("xpc_int64_get_value") internal func _xpc_int64_get_value(_ o: _XO) -> Int64
@_silgen_name("xpc_uint64_create") internal func _xpc_uint64_create(_ v: UInt64) -> _XO
@_silgen_name("xpc_uint64_get_value") internal func _xpc_uint64_get_value(_ o: _XO) -> UInt64
@_silgen_name("xpc_double_create") internal func _xpc_double_create(_ v: Double) -> _XO
@_silgen_name("xpc_double_get_value") internal func _xpc_double_get_value(_ o: _XO) -> Double
@_silgen_name("xpc_string_create") internal func _xpc_string_create(_ s: UnsafePointer<CChar>) -> _XO?
@_silgen_name("xpc_string_get_string_ptr") internal func _xpc_string_get_string_ptr(_ o: _XO) -> UnsafePointer<CChar>?
@_silgen_name("xpc_data_get_bytes_ptr") internal func _xpc_data_get_bytes_ptr(_ o: _XO) -> UnsafeRawPointer?
@_silgen_name("xpc_data_get_length") internal func _xpc_data_get_length(_ o: _XO) -> Int

// MARK: - árvore

internal final class _XPCArray { var items: [_XPCValue] = [] }
internal final class _XPCDict {
    var keys: [String] = []
    var vals: [String: _XPCValue] = [:]
    func set(_ k: String, _ v: _XPCValue) {
        if vals.updateValue(v, forKey: k) == nil { keys.append(k) }
    }
}

internal enum _XPCValue {
    case null
    case bool(Bool)
    case int(Int64)
    case uint(UInt64)
    case double(Double)
    case string(String)
    case array(_XPCArray)
    case dict(_XPCDict)
    /// superEncoder(): o valor sai do codificador filho quando a árvore vira XPC
    case encoder(_XPCEncoderImpl)

    var resolved: _XPCValue {
        if case .encoder(let e) = self { return e.value?.resolved ?? .dict(_XPCDict()) }
        return self
    }

    /// objeto XPC +1
    func _makeXPC() -> _XO? {
        switch resolved {
        case .null: return _xpc_null_create()
        case .bool(let b): return _xpc_bool_create(b)
        case .int(let i): return _xpc_int64_create(i)
        case .uint(let u): return _xpc_uint64_create(u)
        case .double(let d): return _xpc_double_create(d)
        case .string(let s): return s.withCString { _xpc_string_create($0) }
        case .array(let a):
            let o = _xpc_array_create_empty()
            for v in a.items {
                if let x = v._makeXPC() { _xpc_array_append_value(o, x); _xpc_release(x) }
            }
            return o
        case .dict(let d):
            let o = _xpc_dictionary_create_empty()
            _XPCValue._fill(o, d)
            return o
        case .encoder: return nil
        }
    }

    static func _fill(_ o: _XO, _ d: _XPCDict) {
        for k in d.keys {
            guard let x = d.vals[k]?._makeXPC() else { continue }
            k.withCString { _xpc_dictionary_set_value(o, $0, x) }
            _xpc_release(x)
        }
    }

    /// os xpc_type_t do libSystem, lidos uma vez (cada XPC_TYPE_* faz um dlsym)
    static let _types = (dict: XPC_TYPE_DICTIONARY, array: XPC_TYPE_ARRAY, bool: XPC_TYPE_BOOL, int: XPC_TYPE_INT64,
                         uint: XPC_TYPE_UINT64, double: XPC_TYPE_DOUBLE, string: XPC_TYPE_STRING, data: XPC_TYPE_DATA)

    static func from(_ o: _XO) -> _XPCValue {
        let t = _mos_xpc_get_type(o)
        let T = _types
        if t == T.dict {
            let d = _XPCDict()
            _ = _xpc_dictionary_apply(o) { k, v in
                d.set(String(cString: k), _XPCValue.from(v))
                return true
            }
            return .dict(d)
        }
        if t == T.array {
            let a = _XPCArray()
            for i in 0..<_xpc_array_get_count(o) {
                if let v = _xpc_array_get_value(o, i) { a.items.append(from(v)) }
            }
            return .array(a)
        }
        if t == T.bool { return .bool(_xpc_bool_get_value(o)) }
        if t == T.int { return .int(_xpc_int64_get_value(o)) }
        if t == T.uint { return .uint(_xpc_uint64_get_value(o)) }
        if t == T.double { return .double(_xpc_double_get_value(o)) }
        if t == T.string { return .string(_xpc_string_get_string_ptr(o).map { String(cString: $0) } ?? "") }
        if t == T.data {
            let a = _XPCArray()
            if let p = _xpc_data_get_bytes_ptr(o) {
                let n = _xpc_data_get_length(o)
                for i in 0..<n { a.items.append(.uint(UInt64(p.load(fromByteOffset: i, as: UInt8.self)))) }
            }
            return .array(a)
        }
        return .null
    }
}

internal struct _XPCKey: CodingKey {
    var stringValue: String
    var intValue: Int?
    init(stringValue: String) { self.stringValue = stringValue; intValue = nil }
    init(intValue: Int) { stringValue = "\(intValue)"; self.intValue = intValue }
    static let root = _XPCKey(stringValue: "root")
    static let superKey = _XPCKey(stringValue: "super")
}

// MARK: - entrada e saída

internal enum _XPCEncoding {
    static func tree(_ value: any Encodable) throws -> _XPCValue {
        let e = _XPCEncoderImpl(path: [])
        try value.encode(to: e)
        return (e.value ?? .dict(_XPCDict())).resolved
    }

    /// o dicionário de mensagem (+1)
    static func makeMessage(_ value: any Encodable) throws -> _XO {
        let d = _xpc_dictionary_create_empty()
        do { try encode(value, into: d) } catch { _xpc_release(d); throw error }
        return d
    }

    /// escreve os campos no dicionário dado (uma resposta de xpc_dictionary_create_reply, por exemplo)
    static func encode(_ value: any Encodable, into d: _XO) throws {
        switch try tree(value) {
        case .dict(let t): _XPCValue._fill(d, t)
        case let v:
            guard let x = v._makeXPC() else { return }
            _xpc_dictionary_set_value(d, "root", x)
            _xpc_release(x)
        }
    }
}

internal enum _XPCDecoding {
    static func decode<T: Decodable>(_ t: T.Type, from o: _XO) throws -> T {
        try T(from: _XPCDecoderImpl(value: _XPCValue.from(o), path: [], topLevel: true))
    }
}

// MARK: - Encoder

internal final class _XPCEncoderImpl: Encoder {
    var codingPath: [CodingKey]
    var userInfo: [CodingUserInfoKey: Any] = [:]
    var value: _XPCValue?

    init(path: [CodingKey]) { codingPath = path }

    func container<Key: CodingKey>(keyedBy type: Key.Type) -> KeyedEncodingContainer<Key> {
        let d: _XPCDict
        if case .dict(let e)? = value { d = e } else { d = _XPCDict(); value = .dict(d) }
        return KeyedEncodingContainer(_XPCKeyedEnc<Key>(encoder: self, dict: d, codingPath: codingPath))
    }

    func unkeyedContainer() -> UnkeyedEncodingContainer {
        let a: _XPCArray
        if case .array(let e)? = value { a = e } else { a = _XPCArray(); value = .array(a) }
        return _XPCUnkeyedEnc(encoder: self, array: a, codingPath: codingPath)
    }

    func singleValueContainer() -> SingleValueEncodingContainer { _XPCSingleEnc(encoder: self, codingPath: codingPath) }

    func box<T: Encodable>(_ v: T, at path: [CodingKey]) throws -> _XPCValue {
        switch v {
        case let x as Bool: return .bool(x)
        case let x as String: return .string(x)
        case let x as Double: return .double(x)
        case let x as Float: return .double(Double(x))
        case let x as Int: return .int(Int64(x))
        case let x as Int64: return .int(x)
        case let x as UInt: return .uint(UInt64(x))
        case let x as UInt64: return .uint(x)
        default:
            let e = _XPCEncoderImpl(path: path)
            e.userInfo = userInfo
            try v.encode(to: e)
            return e.value ?? .dict(_XPCDict())
        }
    }
}

internal struct _XPCKeyedEnc<Key: CodingKey>: KeyedEncodingContainerProtocol {
    let encoder: _XPCEncoderImpl
    let dict: _XPCDict
    var codingPath: [CodingKey]

    mutating func encodeNil(forKey key: Key) throws { dict.set(key.stringValue, .null) }
    mutating func encode(_ v: Bool, forKey key: Key) throws { dict.set(key.stringValue, .bool(v)) }
    mutating func encode(_ v: String, forKey key: Key) throws { dict.set(key.stringValue, .string(v)) }
    mutating func encode(_ v: Double, forKey key: Key) throws { dict.set(key.stringValue, .double(v)) }
    mutating func encode(_ v: Float, forKey key: Key) throws { dict.set(key.stringValue, .double(Double(v))) }
    mutating func encode(_ v: Int, forKey key: Key) throws { dict.set(key.stringValue, .int(Int64(v))) }
    mutating func encode(_ v: Int8, forKey key: Key) throws { dict.set(key.stringValue, .int(Int64(v))) }
    mutating func encode(_ v: Int16, forKey key: Key) throws { dict.set(key.stringValue, .int(Int64(v))) }
    mutating func encode(_ v: Int32, forKey key: Key) throws { dict.set(key.stringValue, .int(Int64(v))) }
    mutating func encode(_ v: Int64, forKey key: Key) throws { dict.set(key.stringValue, .int(v)) }
    mutating func encode(_ v: UInt, forKey key: Key) throws { dict.set(key.stringValue, .uint(UInt64(v))) }
    mutating func encode(_ v: UInt8, forKey key: Key) throws { dict.set(key.stringValue, .uint(UInt64(v))) }
    mutating func encode(_ v: UInt16, forKey key: Key) throws { dict.set(key.stringValue, .uint(UInt64(v))) }
    mutating func encode(_ v: UInt32, forKey key: Key) throws { dict.set(key.stringValue, .uint(UInt64(v))) }
    mutating func encode(_ v: UInt64, forKey key: Key) throws { dict.set(key.stringValue, .uint(v)) }
    mutating func encode<T: Encodable>(_ v: T, forKey key: Key) throws {
        dict.set(key.stringValue, try encoder.box(v, at: codingPath + [key]))
    }

    mutating func nestedContainer<NestedKey: CodingKey>(keyedBy keyType: NestedKey.Type,
                                                        forKey key: Key) -> KeyedEncodingContainer<NestedKey> {
        let d = _XPCDict()
        dict.set(key.stringValue, .dict(d))
        return KeyedEncodingContainer(_XPCKeyedEnc<NestedKey>(encoder: encoder, dict: d, codingPath: codingPath + [key]))
    }

    mutating func nestedUnkeyedContainer(forKey key: Key) -> UnkeyedEncodingContainer {
        let a = _XPCArray()
        dict.set(key.stringValue, .array(a))
        return _XPCUnkeyedEnc(encoder: encoder, array: a, codingPath: codingPath + [key])
    }

    mutating func superEncoder() -> Encoder { _sub(_XPCKey.superKey) }
    mutating func superEncoder(forKey key: Key) -> Encoder { _sub(key) }

    private func _sub(_ key: CodingKey) -> Encoder {
        let e = _XPCEncoderImpl(path: codingPath + [key])
        e.userInfo = encoder.userInfo
        dict.set(key.stringValue, .encoder(e))
        return e
    }
}

internal struct _XPCUnkeyedEnc: UnkeyedEncodingContainer {
    let encoder: _XPCEncoderImpl
    let array: _XPCArray
    var codingPath: [CodingKey]
    var count: Int { array.items.count }

    private var _next: [CodingKey] { codingPath + [_XPCKey(intValue: array.items.count)] }

    mutating func encodeNil() throws { array.items.append(.null) }
    mutating func encode(_ v: Bool) throws { array.items.append(.bool(v)) }
    mutating func encode(_ v: String) throws { array.items.append(.string(v)) }
    mutating func encode(_ v: Double) throws { array.items.append(.double(v)) }
    mutating func encode(_ v: Float) throws { array.items.append(.double(Double(v))) }
    mutating func encode(_ v: Int) throws { array.items.append(.int(Int64(v))) }
    mutating func encode(_ v: Int8) throws { array.items.append(.int(Int64(v))) }
    mutating func encode(_ v: Int16) throws { array.items.append(.int(Int64(v))) }
    mutating func encode(_ v: Int32) throws { array.items.append(.int(Int64(v))) }
    mutating func encode(_ v: Int64) throws { array.items.append(.int(v)) }
    mutating func encode(_ v: UInt) throws { array.items.append(.uint(UInt64(v))) }
    mutating func encode(_ v: UInt8) throws { array.items.append(.uint(UInt64(v))) }
    mutating func encode(_ v: UInt16) throws { array.items.append(.uint(UInt64(v))) }
    mutating func encode(_ v: UInt32) throws { array.items.append(.uint(UInt64(v))) }
    mutating func encode(_ v: UInt64) throws { array.items.append(.uint(v)) }
    mutating func encode<T: Encodable>(_ v: T) throws { array.items.append(try encoder.box(v, at: _next)) }

    mutating func nestedContainer<NestedKey: CodingKey>(keyedBy keyType: NestedKey.Type) -> KeyedEncodingContainer<NestedKey> {
        let d = _XPCDict()
        let p = _next
        array.items.append(.dict(d))
        return KeyedEncodingContainer(_XPCKeyedEnc<NestedKey>(encoder: encoder, dict: d, codingPath: p))
    }

    mutating func nestedUnkeyedContainer() -> UnkeyedEncodingContainer {
        let a = _XPCArray()
        let p = _next
        array.items.append(.array(a))
        return _XPCUnkeyedEnc(encoder: encoder, array: a, codingPath: p)
    }

    mutating func superEncoder() -> Encoder {
        let e = _XPCEncoderImpl(path: _next)
        e.userInfo = encoder.userInfo
        array.items.append(.encoder(e))
        return e
    }
}

internal struct _XPCSingleEnc: SingleValueEncodingContainer {
    let encoder: _XPCEncoderImpl
    var codingPath: [CodingKey]

    mutating func encodeNil() throws { encoder.value = .null }
    mutating func encode(_ v: Bool) throws { encoder.value = .bool(v) }
    mutating func encode(_ v: String) throws { encoder.value = .string(v) }
    mutating func encode(_ v: Double) throws { encoder.value = .double(v) }
    mutating func encode(_ v: Float) throws { encoder.value = .double(Double(v)) }
    mutating func encode(_ v: Int) throws { encoder.value = .int(Int64(v)) }
    mutating func encode(_ v: Int8) throws { encoder.value = .int(Int64(v)) }
    mutating func encode(_ v: Int16) throws { encoder.value = .int(Int64(v)) }
    mutating func encode(_ v: Int32) throws { encoder.value = .int(Int64(v)) }
    mutating func encode(_ v: Int64) throws { encoder.value = .int(v) }
    mutating func encode(_ v: UInt) throws { encoder.value = .uint(UInt64(v)) }
    mutating func encode(_ v: UInt8) throws { encoder.value = .uint(UInt64(v)) }
    mutating func encode(_ v: UInt16) throws { encoder.value = .uint(UInt64(v)) }
    mutating func encode(_ v: UInt32) throws { encoder.value = .uint(UInt64(v)) }
    mutating func encode(_ v: UInt64) throws { encoder.value = .uint(v) }
    mutating func encode<T: Encodable>(_ v: T) throws { encoder.value = try encoder.box(v, at: codingPath) }
}

// MARK: - Decoder

internal final class _XPCDecoderImpl: Decoder {
    let value: _XPCValue
    var codingPath: [CodingKey]
    var userInfo: [CodingUserInfoKey: Any] = [:]
    let topLevel: Bool

    init(value: _XPCValue, path: [CodingKey], topLevel: Bool = false) {
        self.value = value
        codingPath = path
        self.topLevel = topLevel
    }

    /// no topo, um valor que não é dicionário veio na chave "root"
    private var _wrapped: _XPCValue? {
        guard topLevel, case .dict(let d) = value, let r = d.vals["root"] else { return nil }
        return r
    }

    func container<Key: CodingKey>(keyedBy type: Key.Type) throws -> KeyedDecodingContainer<Key> {
        guard case .dict(let d) = value else { throw _mismatch([String: Any].self, codingPath, value) }
        return KeyedDecodingContainer(_XPCKeyedDec<Key>(decoder: self, dict: d, codingPath: codingPath))
    }

    func unkeyedContainer() throws -> UnkeyedDecodingContainer {
        let v = _wrapped ?? value
        guard case .array(let a) = v else { throw _mismatch([Any].self, codingPath, v) }
        return _XPCUnkeyedDec(decoder: self, items: a.items, codingPath: codingPath)
    }

    func singleValueContainer() throws -> SingleValueDecodingContainer {
        var v = value
        if topLevel, case .dict(let d) = value, d.keys.count == 1, let r = d.vals["root"] { v = r }
        return _XPCSingleDec(decoder: self, value: v, codingPath: codingPath)
    }

    func unbox<T: Decodable>(_ v: _XPCValue, as t: T.Type, at path: [CodingKey]) throws -> T {
        switch T.self {
        case is Bool.Type: return try _XPCPrim.bool(v, path) as! T
        case is String.Type: return try _XPCPrim.string(v, path) as! T
        case is Double.Type: return try _XPCPrim.double(v, path) as! T
        case is Float.Type: return Float(try _XPCPrim.double(v, path)) as! T
        case is Int.Type: return try _XPCPrim.int(v, Int.self, path) as! T
        case is Int64.Type: return try _XPCPrim.int(v, Int64.self, path) as! T
        case is UInt.Type: return try _XPCPrim.int(v, UInt.self, path) as! T
        case is UInt64.Type: return try _XPCPrim.int(v, UInt64.self, path) as! T
        default:
            let d = _XPCDecoderImpl(value: v, path: path)
            d.userInfo = userInfo
            return try T(from: d)
        }
    }
}

internal func _mismatch(_ t: Any.Type, _ path: [CodingKey], _ v: _XPCValue) -> DecodingError {
    .typeMismatch(t, DecodingError.Context(codingPath: path, debugDescription: "XPC: valor \(v._kind) onde se esperava \(t)"))
}

extension _XPCValue {
    var _kind: String {
        switch self {
        case .null: return "null"
        case .bool: return "bool"
        case .int: return "int64"
        case .uint: return "uint64"
        case .double: return "double"
        case .string: return "string"
        case .array: return "array"
        case .dict: return "dictionary"
        case .encoder: return "encoder"
        }
    }
}

internal enum _XPCPrim {
    static func bool(_ v: _XPCValue, _ p: [CodingKey]) throws -> Bool {
        if case .bool(let b) = v { return b }
        throw _mismatch(Bool.self, p, v)
    }

    static func string(_ v: _XPCValue, _ p: [CodingKey]) throws -> String {
        if case .string(let s) = v { return s }
        throw _mismatch(String.self, p, v)
    }

    static func double(_ v: _XPCValue, _ p: [CodingKey]) throws -> Double {
        switch v {
        case .double(let d): return d
        case .int(let i): return Double(i)
        case .uint(let u): return Double(u)
        default: throw _mismatch(Double.self, p, v)
        }
    }

    static func int<I: FixedWidthInteger>(_ v: _XPCValue, _ t: I.Type, _ p: [CodingKey]) throws -> I {
        let r: I?
        switch v {
        case .int(let i): r = I(exactly: i)
        case .uint(let u): r = I(exactly: u)
        case .double(let d): r = I(exactly: d)
        default: throw _mismatch(I.self, p, v)
        }
        guard let x = r else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: p, debugDescription: "XPC: número fora de \(I.self)"))
        }
        return x
    }
}

internal struct _XPCKeyedDec<Key: CodingKey>: KeyedDecodingContainerProtocol {
    let decoder: _XPCDecoderImpl
    let dict: _XPCDict
    var codingPath: [CodingKey]

    var allKeys: [Key] { dict.keys.compactMap { Key(stringValue: $0) } }
    func contains(_ key: Key) -> Bool { dict.vals[key.stringValue] != nil }

    private func _v(_ key: Key) throws -> _XPCValue {
        guard let v = dict.vals[key.stringValue] else {
            throw DecodingError.keyNotFound(key, DecodingError.Context(codingPath: codingPath,
                                                                       debugDescription: "XPC: falta a chave \(key.stringValue)"))
        }
        return v
    }

    func decodeNil(forKey key: Key) throws -> Bool {
        if case .null = try _v(key) { return true }
        return false
    }
    func decode(_ t: Bool.Type, forKey key: Key) throws -> Bool { try _XPCPrim.bool(_v(key), codingPath + [key]) }
    func decode(_ t: String.Type, forKey key: Key) throws -> String { try _XPCPrim.string(_v(key), codingPath + [key]) }
    func decode(_ t: Double.Type, forKey key: Key) throws -> Double { try _XPCPrim.double(_v(key), codingPath + [key]) }
    func decode(_ t: Float.Type, forKey key: Key) throws -> Float { Float(try _XPCPrim.double(_v(key), codingPath + [key])) }
    func decode(_ t: Int.Type, forKey key: Key) throws -> Int { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: Int8.Type, forKey key: Key) throws -> Int8 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: Int16.Type, forKey key: Key) throws -> Int16 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: Int32.Type, forKey key: Key) throws -> Int32 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: Int64.Type, forKey key: Key) throws -> Int64 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: UInt.Type, forKey key: Key) throws -> UInt { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: UInt8.Type, forKey key: Key) throws -> UInt8 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: UInt16.Type, forKey key: Key) throws -> UInt16 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: UInt32.Type, forKey key: Key) throws -> UInt32 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode(_ t: UInt64.Type, forKey key: Key) throws -> UInt64 { try _XPCPrim.int(_v(key), t, codingPath + [key]) }
    func decode<T: Decodable>(_ t: T.Type, forKey key: Key) throws -> T {
        try decoder.unbox(_v(key), as: t, at: codingPath + [key])
    }

    func nestedContainer<NestedKey: CodingKey>(keyedBy type: NestedKey.Type,
                                               forKey key: Key) throws -> KeyedDecodingContainer<NestedKey> {
        try _XPCDecoderImpl(value: _v(key), path: codingPath + [key]).container(keyedBy: type)
    }

    func nestedUnkeyedContainer(forKey key: Key) throws -> UnkeyedDecodingContainer {
        try _XPCDecoderImpl(value: _v(key), path: codingPath + [key]).unkeyedContainer()
    }

    func superDecoder() throws -> Decoder {
        _XPCDecoderImpl(value: dict.vals["super"] ?? .null, path: codingPath + [_XPCKey.superKey])
    }

    func superDecoder(forKey key: Key) throws -> Decoder {
        _XPCDecoderImpl(value: dict.vals[key.stringValue] ?? .null, path: codingPath + [key])
    }
}

internal struct _XPCUnkeyedDec: UnkeyedDecodingContainer {
    let decoder: _XPCDecoderImpl
    let items: [_XPCValue]
    var codingPath: [CodingKey]
    var currentIndex = 0

    init(decoder: _XPCDecoderImpl, items: [_XPCValue], codingPath: [CodingKey]) {
        self.decoder = decoder
        self.items = items
        self.codingPath = codingPath
    }

    var count: Int? { items.count }
    var isAtEnd: Bool { currentIndex >= items.count }

    private var _path: [CodingKey] { codingPath + [_XPCKey(intValue: currentIndex)] }

    private mutating func _next() throws -> _XPCValue {
        guard !isAtEnd else {
            throw DecodingError.valueNotFound(Any.self, DecodingError.Context(codingPath: _path,
                                                                              debugDescription: "XPC: fim do array"))
        }
        defer { currentIndex += 1 }
        return items[currentIndex]
    }

    mutating func decodeNil() throws -> Bool {
        guard !isAtEnd else { return false }
        if case .null = items[currentIndex] { currentIndex += 1; return true }
        return false
    }
    mutating func decode(_ t: Bool.Type) throws -> Bool { let p = _path; return try _XPCPrim.bool(_next(), p) }
    mutating func decode(_ t: String.Type) throws -> String { let p = _path; return try _XPCPrim.string(_next(), p) }
    mutating func decode(_ t: Double.Type) throws -> Double { let p = _path; return try _XPCPrim.double(_next(), p) }
    mutating func decode(_ t: Float.Type) throws -> Float { let p = _path; return Float(try _XPCPrim.double(_next(), p)) }
    mutating func decode(_ t: Int.Type) throws -> Int { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: Int8.Type) throws -> Int8 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: Int16.Type) throws -> Int16 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: Int32.Type) throws -> Int32 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: Int64.Type) throws -> Int64 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: UInt.Type) throws -> UInt { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: UInt8.Type) throws -> UInt8 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: UInt16.Type) throws -> UInt16 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: UInt32.Type) throws -> UInt32 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode(_ t: UInt64.Type) throws -> UInt64 { let p = _path; return try _XPCPrim.int(_next(), t, p) }
    mutating func decode<T: Decodable>(_ t: T.Type) throws -> T {
        let p = _path
        return try decoder.unbox(_next(), as: t, at: p)
    }

    mutating func nestedContainer<NestedKey: CodingKey>(keyedBy type: NestedKey.Type) throws -> KeyedDecodingContainer<NestedKey> {
        let p = _path
        return try _XPCDecoderImpl(value: _next(), path: p).container(keyedBy: type)
    }

    mutating func nestedUnkeyedContainer() throws -> UnkeyedDecodingContainer {
        let p = _path
        return try _XPCDecoderImpl(value: _next(), path: p).unkeyedContainer()
    }

    mutating func superDecoder() throws -> Decoder {
        let p = _path
        return _XPCDecoderImpl(value: try _next(), path: p)
    }
}

internal struct _XPCSingleDec: SingleValueDecodingContainer {
    let decoder: _XPCDecoderImpl
    let value: _XPCValue
    var codingPath: [CodingKey]

    func decodeNil() -> Bool {
        if case .null = value { return true }
        return false
    }
    func decode(_ t: Bool.Type) throws -> Bool { try _XPCPrim.bool(value, codingPath) }
    func decode(_ t: String.Type) throws -> String { try _XPCPrim.string(value, codingPath) }
    func decode(_ t: Double.Type) throws -> Double { try _XPCPrim.double(value, codingPath) }
    func decode(_ t: Float.Type) throws -> Float { Float(try _XPCPrim.double(value, codingPath)) }
    func decode(_ t: Int.Type) throws -> Int { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: Int8.Type) throws -> Int8 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: Int16.Type) throws -> Int16 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: Int32.Type) throws -> Int32 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: Int64.Type) throws -> Int64 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: UInt.Type) throws -> UInt { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: UInt8.Type) throws -> UInt8 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: UInt16.Type) throws -> UInt16 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: UInt32.Type) throws -> UInt32 { try _XPCPrim.int(value, t, codingPath) }
    func decode(_ t: UInt64.Type) throws -> UInt64 { try _XPCPrim.int(value, t, codingPath) }
    func decode<T: Decodable>(_ t: T.Type) throws -> T { try decoder.unbox(value, as: t, at: codingPath) }
}
