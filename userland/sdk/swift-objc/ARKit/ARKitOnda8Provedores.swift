// mOS — ARKit: os provedores de dados (assinaturas do .swiftinterface do SDK). Nenhum é suportado no mOS (não há os
// sensores de rastreamento): isSupported é false, o ARKitSession.run os deixa em .stopped, as sequências terminam
// vazias e as consultas pontuais (âncora do aparelho, últimas âncoras) respondem nil/vazio, como num provedor parado.
// As operações que pedem o provedor rodando (adicionar âncoras do mundo ou de região de câmera) lançam o erro
// documentado de cada provedor.
import Foundation
import simd

// ---------------------------------------------------------------- WorldTrackingProvider

final public class WorldTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<WorldAnchor>>

    public struct Error: LocalizedError, CustomStringConvertible, @unchecked Sendable {
        public let anchor: WorldAnchor?
        internal let _code: Code
        internal init(anchor: WorldAnchor?, code: Code) { self.anchor = anchor; self._code = code }

        public enum Code: CustomStringConvertible {
            case addWorldAnchorFailed
            case worldAnchorLimitReached
            case removeWorldAnchorFailed
            public var description: String {
                switch self {
                case .addWorldAnchorFailed: return "addWorldAnchorFailed"
                case .worldAnchorLimitReached: return "worldAnchorLimitReached"
                case .removeWorldAnchorFailed: return "removeWorldAnchorFailed"
                }
            }
        }
        public var failureReason: String? {
            switch _code {
            case .addWorldAnchorFailed: return "The world tracking provider is not running."
            case .worldAnchorLimitReached: return "The maximum number of world anchors has been reached."
            case .removeWorldAnchorFailed: return "The world anchor could not be found."
            }
        }
        public var recoverySuggestion: String? {
            switch _code {
            case .addWorldAnchorFailed: return "Run the provider in an ARKitSession before adding anchors."
            case .worldAnchorLimitReached: return "Remove world anchors that are no longer needed."
            case .removeWorldAnchorFailed: return "Make sure the anchor was added to this provider."
            }
        }
        public var errorDescription: String? {
            switch _code {
            case .addWorldAnchorFailed: return "Failed to add the world anchor."
            case .worldAnchorLimitReached: return "World anchor limit reached."
            case .removeWorldAnchorFailed: return "Failed to remove the world anchor."
            }
        }
        public var code: WorldTrackingProvider.Error.Code { _code }
        public var description: String { "WorldTrackingProvider.Error(code: \(_code))" }
    }

    public init() { _ancoras = _nucleo.distribuidor() }

    final public var state: DataProviderState { _nucleo.estado }

    /// as âncoras do mundo só existem enquanto o provedor roda e localiza o aparelho
    final public func addAnchor(_ worldAnchor: WorldAnchor) async throws {
        throw Error(anchor: worldAnchor, code: .addWorldAnchorFailed)
    }
    final public func removeAnchor(_ worldAnchor: WorldAnchor) async throws {
        throw Error(anchor: worldAnchor, code: .removeWorldAnchorFailed)
    }
    final public func removeAnchor(forID id: UUID) async throws {
        throw Error(anchor: nil, code: .removeWorldAnchorFailed)
    }
    final public func removeAllAnchors() async throws {
        guard _nucleo.estado == .running else { throw Error(anchor: nil, code: .removeWorldAnchorFailed) }
    }
    /// nil enquanto o provedor não roda (o caso de sempre no mOS)
    final public var allAnchors: [WorldAnchor]? {
        get async { _nucleo.estado == .running ? [] : nil }
    }
    final public func queryDeviceAnchor(atTimestamp timestamp: TimeInterval) -> DeviceAnchor? {
        guard _nucleo.estado == .running else { return nil }
        return DeviceAnchor(originFromAnchorTransform: _arIdentidade, trackingState: .untracked, timestamp: timestamp)
    }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [] }
    final public var anchorUpdates: AnchorUpdateSequence<WorldAnchor> { _nucleo.sequencia(_ancoras) }
    final public var description: String { _arDescricao("WorldTrackingProvider", state) }
}

// ---------------------------------------------------------------- HandTrackingProvider

final public class HandTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<HandAnchor>>

    final public var latestAnchors: (leftHand: HandAnchor?, rightHand: HandAnchor?) { (nil, nil) }
    final public var state: DataProviderState { _nucleo.estado }
    public init() { _ancoras = _nucleo.distribuidor() }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.handTracking] }
    final public var anchorUpdates: AnchorUpdateSequence<HandAnchor> { _nucleo.sequencia(_ancoras) }
    /// a predição de mão precisa do histórico do rastreamento: sem ele, nenhuma
    final public func handAnchors(at timestamp: TimeInterval) -> (leftHand: HandAnchor?, rightHand: HandAnchor?) {
        latestAnchors
    }
    final public var description: String { _arDescricao("HandTrackingProvider", state) }
}

// ---------------------------------------------------------------- PlaneDetectionProvider

final public class PlaneDetectionProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<PlaneAnchor>>
    internal let _alinhamentos: [PlaneAnchor.Alignment]

    final public var alignments: [PlaneAnchor.Alignment] { _alinhamentos }
    final public var state: DataProviderState { _nucleo.estado }
    public init(alignments: [PlaneAnchor.Alignment] = [.horizontal, .vertical]) {
        _alinhamentos = alignments
        _ancoras = _nucleo.distribuidor()
    }
    final public var allAnchors: [PlaneAnchor] { [] }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var anchorUpdates: AnchorUpdateSequence<PlaneAnchor> { _nucleo.sequencia(_ancoras) }
    final public var description: String { _arDescricao("PlaneDetectionProvider(alignments: \(_alinhamentos))", state) }
}

// ---------------------------------------------------------------- SceneReconstructionProvider

final public class SceneReconstructionProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    public enum Mode: CustomStringConvertible, Sendable {
        case classification
        public var description: String { "classification" }
    }
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<MeshAnchor>>

    final public let modes: [SceneReconstructionProvider.Mode]
    final public var state: DataProviderState { _nucleo.estado }
    public init(modes: [SceneReconstructionProvider.Mode] = []) {
        self.modes = modes
        _ancoras = _nucleo.distribuidor()
    }
    final public var allAnchors: [MeshAnchor] { [] }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var anchorUpdates: AnchorUpdateSequence<MeshAnchor> { _nucleo.sequencia(_ancoras) }
    final public var description: String { _arDescricao("SceneReconstructionProvider(modes: \(modes))", state) }
}

// ---------------------------------------------------------------- ImageTrackingProvider

final public class ImageTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<ImageAnchor>>
    internal let _imagens: [ReferenceImage]

    final public var state: DataProviderState { _nucleo.estado }
    public init(referenceImages: [ReferenceImage]) {
        _imagens = referenceImages
        _ancoras = _nucleo.distribuidor()
    }
    final public var allAnchors: [ImageAnchor] { [] }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var anchorUpdates: AnchorUpdateSequence<ImageAnchor> { _nucleo.sequencia(_ancoras) }
    final public var description: String { _arDescricao("ImageTrackingProvider(referenceImages: \(_imagens.count))", state) }
}

// ---------------------------------------------------------------- ObjectTrackingProvider

final public class ObjectTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    public struct Error: LocalizedError, CustomStringConvertible, @unchecked Sendable {
        public let url: URL?
        public let name: String?
        public let bundle: Bundle?
        internal let _code: Code
        internal init(url: URL?, name: String?, bundle: Bundle?, code: Code) {
            self.url = url; self.name = name; self.bundle = bundle; self._code = code
        }
        public enum Code: CustomStringConvertible {
            case referenceObjectLoadingFailed
            public var description: String { "referenceObjectLoadingFailed" }
        }
        public var code: ObjectTrackingProvider.Error.Code { _code }
        public var failureReason: String? {
            if let u = url { return "The reference object at \(u.path) could not be loaded." }
            if let n = name { return "The reference object named \(n) could not be found." }
            return "The reference object could not be loaded."
        }
        public var recoverySuggestion: String? { "Make sure the file is a .referenceobject created with Create ML." }
        public var errorDescription: String? { "Failed to load the reference object." }
        public var description: String {
            "ObjectTrackingProvider.Error(code: \(_code), url: \(url?.path ?? "nil"), name: \(name ?? "nil"))"
        }
    }

    public struct TrackingConfiguration: CustomStringConvertible {
        public var maximumTrackableInstances: Int
        public var maximumInstancesPerReferenceObject: Int
        public var detectionRate: Float
        public var stationaryObjectTrackingRate: Float
        public var movingObjectTrackingRate: Float
        public var description: String {
            "TrackingConfiguration(maximumTrackableInstances: \(maximumTrackableInstances), maximumInstancesPerReferenceObject: \(maximumInstancesPerReferenceObject), detectionRate: \(detectionRate), stationaryObjectTrackingRate: \(stationaryObjectTrackingRate), movingObjectTrackingRate: \(movingObjectTrackingRate))"
        }
        /// os valores padrão do visionOS: 10 instâncias, 1 por objeto, detecção a 2 Hz, rastreamento a 5 Hz
        public init() {
            maximumTrackableInstances = 10
            maximumInstancesPerReferenceObject = 1
            detectionRate = 2
            stationaryObjectTrackingRate = 5
            movingObjectTrackingRate = 5
        }
    }

    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<ObjectAnchor>>
    internal let _objetos: [ReferenceObject]
    internal let _config: TrackingConfiguration

    public init(referenceObjects: [ReferenceObject], trackingConfiguration: ObjectTrackingProvider.TrackingConfiguration? = nil) {
        _objetos = referenceObjects
        _config = trackingConfiguration ?? TrackingConfiguration()
        _ancoras = _nucleo.distribuidor()
    }
    final public var trackingConfiguration: ObjectTrackingProvider.TrackingConfiguration { _config }
    final public var anchorUpdates: AnchorUpdateSequence<ObjectAnchor> { _nucleo.sequencia(_ancoras) }
    final public var state: DataProviderState { _nucleo.estado }
    final public var allAnchors: [ObjectAnchor] { [] }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var description: String { _arDescricao("ObjectTrackingProvider(referenceObjects: \(_objetos.count))", state) }
}

// ---------------------------------------------------------------- RoomTrackingProvider

final public class RoomTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<RoomAnchor>>
    final public var state: DataProviderState { _nucleo.estado }
    public init() { _ancoras = _nucleo.distribuidor() }
    final public var allAnchors: [RoomAnchor] { [] }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var anchorUpdates: AnchorUpdateSequence<RoomAnchor> { _nucleo.sequencia(_ancoras) }
    final public var currentRoomAnchor: RoomAnchor? { allAnchors.first { $0.isCurrentRoom } }
    final public var description: String { _arDescricao("RoomTrackingProvider", state) }
}

// ---------------------------------------------------------------- BarcodeDetectionProvider

final public class BarcodeDetectionProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<BarcodeAnchor>>
    internal let _simbologias: [BarcodeAnchor.Symbology]
    public init(symbologies: [BarcodeAnchor.Symbology]) {
        _simbologias = symbologies
        _ancoras = _nucleo.distribuidor()
    }
    final public var anchorUpdates: AnchorUpdateSequence<BarcodeAnchor> { _nucleo.sequencia(_ancoras) }
    final public var state: DataProviderState { _nucleo.estado }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var description: String { _arDescricao("BarcodeDetectionProvider(symbologies: \(_simbologias))", state) }
}

// ---------------------------------------------------------------- EnvironmentLightEstimationProvider

final public class EnvironmentLightEstimationProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<EnvironmentProbeAnchor>>
    public init() { _ancoras = _nucleo.distribuidor() }
    final public var state: DataProviderState { _nucleo.estado }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var anchorUpdates: AnchorUpdateSequence<EnvironmentProbeAnchor> { _nucleo.sequencia(_ancoras) }
    final public var description: String { _arDescricao("EnvironmentLightEstimationProvider", state) }
}

// ---------------------------------------------------------------- AccessoryTrackingProvider

final public class AccessoryTrackingProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    public struct Error: LocalizedError, CustomStringConvertible, @unchecked Sendable {
        public let source: Accessory.Source?
        internal let _code: Code
        internal init(source: Accessory.Source?, code: Code) { self.source = source; self._code = code }
        public enum Code: CustomStringConvertible {
            case accessoryLoadingFailed
            case updateAccessoriesFailed
            public var description: String {
                switch self {
                case .accessoryLoadingFailed: return "accessoryLoadingFailed"
                case .updateAccessoriesFailed: return "updateAccessoriesFailed"
                }
            }
        }
        public var failureReason: String? {
            switch _code {
            case .accessoryLoadingFailed: return "Accessory tracking is not available on this device."
            case .updateAccessoriesFailed: return "The accessory tracking provider is not running."
            }
        }
        public var recoverySuggestion: String? {
            switch _code {
            case .accessoryLoadingFailed: return "Check AccessoryTrackingProvider.isSupported before loading accessories."
            case .updateAccessoriesFailed: return "Run the provider in an ARKitSession before updating its accessories."
            }
        }
        public var errorDescription: String? {
            switch _code {
            case .accessoryLoadingFailed: return "Failed to load the accessory."
            case .updateAccessoriesFailed: return "Failed to update the accessories."
            }
        }
        public var code: AccessoryTrackingProvider.Error.Code { _code }
        public var description: String {
            "AccessoryTrackingProvider.Error(code: \(_code), source: \(source.map { $0.description } ?? "nil"))"
        }
    }

    internal let _nucleo = _ARNucleoProvedor()
    internal let _ancoras: _ARDistribuidor<AnchorUpdate<AccessoryAnchor>>
    private let _trava = _ARTrava()
    nonisolated(unsafe) private var _acessorios: [Accessory]

    public init(accessories: [Accessory]) {
        self._acessorios = accessories
        _ancoras = _nucleo.distribuidor()
    }

    final public var anchorUpdates: AnchorUpdateSequence<AccessoryAnchor> { _nucleo.sequencia(_ancoras) }
    final public var latestAnchors: [AccessoryAnchor] { [] }
    final public func predictAnchor(for anchor: AccessoryAnchor, at timestamp: TimeInterval) -> AccessoryAnchor? {
        guard anchor.isTracked else { return nil }
        return anchor._prevista(em: timestamp)
    }
    final public func updateAccessories(_ accessories: [Accessory]) async throws {
        guard _nucleo.estado == .running else { throw Error(source: accessories.first?.source, code: .updateAccessoriesFailed) }
        _trava.lock(); _acessorios = accessories; _trava.unlock()
    }
    final public var state: DataProviderState { _nucleo.estado }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.accessoryTracking] }
    final public var description: String {
        _trava.lock(); let n = _acessorios.count; _trava.unlock()
        return _arDescricao("AccessoryTrackingProvider(accessories: \(n))", state)
    }
}

// ---------------------------------------------------------------- CameraFrameProvider

final public class CameraFrameProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    public enum CameraType: CustomStringConvertible, Sendable {
        case main
        public var description: String { "main" }
    }
    public enum CameraPosition: CustomStringConvertible, Sendable {
        case left
        case right
        public var description: String { self == .left ? "left" : "right" }
    }
    public enum CameraRectification: CustomStringConvertible, Sendable {
        case mono
        case stereoCorrected
        public var description: String { self == .mono ? "mono" : "stereoCorrected" }
    }

    internal let _nucleo = _ARNucleoProvedor()
    public init() {}

    /// nil para um formato que não está em CameraVideoFormat.supportedVideoFormats (no mOS, nenhum)
    final public func cameraFrameUpdates(for cameraVideoFormat: CameraVideoFormat) -> CameraFrameProvider.CameraFrameUpdates? {
        guard _arFormatosDeCamera.contains(cameraVideoFormat) else { return nil }
        let d: _ARDistribuidor<CameraFrame> = _nucleo.distribuidor()
        return CameraFrameUpdates(_fluxo: d.fluxo())
    }

    public struct CameraFrameUpdates: AsyncSequence {
        public typealias Element = CameraFrame
        internal let _fluxo: AsyncStream<CameraFrame>
        internal init(_fluxo: AsyncStream<CameraFrame>) { self._fluxo = _fluxo }
        public func makeAsyncIterator() -> CameraFrameProvider.CameraFrameUpdates.Iterator { Iterator(_it: _fluxo.makeAsyncIterator()) }
        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<CameraFrame>.Iterator
            internal init(_it: AsyncStream<CameraFrame>.Iterator) { self._it = _it }
            public mutating func next() async -> CameraFrameProvider.CameraFrameUpdates.Element? { await _it.next() }
            public typealias Element = CameraFrameProvider.CameraFrameUpdates.Element
        }
        public typealias AsyncIterator = CameraFrameProvider.CameraFrameUpdates.Iterator
    }

    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.cameraAccess] }
    final public var state: DataProviderState { _nucleo.estado }
    final public var description: String { _arDescricao("CameraFrameProvider", state) }
}

// ---------------------------------------------------------------- CameraRegionProvider

final public class CameraRegionProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    public struct Error: LocalizedError, CustomStringConvertible, @unchecked Sendable {
        public let dataProvider: (any DataProvider)?
        internal let _code: Code
        internal init(dataProvider: (any DataProvider)?, code: Code) { self.dataProvider = dataProvider; self._code = code }
        public enum Code: CustomStringConvertible {
            case addAnchorFailed
            case anchorLimitReached
            case removeAnchorFailed
            public var description: String {
                switch self {
                case .addAnchorFailed: return "addAnchorFailed"
                case .anchorLimitReached: return "anchorLimitReached"
                case .removeAnchorFailed: return "removeAnchorFailed"
                }
            }
        }
        public var failureReason: String? {
            switch _code {
            case .addAnchorFailed: return "The camera region provider is not running."
            case .anchorLimitReached: return "The maximum number of camera region anchors has been reached."
            case .removeAnchorFailed: return "The camera region anchor could not be found."
            }
        }
        public var recoverySuggestion: String? {
            switch _code {
            case .addAnchorFailed: return "Run the provider in an ARKitSession before adding anchors."
            case .anchorLimitReached: return "Remove camera region anchors that are no longer needed."
            case .removeAnchorFailed: return "Make sure the anchor was added to this provider."
            }
        }
        public var errorDescription: String? {
            switch _code {
            case .addAnchorFailed: return "Failed to add the camera region anchor."
            case .anchorLimitReached: return "Camera region anchor limit reached."
            case .removeAnchorFailed: return "Failed to remove the camera region anchor."
            }
        }
        public var code: CameraRegionProvider.Error.Code { _code }
        public var description: String { "CameraRegionProvider.Error(code: \(_code))" }
    }

    internal let _nucleo = _ARNucleoProvedor()
    public init() {}

    final public func addAnchor(_ anchor: CameraRegionAnchor) async throws {
        throw Error(dataProvider: self, code: .addAnchorFailed)
    }
    final public func removeAnchor(_ anchor: CameraRegionAnchor) async throws {
        throw Error(dataProvider: self, code: .removeAnchorFailed)
    }
    final public func removeAnchor(forID id: UUID) async throws {
        throw Error(dataProvider: self, code: .removeAnchorFailed)
    }
    /// a sequência da âncora com esse id; sem região adicionada, termina vazia quando o provedor para
    final public func anchorUpdates(forID id: UUID) -> AnchorUpdateSequence<CameraRegionAnchor> {
        let d: _ARDistribuidor<AnchorUpdate<CameraRegionAnchor>> = _nucleo.distribuidor()
        return _nucleo.sequencia(d)
    }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.cameraAccess] }
    final public var state: DataProviderState { _nucleo.estado }
    final public var description: String { _arDescricao("CameraRegionProvider", state) }
}

// ---------------------------------------------------------------- SharedCoordinateSpaceProvider

final public class SharedCoordinateSpaceProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    internal let _eventos: _ARDistribuidor<Event>
    internal let _participante = UUID()
    private let _trava = _ARTrava()
    nonisolated(unsafe) private var _recebidos: [CoordinateSpaceData] = []
    nonisolated(unsafe) private var _saida: [CoordinateSpaceData] = []

    public init() { _eventos = _nucleo.distribuidor() }

    /// os dados que o provedor quer mandar aos outros participantes: só existem com o compartilhamento ativo
    final public var nextCoordinateSpaceData: SharedCoordinateSpaceProvider.CoordinateSpaceData? {
        _trava.lock(); defer { _trava.unlock() }
        return _saida.isEmpty ? nil : _saida.removeFirst()
    }

    /// entrega ao provedor o que chegou de outro participante; fica na fila até o provedor rodar
    final public func push(data: SharedCoordinateSpaceProvider.CoordinateSpaceData) {
        _trava.lock(); _recebidos.append(data); _trava.unlock()
    }

    public struct CoordinateSpaceData: @unchecked Sendable {
        internal let _dados: Data
        internal let _destinatarios: [UUID]
        public var data: Data { _dados }
        public var recipientIdentifiers: [UUID] { _destinatarios }
        /// nil para um bloco vazio (o conteúdo é opaco: o provedor do outro aparelho o interpreta)
        public init?(data: Data) {
            guard !data.isEmpty else { return nil }
            _dados = data
            _destinatarios = []
        }
    }

    public enum Event: CustomStringConvertible, Sendable {
        case sharingEnabled
        case sharingDisabled
        case connectedParticipantIdentifiers(participants: [UUID])
        public var description: String {
            switch self {
            case .sharingEnabled: return "sharingEnabled"
            case .sharingDisabled: return "sharingDisabled"
            case .connectedParticipantIdentifiers(let ps): return "connectedParticipantIdentifiers(participants: \(ps))"
            }
        }
    }

    final public var eventUpdates: some AsyncSequence<SharedCoordinateSpaceProvider.Event, Never> { _eventos.fluxo() }
    final public var participantIdentifier: UUID { _participante }
    final public var isSharingEnabled: Bool { false }
    final public var state: DataProviderState { _nucleo.estado }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [.worldSensing] }
    final public var description: String { _arDescricao("SharedCoordinateSpaceProvider(participant: \(_participante))", state) }
}

// ---------------------------------------------------------------- StereoPropertiesProvider

final public class StereoPropertiesProvider: DataProvider, _ARProvedorInterno, @unchecked Sendable {
    internal let _nucleo = _ARNucleoProvedor()
    public init() {}
    /// a geometria dos olhos do usuário vem do ajuste do headset: sem ele, nenhuma
    final public var latestViewpointProperties: ViewpointProperties? { nil }
    final public var state: DataProviderState { _nucleo.estado }
    public static var isSupported: Bool { false }
    public static var requiredAuthorizations: [ARKitSession.AuthorizationType] { [] }
    final public var description: String { _arDescricao("StereoPropertiesProvider", state) }
}
