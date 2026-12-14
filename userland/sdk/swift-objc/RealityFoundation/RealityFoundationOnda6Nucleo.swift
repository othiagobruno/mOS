// mOS — RealityFoundation, o módulo Swift por trás do RealityKit (no SDK da Apple o RealityKit.framework reexporta o
// RealityFoundation.framework). Assinaturas copiadas do .swiftinterface do SDK; os tipos que nasceram no RealityKit levam
// @_originallyDefinedIn(module: "RealityKit", macOS 12.0) como lá, para o mangling sair $s10RealityKit... e as
// extensões sem o atributo saírem "(extension in RealityFoundation)". Compilar com -module-name RealityFoundation.
// O que existe aqui é o modelo de cena em memória (entidades, componentes, transformações, malhas, materiais, física
// declarativa). A renderização fica de fora: é o que o macOS faz num Mac sem GPU compatível com o RealityKit — a cena
// existe, as malhas e os materiais têm os dados, mas nada é desenhado e nenhuma simulação física roda.
// Este arquivo: as referências ao núcleo, a trava, o protocolo Component, a matemática simd interna (que os apps
// compilados chamam a partir do código @inlinable do RealityKit), Transform, BoundingBox e EventSource.
import Foundation
import Darwin
import simd
import CoreGraphics

// MARK: - Auxiliares internos

/// trava simples (pthread), como no overlay Combine do Foundation
internal final class _RKTrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<R>(_ corpo: () throws -> R) rethrows -> R {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try corpo()
    }
}

/// No RealityKit da Apple o "núcleo" é um ponteiro do motor (CoreRE). Aqui o núcleo é o próprio objeto ou valor Swift;
/// pedir um ponteiro opaco devolve o endereço do objeto.
internal func _rkConverterNucleo<T>(_ nucleo: Any, _ tipo: T.Type) -> T {
    if let v = nucleo as? T { return v }
    if T.self == OpaquePointer.self || T.self == UnsafeMutableRawPointer.self || T.self == UnsafeRawPointer.self {
        let objeto = nucleo as AnyObject
        let p = Unmanaged.passUnretained(objeto).toOpaque()
        if T.self == OpaquePointer.self { return OpaquePointer(p) as! T }
        if T.self == UnsafeMutableRawPointer.self { return p as! T }
        return UnsafeRawPointer(p) as! T
    }
    preconditionFailure("RealityKit: o núcleo \(type(of: nucleo)) não é \(T.self)")
}

internal func _rkMesmoNucleo(_ a: Any, _ b: Any) -> Bool {
    if let x = a as? AnyHashable, let y = b as? AnyHashable { return x == y }
    return (a as AnyObject) === (b as AnyObject)
}

/// caixa que faz o papel do componente do motor: __toCore grava aqui, __fromCore lê daqui
internal final class _RKCaixaComponente {
    var valor: (any Component)?
    init(_ valor: (any Component)?) { self.valor = valor }
}

internal func _rkLerComponente<C: Component>(_ ref: __ComponentRef, _ tipo: C.Type) -> C {
    if let caixa = ref._nucleo as? _RKCaixaComponente, let v = caixa.valor as? C { return v }
    return ref.__as(C.self)
}

internal func _rkGravarComponente<C: Component>(_ valor: C, _ ref: __ComponentRef) {
    // o núcleo só aceita valor numa caixa de componente; um núcleo que é o próprio valor é imutável
    if let caixa = ref._nucleo as? _RKCaixaComponente { caixa.valor = valor }
}

internal let _rkTravaRegistro = _RKTrava()
nonisolated(unsafe) internal var _rkTiposRegistrados: [String: any Component.Type] = [:]

/// cor sRGB a partir de componentes de 0 a 1
internal func _rkCor(_ r: CGFloat, _ g: CGFloat, _ b: CGFloat, _ a: CGFloat = 1) -> CGColor {
    CGColor(srgbRed: r, green: g, blue: b, alpha: a)
}

internal func _rkComponentesCor(_ c: CGColor) -> [CGFloat] {
    c.components ?? [c.alpha]
}

internal func _rkCoresIguais(_ a: CGColor, _ b: CGColor) -> Bool {
    if a === b { return true }
    return _rkComponentesCor(a) == _rkComponentesCor(b)
}

internal func _rkHashCor(_ c: CGColor, into hasher: inout Hasher) {
    for v in _rkComponentesCor(c) { hasher.combine(Double(v)) }
}

internal func _rkMatrizesIguais(_ a: simd_float4x4, _ b: simd_float4x4) -> Bool {
    a.columns.0 == b.columns.0 && a.columns.1 == b.columns.1 && a.columns.2 == b.columns.2 && a.columns.3 == b.columns.3
}

internal func _rkHashMatriz(_ m: simd_float4x4, into hasher: inout Hasher) {
    hasher.combine(m.columns.0); hasher.combine(m.columns.1); hasher.combine(m.columns.2); hasher.combine(m.columns.3)
}

// MARK: - Referências ao núcleo

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __REECSManagerRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __EntityRef: Equatable {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __EntityRef { __EntityRef(_nucleo: core) }
    public static func == (a: __EntityRef, b: __EntityRef) -> Bool { _rkMesmoNucleo(a._nucleo, b._nucleo) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __SceneRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __SceneRef { __SceneRef(_nucleo: core) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __ComponentRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __ComponentRef { __ComponentRef(_nucleo: core) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __ComponentTypeRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public static func __fromCore(_ core: Any) -> __ComponentTypeRef { __ComponentTypeRef(_nucleo: core) }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __AssetRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __AssetRef { __AssetRef(_nucleo: core) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __EngineRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __EngineRef { __EngineRef(_nucleo: core) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __AABBRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __SRTRef {
    internal let _nucleo: Any
    internal init(_nucleo: Any) { self._nucleo = _nucleo }
    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(_nucleo, type) }
    public static func __fromCore(_ core: Any) -> __SRTRef { __SRTRef(_nucleo: core) }
}

// MARK: - Component

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public protocol Component {
    static var __typeName: String { get }
    static var __size: Int { get }
    static func __free(to buffer: UnsafeMutableRawPointer, offset: Int)
    static func __fromCore(_ coreComponent: __ComponentRef) -> Self
    func __toCore(_ coreComponent: __ComponentRef)
    @MainActor @preconcurrency static func __addIntrospectionData(_ builder: OpaquePointer?)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Component {
    public static var __typeName: String { String(reflecting: Self.self) }

    public static var __size: Int { MemoryLayout<Self>.stride }

    public static func __load(from buffer: UnsafeRawPointer, offset: Int) -> any Component {
        (buffer + offset).assumingMemoryBound(to: Self.self).pointee
    }

    public static func __store(attribute: any Component, to buffer: UnsafeMutableRawPointer, offset: Int, deinitialize: Bool) {
        guard let valor = attribute as? Self else {
            preconditionFailure("RealityKit: \(type(of: attribute)) não é \(Self.self)")
        }
        let p = (buffer + offset).assumingMemoryBound(to: Self.self)
        if deinitialize { p.pointee = valor } else { p.initialize(to: valor) }
    }

    public static func __store(attribute: any Component, to buffer: UnsafeMutableRawPointer, offset: Int) {
        // sem a informação de que a memória já tem um valor, inicializa (no pior caso vaza, nunca libera lixo)
        __store(attribute: attribute, to: buffer, offset: offset, deinitialize: false)
    }

    public static func __free(to buffer: UnsafeMutableRawPointer, offset: Int) {
        (buffer + offset).assumingMemoryBound(to: Self.self).deinitialize(count: 1)
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> Self { _rkLerComponente(coreComponent, Self.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: Self.self) }

    public static func __addIntrospectionData(_ builder: OpaquePointer?) {
        // sem o motor de introspecção (o do editor de cena), o tipo só entra no registro
        registerComponent()
    }

    public static func registerComponent() {
        let nome = __typeName
        _rkTravaRegistro.com { _rkTiposRegistrados[nome] = Self.self }
    }
}

public protocol TransientComponent: Component {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public protocol EventSource {}

// MARK: - simd interno (chamado pelo código @inlinable do RealityKit nos apps)

@usableFromInline
internal typealias REMatrix3x3F = simd_float3x3
@usableFromInline
internal typealias REMatrix4x4F = simd_float4x4

@available(macOS 10.15, *)
extension SIMD3 where Scalar == Float {
    @inlinable internal static var one: SIMD3<Float> {
        get { return SIMD3<Float>(1, 1, 1) }
    }
    @inlinable internal static var positiveInfinity: SIMD3<Float> {
        get { return SIMD3<Float>(+.infinity, +.infinity, +.infinity) }
    }
    @inlinable internal static var negativeInfinity: SIMD3<Float> {
        get { return SIMD3<Float>(-.infinity, -.infinity, -.infinity) }
    }
}

extension simd_float4x4 {
    @available(macOS 10.15, *)
    @inlinable internal var identity: float4x4 {
        get { return float4x4(diagonal: SIMD4<Float>(repeating: 1)) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension simd_quatf {
    @usableFromInline
    internal static let identity: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension SIMD3 where Scalar == Float {
    @usableFromInline
    internal var _xy: SIMD2<Float> {
        get { SIMD2<Float>(x, y) }
        set { x = newValue.x; y = newValue.y }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension SIMD4 where Scalar == Float {
    @usableFromInline
    internal var _xyz: SIMD3<Float> {
        get { SIMD3<Float>(x, y, z) }
        set { x = newValue.x; y = newValue.y; z = newValue.z }
    }
}

@available(macOS 10.15, *)
extension simd_float3x3 {
    @inlinable internal init(_ matrix: REMatrix4x4F) {
        self = REMatrix3x3F(columns: (matrix[0]._xyz, matrix[1]._xyz, matrix[2]._xyz))
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension simd_float4x4 {
    @inlinable internal static var identity: REMatrix4x4F {
        get { return REMatrix4x4F(diagonal: SIMD4<Float>(repeating: 1.0)) }
    }
    @inlinable internal init(rows: (SIMD4<Float>, SIMD4<Float>, SIMD4<Float>, SIMD4<Float>)) {
        self = REMatrix4x4F(columns: (rows.0, rows.1, rows.2, rows.3)).transpose
    }
    @inlinable internal init(rows r: ((Float, Float, Float, Float), (Float, Float, Float, Float), (Float, Float, Float, Float), (Float, Float, Float, Float))) {
        self = REMatrix4x4F(columns: (SIMD4<Float>(r.0.0, r.0.1, r.0.2, r.0.3),
                                      SIMD4<Float>(r.1.0, r.1.1, r.1.2, r.1.3),
                                      SIMD4<Float>(r.2.0, r.2.1, r.2.2, r.2.3),
                                      SIMD4<Float>(r.3.0, r.3.1, r.3.2, r.3.3))).transpose
    }
    @inlinable internal init(translation t: SIMD3<Float>) {
        self.init(columns: (SIMD4<Float>(1, 0, 0, 0),
                            SIMD4<Float>(0, 1, 0, 0),
                            SIMD4<Float>(0, 0, 1, 0),
                            SIMD4<Float>(t.x, t.y, t.z, 1)))
    }
    @inlinable internal init(scale s: SIMD3<Float>) {
        self.init(diagonal: SIMD4<Float>(s.x, s.y, s.z, 1))
    }
    @inlinable internal init(rotation: simd_quatf) {
        self = simd_float4x4(rotation)
    }
    @inlinable internal init(translation: SIMD3<Float>, rotation: simd_quatf, scale: SIMD3<Float>) {
        self = simd_float4x4(rotation)
        self.scale(scale)
        self.translate(translation)
    }
    @inlinable internal func scaled(_ scale: SIMD3<Float>) -> REMatrix4x4F {
        var m = self
        m.columns.0 *= scale.x
        m.columns.1 *= scale.y
        m.columns.2 *= scale.z
        return m
    }
    @inlinable internal func translated(_ trans: SIMD3<Float>) -> REMatrix4x4F {
        var m = self
        m.columns.3._xyz += trans
        return m
    }
    @inlinable internal mutating func scale(_ scale: SIMD3<Float>) {
        self.columns.0 *= scale.x
        self.columns.1 *= scale.y
        self.columns.2 *= scale.z
    }
    @inlinable internal mutating func translate(_ trans: SIMD3<Float>) {
        self.columns.3._xyz += trans
    }
    @inlinable internal var scale: SIMD3<Float> {
        get {
            let minor = matrix_float3x3(self)
            let sign = minor.determinant > Float(0) ? Float(1) : Float(-1)
            return sign * SIMD3<Float>(simd.length(minor.columns.0),
                                       simd.length(minor.columns.1),
                                       simd.length(minor.columns.2))
        }
        set {
            self.columns.0._xyz = simd.normalize(self.columns.0._xyz)
            self.columns.1._xyz = simd.normalize(self.columns.1._xyz)
            self.columns.2._xyz = simd.normalize(self.columns.2._xyz)
            scale(newValue)
        }
    }
    @usableFromInline
    internal var rotation: simd_quatf {
        get {
            // tira a escala das colunas (com o sinal do determinante, como no getter de scale)
            let s = self.scale
            let sx: Float = s.x == 0 ? 1 : s.x
            let sy: Float = s.y == 0 ? 1 : s.y
            let sz: Float = s.z == 0 ? 1 : s.z
            let m = simd_float3x3(columns: (columns.0._xyz / sx, columns.1._xyz / sy, columns.2._xyz / sz))
            return simd_quatf(m).normalized
        }
        set {
            let s = self.scale
            let t = self.translation
            self = REMatrix4x4F(translation: t, rotation: newValue, scale: s)
        }
    }
    @inlinable internal var translation: SIMD3<Float> {
        get {
            return columns.3._xyz
        }
        set {
            columns.3._xyz = newValue
        }
    }
    @inlinable internal func decompose() -> (translation: SIMD3<Float>, rotation: simd_quatf, scale: SIMD3<Float>) {
        return (translation, rotation, scale)
    }
}

@available(macOS 10.15, *)
@usableFromInline
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
internal enum RotationOrder: UInt8 {
    @usableFromInline internal static let `default`: RotationOrder = .xyz
    /// o SceneKit aplica roll (z), depois yaw (y), depois pitch (x)
    @usableFromInline internal static let sceneKit: RotationOrder = .zyx
    case xyz
    case yzx
    case zxy
    case xzy
    case yxz
    case zyx
    @usableFromInline
    internal init?(rawValue: UInt8) {
        switch rawValue {
        case 0: self = .xyz
        case 1: self = .yzx
        case 2: self = .zxy
        case 3: self = .xzy
        case 4: self = .yxz
        case 5: self = .zyx
        default: return nil
        }
    }
    @usableFromInline
    internal var rawValue: UInt8 {
        get {
            switch self {
            case .xyz: return 0
            case .yzx: return 1
            case .zxy: return 2
            case .xzy: return 3
            case .yxz: return 4
            case .zyx: return 5
            }
        }
    }
    /// eixos na ordem em que as rotações são aplicadas (0 = x, 1 = y, 2 = z)
    internal var _eixos: (Int, Int, Int) {
        switch self {
        case .xyz: return (0, 1, 2)
        case .yzx: return (1, 2, 0)
        case .zxy: return (2, 0, 1)
        case .xzy: return (0, 2, 1)
        case .yxz: return (1, 0, 2)
        case .zyx: return (2, 1, 0)
        }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension simd_quatf {
    @usableFromInline
    internal init(eulerAngles: SIMD3<Float>, order: RotationOrder = .default) {
        func eixo(_ i: Int) -> simd_quatf {
            let v: SIMD3<Float> = i == 0 ? SIMD3<Float>(1, 0, 0) : (i == 1 ? SIMD3<Float>(0, 1, 0) : SIMD3<Float>(0, 0, 1))
            return simd_quatf(angle: eulerAngles[i], axis: v)
        }
        let e = order._eixos
        // a primeira rotação aplicada fica à direita do produto
        self = (eixo(e.2) * eixo(e.1) * eixo(e.0)).normalized
    }
}

// MARK: - Transform

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@frozen public struct Transform: Component, Hashable {
    public static let identity: Transform = Transform()
    public var scale: SIMD3<Float> = .one
    public var rotation: simd_quatf = .identity
    public var translation: SIMD3<Float> = .zero

    public var __coreSRT: __SRTRef { __SRTRef(_nucleo: self) }

    public var matrix: simd_float4x4 {
        get {
            return REMatrix4x4F(translation: translation, rotation: rotation, scale: scale)
        }
        set {
            let srt = newValue.decompose()
            scale = srt.scale
            rotation = srt.rotation
            translation = srt.translation
        }
    }

    public init() {}

    public init(scale: SIMD3<Float> = SIMD3<Float>(x: 1, y: 1, z: 1), rotation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), translation: SIMD3<Float> = SIMD3<Float>(x: 0, y: 0, z: 0)) {
        self.scale = scale
        self.rotation = rotation
        self.translation = translation
    }

    public init(pitch x: Float = 0, yaw y: Float = 0, roll z: Float = 0) {
        let angles = SIMD3<Float>(x, y, z)
        self.init(scale: .one, rotation: simd_quatf(eulerAngles: angles, order: .yxz), translation: .zero)
    }

    public init(matrix: simd_float4x4) {
        self.init()
        self.matrix = matrix
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(scale)
        hasher.combine(rotation.vector)
        hasher.combine(translation)
    }

    public static func == (a: Transform, b: Transform) -> Bool {
        a.scale == b.scale && a.rotation.vector == b.rotation.vector && a.translation == b.translation
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Transform {
    public static func __fromCore(_ coreSRT: __SRTRef) -> Transform {
        if let t = coreSRT._nucleo as? Transform { return t }
        if let m = coreSRT._nucleo as? simd_float4x4 { return Transform(matrix: m) }
        return coreSRT.__as(Transform.self)
    }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> Transform { _rkLerComponente(coreComponent, Transform.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: Transform.self) }
}

extension Transform: Codable {
    private enum _Chaves: String, CodingKey { case scale, rotation, translation }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        let s = try c.decode(SIMD3<Float>.self, forKey: .scale)
        let r = try c.decode(SIMD4<Float>.self, forKey: .rotation)
        let t = try c.decode(SIMD3<Float>.self, forKey: .translation)
        self.init(scale: s, rotation: simd_quatf(vector: r), translation: t)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(scale, forKey: .scale)
        try c.encode(rotation.vector, forKey: .rotation)
        try c.encode(translation, forKey: .translation)
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Transform: Sendable {}

// MARK: - BoundingBox

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@frozen public struct BoundingBox: Hashable, Sendable {
    public static let empty: BoundingBox = BoundingBox()
    public var min: SIMD3<Float> = .positiveInfinity
    public var max: SIMD3<Float> = .negativeInfinity

    public init() {}

    public init(min: SIMD3<Float>, max: SIMD3<Float>) {
        self.min = min
        self.max = max
    }

    @inlinable public static func == (lhs: BoundingBox, rhs: BoundingBox) -> Bool {
        return lhs.min == rhs.min && lhs.max == rhs.max
    }

    @inlinable public func hash(into hasher: inout Hasher) {
        hasher.combine(min)
        hasher.combine(max)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension BoundingBox {
    public var center: SIMD3<Float> { isEmpty ? .zero : (min + max) * 0.5 }

    public var extents: SIMD3<Float> { isEmpty ? .zero : max - min }

    public var boundingRadius: Float { isEmpty ? 0 : simd.length(max - min) * 0.5 }

    public var isEmpty: Bool { min.x > max.x || min.y > max.y || min.z > max.z }

    public func union(_ point: SIMD3<Float>) -> BoundingBox {
        if isEmpty { return BoundingBox(min: point, max: point) }
        return BoundingBox(min: pointwiseMin(min, point), max: pointwiseMax(max, point))
    }

    public mutating func formUnion(_ point: SIMD3<Float>) { self = union(point) }

    public func union(_ other: BoundingBox) -> BoundingBox {
        if other.isEmpty { return self }
        if isEmpty { return other }
        return BoundingBox(min: pointwiseMin(min, other.min), max: pointwiseMax(max, other.max))
    }

    public mutating func formUnion(_ other: BoundingBox) { self = union(other) }

    public func contains(_ point: SIMD3<Float>) -> Bool {
        if isEmpty { return false }
        return point.x >= min.x && point.y >= min.y && point.z >= min.z
            && point.x <= max.x && point.y <= max.y && point.z <= max.z
    }

    public func contains(_ boundingBox: BoundingBox) -> Bool {
        if boundingBox.isEmpty || isEmpty { return false }
        return contains(boundingBox.min) && contains(boundingBox.max)
    }

    public func intersects(_ boundingBox: BoundingBox) -> Bool {
        if boundingBox.isEmpty || isEmpty { return false }
        return min.x <= boundingBox.max.x && max.x >= boundingBox.min.x
            && min.y <= boundingBox.max.y && max.y >= boundingBox.min.y
            && min.z <= boundingBox.max.z && max.z >= boundingBox.min.z
    }

    public func transformed(by transform: simd_float4x4) -> BoundingBox {
        if isEmpty { return self }
        var r = BoundingBox()
        for i in 0..<8 {
            let canto = SIMD3<Float>(i & 1 == 0 ? min.x : max.x, i & 2 == 0 ? min.y : max.y, i & 4 == 0 ? min.z : max.z)
            let p = transform * SIMD4<Float>(canto.x, canto.y, canto.z, 1)
            let w: Float = p.w == 0 ? 1 : p.w
            r.formUnion(SIMD3<Float>(p.x / w, p.y / w, p.z / w))
        }
        return r
    }

    public mutating func transform(by transform: simd_float4x4) { self = transformed(by: transform) }

    public func distanceSquared(toPoint: SIMD3<Float>) -> Float {
        if isEmpty { return .infinity }
        let preso = pointwiseMax(min, pointwiseMin(max, toPoint))
        let d = toPoint - preso
        return (d * d).sum()
    }
}

extension BoundingBox: Codable {
    private enum _Chaves: String, CodingKey { case min, max }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(min, forKey: .min)
        try c.encode(max, forKey: .max)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        self.init(min: try c.decode(SIMD3<Float>.self, forKey: .min), max: try c.decode(SIMD3<Float>.self, forKey: .max))
    }
}
