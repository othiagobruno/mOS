// mOS — overlay Swift do ActivityKit, parte 2: Activity<Attributes> (os pedidos, a lista de atividades, o estado, o
// conteúdo, os tokens de push e as sequências de atualização), com as assinaturas do ActivityKit.swiftinterface do
// SDK; o código é do mOS.
//
// Sem onde apresentar Live Activities (veja ActivityKitOnda7Tipos.swift), todo request(...) lança
// ActivityAuthorizationError.unsupported, Activity.activities fica vazia e activityUpdates / pushToStartTokenUpdates
// não entregam nada até a tarefa ser cancelada. O ciclo de vida de uma Activity (update, end, a política de saída e
// as sequências de estado e de conteúdo) é de verdade, para quando houver onde apresentá-la.
import Foundation
import Dispatch

/// o limite documentado para atributos + conteúdo de uma Live Activity
internal let _akLimiteBytes = 4096

/// o sistema tira da tela uma atividade encerrada com a política padrão em no máximo quatro horas
internal let _akSaidaPadrao: TimeInterval = 4 * 3600

// MARK: - Activity

/// Uma Live Activity do app.
public class Activity<Attributes>: Identifiable where Attributes: ActivityAttributes {
    public typealias ContentState = Attributes.ContentState
    public typealias ID = String

    final public let id: String
    final public let attributes: Attributes
    internal let _vida: _AKVida<Attributes.ContentState>

    internal init(_id: String, attributes: Attributes, conteudo: ActivityContent<Attributes.ContentState>, inicio: Date) {
        self.id = _id
        self.attributes = attributes
        self._vida = _AKVida(conteudo, inicio: inicio)
    }

    // MARK: pedidos

    @available(*, deprecated, message: "Use request(attributes:content:pushType:) instead")
    public static func request(attributes: Attributes, contentState: Activity<Attributes>.ContentState, pushType: PushType? = nil) throws -> Activity<Attributes> {
        try _solicitar(attributes, ActivityContent(state: contentState, staleDate: nil), pushType, .standard, nil, Date())
    }

    public static func request(attributes: Attributes, content: ActivityContent<Activity<Attributes>.ContentState>, pushType: PushType? = nil) throws -> Activity<Attributes> {
        try _solicitar(attributes, content, pushType, .standard, nil, Date())
    }

    public static func request(attributes: Attributes, content: ActivityContent<Activity<Attributes>.ContentState>, pushType: PushType? = nil, style: ActivityStyle) throws -> Activity<Attributes> {
        try _solicitar(attributes, content, pushType, style, nil, Date())
    }

    public static func request(attributes: Attributes, content: ActivityContent<Activity<Attributes>.ContentState>, pushType: PushType? = nil, style: ActivityStyle, alertConfiguration: AlertConfiguration, start: Date) throws -> Activity<Attributes> {
        try _solicitar(attributes, content, pushType, style, alertConfiguration, start)
    }

    @available(*, deprecated, message: "Use `request(attributes:content:pushType:style:alertConfiguration:start:)` instead")
    public static func request(attributes: Attributes, content: ActivityContent<Activity<Attributes>.ContentState>, pushType: PushType? = nil, style: ActivityStyle, alertConfiguration: AlertConfiguration, startDate: Date) throws -> Activity<Attributes> {
        try _solicitar(attributes, content, pushType, style, alertConfiguration, startDate)
    }

    /// o caminho comum dos pedidos: sem Live Activities no aparelho, o erro documentado de falta de suporte
    internal static func _solicitar(_ atributos: Attributes, _ conteudo: ActivityContent<Attributes.ContentState>,
                                    _ push: PushType?, _ estilo: ActivityStyle, _ alerta: AlertConfiguration?,
                                    _ inicio: Date) throws -> Activity<Attributes> {
        guard ActivityAuthorizationInfo._habilitadas else { throw ActivityAuthorizationError.unsupported }
        let codificador = JSONEncoder()
        let tamanho = try codificador.encode(atributos).count + codificador.encode(conteudo.state).count
        if tamanho > _akLimiteBytes { throw ActivityAuthorizationError.attributesTooLarge }
        let a = Activity<Attributes>(_id: UUID().uuidString, attributes: atributos, conteudo: conteudo, inicio: inicio)
        if inicio > Date() { a._vida.marcarPendente() }
        if let alerta { a._vida.registrarAlerta(alerta) }
        _AKRegistro.compartilhado.registrar(a)
        return a
    }

    // MARK: lista e estado

    public static var activities: [Activity<Attributes>] {
        _AKRegistro.compartilhado.ativas(Attributes.self)
    }

    public static var activityUpdates: Activity<Attributes>.ActivityUpdates {
        Activity<Attributes>.ActivityUpdates(_canal: _AKRegistro.compartilhado.canalNovas(Attributes.self))
    }

    public var activityState: ActivityState {
        _vida.estado
    }

    public var activityStateUpdates: Activity<Attributes>.ActivityStateUpdates {
        Activity<Attributes>.ActivityStateUpdates(_canal: _vida.canalEstado)
    }

    @available(*, deprecated, message: "Use `content` instead")
    public var contentState: Activity<Attributes>.ContentState {
        _vida.conteudo.state
    }

    @available(*, deprecated, message: "Use contentUpdates instead")
    public var contentStateUpdates: Activity<Attributes>.ContentStateUpdates {
        Activity<Attributes>.ContentStateUpdates(_canal: _vida.canalConteudo)
    }

    public var content: ActivityContent<Activity<Attributes>.ContentState> {
        _vida.conteudo
    }

    public var contentUpdates: Activity<Attributes>.ContentUpdates {
        Activity<Attributes>.ContentUpdates(_canal: _vida.canalConteudo)
    }

    /// o token vem do serviço de push da Apple, que o mOS não tem: fica nil
    public var pushToken: Data? {
        _vida.tokenPush
    }

    public var pushTokenUpdates: Activity<Attributes>.PushTokenUpdates {
        Activity<Attributes>.PushTokenUpdates(_canal: _vida.canalToken)
    }

    public static var pushToStartTokenUpdates: Activity<Attributes>.PushTokenUpdates {
        Activity<Attributes>.PushTokenUpdates(_canal: _AKRegistro.compartilhado.canalTokenInicio(Attributes.self))
    }

    public static var pushToStartToken: Data? {
        _AKRegistro.compartilhado.tokenInicio(Attributes.self)
    }

    // MARK: atualização e fim

    @available(*, deprecated, message: "Use update(_:) instead")
    public func update(using contentState: Activity<Attributes>.ContentState) async {
        _vida.atualizar(ActivityContent(state: contentState, staleDate: nil), nil, Date())
    }

    public func update(_ content: ActivityContent<Activity<Attributes>.ContentState>) async {
        _vida.atualizar(content, nil, Date())
    }

    @available(*, deprecated, message: "Use update(_:alertConfiguration:) instead")
    public func update(using contentState: Activity<Attributes>.ContentState, alertConfiguration: AlertConfiguration? = nil) async {
        _vida.atualizar(ActivityContent(state: contentState, staleDate: nil), alertConfiguration, Date())
    }

    public func update(_ content: ActivityContent<Activity<Attributes>.ContentState>, alertConfiguration: AlertConfiguration? = nil) async {
        _vida.atualizar(content, alertConfiguration, Date())
    }

    public func update(_ content: ActivityContent<Activity<Attributes>.ContentState>, alertConfiguration: AlertConfiguration? = nil, timestamp: Date) async {
        _vida.atualizar(content, alertConfiguration, timestamp)
    }

    @available(*, deprecated, message: "Use end(content:dismissalPolicy:) instead")
    public func end(using contentState: Activity<Attributes>.ContentState? = nil, dismissalPolicy: ActivityUIDismissalPolicy = .default) async {
        _encerrar(contentState.map { ActivityContent(state: $0, staleDate: nil) }, dismissalPolicy, Date())
    }

    public func end(_ content: ActivityContent<Activity<Attributes>.ContentState>?, dismissalPolicy: ActivityUIDismissalPolicy = .default) async {
        _encerrar(content, dismissalPolicy, Date())
    }

    public func end(_ content: ActivityContent<Activity<Attributes>.ContentState>?, dismissalPolicy: ActivityUIDismissalPolicy = .default, timestamp: Date) async {
        _encerrar(content, dismissalPolicy, timestamp)
    }

    /// encerra (estado .ended) e agenda a saída da tela conforme a política (estado .dismissed)
    internal func _encerrar(_ conteudo: ActivityContent<Attributes.ContentState>?, _ politica: ActivityUIDismissalPolicy, _ data: Date) {
        guard _vida.encerrar(conteudo, data) else { return }
        let limite = data.addingTimeInterval(_akSaidaPadrao)
        let quando: Date
        switch politica._tipo {
        case .imediato: quando = data
        case .depois(let d): quando = min(d, limite)
        case .padrao: quando = limite
        }
        let atraso = quando.timeIntervalSinceNow
        if atraso <= 0 {
            _dispensar()
        } else {
            DispatchQueue.global().asyncAfter(deadline: .now() + atraso) { [weak self] in
                self?._dispensar()
            }
        }
    }

    internal func _dispensar() {
        if _vida.dispensar() { _AKRegistro.compartilhado.remover(self) }
    }
}

// MARK: - as sequências de atualização

extension Activity {
    public struct ActivityUpdates: AsyncSequence {
        public typealias Element = Activity<Attributes>
        internal let _canal: _AKCanal<Activity<Attributes>>

        public func makeAsyncIterator() -> Activity<Attributes>.ActivityUpdates.Iterator {
            Activity<Attributes>.ActivityUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<Activity<Attributes>>

            public func next() async -> Activity<Attributes>.ActivityUpdates.Element? {
                await _inscricao.proximo()
            }
        }
    }

    public struct ActivityStateUpdates: AsyncSequence {
        public typealias Element = ActivityState
        internal let _canal: _AKCanal<ActivityState>

        public func makeAsyncIterator() -> Activity<Attributes>.ActivityStateUpdates.Iterator {
            Activity<Attributes>.ActivityStateUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol, Sendable {
            internal let _inscricao: _AKInscricao<ActivityState>

            public func next() async -> Activity<Attributes>.ActivityStateUpdates.Element? {
                await _inscricao.proximo()
            }
        }
    }

    @available(*, deprecated, message: "Use `ContentUpdates` instead")
    public struct ContentStateUpdates: AsyncSequence {
        public typealias Element = Activity<Attributes>.ContentState
        internal let _canal: _AKCanal<ActivityContent<Attributes.ContentState>>

        public func makeAsyncIterator() -> Activity<Attributes>.ContentStateUpdates.Iterator {
            Activity<Attributes>.ContentStateUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<ActivityContent<Attributes.ContentState>>

            public func next() async -> Activity<Attributes>.ContentStateUpdates.Element? {
                await _inscricao.proximo()?.state
            }
        }
    }

    public struct ContentUpdates: AsyncSequence {
        public typealias Element = ActivityContent<Activity<Attributes>.ContentState>
        internal let _canal: _AKCanal<ActivityContent<Attributes.ContentState>>

        public func makeAsyncIterator() -> Activity<Attributes>.ContentUpdates.Iterator {
            Activity<Attributes>.ContentUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<ActivityContent<Attributes.ContentState>>

            public func next() async -> Activity<Attributes>.ContentUpdates.Element? {
                await _inscricao.proximo()
            }
        }
    }

    public struct PushTokenUpdates: AsyncSequence {
        public typealias Element = Data
        internal let _canal: _AKCanal<Data>

        public func makeAsyncIterator() -> Activity<Attributes>.PushTokenUpdates.Iterator {
            Activity<Attributes>.PushTokenUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<Data>

            public func next() async -> Activity<Attributes>.PushTokenUpdates.Element? {
                await _inscricao.proximo()
            }
        }
    }
}

// MARK: - o estado de uma atividade

internal final class _AKVida<S>: @unchecked Sendable where S: Decodable, S: Encodable, S: Hashable {
    private let _fila = DispatchQueue(label: "mos.activitykit.atividade")
    private var _estado: ActivityState = .active
    private var _conteudo: ActivityContent<S>
    private var _ultimaData: Date
    private var _alertas: [AlertConfiguration] = []
    private var _token: Data?
    internal let canalEstado = _AKCanal<ActivityState>()
    internal let canalConteudo = _AKCanal<ActivityContent<S>>()
    internal let canalToken = _AKCanal<Data>()

    internal init(_ conteudo: ActivityContent<S>, inicio: Date) {
        _conteudo = conteudo
        _ultimaData = inicio
    }

    internal var estado: ActivityState { _fila.sync { self._estado } }
    internal var conteudo: ActivityContent<S> { _fila.sync { self._conteudo } }
    internal var tokenPush: Data? { _fila.sync { self._token } }

    internal func marcarPendente() {
        _fila.sync { self._estado = .pending }
    }

    internal func registrarAlerta(_ alerta: AlertConfiguration) {
        _fila.sync { self._alertas.append(alerta) }
    }

    /// o estado ativo (ou velho, passada a staleDate) para um conteúdo novo
    private static func _estadoPara(_ c: ActivityContent<S>) -> ActivityState {
        if let velho = c.staleDate, velho <= Date() { return .stale }
        return .active
    }

    /// aplica um conteúdo mais novo que o último; uma atividade encerrada não muda mais
    internal func atualizar(_ c: ActivityContent<S>, _ alerta: AlertConfiguration?, _ data: Date) {
        let (aplicado, mudou) = _fila.sync { () -> (Bool, ActivityState?) in
            switch self._estado {
            case .ended, .dismissed: return (false, nil)
            default: break
            }
            if data < self._ultimaData { return (false, nil) }
            self._ultimaData = data
            self._conteudo = c
            if let alerta { self._alertas.append(alerta) }
            let novo = _AKVida<S>._estadoPara(c)
            if novo == self._estado { return (true, nil) }
            self._estado = novo
            return (true, novo)
        }
        if let mudou { canalEstado.enviar(mudou) }
        if aplicado { canalConteudo.enviar(c) }
    }

    internal func encerrar(_ c: ActivityContent<S>?, _ data: Date) -> Bool {
        let ok = _fila.sync { () -> Bool in
            switch self._estado {
            case .ended, .dismissed: return false
            default: break
            }
            if let c { self._conteudo = c }
            if data > self._ultimaData { self._ultimaData = data }
            self._estado = .ended
            return true
        }
        guard ok else { return false }
        if let c { canalConteudo.enviar(c) }
        canalEstado.enviar(.ended)
        return true
    }

    /// a saída da tela: o último estado, depois as sequências terminam
    internal func dispensar() -> Bool {
        let ok = _fila.sync { () -> Bool in
            if self._estado == .dismissed { return false }
            self._estado = .dismissed
            return true
        }
        guard ok else { return false }
        canalEstado.enviar(.dismissed)
        canalEstado.fechar()
        canalConteudo.fechar()
        canalToken.fechar()
        return true
    }
}

// MARK: - as atividades vivas do processo, por tipo de atributos

internal final class _AKRegistro: @unchecked Sendable {
    internal static let compartilhado = _AKRegistro()
    private let _fila = DispatchQueue(label: "mos.activitykit.registro")
    private var _ativas: [ObjectIdentifier: [AnyObject]] = [:]
    private var _novas: [ObjectIdentifier: AnyObject] = [:]
    private var _tokensInicio: [ObjectIdentifier: AnyObject] = [:]
    /// o último token push-to-start de cada tipo, entregue pelo serviço de push (que o mOS não tem)
    private var _ultimoTokenInicio: [ObjectIdentifier: Data] = [:]

    private init() {}

    internal func ativas<A: ActivityAttributes>(_ tipo: A.Type) -> [Activity<A>] {
        _fila.sync { (self._ativas[ObjectIdentifier(tipo)] ?? []).compactMap { $0 as? Activity<A> } }
    }

    internal func canalNovas<A: ActivityAttributes>(_ tipo: A.Type) -> _AKCanal<Activity<A>> {
        _fila.sync { () -> _AKCanal<Activity<A>> in
            let k = ObjectIdentifier(tipo)
            if let c = self._novas[k] as? _AKCanal<Activity<A>> { return c }
            let c = _AKCanal<Activity<A>>()
            self._novas[k] = c
            return c
        }
    }

    /// o token push-to-start vem do serviço de push, que o mOS não tem: a sequência não recebe nada
    internal func canalTokenInicio<A: ActivityAttributes>(_ tipo: A.Type) -> _AKCanal<Data> {
        _fila.sync { () -> _AKCanal<Data> in
            let k = ObjectIdentifier(tipo)
            if let c = self._tokensInicio[k] as? _AKCanal<Data> { return c }
            let c = _AKCanal<Data>()
            self._tokensInicio[k] = c
            return c
        }
    }

    internal func tokenInicio<A: ActivityAttributes>(_ tipo: A.Type) -> Data? {
        _fila.sync { self._ultimoTokenInicio[ObjectIdentifier(tipo)] }
    }

    internal func registrar<A: ActivityAttributes>(_ a: Activity<A>) {
        _fila.sync { self._ativas[ObjectIdentifier(A.self), default: []].append(a) }
        canalNovas(A.self).enviar(a)
    }

    internal func remover<A: ActivityAttributes>(_ a: Activity<A>) {
        _fila.sync { self._ativas[ObjectIdentifier(A.self)]?.removeAll { $0 === a } }
    }
}
