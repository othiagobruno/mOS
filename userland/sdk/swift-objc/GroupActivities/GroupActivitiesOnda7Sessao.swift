// mOS — overlay Swift do GroupActivities, parte 2: GroupSession (estados, participantes, join/leave/end, avisos,
// a sequência Sessions), GroupSessionEvent com Action e QueueChange, o GroupSession.Event antigo e o
// GroupStateObserver, com as assinaturas do GroupActivities.swiftinterface do SDK; o código é do mOS.
//
// Uma GroupSession só nasce de uma conversa (veja GroupActivitiesOnda7Base.swift): sem FaceTime, nenhuma chega pela
// sessions(). O ciclo da sessão é de verdade: .waiting → join() → .joined (o participante local fica ativo) →
// leave()/end() → .invalidated, com @Published (Combine) nos estados e o fim avisando o messenger e o journal.
import Foundation
import Dispatch
import Combine

// MARK: - GroupSession

/// Uma sessão de uma atividade em grupo.
final public class GroupSession<ActivityType>: Combine.ObservableObject where ActivityType: GroupActivity {
    public enum State: Sendable {
        case waiting
        case joined
        case invalidated(reason: any Error)
    }

    final public let id: UUID
    @Published final public private(set) var state: GroupSession<ActivityType>.State
    @Published final public var activity: ActivityType
    @Published final public private(set) var activeParticipants: Set<Participant>
    final public let isLocallyInitiated: Bool

    internal let _local: Participant
    internal let _fila = DispatchQueue(label: "mos.groupactivities.sessao")
    internal var _aoInvalidar: [() -> Void] = []
    internal var _avisos: [GroupSessionEvent] = []
    internal var _eventosAntigos: [String] = []
    internal var _pedidosPrimeiroPlano: [Date] = []
    /// a cena associada pelo sistema (sceneAssociationBehavior); sem conversa não há
    internal var _cena: String?

    internal init(_atividade: ActivityType, local: Participant, iniciadaAqui: Bool) {
        id = UUID()
        state = .waiting
        activity = _atividade
        activeParticipants = []
        isLocallyInitiated = iniciadaAqui
        _local = local
        _cena = nil
    }

    final public var localParticipant: Participant {
        _local
    }

    final public var sceneSessionIdentifier: String? {
        _fila.sync { self._cena }
    }

    /// Entra na sessão: o participante local passa a ser ativo.
    final public func join() {
        guard case .waiting = state else { return }
        activeParticipants = [_local]
        state = .joined
    }

    /// Sai da sessão sem encerrá-la para os outros.
    final public func leave() {
        _invalidar(_GAErro.sessaoDeixada)
    }

    /// Encerra a sessão para todos.
    final public func end() {
        _invalidar(_GAErro.sessaoEncerrada)
    }

    /// O pedido vai ao sistema para trazer o app à frente nos aparelhos da sessão; só vale numa sessão unida.
    final public func requestForegroundPresentation() {
        guard case .joined = state else { return }
        _fila.sync { self._pedidosPrimeiroPlano.append(Date()) }
    }

    internal func _invalidar(_ motivo: _GAErro) {
        if case .invalidated = state { return }
        activeParticipants = []
        state = .invalidated(reason: motivo)
        let blocos = _fila.sync { () -> [() -> Void] in
            let b = self._aoInvalidar
            self._aoInvalidar = []
            return b
        }
        for b in blocos { b() }
    }

    /// o messenger e o journal terminam as sequências deles quando a sessão acaba
    internal func _quandoInvalidar(_ bloco: @escaping () -> Void) {
        if case .invalidated = state {
            bloco()
            return
        }
        _fila.sync { self._aoInvalidar.append(bloco) }
    }

    internal var _unida: Bool {
        if case .joined = state { return true }
        return false
    }
}

extension GroupSession.State: Equatable {
    /// dois estados invalidados são iguais qualquer que seja o motivo
    public static func == (lhs: GroupSession<ActivityType>.State, rhs: GroupSession<ActivityType>.State) -> Bool {
        switch (lhs, rhs) {
        case (.waiting, .waiting), (.joined, .joined), (.invalidated, .invalidated): return true
        default: return false
        }
    }
}

extension GroupSession: CustomStringConvertible {
    final public var description: String {
        "GroupSession<\(ActivityType.self)>(id: \(id), state: \(state), activeParticipants: \(activeParticipants.count))"
    }
}

// MARK: - GroupSession.Sessions

extension GroupSession {
    /// As sessões que a conversa entrega para esta atividade.
    public struct Sessions: AsyncSequence {
        public typealias Element = GroupSession<ActivityType>
        internal let _canal: _GACanal<AnyObject>

        internal init(_canal: _GACanal<AnyObject>) {
            self._canal = _canal
        }

        public func makeAsyncIterator() -> GroupSession<ActivityType>.Sessions.Iterator {
            GroupSession<ActivityType>.Sessions.Iterator(_inscricao: _GAInscricao(_canal))
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _GAInscricao<AnyObject>

            public mutating func next() async -> GroupSession<ActivityType>? {
                while let s = await _inscricao.proximo() {
                    if let sessao = s as? GroupSession<ActivityType> { return sessao }
                }
                return nil
            }
        }
    }
}

extension GroupSession.Sessions: Sendable where ActivityType: Sendable {}

extension GroupSession.Sessions.Iterator: Sendable where ActivityType: Sendable {}

// MARK: - GroupSessionEvent

/// Um aviso que a sessão mostra aos participantes (alguém tocou, pausou, mudou a fila...).
public struct GroupSessionEvent {
    public let originator: Participant
    public let action: GroupSessionEvent.Action
    public let url: URL?

    public init(originator: Participant, action: GroupSessionEvent.Action, url: URL?) {
        self.originator = originator
        self.action = action
        self.url = url
    }
}

extension GroupSessionEvent {
    public struct Action {
        internal enum _Tipo {
            case tocar
            case pausar
            case buscar
            case pular(String)
            case fila(GroupSessionEvent.Action.QueueChange?)
        }

        internal let _tipo: _Tipo

        internal init(_tipo: _Tipo) {
            self._tipo = _tipo
        }

        public static let play = GroupSessionEvent.Action(_tipo: .tocar)
        public static let pause = GroupSessionEvent.Action(_tipo: .pausar)
        public static let seek = GroupSessionEvent.Action(_tipo: .buscar)
        /// no corpo do tipo (não numa extensão) para sair o descritor de propriedade, como no SDK
        public static let updatedQueue = GroupSessionEvent.Action(_tipo: .fila(nil))

        public static func skip(item: String) -> GroupSessionEvent.Action {
            GroupSessionEvent.Action(_tipo: .pular(item))
        }
    }
}

extension GroupSessionEvent.Action {
    public struct QueueChange {
        public struct Item {
            internal enum _Tipo {
                case musica(String)
                case conjunto(String)
            }

            internal let _tipo: _Tipo

            internal init(_tipo: _Tipo) {
                self._tipo = _tipo
            }

            public static func song(_ name: String) -> GroupSessionEvent.Action.QueueChange.Item {
                GroupSessionEvent.Action.QueueChange.Item(_tipo: .musica(name))
            }

            public static func container(_ name: String) -> GroupSessionEvent.Action.QueueChange.Item {
                GroupSessionEvent.Action.QueueChange.Item(_tipo: .conjunto(name))
            }
        }

        internal enum _Tipo {
            case aSeguir(GroupSessionEvent.Action.QueueChange.Item)
            case adicionado(GroupSessionEvent.Action.QueueChange.Item)
        }

        internal let _tipo: _Tipo

        internal init(_tipo: _Tipo) {
            self._tipo = _tipo
        }

        public static func setUpNext(_ item: GroupSessionEvent.Action.QueueChange.Item) -> GroupSessionEvent.Action.QueueChange {
            GroupSessionEvent.Action.QueueChange(_tipo: .aSeguir(item))
        }

        public static func added(_ item: GroupSessionEvent.Action.QueueChange.Item) -> GroupSessionEvent.Action.QueueChange {
            GroupSessionEvent.Action.QueueChange(_tipo: .adicionado(item))
        }
    }

    public static func updatedQueue(_ change: GroupSessionEvent.Action.QueueChange) -> GroupSessionEvent.Action {
        GroupSessionEvent.Action(_tipo: .fila(change))
    }
}

extension GroupSession {
    /// Mostra o aviso aos participantes da sessão unida; fora dela não há a quem mostrar.
    final public func showNotice(_ event: GroupSessionEvent) {
        guard _unida else { return }
        _fila.sync { self._avisos.append(event) }
    }
}

// MARK: - GroupSession.Event (antigo)

extension GroupSession {
    @available(*, deprecated, renamed: "GroupSessionEvent")
    public struct Event {
        public let originator: Participant
        internal let _descricao: String
    }

    @available(*, deprecated, message: "Use GroupSessionEvent")
    final public func postEvent(_ event: GroupSession<ActivityType>.Event) {
        guard _unida else { return }
        _fila.sync { self._eventosAntigos.append(event._descricao) }
    }
}

extension GroupSession.Event {
    @available(*, deprecated, message: "This has been deprecated in favor of the action property")
    public var localizedDescription: String {
        _descricao
    }

    @available(*, deprecated, message: "Use the new initializer instead")
    public init(originator: Participant, localizedDescription: String) {
        self.originator = originator
        self._descricao = localizedDescription
    }
}

// MARK: - GroupStateObserver

/// Diz se o aparelho pode começar uma sessão de grupo agora (há uma conversa em andamento).
final public class GroupStateObserver: Combine.ObservableObject {
    @Published final public private(set) var isEligibleForGroupSession: Bool

    internal init(_elegivel: Bool) {
        isEligibleForGroupSession = _elegivel
    }

    /// sem FaceTime não há conversa, então nunca é elegível; init designado para sair também o ponto de entrada de
    /// inicialização (fc) que o SDK exporta
    public init() {
        isEligibleForGroupSession = _gaConversaAtiva()
    }
}
