// mOS — RealityFoundation, onda 9: cinemática inversa (macOS 15). IKRig (a definição: juntas, limites e restrições),
// IKResource e IKSolverDefinition, e IKComponent com os solucionadores, juntas e restrições de execução. Assinaturas do
// .swiftinterface do SDK; os valores padrão (120 iterações, pesos 1, profundidade de influência Int.max, limites de
// ±2π) foram conferidos no RealityKit do macOS. Como no macOS, IKComponent(resource:) nasce sem solucionadores: eles
// são criados quando a cena roda o componente.
import Foundation
import simd

internal let _rkTravaIK = _RKTrava()
nonisolated(unsafe) internal var _rkProximoIK = 1

internal func _rkNovoIDIK() -> Int {
    _rkTravaIK.com {
        defer { _rkProximoIK += 1 }
        return _rkProximoIK
    }
}

// MARK: - IKRig

public struct IKRig {
    public var maxIterations: Int
    public var globalFkWeight: Float
    public var globalLimitsWeight: Float
    public var joints: IKRig.JointCollection
    public var constraints: IKRig.ConstraintsCollection

    public init(for skeleton: MeshResource.Skeleton) throws {
        guard !skeleton.joints.isEmpty else { throw _RKErro("IKRig: o esqueleto \(skeleton.id) não tem juntas") }
        var juntas: [Joint] = []
        for (i, j) in skeleton.joints.enumerated() {
            var pai: Joint.ID?
            if let p = j.parentIndex {
                guard p >= 0, p < i else { throw _RKErro("IKRig: a junta \(j.name) aponta para um pai inválido (\(p))") }
                pai = juntas[p].id
            }
            juntas.append(Joint(name: j.name, parentID: pai, restTransform: j.restPoseTransform))
        }
        maxIterations = 120
        globalFkWeight = 1
        globalLimitsWeight = 1
        joints = JointCollection(_rkItens: juntas)
        constraints = ConstraintsCollection([])
    }

    public struct Joint: Identifiable {
        public struct ID: Hashable, Equatable {
            internal let _rkValor: Int
        }

        public init(name: String, parentID: IKRig.Joint.ID? = nil, restTransform: Transform = .identity) {
            _rkID = ID(_rkValor: _rkNovoIDIK())
            self.name = name
            self.parentID = parentID
            self.restTransform = restTransform
            active = true
            fkWeightPerAxis = SIMD3<Float>(repeating: 1)
            rotationStiffness = .zero
            limits = nil
        }

        internal let _rkID: IKRig.Joint.ID
        public var id: IKRig.Joint.ID { _rkID }
        public let name: String
        public var parentID: IKRig.Joint.ID?
        public var restTransform: Transform
        public var active: Bool
        public var fkWeightPerAxis: SIMD3<Float>
        public var rotationStiffness: SIMD3<Float>
        public var limits: IKRig.Joint.LimitsDefinition?

        public struct LimitsDefinition {
            public enum Axis {
                case x
                case y
                case z
            }
            public var weight: Float
            public var boneAxis: IKRig.Joint.LimitsDefinition.Axis
            public var minimumAngles: SIMD3<Float>
            public var maximumAngles: SIMD3<Float>
            public init(weight: Float = 1.0, boneAxis: IKRig.Joint.LimitsDefinition.Axis = .x, minimumAngles: SIMD3<Float> = [-2.0 * .pi, -2.0 * .pi, -2.0 * .pi], maximumAngles: SIMD3<Float> = [2.0 * .pi, 2.0 * .pi, 2.0 * .pi]) {
                self.weight = weight
                self.boneAxis = boneAxis
                self.minimumAngles = minimumAngles
                self.maximumAngles = maximumAngles
            }
        }
    }

    public struct Constraint: Identifiable {
        public struct ID: Hashable, Equatable {
            internal let _rkValor: Int
        }

        internal let _rkID: IKRig.Constraint.ID
        public var id: IKRig.Constraint.ID { _rkID }
        public var name: String
        public var jointName: String
        public var offset: Transform
        public var positionDemand: IKRig.Constraint.IKPositionDemand?
        public var orientationDemand: IKRig.Constraint.IKOrientationDemand?

        internal init(_nome: String, junta: String, posicao: IKPositionDemand?, orientacao: IKOrientationDemand?) {
            _rkID = ID(_rkValor: _rkNovoIDIK())
            name = _nome
            jointName = junta
            offset = .identity
            positionDemand = posicao
            orientationDemand = orientacao
        }

        public struct IKPositionDemand {
            public init() {
                mode = .reach
                influenceDepthMaxJointCount = Int.max
                weight = SIMD3<Float>(repeating: 1)
            }
            public enum Mode {
                case reach
                case poleVector
            }
            public var mode: IKRig.Constraint.IKPositionDemand.Mode
            public var influenceDepthMaxJointCount: Int
            public var weight: SIMD3<Float>
        }

        public struct IKOrientationDemand {
            public init() {
                mode = .orientation
                influenceDepthMaxJointCount = Int.max
                weight = SIMD3<Float>(repeating: 1)
            }
            public enum Mode {
                case orientation
                case additiveLookAt(targetAxis: SIMD3<Float>)
                case absoluteLookAt(targetAxis: SIMD3<Float>)
            }
            public var mode: IKRig.Constraint.IKOrientationDemand.Mode
            public var influenceDepthMaxJointCount: Int
            public var weight: SIMD3<Float>
        }

        internal static func _rkPosicao(_ peso: SIMD3<Float>) -> IKPositionDemand {
            var d = IKPositionDemand()
            d.weight = peso
            return d
        }

        internal static func _rkOrientacao(_ modo: IKOrientationDemand.Mode, _ peso: SIMD3<Float>) -> IKOrientationDemand {
            var d = IKOrientationDemand()
            d.mode = modo
            d.weight = peso
            return d
        }

        public static func point(named name: String, on jointName: String, positionWeight: SIMD3<Float> = [1, 1, 1]) -> IKRig.Constraint {
            Constraint(_nome: name, junta: jointName, posicao: _rkPosicao(positionWeight), orientacao: nil)
        }

        public static func orient(named name: String, on jointName: String, orientationWeight: SIMD3<Float> = [1, 1, 1]) -> IKRig.Constraint {
            Constraint(_nome: name, junta: jointName, posicao: nil, orientacao: _rkOrientacao(.orientation, orientationWeight))
        }

        public static func parent(named name: String, on jointName: String, positionWeight: SIMD3<Float> = [1, 1, 1], orientationWeight: SIMD3<Float> = [1, 1, 1]) -> IKRig.Constraint {
            Constraint(_nome: name, junta: jointName, posicao: _rkPosicao(positionWeight), orientacao: _rkOrientacao(.orientation, orientationWeight))
        }

        public static func lookAtAdditive(named name: String, on jointName: String, lookingAlong targetAxis: SIMD3<Float>, orientationWeight: SIMD3<Float> = [1, 1, 1]) -> IKRig.Constraint {
            Constraint(_nome: name, junta: jointName, posicao: nil, orientacao: _rkOrientacao(.additiveLookAt(targetAxis: targetAxis), orientationWeight))
        }

        public static func lookAtAbsolute(named name: String, on jointName: String, lookingAlong targetAxis: SIMD3<Float>, orientationWeight: SIMD3<Float> = [1, 1, 1]) -> IKRig.Constraint {
            Constraint(_nome: name, junta: jointName, posicao: nil, orientacao: _rkOrientacao(.absoluteLookAt(targetAxis: targetAxis), orientationWeight))
        }
    }

    public struct JointCollection: Collection, Sequence {
        public typealias Element = IKRig.Joint
        internal var _rkItens: [IKRig.Joint]

        public subscript(id: IKRig.JointCollection.Element.ID) -> IKRig.JointCollection.Element? {
            get { _rkItens.first { $0.id == id } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.id == id }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public subscript(name: String) -> IKRig.JointCollection.Element? {
            get { _rkItens.first { $0.name == name } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.name == name }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        /// aplica a atualização a cada descendente da junta (e a ela, com inclusive)
        public mutating func forEach(descendantOf rootJointName: String, inclusive: Bool = false, update: (inout IKRig.JointCollection.Element) -> Void) {
            guard let raiz = _rkItens.first(where: { $0.name == rootJointName }) else { return }
            var ramo: Set<IKRig.Joint.ID> = [raiz.id]
            for i in _rkItens.indices {
                let j = _rkItens[i]
                if j.id == raiz.id {
                    if inclusive { update(&_rkItens[i]) }
                    continue
                }
                if let p = j.parentID, ramo.contains(p) {
                    ramo.insert(j.id)
                    update(&_rkItens[i])
                }
            }
        }

        public var count: Int { _rkItens.count }
        public var isEmpty: Bool { _rkItens.isEmpty }
        public func contains(_ id: IKRig.JointCollection.Element.ID) -> Bool { _rkItens.contains { $0.id == id } }

        @discardableResult
        public mutating func set(_ newValue: IKRig.JointCollection.Element) -> IKRig.JointCollection.Element? {
            if let i = _rkItens.firstIndex(where: { $0.id == newValue.id }) {
                let velho = _rkItens[i]
                _rkItens[i] = newValue
                return velho
            }
            _rkItens.append(newValue)
            return nil
        }

        public typealias Index = Int
        public var startIndex: IKRig.JointCollection.Index { _rkItens.startIndex }
        public var endIndex: IKRig.JointCollection.Index { _rkItens.endIndex }

        public subscript(position: IKRig.JointCollection.Index) -> IKRig.JointCollection.Element {
            get { _rkItens[position] }
            set { _rkItens[position] = newValue }
            _modify { yield &_rkItens[position] }
        }

        public func index(after: IKRig.JointCollection.Index) -> IKRig.JointCollection.Index { after + 1 }

        public struct Iterator: IteratorProtocol {
            internal var _rkIt: IndexingIterator<[IKRig.Joint]>
            public mutating func next() -> IKRig.JointCollection.Element? { _rkIt.next() }
            public typealias Element = IKRig.JointCollection.Element
        }

        public __consuming func makeIterator() -> IKRig.JointCollection.Iterator { Iterator(_rkIt: _rkItens.makeIterator()) }
        public typealias Indices = DefaultIndices<IKRig.JointCollection>
        public typealias SubSequence = Slice<IKRig.JointCollection>
    }

    public struct ConstraintsCollection: Collection, Sequence, ExpressibleByArrayLiteral {
        public typealias Element = IKRig.Constraint
        internal var _rkItens: [IKRig.Constraint]

        public init(_ elements: [IKRig.ConstraintsCollection.Element]) { _rkItens = elements }

        public subscript(name: String) -> IKRig.ConstraintsCollection.Element? {
            get { _rkItens.first { $0.name == name } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.name == name }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public subscript(id: IKRig.ConstraintsCollection.Element.ID) -> IKRig.ConstraintsCollection.Element? {
            get { _rkItens.first { $0.id == id } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.id == id }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public var count: Int { _rkItens.count }
        public var isEmpty: Bool { _rkItens.isEmpty }
        public func contains(_ id: IKRig.ConstraintsCollection.Element.ID) -> Bool { _rkItens.contains { $0.id == id } }

        @discardableResult
        public mutating func set(_ newValue: IKRig.ConstraintsCollection.Element) -> IKRig.ConstraintsCollection.Element? {
            if let i = _rkItens.firstIndex(where: { $0.id == newValue.id }) {
                let velho = _rkItens[i]
                _rkItens[i] = newValue
                return velho
            }
            _rkItens.append(newValue)
            return nil
        }

        public typealias Index = Int
        public var startIndex: IKRig.ConstraintsCollection.Index { _rkItens.startIndex }
        public var endIndex: IKRig.ConstraintsCollection.Index { _rkItens.endIndex }

        public subscript(position: IKRig.ConstraintsCollection.Index) -> IKRig.ConstraintsCollection.Element {
            get { _rkItens[position] }
            set { _rkItens[position] = newValue }
            _modify { yield &_rkItens[position] }
        }

        public func index(after: IKRig.ConstraintsCollection.Index) -> IKRig.ConstraintsCollection.Index { after + 1 }

        public struct Iterator: IteratorProtocol {
            internal var _rkIt: IndexingIterator<[IKRig.Constraint]>
            public mutating func next() -> IKRig.ConstraintsCollection.Element? { _rkIt.next() }
            public typealias Element = IKRig.ConstraintsCollection.Element
        }

        public __consuming func makeIterator() -> IKRig.ConstraintsCollection.Iterator { Iterator(_rkIt: _rkItens.makeIterator()) }
        public typealias ArrayLiteralElement = IKRig.ConstraintsCollection.Element
        public init(arrayLiteral elements: IKRig.ConstraintsCollection.Element...) { _rkItens = elements }
        public typealias Indices = DefaultIndices<IKRig.ConstraintsCollection>
        public typealias SubSequence = Slice<IKRig.ConstraintsCollection>
    }
}

// MARK: - IKSolverDefinition e IKResource

public struct IKSolverDefinition: Identifiable {
    public typealias ID = Int
    public let id: IKSolverDefinition.ID
    public var rigDefinition: IKRig
    public init(id: IKSolverDefinition.ID, rig: IKRig) {
        self.id = id
        rigDefinition = rig
    }
}

public class IKResource: Resource, @unchecked Sendable {
    internal let _rkDefinicoes: [IKSolverDefinition]

    internal init(_definicoes: [IKSolverDefinition]) { _rkDefinicoes = _definicoes }

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    public var solverDefinitions: [IKSolverDefinition] { _rkDefinicoes }

    /// confere o rig como o RealityKit: cada restrição aponta para uma junta que existe, e cada junta tem no máximo uma
    convenience public init(rig: IKRig) throws {
        guard !rig.joints.isEmpty else { throw _RKErro("IKResource: o rig não tem juntas") }
        var usadas: Set<String> = []
        for c in rig.constraints {
            guard rig.joints[c.jointName] != nil else { throw _RKErro("IKResource: a restrição \(c.name) aponta para a junta inexistente \(c.jointName)") }
            guard usadas.insert(c.jointName).inserted else { throw _RKErro("IKResource: a junta \(c.jointName) já tem uma restrição") }
        }
        self.init(_definicoes: [IKSolverDefinition(id: _rkNovoIDIK(), rig: rig)])
    }
}

// MARK: - IKComponent

public struct IKComponent: Component {
    public var resource: IKResource?
    public var solvers: IKComponent.SolverCollection

    public init(resource: IKResource?) {
        self.resource = resource
        solvers = SolverCollection(_rkItens: [])
    }

    public class Solver: Identifiable {
        public struct ID: Hashable, Equatable {
            internal let _rkValor: Int
        }

        internal let _rkID: IKComponent.Solver.ID
        internal var _rkIteracoes: Int
        internal var _rkPesoFK: Float
        internal let _rkDefinicao: IKRig

        public var id: IKComponent.Solver.ID { _rkID }

        public var maxIterations: Int {
            get { _rkIteracoes }
            set { _rkIteracoes = Swift.max(1, newValue) }
        }

        public var globalFkWeight: Float {
            get { _rkPesoFK }
            set { _rkPesoFK = Swift.max(0, Swift.min(1, newValue)) }
        }

        /// volta juntas e restrições ao estado da definição
        public func reset() {
            _rkIteracoes = _rkDefinicao.maxIterations
            _rkPesoFK = _rkDefinicao.globalFkWeight
            for j in joints { j._rkRestaurar(_rkDefinicao) }
            for c in constraints { c._rkRestaurar(_rkDefinicao) }
        }

        public var joints: IKComponent.JointCollection
        public var constraints: IKComponent.ConstraintCollection

        internal init(_definicao: IKSolverDefinition) {
            _rkID = ID(_rkValor: _definicao.id)
            _rkDefinicao = _definicao.rigDefinition
            _rkIteracoes = _definicao.rigDefinition.maxIterations
            _rkPesoFK = _definicao.rigDefinition.globalFkWeight
            let js = _definicao.rigDefinition.joints.map { Joint(_definicao: $0) }
            joints = JointCollection(_rkItens: js)
            constraints = ConstraintCollection(_rkItens: _definicao.rigDefinition.constraints.compactMap { c in
                guard let j = _definicao.rigDefinition.joints[c.jointName] else { return nil }
                return Constraint(_definicao: c, junta: j.id)
            })
        }

        deinit {}
    }

    public class Joint: Identifiable {
        public typealias ID = IKRig.Joint.ID
        final public let id: IKComponent.Joint.ID
        internal let _rkNome: String
        internal var _rkPesoFK: SIMD3<Float>
        internal var _rkRigidez: SIMD3<Float>

        public var name: String { _rkNome }

        public var fkWeightPerAxis: SIMD3<Float> {
            get { _rkPesoFK }
            set { _rkPesoFK = simd_clamp(newValue, .zero, SIMD3<Float>(repeating: 1)) }
        }

        public var rotationStiffness: SIMD3<Float> {
            get { _rkRigidez }
            set { _rkRigidez = simd_max(newValue, .zero) }
        }

        internal init(_definicao: IKRig.Joint) {
            id = _definicao.id
            _rkNome = _definicao.name
            _rkPesoFK = _definicao.fkWeightPerAxis
            _rkRigidez = _definicao.rotationStiffness
        }

        internal func _rkRestaurar(_ rig: IKRig) {
            guard let d = rig.joints[id] else { return }
            _rkPesoFK = d.fkWeightPerAxis
            _rkRigidez = d.rotationStiffness
        }

        deinit {}
    }

    public class Constraint: Identifiable {
        public typealias ID = IKRig.Constraint.ID

        public struct DemandOptions: OptionSet {
            public let rawValue: UInt
            public init(rawValue: UInt) { self.rawValue = rawValue }
            public typealias ArrayLiteralElement = IKComponent.Constraint.DemandOptions
            public typealias Element = IKComponent.Constraint.DemandOptions
            public typealias RawValue = UInt
        }

        final public let id: IKComponent.Constraint.ID
        internal let _rkNome: String
        internal let _rkJunta: IKComponent.Joint.ID
        internal let _rkDemandas: DemandOptions
        internal var _rkAlvo: Transform = .identity
        internal var _rkDeslocamento: Transform
        internal var _rkOlhar: SIMD3<Float> = .zero
        internal var _rkSobreposicao: (position: Float, rotation: Float) = (0, 0)

        public var name: String { _rkNome }
        public var jointID: IKComponent.Joint.ID { _rkJunta }
        /// bit 0: posição; bit 1: orientação
        public var demands: IKComponent.Constraint.DemandOptions { _rkDemandas }

        public var target: Transform {
            get { _rkAlvo }
            set { _rkAlvo = newValue }
        }

        public var offset: Transform {
            get { _rkDeslocamento }
            set { _rkDeslocamento = newValue }
        }

        public var lookAtTargetPosition: SIMD3<Float> {
            get { _rkOlhar }
            set { _rkOlhar = newValue }
        }

        /// quanto a animação vence a restrição, de 0 a 1 em cada canal
        public var animationOverrideWeight: (position: Float, rotation: Float) {
            get { _rkSobreposicao }
            set { _rkSobreposicao = (Swift.max(0, Swift.min(1, newValue.position)), Swift.max(0, Swift.min(1, newValue.rotation))) }
        }

        internal init(_definicao: IKRig.Constraint, junta: IKComponent.Joint.ID) {
            id = _definicao.id
            _rkNome = _definicao.name
            _rkJunta = junta
            var d: DemandOptions = []
            if _definicao.positionDemand != nil { d.insert(DemandOptions(rawValue: 1 << 0)) }
            if _definicao.orientationDemand != nil { d.insert(DemandOptions(rawValue: 1 << 1)) }
            _rkDemandas = d
            _rkDeslocamento = _definicao.offset
        }

        internal func _rkRestaurar(_ rig: IKRig) {
            _rkAlvo = .identity
            _rkOlhar = .zero
            _rkSobreposicao = (0, 0)
            if let d = rig.constraints[id] { _rkDeslocamento = d.offset }
        }

        deinit {}
    }

    public struct SolverCollection: Collection, Sequence {
        public typealias Element = IKComponent.Solver
        internal var _rkItens: [IKComponent.Solver]

        public subscript(id: IKComponent.SolverCollection.Element.ID) -> IKComponent.SolverCollection.Element? {
            get { _rkItens.first { $0.id == id } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.id == id }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public var count: Int { _rkItens.count }
        public var isEmpty: Bool { _rkItens.isEmpty }
        public func contains(_ id: IKComponent.SolverCollection.Element.ID) -> Bool { _rkItens.contains { $0.id == id } }

        @discardableResult
        public mutating func set(_ newValue: IKComponent.SolverCollection.Element) -> IKComponent.SolverCollection.Element? {
            if let i = _rkItens.firstIndex(where: { $0.id == newValue.id }) {
                let velho = _rkItens[i]
                _rkItens[i] = newValue
                return velho
            }
            _rkItens.append(newValue)
            return nil
        }

        public typealias Index = Int
        public var startIndex: IKComponent.SolverCollection.Index { _rkItens.startIndex }
        public var endIndex: IKComponent.SolverCollection.Index { _rkItens.endIndex }

        public subscript(position: IKComponent.SolverCollection.Index) -> IKComponent.SolverCollection.Element {
            get { _rkItens[position] }
            set { _rkItens[position] = newValue }
            _modify { yield &_rkItens[position] }
        }

        public func index(after: IKComponent.SolverCollection.Index) -> IKComponent.SolverCollection.Index { after + 1 }

        public struct Iterator: IteratorProtocol {
            internal var _rkIt: IndexingIterator<[IKComponent.Solver]>
            public mutating func next() -> IKComponent.SolverCollection.Element? { _rkIt.next() }
            public typealias Element = IKComponent.SolverCollection.Element
        }

        public __consuming func makeIterator() -> IKComponent.SolverCollection.Iterator { Iterator(_rkIt: _rkItens.makeIterator()) }
        public typealias Indices = DefaultIndices<IKComponent.SolverCollection>
        public typealias SubSequence = Slice<IKComponent.SolverCollection>
    }

    public struct JointCollection: Collection, Sequence {
        public typealias Element = IKComponent.Joint
        internal var _rkItens: [IKComponent.Joint]

        public subscript(id: IKComponent.JointCollection.Element.ID) -> IKComponent.JointCollection.Element? {
            get { _rkItens.first { $0.id == id } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.id == id }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public subscript(name: String) -> IKComponent.JointCollection.Element? {
            get { _rkItens.first { $0.name == name } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.name == name }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public var count: Int { _rkItens.count }
        public var isEmpty: Bool { _rkItens.isEmpty }
        public func contains(_ id: IKComponent.JointCollection.Element.ID) -> Bool { _rkItens.contains { $0.id == id } }

        @discardableResult
        public mutating func set(_ newValue: IKComponent.JointCollection.Element) -> IKComponent.JointCollection.Element? {
            if let i = _rkItens.firstIndex(where: { $0.id == newValue.id }) {
                let velho = _rkItens[i]
                _rkItens[i] = newValue
                return velho
            }
            _rkItens.append(newValue)
            return nil
        }

        public typealias Index = Int
        public var startIndex: IKComponent.JointCollection.Index { _rkItens.startIndex }
        public var endIndex: IKComponent.JointCollection.Index { _rkItens.endIndex }

        public subscript(position: IKComponent.JointCollection.Index) -> IKComponent.JointCollection.Element {
            get { _rkItens[position] }
            set { _rkItens[position] = newValue }
            _modify { yield &_rkItens[position] }
        }

        public func index(after: IKComponent.JointCollection.Index) -> IKComponent.JointCollection.Index { after + 1 }

        public struct Iterator: IteratorProtocol {
            internal var _rkIt: IndexingIterator<[IKComponent.Joint]>
            public mutating func next() -> IKComponent.JointCollection.Element? { _rkIt.next() }
            public typealias Element = IKComponent.JointCollection.Element
        }

        public __consuming func makeIterator() -> IKComponent.JointCollection.Iterator { Iterator(_rkIt: _rkItens.makeIterator()) }
        public typealias Indices = DefaultIndices<IKComponent.JointCollection>
        public typealias SubSequence = Slice<IKComponent.JointCollection>
    }

    public struct ConstraintCollection: Collection, Sequence {
        public typealias Element = IKComponent.Constraint
        internal var _rkItens: [IKComponent.Constraint]

        public subscript(id: IKComponent.ConstraintCollection.Element.ID) -> IKComponent.ConstraintCollection.Element? {
            get { _rkItens.first { $0.id == id } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.id == id }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public subscript(name: String) -> IKComponent.ConstraintCollection.Element? {
            get { _rkItens.first { $0.name == name } }
            set {
                if let i = _rkItens.firstIndex(where: { $0.name == name }) {
                    if let v = newValue { _rkItens[i] = v } else { _rkItens.remove(at: i) }
                } else if let v = newValue {
                    _rkItens.append(v)
                }
            }
        }

        public var count: Int { _rkItens.count }
        public var isEmpty: Bool { _rkItens.isEmpty }
        public func contains(_ id: IKComponent.ConstraintCollection.Element.ID) -> Bool { _rkItens.contains { $0.id == id } }

        @discardableResult
        public mutating func set(_ newValue: IKComponent.ConstraintCollection.Element) -> IKComponent.ConstraintCollection.Element? {
            if let i = _rkItens.firstIndex(where: { $0.id == newValue.id }) {
                let velho = _rkItens[i]
                _rkItens[i] = newValue
                return velho
            }
            _rkItens.append(newValue)
            return nil
        }

        public typealias Index = Int
        public var startIndex: IKComponent.ConstraintCollection.Index { _rkItens.startIndex }
        public var endIndex: IKComponent.ConstraintCollection.Index { _rkItens.endIndex }

        public subscript(position: IKComponent.ConstraintCollection.Index) -> IKComponent.ConstraintCollection.Element {
            get { _rkItens[position] }
            set { _rkItens[position] = newValue }
            _modify { yield &_rkItens[position] }
        }

        public func index(after: IKComponent.ConstraintCollection.Index) -> IKComponent.ConstraintCollection.Index { after + 1 }

        public struct Iterator: IteratorProtocol {
            internal var _rkIt: IndexingIterator<[IKComponent.Constraint]>
            public mutating func next() -> IKComponent.ConstraintCollection.Element? { _rkIt.next() }
            public typealias Element = IKComponent.ConstraintCollection.Element
        }

        public __consuming func makeIterator() -> IKComponent.ConstraintCollection.Iterator { Iterator(_rkIt: _rkItens.makeIterator()) }
        public typealias Indices = DefaultIndices<IKComponent.ConstraintCollection>
        public typealias SubSequence = Slice<IKComponent.ConstraintCollection>
    }
}

extension IKComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> IKComponent { _rkLerComponente(coreComponent, IKComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: IKComponent.self) }
}
