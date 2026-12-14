// mOS — overlay Swift do Network.framework, onda 6: as conexões async da API nova (NetworkChannel,
// NetworkConnection, QUIC.Stream, QUIC.Datagrams, withNetworkConnection). Por baixo de cada canal há um
// NWConnection clássico (ou um NWConnectionGroup multiplexado, no QUIC) deste overlay (NWConnection.swift,
// NWConnectionGroup.swift), que é o nw_connection_* do libSystem (nwnet.c). O canal começa sozinho no primeiro
// envio ou recebimento, espera o estado pronto e devolve o erro nw do estado de falha. Declarações do
// Network.swiftinterface do SDK.
import Dispatch
import Foundation

// ---------------------------------------------------------------- entrega ordenada aos handlers

/// os handlers da API nova são @isolated(any): cada evento passa por um AsyncStream e é entregue, na ordem, por uma
/// tarefa que faz o await no isolamento do handler
internal final class _NWEntrega<T>: @unchecked Sendable {
    private let _cont: AsyncStream<T>.Continuation

    internal init(_ f: @escaping @Sendable (T) async -> Void) {
        let (fluxo, cont) = AsyncStream.makeStream(of: T.self)
        _cont = cont
        Task {
            for await v in fluxo { await f(v) }
        }
    }

    internal func enviar(_ v: T) { _cont.yield(v) }

    deinit { _cont.finish() }
}

// ---------------------------------------------------------------- o canal nw por baixo

internal enum _NWEstadoCanal {
    case setup
    case waiting(NWError)
    case preparing
    case ready
    case failed(NWError)
    case cancelled

    internal init(_ s: NWConnection.State) {
        switch s {
        case .setup: self = .setup
        case .waiting(let e): self = .waiting(e)
        case .preparing: self = .preparing
        case .ready: self = .ready
        case .failed(let e): self = .failed(e)
        case .cancelled: self = .cancelled
        }
    }

    internal init(_ s: NWConnectionGroup.State) {
        switch s {
        case .setup: self = .setup
        case .waiting(let e): self = .waiting(e)
        case .ready: self = .ready
        case .failed(let e): self = .failed(e)
        case .cancelled: self = .cancelled
        }
    }
}

/// uma conexão (ou um grupo multiplexado) com início preguiçoso, espera do estado pronto e E/S async
internal final class _NWBruto: @unchecked Sendable {
    internal let conexao: NWConnection?
    internal let grupo: NWConnectionGroup?
    internal let parametros: NWParameters
    internal let destino: NWEndpoint?
    internal let fila = DispatchQueue(label: "mos.network.canal")
    internal let lock = _NWLock()

    private var _estado: _NWEstadoCanal = .setup
    private var _iniciado = false
    private var _esperando: [CheckedContinuation<Void, Error>] = []
    private var _relatorio: NWConnection.PendingDataTransferReport? = nil
    private var _monitor: NWPathMonitor? = nil
    private var _aoTerminar: [() -> Void] = []

    /// postos pelo NetworkChannel antes do início
    internal var aoMudar: ((_NWEstadoCanal) -> Void)? = nil
    internal var aoCaminho: ((NWPath) -> Void)? = nil
    internal var aoViavel: ((Bool) -> Void)? = nil
    internal var aoMelhor: ((Bool) -> Void)? = nil

    internal init(conexao: NWConnection) {
        self.conexao = conexao
        grupo = nil
        parametros = conexao.parameters
        destino = conexao.endpoint
    }

    internal init(grupo: NWConnectionGroup, parametros: NWParameters, destino: NWEndpoint?) {
        conexao = nil
        self.grupo = grupo
        self.parametros = parametros
        self.destino = destino
    }

    internal var estadoAtual: _NWEstadoCanal { lock.sync { _estado } }

    internal var caminhoAtual: NWPath? {
        if let c = conexao { return c.currentPath }
        return lock.sync { _monitor }?.currentPath
    }

    internal var descricao: String { destino?.debugDescription ?? "" }

    internal func iniciar() {
        let primeira: Bool = lock.sync {
            if _iniciado { return false }
            _iniciado = true
            return true
        }
        guard primeira else { return }
        if let c = conexao {
            c.stateUpdateHandler = { [weak self] s in self?._mudou(_NWEstadoCanal(s)) }
            c.pathUpdateHandler = { [weak self] p in self?.aoCaminho?(p) }
            c.viabilityUpdateHandler = { [weak self] v in self?.aoViavel?(v) }
            c.betterPathUpdateHandler = { [weak self] v in self?.aoMelhor?(v) }
            let r = c.startDataTransferReport()
            lock.sync { _relatorio = r }
            c.start(queue: fila)
        } else if let g = grupo {
            // o grupo não avisa mudança de caminho: um monitor de caminho com os mesmos parâmetros faz esse papel
            let m = NWPathMonitor()
            m.pathUpdateHandler = { [weak self] p in
                self?.aoCaminho?(p)
                self?.aoViavel?(p.status == .satisfied)
            }
            lock.sync { _monitor = m }
            m.start(queue: fila)
            g.stateUpdateHandler = { [weak self] s in self?._mudou(_NWEstadoCanal(s)) }
            g.start(queue: fila)
        }
    }

    internal func cancelar() {
        let (iniciado, monitor): (Bool, NWPathMonitor?) = lock.sync { (_iniciado, _monitor) }
        guard iniciado else { return }
        monitor?.cancel()
        conexao?.cancel()
        grupo?.cancel()
    }

    /// chama `f` quando o canal falhar ou for cancelado (ou já, se já estiver assim)
    internal func quandoTerminar(_ f: @escaping () -> Void) {
        let agora: Bool = lock.sync {
            switch _estado {
            case .failed, .cancelled: return true
            default:
                _aoTerminar.append(f)
                return false
            }
        }
        if agora { f() }
    }

    internal func _mudou(_ e: _NWEstadoCanal) {
        let (h, ks, fins): (((_NWEstadoCanal) -> Void)?, [CheckedContinuation<Void, Error>], [() -> Void]) = lock.sync {
            _estado = e
            var acordar: [CheckedContinuation<Void, Error>] = []
            var finais: [() -> Void] = []
            switch e {
            case .ready:
                acordar = _esperando
                _esperando = []
            case .failed, .cancelled:
                acordar = _esperando
                _esperando = []
                finais = _aoTerminar
                _aoTerminar = []
            default:
                break
            }
            return (aoMudar, acordar, finais)
        }
        for k in ks { _NWBruto._retomar(k, e) }
        for f in fins { f() }
        h?(e)
    }

    internal static func _retomar(_ k: CheckedContinuation<Void, Error>, _ e: _NWEstadoCanal) {
        switch e {
        case .ready: k.resume()
        case .failed(let err): k.resume(throwing: err)
        default: k.resume(throwing: NWError.posix(.ECANCELED))
        }
    }

    /// começa o canal e espera ficar pronto; falha e cancelamento viram o erro
    internal func esperarPronto() async throws {
        iniciar()
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Void, Error>) in
            let agora: _NWEstadoCanal? = lock.sync {
                switch _estado {
                case .ready, .failed, .cancelled:
                    return _estado
                default:
                    _esperando.append(k)
                    return nil
                }
            }
            if let agora { _NWBruto._retomar(k, agora) }
        }
    }

    internal func enviar(_ dados: Data?, _ ctx: NWConnection.ContentContext, completo: Bool) async throws {
        try await esperarPronto()
        guard let c = conexao else { throw NWError.posix(.ENOTCONN) }
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Void, Error>) in
            c.send(content: dados, contentContext: ctx, isComplete: completo, completion: .contentProcessed({ e in
                if let e { k.resume(throwing: e) } else { k.resume() }
            }))
        }
    }

    /// conteúdo idempotente (pode ir no TCP Fast Open): sem espera e sem aviso de envio
    internal func enviarIdempotente(_ dados: Data?, _ ctx: NWConnection.ContentContext, completo: Bool) {
        iniciar()
        conexao?.send(content: dados, contentContext: ctx, isComplete: completo, completion: .idempotent)
    }

    internal func receber(min: Int, max: Int) async throws -> (Data, NWConnection.ContentContext?, Bool) {
        try await esperarPronto()
        guard let c = conexao else { throw NWError.posix(.ENOTCONN) }
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<(Data, NWConnection.ContentContext?, Bool), Error>) in
            c.receive(minimumIncompleteLength: min, maximumLength: max) { d, ctx, completo, e in
                if let e { k.resume(throwing: e) } else { k.resume(returning: (d ?? Data(), ctx, completo)) }
            }
        }
    }

    /// exatamente `n` bytes do fluxo; o fim do fluxo antes disso é ENODATA
    internal func receberExato(_ n: Int) async throws -> (Data, NWConnection.ContentContext?, Bool) {
        var acumulado = Data()
        var ultimo: NWConnection.ContentContext? = nil
        var fim = false
        while acumulado.count < n {
            let falta = n - acumulado.count
            let (d, ctx, completo) = try await receber(min: falta, max: falta)
            acumulado.append(d)
            ultimo = ctx
            if completo {
                fim = true
                break
            }
            if d.isEmpty { break }
        }
        if acumulado.count < n { throw NWError.posix(.ENODATA) }
        return (acumulado, ultimo, fim)
    }

    internal func receberMensagem() async throws -> (Data, NWConnection.ContentContext?, Bool) {
        try await esperarPronto()
        guard let c = conexao else { throw NWError.posix(.ENOTCONN) }
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<(Data, NWConnection.ContentContext?, Bool), Error>) in
            c.receiveMessage { d, ctx, completo, e in
                if let e { k.resume(throwing: e) } else { k.resume(returning: (d ?? Data(), ctx, completo)) }
            }
        }
    }

    internal func relatorioEstabelecimento() async throws -> NWConnection.EstablishmentReport {
        try await esperarPronto()
        guard let c = conexao else { throw NWError.posix(.ENOTCONN) }
        let r: NWConnection.EstablishmentReport? = await withCheckedContinuation { (k: CheckedContinuation<NWConnection.EstablishmentReport?, Never>) in
            c.requestEstablishmentReport(queue: fila) { rep in k.resume(returning: rep) }
        }
        guard let r else { throw NWError.posix(.ENODATA) }
        return r
    }

    /// o relatório de transferência vai do início do canal até agora
    internal func relatorioTransferencia() async throws -> NWConnection.DataTransferReport {
        iniciar()
        guard let r = lock.sync({ _relatorio }), r._nw != nil else { throw NWError.posix(.ENOTCONN) }
        return await withCheckedContinuation { (k: CheckedContinuation<NWConnection.DataTransferReport, Never>) in
            r.collect(queue: fila) { rep in k.resume(returning: rep) }
        }
    }
}

// ---------------------------------------------------------------- NetworkChannel

public class NetworkChannel<ApplicationProtocol>: CustomDebugStringConvertible, @unchecked Sendable where ApplicationProtocol: NetworkProtocolOptions {
    public enum State: Equatable, Sendable {
        case setup
        case waiting(NWError)
        case preparing
        case ready
        case failed(NWError)
        case cancelled

        public static func == (lhs: NetworkChannel<ApplicationProtocol>.State, rhs: NetworkChannel<ApplicationProtocol>.State) -> Bool {
            switch (lhs, rhs) {
            case (.setup, .setup), (.preparing, .preparing), (.ready, .ready), (.cancelled, .cancelled): return true
            case (.waiting(let x), .waiting(let y)), (.failed(let x), .failed(let y)): return x == y
            default: return false
            }
        }

        internal init(_ e: _NWEstadoCanal) {
            switch e {
            case .setup: self = .setup
            case .waiting(let x): self = .waiting(x)
            case .preparing: self = .preparing
            case .ready: self = .ready
            case .failed(let x): self = .failed(x)
            case .cancelled: self = .cancelled
            }
        }
    }

    internal let _bruto: _NWBruto
    internal let _protocolo: ApplicationProtocol
    internal let _id: String
    internal var _entregaEstado: _NWEntrega<NetworkChannel<ApplicationProtocol>.State>? = nil
    internal var _entregaCaminho: _NWEntrega<NWPath>? = nil
    internal var _entregaViavel: _NWEntrega<Bool>? = nil
    internal var _entregaMelhor: _NWEntrega<Bool>? = nil

    internal init(_bruto b: _NWBruto, protocolo: ApplicationProtocol) {
        _bruto = b
        _protocolo = protocolo
        _id = UUID().uuidString
        b.aoMudar = { [weak self] e in
            guard let self else { return }
            let h = self._bruto.lock.sync { self._entregaEstado }
            h?.enviar(State(e))
        }
        b.aoCaminho = { [weak self] p in
            guard let self else { return }
            let h = self._bruto.lock.sync { self._entregaCaminho }
            h?.enviar(p)
        }
        b.aoViavel = { [weak self] v in
            guard let self else { return }
            let h = self._bruto.lock.sync { self._entregaViavel }
            h?.enviar(v)
        }
        b.aoMelhor = { [weak self] v in
            guard let self else { return }
            let h = self._bruto.lock.sync { self._entregaMelhor }
            h?.enviar(v)
        }
    }

    public static func == (lhs: NetworkChannel<ApplicationProtocol>, rhs: NetworkChannel<ApplicationProtocol>) -> Bool { lhs === rhs }

    public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }

    public var id: String { _id }

    public var debugDescription: String { "[C \(_id)] \(_bruto.descricao) \(state)" }

    public var state: NetworkChannel<ApplicationProtocol>.State { State(_bruto.estadoAtual) }

    public var maximumDatagramSize: Int { _bruto.conexao?.maximumDatagramSize ?? 0 }

    public var parameters: NWParameters { _bruto.parametros }

    public func metadata(definition: NWProtocolDefinition) -> NWProtocolMetadata? {
        if let c = _bruto.conexao { return c.metadata(definition: definition) }
        return _bruto.grupo?.metadata(definition: definition)
    }

    public func establishmentReport() async throws -> NWConnection.EstablishmentReport {
        try await _bruto.relatorioEstabelecimento()
    }

    public func dataTransferReport() async throws -> NWConnection.DataTransferReport {
        try await _bruto.relatorioTransferencia()
    }

    /// o canal some: a conexão nw por baixo é cancelada, como no macOS
    deinit { _bruto.cancelar() }
}

extension NetworkChannel: Identifiable, Hashable {
    public typealias ID = String

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension NetworkChannel {
    internal func _metadados(_ ctx: NWConnection.ContentContext?, _ completo: Bool) throws -> ApplicationProtocol.Metadata {
        guard let m = ApplicationProtocol.Metadata.fromContentContext(context: ctx, isComplete: completo) else {
            throw NWError.posix(.EBADMSG)
        }
        return m
    }

    /// a próxima mensagem de um protocolo de mensagens: os que enquadram aqui (TLV, Coder, WebSocket, Framer) e os
    /// datagramas (uma mensagem nw por vez)
    internal func _proximaMensagem() async throws -> (Any, Any) {
        if let p = _protocolo as? _NWMensagens { return try await p._proxima(_bruto) }
        let (d, ctx, completo) = try await _bruto.receberMensagem()
        let md = try _metadados(ctx, completo)
        return (d, md)
    }

    internal func _instalarCaminho(_ e: _NWEntrega<NWPath>) { _bruto.lock.sync { _entregaCaminho = e } }
    internal func _instalarViavel(_ e: _NWEntrega<Bool>) { _bruto.lock.sync { _entregaViavel = e } }
    internal func _instalarMelhor(_ e: _NWEntrega<Bool>) { _bruto.lock.sync { _entregaMelhor = e } }
}

// ---------------------------------------------------------------- NetworkConnection

final public class NetworkConnection<ApplicationProtocol>: NetworkChannel<ApplicationProtocol>, @unchecked Sendable where ApplicationProtocol: NetworkProtocolOptions {
    final public var currentPath: NWPath? { _bruto.caminhoAtual }

    final public var localEndpoint: NWEndpoint? { _bruto.caminhoAtual?.localEndpoint }

    final public var remoteEndpoint: NWEndpoint? { _bruto.caminhoAtual?.remoteEndpoint ?? _bruto.destino }

    final public func tryNextEndpoint() { _bruto.conexao?.cancelCurrentEndpoint() }

    @discardableResult
    final public func onStateUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ state: NetworkChannel<ApplicationProtocol>.State) -> Void) -> Self {
        let e = _NWEntrega<NetworkChannel<ApplicationProtocol>.State> { [weak self] s in
            guard let self else { return }
            await handler(self, s)
        }
        _bruto.lock.sync { _entregaEstado = e }
        return self
    }
}

extension NetworkConnection {
    internal convenience init(_destino d: NWEndpoint, protocolo: ApplicationProtocol, parametros: NWParameters, multiplex: Bool) {
        let b: _NWBruto
        if multiplex {
            b = _NWBruto(grupo: NWConnectionGroup(with: NWMultiplexGroup(to: d), using: parametros), parametros: parametros, destino: d)
        } else {
            b = _NWBruto(conexao: NWConnection(to: d, using: parametros))
        }
        self.init(_bruto: b, protocolo: protocolo)
    }

    internal func _aoCaminho(_ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>, NWPath) -> Void) {
        _instalarCaminho(_NWEntrega<NWPath> { [weak self] p in
            guard let self else { return }
            await handler(self, p)
        })
    }

    internal func _aoViavel(_ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>, Bool) -> Void) {
        _instalarViavel(_NWEntrega<Bool> { [weak self] v in
            guard let self else { return }
            await handler(self, v)
        })
    }

    internal func _aoMelhor(_ handler: @escaping @isolated(any) @Sendable (NetworkConnection<ApplicationProtocol>, Bool) -> Void) {
        _instalarMelhor(_NWEntrega<Bool> { [weak self] v in
            guard let self else { return }
            await handler(self, v)
        })
    }

    /// cancela a conexão (fim do withNetworkConnection)
    internal func _encerrar() { _bruto.cancelar() }
}

extension NetworkConnection where ApplicationProtocol: OneToOneProtocol {
    convenience public init(to endpoint: NWEndpoint, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol) {
        let p = builder()
        self.init(_destino: endpoint, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: false)
    }

    convenience public init(to provider: any Connectable, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol) {
        let p = builder()
        self.init(_destino: provider.nw, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: false)
    }

    convenience public init(to endpoint: NWEndpoint, using builder: NWParametersBuilder<ApplicationProtocol>) {
        self.init(_destino: endpoint, protocolo: builder._topo, parametros: builder.parameters, multiplex: false)
    }

    convenience public init(to provider: any Connectable, using builder: NWParametersBuilder<ApplicationProtocol>) {
        self.init(_destino: provider.nw, protocolo: builder._topo, parametros: builder.parameters, multiplex: false)
    }
}

extension NetworkConnection where ApplicationProtocol: MultiplexProtocol {
    convenience public init(to endpoint: NWEndpoint, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol) {
        let p = builder()
        self.init(_destino: endpoint, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: true)
    }

    convenience public init(to provider: any Connectable, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol) {
        let p = builder()
        self.init(_destino: provider.nw, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: true)
    }

    convenience public init(to endpoint: NWEndpoint, using builder: NWParametersBuilder<ApplicationProtocol>) {
        self.init(_destino: endpoint, protocolo: builder._topo, parametros: builder.parameters, multiplex: true)
    }

    convenience public init(to provider: any Connectable, using builder: NWParametersBuilder<ApplicationProtocol>) {
        self.init(_destino: provider.nw, protocolo: builder._topo, parametros: builder.parameters, multiplex: true)
    }

    /// a conexão multiplexada começa aqui (ou na primeira abertura de fluxo)
    final public func start() -> Self {
        _bruto.iniciar()
        return self
    }
}

extension NetworkConnection where ApplicationProtocol: MultiplexProtocol {
    @discardableResult
    final public func onPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newPath: NWPath) -> Void) -> Self {
        _aoCaminho(handler)
        return self
    }

    @discardableResult
    final public func onViabilityUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newViable: Bool) -> Void) -> Self {
        _aoViavel(handler)
        return self
    }

    @discardableResult
    final public func onBetterPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newValue: Bool) -> Void) -> Self {
        _aoMelhor(handler)
        return self
    }
}

extension NetworkConnection where ApplicationProtocol: OneToOneProtocol {
    @discardableResult
    final public func onPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newPath: NWPath) -> Void) -> Self {
        _aoCaminho(handler)
        return self
    }

    @discardableResult
    final public func onViabilityUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newViable: Bool) -> Void) -> Self {
        _aoViavel(handler)
        return self
    }

    @discardableResult
    final public func onBetterPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: NetworkConnection<ApplicationProtocol>, _ newValue: Bool) -> Void) -> Self {
        _aoMelhor(handler)
        return self
    }
}

// ---------------------------------------------------------------- QUIC: fluxos e datagramas

extension QUIC {
    final public class Stream<ApplicationProtocol>: NetworkChannel<ApplicationProtocol>, @unchecked Sendable where ApplicationProtocol: NetworkProtocolOptions {
        final public let parent: NetworkConnection<QUIC>
        internal let _direcao: QUICStream.Directionality
        internal let _iniciador: QUICStream.Initiator

        internal init(parent: NetworkConnection<QUIC>, bruto: _NWBruto, protocolo: ApplicationProtocol,
                      direcao: QUICStream.Directionality, iniciador: QUICStream.Initiator) {
            self.parent = parent
            _direcao = direcao
            _iniciador = iniciador
            super.init(_bruto: bruto, protocolo: protocolo)
        }

        internal var _meta: NWProtocolQUIC.Metadata? {
            _bruto.conexao?.metadata(definition: NWProtocolQUIC.definition) as? NWProtocolQUIC.Metadata
        }

        final public var streamID: UInt64 { _meta?.streamIdentifier ?? 0 }

        final public var directionality: QUICStream.Directionality { _direcao }

        final public var initiator: QUICStream.Initiator { _iniciador }

        final public var streamApplicationErrorCode: UInt64 {
            get { _meta?.streamApplicationErrorCode ?? 0 }
            set { if let m = _meta { m.streamApplicationErrorCode = newValue } }
        }
    }

    final public class Datagrams<ApplicationProtocol>: NetworkChannel<ApplicationProtocol>, @unchecked Sendable where ApplicationProtocol: NetworkProtocolOptions {
        final public let parent: NetworkConnection<QUIC>

        internal init(parent: NetworkConnection<QUIC>, bruto: _NWBruto, protocolo: ApplicationProtocol) {
            self.parent = parent
            super.init(_bruto: bruto, protocolo: protocolo)
        }
    }
}

/// objeto nw vivo pelo processo inteiro: a alça "sem sessão" não pode apontar para um objeto já liberado
internal let _nwMetadadoSemSessao: nw_protocol_metadata_t = nw_ip_create_metadata()

extension NetworkConnection where ApplicationProtocol == QUIC {
    internal var _quicMeta: NWProtocolQUIC.Metadata? {
        metadata(definition: NWProtocolQUIC.definition) as? NWProtocolQUIC.Metadata
    }

    /// sem sessão QUIC (o libSystem do mOS não tem esse transporte), a alça é um objeto nw que os
    /// sec_protocol_metadata_* tratam como "sem sessão" (NWProtocols.swift, _nwSecHandle)
    final public var securityProtocolMetadata: sec_protocol_metadata_t {
        if let m = _quicMeta { return m.securityProtocolMetadata }
        return _nwSecHandle(_nwMetadadoSemSessao, as: sec_protocol_metadata_t.self)
    }

    final public var negotiatedALPN: String? { _quicMeta?.negotiatedALPN }

    final public var remoteIdleTimeout: Int { _quicMeta?.remoteIdleTimeout ?? 0 }

    final public var applicationError: NWProtocolQUIC.ApplicationError {
        get { _quicMeta?.applicationError ?? NWProtocolQUIC.ApplicationError(code: 0) }
        set { if let m = _quicMeta { m.applicationError = newValue } }
    }

    final public var remoteMaxStreamsUnidirectional: Int { _quicMeta?.remoteMaxStreamsUnidirectional ?? 0 }

    final public var remoteMaxStreamsBidirectional: Int { _quicMeta?.remoteMaxStreamsBidirectional ?? 0 }

    final public var usableDatagramFrameSize: Int { _quicMeta?.usableDatagramFrameSize ?? 0 }

    final public var keepalive: NWProtocolQUIC.Metadata.KeepAliveBehavior {
        get { _quicMeta?.keepAlive ?? .off }
        set { if let m = _quicMeta { m.keepAlive = newValue } }
    }

    /// um fluxo (ou o canal de datagramas) tirado do grupo multiplexado
    internal func _abrirFluxo(_ d: QUICStream.Directionality, datagrama: Bool) async throws -> _NWBruto {
        try await _bruto.esperarPronto()
        guard let g = _bruto.grupo else { throw NWError.posix(.ENOTCONN) }
        let o = NWProtocolQUIC.Options()
        o.direction = d == .unidirectional ? .unidirectional : .bidirectional
        o.isDatagram = datagrama
        // sem transporte QUIC no libSystem não sai fluxo do grupo: protocolo não suportado
        guard let c = g.extract(connectionTo: nil, using: o) else { throw NWError.posix(.EPROTONOSUPPORT) }
        return _NWBruto(conexao: c)
    }

    final public func openStream(directionality: QUICStream.Directionality = .bidirectional) async throws -> QUIC.Stream<QUICStream> {
        let b = try await _abrirFluxo(directionality, datagrama: false)
        return QUIC.Stream<QUICStream>(parent: self, bruto: b, protocolo: QUICStream(), direcao: directionality, iniciador: .client)
    }

    final public func openStream<NewApplicationProtocol>(directionality: QUICStream.Directionality = .bidirectional, @ProtocolStackBuilder<NewApplicationProtocol> _ prepending: (QUICStream) -> NewApplicationProtocol) async throws -> QUIC.Stream<NewApplicationProtocol> where NewApplicationProtocol: OneToOneProtocol {
        let p = prepending(QUICStream())
        let b = try await _abrirFluxo(directionality, datagrama: false)
        return QUIC.Stream<NewApplicationProtocol>(parent: self, bruto: b, protocolo: p, direcao: directionality, iniciador: .client)
    }

    final public var datagrams: QUIC.Datagrams<QUICDatagram> {
        get async throws {
            let b = try await _abrirFluxo(.bidirectional, datagrama: true)
            return QUIC.Datagrams<QUICDatagram>(parent: self, bruto: b, protocolo: QUICDatagram())
        }
    }

    final public func inboundStreams(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (QUIC.Stream<QUICStream>) async throws -> Void) async throws {
        try await _fluxosEntrada({ (s: QUICStream) -> QUICStream in s }, handler)
    }

    final public func inboundStreams<NewApplicationProtocol>(@ProtocolStackBuilder<NewApplicationProtocol> prepending: @escaping (QUICStream) -> NewApplicationProtocol, @_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (QUIC.Stream<NewApplicationProtocol>) async throws -> Void) async throws where NewApplicationProtocol: OneToOneProtocol {
        try await _fluxosEntrada(prepending, handler)
    }

    /// os fluxos abertos pelo outro lado, um handler por fluxo; termina quando a conexão termina
    internal func _fluxosEntrada<N: NetworkProtocolOptions>(_ preparar: @escaping (QUICStream) -> N, _ handler: @escaping @isolated(any) @Sendable (QUIC.Stream<N>) async throws -> Void) async throws {
        try await _bruto.esperarPronto()
        guard let g = _bruto.grupo else { throw NWError.posix(.ENOTCONN) }
        let (fluxo, cont) = AsyncStream.makeStream(of: NWConnection.self)
        g.newConnectionHandler = { c in cont.yield(c) }
        _bruto.quandoTerminar { cont.finish() }
        await withTaskCancellationHandler {
            await withTaskGroup(of: Void.self) { tarefas in
                for await c in fluxo {
                    let s = QUIC.Stream<N>(parent: self, bruto: _NWBruto(conexao: c), protocolo: preparar(QUICStream()),
                                           direcao: .bidirectional, iniciador: .server)
                    tarefas.addTask {
                        do { try await handler(s) } catch { s._bruto.cancelar() }
                    }
                }
            }
        } onCancel: {
            cont.finish()
        }
        if case .failed(let e) = _bruto.estadoAtual { throw e }
    }
}

// ---------------------------------------------------------------- envio e recebimento

extension NetworkChannel where ApplicationProtocol: StreamProtocol {
    public func send<Content>(_ content: Content, endOfStream: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let ctx = _nwContexto(builder(), final: endOfStream)
        try await _bruto.enviar(Data(content), ctx, completo: true)
    }

    public func send<Value>(_ value: Value, endOfStream: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Value: NetworkFixedWidthInteger {
        let ctx = _nwContexto(builder(), final: endOfStream)
        try await _bruto.enviar(_nwBytesDeRede(value), ctx, completo: true)
    }

    public func sendIdempotent<Content>(_ content: Content, endOfStream: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) where Content: DataProtocol {
        _bruto.enviarIdempotente(Data(content), _nwContexto(builder(), final: endOfStream), completo: true)
    }

    public func sendIdempotent<Value>(_ value: Value, endOfStream: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) where Value: NetworkFixedWidthInteger {
        _bruto.enviarIdempotente(_nwBytesDeRede(value), _nwContexto(builder(), final: endOfStream), completo: true)
    }

    public func receive(atLeast: Int = 1, atMost: Int) async throws -> ApplicationProtocol.Message<Data> {
        let (d, ctx, completo) = try await _bruto.receber(min: atLeast, max: atMost)
        let md = try _metadados(ctx, completo)
        return (content: d, metadata: md)
    }

    public func receive(exactly: Int) async throws -> ApplicationProtocol.Message<Data> {
        let (d, ctx, completo) = try await _bruto.receberExato(exactly)
        let md = try _metadados(ctx, completo)
        return (content: d, metadata: md)
    }

    /// o inteiro vem em ordem de rede (big-endian)
    public func receive<Value>(as type: Value.Type) async throws -> ApplicationProtocol.Message<Value> where Value: NetworkFixedWidthInteger {
        let (d, ctx, completo) = try await _bruto.receberExato(MemoryLayout<Value>.size)
        let md = try _metadados(ctx, completo)
        return (content: _nwInteiroDeRede(d, as: Value.self), metadata: md)
    }
}

extension NetworkChannel where ApplicationProtocol: DatagramProtocol {
    public func send<Content>(_ content: Content, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let ctx = _nwContexto(builder(), final: false)
        try await _bruto.enviar(Data(content), ctx, completo: true)
    }

    public func receive() async throws -> ApplicationProtocol.Message<Data> {
        let (d, ctx, completo) = try await _bruto.receberMensagem()
        let md = try _metadados(ctx, completo)
        return (content: d, metadata: md)
    }
}

extension WebSocket {
    internal static func _contexto(_ op: NWProtocolWebSocket.Opcode, _ outros: [NWProtocolMetadata],
                                   fechamento: NWProtocolWebSocket.CloseCode? = nil) -> NWConnection.ContentContext {
        Metadata(opcode: op, closeCode: fechamento, isComplete: true, lastMessage: op == .close, other: outros).toContentContext()
    }
}

extension NetworkChannel where ApplicationProtocol == WebSocket {
    public func send(_ content: String, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws {
        let ctx = WebSocket._contexto(.text, builder())
        try await _bruto.enviar(Data(content.utf8), ctx, completo: true)
    }

    public func sendIdempotent(_ content: String, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) {
        _bruto.enviarIdempotente(Data(content.utf8), WebSocket._contexto(.text, builder()), completo: true)
    }

    public func send<Content>(_ content: Content, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let ctx = WebSocket._contexto(.binary, builder())
        try await _bruto.enviar(Data(content), ctx, completo: true)
    }

    public func sendIdempotent<Content>(_ content: Content, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) where Content: DataProtocol {
        _bruto.enviarIdempotente(Data(content), WebSocket._contexto(.binary, builder()), completo: true)
    }

    /// uma mensagem de texto em partes: a primeira sai aqui, o handler manda o resto e marca a última
    public func startSend(_ content: String, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}, handler: (_ send: (_ content: String, _ isComplete: Bool) async throws -> Void) async throws -> Void) async throws {
        let ctx = WebSocket._contexto(.text, builder())
        try await _bruto.enviar(Data(content.utf8), ctx, completo: false)
        try await handler { (parte: String, completo: Bool) in
            try await self._bruto.enviar(Data(parte.utf8), ctx, completo: completo)
        }
    }

    public func startSend<Content>(_ content: Content, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}, handler: (_ send: (_ content: Content, _ isComplete: Bool) async throws -> Void) async throws -> Void) async throws where Content: DataProtocol {
        let ctx = WebSocket._contexto(.binary, builder())
        try await _bruto.enviar(Data(content), ctx, completo: false)
        try await handler { (parte: Content, completo: Bool) in
            try await self._bruto.enviar(Data(parte), ctx, completo: completo)
        }
    }

    /// o quadro de ping sai quando o envio termina (o libSystem não avisa o pong: nw_ws_metadata_set_pong_handler)
    public func ping<Content>(_ content: Content? = nil, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let ctx = WebSocket._contexto(.ping, builder())
        try await _bruto.enviar(content.map { Data($0) }, ctx, completo: true)
    }

    public func pong<Content>(_ content: Content? = nil, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let ctx = WebSocket._contexto(.pong, builder())
        try await _bruto.enviar(content.map { Data($0) }, ctx, completo: true)
    }

    /// o quadro de fechamento leva o código e o motivo em UTF-8
    public func close(code: NWProtocolWebSocket.CloseCode = .protocolCode(.normalClosure), reason: String? = nil, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws {
        let ctx = WebSocket._contexto(.close, builder(), fechamento: code)
        try await _bruto.enviar(reason.map { Data($0.utf8) }, ctx, completo: true)
    }

    public func receive() async throws -> ApplicationProtocol.Message<Data> {
        let (d, ctx, completo) = try await _bruto.receberMensagem()
        let md = try _metadados(ctx, completo)
        return (content: d, metadata: md)
    }

    /// uma mensagem em partes: o handler lê pedaços de `atLeast` a `atMost` bytes
    public func startReceive(_ handler: (_ receive: (_ atLeast: Int, _ atMost: Int) async throws -> ApplicationProtocol.Message<Data>) async throws -> Void) async throws {
        try await handler { (minimo: Int, maximo: Int) in
            let (d, ctx, completo) = try await self._bruto.receber(min: minimo, max: maximo)
            let md = try self._metadados(ctx, completo)
            return (content: d, metadata: md)
        }
    }
}

extension NetworkChannel where ApplicationProtocol == TLV {
    public func send<Content>(_ content: Content, type: Int, lastMessage: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where Content: DataProtocol {
        let q = _protocolo._quadro(Data(content), tipo: type)
        try await _bruto.enviar(q, _nwContexto(builder(), final: lastMessage), completo: true)
    }

    public func sendIdempotent<Content>(_ content: Content, type: Int, lastMessage: Bool = false, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) where Content: DataProtocol {
        let q = _protocolo._quadro(Data(content), tipo: type)
        _bruto.enviarIdempotente(q, _nwContexto(builder(), final: lastMessage), completo: true)
    }

    public func receive() async throws -> ApplicationProtocol.Message<Data> {
        let (c, m) = try await _protocolo._receberTLV(_bruto)
        return (content: c, metadata: m)
    }
}

extension NetworkChannel {
    public func send<Sending, Receiving, CoderType>(_ content: Sending, @ProtocolMetadataBuilder metadata builder: () -> [NWProtocolMetadata] = {[]}) async throws where ApplicationProtocol == Coder<Sending, Receiving, CoderType>, Sending: Encodable, Receiving: Decodable, CoderType: NetworkCoder {
        let ctx = _nwContexto(builder(), final: false)
        let q = try _protocolo._quadro(content)
        try await _bruto.enviar(q, ctx, completo: true)
    }

    public func receive<Sending, Receiving, CoderType>() async throws -> ApplicationProtocol.Message<Receiving> where ApplicationProtocol == Coder<Sending, Receiving, CoderType>, Sending: Encodable, Receiving: Decodable, CoderType: NetworkCoder {
        let (v, m) = try await _protocolo._receberValor(_bruto)
        return (content: v, metadata: m)
    }
}

extension NetworkChannel {
    public func send<T>(_ content: Data, lastMessage: Bool = false, metadata: NWProtocolFramer.Message? = nil, @ProtocolMetadataBuilder other builder: () -> [NWProtocolMetadata] = {[]}) async throws where ApplicationProtocol == Framer<T>, T: FramerProtocol {
        let msg = metadata ?? NWProtocolFramer.Message(definition: T.definition)
        let ctx = Framer<T>.Metadata(framer: msg, isComplete: true, lastMessage: lastMessage, other: builder()).toContentContext()
        try await _bruto.enviar(content, ctx, completo: true)
    }

    public func receive<T>() async throws -> ApplicationProtocol.Message<Data> where ApplicationProtocol == Framer<T>, T: FramerProtocol {
        let (d, ctx, completo) = try await _bruto.receberMensagem()
        let md = try _metadados(ctx, completo)
        return (content: d, metadata: md)
    }
}

extension NetworkChannel where ApplicationProtocol: MessageProtocol {
    /// uma mensagem por vez até o canal ser cancelado (fim normal) ou falhar (o erro)
    public var messages: AsyncThrowingStream<ApplicationProtocol.Message<ApplicationProtocol.ContentType>, any Error> {
        AsyncThrowingStream(unfolding: { [self] () async throws -> ApplicationProtocol.Message<ApplicationProtocol.ContentType>? in
            let par: (Any, Any)
            do {
                par = try await self._proximaMensagem()
            } catch {
                if case .cancelled = self._bruto.estadoAtual { return nil }
                throw error
            }
            guard let conteudo = par.0 as? ApplicationProtocol.ContentType, let md = par.1 as? ApplicationProtocol.Metadata else {
                throw NWError.posix(.EBADMSG)
            }
            return (content: conteudo, metadata: md)
        })
    }
}

extension NetworkChannel where ApplicationProtocol == QUICStream {
    @discardableResult
    public func onPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: Self, _ newPath: NWPath) -> Void) -> Self {
        _instalarCaminho(_NWEntrega<NWPath> { [weak self] p in
            guard let self else { return }
            await handler(self, p)
        })
        return self
    }

    @discardableResult
    public func onViabilityUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: Self, _ newViable: Bool) -> Void) -> Self {
        _instalarViavel(_NWEntrega<Bool> { [weak self] v in
            guard let self else { return }
            await handler(self, v)
        })
        return self
    }

    @discardableResult
    public func onBetterPathUpdate(@_inheritActorContext _ handler: @escaping @isolated(any) @Sendable (_ connection: Self, _ newValue: Bool) -> Void) -> Self {
        _instalarMelhor(_NWEntrega<Bool> { [weak self] v in
            guard let self else { return }
            await handler(self, v)
        })
        return self
    }
}

// ---------------------------------------------------------------- enquadramento das mensagens

/// os protocolos de mensagem que se leem aqui (o `messages` usa)
internal protocol _NWMensagens {
    func _proxima(_ b: _NWBruto) async throws -> (Any, Any)
}

extension TLV: _NWMensagens {
    internal func _quadro(_ conteudo: Data, tipo: Int) -> Data {
        var d = TLV._campo(UInt64(truncatingIfNeeded: tipo), bytes: _bytesTipo)
        d.append(TLV._campo(UInt64(conteudo.count), bytes: _bytesComprimento))
        d.append(conteudo)
        return d
    }

    internal func _receberTLV(_ b: _NWBruto) async throws -> (Data, TLV.Metadata) {
        let cabecalho = _bytesTipo + _bytesComprimento
        if _sobreFluxo {
            let (cab, ctx, fimCab) = try await b.receberExato(cabecalho)
            let tipo = TLV._ler(cab.prefix(_bytesTipo))
            let n = Int(clamping: TLV._ler(cab.suffix(_bytesComprimento)))
            var corpo = Data()
            var ultimoCtx = ctx
            var fim = fimCab
            if n > 0 {
                let r = try await b.receberExato(n)
                corpo = r.0
                ultimoCtx = r.1 ?? ctx
                fim = r.2
            }
            let md = Metadata(type: Int(truncatingIfNeeded: tipo), length: n, isComplete: true, lastMessage: fim, other: _nwOutros(ultimoCtx))
            return (corpo, md)
        }
        let (msg, ctx, completo) = try await b.receberMensagem()
        guard msg.count >= cabecalho else { throw NWError.posix(.EBADMSG) }
        let tipo = TLV._ler(msg.prefix(_bytesTipo))
        let n = Int(clamping: TLV._ler(msg.dropFirst(_bytesTipo).prefix(_bytesComprimento)))
        let corpo = Data(msg.dropFirst(cabecalho).prefix(n))
        let md = Metadata(type: Int(truncatingIfNeeded: tipo), length: n, isComplete: completo, lastMessage: ctx?.isFinal ?? false, other: _nwOutros(ctx))
        return (corpo, md)
    }

    internal func _proxima(_ b: _NWBruto) async throws -> (Any, Any) {
        let (c, m) = try await _receberTLV(b)
        return (c, m)
    }
}

extension Coder: _NWMensagens {
    internal func _quadro(_ v: Sending) throws -> Data {
        let corpo = try _coder.makeEncoder().encode(v)
        if !_sobreFluxo { return corpo }
        var d = TLV._campo(UInt64(corpo.count), bytes: 4)
        d.append(corpo)
        return d
    }

    internal func _receberValor(_ b: _NWBruto) async throws -> (Receiving, Coder<Sending, Receiving, CoderType>.Metadata) {
        let r: (Data, NWConnection.ContentContext?, Bool)
        let completo: Bool
        let ultima: Bool
        if _sobreFluxo {
            let cab = try await b.receberExato(4)
            r = try await b.receberExato(Int(clamping: TLV._ler(cab.0)))
            completo = true
            ultima = r.2 || cab.2
        } else {
            r = try await b.receberMensagem()
            completo = r.2
            ultima = r.1?.isFinal ?? false
        }
        let valor = try _coder.makeDecoder().decode(Receiving.self, from: r.0)
        return (valor, Metadata(isComplete: completo, lastMessage: ultima, other: _nwOutros(r.1)))
    }

    internal func _proxima(_ b: _NWBruto) async throws -> (Any, Any) {
        let (v, m) = try await _receberValor(b)
        return (v, m)
    }
}

extension WebSocket: _NWMensagens {
    internal func _proxima(_ b: _NWBruto) async throws -> (Any, Any) {
        let (d, ctx, completo) = try await b.receberMensagem()
        guard let m = WebSocket.Metadata.fromContentContext(context: ctx, isComplete: completo) else { throw NWError.posix(.EBADMSG) }
        return (d, m)
    }
}

extension Framer: _NWMensagens {
    internal func _proxima(_ b: _NWBruto) async throws -> (Any, Any) {
        let (d, ctx, completo) = try await b.receberMensagem()
        guard let m = Framer<T>.Metadata.fromContentContext(context: ctx, isComplete: completo) else { throw NWError.posix(.EBADMSG) }
        return (d, m)
    }
}

// ---------------------------------------------------------------- withNetworkConnection

/// a conexão vive só durante o handler e é cancelada no fim
nonisolated(nonsending) public func withNetworkConnection<ApplicationProtocol>(to endpoint: NWEndpoint, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol, _ handler: (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws where ApplicationProtocol: OneToOneProtocol {
    let p = builder()
    let c = NetworkConnection<ApplicationProtocol>(_destino: endpoint, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: false)
    defer { c._encerrar() }
    try await handler(c)
}

nonisolated(nonsending) public func withNetworkConnection<ApplicationProtocol>(to endpoint: NWEndpoint, using builder: NWParametersBuilder<ApplicationProtocol>, _ handler: (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws where ApplicationProtocol: OneToOneProtocol {
    let c = NetworkConnection<ApplicationProtocol>(_destino: endpoint, protocolo: builder._topo, parametros: builder.parameters, multiplex: false)
    defer { c._encerrar() }
    try await handler(c)
}

nonisolated(nonsending) public func withNetworkConnection<ApplicationProtocol>(to endpoint: NWEndpoint, @ProtocolStackBuilder<ApplicationProtocol> using builder: () -> ApplicationProtocol, _ handler: (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws where ApplicationProtocol: MultiplexProtocol {
    let p = builder()
    let c = NetworkConnection<ApplicationProtocol>(_destino: endpoint, protocolo: p, parametros: _NWMontagem.parametros(de: p, iniciais: nil), multiplex: true)
    defer { c._encerrar() }
    try await handler(c)
}

nonisolated(nonsending) public func withNetworkConnection<ApplicationProtocol>(to endpoint: NWEndpoint, using builder: NWParametersBuilder<ApplicationProtocol>, _ handler: (NetworkConnection<ApplicationProtocol>) async throws -> Void) async throws where ApplicationProtocol: MultiplexProtocol {
    let c = NetworkConnection<ApplicationProtocol>(_destino: endpoint, protocolo: builder._topo, parametros: builder.parameters, multiplex: true)
    defer { c._encerrar() }
    try await handler(c)
}
