// mOS — RealityFoundation, onda 7: animação.
// Assinaturas copiadas do .swiftinterface do SDK (macOS 27.2): AnimatableData e os valores animáveis, BindTarget/BindPath,
// as definições (FromToByAnimation, SampledAnimation, OrbitAnimation, AnimationGroup, AnimationView), AnimationResource,
// AnimationPlaybackController, AnimationLibraryComponent e as chamadas de Entity/HasTransform que tocam animações.
// Compilar com -module-name RealityFoundation junto com os arquivos da onda 6 e o RealityFoundationOnda7Eventos.swift.
// Sem motor de renderização, quem avança as animações é o _RKMotor (60 Hz na fila principal, pelo relógio de parede):
// a cada quadro o controlador calcula o tempo local (atraso, velocidade, trims, repetição e preenchimento, como na
// documentação do RealityKit), amostra a curva e grava o valor no alvo (a transformação da entidade, as juntas do modelo
// ou os valores vinculáveis guardados na entidade). O relógio passado em clock: é guardado e devolvido, mas o tempo sempre
// vem do relógio do host, que é o relógio padrão do RealityKit.
// Ficam de fora os tipos que dependem de famílias que o mOS ainda não tem: IKComponent, SkeletalPose, BlendShapeWeightsData,
// EntityAction (makeActionAnimation), SkeletonResource e RetargetingConfiguration (processAndCreateAnimation), e os casos
// de BindTarget/BindPath que carregam esses tipos.
import Foundation
import Darwin
import simd
import Observation

// MARK: - Token do controlador

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct __AnimationPlaybackTokenRef {
    public var core: UInt64

    public func __as<T>(_ type: T.Type) -> T { _rkConverterNucleo(core, type) }
}

// MARK: - AnimatableData

@available(macOS 12.0, *)
public protocol AnimatableData {
    var __rk_animationInverse: Self { get }
    var __rk_animationIdentity: Self { get }
    func __rk_combineForAnimation(with other: Self) -> Self
    func __rk_animationInterpolation(towards other: Self, t: Double) -> Self
    func __rk_invertAndCombineForAnimation(with other: Self) -> Self
}

/// o comportamento de um valor que não se interpola: salta para o destino no fim e não se acumula
@available(macOS 12.0, *)
extension AnimatableData {
    public var __rk_animationInverse: Self { self }
    public var __rk_animationIdentity: Self { self }
    public func __rk_combineForAnimation(with other: Self) -> Self { other }
    public func __rk_animationInterpolation(towards other: Self, t: Double) -> Self { t < 1 ? self : other }
    public func __rk_invertAndCombineForAnimation(with other: Self) -> Self { other }
}

@available(macOS 12.0, *)
extension Float: AnimatableData {
    public var __rk_animationInverse: Float { -self }
    public var __rk_animationIdentity: Float { 0 }
    public func __rk_combineForAnimation(with other: Float) -> Float { self + other }
    public func __rk_animationInterpolation(towards other: Float, t: Double) -> Float { self + (other - self) * Float(t) }
    public func __rk_invertAndCombineForAnimation(with other: Float) -> Float { other - self }
}

@available(macOS 12.0, *)
extension Double: AnimatableData {
    public var __rk_animationInverse: Double { -self }
    public var __rk_animationIdentity: Double { 0 }
    public func __rk_combineForAnimation(with other: Double) -> Double { self + other }
    public func __rk_animationInterpolation(towards other: Double, t: Double) -> Double { self + (other - self) * t }
    public func __rk_invertAndCombineForAnimation(with other: Double) -> Double { other - self }
}

@available(macOS 12.0, *)
extension SIMD2: AnimatableData where Scalar == Float {
    public var __rk_animationInverse: SIMD2<Float> { -self }
    public var __rk_animationIdentity: SIMD2<Float> { .zero }
    public func __rk_combineForAnimation(with other: SIMD2<Float>) -> SIMD2<Float> { self + other }
    public func __rk_animationInterpolation(towards other: SIMD2<Float>, t: Double) -> SIMD2<Float> { simd_mix(self, other, SIMD2<Float>(repeating: Float(t))) }
    public func __rk_invertAndCombineForAnimation(with other: SIMD2<Float>) -> SIMD2<Float> { other - self }
}

@available(macOS 12.0, *)
extension SIMD3: AnimatableData where Scalar == Float {
    public var __rk_animationInverse: SIMD3<Float> { -self }
    public var __rk_animationIdentity: SIMD3<Float> { .zero }
    public func __rk_combineForAnimation(with other: SIMD3<Float>) -> SIMD3<Float> { self + other }
    public func __rk_animationInterpolation(towards other: SIMD3<Float>, t: Double) -> SIMD3<Float> { simd_mix(self, other, SIMD3<Float>(repeating: Float(t))) }
    public func __rk_invertAndCombineForAnimation(with other: SIMD3<Float>) -> SIMD3<Float> { other - self }
}

@available(macOS 12.0, *)
extension SIMD4: AnimatableData where Scalar == Float {
    public var __rk_animationInverse: SIMD4<Float> { -self }
    public var __rk_animationIdentity: SIMD4<Float> { .zero }
    public func __rk_combineForAnimation(with other: SIMD4<Float>) -> SIMD4<Float> { self + other }
    public func __rk_animationInterpolation(towards other: SIMD4<Float>, t: Double) -> SIMD4<Float> { simd_mix(self, other, SIMD4<Float>(repeating: Float(t))) }
    public func __rk_invertAndCombineForAnimation(with other: SIMD4<Float>) -> SIMD4<Float> { other - self }
}

/// rotações se compõem por produto: aplicar a diferença d sobre q é d * q
@available(macOS 12.0, *)
extension simd_quatf: AnimatableData {
    public var __rk_animationInverse: simd_quatf { self.inverse }
    public var __rk_animationIdentity: simd_quatf { simd_quatf(ix: 0, iy: 0, iz: 0, r: 1) }
    public func __rk_combineForAnimation(with other: simd_quatf) -> simd_quatf { (other * self).normalized }
    public func __rk_animationInterpolation(towards other: simd_quatf, t: Double) -> simd_quatf { simd_slerp(self, other, Float(t)) }
    public func __rk_invertAndCombineForAnimation(with other: simd_quatf) -> simd_quatf { (other * self.inverse).normalized }
}

@available(macOS 12.0, *)
extension Transform: AnimatableData {
    public var __rk_animationInverse: Transform {
        Transform(scale: SIMD3<Float>(repeating: 1) / _rkSemZero(scale), rotation: rotation.inverse, translation: -translation)
    }

    public var __rk_animationIdentity: Transform { .identity }

    public func __rk_combineForAnimation(with other: Transform) -> Transform {
        Transform(scale: scale * other.scale, rotation: rotation.__rk_combineForAnimation(with: other.rotation),
                  translation: translation + other.translation)
    }

    public func __rk_animationInterpolation(towards other: Transform, t: Double) -> Transform {
        let f = SIMD3<Float>(repeating: Float(t))
        return Transform(scale: simd_mix(scale, other.scale, f), rotation: simd_slerp(rotation, other.rotation, Float(t)),
                         translation: simd_mix(translation, other.translation, f))
    }

    public func __rk_invertAndCombineForAnimation(with other: Transform) -> Transform {
        Transform(scale: other.scale / _rkSemZero(scale), rotation: rotation.__rk_invertAndCombineForAnimation(with: other.rotation),
                  translation: other.translation - translation)
    }
}

internal func _rkSemZero(_ v: SIMD3<Float>) -> SIMD3<Float> {
    SIMD3<Float>(v.x == 0 ? 1 : v.x, v.y == 0 ? 1 : v.y, v.z == 0 ? 1 : v.z)
}

// MARK: - JointTransforms

@available(macOS 12.0, *)
public struct JointTransforms: BidirectionalCollection, MutableCollection, ExpressibleByArrayLiteral, Equatable, AnimatableData {
    public typealias Index = Int
    public typealias Element = Transform
    public typealias ArrayLiteralElement = Transform
    public typealias Indices = DefaultIndices<JointTransforms>
    public typealias Iterator = IndexingIterator<JointTransforms>
    public typealias SubSequence = Slice<JointTransforms>

    internal var _itens: [Transform]

    public init() { _itens = [] }

    public init(arrayLiteral elements: Transform...) { _itens = elements }

    public init<S>(_ transforms: S) where S: Sequence, S.Element == Transform { _itens = Array(transforms) }

    public subscript(index: JointTransforms.Index) -> Transform {
        get { _itens[index] }
        set(newValue) { _itens[index] = newValue }
    }

    public var startIndex: JointTransforms.Index { 0 }
    public var endIndex: JointTransforms.Index { _itens.count }
    public func index(after i: JointTransforms.Index) -> JointTransforms.Index { i + 1 }
    public func index(before i: JointTransforms.Index) -> JointTransforms.Index { i - 1 }

    public static func == (lhs: JointTransforms, rhs: JointTransforms) -> Bool { lhs._itens == rhs._itens }

    public var __rk_animationInverse: JointTransforms { JointTransforms(_itens.map { $0.__rk_animationInverse }) }
    public var __rk_animationIdentity: JointTransforms { JointTransforms(_itens.map { _ in Transform.identity }) }

    public func __rk_combineForAnimation(with other: JointTransforms) -> JointTransforms {
        JointTransforms(_rkPorJunta(other) { $0.__rk_combineForAnimation(with: $1) })
    }

    public func __rk_animationInterpolation(towards other: JointTransforms, t: Double) -> JointTransforms {
        JointTransforms(_rkPorJunta(other) { $0.__rk_animationInterpolation(towards: $1, t: t) })
    }

    public func __rk_invertAndCombineForAnimation(with other: JointTransforms) -> JointTransforms {
        JointTransforms(_rkPorJunta(other) { $0.__rk_invertAndCombineForAnimation(with: $1) })
    }

    /// junta a junta; se as listas têm tamanhos diferentes, as juntas que sobram vêm do outro valor
    internal func _rkPorJunta(_ outro: JointTransforms, _ f: (Transform, Transform) -> Transform) -> [Transform] {
        let n = Swift.max(_itens.count, outro._itens.count)
        var r: [Transform] = []
        r.reserveCapacity(n)
        for i in 0..<n {
            if i < _itens.count, i < outro._itens.count { r.append(f(_itens[i], outro._itens[i])) }
            else if i < outro._itens.count { r.append(outro._itens[i]) }
            else { r.append(_itens[i]) }
        }
        return r
    }
}

// MARK: - BlendShapeWeights

@available(macOS 15.0, *)
public struct BlendShapeWeights: BidirectionalCollection, MutableCollection, ExpressibleByArrayLiteral, Equatable, AnimatableData {
    public typealias Index = Int
    public typealias Element = Float
    public typealias ArrayLiteralElement = Float
    public typealias Indices = DefaultIndices<BlendShapeWeights>
    public typealias Iterator = IndexingIterator<BlendShapeWeights>
    public typealias SubSequence = Slice<BlendShapeWeights>

    internal var _pesos: [Float]

    public init() { _pesos = [] }

    public init(arrayLiteral elements: Float...) { _pesos = elements }

    public init<S>(_ weights: S) where S: Sequence, S.Element == Float { _pesos = Array(weights) }

    public subscript(index: BlendShapeWeights.Index) -> Float {
        get { _pesos[index] }
        set(newValue) { _pesos[index] = newValue }
    }

    public var startIndex: BlendShapeWeights.Index { 0 }
    public var endIndex: BlendShapeWeights.Index { _pesos.count }
    public func index(after i: BlendShapeWeights.Index) -> BlendShapeWeights.Index { i + 1 }
    public func index(before i: BlendShapeWeights.Index) -> BlendShapeWeights.Index { i - 1 }

    public static func == (lhs: BlendShapeWeights, rhs: BlendShapeWeights) -> Bool { lhs._pesos == rhs._pesos }

    public var __rk_animationInverse: BlendShapeWeights { BlendShapeWeights(_pesos.map { -$0 }) }
    public var __rk_animationIdentity: BlendShapeWeights { BlendShapeWeights(_pesos.map { _ in 0 }) }

    public func __rk_combineForAnimation(with other: BlendShapeWeights) -> BlendShapeWeights {
        BlendShapeWeights(_rkPorPeso(other) { $0 + $1 })
    }

    public func __rk_animationInterpolation(towards other: BlendShapeWeights, t: Double) -> BlendShapeWeights {
        BlendShapeWeights(_rkPorPeso(other) { $0 + ($1 - $0) * Float(t) })
    }

    public func __rk_invertAndCombineForAnimation(with other: BlendShapeWeights) -> BlendShapeWeights {
        BlendShapeWeights(_rkPorPeso(other) { $1 - $0 })
    }

    internal func _rkPorPeso(_ outro: BlendShapeWeights, _ f: (Float, Float) -> Float) -> [Float] {
        let n = Swift.max(_pesos.count, outro._pesos.count)
        var r: [Float] = []
        r.reserveCapacity(n)
        for i in 0..<n {
            let a: Float = i < _pesos.count ? _pesos[i] : 0
            let b: Float = i < outro._pesos.count ? outro._pesos[i] : 0
            r.append(f(a, b))
        }
        return r
    }
}

// MARK: - BindableData / BindableValue

@available(macOS 12.0, *)
public protocol BindableData {}

@available(macOS 12.0, *)
extension Float: BindableData {}
@available(macOS 12.0, *)
extension Double: BindableData {}
@available(macOS 12.0, *)
extension SIMD2: BindableData where Scalar == Float {}
@available(macOS 12.0, *)
extension SIMD3: BindableData where Scalar == Float {}
@available(macOS 12.0, *)
extension SIMD4: BindableData where Scalar == Float {}
@available(macOS 12.0, *)
extension simd_quatf: BindableData {}
@available(macOS 12.0, *)
extension Transform: BindableData {}
@available(macOS 12.0, *)
extension Bool: BindableData {}
@available(macOS 12.0, *)
extension Int: BindableData {}
@available(macOS 12.0, *)
extension String: BindableData {}

@available(macOS 12.0, *)
public struct BindableValue<T> where T: BindableData {
    public init(_ value: T, animatedValue: T? = nil) {
        baseValue = value
        self.animatedValue = animatedValue
    }

    /// o valor efetivo: o animado quando há animação, senão o base
    public var value: T {
        get { animatedValue ?? baseValue }
        set {
            baseValue = newValue
            animatedValue = nil
        }
    }

    public var baseValue: T
    public var animatedValue: T?
}

/// os valores vinculáveis guardados por entidade (parâmetros, opacidade e alvos que não têm propriedade própria)
@MainActor internal var _rkVinculados: [UInt64: [String: (base: Any, animado: Any?)]] = [:]

@available(macOS 12.0, *)
public struct BindableValuesReference {
    internal weak var _entidade: Entity?

    @preconcurrency @MainActor public subscript<T>(bindTarget: BindTarget, type: T.Type = T.self) -> BindableValue<T>? where T: BindableData {
        get {
            guard let e = _entidade, let resolvido = _rkResolver(bindTarget, em: e) else { return nil }
            let (alvoEnt, alvo) = resolvido
            switch alvo {
            case .transform:
                guard let t = alvoEnt.transform as? T else { return nil }
                return BindableValue(t)
            default:
                guard let par = _rkVinculados[alvoEnt._rkID]?[alvo.chave], let base = par.base as? T else { return nil }
                return BindableValue(base, animatedValue: par.animado as? T)
            }
        }
        set {
            guard let e = _entidade, let resolvido = _rkResolver(bindTarget, em: e) else { return }
            let (alvoEnt, alvo) = resolvido
            guard let novo = newValue else {
                _rkVinculados[alvoEnt._rkID]?[alvo.chave] = nil
                return
            }
            switch alvo {
            case .transform:
                if let t = (novo.animatedValue ?? novo.baseValue) as? Transform { alvoEnt.transform = t }
            default:
                _rkVinculados[alvoEnt._rkID, default: [:]][alvo.chave] = (novo.baseValue, novo.animatedValue)
            }
        }
    }
}

@available(macOS 12.0, *)
extension Entity {
    public var bindableValues: BindableValuesReference {
        get { BindableValuesReference(_entidade: self) }
        set {
            // a referência aponta para a própria entidade: atribuir outra copia os valores vinculados dela
            if let outra = newValue._entidade, outra !== self { _rkVinculados[_rkID] = _rkVinculados[outra._rkID] }
        }
    }
}

@available(macOS 12.0, *)
extension Entity {
    public struct ParameterSet {
        internal weak var _entidade: Entity?

        @preconcurrency @MainActor public subscript<T>(name: String, type: T.Type = T.self) -> BindableValue<T>? where T: BindableData {
            get { BindableValuesReference(_entidade: _entidade)[.parameter(name), T.self] }
            set {
                var r = BindableValuesReference(_entidade: _entidade)
                r[.parameter(name), T.self] = newValue
            }
        }
    }

    public var parameters: Entity.ParameterSet {
        get { ParameterSet(_entidade: self) }
        set {
            if let outra = newValue._entidade, outra !== self { _rkVinculados[_rkID] = _rkVinculados[outra._rkID] }
        }
    }
}

@available(macOS 15.0, *)
extension Entity {
    public subscript(entityPath: BindTarget.EntityPath) -> Entity? {
        _rkResolverEntidade(entityPath._partes, em: self)
    }
}

// MARK: - BindPath / BindTarget

@available(macOS 12.0, *)
public struct InternalBindPath {
    internal let _chave: String
}

@available(macOS 12.0, *)
public struct BindPath {
    public enum Part: Equatable {
        case scene(_: String)
        case anchorEntity(_: String)
        case entity(_: String)
        case parameter(_: String)
        case transform
        case jointTransforms
        case rootMotion
        case opacity
        @available(macOS 15.0, *)
        case blendShapeWeights
        @available(macOS 15.0, *)
        case blendShapeWeightsAtIndex(_: Int = 0)
        @available(macOS 15.0, *)
        case billboardBlendFactor
        case material(_: Int)
        case materialParameter(_: String)

        public static func == (lhs: BindPath.Part, rhs: BindPath.Part) -> Bool { lhs._rkChave == rhs._rkChave }

        internal var _rkChave: String {
            switch self {
            case .scene(let n): return "scene(\(n))"
            case .anchorEntity(let n): return "anchorEntity(\(n))"
            case .entity(let n): return "entity(\(n))"
            case .parameter(let n): return "parameter(\(n))"
            case .transform: return "transform"
            case .jointTransforms: return "jointTransforms"
            case .rootMotion: return "rootMotion"
            case .opacity: return "opacity"
            case .blendShapeWeights: return "blendShapeWeights"
            case .blendShapeWeightsAtIndex(let i): return "blendShapeWeightsAtIndex(\(i))"
            case .billboardBlendFactor: return "billboardBlendFactor"
            case .material(let i): return "material(\(i))"
            case .materialParameter(let n): return "materialParameter(\(n))"
            }
        }
    }

    internal let _partes: [BindPath.Part]

    public var parts: [BindPath.Part] { _partes }
}

@available(macOS 12.0, *)
public enum BindTarget: Equatable {
    case `internal`(_: InternalBindPath)
    case transform
    case jointTransforms
    case parameter(_: String)
    case path(_: BindPath)
    case opacity
    @available(macOS 15.0, *)
    case blendShapeWeights
    @available(macOS 15.0, *)
    case blendShapeWeightsAtIndex(_: Int = 0)
    @available(macOS 15.0, *)
    case billboardBlendFactor
    @available(macOS 15.0, *)
    case skeletalPose(_: String)
    case rootMotion

    public struct ScenePath {
        internal let _partes: [BindPath.Part]

        public func anchorEntity(_ name: String) -> BindTarget.EntityPath { EntityPath(_partes: _partes + [.anchorEntity(name)]) }

        public var `self`: BindTarget { .path(BindPath(_partes: _partes)) }
    }

    public struct TextureCoordinateTransformPath {
        internal let _partes: [BindPath.Part]

        public var offset: BindTarget { .path(BindPath(_partes: _partes + [.materialParameter("offset")])) }
    }

    public struct MaterialPath {
        internal let _partes: [BindPath.Part]

        internal func _p(_ nome: String) -> BindTarget { .path(BindPath(_partes: _partes + [.materialParameter(nome)])) }

        public var baseColorTint: BindTarget { _p("baseColorTint") }
        public var roughnessScale: BindTarget { _p("roughnessScale") }
        public var metallicScale: BindTarget { _p("metallicScale") }
        public var specularScale: BindTarget { _p("specularScale") }
        public var sheenTint: BindTarget { _p("sheenTint") }
        public var clearcoatScale: BindTarget { _p("clearcoatScale") }
        public var clearcoatRoughnessScale: BindTarget { _p("clearcoatRoughnessScale") }
        public var anisotropyLevelScale: BindTarget { _p("anisotropyLevelScale") }
        public var anisotropyAngleScale: BindTarget { _p("anisotropyAngleScale") }
        public var emissiveColor: BindTarget { _p("emissiveColor") }
        public var emissiveIntensity: BindTarget { _p("emissiveIntensity") }
        public var opacityThreshold: BindTarget { _p("opacityThreshold") }
        public var textureCoordinate: BindTarget.TextureCoordinateTransformPath {
            TextureCoordinateTransformPath(_partes: _partes + [.materialParameter("textureCoordinate")])
        }
        public var secondaryTextureCoordinate: BindTarget.TextureCoordinateTransformPath {
            TextureCoordinateTransformPath(_partes: _partes + [.materialParameter("secondaryTextureCoordinate")])
        }
        public var customValue: BindTarget { _p("customValue") }
    }

    public struct EntityPath {
        internal let _partes: [BindPath.Part]

        internal func _alvo(_ p: BindPath.Part) -> BindTarget { .path(BindPath(_partes: _partes + [p])) }

        public func entity(_ name: String) -> BindTarget.EntityPath { EntityPath(_partes: _partes + [.entity(name)]) }
        public var transform: BindTarget { _alvo(.transform) }
        public var jointTransforms: BindTarget { _alvo(.jointTransforms) }
        public var rootMotion: BindTarget { _alvo(.rootMotion) }
        @available(macOS 15.0, *)
        public func blendShapeWeights() -> BindTarget { _alvo(.blendShapeWeights) }
        @available(macOS 15.0, *)
        public func blendShapeWeightsAtIndex(_ index: Int = 0) -> BindTarget { _alvo(.blendShapeWeightsAtIndex(index)) }
        @available(macOS 15.0, *)
        public var billboardBlendFactor: BindTarget { _alvo(.billboardBlendFactor) }
        public var opacity: BindTarget { _alvo(.opacity) }
        public func parameter(_ name: String) -> BindTarget { _alvo(.parameter(name)) }
        public func material(_ index: Int) -> BindTarget.MaterialPath { MaterialPath(_partes: _partes + [.material(index)]) }
        public var `self`: BindTarget { .path(BindPath(_partes: _partes)) }
    }

    public static func scene(_ name: String) -> BindTarget.ScenePath { ScenePath(_partes: [.scene(name)]) }
    public static func anchorEntity(_ name: String) -> BindTarget.EntityPath { EntityPath(_partes: [.anchorEntity(name)]) }
    public static func entity(_ name: String) -> BindTarget.EntityPath { EntityPath(_partes: [.entity(name)]) }
    public static func material(_ index: Int) -> BindTarget.MaterialPath { MaterialPath(_partes: [.material(index)]) }

    public static func == (lhs: BindTarget, rhs: BindTarget) -> Bool { lhs._rkChave == rhs._rkChave }

    internal var _rkChave: String {
        switch self {
        case .internal(let p): return "internal(\(p._chave))"
        case .transform: return "transform"
        case .jointTransforms: return "jointTransforms"
        case .parameter(let n): return "parameter(\(n))"
        case .path(let p): return "path(" + p._partes.map { $0._rkChave }.joined(separator: "/") + ")"
        case .opacity: return "opacity"
        case .blendShapeWeights: return "blendShapeWeights"
        case .blendShapeWeightsAtIndex(let i): return "blendShapeWeightsAtIndex(\(i))"
        case .billboardBlendFactor: return "billboardBlendFactor"
        case .skeletalPose(let n): return "skeletalPose(\(n))"
        case .rootMotion: return "rootMotion"
        }
    }
}

/// o alvo final de uma vinculação, já na entidade certa
internal enum _RKAlvo {
    case transform
    case juntas
    case valor(String)

    var chave: String {
        switch self {
        case .transform: return "transform"
        case .juntas: return "jointTransforms"
        case .valor(let c): return c
        }
    }
}

/// percorre as partes de entidade de um caminho: cena, âncora pelo nome, depois entidades pelo nome a partir dali
@MainActor
internal func _rkResolverEntidade(_ partes: [BindPath.Part], em origem: Entity) -> Entity? {
    var atual: Entity? = origem
    for p in partes {
        switch p {
        case .scene:
            continue
        case .anchorEntity(let nome):
            if let a = origem.scene?.anchors.first(where: { $0.name == nome }) {
                atual = a
            } else {
                atual = origem._rkRaiz.name == nome ? origem._rkRaiz : nil
            }
        case .entity(let nome):
            guard let a = atual else { return nil }
            atual = a.name == nome ? a : a.findEntity(named: nome)
        default:
            continue
        }
        if atual == nil { return nil }
    }
    return atual
}

@MainActor
internal func _rkResolver(_ alvo: BindTarget, em entidade: Entity) -> (Entity, _RKAlvo)? {
    switch alvo {
    case .transform: return (entidade, .transform)
    case .jointTransforms: return (entidade, .juntas)
    case .path(let caminho):
        guard let e = _rkResolverEntidade(caminho._partes, em: entidade) else { return nil }
        let finais = caminho._partes.filter {
            switch $0 {
            case .scene, .anchorEntity, .entity: return false
            default: return true
            }
        }
        guard let ultimo = finais.last else { return (e, .transform) }
        switch ultimo {
        case .transform: return (e, .transform)
        case .jointTransforms: return (e, .juntas)
        default: return (e, .valor(finais.map { $0._rkChave }.joined(separator: "/")))
        }
    default:
        return (entidade, .valor(alvo._rkChave))
    }
}

/// o valor atual de um alvo, se for do tipo pedido
@MainActor
internal func _rkLerAlvo<V>(_ alvo: _RKAlvo, em e: Entity, _ tipo: V.Type) -> V? {
    switch alvo {
    case .transform:
        return e.transform as? V
    case .juntas:
        if let m = e as? HasModel { return JointTransforms(m.jointTransforms) as? V }
        return (_rkVinculados[e._rkID]?[alvo.chave]).flatMap { ($0.animado ?? $0.base) as? V }
    case .valor(let c):
        if let par = _rkVinculados[e._rkID]?[c] { return (par.animado ?? par.base) as? V }
        // a opacidade de uma entidade sem valor gravado é 1
        if c == "opacity" || c.hasSuffix("/opacity") { return (Float(1) as? V) ?? (Double(1) as? V) }
        return nil
    }
}

@MainActor
internal func _rkGravarAlvo(_ valor: Any, _ alvo: _RKAlvo, em e: Entity) {
    switch alvo {
    case .transform:
        if let t = valor as? Transform { e.transform = t }
    case .juntas:
        if let j = valor as? JointTransforms, let m = e as? HasModel { m.jointTransforms = Array(j) }
        else { _rkGravarAnimado(valor, chave: alvo.chave, em: e) }
    case .valor(let c):
        _rkGravarAnimado(valor, chave: c, em: e)
    }
}

@MainActor
internal func _rkGravarAnimado(_ valor: Any, chave: String, em e: Entity) {
    var tabela = _rkVinculados[e._rkID] ?? [:]
    let base = tabela[chave]?.base ?? valor
    tabela[chave] = (base, valor)
    _rkVinculados[e._rkID] = tabela
}

/// os valores de base de uma reprodução, capturados na primeira escrita de cada alvo, para restaurar no fim
@MainActor
internal final class _RKBases {
    var valores: [String: (entidade: _RKFraca, alvo: _RKAlvo, valor: Any?)] = [:]

    func base<V>(_ alvo: _RKAlvo, em e: Entity, _ tipo: V.Type) -> V? {
        let chave = "\(e._rkID)|\(alvo.chave)"
        if let b = valores[chave] { return b.valor as? V }
        let v = _rkLerAlvo(alvo, em: e, V.self)
        valores[chave] = (_RKFraca(e), alvo, v)
        return v
    }

    /// devolve cada alvo ao valor de antes da animação (a animação sem preenchimento para a frente some no fim)
    func restaurar() {
        for (_, b) in valores {
            guard let e = b.entidade.entidade else { continue }
            switch b.alvo {
            case .valor(let c):
                // o valor animado sai e o base fica
                if var tabela = _rkVinculados[e._rkID], let par = tabela[c] {
                    tabela[c] = (par.base, nil)
                    _rkVinculados[e._rkID] = tabela
                }
            default:
                if let v = b.valor { _rkGravarAlvo(v, b.alvo, em: e) }
            }
        }
    }

    /// o valor atual vira o novo base (a passagem snapshotAndReplace)
    func fixar() {
        for (_, b) in valores {
            guard let e = b.entidade.entidade, case .valor(let c) = b.alvo else { continue }
            if var tabela = _rkVinculados[e._rkID], let par = tabela[c], let a = par.animado {
                tabela[c] = (a, nil)
                _rkVinculados[e._rkID] = tabela
            }
        }
    }
}

// MARK: - Modos

@available(macOS 12.0, *)
public struct AnimationFillMode: OptionSet {
    public let rawValue: Int8
    public static let none = AnimationFillMode([])
    public static let forwards = AnimationFillMode(rawValue: 1)
    public static let backwards = AnimationFillMode(rawValue: 2)
    public static let both: AnimationFillMode = [.forwards, .backwards]

    public init(rawValue: Int8) { self.rawValue = rawValue }

    public typealias ArrayLiteralElement = AnimationFillMode
    public typealias Element = AnimationFillMode
    public typealias RawValue = Int8
}

@available(macOS 12.0, *)
public enum AnimationRepeatMode {
    case none
    case `repeat`
    case cumulative
    case autoReverse
}

@available(macOS 12.0, *)
extension AnimationRepeatMode: Equatable {}
@available(macOS 12.0, *)
extension AnimationRepeatMode: Hashable {}

@available(macOS 12.0, *)
public enum TweenMode {
    case hold
    case linear
}

@available(macOS 12.0, *)
extension TweenMode: Equatable {}
@available(macOS 12.0, *)
extension TweenMode: Hashable {}

// MARK: - AnimationTimingFunction

/// a forma da curva de tempo
internal enum _RKCurva: Hashable, Codable {
    case linear
    case bezier(Float, Float, Float, Float)
    case suave(Int)
    case recuo(Int, Float)
    case quique(Int, Int, Float)
    case circulo(Int)
    case exponencial(Int, Float)
    case logaritmica(Int, Float)
    case potencia(Int, Float)
    case seno(Int)
    case elastica(Int, Int, Float)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct AnimationTimingFunction: Hashable {
    public enum __Mode {
        case easeIn
        case easeOut
        case easeInOut

        internal var _n: Int {
            switch self {
            case .easeIn: return 0
            case .easeOut: return 1
            case .easeInOut: return 2
            }
        }
    }

    internal let _curva: _RKCurva

    internal init(_curva: _RKCurva) { self._curva = _curva }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __smooth(_ mode: AnimationTimingFunction.__Mode = .easeInOut) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .suave(mode._n))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __back(_ mode: AnimationTimingFunction.__Mode = .easeIn, amplitude: Float = 1) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .recuo(mode._n, amplitude))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __bounce(_ mode: AnimationTimingFunction.__Mode = .easeOut, bounces: Int = 3, bounciness: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .quique(mode._n, bounces, bounciness))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __circle(_ mode: AnimationTimingFunction.__Mode = .easeIn) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .circulo(mode._n))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __exponential(_ mode: AnimationTimingFunction.__Mode = .easeIn, exponent: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .exponencial(mode._n, exponent))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __logarithmic(_ mode: AnimationTimingFunction.__Mode = .easeIn, base: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .logaritmica(mode._n, base))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __power(_ mode: AnimationTimingFunction.__Mode = .easeIn, power: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .potencia(mode._n, power))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __sine(_ mode: AnimationTimingFunction.__Mode = .easeIn) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .seno(mode._n))
    }

    @available(*, deprecated, message: "Renamed to `elastic`.")
    public static func __spring(_ mode: AnimationTimingFunction.__Mode = .easeOut, oscillations: Int = 2, springiness: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .elastica(mode._n, oscillations, springiness))
    }

    @available(*, deprecated, message: "Will be hidden in RealityKit 2019.")
    public static func __elastic(_ mode: AnimationTimingFunction.__Mode = .easeOut, oscillations: Int = 2, springiness: Float = 2) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .elastica(mode._n, oscillations, springiness))
    }

    /// a curva padrão do Core Animation
    public static var `default`: AnimationTimingFunction { AnimationTimingFunction(_curva: .bezier(0.25, 0.1, 0.25, 1)) }
    public static var linear: AnimationTimingFunction { AnimationTimingFunction(_curva: .linear) }
    public static var easeIn: AnimationTimingFunction { AnimationTimingFunction(_curva: .bezier(0.42, 0, 1, 1)) }
    public static var easeOut: AnimationTimingFunction { AnimationTimingFunction(_curva: .bezier(0, 0, 0.58, 1)) }
    public static var easeInOut: AnimationTimingFunction { AnimationTimingFunction(_curva: .bezier(0.42, 0, 0.58, 1)) }

    public static func cubicBezier(controlPoint1: SIMD2<Float>, controlPoint2: SIMD2<Float>) -> AnimationTimingFunction {
        AnimationTimingFunction(_curva: .bezier(controlPoint1.x, controlPoint1.y, controlPoint2.x, controlPoint2.y))
    }

    public static func == (a: AnimationTimingFunction, b: AnimationTimingFunction) -> Bool { a._curva == b._curva }

    public func hash(into hasher: inout Hasher) { hasher.combine(_curva) }

    /// o progresso da curva para o tempo normalizado p (0...1)
    internal func _rkValor(_ p: Double) -> Double {
        let x = Swift.min(1, Swift.max(0, p))
        switch _curva {
        case .linear: return x
        case .bezier(let x1, let y1, let x2, let y2): return _rkBezier(x, Double(x1), Double(y1), Double(x2), Double(y2))
        case .suave(let m): return _rkModo(m, x) { $0 * $0 * (3 - 2 * $0) }
        case .recuo(let m, let a): return _rkModo(m, x) { $0 * $0 * $0 - $0 * Double(a) * sin($0 * Double.pi) }
        case .quique(let m, let n, let b): return _rkModo(m, x) { _rkQuique($0, quiques: n, fator: Double(b)) }
        case .circulo(let m): return _rkModo(m, x) { 1 - (1 - $0 * $0).squareRoot() }
        case .exponencial(let m, let e):
            return _rkModo(m, x) { e == 0 ? $0 : (exp(Double(e) * $0) - 1) / (exp(Double(e)) - 1) }
        case .logaritmica(let m, let b):
            let base = Double(b) > 1 ? Double(b) : 2
            // a inversa da exponencial: cresce rápido no início e devagar no fim
            return _rkModo(m, x) { 1 - log(1 + (base - 1) * (1 - $0)) / log(base) }
        case .potencia(let m, let e): return _rkModo(m, x) { pow($0, Double(Swift.max(0, e))) }
        case .seno(let m): return _rkModo(m, x) { 1 - cos($0 * Double.pi / 2) }
        case .elastica(let m, let o, let s):
            return _rkModo(m, x) { t in
                let k = Double(s)
                let env = k == 0 ? t : (exp(k * t) - 1) / (exp(k) - 1)
                return env * sin((2 * Double.pi * Double(Swift.max(0, o)) + Double.pi / 2) * t)
            }
        }
    }
}

/// aplica o modo (entrada, saída, entrada e saída) a uma curva de entrada f
internal func _rkModo(_ modo: Int, _ p: Double, _ f: (Double) -> Double) -> Double {
    switch modo {
    case 0: return f(p)
    case 1: return 1 - f(1 - p)
    default: return p < 0.5 ? f(p * 2) / 2 : 1 - f((1 - p) * 2) / 2
    }
}

/// curva de Bézier cúbica com (0,0) e (1,1) nas pontas: acha o parâmetro de x por Newton com bisseção de reserva
internal func _rkBezier(_ x: Double, _ x1: Double, _ y1: Double, _ x2: Double, _ y2: Double) -> Double {
    func bx(_ t: Double) -> Double { 3 * (1 - t) * (1 - t) * t * x1 + 3 * (1 - t) * t * t * x2 + t * t * t }
    func by(_ t: Double) -> Double { 3 * (1 - t) * (1 - t) * t * y1 + 3 * (1 - t) * t * t * y2 + t * t * t }
    func dbx(_ t: Double) -> Double { 3 * (1 - t) * (1 - t) * x1 + 6 * (1 - t) * t * (x2 - x1) + 3 * t * t * (1 - x2) }
    var t = x
    for _ in 0..<8 {
        let d = dbx(t)
        if abs(d) < 1e-6 { break }
        let n = t - (bx(t) - x) / d
        if n < 0 || n > 1 { break }
        t = n
    }
    if abs(bx(t) - x) > 1e-5 {
        var lo = 0.0, hi = 1.0
        t = x
        for _ in 0..<40 {
            if bx(t) < x { lo = t } else { hi = t }
            t = (lo + hi) / 2
        }
    }
    return by(t)
}

/// quiques decrescentes: n quiques, cada um menor pelo fator, entrando no destino
internal func _rkQuique(_ p: Double, quiques: Int, fator: Double) -> Double {
    let n = Double(Swift.max(0, quiques))
    let b = fator <= 1 ? 1.001 : fator
    let potencia = pow(b, n)
    let umMenosB = 1 - b
    let unidades = (1 - potencia) / umMenosB + potencia * 0.5
    let u = p * unidades
    let quique = log(-u * (1 - b) + 1) / log(b)
    let inicio = floor(quique)
    let fim = inicio + 1
    let t0 = (1 - pow(b, inicio)) / (umMenosB * unidades)
    let t1 = (1 - pow(b, fim)) / (umMenosB * unidades)
    let meio = (t0 + t1) * 0.5
    let rel = p - meio
    let raio = meio - t0
    guard raio != 0 else { return p }
    let amplitude = pow(1 / b, n - inicio)
    return (-amplitude / (raio * raio)) * (rel - raio) * (rel + raio)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AnimationTimingFunction.__Mode: Equatable {}
@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AnimationTimingFunction.__Mode: Hashable {}

@available(macOS 15.0, *)
extension AnimationTimingFunction: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        _curva = try c.decode(_RKCurva.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_curva)
    }
}

// MARK: - AnimationHandoffType

public struct AnimationHandoffType: Equatable {
    internal enum _Tipo: Equatable, Codable {
        case capturarESubstituir(Bool)
        case substituir(Bool)
        case compor
        case parar
    }

    internal let _tipo: _Tipo

    public static func snapshotAndReplace(applyToAllLayers: Bool = true) -> AnimationHandoffType {
        AnimationHandoffType(_tipo: .capturarESubstituir(applyToAllLayers))
    }

    public static func replace(applyToAllLayers: Bool = true) -> AnimationHandoffType {
        AnimationHandoffType(_tipo: .substituir(applyToAllLayers))
    }

    public static var compose: AnimationHandoffType { AnimationHandoffType(_tipo: .compor) }
    public static var stop: AnimationHandoffType { AnimationHandoffType(_tipo: .parar) }
    /// a passagem padrão: captura o valor animado atual e substitui as animações da mesma camada
    public static var `default`: AnimationHandoffType { AnimationHandoffType(_tipo: .capturarESubstituir(false)) }

    public static func == (a: AnimationHandoffType, b: AnimationHandoffType) -> Bool { a._tipo == b._tipo }
}

extension AnimationHandoffType: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_tipo)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        _tipo = try c.decode(_Tipo.self)
    }
}

// MARK: - AnimationDefinition

@available(macOS 12.0, *)
public protocol AnimationDefinition {
    var name: String { get set }
    var blendLayer: Int32 { get set }
    var fillMode: AnimationFillMode { get set }
    var bindTarget: BindTarget { get set }
    var trimStart: TimeInterval? { get set }
    var trimEnd: TimeInterval? { get set }
    var trimDuration: TimeInterval? { get set }
    var offset: TimeInterval { get set }
    var delay: TimeInterval { get set }
    var speed: Float { get set }
    var repeatMode: AnimationRepeatMode { get set }
    var duration: TimeInterval { get }
}

@available(macOS 12.0, *)
extension AnimationDefinition {
    public func trimmed(start: TimeInterval? = nil, end: TimeInterval? = nil, duration: TimeInterval? = nil) -> Self {
        var c = self
        if let start { c.trimStart = start }
        if let end { c.trimEnd = end }
        if let duration { c.trimDuration = duration }
        return c
    }

    public func repeated(count: TimeInterval) -> Self {
        var c = self
        if c.repeatMode == .none { c.repeatMode = .repeat }
        c.trimDuration = _rkCiclo(self) * Swift.max(0, count)
        return c
    }

    public func repeated(count: Int) -> Self { repeated(count: TimeInterval(count)) }

    public func repeatingForever() -> Self {
        var c = self
        if c.repeatMode == .none { c.repeatMode = .repeat }
        c.trimDuration = .infinity
        return c
    }
}

/// o trecho de um ciclo depois dos trims de início e fim
internal func _rkCiclo(_ d: any AnimationDefinition) -> TimeInterval {
    let ini = d.trimStart ?? 0
    let fim = d.trimEnd ?? d.duration
    return Swift.max(0, fim - ini)
}

/// a duração total no tempo da animação (sem atraso nem velocidade); infinita quando repete sem limite
internal func _rkVao(_ d: any AnimationDefinition) -> TimeInterval {
    if let t = d.trimDuration { return Swift.max(0, t) }
    if d.repeatMode != .none { return .infinity }
    return _rkCiclo(d)
}

/// a duração total no tempo do pai: atraso mais o vão dividido pela velocidade
internal func _rkDuracaoReal(_ d: any AnimationDefinition) -> TimeInterval {
    let v = abs(Double(d.speed))
    let vao = _rkVao(d)
    if vao.isInfinite { return .infinity }
    return d.delay + (v == 0 ? 0 : vao / v)
}

/// uma definição que sabe gravar seu valor num instante de um ciclo
internal protocol _RKAmostravel {
    /// grava na entidade o valor no tempo c (0...duration) do ciclo k, com o peso de mistura
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double)
}

/// avalia uma definição no tempo do pai; devolve se ainda está ativa e o ciclo atual
@MainActor @discardableResult
internal func _rkAvaliar(_ d: any AnimationDefinition, tempo: TimeInterval, em e: Entity, bases: _RKBases, peso: Double) -> (ativa: Bool, ciclo: Int) {
    let tau = (tempo - d.delay) * Double(d.speed)
    let vao = _rkVao(d)
    let ciclo = _rkCiclo(d)
    let inicioTrecho = d.trimStart ?? 0
    var local: TimeInterval
    var ativa = true
    if tau < 0 {
        guard d.fillMode.contains(.backwards) else { return (true, 0) }
        local = 0
    } else if tau >= vao {
        ativa = false
        guard d.fillMode.contains(.forwards) else { return (false, 0) }
        local = vao
    } else {
        local = tau
    }
    guard ciclo > 0 else {
        (d as? _RKAmostravel)?._rkAplicar(c: Swift.max(0, d.trimEnd ?? d.duration), ciclo: 0, em: e, bases: bases, peso: peso)
        return (ativa, 0)
    }
    // u: o tempo desde o início do trecho, já com o deslocamento
    let u = d.offset + local
    var k = Int(floor(u / ciclo))
    var r = u - Double(k) * ciclo
    // no fim exato o valor é o do fim do ciclo anterior, não o início do próximo
    if !ativa, r == 0, k > 0 { k -= 1; r = ciclo }
    let c: TimeInterval
    switch d.repeatMode {
    case .none:
        c = Swift.min(u, ciclo)
        k = 0
    case .repeat, .cumulative:
        c = r
    case .autoReverse:
        c = k % 2 == 0 ? r : ciclo - r
    }
    (d as? _RKAmostravel)?._rkAplicar(c: inicioTrecho + Swift.max(0, Swift.min(ciclo, c)), ciclo: d.repeatMode == .cumulative ? k : 0,
                                       em: e, bases: bases, peso: peso)
    return (ativa, k)
}

/// interpola de/para com a curva, acumula os ciclos, soma ao base quando é aditiva e mistura pelo peso
@MainActor
internal func _rkGravarValor<V: AnimatableData>(_ v: V, alvo: BindTarget, aditiva: Bool, em e: Entity, bases: _RKBases, peso: Double) {
    guard let resolvido = _rkResolver(alvo, em: e) else { return }
    let (ent, a) = resolvido
    let base = bases.base(a, em: ent, V.self)
    var valor = v
    if aditiva, let b = base { valor = b.__rk_combineForAnimation(with: v) }
    if peso < 1, let b = base { valor = b.__rk_animationInterpolation(towards: valor, t: Swift.max(0, peso)) }
    _rkGravarAlvo(valor, a, em: ent)
}

// MARK: - FromToByAnimation

@available(macOS 12.0, *)
public struct FromToByAnimation<Value>: AnimationDefinition where Value: AnimatableData {
    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var isAdditive: Bool
    public var timing: AnimationTimingFunction
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode
    public var duration: TimeInterval

    internal var _de: Value?
    internal var _para: Value?
    internal var _por: Value?
    internal var _nomes: [String] = []
    internal var _escala = true
    internal var _rotacao = true
    internal var _translacao = true

    public init(name: String = "", from: Value? = nil, to: Value? = nil, by: Value? = nil, duration: TimeInterval = 1.0, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.name = name
        _de = from
        _para = to
        _por = by
        self.duration = duration
        self.timing = timing
        self.isAdditive = isAdditive
        self.bindTarget = bindTarget ?? (Value.self == JointTransforms.self ? .jointTransforms : .transform)
        self.blendLayer = blendLayer
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
    }
}

@available(macOS 12.0, *)
extension FromToByAnimation: _RKAmostravel {
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        guard let resolvido = _rkResolver(bindTarget, em: e) else { return }
        let (ent, a) = resolvido
        let base = bases.base(a, em: ent, Value.self)
        guard let de = _de ?? (isAdditive ? base?.__rk_animationIdentity : base) else { return }
        let para: Value
        if let p = _para { para = p }
        else if let b = _por { para = de.__rk_combineForAnimation(with: b) }
        else if let b = base { para = b }
        else { return }
        let p = duration > 0 ? timing._rkValor(c / duration) : 1
        var v = de.__rk_animationInterpolation(towards: para, t: p)
        if k > 0 {
            let delta = de.__rk_invertAndCombineForAnimation(with: para)
            for _ in 0..<k { v = v.__rk_combineForAnimation(with: delta) }
        }
        _rkGravarValor(v, alvo: bindTarget, aditiva: isAdditive, em: e, bases: bases, peso: peso)
    }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == Float {
    public var fromValue: Float? { get { _de } set { _de = newValue } }
    public var toValue: Float? { get { _para } set { _para = newValue } }
    public var byValue: Float? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == Double {
    public var fromValue: Double? { get { _de } set { _de = newValue } }
    public var toValue: Double? { get { _para } set { _para = newValue } }
    public var byValue: Double? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == SIMD2<Float> {
    public var fromValue: SIMD2<Float>? { get { _de } set { _de = newValue } }
    public var toValue: SIMD2<Float>? { get { _para } set { _para = newValue } }
    public var byValue: SIMD2<Float>? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == SIMD3<Float> {
    public var fromValue: SIMD3<Float>? { get { _de } set { _de = newValue } }
    public var toValue: SIMD3<Float>? { get { _para } set { _para = newValue } }
    public var byValue: SIMD3<Float>? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == SIMD4<Float> {
    public var fromValue: SIMD4<Float>? { get { _de } set { _de = newValue } }
    public var toValue: SIMD4<Float>? { get { _para } set { _para = newValue } }
    public var byValue: SIMD4<Float>? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == simd_quatf {
    public var fromValue: simd_quatf? { get { _de } set { _de = newValue } }
    public var toValue: simd_quatf? { get { _para } set { _para = newValue } }
    public var byValue: simd_quatf? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == Transform {
    public var fromValue: Transform? { get { _de } set { _de = newValue } }
    public var toValue: Transform? { get { _para } set { _para = newValue } }
    public var byValue: Transform? { get { _por } set { _por = newValue } }
}

@available(macOS 12.0, *)
extension FromToByAnimation where Value == JointTransforms {
    public var jointNames: [String] { get { _nomes } set { _nomes = newValue } }
    public var fromValue: JointTransforms? { get { _de } set { _de = newValue } }
    public var toValue: JointTransforms? { get { _para } set { _para = newValue } }
    public var byValue: JointTransforms? { get { _por } set { _por = newValue } }
    public var isScaleAnimated: Bool { get { _escala } set { _escala = newValue } }
    public var isRotationAnimated: Bool { get { _rotacao } set { _rotacao = newValue } }
    public var isTranslationAnimated: Bool { get { _translacao } set { _translacao = newValue } }

    public init(jointNames: [String], name: String = "", isScaleAnimated: Bool = true, isRotationAnimated: Bool = true, isTranslationAnimated: Bool = true, from: Value? = nil, to: Value? = nil, by: Value? = nil, duration: TimeInterval = 1.0, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.init(name: name, from: from, to: to, by: by, duration: duration, timing: timing, isAdditive: isAdditive, bindTarget: bindTarget ?? .jointTransforms, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        _nomes = jointNames
        _escala = isScaleAnimated
        _rotacao = isRotationAnimated
        _translacao = isTranslationAnimated
    }
}

@available(macOS 15.0, *)
extension FromToByAnimation where Value == BlendShapeWeights {
    public var weightNames: [String] { get { _nomes } set { _nomes = newValue } }
    public var fromValue: BlendShapeWeights? { get { _de } set { _de = newValue } }
    public var toValue: BlendShapeWeights? { get { _para } set { _para = newValue } }
    public var byValue: BlendShapeWeights? { get { _por } set { _por = newValue } }

    public init(weightNames: [String], name: String = "", from: Value? = nil, to: Value? = nil, by: Value? = nil, duration: TimeInterval = 1.0, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.init(name: name, from: from, to: to, by: by, duration: duration, timing: timing, isAdditive: isAdditive, bindTarget: bindTarget ?? .blendShapeWeights, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        _nomes = weightNames
    }
}

// MARK: - SampledAnimation

@available(macOS 12.0, *)
public struct SampledAnimation<Value>: AnimationDefinition where Value: AnimatableData {
    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var additive: Bool
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode
    public var tweenMode: TweenMode
    public var frameInterval: Float
    public var start: TimeInterval

    internal var _quadros: [Value]
    internal var _fim: TimeInterval?
    internal var _nomes: [String] = []
    internal var _escala = true
    internal var _rotacao = true
    internal var _translacao = true

    /// sem fim gravado, a animação vai até o último quadro
    public var end: TimeInterval {
        get { _fim ?? TimeInterval(Swift.max(0, _quadros.count - 1)) * TimeInterval(frameInterval) }
        set { _fim = newValue }
    }

    public var duration: TimeInterval {
        get { Swift.max(0, end - start) }
        set { _fim = start + Swift.max(0, newValue) }
    }

    public init(frames: [Value], name: String = "", tweenMode: TweenMode = .linear, frameInterval: Float = 1.0 / 30.0, isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        _quadros = frames
        self.name = name
        self.tweenMode = tweenMode
        self.frameInterval = frameInterval
        additive = isAdditive
        self.bindTarget = bindTarget ?? (Value.self == JointTransforms.self ? .jointTransforms : .transform)
        self.blendLayer = blendLayer
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
        start = 0
    }
}

@available(macOS 12.0, *)
extension SampledAnimation: _RKAmostravel {
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        guard let primeiro = _quadros.first, let ultimo = _quadros.last else { return }
        let h = Double(frameInterval)
        let pos = h > 0 ? (start + c) / h : 0
        let i = Swift.max(0, Swift.min(_quadros.count - 1, Int(floor(pos))))
        var v = _quadros[i]
        if tweenMode == .linear, i + 1 < _quadros.count {
            v = v.__rk_animationInterpolation(towards: _quadros[i + 1], t: pos - Double(i))
        }
        if k > 0 {
            let delta = primeiro.__rk_invertAndCombineForAnimation(with: ultimo)
            for _ in 0..<k { v = v.__rk_combineForAnimation(with: delta) }
        }
        _rkGravarValor(v, alvo: bindTarget, aditiva: additive, em: e, bases: bases, peso: peso)
    }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == Float {
    public var frames: [Float] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == Double {
    public var frames: [Double] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == SIMD2<Float> {
    public var frames: [SIMD2<Float>] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == SIMD3<Float> {
    public var frames: [SIMD3<Float>] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == SIMD4<Float> {
    public var frames: [SIMD4<Float>] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == simd_quatf {
    public var frames: [simd_quatf] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == Transform {
    public var frames: [Transform] { get { _quadros } set { _quadros = newValue } }
}

@available(macOS 12.0, *)
extension SampledAnimation where Value == JointTransforms {
    public init(jointNames: [String], frames: [Value], name: String = "", tweenMode: TweenMode = .linear, frameInterval: Float = 1.0 / 30.0, isAdditive: Bool = false, isScaleAnimated: Bool = true, isRotationAnimated: Bool = true, isTranslationAnimated: Bool = true, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.init(frames: frames, name: name, tweenMode: tweenMode, frameInterval: frameInterval, isAdditive: isAdditive, bindTarget: bindTarget ?? .jointTransforms, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        _nomes = jointNames
        _escala = isScaleAnimated
        _rotacao = isRotationAnimated
        _translacao = isTranslationAnimated
    }

    public var isScaleAnimated: Bool { get { _escala } set { _escala = newValue } }
    public var isRotationAnimated: Bool { get { _rotacao } set { _rotacao = newValue } }
    public var isTranslationAnimated: Bool { get { _translacao } set { _translacao = newValue } }
    public var frames: [JointTransforms] { get { _quadros } set { _quadros = newValue } }
    public var jointNames: [String] { get { _nomes } set { _nomes = newValue } }
}

@available(macOS 15.0, *)
extension SampledAnimation where Value == BlendShapeWeights {
    public init(weightNames: [String], frames: [Value], name: String = "", tweenMode: TweenMode = .linear, frameInterval: Float = 1.0 / 30.0, isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.init(frames: frames, name: name, tweenMode: tweenMode, frameInterval: frameInterval, isAdditive: isAdditive, bindTarget: bindTarget ?? .blendShapeWeights, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        _nomes = weightNames
    }

    public var frames: [BlendShapeWeights] { get { _quadros } set { _quadros = newValue } }
    public var weightNames: [String] { get { _nomes } set { _nomes = newValue } }
}

// MARK: - OrbitAnimation

@available(macOS 12.0, *)
public struct OrbitAnimation: AnimationDefinition {
    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var additive: Bool
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode
    public var duration: TimeInterval
    public var axis: SIMD3<Float>
    public var startTransform: Transform
    public var spinClockwise: Bool
    public var orientToPath: Bool
    public var rotationCount: Float

    public init(name: String = "", duration: TimeInterval = 1.0, axis: SIMD3<Float> = .init(x: 0.0, y: 1.0, z: 0.0), startTransform: Transform = .identity, spinClockwise: Bool = true, orientToPath: Bool = false, rotationCount: Float = 1.0, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], isAdditive: Bool = false, trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1) {
        self.name = name
        self.duration = duration
        self.axis = axis
        self.startTransform = startTransform
        self.spinClockwise = spinClockwise
        self.orientToPath = orientToPath
        self.rotationCount = rotationCount
        self.bindTarget = bindTarget ?? .transform
        self.blendLayer = blendLayer
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        additive = isAdditive
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
    }
}

@available(macOS 12.0, *)
extension OrbitAnimation: _RKAmostravel {
    /// gira a posição inicial em volta do eixo (pela origem do pai); visto de cima do eixo, horário é ângulo negativo
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        let p = duration > 0 ? c / duration : 1
        let voltas = Double(rotationCount) * (p + Double(k))
        let angulo = Float(2 * Double.pi * voltas) * (spinClockwise ? -1 : 1)
        let eixo = simd_length(axis) > 0 ? simd_normalize(axis) : SIMD3<Float>(0, 1, 0)
        let q = simd_quatf(angle: angulo, axis: eixo)
        var t = startTransform
        t.translation = q.act(startTransform.translation)
        if orientToPath { t.rotation = (q * startTransform.rotation).normalized }
        _rkGravarValor(t, alvo: bindTarget, aditiva: additive, em: e, bases: bases, peso: peso)
    }
}

// MARK: - AnimationGroup

@available(macOS 12.0, *)
public struct AnimationGroup: AnimationDefinition {
    public var group: [any AnimationDefinition]
    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var additive: Bool
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode

    /// o fim da animação mais longa do grupo
    public var duration: TimeInterval {
        let finitas = group.map { _rkDuracaoReal($0) }.filter { $0.isFinite }
        return finitas.max() ?? 0
    }

    public init(group: [any AnimationDefinition], name: String = "", repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.group = group
        self.name = name
        bindTarget = .transform
        blendLayer = 0
        additive = false
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
    }

    @available(macOS, introduced: 12.0, deprecated: 12.0, renamed: "group")
    @_documentation(visibility: internal) public var group_: [any AnimationDefinition]? {
        get { group }
        set { group = newValue ?? [] }
    }
}

@available(macOS 12.0, *)
extension AnimationGroup: _RKAmostravel {
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        for filho in group { _rkAvaliar(filho, tempo: c, em: e, bases: bases, peso: peso) }
    }
}

// MARK: - AnimationView

@available(macOS 12.0, *)
public struct AnimationView: AnimationDefinition {
    public var name: String
    public var blendLayer: Int32
    public var fillMode: AnimationFillMode
    public var bindTarget: BindTarget
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode
    public var source: (any AnimationDefinition)?

    public var duration: TimeInterval {
        guard let source else { return 0 }
        let d = _rkDuracaoReal(source)
        return d.isFinite ? d : source.duration
    }

    public init(source: any AnimationDefinition, name: String = "", bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.source = source
        self.name = name
        self.bindTarget = bindTarget ?? source.bindTarget
        self.blendLayer = blendLayer
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
    }
}

@available(macOS 12.0, *)
extension AnimationView: _RKAmostravel {
    /// a vista toca a fonte no seu próprio relógio, com o alvo da vista
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        guard var fonte = source else { return }
        fonte.bindTarget = bindTarget
        fonte.fillMode = .both
        _rkAvaliar(fonte, tempo: c, em: e, bases: bases, peso: peso)
    }
}

// MARK: - AnimationStateProtocol / AnimationState

@available(macOS 15.0, *)
public protocol AnimationStateProtocol {
    associatedtype ValueType: AnimatableData
    var defaultSource: Self.ValueType? { get }
    var defaultTarget: Self.ValueType? { get }
    var deltaTime: TimeInterval { get }
    var evaluationTime: TimeInterval { get }
    var normalizedTime: TimeInterval { get }
    @discardableResult
    func storeAnimatedValue<ValueType>(_ value: ValueType) -> Bool
}

/// a caixa onde o estado guarda o valor calculado
internal final class _RKCaixaValor {
    var valor: Any?
}

@available(macOS 15.0, *)
public struct AnimationState<Value>: AnimationStateProtocol where Value: AnimatableData {
    internal let _origem: Value?
    internal let _alvo: Value?
    internal let _saida: _RKCaixaValor

    public var defaultSource: Value? { _origem }
    public var defaultTarget: Value? { _alvo }

    @discardableResult
    public func storeAnimatedValue<ValueType>(_ value: ValueType) -> Bool {
        guard let v = value as? Value else { return false }
        _saida.valor = v
        return true
    }

    public let deltaTime: TimeInterval
    public let evaluationTime: TimeInterval
    public let normalizedTime: TimeInterval

    public typealias ValueType = Value
}

@available(macOS 15.0, *)
extension AnimationState where Value == JointTransforms {
    public var defaultSource: JointTransforms? { _origem }

    public func defaultSourceJoints(index: Int, count: Int, transforms: inout [Transform]) -> Bool {
        _rkCopiarJuntas(_origem, index: index, count: count, &transforms)
    }

    public var defaultTarget: JointTransforms? { _alvo }

    public func defaultTargetJoints(index: Int, count: Int, transforms: inout [Transform]) -> Bool {
        _rkCopiarJuntas(_alvo, index: index, count: count, &transforms)
    }

    @discardableResult
    public func storeAnimatedJoints(transforms: [Transform], jointIndex: Int) -> Bool {
        var atual = (_saida.valor as? JointTransforms) ?? _origem ?? JointTransforms()
        guard jointIndex >= 0, jointIndex + transforms.count <= atual.count else { return false }
        for (i, t) in transforms.enumerated() { atual[jointIndex + i] = t }
        _saida.valor = atual
        return true
    }
}

internal func _rkCopiarJuntas(_ origem: JointTransforms?, index: Int, count: Int, _ saida: inout [Transform]) -> Bool {
    guard let o = origem, index >= 0, count >= 0, index + count <= o.count else { return false }
    saida = Array(o._itens[index..<(index + count)])
    return true
}

// MARK: - AnimationResource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class AnimationResource: Resource {
    internal let _definicao: any AnimationDefinition

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    final public let name: String?

    internal init(_definicao: any AnimationDefinition, nome: String?) {
        self._definicao = _definicao
        name = nome
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AnimationResource {
    public func `repeat`(duration: TimeInterval = .infinity) -> AnimationResource {
        guard duration.isFinite else { return AnimationResource(_definicao: _definicao.repeatingForever(), nome: name) }
        var d = _definicao
        if d.repeatMode == .none { d.repeatMode = .repeat }
        d.trimDuration = Swift.max(0, duration)
        return AnimationResource(_definicao: d, nome: name)
    }

    public func `repeat`(count: Int) -> AnimationResource {
        AnimationResource(_definicao: _definicao.repeated(count: count), nome: name)
    }
}

@available(macOS 12.0, *)
extension AnimationResource {
    public static func group(with resources: [AnimationResource]) throws -> AnimationResource {
        guard !resources.isEmpty else { throw _RKErro("AnimationResource.group: a lista de animações está vazia") }
        return AnimationResource(_definicao: AnimationGroup(group: resources.map { $0._definicao }), nome: nil)
    }

    /// cada animação começa quando a anterior termina
    public static func sequence(with resources: [AnimationResource]) throws -> AnimationResource {
        guard !resources.isEmpty else { throw _RKErro("AnimationResource.sequence: a lista de animações está vazia") }
        var inicio: TimeInterval = 0
        var filhos: [any AnimationDefinition] = []
        for r in resources {
            let total = _rkDuracaoReal(r._definicao)
            guard total.isFinite || r === resources.last else {
                throw _RKErro("AnimationResource.sequence: só a última animação pode repetir sem fim")
            }
            var d = r._definicao
            d.delay += inicio
            if r !== resources.last { d.fillMode.insert(.forwards) }
            filhos.append(d)
            inicio += total
        }
        return AnimationResource(_definicao: AnimationGroup(group: filhos), nome: nil)
    }

    public static func generate(with definition: any AnimationDefinition) throws -> AnimationResource {
        guard definition is _RKAmostravel else {
            throw _RKErro("AnimationResource.generate: tipo de animação não suportado (\(type(of: definition)))")
        }
        return AnimationResource(_definicao: definition, nome: definition.name.isEmpty ? nil : definition.name)
    }

    /// guarda a animação na biblioteca de animações da entidade (aparece em availableAnimations)
    public func store(in entity: Entity) {
        var lib = entity._rkLer(AnimationLibraryComponent.self) ?? AnimationLibraryComponent()
        if !lib._semChave.contains(where: { $0 === self }), !lib.animations._itens.contains(where: { $0.value === self }) {
            lib._semChave.append(self)
        }
        entity._rkGravar(AnimationLibraryComponent.self, lib)
    }

    public var definition: any AnimationDefinition { _definicao }
}

// MARK: - AnimationLibraryComponent

@available(macOS 15.0, *)
public struct AnimationLibraryComponent: Component, ExpressibleByDictionaryLiteral {
    public var animations: AnimationLibraryComponent.AnimationCollection
    internal var _chavePadrao: String?
    internal var _semChave: [AnimationResource] = []
    internal var _tocarPadrao: Bool = true

    public init(dictionaryLiteral elements: (String, AnimationResource)...) {
        animations = AnimationCollection(_itens: [])
        for (k, v) in elements { animations[k] = v }
        if animations.count == 1 { _chavePadrao = animations._itens.first?.key }
    }

    public init(animations: [String: AnimationResource]) {
        self.animations = AnimationCollection(_itens: [])
        for k in animations.keys.sorted() { self.animations[k] = animations[k] }
        if animations.count == 1 { _chavePadrao = animations.keys.first }
    }

    public init() {
        animations = AnimationCollection(_itens: [])
    }

    public var defaultAnimation: AnimationResource? {
        guard let k = _chavePadrao else { return nil }
        return animations[k]
    }

    public var defaultKey: String? {
        get { _chavePadrao }
        set { _chavePadrao = newValue }
    }

    public mutating func removeAll(resource: AnimationResource) {
        animations._itens.removeAll { $0.value === resource }
        _semChave.removeAll { $0 === resource }
        if let k = _chavePadrao, animations[k] == nil { _chavePadrao = nil }
    }

    public var unkeyedResources: [AnimationResource]? { _semChave.isEmpty ? nil : _semChave }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> AnimationLibraryComponent { _rkLerComponente(coreComponent, AnimationLibraryComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AnimationLibraryComponent.self) }

    /// as animações por chave, na ordem em que entraram
    public struct AnimationCollection: Collection {
        public typealias Element = (key: String, value: AnimationResource)
        public typealias SubSequence = Slice<AnimationLibraryComponent.AnimationCollection>
        public typealias Indices = DefaultIndices<AnimationLibraryComponent.AnimationCollection>

        internal var _itens: [(key: String, value: AnimationResource)]

        internal init(_itens: [(key: String, value: AnimationResource)]) { self._itens = _itens }

        public init(dictionaryLiteral elements: (String, AnimationResource)...) {
            _itens = []
            for (k, v) in elements { self[k] = v }
        }

        public var count: Int { _itens.count }
        public var isEmpty: Bool { _itens.isEmpty }
        public var startIndex: AnimationLibraryComponent.AnimationCollection.Index { Index(_i: 0) }
        public var endIndex: AnimationLibraryComponent.AnimationCollection.Index { Index(_i: _itens.count) }

        public __consuming func makeIterator() -> AnimationLibraryComponent.AnimationCollection.Iterator {
            Iterator(_itens: _itens, _i: 0)
        }

        public subscript(key: String) -> AnimationResource? {
            get { _itens.first { $0.key == key }?.value }
            set(newValue) {
                if let i = _itens.firstIndex(where: { $0.key == key }) {
                    if let v = newValue { _itens[i] = (key, v) } else { _itens.remove(at: i) }
                } else if let v = newValue {
                    _itens.append((key, v))
                }
            }
        }

        public subscript(bounds: Range<AnimationLibraryComponent.AnimationCollection.Index>) -> AnimationLibraryComponent.AnimationCollection.SubSequence {
            Slice(base: self, bounds: bounds)
        }

        public func index(after i: AnimationLibraryComponent.AnimationCollection.Index) -> AnimationLibraryComponent.AnimationCollection.Index {
            Index(_i: i._i + 1)
        }

        public func formIndex(after i: inout AnimationLibraryComponent.AnimationCollection.Index) { i = Index(_i: i._i + 1) }

        public subscript(position: AnimationLibraryComponent.AnimationCollection.Index) -> AnimationLibraryComponent.AnimationCollection.Element {
            _itens[position._i]
        }

        public struct Iterator: IteratorProtocol {
            internal let _itens: [(key: String, value: AnimationResource)]
            internal var _i: Int

            public mutating func next() -> AnimationLibraryComponent.AnimationCollection.Element? {
                guard _i < _itens.count else { return nil }
                defer { _i += 1 }
                return _itens[_i]
            }

            public typealias Element = AnimationLibraryComponent.AnimationCollection.Element
        }

        public struct Index: Comparable, Hashable, Sendable {
            internal let _i: Int

            public static func < (lhs: AnimationLibraryComponent.AnimationCollection.Index, rhs: AnimationLibraryComponent.AnimationCollection.Index) -> Bool { lhs._i < rhs._i }
            public static func == (a: AnimationLibraryComponent.AnimationCollection.Index, b: AnimationLibraryComponent.AnimationCollection.Index) -> Bool { a._i == b._i }
            public func hash(into hasher: inout Hasher) { hasher.combine(_i) }
        }
    }

    public typealias Key = String
    public typealias Value = AnimationResource
}

extension AnimationLibraryComponent {
    @available(macOS 27.0, *)
    public init(animations: [String: AnimationResource], automaticallyPlaysDefaultAnimation: Bool) {
        self.init(animations: animations)
        _tocarPadrao = automaticallyPlaysDefaultAnimation
    }

    @available(macOS 27.0, *)
    public init(automaticallyPlaysDefaultAnimation: Bool) {
        self.init()
        _tocarPadrao = automaticallyPlaysDefaultAnimation
    }

    @available(macOS 27.0, *)
    public var automaticallyPlaysDefaultAnimation: Bool { _tocarPadrao }
}

// MARK: - AnimationPlaybackController

/// as reproduções em andamento de cada entidade
@MainActor internal var _rkReproducoes: [UInt64: [AnimationPlaybackController]] = [:]
/// o relógio padrão gravado em cada entidade (sem reter: o relógio pode não ser um objeto Swift)
@MainActor internal var _rkRelogios: [UInt64: Unmanaged<AnyObject>] = [:]

internal enum _RKEstadoReproducao {
    case tocando
    case pausado
    case parado
    case completo
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@preconcurrency @MainActor public class AnimationPlaybackController: Hashable {
    nonisolated internal let _rkID: UInt64
    internal let _definicao: any AnimationDefinition
    internal var _estado: _RKEstadoReproducao
    internal var _tempo: TimeInterval = 0
    internal var _velocidade: Float = 1
    internal var _mistura: Float = 1
    internal var _misturaAlvo: Float = 1
    internal var _rampa: TimeInterval = 0
    internal var _relogio: Unmanaged<AnyObject>?
    internal var _passo: UInt64?
    internal var _ciclo = 0
    internal var _camada: Int
    internal var _pararAoZerar = false
    internal let _bases = _RKBases()

    public var __identifier: __AnimationPlaybackTokenRef { __AnimationPlaybackTokenRef(core: _rkID) }

    public internal(set) weak var entity: Entity?

    internal init(_definicao: any AnimationDefinition, entidade: Entity?, estado: _RKEstadoReproducao, camada: Int) {
        _rkID = _rkNovoID()
        self._definicao = _definicao
        entity = entidade
        _estado = estado
        _camada = camada
    }

    public var isPaused: Bool { _estado == .pausado }

    public var isComplete: Bool { _estado == .completo }

    nonisolated public static func == (lhs: AnimationPlaybackController, rhs: AnimationPlaybackController) -> Bool { lhs._rkID == rhs._rkID }

    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(_rkID) }

    public func pause() {
        guard _estado == .tocando else { return }
        _estado = .pausado
    }

    public func resume() {
        guard _estado == .pausado else { return }
        _estado = .tocando
        _rkLigar()
    }

    /// parar devolve o alvo ao valor de base e emite PlaybackTerminated
    public func stop() {
        _rkTerminar(restaurar: true)
    }

    // MARK: internos

    internal func _rkLigar() {
        guard _passo == nil else { return }
        _passo = _RKMotor.compartilhado.adicionar { [weak self] dt in
            guard let self else { return false }
            return self._rkAvancar(dt)
        }
    }

    internal func _rkDesligar() {
        if let p = _passo { _RKMotor.compartilhado.remover(p) }
        _passo = nil
    }

    internal func _rkSair() {
        _rkDesligar()
        if let e = entity { _rkReproducoes[e._rkID]?.removeAll { $0 === self } }
    }

    internal func _rkTerminar(restaurar: Bool) {
        guard _estado == .tocando || _estado == .pausado else { return }
        _estado = .parado
        if restaurar { _bases.restaurar() } else { _bases.fixar() }
        _rkSair()
        _rkEmitir(AnimationEvents.PlaybackTerminated(playbackController: self), entidade: entity)
    }

    /// grava o valor no tempo atual sem avançar
    @discardableResult
    internal func _rkAvaliarAgora() -> (ativa: Bool, ciclo: Int) {
        guard let e = entity else { return (false, 0) }
        return _rkAvaliar(_definicao, tempo: _tempo, em: e, bases: _bases, peso: Double(_mistura))
    }

    /// um quadro: avança o tempo, a rampa de mistura, aplica e trata o fim e as voltas
    internal func _rkAvancar(_ dt: TimeInterval) -> Bool {
        guard entity != nil else {
            _estado = .parado
            _passo = nil
            return false
        }
        switch _estado {
        case .pausado: return true
        case .parado, .completo:
            _passo = nil
            return false
        case .tocando: break
        }
        _tempo += dt * Double(_velocidade)
        if _rampa > 0, _mistura != _misturaAlvo {
            let passo = Float(dt / _rampa)
            _mistura = _mistura < _misturaAlvo ? Swift.min(_misturaAlvo, _mistura + passo) : Swift.max(_misturaAlvo, _mistura - passo)
        }
        if _pararAoZerar, _mistura <= 0 {
            _passo = nil
            _rkTerminar(restaurar: true)
            return false
        }
        let (ativa, ciclo) = _rkAvaliarAgora()
        if ciclo > _ciclo {
            _ciclo = ciclo
            _rkEmitir(AnimationEvents.PlaybackLooped(playbackController: self), entidade: entity)
        }
        guard ativa else {
            _estado = .completo
            if !_definicao.fillMode.contains(.forwards) { _bases.restaurar() }
            _passo = nil
            if let e = entity { _rkReproducoes[e._rkID]?.removeAll { $0 === self } }
            _rkEmitir(AnimationEvents.PlaybackCompleted(playbackController: self), entidade: entity)
            return false
        }
        return true
    }

    nonisolated public var hashValue: Int {
        var h = Hasher()
        h.combine(_rkID)
        return h.finalize()
    }
}

@available(macOS 12.0, *)
extension AnimationPlaybackController {
    public var isValid: Bool { entity != nil && (_estado == .tocando || _estado == .pausado) }

    public var isPlaying: Bool { _estado == .tocando }

    public var isStopped: Bool { _estado == .parado || _estado == .completo }

    public var speed: Float {
        get { _velocidade }
        set { _velocidade = newValue }
    }

    /// o tempo da reprodução em segundos; gravar busca esse instante e aplica o valor
    public var time: TimeInterval {
        get { _tempo }
        set {
            _tempo = Swift.max(0, newValue)
            if _estado == .tocando || _estado == .pausado { _rkAvaliarAgora() }
        }
    }

    public var blendFactor: Float {
        get { _mistura }
        set {
            _mistura = Swift.max(0, Swift.min(1, newValue))
            _misturaAlvo = _mistura
            _rampa = 0
        }
    }

    public var duration: TimeInterval { _rkDuracaoReal(_definicao) }

    public var clock: AnyObject {
        get {
            if let r = _relogio { return r.takeUnretainedValue() }
            if let e = entity { return e.defaultAnimationClock }
            return _RKRelogioHost.compartilhado
        }
        set { _relogio = Unmanaged.passUnretained(newValue) }
    }
}

extension AnimationPlaybackController {
    /// desce a mistura até zero no tempo pedido e então para
    public func stop(blendOutDuration: TimeInterval) {
        guard blendOutDuration > 0, _estado == .tocando else {
            stop()
            return
        }
        _misturaAlvo = 0
        _rampa = blendOutDuration
        _pararAoZerar = true
    }
}

extension AnimationPlaybackController: Observation.Observable {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AnimationPlaybackController: Sendable {}

// MARK: - Entity: tocar animações

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    /// as animações da biblioteca da entidade, com e sem chave
    public var availableAnimations: [AnimationResource] {
        guard let lib = _rkLer(AnimationLibraryComponent.self) else { return [] }
        return lib.animations._itens.map { $0.value } + lib._semChave
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    @available(macOS, deprecated, introduced: 10.15, message: "Use playAnimation functions that take an AnimationResource instead of a name.")
    @discardableResult
    public func playAnimation(named animationName: String, transitionDuration: TimeInterval = 0, startsPaused: Bool = false, recursive: Bool = true) -> AnimationPlaybackController {
        if let achou = _rkProcurarAnimacao(animationName, recursivo: recursive) {
            let (alvo, recurso) = achou
            return alvo.playAnimation(recurso, transitionDuration: transitionDuration, startsPaused: startsPaused)
        }
        // sem animação com esse nome o controlador já nasce inválido, como no RealityKit
        return AnimationPlaybackController(_definicao: AnimationGroup(group: []), entidade: self, estado: .parado, camada: 0)
    }

    @discardableResult
    public func playAnimation(_ animation: AnimationResource, transitionDuration: TimeInterval, startsPaused: Bool) -> AnimationPlaybackController {
        _rkTocar(animation, transicao: transitionDuration, camadaExtra: 0, pausada: startsPaused, relogio: nil, passagem: .default)
    }

    public func stopAllAnimations(recursive: Bool = true) {
        for c in _rkReproducoes[_rkID] ?? [] { c.stop() }
        _rkReproducoes[_rkID] = nil
        if recursive { for f in _rkFilhos { f.stopAllAnimations(recursive: true) } }
    }

    internal func _rkProcurarAnimacao(_ nome: String, recursivo: Bool) -> (Entity, AnimationResource)? {
        if let lib = _rkLer(AnimationLibraryComponent.self) {
            if let r = lib.animations[nome] { return (self, r) }
            if let r = (lib.animations._itens.map { $0.value } + lib._semChave).first(where: { $0.name == nome || $0._definicao.name == nome }) {
                return (self, r)
            }
        }
        guard recursivo else { return nil }
        for f in _rkFilhos {
            if let achou = f._rkProcurarAnimacao(nome, recursivo: true) { return achou }
        }
        return nil
    }

    internal func _rkTocar(_ recurso: AnimationResource, transicao: TimeInterval, camadaExtra: Int, pausada: Bool,
                           relogio: AnyObject?, passagem: AnimationHandoffType) -> AnimationPlaybackController {
        let camada = Int(recurso._definicao.blendLayer) + camadaExtra
        let atuais = _rkReproducoes[_rkID] ?? []
        switch passagem._tipo {
        case .compor:
            break
        case .parar:
            for c in atuais { c._rkTerminar(restaurar: true) }
        case .substituir(let todas):
            for c in atuais where todas || c._camada == camada { c._rkTerminar(restaurar: true) }
        case .capturarESubstituir(let todas):
            for c in atuais where todas || c._camada == camada { c._rkTerminar(restaurar: false) }
        }
        let c = AnimationPlaybackController(_definicao: recurso._definicao, entidade: self, estado: pausada ? .pausado : .tocando, camada: camada)
        if let relogio { c._relogio = Unmanaged.passUnretained(relogio) }
        if transicao > 0 {
            c._mistura = 0
            c._misturaAlvo = 1
            c._rampa = transicao
        }
        _rkReproducoes[_rkID, default: []].append(c)
        c._rkAvaliarAgora()
        if !pausada { c._rkLigar() }
        _rkEmitir(AnimationEvents.PlaybackStarted(playbackController: c), entidade: self)
        return c
    }
}

@available(macOS 12.0, *)
extension Entity {
    @discardableResult
    public func playAnimation(_ animation: AnimationResource, transitionDuration: TimeInterval = 0, blendLayerOffset: Int = 0, separateAnimatedValue: Bool = false, startsPaused: Bool = false, clock: AnyObject? = nil) -> AnimationPlaybackController {
        _rkTocar(animation, transicao: transitionDuration, camadaExtra: blendLayerOffset, pausada: startsPaused, relogio: clock, passagem: .default)
    }

    public var defaultAnimationClock: AnyObject {
        get { _rkRelogios[_rkID]?.takeUnretainedValue() ?? _RKRelogioHost.compartilhado }
        set { _rkRelogios[_rkID] = Unmanaged.passUnretained(newValue) }
    }
}

@available(macOS 15.0, *)
extension Entity {
    @discardableResult
    public func playAnimation(_ animation: AnimationResource, transitionDuration: TimeInterval = 0, blendLayerOffset: Int = 0, separateAnimatedValue: Bool = false, startsPaused: Bool = false, clock: AnyObject? = nil, handoffType: AnimationHandoffType = .default) -> AnimationPlaybackController {
        _rkTocar(animation, transicao: transitionDuration, camadaExtra: blendLayerOffset, pausada: startsPaused, relogio: clock, passagem: handoffType)
    }
}

// MARK: - HasTransform.move(to:relativeTo:duration:timingFunction:)

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasTransform {
    @discardableResult
    public func move(to target: Transform, relativeTo referenceEntity: Entity?, duration: TimeInterval, timingFunction: AnimationTimingFunction = .default) -> AnimationPlaybackController {
        move(to: target.matrix, relativeTo: referenceEntity, duration: duration, timingFunction: timingFunction)
    }

    /// o destino é convertido para o espaço do pai e a entidade vai até lá numa FromToByAnimation que fica no fim
    @discardableResult
    public func move(to target: simd_float4x4, relativeTo referenceEntity: Entity?, duration: TimeInterval, timingFunction: AnimationTimingFunction = .default) -> AnimationPlaybackController {
        let antes = transform
        move(to: target, relativeTo: referenceEntity)
        let destino = transform
        transform = antes
        let def = FromToByAnimation<Transform>(from: antes, to: destino, duration: Swift.max(0, duration), timing: timingFunction,
                                               bindTarget: .transform, fillMode: .forwards)
        let recurso = AnimationResource(_definicao: def, nome: nil)
        return _rkTocar(recurso, transicao: 0, camadaExtra: 0, pausada: false, relogio: nil, passagem: .replace(applyToAllLayers: false))
    }
}
