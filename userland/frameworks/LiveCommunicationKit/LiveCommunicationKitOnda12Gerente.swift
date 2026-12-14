// mOS — LiveCommunicationKit.framework (Swift): o ConversationManager e a configuração dele.
// Como num Mac, não há telefonia nem a interface de chamadas do sistema (CallKit sem provedor ativo): o gerente é a
// máquina de estados das conversas do app. perform valida as ações com as regras de transação do CallKit (UUID
// repetido, conversa desconhecida, tipo de handle ou vídeo não aceitos, limite de grupos), entrega cada uma ao
// delegate na fila principal e aplica o efeito quando ela é cumprida. Os erros são NSError nos domínios do CallKit
// ("com.apple.CallKit.error.requesttransaction" e "com.apple.CallKit.error.incomingcall"), com os códigos dele.
// Push VoIP não existe no mOS (sem PushKit): reportNewIncomingVoIPPushPayload lança o erro de falta de direito.
// tools/build-frameworks-objc.sh

import Foundation
import Observation
import Dispatch

extension ConversationManager {
    public struct Configuration {
        public var ringtoneName: String?
        public var iconTemplateImageData: Data?
        public var maximumConversationGroups: Int
        public var maximumConversationsPerConversationGroup: Int
        public var includesConversationInRecents: Bool
        public var supportsVideo: Bool
        public var supportedHandleTypes: Set<Handle.Kind>
        public var supportsAudioTranslation: Bool

        public init(ringtoneName: String?, iconTemplateImageData: Data?, maximumConversationGroups: Int,
                    maximumConversationsPerConversationGroup: Int, includesConversationInRecents: Bool, supportsVideo: Bool,
                    supportedHandleTypes: Set<Handle.Kind>) {
            self.init(ringtoneName: ringtoneName, iconTemplateImageData: iconTemplateImageData,
                      maximumConversationGroups: maximumConversationGroups,
                      maximumConversationsPerConversationGroup: maximumConversationsPerConversationGroup,
                      includesConversationInRecents: includesConversationInRecents, supportsVideo: supportsVideo,
                      supportedHandleTypes: supportedHandleTypes, supportsAudioTranslation: false)
        }

        public init(ringtoneName: String?, iconTemplateImageData: Data?, maximumConversationGroups: Int,
                    maximumConversationsPerConversationGroup: Int, includesConversationInRecents: Bool, supportsVideo: Bool,
                    supportedHandleTypes: Set<Handle.Kind>, supportsAudioTranslation: Bool) {
            self.ringtoneName = ringtoneName
            self.iconTemplateImageData = iconTemplateImageData
            self.maximumConversationGroups = maximumConversationGroups
            self.maximumConversationsPerConversationGroup = maximumConversationsPerConversationGroup
            self.includesConversationInRecents = includesConversationInRecents
            self.supportsVideo = supportsVideo
            self.supportedHandleTypes = supportedHandleTypes
            self.supportsAudioTranslation = supportsAudioTranslation
        }
    }
}

public protocol ConversationManagerDelegate: AnyObject {
    func conversationManager(_ manager: ConversationManager, conversationChanged conversation: Conversation)
    func conversationManagerDidBegin(_ manager: ConversationManager)
    func conversationManagerDidReset(_ manager: ConversationManager)
    func conversationManager(_ manager: ConversationManager, perform action: ConversationAction)
    func conversationManager(_ manager: ConversationManager, timedOutPerforming action: ConversationAction)
}

/// códigos de CXErrorCodeRequestTransactionError e CXErrorCodeIncomingCallError
enum _ErroLCK {
    static let transacao: NSString = "com.apple.CallKit.error.requesttransaction"
    static let entrada: NSString = "com.apple.CallKit.error.incomingcall"

    static func transacao(_ codigo: Int, _ texto: String) -> NSError {
        NSError(domain: transacao, code: codigo, userInfo: [NSLocalizedDescriptionKey: texto] as NSDictionary)
    }

    static func entrada(_ codigo: Int, _ texto: String) -> NSError {
        NSError(domain: entrada, code: codigo, userInfo: [NSLocalizedDescriptionKey: texto] as NSDictionary)
    }
}

public final class ConversationManager {
    weak public final var delegate: (any ConversationManagerDelegate)? {
        didSet { _avisaInicio() }
    }
    public final let configuration: ConversationManager.Configuration

    let _trava = _TravaLCK()
    var _conversas: [Conversation] = []
    var _pendentes: [ConversationAction] = []
    /// grupo de cada conversa (uma conversa sozinha é o próprio grupo)
    var _grupo: [UUID: UUID] = [:]
    var _invalido = false
    var _comecou = false
    let _registro = ObservationRegistrar()

    public init(configuration: ConversationManager.Configuration) {
        self.configuration = configuration
        DispatchQueue.main.async { [weak self] in self?._avisaInicio() }
    }

    public final var conversations: [Conversation] {
        _registro.access(self, keyPath: \.conversations)
        return _trava.com { _conversas }
    }

    public final var pendingActions: [ConversationAction] {
        _registro.access(self, keyPath: \.pendingActions)
        return _trava.com { _pendentes }
    }

    // MARK: ações

    public final func perform(_ actions: [ConversationAction]) async throws {
        guard !actions.isEmpty else { throw _ErroLCK.transacao(3, "a transação não tem ações") }
        try _trava.com {
            guard !_invalido else { throw _ErroLCK.transacao(0, "o gerente foi invalidado") }
            var novas = Set<UUID>()
            for a in actions {
                if case .idle = a._estado {} else { throw _ErroLCK.transacao(6, "a ação já foi pedida") }
                let existe = _conversas.contains { $0.uuid == a._conversa } || novas.contains(a._conversa)
                if let s = a as? StartConversationAction {
                    if existe { throw _ErroLCK.transacao(5, "já existe uma conversa com esse UUID") }
                    if s.isVideo && !configuration.supportsVideo { throw _ErroLCK.transacao(6, "a configuração não aceita vídeo") }
                    if s.handles.contains(where: { !configuration.supportedHandleTypes.contains($0.type) }) {
                        throw _ErroLCK.transacao(6, "tipo de handle não aceito pela configuração")
                    }
                    if Set(_grupo.values).count + novas.count >= max(configuration.maximumConversationGroups, 1) {
                        throw _ErroLCK.transacao(7, "o limite de grupos de conversa foi atingido")
                    }
                    novas.insert(a._conversa)
                } else {
                    if !existe { throw _ErroLCK.transacao(4, "conversa desconhecida") }
                    if let m = a as? MergeConversationAction {
                        guard _conversas.contains(where: { $0.uuid == m.conversationUUIDToMergeWith }) else {
                            throw _ErroLCK.transacao(4, "conversa desconhecida")
                        }
                        let g1 = _grupo[a._conversa], g2 = _grupo[m.conversationUUIDToMergeWith]
                        let total = _grupo.values.filter { $0 == g1 || $0 == g2 }.count
                        if total > max(configuration.maximumConversationsPerConversationGroup, 1) {
                            throw _ErroLCK.transacao(6, "o grupo passaria do limite de conversas")
                        }
                    }
                }
            }
        }
        var criadas: [Conversation] = []
        _registro.withMutation(of: self, keyPath: \.pendingActions) {
            _registro.withMutation(of: self, keyPath: \.conversations) {
                _trava.com {
                    for a in actions {
                        _ = a._termina(.running)
                        a._gerente = self
                        _pendentes.append(a)
                        if let s = a as? StartConversationAction {
                            let c = Conversation(uuid: s._conversa, saida: true)
                            c._membros = Set(s.handles)
                            c._video = s.isVideo
                            if s.isVideo { c._capacidades.insert(.video) }
                            _conversas.append(c)
                            _grupo[c.uuid] = c.uuid
                            criadas.append(c)
                        }
                    }
                }
            }
        }
        let novas = criadas
        DispatchQueue.main.async { [self] in
            for c in novas { delegate?.conversationManager(self, conversationChanged: c) }
            for a in actions { delegate?.conversationManager(self, perform: a) }
        }
        for a in actions {
            let espera = max(0, a._limite.timeIntervalSinceNow)
            DispatchQueue.main.asyncAfter(deadline: .now() + espera) { [weak self, weak a] in
                guard let self, let a else { return }
                self._esgotou(a)
            }
        }
    }

    public final func pendingConversationActions(of conversationActionClass: ConversationAction.Type,
                                                 for conversation: Conversation) -> [ConversationAction] {
        _trava.com {
            _pendentes.filter {
                $0._conversa == conversation.uuid
                    && (conversationActionClass == ConversationAction.self || type(of: $0) == conversationActionClass)
            }
        }
    }

    func _tiraPendente(_ a: ConversationAction) -> Bool {
        var achou = false
        _registro.withMutation(of: self, keyPath: \.pendingActions) {
            _trava.com {
                if let i = _pendentes.firstIndex(where: { $0 === a }) { _pendentes.remove(at: i); achou = true }
            }
        }
        return achou
    }

    func _conversa(_ u: UUID) -> Conversation? { _trava.com { _conversas.first { $0.uuid == u } } }

    func _concluida(_ a: ConversationAction, data: Date) {
        guard _tiraPendente(a), let c = _conversa(a._conversa) else { return }
        switch a {
        case is StartConversationAction:
            c._trava.com { c._inicio = data }
            c._mudaEstado(.joining)
        case is JoinConversationAction:
            c._mudaEstado(.joined)
            c._trava.com { c._conectada = data }
        case is EndConversationAction:
            _encerra(c, data: data, motivo: nil)
            return
        case let p as PauseConversationAction:
            c._mudaEstado(p.isPaused ? .paused : .joined)
        case let m as MergeConversationAction:
            _trava.com {
                let destino = _grupo[m.conversationUUIDToMergeWith] ?? m.conversationUUIDToMergeWith
                let origem = _grupo[m._conversa] ?? m._conversa
                for (k, v) in _grupo where v == origem { _grupo[k] = destino }
            }
        case is UnmergeConversationAction:
            _trava.com { _grupo[a._conversa] = a._conversa }
        default:
            break   // calar e tocar tons não mudam o estado da conversa
        }
        _avisa(c)
    }

    func _falhou(_ a: ConversationAction) {
        guard _tiraPendente(a) else { return }
        // uma conversa que não conseguiu começar não existe
        if a is StartConversationAction, let c = _conversa(a._conversa), c.state == .idle {
            _encerra(c, data: Date(), motivo: .failed)
        }
    }

    func _esgotou(_ a: ConversationAction) {
        guard case .running = a.state, a._termina(.failed(reason: "timedOut")) else { return }
        _ = _tiraPendente(a)
        delegate?.conversationManager(self, timedOutPerforming: a)
        if a is StartConversationAction, let c = _conversa(a._conversa), c.state == .idle {
            _encerra(c, data: Date(), motivo: .failed)
        }
    }

    func _encerra(_ c: Conversation, data: Date, motivo: Conversation.EndedReason?) {
        c._mudaEstado(.left)
        // as ações que ainda esperavam por essa conversa não têm mais sobre o que agir
        let orfas = _trava.com { _pendentes.filter { $0._conversa == c.uuid } }
        for a in orfas where a._termina(.failed(reason: "conversationEnded")) { _ = _tiraPendente(a) }
        _registro.withMutation(of: self, keyPath: \.conversations) {
            _trava.com {
                _conversas.removeAll { $0 === c }
                _grupo[c.uuid] = nil
            }
        }
        if configuration.includesConversationInRecents {
            ConversationHistoryManager.sharedInstance._registra(c, fim: data, motivo: motivo)
        }
        _avisa(c)
    }

    func _avisa(_ c: Conversation) {
        DispatchQueue.main.async { [self] in delegate?.conversationManager(self, conversationChanged: c) }
    }

    func _avisaInicio() {
        let avisar: Bool = _trava.com {
            guard !_comecou, !_invalido, delegate != nil else { return false }
            _comecou = true
            return true
        }
        if avisar { DispatchQueue.main.async { [self] in delegate?.conversationManagerDidBegin(self) } }
    }

    // MARK: relatos do app

    public final func reportNewIncomingConversation(uuid: UUID, update: Conversation.Update) async throws {
        let c: Conversation = try _trava.com {
            guard !_invalido else { throw _ErroLCK.entrada(0, "o gerente foi invalidado") }
            if _conversas.contains(where: { $0.uuid == uuid }) {
                throw _ErroLCK.entrada(2, "já existe uma conversa com esse UUID")
            }
            if Set(_grupo.values).count >= max(configuration.maximumConversationGroups, 1) {
                throw _ErroLCK.entrada(0, "o limite de grupos de conversa foi atingido")
            }
            return Conversation(uuid: uuid, saida: false)
        }
        c._aplica(update)
        _registro.withMutation(of: self, keyPath: \.conversations) {
            _trava.com {
                _conversas.append(c)
                _grupo[uuid] = uuid
            }
        }
        _avisa(c)
    }

    public final func reportConversationEvent(_ event: Conversation.Event, for conversation: Conversation) {
        guard let c = _conversa(conversation.uuid) else { return }
        switch event {
        case .conversationUpdated(let u):
            c._aplica(u)
        case .conversationStartedConnecting(let d):
            c._trava.com { c._inicio = d }
            c._mudaEstado(.joining)
        case .conversationConnected(let d):
            c._mudaEstado(.joined)
            c._trava.com { c._conectada = d }
        case .conversationEnded(let d, let motivo):
            _encerra(c, data: d, motivo: motivo)
            return
        }
        _avisa(c)
    }

    /// sem PushKit no mOS nenhum app tem o direito de push VoIP
    public final class func reportNewIncomingVoIPPushPayload(_ payload: [AnyHashable: Any]) async throws {
        throw _ErroLCK.entrada(1, "push VoIP indisponível: o app não tem o direito de push VoIP")
    }

    /// encerra o gerente: as ações pendentes falham, as conversas terminam e o delegate recebe o reset
    public final func invalidate() {
        let (acoes, conversas): ([ConversationAction], [Conversation]) = _trava.com {
            guard !_invalido else { return ([], []) }
            _invalido = true
            return (_pendentes, _conversas)
        }
        for a in acoes where a._termina(.failed(reason: "invalidated")) { _ = _tiraPendente(a) }
        for c in conversas { _encerra(c, data: Date(), motivo: .failed) }
        if !acoes.isEmpty || !conversas.isEmpty || _trava.com({ _comecou }) {
            DispatchQueue.main.async { [self] in delegate?.conversationManagerDidReset(self) }
        }
    }
}

extension ConversationManager: Observation.Observable {}
