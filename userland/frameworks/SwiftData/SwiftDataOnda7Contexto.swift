// mOS — SwiftData.framework: ModelContainer, ModelContext, FetchDescriptor e os resultados, os atores de modelo,
// o ResultsObserver e o HistoryObserver.
//
// O contexto registra os modelos pelo identificador, guarda as inserções, alterações e remoções pendentes, aplica as
// regras de remoção dos relacionamentos (cascade, nullify, deny) e salva pelo protocolo DataStore. A busca pede os
// snapshots ao armazenamento e filtra, ordena e corta em memória com o Predicate e os SortDescriptor do Foundation.
// Um atributo único (@Attribute(.unique) ou #Unique) faz a inserção virar atualização do registro que já existe.
public import Foundation
import Dispatch

// MARK: - FetchDescriptor

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public struct FetchDescriptor<T> where T: PersistentModel {
    public var predicate: Predicate<T>?
    public var sortBy: [SortDescriptor<T>]
    public var fetchLimit: Int?
    public var fetchOffset: Int?
    public var includePendingChanges: Bool = true
    public var propertiesToFetch: [PartialKeyPath<T>] = []
    public var relationshipKeyPathsForPrefetching: [PartialKeyPath<T>] = []

    public init(predicate: Predicate<T>? = nil, sortBy: [SortDescriptor<T>] = []) {
        self.predicate = predicate
        self.sortBy = sortBy
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension FetchDescriptor: Equatable {
    /// o predicado não é Equatable: dois descritores são iguais quando os predicados têm a mesma descrição
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static func == (lhs: FetchDescriptor<T>, rhs: FetchDescriptor<T>) -> Bool {
        lhs.sortBy == rhs.sortBy && lhs.fetchLimit == rhs.fetchLimit && lhs.fetchOffset == rhs.fetchOffset
            && lhs.includePendingChanges == rhs.includePendingChanges
            && lhs.propertiesToFetch == rhs.propertiesToFetch
            && lhs.relationshipKeyPathsForPrefetching == rhs.relationshipKeyPathsForPrefetching
            && (lhs.predicate == nil) == (rhs.predicate == nil)
            && lhs.predicate.map { String(describing: $0.expression) } == rhs.predicate.map { String(describing: $0.expression) }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension FetchDescriptor: @unchecked Sendable {}

// MARK: - FetchResultsCollection

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public struct FetchResultsCollection<Element>: RandomAccessCollection {
    internal let _lote: _SDLote<Element>

    public var startIndex: Int { 0 }
    public var endIndex: Int { _lote.total }
    public subscript(position: Int) -> Element { _lote.elemento(position) }

    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<FetchResultsCollection<Element>>
    public typealias SubSequence = Slice<FetchResultsCollection<Element>>
}

/// Os resultados em lotes: cada lote é montado na primeira leitura de um índice dele.
internal final class _SDLote<Element>: @unchecked Sendable {
    let total: Int
    let tamanho: Int
    let montar: (Range<Int>) -> [Element]
    var lotes: [Int: [Element]] = [:]

    init(total: Int, tamanho: Int, montar: @escaping (Range<Int>) -> [Element]) {
        self.total = total
        self.tamanho = max(tamanho, 1)
        self.montar = montar
    }

    convenience init(_ itens: [Element]) {
        self.init(total: itens.count, tamanho: max(itens.count, 1)) { r in Array(itens[r]) }
    }

    func elemento(_ i: Int) -> Element {
        let l = i / tamanho
        if lotes[l] == nil {
            let ini = l * tamanho
            lotes[l] = montar(ini..<min(ini + tamanho, total))
        }
        return lotes[l]![i - l * tamanho]
    }
}

// MARK: - ModelContainer

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public class ModelContainer: Equatable, @unchecked Sendable {
    final public let schema: Schema
    final public let migrationPlan: (any SchemaMigrationPlan.Type)?
    internal var _configs: Set<ModelConfiguration>
    internal var _lojas: [(nome: String, loja: any DataStore, entidades: Set<String>?)] = []
    internal var _principal: ModelContext?
    internal var _historicos: [_SDFraco<AnyObject>] = []

    public var configurations: Set<ModelConfiguration> {
        get { _configs }
        set { _configs = newValue }
    }

    @MainActor public var mainContext: ModelContext {
        if let c = _principal { return c }
        let c = ModelContext(self)
        // o contexto principal salva sozinho, como no macOS
        c.autosaveEnabled = true
        _principal = c
        return c
    }

    @available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
    public func storeIdentifier(forConfigurationNamed name: String) -> String? {
        _lojas.first { $0.nome == name }?.loja.identifier
    }

    @available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
    public func configurationName(forStoreIdentifier identifier: String) -> String? {
        _lojas.first { $0.loja.identifier == identifier }?.nome
    }

    public static func == (lhs: ModelContainer, rhs: ModelContainer) -> Bool { lhs === rhs }

    convenience public init(for forTypes: any PersistentModel.Type..., migrationPlan: (any SchemaMigrationPlan.Type)? = nil, configurations: ModelConfiguration...) throws {
        try self.init(for: Schema(forTypes), migrationPlan: migrationPlan, configurations: configurations)
    }

    convenience public init(for givenSchema: Schema, migrationPlan: (any SchemaMigrationPlan.Type)? = nil, configurations: ModelConfiguration...) throws {
        try self.init(for: givenSchema, migrationPlan: migrationPlan, configurations: configurations)
    }

    public init(for givenSchema: Schema, migrationPlan: (any SchemaMigrationPlan.Type)? = nil, configurations: [ModelConfiguration]) throws {
        self.schema = givenSchema
        self.migrationPlan = migrationPlan
        let lista = configurations.isEmpty ? [ModelConfiguration(schema: givenSchema)] : configurations
        self._configs = Set(lista)
        var urls: Set<String> = []
        for c in lista {
            if !c.isStoredInMemoryOnly {
                if urls.contains(c.url.path) { throw SwiftDataError.duplicateConfiguration }
                urls.insert(c.url.path)
            }
            if let s = c.schema {
                for e in s.entities where givenSchema.entitiesByName[e.name] == nil {
                    throw SwiftDataError.configurationSchemaNotFoundInContainerSchema
                }
            }
            let loja = try DefaultStore(_configuracao: c, esquema: givenSchema)
            _lojas.append((c.name, loja, c.schema.map { Set($0.entities.map { $0.name }) }))
        }
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    convenience public init(for forTypes: any PersistentModel.Type..., configurations: any DataStoreConfiguration...) throws {
        try self.init(for: Schema(forTypes), configurations: configurations)
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public init(for givenSchema: Schema, configurations: [any DataStoreConfiguration]) throws {
        self.schema = givenSchema
        self.migrationPlan = nil
        var mc: Set<ModelConfiguration> = []
        for c in configurations { if let m = c as? ModelConfiguration { mc.insert(m) } }
        self._configs = mc
        func abrir<C: DataStoreConfiguration>(_ c: C) throws -> (String, any DataStore, Set<String>?) {
            try c.validate()
            var cc = c
            if cc.schema == nil { cc.schema = givenSchema }
            let loja = try C.Store(cc, migrationPlan: nil)
            return (c.name, loja, c.schema.map { Set($0.entities.map { $0.name }) })
        }
        for c in configurations { _lojas.append(try abrir(c)) }
        if _lojas.isEmpty {
            let c = ModelConfiguration(schema: givenSchema)
            _configs = [c]
            _lojas.append((c.name, try DefaultStore(_configuracao: c, esquema: givenSchema), nil))
        }
    }

    @available(macOS, introduced: 14.0, deprecated: 100000.0, renamed: "erase")
    public func deleteAllData() {
        try? erase()
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public func erase() throws {
        for l in _lojas { try l.loja.erase() }
    }

    /// o armazenamento de uma entidade: o da configuração que tem a entidade, ou o primeiro
    internal func _loja(_ entidade: String) -> (any DataStore)? {
        _lojas.first { $0.entidades?.contains(entidade) ?? false }?.loja ?? _lojas.first { $0.entidades == nil }?.loja ?? _lojas.first?.loja
    }

    internal func _tipo(_ entidade: String) -> (any PersistentModel.Type)? { schema._tipo(entidade) }

    /// avisa os HistoryObserver de uma transação salva
    internal func _transacaoSalva(entidades: Set<String>, autor: String?) {
        _historicos.removeAll { $0.valor == nil }
        for h in _historicos { (h.valor as? any _SDReceptorHistorico)?._receber(entidades: entidades, autor: autor) }
    }
}

internal protocol _SDReceptorHistorico: AnyObject {
    func _receber(entidades: Set<String>, autor: String?)
}

internal final class _SDFraco<T: AnyObject> {
    weak var valor: T?
    init(_ v: T) { valor = v }
}

// MARK: - ModelContext

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public class ModelContext: Equatable, SendableMetatype {
    internal let _container: ModelContainer
    internal var _registrados: [PersistentIdentifier: any PersistentModel] = [:]
    internal var _inseridos: [ObjectIdentifier: any PersistentModel] = [:]
    internal var _ordemInseridos: [ObjectIdentifier] = []
    internal var _alterados: [ObjectIdentifier: any PersistentModel] = [:]
    internal var _apagados: [ObjectIdentifier: any PersistentModel] = [:]
    internal var _apagadosProcessados: Set<ObjectIdentifier> = []
    internal var _negados = false
    internal var _salvarAgendado = false
    internal var _observadores: [_SDFraco<AnyObject>] = []
    internal var _undo: NSUndoManager?

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public var editingState: EditingState

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public var author: String? {
        get { editingState.author }
        set { editingState.author = newValue }
    }

    /// o gerenciador de desfazer do app; o contexto do mOS guarda a referência (o registro das ações de desfazer
    /// pede o NSUndoManager completo, que o Foundation do mOS ainda não tem)
    public var undoManager: NSUndoManager? {
        get { _undo }
        set { _undo = newValue }
    }

    public var insertedModelsArray: [any PersistentModel] { _ordemInseridos.compactMap { _inseridos[$0] } }
    public var changedModelsArray: [any PersistentModel] { Array(_alterados.values) }
    public var deletedModelsArray: [any PersistentModel] { Array(_apagados.values) }

    public var container: ModelContainer { _container }

    public var autosaveEnabled: Bool = false

    public init(_ container: ModelContainer) {
        _container = container
        editingState = EditingState()
        for l in container._lojas { l.loja.initializeState(for: editingState) }
    }

    deinit {
        for l in _container._lojas { l.loja.invalidateState(for: editingState) }
    }

    public static func == (lhs: ModelContext, rhs: ModelContext) -> Bool { lhs === rhs }

    public var hasChanges: Bool { !_inseridos.isEmpty || !_alterados.isEmpty || !_apagados.isEmpty }

    // MARK: registro

    internal func _registrar(_ m: any PersistentModel) {
        guard let n = _sdNucleo(m) else { return }
        n.contexto = self
        n.modelo = m
        _registrados[n.identificador] = m
    }

    /// um modelo pelo identificador: o registrado ou o lido do armazenamento
    internal func _modelo(_ id: PersistentIdentifier) -> (any PersistentModel)? {
        if let m = _registrados[id] { return m }
        guard let tipo = _container._tipo(id.entityName), let loja = _container._loja(id.entityName) else { return nil }
        func ler<S: DataStore>(_ s: S) -> (any PersistentModel)? {
            guard let snap = (try? s.cachedSnapshots(for: [id], editingState: editingState))?[id] ?? (s as? DefaultStore)?._snapshot(id) as? S.Snapshot else { return nil }
            return _materializar(tipo, snap)
        }
        return ler(loja)
    }

    /// um modelo novo a partir de um snapshot do armazenamento
    internal func _materializar<S: DataStoreSnapshot>(_ tipo: any PersistentModel.Type, _ snap: S) -> any PersistentModel {
        if let m = _registrados[snap.persistentIdentifier] { return m }
        func criar<M: PersistentModel>(_ t: M.Type) -> any PersistentModel {
            let d = _SDDados<M>(for: M.self)
            d._nucleo.identificador = snap.persistentIdentifier
            d._nucleo.contexto = self
            if let ds = snap as? DefaultSnapshot {
                d._nucleo.guardados = ds._valores
            } else if let v = _sdValoresDeSnapshot(snap, d._nucleo.esquema) {
                d._nucleo.guardados = v
            }
            let m = M(backingData: d)
            d._nucleo.modelo = m
            return m
        }
        let m = criar(tipo)
        _registrar(m)
        return m
    }

    public func model(for persistentModelID: PersistentIdentifier) -> any PersistentModel {
        if let m = _modelo(persistentModelID) { return m }
        // um identificador que o armazenamento não tem: o modelo sem valores (como a falta do macOS)
        guard let tipo = _container._tipo(persistentModelID.entityName) else {
            fatalError("SwiftData: a entidade \(persistentModelID.entityName) não está no esquema do contêiner")
        }
        let m = _materializar(tipo, DefaultSnapshot(_id: persistentModelID, _valores: [:]))
        _sdNucleo(m)?.apagado = true
        return m
    }

    public func registeredModel<T>(for persistentModelID: PersistentIdentifier) -> T? where T: PersistentModel {
        _registrados[persistentModelID] as? T
    }

    // MARK: inserir, alterar, apagar

    public func insert<T>(_ model: T) where T: PersistentModel {
        guard let n = _sdNucleo(model) else { return }
        n.modelo = model
        if n.contexto === self, _registrados[n.identificador] != nil, _apagados[ObjectIdentifier(model)] == nil { return }
        let k = ObjectIdentifier(model)
        if _apagados.removeValue(forKey: k) != nil {
            _apagadosProcessados.remove(k)
            n.apagado = false
            return
        }
        n.contexto = self
        _registrados[n.identificador] = model
        if n.identificador.id._temporario {
            if _inseridos[k] == nil { _ordemInseridos.append(k) }
            _inseridos[k] = model
        }
        // o grafo: os modelos já ligados a este entram junto
        for v in n.vivos.values {
            if let o = v as? any PersistentModel { _inserirRelacionado(o) }
            if let l = v as? [any PersistentModel] { for o in l { _inserirRelacionado(o) } }
        }
        _agendarSalvar()
        _avisar()
    }

    internal func _inserirRelacionado(_ m: any PersistentModel) {
        guard let n = _sdNucleo(m), n.contexto !== self else { return }
        func abrir<M: PersistentModel>(_ x: M) { insert(x) }
        abrir(m)
    }

    internal func _alterado(_ n: _SDNucleo) {
        guard let m = n.modelo as? any PersistentModel else { return }
        let k = ObjectIdentifier(m)
        if _inseridos[k] == nil, _apagados[k] == nil { _alterados[k] = m }
        _agendarSalvar()
    }

    public func delete<T>(_ model: T) where T: PersistentModel {
        let k = ObjectIdentifier(model)
        if _inseridos.removeValue(forKey: k) != nil {
            // um modelo que nunca foi salvo só sai do contexto
            _ordemInseridos.removeAll { $0 == k }
            if let n = _sdNucleo(model) {
                _registrados[n.identificador] = nil
                n.apagado = true
                n.contexto = nil
            }
            _avisar()
            return
        }
        _alterados[k] = nil
        _apagados[k] = model
        _sdNucleo(model)?.apagado = true
        _agendarSalvar()
        _avisar()
    }

    @available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
    public func delete<T>(model: T.Type, where predicate: Predicate<T>? = nil, includeSubclasses: Bool = true) throws where T: PersistentModel {
        let entidade = Schema._nomeEntidade(T.self)
        if predicate == nil, let loja = _container._loja(entidade) as? any DataStoreBatching {
            func apagar<S: DataStoreBatching>(_ s: S) throws {
                try s.delete(DataStoreBatchDeleteRequest<T>(editingState: editingState, predicate: nil, includeSubclasses: includeSubclasses))
            }
            do {
                try apagar(loja)
                for (id, m) in _registrados where m is T {
                    _registrados[id] = nil
                    _sdNucleo(m)?.apagado = true
                }
                _inseridos = _inseridos.filter { !($0.value is T) }
                _ordemInseridos.removeAll { _inseridos[$0] == nil }
                _alterados = _alterados.filter { !($0.value is T) }
                _avisar()
                return
            } catch DataStoreError.preferInMemoryFilter {
                // o armazenamento prefere que o contexto avalie: cai no caminho abaixo
            }
        }
        var d = FetchDescriptor<T>(predicate: predicate)
        d.includePendingChanges = true
        for m in try fetch(d) {
            if !includeSubclasses && type(of: m) != T.self { continue }
            delete(m)
        }
        try save()
    }

    /// as regras de remoção dos relacionamentos dos modelos apagados
    public func processPendingChanges() {
        var fila = _apagados.filter { !_apagadosProcessados.contains($0.key) }.map { $0.value }
        while let m = fila.popLast() {
            let k = ObjectIdentifier(m)
            if _apagadosProcessados.contains(k) { continue }
            _apagadosProcessados.insert(k)
            guard let n = _sdNucleo(m) else { continue }
            for r in n.esquema.relationships {
                let alvos: [any PersistentModel]
                if r.isToOneRelationship {
                    alvos = n.vivoOuGuardadoModelo(r.name).map { [$0] } ?? []
                } else {
                    alvos = n.lerModelos(r.name)
                }
                guard !alvos.isEmpty else { continue }
                switch r.deleteRule {
                case .cascade:
                    for a in alvos where _apagados[ObjectIdentifier(a)] == nil {
                        func abrir<M: PersistentModel>(_ x: M) { delete(x) }
                        abrir(a)
                        fila.append(a)
                    }
                case .nullify:
                    guard let inv = r.inverseName else { continue }
                    for a in alvos {
                        guard let na = _sdNucleo(a), let ri = na.esquema.relationshipsByName[inv] else { continue }
                        if ri.isToOneRelationship {
                            na.vivos[inv] = Optional<any PersistentModel>.none as Any
                        } else {
                            var l = na.lerModelos(inv)
                            l.removeAll { $0 === m }
                            na.vivos[inv] = l
                        }
                        na.marcar(inv)
                    }
                case .deny:
                    _negados = true
                case .noAction:
                    continue
                }
            }
        }
    }

    public func rollback() {
        for m in _inseridos.values {
            if let n = _sdNucleo(m) {
                _registrados[n.identificador] = nil
                n.contexto = nil
            }
        }
        _inseridos = [:]
        _ordemInseridos = []
        for m in Array(_alterados.values) + Array(_apagados.values) {
            guard let n = _sdNucleo(m) else { continue }
            n.vivos = [:]
            n.alterados = []
            n.apagado = false
        }
        _alterados = [:]
        _apagados = [:]
        _apagadosProcessados = []
        _negados = false
        _avisar()
    }

    public func transaction(block: () throws -> Void) throws {
        try block()
        try save()
    }

    // MARK: salvar

    public static let willSave = Notification.Name("ModelContextWillSave")
    public static let didSave = Notification.Name("ModelContextDidSave")

    public enum NotificationKey: String {
        case queryGeneration
        case invalidatedAllIdentifiers
        case insertedIdentifiers
        case updatedIdentifiers
        case deletedIdentifiers
        @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
        case historyTokens
    }

    internal func _agendarSalvar() {
        guard autosaveEnabled, !_salvarAgendado else { return }
        _salvarAgendado = true
        DispatchQueue.main.async { [weak self] in
            guard let self else { return }
            self._salvarAgendado = false
            if self.hasChanges { try? self.save() }
        }
    }

    internal func _dados(_ n: _SDNucleo) -> any BackingData {
        func abrir<M: PersistentModel>(_ t: M.Type) -> any BackingData { _SDDados<M>(nucleo: n) }
        return abrir(n.tipo)
    }

    public func save() throws {
        processPendingChanges()
        if _negados {
            _negados = false
            throw SwiftDataError.modelValidationFailure
        }
        guard hasChanges else { return }
        NotificationCenter.default.postNotificationName(ModelContext.willSave, object: self, userInfo: nil)
        var inseridosIds: [PersistentIdentifier] = []
        var alteradosIds: [PersistentIdentifier] = []
        var apagadosIds: [PersistentIdentifier] = []
        var entidadesTocadas: Set<String> = []

        // por armazenamento
        var grupos: [ObjectIdentifier: (loja: any DataStore, ins: [_SDNucleo], alt: [_SDNucleo], apa: [_SDNucleo])] = [:]
        func grupo(_ n: _SDNucleo) -> ObjectIdentifier? {
            guard let l = _container._loja(n.entidade) else { return nil }
            let k = ObjectIdentifier(l)
            if grupos[k] == nil { grupos[k] = (l, [], [], []) }
            return k
        }
        for k in _ordemInseridos {
            guard let m = _inseridos[k], let n = _sdNucleo(m), let g = grupo(n) else { continue }
            grupos[g]!.ins.append(n)
        }
        for m in _alterados.values {
            guard let n = _sdNucleo(m), let g = grupo(n) else { continue }
            grupos[g]!.alt.append(n)
        }
        for m in _apagados.values {
            guard let n = _sdNucleo(m), let g = grupo(n) else { continue }
            grupos[g]!.apa.append(n)
        }

        for (_, g) in grupos {
            var ins = g.ins, alt = g.alt
            // atributo único: a inserção de um valor que já existe atualiza o registro existente
            if let ds = g.loja as? DefaultStore {
                var fica: [_SDNucleo] = []
                for n in ins {
                    if let existente = ds._registroUnico(n) {
                        if let velho = _registrados[existente], velho !== n.modelo {
                            _sdNucleo(velho)?.apagado = true
                        }
                        _registrados[n.identificador] = nil
                        n.identificador = existente
                        if let m = n.modelo as? any PersistentModel { _registrados[existente] = m }
                        alt.append(n)
                    } else {
                        fica.append(n)
                    }
                }
                ins = fica
            }
            func salvar<S: DataStore>(_ s: S) throws {
                var rel: [PersistentIdentifier: any BackingData] = [:]
                let pedido = DataStoreSaveChangesRequest<S.Snapshot>(
                    inserted: ins.map { S.Snapshot(from: _dados($0), relatedBackingDatas: &rel) },
                    updated: alt.map { S.Snapshot(from: _dados($0), relatedBackingDatas: &rel) },
                    deleted: g.apa.map { S.Snapshot(from: _dados($0), relatedBackingDatas: &rel) },
                    editingState: editingState)
                let r = try s.save(pedido)
                // os temporários viram os identificadores do armazenamento
                for n in ins {
                    let antigo = n.identificador
                    if let novo = r.remappedIdentifiers[antigo] {
                        _registrados[antigo] = nil
                        n.identificador = novo
                        if let m = n.modelo as? any PersistentModel { _registrados[novo] = m }
                    }
                    inseridosIds.append(n.identificador)
                }
                for n in ins + alt {
                    if let snap = r.snapshotsToReregister[n.identificador] as? DefaultSnapshot {
                        n.guardados = snap._valores
                    } else {
                        n.guardados = n.valoresParaGuardar()
                    }
                    n.alterados = []
                    entidadesTocadas.insert(n.entidade)
                }
                alteradosIds += alt.map { $0.identificador }
                for n in g.apa {
                    _registrados[n.identificador] = nil
                    apagadosIds.append(n.identificador)
                    entidadesTocadas.insert(n.entidade)
                    n.contexto = nil
                }
            }
            try salvar(g.loja)
        }
        _inseridos = [:]
        _ordemInseridos = []
        _alterados = [:]
        _apagados = [:]
        _apagadosProcessados = []
        let info: NSDictionary = [
            NotificationKey.insertedIdentifiers.rawValue: inseridosIds,
            NotificationKey.updatedIdentifiers.rawValue: alteradosIds,
            NotificationKey.deletedIdentifiers.rawValue: apagadosIds,
        ]
        NotificationCenter.default.postNotificationName(ModelContext.didSave, object: self, userInfo: info)
        _container._transacaoSalva(entidades: entidadesTocadas, autor: editingState.author)
        _avisar()
    }

    // MARK: buscar

    internal func _buscarModelos<T: PersistentModel>(_ descriptor: FetchDescriptor<T>) throws -> [T] {
        let entidade = Schema._nomeEntidade(T.self)
        var out: [T] = []
        var vistos: Set<ObjectIdentifier> = []
        if let loja = _container._loja(entidade) {
            func buscar<S: DataStore>(_ s: S) throws {
                var d = descriptor
                let r: DataStoreFetchResult<T, S.Snapshot>
                do {
                    r = try s.fetch(DataStoreFetchRequest(editingState: editingState, descriptor: d))
                } catch DataStoreError.preferInMemoryFilter, DataStoreError.preferInMemorySort {
                    d.predicate = nil
                    d.sortBy = []
                    d.fetchLimit = nil
                    d.fetchOffset = nil
                    r = try s.fetch(DataStoreFetchRequest(editingState: editingState, descriptor: d))
                }
                for snap in r.fetchedSnapshots {
                    let tipo = _container._tipo(snap.persistentIdentifier.entityName) ?? T.self
                    guard let m = _materializar(tipo, snap) as? T else { continue }
                    let k = ObjectIdentifier(m)
                    if _apagados[k] != nil || vistos.contains(k) { continue }
                    vistos.insert(k)
                    out.append(m)
                }
            }
            try buscar(loja)
        }
        if descriptor.includePendingChanges {
            for k in _ordemInseridos {
                guard let m = _inseridos[k] as? T, !vistos.contains(k) else { continue }
                vistos.insert(k)
                out.append(m)
            }
        }
        if let p = descriptor.predicate {
            out = try out.filter { try p.evaluate($0) }
        }
        if !descriptor.sortBy.isEmpty {
            let ordem = descriptor.sortBy
            out.sort { a, b in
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
        if let o = descriptor.fetchOffset, o > 0 { out = Array(out.dropFirst(o)) }
        if let l = descriptor.fetchLimit, l >= 0, out.count > l { out = Array(out.prefix(l)) }
        return out
    }

    public func fetch<T>(_ descriptor: FetchDescriptor<T>) throws -> [T] where T: PersistentModel {
        try _buscarModelos(descriptor)
    }

    public func fetchCount<T>(_ descriptor: FetchDescriptor<T>) throws -> Int where T: PersistentModel {
        try _buscarModelos(descriptor).count
    }

    public func fetch<T>(_ descriptor: FetchDescriptor<T>, batchSize: Int) throws -> FetchResultsCollection<T> where T: PersistentModel {
        if descriptor.includePendingChanges && hasChanges { throw SwiftDataError.includePendingChangesWithBatchSize }
        let itens = try _buscarModelos(descriptor)
        return FetchResultsCollection(_lote: _SDLote(total: itens.count, tamanho: batchSize) { r in Array(itens[r]) })
    }

    public func fetchIdentifiers<T>(_ descriptor: FetchDescriptor<T>) throws -> [PersistentIdentifier] where T: PersistentModel {
        if descriptor.includePendingChanges && !descriptor.sortBy.isEmpty && !_inseridos.isEmpty {
            throw SwiftDataError.sortingPendingChangesWithIdentifiers
        }
        return try _buscarModelos(descriptor).map { $0.persistentModelID }
    }

    public func fetchIdentifiers<T>(_ descriptor: FetchDescriptor<T>, batchSize: Int) throws -> FetchResultsCollection<PersistentIdentifier> where T: PersistentModel {
        let ids = try fetchIdentifiers(descriptor)
        return FetchResultsCollection(_lote: _SDLote(total: ids.count, tamanho: batchSize) { r in Array(ids[r]) })
    }

    public func enumerate<T>(_ fetch: FetchDescriptor<T>, batchSize: Int = 5000, allowEscapingMutations: Bool = false, block: (_ model: T) throws -> Void) throws where T: PersistentModel {
        let itens = try _buscarModelos(fetch)
        var i = 0
        while i < itens.count {
            let fim = min(i + max(batchSize, 1), itens.count)
            for m in itens[i..<fim] { try block(m) }
            // sem mutações que escapam, cada lote é salvo antes do próximo (o macOS solta o lote da memória)
            if !allowEscapingMutations && hasChanges { try save() }
            i = fim
        }
    }

    // MARK: histórico

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public func fetchHistory<T>(_ descriptor: HistoryDescriptor<T>) throws -> [T] where T: HistoryTransaction {
        var out: [T] = []
        for l in _container._lojas {
            guard let h = l.loja as? any HistoryProviding else { continue }
            func abrir<H: HistoryProviding>(_ x: H) throws -> [T] {
                guard let d = descriptor as? HistoryDescriptor<H.HistoryType> else { throw SwiftDataError.invalidTransactionFetchRequest }
                return try x.fetchHistory(d).compactMap { $0 as? T }
            }
            out += try abrir(h)
        }
        return out
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public func deleteHistory<T>(_ descriptor: HistoryDescriptor<T>) throws where T: HistoryTransaction {
        for l in _container._lojas {
            guard let h = l.loja as? any HistoryProviding else { continue }
            func abrir<H: HistoryProviding>(_ x: H) throws {
                guard let d = descriptor as? HistoryDescriptor<H.HistoryType> else { throw SwiftDataError.invalidTransactionFetchRequest }
                try x.deleteHistory(d)
            }
            try abrir(h)
        }
    }

    // MARK: observadores

    internal func _observar(_ o: AnyObject) {
        _observadores.removeAll { $0.valor == nil }
        _observadores.append(_SDFraco(o))
    }

    internal func _avisar() {
        _observadores.removeAll { $0.valor == nil }
        for o in _observadores { (o.valor as? any _SDObservador)?._atualizar() }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelContext: @unchecked Sendable {}

internal protocol _SDObservador: AnyObject { func _atualizar() }

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension DefaultStore {
    /// o registro que já tem os mesmos valores únicos de um modelo inserido
    internal func _registroUnico(_ n: _SDNucleo) -> PersistentIdentifier? {
        let e = n.esquema
        var grupos: [[String]] = e.uniquenessConstraints
        for a in e.attributes where a.isUnique { grupos.append([a.name]) }
        guard !grupos.isEmpty else { return nil }
        let valores = n.valoresParaGuardar()
        return _fila.sync {
            for (id, s) in _registros[n.entidade] ?? [:] where id != n.identificador {
                for g in grupos where !g.isEmpty {
                    if g.allSatisfy({ valores[$0] != nil && s._valores[$0] == valores[$0] }) { return id }
                }
            }
            return nil
        }
    }
}

// MARK: - atores de modelo

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol ModelActor: Actor {
    nonisolated var modelContainer: ModelContainer { get }
    nonisolated var modelExecutor: any ModelExecutor { get }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol ModelExecutor: Executor {
    var modelContext: ModelContext { get }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol SerialModelExecutor: ModelExecutor, SerialExecutor {}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelActor {
    nonisolated public var unownedExecutor: UnownedSerialExecutor {
        guard let s = modelExecutor as? any SerialModelExecutor else {
            fatalError("SwiftData: o modelExecutor de um ModelActor precisa ser serial")
        }
        return s.asUnownedSerialExecutor()
    }

    public var modelContext: ModelContext { modelExecutor.modelContext }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public class DefaultSerialModelExecutor: @unchecked Sendable, SerialModelExecutor {
    final public let modelContext: ModelContext
    internal let _fila = DispatchQueue(label: "mos.swiftdata.executor")

    public init(modelContext: ModelContext) {
        self.modelContext = modelContext
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension DefaultSerialModelExecutor: SerialExecutor {
    public func enqueue(_ job: __owned ExecutorJob) {
        let tarefa = UnownedJob(job)
        let executor = asUnownedSerialExecutor()
        _fila.async { tarefa.runSynchronously(on: executor) }
    }

    public func asUnownedSerialExecutor() -> UnownedSerialExecutor {
        UnownedSerialExecutor(ordinary: self)
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension ModelActor {
    public subscript<T>(id: PersistentIdentifier, as as: T.Type) -> T? where T: PersistentModel {
        let c = modelContext
        if let m: T = c.registeredModel(for: id) { return m }
        return c._modelo(id) as? T
    }
}

// MARK: - resultados em seções

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
public struct ResultsSection<Element, SectionTitle>: Identifiable, RandomAccessCollection where Element: PersistentModel, SectionTitle: Hashable {
    public let title: SectionTitle
    internal let _itens: [Element]

    public var id: SectionTitle { title }
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public subscript(position: Int) -> Element { _itens[position] }

    public typealias ID = SectionTitle
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<ResultsSection<Element, SectionTitle>>
    public typealias SubSequence = Slice<ResultsSection<Element, SectionTitle>>
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
public struct SectionedResults<Element, SectionTitle>: RandomAccessCollection where Element: PersistentModel, SectionTitle: Hashable {
    internal let _secoes: [ResultsSection<Element, SectionTitle>]

    public var startIndex: Int { 0 }
    public var endIndex: Int { _secoes.count }
    public subscript(position: Int) -> ResultsSection<Element, SectionTitle> { _secoes[position] }

    public subscript(sectionTitle title: SectionTitle) -> ResultsSection<Element, SectionTitle>? {
        _secoes.first { $0.title == title }
    }

    public func contains(sectionTitle title: SectionTitle) -> Bool { _secoes.contains { $0.title == title } }

    public func index(ofSectionTitled title: SectionTitle) -> Int? { _secoes.firstIndex { $0.title == title } }

    public var sectionTitles: [SectionTitle] { _secoes.map { $0.title } }

    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<SectionedResults<Element, SectionTitle>>
    public typealias SubSequence = Slice<SectionedResults<Element, SectionTitle>>
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension ResultsSection: Equatable {
    public static func == (lhs: ResultsSection<Element, SectionTitle>, rhs: ResultsSection<Element, SectionTitle>) -> Bool {
        lhs.title == rhs.title && lhs._itens.count == rhs._itens.count && zip(lhs._itens, rhs._itens).allSatisfy { $0 === $1 }
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension SectionedResults: Equatable {
    public static func == (lhs: SectionedResults<Element, SectionTitle>, rhs: SectionedResults<Element, SectionTitle>) -> Bool {
        lhs._secoes == rhs._secoes
    }
}

// MARK: - ResultsObserver

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
final public class ResultsObserver<Element, SectionTitle>: _SDObservador where Element: PersistentModel, SectionTitle: Hashable {
    internal let _registro = ObservationRegistrar()
    internal var _descritor: FetchDescriptor<Element>
    internal var _resultados: FetchResultsCollection<Element>
    internal var _secoes: SectionedResults<Element, SectionTitle>?
    internal let _titulo: ((Element) -> SectionTitle)?
    internal let _caminhoSecao: PartialKeyPath<Element>?
    final public let modelContext: ModelContext

    internal init(descritor: FetchDescriptor<Element>, contexto: ModelContext, titulo: ((Element) -> SectionTitle)?, caminho: PartialKeyPath<Element>?) throws {
        _descritor = descritor
        modelContext = contexto
        _titulo = titulo
        _caminhoSecao = caminho
        _resultados = FetchResultsCollection(_lote: _SDLote([]))
        try _buscar()
        contexto._observar(self)
    }

    private func _buscar() throws {
        var d = _descritor
        // com seções, os itens vêm agrupados na ordem em que cada título aparece
        let itens = try modelContext._buscarModelos(d)
        _registro.withMutation(of: self, keyPath: \.results) { _resultados = FetchResultsCollection(_lote: _SDLote(itens)) }
        if let t = _titulo {
            var ordem: [SectionTitle] = []
            var grupos: [SectionTitle: [Element]] = [:]
            for m in itens {
                let k = t(m)
                if grupos[k] == nil { ordem.append(k) }
                grupos[k, default: []].append(m)
            }
            let s = SectionedResults(_secoes: ordem.map { ResultsSection(title: $0, _itens: grupos[$0] ?? []) })
            _registro.withMutation(of: self, keyPath: \.sections) { _secoes = s }
        }
        d.fetchLimit = nil
    }

    func _atualizar() { try? _buscar() }

    final public var fetchDescriptor: FetchDescriptor<Element> {
        _registro.access(self, keyPath: \.fetchDescriptor)
        return _descritor
    }

    final public var filterBy: Predicate<Element>? {
        get { _descritor.predicate }
        set {
            _registro.withMutation(of: self, keyPath: \.fetchDescriptor) { _descritor.predicate = newValue }
            try? _buscar()
        }
    }

    final public var sortBy: [SortDescriptor<Element>] {
        get { _descritor.sortBy }
        set {
            _registro.withMutation(of: self, keyPath: \.fetchDescriptor) { _descritor.sortBy = newValue }
            try? _buscar()
        }
    }

    final public var results: FetchResultsCollection<Element> {
        get {
            _registro.access(self, keyPath: \.results)
            return _resultados
        }
        set {
            _registro.withMutation(of: self, keyPath: \.results) { _resultados = newValue }
        }
        _modify {
            _registro.access(self, keyPath: \.results)
            _registro.willSet(self, keyPath: \.results)
            defer { _registro.didSet(self, keyPath: \.results) }
            yield &_resultados
        }
    }

    final public var sections: SectionedResults<Element, SectionTitle>? {
        get {
            _registro.access(self, keyPath: \.sections)
            return _secoes
        }
        set {
            _registro.withMutation(of: self, keyPath: \.sections) { _secoes = newValue }
        }
        _modify {
            _registro.access(self, keyPath: \.sections)
            _registro.willSet(self, keyPath: \.sections)
            defer { _registro.didSet(self, keyPath: \.sections) }
            yield &_secoes
        }
    }

    final public var sectionBy: PartialKeyPath<Element>? { _caminhoSecao }

    /// seção e item quando há seções; só o item (índice 0 ou 1 posição) quando não há
    final public func element(at indexPath: IndexPath) -> Element? {
        if let s = sections, indexPath.count >= 2 {
            guard indexPath[0] < s.count, indexPath[1] < s[indexPath[0]].count else { return nil }
            return s[indexPath[0]][indexPath[1]]
        }
        guard let i = indexPath.last, i < results.count else { return nil }
        return results[i]
    }

    final public func indexPath(for element: Element) -> IndexPath? {
        if let s = sections {
            for (si, sec) in s.enumerated() {
                if let ii = sec.firstIndex(where: { $0 === element }) { return IndexPath(indexes: [si, ii]) }
            }
            return nil
        }
        guard let i = results.firstIndex(where: { $0 === element }) else { return nil }
        return IndexPath(indexes: [0, i])
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension ResultsObserver where SectionTitle == Never {
    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: modelContext, titulo: nil, caminho: nil)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: modelContext, titulo: nil, caminho: nil)
    }

    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: ModelContext(modelContainer), titulo: nil, caminho: nil)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: ModelContext(modelContainer), titulo: nil, caminho: nil)
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension ResultsObserver where SectionTitle == String {
    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), sectionBy: KeyPath<Element, String>, modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: modelContext, titulo: { $0[keyPath: sectionBy] }, caminho: sectionBy)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, sectionBy: KeyPath<Element, String>, modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: modelContext, titulo: { $0[keyPath: sectionBy] }, caminho: sectionBy)
    }

    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), sectionBy: KeyPath<Element, String>, modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: ModelContext(modelContainer), titulo: { $0[keyPath: sectionBy] }, caminho: sectionBy)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, sectionBy: KeyPath<Element, String>, modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: ModelContext(modelContainer), titulo: { $0[keyPath: sectionBy] }, caminho: sectionBy)
    }

    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), sectionBy: KeyPath<Element, String?>, modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: modelContext, titulo: { $0[keyPath: sectionBy] ?? "" }, caminho: sectionBy)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, sectionBy: KeyPath<Element, String?>, modelContext: ModelContext, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: modelContext, titulo: { $0[keyPath: sectionBy] ?? "" }, caminho: sectionBy)
    }

    convenience public init(fetchDescriptor: FetchDescriptor<Element> = FetchDescriptor<Element>(), sectionBy: KeyPath<Element, String?>, modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: fetchDescriptor, contexto: ModelContext(modelContainer), titulo: { $0[keyPath: sectionBy] ?? "" }, caminho: sectionBy)
    }

    convenience public init(filterBy: Predicate<Element>? = nil, sortBy: [SortDescriptor<Element>]? = nil, sectionBy: KeyPath<Element, String?>, modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        try self.init(descritor: FetchDescriptor(predicate: filterBy, sortBy: sortBy ?? []), contexto: ModelContext(modelContainer), titulo: { $0[keyPath: sectionBy] ?? "" }, caminho: sectionBy)
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension ResultsObserver: CustomDebugStringConvertible {
    final public var debugDescription: String {
        "ResultsObserver<\(Element.self)>(\(results.count) resultados\(sections.map { ", \($0.count) seções" } ?? ""))"
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension ResultsObserver: Observable {}

// MARK: - HistoryObserver

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
final public class HistoryObserver {
    internal let _registro = ObservationRegistrar()
    internal var _contador = 0
    final public let modelContainer: ModelContainer
    final public let observedModels: [any PersistentModel.Type]
    final public let authors: Set<String>

    /// cada transação salva no contêiner que toca um dos modelos observados (e de um dos autores, quando dados)
    final public var eventCounter: Int {
        _registro.access(self, keyPath: \.eventCounter)
        return _contador
    }

    internal init(_tokens: [String: any HistoryToken]?, modelos: [any PersistentModel.Type], autores: Set<String>, contêiner: ModelContainer) {
        modelContainer = contêiner
        observedModels = modelos
        authors = autores
    }

    convenience public init(historyTokens: [String: any HistoryToken]? = nil, observedModels: [any PersistentModel.Type] = [], authors: Set<String> = [], modelContainer: ModelContainer, isolation: isolated (any Actor)? = #isolation) throws {
        self.init(_tokens: historyTokens, modelos: observedModels, autores: authors, contêiner: modelContainer)
        // as transações depois do ficha dado contam desde já
        if let t = historyTokens {
            for (loja, token) in t {
                guard let ds = modelContainer._lojas.first(where: { $0.loja.identifier == loja })?.loja as? DefaultStore,
                      let tv = (token as? DefaultHistoryToken)?._valor[loja] else { continue }
                let novas = ds._transacoes().filter { $0.transactionIdentifier > tv }
                for n in novas {
                    let entidades = Set(n.changes.map { $0.changedPersistentIdentifier.entityName })
                    _receber(entidades: entidades, autor: n.author)
                }
            }
        }
        modelContainer._historicos.append(_SDFraco<AnyObject>(self))
    }

    internal func _receber(entidades: Set<String>, autor: String?) {
        if !observedModels.isEmpty {
            let nomes = Set(observedModels.map { Schema._nomeEntidade($0) })
            guard !nomes.isDisjoint(with: entidades) else { return }
        }
        if !authors.isEmpty {
            guard let a = autor, authors.contains(a) else { return }
        }
        _registro.withMutation(of: self, keyPath: \.eventCounter) { _contador += 1 }
    }
}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension HistoryObserver: @unchecked Sendable {}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension HistoryObserver: _SDReceptorHistorico {}

@available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
extension HistoryObserver: Observable {}
