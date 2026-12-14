// mOS — overlay Swift do CreateMLComponents: Classification, ClassificationDistribution, ClassificationMetrics
// (matriz de contagens predito × verdadeiro, precisão, revocação, F1) e MultiLabelClassificationMetrics (limiar de
// confiança por rótulo escolhido pela estratégia, precisão média por rótulo e mAP). Tudo calculado na CPU.
// Fica de fora: ClassificationMetrics.makeConfusionMatrix(), que devolve MLShapedArray (CoreML em Swift).
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation

// MARK: - Classification

public struct Classification<Label>: Hashable where Label: Hashable {
    public var label: Label
    public var probability: Float
    public init(label: Label, probability: Float) {
        self.label = label
        self.probability = probability
    }
}

extension Classification: Codable where Label: Decodable, Label: Encodable {
    private enum _Chaves: String, CodingKey { case label, probability }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(label, forKey: .label)
        try c.encode(probability, forKey: .probability)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        label = try c.decode(Label.self, forKey: .label)
        probability = try c.decode(Float.self, forKey: .probability)
    }
}

extension Classification: Sendable where Label: Sendable {}

// MARK: - ClassificationDistribution

/// distribuição ordenada da maior para a menor probabilidade (como no macOS)
public struct ClassificationDistribution<Label>: Collection where Label: Hashable {
    internal var _itens: [Classification<Label>]
    internal var _indice: [Label: Int]

    public var mostLikelyLabel: Label? { _itens.first?.label }
    public var labelsSortedByProbability: [Label] { _itens.map(\.label) }
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }

    public init<C>(_ classifications: C) where C: Collection, C.Element == Classification<Label> {
        // ordenação estável: empates mantêm a ordem de entrada
        _itens = classifications.enumerated().sorted {
            $0.element.probability != $1.element.probability ? $0.element.probability > $1.element.probability : $0.offset < $1.offset
        }.map(\.element)
        var d: [Label: Int] = [:]
        for (i, c) in _itens.enumerated() where d[c.label] == nil { d[c.label] = i }
        _indice = d
    }

    public func topLabels(_ amount: Int) -> [Label] { Array(_itens.prefix(Swift.max(0, amount)).map(\.label)) }
    public subscript(index: Int) -> Classification<Label> { _itens[index] }
    public subscript(label: Label) -> Float? { _indice[label].map { _itens[$0].probability } }
    public subscript(bounds: Range<Int>) -> Slice<ClassificationDistribution<Label>> { Slice(base: self, bounds: bounds) }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }

    public func map<T>(_ transform: (Classification<Label>) throws -> Classification<T>) rethrows -> ClassificationDistribution<T> where T: Hashable {
        ClassificationDistribution<T>(try _itens.map(transform))
    }

    public typealias Element = Classification<Label>
    public typealias Index = Int
    public typealias Indices = DefaultIndices<ClassificationDistribution<Label>>
    public typealias Iterator = IndexingIterator<ClassificationDistribution<Label>>
    public typealias SubSequence = Slice<ClassificationDistribution<Label>>
}

extension ClassificationDistribution: Equatable {
    public static func == (a: ClassificationDistribution<Label>, b: ClassificationDistribution<Label>) -> Bool { a._itens == b._itens }
}

extension ClassificationDistribution: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_itens) }
}

extension ClassificationDistribution: Codable where Label: Decodable, Label: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(_itens)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self.init(try c.decode([Classification<Label>].self))
    }
}

extension ClassificationDistribution: Sendable where Label: Sendable {}

// MARK: - ClassificationMetrics

public struct ClassificationMetrics<Label> where Label: Hashable {
    /// contagens [verdadeiro: [predito: n]]
    internal var _contagem: [Label: [Label: Int]] = [:]
    internal var _total = 0
    internal var _acertos = 0
    internal var _precisaoFixa: Double?

    public var exampleCount: Int { _total }
    public var labels: Set<Label>
    public var restrictToKnownLabels: Bool

    public var accuracy: Double {
        get { _precisaoFixa ?? (_total == 0 ? 0 : Double(_acertos) / Double(_total)) }
        set { _precisaoFixa = newValue }
    }

    public init() {
        labels = []
        restrictToKnownLabels = false
    }

    public init<Predicted, Correct>(predicted: Predicted, groundTruth: Correct, labels: Set<Label>) where Label == Predicted.Element, Predicted: Sequence, Correct: Sequence, Predicted.Element == Correct.Element {
        self.labels = labels
        restrictToKnownLabels = true
        add(predicted: predicted, groundTruth: groundTruth)
    }

    public init<Predicted, Correct>(_ predicted: Predicted, _ groundTruth: Correct) where Label == Predicted.Element, Predicted: Collection, Correct: Collection, Predicted.Element == Correct.Element {
        self.init()
        add(predicted: predicted, groundTruth: groundTruth)
    }

    public init(_ pairs: some Sequence<(predicted: Label, label: Label)>, labels: Set<Label>) {
        self.labels = labels
        restrictToKnownLabels = true
        add(pairs)
    }

    public init(_ pairs: some Sequence<(predicted: Label, label: Label)>) {
        self.init()
        add(pairs)
    }

    /// cada sequência temporal vale um exemplo por elemento: o rótulo mais provável contra a anotação
    public init<S, Inner>(_ predicted: S) async throws where S: Sequence, Inner: TemporalSequence, S.Element == AnnotatedFeature<Inner, Label>, Inner.Feature == ClassificationDistribution<Label> {
        self.init()
        for item in predicted {
            for try await f in item.feature {
                if let p = f.feature.mostLikelyLabel { _adiciona(p, item.annotation) }
            }
        }
    }

    internal mutating func _adiciona(_ p: Label, _ v: Label) {
        if restrictToKnownLabels && (!labels.contains(p) || !labels.contains(v)) { return }
        if !restrictToKnownLabels {
            labels.insert(p)
            labels.insert(v)
        }
        _contagem[v, default: [:]][p, default: 0] += 1
        _total += 1
        if p == v { _acertos += 1 }
        _precisaoFixa = nil
    }

    public mutating func add(predicted: some Sequence<Label>, groundTruth: some Sequence<Label>) {
        for (p, v) in zip(predicted, groundTruth) { _adiciona(p, v) }
    }

    public mutating func add(_ pairs: some Sequence<(predicted: Label, label: Label)>) {
        for x in pairs { _adiciona(x.predicted, x.label) }
    }

    public func count(label: Label) -> Int { _contagem[label]?.values.reduce(0, +) ?? 0 }
    public func count(predicted: Label) -> Int { _contagem.values.reduce(0) { $0 + ($1[predicted] ?? 0) } }
    public func count(predicted: Label, label: Label) -> Int { _contagem[label]?[predicted] ?? 0 }
    public func truePositiveCount(of label: Label) -> Int { count(predicted: label, label: label) }
    public func falsePositiveCount(of label: Label) -> Int { count(predicted: label) - truePositiveCount(of: label) }
    public func falseNegativeCount(of label: Label) -> Int { count(label: label) - truePositiveCount(of: label) }
    public func trueNegativeCount(of label: Label) -> Int {
        _total - truePositiveCount(of: label) - falsePositiveCount(of: label) - falseNegativeCount(of: label)
    }

    public func mapLabels<T>(_ transform: (Label) throws -> T) rethrows -> ClassificationMetrics<T> where T: Hashable {
        var r = ClassificationMetrics<T>()
        r.restrictToKnownLabels = restrictToKnownLabels
        r.labels = Set(try labels.map(transform))
        for (v, linha) in _contagem {
            let tv = try transform(v)
            for (p, n) in linha {
                let tp = try transform(p)
                r._contagem[tv, default: [:]][tp, default: 0] += n
                r._total += n
                if tp == tv { r._acertos += n }
            }
        }
        r._precisaoFixa = _precisaoFixa
        return r
    }
}

extension ClassificationMetrics {
    public func precisionScore(label: Label) -> Double {
        let d = truePositiveCount(of: label) + falsePositiveCount(of: label)
        return d == 0 ? 0 : Double(truePositiveCount(of: label)) / Double(d)
    }

    public func recallScore(label: Label) -> Double {
        let d = truePositiveCount(of: label) + falseNegativeCount(of: label)
        return d == 0 ? 0 : Double(truePositiveCount(of: label)) / Double(d)
    }

    public func f1Score(label: Label) -> Double {
        let p = precisionScore(label: label), r = recallScore(label: label)
        return p + r == 0 ? 0 : 2 * p * r / (p + r)
    }
}

extension ClassificationMetrics: Sendable where Label: Sendable {}

// MARK: - MultiLabelClassificationMetrics

public struct MultiLabelClassificationMetrics<Label> where Label: Hashable {
    internal var _limiares: [Label: Float]
    internal var _rotulos: Set<Label>
    internal var _exemplos = 0
    internal var _tp: [Label: Int] = [:]
    internal var _fp: [Label: Int] = [:]
    internal var _fn: [Label: Int] = [:]
    internal var _tn: [Label: Int] = [:]
    internal var _map: Float = 0

    public var exampleCount: Int { _exemplos }
    public var labels: Set<Label> { _rotulos }
    public var confidenceThresholds: [Label: Float] { _limiares }
    public var meanAveragePrecision: Float { _map }

    internal static func _pares(_ c: some Sequence<ClassificationDistribution<Label>>, _ g: some Sequence<Set<Label>>) -> [(classification: ClassificationDistribution<Label>, labels: Set<Label>)] {
        zip(c, g).map { (classification: $0.0, labels: $0.1) }
    }

    /// precisão média (área sob a curva precisão × revocação, passo a passo) de um rótulo
    internal static func _ap(_ pares: [(classification: ClassificationDistribution<Label>, labels: Set<Label>)], _ l: Label) -> Float? {
        let positivos = pares.reduce(0) { $0 + ($1.labels.contains(l) ? 1 : 0) }
        guard positivos > 0 else { return nil }
        let ord = pares.map { ($0.classification[l] ?? 0, $0.labels.contains(l)) }.sorted { $0.0 > $1.0 }
        var tp = 0, soma: Float = 0
        for (i, x) in ord.enumerated() where x.1 {
            tp += 1
            soma += Float(tp) / Float(i + 1)
        }
        return soma / Float(positivos)
    }

    internal static func _rotulosDe(_ pares: [(classification: ClassificationDistribution<Label>, labels: Set<Label>)]) -> Set<Label> {
        var s = Set<Label>()
        for p in pares {
            s.formUnion(p.labels)
            for c in p.classification { s.insert(c.label) }
        }
        return s
    }

    /// limiar de um rótulo pela estratégia, varrendo as confianças observadas
    internal static func _limiar(_ pares: [(classification: ClassificationDistribution<Label>, labels: Set<Label>)], _ l: Label, _ e: ThresholdSelectionStrategy) throws -> Float {
        if case .fixed(let m) = e {
            guard let t = m[l] else {
                throw PipelineDataError.incompatibleConfiguration(operation: "MultiLabelClassificationMetrics", debugDescription: "Missing threshold for label \(l).")
            }
            return t
        }
        let pts = pares.map { ($0.classification[l] ?? 0, $0.labels.contains(l)) }
        let candidatos = Set(pts.map(\.0)).sorted()
        guard !candidatos.isEmpty else { return 0.5 }
        let pos = pts.filter(\.1).count
        var melhor: Float = candidatos[0], melhorNota = -Float.infinity
        for t in candidatos {
            var tp = 0, fp = 0
            for (s, y) in pts where s >= t { if y { tp += 1 } else { fp += 1 } }
            let p: Float = tp + fp == 0 ? 1 : Float(tp) / Float(tp + fp)
            let r: Float = pos == 0 ? 1 : Float(tp) / Float(pos)
            let nota: Float
            switch e {
            case .balancedPrecisionAndRecall: nota = -abs(p - r) + (p + r) * 1e-3
            case .precision(let alvo, let minR): nota = r >= minR ? -abs(p - alvo) : -Float.infinity
            case .recall(let alvo, let minP): nota = p >= minP ? -abs(r - alvo) : -Float.infinity
            case .fixed: nota = 0
            }
            if nota > melhorNota {
                melhorNota = nota
                melhor = t
            }
        }
        return melhor
    }

    public init(classifications: some Sequence<ClassificationDistribution<Label>>, groundTruth: some Sequence<Set<Label>>, strategy: MultiLabelClassificationMetrics<Label>.ThresholdSelectionStrategy, labels: Set<Label>) throws {
        try self.init(Self._pares(classifications, groundTruth), strategy: strategy, labels: labels)
    }

    public init(classifications: some Sequence<ClassificationDistribution<Label>>, groundTruth: some Sequence<Set<Label>>, strategy: MultiLabelClassificationMetrics<Label>.ThresholdSelectionStrategy) throws {
        try self.init(Self._pares(classifications, groundTruth), strategy: strategy)
    }

    public init(_ pairs: some Sequence<(classification: ClassificationDistribution<Label>, labels: Set<Label>)>, strategy: MultiLabelClassificationMetrics<Label>.ThresholdSelectionStrategy, labels: Set<Label>) throws {
        let v = Array(pairs)
        var t: [Label: Float] = [:]
        for l in labels { t[l] = try Self._limiar(v, l, strategy) }
        self.init(confidenceThresholds: t)
        add(v)
    }

    public init(_ pairs: some Sequence<(classification: ClassificationDistribution<Label>, labels: Set<Label>)>, strategy: MultiLabelClassificationMetrics<Label>.ThresholdSelectionStrategy) throws {
        let v = Array(pairs)
        try self.init(v, strategy: strategy, labels: Self._rotulosDe(v))
    }
}

extension MultiLabelClassificationMetrics {
    public static func meanAveragePrecisionScore(classifications: some Sequence<ClassificationDistribution<Label>>, groundTruth: some Sequence<Set<Label>>, labels: Set<Label>) -> Float {
        meanAveragePrecisionScore(_pares(classifications, groundTruth), labels: labels)
    }

    public static func meanAveragePrecisionScore(classifications: some Sequence<ClassificationDistribution<Label>>, groundTruth: some Sequence<Set<Label>>) -> Float {
        meanAveragePrecisionScore(_pares(classifications, groundTruth))
    }

    public static func meanAveragePrecisionScore(_ pairs: some Sequence<(classification: ClassificationDistribution<Label>, labels: Set<Label>)>, labels: Set<Label>) -> Float {
        let v = Array(pairs)
        let aps = labels.compactMap { _ap(v, $0) }
        return aps.isEmpty ? 0 : aps.reduce(0, +) / Float(aps.count)
    }

    public static func meanAveragePrecisionScore(_ pairs: some Sequence<(classification: ClassificationDistribution<Label>, labels: Set<Label>)>) -> Float {
        let v = Array(pairs)
        return meanAveragePrecisionScore(v, labels: _rotulosDe(v))
    }
}

extension MultiLabelClassificationMetrics {
    public init(confidenceThresholds: [Label: Float]) {
        _limiares = confidenceThresholds
        _rotulos = Set(confidenceThresholds.keys)
    }

    public mutating func add(classifications: some Sequence<ClassificationDistribution<Label>>, groundTruth: some Sequence<Set<Label>>) {
        add(Self._pares(classifications, groundTruth))
    }

    public mutating func add(_ pairs: some Sequence<(classification: ClassificationDistribution<Label>, labels: Set<Label>)>) {
        let v = Array(pairs)
        for p in v {
            _exemplos += 1
            for l in _rotulos {
                let previsto = (p.classification[l] ?? 0) >= (_limiares[l] ?? 0.5)
                let real = p.labels.contains(l)
                switch (previsto, real) {
                case (true, true): _tp[l, default: 0] += 1
                case (true, false): _fp[l, default: 0] += 1
                case (false, true): _fn[l, default: 0] += 1
                case (false, false): _tn[l, default: 0] += 1
                }
            }
        }
        _map = Self.meanAveragePrecisionScore(v, labels: _rotulos)
    }

    public func count(of label: Label) -> Int { truePositiveCount(of: label) + falseNegativeCount(of: label) }
    public func truePositiveCount(of label: Label) -> Int { _tp[label] ?? 0 }
    public func trueNegativeCount(of label: Label) -> Int { _tn[label] ?? 0 }
    public func falsePositiveCount(of label: Label) -> Int { _fp[label] ?? 0 }
    public func falseNegativeCount(of label: Label) -> Int { _fn[label] ?? 0 }

    public func f1Score(for label: Label) -> Float {
        let p = precisionScore(for: label), r = recallScore(for: label)
        return p + r == 0 ? 0 : 2 * p * r / (p + r)
    }

    public func precisionScore(for label: Label) -> Float {
        let d = truePositiveCount(of: label) + falsePositiveCount(of: label)
        return d == 0 ? 0 : Float(truePositiveCount(of: label)) / Float(d)
    }

    public func recallScore(for label: Label) -> Float {
        let d = count(of: label)
        return d == 0 ? 0 : Float(truePositiveCount(of: label)) / Float(d)
    }
}

extension MultiLabelClassificationMetrics {
    public enum ThresholdSelectionStrategy: Hashable, Equatable {
        case balancedPrecisionAndRecall
        case precision(Float, minimumRecall: Float)
        case recall(Float, minimumPrecision: Float)
        case fixed([Label: Float])
    }
}

internal enum _CMLCChavesLimiar: String, CodingKey { case kind, value, minimum, thresholds }

extension MultiLabelClassificationMetrics.ThresholdSelectionStrategy: Encodable where Label: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesLimiar.self)
        switch self {
        case .balancedPrecisionAndRecall: try c.encode("balancedPrecisionAndRecall", forKey: .kind)
        case .precision(let v, let m):
            try c.encode("precision", forKey: .kind)
            try c.encode(v, forKey: .value)
            try c.encode(m, forKey: .minimum)
        case .recall(let v, let m):
            try c.encode("recall", forKey: .kind)
            try c.encode(v, forKey: .value)
            try c.encode(m, forKey: .minimum)
        case .fixed(let t):
            try c.encode("fixed", forKey: .kind)
            try c.encode(Array(t.keys), forKey: .thresholds)
            try c.encode(Array(t.values), forKey: .value)
        }
    }
}

extension MultiLabelClassificationMetrics.ThresholdSelectionStrategy: Decodable where Label: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesLimiar.self)
        switch try c.decode(String.self, forKey: .kind) {
        case "balancedPrecisionAndRecall": self = .balancedPrecisionAndRecall
        case "precision": self = .precision(try c.decode(Float.self, forKey: .value), minimumRecall: try c.decode(Float.self, forKey: .minimum))
        case "recall": self = .recall(try c.decode(Float.self, forKey: .value), minimumPrecision: try c.decode(Float.self, forKey: .minimum))
        case "fixed":
            let k = try c.decode([Label].self, forKey: .thresholds), v = try c.decode([Float].self, forKey: .value)
            self = .fixed(Dictionary(zip(k, v), uniquingKeysWith: { a, _ in a }))
        case let o:
            throw DecodingError.dataCorruptedError(forKey: .kind, in: c, debugDescription: "Unknown threshold selection strategy '\(o)'.")
        }
    }
}

extension MultiLabelClassificationMetrics.ThresholdSelectionStrategy: Sendable where Label: Sendable {}

extension MultiLabelClassificationMetrics: Sendable where Label: Sendable {}
