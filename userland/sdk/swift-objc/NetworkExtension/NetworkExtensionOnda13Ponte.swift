// mOS — overlay Swift do NetworkExtension, onda 13: a ponte com o Network.framework (as extensões das classes ObjC que
// trocam nw_endpoint_t/nw_interface_t/nw_parameters_t por NWEndpoint/NWInterface/NWParameters), o veredicto async do
// NEURLFilter, as notificações do filtro de URL e o protocolo NEAppProxyUDPFlowHandling, com as declarações do
// NetworkExtension.swiftinterface do SDK. As classes ObjC são as do libSystem (classes_corpus.c, netext_onda5.c,
// networkextension_onda13.c). O mOS não tem o nesessionmanager: o sistema nunca entrega um fluxo, um pacote nem um
// comando de hotspot a um provedor, então os fluxos que existirem são os criados à mão, que nunca foram abertos.
import Darwin
import Foundation
import Network

// ---------------------------------------------------------------- nw_* <-> tipos Swift do Network

/// nw_endpoint_t -> NWEndpoint (nw_endpoint_type_t: 1 endereço, 2 host, 3 Bonjour, 4 URL; o resto fica opaco)
internal func _neEndpoint(_ e: nw_endpoint_t) -> NWEndpoint {
    switch nw_endpoint_get_type(e) {
    case 1:
        guard let sa = nw_endpoint_get_address(e) else { return .opaque(e) }
        let porta = NWEndpoint.Port(rawValue: UInt16(sa[2]) << 8 | UInt16(sa[3])) ?? .any
        if sa[1] == 2, let a = IPv4Address(Data([sa[4], sa[5], sa[6], sa[7]])) {
            return .hostPort(host: .ipv4(a), port: porta)
        }
        if sa[1] == 30 {
            let bytes = Data((8..<24).map { sa[$0] })
            let escopo = Int(UInt32(sa[24]) | UInt32(sa[25]) << 8 | UInt32(sa[26]) << 16 | UInt32(sa[27]) << 24)
            if let a = IPv6Address(bytes, escopo != 0 ? _neInterface(indice: escopo) : nil) {
                return .hostPort(host: .ipv6(a), port: porta)
            }
        }
        return .opaque(e)
    case 2:
        let nome = nw_endpoint_get_hostname(e).map { String(cString: $0) } ?? ""
        return .hostPort(host: NWEndpoint.Host(nome), port: NWEndpoint.Port(rawValue: nw_endpoint_get_port(e)) ?? .any)
    case 3:
        return .service(name: nw_endpoint_get_bonjour_service_name(e).map { String(cString: $0) } ?? "",
                        type: nw_endpoint_get_bonjour_service_type(e).map { String(cString: $0) } ?? "",
                        domain: nw_endpoint_get_bonjour_service_domain(e).map { String(cString: $0) } ?? "local.",
                        interface: nil)
    case 4:
        if let s = nw_endpoint_get_url(e).map({ String(cString: $0) }), let u = URL(string: s) { return .url(u) }
        return .opaque(e)
    default:
        return .opaque(e)
    }
}

/// sockaddr BSD de um endereço IP com a porta (sa_len, sa_family, porta em ordem de rede, endereço)
private func _neSockaddr(_ endereco: Data, porta: UInt16, escopo: UInt32) -> nw_endpoint_t? {
    var sa: [UInt8]
    if endereco.count == 4 {
        sa = [UInt8](repeating: 0, count: 16)
        sa[0] = 16; sa[1] = 2
        for (i, b) in endereco.enumerated() { sa[4 + i] = b }
    } else {
        sa = [UInt8](repeating: 0, count: 28)
        sa[0] = 28; sa[1] = 30
        for (i, b) in endereco.enumerated() { sa[8 + i] = b }
        sa[24] = UInt8(escopo & 0xff); sa[25] = UInt8((escopo >> 8) & 0xff)
        sa[26] = UInt8((escopo >> 16) & 0xff); sa[27] = UInt8(escopo >> 24)
    }
    sa[2] = UInt8(porta >> 8); sa[3] = UInt8(porta & 0xff)
    return sa.withUnsafeBytes { nw_endpoint_create_address($0.baseAddress!) }
}

/// NWEndpoint -> nw_endpoint_t. Caminho unix não tem forma nw_endpoint_t no libSystem: nil
internal func _neNW(_ e: NWEndpoint) -> nw_endpoint_t? {
    switch e {
    case .hostPort(let h, let p):
        switch h {
        case .name(let n, _): return nw_endpoint_create_host(n, String(p.rawValue))
        case .ipv4(let a): return _neSockaddr(a.rawValue, porta: p.rawValue, escopo: 0)
        case .ipv6(let a):
            return _neSockaddr(a.rawValue, porta: p.rawValue, escopo: UInt32(truncatingIfNeeded: a.interface?.index ?? 0))
        }
    case .service(let n, let t, let d, _): return nw_endpoint_create_bonjour_service(n, t, d)
    case .unix: return nil
    case .url(let u): return nw_endpoint_create_url(u.absoluteString)
    case .opaque(let o): return o
    @unknown default: return nil
    }
}

/// para os métodos ObjC que exigem um endpoint: o caminho unix vira um host com o próprio caminho, que não casa com
/// nenhum tráfego IP (o mesmo do overlay Network)
internal func _neNWExigido(_ e: NWEndpoint) -> nw_endpoint_t {
    if let o = _neNW(e) { return o }
    if case .unix(let p) = e, let o = nw_endpoint_create_host(p, "0") { return o }
    return nw_endpoint_create_host("0.0.0.0", "0")!
}

/// a interface pelo nome BSD ou pelo índice, pelo parse de zona do IPv6Address do overlay Network (if_nametoindex /
/// if_indextoname do libSystem); a NWInterface não tem init público, nem na Apple
internal func _neInterface(nome: String) -> NWInterface? { IPv6Address("::%\(nome)")?.interface }
internal func _neInterface(indice: Int) -> NWInterface? { IPv6Address("::%\(indice)")?.interface }

/// nw_interface_t -> NWInterface: pelo nome, pelo índice, e por último a de loopback (lo0 sempre existe no mOS)
internal func _neInterface(_ i: nw_interface_t) -> NWInterface {
    if let n = nw_interface_get_name(i).map({ String(cString: $0) }), let r = _neInterface(nome: n) { return r }
    if let r = _neInterface(indice: Int(nw_interface_get_index(i))) { return r }
    return _neInterface(nome: "lo0")!
}

/// o objeto do libSystem guardado num valor do overlay Network (o campo `_nw` interno de NWInterface/NWParameters)
private func _neCampoNW(_ v: Any) -> AnyObject? {
    for filho in Mirror(reflecting: v).children where filho.label == "_nw" {
        let m = Mirror(reflecting: filho.value)
        if m.displayStyle == .optional { return m.children.first.map { $0.value as AnyObject } }
        return filho.value as AnyObject
    }
    return nil
}
internal func _neNW(_ i: NWInterface) -> nw_interface_t? { _neCampoNW(i) as? nw_interface_t }
internal func _neNW(_ p: NWParameters) -> nw_parameters_t? { _neCampoNW(p) as? nw_parameters_t }

/// NSArray <-> [T] (neste módulo o importador não faz a ponte das coleções)
internal func _neArray<T>(_ a: NSArray?, as: T.Type = T.self) -> [T] {
    guard let a else { return [] }
    var r: [T] = []
    r.reserveCapacity(a.count)
    for i in 0..<a.count { if let v = a.object(at: i) as? T { r.append(v) } }
    return r
}
internal func _neNSArray(_ itens: [AnyObject]) -> NSArray {
    itens.withUnsafeBufferPointer { b in
        NSArray(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}

/// trava (pthread): o NSLock não está no módulo clang Foundation do mOS
internal final class _NETrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<T>(_ f: () throws -> T) rethrows -> T { pthread_mutex_lock(m); defer { pthread_mutex_unlock(m) }; return try f() }
}

/// as preferências do app (NSUserDefaults do libSystem), em JSON
internal enum _NEPreferencias {
    static func ler<T: Decodable>(_ chave: String, _ tipo: T.Type) -> T? {
        guard let d = NSUserDefaults.standard.data(forKey: chave as NSString) else { return nil }
        return try? JSONDecoder().decode(T.self, from: d as Data)
    }
    static func dados(_ chave: String) -> Data? {
        NSUserDefaults.standard.data(forKey: chave as NSString).map { $0 as Data }
    }
    static func gravar<T: Encodable>(_ chave: String, _ valor: T?) {
        let u = NSUserDefaults.standard
        if let valor, let d = try? JSONEncoder().encode(valor) {
            u.setObject(d as NSData, forKey: chave as NSString)
        } else {
            u.removeObject(forKey: chave as NSString)
        }
        _ = u.synchronize()
    }
}

/// caixa para guardar um valor Swift como objeto associado de uma instância ObjC
internal final class _NECaixa<T> {
    let valor: T
    init(_ v: T) { valor = v }
}

// ---------------------------------------------------------------- NEURLFilter

extension NEURLFilter {
    /// o veredicto do filtro de URL do sistema; o libSystem responde sem filtro configurado (Allow)
    public class func verdict(for url: URL) async -> NEURLFilter.Verdict {
        await withCheckedContinuation { (c: CheckedContinuation<NEURLFilter.Verdict, Never>) in
            NEURLFilter.__verdict(for: url as NSURL) { c.resume(returning: $0) }
        }
    }
}

// `static let` no SDK; aqui computada: numa extensão, só a computada emite o descritor de propriedade (vpZMV), e o
// getter (vgZ) é o mesmo nos dois casos
extension NSNotificationName {
    public static var NEURLFilterConfigurationDidChange: NSNotificationName {
        NSNotificationName(rawValue: "NEURLFilterConfigurationDidChange" as NSString)
    }
    public static var NEURLFilterStatusDidChange: NSNotificationName {
        NSNotificationName(rawValue: "NEURLFilterStatusDidChange" as NSString)
    }
}

// ---------------------------------------------------------------- NENetworkRule

extension NENetworkRule {
    convenience public init(destinationNetworkEndpoint networkEndpoint: NWEndpoint, prefix destinationPrefix: Int,
                            protocol: NENetworkRule.`Protocol`) {
        self.init(__destinationNetworkEndpoint: _neNWExigido(networkEndpoint), prefix: max(destinationPrefix, 0),
                  protocol: `protocol`)
    }

    convenience public init(destinationHostEndpoint hostEndpoint: NWEndpoint, protocol: NENetworkRule.`Protocol`) {
        self.init(__destinationHostEndpoint: _neNWExigido(hostEndpoint), protocol: `protocol`)
    }

    convenience public init(remoteNetworkEndpoint: NWEndpoint?, remotePrefix: Int, localNetworkEndpoint: NWEndpoint?,
                            localPrefix: Int, protocol: NENetworkRule.`Protocol`, direction: NETrafficDirection) {
        self.init(__remoteNetworkEndpoint: remoteNetworkEndpoint.map(_neNWExigido), remotePrefix: max(remotePrefix, 0),
                  localNetworkEndpoint: localNetworkEndpoint.map(_neNWExigido), localPrefix: max(localPrefix, 0),
                  protocol: `protocol`, direction: direction)
    }

    // os pontos de entrada "fc" (inicializadores) dos três init de conveniência: o compilador não os emite numa
    // extensão, e o .tbd do SDK os exporta; cada um faz o objeto pelo init de conveniência (o modelo do HealthKit)
    @nonobjc @_silgen_name("$sSo13NENetworkRuleC16NetworkExtensionE011destinationC8Endpoint6prefix8protocolAB0C010NWEndpointO_SiSo0aB8ProtocolVtcfc")
    public __consuming func __mosInicializar(destinationNetworkEndpoint e: NWEndpoint, prefix p: Int,
                                             protocol pr: NENetworkRule.`Protocol`) -> NENetworkRule {
        NENetworkRule(destinationNetworkEndpoint: e, prefix: p, protocol: pr)
    }
    @nonobjc @_silgen_name("$sSo13NENetworkRuleC16NetworkExtensionE23destinationHostEndpoint8protocolAB0C010NWEndpointO_So0aB8ProtocolVtcfc")
    public __consuming func __mosInicializar(destinationHostEndpoint e: NWEndpoint, protocol pr: NENetworkRule.`Protocol`) -> NENetworkRule {
        NENetworkRule(destinationHostEndpoint: e, protocol: pr)
    }
    @nonobjc @_silgen_name("$sSo13NENetworkRuleC16NetworkExtensionE06remoteC8Endpoint0E6Prefix05localcF00hG08protocol9directionAB0C010NWEndpointOSg_SiAMSiSo0aB8ProtocolVSo18NETrafficDirectionVtcfc")
    public __consuming func __mosInicializar(remoteNetworkEndpoint r: NWEndpoint?, remotePrefix rp: Int, localNetworkEndpoint l: NWEndpoint?,
                                             localPrefix lp: Int, protocol pr: NENetworkRule.`Protocol`,
                                             direction d: NETrafficDirection) -> NENetworkRule {
        NENetworkRule(remoteNetworkEndpoint: r, remotePrefix: rp, localNetworkEndpoint: l, localPrefix: lp, protocol: pr, direction: d)
    }

    public var matchRemoteHostOrNetworkEndpoint: NWEndpoint? { __matchRemoteHostOrNetworkEndpoint.map(_neEndpoint) }
    public var matchLocalNetworkEndpoint: NWEndpoint? { __matchLocalNetworkEndpoint.map(_neEndpoint) }
}

// ---------------------------------------------------------------- helper de hotspot e túnel

extension NEHotspotHelperCommand {
    /// a interface do comando; um comando que o sistema não entregou não tem interface: a de loopback
    public var interface: NWInterface {
        if let i = __interface { return _neInterface(i) }
        return _neInterface(nome: "lo0")!
    }
}

extension NEPacketTunnelProvider {
    /// a interface utun do túnel; nil enquanto o túnel não subiu (no mOS nenhum túnel sobe)
    public var virtualInterface: NWInterface? { __virtualInterface.map(_neInterface) }
}

// ---------------------------------------------------------------- filtro de pacotes

private var _neChaveHandler: UInt8 = 0

extension NEFilterPacketProvider {
    public var handler: ((NEFilterPacketContext, NWInterface, NETrafficDirection, UnsafeRawBufferPointer) -> NEFilterPacketProvider.Verdict)? {
        get {
            typealias F = (NEFilterPacketContext, NWInterface, NETrafficDirection, UnsafeRawBufferPointer) -> NEFilterPacketProvider.Verdict
            if let c = objc_getAssociatedObject(self, &_neChaveHandler) as? _NECaixa<F> { return c.valor }
            guard let bloco = __packetHandler else { return nil }
            // gravado pelo ObjC: o bloco recebe a interface do libSystem; uma NWInterface feita só do nome não tem
            // forma nw_interface_t, e o pacote passa (o veredicto de um pacote que nenhum filtro julgou)
            return { ctx, iface, dir, buf in
                guard let i = _neNW(iface), let base = buf.baseAddress else { return .allow }
                return bloco(ctx, i, dir, base, buf.count)
            }
        }
        set {
            guard let f = newValue else {
                objc_setAssociatedObject(self, &_neChaveHandler, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
                __packetHandler = nil
                return
            }
            objc_setAssociatedObject(self, &_neChaveHandler, _NECaixa(f), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
            __packetHandler = { ctx, iface, dir, bytes, len in
                f(ctx, _neInterface(iface), dir, UnsafeRawBufferPointer(start: bytes, count: len))
            }
        }
    }
}

// ---------------------------------------------------------------- fluxos

extension NEAppProxyTCPFlow {
    /// o destino do fluxo; num fluxo que o sistema não entregou, o endereço não especificado (0.0.0.0:0)
    public var remoteFlowEndpoint: NWEndpoint {
        if let e = __remoteFlowEndpoint { return _neEndpoint(e) }
        return .hostPort(host: .ipv4(.any), port: .any)
    }
}

extension NEFilterSocketFlow {
    public var remoteFlowEndpoint: NWEndpoint? { __remoteFlowEndpoint.map(_neEndpoint) }
    public var localFlowEndpoint: NWEndpoint? { __localFlowEndpoint.map(_neEndpoint) }
}

extension NEAppProxyUDPFlow {
    public func readDatagrams(completionHandler: @escaping ([(Data, NWEndpoint)]?, (any Error)?) -> Void) {
        __readDatagramsAndFlowEndpoints { datagramas, origens, erro in
            guard let datagramas, let origens else { completionHandler(nil, erro); return }
            let d = _neArray(datagramas, as: NSData.self), o = _neArray(origens, as: nw_endpoint_t.self)
            completionHandler(zip(d, o).map { ($0.0 as Data, _neEndpoint($0.1)) }, erro)
        }
    }

    public func readDatagrams() async -> ([(Data, NWEndpoint)]?, (any Error)?) {
        await withCheckedContinuation { (c: CheckedContinuation<([(Data, NWEndpoint)]?, (any Error)?), Never>) in
            readDatagrams { d, e in c.resume(returning: (d, e)) }
        }
    }

    public func writeDatagrams(_ array: [(Data, NWEndpoint)], completionHandler: @escaping ((any Error)?) -> Void) {
        __writeDatagrams(_neNSArray(array.map { $0.0 as NSData }), sentByFlowEndpoints: _neNSArray(array.map { _neNWExigido($0.1) }),
                         completionHandler: completionHandler)
    }

    public func writeDatagrams(_ array: [(Data, NWEndpoint)]) async throws {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<Void, any Error>) in
            writeDatagrams(array) { e in
                if let e { c.resume(throwing: e) } else { c.resume() }
            }
        }
    }

    public var localFlowEndpoint: NWEndpoint? { __localFlowEndpoint.map(_neEndpoint) }
}

extension NEAppProxyFlow {
    public func open(withLocalFlowEndpoint localEndpoint: NWEndpoint?, completionHandler: @escaping ((any Error)?) -> Void) {
        __open(withLocalFlowEndpoint: localEndpoint.flatMap(_neNW), completionHandler: completionHandler)
    }

    public func open(withLocalFlowEndpoint localEndpoint: NWEndpoint?) async throws {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<Void, any Error>) in
            open(withLocalFlowEndpoint: localEndpoint) { e in
                if let e { c.resume(throwing: e) } else { c.resume() }
            }
        }
    }

    /// grava os metadados do fluxo nos parâmetros (para uma conexão que repassa o fluxo de forma transparente)
    public func setMetadata(on parameters: NWParameters) {
        if let p = _neNW(parameters) { __setMetadata(p) }
    }

    /// a interface do fluxo; a gravada que não tem forma nw_interface_t (feita só do nome) fica do lado Swift
    public var interface: NWInterface? {
        get {
            if let c = objc_getAssociatedObject(self, &_neChaveInterface) as? _NECaixa<NWInterface> { return c.valor }
            return __networkInterface.map(_neInterface)
        }
        set {
            if let v = newValue, _neNW(v) == nil {
                objc_setAssociatedObject(self, &_neChaveInterface, _NECaixa(v), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
                __networkInterface = nil
            } else {
                objc_setAssociatedObject(self, &_neChaveInterface, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
                __networkInterface = newValue.flatMap(_neNW)
            }
        }
    }
}
private var _neChaveInterface: UInt8 = 0

public protocol NEAppProxyUDPFlowHandling {
    func handleNewUDPFlow(_ flow: NEAppProxyUDPFlow, initialRemoteFlowEndpoint remoteEndpoint: NWEndpoint) -> Bool
}

// ---------------------------------------------------------------- IKEv2

extension NEVPNIKEv2SecurityAssociationParameters {
    public var postQuantumKeyExchangeMethods: [NEVPNIKEv2PostQuantumKeyExchangeMethod] {
        get {
            _neArray(__postQuantumKeyExchangeMethods, as: NSNumber.self).compactMap {
                NEVPNIKEv2PostQuantumKeyExchangeMethod(rawValue: $0.intValue)
            }
        }
        set(postQuantumKeyExchangeMethods) {
            __postQuantumKeyExchangeMethods = _neNSArray(postQuantumKeyExchangeMethods.map { NSNumber(value: $0.rawValue) })
        }
    }
}
