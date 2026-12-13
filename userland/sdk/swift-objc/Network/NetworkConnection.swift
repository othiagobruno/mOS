// mOS — overlay Swift do Network.framework: NWConnection, NWListener e NWBrowser.
// NWConnection e NWListener embrulham o nw_connection_t / nw_listener_t do libSystem (userland/libsystem/nwnet.c): a
// conexão roda numa thread do libSystem (TCP, UDP, TLS 1.2/1.3 e WebSocket sobre o mnet) e os callbacks chegam na
// fila do app. Quando a pilha tem um NWProtocolFramer, a moldura roda aqui no Swift (NetworkFramer.swift) por cima
// dos bytes da conexão do C.
// NWBrowser: o mOS ainda não tem mDNS/DNS-SD (docs/rede-apps.md, etapa 10). O browser fica pronto e sem resultados.
import Darwin
import Dispatch
import Foundation

// ---------------------------------------------------------------- dispatch_data_t <-> Data

/// cópia do conteúdo de um dispatch_data_t emprestado
internal func _mosData(_ dd: UnsafeMutableRawPointer?) -> Data? {
    guard let dd = dd else { return nil }
    var buf: UnsafeRawPointer? = nil
    var n = 0
    let map = mos_dispatch_data_create_map(dd, &buf, &n)
    defer { mos_dispatch_release(map) }
    guard let b = buf, n > 0 else { return Data() }
    return Data(bytes: b, count: n)
}

/// dispatch_data_t +1 com uma cópia dos bytes
internal func _mosDispatchData(_ d: Data) -> UnsafeMutableRawPointer {
    d.withUnsafeBytes { mos_dispatch_data_create($0.baseAddress, $0.count, nil, nil) }
}

internal final class _MosLock: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() {
        m = .allocate(capacity: 1)
        pthread_mutex_init(m, nil)
    }
    deinit {
        pthread_mutex_destroy(m)
        m.deallocate()
    }
    @inline(__always) func run<T>(_ f: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try f()
    }
}

// ---------------------------------------------------------------- NWConnection

final public class NWConnection: CustomDebugStringConvertible {
    internal let _c: UnsafeMutableRawPointer   // nw_connection_t +1
    internal let _lk = _MosLock()
    internal var _state: State = .setup
    internal var _stateHandler: (@Sendable (_ state: State) -> Void)?
    internal var _pathHandler: (@Sendable (_ newPath: NWPath) -> Void)?
    internal var _viabilityHandler: (@Sendable (_ newIsViable: Bool) -> Void)?
    internal var _betterHandler: (@Sendable (_ newHasBetterPath: Bool) -> Void)?
    internal var _queue: DispatchQueue?
    internal var _started = false
    internal var _startTime: UInt64 = 0
    internal var _readyTime: UInt64 = 0
    internal var _txBytes: UInt64 = 0
    internal var _rxBytes: UInt64 = 0
    internal var _framer: NWProtocolFramer.Instance?

    final public let endpoint: NWEndpoint
    final public let parameters: NWParameters

    public init(to: NWEndpoint, using: NWParameters) {
        endpoint = to
        parameters = using
        let e = to._makeNW() ?? nw_endpoint_create_host("", "0")
        _c = nw_connection_create(e, using._nw.p)!
        nw_release(e)
    }

    convenience public init(host: NWEndpoint.Host, port: NWEndpoint.Port, using: NWParameters) {
        self.init(to: .hostPort(host: host, port: port), using: using)
    }

    /// conexão que veio de um listener (nw_connection_t emprestado)
    internal init(_accepted c: UnsafeMutableRawPointer, parameters p: NWParameters) {
        _ = nw_retain(c)
        _c = c
        if let e = nw_connection_copy_endpoint(c) {
            endpoint = NWEndpoint(_nw: e) ?? .hostPort(host: .ipv4(.any), port: .any)
            nw_release(e)
        } else {
            endpoint = .hostPort(host: .ipv4(.any), port: .any)
        }
        parameters = p
    }

    deinit {
        nw_connection_cancel(_c)
        nw_release(_c)
    }

    final public var debugDescription: String { "[C] \(endpoint.debugDescription) \(parameters.debugDescription)" }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case preparing
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: State, b: State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.preparing, .preparing), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }
    }

    final public var state: State { _lk.run { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ state: State) -> Void)? {
        get { _lk.run { _stateHandler } }
        set { _lk.run { _stateHandler = newValue } }
    }

    final public var maximumDatagramSize: Int { Int(nw_connection_get_maximum_datagram_size(_c)) }

    final public var currentPath: NWPath? {
        guard let p = nw_connection_copy_current_path(_c) else { return nil }
        defer { nw_release(p) }
        return NWPath(_nw: p)
    }

    @preconcurrency final public var pathUpdateHandler: (@Sendable (_ newPath: NWPath) -> Void)? {
        get { _lk.run { _pathHandler } }
        set { _lk.run { _pathHandler = newValue } }
    }
    @preconcurrency final public var viabilityUpdateHandler: (@Sendable (_ newIsViable: Bool) -> Void)? {
        get { _lk.run { _viabilityHandler } }
        set { _lk.run { _viabilityHandler = newValue } }
    }
    @preconcurrency final public var betterPathUpdateHandler: (@Sendable (_ newHasBetterPath: Bool) -> Void)? {
        get { _lk.run { _betterHandler } }
        set { _lk.run { _betterHandler = newValue } }
    }

    final public var queue: DispatchQueue? { _lk.run { _queue } }

    internal func _set(_ s: State) {
        let h = _lk.run { () -> (@Sendable (State) -> Void)? in
            if _state == .cancelled { return nil }
            _state = s
            if s == .ready && _readyTime == 0 { _readyTime = DispatchTime.now().uptimeNanoseconds }
            return _stateHandler
        }
        h?(s)
    }

    /// o handler do C segura a conexão Swift até ela terminar (como no macOS, o app não precisa guardar a referência
    /// enquanto a conexão está viva); no cancelled o laço se desfaz
    final public func start(queue: DispatchQueue) {
        let first = _lk.run { () -> Bool in
            if _started { return false }
            _started = true
            _queue = queue
            _startTime = DispatchTime.now().uptimeNanoseconds
            return true
        }
        guard first else { return }
        if let fo = parameters._framers.first as? NWProtocolFramer.Options {
            _framer = NWProtocolFramer.Instance(connection: self, options: fo, queue: queue)
        }
        nw_connection_set_queue(_c, queue)
        nw_connection_set_state_changed_handler(_c) { st, err in
            let e = NWError(_nw: err)
            switch Int(st) {
            case mos_nw_connection_state_waiting: self._set(.waiting(e ?? .posix(.ENETDOWN)))
            case mos_nw_connection_state_preparing: self._set(.preparing)
            case mos_nw_connection_state_ready:
                if let f = self._framer { f._transportReady() } else { self._set(.ready) }
            case mos_nw_connection_state_failed:
                self._framer?._stop()
                self._set(.failed(e ?? .posix(.ECONNABORTED)))
            case mos_nw_connection_state_cancelled:
                self._framer?._stop()
                self._set(.cancelled)
                nw_connection_set_state_changed_handler(self._c, nil)
                nw_connection_set_path_changed_handler(self._c, nil)
                nw_connection_set_viability_changed_handler(self._c, nil)
                nw_connection_set_better_path_available_handler(self._c, nil)
            default: break
            }
        }
        nw_connection_set_path_changed_handler(_c) { [weak self] p in
            guard let self = self, let h = self.pathUpdateHandler else { return }
            h(NWPath(_nw: p))
        }
        nw_connection_set_viability_changed_handler(_c) { [weak self] v in self?.viabilityUpdateHandler?(v) }
        nw_connection_set_better_path_available_handler(_c) { [weak self] v in self?.betterPathUpdateHandler?(v) }
        nw_connection_start(_c)
    }

    final public func cancel() { nw_connection_cancel(_c) }
    final public func forceCancel() { nw_connection_force_cancel(_c) }
    final public func cancelCurrentEndpoint() { nw_connection_cancel_current_endpoint(_c) }
    /// o nwnet.c não usa o estado waiting (falha vai direto para failed): não há o que reiniciar
    final public func restart() { nw_connection_restart(_c) }

    // ------------------------------------------------ contexto de conteúdo

    public class ContentContext: @unchecked Sendable {
        internal let _nw: _NWRef
        internal let _swiftMetadata: [NWProtocolMetadata]
        final public let identifier: String
        final public let expirationMilliseconds: UInt64
        final public let relativePriority: Double
        final public let antecedent: NWConnection.ContentContext?
        final public let isFinal: Bool

        public init(identifier: String, expiration: UInt64 = 0, priority: Double = 0.5, isFinal: Bool = false,
                    antecedent: NWConnection.ContentContext? = nil, metadata: [NWProtocolMetadata]? = []) {
            let c = nw_content_context_create(identifier)
            nw_content_context_set_expiration_milliseconds(c, expiration)
            nw_content_context_set_relative_priority(c, priority)
            nw_content_context_set_is_final(c, isFinal)
            if let a = antecedent { nw_content_context_set_antecedent(c, a._nw.p) }
            var sw: [NWProtocolMetadata] = []
            for m in metadata ?? [] {
                if let n = m._nw { nw_content_context_set_metadata_for_protocol(c, n.p) } else { sw.append(m) }
            }
            _nw = _NWRef(c)
            _swiftMetadata = sw
            self.identifier = identifier
            self.expirationMilliseconds = expiration
            self.relativePriority = priority
            self.isFinal = isFinal
            self.antecedent = antecedent
        }

        /// nw_content_context_t emprestado
        internal init(_nw c: UnsafeMutableRawPointer, swiftMetadata: [NWProtocolMetadata] = []) {
            _nw = _NWRef(retaining: c)
            _swiftMetadata = swiftMetadata
            identifier = nw_content_context_get_identifier(c).map { String(cString: $0) } ?? ""
            expirationMilliseconds = nw_content_context_get_expiration_milliseconds(c)
            relativePriority = nw_content_context_get_relative_priority(c)
            isFinal = nw_content_context_get_is_final(c)
            if let a = nw_content_context_copy_antecedent(c) {
                antecedent = ContentContext(_nw: a)
                nw_release(a)
            } else {
                antecedent = nil
            }
        }

        internal static func _global(_ p: UnsafeMutableRawPointer?, _ name: String, final: Bool) -> ContentContext {
            if let p = p { return ContentContext(_nw: p) }
            return ContentContext(identifier: name, isFinal: final)
        }

        public var protocolMetadata: [NWProtocolMetadata] {
            var r = _swiftMetadata
            nw_content_context_foreach_protocol_metadata(_nw.p) { _, m in r.append(NWProtocolMetadata._wrap(m)) }
            return r
        }

        public func protocolMetadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
            for m in _swiftMetadata {
                if let f = m as? NWProtocolFramer.Message, f._definition == definition { return f }
            }
            for m in protocolMetadata where m._nw != nil {
                if definition == NWProtocolTLS.definition, m is NWProtocolTLS.Metadata { return m }
                if definition == NWProtocolWebSocket.definition, m is NWProtocolWebSocket.Metadata { return m }
            }
            return nil
        }

        public static let defaultMessage = ContentContext._global(_nw_content_context_default_message, "default", final: false)
        public static let finalMessage = ContentContext._global(_nw_content_context_final_send, "final", final: true)
        public static let defaultStream = ContentContext._global(_nw_content_context_default_stream, "stream", final: false)
    }

    // ------------------------------------------------ recepção

    @preconcurrency final public func receive(minimumIncompleteLength: Int, maximumLength: Int,
                                              completion: @escaping @Sendable (_ content: Data?, _ contentContext: ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        if let f = _framer {
            f._appReceive(completion)
            return
        }
        _rawReceive(minimumIncompleteLength, maximumLength, completion)
    }

    internal func _rawReceive(_ minimum: Int, _ maximum: Int,
                              _ completion: @escaping @Sendable (Data?, ContentContext?, Bool, NWError?) -> Void) {
        nw_connection_receive(_c, UInt32(clamping: max(minimum, 0)), UInt32(clamping: max(maximum, 0))) { content, ctx, complete, err in
            let d = _mosData(content)
            if let d = d { self._lk.run { self._rxBytes += UInt64(d.count) } }
            completion(d, ctx.map { ContentContext(_nw: $0) }, complete, NWError(_nw: err))
        }
    }

    @preconcurrency final public func receiveDiscontiguous(minimumIncompleteLength: Int, maximumLength: Int,
                                                           completion: @escaping @Sendable (_ content: DispatchData?, _ contentContext: ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        receive(minimumIncompleteLength: minimumIncompleteLength, maximumLength: maximumLength) { d, c, f, e in
            completion(d.map { $0.withUnsafeBytes { DispatchData(bytes: $0) } }, c, f, e)
        }
    }

    @preconcurrency final public func receiveMessage(completion: @escaping @Sendable (_ content: Data?, _ contentContext: ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        if let f = _framer {
            f._appReceive(completion)
            return
        }
        nw_connection_receive_message(_c) { content, ctx, complete, err in
            let d = _mosData(content)
            if let d = d { self._lk.run { self._rxBytes += UInt64(d.count) } }
            completion(d, ctx.map { ContentContext(_nw: $0) }, complete, NWError(_nw: err))
        }
    }

    @preconcurrency final public func receiveMessageDiscontiguous(completion: @escaping @Sendable (_ content: DispatchData?, _ contentContext: ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        receiveMessage { d, c, f, e in completion(d.map { $0.withUnsafeBytes { DispatchData(bytes: $0) } }, c, f, e) }
    }

    // ------------------------------------------------ envio

    public enum SendCompletion {
        @preconcurrency case contentProcessed(@Sendable (_ error: NWError?) -> Void)
        case idempotent
    }

    @preconcurrency final public func send(content: Data?, contentContext: ContentContext = .defaultMessage,
                                           isComplete: Bool = true, completion: SendCompletion) {
        if let f = _framer {
            f._appSend(content, contentContext, isComplete, completion)
            return
        }
        _rawSend(content, contentContext, isComplete, completion)
    }

    @usableFromInline
    @preconcurrency final internal func send(discontiguousContent: DispatchData, contentContext: ContentContext = .defaultMessage,
                                             isComplete: Bool = true, completion: SendCompletion) {
        send(content: Data(discontiguousContent), contentContext: contentContext, isComplete: isComplete, completion: completion)
    }

    internal func _rawSend(_ content: Data?, _ ctx: ContentContext, _ isComplete: Bool, _ completion: SendCompletion) {
        let dd = content.map { _mosDispatchData($0) }
        if let d = content { _lk.run { _txBytes += UInt64(d.count) } }
        switch completion {
        case .contentProcessed(let h):
            nw_connection_send(_c, dd, ctx._nw.p, isComplete) { err in h(NWError(_nw: err)) }
        case .idempotent:
            nw_connection_send(_c, dd, ctx._nw.p, isComplete, nil)
        }
        if let dd = dd { mos_dispatch_release(dd) }
    }

    final public func batch(_ block: () -> Void) { block() }

    final public func metadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
        if let f = _framer, f._options._definition == definition { return NWProtocolFramer.Message(instance: f) }
        guard let d = definition._nw, let m = nw_connection_copy_protocol_metadata(_c, d.p) else { return nil }
        defer { nw_release(m) }
        return NWProtocolMetadata._wrap(m)
    }

    // ------------------------------------------------ relatórios

    public struct EstablishmentReport: CustomDebugStringConvertible, Sendable {
        public var debugDescription: String {
            "duration: \(duration)s, previousAttemptCount: \(previousAttemptCount), usedProxy: \(usedProxy)"
        }
        public let duration: TimeInterval
        public let attemptStartedAfterInterval: TimeInterval
        public let previousAttemptCount: Int
        public let usedProxy: Bool
        public let proxyConfigured: Bool
        public let proxyEndpoint: NWEndpoint?

        public struct Resolution: Sendable {
            public enum Source: Sendable {
                case query
                case cache
                case expiredCache
                public static func == (a: Source, b: Source) -> Bool {
                    switch (a, b) {
                    case (.query, .query), (.cache, .cache), (.expiredCache, .expiredCache): return true
                    default: return false
                    }
                }
            }
            public let source: Source
            public let duration: TimeInterval
            public let endpointCount: Int
            public let successfulEndpoint: NWEndpoint
            public let preferredEndpoint: NWEndpoint
            public enum DNSProtocol: Sendable {
                case unknown
                case udp
                case tcp
                case tls
                case https
                public static func == (a: DNSProtocol, b: DNSProtocol) -> Bool {
                    switch (a, b) {
                    case (.unknown, .unknown), (.udp, .udp), (.tcp, .tcp), (.tls, .tls), (.https, .https): return true
                    default: return false
                    }
                }
            }
            internal let _dns: DNSProtocol
            public var dnsProtocol: DNSProtocol { _dns }
        }
        public let resolutions: [Resolution]

        public struct Handshake: Sendable {
            public let definition: NWProtocolDefinition
            public let handshakeDuration: TimeInterval
            public let handshakeRTT: TimeInterval
        }
        public let handshakes: [Handshake]
    }

    /// o nwnet.c não registra as etapas (DNS, TCP, TLS): o relatório só tem o tempo total até o ready
    @preconcurrency final public func requestEstablishmentReport(queue: DispatchQueue,
                                                                 completion: @escaping @Sendable (_ report: EstablishmentReport?) -> Void) {
        let (t0, t1) = _lk.run { (_startTime, _readyTime) }
        let r: EstablishmentReport? = t1 == 0 ? nil :
            EstablishmentReport(duration: TimeInterval(t1 - t0) / 1e9, attemptStartedAfterInterval: 0, previousAttemptCount: 0,
                                usedProxy: false, proxyConfigured: false, proxyEndpoint: nil, resolutions: [], handshakes: [])
        queue.async { completion(r) }
    }

    public struct DataTransferReport: CustomDebugStringConvertible, Sendable {
        public var debugDescription: String {
            "duration: \(duration)s, sent: \(aggregatePathReport.sentApplicationByteCount), received: \(aggregatePathReport.receivedApplicationByteCount)"
        }
        public let duration: TimeInterval
        public struct PathReport: Sendable {
            public let interface: NWInterface
            public var radioType: NWInterface.RadioType? { nil }
            public let receivedIPPacketCount: UInt64
            public let sentIPPacketCount: UInt64
            public let receivedTransportByteCount: UInt64
            public let receivedTransportDuplicateByteCount: UInt64
            public let receivedTransportOutOfOrderByteCount: UInt64
            public let sentTransportByteCount: UInt64
            public let retransmittedTransportByteCount: UInt64
            public let transportSmoothedRTT: TimeInterval
            public let transportMinimumRTT: TimeInterval
            public let transportRTTVariance: TimeInterval
            public let receivedApplicationByteCount: UInt64
            public let sentApplicationByteCount: UInt64
        }
        public let aggregatePathReport: PathReport
        public let pathReports: [PathReport]
    }

    /// contagem dos bytes que passaram pela API (o kernel não expõe pacotes, retransmissões nem RTT: zero)
    public class PendingDataTransferReport: @unchecked Sendable {
        internal weak var _conn: NWConnection?
        internal let _t0: UInt64
        internal let _tx0: UInt64
        internal let _rx0: UInt64
        internal init(_ c: NWConnection) {
            _conn = c
            _t0 = DispatchTime.now().uptimeNanoseconds
            (_tx0, _rx0) = c._lk.run { (c._txBytes, c._rxBytes) }
        }

        @preconcurrency public func collect(queue: DispatchQueue, completion: @escaping @Sendable (_ report: DataTransferReport) -> Void) {
            let (tx, rx) = _conn.map { c in c._lk.run { (c._txBytes, c._rxBytes) } } ?? (_tx0, _rx0)
            let iface = _conn?.currentPath?.availableInterfaces.first ?? NWInterface(_type: .other, name: "", index: 0)
            let p = DataTransferReport.PathReport(interface: iface, receivedIPPacketCount: 0, sentIPPacketCount: 0,
                                                  receivedTransportByteCount: rx - _rx0, receivedTransportDuplicateByteCount: 0,
                                                  receivedTransportOutOfOrderByteCount: 0, sentTransportByteCount: tx - _tx0,
                                                  retransmittedTransportByteCount: 0, transportSmoothedRTT: 0, transportMinimumRTT: 0,
                                                  transportRTTVariance: 0, receivedApplicationByteCount: rx - _rx0,
                                                  sentApplicationByteCount: tx - _tx0)
            let r = DataTransferReport(duration: TimeInterval(DispatchTime.now().uptimeNanoseconds - _t0) / 1e9,
                                       aggregatePathReport: p, pathReports: [p])
            queue.async { completion(r) }
        }
    }

    final public func startDataTransferReport() -> PendingDataTransferReport { PendingDataTransferReport(self) }
}

extension NWConnection: @unchecked Sendable {}
extension NWConnection.EstablishmentReport.Resolution.Source: Equatable {}
extension NWConnection.EstablishmentReport.Resolution.Source: Hashable {}
extension NWConnection.EstablishmentReport.Resolution.DNSProtocol: Equatable {}
extension NWConnection.EstablishmentReport.Resolution.DNSProtocol: Hashable {}

// ---------------------------------------------------------------- tipo de rádio (só a forma: o mOS não tem celular)

extension NWInterface {
    public enum RadioType: Sendable {
        public enum WiFi: Sendable {
            case b
            case a
            case g
            case n
            case ac
            case ax
            public static func == (a: WiFi, b: WiFi) -> Bool { a.hashValue == b.hashValue }
        }
        public enum Cellular: Sendable {
            public enum NewRadio5GVariant: Sendable {
                case sub6GHz
                case mmWave
                public static func == (a: NewRadio5GVariant, b: NewRadio5GVariant) -> Bool { a.hashValue == b.hashValue }
            }
            case lte
            case dualConnectivity5G(NewRadio5GVariant)
            case standalone5G(NewRadio5GVariant)
            case wcdma
            case gsm
            case cdma
            case evdo
        }
        case wifi(WiFi)
        case cell(Cellular)
    }
}
extension NWInterface.RadioType.WiFi: Equatable {}
extension NWInterface.RadioType.WiFi: Hashable {}
extension NWInterface.RadioType.Cellular.NewRadio5GVariant: Equatable {}
extension NWInterface.RadioType.Cellular.NewRadio5GVariant: Hashable {}

// ---------------------------------------------------------------- NWListener

final public class NWListener: CustomDebugStringConvertible {
    internal let _l: UnsafeMutableRawPointer   // nw_listener_t +1
    internal let _lk = _MosLock()
    internal var _state: State = .setup
    internal var _stateHandler: (@Sendable (_ newState: State) -> Void)?
    internal var _connHandler: (@Sendable (_ connection: NWConnection) -> Void)?
    internal var _service: Service?
    internal var _regHandler: (@Sendable (_ change: ServiceRegistrationChange) -> Void)?
    internal var _queue: DispatchQueue?
    internal var _started = false

    final public let parameters: NWParameters

    final public var debugDescription: String { "[L] port \(port?.debugDescription ?? "-") \(parameters.debugDescription)" }

    /// o anúncio Bonjour do serviço depende do mDNS, que o mOS ainda não tem: o serviço fica guardado e o handler de
    /// registro não é chamado
    public struct Service: Equatable, CustomDebugStringConvertible, Sendable {
        public let name: String?
        public let type: String
        public let domain: String?
        internal var _txt: Data?
        internal var _noAutoRename = false

        public var txtRecord: Data? { _txt }
        public var txtRecordObject: NWTXTRecord? {
            get { _txt.map { NWTXTRecord($0) } }
            set { _txt = newValue?.data }
        }

        public var noAutoRename: Bool {
            get { _noAutoRename }
            set { _noAutoRename = newValue }
        }

        public init(name: String? = nil, type: String, domain: String? = nil, txtRecord: Data? = nil) {
            self.name = name
            self.type = type
            self.domain = domain
            self._txt = txtRecord
        }
        public init(name: String? = nil, type: String, domain: String? = nil, txtRecord: NWTXTRecord) {
            self.init(name: name, type: type, domain: domain, txtRecord: txtRecord.data)
        }
        public init(applicationService: String) {
            self.init(name: applicationService, type: "_applicationservice._tcp", domain: nil, txtRecord: nil)
        }

        public var debugDescription: String { "\(name ?? "").\(type).\(domain ?? "local.")" }

        public static func == (lhs: Service, rhs: Service) -> Bool {
            lhs.name == rhs.name && lhs.type == rhs.type && lhs.domain == rhs.domain && lhs.txtRecord == rhs.txtRecord
        }
    }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case ready
        case failed(NWError)
        case cancelled
        public static func == (a: State, b: State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }
    }

    public enum ServiceRegistrationChange: Sendable {
        case add(NWEndpoint)
        case remove(NWEndpoint)
    }

    public static let InfiniteConnectionLimit: Int = -1

    public init(using: NWParameters, on: NWEndpoint.Port = .any) throws {
        parameters = using
        let l = on == .any ? nw_listener_create(using._nw.p) : nw_listener_create_with_port(String(on.rawValue), using._nw.p)
        guard let l = l else { throw NWError.posix(.EINVAL) }
        _l = l
    }

    convenience public init(service: NWListener.Service, using parameters: NWParameters) throws {
        try self.init(using: parameters)
        _service = service
    }

    deinit {
        nw_listener_cancel(_l)
        nw_release(_l)
    }

    @preconcurrency final public var newConnectionHandler: (@Sendable (_ connection: NWConnection) -> Void)? {
        get { _lk.run { _connHandler } }
        set { _lk.run { _connHandler = newValue } }
    }

    final public var state: State { _lk.run { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ newState: State) -> Void)? {
        get { _lk.run { _stateHandler } }
        set { _lk.run { _stateHandler = newValue } }
    }

    final public var service: Service? {
        get { _lk.run { _service } }
        set { _lk.run { _service = newValue } }
    }

    final public var newConnectionLimit: Int {
        get { Int(Int32(bitPattern: nw_listener_get_new_connection_limit(_l))) }
        set { nw_listener_set_new_connection_limit(_l, UInt32(bitPattern: Int32(clamping: newValue))) }
    }

    /// a porta de verdade (a do kernel, quando o app pediu .any) depois do ready
    final public var port: NWEndpoint.Port? {
        let p = nw_listener_get_port(_l)
        return p == 0 ? nil : NWEndpoint.Port(rawValue: p)
    }

    @preconcurrency final public var serviceRegistrationUpdateHandler: (@Sendable (_ change: ServiceRegistrationChange) -> Void)? {
        get { _lk.run { _regHandler } }
        set { _lk.run { _regHandler = newValue } }
    }

    final public var queue: DispatchQueue? { _lk.run { _queue } }

    internal func _set(_ s: State) {
        let h = _lk.run { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
    }

    final public func start(queue: DispatchQueue) {
        let first = _lk.run { () -> Bool in
            if _started { return false }
            _started = true
            _queue = queue
            return true
        }
        guard first else { return }
        nw_listener_set_queue(_l, queue)
        nw_listener_set_state_changed_handler(_l) { st, err in
            let e = NWError(_nw: err)
            switch Int(st) {
            case mos_nw_listener_state_waiting: self._set(.waiting(e ?? .posix(.ENETDOWN)))
            case mos_nw_listener_state_ready: self._set(.ready)
            case mos_nw_listener_state_failed: self._set(.failed(e ?? .posix(.EADDRINUSE)))
            case mos_nw_listener_state_cancelled:
                self._set(.cancelled)
                nw_listener_set_state_changed_handler(self._l, nil)
                nw_listener_set_new_connection_handler(self._l, nil)
            default: break
            }
        }
        nw_listener_set_new_connection_handler(_l) { [weak self] c in
            guard let self = self else { return }
            let p: NWParameters
            if let cp = nw_connection_copy_parameters(c) {
                p = NWParameters(_nw: cp)
                p._framers = self.parameters._framers
            } else {
                p = self.parameters.copy()
            }
            let conn = NWConnection(_accepted: c, parameters: p)
            if let h = self.newConnectionHandler { h(conn) } else { conn.cancel() }
        }
        nw_listener_start(_l)
    }

    final public func cancel() { nw_listener_cancel(_l) }
}

extension NWListener: @unchecked Sendable {}

// ---------------------------------------------------------------- NWBrowser

final public class NWBrowser: CustomDebugStringConvertible {
    public enum Descriptor: Sendable {
        case bonjour(type: String, domain: String?)
        case bonjourWithTXTRecord(type: String, domain: String?)
        case applicationService(name: String)
    }

    public struct Result: Hashable, Sendable {
        public let endpoint: NWEndpoint
        public let interfaces: [NWInterface]
        public let metadata: Metadata

        public enum Metadata: Equatable, CustomDebugStringConvertible, Sendable {
            case none
            case bonjour(_: NWTXTRecord)
            public static func == (lhs: Metadata, rhs: Metadata) -> Bool {
                switch (lhs, rhs) {
                case (.none, .none): return true
                case (.bonjour(let a), .bonjour(let b)): return a == b
                default: return false
                }
            }
            public var debugDescription: String {
                switch self {
                case .none: return "none"
                case .bonjour(let t): return t.debugDescription
                }
            }
        }

        public static func == (lhs: Result, rhs: Result) -> Bool { lhs.endpoint == rhs.endpoint }
        public func hash(into hasher: inout Hasher) { hasher.combine(endpoint) }

        public enum Change: Hashable, Sendable {
            case identical
            case added(Result)
            case removed(Result)
            case changed(old: Result, new: Result, flags: Flags)

            public static func == (lhs: Change, rhs: Change) -> Bool {
                switch (lhs, rhs) {
                case (.identical, .identical): return true
                case (.added(let a), .added(let b)), (.removed(let a), .removed(let b)): return a == b
                case (.changed(let a, let b, let f), .changed(let c, let d, let g)): return a == c && b == d && f == g
                default: return false
                }
            }
            public func hash(into hasher: inout Hasher) {
                switch self {
                case .identical: hasher.combine(0)
                case .added(let r): hasher.combine(1); hasher.combine(r)
                case .removed(let r): hasher.combine(2); hasher.combine(r)
                case .changed(let o, let n, let f): hasher.combine(3); hasher.combine(o); hasher.combine(n); hasher.combine(f.rawValue)
                }
            }

            public struct Flags: OptionSet, Hashable, Sendable {
                public let rawValue: UInt8
                public init(rawValue: UInt8) { self.rawValue = rawValue }
                public static let identical = Flags(rawValue: 1 << 0)
                public static let interfaceAdded = Flags(rawValue: 1 << 1)
                public static let interfaceRemoved = Flags(rawValue: 1 << 2)
                public static let metadataChanged = Flags(rawValue: 1 << 3)
            }

            public init(between old: Result?, _ new: Result?) {
                switch (old, new) {
                case (nil, let n?): self = .added(n)
                case (let o?, nil): self = .removed(o)
                case (let o?, let n?):
                    var f: Flags = []
                    if Set(n.interfaces).subtracting(o.interfaces).count > 0 { f.insert(.interfaceAdded) }
                    if Set(o.interfaces).subtracting(n.interfaces).count > 0 { f.insert(.interfaceRemoved) }
                    if o.metadata != n.metadata { f.insert(.metadataChanged) }
                    self = f.isEmpty ? .identical : .changed(old: o, new: n, flags: f)
                default: self = .identical
                }
            }
        }
    }

    public enum State: Equatable, Sendable {
        case setup
        case ready
        case failed(NWError)
        case cancelled
        case waiting(NWError)
        public static func == (a: State, b: State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }
    }

    internal let _lk = _MosLock()
    internal var _state: State = .setup
    internal var _queue: DispatchQueue?
    internal var _stateHandler: (@Sendable (_ newState: State) -> Void)?
    internal var _resultsHandler: (@Sendable (_ newResults: Set<Result>, _ changes: Set<Result.Change>) -> Void)?

    final public let descriptor: Descriptor
    final public let parameters: NWParameters

    public init(for descriptor: Descriptor, using parameters: NWParameters) {
        self.descriptor = descriptor
        self.parameters = parameters
    }

    final public var debugDescription: String {
        switch descriptor {
        case .bonjour(let t, let d), .bonjourWithTXTRecord(let t, let d): return "[B] \(t).\(d ?? "local.")"
        case .applicationService(let n): return "[B] \(n)"
        }
    }

    final public var state: State { _lk.run { _state } }
    /// sem mDNS no mOS: nenhum serviço é achado
    final public var browseResults: Set<Result> { [] }
    final public var queue: DispatchQueue? { _lk.run { _queue } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ newState: State) -> Void)? {
        get { _lk.run { _stateHandler } }
        set { _lk.run { _stateHandler = newValue } }
    }
    @preconcurrency final public var browseResultsChangedHandler: (@Sendable (_ newResults: Set<Result>, _ changes: Set<Result.Change>) -> Void)? {
        get { _lk.run { _resultsHandler } }
        set { _lk.run { _resultsHandler = newValue } }
    }

    internal func _set(_ s: State) {
        let h = _lk.run { () -> (@Sendable (State) -> Void)? in
            if _state == .cancelled { return nil }
            _state = s
            return _stateHandler
        }
        h?(s)
    }

    final public func start(queue: DispatchQueue) {
        let first = _lk.run { () -> Bool in
            if _queue != nil { return false }
            _queue = queue
            return true
        }
        guard first else { return }
        queue.async { self._set(.ready) }
    }

    final public func cancel() {
        let q = _lk.run { _queue }
        if let q = q { q.async { self._set(.cancelled) } } else { _set(.cancelled) }
    }
}

extension NWBrowser: @unchecked Sendable {}
