// mOS — overlay Swift do PermissionKit (onda 14): perguntas de permissão para o responsável (Pedir para Aprovar),
// tópicos de comunicação e de atualização relevante, escolhas, respostas, o AskCenter e os CommunicationLimits, com as
// declarações do PermissionKit.swiftinterface do SDK.
//
// No macOS a pergunta segue pelo Compartilhamento Familiar até o aparelho do responsável, e a resposta volta pelo
// AskCenter. O mOS não tem Compartilhamento Familiar nem Tempo de Uso: nenhuma resposta chega (os fluxos de respostas
// ficam abertos e vazios, como numa conta sem responsável), e os contatos conhecidos são só os que uma resposta de
// aprovação já liberou neste usuário (em ~/Library/Application Support/com.apple.PermissionKit). Os tipos de valor
// são completos, com a mesma codificação JSON do macOS (as chaves e a forma de cada tipo foram conferidas no Mac).
import Foundation
import CoreGraphics

// MARK: - erros

public enum AskError: LocalizedError {
    case unknown
    case invalidQuestion
    case contactSyncNotSetup
    case communicationLimitsNotEnabled
    case notAvailable
    @available(*, deprecated, message: "The underlying error is now propogated directly.")
    case systemError(underlyingError: any Error)

    public var errorDescription: String? {
        switch self {
        case .unknown: return "An unknown error occurred."
        case .invalidQuestion: return "The permission request is invalid."
        case .contactSyncNotSetup: return "Contact sync must be enabled to send permission requests."
        case .communicationLimitsNotEnabled: return "Communication limits must be enabled to send permission requests."
        case .notAvailable: return "The user is not eligible to send this permission request."
        case .systemError(let e): return (e as NSError).localizedDescription
        }
    }
}

// MARK: - tópicos

public protocol QuestionTopic: Decodable, Encodable {
    static var id: String { get }
}

public struct CommunicationHandle: Hashable, Codable, Sendable {
    public enum Kind: Codable, Sendable {   // Sendable é marcador: não muda o ABI
        case phoneNumber
        case emailAddress
        case custom

        /// o número com que o tipo vai dentro do identificador codificado (_handle.kind)
        internal var _numero: Int {
            switch self { case .phoneNumber: return 0; case .emailAddress: return 1; case .custom: return 2 }
        }
        internal init?(_numero n: Int) {
            switch n { case 0: self = .phoneNumber; case 1: self = .emailAddress; case 2: self = .custom; default: return nil }
        }
    }

    public var value: String
    public var kind: Kind

    public init(value: String, kind: Kind) {
        self.value = value
        self.kind = kind
    }

    private enum ChavesExternas: String, CodingKey { case _handle }
    private enum Chaves: String, CodingKey { case kind, value }

    public static func == (a: CommunicationHandle, b: CommunicationHandle) -> Bool {
        a.value == b.value && a.kind == b.kind
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(value)
        hasher.combine(kind)
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: ChavesExternas.self)
        var h = c.nestedContainer(keyedBy: Chaves.self, forKey: ._handle)
        try h.encode(kind._numero, forKey: .kind)
        try h.encode(value, forKey: .value)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: ChavesExternas.self)
        let h = try c.nestedContainer(keyedBy: Chaves.self, forKey: ._handle)
        let n = try h.decode(Int.self, forKey: .kind)
        guard let k = Kind(_numero: n) else {
            throw DecodingError.dataCorruptedError(forKey: .kind, in: h, debugDescription: "tipo de identificador desconhecido: \(n)")
        }
        kind = k
        value = try h.decode(String.self, forKey: .value)
    }
}

public struct CommunicationTopic: QuestionTopic {
    public static let id: String = "com.apple.parentalconsent.communicationlimits"

    public var personInformation: [PersonInformation]
    public var actions: Set<Action>

    public init(personInformation: [PersonInformation], actions: Set<Action>) {
        self.personInformation = personInformation
        self.actions = actions
    }
    public init(personInformation: [PersonInformation]) {
        self.init(personInformation: personInformation, actions: [])
    }

    private enum Chaves: String, CodingKey { case actions, personInformation }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        // ordem estável: a ordem de declaração das ações
        try c.encode(Action._todas.filter { actions.contains($0) }, forKey: .actions)
        try c.encode(personInformation, forKey: .personInformation)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        actions = Set(try c.decodeIfPresent([Action].self, forKey: .actions) ?? [])
        personInformation = try c.decodeIfPresent([PersonInformation].self, forKey: .personInformation) ?? []
    }
}

extension CommunicationTopic {
    public enum Action: Codable {
        case friend
        case follow
        case beFollowed
        case call
        case message
        case videoCall
        case audioCall
        case communicate
        case chat
        case connect

        internal static let _todas: [Action] = [.friend, .follow, .beFollowed, .call, .message, .videoCall,
                                                .audioCall, .communicate, .chat, .connect]
    }
}

extension CommunicationTopic {
    public struct PersonInformation: Codable {
        public var handle: CommunicationHandle
        public var nameComponents: PersonNameComponents?
        public var avatarImage: CGImage?

        public init(handle: CommunicationHandle, nameComponents: PersonNameComponents? = nil, avatarImage: CGImage? = nil) {
            self.handle = handle
            self.nameComponents = nameComponents
            self.avatarImage = avatarImage
        }

        // a foto vai em PNG (avatarImageData), como no macOS
        private enum Chaves: String, CodingKey { case handle, nameComponents, avatarImageData }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chaves.self)
            handle = try c.decode(CommunicationHandle.self, forKey: .handle)
            nameComponents = try c.decodeIfPresent(PersonNameComponents.self, forKey: .nameComponents)
            if let d = try c.decodeIfPresent(Data.self, forKey: .avatarImageData) {
                avatarImage = _pkImagemDePNG(d)
            } else {
                avatarImage = nil
            }
        }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chaves.self)
            try c.encode(handle, forKey: .handle)
            try c.encodeIfPresent(nameComponents, forKey: .nameComponents)
            if let img = avatarImage, let png = _pkPNG(img) {
                try c.encode(png, forKey: .avatarImageData)
            }
        }
    }
}

public struct SignificantAppUpdateTopic: QuestionTopic {
    public static let id: String = "com.apple.parentalconsent.significantappupdate"

    public let description: String

    public init(description: String) { self.description = description }

    private enum Chaves: String, CodingKey { case description }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(description, forKey: .description)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        description = try c.decode(String.self, forKey: .description)
    }
}

// MARK: - escolhas

public struct PermissionChoice: Identifiable, Hashable, Codable {
    public enum Answer: Codable {
        case approval
        case denial

        internal var _numero: Int { self == .approval ? 1 : 2 }
    }

    public static let approve = PermissionChoice(_id: "com.apple.parentalconsent.choice.approve", title: "Approve", answer: .approval)
    public static let decline = PermissionChoice(_id: "com.apple.parentalconsent.choice.deny", title: "Decline", answer: .denial)

    public var id: String { _id }
    public var title: String
    public var answer: Answer

    private let _id: String

    internal init(_id: String, title: String, answer: Answer) {
        self._id = _id
        self.title = title
        self.answer = answer
    }

    public typealias ID = String

    /// a escolha é identificada pelo id (o título pode ser trocado pelo app)
    public static func == (lhs: PermissionChoice, rhs: PermissionChoice) -> Bool { lhs._id == rhs._id }
    public func hash(into hasher: inout Hasher) { hasher.combine(_id) }

    private enum ChavesExternas: String, CodingKey { case askToAnswerChoice }
    private enum Chaves: String, CodingKey { case id, kind, title }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: ChavesExternas.self)
        var e = c.nestedContainer(keyedBy: Chaves.self, forKey: .askToAnswerChoice)
        try e.encode(_id, forKey: .id)
        try e.encode(answer._numero, forKey: .kind)
        try e.encode(title, forKey: .title)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: ChavesExternas.self)
        let e = try c.nestedContainer(keyedBy: Chaves.self, forKey: .askToAnswerChoice)
        _id = try e.decode(String.self, forKey: .id)
        title = try e.decodeIfPresent(String.self, forKey: .title) ?? ""
        switch try e.decode(Int.self, forKey: .kind) {
        case 1: answer = .approval
        case 2: answer = .denial
        case let n: throw DecodingError.dataCorruptedError(forKey: .kind, in: e, debugDescription: "tipo de escolha desconhecido: \(n)")
        }
    }
}

// MARK: - fluxos (macOS 27)

public enum PermissionFlow: Sendable {
    case acknowledgmentAlert
    case askToApprove
    case approveInPerson
}

public enum PermissionResult: Sendable {
    case askToApprove(didSend: Bool)
    case approveInPerson(approved: Bool)
    case cancel
}

// MARK: - perguntas e respostas

final public class PermissionQuestion<Topic>: Identifiable, Codable where Topic: QuestionTopic {
    final public let id: UUID
    final public let topic: Topic
    final public var choices: [PermissionChoice] { _escolhas }
    final public var defaultChoice: PermissionChoice { _padrao }
    final public var expirationDate: Date?

    private let _escolhas: [PermissionChoice]
    private let _padrao: PermissionChoice
    /// título e subtítulo da folha (o PermissionKit preenche pelo tópico; ficam vazios até lá)
    private let _titulo: String
    private let _subtitulo: String

    internal init(_topic topic: Topic) {
        self.id = UUID()
        self.topic = topic
        self._escolhas = [.approve, .decline]
        self._padrao = .decline
        self._titulo = ""
        self._subtitulo = ""
        self.expirationDate = nil
    }

    public typealias ID = UUID

    private enum Chaves: String, CodingKey { case id, topic, choices, defaultChoice, title, subtitle, expirationDate }

    final public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(_titulo, forKey: .title)
        try c.encode(_subtitulo, forKey: .subtitle)
        try c.encode(topic, forKey: .topic)
        try c.encode(_padrao, forKey: .defaultChoice)
        try c.encode(id, forKey: .id)
        try c.encode(_escolhas, forKey: .choices)
        try c.encodeIfPresent(expirationDate, forKey: .expirationDate)
    }
    public required init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        id = try c.decode(UUID.self, forKey: .id)
        topic = try c.decode(Topic.self, forKey: .topic)
        _escolhas = try c.decodeIfPresent([PermissionChoice].self, forKey: .choices) ?? [.approve, .decline]
        _padrao = try c.decodeIfPresent(PermissionChoice.self, forKey: .defaultChoice) ?? .decline
        _titulo = try c.decodeIfPresent(String.self, forKey: .title) ?? ""
        _subtitulo = try c.decodeIfPresent(String.self, forKey: .subtitle) ?? ""
        expirationDate = try c.decodeIfPresent(Date.self, forKey: .expirationDate)
    }

    @objc deinit {}
}

extension PermissionQuestion where Topic == CommunicationTopic {
    convenience public init(communicationTopic: Topic) {
        self.init(_topic: communicationTopic)
    }
    convenience public init(handles: [CommunicationHandle]) {
        self.init(_topic: CommunicationTopic(personInformation: handles.map { .init(handle: $0) }))
    }
    convenience public init(handle: CommunicationHandle) {
        self.init(handles: [handle])
    }
}

extension PermissionQuestion where Topic == SignificantAppUpdateTopic {
    convenience public init(significantAppUpdateTopic: Topic) {
        self.init(_topic: significantAppUpdateTopic)
    }
}

public struct PermissionResponse<Topic> where Topic: QuestionTopic {
    public let question: PermissionQuestion<Topic>
    public let choice: PermissionChoice

    internal init(question: PermissionQuestion<Topic>, choice: PermissionChoice) {
        self.question = question
        self.choice = choice
    }
}

// MARK: - AskCenter

/// trava simples para o estado compartilhado do AskCenter
internal final class _PKTrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<T>(_ f: () throws -> T) rethrows -> T { pthread_mutex_lock(m); defer { pthread_mutex_unlock(m) }; return try f() }
}

final public class AskCenter {
    public static let shared: AskCenter = AskCenter()

    private let trava = _PKTrava()
    /// os ouvintes abertos por tópico (id do tópico -> entregas)
    private var ouvintes: [String: [UUID: (Any) -> Void]] = [:]

    private init() {}

    /// As respostas do responsável às perguntas do app sobre o tópico. O fluxo fica aberto enquanto quem o lê não
    /// cancela; no mOS nenhuma resposta chega (sem Compartilhamento Familiar), como numa conta sem responsável.
    final public func responses<Topic>(for topicType: Topic.Type) -> some AsyncSequence<PermissionResponse<Topic>, Never> where Topic: QuestionTopic {
        let (fluxo, cont) = AsyncStream<PermissionResponse<Topic>>.makeStream()
        let chave = UUID()
        let topico = Topic.id
        trava.com {
            ouvintes[topico, default: [:]][chave] = { r in
                if let r = r as? PermissionResponse<Topic> { cont.yield(r) }
            }
        }
        cont.onTermination = { [weak self] _ in
            guard let self else { return }
            self.trava.com { _ = self.ouvintes[topico]?.removeValue(forKey: chave) }
        }
        return fluxo
    }

    /// entrega uma resposta a quem ouve o tópico (o caminho por onde a resposta do responsável chegaria)
    internal func _entregar<Topic>(_ resposta: PermissionResponse<Topic>) where Topic: QuestionTopic {
        if let t = resposta.question.topic as? CommunicationTopic, resposta.choice.answer == .approval {
            CommunicationLimits.current._registrar(t.personInformation.map(\.handle))
        }
        let lista = trava.com { Array((ouvintes[Topic.id] ?? [:]).values) }
        for f in lista { f(resposta) }
    }

    @objc deinit {}
}

// MARK: - CommunicationLimits

final public class CommunicationLimits {
    public static let current: CommunicationLimits = CommunicationLimits()

    private let trava = _PKTrava()

    /// ~/Library/Application Support/com.apple.PermissionKit/knownHandles.json
    private static var arquivo: URL? {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first?
            .appendingPathComponent("com.apple.PermissionKit", isDirectory: true)
            .appendingPathComponent("knownHandles.json", isDirectory: false)
    }

    private init() {}

    @available(*, deprecated, message: "Use AskCenter.responses(for:) instead.")
    final public var updates: some AsyncSequence<PermissionResponse<CommunicationTopic>, Never> {
        AskCenter.shared.responses(for: CommunicationTopic.self)
    }

    final public func isKnownHandle(_ handle: CommunicationHandle) async -> Bool {
        await knownHandles(in: [handle]).contains(handle)
    }

    /// os identificadores que o responsável já aprovou para este usuário
    final public func knownHandles(in handles: Set<CommunicationHandle>) async -> Set<CommunicationHandle> {
        let conhecidos = _conhecidos()
        return handles.filter { conhecidos.contains($0) }
    }

    private func _conhecidos() -> Set<CommunicationHandle> {
        trava.com {
            guard let a = Self.arquivo, let d = try? Data(contentsOf: a),
                  let l = try? JSONDecoder().decode([CommunicationHandle].self, from: d) else { return [] }
            return Set(l)
        }
    }

    internal func _registrar(_ novos: [CommunicationHandle]) {
        var todos = _conhecidos()
        for h in novos { todos.insert(h) }
        trava.com {
            guard let a = Self.arquivo, let d = try? JSONEncoder().encode(Array(todos)) else { return }
            try? FileManager.default.createDirectory(at: a.deletingLastPathComponent(), withIntermediateDirectories: true)
            try? d.write(to: a, options: .atomic)
        }
    }

    @objc deinit {}
}

// MARK: - a foto em PNG (ImageIO do libSystem, PermissionKit_mos.h)

internal func _pkPNG(_ imagem: CGImage) -> Data? {
    guard let saida = PKMOSDadosCriar(nil, 0),
          let destino = PKMOSDestinoCriar(saida, "public.png"._bridgeToObjectiveC(), 1, nil) else { return nil }
    PKMOSDestinoAdicionar(destino, imagem, nil)
    guard PKMOSDestinoFinalizar(destino), let bytes = PKMOSDadosBytes(saida) else { return nil }
    let n = PKMOSDadosTamanho(saida)
    return n > 0 ? Data(bytes: bytes, count: n) : nil
}

internal func _pkImagemDePNG(_ dados: Data) -> CGImage? {
    guard let fonte = PKMOSFonteCriar(dados._bridgeToObjectiveC(), nil) else { return nil }
    return PKMOSFonteImagem(fonte, 0, nil)
}
