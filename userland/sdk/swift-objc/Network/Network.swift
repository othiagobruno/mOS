// mOS — overlay Swift do Network.framework (no SDK da Apple ele mora dentro do próprio framework, por isso sai em
// /System/Library/Frameworks/Network.framework/Versions/A/Network; tools/build-swift-overlays-sdk.sh). As assinaturas
// são as do overlay da Apple, para os nomes mangled ($s7Network13NWPathMonitorC...) que os apps importam saírem
// iguais; por baixo, a API C nw_path_monitor_* / nw_path_* / nw_interface_* do libSystem (nwnet.c).
// Este arquivo: NWInterface, NWPath e NWPathMonitor. Os outros tipos estão nos arquivos NW*.swift desta pasta.
// Os == dos enums são explícitos: o sintetizado de enum sem payload sai como __derived_enum_equals, e os apps importam
// o símbolo == ($s7Network6NWPathV6StatusO2eeoiySbAE_AEtFZ).
@_exported import Network
import Dispatch
import Foundation

// ---------------------------------------------------------------- NWInterface

public struct NWInterface: Hashable, CustomDebugStringConvertible, Sendable {
    public enum InterfaceType: Sendable {
        case other
        case wifi
        case cellular
        case wiredEthernet
        case loopback

        public static func == (a: InterfaceType, b: InterfaceType) -> Bool {
            switch (a, b) {
            case (.other, .other), (.wifi, .wifi), (.cellular, .cellular), (.wiredEthernet, .wiredEthernet),
                 (.loopback, .loopback):
                return true
            default:
                return false
            }
        }
    }

    public enum RadioType: Sendable {
        public enum WiFi: Sendable {
            case b
            case a
            case g
            case n
            case ac
            case ax

            public static func == (a: NWInterface.RadioType.WiFi, b: NWInterface.RadioType.WiFi) -> Bool {
                switch (a, b) {
                case (.b, .b), (.a, .a), (.g, .g), (.n, .n), (.ac, .ac), (.ax, .ax): return true
                default: return false
                }
            }
        }

        public enum Cellular: Sendable {
            public enum NewRadio5GVariant: Sendable {
                case sub6GHz
                case mmWave

                public static func == (a: NWInterface.RadioType.Cellular.NewRadio5GVariant,
                                       b: NWInterface.RadioType.Cellular.NewRadio5GVariant) -> Bool {
                    switch (a, b) {
                    case (.sub6GHz, .sub6GHz), (.mmWave, .mmWave): return true
                    default: return false
                    }
                }
            }

            case lte
            case dualConnectivity5G(NWInterface.RadioType.Cellular.NewRadio5GVariant)
            case standalone5G(NWInterface.RadioType.Cellular.NewRadio5GVariant)
            case wcdma
            case gsm
            case cdma
            case evdo
        }

        case wifi(NWInterface.RadioType.WiFi)
        case cell(NWInterface.RadioType.Cellular)

        /// nw_interface_radio_type_t (1...6 Wi-Fi, 0x80... celular); 0 = desconhecido
        internal init?(_nw t: Int32) {
            switch t {
            case 1: self = .wifi(.b)
            case 2: self = .wifi(.a)
            case 3: self = .wifi(.g)
            case 4: self = .wifi(.n)
            case 5: self = .wifi(.ac)
            case 6: self = .wifi(.ax)
            case 0x80: self = .cell(.lte)
            case 0x81: self = .cell(.dualConnectivity5G(.sub6GHz))
            case 0x82: self = .cell(.dualConnectivity5G(.mmWave))
            case 0x83: self = .cell(.standalone5G(.sub6GHz))
            case 0x84: self = .cell(.standalone5G(.mmWave))
            case 0x85: self = .cell(.wcdma)
            case 0x86: self = .cell(.gsm)
            case 0x87: self = .cell(.cdma)
            case 0x88: self = .cell(.evdo)
            default: return nil
            }
        }
    }

    internal let _type: InterfaceType
    internal let _name: String
    internal let _index: Int
    /// o objeto do libSystem quando a interface veio dele (parâmetros com interface exigida precisam dele)
    internal let _nw: nw_interface_t?

    internal init(_type: InterfaceType, name: String, index: Int, nw: nw_interface_t? = nil) {
        self._type = _type
        self._name = name
        self._index = index
        self._nw = nw
    }

    internal init(_ i: nw_interface_t) {
        let n = _nwString(nw_interface_get_name(i)) ?? ""
        self.init(_type: InterfaceType(_nw: nw_interface_get_type(i)), name: n, index: Int(nw_interface_get_index(i)), nw: i)
    }

    /// interface pelo nome BSD (o %en0 de um endereço IPv6), pelo if_nametoindex do libSystem
    internal init?(_name: String) {
        let idx = Int(mos_nw_if_nametoindex(_name))
        guard idx != 0 else { return nil }
        self.init(_type: _name.hasPrefix("lo") ? .loopback : .other, name: _name, index: idx)
    }

    internal init?(_index: Int) {
        var buf = [CChar](repeating: 0, count: 32)
        let name: String? = buf.withUnsafeMutableBufferPointer { b in
            mos_nw_if_indextoname(UInt32(truncatingIfNeeded: _index), b.baseAddress!).map { String(cString: $0) }
        }
        guard let name else { return nil }
        self.init(_type: name.hasPrefix("lo") ? .loopback : .other, name: name, index: _index)
    }

    public var debugDescription: String { _name }
    public var type: InterfaceType { _type }
    public var name: String { _name }
    public var index: Int { _index }

    public static func == (a: NWInterface, b: NWInterface) -> Bool {
        a._index == b._index && a._name == b._name
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_index)
        hasher.combine(_name)
    }
}

extension NWInterface.InterfaceType {
    internal init(_nw t: Int32) {
        switch t {
        case 1: self = .wifi
        case 2: self = .cellular
        case 3: self = .wiredEthernet
        case 4: self = .loopback
        default: self = .other
        }
    }
    /// nw_interface_type_t
    internal var _nw: Int32 {
        switch self {
        case .other: return 0
        case .wifi: return 1
        case .cellular: return 2
        case .wiredEthernet: return 3
        case .loopback: return 4
        }
    }
    internal static var _all: [NWInterface.InterfaceType] { [.other, .wifi, .cellular, .wiredEthernet, .loopback] }
}

extension NWInterface.InterfaceType: Equatable {}
extension NWInterface.InterfaceType: Hashable {}
extension NWInterface.RadioType.WiFi: Equatable {}
extension NWInterface.RadioType.WiFi: Hashable {}
extension NWInterface.RadioType.Cellular.NewRadio5GVariant: Equatable {}
extension NWInterface.RadioType.Cellular.NewRadio5GVariant: Hashable {}

// ---------------------------------------------------------------- NWPath

public struct NWPath: Equatable, CustomDebugStringConvertible, Sendable {
    public enum Status: Sendable {
        case satisfied
        case unsatisfied
        case requiresConnection

        public static func == (a: Status, b: Status) -> Bool {
            switch (a, b) {
            case (.satisfied, .satisfied), (.unsatisfied, .unsatisfied), (.requiresConnection, .requiresConnection):
                return true
            default:
                return false
            }
        }
    }

    public enum UnsatisfiedReason: Sendable {
        case notAvailable
        case cellularDenied
        case wifiDenied
        case localNetworkDenied
        case vpnInactive

        public static func == (a: UnsatisfiedReason, b: UnsatisfiedReason) -> Bool {
            switch (a, b) {
            case (.notAvailable, .notAvailable), (.cellularDenied, .cellularDenied), (.wifiDenied, .wifiDenied),
                 (.localNetworkDenied, .localNetworkDenied), (.vpnInactive, .vpnInactive):
                return true
            default:
                return false
            }
        }
    }

    public enum LinkQuality: Sendable {
        case unknown
        case minimal
        case moderate
        case good

        public static func == (a: LinkQuality, b: LinkQuality) -> Bool {
            switch (a, b) {
            case (.unknown, .unknown), (.minimal, .minimal), (.moderate, .moderate), (.good, .good):
                return true
            default:
                return false
            }
        }
    }

    public let status: Status
    public let availableInterfaces: [NWInterface]
    public let isExpensive: Bool
    public let supportsIPv4: Bool
    public let supportsIPv6: Bool
    public let supportsDNS: Bool
    public let localEndpoint: NWEndpoint?
    public let remoteEndpoint: NWEndpoint?

    internal let _reason: UnsatisfiedReason
    internal let _constrained: Bool
    internal let _ultraConstrained: Bool
    internal let _quality: LinkQuality
    internal let _gateways: [NWEndpoint]
    internal let _usedTypes: [NWInterface.InterfaceType]

    /// foto de um nw_path_t (o do update handler): os valores são copiados, o objeto não fica retido
    internal init(_ p: nw_path_t) {
        switch nw_path_get_status(p) {
        case 1: status = .satisfied
        case 3: status = .requiresConnection
        default: status = .unsatisfied
        }
        switch nw_path_get_unsatisfied_reason(p) {
        case 1: _reason = .cellularDenied
        case 2: _reason = .wifiDenied
        case 3: _reason = .localNetworkDenied
        case 4: _reason = .vpnInactive
        default: _reason = .notAvailable
        }
        switch nw_path_get_link_quality(p) {
        case 1: _quality = .minimal
        case 2: _quality = .moderate
        case 3: _quality = .good
        default: _quality = .unknown
        }
        var ifs: [NWInterface] = []
        nw_path_enumerate_interfaces(p) { i in
            ifs.append(NWInterface(i))
            return true
        }
        availableInterfaces = ifs
        var gws: [NWEndpoint] = []
        nw_path_enumerate_gateways(p) { e in
            gws.append(NWEndpoint(_nw: e))
            return true
        }
        _gateways = gws
        isExpensive = nw_path_is_expensive(p)
        _constrained = nw_path_is_constrained(p)
        _ultraConstrained = nw_path_is_ultra_constrained(p)
        supportsIPv4 = nw_path_has_ipv4(p)
        supportsIPv6 = nw_path_has_ipv6(p)
        supportsDNS = nw_path_has_dns(p)
        localEndpoint = nw_path_copy_effective_local_endpoint(p).map { NWEndpoint(_nw: $0) }
        remoteEndpoint = nw_path_copy_effective_remote_endpoint(p).map { NWEndpoint(_nw: $0) }
        _usedTypes = NWInterface.InterfaceType._all.filter { nw_path_uses_interface_type(p, $0._nw) }
    }

    /// o caminho antes da primeira atualização do monitor (como no macOS: insatisfeito, sem interfaces)
    internal init(_unsatisfied: ()) {
        status = .unsatisfied
        availableInterfaces = []
        isExpensive = false
        supportsIPv4 = false
        supportsIPv6 = false
        supportsDNS = false
        localEndpoint = nil
        remoteEndpoint = nil
        _reason = .notAvailable
        _constrained = false
        _ultraConstrained = false
        _quality = .unknown
        _gateways = []
        _usedTypes = []
    }

    public var unsatisfiedReason: UnsatisfiedReason { _reason }
    public var isConstrained: Bool { _constrained }
    public var isUltraConstrained: Bool { _ultraConstrained }
    public var linkQuality: LinkQuality { _quality }
    public var gateways: [NWEndpoint] { _gateways }

    public func usesInterfaceType(_ type: NWInterface.InterfaceType) -> Bool { _usedTypes.contains(type) }

    public var debugDescription: String {
        let s: String
        switch status {
        case .satisfied: s = "satisfied"
        case .unsatisfied: s = "unsatisfied"
        case .requiresConnection: s = "requiresConnection"
        }
        let names = availableInterfaces.map { $0.name }.joined(separator: ", ")
        return names.isEmpty ? s : "\(s) (\(names))"
    }

    public static func == (lhs: NWPath, rhs: NWPath) -> Bool {
        lhs.status == rhs.status && lhs.availableInterfaces == rhs.availableInterfaces &&
            lhs.isExpensive == rhs.isExpensive && lhs._constrained == rhs._constrained &&
            lhs.supportsIPv4 == rhs.supportsIPv4 && lhs.supportsIPv6 == rhs.supportsIPv6 &&
            lhs.supportsDNS == rhs.supportsDNS && lhs._reason == rhs._reason &&
            lhs.localEndpoint == rhs.localEndpoint && lhs.remoteEndpoint == rhs.remoteEndpoint
    }
}

extension NWPath.Status: Equatable {}
extension NWPath.Status: Hashable {}
extension NWPath.UnsatisfiedReason: Equatable {}
extension NWPath.UnsatisfiedReason: Hashable {}
extension NWPath.LinkQuality: Equatable {}
extension NWPath.LinkQuality: Hashable {}

// ---------------------------------------------------------------- NWPathMonitor

@_objcRuntimeName(_TtC7Network14_NWPathMonitor)
final public class NWPathMonitor {
    internal let _monitor: nw_path_monitor_t
    internal let _state = _NWLock()
    internal var _path = NWPath(_unsatisfied: ())
    internal var _handler: (@Sendable (_ newPath: NWPath) -> Void)?
    internal var _queue: DispatchQueue?
    /// os iteradores de `for await path in monitor`
    internal var _continuations: [Int: AsyncStream<NWPath>.Continuation] = [:]
    internal var _nextContinuation = 0

    public init() { _monitor = nw_path_monitor_create() }

    public init(requiredInterfaceType: NWInterface.InterfaceType) {
        _monitor = nw_path_monitor_create_with_type(requiredInterfaceType._nw)
    }

    public init(prohibitedInterfaceTypes: [NWInterface.InterfaceType]) {
        _monitor = nw_path_monitor_create()
        for t in prohibitedInterfaceTypes { nw_path_monitor_prohibit_interface_type(_monitor, t._nw) }
    }

    internal init(_ensuringEthernet: ()) { _monitor = nw_path_monitor_create_for_ethernet_channel() }

    deinit {
        nw_path_monitor_cancel(_monitor)
        for c in _continuations.values { c.finish() }
    }

    /// o canal Ethernet do macOS 13+ é um monitor restrito a interfaces cabeadas
    public static var ethernetChannel: NWPathMonitor { NWPathMonitor(_ensuringEthernet: ()) }

    final public var currentPath: NWPath {
        get { _state.sync { _path } }
        set { _state.sync { _path = newValue } }
    }

    @preconcurrency final public var pathUpdateHandler: (@Sendable (_ newPath: NWPath) -> Void)? {
        get { _state.sync { _handler } }
        set { _state.sync { _handler = newValue } }
    }

    final public var queue: DispatchQueue? { _state.sync { _queue } }

    /// como no macOS: a primeira chamada vale; as seguintes não mudam a fila
    final public func start(queue: DispatchQueue) {
        let first = _state.sync { () -> Bool in
            if _queue != nil { return false }
            _queue = queue
            return true
        }
        guard first else { return }
        nw_path_monitor_set_queue(_monitor, queue)
        nw_path_monitor_set_update_handler(_monitor) { [weak self] p in
            guard let self = self else { return }
            let path = NWPath(p)
            let (h, cs) = self._state.sync { () -> ((@Sendable (NWPath) -> Void)?, [AsyncStream<NWPath>.Continuation]) in
                self._path = path
                return (self._handler, Array(self._continuations.values))
            }
            h?(path)
            for c in cs { c.yield(path) }
        }
        nw_path_monitor_start(_monitor)
    }

    final public func cancel() {
        nw_path_monitor_cancel(_monitor)
        let cs = _state.sync { () -> [AsyncStream<NWPath>.Continuation] in
            let v = Array(_continuations.values)
            _continuations.removeAll()
            return v
        }
        for c in cs { c.finish() }
    }
}

extension NWPathMonitor: @unchecked Sendable, CustomDebugStringConvertible, AsyncSequence {
    public typealias Element = NWPath
    public typealias AsyncIterator = NWPathMonitor.Iterator

    final public var debugDescription: String { "NWPathMonitor (\(currentPath.debugDescription))" }

    public struct Iterator: AsyncIteratorProtocol {
        internal var _it: AsyncStream<NWPath>.Iterator
        internal let _monitor: NWPathMonitor

        public mutating func next() async -> NWPathMonitor.Element? { await _it.next() }
    }

    /// cada iterador recebe os caminhos novos; se o monitor ainda não começou, começa numa fila própria (como no
    /// macOS, iterar basta para ligar o monitor)
    final public __consuming func makeAsyncIterator() -> NWPathMonitor.Iterator {
        var cont: AsyncStream<NWPath>.Continuation!
        let stream = AsyncStream<NWPath>(bufferingPolicy: .bufferingNewest(1)) { cont = $0 }
        let (key, started) = _state.sync { () -> (Int, Bool) in
            let k = _nextContinuation
            _nextContinuation += 1
            _continuations[k] = cont
            return (k, _queue != nil)
        }
        cont.onTermination = { [weak self] _ in
            _ = self?._state.sync { self?._continuations.removeValue(forKey: key) }
        }
        if started {
            let p = currentPath
            if p.status != .unsatisfied || !p.availableInterfaces.isEmpty { cont.yield(p) }
        } else {
            start(queue: DispatchQueue(label: "mos.network.path-monitor.async"))
        }
        return Iterator(_it: stream.makeAsyncIterator(), _monitor: self)
    }
}

@available(*, unavailable)
extension NWPathMonitor.Iterator: Sendable {}
