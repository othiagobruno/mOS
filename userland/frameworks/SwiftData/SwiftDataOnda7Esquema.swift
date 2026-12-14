// mOS — SwiftData.framework: o esquema (Schema, Entity, Attribute, Relationship, Index, Unique), as versões, a
// migração e as macros.
//
// O esquema sai do schemaMetadata que a macro @Model gera em cada classe: para cada propriedade guardada vem o nome,
// o key path, o valor padrão e, quando há @Attribute ou @Relationship, o objeto de metadado. A codificação do
// esquema (Codable, save(to:), load(from:)) guarda os tipos pelo nome; ao carregar, o tipo volta pelo registro dos
// tipos que o processo já viu.
public import Foundation
@_exported public import Observation

// MARK: - macros
//
// As macros são expandidas pelo compilador na hora de compilar o app (o plugin SwiftDataMacros fica no toolchain
// do Xcode); o binário do app só chama a API abaixo (createBackingData, getValue, setValue, schemaMetadata).

@attached(member, conformances: Observable, PersistentModel, Sendable, names: named(_$backingData), named(persistentBackingData), named(schemaMetadata), named(init), named(_$observationRegistrar), named(_SwiftDataNoType), named(access), named(withMutation))
@attached(memberAttribute)
@attached(extension, conformances: Observable, PersistentModel, Sendable)
public macro Model() = #externalMacro(module: "SwiftDataMacros", type: "PersistentModelMacro")

@attached(member, names: named(modelExecutor), named(modelContainer), named(init))
@attached(extension, conformances: ModelActor)
public macro ModelActor() = #externalMacro(module: "SwiftDataMacros", type: "PersistentModelActorMacro")

@attached(peer)
public macro Attribute(_ options: Schema.Attribute.Option..., originalName: String? = nil, hashModifier: String? = nil) = #externalMacro(module: "SwiftDataMacros", type: "AttributePropertyMacro")

@attached(peer)
public macro Relationship(_ options: Schema.Relationship.Option..., deleteRule: Schema.Relationship.DeleteRule = .nullify, minimumModelCount: Int? = 0, maximumModelCount: Int? = 0, originalName: String? = nil, inverse: AnyKeyPath? = nil, hashModifier: String? = nil) = #externalMacro(module: "SwiftDataMacros", type: "RelationshipPropertyMacro")

@attached(peer)
public macro Transient() = #externalMacro(module: "SwiftDataMacros", type: "TransientPropertyMacro")

@freestanding(declaration)
public macro Unique<T>(_ constraints: [PartialKeyPath<T>]...) = #externalMacro(module: "SwiftDataMacros", type: "UniqueConstraintsMacro") where T: PersistentModel

@freestanding(declaration)
public macro Index<T>(_ indices: Schema.Index<T>.Types<T>...) = #externalMacro(module: "SwiftDataMacros", type: "IndexMacro") where T: PersistentModel

@freestanding(declaration)
public macro Index<T>(_ indices: [PartialKeyPath<T>]...) = #externalMacro(module: "SwiftDataMacros", type: "IndexMacro") where T: PersistentModel

@attached(accessor, names: named(init), named(get), named(set))
@attached(peer, names: prefixed(`_`))
public macro _PersistedProperty() = #externalMacro(module: "SwiftDataMacros", type: "PersistedPropertyMacro")

@attached(accessor, names: named(init), named(get), named(set))
@attached(peer, names: prefixed(`_`))
public macro _TransformablePersistedProperty() = #externalMacro(module: "SwiftDataMacros", type: "TransformablePersistedPropertyMacro")

// MARK: - registro de tipos

/// Os tipos que o processo já viu, pelo nome, para recuperar o valueType de um esquema decodificado.
internal final class _SDRegistro: @unchecked Sendable {
    static let compartilhado = _SDRegistro()
    private let fila = DispatchQueue(label: "mos.swiftdata.registro")
    private var tipos: [String: Any.Type] = [:]
    private var modelos: [String: any PersistentModel.Type] = [:]

    func registrar(_ t: Any.Type) {
        let n = _sdNomeTipo(t)
        fila.sync { tipos[n] = t }
    }

    func registrarModelo(_ t: any PersistentModel.Type) {
        let n = Schema._nomeEntidade(t)
        fila.sync {
            modelos[n] = t
            tipos[_sdNomeTipo(t)] = t
        }
    }

    func tipo(_ nome: String) -> Any.Type? { fila.sync { tipos[nome] } }
    func modelo(_ nome: String) -> (any PersistentModel.Type)? { fila.sync { modelos[nome] } }
}

internal func _sdNomeTipo(_ t: Any.Type) -> String { String(reflecting: t) }

/// O tipo de um valor opcional (Optional<X>), sem saber X.
internal protocol _SDOpcional {
    static var _tipoEnvolvido: Any.Type { get }
    var _ehNil: Bool { get }
}

extension Optional: _SDOpcional {
    static var _tipoEnvolvido: Any.Type { Wrapped.self }
    var _ehNil: Bool { self == nil }
}

/// O tipo de modelo de um Optional<Modelo>.
internal protocol _SDOpcionalModelo {
    static var _tipoModelo: any PersistentModel.Type { get }
}

extension Optional: _SDOpcionalModelo where Wrapped: PersistentModel {
    static var _tipoModelo: any PersistentModel.Type { Wrapped.self }
}

/// O tipo do elemento de uma coleção de relacionamento.
internal func _sdElementoColecao(_ t: Any.Type) -> (any PersistentModel.Type)? {
    func abrir<C: RelationshipCollection>(_ c: C.Type) -> any PersistentModel.Type { C.PersistentElement.self }
    guard let c = t as? any RelationshipCollection.Type else { return nil }
    return abrir(c)
}

/// O destino de um relacionamento: o modelo, o opcional de modelo ou o elemento da coleção.
internal func _sdDestino(_ t: Any.Type) -> (modelo: any PersistentModel.Type, paraMuitos: Bool)? {
    if let m = t as? any PersistentModel.Type { return (m, false) }
    if let o = t as? any _SDOpcionalModelo.Type { return (o._tipoModelo, false) }
    if let e = _sdElementoColecao(t) { return (e, true) }
    return nil
}

// MARK: - Schema

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
final public class Schema: Codable, Hashable {
    public static let schemaEncodingVersion: Schema.Version = Version(1, 0, 0)
    final public let encodingVersion: Schema.Version
    final public let version: Schema.Version
    final public let entities: [Schema.Entity]
    final public let entitiesByName: [String: Schema.Entity]
    internal var _tipos: [String: any PersistentModel.Type] = [:]

    public init() {
        encodingVersion = Schema.schemaEncodingVersion
        version = Version(1, 0, 0)
        entities = []
        entitiesByName = [:]
    }

    public init(_ entities: Schema.Entity..., version: Schema.Version = Version(1, 0, 0)) {
        encodingVersion = Schema.schemaEncodingVersion
        self.version = version
        self.entities = entities
        var porNome: [String: Schema.Entity] = [:]
        for e in entities { porNome[e.name] = e }
        entitiesByName = porNome
        for e in entities { _ligarHeranca(e) }
    }

    convenience public init(_ types: any PersistentModel.Type..., version: Schema.Version = Version(1, 0, 0)) {
        self.init(types, version: version)
    }

    public init(_ types: [any PersistentModel.Type], version: Schema.Version = Version(1, 0, 0)) {
        encodingVersion = Schema.schemaEncodingVersion
        self.version = version
        // os tipos dados e os destinos dos relacionamentos deles, como o macOS faz
        var fila: [any PersistentModel.Type] = types
        var vistos: Set<String> = []
        var ordem: [Schema.Entity] = []
        var tipos: [String: any PersistentModel.Type] = [:]
        while !fila.isEmpty {
            let t = fila.removeFirst()
            let nome = Schema._nomeEntidade(t)
            if vistos.contains(nome) { continue }
            vistos.insert(nome)
            _SDRegistro.compartilhado.registrarModelo(t)
            let e = Schema.Entity._de(t)
            ordem.append(e)
            tipos[nome] = t
            for r in e.relationships {
                if let d = _sdDestino(r.valueType) { fila.append(d.modelo) }
            }
            // a classe mãe, quando também é um modelo
            if let sup = _sdSuperModelo(t) { fila.append(sup) }
        }
        entities = ordem
        var porNome: [String: Schema.Entity] = [:]
        for e in ordem { porNome[e.name] = e }
        entitiesByName = porNome
        _tipos = tipos
        for t in tipos.values {
            if let sup = _sdSuperModelo(t), let e = porNome[Schema._nomeEntidade(t)], let s = porNome[Schema._nomeEntidade(sup)] {
                e.superentity = s
            }
        }
    }

    convenience public init(versionedSchema: any VersionedSchema.Type) {
        self.init(versionedSchema.models, version: versionedSchema.versionIdentifier)
    }

    private enum _Chaves: String, CodingKey { case encodingVersion, version, entities }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        encodingVersion = try c.decodeIfPresent(Version.self, forKey: .encodingVersion) ?? Schema.schemaEncodingVersion
        version = try c.decode(Version.self, forKey: .version)
        entities = try c.decode([Schema.Entity].self, forKey: .entities)
        var porNome: [String: Schema.Entity] = [:]
        for e in entities { porNome[e.name] = e }
        entitiesByName = porNome
        for e in entities {
            if let m = _SDRegistro.compartilhado.modelo(e.name) { _tipos[e.name] = m }
            _ligarHeranca(e)
        }
    }

    final public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(encodingVersion, forKey: .encodingVersion)
        try c.encode(version, forKey: .version)
        try c.encode(entities, forKey: .entities)
    }

    private func _ligarHeranca(_ e: Schema.Entity) {
        if let s = e.superentityName, let sup = entitiesByName[s] {
            e._superentidade = sup
            sup.subentities.insert(e)
        }
    }

    public static func == (lhs: Schema, rhs: Schema) -> Bool {
        lhs.version == rhs.version && lhs.entities == rhs.entities
    }

    final public func hash(into hasher: inout Hasher) {
        hasher.combine(version)
        hasher.combine(entities)
    }

    final public func save(to toURL: URL) throws {
        let e = JSONEncoder()
        e.outputFormatting = [.prettyPrinted, .sortedKeys]
        try e.encode(self).write(to: toURL, options: .atomic)
    }

    public static func load(from fromURL: URL) throws -> Schema {
        try JSONDecoder().decode(Schema.self, from: Data(contentsOf: fromURL))
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    final public func entity<T>(for type: T.Type) -> Schema.Entity? where T: PersistentModel {
        entitiesByName[Schema._nomeEntidade(type)]
    }

    @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
    public static func entityName<T>(for type: T.Type) -> String where T: PersistentModel {
        _nomeEntidade(type)
    }

    /// O nome da entidade é o nome da classe, sem o módulo, como no macOS.
    internal static func _nomeEntidade(_ t: any PersistentModel.Type) -> String {
        String(describing: t)
    }

    internal func _tipo(_ nome: String) -> (any PersistentModel.Type)? {
        _tipos[nome] ?? _SDRegistro.compartilhado.modelo(nome)
    }

    public struct Version: Codable, Comparable, CustomStringConvertible, Hashable {
        public let major: Int
        public let minor: Int
        public let patch: Int

        public init(_ major: Int, _ minor: Int, _ patch: Int) {
            self.major = major
            self.minor = minor
            self.patch = patch
        }

        @inlinable public static func == (lhs: Schema.Version, rhs: Schema.Version) -> Bool {
            !(lhs < rhs) && !(lhs > rhs)
        }

        public static func < (lhs: Schema.Version, rhs: Schema.Version) -> Bool {
            (lhs.major, lhs.minor, lhs.patch) < (rhs.major, rhs.minor, rhs.patch)
        }

        public var description: String { "\(major).\(minor).\(patch)" }

        private enum _Chaves: String, CodingKey { case major, minor, patch }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _Chaves.self)
            try c.encode(major, forKey: .major)
            try c.encode(minor, forKey: .minor)
            try c.encode(patch, forKey: .patch)
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(major)
            hasher.combine(minor)
            hasher.combine(patch)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _Chaves.self)
            major = try c.decode(Int.self, forKey: .major)
            minor = try c.decode(Int.self, forKey: .minor)
            patch = try c.decode(Int.self, forKey: .patch)
        }
    }

    /// Uma linha do schemaMetadata que a macro @Model gera.
    public struct PropertyMetadata {
        internal var _nome: String
        internal var _caminho: AnyKeyPath
        internal var _padrao: Any?
        internal var _metadado: (any SchemaProperty)?

        public init(name: String, keypath: AnyKeyPath, defaultValue: Any? = nil, metadata: (any SchemaProperty)? = nil) {
            _nome = name
            _caminho = keypath
            _padrao = defaultValue
            _metadado = metadata
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema: CustomDebugStringConvertible {
    final public var debugDescription: String {
        "Schema(version: \(version), entities: [\(entities.map { $0.name }.joined(separator: ", "))])"
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema: @unchecked Sendable {}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Version: Sendable {}

/// A classe mãe de um modelo, quando ela também é um modelo.
internal func _sdSuperModelo(_ t: any PersistentModel.Type) -> (any PersistentModel.Type)? {
    guard let c = t as? AnyClass, let s = class_getSuperclass(c) else { return nil }
    return s as? any PersistentModel.Type
}

// MARK: - Entity

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema {
    final public class Entity: Codable, Hashable, CustomDebugStringConvertible {
        final public var name: String
        final public var subentities: Set<Schema.Entity> = []
        final public var superentityName: String?
        internal weak var _superentidade: Schema.Entity?
        final public var superentity: Schema.Entity? {
            get { _superentidade }
            set {
                _superentidade = newValue
                superentityName = newValue?.name
                newValue?.subentities.insert(self)
            }
        }
        internal var _guardadas: [any SchemaProperty] = []
        final public var storedProperties: [any SchemaProperty] {
            get { _guardadas }
            set { _guardadas = newValue; _reindexar() }
        }
        internal var _herdadas: [any SchemaProperty] = []
        final public var inheritedProperties: [any SchemaProperty] {
            get { _herdadas }
            set { _herdadas = newValue; _reindexar() }
        }
        final public var properties: [any SchemaProperty] { _herdadas + _guardadas }
        final public var attributes: Set<Schema.Attribute> = []
        final public var relationships: Set<Schema.Relationship> = []
        final public var attributesByName: [String: Schema.Attribute] = [:]
        final public var relationshipsByName: [String: Schema.Relationship] = [:]
        final public var storedPropertiesByName: [String: any SchemaProperty] = [:]
        final public var inheritedPropertiesByName: [String: any SchemaProperty] = [:]
        final public var uniquenessConstraints: [[String]] = []
        final public var indices: [[String]] = []
        /// key path → nome, para as consultas
        internal var _nomePorCaminho: [AnyKeyPath: String] = [:]

        public init(_ name: String) {
            self.name = name
        }

        public init(_ name: String, subentities: Schema.Entity..., properties: any SchemaProperty...) {
            self.name = name
            self._guardadas = properties
            for s in subentities {
                s.superentityName = name
                s._superentidade = self
            }
            self.subentities = Set(subentities)
            _reindexar()
        }

        public init(_ name: String, properties: any SchemaProperty...) {
            self.name = name
            self._guardadas = properties
            _reindexar()
        }

        internal func _reindexar() {
            attributes = []
            relationships = []
            attributesByName = [:]
            relationshipsByName = [:]
            storedPropertiesByName = [:]
            inheritedPropertiesByName = [:]
            for p in _guardadas {
                storedPropertiesByName[p.name] = p
            }
            for p in _herdadas {
                inheritedPropertiesByName[p.name] = p
            }
            for p in _herdadas + _guardadas {
                if let a = p as? Schema.Attribute {
                    attributes.insert(a)
                    attributesByName[a.name] = a
                } else if let r = p as? Schema.Relationship {
                    relationships.insert(r)
                    relationshipsByName[r.name] = r
                }
            }
        }

        /// A entidade de uma classe @Model, a partir do schemaMetadata.
        internal static func _de(_ t: any PersistentModel.Type) -> Schema.Entity {
            let e = Schema.Entity(Schema._nomeEntidade(t))
            var guardadas: [any SchemaProperty] = []
            for meta in t.schemaMetadata {
                let tipoValor = type(of: meta._caminho).valueType
                _SDRegistro.compartilhado.registrar(tipoValor)
                e._nomePorCaminho[meta._caminho] = meta._nome
                if let u = meta._metadado as? any _SDRestricoes {
                    e.uniquenessConstraints += u._nomes
                    continue
                }
                if let i = meta._metadado as? any _SDIndices {
                    e.indices += i._nomes
                    continue
                }
                if let r = meta._metadado as? Schema.Relationship {
                    r.name = meta._nome
                    if r.originalName.isEmpty { r.originalName = meta._nome }
                    r.valueType = tipoValor
                    r.keypath = meta._caminho
                    if let d = _sdDestino(tipoValor) { r.destination = Schema._nomeEntidade(d.modelo) }
                    guardadas.append(r)
                } else if let a = meta._metadado as? Schema.Attribute {
                    a.name = meta._nome
                    if a.originalName.isEmpty { a.originalName = meta._nome }
                    a.valueType = tipoValor
                    a.isOptional = tipoValor is any _SDOpcional.Type
                    if a.defaultValue == nil { a.defaultValue = meta._padrao }
                    a._caminho = meta._caminho
                    guardadas.append(a)
                } else if let d = _sdDestino(tipoValor) {
                    let r = Schema.Relationship()
                    r.name = meta._nome
                    r.originalName = meta._nome
                    r.valueType = tipoValor
                    r.keypath = meta._caminho
                    r.destination = Schema._nomeEntidade(d.modelo)
                    guardadas.append(r)
                } else {
                    let a = Schema.Attribute(name: meta._nome, valueType: tipoValor, defaultValue: meta._padrao)
                    a._caminho = meta._caminho
                    guardadas.append(a)
                }
            }
            e._guardadas = guardadas
            // o inverso que não foi declarado fica nulo, como no macOS; um declarado liga os dois lados
            for case let r as Schema.Relationship in guardadas {
                if let inv = r.inverseKeyPath, let destino = _sdDestino(r.valueType)?.modelo {
                    for m in destino.schemaMetadata where m._caminho == inv { r.inverseName = m._nome }
                }
            }
            e._reindexar()
            return e
        }

        private enum _Chaves: String, CodingKey {
            case name, superentityName, attributes, relationships, uniquenessConstraints, indices, inherited
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _Chaves.self)
            name = try c.decode(String.self, forKey: .name)
            superentityName = try c.decodeIfPresent(String.self, forKey: .superentityName)
            let atr = try c.decodeIfPresent([Schema.Attribute].self, forKey: .attributes) ?? []
            let rel = try c.decodeIfPresent([Schema.Relationship].self, forKey: .relationships) ?? []
            let herdadas = try c.decodeIfPresent([String].self, forKey: .inherited) ?? []
            uniquenessConstraints = try c.decodeIfPresent([[String]].self, forKey: .uniquenessConstraints) ?? []
            indices = try c.decodeIfPresent([[String]].self, forKey: .indices) ?? []
            let todas: [any SchemaProperty] = atr + rel
            _guardadas = todas.filter { !herdadas.contains($0.name) }
            _herdadas = todas.filter { herdadas.contains($0.name) }
            _reindexar()
        }

        final public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _Chaves.self)
            try c.encode(name, forKey: .name)
            try c.encodeIfPresent(superentityName, forKey: .superentityName)
            let todas = _herdadas + _guardadas
            try c.encode(todas.compactMap { $0 as? Schema.Attribute }, forKey: .attributes)
            try c.encode(todas.compactMap { $0 as? Schema.Relationship }, forKey: .relationships)
            try c.encode(_herdadas.map { $0.name }, forKey: .inherited)
            try c.encode(uniquenessConstraints, forKey: .uniquenessConstraints)
            try c.encode(indices, forKey: .indices)
        }

        public static func == (lhs: Schema.Entity, rhs: Schema.Entity) -> Bool {
            lhs.name == rhs.name && lhs.superentityName == rhs.superentityName
                && lhs.attributes == rhs.attributes && lhs.relationships == rhs.relationships
                && lhs.uniquenessConstraints == rhs.uniquenessConstraints
        }

        final public func hash(into hasher: inout Hasher) {
            hasher.combine(name)
            hasher.combine(superentityName)
        }

        final public var debugDescription: String {
            let props = properties.map { "\($0.name)" }.joined(separator: ", ")
            return "Entity(name: \(name), properties: [\(props)])"
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Entity: @unchecked Sendable {}

// MARK: - SchemaProperty

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol SchemaProperty: Decodable, Encodable, Hashable {
    var name: String { get set }
    var originalName: String { get set }
    var valueType: any Any.Type { get set }
    var isAttribute: Bool { get }
    var isRelationship: Bool { get }
    var isTransient: Bool { get }
    var isOptional: Bool { get }
    var isUnique: Bool { get }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension SchemaProperty {
    public var isAttribute: Bool { self is Schema.Attribute }
    public var isRelationship: Bool { self is Schema.Relationship }
    public var isTransient: Bool { false }
    public var isOptional: Bool { valueType is any _SDOpcional.Type }
}

/// Os nomes de restrição de unicidade de um Schema.Unique.
internal protocol _SDRestricoes { var _nomes: [[String]] { get } }
/// Os nomes de um Schema.Index.
internal protocol _SDIndices { var _nomes: [[String]] { get } }

/// O nome de uma propriedade de um modelo a partir do key path.
internal func _sdNomePropriedade<T: PersistentModel>(_ k: AnyKeyPath, em: T.Type) -> String? {
    for m in T.schemaMetadata where m._caminho == k { return m._nome }
    return nil
}

/// Codifica o tipo pelo nome; ao decodificar, volta pelo registro (ou Any, quando o processo não viu o tipo).
internal func _sdTipoDoNome(_ n: String) -> Any.Type {
    _SDRegistro.compartilhado.tipo(n) ?? Any.self
}

// MARK: - Attribute

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema {
    public class Attribute: SchemaProperty, CustomDebugStringConvertible {
        public var name: String
        public var originalName: String
        public var options: [Schema.Attribute.Option]
        public var valueType: any Any.Type
        public var defaultValue: Any?
        public var isOptional: Bool
        public var hashModifier: String?
        internal var _caminho: AnyKeyPath?

        public struct Option {
            internal enum _Tipo: Hashable {
                case unico, transformavel(String), externo, criptografiaNuvem, preservarAoApagar, efemero, spotlight, codavel
            }
            internal var _k: _Tipo

            public static var unique: Schema.Attribute.Option { Option(_k: .unico) }

            /// pelo nome registrado do transformador (o ValueTransformer.setValueTransformer(_:forName:) do app)
            public static func transformable(by transformerName: String) -> Schema.Attribute.Option {
                Option(_k: .transformavel(transformerName))
            }

            public static var externalStorage: Schema.Attribute.Option { Option(_k: .externo) }
            public static var allowsCloudEncryption: Schema.Attribute.Option { Option(_k: .criptografiaNuvem) }
            public static var preserveValueOnDeletion: Schema.Attribute.Option { Option(_k: .preservarAoApagar) }
            @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
            public static var ephemeral: Schema.Attribute.Option { Option(_k: .efemero) }
            public static var spotlight: Schema.Attribute.Option { Option(_k: .spotlight) }
            @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
            public static var codable: Schema.Attribute.Option { Option(_k: .codavel) }
        }

        public init(_ options: Schema.Attribute.Option..., originalName: String? = nil, hashModifier: String? = nil) {
            self.name = ""
            self.originalName = originalName ?? ""
            self.options = options
            self.valueType = Any.self
            self.defaultValue = nil
            self.isOptional = false
            self.hashModifier = hashModifier
        }

        public init(name: String, originalName: String? = nil, options: [Schema.Attribute.Option] = [], valueType: any Any.Type, defaultValue: Any? = nil, hashModifier: String? = nil) {
            self.name = name
            self.originalName = originalName ?? name
            self.options = options
            self.valueType = valueType
            self.defaultValue = defaultValue
            self.isOptional = valueType is any _SDOpcional.Type
            self.hashModifier = hashModifier
            _SDRegistro.compartilhado.registrar(valueType)
        }

        private enum _Chaves: String, CodingKey { case name, originalName, options, valueType, isOptional, hashModifier }

        required public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _Chaves.self)
            name = try c.decode(String.self, forKey: .name)
            originalName = try c.decodeIfPresent(String.self, forKey: .originalName) ?? name
            options = try c.decodeIfPresent([Option].self, forKey: .options) ?? []
            valueType = _sdTipoDoNome(try c.decodeIfPresent(String.self, forKey: .valueType) ?? "")
            isOptional = try c.decodeIfPresent(Bool.self, forKey: .isOptional) ?? false
            hashModifier = try c.decodeIfPresent(String.self, forKey: .hashModifier)
            defaultValue = nil
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _Chaves.self)
            try c.encode(name, forKey: .name)
            try c.encode(originalName, forKey: .originalName)
            try c.encode(options, forKey: .options)
            try c.encode(_sdNomeTipo(valueType), forKey: .valueType)
            try c.encode(isOptional, forKey: .isOptional)
            try c.encodeIfPresent(hashModifier, forKey: .hashModifier)
        }

        public static func == (lhs: Schema.Attribute, rhs: Schema.Attribute) -> Bool {
            lhs.name == rhs.name && lhs.originalName == rhs.originalName && lhs.options == rhs.options
                && lhs.valueType == rhs.valueType && lhs.isOptional == rhs.isOptional && lhs.hashModifier == rhs.hashModifier
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(name)
            hasher.combine(ObjectIdentifier(valueType))
        }

        public var isAttribute: Bool { true }
        public var isRelationship: Bool { false }
        public var isTransient: Bool { false }
        public var isUnique: Bool { options.contains(.unique) }
        public var isTransformable: Bool {
            options.contains { if case .transformavel = $0._k { return true } else { return false } }
        }
        @available(macOS 26, iOS 26, tvOS 26, watchOS 26, *)
        public var isCodable: Bool { options.contains { $0._k == .codavel } }

        public var debugDescription: String {
            "Attribute(name: \(name), valueType: \(valueType), isOptional: \(isOptional), options: \(options))"
        }
    }

    /// Um atributo feito de outros (um struct Codable guardado em campos).
    final public class CompositeAttribute: Schema.Attribute {
        final public var properties: [Schema.Attribute] = []

        override public init(name: String, originalName: String? = nil, options: [Schema.Attribute.Option] = [], valueType: any Any.Type, defaultValue: Any? = nil, hashModifier: String? = nil) {
            super.init(name: name, originalName: originalName, options: options, valueType: valueType, defaultValue: defaultValue, hashModifier: hashModifier)
        }

        private enum _Chaves: String, CodingKey { case properties }

        required public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _Chaves.self)
            properties = try c.decodeIfPresent([Schema.Attribute].self, forKey: .properties) ?? []
            try super.init(from: decoder)
        }

        override final public func encode(to encoder: any Encoder) throws {
            try super.encode(to: encoder)
            var c = encoder.container(keyedBy: _Chaves.self)
            try c.encode(properties, forKey: .properties)
        }

        public static func == (lhs: Schema.CompositeAttribute, rhs: Schema.CompositeAttribute) -> Bool {
            (lhs as Schema.Attribute) == (rhs as Schema.Attribute) && lhs.properties == rhs.properties
        }

        override final public var debugDescription: String {
            "CompositeAttribute(name: \(name), properties: [\(properties.map { $0.name }.joined(separator: ", "))])"
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Attribute.Option: Codable {
    private enum _Chaves: String, CodingKey { case kind, transformer }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        switch try c.decode(String.self, forKey: .kind) {
        case "unique": _k = .unico
        case "transformable": _k = .transformavel(try c.decodeIfPresent(String.self, forKey: .transformer) ?? "")
        case "externalStorage": _k = .externo
        case "allowsCloudEncryption": _k = .criptografiaNuvem
        case "preserveValueOnDeletion": _k = .preservarAoApagar
        case "ephemeral": _k = .efemero
        case "spotlight": _k = .spotlight
        case "codable": _k = .codavel
        default:
            throw DecodingError.dataCorruptedError(forKey: .kind, in: c, debugDescription: "opção de atributo desconhecida")
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        switch _k {
        case .unico: try c.encode("unique", forKey: .kind)
        case let .transformavel(n):
            try c.encode("transformable", forKey: .kind)
            try c.encode(n, forKey: .transformer)
        case .externo: try c.encode("externalStorage", forKey: .kind)
        case .criptografiaNuvem: try c.encode("allowsCloudEncryption", forKey: .kind)
        case .preservarAoApagar: try c.encode("preserveValueOnDeletion", forKey: .kind)
        case .efemero: try c.encode("ephemeral", forKey: .kind)
        case .spotlight: try c.encode("spotlight", forKey: .kind)
        case .codavel: try c.encode("codable", forKey: .kind)
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Attribute.Option: Hashable {
    public static func == (lhs: Schema.Attribute.Option, rhs: Schema.Attribute.Option) -> Bool { lhs._k == rhs._k }
    public func hash(into hasher: inout Hasher) { hasher.combine(_k) }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Attribute.Option: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch _k {
        case .unico: return "unique"
        case let .transformavel(n): return "transformable(\(n))"
        case .externo: return "externalStorage"
        case .criptografiaNuvem: return "allowsCloudEncryption"
        case .preservarAoApagar: return "preserveValueOnDeletion"
        case .efemero: return "ephemeral"
        case .spotlight: return "spotlight"
        case .codavel: return "codable"
        }
    }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Attribute: @unchecked Sendable {}
@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Attribute.Option: Sendable {}
@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.CompositeAttribute: @unchecked Sendable {}
@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema.Relationship: @unchecked Sendable {}

// MARK: - Relationship

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Schema {
    final public class Relationship: SchemaProperty, CustomDebugStringConvertible {
        final public var name: String = ""
        final public var originalName: String = ""
        final public var keypath: AnyKeyPath?
        final public var options: [Schema.Relationship.Option] = []
        final public var valueType: any Any.Type = Any.self
        final public var destination: String = ""
        final public var deleteRule: Schema.Relationship.DeleteRule = .nullify
        final public var inverseName: String?
        final public var inverseKeyPath: AnyKeyPath?
        final public var minimumModelCount: Int?
        final public var maximumModelCount: Int?
        final public var hashModifier: String?

        /// um para um: o valor não é uma coleção de modelos
        final public var isToOneRelationship: Bool {
            !(_sdDestino(valueType)?.paraMuitos ?? false)
        }

        public enum DeleteRule: String, Codable {
            case noAction
            case nullify
            case cascade
            case deny
        }

        public struct Option: Codable, Hashable, CustomDebugStringConvertible {
            internal var _nome: String

            public static var unique: Schema.Relationship.Option { Option(_nome: "unique") }

            public var debugDescription: String { _nome }
        }

        internal init() {}

        public init(_ options: Schema.Relationship.Option..., deleteRule: Schema.Relationship.DeleteRule = .nullify, minimumModelCount: Int? = 0, maximumModelCount: Int? = 0, originalName: String? = nil, inverse: AnyKeyPath? = nil, hashModifier: String? = nil) {
            self.options = options
            self.deleteRule = deleteRule
            self.minimumModelCount = minimumModelCount
            self.maximumModelCount = maximumModelCount
            self.originalName = originalName ?? ""
            self.inverseKeyPath = inverse
            self.hashModifier = hashModifier
        }

        private enum _Chaves: String, CodingKey {
            case name, originalName, options, valueType, destination, deleteRule, inverseName, minimumModelCount, maximumModelCount, hashModifier
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: _Chaves.self)
            name = try c.decode(String.self, forKey: .name)
            originalName = try c.decodeIfPresent(String.self, forKey: .originalName) ?? name
            options = try c.decodeIfPresent([Option].self, forKey: .options) ?? []
            valueType = _sdTipoDoNome(try c.decodeIfPresent(String.self, forKey: .valueType) ?? "")
            destination = try c.decodeIfPresent(String.self, forKey: .destination) ?? ""
            deleteRule = try c.decodeIfPresent(DeleteRule.self, forKey: .deleteRule) ?? .nullify
            inverseName = try c.decodeIfPresent(String.self, forKey: .inverseName)
            minimumModelCount = try c.decodeIfPresent(Int.self, forKey: .minimumModelCount)
            maximumModelCount = try c.decodeIfPresent(Int.self, forKey: .maximumModelCount)
            hashModifier = try c.decodeIfPresent(String.self, forKey: .hashModifier)
        }

        final public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: _Chaves.self)
            try c.encode(name, forKey: .name)
            try c.encode(originalName, forKey: .originalName)
            try c.encode(options, forKey: .options)
            try c.encode(_sdNomeTipo(valueType), forKey: .valueType)
            try c.encode(destination, forKey: .destination)
            try c.encode(deleteRule, forKey: .deleteRule)
            try c.encodeIfPresent(inverseName, forKey: .inverseName)
            try c.encodeIfPresent(minimumModelCount, forKey: .minimumModelCount)
            try c.encodeIfPresent(maximumModelCount, forKey: .maximumModelCount)
            try c.encodeIfPresent(hashModifier, forKey: .hashModifier)
        }

        final public var isUnique: Bool { options.contains(.unique) }
        final public var isAttribute: Bool { false }
        final public var isTransient: Bool { false }

        public static func == (lhs: Schema.Relationship, rhs: Schema.Relationship) -> Bool {
            lhs.name == rhs.name && lhs.destination == rhs.destination && lhs.deleteRule == rhs.deleteRule
                && lhs.inverseName == rhs.inverseName && lhs.options == rhs.options
                && lhs.minimumModelCount == rhs.minimumModelCount && lhs.maximumModelCount == rhs.maximumModelCount
        }

        final public func hash(into hasher: inout Hasher) {
            hasher.combine(name)
            hasher.combine(destination)
        }

        final public var debugDescription: String {
            "Relationship(name: \(name), destination: \(destination), deleteRule: \(deleteRule), inverse: \(inverseName ?? "nil"))"
        }
    }
}

// MARK: - Index e Unique

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension Schema {
    final public class Index<T>: SchemaProperty, CustomDebugStringConvertible, Hashable, Codable where T: PersistentModel {
        public enum Types<P> where P: PersistentModel {
            case binary([PartialKeyPath<P>])
            case rtree([PartialKeyPath<P>])
        }

        internal var _nome = ""
        internal var _nomeOriginal = ""
        internal var _tipoValor: any Any.Type = Any.self

        final public var name: String {
            get { _nome }
            set { _nome = newValue }
        }
        final public var originalName: String {
            get { _nomeOriginal }
            set { _nomeOriginal = newValue }
        }
        final public var valueType: any Any.Type {
            get { _tipoValor }
            set { _tipoValor = newValue }
        }
        final public var isUnique: Bool { false }

        public static func == (lhs: Schema.Index<T>, rhs: Schema.Index<T>) -> Bool { lhs._nomes == rhs._nomes }

        final public func hash(into hasher: inout Hasher) { hasher.combine(_nomes) }

        final public let indices: [Schema.Index<T>.Types<T>]

        public init(_ indices: Schema.Index<T>.Types<T>...) {
            self.indices = indices
        }

        public init(_ binaryIndices: [PartialKeyPath<T>]...) {
            self.indices = binaryIndices.map { .binary($0) }
        }

        internal var _nomes: [[String]] {
            indices.map { i -> [String] in
                switch i {
                case let .binary(ks), let .rtree(ks): return ks.compactMap { _sdNomePropriedade($0, em: T.self) }
                }
            }
        }

        final public var debugDescription: String { "Index(\(_nomes))" }

        public enum CodingKeys: CodingKey {
            case indices
        }

        final public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            let lista = indices.map { i -> [String] in
                switch i {
                case let .binary(ks): return ["binary"] + ks.compactMap { _sdNomePropriedade($0, em: T.self) }
                case let .rtree(ks): return ["rtree"] + ks.compactMap { _sdNomePropriedade($0, em: T.self) }
                }
            }
            try c.encode(lista, forKey: .indices)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            let lista = try c.decode([[String]].self, forKey: .indices)
            var caminhos: [String: PartialKeyPath<T>] = [:]
            for m in T.schemaMetadata {
                if let k = m._caminho as? PartialKeyPath<T> { caminhos[m._nome] = k }
            }
            indices = lista.compactMap { l -> Types<T>? in
                guard let tipo = l.first else { return nil }
                let ks = l.dropFirst().compactMap { caminhos[$0] }
                return tipo == "rtree" ? .rtree(ks) : .binary(ks)
            }
        }
    }

    final public class Unique<T>: SchemaProperty, CustomDebugStringConvertible, Hashable, Codable where T: PersistentModel {
        internal var _nome = ""
        internal var _nomeOriginal = ""
        internal var _tipoValor: any Any.Type = Any.self

        final public var name: String {
            get { _nome }
            set { _nome = newValue }
        }
        final public var originalName: String {
            get { _nomeOriginal }
            set { _nomeOriginal = newValue }
        }
        final public var valueType: any Any.Type {
            get { _tipoValor }
            set { _tipoValor = newValue }
        }
        final public var isUnique: Bool { true }

        public static func == (lhs: Schema.Unique<T>, rhs: Schema.Unique<T>) -> Bool { lhs._nomes == rhs._nomes }

        final public func hash(into hasher: inout Hasher) { hasher.combine(_nomes) }

        final public let constraints: [[PartialKeyPath<T>]]

        public init(_ constraints: [PartialKeyPath<T>]...) {
            self.constraints = constraints
        }

        internal var _nomes: [[String]] {
            constraints.map { $0.compactMap { _sdNomePropriedade($0, em: T.self) } }
        }

        final public var debugDescription: String { "Unique(\(_nomes))" }

        public enum CodingKeys: CodingKey {
            case constraints
        }

        final public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(_nomes, forKey: .constraints)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            let lista = try c.decode([[String]].self, forKey: .constraints)
            var caminhos: [String: PartialKeyPath<T>] = [:]
            for m in T.schemaMetadata {
                if let k = m._caminho as? PartialKeyPath<T> { caminhos[m._nome] = k }
            }
            constraints = lista.map { $0.compactMap { caminhos[$0] } }
        }
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension Schema.Index: _SDIndices {}
@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension Schema.Unique: _SDRestricoes {}

// MARK: - versões e migração

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol VersionedSchema: SendableMetatype {
    static var models: [any PersistentModel.Type] { get }
    static var versionIdentifier: Schema.Version { get }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public protocol SchemaMigrationPlan: SendableMetatype {
    static var schemas: [any VersionedSchema.Type] { get }
    static var stages: [MigrationStage] { get }
}

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
public enum MigrationStage: Sendable {
    case lightweight(fromVersion: any VersionedSchema.Type, toVersion: any VersionedSchema.Type)
    @preconcurrency case custom(fromVersion: any VersionedSchema.Type, toVersion: any VersionedSchema.Type, willMigrate: (@Sendable (_ context: ModelContext) throws -> Void)?, didMigrate: (@Sendable (_ context: ModelContext) throws -> Void)?)
}
