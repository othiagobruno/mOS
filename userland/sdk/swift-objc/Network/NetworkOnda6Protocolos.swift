// mOS — overlay Swift do Network.framework, onda 6: a API nova de pilhas de protocolo em Swift (macOS 26/27).
// Os protocolos (NetworkProtocolOptions, OneToOneProtocol, StreamProtocol...), os construtores de pilha
// (ProtocolStackBuilder, ProtocolMetadataBuilder) e os tipos de valor de cada protocolo (TLS, TCP, QUIC,
// QUICStream, QUICDatagram, DTLS, UDP, IP, TLV, Coder, WebSocket, Framer). Cada tipo guarda a configuração e,
// na montagem (_NWMontagem), vira o NWProtocol*.Options clássico deste overlay (NWProtocols.swift), que por sua
// vez é o nw_protocol_options_t do libSystem (nwnet.c). TLV e Coder não têm protocolo nw por baixo: o enquadramento
// é feito aqui, na conexão (NetworkOnda6Conexao.swift). Declarações do Network.swiftinterface do SDK.
import Dispatch
import Foundation

// ---------------------------------------------------------------- inteiros de rede

public protocol NetworkFixedWidthInteger: FixedWidthInteger {
    init(bigEndian: Self)
    var bigEndian: Self { get }
}

extension UInt8: NetworkFixedWidthInteger {}
extension UInt16: NetworkFixedWidthInteger {}
extension UInt32: NetworkFixedWidthInteger {}
extension UInt64: NetworkFixedWidthInteger {}
extension Int8: NetworkFixedWidthInteger {}
extension Int16: NetworkFixedWidthInteger {}
extension Int32: NetworkFixedWidthInteger {}
extension Int64: NetworkFixedWidthInteger {}

/// bytes em ordem de rede (big-endian) de um inteiro, e o caminho de volta
internal func _nwBytesDeRede<V: FixedWidthInteger>(_ v: V) -> Data {
    withUnsafeBytes(of: v.bigEndian) { Data($0) }
}

internal func _nwInteiroDeRede<V: FixedWidthInteger>(_ d: Data, as: V.Type) -> V {
    var x = V.zero
    for b in d { x = (x << 8) | V(truncatingIfNeeded: b) }
    return x
}

// ---------------------------------------------------------------- metadados

/// os metadados de cada protocolo viram um NWConnection.ContentContext para o envio e voltam dele na recepção;
/// um tipo de fora do módulo cai na implementação padrão (contexto padrão, sem metadados)
public protocol NetworkMetadataProtocol {
    func toContentContext() -> NWConnection.ContentContext
    static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> Self?
}

extension NetworkMetadataProtocol {
    public func toContentContext() -> NWConnection.ContentContext { .defaultMessage }
    public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> Self? { nil }
}

/// o contexto de envio com os metadados nw pedidos pelo app (o ProtocolMetadataBuilder) e a marca de fim
internal func _nwContexto(_ outros: [NWProtocolMetadata], final: Bool) -> NWConnection.ContentContext {
    if outros.isEmpty { return final ? .finalMessage : .defaultMessage }
    return NWConnection.ContentContext(identifier: final ? "final_send" : "default_message", isFinal: final, metadata: outros)
}

internal func _nwOutros(_ c: NWConnection.ContentContext?) -> [NWProtocolMetadata] { c?.protocolMetadata ?? [] }

// ---------------------------------------------------------------- os protocolos

public protocol NetworkProtocolOptions {
    associatedtype BelowProtocol
    associatedtype ProtocolStorage: ConnectionStorage = DefaultProtocolStorage
    associatedtype Metadata: NetworkMetadataProtocol
    typealias Message<T> = (content: T, metadata: Self.Metadata)
}

public protocol ConnectionStorage {
    init()
}

public struct DefaultProtocolStorage: ConnectionStorage, Sendable {
    public init() {}
}

public protocol OneToOneProtocol: NetworkProtocolOptions {}

public protocol MultiplexProtocol: NetworkProtocolOptions {}

public protocol StreamProtocol: OneToOneProtocol {}

public protocol MessageProtocol: OneToOneProtocol {
    associatedtype ContentType
    associatedtype LegacyMessage
}

public protocol DatagramProtocol: MessageProtocol {}

@resultBuilder
public struct ProtocolStackBuilder<ApplicationProtocol, each P> where ApplicationProtocol: NetworkProtocolOptions, repeat each P: NetworkProtocolOptions {
    public static func buildBlock(_ applicationProtocol: ApplicationProtocol, _ belowProtocols: repeat each P) -> (ApplicationProtocol, repeat each P) {
        (applicationProtocol, repeat each belowProtocols)
    }
}

@resultBuilder
public struct ProtocolMetadataBuilder {
    public static func buildBlock(_ metadata: NWProtocolMetadata...) -> [NWProtocolMetadata] { metadata }
    /// o valor padrão `{[]}` dos parâmetros `metadata:` passa por aqui quando o construtor é aplicado a ele
    public static func buildBlock(_ components: [NWProtocolMetadata]) -> [NWProtocolMetadata] { components }
}

// ---------------------------------------------------------------- montagem da pilha

/// um degrau da pilha: põe as próprias opções nw na montagem e chama o degrau de baixo
internal protocol _NWElementoPilha {
    func _montar(_ m: inout _NWMontagem)
}

/// a pilha em montagem: protocolos de aplicação do mais alto para o mais baixo, o transporte e o IP
internal struct _NWMontagem {
    internal enum Transporte {
        case nenhum
        case tcp(NWProtocolTCP.Options)
        case udp(NWProtocolUDP.Options)
        case quic(NWProtocolQUIC.Options)
    }

    internal var aplicacao: [NWProtocolOptions] = []
    internal var transporte: Transporte = .nenhum
    internal var ip: IP? = nil

    /// o construtor de pilha devolve um protocolo só ou uma tupla deles (o de cima primeiro)
    internal static func elementos(_ valor: Any) -> [Any] {
        let m = Mirror(reflecting: valor)
        if m.displayStyle == .tuple { return m.children.map { $0.value } }
        return [valor]
    }

    internal static func parametros(de valor: Any, iniciais: NWParameters?) -> NWParameters {
        var m = _NWMontagem()
        for e in elementos(valor) { (e as? _NWElementoPilha)?._montar(&m) }
        return m.parametros(iniciais: iniciais)
    }

    internal func parametros(iniciais: NWParameters?) -> NWParameters {
        let p: NWParameters
        if let base = iniciais {
            p = base.copy()
            switch transporte {
            case .tcp(let o): p.defaultProtocolStack.transportProtocol = o
            case .udp(let o): p.defaultProtocolStack.transportProtocol = o
            case .quic(let o): p.defaultProtocolStack.transportProtocol = o
            case .nenhum: break
            }
        } else {
            switch transporte {
            case .tcp(let o): p = NWParameters(tls: nil, tcp: o)
            case .udp(let o): p = NWParameters(dtls: nil, udp: o)
            case .quic(let o): p = NWParameters(quic: o)
            case .nenhum: p = NWParameters(tls: nil, tcp: NWProtocolTCP.Options())
            }
        }
        if !aplicacao.isEmpty { p.defaultProtocolStack.applicationProtocols = aplicacao }
        if let ip { p.defaultProtocolStack.internetProtocol = ip._opcoes() }
        return p
    }
}

// ---------------------------------------------------------------- segurança (TLS, DTLS, QUIC)

/// a configuração sec_protocol_options_* comum ao TLS, ao DTLS e ao TLS do QUIC
internal struct _NWSegurancaTLS {
    internal var identidade: sec_identity_t? = nil
    internal var validador: (@isolated(any) @Sendable (sec_protocol_metadata_t, sec_trust_t) async -> Bool)? = nil
    /// 0 nenhuma, 1 opcional, 2 obrigatória; nil deixa o padrão do libSystem
    internal var autenticacao: Int? = nil
    internal var alpn: [String] = []
    internal var suites: [tls_ciphersuite_t] = []
    internal var grupos: [tls_ciphersuite_group_t] = []
    internal var dadosAntecipados: Bool? = nil
    internal var tickets: Bool? = nil
    internal var minimo: tls_protocol_version_t? = nil
    internal var maximo: tls_protocol_version_t? = nil

    internal func aplicar(_ s: sec_protocol_options_t) {
        if let i = identidade { sec_protocol_options_set_local_identity(s, i) }
        if let v = validador {
            // o bloco de verificação do Security responde por um bloco de conclusão; o validador Swift é async
            sec_protocol_options_set_verify_block(s, { metadados, confianca, concluir in
                Task { concluir(await v(metadados, confianca)) }
            }, DispatchQueue.global())
        }
        switch autenticacao {
        case 0?: sec_protocol_options_set_peer_authentication_required(s, false)
        case 1?: sec_protocol_options_set_peer_authentication_optional(s, true)
        case 2?: sec_protocol_options_set_peer_authentication_required(s, true)
        default: break
        }
        for p in alpn { mos_nw_sec_add_alpn(s, p) }
        for c in suites { sec_protocol_options_append_tls_ciphersuite(s, c) }
        for g in grupos { sec_protocol_options_append_tls_ciphersuite_group(s, g) }
        if let d = dadosAntecipados { sec_protocol_options_set_tls_early_data_enabled(s, d) }
        if let t = tickets { sec_protocol_options_set_tls_tickets_enabled(s, t) }
        if let v = minimo { sec_protocol_options_set_min_tls_protocol_version(s, v) }
        if let v = maximo { sec_protocol_options_set_max_tls_protocol_version(s, v) }
    }
}

// ---------------------------------------------------------------- QUICDatagram

public struct QUICDatagram: DatagramProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: false) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> QUICDatagram.Metadata? {
            Metadata(other: _nwOutros(context))
        }
    }

    internal init() {}

    public typealias ContentType = Data
    public typealias BelowProtocol = Void
    public typealias LegacyMessage = (content: Data, metadata: [NWProtocolMetadata]?)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

// ---------------------------------------------------------------- TLS

public struct TLS: StreamProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let endOfStream: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: endOfStream) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> TLS.Metadata? {
            Metadata(endOfStream: isComplete, other: _nwOutros(context))
        }
    }

    internal var _tcp = TCP()
    internal var _seg = _NWSegurancaTLS()

    public init() {}

    public init(@ProtocolStackBuilder<TCP> _ builder: () -> TCP) { _tcp = builder() }

    public func localIdentity(_ identity: sec_identity_t) -> TLS {
        var c = self
        c._seg.identidade = identity
        return c
    }

    public func certificateValidator(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (sec_protocol_metadata_t, sec_trust_t) async -> Bool) -> TLS {
        var c = self
        c._seg.validador = handler
        return c
    }

    public enum PeerAuthentication {
        case none
        case optional
        case required

        internal var _codigo: Int {
            switch self {
            case .none: return 0
            case .optional: return 1
            case .required: return 2
            }
        }
    }

    public func peerAuthentication(_ preference: TLS.PeerAuthentication) -> TLS {
        var c = self
        c._seg.autenticacao = preference._codigo
        return c
    }

    public func applicationProtocols(_ protocols: [String]) -> TLS {
        var c = self
        c._seg.alpn = protocols
        return c
    }

    public func cipherSuites(_ suites: [tls_ciphersuite_t]) -> TLS {
        var c = self
        c._seg.suites = suites
        return c
    }

    public func cipherSuiteGroups(_ groups: [tls_ciphersuite_group_t]) -> TLS {
        var c = self
        c._seg.grupos = groups
        return c
    }

    public func earlyDataEnabled(_ enabled: Bool) -> TLS {
        var c = self
        c._seg.dadosAntecipados = enabled
        return c
    }

    public func ticketsEnabled(_ enabled: Bool) -> TLS {
        var c = self
        c._seg.tickets = enabled
        return c
    }

    public func version(min: tls_protocol_version_t? = nil, max: tls_protocol_version_t? = nil) -> TLS {
        var c = self
        if let min { c._seg.minimo = min }
        if let max { c._seg.maximo = max }
        return c
    }

    /// indisponível no SDK (precisa de mínimo ou máximo); sem limites, a configuração fica como está
    @available(*, unavailable, message: "Pass a minimum or maximum version")
    public func version() -> TLS { self }

    public typealias BelowProtocol = TCP
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension TLS.PeerAuthentication: Equatable {}
extension TLS.PeerAuthentication: Hashable {}

extension TLS: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) {
        let o = NWProtocolTLS.Options()
        _seg.aplicar(o.securityProtocolOptions)
        m.aplicacao.append(o)
        _tcp._montar(&m)
    }
}

// ---------------------------------------------------------------- TCP

public struct TCP: StreamProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let endOfStream: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: endOfStream) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> TCP.Metadata? {
            Metadata(endOfStream: isComplete, other: _nwOutros(context))
        }
    }

    internal var _ip = IP()
    internal var _noDelay: Bool? = nil
    internal var _noPush: Bool? = nil
    internal var _noOptions: Bool? = nil
    internal var _keepalive: (idle: UInt32, count: UInt32, interval: UInt32)? = nil
    internal var _mss: UInt32? = nil
    internal var _connectionTimeout: UInt32? = nil
    internal var _persistTimeout: UInt32? = nil
    internal var _dropTime: UInt32? = nil
    internal var _finDrop: Bool? = nil
    internal var _noAckStretch: Bool? = nil
    internal var _noECN: Bool? = nil
    internal var _fastOpen: Bool? = nil

    public init() {}

    public init(@ProtocolStackBuilder<IP> _ builder: () -> IP) { _ip = builder() }

    public func noDelay(_ noDelay: Bool) -> TCP {
        var c = self
        c._noDelay = noDelay
        return c
    }

    public func noPush(_ noPush: Bool) -> TCP {
        var c = self
        c._noPush = noPush
        return c
    }

    public func noOptions(_ noOptions: Bool) -> TCP {
        var c = self
        c._noOptions = noOptions
        return c
    }

    public func keepalive(idleTimeInSeconds: UInt32, count: UInt32, intervalInSeconds: UInt32) -> TCP {
        var c = self
        c._keepalive = (idle: idleTimeInSeconds, count: count, interval: intervalInSeconds)
        return c
    }

    public func maximumSegmentSize(_ bytes: UInt32) -> TCP {
        var c = self
        c._mss = bytes
        return c
    }

    public func connectionTimeout(_ timeout: UInt32) -> TCP {
        var c = self
        c._connectionTimeout = timeout
        return c
    }

    public func persistTimeout(_ timeout: UInt32) -> TCP {
        var c = self
        c._persistTimeout = timeout
        return c
    }

    public func retransmitConnectionDropTime(_ timeout: UInt32) -> TCP {
        var c = self
        c._dropTime = timeout
        return c
    }

    public func retransmitFinDrop(_ drop: Bool) -> TCP {
        var c = self
        c._finDrop = drop
        return c
    }

    public func ackStretchingDisabled(_ disableAckStretching: Bool) -> TCP {
        var c = self
        c._noAckStretch = disableAckStretching
        return c
    }

    public func ecnDisabled(_ disableECN: Bool) -> TCP {
        var c = self
        c._noECN = disableECN
        return c
    }

    public func fastOpenAllowed(_ allowed: Bool) -> TCP {
        var c = self
        c._fastOpen = allowed
        return c
    }

    public typealias BelowProtocol = IP
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension TCP: _NWElementoPilha {
    internal func _opcoes() -> NWProtocolTCP.Options {
        let o = NWProtocolTCP.Options()
        if let v = _noDelay { o.noDelay = v }
        if let v = _noPush { o.noPush = v }
        if let v = _noOptions { o.noOptions = v }
        if let k = _keepalive {
            o.enableKeepalive = true
            o.keepaliveIdle = Int(k.idle)
            o.keepaliveCount = Int(k.count)
            o.keepaliveInterval = Int(k.interval)
        }
        if let v = _mss { o.maximumSegmentSize = Int(v) }
        if let v = _connectionTimeout { o.connectionTimeout = Int(v) }
        if let v = _persistTimeout { o.persistTimeout = Int(v) }
        if let v = _dropTime { o.connectionDropTime = Int(v) }
        if let v = _finDrop { o.retransmitFinDrop = v }
        if let v = _noAckStretch { o.disableAckStretching = v }
        if let v = _noECN { o.disableECN = v }
        if let v = _fastOpen { o.enableFastOpen = v }
        return o
    }

    internal func _montar(_ m: inout _NWMontagem) {
        m.transporte = .tcp(_opcoes())
        _ip._montar(&m)
    }
}

// ---------------------------------------------------------------- QUIC

public struct QUIC: MultiplexProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public func toContentContext() -> NWConnection.ContentContext { .defaultMessage }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> QUIC.Metadata? {
            Metadata()
        }
    }

    internal var _alpn: [String]
    internal var _udp = UDP()
    internal var _seg = _NWSegurancaTLS()
    internal var _idleTimeout: Int? = nil
    internal var _maxUDPPayloadSize: Int? = nil
    internal var _initialMaxData: Int? = nil
    internal var _maxStreamDataBidiRemote: Int? = nil
    internal var _maxStreamDataBidiLocal: Int? = nil
    internal var _maxStreamDataUni: Int? = nil
    internal var _maxStreamsBidi: Int? = nil
    internal var _maxStreamsUni: Int? = nil
    internal var _maxDatagramFrameSize: Int? = nil

    public init(alpn: [String]) { _alpn = alpn }

    public init(alpn: [String], @ProtocolStackBuilder<UDP> _ builder: () -> UDP) {
        _alpn = alpn
        _udp = builder()
    }

    public struct ProtocolStorage: ConnectionStorage {
        public init() {}
    }

    public func idleTimeout(_ timeout: Int) -> QUIC {
        var c = self
        c._idleTimeout = timeout
        return c
    }

    public func maxUDPPayloadSize(_ size: Int) -> QUIC {
        var c = self
        c._maxUDPPayloadSize = size
        return c
    }

    public func initialMaxData(_ initialMaxData: Int) -> QUIC {
        var c = self
        c._initialMaxData = initialMaxData
        return c
    }

    public func initialMaxStreamDataBidirectionalRemote(_ initialMaxStreamDataBidiRemote: Int) -> QUIC {
        var c = self
        c._maxStreamDataBidiRemote = initialMaxStreamDataBidiRemote
        return c
    }

    public func initialMaxStreamDataBidirectionalLocal(_ initialMaxStreamDataBidiLocal: Int) -> QUIC {
        var c = self
        c._maxStreamDataBidiLocal = initialMaxStreamDataBidiLocal
        return c
    }

    public func initialMaxStreamDataUnidirectional(_ initialMaxStreamDataUni: Int) -> QUIC {
        var c = self
        c._maxStreamDataUni = initialMaxStreamDataUni
        return c
    }

    public func initialMaxBidirectionalStreams(_ initialMaxStreamsBidi: Int) -> QUIC {
        var c = self
        c._maxStreamsBidi = initialMaxStreamsBidi
        return c
    }

    public func initialMaxUnidirectionalStreams(_ initialMaxStreamDataUni: Int) -> QUIC {
        var c = self
        c._maxStreamsUni = initialMaxStreamDataUni
        return c
    }

    public func maxDatagramFrameSize(_ size: Int) -> QUIC {
        var c = self
        c._maxDatagramFrameSize = size
        return c
    }

    public var tls: QUIC.TLS { QUIC.TLS(_quic: self) }

    /// o TLS embutido do QUIC: cada ajuste devolve o QUIC com a configuração de segurança mudada
    public struct TLS {
        internal let _quic: QUIC

        public func localIdentity(_ identity: sec_identity_t) -> QUIC {
            var q = _quic
            q._seg.identidade = identity
            return q
        }

        public func certificateValidator(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (sec_protocol_metadata_t, sec_trust_t) async -> Bool) -> QUIC {
            var q = _quic
            q._seg.validador = handler
            return q
        }

        public func peerAuthentication(_ preference: Network.TLS.PeerAuthentication) -> QUIC {
            var q = _quic
            q._seg.autenticacao = preference._codigo
            return q
        }

        public func cipherSuites(_ suites: [tls_ciphersuite_t]) -> QUIC {
            var q = _quic
            q._seg.suites = suites
            return q
        }

        public func ciphersuiteGroups(_ groups: [tls_ciphersuite_group_t]) -> QUIC {
            var q = _quic
            q._seg.grupos = groups
            return q
        }
    }

    public typealias BelowProtocol = UDP
}

extension QUIC: _NWElementoPilha {
    internal func _opcoes() -> NWProtocolQUIC.Options {
        let o = NWProtocolQUIC.Options(alpn: _alpn)
        if let v = _idleTimeout { o.idleTimeout = v }
        if let v = _maxUDPPayloadSize { o.maxUDPPayloadSize = v }
        if let v = _initialMaxData { o.initialMaxData = v }
        if let v = _maxStreamDataBidiRemote { o.initialMaxStreamDataBidirectionalRemote = v }
        if let v = _maxStreamDataBidiLocal { o.initialMaxStreamDataBidirectionalLocal = v }
        if let v = _maxStreamDataUni { o.initialMaxStreamDataUnidirectional = v }
        if let v = _maxStreamsBidi { o.initialMaxStreamsBidirectional = v }
        if let v = _maxStreamsUni { o.initialMaxStreamsUnidirectional = v }
        if let v = _maxDatagramFrameSize { o.maxDatagramFrameSize = v }
        _seg.aplicar(o.securityProtocolOptions)
        return o
    }

    /// o QUIC é o transporte da pilha nw; o UDP de baixo só contribui com o IP
    internal func _montar(_ m: inout _NWMontagem) {
        m.transporte = .quic(_opcoes())
        _udp._ip._montar(&m)
    }
}

// ---------------------------------------------------------------- QUICStream

public struct QUICStream: StreamProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let endOfStream: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: endOfStream) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> QUICStream.Metadata? {
            Metadata(endOfStream: isComplete, other: _nwOutros(context))
        }
    }

    public enum Directionality: Equatable {
        case unidirectional
        case bidirectional
    }

    public enum Initiator: Equatable {
        case client
        case server
    }

    internal init() {}

    public typealias BelowProtocol = Void
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension QUICStream.Directionality: Hashable {}
extension QUICStream.Initiator: Hashable {}

// ---------------------------------------------------------------- DTLS

public struct DTLS: DatagramProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: false) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> DTLS.Metadata? {
            Metadata(other: _nwOutros(context))
        }
    }

    internal var _udp = UDP()
    internal var _seg = _NWSegurancaTLS()

    public init() {}

    public init(@ProtocolStackBuilder<UDP> _ builder: () -> UDP) { _udp = builder() }

    public func localIdentity(_ identity: sec_identity_t) -> DTLS {
        var c = self
        c._seg.identidade = identity
        return c
    }

    public func certificateValidator(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (sec_protocol_metadata_t, sec_trust_t) async -> Bool) -> DTLS {
        var c = self
        c._seg.validador = handler
        return c
    }

    public enum PeerAuthentication {
        case none
        case optional
        case required

        internal var _codigo: Int {
            switch self {
            case .none: return 0
            case .optional: return 1
            case .required: return 2
            }
        }
    }

    public func peerAuthentication(_ preference: DTLS.PeerAuthentication) -> DTLS {
        var c = self
        c._seg.autenticacao = preference._codigo
        return c
    }

    public func applicationProtocols(_ protocols: [String]) -> DTLS {
        var c = self
        c._seg.alpn = protocols
        return c
    }

    public func cipherSuites(_ suites: [tls_ciphersuite_t]) -> DTLS {
        var c = self
        c._seg.suites = suites
        return c
    }

    public func cipherSuiteGroups(_ groups: [tls_ciphersuite_group_t]) -> DTLS {
        var c = self
        c._seg.grupos = groups
        return c
    }

    public func earlyDataEnabled(_ enabled: Bool) -> DTLS {
        var c = self
        c._seg.dadosAntecipados = enabled
        return c
    }

    public func ticketsEnabled(_ enabled: Bool) -> DTLS {
        var c = self
        c._seg.tickets = enabled
        return c
    }

    public func version(min: tls_protocol_version_t? = nil, max: tls_protocol_version_t? = nil) -> DTLS {
        var c = self
        if let min { c._seg.minimo = min }
        if let max { c._seg.maximo = max }
        return c
    }

    /// indisponível no SDK (precisa de mínimo ou máximo); sem limites, a configuração fica como está
    @available(*, unavailable, message: "Pass a minimum or maximum version")
    public func version() -> DTLS { self }

    public typealias BelowProtocol = UDP
    public typealias ContentType = Data
    public typealias LegacyMessage = (content: Data, metadata: [NWProtocolMetadata]?)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension DTLS.PeerAuthentication: Equatable {}
extension DTLS.PeerAuthentication: Hashable {}

extension DTLS: _NWElementoPilha {
    /// DTLS no nw é o TLS por cima do UDP (nw_parameters_create_secure_udp)
    internal func _montar(_ m: inout _NWMontagem) {
        let o = NWProtocolTLS.Options()
        _seg.aplicar(o.securityProtocolOptions)
        m.aplicacao.append(o)
        _udp._montar(&m)
    }
}

// ---------------------------------------------------------------- UDP

public struct UDP: DatagramProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: false) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> UDP.Metadata? {
            Metadata(other: _nwOutros(context))
        }
    }

    public typealias ContentType = Data

    internal var _ip = IP()
    internal var _noChecksum: Bool? = nil

    public init() {}

    public init(@ProtocolStackBuilder<IP> _ builder: () -> IP) { _ip = builder() }

    public func noChecksumPreferred(_ noChecksum: Bool) -> UDP {
        var c = self
        c._noChecksum = noChecksum
        return c
    }

    public typealias BelowProtocol = IP
    public typealias LegacyMessage = (content: Data, metadata: [NWProtocolMetadata]?)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension UDP: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) {
        let o = NWProtocolUDP.Options()
        if let v = _noChecksum { o.preferNoChecksum = v }
        m.transporte = .udp(o)
        _ip._montar(&m)
    }
}

// ---------------------------------------------------------------- IP

public struct IP: NetworkProtocolOptions {
    public struct Metadata: NetworkMetadataProtocol {
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: false) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> IP.Metadata? {
            Metadata(other: _nwOutros(context))
        }
    }

    internal var _version = NWProtocolIP.Options.Version.any
    internal var _hopLimit: UInt8? = nil
    internal var _minimumMTU = false
    internal var _noFragment = false
    internal var _receiveTime = false
    internal var _preference = NWProtocolIP.Options.AddressPreference.default
    internal var _noMulticastLoopback = false

    public init() {}

    public func version(_ version: NWProtocolIP.Options.Version) -> IP {
        var c = self
        c._version = version
        return c
    }

    public func hopLimit(_ limit: UInt8) -> IP {
        var c = self
        c._hopLimit = limit
        return c
    }

    public func minimumMTU(_ useMinimumMTU: Bool) -> IP {
        var c = self
        c._minimumMTU = useMinimumMTU
        return c
    }

    public func fragmentationDisabled(_ dontFragment: Bool) -> IP {
        var c = self
        c._noFragment = dontFragment
        return c
    }

    public func receiveTimeCalculated(_ calculateReceiveTime: Bool) -> IP {
        var c = self
        c._receiveTime = calculateReceiveTime
        return c
    }

    public func localAddressPreference(_ preference: NWProtocolIP.Options.AddressPreference) -> IP {
        var c = self
        c._preference = preference
        return c
    }

    public func multicastLoopbackDisabled(_ disableMulticastLoopback: Bool) -> IP {
        var c = self
        c._noMulticastLoopback = disableMulticastLoopback
        return c
    }

    public typealias BelowProtocol = Void
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension IP: _NWElementoPilha {
    /// um NWProtocolIP.Options solto: ProtocolStack.internetProtocol copia os valores dele para o IP fixo da pilha
    internal func _opcoes() -> NWProtocolIP.Options {
        let o = NWProtocolIP.Options(_nw: nil)
        o.version = _version
        if let h = _hopLimit { o.hopLimit = h }
        o.useMinimumMTU = _minimumMTU
        o.disableFragmentation = _noFragment
        o.shouldCalculateReceiveTime = _receiveTime
        o.localAddressPreference = _preference
        o.disableMulticastLoopback = _noMulticastLoopback
        return o
    }

    internal func _montar(_ m: inout _NWMontagem) { m.ip = self }
}

// ---------------------------------------------------------------- TLV

/// tipo-comprimento-valor: o cabeçalho (tipo e comprimento em ordem de rede, 4 + 4 bytes por padrão ou o tamanho dos
/// inteiros dados no init) vai antes de cada mensagem; sobre um fluxo ele delimita as mensagens, sobre datagramas
/// cada datagrama leva uma mensagem
public struct TLV: MessageProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let type: Int
        public let length: Int
        public let isComplete: Bool
        public let lastMessage: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: lastMessage) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> TLV.Metadata? {
            Metadata(type: 0, length: 0, isComplete: isComplete, lastMessage: context?.isFinal ?? false, other: _nwOutros(context))
        }
    }

    internal var _abaixo: _NWElementoPilha?
    internal var _sobreFluxo: Bool
    internal var _bytesTipo = 4
    internal var _bytesComprimento = 4

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = true
    }

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: MessageProtocol {
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = false
    }

    public init<T, L, BelowProtocol>(type: T.Type, length: L.Type, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where T: Sendable, T: UnsignedInteger, L: Sendable, L: UnsignedInteger, BelowProtocol: StreamProtocol {
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = true
        _bytesTipo = MemoryLayout<T>.size
        _bytesComprimento = MemoryLayout<L>.size
    }

    public init<T, L, BelowProtocol>(type: T.Type, length: L.Type, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where T: Sendable, T: UnsignedInteger, L: Sendable, L: UnsignedInteger, BelowProtocol: MessageProtocol {
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = false
        _bytesTipo = MemoryLayout<T>.size
        _bytesComprimento = MemoryLayout<L>.size
    }

    public typealias BelowProtocol = any NetworkProtocolOptions
    public typealias ContentType = Data
    public typealias LegacyMessage = (type: Int, content: Data, metadata: [NWProtocolMetadata]?, isFinal: Bool)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension TLV: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) { _abaixo?._montar(&m) }

    /// inteiro sem sinal de `bytes` bytes em ordem de rede
    internal static func _campo(_ v: UInt64, bytes: Int) -> Data {
        var d = Data(count: bytes)
        var x = v
        for i in (0..<bytes).reversed() {
            d[i] = UInt8(truncatingIfNeeded: x)
            x >>= 8
        }
        return d
    }

    internal static func _ler(_ d: Data) -> UInt64 {
        var x: UInt64 = 0
        for b in d { x = (x << 8) | UInt64(b) }
        return x
    }
}

// ---------------------------------------------------------------- Coder

/// valores Codable: sobre um fluxo cada valor codificado vai precedido do tamanho (4 bytes em ordem de rede);
/// sobre datagramas, um valor por datagrama
public struct Coder<Sending, Receiving, CoderType>: MessageProtocol where Sending: Encodable, Receiving: Decodable, CoderType: NetworkCoder {
    public struct Metadata: NetworkMetadataProtocol {
        public let isComplete: Bool
        public let lastMessage: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext { _nwContexto(other, final: lastMessage) }
        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> Coder<Sending, Receiving, CoderType>.Metadata? {
            Metadata(isComplete: isComplete, lastMessage: context?.isFinal ?? false, other: _nwOutros(context))
        }
    }

    public typealias ContentType = Receiving

    internal let _coder: CoderType
    internal var _abaixo: _NWElementoPilha?
    internal var _sobreFluxo: Bool

    public init<BelowProtocol>(sending: Sending.Type, receiving: Receiving.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = true
    }

    public init<BelowProtocol>(sending: Sending.Type, receiving: Receiving.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: DatagramProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = false
    }

    public init<BelowProtocol>(receiving: Receiving.Type, sending: Sending.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = true
    }

    public init<BelowProtocol>(receiving: Receiving.Type, sending: Sending.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: DatagramProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = false
    }

    public typealias BelowProtocol = any NetworkProtocolOptions
    public typealias LegacyMessage = (content: Coder<Sending, Receiving, CoderType>.ContentType, metadata: [NWProtocolMetadata]?, isFinal: Bool)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension Coder where Sending: Decodable, Sending == Receiving {
    public init<BelowProtocol>(_ type: Sending.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = true
    }

    public init<BelowProtocol>(_ type: Sending.Type, using: CoderType, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: DatagramProtocol {
        _coder = using
        _abaixo = builder() as? _NWElementoPilha
        _sobreFluxo = false
    }
}

extension Coder: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) { _abaixo?._montar(&m) }
}

// ---------------------------------------------------------------- WebSocket

public struct WebSocket: MessageProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let opcode: NWProtocolWebSocket.Opcode
        public let closeCode: NWProtocolWebSocket.CloseCode?
        public let isComplete: Bool
        public let lastMessage: Bool
        public let other: [NWProtocolMetadata]

        public func toContentContext() -> NWConnection.ContentContext {
            let ws = NWProtocolWebSocket.Metadata(opcode: opcode)
            if let c = closeCode { ws.closeCode = c }
            var md: [NWProtocolMetadata] = [ws]
            md.append(contentsOf: other.filter { !($0 is NWProtocolWebSocket.Metadata) })
            return NWConnection.ContentContext(identifier: "websocket", isFinal: lastMessage, metadata: md)
        }

        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> WebSocket.Metadata? {
            let ws = context?.protocolMetadata(definition: NWProtocolWebSocket.definition) as? NWProtocolWebSocket.Metadata
            let op = ws?.opcode ?? .binary
            return Metadata(opcode: op, closeCode: op == .close ? ws?.closeCode : nil, isComplete: isComplete,
                            lastMessage: context?.isFinal ?? false, other: _nwOutros(context))
        }
    }

    internal var _abaixo: _NWElementoPilha?
    internal var _cabecalhos: [(name: String, value: String)] = []
    internal var _subprotocolos: [String] = []
    internal var _autoPong: Bool? = nil
    internal var _semHandshake: Bool? = nil
    internal var _tamanhoMaximo: Int? = nil

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        _abaixo = builder() as? _NWElementoPilha
    }

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: MessageProtocol {
        _abaixo = builder() as? _NWElementoPilha
    }

    public func additionalHeaders(_ headers: [(name: String, value: String)]) -> WebSocket {
        var c = self
        c._cabecalhos = headers
        return c
    }

    public func subprotocols(_ subprotocols: [String]) -> WebSocket {
        var c = self
        c._subprotocolos = subprotocols
        return c
    }

    public func autoReplyPing(_ reply: Bool) -> WebSocket {
        var c = self
        c._autoPong = reply
        return c
    }

    public func skipHandshake(_ skip: Bool) -> WebSocket {
        var c = self
        c._semHandshake = skip
        return c
    }

    public func maximumMessageSize(_ size: Int) -> WebSocket {
        var c = self
        c._tamanhoMaximo = size
        return c
    }

    public typealias BelowProtocol = any NetworkProtocolOptions
    public typealias ContentType = Data
    public typealias LegacyMessage = (type: NWProtocolWebSocket.Opcode, content: Data, metadata: [NWProtocolMetadata]?, isFinal: Bool)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension WebSocket: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) {
        let o = NWProtocolWebSocket.Options()
        if !_cabecalhos.isEmpty { o.setAdditionalHeaders(_cabecalhos) }
        if !_subprotocolos.isEmpty { o.setSubprotocols(_subprotocolos) }
        if let v = _autoPong { o.autoReplyPing = v }
        if let v = _semHandshake { o.skipHandshake = v }
        if let v = _tamanhoMaximo { o.maximumMessageSize = v }
        m.aplicacao.append(o)
        _abaixo?._montar(&m)
    }
}

// ---------------------------------------------------------------- Framer

public protocol FramerProtocol {
    static var definition: NWProtocolFramer.Definition { get }
}

public struct Framer<T>: MessageProtocol where T: FramerProtocol {
    public struct Metadata: NetworkMetadataProtocol {
        public let framer: NWProtocolFramer.Message
        public let isComplete: Bool
        public let lastMessage: Bool
        public let other: [NWProtocolMetadata]

        public init(framer: NWProtocolFramer.Message, isComplete: Bool, lastMessage: Bool, other: [NWProtocolMetadata]?) {
            self.framer = framer
            self.isComplete = isComplete
            self.lastMessage = lastMessage
            self.other = other ?? []
        }

        public func toContentContext() -> NWConnection.ContentContext {
            var md: [NWProtocolMetadata] = [framer]
            md.append(contentsOf: other.filter { $0 !== framer })
            return NWConnection.ContentContext(identifier: "framer", isFinal: lastMessage, metadata: md)
        }

        public static func fromContentContext(context: NWConnection.ContentContext?, isComplete: Bool) -> Framer<T>.Metadata? {
            let msg = (context?.protocolMetadata(definition: T.definition) as? NWProtocolFramer.Message)
                ?? NWProtocolFramer.Message(definition: T.definition)
            return Metadata(framer: msg, isComplete: isComplete, lastMessage: context?.isFinal ?? false, other: _nwOutros(context))
        }
    }

    public typealias ContentType = Data

    public var options: NWProtocolFramer.Options
    internal var _abaixo: _NWElementoPilha?

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        options = NWProtocolFramer.Options(definition: T.definition)
        _abaixo = builder() as? _NWElementoPilha
    }

    public init<BelowProtocol>(@ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: MessageProtocol {
        options = NWProtocolFramer.Options(definition: T.definition)
        _abaixo = builder() as? _NWElementoPilha
    }

    public init<BelowProtocol>(using framer: T.Type, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: StreamProtocol {
        options = NWProtocolFramer.Options(definition: framer.definition)
        _abaixo = builder() as? _NWElementoPilha
    }

    public init<BelowProtocol>(using framer: T.Type, @ProtocolStackBuilder<BelowProtocol> _ builder: () -> BelowProtocol) where BelowProtocol: MessageProtocol {
        options = NWProtocolFramer.Options(definition: framer.definition)
        _abaixo = builder() as? _NWElementoPilha
    }

    public typealias BelowProtocol = any NetworkProtocolOptions
    public typealias LegacyMessage = (Data, Framer<T>.Metadata)
    public typealias ProtocolStorage = DefaultProtocolStorage
}

extension Framer: _NWElementoPilha {
    internal func _montar(_ m: inout _NWMontagem) {
        m.aplicacao.append(options)
        _abaixo?._montar(&m)
    }
}

// ---------------------------------------------------------------- codificadores

public protocol NetworkEncoder {
    func encode<T>(_ value: T) throws -> Data where T: Encodable
}

extension JSONEncoder: NetworkEncoder {}
extension PropertyListEncoder: NetworkEncoder {}

public protocol NetworkDecoder {
    func decode<T>(_ type: T.Type, from data: Data) throws -> T where T: Decodable
}

extension JSONDecoder: NetworkDecoder {}
extension PropertyListDecoder: NetworkDecoder {}

public protocol NetworkCoder: Sendable {
    associatedtype Encoder: NetworkEncoder
    associatedtype Decoder: NetworkDecoder
    init()
    func makeEncoder() -> Self.Encoder
    func makeDecoder() -> Self.Decoder
}

extension NetworkCoder where Self == NetworkJSONCoder {
    public static var json: NetworkJSONCoder { NetworkJSONCoder() }
}

extension NetworkCoder where Self == NetworkPropertyListCoder {
    public static var propertyList: NetworkPropertyListCoder { NetworkPropertyListCoder() }
}

public struct NetworkJSONCoder: NetworkCoder {
    public init() {}
    public func makeEncoder() -> JSONEncoder { JSONEncoder() }
    public func makeDecoder() -> JSONDecoder { JSONDecoder() }

    public typealias Decoder = JSONDecoder
    public typealias Encoder = JSONEncoder
}

public struct NetworkPropertyListCoder: NetworkCoder {
    public init() {}
    public func makeEncoder() -> PropertyListEncoder { PropertyListEncoder() }
    public func makeDecoder() -> PropertyListDecoder { PropertyListDecoder() }

    public typealias Decoder = PropertyListDecoder
    public typealias Encoder = PropertyListEncoder
}
