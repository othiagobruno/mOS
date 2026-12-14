// mOS — _RealityKit_SwiftUI, onda 12: captura de objetos (ObjectCaptureSession, ObjectCaptureView e
// ObjectCapturePointCloudView).
// A captura guiada precisa de câmera com sensor de profundidade e rastreamento AR, que o Mac não tem: isSupported é
// false, e start(imagesDirectory:configuration:) leva a sessão a .failed(.directoryNotEmpty) quando a pasta já tem
// arquivos ou a .failed(.sensorFailed) nos outros casos. A sessão é a máquina de estados do RealityKit: as ações só
// valem nos estados em que o framework as aceita, cancel() leva a .failed(.cancelled), e cada mudança sai nas
// sequências *Updates. As vistas mostram o fundo preto da câmera sem imagem, com a sobreposição do app.
// Assinaturas do .swiftinterface do SDK (macOS 27.2).
public import OpenSwiftUI
public import Foundation
public import Observation
public import RealityKit

@MainActor public class ObjectCaptureSession: Identifiable {
    public struct Updates<Element>: AsyncSequence, Sendable where Element: Sendable {
        internal let _rkFluxo: AsyncStream<Element>

        public struct Iterator: AsyncIteratorProtocol {
            internal var _rkIterador: AsyncStream<Element>.Iterator
            public mutating func next() async -> Element? { await _rkIterador.next() }
        }

        public func makeAsyncIterator() -> ObjectCaptureSession.Updates<Element>.Iterator {
            Iterator(_rkIterador: _rkFluxo.makeAsyncIterator())
        }
        public typealias AsyncIterator = ObjectCaptureSession.Updates<Element>.Iterator
    }

    public enum Error: Swift.Error, LocalizedError {
        case directoryNotEmpty(URL)
        case insufficientStorage(requiredBytes: Int64)
        case cancelled
        case sensorFailed
        case trackingFailed

        public var localizedDescription: String {
            switch self {
            case .directoryNotEmpty(let u): return "The images directory is not empty: \(u.path)"
            case .insufficientStorage(let n): return "Not enough storage to continue the capture (\(n) bytes required)."
            case .cancelled: return "The capture session was cancelled."
            case .sensorFailed: return "The camera sensors needed for object capture are not available."
            case .trackingFailed: return "Camera tracking failed."
            }
        }

        public var errorDescription: String? { localizedDescription }
    }

    /// a captura guiada pede a câmera com profundidade de um iPhone ou iPad: no Mac, sempre false
    @MainActor public static var isSupported: Bool { false }

    internal let _rkRegistro = ObservationRegistrar()
    internal var _rkEstado: CaptureState = .initializing
    internal var _rkRetorno: Set<Feedback> = []
    internal var _rkRastreio: Tracking = .notAvailable
    internal var _rkPausado = false
    internal var _rkPassagem = false
    internal var _rkPodeFotografar = false
    internal var _rkFotos = 0
    internal var _rkConfiguracao = Configuration()
    internal var _rkHapticos = true
    internal var _rkAutomatico = true
    internal var _rkOuvintes: [ObjectIdentifier: [(Any) -> Void]] = [:]

    @MainActor public init() {}

    public enum CaptureState: Equatable {
        case initializing
        case ready
        case detecting
        case capturing
        case finishing
        case completed
        case failed(any Swift.Error)

        public static func == (lhs: ObjectCaptureSession.CaptureState, rhs: ObjectCaptureSession.CaptureState) -> Bool {
            switch (lhs, rhs) {
            case (.initializing, .initializing), (.ready, .ready), (.detecting, .detecting), (.capturing, .capturing),
                 (.finishing, .finishing), (.completed, .completed): return true
            case let (.failed(a), .failed(b)): return (a as NSError) == (b as NSError)
            default: return false
            }
        }
    }

    public enum Feedback: Equatable {
        case objectTooClose
        case objectTooFar
        case movingTooFast
        case environmentLowLight
        case environmentTooDark
        case outOfFieldOfView
        case objectNotFlippable
        case overCapturing
        case objectNotDetected
    }

    public enum Tracking: Equatable {
        public enum Reason {
            case initializing
            case relocalizing
            case excessiveMotion
            case insufficientFeatures
        }
        case notAvailable
        case limited(reason: ObjectCaptureSession.Tracking.Reason)
        case normal
    }

    public struct Configuration {
        public init() {}
        public var checkpointDirectory: URL? = nil
        public var isOverCaptureEnabled: Bool = false
    }

    public typealias ID = ObjectIdentifier

    // MARK: atualizações

    internal func _rkFluxo<T: Sendable>(_ chave: AnyKeyPath, _ tipo: T.Type) -> Updates<T> {
        let (fluxo, cont) = AsyncStream<T>.makeStream()
        _rkOuvintes[ObjectIdentifier(chave), default: []].append { v in
            if let t = v as? T { cont.yield(t) }
        }
        return Updates(_rkFluxo: fluxo)
    }

    internal func _rkAvisar(_ chave: AnyKeyPath, _ valor: Any) {
        for f in _rkOuvintes[ObjectIdentifier(chave)] ?? [] { f(valor) }
    }

    internal func _rkMudarEstado(_ novo: CaptureState) {
        _rkRegistro.withMutation(of: self, keyPath: \.state) { _rkEstado = novo }
        _rkAvisar(\ObjectCaptureSession.state, novo)
        let pode = novo == .capturing && !_rkPausado
        if pode != _rkPodeFotografar {
            _rkRegistro.withMutation(of: self, keyPath: \.canRequestImageCapture) { _rkPodeFotografar = pode }
            _rkAvisar(\ObjectCaptureSession.canRequestImageCapture, pode)
        }
    }

    @MainActor public var state: ObjectCaptureSession.CaptureState {
        _rkRegistro.access(self, keyPath: \.state)
        return _rkEstado
    }

    @MainActor public var stateUpdates: ObjectCaptureSession.Updates<ObjectCaptureSession.CaptureState> {
        _rkFluxo(\ObjectCaptureSession.state, CaptureState.self)
    }

    @MainActor public var feedback: Set<ObjectCaptureSession.Feedback> {
        _rkRegistro.access(self, keyPath: \.feedback)
        return _rkRetorno
    }

    @MainActor public var feedbackUpdates: ObjectCaptureSession.Updates<Set<ObjectCaptureSession.Feedback>> {
        _rkFluxo(\ObjectCaptureSession.feedback, Set<Feedback>.self)
    }

    @MainActor public var cameraTracking: ObjectCaptureSession.Tracking {
        _rkRegistro.access(self, keyPath: \.cameraTracking)
        return _rkRastreio
    }

    @MainActor public var cameraTrackingUpdates: ObjectCaptureSession.Updates<ObjectCaptureSession.Tracking> {
        _rkFluxo(\ObjectCaptureSession.cameraTracking, Tracking.self)
    }

    @MainActor public var isPaused: Bool {
        _rkRegistro.access(self, keyPath: \.isPaused)
        return _rkPausado
    }

    @MainActor public var isPausedUpdates: ObjectCaptureSession.Updates<Bool> {
        _rkFluxo(\ObjectCaptureSession.isPaused, Bool.self)
    }

    @MainActor public var userCompletedScanPass: Bool {
        _rkRegistro.access(self, keyPath: \.userCompletedScanPass)
        return _rkPassagem
    }

    @MainActor public var userCompletedScanPassUpdates: ObjectCaptureSession.Updates<Bool> {
        _rkFluxo(\ObjectCaptureSession.userCompletedScanPass, Bool.self)
    }

    @MainActor public var canRequestImageCapture: Bool {
        _rkRegistro.access(self, keyPath: \.canRequestImageCapture)
        return _rkPodeFotografar
    }

    @MainActor public var canRequestImageCaptureUpdates: ObjectCaptureSession.Updates<Bool> {
        _rkFluxo(\ObjectCaptureSession.canRequestImageCapture, Bool.self)
    }

    @MainActor public var numberOfShotsTaken: Int {
        _rkRegistro.access(self, keyPath: \.numberOfShotsTaken)
        return _rkFotos
    }

    @MainActor public var numberOfShotsTakenUpdates: ObjectCaptureSession.Updates<Int> {
        _rkFluxo(\ObjectCaptureSession.numberOfShotsTaken, Int.self)
    }

    /// o limite de imagens de uma captura (o mesmo do RealityKit no iPhone)
    @MainActor public var maximumNumberOfInputImages: Int { 400 }

    @MainActor public var configuration: ObjectCaptureSession.Configuration {
        _rkRegistro.access(self, keyPath: \.configuration)
        return _rkConfiguracao
    }

    // MARK: ações

    /// começa a sessão gravando em imagesDirectory; sem os sensores da captura guiada, falha
    @MainActor public func start(imagesDirectory: URL, configuration: ObjectCaptureSession.Configuration = Configuration()) {
        guard _rkEstado == .initializing else { return }
        _rkRegistro.withMutation(of: self, keyPath: \.configuration) { _rkConfiguracao = configuration }
        let itens = (try? FileManager.default.contentsOfDirectory(atPath: imagesDirectory.path)) ?? []
        if !itens.filter({ !$0.hasPrefix(".") }).isEmpty {
            _rkMudarEstado(.failed(Error.directoryNotEmpty(imagesDirectory)))
        } else {
            _rkMudarEstado(.failed(Error.sensorFailed))
        }
    }

    internal var _rkAtiva: Bool {
        switch _rkEstado {
        case .ready, .detecting, .capturing: return true
        default: return false
        }
    }

    internal func _rkMudarPausa(_ v: Bool) {
        guard _rkAtiva, _rkPausado != v else { return }
        _rkRegistro.withMutation(of: self, keyPath: \.isPaused) { _rkPausado = v }
        _rkAvisar(\ObjectCaptureSession.isPaused, v)
        _rkMudarEstado(_rkEstado)
    }

    @MainActor public func resume() { _rkMudarPausa(false) }
    @MainActor public func pause() { _rkMudarPausa(true) }

    /// só vale no estado ready
    @MainActor public func startDetecting() -> Bool {
        guard _rkEstado == .ready else { return false }
        _rkMudarEstado(.detecting)
        return true
    }

    @discardableResult
    @MainActor public func resetDetection() -> Bool {
        guard _rkEstado == .detecting else { return false }
        _rkMudarEstado(.ready)
        return true
    }

    @MainActor public func startCapturing() {
        guard _rkEstado == .ready || _rkEstado == .detecting else { return }
        _rkMudarEstado(.capturing)
    }

    internal func _rkNovaPassagem() {
        guard _rkEstado == .capturing else { return }
        if _rkPassagem {
            _rkRegistro.withMutation(of: self, keyPath: \.userCompletedScanPass) { _rkPassagem = false }
            _rkAvisar(\ObjectCaptureSession.userCompletedScanPass, false)
        }
    }

    @MainActor public func beginNewScanPassAfterFlip() {
        guard _rkEstado == .capturing else { return }
        _rkNovaPassagem()
        _rkMudarEstado(.ready)
    }

    @MainActor public func beginNewScanPass() { _rkNovaPassagem() }

    @MainActor public func finish() {
        guard _rkEstado == .capturing else { return }
        _rkMudarEstado(.finishing)
        _rkMudarEstado(.completed)
    }

    @MainActor public func cancel() {
        switch _rkEstado {
        case .completed, .failed: return
        default: _rkMudarEstado(.failed(Error.cancelled))
        }
    }

    @MainActor public func requestImageCapture() {
        guard _rkPodeFotografar else { return }
        _rkRegistro.withMutation(of: self, keyPath: \.numberOfShotsTaken) { _rkFotos += 1 }
        _rkAvisar(\ObjectCaptureSession.numberOfShotsTaken, _rkFotos)
    }

    @objc deinit {}
}

extension ObjectCaptureSession.CaptureState: @unchecked Sendable {}
extension ObjectCaptureSession.Feedback: Sendable {}
extension ObjectCaptureSession.Feedback: Hashable {}
extension ObjectCaptureSession.Tracking: Sendable {}
extension ObjectCaptureSession.Tracking.Reason: Equatable {}
extension ObjectCaptureSession.Tracking.Reason: Hashable {}
extension ObjectCaptureSession.Tracking.Reason: Sendable {}

extension ObjectCaptureSession {
    @MainActor public var shouldPlayHaptics: Bool {
        get { _rkHapticos }
        set { _rkHapticos = newValue }
    }

    @MainActor public var isAutoCaptureEnabled: Bool {
        get { _rkAutomatico }
        set { _rkAutomatico = newValue }
    }
}

extension ObjectCaptureSession: Observation.Observable {}
extension ObjectCaptureSession: @unchecked Sendable {}

// MARK: - vistas

/// a imagem da câmera com o retículo do objeto; sem câmera de captura, o fundo preto e a sobreposição do app
@MainActor @preconcurrency public struct ObjectCaptureView<Overlay>: View where Overlay: View {
    internal let _rkSessao: ObjectCaptureSession
    internal let _rkSobre: Overlay
    internal var _rkSemReticulo = false

    nonisolated public init(session: ObjectCaptureSession) where Overlay == EmptyView {
        _rkSessao = session
        _rkSobre = EmptyView()
    }

    nonisolated public init(session: ObjectCaptureSession, @ViewBuilder cameraFeedOverlay: () -> Overlay) {
        _rkSessao = session
        _rkSobre = cameraFeedOverlay()
    }

    public var body: some View {
        ZStack {
            Color.black
            _rkSobre
        }
    }
}

extension ObjectCaptureView {
    @MainActor @preconcurrency public func hideObjectReticle(_ value: Bool = true) -> ObjectCaptureView<Overlay> {
        var v = self
        v._rkSemReticulo = value
        return v
    }
}

/// a nuvem de pontos da captura; sem pontos capturados, o fundo preto
@MainActor public struct ObjectCapturePointCloudView: View {
    internal let _rkSessao: ObjectCaptureSession
    internal var _rkMostrarTomadas = false

    @MainActor public init(session: ObjectCaptureSession) {
        _rkSessao = session
    }

    @MainActor @preconcurrency public var body: some View {
        Color.black
    }
}

extension ObjectCapturePointCloudView {
    @MainActor public func showShotLocations(_ value: Bool = true) -> ObjectCapturePointCloudView {
        var v = self
        v._rkMostrarTomadas = value
        return v
    }
}

extension ObjectCaptureView: @unchecked Sendable {}
extension ObjectCapturePointCloudView: Sendable {}
