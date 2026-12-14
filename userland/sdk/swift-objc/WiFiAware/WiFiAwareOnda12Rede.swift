// mOS — overlay Swift do WiFiAware, onda 12: a ponte com o Network.framework (WAParameters, WAEndpoint, WAPath,
// WAPublisherListener, WASubscriberBrowser, WAConnection, WASharedSecret e as extensões wifiAware de NWParameters,
// NWEndpoint, NWError, NWPath e NetworkConnection), com as declarações do WiFiAware.swiftinterface do SDK, sobre o
// overlay Network do mOS (userland/sdk/swift-objc/Network). O publicador anuncia um serviço de aplicação
// (NWListener.Service(applicationService:)) e o assinante procura o descritor .applicationService; sem rádio NAN nenhum
// par aparece, então nenhum WAEndpoint é criado e as extensões wifiAware respondem nil, como fora de um enlace NAN.
import Dispatch
import Foundation
import Network

// ---------------------------------------------------------------- WAParameters

public struct WAParameters: Sendable {
    public static let defaults: WAParameters = WAParameters(performanceMode: .bulk)
    public static let realtime: WAParameters = WAParameters(performanceMode: .realtime)

    public var performanceMode: WAPerformanceMode

    public init(performanceMode: WAPerformanceMode = .bulk) { self.performanceMode = performanceMode }
}

/// os WAParameters de cada NWParameters (classe final do overlay Network, sem campo para isso): tabela fraca
internal final class _WATabelaParametros: @unchecked Sendable {
    static let compartilhada = _WATabelaParametros()
    private let fila = DispatchQueue(label: "mos.wifiaware.parametros")
    private final class Caixa {
        weak var dono: NWParameters?
        var valor: WAParameters
        init(_ d: NWParameters, _ v: WAParameters) { dono = d; valor = v }
    }
    private var tabela: [ObjectIdentifier: Caixa] = [:]

    func valor(_ p: NWParameters) -> WAParameters {
        fila.sync {
            if let c = tabela[ObjectIdentifier(p)], c.dono === p { return c.valor }
            return .defaults
        }
    }

    func guardar(_ p: NWParameters, _ v: WAParameters) {
        fila.sync {
            tabela = tabela.filter { $0.value.dono != nil }
            tabela[ObjectIdentifier(p)] = Caixa(p, v)
        }
    }
}

extension NWParameters {
    final public var wifiAware: WAParameters {
        get { _WATabelaParametros.compartilhada.valor(self) }
        set { _WATabelaParametros.compartilhada.guardar(self, newValue) }
    }

    final public func wifiAware(_ configurator: (inout WAParameters) -> Void) -> Self {
        var w = wifiAware
        configurator(&w)
        wifiAware = w
        return self
    }
}

extension NWParametersBuilder {
    public func wifiAware(_ configurator: (inout WAParameters) -> Void) -> NWParametersBuilder<Top, repeat each P> {
        var w = parameters.wifiAware
        configurator(&w)
        parameters.wifiAware = w
        return self
    }
}

// ---------------------------------------------------------------- WAEndpoint

public struct WAEndpoint: Connectable, Sendable, Equatable, Hashable, CustomStringConvertible {
    internal let _publicado: WAPublishableService?
    internal let _assinado: WASubscribableService?
    internal let _porta: NWEndpoint.Port?

    public var publishedService: WAPublishableService? { _publicado }
    public var subscribedService: WASubscribableService? { _assinado }
    public let device: WAPairedDevice
    public let performanceForecast: [WAPerformanceMode: WAPerformanceForecast]

    internal init(device: WAPairedDevice, publicado: WAPublishableService?, assinado: WASubscribableService?,
                  porta: NWEndpoint.Port? = nil, previsao: [WAPerformanceMode: WAPerformanceForecast] = [:]) {
        self.device = device
        _publicado = publicado
        _assinado = assinado
        _porta = porta
        performanceForecast = previsao
    }

    internal var _servico: String { _publicado?.name ?? _assinado?.name ?? "" }

    /// o endpoint de rede do par: o serviço de aplicação no domínio do enlace NAN
    public var nw: NWEndpoint {
        .service(name: String(device.id), type: _servico, domain: "wifiaware.", interface: nil)
    }

    public var description: String {
        var s = "WAEndpoint(\(device)"
        if let p = _publicado { s += ", published: \(p.name)" }
        if let a = _assinado { s += ", subscribed: \(a.name)" }
        if let porta = _porta { s += ", port: \(porta)" }
        return s + ")"
    }

    public static func == (lhs: WAEndpoint, rhs: WAEndpoint) -> Bool {
        lhs.device == rhs.device && lhs._publicado == rhs._publicado && lhs._assinado == rhs._assinado && lhs._porta == rhs._porta
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(device); hasher.combine(_publicado); hasher.combine(_assinado); hasher.combine(_porta)
    }
}

/// os pares que o publicador ou o assinante encontraram, pelo endpoint de rede, e desde quando o enlace está ativo
internal final class _WARegistro: @unchecked Sendable {
    static let compartilhado = _WARegistro()
    private let fila = DispatchQueue(label: "mos.wifiaware.pares")
    private var pares: [NWEndpoint: (WAEndpoint, ContinuousClock.Instant)] = [:]

    func registrar(_ e: WAEndpoint) { fila.sync { pares[e.nw] = (e, .now) } }
    func par(_ n: NWEndpoint) -> (WAEndpoint, ContinuousClock.Instant)? { fila.sync { pares[n] } }
}

extension NWEndpoint {
    public var wifiAware: WAEndpoint? { _WARegistro.compartilhado.par(self)?.0 }

    public func wifiAware(port: NWEndpoint.Port) -> WAEndpoint? {
        guard let e = wifiAware else { return nil }
        return WAEndpoint(device: e.device, publicado: e._publicado, assinado: e._assinado, porta: port,
                          previsao: e.performanceForecast)
    }
}

extension NWError {
    public var wifiAware: WAError? {
        guard case .wifiAware(let c) = self else { return nil }
        return WAError(_codigo: c)
    }
}

// ---------------------------------------------------------------- WAPath

public struct WAPath: Sendable {
    public let endpoint: WAEndpoint
    public let durationActive: Duration

    internal init(endpoint: WAEndpoint, durationActive: Duration) {
        self.endpoint = endpoint
        self.durationActive = durationActive
    }
}

extension NWPath {
    /// o caminho só é Wi-Fi Aware quando o par remoto é um WAEndpoint encontrado pelo publicador ou pelo assinante
    public var wifiAware: WAPath? {
        get async throws {
            guard let r = remoteEndpoint, let (e, desde) = _WARegistro.compartilhado.par(r) else { return nil }
            return WAPath(endpoint: e, durationActive: ContinuousClock.now - desde)
        }
    }
}

// ---------------------------------------------------------------- dispositivos alvo

internal enum _WADispositivos: @unchecked Sendable {
    case todos
    case escolhidosPeloUsuario
    case lista(WAPairedDevice.Devices)
    case filtro(Predicate<WAPairedDevice>)

    func contem(_ d: WAPairedDevice) -> Bool {
        switch self {
        case .todos, .escolhidosPeloUsuario: return true
        case .lista(let l): return l[d.id] != nil
        case .filtro(let p): return (try? p.evaluate(d)) ?? false
        }
    }
}

// ---------------------------------------------------------------- WAPublisherListener

public struct WAPublisherListener: ListenerProvider, Sendable {
    internal let _acao: WAPublisherListener.Action
    internal let _duracao: Duration?

    internal init(acao: Action, duracao: Duration?) {
        _acao = acao
        _duracao = duracao
    }

    public var service: NWListener.Service { NWListener.Service(applicationService: _acao._servico?.name ?? "") }

    public func configureParameters(_ parameters: NWParameters) {
        parameters.wifiAware = _acao._caminho?._parametros ?? .defaults
    }

    public var isApplicationService: Bool { true }

    public struct Action: Sendable {
        internal let _servico: WAPublishableService?
        internal let _dispositivos: _WADispositivos
        internal let _caminho: WAPublisherListener.DatapathParameters?

        public static func connecting(to myPublishingService: WAPublishableService, from pairedDevices: WAPublisherListener.Devices,
                                      datapath wifiAware: WAPublisherListener.DatapathParameters? = nil) -> WAPublisherListener.Action {
            Action(_servico: myPublishingService, _dispositivos: pairedDevices._d, _caminho: wifiAware)
        }

        /// acrescenta pares a um publicador que já está no ar (o serviço é o dele)
        @available(iOS 26.4, *)
        public static func addingConnections(from pairedDevices: WAPublisherListener.Devices) -> WAPublisherListener.Action {
            Action(_servico: nil, _dispositivos: pairedDevices._d, _caminho: nil)
        }
    }

    public struct Devices: Sendable {
        internal let _d: _WADispositivos

        public static let allPairedDevices: WAPublisherListener.Devices = Devices(_d: .todos)
        public static let userSpecifiedDevices: WAPublisherListener.Devices = Devices(_d: .escolhidosPeloUsuario)

        public static func selected(_ pairedDevices: some Sequence<WAPairedDevice>) -> WAPublisherListener.Devices {
            var l: WAPairedDevice.Devices = [:]
            for d in pairedDevices { l[d.id] = d }
            return Devices(_d: .lista(l))
        }

        public static func selected(_ pairedDevices: WAPairedDevice.Devices) -> WAPublisherListener.Devices {
            Devices(_d: .lista(pairedDevices))
        }

        public static func matching(_ pairedDevicesFilter: Predicate<WAPairedDevice>) -> WAPublisherListener.Devices {
            Devices(_d: .filtro(pairedDevicesFilter))
        }
    }

    public struct DatapathParameters: Sendable {
        internal let _parametros: WAParameters

        public static let defaults: WAPublisherListener.DatapathParameters = DatapathParameters(_parametros: .defaults)
        public static let realtime: WAPublisherListener.DatapathParameters = DatapathParameters(_parametros: .realtime)
    }
}

extension ListenerProvider where Self == WAPublisherListener {
    public static func wifiAware(_ action: WAPublisherListener.Action, active requestedDuration: Duration? = nil) -> Self {
        WAPublisherListener(acao: action, duracao: requestedDuration)
    }
}

// ---------------------------------------------------------------- WASubscriberBrowser

public struct WASubscriberBrowser: BrowserProvider, Sendable {
    public typealias Endpoint = WAEndpoint

    internal let _acao: WASubscriberBrowser.Action
    internal let _duracao: Duration?

    internal init(acao: Action, duracao: Duration?) {
        _acao = acao
        _duracao = duracao
    }

    public func makeDescriptor() -> NWBrowser.Descriptor { .applicationService(name: _acao._servico.name) }

    /// só um resultado de um par encontrado no enlace NAN (e aceito pela lista de dispositivos) vira WAEndpoint
    public func makeEndpoint(from browseResult: NWBrowser.Result) throws -> WASubscriberBrowser.Endpoint? {
        guard let (e, _) = _WARegistro.compartilhado.par(browseResult.endpoint) else { return nil }
        guard _acao._dispositivos.contem(e.device) else { return nil }
        return e
    }

    public func configureParameters(_ parameters: NWParameters?) -> NWParameters {
        let p = parameters ?? NWParameters()
        p.wifiAware = .defaults
        return p
    }

    public struct Action: Sendable {
        internal let _servico: WASubscribableService
        internal let _dispositivos: _WADispositivos

        public static func connecting(to pairedDevices: WASubscriberBrowser.Devices,
                                      from mySubscribingService: WASubscribableService) -> WASubscriberBrowser.Action {
            Action(_servico: mySubscribingService, _dispositivos: pairedDevices._d)
        }
    }

    public struct Devices: Sendable {
        internal let _d: _WADispositivos

        public static let allPairedDevices: WASubscriberBrowser.Devices = Devices(_d: .todos)
        public static let userSpecifiedDevices: WASubscriberBrowser.Devices = Devices(_d: .escolhidosPeloUsuario)

        public static func selected(_ pairedDevices: some Sequence<WAPairedDevice>) -> WASubscriberBrowser.Devices {
            var l: WAPairedDevice.Devices = [:]
            for d in pairedDevices { l[d.id] = d }
            return Devices(_d: .lista(l))
        }

        public static func selected(_ pairedDevices: WAPairedDevice.Devices) -> WASubscriberBrowser.Devices {
            Devices(_d: .lista(pairedDevices))
        }

        public static func matching(_ pairedDevicesFilter: Predicate<WAPairedDevice>) -> WASubscriberBrowser.Devices {
            Devices(_d: .filtro(pairedDevicesFilter))
        }
    }
}

extension BrowserProvider where Self == WASubscriberBrowser {
    public static func wifiAware(_ action: WASubscriberBrowser.Action, active requestedDuration: Duration? = nil) -> Self {
        WASubscriberBrowser(acao: action, duracao: requestedDuration)
    }
}

// ---------------------------------------------------------------- segredo compartilhado

public struct WASharedSecret: Sendable, Equatable, Hashable {
    public let derivation: WASharedSecret.DerivationMethod
    public let data: Data

    internal init(derivation: DerivationMethod, data: Data) {
        self.derivation = derivation
        self.data = data
    }

    public struct DerivationMethod: Sendable, Equatable, Hashable {
        internal let _nome: String
        /// KDF sobre SHA-256 (o KDF de chave do pareamento NAN)
        public static let kdfHash256: WASharedSecret.DerivationMethod = DerivationMethod(_nome: "KDF-HASH-256")
    }

    /// o rótulo do protocolo que vai usar o segredo: até 255 bytes, não vazio
    public struct ProtocolName: Sendable, Equatable, Hashable {
        internal let _bytes: Data
        internal init(_bytes: Data) { self._bytes = _bytes }

        public static let tlsPSK: WASharedSecret.ProtocolName = ProtocolName(_bytes: Data("TLS-PSK".utf8))
        public static let ipsecPSK: WASharedSecret.ProtocolName = ProtocolName(_bytes: Data("IPsec-PSK".utf8))

        public init?(_ string: String) { self.init(Data(string.utf8)) }

        public init?(_ data: Data) {
            guard !data.isEmpty, data.count <= 255 else { return nil }
            _bytes = data
        }
    }

    /// o contexto da derivação: por padrão o bundle id do app, para apps diferentes não derivarem o mesmo segredo
    public struct Context: Sendable, Equatable, Hashable {
        internal let _bytes: Data
        internal init(_bytes: Data) { self._bytes = _bytes }

        public static let bundleID: WASharedSecret.Context =
            Context(_bytes: Data((Bundle.main.bundleIdentifier.map { _waStr($0) } ?? "").utf8))

        public init?(_ string: String) { self.init(Data(string.utf8)) }

        public init?(_ data: Data) {
            guard !data.isEmpty, data.count <= 255 else { return nil }
            _bytes = data
        }
    }
}

// ---------------------------------------------------------------- WAConnection

@_hasMissingDesignatedInitializers
public class WAConnection<ApplicationProtocol> where ApplicationProtocol: NetworkProtocolOptions {
    internal let _par: WAEndpoint

    internal init(par: WAEndpoint) { _par = par }

    /// o segredo sai da chave de pareamento (PMK) do par com o dispositivo; o mOS não tem pareamento NAN (não há
    /// rádio), então não há chave para derivar e a resposta é nil, como para um par sem chave
    public func deriveSharedSecret(for protocolName: WASharedSecret.ProtocolName, method: WASharedSecret.DerivationMethod,
                                   context: WASharedSecret.Context = .bundleID) async -> WASharedSecret? {
        _ = (protocolName, method, context)
        return nil
    }
}

extension NetworkConnection {
    /// a conexão é Wi-Fi Aware quando o par remoto é um WAEndpoint encontrado pelo publicador ou pelo assinante
    final public var wifiAware: WAConnection<ApplicationProtocol>? {
        guard let r = remoteEndpoint, let (e, _) = _WARegistro.compartilhado.par(r) else { return nil }
        return WAConnection(par: e)
    }
}
