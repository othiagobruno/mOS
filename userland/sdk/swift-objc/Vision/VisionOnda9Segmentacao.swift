// mOS — overlay Swift do Vision, onda 9: o que usa o CoreVideo Swift (userland/sdk/swift-objc/CoreVideo). O
// pixelBuffer (CVReadOnlyPixelBuffer) das observações de buffer e de fluxo óptico, e o
// GenerateIterativeSegmentationRequest, a segmentação guiada por sementes (ponto, caixa ou rabisco).
//
// A segmentação iterativa depende de um modelo que o Vision baixa sob demanda. O mOS não tem esse modelo nem servidor
// de modelos: o assetStatus fica .notReady, o downloadAssets() falha (a extensão de DownloadableAssetsRequest) e o
// perform confere a imagem e as sementes e termina com VisionError.unsupportedRequest, como o Vision sem o modelo. A
// variante downloadAssets(progress: Subprogress) fica de fora: o Foundation do mOS não tem o Subprogress. O
// setComputeDevice e o supportedComputeStageDevices ficam em VisionOnda14Dispositivos.swift.
@_exported import Vision
import Foundation
import CoreGraphics
import CoreMedia
import CoreVideo

// ---------------------------------------------------------------- pixelBuffer das observações

extension PixelBufferObservation {
    /// o buffer da observação, só para leitura (o mesmo CVPixelBuffer que o pedido produziu)
    public var pixelBuffer: CVReadOnlyPixelBuffer { CVReadOnlyPixelBuffer(unsafeBuffer: _b.pb) }
}

extension OpticalFlowObservation {
    /// o fluxo de dois canais float32 ('2C0f'), só para leitura
    public var pixelBuffer: CVReadOnlyPixelBuffer { CVReadOnlyPixelBuffer(unsafeBuffer: _b.pb) }
}

// ---------------------------------------------------------------- segmentação iterativa

/// a semente com que o pedido começa
internal enum _VNSemente: @unchecked Sendable {
    case ponto(NormalizedPoint)
    case caixa(NormalizedRect)
    case rabisco(CVReadOnlyPixelBuffer)
}

@inline(__always) internal func _vnNormalizado(_ p: NormalizedPoint) -> Bool {
    let x = _vnD(p.x), y = _vnD(p.y)
    return x >= 0 && x <= 1 && y >= 0 && y <= 1
}

final public class GenerateIterativeSegmentationRequest : ImageProcessingRequest, DownloadableAssetsRequest, @unchecked Sendable {
    /// os dispositivos escolhidos com setComputeDevice(_:for:) (VisionOnda14Dispositivos.swift)
    internal let _vnDispC = _VNMutavel(_VNDispositivos())
    public typealias Result = PixelBufferObservation?
    public enum Revision : Comparable, Sendable, Equatable, Codable, Hashable {
        case revision1
    }
    public enum QualityLevel : CaseIterable, Sendable, Equatable, Codable, Hashable {
        case accurate
        case balanced
        case fast
    }

    internal let _semente: _VNSemente
    internal let _roi = _VNMutavel(NormalizedRect.fullImage)
    internal let _qualidade = _VNMutavel(GenerateIterativeSegmentationRequest.QualityLevel.accurate)
    /// os pontos que o usuário marcou como dentro (true) ou fora (false) do objeto, na ordem em que vieram
    internal let _pontos = _VNMutavel<[(NormalizedPoint, Bool)]>([])

    public init(seedPoint: NormalizedPoint, _ revision: GenerateIterativeSegmentationRequest.Revision? = nil) {
        _semente = .ponto(seedPoint)
        self.revision = revision ?? .revision1
    }
    public init(seedBox: NormalizedRect, _ revision: GenerateIterativeSegmentationRequest.Revision? = nil) {
        _semente = .caixa(seedBox)
        self.revision = revision ?? .revision1
    }
    public init(seedScribbleBuffer: CVReadOnlyPixelBuffer, _ revision: GenerateIterativeSegmentationRequest.Revision? = nil) {
        _semente = .rabisco(seedScribbleBuffer)
        self.revision = revision ?? .revision1
    }

    final public var regionOfInterest: NormalizedRect {
        get { _roi.v }
        set { _roi.v = newValue }
    }
    final public let revision: GenerateIterativeSegmentationRequest.Revision
    public static let supportedRevisions: [GenerateIterativeSegmentationRequest.Revision] = [.revision1]
    final public var descriptor: RequestDescriptor { .generateIterativeSegmentationRequest(revision) }

    /// marca um ponto do objeto; um ponto fora da imagem (fora de 0...1) é recusado
    final public func addIncludedPoint(_ point: NormalizedPoint) throws {
        guard _vnNormalizado(point) else {
            throw VisionError.invalidArgument("\(descriptor): o ponto \(point) está fora da imagem.")
        }
        _pontos.v.append((point, true))
    }
    /// marca um ponto que não é do objeto
    final public func addExcludedPoint(_ point: NormalizedPoint) throws {
        guard _vnNormalizado(point) else {
            throw VisionError.invalidArgument("\(descriptor): o ponto \(point) está fora da imagem.")
        }
        _pontos.v.append((point, false))
    }
    final public var qualityLevel: GenerateIterativeSegmentationRequest.QualityLevel {
        get { _qualidade.v }
        set { _qualidade.v = newValue }
    }

    /// o modelo da segmentação não existe no mOS (nem um servidor de onde baixá-lo)
    final public var assetStatus: DownloadableAssetsRequestStatus {
        get async { .notReady }
    }

    /// o pedido guarda as sementes e os pontos marcados: a igualdade é a identidade do objeto
    public static func == (lhs: GenerateIterativeSegmentationRequest, rhs: GenerateIterativeSegmentationRequest) -> Bool {
        lhs === rhs
    }
    final public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
}

extension GenerateIterativeSegmentationRequest: _VNExecutavel {
    /// confere as sementes (o rabisco é uma máscara de um canal de 8 bits, 'L008') e a imagem; não há pedido ObjC
    func _vnPedido(_ k: VNRequestCompletionHandler?) throws -> VNRequest? {
        switch _semente {
        case .ponto(let p):
            guard _vnNormalizado(p) else { throw VisionError.invalidArgument("\(descriptor): a semente está fora da imagem.") }
        case .caixa(let r):
            let c = r.cgRect
            guard c.width > 0, c.height > 0, c.minX >= 0, c.minY >= 0, c.maxX <= 1, c.maxY <= 1 else {
                throw VisionError.invalidArgument("\(descriptor): a caixa-semente \(r) não é uma região da imagem.")
            }
        case .rabisco(let b):
            guard b.pixelFormatType == CVPixelFormatType(rawValue: 0x4C30_3038) else {
                throw VisionError.invalidArgument("\(descriptor): o rabisco-semente precisa ser OneComponent8.")
            }
        }
        return nil
    }
    func _vnColher(_ p: VNRequest?) throws -> Any {
        throw VisionError.unsupportedRequest("\(descriptor): o segmentador iterativo não está disponível.")
    }
    func _vnCaso(_ v: Any) -> VisionResult { .generateIterativeSegmentation(self, v as? PixelBufferObservation) }
}
