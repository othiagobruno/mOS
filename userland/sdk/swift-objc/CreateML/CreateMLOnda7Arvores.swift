// mOS — overlay Swift do CreateML: os modelos de árvore treinados na CPU sobre um DataFrame.
// Um só construtor de árvores binárias (CART, divisão no ponto médio entre valores vizinhos, profundidade máxima
// maxDepth, peso mínimo de filho minChildWeight, ganho mínimo minLossReduction) com dois critérios:
//   gradiente/hessiana (estilo de reforço de gradiente; regressão e reforço), folha = −G/(H+λ);
//   Gini (classificação por árvore e por floresta), folha = distribuição das classes.
// MLDecisionTree*: uma árvore. MLRandomForest*: maxIterations árvores, cada uma com rowSubsample das linhas e
// columnSubsample das colunas, média das saídas. MLBoostedTree*: reforço de gradiente com λ = 1, passo stepSize,
// perda quadrática (regressão), logística (2 classes) ou softmax (mais classes), parada antecipada por
// earlyStoppingRounds quando há validação.
// Ficam de fora: a propriedade `model` (MLModel do CoreML), write(to:) (.mlmodel), as variantes com MLDataTable e as
// sessões de treino (MLTrainingSession/MLJob/MLCheckpoint).
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - motor das árvores

internal struct _CMLNode {
    var feature: Int // -1 = folha
    var threshold: Double
    var left: Int
    var right: Int
    var value: [Double]
}

internal struct _CMLTree {
    var nodes: [_CMLNode]

    func eval(_ r: [Double]) -> [Double] {
        var i = 0
        while nodes[i].feature >= 0 {
            let n = nodes[i]
            i = r[n.feature] < n.threshold ? n.left : n.right
        }
        return nodes[i].value
    }
}

internal enum _CMLCriterion {
    case gradient(lambda: Double) // estatística da linha: [g, h]
    case gini(classes: Int) // estatística da linha: one-hot da classe

    func score(_ s: [Double]) -> Double {
        switch self {
        case .gradient(let l): return s[0] * s[0] / Swift.max(s[1] + l, 1e-12)
        case .gini:
            let n = s.reduce(0, +)
            guard n > 0 else { return 0 }
            return s.reduce(0) { $0 + $1 * $1 } / n
        }
    }

    func weight(_ s: [Double]) -> Double {
        switch self {
        case .gradient: return s[1]
        case .gini: return s.reduce(0, +)
        }
    }

    func leaf(_ s: [Double]) -> [Double] {
        switch self {
        case .gradient(let l): return [-s[0] / Swift.max(s[1] + l, 1e-12)]
        case .gini:
            let n = s.reduce(0, +)
            return n > 0 ? s.map { $0 / n } : s
        }
    }

    /// ganho de dividir P em L e R
    func gain(_ l: [Double], _ r: [Double], _ p: [Double]) -> Double {
        switch self {
        case .gradient: return 0.5 * (score(l) + score(r) - score(p))
        case .gini: return score(l) + score(r) - score(p)
        }
    }
}

internal struct _CMLTreeParams {
    var maxDepth: Int
    var iterations: Int
    var minLoss: Double
    var minChild: Double
    var seed: Int
    var step: Double
    var earlyStop: Int?
    var rowSubsample: Double
    var columnSubsample: Double
}

internal func _cmlAdd(_ a: inout [Double], _ b: [Double]) {
    for i in 0..<a.count { a[i] += b[i] }
}

internal func _cmlBuildTree(_ x: [[Double]], _ stats: [[Double]], rows: [Int], features: [Int], _ c: _CMLCriterion,
                            _ p: _CMLTreeParams) -> _CMLTree {
    var nodes: [_CMLNode] = []
    let width = stats.first?.count ?? 1

    func total(_ rs: [Int]) -> [Double] {
        var s = Array(repeating: 0.0, count: width)
        for i in rs { _cmlAdd(&s, stats[i]) }
        return s
    }

    func grow(_ rs: [Int], _ depth: Int) -> Int {
        let tot = total(rs)
        let me = nodes.count
        nodes.append(_CMLNode(feature: -1, threshold: 0, left: -1, right: -1, value: c.leaf(tot)))
        guard depth < p.maxDepth, rs.count >= 2 else { return me }
        var bestGain = p.minLoss, bestF = -1, bestT = 0.0
        for f in features {
            let sorted = rs.sorted { x[$0][f] < x[$1][f] }
            var left = Array(repeating: 0.0, count: width)
            for k in 0..<(sorted.count - 1) {
                _cmlAdd(&left, stats[sorted[k]])
                let a = x[sorted[k]][f], b = x[sorted[k + 1]][f]
                if a == b { continue }
                var right = tot
                for i in 0..<width { right[i] -= left[i] }
                if c.weight(left) < p.minChild || c.weight(right) < p.minChild { continue }
                let g = c.gain(left, right, tot)
                if g > bestGain {
                    bestGain = g
                    bestF = f
                    bestT = (a + b) / 2
                }
            }
        }
        guard bestF >= 0 else { return me }
        let l = rs.filter { x[$0][bestF] < bestT }, r = rs.filter { x[$0][bestF] >= bestT }
        let li = grow(l, depth + 1)
        let ri = grow(r, depth + 1)
        nodes[me].feature = bestF
        nodes[me].threshold = bestT
        nodes[me].left = li
        nodes[me].right = ri
        return me
    }

    _ = grow(rows, 0)
    return _CMLTree(nodes: nodes)
}

internal func _cmlSample(_ n: Int, _ fraction: Double, _ g: inout _CMLRandom) -> [Int] {
    if fraction >= 1 { return Array(0..<n) }
    var idx = Array(0..<n)
    idx.shuffle(using: &g)
    return Array(idx[..<Swift.max(1, Swift.min(n, Int((Double(n) * fraction).rounded())))]).sorted()
}

/// regressão por árvores: uma árvore, floresta (média) ou reforço (base + passo × soma)
internal struct _CMLTreeRegressor {
    var base: Double
    var trees: [_CMLTree]
    var step: Double
    var average: Bool

    func predict(_ r: [Double]) -> Double {
        if average { return trees.isEmpty ? base : trees.reduce(0) { $0 + $1.eval(r)[0] } / Double(trees.count) }
        return trees.reduce(base) { $0 + step * $1.eval(r)[0] }
    }

    enum Kind { case single, forest, boosted }

    init(_ x: [[Double]], _ y: [Double], kind: Kind, _ p: _CMLTreeParams, validation: ([[Double]], [Double])) {
        let n = x.count, d = x.first?.count ?? 0
        var g = _CMLRandom(seed: p.seed)
        let mean = n == 0 ? 0 : y.reduce(0, +) / Double(n)
        switch kind {
        case .single:
            base = mean
            step = 1
            average = false
            let stats = y.map { [mean - $0, 1.0] }
            trees = [_cmlBuildTree(x, stats, rows: Array(0..<n), features: Array(0..<d), .gradient(lambda: 0), p)]
        case .forest:
            base = mean
            step = 1
            average = true
            trees = []
            let stats = y.map { [-$0, 1.0] }
            for _ in 0..<Swift.max(1, p.iterations) {
                let rows = _cmlSample(n, p.rowSubsample, &g)
                let cols = _cmlSample(d, p.columnSubsample, &g)
                trees.append(_cmlBuildTree(x, stats, rows: rows, features: cols, .gradient(lambda: 0), p))
            }
        case .boosted:
            base = mean
            step = p.step
            average = false
            trees = []
            var pred = Array(repeating: mean, count: n)
            var vpred = Array(repeating: mean, count: validation.0.count)
            var best = Double.infinity, bestCount = 0, since = 0
            for _ in 0..<Swift.max(1, p.iterations) {
                let stats = (0..<n).map { [pred[$0] - y[$0], 1.0] }
                let rows = _cmlSample(n, p.rowSubsample, &g)
                let cols = _cmlSample(d, p.columnSubsample, &g)
                let t = _cmlBuildTree(x, stats, rows: rows, features: cols, .gradient(lambda: 1), p)
                trees.append(t)
                for i in 0..<n { pred[i] += step * t.eval(x[i])[0] }
                if let es = p.earlyStop, !validation.0.isEmpty {
                    var loss = 0.0
                    for i in 0..<vpred.count {
                        vpred[i] += step * t.eval(validation.0[i])[0]
                        loss += (vpred[i] - validation.1[i]) * (vpred[i] - validation.1[i])
                    }
                    if loss < best {
                        best = loss
                        bestCount = trees.count
                        since = 0
                    } else {
                        since += 1
                        if since >= es { break }
                    }
                }
            }
            if p.earlyStop != nil && !validation.0.isEmpty && bestCount > 0 { trees = Array(trees[..<bestCount]) }
        }
    }
}

/// classificação por árvores: Gini (uma árvore ou floresta) ou reforço logístico/softmax
internal struct _CMLTreeClassifier {
    var classes: Int
    var vote: [_CMLTree]
    var base: [Double]
    var rounds: [[_CMLTree]]
    var step: Double

    enum Kind { case single, forest, boosted }

    static func softmax(_ z: [Double]) -> [Double] {
        let m = z.max() ?? 0
        let e = z.map { exp($0 - m) }
        let s = e.reduce(0, +)
        return e.map { $0 / s }
    }

    func probabilities(_ r: [Double]) -> [Double] {
        if !vote.isEmpty {
            var s = Array(repeating: 0.0, count: classes)
            for t in vote { _cmlAdd(&s, t.eval(r)) }
            return s.map { $0 / Double(vote.count) }
        }
        var z = base
        for round in rounds {
            for (k, t) in round.enumerated() { z[k] += step * t.eval(r)[0] }
        }
        if classes == 2 {
            let p = _CMLLogistic.sigmoid(z[0])
            return [1 - p, p]
        }
        return _CMLTreeClassifier.softmax(z)
    }

    init(_ x: [[Double]], _ y: [Int], classes k: Int, kind: Kind, _ p: _CMLTreeParams, validation: ([[Double]], [Int])) {
        classes = k
        vote = []
        base = []
        rounds = []
        step = 1
        let n = x.count, d = x.first?.count ?? 0
        var g = _CMLRandom(seed: p.seed)
        switch kind {
        case .single, .forest:
            let stats = y.map { c in (0..<k).map { $0 == c ? 1.0 : 0.0 } }
            let count = kind == .single ? 1 : Swift.max(1, p.iterations)
            for _ in 0..<count {
                let rows = kind == .single ? Array(0..<n) : _cmlSample(n, p.rowSubsample, &g)
                let cols = kind == .single ? Array(0..<d) : _cmlSample(d, p.columnSubsample, &g)
                vote.append(_cmlBuildTree(x, stats, rows: rows, features: cols, .gini(classes: k), p))
            }
        case .boosted:
            step = p.step
            let outputs = k == 2 ? 1 : k
            var prior = Array(repeating: 0.0, count: k)
            for c in y { prior[c] += 1 }
            if k == 2 {
                let q = Swift.min(Swift.max(prior[1] / Double(Swift.max(n, 1)), 1e-6), 1 - 1e-6)
                base = [log(q / (1 - q))]
            } else {
                base = prior.map { log(Swift.max($0, 1) / Double(Swift.max(n, 1))) }
            }
            var z = Array(repeating: base, count: n)
            var vz = Array(repeating: base, count: validation.0.count)
            var best = Double.infinity, bestCount = 0, since = 0
            for _ in 0..<Swift.max(1, p.iterations) {
                let rows = _cmlSample(n, p.rowSubsample, &g)
                let cols = _cmlSample(d, p.columnSubsample, &g)
                var round: [_CMLTree] = []
                let probs: [[Double]] = z.map { outputs == 1 ? [_CMLLogistic.sigmoid($0[0])] : _CMLTreeClassifier.softmax($0) }
                for o in 0..<outputs {
                    let target = outputs == 1 ? 1 : o
                    let stats = (0..<n).map { i -> [Double] in
                        let q = probs[i][o]
                        return [q - (y[i] == target ? 1 : 0), Swift.max(q * (1 - q), 1e-6)]
                    }
                    round.append(_cmlBuildTree(x, stats, rows: rows, features: cols, .gradient(lambda: 1), p))
                }
                rounds.append(round)
                for i in 0..<n { for o in 0..<outputs { z[i][o] += step * round[o].eval(x[i])[0] } }
                if let es = p.earlyStop, !validation.0.isEmpty {
                    var loss = 0.0
                    for i in 0..<vz.count {
                        for o in 0..<outputs { vz[i][o] += step * round[o].eval(validation.0[i])[0] }
                        let pr: [Double] = outputs == 1 ? {
                            let q = _CMLLogistic.sigmoid(vz[i][0])
                            return [1 - q, q]
                        }() : _CMLTreeClassifier.softmax(vz[i])
                        loss -= log(Swift.max(pr[validation.1[i]], 1e-15))
                    }
                    if loss < best {
                        best = loss
                        bestCount = rounds.count
                        since = 0
                    } else {
                        since += 1
                        if since >= es { break }
                    }
                }
            }
            if p.earlyStop != nil && !validation.0.isEmpty && bestCount > 0 { rounds = Array(rounds[..<bestCount]) }
        }
    }
}

/// treino comum dos regressores de árvore
internal struct _CMLTreeRegressionFit {
    var features: [String]
    var encoder: _CMLEncoder
    var model: _CMLTreeRegressor
    var training: MLRegressorMetrics
    var validation: MLRegressorMetrics

    init(_ df: DataFrame, target: String, features f: [String]?, kind: _CMLTreeRegressor.Kind, _ p: _CMLTreeParams,
         _ v: _CMLValidation) throws {
        features = try _cmlFeatureNames(df, target: target, features: f)
        encoder = try _CMLEncoder(df, features: features)
        let d = try _cmlPrepare(df, encoder, v) { try _cmlRegressionTarget($0, target) }
        let m = _CMLTreeRegressor(d.xTrain, d.yTrain, kind: kind, p, validation: (d.xValidation, d.yValidation))
        model = m
        training = MLRegressorMetrics(truth: d.yTrain, predicted: d.xTrain.map { m.predict($0) })
        validation = d.xValidation.isEmpty ? MLRegressorMetrics(failure: MLCreateError.generic(reason: "No validation data."))
            : MLRegressorMetrics(truth: d.yValidation, predicted: d.xValidation.map { m.predict($0) })
    }

    func predictions(_ df: DataFrame, _ target: String) throws -> AnyColumn {
        let x = try encoder.encode(df)
        return Column<Double>(name: target, contents: x.map { model.predict($0) }).eraseToAnyColumn()
    }

    func evaluation(_ df: DataFrame, _ target: String) -> MLRegressorMetrics {
        do {
            let x = try encoder.encode(df)
            let y = try _cmlRegressionTarget(df, target)
            return MLRegressorMetrics(truth: y, predicted: x.map { model.predict($0) })
        } catch {
            return MLRegressorMetrics(failure: error)
        }
    }
}

/// treino comum dos classificadores de árvore
internal struct _CMLTreeClassificationFit {
    var features: [String]
    var encoder: _CMLEncoder
    var labels: _CMLLabels
    var model: _CMLTreeClassifier
    var training: MLClassifierMetrics
    var validation: MLClassifierMetrics

    init(_ df: DataFrame, target: String, features f: [String]?, kind: _CMLTreeClassifier.Kind, _ p: _CMLTreeParams,
         _ v: _CMLValidation) throws {
        features = try _cmlFeatureNames(df, target: target, features: f)
        encoder = try _CMLEncoder(df, features: features)
        let lb = try _CMLLabels(df[target])
        labels = lb
        let d = try _cmlPrepare(df, encoder, v) { try lb.indices($0[target]) }
        let m = _CMLTreeClassifier(d.xTrain, d.yTrain, classes: lb.count, kind: kind, p, validation: (d.xValidation, d.yValidation))
        model = m
        training = MLClassifierMetrics(truth: d.yTrain, predicted: d.xTrain.map { _cmlArgmax(m.probabilities($0)) }, labels: lb)
        validation = d.xValidation.isEmpty ? MLClassifierMetrics(failure: MLCreateError.generic(reason: "No validation data."))
            : MLClassifierMetrics(truth: d.yValidation, predicted: d.xValidation.map { _cmlArgmax(m.probabilities($0)) }, labels: lb)
    }

    func predictions(_ df: DataFrame, _ target: String) throws -> AnyColumn {
        let x = try encoder.encode(df)
        return labels.column(named: target, x.map { _cmlArgmax(model.probabilities($0)) })
    }

    func evaluation(_ df: DataFrame, _ target: String) -> MLClassifierMetrics {
        do {
            let x = try encoder.encode(df)
            let y = try labels.indices(df[target])
            return MLClassifierMetrics(truth: y, predicted: x.map { _cmlArgmax(model.probabilities($0)) }, labels: labels)
        } catch {
            return MLClassifierMetrics(failure: error)
        }
    }
}

// MARK: - MLDecisionTreeRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLDecisionTreeRegressor: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLDecisionTreeRegressor.ModelParameters
    internal var _fit: _CMLTreeRegressionFit

    public var trainingMetrics: MLRegressorMetrics { _fit.training }
    public var validationMetrics: MLRegressorMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLDecisionTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: 1, minLoss: parameters.minLossReduction,
                               minChild: parameters.minChildWeight, seed: parameters.randomSeed, step: 1, earlyStop: nil,
                               rowSubsample: 1, columnSubsample: 1)
        _fit = try _CMLTreeRegressionFit(trainingData, target: targetColumn, features: featureColumns, kind: .single, p,
                                         parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLRegressorMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLDecisionTreeRegressor.ModelParameters.ValidationData

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public var validation: MLDecisionTreeRegressor.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxDepth: Int
        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLDecisionTreeRegressor.ModelParameters.ValidationData, maxDepth: Int = 6,
                    minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42) {
            _validation = validation
            self.maxDepth = maxDepth
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor.ModelParameters {
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLDecisionTreeRegressor.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Decision Tree Regressor Parameters", [
            ("Max Depth", maxDepth), ("Min Loss Reduction", minLossReduction), ("Min Child Weight", minChildWeight),
            ("Random Seed", randomSeed),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Decision Tree Regressor", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLRandomForestRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLRandomForestRegressor: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLRandomForestRegressor.ModelParameters
    internal var _fit: _CMLTreeRegressionFit

    public var trainingMetrics: MLRegressorMetrics { _fit.training }
    public var validationMetrics: MLRegressorMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLRandomForestRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: parameters.maxIterations,
                               minLoss: parameters.minLossReduction, minChild: parameters.minChildWeight,
                               seed: parameters.randomSeed, step: 1, earlyStop: nil, rowSubsample: parameters.rowSubsample,
                               columnSubsample: parameters.columnSubsample)
        _fit = try _CMLTreeRegressionFit(trainingData, target: targetColumn, features: featureColumns, kind: .forest, p,
                                         parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLRegressorMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLRandomForestRegressor.ModelParameters.ValidationData

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public var validation: MLRandomForestRegressor.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxDepth: Int
        public var maxIterations: Int
        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int
        public var rowSubsample: Double
        public var columnSubsample: Double

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLRandomForestRegressor.ModelParameters.ValidationData, maxDepth: Int = 6, maxIterations: Int = 10,
                    minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, rowSubsample: Double = 0.8,
                    columnSubsample: Double = 0.8) {
            _validation = validation
            self.maxDepth = maxDepth
            self.maxIterations = maxIterations
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
            self.rowSubsample = rowSubsample
            self.columnSubsample = columnSubsample
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor.ModelParameters {
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLRandomForestRegressor.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Random Forest Regressor Parameters", [
            ("Max Depth", maxDepth), ("Max Iterations", maxIterations), ("Min Loss Reduction", minLossReduction),
            ("Min Child Weight", minChildWeight), ("Random Seed", randomSeed), ("Row Subsample", rowSubsample),
            ("Column Subsample", columnSubsample),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Random Forest Regressor", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLBoostedTreeRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLBoostedTreeRegressor: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLBoostedTreeRegressor.ModelParameters
    internal var _fit: _CMLTreeRegressionFit

    public var trainingMetrics: MLRegressorMetrics { _fit.training }
    public var validationMetrics: MLRegressorMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLBoostedTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: parameters.maxIterations,
                               minLoss: parameters.minLossReduction, minChild: parameters.minChildWeight,
                               seed: parameters.randomSeed, step: parameters.stepSize, earlyStop: parameters.earlyStoppingRounds,
                               rowSubsample: parameters.rowSubsample, columnSubsample: parameters.columnSubsample)
        _fit = try _CMLTreeRegressionFit(trainingData, target: targetColumn, features: featureColumns, kind: .boosted, p,
                                         parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLRegressorMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLBoostedTreeRegressor.ModelParameters.ValidationData

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public var validation: MLBoostedTreeRegressor.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxDepth: Int
        public var maxIterations: Int
        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int
        public var stepSize: Double
        public var earlyStoppingRounds: Int?
        public var rowSubsample: Double
        public var columnSubsample: Double

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLBoostedTreeRegressor.ModelParameters.ValidationData, maxDepth: Int = 6, maxIterations: Int = 10,
                    minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, stepSize: Double = 0.3,
                    earlyStoppingRounds: Int? = nil, rowSubsample: Double = 1.0, columnSubsample: Double = 1.0) {
            _validation = validation
            self.maxDepth = maxDepth
            self.maxIterations = maxIterations
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
            self.stepSize = stepSize
            self.earlyStoppingRounds = earlyStoppingRounds
            self.rowSubsample = rowSubsample
            self.columnSubsample = columnSubsample
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor.ModelParameters {
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 13.0, iOS 16.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLBoostedTreeRegressor.ModelParameters.ValidationData: Sendable {}

@available(*, unavailable)
extension MLBoostedTreeRegressor.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Boosted Tree Regressor Parameters", [
            ("Max Depth", maxDepth), ("Max Iterations", maxIterations), ("Min Loss Reduction", minLossReduction),
            ("Min Child Weight", minChildWeight), ("Random Seed", randomSeed), ("Step Size", stepSize),
            ("Early Stopping Rounds", earlyStoppingRounds.map { "\($0)" } ?? "none"), ("Row Subsample", rowSubsample),
            ("Column Subsample", columnSubsample),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Boosted Tree Regressor", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLDecisionTreeClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLDecisionTreeClassifier: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLDecisionTreeClassifier.ModelParameters
    internal var _fit: _CMLTreeClassificationFit

    public var trainingMetrics: MLClassifierMetrics { _fit.training }
    public var validationMetrics: MLClassifierMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLDecisionTreeClassifier.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: 1, minLoss: parameters.minLossReduction,
                               minChild: parameters.minChildWeight, seed: parameters.randomSeed, step: 1, earlyStop: nil,
                               rowSubsample: 1, columnSubsample: 1)
        _fit = try _CMLTreeClassificationFit(trainingData, target: targetColumn, features: featureColumns, kind: .single, p,
                                             parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        public var maxDepth: Int
        internal var _validation: MLDecisionTreeClassifier.ModelParameters.ValidationData

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public var validation: MLDecisionTreeClassifier.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLDecisionTreeClassifier.ModelParameters.ValidationData = .split(strategy: .automatic),
                    maxDepth: Int = 6, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42) {
            _validation = validation
            self.maxDepth = maxDepth
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier.ModelParameters {
    @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLDecisionTreeClassifier.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Decision Tree Classifier Parameters", [
            ("Max Depth", maxDepth), ("Min Loss Reduction", minLossReduction), ("Min Child Weight", minChildWeight),
            ("Random Seed", randomSeed),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Decision Tree Classifier", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLRandomForestClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLRandomForestClassifier: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLRandomForestClassifier.ModelParameters
    internal var _fit: _CMLTreeClassificationFit

    public var trainingMetrics: MLClassifierMetrics { _fit.training }
    public var validationMetrics: MLClassifierMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLRandomForestClassifier.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: parameters.maxIterations,
                               minLoss: parameters.minLossReduction, minChild: parameters.minChildWeight,
                               seed: parameters.randomSeed, step: 1, earlyStop: nil, rowSubsample: parameters.rowSubsample,
                               columnSubsample: parameters.columnSubsample)
        _fit = try _CMLTreeClassificationFit(trainingData, target: targetColumn, features: featureColumns, kind: .forest, p,
                                             parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLRandomForestClassifier.ModelParameters.ValidationData

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public var validation: MLRandomForestClassifier.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxDepth: Int
        public var maxIterations: Int
        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int
        public var rowSubsample: Double
        public var columnSubsample: Double

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLRandomForestClassifier.ModelParameters.ValidationData = .split(strategy: .automatic),
                    maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1,
                    randomSeed: Int = 42, rowSubsample: Double = 0.8, columnSubsample: Double = 0.8) {
            _validation = validation
            self.maxDepth = maxDepth
            self.maxIterations = maxIterations
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
            self.rowSubsample = rowSubsample
            self.columnSubsample = columnSubsample
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier.ModelParameters {
    @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLRandomForestClassifier.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Random Forest Classifier Parameters", [
            ("Max Depth", maxDepth), ("Max Iterations", maxIterations), ("Min Loss Reduction", minLossReduction),
            ("Min Child Weight", minChildWeight), ("Random Seed", randomSeed), ("Row Subsample", rowSubsample),
            ("Column Subsample", columnSubsample),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Random Forest Classifier", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

// MARK: - MLBoostedTreeClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLBoostedTreeClassifier: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLBoostedTreeClassifier.ModelParameters
    internal var _fit: _CMLTreeClassificationFit

    public var trainingMetrics: MLClassifierMetrics { _fit.training }
    public var validationMetrics: MLClassifierMetrics { _fit.validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLBoostedTreeClassifier.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let p = _CMLTreeParams(maxDepth: parameters.maxDepth, iterations: parameters.maxIterations,
                               minLoss: parameters.minLossReduction, minChild: parameters.minChildWeight,
                               seed: parameters.randomSeed, step: parameters.stepSize, earlyStop: parameters.earlyStoppingRounds,
                               rowSubsample: parameters.rowSubsample, columnSubsample: parameters.columnSubsample)
        _fit = try _CMLTreeClassificationFit(trainingData, target: targetColumn, features: featureColumns, kind: .boosted, p,
                                             parameters.validation._mode)
        self.targetColumn = targetColumn
        self.featureColumns = _fit.features
        modelParameters = parameters
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn { try _fit.predictions(data, targetColumn) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics { _fit.evaluation(labeledData, targetColumn) }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLBoostedTreeClassifier.ModelParameters.ValidationData

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public var validation: MLBoostedTreeClassifier.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxDepth: Int
        public var maxIterations: Int
        public var minLossReduction: Double
        public var minChildWeight: Double
        public var randomSeed: Int
        public var stepSize: Double
        public var earlyStoppingRounds: Int?
        public var rowSubsample: Double
        public var columnSubsample: Double

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLBoostedTreeClassifier.ModelParameters.ValidationData = .split(strategy: .automatic),
                    maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1,
                    randomSeed: Int = 42, stepSize: Double = 0.3, earlyStoppingRounds: Int? = nil, rowSubsample: Double = 1.0,
                    columnSubsample: Double = 1.0) {
            _validation = validation
            self.maxDepth = maxDepth
            self.maxIterations = maxIterations
            self.minLossReduction = minLossReduction
            self.minChildWeight = minChildWeight
            self.randomSeed = randomSeed
            self.stepSize = stepSize
            self.earlyStoppingRounds = earlyStoppingRounds
            self.rowSubsample = rowSubsample
            self.columnSubsample = columnSubsample
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier.ModelParameters {
    @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
    public enum ValidationData {
        case split(strategy: MLSplitStrategy)
        @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
        case dataFrame(DataFrame)
        @available(macOS, introduced: 11.0, deprecated: 14.0)
        @available(iOS, introduced: 15.0, deprecated: 17.0)
        @available(tvOS, introduced: 16.0, deprecated: 17.0)
        case table(MLDataTable)
        case none

        internal var _mode: _CMLValidation {
            switch self {
            case .split(let s): return .split(s)
            case .dataFrame(let d): return .frame(d)
            case .table(let t): return .frame(t._dataFrame)
            case .none: return .none
            }
        }
    }
}

@available(*, unavailable)
extension MLBoostedTreeClassifier.ModelParameters.ValidationData: Sendable {}

@available(*, unavailable)
extension MLBoostedTreeClassifier.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Boosted Tree Classifier Parameters", [
            ("Max Depth", maxDepth), ("Max Iterations", maxIterations), ("Min Loss Reduction", minLossReduction),
            ("Min Child Weight", minChildWeight), ("Random Seed", randomSeed), ("Step Size", stepSize),
            ("Early Stopping Rounds", earlyStoppingRounds.map { "\($0)" } ?? "none"), ("Row Subsample", rowSubsample),
            ("Column Subsample", columnSubsample),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Boosted Tree Classifier", target: targetColumn, features: featureColumns,
                             training: _fit.training, validation: _fit.validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}
