// mOS — NowPlaying.framework (Swift): sessões de mídia remotas (a mídia que toca noutro aparelho e que o app controla),
// os aparelhos e a extensão que as atende. Na Apple isso é do iPhone: o sistema guarda as sessões, mostra o controle e
// acorda a extensão por push. No mOS não há servidor de push nem o controle de sessões remotas do sistema: as sessões
// vivem no processo (start/sessions/update/end funcionam), nenhuma vira a primária do sistema
// (requestToBecomeSystemPrimary lança internalFailure) e não há token de push (nil, e o fluxo de tokens termina vazio).
// tools/build-frameworks-objc.sh

import Foundation
import Observation
import Darwin
import ExtensionFoundation

// MARK: - atributos e erros

public protocol RemoteMediaSessionAttributes: Decodable, Encodable {
    var id: String { get }
}

public enum RemoteMediaSessionError: Error {
    case invalidAttributes
    case internalFailure
}

// MARK: - a sessão remota

/// as sessões remotas vivas do processo, por tipo de atributos
@MainActor final class _CentroRemotas {
    static let shared = _CentroRemotas()
    var sessoes: [ObjectIdentifier: [AnyObject]] = [:]
}

@MainActor public class RemoteMediaSession<Attributes>: Identifiable where Attributes: RemoteMediaSessionAttributes {
    public final let id: String
    var _atributos: Attributes
    var _ativa = true
    let _registro = ObservationRegistrar()

    init(_ a: Attributes) {
        id = a.id
        _atributos = a
    }

    /// isolado no ator principal, como na Apple. O centro retém a sessão até end(), então ela só é liberada depois
    /// de sair da lista: não há nada a desfazer aqui
    isolated deinit {}


    /// sem o controle de sessões remotas do sistema nenhuma sessão é a primária
    public var isSystemPrimary: Bool {
        _registro.access(self, keyPath: \.isSystemPrimary)
        return false
    }

    static var _chave: ObjectIdentifier { ObjectIdentifier(Attributes.self) }

    /// os atributos precisam de id e de uma codificação válida (é o que o sistema guarda e entrega à extensão)
    public static func start(attributes: Attributes) async throws -> RemoteMediaSession<Attributes> {
        guard !attributes.id.isEmpty, (try? JSONEncoder().encode(attributes)) != nil else {
            throw RemoteMediaSessionError.invalidAttributes
        }
        let c = _CentroRemotas.shared
        var lista = c.sessoes[_chave] ?? []
        if let ja = lista.lazy.compactMap({ $0 as? RemoteMediaSession<Attributes> }).first(where: { $0.id == attributes.id }) {
            ja._atributos = attributes
            return ja
        }
        let s = RemoteMediaSession(attributes)
        lista.append(s)
        c.sessoes[_chave] = lista
        return s
    }

    public static func sessions() async throws -> [RemoteMediaSession<Attributes>] {
        (_CentroRemotas.shared.sessoes[_chave] ?? []).compactMap { $0 as? RemoteMediaSession<Attributes> }
    }

    public func update(_ attributes: Attributes) async throws {
        guard _ativa else { throw RemoteMediaSessionError.internalFailure }
        guard attributes.id == id, (try? JSONEncoder().encode(attributes)) != nil else {
            throw RemoteMediaSessionError.invalidAttributes
        }
        _atributos = attributes
    }

    public func end() async throws {
        guard _ativa else { throw RemoteMediaSessionError.internalFailure }
        _ativa = false
        let k = RemoteMediaSession._chave
        _CentroRemotas.shared.sessoes[k]?.removeAll { $0 === self }
    }

    public func requestToBecomeSystemPrimary() async throws {
        throw RemoteMediaSessionError.internalFailure
    }

    /// sem servidor de push: nenhum token para iniciar sessões por push
    public static var pushToStartToken: Data? { nil }

    public static var pushToStartTokenUpdates: AsyncStream<Data> {
        AsyncStream { $0.finish() }
    }
}

extension RemoteMediaSession: Observation.Observable {}

// MARK: - aparelhos

public struct MediaDevice: Identifiable, Equatable, Sendable {
    public enum DeviceType: Codable, Equatable, Sendable {
        case speaker
        case tv
        case phone
        case tablet
        case wearable
        case desktop
        case laptop
        case setTopBox
        case mediaStick
        case gamingConsole
        case web
        case car
        case speakerGroup
        case tvAndSpeaker
    }

    public struct Capability: Sendable {
        enum _Tipo: Sendable {
            case absoluto(Float, @Sendable (Float) async throws -> Void)
            case relativo(@Sendable () async throws -> Void, @Sendable () async throws -> Void)
        }
        let _tipo: _Tipo

        public static func absoluteVolume(_ currentLevel: Float,
                                          onChange: @escaping @Sendable (_ newLevel: Float) async throws -> Void) -> MediaDevice.Capability {
            Capability(_tipo: .absoluto(min(max(currentLevel, 0), 1), onChange))
        }

        public static func relativeVolume(onIncrement: @escaping @Sendable () async throws -> Void,
                                          onDecrement: @escaping @Sendable () async throws -> Void) -> MediaDevice.Capability {
            Capability(_tipo: .relativo(onIncrement, onDecrement))
        }
    }

    public let id: String
    public let name: String
    public let type: MediaDevice.DeviceType
    public let capabilities: [MediaDevice.Capability]

    public init(id: String, name: String, type: MediaDevice.DeviceType, capabilities: [MediaDevice.Capability]) {
        self.id = id
        self.name = name
        self.type = type
        self.capabilities = capabilities
    }

    /// as capacidades são ações: dois aparelhos são iguais pelo id, nome, tipo e pelo nível de volume que declaram
    public static func == (lhs: MediaDevice, rhs: MediaDevice) -> Bool {
        func niveis(_ d: MediaDevice) -> [Float?] {
            d.capabilities.map { if case .absoluto(let n, _) = $0._tipo { return n } else { return nil } }
        }
        return lhs.id == rhs.id && lhs.name == rhs.name && lhs.type == rhs.type && niveis(lhs) == niveis(rhs)
    }
}

// MARK: - o representável remoto e a extensão

@MainActor public protocol RemoteMediaSessionRepresentable: Identifiable {
    associatedtype Attributes: RemoteMediaSessionAttributes
    var id: String { get }
    var content: (any MediaContentRepresentable)? { get }
    var playbackSnapshot: MediaPlaybackSnapshot? { get }
    var commands: [MediaCommand] { get }
    func update(_ attributes: Self.Attributes)
    var devices: [MediaDevice] { get }
}

extension RemoteMediaSessionRepresentable {
    /// sem servidor de push no mOS
    public var pushToken: Data? { nil }

    public var pushTokenUpdates: AsyncStream<Data> { AsyncStream { $0.finish() } }
}

@MainActor public protocol RemoteMediaSessionExtension<Attributes>: AppExtension {
    associatedtype Attributes where Self.Attributes == Self.Session.Attributes
    associatedtype Session: RemoteMediaSessionRepresentable
    func session(_ attributes: Self.Attributes) async throws -> Self.Session
}

@MainActor public final class RemoteMediaSessionExtensionConfiguration<Extension> where Extension: RemoteMediaSessionExtension {
    let _extensao: Extension
    nonisolated let _conexoes = _ConexoesXPC()

    public init(extension: Extension) {
        _extensao = `extension`
    }

}

/// as conexões aceitas pela configuração (accept é chamado fora do ator principal; o Foundation Swift do mOS não tem
/// NSLock: a trava é um pthread_mutex no heap)
final class _ConexoesXPC: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    private var lista: [NSXPCConnection] = []

    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        m.initialize(to: pthread_mutex_t())
        pthread_mutex_init(m, nil)
    }

    deinit {
        for c in lista { c.invalidate() }
        pthread_mutex_destroy(m)
        m.deinitialize(count: 1)
        m.deallocate()
    }

    func guarda(_ c: NSXPCConnection) {
        pthread_mutex_lock(m); lista.append(c); pthread_mutex_unlock(m)
    }
}

extension RemoteMediaSessionExtensionConfiguration: AppExtensionConfiguration {
    /// aceita a conexão do hospedeiro e a mantém aberta enquanto a configuração viver
    nonisolated public final func accept(connection: NSXPCConnection) -> Bool {
        _conexoes.guarda(connection)
        connection.resume()
        return true
    }
}
