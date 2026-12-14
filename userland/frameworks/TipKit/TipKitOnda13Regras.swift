// mOS — TipKit.framework: eventos (Tips.Event e as doações), parâmetros (Tips.Parameter), as regras de exibição
// (Tips.Rule sobre um parâmetro, um evento ou outras regras) e os construtores de regras e ações.
//
// As regras usam o Predicate do Foundation: o construtor recebe a variável do predicado e devolve a expressão; a
// regra avalia a expressão com a variável ligada ao valor atual do parâmetro (ou ao evento, com as doações
// gravadas) toda vez que o status da dica é pedido. Os macros #Rule e @Parameter são expandidos no Mac, quando o
// app é compilado: aqui ficam só os tipos e as funções que a expansão chama.

public import Foundation
public import OpenSwiftUI

// MARK: - DonationTimeRange, DonationLimit, EmptyDonation

extension Tips {
    /// Um intervalo de tempo para trás a partir de agora (donatedWithin, DonationLimit.maximumAge).
    public struct DonationTimeRange: Hashable, Codable, Sendable {
        let segundos: TimeInterval
        init(segundos: TimeInterval) { self.segundos = segundos }

        public static var minute: DonationTimeRange { DonationTimeRange(segundos: 60) }
        public static var hour: DonationTimeRange { DonationTimeRange(segundos: 3600) }
        public static var day: DonationTimeRange { DonationTimeRange(segundos: 86400) }
        public static var week: DonationTimeRange { DonationTimeRange(segundos: 7 * 86400) }
        public static func minutes(_ value: Int) -> DonationTimeRange { DonationTimeRange(segundos: Double(value) * 60) }
        public static func hours(_ value: Int) -> DonationTimeRange { DonationTimeRange(segundos: Double(value) * 3600) }
        public static func days(_ value: Int) -> DonationTimeRange { DonationTimeRange(segundos: Double(value) * 86400) }
        public static func weeks(_ value: Int) -> DonationTimeRange { DonationTimeRange(segundos: Double(value) * 7 * 86400) }

        public static func == (a: DonationTimeRange, b: DonationTimeRange) -> Bool { a.segundos == b.segundos }
        public func hash(into hasher: inout Hasher) { hasher.combine(segundos) }
        public var hashValue: Int { segundos.hashValue }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(segundos)
        }
        public init(from decoder: any Decoder) throws {
            segundos = try decoder.singleValueContainer().decode(TimeInterval.self)
        }
    }

    /// Quantas doações um evento guarda, e por quanto tempo.
    public struct DonationLimit: Sendable {
        public let maximumCount: Int
        public let maximumAge: DonationTimeRange?
        public init(maximumCount: Int, maximumAge: DonationTimeRange? = nil) {
            self.maximumCount = maximumCount
            self.maximumAge = maximumAge
        }
    }

    /// A doação de um evento que não leva informação.
    public struct EmptyDonation: Codable, Sendable {
        init() {}
        public func encode(to encoder: any Encoder) throws {
            _ = encoder.container(keyedBy: _MOSSemChave.self)
        }
        public init(from decoder: any Decoder) throws {
            _ = try decoder.container(keyedBy: _MOSSemChave.self)
        }
    }
}

/// as chaves de um objeto JSON vazio
struct _MOSSemChave: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { nil }
}

// MARK: - Tips.Event

extension Tips {
    /// Um evento do app que as regras contam (aberturas de tela, uso de um recurso...). Cada doação fica no datastore
    /// com a data e a informação que o app mandou.
    public struct Event<DonationInfo>: Identifiable, Sendable where DonationInfo: Codable, DonationInfo: Sendable {
        let _id: String
        let limite: DonationLimit?

        public var id: String { _id }

        /// as doações gravadas, da mais antiga para a mais nova
        public var donations: [Event<DonationInfo>.Donation] {
            let dec = JSONDecoder()
            return _MOSTipStore.shared.doacoes(_id).compactMap { d in
                (try? dec.decode(DonationInfo.self, from: d.info)).map { Donation(date: d.date, info: $0) }
            }
        }

        public init(id: String) where DonationInfo == Tips.EmptyDonation {
            _id = id
            limite = nil
        }
        public init(id: String) {
            _id = id
            limite = nil
        }
        public init(id: String, donationLimit: DonationLimit) where DonationInfo == Tips.EmptyDonation {
            _id = id
            limite = donationLimit
        }
        public init(id: String, donationLimit: DonationLimit) {
            _id = id
            limite = donationLimit
        }

        /// Sem DonationLimit o mOS guarda as 1000 doações mais recentes de cada evento.
        static var maximoPadrao: Int { 1000 }

        func gravar(_ info: DonationInfo) {
            guard let d = try? JSONEncoder().encode(info) else { return }
            _MOSTipStore.shared.doar(_id, _MOSTipStore.Doacao(date: Date(), info: d),
                                     maximo: Swift.max(0, limite?.maximumCount ?? Self.maximoPadrao),
                                     idadeMaxima: limite?.maximumAge?.segundos)
        }
    }
}

extension Tips.Event {
    /// Uma doação: a data e a informação mandada pelo app, lida por dynamic member lookup.
    @dynamicMemberLookup
    public struct Donation: Codable, Sendable {
        public let date: Date
        let info: DonationInfo

        init(date: Date, info: DonationInfo) {
            self.date = date
            self.info = info
        }

        public subscript<Value>(dynamicMember keyPath: KeyPath<DonationInfo, Value>) -> Value {
            info[keyPath: keyPath]
        }

        enum Chave: String, CodingKey { case date, info }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: Chave.self)
            try c.encode(date, forKey: .date)
            try c.encode(info, forKey: .info)
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: Chave.self)
            date = try c.decode(Date.self, forKey: .date)
            info = try c.decode(DonationInfo.self, forKey: .info)
        }
    }
}

extension Tips.Event {
    public func donate() async where DonationInfo == Tips.EmptyDonation {
        gravar(Tips.EmptyDonation())
    }
    public func donate(_ donation: DonationInfo) async {
        gravar(donation)
    }
    public func sendDonation(_ completion: (@Sendable () -> Void)? = nil) where DonationInfo == Tips.EmptyDonation {
        gravar(Tips.EmptyDonation())
        completion?()
    }
    public func sendDonation(_ donation: DonationInfo, _ completion: (@Sendable () -> Void)? = nil) {
        gravar(donation)
        completion?()
    }
}

extension Tips.Event {
    /// Apaga as doações deste evento (lança se o datastore não pode ser gravado).
    public func deleteDonations() async throws {
        try _MOSTipStore.shared.apagarDoacoes(_id)
    }
}

// MARK: - filtros de doações

extension Sequence {
    /// As doações feitas dentro do intervalo, contado para trás a partir de agora.
    public func donatedWithin<DonationInfo>(_ timeRange: Tips.DonationTimeRange) -> [Self.Element]
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Self.Element == Tips.Event<DonationInfo>.Donation {
        let corte = Date().addingTimeInterval(-timeRange.segundos)
        return filter { $0.date >= corte }
    }

    /// O maior grupo das doações agrupadas pelo valor do caminho (no empate, o grupo que apareceu primeiro).
    public func largestSubset<DonationInfo, Value>(groupedBy keyPath: KeyPath<DonationInfo, Value>) -> [Self.Element]
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable, Value: Hashable,
        Self.Element == Tips.Event<DonationInfo>.Donation {
        _mosSubconjunto(Array(self), keyPath, maior: true)
    }

    /// O menor grupo das doações agrupadas pelo valor do caminho (no empate, o grupo que apareceu primeiro).
    public func smallestSubset<DonationInfo, Value>(groupedBy keyPath: KeyPath<DonationInfo, Value>) -> [Self.Element]
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable, Value: Hashable,
        Self.Element == Tips.Event<DonationInfo>.Donation {
        _mosSubconjunto(Array(self), keyPath, maior: false)
    }
}

func _mosSubconjunto<I, V: Hashable>(_ l: [Tips.Event<I>.Donation], _ k: KeyPath<I, V>,
                                     maior: Bool) -> [Tips.Event<I>.Donation] {
    var ordem: [V] = []
    var grupos: [V: [Tips.Event<I>.Donation]] = [:]
    for d in l {
        let v = d.info[keyPath: k]
        if grupos[v] == nil { ordem.append(v) }
        grupos[v, default: []].append(d)
    }
    var melhor: [Tips.Event<I>.Donation] = []
    var achou = false
    for v in ordem {
        let g = grupos[v] ?? []
        if !achou || (maior ? g.count > melhor.count : g.count < melhor.count) {
            melhor = g
            achou = true
        }
    }
    return melhor
}

// MARK: - expressões de predicado dos eventos

/// Uma expressão de predicado que pode aparecer numa regra de evento.
public protocol EventPredicateExpression<Output>: PredicateExpression {}

extension PredicateExpressions.Equal: EventPredicateExpression
    where LHS: EventPredicateExpression, RHS: EventPredicateExpression {}
extension PredicateExpressions.NotEqual: EventPredicateExpression
    where LHS: EventPredicateExpression, RHS: EventPredicateExpression {}
extension PredicateExpressions.Comparison: EventPredicateExpression
    where LHS: EventPredicateExpression, RHS: EventPredicateExpression {}
extension PredicateExpressions.KeyPath: EventPredicateExpression where Root: EventPredicateExpression {}
extension PredicateExpressions.Value: EventPredicateExpression {}
extension PredicateExpressions.Variable: EventPredicateExpression {}

extension PredicateExpressions {
    /// Como DonationFilter compara o valor do caminho da doação com o valor dado.
    public enum DonationFilterOperator: Codable, Sendable {
        case equal
        case notEqual
        case lessThan
        case lessThanOrEqual
        case greaterThan
        case greaterThanOrEqual

        var codigo: Int {
            switch self {
            case .equal: return 0
            case .notEqual: return 1
            case .lessThan: return 2
            case .lessThanOrEqual: return 3
            case .greaterThan: return 4
            case .greaterThanOrEqual: return 5
            }
        }
        static let todos: [DonationFilterOperator] = [.equal, .notEqual, .lessThan, .lessThanOrEqual, .greaterThan, .greaterThanOrEqual]

        public static func == (a: DonationFilterOperator, b: DonationFilterOperator) -> Bool { a.codigo == b.codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
        public var hashValue: Int { codigo.hashValue }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(codigo)
        }
        public init(from decoder: any Decoder) throws {
            let n = try decoder.singleValueContainer().decode(Int.self)
            guard n >= 0, n < Self.todos.count else {
                throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath,
                                                        debugDescription: "DonationFilterOperator inválido: \(n)"))
            }
            self = Self.todos[n]
        }
    }

    /// As doações cujo valor no caminho passa na comparação com o valor dado.
    public struct DonationFilter<DonationInfo, Value, Input>: EventPredicateExpression, @unchecked Sendable
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Value: Decodable, Value: Encodable, Value: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        public typealias Output = [Tips.Event<DonationInfo>.Donation]
        let input: Input
        let keyPath: Swift.KeyPath<DonationInfo, Value>
        let op: DonationFilterOperator
        let value: Value

        public func evaluate(_ bindings: PredicateBindings) throws -> [Tips.Event<DonationInfo>.Donation] {
            try input.evaluate(bindings).filter { d in
                try _mosComparar(d.info[keyPath: keyPath], value, op)
            }
        }
    }

    public static func build_DonationFilter<DonationInfo, Input, Value>(
        _ input: Input, keyPath: Swift.KeyPath<DonationInfo, Value>, op: DonationFilterOperator, value: Value
    ) -> DonationFilter<DonationInfo, Value, Input>
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Value: Decodable, Value: Encodable, Value: Sendable,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        DonationFilter(input: input, keyPath: keyPath, op: op, value: value)
    }

    /// As doações feitas dentro do intervalo.
    public struct DonatedWithin<DonationInfo, Input>: EventPredicateExpression, Sendable
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        public typealias Output = [Tips.Event<DonationInfo>.Donation]
        let input: Input
        let timeRange: Tips.DonationTimeRange

        public func evaluate(_ bindings: PredicateBindings) throws -> [Tips.Event<DonationInfo>.Donation] {
            try input.evaluate(bindings).donatedWithin(timeRange)
        }
    }

    public static func build_donatedWithin<DonationInfo, Input>(_ input: Input, _ timeRange: Tips.DonationTimeRange)
        -> DonatedWithin<DonationInfo, Input>
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        DonatedWithin(input: input, timeRange: timeRange)
    }

    /// O maior grupo das doações agrupadas pelo caminho.
    public struct LargestSubset<DonationInfo, Value, Input>: EventPredicateExpression, @unchecked Sendable
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Value: Decodable, Value: Encodable, Value: Hashable, Value: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        public typealias Output = [Tips.Event<DonationInfo>.Donation]
        let input: Input
        let keyPath: Swift.KeyPath<DonationInfo, Value>

        public func evaluate(_ bindings: PredicateBindings) throws -> [Tips.Event<DonationInfo>.Donation] {
            try input.evaluate(bindings).largestSubset(groupedBy: keyPath)
        }
    }

    public static func build_largestSubset<DonationInfo, Input, Value>(
        _ input: Input, groupedBy keyPath: Swift.KeyPath<DonationInfo, Value>
    ) -> LargestSubset<DonationInfo, Value, Input>
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Value: Decodable, Value: Encodable, Value: Hashable, Value: Sendable,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        LargestSubset(input: input, keyPath: keyPath)
    }

    /// O menor grupo das doações agrupadas pelo caminho.
    public struct SmallestSubset<DonationInfo, Value, Input>: EventPredicateExpression, @unchecked Sendable
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Value: Decodable, Value: Encodable, Value: Hashable, Value: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        public typealias Output = [Tips.Event<DonationInfo>.Donation]
        let input: Input
        let keyPath: Swift.KeyPath<DonationInfo, Value>

        public func evaluate(_ bindings: PredicateBindings) throws -> [Tips.Event<DonationInfo>.Donation] {
            try input.evaluate(bindings).smallestSubset(groupedBy: keyPath)
        }
    }

    public static func build_smallestSubset<DonationInfo, Input, Value>(
        _ input: Input, groupedBy keyPath: Swift.KeyPath<DonationInfo, Value>
    ) -> SmallestSubset<DonationInfo, Value, Input>
        where DonationInfo: Decodable, DonationInfo: Encodable, DonationInfo: Sendable,
        Input: Sendable, Input: EventPredicateExpression,
        Value: Decodable, Value: Encodable, Value: Hashable, Value: Sendable,
        Input.Output == [Tips.Event<DonationInfo>.Donation] {
        SmallestSubset(input: input, keyPath: keyPath)
    }
}

/// Compara dois valores do filtro de doações. Igualdade pede Equatable; ordem pede Comparable (Int, Double,
/// String, Date...); um valor sem a conformidade pedida lança TipKitError.invalidPredicateValueType.
func _mosComparar<V>(_ a: V, _ b: V, _ op: PredicateExpressions.DonationFilterOperator) throws -> Bool {
    func igual<T: Equatable>(_ x: T) -> Bool? { (b as? T).map { x == $0 } }
    func menor<T: Comparable>(_ x: T) -> (Bool, Bool)? { (b as? T).map { (x < $0, x == $0) } }
    switch op {
    case .equal, .notEqual:
        guard let e = a as? any Equatable, let r = igual(e) else { throw TipKitError.invalidPredicateValueType }
        return op == .equal ? r : !r
    default:
        guard let c = a as? any Comparable, let (lt, eq) = menor(c) else { throw TipKitError.invalidPredicateValueType }
        switch op {
        case .lessThan: return lt
        case .lessThanOrEqual: return lt || eq
        case .greaterThan: return !lt && !eq
        default: return !lt
        }
    }
}

// MARK: - Tips.Parameter

extension Tips {
    /// Uma opção de Tips.Parameter.
    public struct ParameterOption: Sendable {
        let transiente: Bool
        /// o valor fica só na memória: volta ao inicial quando o app reinicia
        public static var transient: ParameterOption { ParameterOption(transiente: true) }
    }

    /// Um valor do app que as regras das dicas consultam. Gravado no datastore (menos os .transient).
    public struct Parameter<Value>: Identifiable, Sendable where Value: Codable, Value: Sendable {
        let _id: String
        let inicial: Value
        let transiente: Bool

        public var id: String { _id }

        public var wrappedValue: Value {
            get {
                guard let d = _MOSTipStore.shared.parametro(_id),
                      let v = try? JSONDecoder().decode(_MOSCaixaJSON<Value>.self, from: d) else { return inicial }
                return v.valor
            }
            set {
                guard let d = try? JSONEncoder().encode(_MOSCaixaJSON(valor: newValue)) else { return }
                _MOSTipStore.shared.gravarParametro(_id, d, transiente: transiente)
            }
        }

        public init(_ enclosingInstance: (some Any).Type, _ name: String, _ initialValue: Value,
                    _ options: ParameterOption...) {
            _id = "\(String(reflecting: enclosingInstance)).\(name)"
            inicial = initialValue
            transiente = options.contains { $0.transiente }
        }

        @_disfavoredOverload
        public init<T>(_ keyPath: KeyPath<T, Value>, _ initialValue: Value, _ options: ParameterOption...) {
            _id = String(describing: keyPath)
            inicial = initialValue
            transiente = options.contains { $0.transiente }
        }
    }

    /// O que pode entrar numa regra (#Rule): um parâmetro ou um evento.
    public protocol RuleInput {
        associatedtype Value
    }
}

/// o valor do parâmetro dentro de um objeto JSON (a raiz do arquivo é sempre um objeto, qualquer que seja o Value)
struct _MOSCaixaJSON<V: Codable>: Codable {
    var valor: V
}

extension Tips.Parameter: Tips.RuleInput {}

extension Tips.Event: Tips.RuleInput {
    public typealias Value = Tips.Event<DonationInfo>
}

// MARK: - Tips.Rule

/// a expressão de uma regra, guardada para avaliar quando o status é pedido
final class _MOSExpressaoRegra<V>: @unchecked Sendable {
    let variavel: PredicateExpressions.Variable<V>
    let avaliar: (PredicateBindings) throws -> Bool
    init(_ variavel: PredicateExpressions.Variable<V>, _ avaliar: @escaping (PredicateBindings) throws -> Bool) {
        self.variavel = variavel
        self.avaliar = avaliar
    }
    func valer(_ v: V) -> Bool {
        (try? avaliar(PredicateBindings((variavel, v)))) ?? false
    }
}

extension Tips.Rule {
    /// Junta regras: .conjunction (todas valem) ou .disjunction (alguma vale).
    public enum CompoundOperation: Sendable {
        case disjunction
        case conjunction

        public static func == (a: CompoundOperation, b: CompoundOperation) -> Bool {
            switch (a, b) {
            case (.disjunction, .disjunction), (.conjunction, .conjunction): return true
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(self == .conjunction ? 1 : 0) }
        public var hashValue: Int { (self == .conjunction ? 1 : 0).hashValue }
    }

    public init(_ operation: CompoundOperation, _ rules: [Tips.Rule]) {
        switch operation {
        case .conjunction: self.init { rules.allSatisfy { $0.isSatisfied } }
        case .disjunction: self.init { rules.contains { $0.isSatisfied } }
        }
    }

    public init<Donation>(_ event: Tips.Event<Donation>,
                          _ eventBuilder: (PredicateExpressions.Variable<Tips.Event<Donation>>) -> any EventPredicateExpression<Bool>)
        where Donation: Decodable, Donation: Encodable, Donation: Sendable {
        let v = PredicateExpressions.Variable<Tips.Event<Donation>>()
        let e = eventBuilder(v)
        let x = _MOSExpressaoRegra(v) { try e.evaluate($0) }
        self.init { x.valer(event) }
    }

    public init<Value>(_ parameter: Tips.Parameter<Value>,
                       _ parameterBuilder: (PredicateExpressions.Variable<Value>) -> any StandardPredicateExpression<Bool>)
        where Value: Decodable, Value: Encodable, Value: Sendable {
        let v = PredicateExpressions.Variable<Value>()
        let e = parameterBuilder(v)
        let x = _MOSExpressaoRegra(v) { try e.evaluate($0) }
        self.init { x.valer(parameter.wrappedValue) }
    }
}

// MARK: - construtores

extension Tips {
    @resultBuilder
    public struct RuleBuilder {
        public static func buildBlock() -> [Tips.Rule] { [] }
        public static func buildExpression(_ child: Tips.Rule) -> [Tips.Rule] { [child] }
        @_disfavoredOverload
        public static func buildExpression(_ child: Tips.Rule?) -> [Tips.Rule] { child.map { [$0] } ?? [] }
        public static func buildExpression(_ child: [Tips.Rule]) -> [Tips.Rule] { child }
        @_disfavoredOverload
        public static func buildExpression(_ child: [Tips.Rule?]) -> [Tips.Rule] { child.compactMap { $0 } }
        public static func buildEither(first: [Tips.Rule]) -> [Tips.Rule] { first }
        public static func buildEither(second: [Tips.Rule]) -> [Tips.Rule] { second }
        public static func buildOptional(_ component: Tips.Rule?) -> [Tips.Rule] { component.map { [$0] } ?? [] }
        public static func buildOptional(_ component: [Tips.Rule?]) -> [Tips.Rule] { component.compactMap { $0 } }
        public static func buildPartialBlock(first: [Tips.Rule]) -> [Tips.Rule] { first }
        public static func buildPartialBlock(accumulated: [Tips.Rule], next: [Tips.Rule]) -> [Tips.Rule] {
            accumulated + next
        }
    }

    @resultBuilder
    public struct ActionBuilder {
        @inlinable public static func buildExpression(_ element: Tips.Action) -> [Tips.Action] {
            [element]
        }
        @inlinable public static func buildExpression(_ component: [Tips.Action]) -> [Tips.Action] {
            component
        }
        @inlinable public static func buildPartialBlock(first: [Tips.Action]) -> [Tips.Action] {
            first
        }
        @inlinable public static func buildPartialBlock(accumulated: [Tips.Action], next: [Tips.Action]) -> [Tips.Action] {
            accumulated + next
        }
        @inlinable public static func buildArray(_ components: [[Tips.Action]]) -> [Tips.Action] {
            components.reduce(into: [], { $0.append(contentsOf: $1) })
        }
        @inlinable public static func buildEither(first component: [Tips.Action]) -> [Tips.Action] {
            component
        }
        @inlinable public static func buildEither(second component: [Tips.Action]) -> [Tips.Action] {
            component
        }
        @inlinable public static func buildLimitedAvailability(_ component: [Tips.Action]) -> [Tips.Action] {
            component
        }
        @inlinable public static func buildOptional(_ component: [Tips.Action]?) -> [Tips.Action] {
            component ?? []
        }
        @inlinable public static func buildFinalResult(_ component: [Tips.Action]) -> [Tips.Action] {
            component
                .enumerated()
                .map({ idx, action in action.with(index: idx) })
        }
    }
}

extension Tips.RuleBuilder: Sendable {}
extension Tips.ActionBuilder: Sendable {}
