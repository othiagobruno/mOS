// mOS — overlay Swift do NetworkExtension, onda 13: o filtro de URL do macOS 26 (NEURLFilterManager, o pré-filtro, o
// protocolo do provedor de controle e a configuração dele), com as declarações do NetworkExtension.swiftinterface do
// SDK. O comportamento medido no NetworkExtension do Mac (macOS 27.2, app sem o entitlement de filtro de URL):
//  - o gerenciador nasce desligado, sem configuração, com os intervalos em 0, relatório em JSON e status .invalid;
//  - setConfiguration grava os valores já antes de carregar; gravar sem carregar dá .configurationNotLoaded (8);
//  - Error e Status são Int a partir de 1 e de 0, na ordem declarada; o NSError tem o domínio do tipo Swift;
//  - as notificações têm o próprio nome como valor.
// O mOS não tem o serviço de filtro de URL nem extensão de controle instalada: a configuração gravada fica nas
// preferências do app (NSUserDefaults, chave mOS.NEURLFilterManager), e um filtro ligado não sobe — o status fica
// .stopped e o último erro é .extensionNotFound, como quando o provedor de controle não é achado.
import ExtensionFoundation
import Foundation

// ---------------------------------------------------------------- pré-filtro

public struct NEURLFilterPrefilter {
    public enum PrefilterData {
        case smallFilter(Data)
        case temporaryFilepath(URL)
    }

    public let tag: String
    public let data: NEURLFilterPrefilter.PrefilterData
    public let bitCount: Int
    public let hashCount: Int
    public let murmurSeed: UInt32

    public init(data: NEURLFilterPrefilter.PrefilterData, tag: String, bitCount: Int, hashCount: Int, murmurSeed: UInt32) {
        self.data = data
        self.tag = tag
        self.bitCount = bitCount
        self.hashCount = hashCount
        self.murmurSeed = murmurSeed
    }
}

// ---------------------------------------------------------------- provedor de controle

public protocol NEURLFilterControlProvider: AppExtension {
    func start() async throws
    func stop(reason: NEProviderStopReason) async throws
    func fetchPrefilter(existingPrefilterTag: String?) async throws -> NEURLFilterPrefilter?
}

extension NEURLFilterControlProvider {
    public var configuration: some NEAppExtensionConfiguration {
        NEURLFilterControlProviderConfiguration(_tipo: "com.apple.networkextension.url-filter-control")
    }
}

@MainActor @preconcurrency public class NEURLFilterControlProviderConfiguration: NEAppExtensionConfiguration {
    @objc deinit {}
}

// ---------------------------------------------------------------- gerenciador

public class NEURLFilterManager: @unchecked Sendable {
    public enum Status: Int, @unchecked Sendable {
        case invalid
        case stopped
        case starting
        case running
        case stopping
    }

    public struct ParsingConfiguration: Sendable {
        public init(excludeScheme: Bool = true, domain: NEURLFilterManager.ParsingConfiguration.DomainOptions = DomainOptions(),
                    path: NEURLFilterManager.ParsingConfiguration.PathOptions = PathOptions(),
                    query: NEURLFilterManager.ParsingConfiguration.QueryOptions = QueryOptions(),
                    excludeFragment: Bool = false, excludeIntermediates: Bool = false, caseSensitive: Bool = false) {
            self.excludeScheme = excludeScheme
            self.domain = domain
            self.path = path
            self.query = query
            self.excludeFragment = excludeFragment
            self.excludeIntermediates = excludeIntermediates
            self.caseSensitive = caseSensitive
        }

        public var excludeScheme: Bool
        public var domain: NEURLFilterManager.ParsingConfiguration.DomainOptions
        public var path: NEURLFilterManager.ParsingConfiguration.PathOptions
        public var query: NEURLFilterManager.ParsingConfiguration.QueryOptions
        public var excludeFragment: Bool
        public var excludeIntermediates: Bool
        public var caseSensitive: Bool

        public struct DomainOptions: Sendable {
            public init(excluded: Bool = false, stripWWW: Bool = true, levels: UInt = 0, enumerateHierarchy: Bool = true) {
                self.excluded = excluded
                self.stripWWW = stripWWW
                self.levels = levels
                self.enumerateHierarchy = enumerateHierarchy
            }

            public var excluded: Bool
            public var stripWWW: Bool
            public var levels: UInt
            public var enumerateHierarchy: Bool
        }

        public struct PathOptions: Sendable {
            public init(excluded: Bool = false, segments: UInt = 0, enumerateHierarchy: Bool = true) {
                self.excluded = excluded
                self.segments = segments
                self.enumerateHierarchy = enumerateHierarchy
            }

            public var excluded: Bool
            public var segments: UInt
            public var enumerateHierarchy: Bool
        }

        public struct QueryOptions: Sendable {
            public init(excluded: Bool = false, parameters: [String]? = nil) {
                self.excluded = excluded
                self.parameters = parameters
            }

            public var excluded: Bool
            public var parameters: [String]?
        }
    }

    public enum ReportFormat: Sendable, Hashable {
        case json
        case protobuf
    }

    public enum Error: Int, LocalizedError {
        case configurationUnchanged = 1
        case configurationInvalid
        case configurationDisabled
        case configurationStale
        case configurationCannotBeRemoved
        case configurationPermissionDenied
        case configurationInternalError
        case configurationNotLoaded
        case serverSetupIncomplete
        case internalError
        case extensionCancelled
        case extensionNotFound
        case extensionFailedToLoad
        case unknown
    }

    private static let _compartilhado = NEURLFilterManager()
    public static var shared: NEURLFilterManager { _compartilhado }

    // estado (protegido pela trava; as propriedades públicas são lidas de qualquer thread)
    private let trava = _NETrava()
    private var carregado = false
    private var gravado = false
    private var cfg = _NEURLFilterGravado()
    private var _appBundle: String?
    private var _status: Status = .invalid
    private var _ultimoErro: Error?

    internal init() {}

    @objc deinit {}

    private func com<T>(_ f: () throws -> T) rethrows -> T { try trava.com(f) }

    public var isEnabled: Bool {
        get { com { cfg.enabled } }
        set { com { cfg.enabled = newValue } }
    }
    public var shouldFailClosed: Bool {
        get { com { cfg.failClosed } }
        set { com { cfg.failClosed = newValue } }
    }
    public var prefilterFetchInterval: TimeInterval {
        get { com { cfg.prefilterFetchInterval } }
        set { com { cfg.prefilterFetchInterval = newValue } }
    }
    public var reportEndpoint: String? {
        get { com { cfg.reportEndpoint } }
        set { com { cfg.reportEndpoint = newValue } }
    }
    public var reportInterval: TimeInterval {
        get { com { cfg.reportInterval } }
        set { com { cfg.reportInterval = newValue } }
    }
    public var reportFormat: NEURLFilterManager.ReportFormat {
        get { com { cfg.protobuf ? .protobuf : .json } }
        set { com { cfg.protobuf = newValue == .protobuf } }
    }
    public var localizedDescription: LocalizedStringResource?
    public var appBundleIdentifier: String? { com { _appBundle } }
    public var controlProviderBundleIdentifier: String? { com { cfg.controlProviderBundleIdentifier } }
    public var pirServerURL: URL? { com { cfg.pirServerURL.flatMap { URL(string: $0) } } }
    public var pirPrivacyPassIssuerURL: URL? { com { cfg.pirPrivacyPassIssuerURL.flatMap { URL(string: $0) } } }
    public var pirAuthenticationToken: String? { com { cfg.pirAuthenticationToken } }
    public var urlParsingConfiguration: NEURLFilterManager.ParsingConfiguration {
        get { com { cfg.parsing } }
        set { com { cfg.parsing = newValue } }
    }
    public var urlParsingRegularExpression: String? { com { cfg.urlParsingRegularExpression } }

    /// a expressão regular que extrai do URL a parte filtrada; um padrão que não compila é configuração inválida
    public func setURLParsingRegularExpression(_ pattern: String?) throws {
        if let p = pattern {
            do { _ = try Regex(p) } catch { throw Error.configurationInvalid }
        }
        com { cfg.urlParsingRegularExpression = pattern }
    }

    public func setConfiguration(pirServerURL: URL, pirPrivacyPassIssuerURL: URL?, pirAuthenticationToken: String,
                                 controlProviderBundleIdentifier: String) throws {
        com {
            cfg.pirServerURL = pirServerURL.absoluteString
            cfg.pirPrivacyPassIssuerURL = pirPrivacyPassIssuerURL?.absoluteString
            cfg.pirAuthenticationToken = pirAuthenticationToken
            cfg.controlProviderBundleIdentifier = controlProviderBundleIdentifier
        }
    }

    // ---- preferências do app (NSUserDefaults, JSON)
    private static let chave = "mOS.NEURLFilterManager"

    /// o status de uma configuração gravada: sem extensão de controle no mOS, o filtro ligado não sobe
    private func reavaliar() {
        if !gravado { _status = .invalid; _ultimoErro = nil; return }
        _status = .stopped
        _ultimoErro = cfg.enabled ? .extensionNotFound : nil
    }

    private func avisar(_ nome: NSNotificationName) {
        NotificationCenter.default.post(NSNotification(name: nome, object: self, userInfo: nil))
    }

    public func loadFromPreferences() async throws {
        let salvo = _NEPreferencias.ler(NEURLFilterManager.chave, _NEURLFilterGravado.self)
        let mudou: Bool = com {
            let antes = _status
            carregado = true
            gravado = salvo != nil
            _appBundle = Bundle.main.bundleIdentifier.map { $0 as String }
            if let salvo { cfg = salvo }
            reavaliar()
            return antes != _status
        }
        if mudou { avisar(.NEURLFilterStatusDidChange) }
    }

    public func saveToPreferences() async throws {
        let novo: _NEURLFilterGravado = try com {
            guard carregado else { throw Error.configurationNotLoaded }
            if cfg.enabled && (cfg.controlProviderBundleIdentifier == nil || cfg.pirServerURL == nil) {
                throw Error.configurationInvalid
            }
            if gravado, let velho = _NEPreferencias.dados(NEURLFilterManager.chave),
               let atual = try? JSONEncoder().encode(cfg), velho == atual {
                throw Error.configurationUnchanged
            }
            gravado = true
            _appBundle = Bundle.main.bundleIdentifier.map { $0 as String }
            reavaliar()
            return cfg
        }
        _NEPreferencias.gravar(NEURLFilterManager.chave, novo)
        avisar(.NEURLFilterConfigurationDidChange)
        avisar(.NEURLFilterStatusDidChange)
    }

    public func removeFromPreferences() async throws {
        try com {
            guard carregado else { throw Error.configurationNotLoaded }
            guard gravado else { throw Error.configurationCannotBeRemoved }
            gravado = false
            cfg = _NEURLFilterGravado()
            reavaliar()
        }
        _NEPreferencias.gravar(NEURLFilterManager.chave, Optional<_NEURLFilterGravado>.none)
        avisar(.NEURLFilterConfigurationDidChange)
        avisar(.NEURLFilterStatusDidChange)
    }

    /// o cache PIR fica no serviço de filtro; sem ele não há o que limpar
    public func resetPIRCache() async throws {
        try com { guard carregado else { throw Error.configurationNotLoaded } }
    }

    /// buscar os parâmetros PIR exige o servidor configurado e o cliente PIR do sistema, que o mOS não tem
    public func refreshPIRParameters() async throws {
        try com {
            guard carregado else { throw Error.configurationNotLoaded }
            guard cfg.pirServerURL != nil else { throw Error.serverSetupIncomplete }
            throw Error.internalError
        }
    }

    public var status: NEURLFilterManager.Status {
        get async { com { _status } }
    }

    public var lastDisconnectError: NEURLFilterManager.Error? {
        get async { com { _ultimoErro } }
    }

    /// os status novos, a cada NEURLFilterStatusDidChange deste gerenciador
    public func handleStatusChange() -> any AsyncSequence<NEURLFilterManager.Status, Never> {
        AsyncStream<Status> { cont in
            let obs = NotificationCenter.default.addObserver(forName: NSNotificationName.NEURLFilterStatusDidChange, object: self, queue: nil) {
                [weak self] _ in
                if let s = self { cont.yield(s.com { s._status }) }
            }
            let caixa = _NECaixa(obs)
            cont.onTermination = { _ in NotificationCenter.default.removeObserver(caixa.valor) }
        }
    }

    /// true a cada configuração gravada ou removida deste gerenciador
    public func handleConfigChange() -> any AsyncSequence<Bool, Never> {
        AsyncStream<Bool> { cont in
            let obs = NotificationCenter.default.addObserver(forName: NSNotificationName.NEURLFilterConfigurationDidChange, object: self, queue: nil) {
                _ in cont.yield(true)
            }
            let caixa = _NECaixa(obs)
            cont.onTermination = { _ in NotificationCenter.default.removeObserver(caixa.valor) }
        }
    }
}

/// a configuração gravada do filtro de URL
internal struct _NEURLFilterGravado: Codable {
    var enabled = false
    var failClosed = false
    var prefilterFetchInterval: Double = 0
    var reportEndpoint: String?
    var reportInterval: Double = 0
    var protobuf = false
    var controlProviderBundleIdentifier: String?
    var pirServerURL: String?
    var pirPrivacyPassIssuerURL: String?
    var pirAuthenticationToken: String?
    var urlParsingRegularExpression: String?
    var parsing = NEURLFilterManager.ParsingConfiguration()

    enum CodingKeys: String, CodingKey {
        case enabled, failClosed, prefilterFetchInterval, reportEndpoint, reportInterval, protobuf
        case controlProviderBundleIdentifier, pirServerURL, pirPrivacyPassIssuerURL, pirAuthenticationToken
        case urlParsingRegularExpression, excludeScheme, excludeFragment, excludeIntermediates, caseSensitive
        case dominioExcluido, stripWWW, niveis, dominioHierarquia, caminhoExcluido, segmentos, caminhoHierarquia
        case consultaExcluida, parametros
    }

    init() {}

    init(from d: any Decoder) throws {
        let c = try d.container(keyedBy: CodingKeys.self)
        enabled = try c.decodeIfPresent(Bool.self, forKey: .enabled) ?? false
        failClosed = try c.decodeIfPresent(Bool.self, forKey: .failClosed) ?? false
        prefilterFetchInterval = try c.decodeIfPresent(Double.self, forKey: .prefilterFetchInterval) ?? 0
        reportEndpoint = try c.decodeIfPresent(String.self, forKey: .reportEndpoint)
        reportInterval = try c.decodeIfPresent(Double.self, forKey: .reportInterval) ?? 0
        protobuf = try c.decodeIfPresent(Bool.self, forKey: .protobuf) ?? false
        controlProviderBundleIdentifier = try c.decodeIfPresent(String.self, forKey: .controlProviderBundleIdentifier)
        pirServerURL = try c.decodeIfPresent(String.self, forKey: .pirServerURL)
        pirPrivacyPassIssuerURL = try c.decodeIfPresent(String.self, forKey: .pirPrivacyPassIssuerURL)
        pirAuthenticationToken = try c.decodeIfPresent(String.self, forKey: .pirAuthenticationToken)
        urlParsingRegularExpression = try c.decodeIfPresent(String.self, forKey: .urlParsingRegularExpression)
        parsing = NEURLFilterManager.ParsingConfiguration(
            excludeScheme: try c.decodeIfPresent(Bool.self, forKey: .excludeScheme) ?? true,
            domain: .init(excluded: try c.decodeIfPresent(Bool.self, forKey: .dominioExcluido) ?? false,
                          stripWWW: try c.decodeIfPresent(Bool.self, forKey: .stripWWW) ?? true,
                          levels: try c.decodeIfPresent(UInt.self, forKey: .niveis) ?? 0,
                          enumerateHierarchy: try c.decodeIfPresent(Bool.self, forKey: .dominioHierarquia) ?? true),
            path: .init(excluded: try c.decodeIfPresent(Bool.self, forKey: .caminhoExcluido) ?? false,
                        segments: try c.decodeIfPresent(UInt.self, forKey: .segmentos) ?? 0,
                        enumerateHierarchy: try c.decodeIfPresent(Bool.self, forKey: .caminhoHierarquia) ?? true),
            query: .init(excluded: try c.decodeIfPresent(Bool.self, forKey: .consultaExcluida) ?? false,
                         parameters: try c.decodeIfPresent([String].self, forKey: .parametros)),
            excludeFragment: try c.decodeIfPresent(Bool.self, forKey: .excludeFragment) ?? false,
            excludeIntermediates: try c.decodeIfPresent(Bool.self, forKey: .excludeIntermediates) ?? false,
            caseSensitive: try c.decodeIfPresent(Bool.self, forKey: .caseSensitive) ?? false)
    }

    func encode(to e: any Encoder) throws {
        var c = e.container(keyedBy: CodingKeys.self)
        try c.encode(enabled, forKey: .enabled)
        try c.encode(failClosed, forKey: .failClosed)
        try c.encode(prefilterFetchInterval, forKey: .prefilterFetchInterval)
        try c.encodeIfPresent(reportEndpoint, forKey: .reportEndpoint)
        try c.encode(reportInterval, forKey: .reportInterval)
        try c.encode(protobuf, forKey: .protobuf)
        try c.encodeIfPresent(controlProviderBundleIdentifier, forKey: .controlProviderBundleIdentifier)
        try c.encodeIfPresent(pirServerURL, forKey: .pirServerURL)
        try c.encodeIfPresent(pirPrivacyPassIssuerURL, forKey: .pirPrivacyPassIssuerURL)
        try c.encodeIfPresent(pirAuthenticationToken, forKey: .pirAuthenticationToken)
        try c.encodeIfPresent(urlParsingRegularExpression, forKey: .urlParsingRegularExpression)
        try c.encode(parsing.excludeScheme, forKey: .excludeScheme)
        try c.encode(parsing.excludeFragment, forKey: .excludeFragment)
        try c.encode(parsing.excludeIntermediates, forKey: .excludeIntermediates)
        try c.encode(parsing.caseSensitive, forKey: .caseSensitive)
        try c.encode(parsing.domain.excluded, forKey: .dominioExcluido)
        try c.encode(parsing.domain.stripWWW, forKey: .stripWWW)
        try c.encode(parsing.domain.levels, forKey: .niveis)
        try c.encode(parsing.domain.enumerateHierarchy, forKey: .dominioHierarquia)
        try c.encode(parsing.path.excluded, forKey: .caminhoExcluido)
        try c.encode(parsing.path.segments, forKey: .segmentos)
        try c.encode(parsing.path.enumerateHierarchy, forKey: .caminhoHierarquia)
        try c.encode(parsing.query.excluded, forKey: .consultaExcluida)
        try c.encodeIfPresent(parsing.query.parameters, forKey: .parametros)
    }
}
