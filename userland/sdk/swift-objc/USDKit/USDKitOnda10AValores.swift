// mOS — overlay Swift do USDKit, núcleo (g01): os tipos de valor do lado das camadas — AssetPath, PathExpression,
// USDLayer.TimeCode, TimeOffset, Reference, Payload, Permission, SpecType, Specifier, Variability, ListPosition — e os
// protocolos USDPrim.Attribute.Value e USDStage.Object.MetadataValue. As conformidades guardam o próprio valor na
// caixa do USDValue (do lado B) e leem/gravam pelos ganchos _mos* das camadas, specs e atributos.
import Foundation

// ---------------------------------------------------------------- protocolos

extension USDPrim.Attribute {
    public protocol Value : Sendable {
        static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Self?
        func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool
        static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: Self?) -> Self
        func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken)
        static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: Self?) -> Self
        func _set(spec: USDLayer.Spec, name: USDToken) -> Bool
        static var valueType: USDPrim.Attribute.ValueType { get }
    }
}

extension USDStage.Object {
    public protocol MetadataCollection {
        var _object: USDStage.Object { get }
    }

    public protocol MetadataValue : Sendable {
        static func _get(object: USDStage.Object, key: USDToken) -> Self?
        static func _set(object: USDStage.Object, key: USDToken, value: Self) -> Bool
        static func _get(stage: USDStage, key: USDToken) -> Self?
        static func _set(stage: USDStage, key: USDToken, value: Self) -> Bool
        static func _get(object: USDStage.Object, key: USDToken, keyPath: USDToken) -> Self?
        static func _set(object: USDStage.Object, key: USDToken, keyPath: USDToken, value: Self) -> Bool
        static func _get(stage: USDStage, key: USDToken, keyPath: USDToken) -> Self?
        static func _set(stage: USDStage, key: USDToken, keyPath: USDToken, value: Self) -> Bool
    }
}

// ---------------------------------------------------------------- dicionário (VtDictionary)

/// customData, assetInfo, symmetryArguments, variantSelection...: um VtDictionary guardado na caixa do USDValue
internal struct _USDDicionario: Equatable, @unchecked Sendable, _USDNomeTipo {
    var itens: [String: USDValue]
    static var _mosNomeTipo: String { "dictionary" }

    init(_ i: [String: USDValue] = [:]) { itens = i }

    static func de(_ v: USDValue?) -> _USDDicionario? { v?._mosCaixa as? _USDDicionario }
    var valor: USDValue { USDValue(_mosCaixa: self) }

    /// valor no caminho "a:b:c"
    func obter(_ chave: String) -> USDValue? {
        let partes = chave.split(separator: ":").map(String.init)
        var d = self
        for (k, p) in partes.enumerated() {
            guard let v = d.itens[p] else { return nil }
            if k == partes.count - 1 { return v }
            guard let sub = _USDDicionario.de(v) else { return nil }
            d = sub
        }
        return nil
    }

    mutating func definir(_ chave: String, _ v: USDValue?) {
        let partes = chave.split(separator: ":").map(String.init)
        guard let p = partes.first else { return }
        if partes.count == 1 { itens[p] = v; return }
        var sub = _USDDicionario.de(itens[p]) ?? _USDDicionario()
        sub.definir(partes.dropFirst().joined(separator: ":"), v)
        itens[p] = sub.itens.isEmpty ? nil : sub.valor
    }
}

// ---------------------------------------------------------------- funções comuns das conformidades do núcleo

internal enum _USDConf {
    static func ler<T: USDValueProtocol>(_ a: USDPrim.Attribute, _ t: USDStage.TimeCode) -> T? {
        guard let v = a._mosValor(at: t), T._isHolding(v) else { return nil }
        return T._get(v)
    }
    static func campo<T: USDValueProtocol>(_ l: USDLayer, _ p: USDLayer.Path, _ n: USDToken, _ d: T?, _ vazio: T) -> T {
        if let v = l._mosCampo(path: p, nome: n), T._isHolding(v) { return T._get(v) }
        return d ?? vazio
    }
    static func campo<T: USDValueProtocol>(_ s: USDLayer.Spec, _ n: USDToken, _ d: T?, _ vazio: T) -> T {
        if let v = s._mosCampo(n), T._isHolding(v) { return T._get(v) }
        return d ?? vazio
    }
    static func array<E: USDValueProtocol>(_ v: USDValue?) -> USDArray<E>? {
        (v?._mosCaixa as? USDArray<E>)
    }
}

// ---------------------------------------------------------------- AssetPath

extension USDLayer {
    public struct AssetPath {
        internal var _a: String
        internal var _r: String?
        public init() { _a = ""; _r = nil }
        public init(_ path: String) { _a = path; _r = nil }
        public init(_ path: String, resolvedPath: String) { _a = path; _r = resolvedPath }
    }
}

extension USDLayer.AssetPath {
    public var authoredPath: String { _a }
    public var resolvedPath: String? { _r }
}

extension USDLayer.AssetPath : ExpressibleByStringLiteral {
    public init(stringLiteral value: String) { self.init(value) }
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias StringLiteralType = String
    public typealias UnicodeScalarLiteralType = String
}

extension USDLayer.AssetPath : Equatable {
    public static func == (lhs: USDLayer.AssetPath, rhs: USDLayer.AssetPath) -> Bool { lhs._a == rhs._a && lhs._r == rhs._r }
}

extension USDLayer.AssetPath : Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_a); hasher.combine(_r) }
}

extension USDLayer.AssetPath : _USDNomeTipo {
    static var _mosNomeTipo: String { "asset" }
}

extension USDLayer.AssetPath : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDLayer.AssetPath }
    public static func _get(_ value: USDValue) -> USDLayer.AssetPath { value._mosCaixa as? USDLayer.AssetPath ?? USDLayer.AssetPath() }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDLayer.AssetPath> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.AssetPath>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.AssetPath>, at index: Int) -> USDLayer.AssetPath { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.AssetPath>) -> Int { array._mosElementos.count }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDLayer.AssetPath>? {
        _USDConf.array(attribute._mosValor(at: time))
    }
    public static func _writeArray(_ array: USDArray<USDLayer.AssetPath>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        attribute._mosDefinir(USDValue(_mosCaixa: array), at: time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDLayer.AssetPath>?) -> USDArray<USDLayer.AssetPath> {
        _USDConf.array(layer._mosCampo(path: path, nome: fieldName)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.AssetPath>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        layer._mosDefinirCampo(path: path, nome: fieldName, USDValue(_mosCaixa: array))
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDLayer.AssetPath>?) -> USDArray<USDLayer.AssetPath> {
        _USDConf.array(spec._mosCampo(name)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.AssetPath>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        spec._mosDefinirCampo(name, USDValue(_mosCaixa: array))
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { .asset.array }
}

extension USDLayer.AssetPath : @unchecked Sendable {
}

extension USDLayer.AssetPath : USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDLayer.AssetPath? { _USDConf.ler(attribute, time) }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool { attribute._mosDefinir(_set(), at: time) }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDLayer.AssetPath?) -> USDLayer.AssetPath {
        _USDConf.campo(layer, path, fieldName, defaultValue, USDLayer.AssetPath())
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDLayer.AssetPath?) -> USDLayer.AssetPath {
        _USDConf.campo(spec, name, defaultValue, USDLayer.AssetPath())
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool { spec._mosDefinirCampo(name, _set()) }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) { layer._mosDefinirCampo(path: path, nome: fieldName, _set()) }
    public static var valueType: USDPrim.Attribute.ValueType { .asset }
}

// ---------------------------------------------------------------- PathExpression

extension USDLayer {
    public struct PathExpression {
        internal var _t: String
        public init() { _t = "" }
        public init(_ expression: String) { _t = expression.trimmingCharacters(in: .whitespacesAndNewlines) }
        /// "//": todos os caminhos
        public static var everything: USDLayer.PathExpression { USDLayer.PathExpression("//") }
        /// ".//": todos os descendentes do ponto de ancoragem
        public static var everyDescendant: USDLayer.PathExpression { USDLayer.PathExpression(".//") }
        public static var nothing: USDLayer.PathExpression { USDLayer.PathExpression() }
        /// "%_": a expressão mais fraca, para compor
        public static var weakerReference: USDLayer.PathExpression { USDLayer.PathExpression("%_") }
        public var text: String { _t }
        public var isEmpty: Bool { _t.isEmpty }
    }
}

/// caixa da expressão (PathExpression não é Equatable no SDK)
internal struct _USDCaixaExpressao: Hashable, @unchecked Sendable, _USDNomeTipo {
    var t: String
    static var _mosNomeTipo: String { "pathExpression" }
}

extension USDLayer.PathExpression : ExpressibleByStringLiteral {
    public init(stringLiteral value: String) { self.init(value) }
    public typealias ExtendedGraphemeClusterLiteralType = String
    public typealias StringLiteralType = String
    public typealias UnicodeScalarLiteralType = String
}

extension USDLayer.PathExpression : CustomStringConvertible {
    public var description: String { _t }
}

extension USDLayer.PathExpression : @unchecked Sendable {
}

extension USDLayer.PathExpression : _MOSIgualavel {
    func _mosIgual(_ outro: Any) -> Bool { (outro as? USDLayer.PathExpression)?._t == _t }
}

extension USDLayer.PathExpression : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaExpressao }
    public static func _get(_ value: USDValue) -> USDLayer.PathExpression {
        USDLayer.PathExpression((value._mosCaixa as? _USDCaixaExpressao)?.t ?? "")
    }
    public func _set() -> USDValue { USDValue(_mosCaixa: _USDCaixaExpressao(t: _t)) }
    public static func _makeArray() -> USDArray<USDLayer.PathExpression> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.PathExpression>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.PathExpression>, at index: Int) -> USDLayer.PathExpression { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.PathExpression>) -> Int { array._mosElementos.count }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDLayer.PathExpression>? {
        _USDConf.array(attribute._mosValor(at: time))
    }
    public static func _writeArray(_ array: USDArray<USDLayer.PathExpression>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        attribute._mosDefinir(USDValue(_mosCaixa: array), at: time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDLayer.PathExpression>?) -> USDArray<USDLayer.PathExpression> {
        _USDConf.array(layer._mosCampo(path: path, nome: fieldName)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.PathExpression>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        layer._mosDefinirCampo(path: path, nome: fieldName, USDValue(_mosCaixa: array))
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDLayer.PathExpression>?) -> USDArray<USDLayer.PathExpression> {
        _USDConf.array(spec._mosCampo(name)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.PathExpression>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        spec._mosDefinirCampo(name, USDValue(_mosCaixa: array))
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { .pathExpression.array }
}

extension USDLayer.PathExpression : USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDLayer.PathExpression? { _USDConf.ler(attribute, time) }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool { attribute._mosDefinir(_set(), at: time) }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDLayer.PathExpression?) -> USDLayer.PathExpression {
        _USDConf.campo(layer, path, fieldName, defaultValue, USDLayer.PathExpression())
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDLayer.PathExpression?) -> USDLayer.PathExpression {
        _USDConf.campo(spec, name, defaultValue, USDLayer.PathExpression())
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool { spec._mosDefinirCampo(name, _set()) }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) { layer._mosDefinirCampo(path: path, nome: fieldName, _set()) }
    public static var valueType: USDPrim.Attribute.ValueType { .pathExpression }
}

// ---------------------------------------------------------------- USDLayer.TimeCode

extension USDLayer.TimeCode : Equatable, Comparable, Hashable {
    public static func == (lhs: USDLayer.TimeCode, rhs: USDLayer.TimeCode) -> Bool { lhs._v == rhs._v }
    public static func < (lhs: USDLayer.TimeCode, rhs: USDLayer.TimeCode) -> Bool { lhs._v < rhs._v }
    public func hash(into hasher: inout Hasher) { hasher.combine(_v) }
}

extension USDLayer.TimeCode : ExpressibleByFloatLiteral {
    public init(floatLiteral value: Double) { self.init(value) }
    public typealias FloatLiteralType = Double
}

extension USDLayer.TimeCode : _USDNomeTipo {
    static var _mosNomeTipo: String { "timecode" }
}

extension USDLayer.TimeCode : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDLayer.TimeCode }
    public static func _get(_ value: USDValue) -> USDLayer.TimeCode { value._mosCaixa as? USDLayer.TimeCode ?? .default }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDLayer.TimeCode> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.TimeCode>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.TimeCode>, at index: Int) -> USDLayer.TimeCode { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.TimeCode>) -> Int { array._mosElementos.count }
    public static func _readArray(from attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> USDArray<USDLayer.TimeCode>? {
        _USDConf.array(attribute._mosValor(at: time))
    }
    public static func _writeArray(_ array: USDArray<USDLayer.TimeCode>, to attribute: USDPrim.Attribute, at time: USDStage.TimeCode) -> Bool {
        attribute._mosDefinir(USDValue(_mosCaixa: array), at: time)
    }
    public static func _readArray(from layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDArray<USDLayer.TimeCode>?) -> USDArray<USDLayer.TimeCode> {
        _USDConf.array(layer._mosCampo(path: path, nome: fieldName)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.TimeCode>, to layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) {
        layer._mosDefinirCampo(path: path, nome: fieldName, USDValue(_mosCaixa: array))
    }
    public static func _readArray(from spec: USDLayer.Spec, name: USDToken, defaultValue: USDArray<USDLayer.TimeCode>?) -> USDArray<USDLayer.TimeCode> {
        _USDConf.array(spec._mosCampo(name)) ?? defaultValue ?? USDArray()
    }
    public static func _writeArray(_ array: USDArray<USDLayer.TimeCode>, to spec: USDLayer.Spec, name: USDToken) -> Bool {
        spec._mosDefinirCampo(name, USDValue(_mosCaixa: array))
    }
    public static var _arrayValueType: USDPrim.Attribute.ValueType { .timeCode.array }
}

extension USDLayer.TimeCode : USDPrim.Attribute.Value {
    public static func _get(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> USDLayer.TimeCode? { _USDConf.ler(attribute, time) }
    public func _set(attribute: USDPrim.Attribute, time: USDStage.TimeCode) -> Bool { attribute._mosDefinir(_set(), at: time) }
    public static func _get(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken, defaultValue: USDLayer.TimeCode?) -> USDLayer.TimeCode {
        _USDConf.campo(layer, path, fieldName, defaultValue, .default)
    }
    public static func _get(spec: USDLayer.Spec, name: USDToken, defaultValue: USDLayer.TimeCode?) -> USDLayer.TimeCode {
        _USDConf.campo(spec, name, defaultValue, .default)
    }
    public func _set(spec: USDLayer.Spec, name: USDToken) -> Bool { spec._mosDefinirCampo(name, _set()) }
    public func _set(layer: USDLayer, path: USDLayer.Path, fieldName: USDToken) { layer._mosDefinirCampo(path: path, nome: fieldName, _set()) }
    public static var valueType: USDPrim.Attribute.ValueType { .timeCode }
}

// ---------------------------------------------------------------- TimeOffset (SdfLayerOffset)

extension USDLayer {
    public struct TimeOffset {
        internal var _o: Double
        internal var _s: Double
        public init(offset: Double = 0.0, scale: Double = 1.0) { _o = offset; _s = scale }
        public var offset: Double { get { _o } set { _o = newValue } }
        public var scale: Double { get { _s } set { _s = newValue } }
        public var isIdentity: Bool { _o == 0 && _s == 1 }
        public var isValid: Bool { _o.isFinite && _s.isFinite }

        /// tempo da camada de origem → tempo da camada que referencia (t * scale + offset)
        internal func aplicar(_ t: Double) -> Double { t * _s + _o }
        internal func inverter(_ t: Double) -> Double { _s == 0 ? t : (t - _o) / _s }
        internal func compor(_ interno: USDLayer.TimeOffset) -> USDLayer.TimeOffset {
            USDLayer.TimeOffset(offset: _o + interno._o * _s, scale: _s * interno._s)
        }
    }
}

extension USDLayer.TimeOffset : @unchecked Sendable {
}

extension USDLayer.TimeOffset : Equatable {
    public static func == (lhs: USDLayer.TimeOffset, rhs: USDLayer.TimeOffset) -> Bool { lhs._o == rhs._o && lhs._s == rhs._s }
}

extension USDLayer.TimeOffset : Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_o); hasher.combine(_s) }
}

extension USDLayer.TimeOffset : _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfLayerOffset" }
}

extension USDLayer.TimeOffset : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDLayer.TimeOffset }
    public static func _get(_ value: USDValue) -> USDLayer.TimeOffset { value._mosCaixa as? USDLayer.TimeOffset ?? USDLayer.TimeOffset() }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDLayer.TimeOffset> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.TimeOffset>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.TimeOffset>, at index: Int) -> USDLayer.TimeOffset { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.TimeOffset>) -> Int { array._mosElementos.count }
}

// ---------------------------------------------------------------- Reference e Payload

extension USDPrim {
    public struct Reference {
        internal var _asset: String?
        internal var _prim: USDLayer.Path?
        internal var _offset: USDLayer.TimeOffset
        internal var _dados: Dictionary<String, USDValue>
        public init(assetPath: String? = nil, primPath: USDLayer.Path? = nil, layerOffset: USDLayer.TimeOffset = USDLayer.TimeOffset(), customData: Dictionary<String, USDValue> = [:]) {
            _asset = assetPath; _prim = primPath; _offset = layerOffset; _dados = customData
        }
        public var assetPath: String? { get { _asset } set { _asset = newValue } }
        public var primPath: USDLayer.Path? { get { _prim } set { _prim = newValue } }
        public var layerOffset: USDLayer.TimeOffset { get { _offset } set { _offset = newValue } }
        public var customData: Dictionary<String, USDValue> { get { _dados } set { _dados = newValue } }
        public mutating func setCustomData(_ key: String, to value: USDValue) { _dados[key] = value }
        /// referência interna: sem asset, aponta para uma prim da mesma pilha de camadas
        public var isInternal: Bool { (_asset ?? "").isEmpty }
    }

    public struct Payload {
        internal var _asset: String?
        internal var _prim: USDLayer.Path?
        internal var _offset: USDLayer.TimeOffset
        public init(assetPath: String? = nil, primPath: USDLayer.Path? = nil, layerOffset: USDLayer.TimeOffset = USDLayer.TimeOffset()) {
            _asset = assetPath; _prim = primPath; _offset = layerOffset
        }
        public var assetPath: String? { get { _asset } set { _asset = newValue } }
        public var primPath: USDLayer.Path? { get { _prim } set { _prim = newValue } }
        public var layerOffset: USDLayer.TimeOffset { get { _offset } set { _offset = newValue } }
    }
}

extension USDPrim.Reference : @unchecked Sendable {
}

extension USDPrim.Reference : Equatable, Hashable {
    public static func == (lhs: USDPrim.Reference, rhs: USDPrim.Reference) -> Bool {
        (lhs._asset ?? "") == (rhs._asset ?? "") && (lhs._prim ?? .empty) == (rhs._prim ?? .empty)
            && lhs._offset == rhs._offset && lhs._dados == rhs._dados
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_asset ?? ""); hasher.combine(_prim ?? .empty); hasher.combine(_offset)
    }
}

extension USDPrim.Payload : @unchecked Sendable {
}

extension USDPrim.Payload : Equatable, Hashable {
    public static func == (lhs: USDPrim.Payload, rhs: USDPrim.Payload) -> Bool {
        (lhs._asset ?? "") == (rhs._asset ?? "") && (lhs._prim ?? .empty) == (rhs._prim ?? .empty) && lhs._offset == rhs._offset
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_asset ?? ""); hasher.combine(_prim ?? .empty); hasher.combine(_offset)
    }
}

// ---------------------------------------------------------------- enumerações

extension USDLayer {
    public enum SpecType : Sendable, Hashable {
        case attribute
        case connection
        case prim
        case pseudoRoot
        case relationship
        case relationshipTarget
        case variant
        case variantSet
    }

    public enum Permission : Sendable, Hashable {
        case `public`
        case `private`
    }

    public typealias Relocate = (source: USDLayer.Path, target: USDLayer.Path)
    public typealias RelocatesMap = Dictionary<USDLayer.Path, USDLayer.Path>
}

extension USDLayer.Permission : _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfPermission" }
}

extension USDLayer.Permission : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDLayer.Permission }
    public static func _get(_ value: USDValue) -> USDLayer.Permission { value._mosCaixa as? USDLayer.Permission ?? .public }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDLayer.Permission> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.Permission>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.Permission>, at index: Int) -> USDLayer.Permission { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDLayer.Permission>) -> Int { array._mosElementos.count }
}

extension USDPrim {
    public enum ListPosition : Equatable, Sendable, Hashable {
        case frontOfPrependList
        case backOfPrependList
        case frontOfAppendList
        case backOfAppendList
    }

    public enum Specifier : Sendable, Hashable {
        case def
        case over
        case `class`
    }

    public typealias VariantSelectionMap = Dictionary<USDToken, USDToken>
    public typealias VariantsMap = Dictionary<USDToken, [USDToken]>
}

extension USDPrim.Specifier : _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfSpecifier" }
}

extension USDPrim.Specifier : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDPrim.Specifier }
    public static func _get(_ value: USDValue) -> USDPrim.Specifier { value._mosCaixa as? USDPrim.Specifier ?? .over }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDPrim.Specifier> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDPrim.Specifier>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDPrim.Specifier>, at index: Int) -> USDPrim.Specifier { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDPrim.Specifier>) -> Int { array._mosElementos.count }
}

extension USDPrim.Property {
    public enum Variability : Sendable, Hashable {
        case varying
        case uniform
    }
}

extension USDPrim.Property.Variability : _USDNomeTipo {
    static var _mosNomeTipo: String { "SdfVariability" }
}

extension USDPrim.Property.Variability : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is USDPrim.Property.Variability }
    public static func _get(_ value: USDValue) -> USDPrim.Property.Variability { value._mosCaixa as? USDPrim.Property.Variability ?? .varying }
    public func _set() -> USDValue { USDValue(_mosCaixa: self) }
    public static func _makeArray() -> USDArray<USDPrim.Property.Variability> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDPrim.Property.Variability>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDPrim.Property.Variability>, at index: Int) -> USDPrim.Property.Variability { array._mosElementos[index] }
    public static func _arrayCount(_ array: USDArray<USDPrim.Property.Variability>) -> Int { array._mosElementos.count }
}
