// mOS — overlay Swift do ManagedAppDistribution (onda 8): a API pública do swiftinterface do macOS 26.4 com o
// comportamento de um Mac sem gestão de dispositivo (MDM). Medido no macOS 27 de um Mac não gerenciado: o primeiro
// next() das bibliotecas de apps e de pacotes devolve .failure(.unrecoverableError) e o segundo fica suspenso à espera
// de atualizações, que nunca chegam. Os textos dos erros, o domínio/código do NSError, a codificação Codable e as
// descrições das plataformas são os medidos no mesmo Mac. Código original do mOS (MIT).
import Foundation

// MARK: - plataforma

@available(macOS 26.4, *)
public struct Platform: Hashable, Sendable, CustomStringConvertible {
    let nome: String
    init(_ nome: String) { self.nome = nome }
    public static var macOS: Platform { Platform("macOS") }
    public static var iOS: Platform { Platform("iOS") }
    public static var visionOS: Platform { Platform("visionOS") }
    public var description: String { nome }
    public static func == (a: Platform, b: Platform) -> Bool { a.nome == b.nome }
    public func hash(into hasher: inout Hasher) { hasher.combine(nome) }
}

// MARK: - erro

@available(macOS 26.0, *)
public enum ManagedAppDistributionError: LocalizedError, RecoverableError, CustomLocalizedStringResourceConvertible,
    CustomStringConvertible, Codable, Sendable {
    case unrecoverableError
    case networkError
    case deviceNotManaged
    case unsupportedPlatform
    case licenseNotFound
    case appNotManaged

    var texto: String {
        switch self {
        case .unrecoverableError: return "An unrecoverable error occurred."
        case .networkError: return "A network error occurred."
        case .deviceNotManaged: return "This device is not managed."
        case .unsupportedPlatform: return "This platform is unsupported."
        case .licenseNotFound: return "License not found."
        case .appNotManaged: return "This app is not managed."
        }
    }
    public var localizedStringResource: LocalizedStringResource { LocalizedStringResource(stringLiteral: texto) }
    public var description: String { texto }
    public var errorDescription: String? { texto }
    public var failureReason: String? { nil }
    public var recoverySuggestion: String? { nil }
    public var helpAnchor: String? { nil }
    // nenhuma opção de recuperação (medido: lista vazia, attemptRecovery devolve false)
    public var recoveryOptions: [String] { [] }
    public func attemptRecovery(optionIndex recoveryOptionIndex: Int) -> Bool { false }
    public func attemptRecovery(optionIndex recoveryOptionIndex: Int, resultHandler handler: @escaping (Bool) -> Void) {
        handler(false)
    }
    public static func == (a: ManagedAppDistributionError, b: ManagedAppDistributionError) -> Bool {
        a.indice == b.indice
    }
    var indice: Int {
        switch self {
        case .unrecoverableError: return 0
        case .networkError: return 1
        case .deviceNotManaged: return 2
        case .unsupportedPlatform: return 3
        case .licenseNotFound: return 4
        case .appNotManaged: return 5
        }
    }
    static let todos: [ManagedAppDistributionError] = [.unrecoverableError, .networkError, .deviceNotManaged,
                                                       .unsupportedPlatform, .licenseNotFound, .appNotManaged]
    var chave: String {
        switch self {
        case .unrecoverableError: return "unrecoverableError"
        case .networkError: return "networkError"
        case .deviceNotManaged: return "deviceNotManaged"
        case .unsupportedPlatform: return "unsupportedPlatform"
        case .licenseNotFound: return "licenseNotFound"
        case .appNotManaged: return "appNotManaged"
        }
    }
    // a codificação sintetizada de um enum sem valores associados: {"deviceNotManaged":{}}
    struct Chave: CodingKey {
        var stringValue: String
        var intValue: Int? { nil }
        init(stringValue: String) { self.stringValue = stringValue }
        init?(intValue: Int) { return nil }
    }
    struct Vazio: Codable {}
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chave.self)
        try c.encode(Vazio(), forKey: Chave(stringValue: chave))
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chave.self)
        guard c.allKeys.count == 1, let k = c.allKeys.first,
              let e = ManagedAppDistributionError.todos.first(where: { $0.chave == k.stringValue }) else {
            throw DecodingError.typeMismatch(ManagedAppDistributionError.self, DecodingError.Context(
                codingPath: c.codingPath,
                debugDescription: "Invalid number of keys found, expected one."))
        }
        _ = try c.decode(Vazio.self, forKey: k)
        self = e
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(indice) }
    // NSError: domínio ManagedAppDistribution.ManagedAppDistributionError, código = índice do caso (medido)
    public static var errorDomain: String { "ManagedAppDistribution.ManagedAppDistributionError" }
    public var errorCode: Int { indice }
}

@available(macOS 26.0, *)
extension ManagedAppDistributionError: Equatable {}
@available(macOS 26.0, *)
extension ManagedAppDistributionError: Hashable {}
@available(macOS 26.0, *)
extension ManagedAppDistributionError: CustomNSError {}

// sem gestão de dispositivo: uma entrega com o erro e depois a espera por atualizações que não chegam; a tarefa
// cancelada encerra a sequência (nil). Uma classe: o next(isolation:) não é mutating e o iterador copiado tem de ver
// a mesma entrega.
@available(macOS 26.4, *)
final class EstadoSequencia: @unchecked Sendable {
    var entregue = false
    func proximo<T>() async -> Result<[T], ManagedAppDistributionError>? {
        if !entregue {
            entregue = true
            return .failure(.unrecoverableError)
        }
        while !Task.isCancelled {
            do { try await Task.sleep(nanoseconds: 3_600_000_000_000) } catch { break }
        }
        return nil
    }
}

// MARK: - apps

@available(macOS 26.4, *)
public struct ManagedApp: Sendable {
    public let platform: ManagedAppDistribution.Platform
    public let fileSize: Measurement<UnitInformationStorage>?
    public let metadataLanguage: Locale.Language?
    public let name: String
    public let subtitle: String?
    public let seller: String?
    public let genres: [String]
    public let description: String?
    public let languages: [Locale.Language]
    public let requirements: String?
    public let version: String?
    public let releaseDate: Date?
    public let releaseNotes: String?
    public let contentRating: String?
    public let developerWebsite: URL?
    public let privacyPolicy: URL?
    public let copyright: String?
    let identificador: String
    let icones: [(CGSize, URL)]
    let capturas: [(CGSize, URL)]
    let licenca: URL?
    let textoLicenca: String?

    // a menor imagem que cobre o tamanho pedido; sem uma, a maior
    static func escolhe(_ l: [(CGSize, URL)], _ s: CGSize) -> URL? {
        let o = l.sorted { $0.0.width * $0.0.height < $1.0.width * $1.0.height }
        return o.first { $0.0.width >= s.width && $0.0.height >= s.height }?.1 ?? o.last?.1
    }
    public func iconURL(fitting size: CGSize) -> URL? { ManagedApp.escolhe(icones, size) }
    public func screenshotURLs(fitting size: CGSize) -> [URL] {
        capturas.filter { $0.0.width <= size.width && $0.0.height <= size.height }.map { $0.1 }
    }
    @available(macOS, introduced: 26.4, deprecated: 27.0, message: "Use licenseAgreementText instead.")
    public var licenseAgreement: URL? { licenca }
    @available(macOS 27.0, *)
    public var licenseAgreementText: AttributedString? {
        get async { textoLicenca.map { AttributedString($0) } }
    }
}

@available(macOS 26.4, *)
extension ManagedApp: Identifiable {
    public var id: String { identificador }
    public typealias ID = String
}

@available(macOS 26.4, *)
extension ManagedApp: Hashable {
    public static func == (lhs: ManagedApp, rhs: ManagedApp) -> Bool {
        lhs.identificador == rhs.identificador && lhs.version == rhs.version && lhs.platform == rhs.platform
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(identificador)
        hasher.combine(version)
        hasher.combine(platform)
    }
}

@available(macOS 26.4, *)
extension ManagedApp {
    public struct Platform: Hashable, Sendable, CustomStringConvertible {
        let nome: String
        init(_ nome: String) { self.nome = nome }
        public static var macOS: ManagedApp.Platform { ManagedApp.Platform("macOS") }
        public static var iOS: ManagedApp.Platform { ManagedApp.Platform("iOS") }
        public static var visionOS: ManagedApp.Platform { ManagedApp.Platform("visionOS") }
        public var description: String { nome }
        public static func == (a: ManagedApp.Platform, b: ManagedApp.Platform) -> Bool { a.nome == b.nome }
        public func hash(into hasher: inout Hasher) { hasher.combine(nome) }
    }
}

@available(macOS 26.4, *)
public final class ManagedAppLibrary: Sendable {
    init() {}
    public static let currentDistributor = ManagedAppLibrary()
    public final var availableApps: ManagedAppLibrary.ManagedApps { ManagedApps() }
}

@available(macOS 26.4, *)
extension ManagedAppLibrary {
    public struct ManagedApps: AsyncSequence {
        public typealias Element = ManagedAppLibrary.ManagedApps.AsyncIterator.Element
        public struct AsyncIterator: AsyncIteratorProtocol {
            public typealias Element = Result<[ManagedApp], ManagedAppDistributionError>
            public typealias Failure = Never
            let estado = EstadoSequencia()
            public mutating func next() async throws -> Element? { await estado.proximo() }
            public func next(isolation actor: isolated (any Actor)?) async throws(Never) -> Element? {
                await estado.proximo()
            }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }
}

// MARK: - pacotes

@available(macOS 26.4, *)
public struct ManagedPackage: Sendable {
    public let name: String
    public let subtitle: String?
    let identificador: String
}

@available(macOS 26.4, *)
extension ManagedPackage: Identifiable {
    public var id: String { identificador }
    public typealias ID = String
}

@available(macOS 26.4, *)
extension ManagedPackage: Hashable {
    public static func == (lhs: ManagedPackage, rhs: ManagedPackage) -> Bool {
        lhs.identificador == rhs.identificador && lhs.name == rhs.name && lhs.subtitle == rhs.subtitle
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(identificador)
        hasher.combine(name)
        hasher.combine(subtitle)
    }
}

@available(macOS 26.4, *)
public final class ManagedPackageLibrary: Sendable {
    init() {}
    public static let currentDistributor = ManagedPackageLibrary()
    public final var availablePackages: ManagedPackageLibrary.ManagedPackages { ManagedPackages() }
}

@available(macOS 26.4, *)
extension ManagedPackageLibrary {
    public struct ManagedPackages: AsyncSequence {
        public typealias Element = ManagedPackageLibrary.ManagedPackages.AsyncIterator.Element
        public struct AsyncIterator: AsyncIteratorProtocol {
            public typealias Element = Result<[ManagedPackage], ManagedAppDistributionError>
            public typealias Failure = Never
            let estado = EstadoSequencia()
            public mutating func next() async throws -> Element? { await estado.proximo() }
            public func next(isolation actor: isolated (any Actor)?) async throws(Never) -> Element? {
                await estado.proximo()
            }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }
}
