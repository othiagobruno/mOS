// mOS — overlay Swift do Network.framework, onda 6: NWParametersProvider (os ajustes encadeáveis dos parâmetros) e
// NWParametersBuilder (parâmetros montados de uma pilha de protocolos Swift). Os ajustes escrevem nas propriedades
// do NWParameters clássico (NWParameters.swift), que são as nw_parameters_* do libSystem (nwnet.c). Declarações do
// Network.swiftinterface do SDK.
import Dispatch
import Foundation

public protocol NWParametersProvider {
    var parameters: NWParameters { get }
    func requiredInterface(_ interface: NWInterface) -> Self
    func requiredInterfaceType(_ type: NWInterface.InterfaceType) -> Self
    func prohibitedInterfaces(_ interfaces: [NWInterface]) -> Self
    func prohibitedInterfaceTypes(_ types: [NWInterface.InterfaceType]) -> Self
    func expensivePathsProhibited(_ prohibited: Bool) -> Self
    func constrainedPathsProhibited(_ prohibited: Bool) -> Self
    func noProxiesPreferred(_ preferred: Bool) -> Self
    func localEndpoint(_ endpoint: NWEndpoint?) -> Self
    func localPort(_ port: NWEndpoint.Port) -> Self
    func localEndpointReuseAllowed(_ allowed: Bool) -> Self
    func localOnly(_ local: Bool) -> Self
    func peerToPeerIncluded(_ included: Bool) -> Self
    func dnssecValidationRequired(_ required: Bool) -> Self
    func serviceClass(_ serviceClass: NWParameters.ServiceClass) -> Self
    func multipathServiceType(_ type: NWParameters.MultipathServiceType) -> Self
    func fastOpenAllowed(_ allowed: Bool) -> Self
    func expiredDNSBehavior(_ behavior: NWParameters.ExpiredDNSBehavior) -> Self
    func ultraConstrainedPathsAllowed(_ allowed: Bool) -> Self
}

/// `parameters` é uma referência (NWParameters é classe): o ajuste muda o objeto e devolve o próprio provedor
extension NWParametersProvider {
    public func requiredInterface(_ interface: NWInterface) -> Self {
        parameters.requiredInterface = interface
        return self
    }

    public func requiredInterfaceType(_ type: NWInterface.InterfaceType) -> Self {
        parameters.requiredInterfaceType = type
        return self
    }

    public func prohibitedInterfaces(_ interfaces: [NWInterface]) -> Self {
        parameters.prohibitedInterfaces = interfaces
        return self
    }

    public func prohibitedInterfaceTypes(_ types: [NWInterface.InterfaceType]) -> Self {
        parameters.prohibitedInterfaceTypes = types
        return self
    }

    public func expensivePathsProhibited(_ prohibited: Bool) -> Self {
        parameters.prohibitExpensivePaths = prohibited
        return self
    }

    public func constrainedPathsProhibited(_ prohibited: Bool) -> Self {
        parameters.prohibitConstrainedPaths = prohibited
        return self
    }

    public func noProxiesPreferred(_ noProxies: Bool) -> Self {
        parameters.preferNoProxies = noProxies
        return self
    }

    public func localEndpoint(_ endpoint: NWEndpoint?) -> Self {
        parameters.requiredLocalEndpoint = endpoint
        return self
    }

    /// porta local com qualquer endereço (:: aceita IPv4 e IPv6)
    public func localPort(_ port: NWEndpoint.Port) -> Self {
        parameters.requiredLocalEndpoint = .hostPort(host: .ipv6(.any), port: port)
        return self
    }

    public func localEndpointReuseAllowed(_ allowed: Bool) -> Self {
        parameters.allowLocalEndpointReuse = allowed
        return self
    }

    public func localOnly(_ local: Bool) -> Self {
        parameters.acceptLocalOnly = local
        return self
    }

    public func peerToPeerIncluded(_ included: Bool) -> Self {
        parameters.includePeerToPeer = included
        return self
    }

    public func dnssecValidationRequired(_ required: Bool) -> Self {
        parameters.requiresDNSSECValidation = required
        return self
    }

    public func serviceClass(_ serviceClass: NWParameters.ServiceClass) -> Self {
        parameters.serviceClass = serviceClass
        return self
    }

    public func multipathServiceType(_ type: NWParameters.MultipathServiceType) -> Self {
        parameters.multipathServiceType = type
        return self
    }

    public func fastOpenAllowed(_ allowed: Bool) -> Self {
        parameters.allowFastOpen = allowed
        return self
    }

    public func expiredDNSBehavior(_ behavior: NWParameters.ExpiredDNSBehavior) -> Self {
        parameters.expiredDNSBehavior = behavior
        return self
    }

    public func ultraConstrainedPathsAllowed(_ val: Bool) -> Self {
        parameters.allowUltraConstrainedPaths = val
        return self
    }
}

extension NWParameters: NWParametersProvider {
    final public var parameters: NWParameters { self }
}

/// os parâmetros de uma pilha Swift: o protocolo do topo fica guardado para a conexão saber enquadrar as mensagens
public struct NWParametersBuilder<Top, each P>: NWParametersProvider where Top: NetworkProtocolOptions, repeat each P: NetworkProtocolOptions {
    public var parameters: NWParameters
    internal let _topo: Top

    /// a pilha chega como Any: o swift-frontend 6.4.2 cai no SILGen ao passar adiante a tupla de pacote
    /// (Top, repeat each P) devolvida pelo fechamento, então ela vira Any logo na chamada
    internal init(_valor: Any, iniciais: NWParameters?) {
        let elementos = _NWMontagem.elementos(_valor)
        // o primeiro elemento da tupla (ou o valor sozinho, sem protocolos abaixo) é o do topo
        _topo = elementos.first as! Top
        parameters = _NWMontagem.parametros(de: _valor, iniciais: iniciais)
    }

    public static func parameters(@ProtocolStackBuilder<Top, repeat each P> _ builder: () -> (Top, repeat each P)) -> NWParametersBuilder<Top, repeat each P> {
        let v: Any = builder()
        return Self(_valor: v, iniciais: nil)
    }

    public static func parameters(initialParameters: NWParameters, @ProtocolStackBuilder<Top, repeat each P> _ builder: () -> (Top, repeat each P)) -> NWParametersBuilder<Top, repeat each P> {
        let v: Any = builder()
        return Self(_valor: v, iniciais: initialParameters)
    }

    public init(auto: () -> (Top, repeat each P)) {
        let v: Any = auto()
        self.init(_valor: v, iniciais: nil)
    }

    public init(@ProtocolStackBuilder<Top, repeat each P> _ builder: () -> (Top, repeat each P)) {
        let v: Any = builder()
        self.init(_valor: v, iniciais: nil)
    }
}
