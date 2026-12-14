// mOS — overlay Swift do Vision: os pedidos de imagem (structs). Cada um monta o VN*Request do libSystem
// (vision.c, vision_more.c, vision_req2.c) e converte os resultados. Os pedidos que dependem de um modelo que o mOS
// não tem (classificação, animais, máscaras de instância, estética, pose 3D...) recebem do libSystem o erro
// VNErrorUnsupportedRequest e lançam VisionError.unsupportedRequest, como o Vision sem o modelo; os que nem têm classe
// no libSystem (retângulos de texto) conferem a imagem e devolvem a lista vazia.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia

/// estado mutável guardado por um pedido que é classe (Sendable pela trava do próprio Vision: um pedido é usado por
/// uma tarefa de cada vez)
internal final class _VNMutavel<T>: @unchecked Sendable {
    var v: T
    init(_ v: T) { self.v = v }
}

/// a primeira observação do tipo pedido, ou nil
@inline(__always) internal func _vnPrimeira<T: AnyObject>(_ p: VNRequest?, _ t: T.Type) -> T? { _vnObs(p, t).first }

/// sobreposição (interseção sobre união) de duas caixas normalizadas
internal func _vnIoU(_ a: NormalizedRect, _ b: NormalizedRect) -> Double {
    let ax0 = _vnD(a.origin.x), ay0 = _vnD(a.origin.y), ax1 = ax0 + _vnD(a.width), ay1 = ay0 + _vnD(a.height)
    let bx0 = _vnD(b.origin.x), by0 = _vnD(b.origin.y), bx1 = bx0 + _vnD(b.width), by1 = by0 + _vnD(b.height)
    let iw = max(0, min(ax1, bx1) - max(ax0, bx0)), ih = max(0, min(ay1, by1) - max(ay0, by0))
    let inter = iw * ih
    let uniao = (ax1 - ax0) * (ay1 - ay0) + (bx1 - bx0) * (by1 - by0) - inter
    return uniao > 0 ? inter / uniao : 0
}

/// os rostos de entrada (inputFaceObservations) com os pontos e a qualidade do rosto detectado que mais se sobrepõe
internal func _vnNosRostos(_ achados: [FaceObservation], _ entrada: [FaceObservation]?) -> [FaceObservation] {
    guard let e = entrada else { return achados }
    return e.map { f in
        var r = f
        var melhor: FaceObservation? = nil, nota = 0.0
        for a in achados {
            let s = _vnIoU(a.boundingBox, f.boundingBox)
            if s > nota { nota = s; melhor = a }
        }
        if let m = melhor {
            if m.landmarks != nil { r.landmarks = m.landmarks }
            if m.captureQuality != nil { r.captureQuality = m.captureQuality }
        }
        return r
    }
}

/// identificador de um idioma no formato do VNRecognizeTextRequest ("pt-BR")
internal func _vnIdioma(_ l: Locale.Language) -> String {
    var s = l.languageCode?.identifier ?? "en"
    if let r = l.region?.identifier, !r.isEmpty { s += "-" + r }
    return s
}

// ---------------------------------------------------------------- rostos

public struct DetectFaceRectanglesRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [FaceObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision3
        case revision4
    }
    public init(_ revision: DetectFaceRectanglesRequest.Revision? = nil) { self.revision = revision ?? .revision3 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectFaceRectanglesRequest.Revision
    public static var supportedRevisions: [DetectFaceRectanglesRequest.Revision] { [.revision3] }
    public var descriptor: RequestDescriptor { .detectFaceRectanglesRequest(revision) }
}
extension DetectFaceRectanglesRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectFaceRectanglesRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any { _vnObs(p, VNFaceObservation.self).map { FaceObservation($0, descritor: descriptor) } }
    func _vnCaso(_ v: Any) -> VisionResult { .detectFaceRectangles(self, v as! [FaceObservation]) }
}

public struct DetectFaceLandmarksRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [FaceObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision3
        case revision4
    }
    public init(_ revision: DetectFaceLandmarksRequest.Revision? = nil) { self.revision = revision ?? .revision3 }
    public var inputFaceObservations: [FaceObservation]? = nil
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectFaceLandmarksRequest.Revision
    public static var supportedRevisions: [DetectFaceLandmarksRequest.Revision] { [.revision3] }
    public var descriptor: RequestDescriptor { .detectFaceLandmarksRequest(revision) }
}
extension DetectFaceLandmarksRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectFaceLandmarksRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnNosRostos(_vnObs(p, VNFaceObservation.self).map { FaceObservation($0, descritor: descriptor) }, inputFaceObservations)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectFaceLandmarks(self, v as! [FaceObservation]) }
}

public struct DetectFaceCaptureQualityRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [FaceObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision3
    }
    public init(_ revision: DetectFaceCaptureQualityRequest.Revision? = nil) { self.revision = revision ?? .revision3 }
    public var inputFaceObservations: [FaceObservation]? = nil
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectFaceCaptureQualityRequest.Revision
    public static var supportedRevisions: [DetectFaceCaptureQualityRequest.Revision] { [.revision3] }
    public var descriptor: RequestDescriptor { .detectFaceCaptureQualityRequest(revision) }
}
extension DetectFaceCaptureQualityRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectFaceCaptureQualityRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnNosRostos(_vnObs(p, VNFaceObservation.self).map { FaceObservation($0, descritor: descriptor) }, inputFaceObservations)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectFaceCaptureQuality(self, v as! [FaceObservation]) }
}

// ---------------------------------------------------------------- pessoas

public struct DetectHumanRectanglesRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [HumanObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
        case revision3
    }
    public init(_ revision: DetectHumanRectanglesRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public var upperBodyOnly: Bool = true
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectHumanRectanglesRequest.Revision
    public static var supportedRevisions: [DetectHumanRectanglesRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .detectHumanRectanglesRequest(revision) }
}
extension DetectHumanRectanglesRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectHumanRectanglesRequest(completionHandler: k)
        p.upperBodyOnly = upperBodyOnly
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any { _vnObs(p, VNHumanObservation.self).map { HumanObservation($0, descritor: descriptor) } }
    func _vnCaso(_ v: Any) -> VisionResult { .detectHumanRectangles(self, v as! [HumanObservation]) }
}

public struct DetectHumanBodyPoseRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [HumanBodyPoseObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(_ revision: DetectHumanBodyPoseRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    /// as listas de articulações e grupos são as do libSystem (as de verdade, mesmo sem o modelo)
    public var supportedJointNames: [HumanBodyPoseObservation.JointName] {
        var e: NSError? = nil
        return _vnNomes(VNDetectHumanBodyPoseRequest()._vnmosArticulacoes(&e))
    }
    public var supportedJointsGroupNames: [HumanBodyPoseObservation.JointsGroupName] {
        var e: NSError? = nil
        return _vnNomes(VNDetectHumanBodyPoseRequest()._vnmosGrupos(&e))
    }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectHumanBodyPoseRequest.Revision
    /// o detector do libSystem não estima as mãos junto com o corpo: com true, leftHand/rightHand continuam nil
    public var detectsHands: Bool = false
    public static var supportedRevisions: [DetectHumanBodyPoseRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .detectHumanBodyPoseRequest(revision) }
}
extension DetectHumanBodyPoseRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectHumanBodyPoseRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNHumanBodyPoseObservation.self).map { HumanBodyPoseObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectHumanBodyPose(self, v as! [HumanBodyPoseObservation]) }
}

public struct DetectHumanHandPoseRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [HumanHandPoseObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectHumanHandPoseRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var supportedJointNames: [HumanHandPoseObservation.JointName] {
        var e: NSError? = nil
        return _vnNomes(VNDetectHumanHandPoseRequest()._vnmosArticulacoes(&e))
    }
    public var supportedJointsGroupNames: [HumanHandPoseObservation.JointsGroupName] {
        get throws {
            var e: NSError? = nil
            guard let a = VNDetectHumanHandPoseRequest()._vnmosGrupos(&e) else { throw _vnErro(e) }
            return _vnNomes(a)
        }
    }
    public var maximumHandCount: Int = 2
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectHumanHandPoseRequest.Revision
    public static var supportedRevisions: [DetectHumanHandPoseRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectHumanHandPoseRequest(revision) }
}
extension DetectHumanHandPoseRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectHumanHandPoseRequest(completionHandler: k)
        p.maximumHandCount = max(0, maximumHandCount)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNHumanHandPoseObservation.self).map { HumanHandPoseObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectHumanHandPose(self, v as! [HumanHandPoseObservation]) }
}

public struct DetectAnimalBodyPoseRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [AnimalBodyPoseObservation]
    public enum Revision : Sendable, Equatable, Codable, Hashable, Comparable {
        case revision1
    }
    public init(_ revision: DetectAnimalBodyPoseRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var supportedJointNames: [AnimalBodyPoseObservation.JointName] {
        var e: NSError? = nil
        return _vnNomes(VNDetectAnimalBodyPoseRequest()._vnmosArticulacoes(&e))
    }
    public var supportedJointsGroupNames: [AnimalBodyPoseObservation.JointsGroupName] {
        var e: NSError? = nil
        return _vnNomes(VNDetectAnimalBodyPoseRequest()._vnmosGrupos(&e))
    }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectAnimalBodyPoseRequest.Revision
    public static var supportedRevisions: [DetectAnimalBodyPoseRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectAnimalBodyPoseRequest(revision) }
}
extension DetectAnimalBodyPoseRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectAnimalBodyPoseRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNAnimalBodyPoseObservation.self).map { AnimalBodyPoseObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectAnimalBodyPose(self, v as! [AnimalBodyPoseObservation]) }
}

// ---------------------------------------------------------------- classificação, animais, estética, impressão digital

public struct ClassifyImageRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [ClassificationObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(_ revision: ClassifyImageRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public let revision: ClassifyImageRequest.Revision
    /// sem o classificador (o mOS não tem o modelo), não há taxonomia: a lista é vazia e o pedido lança unsupportedRequest
    public var supportedIdentifiers: [String] { [] }
    public var cropAndScaleAction: ImageCropAndScaleAction = .centerCrop
    public var regionOfInterest: NormalizedRect = .fullImage
    public static var supportedRevisions: [ClassifyImageRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .classifyImageRequest(revision) }
}
extension ClassifyImageRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNClassifyImageRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNClassificationObservation.self).map { ClassificationObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .classifyImage(self, v as! [ClassificationObservation]) }
}

public struct RecognizeAnimalsRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [RecognizedObjectObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
        case revision3
    }
    public init(_ revision: RecognizeAnimalsRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public enum Animal : String, Sendable, Equatable, Codable, Hashable {
        case dog = "Dog"
        case cat = "Cat"
    }
    public enum Identifier : String, Sendable, Equatable, Codable, Hashable {
        case dog = "Dog"
        case cat = "Cat"
        case dogHead = "DogHead"
        case catHead = "CatHead"
    }
    public var supportedAnimals: [RecognizeAnimalsRequest.Animal] { [.dog, .cat] }
    public var supportedIdentifiers: [RecognizeAnimalsRequest.Identifier] { [.dog, .cat, .dogHead, .catHead] }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: RecognizeAnimalsRequest.Revision
    public static var supportedRevisions: [RecognizeAnimalsRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .recognizeAnimalsRequest(revision) }
}
extension RecognizeAnimalsRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNRecognizeAnimalsRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNRecognizedObjectObservation.self).map { RecognizedObjectObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .recognizeAnimals(self, v as! [RecognizedObjectObservation]) }
}

public struct CalculateImageAestheticsScoresRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = ImageAestheticsScoresObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: CalculateImageAestheticsScoresRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var cropAndScaleAction: ImageCropAndScaleAction = .scaleToFill
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: CalculateImageAestheticsScoresRequest.Revision
    public static var supportedRevisions: [CalculateImageAestheticsScoresRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .calculateImageAestheticsScoresRequest(revision) }
}
extension CalculateImageAestheticsScoresRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNCalculateImageAestheticsScoresRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNImageAestheticsScoresObservation.self) else {
            throw VisionError.unsupportedRequest("\(descriptor)")
        }
        return ImageAestheticsScoresObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .calculateImageAestheticsScores(self, v as! ImageAestheticsScoresObservation) }
}

public struct GenerateImageFeaturePrintRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = FeaturePrintObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(_ revision: GenerateImageFeaturePrintRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public var cropAndScaleAction: ImageCropAndScaleAction = .scaleToFill
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: GenerateImageFeaturePrintRequest.Revision
    public static var supportedRevisions: [GenerateImageFeaturePrintRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .generateImageFeaturePrintRequest(revision) }
}
extension GenerateImageFeaturePrintRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNGenerateImageFeaturePrintRequest(completionHandler: k)
        p.imageCropAndScaleOption = Int(cropAndScaleAction._vn)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNFeaturePrintObservation.self) else { throw VisionError.unsupportedRequest("\(descriptor)") }
        return FeaturePrintObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generateImageFeaturePrint(self, v as! FeaturePrintObservation) }
}

// ---------------------------------------------------------------- saliência e máscaras

public struct GenerateAttentionBasedSaliencyImageRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = SaliencyImageObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(_ revision: GenerateAttentionBasedSaliencyImageRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: GenerateAttentionBasedSaliencyImageRequest.Revision
    public static var supportedRevisions: [GenerateAttentionBasedSaliencyImageRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .generateAttentionBasedSaliencyImageRequest(revision) }
}
extension GenerateAttentionBasedSaliencyImageRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNGenerateAttentionBasedSaliencyImageRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNSaliencyImageObservation.self) else { throw VisionError.unsupportedRequest("\(descriptor)") }
        return SaliencyImageObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generateAttentionBasedSaliencyImage(self, v as! SaliencyImageObservation) }
}

public struct GenerateObjectnessBasedSaliencyImageRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = SaliencyImageObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision2
    }
    public init(_ revision: GenerateObjectnessBasedSaliencyImageRequest.Revision? = nil) { self.revision = revision ?? .revision2 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: GenerateObjectnessBasedSaliencyImageRequest.Revision
    public static var supportedRevisions: [GenerateObjectnessBasedSaliencyImageRequest.Revision] { [.revision2] }
    public var descriptor: RequestDescriptor { .generateObjectnessBasedSaliencyImageRequest(revision) }
}
extension GenerateObjectnessBasedSaliencyImageRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNGenerateObjectnessBasedSaliencyImageRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNSaliencyImageObservation.self) else { throw VisionError.unsupportedRequest("\(descriptor)") }
        return SaliencyImageObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generateObjectnessBasedSaliencyImage(self, v as! SaliencyImageObservation) }
}

public struct GenerateForegroundInstanceMaskRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = InstanceMaskObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: GenerateForegroundInstanceMaskRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: GenerateForegroundInstanceMaskRequest.Revision
    public static var supportedRevisions: [GenerateForegroundInstanceMaskRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .generateForegroundInstanceMaskRequest(revision) }
}
extension GenerateForegroundInstanceMaskRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNGenerateForegroundInstanceMaskRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: InstanceMaskObservation? = _vnPrimeira(p, VNInstanceMaskObservation.self).map { InstanceMaskObservation($0, descritor: descriptor) }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generateForegroundInstanceMask(self, v as! InstanceMaskObservation?) }
}

public struct GeneratePersonInstanceMaskRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = InstanceMaskObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: GeneratePersonInstanceMaskRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: GeneratePersonInstanceMaskRequest.Revision
    public static var supportedRevisions: [GeneratePersonInstanceMaskRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .generatePersonInstanceMaskRequest(revision) }
}
extension GeneratePersonInstanceMaskRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNGeneratePersonInstanceMaskRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: InstanceMaskObservation? = _vnPrimeira(p, VNInstanceMaskObservation.self).map { InstanceMaskObservation($0, descritor: descriptor) }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generatePersonInstanceMask(self, v as! InstanceMaskObservation?) }
}

// ---------------------------------------------------------------- documento, horizonte, retângulos, contornos

public struct DetectDocumentSegmentationRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = DetectedDocumentObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectDocumentSegmentationRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectDocumentSegmentationRequest.Revision
    public static var supportedRevisions: [DetectDocumentSegmentationRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectDocumentSegmentationRequest(revision) }
}
extension DetectDocumentSegmentationRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectDocumentSegmentationRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: DetectedDocumentObservation? = _vnPrimeira(p, VNRectangleObservation.self).flatMap { DetectedDocumentObservation($0) }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectDocumentSegmentation(self, v as! DetectedDocumentObservation?) }
}

public struct DetectHorizonRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = HorizonObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectHorizonRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectHorizonRequest.Revision
    public static var supportedRevisions: [DetectHorizonRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectHorizonRequest(revision) }
}
extension DetectHorizonRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectHorizonRequest(completionHandler: k)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let r: HorizonObservation? = _vnPrimeira(p, VNHorizonObservation.self).map { HorizonObservation($0, descritor: descriptor) }
        return r as Any
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectHorizon(self, v as! HorizonObservation?) }
}

public struct DetectRectanglesRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [RectangleObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectRectanglesRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var minimumAspectRatio: Float = 0.5
    public var maximumAspectRatio: Float = 1.0
    public var quadratureToleranceDegrees: Float = 30
    public var minimumSize: Float = 0.2
    public var minimumConfidence: Float = 0
    public var maximumObservations: Int = 1
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectRectanglesRequest.Revision
    public static var supportedRevisions: [DetectRectanglesRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectRectanglesRequest(revision) }
}
extension DetectRectanglesRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectRectanglesRequest(completionHandler: k)
        p.minimumAspectRatio = minimumAspectRatio
        p.maximumAspectRatio = maximumAspectRatio
        p.quadratureTolerance = quadratureToleranceDegrees
        p.minimumSize = minimumSize
        p.minimumConfidence = minimumConfidence
        p.maximumObservations = max(0, maximumObservations)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNRectangleObservation.self).map { RectangleObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectRectangles(self, v as! [RectangleObservation]) }
}

public struct DetectContoursRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = ContoursObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectContoursRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var contrastAdjustment: Float = 2.0
    /// o detector do libSystem binariza pela média da imagem; o pivô fica guardado para o Codable/igualdade
    public var contrastPivot: Float? = 0.5
    public var detectsDarkOnLight: Bool = true
    public var maximumImageDimension: Int = 512
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectContoursRequest.Revision
    public static var supportedRevisions: [DetectContoursRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectContoursRequest(revision) }
}
extension DetectContoursRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectContoursRequest(completionHandler: k)
        p.contrastAdjustment = contrastAdjustment
        p.detectsDarkOnLight = detectsDarkOnLight
        p.maximumImageDimension = max(64, maximumImageDimension)
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        guard let o = _vnPrimeira(p, VNContoursObservation.self) else { throw VisionError.operationFailed("O detector de contornos não produziu observação.") }
        return ContoursObservation(o, descritor: descriptor)
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectContours(self, v as! ContoursObservation) }
}

// ---------------------------------------------------------------- códigos de barras e texto

public struct DetectBarcodesRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [BarcodeObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision4
    }
    public init(_ revision: DetectBarcodesRequest.Revision? = nil) { self.revision = revision ?? .revision4 }
    /// as simbologias que o leitor do libSystem decodifica (supportedSymbologiesAndReturnError:)
    public var supportedSymbologies: [BarcodeSymbology] {
        var e: NSError? = nil
        return _vnStrings(VNDetectBarcodesRequest()._vnmosSimbologias(&e)).compactMap { BarcodeSymbology(_vnNome: $0) }
    }
    public var symbologies: [BarcodeSymbology] = BarcodeSymbology.allCases
    /// o leitor do libSystem não separa a parte composta: a opção só é guardada
    public var coalescesCompositeSymbologies: Bool = false
    public let revision: DetectBarcodesRequest.Revision
    public var regionOfInterest: NormalizedRect = .fullImage
    public static var supportedRevisions: [DetectBarcodesRequest.Revision] { [.revision4] }
    public var descriptor: RequestDescriptor { .detectBarcodesRequest(revision) }
}
extension DetectBarcodesRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNDetectBarcodesRequest(completionHandler: k)
        p.symbologies = _vnNSStrings(symbologies.map { $0._vnNome })
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNBarcodeObservation.self).map { BarcodeObservation($0, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectBarcodes(self, v as! [BarcodeObservation]) }
}

public struct DetectTextRectanglesRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [TextObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectTextRectanglesRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var reportCharacterBoxes: Bool = false
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectTextRectanglesRequest.Revision
    public static var supportedRevisions: [DetectTextRectanglesRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectTextRectanglesRequest(revision) }
}
extension DetectTextRectanglesRequest: _VNExecutavel {
    /// o libSystem não tem o VNDetectTextRectanglesRequest: a imagem é conferida e não há retângulos de texto
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? { nil }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        _vnObs(p, VNRectangleObservation.self).map { TextObservation($0, caracteres: reportCharacterBoxes ? [] : nil, descritor: descriptor) }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectTextRectangles(self, v as! [TextObservation]) }
}

public struct RecognizeTextRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = [RecognizedTextObservation]
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision3
    }
    public init(_ revision: RecognizeTextRequest.Revision? = nil) { self.revision = revision ?? .revision3 }
    public enum RecognitionLevel : CaseIterable, Sendable, Equatable, Codable, Hashable {
        case accurate
        case fast
    }
    public var minimumTextHeightFraction: Float = 0.03125
    public var recognitionLevel: RecognizeTextRequest.RecognitionLevel = .accurate
    public var automaticallyDetectsLanguage: Bool = false
    public var recognitionLanguages: [Locale.Language] = [Locale.Language(identifier: "en-US")]
    public var usesLanguageCorrection: Bool = true
    public var customWords: [String] = []
    /// os idiomas que o reconhecedor do libSystem declara (supportedRecognitionLanguagesAndReturnError:)
    public var supportedRecognitionLanguages: [Locale.Language] {
        var e: NSError? = nil
        return _vnStrings(VNRecognizeTextRequest()._vnmosIdiomas(&e)).map { Locale.Language(identifier: $0) }
    }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: RecognizeTextRequest.Revision
    public static var supportedRevisions: [RecognizeTextRequest.Revision] { [.revision3] }
    public var descriptor: RequestDescriptor { .recognizeTextRequest(revision) }
}
extension RecognizeTextRequest: _VNExecutavel {
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        let p = VNRecognizeTextRequest(completionHandler: k)
        p.recognitionLanguages = _vnNSStrings(recognitionLanguages.map { _vnIdioma($0) })
        p.customWords = _vnNSStrings(customWords)
        p.recognitionLevel = recognitionLevel == .fast ? 1 : 0          // VNRequestTextRecognitionLevel
        p.usesLanguageCorrection = usesLanguageCorrection
        p.minimumTextHeight = minimumTextHeightFraction
        _vnROI(p, regionOfInterest)
        return p
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        let idiomas = recognitionLanguages
        return _vnObs(p, VNRecognizedTextObservation.self).map {
            RecognizedTextObservation($0, idiomas: idiomas, maxCandidatos: 10, descritor: descriptor)
        }
    }
    func _vnCaso(_ v: Any) -> VisionResult { .recognizeText(self, v as! [RecognizedTextObservation]) }
}

// ---------------------------------------------------------------- mancha de lente

public struct DetectLensSmudgeRequest : ImageProcessingRequest {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal var _vnDisp = _VNDispositivos()
    public typealias Result = SmudgeObservation
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public init(_ revision: DetectLensSmudgeRequest.Revision? = nil) { self.revision = revision ?? .revision1 }
    public var regionOfInterest: NormalizedRect = .fullImage
    public let revision: DetectLensSmudgeRequest.Revision
    public var cropAndScaleAction: ImageCropAndScaleAction = .scaleToFill
    public static var supportedRevisions: [DetectLensSmudgeRequest.Revision] { [.revision1] }
    public var descriptor: RequestDescriptor { .detectLensSmudgeRequest(revision) }
}
extension DetectLensSmudgeRequest: _VNExecutavel {
    /// o mOS não tem o modelo de mancha de lente: a imagem é conferida e o pedido lança unsupportedRequest
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? { nil }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        throw VisionError.unsupportedRequest("\(descriptor): o detector de mancha de lente não está disponível.")
    }
    func _vnCaso(_ v: Any) -> VisionResult { .detectLensSmudge(self, v as! SmudgeObservation) }
}
