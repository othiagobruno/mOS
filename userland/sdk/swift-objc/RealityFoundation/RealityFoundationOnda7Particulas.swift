// mOS — RealityFoundation, onda 7: ParticleEmitterComponent.
// Assinaturas copiadas do .swiftinterface do SDK (macOS 27.2). O componente guarda a configuração do emissor; o mOS não
// tem motor de partículas, então a simulação não desenha nada. O estado (emitindo, pausado, rajadas pedidas,
// reinícios) fica gravado no componente, como o RealityKit o expõe. Cor e temporização são declaradas no módulo
// RealityKit (extensões com tipos NSColor). Aqui ficam só os campos de armazenamento delas, como SPI.
// Fica de fora a conformidade com _ImplicitlyAnimatableBuiltinComponent (depende de ComponentAnimatableData).
import Foundation
import simd

// MARK: - armazenamento usado pelo RealityKit

/// cor de partícula guardada sem NSColor: modo (0 constante, 1 evolução), aleatoriedade de cada ponta e quatro RGBA
public struct __RKCorParticula: Equatable, Hashable, Codable {
    @_spi(RealityKit) public var evolui: Bool
    @_spi(RealityKit) public var inicioAleatorio: Bool
    @_spi(RealityKit) public var fimAleatorio: Bool
    /// início a, início b, fim a, fim b
    @_spi(RealityKit) public var cores: [SIMD4<Float>]

    @_spi(RealityKit) public init(evolui: Bool, inicioAleatorio: Bool, fimAleatorio: Bool, cores: [SIMD4<Float>]) {
        self.evolui = evolui
        self.inicioAleatorio = inicioAleatorio
        self.fimAleatorio = fimAleatorio
        self.cores = cores
    }

    internal static let branca = __RKCorParticula(evolui: false, inicioAleatorio: false, fimAleatorio: false, cores: Array(repeating: SIMD4<Float>(1, 1, 1, 1), count: 4))
}

/// temporização guardada sem o enum do RealityKit
public struct __RKTemporizacao: Equatable, Hashable, Codable {
    @_spi(RealityKit) public var repete: Bool
    @_spi(RealityKit) public var aquecimento: Double?
    @_spi(RealityKit) public var emissao: Double
    @_spi(RealityKit) public var emissaoVariacao: Double?
    @_spi(RealityKit) public var ocioso: Double?
    @_spi(RealityKit) public var ociosoVariacao: Double?

    @_spi(RealityKit) public init(repete: Bool, aquecimento: Double?, emissao: Double, emissaoVariacao: Double?, ocioso: Double?, ociosoVariacao: Double?) {
        self.repete = repete
        self.aquecimento = aquecimento
        self.emissao = emissao
        self.emissaoVariacao = emissaoVariacao
        self.ocioso = ocioso
        self.ociosoVariacao = ociosoVariacao
    }

    /// o padrão do RealityKit: repete, emitindo por 1 s, sem ociosidade
    internal static let padrao = __RKTemporizacao(repete: true, aquecimento: nil, emissao: 1, emissaoVariacao: nil, ocioso: nil, ociosoVariacao: nil)
}

// MARK: - ParticleEmitterComponent

@available(macOS 12.0, *)
public struct ParticleEmitterComponent: Component, Codable {
    public enum EmitterShape: Codable, Equatable, Hashable {
        case point
        case plane
        case box
        case sphere
        case cone
        case cylinder
        case torus
    }

    public enum BirthLocation: Codable, Equatable, Hashable {
        case surface
        case volume
        case vertices(count: SIMD3<UInt>)
    }

    public enum BirthDirection: Codable, Equatable, Hashable {
        case world
        case local
        case normal
    }

    public enum SpawnOccasion: Codable, Equatable, Hashable {
        case onBirth
        case onUpdate
        case onDeath
    }

    public enum SimulationSpace: Codable {
        case local
        case global
    }

    public enum SimulationState: Codable {
        case play
        case pause
        case stop
    }

    public var emitterShape: ParticleEmitterComponent.EmitterShape = .plane
    public var birthLocation: ParticleEmitterComponent.BirthLocation = .surface
    public var birthDirection: ParticleEmitterComponent.BirthDirection = .normal
    public var emitterShapeSize: SIMD3<Float> = SIMD3<Float>(repeating: 0.1)
    public var speed: Float = 0.5
    public var speedVariation: Float = 0
    public var emissionDirection: SIMD3<Float> = SIMD3<Float>(0, 1, 0)
    public var radialAmount: Float = 2 * .pi
    public var torusInnerRadius: Float = 0.25
    public var spawnOccasion: ParticleEmitterComponent.SpawnOccasion = .onDeath
    public var spawnVelocityFactor: Float = 1
    public var spawnSpreadFactor: Float = 0
    public var spawnSpreadFactorVariation: Float = 0
    public var spawnInheritsParentColor: Bool = false
    public var simulationState: ParticleEmitterComponent.SimulationState = .play
    public var particlesInheritTransform: Bool = false
    public var fieldSimulationSpace: ParticleEmitterComponent.SimulationSpace = .global
    public var isEmitting: Bool = true
    public var burstCount: Int = 100
    public var burstCountVariation: Int = 0
    public var mainEmitter: ParticleEmitterComponent.ParticleEmitter = ParticleEmitter()
    public var spawnedEmitter: ParticleEmitterComponent.ParticleEmitter? = nil

    /// rajadas pedidas por burst() desde o último restart()
    internal var _rajadas: Int = 0
    internal var _reinicios: Int = 0

    @_spi(RealityKit) public var __temporizacao: __RKTemporizacao = .padrao

    public init() {}

    /// recomeça a simulação do zero: volta a tocar e a emitir, sem rajadas pendentes
    public mutating func restart() {
        simulationState = .play
        isEmitting = true
        _rajadas = 0
        _reinicios += 1
    }

    /// pede uma rajada de burstCount (± burstCountVariation) partículas
    public mutating func burst() {
        if simulationState == .stop { simulationState = .play }
        _rajadas += 1
    }

    public struct ParticleEmitter {
        public enum BillboardMode: Codable, Equatable, Hashable {
            case billboard
            case billboardYAligned
            case free(axis: SIMD3<Float>, variation: Float)
        }

        public enum OpacityCurve: Codable, Equatable, Hashable {
            case linearFadeOut
            case linearFadeIn
            case gradualFadeInOut
            case quickFadeInOut
            case easeFadeIn
            case easeFadeOut
            case constant
        }

        public enum SortOrder: Codable, Equatable, Hashable {
            case increasingDepth
            case decreasingDepth
            case increasingID
            case decreasingID
            case increasingAge
            case decreasingAge
            case unsorted
        }

        public enum BlendMode: Codable, Equatable, Hashable {
            case alpha
            case opaque
            case additive
        }

        public struct ImageSequence: Codable, Equatable, Hashable {
            public var rowCount: Int = 1
            public var columnCount: Int = 1
            public var initialFrame: Int = 0
            public var initialFrameVariation: Int = 0
            public var frameRate: Float = 0
            public var frameRateVariation: Float = 0
            public var animationMode: ParticleEmitterComponent.ParticleEmitter.ImageSequence.AnimationRepeatMode = .playOnce

            public enum AnimationRepeatMode: Codable, Equatable, Hashable {
                case playOnce
                case looping
                case autoReverse
            }

            public init() {}
        }

        public var birthRate: Float = 100
        public var birthRateVariation: Float = 0
        public var dampingFactor: Float = 0
        public var acceleration: SIMD3<Float> = .zero
        public var spreadingAngle: Float = 0
        public var size: Float = 0.02
        public var sizeVariation: Float = 0
        public var billboardMode: ParticleEmitterComponent.ParticleEmitter.BillboardMode = .billboard
        public var mass: Float = 1
        public var massVariation: Float = 0
        public var lifeSpan: Double = 1
        public var lifeSpanVariation: Double = 0
        public var angle: Float = 0
        public var angleVariation: Float = 0
        public var angularSpeed: Float = 0
        public var angularSpeedVariation: Float = 0
        public var opacityCurve: ParticleEmitterComponent.ParticleEmitter.OpacityCurve = .linearFadeOut
        public var sizeMultiplierAtEndOfLifespan: Float = 1
        public var sizeMultiplierAtEndOfLifespanPower: Float = 1
        public var colorEvolutionPower: Float = 1
        public var noiseStrength: Float = 0
        public var noiseScale: Float = 1
        public var noiseAnimationSpeed: Float = 0
        public var attractionStrength: Float = 0
        public var attractionCenter: SIMD3<Float> = .zero
        public var vortexStrength: Float = 0
        public var vortexDirection: SIMD3<Float> = SIMD3<Float>(0, 1, 0)
        public var isLightingEnabled: Bool = false
        public var stretchFactor: Float = 0
        public var sortOrder: ParticleEmitterComponent.ParticleEmitter.SortOrder = .unsorted
        public var blendMode: ParticleEmitterComponent.ParticleEmitter.BlendMode = .alpha
        public var image: TextureResource? = nil
        public var imageSequence: ParticleEmitterComponent.ParticleEmitter.ImageSequence? = nil

        @_spi(RealityKit) public var __cor: __RKCorParticula = .branca

        public init() {}
    }

    private enum _Chave: String, CodingKey {
        case emitterShape, birthLocation, birthDirection, emitterShapeSize, speed, speedVariation, emissionDirection
        case radialAmount, torusInnerRadius, spawnOccasion, spawnVelocityFactor, spawnSpreadFactor
        case spawnSpreadFactorVariation, spawnInheritsParentColor, simulationState, particlesInheritTransform
        case fieldSimulationSpace, isEmitting, burstCount, burstCountVariation, mainEmitter, spawnedEmitter, timing
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chave.self)
        try c.encode(emitterShape, forKey: .emitterShape)
        try c.encode(birthLocation, forKey: .birthLocation)
        try c.encode(birthDirection, forKey: .birthDirection)
        try c.encode(emitterShapeSize, forKey: .emitterShapeSize)
        try c.encode(speed, forKey: .speed)
        try c.encode(speedVariation, forKey: .speedVariation)
        try c.encode(emissionDirection, forKey: .emissionDirection)
        try c.encode(radialAmount, forKey: .radialAmount)
        try c.encode(torusInnerRadius, forKey: .torusInnerRadius)
        try c.encode(spawnOccasion, forKey: .spawnOccasion)
        try c.encode(spawnVelocityFactor, forKey: .spawnVelocityFactor)
        try c.encode(spawnSpreadFactor, forKey: .spawnSpreadFactor)
        try c.encode(spawnSpreadFactorVariation, forKey: .spawnSpreadFactorVariation)
        try c.encode(spawnInheritsParentColor, forKey: .spawnInheritsParentColor)
        try c.encode(simulationState, forKey: .simulationState)
        try c.encode(particlesInheritTransform, forKey: .particlesInheritTransform)
        try c.encode(fieldSimulationSpace, forKey: .fieldSimulationSpace)
        try c.encode(isEmitting, forKey: .isEmitting)
        try c.encode(burstCount, forKey: .burstCount)
        try c.encode(burstCountVariation, forKey: .burstCountVariation)
        try c.encode(mainEmitter, forKey: .mainEmitter)
        try c.encodeIfPresent(spawnedEmitter, forKey: .spawnedEmitter)
        try c.encode(__temporizacao, forKey: .timing)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chave.self)
        self.init()
        emitterShape = try c.decodeIfPresent(EmitterShape.self, forKey: .emitterShape) ?? emitterShape
        birthLocation = try c.decodeIfPresent(BirthLocation.self, forKey: .birthLocation) ?? birthLocation
        birthDirection = try c.decodeIfPresent(BirthDirection.self, forKey: .birthDirection) ?? birthDirection
        emitterShapeSize = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .emitterShapeSize) ?? emitterShapeSize
        speed = try c.decodeIfPresent(Float.self, forKey: .speed) ?? speed
        speedVariation = try c.decodeIfPresent(Float.self, forKey: .speedVariation) ?? speedVariation
        emissionDirection = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .emissionDirection) ?? emissionDirection
        radialAmount = try c.decodeIfPresent(Float.self, forKey: .radialAmount) ?? radialAmount
        torusInnerRadius = try c.decodeIfPresent(Float.self, forKey: .torusInnerRadius) ?? torusInnerRadius
        spawnOccasion = try c.decodeIfPresent(SpawnOccasion.self, forKey: .spawnOccasion) ?? spawnOccasion
        spawnVelocityFactor = try c.decodeIfPresent(Float.self, forKey: .spawnVelocityFactor) ?? spawnVelocityFactor
        spawnSpreadFactor = try c.decodeIfPresent(Float.self, forKey: .spawnSpreadFactor) ?? spawnSpreadFactor
        spawnSpreadFactorVariation = try c.decodeIfPresent(Float.self, forKey: .spawnSpreadFactorVariation) ?? spawnSpreadFactorVariation
        spawnInheritsParentColor = try c.decodeIfPresent(Bool.self, forKey: .spawnInheritsParentColor) ?? spawnInheritsParentColor
        simulationState = try c.decodeIfPresent(SimulationState.self, forKey: .simulationState) ?? simulationState
        particlesInheritTransform = try c.decodeIfPresent(Bool.self, forKey: .particlesInheritTransform) ?? particlesInheritTransform
        fieldSimulationSpace = try c.decodeIfPresent(SimulationSpace.self, forKey: .fieldSimulationSpace) ?? fieldSimulationSpace
        isEmitting = try c.decodeIfPresent(Bool.self, forKey: .isEmitting) ?? isEmitting
        burstCount = try c.decodeIfPresent(Int.self, forKey: .burstCount) ?? burstCount
        burstCountVariation = try c.decodeIfPresent(Int.self, forKey: .burstCountVariation) ?? burstCountVariation
        mainEmitter = try c.decodeIfPresent(ParticleEmitter.self, forKey: .mainEmitter) ?? mainEmitter
        spawnedEmitter = try c.decodeIfPresent(ParticleEmitter.self, forKey: .spawnedEmitter)
        __temporizacao = try c.decodeIfPresent(__RKTemporizacao.self, forKey: .timing) ?? __temporizacao
    }
}

extension ParticleEmitterComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ParticleEmitterComponent { _rkLerComponente(coreComponent, ParticleEmitterComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ParticleEmitterComponent.self) }
}

/// a imagem (TextureResource) não é codificável: vai e volta sem ela, como um componente lido de um arquivo sem a textura
extension ParticleEmitterComponent.ParticleEmitter: Codable {
    private enum _Chave: String, CodingKey {
        case birthRate, birthRateVariation, dampingFactor, acceleration, spreadingAngle, size, sizeVariation
        case billboardMode, mass, massVariation, lifeSpan, lifeSpanVariation, angle, angleVariation, angularSpeed
        case angularSpeedVariation, opacityCurve, sizeMultiplierAtEndOfLifespan, sizeMultiplierAtEndOfLifespanPower
        case colorEvolutionPower, noiseStrength, noiseScale, noiseAnimationSpeed, attractionStrength, attractionCenter
        case vortexStrength, vortexDirection, isLightingEnabled, stretchFactor, sortOrder, blendMode, imageSequence, color
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chave.self)
        try c.encode(birthRate, forKey: .birthRate)
        try c.encode(birthRateVariation, forKey: .birthRateVariation)
        try c.encode(dampingFactor, forKey: .dampingFactor)
        try c.encode(acceleration, forKey: .acceleration)
        try c.encode(spreadingAngle, forKey: .spreadingAngle)
        try c.encode(size, forKey: .size)
        try c.encode(sizeVariation, forKey: .sizeVariation)
        try c.encode(billboardMode, forKey: .billboardMode)
        try c.encode(mass, forKey: .mass)
        try c.encode(massVariation, forKey: .massVariation)
        try c.encode(lifeSpan, forKey: .lifeSpan)
        try c.encode(lifeSpanVariation, forKey: .lifeSpanVariation)
        try c.encode(angle, forKey: .angle)
        try c.encode(angleVariation, forKey: .angleVariation)
        try c.encode(angularSpeed, forKey: .angularSpeed)
        try c.encode(angularSpeedVariation, forKey: .angularSpeedVariation)
        try c.encode(opacityCurve, forKey: .opacityCurve)
        try c.encode(sizeMultiplierAtEndOfLifespan, forKey: .sizeMultiplierAtEndOfLifespan)
        try c.encode(sizeMultiplierAtEndOfLifespanPower, forKey: .sizeMultiplierAtEndOfLifespanPower)
        try c.encode(colorEvolutionPower, forKey: .colorEvolutionPower)
        try c.encode(noiseStrength, forKey: .noiseStrength)
        try c.encode(noiseScale, forKey: .noiseScale)
        try c.encode(noiseAnimationSpeed, forKey: .noiseAnimationSpeed)
        try c.encode(attractionStrength, forKey: .attractionStrength)
        try c.encode(attractionCenter, forKey: .attractionCenter)
        try c.encode(vortexStrength, forKey: .vortexStrength)
        try c.encode(vortexDirection, forKey: .vortexDirection)
        try c.encode(isLightingEnabled, forKey: .isLightingEnabled)
        try c.encode(stretchFactor, forKey: .stretchFactor)
        try c.encode(sortOrder, forKey: .sortOrder)
        try c.encode(blendMode, forKey: .blendMode)
        try c.encodeIfPresent(imageSequence, forKey: .imageSequence)
        try c.encode(__cor, forKey: .color)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chave.self)
        self.init()
        birthRate = try c.decodeIfPresent(Float.self, forKey: .birthRate) ?? birthRate
        birthRateVariation = try c.decodeIfPresent(Float.self, forKey: .birthRateVariation) ?? birthRateVariation
        dampingFactor = try c.decodeIfPresent(Float.self, forKey: .dampingFactor) ?? dampingFactor
        acceleration = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .acceleration) ?? acceleration
        spreadingAngle = try c.decodeIfPresent(Float.self, forKey: .spreadingAngle) ?? spreadingAngle
        size = try c.decodeIfPresent(Float.self, forKey: .size) ?? size
        sizeVariation = try c.decodeIfPresent(Float.self, forKey: .sizeVariation) ?? sizeVariation
        billboardMode = try c.decodeIfPresent(BillboardMode.self, forKey: .billboardMode) ?? billboardMode
        mass = try c.decodeIfPresent(Float.self, forKey: .mass) ?? mass
        massVariation = try c.decodeIfPresent(Float.self, forKey: .massVariation) ?? massVariation
        lifeSpan = try c.decodeIfPresent(Double.self, forKey: .lifeSpan) ?? lifeSpan
        lifeSpanVariation = try c.decodeIfPresent(Double.self, forKey: .lifeSpanVariation) ?? lifeSpanVariation
        angle = try c.decodeIfPresent(Float.self, forKey: .angle) ?? angle
        angleVariation = try c.decodeIfPresent(Float.self, forKey: .angleVariation) ?? angleVariation
        angularSpeed = try c.decodeIfPresent(Float.self, forKey: .angularSpeed) ?? angularSpeed
        angularSpeedVariation = try c.decodeIfPresent(Float.self, forKey: .angularSpeedVariation) ?? angularSpeedVariation
        opacityCurve = try c.decodeIfPresent(OpacityCurve.self, forKey: .opacityCurve) ?? opacityCurve
        sizeMultiplierAtEndOfLifespan = try c.decodeIfPresent(Float.self, forKey: .sizeMultiplierAtEndOfLifespan) ?? sizeMultiplierAtEndOfLifespan
        sizeMultiplierAtEndOfLifespanPower = try c.decodeIfPresent(Float.self, forKey: .sizeMultiplierAtEndOfLifespanPower) ?? sizeMultiplierAtEndOfLifespanPower
        colorEvolutionPower = try c.decodeIfPresent(Float.self, forKey: .colorEvolutionPower) ?? colorEvolutionPower
        noiseStrength = try c.decodeIfPresent(Float.self, forKey: .noiseStrength) ?? noiseStrength
        noiseScale = try c.decodeIfPresent(Float.self, forKey: .noiseScale) ?? noiseScale
        noiseAnimationSpeed = try c.decodeIfPresent(Float.self, forKey: .noiseAnimationSpeed) ?? noiseAnimationSpeed
        attractionStrength = try c.decodeIfPresent(Float.self, forKey: .attractionStrength) ?? attractionStrength
        attractionCenter = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .attractionCenter) ?? attractionCenter
        vortexStrength = try c.decodeIfPresent(Float.self, forKey: .vortexStrength) ?? vortexStrength
        vortexDirection = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .vortexDirection) ?? vortexDirection
        isLightingEnabled = try c.decodeIfPresent(Bool.self, forKey: .isLightingEnabled) ?? isLightingEnabled
        stretchFactor = try c.decodeIfPresent(Float.self, forKey: .stretchFactor) ?? stretchFactor
        sortOrder = try c.decodeIfPresent(SortOrder.self, forKey: .sortOrder) ?? sortOrder
        blendMode = try c.decodeIfPresent(BlendMode.self, forKey: .blendMode) ?? blendMode
        imageSequence = try c.decodeIfPresent(ImageSequence.self, forKey: .imageSequence)
        __cor = try c.decodeIfPresent(__RKCorParticula.self, forKey: .color) ?? __cor
    }
}

extension ParticleEmitterComponent.SimulationSpace: Equatable {}
extension ParticleEmitterComponent.SimulationSpace: Hashable {}
extension ParticleEmitterComponent.SimulationState: Equatable {}
extension ParticleEmitterComponent.SimulationState: Hashable {}
