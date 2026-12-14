// mOS — RealityFoundation, onda 9: controlador de personagem (macOS 12), nível de detalhe e recorte (macOS 27) e o
// componente de texto (macOS 15). Assinaturas do .swiftinterface do SDK; os valores padrão foram conferidos no
// RealityKit do macOS. moveCharacter não tem um mundo de colisão por trás (não há motor de física): o personagem anda
// o deslocamento inteiro, como numa cena sem nenhum colisor, e o estado guarda a velocidade resultante.
import Foundation
import simd
import CoreGraphics

// MARK: - CharacterControllerComponent

public struct CharacterControllerComponent: Component {
    public struct Collision {
        public init(characterEntity: Entity, hitEntity: Entity, hitPosition: SIMD3<Float>, hitNormal: SIMD3<Float>, moveDirection: SIMD3<Float>, moveDistance: Float) {
            self.characterEntity = characterEntity
            self.hitEntity = hitEntity
            self.hitPosition = hitPosition
            self.hitNormal = hitNormal
            self.moveDirection = moveDirection
            self.moveDistance = moveDistance
        }
        public var characterEntity: Entity
        public var hitEntity: Entity
        public var hitPosition: SIMD3<Float>
        public var hitNormal: SIMD3<Float>
        public var moveDirection: SIMD3<Float>
        public var moveDistance: Float
    }

    public struct CollisionFlags: OptionSet {
        public init(rawValue: UInt8) { self.rawValue = rawValue }
        public let rawValue: UInt8
        public static let none: CharacterControllerComponent.CollisionFlags = CollisionFlags(rawValue: 0)
        public static let side: CharacterControllerComponent.CollisionFlags = CollisionFlags(rawValue: 1 << 0)
        public static let top: CharacterControllerComponent.CollisionFlags = CollisionFlags(rawValue: 1 << 1)
        public static let bottom: CharacterControllerComponent.CollisionFlags = CollisionFlags(rawValue: 1 << 2)
        public typealias ArrayLiteralElement = CharacterControllerComponent.CollisionFlags
        public typealias Element = CharacterControllerComponent.CollisionFlags
        public typealias RawValue = UInt8
    }

    public init() {
        self.init(radius: CharacterControllerComponent.defaultRadius, height: CharacterControllerComponent.defaultHeight)
    }

    public init(radius: Float, height: Float, skinWidth: Float = defaultSkinWidth, slopeLimit: Float = defaultSlopeLimit, stepLimit: Float = defaultStepLimit, upVector: SIMD3<Float> = defaultUpVector, collisionFilter: CollisionFilter = .default) {
        self.radius = radius
        self.height = height
        self.skinWidth = skinWidth
        self.slopeLimit = slopeLimit
        self.stepLimit = stepLimit
        self.upVector = upVector
        self.collisionFilter = collisionFilter
    }

    public var radius: Float
    public var height: Float
    public var skinWidth: Float
    public var slopeLimit: Float
    public var stepLimit: Float
    public var upVector: SIMD3<Float>
    public var collisionFilter: CollisionFilter

    public static let defaultRadius: Float = 0.25
    public static let defaultHeight: Float = 2.0
    public static let defaultSkinWidth: Float = 0.01
    /// 45 graus em radianos
    public static let defaultSlopeLimit: Float = 0.785398
    public static let defaultStepLimit: Float = 0.2
    public static let defaultUpVector: SIMD3<Float> = SIMD3<Float>(0, 1, 0)
}

extension CharacterControllerComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> CharacterControllerComponent { _rkLerComponente(coreComponent, CharacterControllerComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: CharacterControllerComponent.self) }
}

public struct CharacterControllerStateComponent: Component {
    public init() {
        velocity = .zero
        isOnGround = false
    }
    internal init(_velocidade: SIMD3<Float>, _noChao: Bool) {
        velocity = _velocidade
        isOnGround = _noChao
    }
    public let velocity: SIMD3<Float>
    public let isOnGround: Bool
}

extension CharacterControllerStateComponent {
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: CharacterControllerStateComponent.self) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> CharacterControllerStateComponent { _rkLerComponente(coreComponent, CharacterControllerStateComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
}

extension Entity {
    /// move o personagem pelo deslocamento (no espaço da referência); sem colisores no caminho, não há contato
    @discardableResult
    public func moveCharacter(by moveDelta: SIMD3<Float>, deltaTime: Float, relativeTo referenceEntity: Entity?, collisionHandler: ((CharacterControllerComponent.Collision) -> Void)? = nil) -> CharacterControllerComponent.CollisionFlags {
        guard components.has(CharacterControllerComponent.self) else { return .none }
        let ref = referenceEntity?._rkMatrizMundo() ?? _rkIdentidade4
        let d4 = ref * SIMD4<Float>(moveDelta.x, moveDelta.y, moveDelta.z, 0)
        let delta = SIMD3<Float>(d4.x, d4.y, d4.z)
        let atual = position(relativeTo: nil)
        setPosition(atual + delta, relativeTo: nil)
        let v = deltaTime > 0 ? delta / deltaTime : .zero
        components.set(CharacterControllerStateComponent(_velocidade: v, _noChao: false))
        return .none
    }

    public func teleportCharacter(to position: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        setPosition(position, relativeTo: referenceEntity)
        if components.has(CharacterControllerComponent.self) {
            components.set(CharacterControllerStateComponent(_velocidade: .zero, _noChao: false))
        }
    }

    public var characterController: CharacterControllerComponent? {
        get { components[CharacterControllerComponent.self] }
        set {
            if let v = newValue { components.set(v) } else { components.remove(CharacterControllerComponent.self) }
        }
    }

    public var characterControllerState: CharacterControllerStateComponent? {
        get { components[CharacterControllerStateComponent.self] }
        set {
            if let v = newValue { components.set(v) } else { components.remove(CharacterControllerStateComponent.self) }
        }
    }
}

// MARK: - LevelOfDetailComponent

public struct LevelOfDetailComponent: Component {
    public typealias DetailLevel = [Entity]

    public struct SelectionStrategy {
        internal enum _Tipo {
            case resolucao(ResolutionMetric)
            case distancia([Float])
            case area([Float])
        }
        internal let _rkTipo: _Tipo

        public struct ResolutionMetric {
            public struct DirectionalSwitchingResolutions {
                public init(positiveX: Float, negativeX: Float, positiveY: Float, negativeY: Float, positiveZ: Float, negativeZ: Float) {
                    self.positiveX = positiveX
                    self.negativeX = negativeX
                    self.positiveY = positiveY
                    self.negativeY = negativeY
                    self.positiveZ = positiveZ
                    self.negativeZ = negativeZ
                }
                public init() { self.init(positiveX: 0, negativeX: 0, positiveY: 0, negativeY: 0, positiveZ: 0, negativeZ: 0) }
                public var positiveX: Float
                public var negativeX: Float
                public var positiveY: Float
                public var negativeY: Float
                public var positiveZ: Float
                public var negativeZ: Float
            }
            public init(switchingResolutions: [LevelOfDetailComponent.SelectionStrategy.ResolutionMetric.DirectionalSwitchingResolutions], boundingBox: BoundingBox) {
                self.switchingResolutions = switchingResolutions
                self.boundingBox = boundingBox
            }
            public var switchingResolutions: [LevelOfDetailComponent.SelectionStrategy.ResolutionMetric.DirectionalSwitchingResolutions]
            public let boundingBox: BoundingBox
        }

        public static func resolutionMetric(switchingResolutions: [LevelOfDetailComponent.SelectionStrategy.ResolutionMetric.DirectionalSwitchingResolutions], boundingBox: BoundingBox) -> LevelOfDetailComponent.SelectionStrategy {
            SelectionStrategy(_rkTipo: .resolucao(ResolutionMetric(switchingResolutions: switchingResolutions, boundingBox: boundingBox)))
        }
        public static func cameraDistance(_ thresholds: [Float]) -> LevelOfDetailComponent.SelectionStrategy { SelectionStrategy(_rkTipo: .distancia(thresholds)) }
        public static func screenArea(_ thresholds: [Float]) -> LevelOfDetailComponent.SelectionStrategy { SelectionStrategy(_rkTipo: .area(thresholds)) }
    }

    public struct LevelSelection {
        /// -1: o renderizador escolhe; outro valor: nível fixo
        internal let _rkIndice: Int
        public static let automatic: LevelOfDetailComponent.LevelSelection = LevelSelection(_rkIndice: -1)
        public static func fixed(_ level: Int) -> LevelOfDetailComponent.LevelSelection { LevelSelection(_rkIndice: Swift.max(0, level)) }
    }

    public init(levels: [LevelOfDetailComponent.DetailLevel], switchingAt strategy: LevelOfDetailComponent.SelectionStrategy) {
        self.levels = levels
        self.strategy = strategy
        levelSelection = .automatic
    }

    public var levels: [LevelOfDetailComponent.DetailLevel]
    public var strategy: LevelOfDetailComponent.SelectionStrategy
    public var levelSelection: LevelOfDetailComponent.LevelSelection

    public static func addByCameraDistance(to entity: Entity, levels: [(entities: LevelOfDetailComponent.DetailLevel, maxDistance: Float)]) {
        let c = LevelOfDetailComponent(levels: levels.map { $0.entities }, switchingAt: .cameraDistance(levels.map { $0.maxDistance }))
        MainActor.assumeIsolated { entity.components.set(c) }
    }

    public static func addByScreenArea(to entity: Entity, levels: [(entities: LevelOfDetailComponent.DetailLevel, minArea: Float)]) {
        let c = LevelOfDetailComponent(levels: levels.map { $0.entities }, switchingAt: .screenArea(levels.map { $0.minArea }))
        MainActor.assumeIsolated { entity.components.set(c) }
    }

    public static func addByResolutionMetric(to entity: Entity, levels: [(entities: LevelOfDetailComponent.DetailLevel, switchingResolutions: LevelOfDetailComponent.SelectionStrategy.ResolutionMetric.DirectionalSwitchingResolutions)], boundingBox: BoundingBox) {
        let c = LevelOfDetailComponent(levels: levels.map { $0.entities }, switchingAt: .resolutionMetric(switchingResolutions: levels.map { $0.switchingResolutions }, boundingBox: boundingBox))
        MainActor.assumeIsolated { entity.components.set(c) }
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> LevelOfDetailComponent { _rkLerComponente(coreComponent, LevelOfDetailComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: LevelOfDetailComponent.self) }
}

// MARK: - ClippingComponent

public struct ClippingComponent: Component, Equatable {
    public var bounds: BoundingBox

    public struct FeatheredEdge: Equatable {
        public enum Falloff {
            case linear
            case cubic
        }
        public var falloff: ClippingComponent.FeatheredEdge.Falloff
        public var positiveEdgeInset: SIMD3<Float>
        public var negativeEdgeInset: SIMD3<Float>
        public init(symmetricEdgeInset: SIMD3<Float> = .zero, falloff: ClippingComponent.FeatheredEdge.Falloff = .linear) {
            self.falloff = falloff
            positiveEdgeInset = symmetricEdgeInset
            negativeEdgeInset = symmetricEdgeInset
        }
        public static var none: ClippingComponent.FeatheredEdge { FeatheredEdge() }
        public static func == (a: ClippingComponent.FeatheredEdge, b: ClippingComponent.FeatheredEdge) -> Bool {
            a.falloff == b.falloff && a.positiveEdgeInset == b.positiveEdgeInset && a.negativeEdgeInset == b.negativeEdgeInset
        }
    }

    public var featheredEdge: ClippingComponent.FeatheredEdge
    public var shouldClipChildren: Bool
    public var shouldClipSelf: Bool

    public init(bounds: BoundingBox) {
        self.bounds = bounds
        featheredEdge = .none
        shouldClipChildren = false
        shouldClipSelf = true
    }

    public static func == (a: ClippingComponent, b: ClippingComponent) -> Bool {
        a.bounds.min == b.bounds.min && a.bounds.max == b.bounds.max && a.featheredEdge == b.featheredEdge
            && a.shouldClipChildren == b.shouldClipChildren && a.shouldClipSelf == b.shouldClipSelf
    }
}

extension ClippingComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ClippingComponent { _rkLerComponente(coreComponent, ClippingComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ClippingComponent.self) }
}

// MARK: - TextComponent

public struct TextComponent: Component {
    internal var _rkTamanho: CGSize = .zero

    /// tamanho em pontos; valores negativos viram zero
    public var size: CGSize {
        get { _rkTamanho }
        set { _rkTamanho = CGSize(width: Swift.max(0, newValue.width), height: Swift.max(0, newValue.height)) }
    }
    public var text: AttributedString?
    public var backgroundColor: CGColor?
    public var cornerRadius: Float
    /// margens (topo, esquerda, base, direita) do TextComponent.edgeInsets do RealityKit (NSEdgeInsets)
    @_spi(RealityKit) public var __margens: SIMD4<Double> = .zero

    public init() {
        text = nil
        backgroundColor = nil
        cornerRadius = 0
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> TextComponent { _rkLerComponente(coreComponent, TextComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: TextComponent.self) }
}
