// mOS — overlay Swift do CoreVideo (onda 9): os anexos tipados do macOS 27 (CVAttachmentValueRepresentable,
// CVAttachmentRawValue, as definições de chave, CVAttachmentContainer e CVAttachmentAccess). Um valor de anexo vira o
// objeto CF que o CVBuffer guarda (número, texto, dado, data, URL, espaço de cor) ou um dicionário de texto para objeto
// (os valores compostos: abertura limpa, dimensões, retângulos de máscara...), como o CoreVideo do macOS; o
// CVAttachmentAccess lê e grava direto nos anexos do CVBuffer pelo CVBufferCopyAttachment/SetAttachment do libSystem.
import CoreGraphics
import Foundation

// ---------------------------------------------------------------------------------------------- modos

public protocol CVAttachmentModePreference: Sendable {
    static var preferredMode: CVAttachmentMode { get }
}

public enum CVAttachmentModePreferenceShouldPropagate: CVAttachmentModePreference {
    @inlinable public static var preferredMode: CVAttachmentMode { .shouldPropagate }
}

public enum CVAttachmentModePreferenceShouldNotPropagate: CVAttachmentModePreference {
    @inlinable public static var preferredMode: CVAttachmentMode { .shouldNotPropagate }
}

// ---------------------------------------------------------------------------------------------- valor bruto

public protocol CVAttachmentValueRepresentable {
    static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> Self?
    var rawAttachmentValueRepresentation: CVAttachmentRawValue { get }
}

/// O valor de um anexo antes de virar um tipo Swift: um objeto CF só, ou um dicionário de texto para objeto CF.
public struct CVAttachmentRawValue: Equatable, ExpressibleByDictionaryLiteral {
    enum Armazenamento {
        case unico(AnyObject)
        case chaves([String: AnyObject])
    }
    var armazenamento: Armazenamento

    public typealias Key = String
    public typealias Value = (any CVAttachmentValueRepresentable)?

    public init() { armazenamento = .chaves([:]) }
    init(_objeto: AnyObject) { armazenamento = .unico(_objeto) }
    init(_chaves: [String: AnyObject]) { armazenamento = .chaves(_chaves) }

    public init(dictionaryLiteral elements: (String, (any CVAttachmentValueRepresentable)?)...) {
        var d: [String: AnyObject] = [:]
        for (k, v) in elements {
            if let v, let o = v.rawAttachmentValueRepresentation._objetoCF { d[k] = o }
        }
        armazenamento = .chaves(d)
    }

    /// o objeto CF que vai para o CVBuffer (o dicionário composto vira um NSDictionary)
    var _objetoCF: AnyObject? {
        switch armazenamento {
        case .unico(let o): return o
        case .chaves(let d): return d as NSDictionary
        }
    }
    /// as entradas, de um valor composto ou de um dicionário CF lido do CVBuffer
    var _chaves: [String: AnyObject]? {
        switch armazenamento {
        case .chaves(let d): return d
        case .unico(let o):
            guard let dic = o as? NSDictionary else { return nil }
            var d: [String: AnyObject] = [:]
            for (k, v) in dic {
                guard let ks = k as? String else { return nil }
                d[ks] = v as AnyObject
            }
            return d
        }
    }

    public subscript<V: CVAttachmentValueRepresentable>(key: String, as type: V.Type = V.self) -> V? {
        get {
            guard let o = _chaves?[key] else { return nil }
            return V.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: o))
        }
        set {
            var d = _chaves ?? [:]
            d[key] = newValue?.rawAttachmentValueRepresentation._objetoCF
            armazenamento = .chaves(d)
        }
    }

    public static func == (a: CVAttachmentRawValue, b: CVAttachmentRawValue) -> Bool {
        switch (a.armazenamento, b.armazenamento) {
        case (.unico(let x), .unico(let y)): return _cvIguais(x, y)
        case (.chaves(let x), .chaves(let y)):
            return x.count == y.count && x.allSatisfy { k, v in y[k].map { _cvIguais(v, $0) } ?? false }
        default: return false
        }
    }
}

/// igualdade de objetos CF (CFEqual), como o CoreVideo compara os anexos
func _cvIguais(_ a: AnyObject, _ b: AnyObject) -> Bool {
    CFEqual(a as CFTypeRef, b as CFTypeRef)
}

/// os objetos de um NSArray, um a um
func _cvItens(_ a: NSArray) -> [Any] {
    var r: [Any] = []
    r.reserveCapacity(a.count)
    for i in 0..<a.count { r.append(a.object(at: i)) }
    return r
}

/// um NSSet com os objetos dados (o Foundation do mOS não tem NSSet(array:))
func _cvConjunto(_ objs: [AnyObject]) -> NSSet {
    objs.withUnsafeBufferPointer { b in
        b.withMemoryRebound(to: AnyObject.self) { NSSet(objects: $0.baseAddress, count: $0.count) }
    }
}

/// número do CF (NSNumber) para um tipo numérico do Swift, sem passar pelo `as?` com perda
func _cvNumero<T>(_ o: AnyObject, _ t: T.Type) -> T? {
    guard let n = o as? NSNumber else { return nil }
    switch t {
    case is Bool.Type: return n.boolValue as? T
    case is Int.Type: return n.intValue as? T
    case is Int8.Type: return n.int8Value as? T
    case is Int16.Type: return n.int16Value as? T
    case is Int32.Type: return n.int32Value as? T
    case is Int64.Type: return n.int64Value as? T
    case is UInt.Type: return n.uintValue as? T
    case is UInt8.Type: return n.uint8Value as? T
    case is UInt16.Type: return n.uint16Value as? T
    case is UInt32.Type: return n.uint32Value as? T
    case is UInt64.Type: return n.uint64Value as? T
    case is Float.Type: return n.floatValue as? T
    case is Double.Type: return n.doubleValue as? T
    case is CGFloat.Type: return CGFloat(n.doubleValue) as? T
    default: return nil
    }
}

/// Os tipos cujo anexo é o próprio objeto CF com que fazem ponte (números, texto, dados, datas, URL, UUID, espaço de
/// cor). No macOS ele é SPI; aqui fica público porque o Swift não deixa uma conformidade pública usar um protocolo SPI.
public protocol CVImplicitAttachmentValueRepresentable: CVAttachmentValueRepresentable {}

extension CVImplicitAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> Self? {
        guard case .unico(let o) = repr.armazenamento else { return nil }
        if let n = _cvNumero(o, Self.self) { return n }
        return o as? Self
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        CVAttachmentRawValue(_objeto: self as AnyObject)
    }
}

extension RawRepresentable where RawValue: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> Self? {
        RawValue.makeFromRawAttachmentValue(repr).flatMap(Self.init(rawValue:))
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        rawValue.rawAttachmentValueRepresentation
    }
}

extension CGColorSpace: CVAttachmentValueRepresentable {}
extension CGColorSpace: CVImplicitAttachmentValueRepresentable {}

extension CGSize: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CGSize? {
        guard let w = repr["Width", as: Double.self], let h = repr["Height", as: Double.self] else { return nil }
        return CGSize(width: w, height: h)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["Width": Double(width), "Height": Double(height)]
    }
}

extension CGRect: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CGRect? {
        guard let x = repr["X", as: Double.self], let y = repr["Y", as: Double.self],
              let w = repr["Width", as: Double.self], let h = repr["Height", as: Double.self] else { return nil }
        return CGRect(x: x, y: y, width: w, height: h)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["X": Double(origin.x), "Y": Double(origin.y), "Width": Double(size.width), "Height": Double(size.height)]
    }
}

extension Array: CVAttachmentValueRepresentable where Element: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> [Element]? {
        guard case .unico(let o) = repr.armazenamento, let a = o as? [Any] else { return nil }
        var r: [Element] = []
        r.reserveCapacity(a.count)
        for x in a {
            guard let e = Element.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: x as AnyObject)) else { return nil }
            r.append(e)
        }
        return r
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        CVAttachmentRawValue(_objeto: compactMap { $0.rawAttachmentValueRepresentation._objetoCF } as NSArray)
    }
}

extension Set: CVAttachmentValueRepresentable where Element: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> Set<Element>? {
        guard case .unico(let o) = repr.armazenamento else { return nil }
        let itens: [Any]
        if let s = o as? NSSet { itens = _cvItens(s.allObjects) } else if let a = o as? [Any] { itens = a } else { return nil }
        var r = Set<Element>()
        for x in itens {
            guard let e = Element.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: x as AnyObject)) else { return nil }
            r.insert(e)
        }
        return r
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        CVAttachmentRawValue(_objeto: _cvConjunto(compactMap { $0.rawAttachmentValueRepresentation._objetoCF }))
    }
}

extension Dictionary: CVAttachmentValueRepresentable where Key: CVAttachmentValueRepresentable, Value: CVAttachmentValueRepresentable {
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> [Key: Value]? {
        var pares: [(AnyObject, AnyObject)] = []
        switch repr.armazenamento {
        case .chaves(let d): pares = d.map { ($0.key as NSString, $0.value) }
        case .unico(let o):
            guard let dic = o as? NSDictionary else { return nil }
            for (k, v) in dic { pares.append((k as AnyObject, v as AnyObject)) }
        }
        var r: [Key: Value] = [:]
        for (k, v) in pares {
            guard let kk = Key.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: k)),
                  let vv = Value.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: v)) else { return nil }
            r[kk] = vv
        }
        return r
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        var texto: [String: AnyObject] = [:]
        let todos = NSMutableDictionary()
        var soTexto = true
        for (k, v) in self {
            guard let ko = k.rawAttachmentValueRepresentation._objetoCF,
                  let vo = v.rawAttachmentValueRepresentation._objetoCF else { continue }
            if let ks = ko as? String { texto[ks] = vo } else { soTexto = false }
            todos.setObject(vo, forKey: ko as! NSCopying)
        }
        return soTexto ? CVAttachmentRawValue(_chaves: texto) : CVAttachmentRawValue(_objeto: todos)
    }
}

extension Bool: CVAttachmentValueRepresentable {}
extension Int: CVAttachmentValueRepresentable {}
extension Int8: CVAttachmentValueRepresentable {}
extension Int16: CVAttachmentValueRepresentable {}
extension Int32: CVAttachmentValueRepresentable {}
extension Int64: CVAttachmentValueRepresentable {}
extension UInt: CVAttachmentValueRepresentable {}
extension UInt8: CVAttachmentValueRepresentable {}
extension UInt16: CVAttachmentValueRepresentable {}
extension UInt32: CVAttachmentValueRepresentable {}
extension UInt64: CVAttachmentValueRepresentable {}
extension Float: CVAttachmentValueRepresentable {}
extension Double: CVAttachmentValueRepresentable {}
extension CGFloat: CVAttachmentValueRepresentable {}
extension URL: CVAttachmentValueRepresentable {}
extension Date: CVAttachmentValueRepresentable {}
extension String: CVAttachmentValueRepresentable {}
extension Data: CVAttachmentValueRepresentable {}
extension UUID: CVAttachmentValueRepresentable {}

extension Bool: CVImplicitAttachmentValueRepresentable {}
extension Int: CVImplicitAttachmentValueRepresentable {}
extension Int8: CVImplicitAttachmentValueRepresentable {}
extension Int16: CVImplicitAttachmentValueRepresentable {}
extension Int32: CVImplicitAttachmentValueRepresentable {}
extension Int64: CVImplicitAttachmentValueRepresentable {}
extension UInt: CVImplicitAttachmentValueRepresentable {}
extension UInt8: CVImplicitAttachmentValueRepresentable {}
extension UInt16: CVImplicitAttachmentValueRepresentable {}
extension UInt32: CVImplicitAttachmentValueRepresentable {}
extension UInt64: CVImplicitAttachmentValueRepresentable {}
extension Float: CVImplicitAttachmentValueRepresentable {}
extension Double: CVImplicitAttachmentValueRepresentable {}
extension CGFloat: CVImplicitAttachmentValueRepresentable {}
extension URL: CVImplicitAttachmentValueRepresentable {}
extension Date: CVImplicitAttachmentValueRepresentable {}
extension String: CVImplicitAttachmentValueRepresentable {}
extension Data: CVImplicitAttachmentValueRepresentable {}
extension UUID: CVImplicitAttachmentValueRepresentable {}

// ---------------------------------------------------------------------------------------------- definições de chave

public struct CVAttachmentKeyDefinition<ModePreference: CVAttachmentModePreference, Value: CVAttachmentValueRepresentable>:
    Hashable, Sendable, ExpressibleByStringLiteral {
    public var rawValue: String
    public init(_ rawValue: String) { self.rawValue = rawValue }
    public init(stringLiteral rawValue: String) { self.rawValue = rawValue }
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias StringLiteralType = String
    public typealias UnicodeScalarLiteralType = String
}

public struct CVAttachmentKeyDefinitionWithDefault<ModePreference: CVAttachmentModePreference,
                                                   Value: CVAttachmentValueRepresentable & Equatable & Sendable>:
    Sendable, Equatable {
    public var rawValue: String
    public var defaultValue: Value
    public init(_ rawValue: String, default defaultValue: Value) {
        self.rawValue = rawValue
        self.defaultValue = defaultValue
    }
}

extension CVAttachmentKeyDefinitionWithDefault: Hashable where Value: Hashable {}

public struct CVAttachmentCompositeKeyDefinition<ModePreference: CVAttachmentModePreference, Value: CVAttachmentValueRepresentable>:
    Hashable, Sendable, ExpressibleByArrayLiteral {
    public var rawValues: [String]
    public init(_ rawValues: String...) { self.rawValues = rawValues }
    public init(arrayLiteral rawValues: String...) { self.rawValues = rawValues }
    public typealias ArrayLiteralElement = String
}

public protocol CVAttachmentKeyDefinitions {
    typealias ShouldPropagate = CVAttachmentModePreferenceShouldPropagate
    typealias ShouldNotPropagate = CVAttachmentModePreferenceShouldNotPropagate
    typealias Key = CVAttachmentKeyDefinition
    typealias KeyWithDefault = CVAttachmentKeyDefinitionWithDefault
    typealias CompositeKey = CVAttachmentCompositeKeyDefinition
}

// ---------------------------------------------------------------------------------------------- armazém comum

/// o que o contêiner e o acesso ao CVBuffer têm em comum: ler, gravar e apagar um objeto CF por chave e modo
protocol _CVAnexos: ~Copyable, ~Escapable {
    func _ler(_ chave: String) -> (AnyObject, CVAttachmentMode)?
    mutating func _gravar(_ chave: String, _ valor: AnyObject?, _ modo: CVAttachmentMode)
}

extension _CVAnexos where Self: ~Copyable, Self: ~Escapable {
    func _valor<V: CVAttachmentValueRepresentable>(_ chave: String) -> V? {
        guard let (o, _) = _ler(chave) else { return nil }
        return V.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: o))
    }
    mutating func _definir<V: CVAttachmentValueRepresentable>(_ chave: String, _ v: V?, _ modo: CVAttachmentMode) {
        _gravar(chave, v?.rawAttachmentValueRepresentation._objetoCF, modo)
    }
    func _composto<V: CVAttachmentValueRepresentable>(_ chaves: [String]) -> V? {
        var d: [String: AnyObject] = [:]
        for k in chaves { if let (o, _) = _ler(k) { d[k] = o } }
        if d.isEmpty { return nil }
        return V.makeFromRawAttachmentValue(CVAttachmentRawValue(_chaves: d))
    }
    mutating func _definirComposto<V: CVAttachmentValueRepresentable>(_ chaves: [String], _ v: V?, _ modo: CVAttachmentMode) {
        let d = v?.rawAttachmentValueRepresentation._chaves ?? [:]
        for k in chaves { _gravar(k, d[k], modo) }
    }
    func _bruto<V: CVAttachmentValueRepresentable>(_ chave: String, _ t: V.Type) -> (value: V, mode: CVAttachmentMode)? {
        guard let (o, m) = _ler(chave),
              let v = V.makeFromRawAttachmentValue(CVAttachmentRawValue(_objeto: o)) else { return nil }
        return (v, m)
    }
    mutating func _definirBruto<V: CVAttachmentValueRepresentable>(_ chave: String, _ par: (value: V, mode: CVAttachmentMode)?) {
        _gravar(chave, par?.value.rawAttachmentValueRepresentation._objetoCF, par?.mode ?? .shouldPropagate)
    }
}

// ---------------------------------------------------------------------------------------------- contêiner

@dynamicMemberLookup
public struct CVAttachmentContainer<Keys: CVAttachmentKeyDefinitions>: @unchecked Sendable, Equatable, _CVAnexos {
    var propagados: [String: AnyObject]
    var naoPropagados: [String: AnyObject]

    public init(propagated: [String: any CVAttachmentValueRepresentable] = [:],
                nonPropagated: [String: any CVAttachmentValueRepresentable] = [:]) {
        propagados = propagated.compactMapValues { $0.rawAttachmentValueRepresentation._objetoCF }
        naoPropagados = nonPropagated.compactMapValues { $0.rawAttachmentValueRepresentation._objetoCF }
    }
    init(_propagados: [String: AnyObject], _naoPropagados: [String: AnyObject]) {
        propagados = _propagados
        naoPropagados = _naoPropagados
    }

    func _ler(_ chave: String) -> (AnyObject, CVAttachmentMode)? {
        if let o = propagados[chave] { return (o, .shouldPropagate) }
        if let o = naoPropagados[chave] { return (o, .shouldNotPropagate) }
        return nil
    }
    mutating func _gravar(_ chave: String, _ valor: AnyObject?, _ modo: CVAttachmentMode) {
        propagados[chave] = nil
        naoPropagados[chave] = nil
        guard let valor else { return }
        if modo == .shouldPropagate { propagados[chave] = valor } else { naoPropagados[chave] = valor }
    }

    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinition<ModePreference, Value>>) -> Value? {
        get { _valor(Keys.self[keyPath: keyPath].rawValue) }
        set { _definir(Keys.self[keyPath: keyPath].rawValue, newValue, ModePreference.preferredMode) }
    }
    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinitionWithDefault<ModePreference, Value>>) -> Value {
        get {
            let k = Keys.self[keyPath: keyPath]
            return _valor(k.rawValue) ?? k.defaultValue
        }
        set {
            // o valor padrão não é gravado: a chave some, como no CoreVideo do macOS
            let k = Keys.self[keyPath: keyPath]
            _definir(k.rawValue, newValue == k.defaultValue ? nil : newValue, ModePreference.preferredMode)
        }
    }
    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentCompositeKeyDefinition<ModePreference, Value>>) -> Value? {
        get { _composto(Keys.self[keyPath: keyPath].rawValues) }
        set { _definirComposto(Keys.self[keyPath: keyPath].rawValues, newValue, ModePreference.preferredMode) }
    }
    public subscript<Value: CVAttachmentValueRepresentable>(rawKey: String, as type: Value.Type = Value.self) -> (value: Value, mode: CVAttachmentMode)? {
        get { _bruto(rawKey, type) }
        set { _definirBruto(rawKey, newValue) }
    }

    public mutating func update(from other: CVAttachmentContainer<Keys>) {
        for (k, v) in other.propagados { _gravar(k, v, .shouldPropagate) }
        for (k, v) in other.naoPropagados { _gravar(k, v, .shouldNotPropagate) }
    }
    public mutating func removeAll() {
        propagados = [:]
        naoPropagados = [:]
    }
    public func attachedMode(of key: String) -> CVAttachmentMode? { _ler(key)?.1 }
    public func attachedMode(of keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinition<some CVAttachmentModePreference, some CVAttachmentValueRepresentable>>) -> CVAttachmentMode? {
        _ler(Keys.self[keyPath: keyPath].rawValue)?.1
    }
    public func attachedMode(of keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinitionWithDefault<some CVAttachmentModePreference, some CVAttachmentValueRepresentable & Equatable & Sendable>>) -> CVAttachmentMode? {
        _ler(Keys.self[keyPath: keyPath].rawValue)?.1
    }

    public static func == (a: CVAttachmentContainer<Keys>, b: CVAttachmentContainer<Keys>) -> Bool {
        _cvIguais(a.propagados as NSDictionary, b.propagados as NSDictionary)
            && _cvIguais(a.naoPropagados as NSDictionary, b.naoPropagados as NSDictionary)
    }
}

// ---------------------------------------------------------------------------------------------- acesso ao CVBuffer

/// Os anexos de um CVBuffer vivo, lidos e gravados direto nele; não escapa do buffer de que veio.
@dynamicMemberLookup
public struct CVAttachmentAccess<Keys: CVAttachmentKeyDefinitions>: ~Escapable, ~Copyable, _CVAnexos {
    let buffer: CVBuffer

    @_lifetime(immortal)
    init(_buffer: CVBuffer) { buffer = _buffer }

    func _ler(_ chave: String) -> (AnyObject, CVAttachmentMode)? {
        var modo = CVAttachmentMode.shouldPropagate
        guard let o = CVBufferCopyAttachment(buffer, chave as CFString, &modo) else { return nil }
        return (o as AnyObject, modo)
    }
    @_lifetime(self: copy self)
    mutating func _gravar(_ chave: String, _ valor: AnyObject?, _ modo: CVAttachmentMode) {
        if let valor {
            CVBufferSetAttachment(buffer, chave as CFString, valor as CFTypeRef, modo)
        } else {
            CVBufferRemoveAttachment(buffer, chave as CFString)
        }
    }

    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinition<ModePreference, Value>>) -> Value? {
        get { _valor(Keys.self[keyPath: keyPath].rawValue) }
        @_lifetime(self: copy self)
        set { _definir(Keys.self[keyPath: keyPath].rawValue, newValue, ModePreference.preferredMode) }
    }
    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinitionWithDefault<ModePreference, Value>>) -> Value {
        get {
            let k = Keys.self[keyPath: keyPath]
            return _valor(k.rawValue) ?? k.defaultValue
        }
        @_lifetime(self: copy self)
        set {
            let k = Keys.self[keyPath: keyPath]
            _definir(k.rawValue, newValue == k.defaultValue ? nil : newValue, ModePreference.preferredMode)
        }
    }
    public subscript<ModePreference, Value>(dynamicMember keyPath: KeyPath<Keys.Type, CVAttachmentCompositeKeyDefinition<ModePreference, Value>>) -> Value? {
        get { _composto(Keys.self[keyPath: keyPath].rawValues) }
        @_lifetime(self: copy self)
        set { _definirComposto(Keys.self[keyPath: keyPath].rawValues, newValue, ModePreference.preferredMode) }
    }
    public subscript<Value: CVAttachmentValueRepresentable>(rawKey: String, as type: Value.Type = Value.self) -> (value: Value, mode: CVAttachmentMode)? {
        get { _bruto(rawKey, type) }
        @_lifetime(self: copy self)
        set { _definirBruto(rawKey, newValue) }
    }

    /// uma cópia dos anexos, desligada do buffer
    public func copy() -> CVAttachmentContainer<Keys> {
        func dic(_ m: CVAttachmentMode) -> [String: AnyObject] {
            guard let d = CVBufferCopyAttachments(buffer, m) as NSDictionary? else { return [:] }
            var r: [String: AnyObject] = [:]
            for (k, v) in d { if let ks = k as? String { r[ks] = v as AnyObject } }
            return r
        }
        return CVAttachmentContainer(_propagados: dic(.shouldPropagate), _naoPropagados: dic(.shouldNotPropagate))
    }
    @_lifetime(self: copy self)
    public mutating func propagate(from other: borrowing CVAttachmentAccess<Keys>) {
        CVBufferPropagateAttachments(other.buffer, buffer)
    }
    @_lifetime(self: copy self)
    public mutating func update(from store: CVAttachmentContainer<Keys>) {
        for (k, v) in store.propagados { _gravar(k, v, .shouldPropagate) }
        for (k, v) in store.naoPropagados { _gravar(k, v, .shouldNotPropagate) }
    }
    @_lifetime(self: copy self)
    public mutating func removeAll() {
        CVBufferRemoveAllAttachments(buffer)
    }
    public func attachedMode(of key: String) -> CVAttachmentMode? { _ler(key)?.1 }
    public func attachedMode(of keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinition<some CVAttachmentModePreference, some CVAttachmentValueRepresentable>>) -> CVAttachmentMode? {
        _ler(Keys.self[keyPath: keyPath].rawValue)?.1
    }
    public func attachedMode(of keyPath: KeyPath<Keys.Type, CVAttachmentKeyDefinitionWithDefault<some CVAttachmentModePreference, some CVAttachmentValueRepresentable & Equatable & Sendable>>) -> CVAttachmentMode? {
        _ler(Keys.self[keyPath: keyPath].rawValue)?.1
    }
}

// as coleções também são implícitas no macOS: o anexo é o CFArray, o CFSet ou o CFDictionary com que fazem ponte (as
// implementações de cima, que convertem elemento a elemento, continuam sendo as testemunhas)
extension Array: CVImplicitAttachmentValueRepresentable where Element: CVAttachmentValueRepresentable {}
extension Set: CVImplicitAttachmentValueRepresentable where Element: CVAttachmentValueRepresentable {}
extension Dictionary: CVImplicitAttachmentValueRepresentable where Key: CVAttachmentValueRepresentable, Value: CVAttachmentValueRepresentable {}
