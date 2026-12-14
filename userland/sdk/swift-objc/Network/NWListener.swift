// mOS — overlay Swift do Network.framework: NWListener (servidor TCP/UDP) por cima de nw_listener_* do libSystem
// (nwnet.c). O anúncio Bonjour (Service) vira nw_advertise_descriptor_t; o libSystem não tem mDNS e guarda o
// descritor sem anunciar. Declarações do Network.swiftinterface.
import Dispatch
import Foundation

@_objcRuntimeName(_TtC7Network11_NWListener)
final public class NWListener: CustomDebugStringConvertible {
    internal let _nw: nw_listener_t
    internal let _lock = _NWLock()
    internal var _state: State = .setup
    internal var _queue: DispatchQueue?
    internal var _service: Service?
    internal var _connHandler: (@Sendable (_ connection: NWConnection) -> Void)?
    internal var _groupHandler: (@Sendable (_ group: NWConnectionGroup) -> Void)?
    internal var _stateHandler: (@Sendable (_ newState: NWListener.State) -> Void)?
    internal var _regHandler: (@Sendable (_ change: NWListener.ServiceRegistrationChange) -> Void)?

    final public var debugDescription: String { "[L] port \(port?.debugDescription ?? "-") \(state)" }

    public struct Service: Equatable, CustomDebugStringConvertible, Sendable {
        public static func == (lhs: NWListener.Service, rhs: NWListener.Service) -> Bool {
            lhs.name == rhs.name && lhs.type == rhs.type && lhs.domain == rhs.domain && lhs.txtRecord == rhs.txtRecord &&
                lhs._txt == rhs._txt && lhs._noAutoRename == rhs._noAutoRename && lhs._applicationService == rhs._applicationService
        }

        public var debugDescription: String {
            if let a = _applicationService { return "application service \(a)" }
            return "\(name ?? "<default>").\(type)\(domain ?? "local.")"
        }

        public let name: String?
        public let type: String
        public let domain: String?
        internal var _txt: NWTXTRecord?
        internal var _noAutoRename = false
        internal var _applicationService: String?

        public var txtRecordObject: NWTXTRecord? {
            get { _txt }
            set { _txt = newValue }
        }

        public let txtRecord: Data?

        public var noAutoRename: Bool {
            get { _noAutoRename }
            set { _noAutoRename = newValue }
        }

        public init(name: String? = nil, type: String, domain: String? = nil, txtRecord: Data? = nil) {
            self.name = name
            self.type = type
            self.domain = domain
            self.txtRecord = txtRecord
        }

        public init(name: String? = nil, type: String, domain: String? = nil, txtRecord: NWTXTRecord) {
            self.name = name
            self.type = type
            self.domain = domain
            self.txtRecord = txtRecord.data
            self._txt = txtRecord
        }

        public init(applicationService: String) {
            self.name = nil
            self.type = ""
            self.domain = nil
            self.txtRecord = nil
            self._applicationService = applicationService
        }

        internal var _descriptor: nw_advertise_descriptor_t? {
            if let a = _applicationService { return nw_advertise_descriptor_create_application_service(a) }
            guard let d = nw_advertise_descriptor_create_bonjour_service(name, type, domain) else { return nil }
            if let t = _txt {
                nw_advertise_descriptor_set_txt_record_object(d, t._nwObject)
            } else if let raw = txtRecord {
                let b = [UInt8](raw)
                b.withUnsafeBytes { nw_advertise_descriptor_set_txt_record(d, $0.baseAddress, $0.count) }
            }
            nw_advertise_descriptor_set_no_auto_rename(d, _noAutoRename)
            return d
        }
    }

    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: NWListener.State, b: NWListener.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        /// nw_listener_state_t: invalid 0, waiting 1, ready 2, failed 3, cancelled 4
        internal init(_nw s: Int32, _ e: nw_error_t?) {
            switch s {
            case 1: self = .waiting(NWError._from(e) ?? .posix(.ENETDOWN))
            case 2: self = .ready
            case 3: self = .failed(NWError._from(e) ?? .posix(.EADDRNOTAVAIL))
            case 4: self = .cancelled
            default: self = .setup
            }
        }
    }

    @preconcurrency final public var newConnectionHandler: (@Sendable (_ connection: NWConnection) -> Void)? {
        get { _lock.sync { _connHandler } }
        set { _lock.sync { _connHandler = newValue } }
    }

    @preconcurrency final public var newConnectionGroupHandler: (@Sendable (_ group: NWConnectionGroup) -> Void)? {
        get { _lock.sync { _groupHandler } }
        set { _lock.sync { _groupHandler = newValue } }
    }

    final public var state: NWListener.State { _lock.sync { _state } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ newState: NWListener.State) -> Void)? {
        get { _lock.sync { _stateHandler } }
        set { _lock.sync { _stateHandler = newValue } }
    }

    final public let parameters: NWParameters

    final public var service: NWListener.Service? {
        get { _lock.sync { _service } }
        set {
            _lock.sync { _service = newValue }
            nw_listener_set_advertise_descriptor(_nw, newValue?._descriptor)
        }
    }

    /// NW_LISTENER_INFINITE_CONNECTION_LIMIT
    public static let InfiniteConnectionLimit = Int(UInt32.max)

    final public var newConnectionLimit: Int {
        get { Int(nw_listener_get_new_connection_limit(_nw)) }
        set { nw_listener_set_new_connection_limit(_nw, UInt32(clamping: newValue)) }
    }

    final public var port: NWEndpoint.Port? {
        let p = nw_listener_get_port(_nw)
        return p == 0 ? nil : NWEndpoint.Port(integerLiteral: p)
    }

    public enum ServiceRegistrationChange: Sendable {
        case add(NWEndpoint)
        case remove(NWEndpoint)
    }

    @preconcurrency final public var serviceRegistrationUpdateHandler: (@Sendable (_ change: NWListener.ServiceRegistrationChange) -> Void)? {
        get { _lock.sync { _regHandler } }
        set { _lock.sync { _regHandler = newValue } }
    }

    /// porta .any: o kernel escolhe (nw_listener_create); outra porta: nw_listener_create_with_port.
    /// O libSystem devolve NULL para parâmetros inválidos: vira NWError.posix(.EINVAL)
    public init(using: NWParameters, on: NWEndpoint.Port = .any) throws {
        let l = on == .any ? nw_listener_create(using._nw) : nw_listener_create_with_port(String(on.rawValue), using._nw)
        guard let l else { throw NWError.posix(.EINVAL) }
        _nw = l
        parameters = using
    }

    internal init(_nwListener l: nw_listener_t, parameters: NWParameters) {
        _nw = l
        self.parameters = parameters
    }

    convenience public init(applicationService name: String, using parameters: NWParameters = .applicationService) throws {
        try self.init(using: parameters, on: .any)
        self.service = Service(applicationService: name)
    }

    convenience public init(service: NWListener.Service, using parameters: NWParameters) throws {
        try self.init(using: parameters, on: .any)
        self.service = service
    }

    convenience public init?(launchd key: String, using parameters: NWParameters) {
        guard let l = nw_listener_create_with_launchd_key(parameters._nw, key) else { return nil }
        self.init(_nwListener: l, parameters: parameters)
    }

    convenience public init(launchdSocketKey: String, parameters: NWParameters) {
        self.init(launchd: launchdSocketKey, using: parameters)!
    }

    internal func _setState(_ s: State) {
        let h = _lock.sync { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
        if case .cancelled = s {
            nw_listener_set_state_changed_handler(_nw, nil)
            nw_listener_set_new_connection_handler(_nw, nil)
            nw_listener_set_new_connection_group_handler(_nw, nil)
            nw_listener_set_advertised_endpoint_changed_handler(_nw, nil)
        }
    }

    final public func start(queue: DispatchQueue) {
        _lock.sync { _queue = queue }
        nw_listener_set_queue(_nw, queue)
        nw_listener_set_state_changed_handler(_nw) { s, e in self._setState(State(_nw: s, e)) }
        nw_listener_set_new_connection_handler(_nw) { c in
            let conn = NWConnection(_nwConnection: c)
            if let h = self.newConnectionHandler { h(conn) } else { conn.cancel() }
        }
        nw_listener_set_new_connection_group_handler(_nw) { g in
            self.newConnectionGroupHandler?(NWConnectionGroup(_nwGroup: g, parameters: self.parameters))
        }
        nw_listener_set_advertised_endpoint_changed_handler(_nw) { e, added in
            let ep = NWEndpoint(_nw: e)
            self.serviceRegistrationUpdateHandler?(added ? .add(ep) : .remove(ep))
        }
        nw_listener_start(_nw)
    }

    final public var queue: DispatchQueue? { _lock.sync { _queue } }

    final public func cancel() { nw_listener_cancel(_nw) }
}

extension NWListener: @unchecked Sendable {}
