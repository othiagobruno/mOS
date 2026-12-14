// mOS — SwiftData.framework: PersistentModel, BackingData, PersistentIdentifier e o núcleo que guarda os valores
// de cada modelo.
//
// A macro @Model troca cada propriedade guardada por um get/set que chama getValue(forKey:)/setValue(forKey:to:) no
// modelo; aqui eles vão para o _SDNucleo do modelo, que guarda o valor vivo, o JSON lido do armazenamento e os
// relacionamentos (por identificador, resolvidos pelo contexto quando o app lê). O inverso de um relacionamento é
// mantido nos dois lados, como no macOS: o declarado em @Relationship(inverse:) ou o único possível no destino.
public import Foundation

// MARK: - PersistentIdentifier

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public struct PersistentIdentifier: Hashable, Identifiable, Equatable, Comparable, Codable, Sendable {
    public let id: PersistentIdentifier.ID

    public var entityName: String { id._entidade }
    public var storeIdentifier: String? { id._loja }
    @available(macOS 27, iOS 27, tvOS 27, watchOS 27, *)
    public var isTemporary: Bool { id._temporario }

    internal init(loja: String?, entidade: String, chave: String, temporario: Bool) {
        id = ID(_loja: loja, _entidade: entidade, _chave: chave, _temporario: temporario)
    }

    internal static func _temporario(_ entidade: String) -> PersistentIdentifier {
        PersistentIdentifier(loja: nil, entidade: entidade, chave: "t" + UUID().uuidString, temporario: true)
    }

    private enum _Chaves: String, CodingKey { case store, entity, key, temporary }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        id = ID(_loja: try c.decodeIfPresent(String.self, forKey: .store),
                _entidade: try c.decode(String.self, forKey: .entity),
                _chave: try c.decode(String.self, forKey: .key),
                _temporario: try c.decodeIfPresent(Bool.self, forKey: .temporary) ?? false)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encodeIfPresent(id._loja, forKey: .store)
        try c.encode(id._entidade, forKey: .entity)
        try c.encode(id._chave, forKey: .key)
        if id._temporario { try c.encode(true, forKey: .temporary) }
    }

    public static func == (lhs: PersistentIdentifier, rhs: PersistentIdentifier) -> Bool { lhs.id == rhs.id }

    /// pela entidade e depois pela chave (numérica quando as duas são números)
    public static func < (lhs: PersistentIdentifier, rhs: PersistentIdentifier) -> Bool {
        if lhs.id._entidade != rhs.id._entidade { return lhs.id._entidade < rhs.id._entidade }
        if let a = Int64(lhs.id._chave), let b = Int64(rhs.id._chave) { return a < b }
        return lhs.id._chave < rhs.id._chave
    }

    public func hash(into hasher: inout Hasher) { hasher.combine(id) }

    public struct ID: Hashable, Equatable, Sendable {
        internal let _loja: String?
        internal let _entidade: String
        internal let _chave: String
        internal let _temporario: Bool

        public func hash(into hasher: inout Hasher) {
            hasher.combine(_loja)
            hasher.combine(_entidade)
            hasher.combine(_chave)
        }

        public static func == (lhs: PersistentIdentifier.ID, rhs: PersistentIdentifier.ID) -> Bool {
            lhs._loja == rhs._loja && lhs._entidade == rhs._entidade && lhs._chave == rhs._chave
        }
    }

    /// O identificador de um registro de um armazenamento próprio (DataStore), pela chave primária dele.
    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static func identifier<T>(for storeIdentifier: String, entityName: String, primaryKey: T) throws -> PersistentIdentifier where T: Comparable, T: CustomStringConvertible, T: Decodable, T: Encodable, T: Hashable {
        PersistentIdentifier(loja: storeIdentifier, entidade: entityName, chave: primaryKey.description, temporario: false)
    }
}

// MARK: - RelationshipCollection

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol RelationshipCollection {
    associatedtype PersistentElement: PersistentModel
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Array: RelationshipCollection where Element: PersistentModel {
    public typealias PersistentElement = Element
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Optional: RelationshipCollection where Wrapped: Sequence, Wrapped.Element: PersistentModel {
    public typealias PersistentElement = Wrapped.Element
}

/// Uma coleção de relacionamento feita a partir de modelos e de volta.
internal protocol _SDColecaoModelos {
    static func _de(_ m: [any PersistentModel]) -> Self
    var _modelos: [any PersistentModel] { get }
}

extension Array: _SDColecaoModelos where Element: PersistentModel {
    static func _de(_ m: [any PersistentModel]) -> [Element] { m.compactMap { $0 as? Element } }
    var _modelos: [any PersistentModel] { map { $0 } }
}

extension Set: _SDColecaoModelos where Element: PersistentModel {
    static func _de(_ m: [any PersistentModel]) -> Set<Element> { Set(m.compactMap { $0 as? Element }) }
    var _modelos: [any PersistentModel] { map { $0 } }
}

extension Optional: _SDColecaoModelos where Wrapped: _SDColecaoModelos {
    static func _de(_ m: [any PersistentModel]) -> Wrapped? { Wrapped._de(m) }
    var _modelos: [any PersistentModel] { self?._modelos ?? [] }
}

// MARK: - BackingData

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol BackingData<Model> {
    associatedtype Model: PersistentModel
    init(for modelType: Self.Model.Type)
    var persistentModelID: PersistentIdentifier? { get set }
    var metadata: Any { get }
    @_disfavoredOverload func getValue<Value>(forKey: KeyPath<Self.Model, Value>) -> Value where Value: Decodable
    func getValue<Value>(forKey: KeyPath<Self.Model, Value>) -> Value where Value: PersistentModel
    func getValue<Value>(forKey: KeyPath<Self.Model, Value?>) -> Value? where Value: PersistentModel
    func getValue<Value, OtherModel>(forKey: KeyPath<Self.Model, Value>) -> Value where Value: RelationshipCollection, OtherModel == Value.PersistentElement
    func getValue<Value, OtherModel>(forKey: KeyPath<Self.Model, Value>) -> Value where Value: Decodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement
    func getTransformableValue<Value>(forKey: KeyPath<Self.Model, Value>) -> Value
    @_disfavoredOverload func setValue<Value>(forKey: KeyPath<Self.Model, Value>, to newValue: Value) where Value: Encodable
    func setValue<Value>(forKey: KeyPath<Self.Model, Value>, to newValue: Value) where Value: PersistentModel
    func setValue<Value>(forKey: KeyPath<Self.Model, Value?>, to newValue: Value?) where Value: PersistentModel
    func setValue<Value, OtherModel>(forKey: KeyPath<Self.Model, Value>, to newValue: Value) where Value: RelationshipCollection, OtherModel == Value.PersistentElement
    func setValue<Value, OtherModel>(forKey: KeyPath<Self.Model, Value>, to newValue: Value) where Value: Encodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement
    func setTransformableValue<Value>(forKey: KeyPath<Self.Model, Value>, to newValue: Value)
}

@available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
extension BackingData {
    /// O mesmo núcleo visto como a classe atual (uma subclasse @Model): os valores ficam num lugar só.
    public func _generateCurrentClassBackingData<CurrentClass>() -> any BackingData<CurrentClass> where CurrentClass: PersistentModel {
        if let n = (self as? any _SDTemNucleo)?._nucleo { return _SDDados<CurrentClass>(nucleo: n) }
        return _SDDados<CurrentClass>(for: CurrentClass.self)
    }

    /// O mesmo núcleo visto como a classe mãe.
    public func _superClassBackingData<SuperClass>(of givenType: any PersistentModel.Type) -> any BackingData<SuperClass> where SuperClass: PersistentModel {
        if let n = (self as? any _SDTemNucleo)?._nucleo { return _SDDados<SuperClass>(nucleo: n) }
        return _SDDados<SuperClass>(for: SuperClass.self)
    }
}

// MARK: - PersistentModel

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol PersistentModel: AnyObject, Observable, Hashable, Identifiable, SendableMetatype {
    init(backingData: any BackingData<Self>)
    var persistentBackingData: any BackingData<Self> { get set }
    static var schemaMetadata: [Schema.PropertyMetadata] { get }
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
    associatedtype Root: PersistentModel = Self
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension PersistentModel {
    public static func createBackingData<P>() -> some BackingData<P> where P: PersistentModel {
        _SDDados<P>(for: P.self)
    }

    @_disfavoredOverload
    public func getValue<Value>(forKey: KeyPath<Self, Value>) -> Value where Value: Decodable {
        persistentBackingData.getValue(forKey: forKey)
    }

    public func getValue<Value>(forKey: KeyPath<Self, Value>) -> Value where Value: PersistentModel {
        persistentBackingData.getValue(forKey: forKey)
    }

    public func getValue<Value>(forKey: KeyPath<Self, Value?>) -> Value? where Value: PersistentModel {
        persistentBackingData.getValue(forKey: forKey)
    }

    public func getValue<Value, OtherModel>(forKey: KeyPath<Self, Value>) -> Value where Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _sdNucleo(self)?.lerColecao(forKey, Self.self) ?? _sdColecaoVazia(Value.self)
    }

    public func getValue<Value, OtherModel>(forKey: KeyPath<Self, Value>) -> Value where Value: Decodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _sdNucleo(self)?.lerColecao(forKey, Self.self) ?? _sdColecaoVazia(Value.self)
    }

    public func getTransformableValue<Value>(forKey: KeyPath<Self, Value>) -> Value {
        persistentBackingData.getTransformableValue(forKey: forKey)
    }

    @_disfavoredOverload
    public func setValue<Value>(forKey: KeyPath<Self, Value>, to newValue: Value) where Value: Encodable {
        persistentBackingData.setValue(forKey: forKey, to: newValue)
    }

    public func setValue<Value>(forKey: KeyPath<Self, Value>, to newValue: Value) where Value: PersistentModel {
        _sdNucleo(self)?.modelo = self
        persistentBackingData.setValue(forKey: forKey, to: newValue)
    }

    public func setValue<Value>(forKey: KeyPath<Self, Value?>, to newValue: Value?) where Value: PersistentModel {
        _sdNucleo(self)?.modelo = self
        persistentBackingData.setValue(forKey: forKey, to: newValue)
    }

    public func setValue<Value, OtherModel>(forKey: KeyPath<Self, Value>, to newValue: Value) where Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _sdNucleo(self)?.modelo = self
        _sdNucleo(self)?.gravarColecao(forKey, Self.self, newValue)
    }

    public func setValue<Value, OtherModel>(forKey: KeyPath<Self, Value>, to newValue: Value) where Value: Encodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _sdNucleo(self)?.modelo = self
        _sdNucleo(self)?.gravarColecao(forKey, Self.self, newValue)
    }

    public func setTransformableValue<Value>(forKey: KeyPath<Self, Value>, to newValue: Value) {
        persistentBackingData.setTransformableValue(forKey: forKey, to: newValue)
    }

    public var modelContext: ModelContext? { _sdNucleo(self)?.contexto }

    public var persistentModelID: PersistentIdentifier {
        _sdNucleo(self)?.identificador ?? persistentBackingData.persistentModelID ?? PersistentIdentifier._temporario(Schema._nomeEntidade(Self.self))
    }

    public static func == (lhs: Self, rhs: Self) -> Bool { lhs === rhs }

    public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }

    public var id: PersistentIdentifier { persistentModelID }

    public var hasChanges: Bool { _sdNucleo(self)?.temAlteracoes ?? false }

    public var isDeleted: Bool { _sdNucleo(self)?.apagado ?? false }
}

/// O núcleo de um modelo, quando os dados dele são os do SwiftData do mOS.
internal func _sdNucleo(_ m: any PersistentModel) -> _SDNucleo? {
    func abrir<M: PersistentModel>(_ m: M) -> _SDNucleo? { (m.persistentBackingData as? any _SDTemNucleo)?._nucleo }
    return abrir(m)
}

internal func _sdColecaoVazia<V>(_ t: V.Type) -> V {
    if let c = t as? any _SDColecaoModelos.Type, let v = c._de([]) as? V { return v }
    if let n = t as? any ExpressibleByNilLiteral.Type, let v = n.init(nilLiteral: ()) as? V { return v }
    if let a = t as? any ExpressibleByArrayLiteral.Type { return _sdVazioArray(a) as! V }
    fatalError("SwiftData: coleção de relacionamento sem valor")
}

private func _sdVazioArray(_ t: any ExpressibleByArrayLiteral.Type) -> Any {
    func abrir<A: ExpressibleByArrayLiteral>(_ a: A.Type) -> Any { A() }
    return abrir(t)
}

// MARK: - o valor guardado

/// Um valor de propriedade como o armazenamento guarda.
internal enum _SDValor: Codable, Equatable, Sendable {
    case json(Data)
    case ref(PersistentIdentifier?)
    case refs([PersistentIdentifier])

    private enum _Chaves: String, CodingKey { case json, ref, refs }

    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        if let d = try c.decodeIfPresent(Data.self, forKey: .json) { self = .json(d); return }
        if c.contains(.refs) { self = .refs(try c.decode([PersistentIdentifier].self, forKey: .refs)); return }
        self = .ref(try c.decodeIfPresent(PersistentIdentifier.self, forKey: .ref))
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        switch self {
        case let .json(d): try c.encode(d, forKey: .json)
        case let .ref(r): try c.encodeIfPresent(r, forKey: .ref)
        case let .refs(r): try c.encode(r, forKey: .refs)
        }
    }
}

internal func _sdCodificar(_ v: Any) -> Data? {
    guard let e = v as? any Encodable else { return nil }
    return try? JSONEncoder().encode(e)
}

internal func _sdDecodificar<V>(_ t: V.Type, _ d: Data) -> V? {
    guard let dt = t as? any Decodable.Type else { return nil }
    func abrir<D: Decodable>(_ x: D.Type) -> Any? { try? JSONDecoder().decode(D.self, from: d) }
    return abrir(dt) as? V
}

// MARK: - o esquema de cada tipo de modelo

/// A entidade de cada classe de modelo, montada uma vez.
internal final class _SDEntidades: @unchecked Sendable {
    static let compartilhado = _SDEntidades()
    private let fila = DispatchQueue(label: "mos.swiftdata.entidades")
    private var cache: [ObjectIdentifier: Schema.Entity] = [:]

    func entidade(_ t: any PersistentModel.Type) -> Schema.Entity {
        let k = ObjectIdentifier(t)
        if let e = fila.sync(execute: { cache[k] }) { return e }
        let e = Schema.Entity._de(t)
        _SDRegistro.compartilhado.registrarModelo(t)
        fila.sync { cache[k] = e }
        // o inverso que não foi declarado: o único relacionamento do destino que volta para cá
        for r in e.relationships where r.inverseName == nil {
            guard let d = _sdDestino(r.valueType)?.modelo, ObjectIdentifier(d) != k else { continue }
            let ed = entidade(d)
            let candidatos = Array(ed.relationships.filter { $0.destination == e.name && ($0.inverseName == nil || $0.inverseName == r.name) })
            if candidatos.count == 1 {
                r.inverseName = candidatos[0].name
                candidatos[0].inverseName = r.name
            }
        }
        return e
    }
}

// MARK: - o núcleo

internal protocol _SDTemNucleo { var _nucleo: _SDNucleo { get } }

/// Os valores de um modelo: vivos (o que o app gravou ou já leu) e guardados (o que veio do armazenamento).
internal final class _SDNucleo: @unchecked Sendable {
    let entidade: String
    var identificador: PersistentIdentifier
    weak var contexto: ModelContext?
    weak var modelo: AnyObject?
    let tipo: any PersistentModel.Type
    var guardados: [String: _SDValor] = [:]
    var vivos: [String: Any] = [:]
    var alterados: Set<String> = []
    var apagado = false
    /// o que o app ainda não salvou
    var temAlteracoes: Bool { !alterados.isEmpty || identificador.id._temporario }

    init(tipo: any PersistentModel.Type) {
        self.tipo = tipo
        entidade = Schema._nomeEntidade(tipo)
        identificador = PersistentIdentifier._temporario(entidade)
    }

    var esquema: Schema.Entity { _SDEntidades.compartilhado.entidade(tipo) }

    func nome(_ k: AnyKeyPath) -> String? {
        if let n = esquema._nomePorCaminho[k] { return n }
        for m in tipo.schemaMetadata where m._caminho == k { return m._nome }
        return nil
    }

    func padrao(_ nome: String) -> Any? {
        for m in tipo.schemaMetadata where m._nome == nome { return m._padrao }
        return nil
    }

    // MARK: leitura

    func ler<V>(_ k: AnyKeyPath, _ t: V.Type) -> V {
        guard let n = nome(k) else { return _sdSemValor(t, "\(k)") }
        if let v = vivos[n] as? V { return v }
        if vivos.keys.contains(n), let nulo = _sdNulo(t) { return nulo }
        if case let .json(d)? = guardados[n], let v = _sdDecodificar(t, d) {
            vivos[n] = v
            return v
        }
        if let p = padrao(n) as? V { return p }
        return _sdSemValor(t, n)
    }

    func lerModelo(_ k: AnyKeyPath) -> (any PersistentModel)? {
        guard let n = nome(k) else { return nil }
        if let v = vivos[n] { return v as? any PersistentModel }
        if case let .ref(id?)? = guardados[n], let ctx = contexto {
            let m = ctx._modelo(id)
            vivos[n] = m as Any
            return m
        }
        return nil
    }

    func lerModelos(_ n: String) -> [any PersistentModel] {
        if let v = vivos[n] as? [any PersistentModel] { return v }
        if case let .refs(ids)? = guardados[n], let ctx = contexto {
            let ms = ids.compactMap { ctx._modelo($0) }
            vivos[n] = ms
            return ms
        }
        return []
    }

    func lerColecao<V, M: PersistentModel>(_ k: KeyPath<M, V>, _ m: M.Type) -> V {
        guard let n = nome(k) else { return _sdColecaoVazia(V.self) }
        let ms = lerModelos(n)
        if let c = V.self as? any _SDColecaoModelos.Type, let v = c._de(ms) as? V {
            if ms.isEmpty, vivos[n] == nil, guardados[n] == nil, let nulo = _sdNulo(V.self) { return nulo }
            return v
        }
        return _sdColecaoVazia(V.self)
    }

    // MARK: escrita

    func gravar(_ n: String, _ v: Any) {
        vivos[n] = v
        marcar(n)
    }

    func marcar(_ n: String) {
        alterados.insert(n)
        contexto?._alterado(self)
    }

    func gravarModelo(_ k: AnyKeyPath, _ novo: (any PersistentModel)?) {
        guard let n = nome(k) else { return }
        let antigo = lerModelo(k)
        if let a = antigo, let b = novo, a === b { return }
        vivos[n] = novo as Any
        if novo == nil { vivos[n] = Optional<any PersistentModel>.none as Any }
        marcar(n)
        if let ctx = contexto, let b = novo { ctx._inserirRelacionado(b) }
        _ajustarInverso(n, removidos: antigo.map { [$0] } ?? [], adicionados: novo.map { [$0] } ?? [])
    }

    func gravarColecao<V, M: PersistentModel>(_ k: KeyPath<M, V>, _ m: M.Type, _ v: V) {
        guard let n = nome(k) else { return }
        let antigos = lerModelos(n)
        let novos = (v as? any _SDColecaoModelos)?._modelos ?? []
        vivos[n] = novos
        marcar(n)
        if let ctx = contexto { for b in novos { ctx._inserirRelacionado(b) } }
        let removidos = antigos.filter { a in !novos.contains { $0 === a } }
        let adicionados = novos.filter { b in !antigos.contains { $0 === b } }
        _ajustarInverso(n, removidos: removidos, adicionados: adicionados)
    }

    /// o outro lado do relacionamento: tira este modelo dos removidos e põe nos adicionados
    private func _ajustarInverso(_ n: String, removidos: [any PersistentModel], adicionados: [any PersistentModel]) {
        guard let r = esquema.relationshipsByName[n], let inv = r.inverseName, let eu = modelo as? any PersistentModel else { return }
        for o in removidos {
            guard let no = _sdNucleo(o), let ri = no.esquema.relationshipsByName[inv] else { continue }
            if ri.isToOneRelationship {
                if let atual = no.vivoOuGuardadoModelo(inv), atual === eu {
                    no.vivos[inv] = Optional<any PersistentModel>.none as Any
                    no.marcar(inv)
                }
            } else {
                var l = no.lerModelos(inv)
                l.removeAll { $0 === eu }
                no.vivos[inv] = l
                no.marcar(inv)
            }
        }
        for o in adicionados {
            guard let no = _sdNucleo(o), let ri = no.esquema.relationshipsByName[inv] else { continue }
            if ri.isToOneRelationship {
                if let atual = no.vivoOuGuardadoModelo(inv), atual === eu { continue }
                // o antigo dono deste modelo perde ele (um para muitos)
                if let dono = no.vivoOuGuardadoModelo(inv), let nd = _sdNucleo(dono) {
                    var l = nd.lerModelos(n)
                    l.removeAll { $0 === o }
                    nd.vivos[n] = l
                    nd.marcar(n)
                }
                no.vivos[inv] = eu
                no.marcar(inv)
            } else {
                var l = no.lerModelos(inv)
                if !l.contains(where: { $0 === eu }) { l.append(eu) }
                no.vivos[inv] = l
                no.marcar(inv)
            }
        }
    }

    func vivoOuGuardadoModelo(_ n: String) -> (any PersistentModel)? {
        if let v = vivos[n] { return v as? any PersistentModel }
        if case let .ref(id?)? = guardados[n], let ctx = contexto { return ctx._modelo(id) }
        return nil
    }

    // MARK: snapshot

    /// os valores para o armazenamento
    func valoresParaGuardar() -> [String: _SDValor] {
        var out = guardados
        for (n, v) in vivos {
            if let r = esquema.relationshipsByName[n] {
                if r.isToOneRelationship {
                    out[n] = .ref((v as? any PersistentModel).map { $0.persistentModelID })
                } else {
                    out[n] = .refs((v as? [any PersistentModel] ?? []).map { $0.persistentModelID })
                }
            } else if let d = _sdCodificar(v) {
                out[n] = .json(d)
            }
        }
        return out
    }

    func aplicar(_ valores: [String: _SDValor]) {
        guardados = valores
        // o que o app não alterou volta a ser lido do armazenamento
        for n in Array(vivos.keys) where !alterados.contains(n) { vivos[n] = nil }
    }
}

internal func _sdNulo<V>(_ t: V.Type) -> V? {
    if let n = t as? any ExpressibleByNilLiteral.Type { return n.init(nilLiteral: ()) as? V }
    return nil
}

/// Uma propriedade sem valor: nulo para um opcional; para as outras o macOS também para o processo.
internal func _sdSemValor<V>(_ t: V.Type, _ nome: String) -> V {
    if let n = _sdNulo(t) { return n }
    fatalError("SwiftData: a propriedade \(nome) não tem valor")
}

/// Os dados de um modelo: a visão tipada de um núcleo.
internal final class _SDDados<M: PersistentModel>: BackingData, _SDTemNucleo {
    typealias Model = M
    let _nucleo: _SDNucleo

    init(for modelType: M.Type) {
        _nucleo = _SDNucleo(tipo: modelType)
    }

    init(nucleo: _SDNucleo) {
        _nucleo = nucleo
    }

    var persistentModelID: PersistentIdentifier? {
        get { _nucleo.identificador }
        set { if let n = newValue { _nucleo.identificador = n } }
    }

    var metadata: Any { _nucleo.esquema }

    @_disfavoredOverload
    func getValue<Value>(forKey: KeyPath<M, Value>) -> Value where Value: Decodable {
        _nucleo.ler(forKey, Value.self)
    }

    func getValue<Value>(forKey: KeyPath<M, Value>) -> Value where Value: PersistentModel {
        guard let m = _nucleo.lerModelo(forKey) as? Value else { return _sdSemValor(Value.self, "\(forKey)") }
        return m
    }

    func getValue<Value>(forKey: KeyPath<M, Value?>) -> Value? where Value: PersistentModel {
        _nucleo.lerModelo(forKey) as? Value
    }

    func getValue<Value, OtherModel>(forKey: KeyPath<M, Value>) -> Value where Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _nucleo.lerColecao(forKey, M.self)
    }

    func getValue<Value, OtherModel>(forKey: KeyPath<M, Value>) -> Value where Value: Decodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _nucleo.lerColecao(forKey, M.self)
    }

    /// sem o ValueTransformer no Foundation do mOS, o valor transformável fica vivo e vai para o disco quando é Codable
    func getTransformableValue<Value>(forKey: KeyPath<M, Value>) -> Value {
        _nucleo.ler(forKey, Value.self)
    }

    @_disfavoredOverload
    func setValue<Value>(forKey: KeyPath<M, Value>, to newValue: Value) where Value: Encodable {
        guard let n = _nucleo.nome(forKey) else { return }
        _nucleo.gravar(n, newValue)
    }

    func setValue<Value>(forKey: KeyPath<M, Value>, to newValue: Value) where Value: PersistentModel {
        _nucleo.gravarModelo(forKey, newValue)
    }

    func setValue<Value>(forKey: KeyPath<M, Value?>, to newValue: Value?) where Value: PersistentModel {
        _nucleo.gravarModelo(forKey, newValue)
    }

    func setValue<Value, OtherModel>(forKey: KeyPath<M, Value>, to newValue: Value) where Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _nucleo.gravarColecao(forKey, M.self, newValue)
    }

    func setValue<Value, OtherModel>(forKey: KeyPath<M, Value>, to newValue: Value) where Value: Encodable, Value: RelationshipCollection, OtherModel == Value.PersistentElement {
        _nucleo.gravarColecao(forKey, M.self, newValue)
    }

    func setTransformableValue<Value>(forKey: KeyPath<M, Value>, to newValue: Value) {
        guard let n = _nucleo.nome(forKey) else { return }
        _nucleo.gravar(n, newValue)
    }
}
