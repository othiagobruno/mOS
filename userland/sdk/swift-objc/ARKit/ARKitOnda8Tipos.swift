// mOS — ARKit: mão e esqueleto (com a pose neutra calculada aqui), acessórios, imagens e objetos de referência, quadros
// de câmera e propriedades estéreo (assinaturas do .swiftinterface do SDK).
import Foundation
import CoreGraphics
import simd

// ---------------------------------------------------------------- esqueleto da mão

/// as transformadas locais (pai a partir da junta) e o rastreamento de cada junta, na ordem de JointName.allCases
internal final class _AREsqueleto: @unchecked Sendable {
    internal let locais: [simd_float4x4]
    internal let rastreadas: [Bool]
    internal init(locais: [simd_float4x4], rastreadas: [Bool]) { self.locais = locais; self.rastreadas = rastreadas }

    internal static func pai(_ j: HandSkeleton.JointName) -> HandSkeleton.JointName? {
        switch j {
        case .wrist: return nil
        case .thumbKnuckle: return .wrist
        case .thumbIntermediateBase: return .thumbKnuckle
        case .thumbIntermediateTip: return .thumbIntermediateBase
        case .thumbTip: return .thumbIntermediateTip
        case .indexFingerMetacarpal: return .wrist
        case .indexFingerKnuckle: return .indexFingerMetacarpal
        case .indexFingerIntermediateBase: return .indexFingerKnuckle
        case .indexFingerIntermediateTip: return .indexFingerIntermediateBase
        case .indexFingerTip: return .indexFingerIntermediateTip
        case .middleFingerMetacarpal: return .wrist
        case .middleFingerKnuckle: return .middleFingerMetacarpal
        case .middleFingerIntermediateBase: return .middleFingerKnuckle
        case .middleFingerIntermediateTip: return .middleFingerIntermediateBase
        case .middleFingerTip: return .middleFingerIntermediateTip
        case .ringFingerMetacarpal: return .wrist
        case .ringFingerKnuckle: return .ringFingerMetacarpal
        case .ringFingerIntermediateBase: return .ringFingerKnuckle
        case .ringFingerIntermediateTip: return .ringFingerIntermediateBase
        case .ringFingerTip: return .ringFingerIntermediateTip
        case .littleFingerMetacarpal: return .wrist
        case .littleFingerKnuckle: return .littleFingerMetacarpal
        case .littleFingerIntermediateBase: return .littleFingerKnuckle
        case .littleFingerIntermediateTip: return .littleFingerIntermediateBase
        case .littleFingerTip: return .littleFingerIntermediateTip
        case .forearmWrist: return .wrist
        case .forearmArm: return .forearmWrist
        }
    }

    internal static func indice(_ j: HandSkeleton.JointName) -> Int { HandSkeleton.JointName.allCases.firstIndex(of: j)! }

    /// mão aberta, dedos estendidos em +x a partir do punho, palma no plano xz (metros, medidas de uma mão adulta)
    internal static let neutro: _AREsqueleto = {
        func t(_ x: Float, _ y: Float = 0, _ z: Float = 0) -> simd_float4x4 {
            var m = matrix_identity_float4x4
            m.columns.3 = SIMD4<Float>(x, y, z, 1)
            return m
        }
        // o polegar sai do punho girado 40° em torno de y, para o lado do indicador
        let giro = simd_float4x4(simd_quatf(angle: -0.7, axis: SIMD3<Float>(0, 1, 0)))
        var l: [HandSkeleton.JointName: simd_float4x4] = [
            .wrist: matrix_identity_float4x4,
            .thumbIntermediateBase: t(0.035), .thumbIntermediateTip: t(0.03), .thumbTip: t(0.025),
            .indexFingerMetacarpal: t(0.02, 0, 0.012), .indexFingerKnuckle: t(0.065),
            .indexFingerIntermediateBase: t(0.04), .indexFingerIntermediateTip: t(0.025), .indexFingerTip: t(0.02),
            .middleFingerMetacarpal: t(0.02), .middleFingerKnuckle: t(0.065),
            .middleFingerIntermediateBase: t(0.045), .middleFingerIntermediateTip: t(0.028), .middleFingerTip: t(0.022),
            .ringFingerMetacarpal: t(0.02, 0, -0.011), .ringFingerKnuckle: t(0.06),
            .ringFingerIntermediateBase: t(0.042), .ringFingerIntermediateTip: t(0.026), .ringFingerTip: t(0.021),
            .littleFingerMetacarpal: t(0.018, 0, -0.022), .littleFingerKnuckle: t(0.055),
            .littleFingerIntermediateBase: t(0.032), .littleFingerIntermediateTip: t(0.02), .littleFingerTip: t(0.019),
            .forearmWrist: t(-0.01), .forearmArm: t(-0.2),
        ]
        var polegar = giro
        polegar.columns.3 = SIMD4<Float>(0.025, 0, 0.02, 1)
        l[.thumbKnuckle] = polegar
        let nomes = HandSkeleton.JointName.allCases
        return _AREsqueleto(locais: nomes.map { l[$0] ?? matrix_identity_float4x4 },
                            rastreadas: [Bool](repeating: true, count: nomes.count))
    }()
}

public struct HandSkeleton: CustomStringConvertible, @unchecked Sendable {
    internal let _dados: _AREsqueleto

    internal init(_dados: _AREsqueleto) { self._dados = _dados }

    public static var neutralPose: HandSkeleton { HandSkeleton(_dados: _AREsqueleto.neutro) }

    public func joint(_ named: HandSkeleton.JointName) -> HandSkeleton.Joint {
        Joint(_dados: _dados, _indice: _AREsqueleto.indice(named))
    }

    public var description: String {
        "HandSkeleton(joints: \(allJoints.count), tracked: \(_dados.rastreadas.filter { $0 }.count))"
    }

    public var allJoints: [HandSkeleton.Joint] {
        (0..<JointName.allCases.count).map { Joint(_dados: _dados, _indice: $0) }
    }
}

extension HandSkeleton: Equatable {
    public static func == (lhs: HandSkeleton, rhs: HandSkeleton) -> Bool {
        lhs._dados === rhs._dados || (lhs._dados.locais == rhs._dados.locais && lhs._dados.rastreadas == rhs._dados.rastreadas)
    }
}

extension HandSkeleton {
    public struct Joint: CustomStringConvertible, @unchecked Sendable {
        internal let _dados: _AREsqueleto
        internal let _indice: Int

        internal init(_dados: _AREsqueleto, _indice: Int) { self._dados = _dados; self._indice = _indice }

        public var parentJoint: HandSkeleton.Joint? {
            guard let p = _AREsqueleto.pai(name) else { return nil }
            return Joint(_dados: _dados, _indice: _AREsqueleto.indice(p))
        }
        public var name: HandSkeleton.JointName { JointName.allCases[_indice] }
        public var parentFromJointTransform: simd_float4x4 { _dados.locais[_indice] }
        /// o produto das transformadas locais do punho até a junta
        public var anchorFromJointTransform: simd_float4x4 {
            var m = _dados.locais[_indice]
            var p = _AREsqueleto.pai(name)
            while let j = p {
                m = _dados.locais[_AREsqueleto.indice(j)] * m
                p = _AREsqueleto.pai(j)
            }
            return m
        }
        public var isTracked: Bool { _dados.rastreadas[_indice] }
        public var description: String {
            let c = anchorFromJointTransform.columns.3
            return "Joint(name: \(name), isTracked: \(isTracked), position: [\(c.x), \(c.y), \(c.z)])"
        }
    }

    public enum JointName: CaseIterable, CustomStringConvertible, Hashable, @unchecked Sendable {
        case wrist
        case thumbKnuckle
        case thumbIntermediateBase
        case thumbIntermediateTip
        case thumbTip
        case indexFingerMetacarpal
        case indexFingerKnuckle
        case indexFingerIntermediateBase
        case indexFingerIntermediateTip
        case indexFingerTip
        case middleFingerMetacarpal
        case middleFingerKnuckle
        case middleFingerIntermediateBase
        case middleFingerIntermediateTip
        case middleFingerTip
        case ringFingerMetacarpal
        case ringFingerKnuckle
        case ringFingerIntermediateBase
        case ringFingerIntermediateTip
        case ringFingerTip
        case littleFingerMetacarpal
        case littleFingerKnuckle
        case littleFingerIntermediateBase
        case littleFingerIntermediateTip
        case littleFingerTip
        case forearmWrist
        case forearmArm
        public var description: String {
            switch self {
            case .wrist: return "wrist"
            case .thumbKnuckle: return "thumbKnuckle"
            case .thumbIntermediateBase: return "thumbIntermediateBase"
            case .thumbIntermediateTip: return "thumbIntermediateTip"
            case .thumbTip: return "thumbTip"
            case .indexFingerMetacarpal: return "indexFingerMetacarpal"
            case .indexFingerKnuckle: return "indexFingerKnuckle"
            case .indexFingerIntermediateBase: return "indexFingerIntermediateBase"
            case .indexFingerIntermediateTip: return "indexFingerIntermediateTip"
            case .indexFingerTip: return "indexFingerTip"
            case .middleFingerMetacarpal: return "middleFingerMetacarpal"
            case .middleFingerKnuckle: return "middleFingerKnuckle"
            case .middleFingerIntermediateBase: return "middleFingerIntermediateBase"
            case .middleFingerIntermediateTip: return "middleFingerIntermediateTip"
            case .middleFingerTip: return "middleFingerTip"
            case .ringFingerMetacarpal: return "ringFingerMetacarpal"
            case .ringFingerKnuckle: return "ringFingerKnuckle"
            case .ringFingerIntermediateBase: return "ringFingerIntermediateBase"
            case .ringFingerIntermediateTip: return "ringFingerIntermediateTip"
            case .ringFingerTip: return "ringFingerTip"
            case .littleFingerMetacarpal: return "littleFingerMetacarpal"
            case .littleFingerKnuckle: return "littleFingerKnuckle"
            case .littleFingerIntermediateBase: return "littleFingerIntermediateBase"
            case .littleFingerIntermediateTip: return "littleFingerIntermediateTip"
            case .littleFingerTip: return "littleFingerTip"
            case .forearmWrist: return "forearmWrist"
            case .forearmArm: return "forearmArm"
            }
        }
    }
}

extension HandSkeleton.Joint: Equatable {
    public static func == (lhs: HandSkeleton.Joint, rhs: HandSkeleton.Joint) -> Bool {
        lhs._indice == rhs._indice && lhs.parentFromJointTransform == rhs.parentFromJointTransform && lhs.isTracked == rhs.isTracked
    }
}

// ---------------------------------------------------------------- HandAnchor

public struct HandAnchor: TrackableAnchor, @unchecked Sendable, _ARCarimbada {
    @frozen public enum Chirality: CustomStringConvertible, Sendable {
        case right
        case left
        public var description: String { self == .right ? "right" : "left" }
    }
    public enum Fidelity: CustomStringConvertible, Sendable {
        case nominal
        case high
        public var description: String { self == .nominal ? "nominal" : "high" }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _esqueleto: HandSkeleton?
    internal let _lado: Chirality
    internal let _fidelidade: Fidelity
    internal let _rastreada: Bool
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, handSkeleton: HandSkeleton?, chirality: Chirality,
                  fidelity: Fidelity, isTracked: Bool, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _esqueleto = handSkeleton; _lado = chirality
        _fidelidade = fidelity; _rastreada = isTracked; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var handSkeleton: HandSkeleton? { _esqueleto }
    public var chirality: HandAnchor.Chirality { _lado }
    public var fidelity: HandAnchor.Fidelity { _fidelidade }
    public var isTracked: Bool { _rastreada }
    public var description: String {
        "HandAnchor(id: \(_id), chirality: \(_lado), isTracked: \(_rastreada), originFromAnchorTransform: \(_arTexto(_transformada)))"
    }
    public typealias ID = UUID
}

extension HandAnchor: Equatable {
    public static func == (lhs: HandAnchor, rhs: HandAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._esqueleto == rhs._esqueleto
            && lhs._lado == rhs._lado && lhs._fidelidade == rhs._fidelidade && lhs._rastreada == rhs._rastreada
    }
}

// ---------------------------------------------------------------- Accessory

public struct Accessory: CustomStringConvertible, @unchecked Sendable, Equatable, Identifiable {
    public static func == (lhs: Accessory, rhs: Accessory) -> Bool { lhs._id == rhs._id }

    public struct LocationName: CustomStringConvertible, RawRepresentable, Hashable, Codable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public init(_ rawValue: String) { self.rawValue = rawValue }
        public static let gripSurface = LocationName("gripSurface")
        public static let grip = LocationName("grip")
        public static let aim = LocationName("aim")
        public var description: String { rawValue }
        public typealias RawValue = String
    }

    public enum Chirality: CustomStringConvertible {
        case unspecified
        case left
        case right
        public var description: String {
            switch self {
            case .unspecified: return "unspecified"
            case .left: return "left"
            case .right: return "right"
            }
        }
    }

    public enum Source: CustomStringConvertible {
        case device(any GCDevice)
        public var description: String {
            switch self {
            case .device(let d):
                return "device(\(d.vendorName.map { String($0) } ?? String(d.productCategory)))"
            }
        }
    }

    internal let _id: UUID
    internal let _lado: Chirality
    internal let _nome: String
    internal let _locais: [LocationName]
    internal let _fonte: Source
    internal let _usdz: URL?

    internal init(id: UUID, inherentChirality: Chirality, name: String, locations: [LocationName], source: Source, usdzFile: URL?) {
        _id = id; _lado = inherentChirality; _nome = name; _locais = locations; _fonte = source; _usdz = usdzFile
    }

    /// o modelo do acessório (a geometria e os pontos de pega) vem do serviço de rastreamento de acessórios, que o mOS
    /// não tem: o carregamento falha com o erro documentado .accessoryLoadingFailed
    public init(device: any GCDevice) async throws {
        throw AccessoryTrackingProvider.Error(source: .device(device), code: .accessoryLoadingFailed)
    }

    public var id: UUID { _id }
    public var inherentChirality: Accessory.Chirality { _lado }
    public var name: String { _nome }
    public var locations: [Accessory.LocationName] { _locais }
    public var source: Accessory.Source { _fonte }
    public var usdzFile: URL? { _usdz }
    public var description: String { "Accessory(name: \(_nome), id: \(_id), source: \(_fonte))" }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- ReferenceImage

public struct ReferenceImage: CustomStringConvertible, @unchecked Sendable {
    internal let _id: UUID
    internal var _nome: String?
    internal let _tamanho: CGSize
    internal let _grupo: String?
    internal let _imagem: CGImage?
    internal let _buffer: CVPixelBuffer?
    internal let _orientacao: CGImagePropertyOrientation

    internal init(image: CGImage?, pixelBuffer: CVPixelBuffer?, physicalSize: CGSize, orientation: CGImagePropertyOrientation,
                  name: String?, group: String?) {
        _id = UUID(); _imagem = image; _buffer = pixelBuffer; _tamanho = physicalSize; _orientacao = orientation
        _nome = name; _grupo = group
    }

    /// as imagens de uma pasta "<grupo>.arresourcegroup" do bundle (cada "<nome>.arreferenceimage" com o Contents.json
    /// do Xcode: o arquivo da imagem e a largura física). Um grupo que só existe compilado no Assets.car não é lido.
    public static func loadReferenceImages(inGroupNamed groupName: String, bundle: Bundle? = nil) -> [ReferenceImage] {
        guard let raiz = _arRecurso(bundle ?? Bundle.main, groupName, "arresourcegroup") else { return [] }
        let fm = FileManager.default
        guard let itens = try? fm.contentsOfDirectory(atPath: raiz.path) else { return [] }
        var r: [ReferenceImage] = []
        for item in itens.sorted() where item.hasSuffix(".arreferenceimage") {
            let pasta = raiz.appendingPathComponent(item)
            guard let json = try? Data(contentsOf: pasta.appendingPathComponent("Contents.json")),
                  let conteudo = try? JSONDecoder().decode(_ARConteudoImagem.self, from: json),
                  let arquivo = conteudo.images?.compactMap({ $0.filename }).first,
                  let img = _arCarregarImagem(pasta.appendingPathComponent(arquivo)) else { continue }
            var largura = conteudo.properties?.width ?? 0
            switch conteudo.properties?.unit ?? "meters" {
            case "centimeters": largura /= 100
            case "inches": largura *= 0.0254
            case "feet": largura *= 0.3048
            case "yards": largura *= 0.9144
            default: break
            }
            let altura = img.width > 0 ? largura * Double(img.height) / Double(img.width) : 0
            r.append(ReferenceImage(image: img, pixelBuffer: nil, physicalSize: CGSize(width: largura, height: altura),
                                    orientation: .up, name: String(item.dropLast(".arreferenceimage".count)), group: groupName))
        }
        return r
    }

    public var name: String? {
        get { _nome }
        set { _nome = newValue }
    }
    public var physicalSize: CGSize { _tamanho }
    public var resourceGroupName: String? { _grupo }

    public init(pixelBuffer: CVPixelBuffer, physicalSize: CGSize, orientation: CGImagePropertyOrientation = .up) {
        self.init(image: nil, pixelBuffer: pixelBuffer, physicalSize: physicalSize, orientation: orientation, name: nil, group: nil)
    }

    public init(cgimage: CGImage, physicalSize: CGSize, orientation: CGImagePropertyOrientation = .up) {
        self.init(image: cgimage, pixelBuffer: nil, physicalSize: physicalSize, orientation: orientation, name: nil, group: nil)
    }

    public var description: String {
        var px = ""
        if let i = _imagem { px = ", pixels: \(i.width)x\(i.height)" }
        else if let b = _buffer { px = ", pixels: \(CVPixelBufferGetWidth(b))x\(CVPixelBufferGetHeight(b))" }
        return "ReferenceImage(name: \(_nome ?? "nil"), physicalSize: \(_tamanho.width)x\(_tamanho.height)\(px))"
    }
}

extension ReferenceImage: Equatable {
    public static func == (lhs: ReferenceImage, rhs: ReferenceImage) -> Bool {
        lhs._id == rhs._id && lhs._nome == rhs._nome
    }
}

/// o Contents.json de uma pasta .arreferenceimage do Xcode
internal struct _ARConteudoImagem: Decodable {
    struct Imagem: Decodable { var filename: String? }
    struct Propriedades: Decodable { var width: Double?; var unit: String? }
    var images: [Imagem]?
    var properties: Propriedades?
}

/// <nome>.<ext> nos recursos do bundle
internal func _arRecurso(_ b: Bundle, _ nome: String, _ ext: String) -> URL? {
    guard let u = b.url(forResource: nome._bridgeToObjectiveC(), withExtension: ext._bridgeToObjectiveC()) else { return nil }
    return URL._unconditionallyBridgeFromObjectiveC(u)
}

internal func _arCarregarImagem(_ url: URL) -> CGImage? {
    guard let p = armos_provedor_url(unsafeBitCast(url._bridgeToObjectiveC(), to: CFURL.self)) else { return nil }
    defer { armos_provedor_solta(p) }
    switch url.pathExtension.lowercased() {
    case "png": return armos_imagem_png(p, nil, false, 0)
    case "jpg", "jpeg": return armos_imagem_jpeg(p, nil, false, 0)
    default: return armos_imagem_png(p, nil, false, 0) ?? armos_imagem_jpeg(p, nil, false, 0)
    }
}

// ---------------------------------------------------------------- ReferenceObject

public struct ReferenceObject: CustomStringConvertible, @unchecked Sendable, Equatable, Identifiable {
    public struct Configuration: CustomStringConvertible, Sendable, Equatable {
        public static func == (lhs: Configuration, rhs: Configuration) -> Bool {
            lhs.highFrameRateTrackingEnabled == rhs.highFrameRateTrackingEnabled
        }
        public var highFrameRateTrackingEnabled: Bool
        public var description: String { "Configuration(highFrameRateTrackingEnabled: \(highFrameRateTrackingEnabled))" }
        public init() { highFrameRateTrackingEnabled = false }
    }

    public static func == (lhs: ReferenceObject, rhs: ReferenceObject) -> Bool { lhs._id == rhs._id }

    internal let _id: UUID
    internal let _entrada: URL?
    internal let _usdz: URL?
    internal let _nome: String
    internal let _configuracao: Configuration

    /// o arquivo .referenceobject do Create ML: precisa existir e ser legível; o USDZ de visualização é o que vier dentro
    /// do pacote (quando ele é uma pasta)
    public init(from url: URL) async throws {
        try self.init(_url: url, configuration: Configuration())
    }

    public init(from url: URL, configuration: ReferenceObject.Configuration) async throws {
        try self.init(_url: url, configuration: configuration)
    }

    public init(named: String, from bundle: Bundle? = nil) async throws {
        try self.init(_nome: named, bundle: bundle, configuration: Configuration())
    }

    public init(named: String, from bundle: Bundle? = nil, configuration: ReferenceObject.Configuration) async throws {
        try self.init(_nome: named, bundle: bundle, configuration: configuration)
    }

    internal init(_nome nome: String, bundle: Bundle?, configuration: Configuration) throws {
        let b = bundle ?? Bundle.main
        guard let url = _arRecurso(b, nome, "referenceobject") else {
            throw ObjectTrackingProvider.Error(url: nil, name: nome, bundle: b, code: .referenceObjectLoadingFailed)
        }
        try self.init(_url: url, configuration: configuration, nome: nome, bundle: b)
    }

    internal init(_url url: URL, configuration: Configuration, nome: String? = nil, bundle: Bundle? = nil) throws {
        let fm = FileManager.default
        var pasta = false
        guard url.isFileURL, url.pathExtension == "referenceobject",
              fm.fileExists(atPath: url.path, isDirectory: &pasta), fm.isReadableFile(atPath: url.path) else {
            throw ObjectTrackingProvider.Error(url: url, name: nome, bundle: bundle, code: .referenceObjectLoadingFailed)
        }
        var usdz: URL? = nil
        if pasta, let itens = try? fm.contentsOfDirectory(atPath: url.path) {
            usdz = itens.sorted().first { $0.lowercased().hasSuffix(".usdz") }.map { url.appendingPathComponent($0) }
        }
        _id = UUID()
        _entrada = url
        _usdz = usdz
        _nome = nome ?? url.deletingPathExtension().lastPathComponent
        _configuracao = configuration
    }

    public typealias ID = UUID
    public var id: UUID { _id }
    public var inputFile: URL? { _entrada }
    public var usdzFile: URL? { _usdz }
    public var name: String { _nome }
    public var description: String { "ReferenceObject(name: \(_nome), id: \(_id))" }
}

// ---------------------------------------------------------------- quadros de câmera

public struct CameraVideoFormat: @unchecked Sendable, CustomStringConvertible, Equatable, Hashable {
    internal let _minimo: Float
    internal let _maximo: Float
    internal let _tamanho: CGSize
    internal let _pixel: UInt32
    internal let _tipo: CameraFrameProvider.CameraType
    internal let _posicoes: [CameraFrameProvider.CameraPosition]
    internal let _retificacao: CameraFrameProvider.CameraRectification

    public var minFrameDuration: Float { _minimo }
    public var maxFrameDuration: Float { _maximo }
    public var frameSize: CGSize { _tamanho }
    public var pixelFormat: UInt32 { _pixel }
    public var cameraType: CameraFrameProvider.CameraType { _tipo }
    public var cameraPositions: [CameraFrameProvider.CameraPosition] { _posicoes }
    public var cameraRectification: CameraFrameProvider.CameraRectification { _retificacao }
    public var description: String {
        "CameraVideoFormat(frameSize: \(_tamanho.width)x\(_tamanho.height), cameraType: \(_tipo), cameraPositions: \(_posicoes))"
    }
    public static func == (lhs: CameraVideoFormat, rhs: CameraVideoFormat) -> Bool {
        lhs._minimo == rhs._minimo && lhs._maximo == rhs._maximo && lhs._tamanho == rhs._tamanho && lhs._pixel == rhs._pixel
            && lhs._tipo == rhs._tipo && lhs._posicoes == rhs._posicoes && lhs._retificacao == rhs._retificacao
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_minimo); hasher.combine(_maximo); hasher.combine(Double(_tamanho.width)); hasher.combine(Double(_tamanho.height))
        hasher.combine(_pixel); hasher.combine(_tipo); hasher.combine(_posicoes); hasher.combine(_retificacao)
    }
    /// o mOS não expõe câmera ao ARKit (no Mac só o visionOS tem a câmera principal para o CameraFrameProvider)
    public static func supportedVideoFormats(for cameraType: CameraFrameProvider.CameraType,
                                             cameraPositions: [CameraFrameProvider.CameraPosition]) -> [CameraVideoFormat] {
        _arFormatosDeCamera.filter { $0._tipo == cameraType && Set($0._posicoes).isSuperset(of: cameraPositions) }
    }
}

/// os formatos das câmeras que o ARKit enxerga: nenhuma no mOS
internal let _arFormatosDeCamera: [CameraVideoFormat] = []

public struct CameraFrame: @unchecked Sendable, CustomStringConvertible, Equatable {
    public static func == (lhs: CameraFrame, rhs: CameraFrame) -> Bool { lhs._amostras == rhs._amostras }

    public struct Sample: @unchecked Sendable, CustomStringConvertible, Equatable {
        public static func == (lhs: Sample, rhs: Sample) -> Bool {
            lhs._buffer === rhs._buffer && lhs._parametros == rhs._parametros
        }
        public struct Parameters: @unchecked Sendable, CustomStringConvertible, Equatable {
            public static func == (lhs: Parameters, rhs: Parameters) -> Bool {
                lhs._intrinsecos == rhs._intrinsecos && lhs._extrinsecos == rhs._extrinsecos
                    && lhs._captura == rhs._captura && lhs._meio == rhs._meio && lhs._temperatura == rhs._temperatura
                    && lhs._exposicao == rhs._exposicao && lhs._tipo == rhs._tipo && lhs._posicao == rhs._posicao
            }
            internal let _intrinsecos: simd_float3x3
            internal let _extrinsecos: simd_float4x4
            internal let _captura: TimeInterval
            internal let _meio: TimeInterval
            internal let _temperatura: Int
            internal let _exposicao: TimeInterval
            internal let _tipo: CameraFrameProvider.CameraType
            internal let _posicao: CameraFrameProvider.CameraPosition

            public var intrinsics: simd_float3x3 { _intrinsecos }
            public var extrinsics: simd_float4x4 { _extrinsecos }
            public var captureTimestamp: TimeInterval { _captura }
            public var midExposureTimestamp: TimeInterval { _meio }
            public var colorTemperature: Int { _temperatura }
            public var exposureDuration: TimeInterval { _exposicao }
            public var cameraType: CameraFrameProvider.CameraType { _tipo }
            public var cameraPosition: CameraFrameProvider.CameraPosition { _posicao }
            public var description: String {
                "Parameters(cameraType: \(_tipo), cameraPosition: \(_posicao), captureTimestamp: \(_captura), exposureDuration: \(_exposicao))"
            }
        }
        internal let _buffer: CVPixelBuffer
        internal let _parametros: Parameters
        public var pixelBuffer: CVPixelBuffer { _buffer }
        public var parameters: CameraFrame.Sample.Parameters { _parametros }
        public var description: String {
            "Sample(\(CVPixelBufferGetWidth(_buffer))x\(CVPixelBufferGetHeight(_buffer)), parameters: \(_parametros))"
        }
    }

    internal let _amostras: [Sample]

    public func sample(for position: CameraFrameProvider.CameraPosition) -> CameraFrame.Sample? {
        _amostras.first { $0._parametros._posicao == position }
    }
    public var primarySample: CameraFrame.Sample { _amostras[0] }
    public var samples: [CameraFrame.Sample] { _amostras }
    public var description: String { "CameraFrame(samples: \(_amostras.count))" }
}

// ---------------------------------------------------------------- estéreo

public struct ViewpointProperties: @unchecked Sendable, CustomStringConvertible {
    internal let _esquerdo: simd_float4x4
    internal let _direito: simd_float4x4
    public var deviceFromLeftViewpointTransform: simd_float4x4 { _esquerdo }
    public var deviceFromRightViewpointTransform: simd_float4x4 { _direito }
    public var description: String {
        "ViewpointProperties(left: \(_arTexto(_esquerdo)), right: \(_arTexto(_direito)))"
    }
}
