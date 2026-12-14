// mOS — AppIntents (onda 6): os valores de sistema pessoa (IntentPerson), forma de pagamento (IntentPaymentMethod) e
// valor em dinheiro (IntentCurrencyAmount), com os @Parameter e @Property deles, e a codificação da imagem do
// DisplayRepresentation. As assinaturas são as do AppIntents.swiftinterface do SDK.
// Fora daqui: IntentCurrencyAmount.amount e o init(amount:currencyCode:) saem com outro nome mangled (o Decimal do
// Foundation Swift do mOS é um struct Swift, não o NSDecimal da Apple); os inits com resolvers:/optionsProvider: (o
// ResolverSpecificationBuilder ainda não existe aqui) e os de indexingKey (CoreSpotlight).

import Foundation

/// um String como LocalizedStringResource (a chave é o próprio texto)
func _aiTextoOnda6(_ s: String) -> LocalizedStringResource { LocalizedStringResource(String.LocalizationValue(s)) }

// ---------------------------------------------------------------- imagem do DisplayRepresentation: Codable

extension DisplayRepresentation.Image: Codable {
    enum _ChavesOnda6: String, CodingKey {
        case named, systemName, data, url, width, height, isTemplate
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _ChavesOnda6.self)
        let t = try c.decodeIfPresent(Bool.self, forKey: .isTemplate)
        if let n = try c.decodeIfPresent(String.self, forKey: .named) {
            self.init(named: n, isTemplate: t)
        } else if let n = try c.decodeIfPresent(String.self, forKey: .systemName) {
            self.init(systemName: n, isTemplate: t)
        } else if let d = try c.decodeIfPresent(Data.self, forKey: .data) {
            self.init(data: d, isTemplate: t)
        } else if let u = try c.decodeIfPresent(URL.self, forKey: .url) {
            if let w = try c.decodeIfPresent(Double.self, forKey: .width), let h = try c.decodeIfPresent(Double.self, forKey: .height) {
                self.init(url: u, width: w, height: h, isTemplate: t)
            } else {
                self.init(url: u, isTemplate: t)
            }
        } else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                                                                    debugDescription: "DisplayRepresentation.Image sem origem"))
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _ChavesOnda6.self)
        try c.encodeIfPresent(isTemplate, forKey: .isTemplate)
        switch source {
        case .named(let n): try c.encode(n, forKey: .named)
        case .systemName(let n): try c.encode(n, forKey: .systemName)
        case .data(let d): try c.encode(d, forKey: .data)
        case .url(let u, let w, let h):
            try c.encode(u, forKey: .url)
            try c.encodeIfPresent(w, forKey: .width)
            try c.encodeIfPresent(h, forKey: .height)
        }
    }
}

// ---------------------------------------------------------------- IntentPerson

public struct IntentPerson: Sendable {
    public var name: IntentPerson.Name
    public var isMe: Bool
    public var identifier: IntentPerson.Identifier
    public var handle: IntentPerson.Handle?
    public var aliases: [IntentPerson.Handle]
    public var image: DisplayRepresentation.Image?

    public init(identifier: IntentPerson.Identifier, name: IntentPerson.Name, handle: IntentPerson.Handle?,
                aliases: [IntentPerson.Handle] = [], isMe: Bool = false, image: DisplayRepresentation.Image? = nil) {
        self.identifier = identifier
        self.name = name
        self.handle = handle
        self.aliases = aliases
        self.isMe = isMe
        self.image = image
    }

    /// só o contato (telefone, e-mail...): sem nome nem identificador conhecidos
    public init(handle: IntentPerson.Handle) {
        self.init(identifier: .unknown, name: .unknown, handle: handle)
    }
}

extension IntentPerson {
    public enum ParameterMode: String {
        case contact
        case email
        case phone
        case emailOrPhone
    }

    public enum Identifier: Equatable, Hashable, Sendable {
        case contact(String)
        case applicationDefined(String)
        case unknown
    }

    public enum Name: Equatable, Sendable {
        case displayName(String)
        case components(PersonNameComponents)
        case unknown
    }

    public struct Handle: Equatable, Hashable, Sendable {
        public enum Value: Sendable, Equatable, Hashable {
            case phoneNumber(String)
            case emailAddress(String)
            case applicationDefined(String)
        }

        public enum Label: Sendable, Equatable, Hashable {
            case home
            case work
            case iPhone
            case mobile
            case main
            case homeFax
            case workFax
            case pager
            case other
            case school
            case custom(String)
        }

        public var value: IntentPerson.Handle.Value
        public var label: IntentPerson.Handle.Label

        public init(_ value: IntentPerson.Handle.Value, label: IntentPerson.Handle.Label = .other) {
            self.value = value
            self.label = label
        }
        public init(phoneNumber phoneNumberString: String, label: IntentPerson.Handle.Label = .other) {
            self.init(.phoneNumber(phoneNumberString), label: label)
        }
        public init(emailAddress emailAddressString: String, label: IntentPerson.Handle.Label = .other) {
            self.init(.emailAddress(emailAddressString), label: label)
        }
        public init(applicationDefined stringValue: String, label labelString: String? = nil) {
            self.init(.applicationDefined(stringValue), label: labelString.map { .custom($0) } ?? .other)
        }

        /// o texto do contato (o número, o endereço ou o valor do app)
        var _texto: String {
            switch value {
            case .phoneNumber(let s), .emailAddress(let s), .applicationDefined(let s): return s
            }
        }
    }
}

// ParameterMode é Equatable, Hashable e RawRepresentable pelo tipo cru (as conformidades derivadas)

extension IntentPerson: DisplayRepresentable {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Person" }

    /// o nome (por extenso ou formatado dos componentes); sem nome, o contato
    public var displayRepresentation: DisplayRepresentation {
        let contato = handle?._texto
        let titulo: String
        switch name {
        case .displayName(let s): titulo = s
        case .components(let c): titulo = c.formatted()
        case .unknown: titulo = contato ?? ""
        }
        let sub: LocalizedStringResource? = {
            if case .unknown = name { return nil }
            return contato.map(_aiTextoOnda6)
        }()
        return DisplayRepresentation(title: _aiTextoOnda6(titulo), subtitle: sub, image: image)
    }
}

extension IntentPerson: _IntentValue {
    public typealias Specification = EmptyResolverSpecification<IntentPerson>
    public typealias UnwrappedType = IntentPerson
    public typealias ValueType = IntentPerson
    public static var defaultResolverSpecification: EmptyResolverSpecification<IntentPerson> { EmptyResolverSpecification<IntentPerson>() }
}

extension IntentPerson: Codable, Equatable {}
extension IntentPerson.Name: Codable {}
extension IntentPerson.Identifier: Codable {}
extension IntentPerson.Handle: Codable {}
extension IntentPerson.Handle.Value: Codable {}
extension IntentPerson.Handle.Label: Codable {}

extension IntentParameter where Value.ValueType == IntentPerson {
    /// o tipo de contato que o parâmetro pede (o padrão é o contato inteiro)
    public final var parameterMode: IntentPerson.ParameterMode? { _extra as? IntentPerson.ParameterMode }

    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _extra = mode
    }

    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact,
                            requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = mode
    }

    public convenience init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil,
                            mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: defaultValue)
        _extra = mode
    }
}

extension EntityProperty where Value.ValueType == IntentPerson {
    public convenience init(title: LocalizedStringResource) { self.init(_mosTitle: title) }
}
extension EntityProperty where Value.ValueType == IntentPerson {
    public convenience init() { self.init(_mosTitle: "") }
}

// ---------------------------------------------------------------- IntentPaymentMethod

public struct IntentPaymentMethod: Sendable {
    let _tipo: IntentPaymentMethod.PaymentType
    let _nome: String?
    let _dica: String?
    let _icone: DisplayRepresentation.Image?

    public init(type: IntentPaymentMethod.PaymentType, name: LocalizedStringResource? = nil, identificationHint: String? = nil,
                icon: DisplayRepresentation.Image? = nil) {
        _tipo = type
        _nome = name.map { String(localized: $0) }
        _dica = identificationHint
        _icone = icon
    }

    public var paymentType: IntentPaymentMethod.PaymentType { _tipo }
    public var name: String? { _nome }
    public var icon: DisplayRepresentation.Image? { _icone }
    public var identificationHint: String? { _dica }
}

extension IntentPaymentMethod {
    public enum PaymentType: Sendable {
        case unknown
        case checking
        case savings
        case brokerage
        case debit
        case credit
        case prepaid
        case store
        case applePay

        var _nome: String {
            switch self {
            case .unknown: return "Unknown"
            case .checking: return "Checking"
            case .savings: return "Savings"
            case .brokerage: return "Brokerage"
            case .debit: return "Debit"
            case .credit: return "Credit"
            case .prepaid: return "Prepaid"
            case .store: return "Store"
            case .applePay: return "Apple Pay"
            }
        }
    }
}

// PaymentType é Equatable e Hashable sem declarar (enum sem valores associados)

extension IntentPaymentMethod: DisplayRepresentable {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Payment Method" }

    /// o nome que o app deu (ou o tipo), com a dica de identificação (final do cartão...) como subtítulo
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: _aiTextoOnda6(_nome ?? _tipo._nome), subtitle: _dica.map(_aiTextoOnda6), image: _icone)
    }
}

extension IntentPaymentMethod: _IntentValue {
    public typealias Specification = EmptyResolverSpecification<IntentPaymentMethod>
    public typealias UnwrappedType = IntentPaymentMethod
    public typealias ValueType = IntentPaymentMethod
    public static var defaultResolverSpecification: EmptyResolverSpecification<IntentPaymentMethod> {
        EmptyResolverSpecification<IntentPaymentMethod>()
    }
}

extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
    }
}
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
    }
    public convenience init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: defaultValue)
    }
}

extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    public convenience init(title: LocalizedStringResource) { self.init(_mosTitle: title) }
}
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    public convenience init() { self.init(_mosTitle: "") }
}

// ---------------------------------------------------------------- IntentCurrencyAmount

public struct IntentCurrencyAmount: Equatable, Hashable, @unchecked Sendable {
    public let amount: Decimal
    public let currencyCode: String
    public init(amount: Decimal, currencyCode: String) {
        self.amount = amount
        self.currencyCode = currencyCode
    }
}

extension IntentCurrencyAmount: DisplayRepresentable {
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Currency Amount" }
    /// o código ISO 4217 e o valor
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: _aiTextoOnda6("\(currencyCode) \(amount)"))
    }
}

extension IntentCurrencyAmount: _IntentValue {
    public typealias Specification = EmptyResolverSpecification<IntentCurrencyAmount>
    public typealias UnwrappedType = IntentCurrencyAmount
    public typealias ValueType = IntentCurrencyAmount
    public static var defaultResolverSpecification: EmptyResolverSpecification<IntentCurrencyAmount> {
        EmptyResolverSpecification<IntentCurrencyAmount>()
    }
}

/// as opções do parâmetro de dinheiro (as moedas aceitas e a faixa de valores)
struct _AIOpcoesMoedaOnda6 {
    let moedas: [String]
    let faixa: Any?
}

extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    /// as moedas aceitas que o app passou no init (nil: qualquer uma)
    public final var currencyCodes: [String]? {
        guard let o = _extra as? _AIOpcoesMoedaOnda6, !o.moedas.isEmpty else { return nil }
        return o.moedas
    }
    /// a faixa de valores que o app passou no init
    public final var inclusiveRange: IntentParameter<Value>.InclusiveRange<Decimal>? {
        (_extra as? _AIOpcoesMoedaOnda6)?.faixa as? IntentParameter<Value>.InclusiveRange<Decimal>
    }

    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            currencyCodes: _const [String] = [],
                            inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil,
                            requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _extra = _AIOpcoesMoedaOnda6(moedas: currencyCodes, faixa: inclusiveRange)
    }

    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [],
                            inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil,
                            requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: defaultValue)
        _extra = _AIOpcoesMoedaOnda6(moedas: currencyCodes, faixa: inclusiveRange)
    }

    public convenience init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil,
                            currencyCodes: _const [String] = [],
                            inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil,
                            requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: defaultValue)
        _extra = _AIOpcoesMoedaOnda6(moedas: currencyCodes, faixa: inclusiveRange)
    }
}

extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    public convenience init(title: LocalizedStringResource) { self.init(_mosTitle: title) }
}
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    public convenience init() { self.init(_mosTitle: "") }
}
