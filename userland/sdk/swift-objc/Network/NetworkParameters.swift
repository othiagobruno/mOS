// mOS — overlay Swift do Network.framework: NWParameters (pilha de protocolos, interfaces, classe de serviço),
// PrivacyContext e ProxyConfiguration. NWParameters embrulha o nw_parameters_t do libSystem (nwnet.c); o que o C não
// devolve (interfaces exigidas/proibidas como NWInterface) fica guardado aqui também.
import Darwin
import Foundation

final public class NWParameters: CustomDebugStringConvertible {
    internal let _nw: _NWRef
    internal var _requiredInterface: NWInterface?
    internal var _prohibited: [NWInterface]?
    internal var _prohibitedTypes: [NWInterface.InterfaceType]?
    internal var _privacy: PrivacyContext = .default
    internal var _attribution: Attribution = .developer
    internal var _dnssec = false
    internal var _ultra = false
    internal var _expired: ExpiredDNSBehavior = .systemDefault
    /// protocolos de aplicação que só existem no Swift (NWProtocolFramer.Options): ficam por cima da pilha do C
    internal var _framers: [NWProtocolOptions] = []

    internal init(_nw: UnsafeMutableRawPointer) { self._nw = _NWRef(_nw) }

    /// TCP (com TLS por cima, se houver): troca as opções padrão pelas do app
    convenience public init(tls: NWProtocolTLS.Options?, tcp: NWProtocolTCP.Options = NWProtocolTCP.Options()) {
        self.init(_nw: nw_parameters_create_secure_tcp(nil, nil))
        let st = nw_parameters_copy_default_protocol_stack(_nw.p)
        nw_protocol_stack_set_transport_protocol(st, tcp._p)
        if let t = tls { nw_protocol_stack_prepend_application_protocol(st, t._p) }
        nw_release(st)
    }

    convenience public init(dtls: NWProtocolTLS.Options?, udp: NWProtocolUDP.Options = NWProtocolUDP.Options()) {
        self.init(_nw: nw_parameters_create_secure_udp(nil, nil))
        let st = nw_parameters_copy_default_protocol_stack(_nw.p)
        nw_protocol_stack_set_transport_protocol(st, udp._p)
        if let t = dtls { nw_protocol_stack_prepend_application_protocol(st, t._p) }
        nw_release(st)
    }

    /// sem protocolo de transporte definido (o app monta a pilha)
    public init() { self._nw = _NWRef(nw_parameters_create()) }

    final public class var tls: NWParameters { NWParameters(tls: NWProtocolTLS.Options()) }
    final public class var dtls: NWParameters { NWParameters(dtls: NWProtocolTLS.Options()) }
    final public class var tcp: NWParameters { NWParameters(tls: nil) }
    final public class var udp: NWParameters { NWParameters(dtls: nil) }

    final public var debugDescription: String {
        var s: [String] = []
        let st = defaultProtocolStack
        for a in st.applicationProtocols {
            if a is NWProtocolTLS.Options { s.append("tls") }
            else if a is NWProtocolWebSocket.Options { s.append("ws") }
            else { s.append("app") }
        }
        if let t = st.transportProtocol { s.append(t is NWProtocolUDP.Options ? "udp" : "tcp") }
        return s.joined(separator: ", ")
    }

    final public var requiredInterface: NWInterface? {
        get { _requiredInterface }
        set {
            _requiredInterface = newValue
            if let i = newValue { nw_parameters_set_required_interface_type(_nw.p, i.type._nw) }
        }
    }

    final public var requiredInterfaceType: NWInterface.InterfaceType {
        get { NWInterface.InterfaceType(_nw: nw_parameters_get_required_interface_type(_nw.p)) }
        set { nw_parameters_set_required_interface_type(_nw.p, newValue._nw) }
    }

    /// o nwnet.c proíbe por tipo: uma interface proibida proíbe o tipo dela
    final public var prohibitedInterfaces: [NWInterface]? {
        get { _prohibited }
        set { _prohibited = newValue; _applyProhibited() }
    }

    final public var prohibitedInterfaceTypes: [NWInterface.InterfaceType]? {
        get { _prohibitedTypes }
        set { _prohibitedTypes = newValue; _applyProhibited() }
    }

    internal func _applyProhibited() {
        nw_parameters_clear_prohibited_interface_types(_nw.p)
        for t in _prohibitedTypes ?? [] { nw_parameters_prohibit_interface_type(_nw.p, t._nw) }
        for i in _prohibited ?? [] where i.type != .other { nw_parameters_prohibit_interface_type(_nw.p, i.type._nw) }
    }

    final public var prohibitExpensivePaths: Bool {
        get { nw_parameters_get_prohibit_expensive(_nw.p) }
        set { nw_parameters_set_prohibit_expensive(_nw.p, newValue) }
    }
    final public var prohibitConstrainedPaths: Bool {
        get { nw_parameters_get_prohibit_constrained(_nw.p) }
        set { nw_parameters_set_prohibit_constrained(_nw.p, newValue) }
    }
    final public var allowUltraConstrainedPaths: Bool {
        get { _ultra }
        set { _ultra = newValue }
    }
    final public var preferNoProxies: Bool {
        get { nw_parameters_get_prefer_no_proxy(_nw.p) }
        set { nw_parameters_set_prefer_no_proxy(_nw.p, newValue) }
    }
    final public var requiredLocalEndpoint: NWEndpoint? {
        get {
            guard let e = nw_parameters_copy_local_endpoint(_nw.p) else { return nil }
            defer { nw_release(e) }
            return NWEndpoint(_nw: e)
        }
        set {
            let e = newValue?._makeNW()
            nw_parameters_set_local_endpoint(_nw.p, e)
            if let e = e { nw_release(e) }
        }
    }
    final public var allowLocalEndpointReuse: Bool {
        get { nw_parameters_get_reuse_local_address(_nw.p) }
        set { nw_parameters_set_reuse_local_address(_nw.p, newValue) }
    }
    final public var acceptLocalOnly: Bool {
        get { nw_parameters_get_local_only(_nw.p) }
        set { nw_parameters_set_local_only(_nw.p, newValue) }
    }
    final public var includePeerToPeer: Bool {
        get { nw_parameters_get_include_peer_to_peer(_nw.p) }
        set { nw_parameters_set_include_peer_to_peer(_nw.p, newValue) }
    }
    /// o resolvedor do kernel não valida DNSSEC: o pedido fica guardado
    final public var requiresDNSSECValidation: Bool {
        get { _dnssec }
        set { _dnssec = newValue }
    }

    public enum ServiceClass: Sendable {
        case bestEffort
        case background
        case interactiveVideo
        case interactiveVoice
        case responsiveData
        case signaling

        public static func == (a: ServiceClass, b: ServiceClass) -> Bool { a._nw == b._nw }

        // nw_service_class_t
        internal var _nw: Int32 {
            switch self {
            case .bestEffort: return 0
            case .background: return 1
            case .interactiveVideo: return 2
            case .interactiveVoice: return 3
            case .responsiveData: return 4
            case .signaling: return 5
            }
        }
        internal init(_nw v: Int32) {
            switch v {
            case 1: self = .background
            case 2: self = .interactiveVideo
            case 3: self = .interactiveVoice
            case 4: self = .responsiveData
            case 5: self = .signaling
            default: self = .bestEffort
            }
        }
    }

    final public var serviceClass: ServiceClass {
        get { ServiceClass(_nw: nw_parameters_get_service_class(_nw.p)) }
        set { nw_parameters_set_service_class(_nw.p, newValue._nw) }
    }

    public enum MultipathServiceType: Sendable {
        case disabled
        case handover
        case interactive
        case aggregate

        public static func == (a: MultipathServiceType, b: MultipathServiceType) -> Bool { a._nw == b._nw }

        internal var _nw: Int32 {
            switch self {
            case .disabled: return 0
            case .handover: return 1
            case .interactive: return 2
            case .aggregate: return 3
            }
        }
    }

    /// o mOS não tem MPTCP: o valor fica guardado e a conexão usa um caminho só
    final public var multipathServiceType: MultipathServiceType {
        get {
            switch nw_parameters_get_multipath_service(_nw.p) {
            case 1: return .handover
            case 2: return .interactive
            case 3: return .aggregate
            default: return .disabled
            }
        }
        set { nw_parameters_set_multipath_service(_nw.p, newValue._nw) }
    }

    final public var allowFastOpen: Bool {
        get { nw_parameters_get_fast_open_enabled(_nw.p) }
        set { nw_parameters_set_fast_open_enabled(_nw.p, newValue) }
    }

    public enum ExpiredDNSBehavior: Sendable {
        case systemDefault
        case allow
        case prohibit
        case persistent
        public static func == (a: ExpiredDNSBehavior, b: ExpiredDNSBehavior) -> Bool {
            switch (a, b) {
            case (.systemDefault, .systemDefault), (.allow, .allow), (.prohibit, .prohibit), (.persistent, .persistent): return true
            default: return false
            }
        }
    }

    final public var expiredDNSBehavior: ExpiredDNSBehavior {
        get { _expired }
        set {
            _expired = newValue
            nw_parameters_set_expired_dns_behavior(_nw.p, newValue == .allow ? 1 : newValue == .prohibit ? 2 : newValue == .persistent ? 3 : 0)
        }
    }

    public class ProtocolStack {
        internal let _nw: _NWRef
        internal let _owner: NWParameters?
        internal init(_nw: UnsafeMutableRawPointer, owner: NWParameters?) {
            self._nw = _NWRef(_nw)
            self._owner = owner
        }

        /// os framers (só Swift) vêm primeiro, depois os do C (TLS, WebSocket) na ordem da pilha
        public var applicationProtocols: [NWProtocolOptions] {
            get {
                var r: [NWProtocolOptions] = _owner?._framers ?? []
                nw_protocol_stack_iterate_application_protocols(_nw.p) { o in r.append(NWProtocolOptions._wrap(o)) }
                return r
            }
            set {
                _owner?._framers = newValue.filter { $0._nw == nil }
                nw_protocol_stack_clear_application_protocols(_nw.p)
                for o in newValue.reversed() where o._nw != nil { nw_protocol_stack_prepend_application_protocol(_nw.p, o._p) }
            }
        }

        public var transportProtocol: NWProtocolOptions? {
            get {
                guard let o = nw_protocol_stack_copy_transport_protocol(_nw.p) else { return nil }
                defer { nw_release(o) }
                return NWProtocolOptions._wrap(o)
            }
            set {
                if let o = newValue { nw_protocol_stack_set_transport_protocol(_nw.p, o._p) }
            }
        }

        /// o nwnet.c guarda só as opções IP da pilha padrão
        public var internetProtocol: NWProtocolOptions? {
            get {
                guard let o = nw_protocol_stack_copy_internet_protocol(_nw.p) else { return nil }
                defer { nw_release(o) }
                return NWProtocolOptions._wrap(o)
            }
            set {}
        }
    }

    final public var defaultProtocolStack: ProtocolStack {
        ProtocolStack(_nw: nw_parameters_copy_default_protocol_stack(_nw.p), owner: self)
    }

    public class PrivacyContext: CustomDebugStringConvertible, @unchecked Sendable {
        internal let _desc: String
        internal var _requireEncrypted = false
        internal var _fallback: ResolverConfiguration?
        internal var _proxies: [ProxyConfiguration] = []

        public var debugDescription: String { _desc }
        public static let `default` = PrivacyContext(description: "default")
        public init(description: String) { _desc = description }

        /// o cache de DNS é do kernel (kernel/net/dns.c) e expira sozinho
        public func flushCache() {}
        public func disableLogging() {}

        public enum ResolverConfiguration: CustomDebugStringConvertible, Sendable {
            case tls(_: NWEndpoint, serverAddresses: [NWEndpoint])
            case https(_: URL, serverAddresses: [NWEndpoint])

            public var debugDescription: String {
                switch self {
                case .tls(let e, _): return "tls(\(e.debugDescription))"
                case .https(let u, _): return "https(\(u.absoluteString))"
                }
            }
        }

        /// DNS cifrado (DoT/DoH) não existe no resolvedor do kernel: o pedido é guardado e a resolução segue em claro
        public func requireEncryptedNameResolution(_ requireEncryption: Bool, fallbackResolver: ResolverConfiguration?) {
            _requireEncrypted = requireEncryption
            _fallback = fallbackResolver
        }

        public var proxyConfigurations: [ProxyConfiguration] {
            get { _proxies }
            set { _proxies = newValue }
        }
    }

    final public func setPrivacyContext(_ privacyContext: PrivacyContext) { _privacy = privacyContext }

    final public func copy() -> NWParameters {
        let n = NWParameters(_nw: nw_parameters_copy(_nw.p))
        n._requiredInterface = _requiredInterface
        n._prohibited = _prohibited
        n._prohibitedTypes = _prohibitedTypes
        n._privacy = _privacy
        n._attribution = _attribution
        n._dnssec = _dnssec
        n._ultra = _ultra
        n._expired = _expired
        n._framers = _framers
        return n
    }

    public enum Attribution: Equatable, Sendable {
        case developer
        case user
        public static func == (a: Attribution, b: Attribution) -> Bool {
            switch (a, b) {
            case (.developer, .developer), (.user, .user): return true
            default: return false
            }
        }
    }

    final public var attribution: Attribution {
        get { _attribution }
        set { _attribution = newValue }
    }
}

extension NWParameters: @unchecked Sendable {}
extension NWParameters.ProtocolStack: @unchecked Sendable {}
extension NWParameters.ServiceClass: Equatable {}
extension NWParameters.ServiceClass: Hashable {}
extension NWParameters.MultipathServiceType: Equatable {}
extension NWParameters.MultipathServiceType: Hashable {}
extension NWParameters.ExpiredDNSBehavior: Equatable {}
extension NWParameters.ExpiredDNSBehavior: Hashable {}
extension NWParameters.Attribution: Hashable {}

// ---------------------------------------------------------------- ProxyConfiguration (macOS 14)

public struct ProxyConfiguration: CustomDebugStringConvertible, Sendable {
    internal enum _Kind: Sendable {
        case socks(NWEndpoint)
        case connect(NWEndpoint, Bool)
        case relay([RelayHop])
        case ohttp(RelayHop, String)
    }
    internal let _kind: _Kind
    internal var _user: String?
    internal var _pass: String?

    public var debugDescription: String {
        switch _kind {
        case .socks(let e): return "socksv5(\(e.debugDescription))"
        case .connect(let e, let tls): return (tls ? "https-connect(" : "http-connect(") + e.debugDescription + ")"
        case .relay(let h): return "relay(\(h.count) hops)"
        case .ohttp(_, let p): return "oblivious-http(\(p))"
        }
    }

    public var allowFailover: Bool = false
    public var matchDomains: [String] = []
    public var excludedDomains: [String] = []

    public func applyCredential(username: String, password: String) {
        _ProxyCredentials.shared.set(debugDescription, username, password)
    }

    public init(socksv5Proxy: NWEndpoint) { _kind = .socks(socksv5Proxy) }
    public init(httpCONNECTProxy: NWEndpoint, tlsOptions: NWProtocolTLS.Options? = nil) {
        _kind = .connect(httpCONNECTProxy, tlsOptions != nil)
    }

    public struct RelayHop: CustomDebugStringConvertible, Sendable {
        internal let _h3: NWEndpoint
        internal let _h2: NWEndpoint?
        internal let _headers: [String: String]
        public var debugDescription: String { _h3.debugDescription }
        public init(http3RelayEndpoint: NWEndpoint, http2RelayEndpoint: NWEndpoint? = nil,
                    tlsOptions: NWProtocolTLS.Options = .init(), additionalHTTPHeaderFields: [String: String] = [:]) {
            _h3 = http3RelayEndpoint
            _h2 = http2RelayEndpoint
            _headers = additionalHTTPHeaderFields
        }
        public init(http2RelayEndpoint: NWEndpoint, tlsOptions: NWProtocolTLS.Options = .init(),
                    additionalHTTPHeaderFields: [String: String] = [:]) {
            _h3 = http2RelayEndpoint
            _h2 = http2RelayEndpoint
            _headers = additionalHTTPHeaderFields
        }
    }

    /// relays MASQUE e OHTTP não existem no mOS: a configuração existe, mas o NSURLSession não a usa
    public init(relayHops: [RelayHop]) { _kind = .relay(relayHops) }
    public init(obliviousHTTPRelay: RelayHop, relayResourcePath: String, gatewayKeyConfig: Data, matchDomains: [String]) {
        _kind = .ohttp(obliviousHTTPRelay, relayResourcePath)
        self.matchDomains = matchDomains
    }

    /// para o connectionProxyDictionary do NSURLSession (as chaves do CFNetwork)
    internal var _dictionary: [AnyHashable: Any]? {
        func hp(_ e: NWEndpoint) -> (String, Int)? {
            guard case .hostPort(let h, let p) = e else { return nil }
            return (h._cName, Int(p.rawValue))
        }
        var d: [AnyHashable: Any] = [:]
        switch _kind {
        case .socks(let e):
            guard let (h, p) = hp(e) else { return nil }
            d["SOCKSEnable"] = 1; d["SOCKSProxy"] = h; d["SOCKSPort"] = p
        case .connect(let e, _):
            guard let (h, p) = hp(e) else { return nil }
            d["HTTPEnable"] = 1; d["HTTPProxy"] = h; d["HTTPPort"] = p
            d["HTTPSEnable"] = 1; d["HTTPSProxy"] = h; d["HTTPSPort"] = p
        default:
            return nil
        }
        if !excludedDomains.isEmpty { d["ExceptionsList"] = excludedDomains }
        if let c = _ProxyCredentials.shared.get(debugDescription) {
            d["HTTPProxyUsername"] = c.0; d["HTTPProxyPassword"] = c.1
            d["SOCKSUser"] = c.0; d["SOCKSPassword"] = c.1
        }
        return d
    }
}

/// credenciais de proxy por configuração (o applyCredential da Apple não muda o valor do struct)
internal final class _ProxyCredentials: @unchecked Sendable {
    static let shared = _ProxyCredentials()
    private let lock = _MosLock()
    private var map: [String: (String, String)] = [:]
    func set(_ k: String, _ u: String, _ p: String) { lock.run { map[k] = (u, p) } }
    func get(_ k: String) -> (String, String)? { lock.run { map[k] } }
}

extension URLSessionConfiguration {
    /// a primeira configuração que o NSURLSession do mOS sabe usar (HTTP CONNECT ou SOCKS5) vira o
    /// connectionProxyDictionary; as outras ficam guardadas
    public var proxyConfigurations: [ProxyConfiguration] {
        get { objc_getAssociatedObject(self, &_mosProxyKey) as? [ProxyConfiguration] ?? [] }
        set {
            objc_setAssociatedObject(self, &_mosProxyKey, newValue, .OBJC_ASSOCIATION_RETAIN)
            var d: [AnyHashable: Any]? = nil
            for c in newValue {
                if let x = c._dictionary {
                    d = x
                    break
                }
            }
            connectionProxyDictionary = d.map { $0._bridgeToObjectiveC() }
        }
    }
}
nonisolated(unsafe) private var _mosProxyKey: UInt8 = 0
