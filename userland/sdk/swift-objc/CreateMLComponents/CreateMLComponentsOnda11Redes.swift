// mOS — overlay Swift do CreateMLComponents (onda 11): redes densas (FullyConnectedNetworkClassifier, Regressor e
// MultiLabelClassifier, com os modelos) e o TimeSeriesClassifier. O treino é na CPU: camadas densas com ReLU nas
// ocultas, dropout no treino, Adam em minilotes, softmax e entropia cruzada (classe), erro quadrático (regressão) ou
// sigmoide por rótulo (multi-rótulo), um evento por época e parada antecipada pela perda de validação.
// O TimeSeriesClassifier do mOS resume cada sequência [passos, atributos] (média, desvio, mínimo, máximo e inclinação
// de cada atributo) e treina uma rede densa sobre o resumo; a rede do macOS é outra, então os números não coincidem.
// Fica de fora TimeSeriesClassifier.Model.export(to:): gravar o .mlmodel pede o codificador do CoreML.
// Assinaturas do CreateMLComponents.swiftinterface do SDK; o código é do mOS.
import Foundation
import CoreML

// MARK: - rede densa

internal struct _CMLCCamada: Codable {
    var entradas: Int
    var saidas: Int
    var w: [Double]   // [saidas × entradas]
    var b: [Double]

    private enum CodingKeys: String, CodingKey { case weight, bias }

    init(entradas: Int, saidas: Int, gerador g: inout _CMLCAleatorio) {
        self.entradas = entradas
        self.saidas = saidas
        let lim = (6 / Double(Swift.max(1, entradas))).squareRoot()
        w = (0..<(entradas * saidas)).map { _ in Double.random(in: -lim...lim, using: &g) }
        b = [Double](repeating: 0, count: saidas)
    }

    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(MLShapedArray<Float>(scalars: w.map { Float($0) }, shape: [saidas, entradas]), forKey: .weight)
        try c.encode(MLShapedArray<Float>(scalars: b.map { Float($0) }, shape: [saidas]), forKey: .bias)
    }

    init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let pw = try c.decode(MLShapedArray<Float>.self, forKey: .weight)
        let pb = try c.decode(MLShapedArray<Float>.self, forKey: .bias)
        guard pw.shape.count == 2, pb.shape == [pw.shape[0]] else {
            throw DecodingError.dataCorruptedError(forKey: .weight, in: c, debugDescription: "The layer weight and bias don't match.")
        }
        saidas = pw.shape[0]
        entradas = pw.shape[1]
        w = pw.scalars.map { Double($0) }
        b = pb.scalars.map { Double($0) }
    }
}

internal enum _CMLCSaida: Int, Codable {
    case softmax, linear, sigmoide
}

internal struct _CMLCRede: Codable {
    var layers: [_CMLCCamada]

    var entradas: Int { layers.first?.entradas ?? 0 }
    var saidas: Int { layers.last?.saidas ?? 0 }
    var vazia: Bool { layers.isEmpty }

    init(tamanhos: [Int], semente: Int) {
        var g = _CMLCAleatorio(semente: semente)
        layers = []
        for i in 0..<(tamanhos.count - 1) { layers.append(_CMLCCamada(entradas: tamanhos[i], saidas: tamanhos[i + 1], gerador: &g)) }
    }

    init() { layers = [] }

    /// ativações de cada camada (a última sem a função de saída); máscara de dropout nas ocultas
    func avancar(_ x: [Double], dropout: Double, gerador: inout _CMLCAleatorio) -> [[Double]] {
        var a = [x]
        for (i, c) in layers.enumerated() {
            let ent = a[a.count - 1]
            var z = c.b
            for s in 0..<c.saidas {
                var acc = z[s]
                let base = s * c.entradas
                for e in 0..<c.entradas { acc += c.w[base + e] * ent[e] }
                z[s] = acc
            }
            if i < layers.count - 1 {
                for s in 0..<z.count {
                    var v = Swift.max(0, z[s])
                    if dropout > 0 { v = Double.random(in: 0..<1, using: &gerador) < dropout ? 0 : v / (1 - dropout) }
                    z[s] = v
                }
            }
            a.append(z)
        }
        return a
    }

    func saida(_ x: [Double], _ tipo: _CMLCSaida) -> [Double] {
        var g = _CMLCAleatorio(semente: 0)
        let z = avancar(x, dropout: 0, gerador: &g).last ?? []
        switch tipo {
        case .softmax: return _cmlcSoftmax(z)
        case .linear: return z
        case .sigmoide: return z.map { 1 / (1 + Foundation.exp(-$0)) }
        }
    }
}

/// alvo de um exemplo: índice da classe, valor, ou vetor 0/1 dos rótulos
internal enum _CMLCAlvo {
    case classe(Int)
    case valor(Double)
    case rotulos([Double])
}

internal func _cmlcPerdaRede(_ p: [Double], _ alvo: _CMLCAlvo) -> Double {
    switch alvo {
    case .classe(let k): return -Foundation.log(Swift.max(p[k], 1e-12))
    case .valor(let y): let e = p[0] - y; return e * e
    case .rotulos(let y):
        var s = 0.0
        for i in 0..<y.count { s -= y[i] * Foundation.log(Swift.max(p[i], 1e-12)) + (1 - y[i]) * Foundation.log(Swift.max(1 - p[i], 1e-12)) }
        return s / Double(Swift.max(1, y.count))
    }
}

internal struct _CMLCTreinoRede {
    var ocultas: [Int]
    var taxa: Double
    var epocas: Int
    var dropout: Double
    var lote: Int
    var tolerancia: Double
    var paciencia: Int
    var semente: Int
}

/// treina (ou continua) a rede; devolve a rede treinada
internal func _cmlcTreinarRede(_ inicio: _CMLCRede?, _ x: [[Double]], _ y: [_CMLCAlvo], saidas: Int, tipo: _CMLCSaida,
                               validacao: ([[Double]], [_CMLCAlvo])?, _ c: _CMLCTreinoRede, origem: String,
                               metricas: (_ rede: _CMLCRede, _ x: [[Double]], _ y: [_CMLCAlvo]) -> [MetricsKey: any Sendable],
                               metricasValidacao: (_ rede: _CMLCRede, _ x: [[Double]], _ y: [_CMLCAlvo]) -> [MetricsKey: any Sendable],
                               _ h: EventHandler?) throws -> _CMLCRede {
    guard let d = x.first?.count, !x.isEmpty else { throw PipelineDataError.emptyInput(operation: "fitted") }
    var rede = inicio.flatMap { !$0.vazia && $0.entradas == d && $0.saidas == saidas ? $0 : nil }
        ?? _CMLCRede(tamanhos: [d] + c.ocultas.filter { $0 > 0 } + [saidas], semente: c.semente)
    var g = _CMLCAleatorio(semente: c.semente &+ 1)
    var adam = rede.layers.map { (_CMLCAdam($0.w.count), _CMLCAdam($0.b.count)) }
    var ordem = Array(0..<x.count)
    let lote = Swift.max(1, c.lote)
    var melhor = Double.infinity, semMelhora = 0
    var melhorRede = rede
    for epoca in 1...Swift.max(1, c.epocas) {
        ordem.shuffle(using: &g)
        var somaPerda = 0.0
        var i = 0
        while i < ordem.count {
            let linhas = ordem[i..<Swift.min(ordem.count, i + lote)]
            var gw = rede.layers.map { [Double](repeating: 0, count: $0.w.count) }
            var gb = rede.layers.map { [Double](repeating: 0, count: $0.b.count) }
            for r in linhas {
                let a = rede.avancar(x[r], dropout: c.dropout, gerador: &g)
                let z = a[a.count - 1]
                // delta da saída (função de saída + perda juntas)
                var delta: [Double]
                switch (tipo, y[r]) {
                case (.softmax, .classe(let k)):
                    let p = _cmlcSoftmax(z)
                    somaPerda += -Foundation.log(Swift.max(p[k], 1e-12))
                    delta = p
                    delta[k] -= 1
                case (.linear, .valor(let alvo)):
                    let e = z[0] - alvo
                    somaPerda += e * e
                    delta = [2 * e]
                case (.sigmoide, .rotulos(let alvo)):
                    let p = z.map { 1 / (1 + Foundation.exp(-$0)) }
                    somaPerda += _cmlcPerdaRede(p, .rotulos(alvo))
                    delta = (0..<p.count).map { (p[$0] - alvo[$0]) / Double(Swift.max(1, p.count)) }
                default:
                    throw PipelineDataError.missingAnnotation(operation: "fitted")
                }
                for l in stride(from: rede.layers.count - 1, through: 0, by: -1) {
                    let cam = rede.layers[l]
                    let ent = a[l]
                    for s in 0..<cam.saidas {
                        let ds = delta[s]
                        if ds == 0 { continue }
                        gb[l][s] += ds
                        let base = s * cam.entradas
                        for e in 0..<cam.entradas { gw[l][base + e] += ds * ent[e] }
                    }
                    if l > 0 {
                        var nd = [Double](repeating: 0, count: cam.entradas)
                        for s in 0..<cam.saidas {
                            let ds = delta[s]
                            if ds == 0 { continue }
                            let base = s * cam.entradas
                            for e in 0..<cam.entradas { nd[e] += cam.w[base + e] * ds }
                        }
                        // derivada da ReLU (e do dropout, que zerou a ativação)
                        for e in 0..<nd.count where ent[e] <= 0 { nd[e] = 0 }
                        delta = nd
                    }
                }
            }
            let n = Double(linhas.count)
            for l in 0..<rede.layers.count {
                adam[l].0.passo(&rede.layers[l].w, gw[l].map { $0 / n }, c.taxa)
                adam[l].1.passo(&rede.layers[l].b, gb[l].map { $0 / n }, c.taxa)
            }
            i += lote
        }
        if rede.layers.contains(where: { $0.w.contains { !$0.isFinite } }) { throw OptimizationError.numericOverflow }
        var mt = metricas(rede, x, y)
        mt[.trainingLoss] = somaPerda / Double(x.count)
        if let v = validacao, !v.0.isEmpty {
            var pv = 0.0
            for (xi, yi) in zip(v.0, v.1) { pv += _cmlcPerdaRede(rede.saida(xi, tipo), yi) }
            pv /= Double(v.0.count)
            mt[.validationLoss] = pv
            for (k, val) in metricasValidacao(rede, v.0, v.1) { mt[k] = val }
            if pv < melhor - c.tolerancia {
                melhor = pv
                melhorRede = rede
                semMelhora = 0
            } else {
                semMelhora += 1
            }
            _cmlcProgresso(origem, epoca, c.epocas, h, mt)
            if c.paciencia > 0, semMelhora >= c.paciencia { return melhorRede }
        } else {
            _cmlcProgresso(origem, epoca, c.epocas, h, mt)
        }
    }
    return rede
}

internal func _cmlcAcuraciaRede(_ r: _CMLCRede, _ x: [[Double]], _ y: [_CMLCAlvo]) -> Double {
    guard !x.isEmpty else { return 0 }
    var ok = 0
    for (xi, yi) in zip(x, y) {
        guard case .classe(let k) = yi else { continue }
        let p = r.saida(xi, .softmax)
        if p.indices.max(by: { p[$0] < p[$1] }) == k { ok += 1 }
    }
    return Double(ok) / Double(x.count)
}

internal func _cmlcErrosRede(_ r: _CMLCRede, _ x: [[Double]], _ y: [_CMLCAlvo]) -> (Double, Double) {
    guard !x.isEmpty else { return (0, 0) }
    var q = 0.0, m = 0.0
    for (xi, yi) in zip(x, y) {
        guard case .valor(let v) = yi else { continue }
        let e = Swift.abs(r.saida(xi, .linear)[0] - v)
        q += e * e
        m = Swift.max(m, e)
    }
    return ((q / Double(x.count)).squareRoot(), m)
}

extension FullyConnectedNetworkConfiguration {
    internal var _treino: _CMLCTreinoRede {
        _CMLCTreinoRede(ocultas: hiddenUnitCounts, taxa: Double(learningRate), epocas: maximumIterations, dropout: Double(dropoutProbability),
                        lote: batchSize, tolerancia: earlyStoppingTolerance, paciencia: earlyStopIterationCount, semente: randomSeed)
    }
}

internal func _cmlcEntradas<Scalar, A>(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, A>]) throws -> [[Double]] where Scalar: MLShapedArrayScalar & BinaryFloatingPoint {
    try _cmlcLinhas(itens, "fitted").0
}

internal func _cmlcConferirEntrada<Scalar>(_ input: MLShapedArray<Scalar>, _ rede: _CMLCRede) throws -> [Double] where Scalar: MLShapedArrayScalar & BinaryFloatingPoint {
    guard !rede.vazia else { throw ModelUpdateError.invalidState(debugDescription: "The model hasn't been trained.") }
    guard input.scalarCount == rede.entradas else {
        throw PipelineDataError.incompatibleShape(input.shape, debugDescription: "Expected input to have shape [\(rede.entradas)] but got \(input.shape).")
    }
    return input.scalars.map { Double($0) }
}

// MARK: - FullyConnectedNetworkClassifierModel

public struct FullyConnectedNetworkClassifierModel<Scalar, Label>: Classifier
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = ClassificationDistribution<Label>

    internal var _rede: _CMLCRede
    internal var _rotulos: [Label]

    internal init(_rede: _CMLCRede, _rotulos: [Label]) {
        self._rede = _rede
        self._rotulos = _rotulos
    }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> ClassificationDistribution<Label> {
        let p = _rede.saida(try _cmlcConferirEntrada(input, _rede), .softmax)
        return ClassificationDistribution(zip(_rotulos, p).map { Classification(label: $0.0, probability: Float($0.1)) })
    }
}

internal enum _CMLCChavesRede: String, CodingKey { case labelEncoder, model, confidenceThresholds }

extension FullyConnectedNetworkClassifierModel: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesRede.self)
        try c.encode(_rotulos, forKey: .labelEncoder)
        try c.encode(_rede, forKey: .model)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesRede.self)
        _rotulos = try c.decode([Label].self, forKey: .labelEncoder)
        _rede = try c.decode(_CMLCRede.self, forKey: .model)
    }
}

extension FullyConnectedNetworkClassifierModel: CustomDebugStringConvertible {
    public var debugDescription: String { "FullyConnectedNetworkClassifierModel" }
}

extension FullyConnectedNetworkClassifierModel: @unchecked Sendable {}

// MARK: - FullyConnectedNetworkClassifier

public struct FullyConnectedNetworkClassifier<Scalar, Label>: SupervisedEstimator
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Transformer = FullyConnectedNetworkClassifierModel<Scalar, Label>
    public typealias Annotation = Label

    public var configuration: FullyConnectedNetworkConfiguration
    public var labels: Set<Label>

    public init(labels: Set<Label>, configuration: FullyConnectedNetworkConfiguration = .init()) {
        self.labels = labels
        self.configuration = configuration
    }

    internal func _alvos(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, Label>], _ ordem: [Label]) throws -> [_CMLCAlvo] {
        var pos: [Label: Int] = [:]
        for (i, l) in ordem.enumerated() { pos[l] = i }
        return try itens.map {
            guard let k = pos[$0.annotation] else { throw PipelineDataError.unrecognizedCategory(operation: "fitted", category: "\($0.annotation)") }
            return .classe(k)
        }
    }

    internal func _treinar(_ inicio: FullyConnectedNetworkClassifierModel<Scalar, Label>?, _ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Label>],
                           _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Label>]?, _ h: EventHandler?) throws -> FullyConnectedNetworkClassifierModel<Scalar, Label> {
        let ordem = labels.sorted()
        guard !ordem.isEmpty else {
            throw PipelineDataError.incompatibleConfiguration(operation: "fitted", debugDescription: "At least one label is required.")
        }
        let x = try _cmlcEntradas(treino)
        let y = try _alvos(treino, ordem)
        var v: ([[Double]], [_CMLCAlvo])?
        if let val, !val.isEmpty { v = (try _cmlcEntradas(val), try _alvos(val, ordem)) }
        let base = inicio.flatMap { $0._rotulos == ordem ? $0._rede : nil }
        let r = try _cmlcTreinarRede(base, x, y, saidas: ordem.count, tipo: .softmax, validacao: v, configuration._treino,
                                     origem: "FullyConnectedNetworkClassifier",
                                     metricas: { [.trainingAccuracy: _cmlcAcuraciaRede($0, $1, $2)] },
                                     metricasValidacao: { [.validationAccuracy: _cmlcAcuraciaRede($0, $1, $2)] }, h)
        return FullyConnectedNetworkClassifierModel(_rede: r, _rotulos: ordem)
    }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkClassifierModel<Scalar, Label>
        where Input: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        try _treinar(nil, Array(input), nil, eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkClassifierModel<Scalar, Label>
        where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label>,
        Validation.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        try _treinar(nil, Array(input), Array(validation), eventHandler)
    }
}

extension FullyConnectedNetworkClassifier {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkClassifierModel<Scalar, Label> {
        try decoder.decode(FullyConnectedNetworkClassifierModel<Scalar, Label>.self)
    }

    public func encodeWithOptimizer(_ transformer: FullyConnectedNetworkClassifier<Scalar, Label>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterations))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkClassifier<Scalar, Label>.Transformer {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension FullyConnectedNetworkClassifier: Sendable where Scalar: Sendable, Label: Sendable {}

extension FullyConnectedNetworkClassifier: UpdatableSupervisedEstimator {
    /// modelo sem camadas: o primeiro update cria a rede com o tamanho dos dados
    public func makeTransformer() -> FullyConnectedNetworkClassifierModel<Scalar, Label> {
        FullyConnectedNetworkClassifierModel(_rede: _CMLCRede(), _rotulos: labels.sorted())
    }

    public func update<InputSequence>(_ transformer: inout FullyConnectedNetworkClassifierModel<Scalar, Label>, with input: InputSequence, eventHandler: EventHandler? = nil) async throws
        where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<MLShapedArray<Scalar>, Label> {
        transformer = try _treinar(transformer, Array(input), nil, eventHandler)
    }
}

// MARK: - FullyConnectedNetworkRegressorModel

public struct FullyConnectedNetworkRegressorModel<Scalar>: Regressor where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Target = Float
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = FullyConnectedNetworkRegressorModel<Scalar>.Target

    internal var _rede: _CMLCRede

    internal init(_rede: _CMLCRede) { self._rede = _rede }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkRegressorModel<Scalar>.Target {
        Float(_rede.saida(try _cmlcConferirEntrada(input, _rede), .linear)[0])
    }
}

extension FullyConnectedNetworkRegressorModel: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesRede.self)
        try c.encode(_rede, forKey: .model)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesRede.self)
        _rede = try c.decode(_CMLCRede.self, forKey: .model)
    }
}

extension FullyConnectedNetworkRegressorModel: CustomDebugStringConvertible {
    public var debugDescription: String { "FullyConnectedNetworkRegressorModel" }
}

extension FullyConnectedNetworkRegressorModel: @unchecked Sendable {}

// MARK: - FullyConnectedNetworkRegressor

public struct FullyConnectedNetworkRegressor<Scalar>: SupervisedEstimator where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint {
    public typealias Transformer = FullyConnectedNetworkRegressorModel<Scalar>
    public typealias Annotation = Float

    public var configuration: FullyConnectedNetworkConfiguration

    public init(configuration: FullyConnectedNetworkConfiguration = .init()) {
        self.configuration = configuration
    }

    internal func _treinar(_ inicio: FullyConnectedNetworkRegressorModel<Scalar>?, _ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Float>],
                           _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Float>]?, _ h: EventHandler?) throws -> FullyConnectedNetworkRegressorModel<Scalar> {
        let x = try _cmlcEntradas(treino)
        var v: ([[Double]], [_CMLCAlvo])?
        if let val, !val.isEmpty { v = (try _cmlcEntradas(val), val.map { .valor(Double($0.annotation)) }) }
        let r = try _cmlcTreinarRede(inicio?._rede, x, treino.map { .valor(Double($0.annotation)) }, saidas: 1, tipo: .linear, validacao: v,
                                     configuration._treino, origem: "FullyConnectedNetworkRegressor",
                                     metricas: { let e = _cmlcErrosRede($0, $1, $2); return [.trainingError: e.0, .trainingMaximumError: e.1] },
                                     metricasValidacao: { let e = _cmlcErrosRede($0, $1, $2); return [.validationError: e.0, .validationMaximumError: e.1] }, h)
        return FullyConnectedNetworkRegressorModel(_rede: r)
    }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkRegressor<Scalar>.Transformer
        where Input: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Float> {
        try _treinar(nil, Array(input), nil, eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkRegressorModel<Scalar>
        where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Float>,
        Validation.Element == AnnotatedFeature<MLShapedArray<Scalar>, Float> {
        try _treinar(nil, Array(input), Array(validation), eventHandler)
    }
}

extension FullyConnectedNetworkRegressor {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkRegressorModel<Scalar> {
        try decoder.decode(FullyConnectedNetworkRegressorModel<Scalar>.self)
    }

    public func encodeWithOptimizer(_ transformer: FullyConnectedNetworkRegressor<Scalar>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterations))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkRegressor<Scalar>.Transformer {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension FullyConnectedNetworkRegressor: Sendable where Scalar: Sendable {}

extension FullyConnectedNetworkRegressor: UpdatableSupervisedEstimator {
    public func makeTransformer() -> FullyConnectedNetworkRegressorModel<Scalar> {
        FullyConnectedNetworkRegressorModel(_rede: _CMLCRede())
    }

    public func update<InputSequence>(_ transformer: inout FullyConnectedNetworkRegressorModel<Scalar>, with input: InputSequence, eventHandler: EventHandler? = nil) async throws
        where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<MLShapedArray<Scalar>, Float> {
        transformer = try _treinar(transformer, Array(input), nil, eventHandler)
    }
}

// MARK: - FullyConnectedNetworkMultiLabelClassifierModel

public struct FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>: Transformer
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Input = MLShapedArray<Scalar>
    public typealias Output = ClassificationDistribution<Label>

    internal var _rede: _CMLCRede
    internal var _rotulos: [Label]
    /// limiares escolhidos por updatePrecisionRecallCurves (precisão e revocação equilibradas)
    internal var _limiares: [Label: Float]

    internal init(_rede: _CMLCRede, _rotulos: [Label], _limiares: [Label: Float] = [:]) {
        self._rede = _rede
        self._rotulos = _rotulos
        self._limiares = _limiares
    }

    internal func _distribuicao(_ input: MLShapedArray<Scalar>) throws -> ClassificationDistribution<Label> {
        let p = _rede.saida(try _cmlcConferirEntrada(input, _rede), .sigmoide)
        return ClassificationDistribution(zip(_rotulos, p).map { Classification(label: $0.0, probability: Float($0.1)) })
    }

    public mutating func updatePrecisionRecallCurves(_ input: some Collection<AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>>>) async throws {
        let d = try input.map { try _distribuicao($0.feature) }
        let m = try MultiLabelClassificationMetrics(classifications: d, groundTruth: input.map(\.annotation),
                                                    strategy: .balancedPrecisionAndRecall, labels: Set(_rotulos))
        _limiares = m.confidenceThresholds
    }

    /// só os rótulos com probabilidade a partir do limiar dado (os sem limiar ficam de fora)
    public func prediction(from input: FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>.Input, confidenceThresholds: [Label: Scalar]) throws -> ClassificationDistribution<Label> {
        let d = try _distribuicao(input)
        return ClassificationDistribution(d.filter { c in confidenceThresholds[c.label].map { c.probability >= Float($0) } ?? false })
    }

    public func prediction<S>(from input: S, confidenceThresholds: [Label: Scalar]) throws -> [ClassificationDistribution<Label>] where S: Sequence, S.Element == MLShapedArray<Scalar> {
        try input.map { try prediction(from: $0, confidenceThresholds: confidenceThresholds) }
    }

    public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) throws -> ClassificationDistribution<Label> {
        try _distribuicao(input)
    }
}

extension FullyConnectedNetworkMultiLabelClassifierModel: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _CMLCChavesRede.self)
        try c.encode(_rotulos, forKey: .labelEncoder)
        try c.encode(_rede, forKey: .model)
        try c.encode(_rotulos.compactMap { l in _limiares[l] }, forKey: .confidenceThresholds)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _CMLCChavesRede.self)
        _rotulos = try c.decode([Label].self, forKey: .labelEncoder)
        _rede = try c.decode(_CMLCRede.self, forKey: .model)
        let l = try c.decodeIfPresent([Float].self, forKey: .confidenceThresholds) ?? []
        var d: [Label: Float] = [:]
        if l.count == _rotulos.count { for (r, v) in zip(_rotulos, l) { d[r] = v } }
        _limiares = d
    }
}

extension FullyConnectedNetworkMultiLabelClassifierModel: Sendable where Scalar: Sendable, Label: Sendable {}

extension FullyConnectedNetworkMultiLabelClassifierModel: CustomDebugStringConvertible {
    public var debugDescription: String { "FullyConnectedNetworkMultiLabelClassifierModel" }
}

extension FullyConnectedNetworkMultiLabelClassifierModel {
    public func evaluation(on input: some Collection<AnnotatedFeature<Input, Set<Label>>>, confidenceThresholds: [Label: Float]) throws -> MultiLabelClassificationMetrics<Label> {
        let d = try input.map { try _distribuicao($0.feature) }
        return try MultiLabelClassificationMetrics(classifications: d, groundTruth: input.map(\.annotation),
                                                   strategy: .fixed(confidenceThresholds), labels: Set(_rotulos))
    }
}

// MARK: - FullyConnectedNetworkMultiLabelClassifier

public struct FullyConnectedNetworkMultiLabelClassifier<Scalar, Label>: SupervisedEstimator
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Scalar: Decodable, Scalar: Encodable, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Transformer = FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>
    public typealias Annotation = Set<Label>

    public var configuration: FullyConnectedNetworkConfiguration
    public var labels: Set<Label>

    @available(macOS, unavailable)
    public var networkConfiguration: FullyConnectedNetworkConfiguration {
        get { configuration }
        set { configuration = newValue }
    }

    /// sem camadas ocultas (o resto como FullyConnectedNetworkConfiguration())
    public static var defaultConfiguration: FullyConnectedNetworkConfiguration {
        var c = FullyConnectedNetworkConfiguration()
        c.hiddenUnitCounts = []
        return c
    }

    @available(macOS, unavailable)
    public init(labels: Set<Label>, networkConfiguration: FullyConnectedNetworkConfiguration) {
        self.labels = labels
        configuration = networkConfiguration
    }

    public init(labels: Set<Label>, configuration: FullyConnectedNetworkConfiguration = defaultConfiguration) {
        self.labels = labels
        self.configuration = configuration
    }

    internal func _alvos(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>>], _ ordem: [Label]) throws -> [_CMLCAlvo] {
        let conhecidos = Set(ordem)
        return try itens.map { it in
            if let fora = it.annotation.first(where: { !conhecidos.contains($0) }) {
                throw PipelineDataError.unrecognizedCategory(operation: "fitted", category: "\(fora)")
            }
            return .rotulos(ordem.map { it.annotation.contains($0) ? 1 : 0 })
        }
    }

    internal func _treinar(_ inicio: FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>?, _ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>>],
                           _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>>]?, _ h: EventHandler?) throws -> FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label> {
        let ordem = labels.sorted()
        guard !ordem.isEmpty else {
            throw PipelineDataError.incompatibleConfiguration(operation: "fitted", debugDescription: "At least one label is required.")
        }
        let x = try _cmlcEntradas(treino)
        var v: ([[Double]], [_CMLCAlvo])?
        if let val, !val.isEmpty { v = (try _cmlcEntradas(val), try _alvos(val, ordem)) }
        let base = inicio.flatMap { $0._rotulos == ordem ? $0._rede : nil }
        let r = try _cmlcTreinarRede(base, x, try _alvos(treino, ordem), saidas: ordem.count, tipo: .sigmoide, validacao: v, configuration._treino,
                                     origem: "FullyConnectedNetworkMultiLabelClassifier",
                                     metricas: { _, _, _ in [:] }, metricasValidacao: { _, _, _ in [:] }, h)
        return FullyConnectedNetworkMultiLabelClassifierModel(_rede: r, _rotulos: ordem, _limiares: inicio?._limiares ?? [:])
    }

    public func fitted<Input>(to input: Input, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>
        where Input: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>> {
        try _treinar(nil, Array(input), nil, eventHandler)
    }

    public func fitted<Input, Validation>(to input: Input, validateOn validation: Validation, eventHandler: EventHandler? = nil) async throws -> FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>
        where Input: Sequence, Validation: Sequence, Input.Element == AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>>,
        Validation.Element == AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>> {
        try _treinar(nil, Array(input), Array(validation), eventHandler)
    }
}

extension FullyConnectedNetworkMultiLabelClassifier {
    public func decode(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label> {
        try decoder.decode(FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>.self)
    }

    public func encodeWithOptimizer(_ transformer: FullyConnectedNetworkMultiLabelClassifier<Scalar, Label>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterations))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> FullyConnectedNetworkMultiLabelClassifier<Scalar, Label>.Transformer {
        let m = try decode(from: &decoder)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}

extension FullyConnectedNetworkMultiLabelClassifier: Sendable where Scalar: Sendable, Label: Sendable {}

extension FullyConnectedNetworkMultiLabelClassifier: UpdatableSupervisedEstimator {
    public func makeTransformer() -> FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label> {
        FullyConnectedNetworkMultiLabelClassifierModel(_rede: _CMLCRede(), _rotulos: labels.sorted())
    }

    public func update<InputSequence>(_ transformer: inout FullyConnectedNetworkMultiLabelClassifierModel<Scalar, Label>, with input: InputSequence, eventHandler: EventHandler? = nil) async throws
        where InputSequence: Sequence, InputSequence.Element == AnnotatedFeature<MLShapedArray<Scalar>, Set<Label>> {
        transformer = try _treinar(transformer, Array(input), nil, eventHandler)
    }
}

// MARK: - TimeSeriesClassifier

/// resumo de uma sequência [passos, atributos]: média, desvio, mínimo, máximo e inclinação de cada atributo
internal func _cmlcResumoSerie(_ s: [Double], passos t: Int, atributos f: Int) -> [Double] {
    var o: [Double] = []
    o.reserveCapacity(5 * f)
    let tm = Double(t - 1) / 2
    var vt = 0.0
    for i in 0..<t { vt += (Double(i) - tm) * (Double(i) - tm) }
    for j in 0..<f {
        var soma = 0.0, mn = Double.infinity, mx = -Double.infinity
        for i in 0..<t { let v = s[i * f + j]; soma += v; mn = Swift.min(mn, v); mx = Swift.max(mx, v) }
        let media = soma / Double(t)
        var q = 0.0, cov = 0.0
        for i in 0..<t { let e = s[i * f + j] - media; q += e * e; cov += (Double(i) - tm) * e }
        o += [media, (q / Double(t)).squareRoot(), mn, mx, vt > 0 ? cov / vt : 0]
    }
    return o
}

extension TimeSeriesClassifier {
    public typealias Configuration = TimeSeriesClassifierConfiguration
}

public struct TimeSeriesClassifier<Scalar, Label>: SupervisedEstimator
    where Scalar: MLShapedArrayScalar, Scalar: BinaryFloatingPoint, Label: Comparable, Label: Decodable, Label: Encodable, Label: Hashable {
    public typealias Transformer = TimeSeriesClassifier<Scalar, Label>.Model
    public typealias Annotation = Label

    public var configuration: TimeSeriesClassifierConfiguration
    public var labels: Set<Label>

    public init(labels: Set<Label>, configuration: TimeSeriesClassifierConfiguration = .init()) {
        self.labels = labels
        self.configuration = configuration
    }

    internal var _treino: _CMLCTreinoRede {
        _CMLCTreinoRede(ocultas: [64], taxa: Double(configuration.learningRate), epocas: configuration.maximumIterationCount, dropout: 0,
                        lote: configuration.batchSize, tolerancia: Double(configuration.earlyStoppingTolerance),
                        paciencia: configuration.earlyStoppingIterationCount, semente: configuration.randomSeed ?? 0)
    }

    /// o resumo de cada sequência, conferindo o comprimento e o número de atributos
    internal func _resumos(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, Label>], atributos: Int?) throws -> ([[Double]], Int) {
        guard let p = itens.first else { throw PipelineDataError.emptyInput(operation: "fitted") }
        let f = atributos ?? (p.feature.shape.count == 2 ? p.feature.shape[1] : 0)
        var o: [[Double]] = []
        for it in itens {
            o.append(try Model._resumo(it.feature, atributos: f, minimo: configuration.minimumSequenceLength, maximo: configuration.maximumSequenceLength))
        }
        return (o, f)
    }

    internal func _treinar(_ inicio: Model?, _ treino: [AnnotatedFeature<MLShapedArray<Scalar>, Label>], _ val: [AnnotatedFeature<MLShapedArray<Scalar>, Label>]?,
                           _ h: EventHandler?) throws -> Model {
        let ordem = labels.sorted()
        guard !ordem.isEmpty else {
            throw PipelineDataError.incompatibleConfiguration(operation: "fitted", debugDescription: "At least one label is required.")
        }
        var pos: [Label: Int] = [:]
        for (i, l) in ordem.enumerated() { pos[l] = i }
        func alvos(_ itens: [AnnotatedFeature<MLShapedArray<Scalar>, Label>]) throws -> [_CMLCAlvo] {
            try itens.map {
                guard let k = pos[$0.annotation] else { throw PipelineDataError.unrecognizedCategory(operation: "fitted", category: "\($0.annotation)") }
                return .classe(k)
            }
        }
        let (x0, f) = try _resumos(treino, atributos: inicio.flatMap { $0._rede.vazia ? nil : $0._atributos })
        // padroniza o resumo (média e desvio de cada coluna, guardados no modelo)
        let esc = _CMLCEscala(x0, x0.first?.count ?? 0, ativa: true)
        let x = x0.map { esc.aplicar($0) }
        var v: ([[Double]], [_CMLCAlvo])?
        if let val, !val.isEmpty { v = (try _resumos(val, atributos: f).0.map { esc.aplicar($0) }, try alvos(val)) }
        let base = inicio.flatMap { $0._rotulos == ordem && $0._atributos == f ? $0._rede : nil }
        let r = try _cmlcTreinarRede(base, x, try alvos(treino), saidas: ordem.count, tipo: .softmax, validacao: v, _treino, origem: "TimeSeriesClassifier",
                                     metricas: { [.trainingAccuracy: _cmlcAcuraciaRede($0, $1, $2)] },
                                     metricasValidacao: { [.validationAccuracy: _cmlcAcuraciaRede($0, $1, $2)] }, h)
        return Model(_rede: r, _rotulos: ordem, _atributos: f, _media: esc.media, _desvio: esc.desvio,
                     _minimo: configuration.minimumSequenceLength, _maximo: configuration.maximumSequenceLength,
                     stride: inicio?.stride ?? configuration.minimumSequenceLength)
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, Annotation>>, eventHandler: EventHandler? = nil) async throws -> TimeSeriesClassifier<Scalar, Label>.Model {
        try _treinar(nil, Array(input), nil, eventHandler)
    }

    public func fitted(to input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, Annotation>>, validateOn validation: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, Annotation>>, eventHandler: EventHandler? = nil) async throws -> TimeSeriesClassifier<Scalar, Label>.Model {
        try _treinar(nil, Array(input), Array(validation), eventHandler)
    }
}

extension TimeSeriesClassifier: Sendable where Scalar: Sendable, Label: Sendable {}

extension TimeSeriesClassifier {
    public struct Model: CreateMLComponents.Transformer, @unchecked Sendable {
        public typealias Input = MLShapedArray<Scalar>
        public typealias Output = ClassificationDistribution<Label>

        internal var _rede: _CMLCRede
        internal var _rotulos: [Label]
        internal var _atributos: Int
        internal var _media: [Double]
        internal var _desvio: [Double]
        internal var _minimo: Int
        internal var _maximo: Int

        /// passos entre uma janela e a próxima quando o modelo anda numa sequência temporal
        public var stride: Int

        internal init(_rede: _CMLCRede, _rotulos: [Label], _atributos: Int, _media: [Double], _desvio: [Double], _minimo: Int, _maximo: Int, stride: Int) {
            self._rede = _rede
            self._rotulos = _rotulos
            self._atributos = _atributos
            self._media = _media
            self._desvio = _desvio
            self._minimo = _minimo
            self._maximo = _maximo
            self.stride = stride
        }

        internal static func _resumo(_ a: MLShapedArray<Scalar>, atributos f: Int, minimo: Int, maximo: Int) throws -> [Double] {
            guard a.shape.count == 2, a.shape[1] == f, f > 0 else {
                throw PipelineDataError.incompatibleShape(a.shape, debugDescription: "Input shape must be [sequenceLength, \(f)].")
            }
            let t = a.shape[0]
            guard t >= minimo else {
                throw PipelineDataError.incompatibleShape(a.shape, debugDescription: "The sequence length must be at least \(minimo).")
            }
            var s = a.scalars.map { Double($0) }
            var passos = t
            if maximo > 0, t > maximo {
                // como no macOS, só os últimos maximumSequenceLength passos contam
                s = Array(s[((t - maximo) * f)...])
                passos = maximo
            }
            return _cmlcResumoSerie(s, passos: passos, atributos: f)
        }

        internal func _classificar(_ resumo: [Double]) -> ClassificationDistribution<Label> {
            let x = (0..<resumo.count).map { (resumo[$0] - _media[$0]) / _desvio[$0] }
            let p = _rede.saida(x, .softmax)
            return ClassificationDistribution(zip(_rotulos, p).map { Classification(label: $0.0, probability: Float($0.1)) })
        }

        public func applied(to input: MLShapedArray<Scalar>, eventHandler: EventHandler? = nil) async throws -> ClassificationDistribution<Label> {
            guard !_rede.vazia else { throw ModelUpdateError.invalidState(debugDescription: "The model hasn't been trained.") }
            return _classificar(try Self._resumo(input, atributos: _atributos, minimo: _minimo, maximo: _maximo))
        }
    }
}

extension TimeSeriesClassifier.Model: Codable {
    private enum CodingKeys: String, CodingKey { case labels, model, featureCount, mean, deviation, minimumSequenceLength, maximumSequenceLength, stride }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(_rotulos, forKey: .labels)
        try c.encode(_rede, forKey: .model)
        try c.encode(_atributos, forKey: .featureCount)
        try c.encode(_media, forKey: .mean)
        try c.encode(_desvio, forKey: .deviation)
        try c.encode(_minimo, forKey: .minimumSequenceLength)
        try c.encode(_maximo, forKey: .maximumSequenceLength)
        try c.encode(stride, forKey: .stride)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        _rotulos = try c.decode([Label].self, forKey: .labels)
        _rede = try c.decode(_CMLCRede.self, forKey: .model)
        _atributos = try c.decode(Int.self, forKey: .featureCount)
        _media = try c.decode([Double].self, forKey: .mean)
        _desvio = try c.decode([Double].self, forKey: .deviation)
        _minimo = try c.decode(Int.self, forKey: .minimumSequenceLength)
        _maximo = try c.decode(Int.self, forKey: .maximumSequenceLength)
        stride = try c.decode(Int.self, forKey: .stride)
        guard _media.count == 5 * _atributos, _desvio.count == _media.count else {
            throw DecodingError.dataCorruptedError(forKey: .mean, in: c, debugDescription: "The normalization doesn't match the feature count.")
        }
    }
}

extension TimeSeriesClassifier.Model: TemporalTransformer {
    public typealias OutputSequence = AnyTemporalSequence<ClassificationDistribution<Label>>

    /// uma distribuição por janela de minimumSequenceLength passos ([atributos] cada), andando `stride` passos
    public func applied(to input: some TemporalSequence<MLShapedArray<Scalar>>, eventHandler: EventHandler? = nil) async throws -> AnyTemporalSequence<ClassificationDistribution<Label>> {
        guard !_rede.vazia else { throw ModelUpdateError.invalidState(debugDescription: "The model hasn't been trained.") }
        var passos: [TemporalFeature<MLShapedArray<Scalar>>] = []
        for try await p in input {
            guard p.feature.scalarCount == _atributos else {
                throw PipelineDataError.incompatibleShape(p.feature.shape, debugDescription: "Input shape must be [\(_atributos)].")
            }
            passos.append(p)
        }
        let janela = Swift.max(1, _minimo)
        var o: [TemporalFeature<ClassificationDistribution<Label>>] = []
        var i = 0
        while i + janela <= passos.count {
            let s = passos[i..<(i + janela)].flatMap { $0.feature.scalars.map { Double($0) } }
            o.append(TemporalFeature(id: _cmlcIdJanela(passos[i].id, passos[i + janela - 1].id),
                                     feature: _classificar(_cmlcResumoSerie(s, passos: janela, atributos: _atributos))))
            i += Swift.max(1, stride)
        }
        return AnyTemporalSequence(o)
    }
}

extension TimeSeriesClassifier: UpdatableSupervisedEstimator {
    public func makeTransformer() -> TimeSeriesClassifier<Scalar, Label>.Model {
        Model(_rede: _CMLCRede(), _rotulos: labels.sorted(), _atributos: 0, _media: [], _desvio: [],
              _minimo: configuration.minimumSequenceLength, _maximo: configuration.maximumSequenceLength, stride: configuration.minimumSequenceLength)
    }

    public func update(_ transformer: inout TimeSeriesClassifier<Scalar, Label>.Model, with input: some Sequence<AnnotatedFeature<MLShapedArray<Scalar>, Annotation>>, eventHandler: EventHandler? = nil) async throws {
        transformer = try _treinar(transformer, Array(input), nil, eventHandler)
    }

    public func encodeWithOptimizer(_ transformer: TimeSeriesClassifier<Scalar, Label>.Transformer, to encoder: inout any EstimatorEncoder) throws {
        try encoder.encode(transformer)
        try encoder.encodeOptimizer(_CMLCOtimizador(iterations: configuration.maximumIterationCount))
    }

    public func decodeWithOptimizer(from decoder: inout any EstimatorDecoder) throws -> TimeSeriesClassifier<Scalar, Label>.Transformer {
        let m = try decoder.decode(TimeSeriesClassifier<Scalar, Label>.Model.self)
        _ = try decoder.decodeOptimizer(_CMLCOtimizador.self)
        return m
    }
}
