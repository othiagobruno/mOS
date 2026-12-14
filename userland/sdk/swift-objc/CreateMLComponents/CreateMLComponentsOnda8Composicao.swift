// mOS — overlay Swift do CreateMLComponents: composição de pipelines. ComposedTransformer e ComposedTabularTransformer,
// os Preprocessing*Estimator (pré-processador fixo + estimador), os adaptadores (transformador como estimador,
// estimador como supervisionado) e todas as sobrecargas de `appending`. As que o SDK declara com resultado opaco
// (`some Estimator<...>`) devolvem estimadores internos feitos de closures: cada etapa é ajustada na ordem, a saída
// da etapa ajustada alimenta a próxima, e encode/decode gravam as etapas em sequência.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - ComposedTransformer

public struct ComposedTransformer<Inner, Outer>: Transformer where Inner: Transformer, Outer: Transformer, Inner.Output == Outer.Input {
    public typealias Input = Inner.Input
    public typealias Intermediate = Inner.Output
    public typealias Output = Outer.Output
    public var inner: Inner
    public var outer: Outer
    public init(_ inner: Inner, _ outer: Outer) {
        self.inner = inner
        self.outer = outer
    }

    public func applied(to input: ComposedTransformer<Inner, Outer>.Input, eventHandler: EventHandler? = nil) async throws -> ComposedTransformer<Inner, Outer>.Output {
        try await outer.applied(to: try await inner.applied(to: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }
}

extension ComposedTransformer: CustomDebugStringConvertible {
    public var debugDescription: String { "\(inner)\n\(outer)" }
}

extension ComposedTransformer: Sendable where Inner: Sendable, Outer: Sendable {}

extension ComposedTransformer: Equatable where Inner: Equatable, Outer: Equatable {
    public static func == (a: ComposedTransformer<Inner, Outer>, b: ComposedTransformer<Inner, Outer>) -> Bool { a.inner == b.inner && a.outer == b.outer }
}

extension ComposedTransformer: Encodable where Inner: Encodable, Outer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesComp.self)
        try c.encode(inner, forKey: .inner)
        try c.encode(outer, forKey: .outer)
    }
}

extension ComposedTransformer: Decodable where Inner: Decodable, Outer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesComp.self)
        inner = try c.decode(Inner.self, forKey: .inner)
        outer = try c.decode(Outer.self, forKey: .outer)
    }
}

public struct ComposedTabularTransformer<Inner, Outer>: TabularTransformer where Inner: TabularTransformer, Outer: TabularTransformer {
    public typealias Input = DataFrame
    public typealias Output = DataFrame
    public var inner: Inner
    public var outer: Outer
    public init(_ inner: Inner, _ outer: Outer) {
        self.inner = inner
        self.outer = outer
    }

    public func applied(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await outer.applied(to: try await inner.applied(to: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }
}

extension ComposedTabularTransformer: CustomDebugStringConvertible {
    public var debugDescription: String { "\(inner)\n\(outer)" }
}

extension ComposedTabularTransformer: Sendable where Inner: Sendable, Outer: Sendable {}

extension ComposedTabularTransformer: Equatable where Inner: Equatable, Outer: Equatable {
    public static func == (a: ComposedTabularTransformer<Inner, Outer>, b: ComposedTabularTransformer<Inner, Outer>) -> Bool { a.inner == b.inner && a.outer == b.outer }
}

extension ComposedTabularTransformer: Encodable where Inner: Encodable, Outer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesComp.self)
        try c.encode(inner, forKey: .inner)
        try c.encode(outer, forKey: .outer)
    }
}

extension ComposedTabularTransformer: Decodable where Inner: Decodable, Outer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesComp.self)
        inner = try c.decode(Inner.self, forKey: .inner)
        outer = try c.decode(Outer.self, forKey: .outer)
    }
}

// MARK: - aplicação em lote

internal func _cmlcAplica<T: Transformer>(_ t: T, _ xs: [T.Input], _ h: EventHandler?) async throws -> [T.Output] {
    var r: [T.Output] = []
    r.reserveCapacity(xs.count)
    for x in xs {
        try Task.checkCancellation()
        r.append(try await t.applied(to: x, eventHandler: h))
    }
    return r
}

internal func _cmlcAplicaAnotado<T: Transformer, A>(_ t: T, _ xs: [AnnotatedFeature<T.Input, A>], _ h: EventHandler?) async throws -> [AnnotatedFeature<T.Output, A>] {
    var r: [AnnotatedFeature<T.Output, A>] = []
    r.reserveCapacity(xs.count)
    for x in xs {
        try Task.checkCancellation()
        r.append(AnnotatedFeature(feature: try await t.applied(to: x.feature, eventHandler: h), annotation: x.annotation))
    }
    return r
}

// MARK: - pré-processamento por item

public struct PreprocessingEstimator<Preprocessor, Estimator>: CreateMLComponents.Estimator where Preprocessor: Transformer, Estimator: CreateMLComponents.Estimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed<S>(from input: S, eventHandler: EventHandler? = nil) async throws -> [Preprocessor.Output] where S: Sequence, Preprocessor.Input == S.Element {
        try await _cmlcAplica(preprocessor, Array(input), eventHandler)
    }

    public func fitted<S>(toPreprocessed preprocessed: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, Preprocessor.Output == S.Element, S.Element == Estimator.Transformer.Input {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, Preprocessor.Input == S.Element {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableEstimator<Preprocessor, Estimator>: UpdatableEstimator where Preprocessor: Transformer, Estimator: UpdatableEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ inner: Preprocessor, _ outer: Estimator) {
        preprocessor = inner
        estimator = outer
    }

    public func makeTransformer() -> PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, estimator.makeTransformer())
    }

    public func preprocessed<S>(from input: S, eventHandler: EventHandler? = nil) async throws -> [Preprocessor.Output] where S: Sequence, Preprocessor.Input == S.Element {
        try await _cmlcAplica(preprocessor, Array(input), eventHandler)
    }

    public func fitted<S>(toPreprocessed preprocessed: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, Preprocessor.Output == S.Element, S.Element == Estimator.Transformer.Input {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, Preprocessor.Input == S.Element {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Preprocessor.Output == InputSequence.Element, InputSequence.Element == Estimator.Transformer.Input {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingSupervisedEstimator<Preprocessor, Estimator>: SupervisedEstimator where Preprocessor: Transformer, Estimator: SupervisedEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public typealias Annotation = Estimator.Annotation
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed<S>(from input: S, eventHandler: EventHandler? = nil) async throws -> AnySequence<AnnotatedFeature<Preprocessor.Output, PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Annotation>> where S: Sequence, S.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        AnySequence(try await _cmlcAplicaAnotado(preprocessor, Array(input), eventHandler))
    }

    public func fitted<S>(toPreprocessed preprocessed: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, S.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation> {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<Input, Validation>(toPreprocessed preprocessedInput: Input, validateOn preprocessedValidation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation>, Validation.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation> {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func fitted<InputSequence, Validation>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Validation: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation>, Validation.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: try await preprocessed(from: validation, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingSupervisedEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingSupervisedEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>: UpdatableSupervisedEstimator where Preprocessor: Transformer, Estimator: UpdatableSupervisedEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public typealias Annotation = Estimator.Annotation
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func makeTransformer() -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, estimator.makeTransformer())
    }

    public func preprocessed<S>(from input: S, eventHandler: EventHandler? = nil) async throws -> AnySequence<AnnotatedFeature<Preprocessor.Output, PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Annotation>> where S: Sequence, S.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        AnySequence(try await _cmlcAplicaAnotado(preprocessor, Array(input), eventHandler))
    }

    public func fitted<S>(toPreprocessed preprocessed: S, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer where S: Sequence, S.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation> {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<InputSequence, Validation>(toPreprocessed preprocessedInput: InputSequence, validateOn preprocessedValidation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Validation: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation>, Validation.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation> {
        ComposedTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func fitted<InputSequence, Validation>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Validation: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation>, Validation.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: try await preprocessed(from: validation, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Output, Estimator.Annotation> {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Preprocessor.Input, Estimator.Annotation> {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableSupervisedEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

// MARK: - pré-processamento tabular

public struct PreprocessingTabularEstimator<Preprocessor, Estimator>: TabularEstimator where Preprocessor: TabularTransformer, Estimator: TabularEstimator {
    public typealias Transformer = ComposedTabularTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed(from input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await preprocessor.applied(to: input, eventHandler: eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: DataFrame, eventHandler: EventHandler? = nil) async throws -> PreprocessingTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> PreprocessingTabularEstimator<Preprocessor, Estimator>.Transformer {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingTabularEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>: UpdatableTabularEstimator where Preprocessor: TabularTransformer, Estimator: UpdatableTabularEstimator {
    public typealias Transformer = ComposedTabularTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ inner: Preprocessor, _ outer: Estimator) {
        preprocessor = inner
        estimator = outer
    }

    public func makeTransformer() -> PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, estimator.makeTransformer())
    }

    public func preprocessed(from input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await preprocessor.applied(to: input, eventHandler: eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: DataFrame, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func update(_ transformer: inout PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: DataFrame, eventHandler: EventHandler? = nil) async throws {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update(_ transformer: inout PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableTabularEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingSupervisedTabularEstimator<Preprocessor, Estimator>: SupervisedTabularEstimator where Preprocessor: TabularTransformer, Estimator: SupervisedTabularEstimator {
    public typealias Transformer = ComposedTabularTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public typealias Annotation = Estimator.Annotation
    public var preprocessor: Preprocessor
    public var estimator: Estimator

    public var annotationColumnID: ColumnID<Estimator.Annotation> {
        get { estimator.annotationColumnID }
        set { estimator.annotationColumnID = newValue }
    }

    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed(from input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await preprocessor.applied(to: input, eventHandler: eventHandler)
    }

    public func fitted(toPreprocessed preprocessedInput: DataFrame, validateOn preprocessedValidation: DataFrame?, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        let v: DataFrame? = validation == nil ? nil : try await preprocessed(from: validation!, eventHandler: eventHandler)
        return try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: v, eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingSupervisedTabularEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>: UpdatableSupervisedTabularEstimator where Preprocessor: TabularTransformer, Estimator: UpdatableSupervisedTabularEstimator {
    public typealias Transformer = ComposedTabularTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public typealias Annotation = Estimator.Annotation
    public var preprocessor: Preprocessor
    public var estimator: Estimator

    public var annotationColumnID: ColumnID<Estimator.Annotation> {
        get { estimator.annotationColumnID }
        set { estimator.annotationColumnID = newValue }
    }

    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func makeTransformer() -> PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, estimator.makeTransformer())
    }

    public func preprocessed(from input: DataFrame, eventHandler: EventHandler? = nil) async throws -> DataFrame {
        try await preprocessor.applied(to: input, eventHandler: eventHandler)
    }

    public func fitted(toPreprocessed preprocessedInput: DataFrame, validateOn preprocessedValidation: DataFrame?, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        let v: DataFrame? = validation == nil ? nil : try await preprocessed(from: validation!, eventHandler: eventHandler)
        return try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: v, eventHandler: eventHandler)
    }

    public func update(_ transformer: inout PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: DataFrame, eventHandler: EventHandler? = nil) async throws {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update(_ transformer: inout PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedTabularEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTabularTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableSupervisedTabularEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

// MARK: - adaptadores

public struct TransformerToEstimatorAdaptor<Transformer>: Estimator where Transformer: CreateMLComponents.Transformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }
    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> Transformer where S: Sequence, Transformer.Input == S.Element { transformer }
    /// transformador fixo: não há parâmetros aprendidos para gravar
    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TransformerToEstimatorAdaptor: Sendable where Transformer: Sendable {}

public struct TransformerToUpdatableEstimatorAdaptor<Transformer>: UpdatableEstimator where Transformer: CreateMLComponents.Transformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }
    public func makeTransformer() -> Transformer { transformer }
    public func fitted<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> Transformer where S: Sequence, Transformer.Input == S.Element { transformer }
    /// transformador fixo: atualizar não muda nada
    public func update<InputSequence>(_ transformer: inout Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Transformer.Input == InputSequence.Element {}
    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
    public func encodeWithOptimizer(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TransformerToUpdatableEstimatorAdaptor: Sendable where Transformer: Sendable {}

public struct TabularTransformerToEstimatorAdaptor<Transformer>: TabularEstimator where Transformer: TabularTransformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }
    public func fitted(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> Transformer { transformer }
    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TabularTransformerToEstimatorAdaptor: Sendable where Transformer: Sendable {}

public struct TabularTransformerToUpdatableEstimatorAdaptor<Transformer>: UpdatableTabularEstimator where Transformer: TabularTransformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }
    public func makeTransformer() -> Transformer { transformer }
    public func fitted(to input: DataFrame, eventHandler: EventHandler? = nil) async throws -> Transformer { transformer }
    public func update(_ transformer: inout Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {}
    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
    public func encodeWithOptimizer(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TabularTransformerToUpdatableEstimatorAdaptor: Sendable where Transformer: Sendable {}

public struct EstimatorToSupervisedAdaptor<Estimator, Annotation>: SupervisedEstimator where Estimator: CreateMLComponents.Estimator, Annotation: Equatable {
    public typealias Transformer = Estimator.Transformer
    public let estimator: Estimator
    public init(_ estimator: Estimator) { self.estimator = estimator }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> EstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where Input: Sequence, Input.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    /// o estimador interno não usa anotações nem validação
    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> EstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation>, Validation.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func encode(_ transformer: EstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> EstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decode(from: &decoder)
    }
}

extension EstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable, Annotation: Sendable {}

public struct UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>: UpdatableSupervisedEstimator where Estimator: UpdatableEstimator, Annotation: Equatable {
    public typealias Transformer = Estimator.Transformer
    public let estimator: Estimator
    public init(_ estimator: Estimator) { self.estimator = estimator }

    public func makeTransformer() -> Estimator.Transformer { estimator.makeTransformer() }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where Input: Sequence, Input.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation>, Validation.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout Estimator.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.update(&transformer, with: input.map(\.feature), eventHandler: eventHandler)
    }

    public func update<InputSequence, Validation>(_ transformer: inout Estimator.Transformer, with input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Validation: Sequence, InputSequence.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation>, Validation.Element == AnnotatedFeature<Estimator.Transformer.Input, Annotation> {
        try await estimator.update(&transformer, with: input.map(\.feature), eventHandler: eventHandler)
    }

    public func encode(_ transformer: UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decode(from: &decoder)
    }

    public func encodeWithOptimizer(_ transformer: UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> UpdatableEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decodeWithOptimizer(from: &decoder)
    }
}

extension UpdatableEstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable, Annotation: Sendable {}

public struct TabularEstimatorToSupervisedAdaptor<Estimator, Annotation>: SupervisedTabularEstimator where Estimator: TabularEstimator {
    public typealias Transformer = Estimator.Transformer
    public var annotationColumnID: ColumnID<Annotation>
    public let estimator: Estimator
    public init(_ estimator: Estimator, annotationColumnID: ColumnID<Annotation>) {
        self.estimator = estimator
        self.annotationColumnID = annotationColumnID
    }

    /// o estimador interno não é supervisionado: a coluna de anotação e a validação ficam de fora do ajuste
    public func fitted(to input: DataFrame, validateOn validation: DataFrame? = nil, eventHandler: EventHandler? = nil) async throws -> Estimator.Transformer {
        try await estimator.fitted(to: input, eventHandler: eventHandler)
    }

    public func encode(_ transformer: Estimator.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> Estimator.Transformer {
        try estimator.decode(from: &decoder)
    }
}

extension TabularEstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable, Annotation: Sendable {}

public struct UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>: UpdatableSupervisedTabularEstimator where Estimator: UpdatableTabularEstimator, Annotation: Equatable {
    public typealias Transformer = Estimator.Transformer
    public var annotationColumnID: ColumnID<Annotation>
    public let estimator: Estimator
    public init(_ estimator: Estimator, annotationColumnID: ColumnID<Annotation>) {
        self.estimator = estimator
        self.annotationColumnID = annotationColumnID
    }

    public func makeTransformer() -> Estimator.Transformer { estimator.makeTransformer() }

    public func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler? = nil) async throws -> UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try await estimator.fitted(to: input, eventHandler: eventHandler)
    }

    public func update(_ transformer: inout UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, with input: DataFrame, eventHandler: EventHandler? = nil) async throws {
        try await estimator.update(&transformer, with: input, eventHandler: eventHandler)
    }

    public func encode(_ transformer: UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decode(from: &decoder)
    }

    public func encodeWithOptimizer(_ transformer: UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> UpdatableTabularEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decodeWithOptimizer(from: &decoder)
    }
}

extension UpdatableTabularEstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable, Annotation: Sendable {}

extension Estimator {
    public func adaptedAsSupervised<Annotation>(annotationType: Annotation.Type = Annotation.self) -> EstimatorToSupervisedAdaptor<Self, Annotation> where Annotation: Equatable {
        EstimatorToSupervisedAdaptor(self)
    }

    public func adaptedAsTemporal() -> EstimatorToTemporalAdaptor<Self> { EstimatorToTemporalAdaptor(self) }
}

extension UpdatableEstimator {
    public func adaptedAsSupervised<Annotation>(annotationType: Annotation.Type = Annotation.self) -> UpdatableEstimatorToSupervisedAdaptor<Self, Annotation> where Annotation: Equatable {
        UpdatableEstimatorToSupervisedAdaptor(self)
    }

    public func adaptedAsTemporal() -> UpdatableEstimatorToTemporalAdaptor<Self> { UpdatableEstimatorToTemporalAdaptor(self) }
}

extension SupervisedEstimator where Self.Annotation: Sendable {
    public func adaptedAsTemporal() -> SupervisedEstimatorToTemporalAdaptor<Self> { SupervisedEstimatorToTemporalAdaptor(self) }
}

extension UpdatableSupervisedEstimator where Self.Annotation: Sendable {
    public func adaptedAsTemporal() -> UpdatableSupervisedEstimatorToTemporalAdaptor<Self> { UpdatableSupervisedEstimatorToTemporalAdaptor(self) }
}

extension TabularEstimator {
    public func adaptedAsSupervised<Annotation>(annotationColumnID: ColumnID<Annotation>) -> TabularEstimatorToSupervisedAdaptor<Self, Annotation> {
        TabularEstimatorToSupervisedAdaptor(self, annotationColumnID: annotationColumnID)
    }
}

extension UpdatableTabularEstimator {
    public func adaptedAsSupervised<Annotation>(annotationColumnID: ColumnID<Annotation>) -> UpdatableTabularEstimatorToSupervisedAdaptor<Self, Annotation> where Annotation: Equatable {
        UpdatableTabularEstimatorToSupervisedAdaptor(self, annotationColumnID: annotationColumnID)
    }
}

extension Transformer {
    public func adaptedAsEstimator() -> TransformerToEstimatorAdaptor<Self> { TransformerToEstimatorAdaptor(self) }
    public func adaptedAsUpdatableEstimator() -> TransformerToUpdatableEstimatorAdaptor<Self> { TransformerToUpdatableEstimatorAdaptor(self) }
    @_disfavoredOverload public func adaptedAsTemporal() -> TransformerToTemporalAdaptor<Self> { TransformerToTemporalAdaptor(self) }
    @preconcurrency public func adaptedAsTemporal() -> TemporalAdaptor<Self> where Self: Sendable { TemporalAdaptor(self) }
}

extension TabularTransformer {
    public func adaptedAsEstimator() -> TabularTransformerToEstimatorAdaptor<Self> { TabularTransformerToEstimatorAdaptor(self) }
    public func adaptedAsUpdatableEstimator() -> TabularTransformerToUpdatableEstimatorAdaptor<Self> { TabularTransformerToUpdatableEstimatorAdaptor(self) }
}

// MARK: - exportação para Core ML

/// O mOS não tem o gravador de pacotes do Core ML (.mlpackage): como no macOS para um pipeline sem representação em
/// Core ML, a exportação lança SerializationError.notRepresentableAsCoreML.
internal func _cmlcExporta(_ t: Any, _ url: URL) throws -> Never {
    throw SerializationError.notRepresentableAsCoreML(debugDescription: "\(type(of: t)) can't be exported to \(url.lastPathComponent): no Core ML model writer is available.")
}

extension Transformer {
    public func export(to url: URL) throws { try _cmlcExporta(self, url) }
    public func export(to url: URL, metadata: ModelMetadata) throws { try _cmlcExporta(self, url) }
}

extension TabularTransformer {
    public func export(to url: URL) throws { try _cmlcExporta(self, url) }
    public func export(to url: URL, metadata: ModelMetadata) throws { try _cmlcExporta(self, url) }
}

extension TemporalTransformer {
    public func export(to url: URL) throws { try _cmlcExporta(self, url) }
    public func export(to url: URL, metadata: ModelMetadata) throws { try _cmlcExporta(self, url) }
}

// MARK: - transformadores de closures (resultados opacos)

internal struct _CMLCTransformador<I, O>: Transformer {
    let f: (I, EventHandler?) async throws -> O
    func applied(to input: I, eventHandler: EventHandler?) async throws -> O { try await f(input, eventHandler) }
}

extension Transformer {
    public func appending<Other, Annotation>(_ other: Other) -> some Transformer<AnnotatedFeature<Self.Input, Annotation>, Other.Output> where Other: Transformer, Other.Input == AnnotatedFeature<Self.Output, Annotation> {
        _CMLCTransformador<AnnotatedFeature<Input, Annotation>, Other.Output> { x, h in
            try await other.applied(to: AnnotatedFeature(feature: try await self.applied(to: x.feature, eventHandler: h), annotation: x.annotation), eventHandler: h)
        }
    }

    public func appending<Other, Annotation>(_ other: Other) -> some Transformer<Self.Input, AnnotatedFeature<Other.Output, Annotation>> where Other: Transformer, Self.Output == AnnotatedFeature<Other.Input, Annotation> {
        _CMLCTransformador<Input, AnnotatedFeature<Other.Output, Annotation>> { x, h in
            let m = try await self.applied(to: x, eventHandler: h)
            return AnnotatedFeature(feature: try await other.applied(to: m.feature, eventHandler: h), annotation: m.annotation)
        }
    }

    public func appending<Other, Annotation>(_ other: Other) -> some Transformer<AnnotatedPrediction<Self.Input, Annotation>, Other.Output> where Other: Transformer, Other.Input == AnnotatedPrediction<Self.Output, Annotation> {
        _CMLCTransformador<AnnotatedPrediction<Input, Annotation>, Other.Output> { x, h in
            try await other.applied(to: AnnotatedPrediction(prediction: try await self.applied(to: x.prediction, eventHandler: h), annotation: x.annotation), eventHandler: h)
        }
    }

    public func appending<Other, Annotation>(_ other: Other) -> some Transformer<Self.Input, AnnotatedPrediction<Other.Output, Annotation>> where Other: Transformer, Self.Output == AnnotatedPrediction<Other.Input, Annotation> {
        _CMLCTransformador<Input, AnnotatedPrediction<Other.Output, Annotation>> { x, h in
            let m = try await self.applied(to: x, eventHandler: h)
            return AnnotatedPrediction(prediction: try await other.applied(to: m.prediction, eventHandler: h), annotation: m.annotation)
        }
    }

    public func adaptedAsAnnotatedFeatureTransformer<Annotation>(annotationType: Annotation.Type = Annotation.self) -> some Transformer<AnnotatedFeature<Self.Input, Annotation>, AnnotatedFeature<Self.Output, Annotation>> {
        _CMLCTransformador<AnnotatedFeature<Input, Annotation>, AnnotatedFeature<Output, Annotation>> { x, h in
            AnnotatedFeature(feature: try await self.applied(to: x.feature, eventHandler: h), annotation: x.annotation)
        }
    }

    public func adaptedAsAnnotatedPredictionTransformer<Annotation>(annotationType: Annotation.Type = Annotation.self) -> some Transformer<AnnotatedPrediction<Self.Input, Annotation>, AnnotatedPrediction<Self.Output, Annotation>> {
        _CMLCTransformador<AnnotatedPrediction<Input, Annotation>, AnnotatedPrediction<Output, Annotation>> { x, h in
            AnnotatedPrediction(prediction: try await self.applied(to: x.prediction, eventHandler: h), annotation: x.annotation)
        }
    }
}

// MARK: - estimadores de closures (resultados opacos)

internal typealias _CMLCEnc<T> = (T, inout any EstimatorEncoder) throws -> Void
internal typealias _CMLCDec<T> = (inout any EstimatorDecoder) throws -> T

/// etapa supervisionada genérica por item: ajusta com (treino, validação), atualiza, grava e lê
internal struct _CMLCEtapa<T: Transformer, A> {
    var ajusta: ([AnnotatedFeature<T.Input, A>], [AnnotatedFeature<T.Input, A>]?, EventHandler?) async throws -> T
    var cria: (() -> T)?
    var atualiza: ((inout T, [AnnotatedFeature<T.Input, A>], EventHandler?) async throws -> Void)?
    var grava: _CMLCEnc<T>
    var le: _CMLCDec<T>
    var gravaOtim: _CMLCEnc<T>?
    var leOtim: _CMLCDec<T>?
}

internal func _cmlcEtapaTrans<T: Transformer, A>(_ t: T) -> _CMLCEtapa<T, A> {
    _CMLCEtapa(ajusta: { _, _, _ in t }, cria: { t }, atualiza: { _, _, _ in }, grava: { _, _ in }, le: { _ in t }, gravaOtim: { _, _ in }, leOtim: { _ in t })
}

internal func _cmlcEtapaEst<E: Estimator, A>(_ e: E) -> _CMLCEtapa<E.Transformer, A> {
    _CMLCEtapa(ajusta: { x, _, h in try await e.fitted(to: x.map(\.feature), eventHandler: h) }, cria: nil, atualiza: nil,
               grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcEtapaEstAtu<E: UpdatableEstimator, A>(_ e: E) -> _CMLCEtapa<E.Transformer, A> {
    _CMLCEtapa(ajusta: { x, _, h in try await e.fitted(to: x.map(\.feature), eventHandler: h) }, cria: { e.makeTransformer() },
               atualiza: { t, x, h in try await e.update(&t, with: x.map(\.feature), eventHandler: h) },
               grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
               gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

internal func _cmlcEtapaSup<E: SupervisedEstimator>(_ e: E) -> _CMLCEtapa<E.Transformer, E.Annotation> {
    _CMLCEtapa(ajusta: { x, v, h in v == nil ? try await e.fitted(to: x, eventHandler: h) : try await e.fitted(to: x, validateOn: v!, eventHandler: h) },
               cria: nil, atualiza: nil, grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcEtapaSupAtu<E: UpdatableSupervisedEstimator>(_ e: E) -> _CMLCEtapa<E.Transformer, E.Annotation> {
    _CMLCEtapa(ajusta: { x, v, h in v == nil ? try await e.fitted(to: x, eventHandler: h) : try await e.fitted(to: x, validateOn: v!, eventHandler: h) },
               cria: { e.makeTransformer() }, atualiza: { t, x, h in try await e.update(&t, with: x, eventHandler: h) },
               grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
               gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

/// a primeira etapa ajustada transforma o treino (e a validação) que a segunda recebe
internal func _cmlcCompoe<T1: Transformer, T2: Transformer, A>(_ a: _CMLCEtapa<T1, A>, _ b: _CMLCEtapa<T2, A>) -> _CMLCEtapa<ComposedTransformer<T1, T2>, A> where T1.Output == T2.Input {
    var r = _CMLCEtapa<ComposedTransformer<T1, T2>, A>(
        ajusta: { x, v, h in
            let ta = try await a.ajusta(x, v, h)
            let mx = try await _cmlcAplicaAnotado(ta, x, h)
            let mv: [AnnotatedFeature<T2.Input, A>]? = v == nil ? nil : try await _cmlcAplicaAnotado(ta, v!, h)
            return ComposedTransformer(ta, try await b.ajusta(mx, mv, h))
        },
        cria: nil, atualiza: nil,
        grava: { t, e in
            try a.grava(t.inner, &e)
            try b.grava(t.outer, &e)
        },
        le: { d in ComposedTransformer(try a.le(&d), try b.le(&d)) },
        gravaOtim: nil, leOtim: nil)
    if let ca = a.cria, let cb = b.cria, let ua = a.atualiza, let ub = b.atualiza, let ga = a.gravaOtim, let gb = b.gravaOtim, let la = a.leOtim, let lb = b.leOtim {
        r.cria = { ComposedTransformer(ca(), cb()) }
        r.atualiza = { t, x, h in
            try await ua(&t.inner, x, h)
            try await ub(&t.outer, try await _cmlcAplicaAnotado(t.inner, x, h), h)
        }
        r.gravaOtim = { t, e in
            try ga(t.inner, &e)
            try gb(t.outer, &e)
        }
        r.leOtim = { d in ComposedTransformer(try la(&d), try lb(&d)) }
    }
    return r
}

/// anotação usada pelas etapas não supervisionadas
internal struct _CMLCSemAnotacao: Equatable, Sendable {}

internal func _cmlcSemAnotacao<I>(_ x: [I]) -> [AnnotatedFeature<I, _CMLCSemAnotacao>] { x.map { AnnotatedFeature(feature: $0, annotation: _CMLCSemAnotacao()) } }

internal struct _CMLCEstimador<T: Transformer>: Estimator {
    let etapa: _CMLCEtapa<T, _CMLCSemAnotacao>
    func fitted<S>(to input: S, eventHandler: EventHandler?) async throws -> T where S: Sequence, S.Element == T.Input {
        try await etapa.ajusta(_cmlcSemAnotacao(Array(input)), nil, eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCEstimadorAtu<T: Transformer>: UpdatableEstimator {
    let etapa: _CMLCEtapa<T, _CMLCSemAnotacao>
    func fitted<S>(to input: S, eventHandler: EventHandler?) async throws -> T where S: Sequence, S.Element == T.Input {
        try await etapa.ajusta(_cmlcSemAnotacao(Array(input)), nil, eventHandler)
    }
    func makeTransformer() -> T { etapa.cria!() }
    func update<InputSequence>(_ transformer: inout T, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element == T.Input {
        try await etapa.atualiza!(&transformer, _cmlcSemAnotacao(Array(input)), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

internal struct _CMLCSupervisionado<T: Transformer, A: Equatable>: SupervisedEstimator {
    typealias Annotation = A
    let etapa: _CMLCEtapa<T, A>
    func fitted<Input>(to input: Input, eventHandler: EventHandler?) async throws -> T where Input: Sequence, Input.Element == AnnotatedFeature<T.Input, A> {
        try await etapa.ajusta(Array(input), nil, eventHandler)
    }
    func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> T where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<T.Input, A>, Validation.Element == AnnotatedFeature<T.Input, A> {
        try await etapa.ajusta(Array(input), Array(validation), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCSupervisionadoAtu<T: Transformer, A: Equatable>: UpdatableSupervisedEstimator {
    typealias Annotation = A
    let etapa: _CMLCEtapa<T, A>
    func fitted<Input>(to input: Input, eventHandler: EventHandler?) async throws -> T where Input: Sequence, Input.Element == AnnotatedFeature<T.Input, A> {
        try await etapa.ajusta(Array(input), nil, eventHandler)
    }
    func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> T where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<T.Input, A>, Validation.Element == AnnotatedFeature<T.Input, A> {
        try await etapa.ajusta(Array(input), Array(validation), eventHandler)
    }
    func makeTransformer() -> T { etapa.cria!() }
    func update<InputSequence>(_ transformer: inout T, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<T.Input, A> {
        try await etapa.atualiza!(&transformer, Array(input), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

extension Transformer {
    public func appending<Other>(_ other: Other) -> ComposedTransformer<Self, Other> where Other: Transformer, Self.Output == Other.Input {
        ComposedTransformer(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingEstimator<Self, Other> where Other: Estimator, Self.Output == Other.Transformer.Input {
        PreprocessingEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableEstimator<Self, Other> where Other: UpdatableEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingSupervisedEstimator<Self, Other> where Other: SupervisedEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingSupervisedEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableSupervisedEstimator<Self, Other> where Other: UpdatableSupervisedEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableSupervisedEstimator(self, other)
    }
}

extension Estimator {
    public func appending<Other>(_ other: Other) -> some Estimator<ComposedTransformer<Self.Transformer, Other>> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimador(etapa: _cmlcCompoe(_cmlcEtapaEst(self), _cmlcEtapaTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some Estimator<ComposedTransformer<Self.Transformer, Other.Transformer>> where Other: Estimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimador(etapa: _cmlcCompoe(_cmlcEtapaEst(self), _cmlcEtapaEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: SupervisedEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionado(etapa: _cmlcCompoe(_cmlcEtapaEst(self), _cmlcEtapaSup(other)))
    }
}

extension UpdatableEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableEstimator<ComposedTransformer<Self.Transformer, Other>> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorAtu(etapa: _cmlcCompoe(_cmlcEtapaEstAtu(self), _cmlcEtapaTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>> where Other: UpdatableEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorAtu(etapa: _cmlcCompoe(_cmlcEtapaEstAtu(self), _cmlcEtapaEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: UpdatableSupervisedEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoAtu(etapa: _cmlcCompoe(_cmlcEtapaEstAtu(self), _cmlcEtapaSupAtu(other)))
    }
}

extension SupervisedEstimator {
    public func appending<Other>(_ other: Other) -> some SupervisedEstimator<ComposedTransformer<Self.Transformer, Other>, Self.Annotation> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionado(etapa: _cmlcCompoe(_cmlcEtapaSup(self), _cmlcEtapaTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: Estimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionado(etapa: _cmlcCompoe(_cmlcEtapaSup(self), _cmlcEtapaEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: SupervisedEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionado(etapa: _cmlcCompoe(_cmlcEtapaSup(self), _cmlcEtapaSup(other)))
    }
}

extension UpdatableSupervisedEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedEstimator<ComposedTransformer<Self.Transformer, Other>, Self.Annotation> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoAtu(etapa: _cmlcCompoe(_cmlcEtapaSupAtu(self), _cmlcEtapaTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoAtu(etapa: _cmlcCompoe(_cmlcEtapaSupAtu(self), _cmlcEtapaEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedEstimator<ComposedTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableSupervisedEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoAtu(etapa: _cmlcCompoe(_cmlcEtapaSupAtu(self), _cmlcEtapaSupAtu(other)))
    }
}

// MARK: - estimadores tabulares de closures

internal struct _CMLCEtapaTab<T: TabularTransformer, A> {
    var ajusta: (ColumnID<A>?, DataFrame, DataFrame?, EventHandler?) async throws -> T
    var cria: (() -> T)?
    var atualiza: ((ColumnID<A>?, inout T, DataFrame, EventHandler?) async throws -> Void)?
    var grava: _CMLCEnc<T>
    var le: _CMLCDec<T>
    var gravaOtim: _CMLCEnc<T>?
    var leOtim: _CMLCDec<T>?
}

internal func _cmlcTabTrans<T: TabularTransformer, A>(_ t: T) -> _CMLCEtapaTab<T, A> {
    _CMLCEtapaTab(ajusta: { _, _, _, _ in t }, cria: { t }, atualiza: { _, _, _, _ in }, grava: { _, _ in }, le: { _ in t }, gravaOtim: { _, _ in }, leOtim: { _ in t })
}

internal func _cmlcTabEst<E: TabularEstimator, A>(_ e: E) -> _CMLCEtapaTab<E.Transformer, A> {
    _CMLCEtapaTab(ajusta: { _, x, _, h in try await e.fitted(to: x, eventHandler: h) }, cria: nil, atualiza: nil,
                  grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcTabEstAtu<E: UpdatableTabularEstimator, A>(_ e: E) -> _CMLCEtapaTab<E.Transformer, A> {
    _CMLCEtapaTab(ajusta: { _, x, _, h in try await e.fitted(to: x, eventHandler: h) }, cria: { e.makeTransformer() },
                  atualiza: { _, t, x, h in try await e.update(&t, with: x, eventHandler: h) },
                  grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
                  gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

/// a coluna de anotação pedida pelo pipeline vale para a etapa supervisionada
internal func _cmlcTabSup<E: SupervisedTabularEstimator>(_ e: E) -> _CMLCEtapaTab<E.Transformer, E.Annotation> {
    _CMLCEtapaTab(ajusta: { id, x, v, h in
        var e2 = e
        if let id { e2.annotationColumnID = id }
        return try await e2.fitted(to: x, validateOn: v, eventHandler: h)
    }, cria: nil, atualiza: nil, grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcTabSupAtu<E: UpdatableSupervisedTabularEstimator>(_ e: E) -> _CMLCEtapaTab<E.Transformer, E.Annotation> {
    _CMLCEtapaTab(ajusta: { id, x, v, h in
        var e2 = e
        if let id { e2.annotationColumnID = id }
        return try await e2.fitted(to: x, validateOn: v, eventHandler: h)
    }, cria: { e.makeTransformer() }, atualiza: { id, t, x, h in
        var e2 = e
        if let id { e2.annotationColumnID = id }
        try await e2.update(&t, with: x, eventHandler: h)
    }, grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
    gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

internal func _cmlcCompoeTab<T1: TabularTransformer, T2: TabularTransformer, A>(_ a: _CMLCEtapaTab<T1, A>, _ b: _CMLCEtapaTab<T2, A>) -> _CMLCEtapaTab<ComposedTabularTransformer<T1, T2>, A> {
    var r = _CMLCEtapaTab<ComposedTabularTransformer<T1, T2>, A>(
        ajusta: { id, x, v, h in
            let ta = try await a.ajusta(id, x, v, h)
            let mx = try await ta.applied(to: x, eventHandler: h)
            let mv: DataFrame? = v == nil ? nil : try await ta.applied(to: v!, eventHandler: h)
            return ComposedTabularTransformer(ta, try await b.ajusta(id, mx, mv, h))
        },
        cria: nil, atualiza: nil,
        grava: { t, e in
            try a.grava(t.inner, &e)
            try b.grava(t.outer, &e)
        },
        le: { d in ComposedTabularTransformer(try a.le(&d), try b.le(&d)) },
        gravaOtim: nil, leOtim: nil)
    if let ca = a.cria, let cb = b.cria, let ua = a.atualiza, let ub = b.atualiza, let ga = a.gravaOtim, let gb = b.gravaOtim, let la = a.leOtim, let lb = b.leOtim {
        r.cria = { ComposedTabularTransformer(ca(), cb()) }
        r.atualiza = { id, t, x, h in
            try await ua(id, &t.inner, x, h)
            try await ub(id, &t.outer, try await t.inner.applied(to: x, eventHandler: h), h)
        }
        r.gravaOtim = { t, e in
            try ga(t.inner, &e)
            try gb(t.outer, &e)
        }
        r.leOtim = { d in ComposedTabularTransformer(try la(&d), try lb(&d)) }
    }
    return r
}

internal struct _CMLCEstimadorTab<T: TabularTransformer>: TabularEstimator {
    let etapa: _CMLCEtapaTab<T, Never>
    func fitted(to input: DataFrame, eventHandler: EventHandler?) async throws -> T { try await etapa.ajusta(nil, input, nil, eventHandler) }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCEstimadorTabAtu<T: TabularTransformer>: UpdatableTabularEstimator {
    let etapa: _CMLCEtapaTab<T, Never>
    func fitted(to input: DataFrame, eventHandler: EventHandler?) async throws -> T { try await etapa.ajusta(nil, input, nil, eventHandler) }
    func makeTransformer() -> T { etapa.cria!() }
    func update(_ transformer: inout T, with input: DataFrame, eventHandler: EventHandler?) async throws { try await etapa.atualiza!(nil, &transformer, input, eventHandler) }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

internal struct _CMLCSupervisionadoTab<T: TabularTransformer, A>: SupervisedTabularEstimator {
    typealias Annotation = A
    var annotationColumnID: ColumnID<A>
    let etapa: _CMLCEtapaTab<T, A>
    func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler?) async throws -> T {
        try await etapa.ajusta(annotationColumnID, input, validation, eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCSupervisionadoTabAtu<T: TabularTransformer, A>: UpdatableSupervisedTabularEstimator {
    typealias Annotation = A
    var annotationColumnID: ColumnID<A>
    let etapa: _CMLCEtapaTab<T, A>
    func fitted(to input: DataFrame, validateOn validation: DataFrame?, eventHandler: EventHandler?) async throws -> T {
        try await etapa.ajusta(annotationColumnID, input, validation, eventHandler)
    }
    func makeTransformer() -> T { etapa.cria!() }
    func update(_ transformer: inout T, with input: DataFrame, eventHandler: EventHandler?) async throws {
        try await etapa.atualiza!(annotationColumnID, &transformer, input, eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

extension TabularTransformer {
    public func appending<Other>(_ other: Other) -> ComposedTabularTransformer<Self, Other> where Other: TabularTransformer {
        ComposedTabularTransformer(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingTabularEstimator<Self, Other> where Other: TabularEstimator {
        PreprocessingTabularEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableTabularEstimator<Self, Other> where Other: UpdatableTabularEstimator {
        PreprocessingUpdatableTabularEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingSupervisedTabularEstimator<Self, Other> where Other: SupervisedTabularEstimator {
        PreprocessingSupervisedTabularEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableSupervisedTabularEstimator<Self, Other> where Other: UpdatableSupervisedTabularEstimator {
        PreprocessingUpdatableSupervisedTabularEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> some TabularEstimator<ComposedTabularTransformer<Self, Other.Transformer>> where Other: TabularEstimator {
        _CMLCEstimadorTab(etapa: _cmlcCompoeTab(_cmlcTabTrans(self), _cmlcTabEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTabularEstimator<ComposedTabularTransformer<Self, Other.Transformer>, Other.Annotation> where Other: SupervisedTabularEstimator {
        _CMLCSupervisionadoTab(annotationColumnID: other.annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabTrans(self), _cmlcTabSup(other)))
    }
}

extension TabularEstimator {
    public func appending<Other>(_ other: Other) -> some TabularEstimator<ComposedTabularTransformer<Self.Transformer, Other>> where Other: TabularTransformer {
        _CMLCEstimadorTab(etapa: _cmlcCompoeTab(_cmlcTabEst(self), _cmlcTabTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some TabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>> where Other: TabularEstimator {
        _CMLCEstimadorTab(etapa: _cmlcCompoeTab(_cmlcTabEst(self), _cmlcTabEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: SupervisedTabularEstimator {
        _CMLCSupervisionadoTab(annotationColumnID: other.annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabEst(self), _cmlcTabSup(other)))
    }
}

extension UpdatableTabularEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other>> where Other: TabularTransformer {
        _CMLCEstimadorTabAtu(etapa: _cmlcCompoeTab(_cmlcTabEstAtu(self), _cmlcTabTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>> where Other: UpdatableTabularEstimator {
        _CMLCEstimadorTabAtu(etapa: _cmlcCompoeTab(_cmlcTabEstAtu(self), _cmlcTabEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: UpdatableSupervisedTabularEstimator, Other.Annotation: Equatable {
        _CMLCSupervisionadoTabAtu(annotationColumnID: other.annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabEstAtu(self), _cmlcTabSupAtu(other)))
    }
}

extension SupervisedTabularEstimator {
    public func appending<Other>(_ other: Other) -> some SupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other>, Self.Annotation> where Other: TabularTransformer {
        _CMLCSupervisionadoTab(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSup(self), _cmlcTabTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: TabularEstimator {
        _CMLCSupervisionadoTab(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSup(self), _cmlcTabEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: SupervisedTabularEstimator, Self.Annotation == Other.Annotation {
        _CMLCSupervisionadoTab(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSup(self), _cmlcTabSup(other)))
    }
}

extension UpdatableSupervisedTabularEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other>, Self.Annotation> where Other: TabularTransformer, Self.Annotation: Equatable {
        _CMLCSupervisionadoTabAtu(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSupAtu(self), _cmlcTabTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableTabularEstimator, Self.Annotation: Equatable {
        _CMLCSupervisionadoTabAtu(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSupAtu(self), _cmlcTabEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTabularEstimator<ComposedTabularTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableSupervisedTabularEstimator, Self.Annotation == Other.Annotation {
        _CMLCSupervisionadoTabAtu(annotationColumnID: annotationColumnID, etapa: _cmlcCompoeTab(_cmlcTabSupAtu(self), _cmlcTabSupAtu(other)))
    }
}
