// mOS — overlay Swift do CreateMLComponents: os protocolos (Transformer, Estimator e as variantes supervisionadas,
// atualizáveis, tabulares e temporais), Event/MetricsKey, AnnotatedFeature/AnnotatedPrediction, os erros, a
// serialização dos estimadores (EstimatorEncoder/EstimatorDecoder, write/read) e as funções de erro de regressão.
// Tudo roda na CPU, em Swift, sobre o TabularData do mOS.
// Ficam de fora (dependem de CoreML/CoreImage/Vision/AVFoundation em Swift, que o mOS não tem como módulo):
// MLShapedArray e o que o usa (redes, regressão linear e logística sobre MLShapedArray, séries temporais, adaptadores
// de MLModel), as transformações de imagem, a leitura de áudio e vídeo e a exportação para .mlpackage.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - eventos e métricas

public typealias EventHandler = @Sendable (Event) -> Void

public struct Event: Sendable {
    public var origin: String
    public var itemCount: Int
    public var totalItemCount: Int?
    public var metrics: [MetricsKey: any Sendable]

    public init(origin: String, itemCount: Int, totalItemCount: Int? = nil, metrics: [MetricsKey: any Sendable]) {
        self.origin = origin
        self.itemCount = itemCount
        self.totalItemCount = totalItemCount
        self.metrics = metrics
    }
}

extension Event: CustomDebugStringConvertible {
    public var debugDescription: String {
        var s = "Event(origin: \(origin), itemCount: \(itemCount)"
        if let t = totalItemCount { s += ", totalItemCount: \(t)" }
        if !metrics.isEmpty {
            let m = metrics.sorted { $0.key.rawValue < $1.key.rawValue }.map { "\($0.key.rawValue): \($0.value)" }
            s += ", metrics: [" + m.joined(separator: ", ") + "]"
        }
        return s + ")"
    }
}

public struct MetricsKey: Hashable, RawRepresentable, Sendable {
    public var rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let source = MetricsKey(rawValue: "source")
    public static let trainingAccuracy = MetricsKey(rawValue: "trainingAccuracy")
    public static let validationAccuracy = MetricsKey(rawValue: "validationAccuracy")
    public static let trainingLoss = MetricsKey(rawValue: "trainingLoss")
    public static let validationLoss = MetricsKey(rawValue: "validationLoss")
    public static let trainingMaximumError = MetricsKey(rawValue: "trainingMaximumError")
    public static let validationMaximumError = MetricsKey(rawValue: "validationMaximumError")
    public static let trainingError = MetricsKey(rawValue: "trainingError")
    public static let validationError = MetricsKey(rawValue: "validationError")
    public static let trainingMeanAveragePrecision = MetricsKey(rawValue: "trainingMeanAveragePrecision")
    public static let validationMeanAveragePrecision = MetricsKey(rawValue: "validationMeanAveragePrecision")
    public typealias RawValue = String
}

extension MetricsKey: CustomDebugStringConvertible {
    public var debugDescription: String { rawValue }
}

// MARK: - exemplos anotados

public struct AnnotatedFeature<Feature, Annotation> {
    public var feature: Feature
    public var annotation: Annotation
    public init(feature: Feature, annotation: Annotation) {
        self.feature = feature
        self.annotation = annotation
    }
}

internal enum _CMLCChavesAF: String, CodingKey { case feature, annotation }
internal enum _CMLCChavesAP: String, CodingKey { case prediction, annotation }

extension AnnotatedFeature: Encodable where Feature: Encodable, Annotation: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesAF.self)
        try c.encode(feature, forKey: .feature)
        try c.encode(annotation, forKey: .annotation)
    }
}

extension AnnotatedFeature: Decodable where Feature: Decodable, Annotation: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesAF.self)
        feature = try c.decode(Feature.self, forKey: .feature)
        annotation = try c.decode(Annotation.self, forKey: .annotation)
    }
}

extension AnnotatedFeature: Equatable where Feature: Equatable, Annotation: Equatable {
    public static func == (a: AnnotatedFeature<Feature, Annotation>, b: AnnotatedFeature<Feature, Annotation>) -> Bool {
        a.feature == b.feature && a.annotation == b.annotation
    }
}

extension AnnotatedFeature: Hashable where Feature: Hashable, Annotation: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(feature)
        hasher.combine(annotation)
    }
}

extension AnnotatedFeature: Sendable where Feature: Sendable, Annotation: Sendable {}

public struct AnnotatedPrediction<Prediction, Annotation> {
    public var prediction: Prediction
    public var annotation: Annotation
    public init(prediction: Prediction, annotation: Annotation) {
        self.prediction = prediction
        self.annotation = annotation
    }
}

extension AnnotatedPrediction: Encodable where Prediction: Encodable, Annotation: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesAP.self)
        try c.encode(prediction, forKey: .prediction)
        try c.encode(annotation, forKey: .annotation)
    }
}

extension AnnotatedPrediction: Decodable where Prediction: Decodable, Annotation: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesAP.self)
        prediction = try c.decode(Prediction.self, forKey: .prediction)
        annotation = try c.decode(Annotation.self, forKey: .annotation)
    }
}

extension AnnotatedPrediction: Equatable where Prediction: Equatable, Annotation: Equatable {
    public static func == (a: AnnotatedPrediction<Prediction, Annotation>, b: AnnotatedPrediction<Prediction, Annotation>) -> Bool {
        a.prediction == b.prediction && a.annotation == b.annotation
    }
}

extension AnnotatedPrediction: Hashable where Prediction: Hashable, Annotation: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(prediction)
        hasher.combine(annotation)
    }
}

extension AnnotatedPrediction: Sendable where Prediction: Sendable, Annotation: Sendable {}

// MARK: - Transformer

public protocol Transformer<Input, Output> {
    associatedtype Input
    associatedtype Output
    func applied(to input: Self.Input, eventHandler: EventHandler?) async throws -> Self.Output
}

internal func _cmlcProgresso(_ origem: Any, _ feitos: Int, _ total: Int?, _ h: EventHandler?, _ m: [MetricsKey: any Sendable] = [:]) {
    guard let h else { return }
    h(Event(origin: String(describing: origem), itemCount: feitos, totalItemCount: total, metrics: m))
}

extension Transformer {
    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> [Self.Output] where S: Sequence, Self.Input == S.Element {
        var r = [Output]()
        r.reserveCapacity(input.underestimatedCount)
        for x in input {
            try Task.checkCancellation()
            r.append(try await applied(to: x, eventHandler: eventHandler))
            _cmlcProgresso(self, r.count, input.underestimatedCount, eventHandler)
        }
        return r
    }

    public func applied<S, Annotation>(to input: S, eventHandler: EventHandler? = nil) async throws -> [AnnotatedFeature<Self.Output, Annotation>] where S: Sequence, S.Element == AnnotatedFeature<Self.Input, Annotation> {
        var r = [AnnotatedFeature<Output, Annotation>]()
        r.reserveCapacity(input.underestimatedCount)
        for x in input {
            try Task.checkCancellation()
            r.append(AnnotatedFeature(feature: try await applied(to: x.feature, eventHandler: eventHandler), annotation: x.annotation))
            _cmlcProgresso(self, r.count, input.underestimatedCount, eventHandler)
        }
        return r
    }

    public func prediction<S, Annotation>(from input: S, eventHandler: EventHandler? = nil) async throws -> [AnnotatedPrediction<Self.Output, Annotation>] where S: Sequence, S.Element == AnnotatedFeature<Self.Input, Annotation> {
        var r = [AnnotatedPrediction<Output, Annotation>]()
        r.reserveCapacity(input.underestimatedCount)
        for x in input {
            try Task.checkCancellation()
            r.append(AnnotatedPrediction(prediction: try await applied(to: x.feature, eventHandler: eventHandler), annotation: x.annotation))
            _cmlcProgresso(self, r.count, input.underestimatedCount, eventHandler)
        }
        return r
    }
}

extension Transformer {
    public func callAsFunction(_ input: Self.Input, eventHandler: EventHandler? = nil) async throws -> Self.Output {
        try await applied(to: input, eventHandler: eventHandler)
    }

    public func callAsFunction<S>(_ input: S, eventHandler: EventHandler? = nil) async throws -> [Self.Output] where S: Sequence, Self.Input == S.Element {
        try await applied(to: input, eventHandler: eventHandler)
    }
}

public protocol TabularTransformer: Transformer where Self.Input == DataFrame, Self.Output == DataFrame {}

extension TabularTransformer {
    public func callAsFunction(_ input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await applied(to: input, eventHandler: eventHandler)
    }
}

public protocol Regressor: Transformer where Self.Output: FloatingPoint {}

extension Regressor {
    public func prediction(from input: Self.Input) async throws -> Self.Output {
        try await applied(to: input, eventHandler: nil)
    }

    public func prediction<S>(from input: S) async throws -> [Self.Output] where S: Sequence, Self.Input == S.Element {
        try await applied(to: input, eventHandler: nil)
    }
}

public protocol Classifier: Transformer {
    associatedtype Label: Hashable where Self.Output == ClassificationDistribution<Self.Label>
}

extension Transformer {
    public func prediction<Label>(from input: Self.Input) async throws -> ClassificationDistribution<Label> where Label: Hashable, Self.Output == ClassificationDistribution<Label> {
        try await applied(to: input, eventHandler: nil)
    }

    public func prediction<S, Label>(from input: S) async throws -> [ClassificationDistribution<Label>] where S: Sequence, Label: Hashable, Self.Input == S.Element, Self.Output == ClassificationDistribution<Label> {
        try await applied(to: input, eventHandler: nil)
    }
}

// MARK: - estimadores

public protocol EstimatorEncoder {
    mutating func encode<T>(_ value: T) throws where T: Encodable
    mutating func encodeOptimizer<T>(_ value: T) throws where T: Encodable
}

public protocol EstimatorDecoder {
    mutating func decode<T>(_ type: T.Type) throws -> T where T: Decodable
    mutating func decodeOptimizer<T>(_ value: T.Type) throws -> T where T: Decodable
}

public protocol Estimator<Transformer> {
    associatedtype Transformer: CreateMLComponents.Transformer
    func fitted<S>(to input: S, eventHandler: EventHandler?) async throws -> Self.Transformer where S: Sequence, S.Element == Self.Transformer.Input
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension Estimator {
    public func fitted<S>(to input: S) async throws -> Self.Transformer where S: Sequence, S.Element == Self.Transformer.Input {
        try await fitted(to: input, eventHandler: nil)
    }
}

public protocol UpdatableEstimator<Transformer>: Estimator {
    func makeTransformer() -> Self.Transformer
    func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element == Self.Transformer.Input
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableEstimator {
    public func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence) async throws where InputSequence: Sequence, InputSequence.Element == Self.Transformer.Input {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

public protocol SupervisedEstimator<Transformer, Annotation> {
    associatedtype Transformer: CreateMLComponents.Transformer
    associatedtype Annotation: Equatable
    func fitted<Input>(to input: Input, eventHandler: EventHandler?) async throws -> Self.Transformer where Input: Sequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>
    func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> Self.Transformer where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>, Validation.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension SupervisedEstimator {
    public func fitted<Input>(to input: Input) async throws -> Self.Transformer where Input: Sequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        try await fitted(to: input, eventHandler: nil)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation) async throws -> Self.Transformer where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>, Validation.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        try await fitted(to: input, validateOn: validation, eventHandler: nil)
    }
}

public protocol UpdatableSupervisedEstimator<Transformer, Annotation>: SupervisedEstimator {
    func makeTransformer() -> Self.Transformer
    func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableSupervisedEstimator {
    public func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

/// junta uma sequência assíncrona num vetor
internal func _cmlcColeta<S: AsyncSequence>(_ s: S) async throws -> [S.Element] {
    var r: [S.Element] = []
    for try await x in s { r.append(x) }
    return r
}

extension SupervisedEstimator {
    public func fitted<Input>(to input: Input, eventHandler: EventHandler?) async throws -> Self.Transformer where Input: AsyncSequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        try await fitted(to: try await _cmlcColeta(input), eventHandler: eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> Self.Transformer where Input: AsyncSequence, Validation: Sequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation>, Validation.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        try await fitted(to: try await _cmlcColeta(input), validateOn: validation, eventHandler: eventHandler)
    }
}

extension UpdatableSupervisedEstimator {
    public func update<Input>(_ transformer: inout Self.Transformer, with input: Input, eventHandler: EventHandler? = nil) async throws where Input: AsyncSequence, Input.Element == AnnotatedFeature<Self.Transformer.Input, Self.Annotation> {
        let v = try await _cmlcColeta(input)
        try await update(&transformer, with: v, eventHandler: eventHandler)
    }
}

public protocol TabularEstimator<Transformer> {
    associatedtype Transformer: TabularTransformer
    func fitted(to input: DataFrame, eventHandler: EventHandler?) async throws -> Self.Transformer
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension TabularEstimator where Self.Transformer: Encodable {
    public func fitted(to input: DataFrame) async throws -> Self.Transformer {
        try await fitted(to: input, eventHandler: nil)
    }

    public func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
}

extension TabularEstimator {
    public func fitted(to input: DataFrame) async throws -> Self.Transformer {
        try await fitted(to: input, eventHandler: nil)
    }
}

extension TabularEstimator where Self.Transformer: Decodable {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer {
        try decoder.decode(Transformer.self)
    }
}

public protocol UpdatableTabularEstimator<Transformer>: TabularEstimator {
    func makeTransformer() -> Self.Transformer
    func update(_ transformer: inout Self.Transformer, with input: DataFrame, eventHandler: EventHandler?) async throws
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableTabularEstimator {
    public func update(_ transformer: inout Self.Transformer, with input: DataFrame) async throws {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

public protocol SupervisedTabularEstimator<Transformer, Annotation> {
    associatedtype Transformer: TabularTransformer
    associatedtype Annotation
    var annotationColumnID: ColumnID<Self.Annotation> { get set }
    func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler?) async throws -> Self.Transformer
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension SupervisedTabularEstimator {
    public func fitted(to input: DataFrame, validateOn validation: DataFrame? = nil) async throws -> Self.Transformer {
        try await fitted(to: input, validateOn: validation, eventHandler: nil)
    }
}

extension SupervisedTabularEstimator where Self.Transformer: Encodable {
    public func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
}

extension SupervisedTabularEstimator where Self.Transformer: Decodable {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer {
        try decoder.decode(Transformer.self)
    }
}

public protocol UpdatableSupervisedTabularEstimator<Transformer, Annotation>: SupervisedTabularEstimator {
    func makeTransformer() -> Self.Transformer
    func update(_ transformer: inout Self.Transformer, with input: DataFrame, eventHandler: EventHandler?) async throws
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableSupervisedTabularEstimator {
    public func update(_ transformer: inout Self.Transformer, with input: DataFrame) async throws {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

extension Estimator where Self.Transformer: Encodable {
    public func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
}

extension Estimator where Self.Transformer: Decodable {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer {
        try decoder.decode(Transformer.self)
    }
}

extension SupervisedEstimator where Self.Transformer: Encodable {
    public func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
    }
}

extension SupervisedEstimator where Self.Transformer: Decodable {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer {
        try decoder.decode(Transformer.self)
    }
}

// MARK: - arquivo dos parâmetros (write/read)

/// O EstimatorEncoder do mOS: cada valor vira um JSON, guardado em ordem; o otimizador vai numa lista à parte.
internal struct _CMLCCodificador: EstimatorEncoder {
    var valores: [Data] = []
    var otimizador: [Data] = []

    mutating func encode<T>(_ value: T) throws where T: Encodable {
        valores.append(try JSONEncoder().encode([value]))
    }

    mutating func encodeOptimizer<T>(_ value: T) throws where T: Encodable {
        otimizador.append(try JSONEncoder().encode([value]))
    }
}

internal struct _CMLCDecodificador: EstimatorDecoder {
    var valores: [Data]
    var otimizador: [Data]
    var i = 0, j = 0

    mutating func decode<T>(_ type: T.Type) throws -> T where T: Decodable {
        guard i < valores.count else {
            throw DecodingError.dataCorrupted(.init(codingPath: [], debugDescription: "No more values to decode for \(T.self)."))
        }
        defer { i += 1 }
        return try JSONDecoder().decode([T].self, from: valores[i])[0]
    }

    mutating func decodeOptimizer<T>(_ value: T.Type) throws -> T where T: Decodable {
        guard j < otimizador.count else {
            throw DecodingError.dataCorrupted(.init(codingPath: [], debugDescription: "No optimizer state to decode for \(T.self)."))
        }
        defer { j += 1 }
        return try JSONDecoder().decode([T].self, from: otimizador[j])[0]
    }
}

internal struct _CMLCPacote: Codable {
    var formato: Int
    var valores: [Data]
    var otimizador: [Data]
}

internal func _cmlcGrava(_ url: URL, overwrite: Bool, _ corpo: (inout any EstimatorEncoder) throws -> Void) throws {
    let fm = FileManager.default
    if fm.fileExists(atPath: url.path) {
        guard overwrite else { throw SerializationError.packageAlreadyExists(url) }
        try fm.removeItem(at: url)
    }
    var e: any EstimatorEncoder = _CMLCCodificador()
    try corpo(&e)
    let c = e as! _CMLCCodificador
    let d = try PropertyListEncoder().encode(_CMLCPacote(formato: 1, valores: c.valores, otimizador: c.otimizador))
    try d.write(to: url, options: .atomic)
}

internal func _cmlcLe<T>(_ url: URL, _ corpo: (inout any EstimatorDecoder) throws -> T) throws -> T {
    guard FileManager.default.fileExists(atPath: url.path) else { throw SerializationError.packageNotFound(url) }
    let p = try PropertyListDecoder().decode(_CMLCPacote.self, from: try Data(contentsOf: url))
    var d: any EstimatorDecoder = _CMLCDecodificador(valores: p.valores, otimizador: p.otimizador)
    return try corpo(&d)
}

extension Estimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }

    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }

    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

extension SupervisedEstimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }

    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableSupervisedEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }

    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

extension TabularEstimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }

    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableTabularEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }

    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

extension SupervisedTabularEstimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }

    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableSupervisedTabularEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }

    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

// MARK: - metadados

public struct ModelMetadata: Hashable, Sendable {
    public var description: String
    public var version: String
    public var author: String
    public var license: String
    public var creatorDefined: [String: String]

    public init(description: String = "", version: String = "", author: String = "", license: String = "", creatorDefined: [String: String] = [:]) {
        self.description = description
        self.version = version
        self.author = author
        self.license = license
        self.creatorDefined = creatorDefined
    }
}

// MARK: - erros

public enum DatasetError: LocalizedError, Equatable, Sendable {
    case missingResource(URL)
    case incompatibleDataFormat(URL, debugDescription: String)
    case unreadableResource(URL)
    case incorrectName(URL, debugDescription: String)

    public var errorDescription: String? { debugDescription }
}

extension DatasetError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .missingResource(let u): return "Missing resource at \(u.path)."
        case .incompatibleDataFormat(let u, let d): return "Incompatible data format at \(u.path): \(d)"
        case .unreadableResource(let u): return "Unreadable resource at \(u.path)."
        case .incorrectName(let u, let d): return "Incorrect name for \(u.path): \(d)"
        }
    }
}

public enum ModelUpdateError: LocalizedError, Equatable, Sendable {
    case invalidState(debugDescription: String)
    public var errorDescription: String? { debugDescription }
}

extension ModelUpdateError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self { case .invalidState(let d): return "Invalid model state: \(d)" }
    }
}

public enum EstimatorEncodingError: LocalizedError, Equatable, Sendable {
    case invalidState(debugDescription: String)
    public var errorDescription: String? { debugDescription }
}

extension EstimatorEncodingError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self { case .invalidState(let d): return "Invalid estimator state: \(d)" }
    }
}

public enum ConcatenationError: LocalizedError, Equatable, Sendable {
    case nonUniformShapes(columnName: String)
    case mismatchedShapes
    public var errorDescription: String? { debugDescription }
}

extension ConcatenationError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .nonUniformShapes(let c): return "The values in column '\(c)' don't have a uniform shape."
        case .mismatchedShapes: return "The shapes of the values to concatenate don't match."
        }
    }
}

public enum SerializationError: LocalizedError, Equatable, Sendable {
    case packageAlreadyExists(URL)
    case packageNotFound(URL)
    case notRepresentableAsCoreML(debugDescription: String)
    public var errorDescription: String? { debugDescription }
}

extension SerializationError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .packageAlreadyExists(let u): return "A file already exists at \(u.path)."
        case .packageNotFound(let u): return "No file at \(u.path)."
        case .notRepresentableAsCoreML(let d): return "Not representable as Core ML: \(d)"
        }
    }
}

public enum AudioReaderError: LocalizedError, Equatable, Sendable {
    case microphoneAuthorizationDenied
    case microphoneAuthorizationRestricted
    case sourceDeviceNotAvailable
    public var errorDescription: String? { debugDescription }
}

extension AudioReaderError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .microphoneAuthorizationDenied: return "Microphone access was denied."
        case .microphoneAuthorizationRestricted: return "Microphone access is restricted."
        case .sourceDeviceNotAvailable: return "The audio source device isn't available."
        }
    }
}

public enum TabularPipelineDataError: LocalizedError, Equatable, Sendable {
    case missingColumn(operation: String, columnName: String)
    case incorrectType(operation: String, columnName: String, actual: String, expected: String)
    case missingValues(operation: String, columnName: String)
    public var errorDescription: String? { debugDescription }
}

extension TabularPipelineDataError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .missingColumn(let o, let c): return "\(o): missing column '\(c)'."
        case .incorrectType(let o, let c, let a, let e): return "\(o): column '\(c)' has type \(a), expected \(e)."
        case .missingValues(let o, let c): return "\(o): column '\(c)' has missing values."
        }
    }
}

public enum PipelineDataError: LocalizedError, Equatable, Sendable {
    case missingValue(operation: String)
    case missingAnnotation(operation: String)
    case emptyInput(operation: String)
    case unrecognizedCategory(operation: String, category: String)
    case incompatibleDataFormat(operation: String, debugDescription: String)
    case incompatibleConfiguration(operation: String, debugDescription: String)
    case incompatibleShape([Int], debugDescription: String)
    public var errorDescription: String? { debugDescription }
}

extension PipelineDataError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .missingValue(let o): return "\(o): missing value."
        case .missingAnnotation(let o): return "\(o): missing annotation."
        case .emptyInput(let o): return "\(o): the input is empty."
        case .unrecognizedCategory(let o, let c): return "\(o): unrecognized category '\(c)'."
        case .incompatibleDataFormat(let o, let d): return "\(o): incompatible data format. \(d)"
        case .incompatibleConfiguration(let o, let d): return "\(o): incompatible configuration. \(d)"
        case .incompatibleShape(let s, let d): return "Incompatible shape \(s). \(d)"
        }
    }
}

public enum OptimizationError: LocalizedError, Equatable, Sendable {
    case numericUnderflow
    case numericOverflow
    case unsupportedPlatform
    public var errorDescription: String? { debugDescription }
}

extension OptimizationError: Hashable {}

extension OptimizationError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .numericUnderflow: return "Numeric underflow during optimization."
        case .numericOverflow: return "Numeric overflow during optimization."
        case .unsupportedPlatform: return "The optimizer isn't supported on this platform."
        }
    }
}

extension AudioReaderError: Hashable {}

public enum CompatibilityError: LocalizedError, Equatable, Sendable {
    case unsupportedRevision(Int)
    public var errorDescription: String? { debugDescription }
}

extension CompatibilityError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self { case .unsupportedRevision(let r): return "Unsupported revision \(r)." }
    }
}

// MARK: - funções de erro

public func maximumAbsoluteError<T>(_ predicted: some Collection<T>, _ groundTruth: some Collection<T>) -> T where T: FloatingPoint {
    precondition(predicted.count == groundTruth.count, "The number of predictions must match the ground truth.")
    var m = T.zero
    for (p, g) in zip(predicted, groundTruth) { m = Swift.max(m, abs(p - g)) }
    return m
}

public func maximumAbsoluteError<T>(_ annotatedPredictions: [AnnotatedPrediction<T, T>]) -> T where T: FloatingPoint {
    annotatedPredictions.reduce(T.zero) { Swift.max($0, abs($1.prediction - $1.annotation)) }
}

public func meanAbsoluteError<T>(_ predicted: some Collection<T>, _ groundTruth: some Collection<T>) -> T where T: FloatingPoint {
    precondition(predicted.count == groundTruth.count, "The number of predictions must match the ground truth.")
    guard !predicted.isEmpty else { return .nan }
    var s = T.zero
    for (p, g) in zip(predicted, groundTruth) { s += abs(p - g) }
    return s / T(predicted.count)
}

public func meanAbsoluteError<T>(_ annotatedPredictions: [AnnotatedPrediction<T, T>]) -> T where T: FloatingPoint {
    guard !annotatedPredictions.isEmpty else { return .nan }
    return annotatedPredictions.reduce(T.zero) { $0 + abs($1.prediction - $1.annotation) } / T(annotatedPredictions.count)
}

public func meanSquaredError<T>(_ predicted: some Collection<T>, _ groundTruth: some Collection<T>) -> T where T: FloatingPoint {
    precondition(predicted.count == groundTruth.count, "The number of predictions must match the ground truth.")
    guard !predicted.isEmpty else { return .nan }
    var s = T.zero
    for (p, g) in zip(predicted, groundTruth) { s += (p - g) * (p - g) }
    return s / T(predicted.count)
}

public func meanSquaredError<T>(_ annotatedPredictions: [AnnotatedPrediction<T, T>]) -> T where T: FloatingPoint {
    guard !annotatedPredictions.isEmpty else { return .nan }
    return annotatedPredictions.reduce(T.zero) { let d = $1.prediction - $1.annotation; return $0 + d * d } / T(annotatedPredictions.count)
}

public func rootMeanSquaredError<T>(_ predicted: some Collection<T>, _ groundTruth: some Collection<T>) -> T where T: FloatingPoint {
    meanSquaredError(predicted, groundTruth).squareRoot()
}

public func rootMeanSquaredError<T>(_ annotatedPredictions: [AnnotatedPrediction<T, T>]) -> T where T: FloatingPoint {
    meanSquaredError(annotatedPredictions).squareRoot()
}

public func meanAbsolutePercentageError<T>(_ annotatedPredictions: [AnnotatedPrediction<T, T>]) -> T where T: FloatingPoint {
    guard !annotatedPredictions.isEmpty else { return .nan }
    let s = annotatedPredictions.reduce(T.zero) { $0 + abs(($1.prediction - $1.annotation) / $1.annotation) }
    return s / T(annotatedPredictions.count) * 100
}

// MARK: - utilidades de sequência

extension Sequence {
    public func mapFeatures<Input, Output, Annotation>(_ transform: (Input) throws -> Output) rethrows -> [AnnotatedFeature<Output, Annotation>] where Self.Element == AnnotatedFeature<Input, Annotation> {
        try map { AnnotatedFeature(feature: try transform($0.feature), annotation: $0.annotation) }
    }

    public func mapFeatures<Input, Output, Annotation>(_ transform: (Input) async throws -> Output) async rethrows -> [AnnotatedFeature<Output, Annotation>] where Self.Element == AnnotatedFeature<Input, Annotation> {
        var r: [AnnotatedFeature<Output, Annotation>] = []
        for x in self { r.append(AnnotatedFeature(feature: try await transform(x.feature), annotation: x.annotation)) }
        return r
    }

    public func mapAnnotations<Feature, Input, Output>(_ transform: (Input) throws -> Output) rethrows -> [AnnotatedFeature<Feature, Output>] where Self.Element == AnnotatedFeature<Feature, Input> {
        try map { AnnotatedFeature(feature: $0.feature, annotation: try transform($0.annotation)) }
    }

    public func mapAnnotations<Feature, Input, Output>(_ transform: (Input) async throws -> Output) async rethrows -> [AnnotatedFeature<Feature, Output>] where Self.Element == AnnotatedFeature<Feature, Input> {
        var r: [AnnotatedFeature<Feature, Output>] = []
        for x in self { r.append(AnnotatedFeature(feature: x.feature, annotation: try await transform(x.annotation))) }
        return r
    }
}

extension LazySequence {
    public func mapFeatures<Input, Output, Annotation>(_ transform: @escaping (Input) -> Output) -> LazyMapSequence<Base, AnnotatedFeature<Output, Annotation>> where Base.Element == AnnotatedFeature<Input, Annotation> {
        self.map { AnnotatedFeature(feature: transform($0.feature), annotation: $0.annotation) }
    }

    public func mapAnnotations<Feature, Input, Output>(_ transform: @escaping (Input) -> Output) -> LazyMapSequence<Base, AnnotatedFeature<Feature, Output>> where Base.Element == AnnotatedFeature<Feature, Input> {
        self.map { AnnotatedFeature(feature: $0.feature, annotation: transform($0.annotation)) }
    }
}

/// gerador determinístico (SplitMix64) para as divisões com semente
internal struct _CMLCAleatorio: RandomNumberGenerator {
    var s: UInt64
    init(semente: Int) { s = UInt64(bitPattern: Int64(semente)) &+ 0x9E37_79B9_7F4A_7C15 }
    mutating func next() -> UInt64 {
        s &+= 0x9E37_79B9_7F4A_7C15
        var z = s
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

extension Sequence {
    /// divisão estratificada: cada anotação entra nas duas partes na proporção pedida
    public func randomSplit<Feature, Annotation>(by proportion: Double, seed: Int? = nil) -> ([AnnotatedFeature<Feature, Annotation>], [AnnotatedFeature<Feature, Annotation>]) where Annotation: Hashable, Self.Element == AnnotatedFeature<Feature, Annotation> {
        if let seed {
            var g = _CMLCAleatorio(semente: seed)
            return randomSplit(by: proportion, using: &g)
        }
        var g = SystemRandomNumberGenerator()
        return randomSplit(by: proportion, using: &g)
    }

    public func randomSplit<T>(by proportion: Double, seed: Int? = nil) -> (ArraySlice<T>, ArraySlice<T>) where T == Self.Element {
        if let seed {
            var g = _CMLCAleatorio(semente: seed)
            return randomSplit(by: proportion, using: &g)
        }
        var g = SystemRandomNumberGenerator()
        return randomSplit(by: proportion, using: &g)
    }

    public func randomSplit<Feature, Annotation, Generator>(by proportion: Double, using generator: inout Generator) -> ([AnnotatedFeature<Feature, Annotation>], [AnnotatedFeature<Feature, Annotation>]) where Annotation: Hashable, Generator: RandomNumberGenerator, Self.Element == AnnotatedFeature<Feature, Annotation> {
        precondition((0...1).contains(proportion), "The proportion must be between 0 and 1.")
        var grupos: [Annotation: [AnnotatedFeature<Feature, Annotation>]] = [:]
        var ordem: [Annotation] = []
        for x in self {
            if grupos[x.annotation] == nil { ordem.append(x.annotation) }
            grupos[x.annotation, default: []].append(x)
        }
        var a: [AnnotatedFeature<Feature, Annotation>] = [], b: [AnnotatedFeature<Feature, Annotation>] = []
        for k in ordem {
            var g = grupos[k]!
            g.shuffle(using: &generator)
            let n = Int((Double(g.count) * proportion).rounded())
            a += g[..<n]
            b += g[n...]
        }
        a.shuffle(using: &generator)
        b.shuffle(using: &generator)
        return (a, b)
    }

    public func randomSplit<T, Generator>(by proportion: Double, using generator: inout Generator) -> (ArraySlice<T>, ArraySlice<T>) where T == Self.Element, Generator: RandomNumberGenerator {
        precondition((0...1).contains(proportion), "The proportion must be between 0 and 1.")
        var v = Array(self)
        v.shuffle(using: &generator)
        let n = Int((Double(v.count) * proportion).rounded())
        return (v[..<n], v[n...])
    }
}
