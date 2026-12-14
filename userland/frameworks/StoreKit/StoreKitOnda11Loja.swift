// mOS — StoreKit 2, onda 11: as telas e os fluxos da App Store que faltavam no StoreKit.swiftinterface do SDK
// (avaliação, merchandising, resgate de código, reembolso, compra externa, vínculo de pagamento, produtos de
// comércio avançado, promoções). Os nomes e as assinaturas são os da Apple; o código é do mOS.
//
// O mOS não tem App Store nem conta: o que no macOS depende da loja responde como o macOS responde quando ela não
// responde ou quando o app não tem o direito:
//   - pedidos à loja (compra, resgate, reembolso, merchandising, promoções, produto avançado) lançam
//     StoreKitError.networkError(URLError(.notConnectedToInternet)), o mesmo de Product.products(for:);
//   - compra externa e links externos exigem o direito (entitlement) da App Store para o app: sem ele, canOpen /
//     canPresent / isEligible são false, eligibleURLs é nil e abrir/mostrar lança StoreKitError.notEntitled;
//   - requestReview(in:) só mostra o pedido de avaliação a apps distribuídos pela App Store; fora dela o macOS
//     ignora o pedido, e aqui também (só fica registrado no log).

import Foundation
import AppKit

// ---------------------------------------------------------------- AppStore
extension AppStore {
    @MainActor
    public static func requestReview(in controller: NSViewController) {
        // app fora da App Store: o sistema não mostra o pedido de avaliação
        NSLog("StoreKit: pedido de avaliação ignorado: o app não foi instalado pela App Store")
    }

    @MainActor
    public static func presentMerchandising(_ kind: AppStoreMerchandisingKind,
                                            from window: NSWindow) async throws -> AppStoreMerchandisingKind.PresentationResult {
        throw StoreKitError.noStore
    }

    @MainActor
    public static func presentOfferCodeRedeemSheet(from controller: NSViewController) async throws {
        throw StoreKitError.noStore
    }

    @MainActor
    public static func presentOfferCodeRedeemSheet(from window: NSWindow,
                                                   options: Set<RedeemOption> = []) async throws -> VerificationResult<Transaction> {
        throw StoreKitError.noStore
    }

    @usableFromInline
    static var canMakePaymentsAsyncUsableFromInline: Bool {
        get async throws { canMakePayments }
    }
}

public struct AppStoreMerchandisingKind: Sendable {
    let tipo: String
    let grupo: String

    public enum PresentationResult: Sendable {
        case dismissed
        case purchaseCompleted(Product.PurchaseResult)
    }

    /// a página de um conjunto de assinaturas (subscription bundle) do grupo
    public static func subscriptionBundle(_ groupID: String) -> AppStoreMerchandisingKind {
        AppStoreMerchandisingKind(tipo: "subscriptionBundle", grupo: groupID)
    }
}

// ---------------------------------------------------------------- resgate de código e erro de pedido
public struct RedeemOption: Equatable, Hashable, Sendable {
    let chave: String
    let valor: BackingValue
}

public struct InvalidRequestError: Error {
    public let code: Int64
    public let message: String
    init(code: Int64, message: String) { self.code = code; self.message = message }
}

// ---------------------------------------------------------------- reembolso e compra numa janela
extension Transaction {
    @inlinable
    public func beginRefundRequest(in controller: NSViewController) async throws -> Transaction.RefundRequestStatus {
        return try await Transaction.beginRefundRequest(for: self.id, in: controller)
    }

    /// o pedido de reembolso vai à App Store: sem loja, falha como sem rede
    public static func beginRefundRequest(for transactionID: UInt64,
                                          in controller: NSViewController) async throws -> Transaction.RefundRequestStatus {
        throw StoreKitError.noStore
    }
}

extension Product {
    public func purchase(confirmIn window: NSWindow, options: Set<Product.PurchaseOption> = []) async throws -> Product.PurchaseResult {
        throw StoreKitError.noStore
    }
}

extension Product.SubscriptionInfo {
    /// o estado da assinatura de uma transação: a App Store não responde
    public static func status(transactionID: UInt64) async throws -> SubscriptionStatus? {
        throw StoreKitError.noStore
    }
}

public typealias SubscriptionStatus = Product.SubscriptionInfo.Status

// ---------------------------------------------------------------- PurchaseIntent
extension PurchaseIntent: Identifiable {
    /// a oferta da intenção de compra vinda da App Store; o mOS nunca recebe intenção (PurchaseIntent.intents vazio)
    public var offer: Product.SubscriptionOffer? {
        let o = product.backing["purchaseIntentOffer"]
        return o.isNil ? nil : Product.SubscriptionOffer(backing: o)
    }
}

// ---------------------------------------------------------------- compra externa
public enum ExternalPurchase: Sendable {
    public enum NoticeResult: Hashable, Sendable {
        case continued
        case cancelled
        case continuedWithExternalPurchaseToken(token: String)
    }

    /// sem o direito de compra externa da App Store para o app
    public static var canPresent: Bool {
        get async { false }
    }

    public static func presentNoticeSheet() async throws -> ExternalPurchase.NoticeResult {
        throw StoreKitError.notEntitled
    }
}

public enum ExternalLinkAccount: Sendable {
    public static var canOpen: Bool {
        get async { false }
    }

    public static func open() async throws {
        throw StoreKitError.notEntitled
    }
}

public enum ExternalPurchaseLink: Sendable {
    public static var canOpen: Bool {
        get async { false }
    }

    /// os links do Info.plist que a App Store aprovou para o app: sem o direito, nenhum
    public static var eligibleURLs: [URL]? {
        get async { nil }
    }

    public static func open() async throws {
        throw StoreKitError.notEntitled
    }

    public static func open(url: URL) async throws {
        throw StoreKitError.notEntitled
    }
}

public enum ExternalPurchaseCustomLink: Sendable {
    public static var isEligible: Bool {
        get async { false }
    }

    public enum ExternalPurchaseType: Hashable, Sendable {
        case withinApp
        case outOfApp(destinationURL: URL?)
    }

    public enum NoticeType: Int, Hashable, Sendable {
        case withinApp
        case browser
    }

    public enum NoticeResult: Hashable, Sendable {
        case cancelled
        case continued
    }

    public static func showNotice(for externalPurchaseType: ExternalPurchaseCustomLink.ExternalPurchaseType) async throws -> ExternalPurchaseCustomLink.NoticeResult {
        throw StoreKitError.notEntitled
    }

    public static func showNotice(type: ExternalPurchaseCustomLink.NoticeType) async throws -> ExternalPurchaseCustomLink.NoticeResult {
        throw StoreKitError.notEntitled
    }

    public struct TokenType: RawRepresentable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        // os valores lidos do StoreKit do macOS
        public static let withinApp = TokenType(rawValue: "IN_APP")
        public static let outOfApp = TokenType(rawValue: "LINK_OUT")
    }

    public struct Token: Hashable, Sendable {
        public let value: String
        init(value: String) { self.value = value }
    }

    public static func token(for tokenType: ExternalPurchaseCustomLink.TokenType) async throws -> ExternalPurchaseCustomLink.Token? {
        throw StoreKitError.notEntitled
    }

    public static func token(for tokenType: String) async throws -> ExternalPurchaseCustomLink.Token? {
        throw StoreKitError.notEntitled
    }
}

// ---------------------------------------------------------------- vínculo de meio de pagamento
public struct PaymentMethodBinding: Sendable, Hashable, Identifiable {
    public enum PaymentMethodBindingError: LocalizedError {
        case notEligible
        case invalidPinningID
        case failed

        public var errorDescription: String? {
            switch self {
            case .notEligible: return "Não é possível vincular um meio de pagamento."
            case .invalidPinningID: return "O identificador do vínculo não é válido."
            case .failed: return "O vínculo do meio de pagamento falhou."
            }
        }

        public var failureReason: String? {
            switch self {
            case .notEligible: return "Não há conta da App Store com um meio de pagamento que possa ser vinculado."
            case .invalidPinningID: return "A App Store não reconheceu o identificador."
            case .failed: return "A App Store não concluiu o pedido."
            }
        }

        public var recoverySuggestion: String? {
            switch self {
            case .notEligible: return "Entre numa conta da App Store e tente de novo."
            case .invalidPinningID: return "Peça um identificador novo ao servidor do app."
            case .failed: return "Tente de novo mais tarde."
            }
        }
    }

    public let id: String

    /// o vínculo é conferido na App Store; sem conta, o usuário não é elegível
    public init(id: String) async throws {
        self.id = id
        throw PaymentMethodBindingError.notEligible
    }

    public func bind() async throws {
        throw PaymentMethodBindingError.notEligible
    }
}

// ---------------------------------------------------------------- produto de comércio avançado
public struct AdvancedCommerceProduct: Identifiable {
    public typealias ProductType = Product.ProductType
    public typealias ID = String

    @usableFromInline
    let backing: BackingValue

    public var id: AdvancedCommerceProduct.ID { backing["id"].string ?? "" }
    public var type: AdvancedCommerceProduct.ProductType { Product.ProductType(rawValue: backing["type"].string ?? "") }

    /// o produto é carregado da App Store: sem loja, falha como sem rede
    public init(id: AdvancedCommerceProduct.ID) async throws {
        backing = .dictionary(["id": .string(id)])
        throw StoreKitError.noStore
    }

    public struct PurchaseOption: Equatable, Hashable, Sendable {
        let chave: String
        let valor: BackingValue

        /// a compra continua ou não se a loja do usuário mudar; sem App Store a compra nunca chega a esse ponto
        public static func onStorefrontChange(shouldContinuePurchase: @escaping @Sendable (Storefront) -> Bool) -> AdvancedCommerceProduct.PurchaseOption {
            AdvancedCommerceProduct.PurchaseOption(chave: "onStorefrontChange", valor: .bool(true))
        }
    }
}

extension AdvancedCommerceProduct.PurchaseOption: CustomDebugStringConvertible {
    public var debugDescription: String { "\"\(chave)\": \(valor.jsonText)" }
}

extension AdvancedCommerceProduct {
    public typealias PurchaseResult = Product.PurchaseResult

    public func purchase(compactJWS: String, confirmIn window: NSWindow,
                         options: Set<AdvancedCommerceProduct.PurchaseOption> = []) async throws -> AdvancedCommerceProduct.PurchaseResult {
        throw StoreKitError.noStore
    }

    @inlinable
    public var latestTransaction: VerificationResult<Transaction>? {
        get async { await Transaction.latest(for: id) }
    }

    public var allTransactions: Transaction.Transactions { Transaction.all(for: id) }

    public var currentEntitlements: Transaction.Transactions { Transaction.currentEntitlements(for: id) }
}

extension AdvancedCommerceProduct: CustomDebugStringConvertible {
    @inlinable
    public var debugDescription: String { backing.debugDescription }
}

extension AdvancedCommerceProduct: Equatable {
    @inlinable
    public static func == (lhs: AdvancedCommerceProduct, rhs: AdvancedCommerceProduct) -> Bool { lhs.backing == rhs.backing }
}

extension AdvancedCommerceProduct: Hashable {
    @inlinable
    public func hash(into hasher: inout Hasher) { hasher.combine(backing) }
}

extension AdvancedCommerceProduct: Sendable {}

// ---------------------------------------------------------------- promoções na App Store
extension Product {
    public struct PromotionInfo: Equatable {
        public enum Visibility: Int, Equatable, Hashable {
            case appStoreConnectDefault
            case visible
            case hidden
        }

        public let productID: Product.ID
        public var visibility: Product.PromotionInfo.Visibility

        init(productID: Product.ID, visibility: Product.PromotionInfo.Visibility) {
            self.productID = productID
            self.visibility = visibility
        }

        /// grava a visibilidade na App Store: sem loja, falha como sem rede
        public func update() async throws {
            throw StoreKitError.noStore
        }

        public static var currentOrder: [Product.PromotionInfo] {
            get async throws { throw StoreKitError.noStore }
        }

        public static func updateProductOrder(byID order: some Collection<Product.ID>) async throws {
            throw StoreKitError.noStore
        }

        public static func updateProductVisibility(_ visibility: Product.PromotionInfo.Visibility,
                                                   for productID: Product.ID) async throws {
            throw StoreKitError.noStore
        }

        public static func updateAll(_ promotions: some Collection<PromotionInfo>) async throws {
            throw StoreKitError.noStore
        }
    }
}
