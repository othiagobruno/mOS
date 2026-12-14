// mOS — overlay Swift do CreateML: os modelos lineares treinados na CPU sobre um DataFrame.
//   MLLinearRegressor: mínimos quadrados com L2 em forma fechada (Cholesky); com L1 > 0, descida por coordenadas
//     (elastic net), até 10 × maxIterations varreduras ou até a mudança ficar abaixo de convergenceThreshold.
//   MLLogisticRegressionClassifier: regressão logística de Newton (IRLS) com L2, uma contra as outras quando há mais
//     de duas classes; com L1 > 0, limiar suave depois de cada passo de Newton.
//   MLSupportVectorClassifier: SVM linear de duas classes, descida por coordenadas no dual (perda hinge, C = penalty).
// As colunas de texto viram one-hot; featureRescaling padroniza as colunas pela média e pelo desvio do treino.
// Ficam de fora: a propriedade `model` (MLModel do CoreML), write(to:) (.mlmodel), as variantes com MLDataTable e as
// sessões de treino (MLTrainingSession/MLJob/MLCheckpoint).
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - MLLinearRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLLinearRegressor: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLLinearRegressor.ModelParameters
    internal var _training: MLRegressorMetrics
    internal var _validation: MLRegressorMetrics
    internal var _encoder: _CMLEncoder
    internal var _scaler: _CMLScaler
    internal var _weights: [Double]
    internal var _bias: Double

    public var trainingMetrics: MLRegressorMetrics { _training }
    public var validationMetrics: MLRegressorMetrics { _validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLLinearRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let f = try _cmlFeatureNames(trainingData, target: targetColumn, features: featureColumns)
        self.targetColumn = targetColumn
        self.featureColumns = f
        modelParameters = parameters
        _encoder = try _CMLEncoder(trainingData, features: f)
        let p = try _cmlPrepare(trainingData, _encoder, parameters.validation._mode) { try _cmlRegressionTarget($0, targetColumn) }
        let sc = _CMLScaler(p.xTrain, enabled: parameters.featureRescaling)
        _scaler = sc
        let xs = p.xTrain.map { sc.apply($0) }
        (_weights, _bias) = _cmlFitLinear(xs, p.yTrain, parameters)
        _training = MLRegressorMetrics(failure: MLCreateError.generic(reason: "No training data."))
        _validation = MLRegressorMetrics(failure: MLCreateError.generic(reason: "No validation data."))
        _training = MLRegressorMetrics(truth: p.yTrain, predicted: p.xTrain.map { _predict($0) })
        if !p.xValidation.isEmpty {
            _validation = MLRegressorMetrics(truth: p.yValidation, predicted: p.xValidation.map { _predict($0) })
        }
    }

    internal func _predict(_ row: [Double]) -> Double {
        _cmlDot(_weights, _scaler.apply(row)) + _bias
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn {
        let x = try _encoder.encode(data)
        return Column<Double>(name: targetColumn, contents: x.map { _predict($0) }).eraseToAnyColumn()
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLRegressorMetrics {
        do {
            let x = try _encoder.encode(labeledData)
            let y = try _cmlRegressionTarget(labeledData, targetColumn)
            return MLRegressorMetrics(truth: y, predicted: x.map { _predict($0) })
        } catch {
            return MLRegressorMetrics(failure: error)
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        internal var _validation: MLLinearRegressor.ModelParameters.ValidationData

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public var validation: MLLinearRegressor.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var maxIterations: Int
        public var l1Penalty: Double
        public var l2Penalty: Double
        public var stepSize: Double
        public var convergenceThreshold: Double
        public var featureRescaling: Bool

        @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLLinearRegressor.ModelParameters.ValidationData, maxIterations: Int = 10, l1Penalty: Double = 0,
                    l2Penalty: Double = 0.01, stepSize: Double = 1.0, convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
            _validation = validation
            self.maxIterations = maxIterations
            self.l1Penalty = l1Penalty
            self.l2Penalty = l2Penalty
            self.stepSize = stepSize
            self.convergenceThreshold = convergenceThreshold
            self.featureRescaling = featureRescaling
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor.ModelParameters {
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
extension MLLinearRegressor.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor.ModelParameters: CustomStringConvertible {
    public var description: String {
        _cmlParametersDescription("Linear Regressor Parameters", [
            ("Max Iterations", maxIterations), ("L1 Penalty", l1Penalty), ("L2 Penalty", l2Penalty),
            ("Step Size", stepSize), ("Convergence Threshold", convergenceThreshold), ("Feature Rescaling", featureRescaling),
        ])
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor.ModelParameters: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor.ModelParameters: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor: CustomStringConvertible {
    public var description: String {
        _cmlModelDescription("Linear Regressor", target: targetColumn, features: featureColumns, training: _training,
                             validation: _validation, parameters: modelParameters.description)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
internal func _cmlFitLinear(_ x: [[Double]], _ y: [Double], _ p: MLLinearRegressor.ModelParameters) -> ([Double], Double) {
    let n = x.count, d = x.first?.count ?? 0
    guard n > 0 else { return (Array(repeating: 0, count: d), 0) }
    let ym = y.reduce(0, +) / Double(n)
    var xm = Array(repeating: 0.0, count: d)
    for r in x { for j in 0..<d { xm[j] += r[j] } }
    for j in 0..<d { xm[j] /= Double(n) }
    let xc = x.map { r in (0..<d).map { r[$0] - xm[$0] } }
    let yc = y.map { $0 - ym }
    var w = Array(repeating: 0.0, count: d)
    if p.l1Penalty <= 0 {
        var a = Array(repeating: Array(repeating: 0.0, count: d), count: d)
        var b = Array(repeating: 0.0, count: d)
        for (r, t) in zip(xc, yc) {
            for i in 0..<d {
                b[i] += r[i] * t
                for j in 0...i { a[i][j] += r[i] * r[j] }
            }
        }
        for i in 0..<d {
            for j in 0...i {
                a[i][j] /= Double(n)
                a[j][i] = a[i][j]
            }
            b[i] /= Double(n)
            a[i][i] += Swift.max(p.l2Penalty, 0)
        }
        w = _cmlSolveSPD(a, b)
    } else {
        var norm = Array(repeating: 0.0, count: d)
        for r in xc { for j in 0..<d { norm[j] += r[j] * r[j] } }
        for j in 0..<d { norm[j] /= Double(n) }
        var resid = yc
        for _ in 0..<Swift.max(1, p.maxIterations * 10) {
            var change = 0.0, size = 0.0
            for j in 0..<d where norm[j] > 0 {
                var rho = 0.0
                for i in 0..<n { rho += xc[i][j] * (resid[i] + xc[i][j] * w[j]) }
                rho /= Double(n)
                let nw: Double
                if rho > p.l1Penalty { nw = (rho - p.l1Penalty) / (norm[j] + p.l2Penalty) } else if rho < -p.l1Penalty {
                    nw = (rho + p.l1Penalty) / (norm[j] + p.l2Penalty)
                } else { nw = 0 }
                let delta = nw - w[j]
                if delta != 0 {
                    for i in 0..<n { resid[i] -= delta * xc[i][j] }
                    w[j] = nw
                }
                change = Swift.max(change, Swift.abs(delta))
                size = Swift.max(size, Swift.abs(nw))
            }
            if change <= p.convergenceThreshold * Swift.max(size, 1e-12) { break }
        }
    }
    return (w, ym - _cmlDot(w, xm))
}

// MARK: - MLLogisticRegressionClassifier

/// um classificador binário logístico por classe (uma contra as outras); com duas classes, só um
internal struct _CMLLogistic {
    var weights: [[Double]]
    var bias: [Double]

    static func sigmoid(_ z: Double) -> Double { z >= 0 ? 1 / (1 + exp(-z)) : exp(z) / (1 + exp(z)) }

    /// Newton com L2 (o intercepto não é penalizado); L1 por limiar suave depois de cada passo
    static func fitBinary(_ x: [[Double]], _ y: [Double], l1: Double, l2: Double, step: Double, iterations: Int,
                          threshold: Double) -> ([Double], Double) {
        let n = x.count, d = x.first?.count ?? 0
        var w = Array(repeating: 0.0, count: d + 1) // último = intercepto
        guard n > 0 else { return (Array(w[..<d]), 0) }
        for _ in 0..<Swift.max(1, iterations) {
            var g = Array(repeating: 0.0, count: d + 1)
            var h = Array(repeating: Array(repeating: 0.0, count: d + 1), count: d + 1)
            for (r, t) in zip(x, y) {
                var z = w[d]
                for j in 0..<d { z += w[j] * r[j] }
                let p = sigmoid(z)
                let e = p - t, s = Swift.max(p * (1 - p), 1e-10)
                for i in 0...d {
                    let ri = i == d ? 1 : r[i]
                    g[i] += e * ri
                    for j in 0...i { h[i][j] += s * ri * (j == d ? 1 : r[j]) }
                }
            }
            for i in 0...d {
                g[i] /= Double(n)
                for j in 0...i {
                    h[i][j] /= Double(n)
                    h[j][i] = h[i][j]
                }
                if i < d {
                    g[i] += l2 * w[i]
                    h[i][i] += l2
                }
            }
            let delta = _cmlSolveSPD(h, g)
            var change = 0.0
            for i in 0...d {
                var nw = w[i] - step * delta[i]
                if l1 > 0 && i < d {
                    let t = step * l1 / Swift.max(h[i][i], 1e-12)
                    nw = nw > t ? nw - t : (nw < -t ? nw + t : 0)
                }
                change = Swift.max(change, Swift.abs(nw - w[i]))
                w[i] = nw
            }
            let gn = g.reduce(0) { $0 + $1 * $1 }.squareRoot()
            if gn < threshold * 1e-2 || change < 1e-10 { break }
        }
        return (Array(w[..<d]), w[d])
    }

    init(_ x: [[Double]], _ y: [Int], classes: Int, l1: Double, l2: Double, step: Double, iterations: Int, threshold: Double) {
        weights = []
        bias = []
        let models = classes == 2 ? [1] : Array(0..<classes)
        for c in models {
            let t = y.map { $0 == c ? 1.0 : 0.0 }
            let (w, b) = _CMLLogistic.fitBinary(x, t, l1: l1, l2: l2, step: step, iterations: iterations, threshold: threshold)
            weights.append(w)
            bias.append(b)
        }
    }

    func probabilities(_ r: [Double]) -> [Double] {
        if weights.count == 1 {
            let p = _CMLLogistic.sigmoid(_cmlDot(weights[0], r) + bias[0])
            return [1 - p, p]
        }
        let ps = zip(weights, bias).map { _CMLLogistic.sigmoid(_cmlDot($0, r) + $1) }
        let s = ps.reduce(0, +)
        return s > 0 ? ps.map { $0 / s } : ps.map { _ in 1 / Double(ps.count) }
    }
}

internal func _cmlArgmax(_ v: [Double]) -> Int {
    var b = 0
    for i in 1..<Swift.max(v.count, 1) where v[i] > v[b] { b = i }
    return b
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLLogisticRegressionClassifier: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLLogisticRegressionClassifier.ModelParameters
    internal var _training: MLClassifierMetrics
    internal var _validation: MLClassifierMetrics
    internal var _encoder: _CMLEncoder
    internal var _scaler: _CMLScaler
    internal var _labels: _CMLLabels
    internal var _model: _CMLLogistic

    public var trainingMetrics: MLClassifierMetrics { _training }
    public var validationMetrics: MLClassifierMetrics { _validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLLogisticRegressionClassifier.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let f = try _cmlFeatureNames(trainingData, target: targetColumn, features: featureColumns)
        self.targetColumn = targetColumn
        self.featureColumns = f
        modelParameters = parameters
        _encoder = try _CMLEncoder(trainingData, features: f)
        let labels = try _CMLLabels(trainingData[targetColumn])
        _labels = labels
        let p = try _cmlPrepare(trainingData, _encoder, parameters.validation._mode) { try labels.indices($0[targetColumn]) }
        _scaler = _CMLScaler(p.xTrain, enabled: parameters.featureRescaling)
        let sc = _scaler
        _model = _CMLLogistic(p.xTrain.map { sc.apply($0) }, p.yTrain, classes: labels.count, l1: parameters.l1Penalty,
                              l2: parameters.l2Penalty, step: parameters.stepSize, iterations: parameters.maxIterations,
                              threshold: parameters.convergenceThreshold)
        _training = MLClassifierMetrics(failure: MLCreateError.generic(reason: "No training data."))
        _validation = MLClassifierMetrics(failure: MLCreateError.generic(reason: "No validation data."))
        _training = MLClassifierMetrics(truth: p.yTrain, predicted: p.xTrain.map { _predict($0) }, labels: labels)
        if !p.xValidation.isEmpty {
            _validation = MLClassifierMetrics(truth: p.yValidation, predicted: p.xValidation.map { _predict($0) }, labels: labels)
        }
    }

    internal func _predict(_ r: [Double]) -> Int { _cmlArgmax(_model.probabilities(_scaler.apply(r))) }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn {
        let x = try _encoder.encode(data)
        return _labels.column(named: targetColumn, x.map { _predict($0) })
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics {
        do {
            let x = try _encoder.encode(labeledData)
            let y = try _labels.indices(labeledData[targetColumn])
            return MLClassifierMetrics(truth: y, predicted: x.map { _predict($0) }, labels: _labels)
        } catch {
            return MLClassifierMetrics(failure: error)
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier {
    @available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
    public struct ModelParameters {
        public var maxIterations: Int
        internal var _validation: MLLogisticRegressionClassifier.ModelParameters.ValidationData

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public var validation: MLLogisticRegressionClassifier.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var l1Penalty: Double
        public var l2Penalty: Double
        public var stepSize: Double
        public var convergenceThreshold: Double
        public var featureRescaling: Bool

        @available(macOS 10.15, iOS 15.0, tvOS 16.0, *)
        public init(validation: MLLogisticRegressionClassifier.ModelParameters.ValidationData = .split(strategy: .automatic),
                    maxIterations: Int = 10, l1Penalty: Double = 0, l2Penalty: Double = 0.01, stepSize: Double = 1.0,
                    convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
            _validation = validation
            self.maxIterations = maxIterations
            self.l1Penalty = l1Penalty
            self.l2Penalty = l2Penalty
            self.stepSize = stepSize
            self.convergenceThreshold = convergenceThreshold
            self.featureRescaling = featureRescaling
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier.ModelParameters {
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
extension MLLogisticRegressionClassifier.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier.ModelParameters: CustomStringConvertible {
    public var description: String {
        _cmlParametersDescription("Logistic Regression Classifier Parameters", [
            ("Max Iterations", maxIterations), ("L1 Penalty", l1Penalty), ("L2 Penalty", l2Penalty),
            ("Step Size", stepSize), ("Convergence Threshold", convergenceThreshold), ("Feature Rescaling", featureRescaling),
        ])
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier.ModelParameters: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier.ModelParameters: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier: CustomStringConvertible {
    public var description: String {
        _cmlModelDescription("Logistic Regression Classifier", target: targetColumn, features: featureColumns,
                             training: _training, validation: _validation, parameters: modelParameters.description)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}

// MARK: - MLSupportVectorClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
public struct MLSupportVectorClassifier: @unchecked Sendable {
    public var targetColumn: String
    public var featureColumns: [String]
    public let modelParameters: MLSupportVectorClassifier.ModelParameters
    internal var _training: MLClassifierMetrics
    internal var _validation: MLClassifierMetrics
    internal var _encoder: _CMLEncoder
    internal var _scaler: _CMLScaler
    internal var _labels: _CMLLabels
    internal var _weights: [Double]
    internal var _bias: Double

    public var trainingMetrics: MLClassifierMetrics { _training }
    public var validationMetrics: MLClassifierMetrics { _validation }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLSupportVectorClassifier.ModelParameters = ModelParameters(validation: .split(strategy: .automatic))) throws {
        let f = try _cmlFeatureNames(trainingData, target: targetColumn, features: featureColumns)
        self.targetColumn = targetColumn
        self.featureColumns = f
        modelParameters = parameters
        _encoder = try _CMLEncoder(trainingData, features: f)
        let labels = try _CMLLabels(trainingData[targetColumn])
        guard labels.count == 2 else {
            throw MLCreateError.generic(reason: "The support vector classifier needs exactly two classes; the target column has \(labels.count).")
        }
        _labels = labels
        let p = try _cmlPrepare(trainingData, _encoder, parameters.validation._mode) { try labels.indices($0[targetColumn]) }
        _scaler = _CMLScaler(p.xTrain, enabled: parameters.featureRescaling)
        let sc = _scaler
        (_weights, _bias) = _cmlFitSVM(p.xTrain.map { sc.apply($0) }, p.yTrain.map { $0 == 1 ? 1 : -1 }, parameters)
        _training = MLClassifierMetrics(failure: MLCreateError.generic(reason: "No training data."))
        _validation = MLClassifierMetrics(failure: MLCreateError.generic(reason: "No validation data."))
        _training = MLClassifierMetrics(truth: p.yTrain, predicted: p.xTrain.map { _predict($0) }, labels: labels)
        if !p.xValidation.isEmpty {
            _validation = MLClassifierMetrics(truth: p.yValidation, predicted: p.xValidation.map { _predict($0) }, labels: labels)
        }
    }

    internal func _predict(_ r: [Double]) -> Int { _cmlDot(_weights, _scaler.apply(r)) + _bias >= 0 ? 1 : 0 }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn {
        let x = try _encoder.encode(data)
        return _labels.column(named: targetColumn, x.map { _predict($0) })
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics {
        do {
            let x = try _encoder.encode(labeledData)
            let y = try _labels.indices(labeledData[targetColumn])
            return MLClassifierMetrics(truth: y, predicted: x.map { _predict($0) }, labels: _labels)
        } catch {
            return MLClassifierMetrics(failure: error)
        }
    }
}

/// SVM linear pelo dual (perda hinge): 0 ≤ αᵢ ≤ C, viés como uma coluna constante
@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
internal func _cmlFitSVM(_ x: [[Double]], _ y: [Double], _ p: MLSupportVectorClassifier.ModelParameters) -> ([Double], Double) {
    let n = x.count, d = x.first?.count ?? 0
    var w = Array(repeating: 0.0, count: d + 1)
    var alpha = Array(repeating: 0.0, count: n)
    let c = Swift.max(p.penalty, 1e-12)
    let q = x.map { r in r.reduce(1) { $0 + $1 * $1 } }
    var order = Array(0..<n)
    var g = _CMLRandom(seed: 42)
    for _ in 0..<Swift.max(1, p.maxIterations) {
        order.shuffle(using: &g)
        var maxPG = -Double.infinity, minPG = Double.infinity
        for i in order {
            let r = x[i]
            var dot = w[d]
            for j in 0..<d { dot += w[j] * r[j] }
            let grad = y[i] * dot - 1
            var pg = grad
            if alpha[i] == 0 { pg = Swift.min(grad, 0) } else if alpha[i] == c { pg = Swift.max(grad, 0) }
            maxPG = Swift.max(maxPG, pg)
            minPG = Swift.min(minPG, pg)
            if pg != 0 {
                let old = alpha[i]
                alpha[i] = Swift.min(Swift.max(old - grad / q[i], 0), c)
                let delta = (alpha[i] - old) * y[i]
                for j in 0..<d { w[j] += delta * r[j] }
                w[d] += delta
            }
        }
        if maxPG - minPG < p.convergenceThreshold { break }
    }
    return (Array(w[..<d]), w[d])
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier {
    public struct ModelParameters {
        public var maxIterations: Int
        internal var _validation: MLSupportVectorClassifier.ModelParameters.ValidationData

        public var validation: MLSupportVectorClassifier.ModelParameters.ValidationData {
            get { _validation }
            set { _validation = newValue }
        }

        public var penalty: Double
        public var convergenceThreshold: Double
        public var featureRescaling: Bool

        public init(validation: MLSupportVectorClassifier.ModelParameters.ValidationData = .split(strategy: .automatic),
                    maxIterations: Int = 11, penalty: Double = 1.0, convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
            _validation = validation
            self.maxIterations = maxIterations
            self.penalty = penalty
            self.convergenceThreshold = convergenceThreshold
            self.featureRescaling = featureRescaling
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier.ModelParameters {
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
extension MLSupportVectorClassifier.ModelParameters: Sendable {}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier.ModelParameters: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlParametersDescription("Support Vector Classifier Parameters", [
            ("Max Iterations", maxIterations), ("Penalty", penalty), ("Convergence Threshold", convergenceThreshold),
            ("Feature Rescaling", featureRescaling),
        ])
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier: CustomStringConvertible, CustomDebugStringConvertible, CustomPlaygroundDisplayConvertible {
    public var description: String {
        _cmlModelDescription("Support Vector Classifier", target: targetColumn, features: featureColumns,
                             training: _training, validation: _validation, parameters: modelParameters.description)
    }

    public var debugDescription: String { description }
    public var playgroundDescription: Any { description }
}
