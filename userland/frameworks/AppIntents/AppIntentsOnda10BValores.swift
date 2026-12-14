// mOS — AppIntents, onda 10: o estado do valor de um @Parameter (valueState) e os pedidos de valor, de escolha e de
// confirmação feitos pelo próprio parâmetro; os valores de união (AppUnionValue); o critério de busca por texto
// (StringSearchCriteria); o Codable do @Property; o estilo da imagem do DisplayRepresentation; e os erros
// predefinidos do AppIntentError. O mOS não tem a Siri nem o Atalhos para perguntar nada ao usuário: os pedidos terminam
// com o erro que o macOS dá quando não há como pedir (needsValueError/needsDisambiguationError) e a confirmação segue
// como o requestConfirmation() do AppIntent (AppIntents.swift).

import Foundation

// ---------------------------------------------------------------- o estado e os pedidos de um @Parameter

extension IntentParameter {
    /// se o app (ou quem rodou o intent) gravou um valor no parâmetro; o padrão do @Parameter não conta (o enum
    /// ValueState vem da interface, AppIntentsOnda9Parametros.swift)
    public final var valueState: IntentParameter<Value>.ValueState {
        if let v = _value { return .set(v) }
        return .unset
    }
}

extension IntentParameter {
    /// o nome do parâmetro nos erros
    final var _mosNomeOnda10: String { String(localized: title) }

    /// sem a Siri nem o Atalhos não há a quem pedir o valor: devolve o que já foi gravado ou dá o erro que o macOS dá
    /// quando não pode perguntar
    public final func requestValue(_ dialog: IntentDialog? = nil) async throws -> Value.ValueType {
        if let v = _value, let vt = (v as Any) as? Value.ValueType { return vt }
        throw needsValueError(dialog)
    }

    /// com um item só não há o que escolher; com vários, ninguém pode escolher por aqui
    public final func requestDisambiguation(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil) async throws -> Value.ValueType {
        if itemsToDisambiguate.count == 1 { return itemsToDisambiguate[0] }
        throw needsDisambiguationError(among: itemsToDisambiguate, dialog: dialog)
    }

    /// como o requestConfirmation() do AppIntent no mOS: sem quem pergunte, segue como confirmado
    public final func requestConfirmation(for itemToConfirm: Value.ValueType, dialog: IntentDialog? = nil) async throws -> Bool { true }

    public final func needsDisambiguationError(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil) -> AppIntentError {
        AppIntentError(reason: "needs disambiguation among \(itemsToDisambiguate.count) values for parameter \"\(_mosNomeOnda10)\""
                       + (dialog.map { ": " + String(localized: $0.full) } ?? ""))
    }

    /// a forma antiga (síncrona): o erro que o perform() lança para o sistema pedir o valor
    @available(*, deprecated, message: "Use `requestValue(_:)` or `needsValueError(_:)` instead")
    public final func requestValue(_ dialog: IntentDialog? = nil) -> any Error { needsValueError(dialog) }
}

// ---------------------------------------------------------------- valores de união

public protocol AppUnionValue: TypeDisplayRepresentable {
    associatedtype Cases: AppUnionValueCasesProviding where Self == Self.Cases.UnionValue
    static var caseDisplayRepresentations: [Self.Cases: DisplayRepresentation] { get }
}

extension AppUnionValue {
    /// o nome do tipo, como o macOS mostra quando o app não dá outro
    public static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(name: LocalizedStringResource(stringLiteral: String(describing: Self.self)))
    }
    /// cada caso pelo valor bruto, quando o app não dá outra representação
    public static var caseDisplayRepresentations: [Self.Cases: DisplayRepresentation] {
        var r: [Self.Cases: DisplayRepresentation] = [:]
        for c in Self.Cases.allCases {
            r[c] = DisplayRepresentation(title: LocalizedStringResource(stringLiteral: String(describing: c.rawValue)))
        }
        return r
    }
}

public protocol AppUnionValueCasesProviding: AppEnum {
    associatedtype UnionValue: AppUnionValue where Self == Self.UnionValue.Cases
}

extension AppUnionValueCasesProviding {
    /// os casos se apresentam como o valor de união a que pertencem
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { UnionValue.typeDisplayRepresentation }
    public static var caseDisplayRepresentations: [Self: DisplayRepresentation] { UnionValue.caseDisplayRepresentations }
}

extension IntentParameter where Value.ValueType: AppUnionValue {
    /// as duas partes de um parâmetro de união que o resumo do parâmetro pode mostrar: o caso escolhido e o valor dele
    public enum AppUnionValueComponent {
        case type
        case value
    }
    public final var type: IntentParameter<Value>.AppUnionValueComponent { .type }
    public final var value: IntentParameter<Value>.AppUnionValueComponent { .value }
}

extension IntentParameter.AppUnionValueComponent: Hashable {}

// ---------------------------------------------------------------- critério de busca

public protocol SearchCriteria: _IntentValue, Hashable, Sendable {
    associatedtype SearchScopes = Void
}

public struct StringSearchCriteria: SearchCriteria, Sendable {
    public typealias SearchScopes = [StringSearchScope]
    public typealias UnwrappedType = StringSearchCriteria
    public typealias ValueType = StringSearchCriteria
    public var term: String
    public init(term: String) { self.term = term }
    public static func == (a: StringSearchCriteria, b: StringSearchCriteria) -> Bool { a.term == b.term }
    public func hash(into hasher: inout Hasher) { hasher.combine(term) }
}

extension StringSearchCriteria {
    public static var defaultResolverSpecification: some ResolverSpecification {
        EmptyResolverSpecification<StringSearchCriteria>()
    }
}

/// o texto que o usuário digitou vira o termo da busca
public struct StringSearchCriteriaFromStringResolverSpecificification: Resolver {
    public typealias Input = String
    public typealias Output = StringSearchCriteria
    public func resolve(from input: String, context: IntentParameterContext<StringSearchCriteria>) async throws -> StringSearchCriteria? {
        StringSearchCriteria(term: input)
    }
    public static func == (a: StringSearchCriteriaFromStringResolverSpecificification, b: StringSearchCriteriaFromStringResolverSpecificification) -> Bool { true }
    public func hash(into hasher: inout Hasher) {}
}

extension IntentParameter where Value.ValueType == StringSearchCriteria {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
extension IntentParameter where Value.ValueType == StringSearchCriteria {
    public convenience init(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}

// ---------------------------------------------------------------- Codable do @Property

extension EntityProperty: Codable where Value: Decodable, Value: Encodable {
    /// só o valor vai no arquivo (o título e as opções vêm da declaração da entidade)
    public convenience init(from decoder: any Decoder) throws {
        self.init(_mosTitle: "")
        let c = try decoder.singleValueContainer()
        if !c.decodeNil() { _value = try c.decode(Value.self) }
    }
    public final func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        if let v = _value { try c.encode(v) } else { try c.encodeNil() }
    }
}

// ---------------------------------------------------------------- imagem do DisplayRepresentation

extension DisplayRepresentation.Image {
    /// como a imagem aparece ao lado do título: no quadro normal ou recortada em círculo (fotos de pessoas)
    public struct DisplayStyle: Equatable, Sendable {
        let _circular: Bool
        public static var circular: DisplayRepresentation.Image.DisplayStyle { DisplayStyle(_circular: true) }
        public static var `default`: DisplayRepresentation.Image.DisplayStyle { DisplayStyle(_circular: false) }
        public static func == (a: DisplayRepresentation.Image.DisplayStyle, b: DisplayRepresentation.Image.DisplayStyle) -> Bool {
            a._circular == b._circular
        }
    }
    public init(named name: String, isTemplate: Bool? = nil, displayStyle: DisplayRepresentation.Image.DisplayStyle) {
        self.init(named: name, isTemplate: isTemplate)
        _estilo = displayStyle
    }
    public init(data: Data, isTemplate: Bool? = nil, displayStyle: DisplayRepresentation.Image.DisplayStyle) {
        self.init(data: data, isTemplate: isTemplate)
        _estilo = displayStyle
    }
    public init(url: URL, isTemplate: Bool? = nil, displayStyle: DisplayRepresentation.Image.DisplayStyle) {
        self.init(url: url, isTemplate: isTemplate)
        _estilo = displayStyle
    }
    public init(url: URL, width: Double, height: Double, isTemplate: Bool? = nil, displayStyle: DisplayRepresentation.Image.DisplayStyle) {
        self.init(url: url, width: width, height: height, isTemplate: isTemplate)
        _estilo = displayStyle
    }
}

extension DisplayRepresentation {
    /// a imagem que o app carrega quando alguém vai mostrar a representação (no mOS, quem lê a imagem chama o
    /// carregador)
    public init(title: LocalizedStringResource, subtitle: LocalizedStringResource? = nil, synonyms: [LocalizedStringResource] = [],
                image: @escaping @Sendable () async throws -> DisplayRepresentation.Image?) {
        self.init(title: title, subtitle: subtitle, image: nil, synonyms: synonyms)
        _imagemAssincrona = image
    }
}

// ---------------------------------------------------------------- erros

public protocol CustomAppIntentErrorConvertible {
    var appIntentError: AppIntentError { get }
}

extension AppIntentError {
    public init(wrapping error: some (Error & CustomLocalizedStringResourceConvertible)) {
        let r = error.localizedStringResource
        self.init(reason: String(localized: r), _recurso: r)
    }
    public init(wrapping convertible: some CustomAppIntentErrorConvertible) {
        self = convertible.appIntentError
    }
    public init(description: LocalizedStringResource) {
        self.init(reason: String(localized: description), _recurso: description)
    }
    /// o erro predefinido (o mesmo código, para o ==) com o texto que o app quer mostrar
    public init(predefinedError: AppIntentError, description: LocalizedStringResource) {
        self.init(reason: String(localized: description), _recurso: description, _codigo: predefinedError._codigo ?? predefinedError.reason)
    }
    static func _mosPredefinido(_ codigo: String, _ texto: String) -> AppIntentError {
        AppIntentError(reason: texto, _recurso: nil, _codigo: codigo)
    }
}

extension AppIntentError: CustomLocalizedStringResourceConvertible {
    public var localizedStringResource: LocalizedStringResource {
        _recurso ?? LocalizedStringResource(stringLiteral: reason)
    }
}

extension AppIntentError {
    public enum UserActionRequired {
        public static let signin: AppIntentError = ._mosPredefinido("UserActionRequired.signin", "Sign in to continue.")
        public static let accountSetup: AppIntentError = ._mosPredefinido("UserActionRequired.accountSetup", "Set up an account to continue.")
        public static let confirmation: AppIntentError = ._mosPredefinido("UserActionRequired.confirmation", "Confirmation is required to continue.")
    }
}

extension AppIntentError {
    public enum PermissionRequired {
        public static let siri: AppIntentError = ._mosPredefinido("PermissionRequired.siri", "Siri permission is required.")
        public static let localNetwork: AppIntentError = ._mosPredefinido("PermissionRequired.localNetwork", "Local network permission is required.")
        public static let bluetooth: AppIntentError = ._mosPredefinido("PermissionRequired.bluetooth", "Bluetooth permission is required.")
        public static let photos: AppIntentError = ._mosPredefinido("PermissionRequired.photos", "Photos permission is required.")
        public static let contacts: AppIntentError = ._mosPredefinido("PermissionRequired.contacts", "Contacts permission is required.")
        public static func location(precise: Bool = false) -> AppIntentError {
            precise ? ._mosPredefinido("PermissionRequired.location.precise", "Precise location permission is required.")
                    : ._mosPredefinido("PermissionRequired.location", "Location permission is required.")
        }
    }
}

extension AppIntentError {
    public enum Unrecoverable {
        public static let networkFailure: AppIntentError = ._mosPredefinido("Unrecoverable.networkFailure", "A network error occurred.")
        public static let partialFailure: AppIntentError = ._mosPredefinido("Unrecoverable.partialFailure", "The action only partially completed.")
        public static let notAllowed: AppIntentError = ._mosPredefinido("Unrecoverable.notAllowed", "This action is not allowed.")
        @available(*, deprecated, message: "Prefer throwing an AppIntentError with a clear description")
        public static let unknown: AppIntentError = ._mosPredefinido("Unrecoverable.unknown", "An unknown error occurred.")
        public static let unsupportedOnDevice: AppIntentError = ._mosPredefinido("Unrecoverable.unsupportedOnDevice", "This action is not supported on this device.")
        public static let featureCurrentlyRestricted: AppIntentError = ._mosPredefinido("Unrecoverable.featureCurrentlyRestricted", "This feature is currently restricted.")
        public static let entityNotFound: AppIntentError = ._mosPredefinido("Unrecoverable.entityNotFound", "The item could not be found.")
    }
}

extension AppIntentError: Equatable {
    /// dois erros predefinidos são iguais pelo código; os outros, pelo texto
    public static func == (lhs: AppIntentError, rhs: AppIntentError) -> Bool {
        (lhs._codigo ?? lhs.reason) == (rhs._codigo ?? rhs.reason)
    }
}
