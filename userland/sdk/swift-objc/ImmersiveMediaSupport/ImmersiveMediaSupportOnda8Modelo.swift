// mOS — ImmersiveMediaSupport: quadros e máscaras de vídeo imersivo, comandos de apresentação, calibração e câmeras, o
// descritor do local (VenueDescriptor) e o leitor dos comandos (assinaturas do .swiftinterface do SDK).
// O arquivo .aime do mOS é o JSON do VenueDescriptor codificado aqui (o formato da Apple não é público): um .aime
// gerado no Mac não abre, e o init lança o erro de decodificação.
@_exported import ImmersiveMediaSupport
import Foundation
import CoreMedia
import Metal
import Spatial
import Observation
import simd
import Darwin

// ---------------------------------------------------------------- utilidades internas

/// trava recursiva (o Foundation do mOS não tem NSLock/NSRecursiveLock no módulo do overlay)
internal final class _IMSTrava: @unchecked Sendable {
    private let _m: UnsafeMutablePointer<pthread_mutex_t>
    internal init() {
        _m = .allocate(capacity: 1)
        var a = pthread_mutexattr_t()
        pthread_mutexattr_init(&a)
        pthread_mutexattr_settype(&a, Int32(PTHREAD_MUTEX_RECURSIVE))
        pthread_mutex_init(_m, &a)
        pthread_mutexattr_destroy(&a)
    }
    deinit { pthread_mutex_destroy(_m); _m.deallocate() }
    internal func lock() { pthread_mutex_lock(_m) }
    internal func unlock() { pthread_mutex_unlock(_m) }
}

/// CMTime no JSON: os quatro campos do struct C
internal struct _IMSTempo: Codable {
    var value: Int64
    var timescale: Int32
    var flags: UInt32
    var epoch: Int64
    init(_ t: CMTime) { value = t.value; timescale = t.timescale; flags = t.flags; epoch = t.epoch }
    var tempo: CMTime { CMTime(value: value, timescale: timescale, flags: flags, epoch: epoch) }
}

internal struct _IMSChave: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init(_ s: String) { stringValue = s }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

extension KeyedEncodingContainer where K == _IMSChave {
    mutating func _tempo(_ t: CMTime, _ k: String) throws { try encode(_IMSTempo(t), forKey: _IMSChave(k)) }
    mutating func _tempo(_ t: CMTime?, _ k: String) throws {
        if let t = t { try encode(_IMSTempo(t), forKey: _IMSChave(k)) }
    }
}

extension KeyedDecodingContainer where K == _IMSChave {
    func _tempo(_ k: String) throws -> CMTime { try decode(_IMSTempo.self, forKey: _IMSChave(k)).tempo }
    func _tempoOpcional(_ k: String) throws -> CMTime? { try decodeIfPresent(_IMSTempo.self, forKey: _IMSChave(k))?.tempo }
}

/// matriz 3x3 no JSON: as três colunas
internal func _imsCodificar(_ m: simd_float3x3, _ c: inout KeyedEncodingContainer<_IMSChave>, _ k: String) throws {
    try c.encode([m.columns.0, m.columns.1, m.columns.2], forKey: _IMSChave(k))
}
internal func _imsDecodificar(_ c: KeyedDecodingContainer<_IMSChave>, _ k: String) throws -> simd_float3x3 {
    let cols = try c.decode([SIMD3<Float>].self, forKey: _IMSChave(k))
    guard cols.count == 3 else {
        throw DecodingError.dataCorruptedError(forKey: _IMSChave(k), in: c, debugDescription: "matriz 3x3 com \(cols.count) colunas")
    }
    return simd_float3x3(columns: (cols[0], cols[1], cols[2]))
}

/// os erros que a API pública lança sem tipo próprio (o descritor do local e o envio de prévia)
internal struct _IMSErro: LocalizedError, CustomStringConvertible {
    let mensagem: String
    init(_ m: String) { mensagem = m }
    var errorDescription: String? { mensagem }
    var description: String { mensagem }
}

/// a direção de um esmaecimento sem valor bruto: "in"/"out" no JSON e como chave de codificação
internal enum _IMSDirecao {
    static func texto(_ entrada: Bool) -> String { entrada ? "in" : "out" }
}

// ---------------------------------------------------------------- quadro e máscara de vídeo

public struct ImmersiveVideoFrame: Equatable, Sendable {
    public enum VideoLayout: Sendable {
        case sideBySide
        case overUnder
        case separate
        case mono
    }
    public let presentationTime: CMTime
    public let layout: ImmersiveVideoFrame.VideoLayout
    nonisolated(unsafe) public let pixelBuffers: [CVPixelBuffer]

    public init(pixelBuffer: CVPixelBuffer, presentationTime: CMTime, layout: ImmersiveVideoFrame.VideoLayout = .sideBySide) {
        self.presentationTime = presentationTime
        self.layout = layout
        self.pixelBuffers = [pixelBuffer]
    }
    public init(leftEye: CVPixelBuffer, rightEye: CVPixelBuffer, presentationTime: CMTime) {
        self.presentationTime = presentationTime
        self.layout = .separate
        self.pixelBuffers = [leftEye, rightEye]
    }
    public static func == (a: ImmersiveVideoFrame, b: ImmersiveVideoFrame) -> Bool {
        a.presentationTime == b.presentationTime && a.layout == b.layout && a.pixelBuffers.count == b.pixelBuffers.count
            && zip(a.pixelBuffers, b.pixelBuffers).allSatisfy { $0 === $1 }
    }
}

public struct ImmersiveVideoMask: Equatable, Sendable {
    public enum Layout: Sendable {
        case sideBySide
        case overUnder
        case separate
        case mono
    }
    nonisolated(unsafe) internal let _textura: any MTLTexture
    internal let _layout: Layout
    internal let _equirretangular: Bool

    public static func == (lhs: ImmersiveVideoMask, rhs: ImmersiveVideoMask) -> Bool {
        lhs._layout == rhs._layout && lhs._equirretangular == rhs._equirretangular && lhs._textura === rhs._textura
    }
    public var layout: ImmersiveVideoMask.Layout { _layout }
    public var isInEquirectangularProjection: Bool { _equirretangular }
    public var texture: any MTLTexture { _textura }
    public init(layout: ImmersiveVideoMask.Layout, isInEquirectangularProjection: Bool, texture: any MTLTexture) {
        _layout = layout; _equirretangular = isInEquirectangularProjection; _textura = texture
    }
}

// ---------------------------------------------------------------- modelo de visualização de uma câmera

public struct ImmersiveCameraViewModel: @unchecked Sendable {
    internal let _id: String
    internal let _esquerdo: MDLMesh
    internal let _direito: MDLMesh
    internal let _mascara: ImmersiveVideoMask?
    internal let _fundo: MDLAsset?

    public var cameraID: String { _id }
    public var leftEye: MDLMesh { _esquerdo }
    public var rightEye: MDLMesh { _direito }
    public var mask: ImmersiveVideoMask? { _mascara }
    public var environmentBackdrop: MDLAsset? { _fundo }
}

// ---------------------------------------------------------------- comandos de apresentação

public struct FadeCommand {
    public enum FadeDirection: Codable, CodingKey {
        case `in`
        case out
        public init(from decoder: any Decoder) throws {
            let c = try decoder.singleValueContainer()
            let s = try c.decode(String.self)
            guard let d = FadeDirection(stringValue: s) else {
                throw DecodingError.dataCorruptedError(in: c, debugDescription: "direção de esmaecimento inválida: \(s)")
            }
            self = d
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(stringValue)
        }
        public init?(stringValue: String) {
            switch stringValue {
            case "in": self = .in
            case "out": self = .out
            default: return nil
            }
        }
        public init?(intValue: Int) { return nil }
        public var intValue: Int? { nil }
        public var stringValue: String { _IMSDirecao.texto(self == .in) }
    }
    internal let _id: Int
    public var id: Int { _id }
    public var time: CMTime
    public var duration: CMTime
    public var offset: CMTime?
    public var direction: FadeCommand.FadeDirection
    public var color: simd_float3
    public init(id: Int, time: CMTime, duration: CMTime, direction: FadeCommand.FadeDirection, color: simd_float3, offset: CMTime? = nil) {
        _id = id; self.time = time; self.duration = duration; self.direction = direction; self.color = color; self.offset = offset
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        _id = try c.decode(Int.self, forKey: _IMSChave("id"))
        time = try c._tempo("time")
        duration = try c._tempo("duration")
        offset = try c._tempoOpcional("offset")
        direction = try c.decode(FadeDirection.self, forKey: _IMSChave("direction"))
        color = try c.decode(SIMD3<Float>.self, forKey: _IMSChave("color"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(_id, forKey: _IMSChave("id"))
        try c._tempo(time, "time")
        try c._tempo(duration, "duration")
        try c._tempo(offset, "offset")
        try c.encode(direction, forKey: _IMSChave("direction"))
        try c.encode(color, forKey: _IMSChave("color"))
    }
}

public struct FadeEnvironmentCommand {
    public enum FadeDirection: Codable, CodingKey {
        case `in`
        case out
        public init(from decoder: any Decoder) throws {
            let c = try decoder.singleValueContainer()
            let s = try c.decode(String.self)
            guard let d = FadeDirection(stringValue: s) else {
                throw DecodingError.dataCorruptedError(in: c, debugDescription: "direção de esmaecimento inválida: \(s)")
            }
            self = d
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(stringValue)
        }
        public init?(stringValue: String) {
            switch stringValue {
            case "in": self = .in
            case "out": self = .out
            default: return nil
            }
        }
        public init?(intValue: Int) { return nil }
        public var intValue: Int? { nil }
        public var stringValue: String { _IMSDirecao.texto(self == .in) }
    }
    internal let _id: Int
    public var id: Int { _id }
    public var time: CMTime
    public var duration: CMTime
    public var offset: CMTime?
    public var direction: FadeEnvironmentCommand.FadeDirection
    public var opacity: Float
    public init(id: Int, time: CMTime, duration: CMTime, direction: FadeEnvironmentCommand.FadeDirection, opacity: Float, offset: CMTime? = nil) {
        _id = id; self.time = time; self.duration = duration; self.direction = direction; self.opacity = opacity; self.offset = offset
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        _id = try c.decode(Int.self, forKey: _IMSChave("id"))
        time = try c._tempo("time")
        duration = try c._tempo("duration")
        offset = try c._tempoOpcional("offset")
        direction = try c.decode(FadeDirection.self, forKey: _IMSChave("direction"))
        opacity = try c.decode(Float.self, forKey: _IMSChave("opacity"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(_id, forKey: _IMSChave("id"))
        try c._tempo(time, "time")
        try c._tempo(duration, "duration")
        try c._tempo(offset, "offset")
        try c.encode(direction, forKey: _IMSChave("direction"))
        try c.encode(opacity, forKey: _IMSChave("opacity"))
    }
}

public struct SetCameraCommand {
    public struct Overrides: Codable, Sendable {
        internal var _rotacao: Rotation3DFloat?
        public var rotation: Rotation3DFloat? {
            get { _rotacao }
            set { _rotacao = newValue }
        }
        public var lensDefinitionData: ImmersiveCameraLensDefinition?
        public var maskData: ImmersiveDynamicMask?
        public init(rotation: Rotation3DFloat? = nil, lensDefinitionData: ImmersiveCameraLensDefinition? = nil, maskData: ImmersiveDynamicMask? = nil) {
            _rotacao = rotation; self.lensDefinitionData = lensDefinitionData; self.maskData = maskData
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _IMSChave.self)
            try c.encodeIfPresent(_rotacao, forKey: _IMSChave("rotation"))
            try c.encodeIfPresent(lensDefinitionData, forKey: _IMSChave("lensDefinitionData"))
            try c.encodeIfPresent(maskData, forKey: _IMSChave("maskData"))
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _IMSChave.self)
            _rotacao = try c.decodeIfPresent(Rotation3DFloat.self, forKey: _IMSChave("rotation"))
            lensDefinitionData = try c.decodeIfPresent(ImmersiveCameraLensDefinition.self, forKey: _IMSChave("lensDefinitionData"))
            maskData = try c.decodeIfPresent(ImmersiveDynamicMask.self, forKey: _IMSChave("maskData"))
        }
    }
    internal let _id: Int
    public var id: Int { _id }
    public var time: CMTime
    /// a troca de câmera é instantânea: duração zero
    public var duration: CMTime
    public var offset: CMTime?
    public var cameraID: String
    public var overrides: SetCameraCommand.Overrides?
    public init(id: Int, time: CMTime, cameraID: String, overrides: SetCameraCommand.Overrides?) {
        _id = id; self.time = time; self.cameraID = cameraID; self.overrides = overrides
        duration = .zero; offset = nil
    }
    public init(id: Int, time: CMTime, cameraID: String) {
        self.init(id: id, time: time, cameraID: cameraID, overrides: nil)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        _id = try c.decode(Int.self, forKey: _IMSChave("id"))
        time = try c._tempo("time")
        duration = try c._tempoOpcional("duration") ?? .zero
        offset = try c._tempoOpcional("offset")
        cameraID = try c.decode(String.self, forKey: _IMSChave("cameraID"))
        overrides = try c.decodeIfPresent(Overrides.self, forKey: _IMSChave("overrides"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(_id, forKey: _IMSChave("id"))
        try c._tempo(time, "time")
        try c._tempo(duration, "duration")
        try c._tempo(offset, "offset")
        try c.encode(cameraID, forKey: _IMSChave("cameraID"))
        try c.encodeIfPresent(overrides, forKey: _IMSChave("overrides"))
    }
}

public struct ShotFlopCommand {
    internal let _id: Int
    public var id: Int { _id }
    public var time: CMTime
    public var duration: CMTime
    public var offset: CMTime?
    public init(id: Int, time: CMTime, duration: CMTime, offset: CMTime? = nil) {
        _id = id; self.time = time; self.duration = duration; self.offset = offset
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        _id = try c.decode(Int.self, forKey: _IMSChave("id"))
        time = try c._tempo("time")
        duration = try c._tempo("duration")
        offset = try c._tempoOpcional("offset")
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(_id, forKey: _IMSChave("id"))
        try c._tempo(time, "time")
        try c._tempo(duration, "duration")
        try c._tempo(offset, "offset")
    }
}

public struct ShotFlipCommand {
    internal let _id: Int
    public var id: Int { _id }
    public var time: CMTime
    public var duration: CMTime
    public var offset: CMTime?
    public init(id: Int, time: CMTime, duration: CMTime, offset: CMTime? = nil) {
        _id = id; self.time = time; self.duration = duration; self.offset = offset
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        _id = try c.decode(Int.self, forKey: _IMSChave("id"))
        time = try c._tempo("time")
        duration = try c._tempo("duration")
        offset = try c._tempoOpcional("offset")
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(_id, forKey: _IMSChave("id"))
        try c._tempo(time, "time")
        try c._tempo(duration, "duration")
        try c._tempo(offset, "offset")
    }
}

extension FadeCommand: Sendable {}
extension FadeCommand.FadeDirection: Equatable {}
extension FadeCommand.FadeDirection: Hashable {}
extension FadeEnvironmentCommand: Sendable {}
extension FadeEnvironmentCommand.FadeDirection: Equatable {}
extension FadeEnvironmentCommand.FadeDirection: Hashable {}
extension SetCameraCommand: Sendable {}
extension ShotFlopCommand: Sendable {}
extension ShotFlipCommand: Sendable {}

public enum PresentationCommand: Codable, Sendable {
    case setCamera(SetCameraCommand)
    case fade(FadeCommand)
    case shotFlop(ShotFlopCommand)
    case fadeEnvironment(FadeEnvironmentCommand)
    case shotFlip(ShotFlipCommand)

    /// {"<caso>": {...}}, a forma que o Codable sintetizado daria a um enum com valor associado
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        guard let k = c.allKeys.first, c.allKeys.count == 1 else {
            throw DecodingError.dataCorrupted(.init(codingPath: c.codingPath, debugDescription: "comando sem caso único"))
        }
        let d = try c.superDecoder(forKey: k)
        switch k.stringValue {
        case "setCamera": self = .setCamera(try SetCameraCommand(from: d))
        case "fade": self = .fade(try FadeCommand(from: d))
        case "shotFlop": self = .shotFlop(try ShotFlopCommand(from: d))
        case "fadeEnvironment": self = .fadeEnvironment(try FadeEnvironmentCommand(from: d))
        case "shotFlip": self = .shotFlip(try ShotFlipCommand(from: d))
        default:
            throw DecodingError.dataCorruptedError(forKey: k, in: c, debugDescription: "comando desconhecido: \(k.stringValue)")
        }
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        switch self {
        case .setCamera(let x): try x.encode(to: c.superEncoder(forKey: _IMSChave("setCamera")))
        case .fade(let x): try x.encode(to: c.superEncoder(forKey: _IMSChave("fade")))
        case .shotFlop(let x): try x.encode(to: c.superEncoder(forKey: _IMSChave("shotFlop")))
        case .fadeEnvironment(let x): try x.encode(to: c.superEncoder(forKey: _IMSChave("fadeEnvironment")))
        case .shotFlip(let x): try x.encode(to: c.superEncoder(forKey: _IMSChave("shotFlip")))
        }
    }
    public var id: Int {
        switch self {
        case .setCamera(let x): return x.id
        case .fade(let x): return x.id
        case .shotFlop(let x): return x.id
        case .fadeEnvironment(let x): return x.id
        case .shotFlip(let x): return x.id
        }
    }
    public var time: CMTime {
        get {
            switch self {
            case .setCamera(let x): return x.time
            case .fade(let x): return x.time
            case .shotFlop(let x): return x.time
            case .fadeEnvironment(let x): return x.time
            case .shotFlip(let x): return x.time
            }
        }
        set {
            switch self {
            case .setCamera(var x): x.time = newValue; self = .setCamera(x)
            case .fade(var x): x.time = newValue; self = .fade(x)
            case .shotFlop(var x): x.time = newValue; self = .shotFlop(x)
            case .fadeEnvironment(var x): x.time = newValue; self = .fadeEnvironment(x)
            case .shotFlip(var x): x.time = newValue; self = .shotFlip(x)
            }
        }
    }
    public var duration: CMTime {
        switch self {
        case .setCamera(let x): return x.duration
        case .fade(let x): return x.duration
        case .shotFlop(let x): return x.duration
        case .fadeEnvironment(let x): return x.duration
        case .shotFlip(let x): return x.duration
        }
    }
    public var offset: CMTime? {
        switch self {
        case .setCamera(let x): return x.offset
        case .fade(let x): return x.offset
        case .shotFlop(let x): return x.offset
        case .fadeEnvironment(let x): return x.offset
        case .shotFlip(let x): return x.offset
        }
    }

    /// o instante em que o comando começa a valer: time mais o offset
    internal var _inicio: CMTime { offset.map { CMTimeAdd(time, $0) } ?? time }
}

public struct PresentationDescriptor: Sendable {
    public var duration: CMTime?
    public var commands: [PresentationCommand]
    public init(duration: CMTime? = nil, commands: [PresentationCommand] = []) {
        self.duration = duration; self.commands = commands
    }
    public init(commands: [PresentationCommand] = []) {
        self.init(duration: nil, commands: commands)
    }
}

// ---------------------------------------------------------------- calibração

@_hasMissingDesignatedInitializers
final public class ImmersiveCameraMeshCalibration: Codable, Sendable {
    final public let name: String
    final public let usdzData: Data
    public init(name: String, usdzData: Data) { self.name = name; self.usdzData = usdzData }
    final public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(name, forKey: _IMSChave("name"))
        try c.encode(usdzData, forKey: _IMSChave("usdzData"))
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        name = try c.decode(String.self, forKey: _IMSChave("name"))
        usdzData = try c.decode(Data.self, forKey: _IMSChave("usdzData"))
    }
}

public struct ImmersiveCameraCalibration: Codable, Sendable {
    public enum CalibrationType: Codable, Sendable {
        case usdzMesh(ImmersiveCameraMeshCalibration)
        case immersiveCameraLensDefinition(ImmersiveCameraLensDefinition)
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _IMSChave.self)
            switch self {
            case .usdzMesh(let m): try m.encode(to: c.superEncoder(forKey: _IMSChave("usdzMesh")))
            case .immersiveCameraLensDefinition(let l):
                try l.encode(to: c.superEncoder(forKey: _IMSChave("immersiveCameraLensDefinition")))
            }
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _IMSChave.self)
            if c.contains(_IMSChave("usdzMesh")) {
                self = .usdzMesh(try ImmersiveCameraMeshCalibration(from: c.superDecoder(forKey: _IMSChave("usdzMesh"))))
            } else if c.contains(_IMSChave("immersiveCameraLensDefinition")) {
                self = .immersiveCameraLensDefinition(
                    try ImmersiveCameraLensDefinition(from: c.superDecoder(forKey: _IMSChave("immersiveCameraLensDefinition"))))
            } else {
                throw DecodingError.dataCorrupted(.init(codingPath: c.codingPath, debugDescription: "calibração sem tipo"))
            }
        }
    }

    public struct CameraOrigin: Codable, Sendable {
        internal var _esquerda: Point3DFloat
        internal var _direita: Point3DFloat
        public static let zero = CameraOrigin()
        public init(left: Point3DFloat = .zero, right: Point3DFloat = .zero) { _esquerda = left; _direita = right }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _IMSChave.self)
            _esquerda = try c.decode(Point3DFloat.self, forKey: _IMSChave("left"))
            _direita = try c.decode(Point3DFloat.self, forKey: _IMSChave("right"))
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _IMSChave.self)
            try c.encode(_esquerda, forKey: _IMSChave("left"))
            try c.encode(_direita, forKey: _IMSChave("right"))
        }
    }

    public struct CameraTextureMapping: Codable, Sendable {
        internal var _esquerda: simd_float3x3
        internal var _direita: simd_float3x3
        public static let identity = CameraTextureMapping()
        public init(left: matrix_float3x3 = matrix_identity_float3x3, right: matrix_float3x3 = matrix_identity_float3x3) {
            _esquerda = left; _direita = right
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _IMSChave.self)
            _esquerda = try _imsDecodificar(c, "left")
            _direita = try _imsDecodificar(c, "right")
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _IMSChave.self)
            try _imsCodificar(_esquerda, &c, "left")
            try _imsCodificar(_direita, &c, "right")
        }
    }

    internal var _tipo: CalibrationType
    public var type: ImmersiveCameraCalibration.CalibrationType { _tipo }
    public var name: String
    public var mask: ImmersiveCameraMask?
    public var positionable: Bool
    public var origin: ImmersiveCameraCalibration.CameraOrigin
    public var textureMapping: ImmersiveCameraCalibration.CameraTextureMapping
    public var environmentFilename: String?

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        name = try c.decode(String.self, forKey: _IMSChave("name"))
        _tipo = try c.decode(CalibrationType.self, forKey: _IMSChave("type"))
        mask = try c.decodeIfPresent(ImmersiveCameraMask.self, forKey: _IMSChave("mask"))
        positionable = try c.decodeIfPresent(Bool.self, forKey: _IMSChave("positionable")) ?? false
        origin = try c.decodeIfPresent(CameraOrigin.self, forKey: _IMSChave("origin")) ?? .zero
        textureMapping = try c.decodeIfPresent(CameraTextureMapping.self, forKey: _IMSChave("textureMapping")) ?? .identity
        environmentFilename = try c.decodeIfPresent(String.self, forKey: _IMSChave("environmentFilename"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(name, forKey: _IMSChave("name"))
        try c.encode(_tipo, forKey: _IMSChave("type"))
        try c.encodeIfPresent(mask, forKey: _IMSChave("mask"))
        try c.encode(positionable, forKey: _IMSChave("positionable"))
        try c.encode(origin, forKey: _IMSChave("origin"))
        try c.encode(textureMapping, forKey: _IMSChave("textureMapping"))
        try c.encodeIfPresent(environmentFilename, forKey: _IMSChave("environmentFilename"))
    }
    public init(name: String, type: ImmersiveCameraCalibration.CalibrationType, mask: ImmersiveCameraMask? = nil,
                positionable: Bool = false, origin: ImmersiveCameraCalibration.CameraOrigin = .zero,
                textureMapping: ImmersiveCameraCalibration.CameraTextureMapping = .identity, environmentFilename: String? = nil) {
        self.name = name; _tipo = type; self.mask = mask; self.positionable = positionable; self.origin = origin
        self.textureMapping = textureMapping; self.environmentFilename = environmentFilename
    }
}

public struct ImmersiveCamera: Codable, Identifiable, Sendable {
    public enum CameraType: Codable, Sendable {
        case stereoCamera
        public init(from decoder: any Decoder) throws {
            let c = try decoder.singleValueContainer()
            let s = try c.decode(String.self)
            guard s == "stereoCamera" else {
                throw DecodingError.dataCorruptedError(in: c, debugDescription: "tipo de câmera desconhecido: \(s)")
            }
            self = .stereoCamera
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode("stereoCamera")
        }
    }
    public var id: String
    public var type: ImmersiveCamera.CameraType
    public var presentationFrameRate: Int
    public var pose: Pose3DFloat
    public var calibration: ImmersiveCameraCalibration
    /// 90 quadros por segundo, a taxa do Apple Immersive Video
    public static let defaultPresentationFrameRate: Int = 90
    public init(id: String, calibration: ImmersiveCameraCalibration, type: ImmersiveCamera.CameraType = .stereoCamera,
                presentationFrameRate: Int = defaultPresentationFrameRate, pose: Pose3DFloat = .identity) {
        self.id = id; self.calibration = calibration; self.type = type
        self.presentationFrameRate = presentationFrameRate; self.pose = pose
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(id, forKey: _IMSChave("id"))
        try c.encode(type, forKey: _IMSChave("type"))
        try c.encode(presentationFrameRate, forKey: _IMSChave("presentationFrameRate"))
        try c.encode(pose, forKey: _IMSChave("pose"))
        try c.encode(calibration, forKey: _IMSChave("calibration"))
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        id = try c.decode(String.self, forKey: _IMSChave("id"))
        type = try c.decodeIfPresent(CameraType.self, forKey: _IMSChave("type")) ?? .stereoCamera
        presentationFrameRate = try c.decodeIfPresent(Int.self, forKey: _IMSChave("presentationFrameRate"))
            ?? ImmersiveCamera.defaultPresentationFrameRate
        pose = try c.decodeIfPresent(Pose3DFloat.self, forKey: _IMSChave("pose")) ?? .identity
        calibration = try c.decode(ImmersiveCameraCalibration.self, forKey: _IMSChave("calibration"))
    }
    public typealias ID = String
}

extension ImmersiveCamera.CameraType: Equatable {}
extension ImmersiveCamera.CameraType: Hashable {}

// ---------------------------------------------------------------- máscaras

@_hasMissingDesignatedInitializers
final public class ImmersiveImageMask: Codable, Sendable {
    final public let name: String
    final public let maskData: Data?
    /// lê o arquivo agora; um arquivo que não abre deixa a máscara sem dados
    public init(name: String, maskURL: URL) {
        self.name = name
        self.maskData = try? Data(contentsOf: maskURL)
    }
    public init(name: String, maskData: Data? = nil) { self.name = name; self.maskData = maskData }
    final public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(name, forKey: _IMSChave("name"))
        try c.encodeIfPresent(maskData, forKey: _IMSChave("maskData"))
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        name = try c.decode(String.self, forKey: _IMSChave("name"))
        maskData = try c.decodeIfPresent(Data.self, forKey: _IMSChave("maskData"))
    }
}

/// codificação por nome dos enums simples da máscara dinâmica
internal protocol _IMSEnumNomeado: CaseIterable, Equatable {
    var _nome: String { get }
}
extension _IMSEnumNomeado {
    static func _ler(_ decoder: any Decoder) throws -> Self {
        let c = try decoder.singleValueContainer()
        let s = try c.decode(String.self)
        guard let v = allCases.first(where: { $0._nome == s }) else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "valor desconhecido: \(s)")
        }
        return v
    }
    func _gravar(_ encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_nome)
    }
}

public struct ImmersiveDynamicMask: Codable, Sendable {
    public enum EdgeTreatment: Codable, Sendable {
        case linear
        case easeInOut
        public init(from decoder: any Decoder) throws { self = try EdgeTreatment._ler(decoder) }
        public func encode(to encoder: any Encoder) throws { try _gravar(encoder) }
    }
    public enum StereoRelation: Codable, Sendable {
        case separate
        case mirror
        case identical
        public init(from decoder: any Decoder) throws { self = try StereoRelation._ler(decoder) }
        public func encode(to encoder: any Encoder) throws { try _gravar(encoder) }
    }
    public enum ControlPointInterpolation: Codable, Sendable {
        case linear
        case cubicHermite
        public init(from decoder: any Decoder) throws { self = try ControlPointInterpolation._ler(decoder) }
        public func encode(to encoder: any Encoder) throws { try _gravar(encoder) }
    }
    public var name: String
    public var stereoRelation: ImmersiveDynamicMask.StereoRelation
    public var edgeTreatment: ImmersiveDynamicMask.EdgeTreatment
    public var controlPointInterpolation: ImmersiveDynamicMask.ControlPointInterpolation
    public var leftControlPoints: [Point3DFloat]
    public var rightControlPoints: [Point3DFloat]
    public var edgeWidthInDegrees: Float
    public init(name: String, stereoRelation: ImmersiveDynamicMask.StereoRelation, edgeTreatment: ImmersiveDynamicMask.EdgeTreatment,
                controlPointInterpolation: ImmersiveDynamicMask.ControlPointInterpolation, leftControlPoints: [Point3DFloat],
                rightControlPoints: [Point3DFloat], edgeWidthInDegrees: Float) {
        self.name = name; self.stereoRelation = stereoRelation; self.edgeTreatment = edgeTreatment
        self.controlPointInterpolation = controlPointInterpolation; self.leftControlPoints = leftControlPoints
        self.rightControlPoints = rightControlPoints; self.edgeWidthInDegrees = edgeWidthInDegrees
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        name = try c.decode(String.self, forKey: _IMSChave("name"))
        stereoRelation = try c.decode(StereoRelation.self, forKey: _IMSChave("stereoRelation"))
        edgeTreatment = try c.decode(EdgeTreatment.self, forKey: _IMSChave("edgeTreatment"))
        controlPointInterpolation = try c.decode(ControlPointInterpolation.self, forKey: _IMSChave("controlPointInterpolation"))
        leftControlPoints = try c.decode([Point3DFloat].self, forKey: _IMSChave("leftControlPoints"))
        rightControlPoints = try c.decode([Point3DFloat].self, forKey: _IMSChave("rightControlPoints"))
        edgeWidthInDegrees = try c.decode(Float.self, forKey: _IMSChave("edgeWidthInDegrees"))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(name, forKey: _IMSChave("name"))
        try c.encode(stereoRelation, forKey: _IMSChave("stereoRelation"))
        try c.encode(edgeTreatment, forKey: _IMSChave("edgeTreatment"))
        try c.encode(controlPointInterpolation, forKey: _IMSChave("controlPointInterpolation"))
        try c.encode(leftControlPoints, forKey: _IMSChave("leftControlPoints"))
        try c.encode(rightControlPoints, forKey: _IMSChave("rightControlPoints"))
        try c.encode(edgeWidthInDegrees, forKey: _IMSChave("edgeWidthInDegrees"))
    }
}

extension ImmersiveDynamicMask.EdgeTreatment: Equatable, Hashable, CaseIterable, _IMSEnumNomeado {
    var _nome: String { self == .linear ? "linear" : "easeInOut" }
}
extension ImmersiveDynamicMask.StereoRelation: Equatable, Hashable, CaseIterable, _IMSEnumNomeado {
    var _nome: String {
        switch self {
        case .separate: return "separate"
        case .mirror: return "mirror"
        case .identical: return "identical"
        }
    }
}
extension ImmersiveDynamicMask.ControlPointInterpolation: Equatable, Hashable, CaseIterable, _IMSEnumNomeado {
    var _nome: String { self == .linear ? "linear" : "cubicHermite" }
}

public enum ImmersiveCameraMask: Codable, Sendable {
    case image(ImmersiveImageMask)
    case dynamic(ImmersiveDynamicMask)
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        if c.contains(_IMSChave("image")) {
            self = .image(try ImmersiveImageMask(from: c.superDecoder(forKey: _IMSChave("image"))))
        } else if c.contains(_IMSChave("dynamic")) {
            self = .dynamic(try ImmersiveDynamicMask(from: c.superDecoder(forKey: _IMSChave("dynamic"))))
        } else {
            throw DecodingError.dataCorrupted(.init(codingPath: c.codingPath, debugDescription: "máscara sem tipo"))
        }
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        switch self {
        case .image(let m): try m.encode(to: c.superEncoder(forKey: _IMSChave("image")))
        case .dynamic(let m): try m.encode(to: c.superEncoder(forKey: _IMSChave("dynamic")))
        }
    }
}

// ---------------------------------------------------------------- definição de lente

public struct ImmersiveCameraLensDefinition: Codable, Sendable {
    public enum STMapType {
        case equirectangular
        case equidistant
    }
    public enum Eye {
        case left
        case right
    }

    /// o modelo de lente olho de peixe equidistante de cada olho: campo de visão (graus) e centro óptico
    /// normalizado (0...1) na imagem
    internal struct _Olho: Codable, Sendable {
        var fieldOfView: Float
        var centerX: Float
        var centerY: Float
    }
    public var cameraID: String
    internal var _esquerdo: _Olho
    internal var _direito: _Olho

    /// o JSON da definição de lente: {"cameraID", "left": {fieldOfView, centerX, centerY}, "right": {...}}
    public init(from data: Data) throws {
        self = try JSONDecoder().decode(ImmersiveCameraLensDefinition.self, from: data)
    }

    /// preenche a textura (rg32Float ou rgba32Float, um texel por pixel de saída) com as coordenadas (s, t)
    /// normalizadas da imagem do olho de onde vem cada pixel da projeção pedida
    public func generateSTMap(device: any MTLDevice, cameraEye: ImmersiveCameraLensDefinition.Eye,
                              stmapType: ImmersiveCameraLensDefinition.STMapType, into texture: any MTLTexture) async throws {
        let comps: Int
        switch texture.pixelFormat {
        case .rg32Float: comps = 2
        case .rgba32Float: comps = 4
        default: throw _IMSErro("o ST map precisa de uma textura rg32Float ou rgba32Float")
        }
        let olho = cameraEye == .left ? _esquerdo : _direito
        let w = texture.width, h = texture.height
        guard w > 0, h > 0 else { return }
        let fovLente = max(olho.fieldOfView, 1) * .pi / 180
        var buf = [Float](repeating: 0, count: w * h * comps)
        for y in 0..<h {
            for x in 0..<w {
                let u = (Float(x) + 0.5) / Float(w), v = (Float(y) + 0.5) / Float(h)
                // a direção do raio do pixel de saída
                let dir: SIMD3<Float>
                switch stmapType {
                case .equirectangular:
                    // longitude e latitude cobrindo o campo de visão da lente
                    let lon = (u - 0.5) * fovLente, lat = (0.5 - v) * fovLente
                    dir = SIMD3<Float>(cosf(lat) * sinf(lon), sinf(lat), -cosf(lat) * cosf(lon))
                case .equidistant:
                    let px = (u - 0.5) * 2, py = (0.5 - v) * 2
                    let r = sqrtf(px * px + py * py)
                    let teta = r * fovLente / 2
                    let fi = atan2f(py, px)
                    dir = SIMD3<Float>(sinf(teta) * cosf(fi), sinf(teta) * sinf(fi), -cosf(teta))
                }
                // a lente equidistante: raio na imagem proporcional ao ângulo com o eixo óptico
                let teta = acosf(max(-1, min(1, -dir.z)))
                let fi = atan2f(dir.y, dir.x)
                let r = teta / (fovLente / 2) * 0.5
                let s = olho.centerX + r * cosf(fi)
                let t = olho.centerY - r * sinf(fi)
                let i = (y * w + x) * comps
                buf[i] = s
                buf[i + 1] = t
                if comps == 4 { buf[i + 2] = 0; buf[i + 3] = (s >= 0 && s <= 1 && t >= 0 && t <= 1) ? 1 : 0 }
            }
        }
        let regiao = MTLRegion(origin: MTLOrigin(x: 0, y: 0, z: 0), size: MTLSize(width: w, height: h, depth: 1))
        buf.withUnsafeBytes { texture.replace(regiao, mipmapLevel: 0, withBytes: $0.baseAddress!, bytesPerRow: w * comps * 4) }
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _IMSChave.self)
        cameraID = try c.decode(String.self, forKey: _IMSChave("cameraID"))
        _esquerdo = try c.decode(_Olho.self, forKey: _IMSChave("left"))
        _direito = try c.decodeIfPresent(_Olho.self, forKey: _IMSChave("right")) ?? _esquerdo
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _IMSChave.self)
        try c.encode(cameraID, forKey: _IMSChave("cameraID"))
        try c.encode(_esquerdo, forKey: _IMSChave("left"))
        try c.encode(_direito, forKey: _IMSChave("right"))
    }
}

// ---------------------------------------------------------------- descritor do local

final public actor VenueDescriptor {
    private var _cameras: [ImmersiveCamera] = []
    nonisolated(unsafe) private let _dispositivo: (any MTLDevice)?

    /// o JSON do local (o .aime do mOS)
    internal struct _Arquivo: Codable { var version: Int; var cameras: [ImmersiveCamera] }

    final public var aimeData: Data? {
        get throws {
            let enc = JSONEncoder()
            return try enc.encode(_Arquivo(version: 1, cameras: _cameras))
        }
    }
    final public var cameras: [ImmersiveCamera] { _cameras }

    public init(device: (any MTLDevice)? = nil) {
        _dispositivo = device ?? MTLCreateSystemDefaultDevice()
    }
    /// designado no binário (o .swiftinterface o mostra como convenience; para o cliente a chamada é a mesma)
    public init(aimeURL: URL, device: (any MTLDevice)? = nil) async throws {
        _dispositivo = device ?? MTLCreateSystemDefaultDevice()
        _cameras = try JSONDecoder().decode(_Arquivo.self, from: try Data(contentsOf: aimeURL)).cameras
    }
    public init(aimeData: Data, device: (any MTLDevice)? = nil) async throws {
        _dispositivo = device ?? MTLCreateSystemDefaultDevice()
        _cameras = try JSONDecoder().decode(_Arquivo.self, from: aimeData).cameras
    }
    final public func addCamera(_ camera: ImmersiveCamera) throws {
        guard !_cameras.contains(where: { $0.id == camera.id }) else {
            throw _IMSErro("já existe uma câmera com o id \(camera.id)")
        }
        _cameras.append(camera)
    }
    final public func removeCamera(id: String) throws {
        guard let i = _cameras.firstIndex(where: { $0.id == id }) else { throw _IMSErro("não há câmera com o id \(id)") }
        _cameras.remove(at: i)
    }
    /// a malha de cada olho sai da calibração (USDZ ou definição de lente) pelo ModelIO, que no mOS não tem geometria:
    /// as malhas vêm vazias e o fundo de ambiente é um MDLAsset vazio quando a calibração cita um arquivo
    final public func cameraViewModel(for id: String) -> ImmersiveCameraViewModel? {
        guard let cam = _cameras.first(where: { $0.id == id }) else { return nil }
        return ImmersiveCameraViewModel(_id: cam.id, _esquerdo: MDLMesh(), _direito: MDLMesh(), _mascara: nil,
                                        _fundo: cam.calibration.environmentFilename == nil ? nil : MDLAsset())
    }
    final public func save(to aimeURL: URL) throws {
        guard let d = try aimeData else { throw _IMSErro("descritor sem dados") }
        try d.write(to: aimeURL)
    }
}

// ---------------------------------------------------------------- leitor dos comandos

@_hasMissingDesignatedInitializers
public class PresentationDescriptorReader: @unchecked Sendable {
    private let _trava = _IMSTrava()
    private var _descritor: PresentationDescriptor
    private let _lateral: Bool
    private var _camera: String?
    private var _opacidadeCor: Float = 0
    private var _cor = simd_float3(0, 0, 0)
    private var _opacidadeAmbiente: Float = 1
    private var _flop = false
    private var _flip = false
    private var _overrides: SetCameraCommand.Overrides?

    public var cameraID: String? { _trava.lock(); defer { _trava.unlock() }; return _camera }
    public var colorFadeOpacity: Float { _trava.lock(); defer { _trava.unlock() }; return _opacidadeCor }
    public var colorFade: simd_float3 { _trava.lock(); defer { _trava.unlock() }; return _cor }
    public var environmentFadeOpacity: Float { _trava.lock(); defer { _trava.unlock() }; return _opacidadeAmbiente }
    public var isShotFlopped: Bool { _trava.lock(); defer { _trava.unlock() }; return _flop }
    public var isShotFlipped: Bool { _trava.lock(); defer { _trava.unlock() }; return _flip }
    public var presentationCommands: [PresentationCommand] { _descritor.commands }
    public var isSideloaded: Bool { _lateral }
    public var cameraOverrides: SetCameraCommand.Overrides? { _trava.lock(); defer { _trava.unlock() }; return _overrides }
    public var presentationDescriptor: PresentationDescriptor { _descritor }

    public init(presentationDescriptor: PresentationDescriptor, isSideloaded: Bool = false) {
        _descritor = presentationDescriptor
        _lateral = isSideloaded
    }

    /// recalcula o estado no instante: os comandos em ordem de início, cada esmaecimento interpolado pela fração
    /// da sua duração já passada
    public func processPresentationCommands(for presentationTimeStamp: CMTime) {
        let t = CMTimeGetSeconds(presentationTimeStamp)
        var camera: String? = nil, overrides: SetCameraCommand.Overrides? = nil
        var opCor: Float = 0, cor = simd_float3(0, 0, 0), opAmb: Float = 1, flop = false, flip = false
        let ordem = _descritor.commands.sorted { CMTimeCompare($0._inicio, $1._inicio) < 0 }
        for cmd in ordem {
            let ini = CMTimeGetSeconds(cmd._inicio)
            guard ini <= t else { break }
            let dur = CMTimeGetSeconds(cmd.duration)
            let fr = Float(dur > 0 ? min(1, (t - ini) / dur) : 1)
            switch cmd {
            case .setCamera(let c): camera = c.cameraID; overrides = c.overrides
            case .fade(let f):
                cor = f.color
                opCor = f.direction == .out ? fr : 1 - fr
            case .fadeEnvironment(let f):
                opAmb = f.direction == .in ? fr * f.opacity : (1 - fr) * opAmb + fr * f.opacity
            case .shotFlop: flop.toggle()
            case .shotFlip: flip.toggle()
            }
        }
        _trava.lock()
        _camera = camera; _overrides = overrides; _opacidadeCor = opCor; _cor = cor
        _opacidadeAmbiente = opAmb; _flop = flop; _flip = flip
        _trava.unlock()
    }

    /// o item de metadado com os comandos que começam no intervalo do quadro (nil se nenhum)
    public func metadataItem(frameTimeRange: CMTimeRange) throws -> AVMetadataItem? {
        let cmds = _descritor.commands.filter { CMTimeRangeContainsTime(frameTimeRange, $0._inicio) != 0 }
        guard !cmds.isEmpty else { return nil }
        return try _imsItem(cmds, frameTimeRange.start, frameTimeRange.duration)
    }

    /// um item por comando (só os do intervalo, se houver)
    public func metadataTrack(timeRange: CMTimeRange? = nil) throws -> [AVMetadataItem] {
        var r: [AVMetadataItem] = []
        for c in _descritor.commands {
            if let tr = timeRange, CMTimeRangeContainsTime(tr, c._inicio) == 0 { continue }
            r.append(try _imsItem([c], c._inicio, c.duration))
        }
        return r
    }

    /// os comandos em vigor no instante (começaram e não terminaram; os instantâneos só no próprio instante)
    public func outputPresentationCommands(for time: CMTime) -> [PresentationCommand]? {
        let t = CMTimeGetSeconds(time)
        let r = _descritor.commands.filter { c in
            let ini = CMTimeGetSeconds(c._inicio), dur = CMTimeGetSeconds(c.duration)
            return dur > 0 ? (ini <= t && t < ini + dur) : ini == t
        }
        return r.isEmpty ? nil : r
    }
}

extension PresentationDescriptorReader: Observable {}

/// o identificador de metadado dos comandos no mOS (o da Apple não é público): chave "mdta" com o JSON dos comandos
internal let _imsIdentificadorMetadado = "mdta/com.apple.quicktime.immersive-presentation-commands"

internal func _imsItem(_ cmds: [PresentationCommand], _ inicio: CMTime, _ duracao: CMTime) throws -> AVMetadataItem {
    let d = try JSONEncoder().encode(cmds)
    let item = AVMutableMetadataItem()
    item.setIdentifier(_imsIdentificadorMetadado._bridgeToObjectiveC())
    item.setDataType("com.apple.metadata.datatype.JSON"._bridgeToObjectiveC())
    item.setValue(d._bridgeToObjectiveC())
    item.setTime(inicio)
    item.setDuration(duracao)
    return item
}
