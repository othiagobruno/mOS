// mOS — overlay Swift do Network.framework: NWError, IPv4Address/IPv6Address, NWEndpoint (Host, Port) e NWTXTRecord.
// As declarações seguem o .swiftinterface do SDK (para os nomes mangled saírem iguais); a implementação é do mOS:
// endereços guardados em bytes de rede, texto por inet_pton/inet_ntop, endpoints convertidos para o nw_endpoint_t do
// libSystem (userland/libsystem/nwnet.c) quando vão para uma conexão.
import Darwin
import Foundation

// ---------------------------------------------------------------- NWError

public enum NWError: Error, CustomDebugStringConvertible, Equatable {
    case posix(POSIXErrorCode)
    case dns(Int32)          // DNSServiceErrorType
    case tls(Int32)          // OSStatus
    case wifiAware(Int32)

    public var debugDescription: String {
        switch self {
        case .posix(let c):
            return "POSIXErrorCode(rawValue: \(c.rawValue)): " + String(cString: strerror(c.rawValue))
        case .dns(let c): return "DNSServiceErrorType(\(c))"
        case .tls(let c): return "OSStatus(\(c))"
        case .wifiAware(let c): return "WiFiAwareError(\(c))"
        }
    }

    public static func == (a: NWError, b: NWError) -> Bool {
        switch (a, b) {
        case (.posix(let x), .posix(let y)): return x == y
        case (.dns(let x), .dns(let y)): return x == y
        case (.tls(let x), .tls(let y)): return x == y
        case (.wifiAware(let x), .wifiAware(let y)): return x == y
        default: return false
        }
    }

    /// nw_error_t emprestado (pode ser nulo)
    internal init?(_nw e: UnsafeMutableRawPointer?) {
        guard let e = e else { return nil }
        let code = nw_error_get_error_code(e)
        switch Int(nw_error_get_error_domain(e)) {
        case mos_nw_error_domain_dns: self = .dns(Int32(code))
        case mos_nw_error_domain_tls: self = .tls(Int32(code))
        default: self = .posix(POSIXErrorCode(rawValue: Int32(code)) ?? .EIO)
        }
    }
}

extension NWError: CustomNSError {
    public var errorCode: Int {
        switch self {
        case .posix(let c): return Int(c.rawValue)
        case .dns(let c), .tls(let c), .wifiAware(let c): return Int(c)
        }
    }
    public var errorUserInfo: [String: Any] { ["NSLocalizedDescription": debugDescription] }
    public var _domain: String {
        switch self {
        case .posix: return "NSPOSIXErrorDomain"
        case .dns: return "kNWErrorDomainDNS"
        case .tls: return "kNWErrorDomainTLS"
        case .wifiAware: return "kNWErrorDomainWiFiAware"
        }
    }
}

// ---------------------------------------------------------------- endereços IP

public protocol IPAddress: Sendable {
    var rawValue: Data { get }
    init?(_ rawValue: Data, _ interface: NWInterface?)
    init?(_ string: String)
    var interface: NWInterface? { get }
    var isLoopback: Bool { get }
    var isLinkLocal: Bool { get }
    var isMulticast: Bool { get }
}

/// "en0" → NWInterface (só nome e índice: o tipo vem do monitor de caminho quando ele conhece a interface)
internal func _mosInterface(named n: String) -> NWInterface? {
    let idx = if_nametoindex(n)
    guard idx != 0 else { return nil }
    return NWInterface(_type: n.hasPrefix("lo") ? .loopback : .other, name: n, index: Int(idx))
}

internal func _mosInterface(index: UInt32) -> NWInterface? {
    guard index != 0 else { return nil }
    var buf = [CChar](repeating: 0, count: 64)
    guard if_indextoname(index, &buf) != nil else { return nil }
    let n = String(cString: buf)
    return NWInterface(_type: n.hasPrefix("lo") ? .loopback : .other, name: n, index: Int(index))
}

public struct IPv4Address: IPAddress, Hashable, CustomDebugStringConvertible {
    internal var _b: (UInt8, UInt8, UInt8, UInt8)

    internal init(_ a: UInt8, _ b: UInt8, _ c: UInt8, _ d: UInt8) {
        _b = (a, b, c, d)
        interface = nil
    }

    public static let any = IPv4Address(0, 0, 0, 0)
    public static let broadcast = IPv4Address(255, 255, 255, 255)
    public static let loopback = IPv4Address(127, 0, 0, 1)
    public static let allHostsGroup = IPv4Address(224, 0, 0, 1)
    public static let allRoutersGroup = IPv4Address(224, 0, 0, 2)
    public static let allReportsGroup = IPv4Address(224, 0, 0, 22)
    public static let mdnsGroup = IPv4Address(224, 0, 0, 251)

    public var isLoopback: Bool { _b.0 == 127 }
    public var isLinkLocal: Bool { _b.0 == 169 && _b.1 == 254 }
    public var isMulticast: Bool { _b.0 >= 224 && _b.0 <= 239 }

    public var rawValue: Data { Data([_b.0, _b.1, _b.2, _b.3]) }

    public init?(_ rawValue: Data, _ interface: NWInterface? = nil) {
        guard rawValue.count == 4 else { return nil }
        let a = [UInt8](rawValue)
        _b = (a[0], a[1], a[2], a[3])
        self.interface = interface
    }

    public init?(_ string: String) {
        var s = string
        var iface: NWInterface? = nil
        if let p = s.firstIndex(of: "%") {
            iface = _mosInterface(named: String(s[s.index(after: p)...]))
            s = String(s[..<p])
        }
        var a = in_addr()
        guard inet_pton(AF_INET, s, &a) == 1 else { return nil }
        let v = a.s_addr   // ordem de rede na memória
        _b = withUnsafeBytes(of: v) { ($0[0], $0[1], $0[2], $0[3]) }
        interface = iface
    }

    public let interface: NWInterface?

    public static func == (lhs: IPv4Address, rhs: IPv4Address) -> Bool {
        lhs._b == rhs._b && lhs.interface == rhs.interface
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_b.0); hasher.combine(_b.1); hasher.combine(_b.2); hasher.combine(_b.3)
        hasher.combine(interface)
    }

    public var debugDescription: String {
        let s = "\(_b.0).\(_b.1).\(_b.2).\(_b.3)"
        if let i = interface { return s + "%" + i.name }
        return s
    }
    internal var _text: String { "\(_b.0).\(_b.1).\(_b.2).\(_b.3)" }
}

public struct IPv6Address: IPAddress, Hashable, CustomDebugStringConvertible {
    internal var _b: [UInt8]   // 16 bytes

    internal init(_bytes: [UInt8]) {
        _b = _bytes
        interface = nil
    }

    public static let any = IPv6Address(_bytes: [UInt8](repeating: 0, count: 16))
    public static let broadcast = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [1])
    public static let loopback = IPv6Address(_bytes: [UInt8](repeating: 0, count: 15) + [1])
    public static let nodeLocalNodes = IPv6Address(_bytes: [0xff, 0x01] + [UInt8](repeating: 0, count: 13) + [1])
    public static let linkLocalNodes = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [1])
    public static let linkLocalRouters = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [2])

    public enum Scope: UInt8 {
        case nodeLocal = 1
        case linkLocal = 2
        case siteLocal = 5
        case organizationLocal = 8
        case global = 14
    }

    public var isAny: Bool { _b.allSatisfy { $0 == 0 } }
    public var isLoopback: Bool { _b[0..<15].allSatisfy { $0 == 0 } && _b[15] == 1 }
    public var isIPv4Compatabile: Bool {
        _b[0..<12].allSatisfy { $0 == 0 } && !(_b[12] == 0 && _b[13] == 0 && _b[14] == 0 && _b[15] <= 1)
    }
    public var isIPv4Mapped: Bool { _b[0..<10].allSatisfy { $0 == 0 } && _b[10] == 0xff && _b[11] == 0xff }
    public var asIPv4: IPv4Address? {
        guard isIPv4Mapped || isIPv4Compatabile else { return nil }
        return IPv4Address(_b[12], _b[13], _b[14], _b[15])
    }
    public var is6to4: Bool { _b[0] == 0x20 && _b[1] == 0x02 }
    public var isLinkLocal: Bool { _b[0] == 0xfe && (_b[1] & 0xc0) == 0x80 }
    public var isMulticast: Bool { _b[0] == 0xff }
    public var multicastScope: IPv6Address.Scope? {
        guard isMulticast else { return nil }
        return Scope(rawValue: _b[1] & 0x0f)
    }
    public var isUniqueLocal: Bool { _b[0] == 0xfc || _b[0] == 0xfd }

    public init?(_ rawValue: Data, _ interface: NWInterface? = nil) {
        guard rawValue.count == 16 else { return nil }
        _b = [UInt8](rawValue)
        self.interface = interface
    }

    public init?(_ string: String) {
        var s = string
        if s.hasPrefix("["), s.hasSuffix("]") { s = String(s.dropFirst().dropLast()) }
        var iface: NWInterface? = nil
        if let p = s.firstIndex(of: "%") {
            iface = _mosInterface(named: String(s[s.index(after: p)...]))
            s = String(s[..<p])
        }
        var a = in6_addr()
        guard inet_pton(AF_INET6, s, &a) == 1 else { return nil }
        _b = withUnsafeBytes(of: &a) { [UInt8]($0) }
        interface = iface
    }

    public let interface: NWInterface?

    public var rawValue: Data { Data(_b) }

    public static func == (lhs: IPv6Address, rhs: IPv6Address) -> Bool {
        lhs._b == rhs._b && lhs.interface == rhs.interface
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_b)
        hasher.combine(interface)
    }

    internal var _text: String {
        var a = in6_addr()
        withUnsafeMutableBytes(of: &a) { d in for i in 0..<16 { d[i] = _b[i] } }
        var buf = [CChar](repeating: 0, count: 64)
        guard inet_ntop(AF_INET6, &a, &buf, socklen_t(buf.count)) != nil else { return "::" }
        return String(cString: buf)
    }

    public var debugDescription: String {
        if let i = interface { return _text + "%" + i.name }
        return _text
    }
}

// ---------------------------------------------------------------- NWEndpoint

public enum NWEndpoint: Hashable, CustomDebugStringConvertible, Sendable {
    case hostPort(host: NWEndpoint.Host, port: NWEndpoint.Port)
    case service(name: String, type: String, domain: String, interface: NWInterface?)
    case unix(path: String)
    case url(_: URL)

    public enum Host: Hashable, CustomDebugStringConvertible, ExpressibleByStringLiteral, Sendable {
        public typealias StringLiteralType = String
        case name(String, NWInterface?)
        case ipv4(IPv4Address)
        case ipv6(IPv6Address)

        public init(stringLiteral: NWEndpoint.Host.StringLiteralType) { self.init(stringLiteral) }

        /// literal IPv4/IPv6 vira endereço (como no macOS); o resto é nome
        public init(_ string: String) {
            if let a = IPv4Address(string) {
                self = .ipv4(a)
            } else if let a = IPv6Address(string) {
                self = .ipv6(a)
            } else if let p = string.firstIndex(of: "%") {
                self = .name(String(string[..<p]), _mosInterface(named: String(string[string.index(after: p)...])))
            } else {
                self = .name(string, nil)
            }
        }

        public var interface: NWInterface? {
            switch self {
            case .name(_, let i): return i
            case .ipv4(let a): return a.interface
            case .ipv6(let a): return a.interface
            }
        }

        public var debugDescription: String {
            switch self {
            case .name(let n, let i): return i.map { n + "%" + $0.name } ?? n
            case .ipv4(let a): return a.debugDescription
            case .ipv6(let a): return a.debugDescription
            }
        }

        public static func == (a: NWEndpoint.Host, b: NWEndpoint.Host) -> Bool {
            switch (a, b) {
            case (.name(let x, let i), .name(let y, let j)): return x == y && i == j
            case (.ipv4(let x), .ipv4(let y)): return x == y
            case (.ipv6(let x), .ipv6(let y)): return x == y
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            switch self {
            case .name(let n, let i): hasher.combine(0); hasher.combine(n); hasher.combine(i)
            case .ipv4(let a): hasher.combine(1); hasher.combine(a)
            case .ipv6(let a): hasher.combine(2); hasher.combine(a)
            }
        }

        /// texto que o nw_endpoint_create_host entende (sem a zona)
        internal var _cName: String {
            switch self {
            case .name(let n, _): return n
            case .ipv4(let a): return a._text
            case .ipv6(let a): return a._text
            }
        }
    }

    public struct Port: Hashable, CustomDebugStringConvertible, ExpressibleByIntegerLiteral, RawRepresentable, Sendable {
        public typealias IntegerLiteralType = UInt16
        internal let _v: UInt16

        internal init(_v: UInt16) { self._v = _v }

        public static let any = Port(_v: 0)
        public static let ssh = Port(_v: 22)
        public static let smtp = Port(_v: 25)
        public static let http = Port(_v: 80)
        public static let pop = Port(_v: 110)
        public static let imap = Port(_v: 143)
        public static let https = Port(_v: 443)
        public static let imaps = Port(_v: 993)
        public static let socks = Port(_v: 1080)

        public var rawValue: UInt16 { _v }

        /// número ou nome de serviço (/etc/services, como o getservbyname do macOS)
        public init?(_ service: String) {
            if let n = UInt16(service) {
                _v = n
                return
            }
            guard let se = getservbyname(service, nil) else { return nil }
            _v = UInt16(bigEndian: UInt16(truncatingIfNeeded: se.pointee.s_port))
        }

        public init(integerLiteral value: NWEndpoint.Port.IntegerLiteralType) { _v = value }
        public init?(rawValue: UInt16) { _v = rawValue }

        public var debugDescription: String { String(_v) }
        public typealias RawValue = UInt16

        public static func == (a: Port, b: Port) -> Bool { a._v == b._v }
        public func hash(into hasher: inout Hasher) { hasher.combine(_v) }
    }

    public var interface: NWInterface? {
        switch self {
        case .hostPort(let h, _): return h.interface
        case .service(_, _, _, let i): return i
        default: return nil
        }
    }

    /// o TXT que veio com o resultado de um NWBrowser (o mOS ainda não navega Bonjour: sempre nulo)
    public var txtRecord: NWTXTRecord? { nil }

    public init?(copying endpoint: NWEndpoint, newPort: NWEndpoint.Port) {
        guard case .hostPort(let h, _) = endpoint else { return nil }
        self = .hostPort(host: h, port: newPort)
    }

    public static func == (lhs: NWEndpoint, rhs: NWEndpoint) -> Bool {
        switch (lhs, rhs) {
        case (.hostPort(let h1, let p1), .hostPort(let h2, let p2)): return h1 == h2 && p1 == p2
        case (.service(let a1, let b1, let c1, let i1), .service(let a2, let b2, let c2, let i2)):
            return a1 == a2 && b1 == b2 && c1 == c2 && i1 == i2
        case (.unix(let a), .unix(let b)): return a == b
        case (.url(let a), .url(let b)): return a == b
        default: return false
        }
    }
    public func hash(into hasher: inout Hasher) {
        switch self {
        case .hostPort(let h, let p): hasher.combine(0); hasher.combine(h); hasher.combine(p)
        case .service(let a, let b, let c, let i): hasher.combine(1); hasher.combine(a); hasher.combine(b); hasher.combine(c); hasher.combine(i)
        case .unix(let p): hasher.combine(2); hasher.combine(p)
        case .url(let u): hasher.combine(3); hasher.combine(u)
        }
    }

    public var debugDescription: String {
        switch self {
        case .hostPort(let h, let p):
            if case .ipv6 = h { return "[\(h.debugDescription)]:\(p.debugDescription)" }
            return "\(h.debugDescription):\(p.debugDescription)"
        case .service(let n, let t, let d, _): return "\(n).\(t).\(d)"
        case .unix(let p): return p
        case .url(let u): return u.absoluteString
        }
    }

    /// nw_endpoint_t +1 (nw_release no fim)
    internal func _makeNW() -> UnsafeMutableRawPointer? {
        switch self {
        case .hostPort(let h, let p):
            return nw_endpoint_create_host(h._cName, String(p.rawValue))
        case .service(let n, let t, let d, _):
            return nw_endpoint_create_bonjour_service(n, t, d)
        case .unix(let path):
            // o nwnet.c não tem socket local: o endpoint vira um nome que a conexão não resolve (falha com erro DNS)
            return nw_endpoint_create_host(path, "0")
        case .url(let u):
            return nw_endpoint_create_url(u.absoluteString)
        }
    }

    /// nw_endpoint_t emprestado → NWEndpoint
    internal init?(_nw e: UnsafeMutableRawPointer?) {
        guard let e = e else { return nil }
        let port = Port(_v: nw_endpoint_get_port(e))
        switch Int(nw_endpoint_get_type(e)) {
        case mos_nw_endpoint_type_address:
            guard let sa = nw_endpoint_get_address(e) else { return nil }
            if sa[1] == 2 {
                self = .hostPort(host: .ipv4(IPv4Address(sa[4], sa[5], sa[6], sa[7])), port: port)
            } else {
                let b = (0..<16).map { sa[8 + $0] }
                let scope = UInt32(sa[24]) | UInt32(sa[25]) << 8 | UInt32(sa[26]) << 16 | UInt32(sa[27]) << 24
                var a = IPv6Address(_bytes: b)
                if let i = _mosInterface(index: scope), let z = IPv6Address(Data(b), i) { a = z }
                self = .hostPort(host: .ipv6(a), port: port)
            }
        case mos_nw_endpoint_type_host:
            let n = nw_endpoint_get_hostname(e).map { String(cString: $0) } ?? ""
            self = .hostPort(host: Host(n), port: port)
        case mos_nw_endpoint_type_bonjour_service:
            let n = nw_endpoint_get_bonjour_service_name(e).map { String(cString: $0) } ?? ""
            let t = nw_endpoint_get_bonjour_service_type(e).map { String(cString: $0) } ?? ""
            let d = nw_endpoint_get_bonjour_service_domain(e).map { String(cString: $0) } ?? "local."
            self = .service(name: n, type: t, domain: d, interface: nil)
        case mos_nw_endpoint_type_url:
            guard let s = nw_endpoint_get_url(e), let u = URL(string: String(cString: s)) else { return nil }
            self = .url(u)
        default:
            return nil
        }
    }
}

// ---------------------------------------------------------------- NWTXTRecord (RFC 6763 §6)

public struct NWTXTRecord: Sendable {
    public enum Entry: Hashable, CustomDebugStringConvertible, Sendable {
        case none
        case empty
        case string(String)
        case data(Data)

        public var data: Data? {
            switch self {
            case .none, .empty: return nil
            case .string(let s): return Data(s.utf8)
            case .data(let d): return d
            }
        }

        public init(_ data: Data?) {
            guard let d = data else { self = .none; return }
            if d.isEmpty { self = .empty }
            else if let s = String(data: d, encoding: .utf8) { self = .string(s) }
            else { self = .data(d) }
        }

        public static func == (lhs: Entry, rhs: Entry) -> Bool {
            switch (lhs, rhs) {
            case (.none, .none), (.empty, .empty): return true
            case (.string(let a), .string(let b)): return a == b
            case (.data(let a), .data(let b)): return a == b
            case (.string(let a), .data(let b)), (.data(let b), .string(let a)): return Data(a.utf8) == b
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            switch self {
            case .none: hasher.combine(0)
            case .empty: hasher.combine(1)
            case .string(let s): hasher.combine(2); hasher.combine(Data(s.utf8))
            case .data(let d): hasher.combine(2); hasher.combine(d)
            }
        }

        public var debugDescription: String {
            switch self {
            case .none: return "none"
            case .empty: return "empty"
            case .string(let s): return s
            case .data(let d): return d.description
            }
        }
    }

    /// pares na ordem de inserção; chave sem distinção de caixa (RFC 6763 §6.4)
    internal var _items: [(key: String, value: Entry)] = []

    public init(_ dictionary: [String: String] = [:]) {
        for (k, v) in dictionary.sorted(by: { $0.key < $1.key }) { setEntry(.string(v), for: k) }
    }
    public init(_ dataDictionary: [String: Data]) {
        for (k, v) in dataDictionary.sorted(by: { $0.key < $1.key }) { setEntry(Entry(v), for: k) }
    }
    public init(_ entryDictionary: [String: NWTXTRecord.Entry]) {
        for (k, v) in entryDictionary.sorted(by: { $0.key < $1.key }) { setEntry(v, for: k) }
    }
    /// formato do fio: cadeias de [tamanho][chave=valor]
    public init(_ data: Data) {
        let b = [UInt8](data)
        var i = 0
        while i < b.count {
            let n = Int(b[i])
            i += 1
            guard i + n <= b.count else { break }
            let item = b[i..<(i + n)]
            i += n
            if item.isEmpty { continue }
            if let eq = item.firstIndex(of: UInt8(ascii: "=")) {
                let k = String(decoding: item[item.startIndex..<eq], as: UTF8.self)
                let v = Data(item[(eq + 1)...])
                if getEntry(for: k) == nil { setEntry(v.isEmpty ? .empty : Entry(v), for: k) }
            } else {
                let k = String(decoding: item, as: UTF8.self)
                if getEntry(for: k) == nil { setEntry(.none, for: k) }
            }
        }
    }

    internal func _find(_ key: String) -> Int? {
        let l = key.lowercased()
        return _items.firstIndex { $0.key.lowercased() == l }
    }

    @discardableResult
    public mutating func removeEntry(key: String) -> Bool {
        guard let i = _find(key) else { return false }
        _items.remove(at: i)
        return true
    }

    public func getEntry(for key: String) -> NWTXTRecord.Entry? { _find(key).map { _items[$0].value } }

    public var entries: [String: NWTXTRecord.Entry] {
        var d: [String: Entry] = [:]
        for it in _items { d[it.key] = it.value }
        return d
    }

    public var data: Data {
        var out = Data()
        for it in _items {
            var item = Data(it.key.utf8)
            switch it.value {
            case .none: break
            case .empty: item.append(UInt8(ascii: "="))
            case .string(let s): item.append(UInt8(ascii: "=")); item.append(contentsOf: Array(s.utf8))
            case .data(let d): item.append(UInt8(ascii: "=")); item.append(d)
            }
            if item.count > 255 { item = item.prefix(255) }
            out.append(UInt8(item.count))
            out.append(item)
        }
        if out.isEmpty { out.append(0) }   // TXT vazio = um byte zero (RFC 6763 §6.1)
        return out
    }

    /// chave vazia, com "=" ou acima de 255 bytes não entra
    @discardableResult
    public mutating func setEntry(_ entry: NWTXTRecord.Entry, for key: String) -> Bool {
        guard !key.isEmpty, !key.contains("="), key.utf8.count + (entry.data?.count ?? 0) < 255 else { return false }
        if let i = _find(key) { _items[i] = (key, entry) } else { _items.append((key, entry)) }
        return true
    }

    public subscript(key: String) -> String? {
        get {
            guard let e = getEntry(for: key) else { return nil }
            switch e {
            case .none, .empty: return ""
            case .string(let s): return s
            case .data(let d): return String(data: d, encoding: .utf8)
            }
        }
        set {
            if let v = newValue { setEntry(.string(v), for: key) } else { removeEntry(key: key) }
        }
    }

    public var dictionary: [String: String] {
        var d: [String: String] = [:]
        for it in _items { d[it.key] = self[it.key] ?? "" }
        return d
    }

    public var dataDictionary: [String: Data] {
        var d: [String: Data] = [:]
        for it in _items { d[it.key] = it.value.data ?? Data() }
        return d
    }
}

extension NWTXTRecord: Equatable {
    public static func == (lhs: NWTXTRecord, rhs: NWTXTRecord) -> Bool { lhs.entries == rhs.entries }
}

extension NWTXTRecord: Collection {
    public typealias Element = (key: String, value: NWTXTRecord.Entry)
    public subscript(position: NWTXTRecord.Index) -> NWTXTRecord.Element { _items[position._i] }
    public struct Index: Comparable {
        internal let _i: Int
        public static func == (lhs: Index, rhs: Index) -> Bool { lhs._i == rhs._i }
        public static func < (lhs: Index, rhs: Index) -> Bool { lhs._i < rhs._i }
    }
    public var startIndex: NWTXTRecord.Index { Index(_i: 0) }
    public var endIndex: NWTXTRecord.Index { Index(_i: _items.count) }
    public func index(after i: NWTXTRecord.Index) -> NWTXTRecord.Index { Index(_i: i._i + 1) }
}

extension NWTXTRecord: CustomDebugStringConvertible {
    public var debugDescription: String {
        "[" + _items.map { "\($0.key)=\($0.value.debugDescription)" }.joined(separator: ", ") + "]"
    }
}
