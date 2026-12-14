// mOS — RealityFoundation, onda 9: efeitos de força (macOS 15): o protocolo, os parâmetros por corpo, os efeitos
// prontos (constante, arrasto, radial, vórtice, turbulência, radial constante), os decaimentos e o componente.
// Assinaturas do .swiftinterface do SDK; os modos de força, os tipos de parâmetro e o formato Codable foram
// conferidos no RealityKit do macOS. As fórmulas dos efeitos prontos são as da física clássica (mola radial, arrasto
// linear, circulação em torno de um eixo, ruído suave). Sem motor de física, ninguém chama update(parameters:) a cada
// passo; o efeito calcula as forças quando um ForceEffectParameters é montado e passado a ele.
import Foundation
import simd

public protocol ForceEffectProtocol {
    var parameterTypes: PhysicsBodyParameterTypes { get }
    var forceMode: ForceMode { get }
    func update(parameters: inout ForceEffectParameters)
}

/// tratadores registrados por tipo de efeito (o motor os chamaria a cada passo, depois de update)
internal let _rkTravaEfeitos = _RKTrava()
nonisolated(unsafe) internal var _rkEfeitosRegistrados: [ObjectIdentifier: Any] = [:]

extension ForceEffectProtocol {
    public var parameterTypes: PhysicsBodyParameterTypes { [] }

    /// sem implementação própria, o efeito não aplica força a nenhum corpo
    public func update(parameters: inout ForceEffectParameters) {}

    @preconcurrency @MainActor public static func register(_ updateHandler: (@MainActor (inout ForceEffectEvent<Self>) -> Void)? = nil) {
        _rkTravaEfeitos.com { _rkEfeitosRegistrados[ObjectIdentifier(Self.self)] = updateHandler as Any }
    }
}

extension ForceEffectProtocol where Self: Decodable, Self: Encodable {
    @preconcurrency @MainActor public static func register(_ updateHandler: (@MainActor (inout ForceEffectEvent<Self>) -> Void)? = nil) {
        _rkTravaEfeitos.com { _rkEfeitosRegistrados[ObjectIdentifier(Self.self)] = updateHandler as Any }
    }
}

public protocol ForceEffectBase {
    associatedtype ForceEffectType: ForceEffectProtocol
    var effect: Self.ForceEffectType { get }
    var spatialFalloff: SpatialForceFalloff? { get }
    var timedFalloff: TimedForceFalloff? { get }
    var position: SIMD3<Float> { get }
    var orientation: simd_quatf { get }
    var strengthScale: Float { get }
    var mask: CollisionGroup { get }
}

public struct ForceEffect<ForceEffectType>: ForceEffectBase where ForceEffectType: ForceEffectProtocol {
    public init(effect: ForceEffectType, strengthScale: Double = 1.0, spatialFalloff: SpatialForceFalloff? = nil, timedFalloff: TimedForceFalloff? = nil, position: SIMD3<Float> = SIMD3<Float>(0, 0, 0), orientation: simd_quatf = simd_quaternion(0, 0, 0, 1), mask: CollisionGroup = .all) {
        self.effect = effect
        self.strengthScale = Float(strengthScale)
        self.spatialFalloff = spatialFalloff
        self.timedFalloff = timedFalloff
        self.position = position
        self.orientation = orientation
        self.mask = mask
    }
    public var effect: ForceEffectType
    public var spatialFalloff: SpatialForceFalloff?
    public var timedFalloff: TimedForceFalloff?
    public var position: SIMD3<Float>
    public var orientation: simd_quatf
    public var strengthScale: Float
    public var mask: CollisionGroup
}

/// armazenamento das forças e torques que o efeito escreve
internal final class _RKSaidaForcas {
    var forcas: [SIMD3<Float>]
    var torques: [SIMD3<Float>]
    init(_ n: Int) {
        forcas = Array(repeating: .zero, count: n)
        torques = Array(repeating: .zero, count: n)
    }
}

public struct ForceEffectParameters {
    public let entity: Entity
    public let physicsBodyCount: Int
    public let fixedDeltaTime: TimeInterval
    public let elapsedTime: TimeInterval
    public let positions: UnsafeForceEffectBuffer<SIMD3<Float>>?
    public let orientations: UnsafeForceEffectBuffer<simd_quatf>?
    public let velocities: UnsafeForceEffectBuffer<SIMD3<Float>>?
    public let angularVelocities: UnsafeForceEffectBuffer<SIMD3<Float>>?
    public let distances: UnsafeForceEffectBuffer<Float>?
    public let masses: UnsafeForceEffectBuffer<Float>?
    public let inertiaTensors: UnsafeForceEffectBuffer<simd_float3x3>?
    internal let _rkSaida: _RKSaidaForcas

    internal init(_entidade: Entity, _quantidade: Int, _passo: TimeInterval, _decorrido: TimeInterval,
                  _posicoes: UnsafeForceEffectBuffer<SIMD3<Float>>?, _orientacoes: UnsafeForceEffectBuffer<simd_quatf>?,
                  _velocidades: UnsafeForceEffectBuffer<SIMD3<Float>>?, _angulares: UnsafeForceEffectBuffer<SIMD3<Float>>?,
                  _distancias: UnsafeForceEffectBuffer<Float>?, _massas: UnsafeForceEffectBuffer<Float>?,
                  _inercias: UnsafeForceEffectBuffer<simd_float3x3>?) {
        entity = _entidade
        physicsBodyCount = _quantidade
        fixedDeltaTime = _passo
        elapsedTime = _decorrido
        positions = _posicoes
        orientations = _orientacoes
        velocities = _velocidades
        angularVelocities = _angulares
        distances = _distancias
        masses = _massas
        inertiaTensors = _inercias
        _rkSaida = _RKSaidaForcas(_quantidade)
    }

    public func setForce(_ force: SIMD3<Float>, index: Int) {
        guard index >= 0, index < physicsBodyCount else { return }
        _rkSaida.forcas[index] = force
    }

    public func setTorque(_ torque: SIMD3<Float>, index: Int) {
        guard index >= 0, index < physicsBodyCount else { return }
        _rkSaida.torques[index] = torque
    }
}

public struct ForceEffectComponent: Component {
    public var effects: [any ForceEffectBase]

    public init(effects: [any ForceEffectBase], simulationState: ForceEffectComponent.SimulationState = .start) {
        self.effects = effects
        self.simulationState = simulationState
    }

    public init(effect: any ForceEffectBase) { self.init(effects: [effect]) }

    public enum SimulationState {
        case start
        case pause
        case resume
    }

    public var simulationState: ForceEffectComponent.SimulationState?

    public static func __fromCore(_ coreComponent: __ComponentRef) -> ForceEffectComponent { _rkLerComponente(coreComponent, ForceEffectComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ForceEffectComponent.self) }
}

public enum ForceEffectBounds {
    case sphere(radius: Double)
}

public struct SpatialForceFalloff {
    public init(bounds: ForceEffectBounds, rate: Double = 1.0, distanceOffset: Double = 0) {
        self.bounds = bounds
        self.rate = rate
        self.distanceOffset = distanceOffset
    }
    public var distanceOffset: Double
    public var bounds: ForceEffectBounds
    public var rate: Double
}

public struct TimedForceFalloff {
    public init(duration: TimeInterval, rate: Double = 1.0) {
        self.duration = duration
        self.rate = rate
    }
    public var duration: TimeInterval
    public var rate: Double
}

public enum ForceMode: Codable, Equatable {
    case force
    case acceleration
    case impulse
    case velocity
}

extension ForceMode: Hashable {}

public struct UnsafeForceEffectBuffer<T>: Sequence {
    internal let _rkDados: UnsafeBufferPointer<T>

    internal init(_dados: UnsafeBufferPointer<T>) { _rkDados = _dados }

    public subscript(index: Int) -> T { _rkDados[index] }

    public struct Iterator: IteratorProtocol {
        internal var _rkBase: UnsafeBufferPointer<T>.Iterator
        public mutating func next() -> T? { _rkBase.next() }
        public typealias Element = T
    }

    public func makeIterator() -> UnsafeForceEffectBuffer<T>.Iterator { Iterator(_rkBase: _rkDados.makeIterator()) }

    public var count: Int { _rkDados.count }

    public typealias Element = T
}

public struct PhysicsBodyParameterTypes: Codable, OptionSet {
    public static let position: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 0)
    public static let orientation: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 1)
    public static let velocity: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 2)
    public static let angularVelocity: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 3)
    public static let distance: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 4)
    public static let mass: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 5)
    public static let inertiaTensor: PhysicsBodyParameterTypes = PhysicsBodyParameterTypes(rawValue: 1 << 6)
    public let rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }
    public typealias ArrayLiteralElement = PhysicsBodyParameterTypes
    public typealias Element = PhysicsBodyParameterTypes
    public typealias RawValue = UInt32
}

public struct ForceEffectEvent<ForceEffectType> where ForceEffectType: ForceEffectProtocol {
    public var effect: ForceEffectType
    public var parameters: ForceEffectParameters
}

// MARK: - efeitos prontos

/// vetor unitário (ou zero)
internal func _rkUnitario(_ v: SIMD3<Float>) -> SIMD3<Float> {
    let n = simd_length(v)
    return n > 0 ? v / n : .zero
}

public struct ConstantForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double, direction: SIMD3<Float>) {
        self.strength = Float(strength)
        self.direction = direction
        forceMode = .force
    }

    /// a mesma força em todos os corpos, na direção dada
    public func update(parameters: inout ForceEffectParameters) {
        let f = strength * _rkUnitario(direction)
        for i in 0..<parameters.physicsBodyCount { parameters.setForce(f, index: i) }
    }

    public let strength: Float
    public let direction: SIMD3<Float>
    public var parameterTypes: PhysicsBodyParameterTypes { [] }
    public var forceMode: ForceMode
}

public struct DragForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double) {
        self.strength = Float(strength)
        forceMode = .force
    }

    /// arrasto linear: contrária à velocidade e proporcional a ela
    public func update(parameters: inout ForceEffectParameters) {
        guard let v = parameters.velocities else { return }
        for i in 0..<Swift.min(parameters.physicsBodyCount, v.count) { parameters.setForce(-strength * v[i], index: i) }
    }

    public let strength: Float
    public var parameterTypes: PhysicsBodyParameterTypes { .velocity }
    public var forceMode: ForceMode
}

public struct RadialForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double, restDistance: Double) {
        self.strength = Float(strength)
        self.restDistance = Float(restDistance)
        forceMode = .force
    }

    /// mola radial: puxa para o centro além da distância de repouso e empurra para fora aquém dela
    public func update(parameters: inout ForceEffectParameters) {
        guard let p = parameters.positions else { return }
        for i in 0..<Swift.min(parameters.physicsBodyCount, p.count) {
            let d = simd_length(p[i])
            parameters.setForce(strength * (restDistance - d) * _rkUnitario(p[i]), index: i)
        }
    }

    public let strength: Float
    public let restDistance: Float
    public var parameterTypes: PhysicsBodyParameterTypes { .position }
    public var forceMode: ForceMode
}

public struct VortexForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double, axis: SIMD3<Float>) {
        self.strength = Float(strength)
        self.axis = axis
        forceMode = .force
    }

    /// circulação em torno do eixo (regra da mão direita), proporcional à distância ao eixo
    public func update(parameters: inout ForceEffectParameters) {
        guard let p = parameters.positions else { return }
        let e = _rkUnitario(axis)
        for i in 0..<Swift.min(parameters.physicsBodyCount, p.count) {
            parameters.setForce(strength * simd_cross(e, p[i]), index: i)
        }
    }

    public let strength: Float
    public let axis: SIMD3<Float>
    public var parameterTypes: PhysicsBodyParameterTypes { .position }
    public var forceMode: ForceMode
}

/// ruído de valor 3D suave (interpolação cúbica entre os vértices de uma grade com valores pseudoaleatórios)
internal func _rkRuido(_ p: SIMD3<Float>, _ semente: UInt32) -> Float {
    func h(_ x: Int32, _ y: Int32, _ z: Int32) -> Float {
        var n = UInt32(bitPattern: x &* 73856093) ^ UInt32(bitPattern: y &* 19349663) ^ UInt32(bitPattern: z &* 83492791) ^ semente
        n = (n ^ (n >> 13)) &* 1274126177
        n ^= n >> 16
        return Float(n & 0xFFFF) / 32767.5 - 1
    }
    let b = SIMD3<Float>(floor(p.x), floor(p.y), floor(p.z))
    let f = p - b
    let s = f * f * (3 - 2 * f)
    let x = Int32(b.x), y = Int32(b.y), z = Int32(b.z)
    func l(_ a: Float, _ c: Float, _ t: Float) -> Float { a + (c - a) * t }
    let x00 = l(h(x, y, z), h(x + 1, y, z), s.x)
    let x10 = l(h(x, y + 1, z), h(x + 1, y + 1, z), s.x)
    let x01 = l(h(x, y, z + 1), h(x + 1, y, z + 1), s.x)
    let x11 = l(h(x, y + 1, z + 1), h(x + 1, y + 1, z + 1), s.x)
    return l(l(x00, x10, s.y), l(x01, x11, s.y), s.z)
}

public struct TurbulenceForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double, smoothness: Double, speed: Double) {
        self.strength = Float(strength)
        self.smoothness = Float(smoothness)
        self.speed = Float(speed)
        forceMode = .force
    }

    /// força de um campo de ruído suave que muda com o tempo; quanto maior a suavidade, maior a escala do campo
    public func update(parameters: inout ForceEffectParameters) {
        guard let p = parameters.positions else { return }
        let escala = 1 / Swift.max(smoothness, 1e-3)
        let t = Float(parameters.elapsedTime) * speed
        for i in 0..<Swift.min(parameters.physicsBodyCount, p.count) {
            let q = p[i] * escala + SIMD3<Float>(repeating: t)
            let f = SIMD3<Float>(_rkRuido(q, 0x9E37_79B9), _rkRuido(q, 0x85EB_CA6B), _rkRuido(q, 0xC2B2_AE35))
            parameters.setForce(strength * f, index: i)
        }
    }

    public let strength: Float
    public let smoothness: Float
    public let speed: Float
    public var parameterTypes: PhysicsBodyParameterTypes { [.position, .velocity] }
    public var forceMode: ForceMode
}

public struct ConstantRadialForceEffect: ForceEffectProtocol, Codable {
    public init(strength: Double) {
        self.strength = Float(strength)
        forceMode = .force
    }

    /// força de módulo constante na direção do centro (força positiva atrai, negativa repele)
    public func update(parameters: inout ForceEffectParameters) {
        guard let p = parameters.positions else { return }
        for i in 0..<Swift.min(parameters.physicsBodyCount, p.count) {
            parameters.setForce(-strength * _rkUnitario(p[i]), index: i)
        }
    }

    public let strength: Float
    public var parameterTypes: PhysicsBodyParameterTypes { .position }
    public var forceMode: ForceMode
}
