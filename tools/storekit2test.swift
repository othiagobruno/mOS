// Teste de host do StoreKit 2 do mOS (userland/frameworks/StoreKit/StoreKit.swift).
// Compilado junto com o overlay num executável só (tools/storekit2test.sh), contra o Foundation do host:
// confere o comportamento "sem loja" e a leitura do payload JWS (BackingValue, Transaction, VerificationResult).

import Foundation

nonisolated(unsafe) var ok = 0
nonisolated(unsafe) var falhas = 0
func check(_ cond: Bool, _ nome: String, line: Int = #line) {
    if cond { ok += 1 } else { falhas += 1; print("FALHA (\(line)): \(nome)") }
}
func isNoStore(_ e: Error) -> Bool {
    if case StoreKitError.networkError(let u) = e { return u.code == .notConnectedToInternet }
    return false
}

struct DiasStyle: FormatStyle {
    func format(_ r: Range<Date>) -> Int { Int((r.upperBound.timeIntervalSince(r.lowerBound) / 86400).rounded()) }
}

func rodar() async {
    // ---- sem loja
    do { _ = try await Product.products(for: ["a.b.c", "x"]); check(false, "products(for:) devia lançar") }
    catch { check(isNoStore(error), "products(for:) lança networkError(-1009)") }
    do { try await AppStore.sync(); check(false, "sync devia lançar") }
    catch { check(isNoStore(error), "AppStore.sync lança networkError") }
    check(AppStore.canMakePayments, "canMakePayments como o SKPaymentQueue")
    do { _ = try await AppTransaction.shared; check(false, "AppTransaction.shared devia lançar") }
    catch { check(isNoStore(error), "AppTransaction.shared lança networkError") }
    do { _ = try await AppTransaction.refresh(); check(false, "refresh devia lançar") }
    catch { check(isNoStore(error), "AppTransaction.refresh lança networkError") }
    do { _ = try await Product.SubscriptionInfo.status(for: "g"); check(false, "status devia lançar") }
    catch { check(isNoStore(error), "SubscriptionInfo.status lança networkError") }
    check(await Product.SubscriptionInfo.isEligibleForIntroOffer(for: "g") == false, "isEligibleForIntroOffer falso")
    for (nome, seq) in [("updates", Transaction.updates), ("all", Transaction.all),
                        ("currentEntitlements", Transaction.currentEntitlements), ("unfinished", Transaction.unfinished)] {
        var n = 0
        for await _ in seq { n += 1 }
        check(n == 0, "Transaction.\(nome) termina sem transação")
    }
    check(await Transaction.latest(for: "p") == nil, "latest(for:) nil")
    check(await Transaction.currentEntitlement(for: "p") == nil, "currentEntitlement(for:) nil")
    check(await Storefront.current == nil, "Storefront.current nil")
    var nsf = 0
    for await _ in Storefront.updates { nsf += 1 }
    check(nsf == 0, "Storefront.updates vazio")
    var npi = 0
    for await _ in PurchaseIntent.intents { npi += 1 }
    check(npi == 0, "PurchaseIntent.intents vazio")

    // ---- Product a partir de JSON
    let pj = """
    {"id":"com.ex.pro.mensal","type":"Auto-Renewable Subscription","displayName":"Pro","description":"Tudo",
     "displayPrice":"R$ 9,90","isFamilyShareable":true,
     "subscription":{"subscriptionGroupID":"G1","subscriptionPeriod":"P1M",
       "introductoryOffer":{"type":"introductory","paymentMode":"freeTrial","period":"P2W","periodCount":1,"displayPrice":"R$ 0,00"},
       "promotionalOffers":[{"id":"volta","type":"promotional","paymentMode":"payUpFront","period":"P1Y","periodCount":1}]}}
    """
    guard let pb = BackingValue.parse(Data(pj.utf8)) else { check(false, "parse do produto"); return }
    let p = Product(backing: pb)
    check(p.id == "com.ex.pro.mensal" && p.type == .autoRenewable, "Product.id e type")
    check(p.displayName == "Pro" && p.description == "Tudo" && p.displayPrice == "R$ 9,90", "Product textos")
    check(p.isFamilyShareable, "isFamilyShareable")
    let si = p.subscription
    check(si?.subscriptionGroupID == "G1", "subscriptionGroupID")
    check(si?.subscriptionPeriod == Product.SubscriptionPeriod(unit: .month, value: 1), "subscriptionPeriod P1M")
    let io = si?.introductoryOffer
    check(io?.type == .introductory && io?.paymentMode == .freeTrial, "oferta introdutória")
    check(io?.period.unit == .week && io?.period.value == 2 && io?.periodCount == 1, "período P2W")
    check(si?.promotionalOffers.count == 1 && si?.promotionalOffers.first?.id == "volta", "ofertas promocionais")
    check(si?.promotionalOffers.first?.paymentMode == .payUpFront, "payUpFront")
    check(Product(backing: .dictionary([:])).subscription == nil, "produto sem assinatura")
    do { _ = try await p.purchase(); check(false, "purchase devia lançar") }
    catch { check(isNoStore(error), "purchase lança networkError") }
    check(BackingValue.parse(p.jsonRepresentation) == pb, "Product.jsonRepresentation ida e volta")
    check(p == Product(backing: pb) && p.hashValue == Product(backing: pb).hashValue, "Product Equatable/Hashable")

    // ---- Transaction a partir do payload JWS
    let tj = """
    {"transactionId":"2000000123456789","originalTransactionId":"2000000000000001","webOrderLineItemId":"9001",
     "bundleId":"com.ex.app","productId":"com.ex.pro.mensal","subscriptionGroupIdentifier":"G1",
     "purchaseDate":1700000000000,"originalPurchaseDate":1690000000000,"expiresDate":1702592000000,
     "signedDate":1700000001000,"quantity":2,"type":"Auto-Renewable Subscription",
     "appAccountToken":"E621E1F8-C36C-495A-93FC-0C247A3E6E5F","inAppOwnershipType":"FAMILY_SHARED",
     "offerType":1,"offerIdentifier":null,"offerDiscountType":"FREE_TRIAL","environment":"Sandbox",
     "transactionReason":"RENEWAL","isUpgraded":false,"revocationReason":1,"revocationDate":1701000000000}
    """
    guard let t = Transaction(jsonPayload: Data(tj.utf8)) else { check(false, "parse da transação"); return }
    check(t.id == 2000000123456789 && t.originalID == 2000000000000001, "id e originalID (texto)")
    check(t.webOrderLineItemID == "9001" && t.appBundleID == "com.ex.app", "webOrderLineItemID e bundle")
    check(t.productID == "com.ex.pro.mensal" && t.subscriptionGroupID == "G1", "productID e grupo")
    check(t.purchaseDate == Date(timeIntervalSince1970: 1_700_000_000), "purchaseDate em ms")
    check(t.originalPurchaseDate == Date(timeIntervalSince1970: 1_690_000_000), "originalPurchaseDate")
    check(t.expirationDate == Date(timeIntervalSince1970: 1_702_592_000), "expirationDate")
    check(t.signedDate == Date(timeIntervalSince1970: 1_700_000_001), "signedDate")
    check(t.purchasedQuantity == 2 && t.productType == .autoRenewable, "quantidade e tipo")
    check(t.appAccountToken == UUID(uuidString: "E621E1F8-C36C-495A-93FC-0C247A3E6E5F"), "appAccountToken")
    check(t.ownershipType == .familyShared && t.environment == .sandbox, "ownershipType e environment")
    check(t.offerType == .introductory && t.offerID == nil, "offerType e offerID nulo")
    check(t.offer?.paymentMode == .freeTrial && t.offer?.type == .introductory, "Transaction.offer")
    check(t.reason == .renewal && !t.isUpgraded, "reason e isUpgraded")
    check(t.revocationReason == .developerIssue && t.revocationDate == Date(timeIntervalSince1970: 1_701_000_000), "revogação")
    check(await t.subscriptionStatus == nil, "subscriptionStatus nil")
    await t.finish()
    let t0 = Transaction(backing: .dictionary([:]))
    check(t0.id == 0 && t0.environment == .production && t0.ownershipType == .purchased && t0.reason == .purchase,
          "padrões de transação vazia")
    check(t0.offerType == nil && t0.offer == nil && t0.expirationDate == nil && t0.revocationReason == nil, "opcionais nil")
    check(BackingValue.parse(t.jsonRepresentation) == t.backing, "Transaction.jsonRepresentation ida e volta")
    check(t.debugDescription.contains("\"productId\":\"com.ex.pro.mensal\""), "debugDescription é o JSON")

    // ---- VerificationResult
    let tv = Transaction(backing: t.backing, jws: "aaa.bbb.ccc")
    let v = VerificationResult<Transaction>.verified(tv)
    let u = VerificationResult<Transaction>.unverified(tv, .invalidSignature)
    check((try? v.payloadValue) == tv, "payloadValue de verified")
    do { _ = try u.payloadValue; check(false, "payloadValue de unverified devia lançar") }
    catch { check((error as? VerificationResult<Transaction>.VerificationError) == .invalidSignature, "erro de unverified") }
    check(u.unsafePayloadValue == tv, "unsafePayloadValue")
    check(v.jwsRepresentation == "aaa.bbb.ccc" && u.jwsRepresentation == "aaa.bbb.ccc", "jwsRepresentation")
    check(v.payloadData == tv.jsonRepresentation, "payloadData")
    check(v == .verified(tv) && v != u && u == .unverified(tv, .invalidSignature) && u != .unverified(tv, .invalidEncoding),
          "VerificationResult Equatable")
    check(v.hashValue == VerificationResult<Transaction>.verified(tv).hashValue, "VerificationResult hashValue")
    check(v.debugDescription.hasPrefix("verified("), "VerificationResult debugDescription")
    check(VerificationResult<Transaction>.VerificationError.revokedCertificate.errorDescription != nil, "VerificationError descreve")
    let ri = Product.SubscriptionInfo.RenewalInfo(backing: .dictionary(["autoRenewStatus": .number(1),
        "autoRenewProductId": .string("anual"), "renewalDate": .number(1_702_592_000_000)]), jws: "r.i.j")
    check(ri.willAutoRenew && ri.currentProductID == "anual" && ri.renewalDate == Date(timeIntervalSince1970: 1_702_592_000),
          "RenewalInfo")
    check(VerificationResult<Product.SubscriptionInfo.RenewalInfo>.verified(ri).jwsRepresentation == "r.i.j", "jws do RenewalInfo")
    let st = Product.SubscriptionInfo.Status(state: .inGracePeriod, transaction: v, renewalInfo: .verified(ri))
    check(st == Product.SubscriptionInfo.Status(state: .inGracePeriod, transaction: v, renewalInfo: .verified(ri))
          && st.state.rawValue == 4, "Status Equatable e RenewalState")

    // ---- BackingValue
    let bv = BackingValue.dictionary(["a": .dictionary(["b": .array([.number(1), .string("x")])]), "s": .string("oi")])
    check(bv.value(atKeyPath: "s", sentinel: "?", transform: { String($0) }) == "oi", "value(atKeyPath:) raso")
    check(bv.value(atKeyPath: "a", "b", sentinel: 0, transform: { if case .array(let a) = $0 { return a.count }; return nil }) == 2,
          "value(atKeyPath:) aninhado")
    check(bv.value(atKeyPath: "a", "z", sentinel: "sentinela", transform: { String($0) }) == "sentinela", "sentinela")
    check(bv["nada"] == .nil && bv["s"]["mais"] == .nil, "subscript ausente é .nil")
    check(String(BackingValue.string("abc")) == "abc" && String(BackingValue.nil) == nil, "String.init(BackingValue)")
    let esc = "aé\"\\\n\t\u{01}😀/"
    let eb = BackingValue.dictionary(["k": .string(esc), "n": .number(-1.5e3), "z": .number(0.25), "t": .bool(true), "x": .nil])
    check(BackingValue.parse(eb.jsonData) == eb, "JSON com escapes ida e volta")
    check(BackingValue.parse(Data("\"\\u00e9\\ud83d\\ude00\"".utf8)) == .string("é😀"), "\\u e par substituto")
    check(BackingValue.parse(Data(" [ 1 , {\"a\" : [ ] } ] ".utf8)) == .array([.number(1), .dictionary(["a": .array([])])]),
          "espaços e vazios")
    for ruim in ["{", "[1,]", "{\"a\"}", "tru", "\"abc", "1 2", "{\"a\":1,}", "\"\\ud83d\"", "", "\"\u{01}\""] {
        check(BackingValue.parse(Data(ruim.utf8)) == nil, "JSON inválido recusado: \(ruim.debugDescription)")
    }
    check(BackingValue.number(2000000123456789).jsonText == "2000000123456789", "inteiro grande sem expoente")

    // ---- períodos, opções, erros
    check(Product.SubscriptionPeriod(iso: "P3D") == Product.SubscriptionPeriod(unit: .day, value: 3), "P3D")
    check(Product.SubscriptionPeriod(iso: "1M") == nil && Product.SubscriptionPeriod(iso: "P1X") == nil, "ISO inválido")
    check(Product.SubscriptionPeriod.Unit.month == .month && Product.SubscriptionPeriod.Unit.day != .year, "Unit ==")
    check(Product.SubscriptionPeriod.Unit.week.debugDescription == "week", "Unit.debugDescription")
    let ref = Date(timeIntervalSince1970: 1_704_067_200) // 1 jan. 2024 UTC
    check(Product.SubscriptionPeriod(unit: .week, value: 2).formatted(DiasStyle(), referenceDate: ref) == 14, "formatted 2 semanas")
    check(Product.SubscriptionPeriod(unit: .day, value: 3).formatted(DiasStyle(), referenceDate: ref) == 3, "formatted 3 dias")
    let tok = UUID()
    check(Product.PurchaseOption.appAccountToken(tok) == .appAccountToken(tok), "PurchaseOption ==")
    check(Product.PurchaseOption.quantity(2) != .quantity(3), "PurchaseOption quantidades diferentes")
    check(Set([Product.PurchaseOption.quantity(1), .quantity(1), .custom(key: "k", value: "v")]).count == 2, "PurchaseOption Hashable")
    check(StoreKitError.noStore.errorDescription == "Não foi possível contatar a App Store.", "StoreKitError.errorDescription")
    check(Transaction.RefundRequestError.failed.errorDescription != nil && Transaction.RefundRequestStatus.success != .userCancelled,
          "reembolso")
    check(Transaction.OfferType(rawValue: 3) == .code && Product.ProductType.consumable.rawValue == "Consumable", "rawValues")
}

@main
struct StoreKit2Teste {
    static func main() async {
        await rodar()
        print("storekit2: \(ok) ok, \(falhas) falha(s)")
        exit(falhas == 0 ? 0 : 1)
    }
}
