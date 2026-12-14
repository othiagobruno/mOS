// mOS — overlay Swift do CreateMLComponents: composição de pipelines temporais. As sobrecargas de `appending` que
// ligam estimadores comuns e temporais e que o SDK declara com resultado opaco (`some TemporalEstimator<...>`)
// devolvem estimadores internos feitos de closures: cada etapa é ajustada na ordem e as sequências que saem da etapa
// ajustada são materializadas (PreprocessedFeatureSequence) para alimentar a seguinte. Os estimadores e
// transformadores comuns entram pelos adaptadores temporais públicos, como no SDK.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation

internal typealias _CMLCAmostrasT<F, A> = [AnnotatedFeature<PreprocessedFeatureSequence<F>, A>]

/// etapa temporal genérica: ajusta com (treino, validação), atualiza, grava e lê
internal struct _CMLCEtapaT<T: TemporalTransformer, A> {
    var ajusta: (_CMLCAmostrasT<T.Input, A>, _CMLCAmostrasT<T.Input, A>?, EventHandler?) async throws -> T
    var cria: (() -> T)?
    var atualiza: ((inout T, _CMLCAmostrasT<T.Input, A>, EventHandler?) async throws -> Void)?
    var grava: _CMLCEnc<T>
    var le: _CMLCDec<T>
    var gravaOtim: _CMLCEnc<T>?
    var leOtim: _CMLCDec<T>?
}

internal func _cmlcTTrans<T: TemporalTransformer, A>(_ t: T) -> _CMLCEtapaT<T, A> {
    _CMLCEtapaT(ajusta: { _, _, _ in t }, cria: { t }, atualiza: { _, _, _ in }, grava: { _, _ in }, le: { _ in t }, gravaOtim: { _, _ in }, leOtim: { _ in t })
}

internal func _cmlcTEst<E: TemporalEstimator, A>(_ e: E) -> _CMLCEtapaT<E.Transformer, A> {
    _CMLCEtapaT(ajusta: { x, _, h in try await e.fitted(to: x.map(\.feature), eventHandler: h) }, cria: nil, atualiza: nil,
                grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcTEstAtu<E: UpdatableTemporalEstimator, A>(_ e: E) -> _CMLCEtapaT<E.Transformer, A> {
    _CMLCEtapaT(ajusta: { x, _, h in try await e.fitted(to: x.map(\.feature), eventHandler: h) }, cria: { e.makeTransformer() },
                atualiza: { t, x, h in try await e.update(&t, with: x.map(\.feature), eventHandler: h) },
                grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
                gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

internal func _cmlcTSup<E: SupervisedTemporalEstimator>(_ e: E) -> _CMLCEtapaT<E.Transformer, E.Annotation> {
    _CMLCEtapaT(ajusta: { x, v, h in v == nil ? try await e.fitted(to: x, eventHandler: h) : try await e.fitted(to: x, validateOn: v!, eventHandler: h) },
                cria: nil, atualiza: nil, grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) }, gravaOtim: nil, leOtim: nil)
}

internal func _cmlcTSupAtu<E: UpdatableSupervisedTemporalEstimator>(_ e: E) -> _CMLCEtapaT<E.Transformer, E.Annotation> {
    _CMLCEtapaT(ajusta: { x, v, h in v == nil ? try await e.fitted(to: x, eventHandler: h) : try await e.fitted(to: x, validateOn: v!, eventHandler: h) },
                cria: { e.makeTransformer() }, atualiza: { t, x, h in try await e.update(&t, with: x, eventHandler: h) },
                grava: { try e.encode($0, to: &$1) }, le: { try e.decode(from: &$0) },
                gravaOtim: { try e.encodeWithOptimizer($0, to: &$1) }, leOtim: { try e.decodeWithOptimizer(from: &$0) })
}

/// a saída do transformador temporal em cada amostra, já materializada
internal func _cmlcMaterializa<T: TemporalTransformer, A>(_ t: T, _ xs: _CMLCAmostrasT<T.Input, A>, _ h: EventHandler?) async throws -> _CMLCAmostrasT<T.Output, A> {
    var r: _CMLCAmostrasT<T.Output, A> = []
    r.reserveCapacity(xs.count)
    for x in xs {
        try Task.checkCancellation()
        r.append(AnnotatedFeature(feature: try await PreprocessedFeatureSequence(try await t.applied(to: x.feature, eventHandler: h)), annotation: x.annotation))
    }
    return r
}

internal func _cmlcCompoeT<T1: TemporalTransformer, T2: TemporalTransformer, A>(_ a: _CMLCEtapaT<T1, A>, _ b: _CMLCEtapaT<T2, A>) -> _CMLCEtapaT<ComposedTemporalTransformer<T1, T2>, A> where T1.Output == T2.Input {
    var r = _CMLCEtapaT<ComposedTemporalTransformer<T1, T2>, A>(
        ajusta: { x, v, h in
            let ta = try await a.ajusta(x, v, h)
            let mx = try await _cmlcMaterializa(ta, x, h)
            let mv: _CMLCAmostrasT<T2.Input, A>? = v == nil ? nil : try await _cmlcMaterializa(ta, v!, h)
            return ComposedTemporalTransformer(ta, try await b.ajusta(mx, mv, h))
        },
        cria: nil, atualiza: nil,
        grava: { t, e in
            try a.grava(t.inner, &e)
            try b.grava(t.outer, &e)
        },
        le: { d in ComposedTemporalTransformer(try a.le(&d), try b.le(&d)) },
        gravaOtim: nil, leOtim: nil)
    if let ca = a.cria, let cb = b.cria, let ua = a.atualiza, let ub = b.atualiza, let ga = a.gravaOtim, let gb = b.gravaOtim, let la = a.leOtim, let lb = b.leOtim {
        r.cria = { ComposedTemporalTransformer(ca(), cb()) }
        r.atualiza = { t, x, h in
            try await ua(&t.inner, x, h)
            try await ub(&t.outer, try await _cmlcMaterializa(t.inner, x, h), h)
        }
        r.gravaOtim = { t, e in
            try ga(t.inner, &e)
            try gb(t.outer, &e)
        }
        r.leOtim = { d in ComposedTemporalTransformer(try la(&d), try lb(&d)) }
    }
    return r
}

internal func _cmlcAmostras<S: Sequence>(_ s: S) async throws -> _CMLCAmostrasT<S.Element.Feature, _CMLCSemAnotacao> where S.Element: TemporalSequence {
    var r: _CMLCAmostrasT<S.Element.Feature, _CMLCSemAnotacao> = []
    for x in s { r.append(AnnotatedFeature(feature: try await PreprocessedFeatureSequence(x), annotation: _CMLCSemAnotacao())) }
    return r
}

internal func _cmlcAmostrasAnotadas<S: Sequence, F: TemporalSequence, A>(_ s: S) async throws -> _CMLCAmostrasT<F.Feature, A> where S.Element == AnnotatedFeature<F, A> {
    var r: _CMLCAmostrasT<F.Feature, A> = []
    for x in s { r.append(AnnotatedFeature(feature: try await PreprocessedFeatureSequence(x.feature), annotation: x.annotation)) }
    return r
}

internal struct _CMLCEstimadorT<T: TemporalTransformer>: TemporalEstimator {
    let etapa: _CMLCEtapaT<T, _CMLCSemAnotacao>
    func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, InputSequence.Element: TemporalSequence, T.Input == InputSequence.Element.Feature {
        try await etapa.ajusta(try await _cmlcAmostras(input), nil, eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCEstimadorTAtu<T: TemporalTransformer>: UpdatableTemporalEstimator {
    let etapa: _CMLCEtapaT<T, _CMLCSemAnotacao>
    func fitted<InputSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, InputSequence.Element: TemporalSequence, T.Input == InputSequence.Element.Feature {
        try await etapa.ajusta(try await _cmlcAmostras(input), nil, eventHandler)
    }
    func makeTransformer() -> T { etapa.cria!() }
    func update<InputSequence>(_ transformer: inout T, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, InputSequence.Element: TemporalSequence, T.Input == InputSequence.Element.Feature {
        try await etapa.atualiza!(&transformer, try await _cmlcAmostras(input), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

internal struct _CMLCSupervisionadoT<T: TemporalTransformer, A: Equatable & Sendable>: SupervisedTemporalEstimator {
    typealias Annotation = A
    let etapa: _CMLCEtapaT<T, A>
    func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, A>, FeatureSequence.Feature == T.Input {
        try await etapa.ajusta(try await _cmlcAmostrasAnotadas(input), nil, eventHandler)
    }
    func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, A>, Validation.Element == AnnotatedFeature<FeatureSequence, A>, FeatureSequence.Feature == T.Input {
        try await etapa.ajusta(try await _cmlcAmostrasAnotadas(input), try await _cmlcAmostrasAnotadas(validation), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
}

internal struct _CMLCSupervisionadoTAtu<T: TemporalTransformer, A: Equatable & Sendable>: UpdatableSupervisedTemporalEstimator {
    typealias Annotation = A
    let etapa: _CMLCEtapaT<T, A>
    func fitted<InputSequence, FeatureSequence>(to input: InputSequence, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, A>, FeatureSequence.Feature == T.Input {
        try await etapa.ajusta(try await _cmlcAmostrasAnotadas(input), nil, eventHandler)
    }
    func fitted<InputSequence, Validation, FeatureSequence>(to input: InputSequence, validateOn validation: Validation, eventHandler: EventHandler?) async throws -> T where InputSequence: Sequence, Validation: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, A>, Validation.Element == AnnotatedFeature<FeatureSequence, A>, FeatureSequence.Feature == T.Input {
        try await etapa.ajusta(try await _cmlcAmostrasAnotadas(input), try await _cmlcAmostrasAnotadas(validation), eventHandler)
    }
    func makeTransformer() -> T { etapa.cria!() }
    func update<InputSequence, FeatureSequence>(_ transformer: inout T, with input: InputSequence, eventHandler: EventHandler?) async throws where InputSequence: Sequence, FeatureSequence: TemporalSequence, InputSequence.Element == AnnotatedFeature<FeatureSequence, A>, FeatureSequence.Feature == T.Input {
        try await etapa.atualiza!(&transformer, try await _cmlcAmostrasAnotadas(input), eventHandler)
    }
    func encode(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.grava(transformer, &encoder) }
    func decode(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.le(&decoder) }
    func encodeWithOptimizer(_ transformer: T, to encoder: inout any EstimatorEncoder) throws { try etapa.gravaOtim!(transformer, &encoder) }
    func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> T { try etapa.leOtim!(&decoder) }
}

// MARK: - transformador comum seguido de etapa temporal

extension Transformer {
    @_disfavoredOverload public func appending<Other>(_ other: Other) -> ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self>, Other> where Other: TemporalTransformer, Self.Output == Other.Input {
        ComposedTemporalTransformer(TransformerToTemporalAdaptor(self), other)
    }

    public func appending<Other>(_ other: Other) -> ComposedTemporalTransformer<TemporalAdaptor<Self>, Other> where Self: Sendable, Other: TemporalTransformer, Self.Output == Other.Input {
        ComposedTemporalTransformer(TemporalAdaptor(self), other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingTemporalEstimator<TransformerToTemporalAdaptor<Self>, Other> where Other: TemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingTemporalEstimator(TransformerToTemporalAdaptor(self), other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableTemporalEstimator<TransformerToTemporalAdaptor<Self>, Other> where Other: UpdatableTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableTemporalEstimator(TransformerToTemporalAdaptor(self), other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingSupervisedTemporalEstimator<TransformerToTemporalAdaptor<Self>, Other> where Other: SupervisedTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingSupervisedTemporalEstimator(TransformerToTemporalAdaptor(self), other)
    }

    public func appending<Other>(_ other: Other) -> PreprocessingUpdatableSupervisedTemporalEstimator<TransformerToTemporalAdaptor<Self>, Other> where Other: UpdatableSupervisedTemporalEstimator, Self.Output == Other.Transformer.Input {
        PreprocessingUpdatableSupervisedTemporalEstimator(TransformerToTemporalAdaptor(self), other)
    }
}

// MARK: - estimadores comuns seguidos de etapa temporal

extension Estimator {
    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other>> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(EstimatorToTemporalAdaptor(self)), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>> where Other: TemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(EstimatorToTemporalAdaptor(self)), _cmlcTEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Other.Annotation> where Other: SupervisedTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTEst(EstimatorToTemporalAdaptor(self)), _cmlcTSup(other)))
    }
}

extension UpdatableEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other>> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(UpdatableEstimatorToTemporalAdaptor(self)), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>> where Other: UpdatableTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(UpdatableEstimatorToTemporalAdaptor(self)), _cmlcTEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Other.Annotation> where Other: UpdatableSupervisedTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(UpdatableEstimatorToTemporalAdaptor(self)), _cmlcTSupAtu(other)))
    }
}

extension SupervisedEstimator {
    @preconcurrency public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other>, Self.Annotation> where Other: TemporalTransformer, Self.Annotation: Sendable, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(SupervisedEstimatorToTemporalAdaptor(self)), _cmlcTTrans(other)))
    }

    @preconcurrency public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Self.Annotation> where Other: TemporalEstimator, Self.Annotation: Sendable, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(SupervisedEstimatorToTemporalAdaptor(self)), _cmlcTEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Self.Annotation> where Other: SupervisedTemporalEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(SupervisedEstimatorToTemporalAdaptor(self)), _cmlcTSup(other)))
    }
}

extension UpdatableSupervisedEstimator {
    @preconcurrency public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other>, Self.Annotation> where Other: TemporalTransformer, Self.Annotation: Sendable, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(UpdatableSupervisedEstimatorToTemporalAdaptor(self)), _cmlcTTrans(other)))
    }

    @preconcurrency public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Self.Annotation> where Other: UpdatableTemporalEstimator, Self.Annotation: Sendable, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(UpdatableSupervisedEstimatorToTemporalAdaptor(self)), _cmlcTEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<TransformerToTemporalAdaptor<Self.Transformer>, Other.Transformer>, Self.Annotation> where Other: UpdatableSupervisedTemporalEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(UpdatableSupervisedEstimatorToTemporalAdaptor(self)), _cmlcTSupAtu(other)))
    }
}

// MARK: - estimadores temporais seguidos de outra etapa

extension TemporalEstimator {
    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other>>> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTTrans(TransformerToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>> where Other: Estimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTEst(EstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other>> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some TemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>> where Other: TemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTEst(other)))
    }

    @preconcurrency public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Other.Annotation> where Other: SupervisedEstimator, Other.Annotation: Sendable, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTSup(SupervisedEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: SupervisedTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTEst(self), _cmlcTSup(other)))
    }
}

extension UpdatableTemporalEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other>>> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTTrans(TransformerToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>> where Other: UpdatableEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTEstAtu(UpdatableEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other>> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>> where Other: UpdatableTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCEstimadorTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTEstAtu(other)))
    }

    @preconcurrency public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Other.Annotation> where Other: UpdatableSupervisedEstimator, Other.Annotation: Sendable, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTSupAtu(UpdatableSupervisedEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Other.Annotation> where Other: UpdatableSupervisedTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTEstAtu(self), _cmlcTSupAtu(other)))
    }
}

extension SupervisedTemporalEstimator {
    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other>>, Self.Annotation> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTTrans(TransformerToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Self.Annotation> where Other: Estimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTEst(EstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Self.Annotation> where Other: SupervisedEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTSup(SupervisedEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other>, Self.Annotation> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: TemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTEst(other)))
    }

    public func appending<Other>(_ other: Other) -> some SupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: SupervisedTemporalEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoT(etapa: _cmlcCompoeT(_cmlcTSup(self), _cmlcTSup(other)))
    }
}

extension UpdatableSupervisedTemporalEstimator {
    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other>>, Self.Annotation> where Other: CreateMLComponents.Transformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTTrans(TransformerToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Self.Annotation> where Other: UpdatableEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTEstAtu(UpdatableEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, TransformerToTemporalAdaptor<Other.Transformer>>, Self.Annotation> where Other: UpdatableSupervisedEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTSupAtu(UpdatableSupervisedEstimatorToTemporalAdaptor(other))))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other>, Self.Annotation> where Other: TemporalTransformer, Other.Input == Self.Transformer.Output {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTTrans(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableTemporalEstimator, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTEstAtu(other)))
    }

    public func appending<Other>(_ other: Other) -> some UpdatableSupervisedTemporalEstimator<ComposedTemporalTransformer<Self.Transformer, Other.Transformer>, Self.Annotation> where Other: UpdatableSupervisedTemporalEstimator, Self.Annotation == Other.Annotation, Self.Transformer.Output == Other.Transformer.Input {
        _CMLCSupervisionadoTAtu(etapa: _cmlcCompoeT(_cmlcTSupAtu(self), _cmlcTSupAtu(other)))
    }
}

// MARK: - erro absoluto de uma previsão

/// usado pelas funções de erro do SDK (o símbolo é exportado como @usableFromInline)
@usableFromInline internal func absoluteError<T>(_ p: AnnotatedPrediction<T, T>) -> T where T: FloatingPoint {
    Swift.abs(p.prediction - p.annotation)
}

// MARK: - VideoReaderError

/// erros da leitura de vídeo e da câmera (o VideoReader fica de fora: precisa de CIImage e do AVFoundation
/// completos)
public enum VideoReaderError: LocalizedError, Equatable, Sendable {
    case missingVideoTrack(URL)
    case cameraAuthorizationDenied
    case cameraAuthorizationRestricted
    case sourceCameraNotAvailable
    case frameRateNotSupported(Double)
    case captureSessionStopped

    public var errorDescription: String? { debugDescription }
}

extension VideoReaderError: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .missingVideoTrack(let u): return "The file at \(u.path) has no video track."
        case .cameraAuthorizationDenied: return "Camera access was denied."
        case .cameraAuthorizationRestricted: return "Camera access is restricted."
        case .sourceCameraNotAvailable: return "The requested camera is not available."
        case .frameRateNotSupported(let f): return "The frame rate \(f) is not supported by the camera."
        case .captureSessionStopped: return "The capture session stopped."
        }
    }
}
