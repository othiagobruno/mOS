// mOS — AppIntents.framework (Swift, macOS 13): intents, entidades e atalhos que o app declara para a Siri, o Spotlight e
// o app Atalhos. As declarações seguem a interface pública da Apple (os nomes mangled, a ordem dos protocolos-base, os
// tipos associados e os padrões de cada requisito), para as conformidades que o app traz carregarem contra este módulo.
// O mOS não tem Siri, Atalhos nem o daemon que lê os metadados do app: nada chama perform() sozinho, a doação de um
// intent não vai a lugar nenhum e requestConfirmation() termina sem perguntar. O que o app executa por conta própria
// (callAsFunction, os valores dos @Parameter, IntentResult.result...) funciona como no macOS.
// tools/build-frameworks-objc.sh (swift-needs: Foundation)

@_exported import AppIntents
import Foundation
import UniformTypeIdentifiers

// ---------------------------------------------------------------- tipos que a Apple pôs no Foundation
// LocalizedStringResource e CustomLocalizedStringResourceConvertible são do Foundation do macOS 13, que o Foundation do
// mOS ainda não tem. Ficam aqui com @_originallyDefinedIn, que dá o nome mangled do Foundation
// (10Foundation23LocalizedStringResourceV); quando o Foundation do mOS ganhar o tipo, estes saem daqui.

@available(macOS 13.0, *)
@_originallyDefinedIn(module: "Foundation", macOS 13.0)
public struct LocalizedStringResource: Hashable, Sendable, ExpressibleByStringInterpolation, CustomStringConvertible {
    public var key: String
    public var table: String?
    public var locale: Locale
    public init(stringLiteral value: String) {
        key = value
        table = nil
        locale = .current
    }
    /// a interpolação vira o texto já montado (o macOS guarda os argumentos à parte para traduzir o formato)
    public init(stringInterpolation: DefaultStringInterpolation) {
        key = String(stringInterpolation: stringInterpolation)
        table = nil
        locale = .current
    }
    public init(_ key: String, table: String? = nil, locale: Locale = .current) {
        self.key = key
        self.table = table
        self.locale = locale
    }
    /// sem tabela de tradução carregada, o texto é a própria chave (o que o macOS mostra quando falta a tradução)
    public var description: String { key }
}

@available(macOS 13.0, *)
@_originallyDefinedIn(module: "Foundation", macOS 13.0)
public protocol CustomLocalizedStringResourceConvertible {
    var localizedStringResource: LocalizedStringResource { get }
}

// ---------------------------------------------------------------- protocolos-base

public protocol PersistentlyIdentifiable {
    static var persistentIdentifier: String { get }
}
extension PersistentlyIdentifiable {
    /// o nome do tipo, como o macOS usa quando o app não dá outro
    public static var persistentIdentifier: String { String(describing: Self.self) }
}

public protocol _SupportsAppDependencies {}

public protocol Resolver: Hashable, Sendable {
    associatedtype Input: _IntentValue
    associatedtype Output: _IntentValue
    func resolve(from input: Self.Input, context: IntentParameterContext<Self.Output>) async throws -> Self.Output?
}

public protocol ResolverSpecification: Hashable, Sendable, Sequence where Self.Element == any Resolver {
    associatedtype Output: _IntentValue
}

public protocol _IntentValue {
    associatedtype ValueType: _IntentValue = Self
    associatedtype UnwrappedType: _IntentValue = Self
    associatedtype Specification: ResolverSpecification
    static var defaultResolverSpecification: Self.Specification { get }
}

public protocol AnyIntentValue: Sendable {
    associatedtype Value: _IntentValue, Sendable
    var isOptional: Bool { get }
    var title: LocalizedStringResource { get }
}

public struct EmptyResolverSpecification<Value>: ResolverSpecification where Value: _IntentValue {
    public typealias Output = Value
    public typealias Element = any Resolver
    public typealias Iterator = IndexingIterator<[any Resolver]>
    public init() {}
    public func makeIterator() -> IndexingIterator<[any Resolver]> { [any Resolver]().makeIterator() }
    public static func == (a: EmptyResolverSpecification<Value>, b: EmptyResolverSpecification<Value>) -> Bool { true }
    public func hash(into hasher: inout Hasher) {}
}

/// o contexto que um Resolver recebe; no mOS ninguém resolve parâmetros pelo sistema
public struct IntentParameterContext<Value>: AnyIntentValue, @unchecked Sendable where Value: _IntentValue, Value: Sendable {
    public var isOptional: Bool { false }
    public var title: LocalizedStringResource { "" }
}

// ---------------------------------------------------------------- representação na tela

public struct TypeDisplayRepresentation: ExpressibleByStringLiteral, @unchecked Sendable {
    public var name: LocalizedStringResource
    public var numericFormat: LocalizedStringResource?
    public var synonyms: [LocalizedStringResource]
    public init(name: LocalizedStringResource, numericFormat: LocalizedStringResource? = nil) {
        self.name = name
        self.numericFormat = numericFormat
        synonyms = []
    }
    public init(name: LocalizedStringResource, numericFormat: LocalizedStringResource? = nil, synonyms: [LocalizedStringResource] = []) {
        self.name = name
        self.numericFormat = numericFormat
        self.synonyms = synonyms
    }
    public init(stringLiteral value: String) { self.init(name: LocalizedStringResource(stringLiteral: value)) }
}

public struct DisplayRepresentation: ExpressibleByStringLiteral, Equatable, @unchecked Sendable {
    public struct Image: Equatable, @unchecked Sendable {
        enum Source: Equatable {
            case named(String)
            case systemName(String)
            case data(Data)
            case url(URL, Double?, Double?)
        }
        let source: Source
        let isTemplate: Bool?
        public init(named name: String, isTemplate: Bool? = nil) { source = .named(name); self.isTemplate = isTemplate }
        public init(systemName name: String, isTemplate: Bool? = nil) { source = .systemName(name); self.isTemplate = isTemplate }
        public init(data: Data, isTemplate: Bool? = nil) { source = .data(data); self.isTemplate = isTemplate }
        public init(url: URL, isTemplate: Bool? = nil) { source = .url(url, nil, nil); self.isTemplate = isTemplate }
        public init(url: URL, width: Double, height: Double, isTemplate: Bool? = nil) {
            source = .url(url, width, height)
            self.isTemplate = isTemplate
        }
        public static func == (a: DisplayRepresentation.Image, b: DisplayRepresentation.Image) -> Bool {
            a.source == b.source && a.isTemplate == b.isTemplate
        }
    }

    public var title: LocalizedStringResource
    public var subtitle: LocalizedStringResource?
    public var image: DisplayRepresentation.Image?
    public var synonyms: [LocalizedStringResource]
    public init(title: LocalizedStringResource, subtitle: LocalizedStringResource? = nil, image: DisplayRepresentation.Image? = nil) {
        self.title = title
        self.subtitle = subtitle
        self.image = image
        synonyms = []
    }
    public init(title: LocalizedStringResource, subtitle: LocalizedStringResource? = nil, image: DisplayRepresentation.Image? = nil,
                synonyms: [LocalizedStringResource] = []) {
        self.title = title
        self.subtitle = subtitle
        self.image = image
        self.synonyms = synonyms
    }
    public init(stringLiteral value: String) { self.init(title: LocalizedStringResource(stringLiteral: value)) }
    public static func == (a: DisplayRepresentation, b: DisplayRepresentation) -> Bool {
        a.title == b.title && a.subtitle == b.subtitle && a.image == b.image && a.synonyms == b.synonyms
    }
}

public protocol TypeDisplayRepresentable {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { get }
}

public protocol InstanceDisplayRepresentable: CustomLocalizedStringResourceConvertible {
    var displayRepresentation: DisplayRepresentation { get }
}
extension InstanceDisplayRepresentable {
    public var localizedStringResource: LocalizedStringResource { displayRepresentation.title }
}

public protocol DisplayRepresentable: InstanceDisplayRepresentable, TypeDisplayRepresentable {}

public protocol CaseDisplayRepresentable: CustomLocalizedStringResourceConvertible, CaseIterable, Hashable {
    static var caseDisplayRepresentations: [Self: DisplayRepresentation] { get }
}
extension CaseDisplayRepresentable {
    public var localizedStringResource: LocalizedStringResource {
        Self.caseDisplayRepresentations[self]?.title ?? LocalizedStringResource(stringLiteral: String(describing: self))
    }
}
extension CaseDisplayRepresentable where Self: InstanceDisplayRepresentable {
    public var localizedStringResource: LocalizedStringResource { displayRepresentation.title }
}

public protocol StaticDisplayRepresentable: CaseDisplayRepresentable, TypeDisplayRepresentable {}

// ---------------------------------------------------------------- valores, enums e entidades

public protocol AppValue: PersistentlyIdentifiable, TypeDisplayRepresentable, _IntentValue, Sendable {}

public protocol AppEnum: AppValue, StaticDisplayRepresentable, RawRepresentable where Self.RawValue: LosslessStringConvertible {}
extension AppEnum {
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Self>() }
}

public protocol EntityIdentifierConvertible {
    var entityIdentifierString: String { get }
    static func entityIdentifier(for entityIdentifierString: String) -> Self?
}
extension EntityIdentifierConvertible where Self: LosslessStringConvertible {
    public var entityIdentifierString: String { description }
    public static func entityIdentifier(for entityIdentifierString: String) -> Self? { Self(entityIdentifierString) }
}
extension String: EntityIdentifierConvertible {}
extension Int: EntityIdentifierConvertible {}
extension UUID: EntityIdentifierConvertible {
    public var entityIdentifierString: String { uuidString }
    public static func entityIdentifier(for entityIdentifierString: String) -> UUID? { UUID(uuidString: entityIdentifierString) }
}

public protocol AppEntity: AppValue, DisplayRepresentable, Identifiable
    where Self == Self.ValueType, Self.ID: EntityIdentifierConvertible, Self.ID: Sendable {
    associatedtype DefaultQuery: EntityQuery where Self.ValueType == Self.DefaultQuery.Entity
    static var defaultQuery: Self.DefaultQuery { get }
}
extension AppEntity {
    public typealias Property = EntityProperty
    public static var defaultResolverSpecification: EmptyResolverSpecification<Self> { EmptyResolverSpecification<Self>() }
}

public protocol ResultsCollection<Result> {
    associatedtype Result: _IntentValue
    var promptLabel: LocalizedStringResource? { get }
    var usesIndexedCollation: Bool { get }
    var items: [Self.Result.ValueType] { get }
    static var empty: Self { get }
}
extension Array: ResultsCollection where Element: _IntentValue {
    public typealias Result = Element
    public var promptLabel: LocalizedStringResource? { nil }
    public var usesIndexedCollation: Bool { false }
    public var items: [Element.ValueType] { compactMap { $0 as? Element.ValueType } }
    public static var empty: [Element] { [] }
}

public protocol DynamicOptionsProvider: _SupportsAppDependencies {
    associatedtype Result: ResultsCollection
    associatedtype DefaultValue: _IntentValue = Self.Result.Result where Self.DefaultValue.ValueType == Self.Result.Result.ValueType
    func results() async throws -> Self.Result
    func defaultResult() async -> Self.DefaultValue?
}
extension DynamicOptionsProvider {
    public func defaultResult() async -> Self.DefaultValue? { nil }
}

public struct IntentExecutionTargets: OptionSet, Sendable, Hashable, Equatable {
    public var rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static var `default`: IntentExecutionTargets { IntentExecutionTargets(rawValue: 1) }
    public static var main: IntentExecutionTargets { IntentExecutionTargets(rawValue: 1) }
    public static var appIntentsExtension: IntentExecutionTargets { IntentExecutionTargets(rawValue: 2) }
    public static var widgetKitExtension: IntentExecutionTargets { IntentExecutionTargets(rawValue: 4) }
}

public protocol EntityQuery: DynamicOptionsProvider, PersistentlyIdentifiable, Sendable {
    associatedtype Entity: AppEntity = Self.Result.Result.ValueType where Self.Entity == Self.Result.Result
    associatedtype Result = [Self.Entity]
    typealias ExecutionTargets = IntentExecutionTargets
    static var allowedExecutionTargets: IntentExecutionTargets { get }
    init()
    func entities(for identifiers: [Self.Entity.ID]) async throws -> [Self.Entity]
    func suggestedEntities() async throws -> Self.Result
    func displayRepresentations(for identifiers: [Self.Entity.ID]) async throws -> [Self.Entity.ID: DisplayRepresentation]
}
extension EntityQuery {
    /// sem sugestões próprias, a coleção vazia (o macOS mostra a lista vazia)
    public func suggestedEntities() async throws -> Self.Result {
        guard let empty = ([Entity]() as Any) as? Self.Result else { throw AppIntentError.Unrecoverable }
        return empty
    }
    public func results() async throws -> Self.Result { try await suggestedEntities() }
    public static var allowedExecutionTargets: IntentExecutionTargets { .default }
    public func displayRepresentations(for identifiers: [Self.Entity.ID]) async throws -> [Self.Entity.ID: DisplayRepresentation] {
        var out: [Self.Entity.ID: DisplayRepresentation] = [:]
        for e in try await entities(for: identifiers) { out[e.id] = e.displayRepresentation }
        return out
    }
}

public protocol EntityStringQuery: EntityQuery {
    func entities(matching string: String) async throws -> Self.Result
}

// ---------------------------------------------------------------- erros

public struct AppIntentError: Error, CustomStringConvertible, Sendable {
    let reason: String
    public var description: String { reason }
    public static var Unrecoverable: AppIntentError { AppIntentError(reason: "unrecoverable") }
    public static var PermissionRequired: AppIntentError { AppIntentError(reason: "permission required") }
    public static var UserActionRequired: AppIntentError { AppIntentError(reason: "user action required") }
    public static var restartPerform: AppIntentError { AppIntentError(reason: "restart perform") }
}

// ---------------------------------------------------------------- intents

public enum IntentAuthenticationPolicy: Sendable {
    case alwaysAllowed
    case requiresAuthentication
    case requiresLocalDeviceAuthentication
}

public struct IntentModes: OptionSet, Hashable, Equatable, Sendable {
    public struct ForegroundMode: Hashable, Equatable, Sendable {
        let raw: Int
        public static var immediate: IntentModes.ForegroundMode { ForegroundMode(raw: 1) }
        public static var deferred: IntentModes.ForegroundMode { ForegroundMode(raw: 2) }
        public static var dynamic: IntentModes.ForegroundMode { ForegroundMode(raw: 4) }
    }
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static func foreground(_ foregroundMode: IntentModes.ForegroundMode) -> IntentModes { IntentModes(rawValue: foregroundMode.raw << 1) }
    public static var background: IntentModes { IntentModes(rawValue: 1) }
    public static var foreground: IntentModes { .foreground(.immediate) }
}

public struct IntentDescription: ExpressibleByStringLiteral, Sendable {
    public var descriptionText: LocalizedStringResource
    public var categoryName: LocalizedStringResource?
    public var searchKeywords: [LocalizedStringResource]
    public var resultValueName: LocalizedStringResource?
    public init(_ descriptionText: LocalizedStringResource, categoryName: LocalizedStringResource? = nil, searchKeywords: [LocalizedStringResource] = []) {
        self.descriptionText = descriptionText
        self.categoryName = categoryName
        self.searchKeywords = searchKeywords
        resultValueName = nil
    }
    public init(_ descriptionText: LocalizedStringResource, categoryName: LocalizedStringResource? = nil, searchKeywords: [LocalizedStringResource] = [],
                resultValueName: LocalizedStringResource?) {
        self.descriptionText = descriptionText
        self.categoryName = categoryName
        self.searchKeywords = searchKeywords
        self.resultValueName = resultValueName
    }
    public init(stringLiteral value: String) { self.init(LocalizedStringResource(stringLiteral: value)) }
}

public struct IntentDialog: ExpressibleByStringLiteral, Sendable {
    public var full: LocalizedStringResource
    public var supporting: LocalizedStringResource?
    public var systemImageName: String?
    public init(_ string: LocalizedStringResource) { full = string }
    public init(full: LocalizedStringResource, supporting: LocalizedStringResource) { self.full = full; self.supporting = supporting }
    public init(full: LocalizedStringResource, systemImageName: String) { self.full = full; self.systemImageName = systemImageName }
    public init(full: LocalizedStringResource, supporting: LocalizedStringResource, systemImageName: String) {
        self.full = full
        self.supporting = supporting
        self.systemImageName = systemImageName
    }
    public init(stringLiteral value: String) { full = LocalizedStringResource(stringLiteral: value) }
}

public protocol IntentResult: Sendable {
    associatedtype Value: _IntentValue = Never
    associatedtype Snippet = Never
    associatedtype Dialog = Never
    var value: Self.Value? { get }
    associatedtype OpensAppIntent: AppIntent = Never
}

public protocol ReturnsValue<Value>: IntentResult {}
public protocol OpensIntent: IntentResult {}
public protocol ProvidesDialog: IntentResult {}

public struct IntentResultContainer<Value, OpensAppIntent, Snippet, Dialog>: IntentResult, @unchecked Sendable
    where Value: _IntentValue, OpensAppIntent: AppIntent {
    public var value: Value?
    public var dialog: IntentDialog?
    public var opensIntent: OpensAppIntent?
    public var activityIdentifier: String?
}
extension IntentResultContainer: ReturnsValue {}
extension IntentResultContainer: OpensIntent {}
extension IntentResultContainer: ProvidesDialog where Dialog == IntentDialog {}

extension IntentResult {
    public static func result() -> Self where Self == IntentResultContainer<Never, Never, Never, Never> {
        IntentResultContainer(value: nil, dialog: nil, opensIntent: nil, activityIdentifier: nil)
    }
    public static func result<Value>(value: Value) -> Self where Self == IntentResultContainer<Value, Never, Never, Never>, Value: _IntentValue {
        IntentResultContainer(value: value, dialog: nil, opensIntent: nil, activityIdentifier: nil)
    }
    public static func result(dialog: IntentDialog) -> Self where Self == IntentResultContainer<Never, Never, Never, IntentDialog> {
        IntentResultContainer(value: nil, dialog: dialog, opensIntent: nil, activityIdentifier: nil)
    }
    public static func result<Value>(value: Value, dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Value, Never, Never, IntentDialog>, Value: _IntentValue {
        IntentResultContainer(value: value, dialog: dialog, opensIntent: nil, activityIdentifier: nil)
    }
    @_disfavoredOverload
    public static func result<OpensAppIntent>(opensIntent: OpensAppIntent) -> Self
        where Self == IntentResultContainer<Never, OpensAppIntent, Never, Never>, OpensAppIntent: AppIntent {
        IntentResultContainer(value: nil, dialog: nil, opensIntent: opensIntent, activityIdentifier: nil)
    }
}

public protocol ParameterSummary {
    associatedtype Intent: AppIntent
}

public struct ParameterSummaryString<Intent>: ExpressibleByStringInterpolation where Intent: AppIntent {
    public struct StringInterpolation: StringInterpolationProtocol {
        var text = ""
        public init(literalCapacity: Int, interpolationCount: Int) { text.reserveCapacity(literalCapacity) }
        public mutating func appendLiteral(_ literal: String) { text += literal }
        public mutating func appendInterpolation<ValueType, Subject>(_ subject: Subject)
            where ValueType: _IntentValue, ValueType: Sendable, Subject: KeyPath<Intent, IntentParameter<ValueType>> {
            text += "${\(subject)}"
        }
    }
    let text: String
    public init(_ value: String) { text = value }
    public init(stringLiteral value: String) { text = value }
    public init(stringInterpolation: ParameterSummaryString<Intent>.StringInterpolation) { text = stringInterpolation.text }
}

public struct IntentParameterSummary<Intent>: ParameterSummary where Intent: AppIntent {
    @resultBuilder
    public enum ParameterKeyPathsBuilder {
        public static func buildExpression<ValueType>(_ expression: KeyPath<Intent, IntentParameter<ValueType>>) -> PartialKeyPath<Intent>
            where ValueType: _IntentValue, ValueType: Sendable {
            expression
        }
        public static func buildBlock(_ blocks: PartialKeyPath<Intent>...) -> [PartialKeyPath<Intent>] { blocks }
    }
    let string: ParameterSummaryString<Intent>?
    let table: String?
    let keyPaths: [PartialKeyPath<Intent>]
    public init(_ string: ParameterSummaryString<Intent>, table: String? = nil,
                @IntentParameterSummary<Intent>.ParameterKeyPathsBuilder _ additionalParameterKeyPaths: () -> [PartialKeyPath<Intent>]) {
        self.string = string
        self.table = table
        keyPaths = additionalParameterKeyPaths()
    }
    public init(_ string: ParameterSummaryString<Intent>, table: String? = nil) {
        self.string = string
        self.table = table
        keyPaths = []
    }
    public init(@IntentParameterSummary<Intent>.ParameterKeyPathsBuilder _ additionalParameterKeyPaths: () -> [PartialKeyPath<Intent>]) {
        string = nil
        table = nil
        keyPaths = additionalParameterKeyPaths()
    }
    public init() {
        string = nil
        table = nil
        keyPaths = []
    }
}

public protocol AppIntent: PersistentlyIdentifiable, _SupportsAppDependencies, Sendable {
    associatedtype PerformResult: IntentResult
    static var title: LocalizedStringResource { get }
    static var openAppWhenRun: Bool { get }
    static var supportedModes: IntentModes { get }
    static var authenticationPolicy: IntentAuthenticationPolicy { get }
    static var isDiscoverable: Bool { get }
    static var allowedExecutionTargets: IntentExecutionTargets { get }
    associatedtype SummaryContent: ParameterSummary
    static var parameterSummary: Self.SummaryContent { get }
    static var description: IntentDescription? { get }
    func perform() async throws -> Self.PerformResult
    init()
}
extension AppIntent {
    public typealias ExecutionTargets = IntentExecutionTargets
    public typealias Parameter = IntentParameter
    public typealias Summary = IntentParameterSummary<Self>
}
extension AppIntent {
    public static var openAppWhenRun: Bool { false }
    public static var authenticationPolicy: IntentAuthenticationPolicy { .alwaysAllowed }
    public static var description: IntentDescription? { nil }
    public static var persistentIdentifier: String { String(describing: Self.self) }
    public static var parameterSummary: some ParameterSummary { IntentParameterSummary<Self>() }
    public static var isDiscoverable: Bool { true }
    public static var allowedExecutionTargets: IntentExecutionTargets { .default }
    public static var supportedModes: IntentModes { openAppWhenRun ? .foreground : .background }
}
extension AppIntent {
    /// sem a Siri e o Atalhos não há a quem perguntar: segue como se o usuário confirmasse
    public func requestConfirmation() async throws {}
    public func callAsFunction(donate donateOnCompletion: Bool = true) async throws -> Self.PerformResult.Value where Self.PerformResult: ReturnsValue {
        guard let v = try await perform().value else { throw AppIntentError.Unrecoverable }
        return v
    }
    public func callAsFunction(donate donateOnCompletion: Bool = true) async throws where Self.PerformResult.Value == Never {
        _ = try await perform()
    }
}

// ---------------------------------------------------------------- Never como valor e intent padrão

extension Never: _IntentValue, ParameterSummary {
    public typealias Intent = Never
    public typealias Specification = EmptyResolverSpecification<Never>
    public typealias UnwrappedType = Never
    public typealias ValueType = Never
    public static var defaultResolverSpecification: EmptyResolverSpecification<Never> { EmptyResolverSpecification<Never>() }
}
extension Never: AppIntent {
    public static var title: LocalizedStringResource { "" }
    public init() { fatalError("Never não tem valor") }
    public func perform() async throws -> IntentResultContainer<Never, Never, Never, Never> { switch self {} }
}
extension Never: IntentResult {
    public var value: Never? { switch self {} }
}

// ---------------------------------------------------------------- valores padrão do Swift e do Foundation

extension Optional: _IntentValue where Wrapped: _IntentValue {
    public typealias ValueType = Wrapped.ValueType
    public typealias UnwrappedType = Wrapped.UnwrappedType
    public typealias Specification = Wrapped.UnwrappedType.Specification
    public static var defaultResolverSpecification: Wrapped.UnwrappedType.Specification { Wrapped.UnwrappedType.defaultResolverSpecification }
}
extension Array: _IntentValue where Element: _IntentValue {
    public typealias ValueType = Element.ValueType
    public typealias UnwrappedType = [Element.UnwrappedType]
    public typealias Specification = EmptyResolverSpecification<[Element.UnwrappedType]>
    public static var defaultResolverSpecification: EmptyResolverSpecification<[Element.UnwrappedType]> { EmptyResolverSpecification() }
}
extension String: _IntentValue {
    public typealias UnwrappedType = String
    public typealias ValueType = String
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<String>() }
}
extension Bool: _IntentValue {
    public typealias UnwrappedType = Bool
    public typealias ValueType = Bool
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Bool>() }
}
extension Int: _IntentValue {
    public typealias UnwrappedType = Int
    public typealias ValueType = Int
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Int>() }
}
extension Double: _IntentValue {
    public typealias UnwrappedType = Double
    public typealias ValueType = Double
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Double>() }
}
extension Date: _IntentValue {
    public typealias UnwrappedType = Date
    public typealias ValueType = Date
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Date>() }
}
extension URL: _IntentValue {
    public typealias UnwrappedType = URL
    public typealias ValueType = URL
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<URL>() }
}

extension Bool {
    public struct IntentDisplayName {
        public let `true`: LocalizedStringResource
        public let `false`: LocalizedStringResource
        public init(true: LocalizedStringResource, false: LocalizedStringResource) {
            self.true = `true`
            self.false = `false`
        }
    }
}

// ---------------------------------------------------------------- @Parameter e @Property

public enum InputConnectionBehavior {
    case `default`
    case never
    case connectToPreviousIntentResult
}

@propertyWrapper
public final class IntentParameter<Value>: @unchecked Sendable where Value: _IntentValue, Value: Sendable {
    public final let defaultValue: Value.UnwrappedType?
    public final let title: LocalizedStringResource
    final var _description: LocalizedStringResource?
    final var _value: Value?
    final var _displayName: Bool.IntentDisplayName?
    /// as opções de cada tipo (inputOptions do texto, controlStyle dos números, tipos aceitos do arquivo)
    final var _extra: Any?

    init(title: LocalizedStringResource, description: LocalizedStringResource?, defaultValue: Value.UnwrappedType?) {
        self.title = title
        _description = description
        self.defaultValue = defaultValue
    }
    public init() {
        title = ""
        defaultValue = nil
    }
    public final var isOptional: Bool { Value.self != Value.UnwrappedType.self }
    public final var projectedValue: IntentParameter<Value> { self }
    /// o valor que o app gravou; sem ele, o padrão; um parâmetro obrigatório sem valor nem padrão é o erro que o macOS
    /// usa para pedir o valor ao usuário (aqui não há quem peça)
    public final var wrappedValue: Value {
        get {
            if let v = _value { return v }
            if let d = defaultValue as? Value { return d }
            if let none = (Optional<Value.UnwrappedType>.none as Any) as? Value { return none }
            fatalError("AppIntents: o parâmetro \"\(title.key)\" não tem valor (no macOS a Siri pediria ao usuário)")
        }
        set { _value = newValue }
    }
    public final func needsValueError(_ dialog: IntentDialog? = nil) -> AppIntentError { .UserActionRequired }
}

extension IntentParameter where Value.ValueType == Bool {
    public final var displayName: Bool.IntentDisplayName? {
        get { _displayName }
        set { _displayName = newValue }
    }
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _displayName = displayName
    }
}

extension IntentParameter where Value.ValueType: AppEnum {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default,
                            supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title: title, description: description, defaultValue: defaultValue)
    }
}

extension String {
    public struct IntentInputOptions {
        public enum KeyboardType: Hashable {
            case `default`
            case asciiCapable
            case numbersAndPunctuation
            case URL
            case numberPad
        }
        public enum CapitalizationType: Hashable {
            case none
            case words
            case sentences
            case allCharacters
        }
        public var keyboardType: String.IntentInputOptions.KeyboardType
        public var capitalizationType: String.IntentInputOptions.CapitalizationType
        public var multiline: Bool
        public var autocorrect: Bool
        public var smartQuotes: Bool
        public var smartDashes: Bool
        public init(keyboardType: _const String.IntentInputOptions.KeyboardType = .asciiCapable,
                    capitalizationType: _const String.IntentInputOptions.CapitalizationType = .sentences, multiline: _const Bool = false,
                    autocorrect: _const Bool = true, smartQuotes: _const Bool = true, smartDashes: _const Bool = true) {
            self.keyboardType = keyboardType
            self.capitalizationType = capitalizationType
            self.multiline = multiline
            self.autocorrect = autocorrect
            self.smartQuotes = smartQuotes
            self.smartDashes = smartDashes
        }
    }
}

extension IntentParameter where Value.ValueType == String {
    public final var inputOptions: String.IntentInputOptions? { _extra as? String.IntentInputOptions }
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = inputOptions
    }
}

extension IntentParameter {
    public enum IntControlStyle: Hashable {
        case stepper
        case field
    }
    public enum DoubleControlStyle: Hashable {
        case stepper
        case field
        case slider
    }
    public typealias InclusiveRange<Bound> = (lowerBound: Bound, upperBound: Bound) where Bound: Comparable
}

extension IntentParameter where Value.ValueType == Int {
    public final var controlStyle: IntentParameter<Value>.IntControlStyle { (_extra as? IntControlStyle) ?? .stepper }
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper,
                            inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = controlStyle
    }
}

extension IntentParameter where Value.ValueType == Double {
    public final var controlStyle: IntentParameter<Value>.DoubleControlStyle { (_extra as? DoubleControlStyle) ?? .stepper }
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper,
                            inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = controlStyle
    }
}

extension IntentParameter where Value.ValueType == IntentFile {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil,
                            supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = supportedContentTypes
    }
}

extension IntentParameter where Value.ValueType: AppEntity {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
    }
}
extension IntentParameter where Value.ValueType: AppEntity {
    @_disfavoredOverload
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
    }
}

extension IntentParameter: AnyIntentValue {}

@propertyWrapper
public final class EntityProperty<Value>: AnyIntentValue, @unchecked Sendable where Value: _IntentValue, Value: Sendable {
    final var _title: LocalizedStringResource
    final var _value: Value?
    public final var title: LocalizedStringResource {
        get { _title }
        set { _title = newValue }
    }
    public final var isOptional: Bool { Value.self != Value.UnwrappedType.self }
    public init() { _title = "" }
    init(title: LocalizedStringResource) { _title = title }
    public final var projectedValue: EntityProperty<Value> { self }
    public final var wrappedValue: Value {
        get {
            if let v = _value { return v }
            if let none = (Optional<Value.UnwrappedType>.none as Any) as? Value { return none }
            fatalError("AppIntents: a propriedade \"\(_title.key)\" da entidade não tem valor")
        }
        set { _value = newValue }
    }
}
extension EntityProperty: CustomStringConvertible {
    public final var description: String { _value.map { "\($0)" } ?? "nil" }
}
extension EntityProperty where Value.ValueType == String {
    public convenience init(title: LocalizedStringResource) { self.init(title: title) }
}
extension EntityProperty where Value.ValueType == Date {
    public convenience init(title: LocalizedStringResource) { self.init(title: title) }
}

// ---------------------------------------------------------------- arquivos

public struct IntentFile: Sendable {
    public enum IntentFileError: Error, CustomNSError {
        case failedToLoadData
        case failedToLoadFile
        public static var errorDomain: String { "AppIntents.IntentFile.IntentFileError" }
        public var errorCode: Int { self == .failedToLoadData ? 0 : 1 }
        public var errorUserInfo: [String: Any] { [:] }
    }
    let _data: Data?
    public let filename: String
    public let fileURL: URL?
    public let type: UTType?
    public var removedOnCompletion: Bool = false
    /// os bytes do arquivo; um IntentFile de URL lê o arquivo na hora, como no macOS
    public var data: Data {
        if let d = _data { return d }
        if let u = fileURL, let d = try? Data(contentsOf: u) { return d }
        return Data()
    }
    public init(data: Data, filename: String, type: UTType? = nil) {
        _data = data
        self.filename = filename
        fileURL = nil
        self.type = type
    }
    public init(fileURL: URL, filename: String? = nil, type: UTType? = nil) {
        _data = nil
        self.filename = filename ?? fileURL.lastPathComponent
        self.fileURL = fileURL
        self.type = type
    }
}
extension IntentFile: Equatable, Hashable {
    public static func == (a: IntentFile, b: IntentFile) -> Bool {
        a.filename == b.filename && a.fileURL == b.fileURL && a._data == b._data
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(filename)
        hasher.combine(fileURL)
    }
}
extension IntentFile: DisplayRepresentable {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "File" }
    public var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: LocalizedStringResource(filename)) }
}
extension IntentFile: _IntentValue {
    public typealias UnwrappedType = IntentFile
    public typealias ValueType = IntentFile
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<IntentFile>() }
}

// ---------------------------------------------------------------- intents de sistema

public protocol SystemIntent: AppIntent {}

public protocol OpenIntent: SystemIntent {
    associatedtype Value: AppValue
    var target: Self.Value { get set }
}
extension OpenIntent {
    public static var openAppWhenRun: Bool { true }
}

// ---------------------------------------------------------------- atalhos do app

public enum AppShortcutPhraseToken {
    case applicationName
}

public struct AppShortcutPhrase<Intent>: ExpressibleByStringInterpolation where Intent: AppIntent {
    public struct StringInterpolation: StringInterpolationProtocol {
        var text = ""
        public init(literalCapacity: Int, interpolationCount: Int) { text.reserveCapacity(literalCapacity) }
        public mutating func appendLiteral(_ literal: String) { text += literal }
        public mutating func appendInterpolation(_ token: AppShortcutPhraseToken) { text += "${applicationName}" }
        public mutating func appendInterpolation<Value, Subject>(_ subject: Subject)
            where Value: _IntentValue, Value: Sendable, Subject: KeyPath<Intent, IntentParameter<Value>> {
            text += "${\(subject)}"
        }
    }
    let text: String
    public init(_ value: String) { text = value }
    public init(stringLiteral value: String) { text = value }
    public init(stringInterpolation: AppShortcutPhrase<Intent>.StringInterpolation) { text = stringInterpolation.text }
}

public struct AppShortcut {
    let intentType: Any.Type
    let phrases: [String]
    let shortTitle: LocalizedStringResource?
    let systemImageName: String?
    public init<Intent>(intent: Intent, phrases: [AppShortcutPhrase<Intent>], shortTitle: LocalizedStringResource? = nil,
                        systemImageName: _const String? = nil) where Intent: AppIntent {
        intentType = Intent.self
        self.phrases = phrases.map { $0.text }
        self.shortTitle = shortTitle
        self.systemImageName = systemImageName
    }
    public init<Intent>(intent: Intent, phrases: [AppShortcutPhrase<Intent>], shortTitle: LocalizedStringResource,
                        systemImageName: _const String) where Intent: AppIntent {
        intentType = Intent.self
        self.phrases = phrases.map { $0.text }
        self.shortTitle = shortTitle
        self.systemImageName = systemImageName
    }
}

@resultBuilder
public enum AppShortcutsBuilder {
    @_disfavoredOverload public static func buildExpression(_ component: AppShortcut) -> AppShortcut { component }
    @_disfavoredOverload public static func buildBlock(_ components: AppShortcut...) -> [AppShortcut] { components }
}
extension AppShortcutsBuilder {
    public static func buildExpression(_ component: AppShortcut) -> [AppShortcut] { [component] }
    public static func buildBlock(_ components: [AppShortcut]...) -> [AppShortcut] { components.flatMap { $0 } }
    public static func buildBlock() -> [AppShortcut] { [] }
    public static func buildOptional(_ appShortcuts: [AppShortcut]?) -> [AppShortcut] { appShortcuts ?? [] }
}

public enum ShortcutTileColor {
    case red, orange, tangerine, yellow, lime, teal, lightBlue, blue, navy, grape, purple, pink, grayBlue, grayGreen, grayBrown
}
extension ShortcutTileColor: Sendable {}

public protocol AppShortcutsProvider: Sendable {
    @AppShortcutsBuilder static var appShortcuts: [AppShortcut] { get }
    static var shortcutTileColor: ShortcutTileColor { get }
}
extension AppShortcutsProvider {
    public static var shortcutTileColor: ShortcutTileColor { .blue }
    /// o app pede para o sistema reler os atalhos; no mOS não há quem os leia
    public static func updateAppShortcutParameters() {}
}

public protocol WidgetConfigurationIntent: AppIntent {}

public protocol CustomIntentMigratedAppIntent: AppIntent {
    static var intentClassName: String { get }
}
extension CustomIntentMigratedAppIntent {
    /// o intent migrado do SiriKit mantém o nome da classe antiga como identificador
    public static var persistentIdentifier: String { intentClassName }
}
