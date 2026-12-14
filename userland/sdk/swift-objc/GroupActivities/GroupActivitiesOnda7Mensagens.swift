// mOS — overlay Swift do GroupActivities, parte 3: GroupSessionMessenger (modos de entrega, envio com callback e
// async, Messages<Message>) e GroupSessionJournal (anexos, Attachments, metadados), com as assinaturas do
// GroupActivities.swiftinterface do SDK; o código é do mOS.
//
// As mensagens vão aos outros participantes ativos da sessão e nunca voltam ao remetente. Sem conversa (FaceTime),
// a sessão só tem o participante local: o envio numa sessão unida termina sem erro e sem destinatário, fora dela
// falha, e as sequências de mensagens e de anexos terminam quando a sessão é invalidada.
// Fica de fora o que exige o CoreTransferable (GroupSessionJournal.add, Attachment.load e
// GroupActivityTransferRepresentation): o módulo dele é compilado depois deste overlay no build.
import Foundation
import Dispatch

// MARK: - a ligação de um messenger ou journal com a sessão (sem prender a sessão)

internal final class _GALigacao: @unchecked Sendable {
    internal let local: Participant
    private let _unida: () -> Bool
    private let _ativos: () -> Set<Participant>
    private let _registrar: (@escaping () -> Void) -> Void

    internal init<A: GroupActivity>(_ sessao: GroupSession<A>) {
        local = sessao.localParticipant
        _unida = { [weak sessao] in sessao?._unida ?? false }
        _ativos = { [weak sessao] in sessao?.activeParticipants ?? [] }
        _registrar = { [weak sessao] bloco in
            if let sessao { sessao._quandoInvalidar(bloco) } else { bloco() }
        }
    }

    internal var unida: Bool { _unida() }
    internal var ativos: Set<Participant> { _ativos() }

    internal func quandoInvalidar(_ bloco: @escaping () -> Void) {
        _registrar(bloco)
    }
}

/// uma mensagem que o transporte da conversa entregou (tipo nil: Data crua)
internal struct _GAMensagemRecebida: @unchecked Sendable {
    let tipo: String?
    let dados: Data
    let origem: Participant
}

/// o identificador de um tipo de mensagem: o do CustomMessageIdentifiable ou o nome completo do tipo
internal func _gaIdentificadorMensagem<M>(_ tipo: M.Type) -> String {
    if let proprio = tipo as? any CustomMessageIdentifiable.Type { return proprio.messageIdentifier }
    return String(reflecting: tipo)
}

// MARK: - GroupSessionMessenger

/// Troca mensagens entre os participantes de uma sessão.
final public class GroupSessionMessenger: @unchecked Sendable {
    final public let deliveryMode: GroupSessionMessenger.DeliveryMode
    internal let _ligacao: _GALigacao
    /// as mensagens que chegam do transporte da conversa (de outros participantes)
    internal let _recebidas = _GACanal<_GAMensagemRecebida>()

    public init<Activity>(session: GroupSession<Activity>) where Activity: GroupActivity {
        deliveryMode = .reliable
        _ligacao = _GALigacao(session)
        let canal = _recebidas
        _ligacao.quandoInvalidar { canal.fechar() }
    }

    public init<Activity>(session: GroupSession<Activity>, deliveryMode: GroupSessionMessenger.DeliveryMode) where Activity: GroupActivity {
        self.deliveryMode = deliveryMode
        _ligacao = _GALigacao(session)
        let canal = _recebidas
        _ligacao.quandoInvalidar { canal.fechar() }
    }

    /// o envio só vale numa sessão unida; os destinatários são os outros participantes ativos
    internal func _entregar(_ dados: Data, tipo: String?, para participantes: Participants) throws {
        guard _ligacao.unida else { throw _GAErro.sessaoNaoUnida }
        // sem outro participante ativo a mensagem não tem destinatário e o envio termina bem, como no macOS; com
        // destinatários, `dados` (do tipo `tipo`) iria pelo transporte da conversa, que o mOS não tem
        let destinos = participantes._destinos(ativos: _ligacao.ativos, local: _ligacao.local)
        guard destinos.isEmpty else { throw _GAErro.semTransporte(dados.count, tipo ?? "Data") }
    }
}

extension GroupSessionMessenger {
    public enum DeliveryMode: Sendable {
        case reliable
        case unreliable
    }
}

extension GroupSessionMessenger {
    public struct MessageContext: Sendable {
        public var source: Participant
    }
}

extension GroupSessionMessenger {
    final public func send<Message>(_ value: Message, to participants: Participants = .all, completion: @escaping ((any Error)?) -> Void) where Message: Decodable, Message: Encodable {
        let erro: (any Error)?
        do {
            let dados = try JSONEncoder().encode(value)
            try _entregar(dados, tipo: _gaIdentificadorMensagem(Message.self), para: participants)
            erro = nil
        } catch {
            erro = error
        }
        DispatchQueue.global().async { completion(erro) }
    }

    final public func send(_ value: Data, to participants: Participants = .all, completion: @escaping ((any Error)?) -> Void) {
        let erro: (any Error)?
        do {
            try _entregar(value, tipo: nil, para: participants)
            erro = nil
        } catch {
            erro = error
        }
        DispatchQueue.global().async { completion(erro) }
    }
}

extension GroupSessionMessenger {
    public struct Messages<Message>: AsyncSequence where Message: Decodable, Message: Encodable {
        public typealias Element = (Message, GroupSessionMessenger.MessageContext)
        internal let _canal: _GACanal<_GAMensagemRecebida>
        /// nil: Data crua (messages(of: Data.self))
        internal let _tipo: String?

        public func makeAsyncIterator() -> GroupSessionMessenger.Messages<Message>.Iterator {
            GroupSessionMessenger.Messages<Message>.Iterator(_inscricao: _GAInscricao(_canal), _tipo: _tipo)
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let _inscricao: _GAInscricao<_GAMensagemRecebida>
            internal let _tipo: String?

            /// só as mensagens deste tipo; as que não decodificam ficam de fora
            public mutating func next() async -> GroupSessionMessenger.Messages<Message>.Element? {
                while let m = await _inscricao.proximo() {
                    guard m.tipo == _tipo else { continue }
                    let contexto = GroupSessionMessenger.MessageContext(source: m.origem)
                    if _tipo == nil {
                        if let bruto = m.dados as? Message { return (bruto, contexto) }
                        continue
                    }
                    if let valor = try? JSONDecoder().decode(Message.self, from: m.dados) { return (valor, contexto) }
                }
                return nil
            }
        }
    }
}

extension GroupSessionMessenger.Messages: Sendable where Message: Sendable {}

extension GroupSessionMessenger.Messages.Iterator: Sendable where Message: Sendable {}

extension GroupSessionMessenger {
    final public func send<Message>(_ value: Message, to participants: Participants = .all) async throws where Message: Decodable, Message: Encodable {
        let dados = try JSONEncoder().encode(value)
        try _entregar(dados, tipo: _gaIdentificadorMensagem(Message.self), para: participants)
    }

    final public func send(_ value: Data, to participants: Participants = .all) async throws {
        try _entregar(value, tipo: nil, para: participants)
    }

    final public func messages<Message>(of type: Message.Type) -> GroupSessionMessenger.Messages<Message> where Message: Decodable, Message: Encodable {
        GroupSessionMessenger.Messages<Message>(_canal: _recebidas, _tipo: _gaIdentificadorMensagem(type))
    }

    final public func messages(of type: Data.Type) -> GroupSessionMessenger.Messages<Data> {
        GroupSessionMessenger.Messages<Data>(_canal: _recebidas, _tipo: nil)
    }
}

// MARK: - GroupSessionJournal

/// os anexos do journal e a sequência que avisa cada mudança da lista
internal final class _GADiario: @unchecked Sendable {
    private let _fila = DispatchQueue(label: "mos.groupactivities.journal")
    private var _anexos: [GroupSessionJournal.Attachment] = []
    internal let canal = _GACanal<[GroupSessionJournal.Attachment]>()

    internal var lista: [GroupSessionJournal.Attachment] { _fila.sync { self._anexos } }

    internal func remover(_ id: UUID) throws {
        let nova = _fila.sync { () -> [GroupSessionJournal.Attachment]? in
            guard let i = self._anexos.firstIndex(where: { $0.id == id }) else { return nil }
            self._anexos.remove(at: i)
            return self._anexos
        }
        guard let nova else { throw _GAErro.anexoDesconhecido }
        canal.enviar(nova)
    }
}

/// Os anexos (arquivos grandes) compartilhados numa sessão.
final public class GroupSessionJournal: @unchecked Sendable {
    final public var attachments: GroupSessionJournal.Attachments
    internal let _diario: _GADiario
    internal let _ligacao: _GALigacao

    /// init designado (não de conveniência) para sair também o ponto de entrada de inicialização (fc) do SDK
    public init<Activity>(session: GroupSession<Activity>) where Activity: GroupActivity {
        let ligacao = _GALigacao(session)
        let diario = _GADiario()
        self._diario = diario
        self._ligacao = ligacao
        self.attachments = GroupSessionJournal.Attachments(_diario: diario)
        ligacao.quandoInvalidar { [diario] in diario.canal.fechar() }
    }

    /// tira o anexo do journal da sessão unida
    final public func remove(attachment: GroupSessionJournal.Attachment) async throws {
        guard _ligacao.unida else { throw _GAErro.sessaoNaoUnida }
        try _diario.remover(attachment.id)
    }
}

extension GroupSessionJournal {
    public struct Attachment: Identifiable, Sendable {
        public var id: UUID
        /// os metadados JSON gravados com o anexo
        internal let _metadados: Data?

        internal init(id: UUID, _metadados: Data?) {
            self.id = id
            self._metadados = _metadados
        }

        public func loadMetadata<MetadataType>(of: MetadataType.Type) async throws -> MetadataType where MetadataType: Decodable, MetadataType: Encodable {
            guard let dados = _metadados else { throw _GAErro.semMetadados }
            return try JSONDecoder().decode(MetadataType.self, from: dados)
        }

        public typealias ID = UUID
    }
}

extension GroupSessionJournal {
    /// A lista atual dos anexos e, depois, cada mudança dela; termina quando a sessão acaba.
    public struct Attachments: AsyncSequence, @unchecked Sendable {
        public typealias Element = [GroupSessionJournal.Attachment]
        internal let _diario: _GADiario

        public func makeAsyncIterator() -> GroupSessionJournal.Attachments.Iterator {
            let inscricao = _GAInscricao(_diario.canal)
            return GroupSessionJournal.Attachments.Iterator(_atual: _diario.lista, _inscricao: inscricao)
        }

        public struct Iterator: AsyncIteratorProtocol, Sendable {
            internal var _atual: [GroupSessionJournal.Attachment]?
            internal let _inscricao: _GAInscricao<[GroupSessionJournal.Attachment]>

            public mutating func next() async -> GroupSessionJournal.Attachments.Element? {
                if let a = _atual {
                    _atual = nil
                    return a
                }
                return await _inscricao.proximo()
            }
        }
    }
}
