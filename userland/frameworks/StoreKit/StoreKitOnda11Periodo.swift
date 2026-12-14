// mOS — StoreKit 2, onda 11: períodos de assinatura (constantes, calendário, formatação), opções de compra, a
// assinatura de oferta promocional, os textos dos erros (LocalizedError) e as partes do JWS em VerificationResult.
// Os nomes e as assinaturas são os do StoreKit.swiftinterface do SDK; o código é do mOS.

import Foundation

// ---------------------------------------------------------------- SubscriptionPeriod
/// texto ISO 8601 que não é um período ("P1M", "P2W"...)
struct _SKPeriodoInvalido: Error {
    let texto: String
}

extension Product.SubscriptionPeriod {
    @usableFromInline
    init(from8601String string: String) throws {
        guard let p = Product.SubscriptionPeriod(iso: string) else { throw _SKPeriodoInvalido(texto: string) }
        self = p
    }

    public static var weekly: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .week, value: 1) }
    public static var monthly: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .month, value: 1) }
    public static var yearly: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .year, value: 1) }
    public static var everyThreeDays: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .day, value: 3) }
    public static var everyTwoWeeks: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .week, value: 2) }
    public static var everyTwoMonths: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .month, value: 2) }
    public static var everyThreeMonths: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .month, value: 3) }
    public static var everySixMonths: Product.SubscriptionPeriod { Product.SubscriptionPeriod(unit: .month, value: 6) }

    /// o intervalo do período a partir da data (calendário gregoriano)
    public func dateRange(referenceDate: Date = .now) -> Range<Date> {
        let fim = Calendar(identifier: .gregorian).date(byAdding: unit.calendarComponent, value: value, to: referenceDate)
            ?? referenceDate
        return referenceDate..<max(fim, referenceDate)
    }

    /// o período como duração (segundos do intervalo a partir da data), no formato pedido
    public func formatted<S>(_ format: S, referenceDate: Date = .now) -> S.FormatOutput
        where S: FormatStyle, S.FormatInput == Duration {
        let r = dateRange(referenceDate: referenceDate)
        let s = r.upperBound.timeIntervalSince(r.lowerBound)
        return format.format(Duration.seconds(Int64(s.rounded())))
    }
}

extension Product.SubscriptionPeriod: CustomDebugStringConvertible {
    public var debugDescription: String { "\(value) \(unit.debugDescription)" }
}

extension Product.SubscriptionPeriod.Unit {
    /// o componente do calendário de uma unidade (semana: semana do mês, como o DateComponents do StoreKit)
    @usableFromInline
    var dynamicCalendarComponent: Calendar.Component {
        switch self {
        case .day: return .day
        case .week: return .weekOfMonth
        case .month: return .month
        case .year: return .year
        }
    }

    @usableFromInline
    var calendarComponent: Calendar.Component { dynamicCalendarComponent }

    var _skOrdem: Int {
        switch self {
        case .day: return 0
        case .week: return 1
        case .month: return 2
        case .year: return 3
        }
    }

    public func formatted<S>(_ format: S) -> S.FormatOutput
        where S: Foundation.FormatStyle, S.FormatInput == Product.SubscriptionPeriod.Unit {
        format.format(self)
    }

    /// o nome da unidade no locale (português ou inglês; outras línguas caem no inglês)
    public struct FormatStyle: Foundation.FormatStyle {
        public typealias FormatInput = Product.SubscriptionPeriod.Unit
        public typealias FormatOutput = String

        var localeID: String

        init(locale: Locale) { localeID = locale.identifier }

        public func format(_ value: Product.SubscriptionPeriod.Unit) -> String {
            let pt = localeID.hasPrefix("pt")
            switch value {
            case .day: return pt ? "Dia" : "Day"
            case .week: return pt ? "Semana" : "Week"
            case .month: return pt ? "Mês" : "Month"
            case .year: return pt ? "Ano" : "Year"
            }
        }

        public func locale(_ locale: Locale) -> Product.SubscriptionPeriod.Unit.FormatStyle {
            Product.SubscriptionPeriod.Unit.FormatStyle(locale: locale)
        }

        enum CodingKeys: String, CodingKey { case locale }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(localeID, forKey: .locale)
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            localeID = try c.decode(String.self, forKey: .locale)
        }
    }
}

extension Product.SubscriptionPeriod.Unit: Comparable {
    public static func < (lhs: Product.SubscriptionPeriod.Unit, rhs: Product.SubscriptionPeriod.Unit) -> Bool {
        lhs._skOrdem < rhs._skOrdem
    }
}

extension Product {
    /// o nome da unidade de período no locale de preço do produto
    public var subscriptionPeriodUnitFormatStyle: Product.SubscriptionPeriod.Unit.FormatStyle {
        Product.SubscriptionPeriod.Unit.FormatStyle(locale: priceLocaleInternal)
    }
}

extension DateComponents {
    /// o período como componentes de data (semana: semana do mês)
    public init(subscriptionPeriod period: Product.SubscriptionPeriod) {
        self.init()
        setValue(period.value, for: period.unit.dynamicCalendarComponent)
    }
}

// ---------------------------------------------------------------- opções de compra
extension Product.SubscriptionOffer {
    /// a assinatura do servidor do app para uma oferta promocional
    public struct Signature: Equatable, Hashable, Sendable {
        public var keyID: String
        public var nonce: UUID
        public var timestamp: Int
        public var signature: Data

        public init(keyID: String, nonce: UUID, timestamp: Int, signature: Data) {
            self.keyID = keyID
            self.nonce = nonce
            self.timestamp = timestamp
            self.signature = signature
        }
    }
}

extension Product.PurchaseOption {
    @usableFromInline
    static func custom(key: String, value: BackingValue) -> Product.PurchaseOption {
        Product.PurchaseOption(key: key, value: value)
    }

    public static func custom(key: String, value: Double) -> Product.PurchaseOption {
        Product.PurchaseOption(key: key, value: .number(value))
    }

    public static func custom(key: String, value: Bool) -> Product.PurchaseOption {
        Product.PurchaseOption(key: key, value: .bool(value))
    }

    public static func billingPlanType(_ type: Product.SubscriptionInfo.BillingPlanType) -> Product.PurchaseOption {
        Product.PurchaseOption(key: "billingPlanType", value: .string(type.rawValue))
    }

    public static func winBackOffer(_ offer: Product.SubscriptionOffer) -> Product.PurchaseOption {
        Product.PurchaseOption(key: "winBackOfferId", value: .string(offer.id ?? ""))
    }

    /// a compra continua ou não se a loja do usuário mudar; sem App Store a compra nunca chega a esse ponto
    @preconcurrency
    public static func onStorefrontChange(shouldContinuePurchase: @escaping @Sendable (Storefront) -> Bool) -> Product.PurchaseOption {
        Product.PurchaseOption(key: "onStorefrontChange", value: .bool(true))
    }

    public static func promotionalOffer(offerID: String, signature: Product.SubscriptionOffer.Signature) -> Product.PurchaseOption {
        promotionalOffer(offerID: offerID, keyID: signature.keyID, nonce: signature.nonce, signature: signature.signature,
                         timestamp: signature.timestamp)
    }

    public static func promotionalOffer(_ offerID: String, compactJWS: String) -> [Product.PurchaseOption] {
        [
            .custom(key: "adHocOfferId", value: offerID),
            .custom(key: "adHocSignature", value: Data(compactJWS.utf8).base64EncodedString()),
        ]
    }

    public static func introductoryOfferEligibility(compactJWS: String) -> Product.PurchaseOption {
        .custom(key: "introOfferEligibilityParam", value: compactJWS)
    }
}

extension Product.PurchaseOption: CustomDebugStringConvertible {
    /// "chave": valor, como no macOS
    public var debugDescription: String { "\"\(key)\": \(value.jsonText)" }
}

// ---------------------------------------------------------------- textos dos erros
extension StoreKitError {
    public var failureReason: String? {
        switch self {
        case .unknown, .systemError: return "Ocorreu um erro inesperado."
        case .userCancelled: return "O pedido foi cancelado."
        case .networkError: return "A App Store não respondeu."
        case .notAvailableInStorefront: return "O item não é vendido na loja da conta."
        case .notEntitled: return "O app não tem o direito necessário para esta operação."
        case .unsupported: return "Este dispositivo não oferece esta operação."
        case .invalidPresentationContext: return "Não há uma janela válida para mostrar o pedido."
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .networkError: return "Verifique a conexão com a internet e tente de novo."
        case .invalidPresentationContext: return "Mostre o pedido a partir de uma janela visível."
        default: return nil
        }
    }
}

extension Product.PurchaseError {
    public var failureReason: String? {
        switch self {
        case .invalidQuantity: return "A quantidade pedida não é válida."
        case .productUnavailable: return "O produto não está disponível."
        case .purchaseNotAllowed: return "Compras não são permitidas nesta conta."
        case .ineligibleForOffer: return "A conta não pode usar esta oferta."
        case .invalidOfferIdentifier: return "O identificador da oferta não é válido."
        case .invalidOfferPrice: return "O preço da oferta não é válido."
        case .invalidOfferSignature: return "A assinatura da oferta não é válida."
        case .missingOfferParameters: return "Faltam parâmetros da oferta."
        case .paymentMethodBindingConfigurationRequired: return "É preciso vincular um meio de pagamento antes da compra."
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .invalidQuantity: return "Escolha outra quantidade e tente de novo."
        case .productUnavailable, .purchaseNotAllowed: return nil
        case .ineligibleForOffer: return "Compre sem a oferta."
        case .invalidOfferIdentifier, .invalidOfferPrice, .invalidOfferSignature, .missingOfferParameters:
            return "Confira a configuração da oferta e tente de novo."
        case .paymentMethodBindingConfigurationRequired: return "Vincule um meio de pagamento e tente de novo."
        }
    }
}

extension Transaction.RefundRequestError {
    public var failureReason: String? {
        switch self {
        case .duplicateRequest: return "Já existe um pedido de reembolso para esta compra."
        case .failed: return "A App Store não concluiu o pedido."
        case .ineligible: return "Esta compra não pode ser reembolsada."
        }
    }

    public var recoverySuggestion: String? {
        switch self {
        case .failed: return "Tente de novo mais tarde."
        case .duplicateRequest, .ineligible: return nil
        }
    }
}

extension VerificationResult.VerificationError {
    public var failureReason: String? {
        switch self {
        case .revokedCertificate: return "O certificado da assinatura foi revogado."
        case .invalidCertificateChain: return "A cadeia de certificados não é válida."
        case .invalidDeviceVerification: return "Os dados não foram assinados para este dispositivo."
        case .invalidEncoding: return "Os dados assinados estão malformados."
        case .invalidSignature: return "A assinatura não confere com os dados."
        case .missingRequiredProperties: return "Faltam campos obrigatórios nos dados assinados."
        }
    }

    public var recoverySuggestion: String? { nil }
}

// ---------------------------------------------------------------- partes do JWS (cabeçalho.payload.assinatura)
/// base64url sem padding → bytes
func _skBase64URL(_ s: Substring) -> Data {
    var t = s.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
    while t.count % 4 != 0 { t += "=" }
    return Data(base64Encoded: t) ?? Data()
}

func _skPartesJWS(_ jws: String) -> [Substring] {
    let p = jws.split(separator: ".", omittingEmptySubsequences: false)
    return p.count == 3 ? p : ["", "", ""]
}

/// os bytes que a assinatura cobre: "cabeçalho.payload" em ASCII
func _skDadosAssinados(_ jws: String) -> Data {
    let p = _skPartesJWS(jws)
    return p[0].isEmpty ? Data() : Data((p[0] + "." + p[1]).utf8)
}

extension VerificationResult where SignedType == Transaction {
    public var headerData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[0]) }
    public var signatureData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[2]) }
    public var signedData: Data { _skDadosAssinados(unsafePayloadValue.jws) }
    public var signedDate: Date { unsafePayloadValue.signedDate }
    public var deviceVerification: Data { unsafePayloadValue.deviceVerification }
    public var deviceVerificationNonce: UUID { unsafePayloadValue.deviceVerificationNonce }
}

extension VerificationResult where SignedType == Product.SubscriptionInfo.RenewalInfo {
    public var headerData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[0]) }
    public var payloadData: Data { unsafePayloadValue.jsonRepresentation }
    public var signatureData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[2]) }
    public var signedData: Data { _skDadosAssinados(unsafePayloadValue.jws) }
    public var signedDate: Date { unsafePayloadValue.signedDate }
    public var deviceVerification: Data { unsafePayloadValue.deviceVerification }
    public var deviceVerificationNonce: UUID { unsafePayloadValue.deviceVerificationNonce }
}

extension VerificationResult where SignedType == AppTransaction {
    public var jwsRepresentation: String { unsafePayloadValue.jws }
    public var headerData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[0]) }
    public var payloadData: Data { unsafePayloadValue.jsonRepresentation }
    public var signatureData: Data { _skBase64URL(_skPartesJWS(unsafePayloadValue.jws)[2]) }
    public var signedData: Data { _skDadosAssinados(unsafePayloadValue.jws) }
    public var signedDate: Date { unsafePayloadValue.signedDate }
    public var deviceVerification: Data { unsafePayloadValue.deviceVerification }
    public var deviceVerificationNonce: UUID { unsafePayloadValue.deviceVerificationNonce }
}
