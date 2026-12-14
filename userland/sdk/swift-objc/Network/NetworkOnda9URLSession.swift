// mOS — onda 9 do overlay Swift do Network.framework: URLSessionConfiguration.proxyConfigurations (macOS 14), a
// extensão do Network sobre a configuração do URLSession. Declaração do Network.swiftinterface.
//
// O URLSession do mOS (userland/libsystem/nsurlsession.c) escolhe o proxy pelo dicionário connectionProxyDictionary
// (as chaves kCFNetworkProxies* de cfproxy.c: HTTP, HTTPS, SOCKS e as exceções). As configurações ficam guardadas
// nesse dicionário, numa chave própria que viaja com as cópias da configuração (o URLSession copia a sua), e cada
// uma que o mnet sabe usar vira as chaves de proxy:
//   - SOCKSv5: SOCKSEnable/SOCKSProxy/SOCKSPort;
//   - HTTP CONNECT: HTTPEnable/HTTPProxy/HTTPPort e HTTPSEnable/HTTPSProxy/HTTPSPort (o túnel serve aos dois esquemas);
//   - os excludedDomains entram em ExceptionsList.
// Ficam só guardadas, sem desviar o tráfego, as que o mnet não fala: relay MASQUE, Oblivious HTTP e as que só valem
// para matchDomains (o dicionário do CFNetwork não tem lista de domínios incluídos; aplicá-las a tudo mudaria o
// destino das outras conexões). Vale a primeira configuração de cada tipo, como a ordem de preferência do macOS.
import Foundation

extension ProxyConfiguration {
    /// a configuração refeita a partir do que ficou guardado no dicionário da sessão
    internal init(_nw p: nw_proxy_config_t, tipo: Int, endpoint: NWEndpoint?, descricao: String) {
        _proxy = p
        _kind = descricao
        _tipo = tipo
        _endpoint = endpoint
    }
}

/// as chaves que esta extensão escreve no connectionProxyDictionary
internal enum _NWProxySessao {
    static let chave = "_mOSNetworkProxyConfigurations"
    static let derivadas = ["HTTPEnable", "HTTPProxy", "HTTPPort", "HTTPSEnable", "HTTPSProxy", "HTTPSPort",
                            "SOCKSEnable", "SOCKSProxy", "SOCKSPort", "ExceptionsList"]

    static func hostPorta(_ e: NWEndpoint?) -> (String, Int)? {
        guard case .hostPort(let h, let p)? = e else { return nil }
        return (h._cString, Int(p.rawValue))
    }

    static func registro(_ c: ProxyConfiguration) -> NSDictionary {
        var d: [AnyHashable: Any] = ["nw": c._proxy, "tipo": c._tipo, "descricao": c._kind]
        if let (h, p) = hostPorta(c._endpoint) {
            d["host"] = h
            d["porta"] = p
        }
        return d as NSDictionary
    }

    /// o connectionProxyDictionary como dicionário Swift
    static func dicionario(_ d: NSDictionary?) -> [AnyHashable: Any] {
        d.flatMap { $0 as? [AnyHashable: Any] } ?? [:]
    }

    static func configuracao(_ n: NSDictionary) -> ProxyConfiguration? {
        let r = dicionario(n)
        guard let o = r["nw"] as AnyObject?, let p = o as? nw_proxy_config_t else { return nil }
        let tipo = (r["tipo"] as? Int) ?? 0
        var e: NWEndpoint? = nil
        if let h = r["host"] as? String, let n = r["porta"] as? Int,
           let porta = NWEndpoint.Port(rawValue: UInt16(clamping: n)) {
            e = .hostPort(host: NWEndpoint.Host(h), port: porta)
        }
        return ProxyConfiguration(_nw: p, tipo: tipo, endpoint: e, descricao: (r["descricao"] as? String) ?? "nw_proxy_config")
    }
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension URLSessionConfiguration {
    public var proxyConfigurations: [ProxyConfiguration] {
        get {
            guard let a = _NWProxySessao.dicionario(connectionProxyDictionary)[_NWProxySessao.chave] as? [NSDictionary] else { return [] }
            return a.compactMap(_NWProxySessao.configuracao)
        }
        set {
            var d = _NWProxySessao.dicionario(connectionProxyDictionary)
            let tinha = d[_NWProxySessao.chave] != nil
            if tinha || !newValue.isEmpty {
                for k in _NWProxySessao.derivadas { d.removeValue(forKey: k) }
            }
            if newValue.isEmpty {
                d.removeValue(forKey: _NWProxySessao.chave)
            } else {
                d[_NWProxySessao.chave] = newValue.map(_NWProxySessao.registro)
                var socks = false, http = false
                var excecoes: [String] = []
                for c in newValue where c.matchDomains.isEmpty {
                    guard let (h, p) = _NWProxySessao.hostPorta(c._endpoint) else { continue }
                    if c._tipo == 1, !socks {
                        socks = true
                        d["SOCKSEnable"] = 1
                        d["SOCKSProxy"] = h
                        d["SOCKSPort"] = p
                    } else if c._tipo == 2, !http {
                        http = true
                        d["HTTPEnable"] = 1
                        d["HTTPProxy"] = h
                        d["HTTPPort"] = p
                        d["HTTPSEnable"] = 1
                        d["HTTPSProxy"] = h
                        d["HTTPSPort"] = p
                    } else {
                        continue
                    }
                    for x in c.excludedDomains where !excecoes.contains(x) { excecoes.append(x) }
                }
                if !excecoes.isEmpty { d["ExceptionsList"] = excecoes }
            }
            connectionProxyDictionary = d.isEmpty ? nil : d as NSDictionary
        }
    }
}
