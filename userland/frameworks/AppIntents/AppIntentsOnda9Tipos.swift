// mOS — AppIntents, onda 9: os tipos de que os @Parameter e @Property da interface pública dependem — o construtor de
// resolvedores, os valores da Foundation que o macOS aceita como parâmetro (medidas, componentes de data, texto
// formatado, regra de repetição, duração, lugar), as entidades de arquivo e a coleção de entidades.

import Foundation
import UniformTypeIdentifiers

// ---------------------------------------------------------------- construtor de resolvedores

/// o bloco `resolvers: { ... }` dos @Parameter: junta os resolvedores (conversões de outro tipo de valor para o do
/// parâmetro) que a Siri e o Atalhos tentam em ordem. Sem eles no mOS, a lista fica guardada no parâmetro.
@resultBuilder
public enum ResolverSpecificationBuilder<Property> where Property: _IntentValue {}

/// a lista de resolvedores de um bloco sem pacote de tipos (buildBlock de 0 a 15 resolvedores)
public struct _MosListaDeResolvedores<Output>: ResolverSpecification where Output: _IntentValue {
    public typealias Element = any Resolver
    public typealias Iterator = IndexingIterator<[any Resolver]>
    let resolvedores: [any Resolver]
    init(_ r: [any Resolver]) { resolvedores = r }
    public func makeIterator() -> IndexingIterator<[any Resolver]> { resolvedores.makeIterator() }
    public static func == (a: Self, b: Self) -> Bool { a.resolvedores.map { AnyHashable($0) } == b.resolvedores.map { AnyHashable($0) } }
    public func hash(into hasher: inout Hasher) { for r in resolvedores { hasher.combine(AnyHashable(r)) } }
}

extension ResolverSpecificationBuilder {
    public static func buildExpression<ResolverType>(_ expression: ResolverType) -> ResolverType
        where Property == ResolverType.Output, ResolverType: Resolver { expression }
    @_disfavoredOverload
    public static func buildExpression<ResolverType>(_ expression: ResolverType) -> ResolverType where ResolverType: Resolver { expression }
}

extension ResolverSpecificationBuilder {
    public static func buildBlock() -> some ResolverSpecification { EmptyResolverSpecification<Property>() }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0>(_ r0: R0) -> some ResolverSpecification where R0: Resolver {
        _MosListaDeResolvedores<Property>([r0])
    }
}

extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1>(_ r0: R0, _ r1: R1) -> some ResolverSpecification where R0: Resolver, R1: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2>(_ r0: R0, _ r1: R1, _ r2: R2) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9, _ r10: R10) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver, R10: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10, R11>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9, _ r10: R10, _ r11: R11) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver, R10: Resolver, R11: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10, R11, R12>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9, _ r10: R10, _ r11: R11, _ r12: R12) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver, R10: Resolver, R11: Resolver, R12: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10, R11, R12, R13>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9, _ r10: R10, _ r11: R11, _ r12: R12, _ r13: R13) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver, R10: Resolver, R11: Resolver, R12: Resolver, R13: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13])
    }
}
extension ResolverSpecificationBuilder {
    public static func buildBlock<R0, R1, R2, R3, R4, R5, R6, R7, R8, R9, R10, R11, R12, R13, R14>(_ r0: R0, _ r1: R1, _ r2: R2, _ r3: R3, _ r4: R4, _ r5: R5, _ r6: R6, _ r7: R7, _ r8: R8, _ r9: R9, _ r10: R10, _ r11: R11, _ r12: R12, _ r13: R13, _ r14: R14) -> some ResolverSpecification where R0: Resolver, R1: Resolver, R2: Resolver, R3: Resolver, R4: Resolver, R5: Resolver, R6: Resolver, R7: Resolver, R8: Resolver, R9: Resolver, R10: Resolver, R11: Resolver, R12: Resolver, R13: Resolver, R14: Resolver {
        _MosListaDeResolvedores<Property>([r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14])
    }
}
extension ResolverSpecificationBuilder {
    public struct Specification<Output, each R>: ResolverSpecification where Output: _IntentValue, repeat each R: Resolver {
        public typealias Element = any Resolver
        public typealias Iterator = Array<any Resolver>.Iterator
        let resolvedores: (repeat each R)
        init(_ r: repeat each R) { resolvedores = (repeat each r) }
        var _lista: [any Resolver] {
            var a: [any Resolver] = []
            for r in repeat each resolvedores { a.append(r) }
            return a
        }
        public func hash(into hasher: inout Hasher) {
            for r in repeat each resolvedores { hasher.combine(r) }
        }
        public static func == (lhs: Self, rhs: Self) -> Bool {
            lhs._lista.map { AnyHashable($0) } == rhs._lista.map { AnyHashable($0) }
        }
        public func makeIterator() -> Array<any Resolver>.Iterator { _lista.makeIterator() }
    }
    public static func buildPartialBlock<R>(first: R) -> Specification<Property, R> where R: Resolver {
        Specification<Property, R>(first)
    }
    public static func buildPartialBlock<each Accumulated, R>(accumulated: Specification<Property, repeat each Accumulated>, next: R)
        -> Specification<Property, repeat each Accumulated, R> where repeat each Accumulated: Resolver, R: Resolver {
        Specification<Property, repeat each Accumulated, R>(repeat each accumulated.resolvedores, next)
    }
}

// ---------------------------------------------------------------- valores da Foundation como parâmetro

extension Measurement: _IntentValue {
    public typealias UnwrappedType = Measurement<UnitType>
    public typealias ValueType = Measurement<UnitType>
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Measurement<UnitType>>() }
}
extension DateComponents: _IntentValue {
    public typealias UnwrappedType = DateComponents
    public typealias ValueType = DateComponents
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<DateComponents>() }
}
extension AttributedString: _IntentValue {
    public typealias UnwrappedType = AttributedString
    public typealias ValueType = AttributedString
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<AttributedString>() }
}
extension Calendar.RecurrenceRule: _IntentValue {
    public typealias UnwrappedType = Calendar.RecurrenceRule
    public typealias ValueType = Calendar.RecurrenceRule
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Calendar.RecurrenceRule>() }
}
extension Swift.Duration: @retroactive CustomLocalizedStringResourceConvertible, _IntentValue, DisplayRepresentable {
    public typealias UnwrappedType = Swift.Duration
    public typealias ValueType = Swift.Duration
    public static var typeDisplayRepresentation: TypeDisplayRepresentation = TypeDisplayRepresentation(name: "Duration")
    /// a duração como o macOS mostra no Atalhos ("1 h, 30 min", "45 s")
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: LocalizedStringResource(stringLiteral: _mosTexto))
    }
    public var localizedStringResource: LocalizedStringResource { LocalizedStringResource(stringLiteral: _mosTexto) }
    var _mosTexto: String {
        let (s, a) = components
        let total = Double(s) + Double(a) / 1e18
        if total < 60 { return total == total.rounded() ? "\(Int(total)) s" : "\(total) s" }
        let seg = Int(total.rounded(.down))
        let h = seg / 3600, m = (seg % 3600) / 60, r = seg % 60
        var partes: [String] = []
        if h > 0 { partes.append("\(h) h") }
        if m > 0 { partes.append("\(m) min") }
        if r > 0 { partes.append("\(r) s") }
        return partes.joined(separator: ", ")
    }
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Swift.Duration>() }
}

// ---------------------------------------------------------------- protocolos de valor

public protocol _SystemIntentValue: DisplayRepresentable, PersistentlyIdentifiable, _IntentValue, Sendable {}

/// um tipo que se apresenta como um de vários tipos de valor (as uniões de valor do @UnionValue)
public protocol _IntentValueRepresentable: _IntentValue {
    static var allIntentValueTypes: [any _IntentValue.Type] { get }
    var asIntentValue: any _IntentValue { get }
}

// ---------------------------------------------------------------- entidades de arquivo

/// o identificador de uma entidade de arquivo: um arquivo de verdade (pela URL) ou um rascunho que o app ainda não
/// gravou (por um identificador do app)
public struct FileEntityIdentifier: Sendable, Hashable, Equatable, Codable {
    enum _Tipo: Hashable, Codable {
        case arquivo(URL)
        case rascunho(String)
    }
    let _tipo: _Tipo
    /// o macOS guarda um bookmark do arquivo; aqui a URL do arquivo, que precisa existir
    public static func file(url: URL) throws -> FileEntityIdentifier {
        guard url.isFileURL else { throw CocoaError(.fileReadUnsupportedScheme, userInfo: ["NSURL": url]) }
        guard FileManager.default.fileExists(atPath: url.path) else {
            throw CocoaError(.fileReadNoSuchFile, userInfo: ["NSURL": url])
        }
        return FileEntityIdentifier(_tipo: .arquivo(url.standardizedFileURL))
    }
    public static func draft(identifier: String) -> FileEntityIdentifier { FileEntityIdentifier(_tipo: .rascunho(identifier)) }
    public var fileURL: URL? {
        get async throws {
            guard case .arquivo(let u) = _tipo else { return nil }
            return u
        }
    }
    public var draftIdentifier: String? {
        if case .rascunho(let s) = _tipo { return s }
        return nil
    }
    public var isDraft: Bool { draftIdentifier != nil }
}
extension FileEntityIdentifier: EntityIdentifierConvertible {
    /// "file:<url>" ou "draft:<identificador>"
    public var entityIdentifierString: String {
        switch _tipo {
        case .arquivo(let u): return "file:" + u.absoluteString
        case .rascunho(let s): return "draft:" + s
        }
    }
    public static func entityIdentifier(for entityIdentifierString: String) -> FileEntityIdentifier? {
        if entityIdentifierString.hasPrefix("file:"), let u = URL(string: String(entityIdentifierString.dropFirst(5))) {
            return FileEntityIdentifier(_tipo: .arquivo(u))
        }
        if entityIdentifierString.hasPrefix("draft:") {
            return FileEntityIdentifier(_tipo: .rascunho(String(entityIdentifierString.dropFirst(6))))
        }
        return nil
    }
}

public protocol FileEntity: AppEntity where Self.ID == FileEntityIdentifier {
    static var supportedContentTypes: [UTType] { get }
}

// ---------------------------------------------------------------- coleção de entidades

/// uma lista de entidades guardada pelos identificadores (o valor das propriedades que apontam para várias entidades)
public struct EntityCollection<Entity>: Equatable, Sendable where Entity: AppEntity {
    public var identifiers: [Entity.ID]
    public init(identifiers: [Entity.ID] = []) { self.identifiers = identifiers }
    public init(entities: [Entity]) { identifiers = entities.map(\.id) }
    public var count: Int { identifiers.count }
    public var isEmpty: Bool { identifiers.isEmpty }
    public static func == (lhs: EntityCollection<Entity>, rhs: EntityCollection<Entity>) -> Bool {
        lhs.identifiers.map(\.entityIdentifierString) == rhs.identifiers.map(\.entityIdentifierString)
    }
}
extension EntityCollection {
    /// as entidades pela consulta padrão da entidade, na ordem dos identificadores
    public func resolvedEntities() async throws -> [Entity] {
        let achadas = try await Entity.defaultQuery.entities(for: identifiers.map { $0 as! Entity.DefaultQuery.Entity.ID })
        var porId: [String: Entity] = [:]
        for e in achadas {
            if let x = e as? Entity { porId[x.id.entityIdentifierString] = x }
        }
        return identifiers.compactMap { porId[$0.entityIdentifierString] }
    }
    public mutating func append(_ identifier: Entity.ID) { identifiers.append(identifier) }
    public mutating func append(_ entity: Entity) { identifiers.append(entity.id) }
    public mutating func append(contentsOf newIdentifiers: [Entity.ID]) { identifiers.append(contentsOf: newIdentifiers) }
    public mutating func append(contentsOf entities: [Entity]) { identifiers.append(contentsOf: entities.map(\.id)) }
    public mutating func remove(_ identifier: Entity.ID) {
        let k = identifier.entityIdentifierString
        identifiers.removeAll { $0.entityIdentifierString == k }
    }
    public mutating func remove(_ entity: Entity) { remove(entity.id) }
    public func contains(_ identifier: Entity.ID) -> Bool {
        let k = identifier.entityIdentifierString
        return identifiers.contains { $0.entityIdentifierString == k }
    }
    public func contains(_ entity: Entity) -> Bool { contains(entity.id) }
}
extension EntityCollection: Collection {
    public typealias Element = Entity.ID
    public typealias Index = Int
    public typealias Indices = DefaultIndices<EntityCollection<Entity>>
    public typealias Iterator = IndexingIterator<EntityCollection<Entity>>
    public typealias SubSequence = Slice<EntityCollection<Entity>>
    public var startIndex: Int { identifiers.startIndex }
    public var endIndex: Int { identifiers.endIndex }
    public subscript(position: Int) -> Entity.ID { identifiers[position] }
    public func index(after i: Int) -> Int { i + 1 }
}
extension EntityCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral elements: Entity.ID...) { identifiers = elements }
}
extension EntityCollection: _IntentValue {
    public typealias ValueType = Entity
    public typealias UnwrappedType = EntityCollection<Entity>
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<EntityCollection<Entity>>() }
}

// ---------------------------------------------------------------- lugar

/// o lugar de um @Parameter de endereço (no macOS a Siri e o Atalhos o resolvem pelo CoreLocation)
extension CLPlacemark: _IntentValue {
    public typealias UnwrappedType = CLPlacemark
    public typealias ValueType = CLPlacemark
    public typealias Specification = EmptyResolverSpecification<CLPlacemark>
    public static var defaultResolverSpecification: EmptyResolverSpecification<CLPlacemark> { EmptyResolverSpecification() }
}
