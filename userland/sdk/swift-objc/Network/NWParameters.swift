// mOS — overlay Swift do Network.framework: NWParameters, a pilha de protocolos (ProtocolStack), o contexto de
// privacidade e ProxyConfiguration, por cima de nw_parameters_* / nw_protocol_stack_* / nw_privacy_context_* /
// nw_proxy_config_* do libSystem (nwnet.c, nwnet_ext.c). Declarações do Network.swiftinterface.
import Dispatch
import Foundation

@_objcRuntimeName(_TtC7Network13_NWParameters)
final public class NWParameters: CustomDebugStringConvertible {
    internal let _nw: nw_parameters_t
    internal let _lock = _NWLock()
    /// os objetos Swift de opções de cada nw_protocol_options_t da pilha (o mesmo Options volta para o app)
    internal var _wrappers: [ObjectIdentifier: NWProtocolOptions] = [:]
    internal var _stack: ProtocolStack?
    internal var _privacy: PrivacyContext?

    internal init(_nw p: nw_parameters_t) { _nw = p }

    internal func _register(_ o: NWProtocolOptions) {
        guard let n = o._nw else { return }
        _lock.sync { _wrappers[ObjectIdentifier(n as AnyObject)] = o }
    }

    internal func _wrapper(_ n: nw_protocol_options_t) -> NWProtocolOptions {
        let k = ObjectIdentifier(n as AnyObject)
        if let w = _lock.sync({ _wrappers[k] }) { return w }
        let w = NWProtocolOptions._wrap(n)
        _lock.sync { _wrappers[k] = w }
        return w
    }

    final public var debugDescription: String {
        let s = defaultProtocolStack
        var names = s.applicationProtocols.map { NWParameters._name($0) }
        if let t = s.transportProtocol { names.append(NWParameters._name(t)) }
        if let i = s.internetProtocol { names.append(NWParameters._name(i)) }
        return names.joined(separator: ", ")
    }

    internal static func _name(_ o: NWProtocolOptions) -> String {
        if let f = o as? NWProtocolFramer.Options { return f._definition?.name ?? "framer" }
        guard let n = o._nw, let d = nw_protocol_options_copy_definition(n) else { return "?" }
        return NWProtocolDefinition._wrap(d).name
    }

    /// TCP com TLS opcional à frente (o TLS é o primeiro protocolo de aplicação, como no nw_parameters_create_secure_tcp)
    convenience public init(tls: NWProtocolTLS.Options?, tcp: NWProtocolTCP.Options = NWProtocolTCP.Options()) {
        self.init(_nw: nw_parameters_create())
        let st = nw_parameters_copy_default_protocol_stack(_nw)
        if let t = tcp._nw { nw_protocol_stack_set_transport_protocol(st, t); _register(tcp) }
        if let tls, let t = tls._nw { nw_protocol_stack_prepend_application_protocol(st, t); _register(tls) }
    }

    convenience public init(dtls: NWProtocolTLS.Options?, udp: NWProtocolUDP.Options = NWProtocolUDP.Options()) {
        self.init(_nw: nw_parameters_create_secure_udp(nil, nil))
        let st = nw_parameters_copy_default_protocol_stack(_nw)
        if let u = udp._nw { nw_protocol_stack_set_transport_protocol(st, u); _register(udp) }
        if let dtls, let t = dtls._nw { nw_protocol_stack_prepend_application_protocol(st, t); _register(dtls) }
    }

    convenience public init(quic: NWProtocolQUIC.Options) {
        self.init(_nw: nw_parameters_create_quic(nil))
        let st = nw_parameters_copy_default_protocol_stack(_nw)
        if let q = quic._nw { nw_protocol_stack_set_transport_protocol(st, q); _register(quic) }
    }

    /// IP com número de protocolo próprio: o libSystem abre um socket bruto com esse número (nwnet.c)
    public init(customIPProtocolNumber: UInt8) { _nw = nw_parameters_create_custom_ip(customIPProtocolNumber, nil) }

    public init() { _nw = nw_parameters_create() }

    final public class var applicationService: NWParameters { NWParameters(_nw: nw_parameters_create_application_service()) }

    final public class func quic(alpn: [String]) -> NWParameters { NWParameters(quic: NWProtocolQUIC.Options(alpn: alpn)) }

    final public class func quicDatagram(alpn: [String]) -> NWParameters {
        let o = NWProtocolQUIC.Options(alpn: alpn)
        o.isDatagram = true
        return NWParameters(quic: o)
    }

    final public class var tls: NWParameters { NWParameters(tls: NWProtocolTLS.Options()) }
    final public class var dtls: NWParameters { NWParameters(dtls: NWProtocolTLS.Options()) }
    final public class var tcp: NWParameters { NWParameters(tls: nil) }
    final public class var udp: NWParameters { NWParameters(dtls: nil) }

    final public var requiredInterface: NWInterface? {
        get { nw_parameters_copy_required_interface(_nw).map { NWInterface($0) } }
        set { nw_parameters_require_interface(_nw, newValue?._nw) }
    }

    final public var requiredInterfaceType: NWInterface.InterfaceType {
        get { NWInterface.InterfaceType(_nw: nw_parameters_get_required_interface_type(_nw)) }
        set { nw_parameters_set_required_interface_type(_nw, newValue._nw) }
    }

    /// só as interfaces que vieram do libSystem (NWPath, NWPathMonitor) têm objeto C para proibir
    final public var prohibitedInterfaces: [NWInterface]? {
        get {
            var out: [NWInterface] = []
            nw_parameters_iterate_prohibited_interfaces(_nw) { i in
                out.append(NWInterface(i))
                return true
            }
            return out.isEmpty ? nil : out
        }
        set {
            nw_parameters_clear_prohibited_interfaces(_nw)
            for i in newValue ?? [] { if let n = i._nw { nw_parameters_prohibit_interface(_nw, n) } }
        }
    }

    final public var prohibitedInterfaceTypes: [NWInterface.InterfaceType]? {
        get {
            var out: [NWInterface.InterfaceType] = []
            nw_parameters_iterate_prohibited_interface_types(_nw) { t in
                out.append(NWInterface.InterfaceType(_nw: t))
                return true
            }
            return out.isEmpty ? nil : out
        }
        set {
            nw_parameters_clear_prohibited_interface_types(_nw)
            for t in newValue ?? [] { nw_parameters_prohibit_interface_type(_nw, t._nw) }
        }
    }

    final public var prohibitExpensivePaths: Bool {
        get { nw_parameters_get_prohibit_expensive(_nw) }
        set { nw_parameters_set_prohibit_expensive(_nw, newValue) }
    }
    final public var prohibitConstrainedPaths: Bool {
        get { nw_parameters_get_prohibit_constrained(_nw) }
        set { nw_parameters_set_prohibit_constrained(_nw, newValue) }
    }
    final public var allowUltraConstrainedPaths: Bool {
        get { nw_parameters_get_allow_ultra_constrained(_nw) }
        set { nw_parameters_set_allow_ultra_constrained(_nw, newValue) }
    }
    final public var preferNoProxies: Bool {
        get { nw_parameters_get_prefer_no_proxy(_nw) }
        set { nw_parameters_set_prefer_no_proxy(_nw, newValue) }
    }
    final public var requiredLocalEndpoint: NWEndpoint? {
        get { nw_parameters_copy_local_endpoint(_nw).map { NWEndpoint(_nw: $0) } }
        set { nw_parameters_set_local_endpoint(_nw, newValue?._nw) }
    }
    final public var allowLocalEndpointReuse: Bool {
        get { nw_parameters_get_reuse_local_address(_nw) }
        set { nw_parameters_set_reuse_local_address(_nw, newValue) }
    }
    final public var acceptLocalOnly: Bool {
        get { nw_parameters_get_local_only(_nw) }
        set { nw_parameters_set_local_only(_nw, newValue) }
    }
    final public var includePeerToPeer: Bool {
        get { nw_parameters_get_include_peer_to_peer(_nw) }
        set { nw_parameters_set_include_peer_to_peer(_nw, newValue) }
    }
    final public var requiresDNSSECValidation: Bool {
        get { nw_parameters_requires_dnssec_validation(_nw) }
        set { nw_parameters_set_requires_dnssec_validation(_nw, newValue) }
    }

    public enum ServiceClass: Sendable {
        case bestEffort
        case background
        case interactiveVideo
        case interactiveVoice
        case responsiveData
        case signaling

        public static func == (a: NWParameters.ServiceClass, b: NWParameters.ServiceClass) -> Bool { a._nw == b._nw }

        /// nw_service_class_t: best_effort 0 ... signaling 5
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

    final public var serviceClass: NWParameters.ServiceClass {
        get { ServiceClass(_nw: nw_parameters_get_service_class(_nw)) }
        set { nw_parameters_set_service_class(_nw, newValue._nw) }
    }

    public enum MultipathServiceType: Sendable {
        case disabled
        case handover
        case interactive
        case aggregate

        public static func == (a: NWParameters.MultipathServiceType, b: NWParameters.MultipathServiceType) -> Bool {
            switch (a, b) {
            case (.disabled, .disabled), (.handover, .handover), (.interactive, .interactive), (.aggregate, .aggregate): return true
            default: return false
            }
        }
    }

    /// nw_multipath_service_t: disabled 0, handover 1, interactive 2, aggregate 3
    final public var multipathServiceType: NWParameters.MultipathServiceType {
        get {
            switch nw_parameters_get_multipath_service(_nw) {
            case 1: return .handover
            case 2: return .interactive
            case 3: return .aggregate
            default: return .disabled
            }
        }
        set {
            let v: Int32
            switch newValue {
            case .disabled: v = 0
            case .handover: v = 1
            case .interactive: v = 2
            case .aggregate: v = 3
            }
            nw_parameters_set_multipath_service(_nw, v)
        }
    }

    final public var allowFastOpen: Bool {
        get { nw_parameters_get_fast_open_enabled(_nw) }
        set { nw_parameters_set_fast_open_enabled(_nw, newValue) }
    }

    public enum ExpiredDNSBehavior: Sendable {
        case systemDefault
        case allow
        case prohibit
        case persistent

        public static func == (a: NWParameters.ExpiredDNSBehavior, b: NWParameters.ExpiredDNSBehavior) -> Bool {
            switch (a, b) {
            case (.systemDefault, .systemDefault), (.allow, .allow), (.prohibit, .prohibit), (.persistent, .persistent): return true
            default: return false
            }
        }
    }

    /// nw_parameters_expired_dns_behavior_t: default 0, allow 1, prohibit 2, persistent 3
    final public var expiredDNSBehavior: NWParameters.ExpiredDNSBehavior {
        get {
            switch nw_parameters_get_expired_dns_behavior(_nw) {
            case 1: return .allow
            case 2: return .prohibit
            case 3: return .persistent
            default: return .systemDefault
            }
        }
        set {
            let v: Int32
            switch newValue {
            case .systemDefault: v = 0
            case .allow: v = 1
            case .prohibit: v = 2
            case .persistent: v = 3
            }
            nw_parameters_set_expired_dns_behavior(_nw, v)
        }
    }

    @_objcRuntimeName(_TtCC7Network13_NWParameters13ProtocolStack)
    public class ProtocolStack {
        internal let _nw: nw_protocol_stack_t
        internal unowned let _params: NWParameters

        internal init(_nw: nw_protocol_stack_t, params: NWParameters) {
            self._nw = _nw
            self._params = params
        }

        /// do mais alto para o mais baixo, como no C (o libSystem guarda até 4)
        public var applicationProtocols: [NWProtocolOptions] {
            get {
                var out: [NWProtocolOptions] = []
                nw_protocol_stack_iterate_application_protocols(_nw) { o in out.append(self._params._wrapper(o)) }
                return out
            }
            set {
                nw_protocol_stack_clear_application_protocols(_nw)
                for o in newValue.reversed() {
                    guard let n = o._nw else { continue }
                    _params._register(o)
                    nw_protocol_stack_prepend_application_protocol(_nw, n)
                }
            }
        }

        public var transportProtocol: NWProtocolOptions? {
            get { nw_protocol_stack_copy_transport_protocol(_nw).map { _params._wrapper($0) } }
            set {
                if let o = newValue { _params._register(o) }
                nw_protocol_stack_set_transport_protocol(_nw, newValue?._nw)
            }
        }

        /// a pilha do libSystem tem um objeto IP fixo: pôr outras opções IP copia os valores delas para ele
        public var internetProtocol: NWProtocolOptions? {
            get { nw_protocol_stack_copy_internet_protocol(_nw).map { _params._wrapper($0) } }
            set {
                guard let ip = newValue as? NWProtocolIP.Options, let cur = nw_protocol_stack_copy_internet_protocol(_nw) else { return }
                ip._apply(to: cur)
            }
        }
    }

    final public var defaultProtocolStack: NWParameters.ProtocolStack {
        _lock.sync {
            if let s = _stack { return s }
            let s = ProtocolStack(_nw: nw_parameters_copy_default_protocol_stack(_nw), params: self)
            _stack = s
            return s
        }
    }

    public class PrivacyContext: CustomDebugStringConvertible, @unchecked Sendable {
        internal let _nw: nw_privacy_context_t
        internal let _description: String
        internal var _proxies: [ProxyConfiguration] = []
        internal let _lock = _NWLock()

        internal init(_nw: nw_privacy_context_t, description: String) {
            self._nw = _nw
            self._description = description
        }

        public var debugDescription: String { _description }

        public static let `default`: NWParameters.PrivacyContext = {
            // o contexto padrão do libSystem nasce com as classes nw_* (nw_init_classes)
            let probe = nw_privacy_context_create("default")
            return PrivacyContext(_nw: _nw_privacy_context_default_context ?? probe, description: "default")
        }()

        public init(description: String) {
            _nw = nw_privacy_context_create(description)
            _description = description
        }

        public func flushCache() { nw_privacy_context_flush_cache(_nw) }
        public func disableLogging() { nw_privacy_context_disable_logging(_nw) }

        public enum ResolverConfiguration: CustomDebugStringConvertible, Sendable {
            public var debugDescription: String {
                switch self {
                case .tls(let e, _): return "DNS-over-TLS \(e.debugDescription)"
                case .https(let u, _): return "DNS-over-HTTPS \(u.absoluteString)"
                }
            }

            case tls(_: NWEndpoint, serverAddresses: [NWEndpoint])
            case https(_: URL, serverAddresses: [NWEndpoint])

            internal var _nw: nw_resolver_config_t? {
                let cfg: nw_resolver_config_t
                let addrs: [NWEndpoint]
                switch self {
                case .tls(let e, let a):
                    cfg = nw_resolver_config_create_tls(e._nwRequired)
                    addrs = a
                case .https(let u, let a):
                    guard let ue = nw_endpoint_create_url(u.absoluteString) else { return nil }
                    cfg = nw_resolver_config_create_https(ue)
                    addrs = a
                }
                for a in addrs { if let n = a._nw { nw_resolver_config_add_server_address(cfg, n) } }
                return cfg
            }
        }

        public func requireEncryptedNameResolution(_ requireEncryption: Bool, fallbackResolver: NWParameters.PrivacyContext.ResolverConfiguration?) {
            nw_privacy_context_require_encrypted_name_resolution(_nw, requireEncryption, fallbackResolver?._nw)
        }

        public var proxyConfigurations: [ProxyConfiguration] {
            get { _lock.sync { _proxies } }
            set {
                _lock.sync { _proxies = newValue }
                nw_privacy_context_clear_proxies(_nw)
                for p in newValue { nw_privacy_context_add_proxy(_nw, p._nw) }
            }
        }
    }

    final public func setPrivacyContext(_ privacyContext: NWParameters.PrivacyContext) {
        _lock.sync { _privacy = privacyContext }
        nw_parameters_set_privacy_context(_nw, privacyContext._nw)
    }

    /// cópia independente: os objetos de opções da pilha são os mesmos (o nw_parameters_copy retém os mesmos)
    final public func copy() -> NWParameters {
        let p = NWParameters(_nw: nw_parameters_copy(_nw))
        p._wrappers = _lock.sync { _wrappers }
        p._privacy = _lock.sync { _privacy }
        return p
    }

    public enum Attribution: Equatable, Sendable {
        case developer
        case user

        public static func == (a: NWParameters.Attribution, b: NWParameters.Attribution) -> Bool {
            switch (a, b) {
            case (.developer, .developer), (.user, .user): return true
            default: return false
            }
        }
    }

    /// nw_parameters_attribution_t: developer 1, user 2
    final public var attribution: NWParameters.Attribution {
        get { nw_parameters_get_attribution(_nw) == 2 ? .user : .developer }
        set { nw_parameters_set_attribution(_nw, newValue == .user ? 2 : 1) }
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

// ---------------------------------------------------------------- ProxyConfiguration

public struct ProxyConfiguration: CustomDebugStringConvertible, Sendable {
    internal let _proxy: nw_proxy_config_t
    internal let _kind: String
    /// o tipo (1 SOCKSv5, 2 HTTP CONNECT) e o endpoint do proxy, que o URLSessionConfiguration.proxyConfigurations
    /// passa para o dicionário de proxy do URLSession (NetworkOnda9URLSession.swift)
    internal var _tipo: Int = 0
    internal var _endpoint: NWEndpoint? = nil

    public var debugDescription: String { "ProxyConfiguration(\(_kind))" }

    public init(_nw: nw_proxy_config_t) {
        _proxy = _nw
        _kind = "nw_proxy_config"
    }

    public var _nw: nw_proxy_config_t { _proxy }

    public var allowFailover: Bool {
        get { nw_proxy_config_get_failover_allowed(_proxy) }
        set { nw_proxy_config_set_failover_allowed(_proxy, newValue) }
    }

    public var matchDomains: [String] {
        get {
            var out: [String] = []
            nw_proxy_config_enumerate_match_domains(_proxy) { d in out.append(String(cString: d)) }
            return out
        }
        set {
            nw_proxy_config_clear_match_domains(_proxy)
            for d in newValue { nw_proxy_config_add_match_domain(_proxy, d) }
        }
    }

    public var excludedDomains: [String] {
        get {
            var out: [String] = []
            nw_proxy_config_enumerate_excluded_domains(_proxy) { d in out.append(String(cString: d)) }
            return out
        }
        set {
            nw_proxy_config_clear_excluded_domains(_proxy)
            for d in newValue { nw_proxy_config_add_excluded_domain(_proxy, d) }
        }
    }

    public func applyCredential(username: String, password: String) {
        nw_proxy_config_set_username_and_password(_proxy, username, password)
    }

    public init(socksv5Proxy: NWEndpoint) {
        _proxy = nw_proxy_config_create_socksv5(socksv5Proxy._nwRequired)
        _kind = "SOCKSv5 \(socksv5Proxy.debugDescription)"
        _tipo = 1
        _endpoint = socksv5Proxy
    }

    public init(httpCONNECTProxy: NWEndpoint, tlsOptions: NWProtocolTLS.Options? = nil) {
        _proxy = nw_proxy_config_create_http_connect(httpCONNECTProxy._nwRequired, tlsOptions?._nw)
        _kind = "HTTP CONNECT \(httpCONNECTProxy.debugDescription)"
        _tipo = 2
        _endpoint = httpCONNECTProxy
    }

    public struct RelayHop: CustomDebugStringConvertible, Sendable {
        internal let _hop: nw_relay_hop_t
        internal let _desc: String

        public var debugDescription: String { _desc }

        public init(http3RelayEndpoint: NWEndpoint, http2RelayEndpoint: NWEndpoint? = nil, tlsOptions: NWProtocolTLS.Options = .init(),
                    additionalHTTPHeaderFields: [String: String] = [:]) {
            _hop = nw_relay_hop_create(http3RelayEndpoint._nw, http2RelayEndpoint?._nw, tlsOptions._nw)
            for (k, v) in additionalHTTPHeaderFields { nw_relay_hop_add_additional_http_header_field(_hop, k, v) }
            _desc = "relay \(http3RelayEndpoint.debugDescription)"
        }

        public init(http2RelayEndpoint: NWEndpoint, tlsOptions: NWProtocolTLS.Options = .init(), additionalHTTPHeaderFields: [String: String] = [:]) {
            _hop = nw_relay_hop_create(nil, http2RelayEndpoint._nw, tlsOptions._nw)
            for (k, v) in additionalHTTPHeaderFields { nw_relay_hop_add_additional_http_header_field(_hop, k, v) }
            _desc = "relay \(http2RelayEndpoint.debugDescription)"
        }
    }

    /// o nw_proxy_config_create_relay aceita até dois saltos; os seguintes ficam de fora
    public init(relayHops: [ProxyConfiguration.RelayHop]) {
        let first = relayHops.first ?? RelayHop(http2RelayEndpoint: .hostPort(host: .ipv4(.any), port: .any))
        _proxy = nw_proxy_config_create_relay(first._hop, relayHops.count > 1 ? relayHops[1]._hop : nil)
        _kind = relayHops.map { $0._desc }.joined(separator: " -> ")
    }

    public init(obliviousHTTPRelay: ProxyConfiguration.RelayHop, relayResourcePath: String, gatewayKeyConfig: Data, matchDomains: [String]) {
        let key = [UInt8](gatewayKeyConfig)
        _proxy = key.withUnsafeBufferPointer {
            nw_proxy_config_create_oblivious_http(obliviousHTTPRelay._hop, relayResourcePath,
                                                  $0.baseAddress ?? UnsafePointer(bitPattern: 1)!, $0.count)
        }
        for d in matchDomains { nw_proxy_config_add_match_domain(_proxy, d) }
        _kind = "Oblivious HTTP \(obliviousHTTPRelay._desc)"
    }
}
