// mOS — overlay Swift do CreateMLComponents: pré-processamento na CPU. Escalonadores (padrão, mín-máx, máx-abs, robusto,
// normalização), transformação linear, codificadores one-hot e ordinal, imputação numérica e categórica, extração de
// atributos de data, seleção de colunas de DataFrame e o provedor de atributos anotados.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - auxiliares

internal func _cmlcVazio(_ op: String) -> PipelineDataError { .emptyInput(operation: op) }

internal func _cmlcQuantil<T: BinaryFloatingPoint>(_ ordenados: [T], _ q: T) -> T {
    // interpolação linear entre as posições vizinhas, como o numpy (método "linear")
    if ordenados.count == 1 { return ordenados[0] }
    let pos = q * T(ordenados.count - 1)
    let i = Int(pos.rounded(.down))
    let j = Swift.min(i + 1, ordenados.count - 1)
    let f = pos - T(i)
    return ordenados[i] + (ordenados[j] - ordenados[i]) * f
}

// MARK: - LinearTransformer

public struct LinearTransformer<Element>: Transformer, Hashable, Codable where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public var scale: Element
    public var offset: Element
    public init(scale: Element, offset: Element) {
        self.scale = scale
        self.offset = offset
    }

    public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element { input * scale + offset }
    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) -> [Element] where Element == S.Element, S: Sequence {
        input.map { $0 * scale + offset }
    }

    public typealias Input = Element
    public typealias Output = Element
}

extension LinearTransformer: CustomDebugStringConvertible {
    public var debugDescription: String { "LinearTransformer(scale: \(scale), offset: \(offset))" }
}

extension LinearTransformer: Sendable where Element: Sendable {}

// MARK: - MaxAbsScaler

public struct MaxAbsScaler<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public init() {}

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> MaxAbsScaler<Element>.Transformer where Element == S.Element, S: Sequence {
        var m: Element = 0
        var n = 0
        for x in input {
            n += 1
            m = Swift.max(m, Swift.abs(x))
        }
        guard n > 0 else { throw _cmlcVazio("MaxAbsScaler") }
        return Transformer(maximumAbsoluteValue: m)
    }
}

extension MaxAbsScaler: Sendable where Element: Sendable {}

extension MaxAbsScaler {
    public struct Transformer: CreateMLComponents.Transformer, Hashable {
        public var maximumAbsoluteValue: Element
        public init(maximumAbsoluteValue: Element) { self.maximumAbsoluteValue = maximumAbsoluteValue }
        public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element {
            maximumAbsoluteValue == 0 ? input : input / maximumAbsoluteValue
        }
        public typealias Input = Element
        public typealias Output = Element
    }
}

extension MaxAbsScaler.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "MaxAbsScaler.Transformer(maximumAbsoluteValue: \(maximumAbsoluteValue))" }
}

extension MaxAbsScaler.Transformer: Encodable {}
extension MaxAbsScaler.Transformer: Decodable {}
extension MaxAbsScaler.Transformer: Sendable where Element: Sendable {}

// MARK: - MinMaxScaler

public struct MinMaxScaler<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public var range: ClosedRange<Element>
    public init(range: ClosedRange<Element> = 0...1) { self.range = range }

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> MinMaxScaler<Element>.Transformer where Element == S.Element, S: Sequence {
        var lo: Element = .infinity
        var hi: Element = -.infinity
        var n = 0
        for x in input where !x.isNaN {
            n += 1
            lo = Swift.min(lo, x)
            hi = Swift.max(hi, x)
        }
        guard n > 0 else { throw _cmlcVazio("MinMaxScaler") }
        return Transformer(desiredRange: range, fittedRange: lo...hi)
    }
}

extension MinMaxScaler: Sendable where Element: Sendable {}

extension MinMaxScaler {
    public struct Transformer: CreateMLComponents.Transformer, Hashable {
        public var desiredRange: ClosedRange<Element>
        public var fittedRange: ClosedRange<Element>
        public init(desiredRange: ClosedRange<Element>, fittedRange: ClosedRange<Element>) {
            self.desiredRange = desiredRange
            self.fittedRange = fittedRange
        }
        public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element {
            let w = fittedRange.upperBound - fittedRange.lowerBound
            guard w > 0 else { return desiredRange.lowerBound }
            let t = (input - fittedRange.lowerBound) / w
            return desiredRange.lowerBound + t * (desiredRange.upperBound - desiredRange.lowerBound)
        }
        public typealias Input = Element
        public typealias Output = Element
    }
}

extension MinMaxScaler.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "MinMaxScaler.Transformer(desiredRange: \(desiredRange), fittedRange: \(fittedRange))" }
}

extension MinMaxScaler.Transformer: Encodable {}
extension MinMaxScaler.Transformer: Decodable {}
extension MinMaxScaler.Transformer: Sendable where Element: Sendable {}

// MARK: - StandardScaler

public struct StandardScaler<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public init() {}

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> StandardScaler<Element>.Transformer where Element == S.Element, S: Sequence {
        var t = makeTransformer()
        update(&t, with: input, eventHandler: eventHandler)
        guard t._n > 0 else { throw _cmlcVazio("StandardScaler") }
        return t
    }
}

extension StandardScaler: UpdatableEstimator {
    public func makeTransformer() -> StandardScaler<Element>.Transformer { Transformer(mean: 0, standardDeviation: 1) }

    /// Welford em lote: junta média e soma dos quadrados da amostra nova com o estado guardado (desvio populacional)
    public func update(_ transformer: inout StandardScaler<Element>.Transformer, with input: some Sequence<Element>, eventHandler: EventHandler? = nil) {
        var n = transformer._n
        var media = n == 0 ? 0 : transformer.mean
        var m2 = n == 0 ? 0 : transformer.standardDeviation * transformer.standardDeviation * Element(n)
        for x in input where !x.isNaN {
            n += 1
            let d = x - media
            media += d / Element(n)
            m2 += d * (x - media)
        }
        guard n > 0 else { return }
        transformer.mean = media
        transformer.standardDeviation = (m2 / Element(n)).squareRoot()
        transformer._n = n
    }

    public func encodeWithOptimizer(_ transformer: StandardScaler<Element>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(transformer._n)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> StandardScaler<Element>.Transformer {
        var t = try decoder.decode(Transformer.self)
        t._n = try decoder.decodeOptimizer(Int.self)
        return t
    }
}

extension StandardScaler: Sendable where Element: Sendable {}

extension StandardScaler {
    public struct Transformer: CreateMLComponents.Transformer, Hashable {
        public var mean: Element
        public var standardDeviation: Element
        /// amostras vistas, para continuar o ajuste incremental
        internal var _n: Int = 0
        public init(mean: Element, standardDeviation: Element) {
            self.mean = mean
            self.standardDeviation = standardDeviation
        }
        public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element {
            standardDeviation == 0 ? input - mean : (input - mean) / standardDeviation
        }
        public static func == (a: StandardScaler<Element>.Transformer, b: StandardScaler<Element>.Transformer) -> Bool {
            a.mean == b.mean && a.standardDeviation == b.standardDeviation
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(mean)
            hasher.combine(standardDeviation)
        }
        public typealias Input = Element
        public typealias Output = Element
    }
}

extension StandardScaler.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "StandardScaler.Transformer(mean: \(mean), standardDeviation: \(standardDeviation))" }
}

internal enum _CMLCChavesEscala: String, CodingKey { case mean, standardDeviation }

extension StandardScaler.Transformer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesEscala.self)
        try c.encode(mean, forKey: .mean)
        try c.encode(standardDeviation, forKey: .standardDeviation)
    }
}

extension StandardScaler.Transformer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesEscala.self)
        self.init(mean: try c.decode(Element.self, forKey: .mean), standardDeviation: try c.decode(Element.self, forKey: .standardDeviation))
    }
}

extension StandardScaler.Transformer: Sendable where Element: Sendable {}

// MARK: - RobustScaler

public struct RobustScaler<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public var quantileRange: ClosedRange<Element>
    public init(quantileRange: ClosedRange<Element> = 0.25...0.75) { self.quantileRange = quantileRange }

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> RobustScaler<Element>.Transformer where Element == S.Element, S: Sequence {
        let v = input.filter { !$0.isNaN }.sorted()
        guard !v.isEmpty else { throw _cmlcVazio("RobustScaler") }
        let med = _cmlcQuantil(v, 0.5)
        let iqr = _cmlcQuantil(v, quantileRange.upperBound) - _cmlcQuantil(v, quantileRange.lowerBound)
        return Transformer(median: med, interQuartileRange: iqr)
    }
}

extension RobustScaler: Sendable where Element: Sendable {}

extension RobustScaler {
    public struct Transformer: CreateMLComponents.Transformer, Hashable {
        public var median: Element
        public var interQuartileRange: Element
        public init(median: Element, interQuartileRange: Element) {
            self.median = median
            self.interQuartileRange = interQuartileRange
        }
        public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element {
            interQuartileRange == 0 ? input - median : (input - median) / interQuartileRange
        }
        public typealias Input = Element
        public typealias Output = Element
    }
}

extension RobustScaler.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "RobustScaler.Transformer(median: \(median), interQuartileRange: \(interQuartileRange))" }
}

extension RobustScaler.Transformer: Encodable {}
extension RobustScaler.Transformer: Decodable {}
extension RobustScaler.Transformer: Sendable where Element: Sendable {}

// MARK: - NormalizationScaler

public struct NormalizationScaler<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public enum NormalizationStrategy: Sendable {
        case l1
        case l2
    }

    public var norm: NormalizationScaler<Element>.NormalizationStrategy
    public init(norm: NormalizationScaler<Element>.NormalizationStrategy = .l2) { self.norm = norm }

    /// a escala é o inverso da norma l1 (soma dos módulos) ou l2 (raiz da soma dos quadrados) da amostra
    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> NormalizationScaler<Element>.Transformer where Element == S.Element, S: Sequence {
        var s: Element = 0
        var n = 0
        for x in input where !x.isNaN {
            n += 1
            s += norm == .l1 ? Swift.abs(x) : x * x
        }
        guard n > 0 else { throw _cmlcVazio("NormalizationScaler") }
        let nrm = norm == .l1 ? s : s.squareRoot()
        return Transformer(scale: nrm == 0 ? 1 : 1 / nrm)
    }
}

extension NormalizationScaler: Sendable where Element: Sendable {}

extension NormalizationScaler {
    public struct Transformer: CreateMLComponents.Transformer, Hashable {
        public var scale: Element
        public init(scale: Element) { self.scale = scale }
        public func applied(to input: Element, eventHandler: EventHandler? = nil) -> Element { input * scale }
        public typealias Input = Element
        public typealias Output = Element
    }
}

extension NormalizationScaler.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "NormalizationScaler.Transformer(scale: \(scale))" }
}

extension NormalizationScaler.Transformer: Encodable {}
extension NormalizationScaler.Transformer: Decodable {}
extension NormalizationScaler.Transformer: Sendable where Element: Sendable {}
extension NormalizationScaler.NormalizationStrategy: Equatable {}
extension NormalizationScaler.NormalizationStrategy: Hashable {}

// MARK: - codificadores de categorias

/// categorias em ordem crescente, com o ausente (nil) primeiro
internal func _cmlcOrdena<C: Comparable>(_ s: Set<C?>) -> [C?] {
    s.sorted { a, b in
        switch (a, b) {
        case (nil, nil): return false
        case (nil, _): return true
        case (_, nil): return false
        case let (x?, y?): return x < y
        }
    }
}

internal func _cmlcIndiceCategoria<C: Comparable>(_ s: Set<C?>, _ x: C?, _ op: String) throws -> (Int, Int) {
    let ord = _cmlcOrdena(s)
    guard let i = ord.firstIndex(of: x) else {
        throw PipelineDataError.unrecognizedCategory(operation: op, category: x.map { "\($0)" } ?? "nil")
    }
    return (i, ord.count)
}

internal enum _CMLCChavesCategorias: String, CodingKey { case categories }

public struct OneHotEncoder<Category>: Estimator where Category: Comparable, Category: Decodable, Category: Encodable, Category: Hashable {
    public init() {}

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> OneHotEncoder<Category>.Transformer where S: Sequence, S.Element == Category? {
        var t = makeTransformer()
        try update(&t, with: input, eventHandler: eventHandler)
        guard !t.categories.isEmpty else { throw _cmlcVazio("OneHotEncoder") }
        return t
    }
}

extension OneHotEncoder: UpdatableEstimator {
    public func makeTransformer() -> OneHotEncoder<Category>.Transformer { Transformer(categories: []) }
    public func update(_ transformer: inout OneHotEncoder<Category>.Transformer, with input: some Sequence<Category?>, eventHandler: EventHandler? = nil) throws {
        transformer.categories.formUnion(input)
    }
    /// o estado do ajuste é o próprio conjunto de categorias
    public func encodeWithOptimizer(_ transformer: OneHotEncoder<Category>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> OneHotEncoder<Category>.Transformer {
        try decoder.decode(Transformer.self)
    }
}

extension OneHotEncoder: Sendable where Category: Sendable {}

extension OneHotEncoder {
    public struct Transformer: CreateMLComponents.Transformer {
        public var categories: Set<Category?>
        public init(categories: Set<Category?>) { self.categories = categories }

        public func applied(to input: Category?, eventHandler: EventHandler? = nil) throws -> [Int] {
            let (i, n) = try _cmlcIndiceCategoria(categories, input, "OneHotEncoder")
            var v = [Int](repeating: 0, count: n)
            v[i] = 1
            return v
        }

        public func applied<S>(_ input: S, eventHandler: EventHandler? = nil) throws -> [[Int]] where S: Sequence, S.Element == Category? {
            try input.map { try applied(to: $0, eventHandler: eventHandler) }
        }

        public func category(at index: Int) -> Category? {
            let ord = _cmlcOrdena(categories)
            return ord.indices.contains(index) ? ord[index] : nil
        }

        public typealias Input = Category?
        public typealias Output = [Int]
    }
}

extension OneHotEncoder.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "OneHotEncoder.Transformer(categories: \(_cmlcOrdena(categories)))" }
}

extension OneHotEncoder.Transformer: Sendable where Category: Sendable {}

extension OneHotEncoder.Transformer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesCategorias.self)
        try c.encode(_cmlcOrdena(categories), forKey: .categories)
    }
}

extension OneHotEncoder.Transformer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesCategorias.self)
        self.init(categories: Set(try c.decode([Category?].self, forKey: .categories)))
    }
}

public struct OrdinalEncoder<Category>: Estimator where Category: Comparable, Category: Decodable, Category: Encodable, Category: Hashable {
    public init() {}

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) throws -> OrdinalEncoder<Category>.Transformer where S: Sequence, S.Element == Category? {
        var t = makeTransformer()
        try update(&t, with: input, eventHandler: eventHandler)
        guard !t.categories.isEmpty else { throw _cmlcVazio("OrdinalEncoder") }
        return t
    }
}

extension OrdinalEncoder: UpdatableEstimator {
    public func makeTransformer() -> OrdinalEncoder<Category>.Transformer { Transformer(categories: []) }
    public func update(_ transformer: inout OrdinalEncoder<Category>.Transformer, with input: some Sequence<Category?>, eventHandler: EventHandler? = nil) throws {
        transformer.categories.formUnion(input)
    }
    public func encodeWithOptimizer(_ transformer: OrdinalEncoder<Category>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> OrdinalEncoder<Category>.Transformer {
        try decoder.decode(Transformer.self)
    }
}

extension OrdinalEncoder: Sendable where Category: Sendable {}

extension OrdinalEncoder {
    public struct Transformer: CreateMLComponents.Transformer {
        public var categories: Set<Category?>
        public init(categories: Set<Category?>) { self.categories = categories }

        public func applied(to input: Category?, eventHandler: EventHandler? = nil) throws -> Int {
            try _cmlcIndiceCategoria(categories, input, "OrdinalEncoder").0
        }

        public func applied<S>(_ input: S, eventHandler: EventHandler? = nil) throws -> [Int] where S: Sequence, S.Element == Category? {
            let ord = _cmlcOrdena(categories)
            var idx: [Category?: Int] = [:]
            for (i, c) in ord.enumerated() { idx[c] = i }
            return try input.map { x in
                guard let i = idx[x] else { throw PipelineDataError.unrecognizedCategory(operation: "OrdinalEncoder", category: x.map { "\($0)" } ?? "nil") }
                return i
            }
        }

        public func category(at index: Int) -> Category? {
            let ord = _cmlcOrdena(categories)
            return ord.indices.contains(index) ? ord[index] : nil
        }

        public typealias Input = Category?
        public typealias Output = Int
    }
}

extension OrdinalEncoder.Transformer: CustomDebugStringConvertible {
    public var debugDescription: String { "OrdinalEncoder.Transformer(categories: \(_cmlcOrdena(categories)))" }
}

extension OrdinalEncoder.Transformer: Sendable where Category: Sendable {}

extension OrdinalEncoder.Transformer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesCategorias.self)
        try c.encode(_cmlcOrdena(categories), forKey: .categories)
    }
}

extension OrdinalEncoder.Transformer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesCategorias.self)
        self.init(categories: Set(try c.decode([Category?].self, forKey: .categories)))
    }
}

// MARK: - imputação

internal enum _CMLCChavesImputa: String, CodingKey { case value }

public struct ImputeTransformer<Element>: Transformer, Codable where Element: Decodable, Element: Encodable {
    public var value: Element
    /// amostras vistas pelo NumericImputer, para o ajuste incremental
    internal var _n: Int = 0
    public init(value: Element) { self.value = value }

    public func applied(to input: Element?, eventHandler: EventHandler? = nil) -> Element { input ?? value }

    public typealias Input = Element?
    public typealias Output = Element

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesImputa.self)
        try c.encode(value, forKey: .value)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesImputa.self)
        value = try c.decode(Element.self, forKey: .value)
    }
}

extension ImputeTransformer: CustomDebugStringConvertible {
    public var debugDescription: String { "ImputeTransformer(value: \(value))" }
}

extension ImputeTransformer: Equatable where Element: Equatable {
    public static func == (a: ImputeTransformer<Element>, b: ImputeTransformer<Element>) -> Bool { a.value == b.value }
}

extension ImputeTransformer: Hashable where Element: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(value) }
}

extension ImputeTransformer: Sendable where Element: Sendable {}

public struct NumericImputer<Element>: Estimator where Element: BinaryFloatingPoint, Element: Decodable, Element: Encodable {
    public typealias Transformer = ImputeTransformer<Element>
    public enum Strategy {
        case median
        case mean
        case constant(Element)
    }

    public var strategy: NumericImputer<Element>.Strategy
    public init(_ strategy: NumericImputer<Element>.Strategy) { self.strategy = strategy }
    public init(constant: Element) { strategy = .constant(constant) }

    /// sem valores presentes a média e a mediana ficam NaN
    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) -> NumericImputer<Element>.Transformer where S: Sequence, S.Element == Element? {
        let v = input.compactMap { $0 }.filter { !$0.isNaN }
        var t: ImputeTransformer<Element>
        switch strategy {
        case .constant(let c): t = ImputeTransformer(value: c)
        case .mean: t = ImputeTransformer(value: v.isEmpty ? .nan : v.reduce(0, +) / Element(v.count))
        case .median: t = ImputeTransformer(value: v.isEmpty ? .nan : _cmlcQuantil(v.sorted(), 0.5))
        }
        t._n = v.count
        return t
    }
}

extension NumericImputer: UpdatableEstimator {
    public func makeTransformer() -> NumericImputer<Element>.Transformer {
        if case .constant(let c) = strategy { return ImputeTransformer(value: c) }
        return ImputeTransformer(value: 0)
    }

    /// média exata por contagem; a mediana não se atualiza sem guardar a amostra, então o lote novo entra
    /// pela média ponderada das medianas (aproximação)
    public func update(_ transformer: inout ImputeTransformer<Element>, with input: some Sequence<Element?>, eventHandler: EventHandler? = nil) throws {
        if case .constant(let c) = strategy {
            transformer.value = c
            return
        }
        let lote = fitted(to: input)
        guard lote._n > 0 else { return }
        let n0 = Element(transformer._n), n1 = Element(lote._n)
        transformer.value = transformer._n == 0 ? lote.value : (transformer.value * n0 + lote.value * n1) / (n0 + n1)
        transformer._n += lote._n
    }

    public func encodeWithOptimizer(_ transformer: NumericImputer<Element>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(transformer._n)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> NumericImputer<Element>.Transformer {
        var t = try decoder.decode(ImputeTransformer<Element>.self)
        t._n = try decoder.decodeOptimizer(Int.self)
        return t
    }
}

extension NumericImputer: Sendable where Element: Sendable {}
extension NumericImputer.Strategy: Sendable where Element: Sendable {}

public struct CategoricalImputer<Element>: Estimator where Element: Decodable, Element: Encodable, Element: Hashable {
    public typealias Transformer = ImputeTransformer<Element>
    public enum Strategy {
        case mode
        case constant(Element)
    }

    public var strategy: CategoricalImputer<Element>.Strategy
    public init(_ strategy: CategoricalImputer<Element>.Strategy) { self.strategy = strategy }
    public init(constant: Element) { strategy = .constant(constant) }

    /// a moda é o valor presente mais frequente (no empate, o que apareceu primeiro)
    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) -> CategoricalImputer<Element>.Transformer where S: Sequence, S.Element == Element? {
        switch strategy {
        case .constant(let c): return ImputeTransformer(value: c)
        case .mode:
            var cont: [Element: Int] = [:]
            var ordem: [Element] = []
            for x in input {
                guard let x else { continue }
                if cont[x] == nil { ordem.append(x) }
                cont[x, default: 0] += 1
            }
            guard var melhor = ordem.first else {
                preconditionFailure("CategoricalImputer: a moda precisa de ao menos um valor presente")
            }
            for x in ordem where cont[x]! > cont[melhor]! { melhor = x }
            return ImputeTransformer(value: melhor)
        }
    }
}

extension CategoricalImputer: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch strategy {
        case .mode: return "CategoricalImputer(strategy: mode)"
        case .constant(let c): return "CategoricalImputer(strategy: constant(\(c)))"
        }
    }
}

extension CategoricalImputer: Sendable where Element: Sendable {}
extension CategoricalImputer.Strategy: Sendable where Element: Sendable {}

public struct OptionalUnwrapper<Element>: Transformer {
    public init() {}
    public func applied(to input: Element?, eventHandler: EventHandler? = nil) throws -> Element {
        guard let input else { throw PipelineDataError.missingValue(operation: "OptionalUnwrapper") }
        return input
    }
    public typealias Input = Element?
    public typealias Output = Element
}

extension OptionalUnwrapper: Sendable where Element: Sendable {}

// MARK: - datas

public struct DateFeatures: Hashable, OptionSet, RawRepresentable, Codable, Sendable {
    public var rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static let second = DateFeatures(rawValue: 1 << 0)
    public static let minute = DateFeatures(rawValue: 1 << 1)
    public static let hour = DateFeatures(rawValue: 1 << 2)
    public static let weekday = DateFeatures(rawValue: 1 << 3)
    public static let day = DateFeatures(rawValue: 1 << 4)
    public static let dayOfYear = DateFeatures(rawValue: 1 << 5)
    public static let weekOfMonth = DateFeatures(rawValue: 1 << 6)
    public static let weekOfYear = DateFeatures(rawValue: 1 << 7)
    public static let month = DateFeatures(rawValue: 1 << 8)
    public typealias ArrayLiteralElement = DateFeatures
    public typealias Element = DateFeatures
    public typealias RawValue = Int
}

internal enum _CMLCChavesData: String, CodingKey { case features, calendar }

public struct DateFeatureExtractor<Scalar>: Transformer, Sendable where Scalar: BinaryFloatingPoint {
    public let calendar: Calendar
    public let features: DateFeatures
    public init(features: DateFeatures, calendar: Calendar = Calendar.current) {
        self.features = features
        self.calendar = calendar
    }

    /// um valor por atributo pedido, na ordem: segundo, minuto, hora, dia da semana, dia, dia do ano, semana do mês,
    /// semana do ano, mês
    public func applied(to date: Date, eventHandler: EventHandler? = nil) -> [Scalar] {
        var r: [Scalar] = []
        let c = calendar.dateComponents([.second, .minute, .hour, .weekday, .day, .weekOfMonth, .weekOfYear, .month], from: date)
        if features.contains(.second) { r.append(Scalar(c.second ?? 0)) }
        if features.contains(.minute) { r.append(Scalar(c.minute ?? 0)) }
        if features.contains(.hour) { r.append(Scalar(c.hour ?? 0)) }
        if features.contains(.weekday) { r.append(Scalar(c.weekday ?? 0)) }
        if features.contains(.day) { r.append(Scalar(c.day ?? 0)) }
        if features.contains(.dayOfYear) { r.append(Scalar(calendar.ordinality(of: .day, in: .year, for: date) ?? 0)) }
        if features.contains(.weekOfMonth) { r.append(Scalar(c.weekOfMonth ?? 0)) }
        if features.contains(.weekOfYear) { r.append(Scalar(c.weekOfYear ?? 0)) }
        if features.contains(.month) { r.append(Scalar(c.month ?? 0)) }
        return r
    }

    public typealias Input = Date
    public typealias Output = [Scalar]
}

extension DateFeatureExtractor: Codable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesData.self)
        self.init(features: try c.decode(DateFeatures.self, forKey: .features), calendar: try c.decode(Calendar.self, forKey: .calendar))
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesData.self)
        try c.encode(features, forKey: .features)
        try c.encode(calendar, forKey: .calendar)
    }
}

// MARK: - estratégia de otimização

public enum OptimizationStrategy: Hashable, Codable, Sendable {
    case automatic
    case nonSmooth
    case lowMemory
    case fast
}

// MARK: - colunas de DataFrame

public enum ColumnSelection: Codable, Sendable {
    case all
    case numeric
    case include(columnNames: [String])
    case exclude(columnNames: [String])
}

internal func _cmlcNumerico(_ t: any Any.Type) -> Bool {
    t == Double.self || t == Float.self || t == Int.self || t == Int8.self || t == Int16.self || t == Int32.self || t == Int64.self
        || t == UInt.self || t == UInt8.self || t == UInt16.self || t == UInt32.self || t == UInt64.self
}

extension DataFrame {
    public func selecting(_ selection: ColumnSelection) -> DataFrame {
        switch selection {
        case .all: return self
        case .numeric: return selecting(columnNames: columns.filter { _cmlcNumerico($0.wrappedElementType) }.map(\.name))
        case .include(let nomes): return selecting(columnNames: nomes.filter { indexOfColumn($0) != nil })
        case .exclude(let nomes):
            let fora = Set(nomes)
            return selecting(columnNames: columns.map(\.name).filter { !fora.contains($0) })
        }
    }

    /// uma coluna para os atributos e outra para as anotações
    public init<S, Feature, Annotation>(_ sequence: S, featuresColumnID: ColumnID<Feature>, annotationsColumnID: ColumnID<Annotation>) throws where S: Sequence, S.Element == AnnotatedFeature<Feature, Annotation> {
        guard featuresColumnID.name != annotationsColumnID.name else {
            throw TabularPipelineDataError.incorrectType(operation: "DataFrame.init", columnName: annotationsColumnID.name,
                                                         actual: "\(Feature.self)", expected: "\(Annotation.self)")
        }
        let itens = Array(sequence)
        self.init()
        append(column: Column(featuresColumnID, contents: itens.map(\.feature)))
        append(column: Column(annotationsColumnID, contents: itens.map(\.annotation)))
    }
}

/// a coluna `nome` com o tipo pedido, ou o erro do macOS quando falta ou é de outro tipo
internal func _cmlcColuna<T>(_ df: DataFrame, _ nome: String, _ tipo: T.Type, _ op: String) throws -> Column<T> {
    guard let i = df.indexOfColumn(nome) else { throw TabularPipelineDataError.missingColumn(operation: op, columnName: nome) }
    let c = df.columns[i]
    guard c.wrappedElementType == T.self else {
        throw TabularPipelineDataError.incorrectType(operation: op, columnName: nome, actual: "\(c.wrappedElementType)", expected: "\(T.self)")
    }
    return c.assumingType(T.self)
}

internal func _cmlcPoeColuna<T>(_ df: inout DataFrame, _ nome: String, _ valores: [T]) {
    let col = Column<T>(name: nome, contents: valores)
    if df.indexOfColumn(nome) != nil { df.replaceColumn(nome, with: col) } else { df.append(column: col) }
}

internal enum _CMLCChavesSeletor: String, CodingKey { case transformers, columnMapping }

public struct ColumnSelectorTransformer<Base, UnwrappedInput>: TabularTransformer where Base: Transformer, Base.Input == UnwrappedInput? {
    public var transformers: [String: Base]
    public var columnMapping: [String: String]
    public init(transformers: [String: Base], columnMapping: [String: String] = [:]) {
        self.transformers = transformers
        self.columnMapping = columnMapping
    }

    /// cada coluna escolhida passa pelo seu transformador; a saída substitui a coluna ou vai para o nome mapeado
    public func applied(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        var df = input
        for nome in transformers.keys.sorted() {
            let t = transformers[nome]!
            let col = try _cmlcColuna(input, nome, UnwrappedInput.self, "ColumnSelectorTransformer")
            var saida: [Base.Output] = []
            saida.reserveCapacity(col.count)
            for x in col {
                try Task.checkCancellation()
                saida.append(try await t.applied(to: x, eventHandler: eventHandler))
            }
            _cmlcPoeColuna(&df, columnMapping[nome] ?? nome, saida)
        }
        return df
    }

    public typealias Input = DataFrame
    public typealias Output = DataFrame
}

extension ColumnSelectorTransformer: CustomDebugStringConvertible {
    public var debugDescription: String {
        transformers.keys.sorted().map { "\($0) -> \(columnMapping[$0] ?? $0): \(transformers[$0]!)" }.joined(separator: "\n")
    }
}

extension ColumnSelectorTransformer: Sendable where Base: Sendable, UnwrappedInput: Sendable {}

extension ColumnSelectorTransformer: Codable where Base: Decodable, Base: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesSeletor.self)
        try c.encode(transformers, forKey: .transformers)
        try c.encode(columnMapping, forKey: .columnMapping)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesSeletor.self)
        transformers = try c.decode([String: Base].self, forKey: .transformers)
        columnMapping = try c.decode([String: String].self, forKey: .columnMapping)
    }
}

public struct ColumnSelector<Estimator, UnwrappedInput>: TabularEstimator where Estimator: CreateMLComponents.Estimator, Estimator.Transformer.Input == UnwrappedInput? {
    public var columnSelection: ColumnSelection
    public var estimator: Estimator
    public typealias Transformer = ColumnSelectorTransformer<Estimator.Transformer, UnwrappedInput>
    public typealias Input = Estimator.Transformer.Input
    public typealias Output = Estimator.Transformer.Output

    public init(_ columnSelection: ColumnSelection, estimator: Estimator) {
        self.columnSelection = columnSelection
        self.estimator = estimator
    }

    public init<T>(_ columnSelection: ColumnSelection, transformer: T) where Estimator == TransformerToEstimatorAdaptor<T>, T: CreateMLComponents.Transformer, T.Input == UnwrappedInput? {
        self.init(columnSelection, estimator: TransformerToEstimatorAdaptor(transformer))
    }

    public init(columns: [String], estimator: Estimator) {
        self.init(.include(columnNames: columns), estimator: estimator)
    }

    /// as colunas do tipo de entrada que a seleção escolhe; um nome incluído que falta é erro
    internal func _nomes(_ df: DataFrame) throws -> [String] {
        let tipadas = df.columns.filter { $0.wrappedElementType == UnwrappedInput.self }.map(\.name)
        switch columnSelection {
        case .all: return tipadas
        case .numeric: return _cmlcNumerico(UnwrappedInput.self) ? tipadas : []
        case .include(let nomes):
            for n in nomes { _ = try _cmlcColuna(df, n, UnwrappedInput.self, "ColumnSelector") }
            return nomes
        case .exclude(let nomes):
            let fora = Set(nomes)
            return tipadas.filter { !fora.contains($0) }
        }
    }

    public func fitted(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> ColumnSelector<Estimator, UnwrappedInput>.Transformer {
        var ts: [String: Estimator.Transformer] = [:]
        for nome in try _nomes(input) {
            let col = try _cmlcColuna(input, nome, UnwrappedInput.self, "ColumnSelector")
            ts[nome] = try await estimator.fitted(to: Array(col), eventHandler: eventHandler)
        }
        return ColumnSelectorTransformer(transformers: ts)
    }

    public func encode(_ transformer: ColumnSelector<Estimator, UnwrappedInput>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        let nomes = transformer.transformers.keys.sorted()
        try encoder.encode(nomes)
        try encoder.encode(transformer.columnMapping)
        for n in nomes { try estimator.encode(transformer.transformers[n]!, to: &encoder) }
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> ColumnSelector<Estimator, UnwrappedInput>.Transformer {
        let nomes = try decoder.decode([String].self)
        let mapa = try decoder.decode([String: String].self)
        var ts: [String: Estimator.Transformer] = [:]
        for n in nomes { ts[n] = try estimator.decode(from: &decoder) }
        return ColumnSelectorTransformer(transformers: ts, columnMapping: mapa)
    }
}

extension ColumnSelector: UpdatableTabularEstimator where Estimator: UpdatableEstimator {
    /// sem colunas: cada coluna ganha o seu transformador na primeira atualização
    public func makeTransformer() -> ColumnSelectorTransformer<Estimator.Transformer, UnwrappedInput> { ColumnSelectorTransformer(transformers: [:]) }

    public func update(_ transformer: inout ColumnSelector<Estimator, UnwrappedInput>.Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {
        for nome in try _nomes(input) {
            let col = try _cmlcColuna(input, nome, UnwrappedInput.self, "ColumnSelector")
            var t = transformer.transformers[nome] ?? estimator.makeTransformer()
            try await estimator.update(&t, with: Array(col), eventHandler: eventHandler)
            transformer.transformers[nome] = t
        }
    }

    public func encodeWithOptimizer(_ transformer: ColumnSelector<Estimator, UnwrappedInput>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        let nomes = transformer.transformers.keys.sorted()
        try encoder.encode(nomes)
        try encoder.encode(transformer.columnMapping)
        for n in nomes { try estimator.encodeWithOptimizer(transformer.transformers[n]!, to: &encoder) }
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> ColumnSelector<Estimator, UnwrappedInput>.Transformer {
        let nomes = try decoder.decode([String].self)
        let mapa = try decoder.decode([String: String].self)
        var ts: [String: Estimator.Transformer] = [:]
        for n in nomes { ts[n] = try estimator.decodeWithOptimizer(from: &decoder) }
        return ColumnSelectorTransformer(transformers: ts, columnMapping: mapa)
    }
}

extension ColumnSelector: Sendable where Estimator: Sendable, UnwrappedInput: Sendable {}

// MARK: - AnnotatedFeatureProvider

public struct AnnotatedFeatureProvider<Base, UnwrappedInput>: SupervisedTabularEstimator where Base: SupervisedEstimator, Base.Transformer.Input == UnwrappedInput? {
    public typealias Transformer = ColumnSelectorTransformer<Base.Transformer, UnwrappedInput>
    public typealias Annotation = Base.Annotation
    public var base: Base
    public var annotationColumnID: ColumnID<AnnotatedFeatureProvider<Base, UnwrappedInput>.Annotation>
    public var featuresColumnName: String
    public var resultsColumnName: String

    public init(_ base: Base, annotationsColumnName: String = "targets", featuresColumnName: String = "features", resultsColumnName: String = "results") {
        self.base = base
        annotationColumnID = ColumnID(annotationsColumnName, Annotation.self)
        self.featuresColumnName = featuresColumnName
        self.resultsColumnName = resultsColumnName
    }

    internal func _exemplos(_ df: DataFrame) throws -> [AnnotatedFeature<UnwrappedInput?, Annotation>] {
        let f = try _cmlcColuna(df, featuresColumnName, UnwrappedInput.self, "AnnotatedFeatureProvider")
        let a = try _cmlcColuna(df, annotationColumnID.name, Annotation.self, "AnnotatedFeatureProvider")
        var r: [AnnotatedFeature<UnwrappedInput?, Annotation>] = []
        r.reserveCapacity(f.count)
        for i in 0..<f.count {
            guard let ann = a[i] else { throw PipelineDataError.missingAnnotation(operation: "AnnotatedFeatureProvider") }
            r.append(AnnotatedFeature(feature: f[i], annotation: ann))
        }
        return r
    }

    internal func _embrulha(_ t: Base.Transformer) -> Transformer {
        ColumnSelectorTransformer(transformers: [featuresColumnName: t], columnMapping: [featuresColumnName: resultsColumnName])
    }

    internal func _interno(_ t: Transformer) throws -> Base.Transformer {
        guard let b = t.transformers[featuresColumnName] else {
            throw EstimatorEncodingError.invalidState(debugDescription: "No transformer for column '\(featuresColumnName)'.")
        }
        return b
    }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame? = nil, eventHandler: EventHandler? = nil) async throws -> ColumnSelectorTransformer<Base.Transformer, UnwrappedInput> {
        let treino = try _exemplos(input)
        if let validation {
            return _embrulha(try await base.fitted(to: treino, validateOn: try _exemplos(validation), eventHandler: eventHandler))
        }
        return _embrulha(try await base.fitted(to: treino, eventHandler: eventHandler))
    }

    public func encode(_ transformer: AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encode(try _interno(transformer), to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer {
        _embrulha(try base.decode(from: &decoder))
    }
}

extension AnnotatedFeatureProvider: UpdatableSupervisedTabularEstimator where Base: UpdatableSupervisedEstimator {
    public func makeTransformer() -> AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer { _embrulha(base.makeTransformer()) }

    public func update(_ transformer: inout AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {
        var t = try _interno(transformer)
        try await base.update(&t, with: try _exemplos(input), eventHandler: eventHandler)
        transformer = _embrulha(t)
    }

    public func encodeWithOptimizer(_ transformer: AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encodeWithOptimizer(try _interno(transformer), to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> AnnotatedFeatureProvider<Base, UnwrappedInput>.Transformer {
        _embrulha(try base.decodeWithOptimizer(from: &decoder))
    }
}

extension AnnotatedFeatureProvider: Sendable where Base: Sendable {}
