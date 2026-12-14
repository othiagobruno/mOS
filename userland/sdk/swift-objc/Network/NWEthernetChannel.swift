// mOS — overlay Swift do Network.framework: NWEthernetChannel (quadros Ethernet crus de um EtherType), por cima de
// nw_ethernet_channel_* do libSystem (nwnet_ext.c). O kernel do mOS não entrega quadros crus a processos: no
// libSystem o canal passa por .preparing e vai para .failed(ENOTSUP), e send termina com ENOTCONN. O overlay
// repassa esses estados e erros. Declarações do Network.swiftinterface.
import Dispatch
import Foundation

final public class NWEthernetChannel: CustomDebugStringConvertible {
    internal let _nw: nw_ethernet_channel_t?
    internal let _lock = _NWLock()
    internal var _state: State = .setup
    internal var _queue: DispatchQueue?
    internal var _stateHandler: (@Sendable (_ state: NWEthernetChannel.State) -> Void)?
    internal var _receiveHandler: (@Sendable (_ content: Data, _ vlanTag: UInt16, _ localAddress: NWEthernetChannel.EthernetAddress, _ remoteAddress: NWEthernetChannel.EthernetAddress) -> Void)?

    final public var debugDescription: String {
        "[E] \(interface.name) 0x\(String(etherType, radix: 16)) \(state)"
    }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case preparing
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: NWEthernetChannel.State, b: NWEthernetChannel.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.preparing, .preparing), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        /// nw_ethernet_channel_state_t: invalid 0, waiting 1, preparing 2, ready 3, failed 4, cancelled 5
        internal init(_nw s: Int32, _ e: nw_error_t?) {
            switch s {
            case 1: self = .waiting(NWError._from(e) ?? .posix(.ENETDOWN))
            case 2: self = .preparing
            case 3: self = .ready
            case 4: self = .failed(NWError._from(e) ?? .posix(.ENOTSUP))
            case 5: self = .cancelled
            default: self = .setup
            }
        }
    }

    final public var state: NWEthernetChannel.State { _lock.sync { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ state: NWEthernetChannel.State) -> Void)? {
        get { _lock.sync { _stateHandler } }
        set { _lock.sync { _stateHandler = newValue } }
    }

    final public let etherType: UInt16
    final public let interface: NWInterface

    /// só interfaces que vieram do libSystem (NWPathMonitor) têm o objeto C que o canal exige
    public init(on interface: NWInterface, etherType: UInt16) {
        self.interface = interface
        self.etherType = etherType
        _nw = interface._nw.flatMap { nw_ethernet_channel_create(etherType, $0) }
    }

    public init(on interface: NWInterface, etherType: UInt16, parameters: NWParameters) {
        self.interface = interface
        self.etherType = etherType
        _nw = interface._nw.flatMap { nw_ethernet_channel_create_with_parameters(etherType, $0, parameters._nw) }
    }

    final public var maximumPayloadSize: Int { _nw.map { Int(nw_ethernet_channel_get_maximum_payload_size($0)) } ?? 0 }

    internal func _setState(_ s: State) {
        let h = _lock.sync { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
        if case .cancelled = s, let c = _nw {
            nw_ethernet_channel_set_state_changed_handler(c, nil)
            nw_ethernet_channel_set_receive_handler(c, nil)
        }
    }

    final public func start(queue: DispatchQueue) {
        _lock.sync { _queue = queue }
        guard let c = _nw else {
            queue.async { self._setState(.failed(.posix(.ENXIO))) }
            return
        }
        nw_ethernet_channel_set_queue(c, queue)
        nw_ethernet_channel_set_state_changed_handler(c) { s, e in self._setState(State(_nw: s, e)) }
        nw_ethernet_channel_set_receive_handler(c) { d, vlan, local, remote in
            guard let h = self.receiveHandler,
                  let l = EthernetAddress(Data(bytes: local, count: 6)),
                  let r = EthernetAddress(Data(bytes: remote, count: 6)) else { return }
            h(_nwData(d) ?? Data(), vlan, l, r)
        }
        nw_ethernet_channel_start(c)
    }

    final public var queue: DispatchQueue? { _lock.sync { _queue } }

    final public func cancel() {
        if let c = _nw { nw_ethernet_channel_cancel(c) } else { (queue ?? .main).async { self._setState(.cancelled) } }
    }

    public struct EthernetAddress: Hashable, CustomDebugStringConvertible, Sendable {
        internal let _bytes: [UInt8]

        public init?(_ rawValue: Data) {
            guard rawValue.count == 6 else { return nil }
            _bytes = [UInt8](rawValue)
        }

        /// "aa:bb:cc:dd:ee:ff" (também aceita "-" como separador)
        public init?(_ string: String) {
            let parts = string.split(whereSeparator: { $0 == ":" || $0 == "-" })
            guard parts.count == 6 else { return nil }
            var b: [UInt8] = []
            for p in parts {
                guard p.count <= 2, let v = UInt8(p, radix: 16) else { return nil }
                b.append(v)
            }
            _bytes = b
        }

        public var debugDescription: String {
            _bytes.map { ($0 < 16 ? "0" : "") + String($0, radix: 16) }.joined(separator: ":")
        }

        public var rawValue: Data { Data(_bytes) }

        public static func == (a: NWEthernetChannel.EthernetAddress, b: NWEthernetChannel.EthernetAddress) -> Bool {
            a._bytes == b._bytes
        }

        public func hash(into hasher: inout Hasher) { hasher.combine(_bytes) }
    }

    @preconcurrency
    final public func send(content: Data, to remoteAddress: NWEthernetChannel.EthernetAddress, vlanTag: UInt16,
                           completion: @escaping @Sendable (_ error: NWError?) -> Void) {
        guard let c = _nw else {
            (queue ?? .main).async { completion(.posix(.ENOTCONN)) }
            return
        }
        remoteAddress._bytes.withUnsafeBufferPointer { p in
            nw_ethernet_channel_send(c, _nwDispatchData(content), vlanTag, p.baseAddress!) { e in completion(NWError._from(e)) }
        }
    }

    @preconcurrency final public var receiveHandler: (@Sendable (_ content: Data, _ vlanTag: UInt16, _ localAddress: NWEthernetChannel.EthernetAddress, _ remoteAddress: NWEthernetChannel.EthernetAddress) -> Void)? {
        get { _lock.sync { _receiveHandler } }
        set { _lock.sync { _receiveHandler = newValue } }
    }
}

extension NWEthernetChannel: @unchecked Sendable {}
