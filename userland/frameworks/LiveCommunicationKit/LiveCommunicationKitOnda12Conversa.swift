// mOS — LiveCommunicationKit.framework (Swift): Handle, Conversation e os tipos dela (estado, atualização, eventos,
// motivo do fim, capacidades). Os valores crus e a codificação JSON são os da Apple, medidos no macOS 27.2 (Catalyst):
// Handle.Kind 1–3, Conversation.State 0–5, EndedReason 1–5, Capabilities 1/2/4/8/16, e a Update codificada com
// "localConversationMember"/"conversationMembers"/"activeRemoteConversationMembers" ({"handle": ...}) e "capabilities".
// O estado da conversa muda pelo ConversationManager (LiveCommunicationKitOnda12Gerente.swift).
// tools/build-frameworks-objc.sh

import Foundation
import Observation
import Darwin

/// trava simples (o Foundation Swift do mOS não tem NSLock): um pthread_mutex no heap
final class _TravaLCK: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>

    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        m.initialize(to: pthread_mutex_t())
        pthread_mutex_init(m, nil)
    }

    deinit {
        pthread_mutex_destroy(m)
        m.deinitialize(count: 1)
        m.deallocate()
    }

    func com<T>(_ corpo: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try corpo()
    }
}

// MARK: - Handle

public struct Handle: Sendable, Codable, Hashable {
    public enum Kind: Int, Sendable, Codable, Hashable {
        case generic = 1
        case phoneNumber = 2
        case emailAddress = 3
    }

    public var type: Handle.Kind
    public var value: String
    public var displayName: String

    /// sem nome de exibição, o nome é o próprio valor
    public init(type: Handle.Kind, value: String, displayName: String? = nil) {
        self.type = type
        self.value = value
        self.displayName = displayName ?? value
    }
}

// MARK: - Conversation

public final class Conversation: Sendable {
    public final let uuid: UUID
    let _trava = _TravaLCK()
    nonisolated(unsafe) var _estado: Conversation.State = .idle
    nonisolated(unsafe) var _local: Handle?
    nonisolated(unsafe) var _membros: Set<Handle> = []
    nonisolated(unsafe) var _ativos: Set<Handle> = []
    nonisolated(unsafe) var _capacidades: Conversation.Capabilities = []
    nonisolated(unsafe) var _video = false
    nonisolated(unsafe) var _saida = false
    nonisolated(unsafe) var _inicio: Date?
    nonisolated(unsafe) var _conectada: Date?
    let _registro = ObservationRegistrar()

    init(uuid: UUID, saida: Bool) {
        self.uuid = uuid
        self._saida = saida
        self._inicio = Date()
    }

    public final var state: Conversation.State {
        _registro.access(self, keyPath: \.state)
        return _trava.com { _estado }
    }

    public final var localMember: Handle? {
        _registro.access(self, keyPath: \.localMember)
        return _trava.com { _local }
    }

    func _mudaEstado(_ e: Conversation.State) {
        _registro.withMutation(of: self, keyPath: \.state) {
            _trava.com {
                _estado = e
                if e == .joined, _conectada == nil { _conectada = Date() }
            }
        }
    }

    func _aplica(_ u: Conversation.Update) {
        _registro.withMutation(of: self, keyPath: \.localMember) {
            _trava.com {
                if let l = u.localMember { _local = l }
                if let m = u.members { _membros = m }
                if let a = u.activeRemoteMembers { _ativos = a }
                if let c = u.capabilities { _capacidades = c }
            }
        }
    }
}

extension Conversation: CustomDebugStringConvertible {
    public final var debugDescription: String {
        let (e, l, m, c) = _trava.com { (_estado, _local, _membros, _capacidades) }
        let membros = m.map { $0.value }.sorted().joined(separator: ", ")
        return "<Conversation uuid=\(uuid.uuidString) state=\(e) localMember=\(l?.value ?? "nil") members=[\(membros)] capabilities=\(c.rawValue)>"
    }
}

extension Conversation: Observation.Observable {}

extension Conversation {
    public enum State: Int, Sendable, Codable, Hashable {
        case idle = 0
        case joining = 1
        case joined = 2
        case paused = 3
        case leaving = 4
        case left = 5
    }

    public enum EndedReason: Int, Sendable, Codable, Hashable {
        case failed = 1
        case remoteEnded = 2
        case unanswered = 3
        case joinedElsewhere = 4
        case declinedElsewhere = 5
    }

    public struct Capabilities: OptionSet, Sendable, Codable, Hashable {
        public static let pausing = Conversation.Capabilities(rawValue: 1 << 0)
        public static let merging = Conversation.Capabilities(rawValue: 1 << 1)
        public static let unmerging = Conversation.Capabilities(rawValue: 1 << 2)
        public static let video = Conversation.Capabilities(rawValue: 1 << 3)
        public static let playingTones = Conversation.Capabilities(rawValue: 1 << 4)
        public var rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
    }

    public enum Event: Sendable, Codable, Hashable {
        case conversationUpdated(Conversation.Update)
        case conversationStartedConnecting(Date)
        case conversationConnected(Date)
        case conversationEnded(Date, Conversation.EndedReason)
    }

    public struct Update: Sendable, Codable, Hashable {
        /// um participante, como a Apple codifica ({"handle": ...})
        struct _Membro: Sendable, Codable, Hashable {
            var handle: Handle
        }

        var _local: _Membro?
        var _membros: Set<_Membro>?
        var _ativos: Set<_Membro>?
        public var capabilities: Conversation.Capabilities?

        enum CodingKeys: String, CodingKey {
            case _local = "localConversationMember"
            case _membros = "conversationMembers"
            case _ativos = "activeRemoteConversationMembers"
            case capabilities
        }

        public var localMember: Handle? {
            get { _local?.handle }
            set { _local = newValue.map { _Membro(handle: $0) } }
        }

        public var members: Set<Handle>? {
            get { _membros.map { Set($0.map { $0.handle }) } }
            set { _membros = newValue.map { Set($0.map { _Membro(handle: $0) }) } }
        }

        public var activeRemoteMembers: Set<Handle>? {
            get { _ativos.map { Set($0.map { $0.handle }) } }
            set { _ativos = newValue.map { Set($0.map { _Membro(handle: $0) }) } }
        }

        public init(localMember: Handle? = nil, members: Set<Handle>? = nil, activeRemoteMembers: Set<Handle>? = nil,
                    capabilities: Conversation.Capabilities? = nil) {
            self.capabilities = capabilities
            self.localMember = localMember
            self.members = members
            self.activeRemoteMembers = activeRemoteMembers
        }
    }
}
