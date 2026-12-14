// mOS — overlay Swift do CreateML: erro (MLCreateError), estratégia de divisão (MLSplitStrategy), metadados do
// modelo, métricas de regressão e de classificação, e o motor comum dos modelos tabulares: a leitura do DataFrame
// (colunas numéricas viram uma coluna da matriz, colunas de texto viram one-hot), os rótulos das classes, a divisão
// de validação, o reescalonamento e a álgebra linear (Cholesky). Tudo na CPU.
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - MLCreateError

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public let MLCreateErrorDomain: String = "com.apple.CreateML"

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public enum MLCreateError: Error, Sendable {
    case generic(reason: String)
    case type(reason: String)
    case io(reason: String)
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    case cancelled
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    case incompatibleParameters(parameter: String, originalValue: String, newValue: String)
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    case modifiedTrainingData
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLCreateError: LocalizedError {
    public var failureReason: String? {
        switch self {
        case .generic(let r), .type(let r), .io(let r): return r
        case .cancelled: return "The training session was cancelled."
        case let .incompatibleParameters(p, o, n):
            return "The parameter \(p) changed from \(o) to \(n), which is incompatible with the saved training session."
        case .modifiedTrainingData: return "The training data changed since the training session was created."
        }
    }

    public var errorDescription: String? {
        switch self {
        case .generic: return "Generic error: " + (failureReason ?? "")
        case .type: return "Type error: " + (failureReason ?? "")
        case .io: return "IO error: " + (failureReason ?? "")
        case .cancelled, .incompatibleParameters, .modifiedTrainingData: return failureReason
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLCreateError: CustomNSError {
    public static var errorDomain: String { MLCreateErrorDomain }

    public var errorCode: Int {
        switch self {
        case .generic: return 0
        case .type: return 1
        case .io: return 2
        case .cancelled: return 3
        case .incompatibleParameters: return 4
        case .modifiedTrainingData: return 5
        }
    }

    public var errorUserInfo: [String: Any] {
        var info: [String: Any] = [:]
        if let d = errorDescription { info["NSLocalizedDescription"] = d }
        if let r = failureReason { info["NSLocalizedFailureReason"] = r }
        return info
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLCreateError: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { errorDescription ?? "MLCreateError" }
    public var debugDescription: String { description }
}

// MARK: - MLSplitStrategy

@available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
public enum MLSplitStrategy: Sendable {
    case automatic
    case fixed(ratio: Double, seed: Int?)

    /// fração dos exemplos que fica no treino e a semente. Na automática, com 50 exemplos ou mais, até 10% vão para a
    /// validação; abaixo disso não há validação.
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public func resolve(count: Int) -> (ratio: Double, seed: Int) {
        switch self {
        case .automatic:
            return (count < 50 ? 1.0 : 0.9, 42)
        case let .fixed(ratio, seed):
            return (Swift.min(Swift.max(ratio, 0), 1), seed ?? 42)
        }
    }
}

// MARK: - MLModelMetadata

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLModelMetadata: Sendable {
    public var author: String
    public var shortDescription: String
    public var license: String?
    public var version: String
    public var additional: [String: String]?

    public init(author: String = ProcessInfo.processInfo.fullUserName,
                shortDescription: String = "A model trained using CreateML for use with CoreML.",
                license: String? = nil, version: String = "1", additional: [String: String]? = nil) {
        self.author = author
        self.shortDescription = shortDescription
        self.license = license
        self.version = version
        self.additional = additional
    }
}

// MARK: - métricas

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLRegressorMetrics: Sendable {
    internal var _maximumError: Double
    internal var _rmse: Double
    internal var _error: (any Error & Sendable)?

    public var error: (any Error)? { _error }
    public var isValid: Bool { _error == nil }
    public var maximumError: Double { _maximumError }
    public var rootMeanSquaredError: Double { _rmse }

    public init(maximumError: Double, rootMeanSquaredError: Double) {
        _maximumError = maximumError
        _rmse = rootMeanSquaredError
        _error = nil
    }

    internal init(failure: any Error) {
        _maximumError = .nan
        _rmse = .nan
        _error = _cmlSendableError(failure)
    }

    internal init(truth: [Double], predicted: [Double]) {
        var mx = 0.0, sq = 0.0
        for (t, p) in zip(truth, predicted) {
            let e = Swift.abs(t - p)
            mx = Swift.max(mx, e)
            sq += e * e
        }
        _maximumError = mx
        _rmse = truth.isEmpty ? .nan : (sq / Double(truth.count)).squareRoot()
        _error = truth.isEmpty ? MLCreateError.generic(reason: "No examples to evaluate.") : nil
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRegressorMetrics: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        if let e = _error { return "Invalid metrics: \(e)" }
        return "Max Error: \(_maximumError)\nRoot Mean Squared Error: \(_rmse)"
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLClassifierMetrics {
    internal var _classificationError: Double
    internal var _confusion: DataFrame
    internal var _precisionRecall: DataFrame
    internal var _error: (any Error)?

    public var error: (any Error)? { _error }
    public var isValid: Bool { _error == nil }
    public var classificationError: Double { _classificationError }

    /// colunas "True Label", "Predicted" e "Count"
    @available(macOS 14, iOS 17.0, tvOS 17.0, *)
    public var confusionDataFrame: DataFrame { _confusion }

    /// colunas "Class", "Precision" e "Recall"
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
    public var precisionRecallDataFrame: DataFrame { _precisionRecall }

    internal init(failure: any Error) {
        _classificationError = .nan
        _confusion = DataFrame()
        _precisionRecall = DataFrame()
        _error = failure
    }

    internal init(truth: [Int], predicted: [Int], labels: _CMLLabels) {
        _error = truth.isEmpty ? MLCreateError.generic(reason: "No examples to evaluate.") : nil
        let k = labels.count
        var m = Array(repeating: Array(repeating: 0, count: k), count: k)
        var wrong = 0
        for (t, p) in zip(truth, predicted) {
            m[t][p] += 1
            if t != p { wrong += 1 }
        }
        _classificationError = truth.isEmpty ? .nan : Double(wrong) / Double(truth.count)
        var tl: [Int] = [], pl: [Int] = [], cnt: [Int] = []
        for a in 0..<k {
            for b in 0..<k where m[a][b] > 0 {
                tl.append(a)
                pl.append(b)
                cnt.append(m[a][b])
            }
        }
        var conf = DataFrame()
        conf.append(column: labels.column(named: "True Label", tl))
        conf.append(column: labels.column(named: "Predicted", pl))
        conf.append(column: Column<Int>(name: "Count", contents: cnt).eraseToAnyColumn())
        _confusion = conf
        var prec: [Double?] = [], rec: [Double?] = []
        for c in 0..<k {
            let tp = Double(m[c][c])
            let col = (0..<k).reduce(0) { $0 + m[$1][c] }
            let row = m[c].reduce(0, +)
            prec.append(col == 0 ? nil : tp / Double(col))
            rec.append(row == 0 ? nil : tp / Double(row))
        }
        var pr = DataFrame()
        pr.append(column: labels.column(named: "Class", Array(0..<k)))
        pr.append(column: Column<Double>(name: "Precision", contents: prec).eraseToAnyColumn())
        pr.append(column: Column<Double>(name: "Recall", contents: rec).eraseToAnyColumn())
        _precisionRecall = pr
    }
}

@available(*, unavailable)
extension MLClassifierMetrics: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLClassifierMetrics: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        if let e = _error { return "Invalid metrics: \(e)" }
        return "Classification Error: \(_classificationError * 100)%\n\nConfusion Matrix:\n\(_confusion.description)\n\nPrecision/Recall:\n\(_precisionRecall.description)"
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - motor comum

internal func _cmlSendableError(_ e: any Error) -> any Error & Sendable {
    if let s = e as? MLCreateError { return s }
    return MLCreateError.generic(reason: String(describing: e))
}

/// gerador determinístico (SplitMix64) para as divisões e as subamostras
internal struct _CMLRandom: RandomNumberGenerator {
    var state: UInt64
    init(seed: Int) { state = UInt64(bitPattern: Int64(seed)) &+ 0x9E37_79B9_7F4A_7C15 }

    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

internal func _cmlDouble(_ v: Any?) -> Double? {
    switch v {
    case nil: return nil
    case let d as Double: return d
    case let f as Float: return Double(f)
    case let i as Int: return Double(i)
    case let b as Bool: return b ? 1 : 0
    case let i as any BinaryInteger: return Double(i)
    case let f as any BinaryFloatingPoint: return Double(f)
    default: return nil
    }
}

internal func _cmlIsNumeric(_ t: Any.Type) -> Bool {
    t == Double.self || t == Float.self || t == Int.self || t == Bool.self || t == Int64.self || t == Int32.self
        || t == Int16.self || t == Int8.self || t == UInt.self || t == UInt64.self || t == UInt32.self
        || t == UInt16.self || t == UInt8.self
}

/// como uma coluna de entrada vira colunas da matriz
internal enum _CMLFeatureKind {
    case numeric(fill: Double)
    case categorical([String])
}

internal struct _CMLEncoder {
    var names: [String]
    var kinds: [_CMLFeatureKind]
    var width: Int

    init(_ df: DataFrame, features: [String]) throws {
        names = features
        kinds = []
        width = 0
        for n in features {
            guard df.containsColumn(n) else { throw MLCreateError.generic(reason: "Column '\(n)' not found in the data.") }
            let c = df[n]
            if _cmlIsNumeric(c.wrappedElementType) {
                var s = 0.0, k = 0
                for v in c { if let d = _cmlDouble(v) { s += d; k += 1 } }
                kinds.append(.numeric(fill: k == 0 ? 0 : s / Double(k)))
                width += 1
            } else if c.wrappedElementType == String.self {
                var set = Set<String>()
                for v in c { if let s = v as? String { set.insert(s) } }
                let cats = set.sorted()
                kinds.append(.categorical(cats))
                width += cats.count
            } else {
                throw MLCreateError.type(reason: "Column '\(n)' has unsupported type \(c.wrappedElementType). Use numeric or String columns.")
            }
        }
    }

    func encode(_ df: DataFrame) throws -> [[Double]] {
        var cols: [AnyColumn] = []
        for n in names {
            guard df.containsColumn(n) else { throw MLCreateError.generic(reason: "Column '\(n)' not found in the data.") }
            cols.append(df[n])
        }
        let count = df.rows.count
        var out = Array(repeating: Array(repeating: 0.0, count: width), count: count)
        var off = 0
        for (j, kind) in kinds.enumerated() {
            let c = cols[j]
            switch kind {
            case .numeric(let fill):
                for i in 0..<count {
                    let v = c[i]
                    if v == nil {
                        out[i][off] = fill
                    } else if let d = _cmlDouble(v) {
                        out[i][off] = d
                    } else {
                        throw MLCreateError.type(reason: "Column '\(names[j])' must be numeric.")
                    }
                }
                off += 1
            case .categorical(let cats):
                var index: [String: Int] = [:]
                for (k, s) in cats.enumerated() { index[s] = k }
                for i in 0..<count {
                    if let s = c[i] as? String, let k = index[s] { out[i][off + k] = 1 }
                }
                off += cats.count
            }
        }
        return out
    }
}

/// classes de um alvo de classificação (Int ou String), em ordem
internal struct _CMLLabels {
    var ints: [Int]?
    var strings: [String]?

    var count: Int { ints?.count ?? strings?.count ?? 0 }

    init(_ c: AnyColumn) throws {
        if c.wrappedElementType == String.self {
            var s = Set<String>()
            for v in c {
                guard let x = v as? String else { throw MLCreateError.generic(reason: "The target column '\(c.name)' has missing values.") }
                s.insert(x)
            }
            strings = s.sorted()
        } else if c.wrappedElementType == Int.self {
            var s = Set<Int>()
            for v in c {
                guard let x = v as? Int else { throw MLCreateError.generic(reason: "The target column '\(c.name)' has missing values.") }
                s.insert(x)
            }
            ints = s.sorted()
        } else {
            throw MLCreateError.type(reason: "The target column '\(c.name)' must contain Int or String values.")
        }
        if count < 2 { throw MLCreateError.generic(reason: "The target column '\(c.name)' needs at least two classes.") }
    }

    /// índice da classe de cada linha; classes que o treino não viu dão erro
    func indices(_ c: AnyColumn) throws -> [Int] {
        var out: [Int] = []
        out.reserveCapacity(c.count)
        if let st = strings {
            var map: [String: Int] = [:]
            for (k, s) in st.enumerated() { map[s] = k }
            for v in c {
                guard let x = v as? String, let k = map[x] else {
                    throw MLCreateError.generic(reason: "The target column '\(c.name)' has a value the model doesn't know: \(String(describing: v)).")
                }
                out.append(k)
            }
        } else if let it = ints {
            var map: [Int: Int] = [:]
            for (k, s) in it.enumerated() { map[s] = k }
            for v in c {
                guard let x = v as? Int, let k = map[x] else {
                    throw MLCreateError.generic(reason: "The target column '\(c.name)' has a value the model doesn't know: \(String(describing: v)).")
                }
                out.append(k)
            }
        }
        return out
    }

    func column(named name: String, _ idx: [Int]) -> AnyColumn {
        if let st = strings { return Column<String>(name: name, contents: idx.map { st[$0] }).eraseToAnyColumn() }
        return Column<Int>(name: name, contents: idx.map { ints![$0] }).eraseToAnyColumn()
    }

    func name(_ k: Int) -> String {
        if let st = strings { return st[k] }
        return String(ints![k])
    }
}

internal func _cmlFeatureNames(_ df: DataFrame, target: String, features: [String]?) throws -> [String] {
    guard df.containsColumn(target) else { throw MLCreateError.generic(reason: "Target column '\(target)' not found in the data.") }
    let f = features ?? df.columns.map { $0.name }.filter { $0 != target }
    if f.isEmpty { throw MLCreateError.generic(reason: "There are no feature columns.") }
    if f.contains(target) { throw MLCreateError.generic(reason: "The target column '\(target)' can't be a feature column.") }
    return f
}

internal func _cmlRegressionTarget(_ df: DataFrame, _ target: String) throws -> [Double] {
    let c = df[target]
    guard _cmlIsNumeric(c.wrappedElementType) else {
        throw MLCreateError.type(reason: "The target column '\(target)' must be numeric for regression.")
    }
    var out: [Double] = []
    out.reserveCapacity(c.count)
    for v in c {
        guard let d = _cmlDouble(v) else { throw MLCreateError.generic(reason: "The target column '\(target)' has missing values.") }
        out.append(d)
    }
    return out
}

/// separa os índices de treino e de validação pela estratégia
internal func _cmlSplit(_ count: Int, _ s: MLSplitStrategy) -> (train: [Int], validation: [Int]) {
    let (ratio, seed) = s.resolve(count: count)
    var idx = Array(0..<count)
    var g = _CMLRandom(seed: seed)
    idx.shuffle(using: &g)
    let nt = Swift.max(1, Swift.min(count, Int((Double(count) * ratio).rounded())))
    return (Array(idx[..<nt]).sorted(), Array(idx[nt...]).sorted())
}

/// o que a validação de um modelo pede: dividir o treino, outra tabela, ou nada
internal enum _CMLValidation {
    case split(MLSplitStrategy)
    case frame(DataFrame)
    case none
}

/// matriz e alvo já separados em treino e validação
internal struct _CMLPrepared<T> {
    var xTrain: [[Double]]
    var yTrain: [T]
    var xValidation: [[Double]]
    var yValidation: [T]
}

internal func _cmlPrepare<T>(_ df: DataFrame, _ enc: _CMLEncoder, _ v: _CMLValidation,
                             target: (DataFrame) throws -> [T]) throws -> _CMLPrepared<T> {
    let x = try enc.encode(df)
    let y = try target(df)
    switch v {
    case .none:
        return _CMLPrepared(xTrain: x, yTrain: y, xValidation: [], yValidation: [])
    case .frame(let vf):
        return _CMLPrepared(xTrain: x, yTrain: y, xValidation: try enc.encode(vf), yValidation: try target(vf))
    case .split(let s):
        let (tr, va) = _cmlSplit(x.count, s)
        return _CMLPrepared(xTrain: tr.map { x[$0] }, yTrain: tr.map { y[$0] },
                            xValidation: va.map { x[$0] }, yValidation: va.map { y[$0] })
    }
}

/// média e desvio de cada coluna, para o reescalonamento
internal struct _CMLScaler {
    var mean: [Double]
    var scale: [Double]

    init(_ x: [[Double]], enabled: Bool) {
        let d = x.first?.count ?? 0
        mean = Array(repeating: 0, count: d)
        scale = Array(repeating: 1, count: d)
        guard enabled, !x.isEmpty else { return }
        for r in x { for j in 0..<d { mean[j] += r[j] } }
        for j in 0..<d { mean[j] /= Double(x.count) }
        var v = Array(repeating: 0.0, count: d)
        for r in x { for j in 0..<d { let e = r[j] - mean[j]; v[j] += e * e } }
        for j in 0..<d {
            let s = (v[j] / Double(x.count)).squareRoot()
            scale[j] = s > 1e-12 ? s : 1
        }
    }

    func apply(_ r: [Double]) -> [Double] {
        var o = r
        for j in 0..<o.count { o[j] = (o[j] - mean[j]) / scale[j] }
        return o
    }
}

/// resolve A x = b com A simétrica positiva (Cholesky; um pouco de diagonal se faltar posto)
internal func _cmlSolveSPD(_ a: [[Double]], _ b: [Double]) -> [Double] {
    let n = b.count
    var jitter = 0.0
    while true {
        var l = Array(repeating: Array(repeating: 0.0, count: n), count: n)
        var ok = true
        outer: for i in 0..<n {
            for j in 0...i {
                var s = a[i][j] + (i == j ? jitter : 0)
                for k in 0..<j { s -= l[i][k] * l[j][k] }
                if i == j {
                    if s <= 1e-14 { ok = false; break outer }
                    l[i][i] = s.squareRoot()
                } else {
                    l[i][j] = s / l[j][j]
                }
            }
        }
        if ok {
            var y = Array(repeating: 0.0, count: n)
            for i in 0..<n {
                var s = b[i]
                for k in 0..<i { s -= l[i][k] * y[k] }
                y[i] = s / l[i][i]
            }
            var x = Array(repeating: 0.0, count: n)
            for i in stride(from: n - 1, through: 0, by: -1) {
                var s = y[i]
                for k in (i + 1)..<n { s -= l[k][i] * x[k] }
                x[i] = s / l[i][i]
            }
            return x
        }
        jitter = jitter == 0 ? 1e-8 : jitter * 10
        if jitter > 1e6 { return Array(repeating: 0, count: n) }
    }
}

internal func _cmlDot(_ a: [Double], _ b: [Double]) -> Double {
    var s = 0.0
    for i in 0..<Swift.min(a.count, b.count) { s += a[i] * b[i] }
    return s
}

internal func _cmlParametersDescription(_ name: String, _ items: [(String, Any)]) -> String {
    name + "\n" + items.map { "  \($0.0): \($0.1)" }.joined(separator: "\n")
}

internal func _cmlModelDescription(_ name: String, target: String, features: [String], training: Any, validation: Any,
                                   parameters: String) -> String {
    """
    \(name)
    Target column: \(target)
    Feature columns: \(features.joined(separator: ", "))

    Training metrics:
    \(training)

    Validation metrics:
    \(validation)

    \(parameters)
    """
}
