// mOS — overlay Swift do Network.framework: NWConnection (com ContentContext, SendCompletion e os relatórios de
// estabelecimento e de transferência), por cima de nw_connection_* do libSystem (nwnet.c, nwnet_ext.c): TCP, UDP,
// TLS e WebSocket de verdade pela pilha do kernel. Declarações do Network.swiftinterface.
// Os handlers C guardam a NWConnection (como no macOS, a conexão vive enquanto roda); no estado .cancelled eles são
// trocados por nil e o ciclo se desfaz.
import Dispatch
import Foundation

@_objcRuntimeName(_TtC7Network13_NWConnection)
final public class NWConnection: CustomDebugStringConvertible {
    /// nil só para um endpoint que o libSystem não representa (caminho unix): a conexão falha no start
    internal let _nw: nw_connection_t?
    internal let _lock = _NWLock()
    internal var _state: State = .setup
    internal var _queue: DispatchQueue?
    internal var _stateHandler: (@Sendable (_ state: NWConnection.State) -> Void)?
    internal var _pathHandler: (@Sendable (_ newPath: NWPath) -> Void)?
    internal var _viabilityHandler: (@Sendable (_ newIsViable: Bool) -> Void)?
    internal var _betterPathHandler: (@Sendable (_ newHasBetterPath: Bool) -> Void)?

    final public var debugDescription: String { "[C] \(endpoint.debugDescription) \(state)" }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case preparing
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: NWConnection.State, b: NWConnection.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.preparing, .preparing), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        /// nw_connection_state_t: invalid 0, waiting 1, preparing 2, ready 3, failed 4, cancelled 5
        internal init(_nw s: Int32, _ e: nw_error_t?) {
            switch s {
            case 1: self = .waiting(NWError._from(e) ?? .posix(.ENETDOWN))
            case 2: self = .preparing
            case 3: self = .ready
            case 4: self = .failed(NWError._from(e) ?? .posix(.ECONNABORTED))
            case 5: self = .cancelled
            default: self = .setup
            }
        }
    }

    final public var state: NWConnection.State { _lock.sync { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ state: NWConnection.State) -> Void)? {
        get { _lock.sync { _stateHandler } }
        set { _lock.sync { _stateHandler = newValue } }
    }

    final public var maximumDatagramSize: Int { _nw.map { Int(nw_connection_get_maximum_datagram_size($0)) } ?? 0 }

    final public var currentPath: NWPath? {
        guard let c = _nw, let p = nw_connection_copy_current_path(c) else { return nil }
        return NWPath(p)
    }

    @preconcurrency final public var pathUpdateHandler: (@Sendable (_ newPath: NWPath) -> Void)? {
        get { _lock.sync { _pathHandler } }
        set { _lock.sync { _pathHandler = newValue } }
    }

    @preconcurrency final public var viabilityUpdateHandler: (@Sendable (_ newIsViable: Bool) -> Void)? {
        get { _lock.sync { _viabilityHandler } }
        set { _lock.sync { _viabilityHandler = newValue } }
    }

    @preconcurrency final public var betterPathUpdateHandler: (@Sendable (_ newHasBetterPath: Bool) -> Void)? {
        get { _lock.sync { _betterPathHandler } }
        set { _lock.sync { _betterPathHandler = newValue } }
    }

    final public let endpoint: NWEndpoint
    final public let parameters: NWParameters

    public init(to: NWEndpoint, using: NWParameters) {
        endpoint = to
        parameters = using
        _nw = to._nw.map { nw_connection_create($0, using._nw) }
    }

    /// conexão que já existe no libSystem (a nova do listener, a extraída de um grupo)
    internal init(_nwConnection c: nw_connection_t) {
        _nw = c
        endpoint = NWEndpoint(_nw: nw_connection_copy_endpoint(c))
        parameters = NWParameters(_nw: nw_connection_copy_parameters(c))
    }

    convenience public init(host: NWEndpoint.Host, port: NWEndpoint.Port, using: NWParameters) {
        self.init(to: .hostPort(host: host, port: port), using: using)
    }

    internal func _setState(_ s: State) {
        let h = _lock.sync { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
        if case .cancelled = s, let c = _nw {
            // solta os handlers C, que guardam esta conexão
            nw_connection_set_state_changed_handler(c, nil)
            nw_connection_set_viability_changed_handler(c, nil)
            nw_connection_set_better_path_available_handler(c, nil)
            nw_connection_set_path_changed_handler(c, nil)
        }
    }

    final public func start(queue: DispatchQueue) {
        _lock.sync { _queue = queue }
        guard let c = _nw else {
            // o libSystem não tem endpoint unix (nw_endpoint_create_address só aceita AF_INET/AF_INET6)
            queue.async { self._setState(.failed(.posix(.EAFNOSUPPORT))) }
            return
        }
        nw_connection_set_queue(c, queue)
        nw_connection_set_state_changed_handler(c) { s, e in self._setState(State(_nw: s, e)) }
        nw_connection_set_viability_changed_handler(c) { v in self.viabilityUpdateHandler?(v) }
        nw_connection_set_better_path_available_handler(c) { v in self.betterPathUpdateHandler?(v) }
        nw_connection_set_path_changed_handler(c) { p in self.pathUpdateHandler?(NWPath(p)) }
        nw_connection_start(c)
    }

    final public var queue: DispatchQueue? { _lock.sync { _queue } }

    final public func cancel() {
        if let c = _nw { nw_connection_cancel(c) } else { _setState(.cancelled) }
    }
    final public func forceCancel() {
        if let c = _nw { nw_connection_force_cancel(c) } else { _setState(.cancelled) }
    }
    final public func cancelCurrentEndpoint() { if let c = _nw { nw_connection_cancel_current_endpoint(c) } }
    final public func restart() { if let c = _nw { nw_connection_restart(c) } }

    @_objcRuntimeName(_TtCC7Network13_NWConnection14ContentContext)
    public class ContentContext: @unchecked Sendable {
        internal let _nw: nw_content_context_t

        final public let identifier: String
        final public let expirationMilliseconds: UInt64
        final public let relativePriority: Double
        final public let antecedent: NWConnection.ContentContext?
        final public let isFinal: Bool

        public var protocolMetadata: [NWProtocolMetadata] {
            var out: [NWProtocolMetadata] = []
            nw_content_context_foreach_protocol_metadata(_nw) { m in out.append(NWProtocolMetadata._wrap(m)) }
            return out
        }

        public func protocolMetadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
            guard let d = definition._nw, let m = nw_content_context_copy_protocol_metadata(_nw, d) else { return nil }
            return NWProtocolMetadata._wrap(m)
        }

        public init(identifier: String, expiration: UInt64 = 0, priority: Double = 0.5, isFinal: Bool = false,
                    antecedent: NWConnection.ContentContext? = nil, metadata: [NWProtocolMetadata]? = []) {
            let c = nw_content_context_create(identifier)
            nw_content_context_set_expiration_milliseconds(c, expiration)
            nw_content_context_set_relative_priority(c, priority)
            nw_content_context_set_is_final(c, isFinal)
            nw_content_context_set_antecedent(c, antecedent?._nw)
            for m in metadata ?? [] { if let n = m._nw { nw_content_context_set_metadata_for_protocol(c, n) } }
            _nw = c
            self.identifier = identifier
            self.expirationMilliseconds = expiration
            self.relativePriority = priority
            self.isFinal = isFinal
            self.antecedent = antecedent
        }

        /// contexto que veio do C (recebido): os valores são lidos dele
        internal init(_nw c: nw_content_context_t) {
            _nw = c
            identifier = String(cString: nw_content_context_get_identifier(c))
            expirationMilliseconds = nw_content_context_get_expiration_milliseconds(c)
            relativePriority = nw_content_context_get_relative_priority(c)
            isFinal = nw_content_context_get_is_final(c)
            antecedent = nw_content_context_copy_antecedent(c).map { ContentContext(_nw: $0) }
        }

        /// os contextos globais do libSystem nascem com as classes nw_* (nw_init_classes): o objeto criado aqui
        /// garante que elas existem antes de ler o global
        internal static func _global(_ read: () -> nw_content_context_t?, _ name: String, final: Bool) -> nw_content_context_t {
            let probe = nw_content_context_create(name)
            if let g = read() { return g }
            nw_content_context_set_is_final(probe, final)
            return probe
        }

        public static let defaultMessage = ContentContext(_nw: _global({ _nw_content_context_default_message }, "default_message", final: true))
        public static let finalMessage = ContentContext(_nw: _global({ _nw_content_context_final_send }, "final_send", final: true))
        public static let defaultStream = ContentContext(_nw: _global({ _nw_content_context_default_stream }, "default_stream", final: false))
    }

    internal func _noConnection<T>(_ completion: @escaping (T) -> Void, _ value: T) {
        (queue ?? DispatchQueue.main).async { completion(value) }
    }

    @preconcurrency
    final public func receive(minimumIncompleteLength: Int, maximumLength: Int,
                              completion: @escaping @Sendable (_ content: Data?, _ contentContext: NWConnection.ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        guard let c = _nw else { return _noConnection({ completion(nil, nil, true, $0) }, NWError.posix(.ENOTCONN)) }
        nw_connection_receive(c, UInt32(clamping: minimumIncompleteLength), UInt32(clamping: maximumLength)) { d, ctx, done, e in
            completion(_nwData(d), ctx.map { ContentContext(_nw: $0) }, done, NWError._from(e))
        }
    }

    @preconcurrency
    final public func receiveDiscontiguous(minimumIncompleteLength: Int, maximumLength: Int,
                                           completion: @escaping @Sendable (_ content: DispatchData?, _ contentContext: NWConnection.ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        guard let c = _nw else { return _noConnection({ completion(nil, nil, true, $0) }, NWError.posix(.ENOTCONN)) }
        nw_connection_receive(c, UInt32(clamping: minimumIncompleteLength), UInt32(clamping: maximumLength)) { d, ctx, done, e in
            completion(_nwDispatchDataValue(d), ctx.map { ContentContext(_nw: $0) }, done, NWError._from(e))
        }
    }

    @preconcurrency
    final public func receiveMessage(completion: @escaping @Sendable (_ content: Data?, _ contentContext: NWConnection.ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        guard let c = _nw else { return _noConnection({ completion(nil, nil, true, $0) }, NWError.posix(.ENOTCONN)) }
        nw_connection_receive_message(c) { d, ctx, done, e in
            completion(_nwData(d), ctx.map { ContentContext(_nw: $0) }, done, NWError._from(e))
        }
    }

    @preconcurrency
    final public func receiveMessageDiscontiguous(completion: @escaping @Sendable (_ content: DispatchData?, _ contentContext: NWConnection.ContentContext?, _ isComplete: Bool, _ error: NWError?) -> Void) {
        guard let c = _nw else { return _noConnection({ completion(nil, nil, true, $0) }, NWError.posix(.ENOTCONN)) }
        nw_connection_receive_message(c) { d, ctx, done, e in
            completion(_nwDispatchDataValue(d), ctx.map { ContentContext(_nw: $0) }, done, NWError._from(e))
        }
    }

    public enum SendCompletion {
        @preconcurrency case contentProcessed(@Sendable (_ error: NWError?) -> Void)
        /// conteúdo idempotente (dados do TCP Fast Open): sem aviso de envio
        case idempotent

        internal var _block: (nw_error_t?) -> Void {
            switch self {
            case .contentProcessed(let f): return { e in f(NWError._from(e)) }
            case .idempotent: return { _ in }
            }
        }
    }

    internal func _send(_ d: __DispatchData?, _ ctx: ContentContext, _ isComplete: Bool, _ completion: SendCompletion) {
        guard let c = _nw else {
            if case .contentProcessed(let f) = completion { _noConnection(f, NWError.posix(.ENOTCONN)) }
            return
        }
        nw_connection_send(c, d, ctx._nw, isComplete, completion._block)
    }

    @preconcurrency
    final public func send(content: Data?, contentContext: NWConnection.ContentContext = .defaultMessage, isComplete: Bool = true,
                           completion: NWConnection.SendCompletion) {
        _send(content.map { _nwDispatchData($0) }, contentContext, isComplete, completion)
    }

    @usableFromInline
    @preconcurrency
    final internal func send(discontiguousContent: DispatchData, contentContext: NWConnection.ContentContext = .defaultMessage,
                             isComplete: Bool = true, completion: NWConnection.SendCompletion) {
        _send(_nwDispatchData(discontiguousContent), contentContext, isComplete, completion)
    }

    @preconcurrency @inlinable
    final public func send<Content>(content: Content?, contentContext: NWConnection.ContentContext = .defaultMessage, isComplete: Bool = true,
                                    completion: NWConnection.SendCompletion) where Content: DataProtocol {
        if let dispatchData = content as? DispatchData {
            send(discontiguousContent: dispatchData, contentContext: contentContext, isComplete: isComplete, completion: completion)
        } else if let data = content as? Data {
            send(content: data, contentContext: contentContext, isComplete: isComplete, completion: completion)
        } else if let content = content {
            send(content: Data(content), contentContext: contentContext, isComplete: isComplete, completion: completion)
        } else {
            send(content: nil, contentContext: contentContext, isComplete: isComplete, completion: completion)
        }
    }

    final public func batch(_ block: () -> Void) {
        guard let c = _nw else { return block() }
        nw_connection_batch(c, block)
    }

    final public func metadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
        guard let c = _nw, let d = definition._nw, let m = nw_connection_copy_protocol_metadata(c, d) else { return nil }
        return NWProtocolMetadata._wrap(m)
    }

    // ------------------------------------------------------------ relatórios

    public struct EstablishmentReport: CustomDebugStringConvertible, Sendable {
        public var debugDescription: String {
            "duration \(duration)s, attempts \(previousAttemptCount + 1), \(resolutions.count) resolutions, \(handshakes.count) handshakes"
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

                public static func == (a: NWConnection.EstablishmentReport.Resolution.Source,
                                       b: NWConnection.EstablishmentReport.Resolution.Source) -> Bool {
                    switch (a, b) {
                    case (.query, .query), (.cache, .cache), (.expiredCache, .expiredCache): return true
                    default: return false
                    }
                }
            }

            public let source: NWConnection.EstablishmentReport.Resolution.Source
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

                public static func == (a: NWConnection.EstablishmentReport.Resolution.DNSProtocol,
                                       b: NWConnection.EstablishmentReport.Resolution.DNSProtocol) -> Bool {
                    switch (a, b) {
                    case (.unknown, .unknown), (.udp, .udp), (.tcp, .tcp), (.tls, .tls), (.https, .https): return true
                    default: return false
                    }
                }
            }

            internal let _dnsProtocol: DNSProtocol
            public var dnsProtocol: NWConnection.EstablishmentReport.Resolution.DNSProtocol { _dnsProtocol }

            /// nw_report_resolution_source_t: query 1, cache 2, expired_cache 3;
            /// nw_report_resolution_protocol_t: unknown 0, udp 1, tcp 2, tls 3, https 4
            internal init(_nw r: nw_resolution_report_t) {
                switch nw_resolution_report_get_source(r) {
                case 2: source = .cache
                case 3: source = .expiredCache
                default: source = .query
                }
                duration = TimeInterval(nw_resolution_report_get_milliseconds(r)) / 1000
                endpointCount = Int(nw_resolution_report_get_endpoint_count(r))
                successfulEndpoint = NWEndpoint(_nw: nw_resolution_report_copy_successful_endpoint(r))
                preferredEndpoint = NWEndpoint(_nw: nw_resolution_report_copy_preferred_endpoint(r))
                switch nw_resolution_report_get_protocol(r) {
                case 1: _dnsProtocol = .udp
                case 2: _dnsProtocol = .tcp
                case 3: _dnsProtocol = .tls
                case 4: _dnsProtocol = .https
                default: _dnsProtocol = .unknown
                }
            }
        }

        public let resolutions: [NWConnection.EstablishmentReport.Resolution]

        public struct Handshake: Sendable {
            public let definition: NWProtocolDefinition
            public let handshakeDuration: TimeInterval
            public let handshakeRTT: TimeInterval
        }

        public let handshakes: [NWConnection.EstablishmentReport.Handshake]

        internal init(_nw r: nw_establishment_report_t) {
            duration = TimeInterval(nw_establishment_report_get_duration_milliseconds(r)) / 1000
            attemptStartedAfterInterval = TimeInterval(nw_establishment_report_get_attempt_started_after_milliseconds(r)) / 1000
            previousAttemptCount = Int(nw_establishment_report_get_previous_attempt_count(r))
            usedProxy = nw_establishment_report_get_used_proxy(r)
            proxyConfigured = nw_establishment_report_get_proxy_configured(r)
            proxyEndpoint = nw_establishment_report_copy_proxy_endpoint(r).map { NWEndpoint(_nw: $0) }
            var res: [Resolution] = []
            nw_establishment_report_enumerate_resolution_reports(r) { rr in
                res.append(Resolution(_nw: rr))
                return true
            }
            resolutions = res
            var hs: [Handshake] = []
            nw_establishment_report_enumerate_protocols(r) { d, ms, rtt in
                hs.append(Handshake(definition: NWProtocolDefinition._wrap(d), handshakeDuration: TimeInterval(ms) / 1000,
                                    handshakeRTT: TimeInterval(rtt) / 1000))
                return true
            }
            handshakes = hs
        }
    }

    @preconcurrency
    final public func requestEstablishmentReport(queue: DispatchQueue, completion: @escaping @Sendable (_ report: NWConnection.EstablishmentReport?) -> Void) {
        guard let c = _nw else { return queue.async { completion(nil) } }
        nw_connection_access_establishment_report(c, queue) { r in completion(r.map { EstablishmentReport(_nw: $0) }) }
    }

    public struct DataTransferReport: CustomDebugStringConvertible, Sendable {
        public var debugDescription: String {
            "duration \(duration)s, sent \(aggregatePathReport.sentApplicationByteCount) B, received \(aggregatePathReport.receivedApplicationByteCount) B"
        }

        public let duration: TimeInterval

        public struct PathReport: Sendable {
            public let interface: NWInterface
            internal let _radio: Int32
            public var radioType: NWInterface.RadioType? { NWInterface.RadioType(_nw: _radio) }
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

            internal init(_ r: nw_data_transfer_report_t, _ i: UInt32) {
                interface = nw_data_transfer_report_copy_path_interface(r, i).map { NWInterface($0) }
                    ?? NWInterface(_type: .other, name: "", index: 0)
                _radio = nw_data_transfer_report_get_path_radio_type(r, i)
                receivedIPPacketCount = nw_data_transfer_report_get_received_ip_packet_count(r, i)
                sentIPPacketCount = nw_data_transfer_report_get_sent_ip_packet_count(r, i)
                receivedTransportByteCount = nw_data_transfer_report_get_received_transport_byte_count(r, i)
                receivedTransportDuplicateByteCount = nw_data_transfer_report_get_received_transport_duplicate_byte_count(r, i)
                receivedTransportOutOfOrderByteCount = nw_data_transfer_report_get_received_transport_out_of_order_byte_count(r, i)
                sentTransportByteCount = nw_data_transfer_report_get_sent_transport_byte_count(r, i)
                retransmittedTransportByteCount = nw_data_transfer_report_get_sent_transport_retransmitted_byte_count(r, i)
                transportSmoothedRTT = TimeInterval(nw_data_transfer_report_get_transport_smoothed_rtt_milliseconds(r, i)) / 1000
                transportMinimumRTT = TimeInterval(nw_data_transfer_report_get_transport_minimum_rtt_milliseconds(r, i)) / 1000
                transportRTTVariance = TimeInterval(nw_data_transfer_report_get_transport_rtt_variance(r, i)) / 1000
                receivedApplicationByteCount = nw_data_transfer_report_get_received_application_byte_count(r, i)
                sentApplicationByteCount = nw_data_transfer_report_get_sent_application_byte_count(r, i)
            }
        }

        public let aggregatePathReport: NWConnection.DataTransferReport.PathReport
        public let pathReports: [NWConnection.DataTransferReport.PathReport]

        /// NW_ALL_PATHS (UINT32_MAX) é o agregado
        internal init(_nw r: nw_data_transfer_report_t) {
            duration = TimeInterval(nw_data_transfer_report_get_duration_milliseconds(r)) / 1000
            aggregatePathReport = PathReport(r, UInt32.max)
            pathReports = (0..<nw_data_transfer_report_get_path_count(r)).map { PathReport(r, $0) }
        }
    }

    public class PendingDataTransferReport: @unchecked Sendable {
        internal let _nw: nw_data_transfer_report_t?

        internal init(_nw r: nw_data_transfer_report_t?) { _nw = r }

        @preconcurrency
        public func collect(queue: DispatchQueue, completion: @escaping @Sendable (_ report: NWConnection.DataTransferReport) -> Void) {
            guard let r = _nw else { return }
            nw_data_transfer_report_collect(r, queue) { rr in completion(DataTransferReport(_nw: rr)) }
        }
    }

    final public func startDataTransferReport() -> NWConnection.PendingDataTransferReport {
        PendingDataTransferReport(_nw: _nw.map { nw_connection_create_new_data_transfer_report($0) })
    }
}

extension NWConnection: @unchecked Sendable {}
extension NWConnection.EstablishmentReport.Resolution.Source: Equatable {}
extension NWConnection.EstablishmentReport.Resolution.Source: Hashable {}
extension NWConnection.EstablishmentReport.Resolution.DNSProtocol: Equatable {}
extension NWConnection.EstablishmentReport.Resolution.DNSProtocol: Hashable {}
