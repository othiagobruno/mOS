// mOS — overlay Swift do BackgroundAssets (onda 14), parte 1: os pacotes de recursos (AssetPack, o manifesto e a
// configuração de decodificação), o erro dos recursos gerenciados, o depósito local dos pacotes e as extensões Swift
// das classes ObjC (BAAppExtensionInfo, BASizeCalculationMethod), com as declarações do
// BackgroundAssets.swiftinterface do SDK.
//
// O manifesto é o JSON do macOS (conferido no Mac): {"assetPacks":[{"id","downloadSize","version","url",
// "downloadPolicy":{"essential":{}} | {"prefetch":{"installationEventTypes":[...]}} | {"onDemand":{}},
// "userInfo":{...}, "language":{...}}]}. O userInfo é um dicionário JSON qualquer; o AssetPack o guarda como Data
// (o JSON dele).
// Os pacotes baixados ficam no depósito local do app: no contêiner do grupo de apps do Info.plist (BAAppGroupID),
// senão no Application Support do app, em com.apple.BackgroundAssets/AssetPacks/<id>/, com os metadados em
// <id>.json ao lado. Tudo o que é local (estado, versão, tamanho, conteúdo, remoção) funciona sobre esse depósito.
import Foundation
import System
import Darwin

// MARK: - AssetPack

public struct AssetPack: CustomStringConvertible, DecodableWithConfiguration, Encodable, Hashable, Identifiable, Sendable {
    public struct Status: OptionSet, Sendable {
        public static let downloadAvailable = Status(rawValue: 1 << 0)
        public static let updateAvailable = Status(rawValue: 1 << 1)
        public static let upToDate = Status(rawValue: 1 << 2)
        public static let outOfDate = Status(rawValue: 1 << 3)
        public static let obsolete = Status(rawValue: 1 << 4)
        public static let downloading = Status(rawValue: 1 << 5)
        public static let downloaded = Status(rawValue: 1 << 6)

        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }

        public typealias ArrayLiteralElement = Status
        public typealias Element = Status
        public typealias RawValue = Int
    }

    public let id: String
    public let downloadSize: Int
    public let version: Int
    public let language: Locale.Language?
    public let userInfo: Data?

    internal let _url: URL?
    internal let _politica: _BAPolitica
    internal let _grupo: String

    public var description: String {
        var s = "AssetPack(id: “\(id)”, version: \(version), downloadSize: \(downloadSize), policy: \(_politica.nome)"
        if let l = language { s += ", language: \(_baIdentificador(l))" }
        return s + ")"
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(id)
        hasher.combine(version)
    }

    public static func == (lhs: AssetPack, rhs: AssetPack) -> Bool {
        lhs.id == rhs.id && lhs.version == rhs.version && lhs.downloadSize == rhs.downloadSize
            && lhs.language == rhs.language && lhs.userInfo == rhs.userInfo && lhs._url == rhs._url
            && lhs._politica == rhs._politica
    }

    /// O download do pacote para o pedido de conteúdo: um BAURLDownload da URL do manifesto, no grupo de apps do
    /// manifesto. Um pacote essencial pedido na instalação ou numa atualização vai com a prioridade máxima.
    public func download(for contentRequest: BAContentRequest?) -> BADownload {
        let pedido = URLRequest(url: _url ?? URL(fileURLWithPath: "/"))
        var prioridade = BADownload.Priority.default
        if case .essential = _politica, let r = contentRequest, r == .install || r == .update { prioridade = .max }
        return BAURLDownload(identifier: id._bridgeToObjectiveC(), request: pedido._bridgeToObjectiveC(),
                             applicationGroupIdentifier: _grupo._bridgeToObjectiveC(), priority: prioridade)
    }

    /// se o pacote entra nos downloads do pedido (nil: todos)
    internal func _entra(em pedido: BAContentRequest?) -> Bool {
        guard let pedido else { return true }
        switch _politica {
        case .essential:
            return pedido == .install || pedido == .update
        case .prefetch(let eventos):
            switch pedido {
            case .install: return eventos.isEmpty || eventos.contains("firstInstallation")
            case .update: return eventos.isEmpty || eventos.contains("subsequentUpdate")
            default: return false
            }
        case .onDemand:
            return false
        }
    }

    public typealias DecodingConfiguration = AssetPackManifest.DecodingConfiguration

    private enum Chaves: String, CodingKey { case id, downloadSize, version, downloadPolicy, url, userInfo, language }

    public init(from decoder: any Decoder, configuration: DecodingConfiguration) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        id = try c.decode(String.self, forKey: .id)
        downloadSize = try c.decodeIfPresent(Int.self, forKey: .downloadSize) ?? 0
        version = try c.decodeIfPresent(Int.self, forKey: .version) ?? 0
        language = try c.decodeIfPresent(Locale.Language.self, forKey: .language)
        if let info = try c.decodeIfPresent(_BAJSON.self, forKey: .userInfo) {
            userInfo = try JSONEncoder().encode(info)
        } else {
            userInfo = nil
        }
        _url = try c.decodeIfPresent(URL.self, forKey: .url)
        _politica = try c.decodeIfPresent(_BAPolitica.self, forKey: .downloadPolicy) ?? .onDemand
        _grupo = configuration._grupo
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(id, forKey: .id)
        try c.encode(downloadSize, forKey: .downloadSize)
        try c.encode(version, forKey: .version)
        try c.encode(_politica, forKey: .downloadPolicy)
        try c.encodeIfPresent(_url, forKey: .url)
        if let d = userInfo, let info = try? JSONDecoder().decode(_BAJSON.self, from: d) {
            try c.encode(info, forKey: .userInfo)
        }
        try c.encodeIfPresent(language, forKey: .language)
    }

    public typealias ID = String
}

/// a política de download do manifesto (exatamente uma chave)
internal enum _BAPolitica: Codable, Hashable, Sendable {
    case essential
    case prefetch([String])
    case onDemand

    var nome: String {
        switch self {
        case .essential: return "essential"
        case .prefetch: return "prefetch"
        case .onDemand: return "onDemand"
        }
    }

    private struct Chave: CodingKey {
        var stringValue: String
        var intValue: Int? { nil }
        init(stringValue: String) { self.stringValue = stringValue }
        init?(intValue: Int) { nil }
    }
    private enum ChavesPrefetch: String, CodingKey { case installationEventTypes }

    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chave.self)
        guard c.allKeys.count == 1, let k = c.allKeys.first else {
            throw DecodingError.dataCorrupted(.init(codingPath: c.codingPath,
                debugDescription: "A política de download precisa de exatamente uma chave (essential, prefetch ou onDemand)."))
        }
        switch k.stringValue {
        case "essential": self = .essential
        case "onDemand": self = .onDemand
        case "prefetch":
            let p = try c.nestedContainer(keyedBy: ChavesPrefetch.self, forKey: k)
            self = .prefetch(try p.decodeIfPresent([String].self, forKey: .installationEventTypes) ?? [])
        default:
            throw DecodingError.dataCorrupted(.init(codingPath: c.codingPath + [k],
                debugDescription: "Política de download desconhecida: \(k.stringValue)."))
        }
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chave.self)
        switch self {
        case .essential:
            _ = c.nestedContainer(keyedBy: Chave.self, forKey: Chave(stringValue: "essential"))
        case .onDemand:
            _ = c.nestedContainer(keyedBy: Chave.self, forKey: Chave(stringValue: "onDemand"))
        case .prefetch(let eventos):
            var p = c.nestedContainer(keyedBy: ChavesPrefetch.self, forKey: Chave(stringValue: "prefetch"))
            try p.encode(eventos, forKey: .installationEventTypes)
        }
    }
}

/// um valor JSON qualquer (o userInfo do manifesto)
internal indirect enum _BAJSON: Codable, Hashable, Sendable {
    case nulo
    case logico(Bool)
    case inteiro(Int64)
    case real(Double)
    case texto(String)
    case lista([_BAJSON])
    case objeto([String: _BAJSON])

    init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .nulo }
        else if let b = try? c.decode(Bool.self) { self = .logico(b) }
        else if let i = try? c.decode(Int64.self) { self = .inteiro(i) }
        else if let d = try? c.decode(Double.self) { self = .real(d) }
        else if let s = try? c.decode(String.self) { self = .texto(s) }
        else if let l = try? c.decode([_BAJSON].self) { self = .lista(l) }
        else { self = .objeto(try c.decode([String: _BAJSON].self)) }
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        switch self {
        case .nulo: try c.encodeNil()
        case .logico(let b): try c.encode(b)
        case .inteiro(let i): try c.encode(i)
        case .real(let d): try c.encode(d)
        case .texto(let s): try c.encode(s)
        case .lista(let l): try c.encode(l)
        case .objeto(let o): try c.encode(o)
        }
    }
}

// MARK: - o manifesto

public struct AssetPackManifest: CustomStringConvertible, DecodableWithConfiguration, Encodable, Sendable {
    public let assetPacks: Set<AssetPack>
    internal let _primaria: Locale.Language?

    /// os pacotes da língua resolvida
    public var localizedAssetPacks: Set<AssetPack> {
        guard let l = resolvedLanguage else { return [] }
        return localizedAssetPacks(for: l)
    }

    /// a língua principal do manifesto; sem ela declarada, a do primeiro pacote localizado
    public var primaryLanguage: Locale.Language? {
        _primaria ?? availableLanguages.first
    }

    /// as línguas dos pacotes localizados, sem repetição, em ordem de identificador
    public var availableLanguages: [Locale.Language] {
        var vistos = Set<String>()
        var out: [Locale.Language] = []
        for l in assetPacks.compactMap(\.language).sorted(by: { _baIdentificador($0) < _baIdentificador($1) }) {
            if vistos.insert(_baIdentificador(l)).inserted { out.append(l) }
        }
        return out
    }

    /// a primeira das línguas preferidas do usuário que o manifesto tem (mesma língua, ou ao menos o mesmo código de
    /// língua); sem nenhuma, a principal
    public var resolvedLanguage: Locale.Language? {
        _baResolver(availableLanguages, primaria: primaryLanguage)
    }

    public var description: String {
        let ids = assetPacks.map(\.id).sorted().joined(separator: ", ")
        return "AssetPackManifest(\(assetPacks.count) asset packs: \(ids))"
    }

    public init(contentsOf url: URL, appGroupID: String) throws {
        try self.init(from: try Data(contentsOf: url), appGroupID: appGroupID)
    }

    public init(from data: Data, appGroupID: String) throws {
        self = try JSONDecoder().decode(AssetPackManifest.self, from: data,
                                        configuration: DecodingConfiguration(_grupo: appGroupID))
        _BARegistro.compartilhado.conhecer(assetPacks)
    }

    public func assetPack(withID id: String) -> AssetPack? {
        assetPacks.first { $0.id == id }
    }

    public func localizedAssetPacks(for language: Locale.Language) -> Set<AssetPack> {
        assetPacks.filter { p in p.language.map { _baMesmaLingua($0, language) } ?? false }
    }

    public func allDownloads(for contentRequest: BAContentRequest?) -> Set<BADownload> {
        Set(assetPacks.filter { $0._entra(em: contentRequest) }.map { $0.download(for: contentRequest) })
    }

    public struct DecodingConfiguration: CustomStringConvertible {
        internal let _grupo: String
        internal init(_grupo: String) { self._grupo = _grupo }

        public var description: String { "DecodingConfiguration(appGroupID: “\(_grupo)”)" }
    }

    private enum Chaves: String, CodingKey { case assetPacks, primaryLanguage }

    public init(from decoder: any Decoder, configuration: DecodingConfiguration) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        let lista = try c.decode([AssetPack].self, forKey: .assetPacks, configuration: configuration)
        var ids = Set<String>()
        for p in lista where !ids.insert(p.id).inserted {
            throw DecodingError.dataCorruptedError(forKey: .assetPacks, in: c,
                                                   debugDescription: "O ID de pacote “\(p.id)” aparece mais de uma vez.")
        }
        assetPacks = Set(lista)
        _primaria = try c.decodeIfPresent(Locale.Language.self, forKey: .primaryLanguage)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(assetPacks.sorted { $0.id < $1.id }, forKey: .assetPacks)
        try c.encodeIfPresent(_primaria, forKey: .primaryLanguage)
    }
}

// MARK: - línguas

internal func _baIdentificador(_ l: Locale.Language) -> String {
    var partes: [String] = []
    if let c = l.languageCode { partes.append(c.identifier) }
    if let s = l.script { partes.append(s.identifier) }
    if let r = l.region { partes.append(r.identifier) }
    return partes.joined(separator: "-")
}

internal func _baMesmaLingua(_ a: Locale.Language, _ b: Locale.Language) -> Bool {
    a == b || a.maximalIdentifier == b.maximalIdentifier
}

/// a primeira língua preferida do usuário entre as disponíveis: igual, ou com o mesmo código de língua
internal func _baResolver(_ disponiveis: [Locale.Language], primaria: Locale.Language?) -> Locale.Language? {
    for id in Locale.preferredLanguages {
        let p = Locale.Language(identifier: id)
        if let l = disponiveis.first(where: { _baMesmaLingua($0, p) }) { return l }
        if let l = disponiveis.first(where: { $0.languageCode != nil && $0.languageCode == p.languageCode }) { return l }
    }
    return primaria
}

// MARK: - o erro dos recursos gerenciados

public enum ManagedBackgroundAssetsError: CustomStringConvertible, LocalizedError {
    case assetPackNotFound(withID: String)
    case fileNotFound(at: FilePath)

    public var description: String {
        switch self {
        case .assetPackNotFound(let id): return "No asset pack with the ID “\(id)” was found."
        case .fileNotFound(let caminho): return "No file was found at “\(caminho.string)”."
        }
    }

    public var errorDescription: String? { description }
}

// MARK: - o depósito local dos pacotes

internal struct _BAMetadados: Codable {
    var version: Int
    var downloadSize: Int
    var language: Locale.Language?
}

internal final class _BADeposito: @unchecked Sendable {
    static let compartilhado = _BADeposito()

    /// o grupo de apps do BackgroundAssets declarado no Info.plist do app
    static var grupoDoApp: String? {
        (Bundle.main.object(forInfoDictionaryKey: "BAAppGroupID"._bridgeToObjectiveC()) as? NSString).map { $0 as String }
    }

    let raiz: URL

    private init() {
        let fm = FileManager.default
        let base: URL
        if let g = Self.grupoDoApp, let casa = fm.urls(for: .libraryDirectory, in: .userDomainMask).first {
            base = casa.appendingPathComponent("Group Containers", isDirectory: true)
                .appendingPathComponent(g, isDirectory: true)
                .appendingPathComponent("Library", isDirectory: true)
                .appendingPathComponent("Application Support", isDirectory: true)
        } else {
            let suporte = fm.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
                ?? URL(fileURLWithPath: "/tmp", isDirectory: true)
            let nome = Bundle.main.bundleIdentifier.map { $0 as String } ?? (ProcessInfo.processInfo.processName as String)
            base = suporte.appendingPathComponent(nome, isDirectory: true)
        }
        raiz = base.appendingPathComponent("com.apple.BackgroundAssets", isDirectory: true)
            .appendingPathComponent("AssetPacks", isDirectory: true)
    }

    func pasta(_ id: String) -> URL { raiz.appendingPathComponent(id, isDirectory: true) }
    private func arquivoDeMetadados(_ id: String) -> URL { raiz.appendingPathComponent(id + ".json", isDirectory: false) }

    func metadados(_ id: String) -> _BAMetadados? {
        guard let d = try? Data(contentsOf: arquivoDeMetadados(id)) else { return nil }
        return try? JSONDecoder().decode(_BAMetadados.self, from: d)
    }

    /// os IDs dos pacotes no depósito
    func ids() -> [String] {
        let nomes = (try? FileManager.default.contentsOfDirectory(atPath: raiz.path)) ?? []
        return nomes.filter { $0.hasSuffix(".json") }.map { String($0.dropLast(5)) }.sorted()
    }

    /// guarda o arquivo baixado como o conteúdo do pacote (substitui a versão anterior)
    func instalar(_ arquivo: URL, como pacote: AssetPack) throws {
        let fm = FileManager.default
        let destino = pasta(pacote.id)
        try? fm.removeItem(at: destino)
        try fm.createDirectory(at: destino, withIntermediateDirectories: true, attributes: nil)
        try fm.moveItem(at: arquivo, to: destino.appendingPathComponent(arquivo.lastPathComponent, isDirectory: false))
        let m = _BAMetadados(version: pacote.version, downloadSize: pacote.downloadSize, language: pacote.language)
        try JSONEncoder().encode(m).write(to: arquivoDeMetadados(pacote.id), options: .atomic)
    }

    func remover(_ id: String) throws {
        guard metadados(id) != nil else { throw ManagedBackgroundAssetsError.assetPackNotFound(withID: id) }
        let fm = FileManager.default
        try? fm.removeItem(at: pasta(id))
        try fm.removeItem(at: arquivoDeMetadados(id))
    }

    /// o arquivo no caminho relativo, procurado no pacote dado ou em todos (os da língua dada, se houver)
    func procurar(_ caminho: FilePath, noPacote id: String?, lingua: Locale.Language? = nil) throws -> URL {
        let candidatos: [String]
        if let id {
            guard metadados(id) != nil else { throw ManagedBackgroundAssetsError.assetPackNotFound(withID: id) }
            candidatos = [id]
        } else if let lingua {
            candidatos = ids().filter { metadados($0)?.language.map { _baMesmaLingua($0, lingua) } ?? false }
        } else {
            candidatos = ids()
        }
        let relativo = caminho.string.hasPrefix("/") ? String(caminho.string.dropFirst()) : caminho.string
        for c in candidatos {
            let u = pasta(c).appendingPathComponent(relativo, isDirectory: false)
            var dir = false
            if FileManager.default.fileExists(atPath: u.path, isDirectory: &dir), !dir { return u }
        }
        throw ManagedBackgroundAssetsError.fileNotFound(at: caminho)
    }

    /// o tamanho do conteúdo do pacote: lógico (bytes dos arquivos) ou alocado (blocos no disco)
    func tamanho(_ id: String, alocado: Bool) throws -> Int64 {
        guard metadados(id) != nil else { throw ManagedBackgroundAssetsError.assetPackNotFound(withID: id) }
        let base = pasta(id).path
        var total: Int64 = 0
        for sub in (try? FileManager.default.subpathsOfDirectory(atPath: base)) ?? [] {
            var st = stat()
            guard lstat(base + "/" + sub, &st) == 0 else { continue }
            if (st.st_mode & S_IFMT) == S_IFDIR { continue }
            total += alocado ? Int64(st.st_blocks) * 512 : Int64(st.st_size)
        }
        return total
    }
}

// MARK: - extensões das classes ObjC

extension BAAppExtensionInfo {
    /// quanto ainda cabe nos downloads não essenciais antes do primeiro uso do app (nil: sem limite)
    public var restrictedDownloadSizeRemaining: Int? {
        __restrictedDownloadSizeRemaining?.intValue
    }

    /// quanto ainda cabe nos downloads essenciais (nil: sem limite)
    public var restrictedEssentialDownloadSizeRemaining: Int? {
        __restrictedEssentialDownloadSizeRemaining?.intValue
    }
}

extension SizeCalculationMethod: CustomStringConvertible {
    public var description: String {
        switch self {
        case .logical: return "Logical"
        case .allocated: return "Allocated"
        @unknown default: return "Unknown (\(rawValue))"
        }
    }
}
