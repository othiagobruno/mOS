// mOS — RealityFoundation: colisão, corpos físicos, modelo, luzes e câmera. Os componentes guardam o estado com os
// campos do SDK; massa e inércia saem de verdade das formas (caixa, esfera, cápsula, casco convexo por tetraedros).
// Não há motor de física nem renderizador: nenhuma cena é simulada nem desenhada (como no macOS quando nenhuma
// ARView/RealityView está rodando a cena). Impulsos mudam a velocidade guardada no PhysicsMotionComponent; forças e
// torques ficam acumulados até clearForcesAndTorques, sem passo de integração. Assinaturas do .swiftinterface do SDK.
import Foundation
import Darwin
import simd
import CoreGraphics

// MARK: - CollisionGroup / CollisionFilter

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct CollisionGroup: OptionSet {
    public let rawValue: UInt32

    public static let `default`: CollisionGroup = CollisionGroup(rawValue: 1)
    public static let sceneUnderstanding: CollisionGroup = CollisionGroup(rawValue: 1 << 31)
    public static let all: CollisionGroup = CollisionGroup(rawValue: UInt32.max)

    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public typealias ArrayLiteralElement = CollisionGroup
    public typealias Element = CollisionGroup
    public typealias RawValue = UInt32
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct CollisionFilter: Equatable {
    public static let `default`: CollisionFilter = CollisionFilter(group: .default, mask: .all)
    /// filtro dos volumes de gatilho: pertence a todos os grupos e enxerga todos
    public static let sensor: CollisionFilter = CollisionFilter(group: .all, mask: .all)

    public var group: CollisionGroup
    public var mask: CollisionGroup

    public init(group: CollisionGroup, mask: CollisionGroup) {
        self.group = group
        self.mask = mask
    }

    public static func == (a: CollisionFilter, b: CollisionFilter) -> Bool {
        a.group == b.group && a.mask == b.mask
    }
}

// MARK: - CollisionComponent

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct CollisionComponent: Component, Equatable {
    public enum Mode {
        case `default`
        case trigger
        case colliding
    }

    public var shapes: [ShapeResource]
    public var mode: CollisionComponent.Mode
    public var filter: CollisionFilter
    internal var _rkOpcoes: UInt = 0

    public init(shapes: [ShapeResource], mode: CollisionComponent.Mode = .default, filter: CollisionFilter = .default) {
        self.shapes = shapes
        self.mode = mode
        self.filter = filter
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> CollisionComponent { _rkLerComponente(coreComponent, CollisionComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: CollisionComponent.self) }

    public static func == (a: CollisionComponent, b: CollisionComponent) -> Bool {
        guard a.mode == b.mode, a.filter == b.filter, a._rkOpcoes == b._rkOpcoes, a.shapes.count == b.shapes.count else { return false }
        for i in 0..<a.shapes.count where a.shapes[i] !== b.shapes[i] { return false }
        return true
    }
}

extension CollisionComponent {
    public init(shapes: [ShapeResource], isStatic: Bool, filter: CollisionFilter = .default) {
        self.init(shapes: shapes, mode: .default, filter: filter)
        self.isStatic = isStatic
    }

    public var isStatic: Bool {
        get { _rkOpcoes & CollisionOptions.static.rawValue != 0 }
        set {
            if newValue { _rkOpcoes |= CollisionOptions.static.rawValue } else { _rkOpcoes &= ~CollisionOptions.static.rawValue }
        }
    }
}

extension CollisionComponent {
    public struct CollisionOptions: OptionSet {
        public static let none: CollisionComponent.CollisionOptions = CollisionOptions(rawValue: 0)
        public static let `static`: CollisionComponent.CollisionOptions = CollisionOptions(rawValue: 1 << 0)
        public static let fullContactInformation: CollisionComponent.CollisionOptions = CollisionOptions(rawValue: 1 << 1)

        public let rawValue: UInt

        public init(rawValue: UInt) { self.rawValue = rawValue }

        public typealias ArrayLiteralElement = CollisionComponent.CollisionOptions
        public typealias Element = CollisionComponent.CollisionOptions
        public typealias RawValue = UInt
    }

    public init(shapes: [ShapeResource], mode: CollisionComponent.Mode = .default, collisionOptions: CollisionComponent.CollisionOptions, filter: CollisionFilter = .default) {
        self.init(shapes: shapes, mode: mode, filter: filter)
        _rkOpcoes = collisionOptions.rawValue
    }

    public var collisionOptions: CollisionComponent.CollisionOptions {
        get { CollisionOptions(rawValue: _rkOpcoes) }
        set(newOptions) { _rkOpcoes = newOptions.rawValue }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasCollision: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasCollision {
    public var collision: CollisionComponent? {
        get { _rkLer(CollisionComponent.self) }
        set { _rkGravar(CollisionComponent.self, newValue) }
    }
}

// MARK: - massa e inércia

/// propriedades de massa por densidade 1 no espaço do recurso: volume, centroide e tensor de inércia em torno do centroide
internal struct _RKMassaForma {
    var volume: Float
    var centro: SIMD3<Float>
    var tensor: simd_float3x3
}

internal func _rkTensorDiagonal(_ d: SIMD3<Float>, _ q: simd_quatf) -> simd_float3x3 {
    let r = simd_float3x3(q)
    return r * simd_float3x3(diagonal: d) * r.transpose
}

internal func _rkMassaDaForma(_ f: _RKFormaPosta) -> _RKMassaForma {
    switch f.forma {
    case .caixa(let h):
        let v = 8 * h.x * h.y * h.z
        let d = SIMD3<Float>(h.y * h.y + h.z * h.z, h.x * h.x + h.z * h.z, h.x * h.x + h.y * h.y) * (v / 3)
        return _RKMassaForma(volume: v, centro: f.translacao, tensor: _rkTensorDiagonal(d, f.rotacao))
    case .esfera(let r):
        let v = 4 / 3 * Float.pi * r * r * r
        let i = 0.4 * v * r * r
        return _RKMassaForma(volume: v, centro: f.translacao, tensor: simd_float3x3(diagonal: SIMD3<Float>(repeating: i)))
    case .capsula(let a, let r):
        // cilindro de comprimento L no eixo Y com duas semiesferas nas pontas
        let l = Swift.max(0, a - 2 * r)
        let vc = Float.pi * r * r * l
        let ve = 4 / 3 * Float.pi * r * r * r
        let iy = vc * r * r / 2 + 0.4 * ve * r * r
        let ix = vc * (l * l / 12 + r * r / 4) + ve * (0.4 * r * r + l * l / 4 + 3 * l * r / 8)
        return _RKMassaForma(volume: vc + ve, centro: f.translacao, tensor: _rkTensorDiagonal(SIMD3<Float>(ix, iy, ix), f.rotacao))
    case .convexo(let pts, let tris), .malhaEstatica(let pts, let tris):
        // soma de tetraedros (origem, a, b, c): volume, primeiro momento e covariância
        let p = pts.map { f.ponto($0) }
        var v: Float = 0
        var momento = SIMD3<Float>()
        var cov = simd_float3x3()
        var t = 0
        while t + 2 < tris.count {
            let a = p[Int(tris[t])], b = p[Int(tris[t + 1])], c = p[Int(tris[t + 2])]
            t += 3
            let det = dot(a, cross(b, c))
            v += det / 6
            let s = a + b + c
            momento += s * (det / 24)
            let externo = { (x: SIMD3<Float>) -> simd_float3x3 in
                simd_float3x3(columns: (x * x.x, x * x.y, x * x.z))
            }
            let soma = externo(a) + externo(b) + externo(c) + externo(s)
            cov = cov + soma * (det / 120)
        }
        if v < 0 {
            // triângulos com a normal para dentro: inverte o sinal de tudo
            v = -v
            momento = -momento
            cov = cov * Float(-1)
        }
        guard v > 0 else {
            // pontos coplanares ou malha aberta sem volume: centro nos pontos e sem inércia própria
            var c = SIMD3<Float>()
            for q in p { c += q }
            return _RKMassaForma(volume: 0, centro: p.isEmpty ? f.translacao : c / Float(p.count), tensor: simd_float3x3())
        }
        let centro = momento / v
        let externoC = simd_float3x3(columns: (centro * centro.x, centro * centro.y, centro * centro.z))
        let covC = cov - externoC * v
        let traco = covC.columns.0.x + covC.columns.1.y + covC.columns.2.z
        let tensor = simd_float3x3(diagonal: SIMD3<Float>(repeating: traco)) - covC
        return _RKMassaForma(volume: v, centro: centro, tensor: tensor)
    }
}

/// combina as formas (teorema dos eixos paralelos) e escala pela densidade
internal func _rkMassaDasFormas(_ shapes: [ShapeResource], densidade: Float) -> PhysicsMassProperties {
    var partes: [_RKMassaForma] = []
    for s in shapes {
        for f in s._rkFormas { partes.append(_rkMassaDaForma(f)) }
    }
    var volume: Float = 0
    var momento = SIMD3<Float>()
    for p in partes {
        volume += p.volume
        momento += p.centro * p.volume
    }
    guard volume > 0 else { return PhysicsMassProperties(mass: 0, inertia: .zero) }
    let centro = momento / volume
    var tensor = simd_float3x3()
    for p in partes {
        let d = p.centro - centro
        let paralelo = simd_float3x3(diagonal: SIMD3<Float>(repeating: dot(d, d)))
            - simd_float3x3(columns: (d * d.x, d * d.y, d * d.z))
        tensor = tensor + p.tensor + paralelo * p.volume
    }
    let inercia = SIMD3<Float>(tensor.columns.0.x, tensor.columns.1.y, tensor.columns.2.z) * densidade
    return PhysicsMassProperties(mass: volume * densidade, inertia: inercia,
                                 centerOfMass: (position: centro, orientation: simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)))
}

internal func _rkMassaComValor(_ shapes: [ShapeResource], massa: Float) -> PhysicsMassProperties {
    var p = _rkMassaDasFormas(shapes, densidade: 1)
    guard p.mass > 0 else { return PhysicsMassProperties(mass: massa, inertia: .zero, centerOfMass: p.centerOfMass) }
    let fator = massa / p.mass
    p.mass = massa
    p.inertia *= fator
    return p
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum PhysicsBodyMode: Hashable {
    case `static`
    case kinematic
    case dynamic
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct PhysicsMassProperties: Equatable {
    public static let `default`: PhysicsMassProperties = PhysicsMassProperties(mass: 1)

    public var mass: Float
    public var inertia: SIMD3<Float>
    public var centerOfMass: (position: SIMD3<Float>, orientation: simd_quatf)

    public init() {
        self.init(mass: 1)
    }

    public init(mass: Float, inertia: SIMD3<Float> = SIMD3<Float>(x: 0.1, y: 0.1, z: 0.1), centerOfMass: (position: SIMD3<Float>, orientation: simd_quatf) = (SIMD3<Float>(x: 0, y: 0, z: 0), simd_quatf(ix: 0, iy: 0, iz: 0, r: 1))) {
        self.mass = mass
        self.inertia = inertia
        self.centerOfMass = centerOfMass
    }

    public init(shape: ShapeResource, density: Float) {
        self = _rkMassaDasFormas([shape], densidade: density)
    }

    public init(shape: ShapeResource, mass: Float) {
        self = _rkMassaComValor([shape], massa: mass)
    }

    public static func == (lhs: PhysicsMassProperties, rhs: PhysicsMassProperties) -> Bool {
        lhs.mass == rhs.mass && lhs.inertia == rhs.inertia
            && lhs.centerOfMass.position == rhs.centerOfMass.position
            && lhs.centerOfMass.orientation.vector == rhs.centerOfMass.orientation.vector
    }
}

// MARK: - PhysicsMaterialResource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class PhysicsMaterialResource: Resource {
    nonisolated internal let _rkAtritoEstatico: Float
    nonisolated internal let _rkAtritoDinamico: Float
    nonisolated internal let _rkRestituicao: Float

    nonisolated internal init(_estatico: Float, _dinamico: Float, _restituicao: Float) {
        // faixas aceitas pelo motor: atrito >= 0, restituição em [0, 1]
        _rkAtritoEstatico = Swift.max(0, _estatico)
        _rkAtritoDinamico = Swift.max(0, _dinamico)
        _rkRestituicao = _restituicao.clamped(lowerBound: 0, upperBound: 1)
    }

    public static let `default`: PhysicsMaterialResource = _rkMaterialFisicoPadrao

    public var __staticFriction: Float { _rkAtritoEstatico }

    public var __dynamicFriction: Float { _rkAtritoDinamico }

    public var __restitution: Float { _rkRestituicao }

    public static func generate(friction: Float = 0.8, restitution: Float = 0.8) -> PhysicsMaterialResource {
        PhysicsMaterialResource(_estatico: friction, _dinamico: friction, _restituicao: restitution)
    }

    public static func generate(staticFriction: Float, dynamicFriction: Float, restitution: Float) -> PhysicsMaterialResource {
        PhysicsMaterialResource(_estatico: staticFriction, _dinamico: dynamicFriction, _restituicao: restitution)
    }
}

internal let _rkMaterialFisicoPadrao = PhysicsMaterialResource(_estatico: 0.8, _dinamico: 0.8, _restituicao: 0.8)

// MARK: - PhysicsBodyComponent / PhysicsMotionComponent

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct PhysicsBodyComponent: Component, Equatable {
    public var mode: PhysicsBodyMode
    public var massProperties: PhysicsMassProperties
    public var material: PhysicsMaterialResource
    public var isTranslationLocked: (x: Bool, y: Bool, z: Bool)
    public var isRotationLocked: (x: Bool, y: Bool, z: Bool)
    public var isContinuousCollisionDetectionEnabled: Bool
    internal var _rkGravidade: Bool = true
    internal var _rkAmortLinear: Float = 0.1
    internal var _rkAmortAngular: Float = 0.1

    public init() {
        self.init(massProperties: .default, material: nil, mode: .dynamic)
    }

    public init(massProperties: PhysicsMassProperties = .default, material: PhysicsMaterialResource? = nil, mode: PhysicsBodyMode = .dynamic) {
        self.mode = mode
        self.massProperties = massProperties
        self.material = material ?? _rkMaterialFisicoPadrao
        isTranslationLocked = (false, false, false)
        isRotationLocked = (false, false, false)
        isContinuousCollisionDetectionEnabled = false
    }

    public init(shapes: [ShapeResource], density: Float, material: PhysicsMaterialResource? = nil, mode: PhysicsBodyMode = .dynamic) {
        self.init(massProperties: _rkMassaDasFormas(shapes, densidade: density), material: material, mode: mode)
    }

    public init(shapes: [ShapeResource], mass: Float, material: PhysicsMaterialResource? = nil, mode: PhysicsBodyMode = .dynamic) {
        self.init(massProperties: _rkMassaComValor(shapes, massa: mass), material: material, mode: mode)
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> PhysicsBodyComponent { _rkLerComponente(coreComponent, PhysicsBodyComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PhysicsBodyComponent.self) }

    public static func == (lhs: PhysicsBodyComponent, rhs: PhysicsBodyComponent) -> Bool {
        lhs.mode == rhs.mode && lhs.massProperties == rhs.massProperties && lhs.material === rhs.material
            && lhs.isTranslationLocked == rhs.isTranslationLocked && lhs.isRotationLocked == rhs.isRotationLocked
            && lhs.isContinuousCollisionDetectionEnabled == rhs.isContinuousCollisionDetectionEnabled
            && lhs._rkGravidade == rhs._rkGravidade && lhs._rkAmortLinear == rhs._rkAmortLinear
            && lhs._rkAmortAngular == rhs._rkAmortAngular
    }
}

extension PhysicsBodyComponent {
    public var isAffectedByGravity: Bool {
        get { _rkGravidade }
        set { _rkGravidade = newValue }
    }

    public var linearDamping: Float {
        get { _rkAmortLinear }
        set { _rkAmortLinear = Swift.max(0, newValue) }
    }

    public var angularDamping: Float {
        get { _rkAmortAngular }
        set { _rkAmortAngular = Swift.max(0, newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct PhysicsMotionComponent: Component, Equatable {
    public var linearVelocity: SIMD3<Float>
    public var angularVelocity: SIMD3<Float>

    public init() {
        self.init(linearVelocity: .zero, angularVelocity: .zero)
    }

    public init(linearVelocity: SIMD3<Float> = .zero, angularVelocity: SIMD3<Float> = .zero) {
        self.linearVelocity = linearVelocity
        self.angularVelocity = angularVelocity
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> PhysicsMotionComponent { _rkLerComponente(coreComponent, PhysicsMotionComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PhysicsMotionComponent.self) }

    public static func == (a: PhysicsMotionComponent, b: PhysicsMotionComponent) -> Bool {
        a.linearVelocity == b.linearVelocity && a.angularVelocity == b.angularVelocity
    }
}

/// forças e torques acumulados (no espaço do mundo) até o próximo clearForcesAndTorques
internal struct _RKForcasAcumuladas: Component {
    var forca: SIMD3<Float> = .zero
    var torque: SIMD3<Float> = .zero
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasPhysicsBody: HasCollision {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasPhysicsMotion: Entity {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasPhysics: HasPhysicsBody, HasPhysicsMotion {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPhysicsBody {
    public var physicsBody: PhysicsBodyComponent? {
        get { _rkLer(PhysicsBodyComponent.self) }
        set { _rkGravar(PhysicsBodyComponent.self, newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPhysicsMotion {
    public var physicsMotion: PhysicsMotionComponent? {
        get { _rkLer(PhysicsMotionComponent.self) }
        set { _rkGravar(PhysicsMotionComponent.self, newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPhysicsBody {
    @available(macOS, deprecated, introduced: 10.15, renamed: "resetPhysicsTransform(recursive:)")
    public func resetPhysicsTransform(_ transform: Transform, recursive: Bool = true) {
        _rkTransformLocal = transform
        resetPhysicsTransform(recursive: recursive)
    }

    /// o corpo passa a seguir a transformação atual da entidade: velocidades e forças pendentes zeram
    public func resetPhysicsTransform(recursive: Bool = true) {
        _rkReiniciarFisica(self, recursivo: recursive)
    }
}

@MainActor internal func _rkReiniciarFisica(_ e: Entity, recursivo: Bool) {
    if e._rkLer(PhysicsBodyComponent.self) != nil {
        if e._rkLer(PhysicsMotionComponent.self) != nil { e._rkGravarDinamico(PhysicsMotionComponent()) }
        e._rkRemover(_RKForcasAcumuladas.self)
    }
    if recursivo {
        for f in e._rkFilhos { _rkReiniciarFisica(f, recursivo: true) }
    }
}

@MainActor internal func _rkVetorNoMundo(_ v: SIMD3<Float>, _ ref: Entity?) -> SIMD3<Float> {
    guard let r = ref else { return v }
    return _rkAplicarVetor(r._rkMatrizMundo(), v)
}

@MainActor internal func _rkPontoNoMundo(_ p: SIMD3<Float>, _ ref: Entity?) -> SIMD3<Float> {
    guard let r = ref else { return p }
    return _rkAplicarPonto(r._rkMatrizMundo(), p)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPhysicsBody {
    /// só corpos dinâmicos recebem força e impulso (como no RealityKit)
    internal var _rkCorpoDinamico: PhysicsBodyComponent? {
        guard let c = physicsBody, c.mode == .dynamic else { return nil }
        return c
    }

    internal func _rkAcumular(forca: SIMD3<Float>, torque: SIMD3<Float>) {
        var f = _rkLer(_RKForcasAcumuladas.self) ?? _RKForcasAcumuladas()
        f.forca += forca
        f.torque += torque
        _rkGravarDinamico(f)
    }

    internal func _rkCentroDeMassaNoMundo(_ c: PhysicsBodyComponent) -> SIMD3<Float> {
        _rkAplicarPonto(_rkMatrizMundo(), c.massProperties.centerOfMass.position)
    }

    internal func _rkAplicarImpulsos(linear: SIMD3<Float>, angular: SIMD3<Float>, corpo c: PhysicsBodyComponent) {
        var movimento = _rkLer(PhysicsMotionComponent.self) ?? PhysicsMotionComponent()
        if c.massProperties.mass > 0 {
            var dv = linear / c.massProperties.mass
            if c.isTranslationLocked.x { dv.x = 0 }
            if c.isTranslationLocked.y { dv.y = 0 }
            if c.isTranslationLocked.z { dv.z = 0 }
            movimento.linearVelocity += dv
        }
        // inércia principal no espaço do corpo: leva o impulso angular para lá, divide e volta
        let rotacao = _rkMatrizMundo().rotation * c.massProperties.centerOfMass.orientation
        let local = rotacao.inverse.act(angular)
        let i = c.massProperties.inertia
        var dw = SIMD3<Float>(i.x > 0 ? local.x / i.x : 0, i.y > 0 ? local.y / i.y : 0, i.z > 0 ? local.z / i.z : 0)
        dw = rotacao.act(dw)
        if c.isRotationLocked.x { dw.x = 0 }
        if c.isRotationLocked.y { dw.y = 0 }
        if c.isRotationLocked.z { dw.z = 0 }
        movimento.angularVelocity += dw
        _rkGravarDinamico(movimento)
    }

    public func addForce(_ force: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard _rkCorpoDinamico != nil else { return }
        _rkAcumular(forca: _rkVetorNoMundo(force, referenceEntity), torque: .zero)
    }

    public func addForce(_ force: SIMD3<Float>, at position: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard let c = _rkCorpoDinamico else { return }
        let f = _rkVetorNoMundo(force, referenceEntity)
        let braco = _rkPontoNoMundo(position, referenceEntity) - _rkCentroDeMassaNoMundo(c)
        _rkAcumular(forca: f, torque: cross(braco, f))
    }

    public func addTorque(_ torque: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard _rkCorpoDinamico != nil else { return }
        _rkAcumular(forca: .zero, torque: _rkVetorNoMundo(torque, referenceEntity))
    }

    public func clearForcesAndTorques() {
        _rkRemover(_RKForcasAcumuladas.self)
    }

    public func applyLinearImpulse(_ impulse: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard let c = _rkCorpoDinamico else { return }
        _rkAplicarImpulsos(linear: _rkVetorNoMundo(impulse, referenceEntity), angular: .zero, corpo: c)
    }

    public func applyAngularImpulse(_ impulse: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard let c = _rkCorpoDinamico else { return }
        _rkAplicarImpulsos(linear: .zero, angular: _rkVetorNoMundo(impulse, referenceEntity), corpo: c)
    }

    public func applyImpulse(_ impulse: SIMD3<Float>, at position: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        guard let c = _rkCorpoDinamico else { return }
        let j = _rkVetorNoMundo(impulse, referenceEntity)
        let braco = _rkPontoNoMundo(position, referenceEntity) - _rkCentroDeMassaNoMundo(c)
        _rkAplicarImpulsos(linear: j, angular: cross(braco, j), corpo: c)
    }
}

// MARK: - ModelComponent / HasModel

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct ModelComponent: Component {
    public var mesh: MeshResource
    public var materials: [any Material]
    internal var _rkMargem: Float = 0

    @available(macOS 12.0, *)
    public var boundsMargin: Float {
        get { _rkMargem }
        set { _rkMargem = Swift.max(0, newValue) }
    }

    public init(mesh: MeshResource, materials: [any Material]) {
        self.mesh = mesh
        self.materials = materials
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension ModelComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ModelComponent { _rkLerComponente(coreComponent, ModelComponent.self) }

    /// sem contagem de referências do motor, emprestar ou não a referência forte dá o mesmo valor
    public static func __fromCore(_ coreComponent: __ComponentRef, borrowStrongReference: Bool) -> ModelComponent {
        _rkLerComponente(coreComponent, ModelComponent.self)
    }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public func __toCore(_ coreComponent: __ComponentRef, returnStrongReference: Bool) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ModelComponent.self) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasModel: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasModel {
    public var model: ModelComponent? {
        get { _rkLer(ModelComponent.self) }
        set { _rkGravar(ModelComponent.self, newValue) }
    }
}

/// pose das juntas de uma entidade com malha esquelética (o motor guardaria isso no componente de pose)
internal struct _RKPoseJuntas: Component {
    var transformacoes: [Transform]
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasModel {
    internal var _rkJuntasDaMalha: [MeshResource.Skeleton.Joint] {
        guard let m = model else { return [] }
        var juntas: [MeshResource.Skeleton.Joint] = []
        for s in m.mesh.contents.skeletons { juntas.append(contentsOf: s.joints) }
        return juntas
    }

    public var jointNames: [String] { _rkJuntasDaMalha.map { $0.name } }

    /// sem pose gravada, as juntas ficam na pose de repouso do esqueleto
    public var jointTransforms: [Transform] {
        get {
            let juntas = _rkJuntasDaMalha
            if let pose = _rkLer(_RKPoseJuntas.self), pose.transformacoes.count == juntas.count { return pose.transformacoes }
            return juntas.map { $0.restPoseTransform }
        }
        set {
            // como no RealityKit, uma lista com outro número de juntas não é aplicada
            guard newValue.count == _rkJuntasDaMalha.count else { return }
            _rkGravarDinamico(_RKPoseJuntas(transformacoes: newValue))
        }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasModel {
    public func __generateCollisionShape() {
        _rkGerarColisao(self, estatica: false)
    }
}

/// caixa de colisão a partir dos limites da malha (o que o RealityKit gera para entidades com modelo)
@MainActor internal func _rkGerarColisao(_ e: Entity, estatica: Bool) {
    guard let m = e._rkLer(ModelComponent.self) else { return }
    let b = m.mesh.bounds
    guard b.max.x >= b.min.x, b.max.y >= b.min.y, b.max.z >= b.min.z else { return }
    let forma = ShapeResource.generateBox(size: b.max - b.min).offsetBy(translation: (b.max + b.min) * 0.5)
    var c = CollisionComponent(shapes: [forma])
    c.isStatic = estatica
    e._rkGravarDinamico(c)
}

@MainActor internal func _rkGerarColisoes(_ e: Entity, recursivo: Bool, estatica: Bool) {
    _rkGerarColisao(e, estatica: estatica)
    if recursivo {
        for f in e._rkFilhos { _rkGerarColisoes(f, recursivo: true, estatica: estatica) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    public func generateCollisionShapes(recursive: Bool) {
        _rkGerarColisoes(self, recursivo: recursive, estatica: false)
    }
}

@available(macOS 15.0, *)
extension Entity {
    public func generateCollisionShapes(recursive: Bool, static isStatic: Bool) {
        _rkGerarColisoes(self, recursivo: recursive, estatica: isStatic)
    }
}

// MARK: - ModelEntity / TriggerVolume

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class ModelEntity: Entity, HasModel, HasPhysics {
    public required init() {
        super.init()
    }

    @usableFromInline
    override internal init(_coreEntity: __EntityRef) {
        super.init(_coreEntity: _coreEntity)
    }

    public init(mesh: MeshResource, materials: [any Material] = []) {
        super.init()
        _rkGravarDinamico(ModelComponent(mesh: mesh, materials: materials))
    }

    public init(mesh: MeshResource, materials: [any Material] = [], collisionShape: ShapeResource, mass: Float) {
        super.init()
        _rkGravarDinamico(ModelComponent(mesh: mesh, materials: materials))
        _rkGravarDinamico(CollisionComponent(shapes: [collisionShape]))
        _rkGravarDinamico(PhysicsBodyComponent(shapes: [collisionShape], mass: mass))
    }

    public init(mesh: MeshResource, materials: [any Material] = [], collisionShapes: [ShapeResource], mass: Float) {
        super.init()
        _rkGravarDinamico(ModelComponent(mesh: mesh, materials: materials))
        _rkGravarDinamico(CollisionComponent(shapes: collisionShapes))
        _rkGravarDinamico(PhysicsBodyComponent(shapes: collisionShapes, mass: mass))
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class TriggerVolume: Entity, HasCollision {
    public required init() {
        super.init()
        _rkGravarDinamico(CollisionComponent(shapes: [], mode: .trigger, filter: .sensor))
    }

    @usableFromInline
    override internal init(_coreEntity: __EntityRef) {
        super.init(_coreEntity: _coreEntity)
    }

    public convenience init(shape: ShapeResource, filter: CollisionFilter = .sensor) {
        self.init(shapes: [shape], filter: filter)
    }

    public init(shapes: [ShapeResource], filter: CollisionFilter = .sensor) {
        super.init()
        _rkGravarDinamico(CollisionComponent(shapes: shapes, mode: .trigger, filter: filter))
    }
}

// MARK: - luzes

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct PointLightComponent: Component, Equatable {
    public var __color: CGColor
    public var intensity: Float
    public var attenuationRadius: Float
    internal var _rkExpoente: Float = 2

    public init(cgColor: CGColor, intensity: Float = 26963.76, attenuationRadius: Float = 10.0) {
        __color = cgColor
        self.intensity = intensity
        self.attenuationRadius = attenuationRadius
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> PointLightComponent { _rkLerComponente(coreComponent, PointLightComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PointLightComponent.self) }

    public static func == (a: PointLightComponent, b: PointLightComponent) -> Bool {
        _rkCoresIguais(a.__color, b.__color) && a.intensity == b.intensity
            && a.attenuationRadius == b.attenuationRadius && a._rkExpoente == b._rkExpoente
    }
}

extension PointLightComponent {
    public var attenuationFalloffExponent: Float {
        get { _rkExpoente }
        set { _rkExpoente = newValue }
    }
}

extension PointLightComponent {
    public struct SurroundingsLight: Component, Equatable {
        public init() {}

        public static func __fromCore(_ coreComponent: __ComponentRef) -> PointLightComponent.SurroundingsLight {
            _rkLerComponente(coreComponent, PointLightComponent.SurroundingsLight.self)
        }

        public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

        public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PointLightComponent.SurroundingsLight.self) }

        public static func == (a: PointLightComponent.SurroundingsLight, b: PointLightComponent.SurroundingsLight) -> Bool { true }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct DirectionalLightComponent: Component, Equatable {
    public struct Shadow: Component, Equatable {
        public var depthBias: Float
        internal var _rkProjecao: DirectionalLightComponent.Shadow.ShadowProjectionType = .automatic(maximumDistance: 5)
        internal var _rkCulling: MaterialParameterTypes.FaceCulling? = nil

        @available(macOS, introduced: 10.15, deprecated: 15.0, message: "Use .shadowProjection = .automatic(maximumDistance:)")
        public var maximumDistance: Float {
            get {
                if case .automatic(let d) = _rkProjecao { return d }
                if case .fixed(_, let far, _) = _rkProjecao { return far }
                return 5
            }
            set { _rkProjecao = .automatic(maximumDistance: newValue) }
        }

        public init() {
            depthBias = 1
        }

        public init(maximumDistance: Float = 5.0, depthBias: Float = 1.0) {
            self.depthBias = depthBias
            _rkProjecao = .automatic(maximumDistance: maximumDistance)
        }

        public static func __fromCore(_ coreComponent: __ComponentRef) -> DirectionalLightComponent.Shadow {
            _rkLerComponente(coreComponent, DirectionalLightComponent.Shadow.self)
        }

        public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

        public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: DirectionalLightComponent.Shadow.self) }

        public static func == (a: DirectionalLightComponent.Shadow, b: DirectionalLightComponent.Shadow) -> Bool {
            a.depthBias == b.depthBias && a._rkProjecao == b._rkProjecao && a._rkCulling == b._rkCulling
        }
    }

    public var __color: CGColor
    public var intensity: Float
    public var isRealWorldProxy: Bool

    /// a criação pública com cor fica no módulo RealityKit (NSColor); aqui, a luz branca padrão do SDK
    internal init(_cor: CGColor = _rkCor(1, 1, 1, 1), intensidade: Float = 2145.7078, proxy: Bool = false) {
        __color = _cor
        intensity = intensidade
        isRealWorldProxy = proxy
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> DirectionalLightComponent { _rkLerComponente(coreComponent, DirectionalLightComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: DirectionalLightComponent.self) }

    public static func == (a: DirectionalLightComponent, b: DirectionalLightComponent) -> Bool {
        _rkCoresIguais(a.__color, b.__color) && a.intensity == b.intensity && a.isRealWorldProxy == b.isRealWorldProxy
    }
}

extension DirectionalLightComponent.Shadow {
    public typealias ShadowMapCullMode = MaterialParameterTypes.FaceCulling

    public var cullModeOverride: DirectionalLightComponent.Shadow.ShadowMapCullMode? {
        get { _rkCulling }
        set { _rkCulling = newValue }
    }

    public enum ShadowProjectionType: Equatable {
        case fixed(zNear: Float = 0.01, zFar: Float = 10, orthographicScale: Float = 1)
        case automatic(maximumDistance: Float = 5)

        public static func == (a: DirectionalLightComponent.Shadow.ShadowProjectionType, b: DirectionalLightComponent.Shadow.ShadowProjectionType) -> Bool {
            switch (a, b) {
            case let (.fixed(n1, f1, s1), .fixed(n2, f2, s2)): return n1 == n2 && f1 == f2 && s1 == s2
            case let (.automatic(d1), .automatic(d2)): return d1 == d2
            default: return false
            }
        }
    }

    public var shadowProjection: DirectionalLightComponent.Shadow.ShadowProjectionType {
        get { _rkProjecao }
        set { _rkProjecao = newValue }
    }

    public init(shadowProjection: DirectionalLightComponent.Shadow.ShadowProjectionType, depthBias: Float, cullMode: DirectionalLightComponent.Shadow.ShadowMapCullMode? = nil) {
        self.init()
        self.depthBias = depthBias
        _rkProjecao = shadowProjection
        _rkCulling = cullMode
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct SpotLightComponent: Component, Equatable {
    public struct Shadow: Component, Equatable {
        internal var _rkVies: Float = 1
        internal var _rkCulling: MaterialParameterTypes.FaceCulling? = nil
        internal var _rkPerto: SpotLightComponent.Shadow.ShadowClippingPlane = .automatic
        internal var _rkLonge: SpotLightComponent.Shadow.ShadowClippingPlane = .automatic

        public init() {}

        public static func __fromCore(_ coreComponent: __ComponentRef) -> SpotLightComponent.Shadow {
            _rkLerComponente(coreComponent, SpotLightComponent.Shadow.self)
        }

        public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

        public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SpotLightComponent.Shadow.self) }

        public static func == (a: SpotLightComponent.Shadow, b: SpotLightComponent.Shadow) -> Bool {
            a._rkVies == b._rkVies && a._rkCulling == b._rkCulling && a._rkPerto == b._rkPerto && a._rkLonge == b._rkLonge
        }
    }

    public var __color: CGColor
    public var intensity: Float
    public var innerAngleInDegrees: Float
    public var outerAngleInDegrees: Float
    public var attenuationRadius: Float
    internal var _rkExpoente: Float = 2

    /// a criação pública com cor fica no módulo RealityKit (NSColor); aqui, os valores padrão do SDK
    internal init(_cor: CGColor = _rkCor(1, 1, 1, 1), intensidade: Float = 6740.94, interno: Float = 45, externo: Float = 60, raio: Float = 10) {
        __color = _cor
        intensity = intensidade
        innerAngleInDegrees = interno
        outerAngleInDegrees = externo
        attenuationRadius = raio
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> SpotLightComponent { _rkLerComponente(coreComponent, SpotLightComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SpotLightComponent.self) }

    public static func == (a: SpotLightComponent, b: SpotLightComponent) -> Bool {
        _rkCoresIguais(a.__color, b.__color) && a.intensity == b.intensity
            && a.innerAngleInDegrees == b.innerAngleInDegrees && a.outerAngleInDegrees == b.outerAngleInDegrees
            && a.attenuationRadius == b.attenuationRadius && a._rkExpoente == b._rkExpoente
    }
}

extension SpotLightComponent {
    public var attenuationFalloffExponent: Float {
        get { _rkExpoente }
        set { _rkExpoente = newValue }
    }
}

extension SpotLightComponent.Shadow {
    public typealias ShadowMapCullMode = MaterialParameterTypes.FaceCulling

    public var depthBias: Float {
        get { _rkVies }
        set { _rkVies = newValue }
    }

    public var cullModeOverride: SpotLightComponent.Shadow.ShadowMapCullMode? {
        get { _rkCulling }
        set { _rkCulling = newValue }
    }

    public enum ShadowClippingPlane: Equatable {
        case automatic
        case fixed(Float)

        public static func == (a: SpotLightComponent.Shadow.ShadowClippingPlane, b: SpotLightComponent.Shadow.ShadowClippingPlane) -> Bool {
            switch (a, b) {
            case (.automatic, .automatic): return true
            case let (.fixed(x), .fixed(y)): return x == y
            default: return false
            }
        }
    }

    public var zNear: SpotLightComponent.Shadow.ShadowClippingPlane {
        get { _rkPerto }
        set { _rkPerto = newValue }
    }

    public var zFar: SpotLightComponent.Shadow.ShadowClippingPlane {
        get { _rkLonge }
        set { _rkLonge = newValue }
    }
}

extension SpotLightComponent {
    public struct SurroundingsLight: Component, Equatable {
        public init() {}

        public static func __fromCore(_ coreComponent: __ComponentRef) -> SpotLightComponent.SurroundingsLight {
            _rkLerComponente(coreComponent, SpotLightComponent.SurroundingsLight.self)
        }

        public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

        public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SpotLightComponent.SurroundingsLight.self) }

        public static func == (a: SpotLightComponent.SurroundingsLight, b: SpotLightComponent.SurroundingsLight) -> Bool { true }
    }
}

extension SpotLightComponent {
    public struct ProjectiveTexture: Component {
        public typealias TextureCoordinateTransform = MaterialParameterTypes.TextureCoordinateTransform

        public var coordinateTransform: SpotLightComponent.ProjectiveTexture.TextureCoordinateTransform
        public var texture: TextureResource

        public init(texture: TextureResource) {
            self.texture = texture
            coordinateTransform = .init()
        }

        public init(texture: TextureResource, scale: SIMD2<Float> = [1.0, 1.0]) {
            self.texture = texture
            coordinateTransform = .init(scale: scale)
        }

        public init(texture: TextureResource, coordinateTransform: SpotLightComponent.ProjectiveTexture.TextureCoordinateTransform) {
            self.texture = texture
            self.coordinateTransform = coordinateTransform
        }

        public static func == (lhs: SpotLightComponent.ProjectiveTexture, rhs: SpotLightComponent.ProjectiveTexture) -> Bool {
            lhs.texture === rhs.texture && lhs.coordinateTransform.offset == rhs.coordinateTransform.offset
                && lhs.coordinateTransform.scale == rhs.coordinateTransform.scale
                && lhs.coordinateTransform.rotation == rhs.coordinateTransform.rotation
        }

        public static func __fromCore(_ coreComponent: __ComponentRef) -> SpotLightComponent.ProjectiveTexture {
            _rkLerComponente(coreComponent, SpotLightComponent.ProjectiveTexture.self)
        }

        public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

        public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SpotLightComponent.ProjectiveTexture.self) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasPointLight: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPointLight {
    public var light: PointLightComponent {
        get { _rkLer(PointLightComponent.self) ?? PointLightComponent(cgColor: _rkCor(1, 1, 1, 1)) }
        set { _rkGravarDinamico(newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasDirectionalLight: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasDirectionalLight {
    public var light: DirectionalLightComponent {
        get { _rkLer(DirectionalLightComponent.self) ?? DirectionalLightComponent() }
        set { _rkGravarDinamico(newValue) }
    }

    public var shadow: DirectionalLightComponent.Shadow? {
        get { _rkLer(DirectionalLightComponent.Shadow.self) }
        set { _rkGravar(DirectionalLightComponent.Shadow.self, newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasSpotLight: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasSpotLight {
    public var light: SpotLightComponent {
        get { _rkLer(SpotLightComponent.self) ?? SpotLightComponent() }
        set { _rkGravarDinamico(newValue) }
    }

    public var shadow: SpotLightComponent.Shadow? {
        get { _rkLer(SpotLightComponent.Shadow.self) }
        set { _rkGravar(SpotLightComponent.Shadow.self, newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class SpotLight: Entity, HasSpotLight {
    public required init() {
        super.init()
        _rkGravarDinamico(SpotLightComponent())
    }

    @usableFromInline
    override internal init(_coreEntity: __EntityRef) {
        super.init(_coreEntity: _coreEntity)
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class DirectionalLight: Entity, HasDirectionalLight {
    public required init() {
        super.init()
        _rkGravarDinamico(DirectionalLightComponent())
    }

    @usableFromInline
    override internal init(_coreEntity: __EntityRef) {
        super.init(_coreEntity: _coreEntity)
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class PointLight: Entity, HasPointLight {
    public required init() {
        super.init()
        _rkGravarDinamico(PointLightComponent(cgColor: _rkCor(1, 1, 1, 1)))
    }

    @usableFromInline
    override internal init(_coreEntity: __EntityRef) {
        super.init(_coreEntity: _coreEntity)
    }
}

// MARK: - câmera

public enum CameraFieldOfViewOrientation {
    case horizontal
    case vertical
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct PerspectiveCameraComponent: Component, Equatable {
    public var near: Float
    public var far: Float
    public var fieldOfViewInDegrees: Float
    public var fieldOfViewOrientation: CameraFieldOfViewOrientation

    public init(near: Float = 0.01, far: Float = .infinity, fieldOfViewInDegrees: Float = 60.0) {
        self.init(near: near, far: far, fieldOfViewInDegrees: fieldOfViewInDegrees, fieldOfViewOrientation: .vertical)
    }

    public init(near: Float = 0.01, far: Float = .infinity, fieldOfViewInDegrees: Float = 60.0, fieldOfViewOrientation: CameraFieldOfViewOrientation = .vertical) {
        self.near = near
        self.far = far
        self.fieldOfViewInDegrees = fieldOfViewInDegrees
        self.fieldOfViewOrientation = fieldOfViewOrientation
    }

    public static func == (a: PerspectiveCameraComponent, b: PerspectiveCameraComponent) -> Bool {
        a.near == b.near && a.far == b.far && a.fieldOfViewInDegrees == b.fieldOfViewInDegrees
            && a.fieldOfViewOrientation == b.fieldOfViewOrientation
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension PerspectiveCameraComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> PerspectiveCameraComponent {
        _rkLerComponente(coreComponent, PerspectiveCameraComponent.self)
    }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PerspectiveCameraComponent.self) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasPerspectiveCamera: HasTransform {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasPerspectiveCamera {
    public var camera: PerspectiveCameraComponent {
        get {
            _rkLer(PerspectiveCameraComponent.self)
                ?? PerspectiveCameraComponent(near: 0.01, far: .infinity, fieldOfViewInDegrees: 60, fieldOfViewOrientation: .vertical)
        }
        set { _rkGravarDinamico(newValue) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class PerspectiveCamera: Entity, HasPerspectiveCamera {
    public required init() {
        super.init()
        _rkGravarDinamico(PerspectiveCameraComponent(near: 0.01, far: .infinity, fieldOfViewInDegrees: 60, fieldOfViewOrientation: .vertical))
    }
}
