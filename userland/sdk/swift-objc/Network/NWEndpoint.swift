// mOS — overlay Swift do Network.framework: endereços IP (IPAddress, IPv4Address, IPv6Address) e NWEndpoint com Host
// e Port. Os endereços são valores Swift puros (parse e formatação aqui); a ida e a volta para nw_endpoint_t usam
// nw_endpoint_create_host/_address/_url/_bonjour_service do libSystem (nwnet.c). Declarações do Network.swiftinterface.
import Darwin
import Foundation

// ---------------------------------------------------------------- IPAddress

public protocol IPAddress: Sendable {
    var rawValue: Data { get }
    init?(_ rawValue: Data, _ interface: NWInterface?)
    init?(_ string: String)
    var interface: NWInterface? { get }
    var isLoopback: Bool { get }
    var isLinkLocal: Bool { get }
    var isMulticast: Bool { get }
}

/// "nome%interface": separa o sufixo de zona (o %en0 de fe80::1%en0)
internal func _nwSplitZone(_ s: String) -> (String, NWInterface?) {
    guard let i = s.firstIndex(of: "%") else { return (s, nil) }
    let zone = String(s[s.index(after: i)...])
    let iface = NWInterface(_name: zone) ?? Int(zone).flatMap { NWInterface(_index: $0) }
    return (String(s[..<i]), iface)
}

internal func _nwParseIPv4(_ s: Substring) -> [UInt8]? {
    let parts = s.split(separator: ".", omittingEmptySubsequences: false)
    guard parts.count == 4 else { return nil }
    var out: [UInt8] = []
    for p in parts {
        guard !p.isEmpty, p.count <= 3, p.allSatisfy({ $0.isASCII && $0.isNumber }), let v = UInt8(p) else { return nil }
        out.append(v)
    }
    return out
}

internal func _nwParseIPv6(_ s: Substring) -> [UInt8]? {
    if s.isEmpty { return nil }
    let halves = s.components(separatedBy: "::")
    guard halves.count <= 2 else { return nil }
    func groups(_ part: String) -> [UInt16]? {
        if part.isEmpty { return [] }
        var out: [UInt16] = []
        let items = part.split(separator: ":", omittingEmptySubsequences: false)
        for (n, it) in items.enumerated() {
            if n == items.count - 1, it.contains("."), let v4 = _nwParseIPv4(it) {
                out.append(UInt16(v4[0]) << 8 | UInt16(v4[1]))
                out.append(UInt16(v4[2]) << 8 | UInt16(v4[3]))
                continue
            }
            guard !it.isEmpty, it.count <= 4, let v = UInt16(it, radix: 16) else { return nil }
            out.append(v)
        }
        return out
    }
    guard let head = groups(halves[0]) else { return nil }
    var all: [UInt16]
    if halves.count == 2 {
        guard let tail = groups(halves[1]), head.count + tail.count <= 7 else { return nil }
        all = head + [UInt16](repeating: 0, count: 8 - head.count - tail.count) + tail
    } else {
        guard head.count == 8 else { return nil }
        all = head
    }
    var bytes: [UInt8] = []
    for g in all { bytes.append(UInt8(g >> 8)); bytes.append(UInt8(g & 0xff)) }
    return bytes
}

/// forma canônica do RFC 5952 (minúsculas, maior sequência de zeros vira ::)
internal func _nwFormatIPv6(_ b: [UInt8]) -> String {
    var g: [UInt16] = []
    for i in 0..<8 { g.append(UInt16(b[2 * i]) << 8 | UInt16(b[2 * i + 1])) }
    var bestStart = -1, bestLen = 0, curStart = -1, curLen = 0
    for i in 0..<8 {
        if g[i] == 0 {
            if curStart < 0 { curStart = i; curLen = 0 }
            curLen += 1
            if curLen > bestLen { bestStart = curStart; bestLen = curLen }
        } else {
            curStart = -1
        }
    }
    if bestLen < 2 { bestStart = -1 }
    // ::ffff:a.b.c.d e ::a.b.c.d mantêm o IPv4 no fim
    let mapped = g[0] == 0 && g[1] == 0 && g[2] == 0 && g[3] == 0 && g[4] == 0 && g[5] == 0xffff
    if mapped { return "::ffff:\(b[12]).\(b[13]).\(b[14]).\(b[15])" }
    var s = ""
    var i = 0
    while i < 8 {
        if i == bestStart {
            s += "::"
            i += bestLen
            continue
        }
        if !s.isEmpty && !s.hasSuffix(":") { s += ":" }
        s += String(g[i], radix: 16)
        i += 1
    }
    return s
}

// ---------------------------------------------------------------- IPv4Address

public struct IPv4Address: IPAddress, Hashable, CustomDebugStringConvertible {
    internal let _bytes: [UInt8]

    internal init(_bytes: [UInt8], interface: NWInterface?) {
        self._bytes = _bytes
        self.interface = interface
    }

    public static let any = IPv4Address(_bytes: [0, 0, 0, 0], interface: nil)
    public static let broadcast = IPv4Address(_bytes: [255, 255, 255, 255], interface: nil)
    public static let loopback = IPv4Address(_bytes: [127, 0, 0, 1], interface: nil)
    public static let allHostsGroup = IPv4Address(_bytes: [224, 0, 0, 1], interface: nil)
    public static let allRoutersGroup = IPv4Address(_bytes: [224, 0, 0, 2], interface: nil)
    public static let allReportsGroup = IPv4Address(_bytes: [224, 0, 0, 22], interface: nil)
    public static let mdnsGroup = IPv4Address(_bytes: [224, 0, 0, 251], interface: nil)

    public var isLoopback: Bool { _bytes[0] == 127 }
    public var isLinkLocal: Bool { _bytes[0] == 169 && _bytes[1] == 254 }
    public var isMulticast: Bool { _bytes[0] >= 224 && _bytes[0] <= 239 }
    public var rawValue: Data { Data(_bytes) }

    public init?(_ rawValue: Data, _ interface: NWInterface? = nil) {
        guard rawValue.count == 4 else { return nil }
        self.init(_bytes: [UInt8](rawValue), interface: interface)
    }

    public init?(_ string: String) {
        let (addr, iface) = _nwSplitZone(string)
        guard let b = _nwParseIPv4(Substring(addr)) else { return nil }
        self.init(_bytes: b, interface: iface)
    }

    public let interface: NWInterface?

    public static func == (lhs: IPv4Address, rhs: IPv4Address) -> Bool {
        lhs._bytes == rhs._bytes && lhs.interface == rhs.interface
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_bytes)
        hasher.combine(interface)
    }
    public var debugDescription: String {
        let s = _bytes.map(String.init).joined(separator: ".")
        if let i = interface { return "\(s)%\(i.name)" }
        return s
    }
}

// ---------------------------------------------------------------- IPv6Address

public struct IPv6Address: IPAddress, Hashable, CustomDebugStringConvertible {
    internal let _bytes: [UInt8]

    internal init(_bytes: [UInt8], interface: NWInterface?) {
        self._bytes = _bytes
        self.interface = interface
    }

    public static let any = IPv6Address(_bytes: [UInt8](repeating: 0, count: 16), interface: nil)
    /// o IPv6 não tem broadcast; o macOS usa ff02::1 (todos os nós do enlace)
    public static let broadcast = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [1], interface: nil)
    public static let loopback = IPv6Address(_bytes: [UInt8](repeating: 0, count: 15) + [1], interface: nil)
    public static let nodeLocalNodes = IPv6Address(_bytes: [0xff, 0x01] + [UInt8](repeating: 0, count: 13) + [1], interface: nil)
    public static let linkLocalNodes = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [1], interface: nil)
    public static let linkLocalRouters = IPv6Address(_bytes: [0xff, 0x02] + [UInt8](repeating: 0, count: 13) + [2], interface: nil)

    /// escopo de multicast (RFC 4291, campo scop)
    public enum Scope: UInt8 {
        case nodeLocal = 1
        case linkLocal = 2
        case siteLocal = 5
        case organizationLocal = 8
        case global = 14
    }

    public var isAny: Bool { _bytes.allSatisfy { $0 == 0 } }
    public var isLoopback: Bool { _bytes[0..<15].allSatisfy { $0 == 0 } && _bytes[15] == 1 }
    public var isIPv4Compatabile: Bool {
        _bytes[0..<12].allSatisfy { $0 == 0 } && !(_bytes[12..<15].allSatisfy { $0 == 0 } && _bytes[15] <= 1)
    }
    public var isIPv4Mapped: Bool { _bytes[0..<10].allSatisfy { $0 == 0 } && _bytes[10] == 0xff && _bytes[11] == 0xff }
    public var asIPv4: IPv4Address? {
        guard isIPv4Mapped || isIPv4Compatabile else { return nil }
        return IPv4Address(_bytes: Array(_bytes[12..<16]), interface: interface)
    }
    public var is6to4: Bool { _bytes[0] == 0x20 && _bytes[1] == 0x02 }
    public var isLinkLocal: Bool { _bytes[0] == 0xfe && (_bytes[1] & 0xc0) == 0x80 }
    public var isMulticast: Bool { _bytes[0] == 0xff }
    public var multicastScope: IPv6Address.Scope? {
        guard isMulticast else { return nil }
        return Scope(rawValue: _bytes[1] & 0x0f)
    }
    public var isUniqueLocal: Bool { [0xfc, 0xfd].contains(self.rawValue[0]) }

    public init?(_ rawValue: Data, _ interface: NWInterface? = nil) {
        guard rawValue.count == 16 else { return nil }
        self.init(_bytes: [UInt8](rawValue), interface: interface)
    }

    public init?(_ string: String) {
        var s = string
        if s.hasPrefix("[") && s.hasSuffix("]") { s = String(s.dropFirst().dropLast()) }
        let (addr, iface) = _nwSplitZone(s)
        guard let b = _nwParseIPv6(Substring(addr)) else { return nil }
        self.init(_bytes: b, interface: iface)
    }

    public let interface: NWInterface?
    public var rawValue: Data { Data(_bytes) }

    public static func == (lhs: IPv6Address, rhs: IPv6Address) -> Bool {
        lhs._bytes == rhs._bytes && lhs.interface == rhs.interface
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_bytes)
        hasher.combine(interface)
    }
    public var debugDescription: String {
        let s = _nwFormatIPv6(_bytes)
        if let i = interface { return "\(s)%\(i.name)" }
        return s
    }
}

extension IPv6Address.Scope: Equatable {}
extension IPv6Address.Scope: Hashable {}
extension IPv6Address.Scope: RawRepresentable {}

// ---------------------------------------------------------------- NWEndpoint

public enum NWEndpoint: Hashable, CustomDebugStringConvertible, Sendable {
    case hostPort(host: NWEndpoint.Host, port: NWEndpoint.Port)
    case service(name: String, type: String, domain: String, interface: NWInterface?)
    case unix(path: String)
    case url(_: URL)
    case opaque(_: nw_endpoint_t)

    public enum Host: Hashable, CustomDebugStringConvertible, ExpressibleByStringLiteral, Sendable {
        public typealias StringLiteralType = String

        case name(String, NWInterface?)
        case ipv4(IPv4Address)
        case ipv6(IPv6Address)

        public init(stringLiteral: NWEndpoint.Host.StringLiteralType) { self.init(stringLiteral) }

        /// literal IPv4/IPv6 (com %interface) vira endereço; o resto é nome
        public init(_ string: String) {
            if let v4 = IPv4Address(string) {
                self = .ipv4(v4)
            } else if let v6 = IPv6Address(string) {
                self = .ipv6(v6)
            } else {
                let (n, iface) = _nwSplitZone(string)
                self = .name(n, iface)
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
            case .name(let n, let i): return i.map { "\(n)%\($0.name)" } ?? n
            case .ipv4(let a): return a.debugDescription
            case .ipv6(let a): return a.debugDescription
            }
        }

        public static func == (a: NWEndpoint.Host, b: NWEndpoint.Host) -> Bool {
            switch (a, b) {
            case (.name(let x, let xi), .name(let y, let yi)): return x == y && xi == yi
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

        /// a string que vai para nw_endpoint_create_host
        internal var _cString: String {
            switch self {
            case .name(let n, let i): return i.map { "\(n)%\($0.name)" } ?? n
            case .ipv4(let a): return a.debugDescription
            case .ipv6(let a): return a.debugDescription
            }
        }
    }

    public struct Port: Hashable, CustomDebugStringConvertible, ExpressibleByIntegerLiteral, RawRepresentable, Sendable {
        public typealias IntegerLiteralType = UInt16

        internal let _value: UInt16

        public static let any = NWEndpoint.Port(integerLiteral: 0)
        public static let ssh = NWEndpoint.Port(integerLiteral: 22)
        public static let smtp = NWEndpoint.Port(integerLiteral: 25)
        public static let http = NWEndpoint.Port(integerLiteral: 80)
        public static let pop = NWEndpoint.Port(integerLiteral: 110)
        public static let imap = NWEndpoint.Port(integerLiteral: 143)
        public static let https = NWEndpoint.Port(integerLiteral: 443)
        public static let imaps = NWEndpoint.Port(integerLiteral: 993)
        public static let socks = NWEndpoint.Port(integerLiteral: 1080)

        public var rawValue: UInt16 { _value }

        /// número ou nome de serviço. O getservbyname do libSystem não tem /etc/services, então os nomes vêm da
        /// tabela da IANA abaixo (os serviços que o /etc/services do macOS também lista)
        public init?(_ service: String) {
            if let n = UInt16(service) {
                _value = n
                return
            }
            let names: [String: UInt16] = [
                "ftp-data": 20, "ftp": 21, "ssh": 22, "telnet": 23, "smtp": 25, "domain": 53, "http": 80, "www": 80,
                "kerberos": 88, "pop3": 110, "pop": 110, "sunrpc": 111, "nntp": 119, "ntp": 123, "imap": 143,
                "imap2": 143, "snmp": 161, "ldap": 389, "https": 443, "microsoft-ds": 445, "submission": 587,
                "ipp": 631, "ldaps": 636, "rsync": 873, "imaps": 993, "pop3s": 995, "socks": 1080, "mysql": 3306,
                "rdp": 3389, "postgresql": 5432, "vnc": 5900, "http-alt": 8080,
            ]
            guard let v = names[service.lowercased()] else { return nil }
            _value = v
        }

        public init(integerLiteral value: NWEndpoint.Port.IntegerLiteralType) { _value = value }
        public init?(rawValue: UInt16) { _value = rawValue }

        public var debugDescription: String { String(_value) }

        public typealias RawValue = UInt16
    }

    public var interface: NWInterface? {
        switch self {
        case .hostPort(let h, _): return h.interface
        case .service(_, _, _, let i): return i
        default: return nil
        }
    }

    public var txtRecord: NWTXTRecord? {
        guard let e = _nw, let t = nw_endpoint_copy_txt_record(e) else { return nil }
        return NWTXTRecord(_nw: t)
    }

    /// mesmo host (ou endereço) com outra porta; só faz sentido para host:porta
    public init?(copying endpoint: NWEndpoint, newPort: NWEndpoint.Port) {
        switch endpoint {
        case .hostPort(let h, _):
            self = .hostPort(host: h, port: newPort)
        case .opaque(let o):
            let e = NWEndpoint(_nw: o)
            if case .hostPort(let h, _) = e { self = .hostPort(host: h, port: newPort) } else { return nil }
        default:
            return nil
        }
    }

    public static func == (lhs: NWEndpoint, rhs: NWEndpoint) -> Bool {
        switch (lhs, rhs) {
        case (.hostPort(let h1, let p1), .hostPort(let h2, let p2)):
            return h1 == h2 && p1 == p2
        case (.service(let n1, let t1, let d1, let i1), .service(let n2, let t2, let d2, let i2)):
            return n1 == n2 && t1 == t2 && d1 == d2 && i1 == i2
        case (.unix(let a), .unix(let b)):
            return a == b
        case (.url(let a), .url(let b)):
            return a == b
        case (.opaque(let a), .opaque(let b)):
            return a === b || a.isEqual(b)
        default:
            return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .hostPort(let h, let p): hasher.combine(0); hasher.combine(h); hasher.combine(p)
        case .service(let n, let t, let d, let i): hasher.combine(1); hasher.combine(n); hasher.combine(t); hasher.combine(d); hasher.combine(i)
        case .unix(let p): hasher.combine(2); hasher.combine(p)
        case .url(let u): hasher.combine(3); hasher.combine(u)
        case .opaque(let o): hasher.combine(4); hasher.combine(o.hash)
        }
    }

    public var debugDescription: String {
        switch self {
        case .hostPort(let h, let p):
            if case .ipv6 = h { return "[\(h.debugDescription)]:\(p.debugDescription)" }
            return "\(h.debugDescription):\(p.debugDescription)"
        case .service(let n, let t, let d, _):
            return "\(n).\(t)\(d)"
        case .unix(let p):
            return p
        case .url(let u):
            return u.absoluteString
        case .opaque(let o):
            return NWEndpoint(_nw: o).debugDescription
        }
    }
}

extension NWEndpoint {
    /// nw_endpoint_t -> NWEndpoint (nw_endpoint_type_t: 1 endereço, 2 host, 3 Bonjour, 4 URL)
    internal init(_nw e: nw_endpoint_t) {
        switch nw_endpoint_get_type(e) {
        case 1:
            if let sa = nw_endpoint_get_address(e), let ep = NWEndpoint._fromSockaddr(sa) {
                self = ep
            } else {
                self = .opaque(e)
            }
        case 2:
            let h = _nwString(nw_endpoint_get_hostname(e)) ?? ""
            self = .hostPort(host: NWEndpoint.Host(h), port: NWEndpoint.Port(integerLiteral: nw_endpoint_get_port(e)))
        case 3:
            self = .service(name: _nwString(nw_endpoint_get_bonjour_service_name(e)) ?? "",
                            type: _nwString(nw_endpoint_get_bonjour_service_type(e)) ?? "",
                            domain: _nwString(nw_endpoint_get_bonjour_service_domain(e)) ?? "local.", interface: nil)
        case 4:
            if let s = _nwString(nw_endpoint_get_url(e)), let u = URL(string: s) { self = .url(u) } else { self = .opaque(e) }
        default:
            self = .opaque(e)
        }
    }

    /// sockaddr BSD (sa_len, sa_family, ...): AF_INET 2 e AF_INET6 30
    internal static func _fromSockaddr(_ sa: UnsafePointer<UInt8>) -> NWEndpoint? {
        let family = sa[1]
        let port = UInt16(sa[2]) << 8 | UInt16(sa[3])
        if family == 2 {
            let a = IPv4Address(_bytes: [sa[4], sa[5], sa[6], sa[7]], interface: nil)
            return .hostPort(host: .ipv4(a), port: NWEndpoint.Port(integerLiteral: port))
        }
        if family == 30 {
            var b: [UInt8] = []
            for i in 8..<24 { b.append(sa[i]) }
            let scope = Int(UInt32(sa[24]) | UInt32(sa[25]) << 8 | UInt32(sa[26]) << 16 | UInt32(sa[27]) << 24)
            let a = IPv6Address(_bytes: b, interface: scope != 0 ? NWInterface(_index: scope) : nil)
            return .hostPort(host: .ipv6(a), port: NWEndpoint.Port(integerLiteral: port))
        }
        return nil
    }

    /// NWEndpoint -> nw_endpoint_t (+1). Caminho unix não existe no libSystem (nw_endpoint_create_address só aceita
    /// AF_INET/AF_INET6): devolve nil, e quem chama trata (a conexão falha com EAFNOSUPPORT)
    internal var _nw: nw_endpoint_t? {
        switch self {
        case .hostPort(let h, let p):
            switch h {
            case .name:
                return nw_endpoint_create_host(h._cString, String(p.rawValue))
            case .ipv4(let a):
                var sa = [UInt8](repeating: 0, count: 16)
                sa[0] = 16; sa[1] = 2
                sa[2] = UInt8(p.rawValue >> 8); sa[3] = UInt8(p.rawValue & 0xff)
                for i in 0..<4 { sa[4 + i] = a._bytes[i] }
                return sa.withUnsafeBytes { nw_endpoint_create_address($0.baseAddress!) }
            case .ipv6(let a):
                var sa = [UInt8](repeating: 0, count: 28)
                sa[0] = 28; sa[1] = 30
                sa[2] = UInt8(p.rawValue >> 8); sa[3] = UInt8(p.rawValue & 0xff)
                for i in 0..<16 { sa[8 + i] = a._bytes[i] }
                let scope = UInt32(truncatingIfNeeded: a.interface?.index ?? 0)
                sa[24] = UInt8(scope & 0xff); sa[25] = UInt8((scope >> 8) & 0xff)
                sa[26] = UInt8((scope >> 16) & 0xff); sa[27] = UInt8(scope >> 24)
                return sa.withUnsafeBytes { nw_endpoint_create_address($0.baseAddress!) }
            }
        case .service(let n, let t, let d, _):
            return nw_endpoint_create_bonjour_service(n, t, d)
        case .unix:
            return nil
        case .url(let u):
            return nw_endpoint_create_url(u.absoluteString)
        case .opaque(let o):
            return o
        }
    }

    /// para as APIs C que exigem um endpoint: o caminho unix vira um host com o próprio caminho, que não resolve
    internal var _nwRequired: nw_endpoint_t {
        if let e = _nw { return e }
        if case .unix(let p) = self, let e = nw_endpoint_create_host(p, "0") { return e }
        return nw_endpoint_create_host("0.0.0.0", "0")!
    }
}
