// mOS — overlay Swift do CreateMLComponents: aumento de dados. RandomTransformer, o construtor AugmentationBuilder,
// ApplyRandomly, ApplyEachRandomly, ChooseRandomly, ShuffleRandomly, os parâmetros uniformes, o Augmenter e as
// sequências aumentadas (simples, em lotes e com reamostragem). O construtor guarda as etapas numa cadeia interna
// para que ApplyEach/Choose/Shuffle possam sortear cada etapa em separado.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation

public protocol RandomTransformer<Input, Output> {
    associatedtype Input
    associatedtype Output
    func applied(to input: Self.Input, generator: inout some RandomNumberGenerator, eventHandler: EventHandler?) async throws -> Self.Output
}

// MARK: - etapas internas

/// transformador comum visto como aleatório (ignora o gerador)
internal struct _CMLCAdaptaAleatorio<T: Transformer>: RandomTransformer {
    let base: T
    func applied(to input: T.Input, generator: inout some RandomNumberGenerator, eventHandler: EventHandler?) async throws -> T.Output {
        try await base.applied(to: input, eventHandler: eventHandler)
    }
}

/// as etapas de um bloco do AugmentationBuilder, aplicadas em ordem
internal struct _CMLCCadeiaAleatoria<Element>: RandomTransformer, @unchecked Sendable {
    var passos: [any RandomTransformer<Element, Element>]

    func applied(to input: Element, generator: inout some RandomNumberGenerator, eventHandler: EventHandler?) async throws -> Element {
        var x = input
        for p in passos {
            try Task.checkCancellation()
            x = try await p.applied(to: x, generator: &generator, eventHandler: eventHandler)
        }
        return x
    }
}

internal func _cmlcPassos<Element, R: RandomTransformer>(_ r: R) -> [any RandomTransformer<Element, Element>] where R.Input == Element, R.Output == Element {
    if let c = r as? _CMLCCadeiaAleatoria<Element> { return c.passos }
    return [r]
}

extension Transformer {
    public func adaptedAsRandomTransformer() -> some RandomTransformer<Self.Input, Self.Output> { _CMLCAdaptaAleatorio(base: self) }
}

@resultBuilder
public struct AugmentationBuilder<Element>: Sendable {
    public static func buildPartialBlock(first: some RandomTransformer<Element, Element>) -> some RandomTransformer<Element, Element> {
        _CMLCCadeiaAleatoria(passos: _cmlcPassos(first))
    }

    public static func buildPartialBlock(first: some Transformer<Element, Element>) -> some RandomTransformer<Element, Element> {
        _CMLCCadeiaAleatoria<Element>(passos: [_CMLCAdaptaAleatorio(base: first)])
    }

    public static func buildPartialBlock(accumulated: some RandomTransformer<Element, Element>, next: some RandomTransformer<Element, Element>) -> some RandomTransformer<Element, Element> {
        _CMLCCadeiaAleatoria(passos: _cmlcPassos(accumulated) + _cmlcPassos(next))
    }

    public static func buildPartialBlock(accumulated: some RandomTransformer<Element, Element>, next: some Transformer<Element, Element>) -> some RandomTransformer<Element, Element> {
        _CMLCCadeiaAleatoria(passos: _cmlcPassos(accumulated) + [_CMLCAdaptaAleatorio(base: next)])
    }
}

// MARK: - combinadores

public struct ApplyRandomly<RandomTransformer>: CreateMLComponents.RandomTransformer where RandomTransformer: CreateMLComponents.RandomTransformer, RandomTransformer.Input == RandomTransformer.Output {
    public let probability: Double
    internal let _base: RandomTransformer

    public init<Input>(probability: Double = 0.5, @AugmentationBuilder<Input> _ augmentation: () -> RandomTransformer) where Input == RandomTransformer.Input {
        self.probability = probability
        _base = augmentation()
    }

    public func applied(to input: RandomTransformer.Input, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> RandomTransformer.Output {
        guard Double.random(in: 0..<1, using: &generator) < probability else { return input }
        return try await _base.applied(to: input, generator: &generator, eventHandler: eventHandler)
    }

    public typealias Input = RandomTransformer.Input
    public typealias Output = RandomTransformer.Input
}

extension ApplyRandomly: Sendable where RandomTransformer: Sendable {}

public struct ApplyEachRandomly<Element>: RandomTransformer {
    public let probability: Double
    internal let _passos: _CMLCCadeiaAleatoria<Element>

    public init<RandomTransformer>(probability: Double = 0.5, @AugmentationBuilder<Element> _ augmentation: () -> RandomTransformer) where Element == RandomTransformer.Input, RandomTransformer: CreateMLComponents.RandomTransformer, RandomTransformer.Input == RandomTransformer.Output {
        self.probability = probability
        _passos = _CMLCCadeiaAleatoria(passos: _cmlcPassos(augmentation()))
    }

    /// cada etapa entra, na ordem, com a probabilidade dada
    public func applied(to input: Element, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> Element {
        var x = input
        for p in _passos.passos where Double.random(in: 0..<1, using: &generator) < probability {
            x = try await p.applied(to: x, generator: &generator, eventHandler: eventHandler)
        }
        return x
    }

    public typealias Input = Element
    public typealias Output = Element
}

extension ApplyEachRandomly: @unchecked Sendable {}

public struct ChooseRandomly<Element>: RandomTransformer {
    internal let _passos: _CMLCCadeiaAleatoria<Element>

    public init<RandomTransformer>(@AugmentationBuilder<Element> _ augmentation: () -> RandomTransformer) where Element == RandomTransformer.Input, RandomTransformer: CreateMLComponents.RandomTransformer, RandomTransformer.Input == RandomTransformer.Output {
        _passos = _CMLCCadeiaAleatoria(passos: _cmlcPassos(augmentation()))
    }

    /// uma etapa sorteada com probabilidade uniforme
    public func applied(to input: Element, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> Element {
        guard !_passos.passos.isEmpty else { return input }
        let i = Int.random(in: 0..<_passos.passos.count, using: &generator)
        return try await _passos.passos[i].applied(to: input, generator: &generator, eventHandler: eventHandler)
    }

    public typealias Input = Element
    public typealias Output = Element
}

extension ChooseRandomly: @unchecked Sendable {}

public struct ShuffleRandomly<Element>: RandomTransformer {
    internal let _passos: _CMLCCadeiaAleatoria<Element>

    public init<RandomTransformer>(@AugmentationBuilder<Element> _ augmentation: () -> RandomTransformer) where Element == RandomTransformer.Input, RandomTransformer: CreateMLComponents.RandomTransformer, RandomTransformer.Input == RandomTransformer.Output {
        _passos = _CMLCCadeiaAleatoria(passos: _cmlcPassos(augmentation()))
    }

    /// todas as etapas, numa ordem sorteada
    public func applied(to input: Element, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> Element {
        var ordem = Array(_passos.passos.indices)
        ordem.shuffle(using: &generator)
        var x = input
        for i in ordem { x = try await _passos.passos[i].applied(to: x, generator: &generator, eventHandler: eventHandler) }
        return x
    }

    public typealias Input = Element
    public typealias Output = Element
}

extension ShuffleRandomly: @unchecked Sendable {}

final public class UniformRandomIntegerParameter<RandomTransformer, Parameter>: CreateMLComponents.RandomTransformer where RandomTransformer: CreateMLComponents.RandomTransformer, Parameter: FixedWidthInteger, RandomTransformer.Input == RandomTransformer.Output {
    internal var _baixo: Parameter
    internal var _alto: Parameter
    /// o limite de cima entra no sorteio (faixa fechada)
    internal var _fechada: Bool
    internal let _faz: (Parameter) -> RandomTransformer

    final public var range: Range<Parameter> {
        get { _fechada ? _baixo..<(_alto == .max ? _alto : _alto + 1) : _baixo..<_alto }
        set {
            _baixo = newValue.lowerBound
            _alto = newValue.upperBound
            _fechada = false
        }
    }

    public init<Input>(range: Range<Parameter>, @AugmentationBuilder<Input> _ augmentation: @escaping (Parameter) -> RandomTransformer) where Input == RandomTransformer.Input {
        _baixo = range.lowerBound
        _alto = range.upperBound
        _fechada = false
        _faz = augmentation
    }

    public init<Input>(range: ClosedRange<Parameter>, @AugmentationBuilder<Input> _ augmentation: @escaping (Parameter) -> RandomTransformer) where Input == RandomTransformer.Input {
        _baixo = range.lowerBound
        _alto = range.upperBound
        _fechada = true
        _faz = augmentation
    }

    final public func applied(to input: RandomTransformer.Input, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> RandomTransformer.Output {
        let p = _fechada ? Parameter.random(in: _baixo..._alto, using: &generator) : Parameter.random(in: _baixo..<_alto, using: &generator)
        return try await _faz(p).applied(to: input, generator: &generator, eventHandler: eventHandler)
    }

    public typealias Input = RandomTransformer.Input
    public typealias Output = RandomTransformer.Input
}

extension UniformRandomIntegerParameter: @unchecked Sendable {}

public struct UniformRandomFloatingPointParameter<RandomTransformer, Parameter>: CreateMLComponents.RandomTransformer where RandomTransformer: CreateMLComponents.RandomTransformer, Parameter: BinaryFloatingPoint, RandomTransformer.Input == RandomTransformer.Output, Parameter.RawSignificand: FixedWidthInteger {
    public var range: ClosedRange<Parameter>
    internal let _faz: (Parameter) -> RandomTransformer

    public init<Input>(range: ClosedRange<Parameter>, @AugmentationBuilder<Input> _ augmentation: @escaping (Parameter) -> RandomTransformer) where Input == RandomTransformer.Input {
        self.range = range
        _faz = augmentation
    }

    public func applied(to input: RandomTransformer.Input, generator: inout some RandomNumberGenerator, eventHandler: EventHandler? = nil) async throws -> RandomTransformer.Output {
        let p = Parameter.random(in: range, using: &generator)
        return try await _faz(p).applied(to: input, generator: &generator, eventHandler: eventHandler)
    }

    public typealias Input = RandomTransformer.Input
    public typealias Output = RandomTransformer.Input
}

extension UniformRandomFloatingPointParameter: @unchecked Sendable {}

// MARK: - sequências aumentadas

public struct AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>: AsyncSequence where Base: Sequence, RandomTransformer: CreateMLComponents.RandomTransformer, RandomNumberGenerator: Swift.RandomNumberGenerator, Base.Element == AnnotatedFeature<RandomTransformer.Input, Annotation>, RandomTransformer.Input == RandomTransformer.Output {
    public typealias Element = Base.Element
    internal let _base: Base
    internal let _gerador: RandomNumberGenerator
    public var transformer: RandomTransformer

    internal init(_ base: Base, _ transformer: RandomTransformer, _ gerador: RandomNumberGenerator) {
        _base = base
        self.transformer = transformer
        _gerador = gerador
    }

    public func makeAsyncIterator() -> AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.AsyncIterator {
        AsyncIterator(_itens: _base.makeIterator(), _transformador: transformer, _gerador: _gerador)
    }
}

extension AugmentationSequence: @unchecked Sendable {}

extension AugmentationSequence {
    public struct AsyncIterator: AsyncIteratorProtocol {
        internal var _itens: Base.Iterator
        internal let _transformador: RandomTransformer
        internal var _gerador: RandomNumberGenerator

        public mutating func next() async throws -> Base.Element? {
            guard let x = _itens.next() else { return nil }
            try Task.checkCancellation()
            let f = try await _transformador.applied(to: x.feature, generator: &_gerador, eventHandler: nil)
            return AnnotatedFeature(feature: f, annotation: x.annotation)
        }

        public typealias Element = AnnotatedFeature<RandomTransformer.Input, Annotation>
    }
}

extension AugmentationSequence {
    public func batches(ofSize size: Int, dropsLastPartialBatch: Bool) -> AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.BatchedSequence {
        precondition(size > 0, "AugmentationSequence: o tamanho do lote precisa ser positivo")
        return BatchedSequence(_base: self, _tamanho: size, _descartaParcial: dropsLastPartialBatch)
    }

    public struct BatchedSequence: AsyncSequence {
        public typealias Element = [AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.Element]
        internal let _base: AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>
        internal let _tamanho: Int
        internal let _descartaParcial: Bool

        public func makeAsyncIterator() -> AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.BatchedSequence.AsyncIterator {
            AsyncIterator(_base: _base.makeAsyncIterator(), _tamanho: _tamanho, _descartaParcial: _descartaParcial)
        }
    }
}

extension AugmentationSequence.BatchedSequence {
    public struct AsyncIterator: AsyncIteratorProtocol {
        internal var _base: AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.AsyncIterator
        internal let _tamanho: Int
        internal let _descartaParcial: Bool

        public mutating func next() async throws -> [AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.Element]? {
            var lote: [AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.Element] = []
            lote.reserveCapacity(_tamanho)
            while lote.count < _tamanho, let x = try await _base.next() { lote.append(x) }
            if lote.isEmpty || (_descartaParcial && lote.count < _tamanho) { return nil }
            return lote
        }

        public typealias Element = [AugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.Element]
    }
}

extension AugmentationSequence.AsyncIterator: @unchecked Sendable {}
extension AugmentationSequence.BatchedSequence: @unchecked Sendable {}
extension AugmentationSequence.BatchedSequence.AsyncIterator: @unchecked Sendable {}

/// cada elemento sai `count` vezes, cada vez com um sorteio novo do aumento
public struct UpsampledAugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>: AsyncSequence where Base: Collection, RandomTransformer: CreateMLComponents.RandomTransformer, RandomNumberGenerator: Swift.RandomNumberGenerator, Base.Element == AnnotatedFeature<RandomTransformer.Input, Annotation>, RandomTransformer.Input == RandomTransformer.Output {
    public typealias Element = Base.Element
    internal let _base: Base
    internal let _vezes: Int
    internal let _gerador: RandomNumberGenerator
    public let transformer: RandomTransformer

    internal init(_ base: Base, _ vezes: Int, _ transformer: RandomTransformer, _ gerador: RandomNumberGenerator) {
        _base = base
        _vezes = vezes
        self.transformer = transformer
        _gerador = gerador
    }

    public func makeAsyncIterator() -> UpsampledAugmentationSequence<Base, RandomTransformer, RandomNumberGenerator, Annotation>.AsyncIterator {
        AsyncIterator(_base: _base, _indice: _base.startIndex, _passada: 0, _vezes: _vezes, _transformador: transformer, _gerador: _gerador)
    }
}

extension UpsampledAugmentationSequence: @unchecked Sendable {}

extension UpsampledAugmentationSequence {
    public struct AsyncIterator: AsyncIteratorProtocol {
        internal let _base: Base
        internal var _indice: Base.Index
        internal var _passada: Int
        internal let _vezes: Int
        internal let _transformador: RandomTransformer
        internal var _gerador: RandomNumberGenerator

        public mutating func next() async throws -> Base.Element? {
            guard !_base.isEmpty else { return nil }
            if _indice == _base.endIndex {
                _passada += 1
                _indice = _base.startIndex
            }
            guard _passada < _vezes else { return nil }
            let x = _base[_indice]
            _indice = _base.index(after: _indice)
            try Task.checkCancellation()
            let f = try await _transformador.applied(to: x.feature, generator: &_gerador, eventHandler: nil)
            return AnnotatedFeature(feature: f, annotation: x.annotation)
        }

        public typealias Element = AnnotatedFeature<RandomTransformer.Input, Annotation>
    }
}

extension UpsampledAugmentationSequence.AsyncIterator: @unchecked Sendable {}

public struct Augmenter<RandomTransformer, RandomNumberGenerator> where RandomTransformer: CreateMLComponents.RandomTransformer, RandomNumberGenerator: Swift.RandomNumberGenerator, RandomTransformer.Input == RandomTransformer.Output {
    internal let _gerador: RandomNumberGenerator
    internal let _constroi: () -> RandomTransformer

    public init<Input>(generator: RandomNumberGenerator = SystemRandomNumberGenerator(), @AugmentationBuilder<Input> _ builder: @escaping () -> RandomTransformer) where Input == RandomTransformer.Input {
        _gerador = generator
        _constroi = builder
    }

    public func applied<S, Annotation>(to base: S) -> AugmentationSequence<S, RandomTransformer, RandomNumberGenerator, Annotation> where S: Sequence, Annotation: Equatable, S.Element == AnnotatedFeature<RandomTransformer.Input, Annotation> {
        AugmentationSequence(base, _constroi(), _gerador)
    }

    public func applied<C, Annotation>(to elements: C, upsampledBy count: Int) -> UpsampledAugmentationSequence<C, RandomTransformer, RandomNumberGenerator, Annotation> where C: Collection, Annotation: Equatable, C.Element == AnnotatedFeature<RandomTransformer.Input, Annotation> {
        UpsampledAugmentationSequence(elements, Swift.max(0, count), _constroi(), _gerador)
    }
}

extension Augmenter: @unchecked Sendable {}
