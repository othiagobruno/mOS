// mOS — RealityFoundation, onda 9: PhotogrammetrySession (macOS 12) e OrientedBoundingBox. Assinaturas do
// .swiftinterface do SDK; os valores padrão da configuração, os limites e as máscaras foram conferidos no RealityKit
// do macOS. O mOS não tem o motor de reconstrução (no macOS ele exige uma GPU com Metal e o Object Capture):
// isSupported é false, como num Mac sem o hardware. O init confere a pasta como o macOS (pasta inexistente dá o erro
// de arquivo do Cocoa, pasta sem imagens dá invalidImages) e, com imagens válidas, recusa por falta de suporte.
// PhotogrammetrySample (CVPixelBuffer, CMAcceleration) fica de fora: o overlay não importa CoreVideo nem CoreMotion.
import Foundation
import simd

// MARK: - OrientedBoundingBox

public struct OrientedBoundingBox: Hashable {
    public var orientation: simd_quatf
    public var boundingBox: BoundingBox

    public init(orientation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), boundingBox: BoundingBox = BoundingBox.empty) {
        self.orientation = orientation
        self.boundingBox = boundingBox
    }

    @inlinable public func hash(into hasher: inout Hasher) {
        hasher.combine(Transform(rotation: self.orientation))
        hasher.combine(self.boundingBox)
    }

    public static func == (a: OrientedBoundingBox, b: OrientedBoundingBox) -> Bool {
        Transform(rotation: a.orientation) == Transform(rotation: b.orientation) && a.boundingBox == b.boundingBox
    }
}

extension OrientedBoundingBox: Sendable {}

// MARK: - PhotogrammetrySession

public class PhotogrammetrySession {
    internal let _rkEntrada: URL
    internal let _rkConfiguracao: PhotogrammetrySession.Configuration
    internal let _rkID = UUID()
    internal let _rkTrava = _RKTrava()
    internal var _rkPedidos: [PhotogrammetrySession.Request] = []
    internal var _rkProcessando = false
    internal let _rkFluxo: AsyncThrowingStream<PhotogrammetrySession.Output, any Swift.Error>
    internal let _rkSaida: AsyncThrowingStream<PhotogrammetrySession.Output, any Swift.Error>.Continuation

    internal init(_entrada: URL, configuracao: PhotogrammetrySession.Configuration) throws {
        let gerenciador = FileManager.default
        var pasta = false
        guard gerenciador.fileExists(atPath: _entrada.path, isDirectory: &pasta) else {
            throw CocoaError(.fileReadNoSuchFile)
        }
        let extensoes: Set<String> = ["jpg", "jpeg", "png", "heic", "heif", "tif", "tiff", "dng"]
        let temImagens: Bool
        if pasta {
            let nomes = (try? gerenciador.contentsOfDirectory(atPath: _entrada.path)) ?? []
            temImagens = nomes.contains { extensoes.contains(($0.split(separator: ".").count > 1 ? String($0.split(separator: ".").last!) : "").lowercased()) }
        } else {
            temImagens = extensoes.contains(_entrada.pathExtension.lowercased())
        }
        guard temImagens else { throw PhotogrammetrySession.Error.invalidImages(_entrada) }
        guard PhotogrammetrySession.isSupported else {
            throw _RKErro("PhotogrammetrySession: a reconstrução por fotogrametria não é suportada neste sistema (isSupported é false)")
        }
        _rkEntrada = _entrada
        _rkConfiguracao = configuracao
        (_rkFluxo, _rkSaida) = AsyncThrowingStream.makeStream(of: PhotogrammetrySession.Output.self)
    }

    convenience public init(input: URL, configuration: PhotogrammetrySession.Configuration = Configuration()) throws {
        try self.init(_entrada: input, configuracao: configuration)
    }

    public struct Limits {
        internal let _rkDimensao: Int
        internal let _rkImagens: Int
        public var maximumInputImageDimension: Int { _rkDimensao }
        public var maximumNumberOfInputImages: Int { _rkImagens }
    }

    public static let limits: PhotogrammetrySession.Limits = Limits(_rkDimensao: 16384, _rkImagens: 1500)

    public enum Error: Swift.Error, LocalizedError {
        case invalidImages(URL)
        case invalidOutput(URL)
        case insufficientStorage(requiredBytes: Int64)

        public var localizedDescription: String {
            switch self {
            case .invalidImages(let u): return "invalidImages(\(u))"
            case .invalidOutput(let u): return "invalidOutput(\(u))"
            case .insufficientStorage(let n): return "insufficientStorage(requiredBytes: \(n))"
            }
        }
    }

    public struct Configuration: Equatable {
        public enum SampleOrdering {
            case unordered
            case sequential
        }

        public enum FeatureSensitivity {
            case normal
            case high
        }

        public var isObjectMaskingEnabled: Bool

        public struct CustomDetailSpecification: Equatable {
            public var maximumPolygonCount: UInt

            public enum TextureDimension: UInt, Hashable {
                case oneK = 1024
                case twoK = 2048
                case fourK = 4096
                case eightK = 8192
                case sixteenK = 16384
            }

            public var maximumTextureDimension: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureDimension

            public struct TextureMapOutputs: OptionSet, Equatable {
                public static let diffuseColor: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 1 << 0)
                public static let normal: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 1 << 1)
                public static let roughness: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 1 << 2)
                public static let displacement: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 1 << 3)
                public static let ambientOcclusion: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 1 << 4)
                public static let all: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs = TextureMapOutputs(rawValue: 0b11111)
                public let rawValue: UInt
                public init(rawValue: UInt) { self.rawValue = rawValue }
            }

            public var outputTextureMaps: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureMapOutputs

            public enum TextureFormat: Equatable {
                case png
                case jpeg(compressionQuality: Float = 0.8)
            }

            public var textureFormat: PhotogrammetrySession.Configuration.CustomDetailSpecification.TextureFormat

            public init() {
                maximumPolygonCount = 250_000
                maximumTextureDimension = .eightK
                outputTextureMaps = .all
                textureFormat = .png
            }
        }

        public var customDetailSpecification: PhotogrammetrySession.Configuration.CustomDetailSpecification

        public enum MeshPrimitive: Equatable {
            case triangle
            case quad
        }

        public var meshPrimitive: PhotogrammetrySession.Configuration.MeshPrimitive
        public var sampleOrdering: PhotogrammetrySession.Configuration.SampleOrdering
        public var featureSensitivity: PhotogrammetrySession.Configuration.FeatureSensitivity
        public var checkpointDirectory: URL?
        public var ignoreBoundingBox: Bool

        public init() {
            isObjectMaskingEnabled = true
            customDetailSpecification = CustomDetailSpecification()
            meshPrimitive = .triangle
            sampleOrdering = .unordered
            featureSensitivity = .normal
            checkpointDirectory = nil
            ignoreBoundingBox = false
        }

        public init(checkpointDirectory: URL) {
            self.init()
            self.checkpointDirectory = checkpointDirectory
        }
    }

    public enum Request: Hashable {
        case modelFile(url: URL, detail: PhotogrammetrySession.Request.Detail = .reduced, geometry: PhotogrammetrySession.Request.Geometry? = nil)
        case modelEntity(detail: PhotogrammetrySession.Request.Detail = .reduced, geometry: PhotogrammetrySession.Request.Geometry? = nil)
        case bounds
        case pointCloud
        case poses

        public enum Detail: Int, Hashable {
            case preview
            case reduced
            case medium
            case full
            case raw
            case custom
        }

        public struct Geometry: Hashable {
            internal var _rkCaixa: OrientedBoundingBox

            public var orientedBounds: OrientedBoundingBox {
                get { _rkCaixa }
                set { _rkCaixa = newValue }
            }

            /// a caixa alinhada aos eixos; gravar zera a orientação
            public var bounds: BoundingBox {
                get { _rkCaixa.boundingBox }
                set { _rkCaixa = OrientedBoundingBox(boundingBox: newValue) }
            }

            public var transform: Transform

            public init(orientedBounds: OrientedBoundingBox, transform: Transform = Transform.identity) {
                _rkCaixa = orientedBounds
                self.transform = transform
            }

            public init(bounds: BoundingBox = BoundingBox.empty, transform: Transform = Transform.identity) {
                _rkCaixa = OrientedBoundingBox(boundingBox: bounds)
                self.transform = transform
            }
        }

        public init(modelFile: URL) {
            self = .modelFile(url: modelFile)
        }
    }

    public enum Result {
        case modelFile(URL)
        case modelEntity(ModelEntity)
        case bounds(BoundingBox)
        case pointCloud(PhotogrammetrySession.PointCloud)
        case poses(PhotogrammetrySession.Poses)
    }

    public struct Pose {
        public let translation: SIMD3<Float>
        public let rotation: simd_quatf
        public var transform: Transform { Transform(rotation: rotation, translation: translation) }
    }

    public struct Poses {
        public let posesBySample: [Int: PhotogrammetrySession.Pose]
        internal let _rkURLs: [Int: URL]
        public var urlsBySample: [Int: URL] { _rkURLs }
    }

    public struct PointCloud {
        public struct Point {
            public let position: SIMD3<Float>
            public let color: SIMD4<UInt8>
        }
        public let points: [PhotogrammetrySession.PointCloud.Point]
    }

    public enum Output {
        case inputComplete
        case requestError(PhotogrammetrySession.Request, any Swift.Error)
        case requestComplete(PhotogrammetrySession.Request, PhotogrammetrySession.Result)
        case requestProgress(PhotogrammetrySession.Request, fractionComplete: Double)
        case processingComplete
        case processingCancelled
        case invalidSample(id: Int, reason: String)
        case skippedSample(id: Int)
        case automaticDownsampling
        case requestProgressInfo(PhotogrammetrySession.Request, PhotogrammetrySession.Output.ProgressInfo)

        public struct ProgressInfo {
            public let estimatedRemainingTime: TimeInterval?
            public let processingStage: PhotogrammetrySession.Output.ProcessingStage?
        }

        public enum ProcessingStage {
            case preProcessing
            case imageAlignment
            case pointCloudGeneration
            case meshGeneration
            case textureMapping
            case optimization
        }

        case stitchingIncomplete

        public var localizedDescription: String {
            switch self {
            case .inputComplete: return "inputComplete"
            case .requestError(let r, let e): return "requestError(\(r), \(e))"
            case .requestComplete(let r, _): return "requestComplete(\(r))"
            case .requestProgress(let r, let f): return "requestProgress(\(r), fractionComplete: \(f))"
            case .processingComplete: return "processingComplete"
            case .processingCancelled: return "processingCancelled"
            case .invalidSample(let id, let motivo): return "invalidSample(id: \(id), reason: \(motivo))"
            case .skippedSample(let id): return "skippedSample(id: \(id))"
            case .automaticDownsampling: return "automaticDownsampling"
            case .requestProgressInfo(let r, _): return "requestProgressInfo(\(r))"
            case .stitchingIncomplete: return "stitchingIncomplete"
            }
        }
    }

    public struct Outputs: AsyncSequence {
        public typealias Element = PhotogrammetrySession.Output
        internal let _rkFluxo: AsyncThrowingStream<PhotogrammetrySession.Output, any Swift.Error>

        public struct Iterator: AsyncIteratorProtocol {
            public typealias Element = PhotogrammetrySession.Output
            internal var _rkIt: AsyncThrowingStream<PhotogrammetrySession.Output, any Swift.Error>.AsyncIterator
            public mutating func next() async throws -> PhotogrammetrySession.Outputs.Element? { try await _rkIt.next() }
        }

        public func makeAsyncIterator() -> PhotogrammetrySession.Outputs.Iterator { Iterator(_rkIt: _rkFluxo.makeAsyncIterator()) }
    }

    /// cada pedido termina em requestError (não há motor de reconstrução), depois vem processingComplete
    public func process(requests: [PhotogrammetrySession.Request]) throws {
        guard !requests.isEmpty else { throw _RKErro("PhotogrammetrySession.process: a lista de pedidos está vazia") }
        let jaProcessando = _rkTrava.com { () -> Bool in
            if _rkProcessando { return true }
            _rkProcessando = true
            _rkPedidos = requests
            return false
        }
        guard !jaProcessando else { throw _RKErro("PhotogrammetrySession.process: a sessão já está processando") }
        _rkSaida.yield(.inputComplete)
        for r in requests {
            _rkSaida.yield(.requestError(r, _RKErro("PhotogrammetrySession: a reconstrução não é suportada neste sistema")))
        }
        _rkTrava.com {
            _rkProcessando = false
            _rkPedidos = []
        }
        _rkSaida.yield(.processingComplete)
    }

    public func cancel() {
        let ativo = _rkTrava.com { () -> Bool in
            let a = _rkProcessando
            _rkProcessando = false
            _rkPedidos = []
            return a
        }
        if ativo { _rkSaida.yield(.processingCancelled) }
    }

    public var activeRequests: [PhotogrammetrySession.Request] { _rkTrava.com { _rkPedidos } }
    public var isProcessing: Bool { _rkTrava.com { _rkProcessando } }
    public var configuration: PhotogrammetrySession.Configuration { _rkConfiguracao }
    public var outputs: PhotogrammetrySession.Outputs { Outputs(_rkFluxo: _rkFluxo) }

    /// sem o motor de reconstrução do Object Capture
    public static var isSupported: Bool { false }

    deinit { _rkSaida.finish() }
}

extension PhotogrammetrySession: Identifiable {
    public var id: UUID { _rkID }
}
