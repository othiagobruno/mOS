// mOS — overlay Swift do CreateMLComponents (onda 11): regressão linear multivariada (MultivariateLinearRegressor) e
// previsão de séries temporais (LinearTimeSeriesForecaster), com as janelas anotadas e os lotes que as alimentam.
// O treino é na CPU: descida de gradiente Adam em minilotes sobre o erro quadrático médio, com a taxa de aprendizado,
// o tamanho do lote, o número de épocas e a parada antecipada da configuração (um evento por época com a perda).
// O peso é [saídas, entradas] e o viés [saídas], como no macOS; no previsor a entrada é a janela achatada
// (inputWindowSize × atributos) e a saída é forecastWindowSize × anotações.
// Fica de fora Model.export(to:): gravar o .mlmodel pede o codificador da especificação do CoreML, que o mOS não tem.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import CoreML

// MARK: - motor linear de várias saídas

internal struct _CMLCLinearMulti {
    var entradas: Int
    var saidas: Int
    var w: [Double]      // [saidas × entradas]
    var b: [Double]      // [saidas]

    init(entradas: Int, saidas: Int, gerador g: inout _CMLCAleatorio) {
        self.entradas = entradas
        self.saidas = saidas
        let lim = 1 / Double(Swift.max(1, entradas)).squareRoot()
        w = (0..<(entradas * saidas)).map { _ in Double.random(in: -lim...lim, using: &g) }
        b = [Double](repeating: 0, count: saidas)
    }

    init(entradas: Int, saidas: Int, w: [Double], b: [Double]) {
        self.entradas = entradas
        self.saidas = saidas
        self.w = w
        self.b = b
    }

    func prever(_ x: ArraySlice<Double>) -> [Double] {
        var o = b
        let base = x.startIndex
        for s in 0..<saidas {
            var acc = o[s]
            for e in 0..<entradas { acc += w[s * entradas + e] * x[base + e] }
            o[s] = acc
        }
        return o
    }

    /// erro quadrático médio sobre (linhas de x, linhas de y)
    func perda(_ x: [Double], _ y: [Double]) -> Double {
        let n = x.count / Swift.max(1, entradas)
        guard n > 0 else { return 0 }
        var s = 0.0
        for i in 0..<n {
            let p = prever(x[(i * entradas)..<((i + 1) * entradas)])
            for k in 0..<saidas { let e = p[k] - y[i * saidas + k]; s += e * e }
        }
        return s / Double(n * saidas)
    }

    /// gradiente do erro quadrático médio de um lote
    func gradiente(_ x: [Double], _ y: [Double], _ linhas: [Int]) -> ([Double], [Double], Double) {
        var gw = [Double](repeating: 0, count: w.count), gb = [Double](repeating: 0, count: saidas)
        var soma = 0.0
        let escala = 2 / Double(Swift.max(1, linhas.count * saidas))
        for i in linhas {
            let xi = x[(i * entradas)..<((i + 1) * entradas)]
            let p = prever(xi)
            for k in 0..<saidas {
                let e = p[k] - y[i * saidas + k]
                soma += e * e
                let g = e * escala
                gb[k] += g
                let base = xi.startIndex
                for j in 0..<entradas { gw[k * entradas + j] += g * xi[base + j] }
            }
        }
        return (gw, gb, soma / Double(Swift.max(1, linhas.count * saidas)))
    }
}

internal struct _CMLCAdam {
    var m: [Double]
    var v: [Double]
    var t = 0
    init(_ n: Int) {
        m = [Double](repeating: 0, count: n)
        v = [Double](repeating: 0, count: n)
    }
    mutating func passo(_ p: inout [Double], _ g: [Double], _ lr: Double) {
        t += 1
        let b1 = 0.9, b2 = 0.999
        let c1 = 1 - Foundation.pow(b1, Double(t)), c2 = 1 - Foundation.pow(b2, Double(t))
        for i in 0..<p.count {
            m[i] = b1 * m[i] + (1 - b1) * g[i]
            v[i] = b2 * v[i] + (1 - b2) * g[i] * g[i]
            p[i] -= lr * (m[i] / c1) / ((v[i] / c2).squareRoot() + 1e-8)
        }
    }
}

internal struct _CMLCTreinoLinear {
    var lote: Int
    var epocas: Int
    var tolerancia: Double
    var paciencia: Int
    var taxa: Double
    var semente: Int?
}

/// treina (ou continua) o modelo; x e y são linhas achatadas
internal func _cmlcTreinarLinear(_ modelo: _CMLCLinearMulti?, entradas: Int, saidas: Int, _ x: [Double], _ y: [Double],
                                 validacao: ([Double], [Double])?, _ c: _CMLCTreinoLinear, origem: String,
                                 _ h: EventHandler?) throws -> _CMLCLinearMulti {
    var g = _CMLCAleatorio(semente: c.semente ?? Int(truncatingIfNeeded: UInt64.random(in: 0...UInt64.max)))
    var m = modelo ?? _CMLCLinearMulti(entradas: entradas, saidas: saidas, gerador: &g)
    let n = x.count / Swift.max(1, entradas)
    guard n > 0 else { throw PipelineDataError.emptyInput(operation: "fitted") }
    var adamW = _CMLCAdam(m.w.count), adamB = _CMLCAdam(m.b.count)
    var ordem = Array(0..<n)
    let lote = Swift.max(1, c.lote)
    var melhor = Double.infinity, semMelhora = 0
    for epoca in 0..<Swift.max(1, c.epocas) {
        ordem.shuffle(using: &g)
        var soma = 0.0, lotes = 0
        var i = 0
        while i < n {
            let linhas = Array(ordem[i..<Swift.min(n, i + lote)])
            let (gw, gb, l) = m.gradiente(x, y, linhas)
            adamW.passo(&m.w, gw, c.taxa)
            adamB.passo(&m.b, gb, c.taxa)
            soma += l
            lotes += 1
            i += lote
        }
        if m.w.contains(where: { !$0.isFinite }) || m.b.contains(where: { !$0.isFinite }) { throw OptimizationError.numericOverflow }
        let perda = soma / Double(Swift.max(1, lotes))
        var mt: [MetricsKey: any Sendable] = [.trainingLoss: perda]
        var criterio = perda
        if let v = validacao, !v.0.isEmpty {
            let pv = m.perda(v.0, v.1)
            mt[.validationLoss] = pv
            criterio = pv
        }
        _cmlcProgresso(origem, epoca, c.epocas, h, mt)
        if criterio < melhor - c.tolerancia {
            melhor = criterio
            semMelhora = 0
        } else {
            semMelhora += 1
            if c.paciencia > 0, semMelhora >= c.paciencia { break }
        }
    }
    return m
}

internal func _cmlcEscalares<Scalar>(_ a: MLShapedArray<Scalar>) -> [Double] where Scalar: MLShapedArrayScalar & BinaryFloatingPoint {
    a.scalars.map { Double($0) }
}

// MARK: - configurações (os tipos estão no Onda8Visao)

extension MultivariateLinearRegressorConfiguration {
    internal var _treino: _CMLCTreinoLinear {
        _CMLCTreinoLinear(lote: batchSize, epocas: maximumIterationCount, tolerancia: Double(earlyStoppingTolerance),
                          paciencia: earlyStoppingIterationCount, taxa: Double(learningRate), semente: randomSeed)
    }
}

extension LinearTimeSeriesForecasterConfiguration {
    internal var _treino: _CMLCTreinoLinear {
        _CMLCTreinoLinear(lote: batchSize, epocas: maximumIterationCount, tolerancia: Double(earlyStoppingTolerance),
                          paciencia: earlyStoppingIterationCount, taxa: Double(learningRate), semente: randomSeed)
    }
}

// MARK: - MultivariateLinearRegressor

public struct MultivariateLinearRegressor<Scalar>: SupervisedEstimator, Sendable where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Transformer = MultivariateLinearRegressor<Scalar>.Model
    public typealias Feature = MLShapedArray<Scalar>
    public typealias Annotation = MLShapedArray<Scalar>

    public var configuration: MultivariateLinearRegressor<Scalar>.Configuration

    public init(configuration: MultivariateLinearRegressor<Scalar>.Configuration = Configuration()) {
        self.configuration = configuration
    }

    internal static func _achatar(_ itens: [AnnotatedFeature<Feature, Annotation>]) throws -> ([Double], [Double], Int, Int) {
        guard let p = itens.first else { throw PipelineDataError.emptyInput(operation: "fitted") }
        let e = p.feature.scalarCount, s = p.annotation.scalarCount
        var x: [Double] = [], y: [Double] = []
        x.reserveCapacity(e * itens.count)
        y.reserveCapacity(s * itens.count)
        for it in itens {
            guard it.feature.scalarCount == e else {
                throw PipelineDataError.incompatibleShape(it.feature.shape, debugDescription: "The input's last dimension should be \(e).")
            }
            guard it.annotation.scalarCount == s else {
                throw PipelineDataError.incompatibleShape(it.annotation.shape, debugDescription: "The annotation's last dimension should be \(s).")
            }
            x += _cmlcEscalares(it.feature)
            y += _cmlcEscalares(it.annotation)
        }
        return (x, y, e, s)
    }

    internal static func _lote(_ b: AnnotatedBatch<Scalar>) throws -> ([Double], [Double], Int, Int) {
        guard b.features.shape.count >= 2, b.annotations.shape.count >= 1 else {
            throw PipelineDataError.incompatibleShape(b.features.shape, debugDescription: "The features shaped array must have two dimensions.")
        }
        let n = b.features.shape[0]
        guard n > 0 else { throw PipelineDataError.emptyInput(operation: "fitted") }
        guard b.annotations.shape[0] == n else {
            throw PipelineDataError.incompatibleShape(b.annotations.shape, debugDescription: "The first dimension of the annotations shaped array must be equal to the first dimension of the features shaped array.")
        }
        return (_cmlcEscalares(b.features), _cmlcEscalares(b.annotations), b.features.scalarCount / n, b.annotations.scalarCount / n)
    }

    internal func _treinar(_ inicio: Model?, _ x: [Double], _ y: [Double], _ e: Int, _ s: Int, _ v: ([Double], [Double])?, _ h: EventHandler?) throws -> Model {
        let base = inicio.flatMap { $0._motor.entradas == e && $0._motor.saidas == s ? $0._motor : nil }
        return Model(_motor: try _cmlcTreinarLinear(base, entradas: e, saidas: s, x, y, validacao: v, configuration._treino,
                                                    origem: "MultivariateLinearRegressor", h))
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<Feature, Annotation>>, eventHandler: EventHandler? = nil) async throws -> MultivariateLinearRegressor<Scalar>.Model {
        let (x, y, e, s) = try Self._achatar(Array(input))
        return try _treinar(nil, x, y, e, s, nil, eventHandler)
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<Feature, Annotation>>, validateOn validation: some Sequence<AnnotatedFeature<Feature, Annotation>>, eventHandler: EventHandler? = nil) async throws -> MultivariateLinearRegressor<Scalar>.Model {
        let (x, y, e, s) = try Self._achatar(Array(input))
        let val = Array(validation)
        var v: ([Double], [Double])?
        if !val.isEmpty {
            let (xv, yv, ev, sv) = try Self._achatar(val)
            guard ev == e, sv == s else {
                throw PipelineDataError.incompatibleShape(val[0].feature.shape, debugDescription: "The input's last dimension should be \(e).")
            }
            v = (xv, yv)
        }
        return try _treinar(nil, x, y, e, s, v, eventHandler)
    }

    public func fitted(to input: AnnotatedBatch<Scalar>, validateOn validation: AnnotatedBatch<Scalar>?, eventHandler: EventHandler? = nil) async throws -> MultivariateLinearRegressor<Scalar>.Model {
        let (x, y, e, s) = try Self._lote(input)
        var v: ([Double], [Double])?
        if let validation {
            let (xv, yv, ev, sv) = try Self._lote(validation)
            guard ev == e, sv == s else {
                throw PipelineDataError.incompatibleShape(validation.features.shape, debugDescription: "The input's last dimension should be \(e).")
            }
            v = (xv, yv)
        }
        return try _treinar(nil, x, y, e, s, v, eventHandler)
    }

    public func encode(_ model: MultivariateLinearRegressor<Scalar>.Model, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_CMLCPesos(m: model._motor))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> MultivariateLinearRegressor<Scalar>.Model {
        Model(_motor: try decoder.decode(_CMLCPesos.self).motor)
    }
}

/// os pesos gravados pelos codificadores de estimador
internal struct _CMLCPesos: Codable {
    var inputSize: Int
    var outputSize: Int
    var weight: [Double]
    var bias: [Double]

    init(m: _CMLCLinearMulti) {
        inputSize = m.entradas
        outputSize = m.saidas
        weight = m.w
        bias = m.b
    }

    var motor: _CMLCLinearMulti {
        get throws {
            guard weight.count == inputSize * outputSize, bias.count == outputSize else {
                throw EstimatorEncodingError.invalidState(debugDescription: "The weight and bias don't match the model size.")
            }
            return _CMLCLinearMulti(entradas: inputSize, saidas: outputSize, w: weight, b: bias)
        }
    }
}

extension MultivariateLinearRegressor: UpdatableSupervisedEstimator {
    /// modelo vazio: o primeiro update tira os tamanhos dos dados
    public func makeTransformer() -> MultivariateLinearRegressor<Scalar>.Model {
        Model(_motor: _CMLCLinearMulti(entradas: 0, saidas: 0, w: [], b: []))
    }

    public func update(_ model: inout MultivariateLinearRegressor<Scalar>.Model, with input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws {
        let (x, y, e, s) = try Self._achatar(Array(input))
        model = try _treinar(model, x, y, e, s, nil, eventHandler)
    }

    /// um passo de gradiente no lote; devolve a perda do lote antes do passo
    public func update(_ model: inout MultivariateLinearRegressor<Scalar>.Model, with input: AnnotatedBatch<Scalar>) async throws -> Scalar {
        let (x, y, e, s) = try Self._lote(input)
        var m = model._motor
        if m.entradas != e || m.saidas != s {
            guard m.w.isEmpty else {
                throw PipelineDataError.incompatibleShape(input.features.shape, debugDescription: "The input's last dimension should be \(m.entradas).")
            }
            var g = _CMLCAleatorio(semente: configuration.randomSeed ?? 0)
            m = _CMLCLinearMulti(entradas: e, saidas: s, gerador: &g)
        }
        let (gw, gb, perda) = m.gradiente(x, y, Array(0..<(x.count / Swift.max(1, e))))
        let lr = Double(configuration.learningRate)
        for i in 0..<m.w.count { m.w[i] -= lr * gw[i] }
        for i in 0..<m.b.count { m.b[i] -= lr * gb[i] }
        model = Model(_motor: m)
        return Scalar(perda)
    }

    public func encodeWithOptimizer(_ model: MultivariateLinearRegressor<Scalar>.Model, to encoder: inout any EstimatorEncoder) throws {
        try encode(model, to: &encoder)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterationCount))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> MultivariateLinearRegressor<Scalar>.Model {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension MultivariateLinearRegressor {
    public typealias Configuration = MultivariateLinearRegressorConfiguration
}

extension MultivariateLinearRegressor {
    public struct Model: CreateMLComponents.Transformer, Sendable {
        public typealias Input = MLShapedArray<Scalar>
        public typealias Output = MLShapedArray<Scalar>

        internal var _motor: _CMLCLinearMulti

        internal init(_motor: _CMLCLinearMulti) { self._motor = _motor }

        public var inputSize: Int { _motor.entradas }
        public var outputSize: Int { _motor.saidas }
        public var weight: MLShapedArray<Scalar> {
            MLShapedArray(scalars: _motor.w.map { Scalar($0) }, shape: [_motor.saidas, _motor.entradas])
        }
        public var bias: MLShapedArray<Scalar>? {
            MLShapedArray(scalars: _motor.b.map { Scalar($0) }, shape: [_motor.saidas])
        }

        /// peso [saídas, entradas]; sem viés, o viés é zero
        public init(weight: MLShapedArray<Scalar>, bias: MLShapedArray<Scalar>?) {
            let s = weight.shape.count >= 2 ? weight.shape[weight.shape.count - 2] : 1
            let e = weight.shape.last ?? 0
            _motor = _CMLCLinearMulti(entradas: e, saidas: s, w: _cmlcEscalares(weight),
                                      b: bias.map { _cmlcEscalares($0) } ?? [Double](repeating: 0, count: s))
        }

        /// a última dimensão da entrada é inputSize; as outras ficam e a última vira outputSize
        public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> MLShapedArray<Scalar> {
            guard let ultima = input.shape.last, ultima == inputSize, inputSize > 0 else {
                throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "The input's last dimension should be \(inputSize).")
            }
            let x = _cmlcEscalares(input)
            let n = x.count / inputSize
            var o: [Scalar] = []
            o.reserveCapacity(n * outputSize)
            for i in 0..<n { o += _motor.prever(x[(i * inputSize)..<((i + 1) * inputSize)]).map { Scalar($0) } }
            return MLShapedArray(scalars: o, shape: Array(input.shape.dropLast()) + [outputSize])
        }
    }
}

// MARK: - janelas anotadas

/// janelas de uma série [passos, atributos] com as anotações [passos, anotações] dos passos seguintes
internal func _cmlcJanelas<Scalar>(_ f: MLShapedArray<Scalar>, _ a: MLShapedArray<Scalar>, entrada: Int, previsao: Int, passo: Int) throws -> [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>]
    where Scalar: MLShapedArrayScalar {
    guard entrada > 0, previsao > 0, passo > 0 else {
        throw PipelineDataError.incompatibleConfiguration(operation: "TimeSeriesForecasterAnnotatedWindows", debugDescription: "The window sizes and stride must be positive.")
    }
    guard f.shape.count == 2 else {
        throw PipelineDataError.incompatibleShape(f.shape, debugDescription: "The features shaped array must have two dimensions.")
    }
    guard a.shape.count == 2 else {
        throw PipelineDataError.incompatibleShape(a.shape, debugDescription: "The annotations shaped array must have two dimensions.")
    }
    guard a.shape[0] == f.shape[0] else {
        throw PipelineDataError.incompatibleShape(a.shape, debugDescription: "The first dimension of the annotations shaped array must be equal to the first dimension of the features shaped array.")
    }
    let t = f.shape[0], nf = f.shape[1], na = a.shape[1]
    let fs = f.scalars, as_ = a.scalars
    var o: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>] = []
    var i = 0
    while i + entrada + previsao <= t {
        let x = MLShapedArray(scalars: fs[(i * nf)..<((i + entrada) * nf)], shape: [entrada, nf])
        let y = MLShapedArray(scalars: as_[((i + entrada) * na)..<((i + entrada + previsao) * na)], shape: [previsao, na])
        o.append(AnnotatedFeature(feature: x, annotation: y))
        i += passo
    }
    return o
}

public struct TimeSeriesForecasterAnnotatedWindows<Scalar>: Sequence, @unchecked Sendable where Scalar: MLShapedArrayScalar {
    public typealias Element = AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>

    public let features: MLShapedArray<Scalar>
    public let annotations: MLShapedArray<Scalar>
    public let inputWindowSize: Int
    public let forecastWindowSize: Int
    public var stride: Int
    public var shufflesElements: Bool

    public init(features: MLShapedArray<Scalar>, annotations: MLShapedArray<Scalar>, inputWindowSize: Int, forecastWindowSize: Int, stride: Int = 1, shufflesElements: Bool = true) throws {
        _ = try _cmlcJanelas(MLShapedArray<Scalar>(scalars: [Scalar](), shape: [0, features.shape.last ?? 0]),
                             MLShapedArray<Scalar>(scalars: [Scalar](), shape: [0, annotations.shape.last ?? 0]),
                             entrada: inputWindowSize, previsao: forecastWindowSize, passo: stride)
        guard features.shape.count == 2 else {
            throw PipelineDataError.incompatibleShape(features.shape, debugDescription: "The features shaped array must have two dimensions.")
        }
        guard annotations.shape.count == 2, annotations.shape[0] == features.shape[0] else {
            throw PipelineDataError.incompatibleShape(annotations.shape, debugDescription: "The first dimension of the annotations shaped array must be equal to the first dimension of the features shaped array.")
        }
        self.features = features
        self.annotations = annotations
        self.inputWindowSize = inputWindowSize
        self.forecastWindowSize = forecastWindowSize
        self.stride = stride
        self.shufflesElements = shufflesElements
    }

    public var underestimatedCount: Int {
        let t = features.shape.first ?? 0
        let ultimo = t - inputWindowSize - forecastWindowSize
        return ultimo < 0 || stride <= 0 ? 0 : ultimo / stride + 1
    }

    public func makeIterator() -> TimeSeriesForecasterAnnotatedWindows<Scalar>.Iterator {
        var j = (try? _cmlcJanelas(features, annotations, entrada: inputWindowSize, previsao: forecastWindowSize, passo: stride)) ?? []
        if shufflesElements { j.shuffle() }
        return Iterator(_itens: j)
    }
}

extension TimeSeriesForecasterAnnotatedWindows {
    public struct Iterator: IteratorProtocol, @unchecked Sendable {
        internal var _itens: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>]
        internal var _i = 0

        public mutating func next() -> AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>? {
            guard _i < _itens.count else { return nil }
            defer { _i += 1 }
            return _itens[_i]
        }

        public typealias Element = AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>
    }
}

// MARK: - lotes

public struct TimeSeriesForecasterBatches<Scalar>: Sequence, @unchecked Sendable where Scalar: MLShapedArrayScalar {
    public typealias Element = AnnotatedBatch<Scalar>

    public let features: MLShapedArray<Scalar>
    public let annotations: MLShapedArray<Scalar>
    public let batchSize: Int
    public let inputWindowSize: Int
    public let forecastWindowSize: Int
    public var shufflesBatches: Bool

    public init(features: MLShapedArray<Scalar>, annotations: MLShapedArray<Scalar>, batchSize: Int, inputWindowSize: Int, forecastWindowSize: Int, shufflesBatches: Bool = true) throws {
        guard batchSize > 0 else {
            throw PipelineDataError.incompatibleConfiguration(operation: "TimeSeriesForecasterBatches", debugDescription: "The batch size must be positive.")
        }
        _ = try TimeSeriesForecasterAnnotatedWindows(features: features, annotations: annotations, inputWindowSize: inputWindowSize,
                                                     forecastWindowSize: forecastWindowSize, stride: 1, shufflesElements: false)
        self.features = features
        self.annotations = annotations
        self.batchSize = batchSize
        self.inputWindowSize = inputWindowSize
        self.forecastWindowSize = forecastWindowSize
        self.shufflesBatches = shufflesBatches
    }

    public var underestimatedCount: Int {
        let t = features.shape.first ?? 0
        let janelas = Swift.max(0, t - inputWindowSize - forecastWindowSize + 1)
        return (janelas + batchSize - 1) / batchSize
    }

    public func makeIterator() -> TimeSeriesForecasterBatches<Scalar>.Iterator {
        var j = (try? _cmlcJanelas(features, annotations, entrada: inputWindowSize, previsao: forecastWindowSize, passo: 1)) ?? []
        if shufflesBatches { j.shuffle() }
        var lotes: [AnnotatedBatch<Scalar>] = []
        let nf = features.shape.last ?? 0, na = annotations.shape.last ?? 0
        var i = 0
        while i < j.count {
            let parte = j[i..<Swift.min(j.count, i + batchSize)]
            lotes.append(AnnotatedBatch(features: MLShapedArray(scalars: parte.flatMap { $0.feature.scalars }, shape: [parte.count, inputWindowSize, nf]),
                                        annotations: MLShapedArray(scalars: parte.flatMap { $0.annotation.scalars }, shape: [parte.count, forecastWindowSize, na])))
            i += batchSize
        }
        return Iterator(_lotes: lotes)
    }
}

extension TimeSeriesForecasterBatches {
    public struct Iterator: IteratorProtocol, @unchecked Sendable {
        internal var _lotes: [AnnotatedBatch<Scalar>]
        internal var _i = 0

        public mutating func next() -> AnnotatedBatch<Scalar>? {
            guard _i < _lotes.count else { return nil }
            defer { _i += 1 }
            return _lotes[_i]
        }

        public typealias Element = AnnotatedBatch<Scalar>
    }
}

// MARK: - LinearTimeSeriesForecaster

public struct LinearTimeSeriesForecaster<Scalar>: SupervisedEstimator, Sendable where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Annotation = MLShapedArray<Scalar>
    public typealias Transformer = LinearTimeSeriesForecaster<Scalar>.Model

    public let configuration: LinearTimeSeriesForecaster<Scalar>.Configuration

    public var inputWindowSize: Int { configuration.inputWindowSize }
    public var forecastWindowSize: Int { configuration.forecastWindowSize }

    public init(configuration: LinearTimeSeriesForecaster<Scalar>.Configuration) {
        self.configuration = configuration
    }

    /// os passos (atributo [F], anotação [A] de cada instante) viram janelas com passo 1
    internal func _janelasDePassos(_ passos: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>]) throws -> [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>] {
        guard let p = passos.first else { throw PipelineDataError.emptyInput(operation: "fitted") }
        guard p.feature.shape.count == 1 else {
            throw PipelineDataError.incompatibleShape(p.feature.shape, debugDescription: "Features must be one-dimensional.")
        }
        guard p.annotation.shape.count == 1 else {
            throw PipelineDataError.incompatibleShape(p.annotation.shape, debugDescription: "Annotations must be one-dimensional.")
        }
        let nf = p.feature.scalarCount, na = p.annotation.scalarCount
        var fs: [Scalar] = [], an: [Scalar] = []
        for x in passos {
            guard x.feature.scalarCount == nf, x.feature.shape.count == 1 else {
                throw PipelineDataError.incompatibleShape(x.feature.shape, debugDescription: "Features must be one-dimensional.")
            }
            guard x.annotation.scalarCount == na, x.annotation.shape.count == 1 else {
                throw PipelineDataError.incompatibleShape(x.annotation.shape, debugDescription: "Annotations must be one-dimensional.")
            }
            fs += x.feature.scalars
            an += x.annotation.scalars
        }
        return try _cmlcJanelas(MLShapedArray(scalars: fs, shape: [passos.count, nf]), MLShapedArray(scalars: an, shape: [passos.count, na]),
                                entrada: inputWindowSize, previsao: forecastWindowSize, passo: 1)
    }

    internal func _achatar(_ janelas: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>]) throws -> ([Double], [Double], Int, Int) {
        guard let p = janelas.first else { throw PipelineDataError.emptyInput(operation: "fitted") }
        guard p.feature.shape.count == 2, p.feature.shape[0] == inputWindowSize else {
            throw PipelineDataError.incompatibleShape(p.feature.shape, debugDescription: "Input shape must be [\(inputWindowSize), featureSize].")
        }
        guard p.annotation.shape.count == 2, p.annotation.shape[0] == forecastWindowSize else {
            throw PipelineDataError.incompatibleShape(p.annotation.shape, debugDescription: "Annotation shape must be [\(forecastWindowSize), annotationSize].")
        }
        let nf = p.feature.shape[1], na = p.annotation.shape[1]
        var x: [Double] = [], y: [Double] = []
        for j in janelas {
            guard j.feature.shape == p.feature.shape else {
                throw PipelineDataError.incompatibleShape(j.feature.shape, debugDescription: "Input shape must be [\(inputWindowSize), \(nf)].")
            }
            guard j.annotation.shape == p.annotation.shape else {
                throw PipelineDataError.incompatibleShape(j.annotation.shape, debugDescription: "Annotation shape must be [\(forecastWindowSize), \(na)].")
            }
            x += _cmlcEscalares(j.feature)
            y += _cmlcEscalares(j.annotation)
        }
        return (x, y, nf, na)
    }

    internal func _treinar(_ inicio: Model?, _ janelas: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>],
                           _ val: [AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>]?, _ h: EventHandler?) throws -> Model {
        let (x, y, nf, na) = try _achatar(janelas)
        var v: ([Double], [Double])?
        if let val, !val.isEmpty {
            let (xv, yv, nfv, nav) = try _achatar(val)
            guard nfv == nf, nav == na else {
                throw PipelineDataError.incompatibleShape(val[0].feature.shape, debugDescription: "Input shape must be [\(inputWindowSize), \(nf)].")
            }
            v = (xv, yv)
        }
        let e = inputWindowSize * nf, s = forecastWindowSize * na
        let base = inicio.flatMap { $0._motor.entradas == e && $0._motor.saidas == s ? $0._motor : nil }
        let m = try _cmlcTreinarLinear(base, entradas: e, saidas: s, x, y, validacao: v, configuration._treino, origem: "LinearTimeSeriesForecaster", h)
        return Model(_motor: m, _atributos: nf, _anotacoes: na, _entrada: inputWindowSize, _previsao: forecastWindowSize, stride: inicio?.stride ?? 1)
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws -> LinearTimeSeriesForecaster<Scalar>.Model {
        try _treinar(nil, try _janelasDePassos(Array(input)), nil, eventHandler)
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, validateOn validation: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws -> LinearTimeSeriesForecaster<Scalar>.Model {
        let v = Array(validation)
        return try _treinar(nil, try _janelasDePassos(Array(input)), v.isEmpty ? nil : try _janelasDePassos(v), eventHandler)
    }

    public func fitted(toWindows input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws -> LinearTimeSeriesForecaster<Scalar>.Model {
        try _treinar(nil, Array(input), nil, eventHandler)
    }

    public func fitted(toWindows input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, validateOn validation: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws -> LinearTimeSeriesForecaster<Scalar>.Model {
        try _treinar(nil, Array(input), Array(validation), eventHandler)
    }
}

internal struct _CMLCPrevisor: Codable {
    var pesos: _CMLCPesos
    var featureSize: Int
    var annotationSize: Int
    var inputWindowSize: Int
    var forecastWindowSize: Int
    var stride: Int
}

extension LinearTimeSeriesForecaster {
    public func encode(_ model: LinearTimeSeriesForecaster<Scalar>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(_CMLCPrevisor(pesos: _CMLCPesos(m: model._motor), featureSize: model._atributos, annotationSize: model._anotacoes,
                                         inputWindowSize: model._entrada, forecastWindowSize: model._previsao, stride: model.stride))
    }

    public func decode(from decoder: inout any EstimatorDecoder) throws -> LinearTimeSeriesForecaster<Scalar>.Transformer {
        let d = try decoder.decode(_CMLCPrevisor.self)
        return Model(_motor: try d.pesos.motor, _atributos: d.featureSize, _anotacoes: d.annotationSize, _entrada: d.inputWindowSize,
                     _previsao: d.forecastWindowSize, stride: d.stride)
    }

    public func encodeWithOptimizer(_ model: LinearTimeSeriesForecaster<Scalar>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encode(model, to: &encoder)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterationCount))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> LinearTimeSeriesForecaster<Scalar>.Transformer {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension LinearTimeSeriesForecaster {
    public typealias Configuration = LinearTimeSeriesForecasterConfiguration
}

extension LinearTimeSeriesForecaster {
    public struct Model: CreateMLComponents.Transformer, Sendable {
        public typealias Input = MLShapedArray<Scalar>
        public typealias Output = MLShapedArray<Scalar>

        internal var _motor: _CMLCLinearMulti
        internal var _atributos: Int
        internal var _anotacoes: Int
        internal var _entrada: Int
        internal var _previsao: Int

        public var featureSize: Int { _atributos }
        public var annotationSize: Int { _anotacoes }
        public var inputWindowSize: Int { _entrada }
        public var forecastWindowSize: Int { _previsao }
        public var stride: Int

        internal init(_motor: _CMLCLinearMulti, _atributos: Int, _anotacoes: Int, _entrada: Int, _previsao: Int, stride: Int) {
            self._motor = _motor
            self._atributos = _atributos
            self._anotacoes = _anotacoes
            self._entrada = _entrada
            self._previsao = _previsao
            self.stride = stride
        }

        public var weight: MLShapedArray<Scalar> {
            MLShapedArray(scalars: _motor.w.map { Scalar($0) }, shape: [_motor.saidas, _motor.entradas])
        }

        public var bias: MLShapedArray<Scalar>? {
            MLShapedArray(scalars: _motor.b.map { Scalar($0) }, shape: [_motor.saidas])
        }

        internal func _janela(_ x: ArraySlice<Double>) -> MLShapedArray<Scalar> {
            MLShapedArray(scalars: _motor.prever(x).map { Scalar($0) }, shape: [_previsao, _anotacoes])
        }

        /// as previsões de cada janela de uma série [passos, atributos], andando `stride` passos
        internal func _serie(_ x: [Double], passos: Int) -> [MLShapedArray<Scalar>] {
            var o: [MLShapedArray<Scalar>] = []
            var i = 0
            let passo = Swift.max(1, stride)
            while i + _entrada <= passos {
                o.append(_janela(x[(i * _atributos)..<((i + _entrada) * _atributos)]))
                i += passo
            }
            return o
        }

        public func applied(to input: some Sequence<MLShapedArray<Scalar>>, eventHandler: EventHandler? = nil) async throws -> [MLShapedArray<Scalar>] {
            var x: [Double] = []
            var n = 0
            for p in input {
                guard p.scalarCount == _atributos else {
                    throw PipelineDataError.incompatibleShape(p.shape, debugDescription: "Input shape must be [\(_atributos)].")
                }
                x += _cmlcEscalares(p)
                n += 1
            }
            return _serie(x, passos: n)
        }

        /// série [passos, atributos] → [janelas, forecastWindowSize, anotações]
        public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> MLShapedArray<Scalar> {
            guard input.shape.count == 2, input.shape[1] == _atributos else {
                throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Input shape must be [N, featureSize].")
            }
            let r = _serie(_cmlcEscalares(input), passos: input.shape[0])
            return MLShapedArray(scalars: r.flatMap { $0.scalars }, shape: [r.count, _previsao, _anotacoes])
        }

        public func applied(toWindow input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> MLShapedArray<Scalar> {
            guard input.shape == [_entrada, _atributos] else {
                throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Input shape must be [\(_entrada), \(_atributos)].")
            }
            return _janela(_cmlcEscalares(input)[...])
        }
    }
}

extension LinearTimeSeriesForecaster.Model: TemporalTransformer {
    public typealias OutputSequence = AnyTemporalSequence<MLShapedArray<Scalar>>

    /// uma previsão por janela de inputWindowSize passos; o segmento vai do primeiro ao último passo da janela
    public func applied(to input: some TemporalSequence<MLShapedArray<Scalar>>, eventHandler: EventHandler? = nil) async throws -> AnyTemporalSequence<MLShapedArray<Scalar>> {
        var passos: [TemporalFeature<MLShapedArray<Scalar>>] = []
        for try await p in input {
            guard p.feature.scalarCount == _atributos else {
                throw PipelineDataError.incompatibleShape(p.feature.shape, debugDescription: "Input shape must be [\(_atributos)].")
            }
            passos.append(p)
        }
        var o: [TemporalFeature<MLShapedArray<Scalar>>] = []
        var i = 0
        while i + _entrada <= passos.count {
            let x = passos[i..<(i + _entrada)].flatMap { _cmlcEscalares($0.feature) }
            o.append(TemporalFeature(id: _cmlcIdJanela(passos[i].id, passos[i + _entrada - 1].id), feature: _janela(x[...])))
            i += Swift.max(1, stride)
        }
        return AnyTemporalSequence(o)
    }
}

extension LinearTimeSeriesForecaster: UpdatableSupervisedEstimator {
    /// modelo vazio: o primeiro update tira os tamanhos dos dados
    public func makeTransformer() -> LinearTimeSeriesForecaster<Scalar>.Model {
        Model(_motor: _CMLCLinearMulti(entradas: 0, saidas: 0, w: [], b: []), _atributos: 0, _anotacoes: 0,
              _entrada: inputWindowSize, _previsao: forecastWindowSize, stride: 1)
    }

    public func update(_ model: inout LinearTimeSeriesForecaster<Scalar>.Model, with input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws {
        model = try _treinar(model, try _janelasDePassos(Array(input)), nil, eventHandler)
    }

    public func update(_ model: inout LinearTimeSeriesForecaster<Scalar>.Model, withWindows windows: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, MLShapedArray<Scalar>>>, eventHandler: EventHandler? = nil) async throws {
        model = try _treinar(model, Array(windows), nil, eventHandler)
    }

    /// um passo de gradiente num lote [lote, janela, atributos] / [lote, previsão, anotações]; devolve a perda antes do passo
    public func update(_ model: inout LinearTimeSeriesForecaster<Scalar>.Transformer, with input: AnnotatedBatch<Scalar>) async throws -> Scalar {
        let f = input.features, a = input.annotations
        guard f.shape.count == 3, f.shape[1] == inputWindowSize else {
            throw PipelineDataError.incompatibleShape(f.shape, debugDescription: "Input shape must be [batchSize, \(inputWindowSize), featureSize].")
        }
        guard a.shape.count == 3, a.shape[0] == f.shape[0], a.shape[1] == forecastWindowSize else {
            throw PipelineDataError.incompatibleShape(a.shape, debugDescription: "Annotation shape must be [batchSize, \(forecastWindowSize), annotationSize].")
        }
        let n = f.shape[0], nf = f.shape[2], na = a.shape[2]
        guard n > 0 else { throw PipelineDataError.emptyInput(operation: "update") }
        let e = inputWindowSize * nf, s = forecastWindowSize * na
        var m = model._motor
        if m.entradas != e || m.saidas != s {
            guard m.w.isEmpty else {
                throw PipelineDataError.incompatibleShape(f.shape, debugDescription: "Input shape must be [batchSize, \(inputWindowSize), \(model._atributos)].")
            }
            var g = _CMLCAleatorio(semente: configuration.randomSeed ?? 0)
            m = _CMLCLinearMulti(entradas: e, saidas: s, gerador: &g)
        }
        let (gw, gb, perda) = m.gradiente(_cmlcEscalares(f), _cmlcEscalares(a), Array(0..<n))
        let lr = Double(configuration.learningRate)
        for i in 0..<m.w.count { m.w[i] -= lr * gw[i] }
        for i in 0..<m.b.count { m.b[i] -= lr * gb[i] }
        model = Model(_motor: m, _atributos: nf, _anotacoes: na, _entrada: inputWindowSize, _previsao: forecastWindowSize, stride: model.stride)
        return Scalar(perda)
    }
}
