// mOS — StoreKit 2, onda 11: os preços (NSDecimal, ver StoreKitOnda11Valores.swift), a moeda e os armazenamentos
// @usableFromInline (*Storage) que o StoreKit.swiftinterface do SDK lê nos corpos inlinable. Tudo vem do payload
// JSON (BackingValue) de cada tipo; nada aqui fabrica compra.
//
// Unidades, como na App Store: no payload JWS de Transaction e RenewalInfo (App Store Server API) os valores em
// dinheiro vêm em milésimos da moeda (price 990 = 0,99) e o swiftinterface divide por 1000; no Product e nas ofertas
// do catálogo o preço vem na própria unidade ("0.99").

import Foundation

/// preço em milésimos do payload JWS → NSDecimal na unidade da moeda
private func _skMilesimos(_ v: BackingValue) -> NSDecimal? {
    NSDecimal(v).map { $0._skDividido(porPotenciaDe10: 3) }
}

/// preço já na unidade da moeda (catálogo da loja); sem o campo, zero
private func _skPreco(_ v: BackingValue) -> NSDecimal {
    NSDecimal(v) ?? NSDecimal._skZero
}

/// "pt_BR", "en_US@currency=USD"...: o locale de preço do catálogo (attributes.icuLocale); sem ele, o locale
/// indeterminado que o swiftinterface usa como sentinela
private func _skLocalePreco(_ b: BackingValue) -> Locale {
    b.value(atKeyPath: "attributes", "icuLocale", sentinel: Locale(identifier: "xx_XX"),
            transform: { $0.string.map { Locale(identifier: $0) } })
}

// ---------------------------------------------------------------- Transaction
extension Transaction {
    @usableFromInline
    var priceStorage: NSDecimal? { _skMilesimos(backing["price"]) }

    public var price: NSDecimal? { priceStorage }

    @usableFromInline
    var currencyStorage: Locale.Currency? { Locale.Currency(backing["currency"]) }

    public var currency: Locale.Currency? { currencyStorage }

    @usableFromInline
    var appTransactionIDStorage: String { backing["appTransactionId"].string ?? "" }

    /// percentual reembolsado num reembolso proporcional, em milésimos no payload (500 = 50%)
    public var revocationPercentage: NSDecimal? { _skMilesimos(backing["revocationPercentage"]) }
}

extension Transaction.Offer {
    public var period: Product.SubscriptionPeriod? { Product.SubscriptionPeriod(backing["offerPeriod"]) }
}

extension Transaction.CommitmentInfo {
    public var price: NSDecimal { _skMilesimos(backing["price"]) ?? NSDecimal._skZero }
}

extension Transaction.AdvancedCommerceInfo {
    public var estimatedTax: NSDecimal { _skMilesimos(backing["estimatedTax"]) ?? NSDecimal._skZero }
    /// alíquota como fração ("0.0825"), sem conversão de unidade
    public var taxRate: NSDecimal { _skPreco(backing["taxRate"]) }
    public var taxExclusivePrice: NSDecimal { _skMilesimos(backing["taxExclusivePrice"]) ?? NSDecimal._skZero }
}

extension Transaction.AdvancedCommerceInfo.Item.Details {
    public var price: NSDecimal { _skMilesimos(backing["price"]) ?? NSDecimal._skZero }
}

extension Transaction.AdvancedCommerceInfo.Offer {
    public var price: NSDecimal { _skMilesimos(backing["price"]) ?? NSDecimal._skZero }
}

extension Transaction.AdvancedCommerceInfo.Refund {
    public var amount: NSDecimal {
        _skMilesimos(backing["refundAmount"].isNil ? backing["amount"] : backing["refundAmount"]) ?? NSDecimal._skZero
    }
}

// ---------------------------------------------------------------- AppTransaction e Storefront
extension AppTransaction {
    @usableFromInline
    var appTransactionIDStorage: String { backing["appTransactionId"].string ?? "" }
}

extension Storefront {
    @usableFromInline
    var localeStorage: Locale {
        backing["locale"].string.map { Locale(identifier: $0) } ?? Locale(identifier: "und_" + countryCode)
    }

    public var currency: Locale.Currency? { localeStorage.currency }

    /// a loja de um país (código ISO 3166-1 alfa-3, como a App Store usa) com o locale dela
    @usableFromInline
    init(iso3ACountryCode countryCode: String, id: String, locale: Locale) {
        self.init(backing: .dictionary([
            "id": .string(id), "countryCode": .string(countryCode), "locale": .string(locale.identifier),
        ]))
    }
}

// ---------------------------------------------------------------- Product e ofertas
extension Product {
    public var price: NSDecimal { _skPreco(backing["price"]) }

    @usableFromInline
    var priceLocaleStorage: Locale { _skLocalePreco(backing) }

    @usableFromInline
    var priceLocaleInternal: Locale { priceLocaleStorage }
}

extension Product.SubscriptionOffer {
    public var price: NSDecimal { _skPreco(backing["price"]) }
}

extension Product.SubscriptionInfo {
    @usableFromInline
    var groupLevelStorage: Int { groupLevel }

    @usableFromInline
    var groupDisplayNameStorage: String { groupDisplayName }
}

extension Product.SubscriptionInfo.CommitmentInfo {
    public var price: NSDecimal { _skPreco(backing["price"]) }
}

extension Product.SubscriptionInfo.PricingTerms {
    public var billingPrice: NSDecimal { _skPreco(backing["billingPrice"]) }
}

extension Product.SubscriptionInfo.BundledSubscription {
    @usableFromInline
    var priceLocaleStorage: Locale { _skLocalePreco(backing) }

    public var price: NSDecimal { _skPreco(backing["price"]) }
}

// ---------------------------------------------------------------- RenewalInfo
extension Product.SubscriptionInfo.RenewalInfo {
    @usableFromInline
    var recentSubscriptionStartDateStorage: Date { recentSubscriptionStartDate }

    @usableFromInline
    var renewalDateStorage: Date? { renewalDate }

    @usableFromInline
    var renewalPriceStorage: NSDecimal? { _skMilesimos(backing["renewalPrice"]) }

    public var renewalPrice: NSDecimal? { renewalPriceStorage }

    @usableFromInline
    var currencyStorage: Locale.Currency? { Locale.Currency(backing["currency"]) }

    public var currency: Locale.Currency? { currencyStorage }

    @usableFromInline
    var appAccountTokenStorage: UUID? { appAccountToken }

    @usableFromInline
    var appTransactionIDStorage: String { appTransactionID }
}

extension Product.SubscriptionInfo.RenewalInfo.CommitmentInfo {
    public var renewalPrice: NSDecimal { _skMilesimos(backing["renewalPrice"]) ?? NSDecimal._skZero }
}

extension Product.SubscriptionInfo.RenewalInfo.AdvancedCommerceInfo.Item.PriceIncreaseInfo {
    public var price: NSDecimal { _skMilesimos(backing["price"]) ?? NSDecimal._skZero }
}
