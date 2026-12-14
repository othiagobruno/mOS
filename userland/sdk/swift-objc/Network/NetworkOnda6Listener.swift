// mOS — overlay Swift do Network.framework, onda 6: o lado que espera conexões e procura serviços na API nova
// (NetworkListener, NetworkBrowser, Bonjour, ListenerProvider, TXTRecordDecoder). Por baixo há o NWListener e o
// NWBrowser clássicos deste overlay (NWListener.swift, NWBrowser.swift), que são o nw_listener_* e o nw_browser_*
// do libSystem (nwnet.c). Declarações do Network.swiftinterface do SDK; os requisitos que o SDK esconde dos
// protocolos (o endpoint de Connectable, a montagem de BrowserProvider e ListenerProvider) estão aqui como
// requisitos públicos com o mesmo nome, porque a API pública depende deles.
import Dispatch
import Foundation

// ---------------------------------------------------------------- Connectable

public protocol Connectable {
    var nw: NWEndpoint { get }
}

extension Connectable {
    /// um tipo que não diz o endpoint vira um endpoint unix vazio: a conexão falha com o erro do nw, como no macOS
    /// com um endpoint que não se resolve
    public var nw: NWEndpoint {
        if let e = self as? NWEndpoint { return e }
        return .unix(path: "")
    }
}

public struct UnexpectedEndpointType: Error {
    public let endpoint: NWEndpoint

    public init(endpoint: NWEndpoint) { self.endpoint = endpoint }
}

// ---------------------------------------------------------------- NetworkBrowser

public protocol BrowserProvider: Sendable {
    associatedtype Endpoint: Connectable

    func makeEndpoint(from result: NWBrowser.Result) throws -> Self.Endpoint?
    func makeDescriptor() -> NWBrowser.Descriptor
    func configureParameters(_ parameters: NWParameters?) -> NWParameters
}

final public class NetworkBrowser<Provider>: @unchecked Sendable, CustomDebugStringConvertible where Provider: BrowserProvider {
    public enum State: Equatable, Sendable {
        case setup
        case ready
        case failed(NWError)
        case cancelled
        case waiting(NWError)

        public static func == (a: NetworkBrowser<Provider>.State, b: NetworkBrowser<Provider>.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        internal init(_ s: NWBrowser.State) {
            switch s {
            case .setup: self = .setup
            case .ready: self = .ready
            case .failed(let e): self = .failed(e)
            case .cancelled: self = .cancelled
            case .waiting(let e): self = .waiting(e)
            }
        }
    }

    public typealias StateUpdateHandler = @isolated(any) @Sendable (NetworkBrowser<Provider>, NetworkBrowser<Provider>.State) -> Void

    public enum RunResult<T> {
        case finish(T)
        case `continue`
    }

    internal let _provedor: Provider
    internal let _parametros: NWParameters?
    internal let _lock = _NWLock()
    internal var _entrega: _NWEntrega<NetworkBrowser<Provider>.State>? = nil
    internal var _navegador: NWBrowser? = nil

    final public var debugDescription: String {
        let b = _lock.sync { _navegador }
        return b?.debugDescription ?? "[B] \(_provedor.makeDescriptor()) setup"
    }

    public init(for provider: Provider, using parameters: NWParameters? = nil) {
        _provedor = provider
        _parametros = parameters
    }

    @discardableResult
    final public func onStateUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (NetworkBrowser<Provider>, NetworkBrowser<Provider>.State) -> Void) -> Self {
        let e = _NWEntrega<NetworkBrowser<Provider>.State> { [weak self] s in
            guard let self else { return }
            await handler(self, s)
        }
        _lock.sync { _entrega = e }
        return self
    }

    /// o handler recebe a lista inteira a cada mudança, até a procura falhar ou a tarefa ser cancelada
    final public func run(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable ([Provider.Endpoint]) async throws -> Void) async throws {
        let _: Void = try await _executar { lista in
            try await handler(lista)
            return NetworkBrowser<Provider>.RunResult<Void>.`continue`
        }
    }

    final public func run<Return>(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable ([Provider.Endpoint]) async throws -> NetworkBrowser<Provider>.RunResult<Return>) async throws -> Return {
        try await _executar { lista in try await handler(lista) }
    }

    internal func _executar<R>(_ f: @escaping ([Provider.Endpoint]) async throws -> NetworkBrowser<Provider>.RunResult<R>) async throws -> R {
        let provedor = _provedor
        let b = NWBrowser(for: provedor.makeDescriptor(), using: provedor.configureParameters(_parametros))
        let (fluxo, cont) = AsyncThrowingStream.makeStream(of: [Provider.Endpoint].self, throwing: Error.self)
        b.browseResultsChangedHandler = { resultados, _ in
            var lista: [Provider.Endpoint] = []
            for r in resultados {
                if let e = try? provedor.makeEndpoint(from: r) { lista.append(e) }
            }
            cont.yield(lista)
        }
        b.stateUpdateHandler = { [weak self] s in
            let entrega = self?._lock.sync { self?._entrega }
            entrega?.enviar(State(s))
            switch s {
            case .failed(let e): cont.finish(throwing: e)
            case .cancelled: cont.finish()
            default: break
            }
        }
        _lock.sync { _navegador = b }
        b.start(queue: DispatchQueue(label: "mos.network.procura"))
        defer { b.cancel() }
        return try await withTaskCancellationHandler {
            for try await lista in fluxo {
                let r = try await f(lista)
                if case .finish(let v) = r { return v }
            }
            try Task.checkCancellation()
            throw NWError.posix(.ECANCELED)
        } onCancel: {
            b.cancel()
        }
    }

    deinit {
        _navegador?.cancel()
    }
}

// ---------------------------------------------------------------- Bonjour

public struct Bonjour: BrowserProvider {
    public struct Endpoint: Equatable, Identifiable, Sendable, Connectable, CustomStringConvertible {
        public let result: NWBrowser.Result
        public let txtRecord: NWTXTRecord
        public let name: String
        public let type: String
        public let domain: String

        internal init(result: NWBrowser.Result, txtRecord: NWTXTRecord, name: String, type: String, domain: String) {
            self.result = result
            self.txtRecord = txtRecord
            self.name = name
            self.type = type
            self.domain = domain
        }

        public static func == (lhs: Bonjour.Endpoint, rhs: Bonjour.Endpoint) -> Bool {
            lhs.result == rhs.result && lhs.txtRecord == rhs.txtRecord && lhs.name == rhs.name &&
                lhs.type == rhs.type && lhs.domain == rhs.domain
        }

        public var id: String { "\(name).\(type).\(domain)" }

        public var nwEndpoint: NWEndpoint { result.endpoint }

        public var nw: NWEndpoint { result.endpoint }

        public var description: String { "\(name).\(type)\(domain)" }

        public typealias ID = String
    }

    internal let _tipo: String
    internal let _dominio: String?
    internal let _comTXT: Bool

    internal init(tipo: String, dominio: String?, comTXT: Bool) {
        _tipo = tipo
        _dominio = dominio
        _comTXT = comTXT
    }

    /// só resultados de serviço Bonjour viram endpoint; outro tipo é UnexpectedEndpointType
    public func makeEndpoint(from result: NWBrowser.Result) throws -> Bonjour.Endpoint? {
        guard case .service(let nome, let tipo, let dominio, _) = result.endpoint else {
            throw UnexpectedEndpointType(endpoint: result.endpoint)
        }
        var txt = NWTXTRecord()
        if case .bonjour(let t) = result.metadata { txt = t }
        return Endpoint(result: result, txtRecord: txt, name: nome, type: tipo, domain: dominio)
    }

    public func makeDescriptor() -> NWBrowser.Descriptor {
        _comTXT ? .bonjourWithTXTRecord(type: _tipo, domain: _dominio) : .bonjour(type: _tipo, domain: _dominio)
    }

    /// sem parâmetros, a procura usa os parâmetros padrão do nw
    public func configureParameters(_ parameters: NWParameters?) -> NWParameters {
        parameters ?? NWParameters()
    }
}

extension BrowserProvider where Self == Bonjour {
    public static func bonjour(_ type: String, domain: String? = nil, includeTxtRecord: Bool = false) -> Bonjour {
        Bonjour(tipo: type, dominio: domain, comTXT: includeTxtRecord)
    }
}

// ---------------------------------------------------------------- TXTRecordDecoder

/// um valor Decodable a partir das chaves do registro TXT: cada propriedade é uma chave, e o texto vira o tipo
/// (Bool aceita true/false, yes/no, 1/0 e a chave sem valor como verdadeiro)
public struct TXTRecordDecoder: Sendable {
    public init() {}

    public func decode<T>(_ type: T.Type, from txtRecord: NWTXTRecord) throws -> T where T: Decodable {
        try T(from: _NWDecodificadorTXT(campos: txtRecord.dictionary, valor: nil, codingPath: []))
    }
}

internal struct _NWDecodificadorTXT: Decoder {
    let campos: [String: String]
    let valor: String?
    var codingPath: [CodingKey]

    var userInfo: [CodingUserInfoKey: Any] { [:] }

    func container<Key>(keyedBy type: Key.Type) throws -> KeyedDecodingContainer<Key> where Key: CodingKey {
        if valor != nil {
            throw DecodingError.typeMismatch([String: String].self, DecodingError.Context(codingPath: codingPath, debugDescription: "um valor do registro TXT é texto, não um dicionário"))
        }
        return KeyedDecodingContainer(_NWChavesTXT<Key>(campos: campos, codingPath: codingPath))
    }

    func unkeyedContainer() throws -> UnkeyedDecodingContainer {
        throw DecodingError.typeMismatch([String].self, DecodingError.Context(codingPath: codingPath, debugDescription: "o registro TXT não tem listas"))
    }

    func singleValueContainer() throws -> SingleValueDecodingContainer {
        _NWValorTXT(valor: valor, codingPath: codingPath)
    }
}

/// a conversão do texto de uma chave para os tipos básicos
internal enum _NWTextoTXT {
    static func booleano(_ s: String) -> Bool? {
        switch s.lowercased() {
        case "", "true", "yes", "1": return true
        case "false", "no", "0": return false
        default: return nil
        }
    }

    static func converter<T: LosslessStringConvertible>(_ s: String?, _ t: T.Type, _ caminho: [CodingKey]) throws -> T {
        guard let s else {
            throw DecodingError.valueNotFound(T.self, DecodingError.Context(codingPath: caminho, debugDescription: "chave ausente no registro TXT"))
        }
        if T.self == Bool.self, let b = booleano(s) as? T { return b }
        guard let v = T(s) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: caminho, debugDescription: "valor \"\(s)\" não é \(T.self)"))
        }
        return v
    }
}

internal struct _NWChaveTXT: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }

    init(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

internal struct _NWChavesTXT<Key: CodingKey>: KeyedDecodingContainerProtocol {
    let campos: [String: String]
    var codingPath: [CodingKey]

    /// as chaves do TXT não diferenciam maiúsculas (RFC 6763, 6.4)
    func _texto(_ key: Key) -> String? {
        if let v = campos[key.stringValue] { return v }
        let alvo = key.stringValue.lowercased()
        for (k, v) in campos where k.lowercased() == alvo { return v }
        return nil
    }

    var allKeys: [Key] { campos.keys.compactMap { Key(stringValue: $0) } }

    func contains(_ key: Key) -> Bool { _texto(key) != nil }

    func decodeNil(forKey key: Key) throws -> Bool { _texto(key) == nil }

    func _ler<T: LosslessStringConvertible>(_ t: T.Type, _ key: Key) throws -> T {
        try _NWTextoTXT.converter(_texto(key), t, codingPath + [key])
    }

    func decode(_ type: Bool.Type, forKey key: Key) throws -> Bool { try _ler(type, key) }
    func decode(_ type: String.Type, forKey key: Key) throws -> String { try _ler(type, key) }
    func decode(_ type: Double.Type, forKey key: Key) throws -> Double { try _ler(type, key) }
    func decode(_ type: Float.Type, forKey key: Key) throws -> Float { try _ler(type, key) }
    func decode(_ type: Int.Type, forKey key: Key) throws -> Int { try _ler(type, key) }
    func decode(_ type: Int8.Type, forKey key: Key) throws -> Int8 { try _ler(type, key) }
    func decode(_ type: Int16.Type, forKey key: Key) throws -> Int16 { try _ler(type, key) }
    func decode(_ type: Int32.Type, forKey key: Key) throws -> Int32 { try _ler(type, key) }
    func decode(_ type: Int64.Type, forKey key: Key) throws -> Int64 { try _ler(type, key) }
    func decode(_ type: UInt.Type, forKey key: Key) throws -> UInt { try _ler(type, key) }
    func decode(_ type: UInt8.Type, forKey key: Key) throws -> UInt8 { try _ler(type, key) }
    func decode(_ type: UInt16.Type, forKey key: Key) throws -> UInt16 { try _ler(type, key) }
    func decode(_ type: UInt32.Type, forKey key: Key) throws -> UInt32 { try _ler(type, key) }
    func decode(_ type: UInt64.Type, forKey key: Key) throws -> UInt64 { try _ler(type, key) }

    func decode<T>(_ type: T.Type, forKey key: Key) throws -> T where T: Decodable {
        guard let s = _texto(key) else {
            throw DecodingError.keyNotFound(key, DecodingError.Context(codingPath: codingPath, debugDescription: "chave ausente no registro TXT"))
        }
        return try T(from: _NWDecodificadorTXT(campos: [:], valor: s, codingPath: codingPath + [key]))
    }

    func nestedContainer<NestedKey>(keyedBy type: NestedKey.Type, forKey key: Key) throws -> KeyedDecodingContainer<NestedKey> where NestedKey: CodingKey {
        throw DecodingError.typeMismatch([String: String].self, DecodingError.Context(codingPath: codingPath + [key], debugDescription: "o registro TXT não tem dicionários aninhados"))
    }

    func nestedUnkeyedContainer(forKey key: Key) throws -> UnkeyedDecodingContainer {
        throw DecodingError.typeMismatch([String].self, DecodingError.Context(codingPath: codingPath + [key], debugDescription: "o registro TXT não tem listas"))
    }

    func superDecoder() throws -> Decoder {
        _NWDecodificadorTXT(campos: campos, valor: nil, codingPath: codingPath + [_NWChaveTXT(stringValue: "super")])
    }

    func superDecoder(forKey key: Key) throws -> Decoder {
        _NWDecodificadorTXT(campos: [:], valor: _texto(key), codingPath: codingPath + [key])
    }
}

internal struct _NWValorTXT: SingleValueDecodingContainer {
    let valor: String?
    var codingPath: [CodingKey]

    func decodeNil() -> Bool { valor == nil }

    func _ler<T: LosslessStringConvertible>(_ t: T.Type) throws -> T { try _NWTextoTXT.converter(valor, t, codingPath) }

    func decode(_ type: Bool.Type) throws -> Bool { try _ler(type) }
    func decode(_ type: String.Type) throws -> String { try _ler(type) }
    func decode(_ type: Double.Type) throws -> Double { try _ler(type) }
    func decode(_ type: Float.Type) throws -> Float { try _ler(type) }
    func decode(_ type: Int.Type) throws -> Int { try _ler(type) }
    func decode(_ type: Int8.Type) throws -> Int8 { try _ler(type) }
    func decode(_ type: Int16.Type) throws -> Int16 { try _ler(type) }
    func decode(_ type: Int32.Type) throws -> Int32 { try _ler(type) }
    func decode(_ type: Int64.Type) throws -> Int64 { try _ler(type) }
    func decode(_ type: UInt.Type) throws -> UInt { try _ler(type) }
    func decode(_ type: UInt8.Type) throws -> UInt8 { try _ler(type) }
    func decode(_ type: UInt16.Type) throws -> UInt16 { try _ler(type) }
    func decode(_ type: UInt32.Type) throws -> UInt32 { try _ler(type) }
    func decode(_ type: UInt64.Type) throws -> UInt64 { try _ler(type) }

    func decode<T>(_ type: T.Type) throws -> T where T: Decodable {
        try T(from: _NWDecodificadorTXT(campos: [:], valor: valor, codingPath: codingPath))
    }
}

// ---------------------------------------------------------------- NetworkListener

public protocol ListenerProvider {
    var service: NWListener.Service { get }
    func configureParameters(_ parameters: NWParameters)
}

extension ListenerProvider {
    /// o anúncio de serviço não pede outros parâmetros: os da pilha valem como vieram
    public func configureParameters(_ parameters: NWParameters) {
        _ = parameters
    }
}

public struct BonjourListenerProvider: ListenerProvider {
    internal let _servico: NWListener.Service

    public init(name: String? = nil, type: String, domain: String? = nil, txtRecord: NWTXTRecord? = nil) {
        if let txtRecord {
            _servico = NWListener.Service(name: name, type: type, domain: domain, txtRecord: txtRecord)
        } else {
            _servico = NWListener.Service(name: name, type: type, domain: domain)
        }
    }

    public var service: NWListener.Service { _servico }
}

extension ListenerProvider where Self == BonjourListenerProvider {
    public static func bonjour(name: String? = nil, type: String, domain: String? = nil, txtRecord: NWTXTRecord? = nil) -> BonjourListenerProvider {
        BonjourListenerProvider(name: name, type: type, domain: domain, txtRecord: txtRecord)
    }
}

final public class NetworkListener<ApplicationProtocol>: @unchecked Sendable, CustomDebugStringConvertible where ApplicationProtocol: NetworkProtocolOptions {
    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case ready
        case failed(NWError)
        case cancelled

        public static func == (a: NetworkListener<ApplicationProtocol>.State, b: NetworkListener<ApplicationProtocol>.State) -> Bool {
            switch (a, b) {
            case (.setup, .setup), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        internal init(_ s: NWListener.State) {
            switch s {
            case .setup: self = .setup
            case .waiting(let e): self = .waiting(e)
            case .ready: self = .ready
            case .failed(let e): self = .failed(e)
            case .cancelled: self = .cancelled
            }
        }
    }

    public enum ServiceRegistrationChange: Sendable {
        case add(NWEndpoint)
        case remove(NWEndpoint)
    }

    public typealias StateUpdateHandler = @isolated(any) @Sendable (_ listener: NetworkListener<ApplicationProtocol>, _ state: NetworkListener<ApplicationProtocol>.State) -> Void
    public typealias ServiceRegistrationUpdateHandler = @isolated(any) @Sendable (_ listener: NetworkListener<ApplicationProtocol>, _ change: NetworkListener<ApplicationProtocol>.ServiceRegistrationChange) -> Void

    internal let _ouvinte: NWListener
    internal let _protocolo: ApplicationProtocol
    internal let _lock = _NWLock()
    internal var _entregaEstado: _NWEntrega<NetworkListener<ApplicationProtocol>.State>? = nil
    internal var _entregaRegistro: _NWEntrega<NetworkListener<ApplicationProtocol>.ServiceRegistrationChange>? = nil
    internal var _aoTerminar: ((Error?) -> Void)? = nil
    internal var _iniciado = false

    /// a porta vem do endpoint local exigido nos parâmetros (localPort); sem ele, o kernel escolhe
    internal init(_provedor provider: (any ListenerProvider)?, protocolo: ApplicationProtocol, parametros: NWParameters) throws {
        provider?.configureParameters(parametros)
        var porta: NWEndpoint.Port = .any
        if case .hostPort(_, let p)? = parametros.requiredLocalEndpoint { porta = p }
        _ouvinte = try NWListener(using: parametros, on: porta)
        _protocolo = protocolo
        if let s = provider?.service { _ouvinte.service = s }
        _ouvinte.stateUpdateHandler = { [weak self] s in self?._mudou(s) }
        _ouvinte.serviceRegistrationUpdateHandler = { [weak self] m in
            guard let self else { return }
            let h = self._lock.sync { self._entregaRegistro }
            switch m {
            case .add(let e): h?.enviar(.add(e))
            case .remove(let e): h?.enviar(.remove(e))
            }
        }
    }

    convenience public init(for provider: (any ListenerProvider)? = nil, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol) throws {
        let p = builder()
        try self.init(_provedor: provider, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil))
    }

    convenience public init(for provider: (any ListenerProvider)? = nil, using builder: NWParametersBuilder<ApplicationProtocol>) throws {
        try self.init(_provedor: provider, protocolo: builder._topo, parametros: builder.parameters)
    }

    final public var debugDescription: String { _ouvinte.debugDescription }

    @discardableResult
    final public func onStateUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ listener: NetworkListener<ApplicationProtocol>, _ state: NetworkListener<ApplicationProtocol>.State) -> Void) -> Self {
        let e = _NWEntrega<NetworkListener<ApplicationProtocol>.State> { [weak self] s in
            guard let self else { return }
            await handler(self, s)
        }
        _lock.sync { _entregaEstado = e }
        return self
    }

    @discardableResult
    final public func onServiceRegistrationUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ listener: NetworkListener<ApplicationProtocol>, _ change: NetworkListener<ApplicationProtocol>.ServiceRegistrationChange) -> Void) -> Self {
        let e = _NWEntrega<NetworkListener<ApplicationProtocol>.ServiceRegistrationChange> { [weak self] m in
            guard let self else { return }
            await handler(self, m)
        }
        _lock.sync { _entregaRegistro = e }
        return self
    }

    final public func newConnectionLimit(_ limit: Int) -> Self {
        _ouvinte.newConnectionLimit = limit
        return self
    }

    final public var newConnectionLimit: Int {
        get { _ouvinte.newConnectionLimit }
        set { _ouvinte.newConnectionLimit = newValue }
    }

    final public var service: NWListener.Service? {
        get { _ouvinte.service }
        set { _ouvinte.service = newValue }
    }

    final public var port: NWEndpoint.Port? { _ouvinte.port }

    internal func _mudou(_ s: NWListener.State) {
        let (h, fim): (_NWEntrega<NetworkListener<ApplicationProtocol>.State>?, ((Error?) -> Void)?) = _lock.sync {
            switch s {
            case .failed, .cancelled:
                let f = _aoTerminar
                _aoTerminar = nil
                return (_entregaEstado, f)
            default:
                return (_entregaEstado, nil)
            }
        }
        h?.enviar(State(s))
        if case .failed(let e) = s { fim?(e) } else { fim?(nil) }
    }

    /// cada conexão nova roda o handler numa tarefa própria; o run termina quando o ouvinte falha (o erro) ou a
    /// tarefa é cancelada. O erro de um handler encerra só aquela conexão
    internal func _executar(multiplex: Bool, _ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws {
        let (fluxo, cont) = AsyncThrowingStream.makeStream(of: _NWBruto.self, throwing: Error.self)
        let jaIniciado: Bool = _lock.sync {
            let antes = _iniciado
            _iniciado = true
            _aoTerminar = { e in
                if let e { cont.finish(throwing: e) } else { cont.finish() }
            }
            return antes
        }
        if jaIniciado { throw NWError.posix(.EALREADY) }
        if multiplex {
            _ouvinte.newConnectionGroupHandler = { g in
                cont.yield(_NWBruto(grupo: g, parametros: g.parameters, destino: nil))
            }
        } else {
            _ouvinte.newConnectionHandler = { c in cont.yield(_NWBruto(conexao: c)) }
        }
        _ouvinte.start(queue: DispatchQueue(label: "mos.network.ouvinte"))
        let ouvinte = _ouvinte
        let protocolo = _protocolo
        try await withTaskCancellationHandler {
            try await withThrowingTaskGroup(of: Void.self) { tarefas in
                for try await b in fluxo {
                    let c = NetworkConnection<ApplicationProtocol>(_bruto: b, protocolo: protocolo)
                    tarefas.addTask {
                        do { try await handler(c) } catch { c._encerrar() }
                    }
                }
            }
        } onCancel: {
            ouvinte.cancel()
        }
    }

    deinit {
        _ouvinte.cancel()
    }
}

extension NetworkListener where ApplicationProtocol: OneToOneProtocol {
    final public func run(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws {
        try await _executar(multiplex: false, handler)
    }
}

extension NetworkListener where ApplicationProtocol: MultiplexProtocol {
    final public func run(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws {
        try await _executar(multiplex: true, handler)
    }
}
