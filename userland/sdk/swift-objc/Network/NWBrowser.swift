// mOS — overlay Swift do Network.framework: NWBrowser (procura de serviços Bonjour) por cima de nw_browser_* do
// libSystem. O mOS ainda não tem mDNS: o nw_browser_create do libSystem devolve NULL (chrome.c). Nesse caso o
// browser vai para .failed(.dns(kDNSServiceErr_ServiceNotRunning)), o erro que o macOS dá quando o mDNSResponder
// não responde. Se o libSystem passar a criar o browser, o caminho completo abaixo (resultados e mudanças) já vale.
// Declarações do Network.swiftinterface.
import Dispatch
import Foundation

final public class NWBrowser: CustomDebugStringConvertible {
    internal let _nw: nw_browser_t?
    internal let _lock = _NWLock()
    internal var _state: State = .setup
    internal var _results: Set<Result> = []
    internal var _queue: DispatchQueue?
    internal var _stateHandler: (@Sendable (_ newState: NWBrowser.State) -> Void)?
    internal var _resultsHandler: (@Sendable (_ newResults: Set<NWBrowser.Result>, _ changes: Set<NWBrowser.Result.Change>) -> Void)?
    internal var _pending: Set<Result.Change> = []

    /// kDNSServiceErr_ServiceNotRunning (dns_sd.h)
    internal static let _noDNSSD: Int32 = -65563

    final public var debugDescription: String { "[B] \(descriptor) \(state)" }

    public enum Descriptor: Sendable {
        case bonjour(type: String, domain: String?)
        case bonjourWithTXTRecord(type: String, domain: String?)
        case applicationService(name: String)

        internal var _nw: nw_browse_descriptor_t {
            switch self {
            case .bonjour(let t, let d):
                return nw_browse_descriptor_create_bonjour_service(t, d)
            case .bonjourWithTXTRecord(let t, let d):
                let b = nw_browse_descriptor_create_bonjour_service(t, d)
                nw_browse_descriptor_set_include_txt_record(b, true)
                return b
            case .applicationService(let n):
                return nw_browse_descriptor_create_application_service(n)
            }
        }
    }

    public struct Result: Hashable, Sendable {
        public let endpoint: NWEndpoint
        public let interfaces: [NWInterface]
        public let metadata: NWBrowser.Result.Metadata

        public enum Metadata: Equatable, CustomDebugStringConvertible, Sendable {
            case none
            case bonjour(_: NWTXTRecord)

            public static func == (lhs: NWBrowser.Result.Metadata, rhs: NWBrowser.Result.Metadata) -> Bool {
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

        internal init(endpoint: NWEndpoint, interfaces: [NWInterface], metadata: Metadata) {
            self.endpoint = endpoint
            self.interfaces = interfaces
            self.metadata = metadata
        }

        internal init(_nw r: nw_browse_result_t) {
            endpoint = NWEndpoint(_nw: nw_browse_result_copy_endpoint(r))
            var ifs: [NWInterface] = []
            nw_browse_result_enumerate_interfaces(r) { i in
                ifs.append(NWInterface(i))
                return true
            }
            interfaces = ifs
            metadata = nw_browse_result_copy_txt_record_object(r).map { .bonjour(NWTXTRecord(_nw: $0)) } ?? .none
        }

        /// o conjunto de resultados é por endpoint
        public func hash(into hasher: inout Hasher) { hasher.combine(endpoint) }

        public static func == (lhs: NWBrowser.Result, rhs: NWBrowser.Result) -> Bool {
            lhs.endpoint == rhs.endpoint && lhs.interfaces == rhs.interfaces && lhs.metadata == rhs.metadata
        }

        public enum Change: Hashable, Sendable {
            case identical
            case added(NWBrowser.Result)
            case removed(NWBrowser.Result)
            case changed(old: NWBrowser.Result, new: NWBrowser.Result, flags: NWBrowser.Result.Change.Flags)

            public static func == (lhs: NWBrowser.Result.Change, rhs: NWBrowser.Result.Change) -> Bool {
                switch (lhs, rhs) {
                case (.identical, .identical): return true
                case (.added(let a), .added(let b)), (.removed(let a), .removed(let b)): return a == b
                case (.changed(let o1, let n1, let f1), .changed(let o2, let n2, let f2)): return o1 == o2 && n1 == n2 && f1 == f2
                default: return false
                }
            }

            public struct Flags: OptionSet, Hashable, Sendable {
                public let rawValue: UInt8
                public init(rawValue: UInt8) { self.rawValue = rawValue }

                public static let identical = NWBrowser.Result.Change.Flags(rawValue: 1 << 0)
                public static let interfaceAdded = NWBrowser.Result.Change.Flags(rawValue: 1 << 1)
                public static let interfaceRemoved = NWBrowser.Result.Change.Flags(rawValue: 1 << 2)
                public static let metadataChanged = NWBrowser.Result.Change.Flags(rawValue: 1 << 3)

                public typealias ArrayLiteralElement = NWBrowser.Result.Change.Flags
                public typealias Element = NWBrowser.Result.Change.Flags
                public typealias RawValue = UInt8
            }

            public init(between old: NWBrowser.Result?, _ new: NWBrowser.Result?) {
                switch (old, new) {
                case (nil, nil):
                    self = .identical
                case (nil, let n?):
                    self = .added(n)
                case (let o?, nil):
                    self = .removed(o)
                case (let o?, let n?):
                    if o == n {
                        self = .identical
                        return
                    }
                    var f: Flags = []
                    if n.interfaces.contains(where: { !o.interfaces.contains($0) }) { f.insert(.interfaceAdded) }
                    if o.interfaces.contains(where: { !n.interfaces.contains($0) }) { f.insert(.interfaceRemoved) }
                    if o.metadata != n.metadata { f.insert(.metadataChanged) }
                    if f.isEmpty { f = .identical }
                    self = .changed(old: o, new: n, flags: f)
                }
            }

            public func hash(into hasher: inout Hasher) {
                switch self {
                case .identical: hasher.combine(0)
                case .added(let r): hasher.combine(1); hasher.combine(r)
                case .removed(let r): hasher.combine(2); hasher.combine(r)
                case .changed(let o, let n, let f): hasher.combine(3); hasher.combine(o); hasher.combine(n); hasher.combine(f)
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

        public static func == (a: NWBrowser.State, b: NWBrowser.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        /// nw_browser_state_t: invalid 0, ready 1, failed 2, cancelled 3, waiting 4
        internal init(_nw s: Int32, _ e: nw_error_t?) {
            switch s {
            case 1: self = .ready
            case 2: self = .failed(NWError._from(e) ?? .dns(NWBrowser._noDNSSD))
            case 3: self = .cancelled
            case 4: self = .waiting(NWError._from(e) ?? .dns(NWBrowser._noDNSSD))
            default: self = .setup
            }
        }
    }

    final public let descriptor: NWBrowser.Descriptor
    final public let parameters: NWParameters

    final public var state: NWBrowser.State { _lock.sync { _state } }
    final public var browseResults: Set<NWBrowser.Result> { _lock.sync { _results } }
    final public var queue: DispatchQueue? { _lock.sync { _queue } }

    @preconcurrency final public var stateUpdateHandler: (@Sendable (_ newState: NWBrowser.State) -> Void)? {
        get { _lock.sync { _stateHandler } }
        set { _lock.sync { _stateHandler = newValue } }
    }

    @preconcurrency final public var browseResultsChangedHandler: (@Sendable (_ newResults: Set<NWBrowser.Result>, _ changes: Set<NWBrowser.Result.Change>) -> Void)? {
        get { _lock.sync { _resultsHandler } }
        set { _lock.sync { _resultsHandler = newValue } }
    }

    public init(for descriptor: NWBrowser.Descriptor, using parameters: NWParameters) {
        self.descriptor = descriptor
        self.parameters = parameters
        _nw = nw_browser_create(descriptor._nw, parameters._nw)
    }

    internal func _setState(_ s: State) {
        let h = _lock.sync { () -> (@Sendable (State) -> Void)? in
            _state = s
            return _stateHandler
        }
        h?(s)
        if case .cancelled = s, let b = _nw {
            nw_browser_set_state_changed_handler(b, nil)
            nw_browser_set_browse_results_changed_handler(b, nil)
        }
    }

    /// junta as mudanças até o fim do lote (batch_complete) e só então chama o handler
    internal func _resultChanged(_ old: nw_browse_result_t?, _ new: nw_browse_result_t?, _ batchComplete: Bool) {
        let o = old.map { Result(_nw: $0) }
        let n = new.map { Result(_nw: $0) }
        let change = Result.Change(between: o, n)
        let (fire, results, changes, h) = _lock.sync { () -> (Bool, Set<Result>, Set<Result.Change>, (@Sendable (Set<Result>, Set<Result.Change>) -> Void)?) in
            if let o { _results.remove(o) }
            if let n { _results.update(with: n) }
            if case .identical = change {} else { _pending.insert(change) }
            guard batchComplete else { return (false, [], [], nil) }
            let c = _pending
            _pending = []
            return (true, _results, c, _resultsHandler)
        }
        if fire, !changes.isEmpty { h?(results, changes) }
    }

    final public func start(queue: DispatchQueue) {
        _lock.sync { _queue = queue }
        guard let b = _nw else {
            queue.async { self._setState(.failed(.dns(NWBrowser._noDNSSD))) }
            return
        }
        nw_browser_set_queue(b, queue)
        nw_browser_set_state_changed_handler(b) { s, e in self._setState(State(_nw: s, e)) }
        nw_browser_set_browse_results_changed_handler(b) { o, n, done in self._resultChanged(o, n, done) }
        nw_browser_start(b)
    }

    final public func cancel() {
        if let b = _nw { nw_browser_cancel(b) } else { (queue ?? .main).async { self._setState(.cancelled) } }
    }
}

extension NWBrowser: @unchecked Sendable {}
