// mOS — overlay Swift do GroupActivities, parte 1: o protocolo GroupActivity (identificador, ativação, sessões), o
// GroupActivityMetadata com os tipos dele (ActivityType, LifetimePolicy, Experience, BroadcastOptions,
// SceneAssociationBehavior) e Codable, o GroupActivityActivationResult, Participant e Participants, com as
// assinaturas do GroupActivities.swiftinterface do SDK; o código é do mOS.
//
// Como num Mac sem FaceTime nem SharePlay: não há conversa em andamento. prepareForActivation() responde
// .activationDisabled, activate() devolve false (a atividade não foi iniciada), GroupStateObserver fica com
// isEligibleForGroupSession == false e a sequência sessions() fica aberta e vazia (nenhuma sessão chega; termina
// quando a tarefa é cancelada). Os tipos de valor e o Codable funcionam de verdade.
import Foundation
import Dispatch
import CoreGraphics
import Combine

// MARK: - a conversa (FaceTime) por baixo das sessões

/// Uma sessão de grupo só existe dentro de uma conversa do FaceTime; o mOS não tem FaceTime nem SharePlay.
internal func _gaConversaAtiva() -> Bool {
    _GARegistroSessoes.compartilhado.conversaAtiva
}

/// As sessões que a conversa entrega, por identificador de atividade. Sem conversa, nenhum canal recebe nada.
internal final class _GARegistroSessoes: @unchecked Sendable {
    internal static let compartilhado = _GARegistroSessoes()
    private let _fila = DispatchQueue(label: "mos.groupactivities.sessoes")
    private var _canais: [String: _GACanal<AnyObject>] = [:]
    /// o transporte da conversa (FaceTime) é quem liga isto; no mOS não há
    private var _conversa = false

    private init() {}

    internal var conversaAtiva: Bool { _fila.sync { self._conversa } }

    internal func canal(_ identificador: String) -> _GACanal<AnyObject> {
        _fila.sync { () -> _GACanal<AnyObject> in
            if let c = self._canais[identificador] { return c }
            let c = _GACanal<AnyObject>()
            self._canais[identificador] = c
            return c
        }
    }

    internal func entregar<A: GroupActivity>(_ sessao: GroupSession<A>) {
        canal(A.activityIdentifier).enviar(sessao)
    }
}

// MARK: - GroupActivityActivationResult

/// A resposta de prepareForActivation().
public enum GroupActivityActivationResult: Sendable {
    case activationPreferred
    case activationDisabled
    case cancelled
}

// MARK: - GroupActivity

/// Uma atividade que os participantes de uma conversa fazem juntos.
public protocol GroupActivity: Decodable, Encodable {
    static var activityIdentifier: String { get }
    var metadata: GroupActivityMetadata { get async }
    static func _identifiable(by activityIdentifier: String) -> Bool
    static func _identifiable(by activityIdentifier: String, staticIdentifier: String?) -> Bool
}

extension GroupActivity {
    /// o padrão é o nome completo do tipo (módulo.Tipo)
    public static var activityIdentifier: String {
        String(reflecting: Self.self)
    }

    public static func _identifiable(by activityIdentifier: String) -> Bool {
        activityIdentifier == Self.activityIdentifier
    }

    public static func _identifiable(by activityIdentifier: String, staticIdentifier: String?) -> Bool {
        if Self._identifiable(by: activityIdentifier) { return true }
        if let fixo = staticIdentifier { return fixo == Self.activityIdentifier }
        return false
    }
}

extension GroupActivity {
    /// Sem conversa em andamento não há com quem compartilhar: a ativação fica desabilitada.
    public func prepareForActivation() async -> GroupActivityActivationResult {
        _gaConversaAtiva() ? .activationPreferred : .activationDisabled
    }

    /// Inicia a atividade na conversa em andamento; sem conversa, ela não começa (false).
    public func activate() async throws -> Bool {
        guard _gaConversaAtiva() else { return false }
        // valida o que vai para os outros participantes, como o framework faz antes de ativar
        let dados = await metadata
        _ = try JSONEncoder().encode(self)
        _ = try JSONEncoder().encode(dados)
        let sessao = GroupSession<Self>(_atividade: self, local: Participant(id: UUID()), iniciadaAqui: true)
        _GARegistroSessoes.compartilhado.entregar(sessao)
        return true
    }
}

extension GroupActivity {
    public typealias Sessions = GroupSession<Self>.Sessions

    /// As sessões desta atividade que a conversa entrega; sem conversa, a sequência não recebe nada.
    public static func sessions() -> Self.Sessions {
        GroupSession<Self>.Sessions(_canal: _GARegistroSessoes.compartilhado.canal(Self.activityIdentifier))
    }
}

// MARK: - BroadcastOptions e SceneAssociationBehavior

/// As opções de transmissão preferidas da atividade.
public struct BroadcastOptions: OptionSet, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }

    public static let mirroredVideo = BroadcastOptions(rawValue: 1 << 0)
}

/// A cena do app que recebe a sessão.
public struct SceneAssociationBehavior: Equatable, Sendable {
    internal enum _Tipo: Equatable, Sendable {
        case padrao
        case nenhuma
        case conteudo(String)
    }

    internal let _tipo: _Tipo

    internal init(_tipo: _Tipo) {
        self._tipo = _tipo
    }

    /// no corpo do tipo (não numa extensão) para sair o descritor de propriedade, como no SDK
    public static let `default` = SceneAssociationBehavior(_tipo: .padrao)
    public static let none = SceneAssociationBehavior(_tipo: .nenhuma)

    /// a forma textual do Codable do GroupActivityMetadata
    internal var _texto: String {
        switch _tipo {
        case .padrao: return "default"
        case .nenhuma: return "none"
        case .conteudo(let id): return "content:" + id
        }
    }

    internal init?(_texto t: String) {
        if t == "default" {
            _tipo = .padrao
        } else if t == "none" {
            _tipo = .nenhuma
        } else if t.hasPrefix("content:") {
            _tipo = .conteudo(String(t.dropFirst("content:".count)))
        } else {
            return nil
        }
    }
}

extension SceneAssociationBehavior {
    public static func content(_ contentIdentifier: String) -> SceneAssociationBehavior {
        SceneAssociationBehavior(_tipo: .conteudo(contentIdentifier))
    }
}

// MARK: - GroupActivityMetadata

/// O que o sistema mostra sobre a atividade (título, imagem, tipo) e como a sessão se comporta.
public struct GroupActivityMetadata: Equatable, Sendable {
    public struct ActivityType: Hashable, Sendable {
        internal let _id: String

        internal init(_id: String) {
            self._id = _id
        }

        public static let generic = ActivityType(_id: "generic")
        public static let listenTogether = ActivityType(_id: "listenTogether")
        public static let watchTogether = ActivityType(_id: "watchTogether")
        public static let playTogether = ActivityType(_id: "playTogether")
        public static let workoutTogether = ActivityType(_id: "workoutTogether")
        public static let shopTogether = ActivityType(_id: "shopTogether")
        public static let readTogether = ActivityType(_id: "readTogether")
        public static let exploreTogether = ActivityType(_id: "exploreTogether")
        public static let learnTogether = ActivityType(_id: "learnTogether")
        public static let createTogether = ActivityType(_id: "createTogether")
    }

    public struct LifetimePolicy: Hashable, Sendable {
        internal let _id: String

        internal init(_id: String) {
            self._id = _id
        }

        public static let automatic = LifetimePolicy(_id: "automatic")
        public static let endsWhenInitiatorLeaves = LifetimePolicy(_id: "endsWhenInitiatorLeaves")
    }

    public var type: GroupActivityMetadata.ActivityType
    public var title: String?
    public var subtitle: String?
    public var previewImage: CGImage?
    public var fallbackURL: URL?
    public var preferredBroadcastOptions: BroadcastOptions
    public var supportsContinuationOnTV: Bool
    public var sceneAssociationBehavior: SceneAssociationBehavior
    public var lifetimePolicy: GroupActivityMetadata.LifetimePolicy

    public init() {
        type = .generic
        title = nil
        subtitle = nil
        previewImage = nil
        fallbackURL = nil
        preferredBroadcastOptions = []
        supportsContinuationOnTV = false
        sceneAssociationBehavior = .default
        lifetimePolicy = .automatic
    }

    /// a imagem é a mesma quando é o mesmo objeto CGImage
    public static func == (a: GroupActivityMetadata, b: GroupActivityMetadata) -> Bool {
        a.type == b.type && a.title == b.title && a.subtitle == b.subtitle && a.previewImage === b.previewImage
            && a.fallbackURL == b.fallbackURL && a.preferredBroadcastOptions == b.preferredBroadcastOptions
            && a.supportsContinuationOnTV == b.supportsContinuationOnTV
            && a.sceneAssociationBehavior == b.sceneAssociationBehavior && a.lifetimePolicy == b.lifetimePolicy
    }
}

extension GroupActivityMetadata: Codable {
    internal enum _Chaves: String, CodingKey {
        case type, title, subtitle, previewImage, fallbackURL, preferredBroadcastOptions, supportsContinuationOnTV
        case sceneAssociationBehavior, lifetimePolicy
    }

    /// os campos ausentes ficam com o valor de init(); a imagem vai como PNG
    public init(from decoder: any Decoder) throws {
        self.init()
        let c = try decoder.container(keyedBy: _Chaves.self)
        if let t = try c.decodeIfPresent(String.self, forKey: .type) { type = ActivityType(_id: t) }
        title = try c.decodeIfPresent(String.self, forKey: .title)
        subtitle = try c.decodeIfPresent(String.self, forKey: .subtitle)
        if let png = try c.decodeIfPresent(Data.self, forKey: .previewImage) {
            guard let img = _gaImagemDePNG(png) else {
                throw DecodingError.dataCorruptedError(forKey: .previewImage, in: c,
                                                       debugDescription: "previewImage não é uma imagem válida")
            }
            previewImage = img
        }
        fallbackURL = try c.decodeIfPresent(URL.self, forKey: .fallbackURL)
        if let o = try c.decodeIfPresent(Int.self, forKey: .preferredBroadcastOptions) {
            preferredBroadcastOptions = BroadcastOptions(rawValue: o)
        }
        if let tv = try c.decodeIfPresent(Bool.self, forKey: .supportsContinuationOnTV) { supportsContinuationOnTV = tv }
        if let cena = try c.decodeIfPresent(String.self, forKey: .sceneAssociationBehavior) {
            guard let s = SceneAssociationBehavior(_texto: cena) else {
                throw DecodingError.dataCorruptedError(forKey: .sceneAssociationBehavior, in: c,
                                                       debugDescription: "sceneAssociationBehavior desconhecido: \(cena)")
            }
            sceneAssociationBehavior = s
        }
        if let v = try c.decodeIfPresent(String.self, forKey: .lifetimePolicy) { lifetimePolicy = LifetimePolicy(_id: v) }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(type._id, forKey: .type)
        try c.encodeIfPresent(title, forKey: .title)
        try c.encodeIfPresent(subtitle, forKey: .subtitle)
        if let img = previewImage {
            guard let png = _gaPNG(img) else {
                throw EncodingError.invalidValue(img, EncodingError.Context(codingPath: c.codingPath,
                                                                            debugDescription: "previewImage não pôde ser codificada em PNG"))
            }
            try c.encode(png, forKey: .previewImage)
        }
        try c.encodeIfPresent(fallbackURL, forKey: .fallbackURL)
        try c.encode(preferredBroadcastOptions.rawValue, forKey: .preferredBroadcastOptions)
        try c.encode(supportsContinuationOnTV, forKey: .supportsContinuationOnTV)
        try c.encode(sceneAssociationBehavior._texto, forKey: .sceneAssociationBehavior)
        try c.encode(lifetimePolicy._id, forKey: .lifetimePolicy)
    }
}

extension GroupActivityMetadata {
    @available(*, deprecated, renamed: "ActivityType")
    public enum Experience: Int, Codable {
        case watchTogether, listenTogether
    }

    @available(*, deprecated, renamed: "type")
    public var experience: GroupActivityMetadata.Experience? {
        get {
            if type == .watchTogether { return .watchTogether }
            if type == .listenTogether { return .listenTogether }
            return nil
        }
        set {
            switch newValue {
            case .some(.watchTogether): type = .watchTogether
            case .some(.listenTogether): type = .listenTogether
            case .none: type = .generic
            }
        }
    }

    @available(*, deprecated, renamed: "title")
    public var localizedTitle: String? {
        get { title }
        set { title = newValue }
    }

    @available(*, deprecated, renamed: "subtitle")
    public var localizedSubtitle: String? {
        get { subtitle }
        set { subtitle = newValue }
    }
}

// MARK: - a imagem de prévia em PNG (ImageIO do libSystem, GroupActivities_mos.h)

internal func _gaPNG(_ imagem: CGImage) -> Data? {
    guard let saida = GAMOSDadosCriar(nil, 0),
          let destino = GAMOSDestinoCriar(saida, "public.png"._bridgeToObjectiveC(), 1, nil) else { return nil }
    GAMOSDestinoAdicionar(destino, imagem, nil)
    guard GAMOSDestinoFinalizar(destino), let bytes = GAMOSDadosBytes(saida) else { return nil }
    let n = GAMOSDadosTamanho(saida)
    return n > 0 ? Data(bytes: bytes, count: n) : nil
}

internal func _gaImagemDePNG(_ dados: Data) -> CGImage? {
    guard let fonte = GAMOSFonteCriar(dados._bridgeToObjectiveC(), nil) else { return nil }
    return GAMOSFonteImagem(fonte, 0, nil)
}

// MARK: - Participant e Participants

/// Um participante da sessão (um aparelho na conversa).
public struct Participant: Hashable, Identifiable, Sendable {
    public let id: UUID
    public typealias ID = UUID

    internal init(id: UUID) {
        self.id = id
    }
}

extension Participant: CustomStringConvertible {
    public var description: String {
        "Participant(id: \(id))"
    }
}

/// A quem uma mensagem vai.
public enum Participants: Sendable {
    case all
    case only(Set<Participant>)
}

extension Participants {
    public static func only(_ participant: Participant) -> Participants {
        Participants.only(Set([participant]))
    }

    /// os destinatários entre os participantes ativos (o remetente não recebe a própria mensagem)
    internal func _destinos(ativos: Set<Participant>, local: Participant) -> Set<Participant> {
        var r: Set<Participant>
        switch self {
        case .all: r = ativos
        case .only(let alguns): r = ativos.intersection(alguns)
        }
        r.remove(local)
        return r
    }
}

/// O identificador estável de um tipo de mensagem do GroupSessionMessenger.
public protocol CustomMessageIdentifiable {
    static var messageIdentifier: String { get }
}

// MARK: - os erros do overlay

internal enum _GAErro: Error, LocalizedError {
    case sessaoNaoUnida
    case sessaoDeixada
    case sessaoEncerrada
    case anexoDesconhecido
    case semMetadados
    /// bytes e tipo da mensagem que teria destinatários
    case semTransporte(Int, String)

    var errorDescription: String? {
        switch self {
        case .sessaoNaoUnida: return "The group session isn't joined."
        case .sessaoDeixada: return "The local participant left the group session."
        case .sessaoEncerrada: return "The group session ended."
        case .anexoDesconhecido: return "The attachment isn't in the group session journal."
        case .semMetadados: return "The attachment has no metadata."
        case .semTransporte(let n, let tipo): return "No conversation transport to deliver the \(tipo) message (\(n) bytes)."
        }
    }
}

// MARK: - canal de valores para as AsyncSequence (cada inscrito tem a sua fila; termina com cancelamento ou fechar())

internal final class _GACanal<Valor>: @unchecked Sendable {
    private let _fila = DispatchQueue(label: "mos.groupactivities.canal")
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
internal final class _GAInscricao<Valor>: @unchecked Sendable {
    internal let canal: _GACanal<Valor>
    internal let id: UInt64

    internal init(_ canal: _GACanal<Valor>) {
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
