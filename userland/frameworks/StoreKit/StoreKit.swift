// mOS — StoreKit 2 em Swift (no SDK da Apple ele fica dentro do próprio StoreKit.framework). As assinaturas são as
// da Apple, para os nomes mangled ($s8StoreKit…) que os apps importam saírem iguais; por baixo não há loja.
//
// Comportamento (o mesmo do StoreKit 1 de StoreKit.m e do storekit_core.inc do libSystem):
//   - Product.products(for:), Product.purchase(options:), AppStore.sync(), AppTransaction.shared/refresh() e
//     SubscriptionInfo.status(for:) lançam StoreKitError.networkError(URLError(.notConnectedToInternet)): a loja
//     não responde.
//   - Transaction.updates, .all, .currentEntitlements e .unfinished terminam sem nenhuma transação (no macOS o
//     updates não termina; aqui o `for await` sai logo, o que não muda nada para quem só espera compras).
//   - Transaction.latest(for:) e Storefront.current são nil; isEligibleForIntroOffer é false.
// Os tipos guardam o JSON (BackingValue) como os da Apple: as propriedades leem as chaves do payload JWS da App
// Store (transactionId, productId, purchaseDate em ms...), e jsonRepresentation devolve esse JSON.
// Fora daqui: Product.price e Product.priceFormatStyle (o Decimal do Foundation Swift do mOS é um struct Swift, não o
// NSDecimal da Apple: o nome mangled não bateria), beginRefundRequest (UIWindowScene).
// tools/build-frameworks-objc.sh (precisa do Foundation Swift real: arquivo swift-needs).

import Foundation

// ---------------------------------------------------------------- BackingValue (o JSON por trás de cada tipo)
public enum BackingValue: Equatable, Hashable, Sendable {
    case `nil`
    case bool(Bool)
    case number(Double)
    /// inteiro de 64 bits do payload (ids, datas em ms) sem passar por Double
    case bigInt(Int64)
    case string(String)
    case array([BackingValue])
    case dictionary([String: BackingValue])

    public subscript(key: String) -> BackingValue {
        get {
            if case .dictionary(let d) = self, let v = d[key] { return v }
            return .nil
        }
        set {
            var d: [String: BackingValue] = [:]
            if case .dictionary(let atual) = self { d = atual }
            d[key] = newValue
            self = .dictionary(d)
        }
    }

    public func value<T>(atKeyPath keyPath: String..., sentinel: @autoclosure () -> T,
                         transform: (BackingValue) -> T?) -> T {
        var cur = self
        for k in keyPath { cur = cur[k] }
        return transform(cur) ?? sentinel()
    }

    public static func == (a: BackingValue, b: BackingValue) -> Bool {
        switch (a, b) {
        case (.nil, .nil): return true
        case (.bool(let x), .bool(let y)): return x == y
        case (.number(let x), .number(let y)): return x == y
        case (.bigInt(let x), .bigInt(let y)): return x == y
        case (.bigInt(let x), .number(let y)), (.number(let y), .bigInt(let x)): return Double(x) == y
        case (.string(let x), .string(let y)): return x == y
        case (.array(let x), .array(let y)): return x == y
        case (.dictionary(let x), .dictionary(let y)): return x == y
        default: return false
        }
    }

    public func hash(into h: inout Hasher) {
        switch self {
        case .nil: h.combine(0)
        case .bool(let v): h.combine(1); h.combine(v)
        case .number(let v): h.combine(2); h.combine(v)
        case .bigInt(let v): h.combine(2); h.combine(Double(v))
        case .string(let v): h.combine(3); h.combine(v)
        case .array(let v): h.combine(4); h.combine(v)
        case .dictionary(let v): h.combine(5); h.combine(v)
        }
    }

    // ---- leitura tipada (internas)
    var string: String? {
        if case .string(let s) = self { return s }
        if case .number(let n) = self { return BackingValue.fmt(n) }
        if case .bigInt(let n) = self { return String(n) }
        return nil
    }
    var double: Double? {
        switch self {
        case .number(let n): return n
        case .bigInt(let n): return Double(n)
        case .string(let s): return Double(s)
        case .bool(let b): return b ? 1 : 0
        default: return nil
        }
    }
    var int: Int? { double.map { Int($0) } }
    var uint64: UInt64? {
        if case .string(let s) = self { return UInt64(s) }
        if case .bigInt(let n) = self { return n >= 0 ? UInt64(n) : nil }
        if let d = double, d >= 0 { return UInt64(d) }
        return nil
    }
    var bool: Bool? {
        switch self {
        case .bool(let b): return b
        case .number(let n): return n != 0
        case .bigInt(let n): return n != 0
        case .string(let s): return s == "true" || s == "1"
        default: return nil
        }
    }
    /// datas do payload JWS: milissegundos desde 1970
    var date: Date? { double.map { Date(timeIntervalSince1970: $0 / 1000) } }
    @usableFromInline var isNil: Bool { if case .nil = self { return true }; return false }

    // ---- JSON
    static func fmt(_ n: Double) -> String {
        if n == n.rounded(), abs(n) < 9.007_199_254_740_992e15 { return String(Int64(n)) }
        return String(n)
    }
    static func quote(_ s: String) -> String {
        var o = "\""
        for u in s.unicodeScalars {
            switch u {
            case "\"": o += "\\\""
            case "\\": o += "\\\\"
            case "\n": o += "\\n"
            case "\r": o += "\\r"
            case "\t": o += "\\t"
            default:
                if u.value < 0x20 {
                    let h = String(u.value, radix: 16)
                    o += "\\u" + String(repeating: "0", count: 4 - h.count) + h
                } else { o.unicodeScalars.append(u) }
            }
        }
        return o + "\""
    }
    var jsonText: String {
        switch self {
        case .nil: return "null"
        case .bool(let b): return b ? "true" : "false"
        case .number(let n): return BackingValue.fmt(n)
        case .bigInt(let n): return String(n)
        case .string(let s): return BackingValue.quote(s)
        case .array(let a): return "[" + a.map { $0.jsonText }.joined(separator: ",") + "]"
        case .dictionary(let d):
            return "{" + d.keys.sorted().map { BackingValue.quote($0) + ":" + d[$0]!.jsonText }.joined(separator: ",") + "}"
        }
    }
    var jsonData: Data { Data(jsonText.utf8) }

    /// leitor de JSON (RFC 8259) para montar os tipos a partir de um payload
    static func parse(_ data: Data) -> BackingValue? {
        var p = JSONParser(bytes: [UInt8](data))
        p.ws()
        guard let v = p.value() else { return nil }
        p.ws()
        return p.i == p.bytes.count ? v : nil
    }
}

struct JSONParser {
    let bytes: [UInt8]
    var i = 0
    init(bytes: [UInt8]) { self.bytes = bytes }
    mutating func ws() { while i < bytes.count, [0x20, 0x09, 0x0A, 0x0D].contains(bytes[i]) { i += 1 } }
    mutating func lit(_ s: String) -> Bool {
        let u = Array(s.utf8)
        guard i + u.count <= bytes.count, Array(bytes[i..<i + u.count]) == u else { return false }
        i += u.count
        return true
    }
    mutating func value() -> BackingValue? {
        guard i < bytes.count else { return nil }
        switch bytes[i] {
        case UInt8(ascii: "n"): return lit("null") ? .nil : nil
        case UInt8(ascii: "t"): return lit("true") ? .bool(true) : nil
        case UInt8(ascii: "f"): return lit("false") ? .bool(false) : nil
        case UInt8(ascii: "\""): return str().map { .string($0) }
        case UInt8(ascii: "["):
            i += 1; ws()
            var a: [BackingValue] = []
            if i < bytes.count, bytes[i] == UInt8(ascii: "]") { i += 1; return .array(a) }
            while true {
                ws()
                guard let v = value() else { return nil }
                a.append(v); ws()
                guard i < bytes.count else { return nil }
                if bytes[i] == UInt8(ascii: ",") { i += 1; continue }
                if bytes[i] == UInt8(ascii: "]") { i += 1; return .array(a) }
                return nil
            }
        case UInt8(ascii: "{"):
            i += 1; ws()
            var d: [String: BackingValue] = [:]
            if i < bytes.count, bytes[i] == UInt8(ascii: "}") { i += 1; return .dictionary(d) }
            while true {
                ws()
                guard i < bytes.count, bytes[i] == UInt8(ascii: "\""), let k = str() else { return nil }
                ws()
                guard i < bytes.count, bytes[i] == UInt8(ascii: ":") else { return nil }
                i += 1; ws()
                guard let v = value() else { return nil }
                d[k] = v; ws()
                guard i < bytes.count else { return nil }
                if bytes[i] == UInt8(ascii: ",") { i += 1; continue }
                if bytes[i] == UInt8(ascii: "}") { i += 1; return .dictionary(d) }
                return nil
            }
        default: return num()
        }
    }
    mutating func hex4() -> UInt32? {
        guard i + 4 <= bytes.count, let v = UInt32(String(decoding: bytes[i..<i + 4], as: UTF8.self), radix: 16) else { return nil }
        i += 4
        return v
    }
    mutating func str() -> String? {
        i += 1
        var out = String.UnicodeScalarView()
        var run: [UInt8] = []
        func flush(_ run: inout [UInt8], _ out: inout String.UnicodeScalarView) {
            if !run.isEmpty { out.append(contentsOf: String(decoding: run, as: UTF8.self).unicodeScalars); run.removeAll() }
        }
        while i < bytes.count {
            let c = bytes[i]
            if c == UInt8(ascii: "\"") { i += 1; flush(&run, &out); return String(out) }
            if c < 0x20 { return nil }
            if c != UInt8(ascii: "\\") { run.append(c); i += 1; continue }
            flush(&run, &out)
            i += 1
            guard i < bytes.count else { return nil }
            let e = bytes[i]; i += 1
            switch e {
            case UInt8(ascii: "\""): out.append("\"")
            case UInt8(ascii: "\\"): out.append("\\")
            case UInt8(ascii: "/"): out.append("/")
            case UInt8(ascii: "b"): out.append("\u{08}")
            case UInt8(ascii: "f"): out.append("\u{0C}")
            case UInt8(ascii: "n"): out.append("\n")
            case UInt8(ascii: "r"): out.append("\r")
            case UInt8(ascii: "t"): out.append("\t")
            case UInt8(ascii: "u"):
                guard var v = hex4() else { return nil }
                if v >= 0xD800 && v < 0xDC00 {
                    guard lit("\\u"), let lo = hex4(), lo >= 0xDC00 && lo < 0xE000 else { return nil }
                    v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00)
                }
                guard let s = Unicode.Scalar(v) else { return nil }
                out.append(s)
            default: return nil
            }
        }
        return nil
    }
    mutating func num() -> BackingValue? {
        let s = i
        if i < bytes.count, bytes[i] == UInt8(ascii: "-") { i += 1 }
        while i < bytes.count, (bytes[i] >= 0x30 && bytes[i] <= 0x39) || [UInt8(ascii: "."), UInt8(ascii: "e"),
              UInt8(ascii: "E"), UInt8(ascii: "+"), UInt8(ascii: "-")].contains(bytes[i]) { i += 1 }
        guard i > s, let d = Double(String(decoding: bytes[s..<i], as: UTF8.self)) else { return nil }
        return .number(d)
    }
}

extension String {
    public init?(_ value: BackingValue) {
        guard let s = value.string else { return nil }
        self = s
    }
}

// ---------------------------------------------------------------- erros
public enum StoreKitError: Error, LocalizedError {
    case unknown
    case userCancelled
    case networkError(URLError)
    case systemError(Error)
    case notAvailableInStorefront
    case notEntitled
    case unsupported
    case invalidPresentationContext

    public var errorDescription: String? {
        switch self {
        case .unknown: return "Ocorreu um erro desconhecido."
        case .userCancelled: return "O usuário cancelou."
        case .networkError: return "Não foi possível contatar a App Store."
        case .systemError(let e): return "\(e)"
        case .notAvailableInStorefront: return "O item não está disponível nesta loja."
        case .notEntitled: return "O app não tem direito a esta operação."
        case .unsupported: return "A operação não é suportada."
        case .invalidPresentationContext: return "O contexto de apresentação não é válido."
        }
    }

    /// a loja não responde no mOS (o mesmo -1009 do StoreKit 1)
    static var noStore: StoreKitError { .networkError(URLError(.notConnectedToInternet)) }
}

// ---------------------------------------------------------------- VerificationResult
@frozen
public enum VerificationResult<SignedType> {
    case unverified(SignedType, VerificationResult<SignedType>.VerificationError)
    case verified(SignedType)

    public enum VerificationError: Error, Equatable, LocalizedError {
        case revokedCertificate
        case invalidCertificateChain
        case invalidDeviceVerification
        case invalidEncoding
        case invalidSignature
        case missingRequiredProperties

        public var errorDescription: String? {
            switch self {
            case .revokedCertificate: return "O certificado foi revogado."
            case .invalidCertificateChain: return "A cadeia de certificados é inválida."
            case .invalidDeviceVerification: return "A verificação do dispositivo falhou."
            case .invalidEncoding: return "A codificação é inválida."
            case .invalidSignature: return "A assinatura é inválida."
            case .missingRequiredProperties: return "Faltam propriedades obrigatórias."
            }
        }
    }

    public var payloadValue: SignedType {
        get throws {
            switch self {
            case .verified(let v): return v
            case .unverified(_, let e): throw e
            }
        }
    }

    public var unsafePayloadValue: SignedType {
        switch self {
        case .verified(let v): return v
        case .unverified(let v, _): return v
        }
    }
}

extension VerificationResult: Equatable where SignedType: Equatable {
    public static func == (a: VerificationResult, b: VerificationResult) -> Bool {
        switch (a, b) {
        case (.verified(let x), .verified(let y)): return x == y
        case (.unverified(let x, let e), .unverified(let y, let f)): return x == y && e == f
        default: return false
        }
    }
}

extension VerificationResult: Hashable where SignedType: Hashable {
    public func hash(into h: inout Hasher) {
        switch self {
        case .verified(let v): h.combine(1); h.combine(v)
        case .unverified(let v, let e): h.combine(0); h.combine(v); h.combine("\(e)")
        }
    }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension VerificationResult: CustomDebugStringConvertible where SignedType: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .verified(let v): return "verified(\(v.debugDescription))"
        case .unverified(let v, let e): return "unverified(\(v.debugDescription), \(e))"
        }
    }
}

extension VerificationResult where SignedType == Transaction {
    public var jwsRepresentation: String { unsafePayloadValue.jws }
    public var payloadData: Data { unsafePayloadValue.jsonRepresentation }
}

extension VerificationResult where SignedType == Product.SubscriptionInfo.RenewalInfo {
    public var jwsRepresentation: String { unsafePayloadValue.jws }
}

// ---------------------------------------------------------------- AppStore
public enum AppStore {
    public struct Environment: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let production = Environment(rawValue: "Production")
        public static let sandbox = Environment(rawValue: "Sandbox")
        public static let xcode = Environment(rawValue: "Xcode")
    }

    /// como SKPaymentQueue.canMakePayments do mOS: não há controle parental que bloqueie compras
    public static var canMakePayments: Bool { true }

    public static func sync() async throws { throw StoreKitError.noStore }
}

// ---------------------------------------------------------------- Storefront
public struct Storefront: Identifiable, Equatable, Hashable, Sendable {
    let backing: BackingValue
    init(backing: BackingValue) { self.backing = backing }

    public var id: String { backing["id"].string ?? "" }
    public var countryCode: String { backing["countryCode"].string ?? "" }

    /// sem conta na App Store
    public static var current: Storefront? { get async { nil } }
    public static var updates: Storefronts { Storefronts(items: []) }

    public struct Storefronts: AsyncSequence {
        public typealias Element = Storefront
        let items: [Storefront]
        public struct AsyncIterator: AsyncIteratorProtocol {
            var items: [Storefront]
            public mutating func next() async -> Storefront? { items.isEmpty ? nil : items.removeFirst() }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(items: items) }
    }
}

// ---------------------------------------------------------------- Product
public struct Product: Identifiable, Equatable, Hashable {
    public let backing: BackingValue
    init(backing: BackingValue) { self.backing = backing }

    public var id: String { backing["id"].string ?? "" }
    public var type: ProductType { ProductType(rawValue: backing["type"].string ?? "") }
    public var displayName: String { backing["displayName"].string ?? "" }
    public var description: String { backing["description"].string ?? "" }
    public var displayPrice: String { backing["displayPrice"].string ?? "" }
    public var isFamilyShareable: Bool { backing["isFamilyShareable"].bool ?? false }
    public var subscription: SubscriptionInfo? {
        let s = backing["subscription"]
        return s.isNil ? nil : SubscriptionInfo(backing: s)
    }
    public var jsonRepresentation: Data { backing.jsonData }

    public static func == (a: Product, b: Product) -> Bool { a.backing == b.backing }
    public func hash(into h: inout Hasher) { h.combine(backing) }

    /// a loja não responde: StoreKitError.networkError
    public static func products<Identifiers: Collection>(for identifiers: Identifiers) async throws -> [Product]
        where Identifiers.Element == String {
        throw StoreKitError.noStore
    }

    public func purchase(options: Set<PurchaseOption> = []) async throws -> PurchaseResult {
        throw StoreKitError.noStore
    }

    public struct ProductType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let consumable = ProductType(rawValue: "Consumable")
        public static let nonConsumable = ProductType(rawValue: "Non-Consumable")
        public static let nonRenewable = ProductType(rawValue: "Non-Renewing Subscription")
        public static let autoRenewable = ProductType(rawValue: "Auto-Renewable Subscription")
        public static let subscriptionBundle = ProductType(rawValue: "Subscription Bundle")
        public static let subscriptionSuite = ProductType(rawValue: "Subscription Suite")
    }

    public enum PurchaseResult {
        case success(VerificationResult<Transaction>)
        case userCancelled
        case pending
    }

    public enum PurchaseError: Error, LocalizedError {
        case invalidQuantity
        case productUnavailable
        case purchaseNotAllowed
        case ineligibleForOffer
        case invalidOfferIdentifier
        case invalidOfferPrice
        case invalidOfferSignature
        case missingOfferParameters
        case paymentMethodBindingConfigurationRequired

        public var errorDescription: String? { "\(self)" }
    }

    public struct PurchaseOption: Equatable, Hashable {
        let key: String
        let value: BackingValue
        init(key: String, value: BackingValue) { self.key = key; self.value = value }

        public static func appAccountToken(_ token: UUID) -> PurchaseOption {
            PurchaseOption(key: "appAccountToken", value: .string(token.uuidString))
        }
        public static func quantity(_ quantity: Int) -> PurchaseOption {
            PurchaseOption(key: "quantity", value: .number(Double(quantity)))
        }
        public static func simulatesAskToBuyInSandbox(_ simulatesAskToBuy: Bool) -> PurchaseOption {
            PurchaseOption(key: "simulatesAskToBuyInSandbox", value: .bool(simulatesAskToBuy))
        }
        public static func promotionalOffer(offerID: String, keyID: String, nonce: UUID, signature: Data,
                                            timestamp: Int) -> PurchaseOption {
            PurchaseOption(key: "promotionalOffer", value: .dictionary([
                "offerID": .string(offerID), "keyID": .string(keyID), "nonce": .string(nonce.uuidString),
                "signature": .string(signature.base64EncodedString()), "timestamp": .number(Double(timestamp)),
            ]))
        }
        public static func custom(key: String, value: String) -> PurchaseOption {
            PurchaseOption(key: key, value: .string(value))
        }
        public static func custom(key: String, value: Data) -> PurchaseOption {
            PurchaseOption(key: key, value: .string(value.base64EncodedString()))
        }
    }

    public struct SubscriptionPeriod: Equatable, Hashable {
        public let unit: Unit
        public let value: Int
        @usableFromInline init(unit: Unit, value: Int) { self.unit = unit; self.value = value }

        public enum Unit: Equatable, Hashable, CustomDebugStringConvertible {
            case day
            case week
            case month
            case year

            public static func == (a: Unit, b: Unit) -> Bool {
                switch (a, b) {
                case (.day, .day), (.week, .week), (.month, .month), (.year, .year): return true
                default: return false
                }
            }
            public var debugDescription: String {
                switch self {
                case .day: return "day"
                case .week: return "week"
                case .month: return "month"
                case .year: return "year"
                }
            }
            public var localizedDescription: String {
                switch self {
                case .day: return "dia"
                case .week: return "semana"
                case .month: return "mês"
                case .year: return "ano"
                }
            }
        }

        /// o período como intervalo de datas a partir de referenceDate, no formato pedido pelo app
        public func formatted<S: FormatStyle>(_ style: S, referenceDate: Date) -> S.FormatOutput
            where S.FormatInput == Range<Date> {
            let cal = Calendar(identifier: .gregorian)
            let comp: Calendar.Component
            var n = value
            switch unit {
            case .day: comp = .day
            case .week: comp = .day; n *= 7
            case .month: comp = .month
            case .year: comp = .year
            }
            let end = cal.date(byAdding: comp, value: n, to: referenceDate) ?? referenceDate
            return style.format(referenceDate..<max(end, referenceDate))
        }

        /// "P1M", "P2W"...: ISO 8601 como no JSON da App Store
        init?(iso: String) {
            var s = Substring(iso)
            guard s.hasPrefix("P") else { return nil }
            s = s.dropFirst()
            guard let u = s.last, let n = Int(s.dropLast()) else { return nil }
            switch u {
            case "D": self.init(unit: .day, value: n)
            case "W": self.init(unit: .week, value: n)
            case "M": self.init(unit: .month, value: n)
            case "Y": self.init(unit: .year, value: n)
            default: return nil
            }
        }
    }

    public struct SubscriptionOffer: Equatable, Hashable {
        let backing: BackingValue
        init(backing: BackingValue) { self.backing = backing }

        public var id: String? { backing["id"].string }
        public var type: OfferType { OfferType(rawValue: backing["type"].string ?? "") }
        public var displayPrice: String { backing["displayPrice"].string ?? "" }
        public var period: SubscriptionPeriod {
            SubscriptionPeriod(iso: backing["period"].string ?? "") ?? SubscriptionPeriod(unit: .day, value: 0)
        }
        public var periodCount: Int { backing["periodCount"].int ?? 1 }
        public var paymentMode: PaymentMode { PaymentMode(rawValue: backing["paymentMode"].string ?? "") }

        public struct OfferType: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static let introductory = OfferType(rawValue: "introductory")
            public static let promotional = OfferType(rawValue: "promotional")
            public static let winBack = OfferType(rawValue: "Winback")
        }

        public struct PaymentMode: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static let freeTrial = PaymentMode(rawValue: "freeTrial")
            public static let payAsYouGo = PaymentMode(rawValue: "payAsYouGo")
            public static let payUpFront = PaymentMode(rawValue: "payUpFront")
        }
    }

    public struct SubscriptionInfo: Equatable, Hashable {
        @usableFromInline let backing: BackingValue
        init(backing: BackingValue) { self.backing = backing }

        public var subscriptionGroupID: String { backing["subscriptionGroupID"].string ?? "" }
        public var subscriptionPeriod: SubscriptionPeriod {
            SubscriptionPeriod(iso: backing["subscriptionPeriod"].string ?? "") ?? SubscriptionPeriod(unit: .month, value: 1)
        }
        public var introductoryOffer: SubscriptionOffer? {
            let o = backing["introductoryOffer"]
            return o.isNil ? nil : SubscriptionOffer(backing: o)
        }
        public var promotionalOffers: [SubscriptionOffer] {
            if case .array(let a) = backing["promotionalOffers"] { return a.map { SubscriptionOffer(backing: $0) } }
            return []
        }

        /// sem histórico de compras nem oferta da loja
        public static func isEligibleForIntroOffer(for groupID: String) async -> Bool { false }

        public static func status(for groupID: String) async throws -> [Status] { throw StoreKitError.noStore }

        public struct RenewalState: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: Int
            public init(rawValue: Int) { self.rawValue = rawValue }
            public static let subscribed = RenewalState(rawValue: 1)
            public static let expired = RenewalState(rawValue: 2)
            public static let inBillingRetryPeriod = RenewalState(rawValue: 3)
            public static let inGracePeriod = RenewalState(rawValue: 4)
            public static let revoked = RenewalState(rawValue: 5)
        }

        public struct RenewalInfo: Equatable, Hashable {
            @usableFromInline let backing: BackingValue
            let jws: String
            init(backing: BackingValue, jws: String = "") { self.backing = backing; self.jws = jws }

            public var currentProductID: String { backing["autoRenewProductId"].string ?? backing["productId"].string ?? "" }
            public var willAutoRenew: Bool { backing["autoRenewStatus"].int == 1 }
            public var renewalDate: Date? { backing["renewalDate"].date }
            public var recentSubscriptionStartDate: Date { backing["recentSubscriptionStartDate"].date ?? Date(timeIntervalSince1970: 0) }
            public var offerType: Transaction.OfferType? { backing["offerType"].int.map { Transaction.OfferType(rawValue: $0) } }
            public var jsonRepresentation: Data { backing.jsonData }
        }

        public struct Status: Equatable, Hashable {
            public let state: RenewalState
            public let transaction: VerificationResult<Transaction>
            public let renewalInfo: VerificationResult<RenewalInfo>
            init(state: RenewalState, transaction: VerificationResult<Transaction>, renewalInfo: VerificationResult<RenewalInfo>) {
                self.state = state
                self.transaction = transaction
                self.renewalInfo = renewalInfo
            }
        }
    }
}

// ---------------------------------------------------------------- Transaction
public struct Transaction: Identifiable, Equatable, Hashable, CustomDebugStringConvertible {
    public let backing: BackingValue
    let jws: String
    init(backing: BackingValue, jws: String = "") { self.backing = backing; self.jws = jws }

    public var id: UInt64 { backing["transactionId"].uint64 ?? 0 }
    public var originalID: UInt64 { backing["originalTransactionId"].uint64 ?? id }
    public var webOrderLineItemID: String? { backing["webOrderLineItemId"].string }
    public var productID: String { backing["productId"].string ?? "" }
    public var subscriptionGroupID: String? { backing["subscriptionGroupIdentifier"].string }
    public var appBundleID: String { backing["bundleId"].string ?? "" }
    public var purchaseDate: Date { backing["purchaseDate"].date ?? Date(timeIntervalSince1970: 0) }
    public var originalPurchaseDate: Date { backing["originalPurchaseDate"].date ?? purchaseDate }
    public var signedDate: Date { backing["signedDate"].date ?? purchaseDate }
    public var expirationDate: Date? { backing["expiresDate"].date }
    public var purchasedQuantity: Int { backing["quantity"].int ?? 1 }
    public var isUpgraded: Bool { backing["isUpgraded"].bool ?? false }
    public var offerType: OfferType? { backing["offerType"].int.map { OfferType(rawValue: $0) } }
    public var offerID: String? { backing["offerIdentifier"].string }
    public var revocationDate: Date? { backing["revocationDate"].date }
    public var revocationReason: RevocationReason? { backing["revocationReason"].int.map { RevocationReason(rawValue: $0) } }
    public var productType: Product.ProductType { Product.ProductType(rawValue: backing["type"].string ?? "") }
    public var appAccountToken: UUID? { backing["appAccountToken"].string.flatMap { UUID(uuidString: $0) } }
    public var environment: AppStore.Environment { AppStore.Environment(rawValue: backing["environment"].string ?? "Production") }
    public var ownershipType: OwnershipType { OwnershipType(rawValue: backing["inAppOwnershipType"].string ?? "PURCHASED") }
    public var reason: Reason { Reason(rawValue: backing["transactionReason"].string ?? "PURCHASE") }
    public var offer: Offer? {
        guard offerType != nil || !backing["offerDiscountType"].isNil else { return nil }
        return Offer(backing: backing)
    }
    public var jsonRepresentation: Data { backing.jsonData }

    /// não há loja: nenhuma assinatura tem estado
    public var subscriptionStatus: Product.SubscriptionInfo.Status? { get async { nil } }

    /// nada a avisar à loja
    public func finish() async {}

    public static func == (a: Transaction, b: Transaction) -> Bool { a.backing == b.backing && a.jws == b.jws }
    public func hash(into h: inout Hasher) { h.combine(backing) }
    public var debugDescription: String { backing.jsonText }

    public static var updates: Transactions { Transactions(items: []) }
    public static var all: Transactions { Transactions(items: []) }
    public static var currentEntitlements: Transactions { Transactions(items: []) }
    public static var unfinished: Transactions { Transactions(items: []) }
    public static func latest(for productID: String) async -> VerificationResult<Transaction>? { nil }
    public static func currentEntitlement(for productID: String) async -> VerificationResult<Transaction>? { nil }

    public struct Transactions: AsyncSequence {
        public typealias Element = VerificationResult<Transaction>
        let items: [VerificationResult<Transaction>]
        public struct AsyncIterator: AsyncIteratorProtocol {
            var items: [VerificationResult<Transaction>]
            public mutating func next() async -> VerificationResult<Transaction>? {
                items.isEmpty ? nil : items.removeFirst()
            }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(items: items) }
    }

    public enum RefundRequestStatus: Equatable, Hashable {
        case userCancelled
        case success
    }

    public enum RefundRequestError: Error, Equatable, Hashable, LocalizedError {
        case duplicateRequest
        case failed
        case ineligible

        public var errorDescription: String? {
            switch self {
            case .duplicateRequest: return "Já existe um pedido de reembolso para esta transação."
            case .failed: return "O pedido de reembolso falhou."
            case .ineligible: return "Esta transação não pode ser reembolsada."
            }
        }
    }

    public struct OfferType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let introductory = OfferType(rawValue: 1)
        public static let promotional = OfferType(rawValue: 2)
        public static let code = OfferType(rawValue: 3)
        public static let winBack = OfferType(rawValue: 4)
    }

    public struct RevocationReason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let other = RevocationReason(rawValue: 0)
        public static let developerIssue = RevocationReason(rawValue: 1)
    }

    public struct OwnershipType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let purchased = OwnershipType(rawValue: "PURCHASED")
        public static let familyShared = OwnershipType(rawValue: "FAMILY_SHARED")
    }

    public struct Reason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let purchase = Reason(rawValue: "PURCHASE")
        public static let renewal = Reason(rawValue: "RENEWAL")
    }

    public struct Offer: Equatable, Hashable {
        let backing: BackingValue
        init(backing: BackingValue) { self.backing = backing }
        public var id: String? { backing["offerIdentifier"].string }
        public var type: OfferType { OfferType(rawValue: backing["offerType"].int ?? 0) }
        public var paymentMode: PaymentMode? { backing["offerDiscountType"].string.map { PaymentMode(rawValue: $0) } }

        public struct PaymentMode: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static let freeTrial = PaymentMode(rawValue: "FREE_TRIAL")
            public static let payAsYouGo = PaymentMode(rawValue: "PAY_AS_YOU_GO")
            public static let payUpFront = PaymentMode(rawValue: "PAY_UP_FRONT")
        }
    }

    /// para os testes: um Transaction a partir do payload JSON de um JWS
    init?(jsonPayload: Data) {
        guard let b = BackingValue.parse(jsonPayload), case .dictionary = b else { return nil }
        self.init(backing: b)
    }
}

// ---------------------------------------------------------------- AppTransaction
public struct AppTransaction: Equatable, Hashable {
    public let backing: BackingValue
    let jws: String
    init(backing: BackingValue, jws: String = "") { self.backing = backing; self.jws = jws }

    public var environment: AppStore.Environment { AppStore.Environment(rawValue: backing["receiptType"].string ?? "Production") }
    public var bundleID: String { backing["bundleId"].string ?? "" }
    public var appVersion: String { backing["applicationVersion"].string ?? "" }
    public var originalAppVersion: String { backing["originalApplicationVersion"].string ?? "" }
    public var originalPurchaseDate: Date { backing["originalPurchaseDate"].date ?? Date(timeIntervalSince1970: 0) }
    public var jsonRepresentation: Data { backing.jsonData }

    /// sem recibo da App Store no mOS
    public static var shared: VerificationResult<AppTransaction> { get async throws { throw StoreKitError.noStore } }
    public static func refresh() async throws -> VerificationResult<AppTransaction> { throw StoreKitError.noStore }
}

// ---------------------------------------------------------------- PurchaseIntent
public struct PurchaseIntent: Equatable, Hashable {
    public let product: Product
    init(product: Product) { self.product = product }
    public var id: String { product.id }

    /// a App Store nunca manda intenção de compra ao mOS
    public static var intents: PurchaseIntents { PurchaseIntents() }

    public struct PurchaseIntents: AsyncSequence {
        public typealias Element = PurchaseIntent
        public struct AsyncIterator: AsyncIteratorProtocol {
            public mutating func next() async -> PurchaseIntent? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }
}
