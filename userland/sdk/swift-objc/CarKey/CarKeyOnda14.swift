// mOS — overlay Swift do CarKey (onda 14): o controle remoto da chave digital do carro (CarKeyRemoteControl e a
// sessão, os relatórios do veículo, as ações de entrada sem chave e os identificadores), com as declarações do
// CarKey.swiftinterface do MacOSX.sdk. A chave do carro mora no elemento seguro e fala com o veículo pelo serviço
// seserviced; o mOS não tem nenhum dos dois. O comportamento segue o medido no CarKey do Mac (macOS 27.2, sem chave):
//  - CarKeyRemoteControl.start(delegate:subscriptionRange:with:), registerForLaunchOnCarKeyEvent() e
//    unregisterForLaunchOnCarKeyEvent() lançam CarKeyErrorCode.FeatureNotSupported;
//  - o CarKeyErrorCode vira NSError do domínio "CarKey.CarKeyErrorCode" com o código = posição do caso
//    (FeatureNotSupported = 12), sem descrição localizada própria (o enum só conforma a Error).
// A sessão e os pedidos de execução só nascem de uma sessão aberta pelo serviço; o código deles abaixo segue o que a
// documentação descreve (sessão encerrada lança SessionNotActive, veículo desconhecido lança VehicleNotFound...).
import Foundation

// ---------------------------------------------------------------- erros

public enum CarKeyErrorCode: Error {
    case Internal
    case VehicleNotConnected
    case AnotherRequestInProgress
    case SessionNotActive
    case FunctionUnknown
    case SecurityViolation
    case VehicleNotFound
    case MessageTooLong
    case RequestTimedOut
    case EnduringRequestUsingEventMethod
    case RequestNotInProgress
    case ClientInBackground
    case FeatureNotSupported
}

extension CarKeyErrorCode: Equatable {}
extension CarKeyErrorCode: Hashable {}

// ---------------------------------------------------------------- identificadores

public struct FunctionIdentifier: RawRepresentable, Hashable {
    public let rawValue: Int
    public init(_ rawValue: Int) { self.rawValue = rawValue }
    public init(rawValue: Int) { self.rawValue = rawValue }
    public typealias RawValue = Int
}

public struct ActionIdentifier: RawRepresentable, Hashable {
    public let rawValue: Int
    public init(_ rawValue: Int) { self.rawValue = rawValue }
    public init(rawValue: Int) { self.rawValue = rawValue }
    public typealias RawValue = Int
}

public struct ExecutionStatus: RawRepresentable, Sendable {
    public let rawValue: Int
    public init(_ rawValue: Int) { self.rawValue = rawValue }
    public init(rawValue: Int) { self.rawValue = rawValue }
    public typealias RawValue = Int
}

public struct FunctionStatus: RawRepresentable, Hashable {
    public let rawValue: Int
    public init(_ rawValue: Int) { self.rawValue = rawValue }
    public init(rawValue: Int) { self.rawValue = rawValue }
    public typealias RawValue = Int
}

// ---------------------------------------------------------------- relatório do veículo

public struct VehicleReport {
    public let identifier: String
    internal var _conectado: Bool
    /// estado e dados proprietários de cada função que o veículo anunciou (na ordem do anúncio)
    internal var _funcoes: [(funcao: FunctionIdentifier, estado: FunctionStatus?, dados: Data?)]

    internal init(identifier: String, conectado: Bool,
                  funcoes: [(funcao: FunctionIdentifier, estado: FunctionStatus?, dados: Data?)]) {
        self.identifier = identifier
        _conectado = conectado
        _funcoes = funcoes
    }

    public var isConnected: Bool { _conectado }

    public var supportedFunctions: [FunctionIdentifier] { _funcoes.map { $0.funcao } }

    /// o estado de uma função que o veículo suporta; uma função que ele não anunciou é FunctionUnknown
    public func status(for function: FunctionIdentifier) throws -> FunctionStatus? {
        guard let f = _funcoes.first(where: { $0.funcao == function }) else { throw CarKeyErrorCode.FunctionUnknown }
        return f.estado
    }

    public func proprietaryData(for function: FunctionIdentifier) throws -> Data? {
        guard let f = _funcoes.first(where: { $0.funcao == function }) else { throw CarKeyErrorCode.FunctionUnknown }
        return f.dados
    }
}

// ---------------------------------------------------------------- resultado de um pedido

/// o resultado que o veículo devolve a um pedido: guardado até alguém esperar por ele (results())
internal final class _CKResultado: @unchecked Sendable {
    private let trava = _CKTrava()
    private var valor: Result<ExecutionStatus, CarKeyErrorCode>?
    private var esperando: [CheckedContinuation<ExecutionStatus, Error>] = []

    init(_ valor: Result<ExecutionStatus, CarKeyErrorCode>? = nil) { self.valor = valor }

    var pronto: Bool { trava.lock(); defer { trava.unlock() }; return valor != nil }

    func cumprir(_ r: Result<ExecutionStatus, CarKeyErrorCode>) {
        trava.lock()
        guard valor == nil else { trava.unlock(); return }
        valor = r
        let fila = esperando
        esperando = []
        trava.unlock()
        for c in fila { c.resume(with: r.mapError { $0 as Error }) }
    }

    func esperar() async throws -> ExecutionStatus {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<ExecutionStatus, Error>) in
            trava.lock()
            if let v = valor { trava.unlock(); c.resume(with: v.mapError { $0 as Error }); return }
            esperando.append(c)
            trava.unlock()
        }
    }
}

// ---------------------------------------------------------------- ações

public struct RemoteKeylessEntryAction {
    public let functionID: FunctionIdentifier
    public let actionID: ActionIdentifier
    public let recipientVehicleID: String

    public init(functionID: FunctionIdentifier, actionID: ActionIdentifier, vehicleID: String) {
        self.functionID = functionID
        self.actionID = actionID
        recipientVehicleID = vehicleID
    }

    final public class ExecutionRequest: Sendable {
        internal let _resultado: _CKResultado
        internal init(_ resultado: _CKResultado) { _resultado = resultado }

        final public func results() async throws -> ExecutionStatus { try await _resultado.esperar() }

        @objc deinit {}
    }
}

public struct RemoteKeylessEntryConfigurableEnduringAction {
    public let functionID: FunctionIdentifier
    public let actionID: ActionIdentifier
    public let recipientVehicleID: String

    public init(functionID: FunctionIdentifier, actionID: ActionIdentifier, vehicleID: String) {
        self.functionID = functionID
        self.actionID = actionID
        recipientVehicleID = vehicleID
    }

    @objc final public class EnduringExecutionRequest: NSObject {
        internal let _resultado: _CKResultado
        internal let _estrategia: CarKeyRemoteControlSession.ContinuationStrategy
        private let _fluxo: AsyncStream<Event>
        private let _fonte: AsyncStream<Event>.Continuation
        private let _trava = _CKTrava()
        private var _parado = false
        private var _usouFluxo = false

        internal init(_ resultado: _CKResultado, estrategia: CarKeyRemoteControlSession.ContinuationStrategy) {
            _resultado = resultado
            _estrategia = estrategia
            var fonte: AsyncStream<Event>.Continuation!
            _fluxo = AsyncStream<Event> { fonte = $0 }
            _fonte = fonte
            super.init()
        }

        /// os pedidos de continuação do veículo; com a estratégia automática o próprio pedido os confirma e o
        /// fluxo não recebe nada
        final public var eventStream: AsyncStream<Event> {
            _trava.lock()
            _usouFluxo = true
            _trava.unlock()
            return _fluxo
        }

        /// esperar o resultado de um pedido cujos eventos estão sendo lidos pelo fluxo é erro
        final public func results() async throws -> ExecutionStatus {
            _trava.lock()
            let porEvento = _usouFluxo && _estrategia == .manual
            _trava.unlock()
            if porEvento { throw CarKeyErrorCode.EnduringRequestUsingEventMethod }
            return try await _resultado.esperar()
        }

        final public func stop() throws {
            _trava.lock()
            if _parado || _resultado.pronto { _trava.unlock(); throw CarKeyErrorCode.RequestNotInProgress }
            _parado = true
            _trava.unlock()
            _fonte.finish()
            _resultado.cumprir(.failure(.RequestNotInProgress))
        }

        internal var _emAndamento: Bool {
            _trava.lock(); defer { _trava.unlock() }
            return !_parado && !_resultado.pronto
        }

        /// um pedido de continuação que o veículo mandou durante a ação
        internal func _receber(_ dados: Data?) {
            if _estrategia == .automatic { return }
            _fonte.yield(.receivedContinuationRequest(ContinuationRequest(data: dados, pedido: self)))
        }

        public struct ContinuationRequest {
            public let data: Data?
            internal weak var _pedido: EnduringExecutionRequest?

            internal init(data: Data?, pedido: EnduringExecutionRequest) {
                self.data = data
                _pedido = pedido
            }

            /// confirmar uma continuação de um pedido que já terminou (ou foi parado) é RequestNotInProgress
            public func confirm(_ data: Data? = nil) throws {
                guard let p = _pedido, p._emAndamento else { throw CarKeyErrorCode.RequestNotInProgress }
                _ = data
            }
        }

        public enum Event {
            case receivedContinuationRequest(_: ContinuationRequest)
        }

        @objc deinit { _fonte.finish() }
    }
}

public struct RemoteKeylessEntryEnduringAction {
    public let functionID: FunctionIdentifier
    public let actionID: ActionIdentifier
    public let recipientVehicleID: String

    public init(functionID: FunctionIdentifier, actionID: ActionIdentifier, vehicleID: String) {
        self.functionID = functionID
        self.actionID = actionID
        recipientVehicleID = vehicleID
    }

    final public class EnduringExecutionRequest {
        internal let _resultado: _CKResultado
        internal init(_ resultado: _CKResultado) { _resultado = resultado }

        final public func results() async throws -> ExecutionStatus { try await _resultado.esperar() }

        final public func stop() throws {
            if _resultado.pronto { throw CarKeyErrorCode.RequestNotInProgress }
            _resultado.cumprir(.failure(.RequestNotInProgress))
        }

        @objc deinit {}
    }
}

// ---------------------------------------------------------------- delegado

public protocol CarKeyRemoteControlSessionDelegate {
    func remoteControlSession(_ session: CarKeyRemoteControlSession, didInvalidateWithError: CarKeyErrorCode)
    func remoteControlSession(_ session: CarKeyRemoteControlSession, didCreateKey keyID: String, forVehicle vehicleID: String)
    func remoteControlSession(_ session: CarKeyRemoteControlSession, vehicleDidUpdateReport: VehicleReport)
    func remoteControlSession(_ session: CarKeyRemoteControlSession, didReceivePassthroughData: Data, fromVehicle vehicleID: String)
}

extension CarKeyRemoteControlSessionDelegate {
    /// a criação de uma chave nova é opcional para o delegado
    public func remoteControlSession(_ session: CarKeyRemoteControlSession, didCreateKey keyID: String, forVehicle vehicleID: String) {}
}

// ---------------------------------------------------------------- controle remoto

open class CarKeyRemoteControl {
    internal init() {}

    /// abre uma sessão com as chaves de carro do aparelho; sem elemento seguro nem o serviço de chaves no mOS, como
    /// num Mac sem chave de carro, é FeatureNotSupported
    open class func start(delegate: any CarKeyRemoteControlSessionDelegate,
                          subscriptionRange subscriptionFunctionIDRange: ClosedRange<Int>? = nil,
                          with delegateCallbackQueue: DispatchQueue? = nil) async throws -> CarKeyRemoteControlSession {
        _ = (delegate, subscriptionFunctionIDRange, delegateCallbackQueue)
        throw CarKeyErrorCode.FeatureNotSupported
    }

    /// pedir ao sistema para abrir o app num evento da chave do carro: o mesmo serviço, o mesmo erro
    open class func registerForLaunchOnCarKeyEvent() throws { throw CarKeyErrorCode.FeatureNotSupported }

    open class func unregisterForLaunchOnCarKeyEvent() throws { throw CarKeyErrorCode.FeatureNotSupported }

    @objc deinit {}
}

// ---------------------------------------------------------------- sessão

open class CarKeyRemoteControlSession {
    internal let _delegado: any CarKeyRemoteControlSessionDelegate
    internal let _faixa: ClosedRange<Int>?
    internal let _fila: DispatchQueue
    private let _trava = _CKTrava()
    private var _ativa = true
    private var _relatorios: [VehicleReport]
    private var _emAndamento = false

    internal init(delegate: any CarKeyRemoteControlSessionDelegate, faixa: ClosedRange<Int>?, fila: DispatchQueue?,
                  relatorios: [VehicleReport]) {
        _delegado = delegate
        _faixa = faixa
        _fila = fila ?? DispatchQueue.main
        _relatorios = relatorios
    }

    public var vehicleReports: [VehicleReport] {
        get throws {
            _trava.lock(); defer { _trava.unlock() }
            guard _ativa else { throw CarKeyErrorCode.SessionNotActive }
            return _relatorios
        }
    }

    open func end() throws {
        _trava.lock()
        guard _ativa else { _trava.unlock(); throw CarKeyErrorCode.SessionNotActive }
        _ativa = false
        _trava.unlock()
    }

    /// confere a sessão, o veículo e a função antes de mandar uma ação; devolve o relatório do veículo
    private func _conferir(_ veiculo: String, _ funcao: FunctionIdentifier?) throws -> VehicleReport {
        _trava.lock(); defer { _trava.unlock() }
        guard _ativa else { throw CarKeyErrorCode.SessionNotActive }
        guard let r = _relatorios.first(where: { $0.identifier == veiculo }) else { throw CarKeyErrorCode.VehicleNotFound }
        guard r.isConnected else { throw CarKeyErrorCode.VehicleNotConnected }
        if let f = funcao {
            guard r.supportedFunctions.contains(f) else { throw CarKeyErrorCode.FunctionUnknown }
            if let faixa = _faixa, !faixa.contains(f.rawValue) { throw CarKeyErrorCode.FunctionUnknown }
        }
        return r
    }

    /// a ação vai ao veículo pelo canal do serviço de chaves; sem ele, o pedido termina com erro interno
    open func perform(_ action: RemoteKeylessEntryAction) throws -> RemoteKeylessEntryAction.ExecutionRequest {
        _ = try _conferir(action.recipientVehicleID, action.functionID)
        return .init(_CKResultado(.failure(.Internal)))
    }

    open func perform(_ enduringAction: RemoteKeylessEntryConfigurableEnduringAction,
                      continuationStrategy: CarKeyRemoteControlSession.ContinuationStrategy) throws
        -> RemoteKeylessEntryConfigurableEnduringAction.EnduringExecutionRequest {
        _ = try _conferir(enduringAction.recipientVehicleID, enduringAction.functionID)
        return .init(_CKResultado(.failure(.Internal)), estrategia: continuationStrategy)
    }

    open func perform(_ enduringAction: RemoteKeylessEntryEnduringAction) throws
        -> RemoteKeylessEntryEnduringAction.EnduringExecutionRequest {
        _ = try _conferir(enduringAction.recipientVehicleID, enduringAction.functionID)
        return .init(_CKResultado(.failure(.Internal)))
    }

    /// dados de passagem para o veículo: o mesmo canal; sem ele, Internal
    open func sendPassthroughData(_ passthroughData: Data, toVehicle vehicleID: String) throws {
        _ = try _conferir(vehicleID, nil)
        _ = passthroughData
        throw CarKeyErrorCode.Internal
    }

    /// a entrada passiva depende da chave do aparelho estar provisionada no veículo
    open func isPassiveEntryAvailable(forVehicle vehicleID: String) throws -> Bool {
        let r = try _conferir(vehicleID, nil)
        return r.isConnected && !r.supportedFunctions.isEmpty
    }

    /// a assinatura é feita pela chave do veículo dentro do elemento seguro, que o mOS não tem
    open func sign(data: Data, forVehicle vehicleID: String) throws -> CarKeyRemoteControlSession.Attestation {
        _ = try _conferir(vehicleID, nil)
        _ = data
        throw CarKeyErrorCode.FeatureNotSupported
    }

    public struct Attestation {
        public let appBundleIdentifier: String
        public let nonce: Data
        public let signedData: Data
        public let signature: Data
    }

    public enum ContinuationStrategy {
        case automatic
        case manual
    }

    @objc deinit {}
}

extension CarKeyRemoteControlSession.ContinuationStrategy: Equatable {}
extension CarKeyRemoteControlSession.ContinuationStrategy: Hashable {}

/// trava simples (pthread_mutex): o Foundation do mOS não traz o NSLock para os overlays
internal final class _CKTrava: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}
