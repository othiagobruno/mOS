// mOS — overlay Swift do Vision: os protocolos (VisionRequest, ImageProcessingRequest, VisionObservation...), o
// RequestDescriptor, o VisionResult, o ImageRequestHandler, o TargetedImageRequestHandler e o VideoProcessor.
// Cada pedido Swift (VisionOnda6Pedidos*.swift) segue o protocolo interno _VNExecutavel: monta o pedido ObjC do
// libSystem (VN*Request), e depois converte os resultados dele nas observações Swift. Os requisitos de dispositivo
// (supportedComputeStageDevices, computeDevice(for:), setComputeDevice) ficam em VisionOnda14Dispositivos.swift.
@_exported import Vision
import CoreML
import Foundation
import CoreGraphics
import CoreMedia

// ---------------------------------------------------------------- ponte interna pedido Swift -> pedido ObjC

internal protocol _VNExecutavel {
    /// o pedido ObjC configurado; nil quando o libSystem não tem a classe (então só a imagem é conferida). Com um
    /// bloco de conclusão (VideoProcessor), um pedido novo que chama o bloco a cada quadro; sem ele, os pedidos com
    /// estado devolvem o próprio objeto ObjC que guarda o estado entre quadros
    func _vnPedido(_ conclusao: VNRequestCompletionHandler?) throws -> VNRequest?
    /// os resultados do pedido ObjC já executado, no tipo Result do pedido Swift
    func _vnColher(_ pedido: VNRequest?) throws -> Any
    /// o caso do VisionResult para o performAll
    func _vnCaso(_ valor: Any) -> VisionResult
    func _vnAuxiliares() throws -> [VNRequest]
    func _vnColher(_ pedido: VNRequest?, auxiliares: [VNRequest]) throws -> Any
}
extension _VNExecutavel {
    /// pedidos ObjC que rodam junto com o principal no mesmo handler (o RecognizeDocumentsRequest junta o texto e os
    /// códigos de barras); a maioria não tem nenhum
    func _vnAuxiliares() throws -> [VNRequest] { [] }
    func _vnColher(_ pedido: VNRequest?, auxiliares: [VNRequest]) throws -> Any { try _vnColher(pedido) }
}
/// pedidos com imagem-alvo (registro de imagem e fluxo óptico): o pedido ObjC é um VNTargetedImageRequest
internal protocol _VNExecutavelAlvo: _VNExecutavel {
    func _vnPedido(alvo: _VNAlvo, _ conclusao: VNRequestCompletionHandler?) throws -> VNRequest?
}

internal func _vnRodar(_ e: any _VNExecutavel, _ a: _VNAlvo, _ o: CGImagePropertyOrientation?) throws -> Any {
    let p = try e._vnPedido(nil)
    let x = try e._vnAuxiliares()
    try _vnExecutar((p.map { [$0] } ?? []) + x, a, o)
    return try e._vnColher(p, auxiliares: x)
}
internal func _vnRodarAlvo(_ e: any _VNExecutavelAlvo, fonte: _VNAlvo, alvo: _VNAlvo,
                           _ o: CGImagePropertyOrientation?) throws -> Any {
    let p = try e._vnPedido(alvo: try _vnImagemAlvo(alvo), nil)
    try _vnExecutar(p.map { [$0] } ?? [], fonte, o)
    return try e._vnColher(p)
}
internal func _vnPerform<T: VisionRequest>(_ r: T, _ a: _VNAlvo, _ o: CGImagePropertyOrientation?) throws -> T.Result {
    guard let e = r as? any _VNExecutavel else { throw VisionError.unsupportedRequest("\(r.descriptor)") }
    try _vnConferirDispositivos(r)
    guard let v = try _vnRodar(e, a, o) as? T.Result else { throw VisionError.internalError("Resultado de tipo inesperado.") }
    return v
}
internal func _vnPerformAlvo<T: VisionRequest>(_ r: T, fonte: _VNAlvo, alvo: _VNAlvo,
                                               _ o: CGImagePropertyOrientation?) throws -> T.Result {
    guard let e = r as? any _VNExecutavelAlvo else { throw VisionError.unsupportedRequest("\(r.descriptor)") }
    try _vnConferirDispositivos(r)
    guard let v = try _vnRodarAlvo(e, fonte: fonte, alvo: alvo, o) as? T.Result else {
        throw VisionError.internalError("Resultado de tipo inesperado.")
    }
    return v
}
/// observações ObjC de um pedido já executado
@inline(__always) internal func _vnObs<T: AnyObject>(_ p: VNRequest?, _ t: T.Type) -> [T] { _vnArray(p?.results, as: t) }

/// regionOfInterest -> VNImageBasedRequest
@inline(__always) internal func _vnROI(_ p: VNImageBasedRequest, _ r: NormalizedRect) { p.regionOfInterest = r.cgRect }

// ---------------------------------------------------------------- protocolos públicos

public protocol VisionObservation : CustomStringConvertible, Decodable, Encodable, Hashable, Sendable {
    var uuid: UUID { get }
    var confidence: Float { get }
    var timeRange: CMTimeRange? { get }
    var originatingRequestDescriptor: RequestDescriptor? { get }
    func hash(into hasher: inout Hasher)
    var description: String { get }
}
extension VisionObservation {
    /// as observações são identificadas pelo uuid (o == de cada uma compara todos os campos)
    public func hash(into hasher: inout Hasher) { hasher.combine(uuid) }
}

public protocol VisionRequest : CustomStringConvertible, Hashable, Sendable {
    var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { get }
    func computeDevice(for computeStage: ComputeStage) -> MLComputeDevice?
    mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage)
    var descriptor: RequestDescriptor { get }
    associatedtype Result
}
extension VisionRequest {
    public var description: String { descriptor.description }
}

public protocol ImageProcessingRequest : VisionRequest {
    var regionOfInterest: NormalizedRect { get set }
    func perform(on pixelBuffer: CVPixelBuffer, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
    func perform(on url: URL, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
    func perform(on image: CGImage, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
    func perform(on image: CIImage, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
    func perform(on sampleBuffer: CMSampleBuffer, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
    func perform(on data: Data, orientation: CGImagePropertyOrientation?) async throws -> Self.Result
}
extension ImageProcessingRequest {
    public func perform(on pixelBuffer: CVPixelBuffer, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .pb(pixelBuffer), orientation)
    }
    public func perform(on url: URL, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .url(url), orientation)
    }
    public func perform(on image: CGImage, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .cg(image), orientation)
    }
    public func perform(on image: CIImage, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .ci(image), orientation)
    }
    public func perform(on sampleBuffer: CMSampleBuffer, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .sb(sampleBuffer), orientation)
    }
    public func perform(on data: Data, orientation: CGImagePropertyOrientation? = nil) async throws -> Self.Result {
        try _vnPerform(self, .data(data), orientation)
    }
}

public protocol StatefulRequest : VisionRequest {
    var minimumLatencyFrameCount: Int { get }
    var frameAnalysisSpacing: CMTime { get }
}
extension StatefulRequest {
    /// um quadro basta para os pedidos com estado do mOS (os que precisam de histórico informam o próprio valor)
    public var minimumLatencyFrameCount: Int { 1 }
}
extension StatefulRequest {
    /// os pedidos com estado são classes: a igualdade é a identidade do objeto, que guarda o estado entre quadros
    public static func == (lhs: Self, rhs: Self) -> Bool { (lhs as AnyObject) === (rhs as AnyObject) }
    public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self as AnyObject)) }
}

public protocol TargetedRequest : VisionRequest {
}

public protocol BoundingBoxProviding {
    var boundingBox: NormalizedRect { get }
}
public protocol QuadrilateralProviding : BoundingBoxProviding {
    var topLeft: NormalizedPoint { get }
    var topRight: NormalizedPoint { get }
    var bottomRight: NormalizedPoint { get }
    var bottomLeft: NormalizedPoint { get }
}
extension QuadrilateralProviding {
    public var boundingBox: NormalizedRect { _vnCaixa([topLeft, topRight, bottomRight, bottomLeft]) }
}
public typealias NormalizedRegion = ContoursObservation.Contour
public protocol BoundingRegionProviding {
    var boundingRegion: NormalizedRegion { get }
}

public protocol PoseProviding {
    associatedtype PoseJointName : Decodable, Encodable, Hashable, RawRepresentable where Self.PoseJointName.RawValue == String
    associatedtype PoseJointsGroupName : CaseIterable, RawRepresentable where Self.PoseJointsGroupName.RawValue == String
    var availableJointNames: [Self.PoseJointName] { get }
    var availableJointsGroupNames: [Self.PoseJointsGroupName] { get }
    func joint(for jointName: Self.PoseJointName) -> Joint?
    func allJoints(in groupName: Self.PoseJointsGroupName?) -> [Self.PoseJointName : Joint]
}

// ---------------------------------------------------------------- RequestDescriptor

public enum RequestDescriptor : CustomStringConvertible, Equatable, Sendable, Codable, Hashable {
    case detectFaceRectanglesRequest(DetectFaceRectanglesRequest.Revision)
    case detectHumanRectanglesRequest(DetectHumanRectanglesRequest.Revision)
    case classifyImageRequest(ClassifyImageRequest.Revision)
    case calculateImageAestheticsScoresRequest(CalculateImageAestheticsScoresRequest.Revision)
    case coreMLRequest(CoreMLRequest.Revision)
    case detectAnimalBodyPoseRequest(DetectAnimalBodyPoseRequest.Revision)
    case detectBarcodesRequest(DetectBarcodesRequest.Revision)
    case detectContoursRequest(DetectContoursRequest.Revision)
    case detectDocumentSegmentationRequest(DetectDocumentSegmentationRequest.Revision)
    case detectFaceCaptureQualityRequest(DetectFaceCaptureQualityRequest.Revision)
    case detectFaceLandmarksRequest(DetectFaceLandmarksRequest.Revision)
    case detectHorizonRequest(DetectHorizonRequest.Revision)
    case detectHumanBodyPoseRequest(DetectHumanBodyPoseRequest.Revision)
    case detectHumanBodyPose3DRequest(DetectHumanBodyPose3DRequest.Revision)
    case detectHumanHandPoseRequest(DetectHumanHandPoseRequest.Revision)
    case detectRectanglesRequest(DetectRectanglesRequest.Revision)
    case detectTextRectanglesRequest(DetectTextRectanglesRequest.Revision)
    case detectTrajectoriesRequest(DetectTrajectoriesRequest.Revision)
    case detectLensSmudgeRequest(DetectLensSmudgeRequest.Revision)
    case generateAttentionBasedSaliencyImageRequest(GenerateAttentionBasedSaliencyImageRequest.Revision)
    case generateImageFeaturePrintRequest(GenerateImageFeaturePrintRequest.Revision)
    case generateForegroundInstanceMaskRequest(GenerateForegroundInstanceMaskRequest.Revision)
    case generateObjectnessBasedSaliencyImageRequest(GenerateObjectnessBasedSaliencyImageRequest.Revision)
    case generatePersonSegmentationRequest(GeneratePersonSegmentationRequest.Revision)
    case generatePersonInstanceMaskRequest(GeneratePersonInstanceMaskRequest.Revision)
    case generateIterativeSegmentationRequest(GenerateIterativeSegmentationRequest.Revision)
    case recognizeAnimalsRequest(RecognizeAnimalsRequest.Revision)
    case recognizeDocumentsRequest(RecognizeDocumentsRequest.Revision)
    case recognizeTextRequest(RecognizeTextRequest.Revision)
    case trackHomographicImageRegistrationRequest(TrackHomographicImageRegistrationRequest.Revision)
    case trackObjectRequest(TrackObjectRequest.Revision)
    case trackOpticalFlowRequest(TrackOpticalFlowRequest.Revision)
    case trackRectangleRequest(TrackRectangleRequest.Revision)
    case trackTranslationalImageRegistrationRequest(TrackTranslationalImageRegistrationRequest.Revision)

    /// nome do pedido e revisão, pelo reflexo do caso (sem passar pelo próprio description)
    public var description: String {
        guard let filho = Mirror(reflecting: self).children.first else { return "RequestDescriptor" }
        let nome = filho.label ?? "request"
        let pedido = nome.prefix(1).uppercased() + nome.dropFirst()
        return "\(pedido) \(filho.value)"
    }
}

// ---------------------------------------------------------------- VisionResult

public enum VisionResult : Sendable {
    case detectFaceRectangles(DetectFaceRectanglesRequest, [FaceObservation])
    case detectHumanRectangles(DetectHumanRectanglesRequest, [HumanObservation])
    case error(any VisionRequest, any Error)
    case calculateImageAestheticsScores(CalculateImageAestheticsScoresRequest, ImageAestheticsScoresObservation)
    case classifyImage(ClassifyImageRequest, [ClassificationObservation])
    case coreML(CoreMLRequest, [any VisionObservation])
    case detectAnimalBodyPose(DetectAnimalBodyPoseRequest, [AnimalBodyPoseObservation])
    case detectBarcodes(DetectBarcodesRequest, [BarcodeObservation])
    case detectContours(DetectContoursRequest, ContoursObservation)
    case detectDocumentSegmentation(DetectDocumentSegmentationRequest, DetectedDocumentObservation?)
    case detectFaceCaptureQuality(DetectFaceCaptureQualityRequest, [FaceObservation])
    case detectFaceLandmarks(DetectFaceLandmarksRequest, [FaceObservation])
    case detectHorizon(DetectHorizonRequest, HorizonObservation?)
    case detectHumanBodyPose(DetectHumanBodyPoseRequest, [HumanBodyPoseObservation])
    case detectHumanBodyPose3D(DetectHumanBodyPose3DRequest, [HumanBodyPose3DObservation])
    case detectHumanHandPose(DetectHumanHandPoseRequest, [HumanHandPoseObservation])
    case detectLensSmudge(DetectLensSmudgeRequest, SmudgeObservation)
    case detectRectangles(DetectRectanglesRequest, [RectangleObservation])
    case detectTextRectangles(DetectTextRectanglesRequest, [TextObservation])
    case detectTrajectories(DetectTrajectoriesRequest, [TrajectoryObservation])
    case generateAttentionBasedSaliencyImage(GenerateAttentionBasedSaliencyImageRequest, SaliencyImageObservation)
    case generateImageFeaturePrint(GenerateImageFeaturePrintRequest, FeaturePrintObservation)
    case generateForegroundInstanceMask(GenerateForegroundInstanceMaskRequest, InstanceMaskObservation?)
    case generateObjectnessBasedSaliencyImage(GenerateObjectnessBasedSaliencyImageRequest, SaliencyImageObservation)
    case generatePersonSegmentation(GeneratePersonSegmentationRequest, PixelBufferObservation)
    case generatePersonInstanceMask(GeneratePersonInstanceMaskRequest, InstanceMaskObservation?)
    case generateIterativeSegmentation(GenerateIterativeSegmentationRequest, PixelBufferObservation?)
    case recognizeAnimals(RecognizeAnimalsRequest, [RecognizedObjectObservation])
    case recognizeText(RecognizeTextRequest, [RecognizedTextObservation])
    case recognizeDocuments(RecognizeDocumentsRequest, [DocumentObservation])
    case trackHomographicImageRegistration(TrackHomographicImageRegistrationRequest, ImageHomographicAlignmentObservation)
    case trackObject(TrackObjectRequest, DetectedObjectObservation?)
    case trackOpticalFlow(TrackOpticalFlowRequest, OpticalFlowObservation?)
    case trackRectangle(TrackRectangleRequest, RectangleObservation?)
    case trackTranslationalImageRegistration(TrackTranslationalImageRegistrationRequest, ImageTranslationAlignmentObservation)

    /// (caso, pedido, resultado) comparáveis, para o ==
    private var _partes: (String, AnyHashable, AnyHashable) {
        switch self {
        case .detectFaceRectangles(let r, let v): return ("detectFaceRectangles", AnyHashable(r), AnyHashable(v))
        case .detectHumanRectangles(let r, let v): return ("detectHumanRectangles", AnyHashable(r), AnyHashable(v))
        case .error(let r, let e): return ("error", AnyHashable(r), AnyHashable("\(e)"))
        case .calculateImageAestheticsScores(let r, let v): return ("calculateImageAestheticsScores", AnyHashable(r), AnyHashable(v))
        case .classifyImage(let r, let v): return ("classifyImage", AnyHashable(r), AnyHashable(v))
        case .coreML(let r, let v): return ("coreML", AnyHashable(r), AnyHashable(v.map { $0.uuid }))
        case .detectAnimalBodyPose(let r, let v): return ("detectAnimalBodyPose", AnyHashable(r), AnyHashable(v))
        case .detectBarcodes(let r, let v): return ("detectBarcodes", AnyHashable(r), AnyHashable(v))
        case .detectContours(let r, let v): return ("detectContours", AnyHashable(r), AnyHashable(v))
        case .detectDocumentSegmentation(let r, let v): return ("detectDocumentSegmentation", AnyHashable(r), AnyHashable(v))
        case .detectFaceCaptureQuality(let r, let v): return ("detectFaceCaptureQuality", AnyHashable(r), AnyHashable(v))
        case .detectFaceLandmarks(let r, let v): return ("detectFaceLandmarks", AnyHashable(r), AnyHashable(v))
        case .detectHorizon(let r, let v): return ("detectHorizon", AnyHashable(r), AnyHashable(v))
        case .detectHumanBodyPose(let r, let v): return ("detectHumanBodyPose", AnyHashable(r), AnyHashable(v))
        case .detectHumanBodyPose3D(let r, let v): return ("detectHumanBodyPose3D", AnyHashable(r), AnyHashable(v))
        case .detectHumanHandPose(let r, let v): return ("detectHumanHandPose", AnyHashable(r), AnyHashable(v))
        case .detectLensSmudge(let r, let v): return ("detectLensSmudge", AnyHashable(r), AnyHashable(v))
        case .detectRectangles(let r, let v): return ("detectRectangles", AnyHashable(r), AnyHashable(v))
        case .detectTextRectangles(let r, let v): return ("detectTextRectangles", AnyHashable(r), AnyHashable(v))
        case .detectTrajectories(let r, let v): return ("detectTrajectories", AnyHashable(r), AnyHashable(v))
        case .generateAttentionBasedSaliencyImage(let r, let v): return ("generateAttentionBasedSaliencyImage", AnyHashable(r), AnyHashable(v))
        case .generateImageFeaturePrint(let r, let v): return ("generateImageFeaturePrint", AnyHashable(r), AnyHashable(v))
        case .generateForegroundInstanceMask(let r, let v): return ("generateForegroundInstanceMask", AnyHashable(r), AnyHashable(v))
        case .generateObjectnessBasedSaliencyImage(let r, let v): return ("generateObjectnessBasedSaliencyImage", AnyHashable(r), AnyHashable(v))
        case .generatePersonSegmentation(let r, let v): return ("generatePersonSegmentation", AnyHashable(r), AnyHashable(v))
        case .generatePersonInstanceMask(let r, let v): return ("generatePersonInstanceMask", AnyHashable(r), AnyHashable(v))
        case .generateIterativeSegmentation(let r, let v): return ("generateIterativeSegmentation", AnyHashable(r), AnyHashable(v))
        case .recognizeAnimals(let r, let v): return ("recognizeAnimals", AnyHashable(r), AnyHashable(v))
        case .recognizeText(let r, let v): return ("recognizeText", AnyHashable(r), AnyHashable(v))
        case .recognizeDocuments(let r, let v): return ("recognizeDocuments", AnyHashable(r), AnyHashable(v))
        case .trackHomographicImageRegistration(let r, let v): return ("trackHomographicImageRegistration", AnyHashable(r), AnyHashable(v))
        case .trackObject(let r, let v): return ("trackObject", AnyHashable(r), AnyHashable(v))
        case .trackOpticalFlow(let r, let v): return ("trackOpticalFlow", AnyHashable(r), AnyHashable(v))
        case .trackRectangle(let r, let v): return ("trackRectangle", AnyHashable(r), AnyHashable(v))
        case .trackTranslationalImageRegistration(let r, let v): return ("trackTranslationalImageRegistration", AnyHashable(r), AnyHashable(v))
        }
    }
}
extension VisionResult : Equatable, CustomStringConvertible {
    public static func == (lhs: VisionResult, rhs: VisionResult) -> Bool {
        let a = lhs._partes, b = rhs._partes
        return a.0 == b.0 && a.1 == b.1 && a.2 == b.2
    }
    public var description: String {
        let p = _partes
        return "\(p.0)(\(p.1), \(p.2))"
    }
}

// ---------------------------------------------------------------- ImageRequestHandler

final public class ImageRequestHandler : @unchecked Sendable {
    internal let _alvo: _VNAlvo
    internal let _orientacao: CGImagePropertyOrientation?
    internal init(_alvo: _VNAlvo, _orientacao: CGImagePropertyOrientation?) {
        self._alvo = _alvo
        self._orientacao = _orientacao
    }
    public init(_ imageURL: URL, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .url(imageURL); self._orientacao = orientation
    }
    public init(_ image: CGImage, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .cg(image); self._orientacao = orientation
    }
    public init(_ image: CIImage, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .ci(image); self._orientacao = orientation
    }
    /// os pedidos do mOS não usam profundidade: depthData é aceito e ignorado
    public init(_ pixelBuffer: CVPixelBuffer, depthData: AVDepthData? = nil, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .pb(pixelBuffer); self._orientacao = orientation
    }
    public init(_ sampleBuffer: CMSampleBuffer, depthData: AVDepthData? = nil, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .sb(sampleBuffer); self._orientacao = orientation
    }
    public init(_ data: Data, orientation: CGImagePropertyOrientation? = nil) {
        self._alvo = .data(data); self._orientacao = orientation
    }
    final public func perform<T>(_ request: T) async throws -> T.Result where T : VisionRequest {
        try _vnPerform(request, _alvo, _orientacao)
    }
    final public func perform<each T>(_ request: repeat each T) async throws -> (repeat (each T).Result) where repeat each T : VisionRequest {
        let alvo = _alvo, o = _orientacao
        return try (repeat _vnPerform(each request, alvo, o))
    }
    final public func performAll(_ requests: some Collection<any VisionRequest>) -> some AsyncSequence<VisionResult, Never> {
        let lista: [any VisionRequest] = Array(requests)
        let alvo = _alvo, o = _orientacao
        return AsyncStream<VisionResult> { cont in
            for r in lista { cont.yield(_vnResultado(r) { try _vnRodar($0, alvo, o) }) }
            cont.finish()
        }
    }
}

internal func _vnResultado(_ r: any VisionRequest, _ rodar: (any _VNExecutavel) throws -> Any) -> VisionResult {
    guard let e = r as? any _VNExecutavel else { return .error(r, VisionError.unsupportedRequest("\(r.descriptor)")) }
    do { try _vnConferirDispositivos(r); return e._vnCaso(try rodar(e)) } catch { return .error(r, error) }
}

final public class TargetedImageRequestHandler : Sendable {
    internal let _fonte: _VNAlvo
    internal let _alvo: _VNAlvo
    internal let _orientacao: CGImagePropertyOrientation?
    internal init(_fonte: _VNAlvo, _alvo: _VNAlvo, _orientacao: CGImagePropertyOrientation?) {
        self._fonte = _fonte
        self._alvo = _alvo
        self._orientacao = _orientacao
    }
    public init(sourceURL: URL, targetURL: URL, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .url(sourceURL); self._alvo = .url(targetURL); self._orientacao = orientation
    }
    public init(source: CGImage, target: CGImage, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .cg(source); self._alvo = .cg(target); self._orientacao = orientation
    }
    public init(source: CIImage, target: CIImage, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .ci(source); self._alvo = .ci(target); self._orientacao = orientation
    }
    public init(source: CVPixelBuffer, target: CVPixelBuffer, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .pb(source); self._alvo = .pb(target); self._orientacao = orientation
    }
    public init(source: CMSampleBuffer, target: CMSampleBuffer, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .sb(source); self._alvo = .sb(target); self._orientacao = orientation
    }
    public init(source: Data, target: Data, orientation: CGImagePropertyOrientation? = nil) {
        self._fonte = .data(source); self._alvo = .data(target); self._orientacao = orientation
    }
    final public func perform<T>(_ request: T) async throws -> T.Result where T : TargetedRequest {
        try _vnPerformAlvo(request, fonte: _fonte, alvo: _alvo, _orientacao)
    }
    final public func perform<each T>(_ request: repeat each T) async throws -> (repeat (each T).Result) where repeat each T : TargetedRequest {
        let f = _fonte, a = _alvo, o = _orientacao
        return try (repeat _vnPerformAlvo(each request, fonte: f, alvo: a, o))
    }
    final public func performAll(_ requests: some Collection<any TargetedRequest>) -> some AsyncSequence<VisionResult, Never> {
        let lista: [any TargetedRequest] = Array(requests)
        let f = _fonte, a = _alvo, o = _orientacao
        return AsyncStream<VisionResult> { cont in
            for r in lista {
                let v = _vnResultado(r) { e in
                    guard let ea = e as? any _VNExecutavelAlvo else {
                        throw VisionError.unsupportedRequest("O pedido não aceita imagem-alvo.")
                    }
                    return try _vnRodarAlvo(ea, fonte: f, alvo: a, o)
                }
                cont.yield(v)
            }
            cont.finish()
        }
    }
}

// ---------------------------------------------------------------- VideoProcessor (VNVideoProcessor do libSystem, que lê
// o vídeo pelo AVAssetReader e entrega cada quadro aos pedidos na cadência pedida)

final public class VideoProcessor : @unchecked Sendable {
    public enum Cadence : Sendable, Equatable, Hashable {
        case timeInterval(_: CMTime)
        case frameInterval(_: Int)
    }
    /// um pedido registrado: o pedido ObjC (com o bloco que entrega cada quadro ao fluxo) e o fim do fluxo
    fileprivate final class _Registro: @unchecked Sendable {
        let chave: AnyHashable
        let pedido: VNRequest
        let terminar: ((any Error)?) -> Void
        init(chave: AnyHashable, pedido: VNRequest, terminar: @escaping ((any Error)?) -> Void) {
            self.chave = chave; self.pedido = pedido; self.terminar = terminar
        }
    }
    fileprivate actor _Estado {
        var registros: [_Registro] = []
        func adicionar(_ r: _Registro) { registros.append(r) }
        func remover(_ chave: AnyHashable) -> _Registro? {
            guard let i = registros.firstIndex(where: { $0.chave == chave }) else { return nil }
            return registros.remove(at: i)
        }
        func todos() -> [_Registro] { registros }
    }
    private let _processador: VNVideoProcessor
    private let _estado = _Estado()

    public init(_ videoURL: URL) {
        _processador = VNVideoProcessor(url: videoURL._bridgeToObjectiveC())
    }
    final public func addRequest<T>(_ request: T, cadence: VideoProcessor.Cadence? = nil) async throws -> some AsyncSequence<T.Result, any Error> where T : VisionRequest {
        guard let e = request as? any _VNExecutavel else { throw VisionError.unsupportedRequest("\(request.descriptor)") }
        var cont: AsyncThrowingStream<T.Result, any Error>.Continuation? = nil
        let fluxo = AsyncThrowingStream<T.Result, any Error> { cont = $0 }
        let saida = cont
        let conclusao: VNRequestCompletionHandler = { p, _ in
            // o libSystem chama o bloco a cada quadro analisado, com os results daquele quadro
            guard let q = p as? VNRequest, let v = try? e._vnColher(q) as? T.Result else { return }
            saida?.yield(v)
        }
        guard let pedido = try e._vnPedido(conclusao) else {
            throw VisionError.unsupportedRequest("\(request.descriptor)")
        }
        let opcoes = VNVideoProcessorRequestProcessingOptions()
        switch cadence {
        case .timeInterval(let t)?: opcoes.cadence = VNVideoProcessorTimeIntervalCadence(timeInterval: t.seconds)
        case .frameInterval(let n)?: opcoes.cadence = VNVideoProcessorFrameRateCadence(frameRate: n)
        case nil: break
        }
        let registro = _Registro(chave: AnyHashable(request), pedido: pedido, terminar: { erro in
            if let erro = erro { saida?.finish(throwing: erro) } else { saida?.finish() }
        })
        var erro: NSError? = nil
        if !_processador.add(pedido, processingOptions: opcoes, error: &erro) { throw _vnErro(erro) }
        await _estado.adicionar(registro)
        return fluxo
    }
    final public func removeRequest(_ request: any VisionRequest) async -> Bool {
        let chave = AnyHashable(request)
        guard let r = await _estado.remover(chave) else { return false }
        var erro: NSError? = nil
        let ok = _processador.remove(r.pedido, error: &erro)
        r.terminar(nil)
        return ok
    }
    final public func cancel() async {
        _processador.cancel()
    }
    /// roda a análise numa tarefa; a cada quadro o bloco de cada pedido entrega o resultado ao fluxo dele, e no fim
    /// (ou no erro) os fluxos terminam
    final public func startAnalysis(of timeRange: CMTimeRange? = nil) {
        let processador = _processador, estado = _estado
        let faixa = timeRange ?? CMTimeRange(start: .zero, duration: .invalid)
        Task.detached {
            let registros = await estado.todos()
            var erro: NSError? = nil
            let ok = processador.analyze(faixa, error: &erro)
            for r in registros { r.terminar(ok ? nil : _vnErro(erro)) }
        }
    }
}
