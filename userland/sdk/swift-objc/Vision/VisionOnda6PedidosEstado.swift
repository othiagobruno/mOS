// mOS — overlay Swift do Vision: os pedidos com estado (classes finais: rastreamento, registro de imagem, fluxo
// óptico, trajetórias, segmentação de pessoas, pose 3D), o CoreMLRequest e o RecognizeDocumentsRequest.
// Um pedido com estado guarda o seu VN*Request do libSystem e o reaproveita a cada perform, porque é o objeto ObjC
// que guarda o quadro anterior (vision_req2.c, vision_more.c). Com imagem-alvo (TargetedImageRequestHandler), o
// registro e o fluxo usam o pedido de duas imagens do libSystem (VNTranslational/VNHomographicImageRegistrationRequest,
// VNGenerateOpticalFlowRequest). Sem quadro anterior, os pedidos de registro lançam VisionError.dataUnavailable (no
// VideoProcessor o quadro é pulado) e os de resultado opcional devolvem nil.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia

/// o erro dos pedidos de registro no primeiro quadro, que ainda não tem com o que comparar
internal func _vnSemAnterior(_ d: RequestDescriptor) -> VisionError {
    .dataUnavailable("\(d): ainda não há quadro anterior para comparar.")
}
/// o pedido ObjC guardado de um pedido com estado (criado no primeiro uso)
internal func _vnGuardado<P: VNRequest>(_ m: _VNMutavel<P?>, _ criar: () -> P) -> P {
    if let p = m.v { return p }
    let p = criar()
    m.v = p
    return p
}

// ---------------------------------------------------------------- rastreamento de objeto e de retângulo

final public class TrackObjectRequest : ImageProcessingRequest, StatefulRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = DetectedObjectObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(detectedObject: any BoundingBoxProviding & VisionObservation, _ revision: TrackObjectRequest.Revision? = nil,
                frameAnalysisSpacing: CMTime? = nil) {
        inputObservation = detectedObject
        self.revision = revision ?? .revision2
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    final public let inputObservation: any BoundingBoxProviding & VisionObservation
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNTrackObjectRequest?>(nil)
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: TrackObjectRequest.Revision
    public static var supportedRevisions: [TrackObjectRequest.Revision] { [.revision2] }
    final public var descriptor: RequestDescriptor { .trackObjectRequest(revision) }
}
extension TrackObjectRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let entrada = VNDetectedObjectObservation(boundingBox: inputObservation.boundingBox.cgRect)
        let p: VNTrackObjectRequest
        if k == nil { p = _vnGuardado(_vn, { VNTrackObjectRequest(detectedObjectObservation: entrada) }) }
        else { p = VNTrackObjectRequest(detectedObjectObservation: entrada, completionHandler: k) }
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: DetectedObjectObservation? = _vnPrimeira(p, VNDetectedObjectObservation.self).map {
            DetectedObjectObservation($0, descritor: descriptor)
        }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .trackObject(self, v as! DetectedObjectObservation?) }
}

final public class TrackRectangleRequest : ImageProcessingRequest, StatefulRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = RectangleObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(detectedRectangle: any QuadrilateralProviding & VisionObservation, _ revision: TrackRectangleRequest.Revision? = nil,
                frameAnalysisSpacing: CMTime? = nil) {
        inputObservation = detectedRectangle
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    public enum TrackingLevel : CaseIterable, Sendable, Equatable, Codable, Hashable {
        case accurate
        case fast
    }
    final public let inputObservation: any QuadrilateralProviding & VisionObservation
    internal let _nivel = _VNMutavel(TrackRectangleRequest.TrackingLevel.accurate)
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNTrackRectangleRequest?>(nil)
    final public var trackingLevel: TrackRectangleRequest.TrackingLevel {
        get { _nivel.v }
        set { _nivel.v = newValue }
    }
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: TrackRectangleRequest.Revision
    public static var supportedRevisions: [TrackRectangleRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .trackRectangleRequest(revision) }
}
extension TrackRectangleRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let q = inputObservation
        let entrada = VNRectangleObservation(requestRevision: 1, topLeft: q.topLeft.cgPoint, bottomLeft: q.bottomLeft.cgPoint,
                                             bottomRight: q.bottomRight.cgPoint, topRight: q.topRight.cgPoint)
        let p: VNTrackRectangleRequest
        if k == nil { p = _vnGuardado(_vn, { VNTrackRectangleRequest(rectangleObservation: entrada) }) }
        else { p = VNTrackRectangleRequest(rectangleObservation: entrada, completionHandler: k) }
        p.trackingLevel = trackingLevel == .fast ? 1 : 0                 // VNRequestTrackingLevel
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: RectangleObservation? = _vnPrimeira(p, VNRectangleObservation.self).map { RectangleObservation($0, descritor: descriptor) }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .trackRectangle(self, v as! RectangleObservation?) }
}

// ---------------------------------------------------------------- registro de imagem

final public class TrackTranslationalImageRegistrationRequest : ImageProcessingRequest, StatefulRequest, TargetedRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = ImageTranslationAlignmentObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: TrackTranslationalImageRegistrationRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNTrackTranslationalImageRegistrationRequest?>(nil)
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    /// o do libSystem: o registro precisa do quadro anterior
    final public var minimumLatencyFrameCount: Int { _vnEstado().minimumLatencyFrameCount }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: TrackTranslationalImageRegistrationRequest.Revision
    public static var supportedRevisions: [TrackTranslationalImageRegistrationRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .trackTranslationalImageRegistrationRequest(revision) }
    internal func _vnEstado() -> VNTrackTranslationalImageRegistrationRequest {
        let s = frameAnalysisSpacing
        return _vnGuardado(_vn, { VNTrackTranslationalImageRegistrationRequest(frameAnalysisSpacing: s, completionHandler: nil) })
    }
}
extension TrackTranslationalImageRegistrationRequest: _VNExecutavelAlvo {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = k == nil ? _vnEstado() : VNTrackTranslationalImageRegistrationRequest(frameAnalysisSpacing: frameAnalysisSpacing, completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnPedido(alvo: _VNAlvo, _ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p: VNTranslationalImageRegistrationRequest
        switch alvo {
        case .cg(let i): p = VNTranslationalImageRegistrationRequest(targetedCGImage: i, options: NSDictionary(), completionHandler: k)
        case .pb(let b): p = VNTranslationalImageRegistrationRequest(targetedCVPixelBuffer: b, options: NSDictionary(), completionHandler: k)
        default: throw VisionError.invalidImage("A imagem-alvo tem de ser CGImage ou CVPixelBuffer.")
        }
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNImageTranslationAlignmentObservation.self) else { throw _vnSemAnterior(descriptor) }
        return ImageTranslationAlignmentObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .trackTranslationalImageRegistration(self, v as! ImageTranslationAlignmentObservation) }
}

final public class TrackHomographicImageRegistrationRequest : ImageProcessingRequest, StatefulRequest, TargetedRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = ImageHomographicAlignmentObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: TrackHomographicImageRegistrationRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNTrackHomographicImageRegistrationRequest?>(nil)
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public var minimumLatencyFrameCount: Int { _vnEstado().minimumLatencyFrameCount }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: TrackHomographicImageRegistrationRequest.Revision
    public static var supportedRevisions: [TrackHomographicImageRegistrationRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .trackHomographicImageRegistrationRequest(revision) }
    internal func _vnEstado() -> VNTrackHomographicImageRegistrationRequest {
        let s = frameAnalysisSpacing
        return _vnGuardado(_vn, { VNTrackHomographicImageRegistrationRequest(frameAnalysisSpacing: s, completionHandler: nil) })
    }
}
extension TrackHomographicImageRegistrationRequest: _VNExecutavelAlvo {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = k == nil ? _vnEstado() : VNTrackHomographicImageRegistrationRequest(frameAnalysisSpacing: frameAnalysisSpacing, completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnPedido(alvo: _VNAlvo, _ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p: VNHomographicImageRegistrationRequest
        switch alvo {
        case .cg(let i): p = VNHomographicImageRegistrationRequest(targetedCGImage: i, options: NSDictionary(), completionHandler: k)
        case .pb(let b): p = VNHomographicImageRegistrationRequest(targetedCVPixelBuffer: b, options: NSDictionary(), completionHandler: k)
        default: throw VisionError.invalidImage("A imagem-alvo tem de ser CGImage ou CVPixelBuffer.")
        }
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNImageHomographicAlignmentObservation.self) else { throw _vnSemAnterior(descriptor) }
        return ImageHomographicAlignmentObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .trackHomographicImageRegistration(self, v as! ImageHomographicAlignmentObservation) }
}

// ---------------------------------------------------------------- fluxo óptico

final public class TrackOpticalFlowRequest : ImageProcessingRequest, StatefulRequest, TargetedRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = OpticalFlowObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: TrackOpticalFlowRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    public enum ComputationAccuracy : CaseIterable, Sendable, Equatable, Codable, Hashable {
        case low
        case medium
        case high
        case veryHigh
        /// VNTrackOpticalFlowRequestComputationAccuracy
        internal var _vn: Int {
            switch self {
            case .low: return 0
            case .medium: return 1
            case .high: return 2
            case .veryHigh: return 3
            }
        }
    }
    internal let _precisao = _VNMutavel(TrackOpticalFlowRequest.ComputationAccuracy.medium)
    internal let _formato = _VNMutavel<UInt32>(0x3243_3066)              // kCVPixelFormatType_TwoComponent32Float
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNTrackOpticalFlowRequest?>(nil)
    final public var computationAccuracy: TrackOpticalFlowRequest.ComputationAccuracy {
        get { _precisao.v }
        set { _precisao.v = newValue }
    }
    /// o libSystem produz '2C0f' e '2C0h', mas o OpticalFlowObservation lê os dois canais float32: só '2C0f'
    final public var supportedOutputPixelFormatTypes: [UInt32] { [0x3243_3066] }
    final public var outputPixelFormatType: UInt32 {
        get { _formato.v }
        set { _formato.v = newValue }
    }
    final public let frameAnalysisSpacing: CMTime
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let revision: TrackOpticalFlowRequest.Revision
    public static var supportedRevisions: [TrackOpticalFlowRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .trackOpticalFlowRequest(revision) }
    internal func _vnConferirFormato() throws {
        guard supportedOutputPixelFormatTypes.contains(outputPixelFormatType) else {
            throw VisionError.invalidArgument("\(descriptor): formato de saída \(outputPixelFormatType) não suportado.")
        }
    }
}
extension TrackOpticalFlowRequest: _VNExecutavelAlvo {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        try _vnConferirFormato()
        let s = frameAnalysisSpacing
        let p: VNTrackOpticalFlowRequest
        if k == nil { p = _vnGuardado(_vn, { VNTrackOpticalFlowRequest(frameAnalysisSpacing: s, completionHandler: nil) }) }
        else { p = VNTrackOpticalFlowRequest(frameAnalysisSpacing: s, completionHandler: k) }
        p.computationAccuracy = computationAccuracy._vn
        p.outputPixelFormat = outputPixelFormatType
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnPedido(alvo: _VNAlvo, _ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        try _vnConferirFormato()
        let p: VNGenerateOpticalFlowRequest
        switch alvo {
        case .cg(let i): p = VNGenerateOpticalFlowRequest(targetedCGImage: i, options: NSDictionary(), completionHandler: k)
        case .pb(let b): p = VNGenerateOpticalFlowRequest(targetedCVPixelBuffer: b, options: NSDictionary(), completionHandler: k)
        default: throw VisionError.invalidImage("A imagem-alvo tem de ser CGImage ou CVPixelBuffer.")
        }
        p.computationAccuracy = computationAccuracy._vn
        p.outputPixelFormat = outputPixelFormatType
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: OpticalFlowObservation? = _vnPrimeira(p, VNPixelBufferObservation.self).flatMap { o in
            CVPixelBufferGetPixelFormatType(o.pixelBuffer) == 0x3243_3066 ? OpticalFlowObservation(o, descritor: descriptor) : nil
        }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .trackOpticalFlow(self, v as! OpticalFlowObservation?) }
}

// ---------------------------------------------------------------- trajetórias

final public class DetectTrajectoriesRequest : ImageProcessingRequest, StatefulRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = [TrajectoryObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(trajectoryLength: Int, _ revision: DetectTrajectoriesRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.trajectoryLength = trajectoryLength
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    internal let _alvoTempo = _VNMutavel(CMTime.indefinite)
    internal let _raioMin = _VNMutavel<Float>(0)
    internal let _raioMax = _VNMutavel<Float>(1)
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNDetectTrajectoriesRequest?>(nil)
    final public var targetFrameTime: CMTime {
        get { _alvoTempo.v }
        set { _alvoTempo.v = newValue }
    }
    final public var objectMinimumNormalizedRadius: Float {
        get { _raioMin.v }
        set { _raioMin.v = newValue }
    }
    final public var objectMaximumNormalizedRadius: Float {
        get { _raioMax.v }
        set { _raioMax.v = newValue }
    }
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let trajectoryLength: Int
    final public var minimumLatencyFrameCount: Int { _vnEstado().minimumLatencyFrameCount }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: DetectTrajectoriesRequest.Revision
    public static var supportedRevisions: [DetectTrajectoriesRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .detectTrajectoriesRequest(revision) }
    internal func _vnEstado() -> VNDetectTrajectoriesRequest {
        let s = frameAnalysisSpacing, n = trajectoryLength
        return _vnGuardado(_vn, { VNDetectTrajectoriesRequest(frameAnalysisSpacing: s, trajectoryLength: n, completionHandler: nil) })
    }
}
extension DetectTrajectoriesRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = k == nil ? _vnEstado()
                         : VNDetectTrajectoriesRequest(frameAnalysisSpacing: frameAnalysisSpacing, trajectoryLength: trajectoryLength, completionHandler: k)
        p.objectMinimumNormalizedRadius = objectMinimumNormalizedRadius
        p.objectMaximumNormalizedRadius = objectMaximumNormalizedRadius
        p.targetFrameTime = targetFrameTime
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNTrajectoryObservation.self).map { TrajectoryObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectTrajectories(self, v as! [TrajectoryObservation]) }
}

// ---------------------------------------------------------------- pose 3D

final public class DetectHumanBodyPose3DRequest : ImageProcessingRequest, StatefulRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = [HumanBodyPose3DObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectHumanBodyPose3DRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _vn = _VNMutavel<VNDetectHumanBodyPose3DRequest?>(nil)
    /// as listas do libSystem (as de verdade, mesmo sem o modelo que o pedido usaria)
    final public var supportedJointNames: [HumanBodyPose3DObservation.JointName] {
        var e: NSError? = nil
        return _vnNomes(_vnEstado()._vnmosArticulacoes(&e))
    }
    final public var supportedJointsGroupNames: [HumanBodyPose3DObservation.JointsGroupName] {
        var e: NSError? = nil
        return _vnNomes(_vnEstado()._vnmosGrupos(&e))
    }
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public var minimumLatencyFrameCount: Int { _vnEstado().minimumLatencyFrameCount }
    final public let frameAnalysisSpacing: CMTime
    final public let revision: DetectHumanBodyPose3DRequest.Revision
    public static var supportedRevisions: [DetectHumanBodyPose3DRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .detectHumanBodyPose3DRequest(revision) }
    internal func _vnEstado() -> VNDetectHumanBodyPose3DRequest {
        let s = frameAnalysisSpacing
        return _vnGuardado(_vn, { VNDetectHumanBodyPose3DRequest(frameAnalysisSpacing: s, completionHandler: nil) })
    }
}
extension DetectHumanBodyPose3DRequest: _VNExecutavel {
    /// o libSystem não tem o modelo de pose 3D: o pedido termina com VNErrorUnsupportedRequest
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = k == nil ? _vnEstado() : VNDetectHumanBodyPose3DRequest(frameAnalysisSpacing: frameAnalysisSpacing, completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNHumanBodyPose3DObservation.self).map { HumanBodyPose3DObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectHumanBodyPose3D(self, v as! [HumanBodyPose3DObservation]) }
}

// ---------------------------------------------------------------- segmentação de pessoas

final public class GeneratePersonSegmentationRequest : ImageProcessingRequest, StatefulRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = PixelBufferObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: GeneratePersonSegmentationRequest.Revision? = nil, frameAnalysisSpacing: CMTime? = nil) {
        self.revision = revision ?? .revision1
        self.frameAnalysisSpacing = frameAnalysisSpacing ?? .zero
    }
    public enum QualityLevel : CaseIterable, Sendable, Equatable, Codable, Hashable {
        case accurate
        case balanced
        case fast
    }
    internal let _qualidade = _VNMutavel(GeneratePersonSegmentationRequest.QualityLevel.accurate)
    internal let _formato = _VNMutavel<UInt32>(0x4C30_3038)              // kCVPixelFormatType_OneComponent8
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    final public var qualityLevel: GeneratePersonSegmentationRequest.QualityLevel {
        get { _qualidade.v }
        set { _qualidade.v = newValue }
    }
    final public var outputPixelFormatType: UInt32 {
        get { _formato.v }
        set { _formato.v = newValue }
    }
    /// OneComponent8, OneComponent16Half e OneComponent32Float, os formatos de máscara do pedido
    final public var supportedOutputPixelFormats: [UInt32] { [0x4C30_3038, 0x4C30_3068, 0x4C30_3066] }
    final public let frameAnalysisSpacing: CMTime
    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let revision: GeneratePersonSegmentationRequest.Revision
    public static var supportedRevisions: [GeneratePersonSegmentationRequest.Revision] { [.revision1] }
    final public var descriptor: RequestDescriptor { .generatePersonSegmentationRequest(revision) }
}
extension GeneratePersonSegmentationRequest: _VNExecutavel {
    /// o libSystem não tem o VNGeneratePersonSegmentationRequest (é um modelo): a imagem é conferida e o pedido
    /// lança unsupportedRequest, como o Vision sem o modelo
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        guard supportedOutputPixelFormats.contains(outputPixelFormatType) else {
            throw VisionError.invalidArgument("\(descriptor): formato de saída \(outputPixelFormatType) não suportado.")
        }
        return nil
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        throw VisionError.unsupportedRequest("\(descriptor): o segmentador de pessoas não está disponível.")
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generatePersonSegmentation(self, v as! PixelBufferObservation) }
}

// ---------------------------------------------------------------- CoreML

public struct CoreMLModelContainer : Equatable, @unchecked Sendable, Hashable {
    internal let _modelo: VNCoreMLModel
    internal let _provedor: (any MLFeatureProvider)?
    /// o VNCoreMLModel do libSystem guarda o MLModel (o CoreML do mOS não roda modelos: o pedido termina com
    /// VNErrorUnsupportedRequest)
    public init(model: MLModel, featureProvider: (any MLFeatureProvider)? = nil) throws {
        var e: NSError? = nil
        guard let m = VNCoreMLModel._vnmosModelo(for: model, error: &e) else { throw _vnErro(e) }
        if let f = featureProvider { m.featureProvider = f }
        _modelo = m
        _provedor = featureProvider
        inputImageFeatureName = _vnStr(m.inputImageFeatureName)
    }
    public var inputImageFeatureName: String
    public static func == (a: CoreMLModelContainer, b: CoreMLModelContainer) -> Bool {
        a._modelo === b._modelo && a.inputImageFeatureName == b.inputImageFeatureName
            && (a._provedor as AnyObject?) === (b._provedor as AnyObject?)
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(ObjectIdentifier(_modelo))
        hasher.combine(inputImageFeatureName)
    }
}

public struct CoreMLRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [any VisionObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(model: CoreMLModelContainer, _ revision: CoreMLRequest.Revision? = nil) {
        modelContainer = model
        self.revision = revision ?? .revision1
    }
    public let modelContainer: CoreMLModelContainer
    /// as etiquetas vêm da descrição do classificador, que o CoreML do mOS não lê: nil, como num modelo que não é
    /// classificador
    public var supportedIdentifiers: [String]? { nil }
    public var cropAndScaleAction: ImageCropAndScaleAction = .centerCrop
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: CoreMLRequest.Revision
    public static var supportedRevisions: [CoreMLRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .coreMLRequest(revision) }
}
extension CoreMLRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let m = modelContainer._modelo
        m.inputImageFeatureName = _vnNS(modelContainer.inputImageFeatureName)
        let p = VNCoreMLRequest(model: m, completionHandler: k)
        p.imageCropAndScaleOption = Int(cropAndScaleAction._vn)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        var r: [any VisionObservation] = []
        for o in _vnArray(p?.results, as: VNObservation.self) {
            if let x = o as? VNRecognizedObjectObservation { r.append(RecognizedObjectObservation(x, descritor: descriptor)) }
            else if let x = o as? VNClassificationObservation { r.append(ClassificationObservation(x, descritor: descriptor)) }
            else if let x = o as? VNPixelBufferObservation { r.append(PixelBufferObservation(x, descritor: descriptor)) }
            else if let x = o as? VNCoreMLFeatureValueObservation,
                    let f = CoreMLFeatureValueObservation(x, descritor: descriptor) { r.append(f) }
        }
        return r
    }
    func _vnCaso(_ v: Any) -> VisionResult { .coreML(self, v as! [any VisionObservation]) }
}

// ---------------------------------------------------------------- documentos

public struct RecognizeDocumentsRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [DocumentObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: RecognizeDocumentsRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public struct TextRecognitionOptions : Sendable, Equatable, Codable, Hashable {
        public var minimumTextHeightFraction: Float = 0.03125
        public var automaticallyDetectLanguage: Bool = false
        public var recognitionLanguages: [Locale.Language] = [Locale.Language(identifier: "en-US")]
        public var useLanguageCorrection: Bool = true
        public var customWords: [String] = []
        public var maximumCandidateCount: Int = 1
    }
    public struct BarcodeDetectionOptions : Sendable, Equatable, Codable, Hashable {
        public var symbologies: [BarcodeSymbology] = BarcodeSymbology.allCases
        public var coalesceCompositeSymbologies: Bool = false
        public var enabled: Bool = true
    }
    public var textRecognitionOptions = RecognizeDocumentsRequest.TextRecognitionOptions()
    public var barcodeDetectionOptions = RecognizeDocumentsRequest.BarcodeDetectionOptions()
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: RecognizeDocumentsRequest.Revision
    /// os idiomas e as simbologias dos reconhecedores do libSystem que o pedido usa
    public var supportedRecognitionLanguages: [Locale.Language] { RecognizeTextRequest().supportedRecognitionLanguages }
    public var supportedBarcodeSymbologies: [BarcodeSymbology] { DetectBarcodesRequest().supportedSymbologies }
    public static var supportedRevisions: [RecognizeDocumentsRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .recognizeDocumentsRequest(revision) }
}
extension RecognizeDocumentsRequest: _VNExecutavel {
    /// o texto vem do VNRecognizeTextRequest; os códigos, de um VNDetectBarcodesRequest no mesmo handler
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let t = textRecognitionOptions
        let p = VNRecognizeTextRequest(completionHandler: k)
        p.recognitionLanguages = _vnNSStrings(t.recognitionLanguages.map { _vnIdioma($0) })
        p.customWords = _vnNSStrings(t.customWords)
        p.usesLanguageCorrection = t.useLanguageCorrection
        p.minimumTextHeight = t.minimumTextHeightFraction
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnAuxiliares() throws -> [VNRequest] {
        guard barcodeDetectionOptions.enabled else { return [] }
        let b = VNDetectBarcodesRequest()
        b.symbologies = _vnNSStrings(barcodeDetectionOptions.symbologies.map { $0._vnNome })
        _vnROI(b, regionOfInterest)
        return [b]
    }
    func _vnColher(_ p: VNRequest?) throws -> Any { try _vnColher(p, auxiliares: []) }
    func _vnColher(_ p: VNRequest?, auxiliares: [VNRequest]) throws -> Any {
        let t = textRecognitionOptions
        let d = descriptor
        let linhas = _vnObs(p, VNRecognizedTextObservation.self).map {
            RecognizedTextObservation($0, idiomas: t.recognitionLanguages, maxCandidatos: max(1, t.maximumCandidateCount), descritor: d)
        }
        let codigos = auxiliares.flatMap { _vnObs($0, VNBarcodeObservation.self) }.map {
            BarcodeObservation($0, descritor: .detectBarcodesRequest(.revision4))
        }
        if linhas.isEmpty && codigos.isEmpty { return [DocumentObservation]() }
        return [DocumentObservation(linhas: linhas, codigos: codigos, descritor: d)]
    }
    func _vnCaso(_ v: Any) -> VisionResult { .recognizeDocuments(self, v as! [DocumentObservation]) }
}

// ---------------------------------------------------------------- recursos baixáveis

/// o estado dos recursos (modelos) que um pedido baixa sob demanda
public enum DownloadableAssetsRequestStatus : Sendable, Equatable {
    case notReady
    case downloading
    case ready
    case error(any Error)
    public static func == (a: DownloadableAssetsRequestStatus, b: DownloadableAssetsRequestStatus) -> Bool {
        switch (a, b) {
        case (.notReady, .notReady), (.downloading, .downloading), (.ready, .ready): return true
        case (.error(let x), .error(let y)): return String(describing: x) == String(describing: y)
        default: return false
        }
    }
}
/// pedidos que dependem de recursos baixados. A variante downloadAssets(progress:) fica de fora: o Foundation do mOS
/// não tem o Subprogress. Nenhum pedido público do mOS baixa recursos (não há servidor de modelos)
public protocol DownloadableAssetsRequest {
    func downloadAssets() async throws
    var assetStatus: DownloadableAssetsRequestStatus { get async }
}
extension DownloadableAssetsRequest {
    /// sem servidor de modelos no mOS: o estado do pedido diz se ele já tem o que precisa; se não, o download falha
    public func downloadAssets() async throws {
        switch await assetStatus {
        case .ready: return
        case .error(let e): throw e
        case .notReady, .downloading:
            throw VisionError.unsupportedRequest("Os recursos deste pedido não podem ser baixados no mOS.")
        }
    }
}
