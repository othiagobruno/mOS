// mOS — ManagedSettings (Swift): ManagedSettingsStore, os tokens e os tipos de política.
//
// Cada loja (ManagedSettingsStore.Name) guarda os seus grupos de ajustes no domínio de defaults
// "com.apple.ManagedSettings" do NSUserDefaults do libSystem (chave "<loja>.<grupo>", JSON), então os ajustes
// sobrevivem ao fim do processo, como no sistema da Apple. O que o sistema faz com eles (bloquear apps, escudos,
// filtro da web) depende do Tempo de Uso e da autorização do FamilyControls; o mOS não tem esse serviço, e por isso
// os ajustes ficam guardados e são lidos de volta, mas nada é imposto, como numa loja de um app sem autorização.
// Os valores efetivos (effective*) combinam as lojas ativas do processo com a regra mais restritiva.
// Os tokens são opacos: no sistema da Apple vêm do FamilyActivityPicker (que não existe aqui); um token lido de
// um JSON volta igual ao ser gravado.

import Foundation
import Combine

// MARK: - armazenamento

/// os ajustes de um grupo: nome do ajuste -> valor em JSON (um vetor de um elemento, para aceitar escalares)
struct _MOSGrupo {
    var valores: [String: Data] = [:]

    func le<T: Decodable>(_ chave: String, _: T.Type) -> T? {
        guard let d = valores[chave] else { return nil }
        return (try? JSONDecoder().decode([T].self, from: d))?.first
    }

    mutating func grava<T: Encodable>(_ chave: String, _ valor: T?) {
        if let valor, let d = try? JSONEncoder().encode([valor]) {
            valores[chave] = d
        } else {
            valores[chave] = nil
        }
    }
}

enum _MOSDefaults {
    static let dominio = "com.apple.ManagedSettings"
    static let chaveDasLojas = "_lojas"

    static var defaults: NSUserDefaults? { NSUserDefaults(suiteName: dominio as NSString) }

    static func dados(_ chave: String) -> Data? {
        defaults?.data(forKey: chave as NSString).map { $0 as Data }
    }

    static func guarda(_ chave: String, _ d: Data?) {
        guard let u = defaults else { return }
        if let d { u.setObject(d as NSData, forKey: chave as NSString) } else { u.removeObject(forKey: chave as NSString) }
        _ = u.synchronize()
    }

    static var lojas: [String] {
        get { dados(chaveDasLojas).flatMap { try? JSONDecoder().decode([String].self, from: $0) } ?? [] }
        set { guarda(chaveDasLojas, try? JSONEncoder().encode(newValue)) }
    }
}

// MARK: - tokens e itens

public struct Token<T>: Codable, Equatable, Hashable {
    let _dados: Data

    init(_dados: Data) { self._dados = _dados }

    enum CodingKeys: String, CodingKey { case data }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        _dados = try c.decode(Data.self, forKey: .data)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(_dados, forKey: .data)
    }

    public static func == (a: Token<T>, b: Token<T>) -> Bool { a._dados == b._dados }
    public func hash(into hasher: inout Hasher) { hasher.combine(_dados) }
}

public typealias ApplicationToken = Token<Application>
public typealias ActivityCategoryToken = Token<ActivityCategory>
public typealias WebDomainToken = Token<WebDomain>

public struct Application: Equatable, Hashable {
    public let bundleIdentifier: String?
    public let token: ApplicationToken?
    /// o nome vem do sistema com o token; sem o serviço do Tempo de Uso fica nil
    public let localizedDisplayName: String?

    public init(bundleIdentifier: String) {
        self.bundleIdentifier = bundleIdentifier
        token = nil
        localizedDisplayName = nil
    }

    public init(token: ApplicationToken) {
        bundleIdentifier = nil
        self.token = token
        localizedDisplayName = nil
    }

    init(_bundleIdentifier: String?, token: ApplicationToken?) {
        bundleIdentifier = _bundleIdentifier
        self.token = token
        localizedDisplayName = nil
    }

    public static func == (a: Application, b: Application) -> Bool {
        a.bundleIdentifier == b.bundleIdentifier && a.token == b.token
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(bundleIdentifier)
        hasher.combine(token)
    }
}

public struct WebDomain: Equatable, Hashable {
    public let domain: String?
    public let token: WebDomainToken?

    public init(domain: String) {
        self.domain = domain
        token = nil
    }

    public init(token: WebDomainToken) {
        domain = nil
        self.token = token
    }

    init(_domain: String?, token: WebDomainToken?) {
        domain = _domain
        self.token = token
    }

    public static func == (a: WebDomain, b: WebDomain) -> Bool { a.domain == b.domain && a.token == b.token }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(domain)
        hasher.combine(token)
    }
}

public struct ActivityCategory: Equatable, Hashable {
    public let token: ActivityCategoryToken?
    public let localizedDisplayName: String?

    public init(token: ActivityCategoryToken) {
        self.token = token
        localizedDisplayName = nil
    }

    public static func == (a: ActivityCategory, b: ActivityCategory) -> Bool { a.token == b.token }
    public func hash(into hasher: inout Hasher) { hasher.combine(token) }
}

/// as formas guardadas (JSON) dos itens e políticas
struct _MOSAplicativo: Codable {
    var b: String?
    var t: ApplicationToken?
    init(_ a: Application) { b = a.bundleIdentifier; t = a.token }
    var valor: Application { Application(_bundleIdentifier: b, token: t) }
}

struct _MOSDominio: Codable {
    var d: String?
    var t: WebDomainToken?
    init(_ w: WebDomain) { d = w.domain; t = w.token }
    var valor: WebDomain { WebDomain(_domain: d, token: t) }
}

struct _MOSPoliticaDeCategoria<Activity>: Codable {
    var tipo: String
    var categorias: [ActivityCategoryToken]
    var excecoes: [Token<Activity>]

    init(_ p: ShieldSettings.ActivityCategoryPolicy<Activity>) {
        switch p {
        case .none: tipo = "none"; categorias = []; excecoes = []
        case .specific(let c, let e): tipo = "specific"; categorias = Array(c); excecoes = Array(e)
        case .all(let e): tipo = "all"; categorias = []; excecoes = Array(e)
        }
    }

    var valor: ShieldSettings.ActivityCategoryPolicy<Activity> {
        switch tipo {
        case "specific": return .specific(Set(categorias), except: Set(excecoes))
        case "all": return .all(except: Set(excecoes))
        default: return .none
        }
    }
}

struct _MOSFiltro: Codable {
    var tipo: String
    var a: [_MOSDominio]
    var b: [_MOSDominio]

    init(_ f: WebContentSettings.FilterPolicy) {
        switch f {
        case .none: tipo = "none"; a = []; b = []
        case .specific(let s): tipo = "specific"; a = s.map { _MOSDominio($0) }; b = []
        case .auto(let s, let e): tipo = "auto"; a = s.map { _MOSDominio($0) }; b = e.map { _MOSDominio($0) }
        case .all(let e): tipo = "all"; a = []; b = e.map { _MOSDominio($0) }
        }
    }

    var valor: WebContentSettings.FilterPolicy {
        let x = Set(a.map { $0.valor }), y = Set(b.map { $0.valor })
        switch tipo {
        case "specific": return .specific(x)
        case "auto": return .auto(x, except: y)
        case "all": return .all(except: y)
        default: return .none
        }
    }
}

// MARK: - metadados e grupos

public protocol ManagedSettingsGroup {}

public struct SettingMetadata<Value> {
    /// o valor que vale quando nenhuma loja define o ajuste
    public let defaultValue: Value
    init(defaultValue: Value) { self.defaultValue = defaultValue }
}

public struct BoundedSettingMetadata<Value> where Value: Comparable {
    public let defaultValue: Value
    public let bounds: ClosedRange<Value>
    init(defaultValue: Value, bounds: ClosedRange<Value>) {
        self.defaultValue = defaultValue
        self.bounds = bounds
    }
}

extension SafariSettings {
    public enum CookiePolicy: String, Comparable, CustomStringConvertible {
        case never
        case currentWebsite
        case visitedWebsites
        case always

        var _ordem: Int {
            switch self {
            case .never: return 0
            case .currentWebsite: return 1
            case .visitedWebsites: return 2
            case .always: return 3
            }
        }

        /// mais restritiva < menos restritiva
        public static func < (lhs: SafariSettings.CookiePolicy, rhs: SafariSettings.CookiePolicy) -> Bool {
            lhs._ordem < rhs._ordem
        }

        public var description: String { rawValue }
    }
}

extension ShieldSettings {
    public enum ActivityCategoryPolicy<Activity>: Equatable {
        case none
        case specific(Set<ActivityCategoryToken>, except: Set<Token<Activity>> = [])
        case all(except: Set<Token<Activity>> = [])
    }
}

extension WebContentSettings {
    public enum FilterPolicy: Equatable {
        case none
        case specific(_: Set<WebDomain>)
        case auto(_: Set<WebDomain> = [], except: Set<WebDomain> = [])
        case all(except: Set<WebDomain> = [])
    }
}

// MARK: - escudos

public enum ShieldAction: Int {
    case primaryButtonPressed
    case secondaryButtonPressed
    case firstSecondarySubmenuItemPressed
    case secondSecondarySubmenuItemPressed
    case thirdSecondarySubmenuItemPressed
}

public enum ShieldActionResponse: Int {
    case none
    case close
    case `defer`
    case openParentalControlsApp
}

/// A extensão de ação do escudo sobrescreve estes métodos; a implementação padrão fecha o escudo (.close).
@objc open class ShieldActionDelegate: NSObject {
    open func handle(action: ShieldAction, for application: ApplicationToken, completionHandler: @escaping (ShieldActionResponse) -> Void) {
        completionHandler(.close)
    }

    open func handle(action: ShieldAction, for category: ActivityCategoryToken, completionHandler: @escaping (ShieldActionResponse) -> Void) {
        completionHandler(.close)
    }

    open func handle(action: ShieldAction, for webDomain: WebDomainToken, completionHandler: @escaping (ShieldActionResponse) -> Void) {
        completionHandler(.close)
    }

    @objc override public init() { super.init() }
}

// MARK: - ManagedSettingsStore

public class ManagedSettingsStore: ObservableObject {
    public struct Name: RawRepresentable, Equatable, Hashable {
        public static let `default` = ManagedSettingsStore.Name("default")
        public let rawValue: String
        public init(_ rawValue: String) { self.rawValue = rawValue }
        public init(rawValue: String) { self.rawValue = rawValue }
    }

    var _nome: ManagedSettingsStore.Name

    /// a loja padrão do app (ManagedSettingsStore.Name.default)
    public init() {
        _nome = .default
        effectiveDenyExplicitContent = false
        effectiveMaximumMovieRating = MediaSettings.maximumMovieRating.defaultValue
        effectiveMaximumTVShowRating = MediaSettings.maximumTVShowRating.defaultValue
        _registra()
        _atualizaEfetivos()
    }

    // a interface da Apple declara este init como convenience, mas o binário exporta também a entrada de
    // inicialização (o init de uma classe designada): aqui os dois são designados
    public init(named name: ManagedSettingsStore.Name) {
        _nome = name
        effectiveDenyExplicitContent = false
        effectiveMaximumMovieRating = MediaSettings.maximumMovieRating.defaultValue
        effectiveMaximumTVShowRating = MediaSettings.maximumTVShowRating.defaultValue
        _registra()
        _atualizaEfetivos()
    }

    func _chave(_ grupo: String) -> String { _nome.rawValue + "." + grupo }

    func _registra() {
        var l = _MOSDefaults.lojas
        if !l.contains(_nome.rawValue) {
            l.append(_nome.rawValue)
            _MOSDefaults.lojas = l
        }
    }

    func _grupo(_ nome: String) -> _MOSGrupo {
        ManagedSettingsStore._grupo(loja: _nome.rawValue, nome)
    }

    static func _grupo(loja: String, _ nome: String) -> _MOSGrupo {
        guard let d = _MOSDefaults.dados(loja + "." + nome),
              let v = try? JSONDecoder().decode([String: Data].self, from: d) else { return _MOSGrupo() }
        return _MOSGrupo(valores: v)
    }

    func _guarda(_ nome: String, _ g: _MOSGrupo) {
        objectWillChange.send()
        _MOSDefaults.guarda(_chave(nome), g.valores.isEmpty ? nil : try? JSONEncoder().encode(g.valores))
        _atualizaEfetivos()
    }

    /// Se os ajustes desta loja valem (padrão: sim). Uma loja inativa continua guardada mas fica fora dos valores
    /// efetivos.
    public var isActive: Bool {
        get { _MOSDefaults.dados(_chave("_ativa")).flatMap { try? JSONDecoder().decode([Bool].self, from: $0) }?.first ?? true }
        set {
            objectWillChange.send()
            _MOSDefaults.guarda(_chave("_ativa"), newValue ? nil : try? JSONEncoder().encode([false]))
            _atualizaEfetivos()
        }
    }

    public func clearAllSettings() {
        objectWillChange.send()
        for g in ManagedSettingsStore._nomesDosGrupos { _MOSDefaults.guarda(_chave(g), nil) }
        _atualizaEfetivos()
    }

    public func deleteStore() {
        clearAllSettings()
        _MOSDefaults.guarda(_chave("_ativa"), nil)
        _MOSDefaults.lojas = _MOSDefaults.lojas.filter { $0 != _nome.rawValue }
    }

    public static func deleteStores(_ storeNames: Set<ManagedSettingsStore.Name>) {
        for n in storeNames {
            for g in _nomesDosGrupos + ["_ativa"] { _MOSDefaults.guarda(n.rawValue + "." + g, nil) }
        }
        let nomes = Set(storeNames.map { $0.rawValue })
        _MOSDefaults.lojas = _MOSDefaults.lojas.filter { !nomes.contains($0) }
    }

    /// as lojas que o app já criou (e não apagou)
    public static var stores: Set<ManagedSettingsStore.Name> {
        Set(_MOSDefaults.lojas.map { ManagedSettingsStore.Name($0) })
    }

    // Os tokens do mOS não expiram (não há o serviço do Tempo de Uso que os emite e renova): refresh mantém os
    // tokens válidos e tira da lista os vazios, que não identificam nada.
    public static func refresh(_ tokens: inout [ActivityCategoryToken]) throws { tokens.removeAll { $0._dados.isEmpty } }
    public static func refresh(_ tokens: inout [ApplicationToken]) throws { tokens.removeAll { $0._dados.isEmpty } }
    public static func refresh(_ tokens: inout [WebDomainToken]) throws { tokens.removeAll { $0._dados.isEmpty } }

    /// verdadeiro se alguma loja ativa nega o conteúdo explícito
    @Published public var effectiveDenyExplicitContent: Bool
    /// a menor classificação máxima de filmes entre as lojas ativas
    @Published public var effectiveMaximumMovieRating: Int
    /// a menor classificação máxima de séries entre as lojas ativas
    @Published public var effectiveMaximumTVShowRating: Int

    func _atualizaEfetivos() {
        var nega = false
        var filmes = MediaSettings.maximumMovieRating.defaultValue
        var series = MediaSettings.maximumTVShowRating.defaultValue
        for loja in _MOSDefaults.lojas {
            if let d = _MOSDefaults.dados(loja + "._ativa"),
               (try? JSONDecoder().decode([Bool].self, from: d))?.first == false { continue }
            let m = MediaSettings(_g: ManagedSettingsStore._grupo(loja: loja, "media"))
            if m.denyExplicitContent == true { nega = true }
            if let f = m.maximumMovieRating { filmes = min(filmes, MediaSettings.maximumMovieRating.bounds._mosLimita(f)) }
            if let s = m.maximumTVShowRating { series = min(series, MediaSettings.maximumTVShowRating.bounds._mosLimita(s)) }
        }
        if effectiveDenyExplicitContent != nega { effectiveDenyExplicitContent = nega }
        if effectiveMaximumMovieRating != filmes { effectiveMaximumMovieRating = filmes }
        if effectiveMaximumTVShowRating != series { effectiveMaximumTVShowRating = series }
    }

    // MARK: grupos de ajustes (no corpo da classe, como na Apple: os clientes chamam os acessos pelo dispatch thunk)

    public var account: AccountSettings {
        get { AccountSettings(_g: _grupo("account")) }
        set { _guarda("account", newValue._g) }
    }

    public var application: ApplicationSettings {
        get { ApplicationSettings(_g: _grupo("application")) }
        set { _guarda("application", newValue._g) }
    }

    public var appStore: AppStoreSettings {
        get { AppStoreSettings(_g: _grupo("appStore")) }
        set { _guarda("appStore", newValue._g) }
    }

    public var cellular: CellularSettings {
        get { CellularSettings(_g: _grupo("cellular")) }
        set { _guarda("cellular", newValue._g) }
    }

    public var dateAndTime: DateAndTimeSettings {
        get { DateAndTimeSettings(_g: _grupo("dateAndTime")) }
        set { _guarda("dateAndTime", newValue._g) }
    }

    public var gameCenter: GameCenterSettings {
        get { GameCenterSettings(_g: _grupo("gameCenter")) }
        set { _guarda("gameCenter", newValue._g) }
    }

    public var media: MediaSettings {
        get { MediaSettings(_g: _grupo("media")) }
        set { _guarda("media", newValue._g) }
    }

    public var passcode: PasscodeSettings {
        get { PasscodeSettings(_g: _grupo("passcode")) }
        set { _guarda("passcode", newValue._g) }
    }

    public var safari: SafariSettings {
        get { SafariSettings(_g: _grupo("safari")) }
        set { _guarda("safari", newValue._g) }
    }

    public var shield: ShieldSettings {
        get { ShieldSettings(_g: _grupo("shield")) }
        set { _guarda("shield", newValue._g) }
    }

    public var siri: SiriSettings {
        get { SiriSettings(_g: _grupo("siri")) }
        set { _guarda("siri", newValue._g) }
    }

    public var webContent: WebContentSettings {
        get { WebContentSettings(_g: _grupo("webContent")) }
        set { _guarda("webContent", newValue._g) }
    }

    static let _nomesDosGrupos = ["account", "application", "appStore", "cellular", "dateAndTime", "gameCenter", "media", "passcode", "safari", "shield", "siri", "webContent"]
}

extension ClosedRange {
    func _mosLimita(_ v: Bound) -> Bound { Swift.min(Swift.max(v, lowerBound), upperBound) }
}
