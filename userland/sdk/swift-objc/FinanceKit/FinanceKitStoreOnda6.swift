// mOS — overlay Swift do FinanceKit: FinanceStore, as consultas (AccountQuery, AccountBalanceQuery, TransactionQuery
// e os predicados prontos), o histórico como AsyncSequence, a entrega em segundo plano e o FinanceError, com as
// assinaturas do FinanceKit.swiftinterface do SDK; o código é do mOS.
//
// Como num Mac: os dados financeiros do Wallet e os pedidos só existem no iPhone. FinanceStore.isDataAvailable(_:)
// responde false, authorizationStatus() fica em .notDetermined até o app pedir acesso e, depois do pedido (que não
// tem a quem perguntar), em .denied. Toda consulta, todo histórico e as operações de pedidos lançam
// FinanceError.dataRestricted com o tipo de dado pedido, o erro documentado do framework para dados indisponíveis.
// Nada aqui fabrica conta, saldo ou transação.
import Foundation
import Dispatch

// MARK: - FinanceError

/// Os erros do FinanceKit.
public enum FinanceError: CustomNSError, LocalizedError, Equatable, Sendable, Codable {
    case dataRestricted(FinanceStore.DataType)
    case unknown
    case historyTokenInvalid

    /// os códigos seguem a ordem dos casos públicos (o valor da Apple não foi conferido)
    public var errorCode: Int {
        switch self {
        case .dataRestricted: return 0
        case .unknown: return 1
        case .historyTokenInvalid: return 2
        }
    }

    public var errorUserInfo: [String: Any] {
        // as chaves como String: no Foundation do mOS NSLocalizedDescriptionKey chega como NSString
        var info: [String: Any] = [:]
        if let d = errorDescription { info["NSLocalizedDescription"] = d }
        if let r = failureReason { info["NSLocalizedFailureReason"] = r }
        return info
    }

    /// o domínio padrão de um erro Swift deste tipo
    public static var errorDomain: String {
        "FinanceKit.FinanceError"
    }

    public var errorDescription: String? {
        switch self {
        case .dataRestricted(let tipo):
            switch tipo {
            case .orders: return "Order data is restricted on this device."
            case .financialData: return "Financial data is restricted on this device."
            }
        case .unknown: return "An unknown FinanceKit error occurred."
        case .historyTokenInvalid: return "The history token is invalid."
        }
    }

    public var failureReason: String? {
        switch self {
        case .dataRestricted: return "The requested data isn't available to this app on this device."
        case .unknown: return nil
        case .historyTokenInvalid: return "The history token no longer refers to a valid point in the change history."
        }
    }
}

// MARK: - FinanceStore

/// O ponto de acesso aos dados financeiros do aparelho. Num Mac não há esses dados: veja o comentário do arquivo.
public class FinanceStore: @unchecked Sendable {
    public static let shared: FinanceStore = FinanceStore()

    /// estado do processo: o pedido de autorização já feito e as entregas em segundo plano registradas
    internal let _fila = DispatchQueue(label: "mos.financekit.store")
    internal var _autorizacaoPedida = false
    internal var _entregas: [FinanceStore.BackgroundDataType: FinanceStore.UpdateFrequency] = [:]

    internal init() {}
}

// MARK: - tipos de dado e disponibilidade

extension FinanceStore {
    /// Os tipos de dado do FinanceKit.
    public enum DataType: Equatable, Hashable, Sendable, Codable {
        case orders
        case financialData
    }
}

extension FinanceStore {
    /// Os dados do Wallet (pedidos e dados financeiros) só existem no iPhone; num Mac os dois tipos são indisponíveis.
    public static func isDataAvailable(_ type: FinanceStore.DataType) -> Bool {
        switch type {
        case .orders: return false          // sem o Wallet do iPhone não há pedidos
        case .financialData: return false   // sem o Wallet do iPhone não há contas nem transações
        }
    }
}

// MARK: - autorização

extension FinanceStore {
    /// .notDetermined até o app pedir acesso; depois, .denied (veja requestAuthorization())
    public func authorizationStatus() async throws -> AuthorizationStatus {
        return _fila.sync { () -> AuthorizationStatus in
            _autorizacaoPedida ? .denied : .notDetermined
        }
    }

    /// Sem dados financeiros no aparelho não há o que conceder: o pedido termina negado, como quando o usuário recusa,
    /// e authorizationStatus() passa a responder .denied.
    public func requestAuthorization() async throws -> AuthorizationStatus {
        _fila.sync { _autorizacaoPedida = true }
        return .denied
    }
}

// MARK: - consultas

/// Uma consulta de contas: ordenação, filtro, limite e deslocamento.
public struct AccountQuery: @unchecked Sendable {
    internal let sortDescriptors: [SortDescriptor<Account>]
    internal let predicate: Predicate<Account>?
    internal let limit: Int?
    internal let offset: Int?

    public init(sortDescriptors: [SortDescriptor<Account>] = [], predicate: Predicate<Account>? = nil, limit: Int? = nil,
                offset: Int? = nil) {
        self.sortDescriptors = sortDescriptors
        self.predicate = predicate
        self.limit = limit
        self.offset = offset
    }
}

/// Uma consulta de saldos de conta: ordenação, filtro, limite e deslocamento.
public struct AccountBalanceQuery: @unchecked Sendable {
    internal let sortDescriptors: [SortDescriptor<AccountBalance>]
    internal let predicate: Predicate<AccountBalance>?
    internal let limit: Int?
    internal let offset: Int?

    public init(sortDescriptors: [SortDescriptor<AccountBalance>] = [], predicate: Predicate<AccountBalance>? = nil,
                limit: Int? = nil, offset: Int? = nil) {
        self.sortDescriptors = sortDescriptors
        self.predicate = predicate
        self.limit = limit
        self.offset = offset
    }
}

/// Uma consulta de transações: ordenação, filtro, limite e deslocamento.
public struct TransactionQuery: @unchecked Sendable {
    internal let sortDescriptors: [SortDescriptor<Transaction>]
    internal let predicate: Predicate<Transaction>?
    internal let limit: Int?
    internal let offset: Int?

    public init(sortDescriptors: [SortDescriptor<Transaction>] = [], predicate: Predicate<Transaction>? = nil,
                limit: Int? = nil, offset: Int? = nil) {
        self.sortDescriptors = sortDescriptors
        self.predicate = predicate
        self.limit = limit
        self.offset = offset
    }
}

/// os predicados prontos de saldo: o saldo pedido (disponível ou contábil) existe e a data dele está em
/// [início, fim), ou a partir do início quando não há fim. As expressões são as mesmas que a macro #Predicate gera.
internal enum _FKPredicados {
    static func saldo(_ caminho: Swift.KeyPath<AccountBalance, Balance?> & Sendable, desde inicio: Date,
                      ate fim: Date?) -> Predicate<AccountBalance> {
        guard let fim = fim else {
            return Predicate<AccountBalance>({ (b: PredicateExpressions.Variable<AccountBalance>) -> any StandardPredicateExpression<Bool> in
                return PredicateExpressions.build_NilCoalesce(
                    lhs: PredicateExpressions.build_flatMap(PredicateExpressions.build_KeyPath(root: b, keyPath: caminho)) {
                        (x: PredicateExpressions.Variable<Balance>) in
                        PredicateExpressions.build_Comparison(
                            lhs: PredicateExpressions.build_KeyPath(root: x, keyPath: \Balance.asOfDate),
                            rhs: PredicateExpressions.build_Arg(inicio),
                            op: .greaterThanOrEqual)
                    },
                    rhs: PredicateExpressions.build_Arg(false))
            })
        }
        return Predicate<AccountBalance>({ (b: PredicateExpressions.Variable<AccountBalance>) -> any StandardPredicateExpression<Bool> in
            return PredicateExpressions.build_NilCoalesce(
                lhs: PredicateExpressions.build_flatMap(PredicateExpressions.build_KeyPath(root: b, keyPath: caminho)) {
                    (x: PredicateExpressions.Variable<Balance>) in
                    PredicateExpressions.build_Conjunction(
                        lhs: PredicateExpressions.build_Comparison(
                            lhs: PredicateExpressions.build_KeyPath(root: x, keyPath: \Balance.asOfDate),
                            rhs: PredicateExpressions.build_Arg(inicio),
                            op: .greaterThanOrEqual),
                        rhs: PredicateExpressions.build_Comparison(
                            lhs: PredicateExpressions.build_KeyPath(root: x, keyPath: \Balance.asOfDate),
                            rhs: PredicateExpressions.build_Arg(fim),
                            op: .lessThan))
                },
                rhs: PredicateExpressions.build_Arg(false))
        })
    }
}

extension AccountBalanceQuery {
    /// os saldos cujo saldo disponível tem data a partir de startDate (e antes de endDate, se houver)
    public static func predicate(availableSince startDate: Date, until endDate: Date? = nil) -> Predicate<AccountBalance> {
        _FKPredicados.saldo(\AccountBalance.available, desde: startDate, ate: endDate)
    }

    /// os saldos cujo saldo contábil tem data a partir de startDate (e antes de endDate, se houver)
    public static func predicate(bookedSince startDate: Date, until endDate: Date? = nil) -> Predicate<AccountBalance> {
        _FKPredicados.saldo(\AccountBalance.booked, desde: startDate, ate: endDate)
    }
}

extension TransactionQuery {
    /// as transações com um dos códigos de categoria dados (transação sem código não casa)
    public static func predicate(forMerchantCategoryCodes merchantCategoryCodes: [MerchantCategoryCode]) -> Predicate<Transaction> {
        let codigos: [MerchantCategoryCode?] = merchantCategoryCodes.map { Optional($0) }
        return Predicate<Transaction>({ (t: PredicateExpressions.Variable<Transaction>) -> any StandardPredicateExpression<Bool> in
            return PredicateExpressions.build_contains(
                PredicateExpressions.build_Arg(codigos),
                PredicateExpressions.build_KeyPath(root: t, keyPath: \Transaction.merchantCategoryCode))
        })
    }

    /// as transações num dos estados dados
    public static func predicate(forStatuses statuses: [TransactionStatus]) -> Predicate<Transaction> {
        return Predicate<Transaction>({ (t: PredicateExpressions.Variable<Transaction>) -> any StandardPredicateExpression<Bool> in
            return PredicateExpressions.build_contains(
                PredicateExpressions.build_Arg(statuses),
                PredicateExpressions.build_KeyPath(root: t, keyPath: \Transaction.status))
        })
    }

    /// as transações de um dos tipos dados
    public static func predicate(forTransactionTypes transactionTypes: [TransactionType]) -> Predicate<Transaction> {
        return Predicate<Transaction>({ (t: PredicateExpressions.Variable<Transaction>) -> any StandardPredicateExpression<Bool> in
            return PredicateExpressions.build_contains(
                PredicateExpressions.build_Arg(transactionTypes),
                PredicateExpressions.build_KeyPath(root: t, keyPath: \Transaction.transactionType))
        })
    }
}

extension FinanceStore {
    /// sem dados financeiros no aparelho: lança FinanceError.dataRestricted(.financialData)
    public func accounts(query: AccountQuery) async throws -> [Account] {
        throw FinanceError.dataRestricted(.financialData)
    }

    /// sem dados financeiros no aparelho: lança FinanceError.dataRestricted(.financialData)
    public func accountBalances(query: AccountBalanceQuery) async throws -> [AccountBalance] {
        throw FinanceError.dataRestricted(.financialData)
    }

    /// sem dados financeiros no aparelho: lança FinanceError.dataRestricted(.financialData)
    public func transactions(query: TransactionQuery) async throws -> [Transaction] {
        throw FinanceError.dataRestricted(.financialData)
    }
}

// MARK: - histórico

/// o erro que um histórico entrega uma vez; depois o iterador termina (nil), como manda o AsyncIteratorProtocol
internal final class _FKFalhaUnica: @unchecked Sendable {
    private let fila = DispatchQueue(label: "mos.financekit.historico")
    private var entregue = false
    internal let erro: FinanceError

    internal init(_ erro: FinanceError) {
        self.erro = erro
    }

    /// true só na primeira chamada
    internal func primeira() -> Bool {
        fila.sync { () -> Bool in
            if entregue { return false }
            entregue = true
            return true
        }
    }
}

extension FinanceStore {
    /// Um ponto do histórico de mudanças, para retomar dali.
    public struct HistoryToken: Codable, Equatable, @unchecked Sendable {
        /// o identificador do ponto do histórico
        internal let marcador: String

        internal init(marcador: String) {
            self.marcador = marcador
        }
    }

    /// As mudanças de um trecho do histórico.
    public struct Changes<Model> where Model: Identifiable {
        public let inserted: [Model]
        public let updated: [Model]
        public let deleted: [Model.ID]
        public let newToken: FinanceStore.HistoryToken

        internal init(inserted: [Model], updated: [Model], deleted: [Model.ID], newToken: FinanceStore.HistoryToken) {
            self.inserted = inserted
            self.updated = updated
            self.deleted = deleted
            self.newToken = newToken
        }
    }

    /// O histórico de mudanças como AsyncSequence. Num Mac o primeiro next() lança o FinanceError.dataRestricted e o
    /// seguinte termina a sequência.
    public struct History<Model>: AsyncSequence, Sendable where Model: Identifiable {
        internal let erro: FinanceError

        internal init(erro: FinanceError) {
            self.erro = erro
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal let estado: _FKFalhaUnica

            internal init(estado: _FKFalhaUnica) {
                self.estado = estado
            }

            public func next() async throws -> FinanceStore.Changes<Model>? {
                if estado.primeira() { throw estado.erro }
                return nil
            }

            public typealias Element = FinanceStore.Changes<Model>
        }

        public typealias AsyncIterator = FinanceStore.History<Model>.Iterator
        public typealias Element = FinanceStore.Changes<Model>

        public func makeAsyncIterator() -> FinanceStore.History<Model>.Iterator {
            Iterator(estado: _FKFalhaUnica(erro))
        }
    }
}

extension FinanceStore.Changes: Sendable where Model: Sendable, Model.ID: Sendable {}

// o FinanceKit da Apple também tem estas conformidades (fora do .swiftinterface público)
extension FinanceStore.HistoryToken: CustomStringConvertible {
    public var description: String {
        "HistoryToken(\(marcador))"
    }
}

extension FinanceStore.Changes: CustomStringConvertible {
    public var description: String {
        "Changes(inserted: \(inserted.count), updated: \(updated.count), deleted: \(deleted.count), newToken: \(newToken))"
    }
}

extension FinanceStore {
    public func accountHistory(since token: FinanceStore.HistoryToken? = nil,
                               isMonitoring: Bool = true) -> FinanceStore.History<Account> {
        FinanceStore.History<Account>(erro: .dataRestricted(.financialData))
    }

    public func accountBalanceHistory(forAccountID accountID: UUID, since token: FinanceStore.HistoryToken? = nil,
                                      isMonitoring: Bool = true) -> FinanceStore.History<AccountBalance> {
        FinanceStore.History<AccountBalance>(erro: .dataRestricted(.financialData))
    }

    public func transactionHistory(forAccountID accountID: UUID, since token: FinanceStore.HistoryToken? = nil,
                                   isMonitoring: Bool = true) -> FinanceStore.History<Transaction> {
        FinanceStore.History<Transaction>(erro: .dataRestricted(.financialData))
    }
}

// MARK: - entrega em segundo plano

extension FinanceStore {
    /// Os tipos de dado que a extensão de entrega em segundo plano recebe.
    public enum BackgroundDataType: Codable, Equatable, Hashable, Sendable {
        case accounts
        case accountBalances
        case transactions
    }

    /// Com que frequência o sistema acorda a extensão de entrega em segundo plano.
    public enum UpdateFrequency: Codable, Equatable, Hashable, Sendable {
        case hourly
        case daily
        case weekly
    }
}

extension FinanceStore {
    /// Registra o pedido de entrega para o processo. Sem dados financeiros no aparelho, a extensão nunca é acordada.
    public func enableBackgroundDelivery(for types: [FinanceStore.BackgroundDataType],
                                         frequency: FinanceStore.UpdateFrequency) {
        _fila.sync {
            for t in types { _entregas[t] = frequency }
        }
    }

    public func disableBackgroundDelivery(for types: [FinanceStore.BackgroundDataType]) {
        _fila.sync {
            for t in types { _entregas[t] = nil }
        }
    }

    public func disableAllBackgroundDelivery() {
        _fila.sync {
            _entregas.removeAll()
        }
    }
}

/// O que a extensão de entrega em segundo plano implementa.
public protocol BackgroundDeliveryExtensionProviding {
    func didReceiveData(for types: [FinanceStore.BackgroundDataType]) async
    func willTerminate() async
}

// MARK: - pedidos (Wallet Orders)

extension FinanceStore {
    /// O resultado de procurar um pedido no Wallet.
    public enum ContainsOrderResult: CaseIterable, Hashable, Sendable, Codable {
        case exists
        case notFound
        case newerExists
        case olderExists
    }

    /// O resultado de adicionar um pedido ao Wallet.
    public enum SaveOrderResult: CaseIterable, Hashable, Sendable, Codable {
        case added
        case cancelled
        case newerExisting
    }
}

// o FinanceKit da Apple também tem a descrição do SaveOrderResult (fora do .swiftinterface público)
extension FinanceStore.SaveOrderResult: CustomStringConvertible {
    public var description: String {
        switch self {
        case .added: return "added"
        case .cancelled: return "cancelled"
        case .newerExisting: return "newerExisting"
        }
    }
}

extension FinanceStore {
    /// sem o Wallet do iPhone: lança FinanceError.dataRestricted(.orders)
    public func containsOrder(matching fqoid: FullyQualifiedOrderIdentifier,
                              updatedDate: Date? = nil) async throws -> FinanceStore.ContainsOrderResult {
        throw FinanceError.dataRestricted(.orders)
    }

    /// sem o Wallet do iPhone: lança FinanceError.dataRestricted(.orders)
    public func saveOrder(signedArchive: Data) async throws -> FinanceStore.SaveOrderResult {
        throw FinanceError.dataRestricted(.orders)
    }
}
