// mOS — overlay Swift do FinanceKit: os tipos de valor públicos (contas, saldos, transações, valores em moeda e os
// enums de estado), com os nomes e as conformidades do FinanceKit.swiftinterface do SDK; o código é do mOS.
// Num Mac não há dados financeiros do Wallet (o FinanceStore deste módulo nunca entrega nenhum), mas os tipos são
// completos: Codable, Equatable, Hashable e Identifiable sintetizados pelo compilador, como na Apple, e os acessores
// derivados (Account.displayName, AccountBalance.available...) com a semântica documentada.
//
// O FinanceKit da Apple declara tudo isto `@available(macOS, unavailable)`; aqui fica sem atributo de
// disponibilidade (o nome mangled não depende dele) para o código existir na fatia do macOS.
//
// Diferença conhecida de nome: no FinanceKit da Apple o Decimal é o NSDecimal importado (`So9NSDecimala`); no
// Foundation do mOS (swift-foundation) é a struct Foundation.Decimal. Os poucos símbolos com Decimal na assinatura
// (CurrencyAmount.amount, Transaction.foreignCurrencyExchangeRate) saem com o mangling do Decimal do mOS.
import Foundation

// MARK: - CurrencyAmount

/// Um valor numa moeda (código ISO 4217).
public struct CurrencyAmount: Hashable, Sendable, Codable {
    public let amount: Decimal
    public let currencyCode: String

    internal init(amount: Decimal, currencyCode: String) {
        self.amount = amount
        self.currencyCode = currencyCode
    }
}

// MARK: - CreditDebitIndicator, TransactionStatus, TransactionType

/// Se o valor entra (crédito) ou sai (débito) da conta. Codable, Hashable e o `==` vêm das implementações de
/// RawRepresentable da biblioteca padrão, como no FinanceKit da Apple (o .tbd não tem encode/hash próprios).
public enum CreditDebitIndicator: Int16, Codable, CaseIterable, Equatable, Hashable, Sendable {
    case credit
    case debit

}

/// O estado de uma transação no banco.
public enum TransactionStatus: Int16, Codable, CaseIterable, Equatable, Hashable, Sendable {
    case authorized
    case memo
    case pending
    case booked
    case rejected

}

/// O tipo de uma transação.
public enum TransactionType: Int16, Codable, CaseIterable, Equatable, Hashable, Sendable {
    case unknown
    case adjustment
    case atm
    case billPayment
    case check
    case deposit
    case directDeposit
    case dividend
    case fee
    case interest
    case pointOfSale
    case transfer
    case withdrawal
    case standingOrder
    case directDebit
    case loan
    case refund

}

// MARK: - MerchantCategoryCode

/// O código de categoria do estabelecimento (MCC, ISO 18245). Codable, Hashable e `==` pelo valor bruto, das
/// implementações de RawRepresentable da biblioteca padrão.
public struct MerchantCategoryCode: Codable, Hashable, RawRepresentable, Sendable {
    public init(rawValue: Int16) {
        self.rawValue = rawValue
    }

    public let rawValue: Int16

    public typealias RawValue = Int16
}

extension MerchantCategoryCode: LosslessStringConvertible {
    /// o texto decimal do código, como "5411"; nil se não for um inteiro que caiba no Int16
    public init?(_ description: String) {
        guard let v = Int16(description) else { return nil }
        self.init(rawValue: v)
    }

    public var description: String {
        String(rawValue)
    }
}

// MARK: - AuthorizationStatus

/// A resposta do usuário ao pedido de acesso aos dados financeiros.
public enum AuthorizationStatus: Codable, Equatable, Hashable, Sendable {
    case notDetermined
    case denied
    case authorized
}

// MARK: - Contas

/// As condições de crédito de uma conta de passivo (cartão de crédito, empréstimo).
public struct AccountCreditInformation: Codable, Hashable, Sendable {
    public let creditLimit: CurrencyAmount?
    public let nextPaymentDueDate: Date?
    public let minimumNextPaymentAmount: CurrencyAmount?
    public let overduePaymentAmount: CurrencyAmount?

    internal init(creditLimit: CurrencyAmount?, nextPaymentDueDate: Date?, minimumNextPaymentAmount: CurrencyAmount?,
                  overduePaymentAmount: CurrencyAmount?) {
        self.creditLimit = creditLimit
        self.nextPaymentDueDate = nextPaymentDueDate
        self.minimumNextPaymentAmount = minimumNextPaymentAmount
        self.overduePaymentAmount = overduePaymentAmount
    }
}

/// Uma conta de ativo (conta corrente, poupança, Apple Cash).
public struct AssetAccount: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let displayName: String
    public let accountDescription: String?
    public let institutionName: String
    public let currencyCode: String
    public let openingDate: Date?

    public typealias ID = UUID

    internal init(id: UUID, displayName: String, accountDescription: String?, institutionName: String,
                  currencyCode: String, openingDate: Date?) {
        self.id = id
        self.displayName = displayName
        self.accountDescription = accountDescription
        self.institutionName = institutionName
        self.currencyCode = currencyCode
        self.openingDate = openingDate
    }
}

/// Uma conta de passivo (cartão de crédito, empréstimo), com as condições de crédito.
public struct LiabilityAccount: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let displayName: String
    public let accountDescription: String?
    public let institutionName: String
    public let currencyCode: String
    public let creditInformation: AccountCreditInformation
    public let openingDate: Date?

    public typealias ID = UUID

    internal init(id: UUID, displayName: String, accountDescription: String?, institutionName: String,
                  currencyCode: String, creditInformation: AccountCreditInformation, openingDate: Date?) {
        self.id = id
        self.displayName = displayName
        self.accountDescription = accountDescription
        self.institutionName = institutionName
        self.currencyCode = currencyCode
        self.creditInformation = creditInformation
        self.openingDate = openingDate
    }
}

/// Uma conta financeira: de ativo ou de passivo. Os campos comuns vêm da conta de dentro.
public enum Account: Codable, Equatable, Identifiable, Sendable {
    public var id: UUID {
        switch self {
        case .asset(let a): return a.id
        case .liability(let l): return l.id
        }
    }

    public var displayName: String {
        switch self {
        case .asset(let a): return a.displayName
        case .liability(let l): return l.displayName
        }
    }

    public var accountDescription: String? {
        switch self {
        case .asset(let a): return a.accountDescription
        case .liability(let l): return l.accountDescription
        }
    }

    public var institutionName: String {
        switch self {
        case .asset(let a): return a.institutionName
        case .liability(let l): return l.institutionName
        }
    }

    public var currencyCode: String {
        switch self {
        case .asset(let a): return a.currencyCode
        case .liability(let l): return l.currencyCode
        }
    }

    public var openingDate: Date? {
        switch self {
        case .asset(let a): return a.openingDate
        case .liability(let l): return l.openingDate
        }
    }

    case asset(AssetAccount)
    case liability(LiabilityAccount)

    public typealias ID = UUID
}

extension Account {
    public var liabilityAccount: LiabilityAccount? {
        if case .liability(let l) = self { return l }
        return nil
    }

    public var assetAccount: AssetAccount? {
        if case .asset(let a) = self { return a }
        return nil
    }
}

// MARK: - Saldos

/// Um saldo numa data, com o sentido (crédito ou débito).
public struct Balance: Codable, Hashable, Sendable {
    public let amount: CurrencyAmount
    public let asOfDate: Date
    public let creditDebitIndicator: CreditDebitIndicator

    internal init(amount: CurrencyAmount, asOfDate: Date, creditDebitIndicator: CreditDebitIndicator) {
        self.amount = amount
        self.asOfDate = asOfDate
        self.creditDebitIndicator = creditDebitIndicator
    }
}

/// O saldo atual que o banco informa: disponível, contábil ou os dois.
public enum CurrentBalance: Codable, Hashable, Sendable {
    case available(Balance)
    case booked(Balance)
    case availableAndBooked(available: Balance, booked: Balance)
}

/// O saldo de uma conta.
public struct AccountBalance: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let accountID: UUID
    public let currentBalance: CurrentBalance

    public typealias ID = UUID

    internal init(id: UUID, accountID: UUID, currentBalance: CurrentBalance) {
        self.id = id
        self.accountID = accountID
        self.currentBalance = currentBalance
    }
}

extension AccountBalance {
    /// o saldo disponível, se o banco o informou
    public var available: Balance? {
        switch currentBalance {
        case .available(let b): return b
        case .availableAndBooked(let b, _): return b
        case .booked: return nil
        }
    }

    /// o saldo contábil, se o banco o informou
    public var booked: Balance? {
        switch currentBalance {
        case .booked(let b): return b
        case .availableAndBooked(_, let b): return b
        case .available: return nil
        }
    }

    /// a moeda do saldo (a do disponível quando há os dois)
    public var currencyCode: String {
        switch currentBalance {
        case .available(let b), .booked(let b): return b.amount.currencyCode
        case .availableAndBooked(let b, _): return b.amount.currencyCode
        }
    }
}

// MARK: - Transaction

/// Uma transação de uma conta.
public struct Transaction: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let accountID: UUID
    public let transactionAmount: CurrencyAmount
    public let foreignCurrencyAmount: CurrencyAmount?
    public let foreignCurrencyExchangeRate: Decimal?
    public let creditDebitIndicator: CreditDebitIndicator
    public let transactionDescription: String
    public let originalTransactionDescription: String
    public let merchantCategoryCode: MerchantCategoryCode?
    public let merchantName: String?
    public let transactionType: TransactionType
    public let status: TransactionStatus
    public let transactionDate: Date
    public let postedDate: Date?

    public typealias ID = UUID

    internal init(id: UUID, accountID: UUID, transactionAmount: CurrencyAmount, foreignCurrencyAmount: CurrencyAmount?,
                  foreignCurrencyExchangeRate: Decimal?, creditDebitIndicator: CreditDebitIndicator,
                  transactionDescription: String, originalTransactionDescription: String,
                  merchantCategoryCode: MerchantCategoryCode?, merchantName: String?, transactionType: TransactionType,
                  status: TransactionStatus, transactionDate: Date, postedDate: Date?) {
        self.id = id
        self.accountID = accountID
        self.transactionAmount = transactionAmount
        self.foreignCurrencyAmount = foreignCurrencyAmount
        self.foreignCurrencyExchangeRate = foreignCurrencyExchangeRate
        self.creditDebitIndicator = creditDebitIndicator
        self.transactionDescription = transactionDescription
        self.originalTransactionDescription = originalTransactionDescription
        self.merchantCategoryCode = merchantCategoryCode
        self.merchantName = merchantName
        self.transactionType = transactionType
        self.status = status
        self.transactionDate = transactionDate
        self.postedDate = postedDate
    }
}

// MARK: - FullyQualifiedOrderIdentifier

/// O identificador completo de um pedido (Wallet Orders): o tipo do pedido e o identificador dentro dele.
public struct FullyQualifiedOrderIdentifier: Codable, Hashable, Sendable {
    public var orderTypeIdentifier: String
    public var orderIdentifier: String

    public init(orderTypeIdentifier: String, orderIdentifier: String) {
        self.orderTypeIdentifier = orderTypeIdentifier
        self.orderIdentifier = orderIdentifier
    }
}

extension FullyQualifiedOrderIdentifier: CustomStringConvertible {
    public var description: String {
        "\(orderTypeIdentifier)/\(orderIdentifier)"
    }
}
