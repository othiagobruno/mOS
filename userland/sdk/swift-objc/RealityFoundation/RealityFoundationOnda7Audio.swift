// mOS — RealityFoundation, onda 7: áudio e LoadRequest.
// Assinaturas copiadas do .swiftinterface do SDK (macOS 27.2): AudioResource, AudioFileResource, AudioPlaybackController,
// os componentes de áudio (espacial, de canal, ambiente, biblioteca), os tipos de Audio (decibéis, diretividade,
// atenuação, materiais acústicos) e as chamadas de Entity que tocam som. Compilar com -module-name RealityFoundation,
// junto com a onda 6 e os outros arquivos da onda 7, importando Combine (o LoadRequest é um Combine.Publisher) e
// ObjectiveC (o som sai pelo AVAudioPlayer do libSystem, chamado pelo objc_msgSend).
// O RealityKit mistura e espacializa o som no motor; aqui cada reprodução é um AVAudioPlayer. O ganho em decibéis vira
// volume linear, o ganho do componente da entidade soma ao do controlador e, numa cena com ouvinte
// (Scene.__audioListener), a atenuação pela distância segue o rolloff do SpatialAudioComponent. Panorâmica, reverberação
// e diretividade ficam gravadas e não alteram o som (é o que um Mac sem saída espacial faz com elas).
// Ficam de fora: o gerador de áudio (AudioGeneratorController, que depende do AVAudioSourceNodeRenderBlock), o
// AudioPlaybackGroupController e os play(at: AVAudioTime) do macOS 27, que dependem do módulo AVFAudio.
import Foundation
import Darwin
import simd
import Combine
import ObjectiveC

// MARK: - objc_msgSend

/// as chamadas ao AVAudioPlayer, NSURL, NSString e NSData do libSystem
internal enum _RKObjC {
    private static let alca = UnsafeMutableRawPointer(bitPattern: -2)   // RTLD_DEFAULT
    private static func simbolo(_ n: String) -> UnsafeMutableRawPointer? { dlsym(alca, n) }

    static let msgSend = simbolo("objc_msgSend")
    private typealias GetClass = @convention(c) (UnsafePointer<CChar>) -> AnyClass?
    private typealias RegSel = @convention(c) (UnsafePointer<CChar>) -> Selector
    private static let getClass: GetClass? = simbolo("objc_getClass").map { unsafeBitCast($0, to: GetClass.self) }
    private static let regSel: RegSel? = simbolo("sel_registerName").map { unsafeBitCast($0, to: RegSel.self) }

    static func classe(_ nome: String) -> AnyClass? { getClass.flatMap { f in nome.withCString { f($0) } } }
    static func sel(_ nome: String) -> Selector? { regSel.map { f in nome.withCString { f($0) } } }

    /// [o s], resultado sem posse
    static func obj(_ o: AnyObject, _ s: String) -> AnyObject? {
        guard let m = msgSend, let s = sel(s) else { return nil }
        typealias F = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>?
        return unsafeBitCast(m, to: F.self)(o, s)?.takeUnretainedValue()
    }

    static func void(_ o: AnyObject, _ s: String) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector) -> Void
        unsafeBitCast(m, to: F.self)(o, s)
    }

    static func bool(_ o: AnyObject, _ s: String) -> Bool {
        guard let m = msgSend, let s = sel(s) else { return false }
        typealias F = @convention(c) (AnyObject, Selector) -> Int8
        return unsafeBitCast(m, to: F.self)(o, s) != 0
    }

    static func double(_ o: AnyObject, _ s: String) -> Double {
        guard let m = msgSend, let s = sel(s) else { return 0 }
        typealias F = @convention(c) (AnyObject, Selector) -> Double
        return unsafeBitCast(m, to: F.self)(o, s)
    }

    static func setFloat(_ o: AnyObject, _ s: String, _ v: Float) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector, Float) -> Void
        unsafeBitCast(m, to: F.self)(o, s, v)
    }

    static func setFloatDouble(_ o: AnyObject, _ s: String, _ v: Float, _ d: Double) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector, Float, Double) -> Void
        unsafeBitCast(m, to: F.self)(o, s, v, d)
    }

    static func setDouble(_ o: AnyObject, _ s: String, _ v: Double) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector, Double) -> Void
        unsafeBitCast(m, to: F.self)(o, s, v)
    }

    static func setInt(_ o: AnyObject, _ s: String, _ v: Int) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector, Int) -> Void
        unsafeBitCast(m, to: F.self)(o, s, v)
    }

    static func setBool(_ o: AnyObject, _ s: String, _ v: Bool) {
        guard let m = msgSend, let s = sel(s) else { return }
        typealias F = @convention(c) (AnyObject, Selector, Int8) -> Void
        unsafeBitCast(m, to: F.self)(o, s, v ? 1 : 0)
    }

    static func nsString(_ texto: String) -> AnyObject? {
        guard let m = msgSend, let k = classe("NSString"), let s = sel("stringWithUTF8String:") else { return nil }
        typealias F = @convention(c) (AnyObject, Selector, UnsafePointer<CChar>) -> Unmanaged<AnyObject>?
        return texto.withCString { unsafeBitCast(m, to: F.self)(k, s, $0)?.takeUnretainedValue() }
    }

    static func nsURL(_ url: URL) -> AnyObject? {
        guard let m = msgSend, let k = classe("NSURL") else { return nil }
        typealias F = @convention(c) (AnyObject, Selector, AnyObject) -> Unmanaged<AnyObject>?
        if url.isFileURL {
            guard let s = sel("fileURLWithPath:"), let p = nsString(url.path) else { return nil }
            return unsafeBitCast(m, to: F.self)(k, s, p)?.takeUnretainedValue()
        }
        guard let s = sel("URLWithString:"), let t = nsString(url.absoluteString) else { return nil }
        return unsafeBitCast(m, to: F.self)(k, s, t)?.takeUnretainedValue()
    }

    static func nsData(_ dados: Data) -> AnyObject? {
        guard let m = msgSend, let k = classe("NSData"), let s = sel("dataWithBytes:length:") else { return nil }
        typealias F = @convention(c) (AnyObject, Selector, UnsafeRawPointer?, Int) -> Unmanaged<AnyObject>?
        return dados.withUnsafeBytes { unsafeBitCast(m, to: F.self)(k, s, $0.baseAddress, dados.count)?.takeUnretainedValue() }
    }

    /// [[AVAudioPlayer alloc] initWith...:error:], com posse
    static func tocador(_ fonte: _RKFonteAudio) -> AnyObject? {
        guard let m = msgSend, let k = classe("AVAudioPlayer"), let sAlloc = sel("alloc") else { return nil }
        typealias Alloc = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>?
        typealias Init = @convention(c) (AnyObject, Selector, AnyObject, UnsafeMutableRawPointer?) -> Unmanaged<AnyObject>?
        let arg: AnyObject?
        let seletor: String
        switch fonte {
        case .arquivo(let url):
            arg = nsURL(url)
            seletor = "initWithContentsOfURL:error:"
        case .dados(let d):
            arg = nsData(d)
            seletor = "initWithData:error:"
        }
        guard let arg, let sInit = sel(seletor), let bruto = unsafeBitCast(m, to: Alloc.self)(k, sAlloc)?.takeUnretainedValue() else { return nil }
        return unsafeBitCast(m, to: Init.self)(bruto, sInit, arg, nil)?.takeRetainedValue()
    }
}

internal enum _RKFonteAudio {
    case arquivo(URL)
    case dados(Data)
}

/// decibéis para volume linear (0 dB = 1)
internal func _rkLinear(_ db: Double) -> Float {
    guard db.isFinite else { return db < 0 ? 0 : 1 }
    return Float(pow(10, db / 20))
}

// MARK: - LoadRequest

@_hasMissingDesignatedInitializers
@available(macOS, introduced: 10.15, deprecated: 15.0)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public class LoadRequest<Output>: Combine.Publisher {
    public typealias Failure = Error

    internal let _resultado: Result<Output, any Error>

    internal init(_resultado: Result<Output, any Error>) { self._resultado = _resultado }

    /// o carregamento do mOS é síncrono: o pedido já nasce com o resultado
    public var result: Result<Output, any Error>? { _resultado }

    public func subscribe<S>(_ subscriber: S) where Output == S.Input, S: Subscriber, S.Failure == any Error {
        receive(subscriber: subscriber)
    }

    public func receive<S>(subscriber: S) where Output == S.Input, S: Subscriber, S.Failure == any Error {
        subscriber.receive(subscription: _RKInscricaoCarga(subscriber, _resultado))
    }
}

/// entrega o resultado do carregamento na primeira demanda e termina
internal final class _RKInscricaoCarga<Output, S: Subscriber>: Subscription, @unchecked Sendable where S.Input == Output, S.Failure == any Error {
    private var assinante: S?
    private let resultado: Result<Output, any Error>
    private let trava = _RKTrava()

    init(_ assinante: S, _ resultado: Result<Output, any Error>) {
        self.assinante = assinante
        self.resultado = resultado
    }

    func request(_ demand: Subscribers.Demand) {
        guard demand > 0, let a = trava.com({ () -> S? in
            defer { assinante = nil }
            return assinante
        }) else { return }
        switch resultado {
        case .success(let v):
            _ = a.receive(v)
            a.receive(completion: .finished)
        case .failure(let e):
            a.receive(completion: .failure(e))
        }
    }

    func cancel() { trava.com { assinante = nil } }
}

// MARK: - Audio

@available(macOS 15.0, *)
public enum Audio {}

@available(macOS 15.0, *)
extension Audio {
    public typealias Decibel = Double
}

@available(macOS 15.0, *)
extension Audio {
    public enum Directivity {
        case beam(focus: Double)
    }
}

@available(macOS 15.0, *)
extension Audio.Directivity: Equatable, Hashable, Codable {}

@available(macOS 15.0, *)
extension Audio {
    public enum DistanceAttenuation {
        case rolloff(factor: Double)
    }
}

@available(macOS 15.0, *)
extension Audio.DistanceAttenuation {
    public static let `default`: Audio.DistanceAttenuation = .rolloff(factor: 1)
}

@available(macOS 15.0, *)
extension Audio.DistanceAttenuation: Equatable, Hashable, Codable {}

/// as bandas de oitava dos coeficientes passados como lista
internal let _rkBandas: [Float] = [125, 250, 500, 1000, 2000, 4000]

internal func _rkPorBanda(_ coeficientes: [Float]) -> [Float: Float] {
    var d: [Float: Float] = [:]
    for (i, c) in coeficientes.prefix(_rkBandas.count).enumerated() { d[_rkBandas[i]] = Swift.min(1, Swift.max(0, c)) }
    return d
}

@available(macOS 27.0, *)
extension Audio {
    public struct Scattering: Hashable, Sendable {
        internal var _porFrequencia: [Float: Float]

        public init(_ coefficients: [Float]) { _porFrequencia = _rkPorBanda(coefficients) }

        public init(_ coefficientByFrequency: [Float: Float]) {
            _porFrequencia = coefficientByFrequency.mapValues { Swift.min(1, Swift.max(0, $0)) }
        }

        public static let `default`: Audio.Scattering = .uniform(0.1)

        public static func uniform(_ coefficient: Float) -> Audio.Scattering {
            Scattering(_rkBandas.map { _ in coefficient })
        }

        public func scaled(by frequencyDependentScalar: (Float) -> Float) -> Audio.Scattering {
            var r = self
            for (f, c) in _porFrequencia { r._porFrequencia[f] = Swift.min(1, Swift.max(0, c * frequencyDependentScalar(f))) }
            return r
        }
    }

    public struct Absorption: Hashable, Sendable {
        internal var _porFrequencia: [Float: Float]

        public init(_ coefficients: [Float]) { _porFrequencia = _rkPorBanda(coefficients) }

        public init(_ coefficientByFrequency: [Float: Float]) {
            _porFrequencia = coefficientByFrequency.mapValues { Swift.min(1, Swift.max(0, $0)) }
        }

        public static let `default`: Audio.Absorption = .uniform(0.1)

        public static func uniform(_ coefficient: Float) -> Audio.Absorption {
            Absorption(_rkBandas.map { _ in coefficient })
        }

        public func scaled(by frequencyDependentScalar: (Float) -> Float) -> Audio.Absorption {
            var r = self
            for (f, c) in _porFrequencia { r._porFrequencia[f] = Swift.min(1, Swift.max(0, c * frequencyDependentScalar(f))) }
            return r
        }
    }
}

@available(macOS 27.0, *)
extension Audio.Scattering: ExpressibleByDictionaryLiteral {
    public init(dictionaryLiteral elements: (Float, Float)...) {
        self.init(Dictionary(elements, uniquingKeysWith: { _, b in b }))
    }

    public typealias Key = Float
    public typealias Value = Float
}

@available(macOS 27.0, *)
extension Audio.Absorption: ExpressibleByDictionaryLiteral {
    public init(dictionaryLiteral elements: (Float, Float)...) {
        self.init(Dictionary(elements, uniquingKeysWith: { _, b in b }))
    }

    public typealias Key = Float
    public typealias Value = Float
}

@available(macOS 27.0, *)
extension Audio {
    /// um material acústico: absorção e espalhamento por banda (125 Hz a 4 kHz); os valores de catálogo são os
    /// coeficientes típicos das tabelas de acústica de salas
    public struct Material: Hashable, Sendable {
        public var name: String?
        internal var _absorcao: Audio.Absorption
        internal var _espalhamento: Audio.Scattering

        public init(name: String? = nil, absorption: Audio.Absorption, scattering: Audio.Scattering) {
            self.name = name
            _absorcao = absorption
            _espalhamento = scattering
        }

        public func absorption(_ data: Audio.Absorption) -> Audio.Material {
            var r = self
            r._absorcao = data
            return r
        }

        public func scattering(_ data: Audio.Scattering) -> Audio.Material {
            var r = self
            r._espalhamento = data
            return r
        }

        public func scalingAbsorption(by frequencyDependentScalar: (Float) -> Float) -> Audio.Material {
            absorption(_absorcao.scaled(by: frequencyDependentScalar))
        }

        public func scalingScattering(by frequencyDependentScalar: (Float) -> Float) -> Audio.Material {
            scattering(_espalhamento.scaled(by: frequencyDependentScalar))
        }

        internal static func _m(_ nome: String, _ a: [Float], _ s: Float) -> Audio.Material {
            Audio.Material(name: nome, absorption: Audio.Absorption(a), scattering: .uniform(s))
        }

        public static let `default`: Audio.Material = Audio.Material(name: "default", absorption: .default, scattering: .default)
        public static let concrete = _m("concrete", [0.01, 0.01, 0.02, 0.02, 0.02, 0.03], 0.10)
        public static let wood = _m("wood", [0.15, 0.11, 0.10, 0.07, 0.06, 0.07], 0.10)
        public static let glass = _m("glass", [0.18, 0.06, 0.04, 0.03, 0.02, 0.02], 0.05)
        public static let metal = _m("metal", [0.01, 0.01, 0.01, 0.01, 0.02, 0.02], 0.05)
        public static let dryWall = _m("dryWall", [0.29, 0.10, 0.05, 0.04, 0.07, 0.09], 0.10)
        public static let plaster = _m("plaster", [0.01, 0.02, 0.02, 0.03, 0.04, 0.05], 0.10)
        public static let brick = _m("brick", [0.03, 0.03, 0.03, 0.04, 0.05, 0.07], 0.20)
        public static let tile = _m("tile", [0.01, 0.01, 0.01, 0.02, 0.02, 0.02], 0.05)
        public static let curtain = _m("curtain", [0.07, 0.31, 0.49, 0.75, 0.70, 0.60], 0.30)
        public static let parquet = _m("parquet", [0.04, 0.04, 0.07, 0.06, 0.06, 0.07], 0.10)
        public static let carpet = _m("carpet", [0.02, 0.06, 0.14, 0.37, 0.60, 0.65], 0.20)
        public static let seatingHard = _m("seatingHard", [0.10, 0.15, 0.20, 0.25, 0.30, 0.30], 0.50)
        public static let seatingUpholstered = _m("seatingUpholstered", [0.44, 0.60, 0.77, 0.89, 0.82, 0.70], 0.50)
        public static let mattress = _m("mattress", [0.30, 0.50, 0.70, 0.80, 0.80, 0.75], 0.30)
        public static let marble = _m("marble", [0.01, 0.01, 0.01, 0.01, 0.02, 0.02], 0.05)
        public static let soil = _m("soil", [0.15, 0.25, 0.40, 0.55, 0.60, 0.60], 0.40)
        public static let sand = _m("sand", [0.15, 0.35, 0.40, 0.50, 0.55, 0.80], 0.40)
        public static let water = _m("water", [0.01, 0.01, 0.01, 0.015, 0.02, 0.03], 0.05)
        public static let trees = _m("trees", [0.03, 0.06, 0.11, 0.17, 0.27, 0.31], 0.70)
        public static let gravel = _m("gravel", [0.25, 0.60, 0.65, 0.70, 0.75, 0.80], 0.60)
        public static let ice = _m("ice", [0.01, 0.01, 0.01, 0.02, 0.02, 0.03], 0.05)
        public static let snow = _m("snow", [0.45, 0.75, 0.90, 0.95, 0.95, 0.95], 0.40)
    }
}

// MARK: - AudioResource

@_hasMissingDesignatedInitializers
@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@preconcurrency @MainActor public class AudioResource: Resource {
    internal var _modo: AudioResource.InputMode = .spatial

    internal init() {}

    public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    @available(macOS, introduced: 10.15, deprecated: 15.0, message: "Use the ChannelAudioComponent, AmbientAudioComponent, or SpatialAudioComponent instead.")
    public var inputMode: AudioResource.InputMode {
        get { _modo }
        set { _modo = newValue }
    }

    /// a fonte do som; o recurso base não tem arquivo
    internal var _rkFonte: _RKFonteAudio? { nil }
    internal var _rkRepetir: Bool { false }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioResource {
    @available(macOS, introduced: 10.15, deprecated: 13.3, message: "Use the ChannelAudioComponent, AmbientAudioComponent, or SpatialAudioComponent instead.")
    public enum InputMode {
        case nonSpatial
        case spatial
        case ambient
    }
}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 13.3, message: "Use the ChannelAudioComponent, AmbientAudioComponent, or SpatialAudioComponent instead.")
extension AudioResource.InputMode: Equatable {}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 13.3, message: "Use the ChannelAudioComponent, AmbientAudioComponent, or SpatialAudioComponent instead.")
extension AudioResource.InputMode: Hashable {}

@available(macOS 15.0, *)
extension AudioResource: Equatable {
    nonisolated public static func == (lhs: AudioResource, rhs: AudioResource) -> Bool { lhs === rhs }
}

@available(macOS 15.0, *)
extension AudioResource {
    public struct Normalization {
        internal let _dinamica: Bool

        public static let dynamic = Normalization(_dinamica: true)
    }
}

@available(macOS 15.0, *)
extension AudioResource.Normalization: Equatable, Hashable, Sendable {}

@available(macOS 15.0, *)
extension AudioResource {
    public struct Calibration {
        internal let _absoluta: Bool
        internal let _dBSPL: Audio.Decibel

        public static func relative(dBSPL: Audio.Decibel) -> AudioResource.Calibration { Calibration(_absoluta: false, _dBSPL: dBSPL) }

        public static func absolute(dBSPL: Audio.Decibel) -> AudioResource.Calibration { Calibration(_absoluta: true, _dBSPL: dBSPL) }
    }
}

@available(macOS 15.0, *)
extension AudioResource.Calibration: Equatable, Hashable, Sendable {}

// MARK: - AudioFileResource

@_inheritsConvenienceInitializers @_hasMissingDesignatedInitializers
@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class AudioFileResource: AudioResource {
    final public let name: String
    @available(macOS 15.0, *)
    final public let configuration: AudioFileResource.Configuration

    internal let _fonte: _RKFonteAudio
    internal var _estrategia: AudioFileResource.LoadingStrategy
    internal var _repetir: Bool
    internal var _segundos: TimeInterval = 0

    internal init(_nome: String, _fonte: _RKFonteAudio, _configuracao: AudioFileResource.Configuration) {
        name = _nome
        self._fonte = _fonte
        configuration = _configuracao
        _estrategia = _configuracao.loadingStrategy
        _repetir = _configuracao.shouldLoop
        super.init()
        // lê a duração abrindo o arquivo uma vez; sem decodificador para o formato a duração fica zero
        if let p = _RKObjC.tocador(_fonte) { _segundos = _RKObjC.double(p, "duration") }
    }

    @available(macOS, introduced: 10.15, deprecated: 15.0, message: "Use configuration.loadingStrategy instead.")
    public var loadingStrategy: AudioFileResource.LoadingStrategy {
        get { _estrategia }
        set { _estrategia = newValue }
    }

    @available(macOS, introduced: 10.15, deprecated: 15.0, message: "Use configuration.shouldLoop instead.")
    public var shouldLoop: Bool {
        get { _repetir }
        set { _repetir = newValue }
    }

    override internal var _rkFonte: _RKFonteAudio? { _fonte }
    override internal var _rkRepetir: Bool { _repetir }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioFileResource {
    public enum LoadingStrategy {
        case stream
        case preload
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioFileResource.LoadingStrategy: Hashable {}

@available(macOS 12.0, *)
extension AudioFileResource.LoadingStrategy: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        let texto = try c.decode(String.self)
        guard let v = AudioFileResource.LoadingStrategy(rawValue: texto) else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "LoadingStrategy desconhecida: \(texto)")
        }
        self = v
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }
}

@available(macOS 15.0, *)
extension AudioFileResource.LoadingStrategy: Sendable {}

@available(macOS 15.0, *)
extension AudioFileResource.LoadingStrategy: RawRepresentable {
    public var rawValue: String {
        switch self {
        case .stream: return "stream"
        case .preload: return "preload"
        }
    }

    public init?(rawValue: String) {
        switch rawValue {
        case "stream": self = .stream
        case "preload": self = .preload
        default: return nil
        }
    }

    public typealias RawValue = String
}

@available(macOS 15.0, *)
extension AudioFileResource {
    public struct Configuration {
        public var loadingStrategy: AudioFileResource.LoadingStrategy
        public var shouldLoop: Bool
        public var shouldRandomizeStartTime: Bool
        public var normalization: AudioResource.Normalization?
        public var calibration: AudioResource.Calibration?
        public var mixGroupName: String?

        public init(loadingStrategy: AudioFileResource.LoadingStrategy = .preload, shouldLoop: Bool = false, shouldRandomizeStartTime: Bool = false, normalization: AudioResource.Normalization? = nil, calibration: AudioResource.Calibration? = nil, mixGroupName: String? = nil) {
            self.loadingStrategy = loadingStrategy
            self.shouldLoop = shouldLoop
            self.shouldRandomizeStartTime = shouldRandomizeStartTime
            self.normalization = normalization
            self.calibration = calibration
            self.mixGroupName = mixGroupName
        }
    }
}

@available(macOS 15.0, *)
extension AudioFileResource.Configuration: Equatable, Hashable, Sendable {}

@available(macOS 15.0, *)
extension AudioFileResource: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }

    nonisolated public var hashValue: Int { ObjectIdentifier(self).hashValue }
}

@available(macOS 10.15, *)
extension AudioFileResource {
    @available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "duration")
    public var __duration: TimeInterval { _segundos }

    @available(macOS 15.0, *)
    public var duration: Duration { .nanoseconds(Int64((_segundos * 1_000_000_000).rounded())) }

    nonisolated public static func == (lhs: AudioFileResource, rhs: AudioFileResource) -> Bool { lhs === rhs }
}

/// acha um recurso de áudio no pacote: o nome pode trazer a extensão ou não
internal func _rkURLDoRecurso(_ nome: String, _ pacote: Bundle?) throws -> URL {
    let b = pacote ?? Bundle.main
    guard let rp = b.resourcePath, let c = rp.utf8String else {
        throw _RKErro("AudioFileResource: o pacote não tem pasta de recursos")
    }
    let base = String(cString: c)
    for ext in ["", ".wav", ".m4a", ".mp3", ".aac", ".caf", ".aif", ".aiff", ".flac"] {
        let caminho = base + "/" + nome + ext
        if _rkExiste(caminho) { return URL(fileURLWithPath: caminho) }
    }
    throw _RKErro("AudioFileResource: recurso '\(nome)' não encontrado no pacote")
}

internal func _rkExiste(_ caminho: String) -> Bool { access(caminho, F_OK) == 0 }

internal func _rkConfiguracao(_ estrategia: AudioFileResource.LoadingStrategy, _ repetir: Bool) -> AudioFileResource.Configuration {
    AudioFileResource.Configuration(loadingStrategy: estrategia, shouldLoop: repetir)
}

@available(macOS 15.0, *)
extension AudioFileResource {
    convenience public init(named name: String, in bundle: Bundle? = nil, configuration: AudioFileResource.Configuration = .init()) async throws {
        let url = try _rkURLDoRecurso(name, bundle)
        self.init(_nome: name, _fonte: .arquivo(url), _configuracao: configuration)
    }

    /// os recursos dentro de cenas .reality/.usd exigem o leitor de cenas, que o mOS não tem
    convenience public init(named name: String, from scene: String, in bundle: Bundle? = nil) async throws {
        throw _RKErro("AudioFileResource: não há leitor de cenas para tirar '\(name)' de '\(scene)'")
    }

    convenience public init(contentsOf url: URL, withName resourceName: String? = nil, configuration: AudioFileResource.Configuration = .init()) async throws {
        guard !url.isFileURL || _rkExiste(url.path) else {
            throw _RKErro("AudioFileResource: arquivo '\(url.path)' não existe")
        }
        self.init(_nome: resourceName ?? url.lastPathComponent, _fonte: .arquivo(url), _configuracao: configuration)
    }

    @available(macOS 27.0, *)
    convenience public init(from data: Data, configuration: AudioFileResource.Configuration = .init()) async throws {
        guard !data.isEmpty else { throw _RKErro("AudioFileResource: dados de áudio vazios") }
        self.init(_nome: "", _fonte: .dados(data), _configuracao: configuration)
    }
}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "AudioFileResource.load(named:in:configuration:)")
extension AudioFileResource {
    @_disfavoredOverload public static func load(named name: String, in bundle: Bundle? = nil, inputMode: AudioResource.InputMode = .spatial, loadingStrategy: AudioFileResource.LoadingStrategy = .preload, shouldLoop: Bool = false) throws -> AudioFileResource {
        let r = AudioFileResource(_nome: name, _fonte: .arquivo(try _rkURLDoRecurso(name, bundle)), _configuracao: _rkConfiguracao(loadingStrategy, shouldLoop))
        r._modo = inputMode
        return r
    }
}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "AudioFileResource.load(contentsOf:withName:configuration:)")
extension AudioFileResource {
    @_disfavoredOverload public static func load(contentsOf url: URL, withName resourceName: String? = nil, inputMode: AudioResource.InputMode = .spatial, loadingStrategy: AudioFileResource.LoadingStrategy = .preload, shouldLoop: Bool = false) throws -> AudioFileResource {
        guard !url.isFileURL || _rkExiste(url.path) else {
            throw _RKErro("AudioFileResource: arquivo '\(url.path)' não existe")
        }
        let r = AudioFileResource(_nome: resourceName ?? url.lastPathComponent, _fonte: .arquivo(url), _configuracao: _rkConfiguracao(loadingStrategy, shouldLoop))
        r._modo = inputMode
        return r
    }
}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "AudioFileResource.init(named:in:configuration:)")
extension AudioFileResource {
    @_disfavoredOverload public static func loadAsync(named name: String, in bundle: Bundle? = nil, inputMode: AudioResource.InputMode = .spatial, loadingStrategy: AudioFileResource.LoadingStrategy = .preload, shouldLoop: Bool = false) -> LoadRequest<AudioFileResource> {
        LoadRequest(_resultado: Result { try load(named: name, in: bundle, inputMode: inputMode, loadingStrategy: loadingStrategy, shouldLoop: shouldLoop) })
    }
}

@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "AudioFileResource.init(contentsOf:withName:configuration:)")
extension AudioFileResource {
    @_disfavoredOverload public static func loadAsync(contentsOf url: URL, withName resourceName: String? = nil, inputMode: AudioResource.InputMode = .spatial, loadingStrategy: AudioFileResource.LoadingStrategy = .preload, shouldLoop: Bool = false) -> LoadRequest<AudioFileResource> {
        LoadRequest(_resultado: Result { try load(contentsOf: url, withName: resourceName, inputMode: inputMode, loadingStrategy: loadingStrategy, shouldLoop: shouldLoop) })
    }
}

@available(macOS 15.0, *)
extension AudioFileResource {
    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead.")
    public static func load(contentsOf url: URL, withName name: String? = nil, configuration: AudioFileResource.Configuration = .init()) throws -> AudioFileResource {
        guard !url.isFileURL || _rkExiste(url.path) else {
            throw _RKErro("AudioFileResource: arquivo '\(url.path)' não existe")
        }
        return AudioFileResource(_nome: name ?? url.lastPathComponent, _fonte: .arquivo(url), _configuracao: configuration)
    }

    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead.")
    public static func load(named name: String, in bundle: Bundle? = nil, configuration: AudioFileResource.Configuration = .init()) throws -> AudioFileResource {
        AudioFileResource(_nome: name, _fonte: .arquivo(try _rkURLDoRecurso(name, bundle)), _configuracao: configuration)
    }

    @available(*, noasync, message: "Synchronous loading APIs block the main actor and should not be used in async contexts.  Use init(...) async instead.")
    public static func load(named name: String, from scene: String, in bundle: Bundle? = nil) throws -> AudioFileResource {
        throw _RKErro("AudioFileResource: não há leitor de cenas para tirar '\(name)' de '\(scene)'")
    }
}

// MARK: - Componentes de áudio

@available(macOS 15.0, *)
public struct SpatialAudioComponent {
    public var gain: Audio.Decibel
    public var directLevel: Audio.Decibel
    public var reverbLevel: Audio.Decibel
    public var directivity: Audio.Directivity
    internal var _atenuacao: Audio.DistanceAttenuation = .default

    public init(gain: Audio.Decibel = .zero, directLevel: Audio.Decibel = .zero, reverbLevel: Audio.Decibel = .zero, directivity: Audio.Directivity = .beam(focus: .zero)) {
        self.gain = gain
        self.directLevel = directLevel
        self.reverbLevel = reverbLevel
        self.directivity = directivity
    }
}

@available(macOS 15.0, *)
extension SpatialAudioComponent: Component {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> SpatialAudioComponent { _rkLerComponente(coreComponent, SpatialAudioComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SpatialAudioComponent.self) }
}

@available(macOS 15.0, *)
extension SpatialAudioComponent: Equatable, Hashable, Codable {}

@available(macOS 15.0, *)
extension SpatialAudioComponent {
    public init(gain: Audio.Decibel = .zero, directLevel: Audio.Decibel = .zero, reverbLevel: Audio.Decibel = .zero, directivity: Audio.Directivity = .beam(focus: .zero), distanceAttenuation: Audio.DistanceAttenuation) {
        self.init(gain: gain, directLevel: directLevel, reverbLevel: reverbLevel, directivity: directivity)
        _atenuacao = distanceAttenuation
    }

    public var distanceAttenuation: Audio.DistanceAttenuation {
        get { _atenuacao }
        set { _atenuacao = newValue }
    }
}

@available(macOS 15.0, *)
public struct ChannelAudioComponent {
    public var gain: Audio.Decibel

    public init(gain: Audio.Decibel = .zero) { self.gain = gain }
}

@available(macOS 15.0, *)
extension ChannelAudioComponent: Component {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> ChannelAudioComponent { _rkLerComponente(coreComponent, ChannelAudioComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: ChannelAudioComponent.self) }
}

@available(macOS 15.0, *)
extension ChannelAudioComponent: Equatable, Hashable, Codable {}

@available(macOS 15.0, *)
public struct AmbientAudioComponent {
    public var gain: Audio.Decibel

    public init(gain: Audio.Decibel = .zero) { self.gain = gain }
}

@available(macOS 15.0, *)
extension AmbientAudioComponent: Component {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> AmbientAudioComponent { _rkLerComponente(coreComponent, AmbientAudioComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AmbientAudioComponent.self) }
}

@available(macOS 15.0, *)
extension AmbientAudioComponent: Equatable, Hashable, Codable {}

@available(macOS 15.0, *)
public struct AudioLibraryComponent: Component, ExpressibleByDictionaryLiteral {
    public var resources: [String: AudioResource]

    public init(resources: [String: AudioResource] = [:]) { self.resources = resources }

    public init(dictionaryLiteral elements: (String, AudioResource)...) {
        resources = Dictionary(elements, uniquingKeysWith: { _, b in b })
    }

    public typealias Key = String
    public typealias Value = AudioResource
}

extension AudioLibraryComponent {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> AudioLibraryComponent { _rkLerComponente(coreComponent, AudioLibraryComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AudioLibraryComponent.self) }
}

@available(macOS 15.0, *)
extension Entity {
    public var spatialAudio: SpatialAudioComponent? {
        get { _rkLer(SpatialAudioComponent.self) }
        set { _rkGravar(SpatialAudioComponent.self, newValue) }
    }

    public var channelAudio: ChannelAudioComponent? {
        get { _rkLer(ChannelAudioComponent.self) }
        set { _rkGravar(ChannelAudioComponent.self, newValue) }
    }

    public var ambientAudio: AmbientAudioComponent? {
        get { _rkLer(AmbientAudioComponent.self) }
        set { _rkGravar(AmbientAudioComponent.self, newValue) }
    }
}

// MARK: - AudioPlaybackController

/// as reproduções de som de cada entidade
@MainActor internal var _rkSons: [UInt64: [AudioPlaybackController]] = [:]

@_hasMissingDesignatedInitializers
@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@preconcurrency @MainActor public class AudioPlaybackController {
    nonisolated internal let _rkID: UInt64
    internal var _tocador: AnyObject?
    internal var _tocando = false
    internal var _iniciado = false
    internal var _ganho: Double = 0
    internal var _velocidade: Double = 1
    internal var _reverb: Double = 0
    internal var _passo: UInt64?
    internal var _inicioSemTocador: TimeInterval = 0

    public internal(set) weak var entity: Entity?

    final public let resource: AudioResource

    public var completionHandler: (() -> Void)?

    internal init(_recurso: AudioResource, entidade: Entity) {
        _rkID = _rkNovoID()
        resource = _recurso
        entity = entidade
        if let fonte = _recurso._rkFonte, let p = _RKObjC.tocador(fonte) {
            _tocador = p
            _RKObjC.setInt(p, "setNumberOfLoops:", _recurso._rkRepetir ? -1 : 0)
            _RKObjC.setBool(p, "setEnableRate:", true)
            _ = _RKObjC.bool(p, "prepareToPlay")
        }
    }

    // MARK: internos

    /// o ganho total em dB: o do controlador mais o do componente de áudio da entidade e, com ouvinte, a atenuação
    internal func _rkGanhoTotal() -> Double {
        var db = _ganho
        db += _rkGanhoGrupoMixagem(self)
        guard let e = entity else { return db }
        if let s = e.spatialAudio {
            db += s.gain + s.directLevel
            if let ouvinte = e.scene?.__audioListener {
                let d = Double(simd_distance(e.position(relativeTo: nil), ouvinte.position(relativeTo: nil)))
                if case .rolloff(let fator) = s.distanceAttenuation, d > 1 { db -= 20 * log10(d) * fator }
            }
        } else if let c = e.channelAudio {
            db += c.gain
        } else if let a = e.ambientAudio {
            db += a.gain
        }
        return db
    }

    internal func _rkAplicarVolume() {
        guard let p = _tocador else { return }
        _RKObjC.setFloat(p, "setVolume:", Swift.min(1, _rkLinear(_rkGanhoTotal())))
        if let g = _rkGrupoMixagem(self) { _RKObjC.setFloat(p, "setRate:", Float(_velocidade * Swift.max(0, g.speed))) }
    }

    internal func _rkLigar() {
        guard _passo == nil else { return }
        _passo = _RKMotor.compartilhado.adicionar { [weak self] _ in
            guard let self else { return false }
            return self._rkQuadro()
        }
    }

    /// um quadro: segue a posição para a atenuação e percebe o fim do som
    internal func _rkQuadro() -> Bool {
        guard _tocando else {
            _passo = nil
            return false
        }
        guard entity != nil else {
            stop()
            _passo = nil
            return false
        }
        let terminou: Bool
        if let p = _tocador {
            _rkAplicarVolume()
            terminou = !_RKObjC.bool(p, "isPlaying")
        } else {
            // sem tocador para o formato o som não tem duração conhecida: termina no quadro seguinte
            terminou = true
        }
        guard terminou else { return true }
        _tocando = false
        _passo = nil
        if let e = entity { _rkSons[e._rkID]?.removeAll { $0 === self } }
        completionHandler?()
        _rkEmitir(AudioEvents.PlaybackCompleted(playbackController: self), entidade: entity)
        return false
    }
}

extension AudioPlaybackController {
    @available(macOS, introduced: 10.15, deprecated: 15.0, renamed: "Audio.Decibel")
    public typealias Decibel = Double
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioPlaybackController {
    public var speed: Double {
        get { _velocidade }
        set {
            _velocidade = Swift.max(0, newValue)
            if let p = _tocador { _RKObjC.setFloat(p, "setRate:", Float(_velocidade)) }
        }
    }

    public var gain: AudioPlaybackController.Decibel {
        get { _ganho }
        set {
            _ganho = newValue
            _rkAplicarVolume()
        }
    }

    public func fade(to newValue: AudioPlaybackController.Decibel, duration: TimeInterval) {
        _ganho = newValue
        guard let p = _tocador else { return }
        let alvo = Swift.min(1, _rkLinear(_rkGanhoTotal()))
        if duration > 0 { _RKObjC.setFloatDouble(p, "setVolume:fadeDuration:", alvo, duration) }
        else { _RKObjC.setFloat(p, "setVolume:", alvo) }
    }

    @available(macOS, introduced: 10.15, deprecated: 15.0, message: "Use SpatialAudioComponent.reverbLevel instead.")
    public var reverbSendLevel: AudioPlaybackController.Decibel {
        get { _reverb }
        set { _reverb = newValue }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioPlaybackController {
    public var isPlaying: Bool { _tocando }

    public func play() {
        guard !_tocando else { return }
        _tocando = true
        _iniciado = true
        if let p = _tocador {
            _rkAplicarVolume()
            _RKObjC.setFloat(p, "setRate:", Float(_velocidade))
            _ = _RKObjC.bool(p, "play")
        }
        if let e = entity, !(_rkSons[e._rkID] ?? []).contains(where: { $0 === self }) { _rkSons[e._rkID, default: []].append(self) }
        _rkLigar()
    }

    public func pause() {
        guard _tocando else { return }
        _tocando = false
        if let p = _tocador { _RKObjC.void(p, "pause") }
    }

    /// parar volta ao início; o handler de conclusão não é chamado
    public func stop() {
        _tocando = false
        if let p = _tocador {
            _RKObjC.void(p, "stop")
            _RKObjC.setDouble(p, "setCurrentTime:", 0)
        }
        if let e = entity { _rkSons[e._rkID]?.removeAll { $0 === self } }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioPlaybackController {
    public var __playbackPosition: TimeInterval {
        get { _tocador.map { _RKObjC.double($0, "currentTime") } ?? 0 }
        set { if let p = _tocador { _RKObjC.setDouble(p, "setCurrentTime:", Swift.max(0, newValue)) } }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioPlaybackController: Identifiable {
    public var id: UInt64 { _rkID }

    public typealias ID = UInt64
}

@available(macOS 15.0, *)
extension AudioPlaybackController {
    public func seek(to time: Duration) {
        let c = time.components
        __playbackPosition = Double(c.seconds) + Double(c.attoseconds) / 1e18
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension AudioPlaybackController: Sendable {}

// MARK: - Entity: tocar som

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    @discardableResult
    public func playAudio(_ resource: AudioResource) -> AudioPlaybackController {
        let c = prepareAudio(resource)
        c.play()
        return c
    }

    public func prepareAudio(_ resource: AudioResource) -> AudioPlaybackController {
        AudioPlaybackController(_recurso: resource, entidade: self)
    }

    public func stopAllAudio() {
        for c in _rkSons[_rkID] ?? [] { c.stop() }
        _rkSons[_rkID] = nil
    }
}
