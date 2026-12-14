// mOS — overlay Swift do Network.framework: os protocolos (TCP, UDP, IP, TLS, WebSocket, QUIC), com Options e
// Metadata por cima de nw_protocol_options_t / nw_protocol_metadata_t do libSystem (nwnet.c). Boa parte das opções
// do C só tem setter (nw_tcp_options_set_*): o getter Swift devolve o último valor posto, guardado aqui, que é o
// que o objeto C tem. Declarações do Network.swiftinterface.
import Dispatch
import Foundation

/// sec_protocol_options_t/sec_protocol_metadata_t de um objeto que o C não deu: os sec_protocol_* do libSystem
/// conferem a classe e tratam outro objeto como "sem sessão" (nwnet.c), então o próprio objeto nw serve de alça
@inline(__always)
internal func _nwSecHandle<T>(_ o: AnyObject, as: T.Type) -> T { unsafeBitCast(o, to: T.self) }

// ---------------------------------------------------------------- TCP

@_objcRuntimeName(_TtC7Network14_NWProtocolTCP)
public class NWProtocolTCP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_tcp_definition(), name: "tcp")

    @_objcRuntimeName(_TtCC7Network14_NWProtocolTCP7Options)
    public class Options: NWProtocolOptions {
        internal var _noDelay = false, _noPush = false, _noOptions = false, _keepalive = false
        internal var _kaCount = 0, _kaIdle = 0, _kaInterval = 0, _mss = 0, _connTimeout = 0, _persist = 0, _dropTime = 0
        internal var _finDrop = false, _noAckStretch = false, _fastOpen = false, _noECN = false

        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_tcp_create_options()) }

        private var o: nw_protocol_options_t { _nw! }

        public var noDelay: Bool {
            get { _noDelay }
            set { _noDelay = newValue; nw_tcp_options_set_no_delay(o, newValue) }
        }
        public var noPush: Bool {
            get { _noPush }
            set { _noPush = newValue; nw_tcp_options_set_no_push(o, newValue) }
        }
        public var noOptions: Bool {
            get { _noOptions }
            set { _noOptions = newValue; nw_tcp_options_set_no_options(o, newValue) }
        }
        public var enableKeepalive: Bool {
            get { _keepalive }
            set { _keepalive = newValue; nw_tcp_options_set_enable_keepalive(o, newValue) }
        }
        public var keepaliveCount: Int {
            get { _kaCount }
            set { _kaCount = newValue; nw_tcp_options_set_keepalive_count(o, UInt32(clamping: newValue)) }
        }
        public var keepaliveIdle: Int {
            get { _kaIdle }
            set { _kaIdle = newValue; nw_tcp_options_set_keepalive_idle_time(o, UInt32(clamping: newValue)) }
        }
        public var keepaliveInterval: Int {
            get { _kaInterval }
            set { _kaInterval = newValue; nw_tcp_options_set_keepalive_interval(o, UInt32(clamping: newValue)) }
        }
        public var maximumSegmentSize: Int {
            get { _mss }
            set { _mss = newValue; nw_tcp_options_set_maximum_segment_size(o, UInt32(clamping: newValue)) }
        }
        public var connectionTimeout: Int {
            get { _connTimeout }
            set { _connTimeout = newValue; nw_tcp_options_set_connection_timeout(o, UInt32(clamping: newValue)) }
        }
        public var persistTimeout: Int {
            get { _persist }
            set { _persist = newValue; nw_tcp_options_set_persist_timeout(o, UInt32(clamping: newValue)) }
        }
        public var connectionDropTime: Int {
            get { _dropTime }
            set { _dropTime = newValue; nw_tcp_options_set_retransmit_connection_drop_time(o, UInt32(clamping: newValue)) }
        }
        public var retransmitFinDrop: Bool {
            get { _finDrop }
            set { _finDrop = newValue; nw_tcp_options_set_retransmit_fin_drop(o, newValue) }
        }
        public var disableAckStretching: Bool {
            get { _noAckStretch }
            set { _noAckStretch = newValue; nw_tcp_options_set_disable_ack_stretching(o, newValue) }
        }
        public var enableFastOpen: Bool {
            get { _fastOpen }
            set { _fastOpen = newValue; nw_tcp_options_set_enable_fast_open(o, newValue) }
        }
        public var disableECN: Bool {
            get { _noECN }
            set { _noECN = newValue; nw_tcp_options_set_disable_ecn(o, newValue) }
        }
    }

    @_objcRuntimeName(_TtCC7Network14_NWProtocolTCP8Metadata)
    public class Metadata: NWProtocolMetadata {
        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }

        public var availableReceiveBuffer: UInt32 { _nw.map { nw_tcp_get_available_receive_buffer($0) } ?? 0 }
        public var availableSendBuffer: UInt32 { _nw.map { nw_tcp_get_available_send_buffer($0) } ?? 0 }

        /// nil tira o limite (0 no C). O libSystem guarda o valor e não tem como aplicar o pacing ao socket (ENOTSUP)
        public func setMaximumPacingRateBytesPerSecond(_ maximumPacingRateBytesPerSecond: UInt64?) {
            guard let m = _nw else { return }
            nw_tcp_set_max_pacing_rate(m, maximumPacingRateBytesPerSecond ?? 0)
        }
    }
}

// ---------------------------------------------------------------- UDP

@_objcRuntimeName(_TtC7Network14_NWProtocolUDP)
public class NWProtocolUDP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_udp_definition(), name: "udp")

    @_objcRuntimeName(_TtCC7Network14_NWProtocolUDP7Options)
    public class Options: NWProtocolOptions {
        internal var _noChecksum = false
        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_udp_create_options()) }

        public var preferNoChecksum: Bool {
            get { _noChecksum }
            set { _noChecksum = newValue; if let o = _nw { nw_udp_options_set_prefer_no_checksum(o, newValue) } }
        }
    }

    @_objcRuntimeName(_TtCC7Network14_NWProtocolUDP8Metadata)
    public class Metadata: NWProtocolMetadata {
        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_udp_create_metadata()) }
    }
}

// ---------------------------------------------------------------- IP

@_objcRuntimeName(_TtC7Network13_NWProtocolIP)
public class NWProtocolIP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_ip_definition(), name: "ip")

    @_objcRuntimeName(_TtCC7Network13_NWProtocolIP7Options)
    public class Options: NWProtocolOptions {
        public enum Version {
            case any
            case v4
            case v6

            public static func == (a: NWProtocolIP.Options.Version, b: NWProtocolIP.Options.Version) -> Bool {
                switch (a, b) {
                case (.any, .any), (.v4, .v4), (.v6, .v6): return true
                default: return false
                }
            }

            /// nw_ip_version_t: any 0, v4 4, v6 6
            internal var _nw: Int32 {
                switch self {
                case .any: return 0
                case .v4: return 4
                case .v6: return 6
                }
            }
        }

        public enum AddressPreference {
            case `default`
            case temporary
            case stable

            public static func == (a: NWProtocolIP.Options.AddressPreference, b: NWProtocolIP.Options.AddressPreference) -> Bool {
                switch (a, b) {
                case (.default, .default), (.temporary, .temporary), (.stable, .stable): return true
                default: return false
                }
            }

            internal var _nw: Int32 {
                switch self {
                case .default: return 0
                case .temporary: return 1
                case .stable: return 2
                }
            }
        }

        internal var _version = Version.any
        internal var _hopLimit: UInt8 = 0
        internal var _minMTU = false, _noFrag = false, _rxTime = false, _noMcastLoop = false
        internal var _pref = AddressPreference.default

        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }

        public var version: NWProtocolIP.Options.Version {
            get { _version }
            set { _version = newValue; if let o = _nw { nw_ip_options_set_version(o, newValue._nw) } }
        }
        public var hopLimit: UInt8 {
            get { _hopLimit }
            set { _hopLimit = newValue; if let o = _nw { nw_ip_options_set_hop_limit(o, newValue) } }
        }
        public var useMinimumMTU: Bool {
            get { _minMTU }
            set { _minMTU = newValue; if let o = _nw { nw_ip_options_set_use_minimum_mtu(o, newValue) } }
        }
        public var disableFragmentation: Bool {
            get { _noFrag }
            set { _noFrag = newValue; if let o = _nw { nw_ip_options_set_disable_fragmentation(o, newValue) } }
        }
        public var shouldCalculateReceiveTime: Bool {
            get { _rxTime }
            set { _rxTime = newValue; if let o = _nw { nw_ip_options_set_calculate_receive_time(o, newValue) } }
        }
        public var localAddressPreference: NWProtocolIP.Options.AddressPreference {
            get { _pref }
            set { _pref = newValue; if let o = _nw { nw_ip_options_set_local_address_preference(o, newValue._nw) } }
        }
        public var disableMulticastLoopback: Bool {
            get { _noMcastLoop }
            set { _noMcastLoop = newValue; if let o = _nw { nw_ip_options_set_disable_multicast_loopback(o, newValue) } }
        }

        /// copia os valores Swift para outro objeto IP (a pilha do C não troca o objeto IP; ProtocolStack.internetProtocol)
        internal func _apply(to o: nw_protocol_options_t) {
            nw_ip_options_set_version(o, _version._nw)
            nw_ip_options_set_hop_limit(o, _hopLimit)
            nw_ip_options_set_use_minimum_mtu(o, _minMTU)
            nw_ip_options_set_disable_fragmentation(o, _noFrag)
            nw_ip_options_set_calculate_receive_time(o, _rxTime)
            nw_ip_options_set_local_address_preference(o, _pref._nw)
            nw_ip_options_set_disable_multicast_loopback(o, _noMcastLoop)
        }
    }

    public enum ECN {
        case nonECT
        case ect0
        case ect1
        case ce

        public static func == (a: NWProtocolIP.ECN, b: NWProtocolIP.ECN) -> Bool {
            switch (a, b) {
            case (.nonECT, .nonECT), (.ect0, .ect0), (.ect1, .ect1), (.ce, .ce): return true
            default: return false
            }
        }
    }

    @_objcRuntimeName(_TtCC7Network13_NWProtocolIP8Metadata)
    public class Metadata: NWProtocolMetadata {
        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_ip_create_metadata()) }

        /// nw_ip_ecn_flag_t: non_ect 0, ect_0 2, ect_1 1, ce 3
        public var ecn: NWProtocolIP.ECN {
            get {
                switch _nw.map({ nw_ip_metadata_get_ecn_flag($0) }) ?? 0 {
                case 2: return .ect0
                case 1: return .ect1
                case 3: return .ce
                default: return .nonECT
                }
            }
            set {
                guard let m = _nw else { return }
                let v: Int32
                switch newValue {
                case .nonECT: v = 0
                case .ect0: v = 2
                case .ect1: v = 1
                case .ce: v = 3
                }
                nw_ip_metadata_set_ecn_flag(m, v)
            }
        }

        public var serviceClass: NWParameters.ServiceClass {
            get { NWParameters.ServiceClass(_nw: _nw.map { nw_ip_metadata_get_service_class($0) } ?? 0) }
            set { if let m = _nw { nw_ip_metadata_set_service_class(m, newValue._nw) } }
        }

        public var receiveTime: UInt64 { _nw.map { nw_ip_metadata_get_receive_time($0) } ?? 0 }
    }
}

extension NWProtocolIP.Metadata {
    /// encadeável: grava o ECN no próprio metadado e o devolve
    public func ecn(_ ecn: NWProtocolIP.ECN) -> Self {
        self.ecn = ecn
        return self
    }

    public func serviceClass(_ serviceClass: NWParameters.ServiceClass) -> Self {
        self.serviceClass = serviceClass
        return self
    }
}

extension NWProtocolIP.Options.Version: Equatable {}
extension NWProtocolIP.Options.Version: Hashable {}
extension NWProtocolIP.Options.AddressPreference: Equatable {}
extension NWProtocolIP.Options.AddressPreference: Hashable {}
extension NWProtocolIP.ECN: Equatable {}
extension NWProtocolIP.ECN: Hashable {}

// ---------------------------------------------------------------- TLS

@_objcRuntimeName(_TtC7Network14_NWProtocolTLS)
public class NWProtocolTLS: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_tls_definition(), name: "tls")

    @_objcRuntimeName(_TtCC7Network14_NWProtocolTLS7Options)
    public class Options: NWProtocolOptions {
        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_tls_create_options()) }

        public var securityProtocolOptions: sec_protocol_options_t {
            nw_tls_copy_sec_protocol_options(_nw!) ?? _nwSecHandle(_nw!, as: sec_protocol_options_t.self)
        }
    }

    @_objcRuntimeName(_TtCC7Network14_NWProtocolTLS8Metadata)
    public class Metadata: NWProtocolMetadata {
        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }

        public var securityProtocolMetadata: sec_protocol_metadata_t {
            nw_tls_copy_sec_protocol_metadata(_nw!) ?? _nwSecHandle(_nw!, as: sec_protocol_metadata_t.self)
        }
    }
}

// ---------------------------------------------------------------- WebSocket

public class NWProtocolWebSocket: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_ws_definition(), name: "websocket")

    public enum Version: Sendable {
        case version13

        public static func == (a: NWProtocolWebSocket.Version, b: NWProtocolWebSocket.Version) -> Bool { true }
    }

    public enum Opcode: UInt8, Sendable {
        case cont = 0
        case text = 1
        case binary = 2
        case close = 8
        case ping = 9
        case pong = 10
    }

    public enum CloseCode: Equatable, Sendable {
        public enum Defined: UInt16, Sendable {
            case normalClosure = 1000
            case goingAway = 1001
            case protocolError = 1002
            case unsupportedData = 1003
            case noStatusReceived = 1005
            case abnormalClosure = 1006
            case invalidFramePayloadData = 1007
            case policyViolation = 1008
            case messageTooBig = 1009
            case mandatoryExtension = 1010
            case internalServerError = 1011
            case tlsHandshake = 1015
        }

        case protocolCode(NWProtocolWebSocket.CloseCode.Defined)
        case applicationCode(UInt16)
        case privateCode(UInt16)

        /// RFC 6455 §7.4.2: 1000-2999 do protocolo, 3000-3999 de bibliotecas e frameworks, 4000-4999 privados
        public init(rawValue: UInt16) throws {
            if let d = Defined(rawValue: rawValue) {
                self = .protocolCode(d)
            } else if (3000...3999).contains(rawValue) {
                self = .applicationCode(rawValue)
            } else if (4000...4999).contains(rawValue) {
                self = .privateCode(rawValue)
            } else {
                throw NWError.posix(.EINVAL)
            }
        }

        internal var _rawValue: UInt16 {
            switch self {
            case .protocolCode(let d): return d.rawValue
            case .applicationCode(let c), .privateCode(let c): return c
            }
        }

        public static func == (a: NWProtocolWebSocket.CloseCode, b: NWProtocolWebSocket.CloseCode) -> Bool {
            a._rawValue == b._rawValue
        }
    }

    public class Options: NWProtocolOptions {
        internal var _autoReplyPing = false
        internal var _maxMessageSize = 0
        internal var _skipHandshake = false

        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }

        /// nw_ws_version_t: 13 é o 1
        public init(_ version: NWProtocolWebSocket.Version = .version13) { super.init(_nw: nw_ws_create_options(1)) }

        public var autoReplyPing: Bool {
            get { _autoReplyPing }
            set { _autoReplyPing = newValue; if let o = _nw { nw_ws_options_set_auto_reply_ping(o, newValue) } }
        }
        public var maximumMessageSize: Int {
            get { _maxMessageSize }
            set { _maxMessageSize = newValue; if let o = _nw { nw_ws_options_set_maximum_message_size(o, max(0, newValue)) } }
        }
        public var skipHandshake: Bool {
            get { _skipHandshake }
            set { _skipHandshake = newValue; if let o = _nw { nw_ws_options_set_skip_handshake(o, newValue) } }
        }

        public func setAdditionalHeaders(_ headers: [(name: String, value: String)]) {
            guard let o = _nw else { return }
            for h in headers { nw_ws_options_add_additional_header(o, h.name, h.value) }
        }

        public func setSubprotocols(_ subprotocols: [String]) {
            guard let o = _nw else { return }
            for s in subprotocols { nw_ws_options_add_subprotocol(o, s) }
        }

        /// o handler do servidor vê os subprotocolos e cabeçalhos do pedido e devolve a resposta (aceita/recusa)
        @preconcurrency
        public func setClientRequestHandler(_ queue: DispatchQueue, handler: @escaping @Sendable (_ subprotocols: [String], _ additionalHeaders: [(name: String, value: String)]) -> NWProtocolWebSocket.Response) {
            guard let o = _nw else { return }
            nw_ws_options_set_client_request_handler(o, queue) { req in
                var subs: [String] = []
                _ = nw_ws_request_enumerate_subprotocols(req) { s in
                    subs.append(String(cString: s))
                    return true
                }
                var hdrs: [(name: String, value: String)] = []
                _ = nw_ws_request_enumerate_additional_headers(req) { n, v in
                    hdrs.append((name: String(cString: n), value: String(cString: v)))
                    return true
                }
                let r = handler(subs, hdrs)
                let resp = nw_ws_response_create(r.status == .accept ? 1 : 2, r.subprotocol)
                for h in r.additionalHeaders ?? [] { nw_ws_response_add_additional_header(resp, h.name, h.value) }
                return resp
            }
        }
    }

    public class Metadata: NWProtocolMetadata {
        final public let opcode: NWProtocolWebSocket.Opcode

        internal override init(_nw: nw_protocol_metadata_t?) {
            let op = _nw.map { nw_ws_metadata_get_opcode($0) } ?? 2
            opcode = Opcode(rawValue: UInt8(truncatingIfNeeded: op)) ?? .binary
            super.init(_nw: _nw)
        }

        public init(opcode: NWProtocolWebSocket.Opcode) {
            self.opcode = opcode
            super.init(_nw: nw_ws_create_metadata(Int32(opcode.rawValue)))
        }

        public var closeCode: NWProtocolWebSocket.CloseCode {
            get {
                let c = _nw.map { nw_ws_metadata_get_close_code($0) } ?? 1000
                return (try? CloseCode(rawValue: UInt16(truncatingIfNeeded: c))) ?? .protocolCode(.normalClosure)
            }
            set { if let m = _nw { nw_ws_metadata_set_close_code(m, Int32(newValue._rawValue)) } }
        }

        @preconcurrency
        public func setPongHandler(_ queue: DispatchQueue, handler: @escaping @Sendable (NWError?) -> Void) {
            guard let m = _nw else { return }
            nw_ws_metadata_set_pong_handler(m, queue) { e in handler(NWError._from(e)) }
        }

        public var selectedSubprotocol: String? {
            guard let m = _nw, let r = nw_ws_metadata_copy_server_response(m) else { return nil }
            return _nwString(nw_ws_response_get_selected_subprotocol(r))
        }

        public var additionalServerHeaders: [(String, String)]? {
            guard let m = _nw, let r = nw_ws_metadata_copy_server_response(m) else { return nil }
            var out: [(String, String)] = []
            _ = nw_ws_response_enumerate_additional_headers(r) { n, v in
                out.append((String(cString: n), String(cString: v)))
                return true
            }
            return out
        }
    }

    public struct Response: Sendable {
        public enum Status: Sendable {
            case accept
            case reject

            public static func == (a: NWProtocolWebSocket.Response.Status, b: NWProtocolWebSocket.Response.Status) -> Bool {
                switch (a, b) {
                case (.accept, .accept), (.reject, .reject): return true
                default: return false
                }
            }
        }

        public let status: NWProtocolWebSocket.Response.Status
        public let subprotocol: String?
        public let additionalHeaders: [(name: String, value: String)]?

        public init(status: NWProtocolWebSocket.Response.Status, subprotocol: String?, additionalHeaders: [(name: String, value: String)]? = nil) {
            self.status = status
            self.subprotocol = subprotocol
            self.additionalHeaders = additionalHeaders
        }
    }
}

extension NWProtocolWebSocket.Version: Equatable {}
extension NWProtocolWebSocket.Version: Hashable {}
extension NWProtocolWebSocket.Opcode: Equatable {}
extension NWProtocolWebSocket.Opcode: Hashable {}
extension NWProtocolWebSocket.Opcode: RawRepresentable {}
extension NWProtocolWebSocket.CloseCode.Defined: Equatable {}
extension NWProtocolWebSocket.CloseCode.Defined: Hashable {}
extension NWProtocolWebSocket.CloseCode.Defined: RawRepresentable {}
extension NWProtocolWebSocket.Response.Status: Equatable {}
extension NWProtocolWebSocket.Response.Status: Hashable {}

// ---------------------------------------------------------------- QUIC

public class NWProtocolQUIC: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_quic_definition(), name: "quic")

    public class Options: NWProtocolOptions {
        internal var _alpn: [String] = []

        internal override init(_nw: nw_protocol_options_t?) { super.init(_nw: _nw) }
        public init() { super.init(_nw: nw_quic_create_options()) }

        convenience public init(alpn: [String]) {
            self.init()
            self.alpn = alpn
        }

        private var o: nw_protocol_options_t { _nw! }

        /// o C só acrescenta protocolos ALPN: trocar a lista acrescenta os novos, os antigos ficam no objeto C
        public var alpn: [String] {
            get { _alpn }
            set {
                for p in newValue where !_alpn.contains(p) { nw_quic_add_tls_application_protocol(o, p) }
                _alpn = newValue
            }
        }

        public enum Direction: Sendable {
            case bidirectional
            case unidirectional

            public static func == (a: NWProtocolQUIC.Options.Direction, b: NWProtocolQUIC.Options.Direction) -> Bool {
                switch (a, b) {
                case (.bidirectional, .bidirectional), (.unidirectional, .unidirectional): return true
                default: return false
                }
            }
        }

        public var direction: NWProtocolQUIC.Options.Direction {
            get { nw_quic_get_stream_is_unidirectional(o) ? .unidirectional : .bidirectional }
            set { nw_quic_set_stream_is_unidirectional(o, newValue == .unidirectional) }
        }
        public var isDatagram: Bool {
            get { nw_quic_get_stream_is_datagram(o) }
            set { nw_quic_set_stream_is_datagram(o, newValue) }
        }
        public var securityProtocolOptions: sec_protocol_options_t {
            nw_quic_copy_sec_protocol_options(o) ?? _nwSecHandle(o, as: sec_protocol_options_t.self)
        }
        public var idleTimeout: Int {
            get { Int(nw_quic_get_idle_timeout(o)) }
            set { nw_quic_set_idle_timeout(o, UInt32(clamping: newValue)) }
        }
        public var maxUDPPayloadSize: Int {
            get { Int(nw_quic_get_max_udp_payload_size(o)) }
            set { nw_quic_set_max_udp_payload_size(o, UInt16(clamping: newValue)) }
        }
        public var initialMaxData: Int {
            get { Int(clamping: nw_quic_get_initial_max_data(o)) }
            set { nw_quic_set_initial_max_data(o, UInt64(clamping: newValue)) }
        }
        public var initialMaxStreamDataBidirectionalRemote: Int {
            get { Int(clamping: nw_quic_get_initial_max_stream_data_bidirectional_remote(o)) }
            set { nw_quic_set_initial_max_stream_data_bidirectional_remote(o, UInt64(clamping: newValue)) }
        }
        public var initialMaxStreamDataBidirectionalLocal: Int {
            get { Int(clamping: nw_quic_get_initial_max_stream_data_bidirectional_local(o)) }
            set { nw_quic_set_initial_max_stream_data_bidirectional_local(o, UInt64(clamping: newValue)) }
        }
        public var initialMaxStreamDataUnidirectional: Int {
            get { Int(clamping: nw_quic_get_initial_max_stream_data_unidirectional(o)) }
            set { nw_quic_set_initial_max_stream_data_unidirectional(o, UInt64(clamping: newValue)) }
        }
        public var initialMaxStreamsBidirectional: Int {
            get { Int(clamping: nw_quic_get_initial_max_streams_bidirectional(o)) }
            set { nw_quic_set_initial_max_streams_bidirectional(o, UInt64(clamping: newValue)) }
        }
        public var initialMaxStreamsUnidirectional: Int {
            get { Int(clamping: nw_quic_get_initial_max_streams_unidirectional(o)) }
            set { nw_quic_set_initial_max_streams_unidirectional(o, UInt64(clamping: newValue)) }
        }
        public var maxDatagramFrameSize: Int {
            get { Int(nw_quic_get_max_datagram_frame_size(o)) }
            set { nw_quic_set_max_datagram_frame_size(o, UInt16(clamping: newValue)) }
        }
    }

    public struct ApplicationError: ExpressibleByIntegerLiteral, Sendable {
        public let code: UInt64
        public let reason: String?

        public init(integerLiteral code: UInt64) { self.init(code: code) }
        public init(code: UInt64, reason: String? = nil) {
            self.code = code
            self.reason = reason
        }

        public typealias IntegerLiteralType = UInt64
    }

    public class Metadata: NWProtocolMetadata {
        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }

        private var m: nw_protocol_metadata_t { _nw! }

        /// sem handshake QUIC no mOS (nw_quic_copy_sec_protocol_metadata devolve NULL): a alça é o próprio objeto
        public var securityProtocolMetadata: sec_protocol_metadata_t {
            nw_quic_copy_sec_protocol_metadata(m) ?? _nwSecHandle(m, as: sec_protocol_metadata_t.self)
        }
        public var negotiatedALPN: String? { _nwString(mos_nw_sec_negotiated_protocol(securityProtocolMetadata)) }
        public var streamIdentifier: UInt64 { nw_quic_get_stream_id(m) }
        public var remoteIdleTimeout: Int { Int(clamping: nw_quic_get_remote_idle_timeout(m)) }
        public var applicationError: NWProtocolQUIC.ApplicationError {
            get { ApplicationError(code: nw_quic_get_application_error(m), reason: _nwString(nw_quic_get_application_error_reason(m))) }
            set { nw_quic_set_application_error(m, newValue.code, newValue.reason) }
        }
        public var streamApplicationErrorCode: UInt64 {
            get { nw_quic_get_stream_application_error(m) }
            set { nw_quic_set_stream_application_error(m, newValue) }
        }
        public var localMaxStreamsUnidirectional: Int {
            get { Int(clamping: nw_quic_get_local_max_streams_unidirectional(m)) }
            set { nw_quic_set_local_max_streams_unidirectional(m, UInt64(clamping: newValue)) }
        }
        public var remoteMaxStreamsUnidirectional: Int { Int(clamping: nw_quic_get_remote_max_streams_unidirectional(m)) }
        public var localMaxStreamsBidirectional: Int {
            get { Int(clamping: nw_quic_get_local_max_streams_bidirectional(m)) }
            set { nw_quic_set_local_max_streams_bidirectional(m, UInt64(clamping: newValue)) }
        }
        public var remoteMaxStreamsBidirectional: Int { Int(clamping: nw_quic_get_remote_max_streams_bidirectional(m)) }
        public var usableDatagramFrameSize: Int { Int(nw_quic_get_stream_usable_datagram_frame_size(m)) }

        public enum KeepAliveBehavior: Sendable {
            case on
            case off
            case seconds(Int)
        }

        /// NW_QUIC_CONNECTION_DEFAULT_KEEPALIVE é 1; 0 desliga
        public var keepAlive: NWProtocolQUIC.Metadata.KeepAliveBehavior {
            get {
                switch nw_quic_get_keepalive_interval(m) {
                case 0: return .off
                case 1: return .on
                case let s: return .seconds(Int(s))
                }
            }
            set {
                switch newValue {
                case .on: nw_quic_set_keepalive_interval(m, 1)
                case .off: nw_quic_set_keepalive_interval(m, 0)
                case .seconds(let s): nw_quic_set_keepalive_interval(m, UInt16(clamping: s))
                }
            }
        }
    }
}

extension NWProtocolQUIC.Options.Direction: Equatable {}
extension NWProtocolQUIC.Options.Direction: Hashable {}
