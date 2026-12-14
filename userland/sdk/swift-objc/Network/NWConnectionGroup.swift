// mOS — overlay Swift do Network.framework: grupos de conexões (multicast UDP e multiplex), por cima de
// nw_group_descriptor_* / nw_connection_group_* do libSystem (nwnet_ext.c). Declarações do Network.swiftinterface.
import Dispatch
import Foundation

public protocol NWGroupDescriptor: AnyObject, Sendable {
    var members: [NWEndpoint] { get }
}

internal protocol _NWGroupDescriptorObject {
    var _nw: nw_group_descriptor_t { get }
}

internal func _nwMembers(_ d: nw_group_descriptor_t) -> [NWEndpoint] {
    var out: [NWEndpoint] = []
    nw_group_descriptor_enumerate_endpoints(d) { e in
        out.append(NWEndpoint(_nw: e))
        return true
    }
    return out
}

public class NWMulticastGroup: NWGroupDescriptor, _NWGroupDescriptorObject, @unchecked Sendable {
    internal let _nw: nw_group_descriptor_t

    public var members: [NWEndpoint] { _nwMembers(_nw) }

    final public let sourceFilter: NWEndpoint?
    final public let isUnicastDisabled: Bool

    /// os endereços têm de ser host:porta de multicast; o libSystem recusa os outros (EINVAL)
    public init(for groupAddresses: [NWEndpoint], from: NWEndpoint? = nil, disableUnicast: Bool = false) throws {
        guard let first = groupAddresses.first, let fe = first._nw else { throw NWError.posix(.EINVAL) }
        let d = nw_group_descriptor_create_multicast(fe)
        for e in groupAddresses.dropFirst() {
            guard let n = e._nw, nw_group_descriptor_add_endpoint(d, n) else { throw NWError.posix(.EINVAL) }
        }
        if let from, let s = from._nw { nw_multicast_group_descriptor_set_specific_source(d, s) }
        nw_multicast_group_descriptor_set_disable_unicast_traffic(d, disableUnicast)
        _nw = d
        sourceFilter = from
        isUnicastDisabled = disableUnicast
    }
}

public class NWMultiplexGroup: NWGroupDescriptor, _NWGroupDescriptorObject, @unchecked Sendable {
    internal let _nw: nw_group_descriptor_t

    public var members: [NWEndpoint] { _nwMembers(_nw) }

    public init(to: NWEndpoint) { _nw = nw_group_descriptor_create_multiplex(to._nwRequired) }
}

final public class NWConnectionGroup: CustomDebugStringConvertible {
    internal let _nw: nw_connection_group_t
    internal let _lock = _NWLock()
    internal var _state: State = .setup
    internal var _queue: DispatchQueue?
    internal var _stateHandler: (@Sendable (_ state: NWConnectionGroup.State) -> Void)?
    internal var _connHandler: (@Sendable (_ connection: NWConnection) -> Void)?
    internal var _receive: (@Sendable (_ message: NWConnectionGroup.Message, _ content: Data?, _ isComplete: Bool) -> Void)?

    final public var debugDescription: String { "[G] \(descriptor.members.map { $0.debugDescription }.joined(separator: ", ")) \(state)" }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: NWConnectionGroup.State, b: NWConnectionGroup.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        /// nw_connection_group_state_t: invalid 0, waiting 1, ready 2, failed 3, cancelled 4
        internal init(_nw s: Int32, _ e: nw_error_t?) {
            switch s {
            case 1: self = .waiting(NWError._from(e) ?? .posix(.ENETDOWN))
            case 2: self = .ready
            case 3: self = .failed(NWError._from(e) ?? .posix(.ECONNABORTED))
            case 4: self = .cancelled
            default: self = .setup
            }
        }
    }

    final public var state: NWConnectionGroup.State { _lock.sync { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ state: NWConnectionGroup.State) -> Void)? {
        get { _lock.sync { _stateHandler } }
        set { _lock.sync { _stateHandler = newValue } }
    }

    final public func metadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
        guard let d = definition._nw, let m = nw_connection_group_copy_protocol_metadata(_nw, d) else { return nil }
        return NWProtocolMetadata._wrap(m)
    }

    public class Message: NWConnection.ContentContext {
        /// o grupo que recebeu a mensagem (as respostas e os endpoints saem dele)
        internal weak var _group: NWConnectionGroup?

        public static let `default` = Message(nw: NWConnection.ContentContext.defaultMessage._nw)

        public var remoteEndpoint: NWEndpoint? {
            guard let g = _group, let e = nw_connection_group_copy_remote_endpoint_for_message(g._nw, _nw) else { return nil }
            return NWEndpoint(_nw: e)
        }

        public var localEndpoint: NWEndpoint? {
            guard let g = _group, let e = nw_connection_group_copy_local_endpoint_for_message(g._nw, _nw) else { return nil }
            return NWEndpoint(_nw: e)
        }

        public func metadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
            guard let g = _group, let d = definition._nw,
                  let m = nw_connection_group_copy_protocol_metadata_for_message(g._nw, _nw, d) else { return nil }
            return NWProtocolMetadata._wrap(m)
        }

        public var path: NWPath? {
            guard let g = _group, let p = nw_connection_group_copy_path_for_message(g._nw, _nw) else { return nil }
            return NWPath(p)
        }

        public func reply(content: Data?, message: NWConnectionGroup.Message = .default) {
            guard let g = _group else { return }
            nw_connection_group_reply(g._nw, _nw, message._nw, content.map { _nwDispatchData($0) })
        }

        public func extractConnection() -> NWConnection? {
            guard let g = _group, let c = nw_connection_group_extract_connection_for_message(g._nw, _nw) else { return nil }
            return NWConnection(_nwConnection: c)
        }

        override public init(identifier: String, expiration: UInt64 = 0, priority: Double = 0.5, isFinal: Bool = false,
                             antecedent: NWConnection.ContentContext? = nil, metadata: [NWProtocolMetadata]? = []) {
            super.init(identifier: identifier, expiration: expiration, priority: priority, isFinal: isFinal,
                       antecedent: antecedent, metadata: metadata)
        }

        override public init(nw: nw_content_context_t) { super.init(nw: nw) }
    }

    @preconcurrency
    final public func setReceiveHandler(maximumMessageSize: Int = Int.max, rejectOversizedMessages: Bool = true,
                                        handler: (@Sendable (_ message: NWConnectionGroup.Message, _ content: Data?, _ isComplete: Bool) -> Void)?) {
        _lock.sync { _receive = handler }
        guard handler != nil else {
            nw_connection_group_set_receive_handler(_nw, UInt32(clamping: maximumMessageSize), rejectOversizedMessages, nil)
            return
        }
        nw_connection_group_set_receive_handler(_nw, UInt32(clamping: maximumMessageSize), rejectOversizedMessages) { [weak self] d, ctx, done in
            guard let self, let h = self._lock.sync({ self._receive }) else { return }
            let m = Message(nw: ctx)
            m._group = self
            h(m, _nwData(d), done)
        }
    }

    @preconcurrency
    final public func send(content: Data?, to: NWEndpoint? = nil, message: NWConnectionGroup.Message = .default,
                           completion: @escaping (_ error: NWError?) -> Void) {
        nw_connection_group_send_message(_nw, content.map { _nwDispatchData($0) }, to?._nw, message._nw) { e in completion(NWError._from(e)) }
    }

    @preconcurrency final public var newConnectionHandler: (@Sendable (_ connection: NWConnection) -> Void)? {
        get { _lock.sync { _connHandler } }
        set { _lock.sync { _connHandler = newValue } }
    }

    final public func extract(connectionTo: NWEndpoint? = nil, using: NWProtocolOptions? = nil) -> NWConnection? {
        guard let c = nw_connection_group_extract_connection(_nw, connectionTo?._nw, using?._nw) else { return nil }
        return NWConnection(_nwConnection: c)
    }

    final public func reinsert(connection: NWConnection) -> Bool {
        guard let c = connection._nw else { return false }
        return nw_connection_group_reinsert_extracted_connection(_nw, c)
    }

    final public let descriptor: any NWGroupDescriptor
    final public let parameters: NWParameters

    /// os descritores do próprio overlay (NWMulticastGroup, NWMultiplexGroup); outro tipo vira um multiplex vazio
    public init(with: any NWGroupDescriptor, using: NWParameters) {
        descriptor = with
        parameters = using
        let d = (with as? _NWGroupDescriptorObject)?._nw
            ?? nw_group_descriptor_create_multiplex(with.members.first?._nwRequired ?? NWEndpoint.hostPort(host: .ipv4(.any), port: .any)._nwRequired)
        _nw = nw_connection_group_create(d, using._nw)
    }

    /// grupo que veio do libSystem (NWListener.newConnectionGroupHandler)
    internal init(_nwGroup g: nw_connection_group_t, parameters: NWParameters) {
        _nw = g
        self.parameters = parameters
        descriptor = NWMultiplexGroup(to: .hostPort(host: .ipv4(.any), port: .any))
    }

    internal func _setState(_ s: State) {
        let h = _lock.sync { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
        if case .cancelled = s {
            nw_connection_group_set_state_changed_handler(_nw, nil)
            nw_connection_group_set_new_connection_handler(_nw, nil)
            nw_connection_group_set_receive_handler(_nw, 0, true, nil)
        }
    }

    final public func start(queue: DispatchQueue) {
        _lock.sync { _queue = queue }
        nw_connection_group_set_queue(_nw, queue)
        nw_connection_group_set_state_changed_handler(_nw) { s, e in self._setState(State(_nw: s, e)) }
        nw_connection_group_set_new_connection_handler(_nw) { c in
            let conn = NWConnection(_nwConnection: c)
            if let h = self.newConnectionHandler { h(conn) } else { conn.cancel() }
        }
        nw_connection_group_start(_nw)
    }

    final public var queue: DispatchQueue? { _lock.sync { _queue } }

    final public func cancel() { nw_connection_group_cancel(_nw) }
}

extension NWConnectionGroup: @unchecked Sendable {}

extension NWConnection {
    /// conexão de resposta para uma mensagem recebida pelo grupo
    convenience public init?(message: NWConnectionGroup.Message) {
        guard let g = message._group, let c = nw_connection_group_extract_connection_for_message(g._nw, message._nw) else { return nil }
        self.init(_nwConnection: c)
    }

    convenience public init?(from: NWConnectionGroup, to: NWEndpoint? = nil, using: NWProtocolOptions? = nil) {
        guard let c = nw_connection_group_extract_connection(from._nw, to?._nw, using?._nw) else { return nil }
        self.init(_nwConnection: c)
    }
}
