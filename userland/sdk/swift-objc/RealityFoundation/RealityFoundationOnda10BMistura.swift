// mOS — RealityFoundation, onda 10 (grupo B): árvores de mistura de animação (macOS 12). BlendWeight, o protocolo
// BlendTreeNode com os nós fonte, mistura e inválido, as funções blend(...) e BlendTreeAnimation. Assinaturas do
// .swiftinterface do SDK. A avaliação usa o mesmo relógio das outras definições (_rkAvaliar): cada fonte grava o seu
// valor, a árvore lê o resultado, combina pelos pesos e grava a mistura no alvo. Nó de mistura normal faz a média
// ponderada (pesos normalizados); o aditivo soma sobre a primeira fonte a diferença de cada uma em relação ao valor de
// base, escalada pelo peso. Peso por parâmetro lê Entity.parameters[nome] (Float) e cai no padrão sem valor gravado.
import Foundation
import simd

// MARK: - BlendWeight

@available(macOS 12.0, *)
public enum BlendWeight: Equatable {
    case value(_: Float)
    case parameter(_: String, defaultWeight: Float = 1.0)
    case bindTarget(_: BindTarget, defaultWeight: Float = 1.0)

    public static func == (lhs: BlendWeight, rhs: BlendWeight) -> Bool {
        switch (lhs, rhs) {
        case (.value(let a), .value(let b)): return a == b
        case (.parameter(let a, let pa), .parameter(let b, let pb)): return a == b && pa == pb
        case (.bindTarget(let a, let pa), .bindTarget(let b, let pb)): return a == b && pa == pb
        default: return false
        }
    }
}

/// o peso no instante: valor fixo, parâmetro da entidade ou um alvo vinculável (Float ou Double)
@MainActor
internal func _rkPesoMistura(_ w: BlendWeight, em e: Entity) -> Float {
    func ler(_ alvo: BindTarget, _ padrao: Float) -> Float {
        guard let (ent, a) = _rkResolver(alvo, em: e) else { return padrao }
        if let f = _rkLerAlvo(a, em: ent, Float.self) { return f }
        if let d = _rkLerAlvo(a, em: ent, Double.self) { return Float(d) }
        return padrao
    }
    switch w {
    case .value(let v): return v
    case .parameter(let nome, let padrao): return ler(.parameter(nome), padrao)
    case .bindTarget(let alvo, let padrao): return ler(alvo, padrao)
    }
}

// MARK: - nós

@available(macOS 12.0, *)
public protocol BlendTreeNode {
    var name: String { get set }
    var weight: BlendWeight { get set }
}

@available(macOS 12.0, *)
public struct BlendTreeSourceNode: BlendTreeNode {
    public init(source: any AnimationDefinition, name: String = "", weight: BlendWeight = .value(1.0)) {
        self.source = source
        self.name = name
        self.weight = weight
    }

    public var source: (any AnimationDefinition)?
    public var name: String
    public var weight: BlendWeight
}

@available(macOS 12.0, *)
public struct BlendTreeBlendNode: BlendTreeNode {
    public init(sources: [any BlendTreeNode], name: String = "", weight: BlendWeight = .value(1.0), isAdditive: Bool = false) {
        self.sources = sources
        self.name = name
        self.weight = weight
        self.isAdditive = isAdditive
    }

    public var sources: [any BlendTreeNode]
    public var isAdditive: Bool
    public var name: String
    public var weight: BlendWeight
}

/// o nó que o RealityKit põe no lugar de um nó que não pôde ser lido de um arquivo: não contribui para a mistura
@available(macOS 12.0, *)
public struct BlendTreeInvalidNode: BlendTreeNode {
    public var name: String
    public var weight: BlendWeight

    internal init(name: String = "", weight: BlendWeight = .value(0)) {
        self.name = name
        self.weight = weight
    }
}

@available(macOS 12.0, *)
public func blend(_ x: any BlendTreeNode, _ y: any BlendTreeNode, name: String = "", isAdditive: Bool = false) -> any BlendTreeNode {
    BlendTreeBlendNode(sources: [x, y], name: name, isAdditive: isAdditive)
}

@available(macOS 12.0, *)
public func blend(sources: [any BlendTreeNode], name: String = "", isAdditive: Bool = false) -> any BlendTreeNode {
    BlendTreeBlendNode(sources: sources, name: name, isAdditive: isAdditive)
}

/// todas as definições das folhas de uma árvore
internal func _rkFontesArvore(_ n: any BlendTreeNode) -> [any AnimationDefinition] {
    switch n {
    case let f as BlendTreeSourceNode: return f.source.map { [$0] } ?? []
    case let m as BlendTreeBlendNode: return m.sources.flatMap { _rkFontesArvore($0) }
    default: return []
    }
}

// MARK: - BlendTreeAnimation

@available(macOS 12.0, *)
public struct BlendTreeAnimation<Value>: AnimationDefinition where Value: AnimatableData {
    public init(_ root: any BlendTreeNode, name: String = "", isAdditive: Bool = false, bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1) {
        self.root = root
        self.name = name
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

    public var root: any BlendTreeNode
    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var isAdditive: Bool
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode

    /// a fonte mais longa da árvore (as que repetem sem fim ficam de fora)
    public var duration: TimeInterval {
        _rkFontesArvore(root).map { _rkDuracaoReal($0) }.filter { $0.isFinite }.max() ?? 0
    }
}

@available(macOS 12.0, *)
extension BlendTreeAnimation: _RKAmostravel {
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        guard let (ent, alvo) = _rkResolver(bindTarget, em: e) else { return }
        let base = bases.base(alvo, em: ent, Value.self)
        if let v = _rkAmostrarNo(root, c: c, em: e, bases: bases, alvo: (ent, alvo), base: base) {
            _rkGravarValor(v, alvo: bindTarget, aditiva: isAdditive, em: e, bases: bases, peso: peso)
        } else if let b = base {
            _rkGravarAlvo(b, alvo, em: ent)
        }
    }

    /// o valor de um nó no tempo c; nil quando o nó não contribui (inválido, sem fonte ou com todos os pesos zerados)
    @MainActor
    internal func _rkAmostrarNo(_ n: any BlendTreeNode, c: TimeInterval, em e: Entity, bases: _RKBases, alvo: (Entity, _RKAlvo), base: Value?) -> Value? {
        switch n {
        case let f as BlendTreeSourceNode:
            guard var fonte = f.source else { return nil }
            fonte.bindTarget = bindTarget
            fonte.fillMode = .both
            _rkAvaliar(fonte, tempo: c, em: e, bases: bases, peso: 1)
            return _rkLerAlvo(alvo.1, em: alvo.0, Value.self)
        case let m as BlendTreeBlendNode:
            var itens: [(v: Value, w: Float)] = []
            for filho in m.sources {
                let w = Swift.max(0, _rkPesoMistura(filho.weight, em: e))
                guard let v = _rkAmostrarNo(filho, c: c, em: e, bases: bases, alvo: alvo, base: base) else { continue }
                itens.append((v, w))
            }
            guard let primeiro = itens.first else { return nil }
            if m.isAdditive {
                // a primeira fonte é a pose; as outras entram como diferença sobre o valor de base, escalada pelo peso
                var acc = primeiro.v
                let ref = base ?? primeiro.v
                for item in itens.dropFirst() where item.w > 0 {
                    let delta = ref.__rk_invertAndCombineForAnimation(with: item.v)
                    let escalada = delta.__rk_animationIdentity.__rk_animationInterpolation(towards: delta, t: Double(item.w))
                    acc = acc.__rk_combineForAnimation(with: escalada)
                }
                return acc
            }
            // média ponderada por interpolações sucessivas: cada fonte entra com w / (soma dos pesos até ela)
            var acc: Value?
            var soma: Float = 0
            for item in itens where item.w > 0 {
                soma += item.w
                if let a = acc { acc = a.__rk_animationInterpolation(towards: item.v, t: Double(item.w / soma)) }
                else { acc = item.v }
            }
            return acc
        default:
            return nil
        }
    }
}
