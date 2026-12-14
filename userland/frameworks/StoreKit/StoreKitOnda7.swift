// mOS — StoreKit 2, onda 7: o que faltava do StoreKit.swiftinterface do SDK em volta dos tipos de StoreKit.swift
// (mesmo módulo). Os nomes e as assinaturas são os da Apple, para os nomes mangled ($s8StoreKit…) saírem iguais;
// o código é do mOS.
//
// Sem App Store no mOS, como em StoreKit.swift: nada aqui fabrica compra, assinatura nem mensagem da loja.
//   - Os tipos novos (AdvancedCommerceInfo, CommitmentInfo, PricingTerms, BundledSubscription...) só nascem do
//     payload JSON (BackingValue) de um Transaction, RenewalInfo ou Product; as chaves são as do payload JWS da App
//     Store Server API e as que o próprio swiftinterface mostra nos corpos inlinable (bundleProductId,
//     bundleSubscriptionGroupIdentifier, appTransactionId, storeType, originalPlatform, attributes...).
//   - As sequências de atualização (Status.updates, Status.all, AppTransaction.all, Message.messages) terminam sem
//     nenhum elemento, como Transaction.updates em StoreKit.swift.
//   - AppStore.ageRatingCode e AppStore.deviceVerificationID são nil: sem conta da App Store, o valor não existe.
// Os rawValue das constantes foram lidos do StoreKit.framework do macOS (getters chamados por ctypes).
// Fora daqui: os membros do tipo Decimal (price, renewalPrice, estimatedTax, taxRate, amount...): o Decimal do
// Foundation Swift do mOS é um struct Swift e o da Apple é o NSDecimal do C (So9NSDecimala), o nome mangled não
// bateria — a mesma razão de StoreKit.swift não ter Product.price. Também Locale.Currency (currency) e os
// armazenamentos internos @usableFromInline (backing, *Storage), que dependem de mexer nos tipos de StoreKit.swift.

import Foundation

// ---------------------------------------------------------------- leitura do payload (internas)
extension BackingValue {
    var arrayValue: [BackingValue] {
        if case .array(let a) = self { return a }
        return []
    }
    var uuid: UUID? { string.flatMap { UUID(uuidString: $0) } }
    /// os bytes em base64 (deviceVerification)
    var base64Data: Data? { string.flatMap { Data(base64Encoded: $0) } }
}

/// o UUID todo zero que o StoreKit devolve quando o payload não traz o campo
private let _skZeroUUID = UUID(uuid: (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0))

private func _skPeriod(_ v: BackingValue) -> Product.SubscriptionPeriod? {
    v.string.flatMap { Product.SubscriptionPeriod(iso: $0) }
}

// ---------------------------------------------------------------- constantes novas dos tipos existentes
extension Product.ProductType {
    public static let freeSubscription = Product.ProductType(rawValue: "Free Subscription")

    public var localizedDescription: String {
        switch self {
        case .consumable: return "Consumível"
        case .nonConsumable: return "Não consumível"
        case .nonRenewable: return "Assinatura não renovável"
        case .autoRenewable: return "Assinatura renovável"
        case .freeSubscription: return "Assinatura gratuita"
        case .subscriptionSuite: return "Pacote de assinaturas"
        case .subscriptionBundle: return "Conjunto de assinaturas"
        default: return rawValue
        }
    }
}

extension Product.SubscriptionOffer.OfferType {

    public var localizedDescription: String {
        switch self {
        case .introductory: return "Oferta introdutória"
        case .promotional: return "Oferta promocional"
        case .winBack: return "Oferta de retorno"
        default: return rawValue
        }
    }
}

extension Product.SubscriptionOffer.PaymentMode {
    public var localizedDescription: String {
        switch self {
        case .freeTrial: return "Teste gratuito"
        case .payAsYouGo: return "Pagamento por período"
        case .payUpFront: return "Pagamento adiantado"
        default: return rawValue
        }
    }
}

extension Product.SubscriptionInfo.RenewalState {
    public var localizedDescription: String {
        switch self {
        case .subscribed: return "Assinado"
        case .expired: return "Expirado"
        case .inBillingRetryPeriod: return "Em nova tentativa de cobrança"
        case .inGracePeriod: return "Em período de carência"
        case .revoked: return "Revogado"
        default: return String(rawValue)
        }
    }
}

extension Transaction.OfferType {
    public var localizedDescription: String {
        switch self {
        case .introductory: return "Oferta introdutória"
        case .promotional: return "Oferta promocional"
        case .code: return "Código de oferta"
        case .winBack: return "Oferta de retorno"
        default: return String(rawValue)
        }
    }
}

extension Transaction.RevocationReason {
    public static var upgradedToBundle: Transaction.RevocationReason { Transaction.RevocationReason(rawValue: 2) }

    public var localizedDescription: String {
        switch self {
        case .developerIssue: return "Problema do desenvolvedor"
        case .upgradedToBundle: return "Substituída por um conjunto de assinaturas"
        default: return "Outro motivo"
        }
    }
}

extension Transaction.OwnershipType {
    public static var assigned: Transaction.OwnershipType { Transaction.OwnershipType(rawValue: "ASSIGNED") }

    public var localizedDescription: String {
        switch self {
        case .purchased: return "Comprado"
        case .familyShared: return "Compartilhado pela família"
        case .assigned: return "Atribuído"
        default: return rawValue
        }
    }
}

extension Transaction.Offer.PaymentMode {
    public static var oneTime: Transaction.Offer.PaymentMode { Transaction.Offer.PaymentMode(rawValue: "ONE_TIME") }
}

// ---------------------------------------------------------------- AppStore
extension AppStore {
    public struct Platform: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let iOS = Platform(rawValue: "iOS")
        public static let macOS = Platform(rawValue: "macOS")
        public static let tvOS = Platform(rawValue: "tvOS")
        public static let visionOS = Platform(rawValue: "visionOS")
        public static let watchOS = Platform(rawValue: "watchOS")
        public static let unknown = Platform(rawValue: "unknown")
        public static var managed: Platform { Platform(rawValue: "MANAGED") }
    }

    /// a classificação etária vem da conta da App Store, que o mOS não tem
    public static var ageRatingCode: Int? { get async { nil } }

    /// o identificador de verificação do dispositivo é dado pela App Store; sem ela, nil
    public static var deviceVerificationID: UUID? { nil }
}

// ---------------------------------------------------------------- Transaction
extension Transaction {
    public struct RevocationType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let familyRevocation = RevocationType(rawValue: "FAMILY_REVOKE")
        public static let fullRefund = RevocationType(rawValue: "REFUND_FULL")
        public static let proratedRefund = RevocationType(rawValue: "REFUND_PRORATED")
        public static var assignmentRevocation: RevocationType { RevocationType(rawValue: "ASSIGNMENT_REVOKE") }
    }

    public struct CommitmentInfo: Equatable, Hashable, Sendable {
        public let billingPeriodNumber: UInt64
        public let totalBillingPeriods: UInt64
        public let expirationDate: Date
        let backing: BackingValue

        init(backing b: BackingValue) {
            backing = b
            billingPeriodNumber = b["billingPeriodNumber"].uint64 ?? 0
            totalBillingPeriods = b["totalBillingPeriods"].uint64 ?? 0
            expirationDate = b["expirationDate"].date ?? Date(timeIntervalSince1970: 0)
        }
    }

    public struct AdvancedCommerceInfo: Equatable, Hashable, @unchecked Sendable {
        public struct Item: Equatable, Hashable, @unchecked Sendable {
            public struct Details: Equatable, Hashable, @unchecked Sendable {
                public let sku: String
                public let displayName: String
                public let description: String
                public let offer: Transaction.AdvancedCommerceInfo.Offer?
                public let partners: [Transaction.AdvancedCommerceInfo.Partner]
                let backing: BackingValue

                init(backing b: BackingValue) {
                    backing = b
                    sku = b["SKU"].string ?? b["sku"].string ?? ""
                    displayName = b["displayName"].string ?? ""
                    description = b["description"].string ?? ""
                    offer = b["offer"].isNil ? nil : Offer(backing: b["offer"])
                    partners = b["partners"].arrayValue.map { Partner(backing: $0) }
                }
            }
            public let details: Transaction.AdvancedCommerceInfo.Item.Details
            public let refunds: [Transaction.AdvancedCommerceInfo.Refund]?
            public let revocationDate: Date?

            init(backing b: BackingValue) {
                details = Details(backing: b)
                refunds = b["refunds"].isNil ? nil : b["refunds"].arrayValue.map { Refund(backing: $0) }
                revocationDate = b["revocationDate"].date
            }
        }

        public struct Partner: Equatable, Hashable, Sendable {
            public let id: String
            public let name: String?

            init(backing b: BackingValue) {
                id = b["id"].string ?? ""
                name = b["name"].string
            }
        }

        public struct Offer: Equatable, Hashable, @unchecked Sendable {
            public struct Reason: Equatable, Hashable, RawRepresentable, Sendable {
                public let rawValue: String
                public init(rawValue: String) { self.rawValue = rawValue }
                public static let acquisition = Reason(rawValue: "ACQUISITION")
                public static let retention = Reason(rawValue: "RETENTION")
                public static let winBack = Reason(rawValue: "WIN_BACK")
            }
            public let period: Product.SubscriptionPeriod
            public let periodCount: Int
            public let reason: Transaction.AdvancedCommerceInfo.Offer.Reason
            let backing: BackingValue

            init(backing b: BackingValue) {
                backing = b
                period = _skPeriod(b["period"]) ?? Product.SubscriptionPeriod(unit: .day, value: 0)
                periodCount = b["periodCount"].int ?? 1
                reason = Reason(rawValue: b["reason"].string ?? "")
            }
        }

        public struct Refund: Equatable, Hashable, Sendable {
            public struct Reason: Equatable, Hashable, RawRepresentable, Sendable {
                public let rawValue: String
                public init(rawValue: String) { self.rawValue = rawValue }
                public static let legal = Reason(rawValue: "LEGAL")
                public static let modifyItems = Reason(rawValue: "MODIFY_ITEMS_REFUND")
                public static let unintended = Reason(rawValue: "UNINTENDED_PURCHASE")
                public static let unfulfilled = Reason(rawValue: "FULFILLMENT_ISSUE")
                public static let unsatisfied = Reason(rawValue: "UNSATISFIED_WITH_PURCHASE")
                public static let other = Reason(rawValue: "OTHER")
            }
            public struct RefundType: Equatable, Hashable, RawRepresentable, Sendable {
                public let rawValue: String
                public init(rawValue: String) { self.rawValue = rawValue }
                public static let custom = RefundType(rawValue: "CUSTOM")
                public static let proRated = RefundType(rawValue: "PRORATED")
                public static let full = RefundType(rawValue: "FULL")
            }
            public let reason: Transaction.AdvancedCommerceInfo.Refund.Reason
            public let type: Transaction.AdvancedCommerceInfo.Refund.RefundType
            public let date: Date
            let backing: BackingValue

            init(backing b: BackingValue) {
                backing = b
                reason = Reason(rawValue: b["refundReason"].string ?? b["reason"].string ?? "OTHER")
                type = RefundType(rawValue: b["refundType"].string ?? b["type"].string ?? "FULL")
                date = b["refundDate"].date ?? b["date"].date ?? Date(timeIntervalSince1970: 0)
            }
        }

        public let requestReferenceID: String
        public let taxCode: String
        public let description: String?
        public let displayName: String?
        public let period: Product.SubscriptionPeriod?
        public let items: [Transaction.AdvancedCommerceInfo.Item]
        let backing: BackingValue

        init(backing b: BackingValue) {
            backing = b
            requestReferenceID = b["requestReferenceId"].string ?? ""
            taxCode = b["taxCode"].string ?? ""
            description = b["description"].string
            displayName = b["displayName"].string
            period = _skPeriod(b["period"])
            items = b["items"].arrayValue.map { Item(backing: $0) }
        }
    }

    public var advancedCommerceInfo: Transaction.AdvancedCommerceInfo? {
        let a = backing["advancedCommerceInfo"]
        return a.isNil ? nil : AdvancedCommerceInfo(backing: a)
    }
    public var billingPlanType: Product.SubscriptionInfo.BillingPlanType? {
        backing["billingPlanType"].string.map { Product.SubscriptionInfo.BillingPlanType(rawValue: $0) }
    }
    public var commitmentInfo: Transaction.CommitmentInfo? {
        let c = backing["commitmentInfo"]
        return c.isNil ? nil : CommitmentInfo(backing: c)
    }
    public var revocationType: Transaction.RevocationType? {
        revocationTypeStringRepresentation.map { RevocationType(rawValue: $0) }
    }
    public var revocationTypeStringRepresentation: String? { backing["revocationType"].string }
    public var offerPaymentModeStringRepresentation: String? { backing["offerDiscountType"].string }
    public var offerPeriodStringRepresentation: String? { backing["offerPeriod"].string }
    public var environmentStringRepresentation: String { backing["environment"].string ?? "Production" }
    public var reasonStringRepresentation: String { backing["transactionReason"].string ?? "PURCHASE" }
    public var storefrontCountryCode: String { backing["storefront"].string ?? "" }
    public var storefront: Storefront {
        Storefront(backing: .dictionary([
            "id": backing["storefrontId"].isNil ? .string("") : backing["storefrontId"],
            "countryCode": .string(storefrontCountryCode),
        ]))
    }
    public var currencyCode: String? { backing["currency"].string }
    public var bundleProductID: String? { backing["bundleProductId"].string }
    public var bundleSubscriptionGroupID: String? { backing["bundleSubscriptionGroupIdentifier"].string }
    public var previousOriginalTransactionID: UInt64? { backing["previousOriginalTransactionId"].uint64 }
    public var bundleTransactionID: String? { backing["bundleTransactionId"].string }
    public var bundleOriginalTransactionID: String? { backing["bundleOriginalTransactionId"].string }
    public var appTransactionID: String { backing["appTransactionId"].string ?? "" }
    public var deviceVerification: Data { backing["deviceVerification"].base64Data ?? Data() }
    public var deviceVerificationNonce: UUID { backing["deviceVerificationNonce"].uuid ?? _skZeroUUID }

    /// as transações do produto: sem loja, nenhuma
    public static func all(for productID: String) -> Transaction.Transactions { Transactions(items: []) }
    public static func currentEntitlements(for productID: String) -> Transaction.Transactions { Transactions(items: []) }
}

// ---------------------------------------------------------------- AppTransaction
extension AppTransaction: CustomDebugStringConvertible {
    public struct StoreType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let consumer = StoreType(rawValue: "CONSUMER")
        public static let education = StoreType(rawValue: "EDUCATION")
        public static let enterprise = StoreType(rawValue: "ENTERPRISE")
    }

    public struct AppTransactions: AsyncSequence, Sendable {
        public typealias Element = VerificationResult<AppTransaction>
        public struct AsyncIterator: AsyncIteratorProtocol {
            /// a App Store nunca manda transação do app ao mOS
            public mutating func next() async -> VerificationResult<AppTransaction>? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var all: AppTransactions { AppTransactions() }

    public var appID: UInt64? { backing["appId"].uint64 }
    public var appVersionID: UInt64? { backing["appVersionId"].uint64 }
    public var appTransactionID: String { backing["appTransactionId"].string ?? "" }
    public var originalPlatformStringRepresentation: String { backing["originalPlatform"].string ?? "iOS" }
    public var originalPlatform: AppStore.Platform { AppStore.Platform(rawValue: originalPlatformStringRepresentation) }
    public var storeTypeStringRepresentation: String { backing["storeType"].string ?? "CONSUMER" }
    public var storeType: AppTransaction.StoreType { StoreType(rawValue: storeTypeStringRepresentation) }
    public var preorderDate: Date? { backing["preorderDate"].date }
    public var revocationDate: Date? { backing["revocationDate"].date }
    public var signedDate: Date { backing["signedDate"].date ?? originalPurchaseDate }
    public var deviceVerification: Data { backing["deviceVerification"].base64Data ?? Data() }
    public var deviceVerificationNonce: UUID { backing["deviceVerificationNonce"].uuid ?? _skZeroUUID }
    public var debugDescription: String { backing.jsonText }
}

// ---------------------------------------------------------------- Product
extension Product: CustomDebugStringConvertible {
    public var debugDescription: String { backing.jsonText }

    public var latestTransaction: VerificationResult<Transaction>? {
        get async { await Transaction.latest(for: id) }
    }
    public var currentEntitlement: VerificationResult<Transaction>? {
        get async { await Transaction.currentEntitlement(for: id) }
    }
    public var currentEntitlements: Transaction.Transactions { Transaction.currentEntitlements(for: id) }
}

extension Product.SubscriptionInfo {
    public typealias BillingPeriod = Product.SubscriptionPeriod

    public struct BillingPlanType: Equatable, Hashable, RawRepresentable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let monthly = BillingPlanType(rawValue: "MONTHLY")
        public static let upFront = BillingPlanType(rawValue: "BILLED_UPFRONT")
    }

    public struct CommitmentInfo: Hashable, @unchecked Sendable {
        public let displayPrice: String
        public let period: Product.SubscriptionPeriod
        let backing: BackingValue

        init(backing b: BackingValue) {
            backing = b
            displayPrice = b["displayPrice"].string ?? ""
            period = _skPeriod(b["period"]) ?? Product.SubscriptionPeriod(unit: .month, value: 1)
        }
    }

    public struct PricingTerms: Hashable, @unchecked Sendable {
        public let billingDisplayPrice: String
        public let billingPeriod: Product.SubscriptionInfo.BillingPeriod
        public let billingPlanType: Product.SubscriptionInfo.BillingPlanType
        public let commitmentInfo: Product.SubscriptionInfo.CommitmentInfo
        public let subscriptionOffers: [Product.SubscriptionOffer]
        let backing: BackingValue

        /// as ofertas de um tipo, na ordem do payload
        public subscript(offers type: Product.SubscriptionOffer.OfferType) -> [Product.SubscriptionOffer] {
            subscriptionOffers.filter { $0.type == type }
        }

        init(backing b: BackingValue) {
            backing = b
            billingDisplayPrice = b["billingDisplayPrice"].string ?? ""
            billingPeriod = _skPeriod(b["billingPeriod"]) ?? Product.SubscriptionPeriod(unit: .month, value: 1)
            billingPlanType = BillingPlanType(rawValue: b["billingPlanType"].string ?? "MONTHLY")
            commitmentInfo = CommitmentInfo(backing: b["commitmentInfo"])
            subscriptionOffers = b["subscriptionOffers"].arrayValue.map { Product.SubscriptionOffer(backing: $0) }
        }
    }

    public struct BundledSubscription: Equatable, Hashable, Sendable {
        public let id: String
        public let displayName: String
        public let description: String
        public let displayPrice: String
        public let isFamilyShareable: Bool
        public let subscriptionGroupID: String
        public let subscriptionGroupLevel: Int
        public let subscriptionGroupDisplayName: String
        @usableFromInline let backing: BackingValue

        init(backing b: BackingValue) {
            backing = b
            id = b["id"].string ?? ""
            displayName = b["displayName"].string ?? ""
            description = b["description"].string ?? ""
            displayPrice = b["displayPrice"].string ?? ""
            isFamilyShareable = b["isFamilyShareable"].bool ?? false
            subscriptionGroupID = b["subscriptionGroupID"].string ?? ""
            subscriptionGroupLevel = b["subscriptionGroupLevel"].int ?? 0
            subscriptionGroupDisplayName = b["subscriptionGroupDisplayName"].string ?? ""
        }
    }

    public var winBackOffers: [Product.SubscriptionOffer] {
        backing["winBackOffers"].arrayValue.map { Product.SubscriptionOffer(backing: $0) }
    }
    public var pricingTerms: [Product.SubscriptionInfo.PricingTerms] {
        backing["pricingTerms"].arrayValue.map { PricingTerms(backing: $0) }
    }
    public var bundledSubscriptions: [Product.SubscriptionInfo.BundledSubscription] {
        backing["bundledSubscriptions"].arrayValue.map { BundledSubscription(backing: $0) }
    }
    public var groupLevel: Int {
        backing.value(atKeyPath: "attributes", "subscriptionFamilyRank", sentinel: 0, transform: { $0.int })
    }
    public var groupDisplayName: String {
        backing.value(atKeyPath: "attributes", "subscriptionFamilyName", sentinel: "", transform: { $0.string })
    }
    public var isEligibleForIntroOffer: Bool {
        get async { await Product.SubscriptionInfo.isEligibleForIntroOffer(for: subscriptionGroupID) }
    }
    public var status: [Product.SubscriptionInfo.Status] {
        get async throws { try await Product.SubscriptionInfo.status(for: subscriptionGroupID) }
    }
}

extension Product.SubscriptionInfo.Status {
    public struct Statuses: AsyncSequence {
        public typealias Element = Product.SubscriptionInfo.Status
        public struct AsyncIterator: AsyncIteratorProtocol {
            /// a loja nunca avisa mudança de assinatura ao mOS
            public mutating func next() async -> Product.SubscriptionInfo.Status? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var updates: Statuses { Statuses() }

    /// o estado de cada grupo: sem loja, a sequência termina vazia
    public static var all: AsyncStream<(groupID: String, statuses: [Product.SubscriptionInfo.Status])> {
        AsyncStream { $0.finish() }
    }
}

// ---------------------------------------------------------------- RenewalInfo
extension Product.SubscriptionInfo.RenewalInfo: CustomDebugStringConvertible {
    public struct ExpirationReason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let autoRenewDisabled = ExpirationReason(rawValue: 1)
        public static let billingError = ExpirationReason(rawValue: 2)
        public static let didNotConsentToPriceIncrease = ExpirationReason(rawValue: 3)
        public static let productUnavailable = ExpirationReason(rawValue: 4)
        public static let unknown = ExpirationReason(rawValue: 5)
        public static var unbundled: ExpirationReason { ExpirationReason(rawValue: 6) }

        public var localizedDescription: String {
            switch rawValue {
            case 1: return "A renovação automática foi desativada."
            case 2: return "Houve um erro de cobrança."
            case 3: return "O aumento de preço não foi aceito."
            case 4: return "O produto não está disponível."
            case 6: return "A assinatura saiu de um conjunto."
            default: return "Motivo desconhecido."
            }
        }
    }

    @frozen public enum PriceIncreaseStatus: Equatable, Hashable, Sendable {
        case noIncreasePending
        case pending
        case agreed

        public var localizedDescription: String {
            switch self {
            case .noIncreasePending: return "Nenhum aumento pendente"
            case .pending: return "Aumento pendente"
            case .agreed: return "Aumento aceito"
            }
        }
    }

    public struct CommitmentInfo: Sendable, Hashable {
        public let autoRenewPreference: String
        public let renewalBillingPlanType: Product.SubscriptionInfo.BillingPlanType
        public let renewalDate: Date
        public let willAutoRenew: Bool
        let backing: BackingValue

        init(backing b: BackingValue) {
            backing = b
            autoRenewPreference = b["autoRenewProductId"].string ?? b["autoRenewPreference"].string ?? ""
            renewalBillingPlanType = Product.SubscriptionInfo.BillingPlanType(rawValue: b["renewalBillingPlanType"].string ?? "MONTHLY")
            renewalDate = b["renewalDate"].date ?? Date(timeIntervalSince1970: 0)
            willAutoRenew = b["autoRenewStatus"].int.map { $0 == 1 } ?? (b["willAutoRenew"].bool ?? false)
        }
    }

    public struct AdvancedCommerceInfo: Equatable, Hashable, @unchecked Sendable {
        public struct Item: Equatable, Hashable, @unchecked Sendable {
            public typealias Details = Transaction.AdvancedCommerceInfo.Item.Details

            public struct PriceIncreaseInfo: Equatable, Hashable, Sendable {
                public struct Status: RawRepresentable, Equatable, Hashable, Sendable {
                    public let rawValue: String
                    public init(rawValue: String) { self.rawValue = rawValue }
                    public static let pending = Status(rawValue: "PENDING")
                    public static let accepted = Status(rawValue: "ACCEPTED")
                    public static let scheduled = Status(rawValue: "SCHEDULED")
                }
                public let status: Product.SubscriptionInfo.RenewalInfo.AdvancedCommerceInfo.Item.PriceIncreaseInfo.Status
                public let dependentSKUs: [String]
                let backing: BackingValue

                init(backing b: BackingValue) {
                    backing = b
                    status = Status(rawValue: b["status"].string ?? "PENDING")
                    dependentSKUs = b["dependentSKUs"].arrayValue.compactMap { $0.string }
                }
            }

            public let details: Product.SubscriptionInfo.RenewalInfo.AdvancedCommerceInfo.Item.Details
            public let priceIncreaseInfo: Product.SubscriptionInfo.RenewalInfo.AdvancedCommerceInfo.Item.PriceIncreaseInfo?

            init(backing b: BackingValue) {
                details = Details(backing: b)
                priceIncreaseInfo = b["priceIncreaseInfo"].isNil ? nil : PriceIncreaseInfo(backing: b["priceIncreaseInfo"])
            }
        }

        public let consistencyToken: String
        public let requestReferenceID: String
        public let taxCode: String
        public let description: String
        public let displayName: String
        public let period: Product.SubscriptionPeriod
        public let items: [Product.SubscriptionInfo.RenewalInfo.AdvancedCommerceInfo.Item]

        init(backing b: BackingValue) {
            consistencyToken = b["consistencyToken"].string ?? ""
            requestReferenceID = b["requestReferenceId"].string ?? ""
            taxCode = b["taxCode"].string ?? ""
            description = b["description"].string ?? ""
            displayName = b["displayName"].string ?? ""
            period = _skPeriod(b["period"]) ?? Product.SubscriptionPeriod(unit: .month, value: 1)
            items = b["items"].arrayValue.map { Item(backing: $0) }
        }
    }

    public var debugDescription: String { backing.jsonText }

    public var originalTransactionID: UInt64 { backing["originalTransactionId"].uint64 ?? 0 }
    public var autoRenewPreference: String? { backing["autoRenewProductId"].string }
    public var expirationReason: ExpirationReason? { backing["expirationIntent"].int.map { ExpirationReason(rawValue: $0) } }
    /// priceIncreaseStatus do payload: 0 = aviso sem resposta, 1 = aceito; sem a chave, nenhum aumento
    public var priceIncreaseStatus: PriceIncreaseStatus {
        switch backing["priceIncreaseStatus"].int {
        case .some(0): return .pending
        case .some(1): return .agreed
        default: return .noIncreasePending
        }
    }
    public var isInBillingRetry: Bool { backing["isInBillingRetryPeriod"].bool ?? false }
    public var gracePeriodExpirationDate: Date? { backing["gracePeriodExpiresDate"].date }
    public var offer: Transaction.Offer? {
        guard !backing["offerType"].isNil || !backing["offerDiscountType"].isNil else { return nil }
        return Transaction.Offer(backing: backing)
    }
    public var offerID: String? { backing["offerIdentifier"].string }
    public var offerPaymentModeStringRepresentation: String? { backing["offerDiscountType"].string }
    public var offerPeriodStringRepresentation: String? { backing["offerPeriod"].string }
    public var environment: AppStore.Environment { AppStore.Environment(rawValue: environmentStringRepresentation) }
    public var environmentStringRepresentation: String { backing["environment"].string ?? "Production" }
    public var currencyCode: String? { backing["currency"].string }
    public var eligibleWinBackOfferIDs: [String] { backing["eligibleWinBackOfferIds"].arrayValue.compactMap { $0.string } }
    public var bundleProductID: String? { backing["bundleProductId"].string }
    public var bundleSubscriptionGroupID: String? { backing["bundleSubscriptionGroupIdentifier"].string }
    public var bundleOriginalTransactionID: String? { backing["bundleOriginalTransactionId"].string }
    public var willUnbundle: Bool { backing.value(atKeyPath: "willUnbundle", sentinel: false, transform: { $0.bool }) }
    public var deviceVerification: Data { backing["deviceVerification"].base64Data ?? Data() }
    public var deviceVerificationNonce: UUID { backing["deviceVerificationNonce"].uuid ?? _skZeroUUID }
    public var signedDate: Date { backing["signedDate"].date ?? Date(timeIntervalSince1970: 0) }
    public var advancedCommerceInfo: AdvancedCommerceInfo? {
        let a = backing["advancedCommerceInfo"]
        return a.isNil ? nil : AdvancedCommerceInfo(backing: a)
    }
    public var appAccountToken: UUID? { backing["appAccountToken"].uuid }
    public var appTransactionID: String { backing["appTransactionId"].string ?? "" }
    public var commitmentInfo: CommitmentInfo? {
        let c = backing["commitmentInfo"]
        return c.isNil ? nil : CommitmentInfo(backing: c)
    }
    public var renewalBillingPlanType: Product.SubscriptionInfo.BillingPlanType? {
        backing["renewalBillingPlanType"].string.map { Product.SubscriptionInfo.BillingPlanType(rawValue: $0) }
    }
}

// ---------------------------------------------------------------- Message (mensagens da App Store)
public struct Message: Sendable {
    public let reason: Message.Reason
    init(reason: Message.Reason) { self.reason = reason }

    public struct Reason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let generic = Reason(rawValue: 1)
        public static let priceIncreaseConsent = Reason(rawValue: 2)
        public static let billingIssue = Reason(rawValue: 4)
        public static let winBackOffer = Reason(rawValue: 5)

        public var localizedDescription: String {
            switch rawValue {
            case 2: return "Consentimento de aumento de preço"
            case 4: return "Problema de cobrança"
            case 5: return "Oferta de retorno"
            default: return "Mensagem da App Store"
            }
        }
    }

    public struct Messages: AsyncSequence, Sendable {
        public typealias Element = Message
        public struct AsyncIterator: AsyncIteratorProtocol {
            /// a App Store nunca manda mensagem ao mOS
            public mutating func next() async -> Message? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var messages: Messages { Messages() }
}

extension Message: Equatable {
    public static func == (lhs: Message, rhs: Message) -> Bool { lhs.reason == rhs.reason }
}

extension Message: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(reason) }
}
