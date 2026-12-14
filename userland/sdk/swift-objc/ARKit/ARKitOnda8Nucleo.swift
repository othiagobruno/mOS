// mOS — overlay Swift do ARKit (no SDK da Apple ele mora em /usr/lib/swift/libswiftARKit.dylib;
// tools/build-swift-overlays-sdk.sh). Assinaturas do .swiftinterface do SDK, para os nomes mangled saírem iguais.
// O comportamento é o do ARKit num Mac: não há sensores de rastreamento (câmeras de mundo, mãos, olhos, LiDAR), então
// todo provedor responde isSupported == false, ARKitSession.run lança ARKitSession.Error(.dataProviderFailedToRun) e
// deixa os provedores em .stopped, e as sequências de âncoras terminam sem elementos. Os tipos de valor (âncoras,
// geometria, esqueleto da mão, imagens e objetos de referência) funcionam em memória.
// Este arquivo: protocolos, AnchorUpdate e AnchorUpdateSequence, estado dos provedores e o ARKitSession.
@_exported import ARKit
import Foundation
import Darwin
import simd

/// trava simples (o Foundation do mOS não tem NSLock no módulo do overlay)
internal final class _ARTrava: @unchecked Sendable {
    private let _m: UnsafeMutablePointer<pthread_mutex_t>
    internal init() { _m = .allocate(capacity: 1); pthread_mutex_init(_m, nil) }
    deinit { pthread_mutex_destroy(_m); _m.deallocate() }
    internal func lock() { pthread_mutex_lock(_m) }
    internal func unlock() { pthread_mutex_unlock(_m) }
}

// ---------------------------------------------------------------- protocolos

public protocol Anchor: CustomStringConvertible, Identifiable, Sendable {
    var id: UUID { get }
    var originFromAnchorTransform: simd_float4x4 { get }
    var timestamp: TimeInterval { get }
}

/// âncoras que guardam o instante da medição (as do mOS guardam todas)
internal protocol _ARCarimbada {
    var _carimbo: TimeInterval { get }
}

extension Anchor {
    public var timestamp: TimeInterval {
        if let c = self as? _ARCarimbada { return c._carimbo }
        return ProcessInfo.processInfo.systemUptime
    }
}

public protocol TrackableAnchor: Anchor {
    var isTracked: Bool { get }
}

public protocol DataProvider: AnyObject, CustomStringConvertible, Sendable {
    static var isSupported: Bool { get }
    static var requiredAuthorizations: [ARKitSession.AuthorizationType] { get }
    var state: DataProviderState { get }
}

public enum DataProviderState: CustomStringConvertible, Sendable {
    case initialized
    case paused
    case running
    case stopped
    public var description: String {
        switch self {
        case .initialized: return "initialized"
        case .paused: return "paused"
        case .running: return "running"
        case .stopped: return "stopped"
        }
    }
}

// ---------------------------------------------------------------- AnchorUpdate

public struct AnchorUpdate<AnchorType>: CustomStringConvertible, @unchecked Sendable where AnchorType: Anchor {
    @frozen public enum Event: CustomStringConvertible, Sendable {
        case added
        case updated
        case removed
        public var description: String {
            switch self {
            case .added: return "added"
            case .updated: return "updated"
            case .removed: return "removed"
            }
        }
    }
    public let event: AnchorUpdate<AnchorType>.Event
    public let anchor: AnchorType
    internal let _instante: TimeInterval

    internal init(event: AnchorUpdate<AnchorType>.Event, anchor: AnchorType, timestamp: TimeInterval) {
        self.event = event
        self.anchor = anchor
        self._instante = timestamp
    }
    public var timestamp: TimeInterval { _instante }
    public var description: String {
        "AnchorUpdate(event: \(event), timestamp: \(_instante), anchor: \(anchor))"
    }
}

// ---------------------------------------------------------------- distribuição das atualizações

/// guarda as continuações de cada sequência pedida a um provedor; sem sensor nada é publicado, e todas terminam
/// quando o provedor para (ou logo, se ele já parou)
internal final class _ARDistribuidor<Elemento>: @unchecked Sendable {
    private let _trava = _ARTrava()
    private var _conts: [UUID: AsyncStream<Elemento>.Continuation] = [:]
    private var _fim = false

    internal init() {}

    internal func fluxo() -> AsyncStream<Elemento> {
        AsyncStream<Elemento> { cont in
            let chave = UUID()
            _trava.lock()
            let acabou = _fim
            if !acabou { _conts[chave] = cont }
            _trava.unlock()
            if acabou { cont.finish(); return }
            cont.onTermination = { [weak self] _ in
                guard let self = self else { return }
                self._trava.lock()
                self._conts[chave] = nil
                self._trava.unlock()
            }
        }
    }

    internal func publicar(_ e: Elemento) {
        _trava.lock()
        let cs = Array(_conts.values)
        _trava.unlock()
        for c in cs { c.yield(e) }
    }

    internal func encerrar() {
        _trava.lock()
        _fim = true
        let cs = Array(_conts.values)
        _conts.removeAll()
        _trava.unlock()
        for c in cs { c.finish() }
    }
}

public struct AnchorUpdateSequence<AnchorType>: AsyncSequence where AnchorType: Anchor {
    public typealias Element = AnchorUpdate<AnchorType>
    internal let _fluxo: AsyncStream<AnchorUpdate<AnchorType>>

    internal init(_ fluxo: AsyncStream<AnchorUpdate<AnchorType>>) { _fluxo = fluxo }

    public func makeAsyncIterator() -> AnchorUpdateSequence<AnchorType>.Iterator<AnchorType> {
        Iterator<AnchorType>(_it: _fluxo.makeAsyncIterator())
    }

    public struct Iterator<TypeOfAnchor>: AsyncIteratorProtocol, @unchecked Sendable where TypeOfAnchor: Anchor {
        public typealias Element = AnchorUpdate<TypeOfAnchor>
        internal var _it: AsyncStream<AnchorUpdate<TypeOfAnchor>>.Iterator
        internal init(_it: AsyncStream<AnchorUpdate<TypeOfAnchor>>.Iterator) { self._it = _it }
        public mutating func next() async -> AnchorUpdateSequence<AnchorType>.Iterator<TypeOfAnchor>.Element? {
            await _it.next()
        }
    }
    public typealias AsyncIterator = AnchorUpdateSequence<AnchorType>.Iterator<AnchorType>
}

// ---------------------------------------------------------------- estado comum dos provedores

/// o estado que o ARKitSession muda; cada provedor tem um e guarda nele as fontes das sequências
internal final class _ARNucleoProvedor: @unchecked Sendable {
    private let _trava = _ARTrava()
    private var _estado: DataProviderState = .initialized
    private var _encerradores: [() -> Void] = []
    internal weak var sessao: ARKitSession?

    internal init() {}

    internal var estado: DataProviderState {
        _trava.lock(); defer { _trava.unlock() }
        return _estado
    }

    internal func mudar(_ novo: DataProviderState) {
        _trava.lock()
        _estado = novo
        let fim = (novo == .stopped) ? _encerradores : []
        _trava.unlock()
        for f in fim { f() }
    }

    /// uma sequência de âncoras deste provedor; termina quando ele para
    internal func sequencia<A: Anchor>(_ d: _ARDistribuidor<AnchorUpdate<A>>) -> AnchorUpdateSequence<A> {
        AnchorUpdateSequence<A>(d.fluxo())
    }

    internal func distribuidor<E>(_ tipo: E.Type = E.self) -> _ARDistribuidor<E> {
        let d = _ARDistribuidor<E>()
        _trava.lock()
        let parado = _estado == .stopped
        if !parado { _encerradores.append { d.encerrar() } }
        _trava.unlock()
        if parado { d.encerrar() }
        return d
    }
}

internal protocol _ARProvedorInterno: DataProvider {
    var _nucleo: _ARNucleoProvedor { get }
}

internal func _arDescricao(_ nome: String, _ estado: DataProviderState) -> String {
    "\(nome)(state: \(estado))"
}

// ---------------------------------------------------------------- ARKitSession

final public class ARKitSession: CustomStringConvertible, Sendable {
    private let _trava = _ARTrava()
    nonisolated(unsafe) private var _provedores: [any DataProvider] = []
    nonisolated(unsafe) private var _autorizacoes: [AuthorizationType: AuthorizationStatus] = [:]
    private let _eventos = _ARDistribuidor<Event>()


    /// designado no binário (o .swiftinterface o mostra como convenience; para o cliente a chamada é a mesma)
    public init() {}

    deinit { _eventos.encerrar() }

    final public var dataProviders: [any DataProvider] {
        _trava.lock(); defer { _trava.unlock() }
        return _provedores
    }

    final public var events: ARKitSession.Events { Events(_fluxo: _eventos.fluxo()) }

    final public var description: String {
        let ps = dataProviders.map { $0.description }.joined(separator: ", ")
        return "ARKitSession(dataProviders: [\(ps)])"
    }

    /// roda os provedores: sem os sensores do ARKit nenhum é suportado, então eles vão para .stopped e a sessão lança
    /// o erro documentado .dataProviderFailedToRun, citando o primeiro provedor que não rodou
    final public func run(_ dataProviders: [any DataProvider]) async throws {
        var falhos: [any DataProvider] = []
        for p in dataProviders {
            let tipo = type(of: p)
            if let pi = p as? any _ARProvedorInterno {
                if pi._nucleo.estado == .running { continue }
                pi._nucleo.sessao = self
            }
            _trava.lock()
            if !_provedores.contains(where: { $0 === p }) { _provedores.append(p) }
            _trava.unlock()
            if !tipo.isSupported { falhos.append(p) }
        }
        guard !falhos.isEmpty else { return }
        for p in falhos { (p as? any _ARProvedorInterno)?._nucleo.mudar(.stopped) }
        let erro = Error(dataProvider: falhos[0], code: .dataProviderFailedToRun,
                         failureReason: "\(type(of: falhos[0])) is not supported on this device.",
                         recoverySuggestion: "Check the provider's isSupported property before running it.")
        _eventos.publicar(.dataProviderStateChanged(dataProviders: falhos, newState: .stopped, error: erro))
        throw erro
    }

    final public func stop() {
        _trava.lock()
        let ps = _provedores
        _provedores.removeAll()
        _trava.unlock()
        var mudados: [any DataProvider] = []
        for p in ps {
            guard let pi = p as? any _ARProvedorInterno, pi._nucleo.estado != .stopped else { continue }
            pi._nucleo.mudar(.stopped)
            mudados.append(p)
        }
        if !mudados.isEmpty {
            _eventos.publicar(.dataProviderStateChanged(dataProviders: mudados, newState: .stopped, error: nil))
        }
    }

    /// sem pedido feito, .notDetermined; depois do pedido, o que ficou registrado
    final public func queryAuthorization(for authorizationTypes: [ARKitSession.AuthorizationType]) async
        -> [ARKitSession.AuthorizationType: ARKitSession.AuthorizationStatus] {
        _trava.lock(); defer { _trava.unlock() }
        var r: [AuthorizationType: AuthorizationStatus] = [:]
        for t in authorizationTypes { r[t] = _autorizacoes[t] ?? .notDetermined }
        return r
    }

    /// o mOS não tem os dados que estas autorizações liberam (mãos, mundo, câmera principal, acessórios): o pedido
    /// termina negado, como num aparelho sem o recurso
    final public func requestAuthorization(for authorizationTypes: [ARKitSession.AuthorizationType]) async
        -> [ARKitSession.AuthorizationType: ARKitSession.AuthorizationStatus] {
        var r: [AuthorizationType: AuthorizationStatus] = [:]
        var mudou: [AuthorizationType] = []
        _trava.lock()
        for t in authorizationTypes {
            if _autorizacoes[t] != .denied { mudou.append(t) }
            _autorizacoes[t] = .denied
            r[t] = .denied
        }
        _trava.unlock()
        for t in mudou { _eventos.publicar(.authorizationChanged(type: t, status: .denied)) }
        return r
    }

    public struct Error: LocalizedError, CustomStringConvertible, Sendable {
        public let dataProvider: (any DataProvider)?
        public let failureReason: String?
        public let recoverySuggestion: String?
        public let errorDescription: String?
        public let code: ARKitSession.Error.Code

        internal init(dataProvider: (any DataProvider)?, code: Code, failureReason: String?, recoverySuggestion: String?) {
            self.dataProvider = dataProvider
            self.code = code
            self.failureReason = failureReason
            self.recoverySuggestion = recoverySuggestion
            switch code {
            case .dataProviderNotAuthorized: self.errorDescription = "The data provider is not authorized."
            case .dataProviderFailedToRun: self.errorDescription = "The data provider failed to run."
            }
        }

        public var description: String {
            var s = "ARKitSession.Error(code: \(code)"
            if let p = dataProvider { s += ", dataProvider: \(p)" }
            if let f = failureReason { s += ", failureReason: \(f)" }
            return s + ")"
        }

        public enum Code: CustomStringConvertible, Sendable {
            case dataProviderNotAuthorized
            case dataProviderFailedToRun
            public var description: String {
                switch self {
                case .dataProviderNotAuthorized: return "dataProviderNotAuthorized"
                case .dataProviderFailedToRun: return "dataProviderFailedToRun"
                }
            }
        }
    }

    public enum AuthorizationType: CustomStringConvertible, Sendable {
        case handTracking
        case worldSensing
        case accessoryTracking
        case cameraAccess
        public var description: String {
            switch self {
            case .handTracking: return "handTracking"
            case .worldSensing: return "worldSensing"
            case .accessoryTracking: return "accessoryTracking"
            case .cameraAccess: return "cameraAccess"
            }
        }
    }

    public enum AuthorizationStatus: CustomStringConvertible, Sendable {
        case notDetermined
        case allowed
        case denied
        public var description: String {
            switch self {
            case .notDetermined: return "notDetermined"
            case .allowed: return "allowed"
            case .denied: return "denied"
            }
        }
    }

    public enum Event: CustomStringConvertible, Sendable {
        case authorizationChanged(type: ARKitSession.AuthorizationType, status: ARKitSession.AuthorizationStatus)
        case dataProviderStateChanged(dataProviders: [any DataProvider], newState: DataProviderState, error: ARKitSession.Error?)
        public var description: String {
            switch self {
            case let .authorizationChanged(type, status):
                return "authorizationChanged(type: \(type), status: \(status))"
            case let .dataProviderStateChanged(ps, estado, erro):
                let nomes = ps.map { $0.description }.joined(separator: ", ")
                return "dataProviderStateChanged(dataProviders: [\(nomes)], newState: \(estado), error: \(erro.map { $0.description } ?? "nil"))"
            }
        }
    }

    public struct Events: AsyncSequence {
        public typealias Element = ARKitSession.Event
        internal let _fluxo: AsyncStream<ARKitSession.Event>
        internal init(_fluxo: AsyncStream<ARKitSession.Event>) { self._fluxo = _fluxo }
        public func makeAsyncIterator() -> ARKitSession.Events.Iterator { Iterator(_it: _fluxo.makeAsyncIterator()) }
        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<ARKitSession.Event>.Iterator
            internal init(_it: AsyncStream<ARKitSession.Event>.Iterator) { self._it = _it }
            public mutating func next() async -> ARKitSession.Events.Element? { await _it.next() }
            public typealias Element = ARKitSession.Events.Element
        }
        public typealias AsyncIterator = ARKitSession.Events.Iterator
    }
}

extension ARKitSession.Events.Iterator: @unchecked Sendable {}
