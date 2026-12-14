// mOS — overlay Swift do Vision: as observações de pose (corpo, mão, animal e corpo em 3D). Os valores brutos dos
// JointName/JointsGroupName são as chaves do libSystem (vision_geom.c), as mesmas das constantes VN*JointName, para
// conversar direto com o VNRecognizedPointsObservation; os grupos são fixos, como no Vision.
// O keypoints (MLMultiArray) fica de fora: o mOS não tem o módulo Swift do CoreML.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia
import simd

/// as juntas reconhecidas de um VNRecognizedPointsObservation, pelas chaves dadas
internal func _vnJuntas<N: RawRepresentable & Hashable>(_ o: VNRecognizedPointsObservation, _ nomes: [N]) -> [N: Joint]
    where N.RawValue == String {
    var r: [N: Joint] = [:]
    for n in nomes {
        var e: NSError? = nil
        if let p = o.recognizedPoint(forKey: _vnNS(n.rawValue), error: &e) { r[n] = Joint(p, nome: n.rawValue) }
    }
    return r
}
internal func _vnNomes<N: RawRepresentable>(_ a: NSArray?) -> [N] where N.RawValue == String {
    _vnStrings(a).compactMap { N(rawValue: $0) }
}

// ---------------------------------------------------------------- corpo humano (2D)

public struct HumanBodyPoseObservation : VisionObservation, PoseProviding {
    public enum JointName : String, Hashable, Sendable, Codable {
        case leftEar = "left_ear_joint"
        case leftEye = "left_eye_joint"
        case rightEar = "right_ear_joint"
        case rightEye = "right_eye_joint"
        case neck = "neck_1_joint"
        case nose = "head_joint"
        case leftShoulder = "left_shoulder_1_joint"
        case leftElbow = "left_forearm_joint"
        case leftWrist = "left_hand_joint"
        case rightShoulder = "right_shoulder_1_joint"
        case rightElbow = "right_forearm_joint"
        case rightWrist = "right_hand_joint"
        case root = "root"
        case leftHip = "left_upLeg_joint"
        case leftKnee = "left_leg_joint"
        case leftAnkle = "left_foot_joint"
        case rightHip = "right_upLeg_joint"
        case rightKnee = "right_leg_joint"
        case rightAnkle = "right_foot_joint"
    }
    public enum JointsGroupName : String, CaseIterable, Hashable, Sendable {
        case face = "VNBLKFACE"
        case torso = "VNBLKTORSO"
        case leftArm = "VNBLKLARM"
        case rightArm = "VNBLKRARM"
        case leftLeg = "VNBLKLLEG"
        case rightLeg = "VNBLKRLEG"
        internal var _juntas: [JointName] {
            switch self {
            case .face: return [.nose, .leftEye, .rightEye, .leftEar, .rightEar]
            case .torso: return [.neck, .leftShoulder, .rightShoulder, .root, .leftHip, .rightHip]
            case .leftArm: return [.leftShoulder, .leftElbow, .leftWrist]
            case .rightArm: return [.rightShoulder, .rightElbow, .rightWrist]
            case .leftLeg: return [.leftHip, .leftKnee, .leftAnkle]
            case .rightLeg: return [.rightHip, .rightKnee, .rightAnkle]
            }
        }
    }
    internal var _c: _VNComum
    internal let _juntas: [JointName: Joint]
    internal let _disponiveis: [JointName]
    /// o detector do libSystem não estima as mãos junto com o corpo: sem mãos, como no Vision sem esse recurso
    public let leftHand: HumanHandPoseObservation?
    public let rightHand: HumanHandPoseObservation?
    public func joint(for jointName: HumanBodyPoseObservation.JointName) -> Joint? { _juntas[jointName] }
    public func allJoints(in groupName: HumanBodyPoseObservation.JointsGroupName? = nil) -> [HumanBodyPoseObservation.JointName : Joint] {
        guard let g = groupName else { return _juntas }
        var r: [JointName: Joint] = [:]
        for n in g._juntas { if let j = _juntas[n] { r[n] = j } }
        return r
    }
    public var availableJointNames: [HumanBodyPoseObservation.JointName] { _disponiveis }
    public var availableJointsGroupNames: [HumanBodyPoseObservation.JointsGroupName] {
        JointsGroupName.allCases.filter { g in g._juntas.contains { _juntas[$0] != nil } }
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String { "HumanBodyPoseObservation(uuid: \(uuid), confidence: \(confidence), joints: \(_juntas.count))" }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    internal init(_ o: VNHumanBodyPoseObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let nomes: [JointName] = _vnNomes(o.availableJointNames)
        _disponiveis = nomes
        _juntas = _vnJuntas(o, nomes)
        leftHand = nil
        rightHand = nil
    }
}
extension HumanBodyPoseObservation {
    public init(_ observation: VNHumanBodyPoseObservation) {
        self.init(observation, descritor: .detectHumanBodyPoseRequest(.revision2))
    }
}

// ---------------------------------------------------------------- mão humana

public struct HumanHandPoseObservation : VisionObservation, PoseProviding {
    public enum Chirality : Codable, Equatable, Hashable, Sendable {
        case left
        case right
    }
    public enum JointName : String, Hashable, Sendable, Codable {
        case thumbTip = "VNHLKTTIP"
        case thumbIP = "VNHLKTIP"
        case thumbMP = "VNHLKTMP"
        case thumbCMC = "VNHLKTCMC"
        case indexTip = "VNHLKITIP"
        case indexDIP = "VNHLKIDIP"
        case indexPIP = "VNHLKIPIP"
        case indexMCP = "VNHLKIMCP"
        case middleTip = "VNHLKMTIP"
        case middleDIP = "VNHLKMDIP"
        case middlePIP = "VNHLKMPIP"
        case middleMCP = "VNHLKMMCP"
        case ringTip = "VNHLKRTIP"
        case ringDIP = "VNHLKRDIP"
        case ringPIP = "VNHLKRPIP"
        case ringMCP = "VNHLKRMCP"
        case littleTip = "VNHLKPTIP"
        case littleDIP = "VNHLKPDIP"
        case littlePIP = "VNHLKPPIP"
        case littleMCP = "VNHLKPMCP"
        case wrist = "VNHLKWRI"
    }
    public enum JointsGroupName : String, CaseIterable, Hashable, Sendable {
        case thumb = "VNHLRKT"
        case indexFinger = "VNHLRKI"
        case littleFinger = "VNHLRKP"
        case middleFinger = "VNHLRKM"
        case ringFinger = "VNHLRKR"
        internal var _juntas: [JointName] {
            switch self {
            case .thumb: return [.thumbTip, .thumbIP, .thumbMP, .thumbCMC]
            case .indexFinger: return [.indexTip, .indexDIP, .indexPIP, .indexMCP]
            case .littleFinger: return [.littleTip, .littleDIP, .littlePIP, .littleMCP]
            case .middleFinger: return [.middleTip, .middleDIP, .middlePIP, .middleMCP]
            case .ringFinger: return [.ringTip, .ringDIP, .ringPIP, .ringMCP]
            }
        }
    }
    internal var _c: _VNComum
    internal let _juntas: [JointName: Joint]
    internal let _disponiveis: [JointName]
    public let chirality: HumanHandPoseObservation.Chirality?
    public func joint(for jointName: HumanHandPoseObservation.JointName) -> Joint? { _juntas[jointName] }
    public func allJoints(in groupName: HumanHandPoseObservation.JointsGroupName? = nil) -> [HumanHandPoseObservation.JointName : Joint] {
        guard let g = groupName else { return _juntas }
        var r: [JointName: Joint] = [:]
        for n in g._juntas { if let j = _juntas[n] { r[n] = j } }
        return r
    }
    public var availableJointNames: [HumanHandPoseObservation.JointName] { _disponiveis }
    public var availableJointsGroupNames: [HumanHandPoseObservation.JointsGroupName] {
        JointsGroupName.allCases.filter { g in g._juntas.contains { _juntas[$0] != nil } }
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var description: String {
        "HumanHandPoseObservation(uuid: \(uuid), confidence: \(confidence), chirality: \(chirality.map { "\($0)" } ?? "nil"), joints: \(_juntas.count))"
    }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    internal init(_ o: VNHumanHandPoseObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let nomes: [JointName] = _vnNomes(o.availableJointNames)
        _disponiveis = nomes
        _juntas = _vnJuntas(o, nomes)
        switch o.chirality {                    // VNChirality: -1 esquerda, 0 desconhecida, 1 direita
        case -1: chirality = .left
        case 1: chirality = .right
        default: chirality = nil
        }
    }
}
extension HumanHandPoseObservation {
    public init(_ observation: VNHumanHandPoseObservation) {
        self.init(observation, descritor: .detectHumanHandPoseRequest(.revision1))
    }
}

// ---------------------------------------------------------------- animal

public struct AnimalBodyPoseObservation : VisionObservation, PoseProviding {
    public enum JointName : String, Hashable, Sendable, Codable {
        case leftEarTop = "animal_joint_left_ear_top"
        case leftEarMiddle = "animal_joint_left_ear_middle"
        case leftEarBottom = "animal_joint_left_ear_bottom"
        case leftEye = "animal_joint_left_eye"
        case neck = "animal_joint_heck"
        case nose = "animal_joint_nose"
        case rightEye = "animal_joint_right_eye"
        case rightEarTop = "animal_joint_right_ear_top"
        case rightEarMiddle = "animal_joint_right_ear_middle"
        case rightEarBottom = "animal_joint_right_ear_bottom"
        case leftBackElbow = "animal_joint_left_back_elbow"
        case leftFrontElbow = "animal_joint_left_front_elbow"
        case rightFrontElbow = "animal_joint_right_front_elbow"
        case rightBackElbow = "animal_joint_right_back_elbow"
        case leftBackKnee = "animal_joint_left_back_knee"
        case leftFrontKnee = "animal_joint_left_front_knee"
        case rightBackKnee = "animal_joint_right_back_knee"
        case rightFrontKnee = "animal_joint_right_front_knee"
        case leftBackPaw = "animal_joint_left_back_paw"
        case leftFrontPaw = "animal_joint_left_front_paw"
        case rightBackPaw = "animal_joint_right_back_paw"
        case rightFrontPaw = "animal_joint_right_front_paw"
        case tailTop = "animal_joint_tail_top"
        case tailMiddle = "animal_joint_tail_middle"
        case tailBottom = "animal_joint_tail_bottom"
    }
    public enum JointsGroupName : String, CaseIterable, Hashable, Sendable {
        case forelegs = "animal_joint_group_gorelegs"
        case head = "animal_joint_group_head"
        case hindlegs = "animal_joint_group_hindlegs"
        case tail = "animal_joint_group_tail"
        case trunk = "animal_joint_group_trunk"
        internal var _juntas: [JointName] {
            switch self {
            case .forelegs: return [.leftFrontElbow, .rightFrontElbow, .leftFrontKnee, .rightFrontKnee, .leftFrontPaw, .rightFrontPaw]
            case .head: return [.leftEarTop, .leftEarMiddle, .leftEarBottom, .rightEarTop, .rightEarMiddle, .rightEarBottom,
                                .leftEye, .rightEye, .nose]
            case .hindlegs: return [.leftBackElbow, .rightBackElbow, .leftBackKnee, .rightBackKnee, .leftBackPaw, .rightBackPaw]
            case .tail: return [.tailTop, .tailMiddle, .tailBottom]
            case .trunk: return [.neck]
            }
        }
    }
    internal var _c: _VNComum
    internal let _juntas: [JointName: Joint]
    internal let _disponiveis: [JointName]
    public func joint(for jointName: AnimalBodyPoseObservation.JointName) -> Joint? { _juntas[jointName] }
    public func allJoints(in groupName: AnimalBodyPoseObservation.JointsGroupName? = nil) -> [AnimalBodyPoseObservation.JointName : Joint] {
        guard let g = groupName else { return _juntas }
        var r: [JointName: Joint] = [:]
        for n in g._juntas { if let j = _juntas[n] { r[n] = j } }
        return r
    }
    public var availableJointNames: [AnimalBodyPoseObservation.JointName] { _disponiveis }
    public var availableJointsGroupNames: [AnimalBodyPoseObservation.JointsGroupName] {
        JointsGroupName.allCases.filter { g in g._juntas.contains { _juntas[$0] != nil } }
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String { "AnimalBodyPoseObservation(uuid: \(uuid), confidence: \(confidence), joints: \(_juntas.count))" }
    internal init(_ o: VNAnimalBodyPoseObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let nomes: [JointName] = _vnNomes(o.availableJointNames)
        _disponiveis = nomes
        _juntas = _vnJuntas(o, nomes)
    }
}
extension AnimalBodyPoseObservation {
    public init(_ observation: VNAnimalBodyPoseObservation) {
        self.init(observation, descritor: .detectAnimalBodyPoseRequest(.revision1))
    }
}

// ---------------------------------------------------------------- corpo humano em 3D

public struct HumanBodyPose3DObservation : VisionObservation {
    public enum EstimationTechnique : Sendable, Equatable, Codable, Hashable {
        case reference
        case measured
    }
    public enum JointName : String, Hashable, Sendable, Codable {
        case topHead = "human_top_head_3D"
        case centerHead = "human_center_head_3D"
        case centerShoulder = "human_center_shoulder_3D"
        case leftShoulder = "human_left_shoulder_3D"
        case rightShoulder = "human_right_shoulder_3D"
        case leftElbow = "human_left_elbow_3D"
        case rightElbow = "human_right_elbow_3D"
        case leftWrist = "human_left_wrist_3D"
        case rightWrist = "human_right_wrist_3D"
        case leftHip = "human_left_hip_3D"
        case rightHip = "human_right_hip_3D"
        case leftKnee = "human_left_knee_3D"
        case rightKnee = "human_right_knee_3D"
        case leftAnkle = "human_left_ankle_3D"
        case rightAnkle = "human_right_ankle_3D"
        case root = "human_root_3D"
        case spine = "human_spine_3D"
    }
    public enum JointsGroupName : String, CaseIterable, Hashable, Sendable {
        case head = "human_joint_group_head_3D"
        case leftArm = "human_joint_group_left_arm_3D"
        case leftLeg = "human_joint_group_left_leg_3D"
        case rightArm = "human_joint_group_right_arm_3D"
        case rightLeg = "human_joint_group_right_leg_3D"
        case torso = "human_joint_group_torso_3D"
        internal var _juntas: [JointName] {
            switch self {
            case .head: return [.centerHead, .topHead]
            case .leftArm: return [.leftShoulder, .leftElbow, .leftWrist]
            case .leftLeg: return [.leftHip, .leftKnee, .leftAnkle]
            case .rightArm: return [.rightShoulder, .rightElbow, .rightWrist]
            case .rightLeg: return [.rightHip, .rightKnee, .rightAnkle]
            case .torso: return [.leftShoulder, .centerShoulder, .rightShoulder, .spine, .root, .leftHip, .rightHip]
            }
        }
    }
    /// o que o VNHumanBodyPose3DObservation dá de cada junta: a posição, o ponto na imagem, a junta mãe e a posição
    /// relativa à câmera
    internal struct _Junta3D: Codable, Hashable, Sendable {
        var junta: Joint3D
        var imagem: NormalizedPoint
        var mae: JointName
        var camera: _VNMatriz4
    }
    internal var _c: _VNComum
    internal let _juntas: [JointName: _Junta3D]
    internal let _disponiveis: [JointName]
    public let heightEstimationTechnique: HumanBodyPose3DObservation.EstimationTechnique
    public let bodyHeight: Measurement<UnitLength>
    internal let _origem: _VNMatriz4
    public var cameraOriginMatrix: simd_float4x4 { _origem.m }
    public var availableJointNames: [HumanBodyPose3DObservation.JointName] { _disponiveis }
    public var availableJointsGroupNames: [HumanBodyPose3DObservation.JointsGroupName] {
        JointsGroupName.allCases.filter { g in g._juntas.contains { _juntas[$0] != nil } }
    }
    public var uuid: UUID { _c.uuid }
    public var confidence: Float { _c.confianca }
    public var timeRange: CMTimeRange? { _c.faixa?.r }
    public var originatingRequestDescriptor: RequestDescriptor? { _c.descritor }
    public var description: String {
        "HumanBodyPose3DObservation(uuid: \(uuid), confidence: \(confidence), bodyHeight: \(bodyHeight), joints: \(_juntas.count))"
    }
    public func joint(for jointName: HumanBodyPose3DObservation.JointName) -> Joint3D? { _juntas[jointName]?.junta }
    public func allJoints(in groupName: HumanBodyPose3DObservation.JointsGroupName? = nil) -> [HumanBodyPose3DObservation.JointName : Joint3D] {
        var r: [JointName: Joint3D] = [:]
        if let g = groupName {
            for n in g._juntas { if let j = _juntas[n] { r[n] = j.junta } }
        } else {
            for (n, j) in _juntas { r[n] = j.junta }
        }
        return r
    }
    public func pointInImage(for jointName: HumanBodyPose3DObservation.JointName) -> NormalizedPoint {
        _juntas[jointName]?.imagem ?? .zero
    }
    /// a junta mãe (a raiz é mãe de si mesma)
    public func parentJointName(for jointName: HumanBodyPose3DObservation.JointName) -> HumanBodyPose3DObservation.JointName {
        _juntas[jointName]?.mae ?? .root
    }
    public func cameraRelativePosition(for jointName: HumanBodyPose3DObservation.JointName) -> simd_float4x4 {
        _juntas[jointName]?.camera.m ?? _VNMatriz4.identidade.m
    }
    internal init(_ o: VNHumanBodyPose3DObservation, descritor: RequestDescriptor?) {
        _c = _VNComum(o, descritor)
        let nomes: [JointName] = _vnNomes(o.availableJointNames)
        _disponiveis = nomes
        var j: [JointName: _Junta3D] = [:]
        for n in nomes {
            var e: NSError? = nil
            guard let p = o.recognizedPoint3D(forKey: _vnNS(n.rawValue), error: &e) else { continue }
            let local: simd_float4x4 = (p as? VNHumanBodyRecognizedPoint3D)?.localPosition ?? p.position
            let maeNome = o.parentJointName(forJointName: _vnNS(n.rawValue)).map { _vnStr($0) }
            let mae = maeNome.flatMap { JointName(rawValue: $0) } ?? .root
            var e2: NSError? = nil
            let img = o.pointInImage(forJointName: _vnNS(n.rawValue), error: &e2).map { _vnP($0.location) } ?? .zero
            var cam = _VNMatriz4.identidade.m
            var e3: NSError? = nil
            if !o._vnmosPosicaoNaCamera(&cam, forJointName: _vnNS(n.rawValue), error: &e3) { cam = p.position }
            j[n] = _Junta3D(junta: Joint3D(position: p.position, localPosition: local, identifer: n.rawValue,
                                           parentJoint: mae.rawValue),
                            imagem: img, mae: mae, camera: _VNMatriz4(cam))
        }
        _juntas = j
        // VNHumanBodyPose3DObservationHeightEstimation: 0 referência (1,8 m), 1 medida (com profundidade)
        heightEstimationTechnique = o.heightEstimation == 1 ? .measured : .reference
        bodyHeight = Measurement(value: Double(o.bodyHeight), unit: UnitLength.meters)
        _origem = _VNMatriz4(o.cameraOriginMatrix)
    }
}
extension HumanBodyPose3DObservation {
    public init(_ observation: VNHumanBodyPose3DObservation) {
        self.init(observation, descritor: .detectHumanBodyPose3DRequest(.revision1))
    }
}
