// USDKit (onda 10, parte B): USDValue, USDValueProtocol, USDArray e USDToken.
//
// O USDValue é a caixa de valor do USD (o VtValue do OpenUSD): guarda um valor de qualquer tipo que conforma a
// USDValueProtocol, ou um USDArray desses tipos. Int e UInt são guardados como Int64/UInt64, como o USD guarda
// int64/uint64; os outros tipos ficam como estão. Um valor só "segura" o tipo exato (como o VtValue::IsHolding).
//
// O armazenamento das camadas, dos prims e dos atributos é da parte A (USDKitOnda10A*.swift); daqui só se chama o
// contrato interno dela (_mosValor/_mosDefinir no atributo, _mosCampo/_mosDefinirCampo na camada e na spec,
// _mosMetadado/_mosDefinirMetadado no objeto e no stage).

import Foundation

// MARK: - Contratos internos dos valores

/// Valor usado quando uma leitura de campo não acha nada e não recebeu valor padrão.
internal protocol _MOSValorPadrao {
    static var _mosPadrao: Self { get }
}

/// Nome do tipo no USD ("float3", "token", "matrix4d"...), usado no USDValue.typeName.
internal protocol _MOSNomeTipoUSD {
    static var _mosNomeUSD: String { get }
}

/// Uma caixa que guarda um USDArray (para isArray, arrayCount, typeName e ==).
internal protocol _MOSCaixaArray {
    var _mosContagem: Int { get }
    var _mosNomeUSDArray: String { get }
    func _mosIgual(_ outro: Any) -> Bool
}

/// Tipos que sabem se comparar com outra caixa (para os tipos que não são Hashable).
internal protocol _MOSIgualavel {
    func _mosIgual(_ outro: Any) -> Bool
}

internal func _mosNomeDoTipo(_ tipo: Any.Type) -> String {
    if let t = tipo as? any _MOSNomeTipoUSD.Type { return t._mosNomeUSD }
    if let t = tipo as? any _USDNomeTipo.Type { return t._mosNomeTipo }
    return String(describing: tipo)
}

internal func _mosCaixasIguais(_ a: Any?, _ b: Any?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case (nil, _), (_, nil): return false
    case let (x?, y?):
        if let ax = x as? _MOSCaixaArray { return ax._mosIgual(y) }
        if let ix = x as? _MOSIgualavel { return ix._mosIgual(y) }
        if type(of: x) != type(of: y) { return false }
        if let hx = x as? AnyHashable, let hy = y as? AnyHashable { return hx == hy }
        return String(describing: x) == String(describing: y)
    }
}

/// Funções comuns de leitura e gravação que as conformidades de cada tipo usam.
internal enum _MOSV {
    // Caixa escalar.
    static func empacotar<T>(_ v: T) -> USDValue {
        if let i = v as? Int { return USDValue(_mosCaixa: Int64(i)) }
        if let u = v as? UInt { return USDValue(_mosCaixa: UInt64(u)) }
        return USDValue(_mosCaixa: v)
    }

    static func extrair<T>(_ caixa: Any?, _ tipo: T.Type) -> T? {
        guard let caixa else { return nil }
        if T.self == Int.self, let i = caixa as? Int64 { return Int(truncatingIfNeeded: i) as? T }
        if T.self == UInt.self, let u = caixa as? UInt64 { return UInt(truncatingIfNeeded: u) as? T }
        return caixa as? T
    }

    static func segura<T>(_ v: USDValue, _ tipo: T.Type) -> Bool { extrair(v._mosCaixa, tipo) != nil }

    static func obter<T: USDValueProtocol>(_ v: USDValue) -> T {
        if let x = extrair(v._mosCaixa, T.self) { return x }
        return padrao(T.self)
    }

    static func padrao<T>(_ tipo: T.Type) -> T {
        if let p = tipo as? any _MOSValorPadrao.Type, let v = p._mosPadrao as? T { return v }
        // Sem valor padrão conhecido (um tipo de fora): o USD devolve o valor construído por padrão; aqui não há
        // como construí-lo, então isso só acontece com uma caixa vazia lida sem verificar isHolding.
        preconditionFailure("USDValue: o valor não guarda \(tipo)")
    }

    // Caixa de array.
    static func empacotarArray<E>(_ a: USDArray<E>) -> USDValue {
        if E.self == Int.self, let x = a as? USDArray<Int> {
            return USDValue(_mosCaixa: USDArray<Int64>(_mosElementos: x._mosElementos.map { Int64($0) }))
        }
        if E.self == UInt.self, let x = a as? USDArray<UInt> {
            return USDValue(_mosCaixa: USDArray<UInt64>(_mosElementos: x._mosElementos.map { UInt64($0) }))
        }
        return USDValue(_mosCaixa: a)
    }

    static func extrairArray<E>(_ v: USDValue, _ tipo: E.Type = E.self) -> USDArray<E>? {
        guard let c = v._mosCaixa else { return nil }
        if E.self == Int.self, let x = c as? USDArray<Int64> {
            return USDArray<Int>(_mosElementos: x._mosElementos.map { Int(truncatingIfNeeded: $0) }) as? USDArray<E>
        }
        if E.self == UInt.self, let x = c as? USDArray<UInt64> {
            return USDArray<UInt>(_mosElementos: x._mosElementos.map { UInt(truncatingIfNeeded: $0) }) as? USDArray<E>
        }
        return c as? USDArray<E>
    }

    // Atributo.
    static func ler<T: USDValueProtocol>(_ a: USDPrim.Attribute, _ t: USDStage.TimeCode) -> T? {
        guard let v = a._mosValor(at: t), T._isHolding(v) else { return nil }
        return T._get(v)
    }

    static func gravar<T: USDValueProtocol>(_ x: T, _ a: USDPrim.Attribute, _ t: USDStage.TimeCode) -> Bool {
        a._mosDefinir(x._set(), at: t)
    }

    static func lerArray<E: USDValueProtocol>(_ a: USDPrim.Attribute, _ t: USDStage.TimeCode) -> USDArray<E>? {
        guard let v = a._mosValor(at: t) else { return nil }
        return extrairArray(v)
    }

    static func gravarArray<E: USDValueProtocol>(_ x: USDArray<E>, _ a: USDPrim.Attribute, _ t: USDStage.TimeCode) -> Bool {
        a._mosDefinir(empacotarArray(x), at: t)
    }

    // Camada (campo de uma spec pelo caminho).
    static func ler<T: USDValueProtocol>(_ l: USDLayer, _ p: USDLayer.Path, _ n: USDToken, _ d: T?) -> T {
        if let v = l._mosCampo(path: p, nome: n), T._isHolding(v) { return T._get(v) }
        return d ?? padrao(T.self)
    }

    static func gravar<T: USDValueProtocol>(_ x: T, _ l: USDLayer, _ p: USDLayer.Path, _ n: USDToken) {
        l._mosDefinirCampo(path: p, nome: n, x._set())
    }

    static func lerArray<E: USDValueProtocol>(_ l: USDLayer, _ p: USDLayer.Path, _ n: USDToken, _ d: USDArray<E>?) -> USDArray<E> {
        if let v = l._mosCampo(path: p, nome: n), let a: USDArray<E> = extrairArray(v) { return a }
        return d ?? USDArray<E>()
    }

    static func gravarArray<E: USDValueProtocol>(_ x: USDArray<E>, _ l: USDLayer, _ p: USDLayer.Path, _ n: USDToken) {
        l._mosDefinirCampo(path: p, nome: n, empacotarArray(x))
    }

    // Spec.
    static func ler<T: USDValueProtocol>(_ s: USDLayer.Spec, _ n: USDToken, _ d: T?) -> T {
        if let v = s._mosCampo(n), T._isHolding(v) { return T._get(v) }
        return d ?? padrao(T.self)
    }

    static func gravar<T: USDValueProtocol>(_ x: T, _ s: USDLayer.Spec, _ n: USDToken) -> Bool {
        s._mosDefinirCampo(n, x._set())
    }

    static func lerArray<E: USDValueProtocol>(_ s: USDLayer.Spec, _ n: USDToken, _ d: USDArray<E>?) -> USDArray<E> {
        if let v = s._mosCampo(n), let a: USDArray<E> = extrairArray(v) { return a }
        return d ?? USDArray<E>()
    }

    static func gravarArray<E: USDValueProtocol>(_ x: USDArray<E>, _ s: USDLayer.Spec, _ n: USDToken) -> Bool {
        s._mosDefinirCampo(n, empacotarArray(x))
    }

    // Metadados (do objeto ou do stage; keyPath nil é a chave inteira).
    static func meta<T: USDValueProtocol>(_ o: USDStage.Object, _ k: USDToken, _ kp: USDToken?) -> T? {
        guard let v = o._mosMetadado(k, keyPath: kp), T._isHolding(v) else { return nil }
        return T._get(v)
    }

    static func definirMeta<T: USDValueProtocol>(_ o: USDStage.Object, _ k: USDToken, _ kp: USDToken?, _ x: T) -> Bool {
        o._mosDefinirMetadado(k, keyPath: kp, x._set())
    }

    static func meta<T: USDValueProtocol>(_ s: USDStage, _ k: USDToken, _ kp: USDToken?) -> T? {
        guard let v = s._mosMetadado(k, keyPath: kp), T._isHolding(v) else { return nil }
        return T._get(v)
    }

    static func definirMeta<T: USDValueProtocol>(_ s: USDStage, _ k: USDToken, _ kp: USDToken?, _ x: T) -> Bool {
        s._mosDefinirMetadado(k, keyPath: kp, x._set())
    }

    // Formatação dos números como o Gf imprime (o inteiro sem ".0").
    static func numero(_ d: Double) -> String {
        if d.isNaN { return "nan" }
        if d.isInfinite { return d < 0 ? "-inf" : "inf" }
        if d == d.rounded(), abs(d) < 1e15 { return String(Int64(d)) }
        return "\(d)"
    }

    static func numero(_ f: Float) -> String {
        if f.isNaN { return "nan" }
        if f.isInfinite { return f < 0 ? "-inf" : "inf" }
        if f == f.rounded(), abs(f) < 1e7 { return String(Int64(f)) }
        return "\(f)"
    }

    static func tupla(_ partes: [String]) -> String { "(" + partes.joined(separator: ", ") + ")" }
}

// MARK: - USDValue

public struct USDValue: Equatable {
    internal let _mosCaixa: Any?

    internal init(_mosCaixa: Any?) { self._mosCaixa = _mosCaixa }

    public init() { self._mosCaixa = nil }

    public init<T>(_ value: T) where T: USDValueProtocol {
        self = value._set()
    }

    public func value<T>(as type: T.Type = T.self) -> T? where T: USDValueProtocol {
        T._isHolding(self) ? T._get(self) : nil
    }

    public func unsafeValue<T>(assumingType type: T.Type = T.self) -> T where T: USDValueProtocol {
        T._get(self)
    }

    public func isHolding<T>(_ type: T.Type) -> Bool where T: USDValueProtocol {
        T._isHolding(self)
    }

    public var typeName: String {
        guard let c = _mosCaixa else { return "" }
        if let a = c as? _MOSCaixaArray { return a._mosNomeUSDArray }
        return _mosNomeDoTipo(type(of: c))
    }

    public var isArray: Bool { _mosCaixa is _MOSCaixaArray }

    public var arrayCount: Int? { (_mosCaixa as? _MOSCaixaArray)?._mosContagem }

    public var isEmpty: Bool { _mosCaixa == nil }

    public static func == (lhs: USDValue, rhs: USDValue) -> Bool {
        _mosCaixasIguais(lhs._mosCaixa, rhs._mosCaixa)
    }
}

// MARK: - USDValueProtocol

public protocol USDValueProtocol {
    static func _isHolding(_ value: USDValue) -> Bool
    static func _get(_ value: USDValue) -> Self
    func _set() -> USDValue
    static func _makeArray() -> USDArray<Self>
    func _appendTo(_ array: inout USDArray<Self>)
    static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Self>)
    static func _getElement(from array: USDArray<Self>, at index: Int) -> Self
    static func _arrayCount(_ array: USDArray<Self>) -> Int
    static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Self>?
    static func _writeArray(_ array: USDArray<Self>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool
    static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Self>?) -> USDArray<Self>
    static func _writeArray(_ array: USDArray<Self>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken)
    static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Self>?) -> USDArray<Self>
    static func _writeArray(_ array: USDArray<Self>, to spec: USDLayer.Spec, name: USDToken) -> Bool
    static var _arrayValueType: USDPrim.Attribute.ValueType { get }
}

extension USDValueProtocol {
    public static func _reserveCapacity(_ minimumCapacity: Int, in array: inout USDArray<Self>) {
        array._mosElementos.reserveCapacity(minimumCapacity)
    }

    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<Self>? {
        _MOSV.lerArray(attribute, time)
    }

    public static func _writeArray(_ array: USDArray<Self>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        _MOSV.gravarArray(array, attribute, time)
    }

    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Self>?) -> USDArray<Self> {
        _MOSV.lerArray(layer, path, fieldName, defaultValue)
    }

    public static func _writeArray(_ array: USDArray<Self>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        _MOSV.gravarArray(array, layer, path, fieldName)
    }

    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Self>?) -> USDArray<Self> {
        _MOSV.lerArray(spec, name, defaultValue)
    }

    public static func _writeArray(_ array: USDArray<Self>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        _MOSV.gravarArray(array, spec, name)
    }

    /// Sem tipo de atributo próprio (Matrix4f, Int8, os tipos de lista...), o array não tem tipo de atributo.
    public static var _arrayValueType: USDPrim.Attribute.ValueType {
        if let t = Self.self as? any USDPrim.Attribute.Value.Type { return t.valueType.array }
        return .invalid
    }
}

// MARK: - USDArray

public struct USDArray<Element> where Element: USDValueProtocol {
    internal var _mosElementos: [Element]

    internal init(_mosElementos: [Element]) { self._mosElementos = _mosElementos }

    public init() { self._mosElementos = [] }

    public init(_ s: some Sequence<Element>) { self._mosElementos = Array(s) }
}

extension USDArray {
    public mutating func append(_ newElement: Element) {
        newElement._appendTo(&self)
    }
}

extension USDArray: Sendable where Element: Sendable {}

extension USDArray: RandomAccessCollection {
    public var startIndex: Int { 0 }

    public var endIndex: Int { Element._arrayCount(self) }

    public subscript(index: Int) -> Element {
        precondition(index >= 0 && index < _mosElementos.count, "USDArray: índice fora do intervalo")
        return Element._getElement(from: self, at: index)
    }

    public func index(after i: Int) -> Int { i + 1 }

    public func index(before i: Int) -> Int { i - 1 }
}

extension USDArray: ExpressibleByArrayLiteral {
    public init(arrayLiteral: Element...) { self._mosElementos = arrayLiteral }
}

// Int e UInt não dizem a largura do tipo do USD (int ou int64): o SDK marca estes inits como obsoletos. Guardam
// como int64[]/uint64[] (o USDValue normaliza).
extension USDArray where Element == Int {
    @available(*, deprecated, message: "Use USDArray<Int32> for int[] or USDArray<Int64> for int64[].")
    public init() { self._mosElementos = [] }

    @available(*, deprecated, message: "Use USDArray<Int32> for int[] or USDArray<Int64> for int64[].")
    public init(_ s: some Sequence<Int>) { self._mosElementos = Array(s) }

    @available(*, deprecated, message: "Use USDArray<Int32> for int[] or USDArray<Int64> for int64[].")
    public init(arrayLiteral: Int...) { self._mosElementos = arrayLiteral }
}

extension USDArray where Element == UInt {
    @available(*, deprecated, message: "Use USDArray<UInt32> for uint[] or USDArray<UInt64> for uint64[].")
    public init() { self._mosElementos = [] }

    @available(*, deprecated, message: "Use USDArray<UInt32> for uint[] or USDArray<UInt64> for uint64[].")
    public init(_ s: some Sequence<UInt>) { self._mosElementos = Array(s) }

    @available(*, deprecated, message: "Use USDArray<UInt32> for uint[] or USDArray<UInt64> for uint64[].")
    public init(arrayLiteral: UInt...) { self._mosElementos = arrayLiteral }
}

extension USDArray: _MOSCaixaArray {
    var _mosContagem: Int { _mosElementos.count }

    var _mosNomeUSDArray: String { _mosNomeDoTipo(Element.self) + "[]" }

    func _mosIgual(_ outro: Any) -> Bool {
        guard let o = outro as? USDArray<Element>, o._mosElementos.count == _mosElementos.count else { return false }
        for i in 0..<_mosElementos.count where !_mosCaixasIguais(_mosElementos[i], o._mosElementos[i]) { return false }
        return true
    }
}

extension USDArray: USDPrim.Attribute.Value where Element: USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDArray<Element>? {
        Element._readArray(from: attribute, at: time)
    }

    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool {
        Element._writeArray(self, to: attribute, at: time)
    }

    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<Element>?) -> USDArray<Element> {
        Element._readArray(from: layer, path: path, fieldName: fieldName, defaultValue: defaultValue)
    }

    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        Element._writeArray(self, to: layer, path: path, fieldName: fieldName)
    }

    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<Element>?) -> USDArray<Element> {
        Element._readArray(from: spec, name: name, defaultValue: defaultValue)
    }

    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool {
        Element._writeArray(self, to: spec, name: name)
    }

    public static var valueType: USDPrim.Attribute.ValueType { Element._arrayValueType }
}

// MARK: - USDToken

public struct USDToken: Sendable {
    internal let _mosTexto: String

    public init() { self._mosTexto = "" }

    public init(_ name: String) { self._mosTexto = name }

    public var string: String { _mosTexto }

    public var isEmpty: Bool { _mosTexto.isEmpty }
}

extension USDToken: Equatable {
    public static func == (lhs: USDToken, rhs: USDToken) -> Bool { lhs._mosTexto == rhs._mosTexto }
}

extension USDToken: Comparable {
    /// O TfToken ordena pelo texto, byte a byte.
    public static func < (lhs: USDToken, rhs: USDToken) -> Bool {
        lhs._mosTexto.utf8.lexicographicallyPrecedes(rhs._mosTexto.utf8)
    }
}

extension USDToken: ExpressibleByStringLiteral {
    public init(stringLiteral: String) { self._mosTexto = stringLiteral }
}

extension USDToken: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _mosTexto }

    public var debugDescription: String { "USDToken(\"\(_mosTexto)\")" }
}

extension USDToken: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_mosTexto) }
}

extension USDToken: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self._mosTexto = try c.decode(String.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_mosTexto)
    }
}

extension USDToken {
    /// Os componentes separados por ":" ("primvars:st" -> ["primvars", "st"]).
    public var namespaceComponents: [USDToken] {
        if _mosTexto.isEmpty { return [] }
        return _mosTexto.split(separator: ":", omittingEmptySubsequences: false).map { USDToken(String($0)) }
    }

    public init(namespaceComponents: [USDToken]) {
        self._mosTexto = namespaceComponents.map(\._mosTexto).joined(separator: ":")
    }

    /// Tira o primeiro componente ("a:b:c" -> "b:c"); sem ":" devolve o próprio nome.
    public func strippingLeadingNamespace() -> USDToken {
        guard let i = _mosTexto.firstIndex(of: ":") else { return self }
        return USDToken(String(_mosTexto[_mosTexto.index(after: i)...]))
    }

    /// Tira o prefixo de namespace inteiro ("primvars" em "primvars:st" -> "st"); nil se o nome não começa por ele.
    public func strippingNamespacePrefix(_ prefix: USDToken) -> USDToken? {
        if prefix._mosTexto.isEmpty { return self }
        let p = prefix._mosTexto.hasSuffix(":") ? prefix._mosTexto : prefix._mosTexto + ":"
        guard _mosTexto.hasPrefix(p), _mosTexto.count > p.count else { return nil }
        return USDToken(String(_mosTexto.dropFirst(p.count)))
    }

    /// Identificador do USD: letra ou "_" no começo, depois letras, dígitos ou "_"; com namespaced, componentes
    /// assim separados por ":".
    public static func isValidIdentifier(_ name: String, namespaced: Bool = false) -> Bool {
        func valido(_ s: Substring) -> Bool {
            guard let p = s.unicodeScalars.first else { return false }
            let letra: (Unicode.Scalar) -> Bool = { ($0 >= "a" && $0 <= "z") || ($0 >= "A" && $0 <= "Z") || $0 == "_" }
            guard letra(p) else { return false }
            return s.unicodeScalars.allSatisfy { letra($0) || ($0 >= "0" && $0 <= "9") }
        }
        if namespaced {
            return name.split(separator: ":", omittingEmptySubsequences: false).allSatisfy(valido)
        }
        return valido(Substring(name))
    }
}

extension USDToken: _MOSValorPadrao, _MOSNomeTipoUSD {
    static var _mosPadrao: USDToken { USDToken() }
    static var _mosNomeUSD: String { "token" }
}
