// mOS — overlay Swift do Network.framework: a base comum dos outros arquivos desta pasta. NWError, as classes base
// NWProtocol/NWProtocolDefinition/NWProtocolOptions/NWProtocolMetadata e as conversões entre os tipos Swift e os objetos
// nw_* do libSystem (include/Network_mos.h). As declarações públicas são as do Network.swiftinterface do SDK, para os
// nomes mangled saírem iguais; os corpos são do mOS.
// O overlay da Apple importa o Foundation (Data, URL); por isso este módulo é compilado depois do Foundation Swift.
@_exported import Network
import Darwin
import Dispatch
import Foundation

// ---------------------------------------------------------------- conversões internas

@inline(__always)
internal func _nwString(_ p: UnsafePointer<CChar>?) -> String? {
    guard let p else { return nil }
    return String(cString: p)
}

/// Data -> dispatch_data_t (cópia dos bytes; o DispatchData do overlay Dispatch faz a ponte com __DispatchData)
internal func _nwDispatchData(_ d: Data) -> __DispatchData {
    d.withUnsafeBytes { (b: UnsafeRawBufferPointer) -> __DispatchData in
        DispatchData(bytes: b)._bridgeToObjectiveC()
    }
}

internal func _nwDispatchData(_ d: DispatchData) -> __DispatchData { d._bridgeToObjectiveC() }

internal func _nwDispatchDataValue(_ d: __DispatchData?) -> DispatchData? {
    guard let d else { return nil }
    return DispatchData._unconditionallyBridgeFromObjectiveC(d)
}

/// dispatch_data_t -> Data (cópia)
internal func _nwData(_ d: __DispatchData?) -> Data? {
    guard let dd = _nwDispatchDataValue(d) else { return nil }
    return Data(dd)
}

/// trava simples para o estado dos objetos (os handlers do C rodam na fila do app, as leituras em qualquer fio)
internal final class _NWLock: @unchecked Sendable {
    private let q = DispatchQueue(label: "mos.network.state")
    internal init() {}
    @inline(__always) internal func sync<T>(_ body: () throws -> T) rethrows -> T { try q.sync(execute: body) }
}

// ---------------------------------------------------------------- NWError

public enum NWError: Error, CustomDebugStringConvertible, Equatable {
    case posix(POSIXErrorCode)
    case dns(Int32)
    case tls(Int32)
    case wifiAware(Int32)

    public var debugDescription: String {
        switch self {
        case .posix(let c):
            let s = String(cString: strerror(c.rawValue))
            return "POSIXErrorCode(rawValue: \(c.rawValue)): \(s)"
        case .dns(let c):
            return "DNSServiceErrorType(rawValue: \(c))"
        case .tls(let c):
            return "OSStatus(rawValue: \(c))"
        case .wifiAware(let c):
            return "WiFiAwareError(rawValue: \(c))"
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
}

extension NWError {
    /// nw_error_t -> NWError (nw_error_domain_t: 1 POSIX, 2 DNS, 3 TLS, 4 Wi-Fi Aware)
    internal init(_nw e: nw_error_t) {
        let code = Int32(nw_error_get_error_code(e))
        switch nw_error_get_error_domain(e) {
        case 2: self = .dns(code)
        case 3: self = .tls(code)
        case 4: self = .wifiAware(code)
        default: self = .posix(POSIXErrorCode(rawValue: code) ?? .EIO)
        }
    }

    internal static func _from(_ e: nw_error_t?) -> NWError? { e.map { NWError(_nw: $0) } }
}

extension NWError: CustomNSError {
    public var errorCode: Int {
        switch self {
        case .posix(let c): return Int(c.rawValue)
        case .dns(let c), .tls(let c), .wifiAware(let c): return Int(c)
        }
    }

    public var errorUserInfo: [String: Any] {
        // a chave como String: no Foundation do mOS NSLocalizedDescriptionKey chega como NSString
        ["NSLocalizedDescription": debugDescription]
    }

    /// os valores de kNWErrorDomainPOSIX/DNS/TLS/WiFiAware do macOS
    public var _domain: String {
        switch self {
        case .posix: return "NSPOSIXErrorDomain"
        case .dns: return "kNWErrorDomainDNS"
        case .tls: return "NSOSStatusErrorDomain"
        case .wifiAware: return "kNWErrorDomainWiFiAware"
        }
    }
}

// ---------------------------------------------------------------- classes base de protocolo

@_objcRuntimeName(_TtC7Network21_NWProtocolDefinition)
public class NWProtocolDefinition: Equatable, CustomDebugStringConvertible, @unchecked Sendable {
    internal let _nw: nw_protocol_definition_t?

    internal init(_nw: nw_protocol_definition_t?, name: String) {
        self._nw = _nw
        self.name = name
    }

    public static func == (lhs: NWProtocolDefinition, rhs: NWProtocolDefinition) -> Bool {
        if lhs === rhs { return true }
        if let a = lhs._nw, let b = rhs._nw { return nw_protocol_definition_is_equal(a, b) }
        return lhs.name == rhs.name && type(of: lhs) == type(of: rhs)
    }

    final public let name: String

    public var debugDescription: String { name }

    /// definição Swift de um nw_protocol_definition_t (as do libSystem são únicas por protocolo)
    internal static func _wrap(_ d: nw_protocol_definition_t) -> NWProtocolDefinition {
        for k in [NWProtocolTCP.definition, NWProtocolUDP.definition, NWProtocolTLS.definition, NWProtocolIP.definition,
                  NWProtocolWebSocket.definition, NWProtocolQUIC.definition] {
            if let n = k._nw, nw_protocol_definition_is_equal(n, d) { return k }
        }
        return NWProtocolDefinition(_nw: d, name: "\(d)")
    }
}

@_objcRuntimeName(_TtC7Network18_NWProtocolOptions)
public class NWProtocolOptions: @unchecked Sendable {
    /// nil só nas opções de um framer cuja definição o libSystem não criou
    internal let _nw: nw_protocol_options_t?

    internal init(_nw: nw_protocol_options_t?) { self._nw = _nw }

    /// opções Swift do tipo certo para um nw_protocol_options_t que veio do C
    internal static func _wrap(_ o: nw_protocol_options_t) -> NWProtocolOptions {
        if nw_protocol_options_is_tcp(o) { return NWProtocolTCP.Options(_nw: o) }
        if nw_protocol_options_is_udp(o) { return NWProtocolUDP.Options(_nw: o) }
        if nw_protocol_options_is_tls(o) { return NWProtocolTLS.Options(_nw: o) }
        if nw_protocol_options_is_ws(o) { return NWProtocolWebSocket.Options(_nw: o) }
        if nw_protocol_options_is_quic(o) { return NWProtocolQUIC.Options(_nw: o) }
        if let d = nw_protocol_options_copy_definition(o), let ip = NWProtocolIP.definition._nw,
           nw_protocol_definition_is_equal(d, ip) {
            return NWProtocolIP.Options(_nw: o)
        }
        return NWProtocolOptions(_nw: o)
    }
}

@_objcRuntimeName(_TtC7Network19_NWProtocolMetadata)
public class NWProtocolMetadata: @unchecked Sendable {
    /// nil só nas mensagens de um framer cuja definição o libSystem não criou
    internal let _nw: nw_protocol_metadata_t?

    internal init(_nw: nw_protocol_metadata_t?) { self._nw = _nw }

    internal static func _wrap(_ m: nw_protocol_metadata_t) -> NWProtocolMetadata {
        if nw_protocol_metadata_is_tcp(m) { return NWProtocolTCP.Metadata(_nw: m) }
        if nw_protocol_metadata_is_udp(m) { return NWProtocolUDP.Metadata(_nw: m) }
        if nw_protocol_metadata_is_tls(m) { return NWProtocolTLS.Metadata(_nw: m) }
        if nw_protocol_metadata_is_ws(m) { return NWProtocolWebSocket.Metadata(_nw: m) }
        if nw_protocol_metadata_is_ip(m) { return NWProtocolIP.Metadata(_nw: m) }
        if nw_protocol_metadata_is_quic(m) { return NWProtocolQUIC.Metadata(_nw: m) }
        if nw_protocol_metadata_is_framer_message(m) { return NWProtocolFramer.Message(_nw: m) }
        return NWProtocolMetadata(_nw: m)
    }
}

@_objcRuntimeName(_TtC7Network11_NWProtocol)
public class NWProtocol: @unchecked Sendable {
    internal init() {}
}
