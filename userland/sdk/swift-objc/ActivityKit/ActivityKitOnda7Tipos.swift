// mOS — overlay Swift do ActivityKit, parte 1: os tipos de valor (ActivityAttributes, ActivityStyle, ActivityState,
// ActivityContent, AlertConfiguration, ActivityUIDismissalPolicy, PushType), o ActivityAuthorizationError e o
// ActivityAuthorizationInfo, com as assinaturas do ActivityKit.swiftinterface do SDK; o código é do mOS.
//
// Como num Mac: as Live Activities só se apresentam no iPhone e no iPad (no SDK, toda a API vem marcada
// "macOS, unavailable"; os nomes do .tbd servem aos apps do iPad no Mac). Aqui não há onde apresentá-las:
// areActivitiesEnabled e frequentPushesEnabled ficam false, as sequências de habilitação não mudam nunca e
// Activity.request(...) lança ActivityAuthorizationError.unsupported, o erro documentado de aparelho sem suporte.
// Os tipos de valor (conteúdo, estado, alerta, política) funcionam de verdade.
import Foundation
import Dispatch

// MARK: - ActivityAttributes e ActivityStyle

/// Os dados fixos de uma Live Activity; o estado que muda fica em ContentState.
public protocol ActivityAttributes: Decodable, Encodable {
    associatedtype ContentState: Decodable, Encodable, Hashable
}

/// O estilo de apresentação pedido em Activity.request(...).
public enum ActivityStyle {
    case standard
    case transient
}

// MARK: - ActivityState

/// O ciclo de vida de uma Live Activity.
public enum ActivityState: Sendable, Codable, Hashable {
    case pending
    case active
    case ended
    case dismissed
    case stale
}

// MARK: - ActivityContent

/// O conteúdo dinâmico de uma Live Activity: o estado, a data em que fica velho e a relevância.
public struct ActivityContent<State> where State: Decodable, State: Encodable, State: Hashable {
    public let state: State
    public let staleDate: Date?
    public let relevanceScore: Double

    public init(state: State, staleDate: Date?, relevanceScore: Double = 0.0) {
        self.state = state
        self.staleDate = staleDate
        self.relevanceScore = relevanceScore
    }
}

extension ActivityContent: Sendable where State: Sendable {}

extension ActivityContent: CustomStringConvertible {
    public var description: String {
        let velho = staleDate.map { "\($0)" } ?? "nil"
        return "ActivityContent(state: \(state), staleDate: \(velho), relevanceScore: \(relevanceScore))"
    }
}

// MARK: - AlertConfiguration

/// O alerta que acompanha uma atualização ou o fim de uma Live Activity.
public struct AlertConfiguration: Equatable, Sendable {
    public var title: LocalizedStringResource
    public var body: LocalizedStringResource
    public var sound: AlertConfiguration.AlertSound

    public init(title: LocalizedStringResource, body: LocalizedStringResource, sound: AlertConfiguration.AlertSound) {
        self.title = title
        self.body = body
        self.sound = sound
    }

    /// O som do alerta: o padrão do sistema ou um arquivo de som do bundle do app.
    public struct AlertSound: Equatable, Sendable {
        /// nil é o som padrão; senão, o nome do arquivo no bundle
        internal let _nome: String?

        internal init(_nome: String?) {
            self._nome = _nome
        }

        public static var `default`: AlertConfiguration.AlertSound {
            AlertConfiguration.AlertSound(_nome: nil)
        }

        public static func named(_ name: String) -> AlertConfiguration.AlertSound {
            AlertConfiguration.AlertSound(_nome: name)
        }
    }
}

// MARK: - ActivityUIDismissalPolicy

/// Quando a Live Activity encerrada sai da tela.
public struct ActivityUIDismissalPolicy: Equatable, Sendable {
    internal enum _Tipo: Equatable, Sendable {
        /// o sistema decide; no máximo quatro horas depois do fim
        case padrao
        case imediato
        case depois(Date)
    }

    internal let _tipo: _Tipo

    internal init(_tipo: _Tipo) {
        self._tipo = _tipo
    }

    public static let `default` = ActivityUIDismissalPolicy(_tipo: .padrao)
    public static let immediate = ActivityUIDismissalPolicy(_tipo: .imediato)

    public static func after(_ date: Date) -> ActivityUIDismissalPolicy {
        ActivityUIDismissalPolicy(_tipo: .depois(date))
    }
}

// MARK: - PushType

/// Como a Live Activity recebe atualizações remotas.
public struct PushType: Equatable {
    internal enum _Tipo: Equatable {
        case token
        case canal(String)
    }

    internal let _tipo: _Tipo

    internal init(_tipo: _Tipo) {
        self._tipo = _tipo
    }

    public static var token: PushType {
        PushType(_tipo: .token)
    }

    public static func channel(_ name: String) -> PushType {
        PushType(_tipo: .canal(name))
    }
}

// MARK: - ActivityAuthorizationError

/// Os erros de Activity.request(...).
public enum ActivityAuthorizationError: CustomNSError, LocalizedError {
    /// o domínio do framework do macOS (lido do ActivityKit do Mac)
    public static var errorDomain: String {
        "com.apple.ActivityKit.ActivityAuthorization"
    }

    case attributesTooLarge
    case unsupported
    case denied
    case globalMaximumExceeded
    case targetMaximumExceeded
    case unsupportedTarget
    case visibility
    case persistenceFailure
    case missingProcessIdentifier
    case unentitled
    case malformedActivityIdentifier
    case reconnectNotPermitted

    /// os códigos do framework do macOS (lidos do ActivityKit do Mac): não seguem a ordem dos casos
    public var errorCode: Int {
        switch self {
        case .attributesTooLarge: return 1
        case .unsupported: return 2
        case .denied: return 3
        case .globalMaximumExceeded: return 4
        case .targetMaximumExceeded: return 5
        case .unsupportedTarget: return 6
        case .visibility: return 7
        case .missingProcessIdentifier: return 8
        case .unentitled: return 9
        case .persistenceFailure: return 10
        case .malformedActivityIdentifier: return 11
        case .reconnectNotPermitted: return 12
        }
    }

    public var failureReason: String? {
        switch self {
        case .attributesTooLarge: return "The attributes and content of the Live Activity exceed the 4 KB limit."
        case .unsupported: return "This device doesn't support Live Activities."
        case .denied: return "Live Activities are turned off for this app."
        case .globalMaximumExceeded: return "The device already shows the maximum number of Live Activities."
        case .targetMaximumExceeded: return "This app already started the maximum number of Live Activities."
        case .unsupportedTarget: return "The process that made the request can't start Live Activities."
        case .visibility: return "The app must be in the foreground to start a Live Activity."
        case .persistenceFailure: return "The Live Activity couldn't be saved."
        case .missingProcessIdentifier: return "The process that made the request couldn't be identified."
        case .unentitled: return "The app doesn't declare support for Live Activities."
        case .malformedActivityIdentifier: return "The activity identifier is malformed."
        case .reconnectNotPermitted: return "The app can't reconnect to this Live Activity."
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .attributesTooLarge: return "Reduce the size of the attributes and the content state."
        case .unsupported: return "Start the Live Activity on an iPhone or an iPad."
        case .denied: return "Turn on Live Activities for the app in Settings."
        case .globalMaximumExceeded, .targetMaximumExceeded: return "End an existing Live Activity and try again."
        case .visibility: return "Request the Live Activity while the app is in the foreground."
        case .unentitled: return "Add NSSupportsLiveActivities to the app's Info.plist."
        case .unsupportedTarget, .persistenceFailure, .missingProcessIdentifier, .malformedActivityIdentifier,
             .reconnectNotPermitted:
            return nil
        }
    }
}

// MARK: - ActivityAuthorizationInfo

/// A sequência de habilitação: o ajuste nunca muda no mOS, então nada chega; termina quando a tarefa é cancelada.
internal let _akCanalHabilitacao = _AKCanal<Bool>()
internal let _akCanalPushFrequente = _AKCanal<Bool>()

/// Se o app pode iniciar Live Activities e receber atualizações frequentes.
final public class ActivityAuthorizationInfo {
    /// Live Activities só se apresentam no iPhone e no iPad; o mOS não tem onde mostrá-las.
    internal static let _habilitadas = false

    public struct ActivityEnablementUpdates: AsyncSequence {
        public typealias Element = Bool
        internal let _canal: _AKCanal<Bool>

        public func makeAsyncIterator() -> ActivityAuthorizationInfo.ActivityEnablementUpdates.Iterator {
            ActivityAuthorizationInfo.ActivityEnablementUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<Bool>

            public mutating func next() async -> Bool? {
                await _inscricao.proximo()
            }
        }
    }

    public struct FrequentPushEnablementUpdates: AsyncSequence {
        public typealias Element = Bool
        internal let _canal: _AKCanal<Bool>

        public func makeAsyncIterator() -> ActivityAuthorizationInfo.FrequentPushEnablementUpdates.Iterator {
            ActivityAuthorizationInfo.FrequentPushEnablementUpdates.Iterator(_inscricao: _AKInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _AKInscricao<Bool>

            public mutating func next() async -> Bool? {
                await _inscricao.proximo()
            }
        }
    }

    /// as atualizações frequentes dependem das Live Activities habilitadas e da chave do Info.plist
    final public var frequentPushesEnabled: Bool {
        guard ActivityAuthorizationInfo._habilitadas else { return false }
        return Bundle.main.object(forInfoDictionaryKey: "NSSupportsLiveActivitiesFrequentUpdates") as? Bool ?? false
    }

    final public var areActivitiesEnabled: Bool {
        ActivityAuthorizationInfo._habilitadas
    }

    final public let activityEnablementUpdates: ActivityAuthorizationInfo.ActivityEnablementUpdates
    final public let frequentPushEnablementUpdates: ActivityAuthorizationInfo.FrequentPushEnablementUpdates

    public init() {
        activityEnablementUpdates = ActivityAuthorizationInfo.ActivityEnablementUpdates(_canal: _akCanalHabilitacao)
        frequentPushEnablementUpdates = ActivityAuthorizationInfo.FrequentPushEnablementUpdates(_canal: _akCanalPushFrequente)
    }
}

// MARK: - canal de valores para as AsyncSequence (cada inscrito tem a sua fila; termina com cancelamento ou fechar())

internal final class _AKCanal<Valor>: @unchecked Sendable {
    private let _fila = DispatchQueue(label: "mos.activitykit.canal")
    private var _filas: [UInt64: [Valor]] = [:]
    private var _esperas: [UInt64: CheckedContinuation<Valor?, Never>] = [:]
    private var _encerrados: Set<UInt64> = []
    private var _ultimo: UInt64 = 0
    private var _fechado = false

    internal init() {}

    internal func inscrever() -> UInt64 {
        _fila.sync { () -> UInt64 in
            self._ultimo += 1
            self._filas[self._ultimo] = []
            return self._ultimo
        }
    }

    internal func desinscrever(_ id: UInt64) {
        let espera = _fila.sync { () -> CheckedContinuation<Valor?, Never>? in
            self._filas[id] = nil
            self._encerrados.remove(id)
            return self._esperas.removeValue(forKey: id)
        }
        espera?.resume(returning: nil)
    }

    /// entrega a todos os inscritos: a quem espera agora, direto; aos outros, na fila de cada um
    internal func enviar(_ valor: Valor) {
        let prontos = _fila.sync { () -> [CheckedContinuation<Valor?, Never>] in
            if self._fechado { return [] }
            var r: [CheckedContinuation<Valor?, Never>] = []
            for id in Array(self._filas.keys) {
                if let c = self._esperas.removeValue(forKey: id) {
                    r.append(c)
                } else {
                    self._filas[id]?.append(valor)
                }
            }
            return r
        }
        for c in prontos { c.resume(returning: valor) }
    }

    /// o fim da sequência: o que já estava na fila ainda sai, depois nil
    internal func fechar() {
        let todos = _fila.sync { () -> [CheckedContinuation<Valor?, Never>] in
            self._fechado = true
            let r = Array(self._esperas.values)
            self._esperas.removeAll()
            return r
        }
        for c in todos { c.resume(returning: nil) }
    }

    internal func proximo(_ id: UInt64) async -> Valor? {
        await withTaskCancellationHandler {
            await withCheckedContinuation { (c: CheckedContinuation<Valor?, Never>) in
                let imediato = self._fila.sync { () -> Valor?? in
                    if var f = self._filas[id], !f.isEmpty {
                        let v = f.removeFirst()
                        self._filas[id] = f
                        return .some(v)
                    }
                    if self._fechado || self._filas[id] == nil || self._encerrados.contains(id) { return .some(nil) }
                    self._esperas[id] = c
                    return nil
                }
                if let r = imediato { c.resume(returning: r) }
            }
        } onCancel: {
            let espera = self._fila.sync { () -> CheckedContinuation<Valor?, Never>? in
                self._encerrados.insert(id)
                return self._esperas.removeValue(forKey: id)
            }
            espera?.resume(returning: nil)
        }
    }
}

/// a inscrição de um iterador; sai do canal quando o iterador deixa de existir
internal final class _AKInscricao<Valor>: @unchecked Sendable {
    internal let canal: _AKCanal<Valor>
    internal let id: UInt64

    internal init(_ canal: _AKCanal<Valor>) {
        self.canal = canal
        self.id = canal.inscrever()
    }

    deinit {
        canal.desinscrever(id)
    }

    internal func proximo() async -> Valor? {
        await canal.proximo(id)
    }
}
