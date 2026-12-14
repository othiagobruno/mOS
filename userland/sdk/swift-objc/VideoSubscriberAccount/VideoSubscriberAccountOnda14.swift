// mOS — overlay Swift do VideoSubscriberAccount (onda 14): os tipos de valor VSUserAccount e VSAppleSubscription,
// as contas do VSUserAccountManager com async/await e o token de login automático, sobre as classes ObjC do libSystem
// (classes_sdk_tab.c e videosubscriberaccount_onda14.c, que guarda as contas nas preferências do app; o mOS não tem
// o videosubscriptionsd). Código próprio; só os nomes e as assinaturas vêm do SDK.

public import Foundation

// MARK: - ponte (o importador desta variante não faz a ponte NSString/NSArray/NSDate/NSURL sozinho)

@inline(__always) func _vsS(_ n: NSString?) -> String? { n.map { String._unconditionallyBridgeFromObjectiveC($0) } }
@inline(__always) func _vsNS(_ s: String?) -> NSString? { s.map { $0 as NSString } }
func _vsStrings(_ a: NSArray?) -> [String]? {
    guard let a else { return nil }
    var r: [String] = []
    for i in 0..<a.count { if let v = a.object(at: i) as? NSString { r.append(String._unconditionallyBridgeFromObjectiveC(v)) } }
    return r
}
func _vsNSArray(_ itens: [String]?) -> NSArray? {
    guard let itens else { return nil }
    let objs: [AnyObject] = itens.map { $0 as NSString }
    return objs.withUnsafeBufferPointer { b in
        NSArray(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}
func _vsURL(_ n: NSURL?) -> URL? { n.flatMap { _vsS($0.absoluteString) }.flatMap { URL(string: $0) } }
func _vsNSURL(_ u: URL?) -> NSURL? { u.map { $0 as NSURL } }
func _vsDate(_ d: NSDate?) -> Date? { d.map { Date(timeIntervalSince1970: $0.timeIntervalSince1970) } }
func _vsNSDate(_ d: Date?) -> NSDate? { d.map { NSDate(timeIntervalSince1970: $0.timeIntervalSince1970) } }

// MARK: - VSAppleSubscription

@available(iOS 17.4, tvOS 17.4, macOS 14.4, visionOS 1.1, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
public struct VSAppleSubscription: Sendable, Hashable {
    public var customerID: String
    public var productCodes: [String]

    public init(customerID: String, productCodes: [String]) {
        self.customerID = customerID
        self.productCodes = productCodes
    }

    public static func == (a: VSAppleSubscription, b: VSAppleSubscription) -> Bool {
        a.customerID == b.customerID && a.productCodes == b.productCodes
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(customerID)
        hasher.combine(productCodes)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }

    init(_ objc: __VSAppleSubscription) {
        customerID = _vsS(objc.customerID) ?? ""
        productCodes = _vsStrings(objc.productCodes) ?? []
    }

    var objc: __VSAppleSubscription {
        __VSAppleSubscription(customerID: customerID as NSString, productCodes: _vsNSArray(productCodes)!)
    }
}

// MARK: - VSUserAccount

@available(iOS 16.4, tvOS 16.4, macOS 13.3, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
public struct VSUserAccount: Sendable, Hashable {
    public var updateURL: URL?
    public var requiresSystemTrust: Bool = false
    public var accountProviderIdentifier: String?
    public var identifier: String?
    public var accountType: AccountType
    public var isSignedOut: Bool = false
    public var subscriptionBillingCycleEndDate: Date?
    public var tierIdentifiers: [String]?
    public var billingIdentifier: String?
    public var authenticationData: String?
    @available(iOS 17.4, tvOS 17.4, macOS 14.4, visionOS 1.1, *)
    @available(watchOS, unavailable)
    @available(macCatalyst, unavailable)
    public var appleSubscription: VSAppleSubscription? {
        get { _assinatura }
        set { _assinatura = newValue }
    }
    /// Uma conta nova não veio de nenhum aparelho; as que o sistema devolve vieram deste.
    public var isFromCurrentDevice: Bool = false
    /// Medido no Mac: uma conta nova é de um aparelho "outro" (não móvel).
    public var deviceCategory: OriginatingDeviceCategory { _categoria }

    private var _assinatura: VSAppleSubscription?
    private var _categoria: OriginatingDeviceCategory = .other

    public init(accountType: AccountType = .free, updateURL: URL?) {
        self.accountType = accountType
        self.updateURL = updateURL
    }

    public static func == (a: VSUserAccount, b: VSUserAccount) -> Bool {
        a.updateURL == b.updateURL && a.requiresSystemTrust == b.requiresSystemTrust
            && a.accountProviderIdentifier == b.accountProviderIdentifier && a.identifier == b.identifier
            && a.accountType == b.accountType && a.isSignedOut == b.isSignedOut
            && a.subscriptionBillingCycleEndDate == b.subscriptionBillingCycleEndDate
            && a.tierIdentifiers == b.tierIdentifiers && a.billingIdentifier == b.billingIdentifier
            && a.authenticationData == b.authenticationData && a._assinatura == b._assinatura
            && a.isFromCurrentDevice == b.isFromCurrentDevice && a._categoria == b._categoria
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(updateURL)
        hasher.combine(requiresSystemTrust)
        hasher.combine(accountProviderIdentifier)
        hasher.combine(identifier)
        hasher.combine(accountType)
        hasher.combine(isSignedOut)
        hasher.combine(subscriptionBillingCycleEndDate)
        hasher.combine(tierIdentifiers)
        hasher.combine(billingIdentifier)
        hasher.combine(authenticationData)
        hasher.combine(_assinatura)
        hasher.combine(isFromCurrentDevice)
        hasher.combine(_categoria)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }

    init(_ o: __VSUserAccount) {
        self.init(accountType: AccountType(rawValue: o.accountType.rawValue) ?? .free, updateURL: _vsURL(o.updateURL))
        requiresSystemTrust = o.requiresSystemTrust
        accountProviderIdentifier = _vsS(o.accountProviderIdentifier)
        identifier = _vsS(o.identifier)
        isSignedOut = o.isSignedOut
        subscriptionBillingCycleEndDate = _vsDate(o.subscriptionBillingCycleEndDate)
        tierIdentifiers = _vsStrings(o.tierIdentifiers)
        billingIdentifier = _vsS(o.billingIdentifier)
        authenticationData = _vsS(o.authenticationData)
        _assinatura = o.appleSubscription.map { VSAppleSubscription($0) }
        isFromCurrentDevice = o.isFromCurrentDevice
        _categoria = OriginatingDeviceCategory(rawValue: o.deviceCategory.rawValue) ?? .other
    }

    var objc: __VSUserAccount {
        let o = __VSUserAccount(accountType: __VSUserAccountType(rawValue: accountType.rawValue) ?? .free, update:
                                _vsNSURL(updateURL))
        o.requiresSystemTrust = requiresSystemTrust
        o.accountProviderIdentifier = _vsNS(accountProviderIdentifier)
        o.identifier = _vsNS(identifier)
        o.isSignedOut = isSignedOut
        o.subscriptionBillingCycleEndDate = _vsNSDate(subscriptionBillingCycleEndDate)
        o.tierIdentifiers = _vsNSArray(tierIdentifiers)
        o.billingIdentifier = _vsNS(billingIdentifier)
        o.authenticationData = _vsNS(authenticationData)
        o.appleSubscription = _assinatura?.objc
        return o
    }
}

@available(iOS 16.4, tvOS 16.4, macOS 13.3, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
extension VSUserAccount {
    public enum AccountType: Int, Sendable {
        case free
        case paid
    }

    public enum OriginatingDeviceCategory: Int, Sendable {
        case mobile
        case other
    }
}

// MARK: - VSUserAccountManager

@available(iOS 16.4, tvOS 16.4, macOS 13.3, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
extension VSUserAccountManager {
    /// Registra a conta no sistema (ou troca a de mesmo identifier).
    public func update(_ account: VSUserAccount) async throws {
        let o = account.objc
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<Void, any Error>) in
            self.__update(o) { erro in
                if let erro { c.resume(throwing: erro) } else { c.resume() }
            }
        }
    }

    /// As contas que o app registrou.
    public func userAccounts(options: VSUserAccountManager.QueryOptions = []) async throws -> [VSUserAccount] {
        let objs: NSArray? = try await withCheckedThrowingContinuation { c in
            self.__queryUserAccounts(options: options) { contas, erro in
                if let erro { c.resume(throwing: erro) } else { c.resume(returning: contas) }
            }
        }
        guard let objs else { return [] }
        var r: [VSUserAccount] = []
        for i in 0..<objs.count { if let o = objs.object(at: i) as? __VSUserAccount { r.append(VSUserAccount(o)) } }
        return r
    }
}

// MARK: - Login automático

@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
extension VSUserAccountManager {
    @available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
    public enum AutoSignInAuthorization {
        case notDetermined
        case granted
        case denied

        init(_ a: __VSAutoSignInAuthorization) {
            switch a {
            case .granted: self = .granted
            case .denied: self = .denied
            default: self = .notDetermined
            }
        }

        public static func == (a: AutoSignInAuthorization, b: AutoSignInAuthorization) -> Bool {
            a.codigo == b.codigo
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(codigo)
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }

        private var codigo: Int {
            switch self {
            case .notDetermined: return 0
            case .granted: return 1
            case .denied: return 2
            }
        }
    }

    @available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
    public struct AutoSignInToken {
        public var authorization: VSUserAccountManager.AutoSignInAuthorization { _autorizacao }
        public var value: String? { _valor }

        private let _autorizacao: VSUserAccountManager.AutoSignInAuthorization
        private let _valor: String?

        init(_ o: __VSAutoSignInToken?) {
            _autorizacao = o.map { AutoSignInAuthorization($0.authorization) } ?? .notDetermined
            _valor = _vsS(o?.value)
        }
    }

    @available(iOS 26.0, tvOS 26.0, *)
    @available(macOS, unavailable)
    @available(visionOS, unavailable)
    public struct AutoSignInTokenUpdateContext {
        public var authorization: VSUserAccountManager.AutoSignInAuthorization { _autorizacao }
        private let _autorizacao: VSUserAccountManager.AutoSignInAuthorization
    }

    /// O token guardado para o login automático (sem autorização do usuário: notDetermined e sem valor).
    @available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
    public var autoSignInToken: VSUserAccountManager.AutoSignInToken {
        get async throws {
            let o: __VSAutoSignInToken? = try await withCheckedThrowingContinuation { c in
                self.__queryAutoSignInToken { token, erro in
                    if let erro { c.resume(throwing: erro) } else { c.resume(returning: token) }
                }
            }
            return AutoSignInToken(o)
        }
    }

    @available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
    public func deleteAutoSignInToken() async throws {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<Void, any Error>) in
            self.__deleteAutoSignInToken { erro in
                if let erro { c.resume(throwing: erro) } else { c.resume() }
            }
        }
    }
}

@available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
extension VSUserAccountManager.AutoSignInAuthorization: Equatable {}

@available(iOS 26.0, tvOS 26.0, macOS 26.0, visionOS 26.0, *)
@available(watchOS, unavailable)
@available(macCatalyst, unavailable)
extension VSUserAccountManager.AutoSignInAuthorization: Hashable {}
