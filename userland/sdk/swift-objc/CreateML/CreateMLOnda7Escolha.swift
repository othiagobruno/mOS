// mOS — overlay Swift do CreateML: MLRegressor e MLClassifier, que treinam os modelos tabulares com os parâmetros
// padrão e ficam com o de menor erro na validação (no treino, quando não sobra validação). A mesma semente divide os
// dados para todos os candidatos. O SVM só entra quando o alvo tem duas classes.
// Ficam de fora: `model` (MLModel do CoreML), write(to:) e as variantes com MLDataTable.
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

internal func _cmlScore(_ m: MLRegressorMetrics, _ t: MLRegressorMetrics) -> Double {
    m.isValid ? m.rootMeanSquaredError : (t.isValid ? t.rootMeanSquaredError : .infinity)
}

internal func _cmlScore(_ m: MLClassifierMetrics, _ t: MLClassifierMetrics) -> Double {
    m.isValid ? m.classificationError : (t.isValid ? t.classificationError : .infinity)
}

// MARK: - MLRegressor

@available(macOS 10.14, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
public enum MLRegressor: Sendable {
    case boostedTree(MLBoostedTreeRegressor)
    case decisionTree(MLDecisionTreeRegressor)
    case randomForest(MLRandomForestRegressor)
    case linear(MLLinearRegressor)

    @available(macOS 12.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil) throws {
        var best: MLRegressor? = nil
        var bestScore = Double.infinity
        var firstError: (any Error)? = nil
        let makers: [() throws -> MLRegressor] = [
            { .boostedTree(try MLBoostedTreeRegressor(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .randomForest(try MLRandomForestRegressor(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .decisionTree(try MLDecisionTreeRegressor(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .linear(try MLLinearRegressor(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
        ]
        for make in makers {
            do {
                let m = try make()
                let s = _cmlScore(m.validationMetrics, m.trainingMetrics)
                if best == nil || s < bestScore {
                    best = m
                    bestScore = s
                }
            } catch {
                if firstError == nil { firstError = error }
            }
        }
        guard let b = best else { throw firstError ?? MLCreateError.generic(reason: "No regressor could be trained.") }
        self = b
    }

    @available(macOS 12.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    public func predictions(from data: DataFrame) throws -> AnyColumn {
        switch self {
        case .boostedTree(let m): return try m.predictions(from: data)
        case .decisionTree(let m): return try m.predictions(from: data)
        case .randomForest(let m): return try m.predictions(from: data)
        case .linear(let m): return try m.predictions(from: data)
        }
    }

    @available(macOS 12.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    public func evaluation(on labeledData: DataFrame) -> MLRegressorMetrics {
        switch self {
        case .boostedTree(let m): return m.evaluation(on: labeledData)
        case .decisionTree(let m): return m.evaluation(on: labeledData)
        case .randomForest(let m): return m.evaluation(on: labeledData)
        case .linear(let m): return m.evaluation(on: labeledData)
        }
    }
}

@available(macOS 10.14, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension MLRegressor {
    public var trainingMetrics: MLRegressorMetrics {
        switch self {
        case .boostedTree(let m): return m.trainingMetrics
        case .decisionTree(let m): return m.trainingMetrics
        case .randomForest(let m): return m.trainingMetrics
        case .linear(let m): return m.trainingMetrics
        }
    }

    public var validationMetrics: MLRegressorMetrics {
        switch self {
        case .boostedTree(let m): return m.validationMetrics
        case .decisionTree(let m): return m.validationMetrics
        case .randomForest(let m): return m.validationMetrics
        case .linear(let m): return m.validationMetrics
        }
    }

    public var targetColumn: String {
        switch self {
        case .boostedTree(let m): return m.targetColumn
        case .decisionTree(let m): return m.targetColumn
        case .randomForest(let m): return m.targetColumn
        case .linear(let m): return m.targetColumn
        }
    }

    public var featureColumns: [String] {
        switch self {
        case .boostedTree(let m): return m.featureColumns
        case .decisionTree(let m): return m.featureColumns
        case .randomForest(let m): return m.featureColumns
        case .linear(let m): return m.featureColumns
        }
    }
}

@available(macOS 10.14, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension MLRegressor: CustomStringConvertible {
    public var description: String {
        switch self {
        case .boostedTree(let m): return m.description
        case .decisionTree(let m): return m.description
        case .randomForest(let m): return m.description
        case .linear(let m): return m.description
        }
    }
}

@available(macOS 10.14, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension MLRegressor: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
extension MLRegressor: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}

// MARK: - MLClassifier

@available(macOS 10.14, *)
public enum MLClassifier: Sendable {
    case boostedTree(MLBoostedTreeClassifier)
    case decisionTree(MLDecisionTreeClassifier)
    case randomForest(MLRandomForestClassifier)
    case logisticRegression(MLLogisticRegressionClassifier)
    case supportVector(MLSupportVectorClassifier)

    @available(macOS 12.0, *)
    public init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil) throws {
        var best: MLClassifier? = nil
        var bestScore = Double.infinity
        var firstError: (any Error)? = nil
        let makers: [() throws -> MLClassifier] = [
            { .boostedTree(try MLBoostedTreeClassifier(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .randomForest(try MLRandomForestClassifier(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .decisionTree(try MLDecisionTreeClassifier(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .logisticRegression(try MLLogisticRegressionClassifier(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
            { .supportVector(try MLSupportVectorClassifier(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns)) },
        ]
        for make in makers {
            do {
                let m = try make()
                let s = _cmlScore(m.validationMetrics, m.trainingMetrics)
                if best == nil || s < bestScore {
                    best = m
                    bestScore = s
                }
            } catch {
                if firstError == nil { firstError = error }
            }
        }
        guard let b = best else { throw firstError ?? MLCreateError.generic(reason: "No classifier could be trained.") }
        self = b
    }

    @available(macOS 12.0, *)
    public func predictions(from data: DataFrame) throws -> AnyColumn {
        switch self {
        case .boostedTree(let m): return try m.predictions(from: data)
        case .decisionTree(let m): return try m.predictions(from: data)
        case .randomForest(let m): return try m.predictions(from: data)
        case .logisticRegression(let m): return try m.predictions(from: data)
        case .supportVector(let m): return try m.predictions(from: data)
        }
    }

    @available(macOS 12.0, *)
    public func evaluation(on labeledData: DataFrame) -> MLClassifierMetrics {
        switch self {
        case .boostedTree(let m): return m.evaluation(on: labeledData)
        case .decisionTree(let m): return m.evaluation(on: labeledData)
        case .randomForest(let m): return m.evaluation(on: labeledData)
        case .logisticRegression(let m): return m.evaluation(on: labeledData)
        case .supportVector(let m): return m.evaluation(on: labeledData)
        }
    }
}

@available(macOS 10.14, *)
extension MLClassifier {
    public var trainingMetrics: MLClassifierMetrics {
        switch self {
        case .boostedTree(let m): return m.trainingMetrics
        case .decisionTree(let m): return m.trainingMetrics
        case .randomForest(let m): return m.trainingMetrics
        case .logisticRegression(let m): return m.trainingMetrics
        case .supportVector(let m): return m.trainingMetrics
        }
    }

    public var validationMetrics: MLClassifierMetrics {
        switch self {
        case .boostedTree(let m): return m.validationMetrics
        case .decisionTree(let m): return m.validationMetrics
        case .randomForest(let m): return m.validationMetrics
        case .logisticRegression(let m): return m.validationMetrics
        case .supportVector(let m): return m.validationMetrics
        }
    }

    public var targetColumn: String {
        switch self {
        case .boostedTree(let m): return m.targetColumn
        case .decisionTree(let m): return m.targetColumn
        case .randomForest(let m): return m.targetColumn
        case .logisticRegression(let m): return m.targetColumn
        case .supportVector(let m): return m.targetColumn
        }
    }

    public var featureColumns: [String] {
        switch self {
        case .boostedTree(let m): return m.featureColumns
        case .decisionTree(let m): return m.featureColumns
        case .randomForest(let m): return m.featureColumns
        case .logisticRegression(let m): return m.featureColumns
        case .supportVector(let m): return m.featureColumns
        }
    }
}

@available(macOS 10.14, *)
extension MLClassifier: CustomStringConvertible {
    public var description: String {
        switch self {
        case .boostedTree(let m): return m.description
        case .decisionTree(let m): return m.description
        case .randomForest(let m): return m.description
        case .logisticRegression(let m): return m.description
        case .supportVector(let m): return m.description
        }
    }
}

@available(macOS 10.14, *)
extension MLClassifier: CustomDebugStringConvertible {
    public var debugDescription: String { description }
}

@available(macOS 10.14, *)
extension MLClassifier: CustomPlaygroundDisplayConvertible {
    public var playgroundDescription: Any { description }
}
