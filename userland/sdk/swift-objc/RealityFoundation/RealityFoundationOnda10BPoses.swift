// mOS — RealityFoundation, onda 10 (grupo B): poses de esqueleto (SkeletalPose, SkeletalPoseSet e
// SkeletalPosesComponent). Uma pose é a lista de juntas (nome + Transform); o conjunto guarda as poses em ordem, com
// id único, e a primeira é a padrão, como no componente do macOS.
import Foundation
import simd

public struct SkeletalPose: Identifiable {
    public typealias ID = String

    public var id: SkeletalPose.ID
    internal var _nomes: [String]
    public var jointTransforms: JointTransforms

    /// trocar os nomes redimensiona as transformações: as que sobram são cortadas e as novas juntas entram em repouso
    public var jointNames: [String] {
        get { _nomes }
        set {
            _nomes = newValue
            var t = Array(jointTransforms._itens.prefix(newValue.count))
            while t.count < newValue.count { t.append(.identity) }
            jointTransforms = JointTransforms(t)
        }
    }

    /// a transformação de uma junta pelo nome; como no macOS, só as juntas que a pose já tem mudam
    public subscript(joint: String) -> Transform? {
        get {
            guard let i = _nomes.firstIndex(of: joint), i < jointTransforms.count else { return nil }
            return jointTransforms[i]
        }
        set {
            guard let v = newValue, let i = _nomes.firstIndex(of: joint), i < jointTransforms.count else { return }
            jointTransforms[i] = v
        }
    }

    public init(id: SkeletalPose.ID, from skeleton: MeshResource.Skeleton) {
        self.id = id
        _nomes = skeleton.joints.map(\.name)
        jointTransforms = JointTransforms(skeleton.joints.map(\.restPoseTransform))
    }

    public init(id: SkeletalPose.ID, joints: [(String, JointTransforms.Element)]) {
        self.id = id
        _nomes = joints.map(\.0)
        jointTransforms = JointTransforms(joints.map(\.1))
    }
}

public struct SkeletalPoseSet {
    public typealias Element = SkeletalPose

    internal var _poses: [SkeletalPose]

    public init() { _poses = [] }

    internal init(_poses: [SkeletalPose]) { self._poses = _poses }

    /// a pose padrão é a primeira do conjunto
    public var `default`: SkeletalPoseSet.Element? {
        get { _poses.first }
        set {
            if let v = newValue {
                _poses.removeAll { $0.id == v.id }
                _poses.insert(v, at: 0)
            } else if !_poses.isEmpty {
                _poses.removeFirst()
            }
        }
    }

    public var count: Int { _poses.count }

    public var isEmpty: Bool { _poses.isEmpty }

    public subscript(poseID: SkeletalPose.ID) -> SkeletalPoseSet.Element? {
        get { _poses.first { $0.id == poseID } }
        set {
            if let v = newValue {
                var p = v
                p.id = poseID
                set(p)
            } else {
                _poses.removeAll { $0.id == poseID }
            }
        }
    }

    public func contains(_ poseID: SkeletalPose.ID) -> Bool { _poses.contains { $0.id == poseID } }

    /// põe a pose no conjunto (no lugar da que tem o mesmo id, ou no fim) e devolve a que estava lá
    @discardableResult
    public mutating func set(_ newValue: SkeletalPoseSet.Element) -> SkeletalPoseSet.Element? {
        if let i = _poses.firstIndex(where: { $0.id == newValue.id }) {
            let velha = _poses[i]
            _poses[i] = newValue
            return velha
        }
        _poses.append(newValue)
        return nil
    }
}

extension SkeletalPoseSet: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[SkeletalPose]>

        public mutating func next() -> SkeletalPoseSet.Element? { _base.next() }

        public typealias Element = SkeletalPoseSet.Element
    }

    public func makeIterator() -> SkeletalPoseSet.Iterator { Iterator(_base: _poses.makeIterator()) }
}

extension SkeletalPoseSet: Collection {
    public typealias Index = Int

    public var startIndex: SkeletalPoseSet.Index { _poses.startIndex }

    public var endIndex: SkeletalPoseSet.Index { _poses.endIndex }

    public func index(of poseID: SkeletalPose.ID) -> SkeletalPoseSet.Index? { _poses.firstIndex { $0.id == poseID } }

    public subscript(index: SkeletalPoseSet.Index) -> SkeletalPoseSet.Element {
        get { _poses[index] }
        set { _poses[index] = newValue }
    }

    public func index(after: SkeletalPoseSet.Index) -> SkeletalPoseSet.Index { _poses.index(after: after) }

    public typealias Indices = DefaultIndices<SkeletalPoseSet>
    public typealias SubSequence = Slice<SkeletalPoseSet>
}

public struct SkeletalPosesComponent: Component {
    public var poses: SkeletalPoseSet

    /// como no macOS, as poses entram na ordem dada (a primeira é a padrão)
    public init(poses: [SkeletalPose]) { self.poses = SkeletalPoseSet(_poses: poses) }
}

extension SkeletalPosesComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> SkeletalPosesComponent {
        _rkLerComponente(coreComponent, SkeletalPosesComponent.self)
    }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SkeletalPosesComponent.self) }
}
