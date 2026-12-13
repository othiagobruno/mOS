// mOS — overlay Swift do Network.framework (no SDK da Apple ele mora dentro do próprio framework, por isso sai em
// /System/Library/Frameworks/Network.framework/Versions/A/Network; tools/build-swift-overlays-sdk.sh). As assinaturas
// são as do overlay da Apple, para os nomes mangled ($s7Network13NWPathMonitorC...) que os apps importam saírem
// iguais; por baixo, a API C nw_path_monitor_* / nw_path_* / nw_interface_* do libSystem (nwnet.c).
// Este arquivo: NWPathMonitor, NWPath e NWInterface. NWConnection/NWListener/NWBrowser em NetworkConnection.swift,
// NWEndpoint/NWError/endereços em NetworkAddress.swift, NWParameters em NetworkParameters.swift, as opções de
// protocolo em NetworkProtocols.swift e o NWProtocolFramer em NetworkFramer.swift.
// Os == dos enums são explícitos: o sintetizado de enum sem payload sai como __derived_enum_equals, e os apps importam
// o símbolo == ($s7Network6NWPathV6StatusO2eeoiySbAE_AEtFZ).
@_exported import Network
import Dispatch
import _Concurrency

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

    internal let _type: InterfaceType
    internal let _name: String
    internal let _index: Int

    internal init(_type: InterfaceType, name: String, index: Int) {
        self._type = _type
        self._name = name
        self._index = index
    }

    /// cópia dos campos de um nw_interface_t emprestado (o objeto não é retido)
    internal init(_nw i: UnsafeMutableRawPointer) {
        let n = nw_interface_get_name(i).map { String(cString: $0) } ?? ""
        self.init(_type: InterfaceType(_nw: nw_interface_get_type(i)), name: n, index: Int(nw_interface_get_index(i)))
    }

    public var type: InterfaceType { _type }
    public var name: String { _name }
    public var index: Int { _index }

    public var debugDescription: String { _name }

    public static func == (a: NWInterface, b: NWInterface) -> Bool {
        a._index == b._index && a._name == b._name && a._type == b._type
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_index)
        hasher.combine(_name)
    }
}

extension NWInterface.InterfaceType {
    internal init(_nw t: Int32) {
        switch Int(t) {
        case mos_nw_interface_type_wifi: self = .wifi
        case mos_nw_interface_type_cellular: self = .cellular
        case mos_nw_interface_type_wired: self = .wiredEthernet
        case mos_nw_interface_type_loopback: self = .loopback
        default: self = .other
        }
    }
    internal var _nw: Int32 {
        switch self {
        case .other: return Int32(mos_nw_interface_type_other)
        case .wifi: return Int32(mos_nw_interface_type_wifi)
        case .cellular: return Int32(mos_nw_interface_type_cellular)
        case .wiredEthernet: return Int32(mos_nw_interface_type_wired)
        case .loopback: return Int32(mos_nw_interface_type_loopback)
        }
    }
    internal static var _all: [NWInterface.InterfaceType] { [.other, .wifi, .cellular, .wiredEthernet, .loopback] }
}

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
    internal let _usedTypes: [NWInterface.InterfaceType]
    internal let _gateways: [NWEndpoint]

    /// foto de um nw_path_t emprestado (o do update handler): os valores são copiados, o objeto não fica retido
    internal init(_nw p: UnsafeMutableRawPointer) {
        switch Int(nw_path_get_status(p)) {
        case mos_nw_path_status_satisfied: status = .satisfied
        case mos_nw_path_status_satisfiable: status = .requiresConnection
        default: status = .unsatisfied
        }
        switch nw_path_get_unsatisfied_reason(p) {
        case 1: _reason = .cellularDenied
        case 2: _reason = .wifiDenied
        case 3: _reason = .localNetworkDenied
        case 4: _reason = .vpnInactive
        default: _reason = .notAvailable
        }
        var ifs: [NWInterface] = []
        nw_path_enumerate_interfaces(p) { i in
            ifs.append(NWInterface(_nw: i))
            return true
        }
        availableInterfaces = ifs
        isExpensive = nw_path_is_expensive(p)
        _constrained = nw_path_is_constrained(p)
        supportsIPv4 = nw_path_has_ipv4(p)
        supportsIPv6 = nw_path_has_ipv6(p)
        supportsDNS = nw_path_has_dns(p)
        _usedTypes = NWInterface.InterfaceType._all.filter { nw_path_uses_interface_type(p, $0._nw) }
        var gws: [NWEndpoint] = []
        nw_path_enumerate_gateways(p) { e in
            if let g = NWEndpoint(_nw: e) { gws.append(g) }
            return true
        }
        _gateways = gws
        if let e = nw_path_copy_effective_local_endpoint(p) {
            localEndpoint = NWEndpoint(_nw: e)
            nw_release(e)
        } else {
            localEndpoint = nil
        }
        if let e = nw_path_copy_effective_remote_endpoint(p) {
            remoteEndpoint = NWEndpoint(_nw: e)
            nw_release(e)
        } else {
            remoteEndpoint = nil
        }
    }

    /// o caminho antes da primeira atualização do monitor (como no macOS: insatisfeito, sem interfaces)
    internal init(_unsatisfied: ()) {
        status = .unsatisfied
        availableInterfaces = []
        isExpensive = false
        supportsIPv4 = false
        supportsIPv6 = false
        supportsDNS = false
        _reason = .notAvailable
        _constrained = false
        _usedTypes = []
        _gateways = []
        localEndpoint = nil
        remoteEndpoint = nil
    }

    /// roteadores padrão das interfaces do caminho
    public var gateways: [NWEndpoint] { _gateways }

    public var unsatisfiedReason: UnsatisfiedReason { _reason }
    public var isConstrained: Bool { _constrained }
    /// o mOS não tem o modo de dados ultrarrestrito nem a medida de qualidade do enlace
    public var isUltraConstrained: Bool { false }
    public var linkQuality: LinkQuality { .unknown }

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
            lhs.supportsDNS == rhs.supportsDNS && lhs._reason == rhs._reason && lhs._gateways == rhs._gateways &&
            lhs.localEndpoint == rhs.localEndpoint && lhs.remoteEndpoint == rhs.remoteEndpoint
    }
}

// ---------------------------------------------------------------- NWPathMonitor

// não é final: os apps compilados com SDKs anteriores ao macOS 14 chamam os inits pelos dispatch thunks
// ($s7Network13NWPathMonitorC21requiredInterfaceTypeAcA11NWInterfaceV0dE0O_tcfCTj)
public class NWPathMonitor {
    internal let _monitor: UnsafeMutableRawPointer   // nw_path_monitor_t, +1
    internal let _state = DispatchQueue(label: "mos.network.path-monitor")
    internal var _path = NWPath(_unsatisfied: ())
    internal var _handler: (@Sendable (_ newPath: NWPath) -> Void)?
    internal var _queue: DispatchQueue?

    public init() { _monitor = nw_path_monitor_create() }

    public init(requiredInterfaceType: NWInterface.InterfaceType) {
        _monitor = nw_path_monitor_create_with_type(requiredInterfaceType._nw)
    }

    public init(prohibitedInterfaceTypes: [NWInterface.InterfaceType]) {
        _monitor = nw_path_monitor_create()
        for t in prohibitedInterfaceTypes { nw_path_monitor_prohibit_interface_type(_monitor, t._nw) }
    }

    deinit {
        nw_path_monitor_cancel(_monitor)
        nw_release(_monitor)
    }

    /// o canal Ethernet do macOS 13+ é um monitor restrito a interfaces cabeadas
    public static var ethernetChannel: NWPathMonitor { NWPathMonitor(requiredInterfaceType: .wiredEthernet) }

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
            let path = NWPath(_nw: p)
            let (h, conts) = self._state.sync { () -> ((@Sendable (NWPath) -> Void)?, [AsyncStream<NWPath>.Continuation]) in
                self._path = path
                return (self._handler, self._continuations)
            }
            h?(path)
            for c in conts { c.yield(path) }
        }
        nw_path_monitor_start(_monitor)
    }

    final public func cancel() {
        nw_path_monitor_cancel(_monitor)
        let c = _state.sync { () -> [AsyncStream<NWPath>.Continuation] in
            let c = _continuations
            _continuations = []
            return c
        }
        for k in c { k.finish() }
    }

    internal var _continuations: [AsyncStream<NWPath>.Continuation] = []
    internal var _startedForIterator = false
}

extension NWPathMonitor: @unchecked Sendable, CustomDebugStringConvertible, AsyncSequence {
    public typealias Element = NWPath
    public typealias AsyncIterator = NWPathMonitor.Iterator

    final public var debugDescription: String { "NWPathMonitor (\(currentPath.debugDescription))" }

    /// cada iterador recebe os caminhos seguintes; o monitor começa (numa fila própria) se o app ainda não chamou start
    public struct Iterator: AsyncIteratorProtocol {
        public typealias Element = NWPath
        internal var _it: AsyncStream<NWPath>.Iterator
        public mutating func next() async -> NWPath? { await _it.next() }
    }

    final public __consuming func makeAsyncIterator() -> NWPathMonitor.Iterator {
        var cont: AsyncStream<NWPath>.Continuation!
        let stream = AsyncStream<NWPath> { cont = $0 }
        let start = _state.sync { () -> Bool in
            _continuations.append(cont)
            if _queue == nil && !_startedForIterator {
                _startedForIterator = true
                return true
            }
            return false
        }
        if start { self.start(queue: DispatchQueue(label: "mos.network.path-monitor.async")) }
        return Iterator(_it: stream.makeAsyncIterator())
    }
}

extension NWPathMonitor.Iterator: @unchecked Sendable {}
