// mOS — overlay Swift do Network.framework: NWProtocol e as opções/metadados de TCP, UDP, IP, TLS e WebSocket.
// Cada objeto Swift embrulha o nw_protocol_options_t / nw_protocol_metadata_t do libSystem (nwnet.c, +1 guardado e
// solto no deinit). O que o nwnet.c não tem getter (as opções TCP) fica guardado também aqui, para a leitura.
import Darwin
import Foundation

/// nw_* +1 que o objeto Swift solta no fim
internal final class _NWRef: @unchecked Sendable {
    let p: UnsafeMutableRawPointer
    init(_ p: UnsafeMutableRawPointer) { self.p = p }
    /// referência nova a um objeto emprestado
    init(retaining p: UnsafeMutableRawPointer) {
        _ = nw_retain(p)
        self.p = p
    }
    deinit { nw_release(p) }
}

public class NWProtocol: @unchecked Sendable {
    internal init() {}
}

public class NWProtocolDefinition: Equatable, CustomDebugStringConvertible, @unchecked Sendable {
    internal let _nw: _NWRef?
    final public let name: String

    internal init(_nw: UnsafeMutableRawPointer?, name: String) {
        self._nw = _nw.map { _NWRef($0) }
        self.name = name
    }

    public static func == (lhs: NWProtocolDefinition, rhs: NWProtocolDefinition) -> Bool {
        if lhs === rhs { return true }
        if let a = lhs._nw, let b = rhs._nw { return nw_protocol_definition_is_equal(a.p, b.p) }
        return lhs.name == rhs.name
    }

    public var debugDescription: String { name }
}

public class NWProtocolOptions: @unchecked Sendable {
    /// nulo só nas opções que existem apenas no Swift (NWProtocolFramer.Options)
    internal let _nw: _NWRef?
    internal init(_nw: UnsafeMutableRawPointer?) { self._nw = _nw.map { _NWRef($0) } }
    internal var _p: UnsafeMutableRawPointer { _nw!.p }

    /// nw_protocol_options_t emprestado → a subclasse Swift certa
    internal static func _wrap(_ p: UnsafeMutableRawPointer) -> NWProtocolOptions {
        _ = nw_retain(p)
        if nw_protocol_options_is_tcp(p) { return NWProtocolTCP.Options(_nw: p) }
        if nw_protocol_options_is_udp(p) { return NWProtocolUDP.Options(_nw: p) }
        if nw_protocol_options_is_tls(p) { return NWProtocolTLS.Options(_nw: p) }
        if nw_protocol_options_is_ws(p) { return NWProtocolWebSocket.Options(_nw: p) }
        if let d = nw_protocol_options_copy_definition(p) {
            let ip = nw_protocol_copy_ip_definition()
            let isIP = nw_protocol_definition_is_equal(d, ip)
            nw_release(ip)
            nw_release(d)
            if isIP { return NWProtocolIP.Options(_nw: p) }
        }
        return NWProtocolOptions(_nw: p)
    }
}

public class NWProtocolMetadata: @unchecked Sendable {
    internal let _nw: _NWRef?
    internal init(_nw: UnsafeMutableRawPointer?) { self._nw = _nw.map { _NWRef($0) } }

    /// nw_protocol_metadata_t emprestado → a subclasse Swift certa
    internal static func _wrap(_ p: UnsafeMutableRawPointer) -> NWProtocolMetadata {
        _ = nw_retain(p)
        if nw_protocol_metadata_is_tls(p) { return NWProtocolTLS.Metadata(_nw: p) }
        if nw_protocol_metadata_is_ws(p) {
            return NWProtocolWebSocket.Metadata(_nw: p, opcode: NWProtocolWebSocket.Opcode(_ws: nw_ws_metadata_get_opcode(p)))
        }
        return NWProtocolMetadata(_nw: p)
    }
}

// ---------------------------------------------------------------- TCP

public class NWProtocolTCP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_tcp_definition(), name: "tcp")

    public class Options: NWProtocolOptions {
        internal var _noDelay = false, _noPush = false, _noOptions = false, _keepalive = false
        internal var _kaCount = 0, _kaIdle = 0, _kaInterval = 0, _mss = 0, _connTimeout = 0, _persist = 0, _drop = 0
        internal var _finDrop = false, _ackStretch = false, _fastOpen = false, _ecn = false

        public var noDelay: Bool {
            get { _noDelay }
            set { _noDelay = newValue; nw_tcp_options_set_no_delay(_p, newValue) }
        }
        public var noPush: Bool {
            get { _noPush }
            set { _noPush = newValue; nw_tcp_options_set_no_push(_p, newValue) }
        }
        /// TCP_NOOPT: a pilha do kernel sempre manda as opções (MSS, escala, SACK)
        public var noOptions: Bool {
            get { _noOptions }
            set { _noOptions = newValue }
        }
        public var enableKeepalive: Bool {
            get { _keepalive }
            set { _keepalive = newValue; nw_tcp_options_set_enable_keepalive(_p, newValue) }
        }
        public var keepaliveCount: Int {
            get { _kaCount }
            set { _kaCount = newValue; nw_tcp_options_set_keepalive_count(_p, UInt32(clamping: newValue)) }
        }
        public var keepaliveIdle: Int {
            get { _kaIdle }
            set { _kaIdle = newValue; nw_tcp_options_set_keepalive_idle_time(_p, UInt32(clamping: newValue)) }
        }
        public var keepaliveInterval: Int {
            get { _kaInterval }
            set { _kaInterval = newValue; nw_tcp_options_set_keepalive_interval(_p, UInt32(clamping: newValue)) }
        }
        public var maximumSegmentSize: Int {
            get { _mss }
            set { _mss = newValue; nw_tcp_options_set_maximum_segment_size(_p, UInt32(clamping: newValue)) }
        }
        public var connectionTimeout: Int {
            get { _connTimeout }
            set { _connTimeout = newValue; nw_tcp_options_set_connection_timeout(_p, UInt32(clamping: newValue)) }
        }
        public var persistTimeout: Int {
            get { _persist }
            set { _persist = newValue; nw_tcp_options_set_persist_timeout(_p, UInt32(clamping: newValue)) }
        }
        public var connectionDropTime: Int {
            get { _drop }
            set { _drop = newValue; nw_tcp_options_set_retransmit_connection_drop_time(_p, UInt32(clamping: newValue)) }
        }
        public var retransmitFinDrop: Bool {
            get { _finDrop }
            set { _finDrop = newValue; nw_tcp_options_set_retransmit_fin_drop(_p, newValue) }
        }
        public var disableAckStretching: Bool {
            get { _ackStretch }
            set { _ackStretch = newValue; nw_tcp_options_set_disable_ack_stretching(_p, newValue) }
        }
        public var enableFastOpen: Bool {
            get { _fastOpen }
            set { _fastOpen = newValue; nw_tcp_options_set_enable_fast_open(_p, newValue) }
        }
        public var disableECN: Bool {
            get { _ecn }
            set { _ecn = newValue; nw_tcp_options_set_disable_ecn(_p, newValue) }
        }

        public init() { super.init(_nw: nw_tcp_create_options()) }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }

    public class Metadata: NWProtocolMetadata {
        /// o nwnet.c não expõe os buffers do socket: 0 (desconhecido)
        public var availableReceiveBuffer: UInt32 { 0 }
        public var availableSendBuffer: UInt32 { 0 }
        public func setMaximumPacingRateBytesPerSecond(_ maximumPacingRateBytesPerSecond: UInt64?) {}
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }
}

// ---------------------------------------------------------------- UDP

public class NWProtocolUDP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_udp_definition(), name: "udp")

    public class Options: NWProtocolOptions {
        internal var _noChecksum = false
        public var preferNoChecksum: Bool {
            get { _noChecksum }
            set { _noChecksum = newValue; nw_udp_options_set_prefer_no_checksum(_p, newValue) }
        }
        public init() { super.init(_nw: nw_udp_create_options()) }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }

    public class Metadata: NWProtocolMetadata {
        public init() { super.init(_nw: nil) }
    }
}

// ---------------------------------------------------------------- IP

public class NWProtocolIP: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_ip_definition(), name: "ip")

    public class Options: NWProtocolOptions {
        public enum Version {
            case any
            case v4
            case v6
            public static func == (a: Version, b: Version) -> Bool {
                switch (a, b) {
                case (.any, .any), (.v4, .v4), (.v6, .v6): return true
                default: return false
                }
            }
        }
        public enum AddressPreference {
            case `default`
            case temporary
            case stable
            public static func == (a: AddressPreference, b: AddressPreference) -> Bool {
                switch (a, b) {
                case (.default, .default), (.temporary, .temporary), (.stable, .stable): return true
                default: return false
                }
            }
        }

        internal var _version = Version.any, _hop: UInt8 = 0, _minMTU = false, _noFrag = false, _rxTime = false
        internal var _pref = AddressPreference.default, _noMcastLoop = false

        public var version: Version {
            get { _version }
            set {
                _version = newValue
                nw_ip_options_set_version(_p, newValue == .v4 ? 4 : newValue == .v6 ? 6 : 0)
            }
        }
        public var hopLimit: UInt8 {
            get { _hop }
            set { _hop = newValue; nw_ip_options_set_hop_limit(_p, newValue) }
        }
        public var useMinimumMTU: Bool {
            get { _minMTU }
            set { _minMTU = newValue; nw_ip_options_set_use_minimum_mtu(_p, newValue) }
        }
        public var disableFragmentation: Bool {
            get { _noFrag }
            set { _noFrag = newValue; nw_ip_options_set_disable_fragmentation(_p, newValue) }
        }
        public var shouldCalculateReceiveTime: Bool {
            get { _rxTime }
            set { _rxTime = newValue; nw_ip_options_set_calculate_receive_time(_p, newValue) }
        }
        public var localAddressPreference: AddressPreference {
            get { _pref }
            set {
                _pref = newValue
                nw_ip_options_set_local_address_preference(_p, newValue == .temporary ? 1 : newValue == .stable ? 2 : 0)
            }
        }
        public var disableMulticastLoopback: Bool {
            get { _noMcastLoop }
            set { _noMcastLoop = newValue }
        }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }

    public enum ECN {
        case nonECT
        case ect0
        case ect1
        case ce
        public static func == (a: ECN, b: ECN) -> Bool {
            switch (a, b) {
            case (.nonECT, .nonECT), (.ect0, .ect0), (.ect1, .ect1), (.ce, .ce): return true
            default: return false
            }
        }
    }

    public class Metadata: NWProtocolMetadata {
        public var ecn: ECN = .nonECT
        public var serviceClass: NWParameters.ServiceClass = .bestEffort
        /// o kernel não marca a hora de chegada dos datagramas
        public var receiveTime: UInt64 { 0 }
        public init() { super.init(_nw: nil) }
    }
}

// ---------------------------------------------------------------- TLS

public class NWProtocolTLS: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_tls_definition(), name: "tls")

    public class Options: NWProtocolOptions {
        public var securityProtocolOptions: sec_protocol_options_t {
            mos_nw_tls_copy_sec_protocol_options(_p)!
        }
        public init() { super.init(_nw: nw_tls_create_options()) }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }

    public class Metadata: NWProtocolMetadata {
        public var securityProtocolMetadata: sec_protocol_metadata_t {
            mos_nw_tls_copy_sec_protocol_metadata(_nw!.p)!
        }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }
    }
}

// ---------------------------------------------------------------- WebSocket

public class NWProtocolWebSocket: NWProtocol {
    public static let definition = NWProtocolDefinition(_nw: nw_protocol_copy_ws_definition(), name: "websocket")

    public enum Version: Sendable {
        case version13
        public static func == (a: Version, b: Version) -> Bool { true }
        public func hash(into hasher: inout Hasher) { hasher.combine(13) }
    }

    public enum Opcode: UInt8, Sendable {
        case cont = 0x0
        case text = 0x1
        case binary = 0x2
        case close = 0x8
        case ping = 0x9
        case pong = 0xA

        internal init(_ws v: Int32) { self = Opcode(rawValue: UInt8(truncatingIfNeeded: v)) ?? .binary }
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
        case protocolCode(Defined)
        case applicationCode(UInt16)
        case privateCode(UInt16)

        /// faixas da RFC 6455 §7.4.2
        public init(rawValue: UInt16) throws {
            if let d = Defined(rawValue: rawValue) { self = .protocolCode(d) }
            else if rawValue >= 3000 && rawValue < 4000 { self = .applicationCode(rawValue) }
            else if rawValue >= 4000 && rawValue < 5000 { self = .privateCode(rawValue) }
            else { throw NWError.posix(.EINVAL) }
        }

        internal var _raw: UInt16 {
            switch self {
            case .protocolCode(let d): return d.rawValue
            case .applicationCode(let c), .privateCode(let c): return c
            }
        }

        public static func == (a: CloseCode, b: CloseCode) -> Bool { a._raw == b._raw }
    }

    public class Options: NWProtocolOptions {
        internal var _autoPing = false, _maxMsg = 0, _skip = false

        public var autoReplyPing: Bool {
            get { _autoPing }
            set { _autoPing = newValue; nw_ws_options_set_auto_reply_ping(_p, newValue) }
        }
        public var maximumMessageSize: Int {
            get { _maxMsg }
            set { _maxMsg = newValue; nw_ws_options_set_maximum_message_size(_p, newValue < 0 ? 0 : newValue) }
        }
        public var skipHandshake: Bool {
            get { _skip }
            set { _skip = newValue; nw_ws_options_set_skip_handshake(_p, newValue) }
        }

        public init(_ version: Version = .version13) { super.init(_nw: nw_ws_create_options(1)) }
        internal override init(_nw: UnsafeMutableRawPointer?) { super.init(_nw: _nw) }

        public func setAdditionalHeaders(_ headers: [(name: String, value: String)]) {
            for h in headers { nw_ws_options_add_additional_header(_p, h.name, h.value) }
        }
        public func setSubprotocols(_ subprotocols: [String]) {
            for s in subprotocols { nw_ws_options_add_subprotocol(_p, s) }
        }
        /// lado servidor: o handler só vale no listener WebSocket; o nwnet.c aceita todo pedido
        @preconcurrency public func setClientRequestHandler(_ queue: DispatchQueue,
                                                            handler: @escaping @Sendable (_ subprotocols: [String], _ additionalHeaders: [(name: String, value: String)]) -> Response) {
            _clientHandler = handler
        }
        internal var _clientHandler: (@Sendable ([String], [(name: String, value: String)]) -> Response)?
    }

    public class Metadata: NWProtocolMetadata {
        final public let opcode: Opcode

        public init(opcode: Opcode) {
            self.opcode = opcode
            super.init(_nw: nw_ws_create_metadata(Int32(opcode.rawValue)))
        }
        internal init(_nw: UnsafeMutableRawPointer, opcode: Opcode) {
            self.opcode = opcode
            super.init(_nw: _nw)
        }

        public var closeCode: CloseCode {
            get { (try? CloseCode(rawValue: UInt16(truncatingIfNeeded: nw_ws_metadata_get_close_code(_nw!.p)))) ?? .protocolCode(.normalClosure) }
            set { nw_ws_metadata_set_close_code(_nw!.p, Int32(newValue._raw)) }
        }

        /// o pong chega pelo mnet_ws, que já responde e não avisa: o handler é chamado na hora, sem erro
        @preconcurrency public func setPongHandler(_ queue: DispatchQueue, handler: @escaping @Sendable (NWError?) -> Void) {
            queue.async { handler(nil) }
        }

        public var selectedSubprotocol: String? { nil }
        public var additionalServerHeaders: [(String, String)]? { nil }
    }

    public struct Response: Sendable {
        public enum Status: Sendable {
            case accept
            case reject
            public static func == (a: Status, b: Status) -> Bool {
                switch (a, b) {
                case (.accept, .accept), (.reject, .reject): return true
                default: return false
                }
            }
        }
        public let status: Status
        public let subprotocol: String?
        public let additionalHeaders: [(name: String, value: String)]?
        public init(status: Status, subprotocol: String?, additionalHeaders: [(name: String, value: String)]? = nil) {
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
extension NWProtocolWebSocket.CloseCode.Defined: Equatable {}
extension NWProtocolWebSocket.CloseCode.Defined: Hashable {}
extension NWProtocolWebSocket.Response.Status: Equatable {}
extension NWProtocolWebSocket.Response.Status: Hashable {}
extension NWProtocolIP.Options.Version: Equatable {}
extension NWProtocolIP.Options.Version: Hashable {}
extension NWProtocolIP.Options.AddressPreference: Equatable {}
extension NWProtocolIP.Options.AddressPreference: Hashable {}
extension NWProtocolIP.ECN: Equatable {}
extension NWProtocolIP.ECN: Hashable {}
