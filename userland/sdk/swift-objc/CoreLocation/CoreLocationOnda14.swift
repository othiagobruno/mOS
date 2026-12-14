// mOS — overlay Swift do CoreLocation (libswiftCoreLocation): CLMonitor, CLLocationUpdate.liveUpdates,
// CLServiceSession, CLBackgroundActivitySession, CLError.alternateRegion, as pontes de CLLocationCoordinate2D e os
// acessores de CLBeaconIdentityConstraint, com a interface pública do SDK.
//
// O mOS não tem GPS nem Wi-Fi de localização: o CLLocationManager do libSystem (wa_small_fw.c) responde a autorização
// pelo TCC (kTCCServiceLocation) e nunca tem posição. Então, como num Mac sem serviço de localização:
//  - liveUpdates entrega uma atualização de diagnóstico (autorização negada/restrita/pedido em andamento, ou
//    localização indisponível) e depois só quando esse estado muda, até a tarefa ser cancelada;
//  - CLMonitor guarda as condições e entrega um evento por condição no estado assumido; condição de beacon não tem
//    suporte no Mac (conditionUnsupported). As condições ficam na memória do processo (persistenceUnavailable).
import Foundation

// MARK: - estado de autorização (comum a todos)

internal struct _MOSEstadoLocalizacao: Equatable {
    var status: CLAuthorizationStatus

    static func atual() -> _MOSEstadoLocalizacao {
        return _MOSEstadoLocalizacao(status: CLLocationManager.authorizationStatus())
    }
    var negada: Bool { return status == .denied }
    var restrita: Bool { return status == .restricted }
    var pedindo: Bool { return status == .notDetermined }
    var autorizada: Bool { return status == .authorizedAlways || status == .authorizedWhenInUse }
}

// pede a autorização "durante o uso" uma vez por processo, como o CoreLocation faz no primeiro uso de um serviço
internal enum _MOSPedidoLocalizacao {
    private static let fila = DispatchQueue(label: "mos.corelocation.pedido")
    nonisolated(unsafe) private static var pediu = false
    static func garantir() {
        let primeiro: Bool = fila.sync {
            let p = !pediu
            pediu = true
            return p
        }
        if primeiro && CLLocationManager.authorizationStatus() == .notDetermined {
            CLLocationManager().requestWhenInUseAuthorization()
        }
    }
}

// espera assíncrona curta entre consultas de estado; termina cedo se a tarefa for cancelada
internal func _mosEsperarMudanca() async {
    try? await Task.sleep(nanoseconds: 1_000_000_000)
}

// MARK: - CLBeaconIdentityConstraint

extension CLBeaconIdentityConstraint {
    public var major: UInt16? {
        return __major.map { $0.uint16Value }
    }
    public var minor: UInt16? {
        return __minor.map { $0.uint16Value }
    }
}

// MARK: - CLError

extension CLError {
    public var alternateRegion: CLRegion? {
        return userInfo[kCLErrorUserInfoAlternateRegionKey as String] as? CLRegion
    }
}

// MARK: - CLLocationCoordinate2D <-> NSValue

extension CLLocationCoordinate2D: _ObjectiveCBridgeable {
    public typealias _ObjectiveCType = NSValue
    // a mesma codificação de tipo que o @encode(CLLocationCoordinate2D) do SDK
    internal static let _mosTipo = "{CLLocationCoordinate2D=dd}"

    public func _bridgeToObjectiveC() -> NSValue {
        var c = self
        return withUnsafeBytes(of: &c) { b in
            return NSValue(bytes: b.baseAddress!, objCType: CLLocationCoordinate2D._mosTipo)
        }
    }
    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout CLLocationCoordinate2D?) {
        if !_conditionallyBridgeFromObjectiveC(source, result: &result) {
            fatalError("NSValue não guarda um CLLocationCoordinate2D")
        }
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout CLLocationCoordinate2D?) -> Bool {
        let tipo = String(cString: source.objCType)
        guard tipo == _mosTipo else {
            result = nil
            return false
        }
        var c = CLLocationCoordinate2D(latitude: 0, longitude: 0)
        withUnsafeMutableBytes(of: &c) { b in
            source.getValue(b.baseAddress!, size: MemoryLayout<CLLocationCoordinate2D>.size)
        }
        result = c
        return true
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> CLLocationCoordinate2D {
        var r: CLLocationCoordinate2D?
        if let s = source { _ = _conditionallyBridgeFromObjectiveC(s, result: &r) }
        return r ?? CLLocationCoordinate2D(latitude: 0, longitude: 0)
    }
}

// MARK: - CLCondition e CLMonitor

public protocol CLCondition: Decodable, Encodable, Sendable {}

public actor CLMonitor {
    public struct Record: Sendable {
        public let lastEvent: CLMonitor.Event
        public let condition: any CLCondition
    }

    public struct Event: Sendable {
        public typealias State = __CLMonitoringState
        public let refinement: (any CLCondition)?
        internal let _identificador: String
        internal let _estado: State
        internal let _data: Date
        internal let _flags: UInt16

        internal static let fNegada: UInt16 = 1 << 0
        internal static let fNegadaGlobal: UInt16 = 1 << 1
        internal static let fRestrita: UInt16 = 1 << 2
        internal static let fPoucoUso: UInt16 = 1 << 3
        internal static let fPrecisaoLimitada: UInt16 = 1 << 4
        internal static let fSemSuporte: UInt16 = 1 << 5
        internal static let fLimite: UInt16 = 1 << 6
        internal static let fSemPersistencia: UInt16 = 1 << 7
        internal static let fSessao: UInt16 = 1 << 8
        internal static let fPedindo: UInt16 = 1 << 9

        internal init(identificador: String, estado: State, flags: UInt16, refinement: (any CLCondition)? = nil) {
            self.refinement = refinement
            _identificador = identificador
            _estado = estado
            _data = Date()
            _flags = flags
        }

        public var identifier: String { return _identificador }
        public var state: CLMonitor.Event.State { return _estado }
        public var date: Date { return _data }
        public var authorizationDenied: Bool { return _flags & Event.fNegada != 0 }
        public var authorizationDeniedGlobally: Bool { return _flags & Event.fNegadaGlobal != 0 }
        public var authorizationRestricted: Bool { return _flags & Event.fRestrita != 0 }
        public var insufficientlyInUse: Bool { return _flags & Event.fPoucoUso != 0 }
        public var accuracyLimited: Bool { return _flags & Event.fPrecisaoLimitada != 0 }
        public var conditionUnsupported: Bool { return _flags & Event.fSemSuporte != 0 }
        public var conditionLimitExceeded: Bool { return _flags & Event.fLimite != 0 }
        public var persistenceUnavailable: Bool { return _flags & Event.fSemPersistencia != 0 }
        public var serviceSessionRequired: Bool { return _flags & Event.fSessao != 0 }
        public var authorizationRequestInProgress: Bool { return _flags & Event.fPedindo != 0 }
    }

    public struct Events: AsyncSequence, Sendable {
        public typealias Element = CLMonitor.Event
        internal let _fluxo: AsyncStream<CLMonitor.Event>

        public struct Iterator: AsyncIteratorProtocol {
            public typealias Element = CLMonitor.Events.Element
            internal var _base: AsyncStream<CLMonitor.Event>.Iterator
            public mutating func next() async throws -> CLMonitor.Events.Element? {
                return await _base.next()
            }
        }
        public func makeAsyncIterator() -> CLMonitor.Events.Iterator {
            return Iterator(_base: _fluxo.makeAsyncIterator())
        }
    }

    public struct CircularGeographicCondition: CLCondition, Sendable {
        public let center: CLLocationCoordinate2D
        public let radius: CLLocationDistance
        public init(center: CLLocationCoordinate2D, radius: CLLocationDistance) {
            self.center = center
            self.radius = radius
        }
        private enum Chave: String, CodingKey { case latitude, longitude, radius }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chave.self)
            center = CLLocationCoordinate2D(latitude: try c.decode(Double.self, forKey: .latitude),
                                            longitude: try c.decode(Double.self, forKey: .longitude))
            radius = try c.decode(Double.self, forKey: .radius)
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chave.self)
            try c.encode(center.latitude, forKey: .latitude)
            try c.encode(center.longitude, forKey: .longitude)
            try c.encode(radius, forKey: .radius)
        }
    }

    // o macOS limita as condições por app (20, como na monitoração de regiões)
    internal static let _limite = 20
    internal let _nome: String
    internal var _registros: [String: Record] = [:]
    internal var _ordem: [String] = []
    internal let _continuacao: AsyncStream<CLMonitor.Event>.Continuation
    final public let events: CLMonitor.Events

    public init(_ name: String) async {
        _nome = name
        var cont: AsyncStream<CLMonitor.Event>.Continuation!
        let fluxo = AsyncStream<CLMonitor.Event>(bufferingPolicy: .unbounded) { cont = $0 }
        _continuacao = cont
        events = Events(_fluxo: fluxo)
        _MOSPedidoLocalizacao.garantir()
    }

    deinit {
        _continuacao.finish()
    }

    public var identifiers: [String] {
        return _ordem
    }

    internal func _flags(para condicao: any CLCondition) -> UInt16 {
        let e = _MOSEstadoLocalizacao.atual()
        var f: UInt16 = Event.fSemPersistencia
        if e.negada { f |= Event.fNegada }
        if e.restrita { f |= Event.fRestrita }
        if e.pedindo { f |= Event.fPedindo }
        if condicao is BeaconIdentityCondition { f |= Event.fSemSuporte }   // sem beacon no Mac
        return f
    }

    public func add(_ Condition: any CLCondition, identifier: String) {
        add(Condition, identifier: identifier, assuming: .unknown)
    }

    public func add(_ condition: any CLCondition, identifier: String, assuming state: CLMonitor.Event.State) {
        var flags = _flags(para: condition)
        if _registros[identifier] == nil && _ordem.count >= CLMonitor._limite {
            flags |= Event.fLimite
            _continuacao.yield(Event(identificador: identifier, estado: .unmonitored, flags: flags))
            return
        }
        let estado: Event.State = flags & Event.fSemSuporte != 0 ? .unmonitored : state
        let ev = Event(identificador: identifier, estado: estado, flags: flags)
        if _registros[identifier] == nil { _ordem.append(identifier) }
        _registros[identifier] = Record(lastEvent: ev, condition: condition)
        _continuacao.yield(ev)
    }

    public func remove(_ identifier: String) {
        guard _registros.removeValue(forKey: identifier) != nil else { return }
        _ordem.removeAll { $0 == identifier }
    }

    public func record(for identifier: String) -> CLMonitor.Record? {
        return _registros[identifier]
    }
}

extension CLMonitor {
    public struct BeaconIdentityCondition: CLCondition, Sendable {
        public let uuid: UUID
        public let major: UInt16?
        public let minor: UInt16?
        public init(uuid: UUID) {
            self.uuid = uuid
            major = nil
            minor = nil
        }
        public init(uuid: UUID, major: UInt16) {
            self.uuid = uuid
            self.major = major
            minor = nil
        }
        public init(uuid: UUID, major: UInt16, minor: UInt16) {
            self.uuid = uuid
            self.major = major
            self.minor = minor
        }
        private enum Chave: String, CodingKey { case uuid, major, minor }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chave.self)
            uuid = try c.decode(UUID.self, forKey: .uuid)
            major = try c.decodeIfPresent(UInt16.self, forKey: .major)
            minor = try c.decodeIfPresent(UInt16.self, forKey: .minor)
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chave.self)
            try c.encode(uuid, forKey: .uuid)
            try c.encodeIfPresent(major, forKey: .major)
            try c.encodeIfPresent(minor, forKey: .minor)
        }
    }
}

// MARK: - CLServiceSession

final public class CLServiceSession: Sendable {
    public enum AuthorizationRequirement {
        case none
        case whenInUse
        case always
    }

    public struct Diagnostic {
        internal let _flags: UInt16
        internal static let fNegada: UInt16 = 1 << 0
        internal static let fNegadaGlobal: UInt16 = 1 << 1
        internal static let fRestrita: UInt16 = 1 << 2
        internal static let fPoucoUso: UInt16 = 1 << 3
        internal static let fPrecisaoNegada: UInt16 = 1 << 4
        internal static let fSempreNegada: UInt16 = 1 << 5
        internal static let fSessao: UInt16 = 1 << 6
        internal static let fPedindo: UInt16 = 1 << 7

        public var authorizationDenied: Bool { return _flags & Diagnostic.fNegada != 0 }
        public var authorizationDeniedGlobally: Bool { return _flags & Diagnostic.fNegadaGlobal != 0 }
        public var authorizationRestricted: Bool { return _flags & Diagnostic.fRestrita != 0 }
        public var insufficientlyInUse: Bool { return _flags & Diagnostic.fPoucoUso != 0 }
        public var fullAccuracyDenied: Bool { return _flags & Diagnostic.fPrecisaoNegada != 0 }
        public var alwaysAuthorizationDenied: Bool { return _flags & Diagnostic.fSempreNegada != 0 }
        public var serviceSessionRequired: Bool { return _flags & Diagnostic.fSessao != 0 }
        public var authorizationRequestInProgress: Bool { return _flags & Diagnostic.fPedindo != 0 }
    }

    final public class Diagnostics: AsyncSequence {
        public typealias Element = CLServiceSession.Diagnostic
        internal let _sessao: CLServiceSession
        internal init(_ s: CLServiceSession) { _sessao = s }

        public struct Iterator: AsyncIteratorProtocol {
            public typealias Element = CLServiceSession.Diagnostics.Element
            internal let _sessao: CLServiceSession
            internal var _ultimo: UInt16? = nil
            // o primeiro diagnóstico sai na hora; os seguintes, quando o estado muda; termina com a sessão invalidada
            // ou a tarefa cancelada
            public mutating func next() async throws -> CLServiceSession.Diagnostics.Element? {
                while !Task.isCancelled && _sessao._valida {
                    let f = _sessao._flagsAtuais()
                    if f != _ultimo {
                        _ultimo = f
                        return Diagnostic(_flags: f)
                    }
                    await _mosEsperarMudanca()
                }
                return nil
            }
        }
        final public func makeAsyncIterator() -> CLServiceSession.Diagnostics.Iterator {
            return Iterator(_sessao: _sessao)
        }
    }

    internal let _requisito: AuthorizationRequirement
    internal let _chavePrecisao: String?
    private let _fila = DispatchQueue(label: "mos.corelocation.sessao")
    nonisolated(unsafe) private var _invalidada = false

    public init(authorization: CLServiceSession.AuthorizationRequirement) {
        _requisito = authorization
        _chavePrecisao = nil
        if authorization != .none { _MOSPedidoLocalizacao.garantir() }
    }

    public init(authorization: CLServiceSession.AuthorizationRequirement, fullAccuracyPurposeKey: String) {
        _requisito = authorization
        _chavePrecisao = fullAccuracyPurposeKey
        if authorization != .none { _MOSPedidoLocalizacao.garantir() }
    }

    internal var _valida: Bool {
        return _fila.sync { !_invalidada }
    }

    internal func _flagsAtuais() -> UInt16 {
        let e = _MOSEstadoLocalizacao.atual()
        var f: UInt16 = 0
        if _requisito != .none {
            if e.negada { f |= Diagnostic.fNegada }
            if e.restrita { f |= Diagnostic.fRestrita }
            if e.pedindo { f |= Diagnostic.fPedindo }
            if _requisito == .always && e.status == .authorizedWhenInUse { f |= Diagnostic.fSempreNegada }
        }
        return f
    }

    final public var diagnostics: CLServiceSession.Diagnostics {
        return Diagnostics(self)
    }

    final public func invalidate() {
        _fila.sync { _invalidada = true }
    }

    deinit {}
}

// MARK: - CLLocationUpdate

public struct CLLocationUpdate: Sendable {
    nonisolated(unsafe) internal let _local: CLLocation?
    internal let _flags: UInt16
    internal static let fParado: UInt16 = 1 << 0
    internal static let fNegada: UInt16 = 1 << 1
    internal static let fNegadaGlobal: UInt16 = 1 << 2
    internal static let fRestrita: UInt16 = 1 << 3
    internal static let fPoucoUso: UInt16 = 1 << 4
    internal static let fIndisponivel: UInt16 = 1 << 5
    internal static let fPrecisaoLimitada: UInt16 = 1 << 6
    internal static let fSessao: UInt16 = 1 << 7
    internal static let fPedindo: UInt16 = 1 << 8

    public var location: CLLocation? { return _local }
    public var isStationary: Bool { return _flags & CLLocationUpdate.fParado != 0 }
    public var stationary: Bool { return isStationary }
    public var authorizationDenied: Bool { return _flags & CLLocationUpdate.fNegada != 0 }
    public var authorizationDeniedGlobally: Bool { return _flags & CLLocationUpdate.fNegadaGlobal != 0 }
    public var authorizationRestricted: Bool { return _flags & CLLocationUpdate.fRestrita != 0 }
    public var insufficientlyInUse: Bool { return _flags & CLLocationUpdate.fPoucoUso != 0 }
    public var locationUnavailable: Bool { return _flags & CLLocationUpdate.fIndisponivel != 0 }
    public var accuracyLimited: Bool { return _flags & CLLocationUpdate.fPrecisaoLimitada != 0 }
    public var serviceSessionRequired: Bool { return _flags & CLLocationUpdate.fSessao != 0 }
    public var authorizationRequestInProgress: Bool { return _flags & CLLocationUpdate.fPedindo != 0 }

    public enum LiveConfiguration {
        case `default`
        case automotiveNavigation
        case otherNavigation
        case fitness
        case airborne
        case maritime
    }

    public static func liveUpdates(_ configuration: CLLocationUpdate.LiveConfiguration = .default) -> CLLocationUpdate.Updates {
        _MOSPedidoLocalizacao.garantir()
        return Updates(_configuracao: configuration)
    }

    internal static func _agora() -> CLLocationUpdate {
        let e = _MOSEstadoLocalizacao.atual()
        var f: UInt16 = 0
        var local: CLLocation? = nil
        if e.negada { f |= fNegada }
        if e.restrita { f |= fRestrita }
        if e.pedindo { f |= fPedindo }
        if e.autorizada {
            local = CLLocationManager().location
            if local == nil { f |= fIndisponivel }
        }
        return CLLocationUpdate(_local: local, _flags: f)
    }

    public struct Updates: AsyncSequence, Sendable {
        public typealias Element = CLLocationUpdate
        internal let _configuracao: CLLocationUpdate.LiveConfiguration

        public struct Iterator: AsyncIteratorProtocol {
            public typealias Element = CLLocationUpdate.Updates.Element
            internal var _ultimoFlags: UInt16? = nil
            internal var _ultimaData: Double? = nil
            // a primeira atualização sai na hora; as seguintes quando há posição nova ou o diagnóstico muda;
            // termina (nil) quando a tarefa é cancelada
            public mutating func next() async throws -> CLLocationUpdate.Updates.Element? {
                while !Task.isCancelled {
                    let u = CLLocationUpdate._agora()
                    let data = u._local?.timestamp.timeIntervalSince1970
                    if u._flags != _ultimoFlags || (data != nil && data != _ultimaData) {
                        _ultimoFlags = u._flags
                        _ultimaData = data
                        return u
                    }
                    await _mosEsperarMudanca()
                }
                return nil
            }
        }
        public func makeAsyncIterator() -> CLLocationUpdate.Updates.Iterator {
            return Iterator()
        }
    }
}

extension CLLocationUpdate.Updates.Iterator: Sendable {}
extension CLServiceSession.AuthorizationRequirement: Equatable {}
extension CLServiceSession.AuthorizationRequirement: Hashable {}
extension CLLocationUpdate.LiveConfiguration: Equatable {}
extension CLLocationUpdate.LiveConfiguration: Hashable {}

// MARK: - CLBackgroundActivitySession

// No macOS a sessão só mantém o app com acesso à localização em segundo plano enquanto existe; aqui o estado é o mesmo
// do primeiro plano (não há serviço de posição), então ela só marca se ainda vale.
final public class CLBackgroundActivitySession: Sendable {
    private let _fila = DispatchQueue(label: "mos.corelocation.segundoplano")
    nonisolated(unsafe) private var _valida = true

    public init() {
        _MOSPedidoLocalizacao.garantir()
    }

    final public func invalidate() {
        _fila.sync { _valida = false }
    }

    deinit {}
}
