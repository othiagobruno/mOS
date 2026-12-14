// mOS — overlay Swift do CreateMLComponents: a parte temporal. TemporalSequence/TemporalFeature, os identificadores
// de segmento, as sequências apagadas (AnyTemporalSequence) e pré-processadas, os protocolos TemporalTransformer e
// Temporal*Estimator, os adaptadores entre o mundo por item e o temporal, as composições e os transformadores
// SlidingWindowTransformer e Downsampler. As sequências são assíncronas e preguiçosas: cada elemento é calculado
// quando o iterador pede. Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import TabularData

// MARK: - TemporalSequence e afins

public protocol TemporalSequence<Feature>: AsyncSequence {
    associatedtype Feature where Self.Element == TemporalFeature<Self.Feature>
    var count: Int? { get }
}

public struct TemporalSegmentIdentifier: Hashable, Sendable {
    public var source: String
    public var range: Range<Int>
    public var timescale: Int

    public var rangeInSeconds: Range<TimeInterval> {
        let t = Double(Swift.max(timescale, 1))
        return (Double(range.lowerBound) / t)..<(Double(range.upperBound) / t)
    }

    public var durationInSeconds: TimeInterval { Double(range.count) / Double(Swift.max(timescale, 1)) }

    public init(source: String, range: Range<Int>, timescale: Int) {
        self.source = source
        self.range = range
        self.timescale = timescale
    }
}

extension TemporalSegmentIdentifier: Codable {
    private enum _Chaves: String, CodingKey { case source, start, end, timescale }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(source, forKey: .source)
        try c.encode(range.lowerBound, forKey: .start)
        try c.encode(range.upperBound, forKey: .end)
        try c.encode(timescale, forKey: .timescale)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        source = try c.decode(String.self, forKey: .source)
        let a = try c.decode(Int.self, forKey: .start), b = try c.decode(Int.self, forKey: .end)
        guard a <= b else { throw DecodingError.dataCorruptedError(forKey: .end, in: c, debugDescription: "Range end precedes start.") }
        range = a..<b
        timescale = try c.decode(Int.self, forKey: .timescale)
    }
}

public struct TemporalFeature<Feature>: Identifiable {
    public var id: TemporalSegmentIdentifier
    public var feature: Feature
    public init(id: TemporalSegmentIdentifier, feature: Feature) {
        self.id = id
        self.feature = feature
    }
    public typealias ID = TemporalSegmentIdentifier
}

extension TemporalFeature: Equatable where Feature: Equatable {
    public static func == (a: TemporalFeature<Feature>, b: TemporalFeature<Feature>) -> Bool { a.id == b.id && a.feature == b.feature }
}

extension TemporalFeature: Hashable where Feature: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(id)
        hasher.combine(feature)
    }
}

internal enum _CMLCChavesTF: String, CodingKey { case id, feature }

extension TemporalFeature: Encodable where Feature: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesTF.self)
        try c.encode(id, forKey: .id)
        try c.encode(feature, forKey: .feature)
    }
}

extension TemporalFeature: Decodable where Feature: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesTF.self)
        id = try c.decode(TemporalSegmentIdentifier.self, forKey: .id)
        feature = try c.decode(Feature.self, forKey: .feature)
    }
}

extension TemporalFeature: Sendable where Feature: Sendable {}

public struct TemporalFileSegment {
    public var url: URL
    public var range: Range<TimeInterval>
    public init(url: URL, range: Range<TimeInterval>) {
        self.url = url
        self.range = range
    }
}

extension TemporalFileSegment: Sendable {}

extension TemporalFileSegment: Equatable {
    public static func == (a: TemporalFileSegment, b: TemporalFileSegment) -> Bool { a.url == b.url && a.range == b.range }
}

extension TemporalFileSegment: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(url)
        hasher.combine(range.lowerBound)
        hasher.combine(range.upperBound)
    }
}

internal enum _CMLCChavesSeg: String, CodingKey { case url, start, end }

extension TemporalFileSegment: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesSeg.self)
        try c.encode(url, forKey: .url)
        try c.encode(range.lowerBound, forKey: .start)
        try c.encode(range.upperBound, forKey: .end)
    }
}

extension TemporalFileSegment: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesSeg.self)
        url = try c.decode(URL.self, forKey: .url)
        let a = try c.decode(Double.self, forKey: .start), b = try c.decode(Double.self, forKey: .end)
        guard a <= b else { throw DecodingError.dataCorruptedError(forKey: .end, in: c, debugDescription: "Range end precedes start.") }
        range = a..<b
    }
}

// MARK: - sequências apagadas

/// caixa de referência para um iterador assíncrono qualquer (o iterador apagado é uma struct imutável)
internal final class _CMLCCaixaIterador<Element>: @unchecked Sendable {
    let proximo: () async throws -> Element?
    init(_ p: @escaping () async throws -> Element?) { proximo = p }
}

internal final class _CMLCEstadoIter<I: AsyncIteratorProtocol>: @unchecked Sendable {
    var it: I
    init(_ i: I) { it = i }
    func next() async throws -> I.Element? { try await it.next() }
}

public struct AnyTemporalIterator<Element>: AsyncIteratorProtocol {
    internal let _caixa: _CMLCCaixaIterador<Element>
    internal init(_ caixa: _CMLCCaixaIterador<Element>) { _caixa = caixa }
    public func next() async throws -> Element? { try await _caixa.proximo() }
}

extension AnyTemporalIterator: @unchecked Sendable {}

public struct AnyTemporalSequence<Feature>: TemporalSequence {
    public typealias Element = TemporalFeature<Feature>
    public typealias AsyncIterator = AnyTemporalIterator<AnyTemporalSequence<Feature>.Element>
    public let count: Int?
    internal let _fabrica: @Sendable () -> AnyTemporalIterator<Element>

    internal init(_count: Int?, _ fabrica: @escaping @Sendable () -> AnyTemporalIterator<Element>) {
        count = _count
        _fabrica = fabrica
    }

    public init<S>(_ sequence: S) where Feature == S.Feature, S: TemporalSequence {
        self.init(sequence, count: sequence.count)
    }

    public init<S>(_ sequence: S, count: Int?) where S: AsyncSequence, S.Element == TemporalFeature<Feature> {
        if let s = sequence as? AnyTemporalSequence<Feature> {
            self.init(_count: count, s._fabrica)
            return
        }
        let caixa = _CMLCSendavel(sequence)
        self.init(_count: count) {
            let estado = _CMLCEstadoIter(caixa.valor.makeAsyncIterator())
            return AnyTemporalIterator(_CMLCCaixaIterador { try await estado.next() })
        }
    }

    /// sequência feita de um vetor já calculado
    internal init(_ elementos: [TemporalFeature<Feature>]) {
        let caixa = _CMLCSendavel(elementos)
        self.init(_count: elementos.count) {
            let estado = _CMLCEstadoIter(_CMLCVetorIter(caixa.valor))
            return AnyTemporalIterator(_CMLCCaixaIterador { try await estado.next() })
        }
    }

    public func makeAsyncIterator() -> AnyTemporalIterator<AnyTemporalSequence<Feature>.Element> { _fabrica() }
}

extension AnyTemporalSequence: @unchecked Sendable {}

internal struct _CMLCSendavel<T>: @unchecked Sendable {
    let valor: T
    init(_ v: T) { valor = v }
}

internal struct _CMLCVetorIter<E>: AsyncIteratorProtocol {
    let v: [E]
    var i = 0
    init(_ v: [E]) { self.v = v }
    mutating func next() async throws -> E? {
        guard i < v.count else { return nil }
        defer { i += 1 }
        return v[i]
    }
}

/// mapeia cada elemento de uma sequência temporal, sem antecipar nada
internal func _cmlcMapaTemporal<S: TemporalSequence, T>(_ s: S, _ f: @escaping (S.Feature) async throws -> T) -> AnyTemporalSequence<T> {
    let caixa = _CMLCSendavel(s), fc = _CMLCSendavel(f)
    return AnyTemporalSequence<T>(_count: s.count) {
        let estado = _CMLCEstadoIter(caixa.valor.makeAsyncIterator())
        return AnyTemporalIterator(_CMLCCaixaIterador {
            guard let x = try await estado.next() else { return nil }
            return TemporalFeature(id: x.id, feature: try await fc.valor(x.feature))
        })
    }
}

internal func _cmlcColetaTemporal<S: TemporalSequence>(_ s: S) async throws -> [TemporalFeature<S.Feature>] {
    var r: [TemporalFeature<S.Feature>] = []
    if let n = s.count { r.reserveCapacity(n) }
    for try await x in s { r.append(x) }
    return r
}

public struct PreprocessedFeatureSequence<Feature>: TemporalSequence {
    public var features: [TemporalFeature<Feature>]
    public var count: Int? { features.count }

    public init<S>(_ sequence: S) async throws where Feature == S.Feature, S: TemporalSequence {
        features = try await _cmlcColetaTemporal(sequence)
    }

    public func makeAsyncIterator() -> PreprocessedFeatureSequence<Feature>.AsyncIterator {
        AsyncIterator(features: features, index: 0)
    }

    public typealias Element = TemporalFeature<Feature>
}

extension PreprocessedFeatureSequence {
    public struct AsyncIterator: AsyncIteratorProtocol {
        @usableFromInline internal let features: [TemporalFeature<Feature>]
        @usableFromInline internal var index: Int

        internal init(features: [TemporalFeature<Feature>], index: Int) {
            self.features = features
            self.index = index
        }

        public mutating func next() -> TemporalFeature<Feature>? {
            guard index < features.count else { return nil }
            defer { index += 1 }
            return features[index]
        }

        public typealias Element = TemporalFeature<Feature>
    }
}

// MARK: - TemporalTransformer

public protocol TemporalTransformer<Input, Output> {
    associatedtype Input
    associatedtype Output where Self.Output == Self.OutputSequence.Feature
    associatedtype OutputSequence: TemporalSequence
    func applied<S>(to input: S, eventHandler: EventHandler?) async throws -> Self.OutputSequence where S: TemporalSequence, Self.Input == S.Feature
}

extension TemporalTransformer {
    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> [Self.OutputSequence] where S: Sequence, Self.Input == S.Element.Feature, S.Element: TemporalSequence {
        var r: [OutputSequence] = []
        for s in input { r.append(try await applied(to: s, eventHandler: eventHandler)) }
        return r
    }

    public func applied<S, TS, Annotation>(to input: S, eventHandler: EventHandler? = nil) async throws -> [AnnotatedFeature<Self.OutputSequence, Annotation>] where S: Sequence, TS: TemporalSequence, Self.Input == TS.Feature, S.Element == AnnotatedFeature<TS, Annotation> {
        var r: [AnnotatedFeature<OutputSequence, Annotation>] = []
        for s in input { r.append(AnnotatedFeature(feature: try await applied(to: s.feature, eventHandler: eventHandler), annotation: s.annotation)) }
        return r
    }
}

extension TemporalTransformer {
    public func callAsFunction<S>(_ input: S, eventHandler: EventHandler? = nil) async throws -> Self.OutputSequence where S: TemporalSequence, Self.Input == S.Feature {
        try await applied(to: input, eventHandler: eventHandler)
    }

    public func callAsFunction<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> [Self.OutputSequence] where S: Sequence, Self.Input == S.Element.Feature, S.Element: TemporalSequence {
        try await applied(to: input, eventHandler: eventHandler)
    }

    public func prediction<S, Label>(from input: S) async throws -> Self.OutputSequence where S: TemporalSequence, Label: Hashable, Self.Input == S.Feature, Self.Output == ClassificationDistribution<Label> {
        try await applied(to: input, eventHandler: nil)
    }
}

// MARK: - estimadores temporais

public protocol TemporalEstimator<Transformer> {
    associatedtype Transformer: TemporalTransformer
    func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> Self.Transformer where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Self.Transformer.Input == InputSequence.Element.Feature
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension TemporalEstimator {
    public func fitted<InputSequence>(to input: InputSequence) async throws -> Self.Transformer where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Self.Transformer.Input == InputSequence.Element.Feature {
        try await fitted(to: input, eventHandler: nil)
    }
}

public protocol UpdatableTemporalEstimator<Transformer>: TemporalEstimator {
    func makeTransformer() -> Self.Transformer
    func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Self.Transformer.Input == InputSequence.Element.Feature
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableTemporalEstimator {
    public func update<InputSequence>(_ transformer: inout Self.Transformer, with input: InputSequence) async throws where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Self.Transformer.Input == InputSequence.Element.Feature {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

public protocol SupervisedTemporalEstimator<Transformer, Annotation> {
    associatedtype Transformer: TemporalTransformer
    associatedtype Annotation: Equatable, Sendable
    func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> Self.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input
    func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> Self.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input
    func encode(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decode(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension SupervisedTemporalEstimator {
    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence) async throws -> Self.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input {
        try await fitted(to: input, eventHandler: nil)
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation) async throws -> Self.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input {
        try await fitted(to: input, validateOn: validation, eventHandler: nil)
    }
}

public protocol UpdatableSupervisedTemporalEstimator<Transformer, Annotation>: SupervisedTemporalEstimator {
    func makeTransformer() -> Self.Transformer
    func update<InputSequence, FeatureSequence>(_ transformer: inout Self.Transformer, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input
    func encodeWithOptimizer(_ transformer: Self.Transformer, to encoder: inout any EstimatorEncoder) throws
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Self.Transformer
}

extension UpdatableSupervisedTemporalEstimator {
    public func update<InputSequence, FeatureSequence>(_ transformer: inout Self.Transformer, with input: InputSequence) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Self.Annotation>, FeatureSequence.Feature == Self.Transformer.Input {
        try await update(&transformer, with: input, eventHandler: nil)
    }
}

extension TemporalEstimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }
    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableTemporalEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }
    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

extension SupervisedTemporalEstimator {
    public func write(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encode(transformer, to: &$0) }
    }
    public func read(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decode(from: &$0) }
    }
}

extension UpdatableSupervisedTemporalEstimator {
    public func writeWithOptimizer(_ transformer: Self.Transformer, to url: URL, overwrite: Bool = true) throws {
        try _cmlcGrava(url, overwrite: overwrite) { try encodeWithOptimizer(transformer, to: &$0) }
    }
    public func readWithOptimizer(from url: URL) throws -> Self.Transformer {
        try _cmlcLe(url) { try decodeWithOptimizer(from: &$0) }
    }
}

// MARK: - auxiliares de achatamento

/// todos os elementos de todas as sequências, na ordem
internal func _cmlcAchata<S: Sequence>(_ input: S) async throws -> [S.Element.Feature] where S.Element: TemporalSequence {
    var r: [S.Element.Feature] = []
    for s in input { for try await x in s { r.append(x.feature) } }
    return r
}

/// cada elemento de cada sequência anotado com a anotação da sequência
internal func _cmlcAchataAnotado<S: Sequence, FS: TemporalSequence, A>(_ input: S) async throws -> [AnnotatedFeature<FS.Feature, A>] where S.Element == AnnotatedFeature<FS, A> {
    var r: [AnnotatedFeature<FS.Feature, A>] = []
    for s in input { for try await x in s.feature { r.append(AnnotatedFeature(feature: x.feature, annotation: s.annotation)) } }
    return r
}

internal func _cmlcPreprocessaTemporal<T: TemporalTransformer, S: Sequence>(_ t: T, _ input: S, _ h: EventHandler?) async throws -> [PreprocessedFeatureSequence<T.Output>] where S.Element: TemporalSequence, S.Element.Feature == T.Input {
    var r: [PreprocessedFeatureSequence<T.Output>] = []
    for s in input { r.append(try await PreprocessedFeatureSequence(try await t.applied(to: s, eventHandler: h))) }
    return r
}

internal func _cmlcPreprocessaTemporalAnotado<T: TemporalTransformer, S: Sequence, FS: TemporalSequence, A>(_ t: T, _ input: S, _ h: EventHandler?) async throws -> [AnnotatedFeature<PreprocessedFeatureSequence<T.Output>, A>] where S.Element == AnnotatedFeature<FS, A>, FS.Feature == T.Input {
    var r: [AnnotatedFeature<PreprocessedFeatureSequence<T.Output>, A>] = []
    for s in input {
        r.append(AnnotatedFeature(feature: try await PreprocessedFeatureSequence(try await t.applied(to: s.feature, eventHandler: h)), annotation: s.annotation))
    }
    return r
}

// MARK: - adaptadores

public struct TransformerToTemporalAdaptor<Base>: TemporalTransformer where Base: Transformer {
    public typealias Input = Base.Input
    public typealias Output = Base.Output
    public typealias OutputSequence = AnyTemporalSequence<TransformerToTemporalAdaptor<Base>.Output>
    @usableFromInline internal var base: Base
    public init(_ transformer: Base) { base = transformer }

    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> AnyTemporalSequence<TransformerToTemporalAdaptor<Base>.Output> where S: TemporalSequence, Base.Input == S.Feature {
        _cmlcAdaptaTemporal(base, input, eventHandler)
    }
}

internal func _cmlcAdaptaTemporal<B: Transformer, S: TemporalSequence>(_ b: B, _ s: S, _ h: EventHandler?) -> AnyTemporalSequence<B.Output> where S.Feature == B.Input {
    let hb = _CMLCSendavel(h)
    return _cmlcMapaTemporal(s) { try await b.applied(to: $0, eventHandler: hb.valor) }
}

extension TransformerToTemporalAdaptor: Sendable where Base: Sendable {}

public struct TemporalAdaptor<Base>: TemporalTransformer, Sendable where Base: Transformer, Base: Sendable {
    public typealias Input = Base.Input
    public typealias Output = Base.Output
    public typealias OutputSequence = AnyTemporalSequence<TemporalAdaptor<Base>.Output>
    @usableFromInline internal var base: Base
    public init(_ transformer: Base) { base = transformer }

    public func applied(to input: some TemporalSequence<Input>, eventHandler: EventHandler? = nil) async throws -> AnyTemporalSequence<TemporalAdaptor<Base>.Output> {
        _cmlcAdaptaTemporal(base, input, eventHandler)
    }
}

public struct EstimatorToTemporalAdaptor<Base>: TemporalEstimator where Base: Estimator {
    public typealias Transformer = TransformerToTemporalAdaptor<Base.Transformer>
    public typealias Input = Base.Transformer.Input
    public typealias Output = Base.Transformer.Output
    @usableFromInline internal var base: Base
    public init(_ base: Base) { self.base = base }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> EstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Base.Transformer.Input == InputSequence.Element.Feature {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchata(input), eventHandler: eventHandler))
    }

    public func encode(_ transformer: EstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encode(transformer.base, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> EstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decode(from: &decoder))
    }
}

extension EstimatorToTemporalAdaptor: Sendable where Base: Sendable {}

public struct UpdatableEstimatorToTemporalAdaptor<Base>: UpdatableTemporalEstimator where Base: UpdatableEstimator {
    public typealias Transformer = TransformerToTemporalAdaptor<Base.Transformer>
    public typealias Input = Base.Transformer.Input
    public typealias Output = Base.Transformer.Output
    @usableFromInline internal var base: Base
    public init(_ base: Base) { self.base = base }

    public func makeTransformer() -> UpdatableEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(base.makeTransformer())
    }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> UpdatableEstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Base.Transformer.Input == InputSequence.Element.Feature {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchata(input), eventHandler: eventHandler))
    }

    public func update<InputSequence>(_ transformer: inout UpdatableEstimatorToTemporalAdaptor<Base>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Base.Transformer.Input == InputSequence.Element.Feature {
        try await base.update(&transformer.base, with: try await _cmlcAchata(input), eventHandler: eventHandler)
    }

    public func encode(_ transformer: UpdatableEstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encode(transformer.base, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> UpdatableEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: UpdatableEstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encodeWithOptimizer(transformer.base, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> UpdatableEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decodeWithOptimizer(from: &decoder))
    }
}

extension UpdatableEstimatorToTemporalAdaptor: Sendable where Base: Sendable {}

public struct SupervisedEstimatorToTemporalAdaptor<Base>: SupervisedTemporalEstimator where Base: SupervisedEstimator, Base.Annotation: Sendable {
    public typealias Transformer = TransformerToTemporalAdaptor<Base.Transformer>
    public typealias Input = Base.Transformer.Input
    public typealias Output = Base.Transformer.Output
    public typealias Annotation = Base.Annotation
    @usableFromInline internal var base: Base
    public init(_ base: Base) { self.base = base }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> SupervisedEstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, FeatureSequence.Feature == Base.Transformer.Input {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchataAnotado(input), eventHandler: eventHandler))
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> SupervisedEstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, FeatureSequence.Feature == Base.Transformer.Input {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchataAnotado(input), validateOn: try await _cmlcAchataAnotado(validation), eventHandler: eventHandler))
    }

    public func encode(_ transformer: SupervisedEstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encode(transformer.base, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> SupervisedEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decode(from: &decoder))
    }
}

extension SupervisedEstimatorToTemporalAdaptor: Sendable where Base: Sendable {}

public struct UpdatableSupervisedEstimatorToTemporalAdaptor<Base>: UpdatableSupervisedTemporalEstimator where Base: UpdatableSupervisedEstimator, Base.Annotation: Sendable {
    public typealias Transformer = TransformerToTemporalAdaptor<Base.Transformer>
    public typealias Input = Base.Transformer.Input
    public typealias Output = Base.Transformer.Output
    public typealias Annotation = Base.Annotation
    @usableFromInline internal var base: Base
    public init(_ base: Base) { self.base = base }

    public func makeTransformer() -> UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(base.makeTransformer())
    }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, FeatureSequence.Feature == Base.Transformer.Input {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchataAnotado(input), eventHandler: eventHandler))
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, FeatureSequence.Feature == Base.Transformer.Input {
        TransformerToTemporalAdaptor(try await base.fitted(to: try await _cmlcAchataAnotado(input), validateOn: try await _cmlcAchataAnotado(validation), eventHandler: eventHandler))
    }

    public func update<InputSequence, FeatureSequence>(_ transformer: inout UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Base.Annotation>, FeatureSequence.Feature == Base.Transformer.Input {
        try await base.update(&transformer.base, with: try await _cmlcAchataAnotado(input), eventHandler: eventHandler)
    }

    public func encode(_ transformer: UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encode(transformer.base, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try base.encodeWithOptimizer(transformer.base, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> UpdatableSupervisedEstimatorToTemporalAdaptor<Base>.Transformer {
        TransformerToTemporalAdaptor(try base.decodeWithOptimizer(from: &decoder))
    }
}

extension UpdatableSupervisedEstimatorToTemporalAdaptor: Sendable where Base: Sendable {}

public struct TemporalTransformerToEstimatorAdaptor<Transformer>: TemporalEstimator where Transformer: TemporalTransformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> Transformer where InputSequence: Sequence, Transformer.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        transformer
    }

    /// um transformador fixo não tem parâmetros aprendidos: nada a gravar
    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}

    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TemporalTransformerToEstimatorAdaptor: Sendable where Transformer: Sendable {}

extension TemporalTransformer {
    public func adaptedAsEstimator() -> TemporalTransformerToEstimatorAdaptor<Self> { TemporalTransformerToEstimatorAdaptor(self) }
    public func adaptedAsUpdatableEstimator() -> TemporalTransformerToUpdatableEstimatorAdaptor<Self> { TemporalTransformerToUpdatableEstimatorAdaptor(self) }
}

public struct TemporalTransformerToUpdatableEstimatorAdaptor<Transformer>: UpdatableTemporalEstimator where Transformer: TemporalTransformer {
    public let transformer: Transformer
    public init(_ transformer: Transformer) { self.transformer = transformer }

    public func makeTransformer() -> Transformer { transformer }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> Transformer where InputSequence: Sequence, Transformer.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        transformer
    }

    /// nada a atualizar: o transformador não aprende
    public func update<InputSequence>(_ transformer: inout Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Transformer.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {}

    public func encode(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decode(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
    public func encodeWithOptimizer(_ transformer: Transformer, to encoder: inout any EstimatorEncoder) throws {}
    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> Transformer { transformer }
}

extension TemporalTransformerToUpdatableEstimatorAdaptor: Sendable where Transformer: Sendable {}

public struct TemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>: SupervisedTemporalEstimator where Estimator: TemporalEstimator, Annotation: Equatable, Annotation: Sendable {
    public typealias Transformer = Estimator.Transformer
    public let estimator: Estimator
    public init(_ estimator: Estimator) { self.estimator = estimator }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> TemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    /// a validação é ignorada: o estimador interno não usa anotações
    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> TemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func encode(_ transformer: TemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> TemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decode(from: &decoder)
    }
}

extension TemporalEstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable {}

extension TemporalEstimator {
    public func adaptedAsSupervised<Annotation>(annotationType: Annotation.Type = Annotation.self) -> TemporalEstimatorToSupervisedAdaptor<Self, Annotation> where Annotation: Equatable, Annotation: Sendable {
        TemporalEstimatorToSupervisedAdaptor(self)
    }
}

public struct UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>: UpdatableSupervisedTemporalEstimator where Estimator: UpdatableTemporalEstimator, Annotation: Equatable, Annotation: Sendable {
    public typealias Transformer = Estimator.Transformer
    public let estimator: Estimator
    public init(_ estimator: Estimator) { self.estimator = estimator }

    public func makeTransformer() -> Estimator.Transformer { estimator.makeTransformer() }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.fitted(to: input.map(\.feature), eventHandler: eventHandler)
    }

    public func update<InputSequence, FeatureSequence>(_ transformer: inout UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.update(&transformer, with: input.map(\.feature), eventHandler: eventHandler)
    }

    public func update<InputSequence, Validation, FeatureSequence>(_ transformer: inout UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, with input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.update(&transformer, with: input.map(\.feature), eventHandler: eventHandler)
    }

    public func encode(_ transformer: UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decode(from: &decoder)
    }

    public func encodeWithOptimizer(_ transformer: UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> UpdatableTemporalEstimatorToSupervisedAdaptor<Estimator, Annotation>.Transformer {
        try estimator.decodeWithOptimizer(from: &decoder)
    }
}

extension UpdatableTemporalEstimatorToSupervisedAdaptor: Sendable where Estimator: Sendable {}

extension UpdatableTemporalEstimator {
    public func adaptedAsSupervised<Annotation>(annotationType: Annotation.Type = Annotation.self) -> UpdatableTemporalEstimatorToSupervisedAdaptor<Self, Annotation> where Annotation: Equatable, Annotation: Sendable {
        UpdatableTemporalEstimatorToSupervisedAdaptor(self)
    }
}

// MARK: - composição

public struct ComposedTemporalTransformer<Inner, Outer>: TemporalTransformer where Inner: TemporalTransformer, Outer: TemporalTransformer, Inner.Output == Outer.Input {
    public typealias Input = Inner.Input
    public typealias Intermediate = Inner.Output
    public typealias Output = Outer.Output
    public typealias OutputSequence = Outer.OutputSequence
    public var inner: Inner
    public var outer: Outer
    public init(_ inner: Inner, _ outer: Outer) {
        self.inner = inner
        self.outer = outer
    }

    public func applied<S>(to input: S, eventHandler: EventHandler? = nil) async throws -> ComposedTemporalTransformer<Inner, Outer>.OutputSequence where S: TemporalSequence, Inner.Input == S.Feature {
        try await outer.applied(to: try await inner.applied(to: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }
}

extension ComposedTemporalTransformer: CustomDebugStringConvertible {
    public var debugDescription: String { "\(inner)\n\(outer)" }
}

extension ComposedTemporalTransformer: Sendable where Inner: Sendable, Outer: Sendable {}

extension ComposedTemporalTransformer: Equatable where Inner: Equatable, Outer: Equatable {
    public static func == (a: ComposedTemporalTransformer<Inner, Outer>, b: ComposedTemporalTransformer<Inner, Outer>) -> Bool {
        a.inner == b.inner && a.outer == b.outer
    }
}

internal enum _CMLCChavesComp: String, CodingKey { case inner, outer }

extension ComposedTemporalTransformer: Encodable where Inner: Encodable, Outer: Encodable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesComp.self)
        try c.encode(inner, forKey: .inner)
        try c.encode(outer, forKey: .outer)
    }
}

extension ComposedTemporalTransformer: Decodable where Inner: Decodable, Outer: Decodable {
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesComp.self)
        inner = try c.decode(Inner.self, forKey: .inner)
        outer = try c.decode(Outer.self, forKey: .outer)
    }
}

extension TemporalTransformer {
    @_disfavoredOverload public func appending<Other>(_ other: Other) -> ComposedTemporalTransformer<Self, TransformerToTemporalAdaptor<Other>> where Other: Transformer, Self.Output == Other.Input {
        ComposedTemporalTransformer(self, TransformerToTemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> ComposedTemporalTransformer<Self, TemporalAdaptor<Other>> where Other: Transformer, Other: Sendable, Self.Output == Other.Input {
        ComposedTemporalTransformer(self, TemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> ComposedTemporalTransformer<Self, Other> where Other: TemporalTransformer, Self.Output == Other.Input {
        ComposedTemporalTransformer(self, other)
    }
}

// MARK: - pré-processamento

public struct PreprocessingTemporalEstimator<Preprocessor, Estimator>: TemporalEstimator where Preprocessor: TemporalTransformer, Estimator: TemporalEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTemporalTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed<InputSequence>(from input: InputSequence, eventHandler: EventHandler? = nil) async throws -> [PreprocessedFeatureSequence<Preprocessor.Output>] where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        try await _cmlcPreprocessaTemporal(preprocessor, input, eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: [PreprocessedFeatureSequence<Preprocessor.Output>], eventHandler: EventHandler? = nil) async throws -> PreprocessingTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingTemporalEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>: UpdatableTemporalEstimator where Preprocessor: TemporalTransformer, Estimator: UpdatableTemporalEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTemporalTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ preprocessor: Preprocessor, _ estimator: Estimator) {
        self.preprocessor = preprocessor
        self.estimator = estimator
    }

    public func preprocessed<InputSequence>(from input: InputSequence, eventHandler: EventHandler? = nil) async throws -> [PreprocessedFeatureSequence<Preprocessor.Output>] where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        try await _cmlcPreprocessaTemporal(preprocessor, input, eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: [PreprocessedFeatureSequence<Preprocessor.Output>], eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func makeTransformer() -> PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, estimator.makeTransformer())
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, InputSequence.Element: TemporalSequence, Estimator.Transformer.Input == InputSequence.Element.Feature {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update<InputSequence>(_ transformer: inout PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, Preprocessor.Input == InputSequence.Element.Feature, InputSequence.Element: TemporalSequence {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableTemporalEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>: SupervisedTemporalEstimator where Preprocessor: TemporalTransformer, Estimator: SupervisedTemporalEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTemporalTransformer<Preprocessor, Estimator.Transformer>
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

    public func preprocessed<InputSequence, FeatureSequence>(from input: InputSequence, eventHandler: EventHandler? = nil) async throws -> [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>] where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await _cmlcPreprocessaTemporalAnotado(preprocessor, input, eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted(toPreprocessed preprocessedInput: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], validateOn preprocessedValidation: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: try await preprocessed(from: validation, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decode(from: &decoder))
    }
}

extension PreprocessingSupervisedTemporalEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

public struct PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>: UpdatableSupervisedTemporalEstimator where Preprocessor: TemporalTransformer, Estimator: UpdatableSupervisedTemporalEstimator, Preprocessor.Output == Estimator.Transformer.Input {
    public typealias Transformer = ComposedTemporalTransformer<Preprocessor, Estimator.Transformer>
    public typealias Input = Preprocessor.Input
    public typealias Intermediate = Preprocessor.Output
    public typealias Output = Estimator.Transformer.Output
    public typealias Annotation = Estimator.Annotation
    public var preprocessor: Preprocessor
    public var estimator: Estimator
    public init(_ inner: Preprocessor, _ outer: Estimator) {
        preprocessor = inner
        estimator = outer
    }

    public func preprocessed<InputSequence, FeatureSequence>(from input: InputSequence, eventHandler: EventHandler? = nil) async throws -> [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>] where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await _cmlcPreprocessaTemporalAnotado(preprocessor, input, eventHandler)
    }

    public func fitted(toPreprocessed preprocessed: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessed, eventHandler: eventHandler))
    }

    public func fitted(toPreprocessed preprocessedInput: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], validateOn preprocessedValidation: [AnnotatedFeature<PreprocessedFeatureSequence<Preprocessor.Output>, PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Annotation>], eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try await estimator.fitted(to: preprocessedInput, validateOn: preprocessedValidation, eventHandler: eventHandler))
    }

    public func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation>, Validation.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await fitted(toPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), validateOn: try await preprocessed(from: validation, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func makeTransformer() -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, estimator.makeTransformer())
    }

    public func update<InputSequence, FeatureSequence>(_ transformer: inout PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer, withPreprocessed preprocessed: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Output == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation>, FeatureSequence.Feature == Estimator.Transformer.Input {
        try await estimator.update(&transformer.outer, with: preprocessed, eventHandler: eventHandler)
    }

    public func update<InputSequence, FeatureSequence>(_ transformer: inout PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer, with input: InputSequence, eventHandler: EventHandler? = nil) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, Preprocessor.Input == FeatureSequence.Feature, InputSequence.Element == AnnotatedFeature<FeatureSequence, Estimator.Annotation> {
        try await update(&transformer, withPreprocessed: try await preprocessed(from: input, eventHandler: eventHandler), eventHandler: eventHandler)
    }

    public func encode(_ transformer: PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encode(transformer.outer, to: &encoder)
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decode(from: &decoder))
    }

    public func encodeWithOptimizer(_ transformer: PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try estimator.encodeWithOptimizer(transformer.outer, to: &encoder)
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> PreprocessingUpdatableSupervisedTemporalEstimator<Preprocessor, Estimator>.Transformer {
        ComposedTemporalTransformer(preprocessor, try estimator.decodeWithOptimizer(from: &decoder))
    }
}

extension PreprocessingUpdatableSupervisedTemporalEstimator: Sendable where Preprocessor: Sendable, Estimator: Sendable {}

extension TemporalTransformer {
    public func appending<Other>(_ other: Other) -> PreprocessingTemporalEstimator<Self, EstimatorToTemporalAdaptor<Other>> where Other: Estimator, Self.Output == Other.Transformer.Input {
        PreprocessingTemporalEstimator(self, EstimatorToTemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> PreprocessingTemporalEstimator<Self, Other> where Other: TemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingTemporalEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableTemporalEstimator<Self, UpdatableEstimatorToTemporalAdaptor<Other>> where Other: UpdatableEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableTemporalEstimator(self, UpdatableEstimatorToTemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableTemporalEstimator<Self, Other> where Other: UpdatableTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableTemporalEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingSupervisedTemporalEstimator<Self, SupervisedEstimatorToTemporalAdaptor<Other>> where Other: SupervisedEstimator, Self.Output == Other.Transformer.Input, Other.Annotation: Sendable {
        PreprocessingSupervisedTemporalEstimator(self, SupervisedEstimatorToTemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> PreprocessingSupervisedTemporalEstimator<Self, Other> where Other: SupervisedTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingSupervisedTemporalEstimator(self, other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableSupervisedTemporalEstimator<Self, UpdatableSupervisedEstimatorToTemporalAdaptor<Other>> where Other: UpdatableSupervisedEstimator, Self.Output == Other.Transformer.Input, Other.Annotation: Sendable {
        PreprocessingUpdatableSupervisedTemporalEstimator(self, UpdatableSupervisedEstimatorToTemporalAdaptor(other))
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableSupervisedTemporalEstimator<Self, Other> where Other: UpdatableSupervisedTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableSupervisedTemporalEstimator(self, other)
    }
}

// MARK: - janelas e subamostragem

public struct SlidingWindowTransformer<Input>: TemporalTransformer, Codable, Sendable where Input: Sendable {
    public typealias Input = Input
    public typealias Output = [Input]
    public let stride: Int
    public let length: Int

    public init(stride: Int, length: Int) {
        precondition(stride > 0 && length > 0, "The stride and the length must be positive.")
        self.stride = stride
        self.length = length
    }

    public func applied<S>(to input: S, eventHandler: EventHandler?) throws -> SlidingWindowTransformer<Input>.WindowSequence where Input == S.Feature, S: TemporalSequence {
        WindowSequence(_base: AnyTemporalSequence(input), _stride: stride, _length: length)
    }

    public typealias OutputSequence = SlidingWindowTransformer<Input>.WindowSequence

    private enum _Chaves: String, CodingKey { case stride, length }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(stride, forKey: .stride)
        try c.encode(length, forKey: .length)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        stride = try c.decode(Int.self, forKey: .stride)
        length = try c.decode(Int.self, forKey: .length)
    }
}

/// junta os identificadores de uma janela: a fonte do primeiro, do início do primeiro ao fim do último
internal func _cmlcIdJanela(_ a: TemporalSegmentIdentifier, _ b: TemporalSegmentIdentifier) -> TemporalSegmentIdentifier {
    TemporalSegmentIdentifier(source: a.source, range: a.range.lowerBound..<Swift.max(a.range.lowerBound, b.range.upperBound), timescale: a.timescale)
}

extension SlidingWindowTransformer {
    public struct WindowSequence: TemporalSequence {
        public typealias Feature = [Input]
        public typealias AsyncIterator = SlidingWindowTransformer<Input>.WindowSequence.Iterator
        internal let _base: AnyTemporalSequence<Input>
        internal let _stride: Int
        internal let _length: Int

        public var count: Int? {
            guard let n = _base.count else { return nil }
            return n < _length ? 0 : (n - _length) / _stride + 1
        }

        public func makeAsyncIterator() -> SlidingWindowTransformer<Input>.WindowSequence.Iterator {
            Iterator(_it: _base.makeAsyncIterator(), _stride: _stride, _length: _length)
        }

        public typealias Element = TemporalFeature<SlidingWindowTransformer<Input>.WindowSequence.Feature>
    }
}

extension SlidingWindowTransformer.WindowSequence: Sendable {}

extension SlidingWindowTransformer.WindowSequence {
    public struct Iterator: AsyncIteratorProtocol {
        internal let _it: AnyTemporalIterator<TemporalFeature<Input>>
        internal let _stride: Int
        internal let _length: Int
        internal var _janela: [TemporalFeature<Input>] = []
        internal var _fim = false

        internal init(_it: AnyTemporalIterator<TemporalFeature<Input>>, _stride: Int, _length: Int) {
            self._it = _it
            self._stride = _stride
            self._length = _length
        }

        public mutating func next() async throws -> TemporalFeature<SlidingWindowTransformer<Input>.Output>? {
            guard !_fim else { return nil }
            if _janela.count == _length {
                if _stride <= _length {
                    _janela.removeFirst(_stride)
                } else {
                    // passo maior que a janela: pula os elementos entre uma janela e a próxima
                    _janela.removeAll()
                    for _ in 0..<(_stride - _length) where try await _it.next() == nil {
                        _fim = true
                        return nil
                    }
                }
            }
            while _janela.count < _length {
                guard let x = try await _it.next() else {
                    _fim = true
                    return nil
                }
                _janela.append(x)
            }
            return TemporalFeature(id: _cmlcIdJanela(_janela[0].id, _janela[_length - 1].id), feature: _janela.map(\.feature))
        }

        public typealias Element = TemporalFeature<SlidingWindowTransformer<Input>.Output>
    }
}

extension SlidingWindowTransformer.WindowSequence.Iterator: Sendable {}

public struct Downsampler<Input>: TemporalTransformer, Codable, Sendable where Input: Sendable {
    public typealias Input = Input
    public typealias Output = Input
    public let factor: Int

    public init(factor: Int) {
        precondition(factor > 0, "The factor must be positive.")
        self.factor = factor
    }

    public func applied<S>(to input: S, eventHandler: EventHandler?) throws -> Downsampler<Input>.DownStreamSequence where Input == S.Feature, S: TemporalSequence {
        DownStreamSequence(_base: AnyTemporalSequence(input), _factor: factor)
    }

    public typealias OutputSequence = Downsampler<Input>.DownStreamSequence

    private enum _Chaves: String, CodingKey { case factor }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(factor, forKey: .factor)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        factor = try c.decode(Int.self, forKey: .factor)
    }
}

extension Downsampler {
    public struct DownStreamSequence: TemporalSequence {
        public typealias Feature = Input
        public typealias AsyncIterator = Downsampler<Input>.DownStreamSequence.Iterator
        internal let _base: AnyTemporalSequence<Input>
        internal let _factor: Int

        public var count: Int? { _base.count.map { ($0 + _factor - 1) / _factor } }

        public func makeAsyncIterator() -> Downsampler<Input>.DownStreamSequence.Iterator {
            Iterator(_it: _base.makeAsyncIterator(), _factor: _factor)
        }

        public typealias Element = TemporalFeature<Downsampler<Input>.DownStreamSequence.Feature>
    }
}

extension Downsampler.DownStreamSequence: Sendable {}

extension Downsampler.DownStreamSequence {
    public struct Iterator: AsyncIteratorProtocol {
        internal let _it: AnyTemporalIterator<TemporalFeature<Input>>
        internal let _factor: Int

        /// devolve o primeiro de cada grupo de `factor` elementos
        public mutating func next() async throws -> TemporalFeature<Downsampler<Input>.Output>? {
            guard let x = try await _it.next() else { return nil }
            for _ in 1..<Swift.max(_factor, 1) {
                if try await _it.next() == nil { break }
            }
            return x
        }

        public typealias Element = TemporalFeature<Downsampler<Input>.Output>
    }
}

extension Downsampler.DownStreamSequence.Iterator: Sendable {}

// MARK: - anotações temporais num DataFrame

public struct DataFrameTemporalAnnotationParameters<Annotation> where Annotation: Equatable, Annotation: Sendable {
    public enum FilePathType: Equatable, CustomStringConvertible, Sendable {
        case relative(baseURL: URL)
        case absolute

        public var description: String {
            switch self {
            case .relative(let u): return "relative(baseURL: \(u.path))"
            case .absolute: return "absolute"
            }
        }
    }

    public var filePathType: DataFrameTemporalAnnotationParameters<Annotation>.FilePathType
    public var filePathColumnID: ColumnID<String>
    public var annotationColumnID: ColumnID<Annotation>
    public var startTimeColumnID: ColumnID<Double>?
    public var endTimeColumnID: ColumnID<Double>?

    /// nomes de coluna padrão do mOS: "file", "label", "startTime" e "endTime"
    public init() {
        filePathType = .absolute
        filePathColumnID = ColumnID("file", String.self)
        annotationColumnID = ColumnID("label", Annotation.self)
        startTimeColumnID = ColumnID("startTime", Double.self)
        endTimeColumnID = ColumnID("endTime", Double.self)
    }
}

extension DataFrameTemporalAnnotationParameters: Sendable {}

extension DataFrame {
    public func loadRangedAnnotations<Annotation>(parameters: DataFrameTemporalAnnotationParameters<Annotation> = .init(), continueOnFailure: Bool = false) throws -> [AnnotatedFeature<TemporalFileSegment, Annotation>] where Annotation: Equatable, Annotation: Sendable {
        let op = "loadRangedAnnotations"
        guard indexOfColumn(parameters.filePathColumnID.name) != nil else {
            throw TabularPipelineDataError.missingColumn(operation: op, columnName: parameters.filePathColumnID.name)
        }
        guard indexOfColumn(parameters.annotationColumnID.name) != nil else {
            throw TabularPipelineDataError.missingColumn(operation: op, columnName: parameters.annotationColumnID.name)
        }
        let inicio = parameters.startTimeColumnID.flatMap { indexOfColumn($0.name) != nil ? $0 : nil }
        let fim = parameters.endTimeColumnID.flatMap { indexOfColumn($0.name) != nil ? $0 : nil }
        var r: [AnnotatedFeature<TemporalFileSegment, Annotation>] = []
        for row in rows {
            do {
                guard let caminho = row[parameters.filePathColumnID.name] as? String else {
                    throw PipelineDataError.missingValue(operation: op)
                }
                guard let a = row[parameters.annotationColumnID.name] as? Annotation else {
                    throw PipelineDataError.missingAnnotation(operation: op)
                }
                let url: URL
                switch parameters.filePathType {
                case .absolute: url = URL(fileURLWithPath: caminho)
                case .relative(let base): url = base.appendingPathComponent(caminho)
                }
                guard FileManager.default.fileExists(atPath: url.path) else { throw DatasetError.missingResource(url) }
                let a0 = inicio.flatMap { row[$0.name] as? Double } ?? 0
                let a1 = fim.flatMap { row[$0.name] as? Double } ?? Double.infinity
                guard a0 <= a1 else {
                    throw DatasetError.incompatibleDataFormat(url, debugDescription: "The start time \(a0) is after the end time \(a1).")
                }
                r.append(AnnotatedFeature(feature: TemporalFileSegment(url: url, range: a0..<a1), annotation: a))
            } catch {
                if !continueOnFailure { throw error }
            }
        }
        return r
    }
}
