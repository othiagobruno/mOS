// mOS — RealityFoundation, onda 9: pinos geométricos e juntas físicas (macOS 15), o componente de simulação física.
// Assinaturas do .swiftinterface do SDK. Como no resto do overlay, não há motor de física: as juntas e os pinos são
// dados da cena (o que o app monta e lê de volta), e os pinos dão posições e orientações de verdade a partir das
// transformações das entidades. Nenhuma junta é resolvida por um solver; isActive diz só se ela está numa cena.
import Foundation
import simd
import CoreGraphics

// MARK: - GeometricPin

public struct GeometricPin: Hashable {
    public var name: String
    internal var _rkPosicao: SIMD3<Float>
    internal var _rkOrientacao: simd_quatf
    internal var _rkJunta: String?
    weak public internal(set) var entity: Entity?

    public init(named name: String, offsetPosition: SIMD3<Float> = SIMD3<Float>(0, 0, 0), offsetOrientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)) {
        self.name = name
        _rkPosicao = offsetPosition
        _rkOrientacao = offsetOrientation
        _rkJunta = nil
        entity = nil
    }

    public init(named name: String, skeletalJointName: String, offsetPosition: SIMD3<Float> = SIMD3<Float>(0, 0, 0), offsetOrientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)) {
        self.init(named: name, offsetPosition: offsetPosition, offsetOrientation: offsetOrientation)
        _rkJunta = skeletalJointName
    }

    /// transformação do pino no espaço do mundo (a da entidade composta com o deslocamento)
    @MainActor internal func _rkMatrizMundo() -> simd_float4x4? {
        guard let e = entity else { return nil }
        return e._rkMatrizMundo() * Transform(scale: SIMD3<Float>(repeating: 1), rotation: _rkOrientacao, translation: _rkPosicao).matrix
    }

    @MainActor public var position: SIMD3<Float>? { position(relativeTo: nil) }

    @MainActor public var orientation: simd_quatf? { orientation(relativeTo: nil) }

    @MainActor public func position(relativeTo referenceEntity: Entity?) -> SIMD3<Float>? {
        guard let m = _rkMatrizMundo() else { return nil }
        let r = (referenceEntity?._rkMatrizMundo() ?? _rkIdentidade4).inverse * m
        return SIMD3<Float>(r.columns.3.x, r.columns.3.y, r.columns.3.z)
    }

    @MainActor public func orientation(relativeTo referenceEntity: Entity?) -> simd_quatf? {
        guard let m = _rkMatrizMundo() else { return nil }
        let r = (referenceEntity?._rkMatrizMundo() ?? _rkIdentidade4).inverse * m
        return Transform(matrix: r).rotation
    }

    public var offsetPosition: SIMD3<Float> {
        get { _rkPosicao }
        set { _rkPosicao = newValue }
    }

    public var offsetOrientation: simd_quatf {
        get { _rkOrientacao }
        set { _rkOrientacao = newValue }
    }

    public static func == (lhs: GeometricPin, rhs: GeometricPin) -> Bool {
        lhs.name == rhs.name && lhs._rkJunta == rhs._rkJunta && lhs._rkPosicao == rhs._rkPosicao
            && lhs._rkOrientacao.vector == rhs._rkOrientacao.vector && lhs.entity === rhs.entity
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(_rkJunta)
        if let e = entity { hasher.combine(ObjectIdentifier(e)) }
    }
}

extension HasTransform {
    /// move a entidade para que o pino de origem (desta entidade ou de um descendente) caia sobre o pino alvo
    @discardableResult
    public func align(_ originPin: GeometricPin, to targetPin: GeometricPin) -> simd_float4x4? {
        guard let origem = originPin._rkMatrizMundo(), let alvo = targetPin._rkMatrizMundo() else { return nil }
        let local = _rkMatrizMundo().inverse * origem
        let novo = alvo * local.inverse
        _rkDefinirMatrizMundo(novo)
        return novo
    }
}

extension Entity {
    /// prende esta entidade ao pino alvo: vira filha da entidade do alvo, com o pino de origem (ou a origem) sobre ele
    public func attach(_ source: GeometricPin? = nil, to target: GeometricPin) {
        guard let pai = target.entity, let alvo = target._rkMatrizMundo() else { return }
        let local: simd_float4x4
        if let s = source, let origem = s._rkMatrizMundo() {
            local = _rkMatrizMundo().inverse * origem
        } else {
            local = _rkIdentidade4
        }
        setParent(pai, preservingWorldTransform: false)
        _rkDefinirMatrizMundo(alvo * local.inverse)
    }

    public var pins: EntityGeometricPins { EntityGeometricPins(_entidade: self) }
}

// MARK: - pinos de uma entidade

@MainActor public struct EntityGeometricPins: Sequence {
    @MainActor public let entity: Entity

    internal init(_entidade: Entity) { entity = _entidade }

    private var _componente: GeometricPinsComponent {
        get { entity.components[GeometricPinsComponent.self] ?? GeometricPinsComponent() }
        nonmutating set { entity.components.set(newValue) }
    }

    @MainActor public subscript(name: String) -> GeometricPin? { _componente[name] }

    @discardableResult
    @MainActor public func set(named name: String, position: SIMD3<Float> = SIMD3<Float>(0, 0, 0), orientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)) -> GeometricPin {
        var p = GeometricPin(named: name, offsetPosition: position, offsetOrientation: orientation)
        p.entity = entity
        var c = _componente
        c.set(pin: p)
        _componente = c
        return p
    }

    @discardableResult
    @MainActor public func set(named name: String, position: SIMD3<Float> = SIMD3<Float>(0, 0, 0), orientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), relativeTo referenceEntity: Entity?) -> GeometricPin {
        // converte a posição e a orientação do espaço de referência para o espaço desta entidade
        let ref = referenceEntity?._rkMatrizMundo() ?? _rkIdentidade4
        let m = entity._rkMatrizMundo().inverse * ref
            * Transform(scale: SIMD3<Float>(repeating: 1), rotation: orientation, translation: position).matrix
        let t = Transform(matrix: m)
        return set(named: name, position: t.translation, orientation: t.rotation)
    }

    @discardableResult
    @MainActor public func set(named name: String, skeletalJointName: String, position: SIMD3<Float> = SIMD3<Float>(0, 0, 0), orientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)) -> GeometricPin {
        var p = GeometricPin(named: name, skeletalJointName: skeletalJointName, offsetPosition: position, offsetOrientation: orientation)
        p.entity = entity
        var c = _componente
        c.set(pin: p)
        _componente = c
        return p
    }

    @MainActor public func remove(named name: String) {
        guard var c = entity.components[GeometricPinsComponent.self] else { return }
        c.removePin(named: name)
        entity.components.set(c)
    }

    @MainActor public var count: Int { entity.components[GeometricPinsComponent.self]?._rkPinos.count ?? 0 }

    @MainActor public var isEmpty: Bool { count == 0 }

    public struct Iterator: IteratorProtocol {
        public typealias Element = GeometricPin
        internal var _pinos: [GeometricPin]
        internal var _i = 0
        public mutating func next() -> EntityGeometricPins.Iterator.Element? {
            guard _i < _pinos.count else { return nil }
            defer { _i += 1 }
            return _pinos[_i]
        }
    }

    public typealias Element = GeometricPin

    @MainActor public func makeIterator() -> EntityGeometricPins.Iterator {
        let pinos = (entity.components[GeometricPinsComponent.self]?._rkPinos ?? []).sorted { $0.name < $1.name }
        return Iterator(_pinos: pinos)
    }
}

extension EntityGeometricPins: Sendable {}

public struct GeometricPinsComponent: Component {
    internal var _rkPinos: [GeometricPin] = []

    public init() {}

    public var pins: Set<GeometricPin> { Set(_rkPinos) }

    public subscript(name: String) -> GeometricPin? { _rkPinos.first { $0.name == name } }

    @discardableResult
    public mutating func removePin(named name: String) -> GeometricPin? {
        guard let i = _rkPinos.firstIndex(where: { $0.name == name }) else { return nil }
        return _rkPinos.remove(at: i)
    }

    public mutating func set(pin: GeometricPin) {
        if let i = _rkPinos.firstIndex(where: { $0.name == pin.name }) { _rkPinos[i] = pin } else { _rkPinos.append(pin) }
    }
}

extension GeometricPinsComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> GeometricPinsComponent { _rkLerComponente(coreComponent, GeometricPinsComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: GeometricPinsComponent.self) }
}

// MARK: - juntas

public protocol PhysicsJoint: Equatable {
    var pin0: GeometricPin { get set }
    var pin1: GeometricPin { get set }
    var checksForInternalCollisions: Bool { get }
    var isActive: Bool { get }
}

/// erro de addToSimulation: os pinos precisam estar em entidades da mesma simulação
internal enum _RKErroJunta: Error, CustomStringConvertible {
    case pinoSemEntidade
    case simulacoesDiferentes
    var description: String {
        switch self {
        case .pinoSemEntidade: return "PhysicsJoint: os dois pinos precisam pertencer a uma entidade"
        case .simulacoesDiferentes: return "PhysicsJoint: os pinos estão em simulações físicas diferentes"
        }
    }
}

/// a junta está ativa quando as duas entidades dos pinos estão numa cena
@MainActor internal func _rkJuntaAtiva(_ p0: GeometricPin, _ p1: GeometricPin) -> Bool {
    guard let a = p0.entity, let b = p1.entity else { return false }
    return a.isActive && b.isActive
}

extension PhysicsJoint {
    @discardableResult
    @MainActor public func addToSimulation() throws -> Entity {
        guard let a = pin0.entity, let b = pin1.entity else { throw _RKErroJunta.pinoSemEntidade }
        let sa = PhysicsSimulationComponent.nearestSimulationEntity(for: a) ?? a._rkRaiz
        let sb = PhysicsSimulationComponent.nearestSimulationEntity(for: b) ?? b._rkRaiz
        guard sa === sb else { throw _RKErroJunta.simulacoesDiferentes }
        var c = sa.components[PhysicsJointsComponent.self] ?? PhysicsJointsComponent()
        c.joints.append(self)
        sa.components.set(c)
        return sa
    }
}

internal func _rkJuntasIguais(_ a: any PhysicsJoint, _ b: any PhysicsJoint) -> Bool {
    func abrir<J: PhysicsJoint>(_ x: J) -> Bool {
        guard let y = b as? J else { return false }
        return x == y
    }
    return abrir(a)
}

public struct PhysicsJoints: BidirectionalCollection, MutableCollection, RangeReplaceableCollection, Equatable, ExpressibleByArrayLiteral {
    internal var _rkJuntas: [any PhysicsJoint]

    public init() { _rkJuntas = [] }

    public init(arrayLiteral: any PhysicsJoint...) { _rkJuntas = arrayLiteral }

    public init(_ sequence: any Sequence<any PhysicsJoint>) { _rkJuntas = Array(sequence) }

    public let startIndex: Int = 0

    public var endIndex: Int { _rkJuntas.count }

    public typealias Element = PhysicsJoint
    public typealias Index = Int

    public func index(before i: Int) -> Int { i - 1 }

    public func index(after i: Int) -> Int { i + 1 }

    public var count: Int { _rkJuntas.count }

    public subscript(index: Int) -> any PhysicsJoint {
        get { _rkJuntas[index] }
        set { _rkJuntas[index] = newValue }
    }

    public mutating func replaceSubrange<C>(_ subrange: Range<Int>, with newElements: C) where C: Collection, C.Element == any PhysicsJoint {
        _rkJuntas.replaceSubrange(subrange, with: newElements)
    }

    public static func == (lhs: PhysicsJoints, rhs: PhysicsJoints) -> Bool {
        lhs._rkJuntas.count == rhs._rkJuntas.count && zip(lhs._rkJuntas, rhs._rkJuntas).allSatisfy { _rkJuntasIguais($0, $1) }
    }

    public typealias ArrayLiteralElement = any PhysicsJoint
    public typealias Indices = DefaultIndices<PhysicsJoints>
    public typealias Iterator = IndexingIterator<PhysicsJoints>
    public typealias SubSequence = Slice<PhysicsJoints>
}

public struct PhysicsCustomJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public var checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }

    public enum MotionLimit: Equatable {
        case fixed
        case unlimited
        case range(ClosedRange<Float>)
        public static func == (a: PhysicsCustomJoint.MotionLimit, b: PhysicsCustomJoint.MotionLimit) -> Bool {
            switch (a, b) {
            case (.fixed, .fixed), (.unlimited, .unlimited): return true
            case let (.range(x), .range(y)): return x == y
            default: return false
            }
        }
    }

    public var linearMotionAlongX: PhysicsCustomJoint.MotionLimit
    public var linearMotionAlongY: PhysicsCustomJoint.MotionLimit
    public var linearMotionAlongZ: PhysicsCustomJoint.MotionLimit
    public var angularMotionAroundX: PhysicsCustomJoint.MotionLimit
    public var angularMotionAroundY: PhysicsCustomJoint.MotionLimit
    public var angularMotionAroundZ: PhysicsCustomJoint.MotionLimit

    public init(pin0: GeometricPin, pin1: GeometricPin, linearMotionAlongX: PhysicsCustomJoint.MotionLimit = .fixed, linearMotionAlongY: PhysicsCustomJoint.MotionLimit = .fixed, linearMotionAlongZ: PhysicsCustomJoint.MotionLimit = .fixed, angularMotionAroundX: PhysicsCustomJoint.MotionLimit = .fixed, angularMotionAroundY: PhysicsCustomJoint.MotionLimit = .fixed, angularMotionAroundZ: PhysicsCustomJoint.MotionLimit = .fixed, checksForInternalCollisions: Bool = false) {
        self.pin0 = pin0
        self.pin1 = pin1
        self.linearMotionAlongX = linearMotionAlongX
        self.linearMotionAlongY = linearMotionAlongY
        self.linearMotionAlongZ = linearMotionAlongZ
        self.angularMotionAroundX = angularMotionAroundX
        self.angularMotionAroundY = angularMotionAroundY
        self.angularMotionAroundZ = angularMotionAroundZ
        self.checksForInternalCollisions = checksForInternalCollisions
    }

    public static func == (a: PhysicsCustomJoint, b: PhysicsCustomJoint) -> Bool {
        a.pin0 == b.pin0 && a.pin1 == b.pin1 && a.checksForInternalCollisions == b.checksForInternalCollisions
            && a.linearMotionAlongX == b.linearMotionAlongX && a.linearMotionAlongY == b.linearMotionAlongY
            && a.linearMotionAlongZ == b.linearMotionAlongZ && a.angularMotionAroundX == b.angularMotionAroundX
            && a.angularMotionAroundY == b.angularMotionAroundY && a.angularMotionAroundZ == b.angularMotionAroundZ
    }
}

public struct PhysicsFixedJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public let checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }

    public init(pin0: GeometricPin, pin1: GeometricPin) {
        self.pin0 = pin0
        self.pin1 = pin1
        checksForInternalCollisions = false
    }

    public static func == (a: PhysicsFixedJoint, b: PhysicsFixedJoint) -> Bool {
        a.pin0 == b.pin0 && a.pin1 == b.pin1 && a.checksForInternalCollisions == b.checksForInternalCollisions
    }
}

public struct PhysicsDistanceJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public var checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }
    public var distanceLimit: ClosedRange<Float>
    public var tolerance: Float

    public init(pin0: GeometricPin, pin1: GeometricPin, distanceLimit: ClosedRange<Float>, checksForInternalCollisions: Bool = false) {
        self.pin0 = pin0
        self.pin1 = pin1
        self.distanceLimit = distanceLimit
        self.checksForInternalCollisions = checksForInternalCollisions
        // tolerância padrão (a mesma do RealityKit do macOS)
        tolerance = 0.01
    }

    public static func == (a: PhysicsDistanceJoint, b: PhysicsDistanceJoint) -> Bool {
        a.pin0 == b.pin0 && a.pin1 == b.pin1 && a.checksForInternalCollisions == b.checksForInternalCollisions
            && a.distanceLimit == b.distanceLimit && a.tolerance == b.tolerance
    }
}

public struct PhysicsRevoluteJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public var checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }
    public var angularLimit: ClosedRange<Float>?

    public init(pin0: GeometricPin, pin1: GeometricPin, angularLimit: ClosedRange<Float>? = nil, checksForInternalCollisions: Bool = false) {
        self.pin0 = pin0
        self.pin1 = pin1
        self.angularLimit = angularLimit
        self.checksForInternalCollisions = checksForInternalCollisions
    }

    public static func == (a: PhysicsRevoluteJoint, b: PhysicsRevoluteJoint) -> Bool {
        a.pin0 == b.pin0 && a.pin1 == b.pin1 && a.checksForInternalCollisions == b.checksForInternalCollisions && a.angularLimit == b.angularLimit
    }
}

public struct PhysicsPrismaticJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public var checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }
    public var linearLimit: ClosedRange<Float>?

    public init(pin0: GeometricPin, pin1: GeometricPin, linearLimit: ClosedRange<Float>? = nil, checksForInternalCollisions: Bool = false) {
        self.pin0 = pin0
        self.pin1 = pin1
        self.linearLimit = linearLimit
        self.checksForInternalCollisions = checksForInternalCollisions
    }

    public static func == (a: PhysicsPrismaticJoint, b: PhysicsPrismaticJoint) -> Bool {
        a.pin0 == b.pin0 && a.pin1 == b.pin1 && a.checksForInternalCollisions == b.checksForInternalCollisions && a.linearLimit == b.linearLimit
    }
}

public struct PhysicsSphericalJoint: PhysicsJoint {
    public var pin0: GeometricPin
    public var pin1: GeometricPin
    public var checksForInternalCollisions: Bool
    public var isActive: Bool { MainActor.assumeIsolated { _rkJuntaAtiva(pin0, pin1) } }
    public var angularLimitInYZ: (Float, Float)?

    public init(pin0: GeometricPin, pin1: GeometricPin, angularLimitInYZ: (Float, Float)? = nil, checksForInternalCollisions: Bool = false) {
        self.pin0 = pin0
        self.pin1 = pin1
        self.angularLimitInYZ = angularLimitInYZ
        self.checksForInternalCollisions = checksForInternalCollisions
    }

    public static func == (lhs: PhysicsSphericalJoint, rhs: PhysicsSphericalJoint) -> Bool {
        guard lhs.pin0 == rhs.pin0, lhs.pin1 == rhs.pin1, lhs.checksForInternalCollisions == rhs.checksForInternalCollisions else { return false }
        switch (lhs.angularLimitInYZ, rhs.angularLimitInYZ) {
        case (nil, nil): return true
        case let (a?, b?): return a.0 == b.0 && a.1 == b.1
        default: return false
        }
    }
}

public struct PhysicsJointsComponent: Component, Equatable {
    public init() { joints = PhysicsJoints() }
    public var joints: PhysicsJoints
    public static func == (a: PhysicsJointsComponent, b: PhysicsJointsComponent) -> Bool { a.joints == b.joints }
}

extension PhysicsJointsComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> PhysicsJointsComponent { _rkLerComponente(coreComponent, PhysicsJointsComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PhysicsJointsComponent.self) }
}

// MARK: - PhysicsSimulationComponent

public struct PhysicsSimulationComponent: Component, Equatable {
    public struct CollisionOptions: OptionSet {
        public static let none: PhysicsSimulationComponent.CollisionOptions = CollisionOptions(rawValue: 0)
        public static let reportKinematicVsStatic: PhysicsSimulationComponent.CollisionOptions = CollisionOptions(rawValue: 1 << 0)
        public static let reportKinematicVsKinematic: PhysicsSimulationComponent.CollisionOptions = CollisionOptions(rawValue: 1 << 1)
        public static let all: PhysicsSimulationComponent.CollisionOptions = CollisionOptions(rawValue: 0b11)
        public let rawValue: UInt8
        public init(rawValue: UInt8) { self.rawValue = rawValue }
        public typealias ArrayLiteralElement = PhysicsSimulationComponent.CollisionOptions
        public typealias Element = PhysicsSimulationComponent.CollisionOptions
        public typealias RawValue = UInt8
    }

    public struct SolverIterations: Equatable {
        public init(positionIterations: Int = 6, velocityIterations: Int = 1) {
            self.positionIterations = positionIterations
            self.velocityIterations = velocityIterations
        }
        public var positionIterations: Int
        public var velocityIterations: Int
        public static func == (a: PhysicsSimulationComponent.SolverIterations, b: PhysicsSimulationComponent.SolverIterations) -> Bool {
            a.positionIterations == b.positionIterations && a.velocityIterations == b.velocityIterations
        }
    }

    public var solverIterations: PhysicsSimulationComponent.SolverIterations

    /// a entidade mais próxima (ela mesma ou um ancestral) que tem um PhysicsSimulationComponent
    public static func nearestSimulationEntity(for entity: Entity) -> Entity? {
        MainActor.assumeIsolated {
            var e: Entity? = entity
            while let x = e {
                if x.components.has(PhysicsSimulationComponent.self) { return x }
                e = x.parent
            }
            return nil
        }
    }

    public init() {
        solverIterations = SolverIterations()
        gravity = SIMD3<Float>(0, -9.81, 0)
        collisionOptions = .none
    }

    public var gravity: SIMD3<Float>
    public var collisionOptions: PhysicsSimulationComponent.CollisionOptions

    public static func __fromCore(_ coreComponent: __ComponentRef) -> PhysicsSimulationComponent { _rkLerComponente(coreComponent, PhysicsSimulationComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: PhysicsSimulationComponent.self) }

    public static func == (a: PhysicsSimulationComponent, b: PhysicsSimulationComponent) -> Bool {
        a.solverIterations == b.solverIterations && a.gravity == b.gravity && a.collisionOptions == b.collisionOptions
    }
}
