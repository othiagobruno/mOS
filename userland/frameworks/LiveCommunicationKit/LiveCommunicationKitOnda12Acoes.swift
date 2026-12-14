// mOS — LiveCommunicationKit.framework (Swift): as ações sobre uma conversa (começar, entrar, sair, pausar, calar,
// tocar tons, juntar e separar). O app pede a ação ao ConversationManager (perform), o gerente a entrega ao delegate e
// o delegate a cumpre (fulfill) ou a dá por falha (fail); sem resposta até timeoutDate (30 s por padrão, medido no
// macOS 27.2), o gerente avisa timedOutPerforming e a ação falha.
// tools/build-frameworks-objc.sh

import Foundation

open class ConversationAction {
    final let _uuid = UUID()
    final let _conversa: UUID
    final let _limite: Date
    final let _trava = _TravaLCK()
    final nonisolated(unsafe) var _estado: ConversationAction.State = .idle
    /// o gerente que está executando a ação (fraco: a ação pendente não segura o gerente)
    final nonisolated(unsafe) weak var _gerente: ConversationManager?

    public init(conversationUUID: UUID, timeoutDate: Date = Date(timeIntervalSinceNow: 30)) {
        _conversa = conversationUUID
        _limite = timeoutDate
    }

    public final var uuid: UUID { _uuid }
    public final var conversationUUID: UUID { _conversa }
    public final var state: ConversationAction.State { _trava.com { _estado } }
    public final var timeoutDate: Date { _limite }

    /// só uma ação em andamento (ou ainda não entregue) muda de estado
    final func _termina(_ e: ConversationAction.State) -> Bool {
        _trava.com {
            switch _estado {
            case .idle, .running: _estado = e; return true
            default: return false
            }
        }
    }

    public final func fulfill() {
        guard _termina(.complete) else { return }
        _gerente?._concluida(self, data: Date())
    }

    public final func fail() {
        guard _termina(.failed(reason: "failed")) else { return }
        _gerente?._falhou(self)
    }

    final func _cumpre(_ data: Date) {
        guard _termina(.complete) else { return }
        _gerente?._concluida(self, data: data)
    }
}

extension ConversationAction {
    public enum State: Sendable, Codable, Hashable {
        case idle
        case running
        case complete
        case failed(reason: String)
    }
}

public final class StartConversationAction: ConversationAction {
    public final let handles: [Handle]
    public final let isVideo: Bool

    public init(conversationUUID: UUID, handles: [Handle], isVideo: Bool) {
        self.handles = handles
        self.isVideo = isVideo
        super.init(conversationUUID: conversationUUID)
    }

    /// a conversa começou a chamar os participantes nessa data (o estado vai a joining)
    public final func fulfill(dateStarted: Date) { _cumpre(dateStarted) }
}

public final class JoinConversationAction: ConversationAction {
    public init(conversationUUID: UUID) {
        super.init(conversationUUID: conversationUUID)
    }

    /// o app entrou na conversa nessa data (o estado vai a joined)
    public final func fulfill(dateConnected: Date) { _cumpre(dateConnected) }
}

public final class EndConversationAction: ConversationAction {
    public init(conversationUUID: UUID) {
        super.init(conversationUUID: conversationUUID)
    }

    /// a conversa terminou nessa data (o estado vai a left e ela sai do gerente)
    public final func fulfill(dateEnded: Date) { _cumpre(dateEnded) }
}

public final class PauseConversationAction: ConversationAction {
    public final let isPaused: Bool

    public init(conversationUUID: UUID, isPaused: Bool) {
        self.isPaused = isPaused
        super.init(conversationUUID: conversationUUID)
    }
}

public final class MuteConversationAction: ConversationAction {
    public final let isMuted: Bool

    public init(conversationUUID: UUID, isMuted: Bool) {
        self.isMuted = isMuted
        super.init(conversationUUID: conversationUUID)
    }
}

public final class PlayToneAction: ConversationAction {
    public enum Tone: Int, @unchecked Sendable {
        case single = 1
        case softPause = 2
        case hardPause = 3
    }

    public final let digits: String
    public final let tone: PlayToneAction.Tone

    public init(conversationUUID: UUID, digits: String, tone: PlayToneAction.Tone) {
        self.digits = digits
        self.tone = tone
        super.init(conversationUUID: conversationUUID)
    }
}

public final class MergeConversationAction: ConversationAction {
    public final let conversationUUIDToMergeWith: UUID

    public init(conversationUUID: UUID, conversationUUIDToMergeWith: UUID) {
        self.conversationUUIDToMergeWith = conversationUUIDToMergeWith
        super.init(conversationUUID: conversationUUID)
    }
}

public final class UnmergeConversationAction: ConversationAction {
    public init(conversationUUID: UUID) {
        super.init(conversationUUID: conversationUUID)
    }
}
