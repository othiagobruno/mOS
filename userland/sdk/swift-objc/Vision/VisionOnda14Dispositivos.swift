// mOS — overlay Swift do Vision, onda 14: os dispositivos de cálculo dos pedidos (supportedComputeStageDevices,
// computeDevice(for:), setComputeDevice(_:for:)) dos pedidos Swift e do VNRequest, com o MLComputeDevice do módulo Swift
// do CoreML do mOS (userland/sdk/swift-objc/CoreML).
//
// O libSystem roda todos os pedidos do Vision na CPU: cada pedido anuncia a etapa principal com os dispositivos de CPU
// que o CoreML do mOS lista (MLComputeDevice.allComputeDevices). A escolha feita com setComputeDevice fica guardada no
// pedido (o campo _vnDisp/_vnDispC declarado no corpo de cada um) e é conferida no perform, como no Vision: uma etapa
// que o pedido não tem termina com VisionError.unsupportedComputeStage e um dispositivo fora da lista com
// VisionError.unsupportedComputeDevice. Escolher nil volta à escolha automática.
@_exported import Vision
import CoreML
import Foundation
import ObjectiveC

/// a escolha de dispositivo por etapa de um pedido
internal struct _VNDispositivos: Hashable, Sendable {
    var escolhidos: [ComputeStage: MLComputeDevice] = [:]
    mutating func definir(_ d: MLComputeDevice?, _ s: ComputeStage) {
        if let d = d { escolhidos[s] = d } else { escolhidos.removeValue(forKey: s) }
    }
}

/// os dispositivos de CPU do CoreML do mOS
internal func _vnDispositivosCPU() -> [MLComputeDevice] {
    MLComputeDevice.allComputeDevices.filter { if case .cpu = $0 { return true }; return false }
}

/// as etapas e os dispositivos em que o libSystem roda um pedido: a etapa principal, na CPU
internal func _vnEtapasSuportadas() -> [ComputeStage: [MLComputeDevice]] { [.main: _vnDispositivosCPU()] }

/// o pedido guarda uma escolha de dispositivo
internal protocol _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice?
}

/// confere as escolhas de dispositivo antes de rodar o pedido
internal func _vnConferirDispositivos<T: VisionRequest>(_ r: T) throws {
    let sup = r.supportedComputeStageDevices
    for s in [ComputeStage.main, ComputeStage.postProcessing] {
        guard let d = r.computeDevice(for: s) else { continue }
        guard let lista = sup[s] else { throw VisionError.unsupportedComputeStage("\(s)") }
        guard lista.contains(d) else { throw VisionError.unsupportedComputeDevice("\(d)") }
    }
}

extension VisionRequest {
    /// o dispositivo escolhido para a etapa, ou nil quando o Vision escolhe sozinho
    public func computeDevice(for computeStage: ComputeStage) -> MLComputeDevice? {
        (self as? any _VNComDispositivos)?._vnEscolhido(computeStage)
    }
    /// as etapas e os dispositivos do pedido (os pedidos que o SDK não declara um a um)
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension CalculateImageAestheticsScoresRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension ClassifyImageRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension CoreMLRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension DetectAnimalBodyPoseRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectBarcodesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectContoursRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectDocumentSegmentationRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectFaceCaptureQualityRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectFaceLandmarksRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectFaceRectanglesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension DetectHorizonRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectHumanBodyPose3DRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension DetectHumanBodyPoseRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectHumanHandPoseRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectHumanRectanglesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension DetectLensSmudgeRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectRectanglesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension DetectTextRectanglesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension DetectTrajectoriesRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
    final public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension GenerateAttentionBasedSaliencyImageRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension GenerateForegroundInstanceMaskRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension GenerateImageFeaturePrintRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension GenerateIterativeSegmentationRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
    final public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension GenerateObjectnessBasedSaliencyImageRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
}

extension GeneratePersonInstanceMaskRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension GeneratePersonSegmentationRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension RecognizeAnimalsRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension RecognizeDocumentsRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension RecognizeTextRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDisp.escolhidos[s] }
    public mutating func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDisp.definir(computeDevice, computeStage)
    }
    public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

extension TrackHomographicImageRegistrationRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension TrackObjectRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension TrackOpticalFlowRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension TrackRectangleRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
}

extension TrackTranslationalImageRegistrationRequest: _VNComDispositivos {
    func _vnEscolhido(_ s: ComputeStage) -> MLComputeDevice? { _vnDispC.v.escolhidos[s] }
    final public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: ComputeStage) {
        _vnDispC.v.definir(computeDevice, computeStage)
    }
    final public var supportedComputeStageDevices: [ComputeStage : [MLComputeDevice]] { _vnEtapasSuportadas() }
}

// ---------------------------------------------------------------- VNRequest (a API anterior ao macOS 15)

/// as chaves dos objetos associados que guardam as escolhas de um VNRequest (uma por etapa; o valor é o objeto ObjC do
/// dispositivo do CoreML)
nonisolated(unsafe) private var _vnChavePrincipal: UInt8 = 0
nonisolated(unsafe) private var _vnChavePos: UInt8 = 0

extension VNComputeStage: Hashable {
    public static func == (a: VNComputeStage, b: VNComputeStage) -> Bool { _vnStr(a.rawValue) == _vnStr(b.rawValue) }
    public func hash(into hasher: inout Hasher) { hasher.combine(_vnStr(rawValue)) }
}

/// o objeto ObjC do CoreML como MLComputeDevice
private func _vnDispositivo(_ o: AnyObject) -> MLComputeDevice? {
    if let c = o as? MLCPUComputeDevice { return .cpu(c) }
    if let g = o as? MLGPUComputeDevice { return .gpu(g) }
    if let n = o as? MLNeuralEngineComputeDevice { return .neuralEngine(n) }
    return nil
}
/// o objeto ObjC por trás do MLComputeDevice
private func _vnObjetoDispositivo(_ d: MLComputeDevice) -> AnyObject {
    switch d {
    case .cpu(let c): return c
    case .gpu(let g): return g
    case .neuralEngine(let n): return n
    }
}

extension VNRequest {
    /// a chave da etapa; nil para uma etapa que o Vision não tem (a escolha é ignorada, como no Vision)
    private func _vnChave(_ s: VNComputeStage) -> UnsafeRawPointer? {
        if s == VNComputeStage.main { return withUnsafePointer(to: &_vnChavePrincipal) { UnsafeRawPointer($0) } }
        if s == VNComputeStage.postProcessing { return withUnsafePointer(to: &_vnChavePos) { UnsafeRawPointer($0) } }
        return nil
    }
    /// as etapas do pedido e os dispositivos de cada uma: a etapa principal, na CPU
    @nonobjc public var supportedComputeStageDevices: [VNComputeStage : [MLComputeDevice]] {
        get throws { [VNComputeStage.main: _vnDispositivosCPU()] }
    }
    /// o dispositivo escolhido para a etapa, ou nil quando o Vision escolhe sozinho
    @nonobjc public func computeDevice(for computeStage: VNComputeStage) -> MLComputeDevice? {
        guard let k = _vnChave(computeStage), let o = objc_getAssociatedObject(self, k) else { return nil }
        return _vnDispositivo(o as AnyObject)
    }
    /// escolhe o dispositivo da etapa (nil volta à escolha automática)
    @nonobjc public func setComputeDevice(_ computeDevice: MLComputeDevice?, for computeStage: VNComputeStage) {
        guard let k = _vnChave(computeStage) else { return }
        objc_setAssociatedObject(self, k, computeDevice.map { _vnObjetoDispositivo($0) }, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
}
