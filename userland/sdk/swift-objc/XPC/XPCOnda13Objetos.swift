// mOS — os tipos de valor do XPC Swift (macOS 14+): XPCDictionary, XPCArray, XPCEndpoint e XPCLiteralValue, com os
// nomes e as assinaturas do XPC.swiftinterface do SDK, sobre os objetos xpc_* do libSystem do mOS (xpc.c).
//
// O tipo xpc_object_t do SDK é o existencial do protocolo ObjC OS_xpc_object (um ponteiro de objeto). Este overlay
// não tem o módulo C do XPC (veja XPC.swift), então não consegue nomear esse tipo: nas declarações ele aparece como
// AnyObject, que tem a mesma representação (um ponteiro, contado pelo objc_retain, +0 no parâmetro e +1 no retorno), e
// cada função cujo nome mangled leva o OS_xpc_object recebe o nome do SDK por @_silgen_name. O mesmo vale para o
// System.FileDescriptor (o módulo System não existe quando o XPC compila): o _MOSFileDescriptor tem a representação
// do FileDescriptor @frozen do SDK (um CInt) e os acessores levam o nome mangled do SDK. Os descritores de subscript
// desses dois tipos saem com o nome da declaração daqui, não com o do SDK.
//
// Semântica de valor: cada struct guarda uma referência +1 ao objeto XPC; uma mutação num valor que foi copiado
// (a referência não é única) primeiro faz xpc_copy, como as coleções do Swift. Um valor criado de um xpc_object_t
// (init(_:)) e mutado sem cópia altera esse objeto, que é o que o código C do outro lado espera.
//
// Fora: os subscripts de RawSpan (o tipo ~Escapable pede o recurso experimental Lifetimes, que a linha de compilação
// deste overlay não liga).

import Darwin

// MARK: - API C do libSystem (xpc.c) que os outros arquivos deste overlay ainda não declaram

@_silgen_name("xpc_dictionary_get_count") internal func _xpc13_dictionary_get_count(_ d: _XO) -> Int
@_silgen_name("xpc_array_set_value") internal func _xpc13_array_set_value(_ a: _XO, _ i: Int, _ v: _XO)
@_silgen_name("xpc_equal") internal func _xpc13_equal(_ a: _XO, _ b: _XO) -> Bool
@_silgen_name("xpc_hash") internal func _xpc13_hash(_ o: _XO) -> Int
@_silgen_name("xpc_copy") internal func _xpc13_copy(_ o: _XO) -> _XO?
@_silgen_name("xpc_copy_description") internal func _xpc13_copy_description(_ o: _XO) -> UnsafeMutablePointer<CChar>?
@_silgen_name("xpc_uuid_create") internal func _xpc13_uuid_create(_ b: UnsafePointer<UInt8>) -> _XO?
@_silgen_name("xpc_uuid_get_bytes") internal func _xpc13_uuid_get_bytes(_ o: _XO) -> UnsafePointer<UInt8>?
@_silgen_name("xpc_fd_create") internal func _xpc13_fd_create(_ fd: Int32) -> _XO?
@_silgen_name("xpc_fd_dup") internal func _xpc13_fd_dup(_ o: _XO) -> Int32
@_silgen_name("xpc_endpoint_compare") internal func _xpc13_endpoint_compare(_ a: _XO, _ b: _XO) -> Int32
@_silgen_name("xpc_endpoint_create_bs_named") internal func _xpc13_endpoint_create_bs_named(_ n: UnsafePointer<CChar>, _ f: UInt64) -> _XO?
@_silgen_name("xpc_connection_create_from_endpoint") internal func _xpc13_connection_create_from_endpoint(_ e: _XO) -> _XO?
@_silgen_name("xpc_connection_get_name") internal func _xpc13_connection_get_name(_ c: _XO) -> UnsafePointer<CChar>?

/// o ponteiro cru de um objeto XPC visto como AnyObject (sem mexer na contagem)
@inline(__always) internal func _xpc13_ptr(_ o: AnyObject) -> _XO { Unmanaged.passUnretained(o).toOpaque() }
/// o objeto XPC de um ponteiro cru +0, como AnyObject (o Swift faz o retain dele)
@inline(__always) internal func _xpc13_obj(_ p: _XO) -> AnyObject { Unmanaged<AnyObject>.fromOpaque(p).takeUnretainedValue() }

internal func _xpc13_is(_ o: _XO?, _ t: OpaquePointer) -> Bool {
    guard let o = o else { return false }
    return _mos_xpc_get_type(o) == t
}

internal func _xpc13_description(_ o: _XO) -> String { _mos_xpc_take_string(_xpc13_copy_description(o)) ?? "" }

/// o objeto +1 (nil para o nil) de cada tipo de valor que os subscripts aceitam
internal enum _XPC13Make {
    static func bool(_ v: Bool) -> _XO { _xpc_bool_create(v) }
    static func signed<T: SignedInteger>(_ v: T) -> _XO { _xpc_int64_create(Int64(v)) }
    static func unsigned<T: UnsignedInteger>(_ v: T) -> _XO { _xpc_uint64_create(UInt64(v)) }
    static func float<T: BinaryFloatingPoint>(_ v: T) -> _XO { _xpc_double_create(Double(v)) }
    static func string(_ v: String) -> _XO? { v.withCString { _xpc_string_create($0) } }
    static func uuid(_ v: uuid_t) -> _XO? {
        var u = v
        return withUnsafeBytes(of: &u) { _xpc13_uuid_create($0.bindMemory(to: UInt8.self).baseAddress!) }
    }
    static func fd(_ v: Int32) -> _XO? { _xpc13_fd_create(v) }
}

/// a leitura tipada de um objeto XPC (nil quando o tipo não confere, como no macOS)
internal enum _XPC13Read {
    static func bool(_ o: _XO?) -> Bool? { _xpc13_is(o, XPC_TYPE_BOOL) ? _xpc_bool_get_value(o!) : nil }
    static func integer<T: BinaryInteger>(_ o: _XO?) -> T? {
        guard let o = o else { return nil }
        let t = _mos_xpc_get_type(o)
        if t == XPC_TYPE_INT64 { return T(exactly: _xpc_int64_get_value(o)) }
        if t == XPC_TYPE_UINT64 { return T(exactly: _xpc_uint64_get_value(o)) }
        return nil
    }
    static func float<T: BinaryFloatingPoint>(_ o: _XO?) -> T? {
        _xpc13_is(o, XPC_TYPE_DOUBLE) ? T(_xpc_double_get_value(o!)) : nil
    }
    static func string(_ o: _XO?) -> String? {
        guard _xpc13_is(o, XPC_TYPE_STRING), let p = _xpc_string_get_string_ptr(o!) else { return nil }
        return String(cString: p)
    }
    static func uuid(_ o: _XO?) -> uuid_t? {
        guard _xpc13_is(o, XPC_TYPE_UUID), let p = _xpc13_uuid_get_bytes(o!) else { return nil }
        var u: uuid_t = (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
        withUnsafeMutableBytes(of: &u) { $0.copyMemory(from: UnsafeRawBufferPointer(start: p, count: 16)) }
        return u
    }
    /// o descritor duplicado (dup), que passa a ser do chamador
    static func fd(_ o: _XO?) -> Int32? {
        guard _xpc13_is(o, XPC_TYPE_FD) else { return nil }
        let fd = _xpc13_fd_dup(o!)
        return fd >= 0 ? fd : nil
    }
    static func dictionary(_ o: _XO?) -> XPCDictionary? { _xpc13_is(o, XPC_TYPE_DICTIONARY) ? XPCDictionary(_retaining: o!) : nil }
    static func array(_ o: _XO?) -> XPCArray? { _xpc13_is(o, XPC_TYPE_ARRAY) ? XPCArray(_retaining: o!) : nil }
    static func endpoint(_ o: _XO?) -> XPCEndpoint? { _xpc13_is(o, XPC_TYPE_ENDPOINT) ? XPCEndpoint(_retaining: o!) : nil }
    static func object(_ o: _XO?) -> AnyObject? { o.map(_xpc13_obj) }
}

/// o FileDescriptor do módulo System, com a mesma representação (@frozen, um CInt): veja o topo do arquivo
@frozen public struct _MOSFileDescriptor {
    public let rawValue: Int32
    @inlinable public init(rawValue: Int32) { self.rawValue = rawValue }
}

// MARK: - XPCDictionary

public struct XPCDictionary {
    internal var _ref: _XPCRef

    internal init(_retaining o: _XO) { _ref = _XPCRef(retaining: o) }

    @_silgen_name("$s3XPC13XPCDictionaryVyACSo13OS_xpc_object_pcfC")
    public init(_ value: AnyObject) { _ref = _XPCRef(retaining: _xpc13_ptr(value)) }

    public init() { _ref = _XPCRef(taking: _xpc_dictionary_create_empty()) }

    @_silgen_name("$s3XPC13XPCDictionaryV30withUnsafeUnderlyingDictionaryyxxSo13OS_xpc_object_pKXEKlF")
    public func withUnsafeUnderlyingDictionary<ReturnType>(_ closure: (AnyObject) throws -> ReturnType) rethrows -> ReturnType {
        try closure(_xpc13_obj(_ref.obj))
    }

    internal var _o: _XO { _ref.obj }

    /// o dicionário para escrever: copia antes se outro valor ainda divide o objeto
    internal mutating func _w() -> _XO {
        if !isKnownUniquelyReferenced(&_ref), let c = _xpc13_copy(_ref.obj) { _ref = _XPCRef(taking: c) }
        return _ref.obj
    }

    internal func _get(_ key: String) -> _XO? { key.withCString { _xpc_dictionary_get_value(_o, $0) } }

    /// grava um objeto +1 (nil apaga a chave)
    internal mutating func _set(_ key: String, _ v: _XO?) {
        let d = _w()
        key.withCString { _xpc_dictionary_set_value(d, $0, v) }
        if let v = v { _xpc_release(v) }
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: Bool.Type = Bool.self) -> Bool? { _XPC13Read.bool(_get(key)) }
    public subscript(key: String) -> Bool? {
        get { _XPC13Read.bool(_get(key)) }
        set { _set(key, newValue.map(_XPC13Make.bool)) }
    }
    public subscript(key: String, as type: Bool.Type = Bool.self, default defaultValue: @autoclosure () -> Bool) -> Bool {
        _XPC13Read.bool(_get(key)) ?? defaultValue()
    }
}

extension XPCDictionary {
    public subscript<T>(key: String, as type: T.Type = T.self) -> T? where T: BinaryInteger { _XPC13Read.integer(_get(key)) }
    public subscript<T>(key: String) -> T? where T: SignedInteger {
        get { _XPC13Read.integer(_get(key)) }
        set { _set(key, newValue.map { _XPC13Make.signed($0) }) }
    }
    public subscript<T>(key: String) -> T? where T: UnsignedInteger {
        get { _XPC13Read.integer(_get(key)) }
        set { _set(key, newValue.map { _XPC13Make.unsigned($0) }) }
    }
}

extension XPCDictionary {
    public subscript<T>(key: String, as type: T.Type = T.self) -> T? where T: BinaryFloatingPoint { _XPC13Read.float(_get(key)) }
    public subscript<T>(key: String) -> T? where T: BinaryFloatingPoint {
        get { _XPC13Read.float(_get(key)) }
        set { _set(key, newValue.map { _XPC13Make.float($0) }) }
    }
    public subscript<T>(key: String, as type: T.Type = T.self, default defaultValue: @autoclosure () -> T) -> T
        where T: BinaryFloatingPoint {
        _XPC13Read.float(_get(key)) ?? defaultValue()
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: String.Type = String.self) -> String? { _XPC13Read.string(_get(key)) }
    public subscript(key: String) -> String? {
        get { _XPC13Read.string(_get(key)) }
        set { _set(key, newValue.flatMap(_XPC13Make.string)) }
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: uuid_t.Type = uuid_t.self) -> uuid_t? { _XPC13Read.uuid(_get(key)) }
    public subscript(key: String) -> uuid_t? {
        get { _XPC13Read.uuid(_get(key)) }
        set { _set(key, newValue.flatMap(_XPC13Make.uuid)) }
    }
    public subscript(key: String, as type: uuid_t.Type = uuid_t.self, default defaultValue: @autoclosure () -> uuid_t) -> uuid_t {
        _XPC13Read.uuid(_get(key)) ?? defaultValue()
    }
}

extension XPCDictionary {
    /// o descritor lido é um dup(2) do que está no dicionário: fecha quem recebe
    public subscript(key: String, as type: _MOSFileDescriptor.Type = _MOSFileDescriptor.self) -> _MOSFileDescriptor? {
        @_silgen_name("$s3XPC13XPCDictionaryV_2as6System14FileDescriptorVSgSS_AGmtcig")
        get { _XPC13Read.fd(_get(key)).map(_MOSFileDescriptor.init(rawValue:)) }
    }
    public subscript(key: String) -> _MOSFileDescriptor? {
        @_silgen_name("$s3XPC13XPCDictionaryVy6System14FileDescriptorVSgSScig")
        get { _XPC13Read.fd(_get(key)).map(_MOSFileDescriptor.init(rawValue:)) }
        @_silgen_name("$s3XPC13XPCDictionaryVy6System14FileDescriptorVSgSScis")
        set { _set(key, newValue.flatMap { _XPC13Make.fd($0.rawValue) }) }
        @_silgen_name("$s3XPC13XPCDictionaryVy6System14FileDescriptorVSgSSciM")
        _modify {
            var v: _MOSFileDescriptor? = _XPC13Read.fd(_get(key)).map(_MOSFileDescriptor.init(rawValue:))
            yield &v
            _set(key, v.flatMap { _XPC13Make.fd($0.rawValue) })
        }
    }
    public subscript(key: String, as type: _MOSFileDescriptor.Type = _MOSFileDescriptor.self,
                     default defaultValue: @autoclosure () -> _MOSFileDescriptor) -> _MOSFileDescriptor {
        @_silgen_name("$s3XPC13XPCDictionaryV_2as7default6System14FileDescriptorVSS_AHmAHyXKtcig")
        get { _XPC13Read.fd(_get(key)).map(_MOSFileDescriptor.init(rawValue:)) ?? defaultValue() }
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: XPCDictionary.Type = XPCDictionary.self) -> XPCDictionary? {
        _XPC13Read.dictionary(_get(key))
    }
    public subscript(key: String) -> XPCDictionary? {
        get { _XPC13Read.dictionary(_get(key)) }
        set { _set(key, newValue.map { _xpc_retain($0._o) }) }
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: XPCArray.Type = XPCArray.self) -> XPCArray? { _XPC13Read.array(_get(key)) }
    public subscript(key: String) -> XPCArray? {
        get { _XPC13Read.array(_get(key)) }
        set { _set(key, newValue.map { _xpc_retain($0._o) }) }
    }
    public subscript(key: String, as type: XPCArray.Type = XPCArray.self, default defaultValue: @autoclosure () -> XPCArray) -> XPCArray {
        _XPC13Read.array(_get(key)) ?? defaultValue()
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: XPCEndpoint.Type = XPCEndpoint.self) -> XPCEndpoint? { _XPC13Read.endpoint(_get(key)) }
    public subscript(key: String) -> XPCEndpoint? {
        get { _XPC13Read.endpoint(_get(key)) }
        set { _set(key, newValue.map { _xpc_retain($0._ref.obj) }) }
    }
}

extension XPCDictionary {
    public subscript(key: String, as type: AnyObject.Type) -> AnyObject? {
        @_silgen_name("$s3XPC13XPCDictionaryV_2asSo13OS_xpc_object_pSgSS_SoAE_pXptcig")
        get { _XPC13Read.object(_get(key)) }
    }
    /// o valor só se for do tipo pedido (XPC_TYPE_*)
    public subscript(key: String, as type: OpaquePointer) -> AnyObject? {
        @_silgen_name("$s3XPC13XPCDictionaryV_2asSo13OS_xpc_object_pSgSS_s13OpaquePointerVtcig")
        get { let o = _get(key); return _xpc13_is(o, type) ? _xpc13_obj(o!) : nil }
    }
    public subscript(key: String) -> AnyObject? {
        @_silgen_name("$s3XPC13XPCDictionaryVySo13OS_xpc_object_pSgSScig")
        get { _XPC13Read.object(_get(key)) }
        @_silgen_name("$s3XPC13XPCDictionaryVySo13OS_xpc_object_pSgSScis")
        set { _set(key, newValue.map { _xpc_retain(_xpc13_ptr($0)) }) }
        @_silgen_name("$s3XPC13XPCDictionaryVySo13OS_xpc_object_pSgSSciM")
        _modify {
            var v = _XPC13Read.object(_get(key))
            yield &v
            _set(key, v.map { _xpc_retain(_xpc13_ptr($0)) })
        }
    }
}

extension XPCDictionary {
    /// copia cada par para o outro dicionário (as chaves que ele já tem são trocadas)
    public func copy(into destination: XPCDictionary) {
        let d = destination._o
        _ = _xpc_dictionary_apply(_o) { k, v in
            _xpc_dictionary_set_value(d, k, v)
            return true
        }
    }

    @discardableResult
    @_silgen_name("$s3XPC13XPCDictionaryV11removeValue6forKeySo13OS_xpc_object_pSgSS_tF")
    public func removeValue(forKey key: String) -> AnyObject? {
        guard let v = _get(key) else { return nil }
        let r = _xpc13_obj(v)
        key.withCString { _xpc_dictionary_set_value(_o, $0, nil) }
        return r
    }

    public var isEmpty: Bool { _xpc13_dictionary_get_count(_o) == 0 }

    public var count: Int { _xpc13_dictionary_get_count(_o) }

    @_silgen_name("$s3XPC13XPCDictionaryV7forEachyyySS_So13OS_xpc_object_ptKXEKF")
    public func forEach(_ body: (_ key: String, _ value: AnyObject) throws -> Void) rethrows {
        for (k, v) in _pairs() { try body(k, v) }
    }

    public typealias KeyValuePair = (key: String, value: AnyObject)

    @_silgen_name("$s3XPC13XPCDictionaryV7forEachyyySS3key_So13OS_xpc_object_p5valuet_tKXEKF")
    public func forEach(_ body: (KeyValuePair) throws -> Void) rethrows {
        for p in _pairs() { try body(p) }
    }

    @_silgen_name("$s3XPC13XPCDictionaryV3mapySayxGxSS3key_So13OS_xpc_object_p5valuet_tKXEKlF")
    public func map<ReturnType>(_ transform: (KeyValuePair) throws -> ReturnType) rethrows -> [ReturnType] {
        var r: [ReturnType] = []
        for p in _pairs() { r.append(try transform(p)) }
        return r
    }

    public var keys: [String] { _pairs().map { $0.key } }

    public var values: [AnyObject] {
        @_silgen_name("$s3XPC13XPCDictionaryV6valuesSaySo13OS_xpc_object_pGvg")
        get { _pairs().map { $0.value } }
    }

    /// os pares na ordem do dicionário (uma cópia: o corpo pode mexer no dicionário)
    internal func _pairs() -> [KeyValuePair] {
        var r: [KeyValuePair] = []
        _ = _xpc_dictionary_apply(_o) { k, v in
            r.append((key: String(cString: k), value: _xpc13_obj(v)))
            return true
        }
        return r
    }
}

extension XPCDictionary {
    /// responde à mensagem que este dicionário é: o conteúdo de `reply` vai no dicionário de resposta, pela conexão
    /// por onde a mensagem chegou; uma mensagem que não pede resposta fica sem ela
    public func reply(_ reply: XPCDictionary) {
        guard _xpc_dictionary_expects_reply(_o), let r = _xpc_dictionary_create_reply(_o) else { return }
        defer { _xpc_release(r) }
        _ = _xpc_dictionary_apply(reply._o) { k, v in
            _xpc_dictionary_set_value(r, k, v)
            return true
        }
        _xpc13_dictionary_send_reply(r)
    }
}

@_silgen_name("xpc_dictionary_send_reply") internal func _xpc13_dictionary_send_reply_c(_ r: _XO) -> Int32
internal func _xpc13_dictionary_send_reply(_ r: _XO) { _ = _xpc13_dictionary_send_reply_c(r) }

extension XPCDictionary: Equatable {
    public static func == (lhs: XPCDictionary, rhs: XPCDictionary) -> Bool { _xpc13_equal(lhs._o, rhs._o) }
}

extension XPCDictionary: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_xpc13_hash(_o)) }
}

extension XPCDictionary: CustomDebugStringConvertible {
    public var debugDescription: String { _xpc13_description(_o) }
}

// MARK: - XPCArray

public struct XPCArray {
    internal var _ref: _XPCRef

    internal init(_retaining o: _XO) { _ref = _XPCRef(retaining: o) }

    @_silgen_name("$s3XPC8XPCArrayVyACSo13OS_xpc_object_pcfC")
    public init(_ value: AnyObject) { _ref = _XPCRef(retaining: _xpc13_ptr(value)) }

    public init() { _ref = _XPCRef(taking: _xpc_array_create_empty()) }

    @_silgen_name("$s3XPC8XPCArrayV25withUnsafeUnderlyingArrayyxxSo13OS_xpc_object_pKXEKlF")
    public func withUnsafeUnderlyingArray<ReturnType>(_ closure: (AnyObject) throws -> ReturnType) rethrows -> ReturnType {
        try closure(_xpc13_obj(_ref.obj))
    }

    internal var _o: _XO { _ref.obj }

    internal mutating func _w() -> _XO {
        if !isKnownUniquelyReferenced(&_ref), let c = _xpc13_copy(_ref.obj) { _ref = _XPCRef(taking: c) }
        return _ref.obj
    }

    internal func _get(_ i: Int) -> _XO? { i >= 0 && i < _xpc_array_get_count(_o) ? _xpc_array_get_value(_o, i) : nil }

    /// grava um objeto +1 no índice (o índice igual ao tamanho acrescenta no fim); nil grava o null do XPC, porque um
    /// array do XPC não tem buracos
    internal mutating func _set(_ i: Int, _ v: _XO?) {
        let a = _w()
        let o = v ?? _xpc_null_create()
        if i >= 0 && i <= _xpc_array_get_count(a) { _xpc13_array_set_value(a, i, o) }
        _xpc_release(o)
    }
}

extension XPCArray {
    public subscript(index: Int, as type: Bool.Type = Bool.self) -> Bool? { _XPC13Read.bool(_get(index)) }
    public subscript(index: Int) -> Bool? {
        get { _XPC13Read.bool(_get(index)) }
        set { _set(index, newValue.map(_XPC13Make.bool)) }
    }
    public subscript(index: Int, as type: Bool.Type = Bool.self, default defaultValue: @autoclosure () -> Bool) -> Bool {
        _XPC13Read.bool(_get(index)) ?? defaultValue()
    }
}

extension XPCArray {
    public subscript<T>(index: Int, as type: T.Type = T.self) -> T? where T: BinaryInteger { _XPC13Read.integer(_get(index)) }
    public subscript<T>(index: Int) -> T? where T: SignedInteger {
        get { _XPC13Read.integer(_get(index)) }
        set { _set(index, newValue.map { _XPC13Make.signed($0) }) }
    }
    public subscript<T>(index: Int) -> T? where T: UnsignedInteger {
        get { _XPC13Read.integer(_get(index)) }
        set { _set(index, newValue.map { _XPC13Make.unsigned($0) }) }
    }
}

extension XPCArray {
    public subscript<T>(index: Int, as type: T.Type = T.self) -> T? where T: BinaryFloatingPoint { _XPC13Read.float(_get(index)) }
    public subscript<T>(index: Int) -> T? where T: BinaryFloatingPoint {
        get { _XPC13Read.float(_get(index)) }
        set { _set(index, newValue.map { _XPC13Make.float($0) }) }
    }
    public subscript<T>(index: Int, as type: T.Type = T.self, default defaultValue: @autoclosure () -> T) -> T
        where T: BinaryFloatingPoint {
        _XPC13Read.float(_get(index)) ?? defaultValue()
    }
}

extension XPCArray {
    public subscript(index: Int, as type: String.Type = String.self) -> String? { _XPC13Read.string(_get(index)) }
    public subscript(index: Int) -> String? {
        get { _XPC13Read.string(_get(index)) }
        set { _set(index, newValue.flatMap(_XPC13Make.string)) }
    }
}

extension XPCArray {
    public subscript(index: Int, as type: uuid_t.Type = uuid_t.self) -> uuid_t? { _XPC13Read.uuid(_get(index)) }
    public subscript(index: Int) -> uuid_t? {
        get { _XPC13Read.uuid(_get(index)) }
        set { _set(index, newValue.flatMap(_XPC13Make.uuid)) }
    }
    public subscript(index: Int, as type: uuid_t.Type = uuid_t.self, default defaultValue: @autoclosure () -> uuid_t) -> uuid_t {
        _XPC13Read.uuid(_get(index)) ?? defaultValue()
    }
}

extension XPCArray {
    public subscript(index: Int, as type: _MOSFileDescriptor.Type = _MOSFileDescriptor.self) -> _MOSFileDescriptor? {
        @_silgen_name("$s3XPC8XPCArrayV_2as6System14FileDescriptorVSgSi_AGmtcig")
        get { _XPC13Read.fd(_get(index)).map(_MOSFileDescriptor.init(rawValue:)) }
    }
    public subscript(index: Int) -> _MOSFileDescriptor? {
        @_silgen_name("$s3XPC8XPCArrayVy6System14FileDescriptorVSgSicig")
        get { _XPC13Read.fd(_get(index)).map(_MOSFileDescriptor.init(rawValue:)) }
        @_silgen_name("$s3XPC8XPCArrayVy6System14FileDescriptorVSgSicis")
        set { _set(index, newValue.flatMap { _XPC13Make.fd($0.rawValue) }) }
        @_silgen_name("$s3XPC8XPCArrayVy6System14FileDescriptorVSgSiciM")
        _modify {
            var v: _MOSFileDescriptor? = _XPC13Read.fd(_get(index)).map(_MOSFileDescriptor.init(rawValue:))
            yield &v
            _set(index, v.flatMap { _XPC13Make.fd($0.rawValue) })
        }
    }
    public subscript(index: Int, as type: _MOSFileDescriptor.Type = _MOSFileDescriptor.self,
                     default defaultValue: @autoclosure () -> _MOSFileDescriptor) -> _MOSFileDescriptor {
        @_silgen_name("$s3XPC8XPCArrayV_2as7default6System14FileDescriptorVSi_AHmAHyXKtcig")
        get { _XPC13Read.fd(_get(index)).map(_MOSFileDescriptor.init(rawValue:)) ?? defaultValue() }
    }
}

extension XPCArray {
    public subscript(index: Int, as type: XPCDictionary.Type = XPCDictionary.self) -> XPCDictionary? {
        _XPC13Read.dictionary(_get(index))
    }
    public subscript(index: Int) -> XPCDictionary? {
        get { _XPC13Read.dictionary(_get(index)) }
        set { _set(index, newValue.map { _xpc_retain($0._o) }) }
    }
}

extension XPCArray {
    public subscript(index: Int, as type: XPCArray.Type = XPCArray.self) -> XPCArray? { _XPC13Read.array(_get(index)) }
    public subscript(index: Int) -> XPCArray? {
        get { _XPC13Read.array(_get(index)) }
        set { _set(index, newValue.map { _xpc_retain($0._o) }) }
    }
    public subscript(index: Int, as type: XPCArray.Type = XPCArray.self, default defaultValue: @autoclosure () -> XPCArray) -> XPCArray {
        _XPC13Read.array(_get(index)) ?? defaultValue()
    }
}

extension XPCArray {
    public subscript(index: Int, as type: XPCEndpoint.Type = XPCEndpoint.self) -> XPCEndpoint? { _XPC13Read.endpoint(_get(index)) }
    public subscript(index: Int) -> XPCEndpoint? {
        get { _XPC13Read.endpoint(_get(index)) }
        set { _set(index, newValue.map { _xpc_retain($0._ref.obj) }) }
    }
    public subscript(index: Int, as type: XPCEndpoint.Type = XPCEndpoint.self,
                     default defaultValue: @autoclosure () -> XPCEndpoint) -> XPCEndpoint {
        _XPC13Read.endpoint(_get(index)) ?? defaultValue()
    }
}

extension XPCArray {
    public subscript(index: Int, as type: AnyObject.Type) -> AnyObject? {
        @_silgen_name("$s3XPC8XPCArrayV_2asSo13OS_xpc_object_pSgSi_SoAE_pXptcig")
        get { _XPC13Read.object(_get(index)) }
    }
    public subscript(index: Int, as type: OpaquePointer) -> AnyObject? {
        @_silgen_name("$s3XPC8XPCArrayV_2asSo13OS_xpc_object_pSgSi_s13OpaquePointerVtcig")
        get { let o = _get(index); return _xpc13_is(o, type) ? _xpc13_obj(o!) : nil }
    }
    public subscript(index: Int) -> AnyObject? {
        @_silgen_name("$s3XPC8XPCArrayVySo13OS_xpc_object_pSgSicig")
        get { _XPC13Read.object(_get(index)) }
        @_silgen_name("$s3XPC8XPCArrayVySo13OS_xpc_object_pSgSicis")
        set { _set(index, newValue.map { _xpc_retain(_xpc13_ptr($0)) }) }
        @_silgen_name("$s3XPC8XPCArrayVySo13OS_xpc_object_pSgSiciM")
        _modify {
            var v = _XPC13Read.object(_get(index))
            yield &v
            _set(index, v.map { _xpc_retain(_xpc13_ptr($0)) })
        }
    }
}

extension XPCArray {
    /// acrescenta os elementos deste array no fim do outro
    public func copy(into destination: XPCArray) {
        let d = destination._o
        for i in 0..<_xpc_array_get_count(_o) {
            if let v = _xpc_array_get_value(_o, i) { _xpc_array_append_value(d, v) }
        }
    }

    public var isEmpty: Bool { _xpc_array_get_count(_o) == 0 }

    public var count: Int { _xpc_array_get_count(_o) }

    @_silgen_name("$s3XPC8XPCArrayV7forEachyyySi_So13OS_xpc_object_ptKXEKF")
    public func forEach(_ body: (_ index: Int, _ value: AnyObject) throws -> Void) rethrows {
        for (i, v) in _pairs() { try body(i, v) }
    }

    public typealias IndexValuePair = (index: Int, value: AnyObject)

    @_silgen_name("$s3XPC8XPCArrayV7forEachyyySi5index_So13OS_xpc_object_p5valuet_tKXEKF")
    public func forEach(_ body: (IndexValuePair) throws -> Void) rethrows {
        for p in _pairs() { try body(p) }
    }

    @_silgen_name("$s3XPC8XPCArrayV3mapySayxGxSi5index_So13OS_xpc_object_p5valuet_tKXEKlF")
    public func map<ReturnType>(_ transform: (IndexValuePair) throws -> ReturnType) rethrows -> [ReturnType] {
        var r: [ReturnType] = []
        for p in _pairs() { r.append(try transform(p)) }
        return r
    }

    internal func _pairs() -> [IndexValuePair] {
        var r: [IndexValuePair] = []
        for i in 0..<_xpc_array_get_count(_o) {
            if let v = _xpc_array_get_value(_o, i) { r.append((index: i, value: _xpc13_obj(v))) }
        }
        return r
    }
}

extension XPCArray: Equatable {
    public static func == (lhs: XPCArray, rhs: XPCArray) -> Bool { _xpc13_equal(lhs._o, rhs._o) }
}

extension XPCArray: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_xpc13_hash(_o)) }
}

extension XPCArray: CustomDebugStringConvertible {
    public var debugDescription: String { _xpc13_description(_o) }
}

// MARK: - XPCLiteralValue

/// um valor de literal de dicionário do XPC: o objeto XPC já montado
public struct XPCLiteralValue {
    internal let _ref: _XPCRef

    internal init(_taking o: _XO) { _ref = _XPCRef(taking: o) }

    @_silgen_name("$s3XPC15XPCLiteralValueVyACSo13OS_xpc_object_pcfC")
    public init(_ object: AnyObject) { _ref = _XPCRef(retaining: _xpc13_ptr(object)) }
    public init(_ value: String) { self.init(_taking: _XPC13Make.string(value) ?? _xpc_null_create()) }
    public init<T>(_ value: T) where T: SignedInteger { self.init(_taking: _XPC13Make.signed(value)) }
    public init<T>(_ value: T) where T: UnsignedInteger { self.init(_taking: _XPC13Make.unsigned(value)) }
    public init<T>(_ value: T) where T: BinaryFloatingPoint { self.init(_taking: _XPC13Make.float(value)) }
    public init(_ value: Bool) { self.init(_taking: _XPC13Make.bool(value)) }
    public init(_ value: XPCDictionary) { _ref = _XPCRef(retaining: value._o) }
}

extension XPCLiteralValue: ExpressibleByStringLiteral {
    public init(stringLiteral value: String) { self.init(value) }
}

extension XPCLiteralValue: ExpressibleByIntegerLiteral {
    public init(integerLiteral value: Int) { self.init(value) }
}

extension XPCLiteralValue: ExpressibleByBooleanLiteral {
    public init(booleanLiteral value: Bool) { self.init(value) }
}

extension XPCLiteralValue: ExpressibleByFloatLiteral {
    public init(floatLiteral value: Double) { self.init(value) }
}

extension XPCDictionary: ExpressibleByDictionaryLiteral {
    public typealias Key = String
    public typealias Value = XPCLiteralValue
    public init(dictionaryLiteral elements: (String, XPCLiteralValue)...) {
        self.init()
        for (k, v) in elements { k.withCString { _xpc_dictionary_set_value(_o, $0, v._ref.obj) } }
    }
}

// MARK: - XPCEndpoint

/// um endpoint do XPC (no mOS, o nome no bootstrap do serviço por onde uma sessão chega ao ouvinte)
public struct XPCEndpoint {
    internal let _ref: _XPCRef

    internal init(_retaining o: _XO) { _ref = _XPCRef(retaining: o) }
    internal init(_taking o: _XO) { _ref = _XPCRef(taking: o) }

    @_silgen_name("$s3XPC11XPCEndpointVyACSo13OS_xpc_object_pcfC")
    public init(_ endpoint: AnyObject) { _ref = _XPCRef(retaining: _xpc13_ptr(endpoint)) }

    /// o nome do serviço que o endpoint leva (nil num endpoint anônimo)
    internal var _name: String? {
        guard let c = _xpc13_connection_create_from_endpoint(_ref.obj) else { return nil }
        defer { _xpc_release(c) }
        return _xpc13_connection_get_name(c).map { String(cString: $0) }
    }
}

extension XPCEndpoint {
    public var _endpoint: AnyObject {
        @_silgen_name("$s3XPC11XPCEndpointV9_endpointSo13OS_xpc_object_pvg")
        get { _xpc13_obj(_ref.obj) }
    }
}

extension XPCEndpoint: Equatable, Hashable {
    /// dois endpoints são iguais quando levam ao mesmo serviço
    public static func == (a: XPCEndpoint, b: XPCEndpoint) -> Bool { _xpc13_endpoint_compare(a._ref.obj, b._ref.obj) == 0 }
    public func hash(into hasher: inout Hasher) { hasher.combine(_name) }
}

extension XPCEndpoint: CustomDebugStringConvertible {
    public var debugDescription: String { _xpc13_description(_ref.obj) }
}

/// como no macOS, o endpoint só se codifica pelos codificadores do XPC (as mensagens das sessões); viaja como o nome do
/// serviço e, do outro lado, vira um endpoint para o mesmo nome
extension XPCEndpoint: Codable {
    public func encode(to encoder: any Encoder) throws {
        guard encoder is _XPCEncoderImpl, let name = _name else {
            throw EncodingError.invalidValue(self, EncodingError.Context(codingPath: encoder.codingPath,
                debugDescription: "XPCEndpoint can only be encoded by an XPC encoder"))
        }
        var c = encoder.singleValueContainer()
        try c.encode(name)
    }

    public init(from decoder: any Decoder) throws {
        guard decoder is _XPCDecoderImpl else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                debugDescription: "XPCEndpoint can only be decoded by an XPC decoder"))
        }
        let name = try decoder.singleValueContainer().decode(String.self)
        guard let e = name.withCString({ _xpc13_endpoint_create_bs_named($0, 0) }) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                debugDescription: "Invalid XPC endpoint"))
        }
        self.init(_taking: e)
    }
}

extension XPCEndpoint: @unchecked Sendable {}
