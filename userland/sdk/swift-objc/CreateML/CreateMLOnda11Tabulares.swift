// mOS — overlay Swift do CreateML (onda 11): o que faltava aos modelos tabulares. As variantes com MLDataTable
// (init, predictions, evaluation, ModelParameters.validationData e init(validationData:...)), a propriedade `model`
// (um MLModel do CoreML que prevê com o modelo treinado: entradas pelos nomes das colunas de atributos, saída na
// coluna alvo), as sessões de treino (makeTrainingSession, restoreTrainingSession, resume, train, init(checkpoint:)),
// as métricas sobre MLDataTable e as variantes com MLDataTable do MLRegressor e do MLClassifier.
// Fica de fora write(to:metadata:): gravar o .mlmodel pede o codificador protobuf da especificação do CoreML para cada
// família (GLM, conjunto de árvores) e o pipeline do one-hot e do reescalonamento; o mOS não tem esse codificador.
// Assinaturas do CreateML.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData
import CoreML

// MARK: - apoio

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDataTable {
    /// o DataFrame da tabela; uma tabela inválida lança o erro dela
    internal func _checkedFrame() throws -> DataFrame {
        if let e = _error { throw e }
        return _dataFrame
    }
}

internal func _cmlCoreMLError(_ message: String) -> NSError {
    // MLModelErrorGeneric
    NSError(domain: "com.apple.CoreML", code: 0, userInfo: [NSLocalizedDescriptionKey: message])
}

/// o MLModel de um modelo tabular do CreateML: as entradas são as colunas de atributos (Int64, Double ou String) e a
/// saída é a coluna alvo
@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
internal final class _CMLTabularModel: MLModel {
    let _state: Any
    let _target: String
    let _features: [String]
    let _predict: (DataFrame) throws -> AnyColumn

    init<M>(_ state: M, target: String, features: [String], predict: @escaping (DataFrame) throws -> AnyColumn) {
        _state = state
        _target = target
        _features = features
        _predict = predict
        super.init()
    }

    override func prediction(from input: MLFeatureProvider, options: MLPredictionOptions) throws -> MLFeatureProvider {
        var df = DataFrame()
        for f in _features {
            guard let v = input.featureValue(forName: f as NSString) else {
                throw _cmlCoreMLError("Feature \(f) is required but not specified.")
            }
            switch v.type {
            case .int64: df.append(column: Column<Int>(name: f, contents: [v.isUndefined ? nil : Int(v.int64Value)]))
            case .double: df.append(column: Column<Double>(name: f, contents: [v.isUndefined ? nil : v.doubleValue]))
            case .string: df.append(column: Column<String>(name: f, contents: [v.isUndefined ? nil : (v.stringValue as String)]))
            default: throw _cmlCoreMLError("Feature \(f) must be an integer, a double or a string.")
            }
        }
        let col = try _predict(df)
        guard col.count == 1 else { throw _cmlCoreMLError("The model didn't produce a prediction.") }
        let out: MLFeatureValue
        switch col[0] {
        case let d as Double: out = MLFeatureValue(double: d)
        case let i as Int: out = MLFeatureValue(int64: Int64(i))
        case let s as String: out = MLFeatureValue(string: s as NSString)
        default: throw _cmlCoreMLError("The model didn't produce a prediction.")
        }
        return try MLDictionaryFeatureProvider(dictionary: [_target as NSString: out])
    }
}

/// o que a sessão precisa de um modelo tabular: treinar, cortar as iterações e gravar/ler os parâmetros
internal protocol _CMLTabularTask {
    associatedtype ModelParameters
    static var _cmlKind: String { get }
    init(trainingData: DataFrame, targetColumn: String, featureColumns: [String]?, parameters: ModelParameters) throws
    static func _cmlNatural(_ p: ModelParameters) -> Int
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters
    var _cmlMetrics: [MLProgress.Metric: Any] { get }
}

internal func _cmlJ(_ v: Int) -> _CMLJSON { .int(v) }
internal func _cmlJ(_ v: Double) -> _CMLJSON { .string(String(v)) }
internal func _cmlJ(_ v: Bool) -> _CMLJSON { .bool(v) }
internal func _cmlJ(_ v: Int?) -> _CMLJSON { v.map { .int($0) } ?? .null }
internal func _cmlJInt(_ j: _CMLJSON?, _ d: Int) -> Int { j?.intValue ?? d }
internal func _cmlJDouble(_ j: _CMLJSON?, _ d: Double) -> Double { j?.doubleValue ?? d }
internal func _cmlJBool(_ j: _CMLJSON?, _ d: Bool) -> Bool {
    if case .bool(let b)? = j { return b }
    return d
}
internal func _cmlJIntOpt(_ j: _CMLJSON?, _ d: Int?) -> Int? {
    if case .null? = j { return nil }
    return j?.intValue ?? d
}

internal func _cmlRegressionMetrics(_ t: MLRegressorMetrics, _ v: MLRegressorMetrics) -> [MLProgress.Metric: Any] {
    var m: [MLProgress.Metric: Any] = [:]
    if t.isValid {
        m[.rootMeanSquaredError] = t.rootMeanSquaredError
        m[.maximumError] = t.maximumError
    }
    if v.isValid {
        m[.validationRootMeanSquaredError] = v.rootMeanSquaredError
        m[.validationMaximumError] = v.maximumError
    }
    return m
}

internal func _cmlClassificationMetrics(_ t: MLClassifierMetrics, _ v: MLClassifierMetrics) -> [MLProgress.Metric: Any] {
    var m: [MLProgress.Metric: Any] = [:]
    if t.isValid { m[.accuracy] = 1 - t.classificationError }
    if v.isValid { m[.validationAccuracy] = 1 - v.classificationError }
    return m
}

/// a validação no session.json (a tabela de validação vai para o subdiretório "validation")
internal func _cmlValidationJSON(_ v: _CMLValidation, _ dir: URL) throws -> _CMLJSON {
    switch v {
    case .split(.automatic): return .object([("kind", .string("automatic"))])
    case let .split(.fixed(ratio, seed)): return .object([("kind", .string("fixed")), ("ratio", _cmlJ(ratio)), ("seed", _cmlJ(seed))])
    case .none: return .object([("kind", .string("none"))])
    case .frame(let df):
        try MLDataTable(_dataFrame: df).write(to: dir.appendingPathComponent("validation"))
        return .object([("kind", .string("frame"))])
    }
}

internal func _cmlValidationFromJSON(_ j: _CMLJSON?, _ dir: URL) throws -> _CMLValidation {
    switch j?["kind"]?.stringValue {
    case "fixed": return .split(.fixed(ratio: _cmlJDouble(j?["ratio"], 0.8), seed: _cmlJIntOpt(j?["seed"], nil)))
    case "none": return .none
    case "frame": return .frame(try MLDataTable(contentsOf: dir.appendingPathComponent("validation"))._checkedFrame())
    default: return .split(.automatic)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlEngine<T: _CMLTabularTask>(_ t: T.Type, _ df: DataFrame, _ target: String, _ features: [String]?,
                                              _ p: T.ModelParameters, spec: _CMLJSON) -> _CMLEngine {
    _CMLEngine(kind: T._cmlKind, natural: Swift.max(1, T._cmlNatural(p)), spec: spec,
               extract: {
                   let f = try _cmlFeatureNames(df, target: target, features: features)
                   _ = try _CMLEncoder(df, features: f)
               },
               train: { n in try T(trainingData: df, targetColumn: target, featureColumns: features, parameters: T._cmlCap(p, n)) },
               metrics: { ($0 as? T)?._cmlMetrics ?? [:] })
}

/// reconstrói o motor a partir do session.json e dos dados gravados no diretório
@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlEngine<T: _CMLTabularTask>(_ t: T.Type, file f: _CMLSessionFile, _ dir: URL) throws -> _CMLEngine {
    guard f.kind == T._cmlKind else {
        throw MLCreateError.generic(reason: "The session in \(dir.path) trains a \(f.kind), not a \(T._cmlKind).")
    }
    guard let target = f.spec["target"]?.stringValue, let pj = f.spec["params"] else {
        throw MLCreateError.io(reason: "The session in \(dir.path) is damaged.")
    }
    let features = f.spec["features"]?.arrayValue?.compactMap { $0.stringValue }
    let df = try MLDataTable(contentsOf: dir.appendingPathComponent("data"))._checkedFrame()
    let v = try _cmlValidationFromJSON(f.spec["validation"], dir)
    return _cmlEngine(t, df, target, features, T._cmlParams(pj, v), spec: f.spec)
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlMakeSession<T: _CMLTabularTask>(_ t: T.Type, _ df: DataFrame, _ target: String, _ features: [String]?,
                                                   _ p: T.ModelParameters, _ sp: MLTrainingSessionParameters) throws
    -> MLTrainingSession<T> {
    if let d = sp.sessionDirectory, FileManager.default.fileExists(atPath: d.appendingPathComponent("session.json").path) {
        return try _cmlRestoreSession(t, sp)
    }
    let dir = try _cmlSessionDirectory(sp)
    try MLDataTable(_dataFrame: df).write(to: dir.appendingPathComponent("data"))
    let spec = _CMLJSON.object([
        ("target", .string(target)), ("features", features.map { .array($0.map { .string($0) }) } ?? .null),
        ("params", T._cmlParamsJSON(p)), ("validation", try _cmlValidationJSON(T._cmlValidation(p), dir)),
    ])
    let s = MLTrainingSession<T>(parameters: sp, engine: _cmlEngine(t, df, target, features, p, spec: spec), directory: dir)
    try s._save()
    return s
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlRestoreSession<T: _CMLTabularTask>(_ t: T.Type, _ sp: MLTrainingSessionParameters) throws -> MLTrainingSession<T> {
    guard let dir = sp.sessionDirectory else {
        throw MLCreateError.generic(reason: "The session parameters don't name a session directory.")
    }
    let f = try _cmlReadSession(dir)
    return MLTrainingSession<T>(parameters: sp, engine: try _cmlEngine(t, file: f, dir), directory: dir, date: f.date,
                                phase: f.phase, iteration: f.iteration, checkpoints: f.checkpoints)
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
internal func _cmlModel<T: _CMLTabularTask>(from c: MLCheckpoint, _ t: T.Type) throws -> T {
    let dir = c.url.deletingLastPathComponent()
    let e = try _cmlEngine(t, file: try _cmlReadSession(dir), dir)
    guard let m = try e.train(Swift.max(1, c.iteration)) as? T else {
        throw MLCreateError.type(reason: "The checkpoint isn't of a \(T._cmlKind).")
    }
    return m
}

// MARK: - métricas sobre MLDataTable

internal func _cmlLabelText(_ v: MLDataValue) -> String? {
    switch v {
    case .string(let s): return s
    case .int(let i): return String(i)
    case .invalid: return nil
    default: return v.description
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLClassifierMetrics {
    @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Use confusionDataFrame instead.")
    @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Use confusionDataFrame instead.")
    public var confusion: MLDataTable { MLDataTable(_dataFrame: _confusion) }

    @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Use precisionRecallDataFrame instead.")
    @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Use precisionRecallDataFrame instead.")
    public var precisionRecall: MLDataTable { MLDataTable(_dataFrame: _precisionRecall) }

    public init(classificationError: Double, confusion: MLDataTable, precisionRecall: MLDataTable) {
        self.init(failure: MLCreateError.generic(reason: "No examples to evaluate."))
        _classificationError = classificationError
        _confusion = confusion._dataFrame
        _precisionRecall = precisionRecall._dataFrame
        _error = confusion._error ?? precisionRecall._error
    }

    /// as métricas das colunas de rótulo e de previsão, com as classes dadas
    public static func __evaluation(on table: MLDataTable, labelColumn: String, predictionColumn: String,
                                    classes: [String]) throws -> MLClassifierMetrics {
        if let e = table._error { throw e }
        guard let li = table._index(labelColumn) else { throw table._missing(labelColumn) }
        guard let pi = table._index(predictionColumn) else { throw table._missing(predictionColumn) }
        let labels = try _CMLLabels(Column<String>(name: labelColumn, contents: classes).eraseToAnyColumn())
        let truth = Column<String>(name: labelColumn, contents: table._columns[li]._values.map { _cmlLabelText($0) })
        let pred = Column<String>(name: predictionColumn, contents: table._columns[pi]._values.map { _cmlLabelText($0) })
        return MLClassifierMetrics(truth: try labels.indices(truth.eraseToAnyColumn()),
                                   predicted: try labels.indices(pred.eraseToAnyColumn()), labels: labels)
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRegressorMetrics {
    public static func __evaluation(on table: MLDataTable, targetColumn: String, predictionColumn: String) throws -> MLRegressorMetrics {
        if let e = table._error { throw e }
        guard let ti = table._index(targetColumn) else { throw table._missing(targetColumn) }
        guard let pi = table._index(predictionColumn) else { throw table._missing(predictionColumn) }
        var t: [Double] = [], p: [Double] = []
        for (a, b) in zip(table._columns[ti]._values, table._columns[pi]._values) {
            guard let x = _cmlNumber(a), let y = _cmlNumber(b) else {
                throw MLCreateError.type(reason: "The columns '\(targetColumn)' and '\(predictionColumn)' must contain numbers without missing values.")
            }
            t.append(x)
            p.append(y)
        }
        return MLRegressorMetrics(truth: t, predicted: p)
    }
}

// MARK: - MLRegressor e MLClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRegressor {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLRegressorMetrics {
        if let e = labeledData._error { return MLRegressorMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    public var model: MLModel {
        switch self {
        case .boostedTree(let m): return m.model
        case .decisionTree(let m): return m.model
        case .randomForest(let m): return m.model
        case .linear(let m): return m.model
        }
    }
}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    public var model: MLModel {
        switch self {
        case .boostedTree(let m): return m.model
        case .decisionTree(let m): return m.model
        case .randomForest(let m): return m.model
        case .logisticRegression(let m): return m.model
        case .supportVector(let m): return m.model
        }
    }
}

// MARK: - MLLinearRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLLinearRegressor.ModelParameters = ModelParameters(validationData: nil)) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLRegressorMetrics {
        if let e = labeledData._error { return MLRegressorMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLLinearRegressor
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLLinearRegressor else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLLinearRegressor.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLLinearRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLLinearRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLLinearRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLLinearRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLLinearRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLLinearRegressor> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLLinearRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLLinearRegressor> {
        try _cmlMakeSession(MLLinearRegressor.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLLinearRegressor> {
        try _cmlRestoreSession(MLLinearRegressor.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLLinearRegressor>) throws -> MLJob<MLLinearRegressor> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable? = nil, maxIterations: Int = 10, l1Penalty: Double = 0, l2Penalty: Double = 0.01, stepSize: Double = 1.0, convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxIterations: maxIterations, l1Penalty: l1Penalty, l2Penalty: l2Penalty, stepSize: stepSize, convergenceThreshold: convergenceThreshold, featureRescaling: featureRescaling)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLLinearRegressor: _CMLTabularTask {
    static var _cmlKind: String { "MLLinearRegressor" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxIterations", _cmlJ(p.maxIterations)), ("l1Penalty", _cmlJ(p.l1Penalty)), ("l2Penalty", _cmlJ(p.l2Penalty)), ("stepSize", _cmlJ(p.stepSize)), ("convergenceThreshold", _cmlJ(p.convergenceThreshold)), ("featureRescaling", _cmlJ(p.featureRescaling))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxIterations: _cmlJInt(j["maxIterations"], 10), l1Penalty: _cmlJDouble(j["l1Penalty"], 0), l2Penalty: _cmlJDouble(j["l2Penalty"], 0.01), stepSize: _cmlJDouble(j["stepSize"], 1.0), convergenceThreshold: _cmlJDouble(j["convergenceThreshold"], 0.01), featureRescaling: _cmlJBool(j["featureRescaling"], true))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlRegressionMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLLogisticRegressionClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLLogisticRegressionClassifier.ModelParameters = ModelParameters()) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLLogisticRegressionClassifier
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLLogisticRegressionClassifier else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLLogisticRegressionClassifier.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLLogisticRegressionClassifier.ModelParameters = ModelParameters(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLLogisticRegressionClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLLogisticRegressionClassifier.ModelParameters = .init(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLLogisticRegressionClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLLogisticRegressionClassifier.ModelParameters = ModelParameters(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLLogisticRegressionClassifier> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLLogisticRegressionClassifier.ModelParameters = .init(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLLogisticRegressionClassifier> {
        try _cmlMakeSession(MLLogisticRegressionClassifier.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLLogisticRegressionClassifier> {
        try _cmlRestoreSession(MLLogisticRegressionClassifier.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLLogisticRegressionClassifier>) throws -> MLJob<MLLogisticRegressionClassifier> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable?, maxIterations: Int = 10, l1Penalty: Double = 0, l2Penalty: Double = 0.01, stepSize: Double = 1.0, convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxIterations: maxIterations, l1Penalty: l1Penalty, l2Penalty: l2Penalty, stepSize: stepSize, convergenceThreshold: convergenceThreshold, featureRescaling: featureRescaling)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLLogisticRegressionClassifier: _CMLTabularTask {
    static var _cmlKind: String { "MLLogisticRegressionClassifier" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxIterations", _cmlJ(p.maxIterations)), ("l1Penalty", _cmlJ(p.l1Penalty)), ("l2Penalty", _cmlJ(p.l2Penalty)), ("stepSize", _cmlJ(p.stepSize)), ("convergenceThreshold", _cmlJ(p.convergenceThreshold)), ("featureRescaling", _cmlJ(p.featureRescaling))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxIterations: _cmlJInt(j["maxIterations"], 10), l1Penalty: _cmlJDouble(j["l1Penalty"], 0), l2Penalty: _cmlJDouble(j["l2Penalty"], 0.01), stepSize: _cmlJDouble(j["stepSize"], 1.0), convergenceThreshold: _cmlJDouble(j["convergenceThreshold"], 0.01), featureRescaling: _cmlJBool(j["featureRescaling"], true))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlClassificationMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLDecisionTreeRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLDecisionTreeRegressor.ModelParameters = ModelParameters(validationData: nil)) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLRegressorMetrics {
        if let e = labeledData._error { return MLRegressorMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLDecisionTreeRegressor
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLDecisionTreeRegressor else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLDecisionTreeRegressor.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLDecisionTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLDecisionTreeRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLDecisionTreeRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLDecisionTreeRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLDecisionTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLDecisionTreeRegressor> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLDecisionTreeRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLDecisionTreeRegressor> {
        try _cmlMakeSession(MLDecisionTreeRegressor.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLDecisionTreeRegressor> {
        try _cmlRestoreSession(MLDecisionTreeRegressor.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLDecisionTreeRegressor>) throws -> MLJob<MLDecisionTreeRegressor> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable? = nil, maxDepth: Int = 6, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeRegressor: _CMLTabularTask {
    static var _cmlKind: String { "MLDecisionTreeRegressor" }
    /// a árvore de decisão cresce numa iteração só
    static func _cmlNatural(_ p: ModelParameters) -> Int { 1 }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { p }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlRegressionMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLRandomForestRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLRandomForestRegressor.ModelParameters = ModelParameters(validationData: nil)) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLRegressorMetrics {
        if let e = labeledData._error { return MLRegressorMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLRandomForestRegressor
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLRandomForestRegressor else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLRandomForestRegressor.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLRandomForestRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLRandomForestRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLRandomForestRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLRandomForestRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLRandomForestRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLRandomForestRegressor> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLRandomForestRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLRandomForestRegressor> {
        try _cmlMakeSession(MLRandomForestRegressor.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLRandomForestRegressor> {
        try _cmlRestoreSession(MLRandomForestRegressor.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLRandomForestRegressor>) throws -> MLJob<MLRandomForestRegressor> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable? = nil, maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, rowSubsample: Double = 0.8, columnSubsample: Double = 0.8) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, maxIterations: maxIterations, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed, rowSubsample: rowSubsample, columnSubsample: columnSubsample)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestRegressor: _CMLTabularTask {
    static var _cmlKind: String { "MLRandomForestRegressor" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("maxIterations", _cmlJ(p.maxIterations)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed)), ("rowSubsample", _cmlJ(p.rowSubsample)), ("columnSubsample", _cmlJ(p.columnSubsample))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), maxIterations: _cmlJInt(j["maxIterations"], 10), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42), rowSubsample: _cmlJDouble(j["rowSubsample"], 0.8), columnSubsample: _cmlJDouble(j["columnSubsample"], 0.8))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlRegressionMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLBoostedTreeRegressor

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLBoostedTreeRegressor.ModelParameters = ModelParameters(validationData: nil)) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLRegressorMetrics {
        if let e = labeledData._error { return MLRegressorMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLBoostedTreeRegressor
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLBoostedTreeRegressor else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLBoostedTreeRegressor.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLBoostedTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLBoostedTreeRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLBoostedTreeRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLBoostedTreeRegressor> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLBoostedTreeRegressor.ModelParameters = ModelParameters(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLBoostedTreeRegressor> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLBoostedTreeRegressor.ModelParameters = .init(validation: .split(strategy: .automatic)),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLBoostedTreeRegressor> {
        try _cmlMakeSession(MLBoostedTreeRegressor.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLBoostedTreeRegressor> {
        try _cmlRestoreSession(MLBoostedTreeRegressor.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLBoostedTreeRegressor>) throws -> MLJob<MLBoostedTreeRegressor> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable? = nil, maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, stepSize: Double = 0.3, earlyStoppingRounds: Int? = nil, rowSubsample: Double = 1.0, columnSubsample: Double = 1.0) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, maxIterations: maxIterations, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed, stepSize: stepSize, earlyStoppingRounds: earlyStoppingRounds, rowSubsample: rowSubsample, columnSubsample: columnSubsample)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeRegressor: _CMLTabularTask {
    static var _cmlKind: String { "MLBoostedTreeRegressor" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("maxIterations", _cmlJ(p.maxIterations)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed)), ("stepSize", _cmlJ(p.stepSize)), ("earlyStoppingRounds", _cmlJ(p.earlyStoppingRounds)), ("rowSubsample", _cmlJ(p.rowSubsample)), ("columnSubsample", _cmlJ(p.columnSubsample))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), maxIterations: _cmlJInt(j["maxIterations"], 10), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42), stepSize: _cmlJDouble(j["stepSize"], 0.3), earlyStoppingRounds: _cmlJIntOpt(j["earlyStoppingRounds"], nil), rowSubsample: _cmlJDouble(j["rowSubsample"], 1.0), columnSubsample: _cmlJDouble(j["columnSubsample"], 1.0))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlRegressionMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLDecisionTreeClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLDecisionTreeClassifier.ModelParameters = ModelParameters()) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLDecisionTreeClassifier
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLDecisionTreeClassifier else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLDecisionTreeClassifier.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLDecisionTreeClassifier.ModelParameters = ModelParameters(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLDecisionTreeClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLDecisionTreeClassifier.ModelParameters = .init(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLDecisionTreeClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLDecisionTreeClassifier.ModelParameters = ModelParameters(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLDecisionTreeClassifier> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLDecisionTreeClassifier.ModelParameters = .init(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLDecisionTreeClassifier> {
        try _cmlMakeSession(MLDecisionTreeClassifier.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLDecisionTreeClassifier> {
        try _cmlRestoreSession(MLDecisionTreeClassifier.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLDecisionTreeClassifier>) throws -> MLJob<MLDecisionTreeClassifier> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable?, maxDepth: Int = 6, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLDecisionTreeClassifier: _CMLTabularTask {
    static var _cmlKind: String { "MLDecisionTreeClassifier" }
    /// a árvore de decisão cresce numa iteração só
    static func _cmlNatural(_ p: ModelParameters) -> Int { 1 }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { p }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlClassificationMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLRandomForestClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLRandomForestClassifier.ModelParameters = ModelParameters()) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLRandomForestClassifier
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLRandomForestClassifier else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLRandomForestClassifier.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLRandomForestClassifier.ModelParameters = ModelParameters(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLRandomForestClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLRandomForestClassifier.ModelParameters = .init(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLRandomForestClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLRandomForestClassifier.ModelParameters = ModelParameters(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLRandomForestClassifier> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLRandomForestClassifier.ModelParameters = .init(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLRandomForestClassifier> {
        try _cmlMakeSession(MLRandomForestClassifier.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLRandomForestClassifier> {
        try _cmlRestoreSession(MLRandomForestClassifier.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLRandomForestClassifier>) throws -> MLJob<MLRandomForestClassifier> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable?, maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, rowSubsample: Double = 0.8, columnSubsample: Double = 0.8) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, maxIterations: maxIterations, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed, rowSubsample: rowSubsample, columnSubsample: columnSubsample)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLRandomForestClassifier: _CMLTabularTask {
    static var _cmlKind: String { "MLRandomForestClassifier" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("maxIterations", _cmlJ(p.maxIterations)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed)), ("rowSubsample", _cmlJ(p.rowSubsample)), ("columnSubsample", _cmlJ(p.columnSubsample))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), maxIterations: _cmlJInt(j["maxIterations"], 10), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42), rowSubsample: _cmlJDouble(j["rowSubsample"], 0.8), columnSubsample: _cmlJDouble(j["columnSubsample"], 0.8))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlClassificationMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLBoostedTreeClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLBoostedTreeClassifier.ModelParameters = ModelParameters()) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLBoostedTreeClassifier
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLBoostedTreeClassifier else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

    /// recria o modelo do checkpoint: treina de novo, com os dados e parâmetros da sessão, até a iteração dele
    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public init(checkpoint: MLCheckpoint) throws {
        self = try _cmlModel(from: checkpoint, MLBoostedTreeClassifier.self)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static var _defaultSessionParameters: MLTrainingSessionParameters { _cmlTabularSessionDefaults }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func train(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLBoostedTreeClassifier.ModelParameters = ModelParameters(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLBoostedTreeClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func train(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                             parameters: MLBoostedTreeClassifier.ModelParameters = .init(),
                             sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws -> MLJob<MLBoostedTreeClassifier> {
        try resume(makeTrainingSession(trainingData: trainingData, targetColumn: targetColumn, featureColumns: featureColumns,
                                       parameters: parameters, sessionParameters: sessionParameters))
    }

    @available(macOS, introduced: 12.0, deprecated: 14.0)
    @available(iOS, introduced: 15.0, deprecated: 17.0)
    @available(tvOS, introduced: 16.0, deprecated: 17.0)
    public static func makeTrainingSession(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLBoostedTreeClassifier.ModelParameters = ModelParameters(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLBoostedTreeClassifier> {
        try makeTrainingSession(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn,
                                featureColumns: featureColumns, parameters: parameters, sessionParameters: sessionParameters)
    }

    /// num diretório que já tem uma sessão desta tarefa, continua essa sessão
    @available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
    public static func makeTrainingSession(trainingData: DataFrame, targetColumn: String, featureColumns: [String]? = nil,
                                           parameters: MLBoostedTreeClassifier.ModelParameters = .init(),
                                           sessionParameters: MLTrainingSessionParameters = _defaultSessionParameters) throws
        -> MLTrainingSession<MLBoostedTreeClassifier> {
        try _cmlMakeSession(MLBoostedTreeClassifier.self, trainingData, targetColumn, featureColumns, parameters, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func restoreTrainingSession(sessionParameters: MLTrainingSessionParameters) throws -> MLTrainingSession<MLBoostedTreeClassifier> {
        try _cmlRestoreSession(MLBoostedTreeClassifier.self, sessionParameters)
    }

    @available(macOS 11.0, iOS 15.0, tvOS 16.0, *)
    public static func resume(_ session: MLTrainingSession<MLBoostedTreeClassifier>) throws -> MLJob<MLBoostedTreeClassifier> {
        _cmlRun(session)
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable?, maxDepth: Int = 6, maxIterations: Int = 10, minLossReduction: Double = 0, minChildWeight: Double = 0.1, randomSeed: Int = 42, stepSize: Double = 0.3, earlyStoppingRounds: Int? = nil, rowSubsample: Double = 1.0, columnSubsample: Double = 1.0) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxDepth: maxDepth, maxIterations: maxIterations, minLossReduction: minLossReduction, minChildWeight: minChildWeight, randomSeed: randomSeed, stepSize: stepSize, earlyStoppingRounds: earlyStoppingRounds, rowSubsample: rowSubsample, columnSubsample: columnSubsample)
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 16.0, *)
extension MLBoostedTreeClassifier: _CMLTabularTask {
    static var _cmlKind: String { "MLBoostedTreeClassifier" }
    static func _cmlNatural(_ p: ModelParameters) -> Int { p.maxIterations }
    static func _cmlCap(_ p: ModelParameters, _ n: Int) -> ModelParameters { var q = p; q.maxIterations = Swift.min(p.maxIterations, n); return q }
    static func _cmlValidation(_ p: ModelParameters) -> _CMLValidation { p.validation._mode }
    static func _cmlParamsJSON(_ p: ModelParameters) -> _CMLJSON { .object([("maxDepth", _cmlJ(p.maxDepth)), ("maxIterations", _cmlJ(p.maxIterations)), ("minLossReduction", _cmlJ(p.minLossReduction)), ("minChildWeight", _cmlJ(p.minChildWeight)), ("randomSeed", _cmlJ(p.randomSeed)), ("stepSize", _cmlJ(p.stepSize)), ("earlyStoppingRounds", _cmlJ(p.earlyStoppingRounds)), ("rowSubsample", _cmlJ(p.rowSubsample)), ("columnSubsample", _cmlJ(p.columnSubsample))]) }
    static func _cmlParams(_ j: _CMLJSON, _ v: _CMLValidation) -> ModelParameters {
        let val: ModelParameters.ValidationData
        switch v {
        case .split(let s): val = .split(strategy: s)
        case .frame(let d): val = .dataFrame(d)
        case .none: val = .none
        }
        return ModelParameters(validation: val, maxDepth: _cmlJInt(j["maxDepth"], 6), maxIterations: _cmlJInt(j["maxIterations"], 10), minLossReduction: _cmlJDouble(j["minLossReduction"], 0), minChildWeight: _cmlJDouble(j["minChildWeight"], 0.1), randomSeed: _cmlJInt(j["randomSeed"], 42), stepSize: _cmlJDouble(j["stepSize"], 0.3), earlyStoppingRounds: _cmlJIntOpt(j["earlyStoppingRounds"], nil), rowSubsample: _cmlJDouble(j["rowSubsample"], 1.0), columnSubsample: _cmlJDouble(j["columnSubsample"], 1.0))
    }
    var _cmlMetrics: [MLProgress.Metric: Any] { _cmlClassificationMetrics(trainingMetrics, validationMetrics) }
}

// MARK: - MLSupportVectorClassifier

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier {
    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable when initializing.")
    public init(trainingData: MLDataTable, targetColumn: String, featureColumns: [String]? = nil,
                parameters: MLSupportVectorClassifier.ModelParameters = ModelParameters()) throws {
        try self.init(trainingData: try trainingData._checkedFrame(), targetColumn: targetColumn, featureColumns: featureColumns,
                      parameters: parameters)
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func predictions(from data: MLDataTable) throws -> MLUntypedColumn {
        _cmlUntyped(try predictions(from: try data._checkedFrame()))
    }

    @available(macOS, introduced: 10.14, deprecated: 13.0, message: "Use DataFrame instead of MLDataTable.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use DataFrame instead of MLDataTable.")
    public func evaluation(on labeledData: MLDataTable) -> MLClassifierMetrics {
        if let e = labeledData._error { return MLClassifierMetrics(failure: e) }
        return evaluation(on: labeledData._dataFrame)
    }

    /// um MLModel que prevê com este modelo; atribuir só aceita um MLModel tirado de um MLSupportVectorClassifier
    public var model: MLModel {
        get { _CMLTabularModel(self, target: targetColumn, features: featureColumns) { try self.predictions(from: $0) } }
        @available(macOS, introduced: 10.14, deprecated: 14.0, message: "Setting the model is not supported.")
        @available(iOS, introduced: 15.0, deprecated: 17.0, message: "Setting the model is not supported.")
        @available(tvOS, introduced: 16.0, deprecated: 17.0, message: "Setting the model is not supported.")
        set {
            guard let m = newValue as? _CMLTabularModel, let s = m._state as? MLSupportVectorClassifier else {
                preconditionFailure("Setting the model is not supported.")
            }
            self = s
        }
    }

}

@available(macOS 10.14, iOS 15.0, tvOS 16.0, *)
extension MLSupportVectorClassifier.ModelParameters {
    /// a tabela de validação (.table); nil volta à divisão automática
    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public var validationData: MLDataTable? {
        get {
            if case .table(let t) = validation { return t }
            return nil
        }
        set { validation = newValue.map { .table($0) } ?? .split(strategy: .automatic) }
    }

    @available(macOS, introduced: 10.14, deprecated: 11.0, message: "Use the validation property instead.")
    @available(iOS, introduced: 15.0, deprecated: 16.0, message: "Use the validation property instead.")
    public init(validationData: MLDataTable?, maxIterations: Int = 11, penalty: Double = 1.0, convergenceThreshold: Double = 0.01, featureRescaling: Bool = true) {
        self.init(validation: validationData.map { .table($0) } ?? .split(strategy: .automatic), maxIterations: maxIterations, penalty: penalty, convergenceThreshold: convergenceThreshold, featureRescaling: featureRescaling)
    }
}
