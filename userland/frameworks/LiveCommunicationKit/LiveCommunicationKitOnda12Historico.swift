// mOS — LiveCommunicationKit.framework (Swift): o histórico de conversas e a telefonia celular.
// O histórico guarda as conversas que terminaram nos ConversationManager do processo configurados com
// includesConversationInRecents (direção, situação, duração), e as consultas usam o Predicate do Foundation.
// Um Mac não tem linha celular: cellularServices é vazio e startCellularConversation lança o erro de provedor de
// chamadas desconhecido do CallKit. O aviso tipado ConversationHistoryDidUpdate (NotificationCenter.AsyncMessage) não
// existe aqui: o Foundation do mOS não tem as mensagens tipadas do NotificationCenter.
// tools/build-frameworks-objc.sh

import Foundation

public final class ConversationHistoryManager: Sendable {
    public static let sharedInstance = ConversationHistoryManager()

    let _trava = _TravaLCK()
    nonisolated(unsafe) var _recentes: [ConversationHistoryManager.RecentConversation] = []

    init() {}

    /// as conversas recentes que satisfazem o predicado, da mais nova para a mais antiga
    public final func recentConversations(matching request: Predicate<ConversationHistoryManager.RecentConversation>) async throws
        -> [ConversationHistoryManager.RecentConversation] {
        let todas = _trava.com { _recentes }
        return try todas.filter { try request.evaluate($0) }.sorted { $0.date > $1.date }
    }

    public final func markConversationsAsRead(_ recentConversations: [ConversationHistoryManager.RecentConversation]) async throws {
        let ids = Set(recentConversations.map { $0.id })
        _trava.com {
            for i in _recentes.indices where ids.contains(_recentes[i].id) { _recentes[i]._lida() }
        }
    }

    public final func markConversationAsRead(_ recentConversation: ConversationHistoryManager.RecentConversation) async throws {
        try await markConversationsAsRead([recentConversation])
    }

    func _registra(_ c: Conversation, fim: Date, motivo: Conversation.EndedReason?) {
        let (membros, saida, inicio, conectada) = c._trava.com { (c._membros, c._saida, c._inicio, c._conectada) }
        let situacao: RecentConversation.Status
        if conectada != nil {
            situacao = .connected
        } else {
            switch motivo {
            case .joinedElsewhere?, .declinedElsewhere?: situacao = .answeredElsewhere
            case .remoteEnded?, .unanswered?: situacao = saida ? .cancelled : .missed
            case nil: situacao = saida ? .cancelled : .missed
            case .failed?: situacao = .unknown
            }
        }
        let r = RecentConversation(id: c.uuid, handles: membros.sorted { $0.value < $1.value },
                                   date: inicio ?? fim, duration: conectada.map { max(0, fim.timeIntervalSince($0)) } ?? 0,
                                   status: situacao, direction: saida ? .outgoing : .incoming,
                                   isRead: saida || situacao != .missed)
        _trava.com { _recentes.removeAll { $0.id == r.id }; _recentes.append(r) }
    }
}

extension ConversationHistoryManager {
    public struct RecentConversation: Identifiable, Codable, Hashable, Sendable {
        public enum Status: Codable, Hashable, Sendable {
            case connected
            case missed
            case answeredElsewhere
            case cancelled
            case unknown
        }

        public enum Direction: Codable, Hashable, Sendable {
            case outgoing
            case incoming
        }

        public let id: UUID
        public let handles: [Handle]
        public let date: Date
        public let duration: TimeInterval
        public let status: ConversationHistoryManager.RecentConversation.Status
        public let direction: ConversationHistoryManager.RecentConversation.Direction
        public private(set) var isRead: Bool

        init(id: UUID, handles: [Handle], date: Date, duration: TimeInterval, status: Status, direction: Direction,
             isRead: Bool) {
            self.id = id; self.handles = handles; self.date = date; self.duration = duration
            self.status = status; self.direction = direction; self.isRead = isRead
        }

        mutating func _lida() { isRead = true }
    }
}

// MARK: - telefonia celular

public struct CellularService: Identifiable, Codable, Hashable, Sendable {
    public let id: UUID
    public let label: String
}

public struct StartCellularConversationAction: Codable, Hashable, Sendable {
    let handle: Handle
    let cellularServiceID: UUID?

    public init(_ recentConversation: ConversationHistoryManager.RecentConversation) {
        handle = recentConversation.handles.first ?? Handle(type: .generic, value: "")
        cellularServiceID = nil
    }

    public init(_ handle: Handle, cellularService: CellularService? = nil) {
        self.handle = handle
        self.cellularServiceID = cellularService?.id
    }
}

public final class TelephonyConversationManager: Sendable {
    public static let sharedInstance = TelephonyConversationManager()

    init() {}

    /// um Mac não tem linha celular
    public final var cellularServices: [CellularService] { [] }

    public final func startCellularConversation(_ action: StartCellularConversationAction) async throws {
        throw _ErroLCK.transacao(2, "não há serviço celular neste computador")
    }
}
