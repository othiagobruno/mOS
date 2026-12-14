// mOS — SwiftData.framework: a configuração, o protocolo de armazenamento (DataStore), o armazenamento padrão em
// disco, os erros e o histórico.
//
// O DefaultStore do mOS guarda tudo num arquivo JSON no url da configuração (Application Support/default.store por
// padrão, como no macOS): os snapshots de cada entidade, o próximo número de chave e o histórico das transações. O
// CoreData do mOS não serve de base aqui: o armazenamento dele só guarda texto, inteiro e real, e um modelo SwiftData
// guarda qualquer valor Codable e relacionamentos. A busca devolve os snapshots da entidade e o ModelContext filtra,
// ordena e corta em memória (o caminho preferInMemoryFilter/preferInMemorySort do protocolo).
public import Foundation

// MARK: - erros

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public struct SwiftDataError: Error, Hashable {
    internal let _codigo: Int

    public static func == (lhs: SwiftDataError, rhs: SwiftDataError) -> Bool { lhs._codigo == rhs._codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }

    public static let includePendingChangesWithBatchSize = SwiftDataError(_codigo: 1)
    public static let unsupportedPredicate = SwiftDataError(_codigo: 2)
    public static let unsupportedKeyPath = SwiftDataError(_codigo: 3)
    public static let sortingPendingChangesWithIdentifiers = SwiftDataError(_codigo: 4)
    public static let unsupportedSortDescriptor = SwiftDataError(_codigo: 5)
    public static let duplicateConfiguration = SwiftDataError(_codigo: 6)
    public static let configurationFileNameTooLong = SwiftDataError(_codigo: 7)
    public static let configurationFileNameContainsInvalidCharacters = SwiftDataError(_codigo: 8)
    public static let configurationSchemaNotFoundInContainerSchema = SwiftDataError(_codigo: 9)
    public static let loadIssueModelContainer = SwiftDataError(_codigo: 10)
    public static let modelValidationFailure = SwiftDataError(_codigo: 11)
    public static let missingModelContext = SwiftDataError(_codigo: 12)
    public static let backwardMigration = SwiftDataError(_codigo: 13)
    public static let unknownSchema = SwiftDataError(_codigo: 14)
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static let unknownDataStoreSchema = SwiftDataError(_codigo: 15)
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static let historyTokenExpired = SwiftDataError(_codigo: 16)
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static let invalidTransactionFetchRequest = SwiftDataError(_codigo: 17)
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension SwiftDataError {
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static func ~= (lhs: SwiftDataError, rhs: any Error) -> Bool {
        (rhs as? SwiftDataError) == lhs
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public enum DataStoreError: Error {
    case unsupportedFeature
    case preferInMemoryFilter
    case preferInMemorySort
    case invalidPredicate
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DataStoreError: Equatable {}
@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DataStoreError: Hashable {}

// MARK: - ModelConfiguration

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public struct ModelConfiguration: Identifiable, Hashable {
    public let url: URL
    public let name: String
    public let groupAppContainerIdentifier: String?
    public let cloudKitContainerIdentifier: String?
    public let groupContainer: ModelConfiguration.GroupContainer
    public let cloudKitDatabase: ModelConfiguration.CloudKitDatabase
    public var schema: Schema?
    public let allowsSave: Bool
    public let isStoredInMemoryOnly: Bool

    public struct CloudKitDatabase {
        internal enum _Tipo: Hashable { case automatico, nenhum, privado(String) }
        internal let _k: _Tipo

        public static var automatic: ModelConfiguration.CloudKitDatabase { CloudKitDatabase(_k: .automatico) }
        public static var none: ModelConfiguration.CloudKitDatabase { CloudKitDatabase(_k: .nenhum) }
        public static func `private`(_ privateDBName: String) -> ModelConfiguration.CloudKitDatabase {
            CloudKitDatabase(_k: .privado(privateDBName))
        }
    }

    public struct GroupContainer {
        internal enum _Tipo: Hashable { case automatico, nenhum, identificador(String) }
        internal let _k: _Tipo

        public static var automatic: ModelConfiguration.GroupContainer { GroupContainer(_k: .automatico) }
        public static var none: ModelConfiguration.GroupContainer { GroupContainer(_k: .nenhum) }
        public static func identifier(_ groupName: String) -> ModelConfiguration.GroupContainer {
            GroupContainer(_k: .identificador(groupName))
        }
    }

    /// o url padrão: Application Support/<nome>.store (o grupo de app, quando dado, fica numa pasta própria)
    internal static func _urlPadrao(_ nome: String, _ grupo: GroupContainer) -> URL {
        var base = URL.applicationSupportDirectory
        if case let .identificador(g) = grupo._k {
            base = base.appendingPathComponent("Group Containers").appendingPathComponent(g)
        }
        return base.appendingPathComponent(nome + ".store")
    }

    public init(isStoredInMemoryOnly: Bool = false) {
        self.init(nil, schema: nil, isStoredInMemoryOnly: isStoredInMemoryOnly)
    }

    public init(for forTypes: any PersistentModel.Type..., isStoredInMemoryOnly: Bool = false) {
        self.init(nil, schema: Schema(forTypes), isStoredInMemoryOnly: isStoredInMemoryOnly)
    }

    public init(_ name: String? = nil, schema: Schema? = nil, isStoredInMemoryOnly: Bool = false, allowsSave: Bool = true, groupContainer: ModelConfiguration.GroupContainer = .automatic, cloudKitDatabase: ModelConfiguration.CloudKitDatabase = .automatic) {
        let n = name ?? "default"
        self.name = n
        self.schema = schema
        self.isStoredInMemoryOnly = isStoredInMemoryOnly
        self.allowsSave = allowsSave
        self.groupContainer = groupContainer
        self.cloudKitDatabase = cloudKitDatabase
        // a memória não tem arquivo: o macOS usa /dev/null
        self.url = isStoredInMemoryOnly ? URL(fileURLWithPath: "/dev/null") : ModelConfiguration._urlPadrao(n, groupContainer)
        if case let .identificador(g) = groupContainer._k { groupAppContainerIdentifier = g } else { groupAppContainerIdentifier = nil }
        if case let .privado(c) = cloudKitDatabase._k { cloudKitContainerIdentifier = c } else { cloudKitContainerIdentifier = nil }
    }

    public init(_ name: String? = nil, schema: Schema? = nil, url: URL, allowsSave: Bool = true, cloudKitDatabase: ModelConfiguration.CloudKitDatabase = .automatic) {
        self.name = name ?? url.deletingPathExtension().lastPathComponent
        self.schema = schema
        self.url = url
        self.allowsSave = allowsSave
        self.isStoredInMemoryOnly = url.path == "/dev/null"
        self.groupContainer = .none
        self.cloudKitDatabase = cloudKitDatabase
        self.groupAppContainerIdentifier = nil
        if case let .privado(c) = cloudKitDatabase._k { cloudKitContainerIdentifier = c } else { cloudKitContainerIdentifier = nil }
    }

    public var id: URL { url }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(url)
        hasher.combine(name)
    }

    public static func == (lhs: ModelConfiguration, rhs: ModelConfiguration) -> Bool {
        lhs.url == rhs.url && lhs.name == rhs.name && lhs.isStoredInMemoryOnly == rhs.isStoredInMemoryOnly
            && lhs.allowsSave == rhs.allowsSave
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelConfiguration: CustomDebugStringConvertible {
    public var debugDescription: String {
        "ModelConfiguration(name: \(name), url: \(url.path), inMemory: \(isStoredInMemoryOnly), allowsSave: \(allowsSave))"
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension ModelConfiguration: DataStoreConfiguration {
    public typealias Store = DefaultStore

    public func validate() throws {
        if name.utf8.count > 255 { throw SwiftDataError.configurationFileNameTooLong }
        if name.contains("/") || name.contains(":") || name.isEmpty { throw SwiftDataError.configurationFileNameContainsInvalidCharacters }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelConfiguration: Sendable {}
@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelConfiguration.GroupContainer: Sendable {}
@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelConfiguration.CloudKitDatabase: Sendable {}

// MARK: - o protocolo de armazenamento

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol DataStore: AnyObject {
    associatedtype Configuration: DataStoreConfiguration where Self == Self.Configuration.Store
    associatedtype Snapshot: DataStoreSnapshot
    var identifier: String { get }
    var schema: Schema { get }
    var configuration: Self.Configuration { get }
    init(_ configuration: Self.Configuration, migrationPlan: (any SchemaMigrationPlan.Type)?) throws
    func erase() throws
    func fetch<T>(_ request: DataStoreFetchRequest<T>) throws -> DataStoreFetchResult<T, Self.Snapshot> where T: PersistentModel
    func fetchCount<T>(_ request: DataStoreFetchRequest<T>) throws -> Int where T: PersistentModel
    func fetchIdentifiers<T>(_ request: DataStoreFetchRequest<T>) throws -> [PersistentIdentifier] where T: PersistentModel
    func save(_ request: DataStoreSaveChangesRequest<Self.Snapshot>) throws -> DataStoreSaveChangesResult<Self.Snapshot>
    func initializeState(for editingState: EditingState)
    func invalidateState(for editingState: EditingState)
    func cachedSnapshots(for persistentIdentifiers: [PersistentIdentifier], editingState: EditingState) throws -> [PersistentIdentifier: Self.Snapshot]
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol DataStoreConfiguration: Hashable {
    associatedtype Store: DataStore where Self == Self.Store.Configuration
    var name: String { get }
    var schema: Schema? { get set }
    func validate() throws
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public typealias DataStoreSnapshotValue = Codable & Sendable

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol DataStoreSnapshot: Decodable, Encodable, Sendable {
    var persistentIdentifier: PersistentIdentifier { get }
    init(from: any BackingData, relatedBackingDatas: inout [PersistentIdentifier: any BackingData])
    func copy(persistentIdentifier: PersistentIdentifier, remappedIdentifiers: [PersistentIdentifier: PersistentIdentifier]?) -> Self
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DataStoreSnapshot {
    /// Aplica o snapshot nos dados de um modelo. O DefaultSnapshot vai direto; um snapshot de outro armazenamento é
    /// lido pela codificação dele (as chaves são DataStoreSnapshotCodingKey: o identificador e o nome de cada
    /// propriedade).
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public func _applyToBackingData(_ backingData: any BackingData) -> Bool {
        guard let n = (backingData as? any _SDTemNucleo)?._nucleo else { return false }
        if let d = self as? DefaultSnapshot {
            n.identificador = d.persistentIdentifier
            n.aplicar(d._valores)
            return true
        }
        guard let v = _sdValoresDeSnapshot(self, n.esquema) else { return false }
        n.identificador = persistentIdentifier
        n.aplicar(v)
        return true
    }
}

/// Os valores de um snapshot qualquer, pela codificação JSON dele.
internal func _sdValoresDeSnapshot(_ s: any Encodable, _ e: Schema.Entity) -> [String: _SDValor]? {
    guard let d = try? JSONEncoder().encode(s), case let .objeto(o)? = try? JSONDecoder().decode(_SDJSON.self, from: d) else { return nil }
    var out: [String: _SDValor] = [:]
    for (k, v) in o where k != DataStoreSnapshotCodingKey.persistentIdentifier.stringValue {
        if e.relationshipsByName[k] != nil, let dv = try? JSONEncoder().encode(v) {
            if let ids = try? JSONDecoder().decode([PersistentIdentifier].self, from: dv) { out[k] = .refs(ids); continue }
            if let id = try? JSONDecoder().decode(PersistentIdentifier?.self, from: dv) { out[k] = .ref(id); continue }
        }
        if let dv = try? JSONEncoder().encode(v) { out[k] = .json(dv) }
    }
    return out
}

/// Um valor JSON qualquer.
internal indirect enum _SDJSON: Codable, Sendable {
    case nulo
    case logico(Bool)
    case numero(Double)
    case texto(String)
    case lista([_SDJSON])
    case objeto([String: _SDJSON])

    init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .nulo }
        else if let b = try? c.decode(Bool.self) { self = .logico(b) }
        else if let n = try? c.decode(Double.self) { self = .numero(n) }
        else if let s = try? c.decode(String.self) { self = .texto(s) }
        else if let l = try? c.decode([_SDJSON].self) { self = .lista(l) }
        else { self = .objeto(try c.decode([String: _SDJSON].self)) }
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        switch self {
        case .nulo: try c.encodeNil()
        case let .logico(b): try c.encode(b)
        case let .numero(n): try c.encode(n)
        case let .texto(s): try c.encode(s)
        case let .lista(l): try c.encode(l)
        case let .objeto(o): try c.encode(o)
        }
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public enum DataStoreSnapshotCodingKey: CodingKey {
    case persistentIdentifier
    case modeledProperty(String)

    public var stringValue: String {
        switch self {
        case .persistentIdentifier: return "persistentIdentifier"
        case let .modeledProperty(n): return n
        }
    }

    public init?(stringValue: String) {
        self = stringValue == "persistentIdentifier" ? .persistentIdentifier : .modeledProperty(stringValue)
    }

    public var intValue: Int? { nil }

    public init?(intValue: Int) { return nil }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultSnapshot: DataStoreSnapshot {
    public let persistentIdentifier: PersistentIdentifier
    internal var _valores: [String: _SDValor]

    internal init(_id: PersistentIdentifier, _valores: [String: _SDValor]) {
        self.persistentIdentifier = _id
        self._valores = _valores
    }

    public init(from backingData: any BackingData, relatedBackingDatas: inout [PersistentIdentifier: any BackingData]) {
        if let n = (backingData as? any _SDTemNucleo)?._nucleo {
            persistentIdentifier = n.identificador
            _valores = n.valoresParaGuardar()
        } else {
            persistentIdentifier = backingData.persistentModelID ?? PersistentIdentifier._temporario("")
            _valores = [:]
        }
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: DataStoreSnapshotCodingKey.self)
        persistentIdentifier = try c.decode(PersistentIdentifier.self, forKey: .persistentIdentifier)
        var v: [String: _SDValor] = [:]
        for k in c.allKeys {
            if case .modeledProperty = k { v[k.stringValue] = try c.decode(_SDValor.self, forKey: k) }
        }
        _valores = v
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: DataStoreSnapshotCodingKey.self)
        try c.encode(persistentIdentifier, forKey: .persistentIdentifier)
        for (k, v) in _valores { try c.encode(v, forKey: .modeledProperty(k)) }
    }

    public func copy(persistentIdentifier: PersistentIdentifier, remappedIdentifiers: [PersistentIdentifier: PersistentIdentifier]? = [:]) -> DefaultSnapshot {
        let mapa = remappedIdentifiers ?? [:]
        var v = _valores
        for (k, x) in v {
            switch x {
            case let .ref(id?): v[k] = .ref(mapa[id] ?? id)
            case let .refs(ids): v[k] = .refs(ids.map { mapa[$0] ?? $0 })
            default: break
            }
        }
        return DefaultSnapshot(_id: persistentIdentifier, _valores: v)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DataStoreFetchRequest<T>: Sendable where T: PersistentModel {
    public let editingState: EditingState
    public let descriptor: FetchDescriptor<T>

    internal init(editingState: EditingState, descriptor: FetchDescriptor<T>) {
        self.editingState = editingState
        self.descriptor = descriptor
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DataStoreFetchResult<ModelType, SnapshotType>: Sendable where ModelType: PersistentModel, SnapshotType: DataStoreSnapshot {
    public let descriptor: FetchDescriptor<ModelType>
    public let fetchedSnapshots: [SnapshotType]
    public let relatedSnapshots: [PersistentIdentifier: SnapshotType]

    public init(descriptor: FetchDescriptor<ModelType>, fetchedSnapshots: [SnapshotType], relatedSnapshots: [PersistentIdentifier: SnapshotType] = [:]) {
        self.descriptor = descriptor
        self.fetchedSnapshots = fetchedSnapshots
        self.relatedSnapshots = relatedSnapshots
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DataStoreSaveChangesRequest<SnapshotType>: Sendable where SnapshotType: DataStoreSnapshot {
    public let inserted: [SnapshotType]
    public let updated: [SnapshotType]
    public let deleted: [SnapshotType]
    public let editingState: EditingState

    internal init(inserted: [SnapshotType], updated: [SnapshotType], deleted: [SnapshotType], editingState: EditingState) {
        self.inserted = inserted
        self.updated = updated
        self.deleted = deleted
        self.editingState = editingState
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
final public class DataStoreSaveChangesResult<T>: Sendable where T: DataStoreSnapshot {
    final public let remappedIdentifiers: [PersistentIdentifier: PersistentIdentifier]
    final public let storeIdentifier: String
    final public let snapshotsToReregister: [PersistentIdentifier: T]
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    final public var historyToken: (any HistoryToken)? { _token }
    internal let _token: (any HistoryToken & Sendable)?

    public init(for storeIdentifier: String, remappedIdentifiers: [PersistentIdentifier: PersistentIdentifier] = [:], snapshotsToReregister: [PersistentIdentifier: T] = [:]) {
        self.storeIdentifier = storeIdentifier
        self.remappedIdentifiers = remappedIdentifiers
        self.snapshotsToReregister = snapshotsToReregister
        self._token = nil
    }

    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public init(for storeIdentifier: String, remappedIdentifiers: [PersistentIdentifier: PersistentIdentifier] = [:], snapshotsToReregister: [PersistentIdentifier: T] = [:], historyToken: (any HistoryToken)?) {
        self.storeIdentifier = storeIdentifier
        self.remappedIdentifiers = remappedIdentifiers
        self.snapshotsToReregister = snapshotsToReregister
        self._token = historyToken.map { _sdTokenSendable($0) }
    }
}

private func _sdTokenSendable(_ t: any HistoryToken) -> any HistoryToken & Sendable {
    func abrir<H: HistoryToken>(_ h: H) -> any HistoryToken & Sendable { h }
    return abrir(t)
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol DataStoreBatching: DataStore {
    func delete<T>(_ request: DataStoreBatchDeleteRequest<T>) throws where T: PersistentModel
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DataStoreBatchDeleteRequest<T>: Sendable where T: PersistentModel {
    public let editingState: EditingState
    public let predicate: Predicate<T>?
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public var includeSubclasses: Bool { _subclasses }
    internal let _subclasses: Bool

    internal init(editingState: EditingState, predicate: Predicate<T>?, includeSubclasses: Bool) {
        self.editingState = editingState
        self.predicate = predicate
        self._subclasses = includeSubclasses
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct EditingState: Identifiable, Sendable {
    public typealias ID = UUID
    public let id: UUID
    public var author: String?

    internal init(author: String? = nil) {
        id = UUID()
        self.author = author
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DataStoreConfiguration {
    /// o padrão aceita qualquer configuração, como no macOS
    public func validate() throws {}
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DataStore {
    public func fetchCount<T>(_ request: DataStoreFetchRequest<T>) throws -> Int where T: PersistentModel {
        try fetch(request).fetchedSnapshots.count
    }

    public func fetchIdentifiers<T>(_ request: DataStoreFetchRequest<T>) throws -> [PersistentIdentifier] where T: PersistentModel {
        try fetch(request).fetchedSnapshots.map { $0.persistentIdentifier }
    }

    /// um armazenamento que não sabe se apagar recusa, como no macOS
    public func erase() throws {
        throw DataStoreError.unsupportedFeature
    }

    /// o padrão não guarda estado por contexto (o macOS também não)
    public func initializeState(for editingState: EditingState) {}

    /// o padrão não guarda estado por contexto (o macOS também não)
    public func invalidateState(for editingState: EditingState) {}

    /// o padrão não tem cache: o contexto busca de novo
    public func cachedSnapshots(for persistentIdentifiers: [PersistentIdentifier], editingState: EditingState) throws -> [PersistentIdentifier: Self.Snapshot] {
        [:]
    }
}

// MARK: - o arquivo do armazenamento padrão

internal struct _SDMudanca: Codable, Sendable {
    var tipo: Int   // 0 inserção, 1 atualização, 2 remoção
    var id: PersistentIdentifier
    var atributos: [String]
    var lapide: [String: _SDValor]
}

internal struct _SDTransacao: Codable, Sendable {
    var numero: Int64
    var data: Date
    var autor: String?
    var pacote: String
    var processo: String
    var mudancas: [_SDMudanca]
}

internal struct _SDArquivo: Codable {
    var identificador: String
    var proxima: Int64
    var proximaTransacao: Int64
    var registros: [DefaultSnapshot]
    var historico: [_SDTransacao]
}

// MARK: - DefaultStore

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
final public class DefaultStore: DataStore, DataStoreBatching {
    public typealias Configuration = ModelConfiguration
    public typealias Snapshot = DefaultSnapshot

    final public let name: String
    final public let schema: Schema
    final public let configuration: ModelConfiguration
    internal let _fila = DispatchQueue(label: "mos.swiftdata.store")
    internal var _id: String
    internal var _proxima: Int64 = 1
    internal var _proximaTransacao: Int64 = 1
    internal var _registros: [String: [PersistentIdentifier: DefaultSnapshot]] = [:]
    internal var _ordem: [String: [PersistentIdentifier]] = [:]
    internal var _historico: [_SDTransacao] = []
    internal var _estados: Set<UUID> = []

    final public var identifier: String { _id }

    internal init(_configuracao configuration: ModelConfiguration, esquema: Schema) throws {
        self.configuration = configuration
        self.name = configuration.name
        self.schema = configuration.schema ?? esquema
        self._id = UUID().uuidString
        try _carregar()
    }

    convenience public init(_ configuration: ModelConfiguration, migrationPlan: (any SchemaMigrationPlan.Type)? = nil) throws {
        let esquema: Schema
        if let s = configuration.schema {
            esquema = s
        } else if let plano = migrationPlan, let ultimo = plano.schemas.last {
            esquema = Schema(versionedSchema: ultimo)
        } else {
            esquema = Schema()
        }
        try self.init(_configuracao: configuration, esquema: esquema)
    }

    private func _carregar() throws {
        guard !configuration.isStoredInMemoryOnly else { return }
        let fm = FileManager.default
        guard fm.fileExists(atPath: configuration.url.path) else { return }
        let d: Data
        do { d = try Data(contentsOf: configuration.url) } catch { throw SwiftDataError.loadIssueModelContainer }
        guard !d.isEmpty else { return }
        let a: _SDArquivo
        do { a = try JSONDecoder().decode(_SDArquivo.self, from: d) } catch { throw SwiftDataError.loadIssueModelContainer }
        _id = a.identificador
        _proxima = a.proxima
        _proximaTransacao = a.proximaTransacao
        _historico = a.historico
        for s in a.registros {
            let e = s.persistentIdentifier.entityName
            _registros[e, default: [:]][s.persistentIdentifier] = s
            _ordem[e, default: []].append(s.persistentIdentifier)
        }
    }

    private func _gravar() throws {
        guard !configuration.isStoredInMemoryOnly else { return }
        var todos: [DefaultSnapshot] = []
        for e in _ordem.keys.sorted() {
            for id in _ordem[e] ?? [] { if let s = _registros[e]?[id] { todos.append(s) } }
        }
        let a = _SDArquivo(identificador: _id, proxima: _proxima, proximaTransacao: _proximaTransacao, registros: todos, historico: _historico)
        let fm = FileManager.default
        try fm.createDirectory(at: configuration.url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try JSONEncoder().encode(a).write(to: configuration.url, options: .atomic)
    }

    /// as entidades de um tipo: a dele e as das subclasses
    private func _entidades<T: PersistentModel>(_ t: T.Type) -> [String] {
        let nome = Schema._nomeEntidade(t)
        var out = [nome]
        if let e = schema.entitiesByName[nome] {
            var fila = Array(e.subentities)
            while let s = fila.popLast() {
                out.append(s.name)
                fila += s.subentities
            }
        }
        return out
    }

    final public func erase() throws {
        try _fila.sync {
            _registros = [:]
            _ordem = [:]
            _historico = []
            if !configuration.isStoredInMemoryOnly, FileManager.default.fileExists(atPath: configuration.url.path) {
                try FileManager.default.removeItem(at: configuration.url)
            }
        }
    }

    final public func initializeState(for editingState: EditingState) {
        _ = _fila.sync { _estados.insert(editingState.id) }
    }

    final public func invalidateState(for editingState: EditingState) {
        _ = _fila.sync { _estados.remove(editingState.id) }
    }

    /// todos os snapshots da entidade; o contexto filtra e ordena (preferInMemoryFilter)
    final public func fetch<T>(_ request: DataStoreFetchRequest<T>) throws -> DataStoreFetchResult<T, DefaultStore.Snapshot> where T: PersistentModel {
        let lista: [DefaultSnapshot] = _fila.sync {
            _entidades(T.self).flatMap { e in (_ordem[e] ?? []).compactMap { _registros[e]?[$0] } }
        }
        return DataStoreFetchResult(descriptor: request.descriptor, fetchedSnapshots: lista)
    }

    final public func fetchCount<T>(_ request: DataStoreFetchRequest<T>) throws -> Int where T: PersistentModel {
        _fila.sync { _entidades(T.self).reduce(0) { $0 + (_ordem[$1]?.count ?? 0) } }
    }

    final public func fetchIdentifiers<T>(_ request: DataStoreFetchRequest<T>) throws -> [PersistentIdentifier] where T: PersistentModel {
        _fila.sync { _entidades(T.self).flatMap { _ordem[$0] ?? [] } }
    }

    /// sem predicado apaga a entidade inteira; com predicado o contexto avalia nos modelos
    final public func delete<T>(_ request: DataStoreBatchDeleteRequest<T>) throws where T: PersistentModel {
        guard request.predicate == nil else { throw DataStoreError.preferInMemoryFilter }
        try _fila.sync {
            var mudancas: [_SDMudanca] = []
            for e in (request._subclasses ? _entidades(T.self) : [Schema._nomeEntidade(T.self)]) {
                for id in _ordem[e] ?? [] {
                    mudancas.append(_SDMudanca(tipo: 2, id: id, atributos: [], lapide: _lapide(_registros[e]?[id])))
                }
                _registros[e] = [:]
                _ordem[e] = []
            }
            _registrarTransacao(mudancas, autor: request.editingState.author)
            try _gravar()
        }
    }

    /// os valores que ficam na lápide: os atributos com preserveValueOnDeletion
    private func _lapide(_ s: DefaultSnapshot?) -> [String: _SDValor] {
        guard let s, let e = schema.entitiesByName[s.persistentIdentifier.entityName] else { return [:] }
        var out: [String: _SDValor] = [:]
        for a in e.attributes where a.options.contains(.preserveValueOnDeletion) {
            if let v = s._valores[a.name] { out[a.name] = v }
        }
        return out
    }

    private func _registrarTransacao(_ mudancas: [_SDMudanca], autor: String?) {
        guard !mudancas.isEmpty else { return }
        let t = _SDTransacao(numero: _proximaTransacao, data: Date(), autor: autor,
                             pacote: Bundle.main.bundleIdentifier.map { String(describing: $0) } ?? "",
                             processo: String(ProcessInfo.processInfo.processIdentifier), mudancas: mudancas)
        _proximaTransacao += 1
        _historico.append(t)
    }

    final public func save(_ request: DataStoreSaveChangesRequest<DefaultStore.Snapshot>) throws -> DataStoreSaveChangesResult<DefaultStore.Snapshot> {
        guard configuration.allowsSave else { throw SwiftDataError.modelValidationFailure }
        return try _fila.sync {
            var mapa: [PersistentIdentifier: PersistentIdentifier] = [:]
            for s in request.inserted where s.persistentIdentifier.id._temporario || s.persistentIdentifier.storeIdentifier != _id {
                let novo = PersistentIdentifier(loja: _id, entidade: s.persistentIdentifier.entityName, chave: String(_proxima), temporario: false)
                _proxima += 1
                mapa[s.persistentIdentifier] = novo
            }
            var reregistrar: [PersistentIdentifier: DefaultSnapshot] = [:]
            var mudancas: [_SDMudanca] = []
            for s in request.inserted {
                let id = mapa[s.persistentIdentifier] ?? s.persistentIdentifier
                let c = s.copy(persistentIdentifier: id, remappedIdentifiers: mapa)
                let e = id.entityName
                if _registros[e]?[id] == nil { _ordem[e, default: []].append(id) }
                _registros[e, default: [:]][id] = c
                reregistrar[id] = c
                mudancas.append(_SDMudanca(tipo: 0, id: id, atributos: [], lapide: [:]))
            }
            for s in request.updated {
                let id = mapa[s.persistentIdentifier] ?? s.persistentIdentifier
                let c = s.copy(persistentIdentifier: id, remappedIdentifiers: mapa)
                let e = id.entityName
                let antigo = _registros[e]?[id]
                if antigo == nil { _ordem[e, default: []].append(id) }
                _registros[e, default: [:]][id] = c
                reregistrar[id] = c
                let alterados = c._valores.keys.filter { antigo?._valores[$0] != c._valores[$0] }.sorted()
                mudancas.append(_SDMudanca(tipo: 1, id: id, atributos: alterados, lapide: [:]))
            }
            for s in request.deleted {
                let id = mapa[s.persistentIdentifier] ?? s.persistentIdentifier
                let e = id.entityName
                let antigo = _registros[e]?[id]
                _registros[e]?[id] = nil
                _ordem[e]?.removeAll { $0 == id }
                mudancas.append(_SDMudanca(tipo: 2, id: id, atributos: [], lapide: _lapide(antigo ?? s)))
            }
            _registrarTransacao(mudancas, autor: request.editingState.author)
            try _gravar()
            return DataStoreSaveChangesResult(for: _id, remappedIdentifiers: mapa, snapshotsToReregister: reregistrar)
        }
    }

    final public func cachedSnapshots(for persistentIdentifiers: [PersistentIdentifier], editingState: EditingState) throws -> [PersistentIdentifier: DefaultStore.Snapshot] {
        _fila.sync {
            var out: [PersistentIdentifier: DefaultSnapshot] = [:]
            for id in persistentIdentifiers {
                if let s = _registros[id.entityName]?[id] { out[id] = s }
            }
            return out
        }
    }

    internal func _snapshot(_ id: PersistentIdentifier) -> DefaultSnapshot? {
        _fila.sync { _registros[id.entityName]?[id] }
    }
}

// MARK: - histórico

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryTransaction: Hashable, Identifiable, Sendable {
    associatedtype TokenType: Comparable, Hashable, Identifiable, Sendable
    associatedtype TransactionIdentifier: Comparable, Hashable, Sendable
    var timestamp: Date { get }
    var changes: [HistoryChange] { get }
    var token: Self.TokenType { get }
    var transactionIdentifier: Self.TransactionIdentifier { get }
    var storeIdentifier: String { get }
    var author: String? { get }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public enum HistoryChange: Sendable {
    public var changedPersistentIdentifier: PersistentIdentifier {
        switch self {
        case let .insert(i): return i.changedPersistentIdentifier
        case let .update(u): return u.changedPersistentIdentifier
        case let .delete(d): return d.changedPersistentIdentifier
        }
    }

    case insert(any HistoryInsert)
    case update(any HistoryUpdate)
    case delete(any HistoryDelete)
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryInsert<Model>: Sendable {
    associatedtype Model: PersistentModel
    associatedtype TransactionIdentifier: Comparable, Hashable, Sendable
    associatedtype ChangeIdentifier: Comparable, Hashable, Sendable
    var changeIdentifier: Self.ChangeIdentifier { get }
    var transactionIdentifier: Self.TransactionIdentifier { get }
    var changedPersistentIdentifier: PersistentIdentifier { get }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryUpdate<Model>: Sendable {
    associatedtype Model: PersistentModel
    associatedtype TransactionIdentifier: Comparable, Hashable, Sendable
    associatedtype ChangeIdentifier: Comparable, Hashable, Sendable
    typealias PropertyUpdate = PartialKeyPath<Self.Model> & Sendable
    var changeIdentifier: Self.ChangeIdentifier { get }
    var transactionIdentifier: Self.TransactionIdentifier { get }
    var changedPersistentIdentifier: PersistentIdentifier { get }
    var updatedAttributes: [any PartialKeyPath<Self.Model> & Sendable] { get }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryDelete<Model>: Sendable {
    associatedtype Model: PersistentModel
    associatedtype TransactionIdentifier: Comparable, Hashable, Sendable
    associatedtype ChangeIdentifier: Comparable, Hashable, Sendable
    var changeIdentifier: Self.ChangeIdentifier { get }
    var transactionIdentifier: Self.TransactionIdentifier { get }
    var changedPersistentIdentifier: PersistentIdentifier { get }
    var tombstone: HistoryTombstone<Self.Model> { get }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryToken: Comparable, Decodable, Encodable, Hashable, Identifiable, Sendable {
    associatedtype TokenType: Decodable, Encodable, Hashable, Sendable
    var tokenValue: Self.TokenType? { get }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension HistoryToken {
    /// o armazenamento do ficha: a chave de um valor [armazenamento: número]
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public var storeIdentifier: String {
        if let d = tokenValue as? [String: Int64], let k = d.keys.sorted().first { return k }
        return ""
    }
}

/// Um valor da lápide como `any Sendable`: o Sendable é um protocolo marcador, sem tabela de testemunhas, e o
/// existencial tem o mesmo formato do Any (os valores guardados são Codable e Sendable pelo @Model).
internal func _sdComoSendable(_ v: Any) -> any Sendable {
    unsafeBitCast(v, to: (any Sendable).self)
}

/// Decodifica um JSON guardado como o tipo dado (sem genérico).
internal func _sdDecodificarTipo(_ t: Any.Type, _ d: Data) -> Any? {
    guard let dt = t as? any Decodable.Type else { return nil }
    func abrir<D: Decodable>(_ x: D.Type) -> Any? { try? JSONDecoder().decode(D.self, from: d) }
    return abrir(dt)
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct HistoryTombstone<Model>: Sequence, @unchecked Sendable where Model: PersistentModel {
    internal let _valores: [String: _SDValor]

    public struct Iterator: IteratorProtocol {
        internal var _itens: [Any]
        internal var _i = 0

        public mutating func next() -> Any? {
            guard _i < _itens.count else { return nil }
            defer { _i += 1 }
            return _itens[_i]
        }

        public typealias Element = Any
    }

    public subscript(keyPath: PartialKeyPath<Model>) -> (any Sendable)? {
        guard let n = _sdNomePropriedade(keyPath, em: Model.self), let v = _valores[n] else { return nil }
        switch v {
        case let .json(d): return _sdDecodificarTipo(type(of: keyPath).valueType, d).map { _sdComoSendable($0) }
        case let .ref(id): return id
        case let .refs(ids): return ids
        }
    }

    public func makeIterator() -> HistoryTombstone<Model>.Iterator {
        var itens: [Any] = []
        for m in Model.schemaMetadata {
            guard let k = m._caminho as? PartialKeyPath<Model> else { continue }
            if let v = self[k] { itens.append(v) }
        }
        return Iterator(_itens: itens)
    }

    public typealias Element = Any
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct HistoryDescriptor<TransactionType> where TransactionType: HistoryTransaction {
    public var predicate: Predicate<TransactionType>?
    public var fetchLimit: UInt64 = 0
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public var sortBy: [SortDescriptor<TransactionType>] {
        get { _ordem }
        set { _ordem = newValue }
    }
    internal var _ordem: [SortDescriptor<TransactionType>] = []

    public init(predicate: Predicate<TransactionType>? = nil) {
        self.predicate = predicate
    }

    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public init(predicate: Predicate<TransactionType>? = nil, sortBy: [SortDescriptor<TransactionType>] = []) {
        self.predicate = predicate
        self._ordem = sortBy
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public protocol HistoryProviding {
    associatedtype HistoryType: HistoryTransaction
    static var historyType: Self.HistoryType.Type { get }
    func fetchHistory(_ descriptor: HistoryDescriptor<Self.HistoryType>) throws -> [Self.HistoryType]
    func deleteHistory(_ descriptor: HistoryDescriptor<Self.HistoryType>) throws
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultHistoryTransaction: HistoryTransaction {
    public typealias TransactionIdentifier = Int64
    public typealias TokenType = DefaultHistoryToken

    public var id: Int64 { transactionIdentifier }
    public let timestamp: Date
    public let changes: [HistoryChange]
    public let token: DefaultHistoryTransaction.TokenType
    public let transactionIdentifier: DefaultHistoryTransaction.TransactionIdentifier
    public let storeIdentifier: String
    public let bundleIdentifier: String
    public let processIdentifier: String
    public let author: String?

    public static func == (lhs: DefaultHistoryTransaction, rhs: DefaultHistoryTransaction) -> Bool {
        lhs.transactionIdentifier == rhs.transactionIdentifier && lhs.storeIdentifier == rhs.storeIdentifier
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(transactionIdentifier)
        hasher.combine(storeIdentifier)
    }

    public typealias ID = Int64
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultHistoryInsert<Model>: HistoryInsert where Model: PersistentModel {
    public typealias TransactionIdentifier = Int64
    public typealias ChangeIdentifier = Int64
    public let changeIdentifier: DefaultHistoryInsert<Model>.ChangeIdentifier
    public let transactionIdentifier: DefaultHistoryInsert<Model>.TransactionIdentifier
    public let changedPersistentIdentifier: PersistentIdentifier

    public static func == (lhs: DefaultHistoryInsert<Model>, rhs: DefaultHistoryInsert<Model>) -> Bool {
        lhs.changeIdentifier == rhs.changeIdentifier && lhs.transactionIdentifier == rhs.transactionIdentifier
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(changeIdentifier)
        hasher.combine(transactionIdentifier)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultHistoryUpdate<Model>: HistoryUpdate where Model: PersistentModel {
    public typealias TransactionIdentifier = Int64
    public typealias ChangeIdentifier = Int64
    public typealias PropertyUpdate = PartialKeyPath<Model> & Sendable
    public let changeIdentifier: DefaultHistoryUpdate<Model>.ChangeIdentifier
    public let transactionIdentifier: DefaultHistoryUpdate<Model>.TransactionIdentifier
    public let changedPersistentIdentifier: PersistentIdentifier
    public let updatedAttributes: [any PartialKeyPath<Model> & Sendable]

    public static func == (lhs: DefaultHistoryUpdate<Model>, rhs: DefaultHistoryUpdate<Model>) -> Bool {
        lhs.changeIdentifier == rhs.changeIdentifier && lhs.transactionIdentifier == rhs.transactionIdentifier
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(changeIdentifier)
        hasher.combine(transactionIdentifier)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultHistoryDelete<Model>: HistoryDelete where Model: PersistentModel {
    public typealias TransactionIdentifier = Int64
    public typealias ChangeIdentifier = Int64
    public let changeIdentifier: DefaultHistoryDelete<Model>.ChangeIdentifier
    public let transactionIdentifier: DefaultHistoryDelete<Model>.TransactionIdentifier
    public let changedPersistentIdentifier: PersistentIdentifier
    public let tombstone: HistoryTombstone<Model>

    public static func == (lhs: DefaultHistoryDelete<Model>, rhs: DefaultHistoryDelete<Model>) -> Bool {
        lhs.changeIdentifier == rhs.changeIdentifier && lhs.transactionIdentifier == rhs.transactionIdentifier
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(changeIdentifier)
        hasher.combine(transactionIdentifier)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
public struct DefaultHistoryToken: HistoryToken, Comparable & Hashable & Identifiable & Sendable, Codable {
    public typealias TokenType = [String: Int64]
    internal let _valor: [String: Int64]

    internal init(_valor: [String: Int64]) { self._valor = _valor }

    public var id: Int {
        var h = Hasher()
        for k in _valor.keys.sorted() {
            h.combine(k)
            h.combine(_valor[k])
        }
        return h.finalize()
    }

    public var tokenValue: DefaultHistoryToken.TokenType? { _valor }

    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    public var storeIdentifier: String { _valor.keys.sorted().first ?? "" }

    public static func == (lhs: DefaultHistoryToken, rhs: DefaultHistoryToken) -> Bool { lhs._valor == rhs._valor }

    public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }

    /// um é anterior quando nenhuma transação dele passa da outra e alguma fica antes
    public static func < (lhs: DefaultHistoryToken, rhs: DefaultHistoryToken) -> Bool {
        var menor = false
        for (k, v) in lhs._valor {
            guard let o = rhs._valor[k] else { continue }
            if v > o { return false }
            if v < o { menor = true }
        }
        return menor
    }

    public typealias ID = Int

    private enum _Chaves: String, CodingKey { case value }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(_valor, forKey: .value)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        _valor = try c.decode([String: Int64].self, forKey: .value)
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DefaultStore: HistoryProviding {
    public static var historyType: DefaultHistoryTransaction.Type { DefaultHistoryTransaction.self }

    public typealias HistoryType = DefaultHistoryTransaction
    public typealias TokenType = DefaultHistoryToken

    /// as transações do arquivo, com as mudanças tipadas pelo modelo de cada entidade
    internal func _transacoes() -> [DefaultHistoryTransaction] {
        let lista = _fila.sync { _historico }
        return lista.map { t in
            var mudancas: [HistoryChange] = []
            for (i, m) in t.mudancas.enumerated() {
                guard let tipo = schema._tipo(m.id.entityName) else { continue }
                mudancas.append(_sdMudanca(tipo, m, numero: Int64(i), transacao: t.numero))
            }
            return DefaultHistoryTransaction(timestamp: t.data, changes: mudancas,
                                             token: DefaultHistoryToken(_valor: [_id: t.numero]),
                                             transactionIdentifier: t.numero, storeIdentifier: _id,
                                             bundleIdentifier: t.pacote, processIdentifier: t.processo, author: t.autor)
        }
    }

    final public func fetchHistory(_ descriptor: HistoryDescriptor<DefaultHistoryTransaction>) throws -> [DefaultHistoryTransaction] {
        var lista = _transacoes()
        if let p = descriptor.predicate { lista = try lista.filter { try p.evaluate($0) } }
        if !descriptor._ordem.isEmpty {
            let ordem = descriptor._ordem
            lista.sort { a, b in
                for s in ordem {
                    switch s.compare(a, b) {
                    case .orderedAscending: return true
                    case .orderedDescending: return false
                    case .orderedSame: continue
                    }
                }
                return false
            }
        }
        if descriptor.fetchLimit > 0, lista.count > Int(descriptor.fetchLimit) { lista = Array(lista.prefix(Int(descriptor.fetchLimit))) }
        return lista
    }

    final public func deleteHistory(_ descriptor: HistoryDescriptor<DefaultHistoryTransaction>) throws {
        let apagar = Set(try fetchHistory(descriptor).map { $0.transactionIdentifier })
        try _fila.sync {
            _historico.removeAll { apagar.contains($0.numero) }
            try _gravar()
        }
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
internal func _sdMudanca(_ t: any PersistentModel.Type, _ m: _SDMudanca, numero: Int64, transacao: Int64) -> HistoryChange {
    func abrir<M: PersistentModel>(_ x: M.Type) -> HistoryChange {
        switch m.tipo {
        case 0:
            return .insert(DefaultHistoryInsert<M>(changeIdentifier: numero, transactionIdentifier: transacao, changedPersistentIdentifier: m.id))
        case 1:
            var caminhos: [any PartialKeyPath<M> & Sendable] = []
            for meta in M.schemaMetadata where m.atributos.contains(meta._nome) {
                if let k = meta._caminho as? PartialKeyPath<M> { caminhos.append(k) }
            }
            return .update(DefaultHistoryUpdate<M>(changeIdentifier: numero, transactionIdentifier: transacao, changedPersistentIdentifier: m.id, updatedAttributes: caminhos))
        default:
            return .delete(DefaultHistoryDelete<M>(changeIdentifier: numero, transactionIdentifier: transacao, changedPersistentIdentifier: m.id, tombstone: HistoryTombstone<M>(_valores: m.lapide)))
        }
    }
    return abrir(t)
}
