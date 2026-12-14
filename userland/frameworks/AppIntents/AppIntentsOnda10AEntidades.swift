// mOS — AppIntents, onda 10: o identificador de entidade (o tipo e o identificador em texto de uma AppEntity), as
// entidades relevantes que o app informa por contexto (o que está tocando agora, por exemplo) e os elementos de tela
// ligados a entidades. Sem a Siri e o Spotlight no mOS ninguém lê esses dados fora do app; RelevantEntities guarda o que
// o app informou na memória do processo, por contexto, como o registro que o macOS mantém para o sistema.

import Foundation

// ---------------------------------------------------------------- o identificador de entidade

public struct EntityIdentifier: CustomStringConvertible, Hashable, Sendable {
    public let entityType: any AppEntity.Type
    public let identifier: String
    /// o tamanho máximo do identificador em texto (o mesmo do macOS)
    public static let valueMaximumLength: Int = 4096
    public static var defaultResolverSpecification: EmptyResolverSpecification<EntityIdentifier> = EmptyResolverSpecification<EntityIdentifier>()

    /// o macOS mostra o tipo e esconde o identificador (que pode ser um dado do usuário)
    public var description: String { "\(entityType.persistentIdentifier)/<redacted>" }

    public init<Entity>(for entity: Entity) where Entity: AppEntity {
        entityType = Entity.self
        identifier = entity.id.entityIdentifierString
    }
    public init<Entity>(for entityType: Entity.Type, identifier: Entity.ID) where Entity: AppEntity {
        self.entityType = entityType
        self.identifier = identifier.entityIdentifierString
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(ObjectIdentifier(entityType))
        hasher.combine(identifier)
    }
    public static func == (lhs: EntityIdentifier, rhs: EntityIdentifier) -> Bool {
        ObjectIdentifier(lhs.entityType) == ObjectIdentifier(rhs.entityType) && lhs.identifier == rhs.identifier
    }
}

extension EntityIdentifier: _IntentValue {
    public typealias Specification = EmptyResolverSpecification<EntityIdentifier>
    public typealias UnwrappedType = EntityIdentifier
    public typealias ValueType = EntityIdentifier
}

// ---------------------------------------------------------------- identificador local + estável

/// uma entidade que o sistema sincroniza entre aparelhos (macOS 27): só o marcador, sem requisitos além de AppEntity.
@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public protocol SyncableEntity: AppEntity {}

/// o identificador de uma entidade que existe no aparelho (local) e num servidor (estável). Como no macOS, o texto do
/// identificador é o do local, e dois identificadores são iguais quando o local é o mesmo
public struct SyncableEntityIdentifier<LocalID, StableID>: Sendable
    where LocalID: EntityIdentifierConvertible, LocalID: Sendable, StableID: EntityIdentifierConvertible, StableID: Sendable {
    public let local: LocalID?
    public let stable: StableID?
    public init(local: LocalID, stable: StableID) {
        self.local = local
        self.stable = stable
    }
    init(_local: LocalID?, _stable: StableID?) {
        local = _local
        stable = _stable
    }
}

extension SyncableEntityIdentifier: Equatable {
    public static func == (lhs: SyncableEntityIdentifier<LocalID, StableID>, rhs: SyncableEntityIdentifier<LocalID, StableID>) -> Bool {
        if let a = lhs.local, let b = rhs.local { return a.entityIdentifierString == b.entityIdentifierString }
        if lhs.local != nil || rhs.local != nil { return false }
        return lhs.stable?.entityIdentifierString == rhs.stable?.entityIdentifierString
    }
}

extension SyncableEntityIdentifier: Hashable {
    public func hash(into hasher: inout Hasher) {
        if let l = local { hasher.combine(0); hasher.combine(l.entityIdentifierString) }
        else { hasher.combine(1); hasher.combine(stable?.entityIdentifierString) }
    }
}

extension SyncableEntityIdentifier: EntityIdentifierConvertible {
    public var entityIdentifierString: String { local?.entityIdentifierString ?? stable?.entityIdentifierString ?? "" }
    /// o texto volta como o identificador local (o estável não viaja no texto)
    public static func entityIdentifier(for string: String) -> SyncableEntityIdentifier<LocalID, StableID>? {
        guard let l = LocalID.entityIdentifier(for: string) else { return nil }
        return SyncableEntityIdentifier(_local: l, _stable: nil)
    }
}

extension SyncableEntityIdentifier: CustomStringConvertible {
    public var description: String {
        var partes: [String] = []
        if let l = local { partes.append("local: \(l.entityIdentifierString)") }
        if let s = stable { partes.append("stable: \(s.entityIdentifierString)") }
        return "SyncableEntityIdentifier(\(partes.joined(separator: ", ")))"
    }
}

extension SyncableEntityIdentifier where LocalID == StableID {
    public init(id: LocalID) { self.init(local: id, stable: id) }
}

// ---------------------------------------------------------------- contextos e entidades relevantes

public struct AppEntityContext: Hashable, Sendable {
    enum Tipo: Hashable, Sendable {
        case audio(AudioContext)
    }
    let _tipo: Tipo

    public static func == (a: AppEntityContext, b: AppEntityContext) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

extension AppEntityContext {
    public static func audio(_ audioContext: AudioContext) -> AppEntityContext { AppEntityContext(_tipo: .audio(audioContext)) }
}

/// o registro das entidades relevantes de cada contexto, no processo do app
final class _MosRegistroRelevantes: @unchecked Sendable {
    static let compartilhado = _MosRegistroRelevantes()
    private let fila = DispatchQueue(label: "mos.appintents.relevantes")
    private var porContexto: [AppEntityContext: [(EntityIdentifier, any AppEntity)]] = [:]

    private static func chave(_ e: any AppEntity) -> EntityIdentifier {
        func abrir<E: AppEntity>(_ x: E) -> EntityIdentifier { EntityIdentifier(for: x) }
        return abrir(e)
    }

    /// troca as entidades do contexto pelas novas, na ordem dada
    func trocar(_ es: [any AppEntity], em c: AppEntityContext) {
        let novas = es.map { (Self.chave($0), $0) }
        fila.sync { porContexto[c] = novas }
    }
    func tirar(_ es: [any AppEntity], de c: AppEntityContext?) {
        let fora = Set(es.map { Self.chave($0) })
        fila.sync {
            for k in Array(porContexto.keys) where c == nil || k == c {
                porContexto[k]?.removeAll { fora.contains($0.0) }
                if porContexto[k]?.isEmpty == true { porContexto[k] = nil }
            }
        }
    }
    func limpar(_ c: AppEntityContext?) {
        fila.sync {
            if let c { porContexto[c] = nil } else { porContexto.removeAll() }
        }
    }
    func entidades(_ c: AppEntityContext) -> [any AppEntity] { fila.sync { (porContexto[c] ?? []).map { $0.1 } } }
}

public struct RelevantEntities: Sendable {
    public static let shared: RelevantEntities = RelevantEntities()

    public func updateEntities(_ entities: [any AppEntity], for context: AppEntityContext) async throws {
        _MosRegistroRelevantes.compartilhado.trocar(entities, em: context)
    }
    public func removeEntities(_ entities: [any AppEntity]) async throws {
        _MosRegistroRelevantes.compartilhado.tirar(entities, de: nil)
    }
    public func removeAllEntities() async throws {
        _MosRegistroRelevantes.compartilhado.limpar(nil)
    }
    public func removeEntities(_ entities: [any AppEntity], from context: AppEntityContext) async throws {
        _MosRegistroRelevantes.compartilhado.tirar(entities, de: context)
    }
    public func removeAllEntities(for context: AppEntityContext) async throws {
        _MosRegistroRelevantes.compartilhado.limpar(context)
    }
}

// ---------------------------------------------------------------- elementos de tela ligados a entidades

public struct AppEntityUIElement: Sendable {
    public struct State: Sendable {
        public var isSelected: Bool
        public init(isSelected: Bool = false) { self.isSelected = isSelected }
    }
    public var identifier: EntityIdentifier
    public var bounds: CGRect
    public var state: AppEntityUIElement.State
    public var subelements: [AppEntityUIElement]

    public init(identifier: EntityIdentifier, bounds: CGRect, state: AppEntityUIElement.State = .init(), subelements: [AppEntityUIElement] = []) {
        self.identifier = identifier
        self.bounds = bounds
        self.state = state
        self.subelements = subelements
    }
    public init<Entity>(_ entity: Entity, bounds: CGRect, state: AppEntityUIElement.State = .init(), subelements: [AppEntityUIElement] = [])
        where Entity: AppEntity {
        self.init(identifier: EntityIdentifier(for: entity), bounds: bounds, state: state, subelements: subelements)
    }
}

/// o que o sistema pede ao app: os elementos visíveis num retângulo e/ou os selecionados
public struct AppEntityUIElementsContext: Sendable {
    public let bounds: CGRect
    public enum ElementsRequest: Hashable, Sendable {
        case visible(rect: CGRect)
        case selected
        public static func == (a: AppEntityUIElementsContext.ElementsRequest, b: AppEntityUIElementsContext.ElementsRequest) -> Bool {
            switch (a, b) {
            case (.selected, .selected): return true
            case let (.visible(r1), .visible(r2)): return r1.equalTo(r2)
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            switch self {
            case .selected: hasher.combine(0)
            case .visible(let r):
                hasher.combine(1)
                hasher.combine(Double(r.origin.x)); hasher.combine(Double(r.origin.y))
                hasher.combine(Double(r.size.width)); hasher.combine(Double(r.size.height))
            }
        }
    }
    public let requests: Set<AppEntityUIElementsContext.ElementsRequest>
    public let _includeAllSelectedUIElements: Bool

    init(bounds: CGRect, requests: Set<AppEntityUIElementsContext.ElementsRequest>, _includeAllSelectedUIElements: Bool) {
        self.bounds = bounds
        self.requests = requests
        self._includeAllSelectedUIElements = _includeAllSelectedUIElements
    }
}
